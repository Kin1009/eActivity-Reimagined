#!/usr/bin/env python3
r"""CUDB writer: puts people's own files in the form CG100+'s Database > My files
reads (docs/cudb.md, version 1). The reference for the Casio Unlocked installer.

  cudb.py add DIR TYPE SOURCE [--title T] [--name NAME]
      TYPE: note (.txt/.md), sheet (.md), table (.csv), image (.png/.jpg/...),
      pdf (.pdf, needs pdftoppm). Converts SOURCE into DIR (the calculator's
      \fls0\CUDB\ folder, made if missing) and adds its line to DIR/INDEX.TXT.
  cudb.py check DIR      every rule of docs/cudb.md, one line per problem
  cudb.py cui OUT.cui PNG...   pictures (one page each) -> a .CUI file
  cudb.py decode IN.cui PAGE OUT.png   a page back to a picture (tests)

Pictures: Pillow. Nothing here needs the calculator."""
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

VERSION = 1
TYPES = {'note': ('.TXT', '.MD'), 'sheet': ('.MD',), 'table': ('.CSV',), 'image': ('.CUI',), 'pdf': ('.CUI',)}
MAX_ENTRIES, INDEX_MAX, TITLE_MAX = 200, 32768, 40
NOTE_MAX, CSV_MAX, COLS, ROWS = 65536, 262144, 26, 999
PAGE_W, PAGE_H, PAGES, PAGE_MAX, FILE_MAX = 2048, 4096, 999, 1 << 20, 16 << 20
SCREEN = (384, 216)


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def encode_row(px):
    """one row of RGB565 values -> packets (docs/cudb.md)"""
    out = bytearray()
    i, n = 0, len(px)
    lit = []

    def flush():
        while lit:
            k = min(128, len(lit))
            out.append(k - 1)
            for v in lit[:k]:
                out.extend(struct.pack('>H', v))
            del lit[:k]
    while i < n:
        j = i
        while j < n and j - i < 128 and px[j] == px[i]:
            j += 1
        if j - i >= 2:
            flush()
            out.append(127 + (j - i))
            out += struct.pack('>H', px[i])
            i = j
        else:
            lit.append(px[i])
            i += 1
    flush()
    return bytes(out)


def encode_page(im):
    im = im.convert('RGB')
    w, h = im.size
    assert 1 <= w <= PAGE_W and 1 <= h <= PAGE_H, 'page size %dx%d' % (w, h)
    data = im.tobytes()
    rows, offs, at = [], [], 0
    for y in range(h):
        line = data[3 * w * y:3 * w * (y + 1)]
        px = [rgb565(line[3 * x], line[3 * x + 1], line[3 * x + 2]) for x in range(w)]
        r = encode_row(px)
        offs.append(at)
        rows.append(r)
        at += len(r)
    body = b''.join(rows)
    return struct.pack('>HHI', w, h, len(body)) + b''.join(struct.pack('>I', o) for o in offs) + body


def make_cui(pages):
    """pages: Pillow images -> the bytes of a .CUI file"""
    assert 1 <= len(pages) <= PAGES
    enc = [encode_page(p) for p in pages]
    for k, e in enumerate(enc):
        if struct.unpack('>I', e[4:8])[0] > PAGE_MAX:
            raise ValueError('page %d has over 1 MB of row data: make it smaller' % (k + 1))
    head = b'CUIM' + bytes([VERSION, 0]) + struct.pack('>H', len(enc))
    at = len(head) + 4 * len(enc)
    table = b''
    for e in enc:
        table += struct.pack('>I', at)
        at += len(e)
    out = head + table + b''.join(enc)
    if len(out) > FILE_MAX:
        raise ValueError('over 16 MB')
    return out


def decode_page(b, page):
    from PIL import Image
    assert b[:4] == b'CUIM'
    n = struct.unpack('>H', b[6:8])[0]
    off = struct.unpack('>I', b[8 + 4 * page:12 + 4 * page])[0]
    w, h, L = struct.unpack('>HHI', b[off:off + 8])
    rows = [struct.unpack('>I', b[off + 8 + 4 * y:off + 12 + 4 * y])[0] for y in range(h)]
    d = b[off + 8 + 4 * h:off + 8 + 4 * h + L]
    im = Image.new('RGB', (w, h), 'white')
    pix = im.load()
    for y in range(h):
        at, x = rows[y], 0
        while at < len(d) and x < w:
            c = d[at]
            at += 1
            if c < 128:
                for _ in range(c + 1):
                    v = struct.unpack('>H', d[at:at + 2])[0]
                    at += 2
                    if x < w:
                        pix[x, y] = ((v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)
                    x += 1
            else:
                v = struct.unpack('>H', d[at:at + 2])[0]
                at += 2
                for _ in range(c - 127):
                    if x < w:
                        pix[x, y] = ((v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)
                    x += 1
    return im, n


def fit(im, box):
    w, h = im.size
    s = min(box[0] / w, box[1] / h, 1.0)
    if s < 1:
        from PIL import Image
        im = im.resize((max(1, round(w * s)), max(1, round(h * s))), Image.LANCZOS)
    return im


def file_name(src, d, ext):
    base = re.sub(r'[^A-Z0-9_]', '', os.path.splitext(os.path.basename(src))[0].upper().replace(' ', '_'))[:8] or 'FILE'
    name, k = base + ext, 1
    while os.path.exists(os.path.join(d, name)):
        s = str(k)
        name = base[:8 - len(s)] + s + ext
        k += 1
    return name


def read_index(d):
    p = os.path.join(d, 'INDEX.TXT')
    if not os.path.exists(p):
        return ['CUDB %d' % VERSION]
    return open(p, encoding='utf-8').read().splitlines()


def add(d, typ, src, title=None, name=None):
    from PIL import Image
    if typ not in TYPES:
        raise ValueError('TYPE is one of ' + ', '.join(TYPES))
    os.makedirs(d, exist_ok=True)
    lines = read_index(d)
    if sum(1 for l in lines[1:] if l and not l.startswith('#')) >= MAX_ENTRIES:
        raise ValueError('the index has %d entries already' % MAX_ENTRIES)
    ext = TYPES[typ][0]
    if typ in ('note', 'sheet') and src.lower().endswith('.md'):
        ext = '.MD'
    name = name or file_name(src, d, ext)
    if not re.fullmatch(r'[A-Z0-9_]{1,8}\.[A-Z0-9]{1,3}', name) or os.path.splitext(name)[1] not in TYPES[typ]:
        raise ValueError('file name %r: 1-8 of A-Z 0-9 _, then %s' % (name, ' or '.join(TYPES[typ])))
    out = os.path.join(d, name)
    if typ in ('note', 'sheet', 'table'):
        raw = open(src, 'rb').read()
        text = raw.decode('utf-8', errors='replace').replace('\r\n', '\n')
        limit = CSV_MAX if typ == 'table' else NOTE_MAX
        data = text.encode('utf-8')
        if len(data) > limit:
            print('warning: %s is over %d bytes; the calculator shows the first part' % (src, limit), file=sys.stderr)
        open(out, 'wb').write(data)
    elif typ == 'image':
        im = Image.open(src).convert('RGB')
        big = fit(im, (SCREEN[0] * 3, SCREEN[1] * 3))
        open(out, 'wb').write(make_cui([big]))
    else:
        tmp = tempfile.mkdtemp(prefix='cudb')
        try:
            subprocess.run(['pdftoppm', '-r', '72', '-scale-to-x', '768', '-scale-to-y', '-1', '-png', src,
                            os.path.join(tmp, 'p')], check=True)
            pages = [Image.open(os.path.join(tmp, f)) for f in sorted(os.listdir(tmp))][:PAGES]
            pages = [p.convert('RGB') for p in pages]
            open(out, 'wb').write(make_cui(pages))
        finally:
            shutil.rmtree(tmp)
    title = (title or os.path.splitext(os.path.basename(src))[0]).replace('\t', ' ').strip()[:TITLE_MAX]
    lines.append('%s\t%s\t%s' % (typ, name, title))
    open(os.path.join(d, 'INDEX.TXT'), 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
    return name


def check(d):
    bad = []
    lines = read_index(d)
    if not lines or lines[0].strip() != 'CUDB %d' % VERSION:
        return ['INDEX.TXT: first line is not "CUDB %d"' % VERSION]
    if os.path.getsize(os.path.join(d, 'INDEX.TXT')) > INDEX_MAX:
        bad.append('INDEX.TXT over 32 KB')
    n = 0
    for k, l in enumerate(lines[1:], 2):
        if not l or l.startswith('#'):
            continue
        f = l.split('\t', 2)
        if len(f) != 3:
            bad.append('line %d: not TYPE<TAB>FILE<TAB>TITLE' % k)
            continue
        n += 1
        typ, name, title = f
        if not re.fullmatch(r'[A-Z0-9_]{1,8}\.[A-Z0-9]{1,3}', name):
            bad.append('line %d: file name %r' % (k, name))
        if typ in TYPES and os.path.splitext(name)[1] not in TYPES[typ]:
            bad.append('line %d: %s needs %s' % (k, typ, '/'.join(TYPES[typ])))
        if not 1 <= len(title.strip()) <= TITLE_MAX:
            bad.append('line %d: title of %d characters' % (k, len(title.strip())))
        p = os.path.join(d, name)
        if not os.path.exists(p):
            bad.append('line %d: %s missing' % (k, name))
        elif name.endswith('.CUI'):
            b = open(p, 'rb').read()
            if b[:4] != b'CUIM' or b[4] != VERSION:
                bad.append('%s: not a version %d picture' % (name, VERSION))
    if n > MAX_ENTRIES:
        bad.append('%d entries (the calculator reads %d)' % (n, MAX_ENTRIES))
    return bad


def main(a):
    if len(a) >= 4 and a[0] == 'add':
        opts = {'--title': None, '--name': None}
        rest = a[4:]
        while rest:
            opts[rest[0]] = rest[1]
            rest = rest[2:]
        print(add(a[1], a[2], a[3], opts['--title'], opts['--name']))
    elif len(a) == 2 and a[0] == 'check':
        bad = check(a[1])
        print('\n'.join(bad) or 'ok')
        sys.exit(1 if bad else 0)
    elif len(a) >= 3 and a[0] == 'cui':
        from PIL import Image
        open(a[1], 'wb').write(make_cui([Image.open(p) for p in a[2:]]))
    elif len(a) == 4 and a[0] == 'decode':
        im, _ = decode_page(open(a[1], 'rb').read(), int(a[2]))
        im.save(a[3])
    else:
        print(__doc__)
        sys.exit(2)


if __name__ == '__main__':
    main(sys.argv[1:])
