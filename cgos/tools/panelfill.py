#!/usr/bin/env python3
"""V110POLISH: the popups' panels (assets/raw/pop_panel.bin, err_panel.bin: 2 bits a pixel, 0 not the panel's, 1 white,
2 black, 3 the warning sign's red) were measured over Casio's dimmed screens, where a black pixel of the frame on a
black dot, or on the black tab bar, cannot be told from what is behind: those were left "not the panel's". They are
black in Casio's colours, but in a theme the screen behind is dimmed in its own colours, and the frame's sides came
out dashed and its lower right corner grey. This completes the two frames (again: no change):
 - the list popup's lower right corner is the error panel's (the same frame, whole there);
 - a pixel of the frame's border between two black ones, across or down, is black.
    python3 tools/panelfill.py && python3 tools/mkraw.py"""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W = 331
def load(n, h):
    d = open(os.path.join(ROOT, 'assets', 'raw', n + '.bin'), 'rb').read()
    return [[(d[(r * W + c) >> 2] >> (6 - 2 * ((r * W + c) & 3))) & 3 for c in range(W)] for r in range(h)], len(d)
def save(n, g, size):
    d = bytearray(size)
    for r, row in enumerate(g):
        for c, v in enumerate(row):
            d[(r * W + c) >> 2] |= v << (6 - 2 * ((r * W + c) & 3))
    open(os.path.join(ROOT, 'assets', 'raw', n + '.bin'), 'wb').write(bytes(d))
def fill(g):
    h = len(g); n = 0
    while True:
        todo = [(r, c) for r in range(h) for c in range(W) if g[r][c] == 0
                and ((0 < c < W - 1 and g[r][c - 1] == 2 and g[r][c + 1] == 2) or (0 < r < h - 1 and g[r - 1][c] == 2 and g[r + 1][c] == 2))]
        for r, c in todo: g[r][c] = 2
        n += len(todo)
        if not todo: return n
err, el = load('err_panel', 84)
pop, pl = load('pop_panel', 168)
print('err_panel', fill(err))
k = 0
for r in range(158, 168):
    e = err[r - 84]
    last = max(c for c in range(W) if e[c])
    for c in range(20, last + 1):
        if pop[r][c] == 0: pop[r][c] = 2 if e[c] == 2 or r >= 164 else e[c]; k += 1
print('pop_panel', k, '+', fill(pop))
save('err_panel', err, el); save('pop_panel', pop, pl)
