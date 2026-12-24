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
for d in src assets tools mpy mpy129; do rsync -a --delete "$root/cgos/$d/" "$stage/cgos/$d/"; done
cp "$root/cgos/CMakeLists.txt" "$stage/cgos/"
cp "$root/build.sh" "$stage/"
"$stage/build.sh" cgos
cp "$stage/cgos/CGOS.g3a" "$root/cgos/CGOS-cmtest.g3a"
ls -la "$root/cgos/CGOS-cmtest.g3a"
