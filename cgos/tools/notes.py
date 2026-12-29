#!/usr/bin/env python3
"""The subjects' notes (docs/NOTES.md): checks them, makes pictures of them, and packs them for the calculator.

    cgos/tools/notes.py check FILE.md ...           what is wrong in them, and a picture of every screen of each
    cgos/tools/notes.py check cgos/notes/physics    a whole folder
    cgos/tools/notes.py build DIR                   the calculator's files, one a subject: CGNPHYS.CGP ... (docs/NOTES.md, "The files")
    cgos/tools/notes.py pages DIR                   every note as a page of eActivity (.g4e, docs/g4e.md): DIR's files go in the calculator's EACT folder
         --notes FOLDER    other notes than cgos/notes (more than one: again); --sizes: what each topic takes
         --board edexcel   as that board's students see it (without: every board the note has, one after the other)
         --theme OLED      the picture in that theme
         --cover           the picture with the answers covered
         --no-picture      only the check
         --out DIR         where the pictures go (without: cgos/notes/build/)

Needs the simulator: cgos/sim/build.sh first. Ends with 1 when something is wrong; a WARNING is only worth a look.
"""
import argparse, functools, os, re, struct, subprocess, sys, unicodedata, zlib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
CGOS = os.path.dirname(HERE)
NOTES = os.path.join(CGOS, 'notes')
SIM = os.environ.get('CG_SIM') or os.path.join(CGOS, 'sim', 'build', 'sim')
BOARDS = ['aqa', 'edexcel', 'ocr', 'mei']
# a subject's folder (its key in src/subject.c) and the boards it has
SUBJECTS = {'maths': ['aqa', 'edexcel'], 'further': ['aqa', 'edexcel', 'ocr', 'mei'], 'biology': ['aqa'], 'chemistry': ['aqa'],
            'physics': ['aqa'], 'computing': ['aqa'], 'gcse': ['aqa', 'edexcel']}
KINDS = ('note', 'form', 'solve', 'practise', 'show', 'search')


class Note:
    def __init__(self, path):
        self.path, self.wrong, self.warn = path, [], []
        self.subject = os.path.basename(os.path.dirname(os.path.abspath(path)))
        self.head = {'ref': [], 'group': [], 'boards': [], 'option': [], 'find': []}
        self.title, self.lines = '', []
        text = open(path, encoding='utf-8').read().replace('\r', '')
        rows = text.split('\n')
        i = 0
        while i < len(rows) and not rows[i].startswith('# '):
            m = re.match(r'([a-z]+):\s*(.*?)\s*$', rows[i])
            if m and m[1] in self.head:
                self.head[m[1]].append(m[2])
            elif rows[i].strip():
                self.bad(i, 'before the title only ref:, group:, boards:, option: and find: lines')
            i += 1
        if i == len(rows):
            self.wrong.append('no "# Title" line')
            return
        self.title = rows[i][2:].strip()
        self.first = i + 1
        self.lines = rows[i + 1:]
        while self.lines and not self.lines[-1].strip():
            self.lines.pop()
        has = SUBJECTS.get(self.subject, BOARDS)
        self.boards = (' '.join(self.head['boards'])).replace(',', ' ').split() or has
        for b in self.boards:
            if b not in has:
                self.wrong.append('boards: %s has no board "%s"' % (self.subject, b))
        self.boards = [b for b in self.boards if b in has] or has
        self.ref = self.by_board('ref')
        self.group = self.by_board('group')

    def bad(self, i, what):
        self.wrong.append('line %d: %s' % (i + 1, what))

    def by_board(self, key):
        """'3.6.1.3' for everybody, or 'aqa 3.6.1.3, edexcel 5.1': {board: value}"""
        out = {}
        for part in (p.strip() for row in self.head[key] for p in (row.split(','))):
            w = part.split(' ', 1)
            if w[0] in BOARDS and len(w) > 1:
                out[w[0]] = w[1].strip()
            elif part:
                for b in self.boards:
                    out.setdefault(b, part)
        if key != 'option':
            for b in self.boards:
                if b not in out:
                    self.wrong.append('no %s: for %s' % (key, b))
        return out

    def text(self, board):
        """what the calculator shows a student of that board; and each byte's line in the file"""
        out, at, on, fig = [], [], True, False
        for i, r in enumerate(self.lines):
            if r.startswith('```'):
                fig = not fig
            if not fig and r.startswith('@ '):
                w = r[2:].replace(',', ' ').split()
                on = 'all' in w or board in w
                for x in w:
                    if x != 'all' and x not in BOARDS:
                        self.bad(self.first + i, 'no board "%s"' % x)
                continue
            if not fig and r.startswith('find:'):
                continue
            if on:
                out.append(r)
                at.append(self.first + i)
        while out and not out[0].strip():
            out.pop(0), at.pop(0)
        return '\n'.join(out) + '\n', at

    def finds(self):
        """[(heading or '', words)]"""
        out, h = [('', ' '.join(self.head['find']))], ''
        for r in self.lines:
            if r.startswith('## '):
                h = r[3:].strip()
            elif r.startswith('find:'):
                out.append((h, r[5:].strip()))
        return out

    def headings(self):
        return [r[3:].strip() for r in self.lines if r.startswith('## ')]


def sim(text_path, title, shot, more=None):
    env = {k: v for k, v in os.environ.items() if not k.startswith('SIM_')}       # (tests/run.sh sets some for the other suites)
    env.update(SIM_APP='note', SIM_NOTE=text_path, SIM_NOTETITLE=title, SIM_NOTESHOT=shot)
    env['SIM_FULL'] = '1'                   # the whole panel, as the calculator shows CG100+
    env.update(more or {})
    env = {k: v for k, v in env.items() if v is not None}
    return subprocess.run([SIM], env=env, capture_output=True, timeout=60)


_names = None


def typed(b):
    """a name in Casio's bytes as people type it"""
    import langpack
    return langpack.readable(b).replace('\\x7f\\x50', 'i').replace('\\xe5\\xca', '⁻¹')

def names():
    global _names
    if _names is None:
        r = subprocess.run([SIM], env=dict(os.environ, SIM_APP='note', SIM_NOTE='-names'), capture_output=True, timeout=60)
        _names = {'form': {}, 'solve': {}}
        sys.path.insert(0, HERE)
        import langpack
        for l in r.stdout.split(b'\n'):        # (the calculator's own signs as people type them)
            l = '\t'.join(typed(x) for x in l.split(b'\t'))
            k, _, n = l.partition(' ')
            if k in _names:
                n, *rows = n.split('\t')
                _names[k].setdefault(n, []).extend(rows)
    return _names


def all_notes(subject):
    d = os.path.join(NOTES, subject)
    return [Note(os.path.join(d, f)) for f in sorted(os.listdir(d)) if f.endswith('.md')] if os.path.isdir(d) else []


_peers = {}


def link_wrong(note, target):
    """what is wrong with a link's target, or None"""
    kind, _, what = target.partition(':')
    if kind not in KINDS or not what:
        return 'a link goes to %s' % ', '.join(k + ':' for k in KINDS)
    what = what.split(';')[0].strip()
    if kind == 'search' and len(what.split()) > 6:
        return 'search: up to 6 words'
    if kind in ('form', 'solve') and what not in names()[kind]:
        import difflib
        near = difflib.get_close_matches(what, names()[kind], 3, .5)
        return 'no %s "%s"%s' % ('form' if kind == 'form' else 'type of question', what, '; there is ' + ', '.join('"%s"' % n for n in near) if near else '')
    if kind == 'form':
        for p in target.split(';')[1:]:
            f = p.split('=')[0].strip()
            if '=' not in p or f not in names()[kind][what]:
                return '"%s" has no row "%s"; its rows: %s' % (what, f, ', '.join(names()[kind][what]))
    if kind == 'note':
        ref, _, head = what.partition('#')
        subject = note.subject
        if '/' in ref:
            subject, ref = ref.split('/', 1)
        if subject not in _peers:
            _peers[subject] = all_notes(subject)
        to = [n for n in _peers[subject] if ref in getattr(n, 'ref', {}).values()] if ref else [note]
        if not to:
            return 'WARNING no note %s yet: the link is hidden until there is one' % (subject + ' ' + ref)
        if head and not any(head in n.headings() for n in to):
            return 'no heading "%s" in %s' % (head, os.path.basename(to[0].path))
    return None


# signs over a letter, which the letters of a page don't have (between $ signs they do)
LOST = {'\u0304': 'its bar', '\u0305': 'its bar', '\u0307': 'its dot', '\u0308': 'its dots', 'ẋ': 'its dot', 'ẏ': 'its dot', 'ẍ': 'its dots', 'ÿ': 'its dots', 'ȳ': 'its bar'}


def strange(text):
    """characters the calculator has no picture for"""
    cs = sorted(set(c for c in text if ord(c) > 126 and c not in LOST))
    if not cs:
        return []
    r = subprocess.run([SIM, '--cudb-chars'], input=('\n'.join(cs) + '\n').encode(), capture_output=True, timeout=60)
    rows = r.stdout.decode('latin-1').split('\n')
    def full_size(c, code):                 # (a raised capital N, that comes out as an ordinary one)
        return unicodedata.decomposition(c).startswith(('<super>', '<sub>')) and len(code) == 2
    return [c for c, l in zip(cs, rows) if l.split('|')[0] in ('3f', 'd8', '') or c == 'ᶿ' or full_size(c, l.split('|')[0])]          # (d8: Casio's box for what it has no picture for)


def words(text):
    """the note's words alone, for its length"""
    t = re.sub(r'```.*?\n```', '', text, flags=re.S)
    return len(re.findall(r'\w+', t))


def check(path, args):
    n = Note(path)
    out = [path]
    if n.title:
        fence = False
        for i, r in enumerate(n.lines):
            if r.startswith('```'):
                fence = not fence
            if fence:
                continue
            for c, name in LOST.items():
                if c in re.sub(r'\$\$?[^$]*\$\$?', '', r):
                    n.bad(n.first + i, 'the calculator shows this letter without %s: write it as maths, $bar(x)$ $dot(x)$ $ddot(x)$' % name)
                    break
            for m in re.finditer(r'^\[[^\]]*\]\((.*)\)\s*$', r):
                w = link_wrong(n, m[1])
                if w:
                    (n.warn if w.startswith('WARNING') else n.wrong).append('line %d: %s' % (n.first + i + 1, w.replace('WARNING ', '')))
            if re.search(r'\]\([a-z]+:', r) and not re.match(r'^\[[^\]]*\]\(.*\)\s*$', r):
                n.bad(n.first + i, 'a link stands on a line of its own')
            if r.count('**') % 2:
                n.bad(n.first + i, 'an odd number of **')
        if sum(r.startswith('```') for r in n.lines) % 2:
            n.wrong.append('a drawing without its closing ```')
        for c in strange(open(path, encoding='utf-8').read()):
            n.wrong.append('the calculator has no character %s (U+%04X)' % (c, ord(c)))
        if not ' '.join(n.head['find']).strip():
            n.warn.append('no find: line: only its own words find it')
        boards = [args.board] if args.board else n.boards
        done = []
        for b in boards:
            text, at = n.text(b)
            if text in done:
                continue
            done.append(text)
            pages(n, b if len(n.boards) > 1 else '', text, at, args, out)
    out += ['  WRONG ' + w for w in dict.fromkeys(n.wrong)] + ['  WARNING ' + w for w in dict.fromkeys(n.warn)]
    return '\n'.join(out), not n.wrong


def pages(n, board, text, at, args, out):
    os.makedirs(args.out, exist_ok=True)
    base = os.path.join(args.out, n.subject + '-' + os.path.splitext(os.path.basename(n.path))[0] + ('-' + board if board else '')
                        + ('-' + args.theme.replace(' ', '') if args.theme else '') + ('-cover' if args.cover else ''))
    tmp = base + '.txt'
    with open(tmp, 'w', encoding='utf-8') as f:
        f.write(text)
    raw = text.encode()
    ref = n.ref.get(board or n.boards[0], '')
    title = (ref + ' ' if ref and not ref.startswith('0') else '') + n.title
    def line_of(byte):
        k = raw[:byte].count(b'\n')
        return at[k] + 1 if k < len(at) else 0
    r = sim(tmp, title, '-1')
    high, view, step, blocks, heads = 0, 1, 1, [], []
    for l in r.stderr.decode('utf-8', 'replace').split('\n'):
        w = l.split()
        if l.startswith('NOTE '):
            high, view, step = int(w[4]), int(w[6]), int(w[8])
        elif l.startswith('BLOCK '):
            blocks.append((int(w[1]), int(w[3]), int(w[5]), int(w[7])))
        elif l.startswith('HEAD '):
            heads.append(int(w[3]))
        elif l.startswith('NFIG '):
            n.wrong.append(re.sub(r'^NFIG drawing at byte (\d+)', lambda m: 'drawing at line %d' % line_of(int(m[1])), l))
        elif l.startswith('WRONG '):
            n.wrong.append(re.sub(r'near byte (\d+)', lambda m: 'line %d' % line_of(int(m[1])), l[6:]))
        elif l.startswith('WARNING '):
            n.warn.append(l[8:])
    if not high:
        n.wrong.append('the simulator could not open it: ' + r.stderr.decode('utf-8', 'replace')[-300:])
        return
    if heads and heads[0] > view * 1.35:
        n.warn.append('the short answer is %.1f screens: about one is right' % (heads[0] / view))
    for row, y, h, s in blocks:
        k = line_of_row(r, row, line_of)
        if h > view and k and n.lines[k - 1 - n.first].startswith('```fig'):
            n.warn.append('a drawing %d high does not fit on a screen (%d)' % (h, view))
    # Settings can switch Full Screen off: 12 pixels less
    for l in sim(tmp, title, '-1', {'SIM_FULL': None}).stderr.decode('utf-8', 'replace').split('\n'):
        if l.startswith('WRONG ') and l.split(' near ')[0].split('(')[0] not in r.stderr.decode('utf-8', 'replace'):
            n.warn.append('without Full Screen: ' + re.sub(r'near byte (\d+)', lambda m: 'line %d' % line_of(int(m[1])), l[6:]))
    out.append('  %s%d words, %.1f screens, %d drawings and tables' % (board + ': ' if board else '', words(text), high / view, len(blocks)))
    if args.no_picture:
        return
    from PIL import Image, ImageDraw
    import io
    more = {}
    if args.theme:
        more['SIM_THEME'] = args.theme
    if args.cover:
        more['SIM_NOTECOVER'] = '1'
    shots, y = [], 0
    while True:                             # a screen at a time, one line of the last kept
        shots.append(('%d' % y, 'screen %d' % (len(shots) + 1)))
        if y + view >= high:
            break
        y = min(y + view - step, high - view)
    for row, yy, bh, s in blocks:
        for k in range(s):
            shots.append(('%d %d %d' % (yy, row, k), 'drawing at line %d, step %d' % (line_of_row(r, row, line_of), k + 1)))
    with ThreadPoolExecutor(8) as ex:
        pics = list(ex.map(lambda s: sim(tmp, title, s[0], more).stdout, shots))
    ims = [Image.open(io.BytesIO(p)).convert('RGB') for p in pics if p[:2] == b'P6']
    if not ims:
        n.wrong.append('no picture came out')
        return
    w, h, cols = ims[0].width, ims[0].height, min(4, len(ims))
    sheet = Image.new('RGB', (cols * (w + 8) + 8, (len(ims) + cols - 1) // cols * (h + 22) + 8), (120, 120, 120))
    d = ImageDraw.Draw(sheet)
    for i, im in enumerate(ims):
        X, Y = 8 + i % cols * (w + 8), 4 + i // cols * (h + 22)
        d.text((X, Y), shots[i][1], fill=(255, 255, 255))
        sheet.paste(im, (X, Y + 14))
    sheet.save(base + '.png')
    out.append('  picture: ' + os.path.relpath(base + '.png'))


def line_of_row(r, row, line_of):
    m = re.search(r'ROWAT %d (\d+)' % row, r.stderr.decode('utf-8', 'replace'))
    return line_of(int(m[1])) if m else 0


# ---- The calculator's files --------------------------------------------------------------------------------------------------
# A part file's header and row (docs/PARTS-FORMAT.md; mark CGNOTE_1), then from byte 128, big-endian. Where each thing is: docs/NOTES.md.
# src/notes.c reads it.

FILES = {'maths': '.CGNMATHS.CGP', 'further': '.CGNFURTH.CGP', 'biology': '.CGNBIO.CGP', 'chemistry': '.CGNCHEM.CGP', 'physics': '.CGNPHYS.CGP',
         'computing': '.CGNCS.CGP', 'gcse': '.CGNGCSE.CGP'}
TITLES = {'maths': 'A-level Maths', 'further': 'Further Maths', 'biology': 'Biology', 'chemistry': 'Chemistry', 'physics': 'Physics',
          'computing': 'Computer Science', 'gcse': 'GCSE Maths'}
VERSION = '1'
BLOCK = 24576           # texts are packed so many bytes at a time: a topic opens in a few ms, and they pack nearly as well as all together
# what an entry of the search words says about its place: the last three bits of a posting
W_BODY, W_BOLD, W_FIND, W_HEAD, W_TOP, W_TITLE = 1, 2, 3, 4, 5, 6
STOP = set('a an the of to and for in on by with is are was be been it its that this which from as at or not no so if then than when where there '
           'their they them he she his her you your we our can could will would has have had do does did but into out up down per each one two also '
           'very more most only same other such these those how what why who any all some both between'.split())

PLURALS = {}
for _row in ('locus loci|matrix matrices|vertex vertices|index indices|axis axes|radius radii|nucleus nuclei|focus foci|formula formulae formulas|'
             'hypothesis hypotheses|analysis analyses|stimulus stimuli|bacterium bacteria|mitochondrion mitochondria|alveolus alveoli|stoma stomata|'
             'villus villi|antenna antennae|medium media|maximum maxima|minimum minima|vacuum vacua|datum data|criterion criteria|die dice|half halves|'
             'leaf leaves|ovum ova|sulphate sulfate|sulphur sulfur|sulphuric sulfuric|fibre fiber|centre center|colour color|'
             'metre meter|haemoglobin hemoglobin|oestrogen estrogen|ionise ionize|polymerise polymerize|minimise minimize|normalise normalize').split('|'):
    for _w in _row.split():
        PLURALS[_w] = [x for x in _row.split() if x != _w]


@functools.lru_cache(1)
def packer():
    import atexit, shutil, tempfile
    d = tempfile.mkdtemp(prefix='notes-')
    atexit.register(shutil.rmtree, d, True)
    subprocess.check_call(['gcc', '-O2', '-w', '-o', d + '/lzpack', HERE + '/../../lib/host/lzpack.c'])
    return d


def pack(raw):
    import tempfile
    if not raw:
        return b''
    with tempfile.TemporaryDirectory(dir=packer()) as d:
        with open(d + '/in', 'wb') as f:
            f.write(raw)
        subprocess.check_call([packer() + '/lzpack', d + '/in', d + '/out'])
        with open(d + '/out', 'rb') as f:
            return f.read()


def total(data):
    s = 0x43472B
    for w in struct.unpack('>%dI' % (len(data) // 4), data):
        s = ((s << 1 | s >> 31) + w) & 0xffffffff
    return s


def tokens(text, pairs=False):
    """the words of a text as somebody types them: small letters and digits, no accents, H₂O as h2o"""
    t = unicodedata.normalize('NFKD', text.replace('×', ' ').replace('’', "'"))
    t = ''.join(c for c in t if not unicodedata.combining(c)).lower()
    t = re.sub(r"'s\b", '', t).replace("'", '')
    if pairs:                               # P VALUE: PVALUE, too (src/notes.c looks for it)
        t += ''.join(' ' + a + b for a, b in re.findall(r'\b([b-z])[- ]([a-z]{3,})', t))
    return [w for w in re.findall(r'[a-z0-9]+', t) if len(w) > 1 and len(w) < 32]


def raw_names():
    """a form's or a type's name as people type it: as the calculator has it"""
    r = subprocess.run([SIM], env=dict(os.environ, SIM_APP='note', SIM_NOTE='-names'), capture_output=True, timeout=60)
    sys.path.insert(0, HERE)
    import langpack
    out = {}
    for l in r.stdout.split(b'\n'):
        k, _, n = l.split(b'\t')[0].partition(b' ')
        out.setdefault((k.decode('latin-1'), typed(n)), n)
    return out


def ref_key(ref):
    """0.1 first, 3.6.1.10 behind 3.6.1.9, A10 behind A9"""
    return [(0, int(p), '') if p.isdigit() else (1, 0, p) for p in re.findall(r'\d+|[^\d.]+', ref)]


class Compiled:
    """one note as the calculator has it"""
    def __init__(self, n, all_refs, raw):
        self.n = n
        self.mask = sum(1 << BOARDS.index(b) for b in n.boards)
        self.words, self.sections, self.links = {}, [], []        # {(section, word): weight}, (byte, heading, mask), (kind, raw name, section)
        out, size, on, fence, lead = [], 0, 15, False, ''
        self.sections.append((0, None, self.mask))

        def add(row):
            nonlocal size
            b = row if isinstance(row, bytes) else row.encode()
            if not b.strip() and (not out or not out[-1].strip()):
                return
            out.append(b)
            size += len(b) + 1
        self.say(n.title, W_TITLE)
        for f in n.head['find']:
            self.say(f, W_TOP)
        for r in n.lines:
            if r.startswith('```'):
                fence = not fence
                add(r)
                continue
            if fence:
                for t in re.findall(r'"([^"]*)"', r):
                    self.say(t, W_BODY)
                add(r)
                continue
            if r.startswith('@ '):
                w = r[2:].replace(',', ' ').split()
                on = 15 if 'all' in w else sum(1 << BOARDS.index(b) for b in set(w) if b in BOARDS)
                if out and not out[-1].strip():
                    size -= len(out.pop()) + 1
                add(b'\x01' + bytes([0x30 + on]))
                continue
            if r.startswith('find:'):
                self.say(r[5:], W_TOP if len(self.sections) == 1 else W_FIND)
                continue
            m = re.match(r'^\[([^\]]*)\]\(([a-z]+):(.*)\)\s*$', r)
            if m:
                t = self.link(m[1], m[2], m[3], all_refs, raw)
                if t:
                    add(t)
                continue
            if r.startswith('## '):
                h = r[3:].strip()
                self.sections.append((size, h, self.mask & on))
                self.say(h, W_HEAD)
                add(r)
                continue
            plain = re.sub(r'\$\$?[^$]*\$\$?', ' ', r)
            for b in re.findall(r'\*\*(.+?)\*\*', plain) + re.findall(r'^([^:|]{2,60}) ::', plain):
                self.say(b, W_BOLD)
            self.say(plain, W_BODY)
            if not lead and len(re.findall(r'[A-Za-z]{2,}', plain)) > 2 and r[0] != '|':
                lead = re.sub(r'[*`]|^[+!-] |^\d+\. ', '', r).replace(' :: ', ': ', 1).strip()
            add(r)
        while out and not out[-1].strip():
            size -= len(out.pop()) + 1
        self.data = b'\n'.join(out) + b'\n'
        self.sections[0] = (0, lead[:90], self.mask)
        for (s, w), v in list(self.words.items()):          # (LOCUS finds loci, MATRIX matrices)
            for x in PLURALS.get(w, ()):
                self.words.setdefault((s, x), v)

    def say(self, text, weight):
        for w in tokens(text, weight >= W_FIND):
            if w not in STOP:
                k = (len(self.sections) - 1, w)
                self.words[k] = max(weight, self.words.get(k, 0))

    def link(self, words, kind, what, all_refs, raw):
        """its line; None: there is nothing to open (yet)"""
        name, _, rest = what.partition(';')
        if kind in ('form', 'solve'):
            b = raw.get((kind, name.strip()))
            if b is None or b'\n' in b:
                return None
            self.links.append((kind, b, len(self.sections) - 1))
            return b'[%s](%s:%s%s)' % (words.encode(), kind.encode(), b, (';' + rest).encode() if rest else b'')
        if kind == 'note':
            ref, _, head = what.partition('#')
            subject, ref = ref.split('/', 1) if '/' in ref else (self.n.subject, ref)
            if not ref:
                ref = next(iter(self.n.ref.values()))
            if (subject, ref) not in all_refs:
                return None
            return '[%s](note:%s/%s%s)' % (words, subject, ref, '#' + head.strip() if head else '')
        return '[%s](%s:%s)' % (words, kind, what) if kind == 'search' else None       # (practise: and show: are not on the calculator yet)


def varint(v):
    out = b''
    while v > 127:
        out += bytes([v & 127 | 128])
        v >>= 7
    return out + bytes([v])


def subject_file(subject, notes, all_refs, raw):
    """(the file, what is in it)"""
    has = SUBJECTS[subject]
    topics = [Compiled(n, all_refs, raw) for n in notes]
    strings, places = bytearray(b'\0'), {'': 0}

    def text(s):
        b = s if isinstance(s, bytes) else s.encode()
        if b not in places:
            places[b] = len(strings)
            strings.extend(b + b'\0')
        return places[b]
    places[b''] = 0
    # the texts, in the order of the first board: what lies together is alike
    def order(b):
        mine = [i for i, t in enumerate(topics) if b in t.n.boards]
        return sorted(mine, key=lambda i: (ref_key(topics[i].n.ref.get(b, '')), i))
    lie = order(has[0])
    lie += [i for i in range(len(topics)) if i not in lie]
    topics = [topics[i] for i in lie]
    blocks, where, cur = [], [], b''
    for t in topics:
        if cur and len(cur) + len(t.data) > BLOCK:
            blocks.append(cur)
            cur = b''
        where.append((len(blocks), len(cur)))
        cur += t.data + b'\0'
    if cur:
        blocks.append(cur)
    with ThreadPoolExecutor(8) as ex:
        packed = list(ex.map(pack, blocks))
    body = b''.join(p + b'\0' * (-len(p) % 4) for p in packed)
    # the index
    first, sect = [], b''
    ns = 0
    for i, t in enumerate(topics):
        first.append(ns)
        for at, head, mask in t.sections:
            sect += struct.pack('>HHIBB', i, at, text(head or ''), mask, 0)
            ns += 1
    top = b''.join(struct.pack('>IHHHHBB', text(t.n.title), where[i][0], where[i][1], len(t.data), first[i], len(t.sections), t.mask) for i, t in enumerate(topics))
    orders, group_no = b'', {}
    def group(t, b):
        g, o = t.n.group.get(b, ''), t.n.by_board('option').get(b)
        return o + ': ' + g if o and o.lower() not in g.lower() else g
    lists = []
    for b in has + (['all'] if len(has) > 1 else []):
        rows = []
        if b == 'all':
            seen = set()
            for x in has:
                rows += [(i, x) for i in order(x) if i not in seen]
                seen |= set(order(x))
        else:
            rows = [(i, b) for i in order(b)]
        # (the topics of a group side by side, the groups in the order of their first; the options behind what everybody has)
        g = {}
        for i, x in rows:
            g.setdefault((bool(topics[i].n.by_board('option').get(x)), group(topics[i], x)), []).append((i, x))
        rows = [(i, x, k[1]) for k in sorted(g, key=lambda k: k[0]) for i, x in g[k]]
        lists.append(b''.join(struct.pack('>HHII', i, 0, text(topics[i].n.ref.get(x, '')), text(h)) for i, x, h in rows))
    # the search words: for each first letter where its words begin; a word: letters shared with the one before, its others, its places
    by = {}
    for i, t in enumerate(topics):
        for (s, w), v in t.words.items():
            by.setdefault(w, []).append((first[i] + s, v))
    voc, letters, before = bytearray(), [], ''
    for c in 'abcdefghijklmnopqrstuvwxyz0123456789':
        letters.append(len(voc))
        before = ''
        for w in sorted(w for w in by if w[0] == c):
            k = len(os.path.commonprefix([w, before]))
            ps, last = b'', 0
            for s, v in sorted(by[w]):
                ps += varint((s - last) << 3 | v)
                last = s
            voc += bytes([k, len(w) - k]) + w[k:].encode() + varint(len(by[w])) + varint(len(ps)) + ps
            before = w
    letters.append(len(voc))
    # the way back: the first topic that has a link to a form or a type
    back = {}
    for i, t in enumerate(topics):
        for kind, name, s in t.links:
            back.setdefault((kind, name), first[i] + s)
    links = b''.join(struct.pack('>IHH', text(name), s, kind == 'solve') for (kind, name), s in sorted(back.items(), key=lambda x: x[1]))
    parts = [top, sect] + lists + [b''] * (5 - len(lists)) + [struct.pack('>%dI' % len(letters), *letters), bytes(voc), links, b''.join(struct.pack('>III', a, len(p), len(b)) for a, p, b in zip(offsets(packed), packed, blocks)), bytes(strings)]
    at, dirs = 8 + 8 * len(parts), b''
    data = b''
    for p in parts:
        dirs += struct.pack('>II', at + len(data), len(p))
        data += p + b'\0' * (-len(p) % 4)
    index = struct.pack('>HHHBB', len(topics), ns, len(back), len(blocks), len(has)) + dirs + data
    zi = pack(index)
    nz = len(zi)
    zi += b'\0' * (-nz % 4)
    head = struct.pack('>IIIII', nz, len(index), total(zi), len(body), len(blocks))
    head += b''.join(struct.pack('>I', total(p + b'\0' * (-len(p) % 4))) for p in packed)
    head = struct.pack('>I', total(head)) + head
    data = head + zi + body
    crc = zlib.crc32(data)
    f = b'CGPARTS\x01' + struct.pack('>II', 128 + len(data), 128) + b'CGNOTE_1' + VERSION.encode().ljust(8, b'\0')
    f += ('Notes: ' + TITLES[subject]).encode()[:31].ljust(32, b'\0') + struct.pack('>HHI', 1, 0, crc) + b'\0' * 20
    row = b'notes'.ljust(12, b'\0') + struct.pack('>5I', 128, len(data), len(data), crc, 2)
    f += struct.pack('>I', zlib.crc32(f + b'\0' * 4 + row)) + row + data
    info = {'topics': len(topics), 'sections': ns, 'words': len(by), 'text': sum(len(t.data) for t in topics), 'texts packed': len(body),
            'index': len(index), 'index packed': len(zi), 'search words': len(voc), 'file': len(f),
            'each': [(t.n.ref.get(t.n.boards[0], ''), t.n.title, len(t.data), len(t.sections)) for t in topics]}
    return f, info


def offsets(packed):
    out, at = [], 0
    for p in packed:
        out.append(at)
        at += len(p) + (-len(p) % 4)
    return out


def build(out, folders, sizes):
    os.makedirs(out, exist_ok=True)
    raw = raw_names()
    subjects = {}
    for s in SUBJECTS:
        ns = [Note(os.path.join(d, s, f)) for d in folders if os.path.isdir(os.path.join(d, s)) for f in sorted(os.listdir(os.path.join(d, s))) if f.endswith('.md')]
        subjects[s] = [n for n in ns if n.title]
    refs = {(s, r) for s, ns in subjects.items() for n in ns for r in n.ref.values()}
    for s, ns in subjects.items():
        path = os.path.join(out, FILES[s])
        if not ns:
            if os.path.exists(path):
                os.remove(path)
            continue
        f, info = subject_file(s, ns, refs, raw)
        with open(path + '.new', 'wb') as o:
            o.write(f)
        os.replace(path + '.new', path)
        print('%s: %d bytes: %d topics, %d sections, %d bytes of text packed to %d; %d words to find them, index %d packed to %d' % (
            FILES[s], info['file'], info['topics'], info['sections'], info['text'], info['texts packed'], info['words'], info['index'], info['index packed']))
        if sizes:
            for ref, title, n, k in info['each']:
                print('    %-10s %-44s %6d bytes, %2d sections' % (ref, title, n, k))


# --- pages: every note as a page of eActivity --------------------------------------------------------------------------------------

LETTER = {'maths': 'M', 'further': 'F', 'biology': 'B', 'chemistry': 'C', 'physics': 'P', 'computing': 'K', 'gcse': 'G'}


def to_latex(forms):
    """{a formula as the notes write it: the same in LaTeX}; None: it can't be read, or doesn't come back the same"""
    forms = sorted(set(forms))
    r = subprocess.run([SIM, '--latex-write'], input='\n'.join(forms + ['']).encode(), capture_output=True, timeout=60)
    rows = [l.split('\t') for l in r.stdout.decode().split('\n')]
    return {f: l[0] if l[1:] == ['same'] else None for f, l in zip(forms, rows)}


def split_note(text):
    """the note's lines, each table and each drawing whole, as src/eact_note.c note_split does"""
    rows, out, i = text.rstrip('\n').split('\n'), [], 0
    while i < len(rows):
        k = i + 1
        if rows[i].startswith(('```fig', '```code')):
            while k < len(rows) and not rows[k].startswith('```'):
                k += 1
            k += 1
        elif rows[i].startswith('|'):
            while k < len(rows) and rows[k].startswith('|'):
                k += 1
        out.append('\n'.join(rows[i:k]))
        i = k
    return out


MATHS = re.compile(r'(?<![\\$])(\$\$?)([^$\n]+)(\$\$?)')
DRAWN = re.compile(r'^(\s*math \S+ \S+ ")([^"]*)(")', re.M)


def note_page(note, text, link):
    """the page's lines [bytes], and what is wrong"""
    wrong, out, parts = [], [], []
    for p in split_note(text):
        m = re.match(r'^(\[[^\]]*\]\()(.*)(\)\s*)$', p)
        if m:
            to = link(note, m[2])
            if not to:
                continue
            p = m[1] + to + m[3].rstrip()
        parts.append(p)
    def rule(p):
        return None if p.startswith('```code') else DRAWN if p.startswith('```') else MATHS
    tex = to_latex(m[2] for p in parts if rule(p) for m in rule(p).finditer(p))
    for p in parts:
        def one(m):
            t = tex[m[2]]
            if t is None:
                wrong.append("maths can't be read: " + m[2])
                return m[0]
            return m[1] + (t.replace('|', '\\mid ') if p.startswith('|') else t) + m[3]
        out.append((rule(p).sub(one, p) if rule(p) else p).encode())
    return out, wrong


def pages_of(folders):
    """[(a page's file name, its title, note, text)] for every note of every folder: one a note, or one a board where they differ"""
    out, used = [], set()
    for d in folders:
        for root, dirs, files in os.walk(d):
            dirs[:] = sorted(x for x in dirs if x != 'build')
            for f in sorted(files):
                if not f.endswith('.md') or f.lower() == 'readme.md':
                    continue
                n = Note(os.path.join(root, f))
                if not n.title:
                    sys.exit('%s: %s' % (n.path, n.wrong))
                done = []
                for b in n.boards:
                    text = n.text(b)[0]
                    if text in done:
                        continue
                    ref = n.ref.get(b, '')
                    base = LETTER.get(n.subject, '') + re.sub('[^A-Z0-9]', '', (ref if ref and not ref.startswith('0') else n.title).upper()) + (b[0].upper() if done else '')
                    done.append(text)
                    name, k = base[:8], 2
                    while name in used:
                        name, k = base[:8 - len(str(k))] + str(k), k + 1
                    used.add(name)
                    out.append((name, ((ref + ' ' if ref and not ref.startswith('0') else '') + n.title), n, b, text))
    return out


def link_of(all_, note, target):
    """where a note's link goes from its eActivity page; None: nowhere"""
    kind, _, what = target.partition(':')
    if kind in ('practise', 'show'):
        return None                     # (the calculator has none of these yet)
    if kind != 'note':
        return target
    ref, _, head = what.partition('#')
    subject = note.subject
    if '/' in ref:
        subject, ref = ref.split('/', 1)
    for name, _, n, _, _ in all_:
        if n is note if not ref else n.subject == subject and ref in n.ref.values():
            return 'page:' + name + ('#' + head if head else '')
    return None                         # (not written yet: hidden, as in the Notes app)


def pages_build(to, folders):
    sys.path.insert(0, HERE)
    import g4e
    os.makedirs(to, exist_ok=True)
    all_, good = pages_of(folders), True

    for name, title, n, board, text in all_:
        lines, wrong = note_page(n, text, lambda note, to: link_of(all_, note, to))
        data = g4e.page(title, [(g4e.RICH, l) for l in lines])
        with open(os.path.join(to, name + '.G4E'), 'wb') as f:
            f.write(data)
        print('%s.G4E  %6d bytes  %3d lines  %s%s' % (name, len(data), len(lines), title, ' (%s)' % board if len(n.boards) > 1 else ''))
        if len(title) > 32:
            print('  WARNING the title is cut to 32 characters')
        for w in wrong:
            print('  WRONG ' + w)
            good = False
    return 0 if good else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('what', choices=['check', 'build', 'pages'])
    ap.add_argument('paths', nargs='+')
    ap.add_argument('--board', choices=BOARDS)
    ap.add_argument('--theme')
    ap.add_argument('--cover', action='store_true')
    ap.add_argument('--no-picture', action='store_true')
    ap.add_argument('--out', default=os.path.join(NOTES, 'build'))
    ap.add_argument('--notes', action='append')
    ap.add_argument('--sizes', action='store_true')
    args = ap.parse_args()
    if not os.path.exists(SIM):
        sys.exit('the simulator is not built: cgos/sim/build.sh')
    if args.what == 'build':
        return build(args.paths[0], args.notes or [NOTES], args.sizes)
    if args.what == 'pages':
        sys.exit(pages_build(args.paths[0], args.notes or [NOTES]))
    files = []
    for p in args.paths:
        if os.path.isdir(p):
            files += [os.path.join(p, f) for f in sorted(os.listdir(p)) if f.endswith('.md')]
        else:
            files.append(p)
    ok = True
    for f in files:
        text, good = check(f, args)
        print(text)
        ok &= good
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
