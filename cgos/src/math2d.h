/* CG100+: 2D maths input (Casio's Math I/O): an expression tree with a
   cursor, laid out and drawn like the real Calculate. */
#ifndef MATH2D_H
#define MATH2D_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    IT_CHAR,    /* one Casio character, or a token (code >= TOK_BASE) */
    IT_FRAC,    /* a / b */
    IT_SQRT,    /* √a */
    IT_POW,     /* raised a (exponent) */
    IT_MIXED,   /* a b/c */
    IT_NROOT,   /* a-th root of b (a small, top left) */
    IT_LOGB,    /* log_a(b) */
    IT_POWB,    /* empty base a raised to b: ^ or x² with nothing before them */
    IT_ABS,     /* |a| */
    IT_INTEG,   /* ∫ from b to c of a dx (typed: a, lower b, upper c) */
    IT_DERIV,   /* d/dx(a)|x=b */
    IT_SUM,     /* Σ over b = c .. d of (a) */
    IT_GRID,    /* a matrix: code = rows << 8 | columns, a holds rows x columns IT_CELL */
    IT_CELL,    /* one entry (a), only inside an IT_GRID's a */
    IT_LIM,     /* V210CASUI: lim of (a) as b goes to c; a + or - at c's end: from that side only */
    IT_NOTE,    /* V210NOTES: what only a note writes: code, one of ND_ below, and a. Never typed, never worked out */
} itemkind_t;
/* V210CASUI: what the CAS writes with a letter of its own (d): m2_insert_template takes these too. The items: IT_INTEG without b and c has no
   limits, with d it is d of that letter; IT_DERIV with d is d/d of that letter (code: how many times, 2 to 9), without b not at a point;
   IT_SUM with code 1 is a product */
enum { M2_INT = 32, M2_INTLIM, M2_DIFF, M2_DIFFAT, M2_PROD };
enum { ND_BAR, ND_DOT, ND_DOTS, ND_LINE, ND_SUB, ND_LIM, ND_DET };      /* a line, a dot, two dots over a; a line under it (a vector); a below the
                                                                           line; lim and a under it; a matrix between the bars of a determinant */

/* Tokens: several characters typed and deleted as one (sin(, Ans...) */
#define TOK_BASE 0xF000
enum {
    TOK_SIN = TOK_BASE, TOK_COS, TOK_TAN, TOK_ASIN, TOK_ACOS, TOK_ATAN,
    TOK_LOG, TOK_LN, TOK_ANS,
    TOK_LIST,               /* LST1: "List " (VARIABLE > List, Catalog > Statistics > List) */
    TOK_FSQRT, TOK_FEXP, TOK_FLOGB,     /* V110AUDITMATHS: "\x86(", "e^(", "logab(" of a one-line field (calc.c keypad_flat) */
    TOK_COUNT_
};

typedef struct expr expr_t;

typedef struct {
    uint8_t kind;
    uint16_t code;          /* IT_CHAR: Casio code (one byte, or lead << 8 | second) */
    expr_t *a, *b, *c, *d;  /* slots, in typing order */
} item_t;

struct expr {
    int n, cap;
    item_t *it;
    expr_t *parent;         /* NULL for a line */
    int parent_item;        /* index of the template in the parent */
    bool small;             /* drawn in the small font (exponents, indices) */
};

typedef struct { expr_t *e; int pos; } cursor_t;

extern bool m2_value_line;      /* V110KEYS (measured): the line edited is a value written out: its ×10 is the thin one */
expr_t *m2_new(expr_t *parent, int parent_item, bool small);
void m2_free(expr_t *e);
void m2_fit(expr_t *e);                          /* MEMKEEP: a line that is kept: no more memory than it needs (NULL: nothing) */
void m2_clear(expr_t *e);
extern expr_t *m2_watch;                        /* V110DAILY: the undo's line (calc.c) */
extern void (*m2_watch_clear)(expr_t *e);       /* ... told before m2_clear empties it */
bool m2_empty(expr_t const *e);
expr_t *m2_copy(expr_t const *e, expr_t *parent, int parent_item);

/* Editing at the cursor */
void m2_insert_char(cursor_t *c, uint16_t code);
void m2_insert_string(cursor_t *c, char const *casio);   /* Casio-coded string */
void m2_insert_template(cursor_t *c, int kind);           /* cursor goes in its first slot */
void m2_insert_frac(cursor_t *c);
/* The fraction / mixed / nth-root keys as the OS types them: the value before the cursor is taken in */
void m2_insert_capture(cursor_t *c, int kind);
/* A copy of src's items at the cursor */
void m2_insert_expr(cursor_t *c, expr_t const *src);
void m2_insert_sqrt(cursor_t *c);
void m2_insert_pow(cursor_t *c, char const *exp);         /* exp NULL: empty */
#ifdef M2_HOST
extern bool m2_look;                    /* (true: signs are looked at; not for every key, SIM_COST counts it) */
extern uint16_t m2_blank;               /* V210NSEARCH: a sign that was drawn without a picture for it; the simulator's */
#endif
void m2_insert_note(cursor_t *c, int nd, expr_t const *a);        /* an IT_NOTE; the cursor goes behind it */
/* A rows x cols matrix template (at most 255 each); the cursor goes in its first entry */
void m2_insert_grid(cursor_t *c, int rows, int cols);
expr_t *m2_grid_cell(item_t const *grid, int i);           /* row by row */
expr_t *m2_own_letter(item_t const *it);                   /* V210CASUI: the box with the letter an integral, d/dx, sum, limit is for; NULL: none (an integral, d/dx: x) */
void m2_delete(cursor_t *c);
void m2_left(cursor_t *c);
void m2_right(cursor_t *c);
bool m2_up(cursor_t *c);      /* false if nothing to move to */
bool m2_down(cursor_t *c);

/* Layout: width, rows above and below the main line's top L */
void m2_measure(expr_t const *e, int *w, int *up, int *down);
/* Rows really drawn above L (a fraction with a flat numerator: one less) */
int m2_ink_up(expr_t const *e);
int m2_operand_start(expr_t const *e, int i);   /* start of the operand ending before item i */
/* Draw with the main line's top at L. With a cursor (the input line), the
   cursor is drawn and brackets are blue, as Calculate does. */
void m2_draw(expr_t const *e, int x, int L, cursor_t const *c);
/* Only rows y0..y1 are drawn from now on (screen rows, 0 = top) */
void m2_clip(int y0, int y1);
void m2_clip_x(int x0, int x1);
void m2_clip_get(int *y0, int *y1, int *x0, int *x1);      /* PERF2: the clips now (to put them back) */
/* Set by m2_draw: the x at which it drew the cursor */
extern int m2_cursor_x;
/* INP2: the one cursor blink every input line shares. draw_cursor keeps the box
   of the cursor it last drew, with the pixels under it and of it. The key wait
   (keywait.c; the sim's BLINK key) turns it off and on every 0.5 s while it is
   still on the screen and no key has come since it was drawn. A key shows it
   again; a popup drops it (nothing blinks behind a popup or on a screen that
   drew no cursor). */
#define M2_BLINK_PX 2600
/* V200CARET (caret.c): text: it stands in a line of text (a cross's middle blinks too); ins: INS's |>; the line it is in: lx its
   start, L its text's top row, top and bot its first and last rows; kind 1: marked by hand; lit: CLIP is, lx0..ly1 */
typedef struct { int x0, y0, w, h; unsigned gen; bool off, text, ins, lit; uint8_t kind; int16_t lx, L, top, bot, lx0, lx1, ly0, ly1;
    uint16_t under[M2_BLINK_PX], bar[M2_BLINK_PX]; } m2_blink_t;
extern m2_blink_t m2_blink;             /* w == 0: no cursor to blink */
extern bool m2_cursor_off;              /* the cursor's place is worked out (m2_cursor_x) but nothing is drawn */
bool m2_blink_shown(void);              /* ... only asked: nothing is forgotten */
bool m2_blink_live(void);               /* a cursor drawn since the last key, still on the screen */
void m2_blink_set(bool off);            /* hide (off) or show it, and send the box to the display */
void m2_blink_key(void);                /* a key goes to the app: the cursor is shown again */
extern bool m2_line_live;
void m2_blink_drop(void);
void m2_blink_mark(int x0, int y0, int x1, int y1);   /* V1APPS: a cursor drawn by hand */
void m2_blink_drawn(void);
void m2_blink_char(int w);              /* V200CARET: the marked one is a text cursor before a character w wide (as drawn_: the shapes) */
/* ARR1: INS (SHIFT DEL) is armed in Calculate for the next key (Math input, OS 02.20): the
   cursor before an item is drawn as a bar with an arrow IN PLACE of that item (on an empty
   line too; at the end of a line it stays a bar). Only Calculate sets it, for one key. */
extern bool m2_ins;
/* ARR1: INS then √: the run that starts at the cursor goes inside the template */
void m2_insert_wrap(cursor_t *c, int kind);
/* Set by Calculate's input line: a character cut by the x clip is not drawn at all */
extern bool m2_whole_chars;
extern bool m2_no_box;                  /* BASEN1: set by Base-N: its empty line has no empty box (only the cursor) */
/* ARR1: ... and, with it, a character that starts right of this x is not drawn either (9999: no limit) */
extern int m2_last_start;
void m2_draw_color(expr_t const *e, int x, int L, uint16_t color);
/* KEYS1: SHIFT 0 (CLIP), measured on OS 02.20: items a..b-1 of m2_sel_e (a may be above b) are
   drawn white on black over the line's full height, and no cursor is drawn while it is set */
extern expr_t const *m2_sel_e;
extern int m2_sel_a, m2_sel_b;
/* KEYS1: a new line holding copies of items a..b-1 of e; items a..b-1 taken out of e */
expr_t *m2_copy_range(expr_t const *e, int a, int b);
void m2_delete_range(expr_t *e, int a, int b);
bool m2_opens(int code);                        /* "(", or a function's name with it: sin( */
void m2_as_stored(expr_t *e);                   /* V110AUDITGRAPH: a formula as Graph&Table keeps it once entered (a/b for a÷b) */
bool m2_in_exp10(cursor_t const *c);            /* the cursor is in a ×10 number's exponent box (digits only) */

/* Plain-ASCII form for the evaluator (see m2_to_ascii in math2d.c). */
void m2_to_ascii(expr_t const *e, char *out, int size);
extern bool m2_ascii_cut;       /* the last one did not fit in size */
extern bool m2_frac_mark;
/* One-line Casio text (labels): x² as a superscript digit, templates linear */
void m2_to_linear(expr_t const *e, char *out, int size);
/* EZ3: Settings > Lowercase Letters. m2_lower: on (settings.c keeps it); with CG100+'s extras
   on, A-Z (not X, E, I, R, nor a word's capitals) are drawn small. The items are unchanged.
   m2_shown_code: what item i is drawn as; m2_to_shown: m2_to_linear as drawn (labels);
   m2_shown_letter: a lone letter (the Solver's names) */
extern bool m2_lower;
uint16_t m2_shown_code(expr_t const *e, int i);
void shown_letters(expr_t *e);          /* gt_sketch.c: e with its letters as they are drawn */
void m2_to_shown(expr_t const *e, char *out, int size);
void m2_to_label(expr_t const *e, char *out, int size);     /* V1GRAPH: m2_to_shown with a fraction as a graph label writes it (1⌟x) */
void m2_to_os(expr_t const *e, char *out, int size);       /* V110DYNA: as Dyna Graph writes it */
int m2_shown_letter(int c);
void m2_set_small(expr_t *e);                   /* UX4: all of it in the small size */
/* NOV0FIX1: set while a CG+ setup field drawn wholly small is measured or drawn: its own
   fractions sit with the bar at the middle of the line (not an exponent's, as Casio) */
extern bool m2_small_mid;
extern bool m2_small_line;              /* V110MATHS1: a Working line: fractions inside fractions level with their row */
char const *m2_token_text(uint16_t code);
/* V210CASUI (casnames.c): a CAS command, "factor(", as one item: the Catalog's where it has one, else one of these; 0: there is none */
#define TOK_CAS 0xF400
extern bool m2_sum_letter;     /* V210CASUI: the CAS app is open: a command's letters are drawn as its name (cas_spelled); a sum's letter is passed and replaced as an integral's is (in the CAS; Casio's Σ has a box like any other) */
uint16_t cas_token(char const *name, int n);                /* name[0..n-1]: without its bracket */
uint32_t cas_spelled(char const *t, int n);                 /* which of these letters spell a command, or its beginning: a bit each */
char const *cas_token_name(uint16_t code);                  /* ... of one of TOK_CAS's; NULL: there is none */
int m2_small_ink(uint16_t code, int *x0);                         /* V101SHEET: a glyph's inked columns */
void m2_small_char(int x, int y, uint16_t code, uint16_t c);     /* BASEN1: the small maths font, cell top left at x, y (frame) */        /* a token's letters (sin( ...) */
/* HIST1: the cursor for offset off of m2_to_ascii's text (where the evaluator stopped at an
   error), placed as OS 02.20 places it. False when the text is not e's own (rewritten by fn_prep). */
bool m2_ascii_cursor(expr_t *e, char const *ascii, int off, bool inner, cursor_t *c);

#endif
