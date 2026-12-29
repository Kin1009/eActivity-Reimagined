# Notes as eActivity pages, and LaTeX in eActivity

Asked for: a version of the Notes app where every note is a `.g4e` that eActivity reads, more symbols, LaTeX in eActivity, and the notes' drawings there too, so that a
note can be made again from an empty page.

## What there is

- **Pages from notes**: `cgos/tools/notes.py pages DIR`. The two notes there are now (3.6.1.3 Simple Harmonic Motion, Every Kind of Drawing) become `P3613.G4E` and
  `EVERYKIN.G4E`. The Notes app is as it was.
- **Note lines in a page**: chunk type 8 of `.g4e` holds one line of a note as it is written (docs/g4e.md). `cudb.c`, the Notes app's own code, lays it out and draws it
  (`cudb_piece_*`), so both look the same and a new kind of drawing is in both at once. An older eActivity keeps such lines and doesn't show them.
- **LaTeX**: `latex.c` reads and writes it. Chosen over the notes' own maths language, because it is what is asked for and what people know; the notes keep theirs.
- **TOOLS > Study** (`eact.c`, `eact_note.c`): text, formula, 15 kinds of line, table, 12 drawings to start from, code, contents, covered answers, links between pages.
- **Symbols**: CATALOG in eActivity has seven pages, the last six by group with LaTeX names.

## Every page as a file of its own (asked for next)

`cgos/tools/allnotes.py OUT` writes 448 pages in 55 folders, 320 KB:

| Folder in EACT | What | Pages |
|---|---|---|
| VNMATH, VNPHYS, VNCHEM, VNBIO (a folder a grade, 9 to 12) | `vn/*.txt`, Vietnamese | 144 |
| CPPEN, CPPVI (a folder a chapter) | `notes/cpp/*.txt`, English and Vietnamese | 105 + 105 |
| COMPSCI | `src/cs_facts.c` | 13 |
| FORMULAE | `tools/sheets.c`: AQA, Edexcel, GCSE, what to know by heart, the printed tables | 10 |
| PHYSICS, CHEM, BIOLOGY, GCSE | the forms' tables (a page each) and TOOLS > Notes (a page a topic) | 69 |
| NOTES | the Notes app's | 2 |

- Formulas typed in a line, x = (-b + √Δ)/(2a), become LaTeX where they can only mean one thing; a/b.c, units (m/s) and words (đối/huyền) stay as they are typed.
  The formula sheets' own templates become LaTeX whole.
- eActivity's list has folders now (docs/g4e.md). Only the open folder's titles are read, so the number of pages in all doesn't slow it.
- Left out, because there is nothing to read in them: the calculators and forms themselves, the Catalog's and Help's pointers to screens, the Periodic Table (a
  picture with keys), Edexcel's binomial tables (worked out when they are opened) and the exact values (a drawing that moves).
- The forms' notes are short and partly about filling in the form ("leave it empty").

## Tried and dropped

- Turning a note into eActivity's older text and calculation lines: loses tables, drawings and the look.
- Drawings as pictures: they would not move, and could not be changed.

## Found on the way

- eActivity had stopped building (part list), fixed on its own before.
- Drawings: `poly` with no corners divided by zero, a text far outside overflowed. A table that ends its text got an empty row.
- An accented letter that isn't in Casio's font became "?" after a page was saved twice.

## Checked, in the PC simulator only

- `eactnotetest.py`: 358 checks (363 with EACT_ASAN). LaTeX read and written back; both notes against the Notes app, pixel for pixel, at three text sizes; both typed key by key
  on an empty page (over 5,000 keys each), the same file comes out; damaged files under the address checker.
- `allnotestest.py`: 2,096 checks: the Vietnamese and C++ pages letter by letter against their sources, the others word by word; every page at three text sizes; the folders.
- `eacttest.py` 394 (397), `v210notestest.py` 157.
- **Not run on a calculator.** Not known: how fast a long page with moving drawings is.

## Not done

- `practise:` and `show:` links are left out of the pages. Formulas past 800 bytes, `\begin{cases}` and big brackets are not read.
- A new or changed text needs `allnotes.py` (or `notes.py pages`) again: nothing makes the pages by itself.
