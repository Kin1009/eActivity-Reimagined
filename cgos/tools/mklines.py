#!/usr/bin/env python3
"""V200SMOOTH: src/lines_tab.h: how much of a pixel lies on one side of a straight edge, exactly.
ln_area[a][d]: the edge's direction a (16 steps, level or upright to 45 degrees), d 32nds of a pixel from the pixel's middle,
on the far side; 255 is all of it. The other side is 255 less that. lines.c makes a line of any width of two edges."""
import math, os
def area(s, b):
    a = math.sqrt(1 - b * b)
    h1, h2 = (a + b) / 2, (a - b) / 2
    if s >= h1: return 1
    if s <= h2: return .5 + s / a
    return 1 - (h1 - s) ** 2 / (2 * a * b)
out = '/* made by tools/mklines.py */\nuint8_t const ln_area[16][24] = {\n'
for i in range(16):
    b = (i + .5) / 16 * math.sqrt(.5)
    out += '    { ' + ', '.join('%d' % round(255 * area(d / 32, b)) for d in range(24)) + ' },\n'
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../src/lines_tab.h'), 'w').write(out + '};\n')
