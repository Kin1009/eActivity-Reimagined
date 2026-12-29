#!/usr/bin/env python3
"""A CG100+ calculator's screen in a window: the computer's end of Link > Screen Receiver > Our software (faster).

    pip install pyusb pillow numpy        (and libusb: "brew install libusb", "apt install libusb-1.0-0", Windows: Zadig)
    python3 tools/screenview_pc.py            until the window is closed; the calculator may be plugged in later, or again
    python3 tools/screenview_pc.py --count    pictures and bytes a second too, on the terminal

In the window: 1 to 5 its size, F the whole screen, S saves a picture, Esc or Q ends. CASIO's Screen Receiver is not needed; it is the other
choice on the calculator. The messages are described in lib/scrfast.h, the pieces of a picture in cgos/src/recvproto.h.
"""
import argparse
import struct
import sys
import threading
import time

import numpy as np

from screenrecv_pc import H, HEAD, PIXELS, VERSION, W, Usb, message

FIRST, LAST = 1, 2              # "area"'s flags
PIXEL, SAME, KEEP = 0, 1, 2
HELLO = 1.0                     # seconds between two "cgview" while nothing answers


def _colours():
    c = np.arange(65536)
    r, g, b = c >> 11, c >> 5 & 63, c & 31
    return np.stack([r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2], 1).astype(np.uint8)


COLOURS = _colours()


def put_pieces(pic, data):
    """The pieces of a message into pic, W x H pixels in one row. False: not pieces, or outside of it"""
    if len(data) % 2:
        return False
    w = np.frombuffer(data, ">u2").astype(np.uint16)
    i, at, end = 0, 0, len(w)
    while i < end:
        v = int(w[i])
        i += 1
        what, n = v >> 14, (v & 0x3fff) + 1
        if what < 3 and at + n > PIXELS:
            return False
        if what == KEEP:
            at += n
        elif what == SAME:
            if i >= end:
                return False
            pic[at:at + n] = w[i]
            i += 1
            at += n
        elif what == PIXEL:
            if i + n > end:
                return False
            pic[at:at + n] = w[i:i + n]
            i += n
            at += n
        elif v == 0xC001:
            if i + 6 > end:
                return False
            x, y, cw, ch, sx, sy = (int(k) for k in w[i:i + 6])
            i += 6
            if max(x, sx) + cw > W or max(y, sy) + ch > H:
                return False
            p = pic.reshape(H, W)
            p[y:y + ch, x:x + cw] = p[sy:sy + ch, sx:sx + cw].copy()
        elif v != 0xC000:
            return False
    return True


class View:
    """What the calculator says -> a picture, and what to answer"""
    def __init__(self):
        self.pic = np.zeros(PIXELS, np.uint16)
        self.shown = None               # the last whole picture
        self.pictures = self.bytes = 0
        self.gap, self.at = 9.0, 0.0    # --count: the shortest time between two pictures, since it was last asked
        self.greeted = self.whole = False

    def lost(self):
        self.greeted = self.whole = False

    def feed(self, data):
        """One transfer, which is one message. -> the answer, b"": none. The rest of a message begun before we were there: nothing"""
        if len(data) < HEAD.size:
            return b""
        version, size, _, app, kind = HEAD.unpack_from(data)
        if version != VERSION or app.rstrip(b"\0") != b"cg" or size != len(data) - HEAD.size:
            return b""
        kind, data = kind.rstrip(b"\0"), data[HEAD.size:]
        if kind == b"info" and size >= 8:
            w, h, form, _ = struct.unpack_from("<HHHH", data)
            if (w, h, form) != (W, H, 0):
                raise SystemExit("The calculator sends pictures this program doesn't know (%d x %d, %d)" % (w, h, form))
            self.greeted, self.whole = True, False
        elif kind == b"area" and size >= 4 and self.greeted:
            number, flags = struct.unpack_from(">HH", data)
            self.bytes += size
            if flags & FIRST:
                self.whole = True
            if not self.whole:
                return b""
            if not put_pieces(self.pic, data[4:]):
                self.lost()             # start anew: "cgview" is said again
                return b""
            if flags & LAST:
                self.shown = self.pic.copy()
                self.pictures += 1
                t = time.monotonic()
                self.gap, self.at = min(self.gap, t - self.at), t
                return message("got", struct.pack(">H", number))
        return b""


def rgb(pic):
    return COLOURS[pic].reshape(H, W, 3)


class Cable(threading.Thread):
    """Finds the calculator, reads and answers, and does so again when it was plugged out"""
    def __init__(self, device, open_cable=Usb):
        super().__init__(daemon=True)
        self.device, self.open_cable = device, open_cable
        self.view, self.on, self.says, self.fatal = View(), True, "", None
        self.told = None

    def say(self, what):
        """In the window, and on the terminal when it is something else"""
        self.says = what
        if what and what != self.told:
            print(what, flush=True)
        self.told = what

    def run(self):
        while self.on:
            try:
                cable = self.open_cable(self.device)
            except SystemExit as e:
                self.says = str(e)
                if "missing" in self.says:
                    self.fatal = self.says
                    return
                if self.says.startswith("Another program"):
                    self.say(self.says)
                    time.sleep(0.5)
                    continue
                self.say("No calculator yet. On it: Link, Screen Receiver, Our software. Then plug in the cable.")
                time.sleep(0.5)
                continue
            except Exception as e:      # (it is just going in, or another program has it)
                self.say("The calculator is there but can't be opened: %s" % e)
                time.sleep(0.5)
                continue
            try:
                self._talk(cable)
            except SystemExit as e:
                self.fatal = str(e)
                return
            except Exception as e:
                self.say("The cable is out (%s)" % e)
            finally:
                self.view.lost()
                try:
                    cable.close()
                except Exception:
                    pass
            time.sleep(0.3)

    def _talk(self, cable):
        said, since = None, time.monotonic()
        try:                            # (its name may be refused)
            name = cable.dev.product or ""
        except Exception:
            name = ""
        if "on gint" in name:           # the link the other way has the same kind of cable
            hint = "The calculator is on Receive PC screen. Leave it with BACK and choose Our software."
        else:
            hint = "Connected, but the calculator doesn't answer. Leave Screen Receiver with BACK and choose Our software again."
        while self.on:
            if not self.view.greeted and (said is None or time.monotonic() - said > HELLO):
                late = "on gint" in name or time.monotonic() - since > 3
                self.say(hint if late else "Connected. Waiting for the calculator's first picture.")
                cable.write(message("cgview"))
                said = time.monotonic()
            answer = self.view.feed(cable.read())
            if answer:
                if self.told:
                    print("The calculator's screen is coming.", flush=True)
                self.say("")
                since = time.monotonic()
                cable.write(answer)
        cable.write(message("bye"))

    def end(self):
        self.on = False
        self.join(2)


def window(cable, scale, count):
    try:
        import tkinter as tk
    except ImportError:
        raise SystemExit("Python's tkinter is missing (macOS: brew install python-tk, Linux: apt install python3-tk)")
    from PIL import Image, ImageTk
    root = tk.Tk()
    root.title("CG100+ screen")
    root.configure(bg="black")
    label = tk.Label(root, bg="black", fg="white", bd=0, compound="center", wraplength=360)
    label.pack(expand=True, fill="both")
    now = {"scale": scale, "full": False, "seen": None, "photo": None, "at": time.monotonic(), "pictures": 0, "bytes": 0}

    def size(n):
        now["scale"], now["seen"] = n, None
        root.geometry("%dx%d" % (W * n, H * n))

    def full(on):
        now["full"], now["seen"] = on, None
        root.attributes("-fullscreen", on)

    def save():
        if cable.view.shown is not None:
            name = time.strftime("calculator-%Y%m%d-%H%M%S.png")
            Image.fromarray(rgb(cable.view.shown)).save(name)
            print("Saved", name)

    def key(e):
        k = e.keysym.lower()
        if k in ("1", "2", "3", "4", "5"):
            size(int(k))
        elif k == "f":
            full(not now["full"])
        elif k == "s":
            save()
        elif k == "escape" and now["full"]:
            full(False)
        elif k in ("escape", "q"):
            root.destroy()

    def look():
        if cable.fatal:
            root.destroy()
            return
        pic, says = cable.view.shown, cable.says
        if pic is not now["seen"] or now["photo"] is None and pic is not None:
            im = Image.fromarray(rgb(pic))
            n = now["scale"]
            if now["full"]:
                n = max(1, min(root.winfo_width() // W, root.winfo_height() // H))
            if n > 1:
                im = im.resize((W * n, H * n), Image.NEAREST)
            now["photo"], now["seen"] = ImageTk.PhotoImage(im), pic
            label.configure(image=now["photo"])
        label.configure(text=says if pic is None else "")
        root.title("CG100+ screen" + (": " + says if says and pic is not None else ""))
        t = time.monotonic()
        if count and t - now["at"] >= 1:
            v = cable.view
            n = v.pictures - now["pictures"]
            if n:                       # (a screen that stays the same sends nothing)
                gap, v.gap = v.gap, 9.0
                print("%5.1f pictures a second, %7.1f KB a second%s" % (n / (t - now["at"]), (v.bytes - now["bytes"]) / 1024 / (t - now["at"]),
                      ", %.0f ms between the two closest" % (1000 * gap) if gap < 1 else ""), flush=True)
            elif now["pictures"] != now.get("told"):
                now["told"] = now["pictures"]
                print("The calculator's screen stays the same.", flush=True)
            now.update(at=t, pictures=v.pictures, bytes=v.bytes)
        root.after(8, look)

    size(scale)
    root.bind("<Key>", key)
    look()
    root.mainloop()


def main():
    p = argparse.ArgumentParser(description="A CG100+ calculator's screen in a window (Link, Screen Receiver, Our software)")
    p.add_argument("--scale", type=int, choices=range(1, 6), default=2, help="the window's size (2)")
    p.add_argument("--device", help="bus:address, with several calculators")
    p.add_argument("--count", action="store_true", help="pictures and bytes a second, on the terminal")
    args = p.parse_args()
    cable = Cable(args.device)
    cable.start()
    try:
        window(cable, args.scale, args.count)
    except KeyboardInterrupt:
        print()
    finally:
        cable.end()
    if cable.fatal:
        raise SystemExit(cable.fatal)


if __name__ == "__main__":
    sys.exit(main())
