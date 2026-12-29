#!/usr/bin/env python3
"""V200CORE: parts.json for the installer: the add-in and its part files with their sizes and SHA-256.
    partsjson.py build-cg/parts/parts.json CGOS.g3a BUILD_ID OUT      (build.sh, in the add-in's folder)
It says how large the core is, of the most it may be (ROM_K in the add-in's CMakeLists.txt; a build that runs from flash has no such limit),
and its parts. It ends in an error when the add-in's mark (CGSET:) and the parts' are not the same."""
import hashlib, json, os, re, sys
src, g3a, build, out = sys.argv[1:]
def digest(f): b = open(f, 'rb').read(); return {'size': len(b), 'sha256': hashlib.sha256(b).hexdigest()}
j = json.load(open(src))
marks = re.findall(rb'CGSET:([0-9a-f]{8})', open(g3a, 'rb').read())
if marks != [j['set'].encode()]: sys.exit('partsjson: %s has the marks %s, the parts %s' % (g3a, marks, j['set']))
# (those that are used in place: files with a mark of their own, which fit more than one build. Only what is there: they need a library that not
# everybody who builds this has)
for f, info in json.load(open('parts-info.json')).get('in_place', {}).items() if os.path.exists('parts-info.json') else ():
    if os.path.exists(f): j['parts'].append(dict(info, file=f, mark=open(f, 'rb').read(24)[16:].decode()))
for p in j['parts']: p.update(digest(p['file']))
core = digest(g3a)
# ("listed": false: one that is being made. It is built and tested, and no installer is told of it)
unlisted = [p for p in j['parts'] if not p.pop('listed', True)]
json.dump({'format': j['format'], 'version': j['version'], 'build': build, 'set': j['set'], 'core': dict({'file': g3a}, **core), 'parts': [p for p in j['parts'] if p not in unlisted]}, open(out, 'w'), indent=1)
k = re.search(r'ROM_K (\d+)', open('CMakeLists.txt').read())
most = (int(k.group(1)) + 28) * 1024 if k else 0            # (28 KiB: the file's header and icons)
parts = sum(p['size'] for p in j['parts'])
print('core %s: %d bytes%s' % (g3a, core['size'], ', %d left of %d' % (most - core['size'], most) if core['size'] <= most else ' (from flash)'))
print('parts: %d bytes in %d files (%s)' % (parts, len(j['parts']), ', '.join('%s %d' % (p['file'], p['size']) for p in j['parts'])))
if unlisted: print('not in %s: %s' % (out, ', '.join(p['file'] for p in unlisted)))
print('together %d bytes of storage' % (core['size'] + parts))
