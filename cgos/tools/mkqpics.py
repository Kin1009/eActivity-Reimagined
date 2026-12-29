#!/usr/bin/env python3
"""V200KINBIG: the pictures of Question's list (Solve a Question), one for each type: src/qpics.h, drawn by qpics.c.
The idea and the style (black axes, Casio's two blues, orange and yellow) are Kin1009's; theirs are 84 x 48, three
rows on the screen. These are drawn again for five rows: 34 x 22, axes 1 px, curves about 1.7 px, fewer things.
The types are read from src/x_solve.h: one without a drawing here gets the last picture, never an empty place. So
after a new type: draw it below (or not), run this, done.
The Question app shows them at 68 x 44: src/qpics_big.c has the same drawings made at that size, with letters of that size
(doubled, the small ones were blurred), for the types that have no logo of their own there (question.c's pic[]).
    python3 tools/mkqpics.py [--font] [--font2] [--big large.png] [--sheet all.png]      (--sheet: every drawing, 4 times the size, with its name)"""
import math, os, re, sys, zlib
import numpy as np
from PIL import Image, ImageDraw
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
W, H, SS = 34, 22, 8
Z = 1                   # 2: drawn at 68 x 44; the coordinates below stay those of 34 x 22
THIN = .74              # its lines, of twice their width: as thick as the logos' beside them
# what a colour is, and what it is on the black bar of the row that is picked
ROLE = { 'k': ((0, 0, 0), (255, 255, 255)), 'b': ((0, 109, 238), (156, 210, 255)), 'o': ((239, 85, 0), (255, 125, 40)),
         'l': ((156, 210, 255), (0, 109, 238)), 'y': ((255, 226, 156), (250, 166, 26)), 'p': ((255, 198, 160), (239, 85, 0)),
         'w': ((255, 255, 255), (0, 0, 0)) }
FONT = {}
CHARS = { 7: 'n+123-', 9: '()+1abcdfglnoRiosxyθ5=→0IMλv', 10: '()+-=abcdefgiklmnorstuvxyz0123456789,÷×∫CSMLTPF', 12: '±%xuziv=r×Σα+βXYχ?|<3' }
def make_font(z=1, name='qpics_font'):
    """--font: the letters, cut from DejaVu Sans Bold (free) once, so that the pictures don't change with the PC's fonts"""
    from PIL import ImageFont
    strip, rows, x = [], [], 0
    for size, cs in CHARS.items():
        f = ImageFont.truetype('DejaVuSans-Bold.ttf', size * z)
        for ch in dict.fromkeys(cs):
            im = Image.new('L', (60, 60)); ImageDraw.Draw(im).text((10, 25 * z), ch, font=f, fill=255, anchor='ls'); a = np.asarray(im)
            xs, ys = np.where(a.max(0) > 24)[0], np.where(a.max(1) > 24)[0]; g = a[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1]
            c = np.zeros((16 * z, g.shape[1]), np.uint8); c[:g.shape[0]] = g; strip.append(c)
            rows.append('%d\t%s\t%d\t%d\t%d' % (size, ch, x, g.shape[1], ys[0] - 25 * z)); x += g.shape[1]
    Image.fromarray(np.concatenate(strip, 1)).save(os.path.join(ROOT, 'tools', name + '.png'), optimize=True)
    open(os.path.join(ROOT, 'tools', name + '.txt'), 'w', encoding='utf-8').write('\n'.join(rows) + '\n')
def font():
    if '--font' in sys.argv: make_font()
    if '--font2' in sys.argv: make_font(2, 'qpics_font2')
    for z, name in ((1, 'qpics_font'), (2, 'qpics_font2')):
        im = np.asarray(Image.open(os.path.join(ROOT, 'tools', name + '.png')).convert('L'), float) / 255
        for ln in open(os.path.join(ROOT, 'tools', name + '.txt'), encoding='utf-8'):
            size, ch, x, w, top = ln.rstrip('\n').split('\t')
            FONT[z, int(size), ch] = im[:, int(x):int(x) + int(w)], int(top)
def half(w): return w * SS / 2 if Z == 1 else wide(w) / 2
def wide(w): return round(w * SS if Z == 1 else w * SS * Z * THIN)
class Pic:
    def __init__(s): s.l = []
    def put(s, r, f):
        im = Image.new('L', (W * Z * SS, H * Z * SS)); f(ImageDraw.Draw(im)); s.l.append((np.asarray(im.resize((W * Z, H * Z), Image.BOX), float) / 255, r))
    def rect(s, r, x0, y0, x1, y1): s.put(r, lambda d: d.rectangle([x0 * SS * Z, y0 * SS * Z, x1 * SS * Z - 1, y1 * SS * Z - 1], fill=255))
    def poly(s, r, pts): s.put(r, lambda d: d.polygon([(x * SS * Z, y * SS * Z) for x, y in pts], fill=255))
    def line(s, r, *pts, w=1.7):
        def f(d):
            q = [(x * SS * Z, y * SS * Z) for x, y in pts]; d.line(q, fill=255, width=wide(w), joint='curve')
            for x, y in (q[0], q[-1]): d.ellipse([x - half(w), y - half(w), x + half(w), y + half(w)], fill=255)
        s.put(r, f)
    def dash(s, r, x0, y0, x1, y1, w=1., on=2, off=1.6):
        n = math.hypot(x1 - x0, y1 - y0); t = 0
        while t < n:
            e = min(n, t + on); a, b = t / n, e / n
            s.put(r, lambda d: d.line([((x0 + (x1 - x0) * a) * SS * Z, (y0 + (y1 - y0) * a) * SS * Z), ((x0 + (x1 - x0) * b) * SS * Z, (y0 + (y1 - y0) * b) * SS * Z)], fill=255, width=wide(w)))
            t += on + off
    def dot(s, x, y, r='o', q=2.): s.put(r, lambda d: d.ellipse([(x - q) * SS * Z, (y - q) * SS * Z, (x + q) * SS * Z, (y + q) * SS * Z], fill=255))
    def ring(s, x, y, q, r='b', fill=None, w=1.7, e=1.):
        pts = [(x + q * math.cos(t * math.pi / 40), y + q * e * math.sin(t * math.pi / 40)) for t in range(83)]
        if fill: s.poly(fill, pts)
        s.line(r, *pts, w=w)
    def arc(s, r, x, y, q, a, b, w=1.2): s.line(r, *[(x + q * math.cos(math.radians(a + (b - a) * t / 24)), y - q * math.sin(math.radians(a + (b - a) * t / 24))) for t in range(25)], w=w)
    def arrow(s, r, x0, y0, x1, y1, w=1.6, h=4.4):
        n = math.hypot(x1 - x0, y1 - y0); u, v = (x1 - x0) / n, (y1 - y0) / n
        s.line(r, (x0, y0), (x1 - u * h * .7, y1 - v * h * .7), w=w)
        s.poly(r, [(x1, y1), (x1 - u * h - v * h * .52, y1 - v * h + u * h * .52), (x1 - u * h + v * h * .52, y1 - v * h - u * h * .52)])
    def plot(s, r, f, a, b, w=1.7): s.line(r, *[(a + (b - a) * t / 60, f(a + (b - a) * t / 60)) for t in range(61)], w=w)
    def under(s, r, f, a, b, g=19): s.poly(r, [(a + (b - a) * t / 60, f(a + (b - a) * t / 60)) for t in range(61)] + [((b + (a - b) * t / 60), g(b + (a - b) * t / 60) if callable(g) else g) for t in range(61)])
    def axes(s): s.rect('k', 2, 2, 3, 20); s.rect('k', 2, 19, 33, 20)
    def cross(s, x=17, y=11): s.rect('k', x, 1, x + 1, 21); s.rect('k', 2, y, 32, y + 1)
    def text(s, t, base, x=None, size=10):
        """t: letters; {b} the colour from there, ^ and _ the next one small, up or down; x: None in the middle"""
        out, r, k, i = [], 'k', 0, 0
        while i < len(t):
            c = t[i]
            if c == '{': r = t[i + 1]; i += 3; continue
            if c in '^_': k = 1 if c == '^' else 2; i += 1; continue
            if c == ' ': out.append((None, 2 * Z)); i += 1; continue
            g, top = FONT[Z, 7 if k else size, c]; out.append((g, r, (base - (size * .55 if k == 1 else -2 if k == 2 else 0)) * Z, top)); k = 0; i += 1
        w = sum(o[1] if o[0] is None else o[0].shape[1] + Z for o in out) - Z
        x = (W * Z - w) // 2 if x is None else x * Z
        if w > W * Z: print('too wide:', t, w)
        for o in out:
            if o[0] is None: x += o[1]; continue
            g, r, b, top = o; m = np.zeros((H * Z + 80, W * Z + 80)); y = round(b) + top + 40
            m[y:y + g.shape[0], x + 40:x + 40 + g.shape[1]] = g[:, :max(0, W * Z + 40 - x)]
            s.l.append((m[40:40 + H * Z, 40:40 + W * Z], r)); x += g.shape[1] + Z
        return x / Z
    def render(s):
        n, l = np.full((H * Z, W * Z, 3), 255.), np.zeros((H * Z, W * Z, 3))
        for a, r in s.l: n, l = (p * (1 - a[..., None]) + np.array(c, float) * a[..., None] for p, c in zip((n, l), ROLE[r]))
        return np.concatenate([n, l], 2)

sin, cos, pi = math.sin, math.cos, math.pi
def bell(c=17.5, s=5., h=14, base=18.3): return lambda x: base - h * math.exp(-((x - c) / s) ** 2 / 2)
def arch(a, b, top, base=18.5): return lambda x: base - (base - top) * 4 * (x - a) * (b - x) / (b - a) ** 2
P, DRAW = {}, []
def pic(name): return lambda f: DRAW.append((name, f))
def bars(p, hs, col, x=5, w=2, gap=1):
    for i, h in enumerate(hs): p.rect(col(i), x + i * (w + gap), 19 - h, x + i * (w + gap) + w, 19)
def dominoes(p):                            # the mark of proof by induction: one knocks over the next
    p.rect('k', 18, 19, 33, 20)
    p.line('o', (21.5, 18), (26, 9), w=2); p.line('b', (26, 18), (28.6, 8.5), w=2); p.line('b', (30.5, 18), (30.5, 8), w=2)
def tick(p, x, y, r='b', z=1.): p.line(r, (x, y), (x + 2.2 * z, y + 2.4 * z), (x + 6 * z, y - 3 * z), w=1.8)
def x_mark(p, x, y, r='o', z=2.3): p.line(r, (x - z, y - z), (x + z, y + z), w=1.8); p.line(r, (x - z, y + z), (x + z, y - z), w=1.8)
def table(p, cells):
    for (c, r), col in cells.items(): p.rect(col, 4 + 9 * c, 2 + 6 * r, 13 + 9 * c, 8 + 6 * r)
    for i in range(4): p.rect('k', 4 + 9 * i, 2, 5 + 9 * i, 21); p.rect('k', 4, 2 + 6 * i, 32, 3 + 6 * i)
def bubble(p):
    p.poly('l', [(4, 2), (30, 2), (30, 15), (14, 15), (9, 20), (9, 15), (4, 15)])
    p.line('b', (4, 2), (30, 2), (30, 15), (14, 15), (9, 20), (9, 15), (4, 15), (4, 2), w=1.4)
def block(p, x, y, w, h, r='o', f='p'): p.rect(r, x, y, x + w, y + h); p.rect(f, x + 1.4, y + 1.4, x + w - 1.4, y + h - 1.4)
def hatch(p, side='floor'):
    if side == 'floor':
        p.rect('k', 2, 18, 32, 19)
        for x in range(4, 32, 4): p.line('k', (x, 21), (x + 2, 19), w=.8)
    else:
        p.rect('k', 4, 1, 5, 20)
        for y in range(3, 20, 4): p.line('k', (2, y + 2), (4, y), w=.8)

@pic('STAT')
def _(p):
    p.axes(); f = lambda x: 10.5 - 5 * cos((x - 11) * pi / 12); p.plot('b', f, 5.5, 29.5)
    p.line('o', (7, 4.6), (15, 4.6), w=1.5); p.line('o', (19, 16.4), (27, 16.4), w=1.5)
@pic('TANGENT')
def _(p): p.axes(); p.plot('b', arch(5, 31, 5), 6, 30); p.line('o', (5, 12.5), (20, 1.8), w=1.5); p.dot(12, 7.6, 'k')
@pic('AREA')
def _(p):
    p.axes(); f = arch(4, 32, 4, 19); g = lambda x: 17 - .33 * (x - 5); p.under('y', f, 5.2, 27.3, g)
    p.plot('b', f, 4.5, 31); p.line('o', (4.5, g(4.5)), (32, g(32)), w=1.5)
@pic('TRIG')
def _(p):
    p.rect('k', 2, 11, 33, 12); p.rect('k', 4, 2, 5, 21); f = lambda x: 11.5 - 7.5 * sin((x - 4.5) * pi / 9); p.plot('b', f, 4.5, 31.5)
    p.dash('o', 4, 7.5, 32, 7.5)
    for x in (6.1, 11.9, 24.1, 29.9): p.dot(x, 7.5, q=1.7)
@pic('PFRAC')
def _(p):
    p.text('{o}a', 8, 4); p.rect('k', 3, 10, 12, 11); p.text('x', 19, 4); p.text('+', 14, 14); p.text('{b}b', 8, 24, 9); p.rect('k', 23, 10, 32, 11); p.text('y', 18, 24)
@pic('BINOM')
def _(p): p.text('(1+{b}x{k})^{o}n', 15, size=9)
@pic('PARTS')
def _(p): p.text('∫{o}u {k}d{b}v', 15)
@pic('SUBST')
def _(p): p.text('x', 15, 3, 12); p.arrow('k', 13, 11, 21, 11, w=1.3, h=4); p.text('{o}u', 15, 23, 12)
@pic('ROOT')
def _(p): p.rect('k', 2, 12, 33, 13); p.rect('k', 5, 2, 6, 21); p.plot('b', lambda x: 19 - .0265 * (x - 4) ** 2, 5, 29.5); p.dot(19.9, 12.5, q=2.4)
@pic('VECT')
def _(p):
    v = [(5, 17), (17, 4), (29, 15)]; p.poly('y', v); p.line('o', *v, v[0], w=1.6)
    for x, y in v: p.dot(x, y, 'k')
@pic('IMPLICIT')
def _(p):
    q = [(17.5 + 12 * cos(t * pi / 40) - 1.5 * sin(t * pi / 40), 11.5 - 5 * cos(t * pi / 40) - 6 * sin(t * pi / 40)) for t in range(83)]
    p.poly('l', q); p.cross(); p.line('b', *q)
@pic('PARAM')
def _(p):
    p.cross(); p.line('b', *[(17.5 + 12.5 * sin(t * pi / 40), 11.5 - 7.5 * sin(t * pi / 20)) for t in range(81)]); p.arrow('o', 24, 5.2, 29.5, 4.6, w=1.4, h=4.6)
@pic('RFORM')
def _(p): p.rect('k', 2, 11, 33, 12); p.plot('b', lambda x: 11.5 - 8 * sin((x - 3) * pi / 14.5), 3, 32); p.arrow('o', 10.2, 11, 10.2, 4.3, h=4); p.text('{o}R', 9, 22, 9)
@pic('TRIANGLE')
def _(p):
    v = [(4, 18), (20, 4), (31, 18)]; p.poly('y', v); p.arc('k', 4, 18, 8, 0, 41); p.line('b', *v, v[0])
@pic('SECTOR')
def _(p):
    q = [(6 + 21 * cos(math.radians(a)), 18 - 21 * sin(math.radians(a))) for a in range(2, 58, 2)]; p.poly('y', [(6, 18)] + q)
    p.arc('k', 6, 18, 7, 2, 56); p.line('b', q[0], (6, 18), q[-1]); p.line('o', *q)
@pic('DE')
def _(p): p.text('dy', 8, 2, 9); p.rect('k', 1, 11, 16, 12); p.text('dx', 20, 2, 9); p.text('={b}y', 14, 18, 9)
@pic('RATES')
def _(p):
    p.poly('l', [(8.5, 10), (20.5, 10), (14.5, 19)]); p.line('b', (5, 4), (14.5, 19), (24, 4)); p.line('b', (8.5, 10), (20.5, 10), w=1.2); p.arrow('o', 29.5, 18, 29.5, 5)
@pic('MODEL')
def _(p):
    p.axes(); f = lambda x: 18 - 1.6 * math.exp((x - 4) / 11.5); p.plot('b', f, 4, 30.5)
    for x in (9, 18.5, 26.5): p.dot(x, f(x))
@pic('OPT')
def _(p):
    p.arc('b', 17, 18.5, 14.5, 0, 180, w=1.7); p.rect('y', 8, 8, 26, 19); p.line('o', (7.5, 18.5), (7.5, 7.5), (26.5, 7.5), (26.5, 18.5), w=1.5); p.rect('k', 1, 19, 33, 20)
@pic('CIRCLE')
def _(p): p.axes(); p.ring(18, 10, 7.7); p.line('o', (18, 10), (23.4, 4.6), w=1.5); p.dot(18, 10, 'k', 1.7)
@pic('CHORD')
def _(p):
    p.axes(); f = lambda x: 17.5 - 14 * ((x - 4) / 27) ** 3; p.plot('b', f, 4.5, 31); a, b = 10, 28; m = (f(b) - f(a)) / (b - a)
    p.line('o', (7, f(a) - 3 * m), (32, f(b) + 4 * m), w=1.4); p.dot(a, f(a), 'k'); p.dot(b, f(b), 'k')
@pic('PERR')
def _(p): p.text('{o}± {b}%', 16, size=12)
@pic('SEQ')
def _(p):
    p.axes(); p.dash('b', 3, 5, 33, 5, w=1.2)
    for i in range(5): p.dot(6.5 + 5.6 * i, 5 + 11.5 * .5 ** i, q=1.7)
@pic('BTEST')
def _(p): p.axes(); bars(p, (1, 3, 7, 12, 15, 12, 7, 4, 2), lambda i: 'o' if i > 5 else 'b')
@pic('NTEST')
def _(p): f = bell(); p.under('o', f, 23, 32); p.axes(); p.plot('b', f, 4, 32); p.line('o', (23, f(23)), (23, 18.5), w=1.2)
@pic('COND')
def _(p):
    p.poly('y', [(12.5 + 7.5 * cos(math.radians(a)), 11 + 7.5 * sin(math.radians(a))) for a in range(-48, 49, 4)] + [(22.5 - 7.5 * cos(math.radians(a)), 11 - 7.5 * sin(math.radians(a))) for a in range(-48, 49, 4)])
    p.ring(12.5, 11, 7.7); p.ring(22.5, 11, 7.7, 'o')
@pic('NORMAL')
def _(p): f = bell(); p.under('y', f, 5, 30); p.axes(); p.rect('k', 17, 5, 18, 19); p.plot('b', f, 4, 32)
@pic('BDIST')
def _(p): p.axes(); bars(p, (1, 3, 7, 12, 15, 12, 7, 3, 1), lambda i: 'o' if i == 4 else 'b')
@pic('CORR')
def _(p):
    p.axes(); p.line('b', (5, 16.5), (31, 4.5), w=1.5)
    for x, y in ((7.5, 13), (12, 16), (14.5, 9.5), (20, 12.5), (22, 5.5), (28, 8.5)): p.dot(x, y, q=1.5)
@pic('SUVAT')
def _(p): p.poly('y', [(3, 19), (3, 14), (29, 4), (29, 19)]); p.axes(); p.line('o', (3.5, 14), (29, 4))
@pic('SLOPE')
def _(p):
    p.poly('p', [(13, 14), (10, 7.5), (17, 4.4), (20, 10.9)]); p.line('o', (13, 14), (10, 7.5), (17, 4.4), (20, 10.9), (13, 14), w=1.4)
    p.line('k', (3, 19.4), (31, 19.4), (31, 6.8), (3, 19.4), w=1.3)
@pic('MOMENTS')
def _(p): p.rect('k', 2, 11, 32, 13); p.poly('b', [(16, 13), (21.5, 20.5), (10.5, 20.5)]); p.arrow('o', 5, 2, 5, 10.5); p.arrow('o', 28, 2, 28, 10.5)
@pic('PROJ')
def _(p): p.axes(); f = arch(3.5, 30, 4); p.plot('b', f, 4, 30); p.dot(21.5, f(21.5), q=2.4)
@pic('VARACC')
def _(p): f = lambda x: 11 + 5.5 * cos((x - 4) * pi / 25); p.under('p', f, 3, 29); p.axes(); p.plot('o', f, 3.5, 29)
@pic('FMA')
def _(p): p.arrow('b', 5, 17, 10, 3); p.arrow('b', 5, 17, 23, 18.5); p.arrow('o', 5, 17, 29, 5); p.dot(5, 17, 'k', 2.2)
@pic('CONNECT')
def _(p):
    p.rect('k', 10, 1, 24, 2); p.line('k', (17, 2), (17, 7), w=1.2); p.line('b', (12.5, 7), (12.5, 13), w=1.3); p.line('b', (21.5, 7), (21.5, 10), w=1.3)
    p.ring(17, 7, 4, 'b', 'y', w=1.5); p.dot(17, 7, 'k', 1); block(p, 9, 13, 7, 7, 'b', 'l'); block(p, 18.5, 10, 6, 6)
@pic('VTGRAPH')
def _(p): p.poly('y', [(3, 19), (11, 6), (22, 6), (30, 19)]); p.axes(); p.line('b', (3.5, 18.5), (11, 6), (22, 6), (30, 18.5))
@pic('FUNC')
def _(p):
    p.axes(); q = [(u, 5 * math.exp(u / 11)) for u in [i * .33 for i in range(41)]]; p.dash('k', 3.5, 18.5, 30, 1.6, w=.9)
    p.line('b', *[(3.5 + u * 1.6, 18.8 - v) for u, v in q if v < 17.6]); p.line('o', *[(3.5 + v * 1.6, 18.8 - u) for u, v in q])
@pic('DISC')
def _(p):
    p.rect('k', 2, 13, 33, 14); f = lambda x: 19.5 - 17 * (1 - (x - 17) ** 2 / 169) if 0 else 1.8 + 17 * (1 - ((x - 17) / 12.5) ** 2); p.plot('b', f, 4.5, 29.5)
    for x in (17 - 7.4, 17 + 7.4): p.dot(x, 13.5, q=2.2)
@pic('PROOF')
def _(p): tick(p, 4, 11, 'b', 1.7); x_mark(p, 25, 11, 'o', 4)
@pic('INTGIVEN')
def _(p): f = lambda x: 11 - 5 * sin((x - 2) * pi / 14); p.under('l', f, 5, 16); p.under('y', f, 16, 29); p.axes(); p.plot('b', f, 5, 30); p.line('o', (16, f(16)), (16, 18.5), w=1.3)
@pic('ASSUME')
def _(p):
    p.line('k', (8, 1.6), (26, 1.6), (26, 20.4), (8, 20.4), (8, 1.6), w=1.2)
    for y in (6.5, 14.5): tick(p, 10.5, y, 'o', .75); p.rect('b', 18, y - 1, 24, y + .4)
@pic('FACTOR')
def _(p): p.text('(x-{o}a{k})', 15)
@pic('VMOVE')
def _(p): p.axes(); p.dash('o', 6, 16, 27, 16, w=1.2); p.dash('o', 27, 16, 27, 5, w=1.2); p.arrow('b', 6, 16, 27, 4.5); p.dot(6, 16, 'k')
@pic('STRINGS')
def _(p): p.rect('k', 2, 1, 32, 3); p.line('b', (5, 3), (18, 13), w=1.5); p.line('b', (29, 3), (18, 13), w=1.5); block(p, 14, 13, 8, 7)
@pic('LOGS')
def _(p): p.text('log {b}x', 14)
@pic('SHAPE')
def _(p):
    v = [(5, 18), (11, 4), (30, 4), (24, 18)]; p.poly('l', v); p.line('b', *v, v[0], w=1.5)
    for x, y in v: p.dot(x, y, 'k', 1.8)
@pic('TRANS')
def _(p): p.axes(); p.plot('b', arch(4, 16, 9), 5, 15); p.plot('o', arch(18, 32, 5), 19, 31); p.arrow('k', 9, 5, 19, 2.8, w=1.1, h=3.6)
@pic('P3TABLE')
def _(p): table(p, {(0, 0): 'l', (1, 0): 'l', (2, 0): 'l', (0, 1): 'l', (0, 2): 'l', (1, 1): 'o'})
@pic('P3PICK')
def _(p):
    for i, c in enumerate('bobbbo'): p.dot(8 + 9 * (i % 3), 6.4 + 9.2 * (i // 3), c, 3.4)
@pic('P3VENN')
def _(p): p.ring(12.5, 8, 6.3); p.ring(21.5, 8, 6.3, 'o'); p.ring(17, 14.3, 6.3, 'k', w=1.4)
@pic('P3DATA')
def _(p): p.rect('k', 2, 19, 33, 20); p.line('b', (3, 10), (24, 10), w=1.4); block(p, 8, 5, 12, 10, 'b', 'l'); p.rect('k', 13, 5, 14, 15); p.rect('b', 3, 7, 4, 13); p.rect('b', 24, 7, 25, 13); x_mark(p, 29.5, 10, 'o', 1.8)
@pic('P3MODEL')
def _(p): p.axes(); f = lambda x: 18 - 14.5 * math.exp(-(x - 4) / 9); p.plot('b', f, 4, 31); p.dash('o', 14, 19, 14, f(14)); p.dash('o', 14, f(14), 3, f(14)); p.dot(14, f(14))
@pic('P3LDS')
def _(p):
    v = [(3, 16), (3, 11), (8, 10), (12, 4.5), (22, 4.5), (26, 10), (31, 11.5), (31, 16)]; p.poly('b', v); p.poly('w', [(11, 9.8), (13.2, 6.2), (16.3, 6.2), (16.3, 9.8)]); p.poly('w', [(18, 9.8), (18, 6.2), (21, 6.2), (23.4, 9.8)])
    for x in (9.5, 24.5): p.dot(x, 16.2, 'k', 3.4); p.dot(x, 16.2, 'o', 1.3)
# Further Maths
@pic('FZ')
def _(p): p.text('a+{b}b{o}i', 15)
@pic('FZEQ')
def _(p): p.text('{b}z^3{k}={o}i', 15, size=12)
@pic('FPGON')
def _(p):
    v = [(17.5 + 9.3 * cos(t * pi / 3), 11.5 - 9.3 * sin(t * pi / 3)) for t in range(7)]; p.poly('y', v); p.cross(); p.line('b', *v, w=1.5)
    for x, y in v[:6]: p.dot(x, y, q=1.6)
@pic('FLOCI')
def _(p): p.cross(10, 15); p.ring(19, 9.5, 6.6, 'b', 'l', w=1.5); p.line('o', (10.5, 15.5), (30, 3), w=1.4)
@pic('FMAT')
def _(p):
    for x, e in ((6, 1), (27, -1)): p.rect('k', x, 1, x + 1, 21); p.rect('k', min(x, x + 2 * e) + (e < 0), 1, max(x, x + 2 * e) + 1, 2); p.rect('k', min(x, x + 2 * e) + (e < 0), 20, max(x, x + 2 * e) + 1, 21)
    p.text('{b}a', 9, 10, 9); p.text('{b}d', 19, 18, 9); p.text('{o}b', 9, 18, 9); p.text('{o}c', 19, 10, 9)
@pic('FPLANES')
def _(p):
    p.poly('l', [(2, 16), (10, 9), (32, 9), (24, 16)]); p.poly('y', [(12, 9), (20, 1), (20, 12), (12, 20.5)]); p.line('o', (12, 9), (20, 1), (20, 12), (12, 20.5), (12, 9), w=1.2)
    p.line('b', (2, 16), (10, 9), (32, 9), (24, 16), (2, 16), w=1.2); p.line('k', (6, 3), (28, 20), w=1.4)
@pic('FVEC')
def _(p): v = [(2, 17), (10, 9), (32, 9), (24, 17)]; p.line('o', (17, 13), (25, 21), w=1.6); p.poly('l', v); p.line('b', *v, v[0], w=1.3); p.line('o', (7, 1.5), (17, 13), w=1.6); p.dot(17, 13, 'k', 1.8)
@pic('FCROSS')
def _(p): p.text('{b}u {k}× {o}v', 15, size=12)
@pic('FPOLAR')
def _(p):
    q = [(15 + 14 * abs(cos(1.5 * t)) * cos(t), 11.5 - 11 * abs(cos(1.5 * t)) * sin(t)) for t in [i * pi / 60 for i in range(121)]]
    p.poly('y', q); p.rect('k', 2, 11, 33, 12); p.line('b', *q, w=1.5); p.dot(15, 11.5, q=1.8)
@pic('FINDDIV')
def _(p): p.text('÷{b}3', 16, 2); dominoes(p)
@pic('FINDSUM')
def _(p): p.text('{b}Σ', 17, 5, 12); dominoes(p)
@pic('FINDMAT')
def _(p):
    p.rect('k', 2, 5, 3, 18); p.rect('k', 2, 5, 4, 6); p.rect('k', 2, 17, 4, 18); p.rect('k', 11, 5, 12, 18); p.rect('k', 10, 5, 12, 6); p.rect('k', 10, 17, 12, 18)
    for x, y, c in ((5.4, 9, 'b'), (8.7, 9, 'b'), (5.4, 14, 'b'), (8.7, 14, 'b')): p.dot(x, y, c, 1.2)
    p.text('n', 6, 13, 7); dominoes(p)
@pic('FINDSEQ')
def _(p): p.text('{b}u_n', 14, 2, 12); dominoes(p)
@pic('FINDDER')
def _(p): p.text('d', 9, 5, 9); p.rect('k', 3, 11, 15, 12); p.text('dx', 21, 2, 9); dominoes(p)
@pic('FSUM')
def _(p): p.text('{b}Σ {k}r^2', 16, size=12)
@pic('FCIS')
def _(p): p.text('{b}C{k}+{o}i{b}S', 15)
@pic('FMAC')
def _(p): p.rect('k', 2, 11, 33, 12); p.rect('k', 17, 1, 18, 21); p.plot('b', lambda x: 11.5 - 6.5 * sin((x - 17.5) * .36), 3, 32); p.plot('o', lambda x: 11.5 - 6.5 * ((x - 17.5) * .36 - ((x - 17.5) * .36) ** 3 / 6), 8, 27, w=1.4)
@pic('FROOTS')
def _(p): p.text('{b}α{k}+{o}β', 15, size=12)
@pic('FDE')
def _(p): p.text('{b}y   {k}+{b}y', 14); x = 11.5; p.line('b', (x, 5), (x, 7.4), w=1.3); p.line('b', (x + 2.6, 5), (x + 2.6, 7.4), w=1.3)
@pic('FSYS')
def _(p): p.axes(); p.plot('b', lambda x: 10.5 - 6 * sin((x - 4) * pi / 9), 4, 32, w=1.5); p.plot('o', lambda x: 11.5 - 4.5 * sin((x - 8) * pi / 9), 4, 32, w=1.5)
@pic('FINT')
def _(p):
    f = lambda x: 5 + 2 * cos((x - 8) * pi / 17); a, b = 8, 26; p.poly('l', [(a + (b - a) * t / 30, 11.5 - f(a + (b - a) * t / 30)) for t in range(31)] + [(b - (b - a) * t / 30, 11.5 + f(b - (b - a) * t / 30)) for t in range(31)])
    p.plot('b', lambda x: 11.5 - f(x), a, b, 1.5); p.plot('b', lambda x: 11.5 + f(x), a, b, 1.5)
    p.line('b', *[(8 + 2.4 * cos(t * pi / 20), 11.5 + 7 * sin(t * pi / 20)) for t in range(10, 31)], w=1.5); p.rect('k', 1, 11, 33, 12)
    p.line('o', *[(26 + 1.9 * cos(t * pi / 20), 11.5 + 3.2 * sin(t * pi / 20)) for t in range(41)], w=1.3)
@pic('FDM')
def _(p): p.text('sin{o}5{b}θ', 15, size=9)
@pic('FHYP')
def _(p): p.cross(17, 15); p.plot('b', lambda x: 15 - 4 * math.cosh((x - 17.5) / 5.4) + .5, 7.6, 27.4); p.plot('o', lambda x: 15.5 - 4 * math.sinh((x - 17.5) / 5.4), 11.5, 27.4, w=1.4)
# AQA's 7367 (V200AQAFM)
@pic('FEIG')
def _(p): p.text('{b}M{k}v {o}λ{k}v', 15, size=9)
@pic('FDET')
def _(p): p.rect('k', 5, 2, 6, 21); p.rect('k', 29, 2, 30, 21); p.text('{b}a b', 10, size=9); p.text('{o}c d', 20, size=9)
@pic('FTRM')
def _(p): p.axes(); p.poly('l', [(8, 18), (18, 18), (18, 12)]); p.line('b', (8, 18), (18, 18), (18, 12), (8, 18), w=1.2); p.line('o', (8, 18), (13, 5), (21, 8), (8, 18), w=1.4)
@pic('FLIM')
def _(p): p.text('lim', 9, size=10); p.text('{o}x→0', 20, size=9)
@pic('FINEQ')
def _(p): p.text('{b}|x|{k}<{o}3', 15, size=12)
@pic('FRAT')
def _(p): p.dash('o', 17.5, 1, 17.5, 21, w=1.2); p.dash('o', 2, 12, 33, 12, w=1.2); p.plot('b', lambda x: 12 - 24 / (x - 17.5), 20.2, 33); p.plot('b', lambda x: 12 - 24 / (x - 17.5), 2, 14.8)
@pic('FCON')
def _(p):
    p.line('o', (5, 21), (30, 2), w=1.); p.line('o', (5, 2), (30, 21), w=1.)
    for s in (-1, 1): p.line('b', *[(17.5 + s * 5 * math.cosh(t / 10), 11.5 + 3.8 * math.sinh(t / 10)) for t in range(-16, 17)], w=1.6)
@pic('FARC')
def _(p): p.axes(); f = arch(1, 33, 4); p.plot('k', f, 4, 31, 1.); p.plot('o', f, 9, 25, 2.4); p.dot(9, f(9), q=1.8); p.dot(25, f(25), q=1.8)
@pic('FRED')
def _(p): p.text('{b}I_n {o}I_n_-_1', 14, size=9)
@pic('FSIMP')
def _(p):
    f = lambda x: 9 - 4 * sin((x - 5) * pi / 14); p.under('l', f, 5, 29); p.axes()
    for x in (5, 11, 17, 23, 29): p.line('o', (x, f(x)), (x, 18.5), w=1.2)
    p.plot('b', f, 5, 29)
@pic('FEUL')
def _(p): p.axes(); p.plot('b', lambda x: 17 - .02 * (x - 4) ** 2, 4, 31, 1.4); p.line('o', (4, 17), (13, 17), (22, 13.8), (31, 7.5), w=1.4); p.dot(13, 17, 'k', 1.5); p.dot(22, 13.8, 'k', 1.5)
@pic('FOSC')
def _(p): p.rect('k', 2, 11, 33, 12); p.plot('b', lambda x: 11.5 - 9 * math.exp(-(x - 3) / 14) * cos((x - 3) * pi / 5.5), 3, 32); p.plot('o', lambda x: 11.5 - 9 * math.exp(-(x - 3) / 14), 3, 32, w=1.)
@pic('FHFN')
def _(p): p.cross(17, 11); p.dash('o', 3, 4, 32, 4, w=1.); p.dash('o', 3, 19, 32, 19, w=1.); p.plot('b', lambda x: 11.5 - 7.5 * math.tanh((x - 17.5) / 5), 3, 32)
@pic('FPTEST')
def _(p): f = bell(); p.under('b', f, 5, 22); p.under('o', f, 22, 31); p.axes(); p.line('k', (22, 3), (22, 18.5), w=1.4)
@pic('FEXPO')
def _(p): f = lambda x: 18.5 - 14 * math.exp(-(x - 4) / 8); p.under('l', f, 4, 14); p.axes(); p.plot('b', f, 4, 32)
@pic('FCI')
def _(p):
    p.dash('k', 17.5, 1, 17.5, 21, w=1)
    for y, c, q in ((4.5, 15, 'b'), (11.5, 19, 'b'), (18.5, 25, 'o')): p.line(q, (c - 6, y), (c + 6, y), w=1.4); p.line(q, (c - 6, y - 2), (c - 6, y + 2), w=1.3); p.line(q, (c + 6, y - 2), (c + 6, y + 2), w=1.3); p.dot(c, y, q, 1.8)
@pic('FMEAN')
def _(p):
    f = bell(s=5.5); p.under('o', f, 24, 32); p.under('o', f, 4, 11); p.axes(); p.plot('b', f, 4, 32)
@pic('FCHI')
def _(p): p.text('{b}χ^2', 16, 2, 12); p.rect('k', 19, 4, 32, 18); [p.rect(c, x, y, x + 5, y + 6 - (y > 5)) for x, y, c in ((20, 5, 'p'), (26, 5, 'w'), (20, 12, 'w'), (26, 12, 'p'))]
@pic('FGOF')
def _(p):
    p.axes(); hs = (6, 11, 15, 9, 5); es = (5, 12, 13, 10, 4); bars(p, hs, lambda i: 'l', 5, 4, 1); p.line('o', *[(7 + 5 * i, 19 - e) for i, e in enumerate(es)], w=1.3)
    for i, e in enumerate(es): p.dot(7 + 5 * i, 19 - e, q=1.5)
@pic('FREG')
def _(p):
    p.axes(); f = lambda x: 16.5 - .46 * (x - 5)
    for x, y in ((8, 11), (14, 16), (21, 4.5), (28, 9.5)): p.line('o', (x, y), (x, f(x)), w=1.2); p.dot(x, y, 'k', 1.7)
    p.line('b', (5, 16.5), (32, f(32)), w=1.5)
@pic('FEST')
def _(p): p.axes(); p.line('b', (5, 17), (31, 3)); f = 17 - 14 * 17 / 26; p.arrow('o', 22, 18.5, 22, f + .5, w=1.2, h=3.6); p.arrow('o', 22, f, 4, f, w=1.2, h=3.6)
@pic('FSPEAR')
def _(p):
    for a, b, c in ((0, 0, 'b'), (1, 2, 'o'), (2, 1, 'o')): p.line(c, (7, 4 + 7 * a), (27, 4 + 7 * b), w=1.4)
    for i in range(3): p.dot(7, 4 + 7 * i, 'k'); p.dot(27, 4 + 7 * i, 'k')
@pic('FLIN')
def _(p): p.text('{b}X{k}+{o}Y', 15, size=12)
@pic('FUNIF')
def _(p): p.rect('y', 8, 7, 27, 19); p.axes(); p.line('b', (8, 18.5), (8, 7), (27, 7), (27, 18.5))
@pic('FPDF')
def _(p): p.poly('l', [(5, 19), (13, 7.7), (13, 19)]); p.poly('y', [(13, 19), (13, 7.7), (16, 4), (30, 19)]); p.axes(); p.line('b', (5, 18.5), (16, 4), (30, 18.5)); p.line('o', (13, 8), (13, 18.5), w=1.2)
@pic('FDRV')
def _(p):
    p.axes()
    for x, y in ((7, 13), (13, 6), (19, 10), (25, 4), (30, 15)): p.line('b', (x, 18.5), (x, y), w=1.4); p.dot(x, y, q=1.8)
@pic('FPOIS')
def _(p): p.axes(); bars(p, (6, 12, 15, 13, 9, 5, 3, 2, 1), lambda i: 'o' if i == 2 else 'b')
@pic('FGEO')
def _(p): x_mark(p, 6, 11, 'o', 2.7); x_mark(p, 15.5, 11, 'o', 2.7); tick(p, 22.5, 11, 'b', 1.5)
@pic('FGROUP')
def _(p):
    for x, c in ((7, 'b'), (27, 'b'), (17, 'o')): p.dot(x, 7.4, c, 2.9); p.poly(c, [(x - 4.4, 19), (x - 4, 14), (x - 2, 11.6), (x + 2, 11.6), (x + 4, 14), (x + 4.4, 19)])
@pic('FSIM')
def _(p):
    p.rect('b', 9, 2, 26, 20); p.rect('w', 10.5, 3.5, 24.5, 18.5)
    for x, y in ((13.6, 6.9), (21.4, 6.9), (17.5, 11), (13.6, 15.1), (21.4, 15.1)): p.dot(x, y, q=1.6)
@pic('FSAY')
def _(p): bubble(p); p.rect('k', 8, 5, 26, 6); p.rect('k', 8, 8, 26, 9); p.rect('k', 8, 11, 19, 12)
@pic('MDIM')
def _(p): p.text('M{b}L{o}T', 15)
@pic('MCOL')
def _(p): p.rect('k', 2, 18, 32, 19); p.dot(8, 13, 'b', 4.7); p.dot(26, 13, 'o', 4.7); p.arrow('b', 4, 4, 14, 4, w=1.4, h=4); p.arrow('o', 30, 4, 20, 4, w=1.4, h=4)
@pic('MOBL')
def _(p): p.dash('k', 3, 20, 31, 2, w=.9); p.dot(13, 13.6, 'b', 4.7); p.dot(21, 8.4, 'o', 4.7); p.arrow('b', 2, 9, 8.5, 11.5, w=1.4, h=4); p.arrow('o', 25.5, 10.5, 32, 15, w=1.4, h=4)
@pic('MWALL')
def _(p): hatch(p); p.line('b', (4, 3), (15, 15), w=1.4); p.arrow('b', 15, 15, 30, 6.5, w=1.4); p.dot(15, 14.8, q=3)
@pic('MIMP')
def _(p): p.dot(17, 11, 'b', 4.8); p.arrow('o', 2, 11, 11.5, 11, w=2.4, h=5.6); p.arrow('b', 23, 11, 32, 11, w=1.2, h=4)
@pic('MPOW')
def _(p): p.text('{o}P{k}={b}Fv', 15)
@pic('MWE')
def _(p): p.plot('k', lambda x: 13 + 6 * cos((x - 28) * pi / 26) if x < 28 else 19, 2, 32, 1.4); p.dot(6, 4.4, 'b', 2.8); p.dot(26, 15.8, q=2.8); p.arrow('o', 14, 6, 21, 11.5, w=1.3, h=3.8)
@pic('MBLK')
def _(p):
    p.poly('l', [(2, 13), (22, 13), (22, 21), (2, 21)]); p.rect('k', 2, 12, 22, 13); p.rect('k', 21, 12, 22, 21); block(p, 4, 5, 8, 7, 'b', 'w'); p.line('k', (12, 8.5), (24, 8.5), w=1); p.line('k', (27, 11), (27, 14), w=1)
    p.ring(24, 11, 2.6, 'k', 'y', w=1.2); block(p, 24, 14, 7, 6)
@pic('MHC')
def _(p): p.rect('k', 11, 1, 23, 2); p.ring(17, 16, 11.5, 'b', 'l', w=1.4, e=.33); p.dash('k', 17, 2, 17, 16, w=1); p.line('k', (17, 2), (27.5, 15), w=1.3); p.dot(27.5, 15.4, q=2.7)
@pic('MVC')
def _(p): p.ring(17, 11, 8.3); p.line('k', (17, 11), (23.6, 5.2), w=1.3); p.dot(17, 11, 'k', 1.5); p.dot(23.4, 5.4, q=2.7)
@pic('MCOMP')
def _(p): v = [(5, 2.5), (13, 2.5), (13, 11), (29, 11), (29, 19.5), (5, 19.5)]; p.poly('l', v); p.line('b', *v, v[0], w=1.5); p.dot(14, 13.4, q=2.3)
@pic('MCOMC')
def _(p): f = lambda x: 17.5 - .0205 * (x - 3) ** 2; p.under('l', f, 3, 29); p.axes(); p.plot('b', f, 3.5, 29); p.line('b', (29, f(29)), (29, 18.5), w=1.4); p.dot(22, 14.8, q=2.2)
@pic('MTOP')
def _(p):
    p.line('k', (3, 20), (31, 20), (31, 11.5), (3, 20), w=1.3); v = [(14, 16.4), (10, 3.4), (16.6, 1.3), (20.6, 14.3)]; p.poly('p', v); p.line('o', *v, v[0], w=1.4); p.arrow('b', 15.3, 9, 15.3, 20, w=1.3, h=3.6)
@pic('MPT')
def _(p): p.arrow('b', 17, 12, 4, 5); p.arrow('b', 17, 12, 30, 7); p.arrow('o', 17, 12, 15, 21.5); p.dot(17, 12, 'k', 2.2)
@pic('MCPL')
def _(p): p.rect('k', 6, 10, 28, 12); p.arrow('o', 7, 10, 7, 1.5); p.arrow('o', 27, 12, 27, 20.5); p.dot(17, 11, 'b', 2.6)
@pic('MROD')
def _(p): p.rect('k', 27, 1, 28, 20); p.rect('k', 3, 19, 28, 20); [p.line('k', (28.4, y + 2.4), (31, y), w=.8) for y in range(2, 18, 4)]; p.line('b', (8, 18), (26, 5), w=2.4); p.arrow('o', 26, 5, 16, 5, w=1.3, h=3.8)
@pic('MIPL')
def _(p): p.poly('y', [(3, 19.4), (31, 19.4), (31, 10)]); p.line('k', (3, 19.4), (31, 19.4), (31, 10), (3, 19.4), w=1.2); p.line('b', *[(4 + 21.5 * t, 18.6 - 38 * t + 31.4 * t * t) for t in [i / 40 for i in range(41)]]); p.dot(25.5, 11.6, q=2.1)
@pic('MTRJ')
def _(p): p.rect('k', 2, 19, 33, 20); p.rect('k', 22, 10, 24, 19); f = arch(3, 32, 4); p.plot('b', f, 3.5, 32, 1.5); p.dot(9, f(9), q=2.2)
@pic('MSPR')
def _(p): hatch(p, 'wall'); p.line('b', (5, 11), (7, 11), *[(8 + 1.9 * i, 7 if i % 2 else 15) for i in range(7)], (21, 11), (23, 11), w=1.4); block(p, 23, 7, 8, 8)
@pic('MSHM')
def _(p): p.rect('k', 10, 1, 25, 2); p.arc('b', 17.5, 2, 15, 232, 308, w=1.2); p.line('k', (17.5, 2), (26, 14), w=1.2); p.dash('k', 17.5, 2, 9, 14, w=1); p.dot(26.3, 14.4, q=2.8); p.dot(8.7, 14.4, 'l', 2.4)
@pic('MVEC')
def _(p): p.axes(); p.plot('b', lambda x: 16.5 - .03 * (x - 4) ** 2 if x < 18 else 10.6 - .4 * (x - 18) + 0, 5, 18); p.arrow('o', 18, 10.6, 30, 1.8); p.dot(18, 10.6, 'k', 2.1)
@pic('MVF')
def _(p): p.rect('k', 2, 19, 33, 20); [p.arrow('o', 4, y, x, y, w=1.3, h=3.8) for y, x in ((4, 11), (10, 15), (16, 20))]; block(p, 23, 10, 9, 9, 'b', 'l')
@pic('MPEG')
def _(p): p.rect('k', 2, 19, 33, 20); p.line('b', (4, 18), (30, 3.5), w=2.3); p.dot(20, 12.4, q=2.6); p.arrow('o', 18.8, 9.2, 15.2, 2.8, w=1.3, h=3.8)
@pic('MAIR')
def _(p): p.rect('k', 2, 19, 33, 20); p.plot('b', arch(3, 31, 6), 3.5, 17, 1.5); p.plot('b', arch(3, 31, 6), 17, 30.5, 1.5); p.dot(4, 17, 'k', 1.9); p.dot(30, 17, 'k', 1.9); p.dot(17, 6, q=2.7)
@pic('MSAY')
def _(p): bubble(p); block(p, 8, 6, 6, 6); p.arrow('k', 15, 9, 26, 9, w=1.4, h=4)
@pic('DISCR')
def _(p):
    n = ((5, 11), (13, 3), (13, 18.5), (24, 5), (29, 16))
    for a, b in ((0, 1), (1, 2), (3, 4), (2, 4)): p.line('k', n[a], n[b], w=1)
    for a, b in ((0, 2), (2, 3), (1, 3)): p.line('o', n[a], n[b], w=1.7)
    for x, y in n: p.dot(x, y, 'b', 2.5)
# Edexcel
@pic('NAPPROX')
def _(p): p.axes(); bars(p, (1, 3, 7, 12, 14, 12, 7, 3, 1), lambda i: 'l'); p.plot('b', bell(s=5.4, h=14.5), 4, 32, 1.5)
@pic('LADDER')
def _(p):
    p.rect('k', 28, 1, 29, 20); p.rect('k', 3, 19, 33, 20); p.line('b', (8, 18), (24, 2), w=1.4); p.line('b', (12.4, 18.6), (27.4, 3.6), w=1.4)
    for i in range(1, 5): p.line('o', (8 + 3.4 * i, 18 - 3.4 * i), (11.6 + 3.3 * i, 19 - 3.3 * i), w=1.2)
@pic('STAGES')
def _(p): p.poly('y', [(3, 19), (9, 11), (16, 11), (21, 4), (26, 4), (31, 19)]); p.axes(); [p.dash('o', x, y, x, 19, w=1) for x, y in ((9.5, 11), (16.5, 11), (21.5, 5), (26, 5))]; p.line('b', (3.5, 18.5), (9, 11), (16, 11), (21, 4), (26, 4), (31, 18.5), w=1.6)
@pic('VLINE')
def _(p): p.line('b', (3, 19), (31, 3)); p.dot(8, 16.2, 'k'); p.dot(26, 5.8, 'k'); p.dot(17, 11, q=2.5)
@pic('VENN')
def _(p): p.line('k', (2.5, 1.5), (31.5, 1.5), (31.5, 20.5), (2.5, 20.5), (2.5, 1.5), w=1); p.ring(13, 11, 6, 'b', 'l', w=1.5); p.ring(21, 11, 6, 'o', w=1.5)
@pic('TABLE')
def _(p): table(p, {(0, 0): 'l', (1, 0): 'l', (2, 0): 'l', (2, 1): 'y', (2, 2): 'o', (1, 2): 'y', (0, 2): 'y'})
@pic('BOTH')
def _(p): p.axes(); f = bell(12, 3.6, 14); g = bell(22, 4.2, 9); p.under('p', g, 13, 32); p.plot('b', f, 4, 24, 1.5); p.plot('o', g, 12, 32, 1.5); p.rect('k', 2, 19, 33, 20)
@pic('PROFIT')
def _(p): p.axes(); bars(p, (4, 7, 9, 12), lambda i: 'o' if i == 3 else 'l', 6, 5, 1); p.arrow('b', 5, 11, 26, 2.2, w=1.4, h=4)
@pic('JOINT')
def _(p):
    p.ring(17, 11, 9, 'b', 'l'); p.poly('y', [(17, 11)] + [(17 + 8.4 * cos(math.radians(a)), 11 - 8.4 * sin(math.radians(a))) for a in range(-30, 91, 5)])
    for a in (90, 210, 330): p.line('b', (17, 11), (17 + 9 * cos(math.radians(a)), 11 - 9 * sin(math.radians(a))), w=1.3)
    p.arrow('o', 17, 11, 24, 7, w=1.6, h=4); p.dot(17, 11, 'k', 1.6)
@pic('HIST')
def _(p): p.rect('l', 5, 12, 10, 19); p.rect('l', 11, 7, 14, 19); p.rect('o', 15, 3, 18, 19); p.rect('l', 19, 9, 24, 19); p.rect('l', 25, 15, 32, 19); p.axes()
@pic('HCURVE')
def _(p): p.axes(); bars(p, (3, 8, 14, 13, 7, 3), lambda i: 'l', 5, 4, 0.5); p.plot('o', bell(18, 5.5, 14.5), 4, 32, 1.5)
@pic('IMAGE')
def _(p): p.axes(); p.dot(8.5, 14, 'b', 2.4); p.arrow('k', 11.5, 12.3, 23, 6.6, w=1.2, h=4); p.dot(26.5, 5, q=2.4)
@pic('EFUNC')
def _(p): p.text('{b}f{o}g{k}(x)', 15)
@pic('FIT')
def _(p):
    p.axes(); f = arch(3, 33, 4.5, 20); p.plot('b', f, 5, 31)
    for x in (8, 18, 27): p.dot(x, f(x), q=2.1)
@pic('CROSS')
def _(p): p.axes(); p.plot('b', lambda x: 17.3 - 14 * (1 - 4 * (x - 5) * (31 - x) / 676), 5.5, 30.5); [p.line('o', (4, y), (32, y - 5), w=1.2) for y in (10, 15, 20.4)]; p.rect('w', 3, 20, 33, 22)
@pic('TERMS')
def _(p): p.text('{o}k{k},2{o}k', 15)
@pic('RECUR')
def _(p): p.text('{b}u_n_+_1', 14, size=12)
@pic('ELOGS')
def _(p): p.text('log{o}a{b}b', 14, size=9)
@pic('LOGAB')
def _(p): p.text('log{o}a{b}b', 14, size=9)
@pic('COEF')
def _(p): p.text('+{o}k{b}x^2', 15)
@pic('EPROOF')
def _(p): p.text('2{o}n{k}+1', 15)
@pic('WAVE')
def _(p):
    p.axes(); p.dash('k', 4, 10.5, 33, 10.5, w=.9); p.plot('b', lambda x: 10.5 - 6 * sin((x - 4) * pi / 7.2), 4, 32.8)
    for x in (7.6, 22): p.dot(x, 4.5)
@pic('')
def _(p):
    p.line('k', (8, 1.6), (22, 1.6), (26, 5.6), (26, 20.4), (8, 20.4), (8, 1.6), w=1.2); p.text('{b}?', 16, size=12)

def types():
    t = re.search(r'enum \{ (XS_STAT.*?XS_N) \};', open(os.path.join(ROOT, 'src', 'x_solve.h'), encoding='utf-8').read(), re.S).group(1)
    return [x for x in re.findall(r'XS_(\w+)', re.sub(r'/\*.*?\*/', '', t, flags=re.S)) if x != 'N']

# added after the 16 colours were chosen: drawn with them as they are, so that no picture before them changes
AFTER = 'FEIG FDET FTRM FLIM FINEQ FRAT FCON FARC FRED FSIMP FEUL FOSC FHFN FPTEST FEXPO'.split()

# V200FMOPTS: the other boards' Further options
@pic('FREC')
def _(p): p.text('{b}u_n_+_1{k}=', 9); p.text('{o}3u_n', 19)
@pic('FSURF')
def _(p): p.ring(17, 11, 14.5, 'b', 'l', 1.4, .62); p.ring(17, 11, 9.5, 'b', None, 1.3, .62); p.ring(17, 11, 5, 'b', None, 1.2, .62); p.dot(17, 11)
@pic('FGRP')
def _(p): table(p, {(0, 0): 'l', (1, 0): 'y', (2, 0): 'o', (0, 1): 'y', (1, 1): 'o', (2, 1): 'l', (0, 2): 'o', (1, 2): 'l', (2, 2): 'y'})
@pic('FBIN')
def _(p): p.ring(17, 11, 5.5, 'o', None, 1.4); p.line('o', (14.6, 8.6), (19.4, 13.4), w=1.4); p.line('o', (19.4, 8.6), (14.6, 13.4), w=1.4); p.text('{b}a', 14, 3); p.text('{b}b', 15, 25)
@pic('FHCF')
def _(p): p.text('{b}84,{o}36', 15)
@pic('FMOD')
def _(p):
    p.ring(17, 11, 9, 'k', None, 1.3)
    for i in range(5): t = i * 2 * pi / 5 - pi / 2; p.dot(17 + 9 * cos(t), 11 + 9 * sin(t), 'b', 1.8)
    p.arrow('o', 17, 11, 22.5, 14.6, w=1.5, h=4)
@pic('FPOW')
def _(p): p.text('{b}7^2^3', 16, 3); p.text('{k}÷{o}5', 16, 19)
@pic('FBASE')
def _(p): p.text('{b}101{o}_2', 14)
@pic('FDIV')
def _(p): p.text('{b}4', 15, 4); p.text('{o}?', 16, 13, 12); p.text('{b}2', 15, 24)
@pic('FCNT')
def _(p):
    for x, r in ((3, 'b'), (13, 'o'), (23, 'l')): p.rect('k', x, 11, x + 9, 20); p.rect(r, x + 1, 12, x + 8, 19)
    p.arc('k', 17.5, 11, 9.5, 25, 155, 1.3); p.poly('k', [(6.6, 9.6), (11.4, 7.4), (7.2, 5)])
@pic('FTAY')
def _(p): p.text('{k}({b}x-a{k})^{o}n', 15, size=10)
@pic('FDSR')
def _(p): p.text('{b}y{k}={o}x^n', 15)
@pic('FLBN')
def _(p): p.text('({b}u{o}v{k})^{o}n', 15)
@pic('FTAN')
def _(p): p.text('{o}t{k}=tan', 9); p.text('{b}x÷2', 20)
@pic('FDSB')
def _(p): p.text('{b}y', 14, 2); p.arrow('k', 11, 11, 18, 11, w=1.3, h=4); p.text('{o}vx', 14, 20)
@pic('FCH')
def _(p): p.text('{o}M^3{k}→{b}M', 15, size=9)
@pic('FWPL')
def _(p): p.ring(7, 11, 5, 'b', None, 1.6); p.arrow('k', 14, 11, 21.5, 11, w=1.3, h=4); p.line('o', (24, 19), (32, 3), w=1.8)
@pic('FDIR')
def _(p): p.arrow('k', 9, 16, 32, 16, w=1.2, h=4); p.arrow('k', 9, 16, 9, 2, w=1.2, h=4); p.arrow('b', 9, 16, 25, 4.5, w=1.7, h=4.5); p.arc('o', 9, 16, 9, 0, 34, 1.5)
@pic('FCNB')
def _(p): p.ring(19, 11, 13, 'b', None, 1.6, .62); p.dot(10.5, 11, 'o', 2); p.dot(27.5, 11, 'o', 2); p.line('l', (3, 2), (3, 20), w=1.6)
@pic('NITR')
def _(p):
    p.rect('k', 2, 11, 33, 12); f = lambda x: 19 - .022 * (x - 3) ** 2; p.plot('b', f, 4, 31)
    p.line('o', (9, f(9)), (29, f(29)), w=1.3); p.dash('o', 9, 11, 9, f(9), 1.2); p.dash('o', 29, 11, 29, f(29), 1.2); p.dot(21.2, 11.5, 'k', 1.8)
@pic('NSEQ')
def _(p):
    p.axes(); p.dash('o', 4, 6, 32, 6, 1.2)
    for i, h in enumerate((16, 11, 8.5, 7.2, 6.6)): p.dot(7 + 5.6 * i, h, 'b', 1.8)
@pic('NQUA')
def _(p):
    f = lambda x: 16 - .017 * (x - 3) ** 2
    for x in (5, 14, 23): p.rect('b', x, round(f(x + 4.5)), x + 9, 19); p.rect('l', x + 1, round(f(x + 4.5)) + 1, x + 8, 19)
    p.axes(); p.plot('o', f, 4, 32)
@pic('NDIF')
def _(p): p.axes(); f = lambda x: 17.5 - .018 * (x - 3) ** 2; p.plot('b', f, 4, 31); p.line('o', (10, f(10)), (27, f(27)), w=1.4); p.dot(10, f(10)); p.dot(27, f(27)); p.dot(18.5, f(18.5), 'k', 1.7)
@pic('NPOL')
def _(p):
    p.axes(); f = lambda x: 11 - 6 * sin((x - 5) * pi / 12); p.plot('b', f, 4, 31, 1.4)
    for x in (6, 13, 21, 29): p.dot(x, f(x))
@pic('NERR')
def _(p): p.text('{b}x{o}±', 16, size=12)
@pic('SPGF')
def _(p): p.text('{b}Σ', 17, 5, 12); p.text('{o}t^n', 17, 18)
@pic('SVAR')
def _(p): p.axes(); p.plot('b', bell(17.5, 3), 5, 30, 1.6); p.plot('o', bell(17.5, 7, 8), 4, 32, 1.6)
@pic('STWO')
def _(p): p.axes(); p.plot('b', bell(12, 3.4, 13), 4, 24, 1.6); p.plot('o', bell(23, 3.4, 13), 12, 33, 1.6)
@pic('SRANK')
def _(p):
    p.rect('k', 2, 15, 33, 16)
    for i, r in enumerate('bbobobo'): p.dot(5 + 4.2 * i, 15.5, r, 1.9); p.rect(r, round(4 + 4.2 * i), 12 - round(1.4 * (i + 1)), round(4 + 4.2 * i) + 2, 12)
@pic('SESTM')
def _(p):
    p.ring(17, 11, 9.5, 'k', None, 1.2); p.ring(17, 11, 4.5, 'k', None, 1.2)
    for x, y in ((16, 10), (19, 12), (16.5, 13), (19, 8.8)): p.dot(x, y, 'o', 1.5)
@pic('MSUC')
def _(p): p.ring(5, 13, 4, 'b', 'l', 1.4); p.ring(16, 13, 4, 'o', None, 1.4); p.arrow('k', 21, 13, 28, 13, w=1.2, h=3.6); p.line('k', (31, 3), (31, 20), w=2); p.arrow('o', 27, 6, 16, 6, w=1.2, h=3.6)
@pic('FRSS')
def _(p):
    p.axes(); f = lambda x: 16.5 - .42 * (x - 5)
    p.line('b', (5, 16.5), (32, f(32)), w=1.5)
    for x, y in ((10, 9.4), (23, 13.6)): p.rect('o', *((x, y, x + f(x) - y, f(x)) if y < f(x) else (x, f(x), x + y - f(x), y))); p.dot(x, y, 'k', 1.8)
AFTER += 'FREC FSURF FGRP FBIN FHCF FMOD FPOW FBASE FDIV FCNT FTAY FDSR FLBN FTAN FDSB FCH FWPL FDIR FCNB NITR NSEQ NQUA NDIF NPOL NERR SPGF SVAR STWO SRANK SESTM MSUC FRSS'.split()

def main():
    font()
    global Z
    for n, f in DRAW: p = Pic(); f(p); P[n] = p
    kinds = [t for t in types() if t in P] + ['']
    a = np.stack([np.clip(P[t].render(), 0, 255) for t in kinds])
    # every pixel is a pair of colours (white row, black row): 16 pairs for all pictures, the plain ones first
    fix = [ROLE['w'][0] + ROLE['w'][1]] + [ROLE[r][0] + ROLE[r][1] for r in 'kbolyp']
    v = a[[t not in AFTER for t in kinds]].reshape(-1, 6); u, cnt = np.unique(np.round(v / 4) * 4, axis=0, return_counts=True)
    c = np.array(fix, float)
    while len(c) < NCOL:                    # the pair furthest from the ones there are (weighed by how often), then k-means
        d = ((u[:, None] - c[None]) ** 2).sum(2).min(1); c = np.vstack([c, u[np.argmax(d * cnt ** .5)]])
    for _ in range(40):
        k = ((u[:, None] - c[None]) ** 2).sum(2).argmin(1)
        for i in range(len(fix), NCOL):
            if (k == i).any(): c[i] = (u[k == i] * cnt[k == i, None]).sum(0) / cnt[k == i].sum()
    u, inv = np.unique(np.round(a.reshape(-1, 6) / 4) * 4, axis=0, return_inverse=True)
    k = ((u[:, None] - c[None]) ** 2).sum(2).argmin(1)[inv.reshape(-1)].reshape(len(kinds), H, W)
    # a theme keeps the colours it has worked out in small tables (theme.c CHASH: 512 on the page, 256 on a lit row): two
    # of ours in one place would push each other out at every pixel, so one of them moves by a step nobody sees
    pal = []
    for j, mask in ((0, 511), (3, 255)):
        used, p = {}, []
        for q in c:
            r, g, b = (round(q[j + i] * m / 255) for i, m in enumerate((31, 63, 31)))
            near = sorted(((abs(x) + abs(y) + abs(z), x, y, z) for x in range(-2, 3) for y in range(-2, 3) for z in range(-2, 3)))
            for _, x, y, z in near if len(p) > 1 else near[:1]:
                if not (0 <= r + x < 32 and 0 <= g + y < 64 and 0 <= b + z < 32): continue
                v = r + x << 11 | g + y << 5 | b + z; h = (v ^ v >> 9 ^ v >> 4) & mask
                if h not in used: break
            assert h not in used
            used[h] = 1; p.append(v)
        pal.append(p)
    raw = np.zeros((len(kinds), H, W // 2), np.uint8); raw[:] = k[..., ::2] << 4 | k[..., 1::2]
    import deflate
    z = deflate.pack(raw.tobytes())
    out = ['/* Generated by tools/mkqpics.py: do not edit. The pictures of Question\'s list: %d, %d x %d, 4 bits a pixel */' % (len(kinds), W, H),
           '#define QPIC_W %d' % W, '#define QPIC_H %d' % H, '#define QPIC_N %d' % len(kinds),
           '/* the colours on a white row, and on the black bar */', 'static uint16_t const qpic_pal[2][16] = {']
    out += ['    { %s },' % ', '.join('0x%04x' % v for v in p) for p in pal]
    out += ['};', '/* a type\'s picture + 1 (0: it has none, the last one is drawn) */', 'static uint8_t const qpic_of[XS_N] = {']
    row = '   '
    for i, t in enumerate(kinds[:-1]):
        e = ' [XS_%s] = %d,' % (t, i + 1)
        if len(row + e) > 118: out.append(row); row = '   '
        row += e
    out += [row, '};', 'static uint8_t const qpic_z[%d] = {' % len(z)] + ['    ' + ','.join(str(b) for b in z[i:i + 32]) + ',' for i in range(0, len(z), 32)] + ['};']
    open(os.path.join(ROOT, 'src', 'qpics.h'), 'w').write('\n'.join(out) + '\n')
    print('%d pictures, %d bytes, %d packed' % (len(kinds), raw.size, len(z)))
    # the Question app's: those without a logo (and the last one, for a type without a drawing), one stream for each
    logo = set(re.findall(r'\[XS_(\w+)\] = \d+', open(os.path.join(ROOT, 'src', 'question.c'), encoding='utf-8').read()))
    Z, BIG = 2, {}
    for n, f in DRAW:
        if n in kinds and n not in logo: p = Pic(); f(p); BIG[n] = np.clip(p.render(), 0, 255)
    Z, big, of = 1, [n for n in kinds if n in BIG], []
    out = ['/* Generated by tools/mkqpics.py: do not edit. %d pictures of %d x %d, 4 bits a pixel, qpics.h\'s colours */' % (len(big), 2 * W, 2 * H)]
    data = b''
    for n in big:
        u, inv = np.unique(BIG[n].reshape(-1, 6), axis=0, return_inverse=True)
        k = ((u[:, None] - c[None]) ** 2).sum(2).argmin(1)[inv.reshape(-1)].reshape(2 * H, 2 * W).astype(np.uint8)
        of.append(len(data)); data += deflate.pack((k[:, ::2] << 4 | k[:, 1::2]).tobytes())
    out += ['#define QBIG_N %d' % len(big), 'static uint16_t const qbig_at[QBIG_N + 1] = {'] + ['    ' + ', '.join(map(str, (of + [len(data)])[i:i + 16])) + ',' for i in range(0, len(of) + 1, 16)]
    out += ['};', '/* a type\'s picture + 1 */', 'static uint8_t const qbig_of[XS_N] = {']; row = '   '
    for i, t in enumerate(big[:-1]):
        e = ' [XS_%s] = %d,' % (t, i + 1)
        if len(row + e) > 118: out.append(row); row = '   '
        row += e
    out += [row, '};', 'static uint8_t const qbig_z[%d] = {' % len(data)] + ['    ' + ','.join(str(b) for b in data[i:i + 32]) + ',' for i in range(0, len(data), 32)] + ['};']
    open(os.path.join(ROOT, 'src', 'qpics_big.h'), 'w').write('\n'.join(out) + '\n')
    print('%d large ones, %d packed' % (len(big), len(data)))
    if '--sheet' in sys.argv:
        Z = 4; ks = [n for n, _ in DRAW]; big = Image.new('RGB', (10 * (W * Z + 8), (len(ks) + 9) // 10 * (H * 2 * Z + 18)), (128, 128, 128)); d = ImageDraw.Draw(big)
        for i, t in enumerate(ks):
            r = np.clip(P[t].render(), 0, 255).astype(np.uint8); x, y = i % 10 * (W * Z + 8), i // 10 * (H * 2 * Z + 18)
            for j in (0, 1): big.paste(Image.fromarray(r[..., 3 * j:3 * j + 3]).resize((W * Z, H * Z), 0), (x, y + j * H * Z))
            d.text((x + 2, y + 2 * H * Z + 2), t or 'any other', fill='white')
        big.save(sys.argv[-1], optimize=True)
    if '--big' in sys.argv:
        im = Image.new('RGB', (10 * 72, (len(big) + 9) // 10 * 92), (128, 128, 128))
        for i, n in enumerate(big):
            r = BIG[n].reshape(-1, 6); r = c[((r[:, None] - c[None]) ** 2).sum(2).argmin(1)].reshape(2 * H, 2 * W, 6).astype(np.uint8)
            for j in (0, 1): im.paste(Image.fromarray(r[..., 3 * j:3 * j + 3]), (i % 10 * 72, i // 10 * 92 + j * 2 * H))
        im.save(sys.argv[sys.argv.index('--big') + 1])
NCOL = 16
if __name__ == '__main__': main()
