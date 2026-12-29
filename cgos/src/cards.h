/* EACT3: cards: a round box for one thing (a graph, an app, a page), its number, and a bar of keys at the bottom
   that says what they do now. Shared by the apps that use the look (eActivity first). All in frame coordinates and
   Casio's own colours, so every theme maps them; only rows c0..c1 are drawn (a page that scrolls). */
#ifndef CARDS_H
#define CARDS_H
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include <stdbool.h>
#include <stdint.h>

#define CARD_FILL 0x967f            /* a selected card's fill (Casio's light blue: black text on it) */
#define CARD_EDGE 0x8410            /* another card's edge */
#define CARD_BAR  at_bottom(193)    /* the bar's first row */

void card_fill(int x0, int y0, int x1, int y1, uint16_t c, int c0, int c1);
/* round corners; on: selected (filled, a thick black edge) */
void card_frame(int x0, int y0, int x1, int y1, bool on, int c0, int c1);
/* text in the menu font that is not translated, cut with "..." at width w (0: whole), bold: drawn twice; its end */
int card_text(int x, int y, int w, uint16_t c, bool bold, char const *s, int c0, int c1);
/* choice i's number (0 up: 1 to 9, 0, A to E) in a 15 px disc of ink, the digit in bg, left of its name; what it
   takes in width (0: none, Settings > Show Option Numbers is off). card_key: the choice of n a key opens, or -1.
   (these two are in popup.c, in the core: the full-screen menus use them without the rest) */
int card_number(int x, int y, int i, uint16_t ink, uint16_t bg, int c0, int c1);
int card_key(int k, int n);
/* a key's cap ("EXE"; "~" the next-tab key, "<>" LEFT and RIGHT) at x, y in ink on bg; its width */
int card_cap(int x, int y, char const *key, uint16_t ink, uint16_t bg);
/* the bar: { key, what it does, ..., NULL }; pairs that do not fit are left out */
void card_hints(char const *const *h);
void card_chevron(int x, int y, uint16_t c, bool back);
/* (Financial, Geometry) any round box, in runs (quick); a lit thing's fill and what is written on it, in every theme */
void card_box(int x0, int y0, int x1, int y1, int r, int w, uint16_t edge, uint16_t in);
uint16_t card_lit(void);
uint16_t card_lit_ink(void);
/* our own words in font f: from x (where 0), about x (1) or up to x (2); its width */
int card_say(int x, int y, osfont_t f, uint16_t c, int where, char const *s);
/* the status bar's words, right of the SHIFT and ALPHA mark; right: at its end, or NULL */
void card_head(char const *t, char const *right);

/* what is typed, at x, y in w columns and card_tall(e) rows of white: 24, more for a fraction or a root */
int card_tall(expr_t const *e);
void card_cursor(int x, int y, int w);      /* the typing cursor, for what is typed by hand, before a character w wide */
void card_field(int x, int y, int w, int tall, expr_t const *e, cursor_t const *c);
/* a strip over the bottom of the screen, above the bar, for something typed tall rows high: its name, a word on what
   it takes (or NULL) at the right; the row the field starts at (from column 16, CARD_STRIP_W wide) */
int card_strip(char const *name, char const *what, int tall);
#define CARD_STRIP_W 352
#endif
