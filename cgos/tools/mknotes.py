#!/usr/bin/env python3
"""V210NOTES: Notes' cell for HOME (assets/home_notes.png), drawn on the same grid as Link's (mklink.py): a notebook, its rings, a heading and lines.
Run tools/mkpacked.py after it. tools/mknotes.py [FILE.png]: the picture elsewhere, for a preview"""
import os, sys
from mklink import Pic, cell, HERE


def notes():
    p = Pic()
    p.box(30, 8, 63, 38, '.', 1)
    p.rect(35, 10, 36, 36, 'B')
    for y in (12, 18, 24, 30):              # the rings
        p.rect(27, y, 32, y + 2, 'N')
        p.rect(28, y + 1, 31, y + 1, '.')
    p.rect(41, 14, 56, 16, 'O')
    for y, x in ((21, 58), (26, 58), (31, 51)):
        p.rect(41, y, x, y + 1, 'N')
    return p


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', 'assets', 'home_notes.png')
    cell(notes()).save(out)
