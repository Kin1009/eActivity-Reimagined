#!/usr/bin/env python3
"""cgos/vn/*.txt (Vietnam's school science and maths, UTF-8) -> cgos/src/vnsch_data.h, in the calculator's codes.
Run after a change to a .txt and commit both. --check: fails if the header is not what the .txt give."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import langpack


def cstr(s, where):
    out = ''
    for b in langpack.casio(s.replace('\\', '\\\\'), where):
        out += chr(b) if 32 <= b < 127 and b not in (34, 92, 63) else '\\%03o' % b
    return '"%s"' % out


def read(name):
    """[(grade, [(subject or None, [(page, [sentences])])])]"""
    grades, subs, pages = [], None, None
    for n, line in enumerate(open(os.path.join(HERE, '../vn', name), encoding='utf-8'), 1):
        line = line.strip()
        where = '%s:%d' % (name, n)
        if not line or line.startswith('#'): continue
        if line.startswith('@ '):
            subs = []
            grades.append((line[2:], subs))
            pages = None
        elif line.startswith('% '):
            pages = []
            subs.append((line[2:], pages))
        elif line.startswith('= '):
            if pages is None:
                pages = []
                subs.append((None, pages))
            if len(line) - 2 > 18: sys.exit('%s: a name over 18 letters' % where)
            pages.append((line[2:], []))
        else:
            pages[-1][1].append(line)
    return grades


# the screens' own words
WORDS = [('SCI', 'Khoa học'), ('MATH', 'Toán'), ('OLD_SCI', 'A-level (tiếng Anh)'), ('OLD_MATH', 'GCSE (tiếng Anh)')]


def build():
    out = ['/* made by tools/mkvn.py from the .txt files in cgos/vn: do not edit */']
    for file, top in (('science.txt', 'vn_sci'), ('maths.txt', 'vn_math')):
        grades = read(file)
        for g, (_, subs) in enumerate(grades):
            for s, (_, pages) in enumerate(subs):
                out.append('static vn_page_t const %s_%d_%d[] = {' % (top, g, s))
                out += ['    { %s, %s },' % (cstr(p, file), cstr('\x1f'.join(t), file)) for p, t in pages]
                out.append('};')
            out.append('static vn_group_t const %s_%d[] = {' % (top, g))
            out += ['    { %s, %s_%d_%d, sizeof %s_%d_%d / sizeof(vn_page_t) },'
                    % (cstr(n or '', file), top, g, s, top, g, s) for s, (n, _) in enumerate(subs)]
            out.append('};')
        out.append('static vn_grade_t const %s[] = {' % top)
        out += ['    { %s, %s_%d, sizeof %s_%d / sizeof(vn_group_t) },' % (cstr(n, file), top, g, top, g) for g, (n, _) in enumerate(grades)]
        out.append('};')
    out += ['#define VN_%s %s' % (k, cstr(v, 'mkvn.py')) for k, v in WORDS]
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    path = os.path.join(HERE, '../src/vnsch_data.h')
    text = build()
    if '--check' in sys.argv:
        sys.exit(0 if open(path).read() == text else 'vnsch_data.h is old: run tools/mkvn.py')
    open(path, 'w').write(text)
    print(len(text), 'bytes')
