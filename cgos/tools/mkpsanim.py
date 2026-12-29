#!/usr/bin/env python3
"""V101PROBSIM2: Prob Sim's animations, cut from the OS's own frames (cgemu --os, OS 02.20) into
src/probsim_anim_data.c (run-length sprites, 3-bit colour, LZ-packed: probsim.c unpacks them while an
animation plays) and assets/ps_anim.png (every sprite, to look at). The spinner's arrow is not a sprite:
probsim.c draws it at any angle (its wheel, hub and box are).

  python3 tools/mkpsanim.py capture [DIR]   run the emulator (~/dev/cg100/bin/cgemu) for the frames (DIR: /tmp/psanim)
  python3 tools/mkpsanim.py [DIR]           cut the sprites and write the C file

The frames are Casio's screens, so they stay out of git (as the scrape does; the few the tests compare
with are in tests/v101probsim_ref/anim, as its other references); the sprites in the C file
are what CG100+ draws, the same way assets/ps_icons.png is cut from the OS.
Timing: every capture is -raw -key-ms 10 with a shot every 10 ms after NEXTTAB: shot i is 20 + 10 i ms
after the key, so a frame first seen at shot i started at 15 + 10 i (to 5 ms)."""
import os, re, sys, json, glob, subprocess
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from decimal import Decimal as Dm, getcontext, ROUND_FLOOR, ROUND_HALF_UP, ROUND_DOWN

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CGEMU = os.path.expanduser('~/dev/cg100/bin/cgemu')
WHITE = (248, 252, 248)

# ---- Casio's generator (as tests/v101probsimtest.py) to pick seeds that show each face ----
getcontext().prec = 50
M = 4294967295
def _xs(x):
    x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff
    return x
def _r15(d):
    return d if d == 0 else d.quantize(Dm(1).scaleb(d.adjusted() - 14), rounding=ROUND_HALF_UP)
class Gen:
    def __init__(s, seed=1):
        s.u = Dm(seed).scaleb(-5); s.step(); s.step()
    def step(s):
        s.u = _r15(Dm(_xs(int(_r15(s.u * M).to_integral_value(rounding=ROUND_FLOOR)))) / M)
    def ran(s):
        s.step(); return s.u.quantize(Dm(1).scaleb(-10), rounding=ROUND_DOWN)
    def int(s, n): return int(s.ran() * n)

# ---- the emulator's keys (US HOME: Prob Sim is SIN) ----
ROWS = {'coin': ['trials', 'coins', 'refresh', 'seed'], 'dice': ['trials', 'dice', 'sides', 'refresh', 'seed'],
        'spin': ['trials', 'sections', 'refresh', 'seed'], 'marb': ['trials', 'types', 'repl', 'refresh', 'seed'],
        'card': ['trials', 'decks', 'decksize', 'repl', 'refresh', 'seed'],
        'rand': ['trials', 'nums', 'start', 'end', 'repeat', 'refresh', 'seed']}
LISTPOS = {'coin': 0, 'dice': 1, 'spin': 2, 'marb': 3, 'card': 4, 'rand': 5}
CHOICES = {'coins': [1, 2, 3], 'dice': [1, 2, 3], 'decks': [1, 2, 3], 'sides': [4, 6, 8, 12, 20],
           'sections': [2, 3, 4, 5, 6, 7, 8], 'types': [2, 3, 4, 5], 'decksize': [32, 52], 'nums': [1, 2, 3, 4, 5, 6],
           'repl': ['On', 'Off'], 'repeat': ['On', 'Off'], 'refresh': ['1', '20', '50', 'Last']}
def route(act, o):
    k = ['SIN', 'wait=1500']
    lp = LISTPOS[act]
    k += ['DOWN'] * lp if lp <= 3 else ['UP'] * (6 - lp)
    k += ['OK', 'wait=500']
    row = 0
    for f, v in o.items():
        r = ROWS[act].index(f)
        k += ['DOWN'] * max(0, r - row) + ['UP'] * max(0, row - r); row = r
        if f in CHOICES: k += ['OK', 'wait=400'] + ['DOWN'] * CHOICES[f].index(v) + ['EXE', 'wait=400']
        else: k += list(str(v)) + ['EXE', 'wait=400']
    out = []
    for x in k:
        out.append(x)
        if not x.startswith('wait='): out.append('wait=150')
    return out + ['NEXTTAB']

def run(d, act, o, shots, every=10, at=None):
    os.makedirs(d, exist_ok=True)
    steps = route(act, o)
    if at is not None: steps += ['wait=%d' % at, 'shot=%s/f000.png' % d]
    else:
        for i in range(shots): steps += ['wait=%d' % every, 'shot=%s/f%03d.png' % (d, i)]
    subprocess.run([CGEMU, '--os', '-raw', '-key-ms', '10'] + steps, check=True, capture_output=True)

def dice_seeds(sides):
    need, out, s = set(range(1, sides + 1)), [], 1
    while need:
        g = Gen(s); v = [1 + g.int(sides) for _ in range(3)]
        if need & set(v): out.append(s); need -= set(v)
        s += 1
    return out
def card_seeds():
    ranks, suits, out, s = set(range(13)), set(range(4)), [], 1
    while ranks or suits:
        c = Gen(s).int(52)
        if c % 13 in ranks or c // 13 in suits: out.append(s); ranks.discard(c % 13); suits.discard(c // 13)
        s += 1
    return out

# (name, activity, setup, shots or None for one shot at 'at' ms)
def captures():
    c = [('coin', 'coin', {}, 200), ('coin_again', None, None, 200), ('dice', 'dice', {}, 200),
         ('busy', 'dice', {'trials': 200}, 450),
         ('marb', 'marb', {}, 160), ('card', 'card', {}, 160)]
    for s in (4, 8, 12, 20): c.append(('roll%d' % s, 'dice', {'sides': s}, 120))
    for n in (2, 3):
        for s in (1, 3): c.append(('coin%d_s%d' % (n, s), 'coin', {'coins': n, 'seed': s}, None, 1600))
    c.append(('coin1_s2', 'coin', {'seed': 2}, None, 1600))
    for sides in (4, 6, 8, 12, 20):
        for s in dice_seeds(sides): c.append(('face%d_s%d' % (sides, s), 'dice', {'dice': 3, 'sides': sides, 'seed': s}, None, 1400))
    for n in (1, 2):
        c.append(('dicen%d' % n, 'dice', {'dice': n, 'sides': 8}, None, 1400))
    for s in card_seeds(): c.append(('card_s%d' % s, 'card', {'seed': s}, None, 1200))
    for s, t in ((12, 'B'), (5, 'C'), (3, 'D'), (2, 'E')): c.append(('marb_%s' % t, 'marb', {'seed': s}, None, 1000))
    for n in range(2, 9): c.append(('spin%d' % n, 'spin', {'sections': n}, 130))
    for n in range(1, 7): c.append(('rand_n%d' % n, 'rand', {'nums': n, 'end': 99, 'repeat': 'On'}, 260))
    for n in (1, 6): c.append(('rand_e9n%d' % n, 'rand', {'nums': n, 'end': 9, 'repeat': 'On'}, 260))
    return c

def capture(top):
    import concurrent.futures as cf
    jobs = []
    for c in captures():
        name, act, o = c[0], c[1], c[2]
        d = os.path.join(top, name)
        if name == 'coin_again':
            # Again ([OK] on a 1-coin result)
            steps = route('coin', {}) + ['wait=3000', 'OK']
            for i in range(c[3]): steps += ['wait=10', 'shot=%s/f%03d.png' % (d, i)]
            jobs.append(('again', d, steps)); continue
        jobs.append((name, d, (act, o) + ((c[3],) if c[3] else (0, 10, c[4]))))
    def one(j):
        name, d, a = j
        if name == 'again':
            os.makedirs(d, exist_ok=True)
            subprocess.run([CGEMU, '--os', '-raw', '-key-ms', '10'] + a, check=True, capture_output=True)
        else: run(d, *a)
        return name
    with cf.ThreadPoolExecutor(8) as ex:
        for n in ex.map(one, jobs): print('captured', n)

# ---- cutting ----
def load(f): return np.asarray(Image.open(f).convert('RGB'), int)
def distinct(d):
    """[(first shot, its frame, shots it lasted)] for the shots of a capture"""
    out, prev = [], None
    for i, f in enumerate(sorted(glob.glob(d + '/f*.png'))):
        a = load(f)
        if prev is None or (a != prev).any(): out.append([i, a, 1]); prev = a
        else: out[-1][2] += 1
    return out
def ms(i): return 15 + 10 * i

# the animations' panel (measured): black spans per row; between two spans, white
SPANS = {25: [(119, 263)], 26: [(117, 265)], 27: [(116, 119), (263, 266)], 28: [(115, 117), (265, 267)],
         29: [(114, 116), (266, 268)], 30: [(114, 115), (267, 268)], 31: [(113, 115), (267, 269)],
         32: [(113, 114), (268, 270)], 184: [(113, 115), (267, 271)], 185: [(114, 115), (267, 271)],
         186: [(114, 116), (266, 270)], 187: [(115, 117), (265, 270)], 188: [(116, 119), (263, 269)],
         189: [(117, 268)], 190: [(118, 267)], 191: [(119, 266)], 192: [(120, 264)]}
for _y in range(33, 184): SPANS[_y] = [(113, 114), (268, 271)]
RING = np.zeros((216, 384), bool); INNER = np.zeros((216, 384), bool)
for _y, _sp in SPANS.items():
    for _a, _b in _sp: RING[_y, _a:_b + 1] = True
    if len(_sp) == 2: INNER[_y, _sp[0][1] + 1:_sp[1][0]] = True
def panel(a): return (a[RING] == 0).all() and INNER.any()

# 0: see-through; 7 and on take an escape byte (only the d20's "20" has them: the OS's own odd colours)
PAL = [None, WHITE, (0, 0, 0), (0, 0, 248), (248, 0, 0), (248, 0, 248), (0, 252, 0), (248, 4, 248), (0, 4, 0)]
def content(a, mask=None):
    """the panel's non-white pixels: (x0, y0, colour indices) or None"""
    m = INNER & (a != np.array(WHITE)).any(axis=2)
    if mask is not None: m &= mask
    ys, xs = np.nonzero(m)
    if not len(xs): return None
    x0, y0, x1, y1 = xs.min(), ys.min(), xs.max(), ys.max()
    return crop(a, x0, y0, x1, y1, m)
def crop(a, x0, y0, x1, y1, m=None, keep_white=False):
    sub = a[y0:y1 + 1, x0:x1 + 1]
    idx = np.zeros(sub.shape[:2], int)
    for k, c in enumerate(PAL):
        if c is None: continue
        idx[(sub == np.array(c)).all(axis=2)] = k
    if not keep_white: idx[idx == 1] = 0
    if m is not None: idx[~m[y0:y1 + 1, x0:x1 + 1]] = 0
    return (int(x0), int(y0), idx)

class Sprites:
    def __init__(s): s.list, s.key = [], {}
    def add(s, idx, name):
        k = (idx.shape, idx.tobytes())
        if k not in s.key: s.key[k] = len(s.list); s.list.append((name, idx))
        return s.key[k]
SP = Sprites()

def rle(idx):
    """3-bit colour, 5-bit run (1-32), row after row; colour 7: the next byte is the colour"""
    flat, out, i = idx.flatten(), [], 0
    while i < len(flat):
        c, n = flat[i], 1
        while i + n < len(flat) and flat[i + n] == c and n < 32: n += 1
        out.append((min(int(c), 7) << 5) | (n - 1)); i += n
        if c >= 7: out.append(int(c))
    return out

def frames_of(d, want=None):
    """the panel frames of a capture: [(start ms, frame)], then the result's ms"""
    fr = distinct(d)
    out, end = [], None
    for i, a, n in fr:
        if panel(a): out.append((ms(i), a))
        elif out: end = ms(i); break
    return out, end

def cut(top):
    data = {}
    # coin: the flight (fixed), then each coin's face on the right (coin 1 at the bottom)
    fl, end = frames_of(top + '/coin')
    fly = []
    for t, a in fl[:-1]:
        x, y, idx = content(a); fly.append((SP.add(idx, 'coin fly'), x, y, t))
    t_face = fl[-1][0]
    x, y, idx = content(fl[-1][1]); heads = SP.add(idx, 'coin heads')
    tails = SP.add(content(load(top + '/coin1_s2/f000.png'))[2], 'coin tails')
    ys = {}
    for n in (2, 3):
        a = load(top + '/coin%d_s1/f000.png' % n)           # all heads
        m = INNER & (a != np.array(WHITE)).any(axis=2)
        rows = np.nonzero(m.any(axis=1))[0]
        tops = [r for r in rows if r - 1 not in rows]
        ys[n] = sorted(tops, reverse=True)                     # coin 1 at the bottom
    ys[1] = [y]
    data['coin'] = dict(fly=fly, face_ms=t_face, end_ms=end, heads=heads, tails=tails, x=x, ys=ys)
    # the status bar's busy icon: its four turns, in order (x 354-383, rows 1-22)
    seen, busy = set(), []
    for f in sorted(glob.glob(top + '/busy/f*.png')):
        b = load(f)[1:23, 354:384]
        k = b.tobytes()
        if k in seen or not (b != 0).any(): continue
        seen.add(k); busy.append([sum(1 << (31 - x) for x in range(30) if (b[y, x] != 0).any()) for y in range(22)])
    data['busy'] = busy[:4]
    data['dice'] = cut_dice(top)
    data['marb'] = cut_marb(top)
    data['card'] = cut_card(top)
    data['spin'] = cut_spin(top)
    data['rand'] = cut_rand(top)
    ag, agend = frames_of(top + '/coin_again')
    data['coin']['again_ms'] = [t for t, a in ag]; data['coin']['again_end'] = agend
    return data

def parts(a):
    """the panel's content split into pieces one above another (blank rows between): [(x0, y0, idx)]"""
    m = INNER & (a != np.array(WHITE)).any(axis=2)
    rows = np.nonzero(m.any(axis=1))[0]
    out, run = [], []
    for r in rows:
        if run and r != run[-1] + 1: out.append(run); run = []
        run.append(r)
    if run: out.append(run)
    res = []
    for rr in out:
        mm = np.zeros_like(m); mm[rr[0]:rr[-1] + 1] = m[rr[0]:rr[-1] + 1]
        xs = np.nonzero(mm.any(axis=0))[0]
        res.append(crop(a, xs.min(), rr[0], xs.max(), rr[-1], mm))
    return res

SIDES = [4, 6, 8, 12, 20]
def cut_dice(top):
    d = {'roll': [], 'ys': {}}
    for t, s in enumerate(SIDES):
        fl, end = frames_of(top + ('/dice' if s == 6 else '/roll%d' % s))
        roll = []
        for ms_, a in fl[:-1]:
            x, y, idx = content(a); roll.append((SP.add(idx, 'd%d roll' % s), x, y, ms_))
        d['roll'].append(roll)
        if s == 6: d['face_ms'], d['end_ms'] = fl[-1][0], end
    # the faces: each side's value, die 1 at the bottom (the generator says which die shows what)
    faces = {}
    for f in sorted(glob.glob(top + '/face*_s*')):
        s, seed = map(int, os.path.basename(f)[4:].split('_s'))
        g = Gen(seed); v = [1 + g.int(s) for _ in range(3)]
        ps = parts(load(f + '/f000.png'))
        assert len(ps) == 3, f
        if s == 8: d['ys'][3] = [p[1] for p in ps][::-1]
        for k, p in enumerate(ps[::-1]): faces.setdefault(s, {})[v[k]] = p
    # (the dice sit in 45 px cells: a d8's face fills its cell; the others' offsets in it)
    ps = parts(load(top + '/dicen2/f000.png')); d['ys'][2] = [p[1] for p in ps][::-1]
    ps = parts(load(top + '/dicen1/f000.png')); d['ys'][1] = [ps[0][1]]; d['x'] = ps[0][0]
    off = {s: (fs[1][0] - d['x'], (fs[1][1] - d['ys'][3][2]) % (d['ys'][3][1] - d['ys'][3][2])) for s, fs in faces.items()}
    for s, fs in faces.items():
        for p in fs.values(): assert (p[0] - d['x'], p[1]) in [(off[s][0], y + off[s][1]) for y in d['ys'][3]], (s, p[:2])
    d['face'] = {}
    for s in SIDES:
        fs = faces[s]
        if s == 6:
            d['face'][s] = [(SP.add(fs[v][2], 'd6 %d' % v), off[s][0], off[s][1]) for v in range(1, 7)]; continue
        shapes = {p[2].shape for p in fs.values()}
        assert len(shapes) == 1, (s, shapes)
        st = np.stack([p[2] for p in fs.values()])
        # the base: each pixel's commonest colour, the number's ink only where nothing else shows there
        ink = 1 if s != 8 else 2
        base = np.zeros(st.shape[1:], int)
        for y in range(st.shape[1]):
            for x in range(st.shape[2]):
                vals = list(st[:, y, x]); other = [c for c in vals if c not in (0, ink)] or vals
                base[y, x] = max(set(other), key=other.count)
        bid = SP.add(base, 'd%d face' % s)
        nums = []
        for v in range(1, s + 1):
            idx = fs[v][2]; diff = idx != base
            ys_, xs_ = np.nonzero(diff)
            num = idx[ys_.min():ys_.max() + 1, xs_.min():xs_.max() + 1].copy()
            dd = diff[ys_.min():ys_.max() + 1, xs_.min():xs_.max() + 1]
            num[dd & (num == 0)] = 1       # white ink (white is see-through elsewhere)
            num[~dd] = 0
            nums.append((SP.add(num, 'd%d %d' % (s, v)), int(xs_.min()), int(ys_.min())))
        d['face'][s] = [(bid, off[s][0], off[s][1])] + nums
    return d

def cut_marb(top):
    fl, end = frames_of(top + '/marb')
    bx, by, bag = content(fl[0][1])
    marbles = []
    for t in 'ABCDE':
        a = load(top + '/marb/f%03d.png' % ((fl[-1][0] - 15) // 10)) if t == 'A' else load(top + '/marb_%s/f000.png' % t)
        ps = parts(a)
        marbles.append(ps[0])
    mx, my, _ = marbles[0]
    mid = [SP.add(m[2], 'marble ' + t) for m, t in zip(marbles, 'ABCDE')]
    bid = SP.add(bag, 'bag')
    # each frame: the marble at some height behind the bag (found by trying every height)
    frames = []
    def compose(y):
        img = np.zeros((216, 384), int)
        m = marbles[0][2]
        if y is not None: img[y:y + m.shape[0], mx:mx + m.shape[1]][m > 0] = m[m > 0]
        img[by:by + bag.shape[0], bx:bx + bag.shape[1]][bag > 0] = bag[bag > 0]
        return img
    for ms_, a in fl:
        x0, y0, idx = content(a)
        want = np.zeros((216, 384), int); want[y0:y0 + idx.shape[0], x0:x0 + idx.shape[1]] = idx
        for y in [None] + list(range(20, 190)):
            if (compose(y) == want).all(): frames.append((y if y is not None else -1, ms_)); break
        else: raise SystemExit('marble frame at %d ms: no height fits' % ms_)
    return dict(bag=(bid, bx, by), marbles=mid, x=mx, frames=frames, end_ms=end)

def cut_card(top):
    fl, end = frames_of(top + '/card')
    frames = []
    for ms_, a in fl[:-1]:
        x, y, idx = content(a); frames.append((SP.add(idx, 'card'), x, y, ms_))
    # the face: the back above, the drawn card below: a blank card, its suit top left and bottom right,
    # its rank top right and bottom left
    faces = {}
    for f in sorted(glob.glob(top + '/card_s*')):
        seed = int(f.split('_s')[-1]); c = Gen(seed).int(52)
        ps = parts(load(f + '/f000.png'))
        faces[c] = ps
    back = list(faces.values())[0][0]
    st = np.stack([p[1][2] for p in faces.values()])
    blank = np.where((st == 2).all(axis=0), 2, 0)       # (the edge: black on every card; inside white)
    fx, fy = list(faces.values())[0][1][:2]
    h, w = blank.shape
    ranks, suits = {}, {}
    for c, ps in faces.items():
        diff = ps[1][2] != blank
        for name, (ya, yb, xa, xb) in (('tl', (0, h // 2, 0, w // 2)), ('tr', (0, h // 2, w // 2, w)),
                                       ('bl', (h // 2, h, 0, w // 2)), ('br', (h // 2, h, w // 2, w))):
            sub = diff[ya:yb, xa:xb]; ys_, xs_ = np.nonzero(sub)
            g = ps[1][2][ya:yb, xa:xb][ys_.min():ys_.max() + 1, xs_.min():xs_.max() + 1].copy()
            g[~sub[ys_.min():ys_.max() + 1, xs_.min():xs_.max() + 1]] = 0
            g[g > 0] = 2                          # (drawn in the suit's colour)
            pos = (xa + int(xs_.min()), ya + int(ys_.min()), xa + int(xs_.max()), ya + int(ys_.max()))
            if name in ('tr', 'bl'): ranks.setdefault(c % 13, {})[name] = (g, pos)
            else: suits.setdefault(c // 13, {})[name] = (g, pos)
    rk = []
    for r in range(13):
        g, pos = ranks[r]['tr']; g2, pos2 = ranks[r]['bl']
        assert (g == g2).all(), r
        rk.append((SP.add(g, 'rank'), pos[2], pos[1], pos2[0], pos2[1]))    # right edge top right; left bottom left
    sk = []
    for s in range(4):
        g, pos = suits[s]['tl']; g2, pos2 = suits[s]['br']
        assert (g == g2).all(), s
        sk.append((SP.add(g, 'suit'), pos[0], pos[1], pos2[0], pos2[1]))
    return dict(frames=frames, face_ms=fl[-1][0], end_ms=end, back=(SP.add(back[2], 'card back'), back[0], back[1]),
                blank=(SP.add(blank, 'card blank'), fx, fy), ranks=rk, suits=sk)

def cut_spin(top):
    """the spinner: a ring common to all, each count's lines and labels, the hub, the box's digits (the
    section under the arrow); the arrow itself is drawn (probsim.c)"""
    CX, CY = 189, 121
    DIG = (243, 37, 256, 55)
    yy, xx = np.mgrid[0:216, 0:384]
    imgs, first = {}, {}
    for n in range(2, 9):
        fl, end = frames_of(top + '/spin%d' % n)
        st = np.stack([crop(a, 0, 0, 383, 215, keep_white=True)[2] for _, a in fl])
        mode = np.zeros(st.shape[1:], int)
        cnt = np.stack([(st == c).sum(axis=0) for c in range(len(PAL))])
        mode = cnt.argmax(axis=0)
        mode[~INNER] = 1
        mode[DIG[1]:DIG[3] + 1, DIG[0]:DIG[2] + 1] = 1
        imgs[n] = mode
        first[n] = fl[0][0]
        if n == 8:
            digs = []
            for _, a in fl:
                g = crop(a, *DIG, keep_white=True)[2]
                if not any((g == h).all() for h in digs): digs.append(g)
            assert len(digs) >= 8, len(digs)
    hubm = (xx - CX) ** 2 + (yy - CY) ** 2 <= 5.5 ** 2
    common = np.logical_and.reduce([imgs[n] == imgs[2] for n in imgs])
    ring = np.where(common & ~hubm, imgs[2], 0); ring[ring == 1] = 0
    def sprite(img, name):
        ys, xs = np.nonzero(img)
        x0, y0 = int(xs.min()), int(ys.min())
        return (SP.add(img[y0:ys.max() + 1, x0:xs.max() + 1], name), x0, y0)
    wheels = []
    for n in range(2, 9):
        w = np.where(~common & ~hubm, imgs[n], 0); w[w == 1] = 0
        wheels.append(sprite(w, 'spin wheel %d' % n))
    hub = np.where(hubm, imgs[2], 0)
    return dict(ring=sprite(ring, 'spin ring'), hub=sprite(hub, 'spin hub'), wheels=wheels, cx=CX, cy=CY,
                dig=(DIG[0], DIG[1], [SP.add(g, 'spin digit') for g in digs[:8]]), first=[first[n] for n in range(2, 9)])

def cut_rand(top):
    """Random Numbers: for 1-6 numbers its panel with the boxes (from the last frame, the digits cleared:
    white kept inside the panel), the digits 0-9 (18 px cells, 19 rows), the frames' times"""
    BOX_Y, DIG_Y, PITCH = 90, 98, 18
    out = dict(panel=[], first=[], last=[], digits={})
    for K in range(1, 7):
        d = top + '/rand_n%d' % K
        fr = distinct(d)
        # the frames: the first change after the busy icon, to the last (held) one
        starts = [i for i, a, n in fr]
        hold = 2 + 23                       # (12 rolls: a half and a whole frame each)
        assert fr[hold][2] >= 60, (K, [n for i, a, n in fr])
        out['first'].append(ms(starts[2])); out['last'].append(ms(starts[hold])); out.setdefault('end', []).append(ms(starts[hold + 1]))
        a = fr[hold][1]
        idx = crop(a, 0, 0, 383, 215, keep_white=True)[2]
        g = Gen(1); vals = [1 + g.int(99) for _ in range(K)]        # (Range Start 1 by default)
        x0s = [193 - 25 * K + 50 * i for i in range(K)]
        # (the digits: from the whole frames of the roll too, v - 11 .. v, in 1-99)
        for j in range(1, 24, 2):
            fi = crop(fr[2 + j][1], 0, 0, 383, 215, keep_white=True)[2]
            for x0, v in zip(x0s, vals):
                w = 1 + (v - 11 + (j - 1) // 2 - 1) % 99
                for place, dv in ((0, w % 10), (1, w // 10)):
                    if place and not dv: continue
                    cx = x0 + 23 - PITCH * place
                    cell = fi[DIG_Y:DIG_Y + 19, cx:cx + PITCH].copy(); cell[cell == 1] = 0
                    if dv in out['digits']: assert (out['digits'][dv] == cell).all(), (K, j, w)
                    else: out['digits'][dv] = cell
        for x0, v in zip(x0s, vals):
            assert (idx[BOX_Y, x0 + 5:x0 + 40] == 3).all(), (K, x0)
            for place, dv in ((0, v % 10), (1, v // 10)):
                if place and not dv: continue
                cx = x0 + 23 - PITCH * place
                cell = idx[DIG_Y:DIG_Y + 19, cx:cx + PITCH].copy()
                cell[cell == 1] = 0
                if dv in out['digits'] and not (out['digits'][dv] == cell).all():
                    print('rand digit', dv, 'K', K, 'v', v, 'place', place)
                    print('\n'.join(''.join('.wkbr'[c] for c in row) for row in out['digits'][dv]))
                    print('\n'.join(''.join('.wkbr'[c] for c in row) for row in cell)); raise SystemExit
                else: out['digits'][dv] = cell
            idx[DIG_Y:DIG_Y + 19, x0 + 4:x0 + 42] = 1
        # the panel: rows 80-144; inside each row's outermost ink, white kept
        rows = []
        y0, y1 = 80, 145                      # (the table's bracket ends at 79)
        pan = idx[y0:y1].copy()
        ink = pan != 1
        for y in range(pan.shape[0]):
            xs = np.nonzero(ink[y])[0]
            if not len(xs): pan[y] = 0; continue
            pan[y, :xs.min()] = 0; pan[y, xs.max() + 1:] = 0
        ys, xs = np.nonzero(pan)
        sub = pan[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        out['panel'].append((SP.add(sub, 'rand panel %d' % K), int(xs.min()), int(ys.min()) + y0))
    for dv in range(10):
        if dv not in out['digits']:
            # (digits the default seed does not show: from the other captures, by the generator)
            raise SystemExit('rand: no digit %d' % dv)
    out['digit_ids'] = [SP.add(out['digits'][dv], 'rand digit') for dv in range(10)]
    return out

def emit(data, out):
    L = ['/* Generated by tools/mkpsanim.py from the OS\'s frames (cgemu --os, OS 02.20): do not edit. */',
         '#include "probsim_anim.h"', '#include "inflate.h"', '#include <stdlib.h>', '']
    pal = ', '.join('0x%04x' % (0 if c is None else ((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3)) for c in PAL)
    L.append('uint16_t const psa_pal[%d] = { %s };' % (len(PAL), pal))
    blob, tab = [], []
    for name, idx in SP.list:
        r = rle(idx); tab.append('    { %d, %d, %d },    /* %s */' % (idx.shape[1], idx.shape[0], len(blob), name)); blob += r
    L.append('psa_spr_t const psa_spr[%d] = {' % len(tab)); L += tab; L.append('};')
    # (packed: the add-in is near its 2 MiB; probsim.c unpacks it only while an animation plays)
    import zlib, deflate
    lz = deflate.pack(blob)          # (V110CONIC: zlib, 6 KB less than LZ)
    L.append('static uint8_t const psa_z[%d] = {' % len(lz))
    for i in range(0, len(lz), 24): L.append('    ' + ', '.join('%d' % b for b in lz[i:i + 24]) + ',')
    L.append('};')
    L += ['uint8_t const *psa_rle;', 'static uint8_t *psa_buf;', '',
          '/* the sprites unpacked (V110CONIC: one zlib stream) */',
          'bool psa_open(void)', '{',
          '    if(psa_buf) return true;',
          '    psa_buf = malloc(%d);' % len(blob),
          '    if(!psa_buf) return false;',
          '    if(zinflate_packed(psa_buf, %d, psa_z, sizeof psa_z) != %d) { free(psa_buf); psa_buf = NULL; return false; }' % (len(blob), len(blob)),
          '    psa_rle = psa_buf;',
          '    return true;', '}', '',
          'void psa_close(void)', '{', '    free(psa_buf);', '    psa_buf = NULL;', '    psa_rle = NULL;', '}']
    c = data['coin']
    L.append('psa_put_t const psa_coin_fly[%d] = { %s, { -1 } };' % (len(c['fly']) + 1, ', '.join('{ %d, %d, %d, %d }' % f for f in c['fly'])))
    L.append('psa_coin_t const psa_coin = { %d, %d, %d, %d, %d, { %s } };' % (c['face_ms'], c['end_ms'], c['heads'], c['tails'], c['x'],
             ', '.join('{ %s }' % ', '.join(str(v) for v in (c['ys'][n] + [0, 0, 0])[:3]) for n in (1, 2, 3))))
    dd = data['dice']
    for t, s in enumerate(SIDES):
        L.append('static psa_put_t const roll%d[] = { %s, { -1 } };' % (s, ', '.join('{ %d, %d, %d, %d }' % f for f in dd['roll'][t])))
        L.append('static int16_t const face%d[][3] = { %s };' % (s, ', '.join('{ %d, %d, %d }' % f for f in dd['face'][s])))
    L.append('psa_dice_t const psa_dice = { %d, %d, %d, { %s }, { %s }, { %s } };' % (dd['face_ms'], dd['end_ms'], dd['x'],
             ', '.join('{ %s }' % ', '.join(str(v) for v in (dd['ys'][n] + [0, 0, 0])[:3]) for n in (1, 2, 3)),
             ', '.join('roll%d' % s for s in SIDES), ', '.join('face%d' % s for s in SIDES)))
    m = data['marb']
    L.append('psa_marb_t const psa_marb = { %d, %d, %d, %d, { %s }, %d, %d, { %s } };' % (m['bag'] + (m['x'],) +
             (', '.join(str(v) for v in m['marbles']), m['end_ms'], len(m['frames']), ', '.join('{ %d, %d }' % f for f in m['frames']))))
    cd = data['card']
    L.append('static psa_put_t const card_fr[] = { %s, { -1 } };' % ', '.join('{ %d, %d, %d, %d }' % f for f in cd['frames']))
    L.append('psa_card_t const psa_card = { card_fr, %d, %d, %d, { %d, %d, %d }, { %d, %d, %d }, { %s }, { %s } };' % (
        len(cd['frames']), cd['face_ms'], cd['end_ms'], *cd['back'], *cd['blank'],
        ', '.join('{ %d, %d, %d, %d, %d }' % r for r in cd['ranks']), ', '.join('{ %d, %d, %d, %d, %d }' % r for r in cd['suits'])))
    sp = data['spin']
    L.append('psa_spin_t const psa_spin = { %d, %d, { %d, %d, %d }, { %d, %d, %d }, { %s }, %d, %d, { %s }, { %s } };' % (
        sp['cx'], sp['cy'], *sp['ring'], *sp['hub'], ', '.join('{ %d, %d, %d }' % w for w in sp['wheels']),
        sp['dig'][0], sp['dig'][1], ', '.join(str(d) for d in sp['dig'][2]), ', '.join(str(t) for t in sp['first'])))
    rd = data['rand']
    L.append('psa_rand_t const psa_rand = { { %s }, { %s }, { %s }, { %s }, { %s } };' % (
        ', '.join('{ %d, %d, %d }' % p for p in rd['panel']), ', '.join(str(d) for d in rd['digit_ids']),
        ', '.join(str(t) for t in rd['first']), ', '.join(str(t) for t in rd['last']), ', '.join(str(t) for t in rd['end'])))
    # the status bar's busy icon is every app's: its rows are in src/busy.c (ring), this file is Prob Sim's part
    ring = open(os.path.join(ROOT, 'src', 'busy.c')).read().split('ring[4][22] = {')[1].split('};')[0].split('*/')[1]
    if [int(v, 16) for v in re.findall(r'0x[0-9a-f]+', ring)] != [v for b in data['busy'] for v in b]:
        print('src/busy.c: ring is not what was measured:', *('{ %s },' % ', '.join('0x%08x' % v for v in b) for b in data['busy']), sep='\n')
    open(out, 'w').write('\n'.join(L) + '\n')
    print('%d sprites, %d bytes, packed %d' % (len(SP.list), len(blob), len(lz)))

def sheet(path):
    w = sum(idx.shape[1] + 2 for _, idx in SP.list)
    h = max(idx.shape[0] for _, idx in SP.list)
    im = Image.new('RGB', (min(w, 1600), h * (w // 1600 + 1) + 40), (255, 0, 255))
    x = y = 0; rowh = 0
    for name, idx in SP.list:
        if x + idx.shape[1] > 1600: x = 0; y += rowh + 2; rowh = 0
        rgb = np.zeros(idx.shape + (3,), np.uint8); rgb[:] = (200, 200, 200)
        for k, c in enumerate(PAL):
            if c is not None: rgb[idx == k] = c
        im.paste(Image.fromarray(rgb), (x, y)); x += idx.shape[1] + 2; rowh = max(rowh, idx.shape[0])
    im.crop((0, 0, 1600, y + rowh)).save(path)

if __name__ == '__main__':
    args = sys.argv[1:]
    if args and args[0] == 'capture':
        capture(args[1] if len(args) > 1 else '/tmp/psanim'); sys.exit()
    top = args[0] if args else '/tmp/psanim'
    data = cut(top)
    emit(data, os.path.join(ROOT, 'src', 'probsim_anim_data.c'))
    sheet(os.path.join(ROOT, 'assets', 'ps_anim.png'))
