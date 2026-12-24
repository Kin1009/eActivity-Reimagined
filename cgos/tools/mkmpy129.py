#!/usr/bin/env python3
"""PY129: MicroPython 1.29's generated headers (mpy129/genhdr) and mpy129/rename.h.
Run after changing a .c or a switch in cgos/mpy129:   python3 tools/mkmpy129.py
rename.h: 1.29 and Casio's 1.9.4 (cgos/mpy) are in one add-in and have the same names, so every global of 1.29 gets a p29_."""
import glob, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'mpy129'))
SRC = sorted(glob.glob('py/*.c') + glob.glob('*.c') + glob.glob('extmod/*.c') + glob.glob('shared/*/*.c'))
H = 'genhdr/'
def run(*a, **k): return subprocess.run(a, capture_output=True, text=True, check=True, **k).stdout
def put(name, text):
    if not os.path.exists(name) or open(name).read() != text: open(name, 'w').write(text)

put(H + 'mpversion.h', '#define MICROPY_GIT_TAG "v1.29.0"\n#define MICROPY_GIT_HASH "0fd6c573ea"\n#define MICROPY_BUILD_DATE "2026-08-24"\n')
for h in ('qstrdefs.generated.h', 'moduledefs.h', 'root_pointers.h', 'compressed.data.h'):
    if not os.path.exists(H + h): put(H + h, '')
CPP = ['gcc', '-E', '-DMPY129_OWN_NAMES', '-DNO_QSTR', '-DM2_HOST', '-DNDEBUG', '-I.']
with ThreadPoolExecutor(8) as ex: text = ''.join(ex.map(lambda f: run(*CPP, f), SRC))
with tempfile.TemporaryDirectory() as d:
    def made(tool, body):
        open(d + '/in', 'w').write(body)
        return run(sys.executable, 'gen/' + tool, d + '/in')
    put(H + 'moduledefs.h', made('makemoduledefs.py', '\n'.join(re.findall(r'MP_REGISTER_(?:EXTENSIBLE_)?MODULE\(.*?\);|MP_REGISTER_MODULE_DELEGATION\(.*?\);', text)) + '\n'))
    put(H + 'root_pointers.h', made('make_root_pointers.py', '\n'.join(re.findall(r'MP_REGISTER_ROOT_POINTER\(.*?\);', text)) + '\n'))
    names = set(re.findall(r'MP_QSTR_([_a-zA-Z0-9]+)', text)) | set(re.findall(r'MP_QSTR_([_a-zA-Z0-9]+)', open(H + 'moduledefs.h').read()))
    names.discard('NULL')
    pre = run('gcc', '-E', '-DNO_QSTR', '-I.', '-', input=re.sub(r'(?m)^(Q\(.*\))', r'"\1"', '#include "py/mpconfig.h"\n' + open('py/qstrdefs.h').read()))
    body = [l for l in re.sub(r'(?m)^"(Q\(.*\))"', r'\1', pre).split('\n') if l.startswith(('Q(', 'QCFG'))]
    put(H + 'qstrdefs.generated.h', made('makeqstrdata.py', '\n'.join(body + ['Q(%s)' % n for n in sorted(names)]) + '\n'))

    # the globals: from the objects (compiled with no renaming)
    with ThreadPoolExecutor(8) as ex:
        ps = list(ex.map(lambda a: subprocess.run(['gcc', '-w', '-O0', '-DMPY129_OWN_NAMES', '-DM2_HOST', '-DNDEBUG', '-I.', '-c', a[1], '-o', '%s/%d.o' % (d, a[0])],
                                                  capture_output=True, text=True), enumerate(SRC)))
    bad = [p.stderr for p in ps if p.returncode]
    if bad: sys.exit('\n'.join(bad)[:6000])
    syms = run('nm', '-g', *glob.glob(d + '/*.o'))
us = '_' if sys.platform == 'darwin' else ''
g = {m[len(us):] for m in re.findall(r'(?m)^[0-9a-f]+ [A-TV-Zi] (\S+)$', syms)}
g = sorted(n for n in g if not n.startswith(('mpy129_', 'mp_hal_')))        # (py/mphal.h asks whether an mp_hal_ is a macro)
put('rename.h', '/* made by tools/mkmpy129.py: 1.29\'s globals, apart from those of 1.9.4 and giac */\n' + ''.join('#define %s p29_%s\n' % (n, n) for n in g))
print(len(SRC), 'files,', open(H + 'qstrdefs.generated.h').read().count('QDEF'), 'qstrs,', len(g), 'globals')
