/* CG100+: the OS's Catalog (the CATALOG key), the same for every app. */
#pragma once
#include "math2d.h"
#include <stdbool.h>

/* The screen behind the Catalog's popups (drawn without dupdate): set it
   before every catalog_run, which clears it. */
extern void (*catalog_behind)(void);

/* The CATALOG key of the app (its index in app_names): shows the OS's Catalog
   and inserts the item picked at the cursor. False if nothing was inserted,
   which includes the apps whose CATALOG key does nothing. */
bool catalog_run(cursor_t *c, int app);
extern bool catalog_open_consts;        /* the next catalog_run opens at Sci Constants (HOME's search); BACK there leaves */
void catalog_insert_name(cursor_t *c, char const *label);      /* V110G3D: the item with this text, as picked from it */

/* For math2d: a catalog item typed as one token (code >= CAT_TOK_FN, or in
   the CAT_TOK_VALUE block): its Casio text and its ASCII form */
void cat_token_text(uint16_t code, char *out, int size);
void cat_token_ascii(uint16_t code, char *out, int size);
/* SCSYM: the Sci Constant a token is (its index in Database's list), or -1 */
int cat_token_const(uint16_t code);

/* ---- CG100+: command help. One table (tools/mkcatalog.py HELP) feeds the
   hint bar, the argument check in cas_cmd.c and the search. ---- */
#define CAT_ARGS_MAX 8
typedef struct { char name[16]; char type; bool opt; char note[64]; } cat_arg_t;
/* The help row of a CG100+ command given as "circle3(", or -1 */
int cat_help_by_name(char const *name);
/* Its arguments (at most max are written; the count is returned); *more: others may follow */
int cat_help_args(int h, cat_arg_t *a, int max, bool *more);
/* "a point, typed (x,y)" for an argument type letter */
char const *cat_type_text(char type);
void cat_help_signature(int h, char *out, int size, int arg, int *a0, int *a1);

/* The hint bar: the help row of the function whose brackets hold the cursor
   (the innermost that has help) and which of its arguments the cursor is in;
   -1 if there is none. cat_hint_draw fills CAT_HINT_H rows from (x0, y0). */
#define CAT_HINT_H 42
int cat_hint_find(expr_t const *line, cursor_t const *cur, int *arg);
void cat_hint_draw(int h, int arg, int x0, int y0, int w);

/* SHIFT CATALOG: a search over every Catalog item and CG100+ command, by
   name, category row name and keywords; the pick is inserted like the
   Catalog's. Set catalog_behind first. False if nothing was inserted. */
bool catalog_search(cursor_t *c);
extern bool catalog_go_home;
/* V200SUBJSEARCH: HOME's search with the rows of one subject only. CATALOG opens it in every list and page of a subject:
       find_t f = { .subject = SJ_BIO, .name = "Biology", .first = its first row's number, .open = opens a topic };
       find_topic(&f, name, rows) for each of its topics, in their order;
       if(find_in_subject(&f)) ... HOME was pressed
   Whatever was picked has run by then, over the screen that was there: what that screen needs has to be put back by who called */
#define FIND_LEARN 100                  /* .subject: Formulae's pages (dblearn.c); else SJ_*, SJ_FURTHER for Discrete */
#define FIND_NOTES 128                  /* ... + SJ_*: that subject's notes and nothing else (notes.h, V210NOTES); no topics, no .open */
#define FIND_TOPICS 24
typedef struct find {
    int subject;
    char const *name;
    int first, n;                       /* n topics; topic t's rows end before .end[t] */
    int16_t end[FIND_TOPICS];
    char topic[FIND_TOPICS][32];        /* (copies: the part they are from may be closed meanwhile) */
    bool (*open)(int topic);
} find_t;
void find_topic(find_t *f, char const *name, int rows);
bool find_in_subject(find_t const *f);
/* V210NOTES: what a note's link leads to, over the note: "form:Half-Life" (its name; ";Field=value" behind it is passed over for now),
   "solve:Projectiles", "search:words". True: HOME was pressed */
bool catalog_open_link(char const *link);
extern bool catalog_home;
extern int (*catalog_home_calc)(void);     /* V110SEARCH: HOME's search opens Calculate (an HS_ result) */           /* V110SEARCH: set for one search, HOME's (calc_search): it lists everything (homesearch.h) */
/* V1SOLVE: Solve a Question's types (x_solve.h) in the search's look, found by the question's words
   (all of them, in order, before a letter is typed); last: the row lit first. The type, or -1 (AC, BACK) */
int catalog_solve_pick(void (*behind)(void), int last, int first);      /* first: a letter's key already pressed, -1 none.
                                      A type; -1 none; -2 a row of HOME's search picked: calc_search opens it */
extern bool catalog_solve_home;    /* V110MATHS1: set while Solve a Question is open over HOME */
extern bool catalog_solid_edge;     /* BASEN1: set by Base-N round catalog_run: the panel's bottom right edge drawn solid */
extern bool catalog_area_pick;      /* NOV1FIX3: the last pick came from an "area" search */
extern bool catalog_fields;         /* UX8: set while a setup field searches (no screens are offered) */

/* UX8: THE field editor's keys, one place for every setup field (the CG100+ forms of
   x_eqx.c and x_formula.c, Casio's Solver line and coefficient cells): CATALOG opens the
   Catalog and OK types the item at the cursor, SHIFT CATALOG the search (+ on; nothing
   with + off, as on the OS), VARIABLE the Variable menu (A-Z, functions, lists...), every
   other key as Calculate's line (keypad_type: SHIFT/ALPHA, templates, Ans, cursor keys).
   behind: the screen under the popups. True: the key was used. CLIP/PASTE belong here. */
bool field_type(cursor_t *c, int k, void (*behind)(void));
/* V110AUDITMATHS: the same for a row one line high (behind NULL: keypad_type's keys only): 1⌟6, √(, 2^3 as characters.
   Read it with sh_ascii, not m2_to_ascii: 6÷1⌟2 is 12 */
bool flat_type(cursor_t *c, int k, void (*behind)(void));
void sh_ascii(expr_t const *e, char *out, int size);
bool sh_decimal(expr_t const *e);       /* V110KEYS: the OS keeps its value as a decimal */
void sh_err_cursor(cursor_t *c, expr_t *e);     /* after an error's popup: the cursor where the reading stopped */
/* PERF2: the typed line of a field, between x0 and x1 with its top line at L, drawn only in
   rows y0..y1: it scrolls sideways to keep the cursor in view (24 px at a time, as Calculate's
   line) with Calculate's blue ◀ ▶ where there is more, and never draws outside the field */
void field_line(expr_t const *e, cursor_t const *c, int x0, int x1, int L, int y0, int y1);
void field_flat(expr_t const *e, cursor_t const *c, int x0, int x1, int L);      /* V110KEYS: whole characters, no arrows */
extern int field_keep_x, field_lmark_dx;      /* V1APPS3 (calc.c) */
/* UX8: a key that opens a popup in a field (CATALOG, VARIABLE): on a lit field that is
   not being typed in, it starts the typing as a typed key does */
bool field_popup_key(int k);
/* UX8: on a lit field, a key that starts the typing besides eq_types_something's: the popup keys, ALPHA FORMAT (Ans) */
bool field_starts(int k);        /* PFIX4: the screen a search opened was left with HOME */

/* The Help page (help.c): CG100+'s commands in turn, signature and Catalog row name */
bool cat_help_command(int k, char *sig, int size, char const **name);
