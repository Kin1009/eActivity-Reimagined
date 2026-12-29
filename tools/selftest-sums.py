#!/usr/bin/env python3
"""V200SELFTEST: the self-test's checksums (cgos/src/selftest.h): what each compared screen is, by the PC simulator, for the add-in built
from the same source. build.sh runs it before CG100+ is compiled.

    tools/selftest-sums.py cgos OUT.h       writes OUT.h (only if it changed)

The simulator needs CASIO's OS image ($CG100_OS, else ~/dev/cg100/os-images/os-2.20.bin) for its fonts. Without it OUT.h has no
checksums, and System > Version > Self-test says that this build has none. The simulator is one of its own (cgos/sim/build-st), and what
it said is kept in ~/.cache/cg100-selftest under the hash of all that goes in: a build with nothing changed waits for none of it.
CG_SELFTEST_SUMS=FILE: this file instead (tests/v200selftest.py: a build with a fault, and the checksums of the one without)."""
import concurrent.futures, fcntl, hashlib, json, os, re, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OS_IMAGE = os.environ.get('CG100_OS') or os.path.expanduser('~/dev/cg100/os-images/os-2.20.bin')
CACHE = os.path.join(os.environ.get('XDG_CACHE_HOME') or os.path.expanduser('~/.cache'), 'cg100-selftest')


def inputs(app):
    for top in ('src', 'assets', 'sim', 'mpy', 'mpy129'):
        for folder, sub, names in os.walk(os.path.join(app, top)):
            sub[:] = sorted(d for d in sub if not d.startswith('build') and d != '__pycache__')
            for n in sorted(names):
                if n.endswith(('.c', '.h', '.inc', '.png', '.py', '.sh', '.S', '.txt', '.def')):
                    yield os.path.join(folder, n)


def key(app):
    h = hashlib.sha256(b'3')
    for f in [*inputs(app), OS_IMAGE]:
        h.update(os.path.basename(f).encode() + b'\0' + hashlib.sha256(open(f, 'rb').read()).digest())
    return h.hexdigest()[:32]


def wanted(app):
    """[(name, how many screens are compared)]"""
    s = open(os.path.join(app, 'src/selftest_checks.inc')).read()
    return [(n, k.count('@')) for n, k in re.findall(r'^\{ "((?:[^"\\]|\\.)*)", \w+, "((?:[^"\\]|\\.)*)" \},', s, re.M)]


def env(**more):
    e = {k: v for k, v in os.environ.items() if not k.startswith(('SIM_', 'CG_'))}
    return {**e, 'CG100_OS': OS_IMAGE, **more}


def run_check(sim, i, **more):
    e = env(SIM_SELFTEST=str(i), **more)
    r = subprocess.run([sim], env=e, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=300)
    return [int(x, 16) for x in re.findall(rb'^ST \d+ ([0-9a-f]{8})$', r.stdout, re.M)]


def make(app):
    sim = os.path.join(app, 'sim/build-st/sim')
    # (it is part of the add-in's build: the same place and as many jobs, ../tools/cgcache.py)
    place = {k: v for k, v in os.environ.items() if k in ('CG_SLOT', 'CG_CPU', 'SIM_JOBS')}
    r = subprocess.run([os.path.join(app, 'sim/build.sh')], env=env(SIM_OUT='build-st', **place), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.exit('selftest-sums.py: the simulator does not build\n' + r.stdout.decode(errors='replace')[-3000:])
    checks = wanted(app)
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('CG_JOBS', 8))) as ex:
        # (OS 02.00: its HOME has one app less; its fonts are 02.20's, byte for byte: src/osfont.c)
        both = [list(ex.map(lambda i: run_check(sim, i, SIM_OSVER=v), range(len(checks)))) for v in ('02.20', '02.00')]
    for sums in both:
        for (name, n), got in zip(checks, sums):
            if len(got) != n:
                sys.exit(f'selftest-sums.py: "{name}" ended after {len(got)} of its {n} screens')
    return [[x for s in sums for x in s] for sums in both]


def main():
    app, out = os.path.join(ROOT, sys.argv[1]), sys.argv[2]
    version = json.load(open(os.path.join(app, 'parts-info.json')))['version']
    if os.environ.get('CG_SELFTEST_SUMS'):
        text = open(os.environ['CG_SELFTEST_SUMS']).read()
    else:
        sums = [], []
        if os.path.exists(OS_IMAGE):
            os.makedirs(CACHE, exist_ok=True)
            kept = os.path.join(CACHE, key(app) + '.json')
            os.makedirs(os.path.join(app, 'sim/build-st'), exist_ok=True)
            with open(os.path.join(app, 'sim/build-st/.lock'), 'w') as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                if os.path.exists(kept):
                    sums = json.load(open(kept))
                else:
                    sums = make(app)
                    with open(kept + f'.{os.getpid()}', 'w') as f:
                        json.dump(sums, f)
                    os.replace(kept + f'.{os.getpid()}', kept)
        else:
            print('selftest-sums.py: no OS image: this build\'s self-test has no checksums')
        flat, old = sums
        pairs = ', '.join(f'{{ {i}, 0x{b:08x} }}' for i, (a, b) in enumerate(zip(flat, old)) if a != b)
        text = (f'/* made by tools/selftest-sums.py */\n#define ST_VERSION "{version}"\n#define ST_NSUMS {len(flat)}\n'
                f'static uint32_t const st_sums[] = {{ {", ".join(f"0x{x:08x}" for x in flat) or "0"} }};\n'
                f'#define ST_N200 {pairs.count("{")}\nstatic uint32_t const st_sums200[][2] = {{ {pairs or "{ 0, 0 }"} }};     /* OS 02.00, where it differs */\n')
    if not os.path.exists(out) or open(out).read() != text:
        with open(out, 'w') as f:
            f.write(text)
    print('selftest-sums.py:', re.search(r'ST_NSUMS (\d+)', text)[1], 'screens')


if __name__ == '__main__':
    main()
