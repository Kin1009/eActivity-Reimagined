#!/usr/bin/env python3
"""Every English text CG100+ can draw that the OS has no words for (V200LANG): what a translator still has to do.

    langlist.py                       writes langlist.txt: kind, room, width in English, where, the text
    langlist.py --new                 only prints what is not in langlist.txt yet (tests/v200langtest.py runs this)
    langlist.py --words words.tsv     writes src/lang_own.inc from a table in UTF-8: a line is the English text and its
                                      French, Spanish, Portuguese, Italian and Dutch, with tabs between; \\n: a new line

The texts come from the source: every string that has words in it, but for those of calls that draw nothing (strcmp,
getenv, file names, the crash log). A format's numbers and names are %d and %s, as lang_own.c matches them. The OS's own
texts are left out: they are read from the OS image (CG100_OS=, as the tests), and nothing of it is written anywhere;
without one the list has them too, and says so.
room: the pixels there are (menu font; a line of the maths font holds 19 characters), "wraps": as long as needed."""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '../src')
LIST = os.path.join(HERE, 'langlist.txt')
OS_IMG = os.environ.get('CG100_OS', os.path.expanduser('~/dev/cg100/os-images/os-2.20.bin'))
EN_PACK = 0x19CAF8              # OS 02.20's English texts (src/lang.c)

# generated files, other machines' tables, and the language's own
SKIP = re.compile(r'(packed_assets|sheets_packed|offhook_bin|probsim_anim_data|coldstr|db_assets|conic_art|fin_art|cudb_img|'
                  r'lang|lang_own|inflate|rawpack|elog|tlog|rigcfg|giac_fb|py_run|py_text|art)\.c$')
SILENT = {'strcmp', 'strncmp', 'strstr', 'strchr', 'strrchr', 'strspn', 'strcspn', 'memcmp', 'strcasecmp', 'getenv', 'ELOG', 'elog',
          'fopen', 'file_size', 'file_read', 'file_write', 'fprintf', 'printf', 'section', '__attribute__', '__asm__', 'asm', 'COST',
          'starts', 'is_word', 'cg_file_read', 'cg_file_write', 'cg_file_size', 'syntax_at', 'has', 'eat', 'eats', 'word_is'}
TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[A-Za-z_]\w*|\n|[^\s]', re.S)
ESC = {'n': '\n', 't': '\t', '\\': '\\', '"': '"', "'": "'", '0': '\0', 'r': '\r'}


def c_text(lit):
    """a C literal's characters (latin-1: Casio's codes as they are)"""
    out, i, s = [], 0, lit[1:-1]
    while i < len(s):
        if s[i] != '\\':
            out.append(s[i]); i += 1; continue
        m = re.match(r'\\x([0-9a-fA-F]+)', s[i:]) or re.match(r'\\([0-7]{1,3})', s[i:])
        if m:
            out.append(chr(int(m[1], 16 if m[0][1] == 'x' else 8) & 255)); i += len(m[0])
        elif s[i + 1] == '\n':
            i += 2
        else:
            out.append(ESC.get(s[i + 1], s[i + 1])); i += 2
    return ''.join(out)


def literals(path):
    """(line, text, calls it is in from the innermost out, the tokens just before) of each string; neighbours joined"""
    src = open(path, encoding='latin-1').read()
    src = re.sub(r'#define EDX\(E\)(.*\\\n)+.*', lambda m: '\n' * m[0].count('\n'), src)       # words to search by, never drawn
    line, stack, prev, found, last, pre = 1, [], '', [], None, False
    for m in TOKEN.finditer(src):
        t = m[0]
        at, line = line, line + t.count('\n')
        if t == '\n':
            pre = False
            continue
        if t[:2] in ('//', '/*'):
            continue
        if t == '#' and not src[src.rfind('\n', 0, m.start()) + 1:m.start()].strip():
            pre = not re.match(r'#\s*define', src[m.start():m.start() + 20])       # a #define's text counts
            continue
        if pre:
            continue
        if t[0] == '"':
            if last is not None:
                last[1] += c_text(t)
            else:
                last = [at, c_text(t), [c for c in reversed(stack) if c], prev]
                found.append(last)
            continue
        if not (last is not None and re.match(r'[A-Z_]\w*$', t) and t not in ('NULL',)):
            last = None
        if t in '([{':
            stack.append(prev if t == '(' and re.match(r'[A-Za-z_]', prev) else '')
        elif t in ')]}' and stack:
            stack.pop()
        prev = t
    return found


WORD = re.compile(r'[A-Za-z]{3,}')


def wanted(text, calls):
    """is it something to read"""
    if any(c in SILENT for c in calls[:2]):
        return False
    t = re.sub(r'\x1d(\d+)?\x1d', '', text)
    if not WORD.search(t) or re.search(r'\.(G3A|g3a|py|PY|CFG|VAR|TXT|CSV|csv|bin|png|BMP|LOG|USR|DAT|g3\w)\b|\\\\|/tmp|SIM_|0x', t):
        return False
    if re.fullmatch(r'[a-z0-9_.%]+', t) or re.fullmatch(r'\S*\(\S*\)?', t):      # a name in code; a command: sin(, Int(
        return False
    if re.search(r'[\x00-\x05\x0e-\x1a\x7f]', t) and not re.search(r'[A-Za-z]{4,} [A-Za-z]', t):      # maths
        return False
    return bool(re.search(r'[A-Z]?[a-z]{2,}', t))


def pattern(text):
    """a format as lang_own.c's pattern"""
    t = re.sub(r'%%', '%', re.sub(r'%[-+ 0#]*\d*(?:\.\d+)?(?:l|ll|h|z)?([a-zA-Z])', lambda m: '%d' if m[1] in 'diu' else '%s', text))
    return re.sub(r'(%s)+', '%s', t)


def kind(text, calls, before, after):
    """(what it is, the room it has)"""
    inner = calls[0] if calls else ''
    if inner.startswith('popup_message') or inner in ('message', 'said', 'eq_error'):
        return 'message', 'wraps'
    if re.fullmatch(r'[a-z0-9 +/|-]+', text) and text.count(' ') >= 1 and inner in ('', 'T', 'Q') and before == ',':
        return 'search words', '-'
    if inner in ('popup_choose', 'popup_list', 'popup_menu', 'sys_list', 'popup_draw', 'popup_draw_top'):
        return 'popup title', '300'
    if inner in ('title', 'os_title'):
        return 'page title', '19 characters'
    if inner in ('ev_fail', 'syntax', 'fail', 'cas_fail'):
        return 'reason', 'wraps'
    if inner in ('gt_status_prompt', 'db_status'):
        return 'status bar', '339'
    if 'OSF_MATH' in after:
        return 'line, maths font', '19 characters'
    if 'OSF_SMALL' in after or 'OSF_NARROW' in after:
        return 'small print', '-'
    if inner.startswith('cas_work') or inner in ('add_wrapped', 'add_text', 'say', 'say_kind', 'w_say', 'line', 'note'):
        return 'Working', 'wraps'
    if inner in ('add', 'head', 'push', 'row') or len(text) > 60:
        return 'help', 'wraps'
    return 'row', '250'


def casio_english():
    """the OS's English texts, NULL-free; None: no image"""
    try:
        d = open(OS_IMG, 'rb').read()
    except OSError:
        return None
    if d[EN_PACK:EN_PACK + 5] != b'LY755':
        return None
    n = struct.unpack('>H', d[EN_PACK + 12:EN_PACK + 14])[0]
    base = EN_PACK + 20 + 4 * n
    out = set()
    for i in range(n):
        o = struct.unpack('>I', d[EN_PACK + 16 + 4 * i:EN_PACK + 20 + 4 * i])[0]
        if o != 0xffffffff:
            out.add(d[base + o:d.index(b'\0', base + o)].decode('latin-1').rstrip())
    return out


def widths():
    """the menu font's letters' widths, from the image; None without it"""
    try:
        d = open(OS_IMG, 'rb').read()
    except OSError:
        return None
    return [struct.unpack('>H', d[0x4b6040 + 4 * c + 2:0x4b6040 + 4 * c + 4])[0] for c in range(128)]


def composed(t, casio):
    """lang.c's composed(): the pieces of "Label:value", "Topic  App" are the OS's own"""
    if t.rstrip(': ') in casio:
        return True
    parts = re.split(r'\s*:\s*|  +| > ', t.strip())
    return len(parts) > 1 and all(not p or p in casio for p in parts)


def collect():
    casio, wide = casio_english(), widths()
    out = {}
    for f in sorted(os.listdir(SRC)):
        if not f.endswith(('.c', '_stats.h')) or SKIP.search(f):     # (x_solve_stats.h, x_eqx_stats.h: parts of .c files)
            continue
        path = os.path.join(SRC, f)
        lines = open(path, encoding='latin-1').read().split('\n')
        for line, text, calls, before in literals(path):
            pieces = [text]
            if text.count('\n') >= 1 and max(map(len, text.split('\n'))) < 26 and 'popup_message' not in ''.join(calls[:1]):
                pieces = text.split('\n')           # a setting's choices
            elif text.count('|') and f in ('x_eqx.c', 'x_eqx_stats.h', 'x_basen.c', 'x_solve.c'):
                pieces = text.split('|')            # a form's choices
            for p in pieces:
                if not wanted(p, calls):
                    continue
                p = pattern(re.sub(r'\x1d(\d+)?\x1d', '', p)) if re.search(r'printf|status_text|cat', ''.join(calls[:1])) or '%' in p else p
                p = re.sub(r'\x1d(\d+)?\x1d', '', p)
                if p[:1] == '=' and f == 'settings.c':       # an option's short name ("Normal=Norm"), cut off by LANG_ID
                    p = p[1:]
                if casio and (p.rstrip() in casio or composed(p, casio)):
                    continue
                k, room = kind(p, calls, before, ' '.join(lines[line - 1:line + 1])[:240])
                if k == 'search words' or re.fullmatch(r'[a-z0-9 ]+', p) and ' ' in p and f in ('homesearch.c', 'settings.c'):
                    k, room = 'search words', '-'
                w = sum(wide[ord(c)] if ord(c) < 128 else 10 for c in p) if wide else 0
                out.setdefault(p, [k, room, w, []])[3].append('%s:%d' % (f, line))
    return casio is not None, out


def shown(p):
    return re.sub(r'[^\x20-\x7e]', lambda m: '\\n' if m[0] == '\n' else '\\x%02x' % ord(m[0]), p.replace('\\', '\\\\'))


# UTF-8 to Casio's codes: E5 the capitals' page, E6 the small letters'
ACCENTS = ' ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏ ÑÒÓÔÕÖØÙÚÛÜ'


def casio_code(s):
    out = []
    for c in s:
        if ord(c) < 128:
            out.append(ord(c))
        elif c.upper() in ACCENTS and c != ' ':
            out += [0xE5 if c.isupper() else 0xE6, ACCENTS.index(c.upper())]
        elif c in 'ßÿœ¿¡':
            out += {'ß': [0xE6, 0x1F], 'ÿ': [0xE6, 0x20], 'œ': [0xE6, 0x25], '¿': [0xE5, 0x91], '¡': [0xE5, 0x90]}[c]
        elif c in '’‘':
            out.append(ord("'"))
        elif c == '…':
            out += [0xE5, 0x94]
        else:
            sys.exit('no Casio code for %r in %r' % (c, s))
    return bytes(out)


def c_literal(b):
    """bytes as a C string: a hex escape followed by a hex digit ends its literal"""
    out, after = '"', False
    for c in b:
        ch = chr(c)
        if c < 32 or c > 126:
            out += '\\n' if c == 10 else '\\x%02x' % c
            after = c != 10
            continue
        if after and ch in '0123456789abcdefABCDEF':
            out += '" "'
        out += '\\' + ch if ch in '"\\' else ch
        after = False
    return out + '"'


def uncode(s):
    """the list's escapes, back to bytes: \\n, \\xNN"""
    return re.sub(rb'\\(n|\\|x[0-9a-f]{2})', lambda m: {b'n': b'\n', b'\\': b'\\'}.get(m[1]) or bytes([int(m[1][1:], 16)]), s)


def words(path):
    rows = {}
    for i, line in enumerate(open(path, encoding='utf-8')):
        line = line.rstrip('\n')
        if not line or line[0] == '#':
            continue
        p = line.split('\t')
        if len(p) != 6:
            sys.exit('%s:%d: %d columns, not 6' % (path, i + 1, len(p)))
        en, tr = p[0], p[1:]
        holes = re.findall(r'%[ds]', en)
        for t in tr:
            if t and re.findall(r'%[ds]', t) != holes:
                sys.exit('%s:%d: the %%d and %%s are not those of the English: %r' % (path, i + 1, t))
        key = uncode(casio_code(en))
        if key in rows:
            sys.exit('%s:%d: twice: %r' % (path, i + 1, en))
        rows[key] = [uncode(casio_code(t)) if t else None for t in tr]
    with open(os.path.join(SRC, 'lang_own.inc'), 'w') as f:
        for k in sorted(rows):
            f.write('    { %s, { %s } },\n' % (c_literal(k), ', '.join(c_literal(t) if t else 'NULL' for t in rows[k])))
    print('%d texts written to src/lang_own.inc' % len(rows))


def main():
    if '--words' in sys.argv:
        return words(sys.argv[sys.argv.index('--words') + 1])
    have_os, texts = collect()
    if '--new' in sys.argv:
        old = set()
        if os.path.exists(LIST):
            old = {l.rstrip('\n').split('\t')[4] for l in open(LIST) if l.count('\t') >= 4 and l[0] != '#'}
        new = [p for p in texts if shown(p) not in old]
        for p in new:
            k, room, w, at = texts[p]
            print('NEW\t%s\t%s\t%s\t%s' % (k, room, at[0], shown(p)))
        print('%d texts without a translation of the OS, %d of them not in langlist.txt yet%s'
              % (len(texts), len(new), '' if have_os else ' (no OS image: the OS\'s own texts are among them)'))
        return
    if not have_os:
        sys.exit('no OS image (CG100_OS=...): the OS\'s own texts could not be left out')
    order = sorted(texts, key=lambda p: (texts[p][0], texts[p][3][0].split(':')[0], int(texts[p][3][0].split(':')[1])))
    with open(LIST, 'w') as f:
        f.write('# Texts of CG100+ the OS has no words for (tools/langlist.py): what, room in pixels, width in English, where, the text\n')
        for p in order:
            k, room, w, at = texts[p]
            f.write('%s\t%s\t%d\t%s\t%s\n' % (k, room, w, ' '.join(at[:3]) + (' +%d' % (len(at) - 3) if len(at) > 3 else ''), shown(p)))
    print('%d texts written to tools/langlist.txt' % len(order))


if __name__ == '__main__':
    main()
