/* CG100+ (V110CONIC): Conic Graphs (HOME badge 8): the Type, Equation and Setup tabs,
   their Tools and Settings, and the app's record. The Graph tab is conic_graph.c.

   Measured on OS 02.20 (scrape "Conic Graphs/", 124 frames; emulator): four tabs, Type |
   Equation | Setup | Graph. Type: "Conic Graphs" (maths font, blue) over Cartesian, Polar
   and Parametric, 48 px rows with a picture at the right. Equation: the type's name over its
   forms (9, 15 and 6), the same rows, the lists wrap. Setup: a colour box, the form and its
   picture at the top; the coefficients from row 72, 24 px apart, the condition at x 241 of
   each row, the pencil at the right of the lit row; Execute under them. A key that types
   starts the value afresh, EXE edits it with the cursor at the start; EXE moves on. Execute
   (or the next tab) with a value out of its condition: "Invalid Setting". Setup Tools: View
   Window and Line Color (Black .. Yellow; a pick goes back to Tools). The pictures and the
   forms' text are cut from the OS (tools/cutconic.py) and inflated while the app is open. */
#include "apps.h"
#include "conic.h"
#include "gt.h"
#include "settings.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"
#include "vars.h"
#include "catalog.h"
#include "inflate.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLUE 0x001f

/* type, Graph Solve list, coefficients (their rows' letters) */
conic_form_t const conic_forms[CN_FORMS] = {
    { CN_CART, CK_PARABOLA, 3, "AKH" }, { CN_CART, CK_PARABOLA, 3, "ABC" }, { CN_CART, CK_PARABOLA, 3, "AHK" },
    { CN_CART, CK_PARABOLA, 3, "ABC" }, { CN_CART, CK_CIRCLE, 3, "HKR" }, { CN_CART, CK_CIRCLE, 4, "ABCD" },
    { CN_CART, CK_ELLIPSE, 4, "ABHK" }, { CN_CART, CK_HYPERBOLA, 4, "ABHK" }, { CN_CART, CK_HYPERBOLA, 4, "ABKH" },
    { CN_POLAR, CK_PARABOLA, 2, "EP" }, { CN_POLAR, CK_PARABOLA, 2, "EP" }, { CN_POLAR, CK_PARABOLA, 2, "EP" },
    { CN_POLAR, CK_PARABOLA, 2, "EP" }, { CN_POLAR, CK_CIRCLE, 1, "A" }, { CN_POLAR, CK_CIRCLE, 1, "A" },
    { CN_POLAR, CK_CIRCLE, 3, "ABC" },
    { CN_POLAR, CK_ELLIPSE, 2, "EP" }, { CN_POLAR, CK_ELLIPSE, 2, "EP" }, { CN_POLAR, CK_ELLIPSE, 2, "EP" },
    { CN_POLAR, CK_ELLIPSE, 2, "EP" },
    { CN_POLAR, CK_HYPERBOLA, 2, "EP" }, { CN_POLAR, CK_HYPERBOLA, 2, "EP" }, { CN_POLAR, CK_HYPERBOLA, 2, "EP" },
    { CN_POLAR, CK_HYPERBOLA, 2, "EP" },
    { CN_PARAM, CK_PARABOLA, 3, "AHK" }, { CN_PARAM, CK_PARABOLA, 3, "AHK" }, { CN_PARAM, CK_CIRCLE, 3, "HKR" },
    { CN_PARAM, CK_ELLIPSE, 4, "ABHK" }, { CN_PARAM, CK_HYPERBOLA, 4, "ABHK" }, { CN_PARAM, CK_HYPERBOLA, 4, "ABHK" },
};

double conic_co[CN_FORMS][4];
int conic_form;
uint8_t conic_colour = 1;              /* Blue (measured: the first graph's colour) */
bool conic_go_home;

static int tab;                        /* 0 Type, 1 Equation, 2 Setup, 3 Graph */
static int ctype;                      /* Cartesian, Polar, Parametric */
static int sel_form[3];                /* each Equation list's lit row */
static int ltop[4];                    /* the first row in view: Type, then each type's list */
static bool live;                      /* the Graph tab has this form with these values */
static int srow[CN_FORMS];             /* Setup's lit row (n: Execute) */

/* E of the four polar parabolas is 1 and stays 1 (measured: "E=1", the row cannot be chosen) */
static bool fixed_row(int f, int r) { return f >= 9 && f <= 12 && r == 0; }
static int nforms(int t) { return t == CN_CART ? 9 : t == CN_POLAR ? 15 : 6; }

//--- the pictures ---------------------------------------------------------------------------

static uint8_t *art;                   /* inflated: the cells, then the masks */

bool conic_open(void)
{
    if(art) return true;
    art = malloc(conic_rawlen);
    if(!art) return false;
    if(zinflate(art, conic_rawlen, conic_z, conic_zlen) != conic_rawlen) { free(art); art = NULL; return false; }
    return true;
}
void conic_close(void) { free(art); art = NULL; }

static void px(int x, int y, uint16_t c)
{
    if(x >= 0 && x < FR_W && y >= 0 && y < FR_H) gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}
static void bar(int x0, int y0, int x1, int y1, uint16_t c) { drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c); }
static int put(int x, int y, osfont_t f, uint16_t c, char const *s) { return os_text(FR_X + x, FR_Y + y, f, c, s) - FR_X; }

static bool bit(conic_mask_t const *k, int r, int i) { return art[k->off + r / 8 * k->w + i] >> (r % 8) & 1; }

void conic_mask(int m, int dx, int dy, uint16_t c)
{
    if(!art) return;
    conic_mask_t const *k = &conic_masks[m];
    int const x = k->x + dx, i0 = x < 0 ? -x : 0, i1 = x + k->w > FR_W ? FR_W - x : k->w;
    for(int r = 0; r < k->h; r++) {
        int y = k->y + dy + r, b = 1 << (r & 7);
        if(y < 0 || y >= FR_H) continue;
        uint8_t const *s = art + k->off + (r >> 3) * k->w;
        uint16_t *d = gint_vram + DWIDTH * (FR_Y + y) + FR_X + x;
        for(int i = i0; i < i1; i++) if(s[i] & b) d[i] = c;
    }
}

void conic_mask_shadow(int m, int dx, int dy)
{
    if(!art) return;
    conic_mask_t const *k = &conic_masks[m];
    for(int r = 0; r < k->h; r++) {
        for(int i = 0; i < k->w; i++) {
            int n = 0;
            while(i + n < k->w && bit(k, r, i + n)) n++;
            if(n < 20) for(int j = 0; j < n; j++) px(k->x + dx + i + j + 1, k->y + dy + r + 1, OS_WHITE);     /* (20: a fraction's line) */
            i += n;
        }
    }
}

/* V200LANG: the words of a two-tab bar over the picture's */
static void tab_words(int lit, char const *a, char const *b)
{
    int y = at_bottom(193);
    bar(32, y + 2, 170, y + 19, lit ? OS_BLACK : OS_WHITE);
    bar(212, y + 2, 340, y + 19, lit ? OS_WHITE : OS_BLACK);
    os_text(FR_X + 108 - os_text_width(OSF_MENU, a) / 2, FR_Y + y + 2, OSF_MENU, lit ? OS_WHITE : OS_BLACK, a);
    os_text(FR_X + 274 - os_text_width(OSF_MENU, b) / 2, FR_Y + y + 2, OSF_MENU, lit ? OS_BLACK : OS_WHITE, b);
}

static void cell(int n, int x, int y)
{
    if(!art || n >= CA_NCELLS) return;
    uint8_t const *p = art + n * CA_CELL_W * CA_CELL_H;
    int const i0 = x < 0 ? -x : 0, i1 = x + CA_CELL_W > FR_W ? FR_W - x : CA_CELL_W;
    for(int r = 0; r < CA_CELL_H; r++, p += CA_CELL_W) {
        if(y + r < 0 || y + r >= FR_H) continue;
        uint16_t *d = gint_vram + DWIDTH * (FR_Y + y + r) + FR_X + x;
        for(int i = i0; i < i1; i++) {
            uint16_t c = conic_pal[p[i]];
            /* a lit curve is a dither of three light blues; one of them is Casio's fill blue, which a theme
               maps apart (the curve came out in dots): its neighbour there */
            if(theme_cur && c == 0x967f) c = 0x969f;
            d[i] = c;
        }
    }
}

void conic_tabs(int lit)
{
    bar(0, at_bottom(193), FR_W - 1, at_bottom(215), OS_WHITE);
    conic_mask(CM_TAB0 + lit, 0, at_bottom(193) - 193, OS_BLACK);
    /* V110DYNA: Full Screen: the bar to the edge, its last arrow there, as Graph&Table's (os_strip); it ended in
       12 white columns, and the dark themes then didn't take Type's bar for a tab bar */
    if(FR_W > 384) for(int y = at_bottom(193); y <= at_bottom(215); y++) {
        uint16_t *r = &gint_vram[DWIDTH * (FR_Y + y) + FR_X];
        memmove(r + OS_SPLIT + FR_W - 384, r + OS_SPLIT, 2 * (384 - OS_SPLIT));
        for(int x = OS_SPLIT; x < OS_SPLIT + FR_W - 384; x++) r[x] = r[OS_SPLIT - 1];
        if(y == FR_H - 1) for(int x = 0; x < FR_W; x++) if(r[x] == OS_WHITE && r[x - DWIDTH] == OS_BLACK) r[x] = OS_BLACK;     /* (the last row, as os_strip) */
    }
    static char const *const name[4][2] = { { "Type", "Equation" }, { "Equation", "Setup" }, { "Setup", "Graph" }, { "Setup", "Graph" } };
    if(lang_cur) tab_words(lit == 3, name[lit & 3][0], name[lit & 3][1]);
}

/* V110DYNA: a two-tab bar in the same shapes (0: the first tab, no arrow at its left), other names on it */
void conic_tabs2(int lit, char const *a, char const *b)
{
    conic_tabs(lit);
    if(a) tab_words(0, a, b);
}

/* a button of the OS's (measured: Execute, Confirm): w wide, 23 rows, lit black */
void conic_pill(int x, int y, int w, char const *t, bool lit)
{
    static uint8_t const in[12] = { 8, 6, 4, 3, 2, 2, 1, 1, 0, 0, 0, 0 };
    if(lang_cur) {          /* V200LANG: as wide as its word; a button at the right ends where it did */
        int more = os_text_width(OSF_MENU, t) + 20 - w;
        if(x > 100) x -= more;
        w += more;
    }
    for(int r = 0; r < 23; r++) {
        int k = r < 12 ? r : 22 - r, a = x + in[k], z = x + w - 1 - in[k], n = k > 0 && k < 5 ? 2 : 1;
        for(int i = a; i <= z; i++) px(i, y + r, lit || !k || i < a + n || i > z - n ? OS_BLACK : OS_WHITE);
    }
    put(x + (w - os_text_width(OSF_MENU, t)) / 2, y + 4, OSF_MENU, lit ? OS_WHITE : OS_BLACK, t);
}

/* the status bar (measured: Graph&Table's without its list mark) */
void conic_status(void)
{
    os_status(&img_status_list);
    bar(168, 1, 198, 21, OS_BLACK);
}

static void scrollbar(int slots, int vis, int top)
{
    if(slots <= vis) return;
    int track = at_bottom(144);
    int y0 = 48 + track * top / slots, y1 = 48 + track * (top + vis) / slots - 1;
    int x = LIST_SB_X - 1;
    for(int y = y0; y <= y1; y++) px(x, y, OS_BLACK);
    for(int y = y0 + 1; y < y1; y++) { px(x - 1, y, OS_BLACK); px(x + 1, y, OS_BLACK); }
}

//--- Type and Equation ----------------------------------------------------------------------

static char const *const type_name[3] = { "Cartesian", "Polar", "Parametric" };

static void draw_list(void)
{
    bool types = tab == 0;
    int n = types ? 3 : nforms(ctype), at = types ? ctype : sel_form[ctype];
    int *top = &ltop[types ? 0 : 1 + ctype];
    if(at < *top) *top = at;
    if(at > *top + 2) *top = at - 2;
    if(*top > n - 3) *top = n - 3;
    os_clear();
    conic_status();
    put(0, 24, OSF_MATH, BLUE, types ? "Conic Graphs" : type_name[ctype]);
    for(int i = *top, y = 48; i < n && page_row(y, 48, 48, TO_TABS); i++, y += 48, page_row_end()) {
        bool s = i == at;
        int x1 = list_end(true) - 1;      /* (measured: to 378, the scroll bar's middle at 381) */
        if(s) { bar(0, y, x1, y + 47, OS_BLACK); theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 47); }
        uint16_t fg = s ? OS_WHITE : OS_BLACK;
        menu_number(y, 48, i, s);
        if(types) {
            put(MENU_X, y + 15, OSF_MENU, fg, type_name[i]);
            cell(conic_icon_of[30 + i][s], at_right(304), y);
        }
        else {
            int f = conic_type_first(ctype) + i;
            conic_mask(conic_text_of[f], MENU_DX, y, fg);
            cell(conic_icon_of[f][s], at_right(304), y);
        }
    }
    scrollbar(n, 3, *top);
    conic_tabs(types ? 0 : 1);
}

//--- Setup ----------------------------------------------------------------------------------

static int s_edit = -1;                /* the row being typed in, or -1 */
static expr_t *conic_edit_e;    /* the value being typed, for the draw function */
static cursor_t const *conic_edit_c;

#define ROW_Y(i) (72 + 24 * (i))
#define VAL_X 18

/* The OS keeps one value per letter for all 30 forms (measured: A = 2 typed in the first form is every
   form's A); only the polar parabolas' E is always 1, and opening one makes every E 1 */
static void store_letter(char l, double v)
{
    for(int f = 0; f < CN_FORMS; f++)
        for(int i = 0; i < conic_forms[f].n; i++)
            if(conic_forms[f].co[i] == l && !fixed_row(f, i)) conic_co[f][i] = v;
}
void conic_store(int f, int i, double v) { store_letter(conic_forms[f].co[i], v); }

static void value_text(double v, char *out, int size)
{
    char t[32];
    ev_num_text(v, 10, (char)0x87, t, sizeof t);     /* (measured: the short minus, cut to 10 characters) */
    int n = (int)strlen(t);
    if(n > 10 && strchr(t, '.')) { n = 10; while(t[n - 1] == '0') n--; if(t[n - 1] == '.') n--; t[n] = 0; }
    snprintf(out, size, "%s", t);
}
/* a coefficient: under 0.01 or from 10^10 as 1.2345 x10^11, six characters and the power (measured) */
void conic_value_draw(double v, int x, int y, uint16_t fg)
{
    char t[24];
    if(v == 0 || (fabs(v) >= 0.01 && fabs(v) < 1e10)) { value_text(v, t, sizeof t); put(x, y, OSF_MATH, fg, t); return; }
    int p = (int)floor(log10(fabs(v)) + 1e-12);
    double u = pow(10, v < 0 ? 3 : 4), m = v / pow(10, p);
    m = trunc(m * u + (v < 0 ? -1e-7 : 1e-7)) / u;
    expr_t *e = m2_new(NULL, 0, false);
    value_t w = { 0 };
    w.d = m * pow(10, p);
    ev_show(w, 2, e);
    m2_draw_color(e, x, y, fg);
    m2_free(e);
}

/* V110KEYS (measured): a value opened to be edited is written out; a first term of Recursion is kept so: 1/2 is 0.5, 1/300 is edited as 3.33333333333333x10-03 */
/* V110KEYS (measured): a cell's value below the table (edit: opened to be edited), + off: 1⌟3 on one line, else a decimal */
void conic_cell_show(value_t v, bool edit, expr_t *e)
{
    if(v.d == floor(v.d) && fabs(v.d) < 1e10) { ev_show(v, 2, e); return; }
    if(cell_decimal(v) || v.t[0].q == 1) { if(edit) conic_value_edit(e, v.d); else ev_show(v, 2, e); return; }
    char t[48], a[24];
    int64_t p = v.t[0].p;
    snprintf(a, sizeof a, "%lld", (long long)(p < 0 ? -p : p));
    snprintf(t, sizeof t, "%s%s\xbb%lld", p < 0 ? "\x87" : "", a, (long long)v.t[0].q);
    m2_clear(e);
    m2_insert_string(&(cursor_t){ e, 0 }, t);
}

expr_t const *conic_value_of;       /* the line written out last (calc.c: its ×10 is the thin one, a typed one is not) */
void conic_value_edit(expr_t *e, double v)
{
    conic_value_of = e;
    char t[40], *p;
    double a = fabs(v);
    m2_clear(e);
    if(a > 0 && (a < 0.01 || a >= 1e10)) {
        snprintf(t, sizeof t, "%.14e", v);
        int ex = 0;
        if((p = strchr(t, 'e'))) { ex = atoi(p + 1); *p = 0; }
        for(p = t + strlen(t); p[-1] == '0'; ) *--p = 0;
        if(p[-1] == '.') *--p = 0;
        snprintf(p, 8, "\x0f%c%02d", ex < 0 ? 0x87 : '+', abs(ex));
    }
    else snprintf(t, sizeof t, "%.15g", v);
    if(t[0] == '-') t[0] = (char)0x87;
    m2_insert_string(&(cursor_t){ e, 0 }, t);
}


static int head_colour = -1;           /* the colour before a pick: behind the popups until they close (measured) */
static void header(int f)
{
    uint16_t col = popup_colours[(head_colour >= 0 ? head_colour : conic_colour) % POPUP_COLOURS];
    conic_mask(CM_BOXK, 0, 0, OS_BLACK);
    conic_mask(CM_BOXB, 0, 0, col);
    if(f == 5) conic_mask(CM_HDR05, 0, 0, OS_BLACK);
    else conic_mask(conic_text_of[f], 22, 22, OS_BLACK);
    int h = conic_hicon_of[f];
    conic_mask(h, at_right(306) - 306, 0, OS_BLACK);
    conic_mask(h + 1, at_right(306) - 306, 0, col);
}

static void draw_setup(void)
{
    int f = conic_form, n = conic_forms[f].n, r = srow[f];
    os_clear();
    conic_status();
    header(f);
    for(int i = 0; i < n; i++) {
        int y = ROW_Y(i);
        bool lit = i == r && s_edit < 0;
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        int x1 = at_right(377);           /* (measured: six columns of the page after the lit row) */
        if(lit) { bar(0, y, x1, y + 23, OS_BLACK); theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 23); }
        char t[40];
        snprintf(t, sizeof t, "%c=", conic_forms[f].co[i]);
        int x = put(VAL_X, y, OSF_MATH, fg, t);
        if(i == s_edit) conic_edit_draw(x, y);
        else conic_value_draw(conic_co[f][i], x, y, fg);
        int hm = conic_hint_of[f][i];
        if(hm != 255 && i != s_edit) conic_mask(hm, at_right(241) - 241, y, fg);
        if(lit) conic_mask(CM_PENCIL, at_right(362) - 362, y - 72, OS_WHITE);
    }
    if(lang_cur) conic_pill(at_right(290), ROW_Y(n), 89, "Execute", r == n && s_edit < 0);
    else conic_mask(r == n && s_edit < 0 ? CM_EXE1 : CM_EXE0, at_right(290) - 290, ROW_Y(n) - conic_masks[CM_EXE0].y, OS_BLACK);
    conic_tabs(2);
}

/* the values each form allows (measured: the conditions the Setup tab shows) */
bool conic_valid(int f)
{
    double const *c = conic_co[f];
    double A = c[0], B = c[1];
    switch(f) {
    case 0: case 1: case 2: case 3: case 24: case 25: return A != 0;
    case 4: case 26: return c[2] > 0;
    case 5: return A > 0 && B * B + c[2] * c[2] - 4 * A * c[3] > 0;
    case 6: case 7: case 8: case 27: case 28: case 29: return A > 0 && B > 0;
    case 9: case 10: case 11: case 12: return c[1] != 0;
    case 13: case 14: case 15: return A > 0;
    }
    if(f >= 16 && f <= 19) return A > 0 && A < 1 && c[1] != 0;
    if(f >= 20 && f <= 23) return A > 1 && c[1] != 0;
    return false;
}

static void behind_setup(void) { draw_setup(); }

bool eq_types_something(int k);     /* equation.c: a key that types */
/* ... and shown at (x, y): with nothing in it just the cursor (measured) */
void conic_edit_draw(int x, int y)
{
    if(m2_empty(conic_edit_e)) bar(x, y + 1, x + 2, y + 22, OS_BLACK);
    else field_flat(conic_edit_e, conic_edit_c, x, at_right(377), y);
}
/* A coefficient typed in its row (Dyna Graph's too): first the key that started it, or -1 to edit the value
   there; draw draws the tab; true: EXE stored *val */
void conic_value_expr(expr_t *e, double val)       /* val as it is written to be edited */
{
    value_t v = { 0 };
    v.d = val;
    m2_clear(e);
    if(v.d != 0 && (fabs(v.d) < 0.01 || fabs(v.d) >= 1e10)) ev_show(v, 2, e);
    else {                /* (measured: every digit it has) */
        char t[32];
        snprintf(t, sizeof t, "%.15g", v.d);
        if(t[0] == '-') t[0] = (char)0x87;
        m2_insert_string(&(cursor_t){ e, 0 }, t);
    }
}
static void edit_value(cursor_t *c, double val)       /* a value to edit, the cursor before it (measured) */
{
    if(!os_extras) conic_value_edit(conic_edit_e, val);
    else conic_value_expr(conic_edit_e, val);
    *c = (cursor_t){ conic_edit_e, 0 };
}
bool conic_dead;
void (*conic_updown)(int k);
expr_t const *conic_edit_line(cursor_t const **c) { *c = conic_edit_c; return conic_edit_e; }
extern bool keypad_flat, keypad_line, keypad_num;       /* calc.c */
bool keypad_num_out(int k);
char const *(*conic_check)(double v);
static bool value_line(double *val, int first, void (*behind_typing)(void));
bool conic_edit(double *val, int first, void (*behind_typing)(void))
{
    bool flat = keypad_flat, one = keypad_line;
    keypad_flat = keypad_line = true;       /* V110AUDITGRAPH (measured): √( and 1⌟2, all one line (a fraction lay over the next row) */
    keypad_num = true;
    bool ok = false;
    if(first >= 0 && keypad_num_out(first)) keypad_mod_clear();
    else ok = value_line(val, first, behind_typing);
    keypad_num = false;
    keypad_flat = flat;
    keypad_line = one;
    return ok;
}
static bool value_line(double *val, int first, void (*behind_typing)(void))
{
    bool ok = false;
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    conic_edit_e = e; conic_edit_c = &c;
    if(field_popup_key(first)) flat_type(&c, first, behind_typing);          /* V110AUDITMATHS: one line */
    else if(first >= 0) {
        flat_type(&c, first, NULL);
        if(!os_extras && m2_empty(e)) { m2_free(e); return false; }      /* V110KEYS (measured) */
    }
    else edit_value(&c, *val);
    while(1) {
        behind_typing();
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) {
            if(m2_empty(e)) continue;      /* (measured) */
            char a[160];
            double v;
            sh_ascii(e, a, sizeof a);
            if(!ev_value(a, &v)) {
                popup_message(ev_message(ev_value_err ? ev_value_err : EV_SYNTAX), NULL, behind_typing);
                sh_err_cursor(&c, e);
                continue;
            }
            char const *no = conic_check ? conic_check(v) : NULL;
            if(no) { popup_message(no, NULL, behind_typing); edit_value(&c, v); continue; }     /* (measured: worked out) */
            *val = v;
            ok = true;
            break;
        }
        if(k == K_HOME) { conic_go_home = true; break; }
        if(k == K_BACK) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(k == K_UP || k == K_DOWN) { if(conic_updown) conic_updown(k); continue; }
        if(!os_extras && field_popup_key(k)) { keypad_mod_clear(); continue; }      /* V110AUDITGRAPH (measured) */
        if(conic_dead && (field_popup_key(k) || (k == K_FORMAT && keypad_mod() != 2 /* ALPHA: Ans */) || k == K_SETTINGS || k == K_TOOLS)) { keypad_mod_clear(); continue; }
        flat_type(&c, k, behind_typing);
    }
    m2_free(e);
    return ok;
}
static void edit_row(int i, int first)
{
    int f = conic_form, n = conic_forms[f].n;
    double v = conic_co[f][i];
    s_edit = i;
    if(conic_edit(&v, first, draw_setup)) {
        conic_store(f, i, v);
        live = false;
        srow[f] = i + 1;
        while(srow[f] < n && fixed_row(f, srow[f])) srow[f]++;
    }
    s_edit = -1;
}

//--- Tools and Settings ---------------------------------------------------------------------

static int tools_colour_row = -1;
static void tools_art(int i, int y, bool sel)
{
    if(i != tools_colour_row) return;
    popup_swatch(at_mid_x(296), at_mid_y(y), popup_colours[conic_colour % POPUP_COLOURS], sel ? OS_WHITE : OS_BLACK);
}

static char const *const colour_labels[7] = { "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red",
    "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow" };

static void setup_tools_loop(void)
{
    static popitem_t const it[2] = { { LANG_ID(1592, "View Window"), NULL, 0 }, { "Line Color", NULL, POP_CHEVRON } };
    int sel = 0;
    while(!conic_go_home) {
        tools_colour_row = 1;
        popup_art = tools_art;
        int t = popup_list("Tools", it, 2, sel, behind_setup);
        popup_art = NULL;
        if(t < 0) { if(popup_exit_key == K_HOME) conic_go_home = true; return; }
        sel = t;
        if(t == 0) { conic_view_window(behind_setup, false); return; }
        popitem_t o[7];
        for(int i = 0; i < 7; i++) o[i] = (popitem_t){ colour_labels[i], NULL, POP_CHECK_ANY | (i == conic_colour ? POP_CHECK : 0) };
        int c = popup_list("Tools > Line Color", o, 7, 0, behind_setup);
        if(c < 0 && popup_exit_key == K_HOME) { conic_go_home = true; return; }
        if(c >= 0 && c != conic_colour) live = false;
        if(c >= 0) conic_colour = (uint8_t)c;      /* (measured: back to Tools) */
    }
}
static void setup_tools(void)
{
    bool whole = popup_whole_frame;
    popup_whole_frame = true;           /* (measured: the line under the title, the small >) */
    head_colour = conic_colour;
    setup_tools_loop();
    head_colour = -1;
    popup_whole_frame = whole;
}

void conic_settings(void (*behind)(void))
{
    int n;
    uint8_t const *items = settings_items(SA_CONIC, &n);
    settings_run(items, n, behind);
}

//--- the tabs' key loops --------------------------------------------------------------------

static void list_tab(void)
{
    while(!conic_go_home && tab <= 1) {
        draw_list();
        dupdate();
        int k = key_wait();
        int n = tab == 0 ? 3 : nforms(ctype), *at = tab == 0 ? &ctype : &sel_form[ctype], num = menu_num_key(k, n);
        if(num >= 0) { *at = num; k = K_EXE; }
        if(k == K_HOME || (k == K_BACK && os_from_search && tab == 0)) { conic_go_home = true; return; }     /* (V110AUDITUI: opened from HOME's search: BACK is the results again) */
        if(k == K_UP) *at = list_step(k, *at, n);
        else if(k == K_DOWN) *at = list_step(k, *at, n);
        else if(k == K_OK || k == K_EXE || k == K_NEXTTAB) {
            if(tab == 1) {
                int f = conic_type_first(ctype) + sel_form[ctype];
                if(f != conic_form) { conic_form = f; conic_graph_reset(); }
                live = false;
                srow[f] = fixed_row(f, 0) ? 1 : 0;
            }
            tab++;
        }
        else if((k == K_BACK || k == K_PREVTAB) && tab == 1) tab = 0;
        else if(k == K_SETTINGS) conic_settings(draw_list);
    }
}

/* Execute, and the next tab the same (measured): the View Window first, but the graph as it was, its kept
   points too, when no value was stored and no form opened since it was drawn */
static bool go_graph(void)
{
    if(!conic_valid(conic_form)) { popup_message("Invalid Setting", NULL, behind_setup); return false; }
    if(!live) {
        if(set_v[SI_VWIN] && !conic_view_window(behind_setup, true)) return false;
        conic_window_for(conic_form);
        conic_graph_reset();
    }
    live = true;
    tab = 3;
    return true;
}

static void setup_tab(void)
{
    if(fixed_row(conic_form, 0)) store_letter('E', 1);
    while(!conic_go_home && tab == 2) {
        int f = conic_form, n = conic_forms[f].n, *r = &srow[f];
        if(*r > n) *r = n;
        if(*r < n && fixed_row(f, *r)) (*r)++;
        draw_setup();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { conic_go_home = true; return; }
        if(k == K_UP || k == K_DOWN) {
            do *r = (*r + (k == K_UP ? n : 1)) % (n + 1);
            while(*r < n && fixed_row(f, *r));
        }
        else if(k == K_BACK || k == K_PREVTAB) tab = 1;
        else if(k == K_NEXTTAB) go_graph();
        else if(k == K_OK || k == K_EXE) { if(*r == n) go_graph(); else edit_row(*r, -1); }
        else if(k == K_RIGHT && *r < n) edit_row(*r, -1);      /* V110AUDITGRAPH (measured) */
        else if(k == K_TOOLS) setup_tools();
        else if(k == K_SETTINGS) conic_settings(draw_setup);
        else if(k == K_SHIFT || k == K_ALPHA) keypad_type(&(cursor_t){ NULL, 0 }, k);
        else if(*r < n && ((os_extras && field_popup_key(k)) || popup_value_key(k) > 0)) edit_row(*r, k);     /* (V110AUDITGRAPH, measured: VARIABLE and CATALOG do nothing) */
    }
}

//--- the record -----------------------------------------------------------------------------

#define CN_STATE 1
static char const letters[] = "ABCDEHKPR";
static double letter_value(char l)
{
    for(int f = 0; f < CN_FORMS; f++)
        for(int i = 0; i < conic_forms[f].n; i++)
            if(conic_forms[f].co[i] == l && !fixed_row(f, i)) return conic_co[f][i];
    return 0;
}
static void cn_pack(void)
{
    vpack_t w;
    vp_begin(&w, CN_STATE);
    vp_u8(&w, tab == 3 ? 2 : tab); vp_u8(&w, ctype); vp_u8(&w, conic_form); vp_u8(&w, conic_colour);
    for(int t = 0; t < 3; t++) vp_u8(&w, sel_form[t]);
    for(int f = 0; f < CN_FORMS; f++) vp_u8(&w, srow[f]);
    for(int l = 0; letters[l]; l++) {
        double v = letter_value(letters[l]);
        vp_bytes(&w, &v, sizeof v);
    }
    double win[9];
    conic_window(win, false);
    vp_bytes(&w, win, sizeof win);
    vp_end(&w, VA_APP_CONIC);
}

static void cn_unpack(void)
{
    vread_t r;
    if(!vr_begin(&r, VA_APP_CONIC, CN_STATE)) return;
    int t = vr_u8(&r), ct = vr_u8(&r), cf = vr_u8(&r), col = vr_u8(&r);
    int sf[3];
    for(int i = 0; i < 3; i++) sf[i] = vr_u8(&r);
    double co[9];
    int sr[CN_FORMS];
    bool ok = t <= 2 && ct < 3 && cf < CN_FORMS && col < POPUP_COLOURS;
    for(int i = 0; i < 3; i++) ok = ok && sf[i] < nforms(i);
    for(int f = 0; f < CN_FORMS; f++) {
        sr[f] = vr_u8(&r);
        ok = ok && sr[f] <= conic_forms[f].n;
    }
    ok = ok && vr_bytes(&r, co, sizeof co);
    for(int l = 0; l < 9; l++) ok = ok && isfinite(co[l]);
    double win[9];
    ok = ok && vr_bytes(&r, win, sizeof win) && vr_done(&r);
    if(!ok) return;
    tab = t; ctype = ct; conic_form = cf; conic_colour = (uint8_t)col;
    memcpy(sel_form, sf, sizeof sel_form);
    memcpy(srow, sr, sizeof srow);
    for(int l = 0; letters[l]; l++) store_letter(letters[l], co[l]);
    conic_window(win, true);
}

static bool inited;
static void init(void)
{
    for(int f = 9; f <= 12; f++) conic_co[f][0] = 1;
    srow[9] = srow[10] = srow[11] = srow[12] = 1;
    inited = true;
    cn_unpack();
}

int conic_next_tab;
os_next_t conic_run(void)
{
    key_wait_release();
    if(!inited) init();
    vars_app_hook(cn_pack);
    conic_go_home = false;
    if(!conic_open()) { popup_message("Memory ERROR", NULL, NULL); return GO_HOME; }
    while(!conic_go_home) {
        if(tab <= 1) list_tab();
        else if(tab == 2) setup_tab();
        else {
            conic_next_tab = 2;
            conic_graph_tab();
            tab = conic_next_tab;
        }
    }
    conic_close();
    return GO_HOME;
}
