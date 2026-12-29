/* EACT4: what is typed into an eActivity page's note lines (G4_RICH; docs/g4e.md, "Notes"): the kinds of line, tables and drawings to start
   from, and what the text editor offers while one is edited. eact.c has the page. */
#pragma once
#include <stdbool.h>
#include "explorer.h"

/* a page of signs to pick from (CATALOG). page: 0 the keyboard's and Casio's, 1.. LaTeX's by group; the one it was left on is kept there.
   The Casio character, 0: none; *text: it in UTF-8; *latex: its LaTeX name, NULL: it has none */
int note_sign(void (*behind)(void), int *page, char const **latex, char const **text);

/* the kinds of line. Those before NL_DEF can be made of one another */
enum { NL_TEXT, NL_TITLE, NL_HEADING, NL_POINT, NL_NUMBER, NL_TICK, NL_CROSS, NL_SAY, NL_FORMULA, NL_GIVEN, NL_LEARN, NL_DEF, NL_LINK, NL_RULE, NL_GAP, NL_KINDS };
extern char const *const note_kinds[NL_KINDS];
int note_kind(char const *b, int n);                    /* -1: a table, a drawing, code */
char *note_as(char const *b, int n, int kind, int number, int *len);     /* the same words as a line of that kind (malloc'd) */
char const *note_new(int kind, int *at);                /* a new one to start from, and the cursor's place in it */

extern char const *const note_figs[];                   /* drawings to start from: their names; */
int note_nfigs(void);
char const *note_fig(int i);                            /* ... and their text */
#define NOTE_TABLE "|  |  |\n|---|---|\n|  |  |"
#define NOTE_CODE  "```code\n\n```"

int note_split(char const *b, int n);                   /* the bytes of the first line, table or drawing of it (without its line end) */
ted_more_t const *note_more(char const *b, int n);      /* for the editor (ted_more) */
bool note_look(char const *b, int n, char const *title);        /* all of it on the screen, or what can't be read; true: it was all read */
