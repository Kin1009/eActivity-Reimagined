# eActivity-Reimagined

eActivity for CG100+: text, calculations, pictures and the work of other apps together on one page, on the fx-CG100. It is an add-in of its own, `EACT.g3a`, written by [Kin](https://github.com/Kin1009) on top of [CG100+](https://github.com/PointOfPressure/cg100-plus) and built from its sources.

> **This repository is an older, standalone copy** (imported on 24 December 2026). Newer work on eActivity is in [Kin1009/cg100-plus, `casio-latest`](https://github.com/Kin1009/cg100-plus/tree/casio-latest), with [a guide](https://github.com/Kin1009/cg100-plus/blob/casio-latest/docs/casio/eactivity.md).
>
> **It is not known to work on a real calculator.** It was developed in the PC simulator. On one early try on a real model 875, opening it went back to HOME, and the cause has not been found.

## What it does

- **Pages** of text, with headings, bullets and colour, and calculations that are worked out in order.
- **Strips**: Calculate, Graph&Table, Equation, Statistics, Distribution, Recursion, Num Ineq or Notes, each keeping its own work inside the page.
- **Pictures**: PNG, JPEG, BMP and `.CUI` files from `My files`.
- **Files**: one `.g4e` file for each page, in the `EACT` folder, saved when you stop typing, when you leave and at power-off. The new file is checked before the old one is removed.
- Undo and redo inside a line, and search of page titles.

Casio's `.g3e` pages from other models don't open.

## Build

Linux x86_64 with the CG100 toolchain (sh-elf-gcc, fxSDK and [gint-cu](https://github.com/PointOfPressure/gint-cu)). `tools/get-toolchain.sh` gets it into `~/.local/share/cg100-toolchain`; or set `CG_TOOLCHAIN` to your own.

```bash
./build.sh eactivity      # -> eactivity/EACT.g3a, about 3 MB
```

To use it, copy `EACT.g3a` to the calculator next to `CGOS.g3a`. It needs Casio Unlocked's add-in menu and a CG100+ that has the eActivity cell on HOME, which the official CG100+ does not.

The tests and the simulator are not in this repository; they are in CG100+.

## Layout

- `eactivity/`: the add-in's `main`, icons and CMake file
- `cgos/src/`: the CG100+ sources it is built from
- `cgos/mpy/`, `cgos/mpy129/`: MicroPython, which the build needs
- `cgos/tools/`: build helpers
- `lib/`: the add-in base
- `tools/`: the toolchain script and other helpers

## Credits and licence

- [PointOfPressure](https://github.com/PointOfPressure) makes CG100+, with [Criftal](https://github.com/Criftal) and others. [Kin](https://github.com/Kin1009) wrote eActivity.
- [gint](https://git.planet-casio.com/Lephenixnoir/gint) and the [fxSDK](https://git.planet-casio.com/Lephenixnoir/fxsdk) by Lephenixnoir, with the fx-CG100 port from [cgdoom-cg100](https://github.com/cheparukhin/cgdoom-cg100) by Sasha Cheparukhin.
- [MicroPython](https://micropython.org) by Damien P. George and others (MIT).
- [giac](https://www-fourier.univ-grenoble-alpes.fr/~parisse/giac.html) by Bernard Parisse.

CG100+'s code (`cgos/`) is GPL-3.0-or-later (`COPYING`), and the add-in base (`lib/`) is LGPL-3.0-or-later (`LICENSE`). Casio's OS, fonts and artwork are not covered by these.

Not affiliated with or endorsed by Casio. Use it at your own risk.
