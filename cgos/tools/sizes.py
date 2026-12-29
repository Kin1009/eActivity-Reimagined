#!/usr/bin/env python3
"""V200SIZE: what takes the space in a build, by app: code, tables, pictures and text, and what of the storage that is.
    cgos/tools/sizes.py [BUILD_FOLDER] [--files]        (cgos/build-cg)
--files: by source file instead. Read from the linker's map, the symbols (with the source file that link-time optimisation kept) and parts.json.
In the core a byte is a byte of storage and of RAM. In a part it is one of RAM while the part is open; "storage" is its share of the packed file."""
import bisect, collections, json, os, re, shutil, struct, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
KINDS = 'code', 'tables', 'pictures', 'text'
# the first that matches a source file's name (without its ending) is its app
APPS = [
    ('Formula forms', r'x_(formula|freebody|statnotes).*'), ('Solve a Question', r'x_(?!basen).*|qpics'),
    ('Symbolic maths', r'cas.*|shortcall|giac_fb'), ('giac', r'giac.*|libgiac.*|libustl.*|libtommath.*|libsupc.*'), ('GCSE Maths', r'sci_gcse.*|gcse.*'),
    ('Chemistry, Biology, Physics', r'sci.*'), ('Computer Science', r'cs|cs_.*|x_basen'), ('Discrete', r'dm|dm_.*'), ('Geometry', r'geom.*|cards'), ('Financial', r'fin.*'),
    ('Python 1.29', r'mpy129'), ('Python 1.9.4', r'mpy'), ('Python app', r'py.*'),
    ('HOME, search, start', r'home.*|catalog.*|onboard.*|boot.*|menuanim|animstep|main|hs_.*|exam.*|board|offhook_bin|oshook|offfx|offstyle|psanim.*|powertime|keepscr'),
    ('Settings, System, themes', r'settings.*|sysapp|theme.*|country.*|advanced|website|batt.*|batlog|elog|femboy|lang.*|syrup.*|tint.*'),
    ('Database, My files', r'database.*|db.*|cudb.*|inflate|usblink|tlog|capture|save'),
    ('Graph & Table', r'gt_.*|gt'), ('3D Graph, Conics', r'g3d.*|conic.*'), ('Statistics, Distribution', r'stat.*|dist.*|sm_.*|fn_stat|recur.*'),
    ('Spreadsheet, Matrix, Vector, List', r'sheet.*|matrix.*|list.*|mat.*|vec.*'), ('Equation, Inequality', r'eq.*|ineq.*|numineq.*|solver.*|simult.*|poly.*'),
    ('Probability Simulator', r'probsim.*|ps_.*'), ('Calculate, input, answers', r'calc.*|math2d|eval.*|fn.*|popup.*|vars|undo|caret|hist.*|bigint|base.*|exact.*|key.*|busy|ask.*|solve.*'),
    ('Pictures of all apps', r'packed_assets|.*assets.*'), ('Fonts', r'font.*|osfont.*|namefont.*'), ('Packed text, names of the parts', r'cold_z'),
    ('Add-in base, gint, C library', r'.*')]
PICTURE = re.compile(r'^_(lz|z|img|pal|pic|pics|icon|badge|png|art)_|_z$|(sprites?|icons?|bitmap|_art|_rows|_masks|_bits|pics|badges|palettes?|spr)$')


def app(f): return next(a for a, r in APPS if re.fullmatch(r, f))


def tool(b, n):
    """a tool of the compiler that made the build in b, or None: a machine that has the build but not the compiler"""
    m = re.search(r'^CMAKE_NM:\w+=(.*)nm$', open(b + '/CMakeCache.txt').read(), re.M)
    for p in ([m[1] + n] if m else []) + [shutil.which('sh-elf-' + n)]:
        if p and os.path.exists(p): return p


def globals_(elf):
    """{name: address} and {section: (address, bytes)} of a 32-bit ELF file, high byte first: without any tool"""
    d = open(elf, 'rb').read()
    at, size, n, names = struct.unpack_from('>I10xHHH', d, 32)
    s = [struct.unpack_from('>10I', d, at + i * size) for i in range(n)]
    text = lambda a: d[a:d.index(b'\0', a)].decode('latin-1')
    table = next(x for x in s if x[1] == 2)
    syms = (struct.unpack_from('>IIIBBH', d, table[4] + i) for i in range(0, table[5], 16))
    return {text(s[table[6]][4] + x[0]): x[1] for x in syms}, {text(s[names][4] + x[0]): (x[3], d[x[4]:x[4] + x[5]]) for x in s if x[1] == 1}


def kind(section, name=''):
    if section.startswith(('.text', '.pretext', '.init', '.fini')): return 'code'
    if '.str' in section: return 'text'
    if PICTURE.search(name.split('.')[0]) or section.startswith('.rodata.') and PICTURE.search('_' + section[8:].split('.')[0]): return 'pictures'
    return 'tables'


def measure(b):
    """[(file of the build, source file, kind, bytes)] of the build in folder b, in bytes of memory"""
    m = open(b + '/cgos.map').read()
    m = re.sub(r'\n +(0x[0-9a-f]+ +0x)', r' \1', m[m.index('Linker script and memory map'):])
    parts = {n: p for p, ns in re.findall(r'/\* PART (\S+) (\S+) \*/', open(b + '/cold.ld').read()) for n in ns.split(',')}
    elf = b + ('/cgos.packs' if os.path.exists(b + '/cgos.packs') else '/cgos')
    syms = []
    nm = tool(b, 'nm')          # (without it, what was link-time optimised is one row, "ltrans")
    for l in subprocess.run([nm, '-S', '-l', elf], capture_output=True, text=True).stdout.splitlines() if nm else []:
        s = re.match(r'(\w+) (\w+) \w (\S+)(?:\t(.*):\d+)?$', l)
        if s and int(s[2], 16): syms.append((int(s[1], 16), int(s[2], 16), s[3], s[4]))
    syms.sort()
    starts = [s[0] for s in syms]
    r, out, ends, inputs = collections.Counter(), '', {}, []
    for l in m.splitlines():
        o = re.match(r'(\.\S+)', l)
        if o: out = o[1]
        z = re.match(r'\.\S+ +0x([0-9a-f]+) +0x([0-9a-f]+)', l)
        if z: ends[out] = int(z[1], 16) + int(z[2], 16)
        x = re.match(r' (\.\S+|COMMON) +0x([0-9a-f]+) +0x([0-9a-f]+) (.+)$', l)
        if not x or out.startswith(('.debug', '.bss', '.vars', '.gint_bss', '.stab', '.comment')) or 'bss' in x[1] or x[1] == 'COMMON': continue
        at, n, obj = int(x[2], 16), int(x[3], 16), x[4]
        if at and n: inputs.append((at, n, obj, out, x[1]))
    # (texts that are the same are one: the map gives an object all it had before that. What it has ends where the next begins)
    inputs.sort(key=lambda x: x[0])
    for i, (at, n, obj, out, section) in enumerate(inputs):
        n = min(n, ends.get(out, at + n) - at, *(inputs[i + 1][0] - at for _ in 'x' if i + 1 < len(inputs) and inputs[i + 1][3] == out))
        if n <= 0: continue
        where = parts.get(out[6:]) if out.startswith('.late_') else None
        if out.startswith('.late_') and not where: continue          # (packed: its bytes are in cold_z)
        where = where or 'CGOS.g3a'
        lib = re.match(r'.*?([^/]+)\.a\((.+)\)$', obj)
        name = 'mpy129' if '/mpy129/' in obj else 'mpy' if '/mpy/' in obj else lib[1] if lib else re.sub(r'(\.c|\.S)?\.(obj|o)$', '', obj.rsplit('/', 1)[-1])
        left = n
        if 'ltrans' in obj:             # link-time optimised: whose it is only the symbols know
            i = bisect.bisect_left(starts, at)
            end = at
            while i < len(syms) and syms[i][0] < at + n:
                a, z, s, f = syms[i]
                i += 1
                if a < end: continue
                z = min(z, at + n - a)
                end, left = a + z, left - z
                r[where, re.sub(r'\.\w+$', '', f.rsplit('/', 1)[-1]) if f else 'ltrans', kind(section, s), out] += z
            name = 'ltrans'
        s = syms[bisect.bisect_left(starts, at)][2] if bisect.bisect_left(starts, at) < len(syms) else ''
        if left > 0: r[where, name, kind(section, s), out] += left
    return r


def table(b, files=False):
    """(rows, sizes): rows [(name, {kind: bytes}, bytes of storage)], sizes {file: bytes}"""
    r = measure(b)
    j = json.load(open(b + '/parts/parts.json'))
    size = {p['file']: p['size'] for p in j['parts']}
    core = b + '/cgos.bin'
    size = {'CGOS.g3a': os.path.getsize(core) + 0x7000 + 4, **size}
    packed = {}                         # {pack: packed bytes for each of memory}
    for p in j['parts']:
        d = open(b + '/parts/' + p['file'], 'rb').read()
        for i in range(int.from_bytes(d[64:66], 'big')):
            row = d[96 + 32 * i:128 + 32 * i]
            packed['.late_' + row[:12].rstrip(b'\0').decode()] = int.from_bytes(row[16:20], 'big') / int.from_bytes(row[20:24], 'big')
    rows = {}
    for (where, name, k, out), n in r.items():
        x = rows.setdefault(name if files else app(name), [dict.fromkeys(KINDS, 0), 0])
        x[0][k] += n
        x[1] += n * packed.get(out, 1)
    return sorted(((a, k, round(z)) for a, (k, z) in rows.items()), key=lambda x: -x[2]), size


def main():
    a = [x for x in sys.argv[1:] if not x.startswith('-')]
    b = os.path.abspath(a[0]) if a else os.path.normpath(HERE + '/../build-cg')
    main_print(*table(b, '--files' in sys.argv))


def main_print(rows, size):
    print('%-36s %9s %9s %9s %9s %11s' % ('', *KINDS, 'storage'))
    for n, k, z in rows: print('%-36s %9d %9d %9d %9d %11d' % (n, *(k[x] for x in KINDS), z))
    print('%-36s %9d %9d %9d %9d %11d' % ('all of it', *(sum(k[x] for _, k, _ in rows) for x in KINDS), sum(z for *_, z in rows)))
    print()
    for f, n in size.items(): print('%-14s %9d' % (f, n))
    print('%-14s %9d' % ('together', sum(size.values())))


if __name__ == '__main__':
    try: main()
    except BrokenPipeError: sys.stderr.close()
