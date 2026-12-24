#!/usr/bin/env python3
"""V110PYTHON: MicroPython's generated headers (mpy/genhdr): the names (qstrs) the sources use.
Run after changing a .c or a switch in cgos/mpy:   python3 tools/mkmpy.py"""
import glob, os, re, subprocess
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'mpy'))
src = sorted(glob.glob('py/*.c')) + sorted(glob.glob('*.c'))
open('genhdr/mpversion.h', 'w').write('#define MICROPY_GIT_TAG "v1.9.4"\n#define MICROPY_GIT_HASH "v1.9.4"\n#define MICROPY_BUILD_DATE "2018-05-11"\n')
open('genhdr/qstrdefs.generated.h', 'w').write('')
names = set()
for f in src:
    t = subprocess.run(['gcc', '-m64', '-E', '-DNO_QSTR', '-DM2_HOST', '-I.', f], capture_output=True, text=True, check=True).stdout
    names |= set(re.findall(r'MP_QSTR_([_a-zA-Z0-9]+)', t))
names.discard('NULL')
defs = open('py/qstrdefs.h').read()
pre = subprocess.run(['gcc', '-E', '-DNO_QSTR', '-I.', '-'], input=re.sub(r'(?m)^(Q\(.*\))', r'"\1"', '#include "py/mpconfig.h"\n' + defs), capture_output=True,
                     text=True, check=True).stdout
body = re.sub(r'(?m)^"(Q\(.*\))"', r'\1', pre)
body = '\n'.join(l for l in body.split('\n') if l.startswith(('Q(', 'QCFG')))
open('/tmp/mpy_qstr.%d' % os.getpid(), 'w').write(body + '\n' + '\n'.join('Q(%s)' % n for n in sorted(names)) + '\n')
out = subprocess.run(['python3', 'makeqstrdata.py', '/tmp/mpy_qstr.%d' % os.getpid()], capture_output=True, text=True, check=True).stdout
os.remove('/tmp/mpy_qstr.%d' % os.getpid())
open('genhdr/qstrdefs.generated.h', 'w').write(out)
print(len(names), 'names,', out.count('QDEF'), 'qstrs')
