#!/usr/bin/env python3
"""V200PY129: the modules of the + 's Python that are written in Python (mpy129/pylib/*.py), deflated into mpy129/pylib.c.
Run after changing one:   python3 tools/mkpylib.py        (a script's own file of the same name goes before them: port.c)"""
import glob, os, re, sys
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
sys.path.insert(0, 'tools')
from deflate import pack

def small(t):
    """no comment lines, no empty lines, one space where there are four: nobody reads it there"""
    out = []
    for l in t.split('\n'):
        s = l.lstrip(' ')
        if s and not s.startswith('#'): out.append(' ' * ((len(l) - len(s)) // 4) + s)
    return '\n'.join(out) + '\n'
def made():
    names, body, total = [], '', 0
    for f in sorted(glob.glob('mpy129/pylib/*.py')):
        n = os.path.basename(f)[:-3]
        raw = small(open(f).read()).encode('ascii')
        z = pack(raw)
        names.append((n, len(raw), len(z)))
        body += '/* %s: %d bytes of text */\nstatic uint8_t const z_%s[%d] = {\n%s\n};\n' % (
            n, len(raw), n, len(z), '\n'.join('    ' + ''.join('%d,' % b for b in z[i:i + 32]) for i in range(0, len(z), 32)))
    return ('/* Made by tools/mkpylib.py from mpy129/pylib: do not change by hand */\n#include "pylib.h"\n' + body +
            'pylib_t const mpy129_pylib[] = {\n%s};\nint const mpy129_pylib_n = %d;\n' % (''.join('    { "%s", z_%s, %d, %d },\n' % (n, n, z, r) for n, r, z in names), len(names))), names
if __name__ == '__main__':
    text, names = made()
    open('mpy129/pylib.c', 'w').write(text)
    for n in names: print('%-12s %6d bytes of text, %5d in the add-in' % n)
