#!/usr/bin/env python3
"""V200LANGTEXT: CG100+'s own texts in the other languages: lang/fr.tsv ... to the files the calculator reads.
    langpack.py OUTDIR            writes CGLANGFR.CGP, CGLANGES.CGP, CGLANGPT.CGP, CGLANGIT.CGP, CGLANGNL.CGP, CGLANGVI.CGP
    langpack.py --check           the texts of the sources that have no translation (tools/langlist.py); exit 1 if there are any
    langpack.py --allow           ... they stay as they are: into lang/same.txt (maths, names, British exam content)
lang/xx.tsv, UTF-8: a line is the English text, a tab, its translation. Casio's signs are written as people know them (SIGNS):
× ÷ √ π θ ² ₁ °; ① to ⑤ and ⑥0 are the marks of a fraction, a power, a value (cas.h). \n is a new line.
%d a number, %s anything: the same ones as in the English, in its order, or by their number: %2 ... %1. %r: a %s that is never
translated itself (a file's name).

The file: a part file's header and row (docs/PARTS-FORMAT.md; mark CGLANG_1), then from byte 128, big-endian:
    sum of all that follows, language, exact texts, patterns, of these without an end or a beginning to know them by, blocks;
    which lengths (3 to 40) the patterns' beginnings have, two words, and their ends, two words; zeros up to 64;
    the exact texts' hashes in order; their places; the patterns' hashes; their places; their pairs
    of letters, two words each; the blocks' places in the file; the blocks.
A place is block << 13 | byte. A block is 4 KB of texts, packed as the parts are (lib/host/lzpack.c). lang_own.c reads it."""
import os, re, struct, subprocess, sys, tempfile, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, HERE + '/../../lib/host')
import vichars
LANG = os.path.join(HERE, '../lang')
CODES = ['en', 'fr', 'es', 'pt', 'it', 'nl', 'vi']                  # the OS's own numbers, then ours (vi)
NAMES = ['', 'Français', 'Español', 'Português', 'Italiano', 'Nederlands', 'Tiếng Việt']
BLOCK, LONGEST = 4096, 40

SIGNS = {'×': 'a9', '÷': 'b9', 'ₙ': 'e5de', '√': '86', 'π': 'e64f', 'θ': 'e647', 'μ': 'e64b', 'σ': 'e651', 'λ': 'e64a', 'α': 'e640', 'β': 'e641', 'γ': 'e642',
         'δ': 'e643', 'ρ': 'e650', 'φ': 'e655', 'χ': 'e656', 'ω': 'e658', 'ψ': 'e657', 'Σ': 'e551', 'Δ': 'e543', 'Ω': 'e558', '−': '87', '°': '9c',
         '≤': '10', '≥': '12', '≠': '11', '∫': 'e6bb', '∩': 'e6c4', '∪': 'e6c3', '→': 'e691', '∞': 'e69e', '≈': 'e6b1',
         '¹': 'e5c1', '²': 'e5c2', '³': 'e5c3', '⁴': 'e5c4', '⁵': 'e5c5', '⁶': 'e5c6', '⁷': 'e5c7', '⁸': 'e5c8', '⁹': 'e5c9', '⁰': 'e5c0', '⁻': 'e5cc',
         '⁺': 'e5cb', '₀': 'e5d0', '₁': 'e5d1', '₂': 'e5d2', '₃': 'e5d3', '₄': 'e5d4', '①': '01', '②': '02', '③': '03', '④': '04', '⑤': '05', '⑥': '06'}
BACK = {bytes.fromhex(v): k for k, v in SIGNS.items()}


def readable(b):
    """Casio's bytes as a line of lang/xx.tsv"""
    from langlist import ACCENTS
    out, i = [], 0
    while i < len(b):
        two = b[i:i + 2] if b[i] in (0xe5, 0xe6, 0xe7, 0x7f) and i + 1 < len(b) else b[i:i + 1]
        i += len(two)
        c = two[0]
        if two in BACK: out.append(BACK[two])
        elif len(two) == 2 and c in (0xe5, 0xe6) and 0 < two[1] < len(ACCENTS) and ACCENTS[two[1]] != ' ':
            out.append(ACCENTS[two[1]] if c == 0xe5 else ACCENTS[two[1]].lower())
        elif len(two) == 1 and c == vichars.LEAD and i < len(b):
            out.append(vichars.letters()[b[i] - 0x80][0]); i += 1
        elif len(two) == 1 and 32 <= c < 127: out.append('\\\\' if c == 92 else chr(c))
        elif c == 10: out.append('\\n')
        elif c == 9: out.append('\\t')
        else: out.append(''.join('\\x%02x' % x for x in two))
    return ''.join(out)


def casio(s, where=''):
    """the other way"""
    from langlist import casio_code
    out, i = b'', 0
    while i < len(s):
        c = s[i]
        if c == '\\':
            n = s[i + 1]
            if n == 'x': out += bytes([int(s[i + 2:i + 4], 16)]); i += 4; continue
            out += {'n': b'\n', 't': b'\t', '\\': b'\\'}[n]; i += 2; continue
        if c in SIGNS: out += bytes.fromhex(SIGNS[c])
        elif c in '«»': out += b'"'
        elif c in '–—': out += b'-'
        else:
            try: out += casio_code(c)
            except SystemExit as e: sys.exit('%s: %s' % (where, e))
        i += 1
    return out


HOLE = re.compile(rb'%[ds]')


def bare(b):
    """without the signs at its end: lang_own.c puts back those of the text drawn (six at most)"""
    k = b.rstrip(b' :.,=')
    return b if len(k) < 3 or len(b) - len(k) > 6 else k


def table(lang):
    """[(English, translation)] as bytes"""
    rows, seen = [], {}
    p = os.path.join(LANG, lang + '.tsv')
    if not os.path.exists(p): return rows
    for i, l in enumerate(open(p, encoding='utf-8')):
        l = l.rstrip('\n')
        if not l or l[0] == '\x23' and '\t' not in l: continue
        c = l.split('\t')
        if len(c) != 2: sys.exit('%s.tsv:%d: %d columns, not 2' % (lang, i + 1, len(c)))
        en, tr = (casio(x, '%s.tsv:%d' % (lang, i + 1)) for x in c)
        if not HOLE.search(en):
            k = bare(en)
            end = en[len(k):]
            en, tr = k, bare(tr) if b'.' in end or not tr.endswith(b'.') else tr       # ("Snelheid, dichth." keeps its own full stop)
        if en in seen: sys.exit('%s.tsv:%d: the line %d again' % (lang, i + 1, seen[en]))
        seen[en] = i + 1
        rows.append((en, tr))
    return rows


def holes_wrong(en, tr):
    """'' or what is wrong with tr's numbers"""
    a = HOLE.findall(en)
    b = re.findall(rb'%[dsr]|%[1-8]', tr) if a else []
    if not a: return ''
    if any(re.fullmatch(rb'%\d', x) for x in b):
        # (a plural's "s", "value%s", may be left out)
        need = {b'%%%d' % (i + 1) for i, m in enumerate(HOLE.finditer(en)) if not re.search(rb'[a-z]$', en[:m.start()])}
        if any(not re.fullmatch(rb'%\d', x) for x in b) or need - set(b) or max(int(x[1:]) for x in b) > len(a): return 'its numbers (%%1 ...) are not 1 to %d' % len(a)
    elif [x.replace(b'r', b's') for x in b] != a: return 'its %d and %s are not the English one\'s'
    return ''


def h32(b, h=2166136261):
    for c in b: h = (h ^ c) * 16777619 & 0xffffffff
    return h


def pairs(en):
    """which pairs of letters a pattern's own words have, 64 bits (lang_own.c, pairs_of)"""
    m = 0
    for w in HOLE.split(en):
        for a, b in zip(w, w[1:]): m |= 1 << (a * 31 + b & 63)
    return m & 0xffffffff, m >> 32


_packer = None
def pack_block(raw):
    global _packer
    if not _packer:
        _packer = tempfile.mkdtemp(prefix='langpack-')
        subprocess.check_call(['gcc', '-O2', '-w', '-o', _packer + '/lzpack', HERE + '/../../lib/host/lzpack.c'])
    open(_packer + '/in', 'wb').write(raw)
    subprocess.check_call([_packer + '/lzpack', _packer + '/in', _packer + '/out'])
    return open(_packer + '/out', 'rb').read()


def search_words(lang):
    """lang/words.tsv: what the search looks for where a word of the language is typed: a text for each first letter (lang_search)"""
    k, by = CODES.index(lang), {}
    for l in open(os.path.join(LANG, 'words.tsv'), encoding='utf-8'):
        c = l.rstrip('\n').split('\t')
        if l[0] == '\x23' or len(c) < 6: continue
        for w in c[k].split() if k < len(c) else []:       # (vi has none yet: its own names are found without their marks)
            d = by.setdefault(w[0], {}).setdefault(w, [])
            d += [e for e in c[0].split() if e not in d]
    return [(b'\x1e' + a.encode(), '|'.join('%s=%s' % (w, ' '.join(e)) for w, e in sorted(d.items())).encode()) for a, d in sorted(by.items())]


def build(lang):
    rows = table(lang)
    # lang/first.txt: the names that a search asks for at every letter typed lie side by side, in a few blocks. A name that is not in it
    # only takes longer (tests/v200langtexttest.py measures a letter)
    f = os.path.join(LANG, 'first.txt')
    first = {bare(casio(l.rstrip('\n'))) for l in open(f, encoding='utf-8')} if os.path.exists(f) else set()
    rows.sort(key=lambda r: r[0] not in first)
    rows += search_words(lang)
    blocks, cur, exact, pats, masks = [], b'', [], [], {}
    for en, tr in rows:
        wrong = holes_wrong(en, tr)
        if wrong: sys.exit('%s.tsv: %s: %r' % (lang, wrong, readable(en)))
        pat = bool(HOLE.search(en))
        rec = (en + b'\0' if pat else b'') + tr + b'\0'
        if len(cur) + len(rec) > BLOCK: blocks.append(cur); cur = b''
        loc = len(blocks) << 13 | len(cur)
        cur += rec
        if not pat: exact.append((h32(en), loc)); continue
        a, z = HOLE.search(en).start(), len(en) - [m.end() for m in HOLE.finditer(en)][-1]
        lit = len(HOLE.sub(b'', en))
        if a >= 3: pats.append((0, h32(en[:min(a, LONGEST)]), -lit, loc, min(a, LONGEST)))
        elif z >= 3: pats.append((0, h32(en[::-1][:min(z, LONGEST)], 0x9E3779B9), -lit, loc, -min(z, LONGEST)))
        else: pats.append((1, 0, -lit, loc, 0))
        masks[loc] = pairs(en)
    if cur: blocks.append(cur)
    exact.sort(); pats.sort()
    if len({h for h, _ in exact}) != len(exact): sys.exit('%s: two texts with one hash' % lang)
    lens = [0] * 4
    for *_, l in pats:
        if l: lens[(2 if l < 0 else 0) + (abs(l) >> 5)] |= 1 << (abs(l) & 31)
    packed = [pack_block(b) for b in blocks]
    n = len(exact)
    body = struct.pack('>%dI' % n, *[h for h, _ in exact]) + struct.pack('>%dI' % n, *[l for _, l in exact])
    body += struct.pack('>%dI' % len(pats), *[p[1] for p in pats]) + struct.pack('>%dI' % len(pats), *[p[3] for p in pats])
    body += b''.join(struct.pack('>2I', *masks[p[3]]) for p in pats)
    at = 128 + 64 + len(body) + 4 * (len(blocks) + 1)
    places = [at]
    for p in packed: places.append(places[-1] + len(p))
    body += struct.pack('>%dI' % len(places), *places) + b''.join(packed)
    body += b'\0' * (-len(body) % 4)
    head = struct.pack('>5I', CODES.index(lang), n, len(pats), sum(p[0] for p in pats), len(blocks)) + struct.pack('>4I', *lens)
    data = head.ljust(60, b'\0') + body
    s = 0x43472B
    for w in struct.unpack('>%dI' % (len(data) // 4), data): s = ((s << 1 | s >> 31) + w) & 0xffffffff
    data = struct.pack('>I', s) + data
    import json
    info = json.load(open(HERE + '/../parts-info.json'))['in_place'][name(lang)]
    crc = zlib.crc32(data)
    f = b'CGPARTS\x01' + struct.pack('>II', 128 + len(data), 128) + b'CGLANG_1' + info['version'].encode()[:7].ljust(8, b'\0')
    f += info['title'].encode()[:31].ljust(32, b'\0') + struct.pack('>HHI', 1, 0, crc) + b'\0' * 20
    row = b'lang'.ljust(12, b'\0') + struct.pack('>5I', 128, len(data), len(data), crc, 2)
    return f + struct.pack('>I', zlib.crc32(f + b'\0' * 4 + row)) + row + data, n, len(pats), sum(map(len, blocks))


def name(lang): return '.CGLANG%s.CGP' % lang.upper()


def check(allow=False):
    """every text of the sources has a translation, or its line in lang/same.txt; allow: those that have none get one"""
    import langlist
    have_os, texts = langlist.collect()
    if not have_os: print("no OS image: the OS's own texts are not known, so nothing can be said"); return 0
    have = {e for lang in CODES[1:6] for e, _ in table(lang)}      # (vi.tsv has the interface only: what is in it alone is still missing)
    p = LANG + '/same.txt'
    same = {l.rstrip('\n') for l in open(p, encoding='utf-8')} if os.path.exists(p) else set()
    want = {}
    for t, (kind, _, _, at) in texts.items():
        if all(re.match(r'(doc|cw)_|doc\.', x) for x in at): continue       # V200CAS: CAS (Experimental) and its documents are in English only for now
        b = t.encode('latin-1')
        b = b if HOLE.search(b) else bare(b)
        if kind != 'search words' and b not in have and readable(b) not in same: want.setdefault(readable(b), at[0])
    if allow:
        with open(p, 'w', encoding='utf-8') as f: f.write(''.join(l + '\n' for l in sorted(same | set(want))))
        print('%d more in lang/same.txt' % len(want))
        return 0
    for t, at in list(want.items())[:20 if "--all" not in sys.argv else None]: print('no translation: %s: %s' % (at, t))
    print('%d texts without a translation%s' % (len(want), ' (a line in lang/fr.tsv, es, pt, it, nl; the same in all of them: in lang/same.txt)' if want else ''))
    return len(want)


def main():
    if '--check' in sys.argv or '--allow' in sys.argv: sys.exit(1 if check('--allow' in sys.argv) else 0)
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(len(CODES) - 1) as ex:
        for lang, (f, n, p, raw) in zip(CODES[1:], ex.map(build, CODES[1:])):
            with open(os.path.join(out, name(lang) + '.new'), 'wb') as o: o.write(f)
            os.replace(os.path.join(out, name(lang) + '.new'), os.path.join(out, name(lang)))
            print('%s: %d bytes: %d texts and %d patterns, %d bytes unpacked' % (name(lang), len(f), n, p, raw))


if __name__ == '__main__':
    main()
