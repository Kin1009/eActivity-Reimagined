#!/usr/bin/env python3
"""V110GEOM: Geometry's tool pictures (the tab at the top right of a Tools submenu and of the drawing
screen while a tool is on), cut from OS 02.20 frames (the scrape's Geometry/survey2/tab0/tools/N>/i):
44 x 40 each, one under the other in assets/geom_icons.png, in geom.c's tool order.
Then Grasp's hand (XTT) from tests/v101geom_ref/grasp.png (cgemu, V110GEOM).
Run: python3 tools/geom_icons.py ~/dev/cg100/emu/ref/scrape/frames"""
import sys, os
from PIL import Image
FR = ['c566e9ff', 'a9277b44', '84cc1c1a', 'f7a47529', '44232d7', 'c55cd833', '67bfc740', '49aa7678',
      '87e85b', 'ae9ee282', '6934a162', '5f8b12b6', '57095cae', 'e537d3f0', '4a594841',
      'ed6352b9', '8beb81b8', '2a06a0f7', '990c94bd', '94d87450', 'acc5ea6e',
      '737dc883', 'cec1d09f', '76254c0b', 'd3942867', '5d967553', 'e02fa93', '4b1f24fa', 'd854eed4',
      '519edd41', 'c2a54b6d', 'e1277cbd', '4a7bcdc9', 'a223e20c', 'c8913b9d']
HERE = os.path.dirname(os.path.abspath(__file__))
paths = [os.path.join(sys.argv[1], f + '.png') for f in FR] + [os.path.join(HERE, '..', 'tests', 'v101geom_ref', 'grasp.png')]
out = Image.new('RGB', (44, 40 * len(paths)), 'white')
for i, p in enumerate(paths):
    im = Image.open(p).convert('RGB')
    out.paste(im.crop((340, 25, 384, 65)), (0, 40 * i))
out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'geom_icons.png'))
