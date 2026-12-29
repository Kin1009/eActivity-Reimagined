#!/usr/bin/env python3
"""Every English text CG100+ can draw that the OS has no words for (V200LANG): what a translation is needed for.

    langlist.py          prints them all: kind, room, width in English, where, the text
    langpack.py --check  those that have no translation yet (tests/v200langtexttest.py runs it)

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
sys.path.insert(0, HERE)
import vichars
SRC = os.path.join(HERE, '../src')
OS_IMG = os.environ.get('CG100_OS', os.path.expanduser('~/dev/cg100/os-images/os-2.20.bin'))
EN_PACK = 0x19CAF8              # OS 02.20's English texts (src/lang.c)

# generated files, other machines' tables, and the language's own (cs_cpp.c: its pages have their own Vietnamese and are English elsewhere)
SKIP = re.compile(r'(packed_assets|sheets_packed|offhook_bin|probsim_anim_data|cs_cpp|coldstr|db_assets|conic_art|fin_art|cudb_img|'
                  r'lang|lang_own|inflate|rawpack|elog|tlog|rigcfg|giac_fb|py_run|py_text|art)\.c$')
SILENT = {'strcmp', 'strncmp', 'strstr', 'strchr', 'strrchr', 'strspn', 'strcspn', 'memcmp', 'strcasecmp', 'getenv', 'ELOG', 'elog',
          'fopen', 'file_size', 'file_read', 'file_write', 'fprintf', 'printf', 'section', '__attribute__', '__asm__', 'asm', 'COST', 'cg_screen_stop',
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


MACRO = re.compile(r'^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)[ \t]+((?:"(?:\\.|[^"\\])*"|[A-Z_]\w*|[ \t])+)(?:[ \t]*/\*.*)?$', re.M)
_macros = None


def macros():
    """{name: the literals it stands for} of every #define that is only strings (S_X: a times sign): between two literals its text counts"""
    global _macros
    if _macros is None:
        raw = {}
        for f in sorted(os.listdir(SRC)):
            if f.endswith(('.c', '.h', '.inc')) and not SKIP.search(f):
                for m in MACRO.finditer(around(open(os.path.join(SRC, f), encoding='latin-1').read())):
                    if '"' in m[2] or re.match(r'S_[A-Z]+\s*$', m[2]): raw[(f, m[1])] = m[2]; raw.setdefault(m[1], m[2])
        _macros = raw
    return _macros


_near = {}


def near(f):
    """the files whose #defines count in f, the nearest first: its own, what it includes, what includes it (a part of a .c file)"""
    if not _near:
        inc = {g: re.findall(r'^#[ \t]*include[ \t]+"([^"]+)"', open(os.path.join(SRC, g), encoding='latin-1').read(), re.M)
               for g in os.listdir(SRC) if g.endswith(('.c', '.h', '.inc'))}
        for g in inc:
            order, todo = [], [g]
            while todo:
                h = todo.pop(0)
                if h not in inc or h in order: continue
                order.append(h)
                todo += inc[h] + ([p for p in sorted(inc) if h in inc[p]] if h == g and not h.endswith('.c') or h.endswith('.inc') else [])
            _near[g] = order
    return _near.get(f, [f])


def macro(f, name, deep=0):
    t = next((macros()[g, name] for g in near(f) if (g, name) in macros()), None) or macros().get(name)
    if t is None or deep > 4: return None
    return ''.join(c_text(p) if p[0] == '"' else macro(f, p, deep + 1) or '' for p in re.findall(r'"(?:\\.|[^"\\])*"|\w+', t))


# a fraction, a power, a root round strings: FRA("1", "2") in a sentence is its text (x_fbase.h, sci.h)
ARG = r'[ \t]*((?:"(?:\\.|[^"\\])*"|[^(),"\n])*)'
AROUND = {'FRA': r'"\\x01" \1 "\\x02" \2 "\\x03"', 'SFRAC': r'"\\1" \1 "\\2" \2 "\\2"', 'SPOW': r'\1 "\\4" \2 "\\2"', 'SUP': r'"\\x04" \1 "\\x03"', 'RT': r'"\\x05" \1 "\\x03"'}


def around(src):
    for _ in range(4):
        old = src
        for n, to in AROUND.items():
            two = r'\2' in to
            src = re.sub(r'(?m)^(?![ \t]*#[ \t]*define %s\()(.*?)\b%s\(%s%s\)' % (n, n, ARG, ',' + ARG if two else ''),
                         lambda m: m[1] + ' ' + re.sub(r'\\([12])', lambda k: m[int(k[1]) + 1], to.replace('\\\\', '\0')).replace('\0', '\\'), src)
        if src == old: break
    return src


def literals(path):
    """(line, text, calls it is in from the innermost out, the tokens just before) of each string; neighbours joined"""
    src = around(open(path, encoding='latin-1').read())
    src = re.sub(r'#define (?:EDX|GCSE)\(E\)(.*\\\n)+.*', lambda m: '\n' * m[0].count('\n'), src)       # words to search by, never drawn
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
        if t[0].isalpha() or t[0] == '_':
            v = macro(os.path.basename(path), t) if prev != 'define' else None         # (its own #define: its text comes next)
            if v is not None:
                if last is not None: last[1] += v; continue
                if not src[m.end():m.end() + 40].lstrip(' \t').startswith('('):
                    last = [at, v, [c for c in reversed(stack) if c], prev]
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
    if text.startswith('CGBUILD:'): return False
    if text in ('BbnRr', 'HOAThoax', 'abcdxyXY', 'mAanBbuRr'):          # sci_gcse_geo.inc: values by letter
        return False
    if not WORD.search(t) or re.search(r'\.(G3A|g3a|py|PY|CFG|VAR|TXT|CSV|csv|bin|png|BMP|LOG|USR|DAT|g3\w)\b|\\\\|/tmp|SIM_|0x', t):
        return False
    if re.fullmatch(r'[a-z0-9_.%]+', t) or re.fullmatch(r'\S*\(\S*\)?', t):      # a name in code; a command: sin(, Int(
        return False
    if re.search(r'[\x00-\x05\x0e\x0f\x13-\x1a\x7f]', t) and not re.search(r'[A-Za-z]{4,} [A-Za-z]', t):      # maths
        return False
    return bool(re.search(r'[A-Z]?[a-z]{2,}', t))


def listed(text):
    """the texts of a list "a|b|c" (a form's choices, a note's sentences); the bars of |x| are maths"""
    out, cur, i = [], '', 0
    while i < len(text):
        c = text[i]
        if c == '|':
            end = text.find('|', i + 1)
            if end > 0 and (cur[-1:] in (' ', '(', '=', '\x01', '\x02', '\xb9') if cur[-1:] not in ('', '+', '-') else end - i < 8 and not re.match(r'[A-Za-z(]', text[end + 1:])):
                cur += text[i:end + 1]
                i = end + 1
                continue
            out.append(cur)
            cur = ''
        else:
            cur += c
        i += 1
    return out + [cur]


def pattern(text):
    """a format as lang_own.c's pattern"""
    text = re.sub(r'%\+?[a-zA-Z]?(?:\{[^}]*\})+', '%s', text)          # %f{a+b}: sci_gcse_geo.inc works it out
    text = re.sub(r'%\[[^\]]*\]|%<[^>]*>', '%s', text)          # %[a+b], %<r>: sci_gcse_stat.inc, the same
    t = re.sub(r'%%', '%', re.sub(r'%[-+0#]*\d*(?:\.\d+)?(?:l|ll|h|z)?([a-zA-Z])', lambda m: '%d' if m[1] in 'diu' else '%s', text))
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


def words_only(f, calls, p):
    """words that find something, never drawn: a language's own are in lang/words.tsv (langpack.py)"""
    if f in ('catalog.c', 'homesearch.c', 'settings.c') and re.fullmatch(r"[a-z0-9 +/'.()=^;:*-]+", p) and not re.match(r'(a|an|the|type|one) ', p) and ' or ' not in p:
        return True
    if calls and calls[0][0].islower():         # (what a function is handed is drawn)
        return False
    return re.fullmatch(r"[a-z0-9 +/'.:=^()-]+", p) and p.count(' ') >= 7 and not re.search(r' (is|are|has|have|needs?|must|do|does|there|fails|so|you) ', p + ' ')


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


def catalog_texts():
    """the names of the commands and of what goes in their brackets, from tools/mkcatalog.py's tables (catalog_data.h has them packed)"""
    import ast
    space, out = {}, []
    names = ('SQ', 'TT', 'VT', 'HELP', 'LU', 'SG', 'OSHELP', 'ALGEBRA', 'ALG_SIGNS')
    tree = ast.parse(open(os.path.join(HERE, 'mkcatalog.py'), encoding='utf-8').read())
    for n in tree.body:
        if isinstance(n, ast.Assign):
            t = n.targets[0]
            if (t.id if isinstance(t, ast.Name) else t.elts[0].id if isinstance(t, ast.Tuple) else '') in names:
                exec(compile(ast.Module([n], []), 'mkcatalog.py', 'exec'), space)
    for r in space['ALGEBRA'] + space['ALG_SIGNS']:
        out.append((r[1] if len(r) == 3 else r[0], 'row'))
    out += [('Algebra', 'row'), ('Calculus', 'row')]
    for spec, _ in list(space['HELP'].values()) + list(space['OSHELP'].values()):
        for a in filter(None, spec.split(',')):
            p = a.lstrip('?').split(':', 2)
            if len(p[0]) > 2 and WORD.search(p[0]) and not re.search(r"[(=/^]", p[0]):
                out.append((p[0], 'small print'))
            if len(p) == 3 and WORD.search(p[2]):
                out.append((p[2], 'small print'))
    return out


def collect():
    casio, wide = casio_english(), widths()
    out = {}
    for p, k in catalog_texts():
        if casio and (p.rstrip() in casio or composed(p, casio)):
            continue
        out.setdefault(p, [k, '250' if k == 'row' else '-', sum(wide[ord(c)] if ord(c) < 128 else 10 for c in p) if wide else 0, []])[3].append('mkcatalog.py:1')
    for f in sorted(os.listdir(SRC)):
        if not (f.endswith(('.c', '.inc')) or re.match(r'x_\w+\.h$', f)) or f.startswith(('lang_', 'selftest_')) or SKIP.search(f):     # (x_solve_stats.h, x_ecalc.inc, sci_gcse_num.inc: parts of .c files)
            continue
        path = os.path.join(SRC, f)
        lines = open(path, encoding='latin-1').read().split('\n')
        for line, text, calls, before in literals(path):
            pieces = [text]
            if f == 'settings.c' and text.count('\n') >= 1 and max(map(len, text.split('\n'))) < 26 and 'popup_message' not in ''.join(calls[:1]):
                pieces = text.split('\n')           # a setting's choices
            elif text.count('|'):
                pieces = [p.strip('!') if f.startswith('sci_') else p for p in listed(text)]            # a form's choices, a note's sentences
            if '\0' in text and (f.startswith('sci_gcse') or f == 'homesearch.c'):
                pieces = text.split('\0')          # g_fail: a refusal's two lines
            for p in pieces:
                if not wanted(p, calls):
                    continue
                if f == 'x_statnotes.c':
                    p = p.lstrip('#~+')
                p = p if f == 'x_statnotes.c' and re.search(r'%[1-6]|%%', p) else pattern(re.sub(r'\x1d(\d+)?\x1d', '', p)) if re.search(r'printf|status_text|cat', ''.join(calls[:1])) or '%' in p else p
                p = re.sub(r'\x1d(\d+)?\x1d', '', p)
                if f == 'help.c':
                    p = p.lstrip('#')
                if p[:1] == '=' and f == 'settings.c':       # an option's short name ("Normal=Norm"), cut off by LANG_ID
                    p = p[1:]
                if casio and (p.rstrip() in casio or composed(p, casio)):
                    continue
                if not (calls and calls[0] in ('TR', 'snprintf')) and words_only(f, calls, p):
                    continue
                k, room = kind(p, calls, before, ' '.join(lines[line - 1:line + 1])[:240])
                if k == 'search words' or re.fullmatch(r'[a-z0-9 ]+', p) and ' ' in p and f in ('homesearch.c', 'settings.c'):
                    k, room = 'search words', '-'
                w = sum(wide[ord(c)] if ord(c) < 128 else 10 for c in p) if wide else 0
                out.setdefault(p, [k, room, w, []])[3].append('%s:%d' % (f, line))
    try:            # texts put together from pieces, where the pieces alone would not be found
        for i, l in enumerate(open(os.path.join(HERE, '../lang/extra.txt'), encoding='utf-8')):
            import langpack
            p = langpack.casio(l.rstrip('\n')).decode('latin-1') if l[0] != '#' else ''
            if p and p not in out:
                out[p] = ['row', '250', sum(wide[ord(c)] if ord(c) < 128 else 10 for c in p) if wide else 0, ['lang/extra.txt:%d' % (i + 1)]]
    except OSError:
        pass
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
        elif c in vichars.CODE:                 # (V200VI)
            out += vichars.CODE[c]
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


def main():
    have_os, texts = collect()
    if not have_os:
        print("# no OS image (CG100_OS=...): the OS's own texts are among them")
    for p in sorted(texts, key=lambda p: (texts[p][0], texts[p][3][0].split(':')[0], int(texts[p][3][0].split(':')[1]))):
        k, room, w, at = texts[p]
        print('%s\t%s\t%d\t%s\t%s' % (k, room, w, ' '.join(at[:3]) + (' +%d' % (len(at) - 3) if len(at) > 3 else ''), shown(p)))


if __name__ == '__main__':
    main()
