#!/usr/bin/env python3
"""V110CONIC: cut Conic Graphs' pictures out of OS 02.20 emulator frames (cgemu --os, private: the frames
stay out of the repo) into assets/conic/: masks.png (every one-colour picture, a black-on-white sheet),
icons.png (the list's pictures, one 72 x 48 cell each, the lit and unlit ones) and layout.json (where
each mask sits on its sheet and on the screen). tools/mkconic.py turns them into src/conic_art.c.
    python3 tools/cutconic.py FRAMES_DIR"""
import json, os, sys
from PIL import Image

F = sys.argv[1]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'assets', 'conic')
os.makedirs(OUT, exist_ok=True)
WHITE, BLACK, BLUE = (248, 252, 248), (0, 0, 0), (0, 0, 248)
_c = {}
def im(n):
    if n not in _c: _c[n] = Image.open(os.path.join(F, n + '.png')).convert('RGB')
    return _c[n]

def bbox_mask(pred_img, x0, y0, x1, y1, ink):
    """the pixels of colour ink in the box: (x, y, rows of '0'/'1') cut to their bounds, or None"""
    a = pred_img.load()
    pts = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if a[x, y] == ink]
    if not pts: return None
    xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
    bx0, by0, bx1, by1 = min(xs), min(ys), max(xs) + 1, max(ys) + 1
    return (bx0, by0, [''.join('1' if a[x, y] == ink else '0' for x in range(bx0, bx1)) for y in range(by0, by1)])

masks = {}          # name -> (x, y, rows): x, y where it is drawn (screen, or row-relative for list texts)
def add(name, m):
    assert m, name
    masks[name] = m

# 1. tab bars (Type, Equation, Setup, Graph lit)
for i, f in enumerate(['cart_00', 'cart_01', 'fc_02', 'F0_00_c_graph']):
    a = im(f).load()
    add('TAB%d' % i, (0, 193, [''.join('1' if a[x, y] == BLACK else '0' for x in range(384)) for y in range(193, 216)]))

# 2. the list's texts and pictures. A list of N rows after k DOWNs: row k lit, the top row max(0, k-2)
lists = {0: (['cart_%02d' % i for i in range(1, 10)], 9), 1: (['pfull_%02d' % i for i in range(2, 17)], 15),
         2: (['par_%02d' % i for i in range(3, 9)], 6)}
cells_u, cells_s, texts = {}, {}, {}
for t, (frames, N) in lists.items():
    for k, f in enumerate(frames):
        top = max(0, k - 2)
        for j in range(top, min(N, top + 3)):
            y = 48 + 48 * (j - top)
            cell = im(f).crop((304, y, 376, y + 48))
            if j == k: cells_s[(t, j)] = cell
            else:
                cells_u.setdefault((t, j), cell)
                texts.setdefault((t, j), bbox_mask(im(f), 0, y, 300, y + 48, BLACK))
for t, f, N in [(0, 'cU_03', 9), (1, 'pU_04', 15), (2, 'rU_05', 6)]:      # the last row unlit (UP UP)
    y = 48 + 96
    cells_u.setdefault((t, N - 1), im(f).crop((304, y, 376, y + 48)))
    texts.setdefault((t, N - 1), bbox_mask(im(f), 0, y, 300, y + 48, BLACK))
for k, f in enumerate(['cart_00', 'par_01', 'par_02']):          # the Type tab's three
    for j in range(3):
        y = 48 + 48 * j
        (cells_s if j == k else cells_u).setdefault((9, j), im(f).crop((304, y, 376, y + 48)))
# list texts: one per distinct text, row-relative
text_id, text_of = {}, {}
for key in sorted(texts):
    x, y, rows = texts[key]
    m = (x, y - (48 + 48 * 0), rows)      # recomputed below relative to the row top
text_rows = {}
for t, (frames, N) in lists.items():
    for j in range(N):
        x, y, rows = texts[(t, j)]
        rel = (x, (y - 48) % 48, rows)
        s = json.dumps(rel)
        if s not in text_id:
            text_id[s] = len(text_id)
            add('LT%02d' % text_id[s], rel)
        text_of['%d,%d' % (t, j)] = text_id[s]
# icons: the distinct cells
icon_id, icon_of, cells = {}, {}, []
order = [(9, j) for j in range(3)] + [(t, j) for t, (fr, N) in lists.items() for j in range(N)]
for key in order:
    for lit, c in ((0, cells_u[key]), (1, cells_s[key])):
        b = c.tobytes()
        if b not in icon_id:
            icon_id[b] = len(cells)
            cells.append(c)
        icon_of['%d,%d,%d' % (key + (lit,))] = icon_id[b]
sheet = Image.new('RGB', (72, 48 * len(cells)), WHITE)
for i, c in enumerate(cells): sheet.paste(c, (0, 48 * i))
sheet.save(os.path.join(OUT, 'icons.png'))

# 3. the graph's labels where they are not the list's text moved (the fractions and two-line forms):
#    blue pixels from frames with the curve off the screen (L*: H = 50), polar's from three frames
#    (parabola, ellipse, hyperbola) whose curves differ, kept where all three are blue
def blue_and(frames, x0, y0, x1, y1):
    ims = [im(f).load() for f in frames]
    pts = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if all(a[x, y] == BLUE for a in ims)]
    xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
    bx0, by0, bx1, by1 = min(xs), min(ys), max(xs) + 1, max(ys) + 1
    s = set(pts)
    return (bx0, by0, [''.join('1' if (x, y) in s else '0' for x in range(bx0, bx1)) for y in range(by0, by1)])
label_of = {}
for t, j, frames in [(0, 6, ['L0_06']), (0, 7, ['L0_07']), (0, 8, ['L0_08'])] + \
        [(1, j, ['F1_%02d_d_trace' % j, 'F1_%02d_d_trace' % (j + 7), 'F1_%02d_d_trace' % (j + 11)]) for j in range(4)] + \
        [(2, j, ['L2_%02d' % j]) for j in range(6)]:
    add('LB%d%d' % (t, j), blue_and(frames, 0, 24, 236, 72))
    label_of['%d,%d' % (t, j)] = 'LB%d%d' % (t, j)
for j in range(7, 15): label_of['1,%d' % j] = 'LB1%d' % ((j - 7) % 4)

# 4. Setup: the general form's two-line header, the header's pictures, the colour box, Execute, the pencil,
#    the conditions beside the rows
add('HDR05', bbox_mask(im('fc_17'), 38, 24, 300, 72, BLACK))
setup_frame = {0: ['F0_%02d_a_setup' % j for j in range(9)], 1: ['F1_%02d_a_setup' % j for j in range(15)],
               2: ['F2_%02d_a_setup' % j for j in range(6)]}
hicon_id, hicon_of = {}, {}
for t, fs in setup_frame.items():
    for j, f in enumerate(fs):
        k = (json.dumps(bbox_mask(im(f), 300, 24, 384, 72, BLACK)), json.dumps(bbox_mask(im(f), 300, 24, 384, 72, BLUE)))
        if k not in hicon_id:
            hicon_id[k] = len(hicon_id)
            add('HIK%d' % hicon_id[k], json.loads(k[0]))
            add('HIB%d' % hicon_id[k], json.loads(k[1]))
        hicon_of['%d,%d' % (t, j)] = hicon_id[k]
add('BOXK', bbox_mask(im('fc_02'), 0, 30, 38, 66, BLACK))
add('BOXB', bbox_mask(im('fc_02'), 0, 30, 38, 66, BLUE))
add('PENCIL', bbox_mask(im('fc_02'), 340, 72, 378, 96, WHITE))       # (the page starts again at 378)
add('EXE0', bbox_mask(im('fc_02'), 270, 144, 384, 192, BLACK))
add('EXE1', bbox_mask(im('er_05'), 270, 144, 384, 192, BLACK))
def rows_of(f):
    """the coefficient rows: rows with a value at the left"""
    n = 0
    while n < 5 and bbox_mask(im(f), 0, 72 + 24 * n, 120, 96 + 24 * n, BLACK): n += 1
    return n
nrows = {}
hint_id, hint_of = {}, {}
for t, fs in setup_frame.items():
    for j, f in enumerate(fs):
        nrows['%d,%d' % (t, j)] = rows_of(f)
        for r in range(rows_of(f)):
            y = 72 + 24 * r
            m = bbox_mask(im(f), 200, y, 352, y + 24, BLACK)
            if not m: continue
            rel = (m[0], m[1] - y, m[2])
            s = json.dumps(rel)
            if s not in hint_id:
                hint_id[s] = len(hint_id)
                add('HN%d' % hint_id[s], rel)
            hint_of['%d,%d,%d' % (t, j, r)] = hint_id[s]
# where Execute sits for 1-4 rows (its top-left), from the same frames
def find(f, m):
    a = im(f).load()
    x0, y0, rows = m
    for y in range(60, 216 - len(rows)):
        for x in range(240, 384 - len(rows[0])):
            if all((a[x + c, y + r] == BLACK) == (ch == '1') for r, row in enumerate(rows) for c, ch in enumerate(row)):
                return [x, y]
exe_at = {}
for t, fs in setup_frame.items():
    for j, f in enumerate(fs):
        exe_at['%d,%d' % (t, j)] = find(f, masks['EXE1']) + [nrows['%d,%d' % (t, j)]]

# the mask sheet: each mask on rows of its own
W = max(len(m[2][0]) for m in masks.values())
H = sum(len(m[2]) for m in masks.values())
ms = Image.new('1', (W, H), 1)
lay, at = {}, 0
for n, (x, y, rows) in masks.items():
    for r, row in enumerate(rows):
        for c, ch in enumerate(row):
            if ch == '1': ms.putpixel((c, at + r), 0)
    lay[n] = [x, y, len(rows[0]), len(rows), at]
    at += len(rows)
ms.save(os.path.join(OUT, 'masks.png'))
json.dump({'masks': lay, 'text_of': text_of, 'icon_of': icon_of, 'label_of': label_of, 'hicon_of': hicon_of,
           'hint_of': hint_of, 'exe_at': exe_at, 'nrows': nrows, 'ncells': len(cells)}, open(os.path.join(OUT, 'layout.json'), 'w'),
          indent=0, sort_keys=True)
print(len(masks), 'masks', W, 'x', H, ';', len(cells), 'icon cells;', len(hicon_id), 'header pictures;', len(hint_id), 'hints')
