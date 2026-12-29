#!/usr/bin/env bash
# V101TLB (tests only): the normal CG100+ built with CG_CODEMAP_TEST=1, which drops every TLB entry of its
# code before each OS call (lib/codemap.c), so the OS world has to take TLB misses on the add-in's pages and
# lib/codemap.S has to serve them. Writes cgos/CGOS-cmtest.g3a for tests/v101tlbtest.py; never shipped.
# `./build.sh cgos` and its CGOS.g3a are untouched (this builds a copy of cgos/ and lib/ in build-cmtest/,
# git-ignored).    tools/build-codemap-test.sh
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
export CG_CODEMAP_TEST=1
stage=$root/build-cmtest
mkdir -p "$stage/cgos"
rsync -a --delete --exclude build-cg/ --exclude '*.g3a' "$root/lib/" "$stage/lib/"
for d in src assets tools giac mpy mpy129; do rsync -a --delete "$root/cgos/$d/" "$stage/cgos/$d/"; done
cp "$root/cgos/CMakeLists.txt" "$root/cgos/parts-info.json" "$stage/cgos/"
cp "$root/build.sh" "$stage/"
mkdir -p "$stage/tools"
cp "$root/tools/selftest-sums.py" "$stage/tools/"
python3 "$root/tools/selftest-sums.py" cgos "$stage/selftest_sums.h"       # (V200SELFTEST: the same source, the same checksums)
export CG_SELFTEST_SUMS=$stage/selftest_sums.h
CG_NO_GIAC=1 "$stage/build.sh" cgos      # (giac's file is the same for every build)
cp "$stage/cgos/CGOS.g3a" "$root/cgos/CGOS-cmtest.g3a"
mkdir -p "$root/cgos/parts-cmtest"
rm -f "$root"/cgos/parts-cmtest/* "$root"/cgos/parts-cmtest/.*.CGP
cp "$stage"/cgos/.*.CGP "$root/cgos/parts-cmtest/"
ls -la "$root/cgos/CGOS-cmtest.g3a"
