#!/usr/bin/env python3
"""Computer Science's C++ pages: cgos/notes/cpp/*.txt is their source, this writes cgos/src/cs_cpp.c and cs_cpp.h.

    cpp_pages.py            write the two files
    cpp_pages.py --check    every page: its code compiles (g++) and gives its @out; lines and names fit; the files are up to date

A file is a chapter: "# English | Tiếng Việt". A page: "== Name | Tên", "k: words the search finds it by", then @en and @vi (what
it is; a line starting "> ": what it is used for), @code, and @in / @out, what the program reads and prints."""
import glob, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
CODE_W, NAME_W, TEXT_B = 37, 18, 320


def parse():
    out = []
    for path in sorted(glob.glob(ROOT + '/notes/cpp/*.txt')):
        ch = page = part = None
        for line in open(path, encoding='utf-8').read().split('\n'):
            if line.startswith('# ') and ch is None:
                en, vi = line[2:].split(' | ')
                ch = {'en': en, 'vi': vi, 'pages': []}
                out.append(ch)
            elif line.startswith('== '):
                en, vi = line[3:].split(' | ')
                page = {'name': en, 'vi_name': vi, 'keys': '', '@en': [], '@vi': [], '@code': [], '@in': [], '@out': []}
                ch['pages'].append(page)
                part = None
            elif line.startswith('k: ') and part is None: page['keys'] = line[3:]
            elif line in ('@en', '@vi', '@code', '@in', '@out'): part = line
            elif part: page[part].append(line)
        for p in ch['pages']:
            for k in ('@en', '@vi', '@code', '@in', '@out'):
                while p[k] and not p[k][-1]: p[k].pop()
    return out


def cstr(s):
    """a C string of Casio's bytes"""
    from langpack import casio
    out = ''
    for b in casio(s.replace('\\', '\\\\')):
        out += '\\\\' if b == 92 else '\\"' if b == 34 else chr(b) if 32 <= b < 127 else '\\%03o' % b
    return '"' + out + '"'


def body(p, lang, heads):
    """the page as cs_cpp.c's writer reads it: a line each, its first letter the kind"""
    text = p['@' + lang]
    what = [t for t in text if not t.startswith('> ')]
    use = [t[2:] for t in text if t.startswith('> ')]
    lines = ['#' + heads[0]] + [' ' + t for t in what] + ['#' + heads[1]] + [' ' + t for t in use]
    lines += ['#' + heads[2]] + ['.' + t for t in p['@code']]
    if p['@in']: lines += ['#' + heads[3]] + ['.' + t for t in p['@in']]
    lines += ['#' + heads[4]] + ['.' + t for t in p['@out']]
    return lines


HEADS = {'en': ['What it is', 'What it is used for', 'C++ code', 'Input', 'Output'],
         'vi': ['Là gì', 'Dùng để làm gì', 'Chương trình C++', 'Dữ liệu vào', 'Kết quả']}


def generate():
    chapters = parse()
    c = ['/* Written by tools/cpp_pages.py from notes/cpp/: change those. Computer Science\'s C++ pages (HSG Tin hoc): a chapter is a',
         '   topic of cs.c\'s, a page a tool with no form. A line of a page: # a heading, . code, else words. */',
         '#include "cs.h"', '#include "lang.h"', '#include "cs_cpp.h"', '#include <string.h>', '',
         '#define N_(x) (int)(sizeof x / sizeof *x)', '',
         'static bool page(void)', '{',
         '    char const *s = cs_page();',
         '    if(lang_cur == LANG_VI) s += strlen(s) + 1;          /* (the English text, a zero, the Vietnamese one) */',
         '    while(*s) {',
         '        char t[TEXT_MAX];',
         '        int n = (int)strcspn(s, "\\n"), m = n < TEXT_MAX ? n : TEXT_MAX - 1;',
         '        memcpy(t, s, m);',
         '        t[m] = 0;',
         '        if(*t == \'#\') cs_note("%s", t + 1);',
         '        else if(*t == \'.\') cs_put(0, t + 1);',
         '        else cs_say("%s", t + 1);',
         '        s += n + 1;',
         '    }',
         '    return true;', '}', '']
    n = 0
    longest = 0
    for i, ch in enumerate(chapters):
        for p in ch['pages']:
            en, vi = body(p, 'en', HEADS['en']), body(p, 'vi', HEADS['vi'])
            longest = max([longest] + [len(x.encode()) for x in en + vi])
            c.append('static char const p%d[] =' % n)
            for x in en: c.append('    %s "\\n"' % cstr(x))
            c.append('    "\\0"')
            for x in vi: c.append('    %s "\\n"' % cstr(x))
            c[-1] += ';'
            p['n'] = n
            n += 1
        c.append('static cs_tool_t const t%d[] = {' % i)
        for p in ch['pages']:
            c.append('    { %s, %s, %s, 0, NULL, page, .page = p%d },' % (cstr(p['name']), cstr(p['name']), cstr(p['keys']), p['n']))
        c.append('};')
        c.append('cs_topic_t const cs_cpp%d = { %s, N_(t%d), t%d };' % (i, cstr(ch['en']), i, i))
        c.append('PART_KEEP(cs_cpp%d) = { t%d, N_(t%d), sizeof *t%d, .texts = 2, .text = { offsetof(cs_tool_t, name), offsetof(cs_tool_t, keys) } };' % (i, i, i, i))
        c.append('')
    h = ['/* Written by tools/cpp_pages.py: change notes/cpp/ and run it. */',
         '#pragma once', '#include "cs.h"', '',
         '#define CPP_CHAPTERS %d' % len(chapters),
         '#define CPP_PAGES %d' % n,
         '#define TEXT_MAX %d' % (TEXT_B + 4),
         'extern cs_topic_t const ' + ', '.join('cs_cpp%d' % i for i in range(len(chapters))) + ';',
         '#define CPP_TOPICS ' + ', '.join('&cs_cpp%d' % i for i in range(len(chapters))),
         '#define CPP_KEPT(i) ' + ' : '.join('(i) == %d ? PART_KEPT(cs_cpp%d)' % (i, i) for i in range(len(chapters) - 1))
         + ' : PART_KEPT(cs_cpp%d)' % (len(chapters) - 1), '']
    assert longest <= TEXT_B, 'a line of %d bytes' % longest
    return '\n'.join(c), '\n'.join(h)


def check():
    bad = []
    names = set()
    for ch in parse():
        for name in (ch['en'], ch['vi']):
            if len(name) > NAME_W: bad.append('chapter name too long: ' + name)
        for p in ch['pages']:
            w = p['name']
            for name in (p['name'], p['vi_name']):
                if len(name) > NAME_W: bad.append('name too long: ' + name)
            if w in names: bad.append('name twice: ' + w)
            names.add(w)
            for k in ('@en', '@vi'):
                if not any(t.startswith('> ') for t in p[k]) or not any(not t.startswith('> ') for t in p[k]): bad.append('%s: %s' % (w, k))
            for t in p['@code'] + p['@in'] + p['@out']:
                if len(t) > CODE_W or not t.isascii(): bad.append('%s: code line %r' % (w, t))
            with tempfile.TemporaryDirectory() as d:
                open(d + '/a.cpp', 'w').write('\n'.join(p['@code']) + '\n')
                r = subprocess.run(['g++', '-std=c++17', '-O1', '-o', d + '/a', d + '/a.cpp'], capture_output=True, text=True)
                if r.returncode: bad.append('%s: does not compile: %s' % (w, r.stderr[:600])); continue
                try: r = subprocess.run([d + '/a'], input='\n'.join(p['@in']) + '\n', capture_output=True, text=True, timeout=10, cwd=d)
                except subprocess.TimeoutExpired: bad.append(w + ': runs too long'); continue
                want = '\n'.join(p['@out'])
                if r.returncode or r.stdout.rstrip() != want.rstrip(): bad.append('%s: printed %r, not %r' % (w, r.stdout, want))
    for path, text in zip(('cs_cpp.c', 'cs_cpp.h'), generate()):
        if not os.path.exists(ROOT + '/src/' + path) or open(ROOT + '/src/' + path).read() != text: bad.append(path + ' is out of date')
    for b in bad: print(b)
    print('%d pages, %d problems' % (len(names), len(bad)))
    return not bad


if __name__ == '__main__':
    if '--check' in sys.argv: sys.exit(not check())
    c, h = generate()
    open(ROOT + '/src/cs_cpp.c', 'w').write(c)
    open(ROOT + '/src/cs_cpp.h', 'w').write(h)
