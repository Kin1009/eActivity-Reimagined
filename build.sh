#!/usr/bin/env bash
# ./build.sh <addin-folder> [extra fxsdk args]     e.g. ./build.sh demo
# Builds <folder>/<Name>.g3a.
# The toolchain (sh-elf-gcc, fxSDK, gint-cu): $CG_TOOLCHAIN, else $CG100_TOOLCHAIN, else where tools/get-toolchain.sh
# puts it (~/.local/share/cg100-toolchain). A build folder set up for another toolchain is started again (CMake keeps
# the compiler's path). lib needs gint-cu's page-table miss handler (lib/codemap.c); any other gint is refused.
set -e
TC=${CG_TOOLCHAIN:-${CG100_TOOLCHAIN:-$HOME/.local/share/cg100-toolchain}}
[ -x "$TC/bin/fxsdk" ] || { echo "build.sh: no toolchain in $TC. Get it with tools/get-toolchain.sh (Linux x86_64)," >&2
  echo "or point CG_TOOLCHAIN at one (docs/DEVELOPING.md)." >&2; exit 1; }
TC=$(cd "$TC" && pwd -P)
export PATH=$TC/bin:$PATH
cd "$(dirname "$0")/${1:?usage: ./build.sh <addin-folder>}"
# one build at a time on this computer, whichever checkouts they are in (CG_BUILDS; 0: as many as come), with as many jobs as CPUs are free
# (tools/cgcache.py; CG_JOBS): more at once only wait for each other and make the suites run out of time
[ -n "${CG_SLOT:-}" ] || exec python3 ../tools/cgcache.py run build "${CG_BUILDS:-1}" ../build.sh "$@"
shift
if [ -x ./build.sh ]; then TC="$TC/bin/sh-elf-" exec ./build.sh "$@"; fi    # V210CG50: cg50/ has no gint and its own way
if [ -f build-cg/CMakeCache.txt ] && ! grep -q "=$TC/" build-cg/CMakeCache.txt; then
    rm -rf build-cg
fi
# A new gint in the toolchain, or CG_CLEAN=1 (the chain's merges): everything is made again (build-cg/lto can stay: GCC compares
# the code itself before it uses a part again)
gint=$TC/share/fxsdk/sysroot/sh3eb-elf/lib/libgint-cg.a
if [ -d build-cg ] && { [ -n "${CG_CLEAN:-}" ] || { [ -f "$gint" ] && [ "$gint" -nt build-cg/CMakeCache.txt ]; }; }; then
    find build-cg -mindepth 1 -maxdepth 1 ! -name lto -exec rm -rf {} +
fi
# RIG1: the build id (branch, commit, time) that lib/remote.c answers "ver" with,
# and that the rig finds in the file as CGBUILD:<id>
# ccache (22 Dec): a rebuild after an edit takes seconds; every worktree and the cmtest copy share the cache.
if command -v ccache >/dev/null 2>&1 && [ -z "${CG_NO_CCACHE:-}" ]; then
    eval "$(python3 ../tools/cgcache.py env)"          # (the user's one ccache also when $HOME is another)
    export CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache CCACHE_NOHASHDIR=1 CCACHE_BASEDIR=${PWD%/*}    # (the same file in another worktree is the same: its paths count from here)
    if [ -f build-cg/CMakeCache.txt ] && ! grep -q "COMPILER_LAUNCHER.*ccache" build-cg/CMakeCache.txt; then rm -rf build-cg; fi
fi
export CG_JOBS=${CG_JOBS:-$([ -n "${CG_CPU:-}" ] && echo 2 || echo 8)}      # (in a suite: two)
export CMAKE_BUILD_PARALLEL_LEVEL=$CG_JOBS MAKEFLAGS=-j$CG_JOBS
mkdir -p build-cg
python3 ../tools/cgcache.py seed "$(basename "$PWD")" "$PWD/build-cg/lto"      # (a new folder's first link: the parts another folder compiled)
id="$(git rev-parse --abbrev-ref HEAD 2>/dev/null || echo nogit)-$(git describe --always --dirty --abbrev=7 2>/dev/null || echo 0)-$(date +%m%d-%H%M)"
echo "#define CG_BUILD \"$id\"" > build-cg/cg_build.h
# V200SELFTEST: what the self-test's screens are, by the simulator
[ ! -f src/selftest.c ] || [ ! -f ../tools/selftest-sums.py ] || python3 ../tools/selftest-sums.py "$(basename "$PWD")" "$PWD/build-cg/selftest_sums.h"
fxsdk build-cg "$@"
python3 ../tools/cgcache.py save "$(basename "$PWD")" "$PWD/build-cg/lto"
# V200CORE: the add-in's parts, files of their own beside it (docs/ARCHITECTURE.md), and what they are for whoever sends them
giac=; [ -z "${CG_WITH_GIAC:-}" ] || [ -n "${CG_NO_GIAC:-}" ] || giac=1       # giac only when asked for: CG_WITH_GIAC=1 ./build.sh cgos
for f in ./*.CGP ./.*.CGP; do [ -n "$giac" ] && [ "$f" = ./.CGGIAC.CGP ] || rm -f "$f"; done       # (.*: they are hidden files)
rm -f parts.json
if [ -f build-cg/parts/parts.json ]; then
    cp build-cg/parts/.*.CGP .
    # V200GIAC: and the one that is no piece of this link: only with CG_WITH_GIAC=1 (tools/build-giac.sh)
    [ ! -d giac ] || [ -z "$giac" ] || CG_TOOLCHAIN=$TC CG_GIAC_OPTIONAL=0 ../tools/build-giac.sh
    # V200LANGTEXT: and CG100+'s own words in the OS's other languages
    [ ! -d lang ] || python3 tools/langpack.py .
    python3 ../lib/partsjson.py build-cg/parts/parts.json "$(grep -l "CGSET:$(sed -n 's/.*"set": "\([0-9a-f]*\)".*/\1/p' build-cg/parts/parts.json)" ./*.g3a | head -1 | cut -c3-)" "$id" parts.json
    ls -la ./.*.CGP
fi
ls -la *.g3a .*.g3a 2>/dev/null || true          # (Science is .CGVNSCI.g3a, a hidden name)
