#!/usr/bin/env bash
# tools/get-toolchain.sh [DIR]
# Everything ./build.sh needs, into DIR (default $CG100_TOOLCHAIN, else ~/.local/share/cg100-toolchain):
#  1. the prebuilt compiler and fxSDK (Linux x86_64: sh-elf-gcc 16.2), its SHA-256 checked;
#  2. gint-cu, the gint CG100+ is linked with, built from the public source at the commit below.
# Run it again after a git pull: it does only what has changed.
# Host needs: curl, xz, git, cmake, make, python3 with Pillow, libpng. Other systems: docs/DEVELOPING.md.
set -euo pipefail
TAG=toolchain-1
SHA=b0617cbe7f02f896f7d8b0014b5b53818a5fd108aada6886b7bbdc0edcfe4ee6
URL=https://github.com/PointOfPressure/cg100-sdk/releases/download/$TAG/cg100-toolchain-linux-x86_64.tar.xz
GINT=https://github.com/PointOfPressure/gint-cu
GINT_COMMIT=c4e424a4b995887893053f839c9b5a7eee5eaa00
dest="${1:-${CG100_TOOLCHAIN:-$HOME/.local/share/cg100-toolchain}}"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
if [ ! -x "$dest/bin/fxsdk" ]; then
    [ "$(uname -sm)" = "Linux x86_64" ] || { echo "The prebuilt toolchain is Linux x86_64 only. Build it instead (docs/DEVELOPING.md)." >&2; exit 1; }
    curl -fL --retry 3 -o "$tmp/tc.tar.xz" "$URL"
    echo "$SHA  $tmp/tc.tar.xz" | sha256sum -c --quiet -
    mkdir -p "$dest"
    tar -xJf "$tmp/tc.tar.xz" -C "$dest" --strip-components=1
fi
dest=$(cd "$dest" && pwd -P)
"$dest/bin/sh-elf-gcc" --version | head -1
if [ "$(cat "$dest/gint-cu.commit" 2>/dev/null)" != "$GINT_COMMIT" ]; then
    git init -q "$tmp/gint-cu"
    git -C "$tmp/gint-cu" fetch -q --depth 1 "$GINT" "$GINT_COMMIT"
    git -C "$tmp/gint-cu" checkout -q FETCH_HEAD
    # (gint's own startup tests take minutes; they are run when gint-cu changes)
    CU_NO_TESTS=1 GINT_CU_BUILD=$tmp/build "$tmp/gint-cu/cu-build.sh" "$dest" > "$tmp/log" 2>&1 || { tail -30 "$tmp/log" >&2; exit 1; }
    echo "$GINT_COMMIT" > "$dest/gint-cu.commit"
fi
echo "Toolchain in $dest, gint-cu ${GINT_COMMIT:0:7}"
[ "$dest" = "$(cd "$HOME" && pwd -P)/.local/share/cg100-toolchain" ] || echo "Set CG100_TOOLCHAIN=$dest so build.sh finds it."
