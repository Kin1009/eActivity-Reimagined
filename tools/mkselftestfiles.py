#!/usr/bin/env python3
"""V200SELFTEST: the files the self-test's checks open (cgos/src/selftest_files.inc, read by selftest.c): a picture of each kind, a
document of two pages as Casio Unlocked converts a PDF, a table, notes, a script. All made here. Run it after a change: it writes the file.
The checks' screens change with them, and so do the checksums of the next build (build.sh)."""
import io, os, sys
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cudb


def picture():
    im = Image.new('RGB', (96, 60), (250, 250, 245))
    d = ImageDraw.Draw(im)
    for x in range(96): d.line((x, 0, x, 9), fill=(255 - 2 * x, 60 + x, 40 + 2 * x))
    d.ellipse((8, 16, 44, 52), fill=(220, 60, 40), outline=(0, 0, 0))
    d.polygon((56, 52, 74, 16, 92, 52), fill=(40, 90, 200))
    return im


def page(n):
    im = Image.new('RGB', (384, 260), (255, 255, 255))
    d = ImageDraw.Draw(im)
    d.rectangle((20, 16, 300, 30), fill=(0, 0, 0))
    for k in range(6): d.rectangle((20, 50 + 16 * k, 360 - 37 * ((k * n) % 5), 57 + 16 * k), fill=(90, 90, 90))
    (d.ellipse if n == 1 else d.rectangle)((150, 160, 230, 240), fill=(30, 110, 60) if n == 1 else (150, 40, 120))
    return im


def saved(im, kind, **k):
    b = io.BytesIO()
    im.save(b, kind, **k)
    return b.getvalue()


FILES = [
    ('My files\\Photo.png', saved(picture(), 'PNG', optimize=True)),
    ('My files\\Phone.jpg', saved(picture(), 'JPEG', quality=60, optimize=True)),
    ('My files\\Paper.cui', cudb.make_cui([page(1), page(2)])),
    ('My files\\Marks.csv', b'Name,Test 1,Test 2\nAda,71,84\nAlan,66,90\nEmmy,93,88\n'),
    ('My files\\Notes.txt', b'# Circular motion\nThe force points to the centre.\n- a = v^2/r\n- F = ma\n'),
    ('My files\\Sheet.md', b'## Trig\n$sin(x)^2+cos(x)^2=1$\n\n$(a)/(sin(A))=(b)/(sin(B))$\n'),
    ('demo.py', b'def sq(n):\n  return n*n\nt=0\nfor i in range(5):\n  t+=sq(i)\n  print(i,t)\n'),
]


def main():
    out = ['/* made by tools/mkselftestfiles.py: change that */']
    for i, (name, b) in enumerate(FILES):
        out.append('static uint8_t const file_%d[] = {' % i)
        out += ['    ' + ','.join(str(x) for x in b[k:k + 32]) + ',' for k in range(0, len(b), 32)]
        out.append('};')
    out.append('static struct { char const *name; uint8_t const *d; uint16_t size; } const st_files[] = {')
    out += ['    { "%s", file_%d, sizeof file_%d },' % (n.replace('\\', '\\\\'), i, i) for i, (n, b) in enumerate(FILES)]
    out.append('};')
    open(os.path.join(HERE, '..', 'cgos', 'src', 'selftest_files.inc'), 'w').write('\n'.join(out) + '\n')
    print(sum(len(b) for n, b in FILES), 'bytes in', len(FILES), 'files:', ', '.join('%s %d' % (n, len(b)) for n, b in FILES))


if __name__ == '__main__': main()
