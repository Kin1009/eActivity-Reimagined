#!/usr/bin/env python3
"""V110FIN: the link of an add-in with COLD files (cg100.cmake): their text (string literals) is kept deflated.
    coldlink.py DEFLATE.PY  LINK COMMAND...        (CMake's RULE_LAUNCH_LINK)

cold.ld puts the string literals of the COLD files into a section of their own in static RAM, left out of the file (its
name, .gint_bss, is one that fxsdk's objcopy drops). A literal holds no address, so what is in that section does not
depend on where anything else is: link once, deflate the section, link again with the packed bytes as cold_z[] (and
cold_len, cold_zlen), and check that the second link's section is the same bytes. The add-in inflates cold_z to cold_ram
(coldstr.c) before any of those files runs.

The LATE packs (cg100.cmake) are the same with all the constants of some files, tables too, each unpacked when the add-in
asks for it. Tables do hold addresses (of functions, of other tables): nothing in front of the packed bytes moves when
those get their real length, for they are the last of .rodata, and the check of the second link covers them.
Behind the constants of one that LATE_CODE names is code (_late_name_code), linked to run there; of a file/fit as many functions as
the area has room for (fit()). The add-in with all its packs still in it stays as OUT.packs, for tests/latecalltest.py.
Those that SHARE names are linked to the same address, each in a section of its own (.late_name). Once their bytes are packed
the sections come out of the ELF file (fxsdk's objcopy drops only .bss and .gint_bss by itself)."""
import importlib.util, os, re, shutil, subprocess, sys
dfl, cmd = sys.argv[1], sys.argv[2:]
if '-o' not in cmd: sys.exit(subprocess.call(cmd))
out = cmd[cmd.index('-o') + 1]
gcc = next(c for c in cmd if os.path.basename(c).endswith('gcc'))
objcopy = gcc[:-3] + 'objcopy'
spec = importlib.util.spec_from_file_location('deflate', dfl)
sys.path.insert(0, os.path.dirname(dfl))
deflate = importlib.util.module_from_spec(spec); spec.loader.exec_module(deflate)

# V110G3D: the pattern *.ltrans.o takes the text of every link-time optimised file, gint's too; but gint's start compares
# strings (the OS's version, the calculator's model) before the add-in's constructors can unpack anything. The unit with
# _start in it (its .text.entry) keeps its text as it is. Its number comes from the map, and is kept for the next build.
script = next((i for i, c in enumerate(cmd) if 'cold.ld' in c), None)
LTO = '*.ltrans.o(.rodata.str1.4 .rodata.*.str1.4)'
objs = [c for c in cmd if c.endswith(('.obj', '.o'))] + [o for c in cmd if c.startswith('@') for o in open(c[1:]).read().split() if o.endswith('.obj')]

def fit(ld):
    """cold.ld with the functions of a file/fit (cg100.cmake) shared out: into the pack the largest first while SHARE_ROOM has room behind
    the pack's constants and its other code, the rest where code always is"""
    room = int((re.findall(r'SHARE_ROOM (\d+)', ld) or [0])[0])
    def sections(pattern):
        o = [o for o in objs if re.search(pattern.split('.dir/')[1].replace('.', r'\.').replace('*', '.*') + '$', o)]
        s = [l.split() for f in o for l in subprocess.check_output([objcopy[:-4] + 'dump', '-h', f], text=True).splitlines()]
        return [(x[1], (int(x[2], 16) + 3) // 4 * 4 + (32 if x[6] == '2**5' else 0)) for x in s if len(x) > 6 and x[0].isdigit() and int(x[2], 16)]
    for n, body in re.findall(r'^\t\t\.late_(\w+) \{\n(.*?)^\t\t\}', ld, re.M | re.S):
        for f in re.findall(r'@fit (\S+)', body):
            left = room - 64 - sum(z for p, kind in re.findall(r'(\*/\S+?)\(\.(text|rodata) ', body) for s, z in sections(p) if s.startswith('.' + kind))
            code = sorted((-z, s) for s, z in sections(f) if s.startswith('.text'))
            if not code: sys.exit('coldlink: LATE_CODE: %s is not in the link' % f)
            inside = []
            for z, s in code:
                if -z <= left: left += z; inside.append(s)
            outside = [s for _, s in code if s not in inside]
            ld = ld.replace('@fit ' + f, '%s(%s)' % (f, ' '.join(inside)) if inside else '').replace('@rest ' + f, '%s(%s)' % (f, ' '.join(outside)) if outside else '')
            print('coldlink: %s: %d of the %d functions of %s fit into the pack' % (n, len(inside), len(code), f.split('/')[-1]))
    return ld, room

ld, room = fit(open('cold.ld').read()) if script is not None else ('', 0)
lto = LTO in ld

def start_unit():
    m = re.search(r'^ \.text\.entry\s+0x\w+\s+0x\w+ \S*?\.(ltrans\d+)\.ltrans\.o', open(next(c for c in cmd if '-Map' in c).split('=')[-1].split(',')[-1]).read(), re.M)
    return m and m.group(1)

def keep(unit):
    ex = 'EXCLUDE_FILE(*.%s.ltrans.o) ' % unit
    with open('cold_lto.ld', 'w') as f: f.write(ld.replace(LTO, '*.ltrans.o(%s.rodata.str1.4 %s.rodata.*.str1.4)' % (ex, ex)))
    with open('cold_unit.txt', 'w') as f: f.write(unit)
    cmd[script] = re.sub(r'cold(_lto)?\.ld', 'cold_lto.ld', cmd[script])

def syms():
    """the packs of .gint_bss in the linked add-in: [(name, start, end)] from cold_ram, cold text first"""
    v = dict((n, int(a, 16)) for a, _, n in (l.split() for l in subprocess.check_output([gcc[:-3] + 'nm', out], text=True).splitlines() if len(l.split()) == 3))
    late = sorted((v[n], v[n[:-3] + 'end'], n[6:-4]) for n in v if n.startswith('_late_') and n.endswith('_ram') and n[6:-4] not in share)
    return [('', 0, late[0][0] - v['_cold_ram'] if late else None)] + [(n, a - v['_cold_ram'], b - v['_cold_ram']) for a, b, n in late]

def link(z):
    """z: {name: (length, packed bytes)}, '' the cold text; returns {name: bytes} as linked"""
    a = ['    .section .rodata.cold_z', '    .balign 4', '    .global _cold_z, _cold_len, _cold_zlen',
         '_cold_len: .long %d' % z[''][0], '_cold_zlen: .long %d' % len(z[''][1])]
    # each pack's late_t (coldstr.h), before anything whose length changes: tables may hold their addresses
    for n, (raw, packed) in z.items():
        if n: a += ['    .global _late_' + n, '_late_{0}: .long _late_{0}_ram, _late_{0}_done, {1}, {2}, {3}, _late_{0}_z, _late_{0}_code'.format(n, raw, len(packed), int(n in share))]
    for n, (_, packed) in z.items():
        with open('cold_z%s.bin' % n, 'wb') as f: f.write(packed)
        a += ['%s: .incbin "cold_z%s.bin"' % ('_late_%s_z' % n if n else '_cold_z', n), '    .balign 4']
    a += ['    .section .bss', '    .balign 4'] + ['_late_%s_done: .space 4' % n for n in z if n]
    with open('cold_z.s', 'w') as f: f.write('\n'.join(a) + '\n')
    subprocess.check_call([gcc, '-c', 'cold_z.s', '-o', 'cold_z.o'])
    i = cmd.index('-o')
    r = subprocess.call(cmd[:i] + ['cold_z.o'] + cmd[i:])
    if r: sys.exit(r)
    subprocess.check_call([objcopy, '-O', 'binary', '-j', '.gint_bss', out, 'cold.bin'])
    b = open('cold.bin', 'rb').read()
    r = {n: b[x:y] for n, x, y in syms()}
    for n in share:
        subprocess.check_call([objcopy, '-O', 'binary', '-j', '.late_' + n, out, 'cold.bin'])
        r[n] = open('cold.bin', 'rb').read()
    return r

# (the first link has no room to spare when the add-in is near its 2 MiB: 4 bytes stand in for the packed text)
if lto: keep(open('cold_unit.txt').read() if os.path.exists('cold_unit.txt') else 'ltrans0')
late = re.findall(r'_late_(\w+)_ram = ', ld)
share = re.findall(r'^\s*\.late_(\w+) \{', ld, re.M)

# LATE_CODE: who could call a function of a pack that is not there? A file's own (static) functions can only be named in the file:
# its code and constants are in the pack (what file/fit leaves outside is only reached from the pack), and nothing else of it may hold
# one. Its others: only files of that pack may use them
def coded():
    packs = {n: re.findall(r'^\t\t\*/([^(\s]+)\(\.text[. ]', body, re.M) for n, body in re.findall(r'^\t\t\.late_(\w+) \{\n(.*?)^\t\t\}', ld, re.M | re.S)}
    files = {f: n for n, fs in packs.items() for f in fs}
    if not files: return
    pack = lambda o: next((n for f, n in files.items() if o.endswith(f.split('.dir/')[1])), None)
    if len([o for o in objs if pack(o)]) != len(files): sys.exit('coldlink: LATE_CODE: a file is not in the link')
    makes, uses = {}, []
    for o in objs:
        for l in subprocess.check_output([gcc + '-nm', o], text=True).splitlines():
            s = l.split()
            if pack(o) and s[-2] in 'TW': makes[s[-1]] = pack(o)
            if s[-2] in 'Uw': uses.append((s[-1], o))
        if pack(o):
            sec = ''
            for l in subprocess.check_output([objcopy[:-4] + 'dump', '-r', o], text=True).splitlines():
                if l.startswith('RELOCATION'): sec = l.split('[')[1][:-2]
                elif 'R_SH_DIR32' in l and not re.match(r'\.(text|rodata|debug|eh_frame)', sec) and ' .text' in l:
                    sys.exit('coldlink: %s: %s holds the address of a function that is in the pack %s' % (o, sec, pack(o)))
    for s, o in uses:
        if s in makes and pack(o) != makes[s]: sys.exit('coldlink: %s uses %s, which is in the pack %s' % (o, s, makes[s]))
    print('coldlink: the code of %d file%s in a pack, %d functions others may name, all in the same pack' % (len(files), 's' * (len(files) > 1), len(makes)))
coded()
if not lto and script is not None: sys.exit('coldlink: no link-time optimised files in cold.ld')
empty = {n: (0, b'\0' * 4) for n in [''] + late}
raw = link(empty)
if lto and start_unit() != open('cold_unit.txt').read():
    keep(start_unit())
    raw = link(empty)
if lto and (start_unit() != open('cold_unit.txt').read() or b'UUUUUUUUUU' in raw[''] or b'810A\0' in raw['']):
    os.remove(out)
    sys.exit("coldlink: gint's start reads text that is not unpacked yet")
for n in share:
    if room and len(raw[n]) > room:
        os.remove(out)
        sys.exit('coldlink: the pack %s needs %d bytes, and the area the packs share has %d (SHARE_ROOM in CMakeLists.txt says what to do)' % (n, len(raw[n]), room))
z = {n: (len(b), (deflate.pack64 if n else deflate.pack)(b)) for n, b in raw.items()}        # (both check what they give)
if link(z) != raw:
    os.remove(out)
    sys.exit('coldlink: the text or the tables moved between the two links')
if share: shutil.copy(out, out + '.packs')
if share: subprocess.check_call([objcopy] + [a for n in share for a in ('-R', '.late_' + n)] + [out])
for n, (size, packed) in z.items(): print('coldlink: %s, %d B kept as %d B' % ((n or 'text') + (' (shared)' if n in share else ''), size, len(packed)))
