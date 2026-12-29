# eActivity-Reimagined

Source for the eActivity add-in (CG100+) and build scripts.

## Build

Requires the CG100 toolchain (sh-elf-gcc, fxSDK, gint-cu). See `tools/get-toolchain.sh` or set `CG_TOOLCHAIN`.

```bash
./build.sh eactivity
```

This builds `eactivity/EACT.g3a` and `eactivity/.CGEACT.CGP`. The calculator needs both, from the same build, next to `CGOS.g3a`.

## What it does

Pages with text, calculations, pictures, strips of other apps, and notes: LaTeX formulas, tables, drawings that move, code, links between pages, and answers to
cover. See [docs/casio/eactivity.md](docs/casio/eactivity.md). The page format is [docs/g4e.md](docs/g4e.md).

`pages/` has everything CG100+ has to read as 448 pages, in folders by subject and grade: Vietnamese school maths and science (grades 9 to 12), C++ in English and
Vietnamese, Computer Science, formula sheets, science and GCSE notes. Copy what is in it into the `EACT` folder of the calculator's storage (320 KB). They are made in
cg100-plus by `cgos/tools/allnotes.py`.

## In step with CG100+

eActivity is written and tested in [cg100-plus](https://github.com/Kin1009/cg100-plus), branch `casio-latest`, which also has its simulator and tests. This
repository is a copy of what the build needs. `FROM` says of which commit. To update it:

```bash
tools/from-cg100-plus.sh ../cg100-plus
```

## Layout

- `eactivity/` — eActivity app source/assets/CMake
- `cgos/src/` — shared CG100+ sources used by the eActivity build
- `cgos/tools/` — build helpers (e.g. deflate)
- `lib/` — CMake/toolchain support
- `build.sh` — top-level build script
- `docs/`: the guide, the page format and the notes' language
- `pages/`: the notes as pages
