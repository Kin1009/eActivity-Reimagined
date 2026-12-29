#!/usr/bin/env python3
r"""g4e.py: eActivity pages (.g4e, docs/g4e.md) on a computer.

  python3 g4e.py show PAGE.G4E             what is in it, as the text below
  python3 g4e.py make NOTES.TXT PAGE.G4E   a page from a text file (put it in the calculator's EACT folder)

The text file, a line of it is a line of the page:
  title: Quadratics        (first line) the page's title; the file's name without it
  # Heading    - bullet    plain text
  = 5^2*pi                 a calculation (EXE on the calculator works it out)
  ---                      a Stop line
  ![](graph.png)           a picture, at most 384 x 216 (needs Pillow)
  > remember this          a memo for the line before
  note: $a=-\omega^2x$      a note line (docs/g4e.md, "Notes"): words with LaTeX, a table, a drawing ...
      : ...                its next line, for a table or a drawing
"""
import os, struct, sys, zlib

TITLE, TEXT, CALC, STOP, PICTURE, STRIP, MEMO, RICH = range(1, 9)
APPS = ['Calculate', 'Graph&Table', 'Equation', 'Statistics', 'Distribution', 'Recursion', 'Num Ineq', 'Notes']
CHAR, FRAC, SQRT, POW, MIXED, NROOT, LOGB, POWB, ABS, INTEG, DERIV, SUM, GRID, CELL = range(14)
PARTS = [0, 2, 1, 1, 3, 2, 2, 2, 1, 3, 2, 4, 1, 1]
NAMES = {FRAC: 'frac', SQRT: 'sqrt', POW: '^', MIXED: 'mixed', NROOT: 'root', LOGB: 'logb', POWB: 'pow', ABS: 'abs',
         INTEG: 'int', DERIV: 'deriv', SUM: 'sum', GRID: 'grid', CELL: ''}
TOKENS = ['sin(', 'cos(', 'tan(', 'asin(', 'acos(', 'atan(', 'log(', 'ln(', 'Ans', 'List ']
CASIO = {0xA9: '*', 0xB9: '/', 0x87: '-', 0x90: 'x', 0xE64F: 'pi', 0xE647: 'theta', 0x8C: 'deg'}


class Bad(Exception):
    pass


def expr_text(b, at=0):
    """an expression's bytes as one line of text; (text, the offset after it)"""
    if at + 2 > len(b):
        raise Bad('expression cut short')
    n = struct.unpack_from('>H', b, at)[0] & 0x7FFF
    at += 2
    out = ''
    for _ in range(n):
        kind, code = struct.unpack_from('>BH', b, at)
        at += 3
        if kind == 0x0F:                    # a Catalog token by name: code is value << 8 | length
            k = code & 0xFF
            out += b[at:at + k].decode('latin-1')
            at += k
            continue
        kind &= 15
        if kind == CHAR:
            out += TOKENS[code - 0xF000] if code >= 0xF000 else CASIO.get(code) or (chr(code) if 32 <= code < 127 else '{%X}' % code)
            continue
        parts = []
        for _ in range(PARTS[kind]):
            t, at = expr_text(b, at)
            parts.append(t)
        if kind == FRAC:
            out += '(%s)/(%s)' % tuple(parts)
        elif kind == POW:
            out += '^(%s)' % parts[0]
        else:
            out += '%s(%s)' % (NAMES[kind], ','.join(parts))
    return out, at


def chunks(b):
    """(type, flags, data) of every chunk; Bad: not a page, or damaged"""
    if len(b) < 32 or b[:4] != b'G4EA':
        raise Bad('not a .g4e file')
    if b[5] > 1:
        raise Bad('needs a newer reader')
    head, size, crc = struct.unpack_from('>HII', b, 6)
    body = b[head:head + size]
    if len(body) != size or zlib.crc32(body) != crc:
        raise Bad('damaged (its checksum is wrong)')
    at = 0
    while at < size:
        t, fl, _, n = struct.unpack_from('>BBHI', body, at)
        if at + 8 + n > size:
            raise Bad('a chunk goes past the end')
        yield t, fl, body[at + 8:at + 8 + n]
        at += 8 + (n + 3) // 4 * 4


def show(b, indent=''):
    out = []
    for t, _, d in chunks(b):
        if t == TITLE:
            out.append('title: ' + d.decode())
        elif t == TEXT:
            s, at = '', 2
            while at < len(d):
                k, n = struct.unpack_from('>BH', d, at)
                r = d[at + 3:at + 3 + n]
                s += r.decode() if k == 0 else expr_text(r)[0]
                at += 3 + n
            out.append(['', '# ', '- '][d[0]] + s)
        elif t == CALC:
            at, p = 0, []
            for _ in range(3):
                n = struct.unpack_from('>H', d, at)[0]
                p.append(d[at + 2:at + 2 + n])
                at += 2 + n
            out.append('= ' + expr_text(p[0])[0])
            if p[1]:
                out.append('    -> ' + expr_text(p[1])[0])
            if p[2]:
                out.append('    (%s)' % p[2].decode())
        elif t == STOP:
            out.append('---')
        elif t == PICTURE:
            out.append('[picture %d x %d]' % struct.unpack_from('>HH', d, 1))
        elif t == STRIP:
            n = d[1]
            data = d[6 + n:]
            if zlib.crc32(data) != struct.unpack_from('>I', d, 2 + n)[0]:
                raise Bad('a strip is damaged')
            out.append('[%s: %s, %d bytes]' % (APPS[d[0]] if d[0] < len(APPS) else 'app %d' % d[0], d[2:2 + n].decode(), len(data)))
            if d[0] == 7 and data:
                out += show(data, indent + '    ')
        elif t == MEMO:
            out.append('> ' + d.decode())
        elif t == RICH:
            out += [('    : ' if i else 'note: ') + r for i, r in enumerate(d.decode().split('\n'))]
        else:
            out.append('[unknown chunk %d, %d bytes]' % (t, len(d)))
    return [indent + s for s in out]


# --- a calculation typed as text -> an expression -------------------------------------------
class Line:
    def __init__(self, s):
        self.s, self.i = s.replace(' ', ''), 0

    def items(self, stop=''):
        """the items up to a character of stop (taken)"""
        out = []
        while True:
            if self.i >= len(self.s):
                if stop:
                    raise Bad('a bracket is open in "%s"' % self.s)
                return out
            if self.s[self.i] in stop:
                self.i += 1
                return out
            out += self.item()

    def item(self):
        s, i = self.s, self.i
        for name, kind in (('sqrt(', SQRT), ('abs(', ABS)):
            if s.startswith(name, i):
                self.i += len(name)
                return [(kind, 0, [self.items(')')])]
        for k, name in enumerate(TOKENS[:9]):
            if s.startswith(name, i):
                self.i += len(name)
                return [(CHAR, 0xF000 + k, [])]
        for name, code in (('pi', 0xE64F), ('theta', 0xE647)):
            if s.startswith(name, i):
                self.i += len(name)
                return [(CHAR, code, [])]
        self.i += 1
        c = s[i]
        if c == '^':
            if s[self.i:self.i + 1] == '(':
                self.i += 1
                return [(POW, 0, [self.items(')')])]
            k = self.i + (s[self.i:self.i + 1] == '-')
            while k < len(s) and (s[k].isdigit() or s[k] == '.'):
                k += 1
            k = max(k, self.i + 1)
            sub, self.i = Line(s[self.i:k]), k
            return [(POW, 0, [sub.items()])]
        if c in '*/':
            return [(CHAR, 0xA9 if c == '*' else 0xB9, [])]
        if c == 'x':
            return [(CHAR, 0x90, [])]
        if not 32 < ord(c) < 127:
            raise Bad('"%s" can\'t be in a calculation' % c)
        return [(CHAR, ord(c.upper()), [])]


def pack(items, small=False):
    o = struct.pack('>H', len(items) | (0x8000 if small else 0))
    for kind, code, parts in items:
        o += struct.pack('>BH', kind | ((1 << len(parts)) - 1) << 4, code)
        for p in parts:
            o += pack(p, small or kind == POW)
    return o


def picture(path):
    from PIL import Image
    im = Image.open(path).convert('RGB')
    im.thumbnail((384, 216))
    w, h = im.size
    raw = im.tobytes()
    px = [struct.pack('>H', (raw[i] & 0xF8) << 8 | (raw[i + 1] & 0xFC) << 3 | raw[i + 2] >> 3) for i in range(0, len(raw), 3)]
    rows, table = b'', b''
    for y in range(h):
        table += struct.pack('>I', len(rows))
        x, row = 0, px[y * w:(y + 1) * w]
        while x < w:
            n = 1
            while x + n < w and n < 128 and row[x + n] == row[x]:
                n += 1
            if n > 1:
                rows += bytes([0x80 + n - 1]) + row[x]
            else:
                while x + n < w and n < 128 and not (x + n + 1 < w and row[x + n] == row[x + n + 1]):
                    n += 1
                rows += bytes([n - 1]) + b''.join(row[x:x + n])
            x += n
    size = 8 if w > 190 or h > 110 else 16
    return bytes([size]) + struct.pack('>HHI', w, h, len(rows)) + table + rows


def chunk_bytes(t, d):
    return struct.pack('>BBHI', t, 0, 0, len(d)) + d + b'\0' * (-len(d) % 4)


def page(title, chunk_list):
    """the file of a page: [(type, data)], its lines from top to bottom"""
    n = sum(t != MEMO for t, _ in chunk_list)
    if n > 500:
        raise Bad('more than 500 lines')
    body = chunk_bytes(TITLE, title[:32].encode()) + b''.join(chunk_bytes(t, d) for t, d in chunk_list)
    if len(body) > (1 << 20) - 32:
        raise Bad('more than 1 MiB')
    return struct.pack('>4sBBHIIIHH8x', b'G4EA', 1, 1, 32, len(body), zlib.crc32(body), 1, 0, n) + body


def make(text, title, folder):
    out = []

    def chunk(t, d):
        out.append((t, d))
    lines = text.replace('\r\n', '\n').rstrip('\n').split('\n')
    if lines[0].lower().startswith('title:'):
        title = lines.pop(0)[6:].strip()
    n = 0
    for s in lines:
        if s.startswith('    : ') and out and out[-1][0] == RICH:
            out[-1] = (RICH, out[-1][1] + b'\n' + s[6:].encode())
            continue
        n += 1
        if s.startswith('> ') and n > 1:
            chunk(MEMO, s[2:122].encode())
            n -= 1
        elif s.startswith('note:'):
            chunk(RICH, s[6:].encode())
        elif s.startswith('= '):
            e = pack(Line(s[2:]).items())
            chunk(CALC, struct.pack('>H', len(e)) + e + b'\0\0\0\0')
        elif s.strip() == '---':
            chunk(STOP, b'')
        elif s.startswith('![') and s.endswith(')') and '](' in s:
            chunk(PICTURE, picture(os.path.join(folder, s[s.index('](') + 2:-1])))
        else:
            style = 1 if s.startswith('# ') else 2 if s.startswith('- ') else 0
            t = (s[2:] if style else s)[:600].encode()
            chunk(TEXT, bytes([style, 0]) + (b'\0' + struct.pack('>H', len(t)) + t if t else b''))
    return page(title, out)


def main(a):
    try:
        if len(a) == 2 and a[0] == 'show':
            print('\n'.join(show(open(a[1], 'rb').read())))
        elif len(a) == 3 and a[0] == 'make':
            name = os.path.splitext(os.path.basename(a[2]))[0]
            if len(name) > 8 or not name.isalnum():
                raise Bad('the page\'s file name: at most 8 letters and digits, then .G4E')
            d = make(open(a[1], encoding='utf-8-sig').read(), os.path.splitext(os.path.basename(a[1]))[0], os.path.dirname(a[1]))
            show(d)
            open(a[2], 'wb').write(d)
            print('%s: %d bytes. Copy it to the EACT folder.' % (a[2], len(d)))
        else:
            print(__doc__)
            return 2
    except (Bad, OSError, UnicodeError, struct.error) as e:
        print('g4e.py: %s' % e, file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
