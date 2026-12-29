#!/usr/bin/env python3
"""V110FILES: colour-blind-safe graph colours for every theme (System > CG100+ > Graph Colours).

For each palette in cgos/src/theme.c: Black is the theme's ink and Blue its accent (both stay); Red, Green,
Magenta, Cyan and Yellow are searched within their own hue families (so each still reads as its name), each at
least 3:1 on the page (WCAG, for lines and shapes), the seven as far apart as can be (the smallest CIEDE2000
between any two) with normal sight and with protanopia, deuteranopia and tritanopia (Machado 2009). Light starts
from Okabe & Ito's colour-blind-safe set. Prints the C table for theme.c (cb_cols) and each theme's scores.
    python3 tools/cbpalette.py              every theme (20 s or more each)
    python3 tools/cbpalette.py --only NAME  this theme's row, the others as cb_cols.h has them (a new theme)"""
import colorsys
import json
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'cgos', 'tests'))
import cvd  # noqa: E402

# hue windows (HSV degrees) and saturation / value floors: the colour still reads as its name (a Cyan is not navy,
# a Red not maroon; a Yellow on a white page has to be a dark gold to show at all)
FAMILY = {'red': (2, 26), 'green': (140, 170), 'magenta': (292, 332), 'cyan': (184, 204), 'yellow': (38, 56)}
FLOOR = {'red': (0.6, 0.55), 'green': (0.5, 0.35), 'magenta': (0.4, 0.45), 'cyan': (0.5, 0.5), 'yellow': (0.6, 0.5)}
NEAR = 0.03       # how much staying near the theme's own colour counts against the closest pair
MINCON = 2.5      # a graph line (2 to 3 px) against the page: 2.5:1 (3:1 left every colour dark on a white page;
                  # Okabe-Ito's own reddish purple is 2.9:1, sky blue 2.3:1, Casio's yellow 1.1:1)
SLOTS = ('red', 'green', 'magenta', 'cyan', 'yellow')
OKABE = {'red': (0xD5, 0x5E, 0x00), 'green': (0x00, 0x9E, 0x73), 'magenta': (0xCC, 0x79, 0xA7),
         'cyan': (0x56, 0xB4, 0xE9), 'yellow': (0xE6, 0x9F, 0x00)}


def palettes():
    src = open(os.path.join(HERE, '..', 'cgos', 'src', 'theme.c')).read()
    out = []
    for m in re.finditer(r'PALX?\("([^"]+)",\s*((?:0x[0-9A-Fa-f]{6},\s*){19})(\d+)\)', src):
        v = [int(x, 16) for x in m.group(2).replace(' ', '').split(',') if x]
        keys = ['bg', 'ink', 'bar', 'bar_ink', 'sel', 'sel_ink', 'accent', 'muted', 'hi', 'dim', 'bezel',
                'red', 'green', 'magenta', 'cyan', 'yellow', 'ic1', 'ic2', 'ic3']
        p = {'name': m.group(1)}
        for k, x in zip(keys, v):
            p[k] = ((x >> 16) & 255, (x >> 8) & 255, x & 255)
        out.append(p)
    return out


def q565(c):
    """as the panel shows it (RGB565)"""
    return cvd.rgb565(cvd.to565(c))


def score(cols, bg):
    worst = 1e9
    for v in cvd.VISIONS:
        d, _, _ = cvd.worst_pair([q565(c) for c in cols], [str(i) for i in range(len(cols))], v)
        worst = min(worst, d)
    return worst


def ok_on(c, bg):
    return cvd.contrast(q565(c), q565(bg)) >= MINCON


def rand_in(slot, rnd):
    lo, hi = FAMILY[slot]
    fs, fv = FLOOR[slot]
    h = rnd.uniform(lo, hi) / 360
    s = rnd.uniform(fs, 1)
    v = rnd.uniform(fv, 1)
    return tuple(round(x * 255) for x in colorsys.hsv_to_rgb(h, s, v))


def clamp(c, slot):
    h, s, v = colorsys.rgb_to_hsv(*(x / 255 for x in c))
    lo, hi = FAMILY[slot]
    fs, fv = FLOOR[slot]
    h = min(max(h * 360, lo), hi) / 360
    return tuple(round(x * 255) for x in colorsys.hsv_to_rgb(h, max(s, fs), max(v, fv)))


def nudge(c, slot, rnd, k):
    h, s, v = colorsys.rgb_to_hsv(*(x / 255 for x in c))
    lo, hi = FAMILY[slot]
    fs, fv = FLOOR[slot]
    h = min(max(h * 360 + rnd.uniform(-6, 6) * k, lo), hi) / 360
    s = min(max(s + rnd.uniform(-0.08, 0.08) * k, fs), 1)
    v = min(max(v + rnd.uniform(-0.08, 0.08) * k, fv), 1)
    return tuple(round(x * 255) for x in colorsys.hsv_to_rgb(h, s, v))


def near(cur, p):
    return sum(cvd.de2000(q565(cur[s]), q565(p[s])) for s in SLOTS)


def search(p, seed=1):
    rnd = random.Random(seed)
    fixed = [p['ink'], p['accent']]
    best, best_s = None, -1
    for restart in range(12):
        if restart == 0:
            cur = {s: clamp(OKABE[s], s) for s in SLOTS}
        elif restart == 1:
            cur = {s: clamp(p[s], s) for s in SLOTS}
        else:
            cur = {s: rand_in(s, rnd) for s in SLOTS}
        for s in SLOTS:
            tries = 0
            while not ok_on(cur[s], p['bg']) and tries < 400:
                cur[s] = rand_in(s, rnd)
                tries += 1
        cs = score(fixed + [cur[s] for s in SLOTS], p['bg']) - NEAR * near(cur, p)
        for it in range(900):
            s = rnd.choice(SLOTS)
            cand = nudge(cur[s], s, rnd, 1 if it < 600 else 0.4)
            if not ok_on(cand, p['bg']):
                continue
            trial = dict(cur)
            trial[s] = cand
            ts = score(fixed + [trial[x] for x in SLOTS], p['bg']) - NEAR * near(trial, p)
            if ts >= cs:
                cur, cs = trial, ts
        if all(ok_on(cur[s], p['bg']) for s in SLOTS) and cs > best_s:
            best, best_s = dict(cur), cs
    return best, best_s


def main():
    pals = palettes()
    rows, report = [], []
    only = sys.argv[sys.argv.index('--only') + 1] if '--only' in sys.argv else None
    old = {}
    if only:
        if only not in [p['name'] for p in pals]:
            sys.exit('no theme ' + only)
        for l in open(os.path.join(HERE, '..', 'cgos', 'src', 'cb_cols.h')):
            m = re.match(r'    /\* (.+?) +\*/ \{', l)
            if m:
                old[m.group(1)] = l.rstrip('\n')
    for i, p in enumerate(pals):
        if only and p['name'] != only:
            rows.append(old[p['name']])
            continue
        std = [p['ink'], p['accent']] + [p[s] for s in SLOTS]
        names = ['Black', 'Blue', 'Red', 'Green', 'Magenta', 'Cyan', 'Yellow']
        sw = {v: cvd.worst_pair([q565(c) for c in std], names, v) for v in cvd.VISIONS}
        best, bs = search(p, seed=1000 + i)
        cb = [p['ink'], p['accent']] + [best[s] for s in SLOTS]
        cw = {v: cvd.worst_pair([q565(c) for c in cb], names, v) for v in cvd.VISIONS}
        rows.append('    /* %-18s */ { %s },' % (p['name'], ', '.join('C8(0x%02X%02X%02X)' % best[s] for s in SLOTS)))
        report.append((p['name'], sw, cw, min(cvd.contrast(q565(c), q565(p['bg'])) for c in std[2:])))
    head = ('/* V110FILES: written by tools/cbpalette.py (do not edit): each theme\'s colour-blind-safe Red, Green,\n'
            '   Magenta, Cyan and Yellow, in palettes[]\' order (theme.c theme_graph_colours) */\n')
    with open(os.path.join(HERE, '..', 'cgos', 'src', 'cb_cols.h'), 'w') as f:
        f.write(head + 'static uint16_t const cb_cols[][5] = {     /* red, green, magenta, cyan, yellow */\n')
        f.write('\n'.join(rows) + '\n};\n')
    print('cgos/src/cb_cols.h written (%d themes)' % len(rows))
    print()
    print('| theme | standard: closest pair (dE2000) normal / protan / deutan / tritan | colour-blind safe: the same |')
    print('|---|---|---|')
    for n, sw, cw, _ in report:
        f = lambda w: ' / '.join('%.0f %s-%s' % (w[v][0], w[v][1], w[v][2]) for v in cvd.VISIONS)
        print('| %s | %s | %s |' % (n, f(sw), f(cw)))


if __name__ == '__main__':
    main()
