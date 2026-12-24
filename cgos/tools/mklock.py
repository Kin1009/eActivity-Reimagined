#!/usr/bin/env python3
"""The padlock of the password's pages, drawn here (no picture of anyone's), smoothed over
16 points a pixel: 42 x 52 on the lock screen, 16 x 20 on System's page (and lit).

    python3 tools/mklock.py && python3 tools/mkraw.py

assets/raw/lock_pics.bin, which mkraw.py packs: 256 colours (big-endian RGB565), then one byte a pixel, the
three pictures one after the other (lockui.c's LOCK_BIG, LOCK_ROW, LOCK_ROW_LIT say where).
"""
import os
from math import hypot

EDGE, FILL, FILL_LIT = 0xFD23, 0xFF13, 0xFD23


def inside(x, y, part):             # the shape in a 16 x 20 box
    if part == 0:                   # the shackle
        return y < 10 and 3.4 <= hypot(x - 8, min(y - 7, 0)) <= 5.6
    if part == 3:                   # the keyhole
        return hypot(x - 8, y - 13) <= 1.7 or (abs(x - 8) <= .8 and 13 <= y <= 16.6)
    x0, y0, y1, r = (1, 8.6, 19.6, 2) if part == 1 else (2.6, 10.2, 18, .8)
    x1 = 16 - x0
    if not (x0 <= x <= x1 and y0 <= y <= y1):
        return False
    return hypot(max(x0 + r - x, x - x1 + r, 0), max(y0 + r - y, y - y1 + r, 0)) <= r


def mix(a, b, t):                   # RGB565, t of 16
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) // 16
    g = ((a >> 5 & 63) * (16 - t) + (b >> 5 & 63) * t) // 16
    return r << 11 | g << 5 | ((a & 31) * (16 - t) + (b & 31) * t) // 16


def draw(s, lit):
    bg, ink = (0, 0xFFFF) if lit else (0xFFFF, 0)
    cols = [ink, EDGE, FILL_LIT if lit else FILL, 0]
    out = []
    for r in range(int(20 * s)):
        for c in range(int(16 * s + .999)):
            v = bg
            for p in range(4):
                n = sum(inside((c + (b + .5) / 4) / s, (r + (a + .5) / 4) / s, p) for a in range(4) for b in range(4))
                if n:
                    v = mix(v, cols[p], n)
            out.append(v)
    return out


pics = [('lock_big', draw(2.6, False)), ('lock_row', draw(1, False)), ('lock_row_lit', draw(1, True))]
pal = sorted({v for _, p in pics for v in p})
assert len(pal) <= 256
data = b''.join(v.to_bytes(2, 'big') for v in (pal + [0] * 256)[:256]) + bytes(pal.index(v) for _, p in pics for v in p)
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'raw', 'lock_pics.bin'), 'wb').write(data)
at = 512
for name, p in pics:
    print('%-12s at %d' % (name, at))
    at += len(p)
