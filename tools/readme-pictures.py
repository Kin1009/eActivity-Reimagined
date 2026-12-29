#!/usr/bin/env python3
"""The README's pictures, all of them again from this checkout, in one command. -> docs/img
    CG100_OS=~/os-2.20.bin python3 tools/readme-pictures.py [NAME ...]        (default: all, and what no page shows any more is deleted)
It builds the simulator, presses the keys below from HOME, and enlarges each screen 4 times pixel by pixel, so a browser only
ever makes it smaller and it stays sharp. The first picture (calculator) is rendered from our 3D model of the fx-CG100, which
isn't in the repository: CG_MODEL is its folder, BLENDER the program. Without them the picture that is there stays.
Look at every picture afterwards: the script can't tell whether a screen says the right thing."""
import io, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = ROOT + '/docs/img'
MODEL = os.path.expanduser(os.environ.get('CG_MODEL', '~/dev/casio-unlocked/render'))
BLENDER = os.path.expanduser(os.environ.get('BLENDER', '~/apps/blender-5.3.1-linux-x64/blender'))
U = 'Casio Unlocked'                                        # the theme: the installer's and the site's black, white and red

KEY = dict(zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ', 'XTT FRAC SQRT POW SQUARE EXP COMMA SIN COS TAN LPAR RPAR 7 8 9 4 5 6 MUL DIV 1 2 3 PLUS MINUS 0'.split()))
word = lambda s: ' '.join(KEY[c] if c != ' ' else 'DOT' for c in s.upper())
find = lambda s: 'CATALOG ' + word(s) + ' EXE '             # HOME's search
cat = lambda s: 'SHIFT CATALOG ' + word(s) + ' EXE '        # Calculate's Catalog
Y = 'ALPHA MINUS '
INT = 'EXE ' + cat('integrate') + 'XTT SQUARE SIN XTT RPAR RPAR EXE'
FIND = 'stationary points'                                   # the question of the second section: y = x^3 - 6x^2 + 9x
CURVE = 'XTT POW 3 RIGHT MINUS 6 XTT SQUARE PLUS 9 XTT EXE'
SURFACE = '9 OK 2 COS 2 XTT RPAR PLUS COS 2 ' + Y + 'RPAR EXE NEXTTAB OK OK LEFT'
CODE = b'''import statistics as st
marks = [54, 61, 67, 72, 86]
sd = st.stdev(marks)
print("mean", st.mean(marks))
print("sd", round(sd, 2))
'''
PAGE = b'= letters\n= factor(x^3-6x^2+9x)\n= integrate(x*e^(2x),x)\n'
SHOTS = {  # name: (keys from HOME, theme, files in the storage)
    'answer': (INT, U, None),
    'working': (INT + ' TOOLS 5', U, None),
    'question': (find(FIND) + CURVE + ' EXE EXE EXE' + ' DOWN' * 3, U, None),
    'subjects': (find('my subjects'), U, None),
    'cas': ('SHIFT CATALOG ' + word('cas') + ' OK 2', U, {'My files/CAS.md': PAGE}),
    'titration': (find('titration curve') + 'DOWN DOT 1 EXE 2 5 EXE DOWN DOWN DOT 1 EXE NEXTTAB TOOLS 1', U, None),
    'graph': ('5 MINUS XTT POW 3 RIGHT PLUS 3 XTT EXE NEXTTAB EXE TOOLS 2 1', U, None),
    'python': ('POW', U, {'module.py': CODE}),
    'unit-circle': (find('unit circle'), U, None),
    'files': ('SQRT DOWN DOWN OK OK', U, 'notes'),
    'home-light': ('', 'Light', None),
    'home-dark': ('', 'Dark', None),
    'home-femboy': ('', 'Femboy Dark', None),
    'home-syrup': ('', 'Syrup', None),
}


def moving():
    """the two animations: name -> [(keys from HOME, how long it stands, ms)]"""
    steps, keys = [('', 700)], 'CATALOG'
    steps.append((keys, 400))
    for c in FIND: keys += ' ' + word(c); steps.append((keys, 90))
    steps[-1] = (keys, 1300); keys += ' EXE'; steps.append((keys, 1100))
    for k in CURVE.split()[:-1]: keys += ' ' + k; steps.append((keys, 170))
    steps[-1] = (keys, 600)
    for ms in (350, 350, 500, 2600): keys += ' EXE'; steps.append((keys, ms))
    for ms in (250, 250, 4500): keys += ' DOWN'; steps.append((keys, ms))
    return {'solve': steps, 'graph3d': [(SURFACE + ' LEFT' * i, 80) for i in range(36)]}     # 36 steps are a whole turn, about as fast as the calculator's


def screen(keys, theme=U, files=None):
    import v200animlib as A                                 # (main has imported it: it sets signals)
    from PIL import Image
    if files == 'notes':                                    # three notes of our own, beside the model
        d = MODEL + '/mynotes/CUDB'
        if not os.path.isdir(d): return None
        files = {'CUDB/' + f: open(d + '/' + f, 'rb').read() for f in os.listdir(d)}
    r = A.run(keys, 0, theme, files=files, SIM_CASHOME='1' if files and 'My files/CAS.md' in files else '0')
    if r.rc: sys.exit('the simulator stopped (%d) at: %s\n%s' % (r.rc, keys, r.err[-400:]))
    im = Image.open(io.BytesIO(r.raw)).convert('RGB')
    assert im.size == (396, 224), im.size
    return im


def render():
    """in Blender: one calculator each, the background clear"""
    import bpy, math
    from mathutils import Vector
    model, out = sys.argv[sys.argv.index('--') + 1:][:2]
    sys.argv = sys.argv[:sys.argv.index('--') + 1] + ['x', 'hero', '100', '192']
    G = {}
    exec(open(model + '/stage.py').read().split("S={'evenend'")[0], G)
    r, rig, cam, co, look = (G[k] for k in ('r', 'rig', 'cam', 'co', 'look'))
    glass = bpy.data.materials['glass'].node_tree.nodes
    energy = {n: bpy.data.objects[n].data.energy for n in ('spot', 'soft')}
    bpy.data.objects['soft'].visible_glossy = False         # no shine over what the display says
    r.resolution_x, r.resolution_y, cam.sensor_fit, cam.lens, rig.rotation_mode = 1200, 1300, 'VERTICAL', 100, 'YXZ'
    glass['POWER'].outputs[0].default_value = 1.05
    for name, yaw, light in (('left', 27, 1.1), ('middle', 0, 1.5), ('right', -27, 1.1)):
        rig.rotation_euler = [math.radians(v) for v in (-7, yaw, 0)]
        to = rig.rotation_euler.to_matrix() @ Vector((0, (920 - 560) * 8.8 / 862, .78))
        for n, k in (('spot', light), ('soft', light * .75)): bpy.data.objects[n].data.energy = energy[n] * k
        look(co, to + Vector((0, 0, 38)), to)
        glass['SCREEN'].image.filepath = '%s/%s-screen.png' % (out, name); glass['SCREEN'].image.reload()
        r.filepath = '%s/%s.png' % (out, name); bpy.ops.render.render(write_still=True)


def calculator():
    from PIL import Image, ImageChops, ImageDraw
    if not (os.path.exists(MODEL + '/calc.blend') and os.path.exists(BLENDER)): return print('calculator: no model here, the picture stays')
    W, H = 2000, 960
    with tempfile.TemporaryDirectory() as d:
        for n, k in (('left', SHOTS['working'][0]), ('middle', ''), ('right', SURFACE)): screen(k).save('%s/%s-screen.png' % (d, n))
        subprocess.run([BLENDER, '-b', MODEL + '/calc.blend', '--python', os.path.abspath(__file__), '--', MODEL, d], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        im = Image.new('RGBA', (W, H), (0, 0, 0, 255))
        for n, size, x, y in (('left', .84, 385, 150), ('right', .84, 1615, 150), ('middle', 1, 1000, 30)):
            c = Image.open('%s/%s.png' % (d, n)).convert('RGBA')
            c = c.crop((0, c.getbbox()[1], c.width, c.height)).resize((round(c.width * size), round((c.height - c.getbbox()[1]) * size)), Image.LANCZOS)
            im.alpha_composite(c.crop((max(0, c.width // 2 - x), 0, c.width, min(c.height, H - y))), (max(0, x - c.width // 2), y))
    dark = Image.linear_gradient('L').resize((W, 260)).point(lambda v: round(255 * (v / 255) ** 1.3))      # the keys go down into the dark
    im.paste((0, 0, 0, 255), (0, H - 260), dark)
    a = Image.new('L', (W * 2, H * 2), 0); ImageDraw.Draw(a).rounded_rectangle((0, 0, W * 2 - 1, H * 2 - 1), 48, 255)
    im.putalpha(a.resize((W, H), Image.LANCZOS))            # round corners: on GitHub's light page it is a black card
    im.save(OUT + '/calculator.webp', quality=88, method=6)


def main(names):
    sys.path.insert(0, ROOT + '/cgos/tests')
    import v200animlib                                      # noqa: F401
    from PIL import Image
    subprocess.run([ROOT + '/cgos/sim/build.sh'], check=True)
    os.makedirs(OUT, exist_ok=True)
    want = names or ['calculator', *SHOTS, *moving()]
    with ThreadPoolExecutor(16) as ex:
        for n, im in zip([n for n in SHOTS if n in want], ex.map(lambda n: screen(*SHOTS[n]), [n for n in SHOTS if n in want])):
            if im: im.resize((1584, 896), Image.NEAREST).quantize(256, dither=0).save('%s/%s.png' % (OUT, n), optimize=True)
            else: print(n + ': its notes are not here, the picture stays')
        for n, steps in moving().items():
            if n not in want: continue
            f = [im.resize((792, 448), Image.NEAREST).quantize(128, dither=0) for im in ex.map(lambda s: screen(s[0]), steps)]
            f[0].save('%s/%s.gif' % (OUT, n), save_all=True, append_images=f[1:], duration=[ms for _, ms in steps], loop=0, optimize=True, disposal=1)
    if 'calculator' in want: calculator()
    if not names:
        text = open(ROOT + '/README.md').read()
        for f in sorted(os.listdir(OUT)):
            if 'docs/img/' + f not in text: os.remove(OUT + '/' + f); print('deleted, not in README.md:', f)
    for f in sorted(os.listdir(OUT)): print('%-22s %6d KB' % (f, os.path.getsize(OUT + '/' + f) // 1024))


if __name__ == '__main__': render() if '--' in sys.argv else main(sys.argv[1:])
