/* CG100+: the Equation app (Simultaneous, Polynomial; the Solver is in
   solver.c, the maths in eqroots.c).

   Measured on OS 02.20 (scrape: Equation/...):
   Type: "Equation" in the maths font, blue, at (0, 24); three 48-row items
   from row 48 (menu font at x 18, row + 15; pictures cut from the OS at x
   295); the selected one is a black bar x 0-378.
   Unknowns / Degree: maths font, 24-row lines: the question on row 48,
   "Current ... :" on 72 with the number at x 342, four choices from row 96;
   scroll bar x 380-382 over rows 96-191.
   Editor: the form of the equation in blue, menu font, at (6, 25). A cell is
   82 x 21 (black when selected, from 3 rows above the text): its sign at the
   left, the size of the coefficient right-aligned to x0 + 82 (6 characters,
   cut), the letter after it at x0 + 83. Simultaneous: 3 cells a row 103
   apart from x 50, rows 24 apart from 52, row numbers at x 24, brackets at
   x 38 and 359 (the right one only with the last column), blue arrows at row
   44 when columns are off screen. Polynomial: 3 cells a row 115 apart from x
   24; "=0" takes the cell after the last. The cell's full value is in the
   maths font at the bottom right (ending at x 378, row 168); typing is at
   the bottom left.
   Result: rows 24 apart from 54; cells x 51-122 (51-218 with a complex
   root) with the value ending at x1 + 1, brackets at x 39 and x1 + 7; the
   selected value exactly at the bottom right (ending at x 384). */
#include "parts.h"
#include "equation.h"
#include "theme.h"
#include "catalog.h"
#include "conic.h"
#include "vars.h"
#include "eqapp.h"
#include "x_eqx.h"
#include "art.h"          /* OPT1: the shared pictures (art.c) */
#include "settings.h"
#include "homesearch.h"   /* V110SEARCH */

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern bopti_image_t img_calc_status, img_calc_status_deg, img_calc_status_gra;
extern bopti_image_t img_eq_status_abi, img_eq_tabs, img_eq_icons;
extern bopti_image_t img_mod_shift, img_mod_alpha, img_mod_alock;
bool keypad_type(cursor_t *c, int k);
int keypad_mod(void);

#define NEG "\x87"

enum { TYPE_SIMUL, TYPE_POLY, TYPE_SOLVER };
enum { SCR_TYPE, SCR_NUMBER, SCR_EDITOR, SCR_RESULT, SCR_SOLVER };
enum { CPLX_REAL, CPLX_RECT, CPLX_POLAR };

/* One of the two coefficient tables; kept while CG100+ runs */
typedef struct {
    int num;                    /* unknowns or degree; 0: none picked yet */
    int row, col;               /* the editor's cell (Polynomial: col only) */
    int scroll;                 /* Simultaneous: first column shown */
    value_t c[EQ_MAXVAR][EQ_MAXVAR + 1];
} table_t;

static table_t tab[2];
static int screen;
static int type;                /* the kind picked */
static int tsel;                /* Type: the item lit */
static int nsel, ntop;          /* Unknowns/Degree: item lit, first in view */

/* V110KEYS (measured): the settings every app shares */
#define complex_mode set_v[SI_COMPLEX]  /* CPLX_* */
#define root_pi set_v[SI_PIRT]          /* sqrt pi Result */

/* The result */
static eqpoly_t poly;
static value_t sol[EQ_MAXVAR];
static int res_rows;            /* rows in the table */
static int res_roots;           /* roots listed (the discriminant follows) */
static int res_index[EQ_MAXDEG];    /* Polynomial: which root each row is */
static bool res_complex;
static int res_sel;
static bool res_decimal;        /* FORMAT: show the decimal */
static int res_top;             /* first row in view */
/* V110AUDITMATHS: Simultaneous with no solution, or infinitely many: the OS says so on the Result tab, the
   second with the general solution (X=3-2Y, Y=Y), a row for each variable */
static int res_kind;            /* EQ_OK: the table; EQ_NONE; EQ_INFINITE */
static bool res_dec;            /* (measured) a coefficient of Simultaneous was typed as a decimal: 6.6 first, 33/5 on FORMAT */
static expr_t *res_line[EQ_MAXVAR];
static int res_y;               /* the rows' scroll, in pixels */

#define ROWS_SEEN 5             /* rows in view (6 unknowns: measured) */

//--- Drawing helpers -----------------------------------------------------------

void eq_bar(int x0, int y0, int x1, int y1, uint16_t c)
{
    drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c);
}

/* THEME1: a lit row or cell takes the theme's selection colours */
static void eq_sel(int x0, int y0, int x1, int y1)
{
    theme_sel_rect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1);
}

int eq_put(int x, int y, osfont_t f, uint16_t c, char const *s)
{
    return os_text(FR_X + x, FR_Y + y, f, c, s) - FR_X;
}

void eq_title(char const *s)
{
    eq_put(0, 24, os_text_width(OSF_MATH, s) > FR_W ? OSF_LARGE : OSF_MATH, EQ_BLUE, s);
}

static void part(int x, int y, bopti_image_t const *img, int left, int top, int w, int h)
{
    dsubimage(FR_X + x, FR_Y + y, img, left, top, w, h, DIMAGE_NONE);
}

void eq_blank(void)
{
    os_clear();
    os_status(&img_calc_status);
    if(ev_angle != ANGLE_RAD)
        part(77, 0, ev_angle == ANGLE_DEG ? &img_calc_status_deg : &img_calc_status_gra,
             77, 0, 25, 23);
    keypad_mod_icon(FR_X + 16, FR_Y);      /* KEYS1: SHIFT, ALPHA, alpha lock or CLIP */
}

void eq_tab_bar(int which)
{
    os_strip_rows(at_bottom(193), &img_eq_tabs, 23 * which, 23, OS_SPLIT);
}

void eq_error(char const *l1, char const *l2, void (*behind)(void))
{
    popup_message(l1, l2, behind);
}

bool eq_types_something(int k)
{
    switch(k) {
    case K_UP: case K_DOWN: case K_LEFT: case K_RIGHT: case K_OK: case K_EXE: case K_BACK:
    case K_HOME: case K_ON: case K_TOOLS: case K_SETTINGS: case K_CATALOG: case K_VARIABLE:
    case K_PGUP: case K_PGDOWN: case K_PREVTAB: case K_NEXTTAB: case K_AC:
    case K_DEL: case K_UNDO: case K_REDO: case K_SHIFT: case K_ALPHA:
        return false;
    case K_FORMAT:
        return keypad_mod() == 2 /* MOD_ALPHA */;      /* V110KEYS (measured): Ans */
    default:
        return !keypad_types_none(k);
    }
}

/* e in the maths font, its bottom on row 188 (a plain number's top row is
   168), ending before x = right; both measured in the OS's 384 x 216 and hung
   on the bottom right corner */
static void draw_value(expr_t const *e, int right)
{
    int w, up, down;
    m2_measure(e, &w, &up, &down);
    m2_draw(e, at_right(right) - w, at_bottom(189) - down, NULL);
}

static bool plain(expr_t const *e)
{
    for(int i = 0; i < e->n; i++)
        if(e->it[i].kind != IT_CHAR) return false;
    return true;
}

//--- Numbers as text -------------------------------------------------------------

/* v in at most len characters: 10 significant digits, then cut (the OS shows
   -0.4142135624 as -0.414 and 1.732050808 as 1.732). Very small and very
   large numbers take an exponent (not captured). */
static void cell_text(double v, int len, char *out, int size)
{
    char t[48];
    double a = fabs(v);
    if(a >= 0.01 || a == 0) {
        ev_num_text(v, 10, NEG[0], t, sizeof t);
        if(!strchr(t, 'E')) {
            if((int)strlen(t) <= len) { snprintf(out, size, "%s", t); return; }
            char const *dot = strchr(t, '.');
            if(dot && dot - t <= len) {
                t[len] = 0;
                if(t[len - 1] == '.') t[len - 1] = 0;
                else if(strchr(t, '.')) {
                    int n = (int)strlen(t);
                    while(t[n - 1] == '0') t[--n] = 0;
                    if(t[n - 1] == '.') t[--n] = 0;
                }
                snprintf(out, size, "%s", t);
                return;
            }
        }
    }
    int e = (int)floor(log10(a));
    double m = v / pow(10, e);
    if(fabs(m) >= 9.9999999995) { e++; m /= 10; }
    char ex[12];
    snprintf(ex, sizeof ex, "\x0f%s%d", e < 0 ? "\x87" : os_extras ? "+" : "", e < 0 ? -e : e);
    int room = len - (int)strlen(ex);
    ev_num_text(m, 10, NEG[0], t, sizeof t);
    if(room < 1) room = 1;
    if((int)strlen(t) > room) t[room] = 0;
    int n = (int)strlen(t);
    if(n > 1 && (t[n - 1] == '.' || t[n - 1] == NEG[0])) t[n - 1] = 0;
    snprintf(out, size, "%s%s", t, ex);
}

static double angle_of(double radians)
{
    return ev_angle == ANGLE_DEG ? radians * 180 / 3.14159265358979323846
         : ev_angle == ANGLE_GRA ? radians * 200 / 3.14159265358979323846 : radians;
}

/* A result cell's text: a real number, a+bi, or r<theta */
static void root_text(value_t const *re, value_t const *im, char *out, int size)
{
    char a[24], b[24];
    if(!im || im->d == 0) { cell_text(re->d, 6, out, size); return; }
    if(complex_mode == CPLX_POLAR) {
        cell_text(hypot(re->d, im->d), 6, a, sizeof a);
        cell_text(angle_of(atan2(im->d, re->d)), 6, b, sizeof b);
        snprintf(out, size, "%s\x7f\x54%s", a, b);
        return;
    }
    a[0] = 0;
    if(re->d != 0) cell_text(re->d, 6, a, sizeof a);
    cell_text(fabs(im->d), 6, b, sizeof b);
    char const *sign = im->d < 0 ? (re->d != 0 ? "-" : NEG) : (re->d != 0 ? "+" : "");
    snprintf(out, size, "%s%s%s\x7f\x50", a, sign, strcmp(b, "1") ? b : "");
}

/* Move src's items onto the end of dst */
static void append(expr_t *dst, expr_t const *src)
{
    for(int i = 0; i < src->n; i++) {
        cursor_t c = { dst, dst->n };
        m2_insert_char(&c, ' ');
        int at = dst->n - 1;
        item_t it = src->it[i];
        if(it.a) it.a = m2_copy(it.a, dst, at);
        if(it.b) it.b = m2_copy(it.b, dst, at);
        if(it.c) it.c = m2_copy(it.c, dst, at);
        if(it.d) it.d = m2_copy(it.d, dst, at);
        dst->it[at] = it;
    }
}

/* One number as the bottom line shows it: exact if it can be, else decimal */
static void show_real(value_t v, bool decimal, expr_t *out)
{
    if(decimal || !v.exact) ev_show(v, 2, out);
    else ev_show_top(v, out);
}

static void show_root(value_t re, value_t im, bool decimal, expr_t *out)
{
    if(im.d == 0) { show_real(re, decimal, out); return; }
    if(complex_mode == CPLX_POLAR) {
        value_t r = eq_number(hypot(re.d, im.d)), t = eq_number(angle_of(atan2(im.d, re.d)));
        show_real(r, true, out);
        cursor_t c = { out, out->n };
        m2_insert_string(&c, "\x7f\x54");
        expr_t *s = m2_new(NULL, 0, false);
        show_real(t, true, s);
        append(out, s);
        m2_free(s);
        return;
    }
    m2_clear(out);
    cursor_t c = { out, 0 };
    if(re.d != 0) show_real(re, decimal, out);
    c.pos = out->n;
    bool neg = im.d < 0;
    if(neg) {
        im.d = -im.d;
        for(int i = 0; i < im.n; i++) im.t[i].p = -im.t[i].p;
    }
    if(neg) m2_insert_string(&c, re.d != 0 ? "-" : NEG);
    else if(re.d != 0) m2_insert_string(&c, "+");
    if(!(fabs(im.d - 1) < 1e-12)) {
        expr_t *s = m2_new(NULL, 0, false);
        show_real(im, decimal, s);
        append(out, s);
        m2_free(s);
    }
    c.pos = out->n;
    m2_insert_string(&c, "\x7f\x50");
}

//--- Type ---------------------------------------------------------------------------

static char const *const type_names[3] = { "Simultaneous", "Polynomial", "Solver" };

/* The second tab's name, written over the one in the picture */
void eq_tab_name(char const *name)
{
    int w0 = os_text_raw_width(OSF_MENU, "Unknowns"), w = os_text_width(OSF_MENU, name);
    int wide = lang_cur ? os_text_width(OSF_MENU, "Unknowns") + 1 : w0, x = 233 + (w0 - wide) / 2;      /* V200LANG */
    eq_bar(x, at_bottom(195), x + wide - 1, at_bottom(212), OS_BLACK);
    eq_put(233 + (w0 - w) / 2, at_bottom(195), OSF_MENU, OS_WHITE, name);
}

/* TPL1: with CG100+'s extras the list goes on below Solver (x_eqx.c) and scrolls */
static int ntypes(void) { return os_extras ? 3 + XQ_NTYPES : 3; }
static int ttop;

static void draw_type(void)
{
    eq_blank();
    eq_put(0, 24, OSF_MATH, EQ_BLUE, "Equation");
    int nt = ntypes();
    if(tsel < ttop) ttop = tsel;
    if(tsel > ttop + 2) ttop = tsel - 2;
    for(int k = ttop, y = 48; k < nt && page_row(y, 48, 48, TO_TABS); k++, y += 48, page_row_end()) {
        bool s = (k == tsel);
        /* UX9: with the extras' scroll bar the lit row stops short of it, so that it shows from the first screen
           (V101FIX: list_end) */
        if(s) { eq_bar(0, y, list_end(nt > 3), y + 47, OS_BLACK);
                eq_sel(0, y, list_end(nt > 3), y + 47); }
        menu_number(y, 48, k, s);
        eq_put(MENU_X, y + 15, OSF_MENU, k >= 3 && solve_off() ? OS_OFF_INK(s) : s ? OS_WHITE : OS_BLACK, k < 3 ? type_names[k] : xq_type_name(k - 3));
        if(k < 3) part(at_right(295), y, &img_eq_icons, 0, 48 * (k + (s ? 3 : 0)), 84, 48);
        else xq_type_icon(k - 3, at_right(295), y, s);
    }
    if(nt > 3) {                        /* the Solver's scroll bar, by rows */
        int y0 = 48 + 144 * ttop / nt, y1 = 48 + 144 * (ttop + 3) / nt - 1;
        eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
        eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    }
    eq_tab_bar(TB_TYPE);
    /* the second tab's name follows the item lit (only "Unknowns" was captured) */
    if(tsel != TYPE_SIMUL) eq_tab_name(tsel == TYPE_POLY ? "Degree" : "Setup");
}

//--- Unknowns / Degree -----------------------------------------------------------------

#define NUMBERS 5               /* 2 to 6 */

/* A choice of the Degree list: a5 X^5 + a4 X^4 + dots + a0 = 0 (the OS's
   codes: its subscript 1 comes from another page than the other digits) */
static void degree_label(int n, char *out, int size)
{
    int len = 0;
    for(int k = n; k >= 0; k--) {
        if(n > 3 && k < n - 1 && k > 0) {
            if(k == n - 2) len += snprintf(out + len, size - len, "\xe6\xaa\xe6\xaa\xe6\xaa+");
            continue;
        }
        len += snprintf(out + len, size - len, k == 1 ? "a\xe5\xd1" : "a\xe7%c", 0x30 + k);
        if(k >= 1) len += snprintf(out + len, size - len, "X");
        if(k >= 2) len += snprintf(out + len, size - len, "\xe5%c", 0xc0 + k);
        if(k) len += snprintf(out + len, size - len, "+");
    }
    snprintf(out + len, size - len, "=0");
}

static void draw_number(void)
{
    table_t const *t = &tab[type];
    if(nsel < ntop) ntop = nsel;
    if(nsel > ntop + 3) ntop = nsel - 3;
    eq_blank();
    eq_put(0, 24, OSF_MATH, EQ_BLUE, type_names[type]);
    eq_put(0, 48, OSF_MATH, OS_BLACK, type == TYPE_SIMUL ? "Number of Unknowns?" : "Degree of Polynomial?");
    eq_put(0, 72, OSF_MATH, OS_BLACK, type == TYPE_SIMUL ? "Current Number" : "Current Degree");
    eq_put(324, 72, OSF_MATH, OS_BLACK, ":");
    if(t->num) {
        char s[4];
        snprintf(s, sizeof s, "%d", t->num);
        eq_put(342, 72, OSF_MATH, OS_BLACK, s);
    }
    for(int i = ntop, y = 96; i < NUMBERS && page_row(y, 24, 96, TO_TABS); i++, y += 24, page_row_end()) {
        bool s = (i == nsel);
        uint16_t fg = s ? OS_WHITE : OS_BLACK;
        if(s) { eq_bar(0, y, list_end(true), y + 23, OS_BLACK); eq_sel(0, y, list_end(true), y + 23); }     /* V101FIX */
        char label[96];
        if(type == TYPE_SIMUL) {
            snprintf(label, sizeof label, "%d", i + 2);
            eq_put(18, y, OSF_MATH, fg, label);
            eq_put(54, y, OSF_MATH, fg, "Unknowns");
        }
        else {
            degree_label(i + 2, label, sizeof label);
            eq_put(18, y, OSF_MATH, fg, label);
        }
    }
    /* four of the five in view: 76 of the track's 96 rows (it runs to the
       bottom) */
    int track = at_bottom(96);
    int y0 = 96 + track * ntop / NUMBERS, y1 = y0 + track * 4 / NUMBERS - 1;
    eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
    eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    eq_tab_bar(type == TYPE_SIMUL ? TB_UNKNOWNS : TB_DEGREE);
}

static void clear_table(table_t *t)
{
    for(int i = 0; i < EQ_MAXVAR; i++)
        for(int j = 0; j <= EQ_MAXVAR; j++) t->c[i][j] = eq_rational(0, 1);
}

/* Pick n unknowns / degree n: a new size starts from zeros, the same size
   keeps its coefficients (measured) */
static void choose_number(int n)
{
    table_t *t = &tab[type];
    if(t->num != n) {
        t->num = n;
        clear_table(t);
    }
    t->row = t->col = t->scroll = 0;
}

//--- Editor --------------------------------------------------------------------------

static char const var_letter[EQ_MAXVAR][2] = { "X", "Y", "Z", "T", "U", "V" };

static int ncols(void) { return tab[type].num + 1; }

static void header(void)
{
    char s[96];
    int len = 0, n = tab[type].num;
    if(type == TYPE_SIMUL) {
        for(int i = 0; i < n; i++)
            len += snprintf(s + len, sizeof s - len, "%s%c\xe5\xde%s", i ? "+" : "", 'a' + i, var_letter[i]);
        snprintf(s + len, sizeof s - len, "=%c\xe5\xde", 'a' + n);
    }
    else {
        for(int k = n; k >= 0; k--) {
            len += snprintf(s + len, sizeof s - len, "%sa\xe5%c", k < n ? "+" : "", 0xd0 + k);
            if(k >= 1) len += snprintf(s + len, sizeof s - len, "X");
            if(k >= 2) len += snprintf(s + len, sizeof s - len, "\xe5%c", 0xc0 + k);
        }
        snprintf(s + len, sizeof s - len, "=0");
    }
    eq_put(6, 25, OSF_MENU, EQ_BLUE, s);
}

/* A cell at x0, text row y: sign, size and the letter after it */
static void draw_cell(int x0, int y, value_t const *v, bool show_plus, bool sel, char const *after)
{
    uint16_t fg = sel ? OS_WHITE : OS_BLACK;
    if(sel) { eq_bar(x0, y - 3, x0 + 81, y + 17, OS_BLACK); eq_sel(x0, y - 3, x0 + 81, y + 17); }
    char s[24];
    cell_text(fabs(v->d), v->d < 0 ? 5 : 6, s, sizeof s);        /* (the sign is one of the six: measured) */
    if(v->d < 0) eq_put(x0, y, OSF_MENU, fg, "-");
    else if(show_plus) eq_put(x0, y, OSF_MENU, fg, "+");
    eq_put(x0 + 82 - os_text_width(OSF_MENU, s), y, OSF_MENU, fg, s);
    if(after && *after) eq_put(x0 + 83, y, OSF_MENU, OS_BLACK, after);
}

/* A side of the table; its ends are drawn when that end of it is in view */
static void bracket(int x, int y0, int y1, int dir, bool top, bool end)
{
    eq_bar(x, y0, x, y1, OS_BLACK);
    if(top) eq_bar(dir > 0 ? x : x - 6, y0, dir > 0 ? x + 6 : x, y0, OS_BLACK);
    if(end) eq_bar(dir > 0 ? x : x - 6, y1, dir > 0 ? x + 6 : x, y1, OS_BLACK);
}

/* typed / cur: the line being entered (NULL: none) */
/* A coefficient at the bottom. The OS writes 1⌟3 and a root as a decimal; CG100+ the fraction and the root themselves */
static void show_cell(value_t v, expr_t *e)
{
    if(!os_extras) { conic_cell_show(v, false, e); return; }
    bool frac = v.exact && v.n == 1 && v.t[0].s == 1 && !v.t[0].pi;
    show_real(v, !root_pi || (!os_extras && v.n && !frac), e);
    if(os_extras || plain(e)) return;
    char t[64];
    m2_to_label(e, t, sizeof t);
    m2_clear(e);
    m2_insert_string(&(cursor_t){ e, 0 }, t);
}

static void draw_editor_with(expr_t const *typed, cursor_t const *cur)
{
    table_t *t = &tab[type];
    int n = t->num;
    eq_blank();
    header();
    if(type == TYPE_SIMUL) {
        if(t->col < t->scroll) t->scroll = t->col;
        if(t->col > t->scroll + 2) t->scroll = t->col - 2;
        static int etop;
        if(t->row < etop) etop = t->row;
        if(t->row > etop + ROWS_SEEN - 1) etop = t->row - ROWS_SEEN + 1;
        if(etop > n - ROWS_SEEN) etop = n > ROWS_SEEN ? n - ROWS_SEEN : 0;
        int seen = n < ROWS_SEEN ? n : ROWS_SEEN;
        for(int k = 0; k < seen; k++) {
            int r = etop + k, y = 52 + 24 * k;
            char num[4];
            snprintf(num, sizeof num, "%d", r + 1);
            eq_put(24, y, OSF_MENU, OS_BLACK, num);
            for(int s = 0; s < 3 && t->scroll + s < ncols(); s++) {
                int j = t->scroll + s;
                char after[4] = "";
                if(j < n) snprintf(after, sizeof after, "%s%s", var_letter[j], j == n - 1 ? "=" : "");
                draw_cell(50 + (103 + FR_DR / 2) * s, y, &t->c[r][j], j > 0 && j < n,
                          r == t->row && j == t->col, after);
            }
        }
        int bottom = 52 + 24 * (seen - 1) + 14;
        bool first = etop == 0, last = etop + seen == n;
        bracket(38, 52, bottom, 1, first, last);
        if(t->scroll + 3 >= ncols()) bracket(at_right(359), 52, bottom, -1, first, last);
        else eq_put(at_right(365), 44, OSF_MENU, EQ_BLUE, "\xe6\x91");
        if(t->scroll > 0) eq_put(6, 44, OSF_MENU, EQ_BLUE, "\xe6\x90");
    }
    else {
        for(int j = 0; j <= n + 1; j++) {
            int x0 = 24 + (115 + FR_DR / 2) * (j % 3), y = 52 + 24 * (j / 3), power = n - j;
            if(j == n + 1) {
                eq_put(x0, y, OSF_MENU, OS_BLACK, "=0");
                break;
            }
            char after[8] = "";
            if(power >= 2) snprintf(after, sizeof after, "X\xe5%c", 0xc0 + power);
            else if(power == 1) snprintf(after, sizeof after, "X");
            draw_cell(x0, y, &t->c[0][j], j > 0, j == t->col, after);
        }
    }
    if(typed) {
        int w, up, down;
        m2_measure(typed, &w, &up, &down);
        eq_bar(0, at_bottom(189) - down - up - 1, FR_W - 1, at_bottom(192), OS_WHITE);
        /* (V110AUDITMATHS: with its cursor, as on the OS: it blinks, and the first look caught it off) */
        m2_no_box = true;               /* V110KEYS (measured): empty, the cursor alone */
        field_flat(typed, cur, 0, at_right(377), at_bottom(189) - down);
        m2_no_box = false;
    }
    else {
        value_t v = t->c[type == TYPE_SIMUL ? t->row : 0][t->col];
        expr_t *e = m2_new(NULL, 0, false);
        show_cell(v, e);
        draw_value(e, plain(e) ? 378 : 371);
        m2_free(e);
    }
    eq_tab_bar(TB_EDITOR);
}

static void draw_editor(void) { draw_editor_with(NULL, NULL); }

static void editor_next(void)
{
    table_t *t = &tab[type];
    if(t->col + 1 < ncols()) t->col++;
    else if(type == TYPE_SIMUL && t->row + 1 < t->num) { t->row++; t->col = 0; }
}

static bool go_home;

/* The value of a typed line; Ans is left as it was */
static int evaluate(expr_t const *e, value_t *out)
{
    char ascii[200];
    sh_ascii(e, ascii, sizeof ascii);
    value_t keep = ev_ans;
    expr_t *res = m2_new(NULL, 0, false);
    int rc = ev_line(ascii, res);
    m2_free(res);
    if(rc == EV_OK) {
        *out = ev_ans;
        out->dec = sh_decimal(e);
        if(out->im) rc = EV_NONREAL;
    }
    ev_ans = keep;
    return rc;
}

/* (UX8: the VARIABLE and CATALOG keys go through field_type, catalog.h, which dims the
   whole frame as this app's popups do) */

/* The line being typed, behind the popup */
static expr_t const *typing_e;
static cursor_t const *typing_c;
static void draw_typing(void) { draw_editor_with(typing_e, typing_c); }

/* Type into the selected cell. first: the key already pressed, or -1 to
   edit the present value (Tools > Edit). K_VARIABLE: the menu opens over the
   editor and a pick starts the line with that name (measured) */
static void eq_save(void);       /* V110DAILY: before a value is stored (below) */
static bool tools_next;             /* APPFIX: TOOLS ended the typing (+ on): the screen's TOOLS next */
/* V110AUDITMATHS: with + off a coefficient is typed on one line, as on the OS (1⌟3, √(2) */
static bool cell_type(cursor_t *c, int k, void (*behind)(void))
{
    return !os_extras ? flat_type(c, k, behind) : behind ? field_type(c, k, behind) : keypad_type(c, k);
}
static void edit_cell(int first)
{
    table_t *t = &tab[type];
    value_t *v = &t->c[type == TYPE_SIMUL ? t->row : 0][t->col];
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    /* the line as it was filled in: left unchanged, the cell keeps its value
       to full precision (a fraction stays a fraction) */
    char before[200] = "";
    typing_e = e;
    typing_c = &c;
    if(field_popup_key(first)) {
        /* UX8: CATALOG and VARIABLE open over the editor, as on the OS (tests/ux8_ref) */
        field_type(&c, first, draw_editor);
        if(m2_empty(e)) { m2_free(e); return; }
    }
    else if(first >= 0) {
        cell_type(&c, first, NULL);
        if(!os_extras && m2_empty(e)) { m2_free(e); return; }       /* V110KEYS (measured): a key that types nothing starts nothing */
    }
    else {                                  /* (V110AUDITMATHS, measured: 0 too, the cursor before the value) */
        if(!os_extras) conic_cell_show(*v, true, e);
        else show_cell(*v, e);
        c.pos = 0;
        sh_ascii(e, before, sizeof before);
    }
    while(1) {
        draw_editor_with(e, &c);
        dupdate();
        int k = key_wait();
        tools_next = k == K_TOOLS && os_extras;     /* APPFIX: TOOLS while typing: as EXE, then the TOOLS menu */
        if(tools_next) k = K_EXE;
        if(k == K_EXE || k == K_OK || ((k == K_UP || k == K_DOWN) && !cell_type(&c, k, NULL))) {
            if(m2_empty(e)) {           /* V110KEYS (measured): EXE leaves the cell as it is and goes on; UP and DOWN stay */
                if(os_extras) break;
                if(k == K_UP || k == K_DOWN) continue;
                editor_next();
                break;
            }
            char now[200];
            sh_ascii(e, now, sizeof now);
            if(!before[0] || strcmp(now, before)) {
                value_t r;
                int rc = evaluate(e, &r);
                if(rc != EV_OK) {
                    /* V110AUDITMATHS (measured): the line behind it, then the cursor where the reading stopped, in view */
                    eq_error(ev_message(rc), NULL, draw_typing);
                    sh_err_cursor(&c, e);
                    continue;
                }
                eq_save();
                *v = r;
            }
            if(k == K_EXE || k == K_OK) editor_next();
            else if(type == TYPE_SIMUL)
                t->row = (t->row + (k == K_UP ? t->num - 1 : 1)) % t->num;
            break;
        }
        if(k == K_UP || k == K_DOWN) continue;
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        /* APPFIX: with the + on, SETTINGS opens over the cell being typed (Casio's ignores it) */
        if(k == K_SETTINGS && os_extras) { settings_app(SA_EQUATION, draw_typing); continue; }
        cell_type(&c, k, draw_typing);          /* UX8: the one field editor (catalog.h) */
    }
    m2_free(e);
}

//--- Solving ---------------------------------------------------------------------------

/* V110AUDITMATHS: coefficients with a root or pi: the same elimination on exact values, so the answer is -√2/2 as on the OS
   and not only -0.7071. g: where the general solution goes, or NULL. -1: they do not stay exact (eq_linear's decimals then) */
static int linear_surd(value_t const m[][EQ_MAXVAR + 1], int n, value_t *x, value_t (*g)[EQ_MAXVAR + 1])
{
    bool root = false;
    for(int i = 0; i < n; i++)
        for(int j = 0; j <= n; j++) {
            if(!m[i][j].exact) return -1;
            for(int k = 0; k < m[i][j].n; k++) root |= m[i][j].t[k].s != 1 || m[i][j].t[k].pi;
        }
    if(!root) return -1;
    value_t (*a)[EQ_MAXVAR + 1] = malloc(EQ_MAXVAR * sizeof *a);
    if(!a) return -1;
    memcpy(a, m, n * sizeof *a);
    int rank = 0, pivot[EQ_MAXVAR], rc = EQ_OK;
    for(int col = 0; col < n && rank < n; col++) {
        int piv = rank;
        while(piv < n && !a[piv][col].n) piv++;
        if(piv == n) continue;
        value_t lead = a[piv][col];
        for(int j = 0; j <= n; j++) {
            value_t t = a[piv][j];
            a[piv][j] = a[rank][j];
            a[rank][j] = ev_div(t, lead);
            if(!a[rank][j].exact) { free(a); return -1; }
        }
        for(int i = 0; i < n; i++) {
            if(i == rank || !a[i][col].n) continue;
            value_t f = a[i][col];
            for(int j = 0; j <= n; j++) {
                a[i][j] = ev_sub(a[i][j], ev_mul(f, a[rank][j]));
                if(!a[i][j].exact) { free(a); return -1; }
                if(!a[i][j].n) a[i][j].d = 0;
            }
        }
        pivot[rank++] = col;
    }
    for(int i = rank; i < n; i++) {
        if(a[i][n].n) { free(a); return EQ_NONE; }
        rc = EQ_INFINITE;
    }
    if(rc == EQ_OK) for(int i = 0; i < n; i++) x[i] = a[i][n];
    else if(g) {
        for(int i = 0; i < n; i++)
            for(int j = 0; j <= n; j++) g[i][j] = eq_rational(i == j, 1);
        for(int r = 0; r < rank; r++) {
            g[pivot[r]][pivot[r]] = eq_rational(0, 1);
            for(int j = pivot[r] + 1; j <= n; j++) g[pivot[r]][j] = j < n ? ev_sub(eq_rational(0, 1), a[r][j]) : a[r][j];
        }
    }
    free(a);
    return rc;
}

/* sqrt(D) exactly, where D is a fraction or a + b√s that is the square of such a sum: √(9-4√2) = 2√2-1 */
static value_t exact_sqrt(value_t D)
{
    if(D.n < 2) return D.n && (D.t[0].s != 1 || D.t[0].pi) ? eq_number(sqrt(D.d)) : ev_sqrt(D);
    int u = D.t[0].s == 1 ? 0 : 1;
    if(D.n > 2 || D.t[u].s != 1 || D.t[0].pi || D.t[1].pi) return eq_number(sqrt(D.d));
    value_t a = eq_rational(D.t[u].p, D.t[u].q), b = ev_sub(D, a), half = eq_rational(1, 2);
    value_t N = ev_sub(ev_mul(a, a), ev_mul(b, b));
    if(!N.exact || N.d < 0) return eq_number(sqrt(D.d));
    value_t r = ev_sqrt(N), p = ev_mul(ev_add(a, r), half), q = ev_mul(ev_sub(a, r), half);
    if(!r.exact || r.n != 1 || r.t[0].s != 1 || p.d < 0 || q.d < 0) return eq_number(sqrt(D.d));
    p = ev_sqrt(p);
    q = ev_sqrt(q);
    return D.t[!u].p > 0 ? ev_add(p, q) : ev_sub(p, q);
}

/* V110AUDITMATHS: a quadratic with a root or pi in it, by the formula on exact values: x²-2√3x-1=0 is 2+√3 as on the OS (it was
   3.7320 only, and a repeated root's discriminant 1E-15). false: it does not stay exact (eq_poly's decimals stand) */
static bool quad_surd(value_t const *c, eqpoly_t *out)
{
    for(int i = 0; i < 3; i++) if(!c[i].exact) return false;
    value_t D = ev_sub(ev_mul(c[1], c[1]), ev_mul(eq_rational(4, 1), ev_mul(c[0], c[2])));
    if(!D.exact) return false;
    if(!D.n) D.d = 0;
    out->disc = D;
    value_t two = ev_mul(eq_rational(2, 1), c[0]), mid = ev_div(ev_sub(eq_rational(0, 1), c[1]), two);
    value_t A = D, z = eq_rational(0, 1);
    if(D.d < 0) A = ev_sub(z, D);
    value_t s = ev_div(exact_sqrt(A), two);
    if(s.d < 0) s = ev_sub(z, s);
    if(!mid.exact || !s.exact) return false;
    eqroot_t *r = out->r;
    if(!D.n) { out->n = 1; r[0] = (eqroot_t){ mid, z, 2 }; }
    else {
        out->n = 2;
        for(int i = 0; i < 2; i++) {
            value_t t = i ? ev_sub(z, s) : s;
            r[i] = D.d < 0 ? (eqroot_t){ mid, t, 1 } : (eqroot_t){ ev_add(mid, t), z, 1 };
            if(!r[i].re.exact) return false;
            if(!r[i].re.n) r[i].re.d = 0;
        }
    }
    return true;
}

/* V110AUDITMATHS: the general solution's lines, as the OS writes them: the constant, then the free
   variables; exact, else as a table cell */
static bool general_lines(table_t const *t, int n)
{
    value_t (*g)[EQ_MAXVAR + 1] = malloc(EQ_MAXVAR * sizeof *g);
    if(!g) return false;
    if(linear_surd((value_t const (*)[EQ_MAXVAR + 1])t->c, n, NULL, g) < 0)
        eq_general((value_t const (*)[EQ_MAXVAR + 1])t->c, n, g);
    for(int i = 0; i < n; i++) {
        expr_t *e = res_line[i];
        if(e) m2_clear(e);
        else e = res_line[i] = m2_new(NULL, 0, false);
        cursor_t c = { e, 0 };
        m2_insert_string(&c, var_letter[i]);
        m2_insert_string(&c, "=");
        int start = e->n;
        for(int k = 0; k <= n; k++) {
            int j = k ? k - 1 : n;              /* the constant first */
            value_t v = g[i][j];
            if(v.d == 0) continue;
            expr_t *s = m2_new(NULL, 0, false);
            value_t p = v;
            if(v.d < 0) {
                p.d = -p.d;
                for(int q = 0; q < p.n; q++) p.t[q].p = -p.t[q].p;
            }
            c.pos = e->n;
            if(v.d < 0) m2_insert_string(&c, e->n > start ? "-" : NEG);
            else if(e->n > start) m2_insert_string(&c, "+");
            if(j == n || fabs(p.d - 1) > 1e-12) {
                bool cell = !p.exact;               /* a decimal, or a long number, as a table cell has it (measured) */
                if(p.exact) {
                    show_real(p, false, s);
                    cell = true;
                    for(int q = 0; q < s->n; q++) if(s->it[q].kind != IT_CHAR) cell = false;
                    if(s->n <= 6) cell = false;
                }
                if(cell) {
                    char num[32];
                    vars_element_text(p.d, num, sizeof num);
                    cursor_t sc = { s, 0 };
                    m2_clear(s);
                    m2_insert_string(&sc, num);
                }
                append(e, s);
            }
            m2_free(s);
            c.pos = e->n;
            if(j < n) m2_insert_string(&c, var_letter[j]);
        }
        if(e->n == start) m2_insert_string(&c, "0");
    }
    free(g);
    return true;
}

static void solve(void)
{
    table_t const *t = &tab[type];
    int n = t->num, rc, how;
    res_dec = false;
    if(type == TYPE_SIMUL) {
        work_begin();                       /* V200STOP */
        rc = linear_surd((value_t const (*)[EQ_MAXVAR + 1])t->c, n, sol, NULL);
        if(rc < 0) rc = eq_linear((value_t const (*)[EQ_MAXVAR + 1])t->c, n, sol);
        for(int i = 0; i < n; i++) for(int j = 0; j <= n; j++) res_dec |= !t->c[i][j].exact;
        if(rc == EQ_INFINITE && !general_lines(t, n)) rc = EQ_MATH;
        if((how = work_end())) { work_break(how, draw_editor); return; }
        if(rc == EQ_MATH) { eq_error("Math ERROR", NULL, draw_editor); return; }
        res_kind = rc;
        res_roots = res_rows = rc == EQ_NONE ? 1 : n;
        res_complex = false;
    }
    else {
        work_begin();
        rc = eq_poly(t->c[0], n, &poly);
        if((how = work_end())) { work_break(how, draw_editor); return; }
        if(rc != EQ_OK) { eq_error("Math ERROR", NULL, draw_editor); return; }
        bool root = false;
        for(int i = 0; i <= n; i++)
            for(int k = 0; t->c[0][i].exact && k < t->c[0][i].n; k++) root |= t->c[0][i].t[k].s != 1 || t->c[0][i].t[k].pi;
        if(n == 2 && root) {
            eqpoly_t *q = malloc(sizeof *q);
            if(q) {
                *q = poly;
                if(quad_surd(t->c[0], q)) poly = *q;
                free(q);
            }
        }
        res_kind = EQ_OK;
        res_roots = 0;
        res_complex = false;
        for(int i = 0; i < poly.n; i++) {
            bool real = poly.r[i].im.d == 0;
            if(!real && complex_mode == CPLX_REAL) continue;
            if(!real) res_complex = true;
            res_index[res_roots++] = i;
        }
        if(!res_roots) {
            eq_error("No Real Roots.", poly.has_disc ? "\xe5\x43 is negative." : NULL, draw_editor);
            return;
        }
        res_rows = res_roots + (poly.has_disc ? 1 : 0);
    }
    res_sel = res_top = res_y = 0;
    res_decimal = res_dec;
    screen = SCR_RESULT;
}

//--- Result ----------------------------------------------------------------------------

static void row_value(int i, value_t *re, value_t *im, int *mult)
{
    *im = eq_rational(0, 1);
    *mult = 1;
    if(type == TYPE_SIMUL) *re = sol[i];
    else if(i < res_roots) {
        eqroot_t const *r = &poly.r[res_index[i]];
        *re = r->re;
        *im = r->im;
        *mult = r->mult;
    }
    else *re = poly.disc;
}

static int width_of(expr_t const *e)
{
    int w, up, down;
    m2_measure(e, &w, &up, &down);
    return w;
}

/* The selected value at the bottom right. A complex one too wide for the
   screen goes to decimals, then onto two lines (not captured) */
static void draw_detail(value_t re, value_t im, bool decimal)
{
    expr_t *e = m2_new(NULL, 0, false);
    show_root(re, im, decimal, e);
    if(width_of(e) > FR_W && !decimal) show_root(re, im, true, e);
    if(width_of(e) > FR_W && im.d != 0 && complex_mode == CPLX_POLAR) {
        value_t r = eq_number(hypot(re.d, im.d)), t = eq_number(angle_of(atan2(im.d, re.d)));
        show_real(t, true, e);
        cursor_t c = { e, 0 };
        m2_insert_string(&c, "\x7f\x54");
        draw_value(e, 384);
        show_real(r, true, e);
        m2_draw(e, FR_W - width_of(e), at_bottom(144), NULL);
    }
    else if(width_of(e) > FR_W && im.d != 0 && re.d != 0 && complex_mode == CPLX_RECT) {
        show_root(eq_rational(0, 1), im, true, e);
        if(im.d > 0) {
            cursor_t c = { e, 0 };
            m2_insert_string(&c, "+");
        }
        draw_value(e, 384);
        expr_t *top = m2_new(NULL, 0, false);
        show_real(re, true, top);
        m2_draw(top, FR_W - width_of(top), at_bottom(144), NULL);
        m2_free(top);
    }
    /* measured: plain numbers end at 384, fractions and roots at 377 */
    else draw_value(e, plain(e) ? 384 : 377);
    m2_free(e);
}

/* V1SMALL (Sayer 8 Dec: "show repeated roots and how many times each repeats, e.g.
   x = 2 (repeated, x2)"): CG100+'s extras say Casio's magenta "×2" in words, on a line
   under the table: the lit root if it repeats, else the first that does, exact or
   decimal as the value at the bottom right is (FORMAT). Nothing when no root repeats.
   top: the row under the table. Drawn only where it clears the value below it. */
static void repeat_line(int top)
{
    int pick = -1;
    if(res_sel < res_roots && poly.r[res_index[res_sel]].mult > 1) pick = res_sel;
    for(int i = 0; i < res_roots && pick < 0; i++)
        if(poly.r[res_index[i]].mult > 1) pick = i;
    if(pick < 0) return;
    value_t re, im;
    int mult;
    row_value(pick, &re, &im, &mult);
    char words[24];
    snprintf(words, sizeof words, "(repeated, \xa9%d)", mult);
    int ww = os_text_width(OSF_MENU, words);

    /* the lit value at the bottom right (draw_detail): the line stays clear of it, above
       it or to its left; a two-line value (from row 144) may be as wide as the frame */
    value_t lre, lim;
    int lm;
    row_value(res_sel, &lre, &lim, &lm);
    expr_t *d = m2_new(NULL, 0, false);
    show_root(lre, lim, res_decimal || !root_pi, d);
    int dw, dup, ddown;
    m2_measure(d, &dw, &dup, &ddown);
    m2_free(d);
    bool two = dw > FR_W && lim.d != 0;
    int dtop = two ? at_bottom(144) - dup : at_bottom(189) - ddown - dup;
    int dleft = two ? 0 : at_right(377) - dw;

    /* "x=" and the root in the maths font, exact as the value below is; if that
       does not fit, its decimal */
    expr_t *e = m2_new(NULL, 0, false);
    bool decimal = res_decimal || !root_pi;
    for(;;) {
        m2_clear(e);
        cursor_t c = { e, 0 };
        m2_insert_string(&c, "\x90=");        /* the XTT key's x */
        expr_t *v = m2_new(NULL, 0, false);
        show_root(re, im, decimal, v);
        append(e, v);
        m2_free(v);
        int w, up, down;
        m2_measure(e, &w, &up, &down);
        int x0 = 14 + w + 8 + ww <= FR_W - 6 ? 14 : 4;      /* under the X1 labels, or nearer the edge */
        int right = x0 + w + 8 + ww;
        bool clear = top + up + down <= dtop - 4 || (!two && right <= dleft - 8);
        if(right <= FR_W - 2 && top + up + down <= at_bottom(190) && clear) {
            m2_draw(e, x0, top + up, NULL);
            eq_put(x0 + w + 8, top + up + 2, OSF_MENU, OS_BLACK, words);
            break;
        }
        if(decimal) break;              /* no room even for the decimal: Casio's x2 says it */
        decimal = true;
    }
    m2_free(e);
}

/* V110AUDITMATHS: Simultaneous without one solution (measured): the words in the maths font; the general
   solution's rows from 96 at x 18, a fraction's row as tall as it is, scrolling by pixels */
#define LINES_Y lines_y
static int lines_y = 96;             /* V200LANG: 72 where the words are one line (French) */
static int line_height(int i)
{
    int w, up, down;
    m2_measure(res_line[i], &w, &up, &down);
    expr_t const *e = res_line[i];
    bool zero = e->n == 3 && e->it[2].kind == IT_CHAR && e->it[2].code == '0';      /* V110KEYS (measured): "X=0" is a row taller */
    return up + down + 3 + ((!i && up + down > 21) || zero);  /* the last row of it stays white; the first row starts one lower (V110KEYS: only where it has a fraction) */
}
static void draw_lines(void)
{
    lines_y = *TR("Many Solutions") ? 96 : 72;
    int room = at_bottom(192) - LINES_Y, all = 0, y0 = 0;
    for(int i = 0; i < res_rows; i++) {
        if(i == res_sel) y0 = all;
        all += line_height(i);
    }
    int y1 = y0 + line_height(res_sel);
    if(y1 > res_y + room) res_y = y1 - room;
    if(y0 < res_y) res_y = y0;
    int y = LINES_Y - res_y;
    for(int i = 0; i < res_rows; i++) {
        int w, up, down;
        m2_measure(res_line[i], &w, &up, &down);
        bool s = i == res_sel;
        int h = line_height(i);
        if(y + h > LINES_Y && y < LINES_Y + room) {
            int a = y < LINES_Y ? LINES_Y : y, b = y + h - 2;
            if(b > LINES_Y + room - 1) b = LINES_Y + room - 1;
            if(s) { eq_bar(0, a, list_end(true), b, OS_BLACK); eq_sel(0, a, list_end(true), b); }
            bool low = m2_lower;
            m2_lower = false;               /* (X, Y, Z in capitals, as on the editor) */
            m2_draw_color(res_line[i], 18, y + up, s ? OS_WHITE : OS_BLACK);
            m2_lower = low;
        }
        y += h;
    }
    eq_bar(0, 24, FR_W - 1, LINES_Y - 1, OS_WHITE);
    if(all >= room) {
        int a = LINES_Y + room * res_y / all, b = a + room * room / all - 1;
        eq_bar(LIST_SB_X, a, LIST_SB_X, b, OS_BLACK);
        eq_bar(LIST_SB_X - 1, a + 1, LIST_SB_X + 1, b - 1, OS_BLACK);
    }
    eq_put(0, 48, OSF_MATH, OS_BLACK, "Infinitely");
    eq_put(0, 72, OSF_MATH, OS_BLACK, "Many Solutions");
}

static bool work_offered(void);
static void draw_result(void)
{
    eq_blank();
    if(res_kind != EQ_OK) {
        if(res_kind == EQ_INFINITE) draw_lines();
        else eq_put(0, 72, OSF_MATH, OS_BLACK, "No Solution");
        header();
        eq_tab_bar(TB_RESULT);
        return;
    }
    header();
    int x1 = res_complex ? 218 : 122;
    if(res_sel < res_top) res_top = res_sel;
    if(res_sel > res_top + ROWS_SEEN - 1) res_top = res_sel - ROWS_SEEN + 1;
    int seen = res_rows < ROWS_SEEN ? res_rows : ROWS_SEEN;
    for(int line = 0; line < seen; line++) {
        int i = res_top + line, y = 54 + 24 * line, mult;
        value_t re, im;
        row_value(i, &re, &im, &mult);
        if(type == TYPE_SIMUL) eq_put(26, y, OSF_MENU, OS_BLACK, var_letter[i]);
        else if(i < res_roots) {
            char s[8];
            snprintf(s, sizeof s, "X%d", i + 1);
            eq_put(14, y, OSF_MENU, OS_BLACK, s);
        }
        else eq_put(26, y, OSF_MENU, OS_BLACK, "\xe5\x43");
        bool s = (i == res_sel);
        if(s) { eq_bar(51, y - 3, x1, y + 17, OS_BLACK); eq_sel(51, y - 3, x1, y + 17); }
        char text[48];
        root_text(&re, &im, text, sizeof text);
        eq_put(x1 + 1 - os_text_width(OSF_MENU, text), y, OSF_MENU, s ? OS_WHITE : OS_BLACK, text);
        /* a repeated root: "x3" in magenta right of the table (placed from
           the manual's figure; not captured) */
        if(mult > 1) {
            char m[8];
            snprintf(m, sizeof m, "%d", mult);
            eq_put(x1 + 22, y, OSF_MENU, 0xf81f, "\xa9");        /* V110AUDITMATHS: measured now (cgemu) */
            eq_put(x1 + 34, y, OSF_MENU, 0xf81f, m);
        }
    }
    int bottom = 54 + 24 * (seen - 1) + 12;
    if(os_extras && type != TYPE_SIMUL) repeat_line(54 + 24 * seen + 6);
    bracket(39, 54, bottom, 1, res_top == 0, res_top + seen == res_rows);
    bracket(x1 + 7, 54, bottom, -1, res_top == 0, res_top + seen == res_rows);

    value_t re, im;
    int mult;
    row_value(res_sel, &re, &im, &mult);
    draw_detail(re, im, res_decimal || !root_pi);
    if(work_offered()) {                /* (as on the Solver's result) */
        int w = os_text_width(OSF_MENU, "TOOLS: Working");
        if(at_right(377) - w > 192) eq_put(at_right(377) - w, 24, OSF_MENU, 0x7bef, "TOOLS: Working");
    }
    eq_tab_bar(TB_RESULT);
}

//--- Working ------------------------------------------------------------------------------
/* V200UX: TOOLS > Show Working on Polynomial's result, as on the Solver's and on an answer in Calculate: solve()'s lines for the
   coefficients typed. Worked out when it is asked for. CRITCALCFIX: Simultaneous too, with two or three unknowns: simult()'s lines */
#include "cas.h"
extern char working_title[48];
void working_view(expr_t const *q, expr_t *const *work, int nwork);     /* calc.c */
static bool work_offered(void) { return os_extras && (type == TYPE_POLY || type == TYPE_SIMUL) && res_kind == EQ_OK && !res_complex && tab[type].num <= 3; }

/* the least whole number that clears the coefficients' fractions and decimals (1: none to clear, or roots and pi) */
static int clears(value_t const *c, int n)
{
    for(int m = 1; m <= 1000; m++) {
        int i = 0;
        while(i <= n && fabs(c[i].d * m - round(c[i].d * m)) < 1e-9 * m) i++;
        if(i > n) return m;
    }
    return 1;
}
/* the equation times m: for solve() ("(2)x^(2)+(-3)x+(1)") and as it is shown (2x²-3x+1=0) */
static expr_t *poly_line(int m, char *t, int size)
{
    static char const *const power[4] = { "", "x", "x^(2)", "x^(3)" };
    int const n = tab[type].num;
    int len = 0;
    expr_t *e = m2_new(NULL, 0, false);
    for(int i = 0; e && i <= n && len < size; i++) {
        char v[80] = "0";
        value_t const c = tab[type].c[0][i];
        ev_show(c, c.exact ? 1 : 2, e);
        m2_to_ascii(e, v, sizeof v);
        len += snprintf(t + len, size - len, "%s%d*(%s)%s", i ? "+" : "", m, v, power[n - i]);
    }
    if(!e || len >= size) { m2_free(e); return NULL; }
    cas_reset();
    cx p = cas_parse(t);
    if(p && !cas_error) p = cas_expand(p);
    if(!p || cas_error) { m2_free(e); return NULL; }
    m2_clear(e);
    cas_show(p, e);
    m2_insert_string(&(cursor_t){ e, e->n }, "=0");
    return e;
}
/* Simultaneous: "simult(1*(1)*x+1*(1)*Y=1*(3),...)" into t, and the equations as they are shown */
static expr_t *simul_line(char *t, int size)
{
    table_t const *g = &tab[type];
    int len = snprintf(t, size, "simult(");
    expr_t *e = m2_new(NULL, 0, false), *one = m2_new(NULL, 0, false);
    bool ok = e && one;
    for(int r = 0; ok && r < g->num; r++) {
        int const from = len, m = clears(g->c[r], g->num);
        for(int j = 0; j <= g->num && len < size; j++) {
            char v[80] = "0";
            value_t const c = g->c[r][j];
            m2_clear(one);
            ev_show(c, c.exact ? 1 : 2, one);
            m2_to_ascii(one, v, sizeof v);
            len += snprintf(t + len, size - len, "%s%d*(%s)%s%s", !j ? "" : j == g->num ? "=" : "+", m, v, j < g->num ? "*" : "", j == g->num ? "" : j ? var_letter[j] : "x");
        }
        ok = len < size - 2;
        if(!ok) break;
        cas_reset();
        cx q = cas_parse(t + from);
        ok = q && !cas_error && c_type(q) == C_REL;
        if(!ok) break;
        m2_clear(one);
        cas_show(c_rel(R_EQ, cas_expand(c_arg(q, 0)), c_arg(q, 1)), one);
        if(r) m2_insert_string(&(cursor_t){ e, e->n }, ", ");
        append(e, one);
        t[len++] = r + 1 < g->num ? ',' : ')';
        t[len] = 0;
    }
    m2_free(one);
    if(!ok) { m2_free(e); return NULL; }
    return e;
}
/* "x=3 or x=2" */
static expr_t *roots_line(void)
{
    expr_t *e = m2_new(NULL, 0, false), *v = m2_new(NULL, 0, false);
    for(int i = 0; e && v && i < res_roots; i++) {
        value_t re, im;
        int mult;
        row_value(i, &re, &im, &mult);
        show_real(re, false, v);
        m2_insert_string(&(cursor_t){ e, e->n }, i ? " or \x90=" : "\x90=");
        append(e, v);
    }
    m2_free(v);
    return e;
}
static void show_work(void)
{
    char cmd[420], whole[420];
    int const m = clears(tab[type].c[0], tab[type].num);
    expr_t *q = NULL, *first = NULL, *out = m2_new(NULL, 0, false);
    int code = EV_OK, n = 0, how;
    bool const keep = cas_keep_ans;
    value_t const ans = ev_ans;
    cas_keep_ans = true;
    work_begin();
    bool const simul = type == TYPE_SIMUL;
    bool ok = out && cas_here() && (q = simul ? simul_line(cmd, sizeof cmd) : poly_line(1, cmd + 6, sizeof cmd - 12));
    cas_work_lower = m2_lower;              /* CRITCALCFIX: y, as in the row above it */
    if(ok && simul) ok = cas_line(cmd, out, &code) && code == EV_OK;
    else if(ok && m > 1 && (first = poly_line(m, whole, sizeof whole - 12))) memcpy(cmd + 6, whole, strlen(whole) + 1);
    if(ok && !simul) {
        memcpy(cmd, "solve(", 6);
        strcat(cmd, "=0,x)");
        ok = cas_line(cmd, out, &code) && code == EV_OK;
    }
    cas_work_lower = false;
    how = work_end();
    cas_keep_ans = keep;
    ev_ans = ans;
    expr_t **row = ok && !how ? malloc((cas_work_nrows + 2) * sizeof *row) : NULL;
    if(how) work_break(how, draw_result);
    else if(!row) popup_message("Memory ERROR", NULL, draw_result);
    else {
        if(first) {                     /* "×2: x²-6x+2=0" */
            char t[12];
            snprintf(t, sizeof t, "\xa9%d: ", m);
            m2_insert_string(&(cursor_t){ first, 0 }, t);
            row[n++] = first;
            first = NULL;
        }
        for(int i = 0; i < cas_work_nrows; i++) row[n++] = cas_work_rows[i];
        cas_work_nrows = 0;
        /* (solve() ends a quadratic with its roots itself: "x = 2 or x = 3") */
        char last[24] = "";
        if(n) m2_to_linear(row[n - 1], last, sizeof last);
        if(!simul && strncmp(last, "x = ", 4) && strncmp(last, "\x90 = ", 4) && (row[n] = roots_line())) n++;
        snprintf(working_title, sizeof working_title, simul ? "Working: Simultaneous" : "Working: Polynomial");
        working_view(q, row, n);
        working_title[0] = 0;
    }
    for(int i = 0; i < n; i++) m2_free(row[i]);
    free(row);
    for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    m2_free(q);
    m2_free(first);
    m2_free(out);
}

//--- Menus -------------------------------------------------------------------------------

/* The OS's list popup with its whole frame, as in Distribution */
static int menu(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void))
{
    popup_whole_frame = true;
    int r = popup_list(title, items, n, sel, behind);
    popup_whole_frame = false;
    return r;
}

/* V110DAILY: Undo / Redo on the coefficients (undo.c): the table of the type open, with its cursor */
#include "undo.h"
static void *equ_snap(int *size)
{
    table_t *d = malloc(sizeof *d);
    if(d) { *d = tab[type]; *size = sizeof *d; }
    return d;
}
static void equ_put(void const *d, int size) { (void)size; tab[type] = *(table_t const *)d; }
static undo_grid_t const eq_undo = { equ_snap, equ_put, 0 };
static void eq_save(void) { undo_grid_save(&eq_undo); }
/* APPFIX: the Solver's line being typed opens these too (solver.c) */
void eq_settings(void (*behind)(void)) { settings_app(SA_EQUATION, behind); }
/* ... and TOOLS there ends the line as EXE, then opens the Solver's TOOLS (eq_run) */
void eq_tools_next(void) { tools_next = true; }

static void delete_all(void)
{
    static char const *const yes[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;                 /* (measured) */
    int r = popup_ask("Delete All?", yes, 2, draw_editor);
    popup_ask_title_y = 45;
    if(r == 0) {
        undo_grid_save(&eq_undo);           /* V110DAILY */
        clear_table(&tab[type]);
        tab[type].row = tab[type].col = tab[type].scroll = 0;
    }
}

static void editor_tools(void)
{
    /* HOMES2: Polynomial's extra tools (CG100+ extras only), on the coefficients typed */
    static popitem_t const tools[5] = { { "Edit", NULL, 0 }, { "Delete All", NULL, 0 },
        { "Divide", NULL, POP_CHEVRON }, { "Factor Theorem", NULL, 0 }, { "Root Patterns", NULL, POP_CHEVRON } };
    popitem_t t[5];
    memcpy(t, tools, sizeof t);
    if(os_extras && type == TYPE_POLY && solve_off()) for(int i = 2; i < 5; i++) t[i].flags |= POP_OFF;
    int r = menu("Tools", t, os_extras && type == TYPE_POLY ? 5 : 2, 0, draw_editor);
    if(r >= 2) {
        if(xq_poly(r - 2, tab[type].c[0], tab[type].num, draw_editor)) go_home = true;
        return;
    }
    if(r == 0) edit_cell(-1);
    if(r == 1) delete_all();
}

//--- Keys -------------------------------------------------------------------------------

static bool forward(int k) { return k == K_OK || k == K_EXE || k == K_NEXTTAB; }

static void open_type(void)
{
    if(tsel >= 3) { if(xq_run(tsel - 3, draw_type)) go_home = true; return; }
    type = tsel;
    if(type == TYPE_SOLVER) {
        solver_open();
        screen = SCR_SOLVER;
    }
    else {
        screen = SCR_NUMBER;
        nsel = ntop = 0;
    }
}

static void key_type(int k)
{
    if(k == K_TOOLS && os_extras) { bool x_formula_menu(void (*)(void)); go_home = x_formula_menu(draw_type); }
    if(k == K_UP) tsel = list_step(k, tsel, ntypes());
    if(k == K_DOWN) tsel = list_step(k, tsel, ntypes());
    int at = menu_num_key(k, ntypes());
    if(at >= 0) tsel = at;
    if(at >= 0 || forward(k)) open_type();
}

static void key_number(int k)
{
    if(k == K_UP) nsel = list_step(k, nsel, NUMBERS);
    if(k == K_DOWN) nsel = list_step(k, nsel, NUMBERS);
    if(k == K_BACK || k == K_PREVTAB) screen = SCR_TYPE;
    if(forward(k)) {
        choose_number(nsel + 2);
        screen = SCR_EDITOR;
    }
}

static void key_editor(int k)
{
    table_t *t = &tab[type];
    if(k == K_BACK || k == K_PREVTAB) {
        screen = SCR_NUMBER;
        nsel = t->num - 2;
        return;
    }
    if(k == K_NEXTTAB || k == K_OK) { solve(); return; }
    if(k == K_UNDO || k == K_REDO) { undo_grid(&eq_undo, k); return; }        /* V110DAILY */
    /* INP1: EXE with nothing typed solves, from any cell, as on the OS (a typed
       value and EXE goes on to the next cell: edit_cell) */
    if(k == K_EXE) { solve(); return; }
    if(type == TYPE_SIMUL) {
        if(k == K_UP) t->row = list_step(k, t->row, t->num);
        if(k == K_DOWN) t->row = list_step(k, t->row, t->num);
        /* V110AUDITMATHS (measured): LEFT and RIGHT go on to the row before or after, and round the ends */
        if(k == K_LEFT || k == K_RIGHT) {
            int all = t->num * ncols(), at = t->row * ncols() + t->col;
            at = (at + (k == K_LEFT ? all - 1 : 1)) % all;
            t->row = at / ncols();
            t->col = at % ncols();
        }
    }
    else {
        int all = ncols(), rows = (all + 2) / 3;
        if(k == K_LEFT) t->col = (t->col + all - 1) % all;
        if(k == K_RIGHT) t->col = (t->col + 1) % all;
        if(k == K_UP || k == K_DOWN) {          /* the last row can be short: its last cell */
            int r = (t->col / 3 + (k == K_UP ? rows - 1 : 1)) % rows;
            t->col = 3 * r + t->col % 3;
            if(t->col >= all) t->col = all - 1;
        }
    }
    if(k == K_PGUP || k == K_PGDOWN) {          /* V110AUDITMATHS (measured): the first cell, the last */
        t->row = k == K_PGDOWN && type == TYPE_SIMUL ? t->num - 1 : 0;
        t->col = k == K_PGDOWN ? ncols() - 1 : 0;
    }
    if(k == K_TOOLS) editor_tools();
    else if(k == K_AC) { if(keypad_mod()) keypad_mod_clear(); else delete_all(); }        /* V110AUDITMATHS (measured) */
    else if(field_popup_key(k)) edit_cell(k);           /* UX8: CATALOG too (the OS opens it) */
    else if(k == K_SHIFT || k == K_ALPHA) keypad_type(&(cursor_t){ NULL, 0 }, k);
    else if(eq_types_something(k)) edit_cell(k);
}

static void key_result(int k)
{
    int old = res_sel;
    if(k == K_BACK || k == K_PREVTAB) {
        screen = SCR_EDITOR;
        tab[type].row = tab[type].col = 0;      /* V110AUDITMATHS: back on the first coefficient (measured) */
        return;
    }
    if(res_kind == EQ_NONE) return;
    if(k == K_UP) res_sel = list_step(k, res_sel, res_rows);
    if(k == K_DOWN) res_sel = list_step(k, res_sel, res_rows);
    if(res_sel != old) res_decimal = res_dec;
    if(k == K_FORMAT) res_decimal = !res_decimal;
    if(k == K_TOOLS && work_offered()) {
        static popitem_t const it[1] = { { "Show Working", NULL, 0 } };
        if(menu("Tools", it, 1, 0, draw_result) == 0) show_work();
    }
}

static void eq_pack(void), eq_unpack(void);     /* SAVE1: at the end of this file */

static int preset = -1;         /* V110SEARCH: the type HOME's search opens (eq_preset) */
void eq_preset(int t) { preset = t; }
/* V110DAILY: the lit root, or the lit coefficient, as shown, for SHIFT 0's Clipboard Copy */
static void eq_offer(void)
{
    if(!os_extras || (screen == SCR_RESULT && res_kind == EQ_NONE)) return;
    expr_t *e = m2_new(NULL, 0, false);
    if(screen == SCR_RESULT && res_kind == EQ_INFINITE) {
        append(e, res_line[res_sel]);
        m2_delete_range(e, 0, 2);               /* without its "X=" */
    }
    else if(screen == SCR_RESULT) {
        value_t re, im;
        int mult;
        row_value(res_sel, &re, &im, &mult);
        show_root(re, im, res_decimal || !root_pi, e);
    }
    else {
        table_t *t = &tab[type];
        show_real(t->c[type == TYPE_SIMUL ? t->row : 0][t->col], false, e);
    }
    clip_offer(e);
    m2_free(e);
}

os_next_t eq_run(void)
{
    static bool inited;
    if(!inited || vars_app_stale(VA_APP_EQ)) {          /* EACT1 */
        inited = true;
        screen = SCR_TYPE;
        clear_table(&tab[0]);
        clear_table(&tab[1]);
        eq_unpack();
    }
    vars_app_hook(eq_pack);
    if(preset >= 0 && preset < 3) { tsel = preset; screen = SCR_TYPE; open_type(); }
    preset = -1;
    key_wait_release();
    solver_resume(screen == SCR_SOLVER && !solver_on_result());       /* V110DAILY */
    while(1) {
        if(screen == SCR_TYPE) draw_type();
        else if(screen == SCR_NUMBER) draw_number();
        else if(screen == SCR_EDITOR) draw_editor();
        else if(screen == SCR_RESULT) draw_result();
        else if(solver_on_result()) solver_draw_result();
        else solver_draw_setup();
        dupdate();
        if(!tools_next && (screen == SCR_RESULT || screen == SCR_EDITOR)) eq_offer();
        int k = tools_next ? K_TOOLS : key_wait();
        tools_next = false;
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK && os_from_search && (screen == SCR_TYPE || screen == SCR_NUMBER || (screen == SCR_SOLVER && !solver_on_result())))
            return GO_HOME;     /* V110SEARCH: back to HOME's search */
        if(k == K_SETTINGS) {
            /* the OS ignores SETTINGS on a result */
            if(screen == SCR_RESULT || (screen == SCR_SOLVER && solver_on_result())) continue;
            settings_app(SA_EQUATION, screen == SCR_TYPE ? draw_type : screen == SCR_NUMBER ? draw_number
                        : screen == SCR_EDITOR ? draw_editor : solver_draw_setup);
        }
        else if(screen == SCR_TYPE) key_type(k);
        else if(screen == SCR_NUMBER) key_number(k);
        else if(screen == SCR_EDITOR) key_editor(k);
        else if(screen == SCR_RESULT) key_result(k);
        else {
            int r = solver_key(k);
            if(r == SV_TO_TYPE) screen = SCR_TYPE;
            if(r == SV_HOME) return GO_HOME;
        }
        if(go_home) { go_home = false; return GO_HOME; }
    }
}

//--- SAVE1: Equation's state in CG100P.VAR -------------------------------------------
/* The real OS keeps both coefficient tables, the tab and the lit cell when
   Equation is left (emulator, 2 Dec 2026), so all of it is kept here, and the
   Solver's own record (solver.c). A record that does not read back whole
   leaves the defaults. */
void solver_save(void);
void solver_load(void);
#define EQ_STATE 1

static void eq_pack(void)
{
    vpack_t w;
    vp_begin(&w, EQ_STATE);
    vp_u8(&w, screen); vp_u8(&w, type); vp_u8(&w, tsel); vp_u8(&w, nsel); vp_u8(&w, ntop);
    vp_u8(&w, res_sel); vp_u8(&w, res_top); vp_u8(&w, res_decimal);
    for(int t = 0; t < 2; t++) {
        table_t const *x = &tab[t];
        vp_u8(&w, x->num); vp_u8(&w, x->row); vp_u8(&w, x->col); vp_u8(&w, x->scroll);
        for(int r = 0; r < EQ_MAXVAR; r++)
            for(int c = 0; c <= EQ_MAXVAR; c++) vp_value(&w, &x->c[r][c]);
    }
    vp_end(&w, VA_APP_EQ);
    solver_save();
}

static void eq_unpack(void)
{
    solver_load();
    vread_t r;
    if(!vr_begin(&r, VA_APP_EQ, EQ_STATE)) return;
    table_t *t2 = malloc(2 * sizeof *t2);
    if(!t2) return;
    int s = vr_u8(&r), ty = vr_u8(&r), ts = vr_u8(&r), ns = vr_u8(&r), nt = vr_u8(&r);
    int rs = vr_u8(&r), rt = vr_u8(&r), rd = vr_u8(&r);
    if(ns == NUMBERS) ns = nt = 0;          /* saved on Any's row, which is in Simultaneous (Curves) now */
    if(nt >= NUMBERS) nt = 0;
    bool ok = s <= SCR_SOLVER && ty <= TYPE_SOLVER && ts <= TYPE_SOLVER && ns < NUMBERS && nt < NUMBERS
           && (ty < 2 || s == SCR_SOLVER || s == SCR_TYPE);
    for(int t = 0; t < 2; t++) {
        table_t *x = &t2[t];
        x->num = vr_u8(&r); x->row = vr_u8(&r); x->col = vr_u8(&r); x->scroll = vr_u8(&r);
        ok = ok && (x->num == 0 || (x->num >= 2 && x->num <= EQ_MAXVAR))
                && x->row < EQ_MAXVAR && x->col <= EQ_MAXVAR && x->scroll <= EQ_MAXVAR;
        for(int i = 0; i < EQ_MAXVAR; i++)
            for(int c = 0; c <= EQ_MAXVAR; c++) x->c[i][c] = vr_value(&r);
    }
    if(ok && s >= SCR_EDITOR && s <= SCR_RESULT && !t2[ty].num) ok = false;
    if(ok && vr_done(&r)) {
        memcpy(tab, t2, sizeof tab);
        screen = s; type = ty; tsel = ts; nsel = ns; ntop = nt;
        if(screen == SCR_RESULT) {
            screen = SCR_EDITOR;
            solve();                        /* the result shown again (as it was: same table) */
            if(screen == SCR_RESULT && rs < res_rows && rt <= rs) { res_sel = rs; res_top = rt; res_decimal = rd != 0; }
        }
    }
    free(t2);
}
