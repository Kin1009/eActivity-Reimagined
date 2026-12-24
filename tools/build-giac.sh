#!/usr/bin/env bash
# V1GIAC: CG100+ with giac behind its CAS (src/giac_fb.c), run from flash by the Casio Unlocked
# loader (cu-loader flash3, FLASH1-3). Writes cgos/CGOS-giac.g3a; `./build.sh cgos` and its
# CGOS.g3a are untouched (this builds a copy of cgos/ and lib/ in build-giac/, git-ignored).
#   tools/build-giac.sh
# A CG100+ built this way is GPL-3.0-or-later as a whole, because giac is (REPORT-v1giac.md).
# Needs (environment, with defaults):
#   CG_GIAC       khicas-cg100's giac core: `make VARIANT=light core` there -> build/light/giaccore
#                 (default: a khicas-cg100 checkout next to this one)
#   CG_TOOLCHAIN  as for build.sh: tools/get-toolchain.sh's by default
# On the calculator the file goes in as CGOS.g3a (the name the loader's "Start in CG100+" and the
# rig look for), with cu-loader flash3's mpm.bin (or later) and the 15 MB storage unlock.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if [ -z "${CG_GIAC:-}" ]; then
    for d in khicas-cg100-v1giac khicas-cg100; do   # (the first: a worktree on that branch)
        CG_GIAC=$root/../$d/build/light/giaccore; [ -f "$CG_GIAC/libgiaccore.a" ] && break
    done
fi
export CG_GIAC
[ -f "$CG_GIAC/libgiaccore.a" ] || { echo "build-giac: no $CG_GIAC/libgiaccore.a (make VARIANT=light core in khicas-cg100)"; exit 1; }
stage=$root/build-giac
mkdir -p "$stage/cgos"
rsync -a --delete --exclude build-cg/ --exclude '*.g3a' "$root/lib/" "$stage/lib/"
for d in src assets tools mpy mpy129; do rsync -a --delete "$root/cgos/$d/" "$stage/cgos/$d/"; done
cp "$root/cgos/CMakeLists.txt" "$stage/cgos/"
cp "$root/build.sh" "$stage/"
# (build.sh's build id comes from git in build-giac/, i.e. this tree's branch and commit)
"$stage/build.sh" cgos
cp "$stage/cgos/CGOS.g3a" "$root/cgos/CGOS-giac.g3a"
ls -la "$root/cgos/CGOS-giac.g3a"
