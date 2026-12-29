#!/usr/bin/env python3
r"""allnotes.py: every page of CG100+ that is there to be read, as a page of eActivity (.g4e) of its own, in folders by subject and grade.

  allnotes.py OUT              writes OUT/..., to be copied into the calculator's EACT folder
  allnotes.py OUT --show NAME  prints the lines of the pages whose folder/name has NAME in it, writes nothing

Made from the texts the apps themselves are made from, so after a change to one run this again (the simulator built: cgos/sim/build.sh):
  vn/maths.txt, vn/science.txt   Vietnam's school maths and science, grades 9 to 12     VNMATH VNPHYS VNCHEM VNBIO, a folder a grade
  notes/cpp/*.txt                the C++ pages, English and Vietnamese                  CPPEN CPPVI, a folder a chapter
  src/cs_facts.c                 Computer Science: Facts to Learn                       COMPSCI
  tools/sheets.c                 the formula sheets and the tables                      FORMULAE
  src/sci_*.c                    Physics, Chemistry, Biology, GCSE Maths: the tables a page each, the forms' notes a page a topic
  notes/                         the Notes app's (tools/notes.py)                       NOTES
A folder's TITLE.TXT is its name on the screen. The pages stand in the order of their files' names: the app's own order."""
import os, re, shutil, subprocess, sys, unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cpp_pages, g4e, langpack, mkvn, notes

SUP = str.maketrans('⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻', '0123456789+-')
SUPS, SUBS = '⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻', '₀₁₂₃₄₅₆₇₈₉ₙ₊₋'
FUNCS = 'sin cos tan sec cosec cot log ln exp'.split()


# --- Formulas typed in a line (the Vietnamese pages) -> LaTeX --------------------------------------------------------------------------

class No(Exception):
    pass


class Line:
    """a formula from place `at` of a line on: a sum, or sums with = < > between. What is not certainly a formula is refused (No), and
    stays as it was typed: a / b . c could mean two things, km/h is a unit, đối/huyền are words"""
    WORDS = {'Wđ', 'Wt', 'KC', 'ZL', 'ZC', 'CM', 'Sxq', 'igh', 'mct', 'mdd', 'eps', 'Ura', 'Uvào', 'vtb', 'abc', 'bc', 'ax', 'by', 'uv', 'Bh', 'px',
             'ACos', 'Rn', 'πRl', 'πR', 'πRn', 'πf', 'λD', 'kλ', 'ωt', 'ωL', 'ωC', 'xy', 'AB', 'ac', 'vT', 'Ax', 'By', 'Cz', 'Rl'}
    REL = ('=', '≈', '≥', '≤', '≠', '<', '>', '→')

    def __init__(self, s, at):
        self.s, self.i, self.big = s, at, 0

    def c(self, k=0):
        return self.s[self.i + k] if self.i + k < len(self.s) else ''

    def eat(self, t):
        if self.s.startswith(t, self.i):
            self.i += len(t)
            return True
        return False

    def try_(self, f):
        at, big = self.i, self.big
        try:
            return f()
        except No:
            self.i, self.big = at, big
            return None

    def group(self, a, b):
        """what stands between a and b, None: no a here"""
        if not self.eat(a):
            return None
        out = self.sums()
        if not self.eat(b):
            raise No
        return out

    def raised(self):
        out = ''
        while self.c() and self.c() in SUPS:
            out += self.c().translate(SUP)
            self.i += 1
        if out:
            return '^{' + out + '}'
        if self.c() == '^':
            self.i += 1
            self.big += 1
            g = self.group('(', ')')
            if g is None:
                m = re.match(r'\d+|[a-zA-Z]', self.s[self.i:])
                if not m:
                    raise No
                g, self.i = m[0], self.i + m.end()
            return '^{' + g + '}'
        return ''

    def prim(self):
        """(LaTeX, the same without its brackets when it is only a bracket)"""
        c = self.c()
        m = re.match(r'\d+(,\d+)?', self.s[self.i:])
        if m:
            self.i += m.end()
            t = m[0] + self.raised()
            return t, t
        if c == '√' or self.s.startswith('³√', self.i):
            root = '[3]' if c == '³' else ''
            self.i += 1 + bool(root)
            self.big += 1
            g = self.group('(', ')')
            if g is None:
                g = self.prim()[0]
            t = '\\sqrt' + root + '{' + g + '}' + self.raised()
            return t, t
        if c == '(':
            g = self.group('(', ')')
            up = self.raised()
            while self.c() and self.c() in "'!":
                up += self.c()
                self.i += 1
            return '(' + g + ')' + up, '(' + g + ')' + up if up else g
        if c == '[':
            m = re.match(r'\[[A-Z]\]', self.s[self.i:])
            if not m:
                raise No
            self.i += 3
            t = m[0] + self.raised()
            return t, t
        if c == '|':
            self.i += 1
            bars, self.bars = self.bars, 1
            g = self.sums()
            self.bars = bars
            if not self.eat('|'):
                raise No
            t = '\\lvert ' + g + '\\rvert ' + self.raised()
            return t, t
        m = re.match(r"(?:(?![⁰¹²³⁴⁵⁶⁷⁸⁹])[^\W\d_])+", self.s[self.i:])
        if not m:
            raise No
        w = m[0]
        for f in FUNCS:
            if w == f:
                self.i += len(w)
                base = ''
                if f == 'log' and re.match(r'\([a-z]\)', self.s[self.i:]):
                    base = '_{' + self.s[self.i + 1] + '}'
                    self.i += 3
                    self.big += 1
                up = self.raised()
                self.eat(' ')
                arg = self.factor()[0]
                t = '\\' + f + base + up + (' ' if arg[0] != '(' else '') + arg
                return t, t
        if w not in self.WORDS and len(w) > 1 and not (len(w) <= 3 and all(ord(x) < 128 or 'α' <= x <= 'ω' or x in 'ΔΩ' for x in w) and w in self.WORDS):
            if w[0] == 'Δ' or w in ('ln2',) or re.fullmatch('[0-9a-z]?[πλωρΔ][A-Za-z]?', w):
                pass
            else:
                raise No
        self.i += len(w)
        t = w
        if w[0] not in 'Δπλω' and len(w) > 1 and w in ('Wđ', 'Wt', 'KC', 'ZL', 'ZC', 'CM', 'Sxq', 'igh', 'mct', 'mdd', 'Ura', 'Uvào', 'vtb', 'vT'):
            t = w[0] + '_{\\text{' + w[1:] + '}}'
            if w == 'vT':
                t = 'v_{T' + self.c() + '}'
                self.i += 1
        elif w == 'eps':
            t = 'ε'
        else:
            m = re.match(r'\d\d?', self.s[self.i:])
            if m:
                t += '_{' + m[0] + '}'
                self.i += m.end()
        while self.c() and self.c() in "'!":
            t += self.c()
            self.i += 1
        t += self.raised()
        if self.c() == '(' and len(w) == 1 and re.match(r'\([A-Za-zΩ](, ?[a-z]|\|[A-Z]|[A-Z])?\)', self.s[self.i:]):        # f(x), C(n,k), P(A|B)
            m = re.match(r'\(([^)]*)\)', self.s[self.i:])
            t += '(' + m[1].replace('|', '\\mid ') + ')' + ''
            self.i += m.end()
            t += self.raised()
        return t, t

    def factor(self):
        """primaries with nothing between: 2a, πRn, 4R"""
        parts = [self.prim()]
        while self.c() and (self.c() in '(√|[' or self.c().isalnum()) and not (self.c() == '|' and self.bars):
            p = self.try_(self.prim)
            if p is None:
                raise No
            parts.append(p)
        if len(parts) == 1:
            return parts[0]
        t = ''.join(p[0] for p in parts)
        return t, t

    bars = 0

    def term(self):
        sign = '-' if self.eat('-') else ''
        top = [self.factor()]
        under = False
        while True:
            m = re.match(r' ?(\.|×|/) ?(?=\S)', self.s[self.i:])
            if not m or m[1] == '.' and not re.match(r' ?\. ?[\w√(\[]', self.s[self.i:]) or m[1] == '.' and self.s[self.i + 1:self.i + 2] == ' ' and self.c() != ' ':
                break
            at, big = self.i, self.big
            self.i += m.end()
            try:
                f = self.factor()
            except No:
                self.i, self.big = at, big
                if m[1] == '/':
                    raise
                break
            if m[1] == '/':
                if under:
                    raise No
                self.big += 1
                num = top[0][1] if len(top) == 1 else ''.join(x[0] for x in top)
                top, under = [('\\frac{' + num + '}{' + f[1] + '}',) * 2], True
            else:
                if under and m[1] == '.':
                    raise No                    # a/b.c
                op = '.' if m[1] == '.' else '\\times '
                top += [(op, op), f]
        return sign + (''.join(x[0] for x in top))

    def sums(self):
        out = self.term()
        while True:
            m = re.match(r' ?([-+]) ?(?=\S)', self.s[self.i:])
            if m:
                at, big = self.i, self.big
                self.i += m.end()
                t = self.try_(self.term)
                if t is None:
                    self.i, self.big = at, big
                    raise No
                out += m[1] + t
                continue
            m = re.match(r' ?([=≈≥≤≠<>→]) ?(?=\S)', self.s[self.i:])
            if m:
                at, big = self.i, self.big
                self.i += m.end()
                t = self.try_(self.sums)
                if t is None:                   # (words: = the sum of all)
                    self.i, self.big = at, big
                    return out
                return out + {'<': '<', '>': '>', '→': '\\to '}.get(m[1], m[1]) + t
            return out


def in_line(s):
    """a sentence with its formulas between $ signs, where they need more than a line of letters: a fraction, a root, a power, a base"""
    out, i = '', 0
    while i < len(s):
        if (i == 0 or s[i - 1] in ' (:;π') and s[i] != ' ' and not re.search('[\\d⁰¹²³⁴-⁹] $', s[:i]):         # (3 m/s: a unit)
            m = re.match(r'∫([^;=]+?) dx( = )?', s[i:])
            if m:
                body = in_line(m[1])
                body = body[1:-1] if body.startswith('$') and body.endswith('$') and body.count('$') == 2 else m[1] if '$' not in body and '/' not in body else None
                if body is not None:
                    for f in FUNCS:
                        body = re.sub(r'(?<!\\)\b%s ' % f, r'\\%s ' % f, body)
                    out += '$\\int ' + body.replace('²', '^2') + '\\,dx$' + (m[2] or '')
                    i += m.end()
                    continue
            p = Line(s, i)
            try:
                t = p.sums()
            except No:
                t = None
            rest = s[p.i:]
            if t and p.big and (not rest or re.match(r'[ ;:,.)?]', rest)) and not re.match(r' ?[-+/×](?! ?\d*[^\W\d]{3})|\.\w| tb\b', rest):
                out += '$' + t.strip() + '$'
                i = p.i
                continue
        out += s[i]
        i += 1
    return out


def sentence(s):
    """a sentence of a page: a formula and nothing else stands on a line of its own"""
    t = in_line(plain(s))
    m = re.fullmatch(r'\$([^$]+)\$\.?', t)
    return '$$' + m[1] + '$$' if m else '- ' + re.sub(r'\$\.$', '$', t)


def plain(s):
    """words, with nothing in them that is a mark of a note"""
    s = s.replace('\\', '\\\\') if '\\' in s else s
    s = s.replace('$', '\\$')
    return re.sub(r'(?<![\w^])(10)\^(-?)(\d+)', lambda m: m[1] + ('⁻' if m[2] else '') + ''.join(SUPS[int(d)] for d in m[3]), s)


# --- The texts in the calculator's codes ------------------------------------------------------------------------------------------------

_uni = {}


def uni(code):
    """a two-byte Casio code as UTF-8, as eActivity writes it"""
    if code not in _uni:
        out = subprocess.run([notes.SIM, '--utf8'], input=b'%x' % code, capture_output=True, timeout=20).stdout.decode()
        _uni[code] = out.rstrip('\n')
        if not _uni[code]:
            sys.exit('no letter for Casio code %04X' % code)
    return _uni[code]


TEX = {0xe5be: '\\pm ', 0xe5bf: '\\mp ', 0xe551: '\\sum ', 0xe6bb: '\\int ', 0xe691: '\\to ', 0xe594: '\\dots ', 0x7f53: '\\infty ', 0xe69e: '\\infty '}
FRAC, END, ROOT, POWER, BARS, LOG, INTEG = range(1, 8)


def codes(b):
    i = 0
    while i < len(b):
        two = b[i] in (0xe5, 0xe6, 0xe7, 0x7f)
        yield b[i] << 8 | b[i + 1] if two else b[i]
        i += 1 + two


ONE = {0xa9: '×', 0xb9: '÷', 0x87: '-', 0x9c: '°', 0x10: '≤', 0x11: '≠', 0x12: '≥', 0xc2: '\u0304x', 0x86: '√', 0xe594: '...', 0xe5de: 'ₙ', 0xe5db: '₊', 0xe5dc: '₋', 0xe6b1: '≈', 0xe6b2: '≡', 0x7f53: '∞'}


def letter(c):
    return ONE.get(c) or (chr(c) if 32 <= c < 127 else langpack.BACK.get(c.to_bytes(1 + (c > 255), 'big')) or uni(c))


def row(b):
    """a row of the formula sheets (sheet_codes.h): words as words, what is maths between $ signs"""
    toks, at = list(codes(b)), 0

    def box(at):
        """the LaTeX up to END; (it, the place after)"""
        out, word = '', ''
        def flush():
            nonlocal out, word
            if word:
                if word == 'xln':
                    out, word = out + 'x', 'ln'
                if word == 'Sxx':
                    out, word = out + 'S_{xx}', ''
                    return
                out += '\\' + word + ' ' if word in FUNCS else '^{n}C_{' + word[-1] + '}' if re.fullmatch('nC[r12]', word) else word if len(word) == 1 or re.fullmatch("[a-z]{2}|dx|du|dv|dy|ac|gh", word) and word not in ('of', 'or', 'to', 'in', 'is', 'by', 'at', 'if') else '\\text{' + word + '}'
                word = ''
        while at < len(toks) and toks[at] != END:
            c = toks[at]
            ch = chr(c) if c < 127 else ''
            if ch.isalpha() and c > 31 or word and c == 32 and not word in FUNCS and at + 1 < len(toks) and toks[at + 1] < 127 and chr(toks[at + 1]).isalpha() and len(word) > 1:
                word += ch
                at += 1
                continue
            if word == 'nC' and ch.isdigit():
                word += ch
                at += 1
                continue
            flush()
            if c in (FRAC, ROOT, POWER, BARS, LOG, INTEG):
                t, at = template(at)
                out += t
                continue
            out += '' if c == 32 and out.endswith(' ') else mark(c)
            at += 1
        flush()
        return out, at + 1

    def mark(c):
        if c == 0xc2:
            return '\\bar{x}'
        if c in TEX:
            return TEX[c]
        t = letter(c)
        if t == '~':
            return '\\sim '
        if t in '%$&#{}':
            return '\\' + t
        if t in SUBS:
            return '_{' + unicodedata.normalize('NFKC', t) + '}'
        if t in SUPS:
            return '^{' + t.translate(SUP) + '}'
        return '\\mid ' if t == '|' else t

    def template(at):
        k = toks[at]
        a, at = box(at + 1)
        a = a.strip()
        if k == ROOT:
            return '\\sqrt{' + a + '}', at
        if k == POWER:
            return '^{' + a + '}', at
        if k == BARS:
            return '\\lvert ' + a + '\\rvert ', at
        b, at = box(at)
        if k == FRAC:
            return '\\frac{' + a + '}{' + b + '}', at
        if k == LOG:
            return '\\log_{' + a + '}(' + b + ')', at
        c, at = box(at)
        return '\\int_{' + b + '}^{' + c + '} ' + a + '\\,dx', at

    # the row in pieces: words, and the maths between them. hard: it needs LaTeX (else it stays as it is typed)
    out, run, typed, hard = [], '', '', False
    def close():
        nonlocal run, typed, hard
        lead, body, tail = re.fullmatch(r'([\s:,]*)(.*?)([\s,.:;]*)', run, re.S).groups()
        body = body.replace('S\\infty', 'S_{\\infty}')
        body = re.sub(r'(_\{.\}){2,}', lambda m: '_{' + re.sub('[_{}]', '', m[0]).replace('−', '-').replace('₊', '+') + '}', body)
        out.append(lead + broken(body) + tail if hard and body else typed)
        run, typed, hard = '', '', False
    near = lambda k: 0 <= k < len(toks) and toks[k] != 32 and not (toks[k] < 127 and chr(toks[k]) in ',.:;')
    while at < len(toks):
        c = toks[at]
        if c < 127 and chr(c).isalpha():
            k = at
            while k < len(toks) and toks[k] < 127 and (chr(toks[k]).isalpha() or toks[k] == 39 and k + 2 < len(toks) and toks[k + 1] == 115):
                k += 1
            w = ''.join(chr(x) for x in toks[at:k])
            if w == 'nC' and k < len(toks) and 48 <= toks[k] < 58:
                w += chr(toks[k])
                k += 1
            if re.fullmatch('nC[a-z0-9]', w):
                run += ('' if run.strip() else '\\ ') + '^{n}C_{%s}' % w[-1]
                hard = True
            elif w in FUNCS:
                run = (run.rstrip() + '\\ ' if re.search(r'[a-zA-Z}] *$', run) and not re.search(r'\\[a-z]+ $', run) else run) + '\\' + w + ' '
            elif w == 'Sxx':
                run += 'S_{xx}'
                hard = True
            elif len(w) == 1 and (w not in 'aAI' or near(at - 1) or near(k)) or len(w) == 2 and w != 'or' and (w not in SMALL and w[0].islower() or w in SMALL and (near(at - 1) and (near(k) or k == len(toks)) or k < len(toks) and toks[k] == POWER)) \
                    or len(w) == 1 and re.search(r'\\[a-z]+ $', run):
                run += w
            else:
                close()
                out.append(w)
                at = k
                continue
            typed += w
            at = k
            continue
        if c < 8:
            t, at = template(at)
            run += t
            hard = True
            continue
        if c == 32 and at + 1 < len(toks) and toks[at + 1] == 32:
            close()
            out.append('  ')
            at += 2
            continue
        if c == 0xc2 or c in (0xe551, 0xe6bb):
            hard = True
        run += '' if c == 32 and run.endswith(' ') else mark(c)
        typed += plain(letter(c))
        at += 1
    close()
    return ''.join(out)


def broken(tex):
    """a formula between $ signs; in several, that can stand in two rows, after a comma and, when it is long, before a + or ="""
    parts, depth, at = [], 0, 0
    for m in re.finditer(r'\\lvert|\\rvert|\\[{}]|\\[a-z]+|.', tex):
        t = m[0]
        depth += (t in ('{', '(', '[', '\\{', '\\lvert')) - (t in ('}', ')', ']', '\\}', '\\rvert'))
        if depth: continue
        if t == ',' and tex[m.end():m.end() + 1] == ' ':
            parts.append((tex[at:m.start()], ','))
            at = m.end()
        elif t in '+=' and len(re.sub(r'\\[a-z]+|[{}_^]', '', tex[at:m.start()])) > 14 and len(tex) > 70:
            parts.append((tex[at:m.start()], ''))
            at = m.start()
    parts.append((tex[at:], ''))
    return ' '.join('$' + a.strip() + '$' + b for a, b in parts)


SMALL = 'of or to in is by at if as an no it be so on we up kn mm cm km kg'.split()


def sheet(rows, link={}):
    """a formula sheet's rows as lines"""
    out, i = [], 0
    while i < len(rows):
        r = rows[i]
        kind, cells = r[:1], r[1:].split(b'\t')
        if kind == b'#':
            out.append('## ' + row(cells[0]))
        elif len(cells) > 1:
            k = i
            while k < len(rows) and rows[k][:1] != b'#' and len(rows[k].split(b'\t')) == len(cells):
                k += 1
            if cells[0] in (b'f(x)', b'Function'):
                t = []
                for x in rows[i:k]:
                    a, b = (row(c) for c in x[1:].split(b'\t'))
                    b = b.replace('}\\ \\ln', '}\\ln')                  # (as wide as the page)
                    b = b.strip().split('$, $')
                    if len(b) == 2 and len(b[1]) < 12:          # (its condition)
                        b = [b[0] + ',\\ ' + b[1]]
                    t.append([a, b[0] + ('$' if len(b) > 1 else '')])
                    if len(b) > 1:                              # (a formula a cell)
                        t.append(['', '$' + b[1]])
                out.append(table(t))
            else:
                out += [' :: '.join(row(c) for c in r[1:].split(b'\t')) for r in rows[i:k]]
            i = k
            continue
        else:
            t = '[%s](%s)' % (row(cells[0]), link[r[1:]]) if r[1:] in link else row(cells[0])
            m = re.fullmatch(r'\$([^$]+)\$', t)
            out.append('$$' + m[1] + '$$' if m else t)
        i += 1
    return out


def table(rows):
    rows = [[c.replace('|', '\\|') for c in r] for r in rows]
    return '\n'.join(['| ' + ' | '.join(rows[0]) + ' |', '|' + '---|' * len(rows[0])] + ['| ' + ' | '.join(r) + ' |' for r in rows[1:]])


# --- The pages: [(folder, folder's titles, [(name, title, lines)])] ----------------------------------------------------------------------

def bare(s):
    s = unicodedata.normalize('NFD', s.replace('đ', 'd').replace('Đ', 'D'))
    return re.sub('[^A-Z0-9]', '', s.upper().replace('C++', 'CPP').encode('ascii', 'ignore').decode())


def named(pages):
    return [(('%02d' % (i + 1)) + (bare(t)[:6] or 'PAGE'), t, l) for i, (t, l) in enumerate(pages)]


def vietnam():
    out = []
    grade = lambda g: 'L%02d' % int(re.search(r'\d+', g)[0])
    for g, subs in mkvn.read('maths.txt'):
        out.append((('VNMATH', grade(g)), ('Toán', g), named([(p, [sentence(s) for s in l]) for _, pages in subs for p, l in pages])))
    code = {'Vật lí': 'VNPHYS', 'Hoá học': 'VNCHEM', 'Sinh học': 'VNBIO'}
    for g, subs in mkvn.read('science.txt'):
        for s, pages in subs:
            out.append(((code[s], grade(g)), (s, g), named([(p, [sentence(x) for x in l]) for p, l in pages])))
    return out


def cpp():
    out = []
    for lang, folder, title in (('en', 'CPPEN', 'C++ English'), ('vi', 'CPPVI', 'C++ Việt')):
        heads = cpp_pages.HEADS[lang]
        for i, ch in enumerate(cpp_pages.parse()):
            pages = []
            for p in ch['pages']:
                l = ['## ' + heads[0]] + [plain(t) for t in p['@' + lang] if not t.startswith('> ')]
                l += ['## ' + heads[1]] + ['- ' + plain(t[2:]) for t in p['@' + lang] if t.startswith('> ')]
                for h, k in ((2, '@code'), (3, '@in'), (4, '@out')):
                    if p[k]:
                        l += ['## ' + heads[h], '```code\n' + '\n'.join(p[k]) + '\n```']
                pages.append((p['name'] if lang == 'en' else p['vi_name'], l, p['name']))
            out.append(((folder, '%02d%s' % (i + 1, bare(ch['en'])[:6])), (title, ch[lang]),
                        [('%02d%s' % (k + 1, bare(en)[:6] or 'PAGE'), t, l) for k, (t, l, en) in enumerate(pages)]))
    return out


def fact(s):
    """Computer Science's text: bars over letters, its own signs"""
    def words(b):
        return ''.join({3: '⊕', 4: '·', 5: '□', 7: '∞'}.get(c) or letter(c) for c in codes(b))
    if b'\x01' not in s:
        return plain(words(s))
    def bar(b):
        out, i = '', 0
        for part in re.split(rb'(\x01[^\x02]*\x02)', b):
            out += '\\overline{' + words(part[1:-1]).replace('·', '\\cdot ') + '}' if part[:1] == b'\x01' else words(part).replace('·', '\\cdot ').replace('⊕', '\\oplus ')
        return out
    return '  '.join('$' + bar(x) + '$' for x in re.split(rb' {2,}', s))


def reading():
    out = subprocess.run([notes.SIM, '--reading'], capture_output=True, timeout=30, check=True).stdout
    return [r.split(b'\x1f') for r in out.split(b'\n') if r]


def science(rows):
    """a table page of the science subjects"""
    out, i, joined = [], 0, False
    text = lambda b: row(b)
    while i < len(rows):
        r = rows[i]
        if r[:1] == b'#' and b'\t' in r:
            k = i + 1
            while k < len(rows) and b'\t' in rows[k] and rows[k][:1] != b'#':
                k += 1
            out.append(table([[text(c) for c in x.lstrip(b'#').split(b'\t')] for x in rows[i:k]]))
            i = k
            continue
        if r[:1] == b'#': out.append('## ' + text(r[1:]))
        elif r[:1] in (b' ', b'\t') and out and not out[-1].startswith('#'):          # the line before goes on
            out[-1] += ('; ' if joined and ' :: ' in out[-1] or r.strip().startswith(b'both ') else ' ') + text(r.strip())
            joined = True
            i += 1
            continue
        elif b'\t' in r: out.append(' :: '.join(text(c) for c in r.split(b'\t')))
        else: out.append(re.sub(r'^- (\d) (?=[A-Z])', r'\1. ', '- ' + text(r)))
        joined = False
        i += 1
    return out


def subjects(rows):
    out, facts = [], []
    for r in rows:
        if r[0] != b'C': continue
        l, code = [], []
        def end():
            if code: l.append('```code\n' + '\n'.join(code) + '\n```')
            code.clear()
        for t in r[2].split(b'|'):
            if t[:1] == b'.':
                code.append(''.join(letter(c) for c in codes(t[1:])))
                continue
            end()
            if t[:1] == b'#': l.append('## ' + fact(t[1:]))
            elif re.match(rb'\d\. ', t): l.append(fact(t))
            else: l.append('- ' + fact(t))
        end()
        facts.append((langpack.readable(r[1]), l))
    out.append((('COMPSCI',), ('Comp. Sci.',), named(facts)))
    for s, folder in ((b'Physics', 'PHYSICS'), (b'Chemistry', 'CHEM'), (b'Biology', 'BIOLOGY'), (b'GCSE Maths', 'GCSE')):
        topics, pages = [], []
        for r in rows:
            if r[0] == b'C' or r[1] != s: continue
            if r[0] == b'T': pages.append((row(r[3]), science(r[4:])))
            else:
                if not topics or topics[-1][0] != r[2]: topics.append((r[2], []))
                topics[-1][1].extend(['## ' + row(r[3])] + ['- ' + row(t) for t in r[4].split(b'|') if t])
        out.append(((folder,), (s.decode(),), named(pages + [(row(t), l) for t, l in topics])))
    return out


def formulae():
    import mksheets
    s = [x.strip(b'\0').split(b'\0') for x in mksheets.raw().split(b'\0\0') if x.strip(b'\0')]
    book, know, gcse, edx, norm, pmcc, rand, lds, words, gknow = s
    cells = lambda t: [[row(c) for c in r.split(b'\t')] for r in t]
    link = {b'Percentage Points of The Normal Distribution': 'page:06PERCEN', b'Critical Values: Product Moment Coefficient': 'page:07CRITIC', b'Random Numbers': 'page:08RANDOM'}
    pages = [('AQA: Formulae Booklet', sheet(book)), ('Edexcel: Formulae Booklet', sheet(edx, link)), ('A-level: Must Know', sheet(know)),
             ('GCSE: Formulae Sheet', sheet(gcse)), ('GCSE: Must Know', sheet(gknow)),
             ('Percentage Points, Normal', [table(cells(norm))]), ('Critical Values, PMCC', [table(cells(pmcc))]),
             ('Random Numbers', ['```code\n' + '\n'.join(' '.join(x.decode() for x in r.split(b'\t')[k:k + 10]) for k in (0, 10) for r in rand) + '\n```']),
             ('Edexcel: Large Data Set', sheet(lds)), ('Statistics: What to Write', sheet(words))]
    return [(('FORMULAE',), ('Formulae',), named(pages))]


def app_notes():
    all_ = notes.pages_of([notes.NOTES])
    def link(note, target):
        return notes.link_of(all_, note, target)
    out = []
    for name, title, n, board, text in all_:
        l, wrong = notes.note_page(n, text, link)
        for w in wrong: sys.exit(name + ': ' + w)
        out.append((name, title, [x.decode() for x in l]))
    return [(('NOTES',), ('Notes',), out)]


def everything():
    return vietnam() + cpp() + subjects(reading()) + formulae() + app_notes()


def main():
    if len(sys.argv) not in (2, 4) or sys.argv[1].startswith('-'): sys.exit(__doc__)
    if not os.path.exists(notes.SIM): sys.exit('the simulator is not built: cgos/sim/build.sh')
    to, show = sys.argv[1], sys.argv[3] if len(sys.argv) == 4 else None
    size = n = 0
    seen = set()
    for folder, titles, pages in everything():
        for k in range(len(folder)):
            d = os.path.join(to, *folder[:k + 1])
            if show is None and d not in seen:
                os.makedirs(d, exist_ok=True)
                open(os.path.join(d, 'TITLE.TXT'), 'w', encoding='utf-8').write(titles[k] + '\n')
            seen.add(d)
        for name, title, lines in pages:
            where = '/'.join(folder + (name,))
            if where in seen or not re.fullmatch('[A-Z0-9]{1,8}', name): sys.exit('%s: a name twice, or not a name' % where)
            seen.add(where)
            if len(title) > 32: sys.exit('%s: the title is over 32 characters' % where)
            for l in lines:
                if '```' not in l[:3] and l[:1] != '|' and len(l) > 590: sys.exit('%s: a line of %d characters: %s' % (where, len(l), l))
            if show is not None:
                if show in where: print('=== %s: %s\n%s' % (where, title, '\n'.join(lines)))
                continue
            data = g4e.page(title, [(g4e.RICH, l.encode()) for l in lines])
            open(os.path.join(to, *folder, name + '.G4E'), 'wb').write(data)
            size += len(data)
            n += 1
    if show is None: print('%d pages, %d folders, %d bytes' % (n, len([d for d in seen if d.startswith(to)]), size))


if __name__ == '__main__':
    main()
