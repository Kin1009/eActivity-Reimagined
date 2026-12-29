"""V110DYNA: the smallest zlib stream we can make, for the pictures and texts packed into CGOS.g3a (2 MiB at most).
7-Zip's deflate encoder is 5 to 10 % smaller than zlib -9 and unpacks the same way (inflate.c), at the same speed.
Without 7z the stream is zlib's own: it works the same, the add-in is about 10 KB bigger."""
import os, shutil, struct, subprocess, sys, tempfile, zlib
sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tools'))
try: import cgcache
except ImportError: cgcache = None              # (this file alone, copied somewhere: tests/v200qpicstest.py)

def kept(kind, raw, make):
    """what was packed before, in any checkout, is taken again (tools/cgcache.py): 7-Zip takes seconds for each"""
    if not cgcache: return make(raw)
    exe = shutil.which('7z') or shutil.which('7za')
    return cgcache.cached(kind, [raw, cgcache.program(__file__), zlib.ZLIB_RUNTIME_VERSION.encode(), cgcache.program(exe) if exe else b''], lambda: make(raw))

def pack(raw):
    best = kept('deflate', bytes(raw), pack_now)
    assert zlib.decompress(best) == bytes(raw)
    return best
def pack64(raw): return kept('deflate64', bytes(raw), pack64_now)

def pack_now(raw):
    best = zlib.compress(raw, 9)
    for strat in range(4):
        for mem in range(5, 10):
            c = zlib.compressobj(9, zlib.DEFLATED, 15, mem, strat)
            best = min(best, c.compress(raw) + c.flush(), key=len)
    exe = shutil.which('7z') or shutil.which('7za')
    if not exe:
        print('deflate.py: no 7z: zlib streams, about 10 KB bigger in all', file=sys.stderr)
        return best
    with tempfile.TemporaryDirectory() as t:
        src = os.path.join(t, 'raw')
        open(src, 'wb').write(raw)
        for fb in (32, 64, 128, 258):
            gz = os.path.join(t, '%d.gz' % fb)
            subprocess.run([exe, 'a', '-tgzip', '-mx=9', '-mfb=%d' % fb, '-mpass=15', gz, src], check=True, stdout=subprocess.DEVNULL)
            g = open(gz, 'rb').read()
            at = g.index(b'\0', 10) + 1 if g[3] & 8 else 10        # (the gzip header, with its file name)
            best = min(best, b'\x78\xda' + g[at:-8] + struct.pack('>I', zlib.adler32(raw)), key=len)
    assert zlib.decompress(best) == raw
    return best

def pack64_now(raw):
    """for the late packs, which only our own zinflate_late unpacks: Deflate64 (matches from 64 KB back, not 32) if that is smaller,
    marked by 9 in the first byte."""
    best = pack(raw)
    exe = shutil.which('7z') or shutil.which('7za')
    if not exe or len(raw) < 32768: return best
    with tempfile.TemporaryDirectory() as t:
        src = os.path.join(t, 'raw')
        open(src, 'wb').write(raw)
        for fb in (64, 128, 192, 257):
            z = os.path.join(t, '%d.zip' % fb)
            subprocess.run([exe, 'a', '-tzip', '-mm=Deflate64', '-mx=9', '-mfb=%d' % fb, '-mpass=15', z, src], check=True, stdout=subprocess.DEVNULL)
            b = open(z, 'rb').read()
            if struct.unpack_from('<H', b, 8)[0] != 9: continue                 # (kept some other way)
            n, x = struct.unpack_from('<2H', b, 26)
            size = struct.unpack_from('<I', b, b.index(b'PK\1\2') + 20)[0]
            assert subprocess.check_output([exe, 'e', '-so', z]) == raw
            best = min(best, b'\x79\x18' + b[30 + n + x:30 + n + x + size] + struct.pack('>I', zlib.adler32(raw)), key=len)
    return best
