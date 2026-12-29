# eActivity

eActivity keeps text, calculations, pictures and the work of other apps together on one page. It is a separate
add-in, `EACT.g3a`, with a part of its own, `.CGEACT.CGP`. HOME has a cell for it.

![A page with a heading, text, a calculation and a strip](../shots/casio/eact-text.png)

## Open it and make a page

1. Copy `EACT.g3a` and `.CGEACT.CGP` from the same build to the calculator's storage, next to `CGOS.g3a`.
2. On HOME, choose eActivity and press OK. Its cell is there only while `EACT.g3a` is in the storage. Without it, search HOME for
   My Files to look at your notes and pictures.
3. Choose New eActivity, press EXE, type a title and press EXE.

![The list of pages](../shots/casio/eact-list.png)

In the list, a letter key searches the titles. TOOLS has New, Search, Rename, Duplicate and Delete.

## Keys on a page

| key | what it does |
|---|---|
| NEXT TAB, PREV TAB | makes the line a calculation, or text |
| EXE on text | starts a new line, or splits the line at the cursor |
| EXE on a calculation | works it out, and every calculation after it down to the next Stop line |
| EXE on a strip or a picture | opens it |
| ALPHA on text | changes from letters to numbers and maths, and back |
| VARIABLE on text | changes between Abc, ABC and abc |
| CATALOG on text | opens the list of characters |
| FORMAT | on text: heading, bullet and colour. On an answer: exact or decimal |
| SHIFT UP, SHIFT DOWN | goes to the first or the last line |
| SHIFT BACK, SHIFT OK | undo and redo in the line |
| LEFT, RIGHT on a picture | changes its size |
| DEL on a strip or a picture | deletes it, after a question |
| TOOLS | Insert, Line (copy, cut, paste, move), Memo, Page Title, and what fits the line |
| BACK, HOME | saves and goes to the list, or to HOME |

![TOOLS > Insert](../shots/casio/eact-insert.png)

## Notes, LaTeX and drawings

TOOLS > Study adds what a note of the Notes app is made of, so any note can be made again on an empty page:

| item | what it adds |
|---|---|
| Text with LaTeX | words, with formulas between `$` and `$`. Several lines at once become lines of the page |
| Formula | a formula on a line of its own |
| Note Line | a title, heading, point, number, tick, cross, statement, formula, definition, link, line across or small gap |
| Table | rows between `\|` signs |
| Drawing | an empty one, or one of 11 to start from: a graph, an area, shapes with names, curly arrows, forces, a circuit, a network, a trace table, numbers to change, something moving, step by step |
| Code | letters that are all as wide as each other |
| Edit, Kind of Line | change the words, or make a point a heading |
| Contents | the page's headings, to go to one |
| Cover Answers | hides the bold words, the names in drawings and what terms mean. OK shows the next one |

EXE on such a line opens its text. There:

- **CATALOG** has the symbols on seven pages (NEXT TAB), the LaTeX to pick from, and the line's kinds or the drawing's words.
- **The maths keys type LaTeX**: the fraction key `\frac{}{}` with the cursor in the first box, the root key `\sqrt{}`, the power key `^{}`, sin `\sin(`. In plain
  words the fraction, root and power keys start a formula.
- **FORMAT** shows how it will look.
- **BACK** closes it. What can't be read is named, and stays as you typed it.

On a drawing, LEFT and RIGHT change its number or step, and OK starts a movement. OK on a link opens its page, and BACK comes back.

`cgos/tools/notes.py pages FOLDER` makes a page from every note of `cgos/notes`. Copy them into `EACT`. The language of the lines is in [NOTES.md](../NOTES.md), the LaTeX in [g4e.md](../g4e.md).

## Strips

A strip is an app that keeps its own work inside the page. To add one, press TOOLS > Insert > Strip and pick
Calculate, Graph&Table, Equation, Statistics, Distribution, Recursion, Num Ineq or Notes.

Press EXE to open the strip and HOME to come back to the page. The strip has its own lists, functions and equations.
What you had in the app itself is not changed.

![A strip on the page](../shots/casio/eact-page.png)

## Pictures

Put PNG, JPEG, BMP or `.CUI` files in the `My files` folder from a computer. Then press TOOLS > Insert > Picture. A big
picture is made to fit the screen. A file that can't be read gives "Can't use this picture" and adds nothing.

![A picture on the page](../shots/casio/eact-picture.png)

## Files

A page is one `.g4e` file in the `EACT` folder. [cgos/tools/g4e.py](../../cgos/tools/g4e.py) shows a page as text, and
makes a page from a text file, on a computer. The format is in [g4e.md](../g4e.md).

A page is saved when you stop typing, when you leave it and at power-off. The new file is written and checked before the
old one goes. If the storage is full, the old page stays and eActivity says so.

## How it was tested

Everything here was tested in the PC simulator, with `cgos/tests/eacttest.py`: typing, answers, strips, pictures, undo,
full storage, damaged files, and every theme with and without Full Screen. `cgos/tests/eactnotetest.py` compares every converted note with the Notes app,
pixel for pixel, and types each one on an empty page. One test stops the power at each step of a save
and checks that the page is the old one or the new one.

It is two files for the calculator, `EACT.g3a` (1,832,516 bytes) and its part `.CGEACT.CGP` (2,405,020 bytes); it needs both. **This version has not run on a real calculator.** How fast it
is, and how saving behaves on real storage, are not known.

## Limits

- What you type is never translated.
- 500 lines on a page, 600 characters in a line, 1 MiB in a file.
- Casio's `.g3e` pages from other models don't open, and `.g4e` pages don't open on those models.
- A Notes strip can't hold another Notes strip.
- Undo works inside a line. It does not bring back a deleted line, strip or picture.
