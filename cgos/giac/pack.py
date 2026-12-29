#!/usr/bin/env python3
"""V200GIAC: CGGIAC.CGP from the giac part's linked image (tools/build-giac.sh).
    pack.py IMAGE.bin parts-info.json OUT.CGP
The file is a part file as lib/coldlink.py writes them (docs/ARCHITECTURE.md), but its one part is not packed: its image begins on the
file's second page of 4 KiB and is used where it is. Its mark is that of the interface (giac_part.h), not of a build of CG100+."""
import json, os, re, struct, sys, zlib
img, info, out = sys.argv[1:]
h = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'giac_part.h')).read()
NAME, MARK = (re.search(r'#define GIAC_PART_%s "([^"]+)"' % n, h).group(1) for n in ('FILE', 'MARK'))
info = json.load(open(info))['in_place'][NAME]
b = open(img, 'rb').read()
b += b'\0' * (-len(b) % 32)
x = y = 0
for w in struct.unpack('>%dI' % (len(b) // 4), b):
    x = x + w & 0xffffffff
    y = y + x & 0xffffffff
crc = zlib.crc32(b)
gap = b'\0' * (4096 - 128)
head = b'CGPARTS\x01' + struct.pack('>II', 4096 + len(b), 128) + MARK.encode() + info['version'].encode()[:7].ljust(8, b'\0')
head += info['title'].encode()[:31].ljust(32, b'\0') + struct.pack('>HHI', 1, 0, zlib.crc32(gap + b)) + struct.pack('>II', x, y) + b'\0' * 12
row = b'giac'.ljust(12, b'\0') + struct.pack('>5I', 4096, len(b), len(b), crc, 2)
f = head + struct.pack('>I', zlib.crc32(head + b'\0' * 4 + row)) + row + gap + b
with open(out + '.new', 'wb') as o: o.write(f)
os.replace(out + '.new', out)
print('%s: %d bytes, mark %s' % (os.path.basename(out), len(f), MARK))
