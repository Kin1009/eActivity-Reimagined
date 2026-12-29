#!/usr/bin/env python3
"""V200KINFIX: Link's pictures: its icon, and the ones on its screen.

The icon is drawn on the grid of Casio's HOME icons (measured on home_cells.png: a picture about 38 x 28
in rows 9 to 37 of the 92 x 64 cell, outlines of 2 px, no grey, one blue and one orange, the lit cell's colours white,
light blue and amber). Three ideas; LINK picks the one that is used (Sayer may choose another: change the letter, run it,
then tools/mkpacked.py):
    a  a USB plug        b  the calculator and its cable        c  two ends, joined
    tools/mklink.py              writes assets/home_link.png: the cell, over the cell when lit; and assets/link_pics.png:
                                 USB Flash, OS Update, Screen Receiver (84 x 28, plain then lit), the cable's three states (84 x 24)
    tools/mklink.py DIR          ... and every idea's cell into DIR (link-a.png ...), for the previews"""
import os, sys
from PIL import Image
LINK = 'a'
HERE = os.path.dirname(os.path.abspath(__file__))
#            page       navy        blue        orange
PLAIN = {'.': 'f8fcf8', 'N': '082888', 'B': '006ce8', 'O': 'f05400'}
LIT = {'.': '000000', 'N': 'f8fcf8', 'B': '98d0f8', 'O': 'f8a018'}
W, H = 92, 44


class Pic:
    def __init__(self, w=W, h=H):
        self.w, self.h = w, h
        self.p = [['.'] * w for _ in range(h)]

    def rect(self, x0, y0, x1, y1, c, cut=0):
        """x0..x1, y0..y1 with both ends; cut: that many px off each corner, a step a row"""
        for y in range(y0, y1 + 1):
            e = min(y - y0, y1 - y)
            i = max(0, cut - e)
            for x in range(x0 + i, x1 - i + 1):
                self.p[y][x] = c

    def box(self, x0, y0, x1, y1, fill, cut=1, line=2):
        """a filled shape with Casio's 2 px navy outline"""
        self.rect(x0, y0, x1, y1, 'N', cut)
        self.rect(x0 + line, y0 + line, x1 - line, y1 - line, fill, max(0, cut - 1))

    def cable(self, *pts, c='N', w=3):
        """w px wide, along rows and columns, its corners rounded"""
        pts = list(pts)
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            self.rect(min(ax, bx), min(ay, by), max(ax, bx) + w - 1, max(ay, by) + w - 1, c)
        for (ax, ay), (bx, by), (cx, cy) in zip(pts, pts[1:], pts[2:]):
            # the outer corner off, the inner one filled
            sx = 1 if (ax - bx) + (cx - bx) > 0 else -1
            sy = 1 if (ay - by) + (cy - by) > 0 else -1
            ox, oy = (bx if sx > 0 else bx + w - 1), (by if sy > 0 else by + w - 1)
            for i in range(2):
                for j in range(2 - i):
                    self.p[oy + sy * j][ox + sx * i] = '.'
            self.p[oy + sy * w][ox + sx * w] = c


def usb_shell(p, x0, y0, x1, y1, windows):
    p.box(x0, y0, x1, y1, '.', 0)
    for x, y in windows:
        p.rect(x, y, x + 2, y + 2, 'N')


def a():
    p = Pic()
    p.cable((26, 22), (20, 22), (20, 34), (64, 34))
    usb_shell(p, 49, 14, 65, 28, [(56, 17), (56, 23)])
    p.box(28, 11, 50, 31, 'B', 2)
    p.rect(25, 19, 28, 25, 'N')
    p.rect(34, 16, 35, 26, '.')
    p.rect(38, 16, 39, 26, '.')
    return p


def b():
    p = Pic()
    p.cable((42, 12), (57, 12), (57, 18))
    p.box(24, 9, 43, 38, '.', 1)
    p.rect(28, 13, 39, 19, 'B')
    for r in range(3):
        for k in range(3):
            p.rect(28 + 5 * k, 23 + 4 * r, 29 + 5 * k, 24 + 4 * r, 'N')
    p.box(51, 18, 65, 30, 'O', 1)
    usb_shell(p, 53, 29, 63, 38, [])
    p.rect(56, 33, 57, 34, 'N')
    p.rect(59, 33, 60, 34, 'N')
    return p


def c():
    p = Pic()
    p.cable((16, 22), (26, 22))
    p.cable((64, 22), (74, 22))
    p.box(24, 13, 41, 33, 'B', 3)
    p.box(50, 13, 67, 33, 'O', 3)
    p.rect(42, 17, 46, 19, 'N')
    p.rect(42, 27, 46, 29, 'N')
    return p


IDEAS = {'a': a, 'b': b, 'c': c}


def calculator(p, x, y, w, h, screen):
    """small, as in idea b: the screen, and keys where there is room"""
    p.box(x, y, x + w - 1, y + h - 1, '.', 1)
    p.rect(x + 4, y + 4, x + w - 5, y + 4 + h // 5, screen)
    for ky in range(y + 4 + h // 5 + 4, y + h - 5, 4):
        for kx in range(x + 4, x + w - 5, 4):
            p.rect(kx, ky, kx + 1, ky + 1, 'N')


ROW = 28                        # the picture of a row of Link's list (usblink.c's PIC_H)


def arrow(p, x, y, s=1):
    """orange, 14 px long, its tip at x; s: 1 to the right, -1 to the left"""
    p.rect(min(x - 13 * s, x - 6 * s), y, max(x - 13 * s, x - 6 * s), y + 3, 'O')
    for i in range(6):
        p.rect(x - i * s, y + 1 - i, x - i * s, y + 2 + i, 'O')


def flash():
    """USB Flash: the calculator's files on the computer: a folder both ways"""
    p = Pic(84, ROW)
    calculator(p, 8, 2, 16, 24, 'B')
    for x0, x1, tip, s in ((32, 42, 45, 1), (35, 45, 32, -1)):
        y = 9 if s > 0 else 17
        p.rect(x0, y, x1, y + 1, 'N')
        for i in range(4):
            x = tip - i * s
            p.rect(x, y - i, x, y + 1 + i, 'N')
    p.rect(53, 4, 62, 8, 'N', 1)
    p.box(53, 6, 76, 23, 'O', 1)
    return p


def update():
    """OS Update: something new put in the calculator: an arrow into it"""
    p = Pic(84, ROW)
    calculator(p, 55, 2, 16, 24, 'B')
    p.rect(21, 12, 37, 15, 'O')
    for i in range(8):
        x = 45 - i
        p.rect(x, 13 - i, x, 14 + i, 'O')
    return p


def screen():
    """Screen Receiver: a screen on the other one, either way: an arrow each way"""
    p = Pic(84, ROW)
    calculator(p, 8, 2, 16, 24, 'B')
    arrow(p, 44, 5)
    arrow(p, 31, 18, -1)
    p.box(53, 4, 76, 19, 'B', 1)
    p.rect(49, 22, 80, 24, 'N', 1)
    return p


def state(n):
    """the cable: 0 its end hangs free, 1 in, 2 in and a computer answers"""
    p = Pic(84, 24)
    p.box(4, 2, 17, 21, '.', 1)
    p.rect(8, 6, 13, 9, 'B')
    for kx in (8, 12):
        for ky in (12, 16):
            p.rect(kx, ky, kx + 1, ky + 1, 'N')
    p.box(56, 2, 79, 16, 'B' if n == 2 else '.', 1)
    p.rect(52, 18, 83, 20, 'N', 1)
    if n == 0:
        p.rect(18, 11, 25, 12, 'N')
        p.box(26, 7, 35, 16, 'O', 1)
        p.rect(36, 9, 39, 10, 'N')
        p.rect(36, 13, 39, 14, 'N')
    else:
        p.rect(18, 11, 55, 12, 'N')
        p.box(31, 7, 42, 16, 'O', 1)
    return p


def picture(pics):
    """(picture, lit) one under the other"""
    im = Image.new('RGB', (84, sum(p.h for p, _ in pics)), rgb(PLAIN['.']))
    y0 = 0
    for p, lit in pics:
        for y in range(p.h):
            for x in range(p.w):
                im.putpixel((x, y0 + y), rgb((LIT if lit else PLAIN)[p.p[y][x]]))
        y0 += p.h
    return im


def rgb(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def cell(pic, name=True):
    """the 92 x 128 picture: the cell over the lit one, the name as Casio's (home.c draws it: the narrow font)"""
    im = Image.new('RGB', (W, 128), rgb(PLAIN['.']))
    for y in range(H):
        for x in range(W):
            im.putpixel((x, y), rgb(PLAIN[pic.p[y][x]]))
    for y in range(5, 43):                      # the lit tile: rows 5 to 42, x 6 to 85, its corners over 3 rows
        i = max(0, 3 - (y - 5), 3 - (42 - y))
        for x in range(6 + i, 86 - i):
            im.putpixel((x, 64 + y), rgb(LIT[pic.p[y][x]]))
    return im


if __name__ == '__main__':
    out = os.path.join(HERE, '..', 'assets')
    cell(IDEAS[LINK]()).save(os.path.join(out, 'home_link.png'))
    rows = [flash(), update(), screen()]
    picture([(p, lit) for p in rows for lit in (0, 1)] + [(state(n), 0) for n in range(3)]).save(os.path.join(out, 'link_pics.png'))
    if len(sys.argv) > 1:
        os.makedirs(sys.argv[1], exist_ok=True)
        for k, f in IDEAS.items():
            cell(f()).save(os.path.join(sys.argv[1], 'link-%s.png' % k))
