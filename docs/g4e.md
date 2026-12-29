# .g4e: eActivity pages for CG100+ (version 1)

A `.g4e` file is one eActivity page: text, calculations, pictures, stop lines, strips and memos. It is a new
format made for CG100+. It is not Casio's `.g3e` (fx-CG50) and neither opens the other.

Pages live in the `EACT` folder of the calculator's storage, with names of 1 to 8 letters and digits
(`EACT\QUADRATI.G4E`). The title inside the page is what the list shows. Numbers are big-endian. Text is UTF-8.
`tools/g4e.py` reads and writes these files on a computer; `src/g4e.c` does on the calculator.

**Folders.** A folder in `EACT` is a folder in eActivity's list, and may have folders of its own: `EACT\VNPHYS\L10\02DONGHO.G4E` is as deep as it goes. A
folder's name has 1 to 8 letters and digits too. A `TITLE.TXT` in it (one line, UTF-8) is its name on the screen, and then its pages stand in the order of
their files' names, in rows with their whole titles; without one they stand by title, as cards. Up to 200 files and folders in a folder. A new page, a copy and
a link (`page:NAME`) are in the folder that is open.

`tools/allnotes.py OUT` makes all the pages that CG100+ has to read, in such folders, from the texts the apps are made from: Vietnam's school science and maths,
the C++ pages in both languages, Computer Science's facts, the formula sheets and tables, the science and GCSE forms' tables and notes, the Notes app's. After a
change to a text run it again. `tests/allnotestest.py` checks that nothing of them is lost and every formula is read and fits.

## The header (32 bytes)

| at | size | what |
|---|---|---|
| 0 | 4 | `G4EA` |
| 4 | 1 | version of the writer: 1 |
| 5 | 1 | the oldest version that can read it: 1 |
| 6 | 2 | size of this header: 32 (more in a later version; the chunks start after it) |
| 8 | 4 | bytes of chunks |
| 12 | 4 | CRC-32 (as in zip and png) of the chunks |
| 16 | 4 | goes up by one with every save |
| 20 | 2 | the line the cursor was on, from 0 |
| 22 | 2 | number of lines |
| 24 | 8 | 0 |

## The chunks

Each: type (1), flags (1, 0), 0 (2), length of the data (4), the data, zeros up to a multiple of 4.
The title comes first, then the page's lines from top to bottom.

| type | what | data |
|---|---|---|
| 1 | title | text, at most 32 characters |
| 2 | text | style (0 normal, 1 heading, 2 bullet), colour (0 automatic, 1 black, 2 blue, 3 red, 4 magenta, 5 green, 6 cyan, 7 yellow), then runs |
| 3 | calculation | three parts, each a length (2) and that many bytes: the calculation, its answer (none: 0 bytes), the note or error under it (text) |
| 4 | stop | nothing. EXE works out calculations from the cursor down to the next stop |
| 5 | picture | size on the page in 16ths (1), then one picture: width (2), height (2), length of the rows (4), each row's offset (4 each), the rows |
| 6 | strip | app (1), length of the title (1), title, CRC-32 of the rest (4), the app's work |
| 7 | memo | text, at most 120 characters: belongs to the line before it |
| 8 | note line | text in the language of [NOTES.md](NOTES.md): one line, one whole table, one whole drawing or code block (from ` ```fig ` to ` ``` `), or nothing: a small gap |

A reader keeps a chunk of any other type as it is and writes it back, so an older CG100+ does not lose what a
newer one added.

An eActivity from before 29 December 2026 opens a page with note lines, leaves them out on the screen and keeps them in the file.

**Runs** (text): kind (1), length (2), bytes. Kind 0 is UTF-8 text, kind 1 an expression drawn inside the line.
A Casio character that Unicode lacks is U+100000 plus its Casio code.

**Expressions**: number of items (2, the top bit: drawn small), then each item: kind in the low 4 bits and the
parts present in the high 4 (1), code (2), then its parts, each an expression.

| kind | | parts |
|---|---|---|
| 0 | a character: code is Casio's (`F000`-`F009`: sin( cos( tan( sin⁻¹( cos⁻¹( tan⁻¹( log( ln( Ans List) | |
| 1, 4 | fraction; mixed number | 2; 3 |
| 2, 5 | square root; n-th root | 1; 2 |
| 3, 7 | power of what is before it; power with its own base | 1; 2 |
| 6, 8 | log with a base; absolute value | 2; 1 |
| 9, 10, 11 | integral; derivative; sum | 3; 2; 4 |
| 12, 13 | matrix (code: rows, columns), its cells | 1; 1 |

An item whose first byte is `0F` is a CATALOG word by its name: 1 value or 0 function (1), length (1), name.

**Picture rows**: a byte n under 128, then n + 1 pixels; or 128 + n, then one pixel to repeat n + 1 times.
A pixel is RGB565. The same as a page of a `.CUI` picture (docs/cudb.md).

**Strips**: app 0 Calculate, 1 Graph&Table, 2 Equation, 3 Statistics, 4 Distribution, 5 Recursion, 6 Num Ineq,
7 Notes. The low two bits of the chunk's flags say how its card shows (0 as the
app chooses, 1 the picture, 2 the table, 3 small); older versions keep them and show the strip as before. The work of
Notes is a whole `.g4e` file. The others' is the records of `CG100P.VAR` (src/vars.c) that the
app uses: type (1), index (1), length (4, little-endian), data.

## Note lines

What the Notes app shows can stand on a page (chunk type 8), and looks the same: words with `**bold**`, headings, points, ticks, tables, drawings with
sliders and movement, code. Two things differ from a note's file:

- **Formulas are LaTeX**, between `$` and `$`, or `$$` and `$$` for a line of its own (then ` given` or ` learn` for the mark at its right). A note's own
  `frac{1}{2}` is not known here; `tools/notes.py pages` writes it as `\frac{1}{2}`.
- **Links** also go to a page: `[Damping](page:P3614)` or `[Damping](page:P3614#Resonance)`, the file's name and the words of a heading. `form:`, `solve:` and
  `search:` work as in a note. `practise:`, `show:` and `note:` don't.

### The LaTeX that is read

| written | what |
|---|---|
| `\frac{}{}` `\dfrac` `\tfrac` `\sqrt{}` `\sqrt[3]{}` `^{}` `_{}` | fractions, roots, powers, lowered; one sign needs no braces: `x^2`, `\frac12` |
| `\int_{0}^{1} x \,dx` `\sum_{r=1}^{n}` `\prod_{i=1}^{n}` `\lim_{x\to 0}` | with or without limits; an integral ends at its `dx` |
| `\sin \cos \tan \sec \cosec \cot \arcsin \sinh \ln \log_{2}(8) \exp \max \min \det \arg \gcd \Re \Im` and the like | upright names |
| `\begin{bmatrix}1&2\\3&4\end{bmatrix}` `pmatrix` `matrix` `vmatrix` | matrices, a determinant. All matrices have square brackets |
| `\vec{} \underline{} \overline{} \bar{} \dot{} \ddot{} \text{} \mathrm{}` | over, under, upright words |
| `\left( \right) \lvert \rvert \left\| \right\|` | brackets are one size; `\left\|` and `\lvert` are the absolute value |
| Greek letters, `\times \div \cdot \pm \leq \geq \neq \approx \equiv \propto \infty \partial \nabla`, `\in \subset \cup \cap \emptyset \forall \exists \neg \wedge \vee \mathbb{R}`, `\to \Rightarrow \iff \rightleftharpoons`, `\angle \perp \parallel \therefore \because \hbar \ell` ... | signs; CATALOG > Symbols shows all, by group, with their names. As Unicode signs they work too |

Anything else is named when the line is closed ("This can't be read: \foo") and the line is kept as it was typed. `sim --latex` reads formulas from its input, one a
line, and `sim --latex-write` writes a note's formulas as LaTeX.

## Limits

500 lines, 600 characters in a line, 1 MiB in a file. A formula: 800 bytes of LaTeX.

## Saving

A page is saved on a pause of the keys, on leaving it and at power-off. The new page is written to `NAME.G4T`, read
back and compared, then `NAME.G4E` is deleted and `NAME.G4T` takes its name. So:

- the power goes at any moment: the page is the one before the save or the one after it, never half of each;
- storage is full: the page before stays, eActivity says so, and leaving asks first;
- a leftover `.G4T` is put right when eActivity opens.

A page whose CRC is wrong is not trusted: eActivity offers to open what can be read as a new page, and leaves the
damaged file as it is.
