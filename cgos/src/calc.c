/* CG100+: the Calculate app (Calculation tab), matched to OS 02.20.

   Reference: the scrape of the real OS (~/dev/cg100/emu/ref/scrape, laptop),
   checked by ~/dev/cg100/emu/simtest.py (simulator) and scrapetest.py (calc).

   Screen: status bar rows 0-22, tab bar rows 193-215 (images cut from the
   OS); content rows 23-192 hold the history (expression left, result right
   ending at x = 376) and the input line, stacked with a 3 px gap; the view
   scrolls to keep the input line or the selected history line visible.
   Scrollbar: 3 px at x 380-382 (the middle column one row longer at each
   end), the thumb as long as the visible share of the track rows 24-190.
   History lines are selected with UP/DOWN and drawn inverted (24 rows).
   Brackets in the input line are blue. SHIFT, ALPHA and SHIFT+ALPHA (alpha
   lock) show their indicators at x 16-39 of the status bar.
   Errors: the screen is dimmed, the error popup shown; any key goes back to
   the expression, which is not added to the history.

   Full Screen: the frame is the whole panel (os.h). The input and history
   lines use the wider width, results, markers and the scrollbar hang on the
   right edge, and the history reaches down to the tab bar.

   Evaluation and the exact display rules: eval.c. */
#include "board.h"
#include "os.h"
#include "letters.h"
#include "theme.h"
#include "menuanim.h"
#include "printed.h"
#include "osfont.h"
#include "math2d.h"
#include "catalog.h"
#include "conic.h"
#include "homesearch.h"     /* V110SEARCH: home_open_app */
#include "err_assets.h"
#include "eval.h"
#include "bigint.h"
#include "settings.h"
#include "vars.h"
#include "parts.h"
#include "doc.h"
#include "cas.h"
#include "fn_dist.h"
#include "matrix.h"
#include "matrix_ui.h"
#include "fn_list.h"
#include "fn_prep.h"
#include "fn_fnmem.h"
#include "help.h"
#include "x_eqx.h"
#include "working.h"
#include "readtext.h"
#include "art.h"          /* OPT1: the shared pictures (art.c) */
#include "casapp.h"
#include <ctype.h>
#include <stdlib.h>

#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.7182818284590452354
#endif
#include <stdio.h>
#include <string.h>

extern bopti_image_t img_calc_status, img_calc_tabs;
extern bopti_image_t img_mod_shift, img_mod_alpha, img_mod_alock, img_mod_clip;
extern bopti_image_t img_calc_status_deg, img_calc_status_gra;
extern bopti_image_t img_tabs_vec, img_tabs_mat, img_status_list;
void popup_dim(void);

#define TOP       24      /* first content row with text */
#define BOTTOM    (at_bottom(cas_on ? 215 : 192) - hint_h)
bool cas_on;              /* V210CASUI: this screen is the CAS app's now (casapp.h; "The CAS app" below): no tab bar */
static int hint_h;        /* rows of the hint bar above the tab bar (CG100+: the arguments of the command at the cursor) */
static int hint_help = -1, hint_arg;
#define RIGHT     at_right(377)   /* results end just before this x */
#define GAP       3
#define MAXHIST   30

typedef struct {
    expr_t *expr;           /* what was typed (2D) */
    expr_t *res;            /* the result, as Casio-coded text */
    value_t val;            /* the value (for FORMAT) */
    bool decimal;           /* shown as a decimal now */
    bool mixed;             /* shown as a mixed fraction now */
    bool eng;               /* V110KEYS: shown by ENG or Reverse ENG now */
    bool symbolic;      /* a symbolic result (cas_line): FORMAT leaves it alone */
    expr_t **work;      /* + mode: the method lines (FORMAT / Tools > Show Working) */
    expr_t *exact;      /* Exact ln and e: the exact form FORMAT returns to */
    int nwork;
    expr_t *orig;       /* edited in place and not run again yet: the line as it was run (BACK returns to it) */
    int rscroll;        /* LST1: px a wide list result is scrolled to the left */
    expr_t *ans;        /* V210CASUI: what Ans is after it, when that isn't res (x=2 or x=3: {2,3}) */
    expr_t *filled;     /* ... the line with Ans and the letters' values in it, for its Working (NULL: expr) */
    bool noans;         /* ... "Done", "No solutions": Ans stays what it was */
    char note[72];      /* UX3: one line under the result ("+2 complex roots (Complex Mode: a+bi)"), or "" */
    bool note_blue;     /* UX7: the note is "Calculus: x in radians" (blue) */
    bool big;           /* KINBIG: the answer is a long whole number, all its digits (res, or exact while res has ten of them) */
    char area[48];      /* PFIX3: a row under the note: "Area (crosses at π/2) = 4π" when the curve crosses the x-axis, or "" */
    char area_dec[48];  /* ... with decimals (FORMAT shows it) */
    bool area_alt;      /* FORMAT was pressed an odd number of times: area_dec is shown */
} entry_t;
#define NOTE_H 19                               /* UX3: the note's row */
/* (an answer with Working says nothing under it. TOOLS opens on Show Working; EXE on the empty
   line stays Casio's repeat, INP2 measured) */
#define note_h(h) (((h)->note[0] ? NOTE_H : 0) + ((h)->area[0] ? NOTE_H : 0))

static entry_t hist[MAXHIST];
static int nhist = 0;
static expr_t *line;        /* the input line */
static cursor_t cur;
static int sel = -1;        /* selected history line: 2i = expression i, 2i+1 = result i; 2 nhist = the input line (when it has text) */
static int edit = -1;       /* the history entry whose calculation line the cursor is in (edited in place), or -1 */
#define ACTIVE (edit >= 0 ? hist[edit].expr : line)     /* the line being typed in */
static int scroll;          /* rows of the history above the view */
/* The status bar (Display Settings > Top Bar, the + only; Casio's is solid): vtop is the first row the history
   is drawn on, 23 under a solid bar, 0 under a see-through one or with the bar away */
static int vtop = 23;
static bool clip_on;        /* (CLIP: its icon is on the bar, so the bar stays) */
static bool bar_away;       /* Auto-Hide: the bar goes while the history is being looked through */
static int hscroll;         /* px of the input line scrolled off to the left */
static bool line_del;       /* V110KEYS: the last key was DEL in it */
static bool no_cursor;      /* behind a popup, or the blink's off phase: the cursor is hidden */
static bool ins_was;        /* ARR1: INS was armed when the key being handled came */
static int tab;             /* 0 Calculation, 1 Vector, 2 Matrix (NEXTTAB goes right, wraps) */
static int list_sel[3], list_top[3];

/* Vector / Matrix tabs (measured): title in blue in the maths font at
   (0, 24); rows of 24 px from y 48, 6 shown; " Vct A" from x 0, ":" at 216,
   the value at 234; the selected row is a black bar x 0-378 with a "•••"
   button at x 354; other rows end in a chevron at x 366, y+7; scrollbar at
   x 380-382 over rows 48-191. */
#define LIST_ITEMS 27           /* A-Z and Ans */
static uint8_t const row_chevron[10] = {0xc0,0xe0,0x70,0x38,0x1c,0x1c,0x38,0x70,0xe0,0xc0};

/* the scrollbar's thumb: 3 px at x 380-382 (the right edge), the middle
   column one row longer at each end */
static void bar3(int y0, int y1)
{
    int x = FR_X + LIST_SB_X;
    drect(x, FR_Y + y0, x, FR_Y + y1, OS_BLACK);
    drect(x - 1, FR_Y + y0 + 1, x - 1, FR_Y + y1 - 1, OS_BLACK);
    drect(x + 1, FR_Y + y0 + 1, x + 1, FR_Y + y1 - 1, OS_BLACK);
}

static void draw_list_tab(void)
{
    char const *title = tab == 1 ? "Vector" : "Matrix";
    char const *pre = TR(tab == 1 ? LANG_ID(932, "Vct ") : LANG_ID(933, "Mat "));
    os_status(&img_status_list);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, title);
    int sel = list_sel[tab], top = list_top[tab];
    for(int i = top, y = 48; i < LIST_ITEMS && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end()) {
        bool s = (i == sel);
        uint16_t fg = s ? OS_WHITE : OS_BLACK;
        if(s) { drect(FR_X, FR_Y + y, FR_X + list_end(true), FR_Y + y + 23, OS_BLACK);       /* V101FIX: 27 rows, always a scrollbar */
                theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(true), FR_Y + y + 23); }
        char name[24];
        if(i == VARS_ANS) snprintf(name, sizeof name, "%s%s", pre, TR(LANG_ID(934, "Ans")));
        else snprintf(name, sizeof name, "%s%c", pre, 'A' + i);
        os_text_raw(FR_X + 18, FR_Y + y, OSF_MATH, fg, name);
        /* the shared vectors and matrices (measured: ":  1x 11") */
        vars_mat_t const *v = tab == 1 ? vars_vct(i) : vars_mat(i);
        char dim[24];
        snprintf(dim, sizeof dim, ":%s", TR(LANG_ID(935, "None")));
        if(v) snprintf(dim, sizeof dim, ":%3d" CH_MUL "%3d", v->rows, v->cols);
        os_text(FR_X + 216, FR_Y + y, OSF_MATH, fg, dim);
        if(s) {
            for(int r = 0; r < 24; r++)
                for(int b = 0; b < 25; b++)
                    if((more_icon[r] >> (31 - b)) & 1)
                        gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + at_right(354) + b] = OS_WHITE;
        }
        else {
            for(int r = 0; r < 10; r++)
                for(int b = 0; b < 6; b++)
                    if((row_chevron[r] >> (7 - b)) & 1)
                        gint_vram[DWIDTH * (FR_Y + y + 7 + r) + FR_X + at_right(366) + b] = OS_BLACK;
        }
    }
    /* the thumb: both ends cut from 143 rows, each rounded down on its own */
    int t0 = 48, track = at_bottom(191) - t0;
    bar3(t0 + track * top / LIST_ITEMS, t0 + track * (top + 6) / LIST_ITEMS - 1);
    os_tabs(tab == 1 ? &img_tabs_vec : &img_tabs_mat);
}

/* Long lines (measured on OS 02.20): text stops at x 359 and a blue
   marker sits at x 361-375 (rows L+3..L+17); a scrolled input line shows a
   blue marker at x 3-17 over its text. Input line: filled; history: outline. */
static uint16_t const mark_right_fill[15] = {0x6000,0x7800,0x7e00,0x7f80,0x7fe0,0x7ff8,0x7ffe,
    0x7fff,0x7ffe,0x7ff8,0x7fe0,0x7f80,0x7e00,0x7800,0x6000};
static uint16_t const mark_right_line[15] = {0x6000,0x7800,0x7e00,0x6f80,0x63e0,0x60f8,0x603e,
    0x600f,0x603e,0x60f8,0x63e0,0x6f80,0x7e00,0x7800,0x6000};
static uint16_t const mark_left_fill[15] = {0x0003,0x000f,0x003f,0x00ff,0x03ff,0x0fff,0x3fff,
    0x7fff,0x3fff,0x0fff,0x03ff,0x00ff,0x003f,0x000f,0x0003};
#define TEXT_END at_right(359)
#define CUR_MAX  at_right(342)  /* the cursor is kept at or left of this x */

static int mk_lo = 23, mk_hi = -1;        /* PERF2: field_line's rows (mk_hi < 0: Calculate's 23..BOTTOM) */
static void marker(int x, int L, uint16_t const *bits, bool flip)
{
    int lo = mk_lo, hi = mk_hi < 0 ? BOTTOM : mk_hi;
    if(lo < 0) lo = 0;          /* V1SMALL: a field scrolled above the frame (a tall nest in Equation's editor) wrote before the VRAM */
    /* a white halo first: 2 px on the pointed side, 1 px on the flat side */
    for(int r = 0; r < 15; r++) {
        int yy = L + 3 + r, c0 = 15, c1 = -1;
        for(int c = 0; c < 15; c++)
            if((bits[r] >> (14 - (flip ? 14 - c : c))) & 1) { if(c < c0) c0 = c; c1 = c; }
        bool left = bits == mark_left_fill;
        if(yy >= lo && yy <= hi && c1 >= 0)
            drect(FR_X + x + c0 - (left ? 2 : 1), FR_Y + yy, FR_X + x + c1 + (left ? 1 : 2), FR_Y + yy, OS_WHITE);
        if((r == 0 || r == 14) && c1 >= 0) {    /* and a row above and below the flat edge */
            yy += r ? 1 : -1;
            if(yy >= lo && yy <= hi) drect(FR_X + x + c0, FR_Y + yy, FR_X + x + c1, FR_Y + yy, OS_WHITE);
        }
    }
    for(int r = 0; r < 15; r++)
        for(int c = 0; c < 15; c++) {
            int b = flip ? 14 - c : c;
            if((bits[r] >> (14 - b)) & 1) {
                int yy = L + 3 + r, px = FR_X + x + c;
                /* NB1: and on the screen (a tall field scrolled up has its clip above it too) */
                if(yy >= lo && yy <= hi && FR_Y + yy >= 0 && FR_Y + yy < DHEIGHT && px >= 0 && px < DWIDTH)
                    gint_vram[DWIDTH * (FR_Y + yy) + px] = 0x001f;
            }
        }
}

enum { MOD_NONE, MOD_SHIFT, MOD_ALPHA, MOD_ALOCK, MOD_ALOCK_SHIFT };
static int mod;
static bool no_auto_ans;     /* typing for another app: no Ans */


//--- Layout and drawing --------------------------------------------------------

/* Heights of the lines: history (expression, result) pairs, then the input */
/* Rows a line reaches above its main line, for stacking. Results count
   the rows really drawn (a fraction ⅚ starts a row lower than √2/2). */
static int stack_up(expr_t const *e, bool result)
{
    int w, u, d;
    m2_measure(e, &w, &u, &d);
    return result ? m2_ink_up(e) : u;
}

/* LST1: the history entry whose result e is a list ({1,2,3}: on one row, scrolled sideways when it is too wide) */
static entry_t *list_line(expr_t const *e)
{
    for(int i = 0; i < nhist; i++)
        if(hist[i].res == e) return hist[i].val.kind == EVK_LIST && !hist[i].symbolic ? &hist[i] : NULL;
    return NULL;
}

/* + mode: a result too wide for the screen that is plain characters (a big
   whole number) is written over several rows of WRAP characters */
#define WRAP 20
static int wrap_rows(expr_t const *e)
{
    if(e->n <= 21) return 1;
    for(int i = 0; i < e->n; i++) {
        item_t const *t = &e->it[i];
        if(t->kind != IT_CHAR || !((t->code >= '0' && t->code <= '9') || t->code == 0x87 || t->code == '-')) return 1;
    }
    return (e->n + WRAP - 1) / WRAP;
}

/* A result wider than the screen with terms (a long symbolic answer) is
   written over several rows, broken before a top-level + or - (or after a
   comma in a list), each row right-aligned and as tall as its own contents.
   start[r] .. start[r + 1] are the items of row r; returns the row count. */
#define MAXROWS 32
static bool row_can_start(expr_t const *e, int i, bool list, bool outer)
{
    if(i <= 0 || i >= e->n) return false;
    item_t const *t = &e->it[i], *p = &e->it[i - 1];
    if(p->kind == IT_CHAR && p->code == ' ') return !cas_on || i < 2 || e->it[i - 2].kind != IT_CHAR || e->it[i - 2].code != ',';    /* the words of a Working label (V210CASUI: "P=.., U=..": the row begins with the space, so U is a matrix's name there too) */
    if(p->kind == IT_CHAR && p->code == ',') {
        if(!outer) return true;
        int depth = 0;                     /* {{x=1,y=2},{...}}: first between the inner lists */
        for(int k = 0; k < i; k++)
            if(e->it[k].kind == IT_CHAR) depth += (e->it[k].code == '{') - (e->it[k].code == '}');
        return depth <= 1;
    }
    if(list) return false;                 /* a list breaks only between its elements */
    if(cas_on && p->kind == IT_CHAR && (p->code == '=' || p->code == '(' || p->code == 0xA9)) return false;       /* V210CASUI: the sign of what follows: x=-3 stays together */
    return t->kind == IT_CHAR && (t->code == '+' || t->code == '-' || t->code == 0x89 || t->code == 0x99);
}
static int part_w(expr_t const *e, int a, int b)
{
    expr_t part = *e;
    part.it = e->it + a;
    part.n = b - a;
    int w, u, d;
    m2_measure(&part, &w, &u, &d);
    return w;
}
static int term_rows(expr_t const *e, int *start)
{
    int w, u, d;
    m2_measure(e, &w, &u, &d);
    start[0] = 0;
    start[1] = e->n;
    if(w <= RIGHT) return 1;
    if(list_line(e)) return 1;              /* LST1 */
    bool list = false;
    for(int i = 0; i < e->n; i++) if(e->it[i].kind == IT_CHAR && e->it[i].code == ',') list = true;
    int rows = 0, a = 0;
    for(int pass = 0; pass < 3; pass++) {
        bool outer = list && !pass, over = false;
        if(pass == 2) list = false;        /* V210CASUI: ... and inside its elements */
        rows = 0; a = 0;
        while(a < e->n && rows < MAXROWS - 1) {
            int best = -1, whole = -1;
            for(int b = a + 1; b <= e->n; b++) {
                if(b < e->n && !row_can_start(e, b, list, outer)) continue;
                if(best < 0 || part_w(e, a, b) <= RIGHT) best = b;
                else break;
                item_t const *t = &e->it[b - 1];
                if(t->kind == IT_CHAR && (t->code == ' ' || t->code == ',') && part_w(e, a, b) <= RIGHT) whole = b;
            }
            if(cas_on && whole > 0 && best < e->n) best = whole;      /* V210CASUI: x=.. or x=..: a row ends after "or" before it ends inside a solution */
            if(part_w(e, a, best) > RIGHT) over = true;
            start[++rows] = a = best;
        }
        if(!over || (pass && !cas_on) || !list) break;         /* outer breaks alone left a row too wide: use every comma */
    }
    if(cas_on && !list) {                   /* V210CASUI: a matrix wider than the screen: one row that LEFT and RIGHT scroll, not cut */
        for(int r = 0; r < rows; r++) if(part_w(e, start[r], start[r + 1]) > RIGHT) { start[1] = e->n; return 1; }
    }
    if(a < e->n) start[rows] = e->n;      /* too many rows: the last takes the rest */
    return rows;
}
static expr_t row_part(expr_t const *e, int const *start, int r)
{
    expr_t part = *e;
    part.it = e->it + start[r];
    part.n = start[r + 1] - start[r];
    return part;
}

static int line_h_(expr_t const *e, bool result)
{
    int w, u, d;
    if(result && (w = wrap_rows(e)) > 1) return w * (21 + GAP);
    m2_measure(e, &w, &u, &d);
    int start[MAXROWS + 1];
    int rows = result ? term_rows(e, start) : 1;
    if(rows > 1) {
        int h = 0;
        for(int r = 0; r < rows; r++) {
            expr_t part = row_part(e, start, r);
            m2_measure(&part, &w, &u, &d);
            h += m2_ink_up(&part) + d + GAP;
        }
        return h;
    }
    return stack_up(e, result) + d + GAP;
}
#define line_h(e, r) line_h_((e), (r))

static int total_height(void)
{
    int h = 0;
    for(int i = 0; i < nhist; i++)
        h += line_h(hist[i].expr, false) + line_h(hist[i].res, true) + note_h(&hist[i]);
    return h + line_h(line, false) - GAP + 1;
}

/* Top (in history rows) and height of history line k (2i / 2i+1) */
static void line_span(int k, int *top, int *h)
{
    int y = 0;
    for(int i = 0; i < nhist; i++) {
        for(int j = 0; j < 2; j++) {
            int hh = line_h(j ? hist[i].res : hist[i].expr, j);
            if(2 * i + j == k) { *top = y; *h = hh - GAP + 2; return; }
            y += hh;
        }
        y += note_h(&hist[i]);
    }
    *top = y; *h = line_h(line, false) - GAP + 2;
}

#define VIEW (BOTTOM - TOP)

/* CG100+: the cursor is inside a command's brackets: its arguments are named in a bar above the tabs */
static void hint_update(void)
{
    hint_help = -1;
    hint_h = 0;
    if(!os_extras || tab || sel >= 0 || !line) return;
    if(cas_on) {
        cursor_t c = edit >= 0 && cur.e == line ? (cursor_t){ ACTIVE, ACTIVE->n } : cur;
        if(PART_QUIET(casapp) && cas_hint(&c, -1)) hint_h = CAS_HINT_H;
        return;
    }
    hint_help = cat_hint_find(ACTIVE, &cur, &hint_arg);
    if(hint_help >= 0) hint_h = CAT_HINT_H;
}

static void keep_visible(void)
{
    hint_update();
    bar_away = os_extras && !tab && sel >= 0 && set_v[SI_TOPBAR] == TOPBAR_AUTO;
    int const pad = bar_away ? TOP - 1 : 0;      /* (rows above TOP that show the history too) */
    int H = total_height();
    int k = sel >= 0 ? sel : edit >= 0 ? 2 * edit : -1;
    /* HIST1 (measured): the input line at the bottom is scrolled 2 rows further. V110KEYS: typed in as well as empty,
       and the lines above lit from there stay where they are */
    int most = H > VIEW ? H - VIEW + 2 : 0;
    if(k < 0 || k >= 2 * nhist) { scroll = most; return; }
    int t, h;
    line_span(k, &t, &h);
    if(os_extras && h > VIEW) {
        /* EZ3: a line taller than the view stays where tall_step put it, inside the line: arriving
           from below its last rows show, from above its first */
        if(scroll < t) scroll = t;
        if(scroll > t + h - VIEW) scroll = t + h - VIEW;
    }
    else {
        if(t + pad < scroll) scroll = t + pad;
        if(t + h > scroll + VIEW) scroll = t + h - VIEW;
    }
    if(scroll > most) scroll = most;
    if(scroll < 0) scroll = 0;
}

/* EZ3 (WhatUSay, 8 Dec: "a long binomial expansion ... cuts off the start of it and you cant
   scroll over"): a selected line taller than the view (a long expansion wrapped on many rows)
   is read a row at a time: UP / DOWN scroll through it first, and move on only at its ends */
#define TALL_STEP 30
static bool tall_step(int dir)
{
    if(!os_extras || sel < 0 || sel >= 2 * nhist) return false;
    int t, h;
    line_span(sel, &t, &h);
    if(h <= VIEW) return false;
    if(dir < 0 && scroll > t) { scroll = scroll - TALL_STEP < t ? t : scroll - TALL_STEP; return true; }
    if(dir > 0 && scroll < t + h - VIEW) { scroll = scroll + TALL_STEP > t + h - VIEW ? t + h - VIEW : scroll + TALL_STEP; return true; }
    return false;
}

/* KINBIG: the page keys in such a line: a page of it (they stood still on it) */
static bool tall_page(int dir)
{
    int at = scroll;
    for(int i = 0; i < VIEW / TALL_STEP; i++) if(!tall_step(dir)) break;
    return scroll != at;
}

static void scrollbar(int H)          /* H: total_height() */
{
    int y0 = bar_away ? 1 : 24, y1 = BOTTOM - 2, track = y1 - y0 + 1;
    if(H > VIEW) {
        /* HIST1 (measured): with the empty input line at the bottom the thumb is as long as for 2 rows fewer */
        int len = track * VIEW / (H - (sel < 0 && edit < 0 && m2_empty(line) ? 2 : 0));
        int top = y0 + (2 * scroll * track + H) / (2 * H);
        if(top + len - 1 > y1) top = y1 - len + 1;
        y0 = top; y1 = top + len - 1;
    }
    bar3(y0, y1);
}

static void draw_screen(void);

/* UX4: the Working viewer (Calculate, Formula Solver, Graph&Table Equation rows, Explore).
   Drawn like the Help page: the menu font for words and numbers, the small
   maths size for fractions, roots and powers, a row too wide for the screen
   carried on indented. A title row says what is being worked ("Working:
   trigsolve"; callers may set working_title first), then the question, a
   dotted rule, the method lines. UP/DOWN a row, PGUP/PGDOWN a page,
   LEFT/RIGHT a 2D piece wider than the screen; any other key returns. */
char working_title[48];

#define WV_TOP    24                      /* the title row */
#define WV_BODY   44                      /* the first row under it */
#define WV_LEFT   4
#define WV_INDENT 16
#define WV_WIDTH  (FR_W - 14)             /* text ends before the scrollbar */

/* wvline_t: working.h (UX9) */
static uint16_t wv_fg = OS_BLACK;         /* UX9: the Result tab draws its notes in blue */
static int wv_y0 = 23, wv_y1 = -1;        /* UX9: the rows text may be drawn on (-1: to the frame's bottom) */
static int wv_avail = 0;                  /* UX9: a width other than the viewer's (0: none) */
static bool wv_plain;                     /* UX9: the Result tab: its text as one string (AB.AC, no close dot) */
bool wv_read;                             /* V200FONT: words in the letters of what is read (readtext.h; working.h) */
bool working_notes;                       /* V200FONT: working_view's next page is one to read (Statistics' Help), not a Working */
#define WV_DOWN (wv_read ? rt_high() - 3 : 17)
#define WV_BASE (wv_read ? rt_base() - 14 : 0)     /* how much lower its base line is than the menu font's, which the small maths stands on */

/* the menu font's text for one character item (a token: its letters) */
static void wv_char(uint16_t code, char *t)
{
    if(code >= TOK_BASE) { snprintf(t, 24, "%s", m2_token_text(code)); return; }
    if(code == 0x99) code = wv_read ? 0x87 : '-';
    if(code == 0x87 && !wv_plain && !wv_read) code = '-';    /* minus and the answer's negative sign: the menu font has only '-' (UX9: the Result tab's text keeps 0x87, as its rows always drew it) */
    if(code < 0x100) { t[0] = (char)code; t[1] = 0; }
    else { t[0] = (char)(code >> 8); t[1] = (char)code; t[2] = 0; }
}

/* the menu font's '.' has wide sides: a point after a digit or a word is drawn closer, 9.8 not 9 .8 */
#define WV_DOT 2
static bool wv_tight_dot(expr_t const *e, int i)
{
    item_t const *it = &e->it[i];
    if(wv_plain || wv_read) return false;
    return it->kind == IT_CHAR && it->code == '.' && i > 0 && e->it[i - 1].kind == IT_CHAR && e->it[i - 1].code != ' ';
}

/* a fraction in the small maths font is made for an exponent: its bar is 5 rows above its line; in the
   Working it stands in a line of menu-font text, so it is drawn lower, its bar level with the middle of the text */
#define WV_FRAC_DROP 13
static int wv_drop(item_t const *it) { return it->kind == IT_FRAC ? WV_FRAC_DROP : 0; }

static int wv_item(expr_t const *e, int i, int *up, int *down)
{
    item_t const *it = &e->it[i];
    if(it->kind == IT_CHAR) {
        char t[24];
        wv_char(it->code, t);
        *up = 0; *down = WV_DOWN;
        if(wv_read) return rt_width(t, false);
        return os_text_width(OSF_MENU, t) - (wv_tight_dot(e, i) ? 2 * WV_DOT : 0);
    }
    expr_t one = *e;
    one.it = (item_t *)it; one.n = 1; one.cap = 1;
    int w;
    m2_small_line = true;
    m2_measure(&one, &w, up, down);
    m2_small_line = false;
    *up -= wv_drop(it) + WV_BASE; *down += wv_drop(it) + WV_BASE;
    return w;
}

/* how good a place to start a new screen line item i is: 3 after ", ", 2 before + - = < >, 1 after a space */
static int wv_break_before(expr_t const *e, int i)
{
    if(i <= 0 || i >= e->n) return 0;
    item_t const *p = &e->it[i - 1], *it = &e->it[i];
    #define IS(k, c) (e->it[k].kind == IT_CHAR && e->it[k].code == (c))
    if(IS(i - 1, '(')) return 0;                            /* V200BINOM: never (|-3x), nor a line of "+..." alone; */
    if(i + 1 < e->n && IS(i, '+') && IS(i + 1, '.')) return 0;
    bool op = it->kind == IT_CHAR && (it->code == '+' || it->code == 0x99 || it->code == 0x87 || it->code == '-' || it->code == '='
                                      || it->code == 0x10 || it->code == 0x12 || it->code == '<' || it->code == '>');
    if(p->kind == IT_CHAR && p->code == ',') return 3;
    if(p->kind == IT_CHAR && p->code == ' ' && i >= 2 && e->it[i - 2].kind == IT_CHAR && e->it[i - 2].code == ',') return 3;
    if(op && p->kind == IT_CHAR && p->code == ' ') return 2;
    if(op && i > 1) {                                       /* between terms; inside a bracket (-1) only if there is nowhere else */
        int depth = 0;
        for(int k = 0; k < i; k++) depth += IS(k, '(') - IS(k, ')');
        return depth > 0 && p->kind == IT_CHAR ? -1 : 2;
    }
    #undef IS
    if(p->kind == IT_CHAR && p->code == ' ') return 1;
    return 0;
}

/* a row cut into screen lines; returns the new count */
static int wv_lines(expr_t *e, wvline_t *L, int n, int max, bool rule)
{
    int i0 = 0, first = 1;
    if(!e->n && n < max) { L[n++] = (wvline_t){ e, 0, 0, WV_LEFT, 0, WV_DOWN, rule }; return n; }
    while(i0 < e->n && n < max) {
        int avail = (wv_avail ? wv_avail : WV_WIDTH - WV_LEFT) - (first ? 0 : WV_INDENT), w = 0, i = i0, brk = -1, bq = 0, in = -1, U = 0, D = WV_DOWN;
        while(i < e->n) {
            int u, d, iw = wv_item(e, i, &u, &d), q = i > i0 ? wv_break_before(e, i) : 0;
            /* the best place, the later one of two as good; a better one wins only in the second half */
            if(q < 0) in = i;
            else if(q && (q >= bq || w < avail / 2)) { brk = i; bq = q; }
            if(w + iw > avail && i > i0) break;
            w += iw;
            i++;
        }
        if(i < e->n && (brk > i0 || in > i0)) i = brk > i0 ? brk : in;
        else if(i < e->n) {                                     /* nowhere: at least not in the middle of a number, (-0.1153 */
            #define NUM(k) (e->it[k].kind == IT_CHAR && ((e->it[k].code >= '0' && e->it[k].code <= '9') || e->it[k].code == '.'))
            #define CH(k, c) (e->it[k].kind == IT_CHAR && e->it[k].code == (c))
            int k = i;
            if(NUM(k)) while(k > i0 && NUM(k - 1)) k--;
            if(k < i && k > i0 && (CH(k - 1, 0x87) || CH(k - 1, 0x99) || CH(k - 1, '-'))) k--;
            if(k < i && k > i0 && CH(k - 1, '(')) k--;
            if(k > i0) i = k;
            #undef NUM
            #undef CH
        }
        for(int k = i0; k < i; k++) {
            int u, d;
            wv_item(e, k, &u, &d);
            if(u > U) U = u;
            if(d > D) D = d;
        }
        L[n++] = (wvline_t){ e, i0, i, WV_LEFT + (first ? 0 : WV_INDENT), U, D, false };
        first = 0;
        i0 = i;
        while(i0 < e->n && e->it[i0].kind == IT_CHAR && e->it[i0].code == ' ') i0++;
    }
    if(rule && n) L[n - 1].rule = true;
    return n;
}

static int wv_h(wvline_t const *l) { return l->up + l->down + 3 + (l->rule ? 4 : 0); }

/* V200EDGES: a line of text at least partly on the page (the row that only partly fits is drawn between page_row()
   and page_row_end(), which cut it) */
static bool wv_seen(int L) { return L + 17 >= wv_y0 && L < (wv_y1 < 0 ? FR_H : wv_y1); }

static void wv_draw_line(wvline_t const *l, int y, int hx)
{
    int x = l->x - hx, L = y + l->up;
    char buf[200];
    int nb = 0;
    for(int i = l->i0; i <= l->i1; i++) {
        item_t const *it = i < l->i1 ? &l->e->it[i] : NULL;
        bool dot = it && wv_tight_dot(l->e, i);
        if(it && it->kind == IT_CHAR && !dot) {
            char t[24];
            wv_char(it->code, t);
            int tl = (int)strlen(t);
            if(nb + tl < (int)sizeof buf) { memcpy(buf + nb, t, tl); nb += tl; }
            continue;
        }
        if(nb) {
            buf[nb] = 0;
            if(wv_read) x += wv_seen(L) ? rt_text(FR_X + x, FR_Y + L, wv_fg, TR(buf), false) : rt_width(TR(buf), false);
            else if(wv_seen(L)) x = os_text(FR_X + x, FR_Y + L, OSF_MENU, wv_fg, buf) - FR_X;
            else x += os_text_width(OSF_MENU, buf);
            nb = 0;
        }
        if(!it) break;
        if(dot) {
            if(wv_seen(L)) os_text(FR_X + x - WV_DOT, FR_Y + L, OSF_MENU, wv_fg, ".");
            x += os_text_width(OSF_MENU, ".") - 2 * WV_DOT;
            continue;
        }
        expr_t one = *l->e;
        one.it = (item_t *)it; one.n = 1; one.cap = 1;
        int w, u, d;
        m2_small_line = true;
        m2_measure(&one, &w, &u, &d);
        if(wv_fg != OS_BLACK) m2_draw_color(&one, x, L + wv_drop(it) + WV_BASE, wv_fg);
        else m2_draw(&one, x, L + wv_drop(it) + WV_BASE, NULL);
        m2_small_line = false;
        x += w;
    }
    if(l->rule) {                                   /* a dotted rule under the question */
        int ry = L + l->down + 3;
        for(int rx = 0; rx < FR_W - 8; rx += 2)
            if(ry >= READ_TOP && ry < FR_H) gint_vram[DWIDTH * (FR_Y + ry) + FR_X + rx] = OS_BLACK;
    }
}

/* UX9: the same lines for the setup forms' Result tab (working.h) */
int wv_wrap(expr_t *e, wvline_t *L, int n, int max, int width)
{
    wv_avail = width;
    wv_plain = true;
    int n0 = n;
    n = wv_lines(e, L, n, max, false);
    wv_avail = 0;
    wv_plain = false;
    for(int i = n0; i < n; i++) L[i].x -= WV_LEFT;
    return n;
}
int wv_line_h(wvline_t const *l) { return wv_h(l); }
int wv_line_w(wvline_t const *l)
{
    int x = l->x;
    for(int k = l->i0; k < l->i1; k++) { int u, d; x += wv_item(l->e, k, &u, &d); }
    return x;
}
void wv_draw_at(wvline_t const *l, int x, int y, uint16_t fg, int y0, int y1)
{
    wv_fg = fg; wv_y0 = y0; wv_y1 = y1; wv_plain = true;
    wv_draw_line(l, y, -x);
    wv_fg = OS_BLACK; wv_y0 = 23; wv_y1 = -1; wv_plain = false;
}

static void wv_title(expr_t const *q, char *t, int size)
{
    if(working_title[0]) { snprintf(t, size, "%s", working_title); return; }
    char a[64];
    m2_to_ascii(q, a, sizeof a);
    int n = 0;
    while(n < 20 && ((a[n] >= 'a' && a[n] <= 'z') || (a[n] >= 'A' && a[n] <= 'Z'))) n++;
    /* a command around the whole line (trigsolve(...)), not sin(2x)/sin(x)+... */
    int depth = 0, end = -1;
    for(int i = n; a[i] && n >= 2 && a[n] == '('; i++) {
        if(a[i] == '(') depth++;
        if(a[i] == ')' && --depth == 0) { end = i; break; }
    }
    if(end > 0 && (!a[end + 1] || (a[end + 1] == ')' && !a[end + 2]))) { a[n] = 0; snprintf(t, size, "Working: %s", a); }
    else if(strchr(a, '=')) snprintf(t, size, "Working: solve");
    else snprintf(t, size, "Working");
}

#ifdef M2_HOST
#include <ctype.h>
#include <stdlib.h>
static void wv_log(expr_t const *e, char const *what)     /* SIM_TEXTLOG: each row whole (tests/worktest.py) */
{
    if(!getenv("SIM_TEXTLOG")) return;
    char a[400];
    m2_to_linear(e, a, sizeof a);
    fprintf(stderr, "%s ", what);
    for(unsigned char const *p = (unsigned char const *)a; *p; p++)
        fprintf(stderr, *p >= 0x20 && *p < 0x7f && *p != '\\' ? "%c" : "\\x%02x", *p);
    fputc('\n', stderr);
}
#else
#define wv_log(e, what) ((void)0)
#endif

/* V110DAILY: the Working's rows with an "=" for SHIFT 0's Clipboard list, each named by its text; the
   value copied is what comes after its last "=" */
static expr_t *const *wv_work;
static char (*wv_names)[30];
static int wv_eq(expr_t const *e)               /* where the value starts (0: no "=") */
{
    int from = 0;
    for(int i = 0; e && i < e->n; i++) if(e->it[i].kind == IT_CHAR && e->it[i].code == '=') from = i + 1;
    while(e && from < e->n && e->it[from].kind == IT_CHAR && e->it[from].code == ' ') from++;
    if(!e || from >= e->n) return 0;
    /* a value: no ":" "," "<" ">" after it, no word ("12 > 0: minimum" is not one) */
    int run = 0;
    for(int i = from; i < e->n; i++) {
        int c = e->it[i].kind == IT_CHAR ? e->it[i].code : -1;
        if(c == ':' || c == ',' || c == '<' || c == '>' || c == '\x10' || c == '\x12') return 0;
        run = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ? run + 1 : 0;
        if(run >= 3) return 0;
    }
    return from;
}
static bool wv_clip_row(int i, popitem_t *it, expr_t *out)
{
    expr_t const *e = wv_work[i];
    int from = wv_eq(e);
    if(!from) return false;
    char t[120];
    m2_to_linear(e, t, sizeof t);
    size_t m = sizeof wv_names[i] - 1;
    if(strlen(t) > m) { memcpy(wv_names[i], t, m - 3); strcpy(wv_names[i] + m - 3, "..."); }
    else strcpy(wv_names[i], t);
    it->label = wv_names[i];
    it->value = NULL;
    it->flags = 0;
    if(out) { expr_t *v = m2_copy_range(e, from, e->n); if(v) { cursor_t c = { out, 0 }; m2_insert_expr(&c, v); m2_free(v); } }
    return true;
}

/* CRITCALCFIX: the letters of a copy as the line it came from shows them (Lowercase Letters): the menu font draws them as they are */
static void as_drawn(expr_t *to, expr_t const *e)
{
    for(int i = 0; i < e->n && i < to->n; i++) {
        item_t const *a = &e->it[i];
        item_t *b = &to->it[i];
        bool name = i > 1 && e->it[i - 1].kind == IT_CHAR && e->it[i - 1].code == ' ' && e->it[i - 2].kind == IT_CHAR && e->it[i - 2].code >= 'a' && e->it[i - 2].code <= 'z';      /* Point A */
        if(a->kind == IT_CHAR) { if(a->code >= 'A' && a->code <= 'Z' && !name) b->code = m2_shown_code(e, i); continue; }
        if(a->a && b->a) as_drawn(b->a, a->a);
        if(a->b && b->b) as_drawn(b->b, a->b);
        if(a->c && b->c) as_drawn(b->c, a->c);
        if(a->d && b->d) as_drawn(b->d, a->d);
    }
}

static wvline_t const *wv_rows;
static int wv_high(int i) { return wv_h(&wv_rows[i]); }
static struct { char const *title; read_page_t pg; int top, hx; } wv_v;     /* the page on show */
static void wv_page(void)
{
    if(wv_read) rt_page();
    os_clear();
    os_status(cas_on ? &img_calc_status : ev_angle == ANGLE_DEG ? &img_calc_status_deg
              : ev_angle == ANGLE_GRA ? &img_calc_status_gra : &img_calc_status);
    if(!wv_v.top) {
        os_text(FR_X + WV_LEFT, FR_Y + WV_TOP, OSF_MENU, 0x001f, wv_v.title);
        for(int x = WV_LEFT; x < FR_W - 8; x += 2) gint_vram[DWIDTH * (FR_Y + WV_BODY - 3) + FR_X + x] = OS_BLACK;
    }
    int const y0 = read_y(&wv_v.pg, wv_v.top);
    int y = y0;
    m2_clip(y0 - 1, FR_H - 1);
    for(int i = read_line(&wv_v.pg, wv_v.top); i < wv_v.pg.n; i++) {
        int h = wv_h(&wv_rows[i]);
        bool whole = y + h - 3 <= FR_H;
        if(whole || page_row(y, h, y0, TO_PAGE)) wv_draw_line(&wv_rows[i], y, wv_v.hx);      /* V200EDGES: the last one cut */
        page_row_end();
        if(!whole) break;
        y += h;
    }
    m2_clip(23, BOTTOM);
    read_bar(&wv_v.pg, wv_v.top);
    if(wv_read) rt_sign();
}

void working_view(expr_t const *q, expr_t *const *work, int nwork)
{
    char title[64];
    wv_title(q, title, sizeof title);
    working_title[0] = 0;
    hint_h = 0;
    int max = 8 * (nwork + 1) + 8, n = 0;
    wvline_t *L = malloc(max * sizeof *L);
    expr_t **sm = malloc((nwork + 1) * sizeof *sm);
    if(!L || !sm) { free(L); free(sm); return; }
    for(int i = -1; i < nwork; i++) {
        expr_t const *e = i < 0 ? q : work[i];
        wv_log(e, i < 0 ? "WORKQ" : "WORK");
        sm[i + 1] = m2_copy(e, NULL, 0);
        if(!sm[i + 1]) continue;
        m2_set_small(sm[i + 1]);
        if(i < 0) as_drawn(sm[0], q);
    }
    bool const notes = working_notes;       /* V200FONT */
    working_notes = false;
    if(notes) { rt_page(); wv_read = rt_sized(); }
    wv_rows = L;
    wv_v.title = title;
    wv_v.top = wv_v.hx = 0;
    int maxx = 0;
    expr_t const *at_e = NULL;              /* laid out again: what the first line on show began with */
    int at_i = 0;
    wv_names = os_extras && nwork > 0 ? malloc(nwork * sizeof *wv_names) : NULL;      /* V110DAILY */
    key_wait_release();
    anim_settle(24, FR_H - 1);
    while(1) {
        if(!n) {
            int W = 0;
            for(int i = -1; i < nwork; i++) if(sm[i + 1]) n = wv_lines(sm[i + 1], L, n, max, i < 0);
            for(int i = 0; i < n; i++) {
                int const x = wv_line_w(&L[i]);
                if(x > W) W = x;
                if(at_e == L[i].e && at_i >= L[i].i0) wv_v.top = i + 1;
            }
            wv_v.pg = (read_page_t){ n, WV_BODY, FR_H + 3, wv_high, false };        /* (3: the gap under a line) */
            maxx = W > WV_WIDTH ? W - WV_WIDTH : 0;
            if(wv_v.top > read_last(&wv_v.pg)) wv_v.top = read_last(&wv_v.pg);
            if(!n) break;
        }
        wv_page();
        dupdate();
        if(os_extras && wv_names) { wv_work = work; clip_offer_rows(nwork, nwork - 1, wv_clip_row); }
        int k = key_wait();             /* BAT1: was a 500 ms timer that only waited again */
        if(k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDOWN) wv_v.top = read_key(&wv_v.pg, k, wv_v.top);
        else if(k == K_LEFT) { wv_v.hx -= 24; if(wv_v.hx < 0) wv_v.hx = 0; }
        else if(k == K_RIGHT) { wv_v.hx += 24; if(wv_v.hx > maxx) wv_v.hx = maxx; }
        else if(wv_read && (k == K_PLUS || k == K_MINUS || k == K_TOOLS)) {
            int const i = read_line(&wv_v.pg, wv_v.top);
            if(rt_tools(k, wv_page)) { at_e = wv_v.top ? L[i].e : NULL; at_i = L[i].i0; n = 0; }
        }
        else if(k != K_SHIFT && k != K_ALPHA) break;
    }
    wv_read = false;
    for(int i = 0; i <= nwork; i++) if(sm[i]) m2_free(sm[i]);
    free(sm);
    free(L);
    clip_offer_drop();          /* V110DAILY: (its rows are going) */
    free(wv_names);
    wv_names = NULL;
}
static void show_working(entry_t const *h) { working_view(h->expr, h->work, h->nwork); }

/* What a popup sees behind it: the screen without the cursor */
static void draw_behind(void)
{
    no_cursor = true;
    draw_screen();
    no_cursor = false;
}

static void draw(void)
{
    draw_screen();
    dupdate();
}

/* A line that is typed in (the input line, or a history line edited in place),
   main line at L: with the cursor when it is the active one, scrolled sideways
   to keep the cursor in view, with the blue markers where it goes on */
/* LST1: a list result wider than the screen (measured on OS 02.20): one row from the left edge, cut after
   x 359 with the blue arrow; LEFT / RIGHT on the highlighted line scroll it 24 px, the arrows are then yellow */
#define LIST_END list_end(true)          /* V101FIX: the lit bar: the history always has its scrollbar (was x 376) */
#define LIST_CLIP at_right(376)          /* ... and where a wide answer's text stops, as before (a digit after the arrow stays hidden) */
static int list_scroll_max(int w)
{
    int over = w - (TEXT_END + 1);
    return over > 0 ? (over + 23) / 24 * 24 : 0;
}
static void list_marker(int x, int L, uint16_t const *bits, bool left, bool lit)
{
    for(int pass = 0; pass < 2; pass++)
        for(int r = 0; r < 15; r++) {
            int yy = L + 3 + r, c0 = 15, c1 = -1;
            for(int c = 0; c < 15; c++)
                if((bits[r] >> (14 - (left ? 14 - c : c))) & 1) {
                    if(c < c0) c0 = c;
                    c1 = c;
                    if(pass && yy >= vtop && yy <= BOTTOM) gint_vram[DWIDTH * (FR_Y + yy) + FR_X + x + c] = lit ? 0xffe0 : 0x001f;
                }
            if(pass || c1 < 0) continue;
            uint16_t halo = lit ? OS_BLACK : OS_WHITE;
            if(yy >= vtop && yy <= BOTTOM)
                drect(FR_X + x + c0 - (left ? 2 : 1), FR_Y + yy, FR_X + (lit && x + c1 + 2 > LIST_END ? LIST_END : x + c1 + (left ? 1 : 2)), FR_Y + yy, halo);
            if(r == 0 || r == 14) {
                yy += r ? 1 : -1;
                if(yy >= vtop && yy <= BOTTOM) drect(FR_X + x + c0, FR_Y + yy, FR_X + x + c1, FR_Y + yy, halo);
            }
        }
}
void wv_scroll_mark(int x, int L, bool left) { list_marker(x, L, mark_right_line, left, false); }      /* UX9 (working.h) */
/* EZ3 (WhatUSay, 8 Dec): a CG100+ result wider than the screen that has nowhere to break (one long
   fraction) was drawn right-aligned, its start off the left edge for good. It is now shown as a
   wide list is (the OS's way for a long answer): from its start, the arrow at the edge saying there
   is more, LEFT / RIGHT on the highlighted answer scrolling it */
static bool wide_row(expr_t const *e)
{
    if(!os_extras || wrap_rows(e) > 1) return false;
    int w, u, d, start[MAXROWS + 1];
    m2_measure(e, &w, &u, &d);
    return w > RIGHT && term_rows(e, start) == 1;
}
static void list_row(entry_t *h, int y, int up, int down, int w, bool lit)
{
    if(h->rscroll > list_scroll_max(w)) h->rscroll = list_scroll_max(w);
    int s = h->rscroll, L = y + up, y0 = y < vtop ? vtop : y, y1 = y + up + down + 2 > BOTTOM ? BOTTOM : y + up + down + 2;
    if(lit && y0 <= y1) { drect(FR_X, FR_Y + y0, FR_X + LIST_END, FR_Y + y1, OS_BLACK);
                          theme_sel_rect(FR_X, FR_Y + y0, FR_X + LIST_END, FR_Y + y1); }
    m2_clip_x(0, LIST_CLIP);
    m2_whole_chars = true;                  /* (a character is drawn when it starts on the row: x 0 to 359) */
    if(lit) m2_draw_color(h->res, -s, L, OS_WHITE);
    else m2_draw(h->res, -s, L, NULL);
    m2_whole_chars = false;
    m2_clip_x(0, FR_W - 1);
    if(!lit && y0 <= y1) drect(FR_X + TEXT_END + 2, FR_Y + y0, FR_X + LIST_END, FR_Y + y1, OS_WHITE);
    if(s > 0) list_marker(3, L, lit ? mark_right_fill : mark_right_line, true, lit);
    if(w - s > TEXT_END + 1) list_marker(at_right(361), L, lit ? mark_right_fill : mark_right_line, false, lit);
}

static void draw_typing(expr_t *e, int L, int w, bool active)
{
    if(active) {
        /* Keep the cursor in view: measure where it lands, scroll, redraw */
        int cx = w - hscroll;           /* V110KEYS: at the line's end it is the line's width: no pass for it */
        if(cur.e != e || !e->n || cur.pos != e->n) {
            m2_clip(-1000, -1000);
            m2_draw(e, -hscroll, L, &cur);
            cx = m2_cursor_x;
        }
        /* ARR1: moving right, the line scrolls left 24 px at a time while the cursor would be
           at x 360 or right of it, the blue ▶'s left (measured: 20 digits scroll 24 px, 25 digits typed scroll 96 px and leave the
           cursor at x 354; the scrape's long-scroll frames fit x 360-365) */
        /* V110KEYS (measured): the character after the cursor stays in sight too; DEL starts over from the line's start */
        int nx = cur.pos < cur.e->n && cur.e == e ? part_w(e, cur.pos, cur.pos + 1) : cur.e != e && !cur.e->n ? (cur.e->small ? 8 : 18) :
                 cur.e->parent == e && (e->it[cur.e->parent_item].kind == IT_SQRT || e->it[cur.e->parent_item].kind == IT_NROOT) ? 6 : 0;
        if(nx > 18 && cur.e == e && e->it[cur.pos].kind != IT_CHAR) nx = 18;
        if(line_del) { cx += hscroll; hscroll = 0; }
        while(cx + nx >= at_right(360)) { hscroll += 24; cx -= 24; }
        /* moving left, the line scrolls right 24 px at a time whenever the
           cursor would be left of x 318 (measured: it stays at x 318-336) */
        while(cx < at_right(318) && cx + nx + 24 < at_right(360) && hscroll > 0) { hscroll -= 24; cx += 24; }
        if(hscroll < 0) hscroll = 0;
        m2_clip(vtop, BOTTOM);
    }
    else if(sel >= 0) hscroll = 0;
    int hs = active ? hscroll : 0;
    m2_clip_x(0, at_right(377));
    m2_whole_chars = true;
    /* ARR1: with the blue ▶ shown, a character that starts right of x 359 is left out (OS 02.20:
       "...890▶" without the next digit); one that starts before is drawn and the ▶ goes over it */
    bool rmark = w - hs >= at_right(378);
    if(rmark) m2_last_start = at_right(359);
    cursor_t const none = { NULL, 0 };      /* V110KEYS (measured): no cursor behind a popup, the brackets still in colour */
    m2_draw(e, -hs, L, active ? (no_cursor ? &none : &cur) : NULL);
    m2_last_start = 9999;
    m2_whole_chars = false;
    m2_clip_x(0, FR_W - 1);
    if(hs > 0) marker(3, L, mark_left_fill, false);
    if(rmark) marker(at_right(361), L, mark_right_fill, false);
}

/* PERF2: a setup field's typed line (catalog.h). V1APPS3: field_keep_x > 0: moving left, the
   line scrolls back while the cursor is left of that x (Graph&Table's rows, as Calculate's line);
   field_lmark_dx: the ◀'s place right of x0 */
int field_keep_x, field_lmark_dx = 1;
void field_line(expr_t const *e, cursor_t const *c, int x0, int x1, int L, int y0, int y1)
{
    static expr_t const *last;
    static int hs;
    int w, up, down, oy0, oy1, ox0, ox1;
    m2_measure(e, &w, &up, &down);
    m2_clip_get(&oy0, &oy1, &ox0, &ox1);
    if(e != last) { last = e; hs = 0; }
    int room = x1 - x0;
    bool over = w + (field_keep_x > 0 ? 17 : 3) > room;                 /* (3: the cursor after the last character; 17 V110KEYS, measured) */
    if(!over) hs = 0;
    else {
        if(c) {                                 /* where the cursor lands: nothing drawn */
            m2_clip(-1000, -1000);
            m2_draw(e, x0 - hs, L, c);
            int cx = m2_cursor_x;
            while(cx > x1 - (field_keep_x > 0 ? 17 : 18)) { hs += 24; cx -= 24; }             /* left of the blue ▶ */
            while(cx < (field_keep_x > 0 ? field_keep_x : x0 + 19) && hs > 0) { hs -= 24; cx += 24; }   /* right of the ◀ */
        }
        int most = w + 3 - (room - 18);          /* the end in view, the cursor left of x1 - 18 */
        if(field_keep_x > 0) most = hs;          /* (V1APPS3: 24 px steps only, measured: the cursor at 340 after 19 digits) */
        if(hs > most) hs = most;
        if(hs < 0) hs = 0;
    }
    bool lmark = hs > 0, rmark = over && x0 - hs + w > x1;
    m2_clip(y0 > oy0 ? y0 : oy0, y1 < oy1 ? y1 : oy1);
    m2_clip_x(x0, x1);
    m2_whole_chars = over;
    if(rmark) m2_last_start = x1 - 18;
    m2_draw(e, x0 - hs, L, c);
    m2_last_start = 9999;
    m2_whole_chars = false;
    m2_clip(oy0, oy1);
    m2_clip_x(ox0, ox1);
    mk_lo = y0; mk_hi = y1;
    if(lmark) marker(x0 + field_lmark_dx, L, mark_left_fill, false);
    if(rmark) marker(x1 - 16, L, mark_right_fill, false);
    mk_lo = 23; mk_hi = -1;
}

/* V110KEYS (measured): a line that is no maths line (Distribution's fields, a list's, a sheet's or a
   matrix's entry): whole items from the first one shown, no ◀ ▶; the cursor stays left of the last
   column, and moving or deleting left keeps one item in view before it */
void field_flat(expr_t const *e, cursor_t const *c, int x0, int x1, int L)
{
    static expr_t const *last;
    static int first;
    if(c && c->e != e) { field_line(e, c, x0, x1, L, -1000, 1000); return; }     /* inside a template */
    if(e != last) { last = e; first = 0; }
    int hs, w, up, down, ox0, ox1, oy0, oy1;
    if(first > e->n) first = 0;
    int pos = c ? c->pos : first;               /* no cursor (behind an error): as it was last shown */
    if(c && first >= pos) first = pos > 0 ? pos - 1 : 0;
    expr_t part = *e;
    part.n = pos;
    m2_measure(&part, &w, &up, &down);
    for(;; first++) {
        part.n = first;
        if(first) m2_measure(&part, &hs, &up, &down);
        else hs = 0;                            /* (an empty line measures as its box) */
        if(first >= pos || w - hs <= x1 - x0 - 17) break;
    }
    m2_clip_get(&oy0, &oy1, &ox0, &ox1);
    m2_clip_x(x0, x1);
    m2_whole_chars = true;
    m2_no_box = true;
    cursor_t const none = { NULL, 0 };          /* (the brackets keep their colours) */
    m2_value_line = e == conic_value_of;
    m2_draw(e, x0 - hs, L, c ? c : &none);
    m2_value_line = false;
    m2_no_box = false;
    m2_whole_chars = false;
    m2_clip_x(ox0, ox1);
}

/* V200EDGES: a note's row in the history, cut where the page ends (its last two rows are white) */
static void note_put(int y, uint16_t fg, char const *t)
{
    int const f = cas_on && os_text_width(OSF_MENU, t) > RIGHT ? OSF_NARROW : OSF_MENU;
    if(page_row(y, NOTE_H - 2, vtop, BOTTOM)) os_text(FR_X + RIGHT - os_text_width(f, t), FR_Y + y, f, fg, t);
    page_row_end();
}

static void calc_status(void)
{
    os_status(cas_on ? &img_calc_status : ev_angle == ANGLE_DEG ? &img_calc_status_deg
              : ev_angle == ANGLE_GRA ? &img_calc_status_gra : &img_calc_status);
    if(cas_on) os_text_raw(FR_X + at_right(377) - os_text_raw_width(OSF_MENU, "CAS"), FR_Y + 3, OSF_MENU, OS_WHITE, "CAS");
}

static void draw_screen(void)
{
    os_clear();
    hint_update();
    if(tab) { draw_list_tab(); return; }
    /* The top bar: Casio's is solid and goes on first. A see-through one goes on after the history, which then
       runs up to the frame's top; Auto-Hide leaves it off while the history is looked through, except while SHIFT
       or ALPHA is to be seen on it */
    int const how = os_extras ? set_v[SI_TOPBAR] : TOPBAR_SOLID;
    bool const away = how == TOPBAR_AUTO && sel >= 0 && mod == MOD_NONE && !clip_on;
    bar_away = how == TOPBAR_AUTO && sel >= 0;
    if(how == TOPBAR_SOLID) {
        calc_status();
        keypad_mod_icon(FR_X + 16, FR_Y);
    }
    else vtop = 0;

    m2_clip(vtop, BOTTOM);
    int y = TOP - scroll, w, up, down;
    for(int i = 0; i < nhist; i++) {
        for(int j = 0; j < 2; j++) {
            expr_t *e = j ? hist[i].res : hist[i].expr;
            int long_rows = j ? wrap_rows(e) : 1;
            if(long_rows > 1) {
                int rows = long_rows;
                int first = e->n % WRAP ? e->n % WRAP : WRAP;   /* the short row goes first */
                for(int r = 0; r < rows; r++) {
                    if(y + 21 + GAP <= vtop || y > BOTTOM) { y += 21 + GAP; continue; }      /* KINBIG: 135 rows, 7 of them shown */
                    int a = r ? first + (r - 1) * WRAP : 0, b = r ? a + WRAP : first;
                    expr_t part = *e;
                    part.it = e->it + a;
                    part.n = b - a;
                    int pw, pu, pd;
                    m2_measure(&part, &pw, &pu, &pd);
                    if(sel == 2 * i + j) {
                        int y0 = y < vtop ? vtop : y, y1 = y + 23 > BOTTOM ? BOTTOM : y + 23;      /* KINBIG: not over the status bar */
                        drect(FR_X + RIGHT - pw, FR_Y + y0, FR_X + RIGHT - 1, FR_Y + y1, OS_BLACK);
                        theme_sel_rect(FR_X + RIGHT - pw, FR_Y + y0, FR_X + RIGHT - 1, FR_Y + y1);
                    }
                    if(sel == 2 * i + j) m2_draw_color(&part, RIGHT - pw, y, OS_WHITE);
                    else m2_draw(&part, RIGHT - pw, y, NULL);
                    y += 21 + GAP;
                }
                continue;
            }
            m2_measure(e, &w, &up, &down);
            up = stack_up(e, j);
            int start[MAXROWS + 1];
            int rows = j ? term_rows(e, start) : 1;
            if(rows > 1) {
                for(int r = 0; r < rows; r++) {
                    expr_t part = row_part(e, start, r);
                    int pw, pu, pd;
                    m2_measure(&part, &pw, &pu, &pd);
                    pu = m2_ink_up(&part);
                    if(sel == 2 * i + j) {
                        int y0 = y, y1 = y + pu + pd + 2;
                        if(y0 < vtop) y0 = vtop;
                        if(y1 > BOTTOM) y1 = BOTTOM;
                        if(y0 <= y1) { drect(FR_X + RIGHT - pw, FR_Y + y0, FR_X + RIGHT - 1, FR_Y + y1, OS_BLACK);
                                       theme_sel_rect(FR_X + RIGHT - pw, FR_Y + y0, FR_X + RIGHT - 1, FR_Y + y1); }
                        m2_draw_color(&part, RIGHT - pw, y + pu, OS_WHITE);
                    }
                    else m2_draw(&part, RIGHT - pw, y + pu, NULL);
                    y += pu + pd + GAP;
                }
                continue;
            }
            int x = j ? RIGHT - w : 0;
            if(j && hist[i].val.kind == EVK_LIST && hist[i].val.n) x += 4;      /* LST1 (measured): "No Solution" ends at the screen's edge */
            if(j && w > RIGHT && (list_line(e) || wide_row(e))) {    /* LST1; EZ3: any answer too wide to break */
                list_row(&hist[i], y, up, down, w, sel == 2 * i + j);
                y += up + down + GAP;
                continue;
            }
            if(!j && i == edit) {                   /* edited in place: drawn as the input line is */
                draw_typing(e, y + up, w, true);
                m2_clip(vtop, BOTTOM);
                y += up + down + GAP;
                continue;
            }
            if(sel == 2 * i + j) {
                int y0 = y, y1 = y + up + down + 2;
                if(y0 < vtop) y0 = vtop;
                if(y1 > BOTTOM) y1 = BOTTOM;
                if(y0 <= y1) {
                    drect(FR_X + x, FR_Y + y0, FR_X + x + w - 1, FR_Y + y1, OS_BLACK);
                    theme_sel_rect(FR_X + x, FR_Y + y0, FR_X + x + w - 1, FR_Y + y1);
                }
                m2_draw_color(e, x, y + up, OS_WHITE);
            }
            else {
                if(!j && w > TEXT_END + 1) m2_clip_x(0, TEXT_END);
                m2_draw(e, x, y + up, NULL);
                m2_clip_x(0, FR_W - 1);
                if(!j && w > TEXT_END + 1) marker(at_right(361), y + up, mark_right_line, false);
            }
            y += up + down + GAP;
        }
        if(hist[i].area[0]) {                   /* PFIX3: the area's row, above the note */
            char const *nt = hist[i].area_alt && hist[i].area_dec[0] ? hist[i].area_dec : hist[i].area;
            note_put(y, OS_BLACK, nt);
            y += NOTE_H;
        }
        if(hist[i].note[0]) {                   /* UX3: the note under the result, right-aligned, small */
            note_put(y, hist[i].note_blue ? 0x001f : OS_BLACK, hist[i].note);
            y += NOTE_H;
        }
    }
    int H = y + scroll - TOP + line_h(line, false) - GAP + 1;       /* KINBIG: total_height(), as just drawn */
    m2_measure(line, &w, &up, &down);
    if(sel == 2 * nhist && sel >= 0 && !m2_empty(line)) {        /* the input line, highlighted */
        int y0 = y, y1 = y + up + down + 2;
        if(y1 > BOTTOM) y1 = BOTTOM;
        if(y0 <= y1) { drect(FR_X, FR_Y + y0, FR_X + w - 1, FR_Y + y1, OS_BLACK);
                       theme_sel_rect(FR_X, FR_Y + y0, FR_X + w - 1, FR_Y + y1); }
        m2_draw_color(line, 0, y + up, OS_WHITE);
    }
    else draw_typing(line, y + up, w, sel < 0 && edit < 0);
    m2_clip(0, FR_H - 1);
    vtop = 23;
    if(how != TOPBAR_SOLID && !away) {
        bool const glass = theme_glass_take();      /* (no room: solid) */
        calc_status();
        if(glass) theme_glass_lay();
        keypad_mod_icon(FR_X + 16, FR_Y);
        if(glass && mod != MOD_NONE) theme_glass_opaque(16, 0, 23, 23);
    }

    scrollbar(H);
    if(cas_on) {
        if(hint_h) cas_hint(&cur, BOTTOM + 1);
        return;
    }
    if(hint_help >= 0) cat_hint_draw(hint_help, hint_arg, FR_X, FR_Y + BOTTOM + 1, FR_W);
    os_tabs(&img_calc_tabs);
}

//--- Error popup -----------------------------------------------------------------

static void error_popup(char const *msg)
{
    if(part_told) return;       /* V210PARTERR */
    if(popup_reason(msg, NULL, draw_screen)) return;
    draw_screen();
    popup_dim();
    anim_shake();
    popup_surface(ERR_X, ERR_Y, ERR_W, ERR_H);
    os_panel(err_panel, ERR_W, 0, ERR_H, OS_X + ERR_X, OS_Y + ERR_Y, &panel_sign);
    /* why (Settings > Error Reasons; a CG100+ command's own reason: always). A
       reason too wide for one row, or written with a line break, takes two rows
       beside the icon, and the title moves up */
    char r1[64] = "";
    char const *r2 = NULL;
    if((set_reasons || cas_reason_show) && ev_reason) {
        if(popup_reason(msg, ev_reason, draw_screen)) return;       /* too long for the two rows below */
        char const *why = TR(ev_reason);        /* V200LANG: whole, then cut */
        char const *cut = lang_break(why);
        int n1 = cut ? (int)(cut - why) : (int)strlen(why);
        if(n1 > (int)sizeof r1 - 1) n1 = sizeof r1 - 1;
        memcpy(r1, why, n1);
        r1[n1] = 0;
        if(cut) r2 = cut + 1;
        else if(!strchr(msg, '\n') && os_text_raw_width(OSF_MENU, r1) > 274) {
            int at = -1;
            for(int i = n1 - 1; i > 0 && at < 0; i--) {
                if(r1[i] != ' ') continue;
                r1[i] = 0;
                if(os_text_raw_width(OSF_MENU, r1) <= 274) at = i;
            }
            if(at >= 0) r2 = why + at + 1;
            else { memcpy(r1, why, n1); r1[n1] = 0; }
        }
    }
    char const *nl = strchr(msg, '\n');        /* the OS's two-line messages */
    if(nl) {
        char l1[32];
        int n1 = (int)(nl - msg);          /* (no "%.*s": fxlibc has no '*') */
        if(n1 > (int)sizeof l1 - 1) n1 = sizeof l1 - 1;
        memcpy(l1, msg, n1);
        l1[n1] = 0;
        os_text(OS_X + 72, OS_Y + 86, OSF_MENU, OS_BLACK, l1);
        os_text(OS_X + 72, OS_Y + 104, OSF_MENU, OS_BLACK, nl + 1);
    }
    else os_text(OS_X + 72, OS_Y + (r2 ? 80 : 104), OSF_MENU, OS_BLACK, msg);
    char const *up = nl ? NULL : lang_beside(msg, -1), *down = lang_beside(nl ? nl + 1 : msg, 1);     /* V200LANG */
    if(up && !r2) os_text_raw(OS_X + 72, OS_Y + 86, OSF_MENU, OS_BLACK, up);
    if(down && !r2) os_text_raw(OS_X + 72, OS_Y + 122, OSF_MENU, OS_BLACK, down);
    if(r2) {
        os_text_raw(OS_X + 72, OS_Y + 100, OSF_MENU, OS_BLACK, r1);
        os_text_raw(OS_X + 72, OS_Y + 120, OSF_MENU, OS_BLACK, r2);
    }
    /* CRITCALCFIX: under the title, not under the icon (a two-line title with a wide reason: no room there) */
    else if(r1[0]) os_text_raw(OS_X + (os_text_raw_width(OSF_MENU, r1) > 274 ? 46 : 72), OS_Y + 128, OSF_MENU, OS_BLACK, r1);
    dupdate();
    key_wait_release();
    os_message_wait();
}


/* Calculate's Tools and Format popups also have the dotted rule above their
   first row while another row is lit (measured, OS 02.20) */
static void rule_above(int i, int y, bool s)
{
    if(i == 0 && !s)
        for(int x = 32; x <= 344; x += 2) gint_vram[DWIDTH * (OS_Y + y - 4) + OS_X + x] = OS_BLACK;
}

static int calc_popup_at(char const *title, popitem_t const *items, int n, int sel)
{
    popup_art = rule_above;
    popup_art_rule = true;          /* V110FILES: (only a rule: Large Text has the whole row) */
    int r = popup_list(title, items, n, sel, draw_behind);
    popup_art = NULL;
    popup_art_rule = false;
    return r;
}
static int calc_popup(char const *title, popitem_t const *items, int n) { return calc_popup_at(title, items, n, 0); }

/* FORMAT > Standard Form (3.42x10^07, written as Casio's Sci does), Ordinary Number (0.000074, 34200000): GCSE asks for both.
   10 figures, as Calculate shows; an ordinary number too long for the line stays in standard form */
static void gcse_form(double v, bool ordinary, expr_t *out)
{
    char t[64], *x;
    int n = snprintf(t, sizeof t, "%.9e", fabs(v));
    x = strchr(t, 'e');
    if(!x) return;
    int e = atoi(x + 1);
    if(ordinary && e < 18 && e > -14) {
        double r = strtod(t, NULL);                 /* 10 figures */
        char f[8];
        int dp = 9 - e;
        snprintf(f, sizeof f, "%%.%df", dp > 0 ? dp : 0);
        n = snprintf(t, sizeof t, f, r);
        x = NULL;
    }
    else { *x = 0; n = (int)(x - t); }
    if(strchr(t, '.')) { while(t[n - 1] == '0') t[--n] = 0; if(t[n - 1] == '.') t[--n] = 0; }
    m2_clear(out);
    cursor_t c = { out, 0 };
    if(v < 0) m2_insert_char(&c, 0x87);
    if(x) {
        t[n++] = (char)0xE6; t[n++] = (char)0xFC;
        t[n++] = (char)0xE6; t[n++] = (char)(e < 0 ? 0xFE : 0xFD);
        char d[8];
        int k = snprintf(d, sizeof d, "%02d", abs(e));
        for(int i = 0; i < k; i++) { t[n++] = (char)0xE5; t[n++] = (char)(0xC0 + d[i] - '0'); }
        t[n] = 0;
    }
    m2_insert_string(&c, t);
}

//--- KEYS1: the clipboard: SHIFT 0 (CLIP) and SHIFT . (PASTE) -----------------------
/* Software User's Guide v2.10 p.11 "Copying, Cutting, and Pasting Expressions", measured
   on Casio's emulator of OS 02.20 (8 Dec 2026):
   - SHIFT 0 marks the cursor as one end and the status bar shows the clip icon where
     SHIFT's goes; LEFT / RIGHT move the other end a whole item at a time (a fraction
     is one item) and the run between is drawn white on black, the line's full height,
     with no cursor; UP / DOWN do nothing; SHIFT 0 again starts it from the cursor;
   - OK or EXE: the "Clipboard" popup, 1 Copy, 2 Cut. Copy: the cursor stays where it
     is; Cut: the run goes, the cursor where it began;
   - DEL deletes the run (the clipboard keeps what it had); AC, BACK or any other key
     only end CLIP (the key does nothing else);
   - SHIFT . puts a copy of the clipboard in at the cursor (nothing when it is empty);
   - OK on a result in Calculate's history puts it in the line and in the clipboard.
   One clipboard for every app's input lines. */
static void undo_note(cursor_t const *c, int run);     /* V110DAILY (below) */
static expr_t *clipboard;
unsigned clip_gen;                      /* V110AUDITMATHS: goes up with each copy (Python keeps its own copied text: the newer one is pasted) */
static bool clip_on, clip_sent, clip_seen;
static expr_t *clip_e;
static int clip_at;
static uint16_t *clip_shot;
static uint16_t clip_under[23 * 23];        /* KEYS1: the status bar under CLIP's icon */
static int clip_ux, clip_uy;
static bool clip_under_ok;

bool keypad_clip(void) { return clip_on; }

static void clip_end(void)
{
    clip_on = false;
    m2_sel_e = NULL;
}

static void clip_start(cursor_t *c)
{
    clip_on = true;
    clip_under_ok = false;
    clip_sent = clip_seen = false;
    clip_e = c->e;
    clip_at = c->pos;
    m2_sel_e = c->e;
    m2_sel_a = m2_sel_b = c->pos;
}

expr_t const *clip_get(void) { return clipboard; }

void clip_put(expr_t const *e)
{
    if(clipboard) m2_free(clipboard);
    clipboard = e ? m2_copy(e, NULL, 0) : NULL;
    clip_gen++;
}

bool keypad_flat;
static void clip_paste(cursor_t *c)
{
    if(!clipboard || !clipboard->n) return;
    /* V110AUDITMATHS: a copied fraction goes into a one-line field as 1â6: the template is taller than the row */
    bool tall = false;
    for(int i = 0; i < clipboard->n; i++) if(clipboard->it[i].kind != IT_CHAR) tall = true;
    if(keypad_flat && tall) {
        char t[300];
        m2_to_label(clipboard, t, sizeof t);
        m2_insert_string(c, t);
    }
    else m2_insert_expr(c, clipboard);
}

int keypad_clip_filter(int k)
{
    if(!clip_on || k < 0 || k == K_SHIFT || k == K_ALPHA) return k;
    if(k == K_HOME || (clip_sent && !clip_seen)) { clip_end(); return k; }
    clip_sent = true;
    clip_seen = false;
    return k | K_CLIPKEY;
}

/* the popup's screen behind, for an editor that has no drawing to give */
static void clip_shot_behind(void)
{
    if(clip_shot) memcpy(gint_vram, clip_shot, (size_t)DWIDTH * DHEIGHT * sizeof *clip_shot);
}

void keypad_mod_icon(int x, int y)
{
    keypad_mod_used(false);

    /* KEYS1 (measured): the icon is 23 columns; the 24th of the pictures is the status
       bar's own (Graph&Table's is black there, HOME's and Calculate's are not) */
    bopti_image_t const *img = mod == MOD_SHIFT || mod == MOD_ALOCK_SHIFT ? &img_mod_shift
        : clip_on ? &img_mod_clip : mod == MOD_ALPHA ? &img_mod_alpha : mod == MOD_ALOCK ? &img_mod_alock : NULL;
    if(img) {
        if(clip_on && !clip_under_ok) {             /* what is under it, for a popup over a snapshot */
            for(int r = 0; r < 23; r++) memcpy(&clip_under[23 * r], &gint_vram[DWIDTH * (y + r) + x], 23 * sizeof *clip_under);
            clip_ux = x; clip_uy = y; clip_under_ok = true;
        }
        dsubimage(x, y, img, 0, 0, 23, 23, DIMAGE_NONE);
    }
}

/* V110DAILY: any answer into the clipboard. A result screen offers the answer it has lit each time it draws
   it (clip_offer, clip_offer_num); SHIFT 0 there (CLIP, which has nothing to mark on a result) opens the
   Clipboard popup with Copy, as SHIFT 0 then OK does on a typed line, and SHIFT . puts it into any input line
   of any app. The offer lasts until the next key (os_key_filter: clip_offer_key). */
static expr_t *offer;
void clip_offer(expr_t const *e)
{
    if(!os_extras) return;
    if(offer) m2_free(offer);
    offer = e && e->n ? m2_copy(e, NULL, 0) : NULL;
}
void clip_offer_num(double d)
{
    expr_t *e = os_extras ? m2_new(NULL, 0, false) : NULL;
    if(!e) return;
    ev_show(ev_real(d), 2, e);
    clip_offer(e);
    m2_free(e);
}
/* or a screen of several values (Statistics' results): row(i, item, out) gives row i's name and value
   as shown (false: not a value), and its value into out when out is not NULL */
static bool (*offer_row)(int i, popitem_t *it, expr_t *out);
static int offer_n, offer_sel;
void clip_offer_rows(int n, int sel, bool (*row)(int, popitem_t *, expr_t *))
{
    if(!os_extras) return;
    clip_offer_drop();
    offer_row = row; offer_n = n; offer_sel = sel;
}
bool clip_value(char const *s, expr_t *out)
{
    /* after its last = or :, else its last word */
    char const *v = NULL, *base = strstr(s, " in base ");
    if(s[0] == '(' && s[1] && s[2] == ')' && s[3] == ' ') s += 4;       /* (the letter of a part) */
    if(base) v = s;
    for(char const *p = base ? "" : s; *p; p++) {
        unsigned char u = (unsigned char)*p;
        if(u == '(') break;                             /* (a second reading: "10001 (17)") */
        if(u == '=' || u == ':') v = p + 1;
        if((u == 0xe5 || u == 0xe6) && p[1]) p++;
    }
    bool named = v != NULL, digit = false, two = true;
    if(!v) { v = strrchr(s, ' '); v = v ? v + 1 : s; }
    while(*v == ' ') v++;
    char t[72], e[8] = "";
    int n = 0, m = 0;
    if(*v == '-' || *v == '\x87') { t[n++] = '\x87'; v++; }
    int const first = n;
    for(; n < (int)sizeof t - 1; v++) {
        if(*v >= '0' && *v <= '9') { digit = true; two &= *v < '2'; }
        else if(*v >= 'A' && *v <= 'F') two = false;
        else if(*v == '/' && n > first && v[1] >= '0' && v[1] <= '9') { t[n++] = '\xb9'; two = false; continue; }
        else if(*v == ' ' && two && n > first && strspn(v + 1, "01") == 4) continue;       /* bits in fours */
        else if(*v != '.') break;
        t[n++] = *v;
    }
    t[n] = 0;
    if(n == first || (!digit && !base && !strstr(s, "Hex") && !strstr(s, "hex"))) return false;
    if(!strncmp(v, "\xa9" "10", 3)) {                    /* x10 to a power: ^-5, or raised digits */
        v += 3;
        if(*v == '^') { v++; while(m < 6 && (*v == '-' || (*v >= '0' && *v <= '9'))) e[m++] = *v++; }
        else while(m < 6 && (unsigned char)*v == 0xe5 && ((unsigned char)v[1] == 0xcc || (unsigned char)(v[1] - 0xc0) < 10)) { e[m++] = (unsigned char)v[1] == 0xcc ? '-' : (char)('0' + (unsigned char)v[1] - 0xc0); v += 2; }
        if(!m) return false;
        e[m] = 0;
    }
    if(*v && !(named && (*v == ' ' || *v == ',')) && strncmp(v, " (", 2)) return false;       /* (its unit may follow) */
    if(!out) return true;
    cursor_t c = { out, 0 };
    m2_insert_string(&c, t);
    if(e[0]) {
        for(char *p = e; *p; p++) if(*p == '-') *p = '\x87';
        m2_insert_string(&c, "\xa9" "10");
        m2_insert_template(&c, IT_POW);
        m2_insert_string(&c, e);
        m2_right(&c);
    }
    return true;
}
bool clip_offered(void) { return offer != NULL || offer_row != NULL; }
void clip_offer_drop(void) { if(offer) m2_free(offer); offer = NULL; offer_row = NULL; }
/* SHIFT 0 on a screen of values: Clipboard lists them (name, value), the one picked is copied */
static void offer_rows_copy(void)
{
    bool (*row)(int, popitem_t *, expr_t *) = offer_row;
    int n = offer_n, sel = offer_sel;
    offer_row = NULL;
    popitem_t *it = malloc((n > 0 ? n : 1) * sizeof *it);
    int *at = malloc((n > 0 ? n : 1) * sizeof *at), m = 0, first = 0;
    if(it && at)
        for(int i = 0; i < n; i++)
            if(row(i, &it[m], NULL)) { if(i <= sel) first = m; at[m++] = i; }
    if(m) {
        size_t bytes = (size_t)DWIDTH * DHEIGHT * sizeof *clip_shot;
        clip_shot = malloc(bytes);
        if(clip_shot) { memcpy(clip_shot, gint_vram, bytes); os_mod_unpatch(clip_shot); }
        int p = popup_list("Clipboard", it, m, first, clip_shot_behind);
        if(p >= 0) {
            expr_t *e = m2_new(NULL, 0, false);
            if(e) {
                popitem_t dummy;
                row(at[p], &dummy, e);
                if(clipboard) m2_free(clipboard);
                clipboard = e;
                clip_gen++;
            }
        }
        if(clip_shot) { memcpy(gint_vram, clip_shot, bytes); free(clip_shot); clip_shot = NULL; }
        dupdate();
    }
    free(it);
    free(at);
    clip_offer_drop();
    offer_row = row; offer_n = n; offer_sel = sel;
}

/* SHIFT 0 on the offer: the Clipboard popup over the screen as it is; Copy puts the value in
   the clipboard (SHIFT . pastes it into any input). The screen is put back as it was. */
static bool clip_took;             /* Copy was picked in the popup below */

void clip_offer_copy(void)
{
    clip_took = false;
    if(offer_row) { offer_rows_copy(); return; }
    expr_t *mine = offer;
    if(!mine) return;
    offer = NULL;               /* (the popup's keys would drop it) */
    size_t n = (size_t)DWIDTH * DHEIGHT * sizeof *clip_shot;
    clip_shot = malloc(n);
    if(clip_shot) { memcpy(clip_shot, gint_vram, n); os_mod_unpatch(clip_shot); }
    static char const *const items[1] = { "Copy" };
    if(popup_plain("Clipboard", items, 1, clip_shot_behind) == 0) {
        if(clipboard) m2_free(clipboard);
        clipboard = m2_copy(mine, NULL, 0);
        clip_gen++;
        clip_took = true;
    }
    if(clip_shot) { memcpy(gint_vram, clip_shot, n); free(clip_shot); clip_shot = NULL; }
    dupdate();
    clip_offer_drop();
    offer = mine;               /* the screen is as it was: still on offer */
}

/* A key while CLIP is on (k without K_CLIPKEY) */
static void clip_key(cursor_t *c, int k, void (*behind)(void))
{
    clip_seen = true;
    int m = mod;
    mod = (m == MOD_ALOCK || m == MOD_ALOCK_SHIFT) ? MOD_ALOCK : MOD_NONE;
    if(!c || c->e != clip_e) { clip_end(); return; }
    if(k == K_LEFT || k == K_RIGHT) {
        if(k == K_LEFT && c->pos > 0) c->pos--;
        if(k == K_RIGHT && c->pos < c->e->n) c->pos++;
        m2_sel_b = c->pos;
        return;
    }
    if(k == K_UP || k == K_DOWN) return;
    if(k == K_0 && (m == MOD_SHIFT || m == MOD_ALOCK_SHIFT)) { clip_start(c); return; }
    int a = clip_at < c->pos ? clip_at : c->pos, b = clip_at < c->pos ? c->pos : clip_at;
    clip_on = false;                    /* (the run stays lit behind the popup: measured) */
    if(k != K_OK && k != K_EXE) m2_sel_e = NULL;
    if(k == K_DEL) {
        undo_note(c, 3);                /* V110DAILY */
        m2_delete_range(c->e, a, b);
        c->pos = a;
        return;
    }
    if(k != K_OK && k != K_EXE) return;
    static char const *const items[2] = { "Copy", "Cut" };
    if(!behind) {
        clip_shot = malloc((size_t)DWIDTH * DHEIGHT * sizeof *clip_shot);
        if(clip_shot) {
            memcpy(clip_shot, gint_vram, (size_t)DWIDTH * DHEIGHT * sizeof *clip_shot);
            /* the icon goes with the mode (measured: none over the popup) */
            if(clip_under_ok)
                for(int r = 0; r < 23; r++)
                    memcpy(&clip_shot[DWIDTH * (clip_uy + r) + clip_ux], &clip_under[23 * r], 23 * sizeof *clip_under);
            else os_mod_unpatch(clip_shot);
        }
    }
    int r = popup_plain("Clipboard", items, 2, behind ? behind : clip_shot_behind);
    free(clip_shot);
    clip_shot = NULL;
    m2_sel_e = NULL;
    if(r != 0 && r != 1) return;
    expr_t *p = m2_copy_range(c->e, a, b);
    if(p) {
        if(clipboard) m2_free(clipboard);
        clipboard = p;
        clip_gen++;
    }
    if(r == 1) {
        undo_note(c, 3);                /* V110DAILY */
        m2_delete_range(c->e, a, b);
        c->pos = a;
    }
}

//--- V110DAILY: Undo and Redo in every input line (SHIFT BACK, SHIFT OK: os.h K_UNDO, K_REDO) ---------
/* The steps belong to one line (the outermost expression of the cursor's): another line starts afresh, and
   so does a line freed (math2d.c m2_watch). A run of typing is one step, a run of DEL another; a paste, a cut
   and AC are a step each; a cursor move ends a run. UNDO_N steps back, and as many forward again. */
#define UNDO_N 8
static expr_t *u_line;
static expr_t *u_was[2][UNDO_N];        /* [0] undo, [1] redo: copies of the whole line */
static int16_t u_pos[2][UNDO_N];        /* the cursor in it (-1: inside a template: the end) */
static uint8_t u_n[2], u_run;           /* u_run: 1 typing, 2 DEL (0: none going on) */
static bool u_busy;

static expr_t *u_root(expr_t *e) { while(e->parent) e = e->parent; return e; }
static void u_drop(int s) { while(u_n[s]) m2_free(u_was[s][--u_n[s]]); }
static void u_push(int s, expr_t const *line, int pos)
{
    expr_t *c = m2_copy(line, NULL, 0);
    if(!c) return;
    if(u_n[s] == UNDO_N) {
        m2_free(u_was[s][0]);
        memmove(u_was[s], u_was[s] + 1, sizeof *u_was[s] * (UNDO_N - 1));
        memmove(u_pos[s], u_pos[s] + 1, sizeof *u_pos[s] * (UNDO_N - 1));
        u_n[s]--;
    }
    u_was[s][u_n[s]] = c;
    u_pos[s][u_n[s]++] = (int16_t)pos;
}
static void undo_cleared(expr_t *e);
static void u_line_is(expr_t *line)
{
    if(line == u_line && m2_watch == line) return;
    u_drop(0); u_drop(1);
    u_line = m2_watch = line;
    m2_watch_clear = undo_cleared;
    u_run = 0;
}
/* before an edit: run 1 typing, 2 DEL, 3 a step of its own */
/* CRITCALCFIX: an old line changed and worked out again: what it said before (NULL: nothing to bring back), which line
   (its expression), and which key brings it back */
static expr_t *back_e, *back_line;
static int back_key;
static void back_drop(void) { m2_free(back_e); back_e = back_line = NULL; }

static void undo_note(cursor_t const *c, int run)
{
    if(!os_extras || u_busy) return;
    expr_t *line = u_root(c->e);
    u_line_is(line);
    if(run == u_run && run != 3) return;
    u_run = run == 3 ? 0 : run;
    u_drop(1);
    u_push(0, line, c->e == line ? c->pos : -1);
}
static void undo_cleared(expr_t *e) { cursor_t c = { e, e->n }; undo_note(&c, 3); }     /* AC (math2d.c) */
/* SHIFT BACK / SHIFT OK on the line c is in; true when it changed */
static bool undo_key(cursor_t *c, int k)
{
    expr_t *line = u_root(c->e);
    u_line_is(line);
    int s = k == K_REDO;
    u_run = 0;
    if(!u_n[s]) return false;
    u_push(!s, line, c->e == line ? c->pos : -1);
    expr_t *was = u_was[s][--u_n[s]];
    int pos = u_pos[s][u_n[s]];
    u_busy = true;
    m2_clear(line);
    cursor_t t = { line, 0 };
    m2_insert_expr(&t, was);
    u_busy = false;
    m2_free(was);
    c->e = line;
    c->pos = pos >= 0 && pos <= line->n ? pos : line->n;
    return true;
}

/* "Delete Line?" / "Delete All?": popup_ask's dialog (title at y 49), which
   also has the dotted rule above OK while Cancel is lit (measured). True on OK. */
static bool calc_ask(char const *title)
{
    int sel = 0;
    bool under1 = true;
    key_wait_release();
    while(1) {
        popup_under(draw_behind, &under1);
        popup_frame(35, 132);
        os_text(OS_X + 43, OS_Y + 49, OSF_MENU, OS_BLACK, title);
        for(int k = 0; k < 2; k++) {
            int y = 111 + 25 * k;
            bool s = k == sel;
            popup_row(y, s, false, false);
            if(!k && !s) rule_above(0, y, false);
            popup_badge(40, y - 2, k, s);
            os_text(OS_X + 67 + popup_num_dx(), OS_Y + y, OSF_MENU, s ? OS_WHITE : OS_BLACK, k ? "Cancel" : "OK");
        }
        dupdate();
        os_hotkeys = true;
        int k = key_wait();
        os_hotkeys = false;
        if(k == K_UP || k == K_DOWN) sel ^= 1;
        if(k == K_1 || k == K_2) { sel = k != K_1; break; }
        if(k == K_OK || k == K_EXE) break;
        if(k == K_BACK || k == K_AC || k == K_HOME) { sel = 1; break; }     /* V110DAILY: HOME too */
    }
    key_wait_release();
    return sel == 0;
}

//--- Menus: SETTINGS, VARIABLE, CATALOG (contents read off the real OS) -----------

#define format_menu set_format_menu

//--- Input ---------------------------------------------------------------------

typedef struct { int key; int kind; char const *text; } action_t;
enum { A_TEXT = 100, A_TOKEN, A_POW2, A_EPOW, A_EXP10, A_INS, A_CLIP, A_PASTE };

/* What each key types: plain, after SHIFT, after ALPHA (from the scrape of
   Calculate/keys on OS 02.20). Codes: ° 8C, θ E647, → E691, ∠ 7F54, i 7F50,
   π E64F, x 90, (-) 87, ×10 E6F4 E6F5. */
static action_t const plain[] = {
    { K_0, A_TEXT, "0" }, { K_1, A_TEXT, "1" }, { K_2, A_TEXT, "2" }, { K_3, A_TEXT, "3" },
    { K_4, A_TEXT, "4" }, { K_5, A_TEXT, "5" }, { K_6, A_TEXT, "6" }, { K_7, A_TEXT, "7" },
    { K_8, A_TEXT, "8" }, { K_9, A_TEXT, "9" }, { K_DOT, A_TEXT, "." },
    { K_PLUS, A_TEXT, "+" }, { K_MINUS, A_TEXT, "-" }, { K_MUL, A_TEXT, CH_MUL },
    { K_DIV, A_TEXT, CH_DIV }, { K_LPAR, A_TEXT, "(" }, { K_RPAR, A_TEXT, ")" },
    { K_COMMA, A_TEXT, "," }, { K_XTT, A_TEXT, "\x90" },
    { K_SIN, A_TOKEN, (char const *)(uintptr_t)TOK_SIN },
    { K_COS, A_TOKEN, (char const *)(uintptr_t)TOK_COS },
    { K_TAN, A_TOKEN, (char const *)(uintptr_t)TOK_TAN },
    { K_FRAC, IT_FRAC, NULL }, { K_SQRT, IT_SQRT, NULL }, { K_POW, IT_POW, NULL },
    { K_SQUARE, A_POW2, NULL }, { K_EXP, A_EPOW, NULL }, { K_EXP10, A_EXP10, NULL },
};
static action_t const shifted[] = {
    { K_XTT, A_TEXT, "\xE6\x91" }, { K_FRAC, IT_MIXED, NULL }, { K_SQRT, IT_NROOT, NULL },
    { K_POW, IT_LOGB, NULL },
    { K_SQUARE, A_TOKEN, (char const *)(uintptr_t)TOK_LOG },
    { K_EXP, A_TOKEN, (char const *)(uintptr_t)TOK_LN },
    { K_COMMA, A_TEXT, ":" },
    { K_SIN, A_TOKEN, (char const *)(uintptr_t)TOK_ASIN },
    { K_COS, A_TOKEN, (char const *)(uintptr_t)TOK_ACOS },
    { K_TAN, A_TOKEN, (char const *)(uintptr_t)TOK_ATAN },
    { K_LPAR, A_TEXT, "=" }, { K_PLUS, A_TEXT, "\x8C" }, { K_MINUS, A_TEXT, "\x87" },
    { K_1, A_TEXT, "r" }, { K_2, A_TEXT, "\xE6\x47" }, { K_4, A_TEXT, "[" }, { K_5, A_TEXT, "]" },
    { K_7, A_TEXT, "\xE6\x4F" }, { K_8, A_TEXT, "\x7F\x54" }, { K_9, A_TEXT, "\x7F\x50" },
    { K_DEL, A_INS, NULL },
    { K_0, A_CLIP, NULL }, { K_DOT, A_PASTE, NULL },      /* KEYS1: CLIP and PASTE, printed over 0 and . */
};
static action_t const alpha[] = {
    { K_XTT, A_TEXT, "A" }, { K_FRAC, A_TEXT, "B" }, { K_SQRT, A_TEXT, "C" }, { K_POW, A_TEXT, "D" },
    { K_SQUARE, A_TEXT, "E" }, { K_EXP, A_TEXT, "F" }, { K_COMMA, A_TEXT, "G" }, { K_SIN, A_TEXT, "H" },
    { K_COS, A_TEXT, "I" }, { K_TAN, A_TEXT, "J" }, { K_LPAR, A_TEXT, "K" }, { K_RPAR, A_TEXT, "L" },
    { K_MUL, A_TEXT, "S" }, { K_DIV, A_TEXT, "T" }, { K_PLUS, A_TEXT, "X" }, { K_MINUS, A_TEXT, "Y" },
    { K_0, A_TEXT, "Z" }, { K_1, A_TEXT, "U" }, { K_2, A_TEXT, "V" }, { K_3, A_TEXT, "W" },
    { K_4, A_TEXT, "P" }, { K_5, A_TEXT, "Q" }, { K_6, A_TEXT, "R" }, { K_7, A_TEXT, "M" },
    { K_8, A_TEXT, "N" }, { K_9, A_TEXT, "O" }, { K_DOT, A_TEXT, " " }, { K_EXP10, A_TEXT, "\"" },
    { K_FORMAT, A_TOKEN, (char const *)(uintptr_t)TOK_ANS },
};

static action_t const *lookup(action_t const *t, int n, int key)
{
    for(int i = 0; i < n; i++)
        if(t[i].key == key) return &t[i];
    return NULL;
}

/* CG100+: the braces a list, set or dict is written with, after SHIFT on 6 and on × (nothing on the OS) */
static action_t const *lookup_shifted(int k)
{
    static action_t const braces[] = { { K_6, A_TEXT, "{" }, { K_MUL, A_TEXT, "}" } };
    action_t const *a = lookup(shifted, sizeof shifted / sizeof *shifted, k);
    return a || !os_extras ? a : lookup(braces, 2, k);
}

/* Typing an operator first on a new line puts Ans in front of it */
static bool ans_fresh;      /* HIST1 (measured): only straight after a result; typing or moving into the history ends it */
static void auto_ans(action_t const *a)
{
    if(no_auto_ans || nhist == 0 || edit >= 0 || !m2_empty(line) || cur.e != line || !ans_fresh) return;
    bool op = (a->kind == A_TEXT && (!strcmp(a->text, "+") || !strcmp(a->text, "-")
            || !strcmp(a->text, CH_MUL) || !strcmp(a->text, CH_DIV) || !strcmp(a->text, "\xE6\x91") || !strcmp(a->text, "\x7F\x54")))     /* WA1: the polar mark (cx1) */
            || a->kind == A_POW2 || a->kind == IT_POW
            || (a->kind == A_EXP10 && set_x10() == 0);      /* EZ1: ×10^ (Power) types ×: Ans×10^ (measured) */
    if(!op) return;
    value_t const *last = &hist[nhist - 1].val;
    if(last->kind == EVK_MAT || last->kind == EVK_VCT) mat_insert_ans(&cur);
    else if(last->kind == EVK_LIST) lst_insert_ans(&cur);        /* LST1 */
    else m2_insert_char(&cur, TOK_ANS);
}

/* Is there a value just before the cursor for ^ / x² to raise? */
static bool has_base(void)
{
    if(cur.pos == 0) return false;
    item_t const *it = &cur.e->it[cur.pos - 1];
    if(it->kind != IT_CHAR) return true;
    uint16_t k = it->code;
    if(k >= TOK_BASE) return k == TOK_ANS;
    return !(k == '+' || k == '-' || k == 0xA9 || k == 0xB9 || k == '(' || k == ',' || k == '='
          || k == ':' || k == 0x87 || k == 0xE691);
}

/* Is the cursor in the exponent of a ×10 number? (digits and (-) only) */
static bool in_exp10(void)
{
    expr_t *e = cur.e;
    if(!e->parent) return false;
    expr_t *p = e->parent;
    int i = e->parent_item;
    return p->it[i].kind == IT_POW && i > 0 && p->it[i - 1].kind == IT_CHAR && p->it[i - 1].code == 0xE6F5;
}

/* The item after the cursor is the bracket that closes a CG100+ command: solve(x=2|) */
static bool own_bracket(cursor_t const *c)
{
    expr_t const *e = c->e;
    if(c->pos >= e->n || e->it[c->pos].kind != IT_CHAR || e->it[c->pos].code != ')') return false;
    int depth = 0, i = c->pos - 1;
    for(; i >= 0; i--) {
        if(e->it[i].kind != IT_CHAR) continue;
        if(e->it[i].code == ')') depth++;
        else if(m2_opens(e->it[i].code) && depth-- == 0) break;
    }
    if(i < 0) return false;
    if(cas_on) return e->it[i].code >= 0xF100;          /* (its commands bring theirs) */
    if(e->it[i].code != '(') { char const *t = m2_token_text(e->it[i].code); return cas_is_command(t) || !strcmp(t, "giac("); }
    char name[20] = "";
    int from = i, n = 0;
    while(from > 0 && i - from < 16 && e->it[from - 1].kind == IT_CHAR && e->it[from - 1].code < 128 && isalnum(e->it[from - 1].code)) from--;
    while(from <= i) name[n++] = (char)e->it[from++].code;
    name[n] = 0;
    return n > 1 && cas_is_command(name);
}

static void clip_start(cursor_t *c);
static void clip_paste(cursor_t *c);
static bool cas_types(action_t const *a);
static void do_action(action_t const *a)
{
    if(cas_on && cas_types(a)) return;
    if(a->kind == A_CLIP) { clip_start(&cur); return; }        /* KEYS1 */
    if(a->kind == A_PASTE) { clip_paste(&cur); return; }
    /* NB1 (measured, OS 02.20): MINUS first in a ×10 exponent is its sign (2 EXP10 MINUS 3 is 2×10⁻³;
       CG100+ dropped it and answered 2000) */
    bool exp_sign = in_exp10() && cur.pos == 0 && a->kind == A_TEXT && !strcmp(a->text, "-");       /* (V110KEYS, measured: drawn as the minus of 2^-3) */
    if(in_exp10() && !exp_sign && !(a->kind == A_TEXT && ((a->text[0] >= '0' && a->text[0] <= '9' && !a->text[1])
                                             || (unsigned char)a->text[0] == 0x87)))
        return;
    if(!exp_sign) auto_ans(a);
    if((a->kind == A_POW2 || a->kind == IT_POW) && cur.pos > 0 && cur.e->it[cur.pos - 1].kind == IT_POW) {
        /* A power straight after a power. Casio's OS ignores the key (3 x² x²
           stays 3²). CG100+ raises the whole power, written with the brackets
           Casio itself needs for it: (3²)², then the new exponent. (V110AUDITGRAPH: an extra: + off, ignored) */
        bool e10 = cur.pos > 1 && cur.e->it[cur.pos - 2].kind == IT_CHAR && cur.e->it[cur.pos - 2].code == 0xE6F5;
        if(!os_extras && !e10) return;          /* (V110KEYS, measured: 2×10^3 can be raised; EXE brackets it) */
        int s0 = m2_operand_start(cur.e, cur.pos);
        cursor_t c = { cur.e, cur.pos };
        if(os_extras) {
            m2_insert_char(&c, ')');
            c.pos = s0;
            m2_insert_char(&c, '(');
            cur.pos += 2;
        }
    }
    if((a->kind == A_POW2 || a->kind == IT_POW) && !has_base()) {
        m2_insert_template(&cur, IT_POWB);               /* cursor in the base box */
        if(a->kind == A_POW2) {
            expr_t *base = cur.e;
            item_t *t = &base->parent->it[base->parent_item];
            cursor_t e = { t->b, 0 };
            m2_insert_string(&e, "2");
        }
        return;
    }
    /* ARR1: SHIFT DEL is INS. In Math input (all CG100+ has) OS 02.20 has no overwrite mode:
       INS lasts one key, shows "|>" in place of the item after the cursor, and makes the
       next √ take what follows as its argument; a character typed after it is inserted. */
    if(a->kind == A_INS) { m2_ins = !ins_was; return; }
    switch(a->kind) {
    case A_TEXT:
        /* EDXSTATS: a template's own comma: with nothing typed after it, the key steps over it (a second one was a Syntax ERROR) */
        if((cas_on || board_fixes()) && !strcmp(a->text, ",") && cur.pos + 1 < cur.e->n && cur.e->it[cur.pos].kind == IT_CHAR && cur.e->it[cur.pos].code == ','
           && cur.e->it[cur.pos + 1].kind == IT_CHAR && (cur.e->it[cur.pos + 1].code == ',' || cur.e->it[cur.pos + 1].code == ')')
           && cur.pos > 0 && !(cur.e->it[cur.pos - 1].kind == IT_CHAR && (cur.e->it[cur.pos - 1].code == ',' || cur.e->it[cur.pos - 1].code == '('))) { cur.pos++; break; }
        /* CRITCALCFIX: ")" at the end of what is in a CG100+ command, which brought its own: over it, as if it had been typed */
        if(os_extras && !strcmp(a->text, ")") && own_bracket(&cur)) { cur.pos++; break; }
        m2_insert_string(&cur, a->text);
        os_typed();
        break;
    case A_TOKEN: m2_insert_char(&cur, (uint16_t)(uintptr_t)a->text); break;
    case A_POW2:  m2_insert_pow(&cur, "2"); break;
    case A_EPOW:  m2_insert_char(&cur, 'e'); m2_insert_template(&cur, IT_POW); break;
    case A_EXP10:
        /* EZ1: what Settings > ×10^ Key picks (measured on the OS): (1) Power, a plain ×10 and a power
           box (1÷2×10^3 = 500); (2) Sci Notation, the ᴇ mark, digits after it on the line (1÷2ᴇ3 =
           5×10^-4); (3) Sci Notation, ×10 and its exponent box (on EXE the history shows (2×10^3)) */
        if(set_x10() == 0) { m2_insert_string(&cur, CH_MUL "10"); m2_insert_template(&cur, IT_POW); }
        else if(set_x10() == 1) m2_insert_char(&cur, 0x0F);
        else { m2_insert_string(&cur, "\xE6\xF4\xE6\xF5"); m2_insert_template(&cur, IT_POW); }
        break;
    default:
        if(ins_was && a->kind == IT_SQRT) m2_insert_wrap(&cur, IT_SQRT);   /* ARR1 */
        else m2_insert_capture(&cur, a->kind);     /* fraction, mixed, nth root: with the value before them */
        break;
    }
}

static void reset_line(void)
{
    m2_clear(line);
    cur.e = line;
    cur.pos = 0;
}

static void entry_free(entry_t *h)
{
    if(back_e && h->expr == back_line) back_drop();
    m2_free(h->expr);
    m2_free(h->res);
    mat_drop(&h->val);
    for(int i = 0; i < h->nwork; i++) m2_free(h->work[i]);
    free(h->work);
    h->work = NULL;
    if(h->exact) m2_free(h->exact);
    h->exact = NULL;
    if(h->orig) m2_free(h->orig);
    h->orig = NULL;
    m2_free(h->ans);
    m2_free(h->filled);
    h->ans = h->filled = NULL;
    h->nwork = 0;
}

/* MEMKEEP: what the history keeps of a line, without the places it was built in */
static void entry_fit(entry_t *h)
{
    m2_fit(h->expr);
    m2_fit(h->res);
    m2_fit(h->exact);
    m2_fit(h->ans);
    m2_fit(h->filled);
    for(int i = 0; i < h->nwork; i++) m2_fit(h->work[i]);
}

static void clear_history(void)
{
    if(edit >= 0) { edit = -1; cur.e = line; cur.pos = line->n; }
    while(nhist > 0) {
        nhist--;
        entry_free(&hist[nhist]);
    }
    sel = -1;
}

/* APPS1: System > Reset > Main Memory: the history goes too (vars_reset_all clears its record) */
static void cas_reset_memory(void);
void calc_reset_memory(void) { clear_history(); cas_reset_memory(); }

/* On EXE the history shows a ×10 number in brackets: (1.5×10³). NB1 (measured, OS 02.20): inside
   fractions, roots and the other templates too: 3/(2×10¹), √(5×10²) */
static void bracket_exp10(expr_t *e)
{
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        if(it->a) bracket_exp10(it->a);
        if(it->b) bracket_exp10(it->b);
        if(it->c) bracket_exp10(it->c);
        if(it->d) bracket_exp10(it->d);
    }
    for(int i = 2; i < e->n; i++) {
        if(e->it[i].kind != IT_POW || e->it[i - 1].kind != IT_CHAR || e->it[i - 1].code != 0xE6F5
           || e->it[i - 2].kind != IT_CHAR || e->it[i - 2].code != 0xE6F4) continue;
        int s = i - 2;
        while(s > 0 && e->it[s - 1].kind == IT_CHAR
              && ((e->it[s - 1].code >= '0' && e->it[s - 1].code <= '9') || e->it[s - 1].code == '.'
                  || e->it[s - 1].code == 0x87)) s--;
        /* HIST1: a history line run again has its brackets already */
        if(s > 0 && e->it[s - 1].kind == IT_CHAR && e->it[s - 1].code == '(' && i + 1 < e->n
           && e->it[i + 1].kind == IT_CHAR && e->it[i + 1].code == ')') continue;
        cursor_t c = { e, i + 1 };
        m2_insert_char(&c, ')');
        c.pos = s;
        m2_insert_char(&c, '(');
        i += 2;
    }
}

/* V110AUDITMATHS (measured): and a fraction right after a value: 2 put before 3/4 is 2(3/4), x(3/4), √2(3/4) */
static void bracket_fracs(expr_t *e)
{
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        if(it->a) bracket_fracs(it->a);
        if(it->b) bracket_fracs(it->b);
        if(it->c) bracket_fracs(it->c);
        if(it->d) bracket_fracs(it->d);
    }
    for(int i = 1; i < e->n; i++) {
        item_t const *b = &e->it[i - 1];
        if(e->it[i].kind != IT_FRAC) continue;
        int c = b->kind == IT_CHAR ? b->code : 0;
        bool value = b->kind == IT_SQRT || b->kind == IT_POW || b->kind == IT_NROOT || b->kind == IT_ABS || (c >= '0' && c <= '9')
            || (c >= 'A' && c <= 'Z') || c == '.' || c == ')' || c == 0x90 || c == 0xE64F || c == 0xE647 || c == 0xE5C2 || c == 0xE5CA;
        if(!value) continue;
        cursor_t at = { e, i + 1 };
        m2_insert_char(&at, ')');
        at.pos = i;
        m2_insert_char(&at, '(');
        i += 2;
    }
}

/* A ×10 exponent with more than two digits is a Syntax ERROR */
static bool exp10_too_long(expr_t const *e)
{
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(i >= 1 && it->kind == IT_POW && e->it[i - 1].kind == IT_CHAR && e->it[i - 1].code == 0xE6F5) {
            int digits = 0;
            for(int k = 0; k < it->a->n; k++)
                if(it->a->it[k].code != 0x87 && it->a->it[k].code != '-') digits++;
            if(digits > 2) return true;
        }
        /* NB1: inside fractions, roots and the other templates too */
        if((it->a && exp10_too_long(it->a)) || (it->b && exp10_too_long(it->b))
           || (it->c && exp10_too_long(it->c)) || (it->d && exp10_too_long(it->d))) return true;
    }
    return false;
}

/* NB1 (measured, OS 02.20): where the cursor goes after the Syntax ERROR of a line with a long ×10
   exponent: at the first ×10 (reading order) with no number before it, just before the ×10
   (EXP10 7 3 3 EXE, then 1: (1×10⁷³³)); else in the first exponent of more than 2 digits, after
   its second digit (2 EXP10 7 3 3 EXE, then 9: 2×10⁷³⁹³). false: none found. */
static bool exp10_fault(expr_t *e, cursor_t *c)
{
    for(int i = 0; i < e->n; i++) {
        item_t *it = &e->it[i];
        if(i >= 2 && it->kind == IT_POW && e->it[i - 1].kind == IT_CHAR && e->it[i - 1].code == 0xE6F5
           && e->it[i - 2].kind == IT_CHAR && e->it[i - 2].code == 0xE6F4) {
            item_t const *b = i >= 3 ? &e->it[i - 3] : NULL;
            bool mant = b && b->kind == IT_CHAR && ((b->code >= '0' && b->code <= '9') || b->code == '.');
            if(!mant) { c->e = e; c->pos = i - 2; return true; }
            int digits = 0;
            for(int k = 0; k < it->a->n; k++)
                if(it->a->it[k].code != 0x87 && it->a->it[k].code != '-' && ++digits == 2 && k + 1 < it->a->n) { c->e = it->a; c->pos = k + 1; return true; }
        }
        if((it->a && exp10_fault(it->a, c)) || (it->b && exp10_fault(it->b, c))
           || (it->c && exp10_fault(it->c, c)) || (it->d && exp10_fault(it->d, c))) return true;
    }
    return false;
}

/* EX1 (+ on): Casio's numeric calculus anywhere on a line (the ∫ template, d/dx, d²/dx² at a point) with no
   other letters: each call worked exactly by the CAS (between the limits; the derivative at the point), in
   radians as the evaluator works them (UX7), then the line put together and simplified. Shown only when its
   value agrees with the evaluator's number, so e^2-1 and 2ln2 come out exactly, and a fraction only when the
   CAS finds the value rational (never a fit to the decimal: e^3 is not 87352/4349). FORMAT gives the decimal. */
static bool exact_calc(char const *ascii, expr_t *res, double want, double *val)
{
    if(!os_extras || strstr(ascii, "Ans") || strstr(ascii, "->") || !isfinite(want)) return false;
    if(!strstr(ascii, "integ(") && !strstr(ascii, "deriv(") && !strstr(ascii, "(`d2(")) return false;
    if(!cas_here()) return false;
    cas_reset();
    int unit = ev_angle == ANGLE_DEG ? 1 : ev_angle == ANGLE_GRA ? 2 : 0;
    char line[300], plain[300];
    int o = 0, q = 0, ng = 0;
    cx got[6];
    bool ok = true;
    for(char const *p = ascii; *p && ok; ) {
        unsigned char b = (unsigned char)*p;
        bool start = p == ascii || !((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= 'A' && p[-1] <= 'Z') || p[-1] == '`');
        int kind = start && !strncmp(p, "integ(", 6) ? 1 : start && !strncmp(p, "deriv(", 6) ? 2 : !strncmp(p, "(`d2(", 5) ? 3 : 0;
        if(!kind) {
            int n = (b == 0x7F || b == 0xE5 || b == 0xE6 || b == 0xE7 || b == 0xF7) && p[1] ? 2 : 1;
            if(o + n >= (int)sizeof line - 4 || q + n >= (int)sizeof plain - 4) return false;
            memcpy(line + o, p, n); memcpy(plain + q, p, n);
            o += n; q += n; p += n;
            continue;
        }
        if(ng >= 6) return false;
        char const *s = p + (kind == 3 ? 5 : 6);
        cx f = 0, a = 0, hi = 0;
        if(kind == 3) {
            char *end;
            long slot = strtol(s, &end, 10);
            char const *ft = end != s && *end == ',' ? fn_slot_text((int)slot) : NULL;
            if(!ft) return false;
            f = cas_parse(ft);
            s = end + 1;
        }
        else {
            f = cas_parse_arg(&s);
            if(*s++ != ',') return false;
        }
        a = cas_parse_arg(&s);
        if(kind == 1) { if(*s++ != ',') return false; hi = cas_parse_arg(&s); }
        if(*s++ != ')' || (kind == 3 && *s++ != ')')) return false;
        if(!f || !a || (kind == 1 && !hi) || cas_error) return false;
        for(int k = 0; k < S_PI; k++) if(k != S_X && !c_free_of(f, k)) return false;     /* x only */
        if(cas_has_letter(a) || (hi && cas_has_letter(hi)) || !c_free_of(a, S_X) || (hi && !c_free_of(hi, S_X))) return false;
        cas_angle_unit = 0;                         /* the calculus in radians (UX7), the limits as numbers */
        cx r = 0;
        if(kind == 1) {
            int st = 0;
            r = cas_defint(f, S_X, a, hi, &st);
            if(st) r = 0;
        }
        else {
            cx d = cas_diff(f, S_X);
            if(d && !cas_error && kind == 3) d = cas_diff(d, S_X);
            if(d && !cas_error) r = cas_simplify(cas_subst(d, S_X, a));
        }
        if(r && !cas_error) r = cas_simplify(r);
        double v0 = r && !cas_error ? cas_eval(r, NULL) : NAN;
        cas_angle_unit = 1;
        double v1 = r && !cas_error ? cas_eval(r, NULL) : NAN;
        cas_angle_unit = unit;
        /* a number with no letter, no decimal, and no sin/cos/tan left (read in degrees it would change) */
        if(!r || cas_error || c_has_float(r) || cas_has_letter(r) || !c_free_of(r, S_X) || !isfinite(v0)
           || !(fabs(v0 - v1) <= 1e-12 * (1 + fabs(v0)))) return false;
        got[ng] = r;
        if(o + 4 >= (int)sizeof line || q + 4 >= (int)sizeof plain) return false;
        o += sprintf(line + o, "(%c)", 'A' + ng);
        q += sprintf(plain + q, "(1)");
        ng++;
        p = s;
    }
    line[o] = plain[q] = 0;
    cx w = cas_parse(plain);                        /* the rest of the line: numbers only */
    if(!ok || !w || cas_error || cas_has_letter(w)) { cas_angle_unit = unit; return false; }
    cx a = cas_parse(line);
    if(!a || cas_error) return false;
    for(int i = 0; i < ng; i++) a = cas_subst(a, i, got[i]);
    cx r = a && !cas_error ? cas_simplify(a) : 0;
    if(!r || cas_error || c_has_float(r) || cas_has_letter(r) || !c_free_of(r, S_X)) return false;
    double v = cas_eval(r, NULL);
    if(!isfinite(v) || fabs(v - want) > 1e-6 * (1 + fabs(want))) return false;
    expr_t *t = m2_new(NULL, 0, false);
    if(!t) return false;
    cas_show(r, t);
    int wd, u, d;
    m2_measure(t, &wd, &u, &d);
    bool fits = !cas_error && t->n <= 60 && wd <= RIGHT;
    m2_free(t);
    if(!fits) return false;
    m2_clear(res);
    cas_show(r, res);
    *val = v;
    return true;
}

/* Settings > Exact ln and e (CG100+): a line with ln, log or e whose answer
   is a decimal, written exactly when the symbolic core finds a short exact
   form with the same value (letters and trig in degrees fall back by that check) */
static bool has_ln(cx a)
{
    if(c_type(a) == C_FN && c_kind(a) == F_LN) return true;
    for(int i = 0; i < c_n(a); i++) if(has_ln(c_arg(a, i))) return true;
    return false;
}
static bool exact_log(char const *ascii, expr_t *res, double want)
{
    if(!strstr(ascii, "ln(") && !strstr(ascii, "log") && !strstr(ascii, "e^")) return false;
    if(strstr(ascii, "Ans") || !isfinite(want) || !cas_here()) return false;
    cas_reset();
    cx a = cas_parse(ascii);
    if(!a || cas_error) return false;
    for(int s = 0; s < S_PI; s++) if(!c_free_of(a, s)) return false;   /* letters: the evaluator's values */
    cx r = cas_simplify(a);
    if(!r || cas_error || c_has_float(r) || (c_free_of(r, S_E) && !has_ln(r))) return false;
    double v = cas_eval(r, NULL);
    if(!isfinite(v) || fabs(v - want) > 1e-9 * (1 + fabs(want))) return false;
    expr_t *t = m2_new(NULL, 0, false);
    cas_show(r, t);
    int w, u, d;
    m2_measure(t, &w, &u, &d);
    bool ok = t->n <= 40 && w <= RIGHT;
    m2_free(t);
    if(ok) cas_show(r, res);
    return ok;
}

/* PERF2 (+ on): Solve( and SolveN( on a line by themselves give their roots exactly when the
   symbolic core solves the equation exactly (x^2+x-1: (-1-\x86 5)/2 ...); FORMAT gives the
   decimals (h->exact, as Exact ln and e). Only x, and no trig in Degree or Gradian. */
static bool exact_solve(expr_t const *line_e, expr_t *res, value_t v)
{
    char ascii[400];                                /* the line: fn_prep put the function's text aside, "(`sn(3,26))" */
    m2_to_ascii(line_e, ascii, sizeof ascii);
    bool n = !strncmp(ascii, "(`sn(", 5);
    if(!os_extras || (!n && strncmp(ascii, "(`so(", 5))) return false;
    char *end;
    long slot = strtol(ascii + 5, &end, 10);
    if(end == ascii + 5 || *end != ',' || (n && strncmp(end, ",26", 3))) return false;     /* (SolveN: solved for x) */
    char const *f = fn_slot_text((int)slot);
    char fs[200];
    if(!f || strlen(f) >= sizeof fs || strstr(f, "Ans")) return false;
    strcpy(fs, f);
    int nv = 1;
    value_t const *vals = &v;
    if(v.kind) {                                    /* SolveN: a list */
        ev_mat_t *m = mat_of(v);
        if(!m || !n) return false;
        nv = m->rows * m->cols;
        vals = m->v;
    }
    if(nv < 1 || nv > 8 || !cas_here()) return false;
    cas_reset();
    cx a = cas_parse(fs);
    if(!a || cas_error) return false;
    for(int s = 0; s < S_PI; s++) if(s != S_X && !c_free_of(a, s)) return false;   /* letters: the evaluator's values */
    if(c_free_of(a, S_X) || (ev_angle != ANGLE_RAD && cas_has_trig(a, S_X))) return false;
    cx eq = c_type(a) == C_REL ? a : c_rel(R_EQ, a, c_int(0));
    if(c_type(eq) != C_REL || c_kind(eq) != R_EQ) return false;
    cx sol = cas_solve(eq, S_X);
    if(!sol || cas_error || c_type(sol) != C_LIST) return false;
    cx pick[8];
    for(int i = 0; i < nv; i++) {
        double want = vals[i].d;
        pick[i] = 0;
        if(vals[i].im || !isfinite(want)) return false;
        for(int j = 0; j < c_n(sol) && !pick[i]; j++) {
            cx s = c_arg(sol, j);
            if(c_type(s) == C_REL) s = c_arg(s, 1);
            double d = cas_eval(s, NULL);
            if(!c_has_float(s) && fabs(d - want) <= 1e-9 * (1 + fabs(want))) pick[i] = s;
        }
        if(!pick[i]) return false;                  /* (every root exact, or the decimals as they are) */
    }
    expr_t *t = m2_new(NULL, 0, false);
    if(!t) return false;
    cas_show(n ? c_list(pick, nv) : pick[0], t);
    int w, u, d;
    m2_measure(t, &w, &u, &d);
    bool ok = !cas_error && t->n <= 60 && w <= RIGHT;
    if(ok) { m2_clear(res); cas_show(n ? c_list(pick, nv) : pick[0], res); }
    m2_free(t);
    return ok;
}

/* CG100+: is this line an equation or inequality in a letter, with no command of
   its own? (EXE alone then solves it. On the OS such a line is a Syntax ERROR.) */
static bool solvable_line(char const *s)
{
    bool rel = false, letter = false;
    int depth = 0;
    /* EZ3: the store is "`>" since WA1 (3→A was read as the inequality 3>A: "Can't solve exactly") */
    if(strstr(s, "->") || strstr(s, "`>") || strstr(s, "Ans")) return false;
    for(char const *p = s; *p; p++) {
        if(*p == '(' || *p == '{' || *p == '[') depth++;
        else if(*p == ')' || *p == '}' || *p == ']') depth--;
        else if(depth == 0 && (*p == '=' || *p == '<' || *p == '>')) rel = true;
        else if(*p == ',' && depth == 0) return false;
        if((*p >= 'A' && *p <= 'Z') || *p == 'x') {
            bool word = (p > s && ((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= 'A' && p[-1] <= 'Z')))
                     || (p[1] >= 'a' && p[1] <= 'z') || (p[1] >= 'A' && p[1] <= 'Z');
            if(!word) letter = true;
        }
    }
    return rel && letter;
}

/* Work out the calculation line e into the history entry h. fresh: h is a new
   entry (else its old result is replaced). active: the cursor is in e. Returns
   0, or the error after showing its popup (h is then left as it was). */
/* V200BINOM (+ on): SolveN((3+kx)(35x)=1477x\xe5\xc2,k) takes the number stored in x without a word: "with x = 6.59" under
   the answer (Solve, SolveN: every letter but the one solved for) */
static void solved_with(entry_t *h, char const *ascii)
{
    extern int fn_var_used;
    char const *p = strstr(ascii, "(`sn("), *q = strstr(ascii, "(`so(");
    if(!p || (q && q < p)) p = q;
    char const *f = p ? fn_slot_text(atoi(p + 5)) : NULL;
    uint32_t got = f ? ev_letters_in(f) & ~(1u << fn_var_used) : 0;
    uint8_t v[6];
    int n = 0;
    for(int i = 0; i < 29; i++) if(got >> i & 1) { if(n < 6) v[n] = (uint8_t)i; n++; }
    if(n > 6) got = 0;
    char *to = h->note[0] ? h->area : h->note;
    if(!got || to[0]) return;
    for(int sig = 10; sig >= 3; sig -= sig > 6 ? 4 : 1) {
        char t[140], num[32];
        int o = snprintf(t, sizeof t, "with ");
        for(int i = 0; i < n; i++) {
            char nm[3] = { 0 };
            if(v[i] < 26) nm[0] = (char)((m2_lower ? 'a' : 'A') + v[i]);
            else if(v[i] == 26) nm[0] = 'x';
            else if(v[i] == 28) nm[0] = 'r';
            else strcpy(nm, "\xe6\x47");
            value_t const *w = &ev_vars[v[i]];
            if(w->kind || w->im != 0) snprintf(num, sizeof num, "its value"); else ev_num_text(w->d, sig, '-', num, sizeof num);
            o += snprintf(t + o, sizeof t - o, "%s%s = %s", i ? ", " : "", nm, num);
        }
        bool fits = o < (int)sizeof h->note && os_text_width(OSF_MENU, t) <= RIGHT;
        if(fits || sig == 3) {
            if(!fits) {                                     /* no room for the numbers: the letters */
                o = snprintf(t, sizeof t, "with ");
                for(int i = 0; i < n; i++) {
                    char const *nm = v[i] == 26 ? "x" : v[i] == 28 ? "r" : "\xe6\x47";
                    o += snprintf(t + o, sizeof t - o, "%s", i == 0 ? "" : i == n - 1 ? " and " : ", ");
                    o += v[i] < 26 ? snprintf(t + o, sizeof t - o, "%c", (m2_lower ? 'a' : 'A') + v[i]) : snprintf(t + o, sizeof t - o, "%s", nm);
                }
                snprintf(t + o, sizeof t - o, " from memory");
            }
            strcpy(to, t);
            if(to == h->area) strcpy(h->area_dec, t);
            return;
        }
    }
}

static bool hist_quiet;             /* HIST1: evaluate() for hist_load: no popups */
static bool page_run;               /* EACT1: evaluate() for an eActivity line: quiet, but a store is a store */
static cursor_t hist_err_cur;       /* HIST1: where the evaluator stopped at the last error (e NULL: not known) */
/* PFIX3: Casio's ∫ template alone on the line, with + on: the CAS's integrate( between the same limits
   gives the line under the answer when the curve crosses the x-axis ("Area (crosses at π/2) = 4π"; FORMAT:
   its decimals) and the Working (TOOLS > Show Working). Casio's value stays the answer. */
static void integ_area(entry_t *h, char const *ascii)
{
    if(strncmp(ascii, "integ(", 6)) return;
    char const *p = ascii + 6, *c[2] = { NULL, NULL };
    int depth = 0, nc = 0;
    for(; *p; p++) {
        unsigned char b = (unsigned char)*p;
        if((b == 0x7F || b == 0xE5 || b == 0xE6 || b == 0xE7 || b == 0xF7) && p[1]) { p++; continue; }
        if(b == '(') depth++;
        else if(b == ')') { if(!depth) break; depth--; }
        else if(b == ',' && !depth) { if(nc < 2) c[nc] = p; nc++; }
    }
    if(*p != ')' || p[1] || nc != 2) return;
    char cmd[300];
    int n = p - (ascii + 6);
    if(n + 20 > (int)sizeof cmd) return;
    memcpy(cmd, "integrate(", 10);
    memcpy(cmd + 10, ascii + 6, c[0] - (ascii + 6));       /* (the printf here has no %.*s) */
    int o = 10 + (int)(c[0] - (ascii + 6));
    memcpy(cmd + o, ",x", 2);
    memcpy(cmd + o + 2, c[0], p - c[0]);
    o += 2 + (int)(p - c[0]);
    strcpy(cmd + o, ")");
    bool keep = cas_keep_ans;
    value_t ans = ev_ans;
    cas_keep_ans = true;
    expr_t *tmp = m2_new(NULL, 0, false);
    int code = EV_OK;
    /* AS2: its Working (term by term, F(x), F(b)-F(a)) whether or not the curve crosses */
    bool ok = tmp && cas_line(cmd, tmp, &code) && code == EV_OK && (cas_area_note[0] || cas_work_nrows);
    cas_keep_ans = keep;
    ev_ans = ans;
    if(tmp) m2_free(tmp);
    if(ok) {
        if(cas_area_note[0]) {
            strcpy(h->area, cas_area_note);
            strcpy(h->area_dec, cas_area_note_dec);
        }
        h->work = cas_work_rows;
        h->nwork = cas_work_nrows;
    }
    else for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]);
    if(!ok) free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
}

/* PFIX4: Casio's d/dx template alone on the line at a number, with + on: the tangent there as a row under
   the answer ("Tangent: y=-x/8+3/2"; FORMAT: decimals) and, in TOOLS > Show Working, dy/dx, the point, the
   tangent and the normal as a mark scheme writes them. Casio's value stays the answer. Not for trig in Degree */
static void deriv_tangent(entry_t *h, char const *ascii)
{
    char re[256];
    if(!strncmp(ascii, "(`d2(", 5)) {
        /* WK1: the line as the evaluator has it, (`d2(slot,a)): the function is in fn_solve.c's slot */
        extern char const *fn_slot_text(int i);
        char const *ft = fn_slot_text(atoi(ascii + 5)), *cm = strchr(ascii + 5, ',');
        size_t L = strlen(ascii);
        if(!ft || !cm || L < 9 || strcmp(ascii + L - 2, "))")) return;
        int k = snprintf(re, sizeof re, "deriv2(%s,", ft), na = (int)(ascii + L - 2 - cm - 1);
        if(na <= 0 || k + na + 2 >= (int)sizeof re) return;
        memcpy(re + k, cm + 1, na);
        strcpy(re + k + na, ")");
        ascii = re;
    }
    bool two = !strncmp(ascii, "deriv2(", 7);             /* WK1: d2/dx2 at a number: its Working */    if(!two && strncmp(ascii, "deriv(", 6)) return;
    char const *p = ascii + (two ? 7 : 6), *comma = NULL, *f0 = p;
    int depth = 0;
    for(; *p; p++) {
        unsigned char b = (unsigned char)*p;
        if((b == 0x7F || b == 0xE5 || b == 0xE6 || b == 0xE7 || b == 0xF7) && p[1]) { p++; continue; }
        if(b == '(') depth++;
        else if(b == ')') { if(!depth) break; depth--; }
        else if(b == ',' && !depth) { if(comma) return; comma = p; }
    }
    if(*p != ')' || p[1] || !comma) return;
    char fs[200], as[80];
    int nf = (int)(comma - f0), na = (int)(p - comma - 1);
    if(nf <= 0 || nf >= (int)sizeof fs || na <= 0 || na >= (int)sizeof as) return;
    memcpy(fs, f0, nf); fs[nf] = 0;          /* (no %.*s here) */
    memcpy(as, comma + 1, na); as[na] = 0;
    if(!cas_here()) return;
    cas_reset();
    cas_work_reset();
    cx f = cas_parse(fs), a = cas_parse(as);
    if(!f || !a || cas_error || cas_main_symbol(a) >= 0) return;
    for(int s = 0; s < S_PI; s++) if(s != S_X && !c_free_of(f, s)) return;
    if(ev_angle != ANGLE_RAD && cas_has_trig(f, S_X)) return;
    cx d = cas_simplify(cas_diff(f, S_X));
    if(two) {
        cx d2 = cas_simplify(cas_diff(d, S_X)), v = cas_simplify(cas_subst(d2, S_X, a));
        if(cas_error || isnan(cas_eval(v, NULL))) return;
        cas_work("dy/dx =", d);
        cas_work("d\xe5\xc2y/dx\xe5\xc2 =", d2);
        cas_work_text("At x =", "\x06" "0: d\xe5\xc2y/dx\xe5\xc2 = \x06" "1 = \x06" "2", (cx[]){ a, cas_subst_raw(d2, S_X, a), v }, 3);
        cas_render_work();
        h->work = cas_work_rows;
        h->nwork = cas_work_nrows;
        cas_work_rows = NULL;
        cas_work_nrows = 0;
        return;
    }
    cx m = cas_simplify(cas_subst(d, S_X, a)), y = cas_simplify(cas_subst(f, S_X, a));
    if(cas_error || isnan(cas_eval(m, NULL)) || isnan(cas_eval(y, NULL))) return;
    cx ln[4];
    int n = cas_tangent_lines(m, a, y, ln);
    if(n < 2 || cas_error) return;
    cas_work("dy/dx =", d);
    cas_work_text("At x =", "\x06" "0: dy/dx = \x06" "1, y = \x06" "2", (cx[]){ a, m, y }, 3);
    for(int i = 0; i < n; i++) cas_work(i == 0 ? "Tangent:" : i == (n == 4 ? 2 : 1) ? "Normal:" : "", ln[i]);
    char t[48], u[48];
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    cx tl = ln[n == 4 ? 1 : 0];
    bool low = cas_show_lower;
    cas_show_lower = true;                  /* y, not the letter Y */
    cas_show(tl, e);
    m2_to_linear(e, u, sizeof u);
    m2_clear(e);
    snprintf(t, sizeof t, "Tangent: %s", u);
    if(strlen(u) > 36) { m2_free(e); cas_show_lower = low; return; }
    cx td = cas_to_decimal(tl);
    char ud[48] = "";
    if(td && !cas_error) { cas_show(td, e); m2_to_linear(e, ud, sizeof ud); }
    m2_free(e);
    strcpy(h->area, t);
    if(ud[0] && strlen(ud) <= 36) snprintf(h->area_dec, sizeof h->area_dec, "Tangent: %s", ud);
    else strcpy(h->area_dec, t);
    cas_render_work();
    cas_show_lower = low;
    h->work = cas_work_rows;
    h->nwork = cas_work_nrows;
    cas_work_rows = NULL;
    cas_work_nrows = 0;
}

/* NOV4FIX2: FMin / FMax with + on (Casio's {x, value} stays the answer): TOOLS > Show Working has the
   reading ("π inside sin: radians"), where the least / greatest value is, and the value worked out there as a
   mark scheme writes it: "H = 3.87sin(3π/2) + 11.7 = -3.87 + 11.7 = 7.83". H when "H=" was typed first. */
static bool trig_kind(cx a) { return c_type(a) == C_FN && (c_kind(a) == F_SIN || c_kind(a) == F_COS || c_kind(a) == F_TAN); }
static cx find_trig(cx a, int s)
{
    if(trig_kind(a) && !c_free_of(c_arg(a, 0), s)) return a;
    if(c_type(a) == C_FN || c_type(a) == C_ADD || c_type(a) == C_MUL || c_type(a) == C_POW)
        for(int i = 0; i < c_n(a); i++) { cx t = find_trig(c_arg(a, i), s); if(t) return t; }
    return 0;
}
static void fmin_working(entry_t *h, char const *ascii)
{
    extern char const *fn_slot_text(int i);
    extern int fn_var_used;
    extern bool fn_pi_rad;
    extern char fn_value_name;
    bool mn = !strncmp(ascii, "(`fmin(", 7);
    if(!mn && strncmp(ascii, "(`fmax(", 7)) return;
    if(h->val.kind != EVK_LIST || !h->val.obj || mat_of(h->val)->rows * mat_of(h->val)->cols != 2) return;
    char const *ft = fn_slot_text(atoi(ascii + 7));
    if(!ft || fn_var_used < 0 || fn_var_used > 26) return;
    double xv = mat_of(h->val)->v[0].d, yv = mat_of(h->val)->v[1].d;
    char nm[2] = { fn_var_used == 26 ? 'x' : (char)('A' + fn_var_used), 0 }, t[96], xs[32], ys[32];
    char const *vn = fn_value_name ? (char[]){ fn_value_name, 0 } : "value";
    if(!cas_here()) return;
    cas_reset();
    cas_work_reset();
    cx f = cas_parse(ft);
    if(!f || cas_error) return;
    /* letters.h: Casio's answer stays, but a letter it read from the memory is said: "A=0 (nothing stored)" */
    char const *lt = lt_note_of(ft, 1u << fn_var_used);
    if(lt[0]) {
        snprintf(h->note, sizeof h->note, "%s", lt);
        h->note_blue = true;
        cas_work(lt, 0);
    }
    int s = fn_var_used == 26 ? S_X : cas_main_symbol(f);
    if(s < 0) return;
    int unit = cas_angle_unit;
    cas_angle_unit = fn_pi_rad || ev_angle == ANGLE_RAD ? 0 : ev_angle == ANGLE_DEG ? 1 : 2;
    cx tr = find_trig(f, s);
    if(fn_pi_rad && tr) {
        snprintf(t, sizeof t, "\xe6\x4f inside %s: radians", c_kind(tr) == F_SIN ? "sin" : c_kind(tr) == F_COS ? "cos" : "tan");
        cas_work(t, 0);
    }
    ev_num_text(xv, 10, '-', xs, sizeof xs);
    ev_num_text(yv, 10, '-', ys, sizeof ys);
    snprintf(t, sizeof t, "%s at %s = %s", mn ? "Minimum" : "Maximum", nm, xs);
    cas_work(t, 0);
    /* A trig(u) + D: the bracket worked out, the trig value, the sum */
    bool done = false;
    if(tr) {
        cx xc = cas_parse(xs), A = 0, D = c_int(0);
        int nt = c_type(f) == C_ADD ? c_n(f) : 1;
        bool fits = xc && !cas_error;
        for(int i = 0; i < nt && fits; i++) {
            cx term = c_type(f) == C_ADD ? c_arg(f, i) : f;
            if(c_free_of(term, s)) { D = c_add(D, term); continue; }
            if(A) { fits = false; break; }
            if(term == tr) A = c_int(1);
            else if(c_type(term) == C_MUL && c_n(term) == 2 && c_arg(term, 1) == tr && c_free_of(c_arg(term, 0), s)) A = c_arg(term, 0);
            else if(c_type(term) == C_MUL && c_n(term) == 2 && c_arg(term, 0) == tr && c_free_of(c_arg(term, 1), s)) A = c_arg(term, 1);
            else fits = false;
        }
        if(fits && A) {
            cx u = cas_simplify(cas_subst(c_arg(tr, 0), s, xc)), tv = cas_simplify(c_fn(c_kind(tr), u)), at = cas_simplify(c_mul(A, tv));
            D = cas_simplify(D);
            if(strchr(ft, '.') && !cas_error) {       /* 3.87 typed: decimals, as typed */
                A = cas_to_decimal(A); at = cas_to_decimal(at); D = cas_to_decimal(D);
            }
            if(!cas_error && u && tv && at && D && isfinite(cas_eval(tv, NULL))) {
                char const *fnn = c_kind(tr) == F_SIN ? "sin" : c_kind(tr) == F_COS ? "cos" : "tan";
                bool d0 = cas_eval(D, NULL) == 0, dneg = cas_eval(D, NULL) < 0;
                cx Dp = dneg ? cas_simplify(c_neg(D)) : D;
                char tt[96];
                if(d0) snprintf(tt, sizeof tt, "%s = \x06" "0%s(\x06" "1) = \x06" "2 = %s", vn, fnn, ys);
                else snprintf(tt, sizeof tt, "%s = \x06" "0%s(\x06" "1) %c \x06" "3 = \x06" "2 %c \x06" "3 = %s", vn, fnn, dneg ? '-' : '+', dneg ? '-' : '+', ys);
                cas_work_text("", tt, (cx[]){ cas_eval(A, NULL) == 1 ? 0 : A, u, at, Dp }, 4);
                done = !cas_error;
            }
        }
    }
    if(!done) {
        cas_error = 0;
        snprintf(t, sizeof t, "%s at %s = %s: %s", vn, nm, xs, ys);
        cas_work(t, 0);
    }
    cas_angle_unit = unit;
    cas_render_work();
    h->work = cas_work_rows;
    h->nwork = cas_work_nrows;
    cas_work_rows = NULL;
    cas_work_nrows = 0;
}

/* CG100+: SolveN(3x≥7) and Solve(x²<4,0): Casio's SolveN and Solve find where a function is 0, so an
   inequality is "No Solution" or an error there. Its whole solution set comes from the CAS's solve(,
   as an inequality typed alone on the line would ("{x≥7/3}"). fn_prep put the first argument aside:
   the line is "(`sn(slot,26))" or "(`so(slot,...))" and nothing else. Writes "solve(...)" to cmd. */
static bool ineq_solve_cmd(char const *ascii, char *cmd, int size)
{
    bool n = !strncmp(ascii, "(`sn(", 5);
    if(!n && strncmp(ascii, "(`so(", 5)) return false;
    int depth = 0;
    for(char const *p = ascii; *p; p++) {           /* the command is the whole line */
        if(*p == '(') depth++;
        else if(*p == ')' && --depth == 0 && p[1]) return false;
    }
    char *end;
    long slot = strtol(ascii + 5, &end, 10);
    if(end == ascii + 5 || *end != ',' || (n && strncmp(end, ",26)", 4))) return false;    /* (SolveN: in x) */
    char const *f = fn_slot_text((int)slot);
    if(!f || (int)strlen(f) + 10 > size) return false;
    bool rel = false;
    depth = 0;
    for(char const *p = f; *p; p++) {
        if(*p == '(' || *p == '{' || *p == '[') depth++;
        else if(*p == ')' || *p == '}' || *p == ']') depth--;
        else if(*p == '`' && p[1]) p++;                 /* "`>" is the store, not "greater than" */
        else if(depth == 0 && *p == '=') return false;     /* an equation: Casio's own SolveN */
        else if(depth == 0 && (*p == '<' || *p == '>')) { if(p[1] == '>') return false; rel = true; if(p[1] == '=') p++; }
    }
    if(!rel) return false;
    snprintf(cmd, size, "solve(%s)", f);
    return true;
}

static void entry_drop(entry_t *h)       /* an answer and what goes with it (not the line) */
{
    if(h->res) m2_free(h->res);
    mat_drop(&h->val);
    for(int i = 0; i < h->nwork; i++) m2_free(h->work[i]);
    free(h->work);
    if(h->exact) m2_free(h->exact);
    m2_free(h->ans);
    m2_free(h->filled);
}
/* V200STOP: AC (or SHIFT AC: no message) while the line was worked out: the line stays, the cursor before what was going
   round (measured: the sum's or integral's own expression), and Ans, the letters and the history are as they were */
static int stopped_line(int how, expr_t *e_line, char const *ascii, bool active, value_t const *ans)
{
    bool inner = false;
    int off = ev_error_at(ascii, &inner);
    ev_ans = *ans;
    cas_ans_back();
    if(ev_stored >= 0) { ev_vars[ev_stored] = ev_stored_was; ev_stored = -1; }
    for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    hist_err_cur.e = NULL;
    if(hist_quiet) return EV_STOP;
    if(off >= 0 && !m2_ascii_cursor(e_line, ascii, off, false, &hist_err_cur)) hist_err_cur.e = NULL;
    no_cursor = true;                       /* (measured: no cursor behind "Break") */
    work_break(how, draw_screen);
    no_cursor = false;
    if(active && hist_err_cur.e) cur = hist_err_cur;
    return EV_STOP;
}

//--- KINBIG: Settings > Unlimited Integers (bigint.c, after Kin1009's pull request) ---

/* the digits of a long answer (malloc'd) */
static char *big_digits(entry_t const *h)
{
    expr_t const *e = h->exact ? h->exact : h->res;
    char *t = malloc(e->n + 1);
    for(int i = 0; t && i < e->n; i++) t[i] = (char)e->it[i].code;
    if(t) t[e->n] = 0;
    return t;
}
/* the digits of an answer above 1 that shows as a whole number (malloc'd), or NULL */
static char *whole_digits(entry_t const *h)
{
    if(h->symbolic || h->val.kind || h->val.im != 0) return NULL;
    expr_t const *e = h->exact ? h->exact : h->res;
    for(int i = 0; i < e->n; i++) if(e->it[i].kind != IT_CHAR || e->it[i].code < '0' || e->it[i].code > '9') return NULL;
    return e->n ? big_digits(h) : NULL;
}
static expr_t *big_expr(char const *s)
{
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    if(e) m2_insert_string(&c, s);
    return e;
}
static void big_note(entry_t *h)
{
    int n = h->res->n - (h->res->it[0].code == 0x87);
    if(n > 20) snprintf(h->note, sizeof h->note, "%d digits", n);
}
/* FORMAT: all the digits <-> Casio's ten and a power of ten */
static void big_format(entry_t *h)
{
    if(h->exact) {
        m2_free(h->res);
        h->res = h->exact;
        h->exact = NULL;
        h->decimal = false;
        return;
    }
    char *t = big_digits(h), sci[48];
    if(!t) return;
    bi_sci(t, sci, sizeof sci);
    free(t);
    expr_t *d = big_expr(sci);
    if(!d) return;
    h->exact = h->res;
    h->res = d;
    h->decimal = true;
}
/* Ans is this entry's answer again, all its digits */
static void cas_ans_of(entry_t const *h);
static void ans_of(entry_t const *h)
{
    if(cas_on) { cas_ans_of(h); return; }
    ev_ans = h->val;
    char *t = h->big ? big_digits(h) : NULL;
    if(t) bi_set_ans(t);
    else bi_drop();
    free(t);
}

/* CRITCALCFIX: the first =, < or > in a power, a root or a fraction (line: anywhere): the cursor before it */
static bool rel_cursor(expr_t *e, bool line, cursor_t *c)
{
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR) {
            if((line || e->parent) && (it->code == '=' || it->code == '<' || it->code == '>' || it->code == 0x10 || it->code == 0x12)) { *c = (cursor_t){ e, i }; return true; }
            continue;
        }
        expr_t *const part[4] = { it->a, it->b, it->c, it->d };
        for(int k = 0; k < 4; k++) if(part[k] && rel_cursor(part[k], line, c)) return true;
    }
    return false;
}

/* CG100+: "expression→y3" stores the expression itself into function memory y3 (as Graph&Table's
   row y3= would hold it). The line must end with →, the italic y and 1 to 20 at its top level.
   Returns the memory (0-based) and sets *at to where → is, or -1 if the line is not one. */
static int fn_store_target(expr_t const *e, int *at)
{
    int n = e->n, k = 0, d = n;
    while(d > 0 && e->it[d - 1].kind == IT_CHAR && e->it[d - 1].code >= '0' && e->it[d - 1].code <= '9') d--;
    if(d == n || n - d > 2 || d < 3) return -1;
    if(e->it[d - 1].kind != IT_CHAR || e->it[d - 1].code != 0xE6F1) return -1;
    if(e->it[d - 2].kind != IT_CHAR || e->it[d - 2].code != 0xE691) return -1;
    for(int i = d; i < n; i++) k = k * 10 + (e->it[i].code - '0');
    if(k < 1 || k > VARS_FUNCS) return -1;
    for(int i = 0; i < d - 2; i++)                  /* one store only */
        if(e->it[i].kind == IT_CHAR && e->it[i].code == 0xE691) return -1;
    *at = d - 2;
    return k - 1;
}

static int fn_store(expr_t *e_line, entry_t *h, bool fresh, int f, int at)
{
    expr_t *body = m2_copy_range(e_line, 0, at);
    if(!body) return EV_MEMORY;
    {   /* it must be a formula the evaluator reads (with x = 1: errors such as 1/0 at one point are fine) */
        char ascii[256];
        m2_to_ascii(body, ascii, sizeof ascii);
        value_t keep_ans = ev_ans, keep_x = ev_vars[26];
        ev_vars[26] = ev_real(1);
        expr_t *tmp = m2_new(NULL, 0, false);
        int r = tmp ? ev_line(ascii, tmp) : EV_MEMORY;
        if(tmp) m2_free(tmp);
        ev_ans = keep_ans;
        ev_vars[26] = keep_x;
        if(m2_empty(body) || r == EV_SYNTAX || r == EV_MEMORY) {
            m2_free(body);
            if(!hist_quiet) error_popup(ev_message(r == EV_MEMORY ? EV_MEMORY : EV_SYNTAX));
            return r == EV_MEMORY ? EV_MEMORY : EV_SYNTAX;
        }
    }
    vars_fnattr_t a = vars_fn_attr(f);
    if(vars_fn_empty(f)) a = (vars_fnattr_t){ VF_Y, 0, 0, (uint8_t)("\1\2\4\3\0"[f % 5]), 1 };
    else { a.type = VF_Y; a.rel = 0; a.on = 1; }
    /* (a history line read back at the start shows what it stored, without storing it again) */
    if((!hist_quiet || page_run) && !vars_set_fn(f, a, body, NULL)) { m2_free(body); if(!hist_quiet) error_popup(ev_message(EV_MEMORY)); return EV_MEMORY; }
    fnmem_forget();
    if(!fresh) {
        entry_drop(h);
        if(h->orig) m2_free(h->orig);
    }
    memset(&h->val, 0, sizeof h->val);
    h->val = ev_ans;                    /* Ans is not changed */
    h->orig = NULL;
    h->expr = e_line;
    h->res = body;                      /* the answer line: the formula stored */
    h->exact = NULL;
    h->decimal = false;
    h->mixed = false;
    h->symbolic = true;
    h->note_blue = false;
    snprintf(h->note, sizeof h->note, "Stored in y%d", f + 1);
    h->area[0] = h->area_dec[0] = 0;
    h->area_alt = false;
    h->work = NULL;
    h->ans = h->filled = NULL;
    h->noans = h->big = false;
    h->nwork = 0;
    return 0;
}

//--- V210CASUI: the CAS app: this screen, its letters staying letters (casapp.h) ----------------------------------------------------------------------
/* What it has of its own: how a line is worked out (cas_evaluate), what CATALOG, VARIABLE, FORMAT and TOOLS do, and its history. Calculate's
   lines, history and Ans are put aside while it is open (cas_swap) */
cas_def_t *cas_defs;
uint8_t cas_assumed[CWD_LETTERS];
static expr_t *cas_ans;     /* Ans there: NULL none yet */
static bool left_back;      /* calc_run was left by BACK, not HOME */
static struct cas_set {
    entry_t hist[MAXHIST];
    expr_t *line, *back_e, *back_line;
    cursor_t cur;
    int nhist, sel, edit, scroll, hscroll, tab, back_key;
    bool ans_fresh;
} *cas_set;                 /* its lines while Calculate is open, Calculate's while it is */
static void swap_(void *a, void *b, size_t n) { for(uint8_t *p = a, *q = b; n--; p++, q++) { uint8_t t = *p; *p = *q; *q = t; } }
static void cas_swap(void)
{
#define S_(x) swap_(&x, &cas_set->x, sizeof x)
    S_(hist); S_(line); S_(back_e); S_(back_line); S_(cur); S_(nhist); S_(sel); S_(edit); S_(scroll); S_(hscroll); S_(tab); S_(back_key); S_(ans_fresh);
#undef S_
}

static void cas_reset_memory(void)
{
    if(cas_set) { cas_swap(); if(line) { clear_history(); reset_line(); } cas_swap(); }
    for(int i = 0; i < CWD_LETTERS && cas_defs; i++) { m2_free(cas_defs[i].e); cas_defs[i] = (cas_def_t){ 0 }; }
    memset(cas_assumed, 0, sizeof cas_assumed);
    m2_free(cas_ans);
    cas_ans = NULL;
}

/* an entry's answer, exact, to be typed or worked on with */
static expr_t *cas_answer(entry_t const *h)
{
    if(h->ans || h->symbolic) return m2_copy(h->ans ? h->ans : h->exact ? h->exact : h->res, NULL, 0);
    expr_t *e = m2_new(NULL, 0, false);
    if(e) ev_show(h->val, 1, e);
    return e;
}
static void cas_ans_of(entry_t const *h)
{
    while(h > hist && h->noans) h--;
    if(h->noans) return;
    m2_free(cas_ans);
    cas_ans = cas_answer(h);
}

/* Nothing but numbers? digits, + - \xa9 \xb9, brackets, fractions, roots, powers and ! (1: and Ans, 2) */
static int cas_numbers(expr_t const *e)
{
    int r = 1;
    if(!e || !e->n) return 0;
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR) {
            int c = it->code;
            if(c == TOK_ANS) r = 2;
            else if(!((c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-' || c == 0xA9 || c == 0xB9 || c == '(' || c == ')' || c == 0x87 || c == 0x89 || c == 0x99 || c == '!')) return 0;
            continue;
        }
        if(it->kind != IT_FRAC && it->kind != IT_SQRT && it->kind != IT_POW && it->kind != IT_POWB && it->kind != IT_NROOT && it->kind != IT_MIXED && it->kind != IT_ABS) return 0;
        expr_t const *const part[4] = { it->a, it->b, it->c, it->d };
        for(int k = 0; k < 4; k++) if(part[k]) { int p = cas_numbers(part[k]); if(!p) return 0; if(p > r) r = p; }
    }
    return r;
}
/* Such a line needs no giac: Calculate's own numbers have it at once, if they have it exactly. ev_ans is its value then */
static bool cas_sum(expr_t const *e, expr_t *res)
{
    char ascii[256];
    int n = cas_numbers(e);
    if(!n) return false;
    if(n == 2) {
        if(cas_numbers(cas_ans) != 1) return false;
        m2_to_ascii(cas_ans, ascii, sizeof ascii);
        if(m2_ascii_cut || ev_line(ascii, res) || !ev_ans.exact) return false;
    }
    m2_to_ascii(e, ascii, sizeof ascii);
    m2_clear(res);
    if(m2_ascii_cut || ev_line(ascii, res) || !ev_ans.exact || ev_ans.kind || ev_ans.im != 0 || !(fabs(ev_ans.d) < 1e10)) return false;
    m2_clear(res);
    ev_show(ev_ans, 1, res);
    for(int i = 0; i < res->n; i++) if(res->it[i].kind == IT_CHAR && (res->it[i].code == '.' || res->it[i].code >= 0xE000)) return false;
    return res->n > 0;
}

static int surds(expr_t const *e);
static bool cas_decimal(entry_t *h);
static int cas_evaluate(expr_t *e_line, entry_t *h, bool fresh, bool active)
{
    static uint8_t const code[] = { [CL_SYNTAX] = EV_SYNTAX, [CL_MATH] = EV_MATH, [CL_MEMORY] = EV_MEMORY, [CL_STOP] = EV_STOP, [CL_NONREAL] = EV_NONREAL };
    expr_t *res = m2_new(NULL, 0, false);
    cas_line_t o;
    memset(&o, 0, sizeof o);
    ev_reason = NULL;
    cas_reason_show = false;
    hist_err_cur.e = NULL;
    value_t const calc_ans = ev_ans;                /* (Calculate's) */
    work_begin();
    bool sum = res && cas_sum(e_line, res);
    value_t const v = ev_ans;
    ev_ans = calc_ans;
    if(!sum) {
        m2_free(res);
        res = NULL;
        ev_reason = NULL;
        if(!PART_QUIET(casapp)) { work_end(); PART_READY(casapp, draw_screen); return EV_STOP; }       /* (its own message: the part has gone) */
        cwd_line(e_line, cas_ans, &o);
        res = o.show;
    }
    int how = work_end();
    if(how || o.err) {
        m2_free(res);
        m2_free(o.ans);
        m2_free(o.filled);
        if(how || o.err == CL_STOP) {               /* AC: Casio's "Break", and the line as it was */
            no_cursor = true;
            if(how) work_break(how, draw_screen);
            no_cursor = false;
            return EV_STOP;
        }
        hist_err_cur = o.at;
        ev_reason = o.why[0] ? o.why : NULL;
        cas_reason_show = ev_reason != NULL;
        error_popup(ev_message(code[o.err]));
        ev_reason = NULL;
        cas_reason_show = false;
        if(active && hist_err_cur.e) cur = hist_err_cur;
        return code[o.err];
    }
    if(!fresh) {
        entry_drop(h);
        if(h->orig) m2_free(h->orig);
    }
    memset(h, 0, sizeof *h);
    h->expr = e_line;
    h->res = res;
    h->symbolic = !sum;
    if(sum) h->val = v;
    h->ans = o.ans;
    h->filled = o.filled;
    h->noans = o.noans;
    if(sum) {                                       /* (FORMAT: the other one of 7/2 and 3.5) */
        h->decimal = true;
        for(int i = 0; i < res->n; i++) if(res->it[i].kind != IT_CHAR) h->decimal = false;
    }
    snprintf(h->note, sizeof h->note, "%s", o.note);
    if(!h->noans) cas_ans_of(h);
    if(!set_v[SI_PIRT] && h->symbolic && surds(h->res) == 1) h->decimal = cas_decimal(h);     /* (Settings: roots and pi in results, off) */
    return EV_OK;
}

/* FORMAT and SHIFT EXE: the answer's numbers as decimals. false: there are none to turn */
static bool cas_decimal(entry_t *h)
{
    expr_t *d = m2_new(NULL, 0, false);
    if(!d || h->noans || !PART_READY(casapp, draw_behind) || !cwd_decimal(h->res, d)) { m2_free(d); return false; }
    m2_free(h->exact);
    h->exact = h->res;
    h->res = d;
    h->decimal = true;
    h->rscroll = 0;
    return true;
}
/* 1: a root or pi anywhere in it, and 2: a letter or = (solutions and formulas keep their roots, as in Calculate) */
static int surds(expr_t const *e)
{
    int r = 0;
    for(int i = 0; e && i < e->n; i++) {
        item_t const *t = &e->it[i];
        int const c = t->kind == IT_CHAR ? t->code : 0;
        if(t->kind == IT_SQRT || t->kind == IT_NROOT || c == 0xE64F) r |= 1;
        if((c >= 'A' && c <= 'Z') || c == 0x90 || c == 0xE647 || c == 'r' || c == '=') r |= 2;
        r |= surds(t->a) | surds(t->b) | surds(t->c) | surds(t->d);
    }
    return r;
}
/* TOOLS, Show Working: worked out when it is asked for */
static void cas_show_working(entry_t *h)
{
    if(!h->nwork && h->symbolic && !h->noans && PART_READY(casapp, draw_behind)) {
        expr_t *a = cas_answer(h);
        work_begin();
        bool ok = a && cwd_line_working(h->filled ? h->filled : h->expr, a);
        int how = work_end();
        m2_free(a);
        if(ok && !how) { h->work = cas_work_rows; h->nwork = cas_work_nrows; }
        else { for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]); free(cas_work_rows); }
        cas_work_rows = NULL;
        cas_work_nrows = 0;
        if(how) { work_break(how, draw_screen); return; }
    }
    if(h->nwork) { show_working(h); return; }
    popup_tip = true;
    popup_message("No working for this answer.", "solve(), diff() ... have it.", draw_behind);
}
static void cas_radians(void)
{
    popup_tip = true;
    popup_message("CAS works in radians.", "For degrees type 30\x9c (SHIFT +).", draw_behind);
}

/* Keys that do more here. "(" after a command typed letter by letter makes it that command; in a sign's box (an integral's, a limit's ...) "," is
   the next box and ")" is past it; a digit in the d of d/dx is how many times */
static bool cas_types(action_t const *a)
{
    if(a->kind != A_TEXT || a->text[1]) return false;
    char const c = a->text[0];
    if(c == '(') return PART_QUIET(casapp) && cwd_word(&cur);
    expr_t *up = cur.e->parent;
    if(!up) return false;
    item_t *t = &up->it[cur.e->parent_item];
    if(t->kind == IT_DERIV && cur.e == t->d && c >= '2' && c <= '9') { t->code = (uint16_t)(c - '0'); return true; }
    if((c != ',' && c != ')') || cur.pos < cur.e->n || (t->kind != IT_INTEG && t->kind != IT_DERIV && t->kind != IT_SUM && t->kind != IT_LIM && t->kind != IT_NROOT && t->kind != IT_LOGB)) return false;
    int open = 0;
    for(int i = 0; i < cur.e->n; i++) if(cur.e->it[i].kind == IT_CHAR) open += m2_opens(cur.e->it[i].code) ? 1 : cur.e->it[i].code == ')' ? -1 : 0;
    if(open > 0) return false;
    if(c == ',') m2_right(&cur);
    else { cur.pos = cur.e->parent_item + 1; cur.e = up; }
    return true;
}

static int evaluate(expr_t *e_line, entry_t *h, bool fresh, bool active, bool *matwin)
{
    char ascii[256];
    if(os_extras && !cas_on) {
        int at, f = fn_store_target(e_line, &at);
        if(f >= 0) { if(matwin) *matwin = false; return fn_store(e_line, h, fresh, f, at); }
    }
    bool long_exp = exp10_too_long(e_line);
    int n0 = e_line->n;
    bracket_exp10(e_line);
    bracket_fracs(e_line);
    if(e_line->n != n0 && active) { cur.e = e_line; cur.pos = e_line->n; }
    if(cas_on) return cas_evaluate(e_line, h, fresh, active);
    m2_to_ascii(e_line, ascii, sizeof ascii);
    cas_area_wanted = os_extras && catalog_area_pick;       /* NOV1FIX3: the area lines only when the "area" search led here */
    if(os_extras && cas_is_command(ascii)) {
        /* NOV1FIX3: a CG+ command's arguments in printed notation, as in CG+ fields: a function's bracket left
           open closes at the argument's comma, before + / - or the next function (printed.c). Casio's own
           expressions keep Casio's brackets. The line is drawn as read. */
        char was[sizeof ascii];
        memcpy(was, ascii, sizeof was);
        pn_close(e_line);
        m2_to_ascii(e_line, ascii, sizeof ascii);
        if(strcmp(was, ascii) && active) { cur.e = e_line; cur.pos = e_line->n; }
    }
    bool cut = m2_ascii_cut;                /* KINBIG: a line past 255 characters was worked out as far as it went */
    if(cut) long_exp = true;                /* (nothing below reads it) */
    expr_t *res = m2_new(NULL, 0, false);
    int e = EV_SYNTAX, how;
    ev_reason = NULL;
    dist_warn.pending = false;
    value_t ans_was = ev_ans;
    cas_ans_keep();
    ev_stored = -1;
    work_begin();
    cas_work_lower = os_extras && m2_lower;             /* CRITCALCFIX: y in the Working too, as the line shows it */
    bool symbolic = !long_exp && cas_line(ascii, res, &e);     /* expand(, factor(, solve(, diff( ...: cas_cmd.c */
    if(!long_exp && !symbolic && os_extras) {
        char cmd[sizeof ascii + 16];
        if(ineq_solve_cmd(ascii, cmd, sizeof cmd)) { m2_clear(res); symbolic = cas_line(cmd, res, &e); }
    }
    if(!long_exp && !symbolic && os_extras && solvable_line(ascii)) {
        /* CG100+: an equation with EXE alone is solved, as solve( would */
        char eq[sizeof ascii + 8];
        snprintf(eq, sizeof eq, "solve(%s)", ascii);
        m2_clear(res);
        symbolic = cas_line(eq, res, &e);
    }
    bi_out_t big = { 0 };
    bool big_ok = false;
    if(set_bigint && os_extras && (!long_exp || cut) && !symbolic) {
        /* before the evaluator: Ans is still the last answer. A long answer copied into the line is read whole */
        enum { LONG = 3 * BI_DIGITS };
        char *a = cut ? malloc(LONG) : ascii;
        if(a && cut) m2_to_ascii(e_line, a, LONG);
        big_ok = a && !(cut && m2_ascii_cut) && bi_line(a, &big);
        if(cut) { free(a); if(big_ok) e = EV_MATH; }
    }
    if(!long_exp && !symbolic) {
        e = ev_line(ascii, res);
    }
    {   /* NOV4FIX2: FMin(f,0,350,,) says why (+ on) */
        extern char const fn_commas_why[];
        if(!symbolic && e == EV_SYNTAX && ev_reason == fn_commas_why) cas_reason_show = true;
    }
    bool by_ev = !long_exp && !symbolic;        /* HIST1: the error, if any, is ev_line's own */
    value_t matval;                         /* a matrix, list or "Done" answer */
    bool matres = !long_exp && !symbolic && !e && mat_take_result(&matval);
    bool big_shown = false, big_gone = false;   /* the answer is big.num; it is not, and Ans is another */
    if(set_bigint && os_extras && !symbolic && !matres && (e == EV_OK || e == EV_MATH)) {
        /* as Casio's answer, unless that is an error, a rounded one or off */
        bool off = big_ok && (e == EV_MATH || fabs(big.d - ev_ans.d) > 1e-12 * fabs(big.d));
        big_shown = big_ok && big.num && (off || big.digits > 10);
        if(off) { ev_ans = big.num && big.digits <= 15 ? ev_frac((int64_t)big.d, 1) : ev_real(big.d); e = EV_OK; }
        if(big_shown || off) m2_clear(res);
        if(big_shown) { cursor_t rc = { res, 0 }; m2_insert_string(&rc, big.num); }
        else if(off) ev_show(ev_ans, 2, res);
        if(big_shown) ;
        else if(!e) big_gone = true;
        else if(bi_too_long) { ev_reason = "A number here has over 2700 digits"; cas_reason_show = true; }
        else if(fabs(ev_ans.d) >= 1e100 && strstr(ascii, "Ans")) { ev_reason = "Ans is 10^100 or more"; cas_reason_show = true; }
    }
    bi_free(&big);
    cas_work_lower = false;
    if(e || work_stop()) {
        how = work_end();
        if(how) {                           /* V200STOP */
            if(matres) mat_drop(&matval);
            m2_free(res);
            return stopped_line(how, e_line, ascii, active, &ans_was);
        }
        m2_free(res);
        if(hist_quiet) return e;
        {   /* HIST1: after the popup the cursor is where the evaluator stopped */
            bool inner = false;
            int off = by_ev ? ev_error_at(ascii, &inner) : -1;
            hist_err_cur.e = NULL;
            if(symbolic && ev_reason && strstr(ev_reason, "can't be inside") && !rel_cursor(e_line, false, &hist_err_cur)) rel_cursor(e_line, true, &hist_err_cur);
            if(off >= 0 && !m2_ascii_cursor(e_line, ascii, off, inner && e != EV_SYNTAX, &hist_err_cur)) hist_err_cur.e = NULL;
        }
        if(cut) { if(!bi_too_long || !set_bigint) ev_reason = "The line is too long"; cas_reason_show = true; }
        else if(long_exp) {
            ev_reason = "A \xa9" "10 exponent has at most 2 digits";
            cursor_t fc;
            if(exp10_fault(e_line, &fc)) hist_err_cur = fc;     /* NB1: the cursor where the OS puts it */
        }
        char const *own = dist_error_name(ev_reason);
        if(!own) own = fn_error_name(ev_reason);           /* KINBIG: GCD, LCM */
        error_popup(own ? own : ev_message(e));
        if(active && hist_err_cur.e) cur = hist_err_cur;
        return e;
    }
    if(dist_warn.pending && !hist_quiet) {
        work_end();                         /* (a message waits for its key: no work goes on) */
        dist_warning_show(draw_screen);
        work_begin();
    }
    entry_t was = *h;                       /* run again: the old answer goes, unless AC comes now */
    h->orig = NULL;
    h->expr = e_line;
    h->res = res;
    h->val = matres ? matval : ev_ans;
    if(!symbolic) cas_ans_number();         /* Ans is a number again */
    {
        /* is the result shown as a decimal? (it has no fraction, root or π) */
        bool dec = true;
        for(int k = 0; k < res->n; k++)
            if(res->it[k].kind != IT_CHAR || res->it[k].code == 0xE64F) dec = false;
        h->exact = NULL;
        h->big = big_shown;
        double xv;
        if(big_shown) dec = false;
        else if(!symbolic && !matres && !h->val.kind && exact_calc(ascii, res, ev_ans.d, &xv)) {
            /* EX1: ∫, d/dx, d²/dx² worked exactly by the CAS; FORMAT: the decimal of the exact value */
            h->exact = m2_copy(res, NULL, 0);
            h->val.d = ev_ans.d = xv;
            dec = false;
        }
        else if(dec && !symbolic && !matres && set_exactlog && exact_log(ascii, res, ev_ans.d)) {
            h->exact = m2_copy(res, NULL, 0);
            dec = false;
        }
        else if(dec && !symbolic && os_extras && exact_solve(e_line, res, matres ? matval : ev_ans)) {     /* PERF2 */
            h->exact = m2_copy(res, NULL, 0);
            dec = false;
        }
        h->decimal = dec;
        h->mixed = h->eng = false;
        h->symbolic = symbolic;
        h->note[0] = 0;
        if(symbolic && os_extras) strcpy(h->note, cas_note);   /* UX3 (cas_note fits: 48 bytes both) */
        h->note_blue = !symbolic && os_extras && ev_calc_note;
        if(h->note_blue) strcpy(h->note, EV_CALC_NOTE);
        if(symbolic && !strcmp(h->note, EV_CALC_NOTE)) h->note_blue = true;       /* UX7: ∫, d/dx, Σ worked in radians under Deg / Gra */
        if(big_shown) big_note(h);
        h->area[0] = h->area_dec[0] = 0;          /* PFIX3 */
        h->area_alt = false;
        if(symbolic && os_extras) { strcpy(h->area, cas_area_note); strcpy(h->area_dec, cas_area_note_dec); }
        h->work = symbolic ? cas_work_rows : NULL;
        h->nwork = symbolic ? cas_work_nrows : 0;
        if(!symbolic && !matres && e == EV_OK && os_extras) integ_area(h, ascii);  /* PFIX3: the ∫ template's area note */
        if(!symbolic && !matres && e == EV_OK && os_extras && !h->area[0]) deriv_tangent(h, ascii);  /* PFIX4: the d/dx template's tangent; WK1: d2/dx2's Working */
        if(!symbolic && matres && e == EV_OK && os_extras) fmin_working(h, ascii);     /* NOV4FIX2 */
        if(!symbolic && e == EV_OK && os_extras) solved_with(h, ascii);
        cas_work_rows = NULL;
        cas_work_nrows = 0;
    }
    how = work_end();
    if(how && !matres) {                    /* V200STOP: (a matrix or list is whole by now: only its Working is not) */
        entry_drop(h);
        *h = was;
        return stopped_line(how, e_line, ascii, active, &ans_was);
    }
    if(big_shown) ans_of(h);                /* (only now: after AC Ans is the last answer, all its digits) */
    else if(big_gone) bi_drop();
    if(!fresh) {
        entry_drop(&was);
        if(was.orig) m2_free(was.orig);
    }
    if(matwin) *matwin = matres && (matval.kind == EVK_MAT || matval.kind == EVK_VCT) && res->it[0].kind != IT_GRID;
    if(matwin && matres && lst_big(&matval)) *matwin = true;     /* LST1: "List Result" */
    entry_fit(h);
    return 0;
}

static void execute(void)
{
    entry_t t;
    bool matwin = false;
    memset(&t, 0, sizeof t);
    if(evaluate(line, &t, true, true, &matwin)) return;
    if(nhist == MAXHIST) {
        entry_free(&hist[0]);
        memmove(hist, hist + 1, sizeof *hist * (MAXHIST - 1));
        nhist--;
    }
    hist[nhist++] = t;
    ans_fresh = true;
    anim_settle(24, FR_H - 1);
    line = m2_new(NULL, 0, false);
    cur.e = line;
    cur.pos = 0;
    /* too big for the history ("Mat Result"): the Ans window */
    if(matwin)
    {
        lst_window(&hist[nhist - 1].val);       /* LST1: a list as a column, else mat_ui_window */
        sel = 2 * nhist - 1;            /* back from it: "Mat Result" lit */
    }
}

//--- History lines: edit in place, run again, copy a result (as OS 02.20 does) ---

/* The cursor leaves the history line it was editing (its text stays as typed) */
static void leave_edit(void)
{
    edit = -1;
    cur.e = line;
    cur.pos = line->n;
    hscroll = 0;
}

/* The cursor goes into the highlighted calculation line k (2i, or 2 nhist: the
   input line): where 0 at its start (RIGHT), 1 at its end (LEFT), 2 emptied
   first (AC, or a typing key) */
static void start_edit(int k, int where)
{
    expr_t *e = line;
    sel = -1;
    hscroll = 0;
    edit = -1;
    if(k < 2 * nhist) {
        entry_t *h = &hist[k / 2];
        edit = k / 2;
        if(!h->orig) h->orig = m2_copy(h->expr, NULL, 0);
        e = h->expr;
    }
    if(where == 2) m2_clear(e);
    cur.e = e;
    cur.pos = where == 1 ? e->n : 0;
}

/* BACK while editing a history line: it is as it was last run, and highlighted */
static void cancel_edit(void)
{
    entry_t *h = &hist[edit];
    if(h->orig) {
        m2_free(h->expr);
        h->expr = h->orig;
        h->orig = NULL;
    }
    sel = 2 * edit;
    leave_edit();
}

/* EXE in a history line: that line and every line below it are worked out
   again in order, Ans carried from line to line. An error stops there, with
   the cursor in the line that failed. */
static void rerun(int from)
{
    if(hist[from].orig && os_extras) {
        back_drop();
        back_e = m2_copy(hist[from].orig, NULL, 0);
        back_line = hist[from].expr;
        back_key = K_UNDO;
    }
    for(int i = from; i < nhist; i++) {
        entry_t *h = &hist[i];
        if(m2_empty(h->expr)) continue;
        if(i > 0 && hist[i - 1].val.kind == 0) ans_of(&hist[i - 1]);
        if(i > from) sel = 2 * i - 1;       /* HIST1 (measured): behind an error popup the answer above the failing line is lit */
        if(evaluate(h->expr, h, false, i == edit, NULL)) {
            sel = -1;
            if(edit != i) { start_edit(2 * i, 1); if(hist_err_cur.e) cur = hist_err_cur; }
            return;
        }
    }
    sel = -1;
    leave_edit();
}

/* CRITCALCFIX: SHIFT BACK after EXE on a changed old line: the line as it was, worked out again with those under it; SHIFT OK: changed again */
static void back_again(int k)
{
    int i = 0;
    while(i < nhist && hist[i].expr != back_line) i++;
    if(!back_e || k != back_key || i == nhist) return;
    expr_t *was = back_e;
    back_e = NULL;
    start_edit(2 * i, 1);
    m2_clear(cur.e);
    cur.pos = 0;
    m2_insert_expr(&cur, was);
    m2_free(was);
    rerun(i);
    back_key = k == K_UNDO ? K_REDO : K_UNDO;
}

/* The first line from i down that was edited and not run again, or -1 */
static int edited_from(int i)
{
    for(; i < nhist; i++) if(hist[i].orig) return i;
    return -1;
}

/* The history entry a menu acts on: the one edited or highlighted, else the last */
static int menu_entry(void)
{
    if(edit >= 0) return edit;
    if(sel >= 0 && sel / 2 < nhist) return sel / 2;
    return nhist - 1;
}

//--- HIST1: Prime Factorization, x! after Ans, the history kept in CG100P.VAR ---------

/* Tools > Prime Factorization (measured on OS 02.20): the highlighted result, or the last one
   when nothing is highlighted and the input line is empty; a whole number from 2 to 999999999
   (anything else: nothing happens). The factor line is in the maths font, powers as superscript
   digits, one cell each; 15 cells show, LEFT / RIGHT move a longer line a cell at a time between
   blue markers. BACK or AC closes. */
static void hist_prime_factor(void)
{
    entry_t *h = NULL;
    if(sel >= 0) {
        if((sel & 1) && sel / 2 < nhist) h = &hist[sel / 2];
        else sel = -1;                      /* on a calculation line: nothing, and the highlight goes */
    }
    else if(edit < 0 && nhist > 0 && m2_empty(line)) h = &hist[nhist - 1];
    if(!h || (h->symbolic && !cas_on) || h->val.kind || h->val.im != 0) return;
    double v = h->val.d;
    if(h->symbolic) {                       /* V210CASUI: the answer is its digits */
        v = 0;
        if(h->res->n > 9) return;
        for(int i = 0; i < h->res->n; i++) { int c = h->res->it[i].kind == IT_CHAR ? h->res->it[i].code - '0' : -1; if(c < 0 || c > 9) return; v = 10 * v + c; }
    }
    char head[40], text[96], num[12];
    char *all = NULL;                       /* Unlimited Integers: a longer number's factors */
    bool rest = false;
    int len = 0;
    uint32_t n = 0, m = 1;
    if(v >= 2 && v <= 999999999.0 && v == floor(v)) {
        n = m = (uint32_t)v;
        snprintf(head, sizeof head, "%u=", (unsigned)n);
    }
    else {
        char *t = set_bigint && os_extras && v > 999999999.0 ? whole_digits(h) : NULL;
        if(!t) return;
        work_begin();
        all = bi_factors(t, &rest);
        int nd = (int)strlen(t), how = work_end();
        if(nd <= 20) snprintf(head, sizeof head, "%s=", t);
        else {
            char a[9];
            memcpy(a, t, 8);
            a[8] = 0;
            snprintf(head, sizeof head, "%s...%s=", a, t + nd - 8);
        }
        free(t);
        if(how) { free(all); work_break(how, draw_behind); return; }
        if(!all) return;
    }
    for(uint32_t f = 2; m > 1; f += (f == 2 ? 1 : 2)) {
        if(f * f > m) f = m;                /* what is left is prime */
        int k = 0;
        while(m % f == 0) { m /= f; k++; }
        if(!k) continue;
        if(len) text[len++] = (char)0xA9;
        snprintf(num, sizeof num, "%u", (unsigned)f);
        for(char const *s = num; *s; s++) text[len++] = *s;
        if(k > 1) {
            snprintf(num, sizeof num, "%d", k);
            for(char const *s = num; *s; s++) { text[len++] = (char)0xE5; text[len++] = (char)(0xC0 + *s - '0'); }
        }
    }
    text[len] = 0;
    expr_t *fe = m2_new(NULL, 0, false);
    cursor_t fc = { fe, 0 };
    m2_insert_string(&fc, all ? all : text);
    free(all);
    enum { CELLS = 15, X0 = 54, L = 144 };
    int hs = 0, max = fe->n > CELLS ? fe->n - CELLS : 0;
    bool under = true;
    key_wait_release();
    while(1) {
        popup_under(draw_behind, &under);
        popup_frame(53, 132);
        os_text(OS_X + 48, OS_Y + 67, OSF_MENU, OS_BLACK, rest ? "Factors (last one not split)" : "Prime Factorization");
        for(int x = 32; x <= 344; x += 2) gint_vram[DWIDTH * (OS_Y + 108) + OS_X + x] = OS_BLACK;
        os_text(OS_X + 48, OS_Y + 115, OSF_MENU, OS_BLACK, head);
        m2_clip(0, FR_H - 1);
        m2_clip_x(at_mid_x(X0), at_mid_x(X0 + 18 * CELLS - 1));
        m2_draw(fe, at_mid_x(X0) - 18 * hs, at_mid_y(L), NULL);
        m2_clip_x(0, FR_W - 1);
        drect(OS_X + 54, OS_Y + 168, OS_X + 326, OS_Y + 169, OS_BLACK);
        if(hs > 0) marker(at_mid_x(38), at_mid_y(L), mark_left_fill, false);
        if(hs < max) marker(at_mid_x(326), at_mid_y(L), mark_right_fill, false);
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC) break;
        if(k == K_LEFT && hs > 0) hs--;
        if(k == K_RIGHT && hs < max) hs++;
    }
    m2_free(fe);
    key_wait_release();
}

/* x!, nPr and nCr picked from the Catalog first on a new line get Ans in front, as an operator does
   (measured; the inverse, the degree and radian marks and the engineering symbols do not) */
static void hist_postfix_ans(bool was_fresh)
{
    if(!was_fresh || nhist == 0 || edit >= 0 || cur.e != line || line->n != 1) return;
    if(line->it[0].kind != IT_CHAR || (line->it[0].code != '!' && line->it[0].code != 0xE5B1 && line->it[0].code != 0x1C)) return;
    cursor_t c = { line, 0 };
    value_t const *last = &hist[nhist - 1].val;
    if(last->kind == EVK_MAT || last->kind == EVK_VCT) mat_insert_ans(&c);
    else m2_insert_char(&c, TOK_ANS);
    cur.pos = line->n;
}

/* The history is kept when CG100+ closes: one record of the shared store (vars.c, T_HIST),
   written by hist_save() when Calculate is left and read by hist_load() the first time it opens.
     u8 version, u8 count, u16 sizeof(value_t), then per line:
     u8 flags (1 decimal, 2 mixed, 4 answer stored, 8 symbolic, 16 has an exact form, 32 a long whole
     number: the answer is its digits, a byte each), u8 angle unit,
     u16 length of the packed calculation line, u16 length of the packed answer,
     the calculation line, then (answer stored) the answer line and its value_t.
   A number's or a symbolic answer's text and value are stored as shown. A matrix or vector
   answer is not: its line is worked out again on start, in the angle unit it was saved in.
   Anything that does not read back cleanly ends the list there (never a crash). */
#define HIST_VER 1
#define HIST_CAP 16384
/* Is an unpacked line whole? (every template with the boxes its kind has, a matrix with its cells) */
static bool hist_expr_ok(expr_t const *e, bool cells)
{
    static uint8_t const need[IT_LIM + 1] = { [IT_FRAC] = 3, [IT_SQRT] = 1, [IT_POW] = 1, [IT_MIXED] = 7, [IT_NROOT] = 3,
        [IT_LOGB] = 3, [IT_POWB] = 3, [IT_ABS] = 1, [IT_INTEG] = 7, [IT_DERIV] = 3, [IT_SUM] = 15, [IT_GRID] = 1, [IT_CELL] = 1, [IT_LIM] = 7 };
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind > IT_LIM || (it->kind == IT_CELL) != cells) return false;
        int mask = (it->a ? 1 : 0) | (it->b ? 2 : 0) | (it->c ? 4 : 0) | (it->d ? 8 : 0);
        /* (V210CASUI: with a letter of its own; an integral without limits, a derivative not at a point) */
        if(mask != need[it->kind] && !(it->kind == IT_INTEG && (mask == 9 || mask == 15)) && !(it->kind == IT_DERIV && (mask == 9 || mask == 11))) return false;
        if(it->kind == IT_GRID) {
            int rows = it->code >> 8, cols = it->code & 255;
            if(!rows || !cols || rows * cols != it->a->n || !hist_expr_ok(it->a, true)) return false;
            continue;
        }
        expr_t const *s[4] = { it->a, it->b, it->c, it->d };
        for(int k = 0; k < 4; k++) if(s[k] && !hist_expr_ok(s[k], false)) return false;
    }
    return true;
}
static bool hist_pack(entry_t const *h, uint8_t *b, int *at)
{
    expr_t const *e = h->orig ? h->orig : h->expr;      /* edited and not run again: as it was last run */
    bool stored = h->val.kind == 0;
    int n = *at;
    if(n + 6 > HIST_CAP) return false;
    int el = vars_pack_expr(e, b + n + 6, HIST_CAP - n - 6);
    if(el <= 0 || el > 0xffff) return false;
    int rl = 0;
    if(stored) {
        if(h->big) {
            char *t = big_digits(h);
            rl = t ? (int)strlen(t) : 0;
            if(rl && n + 6 + el + rl <= HIST_CAP) memcpy(b + n + 6 + el, t, rl);
            free(t);
        }
        else rl = vars_pack_expr(h->res, b + n + 6 + el, HIST_CAP - n - 6 - el);
        if(rl <= 0 || rl > 0xffff || n + 6 + el + rl + (int)sizeof(value_t) > HIST_CAP) return false;
        value_t v = h->val;
        v.obj = NULL;
        memcpy(b + n + 6 + el + rl, &v, sizeof v);
    }
    b[n] = h->big ? 4 | 32 : (h->decimal ? 1 : 0) | (h->mixed ? 2 : 0) | (stored ? 4 : 0) | (h->symbolic ? 8 : 0)
         | (h->exact && !h->decimal ? 16 : 0);
    b[n + 1] = (uint8_t)ev_angle;
    b[n + 2] = el & 255; b[n + 3] = el >> 8;
    b[n + 4] = rl & 255; b[n + 5] = rl >> 8;
    *at = n + 6 + el + (stored ? rl + (int)sizeof(value_t) : 0);
    return true;
}

/* V210CASUI: the CAS app's record (vars.c, T_CAS): u8 version, then pieces: u8 what, u8 n, n bytes, four expressions (u16 length, packed; 0: none).
   'E' a line (its note; typed, answer, Ans, filled), 'A' Ans, 'D' a letter's value (letter, nargs, arg[4]), 'S' what is assumed, 'L' the line being typed
   (its cursor). What isn't whole ends it */
static bool piece(uint8_t *b, int *at, int what, void const *d, int n, expr_t const *a, expr_t const *c, expr_t const *e, expr_t const *f)
{
    expr_t const *const x[4] = { a, c, e, f };
    int p = *at;
    if(p + 2 + n + 8 > HIST_CAP) return false;
    b[p] = (uint8_t)what;
    b[p + 1] = (uint8_t)n;
    if(n) memcpy(b + p + 2, d, n);
    p += 2 + n;
    for(int i = 0; i < 4; i++) {
        if(p + 2 > HIST_CAP) return false;
        int l = x[i] && x[i]->n ? vars_pack_expr(x[i], b + p + 2, HIST_CAP - p - 2) : 0;
        if(l < 0 || l > 0xffff) return false;
        b[p] = l & 255; b[p + 1] = l >> 8;
        p += 2 + l;
    }
    *at = p;
    return true;
}
static bool cas_line_piece(entry_t const *h, uint8_t *b, int *at)
{
    expr_t *sum = h->symbolic ? NULL : cas_answer(h);
    expr_t const *res = sum ? sum : h->exact ? h->exact : h->res;
    bool ok = res && res->n && piece(b, at, 'E', h->note, (int)strlen(h->note) + 1 + h->noans, h->orig ? h->orig : h->expr, res, h->ans, h->filled);
    m2_free(sum);
    return ok;
}
static void cas_save(void)
{
    uint8_t *b = malloc(HIST_CAP);
    if(!b) return;
    int at = 1, first = nhist;
    b[0] = 1;
    piece(b, &at, 'S', cas_assumed, CWD_LETTERS, NULL, NULL, NULL, NULL);
    if(cas_ans) piece(b, &at, 'A', NULL, 0, cas_ans, NULL, NULL, NULL);
    for(int i = 0; i < CWD_LETTERS; i++) {
        cas_def_t const *d = &cas_defs[i];
        uint8_t h[6] = { (uint8_t)i, d->nargs, d->arg[0], d->arg[1], d->arg[2], d->arg[3] };
        if(d->e) piece(b, &at, 'D', h, 6, d->e, NULL, NULL, NULL);
    }
    if(vars_off && !m2_empty(line)) {
        int pos = cur.e == line ? cur.pos : line->n;
        uint8_t h[2] = { (uint8_t)pos, (uint8_t)(pos >> 8) };
        piece(b, &at, 'L', h, 2, line, NULL, NULL, NULL);
    }
    for(int room = HIST_CAP - at; first > 0; first--) {        /* if it does not all fit, the oldest lines go */
        int one = at;
        if(!cas_line_piece(&hist[first - 1], b, &one) || one - at > room) break;
        room -= one - at;
    }
    for(int i = first; i < nhist; i++) cas_line_piece(&hist[i], b, &at);
    vars_set_cas(b, at);
    free(b);
}
static void cas_load(void)
{
    uint32_t len, at = 1;
    uint8_t const *b = vars_cas(&len);
    if(!b || len < 2 || b[0] != 1) return;
    while(at + 2 <= len) {
        int what = b[at], n = b[at + 1];
        uint8_t const *d = b + at + 2;
        expr_t *x[4] = { NULL };
        bool ok = true;
        at += 2 + n;
        for(int i = 0; i < 4 && ok; i++) {
            ok = at + 2 <= len;
            uint32_t l = ok ? b[at] | b[at + 1] << 8 : 0;
            at += 2;
            if(!ok || !l) continue;
            ok = l <= len - at && (x[i] = vars_unpack_expr(b + at, l)) && hist_expr_ok(x[i], false);
            at += l;
        }
        if(ok && what == 'E' && x[0] && x[1] && n && nhist < MAXHIST) {
            entry_t *h = &hist[nhist++];
            memset(h, 0, sizeof *h);
            h->symbolic = true;
            h->noans = n > 1 && !d[n - 2] && !d[n - 1];
            for(int i = 0; i < n && i < (int)sizeof h->note - 1; i++) h->note[i] = (char)d[i];
            h->expr = x[0]; h->res = x[1]; h->ans = x[2]; h->filled = x[3];
            continue;
        }
        if(ok && what == 'S' && n == CWD_LETTERS) memcpy(cas_assumed, d, n);
        else if(ok && what == 'A' && x[0] && !cas_ans) { cas_ans = x[0]; x[0] = NULL; }
        else if(ok && what == 'D' && n == 6 && x[0] && d[0] < CWD_LETTERS && d[1] <= 4 && !cas_defs[d[0]].e) {
            cas_def_t *t = &cas_defs[d[0]];
            t->nargs = d[1];
            for(int i = 0; i < 4; i++) t->arg[i] = d[2 + i] < CWD_LETTERS ? d[2 + i] : 0;
            t->e = x[0];
            x[0] = NULL;
        }
        else if(ok && what == 'L' && n == 2 && x[0] && m2_empty(line)) {
            int pos = d[0] | d[1] << 8;
            m2_free(line);
            line = x[0];
            x[0] = NULL;
            cur = (cursor_t){ line, pos <= line->n ? pos : line->n };
        }
        for(int i = 0; i < 4; i++) m2_free(x[i]);
        if(!ok) break;
    }
}

static void hist_save(void)
{
    if(cas_on) { cas_save(); return; }
    uint8_t *b = malloc(HIST_CAP);
    if(!b) return;
    int at = 4, first = nhist, room = HIST_CAP - 4;
    for(; first > 0; first--) {                 /* if it does not all fit, the oldest lines go */
        int one = 0;
        if(!hist_pack(&hist[first - 1], b, &one) || one > room) break;
        room -= one;
    }
    for(int i = first; i < nhist; i++) hist_pack(&hist[i], b, &at);
    b[0] = HIST_VER;
    b[1] = (uint8_t)(nhist - first);
    b[2] = sizeof(value_t) & 255; b[3] = sizeof(value_t) >> 8;
    /* V200SNAP: the line being typed, after the lines (a start after a long off has it again): 'L', length, cursor, and
       it (a reader of before ends at the last line) */
    if(vars_off && !m2_empty(line) && at + 8 < HIST_CAP) {
        int n = vars_pack_expr(line, b + at + 5, HIST_CAP - at - 5), pos = cur.e == line ? cur.pos : line->n;
        if(n > 0 && n <= 0xffff) {
            b[at] = 'L';
            b[at + 1] = n & 255; b[at + 2] = n >> 8;
            b[at + 3] = pos & 255; b[at + 4] = pos >> 8;
            at += 5 + n;
        }
    }
    if(at > 4) vars_set_hist(b, at);
    else vars_set_hist(NULL, 0);            /* no history: no record */
    free(b);
}

static void hist_load(void)
{
    if(cas_on) { cas_load(); return; }
    uint32_t len;
    uint8_t const *d = vars_hist(&len);
    if(!d || len < 4 || d[0] != HIST_VER || (d[2] | d[3] << 8) != (int)sizeof(value_t)) return;
    int count = d[1], angle0 = ev_angle;
    uint32_t at = 4;
    bool whole = !count;                /* every line was read */
    for(int k = 0; k < count && nhist < MAXHIST; k++) {
        if(at + 6 > len) break;
        int flags = d[at], angle = d[at + 1];
        uint32_t el = d[at + 2] | d[at + 3] << 8, rl = d[at + 4] | d[at + 5] << 8;
        bool stored = flags & 4;
        uint32_t need = el + (stored ? rl + sizeof(value_t) : 0);
        at += 6;
        if(!el || need > len - at || (stored && !rl)) break;
        expr_t *e = vars_unpack_expr(d + at, el);
        if(e && !hist_expr_ok(e, false)) { m2_free(e); e = NULL; }
        if(!e) break;
        entry_t t;
        memset(&t, 0, sizeof t);
        if(stored) {
            expr_t *r;
            if(flags & 32) {
                char *s = malloc(rl + 1);
                bool ok = s && rl <= BI_DIGITS + 1;
                for(uint32_t i = 0; ok && i < rl; i++) {
                    uint8_t c = s[i] = d[at + el + i];
                    ok = (c >= '0' && c <= '9') || (!i && c == 0x87 && rl > 1);
                }
                if(s) s[rl] = 0;
                r = ok ? big_expr(s) : NULL;
                free(s);
                t.big = true;
            }
            else r = vars_unpack_expr(d + at + el, rl);
            if(r && !hist_expr_ok(r, false)) { m2_free(r); r = NULL; }
            if(!r) { m2_free(e); break; }
            uint8_t raw[sizeof(value_t)];
            memcpy(raw, d + at + el + rl, sizeof raw);
            raw[offsetof(value_t, exact)] = raw[offsetof(value_t, exact)] != 0;
            memcpy(&t.val, raw, sizeof raw);
            t.val.kind = 0;
            t.val.obj = NULL;
            bool bad = t.val.n < 0 || t.val.n > EV_TERMS;
            for(int i = 0; !bad && i < t.val.n; i++) if(!t.val.t[i].q) bad = true;
            if(bad) { t.val.n = 0; t.val.exact = false; }
            t.expr = e;
            t.res = r;
            t.decimal = flags & 1;
            t.mixed = (flags & 2) != 0;
            t.symbolic = (flags & 8) != 0;
            if(flags & 16) t.exact = m2_copy(r, NULL, 0);
            if(t.big) big_note(&t);
        }
        else {
            ev_angle = angle <= ANGLE_GRA ? angle : angle0;
            hist_quiet = true;
            int err = evaluate(e, &t, true, false, NULL);
            hist_quiet = false;
            ev_angle = angle0;
            if(err) { m2_free(e); at += need; whole = k == count - 1; continue; }
        }
        at += need;
        hist[nhist++] = t;
        if(k == count - 1) whole = true;
    }
    if(nhist && hist[nhist - 1].big && ev_ans.d == hist[nhist - 1].val.d) ans_of(&hist[nhist - 1]);     /* KINBIG: Ans, all its digits */
    if(!whole || at + 5 > len || d[at] != 'L' || !m2_empty(line)) return;
    uint32_t n = d[at + 1] | d[at + 2] << 8;
    int pos = d[at + 3] | d[at + 4] << 8;
    if(!n || n > len - at - 5) return;
    expr_t *e = vars_unpack_expr(d + at + 5, n);
    if(!e) return;
    if(!hist_expr_ok(e, false)) { m2_free(e); return; }
    m2_free(line);
    line = e;
    cur.e = line;
    cur.pos = pos <= line->n ? pos : line->n;
}

/* Wait for a key. INP2: the cursor blinks in the shared key wait (math2d.h,
   m2_blink), as in every other input line; with a tab or a history line lit
   no cursor is drawn, so nothing blinks. (BAT1's box copy is that blink now.) */
static int wait_key(void)
{
    int k = key_wait();
    no_cursor = false;
    return k;
}

/* G3 (CG100+): HOME's CATALOG key. The same catalog_search as SHIFT CATALOG below, into this line,
   so a command lands with its cursor inside the brackets as it does here */
/* V110SEARCH: a command picked in HOME's search is typed in the line and Calculate opens over the search
   (home_open_app): BACK before any EXE empties the line and is the results again; HOME is HOME */
static bool search_was_fresh, search_fresh;
static int search_open_calc(void)
{
    sel = -1;
    tab = 0;                    /* the line, where the pick is */
    hist_postfix_ans(search_was_fresh);
    search_fresh = true;
    int r = home_open_app(0);
    search_fresh = false;
    search_was_fresh = ans_fresh && m2_empty(line);
    return r;
}

bool calc_search(void (*behind)(void))
{
    if(!line) {
        line = m2_new(NULL, 0, false);
        cur.e = line;
        cur.pos = 0;
        hist_load();
    }
    search_was_fresh = ans_fresh && m2_empty(line);
    catalog_behind = behind;
    catalog_home = true;                /* V110SEARCH: HOME's search lists everything (homesearch.h) */
    int (*was)(void) = catalog_home_calc;       /* (V200SUBJSEARCH: a subject the search opened may search too) */
    catalog_home_calc = search_open_calc;
    bool lit = catalog_search(&cur);
    catalog_home_calc = was;
    catalog_home = false;
    return lit;
}

//--- EACT1: a calculation line of an eActivity page (calcpage.h) -----------------------
#include "calcpage.h"

calc_ans_t *calc_page_eval(expr_t const *e, int *err)
{
    entry_t *h = calloc(1, sizeof *h);
    expr_t *c = h ? m2_copy(e, NULL, 0) : NULL;
    if(!c) { free(h); *err = EV_MEMORY; return NULL; }
    hist_quiet = page_run = true;
    *err = evaluate(c, h, true, false, NULL);
    hist_quiet = page_run = false;
    if(*err) { m2_free(c); free(h); return NULL; }
    return (calc_ans_t *)h;
}
void calc_page_free(calc_ans_t *a)
{
    if(!a) return;
    entry_free((entry_t *)a);
    free(a);
}
expr_t *calc_page_res(calc_ans_t *a) { return ((entry_t *)a)->res; }
char const *calc_page_note(calc_ans_t *a) { return ((entry_t *)a)->note; }
int calc_page_nwork(calc_ans_t *a) { return a ? ((entry_t *)a)->nwork : 0; }
void calc_page_working(calc_ans_t *a) { show_working((entry_t *)a); }

/* FORMAT on it, as in the history with FORMAT Key: Toggle: exact <-> decimal */
void calc_page_format(calc_ans_t *a)
{
    entry_t *h = (entry_t *)a;
    if(h->big) { big_format(h); return; }
    if(h->symbolic) {
        expr_t *d;
        if(h->exact) { m2_free(h->res); h->res = h->exact; h->exact = NULL; h->decimal = false; }
        else if((d = m2_new(NULL, 0, false))) {
            if(cas_expr_decimal(h->res, d)) { h->exact = h->res; h->res = d; h->decimal = true; }
            else m2_free(d);
        }
        return;
    }
    h->decimal = !h->decimal;
    if(h->exact) {
        if(h->decimal) ev_show(h->val, 2, h->res);
        else { m2_free(h->res); h->res = m2_copy(h->exact, NULL, 0); }
    }
    else ev_show(h->val, h->decimal ? 2 : 1, h->res);
}

int calc_page_height(expr_t const *res) { return line_h_(res, true); }
void calc_page_draw(expr_t *e, int y, int y0, int y1)
{
    int start[MAXROWS + 1], first, rows = wrap_rows(e);
    if(rows > 1) {
        first = e->n % WRAP ? e->n % WRAP : WRAP;
        for(int r = 0; r <= rows; r++) start[r] = r ? first + (r - 1) * WRAP : 0;
    }
    else rows = term_rows(e, start);
    m2_clip(y0, y1);
    for(int r = 0; r < rows; r++) {
        expr_t part = row_part(e, start, r);
        int w, u, d;
        m2_measure(&part, &w, &u, &d);
        u = m2_ink_up(&part);
        if(w > RIGHT) {                         /* one wide row: from its start; TOOLS > View Answer shows it all */
            m2_clip_x(0, at_right(358));
            m2_draw(&part, 0, y + u, NULL);
            m2_clip_x(0, FR_W - 1);
            if(y + u >= y0 && y + u + 20 <= y1) marker(at_right(361), y + u, mark_right_line, false);
        }
        else m2_draw(&part, RIGHT - w, y + u, NULL);
        y += u + d + GAP;
    }
    m2_clip(0, FR_H - 1);
}

/* The letters' lock put on (a text line) or every mode off (a calculation) */
void keypad_mod_lock(bool on) { mod = on ? MOD_ALOCK : MOD_NONE; }

void calc_undo_note(cursor_t const *c, int run) { undo_note(c, run); }
void calc_undo_off(bool off) { u_busy = off; }

/* A Calculate strip: the person's own history is set aside while the strip's is on the screen */
static entry_t *strip_hist;
static int strip_nhist;
bool calc_strip_begin(void)
{
    if(!line) {
        line = m2_new(NULL, 0, false);
        cur.e = line;
        cur.pos = 0;
        hist_load();
    }
    strip_hist = malloc(sizeof hist);
    if(!strip_hist) return false;
    if(edit >= 0) leave_edit();
    memcpy(strip_hist, hist, sizeof hist);
    strip_nhist = nhist;
    nhist = 0;
    sel = -1;
    tab = 0;
    reset_line();
    u_line_is(NULL);            /* (no Undo from one into the other) */
    return true;
}
/* (after vars_strip_begin: the strip's own lines) */
void calc_strip_load(void) { hist_load(); }
void calc_strip_end(void)
{
    clear_history();
    reset_line();
    u_line_is(NULL);
    memcpy(hist, strip_hist, sizeof hist);
    nhist = strip_nhist;
    free(strip_hist);
    strip_hist = NULL;
    tab = 0;
}

bool keypad_type(cursor_t *c, int k);
static int list_letter(int k)       /* the row of the letter typed: 0-25, 26 Ans, or -1 */
{
    if(k == K_FORMAT) return LIST_ITEMS - 1;
    int m = mod, i = -1;
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    keypad_type(&c, k);
    if(e->n == 1 && e->it[0].kind == IT_CHAR) {
        int ch = e->it[0].code | 32;
        if(ch >= 'a' && ch <= 'z') i = ch - 'a';
    }
    m2_free(e);
    mod = m;
    return i;
}

os_next_t calc_run(void)
{
    if(!line) {
        line = m2_new(NULL, 0, false);
        cur.e = line;
        cur.pos = 0;
        hist_load();                    /* HIST1: the history CG100+ was closed with */
    }
    left_back = false;
    vars_app_hook(hist_save);           /* V200SNAP: kept by a pause and an off too: it was gone after a long one */
    key_wait_release();
    while(1) {
        if(!m2_empty(line) || sel >= 0 || edit >= 0) ans_fresh = false;     /* HIST1 */
        keep_visible();
        draw();
        os_shift_exe = !tab && sel < 0 && edit < 0;
        bool consts = catalog_open_consts;
        int k = consts ? K_CATALOG : wait_key();
        os_shift_exe = false;
        if(k >= 0 && (k & K_CLIPKEY)) {         /* KEYS1: a key while CLIP is on */
            clip_key(&cur, k & ~K_CLIPKEY, draw_behind);
            continue;
        }
        line_del = false;
        ins_was = m2_ins;                       /* ARR1: INS lasts one key (SHIFT and ALPHA keep it) */
        if(k != K_SHIFT && k != K_ALPHA) m2_ins = false;

        if(k == K_HOME) {
            mod = MOD_NONE;
            hist_save();                /* HIST1 */
            return GO_HOME;
        }
        if((k == K_NEXTTAB || k == K_PREVTAB) && (cas_on || mod == MOD_SHIFT)) { mod = MOD_NONE; continue; }
        if(k == K_NEXTTAB || k == K_PREVTAB) {
            tab = (tab + (k == K_NEXTTAB ? 1 : 2)) % 3;
            mod = MOD_NONE;
            continue;
        }
        if(tab) {
            /* V110KEYS (measured): SETTINGS, with a list of its own; ALPHA and a letter goes to that vector or matrix, at the top */
            if(k == K_SHIFT || k == K_ALPHA) { keypad_type(NULL, k); continue; }
            if(k == K_SETTINGS) { settings_app(SA_MATRIX, draw_behind); continue; }
            int to = mod == MOD_ALPHA || mod == MOD_ALOCK ? list_letter(k) : -1;
            if(to >= 0) { list_sel[tab] = to; if(to < list_top[tab] || to > list_top[tab] + 5) list_top[tab] = to < LIST_ITEMS - 6 ? to : LIST_ITEMS - 6; continue; }
            /* matrix_ui.c: the editor and the list's Tools menu */
            if(mat_ui_list_key(tab == 1, list_sel[tab], k, draw_behind)) { hist_save(); return GO_HOME; }
            int *s = &list_sel[tab], *t = &list_top[tab];
            if(k == K_UP) *s = list_step(k, *s, LIST_ITEMS);     /* it wraps */
            if(k == K_DOWN) *s = list_step(k, *s, LIST_ITEMS);
            if(*s < *t) *t = *s;
            if(*s >= *t + 6) *t = *s - 5;
            continue;
        }
        if(k == K_SHIFT) {
            if(mod == MOD_SHIFT) mod = MOD_NONE;
            else if(mod == MOD_ALOCK) mod = MOD_ALOCK_SHIFT;
            else if(mod == MOD_ALOCK_SHIFT) mod = MOD_ALOCK;
            else mod = MOD_SHIFT;
            continue;
        }
        if(k == K_ALPHA) {
            if(mod == MOD_SHIFT) mod = MOD_ALOCK;           /* SHIFT ALPHA: alpha lock */
            else if(mod == MOD_ALPHA || mod == MOD_ALOCK || mod == MOD_ALOCK_SHIFT) mod = MOD_NONE;
            else mod = MOD_ALPHA;
            continue;
        }
        if(k == K_CATALOG && (mod == MOD_SHIFT || mod == MOD_ALOCK_SHIFT) && os_extras) {
            /* CG100+: SHIFT CATALOG (nothing on the OS) searches every Catalog item and command */
            mod = mod == MOD_ALOCK_SHIFT ? MOD_ALOCK : MOD_NONE;
            sel = -1;
            if(cas_on) { if(PART_READY(casapp, draw_behind)) { undo_note(&cur, 3); cas_menu(&cur, true, draw_behind); } continue; }
            catalog_behind = draw_behind;
            bool was_fresh = ans_fresh && m2_empty(line);
            catalog_search(&cur);
            if(catalog_go_home) { mod = MOD_NONE; hist_save(); return GO_HOME; }       /* PFIX4: a screen opened by the search */
            hist_postfix_ans(was_fresh);
            continue;
        }
        if(k == K_SETTINGS && (mod == MOD_SHIFT || mod == MOD_ALOCK_SHIFT) && os_extras) {
            /* GT5 (CG100+): SHIFT SETTINGS (nothing on the OS) swaps Degree and Radian */
            mod = mod == MOD_ALOCK_SHIFT ? MOD_ALOCK : MOD_NONE;
            if(cas_on) cas_radians();
            else settings_angle_toggle();
            continue;
        }
        if((k == K_SETTINGS || k == K_VARIABLE || k == K_CATALOG) && mod != MOD_SHIFT) {
            mod = (mod == MOD_ALOCK || mod == MOD_ALOCK_SHIFT) ? MOD_ALOCK : MOD_NONE;
            if(!os_extras && sel >= 0 && k != K_SETTINGS) continue;       /* V110KEYS (measured): nowhere to type it */
            if(k == K_SETTINGS) {
                if(cas_on) settings_menu_cas(draw_behind);
                else settings_menu(draw_behind);
                continue;
            }
            sel = -1;
            if(cas_on) {
                if(!PART_READY(casapp, draw_behind)) continue;
                undo_note(&cur, 3);
                if(k == K_CATALOG) cas_menu(&cur, false, draw_behind);
                else cas_letters(&cur, draw_behind);
                continue;
            }
            if(k == K_VARIABLE) varmenu_run(&cur, draw_behind);
            if(k == K_CATALOG) {
                bool was_fresh = ans_fresh && m2_empty(line);
                catalog_behind = draw_behind;
                catalog_run(&cur, 0);
                if(catalog_go_home) { hist_save(); return GO_HOME; }       /* SRCH2: a screen the search in All opened */
                if(consts && os_key_last == K_BACK && m2_empty(line)) { hist_save(); return GO_HOME; }     /* nothing picked: the results again */
                hist_postfix_ans(was_fresh);            /* HIST1: Ans in front of x! */
            }
            continue;
        }
        if(k == K_TOOLS && mod == MOD_SHIFT) {
            mod = MOD_NONE;
            if(os_extras && set_v[SI_HELP]) help_run();     /* CG100+: SHIFT TOOLS (nothing on the OS) opens Help, if it is wanted */
            continue;
        }
        if(k == K_TOOLS && !tab) {
            mod = (mod == MOD_ALOCK || mod == MOD_ALOCK_SHIFT) ? MOD_ALOCK : MOD_NONE;
            static popitem_t const items[] = { { "m" CH_MUL "n", NULL, 0 }, { "Delete Line", NULL, 0 },
                { "Delete All", NULL, 0 }, { "Prime Factorization", NULL, 0 }, { "Show Working", NULL, 0 },
                /* HOMES4: the A-level setups (x_eqx.c) */
                /* V1SOLVE: Solve a Question (x_eqx.c) after Expansions: every other item keeps its place from the
                   top (DOWN x5 Integration Methods) and from the bottom (UP UP Show That) */
                { "Integration Methods", NULL, 0 }, { "Expansions", NULL, 0 }, { "Solve a Question", NULL, 0 },
                { "R Form", NULL, 0 }, { "Show That", NULL, 0 }, { "Complex Series", NULL, 0 }, { "CG100+ Help", NULL, 0 },
                { "Copy to Document", NULL, 0 },        /* V210DOC: doc.c; shown after Solve a Question */
                { "CAS Pages", NULL, 0 } };             /* V210CASUI: the CAS app's: the pages it was before, when there are any */
            /* HOMES4: Complex Series in a+bi only; c is the item's index in items[] */
            popitem_t it[14];
            int n = 0, id[14];
            bool const doc = os_extras && DOCS_ON && (nhist > 0 || !m2_empty(line));
            bool const pages = cas_on && PART_READY(casapp, draw_behind) && cas_pages(false, NULL, NULL) > 0;
            for(int i = 0; i < 14 && cas_on; i++) {
                if(i < 5 || (i == 11 && set_v[SI_HELP]) || (i == 12 && doc) || (i == 13 && pages)) { id[n] = i; it[n++] = items[i]; }
            }
            /* PF1: CG+ moves Prime Factorization to FORMAT; the OS keeps its TOOLS row */
            for(int i = 0; i < 12 && os_extras && !cas_on; i++) {
                if(i != 3 && (i != 10 || ev_complex == 1) && (i != 11 || set_v[SI_HELP])) { id[n] = i; it[n++] = items[i]; }
                if(i == 7 && doc) { id[n] = 12; it[n++] = items[12]; }
            }
            if(os_extras && solve_off()) for(int i = 0; i < n; i++) if(id[i] >= 5 && id[i] <= 10) it[i].flags |= POP_OFF;
            /* NOV1FIX1: the answer has Working: the list opens on Show Working */
            int at = !os_extras || nhist <= 0 ? 0 : cas_on ? (hist[menu_entry()].nwork > 0 || hist[menu_entry()].symbolic ? 4 : 0) : hist[menu_entry()].nwork > 0 ? 3 : 0;   /* (PF1: its row, one up) */
            int c = os_extras ? calc_popup_at("Tools", it, n, at) : calc_popup("Tools", items, 4);
            if(c >= 0 && os_extras) c = id[c];
            if(c == 11 && os_extras) { help_run(); continue; }
            if(c == 13) {
                bool home = false;
                cas_pages(true, draw_behind, &home);
                if(home) { mod = MOD_NONE; hist_save(); return GO_HOME; }
                continue;
            }
            if(c == 12) {
                if(PART_READY(docs, draw_behind)) doc_add((sel >= 0 || edit >= 0 || m2_empty(line)) && nhist > 0 ? hist[menu_entry()].expr : line, draw_behind);
                continue;
            }
            if(c == 7 && os_extras) {
                if(xq_solve(draw_behind)) { mod = MOD_NONE; hist_save(); return GO_HOME; }
                continue;
            }
            if(c == 10 && os_extras) {
                expr_t *p = NULL;
                if(xq_cplx(&p, draw_behind)) { mod = MOD_NONE; hist_save(); return GO_HOME; }
                if(p) { if(sel >= 0) sel = -1; m2_insert_expr(&cur, p); m2_free(p); }
                continue;
            }
            if(c >= 5 && c <= 9 && c != 7) {
                expr_t *p = NULL;
                if(xq_calc(c - 5 - (c > 7), &p, draw_behind)) { mod = MOD_NONE; hist_save(); return GO_HOME; }
                if(p) {
                    /* OK on the Result: the answer goes in the line, as Ans would */
                    if(sel >= 0) sel = -1;
                    m2_insert_expr(&cur, p);
                    m2_free(p);
                }
                continue;
            }
            if(c == 3) { hist_prime_factor(); continue; }       /* HIST1 */
            if(c == 0) { sel = -1; mat_ui_template(&cur, draw_behind); continue; }    /* m x n */
            if(c == 4 && nhist > 0) {                   /* CG100+: the method lines of a symbolic answer */
                entry_t *h = &hist[menu_entry()];
                if(cas_on) cas_show_working(h);
                else if(h->nwork) show_working(h);
                else {                                  /* V200UX: (nothing happened) */
                    popup_tip = true;
                    popup_message("No working for this answer.", "solve(), diff() ... have it.", draw_behind);
                }
                continue;
            }
            if(c == 1 || c == 2) {
                bool ok = calc_ask(c == 1 ? "Delete Line?" : "Delete All?");
                /* V110AUDITMATHS (measured): the lit entry, the next one lit after it; on the input line only what is
                   typed there goes (the last calculation went, unasked) */
                if(ok && c == 1 && edit < 0 && (sel < 0 || sel >= 2 * nhist)) { undo_note(&cur, 2); reset_line(); sel = -1; }
                else if(ok && c == 1 && nhist > 0) {
                    int i = menu_entry();
                    if(edit >= 0) leave_edit();
                    entry_free(&hist[i]);
                    memmove(hist + i, hist + i + 1, sizeof *hist * (nhist - i - 1));
                    nhist--;
                    sel = i < nhist ? 2 * i : -1;
                }
                if(ok && c == 2) {
                    clear_history();
                    reset_line();
                }
            }
            continue;
        }

        /* Typing keys, by layer */
        action_t const *a = NULL;
        int m = mod;
        if(m == MOD_SHIFT || m == MOD_ALOCK_SHIFT)
            a = lookup_shifted(k);
        else if(m == MOD_ALPHA || m == MOD_ALOCK)
            a = lookup(alpha, sizeof alpha / sizeof *alpha, k);
        else
            a = lookup(plain, sizeof plain / sizeof *plain, k);
        mod = (m == MOD_ALOCK || m == MOD_ALOCK_SHIFT) ? MOD_ALOCK : MOD_NONE;
        if(a) {
            if(sel >= 0) {
                /* a highlighted line (measured): a result takes no typing; a calculation line is
                   emptied and typed in afresh */
                if(a->kind == A_CLIP && os_extras && sel < 2 * nhist) {
                    /* V110FIXES: SHIFT 0 on a lit line, calculation or result: the Clipboard popup with Copy (the
                       OS does nothing there: cgemu). Copied: the light goes out, so SHIFT . pastes in the input line */
                    draw_screen();
                    clip_offer(sel & 1 ? hist[sel / 2].res : hist[sel / 2].expr);
                    clip_offer_copy();
                    clip_offer_drop();
                    if(clip_took) sel = -1;
                    continue;
                }
                if((sel & 1) || a->kind == A_INS || a->kind == A_CLIP) continue;
                start_edit(sel, 2);
            }
            if(a->kind != A_CLIP && a->kind != A_INS) undo_note(&cur, a->kind == A_PASTE ? 3 : 1);     /* V110DAILY */
            do_action(a);
            continue;
        }
        if(k == K_UNDO || k == K_REDO) {        /* V110DAILY: SHIFT BACK, SHIFT OK in the line being typed */
            if((sel >= 0 || !undo_key(&cur, k)) && edit < 0 && m2_empty(line)) back_again(k);
            continue;
        }
        if(k != K_DEL) u_run = 0;
        if((m == MOD_SHIFT || m == MOD_ALOCK_SHIFT) && k == K_EXE && sel < 0 && edit < 0 && (!m2_empty(line) || (nhist > 0 && hist[nhist - 1].expr))) {
            /* SHIFT EXE (the "\xe2\x89\x88" above EXE): the answer as a decimal. NB1 (measured, OS 02.20): on an
               empty line after an answer it repeats the last calculation, as EXE does, and shows it as a decimal */
            bool again = m2_empty(line);
            if(again) {                     /* (as EXE's repeat below, INP2) */
                m2_free(line);
                line = m2_copy(hist[nhist - 1].expr, NULL, 0);
                cur.e = line;
                cur.pos = line->n;
            }
            expr_t *was = line;
            execute();
            if(again && (line != cur.e || !m2_empty(line))) { cur.e = line; cur.pos = line->n; }
            if(line != was && nhist > 0) {
                entry_t *h = &hist[nhist - 1];
                h->decimal = true;
                /* UX3: a symbolic answer (an equation solved by EXE, a CG100+ command) was replaced by
                   the number in h->val, which is not its value (5^(x-2)=71570 showed 0): its numbers
                   as decimals instead */
                if(h->big) big_format(h);
                else if(!h->symbolic) ev_show(h->val, 2, h->res);
                else if(cas_on) h->decimal = cas_decimal(h);
                else {
                    expr_t *keep = m2_copy(h->res, NULL, 0);        /* UX4: FORMAT goes back to it */
                    if(!cas_here() || !cas_line_decimal(h->res)) { h->decimal = false; if(keep) m2_free(keep); }
                    else { if(h->exact) m2_free(h->exact); h->exact = keep; }
                }
            }
            continue;
        }
        bool fmt_shift = k == K_FORMAT && (m == MOD_SHIFT || m == MOD_ALOCK_SHIFT);     /* KEYS1 */
        if(m != MOD_NONE && m != MOD_ALOCK && !fmt_shift
           && !((m == MOD_SHIFT || m == MOD_ALOCK_SHIFT) && (k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN)))
            continue;                      /* SHIFT/ALPHA + a key with nothing on it (HIST1, measured: SHIFT + a cursor key is the cursor key) */

        if(k == K_FORMAT && nhist > 0 && edit < 0 && (sel < 0 ? m2_empty(line) : true)) {
            /* KEYS1 (measured, OS 02.20; User's Guide, "FORMAT Key"): SHIFT FORMAT does what
               FORMAT does under the other setting: the Format menu (FORMAT Key: Toggle), the
               toggle (FORMAT Key: Format Menu) */
            bool fmt_menu = format_menu != fmt_shift;
            /* FORMAT (Toggle): standard form <-> decimal, on the selected or last result */
            entry_t *h = &hist[menu_entry()];
            if(h->symbolic) {
                /* UX4: exact <-> decimal on every kind of answer (lists, x= answers, labelled points, ...);
                   the Working is TOOLS > Show Working. With SETTINGS > FORMAT key: Menu, the menu has
                   S<->D and Show Working */
                if(fmt_menu) {
                    popitem_t fm[2];
                    int nf = 0, fw = -1;
                    fm[nf++] = (popitem_t){ "\x02" "0", NULL, 0 };
                    if(h->nwork || cas_on) { fw = nf; fm[nf++] = (popitem_t){ "Show Working", NULL, 0 }; }
                    int f = calc_popup("Format", fm, nf);
                    if(f >= 0 && f == fw) { if(cas_on) cas_show_working(h); else show_working(h); continue; }
                    if(f != 0) continue;
                }
                if(h->exact) {
                    m2_free(h->res);
                    h->res = h->exact;
                    h->exact = NULL;
                    h->decimal = false;
                    h->area_alt = false;            /* PFIX3 */
                }
                else if(cas_on) cas_decimal(h);
                else {
                    expr_t *d = m2_new(NULL, 0, false);
                    if(d && cas_here() && cas_expr_decimal(h->res, d)) { h->exact = h->res; h->res = d; h->decimal = true; h->rscroll = 0; }
                    else if(d) m2_free(d);          /* (no number in it to turn) */
                    h->area_alt = true;             /* PFIX3: the area's decimals too */
                }
                continue;
            }
            if(h->big) {
                if(fmt_menu) {                      /* (a long number has no other form; its factors) */
                    static popitem_t const bm[2] = { { "\x02" "0", NULL, 0 }, { "Prime Factorization", NULL, 0 } };
                    int f = calc_popup("Format", bm, 2);
                    if(f == 1) hist_prime_factor();
                    if(f != 0) continue;
                }
                big_format(h);
                continue;
            }
            if(h->exact) {                         /* Exact ln and e: exact <-> decimal */
                h->decimal = !h->decimal;
                h->area_alt = h->decimal;           /* EX1: the area line's decimals with the answer's (PFIX3) */
                if(h->decimal) ev_show(h->val, 2, h->res);
                else { m2_free(h->res); h->res = m2_copy(h->exact, NULL, 0); }
                continue;
            }
            if(fmt_menu) {
                static popitem_t const fm[8] = { { "\x02" "0", NULL, 0 }, { "\x02" "1", NULL, 0 },
                    { "Sexagesimal", NULL, 0 }, { "ENG Notation", NULL, 0 }, { "Reverse ENG Notation", NULL, 0 },
                    { "Prime Factorization", NULL, 0 },         /* PF1: with the + it is here, not in TOOLS */
                    { "Standard Form", NULL, 0 }, { "Ordinary Number", NULL, 0 } };      /* GCSE's two, under Casio's (board.h) */
                int f = calc_popup("Format", fm, !os_extras ? 5 : board_gcse() && !h->val.kind && !h->val.im ? 8 : 6);
                if(f == 5) { hist_prime_factor(); continue; }
                if(f >= 6) { gcse_form(h->val.d, f == 7, h->res); continue; }
                if(f == 0) { h->decimal = !h->decimal; ev_show(h->val, h->decimal ? 2 : 1, h->res); h->area_alt = !h->area_alt; }
                if(f == 1) { h->mixed = !h->mixed; ev_show(h->val, h->mixed ? 3 : 1, h->res); }
                if(f >= 2 && !h->eng) m2_clear(h->res);         /* V110KEYS: ENG and Reverse ENG go on from the last one */
                if(f >= 0) h->eng = f >= 3;
                if(f >= 2) ev_show(h->val, f + 2, h->res);
                continue;
            }
            h->decimal = !h->decimal;
            h->eng = false;
            h->area_alt = !h->area_alt;             /* PFIX3: the area's row follows */
            ev_show(h->val, h->decimal ? 2 : 1, h->res);
            continue;
        }
        if(k == K_UP) {
            if(sel >= 0) { if(!tall_step(-1) && sel > 0) sel--; }      /* EZ3: through a tall line first */
            else if(!m2_up(&cur)) {
                if(edit > 0) { sel = 2 * edit - 1; leave_edit(); }       /* out of an edited line: the result above */
                else if(edit < 0 && nhist > 0) sel = 2 * nhist - 1;
            }
            continue;
        }
        /* V110AUDITMATHS (measured): the page keys: the line above the top one shown, at the bottom then; or the one
           below the last, at the top */
        if(k == K_PGUP && (nhist > 0 || edit >= 0)) {
            if(edit >= 0) leave_edit();
            int i = 0, t, h;
            if(tall_page(-1)) continue;
            while(i < 2 * nhist && (line_span(i, &t, &h), t < scroll)) i++;
            sel = i > 0 ? i - 1 : 0;
            line_span(sel, &t, &h);
            scroll = t + h > VIEW ? t + h - VIEW : 0;
            page_on(k, sel, 2 * nhist);         /* V200HOLD */
            continue;
        }
        if(k == K_PGDOWN && sel >= 0) {
            if(tall_page(1)) continue;
            int i = sel, t, h, last = m2_empty(line) ? 2 * nhist - 1 : 2 * nhist;
            while(i < 2 * nhist && (line_span(i, &t, &h), t + h <= scroll + VIEW)) i++;
            if(i > last) sel = last < 2 * nhist ? -1 : last;
            else {
                sel = i;
                if(i < 2 * nhist) { line_span(i, &t, &h); scroll = t; }
            }
            if(sel >= 0) page_on(k, sel, last + 2);      /* (past the last: the input line) */
            continue;
        }
        if(k == K_DOWN) {
            if(sel >= 0) {
                if(tall_step(1)) continue;          /* EZ3 */
                /* the input line is a line to stop on only when it has text */
                if(sel < 2 * nhist - 1 || (sel == 2 * nhist - 1 && !m2_empty(line))) sel++;
                else if(sel == 2 * nhist - 1) sel = -1;
            }
            else if(!m2_down(&cur) && edit >= 0) { sel = 2 * edit + 1; leave_edit(); }
            continue;
        }
        if(sel >= 0) {
            if(sel & 1) {
                /* a result: OK or EXE puts it in the input line (a big matrix: its Ans window) */
                if(k == K_LEFT || k == K_RIGHT) {       /* LST1: a wide list result scrolls */
                    entry_t *h = &hist[sel / 2];
                    int w, u, d;
                    m2_measure(h->res, &w, &u, &d);
                    if(w > RIGHT && (list_line(h->res) || wide_row(h->res))) {
                        h->rscroll += k == K_RIGHT ? 24 : -24;
                        if(h->rscroll > list_scroll_max(w)) h->rscroll = list_scroll_max(w);
                        if(h->rscroll < 0) h->rscroll = 0;
                    }
                    continue;
                }
                if(k == K_OK || k == K_EXE) {
                    entry_t *h = &hist[sel / 2];
                    if(lst_big(&h->val)) lst_window(&h->val);       /* LST1 */
                    else
                    if((h->val.kind == EVK_MAT || h->val.kind == EVK_VCT) && h->val.obj)
                        mat_ui_window(&h->val);     /* V110KEYS (measured): a small one too */
                    else if(cas_on) {
                        expr_t *a = h->noans ? NULL : h->exact || !h->symbolic ? m2_copy(h->res, NULL, 0) : cas_answer(h);     /* (as it is shown now) */
                        if(a) { sel = -1; undo_note(&cur, 3); m2_insert_expr(&cur, a); clip_put(a); m2_free(a); }
                    }
                    else {
                        sel = -1;
                        m2_insert_expr(&cur, h->res);
                        clip_put(h->res);       /* KEYS1 (measured): and into the clipboard (SHIFT . puts it in again) */
                    }
                }
                continue;
            }
            /* a calculation line: LEFT / RIGHT put the cursor in it (at its end / start), AC empties it */
            if(k == K_LEFT || k == K_RIGHT) start_edit(sel, k == K_LEFT ? 1 : 0);
            else if(k == K_AC) start_edit(sel, 2);
            else if(k == K_OK || (k == K_EXE && os_extras && sel < 2 * nhist && !set_v[SI_OLDEXE])) {
                /* V200STOP (Sayer, 23 Dec): EXE too, unless Settings > Old Calculations says Work Out Again.
                   the OS only puts the highlight out (cgemu, OS 02.20). V110FIXES (Sayer, 21 Dec: "you cant click
                   onto your input to copy it"): with the extras it goes into the input line and the clipboard,
                   as OK on a result does */
                int i = sel / 2;
                sel = -1;
                if(os_extras && i < nhist) { m2_insert_expr(&cur, hist[i].expr); clip_put(hist[i].expr); }
            }
            else if(k == K_EXE) {
                if(sel == 2 * nhist) { sel = -1; execute(); }
                else {
                    int from = edited_from(sel / 2);
                    sel = -1;
                    if(from >= 0) rerun(from);
                }
            }
            continue;
        }
        if(k == K_DEL) { undo_note(&cur, 2); m2_delete(&cur); line_del = true; }
        /* NB1 (measured, OS 02.20): at the outer ends of the line the cursor wraps round: LEFT at the
           start goes to the end, RIGHT at the end to the start (12 RIGHT 3 is 312) */
        bool outer = !cur.e->parent && cur.e->n > 0;
        if(k == K_LEFT)  { if(outer && cur.pos == 0) cur.pos = cur.e->n; else m2_left(&cur); }
        if(k == K_RIGHT) { if(outer && cur.pos == cur.e->n) cur.pos = 0; else m2_right(&cur); }
        if(edit >= 0) {
            /* in a history line: AC empties it, BACK undoes the edit, EXE runs it and the lines below */
            if(k == K_AC) { m2_clear(hist[edit].expr); cur.e = hist[edit].expr; cur.pos = 0; }
            if(k == K_BACK) cancel_edit();
            if((k == K_EXE || k == K_OK) && !m2_empty(hist[edit].expr)) rerun(edit);
            continue;
        }
        if(k == K_AC) {
            /* an empty line: AC asks to clear the history (measured: the Tools > Delete All dialog) */
            if(!m2_empty(line)) reset_line();
            else if(nhist > 0 && calc_ask("Delete All?")) { clear_history(); reset_line(); }
        }
        if(k == K_EXE || k == K_OK) search_fresh = false;
        if(k == K_BACK && os_from_search && sel < 0 && (search_fresh || m2_empty(line))) {     /* V110SEARCH: opened from HOME's search: BACK here is the results again */
            if(search_fresh) reset_line();
            left_back = true;
            mod = MOD_NONE;
            hist_save();
            return GO_HOME;
        }
        if(k == K_BACK && !m2_empty(line)) reset_line();        /* HIST1 (measured): BACK empties the input line too */
        if((k == K_EXE || k == K_OK) && !m2_empty(line))
            execute();
        else if((k == K_EXE || k == K_OK) && nhist > 0 && hist[nhist - 1].expr) {
            /* INP2 (measured): EXE or OK on an empty line runs the last calculation again */
            m2_free(line);
            line = m2_copy(hist[nhist - 1].expr, NULL, 0);
            cur.e = line;
            cur.pos = line->n;
            execute();
            if(line != cur.e || !m2_empty(line)) { cur.e = line; cur.pos = line->n; }
        }
    }
}


/* HOME's icon (home.c cas_app_open) */
bool calc_cas(void)
{
    if(cas_on) return false;
    if(!cas_set && (cas_set = calloc(1, sizeof *cas_set))) cas_set->sel = cas_set->edit = -1;
    if(!cas_defs) cas_defs = calloc(CWD_LETTERS, sizeof *cas_defs);
    if(!cas_set || !cas_defs) { popup_message("Not enough memory", NULL, os_clear); return false; }
    cas_swap();
    cas_on = m2_sum_letter = true;
    calc_run();
    cas_on = m2_sum_letter = false;
    cas_swap();
    hint_h = 0;
    return !left_back;
}

/* Typing in another app's input line with Calculate's keys (SHIFT/ALPHA,
   templates, cursor keys, DEL). Returns true if the key was used. The
   status-bar indicator state is shared (keypad_mod). */
bool keypad_flat;
bool keypad_line;               /* V110AUDITGRAPH (measured): a number's box on the OS is all one line: 1⌟2, √(2, e^(1, 2×10 3 too (+ off) */
bool keypad_num;                /* V110KEYS (measured): the number boxes of Distribution, Conic and Financial leave out what no number has (+ off) */
bool keypad_num_out(int k)
{
    if(!keypad_num || os_extras) return false;
    if(mod == MOD_SHIFT || mod == MOD_ALOCK_SHIFT) return k == K_XTT || k == K_POW || k == K_COMMA || k == K_LPAR || k == K_4 || k == K_5 || k == K_PLUS;
    if(mod == MOD_ALPHA || mod == MOD_ALOCK) return k == K_DOT || k == K_EXP10;
    return k == K_COMMA;
}
bool keypad_type(cursor_t *c, int k)
{
    if(k >= 0 && (k & K_CLIPKEY)) { clip_key(c, k & ~K_CLIPKEY, NULL); return true; }     /* KEYS1 */
    if(k == K_UNDO || k == K_REDO) { undo_key(c, k); return true; }       /* V110DAILY */
    if(k == K_SHIFT) {
        mod = mod == MOD_SHIFT ? MOD_NONE : mod == MOD_ALOCK ? MOD_ALOCK_SHIFT
            : mod == MOD_ALOCK_SHIFT && os_extras ? MOD_ALOCK : MOD_SHIFT;
        return true;
    }
    if(k == K_ALPHA) {
        if(mod == MOD_SHIFT) mod = MOD_ALOCK;
        else if(mod == MOD_ALPHA || mod == MOD_ALOCK || mod == MOD_ALOCK_SHIFT) mod = MOD_NONE;
        else mod = MOD_ALPHA;
        return true;
    }
    action_t const *a;
    int m = mod;
    if(k == K_SETTINGS && (m == MOD_SHIFT || m == MOD_ALOCK_SHIFT) && os_extras) {
        /* GT5 (CG100+): SHIFT SETTINGS in any input line (a Graph&Table row...) */
        mod = m == MOD_ALOCK_SHIFT ? MOD_ALOCK : MOD_NONE;
        settings_angle_toggle();
        return true;
    }
    if(keypad_num_out(k) || (!os_extras && k == K_XTT && (m == MOD_SHIFT || m == MOD_ALOCK_SHIFT))) {     /* V110KEYS (measured): → is Calculate's alone */
        mod = m == MOD_ALOCK || m == MOD_ALOCK_SHIFT ? MOD_ALOCK : MOD_NONE;
        return true;
    }
    if(keypad_flat && m == MOD_NONE && (k == K_SQUARE || k == K_POW || k == K_FRAC || k == K_SQRT || k == K_EXP)) {
        /* V101SHEET2: a linear line (the Spreadsheet's Sequence form): x² is the ² character, ^ the caret (measured);
           V110AUDITMATHS: its cells too, and the fraction mark, √( and e^( */
        undo_note(c, 1);
        if(k == K_SQRT || k == K_EXP) m2_insert_char(c, k == K_SQRT ? TOK_FSQRT : TOK_FEXP);
        else m2_insert_string(c, k == K_SQUARE ? "\xe5\xc2" : k == K_POW ? "^" : "\xbb");
        return true;
    }
    if(keypad_flat && (m == MOD_SHIFT || m == MOD_ALOCK_SHIFT) && (k == K_POW || k == K_SQRT || k == K_FRAC)) {
        /* logab( and the x-th root sign; the mixed number does nothing (measured) */
        mod = m == MOD_ALOCK_SHIFT ? MOD_ALOCK : MOD_NONE;
        if(k == K_FRAC) return true;
        undo_note(c, 1);
        if(k == K_POW) m2_insert_char(c, TOK_FLOGB);
        else m2_insert_string(c, "\xb8");
        return true;
    }
    if((keypad_line && (m == MOD_NONE || m == MOD_ALOCK) && (k == K_FRAC || k == K_SQRT || k == K_EXP || k == K_EXP10))
        || (keypad_flat && m == MOD_NONE && k == K_EXP10)) {      /* (V110KEYS, measured: x10 is a character on every flat line) */
        mod = m == MOD_ALOCK ? MOD_ALOCK : MOD_NONE;
        m2_insert_string(c, k == K_FRAC ? "\xbb" : k == K_SQRT ? "\x86(" : k == K_EXP ? "e^(" : set_x10() == 0 ? CH_MUL "10^" : "\x0f");      /* (V110KEYS, measured: ×10 Key on Power) */
        return true;
    }
    if(m == MOD_SHIFT || m == MOD_ALOCK_SHIFT) a = lookup_shifted(k);
    else if(m == MOD_ALPHA || m == MOD_ALOCK) a = lookup(alpha, sizeof alpha / sizeof *alpha, k);
    else a = lookup(plain, sizeof plain / sizeof *plain, k);
    mod = (m == MOD_ALOCK || m == MOD_ALOCK_SHIFT) ? MOD_ALOCK : MOD_NONE;
    cursor_t save = cur;
    cur = *c;
    bool used = false;
    if(a && a->kind != A_CLIP && a->kind != A_INS) undo_note(&cur, a->kind == A_PASTE ? 3 : 1);     /* V110DAILY */
    else if(k != K_DEL) u_run = 0;
    if(a) { no_auto_ans = true; do_action(a); no_auto_ans = false; used = true; }
    else if(m == MOD_NONE || m == MOD_ALOCK) {
        if(k == K_DEL)   { undo_note(&cur, 2); m2_delete(&cur); used = true; }
        if(k == K_LEFT)  { m2_left(&cur); used = true; }
        if(k == K_RIGHT) { m2_right(&cur); used = true; }
        if(k == K_UP)    used = m2_up(&cur);
        if(k == K_DOWN)  used = m2_down(&cur);
    }
    *c = cur;
    cur = save;
    return used;
}

/* V110AUDITMATHS: a value typed on a row of a form is one line, as on the OS (1⌟6, √(2, 2^3): a template there was
   drawn over the rows above and below. sh_ascii (sheet_calc.c) reads it */
bool flat_type(cursor_t *c, int k, void (*behind)(void))
{
    bool was = keypad_flat;
    if(m2_empty(c->e)) conic_value_of = NULL;
    keypad_flat = true;
    bool used = behind ? field_type(c, k, behind) : keypad_type(c, k);
    keypad_flat = was;
    return used;
}

int keypad_mod(void) { return mod; }
void keypad_mod_put(int m) { mod = m; }

/* KEYS1: SHIFT or ALPHA dropped by a key that is not typed (A-LOCK stays) */
/* V110AUDITUI (cgemu, every form): SHIFT or ALPHA is for one key only. A key that typed nothing with it (an arrow,
   BACK...) still used it up: it goes when the screen is next drawn, or at the next key (keywait.c) */
static bool mod_used;
/* LOCK: the lock screen's keys are not the editor's: SHIFT and ALPHA are as they were once it is open (keywait.c) */
int keypad_mod_keep(void) { return mod << 1 | mod_used; }
void keypad_mod_back(int kept) { mod = kept >> 1; mod_used = kept & 1; }
void keypad_mod_used(bool one) { if(mod_used) keypad_mod_clear(); mod_used = one && (mod == MOD_SHIFT || mod == MOD_ALPHA || mod == MOD_ALOCK_SHIFT); }
bool keypad_types_none(int k)
{
    return (mod == MOD_SHIFT || mod == MOD_ALOCK_SHIFT) && (k == K_0 || (k == K_DOT && !(clipboard && clipboard->n)));
}
void keypad_mod_clear(void)
{
    if(mod == MOD_SHIFT || mod == MOD_ALPHA) mod = MOD_NONE;
    else if(mod == MOD_ALOCK_SHIFT) mod = MOD_ALOCK;
}

/* UX8: the one field editor (catalog.h). Its keys are handled here only, so that every
   setup field types the same as Calculate's line. */
bool field_popup_key(int k) { return k == K_CATALOG || k == K_VARIABLE; }
bool field_starts(int k)
{
    /* the keys that type although eq_types_something says no: the popups, ALPHA FORMAT (Ans) */
    return field_popup_key(k) || (k == K_FORMAT && (mod == MOD_ALPHA || mod == MOD_ALOCK));
}
bool field_type(cursor_t *c, int k, void (*behind)(void))
{
    if(k >= 0 && (k & K_CLIPKEY)) { clip_key(c, k & ~K_CLIPKEY, behind); return true; }    /* KEYS1 */
    int m = mod;
    bool sh = m == MOD_SHIFT || m == MOD_ALOCK_SHIFT;
    if(k == K_CATALOG || (k == K_VARIABLE && !sh)) {
        mod = (m == MOD_ALOCK || m == MOD_ALOCK_SHIFT) ? MOD_ALOCK : MOD_NONE;
        if(k == K_VARIABLE) {
            varmenu_whole_frame = true;
            varmenu_run(c, behind);
            varmenu_whole_frame = false;
        }
        else if(!sh) {
            catalog_behind = behind;
            catalog_run(c, 0);              /* Calculate's Catalog (the OS's in the Solver line: the same root) */
        }
        else if(os_extras) {
            catalog_behind = behind;
            catalog_fields = true;
            catalog_search(c);
            catalog_fields = false;
        }
        return true;
    }
    /* NOV0FIX1: in a CG+ form's field, SIN then x² (or ^) is sin²( as printed (printed.c) */
    if(os_extras && field_printed && (m == MOD_NONE || m == MOD_ALOCK) && (k == K_SQUARE || k == K_POW) && pn_power_key(c, k == K_SQUARE))
        return true;
    return keypad_type(c, k);
}

/* V1APPS2: the Memory app's SYSTEM item, Calculate's history there. Its size as
   OS 02.20 shows it (measured: 44 bytes once Calculate has been open, then 64
   for "1+2" and 68 for "3x45": 52 + 4 for each thing typed); delete empties it */
int calc_mem_size(void)
{
    if(!line) {
        line = m2_new(NULL, 0, false);
        cur.e = line;
        cur.pos = 0;
        hist_load();
    }
    int n = 44;
    for(int i = 0; i < nhist; i++) n += 52 + 4 * (hist[i].expr ? hist[i].expr->n : 0);
    return n;
}
void calc_mem_delete(void)
{
    if(!line) {
        line = m2_new(NULL, 0, false);
        cur.e = line;
        cur.pos = 0;
        hist_load();
    }
    clear_history();
    hist_save();
}

/* Line i of the history as Memory's SYSTEM page lists it: the even ones what was typed, the odd ones the
   result (right of the page); false past the end. calc_mem_size() has loaded it */
bool calc_mem_line(int i, char *out, int size)
{
    if(i < 0 || i >= 2 * nhist) return false;
    vars_expr_text(i & 1 ? hist[i / 2].res : hist[i / 2].expr, out, size);
    return true;
}

//--- EACT3: the last line of a Calculate strip on its eActivity card ----------------------
#include "eact_live.h"
/* (a line kept without its answer is not worked out here: it may store in a variable) */
bool calc_live(livecard_t *l, int view)
{
    uint32_t len, at = 4;
    uint8_t const *d = vars_hist(&len);
    (void)view;
    l->colour = OS_BLACK;
    if(!d || len < 4 || d[0] != HIST_VER || (d[2] | d[3] << 8) != (int)sizeof(value_t) || !d[1]) {
        snprintf(l->why, sizeof l->why, "No calculation yet");
        return false;
    }
    for(int k = 0; k < d[1] && at + 6 <= len; k++) {
        uint32_t el = d[at + 2] | d[at + 3] << 8, rl = d[at + 4] | d[at + 5] << 8;
        bool stored = d[at] & 4;
        uint32_t need = el + (stored ? rl + sizeof(value_t) : 0);
        at += 6;
        if(!el || need > len - at) break;
        if(k == d[1] - 1) {
            l->e = vars_unpack_expr(d + at, el);
            if(l->e && !hist_expr_ok(l->e, false)) { m2_free(l->e); l->e = NULL; }
            if(l->e && stored) {
                l->res = vars_unpack_expr(d + at + el, rl);
                if(l->res && !hist_expr_ok(l->res, false)) { m2_free(l->res); l->res = NULL; }
            }
        }
        at += need;
    }
    return false;
}
