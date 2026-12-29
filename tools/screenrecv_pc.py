#!/usr/bin/env python3
"""The computer's screen on a CG100+ calculator: the computer's end of Link > Screen Receiver > 3 Receive PC screen.

    pip install pyusb mss pillow numpy        (and libusb: "brew install libusb", "apt install libusb-1.0-0", Windows: Zadig)
    python3 tools/screenrecv_pc.py            the main screen, until Ctrl+C or BACK on the calculator
    python3 tools/screenrecv_pc.py --capture  how fast this computer takes pictures of its screen (no calculator needed)
    python3 tools/screenrecv_pc.py --speed    how fast the cable and the calculator are: a table, also in screenrecv_speed.txt

Only what changed is sent; what scrolled is moved on the calculator, not sent again; when a lot moves it goes as blocks of 4 x 4
pixels and four colours, a quarter of the size, and is put right as soon as it keeps still. At most two pictures are on their way, and
the next one is always the newest: a slow moment costs pictures, never delay. The messages are described in cgos/src/recvproto.h.
"""
import argparse
import queue
import struct
import sys
import threading
import time

import numpy as np

W, H = 396, 224
PIXELS = W * H
MOST = 16384                    # pixels a piece can have
HEAD = struct.Struct("<III16s16s")
VERSION = 0x100
WHOLE, BLOCKS = 1, 4            # "area"'s flags
AREAS, SPEED, QUICK = 1 | 2, 4, 8       # "info"'s flags
ON_THE_WAY = 2
BW, BH = W // 4, H // 4
AIM = 24000                     # microseconds a picture may take the calculator exactly: more goes as blocks (its panel alone takes 16000)
STILL = 0.15                    # seconds without a change until a block is put right
EVERY = 1.0                     # seconds: something is said at least this often


def message(kind, data=b""):
    return HEAD.pack(VERSION, len(data), 0, b"cg", kind.encode()) + data


# --- Pictures ------------------------------------------------------------------------------------

def to_rgb565(rgb):
    """224 x 396 x 3 bytes -> the calculator's pixels, big-endian, in one row"""
    a = rgb.reshape(-1, 3).astype(np.uint16)
    return ((a[:, 0] >> 3) << 11 | (a[:, 1] >> 2) << 5 | a[:, 2] >> 3).astype(">u2")


def encode(new, old=None):
    """The pieces that make new out of old (None: whatever is there)"""
    keep = np.zeros(PIXELS, bool) if old is None else new == old
    if keep.all():
        return b""
    cut = np.ones(PIXELS, bool)
    cut[1:] = (keep[1:] != keep[:-1]) | (~keep[1:] & (new[1:] != new[:-1]))
    cut[::MOST] = True          # no piece is longer than its count can say
    at = np.flatnonzero(cut)
    n = np.diff(at, append=PIXELS)
    # a short run or gap costs more than its pixels
    what = np.where(keep[at], np.where(n >= 3, 2, 0), np.where(n >= 4, 1, 0))
    first = np.ones(len(at), bool)
    first[1:] = (what[1:] != 0) | (what[:-1] != 0) | (at[1:] % MOST == 0)
    at, what = at[first], what[first]
    n = np.diff(at, append=PIXELS)
    if what[-1] == 2:
        at, what, n = at[:-1], what[:-1], n[:-1]
    words = 1 + np.where(what == 0, n, np.where(what == 1, 1, 0))
    where = np.cumsum(words) - words
    out = np.empty(int(words.sum()), ">u2")
    out[where] = what << 14 | (n - 1)
    one = what == 1
    out[where[one] + 1] = new[at[one]]
    lit = what == 0
    if lit.any():
        a, c, w = at[lit], n[lit], where[lit] + 1
        step = np.arange(int(c.sum())) - np.repeat(np.cumsum(c) - c, c)
        out[np.repeat(w, c) + step] = new[np.repeat(a, c) + step]
    return out.tobytes()


def in_blocks(pic):
    """-> 5544 x 16: the pixels of each block"""
    return pic.reshape(BH, 4, BW, 4).transpose(0, 2, 1, 3).reshape(-1, 16)


def from_blocks(b):
    return b.reshape(BH, BW, 4, 4).transpose(0, 2, 1, 3).reshape(-1)


def third(a, b):
    """a third of the way from a to b, as the calculator does it (recvproto.c)"""
    a, b = a.astype(np.uint32), b.astype(np.uint32)
    part = lambda s, m: (2 * (a >> s & m) + (b >> s & m)) * 171 >> 9
    return (part(11, 31) << 11 | part(5, 63) << 5 | part(0, 31)).astype(np.uint16)


def encode_blocks(new, which):
    """The blocks "which" says, as blocks of four colours: the pieces, and the pixels they give (n x 16)"""
    b = in_blocks(new)[which].astype(np.uint16)
    # the two ends are the outermost pixels along the direction in which the colours differ most
    d = [((b >> 11) * 8).astype(np.float32), ((b >> 5 & 63) * 4).astype(np.float32), ((b & 31) * 8).astype(np.float32)]
    d = [c - c.mean(1, keepdims=True) for c in d]
    dot = lambda p, q: np.einsum("ij,ij->i", p, q)
    rr, rg, rb, gg, gb, bb = (dot(d[j], d[k]) for j, k in ((0, 0), (0, 1), (0, 2), (1, 1), (1, 2), (2, 2)))
    spread = ((rr, rg, rb), (rg, gg, gb), (rb, gb, bb))
    widest = np.argmax((rr, gg, bb), 0)
    v = [np.choose(widest, row) for row in spread]
    for _ in range(3):
        v = [x * v[0] + y * v[1] + z * v[2] for x, y, z in spread]
        size = np.maximum(np.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 1e-6)
        v = [x / size for x in v]
    t = d[0] * v[0][:, None] + d[1] * v[1][:, None] + d[2] * v[2][:, None]
    i = np.arange(len(b))
    lo, hi = t.argmin(1), t.argmax(1)
    c0, c1 = b[i, lo], b[i, hi]
    colours = np.stack([c0, third(c0, c1), third(c1, c0), c1], 1)
    t0 = t[i, lo][:, None]
    index = ((t - t0) * (3 / np.maximum(t[i, hi][:, None] - t0, 1e-6)) + 0.5).astype(np.uint8)
    got = colours.reshape(-1)[index + (i * 4)[:, None]]
    one = (got == got[:, :1]).all(1)
    # a row for each block of the picture: a count if a piece starts there, then the block
    kind = np.full(BW * BH, 2)
    kind[which] = np.where(one, 1, 0)
    starts = np.ones(BW * BH, bool)
    starts[1:] = kind[1:] != kind[:-1]
    at = np.flatnonzero(starts)
    words, there = np.zeros((BW * BH, 5), np.uint16), np.zeros((BW * BH, 5), bool)
    words[at, 0] = kind[at] << 14 | (np.diff(at, append=BW * BH) - 1)
    there[:, 0] = starts
    words[which, 1] = np.where(one, got[:, 0], c0)
    words[which, 2] = c1
    four = index[:, ::4] << 6 | index[:, 1::4] << 4 | index[:, 2::4] << 2 | index[:, 3::4]
    words[which, 3:] = four.reshape(-1).view(">u2").reshape(-1, 2)
    there[:, 1] = kind != 2
    there[:, 2:] = (kind == 0)[:, None]
    return words[there].astype(">u2").tobytes(), got.astype(">u2")


def best_part(gain):
    """The stretch of a row of numbers with the largest sum: from, to, sum"""
    run = np.concatenate([[0], np.cumsum(gain)])
    low = np.minimum.accumulate(run)
    to = int((run - low).argmax())
    start = int(run[:to + 1].argmin())
    return start, to, int(run[to] - run[start])


def find_move(new, old):
    """What scrolled, up or down: x, y, w, h, and the row it was in; or None"""
    new, old = new.reshape(H, W), old.reshape(H, W)
    if (new == old).mean() > 0.98:
        return None
    votes = {}
    for x0, x1 in ((40, 150), (140, 260), (250, 360)):     # a page may have something that stays beside it
        was = {}
        for y in range(H):
            row = old[y, x0:x1].tobytes()
            was[row] = None if row in was else y            # rows that look like others say nothing
        for y in range(H):
            y0 = was.get(new[y, x0:x1].tobytes())
            if y0 is not None and y0 != y:
                votes[y - y0] = votes.get(y - y0, 0) + 1
    if not votes or max(votes.values()) < 6:
        return None
    dy = max(votes, key=votes.get)
    y0, y1 = max(0, dy), min(H, H + dy)
    gain = (new[y0:y1] == old[y0 - dy:y1 - dy]).astype(np.int32) - (new[y0:y1] == old[y0:y1])
    top, bottom, _ = best_part(gain.sum(1))
    left, right, better = best_part(gain[top:bottom].sum(0))
    if better < 200:
        return None
    return left, y0 + top, right - left, bottom - top, y0 + top - dy


def moved(pic, m):
    x, y, w, h, sy = m
    out = pic.copy().reshape(H, W)
    out[y:y + h, x:x + w] = pic.reshape(H, W)[sy:sy + h, x:x + w]
    return out.reshape(-1)


def area(number, new, old=None):
    return packet(number, WHOLE if old is None else 0, encode(new, old))


def packet(number, flags, pieces):
    data = struct.pack(">HH", number & 0xffff, flags) + pieces
    # a message must not end with a full USB packet: 0xC000 is a piece that says nothing
    return data + b"\xc0\x00" if (HEAD.size + len(data)) % 512 == 0 else data


def shrink(img, scale):
    from PIL import Image
    w, h = img.size
    how = (lambda k: Image.BOX if k <= 0.5 else Image.BILINEAR)
    if scale == "stretch":
        return img.resize((W, H), how(min(W / w, H / h)))
    k = (min if scale == "fit" else max)(W / w, H / h)
    if scale == "fill":
        cw, ch = W / k, H / k
        box = ((w - cw) / 2, (h - ch) / 2, (w + cw) / 2, (h + ch) / 2)
        return img.resize((W, H), how(k), box=box)
    nw, nh = max(1, round(w * k)), max(1, round(h * k))
    out = Image.new("RGB", (W, H))
    out.paste(img.resize((nw, nh), how(k)), ((W - nw) // 2, (H - nh) // 2))
    return out


# --- The cable -----------------------------------------------------------------------------------

# (CASIO's Mac driver takes every CASIO device as it is plugged in; sudo does not help)
HELD = ("Another program has the calculator, most likely CASIO's Mac driver. Switch fxASPIDriver2 off in System Settings > "
        "General > Login Items & Extensions > Driver Extensions, then unplug the calculator and plug it in again.")


class Usb:
    """write(bytes), read() -> bytes, b"" when nothing came"""
    def __init__(self, which=None):
        try:
            import usb.core
            import usb.util
        except ImportError:
            raise SystemExit("PyUSB is missing: pip install pyusb")
        self.core, self.util = usb.core, usb.util
        try:
            found = list(usb.core.find(find_all=True, idVendor=0x07cf))
        except usb.core.NoBackendError:
            raise SystemExit("libusb is missing (macOS: brew install libusb, Linux: apt install libusb-1.0-0, Windows: Zadig)")
        for dev in found:
            if which and "%d:%d" % (dev.bus, dev.address) != which:
                continue
            for cfg in dev:
                for face in cfg:
                    if (face.bInterfaceClass, face.bInterfaceSubClass) == (0xff, 0x77):
                        self.dev, self.face = dev, face.bInterfaceNumber
                        ends = [e.bEndpointAddress for e in face]
                        self.out = [e for e in ends if e < 0x80][0]
                        self.back = [e for e in ends if e >= 0x80][0]
                        try:
                            usb.util.claim_interface(dev, self.face)
                        except usb.core.USBError as e:
                            if e.errno == 13 and sys.platform == "darwin":
                                raise SystemExit(HELD)
                            raise
                        return
        raise SystemExit("No calculator found. On it, open Link, Screen Receiver, 3 Receive PC screen, and plug in the cable.")

    def write(self, data):
        self.dev.write(self.out, data, timeout=5000)

    def read(self):
        try:
            return bytes(self.dev.read(self.back, 16384, timeout=200))
        except self.core.USBTimeoutError:
            return b""

    def close(self):
        self.util.release_interface(self.dev, self.face)
        self.util.dispose_resources(self.dev)


class Link:
    """Messages over a cable. A thread of its own reads: the calculator may be answering while we still write"""
    def __init__(self, cable):
        self.cable, self.came, self.on = cable, queue.Queue(), True
        self.thread = threading.Thread(target=self._read, daemon=True)
        self.thread.start()

    def _read(self):
        buf = b""
        try:
            while self.on:
                buf += self.cable.read()
                while len(buf) >= HEAD.size:
                    version, size, _, app, kind = HEAD.unpack_from(buf)
                    if version != VERSION:
                        raise OSError("not a message")
                    if len(buf) < HEAD.size + size:
                        break
                    if app.rstrip(b"\0") in (b"cg", b"scrn"):
                        self.came.put((kind.rstrip(b"\0").decode("ascii", "replace"), buf[HEAD.size:HEAD.size + size]))
                    buf = buf[HEAD.size + size:]
        except Exception as e:
            if self.on:
                self.came.put(("lost", str(e).encode()))

    def send(self, kind, data=b""):
        self.cable.write(message(kind, data))

    def get(self, wait):
        """The next message, or None"""
        try:
            return self.came.get(timeout=wait) if wait > 0 else self.came.get_nowait()
        except queue.Empty:
            return None

    def wait_for(self, kind, wait=5.0):
        end = time.monotonic() + wait
        while (left := end - time.monotonic()) > 0:
            m = self.get(left)
            if m and m[0] == kind:
                return m[1]
            if m and m[0] in ("lost", "srecv_stop"):
                break
        return None

    def hello(self):
        self.send("srecv")
        data = self.wait_for("info")
        if data is None or len(data) < 8:
            raise SystemExit("The calculator doesn't answer. On it, open Link, Screen Receiver, 3 Receive PC screen.")
        w, h, form, flags = struct.unpack_from("<HHHH", data)
        if (w, h, form) != (W, H, 0):
            raise SystemExit("The calculator wants pictures this program can't make (%d x %d, %d)" % (w, h, form))
        return flags

    def close(self):
        self.on = False
        self.thread.join(1)
        self.cable.close()


# --- Streaming -----------------------------------------------------------------------------------

class Newest:
    """The last picture taken: the ones nobody was ready for are gone"""
    def __init__(self):
        self.lock, self.pic, self.at = threading.Condition(), None, 0.0
        self.taken, self.took, self.how = 0, 0.0, ""       # how many, the seconds they took, with what

    def put(self, pic, at=None):
        """at: when it was taken. One that is older than the last (two threads take them) is of no use"""
        with self.lock:
            if at is not None:
                self.taken += 1
                self.took += time.monotonic() - at
                if at < self.at:
                    return
                self.at = at
            self.pic = pic
            self.lock.notify()

    def get(self, wait):
        with self.lock:
            if self.pic is None:
                self.lock.wait(wait)
            pic, self.pic = self.pic, None
            return pic


class MacScreen:
    """macOS: the system makes the picture small itself, so its millions of pixels never pass through Python"""
    how = "macOS itself"

    def __init__(self, args):
        import ctypes as c
        self.c, self.scale = c, args.scale
        self.cg = cg = c.CDLL("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics")
        self.cf = cf = c.CDLL("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation")

        class Rect(c.Structure):
            _fields_ = [(n, c.c_double) for n in "xywh"]
        self.Rect, ptr, size, u32 = Rect, c.c_void_p, c.c_size_t, c.c_uint32
        for f, back, takes in ((cg.CGGetActiveDisplayList, c.c_int32, [u32, ptr, ptr]), (cg.CGDisplayCreateImage, ptr, [u32]),
                               (cg.CGImageGetWidth, size, [ptr]), (cg.CGImageGetHeight, size, [ptr]), (cg.CGImageGetColorSpace, ptr, [ptr]),
                               (cg.CGBitmapContextCreate, ptr, [ptr, size, size, size, size, ptr, u32]),
                               (cg.CGContextSetInterpolationQuality, None, [ptr, c.c_int32]),
                               (cg.CGContextDrawImage, None, [ptr, Rect, ptr]), (cf.CFRelease, None, [ptr])):
            f.restype, f.argtypes = back, takes
        ids, n = (u32 * 32)(), u32()
        if cg.CGGetActiveDisplayList(32, ids, c.byref(n)) or not 1 <= args.monitor <= n.value:
            raise OSError("no such screen")
        self.display = ids[args.monitor - 1]

    def small(self, image):
        w, h = self.cg.CGImageGetWidth(image), self.cg.CGImageGetHeight(image)
        if not w or not h:
            raise OSError("an empty picture")
        k = (max if self.scale == "fill" else min)(W / w, H / h)
        nw, nh = (W, H) if self.scale == "stretch" else (round(w * k), round(h * k))
        out = np.zeros((H, W, 4), np.uint8)
        # 2 << 12 | 6: blue, green, red, nothing. The picture's own colour space: its numbers stay as they are
        ctx = self.cg.CGBitmapContextCreate(out.ctypes.data, W, H, 8, 4 * W, self.cg.CGImageGetColorSpace(image), 2 << 12 | 6)
        if not ctx:
            raise OSError("no room to draw in")
        self.cg.CGContextSetInterpolationQuality(ctx, 4)
        self.cg.CGContextDrawImage(ctx, self.Rect((W - nw) // 2, (H - nh) // 2, nw, nh), image)
        self.cf.CFRelease(ctx)
        return to_rgb565(out[:, :, 2::-1])

    def __call__(self):
        image = self.cg.CGDisplayCreateImage(self.display)
        if not image:
            raise OSError("no picture")
        try:
            return self.small(image)
        finally:
            self.cf.CFRelease(image)

    def close(self):
        pass


class MacStream:
    """macOS 13 and newer: screengrab_mac.swift is told of every change by the system and gives the small picture"""
    how = "macOS stream"

    @staticmethod
    def program():
        """Built beside this file the first time (Xcode's command line tools). None: it can't be"""
        import os
        import subprocess
        here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "screengrab_mac")
        source = here + ".swift"
        if os.path.exists(here) and (not os.path.exists(source) or os.path.getmtime(here) >= os.path.getmtime(source)):
            return here
        if not os.path.exists(source) or subprocess.run(["xcode-select", "-p"], capture_output=True).returncode:
            return None
        print("Building the fast screen capture, once: up to a minute.", flush=True)
        new = "%s.%d" % (here, os.getpid())
        r = subprocess.run(["xcrun", "swiftc", "-O", "-target", os.uname().machine + "-apple-macos13.0", source, "-o", new],
                           capture_output=True, text=True)
        if r.returncode:
            print("It can't be built, so the slower way is used:\n" + r.stderr[-400:], flush=True)
            return None
        os.replace(new, here)
        return here

    def __init__(self, args, program=None):
        import subprocess
        program = program or self.program()
        if not program:
            raise OSError("no fast capture")
        self.p = subprocess.Popen([program, str(args.monitor), str(max(1, round(args.fps))), args.scale],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def __call__(self):
        """Waits for the next one: a screen that stands still sends none"""
        data = self.p.stdout.read(2 * PIXELS)
        if len(data) < 2 * PIXELS:
            raise OSError(self.p.stderr.read().decode(errors="replace").strip() or "the fast capture ended")
        return np.frombuffer(data, ">u2")

    def close(self):
        self.p.kill()
        self.p.wait()


class MssScreen:
    how = "mss"

    def __init__(self, args):
        import mss
        from PIL import Image
        self.Image, self.scale = Image, args.scale
        self.sct = (getattr(mss, "MSS", None) or mss.mss)()
        if not 0 <= args.monitor < len(self.sct.monitors):
            raise ValueError("--monitor: 0 (all) to %d" % (len(self.sct.monitors) - 1))
        self.monitor = self.sct.monitors[args.monitor]

    def __call__(self):
        shot = self.sct.grab(self.monitor)
        return to_rgb565(np.asarray(shrink(self.Image.frombytes("RGB", shot.size, shot.bgra, "raw", "BGRX"), self.scale)))

    def close(self):
        self.sct.close()


def open_screen(args):
    if sys.platform == "darwin" and args.monitor and not args.mss:
        try:
            screen = MacScreen(args)
            screen()
            return screen
        except Exception:               # (a macOS without it)
            pass
    return MssScreen(args)


def take_pictures(newest, args, stop, turn=None):
    """turn: [a lock, when the next is due], shared by the threads that take them"""
    turn = turn or [threading.Lock(), 0.0]
    try:
        screen = open_screen(args)
        newest.how = screen.how
        try:
            while not stop.is_set():
                with turn[0]:
                    at = max(turn[1], time.monotonic())
                    turn[1] = at + 1 / args.fps
                if stop.wait(at - time.monotonic()):
                    break
                at = time.monotonic()
                newest.put(screen(), at)
        finally:
            screen.close()
    except ImportError as e:
        newest.put(SystemExit("%s is missing: pip install mss pillow" % e.name))
    except Exception as e:
        newest.put(SystemExit("Can't take pictures of the screen: %s" % e))


def take_stream(newest, args, stop, screen):
    """Every picture the system sends. If it can't, the other way takes over"""
    newest.how = screen.how

    def ended():
        stop.wait()
        screen.close()
    threading.Thread(target=ended, daemon=True).start()
    try:
        while not stop.is_set():
            pic = screen()
            newest.put(pic, time.monotonic())
    except Exception as e:
        if not stop.is_set():
            print("\nThe fast screen capture ended (%s). The slower one goes on." % e, flush=True)
            screen.close()
            start_pictures(newest, args, stop, False)


def start_pictures(newest, args, stop, stream=True):
    """Two threads: while one waits for the system or makes its picture small, the other has begun"""
    if stream and sys.platform == "darwin" and args.monitor and not args.mss and not args.shots:
        try:
            screen = MacStream(args)
        except OSError:
            pass
        else:
            threading.Thread(target=take_stream, args=(newest, args, stop, screen), daemon=True).start()
            return
    turn = [threading.Lock(), 0.0]
    for _ in range(2):
        threading.Thread(target=take_pictures, args=(newest, args, stop, turn), daemon=True).start()


def capture(args, seconds=5):
    """--capture: this computer's part alone. The pictures are looked at here and thrown away"""
    print("Taking pictures of the screen for %d seconds each way. Move a window or play a video meanwhile." % seconds, flush=True)
    ways = [(False, False), (False, True), (True, True)] if sys.platform == "darwin" and args.monitor and not args.mss else [(True, True)]
    for args.mss, args.shots in ways:
        newest, stop, last, new = Newest(), threading.Event(), None, 0
        start_pictures(newest, args, stop)
        first = newest.get(5)           # (starting it is not counted)
        if isinstance(first, BaseException):
            raise first
        taken, took, end = newest.taken, newest.took, time.monotonic() + seconds
        while time.monotonic() < end:
            pic = newest.get(0.05)
            if isinstance(pic, BaseException):
                raise pic
            if pic is not None:
                new += last is not None and not np.array_equal(pic, last)
                last = pic
        stop.set()
        n, each = newest.taken - taken, ""
        if newest.how != MacStream.how:
            each = ", %4.0f ms each" % (1000 * (newest.took - took) / max(1, n))
        print("%-13s %5.1f pictures/s, %5.1f of them a second were new%s" % (newest.how, n / seconds, new / seconds, each), flush=True)
        time.sleep(0.5)


class Sender:
    """Pictures to the calculator, changes only"""
    def __init__(self, link, flags):
        self.link, self.areas, self.quick = link, (flags & AREAS) == AREAS, bool(flags & QUICK)
        self.there = None               # what the calculator has once all that was sent is shown
        self.meant = None               # the picture that stands for: not the same where blocks went
        self.changed = np.zeros(BW * BH)        # when each block did
        self.most = 96 * 1024           # bytes of a picture: more goes as blocks
        self.number = self.shown = self.bytes = 0
        self.waiting = []               # number, bytes, a new picture: on their way
        self.last = 0.0
        self.over = None

    def answers(self, wait=0.0):
        while m := self.link.get(wait):
            wait = 0.0
            kind, data = m
            if kind == "ready" and len(data) >= 4:
                number, state = struct.unpack_from(">HH", data)
                sent = {n: (size, new) for n, size, new in self.waiting}
                if number in sent:
                    self.waiting = self.waiting[[n for n, _, _ in self.waiting].index(number) + 1:]
                    if len(data) >= 12 and sent[number][0] > 8192 and not state:
                        us = sum(struct.unpack_from(">II", data, 4))
                        # what takes it AIM, changing slowly: one slow picture says little
                        self.most = min(200000, max(16384, 0.8 * self.most + 0.2 * sent[number][0] * AIM / max(us, 1)))
                if state:
                    self.there = None   # it needs a whole one
                elif number in sent:
                    self.shown += sent[number][1]
            elif kind == "info":
                self.there = None
            elif kind in ("srecv_stop", "lost"):
                self.over = "The calculator ended it." if kind == "srecv_stop" else "The cable is out (%s)." % data.decode()

    def free(self):
        return len(self.waiting) < ON_THE_WAY

    def send(self, pic):
        """pic None: only a sign of life"""
        if not self.areas:              # the first version of the calculator's side: whole pictures
            if pic is not None:
                self.link.send("frame", pic.tobytes())
                self.shown += 1
                self.bytes += 2 * PIXELS
        elif pic is None:
            self._area(0, b"", False)
        elif not self.quick:
            if self.there is None or not np.array_equal(pic, self.there):
                self._area(WHOLE if self.there is None else 0, encode(pic, self.there))
                self.there = self.meant = pic
        elif self.there is None:
            pieces, flags = encode(pic), WHOLE
            self.there = pic
            if len(pieces) > self.most:
                pieces, got = encode_blocks(pic, np.ones(BW * BH, bool))
                self.there, flags = from_blocks(got), WHOLE | BLOCKS
            self.meant = pic
            self.changed[:] = time.monotonic()
            self._area(flags, pieces)
        elif not np.array_equal(pic, self.meant):
            self._changes(pic)

    def _changes(self, pic):
        now, pieces, there, meant = time.monotonic(), b"", self.there, self.meant
        if m := find_move(pic, meant):
            x, y, w, h, sy = m
            pieces = struct.pack(">7H", 0xc001, x, y, w, h, x, sy)
            there, meant = moved(there, m), moved(meant, m)
            self.changed.reshape(BH, BW)[y // 4:(y + h + 3) // 4, x // 4:(x + w + 3) // 4] = now
        new = (in_blocks(pic) != in_blocks(meant)).any(1)
        self.changed[new] = now
        aim = in_blocks(there).copy()
        aim[new] = in_blocks(pic)[new]
        exact, flags = encode(from_blocks(aim), there), 0
        if len(exact) > self.most:
            exact, got = encode_blocks(pic, new)
            aim[new], flags = got, BLOCKS
        self.there, self.meant = from_blocks(aim), pic
        self._area(flags, pieces + exact)
        if self.free():                 # something moves all the time: the rest still comes right, a little at a time
            self.put_right(16384)

    def put_right(self, most=None):
        """What went as blocks and keeps still now, exactly. True: something was sent"""
        if not self.areas or self.there is None or self.there is self.meant:
            return False
        wrong = (in_blocks(self.there) != in_blocks(self.meant)).any(1)
        still = np.flatnonzero(wrong & (self.changed <= time.monotonic() - STILL))
        if not len(still):
            return False
        still = still[:int((most or self.most) / 34)]       # 16 pixels and a count, at worst
        aim = in_blocks(self.there).copy()
        aim[still] = in_blocks(self.meant)[still]
        aim = from_blocks(aim)
        self._area(0, encode(aim, self.there), False)
        self.there = aim
        return True

    def _area(self, flags, pieces, new=True):
        data = packet(self.number, flags, pieces)
        self.waiting.append((self.number & 0xffff, len(data), new))
        self.number += 1
        self.link.send("area", data)
        self.bytes += len(data)
        self.last = time.monotonic()


def stream(link, flags, args, newest):
    s = Sender(link, flags)
    held, told, shown, sent, taken, took = None, time.monotonic(), 0, 0, 0, 0.0
    while not s.over:
        s.answers(0.0 if s.free() else 0.05)
        if s.free():
            pic = newest.get(0.02)
            if isinstance(pic, BaseException):
                raise pic
            if pic is not None:
                held = pic
            if pic is not None or (s.there is None and held is not None):
                s.send(held)
            elif s.put_right():
                pass
            elif time.monotonic() - s.last > EVERY:
                s.send(None)
        now = time.monotonic()
        if now - told >= 2:
            n, secs = newest.taken - taken, newest.took - took
            each = "" if newest.how == MacStream.how else ", %.0f ms each" % (1000 * secs / max(n, 1))
            print("\r%5.1f pictures/s %7.0f KB/s   (%s: %.0f new pictures/s%s)   "
                  % ((s.shown - shown) / (now - told), (s.bytes - sent) / (now - told) / 1024, newest.how, n / (now - told), each),
                  end="", flush=True)
            told, shown, sent, taken, took = now, s.shown, s.bytes, taken + n, took + secs
    print("\n" + s.over)


# --- --speed -------------------------------------------------------------------------------------

def speed_scenes():
    """name, first picture, the ones after it"""
    rng = np.random.default_rng(1)
    noise = lambda: rng.integers(0, 65536, PIXELS, np.uint16).astype(">u2")
    flat = lambda c: np.full(PIXELS, c, ">u2")
    page = np.full((H + 200, W), 0xffff, ">u2")
    for y in range(4, H + 190, 14):             # lines of something like text
        page[y:y + 9, 8:300] = np.where(rng.random((9, 292)) < 0.35, 0, 0xffff)
    small = []
    for i in range(20):
        p = flat(0xffff).reshape(H, W)
        p[100:112, 20 + 8 * i:26 + 8 * i] = 0
        small.append(p.reshape(-1))
    part = []
    base = flat(0xffff)
    for i in range(12):
        p = base.copy().reshape(H, W)
        p[60:150, 100:260] = noise()[:90 * 160].reshape(90, 160)
        part.append(p.reshape(-1))
    return [("every pixel new", flat(0), [noise() for _ in range(8)]),
            ("one colour", flat(0), [flat(0xf800 if i & 1 else 0x001f) for i in range(16)]),
            ("scrolling text", page[:H].reshape(-1), [page[4 * i:4 * i + H].reshape(-1) for i in range(1, 17)]),
            ("video 160 x 90", base, part),
            ("typing", flat(0xffff), small)]


class Held:
    """Stands for the link: keeps what a Sender would send"""
    def __init__(self):
        self.parts = []

    def send(self, kind, data):
        self.parts.append(data)

    def take(self):
        parts, self.parts = self.parts, []
        return parts


def speed(link, flags):
    lines = []

    def say(s):
        print(s, flush=True)
        lines.append(s)

    if not flags & SPEED:
        raise SystemExit("This CG100+ has no speed test: it needs the newer Screen Receiver (Receive).")
    say("CG100+ Screen Receiver (Receive): speed")
    say("\nThe cable alone")
    for size in (1000, 16000, 177000):
        t, us, n = time.monotonic(), 0, 8
        for _ in range(n):
            link.send("speed", bytes(size))
            back = link.wait_for("speedr")
            if back is None:
                raise SystemExit("No answer in the speed test")
            us += struct.unpack(">II", back)[1]
        t = time.monotonic() - t
        say("%7d bytes  %7.0f KB/s on the calculator, %7.0f KB/s with the way there and back"
            % (size, size * n / 1024 / max(us / 1e6, 1e-9), size * n / 1024 / t))
    for title, known in (("Pictures, exactly", flags & ~QUICK), ("Pictures, as streamed", flags)):
        say("\n%-22s KB each   reading ms   rest ms   pictures/s" % title)
        for name, first, rest in speed_scenes():
            s, reading, work, size, t = Sender(Held(), known), 0, 0, 0, 0.0
            tries, i = 0, 0
            pics = [first] + rest
            while i < len(pics):
                s.waiting = []
                s.send(pics[i])
                parts, state = s.link.take(), 0
                for data in parts:
                    t0 = time.monotonic()
                    link.send("area", data)
                    back = link.wait_for("ready")
                    took = time.monotonic() - t0
                    if back is None:
                        raise SystemExit("No answer in the speed test")
                    _, state, a, b = struct.unpack(">HHII", back)
                    if state:           # it was still on its waiting page
                        break
                    if i:
                        reading, work, size, t = reading + a, work + b, size + len(data), t + took
                if state:
                    s.there, tries = None, tries + 1
                    if tries > 50:
                        raise SystemExit("The calculator refuses the pictures")
                    time.sleep(0.05)
                    continue
                i += 1
            n = len(rest)
            say("%-22s %7.1f %12.1f %9.1f %12.1f" % (name, size / n / 1024, reading / n / 1000, work / n / 1000, n / max(t, 1e-9)))
        if not flags & QUICK:
            break
    return "\n".join(lines) + "\n"


def main():
    p = argparse.ArgumentParser(description="The computer's screen on a CG100+ calculator (Link, Screen Receiver, 3 Receive PC screen)")
    p.add_argument("--fps", type=float, default=60, help="pictures a second at most (60)")
    p.add_argument("--monitor", type=int, default=1, help="0 all, 1 the main one (1)")
    p.add_argument("--scale", choices=["fit", "fill", "stretch"], default="fit")
    p.add_argument("--device", help="bus:address, with several calculators")
    p.add_argument("--mss", action="store_true", help="take the pictures with mss also on a Mac")
    p.add_argument("--shots", action="store_true", help="screenshots one by one, not the fast capture (Mac)")
    p.add_argument("--capture", action="store_true", help="only how fast this computer takes pictures of its screen: no calculator needed")
    p.add_argument("--speed", action="store_true", help="the speed test instead")
    args = p.parse_args()
    if args.fps <= 0:
        p.error("--fps must be above 0")
    if args.capture:
        return capture(args)
    link, stop = Link(Usb(args.device)), threading.Event()
    try:
        flags = link.hello()
        if args.speed:
            text = speed(link, flags)
            with open("screenrecv_speed.txt", "w") as f:
                f.write(text)
            print("\nSaved in screenrecv_speed.txt")
        else:
            newest = Newest()
            start_pictures(newest, args, stop)
            print("The screen is on the calculator. Ctrl+C here or BACK there ends it.")
            stream(link, flags, args, newest)
    except KeyboardInterrupt:
        print()
    finally:
        stop.set()
        try:
            link.send("srecv_stop")
        except Exception:
            pass
        link.close()


if __name__ == "__main__":
    sys.exit(main())
