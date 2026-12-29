#!/usr/bin/env python3
"""V210CAS: the CAS app's cell for HOME (assets/home_cas.png), drawn on the same grid as Link's (mklink.py). A sum with a letter in it on a
page: x squared, and its answer. Run tools/mkpacked.py after it. tools/mkcas.py [FILE.png]: the picture elsewhere, for a preview"""
import os, sys
from mklink import Pic, cell, HERE

X = ['NNN...NNN', '.NNN.NNN.', '..NNNNN..', '...NNN...', '...NNN...', '..NNNNN..', '.NNN.NNN.', 'NNN...NNN']
TWO = ['.OOO.', 'O...O', '...OO', '..O..', '.O...', 'OOOOO']
DX = ['..BBBBBBB', '.BB......', '.BB......', '.BB......', 'BB.......']


def put(p, x0, y0, rows, c=None):
    for y, r in enumerate(rows):
        for x, v in enumerate(r):
            if v != '.':
                p.p[y0 + y][x0 + x] = c or v


def cas():
    p = Pic()
    p.box(27, 9, 64, 37, '.', 1)
    # the integral sign
    p.rect(37, 13, 40, 15, 'B', 1)
    p.rect(35, 14, 37, 31, 'B')
    p.rect(32, 31, 35, 33, 'B', 1)
    put(p, 43, 20, X)
    put(p, 54, 14, [r.replace('O', 'O') for r in TWO])
    p.rect(43, 32, 58, 33, 'O')
    return p


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', 'assets', 'home_cas.png')
    cell(cas()).save(out)
