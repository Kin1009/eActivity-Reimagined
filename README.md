# eActivity-Reimagined

eActivity for CG100+: text, calculations, pictures, notes and the work of other apps together on one page, on the fx-CG100. It is an add-in of its own, `EACT.g3a` with its part `.CGEACT.CGP`, written by [Kin](https://github.com/Kin1009) on top of [CG100+](https://github.com/PointOfPressure/cg100-plus).

> **It is not known to work on a real calculator.** It has been tested in the PC simulator. On one early try on a real model 875, opening it went back to HOME, and the cause has not been found. That try was with an older build.

![A page with a heading, text, a calculation and a strip](docs/shots/casio/eact-text.png)

The pictures on this page are from the PC simulator.

## What it does

- **Pages** of text, and calculations that are worked out in order.
- **Notes**: LaTeX formulas, tables, drawings that move, code, links between pages, and answers you can cover.
- **Strips**: Calculate, Graph&Table, Equation, Statistics, Distribution, Recursion, Num Ineq or Notes, each keeping its own work inside the page.
- **Pictures**: PNG, JPEG, BMP and `.CUI` files from `My files`.
- **Files**: one `.g4e` file for each page, in the `EACT` folder or in folders inside it. The new file is written and checked before the old one is removed.

<p><img src="docs/shots/casio/eact-insert.png" alt="TOOLS > Insert"> <img src="docs/shots/casio/eact-page.png" alt="A strip on a page"></p>

[How to use it](docs/casio/eactivity.md) · [The page format](docs/g4e.md) · [The lines of a note](docs/NOTES.md)

`pages/` has everything CG100+ has to read as 448 pages, in folders by subject and grade: Vietnamese school maths and science (grades 9 to 12), C++ in English and
Vietnamese, Computer Science, formula sheets, science and GCSE notes. Copy what is in it into the `EACT` folder of the calculator's storage (320 KB). They are made in
cg100-plus by `cgos/tools/allnotes.py`. Casio's `.g3e` pages from other models don't open.

## Build

Linux x86_64. `tools/get-toolchain.sh` gets the toolchain into `~/.local/share/cg100-toolchain`; or set `CG_TOOLCHAIN` to your own.

```bash
./build.sh eactivity      # -> eactivity/EACT.g3a and eactivity/.CGEACT.CGP
```

Copy both files, from the same build, to the calculator next to `CGOS.g3a`. It needs Casio Unlocked's add-in menu, and [Kin's CG100+](https://github.com/Kin1009/cg100-plus/tree/casio-latest) for its cell on HOME. The official CG100+ does not have the cell.

## In step with CG100+

eActivity is written and tested in [cg100-plus](https://github.com/Kin1009/cg100-plus), branch `casio-latest`, which also has its simulator and tests. This repository is a copy of what the build needs, and the file `FROM` says of which commit. To update it:

```bash
tools/from-cg100-plus.sh ../cg100-plus
```

## Layout

- `eactivity/`: the add-in's `main`, icons and CMake file
- `cgos/src/`: the CG100+ sources it is built from
- `cgos/tools/`: build helpers
- `lib/`: the add-in base
- `docs/`: the guide, the page format and the notes' language
- `pages/`: the notes as pages

## Credits and licence

- [PointOfPressure](https://github.com/PointOfPressure) makes CG100+, with [Criftal](https://github.com/Criftal) and others. [Kin](https://github.com/Kin1009) wrote eActivity.
- [gint](https://git.planet-casio.com/Lephenixnoir/gint) and the [fxSDK](https://git.planet-casio.com/Lephenixnoir/fxsdk) by Lephenixnoir, with the fx-CG100 port from [cgdoom-cg100](https://github.com/cheparukhin/cgdoom-cg100) by Sasha Cheparukhin.
- [MicroPython](https://micropython.org) by Damien P. George and others (MIT).
- [giac](https://www-fourier.univ-grenoble-alpes.fr/~parisse/giac.html) by Bernard Parisse.

CG100+'s code (`cgos/`) is GPL-3.0-or-later (`COPYING`), and the add-in base (`lib/`) is LGPL-3.0-or-later (`LICENSE`). Casio's OS, fonts and screen artwork are not covered by these.

Not affiliated with or endorsed by Casio. Use it at your own risk.
