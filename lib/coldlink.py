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
Those that SHARE names are linked to the same address, each in a section of its own (.late_name), and those of HEAP to places behind it:
memory that lib/codemap.c takes from the heap. Once their bytes are packed the sections come out of the ELF file (fxsdk's
objcopy drops only .bss and .gint_bss by itself).

PARTS (V200CORE, docs/ARCHITECTURE.md): packs that are not in the add-in but in files of their own, constants and code, each linked to
addresses nothing else has. part_objects() renames the functions of a part that anything else names, and stubs() makes small functions
with their old names in the add-in: they open the part (cgos/src/parts.c) and go on to it. write_parts() writes the files, parts/*.CGP,
and parts/parts.json for whoever sends them."""
import concurrent.futures, hashlib, importlib.util, json, os, re, shutil, struct, subprocess, sys, zlib
dfl, cmd = sys.argv[1], sys.argv[2:]
JOBS = int(os.environ.get('CG_JOBS') or os.cpu_count() or 4)       # (build.sh: what the build may keep busy)
cmd = ['-flto=%d' % JOBS if c == '-flto=auto' else c for c in cmd]
if '-o' not in cmd: sys.exit(subprocess.call(cmd))
out = cmd[cmd.index('-o') + 1]
gcc = next(c for c in cmd if os.path.basename(c).endswith('gcc'))
objcopy = gcc[:-3] + 'objcopy'
spec = importlib.util.spec_from_file_location('deflate', dfl)
sys.path.insert(0, os.path.dirname(dfl))
deflate = importlib.util.module_from_spec(spec); spec.loader.exec_module(deflate)
sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools'))
import cgcache

# V110G3D: the pattern *.ltrans.o takes the text of every link-time optimised file, gint's too; but gint's start compares
# strings (the OS's version, the calculator's model) before the add-in's constructors can unpack anything. The unit with
# _start in it (its .text.entry) keeps its text as it is. Its number comes from the map, and is kept for the next build
# (x.ltrans4.ltrans.o, or lto/ltrans0004.ltrans.o with -flto-incremental).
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
    m = re.search(r'^ \.text\.entry\s+0x\w+\s+0x\w+ \S*?(ltrans\d+)\.ltrans\.o', open(next(c for c in cmd if '-Map' in c).split('=')[-1].split(',')[-1]).read(), re.M)
    return m and m.group(1)

def keep(unit):
    ex = 'EXCLUDE_FILE(*%s.ltrans.o) ' % unit
    with open('cold_lto.ld', 'w') as f: f.write(ld.replace(LTO, '*.ltrans.o(%s.rodata.str1.4 %s.rodata.*.str1.4)' % (ex, ex)))
    with open('cold_unit.txt', 'w') as f: f.write(unit)
    cmd[script] = re.sub(r'cold(_lto)?\.ld', 'cold_lto.ld', cmd[script])

HOST = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'host')
LZ = os.path.join(HOST, 'lzpack.c')
sys.path.insert(0, HOST)
from unlz import unlz
# PARTS: {name: file} from cold.ld's notes, and what of each is called from outside
part_file = {n: f for f, ns in re.findall(r'/\* PART (\S+) (\S+) \*/', ld) for n in ns.split(',')}
FEW = 2048      # a part with fewer bytes of variables has them in the add-in's static RAM (a page of the heap is 4 KiB)
read = set(re.split('[; ]+', (re.findall(r'/\* PART_TABLES (.*?) \*/', ld) or [''])[0]))
stub = {}       # {name of the part: its functions that others name}
light = {}      # ... and those that other parts name
reach = {}      # {name of the part: the parts it calls}
kept_out = {}   # {name of the part: (bytes of its variables in the add-in's static RAM, of all)}
def side_by_side(f, xs):
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool: return list(pool.map(f, xs))

named_in = {}   # {object: its lines of gcc-nm}
def nm(o):
    """what is named in an object. All of the link that were not asked about yet, side by side: one program each was most of the link's time"""
    if o not in named_in:
        rest = list(dict.fromkeys([o] + [x for x in objs if x not in named_in]))
        n = JOBS
        def ask(some):
            if not some: return
            lines = subprocess.check_output([gcc + '-nm'] + some, text=True).splitlines()
            if len(some) == 1: got = {some[0]: lines}
            else:                   # ("name:" before each one's)
                got, x = {}, None
                for l in lines:
                    if l.endswith(':') and l[:-1] in some: x = got.setdefault(l[:-1], [])
                    elif l: x.append(l)
                if len(got) != len(some): sys.exit('coldlink: gcc-nm left out ' + ', '.join(set(some) - set(got)))
            named_in.update(got)
        side_by_side(ask, [rest[i::n] for i in range(n)])
    return named_in[o]

def part_objects():
    """the objects of each part copied to parts/obj with those functions renamed (_f to __pt_f), and the link command changed to them"""
    global cmd, objs
    owner = {}
    for n in part_file:
        body = re.search(r'^\t\.late_%s : .*?\{\n(.*?)^\t\}' % n, ld, re.M | re.S).group(1)
        for f in re.findall(r'\*/\S*?\.dir/(\S+?)\(\.text', body):
            m = re.compile('.*[.]dir/' + f.replace('.', r'\.').replace('*', '.*') + '$')
            hit = [o for o in objs if m.match(o)]
            if not hit: sys.exit('coldlink: PARTS: %s is not in the link' % f)
            for o in hit: owner[o] = n
    makes, tables, uses, bss, there = {}, {}, set(), {}, {}
    for o in objs:
        for l in nm(o):
            s = l.split()
            if len(s) >= 2 and s[-2] in 'Uw': uses.add((s[-1], o))
            elif o in owner and len(s) >= 2 and s[-2] in 'TW': makes[s[-1]] = owner[o]
            elif o in owner and len(s) >= 2 and s[-2] in 'RV': tables[s[-1]] = owner[o]
            elif o in owner and len(s) >= 2 and s[-2] in 'BC': bss[s[-1]] = o
    def variables(o): return {x[1]: int(x[2], 16) for x in (l.split() for l in subprocess.check_output([objcopy[:-4] + 'dump', '-h', o], text=True).splitlines()) if len(x) > 6 and x[1].startswith('.bss')}
    mine = [o for o in objs if o in owner]
    there.update(zip(mine, side_by_side(variables, mine)))
    for s, o in sorted(uses):
        if s in tables and owner.get(o) != tables[s] and s[1:] not in read: sys.exit('coldlink: %s reads %s, which is in the part %s: only its functions can be used from outside' % (o, s, tables[s]))
        if s in makes and owner.get(o) != makes[s]: (light if o in owner else stub).setdefault(makes[s], set()).add(s)
        if s in makes and o in owner and owner[o] != makes[s]: reach.setdefault(owner[o], set()).add(makes[s])
    # the variables: a part's own go to its .vars section (memory from its first opening on), those that anything else names stay in .bss
    total = {n: sum(sum(there[o].values()) for o in owner if owner[o] == n) for n in part_file}
    few = {n for n in part_file if total[n] < FEW}
    shared = {o: {s for s in there[o] if owner[o] in few} for o in owner}
    for s, o in uses:
        if s in bss and owner.get(o) != owner[bss[s]]:
            if '.bss.' + s[1:] not in there[bss[s]]: sys.exit('coldlink: %s uses %s of the part %s, which is in no section of its own (-fdata-sections)' % (o, s, owner[bss[s]]))
            shared[bss[s]].add('.bss.' + s[1:])
    for n in part_file: kept_out[n] = (sum(there[o][s] for o in owner if owner[o] == n for s in shared[o]), total[n])
    new, named = {}, {s: n for s, n in makes.items() if s in stub.get(n, ()) or s in light.get(n, ())}
    for o in owner: new[o] = 'parts/obj/' + o.lstrip('/')
    def renamed(on):
        o, n = on
        c = new[o]
        os.makedirs(os.path.dirname(c), exist_ok=True)
        # (its own functions _f are __pt_f from here on; those of other parts it calls by their light stubs, __pl_f)
        subprocess.check_call([objcopy] + [a for s in sorted(named) if named[s] == n or (s, o) in uses for a in ('--redefine-sym', '%s=__p%s%s' % (s, 't' if named[s] == n else 'l', s))]
            + [a for s in sorted(shared[o]) for a in ('--rename-section', '%s=.bss_shared.%s' % (s, s[5:] or 'all'))] + [o, c])
    side_by_side(renamed, owner.items())
    out_cmd = []
    for i, c in enumerate(cmd):
        if c.startswith('@'):
            r = [new.get(x, x) for x in open(c[1:]).read().split()]
            with open('parts/obj/%d.rsp' % i, 'w') as f: f.write('\n'.join(r) + '\n')
            c = '@parts/obj/%d.rsp' % i
        out_cmd.append(new.get(c, c))
    cmd = out_cmd
    objs = [new.get(o, o) for o in objs]
    for n in part_file: print('coldlink: the part %s: %d files, %d B of variables (%d in static RAM), the core calls %d functions, other parts %d%s' % (n, list(owner.values()).count(n), kept_out[n][1], kept_out[n][0], len(stub.get(n, ())), len(light.get(n, ())),
        '; it calls ' + ', '.join(sorted(reach[n])) if n in reach else ''))

def users(n):
    """the parts (and n itself) that n may be running for: in use, and so not to be closed, while one of them is. A bit each, in part_list's order"""
    s, more = {n}, True
    while more:
        got = {m for m in reach if reach[m] & s} | s
        more, s = got != s, got
    return sum(1 << i for i, m in enumerate(part_order()) if m in s)
def part_order(): return [n for f in dict.fromkeys(part_file.values()) for n in part_file if part_file[n] == f]

CALLS = 64      # stub calls inside one another that are kept track of
def stubs():
    """the assembler text of the stubs. The arguments (r4 to r7, r2, the stack) reach the function as they were given. Open (its done word is not 0):
    part_go counts the call in the word after it, so parts.c knows which parts something runs in, keeps the way back in _part_calls,
    and goes on to the function; it returns to part_back, which counts it out. Not open: part_slow opens it first, or answers 0"""
    a = '''
    .section .text.part_stub, "ax"
    .balign 4
part_slow:                      ! r0 the function, r1 the part's words
    mov.l r2, @-r15
    mov.l r4, @-r15
    mov.l r5, @-r15
    mov.l r6, @-r15
    mov.l r7, @-r15
    sts.l pr, @-r15
    mov.l r1, @-r15
    mov.l r0, @-r15
    mov.l 1f, r0
    jsr @r0
    mov r1, r4
    mov r0, r3
    mov.l @r15+, r0
    mov.l @r15+, r1
    lds.l @r15+, pr
    mov.l @r15+, r7
    mov.l @r15+, r6
    mov.l @r15+, r5
    mov.l @r15+, r4
    tst r3, r3
    bf.s part_go
    mov.l @r15+, r2
    mov #0, r0
    rts
    mov #0, r1
    .balign 4
1:  .long _part_need_at
part_go:
    mov.l r4, @-r15
    mov.l r5, @-r15
    mov.l @(4, r1), r5          ! one more in it
    add #1, r5
    mov.l r5, @(4, r1)
    mov.l 1f, r3
    mov.l @r3, r4
    mov.l 2f, r5
    cmp/hs r5, r4               ! too deep: never counted out, so it is never closed
    bt 5f
    sts pr, r5
    mov.l r5, @(4, r4)
    mov.l r1, @r4
    add #8, r4
    mov.l r4, @r3
    mov.l 3f, r5
    lds r5, pr
5:  mov.l @r15+, r5
    jmp @r0
    mov.l @r15+, r4
part_back:                      ! r0, r1 (and r2) are the answer
    mov.l 1f, r3
    mov.l @r3, r4
    add #-8, r4
    mov.l r4, @r3
    mov.l @r4, r5
    mov.l @(4, r4), r6
    mov.l @(4, r5), r7
    add #-1, r7
    jmp @r6
    mov.l r7, @(4, r5)
    .balign 4
1:  .long _part_top
2:  .long _part_calls + %d
3:  .long part_back
    .section .data
    .balign 4
    .global _part_top, _part_calls
_part_top: .long _part_calls
    .section .bss
    .balign 4
_part_calls: .space %d''' % (8 * CALLS, 8 * CALLS)
    a = a.strip('\n').split('\n')
    for n in sorted(stub):
        for s in sorted(stub[n]):
            a += ['    .section .text.part_stub%s, "ax"' % s, '    .balign 4', '    .global ' + s, s + ':', '    mov.l 1f, r1', '    mov.l 2f, r0', '    mov.l @r1, r3', '    tst r3, r3',
                  '    mov.l 3f, r3', '    bf 5f', '    mov.l 4f, r3', '5:  jmp @r3', '    nop', '    .balign 4',
                  '1:  .long _late_%s_done' % n, '2:  .long __pt' + s, '3:  .long part_go', '4:  .long part_slow']
    # (from part to part, where there may be thousands of calls: not counted, for users() says what they keep open)
    for n in sorted(light):
        for s in sorted(light[n]):
            a += ['    .section .text.part_light%s, "ax"' % s, '    .balign 4', '    .global __pl' + s, '__pl%s:' % s, '    mov.l 1f, r1', '    mov.l 2f, r0', '    mov.l @r1, r3', '    tst r3, r3',
                  '    bt 5f', '    jmp @r0', '    nop', '5:  mov.l 4f, r3', '    jmp @r3', '    nop', '    .balign 4',
                  '1:  .long _late_%s_done' % n, '2:  .long __pt' + s, '4:  .long part_slow']
    return a

def part_table(z):
    """[(name, file, offset in it, unpacked, packed)], the parts of a file one behind the other after its header and table"""
    r = []
    for f in dict.fromkeys(part_file.values()):
        names = [n for n in part_file if part_file[n] == f]
        at = 96 + 32 * len(names)
        for n in names:
            r.append((n, f, at, z[n][0], z[n][1]))
            at += (len(z[n][1]) + 3) // 4 * 4
    return r

def note():
    """titles and so on of the parts' files (PARTS_NOTE): no part is known by its name here"""
    m = re.search(r'/\* PARTS_NOTE (\S+\.json) \*/', ld)
    return json.load(open(m.group(1))) if m else {}

keeps = {}      # {name: (rows, [text of each], bytes of the rows or None, {offset in them: number of its text})}: what the core has of closed parts
long_texts = {} # {name: (length, packed bytes)}: a table's long texts (PART_KEEP's .raw = 2), one packed block
def keep_names(raw):
    """the keep_t's of the parts (cgos/src/parts.h, PART_KEEP), read out of the parts as linked"""
    v = dict((n, int(a, 16)) for a, _, n in (l.split() for l in subprocess.check_output([gcc[:-3] + 'nm', out], text=True).splitlines() if len(l.split()) == 3))
    def at(a, n):
        for p in part_file:
            b = a - v['_late_%s_ram' % p]
            if 0 <= b <= len(raw[p]) - n: return raw[p][b:b + n]
        sys.exit('coldlink: a PART_KEEP table has an address (%#x, near %s) outside the parts' % (a, max((x, s) for s, x in v.items() if x <= a)[1]))
    long = lambda a: struct.unpack('>I', at(a, 4))[0]
    def text(a):
        s = b''
        while a and (c := at(a, 1)) != b'\0': s += c; a += 1
        return s
    for k in sorted(n for n in v if n.startswith('_part_keep_')):
        t, n, size, p0, c0, s0, p1, c1, s1, nt, t0, t1, bare = struct.unpack('>I12H', at(v[k], 28))
        rows = [t + i * size for i in range(n)]
        for p, c, s in ((p0, c0, s0), (p1, c1, s1)):
            if s: rows = [long(r + p) + i * s for r in rows for i in range(at(r + c, 1)[0])]
        if bare == 2:       # (a text, and a text of several lines: a table of addresses that ends with 0)
            def lines(a):
                l = []
                while a and long(a): l.append(text(long(a))); a += 4
                return b'\n'.join(l)
            b = b''.join((lines if j else text)(long(r + o)) + b'\0' for r in rows for j, o in enumerate((t0, t1)[:nt]))
            long_texts[k[11:]] = (len(b), deflate.pack(b))       # (a quarter smaller than lzpack: they are in the core, and unpacked while nobody waits)
            continue
        keeps[k[11:]] = (len(rows), [text(long(r + o)) for r in rows for o in (t0, t1)[:nt]], at(t, n * size) if bare else None, {i * size + o: i * nt + j for i in range(n) for j, o in enumerate((t0, t1)[:nt])})

def kept(names):
    """the assembler text for them: first what has the same length at every link, then their texts"""
    a, b, seen = ['    .balign 4'], [], {}
    for k in names:
        n, texts, bare, _ = keeps.get(k, (0, [], None, {}))
        if k in long_texts: n = long_texts[k][0]
        a += ['    .global _part_kept_' + k, '_part_kept_%s: .long %d, _kept_%s_t, _kept_%s_r' % (k, n, k, k)]
    b += ['    .balign 4']
    label = lambda s: seen.setdefault(s, 'kept_s%d' % len(seen))
    for k in names:
        n, texts, bare, where = keeps.get(k, (0, [], None, {}))
        b += ['_kept_%s_t:' % k] + ['    .long ' + label(s) for s in texts] + ['_kept_%s_r:' % k]
        if k in long_texts: b += ['    .long %d' % len(long_texts[k][1]), '    .byte ' + ','.join(map(str, long_texts[k][1])), '    .balign 4']
        for i in range(0, len(bare or b''), 4): b += ['    .long ' + (label(texts[where[i]]) if i in where else '%d' % struct.unpack('>I', bare[i:i + 4])[0])]
    b += ['%s: .byte %s' % (l, ','.join(str(c) for c in s + b'\0')) for s, l in seen.items()] + ['    .balign 4']
    return a, b

ROOM = lambda zlen: (zlen >> 8) + 64      # parts.c unpacks a part in one block of its length and this many bytes, its packed bytes at the end
def lzpack(raw):
    """a part's bytes packed (lib/host/lzpack.c, which describes the format): nearly as small as deflate, and unpacked in a fraction of the time.
    What was packed before, in any checkout, is taken again (tools/cgcache.py): it takes some seconds"""
    def make():
        if not os.path.exists('lzpack') or os.path.getmtime('lzpack') < os.path.getmtime(LZ): subprocess.check_call(['gcc', '-O2', '-w', '-o', 'lzpack', LZ])
        with open('lz_in.bin', 'wb') as f: f.write(raw)
        subprocess.check_call(['./lzpack', 'lz_in.bin', 'lz_out.bin'])
        return open('lz_out.bin', 'rb').read()
    z = cgcache.cached('lz', [raw, open(LZ, 'rb').read()], make)
    r = unlz(z, len(raw) + ROOM(len(z)) - len(z))
    if r is None: sys.exit('coldlink: a part would be unpacked over its own packed bytes')
    if r != raw: sys.exit('coldlink: lzpack: what it packed does not unpack')
    return z
def word_sum(d):
    """what the add-in checks a part's packed bytes by (parts.c, sum)"""
    s = 0x43472B
    for w in struct.unpack('>%dI' % (len(d) // 4), d[:len(d) // 4 * 4]): s = ((s << 1 | s >> 31) & 0xffffffff) + w & 0xffffffff
    for b in d[len(d) // 4 * 4:]: s = ((s << 1 | s >> 31) & 0xffffffff) + b & 0xffffffff
    return s

def set_id(z): return hashlib.sha256(b''.join(n.encode() + b'\0' + struct.pack('>I', len(d)) + d for n, (_, d) in z.items() if n in part_file)).hexdigest()[:8]

def write_parts(z):
    info_of = note()
    version, sid = info_of.get('version', '0'), set_id(z)
    lst = []
    for f in dict.fromkeys(part_file.values()):
        rows = [r for r in part_table(z) if r[1] == f]
        info = info_of.get('parts', {}).get(f, {})
        body = b''.join(d + b'\0' * (-len(d) % 4) for *_, d in rows)
        head = b'CGPARTS\x01' + struct.pack('>II', 96 + 32 * len(rows) + len(body), 96 + 32 * len(rows)) + sid.encode() + version.encode()[:7].ljust(8, b'\0')
        head += info.get('title', f).encode()[:31].ljust(32, b'\0') + struct.pack('>HHI', len(rows), 0, zlib.crc32(body)) + b'\0' * 20
        table = b''.join(n.encode().ljust(12, b'\0') + struct.pack('>5I', at, len(d), raw, zlib.crc32(d), 2) for n, _, at, raw, d in rows)
        crc = struct.pack('>I', zlib.crc32(head + b'\0' * 4 + table))
        with open('parts/' + f, 'wb') as o: o.write(head + crc + table + body)
        lst.append(dict(info, file=f, size=len(head) + 4 + len(table) + len(body)))
        print('coldlink: %s, %d B: %s' % (f, lst[-1]['size'], ', '.join('%s %d B kept as %d B' % (n, raw, len(d)) for n, _, _, raw, d in rows)))
    with open('parts/parts.json', 'w') as o: json.dump({'format': 1, 'version': version, 'set': sid, 'parts': lst}, o, indent=1)

def syms():
    """the packs of .gint_bss in the linked add-in: [(name, start, end)] from cold_ram, cold text first"""
    v = dict((n, int(a, 16)) for a, _, n in (l.split() for l in subprocess.check_output([gcc[:-3] + 'nm', out], text=True).splitlines() if len(l.split()) == 3))
    late = sorted((v[n], v[n[:-3] + 'end'], n[6:-4]) for n in v if n.startswith('_late_') and n.endswith('_ram') and n[6:-4] not in own)
    return [('', 0, late[0][0] - v['_cold_ram'] if late else None)] + [(n, a - v['_cold_ram'], b - v['_cold_ram']) for a, b, n in late]

def link(z):
    """z: {name: (length, packed bytes)}, '' the cold text; returns {name: bytes} as linked"""
    a = ['    .section .rodata.cold_z', '    .balign 4', '    .global _cold_z, _cold_len, _cold_zlen',
         '_cold_len: .long %d' % z[''][0], '_cold_zlen: .long %d' % len(z[''][1])]
    once = []
    # each pack's late_t (coldstr.h), before anything whose length changes: tables may hold their addresses
    for n, (raw, packed) in z.items():
        if n in part_file: a += ['    .global _late_' + n, '_late_{0}: .long _late_{0}_ram, _late_{0}_done, {1}, {2}, 0, 0, _late_{0}_code'.format(n, raw, len(packed))]
        elif n: a += ['    .global _late_' + n, '_late_{0}: .long _late_{0}_ram, _late_{0}_done, {1}, {2}, {3}, _late_{0}_z, _late_{0}_code'.format(n, raw, len(packed), int(n in share))]
        if n and n not in share and n not in part_file: once.append('_late_' + n)
    # (those with a place of their own, for the first quiet moment: coldstr.c, late_step; what is packed up to _packed_end is read once)
    a += ['    .global _late_list, _packed_end', '_late_list: .long ' + ', '.join(once + ['0'])]
    # (the parts: cgos/src/parts.h, part_t; the mark that says which files fit this add-in)
    if part_file:
        a += ['    .global _part_list, _part_set', '_part_list:']
        a += ['    .long _late_%s, part_n%d, part_t%d, %d, %d, %d, %d, %d, _vars_%s_ram, _vars_%s_end, part_b%d' % (n, i, i, at, raw, len(d), word_sum(d), users(n), n, n, i) for i, (n, f, at, raw, d) in enumerate(part_table(z))] + ['    .long 0']
        a += ['_part_set: .asciz "CGSET:%s"' % set_id(z)]
        info = note().get('parts', {})
        for i, (n, f, *_) in enumerate(part_table(z)): a += ['part_b%d: .asciz "%s"' % (i, n), 'part_n%d: .asciz "%s"' % (i, f), 'part_t%d: .asciz "%s"' % (i, info.get(f, {}).get('title', f))]
        a += ['    .balign 4']
    fixed, texts = kept(keep_list)
    a += fixed
    for n, (_, packed) in z.items():
        if n in part_file: continue
        if n in share and '_packed_end:' not in a: a += ['_packed_end:']
        with open('cold_z%s.bin' % n, 'wb') as f: f.write(packed)
        a += ['%s: .incbin "cold_z%s.bin"' % ('_late_%s_z' % n if n else '_cold_z', n), '    .balign 4']
    if '_packed_end:' not in a: a += ['_packed_end:']
    a += texts
    if part_file: a += stubs()
    a += ['    .section .bss', '    .balign 4'] + ['_late_%s_done: .space %d' % (n, 8 if n in part_file else 4) for n in z if n]     # (a part's: and how many calls are in it, stubs())
    with open('cold_z.s', 'w') as f: f.write('\n'.join(a) + '\n')
    subprocess.check_call([gcc, '-c', 'cold_z.s', '-o', 'cold_z.o'])
    i = cmd.index('-o')
    r = subprocess.run(cmd[:i] + ['cold_z.o'] + cmd[i:], stderr=subprocess.PIPE, text=True, errors='replace')
    sys.stderr.write(r.stderr)
    if part_file and re.search("region `rom' overflowed", r.stderr):
        sys.stderr.write('coldlink: the core is over its limit (ROM_K in CMakeLists.txt). A subject or an app of its own belongs in a part, not in the core: docs/ARCHITECTURE.md, "How to add one"\n')
    if r.returncode: sys.exit(r.returncode)
    subprocess.check_call([objcopy, '-O', 'binary', '-j', '.gint_bss', out, 'cold.bin'])
    b = open('cold.bin', 'rb').read()
    r = {n: b[x:y] for n, x, y in syms()}
    for n in own:
        subprocess.check_call([objcopy, '-O', 'binary', '-j', '.late_' + n, out, 'cold.bin'])
        r[n] = open('cold.bin', 'rb').read()
    return {n: r[n] for n in z}         # (in the same order at every link: the late_t of each stay where they are)

# (the first link has no room to spare when the add-in is near its 2 MiB: 4 bytes stand in for the packed text)
if lto: keep(open('cold_unit.txt').read() if os.path.exists('cold_unit.txt') else 'ltrans0')
late = re.findall(r'_late_(\w+)_ram = ', ld)
order = re.search(r'/\* LATE((?: \w+)+) \*/', ld)
if order: late.sort(key=order.group(1).split().index)            # (LATE's order in CMakeLists.txt; the packs of HEAP lie in HEAP's)
share = re.findall(r'^\s*\.late_(\w+) \{', ld, re.M)
own = share + re.findall(r'^\s*\.late_(\w+) : ', ld, re.M)       # (in a section of their own, not in .gint_bss)
late.sort(key=share.__contains__)                               # (the shared ones last: _packed_end)

# LATE_CODE: who could call a function of a pack that is not there? A file's own (static) functions can only be named in the file:
# its code and constants are in the pack (what file/fit leaves outside is only reached from the pack), and nothing else of it may hold
# one. Its others: only files of that pack may use them
def coded():
    packs = {n: re.findall(r'^\t\t\*/([^(\s]+)\(\.text[. ]', body, re.M) for n, body in re.findall(r'^\t+\.late_(\w+) (?:: ALIGN\(16\) )?\{\n(.*?)^\t+\}', ld, re.M | re.S)}
    files = {f: n for n, fs in packs.items() for f in fs}
    if not files: return
    pack = lambda o: next((n for f, n in files.items() if o.endswith(f.split('.dir/')[1])), None)
    if len([o for o in objs if pack(o)]) != len(files): sys.exit('coldlink: LATE_CODE: a file is not in the link')
    makes, uses = {}, []
    for o in objs:
        for l in nm(o):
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
if part_file: part_objects()
keep_list = sorted({l.split()[-1][11:] for o in objs if 'parts/obj/' in o for l in nm(o) if len(l.split()) == 3 and l.split()[-1].startswith('_part_keep_')})
cmd += ['-Wl,-u,_part_keep_' + k for k in keep_list]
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
if keep_list:
    keep_names(raw)
    print('coldlink: kept in the add-in of its parts: %d rows of %d tables, %d B of text' % (sum(k[0] for k in keeps.values()), len(keeps), len({t for k in keeps.values() for t in k[1]}) + sum(map(len, {t for k in keeps.values() for t in k[1]}))))
    print('coldlink: and long texts: %d B kept as %d B' % (sum(n for n, _ in long_texts.values()), sum(len(z) for _, z in long_texts.values())))
z = {n: (len(b), (lzpack if n in part_file else deflate.pack64 if n else deflate.pack)(b)) for n, b in raw.items()}        # (both check what they give)
again = link(z)
if again != raw:
    os.remove(out)
    sys.exit('coldlink: the text or the tables moved between the two links: ' + ', '.join('%s from byte %#x' % (n or 'text',
        next((i for i, (a, b) in enumerate(zip(raw[n], again[n])) if a != b), min(len(raw[n]), len(again[n])))) for n in raw if raw[n] != again[n]))
if part_file: write_parts(z)
if own: shutil.copy(out, out + '.packs')
if own:
    # (it says that the segments it leaves behind are empty: that is meant)
    r = subprocess.run([objcopy] + [a for n in own for a in ('-R', '.late_' + n)] + [a for n in part_file for a in ('-R', '.vars_' + n)] + [out], stderr=subprocess.PIPE, text=True)
    sys.stderr.write(''.join(l for l in r.stderr.splitlines(True) if 'empty loadable segment' not in l))
    if r.returncode: sys.exit(r.returncode)
for n, (size, packed) in z.items():
    if n not in part_file: print('coldlink: %s, %d B kept as %d B' % ((n or 'text') + (' (shared)' if n in share else ' (heap)' if n in own else ''), size, len(packed)))
