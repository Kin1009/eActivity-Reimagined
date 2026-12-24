# eActivity-Reimagined

Source for the eActivity add-in (CG100+) and build scripts.

## Build

Requires the CG100 toolchain (sh-elf-gcc, fxSDK, gint-cu). See `tools/get-toolchain.sh` or set `CG_TOOLCHAIN`.

```bash
./build.sh eactivity
```

This builds `eactivity/EACT.g3a`.

## Layout

- `eactivity/` — eActivity app source/assets/CMake
- `cgos/src/` — shared CG100+ sources used by the eActivity build
- `cgos/tools/` — build helpers (e.g. deflate)
- `lib/` — CMake/toolchain support
- `build.sh` — top-level build script
