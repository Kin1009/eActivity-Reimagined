#!/usr/bin/env python3
"""V200ANIM: a power-off or start-up animation of your own for CG100+, from a GIF or a folder of PNGs (docs/ANIMATIONS.md).

    python3 mkanim.py my.gif POWEROFF.CGA              a GIF (its own speed)
    python3 mkanim.py frames/ STARTUP.CGA --fps 25     a folder of pictures, in the order of their names
    python3 mkanim.py picture.png POWEROFF.CGA         one still picture

    --fps N     pictures a second (a GIF: instead of its own speed)
    --fit       larger or smaller to fill the screen (396 x 224); else a picture that is too big is made smaller
    --bg RRGGBB the colour behind see-through parts (black)

Copy the file into the calculator's "My files" folder, then choose Your Own in System > Display Settings. An animation is
2 seconds and 400 KB at most. Needs Python 3 and Pillow. The format is described in src/offstyle.c."""
import argparse, os, struct, sys
from PIL import Image, ImageSequence
W, H, MAX_MS, MAX_BYTES = 396, 224, 2000, 400 * 1024


def words(px, was):
    """a frame as words: 2 << 14 | n as before, 1 << 14 | n and a colour, n and n pixels"""
    out, i, n, lit = [], 0, len(px), None
    while i < n:
        same = 0
        while was and i + same < n and same < 0x3fff and px[i + same] == was[i + same]: same += 1
        run = 1
        while i + run < n and run < 0x3fff and px[i + run] == px[i]: run += 1
        if same >= 2 or same == n - i:
            out += [2 << 14 | same]; i += same; lit = None
        elif run >= 3:
            out += [1 << 14 | run, px[i]]; i += run; lit = None
        else:
            if lit is None or out[lit] == 0x3fff: lit = len(out); out.append(0)
            out[lit] += 1; out.append(px[i]); i += 1
    return out


def pack(frames, w, h, per):
    """frames: lists of w x h RGB565 numbers"""
    b, was = bytearray(), None
    for f in frames:
        o = words(f, was)
        b += struct.pack('>I%dH' % len(o), 2 * len(o), *o)
        was = f
    return struct.pack('>4sBBHHHHHI', b'CGAN', 1, 0, w, h, len(frames), per, 0, 20 + len(b)) + bytes(b)


def rgb565(im):
    d = im.convert('RGB').tobytes()
    return [(d[i] >> 3) << 11 | (d[i + 1] >> 2) << 5 | d[i + 2] >> 3 for i in range(0, len(d), 3)]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('source'); ap.add_argument('out')
    ap.add_argument('--fps', type=float); ap.add_argument('--fit', action='store_true'); ap.add_argument('--bg', default='000000')
    a = ap.parse_args()
    if os.path.isdir(a.source):
        names = sorted(n for n in os.listdir(a.source) if n.lower().endswith(('.png', '.jpg', '.jpeg', '.bmp')))
        if not names: sys.exit('no pictures in ' + a.source)
        ims, ms = [Image.open(os.path.join(a.source, n)).convert('RGBA') for n in names], [40] * len(names)
    else:
        g = Image.open(a.source)
        ims, ms = [], []
        for f in ImageSequence.Iterator(g):
            ims.append(f.convert('RGBA')); ms.append(f.info.get('duration') or 40)
    if a.fps: ms = [1000 / a.fps] * len(ims)
    total = sum(ms)
    # one time for every frame: the calculator shows at most one every 16 ms
    per = max(16, round(min(ms))) if len(ims) > 1 else 16
    if total > MAX_MS and len(ims) > 1:
        print('%.1f s: only its first 2 seconds are used' % (total / 1000)); total = MAX_MS
    n = max(1, int(total // per)) if len(ims) > 1 else 1
    if n > MAX_MS // per: n = MAX_MS // per
    ends, t = [], 0
    for m in ms: t += m; ends.append(t)
    pick = [next((i for i, e in enumerate(ends) if e > k * per), len(ims) - 1) for k in range(n)]
    w, h = ims[0].size
    if a.fit or w > W or h > H:
        s = min(W / w, H / h); w, h = max(1, round(w * s)), max(1, round(h * s))
    bg = tuple(int(a.bg[i:i + 2], 16) for i in (0, 2, 4)) + (255,)
    done = {}
    for i in set(pick):
        im = Image.new('RGBA', ims[0].size, bg)
        im.alpha_composite(ims[i].resize(ims[0].size) if ims[i].size != ims[0].size else ims[i])
        done[i] = rgb565(im if im.size == (w, h) else im.resize((w, h), Image.LANCZOS))
    b = pack([done[i] for i in pick], w, h, per)
    if len(b) > MAX_BYTES:
        sys.exit('%d KB: the calculator takes 400 KB at most. Fewer pictures (--fps 15), a smaller one or plainer colours.' % (len(b) // 1024))
    name = os.path.basename(a.out).upper()
    if name not in ('POWEROFF.CGA', 'STARTUP.CGA'):
        print('Note: the calculator looks for POWEROFF.CGA or STARTUP.CGA')
    open(a.out, 'wb').write(b)
    print('%s: %d x %d, %d frames of %d ms (%.2f s), %d KB' % (a.out, w, h, n, per, n * per / 1000, (len(b) + 1023) // 1024))


if __name__ == '__main__':
    main()
