#!/usr/bin/env bash
# V200GIAC: the giac part, cgos/.CGGIAC.CGP: Bernard Parisse's giac as a file of its own that CG100+ runs in place from storage
# (docs/ARCHITECTURE.md, "giac"). CG_WITH_GIAC=1 ./build.sh cgos calls this too; without that switch, or without giac's library, it builds everything but this file.
#   tools/build-giac.sh
# The file fits every CG100+ with the same mark (GIAC_PART_MARK, cgos/giac/giac_part.h): it changes only when giac or cgos/giac/ does.
# It is GPL-3.0-or-later, as giac is, and so is CG100+ (NOTICE.md).
# Needs (environment, with defaults):
#   CG_GIAC       khicas-cg100's giac core: `make VARIANT=light core` there -> build/light/giaccore
#                 (default: a khicas-cg100 checkout next to this one)
#   CG_TOOLCHAIN  as for build.sh: tools/get-toolchain.sh's by default
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if [ -z "${CG_GIAC:-}" ]; then
    for d in khicas-cg100-v1giac khicas-cg100; do   # (the first: a worktree on that branch)
        CG_GIAC=$root/../$d/build/light/giaccore; [ -f "$CG_GIAC/libgiaccore.a" ] && break
    done
fi
[ -f "$CG_GIAC/libgiaccore.a" ] || { echo "build-giac: no giac library (make VARIANT=light core in khicas-cg100, or CG_GIAC): no CGGIAC.CGP"; exit ${CG_GIAC_OPTIONAL:-1}; }
TC=${CG_TOOLCHAIN:-${CG100_TOOLCHAIN:-$HOME/.local/share/cg100-toolchain}}
sys=$TC/share/fxsdk/sysroot/sh3eb-elf
src=$root/cgos/giac out=$root/build-giac
mkdir -p "$out"
exec 9> "$out/.lock"        # (build.sh and this script may run side by side; macOS has no flock command: Perl's locks the same open file)
if command -v flock > /dev/null; then flock 9; else perl -e 'flock(STDIN, 2) or die "build-giac: no lock: $!\n"' <&9; fi
libs="$CG_GIAC/libgiaccore.a $CG_GIAC/libustl.a $CG_GIAC/libtommath.a $CG_GIAC/libsupc++.a"
sum=$(cat "$src"/* "$root/cgos/parts-info.json" "$0" $libs "$sys/lib/libc.a" "$sys/lib/libopenlibm.a" | sha256sum)
if [ "$sum" != "$(cat "$out/.sum" 2>/dev/null)" ] || [ ! -f "$out/.CGGIAC.CGP" ] || [ -n "${CG_CLEAN:-}" ]; then
    rm -f "$out/.sum"
    "$TC/bin/sh-elf-gcc" -m4-nofpu -mb -Os -std=gnu11 -ffunction-sections -fdata-sections -fno-builtin -Wall -Wextra -DFXCG50 -DTARGET_FXCG50 \
        -I"$CG_GIAC" -I"$src" -c "$src/part.c" -o "$out/part.o"
    "$TC/bin/sh-elf-g++" -m4-nofpu -mb -nostdlib -T "$src/giac.ld" -Wl,--gc-sections -Wl,-Map="$out/giac.map" -Wl,--no-warn-rwx-segments \
        -o "$out/giac.elf" "$out/part.o" -L"$sys/lib" -Wl,--start-group $libs -lc -lopenlibm -lgcc -Wl,--end-group
    "$TC/bin/sh-elf-objcopy" -O binary -j .text -j .rodata -j .data "$out/giac.elf" "$out/giac.bin"
    python3 "$src/pack.py" "$out/giac.bin" "$root/cgos/parts-info.json" "$out/.CGGIAC.CGP"
    echo "$sum" > "$out/.sum"
fi
cmp -s "$out/.CGGIAC.CGP" "$root/cgos/.CGGIAC.CGP" || { cp "$out/.CGGIAC.CGP" "$root/cgos/.CGGIAC.CGP.new"; mv "$root/cgos/.CGGIAC.CGP.new" "$root/cgos/.CGGIAC.CGP"; }
# (for tests/tested.py: the commit it is of, if it is of one)
if git -C "$root" diff --quiet HEAD -- cgos/giac cgos/parts-info.json tools/build-giac.sh 2>/dev/null; then git -C "$root" rev-parse HEAD > "$out/of"; else rm -f "$out/of"; fi
ls -la "$root/cgos/.CGGIAC.CGP"
