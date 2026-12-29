#!/usr/bin/env python3
"""V110POLISH: src/icon_cols.h, each theme's own icon palette (theme.c recolour).
Casio draws its icons in navy lines, blue, orange and a few yellows on the white page, and in white lines, light blue,
orange and yellow on the black highlight. Mapped by their whiteness and blackness alone they came out washed out in dark
themes (navy half the light ink, light blue three fifths white). Here every theme gets, for each of its three icon
hues (palettes[] ic1 blues, ic2 oranges, ic3 yellows), three solid colours:
  fill   Casio's bright colour on the page (blue, orange): as strong as it can be with 3.2:1 on the page
  line   its dark one (navy): in a dark theme a lighter shade, 6:1 on the page; in a light one the icon colour and ink
  sel    on the lit row (light blue, orange, yellow there): 3:1 on the row, as strong as can be, told from its text
    python3 tools/iconpal.py        after a change of palettes[] (checks: tests/v110polishtest.py)"""
import colorsys, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(os.path.dirname(HERE), 'src')
t = open(os.path.join(SRC, 'theme.c')).read()
t = t[t.index('palette_t const palettes[] = {'):]
P = [(m.group(1), [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{6})', m.group(2))]) for m in re.finditer(r'\n    PALX?\("([^"]+)",([^\n]*)\)', t)]
def ch(c): return ((c >> 16) & 255, (c >> 8) & 255, c & 255)
def lum(c):
    v = [x / 255 for x in (c if isinstance(c, tuple) else ch(c))]
    v = [x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in v]
    return .2126 * v[0] + .7152 * v[1] + .0722 * v[2]
def cr(a, b):
    a, b = sorted((lum(a), lum(b)))
    return (b + .05) / (a + .05)
def q(c):       # as RGB565 shows it
    r, g, b = c
    r, g, b = r >> 3, g >> 2, b >> 3
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)
def hsv(h, s, v): return q(tuple(int(round(x * 255)) for x in colorsys.hsv_to_rgb(h % 1, s, v)))
def mix(a, b, k): return q(tuple(int(round(x * k + y * (1 - k))) for x, y in zip(a, b)))
def best(hue, ok, spread=(0,), want=None, smax=1.0):
    """the strongest colour (chroma, then near the lightness wanted) of a hue that passes ok"""
    top, out = -1e9, None
    for dh in spread:
        for s in range(20, 101, 4):
            for v in range(20, 101, 4):
                if s > smax * 100 + 1: break
                c = hsv(hue + dh / 360, s / 100, v / 100)
                if not ok(c): continue
                k = s / 100 * v / 100 * 100 - abs(dh) * 1.1
                if want: k -= want(c)
                if k > top: top, out = k, c
    return out
rows = []
for name, p in P:
    bg, ink, sel, sink, ics = p[0], p[1], p[4], p[5], p[16:19]
    dark = lum(bg) < lum(ink)
    fill, line, lit = [], [], []
    for i, ic in enumerate(ics):
        h, s, v = colorsys.rgb_to_hsv(*[x / 255 for x in ch(ic)])
        amber = i == 2 and not re.match('Femboy|Gay|Trans|Lesbian|Bi|Nonbinary|Pride', name) and not 25 <= h * 360 <= 65
        if amber: h = 40 / 360                   # (System's sun and battery: Casio's amber, not green till they are lit)
        if i == 1 and 34 <= h * 360 <= 65: h = 22 / 360     # (Midnight's and Forest's orange is an amber: apart from the one above)
        top = .88 if amber else min(.88, max(.5, s * 1.3))         # (a quiet theme's icons stay quiet)
        apart = 2.1 if name == 'Midnight' and i == 1 else 1.8     # (the line from the fill it goes round)
        if dark:
            f = best(h, lambda c: 3.2 <= cr(c, bg), want=lambda c: max(0, cr(c, bg) - (7.5 if amber else 6)) * 14, smax=top)
            l = best(h, lambda c: cr(c, bg) >= 6 and cr(c, f) >= apart, want=lambda c: max(0, cr(c, bg) - 9) * 6, smax=top)
            if not l or cr(l, f) < apart: l = mix(l or f, ch(ink), .6)      # (the outline apart from the fill it goes round)
        else:
            f = best(h, lambda c: 3.2 <= cr(c, bg) <= 4.2, smax=.9) if amber else q(ch(ic)); l = mix(f if amber else ch(ic), ch(ink), 0.62 if name == 'High Contrast' else .5)
        # (on the side of the row's text; a row too light for that: darker than it)
        up = lum(sink) > lum(sel)
        need = 5 if name == 'High Contrast' else 3.05
        ok = lambda c: cr(c, sel) >= need and cr(c, sink) >= 1.25 and lum(c) > lum(sel)
        turn = (0, 6, -6, 12, -12, 18, -18)
        if i == 2 and not re.match('Femboy|Gay|Trans|Lesbian|Bi|Nonbinary|Pride', name): h, s = 40 / 360, .75      # (Casio's amber: its lit icons' second colour)
        if i == 1: turn = (0, 5, -5)            # (an orange, not another amber)
        top = min(.85, max(.45, s * 1.3))
        x = best(h, ok, turn, smax=top)
        if not x: x = best(h, lambda c: cr(c, sel) >= 3.05 and (cr(c, sink) >= 1.25 or up), turn, smax=.9)
        if name.startswith('Nonbinary') and i:      # (the flag's own yellow, and a cream: a plain grey would be no colour at all)
            x = q(ch(0xFCF434 if i == 1 else 0xE0DCB0))
            if dark: f, l = q(ch(ic)), q(tuple(int(c * .68) for c in ch(ic)))
        if name == 'Nonbinary Dark' and not i: l = q(ch(0xD8B0FF))      # (a purple still, not a lilac next to the white)
        fill.append(f); line.append(l or f); lit.append(x)
    rows.append((name, fill, line, lit))
def c565(c): return '0x%04X' % ((c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3)
out = ['/* Generated by tools/iconpal.py from palettes[]: do not edit. Each theme: fill, line, on the lit row; blues, oranges, yellows */',
       'static uint16_t const icon_cols[][3][3] = {']
for name, *g in rows: out.append('    { ' + ', '.join('{ ' + ', '.join(c565(c) for c in x) + ' }' for x in g) + ' },   /* %s */' % name)
out += ['};', '']
open(os.path.join(SRC, 'icon_cols.h'), 'w').write('\n'.join(out))
if __name__ == '__main__':
    for name, *g in rows: print('%-20s' % name, ' | '.join(' '.join('%02x%02x%02x' % c for c in x) for x in g))
