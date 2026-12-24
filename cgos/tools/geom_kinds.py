#!/usr/bin/env python3
"""V110GEOM: the measurement box's kind pictures (its tab and its palette, LEFT to "^" and OK), cut from
cgemu OS 02.20 frames of the palette in tests/v101geom_ref: 44 x 40 each, one under the other in
assets/geom_kinds.png, in geom.c's MI_ order. A lit cell (the palette's choice) is turned back:
black and white swap, cyan is blue again.
Run: python3 tools/geom_kinds.py"""
import os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, '..', 'tests', 'v101geom_ref')
# (frame, row, column, the palette's rows, lit)
CUT = [('pk_ang2', 1, 0, 2, 0),     # length
       ('pk_seg', 0, 1, 2, 0),      # slope
       ('pk_seg', 0, 2, 2, 0),      # X+Y: equation, a vector's components
       ('pk_seg', 1, 0, 2, 0),      # label
       ('pk_pt', 0, 0, 1, 1),       # X,Y
       ('pk_circ', 0, 0, 2, 1),     # radius
       ('pk_circ', 0, 1, 2, 0),     # 2 pi r
       ('pk_circ', 0, 2, 2, 0),     # area
       ('pk_poly2', 0, 0, 1, 0),    # perimeter
       ('pk_ang2', 0, 0, 2, 1),     # angle
       ('pk_ang2', 0, 1, 2, 0),     # supplementary angle
       ('pk_ang2', 0, 2, 2, 0),     # congruent
       ('pk_ptseg', 0, 1, 1, 0)]    # a point and a line: on it?
UNLIT = {(0, 0, 0): (248, 252, 248), (248, 252, 248): (0, 0, 0), (0, 252, 248): (0, 0, 248)}
out = Image.new('RGB', (44, 40 * len(CUT)), (248, 252, 248))
for i, (f, r, c, rows, lit) in enumerate(CUT):
    im = Image.open(os.path.join(REF, f + '.png')).convert('RGB')
    y0 = 160 - 41 * rows + 41 * r
    x0 = 12 + 45 * c
    cell = im.crop((x0, y0, x0 + 44, y0 + 40))
    if lit:
        cell.putdata([UNLIT.get(p, p) for p in cell.getdata()])
    out.paste(cell, (0, 40 * i))
out.save(os.path.join(HERE, '..', 'assets', 'geom_kinds.png'))
