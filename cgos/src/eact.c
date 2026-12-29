/* EACT1: eActivity: pages of text, calculations, pictures, stop lines and strips (an app's own work kept
   in the page), as .g4e files (g4e.c, docs/g4e.md).

   - The list: "eActivity" in blue, "New eActivity", the pages by title, then "My Files" (cudb.c: notes,
     sheets, tables, pictures and PDFs from a PC). A letter or TOOLS > Search looks through the titles.
   - The page: a line has a kind (g4e.h). NEXTTAB / PREVTAB: Text or Calculation. EXE: a new line, or
     works out this calculation and those after it down to the next Stop, or opens a strip or picture.
     A text line's letters are locked on; ALPHA goes to numbers and maths and back, VARIABLE to capitals,
     CATALOG is the character list. The page is saved on a pause, on leaving and at power-off (g4_save).
   - EACT4: a note line (G4_RICH): words with LaTeX, a table, a drawing, code: the Notes app's page a line at a time (cudb.c
     cudb_piece_, eact_note.c). EXE edits its text; OK, LEFT and RIGHT work a drawing or open a link.
   - A strip: the app itself, run on the strip's own data (vars.h vars_strip_begin); HOME comes back. */
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"
#include "vars.h"
#include "apps.h"
#include "catalog.h"
#include "calcpage.h"
#include "cudb.h"
#include "undo.h"
#include "g4e.h"
#include "gt.h"
#include "logos.h"
#include "eval.h"
#include "settings.h"
#include "cards.h"
#include "eact_live.h"
#include "eact_note.h"
#include "readtext.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_home_u0, img_home_sel;
void db_status(char const *text);           /* database.c: the status bar with text */
void settings_menu(void (*behind)(void));   /* calc.c / settings.c: Calculate's Settings */

#define BLUE    0x001f
#define GREY    0x8410
#define LIGHT   0xce79
#define TOP     23                          /* the first row under the status bar (frame) */
#define BOT     at_bottom(193)              /* the tab bar's first row */
#define TEXT_W  (FR_W - 14)                 /* a text line's room (the scrollbar and the memo mark after it) */

static int pxx(int x) { return FR_X + x; }
static int pxy(int y) { return FR_Y + y; }
/* a box, only its rows y0..y1 between the bars */
static void fill(int x0, int y0, int x1, int y1, uint16_t c)
{
    if(y0 < TOP) y0 = TOP;
    if(y1 > FR_H - 1) y1 = FR_H - 1;
    if(y0 <= y1) drect(pxx(x0), pxy(y0), pxx(x1), pxy(y1), c);
}
static void lit(int x0, int y0, int x1, int y1)
{
    fill(x0, y0, x1, y1, OS_BLACK);
    if(y0 < TOP) y0 = TOP;
    if(y1 > FR_H - 1) y1 = FR_H - 1;
    if(y0 <= y1) theme_sel_rect(pxx(x0), pxy(y0), pxx(x1), pxy(y1));
}
static void put(int x, int y, uint16_t c, char const *s) { if(y > 0 && y < FR_H) os_text(pxx(x), pxy(y), OSF_MENU, c, s); }
static void scrollbar(int n, int first, int vis, int y0, int h)
{
    if(n <= vis) return;
    int t = y0 + (int)((long)h * first / n), b = y0 + (int)((long)h * (first + vis) / n) - 1, x = LIST_SB_X;
    if(b - t < 7) { t = y0 + (int)((long)(h - 8) * first / (n - vis)); b = t + 7; }
    fill(x, t, x, b, OS_BLACK);
    fill(x - 1, t + 1, x - 1, b - 1, OS_BLACK);
    fill(x + 1, t + 1, x + 1, b - 1, OS_BLACK);
}

//--- Text with maths in it ----------------------------------------------------------------
/* A line of text is an expression: its characters are drawn in the menu font, a template (a fraction,
   a power...) in the maths font on the same line, wrapped at spaces. */

typedef struct { int16_t a, b, x, y, h, up; } trow_t;       /* items a..b-1 from x; y: from the line's top; up: of its maths */
#define TROWS 48
static trow_t tr[TROWS];
static int ntr;

static int code_text(int code, char *s)
{
    int n = 0;
    if(code > 0xFF) s[n++] = (char)(code >> 8);
    s[n++] = (char)code;
    s[n] = 0;
    return n;
}
static expr_t one_item(expr_t const *e, int i) { expr_t p = *e; p.it += i; p.n = 1; return p; }
static int style_row(int style) { return style == G4S_HEADING ? 24 : 20; }

static int item_w(expr_t const *e, int i, int style, int *up, int *down)
{
    if(e->it[i].kind == IT_CHAR) {
        char s[3];
        code_text(e->it[i].code, s);
        *up = *down = 0;
        return os_text_raw_width(OSF_MENU, s) + (style == G4S_HEADING && s[0] != ' ');
    }
    expr_t p = one_item(e, i);
    int w;
    m2_measure(&p, &w, up, down);
    return w + 2;
}

/* the rows of e, width px wide, in tr[]; the height of them all */
static int text_rows(expr_t const *e, int style, int width)
{
    int i = 0, y = 0, left = style == G4S_BULLET ? 18 : 4;
    ntr = 0;
    do {
        trow_t *r = &tr[ntr];
        int x = left, sp = -1, up = 0, down = 0, su = 0, sd = 0;
        r->a = (int16_t)i;
        for(; i < e->n; i++) {
            int u, d, w = item_w(e, i, style, &u, &d);
            if(x + w > width && i > r->a) {
                if(e->it[i].kind == IT_CHAR && e->it[i].code == ' ') { i++; }       /* (the space hangs over the end) */
                else if(sp > r->a && ntr < TROWS - 1) { i = sp; up = su; down = sd; }
                break;
            }
            if(u > up) up = u;
            if(d > down) down = d;
            x += w;
            if(e->it[i].kind == IT_CHAR && e->it[i].code == ' ') { sp = i + 1; su = up; sd = down; }
        }
        if(ntr == TROWS - 1) i = e->n;
        r->b = (int16_t)i;
        r->x = (int16_t)left;
        r->up = (int16_t)up;
        r->y = (int16_t)y;
        /* (text: 18 rows, 3 below the maths line's top) */
        r->h = (int16_t)(down ? up + (down > 21 ? down : 21) + 3 : style_row(style));
        y += r->h;
        ntr++;
    } while(i < e->n && ntr < TROWS);
    return y;
}

static int row_of(int pos)
{
    for(int r = 0; r < ntr - 1; r++) if(pos < tr[r].b) return r;
    return ntr - 1;
}
static int x_in(expr_t const *e, int style, trow_t const *r, int pos)
{
    int x = r->x, u, d;
    for(int i = r->a; i < pos && i < r->b; i++) x += item_w(e, i, style, &u, &d);
    return x;
}
/* the place in row r nearest to x */
static int pos_at(expr_t const *e, int style, trow_t const *r, int x)
{
    int at = r->x, u, d, last = r == &tr[ntr - 1] ? r->b : r->b - 1;
    for(int i = r->a; i < last; i++) {
        int w = item_w(e, i, style, &u, &d);
        if(x < at + w / 2 + 1) return i;
        at += w;
    }
    return last > r->a ? last : r->a;
}

static void bar_cursor(int x, int y, int h)
{
    m2_blink_mark(x, y, x + 1, y + h - 1);
    drect(pxx(x), pxy(y), pxx(x + 1), pxy(y + h - 1), OS_BLACK);
    m2_blink_drawn();
}

/* the rows laid out by text_rows, at x0, y, rows y0..y1 of the frame only. c: the cursor, in e or in one
   of its templates (NULL: none) */
static void text_draw(expr_t const *e, int style, uint16_t col, int x0, int y, int y0, int y1, cursor_t const *c)
{
    int sa = 0, sb = 0;
    if(m2_sel_e == e) { sa = m2_sel_a < m2_sel_b ? m2_sel_a : m2_sel_b; sb = m2_sel_a + m2_sel_b - sa; }
    m2_clip(y0, y1);
    if(style == G4S_BULLET && y + 7 >= y0 && y + 12 <= y1) fill(x0 + 7, y + 8, x0 + 11, y + 12, col);
    for(int k = 0; k < ntr; k++) {
        trow_t const *r = &tr[k];
        int ry = y + r->y, x = x0 + r->x, u, d;
        bool maths = r->h != style_row(style);
        if(ry > y1 || ry + r->h <= y0) continue;
        int L = ry + r->up + 1, ty = maths ? L + 3 : ry + (style == G4S_HEADING ? 3 : 1);
        for(int i = r->a; i < r->b; i++) {
            int w = item_w(e, i, style, &u, &d);
            if(e->it[i].kind == IT_CHAR) {
                char s[3];
                uint16_t fg = col;
                code_text(e->it[i].code, s);
                if(i >= sa && i < sb && ty >= y0) { drect(pxx(x), pxy(ty - 1), pxx(x + w - 1), pxy(ty + 17), OS_BLACK); fg = OS_WHITE; }
                /* (a row cut by the status bar is drawn whole: the bar goes over it) */
                if(ty > 0 && ty <= y1) {
                    os_text_raw(pxx(x), pxy(ty), OSF_MENU, fg, s);
                    if(style == G4S_HEADING) os_text_raw(pxx(x + 1), pxy(ty), OSF_MENU, fg, s);
                }
            }
            else {
                expr_t p = one_item(e, i);
                if(c || col == OS_BLACK) m2_draw(&p, x + 1, L, c);
                else m2_draw_color(&p, x + 1, L, col);
            }
            if(c && c->e == e && c->pos == i && !m2_sel_e) bar_cursor(x - 2, ty, 18);
            x += w;
        }
        if(c && c->e == e && c->pos == r->b && row_of(c->pos) == k && !m2_sel_e) bar_cursor(x - 2 > FR_W - 6 ? FR_W - 6 : x - 2, ty, 18);
    }
    m2_clip(0, DHEIGHT - 1);
}

//--- Typing text --------------------------------------------------------------------------

enum { MOD_NONE, MOD_SHIFT, MOD_ALPHA, MOD_ALOCK, MOD_ALOCK_SHIFT };    /* calc.c's */
enum { CASE_AUTO, CASE_UPPER, CASE_LOWER };
static int letter_case;                     /* VARIABLE: a capital at a sentence's start / capitals / small */
static char const *const case_text[3] = { "Abc", "ABC", "abc" };

static char key_letter(int k)
{
    static uint8_t const keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS,
        K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(int i = 0; i < 26; i++) if(keys[i] == k) return (char)('A' + i);
    return 0;
}

static bool sentence_start(expr_t const *e, int pos)
{
    int i = pos - 1, spaces = 0;
    while(i >= 0 && e->it[i].kind == IT_CHAR && e->it[i].code == ' ') i--, spaces++;
    if(i < 0) return true;
    int c = e->it[i].kind == IT_CHAR ? e->it[i].code : 0;
    return spaces && (c == '.' || c == '!' || c == '?');
}

/* what the maths keys typed into text, in the text's own characters: sin( as letters, the x key's x ... */
static void plain_letters(cursor_t *c)
{
    expr_t *e = c->e;
    if(e->parent) return;
    for(int i = 0; i < e->n; i++) {
        if(e->it[i].kind != IT_CHAR) continue;
        int k = e->it[i].code;
        if(k == 0x90) { e->it[i].code = 'x'; continue; }
        if(k == 0x87) { e->it[i].code = '-'; continue; }
        if(k == 0xE6F4) { e->it[i].code = 0xA9; continue; }
        char const *t = k == 0xE6F5 ? "10" : k >= 0xD000 && k != 0xE6F5 && (k < 0xE000 || k >= 0xF000) ? m2_token_text((uint16_t)k) : NULL;
        if(!t) continue;
        char s[40];
        snprintf(s, sizeof s, "%s", t);
        int was = e->n;
        cursor_t at = { e, i + 1 };
        m2_delete(&at);
        m2_insert_string(&at, s);
        if(c->pos > i) c->pos += e->n - was;
        i = at.pos - 1;
    }
}

/* the character list (CATALOG): the code picked, or 0 */
static int more_char(void (*behind)(void))
{
    static int page;
    char const *name, *text;
    return note_sign(behind, &page, &name, &text);
}

/* A key in a text line. false: not typed (UP at its first row ...). only: no templates (a title) */
static bool text_key(cursor_t *c, int k, bool only, void (*behind)(void))
{
    int mod = keypad_mod();
    if(c->e->parent && !(k & K_CLIPKEY)) return field_type(c, k, behind);
    if(k & K_CLIPKEY) return field_type(c, k, behind);
    if(k == K_ALPHA && mod != MOD_SHIFT) { keypad_mod_lock(mod != MOD_ALOCK && mod != MOD_ALOCK_SHIFT); return true; }
    if(k == K_VARIABLE && mod != MOD_SHIFT) { letter_case = (letter_case + 1) % 3; return true; }
    if(k == K_CATALOG) {
        int code = more_char(behind);
        if(code) { calc_undo_note(c, 3); m2_insert_char(c, (uint16_t)code); }
        return true;
    }
    char l = mod == MOD_ALOCK || mod == MOD_ALPHA ? key_letter(k) : 0;
    if(l) {
        if(letter_case == CASE_LOWER || (letter_case == CASE_AUTO && !sentence_start(c->e, c->pos))) l += 32;
        calc_undo_note(c, 1);
        m2_insert_char(c, (uint16_t)l);
        return true;
    }
    if(k == K_FORMAT || (only && (k == K_UP || k == K_DOWN))) return false;
    if(only && mod != MOD_ALOCK && mod != MOD_SHIFT && mod != MOD_ALOCK_SHIFT) {
        /* (these keys' templates have no place in a title) */
        if(k == K_FRAC || k == K_SQRT || k == K_POW || k == K_EXP || k == K_EXP10) return true;
        if(k == K_SQUARE) { m2_insert_char(c, 0xE5C2); return true; }
    }
    /* a fraction or a root takes in the number (or the one letter) before it, not the words */
    expr_t *e = c->e;
    int s = c->pos;
    bool stop = k == K_FRAC || ((k == K_SQRT || k == K_POW) && (mod == MOD_SHIFT || mod == MOD_ALOCK_SHIFT));
    if(stop) {
        calc_undo_note(c, 3);
        calc_undo_off(true);                /* (the bracket is not a step) */
        while(s > 0 && e->it[s - 1].kind == IT_CHAR && (e->it[s - 1].code == '.' || (e->it[s - 1].code >= '0' && e->it[s - 1].code <= '9'))) s--;
        if(s == c->pos && s > 0 && e->it[s - 1].kind == IT_CHAR && (e->it[s - 1].code | 32) >= 'a' && (e->it[s - 1].code | 32) <= 'z'
           && (s == 1 || e->it[s - 2].kind != IT_CHAR || e->it[s - 2].code == ' ')) s--;
        cursor_t at = { e, s };
        m2_insert_char(&at, '(');
        c->pos++;
    }
    bool r = keypad_type(c, k);
    calc_undo_off(false);
    if(stop && s < e->n && e->it[s].kind == IT_CHAR && e->it[s].code == '(') {
        m2_delete_range(e, s, s + 1);
        if(c->e == e && c->pos > s) c->pos--;
    }
    plain_letters(c);
    if(only) for(int i = c->e->n - 1; i >= 0; i--) if(c->e->it[i].kind != IT_CHAR) {
        m2_delete_range(c->e, i, i + 1);
        if(c->pos > i) c->pos--;
    }
    if(only && c->e->parent) return true;
    return r;
}

static void letters_icon(void)
{
    keypad_mod_icon(FR_X + 16, FR_Y);
}
/* at the status bar's right: what the letters will be */
static void case_icon(void)
{
    int m = keypad_mod();
    char const *t = m == MOD_NONE ? "123" : case_text[letter_case];
    os_text(pxx(at_right(376) - os_text_width(OSF_MENU, t)), pxy(3), OSF_MENU, OS_WHITE, t);
}

static void to_text(expr_t const *e, char *out)
{
    int n = 0;
    for(int i = 0; i < e->n; i++) if(e->it[i].kind == IT_CHAR) n += code_text(e->it[i].code, out + n);
    out[n] = 0;
}

/* The typing sheet: one thing to type: what it is in a bar at the top, the typing under it, the keys at the bottom of
   the screen. As high as what is typed (h rows; it grows downwards, then up); returns the typing's first row */
#define SHEET_X  ((FR_W - 340) / 2)
#define SHEET_IN (SHEET_X + 14)             /* what is typed: from here, */
#define SHEET_W  312                        /* this wide, */
#define SHEET_H  122                        /* and at most this high */
static int typing_sheet(char const *label, char const *right, void (*behind)(void), char const *const *keys, int h, bool *first)
{
    int const x0 = SHEET_X, x1 = x0 + 339, last = FR_H - 1, high = h + 42, y0 = 50 + high > 191 ? 191 - high : 50;
    popup_under(behind, first);
    popup_surface(pxx(x0) - OS_X, pxy(y0) - OS_Y, 340, high);
    card_fill(x0, y0, x1, y0 + high - 1, OS_BLACK, 0, last);
    card_fill(x0 + 2, y0 + 2, x1 - 2, y0 + high - 3, OS_WHITE, 0, last);
    card_frame(x0 + 6, y0 + 5, x1 - 6, y0 + 27, true, 0, last);
    os_text(pxx(x0 + 14), pxy(y0 + 8), OSF_MENU, OS_BLACK, label);
    if(right) os_text(pxx(x1 - 14 - os_text_width(OSF_MENU, right)), pxy(y0 + 8), OSF_MENU, OS_BLACK, right);
    card_hints(keys);
    return y0 + 34;
}

/* "Title:" and a text of up to max characters over what behind draws; false: BACK, or nothing typed (unless none) */
static bool ask_text(char const *label, char *s, int max, bool none, void (*behind)(void))
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return false;
    m2_insert_string(&(cursor_t){ e, 0 }, s);
    cursor_t c = { e, e->n };
    bool ok = false, first = true;
    int was = 0;
    static char const *const keys[] = { "EXE", "OK", "AC", "Clear", "BACK", "Cancel", NULL };
    int const mod = keypad_mod();
    key_wait_release();
    keypad_mod_lock(true);
    os_mod_own = true;
    while(1) {
        char s1[24];
        int m = keypad_mod();
        snprintf(s1, sizeof s1, "%s   %d/%d", m == MOD_NONE ? "123" : case_text[letter_case], e->n, max);
        int const h = text_rows(e, G4S_NORMAL, SHEET_W);
        if(h != was) first = true;
        was = h;
        int const y = typing_sheet(label, s1, behind, keys, h, &first);
        letters_icon();
        text_rows(e, G4S_NORMAL, SHEET_W);          /* (the page behind laid out its own) */
        text_draw(e, G4S_NORMAL, OS_BLACK, SHEET_IN - 4, y, 0, FR_H - 1, &c);
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_HOME) break;
        if((k == K_EXE || k == K_OK) && (e->n || none)) { ok = true; break; }
        if(k == K_AC) { m2_clear(e); c = (cursor_t){ e, 0 }; continue; }
        if(k == K_TOOLS || k == K_SETTINGS) continue;
        if(k == K_UP || k == K_DOWN) {
            int r = row_of(c.pos), q = r + (k == K_UP ? -1 : 1);
            if(q >= 0 && q < ntr) c.pos = pos_at(e, 0, &tr[q], x_in(e, 0, &tr[r], c.pos));
            continue;
        }
        text_key(&c, k, true, behind);
        if(e->n > max) { m2_delete_range(e, max, e->n); if(c.pos > max) c.pos = max; }
    }
    if(ok) to_text(e, s);
    m2_free(e);
    keypad_mod_lock(mod == MOD_ALOCK);
    os_mod_own = false;
    key_wait_release();
    return ok;
}

//--- The page -----------------------------------------------------------------------------

static g4page_t *pg;
static cursor_t cu;                         /* in a text or calculation line */
static int scroll, calc_x;                  /* px down the page; px a long calculation is moved left */
static g4line_t *clip_line;                 /* Copy Line / Cut Line */
static bool leave_home;
static int nest;                            /* 1: a page inside a strip (Notes) */
static bool save_failed;                    /* said once for a page */

#define CUR (pg->ln[pg->cur])
static bool typed_kind(int k) { return k == G4_TEXT || k == G4_CALC; }

typedef struct { char const *name; int8_t app; uint32_t what; os_next_t (*run)(void); } strip_t;
#define A(x) (1u << VA_APP_##x)
static strip_t const strips[] = {           /* (the number is in the files: new ones at the end) */
    { "Calculate", 0, VS_HIST | VS_MATS, calc_run },
    { "Graph&Table", 4, VS_FUNCS | A(EACT), gt_run },
    { "Equation", 1, A(EQ) | A(SOLVER), eq_run },
    { "Statistics", 3, VS_LISTS | A(STAT) | A(STATT) | A(STATV), stat_run },
    { "Distribution", 2, VS_LISTS | A(DIST), dist_run },
    { "Recursion", 6, A(RECUR), recur_run },
    { "Num Ineq", 5, A(NUMINEQ), numineq_run },
    { "Notes", -1, 0, NULL },
};
#define STRIPS ((int)(sizeof strips / sizeof *strips))
#define STRIP_NOTES 7
#define STRIP_H 48

static uint16_t line_colour(g4line_t const *l)
{
    return l->colour ? popup_colours[l->colour - 1] : l->style == G4S_HEADING ? BLUE : OS_BLACK;
}

static int calc_in_h(expr_t const *e, int *up)
{
    int w, u, d;
    m2_measure(e, &w, &u, &d);
    *up = u;
    return u + (d < 24 ? 24 : d) + 4;
}

//--- EACT4: note lines ---------------------------------------------------------------------
static bool covered;                        /* "Cover the Answers", for the page that is open */
static int inside;                          /* px down the line the cursor is on, when it is higher than the screen */
static cudb_piece_t *piece_of(g4line_t *l)
{
    if(!l->piece && (l->piece = cudb_piece_open((char const *)l->data, (int)l->len)) && covered) cudb_piece_cover(l->piece, true);
    return l->piece;
}
static int rich_h(g4line_t *l) { cudb_piece_t *p = piece_of(l); return p ? cudb_piece_high(p) : 24; }
static void rich_draw(g4line_t *l, int y, bool on)
{
    cudb_piece_t *p = piece_of(l);
    if(!p) { put(6, y + 3, GREY, "Not enough memory"); return; }
    int const end = y + cudb_piece_high(p) - 1;
    cudb_piece_draw(p, y, BOT - 1, on);
    if(on) fill(0, y, 2, end < BOT ? end : BOT - 1, BLUE);
}

static bool sheet_open;                     /* TOOLS is up: its keys are not letters */
static int strip_h(g4line_t const *l);
static int line_h(g4line_t *l)
{
    if(l->h) return l->h;
    int h = 24, up;
    switch(l->kind) {
    case G4_TEXT: h = text_rows(l->e, l->style, TEXT_W); break;
    case G4_CALC:
        h = calc_in_h(l->e, &up);
        if(l->res) h += calc_page_height(l->res) + 2;
        if(l->note[0]) h += 19;
        break;
    case G4_STOP: h = 20; break;
    case G4_STRIP: return strip_h(l);
    case G4_RICH: return rich_h(l);
    case G4_PICTURE: h = (int)(l->data[2] << 8 | l->data[3]) * l->size / 16 + 6; break;
    }
    return l->h = (int16_t)h;
}

static void picture_draw(g4line_t const *l, int s16, int x, int y, int y0, int y1)
{
    cudb_page_t p;
    char err[4];
    if(!cudb_page_head(l->data, l->len, &p, err, sizeof err)) return;
    p.data = l->data + 8;
    uint16_t *row = malloc(4 * p.w + 4);
    if(!row) return;
    uint16_t *next = row + p.w + 1;
    int w = p.w * s16 / 16, h = p.h * s16 / 16, last = -1;
    if(w > FR_W) w = FR_W;
    for(int r = 0; r < h; r++) {
        if(y + r < y0 || y + r > y1) continue;
        int py = r * 16 / s16;
        if(py != last) {
            cudb_row(&p, py, 0, p.w, row);
            row[p.w] = row[p.w - 1];
            if(s16 < 16) { cudb_row(&p, py + 1 < p.h ? py + 1 : py, 0, p.w, next); next[p.w] = next[p.w - 1]; }
        }
        last = py;
        uint16_t *d = gint_vram + DWIDTH * pxy(y + r) + pxx(x);
        if(s16 >= 16) for(int i = 0; i < w; i++) d[i] = row[i * 16 / s16];
        else for(int i = 0; i < w; i++) {
            /* made smaller: four pixels' mean, so thin lines and letters stay */
            int px = i * 16 / s16;
            uint32_t s = 0;
            uint16_t const q[4] = { row[px], row[px + 1], next[px], next[px + 1] };
            for(int k = 0; k < 4; k++) s += (q[k] & 0x07E0u) << 16 | (q[k] & 0xF81Fu);
            s = s >> 2 & 0x07E0F81Fu;
            d[i] = (uint16_t)(s >> 16 | s);
        }
    }
    if(y < y0) h -= y0 - y, y = y0;
    if(y + h - 1 > y1) h = y1 - y + 1;
    if(h > 0) theme_raw_rect(pxx(x), pxy(y), pxx(x + w - 1), pxy(y + h - 1));   /* (its own colours in every theme) */
    free(row);
}

//--- EACT3: what is in a strip, on its card ------------------------------------------------
/* The strip's app draws its graph, chart or table as it is now (eact_live.h) and the picture is kept while nothing
   it depends on changes: the strip's record, the letters A to Z, the angle and the theme. So "3->A" on the page moves
   a graph with A in it, and a page that only scrolls draws nothing again. */
static void window_pack(void)
{
    double const v[9] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl, gt_tstart, gt_tend, gt_tstep };
    vpack_t w;
    vp_begin(&w, 1);
    for(int i = 0; i < 9; i++) vp_d(&w, v[i]);
    vp_u8(&w, gt_tab);
    vp_end(&w, VA_APP_EACT);
}
static void window_set(double const *v, int tab)
{
    gt_xmin = v[0]; gt_xmax = v[1]; gt_xscl = v[2]; gt_ymin = v[3]; gt_ymax = v[4]; gt_yscl = v[5];
    gt_tstart = v[6]; gt_tend = v[7]; gt_tstep = v[8];
    gt_tab = tab;
    gt_tdirty = true;
    gt_graph_full = false;
}

static double const window_start[9] = { -6.3, 6.3, 1, -3.1, 3.1, 1, 1, 5, 1 };
/* the open strip's own window; false: it has none yet (one that shows its graphs) */
static bool window_get(void)
{
    double v[9];
    vread_t r;
    bool ok = vr_begin(&r, VA_APP_EACT, 1);
    for(int i = 0; i < 9 && ok; i++) v[i] = vr_d(&r);
    int tab = ok ? vr_u8(&r) : 0;
    ok = ok && vr_done(&r) && tab < 3 && v[0] < v[1] && v[3] < v[4];
    window_set(ok ? v : window_start, ok ? tab : 0);
    if(!ok) gt_live_fit();
    return ok;
}
typedef struct { double v[9]; int tab; } window_t;
static window_t window_own(void)
{
    return (window_t){ { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl, gt_tstart, gt_tend, gt_tstep }, gt_tab };
}

#define PEEKS  4                /* cards kept: a screen has 3 at most */
#define CARD_X0 4
#define CARD_X1 at_right(375)
#define PIC_X0 (CARD_X0 + 2)
#define PIC_W  (CARD_X1 - CARD_X0 - 3)
#define PIC_FROM 8              /* the picture's first column in the app */
#define TAB_H  (22 + 4 * 19)    /* a table: its heads and four rows */
typedef struct { uint32_t key, used; livecard_t *v; uint16_t *px; int16_t at, top; } peek_t;
static peek_t peeks[PEEKS];
static uint32_t peek_clock;
double gt_nice_scale(double v);

static void peek_free(peek_t *p)
{
    if(p->v) { m2_free(p->v->e); m2_free(p->v->res); }
    free(p->v);
    free(p->px);
    memset(p, 0, sizeof *p);
}
static void peeks_free(void) { for(int i = 0; i < PEEKS; i++) peek_free(&peeks[i]); }

static uint32_t mix_in(uint32_t h, void const *p, uint32_t n)
{
    for(uint8_t const *b = p; n; n--) h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t strip_key(g4line_t const *l)
{
    uint8_t const b[4] = { l->app, l->flags, (uint8_t)ev_angle, (uint8_t)theme_cur };
    uint32_t h = mix_in(mix_in(2166136261u, b, sizeof b), l->data, l->len);
    if(l->app == 1 || l->app == 5) for(int i = 0; i < 26; i++) h = mix_in(h, &ev_vars[i].d, sizeof ev_vars[i].d);
    return mix_in(h, &gt_set, sizeof gt_set) | 1;
}
static bool has_live(g4line_t const *l) { return l->app < STRIP_NOTES && l->app != 2 && l->app != 6; }
static peek_t *peek_of(g4line_t const *l)
{
    if(!has_live(l)) return NULL;
    uint32_t k = strip_key(l);
    for(int i = 0; i < PEEKS; i++) if(peeks[i].key == k) { peeks[i].used = ++peek_clock; return &peeks[i]; }
    return NULL;
}

/* the strip looked at with its app (VRAM is drawn over) */
static peek_t *peek_make(g4line_t const *l)
{
    static bool (*const look[STRIP_NOTES])(livecard_t *, int) = { calc_live, gt_live, NULL, stat_live, dist_live, recur_live, NULL };
    peek_t *p = &peeks[0];
    for(int i = 1; i < PEEKS; i++) if(peeks[i].used < p->used) p = &peeks[i];
    peek_free(p);
    p->v = calloc(1, sizeof *p->v);
    if(!p->v) return NULL;
    p->key = strip_key(l);
    p->used = ++peek_clock;
    p->at = -1;
    if(!l->len) { snprintf(p->v->why, sizeof p->v->why, "Empty"); return p; }
    window_t own = window_own();
    if(!vars_strip_look(strips[l->app].what, l->data, l->len)) { snprintf(p->v->why, sizeof p->v->why, "Memory ERROR"); return p; }
    int view = l->flags & 3;
    work_begin();                       /* V200STOP: AC stops this card, not the page (inside it no app leaves itself) */
    if(l->app == 1) {
        window_get();
        if(view == LV_AUTO && gt_tab == 2) view = LV_TABLE;     /* (the tab its app was left on) */
    }
    look[l->app](p->v, view);
    if(work_end()) {                    /* half a picture, or values not all there: none */
        m2_free(p->v->e);
        m2_free(p->v->res);
        memset(p->v, 0, sizeof *p->v);
        snprintf(p->v->why, sizeof p->v->why, "Break");
    }
    if(p->v->kind == LIVE_PICTURE) {
        p->px = malloc((size_t)PIC_W * p->v->h * 2);
        if(!p->px) { p->v->kind = LIVE_NONE; snprintf(p->v->why, sizeof p->v->why, "Memory ERROR"); }
        else for(int r = 0; r < p->v->h; r++)
            memcpy(p->px + PIC_W * r, gint_vram + DWIDTH * pxy(p->v->y0 + r) + pxx(PIC_FROM), PIC_W * 2);
    }
    vars_strip_end();
    if(l->app == 1) window_set(own.v, own.tab);
    return p;
}

/* CUR's strip changed on the page: how(l) between its own variables and its record */
static void strip_edit(g4line_t *l, void (*how)(int), int a)
{
    window_t own = window_own();
    if(!vars_strip_look(strips[l->app].what, l->data, l->len)) return;
    if(l->app == 1) window_get();
    how(a);
    if(l->app == 1) window_pack();
    uint32_t n;
    uint8_t *d = vars_strip_take(&n);
    vars_strip_end();
    if(l->app == 1) window_set(own.v, own.tab);
    if(!d) return;
    free(l->data);
    l->data = d;
    l->len = n;
    l->h = 0;
    pg->dirty = true;
}

static int strip_h(g4line_t const *l)
{
    peek_t const *p = (l->flags & 3) == LV_SMALL ? NULL : peek_of(l);
    if(!p || !p->v || p->v->kind == LIVE_NONE) return STRIP_H;
    return 24 + (p->v->kind == LIVE_PICTURE ? p->v->h : TAB_H) + 7;
}

#define AT(i, j) gint_vram[DWIDTH * pxy(j) + pxx(i)]
/* strip k's picture from HOME, 52 x 36 on bg, its rows y0..y1 of the screen */
static void strip_icon(int k, int x, int y, uint16_t bg, int y0, int y1)
{
    int const app = strips[k].app, r0 = y < y0 ? y0 - y : 0, r1 = y + 35 > y1 ? y1 - y : 35;
    if(r1 < r0) return;
    if(app >= 0) dsubimage(pxx(x), pxy(y + r0), &img_home_u0, 92 * app + 18, 5 + r0, 52, r1 - r0 + 1, DIMAGE_NONE);
    else {
        card_fill(x, y + r0, x + 51, y + r1, OS_WHITE, y0, y1);
        if(r0 <= 3 && r1 == 35) logo_draw(LOGO_EACT, pxx(x + 14), pxy(y + 3), false);
    }
    if(bg != OS_WHITE) for(int j = y + r0; j <= y + r1; j++) for(int i = x; i < x + 52; i++) if(AT(i, j) == OS_WHITE) AT(i, j) = bg;
}
/* ... 26 x 18, what is white in it left out: made at the frame's top left, whose own pixels come back */
static void strip_icon_half(int k, int x, int y)
{
    enum { W = 52, H = 36, SY = 24 };
    uint16_t *keep = malloc(W * H * sizeof *keep), small[H / 2][W / 2];
    if(!keep) return;
    for(int j = 0; j < H; j++) for(int i = 0; i < W; i++) keep[j * W + i] = AT(i, SY + j);
    strip_icon(k, 0, SY, OS_WHITE, 0, FR_H - 1);
    for(int j = 0; j < H / 2; j++) for(int i = 0; i < W / 2; i++) {
        uint32_t m = 0;
        for(int c = 0; c < 4; c++) { uint16_t q = AT(2 * i + (c & 1), SY + 2 * j + (c >> 1)); m += (q & 0x07E0u) << 16 | (q & 0xF81Fu); }
        m = m >> 2 & 0x07E0F81Fu;
        /* the pixel nearest to the four's mean: the picture's own colours, so the themes know them */
        int const mean = (uint16_t)(m >> 16 | m);
        int best = 1 << 30;
        for(int c = 0; c < 4; c++) {
            int const q = AT(2 * i + (c & 1), SY + 2 * j + (c >> 1));
            int const r = (q >> 11) - (mean >> 11), g = ((q >> 5 & 63) - (mean >> 5 & 63)) / 2, b = (q & 31) - (mean & 31), d = r * r + g * g + b * b;
            if(d < best) { best = d; small[j][i] = (uint16_t)q; }
        }
    }
    for(int j = 0; j < H; j++) for(int i = 0; i < W; i++) AT(i, SY + j) = keep[j * W + i];
    for(int j = 0; j < H / 2; j++) for(int i = 0; i < W / 2; i++) if(small[j][i] != OS_WHITE) AT(x + i, y + j) = small[j][i];
    free(keep);
}
#undef AT

/* the title's row and, in a small card, the row under it */
static void strip_small(g4line_t const *l, peek_t const *p, int y, bool on, bool open)
{
    strip_t const *s = l->app < STRIPS ? &strips[l->app] : NULL;
    livecard_t const *v = p ? p->v : NULL;
    int x = CARD_X0 + 10, end = CARD_X1 - 10;
    uint16_t const soft = on ? OS_BLACK : GREY;
    char t[100], f[80];
    f[0] = 0;
    if(v && v->e) {
        m2_to_label(v->e, t, sizeof t);
        snprintf(f, sizeof f, "%s", v->name);
        strncat(f, t, sizeof f - strlen(f) - 1);
        if(v->res) {
            m2_to_label(v->res, t, sizeof t);
            strncat(f, " = ", sizeof f - strlen(f) - 1);
            strncat(f, t, sizeof f - strlen(f) - 1);
        }
    }
    else if(v && v->text[0]) snprintf(f, sizeof f, "%s", v->text);
    if(!open) {
        /* the app's picture from HOME, its rows on the screen */
        int const ix = CARD_X1 - 76, iy = y + 5;
        if(s) strip_icon(l->app, ix, iy, on ? CARD_FILL : OS_WHITE, TOP, BOT - 1);
        if(y + 26 < BOT && y + 18 >= TOP) card_chevron(CARD_X1 - 16, y + 18, OS_BLACK, false);
        end = ix - 6;
        card_text(x, y + 4, end - x, OS_BLACK, true, l->title, TOP, BOT - 1);
        char const *u = !s ? "Needs a newer CG100+" : f[0] ? f : v && v->why[0] ? v->why : strcmp(l->title, s->name) ? s->name : "";
        if(!u[0]) u = l->len ? "EXE opens it" : "Empty: EXE opens it";
        if(f[0]) card_text(x, y + 23, end - x, on ? OS_BLACK : v->colour, false, u, TOP, BOT - 1);
        else card_text(x, y + 23, end - x, soft, false, TR(u), TOP, BOT - 1);
        return;
    }
    /* the place picked with LEFT and RIGHT is read out where the title was */
    if(on && v->kind == LIVE_PICTURE && p->at >= 0 && p->at < v->n) {
        char a[24], b[24];
        gt_cell_text(v->x[p->at], a, sizeof a);
        gt_cell_text(v->y[p->at], b, sizeof b);
        if(v->label) snprintf(t, sizeof t, "%s%s", v->label[p->at], v->yn);
        else snprintf(t, sizeof t, "%s%s %s", v->xn, a, v->yn);
        size_t n = strlen(t);
        snprintf(t + n, sizeof t - n, "%s%s", b, v->unit ? "%" : "");
    }
    else snprintf(t, sizeof t, "%s", l->title);
    int tx = card_text(x, y + 4, (end - x) * 3 / 5, OS_BLACK, true, t, TOP, BOT - 1);
    int w = os_text_raw_width(OSF_MENU, f), room = end - tx - 12;
    if(f[0]) card_text(w < room ? end - w : tx + 12, y + 4, room, v->colour && !on ? v->colour : soft, false, f, TOP, BOT - 1);
}

static void strip_table(peek_t *p, int y, bool on)
{
    livecard_t const *v = p->v;
    int const x0 = PIC_X0 + 6, x1 = CARD_X1 - 8, cw = (x1 - x0 - 8) / (v->ncol < 3 ? 3 : v->ncol);
    if(p->top > v->n - 4) p->top = (int16_t)(v->n - 4);
    if(p->top < 0) p->top = 0;
    for(int c = 0; c < v->ncol; c++) {
        int end = x0 + cw * (c + 1) - 10, w = os_text_raw_width(OSF_MENU, v->head[c]);
        card_text(end - w, y + 1, 0, v->ccol[c], true, v->head[c], TOP, BOT - 1);
        for(int r = 0; r < 4 && p->top + r < v->n; r++) {
            char const *t = v->cell[p->top + r][c];
            card_text(end - os_text_raw_width(OSF_MENU, t), y + 23 + 19 * r, 0, v->ccol[c], false, t, TOP, BOT - 1);
        }
        if(c) card_fill(x0 + cw * c + 1, y + 2, x0 + cw * c + 1, y + TAB_H - 1, LIGHT, TOP, BOT - 1);
    }
    card_fill(x0, y + 19, x0 + cw * v->ncol - 2, y + 19, OS_BLACK, TOP, BOT - 1);
    if(v->n > 4) {      /* how far down */
        int const h = TAB_H - 24, a = y + 22 + h * p->top / v->n, b = y + 22 + h * (p->top + 4) / v->n;
        card_fill(x1 - 2, a, x1, b < a + 6 ? a + 6 : b, on ? OS_BLACK : GREY, TOP, BOT - 1);
    }
}

static void strip_draw(g4line_t const *l, int y, bool on)
{
    peek_t *p = peek_of(l);
    bool const open = p && p->v && p->v->kind != LIVE_NONE && (l->flags & 3) != LV_SMALL;
    int const h = strip_h(l);
    card_frame(CARD_X0, y + 1, CARD_X1, y + h - 3, on, TOP, BOT - 1);
    strip_small(l, p, y, on, open);
    if(!open) return;
    int const py = y + 24, ph = h - 31;
    /* (the picture on the page's white, with the card's lower corners) */
    card_fill(PIC_X0, py, PIC_X0 + PIC_W - 1, py + ph - 1, OS_WHITE, TOP, BOT - 1);
    if(p->v->kind == LIVE_TABLE) { strip_table(p, py, on); return; }
    for(int r = 0; r < ph; r++) {
        int const sy = py + r;
        if(sy >= TOP && sy < BOT) memcpy(gint_vram + DWIDTH * pxy(sy) + pxx(PIC_X0), p->px + PIC_W * r, PIC_W * 2);
    }
    if(on) {                                /* (a curve cut there would touch the fill: themes) */
        card_fill(PIC_X0, py, PIC_X0 + PIC_W - 1, py, OS_BLACK, TOP, BOT - 1);
        card_fill(PIC_X0, py + ph - 1, PIC_X0 + PIC_W - 1, py + ph - 1, OS_BLACK, TOP, BOT - 1);
    }
    if(on && p->at >= 0 && p->at < p->v->n) {
        /* the place: a line down the picture and a ring on the curve */
        int const cx = p->v->px[p->at] - PIC_FROM + PIC_X0, cy = p->v->py[p->at] - p->v->y0 + py;
        for(int yy = py; yy < py + ph; yy += 3) card_fill(cx, yy, cx, yy, GREY, TOP, BOT - 1);
        for(int j = -5; j <= 5; j++) for(int i = -5; i <= 5; i++) {
            int d = i * i + j * j;
            if(d <= 28 && cy + j >= py && cy + j < py + ph) card_fill(cx + i, cy + j, cx + i, cy + j, d <= 8 ? OS_WHITE : 0xf81f, TOP, BOT - 1);
        }
    }
}

static void memo_mark(int x, int y)
{
    fill(x, y + 3, x + 7, y + 13, BLUE);
    for(int i = 0; i < 3; i++) fill(x + 2, y + 5 + 3 * i, x + 5, y + 5 + 3 * i, OS_WHITE);
}

static void line_draw(int i, int y)
{
    g4line_t *l = pg->ln[i];
    bool on = i == pg->cur;
    int up, h = line_h(l);
    switch(l->kind) {
    case G4_TEXT:
        text_rows(l->e, l->style, TEXT_W);
        text_draw(l->e, l->style, line_colour(l), 0, y, TOP, BOT - 1, on ? &cu : NULL);
        break;
    case G4_CALC: {
        int in = calc_in_h(l->e, &up), w, u, d;
        m2_measure(l->e, &w, &u, &d);
        if(on && w > at_right(376)) {
            /* a long one follows the cursor */
            m2_clip(0, -1);
            m2_cursor_off = true;
            m2_draw(l->e, 0, y + 2 + up, &cu);
            m2_cursor_off = false;
            int cx = m2_cursor_x;
            if(cx - calc_x > at_right(352)) calc_x = cx - at_right(352);
            if(cx - calc_x < 20) calc_x = cx > 20 ? cx - 20 : 0;
        }
        else if(on) calc_x = 0;
        m2_clip(TOP, BOT - 1);
        m2_clip_x(0, at_right(376));
        m2_draw(l->e, on ? 2 - calc_x : 2, y + 2 + up, on ? &cu : NULL);
        m2_clip_x(0, FR_W - 1);
        m2_clip(0, DHEIGHT - 1);
        y += in;
        if(l->res) {
            calc_page_draw(l->res, y, TOP, BOT - 1);
            y += calc_page_height(l->res) + 2;
        }
        if(l->note[0]) put(at_right(376) - os_text_width(OSF_MENU, l->note), y, l->res ? GREY : 0xf800, l->note);
        y -= in;
        break;
    }
    case G4_STOP: {
        int w = os_text_width(OSF_MENU, "Stop"), x = (at_right(378) - w) / 2;
        if(on) lit(0, y, at_right(378), y + 19);
        uint16_t c = on ? OS_WHITE : 0xf800;
        fill(6, y + 9, x - 8, y + 10, c);
        fill(x + w + 8, y + 9, at_right(372), y + 10, c);
        put(x, y + 1, c, "Stop");
        break;
    }
    case G4_PICTURE: {
        int w = (l->data[0] << 8 | l->data[1]) * l->size / 16;
        picture_draw(l, l->size, w < at_right(376) ? (at_right(378) - w) / 2 : 0, y + 3, TOP, BOT - 1);
        if(on) {
            int x0 = w < at_right(376) ? (at_right(378) - w) / 2 : 0, x1 = x0 + w - 1;
            if(x1 > at_right(378)) x1 = at_right(378);
            fill(x0 - 3 < 0 ? 0 : x0 - 3, y, x1 + 3, y + 1, BLUE);
            fill(x0 - 3 < 0 ? 0 : x0 - 3, y + h - 2, x1 + 3, y + h - 1, BLUE);
            fill(x0 - 3 < 0 ? 0 : x0 - 3, y, x0 - 2 < 0 ? 1 : x0 - 2, y + h - 1, BLUE);
            fill(x1 + 2, y, x1 + 3, y + h - 1, BLUE);
        }
        break;
    }
    case G4_STRIP: strip_draw(l, y, on); break;
    case G4_RICH: rich_draw(l, y, on); break;
    default:
        if(on) lit(0, y, at_right(378), y + 23);
        put(6, y + 3, on ? OS_WHITE : GREY, "Needs a newer CG100+");
    }
    if(l->memo) memo_mark(at_right(l->kind == G4_STRIP ? 350 : 370), l->kind == G4_STRIP ? y + 11 : y);
}

/* the rows the cursor's place takes, from the page's top */
static void cursor_span(int *y0, int *y1)
{
    int y = 0;
    for(int i = 0; i < pg->cur; i++) y += line_h(pg->ln[i]);
    g4line_t *l = CUR;
    int h = line_h(l);
    *y0 = y;
    *y1 = y + h;
    if(l->kind == G4_TEXT) {
        expr_t *e = cu.e;
        int pos = cu.pos;
        while(e->parent) { pos = e->parent_item; e = e->parent; }
        text_rows(l->e, l->style, TEXT_W);
        trow_t const *r = &tr[row_of(pos)];
        *y0 = y + r->y;
        *y1 = *y0 + r->h;
    }
    if(l->kind == G4_RICH && h > BOT - TOP) {
        if(inside > h - (BOT - TOP)) inside = h - (BOT - TOP);
        *y0 = y + inside;
        *y1 = *y0 + BOT - TOP;
    }
    if(l->kind == G4_CALC && h > BOT - TOP) { int up; *y1 = y + calc_in_h(l->e, &up); }
}

/* (not drect: a black box there would be taken for a lit row, theme.c) */
static void bar_box(int x0, int y0, int x1, int y1, uint16_t c)
{
    for(int y = y0; y <= y1; y++) for(int x = x0; x <= x1; x++) gint_vram[DWIDTH * pxy(y) + pxx(x)] = c;
}
static int page_scroll(void)
{
    int y0, y1, total = 0, view = BOT - TOP;
    cursor_span(&y0, &y1);
    for(int i = 0; i < pg->n; i++) total += line_h(pg->ln[i]);
    if(y1 - y0 > view) y1 = y0 + view;
    if(scroll > y0) scroll = y0;
    if(scroll < y1 - view) scroll = y1 - view;
    if(scroll > total - view) scroll = total - view;
    if(scroll < 0) scroll = 0;
    return total;
}
/* the strips on the screen looked at, before the page is drawn: a card is as tall as what it shows */
static int page_ready(void)
{
    int total = 0;
    for(int pass = 0; pass < 2 * PEEKS; pass++) {
        total = page_scroll();
        bool made = false;
        int y = TOP - scroll;
        for(int i = 0; i < pg->n && y < BOT && !made; i++) {
            g4line_t *l = pg->ln[i];
            int h = line_h(l);
            if(y + h > TOP && l->kind == G4_STRIP && has_live(l) && !peek_of(l)) made = peek_make(l) != NULL;
            y += h;
        }
        if(!made) break;
    }
    return total;
}

static void page_hints(g4line_t const *l)
{
    static char const *const text[] = { "TOOLS", "Add", "~", "Calculation", "FORMAT", "Style", NULL };
    static char const *const calc[] = { "EXE", "Work out", "TOOLS", "Add", "~", "Text", NULL };
    static char const *const stop[] = { "TOOLS", "Add", "DEL", "Delete", NULL };
    static char const *const pict[] = { "EXE", "Full screen", "<>", "Size", "TOOLS", "Add", NULL };
    static char const *const small[] = { "EXE", "Open", "TOOLS", "Add", "DEL", "Delete", NULL };
    static char const *const graph[] = { "EXE", "Open", "<>", "Trace", "~", "Table", "FORMAT", "y=", NULL };
    static char const *const table[] = { "EXE", "Open", "<>", "Scroll", "~", "Graph", "FORMAT", "y=", NULL };
    static char const *const chart[] = { "EXE", "Open", "<>", "Trace", "~", "Lists", "FORMAT", "Type", NULL };
    static char const *const lists[] = { "EXE", "Open", "<>", "Scroll", "~", "Chart", "FORMAT", "Type", NULL };
    static char const *const other[] = { "EXE", "Open", "<>", "Scroll", "TOOLS", "Add", NULL };
    static char const *const rich[] = { "EXE", "Edit", "FORMAT", "Style", "TOOLS", "Add", "DEL", "Delete", NULL };
    static char const *const works[] = { "EXE", "Edit", "OK", "Next", "<>", "Change", "TOOLS", "Add", NULL };
    static char const *const goes[] = { "EXE", "Edit", "OK", "Open", "TOOLS", "Add", "DEL", "Delete", NULL };
    static char const *const cover[] = { "OK", "Next answer", "TOOLS", "Show them", NULL };
    if(l->kind == G4_RICH) {
        int const at = l->piece ? cudb_piece_does(l->piece) : CP_NO;
        card_hints(covered ? cover : at == CP_LINK ? goes : at == CP_TAKEN ? works : rich);
        return;
    }
    peek_t const *p = l->kind == G4_STRIP ? peek_of(l) : NULL;
    int const kind = p && p->v && (l->flags & 3) != LV_SMALL ? p->v->kind : LIVE_NONE;
    card_hints(l->kind == G4_TEXT ? text : l->kind == G4_CALC ? calc : l->kind == G4_PICTURE ? pict : l->kind != G4_STRIP ? stop
        : kind == LIVE_NONE ? small : l->app == 1 ? (kind == LIVE_TABLE ? table : graph)
        : l->app == 3 ? (kind == LIVE_TABLE ? lists : chart) : kind == LIVE_TABLE ? other : small);
}

static void draw_page(void)
{
    int const total = page_ready(), view = BOT - TOP;
    os_clear();
    g4line_t *l = CUR;
    int y = TOP - scroll;
    for(int i = 0; i < pg->n && y < BOT; i++) {
        int h = line_h(pg->ln[i]);
        if(y + h > TOP) line_draw(i, y);
        y += h;
    }
    scrollbar(total, scroll, view, TOP + 1, view - 2);
    page_hints(l);
    char bar[sizeof pg->title + 4];
    snprintf(bar, sizeof bar, LANG_RAW("%s"), pg->title);      /* V200LANG */
    db_status(bar);
    bar_box(at_right(330), 0, FR_W - 1, 22, OS_BLACK);      /* (a long title stops before it) */
    if(l->kind == G4_TEXT && !sheet_open) case_icon();
    letters_icon();
    if(pg->n == 1 && l->kind == G4_TEXT && m2_empty(l->e) && !l->style) {
        put(10, 56, GREY, "Type a note, or press TOOLS to add");
        put(10, 76, GREY, "a strip (an app inside this page) or");
        put(10, 96, GREY, "a picture. NEXTTAB starts a calculation.");
    }
}

/* the cursor goes to line i, at its start or its end */
static void go(int i, bool end)
{
    int was = pg->n && pg->cur < pg->n ? CUR->kind : -1;
    pg->cur = i;
    calc_x = 0;
    inside = end ? 1 << 20 : 0;             /* (cursor_span makes it what there is) */
    g4line_t *l = CUR;
    cu.e = l->e;
    cu.pos = l->e && end ? l->e->n : 0;
    if(!typed_kind(l->kind)) keypad_mod_lock(false);
    else if(was != l->kind) keypad_mod_lock(l->kind == G4_TEXT);
}

static void changed(g4line_t *l) { l->h = 0; cudb_piece_close(l->piece); l->piece = NULL; pg->dirty = true; }

/* an answer goes with its calculation: an edited one has none until EXE */
static void drop_answer(g4line_t *l)
{
    if(l->res) m2_free(l->res);
    if(l->ans) calc_page_free(l->ans);
    l->res = NULL;
    l->ans = NULL;
    l->note[0] = 0;
    changed(l);
}

static void full(void) { popup_message("Page full", NULL, draw_page); }

/* line l (taken) goes in: in place of an empty line under the cursor, or after it */
static bool put_line(g4line_t *l)
{
    if(!l) { popup_message("Memory ERROR", NULL, draw_page); return false; }
    int at = pg->cur;
    if(typed_kind(CUR->kind) && m2_empty(CUR->e) && !CUR->memo) g4_line_free(g4_take(pg, at));
    else at++;
    if(!g4_insert(pg, at, l)) { full(); go(pg->cur < pg->n ? pg->cur : pg->n - 1, true); return false; }
    pg->cur = at;
    go(at, true);
    keypad_mod_lock(l->kind == G4_TEXT);
    return true;
}
static bool new_line(int at, int kind)
{
    if(!g4_insert(pg, at, g4_line(kind))) { full(); return false; }
    go(at, false);
    keypad_mod_lock(kind == G4_TEXT);
    return true;
}

static void delete_line(int at)
{
    g4_line_free(g4_take(pg, at));
    if(!pg->n) g4_insert(pg, 0, g4_line(G4_TEXT));
    go(at < pg->n ? at : pg->n - 1, at >= pg->n || at < pg->cur);
    keypad_mod_lock(CUR->kind == G4_TEXT);
}

/* CUR worked out, its answer kept in the line; false: an error (its text under the line) */
static bool work_out(g4line_t *l)
{
    int err = 0;
    drop_answer(l);
    if(m2_empty(l->e)) return true;
    l->ans = calc_page_eval(l->e, &err);
    if(!l->ans) { snprintf(l->note, sizeof l->note, "%s", ev_message(err)); return false; }
    l->res = m2_copy(calc_page_res(l->ans), NULL, 0);
    snprintf(l->note, sizeof l->note, "%s", calc_page_note(l->ans));
    return true;
}

/* EXE on a calculation: it and those after it, down to the next Stop */
static bool run_from(int i)
{
    for(; i < pg->n && pg->ln[i]->kind != G4_STOP; i++)
        if(pg->ln[i]->kind == G4_CALC && !work_out(pg->ln[i])) { go(i, true); return false; }
    return true;
}

/* the answer of a line loaded from a file is only what it looks like: worked out again for FORMAT, Working */
static calc_ans_t *answer(g4line_t *l)
{
    if(l->kind != G4_CALC || !l->res) return NULL;
    if(!l->ans) work_out(l);
    return l->ans;
}

//--- Saving -------------------------------------------------------------------------------

static void save(void)
{
    if(!pg || !pg->dirty) return;
    if(nest) return;                        /* (a Notes strip: the page it is in is saved, strip_idle) */
    int r = g4_save(pg);
    if(r != G4E_OK && !save_failed) {
        save_failed = true;
        uint16_t *keep = malloc((size_t)DWIDTH * DHEIGHT * 2);
        if(keep) memcpy(keep, gint_vram, (size_t)DWIDTH * DHEIGHT * 2);
        popup_message3("Not saved", r == G4E_FULL ? "Storage full. The last save" : "Page too big. The last save", "is kept.", NULL);
        if(keep) { memcpy(gint_vram, keep, (size_t)DWIDTH * DHEIGHT * 2); dupdate(); }
        free(keep);
    }
    if(r == G4E_OK) save_failed = false;
}

//--- Strips -------------------------------------------------------------------------------

static bool edit_page(void);
static g4line_t *open_strip;                /* the strip whose app is on the screen */
static g4page_t *open_page;                 /* ... and its page */
static bool nested_dirty;

/* the app's work as it is now, into the strip */
static void strip_keep(void)
{
    if(!open_strip) return;
    uint32_t n;
    uint8_t *d;
    if(open_strip->app == 1) window_pack();
    d = vars_strip_take(&n);
    if(!d) return;
    if(n != open_strip->len || memcmp(d, open_strip->data, n)) open_page->dirty = true;
    free(open_strip->data);
    open_strip->data = d;
    open_strip->len = n;
}
static void strip_idle(void)
{
    strip_keep();
    if(open_page->dirty) save();
}

static void notes_strip(g4line_t *l)
{
    if(nest) { popup_message("Already in a Notes strip", NULL, draw_page); return; }
    g4page_t in = { 0 }, *outer = pg;
    int s0 = scroll;
    bool const c0 = covered;
    if(l->len && g4_parse(l->data, l->len, &in) != G4E_OK && !in.n) { g4_page_free(&in); popup_message("Strip damaged", NULL, draw_page); return; }
    snprintf(in.title, sizeof in.title, "%s", l->title);
    if(!in.n) g4_insert(&in, 0, g4_line(G4_TEXT));
    in.dirty = false;
    open_strip = l;
    open_page = outer;
    pg = &in;
    nest = 1;
    nested_dirty = false;
    edit_page();
    leave_home = false;                     /* (HOME in a strip comes back to the page) */
    os_home_clear();
    nest = 0;
    if(nested_dirty || in.dirty) {
        uint32_t n;
        uint8_t *d = g4_build(&in, &n);
        if(d) { free(l->data); l->data = d; l->len = n; outer->dirty = true; }
    }
    g4_page_free(&in);
    open_strip = NULL;
    pg = outer;
    scroll = s0;
    covered = c0;
}

/* the pause save inside a Notes strip: the strip's page goes into the strip, the page it is in is saved */
static void page_idle(void)
{
    if(!pg) return;
    if(nest && pg->dirty) {
        uint32_t n;
        uint8_t *d = g4_build(pg, &n);
        if(!d) return;
        free(open_strip->data);
        open_strip->data = d;
        open_strip->len = n;
        nested_dirty = true;
        pg->dirty = false;
        open_page->dirty = true;
        g4page_t *in = pg;
        pg = open_page;
        nest = 0;
        save();
        nest = 1;
        pg = in;
    }
    else save();
}

static void strip_open(g4line_t *l)
{
    if(l->app >= STRIPS) { popup_message("Needs a newer CG100+", NULL, draw_page); return; }
    if(l->app == STRIP_NOTES) { notes_strip(l); return; }
    strip_t const *s = &strips[l->app];
    save();
    bool calc = l->app == 0, graph = l->app == 1;
    window_t const own = window_own();
    if(calc && !calc_strip_begin()) { popup_message("Memory ERROR", NULL, draw_page); return; }
    vars_app_leave();
    if(!vars_strip_begin(s->what, l->data, l->len, strip_idle)) {
        if(calc) calc_strip_end();
        popup_message("Memory ERROR", NULL, draw_page);
        vars_app_hook(page_idle);
        return;
    }
    open_strip = l;
    open_page = pg;
    char page_title[sizeof pg->title];
    snprintf(page_title, sizeof page_title, "%s", pg->title);
    if(calc) calc_strip_load();
    if(graph) window_get();
    undo_grid_reset();                      /* (Undo inside a strip is the strip's own) */
    os_mod_own = false;
    os_back_to = page_title;
    s->run();
    os_back_to = NULL;
    undo_grid_reset();
    os_home_clear();                        /* HOME in a strip comes back to the page, no further (keywait.c) */
    if(calc) vars_idle_now();                   /* (its history, as on a pause) */
    vars_app_leave();
    strip_keep();
    open_strip = NULL;
    vars_strip_end();
    if(calc) calc_strip_end();
    if(graph) window_set(own.v, own.tab);
    popup_whole_frame = false;
    os_mod_own = false;
    keypad_mod_lock(false);
    vars_app_hook(page_idle);
    save();
}

//--- Pictures -----------------------------------------------------------------------------

static void add_picture(void)
{
    /* the captures, then My Files' pictures */
    enum { MAX = 60 };
    char (*name)[2 * CUDB_TITLE + 1] = malloc(MAX * sizeof *name), (*path)[CUDB_PATH] = malloc(MAX * sizeof *path);
    popitem_t *it = calloc(MAX, sizeof *it);
    file_find_t *f = malloc(24 * sizeof *f);
    int n = 0;
    if(name && path && it && f) {
        int k = file_find("Capt\\*.bmp", f, 24);
        for(int i = 0; i < k; i++) if(!f[i].folder && strlen(f[i].name) <= 12) {
            snprintf(name[n], sizeof *name, "%s", f[i].name);
            char *dot = strchr(name[n], '.');
            if(dot) *dot = 0;
            snprintf(path[n++], sizeof *path, "Capt\\%s", f[i].name);
        }
        n += cudb_pictures(name + n, path + n, MAX - n);
        for(int i = 0; i < n; i++) it[i] = (popitem_t){ name[i], NULL, POP_RAW };
    }
    g4line_t *l = NULL;
    if(!n) popup_message3("No pictures yet.", "SHIFT \xA9" "10 saves one of", "any screen.", draw_page);
    else {
        int r = popup_list("Picture", it, n, 0, draw_page);
        l = r >= 0 ? g4_line(G4_PICTURE) : NULL;
        if(l) {
            char why[48];
            l->data = cudb_picture(path[r], &l->len, why, sizeof why);
            key_wait_release();             /* (AC stops a big one: nothing is added) */
            if(!l->data) { g4_line_free(l); l = NULL; if(why[0]) popup_message("Can't use this picture", why, draw_page); }
        }
    }
    free(name); free(path); free(it); free(f);
    if(!l) return;
    /* half size, or what fits */
    int w = l->data[0] << 8 | l->data[1], h = l->data[2] << 8 | l->data[3];
    l->size = 8;
    while(l->size > 1 && (w * l->size / 16 > 370 || h * l->size / 16 > 150)) l->size--;
    put_line(l);
}

static void show_picture(g4line_t const *l)
{
    int w = l->data[0] << 8 | l->data[1], h = l->data[2] << 8 | l->data[3];
    int s = w && h ? (FR_W * 16 / w < FR_H * 16 / h ? FR_W * 16 / w : FR_H * 16 / h) : 16;
    if(s < 1) s = 1;
    if(s > 64) s = 64;
    os_clear();
    picture_draw(l, s, (FR_W - w * s / 16) / 2, (FR_H - h * s / 16) / 2, 0, FR_H - 1);
    dupdate();
    int k = key_wait();
    if(k == K_HOME) leave_home = true;
    key_wait_release();
}

//--- EACT3: a card's own keys --------------------------------------------------------------

/* ticks 16 to 62 dots apart, as many as there were where that is so */
static void nice_ticks(void)
{
    double *const s[2] = { &gt_xscl, &gt_yscl };
    double const px[2] = { GW / (gt_xmax - gt_xmin), LIVE_H / (gt_ymax - gt_ymin) }, least[2] = { 24, 16 };
    for(int a = 0; a < 2; a++) {
        if(!(px[a] > 0)) continue;
        if(*s[a] <= 0) *s[a] = 1;
        for(int i = 0; i < 60 && *s[a] * px[a] < least[a]; i++) *s[a] = gt_nice_scale(*s[a] * 2.5);
        for(int i = 0; i < 60 && *s[a] * px[a] > 62; i++) *s[a] = gt_nice_scale(*s[a] / 2 * 1.0001);
    }
}
/* what stays where it is: the traced point, or the origin, or the middle */
static double zoom_x, zoom_y;
static bool zoom_at;
static void zoom_by(int in)
{
    double const f = in ? 0.5 : 2, w = gt_xmax - gt_xmin, h = gt_ymax - gt_ymin;
    if(w * f < 2e-6 || w * f > 2e8 || h * f < 2e-6 || h * f > 2e8) return;
    double x = zoom_at ? zoom_x : 0, y = zoom_at ? zoom_y : 0;
    if(!(x >= gt_xmin && x <= gt_xmax)) x = (gt_xmin + gt_xmax) / 2;
    if(!(y >= gt_ymin && y <= gt_ymax)) y = (gt_ymin + gt_ymax) / 2;
    gt_xmin = x - (x - gt_xmin) * f; gt_xmax = gt_xmin + w * f;
    gt_ymin = y - (y - gt_ymin) * f; gt_ymax = gt_ymin + h * f;
    nice_ticks();
}
static void fit_window(int a) { (void)a; gt_live_fit(); nice_ticks(); }
/* a formula typed on the typing sheet, all the keys of Calculate's line with it (CATALOG too) */
static bool ask_formula(char const *label, expr_t *e, void (*behind)(void))
{
    static char const *const keys[] = { "EXE", "OK", "AC", "Clear", "BACK", "Cancel", NULL };
    cursor_t c = { e, e->n };
    bool first = true, ok = false;
    int left = 0;
    key_wait_release();
    keypad_mod_lock(false);
    while(1) {
        int w, u, d;
        m2_measure(e, &w, &u, &d);
        /* room for a fraction from the start, so it stays as it is while most formulas are typed; a wide one follows
           the cursor, of one taller than the sheet its end shows (its top with the cursor at the start) */
        int const h = u + d, room = h < 50 ? 50 : h > SHEET_H ? SHEET_H : h;
        int const top = typing_sheet(label, NULL, behind, keys, room, &first);
        int const y = top + u + (h < room ? (room - h) / 2 : 0), down = h <= room || c.pos == 0 ? 0 : h - room;
        m2_clip(0, -1);
        m2_cursor_off = true;
        m2_draw(e, 0, 0, &c);
        m2_cursor_off = false;
        int const cx = m2_cursor_x;
        if(cx - left > SHEET_W - 12) left = cx - SHEET_W + 12;
        if(cx - left < 20) left = cx > 20 ? cx - 20 : 0;
        if(w <= SHEET_W - 4) left = 0;
        m2_clip(top, top + room - 1);
        m2_clip_x(SHEET_IN, SHEET_IN + SHEET_W - 1);
        m2_draw(e, SHEET_IN - left, y - down, &c);
        m2_clip_x(0, FR_W - 1);
        m2_clip(0, DHEIGHT - 1);
        dupdate();
        int const k = key_wait();
        if(k == K_EXE || k == K_OK) { ok = true; break; }
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c = (cursor_t){ e, 0 }; continue; }
        if(k == K_TOOLS || k == K_SETTINGS) continue;
        field_type(&c, k, behind);
        first = true;               /* (its menus were over the page) */
    }
    key_wait_release();
    return ok;
}

static expr_t *new_formula;
static void put_formula(int a) { (void)a; gt_live_put(new_formula); }
static void edit_formula(g4line_t *l)
{
    peek_t const *p = peek_of(l);
    expr_t *e = p && p->v && p->v->e && l->len ? m2_copy(p->v->e, NULL, 0) : m2_new(NULL, 0, false);
    char name[24];
    snprintf(name, sizeof name, "%s", p && p->v && p->v->name[0] ? p->v->name : "y1=");
    bool const first = !l->len;
    if(!e) return;
    os_mod_own = false;
    if(ask_formula(name, e, draw_page) && !m2_empty(e)) {
        new_formula = e;
        strip_edit(l, put_formula, 0);
        if(first) strip_edit(l, fit_window, 0);
    }
    os_mod_own = true;
    m2_free(e);
}
static void chart_type(int kind) { stat_live_type(kind); }
static int chart_was;
static void chart_now(int a) { (void)a; chart_was = stat_live_now(); }
static void pick_chart(g4line_t *l)
{
    popitem_t it[STAT_LIVE_KINDS] = { 0 };
    if(!l->len) { strip_open(l); return; }      /* (no data yet) */
    bool const d = pg->dirty;
    strip_edit(l, chart_now, 0);
    pg->dirty = d;
    for(int i = 0; i < STAT_LIVE_KINDS; i++) { it[i].label = stat_live_names[i]; it[i].flags = i == chart_was ? POP_CHECK : 0; }
    int r = popup_list("Chart", it, STAT_LIVE_KINDS, chart_was < 0 ? 0 : chart_was, draw_page);
    if(r < 0) return;
    strip_edit(l, chart_type, r);
    l->flags = (uint8_t)((l->flags & ~3) | LV_PICTURE);
}
static void set_view(g4line_t *l, int view)
{
    l->flags = (uint8_t)((l->flags & ~3) | view);
    pg->dirty = true;
}

/* true: the key was the card's */
static bool live_key(g4line_t *l, int k)
{
    if(k == K_FORMAT && l->app == 1) { edit_formula(l); return true; }
    if(k == K_FORMAT && l->app == 3) { pick_chart(l); return true; }
    peek_t *p = has_live(l) && (l->flags & 3) != LV_SMALL ? peek_of(l) : NULL;
    if(!p || !p->v || p->v->kind == LIVE_NONE) {
        if((k == K_NEXTTAB || k == K_PREVTAB) && l->len && (l->flags & 3) > LV_AUTO && (l->app == 1 || l->app == 3)) { set_view(l, LV_PICTURE); return true; }
        return false;
    }
    livecard_t const *v = p->v;
    if((k == K_NEXTTAB || k == K_PREVTAB) && (l->app == 1 || l->app == 3)) {
        set_view(l, v->kind == LIVE_TABLE ? LV_PICTURE : LV_TABLE);
        return true;
    }
    if(k == K_LEFT || k == K_RIGHT) {
        int const d = k == K_LEFT ? -1 : 1;
        if(v->kind == LIVE_TABLE) p->top = (int16_t)(p->top + d);
        else if(p->at < 0 && v->n) p->at = v->first;
        else if(v->n) p->at = (int16_t)((p->at + d + v->n) % v->n);
        return true;
    }
    if((k == K_PLUS || k == K_MINUS) && l->app == 1 && v->kind == LIVE_PICTURE) {
        zoom_at = p->at >= 0 && p->at < v->n;
        if(zoom_at) { zoom_x = v->x[p->at]; zoom_y = v->y[p->at]; }
        strip_edit(l, zoom_by, k == K_PLUS);
        return true;
    }
    if(k == K_BACK && p->at >= 0) { p->at = -1; return true; }
    return false;
}

//--- TOOLS --------------------------------------------------------------------------------

static void rich_new(int kind), rich_look(void), rich_fig(void), rich_edit(int at), contents(void), cover_page(bool on), step(int k);
static void rich_add(char const *b, int n, int at, bool edit);
static bool any_rich(void), any_head(void);

static bool sure(char const *q)
{
    static char const *const ok[2] = { "OK", "Cancel" };
    return popup_ask(q, ok, 2, draw_page) == 0;
}

static void ask_memo(void)
{
    char m[2 * G4E_MEMO + 1] = "";
    if(CUR->memo) snprintf(m, sizeof m, "%s", CUR->memo);
    if(ask_text("Memo", m, G4E_MEMO, true, draw_page)) {
        free(CUR->memo);
        CUR->memo = m[0] ? strdup(m) : NULL;
        pg->dirty = true;
    }
}

static void memo_list(void)
{
    int n = 0, sel = 0, at[G4E_LINES];
    popitem_t *m = calloc(pg->n, sizeof *m);
    for(int i = 0; m && i < pg->n; i++) if(pg->ln[i]->memo) { if(i <= pg->cur) sel = n; at[n] = i; m[n++] = (popitem_t){ pg->ln[i]->memo, NULL, POP_RAW }; }
    int r = n ? popup_list("Memo List", m, n, sel, draw_page) : -1;
    if(r >= 0) go(at[r], false);
    free(m);
}

static void add_strip(int app)
{
    g4line_t *l = g4_line(G4_STRIP);
    if(l) { l->app = (uint8_t)app; snprintf(l->title, sizeof l->title, "%s", strips[app].name); }
    if(put_line(l) && app == 1) edit_formula(CUR);      /* a graph asks for its y= at once */
}

static bool line_copy(void)
{
    g4line_t *c = g4_line_copy(CUR);
    if(!c) { popup_message("Memory ERROR", NULL, draw_page); return false; }
    g4_line_free(clip_line);
    clip_line = c;
    return true;
}
static void line_move(int by)
{
    int const at = pg->cur, to = at + by;
    if(to < 0 || to >= pg->n) return;
    g4line_t *l = pg->ln[at];
    pg->ln[at] = pg->ln[to];
    pg->ln[to] = l;
    pg->cur = to;
    pg->dirty = true;
}

static void look_menu(void)
{
    static char const *const styles[] = { "Normal", "Heading", "Bullet" };
    static char const *const cols[] = { "Automatic", "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red", "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow" };
    popitem_t it[8] = { { styles[0], NULL, 0 }, { styles[1], NULL, 0 }, { styles[2], NULL, 0 }, { "Color", NULL, POP_CHEVRON } };
    it[CUR->style].flags = POP_CHECK;
    int r = popup_list("Text Style", it, 4, CUR->style, draw_page);
    if(r >= 0 && r < 3) CUR->style = (uint8_t)r;
    if(r == 3) {
        for(int i = 0; i < 8; i++) it[i] = (popitem_t){ cols[i], NULL, i == CUR->colour ? POP_CHECK : 0 };
        r = popup_list("Color", it, 8, CUR->colour, draw_page);
        if(r < 0) return;
        CUR->colour = (uint8_t)r;
    }
    if(r >= 0) changed(CUR);
}

/* EACT3: TOOLS is one sheet: everything that can be added, this line's jobs, the page's; the next-tab key goes
   round them, and each choice has a number that takes it at once */
enum { T_TEXT = 1, T_CALC, T_PICTURE, T_STOP, T_STRIP, T_LOOK = 20, T_WORKING, T_FORMAT, T_OPEN, T_NAME, T_VIEW, T_SHOW, T_COPY, T_CUT, T_PASTE,
    T_DELETE, T_UP, T_DOWN, T_ABOVE, T_MEMO, T_RUN, T_TITLE, T_MEMOS, T_NOMEMOS, T_SETTINGS,
    T_NOTE, T_FORMULA, T_KIND, T_TABLE, T_FIG, T_CODE, T_EDIT, T_STYLE, T_CONTENTS, T_COVER };
#define TABS 4
#define CELLS 15
typedef struct { char const *text; uint8_t id; } cell_t;

static int sheet_cells(int tab, cell_t *c)
{
    int n = 0, memos = 0;
    int const kind = CUR->kind;
    #define ADD(what, name) (c[n].text = name, c[n++].id = what)
    if(tab == 0) {
        ADD(T_TEXT, "Text"); ADD(T_CALC, "Calculation"); ADD(T_PICTURE, "Picture"); ADD(T_STOP, "Stop");
        for(int i = 0; i < STRIPS - (nest > 0); i++) ADD(T_STRIP + i, strips[i].name);
    }
    if(tab == 1) {
        if(kind == G4_TEXT) ADD(T_LOOK, "Text Style");
        if(kind == G4_CALC && CUR->res) {
            if(calc_page_nwork(answer(CUR)) > 0) ADD(T_WORKING, "Show Working");
            ADD(T_FORMAT, "Exact / Decimal");
        }
        if(kind == G4_STRIP) {
            ADD(T_OPEN, "Open");
            ADD(T_NAME, "Rename");
            if(has_live(CUR)) ADD(T_VIEW, (CUR->flags & 3) == LV_SMALL ? "Large Card" : "Small Card");
        }
        if(kind == G4_PICTURE) ADD(T_SHOW, "Full Screen");
        ADD(T_COPY, "Copy"); ADD(T_CUT, "Cut");
        if(clip_line) ADD(T_PASTE, "Paste");
        ADD(T_DELETE, "Delete");
        if(pg->cur > 0) ADD(T_UP, "Move Up");
        if(pg->cur < pg->n - 1) ADD(T_DOWN, "Move Down");
        ADD(T_ABOVE, "Line Above");
        ADD(T_MEMO, "Memo");
    }
    if(tab == 2) {
        for(int i = 0; i < pg->n; i++) memos += pg->ln[i]->memo != NULL;
        ADD(T_RUN, "Calculate All");
        if(!nest) ADD(T_TITLE, "Page Title");
        if(memos) { ADD(T_MEMOS, "Memo List"); ADD(T_NOMEMOS, "Delete All Memos"); }
        ADD(T_SETTINGS, "Settings");
    }
    if(tab == 3) {                          /* EACT4 */
        ADD(T_NOTE, "Text with LaTeX"); ADD(T_FORMULA, "Formula"); ADD(T_KIND, "Note Line"); ADD(T_TABLE, "Table"); ADD(T_FIG, "Drawing"); ADD(T_CODE, "Code");
        if(kind == G4_RICH) ADD(T_EDIT, "Edit");
        if(kind == G4_RICH && note_kind((char const *)CUR->data, (int)CUR->len) >= 0) ADD(T_STYLE, "Kind of Line");
        if(any_head()) ADD(T_CONTENTS, "Contents");
        if(any_rich()) ADD(T_COVER, covered ? "Show Answers" : "Cover Answers");
    }
    #undef ADD
    return n;
}

/* Text, Calculation, Picture and Stop have no picture on HOME */
static void add_icon(int id, int x, int y, uint16_t ink)
{
    if(id >= T_STRIP) { strip_icon_half(id - T_STRIP, x, y); return; }
    if(id == T_TEXT) card_text(x + 3, y, 0, ink, true, "Aa", 0, FR_H - 1);
    if(id == T_CALC) card_text(x + (26 - os_text_raw_width(OSF_MENU, "2+3")) / 2, y, 0, ink, false, "2+3", 0, FR_H - 1);
    if(id == T_PICTURE) {
        card_fill(x + 1, y + 1, x + 25, y + 16, OS_BLACK, 0, FR_H - 1);
        card_fill(x + 2, y + 2, x + 24, y + 15, OS_WHITE, 0, FR_H - 1);
        for(int i = 0; i < 8; i++) card_fill(x + 5 + i, y + 14 - i, x + 21 - i, y + 14 - i, BLUE, 0, FR_H - 1);
        card_fill(x + 19, y + 4, x + 21, y + 6, popup_colours[6], 0, FR_H - 1);
    }
    if(id == T_STOP) {
        card_fill(x, y + 8, x + 25, y + 9, popup_colours[2], 0, FR_H - 1);
        card_fill(x + 8, y + 3, x + 17, y + 14, popup_colours[2], 0, FR_H - 1);
    }
}

static void sheet_draw(int tab, cell_t const *c, int n, int sel)
{
    static char const *const name[TABS] = { "Add", "Line", "Page", "Study" };
    static char const *const add[] = { "EXE", "Add", "~", "Line", "BACK", "Close", NULL };
    static char const *const line[] = { "EXE", "OK", "~", "Page", "BACK", "Close", NULL };
    static char const *const page[] = { "EXE", "OK", "~", "Study", "BACK", "Close", NULL };
    static char const *const study[] = { "EXE", "OK", "~", "Add", "BACK", "Close", NULL };
    int const x0 = (FR_W - 372) / 2, last = FR_H - 1;
    draw_page();
    popup_dim();
    popup_surface(pxx(x0) - OS_X, pxy(27) - OS_Y, 372, 164);
    card_fill(x0, 27, x0 + 371, 190, OS_BLACK, 0, last);
    card_fill(x0 + 2, 29, x0 + 369, 188, OS_WHITE, 0, last);
    for(int i = 0; i < TABS; i++) {
        int x = x0 + 5 + 91 * i, w = os_text_width(OSF_MENU, name[i]);
        card_frame(x, 31, x + 88, 51, i == tab, 0, last);
        os_text(pxx(x + (89 - w) / 2), pxy(33), OSF_MENU, i == tab ? OS_BLACK : GREY, name[i]);
    }
    for(int i = 0; i < n; i++) {
        bool const on = i == sel;
        uint16_t const bg = on ? CARD_FILL : OS_WHITE;
        if(!tab) {
            int x = x0 + 5 + i % 4 * 91, y = 54 + i / 4 * 45, w = os_text_width(OSF_SMALL, c[i].text);
            card_frame(x, y, x + 88, y + 42, on, 0, last);
            add_icon(c[i].id, x + 31, y + 5, on ? OS_BLACK : BLUE);
            card_number(x + 5, y + 5, i, OS_BLACK, bg, 0, last);
            os_text(pxx(x + (89 - w) / 2), pxy(y + 27), OSF_SMALL, OS_BLACK, c[i].text);
        }
        else {
            int x = x0 + 5 + i % 2 * 182, y = 54 + i / 2 * 27;
            card_frame(x, y, x + 179, y + 24, on, 0, last);
            int k = card_number(x + 7, y + 5, i, OS_BLACK, bg, 0, last);
            card_text(x + 10 + k, y + 4, 162 - k, OS_BLACK, false, TR(c[i].text), 0, last);
        }
    }
    card_hints(tab == 0 ? add : tab == 1 ? line : tab == 2 ? page : study);
}

/* the choice taken, 0: none */
static int sheet(void)
{
    static int8_t last_add;
    cell_t c[CELLS];
    int tab = 0, n = sheet_cells(0, c), sel = last_add < n ? last_add : 0, id = 0;
    keypad_mod_lock(false);
    sheet_open = true;
    key_wait_release();
    while(1) {
        sheet_draw(tab, c, n, sel);
        if(keypad_mod()) letters_icon();
        dupdate();
        int const k = key_wait(), step = tab ? 2 : 4, was = card_key(k, n);
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&cu, k); continue; }
        keypad_mod_clear();
        if(was >= 0) { sel = was; id = c[sel].id; break; }
        if(k == K_EXE || k == K_OK) { id = c[sel].id; break; }
        if(k == K_BACK || k == K_AC || k == K_TOOLS || k == K_HOME) break;
        if(k == K_LEFT) sel = (sel + n - 1) % n;
        if(k == K_RIGHT) sel = (sel + 1) % n;
        if(k == K_DOWN) sel = sel + step < n ? sel + step : sel / step < (n - 1) / step ? n - 1 : sel % step;
        if(k == K_UP) {
            if(sel >= step) sel -= step;
            else { sel += (n - 1) / step * step; if(sel >= n) sel -= step; }
        }
        if(k == K_NEXTTAB || k == K_PREVTAB) { tab = (tab + (k == K_NEXTTAB ? 1 : TABS - 1)) % TABS; n = sheet_cells(tab, c); sel = 0; }
    }
    sheet_open = false;
    if(id && !tab) last_add = (int8_t)sel;
    keypad_mod_clear();
    keypad_mod_lock(CUR->kind == G4_TEXT);
    key_wait_release();
    return id;
}

static void tools(void)
{
    int const id = sheet(), at = pg->cur;
    if(id >= T_STRIP && id < T_STRIP + STRIPS) { add_strip(id - T_STRIP); return; }
    switch(id) {
    case T_TEXT: put_line(g4_line(G4_TEXT)); break;
    case T_CALC: put_line(g4_line(G4_CALC)); break;
    case T_PICTURE: add_picture(); break;
    case T_STOP: put_line(g4_line(G4_STOP)); break;
    case T_LOOK: look_menu(); break;
    case T_WORKING: calc_page_working(CUR->ans); break;
    case T_FORMAT: if(answer(CUR)) { calc_page_format(CUR->ans); m2_free(CUR->res); CUR->res = m2_copy(calc_page_res(CUR->ans), NULL, 0); changed(CUR); } break;
    case T_OPEN: strip_open(CUR); break;
    case T_NAME: if(ask_text("Strip Title", CUR->title, G4E_STITLE, false, draw_page)) pg->dirty = true; break;
    case T_VIEW: set_view(CUR, (CUR->flags & 3) == LV_SMALL ? LV_AUTO : LV_SMALL); break;
    case T_SHOW: show_picture(CUR); break;
    case T_COPY: line_copy(); break;
    case T_CUT: if(line_copy()) delete_line(at); break;
    case T_PASTE: if(clip_line) put_line(g4_line_copy(clip_line)); break;
    case T_DELETE: if(typed_kind(CUR->kind) || sure("Delete?")) delete_line(at); break;
    case T_UP: line_move(-1); break;
    case T_DOWN: line_move(1); break;
    case T_ABOVE: new_line(at, CUR->kind == G4_CALC ? G4_CALC : G4_TEXT); break;
    case T_MEMO: ask_memo(); break;
    case T_RUN:
        for(int i = 0; i < pg->n; i++) if(pg->ln[i]->kind == G4_CALC && !work_out(pg->ln[i])) { go(i, true); break; }
        break;
    case T_TITLE: if(ask_text("Page Title", pg->title, G4E_TITLE, false, draw_page)) pg->dirty = true; break;
    case T_MEMOS: memo_list(); break;
    case T_NOMEMOS: if(sure("Delete all memos?")) for(int i = 0; i < pg->n; i++) { free(pg->ln[i]->memo); pg->ln[i]->memo = NULL; pg->dirty = true; } break;
    case T_SETTINGS: settings_menu(draw_page); break;
    case T_NOTE: rich_new(NL_TEXT); break;
    case T_FORMULA: rich_new(NL_FORMULA); break;
    case T_KIND: rich_new(-1); break;
    case T_TABLE: rich_add(NOTE_TABLE, sizeof NOTE_TABLE - 1, 2, true); break;
    case T_FIG: rich_fig(); break;
    case T_CODE: rich_add(NOTE_CODE, sizeof NOTE_CODE - 1, 8, true); break;
    case T_EDIT: rich_edit(0); break;
    case T_STYLE: rich_look(); break;
    case T_CONTENTS: contents(); break;
    case T_COVER: cover_page(!covered); break;
    }
}

//--- EACT4: a note line's own jobs --------------------------------------------------------------

static bool rich_set(g4line_t *l, char const *b, int n)
{
    uint8_t *d = n ? malloc((size_t)n) : NULL;
    if(n && !d) return false;
    if(n) memcpy(d, b, (size_t)n);
    free(l->data);
    l->data = d;
    l->len = (uint32_t)n;
    changed(l);
    return true;
}
/* (textedit.c, on a pause: the line has the text as it is, the page is saved) */
static g4line_t *editing;
static void rich_keep(char const *b, int n) { if(rich_set(editing, b, n)) page_idle(); }

/* CUR's text in the editor; more than one line of it afterwards: a line of the page each */
static void rich_edit(int at)
{
    g4line_t *l = CUR;
    int n = (int)l->len;
    char *b = malloc((size_t)n + 1);
    if(!b) { popup_message("Memory ERROR", NULL, draw_page); return; }
    memcpy(b, l->data ? (void *)l->data : "", (size_t)n);
    b[n] = 0;
    int const kind = note_kind(b, n);
    editing = l;
    ted_more = note_more(b, n);
    keypad_mod_lock(false);
    os_mod_own = false;
    if(ted_part(TR(kind >= NL_FORMULA && kind <= NL_LEARN ? "LaTeX" : kind >= 0 ? "Text and LaTeX" : *b == '|' ? "Table" : b[3] == 'c' ? "Code" : "Drawing"), &b, &n, at, rich_keep)) leave_home = true;
    ted_more = NULL;
    os_mod_own = true;
    vars_app_hook(page_idle);
    while(n && b[n - 1] == '\n') n--;
    if((uint32_t)n != l->len || memcmp(b, l->data, (size_t)n)) {
        int i = note_split(b, n), to = pg->cur;
        bool ok = rich_set(l, b, i);
        while(ok && i < n) {
            int const k = note_split(b + i + 1, n - i - 1);
            if(!(ok = g4_insert(pg, to + 1, g4_rich(b + i + 1, k)))) break;
            to++;
            i += k + 1;
        }
        if(!ok) {                           /* (what didn't fit stays in the last line: nothing typed is lost) */
            rich_set(pg->ln[to], b + i - (int)pg->ln[to]->len, n - i + (int)pg->ln[to]->len);
            full();
        }
        go(to, false);
    }
    if(!leave_home) note_look(b, n, NULL);
    free(b);
}
static void rich_add(char const *b, int n, int at, bool edit)
{
    if(put_line(g4_rich(b, n)) && edit) rich_edit(at);
}
static int pick_kind(int now, int n)
{
    popitem_t it[NL_KINDS];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ note_kinds[i], NULL, i == now ? POP_CHECK : 0 };
    return popup_list("Note Line", it, n, now < 0 ? 0 : now, draw_page);
}
/* the number a numbered line gets: one more than the line before it has */
static int next_number(int i)
{
    g4line_t const *l = i >= 0 ? pg->ln[i] : NULL;
    return l && l->kind == G4_RICH && l->len && note_kind((char const *)l->data, (int)l->len) == NL_NUMBER ? atoi((char const *)l->data) + 1 : 1;
}
static void rich_new(int kind)
{
    static int last = NL_POINT;
    int at, n;
    if(kind < 0 && (kind = pick_kind(last, NL_KINDS)) < 0) return;
    last = kind;
    char const *t = note_new(kind, &at);
    char num[16];
    if(kind == NL_NUMBER) { snprintf(num, sizeof num, "%d. ", next_number(pg->cur) < 100 ? next_number(pg->cur) : 1); t = num; at = (int)strlen(t); }
    n = (int)strlen(t);
    rich_add(t, n, at, kind != NL_RULE && kind != NL_GAP);
}
static void rich_look(void)
{
    g4line_t *l = CUR;
    int const kind = note_kind((char const *)l->data, (int)l->len);
    if(kind < 0 || kind >= NL_DEF) { rich_edit(0); return; }
    int const to = pick_kind(kind, NL_DEF);
    if(to < 0 || to == kind) return;
    int n;
    char *b = note_as((char const *)l->data, (int)l->len, to, next_number(pg->cur - 1), &n);
    if(b) rich_set(l, b, n);
    free(b);
}
static void rich_fig(void)
{
    static int last;
    popitem_t it[16];
    int const n = note_nfigs();
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ note_figs[i], NULL, 0 };
    int const r = popup_list("Drawing", it, n, last, draw_page);
    if(r < 0) return;
    last = r;
    char const *t = note_fig(r);
    rich_add(t, (int)strlen(t), r ? 0 : 11, r == 0);        /* (one to start from is looked at first) */
}
static bool any_rich(void) { for(int i = 0; i < pg->n; i++) if(pg->ln[i]->kind == G4_RICH) return true; return false; }
static void cover_page(bool on)
{
    covered = on;
    for(int i = 0; i < pg->n; i++) if(pg->ln[i]->piece) cudb_piece_cover(pg->ln[i]->piece, on);
}
/* OK with the answers covered: the next one, from this line on */
static bool uncover(void)
{
    for(int k = 0; covered && k < pg->n; k++) {
        int const i = (pg->cur + k) % pg->n;
        if(pg->ln[i]->kind != G4_RICH || !piece_of(pg->ln[i]) || !cudb_piece_show(pg->ln[i]->piece)) continue;
        if(i != pg->cur) go(i, false);
        return true;
    }
    if(!covered) return false;
    cover_page(false);                      /* (they are all out) */
    return true;
}
static bool is_head(g4line_t const *l)
{
    return l->kind == G4_TEXT ? l->style == G4S_HEADING : l->kind == G4_RICH && l->len > 2 && l->data[0] == '#' && (l->data[1] == ' ' || (l->data[1] == '#' && l->data[2] == ' '));
}
static void head_text(g4line_t const *l, char *t, int size)
{
    if(l->kind == G4_TEXT) {
        char *b = malloc((size_t)(2 * l->e->n + 1));
        t[0] = 0;
        if(b) { to_text(l->e, b); while((int)strlen(b) >= size) cudb_chop(b); strcpy(t, b); }
        free(b);
    }
    else { int const k = l->data[1] == '#' ? 3 : 2; cudb_text((char const *)l->data + k, (int)l->len - k, t, size); }
}
static bool any_head(void) { for(int i = 0; i < pg->n; i++) if(is_head(pg->ln[i])) return true; return false; }
static void contents(void)
{
    enum { MAX = 60 };
    char (*t)[44] = malloc(MAX * sizeof *t);
    popitem_t *it = calloc(MAX, sizeof *it);
    int at[MAX], n = 0, now = 0;
    for(int i = 0; t && it && i < pg->n && n < MAX; i++) if(is_head(pg->ln[i])) {
        head_text(pg->ln[i], t[n], sizeof *t);
        if(i <= pg->cur) now = n;
        at[n] = i;
        it[n] = (popitem_t){ t[n], NULL, POP_RAW };
        n++;
    }
    int const r = n ? popup_list("Contents", it, n, now, draw_page) : -1;
    if(r >= 0) { go(at[r], false); scroll = 1 << 20; }      /* (at the top of the screen, if the page is long enough) */
    free(t);
    free(it);
}

/* A link: "page:NAME#Heading" another page, and BACK comes back (open_page_file); the rest as in a note */
#define TRAIL 8
static struct { char name[G4E_NAME + 1]; int16_t line; } trail[TRAIL];
static int ntrail;
static char go_page[G4E_NAME + 1], go_head[44];
static void go_heading(char const *w)
{
    for(int i = 0; w[0] && i < pg->n; i++) if(is_head(pg->ln[i])) {
        char t[44];
        head_text(pg->ln[i], t, sizeof t);
        if(!strcmp(t, w)) { go(i, false); scroll = 1 << 20; return; }
    }
}
static bool follow(char const *link)        /* true: the page is left for another */
{
    if(!strncmp(link, "page:", 5)) {
        char const *const h = strchr(link + 5, '#');
        int k = 0;
        char path[G4E_PATH], name[G4E_NAME + 1];
        for(char const *p = link + 5; *p && p != h && k < G4E_NAME; p++) name[k++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
        name[k] = 0;
        go_head[0] = 0;
        if(h) cudb_text(h + 1, (int)strlen(h + 1), go_head, sizeof go_head);
        if(!k || !strcmp(name, pg->name)) { go_heading(go_head); return false; }
        g4_path(path, name, "G4E");
        if(nest || strpbrk(name, "\\/.*?:") || file_size(path) < 0) { popup_message("There is no page", name, draw_page); return false; }
        strcpy(go_page, name);
        return true;
    }
    if(strncmp(link, "form:", 5) && strncmp(link, "solve:", 6) && strncmp(link, "search:", 7)) { popup_message("Can't open this", NULL, draw_page); return false; }
    save();
    vars_app_leave();
    os_mod_own = false;
    keypad_mod_lock(false);
    char title[sizeof pg->title];
    snprintf(title, sizeof title, "%s", pg->title);
    os_back_to = title;
    catalog_open_link(link);
    os_back_to = NULL;
    os_home_clear();                        /* (HOME comes back to the page, as from a strip) */
    vars_app_leave();
    vars_app_hook(page_idle);
    os_mod_own = true;
    return false;
}
/* a key on a note line; false: the page is left */
static bool rich_key(g4line_t *l, int k)
{
    char link[CUDB_LINK];
    if(k == K_EXE) { rich_edit(0); return true; }
    if(k == K_OK && uncover()) return true;
    if(k == K_FORMAT) { rich_look(); return true; }
    if(k == K_DEL) { if(!l->len || sure("Delete?")) delete_line(pg->cur); return true; }
    if(!piece_of(l)) return true;
    int const got = cudb_piece_key(l->piece, k, link);
    if(got == CP_LINK) return !follow(link);
    if(got == CP_TAKEN) return true;
    if(k == K_OK) rich_edit(0);
    else if(rt_key(k)) return true;         /* (every line is laid out again when it is drawn) */
    else if(k == K_LEFT || k == K_RIGHT) step(k == K_LEFT ? K_UP : K_DOWN);
    return true;
}
/* the next key; until it comes the drawing the cursor is on moves */
static int page_wait(void)
{
    g4line_t *l = CUR;
    int y = TOP - scroll;
    uint32_t last = cg_ms();
    if(l->kind == G4_RICH && l->piece) while(cudb_piece_ms(l->piece)) {
        if(y == TOP - scroll) for(int i = 0; i < pg->cur; i++) y += line_h(pg->ln[i]);
        int const due = (int)(last + (uint32_t)cudb_piece_ms(l->piece) - cg_ms());
        int const k = key_wait_timeout(due > 1 ? due : 1);
        if(k >= 0) return k;
        uint32_t const now = cg_ms();
        int const end = y + cudb_piece_high(l->piece) - 1;
        cudb_piece_tick(l->piece, (int)(now - last), y, BOT - 1);
        last = now;
        os_update_rows(pxy(y < TOP ? TOP : y), pxy(end < BOT ? end : BOT - 1), pxx(4), pxx(FR_W - 8));
    }
    return key_wait();
}

//--- Keys of a page -----------------------------------------------------------------------

/* changes when a line's items do */
static uint32_t sum_of(expr_t const *e)
{
    uint32_t h = (uint32_t)e->n + 7;
    for(int i = 0; i < e->n; i++) {
        item_t const *it = &e->it[i];
        h = h * 31 + it->code * 16u + it->kind;
        expr_t const *const s[4] = { it->a, it->b, it->c, it->d };
        for(int k = 0; k < 4; k++) if(s[k]) h = h * 33 + sum_of(s[k]);
    }
    return h;
}

/* NEXTTAB, PREVTAB: text <-> calculation, what is typed stays */
static void swap_kind(int kind)
{
    g4line_t *l = CUR;
    if(!typed_kind(l->kind)) { put_line(g4_line(kind)); return; }
    if(l->kind == kind) return;
    while(cu.e->parent) { cu.pos = cu.e->parent_item + 1; cu.e = cu.e->parent; }
    drop_answer(l);
    l->kind = (uint8_t)kind;
    l->style = G4S_NORMAL;
    if(kind == G4_TEXT) plain_letters(&cu);
    keypad_mod_lock(kind == G4_TEXT);
}

static void text_exe(void)
{
    g4line_t *l = CUR;
    if(cu.e->parent) {                      /* out of the template first */
        while(cu.e->parent) { cu.pos = cu.e->parent_item + 1; cu.e = cu.e->parent; }
        return;
    }
    if(l->style == G4S_BULLET && m2_empty(l->e)) { l->style = G4S_NORMAL; changed(l); return; }     /* the list ends */
    g4line_t *nl = g4_line(G4_TEXT);
    if(!nl) return;
    if(l->style == G4S_BULLET || cu.pos < l->e->n) { nl->style = l->style; nl->colour = l->colour; }
    if(cu.pos < l->e->n) {
        expr_t *rest = m2_copy_range(l->e, cu.pos, l->e->n);
        if(!rest) { g4_line_free(nl); return; }
        m2_free(nl->e);
        nl->e = rest;
    }
    int cut = cu.pos;
    if(!g4_insert(pg, pg->cur + 1, nl)) { full(); return; }
    m2_delete_range(l->e, cut, l->e->n);
    changed(l);
    go(pg->cur + 1, false);
}

/* DEL at a line's start: joined to the text before it, or an empty line goes */
static void del_start(void)
{
    g4line_t *l = CUR;
    int at = pg->cur;
    if(l->kind == G4_TEXT && l->style) { l->style = G4S_NORMAL; changed(l); return; }
    if(!at) {
        if(m2_empty(l->e) && pg->n > 1) { delete_line(0); return; }
        return;
    }
    g4line_t *p = pg->ln[at - 1];
    if(m2_empty(l->e)) { g4_line_free(g4_take(pg, at)); go(at - 1, true); keypad_mod_lock(CUR->kind == G4_TEXT); return; }
    if(l->kind == G4_TEXT && p->kind == G4_TEXT && p->e->n + l->e->n <= G4E_ITEMS) {
        int n = p->e->n;
        m2_insert_expr(&(cursor_t){ p->e, n }, l->e);
        if(!p->memo) { p->memo = l->memo; l->memo = NULL; }
        g4_line_free(g4_take(pg, at));
        go(at - 1, false);
        cu.pos = n;
        changed(CUR);
    }
}

static bool shifted(void) { int m = keypad_mod(); return m == MOD_SHIFT || m == MOD_ALOCK_SHIFT; }

/* UP, DOWN past the line's own rows */
static void step(int k)
{
    int to = pg->cur + (k == K_UP ? -1 : 1);
    if(to < 0 || to >= pg->n) {
        /* past a strip or a picture at the page's end: a text line to go on with */
        if(!typed_kind(CUR->kind)) new_line(to < 0 ? 0 : pg->n, G4_TEXT);
        return;
    }
    int x = -1;
    if(CUR->kind == G4_TEXT && !cu.e->parent) { text_rows(CUR->e, CUR->style, TEXT_W); x = x_in(CUR->e, CUR->style, &tr[row_of(cu.pos)], cu.pos); }
    go(to, k == K_UP);
    if(CUR->kind == G4_TEXT) {
        text_rows(CUR->e, CUR->style, TEXT_W);
        cu.pos = pos_at(CUR->e, CUR->style, &tr[k == K_UP ? ntr - 1 : 0], x < 0 ? 0 : x);
    }
}

/* false: leave the page */
static bool page_key(int k)
{
    g4line_t *l = CUR;
    int kind = l->kind, plain = k & ~K_CLIPKEY;
    bool ed = typed_kind(kind), sh = shifted();
    if(k & K_CLIPKEY) goto typing;
    switch(k) {
    case K_HOME: leave_home = true; return false;
    case K_BACK: return kind == G4_STRIP && live_key(l, k);     /* (a trace ends first) */
    case K_TOOLS: tools(); return !leave_home;
    case K_NEXTTAB: case K_PREVTAB:
        if(kind == G4_STRIP && live_key(l, k)) return true;
        swap_kind(k == K_NEXTTAB && kind != G4_CALC ? G4_CALC : G4_TEXT);
        return true;
    case K_SETTINGS: if(!sh) { settings_menu(draw_page); return true; } break;
    case K_PGUP: case K_PGDOWN: {
        int h = 0, i = pg->cur, d = k == K_PGUP ? -1 : 1;
        while(i + d >= 0 && i + d < pg->n && h < BOT - TOP - 40) { i += d; h += line_h(pg->ln[i]); }
        go(i, false);
        return true;
    }
    case K_UP: case K_DOWN:
        if(sh) { keypad_mod_clear(); go(k == K_UP ? 0 : pg->n - 1, k == K_DOWN); return true; }
        if(kind == G4_RICH) {               /* (one higher than the screen: down it first) */
            int const over = line_h(l) - (BOT - TOP);
            if(over > 0 && (k == K_UP ? inside > 0 : inside < over)) { inside += k == K_UP ? -40 : 40; if(inside < 0) inside = 0; return true; }
        }
        if(ed && cu.e->parent && (k == K_UP ? m2_up(&cu) : m2_down(&cu))) return true;
        if(kind == G4_TEXT && !cu.e->parent) {
            text_rows(l->e, l->style, TEXT_W);
            int r = row_of(cu.pos), q = r + (k == K_UP ? -1 : 1);
            if(q >= 0 && q < ntr) { cu.pos = pos_at(l->e, l->style, &tr[q], x_in(l->e, l->style, &tr[r], cu.pos)); return true; }
        }
        step(k);
        return true;
    }
    if(!ed) {
        if(k == K_SHIFT) { keypad_type(&cu, k); return true; }
        keypad_mod_clear();
        if(kind == G4_RICH) return rich_key(l, k) && !leave_home;
        if(k == K_EXE || k == K_OK) {
            if(kind == G4_STRIP) strip_open(l);
            else if(kind == G4_PICTURE) show_picture(l);
            else step(K_DOWN);
            return !leave_home;
        }
        if(kind == G4_STRIP && live_key(l, k)) return true;
        if(k == K_DEL && sure("Delete?")) delete_line(pg->cur);
        if(kind == G4_PICTURE && (k == K_LEFT || k == K_RIGHT)) {
            int s = l->size + (k == K_LEFT ? -2 : 2), w = l->data[0] << 8 | l->data[1];
            if(s >= 2 && s <= 32 && (s < l->size || w * s / 16 <= FR_W)) { l->size = (uint8_t)s; changed(l); }
        }
        return true;
    }
    if(k == K_EXE || k == K_OK) {
        if(kind == G4_TEXT) { text_exe(); return true; }
        if(!run_from(pg->cur)) return true;
        if(m2_empty(l->e) && pg->cur < pg->n - 1) { step(K_DOWN); return true; }
        if(pg->cur == pg->n - 1) { if(!m2_empty(l->e)) new_line(pg->n, G4_CALC); }
        else go(pg->cur + 1, true);
        return true;
    }
    if(k == K_FORMAT && (keypad_mod() == MOD_NONE || kind == G4_TEXT)) {
        if(kind == G4_TEXT) look_menu();
        else if(answer(l)) {
            calc_page_format(l->ans);
            m2_free(l->res);
            l->res = m2_copy(calc_page_res(l->ans), NULL, 0);
            changed(l);
        }
        return true;
    }
    if(k == K_AC) {
        keypad_mod_clear();
        if(kind == G4_CALC && !m2_empty(l->e)) { m2_clear(l->e); cu = (cursor_t){ l->e, 0 }; drop_answer(l); }
        return true;
    }
    if(k == K_DEL && !sh && !cu.e->parent && !cu.pos) { del_start(); return true; }
    if(k == K_LEFT && !sh && !cu.e->parent && !cu.pos) { if(pg->cur) go(pg->cur - 1, true); return true; }
    if(k == K_RIGHT && !sh && cu.e == l->e && cu.pos == l->e->n) { if(pg->cur < pg->n - 1) go(pg->cur + 1, false); return true; }
typing:
    if(!ed) return true;
    if(l->e->n >= G4E_ITEMS && plain != K_DEL && plain != K_LEFT && plain != K_RIGHT) return true;
    uint32_t was = sum_of(l->e);
    if(kind == G4_TEXT) text_key(&cu, k, false, draw_page);
    else field_type(&cu, k, draw_page);
    if(sum_of(l->e) != was) {
        if(kind == G4_CALC) drop_answer(l);
        else changed(l);
    }
    return true;
}

/* tests/eactnotetest.py: the page's rows from SIM_EACTSHOT px down, no line of them lit; "check": what in it can't be read, and its height */
#ifdef M2_HOST
static void page_shot(void)
{
    char const *s = getenv("SIM_EACTSHOT");
    if(!s) return;
    int y = TOP - atoi(s), high = 0;
    char why[40];
    for(int i = 0; i < pg->n; i++) high += line_h(pg->ln[i]);
    if(!strcmp(s, "check")) {
        for(int i = 0; i < pg->n; i++) if(pg->ln[i]->kind == G4_RICH && cudb_piece_wrong(piece_of(pg->ln[i]), why)) printf("WRONG line %d: %s\n", i + 1, why);
        int cudb_piece_wide(cudb_piece_t *p);
        for(int i = 0, w; i < pg->n; i++) if(pg->ln[i]->kind == G4_RICH && (w = cudb_piece_wide(piece_of(pg->ln[i])))) printf("WIDE line %d: %d\n", i + 1, w);
        printf("HIGH %d\n", high);
        exit(0);
    }
    os_clear();
    for(int i = 0; i < pg->n; i++) { if(pg->ln[i]->kind == G4_RICH && y < BOT && y + line_h(pg->ln[i]) > TOP) rich_draw(pg->ln[i], y, false); y += line_h(pg->ln[i]); }
    dupdate();
    void sim_dump(void);
    sim_dump();
    exit(0);
}
#else
static void page_shot(void) { }
#endif

/* pg on the screen until it is left; true: HOME */
static bool edit_page(void)
{
    if(!pg->n) g4_insert(pg, 0, g4_line(G4_TEXT));
    if(pg->cur >= pg->n) pg->cur = 0;
    int at = pg->cur;
    keypad_mod_lock(CUR->kind == G4_TEXT);
    leave_home = save_failed = false;
    letter_case = CASE_AUTO;
    covered = false;
    scroll = 0;
    go(at, CUR->kind != G4_RICH);
    if(go_head[0]) { go_heading(go_head); go_head[0] = 0; }
    vars_app_hook(page_idle);
    os_mod_own = true;
    page_shot();
    key_wait_release();
    while(1) {
        draw_page();
        dupdate();
        os_shift_arrows = true;
        int k = page_wait();
        os_shift_arrows = false;
        if(!page_key(k)) break;
        if(leave_home) break;
        os_mod_own = true;
    }
    os_mod_own = false;
    keypad_mod_lock(false);
    if(!nest) {
        page_idle();
        if(pg->dirty) {
            /* never left with a page that is not in storage, unless told so */
            static char const *const c[2] = { "Stay", "Leave without saving" };
            if(popup_ask("Not saved. Leave?", c, 2, draw_page) != 1) { save_failed = leave_home = false; go_page[0] = 0; return edit_page(); }
        }
        vars_app_hook(NULL);
    }
    key_wait_release();
    return leave_home;
}

//--- The list -----------------------------------------------------------------------------

#define PAGES 200
#define LCOLS 3
#define LROWS 2
#define PEEK_MAX 40000                      /* bytes of a page that is read for what is in it */
typedef struct {
    char name[G4E_NAME + 1];
    char title[2 * G4E_TITLE + 1];
    bool bad, seen, folder;
    uint8_t napp, app[3];                   /* its strips: how many, the first three kinds */
    int16_t lines;                          /* -1: not read */
    uint32_t size;
} pent_t;
static pent_t *pe;
static int npe, *vis, nvis, lsel, ltop;
static char find[24];

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int by_title(void const *a, void const *b)
{
    uint8_t const *s = (uint8_t const *)((pent_t const *)a)->title, *t = (uint8_t const *)((pent_t const *)b)->title;
    for(; *s && lower(*s) == lower(*t); s++, t++) ;
    int d = lower(*s) - lower(*t);
    return d ? d : strcmp(((pent_t const *)a)->name, ((pent_t const *)b)->name);
}

/* EACT5: folders in EACT, one in another. Folders first; the pages of one that has a TITLE.TXT (its name on the screen, UTF-8: made on
   a computer, tools/allnotes.py) in the order of their files' names, the others by title */
static bool dir_named;
static bool at_top(void) { return !strcmp(g4_dir, G4E_DIR); }
static int by_name(void const *a, void const *b) { return strcmp(((pent_t const *)a)->name, ((pent_t const *)b)->name); }
static bool dir_title(char const *dir, char *title, int size)
{
    char path[2 * G4E_PATH], t[80];
    snprintf(path, sizeof path, "%s\\TITLE.TXT", dir);
    int n = file_read_part(path, 0, t, sizeof t);
    for(int i = 0; i < n; i++) if(t[i] == '\n' || t[i] == '\r' || !t[i]) n = i;
    if(n <= 0) return false;
    cudb_text(t, n, title, size);
    return true;
}
static void read_pages(void)
{
    file_find_t *f = malloc(PAGES * sizeof *f);
    char all[2 * G4E_PATH];
    snprintf(all, sizeof all, "%s\\*", g4_dir);
    int n = f ? file_find(all, f, PAGES) : 0;
    npe = 0;
    dir_named = false;
    for(int i = 0; i < n; i++) {
        if(!strcmp(f[i].name, "TITLE.TXT")) dir_named = true;
        if(!f[i].folder || strlen(f[i].name) > G4E_NAME || f[i].name[0] == '.' || strlen(g4_dir) + 1 + strlen(f[i].name) >= sizeof g4_dir) continue;
        pent_t *p = &pe[npe++];
        memset(p, 0, sizeof *p);
        strcpy(p->name, f[i].name);
        p->folder = p->seen = true;
        snprintf(all, sizeof all, "%s\\%s", g4_dir, p->name);
        if(!dir_title(all, p->title, sizeof p->title)) strcpy(p->title, p->name);
    }
    int const folders = npe;
    for(int i = 0; i < n; i++) {
        char *dot = strrchr(f[i].name, '.');
        if(f[i].folder || !dot || dot - f[i].name > G4E_NAME || (strcmp(dot, ".G4E") && strcmp(dot, ".g4e"))) continue;
        *dot = 0;
        pent_t *p = &pe[npe++];
        snprintf(p->name, sizeof p->name, "%s", f[i].name);
        p->folder = false;
        p->bad = !g4_peek(p->name, p->title, sizeof p->title);
        p->seen = false;
        p->size = f[i].size;
    }
    free(f);
    qsort(pe, folders, sizeof *pe, dir_named ? by_name : by_title);
    qsort(pe + folders, npe - folders, sizeof *pe, dir_named ? by_name : by_title);
}

/* the rows: -1 New eActivity, a page, -2 My Files */
static void filter(void)
{
    nvis = 0;
    if(!find[0]) vis[nvis++] = -1;
    for(int i = 0; i < npe; i++) if(cudb_match(pe[i].title, find)) vis[nvis++] = i;
    if(!find[0] && at_top()) vis[nvis++] = -2;
    if(lsel >= nvis) lsel = nvis ? nvis - 1 : 0;
}

/* what is in the pages on the screen, read once each (before anything is drawn: a file call) */
static void look_in(pent_t *e)
{
    g4page_t p;
    e->seen = true;
    e->lines = -1;
    e->napp = 0;
    if(e->bad || e->size > PEEK_MAX) return;
    if(g4_load(e->name, &p) == G4E_OK) {
        int kinds = 0;
        e->lines = (int16_t)p.n;
        for(int i = 0; i < p.n; i++) if(p.ln[i]->kind == G4_STRIP) {
            int const app = p.ln[i]->app;
            bool had = app >= STRIPS;
            if(e->napp < 255) e->napp++;
            for(int k = 0; k < kinds; k++) had |= e->app[k] == app;
            if(!had && kinds < 3) e->app[kinds++] = (uint8_t)app;
        }
        for(; kinds < 3; kinds++) e->app[kinds] = STRIPS;
    }
    g4_page_free(&p);
}

static void draw_card(int at, int x, int y, bool on)
{
    int const i = vis[at], last = FR_H - 1;
    pent_t const *e = i >= 0 ? &pe[i] : NULL;
    uint16_t const bg = on ? CARD_FILL : OS_WHITE;
    char t[48] = "";
    card_frame(x, y, x + 118, y + 76, on, 0, last);
    if(e && e->seen && e->napp) for(int k = 0; k < 3 && e->app[k] < STRIPS; k++) strip_icon_half(e->app[k], x + 28 + 29 * k, y + 10);
    else if(e && e->folder) {
        card_fill(x + 44, y + 9, x + 56, y + 11, on ? OS_BLACK : BLUE, 0, last);
        card_fill(x + 44, y + 12, x + 75, y + 29, on ? OS_BLACK : BLUE, 0, last);
        card_fill(x + 46, y + 14, x + 73, y + 27, bg, 0, last);
    }
    else if(e) for(int k = 0; k < 3; k++) card_fill(x + 30, y + 12 + 6 * k, x + 98 - 17 * k, y + 13 + 6 * k, GREY, 0, last);
    else if(i == -1) {
        card_fill(x + 50, y + 18, x + 69, y + 20, on ? OS_BLACK : BLUE, 0, last);
        card_fill(x + 58, y + 10, x + 60, y + 28, on ? OS_BLACK : BLUE, 0, last);
    }
    else cudb_icon(5, x + 51, y + 9, false);
    if(at < 10) card_number(x + 6, y + 7, at, OS_BLACK, bg, 0, last);
    card_text(x + 8, y + 36, 104, OS_BLACK, true, e ? e->title : i == -1 ? (lang_short("New Page") ? lang_short("New Page") : TR("New Page")) : TR("My Files"), 0, last);
    if(!e) snprintf(t, sizeof t, "%s", i == -1 ? "" : "PC, notes");
    else if(e->folder) snprintf(t, sizeof t, "Folder");
    else if(e->bad) snprintf(t, sizeof t, "Damaged");
    else if(!e->seen || e->lines < 0) snprintf(t, sizeof t, "%d KB", (int)((e->size + 1023) / 1024));
    else if(e->napp) snprintf(t, sizeof t, e->lines == 1 ? "%d line, %d app" : e->napp == 1 ? "%d lines, %d app" : "%d lines, %d apps", e->lines, e->napp);
    else snprintf(t, sizeof t, e->lines == 1 ? "%d line" : "%d lines", e->lines);
    if(t[0]) os_text(pxx(x + 8), pxy(y + 57), OSF_SMALL, OS_BLACK, t);
}

/* inside a named folder: a row a page, room for its whole title. (Nothing is looked into: a folder opens at once) */
static bool in_rows(void) { return dir_named && !at_top(); }
static int cols(void) { return in_rows() ? 1 : LCOLS; }
static int rows_seen(void) { return in_rows() ? 6 : LROWS; }
static void draw_row(int at, int y, bool on)
{
    int const i = vis[at], last = FR_H - 1;
    pent_t const *e = i >= 0 ? &pe[i] : NULL;
    uint16_t const bg = on ? CARD_FILL : OS_WHITE;
    if(on) card_fill(6, y, FR_W - 14, y + 26, bg, 0, last);
    if(at < 10) card_number(11, y + 7, at, OS_BLACK, bg, 0, last);
    int const x = 32;
    if(!e) {
        card_fill(x, y + 12, x + 12, y + 14, on ? OS_BLACK : BLUE, 0, last);
        card_fill(x + 5, y + 7, x + 7, y + 19, on ? OS_BLACK : BLUE, 0, last);
    }
    else if(e->folder) {
        card_fill(x, y + 6, x + 6, y + 7, on ? OS_BLACK : BLUE, 0, last);
        card_fill(x, y + 8, x + 16, y + 19, on ? OS_BLACK : BLUE, 0, last);
        card_fill(x + 2, y + 10, x + 14, y + 17, bg, 0, last);
    }
    else for(int k = 0; k < 3; k++) card_fill(x, y + 7 + 5 * k, x + 14 - 4 * k, y + 8 + 5 * k, on ? OS_BLACK : GREY, 0, last);
    card_text(x + 24, y + 5, 304, OS_BLACK, false, e ? e->title : lang_short("New Page") ? lang_short("New Page") : TR("New Page"), 0, last);
}

static void draw_list(void)
{
    static char const *const hint[] = { "EXE", "Open", "TOOLS", "More", "ALPHA", "Find", NULL };
    static char const *const found[] = { "EXE", "Open", "TOOLS", "More", "BACK", "All pages", NULL };
    int const nc = cols(), nr = rows_seen(), rows = (nvis + nc - 1) / nc, row = lsel / nc, x0 = (FR_W - 384) / 2 + 5;
    if(row < ltop) ltop = row;
    if(row >= ltop + nr) ltop = row - nr + 1;
    if(nc > 1) for(int i = ltop * LCOLS; i < nvis && i < (ltop + LROWS) * LCOLS; i++) if(vis[i] >= 0 && !pe[vis[i]].seen) look_in(&pe[vis[i]]);
    os_clear();
    char t[48];
    if(find[0]) snprintf(t, sizeof t, "Search: %s", find);
    else if(at_top() || !dir_title(g4_dir, t, sizeof t)) snprintf(t, sizeof t, "%s", at_top() ? "eActivity" : strrchr(g4_dir, '\\') + 1);
    db_status(t);
    card_hints(find[0] ? found : hint);
    if(!nvis) { put(12, 72, OS_BLACK, "No title has this."); return; }
    if(nc == 1) for(int i = ltop; i < nvis && i < ltop + nr; i++) draw_row(i, 28 + (i - ltop) * 27, i == lsel);
    else for(int i = ltop * LCOLS; i < nvis && i < (ltop + LROWS) * LCOLS; i++)
        draw_card(i, x0 + i % LCOLS * 124, 28 + (i / LCOLS - ltop) * 82, i == lsel);
    scrollbar(rows, ltop, nr, 28, 158);
}

static void select_name(char const *name);
/* into a folder, or (NULL) out of it, back on its card. false: there is nowhere to go */
static bool go_folder(char const *name)
{
    char was[G4E_NAME + 1] = "";
    if(name) snprintf(g4_dir + strlen(g4_dir), sizeof g4_dir - strlen(g4_dir), "\\%s", name);
    else {
        char *cut = strrchr(g4_dir, '\\');
        if(!cut) return false;
        snprintf(was, sizeof was, "%s", cut + 1);
        *cut = 0;
    }
    find[0] = 0;
    g4_recover();
    read_pages();
    filter();
    lsel = name && npe ? 1 : 0;
    ltop = 0;
    if(was[0]) select_name(was);
    return true;
}
static void select_name(char const *name) { for(int i = 0; i < nvis; i++) if(vis[i] >= 0 && !strcmp(pe[vis[i]].name, name)) lsel = i; }

/* true: HOME */
static bool open_one(char const *name, int line)
{
    g4page_t p;
    int r = g4_load(name, &p);
    static char const *const why[] = { "", "File missing", "Not an eActivity page", "Needs a newer CG100+", "", "Memory ERROR" };
    if(r == G4E_DAMAGED) {
        static char const *const c[2] = { "Open what is left", "Cancel" };
        if(!p.n || popup_ask("Page damaged", c, 2, draw_list) != 0) {
            if(!p.n) popup_message("Page damaged", "nothing can be read", draw_list);
            g4_page_free(&p);
            return false;
        }
        /* into a new file: the damaged one stays as it is */
        if(!p.title[0]) snprintf(p.title, sizeof p.title, "%s", name);
        if(!g4_name_new(p.title, p.name)) { g4_page_free(&p); return false; }
        p.dirty = true;
    }
    else if(r) { popup_message(why[r], NULL, draw_list); g4_page_free(&p); return false; }
    if(!p.title[0]) snprintf(p.title, sizeof p.title, "%s", name);
    if(line >= 0 && line < p.n) p.cur = line;
    pg = &p;
    go_page[0] = 0;
    bool home = edit_page();
    if(go_page[0] && ntrail < TRAIL) { snprintf(trail[ntrail].name, sizeof trail[0].name, "%s", p.name); trail[ntrail++].line = (int16_t)p.cur; }
    pg = NULL;
    char last[G4E_NAME + 1];
    snprintf(last, sizeof last, "%s", p.name);
    g4_page_free(&p);
    read_pages();
    filter();
    select_name(last);
    return home;
}

/* name's page and those its links lead to; BACK goes back through them. true: HOME */
static bool open_page_file(char const *name)
{
    char now[G4E_NAME + 1];
    bool home;
    int line = -1;
    snprintf(now, sizeof now, "%s", name);
    ntrail = 0;
    while(1) {
        go_page[0] = 0;
        home = open_one(now, line);
        line = -1;
        if(home) break;
        if(go_page[0]) snprintf(now, sizeof now, "%s", go_page);
        else if(ntrail) { snprintf(now, sizeof now, "%s", trail[--ntrail].name); line = trail[ntrail].line; }
        else break;
    }
    go_page[0] = go_head[0] = 0;
    return home;
}

static bool new_page(void)
{
    g4page_t p = { 0 };
    if(!ask_text("Page Title", p.title, G4E_TITLE, false, draw_list)) return false;
    if(!g4_name_new(p.title, p.name) || !g4_insert(&p, 0, g4_line(G4_TEXT))) { popup_message("Memory ERROR", NULL, draw_list); return false; }
    char name[G4E_NAME + 1];
    snprintf(name, sizeof name, "%s", p.name);
    int r = g4_save(&p);
    g4_page_free(&p);
    if(r) { popup_message3("Not saved", "Storage full.", NULL, draw_list); return false; }
    return open_page_file(name);
}

static void list_tools(void)
{
    enum { L_RENAME = 2 };
    static popitem_t const it[] = { { "New", NULL, 0 }, { "Search", NULL, 0 }, { "Rename", NULL, 0 }, { "Duplicate", NULL, 0 }, { "Delete", NULL, 0 } };
    int i = nvis ? vis[lsel] : -1;
    int r = popup_list("Tools", it, i >= 0 && !pe[i].folder ? 5 : 2, 0, draw_list);
    if(r == 0) { if(new_page()) leave_home = true; return; }
    if(r == 1) {
        if(ask_text("Search", find, 10, true, draw_list)) { lsel = ltop = 0; filter(); }
        return;
    }
    if(r < L_RENAME) return;
    char path[G4E_PATH], name[G4E_NAME + 1];
    snprintf(name, sizeof name, "%s", pe[i].name);
    if(r == 4) {
        static char const *const ok[2] = { "OK", "Cancel" };
        if(popup_ask("Delete this page?", ok, 2, draw_list) != 0) return;
        g4_path(path, name, "G4E");
        file_delete(path);
    }
    else {
        g4page_t p;
        if(g4_load(name, &p) != G4E_OK) popup_message("Page damaged", NULL, draw_list);
        else {
            if(r == 3) {                    /* "Title 2" */
                size_t n = strlen(p.title);
                if(n + 2 < sizeof p.title) memcpy(p.title + n, " 2", 3);
            }
            if(ask_text("Page Title", p.title, G4E_TITLE, false, draw_list) && (r == 2 || g4_name_new(p.title, p.name))) {
                if(g4_save(&p)) popup_message3("Not saved", "Storage full.", NULL, draw_list);
                else snprintf(name, sizeof name, "%s", p.name);
            }
        }
        g4_page_free(&p);
    }
    read_pages();
    filter();
    select_name(name);
}

/* true: HOME was pressed (go to HOME) */
bool ea_run(void)
{
    key_wait_release();
    pe = malloc(PAGES * sizeof *pe);
    vis = malloc((PAGES + 2) * sizeof *vis);
    leave_home = false;
    find[0] = 0;
    strcpy(g4_dir, G4E_DIR);
    lsel = ltop = 0;
    if(pe && vis) {
        g4_recover();
        read_pages();
        filter();
        if(npe) lsel = 1;
        while(1) {
            draw_list();
            dupdate();
            int k = key_wait();
            if(k == K_HOME) break;
            if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&cu, k); continue; }
            /* a number opens its page; ALPHA and a letter looks for a title (so do the letters on no number) */
            int const nth = keypad_mod() == MOD_NONE ? card_key(k, nvis < 10 ? nvis : 10) : -1;
            char const c = nth < 0 ? key_letter(k) : 0;
            keypad_mod_clear();
            if(nth >= 0) { lsel = nth; k = K_EXE; }
            if(k == K_BACK) { if(find[0]) { find[0] = 0; filter(); continue; } if(go_folder(NULL)) continue; break; }
            if(k == K_LEFT && nvis) lsel = (lsel + nvis - 1) % nvis;
            if(k == K_RIGHT && nvis) lsel = (lsel + 1) % nvis;
            if(k == K_UP && lsel >= cols()) lsel -= cols();
            if(k == K_DOWN && nvis) {
                if(lsel + cols() < nvis) lsel += cols();
                else if(lsel / cols() < (nvis - 1) / cols()) lsel = nvis - 1;
            }
            if((k == K_OK || k == K_EXE) && nvis) {
                int i = vis[lsel];
                if(i >= 0 && pe[i].folder) { go_folder(pe[i].name); continue; }
                if(i == -1 ? new_page() : i == -2 ? cudb_run() : open_page_file(pe[i].name)) break;
            }
            leave_home = false;
            if(k == K_TOOLS) { list_tools(); if(leave_home) break; }
            if(k == K_DEL && nvis && vis[lsel] >= 0 && !pe[vis[lsel]].folder) {
                static char const *const ok[2] = { "OK", "Cancel" };
                if(popup_ask("Delete this page?", ok, 2, draw_list) == 0) {
                    char path[G4E_PATH];
                    g4_path(path, pe[vis[lsel]].name, "G4E");
                    file_delete(path);
                    read_pages();
                    filter();
                }
            }
            if(c && npe) { find[0] = c; find[1] = 0; if(ask_text("Search", find, 10, true, draw_list)) lsel = ltop = 0; else find[0] = 0; filter(); }
        }
    }
    g4_line_free(clip_line);
    clip_line = NULL;
    peeks_free();
    free(pe);
    free(vis);
    pe = NULL;
    vis = NULL;
    return true;
}

//--- Fuzz test (simulator only: sim --g4e-fuzz SEED N FILE.G4E; tests/eacttest.py builds it with ASan) ---
#ifdef M2_HOST
static uint32_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

/* FILE (a page with every kind of line) broken n times, read, drawn from top to bottom, written and read
   again: crashes and reads outside a buffer are what ASan and UBSan catch */
int g4e_fuzz(uint32_t seed, int count, char const *file)
{
    FILE *f = file ? fopen(file, "rb") : NULL;
    static uint8_t orig[1 << 20], b[(1 << 20) + 64];
    int size = f ? (int)fread(orig, 1, sizeof orig, f) : 0, ran[7] = { 0 }, lines = 0, bad = 0;
    if(f) fclose(f);
    if(size < G4E_HEAD) { printf("g4e-fuzz: no file\n"); return 1; }
    rs = seed ? seed : 1;
    for(int it = 0; it < count; it++) {
        int n = size;
        memcpy(b, orig, n);
        for(int k = it ? 1 + rnd() % 6 : 0; k > 0; k--) {
            int i = rnd() % n, op = rnd() % 6;
            /* (often near the start or in a small part: the big records are mostly numbers) */
            if(rnd() & 1) i = rnd() % (n < 600 ? n : 600);
            if(op == 0) b[i] ^= (uint8_t)(1 << rnd() % 8);
            if(op == 1) b[i] = (uint8_t)rnd();
            if(op == 2) b[i] = rnd() & 1 ? 0xFF : 0;
            if(op == 3) n = G4E_HEAD + rnd() % (n - G4E_HEAD + 1);
            if(op == 4 && n < (int)sizeof b - 1) { memmove(b + i + 1, b + i, n - i); b[i] = (uint8_t)rnd(); n++; }
            if(op == 5 && n > G4E_HEAD) { memmove(b + i, b + i + 1, n - i - 1); n--; }
        }
        g4page_t p = { 0 }, q = { 0 };
        uint8_t *exact = malloc(n);         /* (so that ASan sees its end) */
        memcpy(exact, b, n);
        int r = g4_parse(exact, n, &p);
        free(exact);
        ran[r]++;
        if(p.n) {
            pg = &p;
            lines += p.n;
            for(int i = 0; i < p.n; i++) { go(i, true); draw_page(); }
            for(int i = 0; i < p.n; i++) if(p.ln[i]->kind == G4_RICH && piece_of(p.ln[i])) {     /* what the keys do to a line of a note */
                g4line_t *l = p.ln[i];
                char why[40], link[CUDB_LINK];
                static uint8_t const ks[] = { K_RIGHT, K_LEFT, K_OK, K_DOWN };
                cudb_piece_wrong(l->piece, why);
                for(int k = 0; k < 4; k++) cudb_piece_key(l->piece, ks[rnd() % 4], link);
                cudb_piece_cover(l->piece, true);
                cudb_piece_show(l->piece);
                cudb_piece_draw(l->piece, 40, BOT - 1, true);
                for(int k = NL_TEXT; k < NL_DEF; k++) { int o; free(note_as((char const *)l->data, (int)l->len, k, 1, &o)); }
                note_split((char const *)l->data, (int)l->len);
            }
            if(it % 8 == 0) for(int i = 0; i < p.n; i++) if(p.ln[i]->kind == G4_CALC) work_out(p.ln[i]);
            uint32_t m, m2;
            uint8_t *w = g4_build(&p, &m), *w2 = NULL;
            int r2 = w ? g4_parse(w, m, &q) : -1;
            if(r2 == G4E_OK) { q.saves = p.saves; w2 = g4_build(&q, &m2); }
            if(!w2 || m != m2 || memcmp(w, w2, m)) bad++;
            free(w);
            free(w2);
            pg = NULL;
        }
        g4_page_free(&p);
        g4_page_free(&q);
    }
    printf("g4e-fuzz %u %d: ok %d, not a page %d, newer %d, damaged %d; %d lines drawn; %d did not come back the same\n",
           seed, count, ran[G4E_OK], ran[G4E_NOT], ran[G4E_NEWER], ran[G4E_DAMAGED], lines, bad);
    return bad != 0;
}
#endif
