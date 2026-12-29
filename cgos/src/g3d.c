/* CG100+ (V110G3D): 3D Graph (HOME badge 9), the app: the Function tab, the templates' lists and forms, the View
   Window, Tools, Settings and the record. The Graph tab is g3d_graph.c, the picture g3d_draw.c.

   Measured on OS 02.20 (scrape "3D Graph/", 52 frames; emulator):
   - Function: "View Window", up to three rows and Execute, the cursor going round them. A row is a template (72 or
     96 rows high: its equation with the values on their lines), Z=, Parametric (three lines, each its own stop),
     or a formula in X turned about the x or the y axis. The next empty row comes after the last one used; a row
     deleted in the middle stays empty.
   - OK on an empty row: "Type:". While a row is typed its label is in its Line Color; EXE closes the brackets left
     open and goes to the next stop, on nothing typed it does nothing.
   - Forms: cells of six characters with the lit one's value large at the bottom right; what is typed is at the
     bottom left. EXE stores and moves on; on a cell nothing was typed in, it stores the template.
   - Execute and the next tab: the View Window with its Draw button, "One Moment Please", the graph. Nothing changed
     since the graph was drawn: straight back to it. */
#include "apps.h"
#include "g3d.h"
#include "conic.h"
#include "settings.h"
#include "theme.h"
#include "vars.h"
#include "catalog.h"
#include "inflate.h"
#include "undo.h"
#include "art.h"

#define BLUE 0x001f

g3fn_t g3_fn[G3_N];
double g3_vw[G3_VWN];
static double const vw_init[G3_VWN] = { -3, 3, 25, -3, 3, 25, -3, 3, -3.14159265358979, 3.14159265358979, 25,
    -3.14159265358979, 3.14159265358979, 25, 20, 70 };
bool g3_go_home;
static int tab;                         /* 0 Function, 1 Graph */
static int fsel, fpart;                 /* -1 View Window, 0.. the rows, rows() Execute; a Parametric row's line */
static bool live;                       /* the graph kept is of these rows, window and settings */
/* the work of a tab bar and of the View Window's list: with the pictures, on the heap (the giac build's static RAM is full) */
typedef struct { uint16_t left[23][192], arrow[2][23][21]; popitem_t it[G3_VWN + 2]; char v[G3_VWN][24]; } work_t;
static work_t *tabs_work;
static uint8_t *art;                    /* the pictures and the formulas cut from the OS, while the app is open */

bool eq_types_something(int k);         /* equation.c: a key that types */
static int put(int x, int y, osfont_t f, uint16_t c, char const *s) { return os_text(FR_X + x, FR_Y + y, f, c, s) - FR_X; }
static void box(int x0, int y0, int x1, int y1, uint16_t c) { drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c); }

static bool is_template(int t) { return t >= G3_LINE; }

/* two tabs: Conic's bars have the shapes (the first's left end, the ends of the last two) */
void g3_tabs(int lit)
{
    int y0 = at_bottom(193), n = 192 * 2;
    uint16_t (*left)[192] = tabs_work->left, (*arrow)[23][21] = tabs_work->arrow;       /* both ends' arrows show whichever tab is lit (measured) */
    conic_tabs(2);
    for(int r = 0; r < 23; r++) memcpy(arrow[0][r], &gint_vram[DWIDTH * (FR_Y + y0 + r) + FR_X], sizeof arrow[0][r]);
    conic_tabs(0);
    for(int r = 0; r < 23; r++) memcpy(arrow[1][r], &gint_vram[DWIDTH * (FR_Y + y0 + r) + FR_X + FR_W - 21], sizeof arrow[1][r]);
    conic_tabs(lit ? 3 : 0);
    if(!lit) {
        for(int r = 0; r < 23; r++) memcpy(left[r], &gint_vram[DWIDTH * (FR_Y + y0 + r) + FR_X], n);
        conic_tabs(2);
        for(int r = 0; r < 23; r++) memcpy(&gint_vram[DWIDTH * (FR_Y + y0 + r) + FR_X], left[r], n);
        /* the lit tab starts straight at 192 beside the plain one */
        box(180, y0, 191, y0 + 21, OS_WHITE);
        box(192, y0, 200, y0 + 21, OS_BLACK);
    }
    else {
        /* the plain tab before a lit one: a straight side with a round foot */
        static uint8_t const foot[23] = { [16] = 0x40, 0x60, 0x20, 0x30, 0x18, 0x0E, 0x03 };
        for(int r = 0; r < 23; r++) for(int x = 22; x < 40; x++) {
            int b = r < 16 ? 0x40 : foot[r];
            bool w = x < 33 ? x >= 25 && x < 33 && (b >> (32 - x) & 1) : r == 22;
            dpixel(FR_X + x, FR_Y + y0 + r, w ? OS_WHITE : OS_BLACK);
        }
        box(0, y0 + 22, 21, y0 + 22, OS_BLACK);
        box(180, y0, 191, y0 + 21, OS_BLACK);
        box(192, y0, 200, y0 + 21, OS_WHITE);
    }
    for(int r = 2; r < 21; r++) for(int x = 0; x < 21; x++) {
        if(!lit) dpixel(FR_X + x, FR_Y + y0 + r, arrow[0][r][x]);
        else dpixel(FR_X + at_right(363) + x, FR_Y + y0 + r, arrow[1][r][x]);
    }
    uint16_t on = OS_WHITE, off = OS_BLACK;
    box(30, y0 + 2, 170, y0 + 19, lit ? off : on);
    box(212, y0 + 2, 340, y0 + 19, lit ? on : off);
    put(108 - os_text_width(OSF_MENU, "Function") / 2, y0 + 2, OSF_MENU, lit ? on : off, "Function");
    put(274 - os_text_width(OSF_MENU, "Graph") / 2, y0 + 2, OSF_MENU, lit ? off : on, "Graph");
}

void g3_status(void) { os_status(&img_status_list); keypad_mod_icon(FR_X + 16, FR_Y); }

//--- the pictures ---------------------------------------------------------------------------

static bool art_open(void)
{
    tabs_work = malloc(sizeof *tabs_work + g3_rawlen);
    art = (uint8_t *)(tabs_work + 1);
    if(tabs_work && zinflate(art, g3_rawlen, g3_z, g3_zlen) == g3_rawlen) return true;
    free(tabs_work);
    return false;
}

static bool behind;                     /* drawn for a popup to dim: in Casio's colours */
static void icon(int n, int x, int y, bool lit)
{
    static uint16_t const pal[4] = { OS_WHITE, OS_BLACK, BLUE, 0x07ff };
    uint8_t const *p = art + 2800 * n;
    uint16_t c[4];
    if(theme_cur && !behind) {  /* on the theme's page in Casio's two blues (its own would make the mesh one blob); the light one's lines on a dark page */
        uint16_t pg = theme_map(OS_WHITE, 0);
        lit = (pg >> 11) + (pg >> 6 & 31) + (pg & 31) < 46;
        c[0] = c[1] = pg; c[lit ^ 1] = theme_map(OS_BLACK, 0); c[2] = pal[2]; c[3] = pal[3];
        theme_raw_rect(FR_X + x, FR_Y + y, FR_X + x + 69, FR_Y + y + 39);
    }
    else memcpy(c, pal, sizeof c);
    for(int r = 0; r < 40 && FR_Y + y + r < DHEIGHT; r++) for(int i = 0; i < 70; i++) gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + x + i] = c[p[70 * r + i] ^ lit];
}

/* a formula the fonts do not have (a fraction, arrows), at the row's y */
static void text_art(int n, int dx, int y, uint16_t c)
{
    g3_text_t const *t = &g3_texts[n];
    for(int r = 0; r < t->h; r++) for(int i = 0; i < t->w; i++)
        if(art[t->off + r * t->w + i]) dpixel(FR_X + dx + t->x + i, FR_Y + y + t->y + r, c);
}

//--- the shapes -----------------------------------------------------------------------------

static void cross3(double const *a, double const *b, double *n)
{
    n[0] = a[1] * b[2] - a[2] * b[1]; n[1] = a[2] * b[0] - a[0] * b[2]; n[2] = a[0] * b[1] - a[1] * b[0];
}
static bool zero3(double const *a) { return a[0] == 0 && a[1] == 0 && a[2] == 0; }

bool g3_shape(g3fn_t const *f, double q[6])
{
    double const *v = f->v;
    double a[3], b[3];
    switch(f->type) {
    case G3_LINE:
        for(int k = 0; k < 6; k++) q[k] = v[k];
        if(f->sub == 2) for(int k = 0; k < 3; k++) q[3 + k] = v[3 + k] - v[k];
        /* (measured: a 0 under any of the three fractions is refused; the other forms take it) */
        return f->sub ? !zero3(q + 3) : v[3] && v[4] && v[5];
    case G3_PLANE:
        if(!f->sub) memcpy(q, v, 4 * sizeof *q);
        else {
            for(int k = 0; k < 3; k++) { a[k] = v[3 + k]; b[k] = v[6 + k]; }
            if(f->sub == 2) for(int k = 0; k < 3; k++) { a[k] -= v[k]; b[k] -= v[k]; }
            cross3(a, b, q);
            q[3] = -(q[0] * v[0] + q[1] * v[1] + q[2] * v[2]);
        }
        return !zero3(q);
    case G3_SPHERE:
        if(!f->sub) { memcpy(q, v, 4 * sizeof *q); return v[3] > 0; }
        for(int k = 0; k < 3; k++) q[k] = v[k] ? -v[k] / 2 : 0;
        q[3] = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] - v[3];
        if(!(q[3] > 0)) return false;
        q[3] = sqrt(q[3]);
        return true;
    default:
        memcpy(q, v, 5 * sizeof *q);
        if(v[1] == v[2]) return false;      /* V110AUDITGRAPH (measured): Zmin over Zmax is good too */
        return v[0] > 0;
    }
}

//--- the values as Casio writes them ----------------------------------------------------------

/* six characters: 1.2345, 7.8E22, 1.2E-4 (measured: cut, not rounded) */
static void cell_text(double v, char *t, int size) { vars_element_text(v, t, size); }

//--- the Function tab ------------------------------------------------------------------------

static int rows(void)
{
    int n = G3_N;
    while(n && g3_fn[n - 1].type == G3_NONE) n--;
    return n < G3_N ? n + 1 : G3_N;
}
static int parts(int i) { return g3_fn[i].type == G3_PARAM ? 3 : 1; }
static bool filled(int i)
{
    g3fn_t const *f = &g3_fn[i];
    if(is_template(f->type)) return true;
    for(int p = 0; p < g3_part_count(f->type); p++) if(f->e[p] && !m2_empty(f->e[p])) return true;
    return false;
}

bool g3_drawn(int i) { return g3_is_on(i) && filled(i); }

static int edit_row = -1, edit_part;    /* the line being typed */
static cursor_t const *edit_c;
static int held = -1;                   /* behind Tools the row looks as it did when they opened (measured) */
static g3fn_t held_fn;
static bool thumb;

/* rows above the line's top and below it, for part p; p of a rotated graph that is not typed: its name's line too */
static void part_size(int i, int p, int *up, int *down)
{
    g3fn_t const *f = &g3_fn[i];
    int w;
    *up = 0; *down = 21;
    if(is_template(f->type)) { *down = (f->type == G3_LINE && f->sub == 1) || (f->type == G3_PLANE && f->sub) ? 93 : 69; return; }
    if(p < g3_part_count(f->type) && f->e[p] && (!m2_empty(f->e[p]) || i == edit_row)) m2_measure(f->e[p], &w, up, down);
}
static bool named(int i) { return (g3_fn[i].type == G3_XROT || g3_fn[i].type == G3_YROT) && i != edit_row; }

static void pixels(int x, int y, uint32_t const *b, int w, int h, uint16_t c, int bot)
{
    for(int r = 0; r < h; r++) if(y + r >= 48 && y + r <= bot)
        for(int i = 0; i < w; i++) if(b[r] >> (31 - i) & 1) dpixel(FR_X + x + i, FR_Y + y + r, c);
}

/* the colour box: the line's colour with its stroke, the area's (measured: x 6-33, white round it on the bar) */
static void colour_box(int i, int L, bool lit, int bot)
{
    g3fn_t const *f = i == held ? &held_fn : &g3_fn[i];
    uint16_t edge = lit ? OS_WHITE : OS_BLACK, lc = popup_colours[f->line], ac = popup_colours[f->area], in = lit ? OS_BLACK : OS_WHITE;
    for(int r = 0; r < 17; r++) {
        int y = L + 3 + r;
        if(y < 48 || y > bot) continue;
        for(int x = 0; x < 28; x++) {
            bool rim = r == 0 || r == 16 || x == 0 || x == 27, corner = (r == 0 || r == 16) && (x == 0 || x == 27);
            if(corner) continue;
            rim |= (r == 1 || r == 15) && (x == 1 || x == 26);
            bool mid = x == 14, stroke = r >= 4 && r <= 11 && (x == 14 - r || x == 15 - r);
            uint16_t c = rim || mid ? (f->on ? edge : lc) : x < 14 ? (stroke ? (f->on ? OS_WHITE : lc) : f->on ? lc : in) : f->on ? ac : in;
            dpixel(FR_X + 6 + x, FR_Y + y, c);
        }
    }
}

/* a value in the middle of its line of 72 */
static void on_line(int x, int y, double v, uint16_t c)
{
    char t[24];
    cell_text(v, t, sizeof t);
    box(x, y + 18, x + 71, y + 18, c);
    put(x + 36 - os_text_width(OSF_MENU, t) / 2, y, OSF_MENU, c, t);
}

typedef struct { int16_t x; int8_t y; char const *t; } word_t;
/* rows of three values in a pair of tall brackets */
static void column(int x, int L, double const *v, uint16_t c)
{
    for(int k = 0; k < 3; k++) on_line(x + 10, L + 24 + 20 * k, v[k], c);
    for(int s = 0; s < 2; s++) {
        int bx = x + (s ? 90 : 0);
        box(bx, L + 24, bx, L + 84, c);
        box(s ? bx - 6 : bx, L + 24, s ? bx : bx + 6, L + 24, c);
        box(s ? bx - 6 : bx, L + 84, s ? bx : bx + 6, L + 84, c);
    }
}
static void vector_r(int x, int L, uint16_t c)
{
    /* r with its arrow and "=": the first of the cut formula r = r0 + tv */
    g3_text_t const *t = &g3_texts[GX_RTV];
    for(int r = 0; r < t->h; r++) for(int i = 0; i < 14 && i < t->w; i++) if(art[t->off + r * t->w + i]) {
        if(i == 13) box(x + 11, L + r, x + 18, L + r, c);
        else dpixel(FR_X + x + i, FR_Y + L + r, c);
    }
}

/* a template's equation under its name, the values on their lines (measured) */
static void template_row(int i, int L, uint16_t c)
{
    g3fn_t const *f = &g3_fn[i];
    double const *v = f->v;
    static word_t const w_sph[] = { { 43, 24, "(X-" }, { 147, 24, ")\xE5\xC2+(Y-" }, { 280, 24, ")\xE5\xC2" },
        { 55, 44, "+(Z-" }, { 170, 44, ")\xE5\xC2=" }, { 271, 44, "\xE5\xC2" }, { 0, 0, NULL } },
        w_gen[] = { { 43, 24, "X\xE5\xC2+Y\xE5\xC2+Z\xE5\xC2+" }, { 213, 24, "X+" }, { 309, 24, "Y" }, { 55, 44, "+" }, { 139, 44, "Z+" }, { 234, 44, "=0" }, { 0, 0, NULL } },
        w_pln[] = { { 115, 24, "X+" }, { 211, 24, "Y" }, { 67, 44, "+" }, { 151, 44, "Z+" }, { 246, 44, "= 0" }, { 0, 0, NULL } },
        w_two[] = { { 43, 24, "P1=(" }, { 163, 24, "," }, { 247, 24, "," }, { 331, 24, ")" }, { 43, 44, "P2=(" }, { 163, 44, "," }, { 247, 44, "," }, { 331, 44, ")" },
                    { 43, 64, "P3=(" }, { 163, 64, "," }, { 247, 64, "," }, { 331, 64, ")" }, { 0, 0, NULL } },
        w_dir[] = { { 43, 24, "P:(" }, { 151, 24, "," }, { 235, 24, "," }, { 319, 24, ")" }, { 43, 44, "V:(" }, { 151, 44, "," }, { 235, 44, "," }, { 319, 44, ")" }, { 0, 0, NULL } },
        w_frac[] = { { 43, 24, "X-" }, { 153, 24, "Y-" }, { 263, 24, "Z-" }, { 141, 37, "=" }, { 251, 37, "=" }, { 0, 0, NULL } },
        w_cyl[] = { { 43, 24, "R:" }, { 143, 24, "Z:(" }, { 247, 24, "~" }, { 331, 24, ")" }, { 43, 44, "X:" }, { 143, 44, "Y:" }, { 0, 0, NULL } };
    word_t const *w = NULL;
    static int16_t const at_sph[] = { 75, 24, 208, 24, 98, 44, 199, 44 }, at_gen[] = { 141, 24, 237, 24, 67, 44, 162, 44 },
        at_pln[] = { 43, 24, 139, 24, 79, 44, 174, 44 }, at_two[] = { 91, 24, 175, 24, 259, 24, 91, 44, 175, 44, 259, 44, 91, 64, 175, 64, 259, 64 },
        at_dir[] = { 79, 24, 163, 24, 247, 24, 79, 44, 163, 44, 247, 44 }, at_frac[] = { 67, 24, 177, 24, 286, 24, 55, 48, 165, 48, 275, 48 },
        at_cyl[] = { 67, 24, 175, 24, 259, 24, 67, 44, 175, 44 };
    int16_t const *at = NULL;
    int n = 0;
    if(f->type == G3_SPHERE) { w = f->sub ? w_gen : w_sph; at = f->sub ? at_gen : at_sph; n = 4; }
    else if(f->type >= G3_CYL) { w = w_cyl; at = at_cyl; n = 5; }
    else if(f->type == G3_PLANE && !f->sub) { w = w_pln; at = at_pln; n = 4; }
    else if(f->type == G3_PLANE && f->sub == 2) { w = w_two; at = at_two; n = 9; }
    else if(f->type == G3_LINE && f->sub == 2) { w = w_two; at = at_two; n = 6; }
    else if(f->type == G3_LINE && f->sub == 3) { w = w_dir; at = at_dir; n = 6; }
    else if(f->type == G3_LINE && !f->sub) {
        w = w_frac; at = at_frac; n = 6;
        static int16_t const bar[3][2] = { { 43, 138 }, { 153, 248 }, { 263, 357 } };
        for(int k = 0; k < 3; k++) box(bar[k][0], L + 44, bar[k][1], L + 45, c);
    }
    else if(f->type == G3_LINE) {
        vector_r(44, L + 43, c);
        column(67, L, v, c);
        put(159, L + 44, OSF_MENU, c, "+t");
        column(183, L, v + 3, c);
    }
    else {
        vector_r(19, L + 43, c);
        for(int k = 0; k < 3; k++) column(42 + 116 * k, L, v + 3 * k, c);
        put(134, L + 44, OSF_MENU, c, "+s");
        put(250, L + 44, OSF_MENU, c, "+t");
    }
    for(int k = 0; k < n; k++) on_line(at[2 * k], L + at[2 * k + 1], v[k], c);
    for(; w && w->t && (w->y < 60 || n == 9); w++) put(w->x, L + w->y, OSF_MENU, c, w->t);
}

static char const *const type_name[] = { "", "", "", "\x90-Axis Rotate", "\xE6\xF0-Axis Rotate", "Line", "Plane", "Sphere", "Cylinder", "Cone" };

static void row_line(int i, int p, int y, bool lit, int bot)
{
    static char const *const xyz[3] = { "Xst=", "Yst=", "Zst=" };
    g3fn_t const *f = &g3_fn[i];
    bool typed = i == edit_row && p == edit_part;
    uint16_t c = typed ? popup_colours[f->line] : lit ? OS_WHITE : OS_BLACK;
    char t[8];
    if(!p && !named(i)) { snprintf(t, sizeof t, "%d:", i + 1); put(40, y, OSF_MATH, c, t); }
    if(!f->type) return;
    int x = put(76, y, OSF_MATH, c, f->type == G3_PARAM ? xyz[p] : f->type == G3_Z ? "Z=" : "Y=");
    expr_t *e = f->e[p];
    if(typed) {
        field_keep_x = at_right(318);
        field_lmark_dx = 2;
        field_line(e, edit_c, x, at_right(377), y, 48, bot);
        field_keep_x = 0;
        field_lmark_dx = 1;
        return;
    }
    if(!e || m2_empty(e)) return;
    int cy0, cy1, cx0, cx1, w, up, dn;
    m2_clip_get(&cy0, &cy1, &cx0, &cx1);
    m2_measure(e, &w, &up, &dn);
    m2_clip_x(cx0, at_right(lit ? 357 : 360));
    if(lit) m2_draw_color(e, x, y, OS_WHITE);
    else m2_draw(e, x, y, NULL);
    m2_clip_x(cx0, cx1);
    if(x + w <= at_right(360) || lit) return;
    static uint16_t const arrow[15] = { 0x6000, 0x7800, 0x7e00, 0x6f80, 0x63e0, 0x60f8, 0x603e, 0x600f, 0x603e, 0x60f8, 0x63e0, 0x6f80, 0x7e00, 0x7800, 0x6000 };
    for(int r = 0; r < 15; r++) if(y + 3 + r >= 48 && y + 3 + r <= bot)
        for(int b = 0; b < 16; b++) dpixel(FR_X + at_right(360) + b, FR_Y + y + 3 + r, arrow[r] >> (15 - b) & 1 ? BLUE : OS_WHITE);
}

static int bar_end(bool scrolls) { return scrolls ? list_end(true) - 1 : list_end(false); }
static void lit_bar(int y0, int y1, int bot)
{
    if(y0 < 48) y0 = 48;
    if(y1 > bot) y1 = bot;
    if(y1 < y0) return;
    box(0, y0, bar_end(thumb), y1, OS_BLACK);
    theme_sel_rect(FR_X, FR_Y + y0, FR_X + bar_end(thumb), FR_Y + y1);
}

static void draw_function(void)
{
    static int scroll;
    int n = rows(), bot = at_bottom(192), lit = edit_row >= 0 ? -2 : fsel;
    int top[G3_N + 1][3], base[G3_N][3], end[G3_N][3], y = 48, lines = 1;
    if(fsel > n) fsel = n;
    for(int i = 0; i < n; i++) for(int p = 0; p < parts(i); p++) {
        int up, dn;
        part_size(i, p, &up, &dn);
        top[i][p] = y;
        base[i][p] = y + up;
        if(!p && named(i)) base[i][p] = y + 24 + up;
        end[i][p] = base[i][p] + dn + 2;
        y = end[i][p] + 1;
        lines += is_template(g3_fn[i].type) ? (dn + 3) / 24 : named(i) ? 2 : 1;
    }
    top[n][0] = y;
    int at = edit_row >= 0 ? edit_row : fsel, ap = edit_row >= 0 ? edit_part : fpart, a = 48, b = 71;
    if(at >= n) { a = y; b = y + 23; }
    else if(at >= 0) { a = top[at][ap]; b = end[at][ap]; }
    if(at < 0) scroll = 0;
    if(b - scroll > bot - 1) scroll = b - bot + 1;
    if(a - scroll < 48) scroll = a - 48;
    if(scroll < 0) scroll = 0;
    int all = (y - 48 + 24 + 23) / 24, view = (bot - 47) / 24;
    thumb = lines > view;

    os_clear();
    m2_clip(48, bot);
    for(int i = 0; i < n; i++) {
        g3fn_t const *f = &g3_fn[i];
        if(end[i][parts(i) - 1] - scroll < 48 || top[i][0] - scroll > bot) continue;
        for(int p = 0; p < parts(i); p++) {
            int L = base[i][p] - scroll;
            bool s = lit == i && p == fpart;
            if(s) lit_bar(top[i][p] - scroll, end[i][p] - scroll, bot);
            uint16_t c = s ? OS_WHITE : OS_BLACK;
            int T = top[i][p] - scroll;
            if(is_template(f->type) || named(i)) {
                char t[32];
                snprintf(t, sizeof t, "%d:%s", i + 1, type_name[f->type]);
                put(40, T, OSF_MATH, c, t);
            }
            if(is_template(f->type)) template_row(i, L, c);
            else row_line(i, p, L, s, bot);
            if(!p && filled(i) && (i != edit_row || edit_part)) colour_box(i, named(i) ? L - 24 : L, s, bot);
            if(s) pixels(at_right(354), named(i) || is_template(f->type) ? T : L, more_icon, 25, 24, OS_WHITE, bot);
        }
    }
    m2_clip(0, FR_H - 1);
    if(y - scroll <= bot) conic_pill(at_right(290), y - scroll, 89, "Execute", lit == n);
    /* what a scrolled list drew over the header and under the tabs */
    box(0, 23, FR_W - 1, 47, OS_WHITE);
    if(lit == -1) { box(0, 24, bar_end(thumb), 47, OS_BLACK); theme_sel_rect(FR_X, FR_Y + 24, FR_X + bar_end(thumb), FR_Y + 47); }
    put(6, 27, OSF_MENU, lit == -1 ? OS_WHITE : OS_BLACK, "View Window");
    static uint8_t const chev[10] = { 0xc0, 0xe0, 0x70, 0x38, 0x1c, 0x1c, 0x38, 0x70, 0xe0, 0xc0 };
    for(int r = 0; r < 10; r++) for(int i = 0; i < 6; i++) if(chev[r] >> (7 - i) & 1) dpixel(FR_X + at_right(366) + i, FR_Y + 31 + r, lit == -1 ? OS_WHITE : OS_BLACK);
    if(thumb) {
        int h = bot - 49, u = (scroll + 23) / 24, y0 = 48 + u * h / all, y1 = 47 + (u + view) * h / all;
        box(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
        box(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
    }
    g3_status();
    box(0, bot, FR_W - 1, bot, OS_WHITE);
    g3_tabs(0);
}
static void behind_row(void) { draw_function(); }

/* the names Trace and Graph Solve show: "1: Sphere", "1:Z=X^2-Y^2", a rotated graph's and a Parametric's lines */
void g3_row_name(int i, char *out, int size, int line)
{
    g3fn_t const *f = &g3_fn[i];
    char e[200] = "";
    out[0] = 0;
    int np = g3_part_count(f->type), rot = f->type == G3_XROT || f->type == G3_YROT;
    if(line > (rot ? 1 : np > 1 ? np - 1 : 0)) return;
    if(!np || (rot && !line)) { snprintf(out, size, "%d: %s", i + 1, type_name[f->type]); return; }
    int p = rot ? 0 : line;
    if(f->e[p]) (os_extras ? m2_to_label : m2_to_os)(f->e[p], e, sizeof e);
    /* CRITGRAPHFIX (+ on): x as y beside it, small and slanted: Z=X^2-y^2 */
    for(char *q = e; os_extras && *q; q++) if((uint8_t)*q >= 0xE5 && (uint8_t)*q <= 0xE7 && q[1]) q++; else if(*q == 'X') *q = '\x90';
    if(np == 3) { if(line) snprintf(out, size, "%c=%s", "XYZ"[p], e); else snprintf(out, size, "%d: X=%s", i + 1, e); }
    else if(rot) snprintf(out, size, "Y=%s", e);
    else snprintf(out, size, "%d:Z=%s", i + 1, e);
}

//--- typing a row ---------------------------------------------------------------------------

/* CATALOG on a row (measured): its letters, Absolute Value and the hyperbolic functions only */
static void row_catalog(cursor_t *c)
{
    int t = g3_fn[fsel].type, one = t == G3_XROT || t == G3_YROT;
    popitem_t const all[4] = { { t == G3_PARAM ? "S" : "X", NULL, 0 }, { t == G3_PARAM ? "T" : "Y", NULL, 0 }, { "Absolute Value", NULL, 0 }, { "Hyperbolic Calc", NULL, POP_CHEVRON } };
    popitem_t it[4] = { all[0], all[1 + one], all[2 + one], all[3] };
    static popitem_t const hy[6] = { { "sinh", NULL, 0 }, { "cosh", NULL, 0 }, { "tanh", NULL, 0 }, { "sinh\xE5\xCA", NULL, 0 }, { "cosh\xE5\xCA", NULL, 0 }, { "tanh\xE5\xCA", NULL, 0 } };
    static char const *const nm[6] = { "sinh(", "cosh(", "tanh(", "sinh\xE5\xCA(", "cosh\xE5\xCA(", "tanh\xE5\xCA(" };
    int r = 0;
    while((r = popup_list("Catalog", it, 4 - one, r, behind_row)) >= 0) {
        if(r && one) r++;
        if(r < 2) m2_insert_char(c, all[r].label[0]);
        else if(r == 2) m2_insert_template(c, IT_ABS);
        else {
            int h = popup_list("Catalog > Hyperbolic Calc", hy, 6, 0, behind_row);
            if(h < 0 && popup_exit_key == K_BACK) { r -= one; continue; }
            if(h >= 0) catalog_insert_name(c, nm[h]);
        }
        return;
    }
}
/* VARIABLE on a row (measured): the letters only */
static void row_variable(cursor_t *c)
{
    varmenu_whole_frame = varmenu_letters = true;
    varmenu_run(c, behind_row);
    varmenu_whole_frame = varmenu_letters = false;
}

/* an entered row has its open brackets closed (measured, as Graph&Table's) */
static void close_brackets(expr_t *e)
{
    if(!e) return;
    int depth = 0;
    for(int k = 0; k < e->n; k++) {
        item_t const *it = &e->it[k];
        close_brackets(it->a); close_brackets(it->b); close_brackets(it->c); close_brackets(it->d);
        if(it->kind != IT_CHAR) continue;
        if(it->code == '(') depth++;
        else if(it->code == ')') { if(depth) depth--; }
        else if(it->code >= TOK_BASE || (it->code >= 0xD000 && it->code < 0xE000)) {
            char const *t = m2_token_text(it->code);
            if(t && *t && t[strlen(t) - 1] == '(') depth++;
        }
    }
    cursor_t c = { e, e->n };
    while(depth-- > 0) m2_insert_char(&c, ')');
}

static void next_stop(int d)
{
    int n = rows();
    if(fsel >= 0 && fsel < n && fpart + d >= 0 && fpart + d < parts(fsel)) { fpart += d; return; }
    fsel += d;
    if(fsel < -1) fsel = n;
    if(fsel > n) fsel = -1;
    fpart = d < 0 && fsel >= 0 && fsel < n ? parts(fsel) - 1 : 0;
}

/* the lit line typed: first: the key that starts it afresh, -1 from its start, -2 from its end */
static void type_line(int first)
{
    g3fn_t *f = &g3_fn[fsel];
    int i = fsel, p = fpart;
    if(!f->e[p]) f->e[p] = m2_new(NULL, 0, false);
    expr_t *e = f->e[p], *old = m2_copy(e, NULL, 0);
    cursor_t c = { e, first == -2 ? e->n : 0 };
    char const *var = f->type == G3_PARAM ? "T" : "X";
    bool store = false;
    int k = first;
    if(k == K_VARIABLE || (k == K_CATALOG && !keypad_mod())) {
        /* (measured: BACK out of either list leaves the row as it was) */
        expr_t *n = m2_new(NULL, 0, false);
        cursor_t nc = { n, 0 };
        if(k == K_VARIABLE) row_variable(&nc);
        else row_catalog(&nc);
        if(m2_empty(n)) { m2_free(n); m2_free(old); return; }
        m2_free(e);
        f->e[p] = e = n;
        c = nc;
        k = -1;
    }
    edit_row = i; edit_part = p; edit_c = &c;
    if(k >= 0) { m2_clear(e); c = (cursor_t){ e, 0 }; }
    while(1) {
        if(k >= 0) {
            if(k == K_XTT && !keypad_mod()) { m2_insert_string(&c, var); os_typed(); }
            else if(k == K_VARIABLE) row_variable(&c);
            else if(k == K_CATALOG && !keypad_mod()) row_catalog(&c);
            /* (V110AUDITGRAPH, measured) LEFT at the start goes to the end, RIGHT at the end to the start */
            else if(!keypad_mod() && c.e == e && ((k == K_LEFT && !c.pos) || (k == K_RIGHT && c.pos == e->n))) c.pos = c.pos ? 0 : e->n;
            else keypad_type(&c, k);
        }
        draw_function();
        dupdate();
        k = key_wait();
        if(k == K_EXE || k == K_OK) { if(m2_empty(e)) { k = -1; continue; } store = true; break; }
        if(k == K_AC) { m2_clear(e); c = (cursor_t){ e, 0 }; k = -1; }
        if(k == K_BACK || k == K_HOME) { g3_go_home = k == K_HOME; break; }
    }
    edit_row = -1; edit_c = NULL;
    if(!store) { m2_free(e); f->e[p] = old; return; }
    if(old) m2_free(old);
    close_brackets(e);
    f->on = true;
    live = false;
    next_stop(1);
}

//--- the templates' lists --------------------------------------------------------------------

static void list_row(int y, bool s, bool scrolls)
{
    if(!s) return;
    int x1 = bar_end(scrolls);
    box(0, y, x1, y + 47, OS_BLACK);
    theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 47);
}

/* 0 Template, 1 Line, 2 Plane, 3 Sphere */
static int l_which, l_sel, l_top;
static void draw_templates(void)
{
    static char const *const title[4] = { "Select Template", "Select Line Type", "Select Plane Type", "Select Sphere Type" };
    static uint8_t const pic[4][5] = { { GI_LINE, GI_PLANE, GI_SPHERE, GI_CYL, GI_CONE }, { GI_LINE, GI_LINE_RV, GI_LINE_2P, GI_LINE_PV },
        { GI_PLANE, GI_PLANE_UV, GI_PLANE_3P }, { GI_SPHERE_R, GI_SPHERE } };
    static char const *const nm[4][5][2] = { { { "Line" }, { "Plane" }, { "Sphere" }, { "Cylinder" }, { "Cone" } },
        { { 0 }, { 0 }, { "Line through 2 points" }, { "Through point (X\xE5\xD0,Y\xE5\xD0,Z\xE5\xD0)", "Direction vector [a,b,c]" } },
        { { "aX+bY+cZ+d=0" }, { 0 }, { "Plane through 3 points" } },
        { { "(X-a)\xE5\xC2+(Y-b)\xE5\xC2+(Z-c)\xE5\xC2=r\xE5\xC2" }, { "X\xE5\xC2+Y\xE5\xC2+Z\xE5\xC2", "+aX+bY+cZ+d=0" } } };
    static uint8_t const count[4] = { 5, 4, 3, 2 };
    int n = count[l_which], w = l_which;
    os_clear();
    put(0, 24, OSF_MATH, BLUE, title[w]);
    for(int i = l_top, y = 48; i < n && page_row(y, 48, 48, TO_TABS); i++, y += 48, page_row_end()) {
        bool s = i == l_sel;
        uint16_t c = s ? OS_WHITE : OS_BLACK;
        list_row(y, s, n > 3);
        char const *const *t = nm[w][i];
        if(!t[0]) text_art(w == 1 ? (i ? GX_RTV : GX_FRAC) : GX_RSUTV, 0, y, c);
        else if(t[1]) { put(18, y + 4, OSF_MENU, c, t[0]); put(18, y + 24, OSF_MENU, c, t[1]); }
        else put(18, y + 15, OSF_MENU, c, t[0]);
        icon(pic[w][i], at_right(288), y + 4, s);
        static uint8_t const chev[10] = { 0xc0, 0xe0, 0x70, 0x38, 0x1c, 0x1c, 0x38, 0x70, 0xe0, 0xc0 };
        for(int r = 0; r < 10; r++) for(int b = 0; b < 6; b++) if(chev[r] >> (7 - b) & 1) dpixel(FR_X + at_right(366) + b, FR_Y + y + 19 + r, c);
    }
    if(n > 3) {
        int track = at_bottom(144), y0 = 48 + track * l_top / n, y1 = 48 + track * (l_top + 3) / n - 1, x = LIST_SB_X - 1;
        box(x, y0, x, y1, OS_BLACK);
        box(x - 1, y0 + 1, x + 1, y1 - 1, OS_BLACK);
    }
    g3_status();
    g3_tabs(0);
}
static int pick_template(int which, int *sel, int *top)
{
    static uint8_t const count[4] = { 5, 4, 3, 2 };
    int n = count[which];
    while(1) {
        if(*sel < *top) *top = *sel;
        if(*sel > *top + 2) *top = *sel - 2;
        l_which = which; l_sel = *sel; l_top = *top;
        draw_templates();
        dupdate();
        int k = key_wait();
        if(k == K_UP) *sel = list_step(k, *sel, n);
        if(k == K_DOWN) *sel = list_step(k, *sel, n);
        if(k == K_OK || k == K_EXE || k == K_RIGHT) return *sel;       /* (V110AUDITGRAPH, measured: RIGHT and LEFT too) */
        if(k == K_HOME) { g3_go_home = true; return -1; }
        if(k == K_BACK || (k == K_LEFT && which)) return -1;
        if(k == K_SETTINGS) { g3_settings(draw_templates); if(g3_go_home) return -1; }
    }
}

//--- the templates' forms ----------------------------------------------------------------------

static g3fn_t form;                     /* the template being filled in */
static int f_sel, f_top;
static bool f_typing, f_blank;          /* f_blank: AC on typed text leaves the line empty until the next key */
static expr_t const *typed_e;
static cursor_t const *typed_c;

typedef struct { uint8_t across, down; bool columns; int16_t x[4]; int16_t y[3]; } grid_t;
/* where the cells are: across x down; columns: the values go down them (r0, u, v) */
static grid_t const *form_grid(void)
{
    static grid_t const two = { 3, 2, false, { 39, 123, 207 }, { 96, 146 } }, pts2 = { 3, 2, false, { 39, 123, 207 }, { 96, 120 } },
        pts3 = { 3, 3, false, { 39, 123, 207 }, { 96, 120, 144 } }, rv = { 2, 3, true, { 39, 207 }, { 96, 120, 144 } },
        ruv = { 3, 3, true, { 39, 165, 291 }, { 96, 120, 144 } }, one = { 4, 1, false, { 39, 123, 207, 291 }, { 96 } };
    if(form.type == G3_LINE) return form.sub == 1 ? &rv : form.sub == 2 ? &pts2 : &two;
    if(form.type == G3_PLANE && form.sub) return form.sub == 1 ? &ruv : &pts3;
    return &one;
}
static int form_n(void) { grid_t const *g = form_grid(); return g->across * g->down; }

static void bracket(int x, int y0, int y1, bool right)
{
    box(x, y0, x, y1, OS_BLACK);
    int a = right ? x - 6 : x, b = right ? x : x + 6;
    box(a, y0, b, y0, OS_BLACK);
    box(a, y1, b, y1, OS_BLACK);
}

static void big_value(double v)
{
    if(v == 0 || (fabs(v) >= 0.01 && fabs(v) < 1e10)) {
        char t[32];
        ev_num_text(v, 10, (char)0x87, t, sizeof t);
        put(at_right(378) - os_text_width(OSF_MATH, t), at_bottom(168), OSF_MATH, OS_BLACK, t);
        return;
    }
    expr_t *e = m2_new(NULL, 0, false);
    value_t w = { 0 };
    int W, up, dn;
    w.d = v;
    ev_show(w, 2, e);
    m2_measure(e, &W, &up, &dn);
    m2_draw_color(e, at_right(378) - W, at_bottom(168), OS_BLACK);
    m2_free(e);
}

static void draw_form(void)
{
    grid_t const *g = form_grid();
    static char const *const h_xyz[4] = { "X\xE5\xD0", "Y\xE5\xD0", "Z\xE5\xD0" }, *const h_XYZ[4] = { "X", "Y", "Z" }, *const h_abcd[4] = { "a", "b", "c", "d" }, *const h_abcr[4] = { "a", "b", "c", "r" };
    static uint8_t const pic[4][4] = { { GI_LINE, GI_LINE_RV, GI_LINE_2P, GI_LINE_PV }, { GI_PLANE, GI_PLANE_UV, GI_PLANE_3P }, { GI_SPHERE_R, GI_SPHERE } };
    os_clear();
    int t = form.type, s = form.sub;
    if(t == G3_LINE && s == 0) text_art(GX_FRAC, 0, 21, BLUE);
    if(t == G3_LINE && s == 1) text_art(GX_RTV, 0, 21, BLUE);
    if(t == G3_LINE && s == 2) put(18, 36, OSF_MENU, BLUE, "Line through 2 points");
    if(t == G3_LINE && s == 3) { put(18, 25, OSF_MENU, BLUE, "Through point (X\xE5\xD0,Y\xE5\xD0,Z\xE5\xD0)"); put(18, 45, OSF_MENU, BLUE, "Direction vector [a,b,c]"); }
    if(t == G3_PLANE && s == 0) put(18, 36, OSF_MENU, BLUE, "aX+bY+cZ+d=0");
    if(t == G3_PLANE && s == 1) text_art(GX_RSUTV, 0, 21, BLUE);
    if(t == G3_PLANE && s == 2) put(18, 36, OSF_MENU, BLUE, "Plane through 3 points");
    if(t == G3_SPHERE && s == 0) put(18, 36, OSF_MENU, BLUE, "(X-a)\xE5\xC2+(Y-b)\xE5\xC2+(Z-c)\xE5\xC2=r\xE5\xC2");
    if(t == G3_SPHERE && s == 1) { put(18, 25, OSF_MENU, BLUE, "X\xE5\xC2+Y\xE5\xC2+Z\xE5\xC2"); put(18, 45, OSF_MENU, BLUE, "+aX+bY+cZ+d=0"); }
    icon(pic[t - G3_LINE][s], at_right(306), 26, false);
    /* the headings over their lines */
    bool two = t == G3_LINE && (s == 0 || s == 3);
    for(int r = 0; r < (two ? 2 : 1); r++) for(int c = 0; c < g->across; c++) {
        int x = g->x[c], y = 90 + 50 * r;
        box(x, y, x + 71, y, OS_BLACK);
        if(g->columns) { text_art(c == 0 ? GX_HR0 : c == 1 && g->across == 3 ? GX_HU : GX_HV, x - 1, 68, OS_BLACK); continue; }
        char const *h = (two ? (r ? h_abcd : h_xyz) : g->across == 3 ? h_XYZ : t == G3_SPHERE && !s ? h_abcr : h_abcd)[c];
        put(x + 27, y - 18, OSF_MENU, OS_BLACK, h);
    }
    for(int d = 0; d < g->down; d++) for(int c = 0; c < g->across; c++) {
        int k = g->columns ? 3 * c + d : g->across * d + c, x = g->x[c], y = g->y[d];
        bool lit = k == f_sel;
        char v[24];
        if(lit) { box(x, y, x + 71, y + 20, OS_BLACK); theme_sel_rect(FR_X + x, FR_Y + y, FR_X + x + 71, FR_Y + y + 20); }
        cell_text(form.v[k], v, sizeof v);
        put(x + 72 - os_text_width(OSF_MENU, v), y + 3, OSF_MENU, lit ? OS_WHITE : OS_BLACK, v);
    }
    int last = g->y[g->down - 1];
    if(g->columns) for(int c = 0; c < g->across; c++) {
        bracket(g->x[c] - 9, 99, 159, false);
        bracket(g->x[c] + 81, 99, 159, true);
        for(int d = 0; d < 3; d++) put(g->x[c] - 25, g->y[d] + 3, OSF_MENU, OS_BLACK, h_XYZ[d]);
    }
    else if(two) for(int r = 0; r < 2; r++) { bracket(30, g->y[r] + 3, g->y[r] + 15, false); bracket(288, g->y[r] + 3, g->y[r] + 15, true); }
    else if(g->down == 1) { bracket(30, 99, 111, false); bracket(372, 99, 111, true); }
    else {
        bracket(30, 99, last + 15, false);
        bracket(288, 99, last + 15, true);
        for(int d = 0; d < g->down; d++) { char p[2] = { '1' + d, 0 }; put(2, g->y[d] + 3, OSF_MENU, OS_BLACK, "P"); put(4 + os_text_width(OSF_MENU, "P"), g->y[d] + 3, OSF_MENU, OS_BLACK, p); }
    }
    if(f_typing) field_line(typed_e, typed_c, 0, FR_W, at_bottom(168), 0, at_bottom(192));
    else if(!f_blank) big_value(form.v[f_sel]);
    g3_status();
    g3_tabs(0);
}

static void form_behind(void) { behind = true; draw_form(); behind = false; }

/* a value typed in a cell; false: left */
static bool eq_digit(uint16_t c) { return (c >= '0' && c <= '9') || c == '.'; }
/* the x10 key types the small x10 on the line, whatever its setting (measured) */
static void form_key(cursor_t *c, int k)
{
    if(k == K_EXP10 && !keypad_mod()) m2_insert_char(c, 0x0F);
    else field_type(c, k, form_behind);
}
static bool cell_line(int first, double *out);
extern bool keypad_flat, keypad_line;   /* calc.c */
static bool type_cell(int first, double *out)
{
    bool flat = keypad_flat, one = keypad_line;
    keypad_flat = keypad_line = true;       /* V110AUDITGRAPH (measured): 1⌟2, √(2: one line (a fraction went under the tab bar) */
    bool ok = cell_line(first, out);
    keypad_flat = flat;
    keypad_line = one;
    return ok;
}
static bool cell_line(int first, double *out)
{
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    bool ok = false;
    typed_e = e; typed_c = &c;
    if(first < 0) {         /* (V110AUDITGRAPH, measured: Tools > Edit: the value, the cursor before it) */
        conic_value_expr(e, *out);
        c.pos = 0;
    }
    else form_key(&c, first);
    while(!m2_empty(e)) {
        f_typing = true;
        draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) {
            char a[160];
            m2_to_ascii(e, a, sizeof a);
            ev_value_err = 0;
            if(e->it[0].code != 0x0F && ev_value(a, out)) { ok = true; break; }
            popup_message(ev_message(ev_value_err ? ev_value_err : EV_SYNTAX), NULL, form_behind);
            /* the cursor (measured): 1/0 before the 0, /3 at the start */
            if(ev_value_err && ev_value_err != EV_SYNTAX)
                while(c.pos > 0 && e->it[c.pos - 1].kind == IT_CHAR && (eq_digit(e->it[c.pos - 1].code))) c.pos--;
            else if(!eq_digit(e->it[0].code)) c = (cursor_t){ e, 0 };
            continue;
        }
        if(k == K_AC) f_blank = true;
        if(k == K_AC || k == K_BACK) break;
        if(k == K_HOME) { g3_go_home = true; break; }
        if(k == K_UP || k == K_DOWN) continue;
        form_key(&c, k);
    }
    if(m2_empty(e)) f_blank = true;     /* (V110AUDITGRAPH, measured: DEL to nothing, as AC) */
    f_typing = false;
    typed_e = NULL;
    m2_free(e);
    return ok;
}

/* V110AUDITGRAPH (measured): TOOLS in a template's form: another form of the same shape (each keeps its values),
   Edit (the lit value, the cursor before it), Delete All (every value 0) */
static bool form_confirm(void)
{
    static char const *const yn[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;
    bool ok = popup_ask("Delete All?", yn, 2, form_behind) == 0;
    popup_ask_title_y = 45;
    return ok;
}
static double kept[4][9];       /* each form's values, while the template is open */
static void form_tools(void)
{
    static popitem_t const it[3] = { { "Change Equation Type", NULL, POP_CHEVRON }, { "Edit", NULL, 0 }, { "Delete All", NULL, 0 } };
    static char const *const nm[3][4] = { { "Cartesian Equation", "Vector Equation", "2 points", "Point & Vector" },
        { "Cartesian Equation", "Vector Equation", "3 points" }, { "Cart. Equation (factored)", "Cart. Equation (expanded)" } };
    int s = 0, w = form.type - G3_LINE, n = 4 - w;
    while((s = popup_list("Tools", it, 3, s, form_behind)) == 0) {
        popitem_t o[4];
        for(int i = 0; i < n; i++) o[i] = (popitem_t){ nm[w][i], NULL, POP_CHECK_ANY | (i == form.sub ? POP_CHECK : 0) };
        int r = popup_list("Tools > Change Equation Type", o, n, 0, form_behind);
        if(r < 0 && popup_exit_key != K_HOME) continue;
        if(r >= 0 && r != form.sub) {
            memcpy(kept[form.sub], form.v, sizeof form.v);
            form.sub = r;
            memcpy(form.v, kept[r], sizeof form.v);
            f_sel = 0;
        }
        break;
    }
    if(popup_exit_key == K_HOME) { g3_go_home = true; return; }
    if(s == 1 && type_cell(-1, &form.v[f_sel]) && f_sel < form_n() - 1) f_sel++;
    if(s == 2 && form_confirm()) { memset(form.v, 0, sizeof form.v); f_sel = 0; }
}

/* true: the template is stored (its values are good) */
static bool cells_form(void)
{
    grid_t const *g = form_grid();
    int n = form_n();
    memset(kept, 0, sizeof kept);
    f_sel = 0;
    f_typing = f_blank = false;
    while(!g3_go_home) {
        draw_form();
        dupdate();
        f_blank = false;
        int k = key_wait(), c = g->columns ? f_sel / 3 : f_sel % g->across, d = g->columns ? f_sel % 3 : f_sel / g->across;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(field_popup_key(k) || eq_types_something(k)) {
            if(type_cell(k, &form.v[f_sel]) && f_sel < n - 1) f_sel++;
            continue;
        }
        keypad_mod_clear();
        if(k == K_HOME) g3_go_home = true;
        else if(k == K_BACK) return false;
        else if(k == K_SETTINGS) g3_settings(form_behind);
        else if(k == K_TOOLS) { form_tools(); g = form_grid(); n = form_n(); continue; }
        else if(k == K_RIGHT || k == K_LEFT) {
            int o = (d * g->across + c + (k == K_RIGHT ? 1 : n - 1)) % n;
            c = o % g->across; d = o / g->across;
        }
        else if(k == K_UP || k == K_DOWN) d = (d + (k == K_DOWN ? 1 : g->down - 1)) % g->down;
        else if(k == K_OK || k == K_EXE) {
            double q[6];
            if(g3_shape(&form, q)) return true;
            popup_message("Invalid Setting", NULL, form_behind);
        }
        f_sel = g->columns ? 3 * c + d : g->across * d + c;
    }
    return false;
}

/* Cylinder and Cone: rows (measured: the Center Point's own row is not a stop) */
static void draw_rows(void)
{
    static char const *const nm[6] = { "Radius:", "Zmin  :", "Zmax  :", "Center Point", "   X  :", "   Y  :" };
    static uint8_t const val[6] = { 0, 1, 2, 0, 3, 4 };
    os_clear();
    put(0, 24, OSF_MATH, BLUE, type_name[form.type]);
    icon(form.type == G3_CYL ? GI_CYL : GI_CONE, at_right(300), 28, false);
    if(f_sel < f_top) f_top = f_sel;
    if(f_sel > f_top + 4) f_top = f_sel - 4;
    for(int i = f_top, y = 72; i < 7 && page_row(y, 24, 72, TO_TABS); i++, y += 24, page_row_end()) {
        bool lit = i == f_sel && !f_typing;
        if(i == 6) { conic_pill(at_right(290), y, 89, "Execute", lit); page_row_end(); break; }
        uint16_t c = lit ? OS_WHITE : OS_BLACK;
        if(lit) {
            int x1 = bar_end(true);
            box(0, y, x1, y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 23);
            conic_mask(CM_PENCIL, at_right(362) - 362, y - 72, OS_WHITE);
        }
        put(0, y, OSF_MATH, c, nm[i]);
        if(i == 3) continue;
        if(i == f_sel && f_typing) conic_edit_draw(126, y);
        else conic_value_draw(form.v[val[i]], 126, y, c);
    }
    int y0 = 72 + 119 * f_top / 7, y1 = 71 + 119 * (f_top + 5) / 7;
    box(LIST_SB_X - 2, y0 + 1, LIST_SB_X, y1 - 1, OS_BLACK);
    box(LIST_SB_X - 1, y0, LIST_SB_X - 1, y1, OS_BLACK);
    g3_status();
    g3_tabs(0);
}
static void rows_behind(void) { behind = true; draw_rows(); behind = false; }
static bool rows_form(void)
{
    static uint8_t const val[6] = { 0, 1, 2, 0, 3, 4 };
    f_sel = f_top = 0;
    f_typing = false;
    while(!g3_go_home) {
        draw_rows();
        dupdate();
        int k = key_wait(), d = 0;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        bool types = eq_types_something(k) || (os_extras && field_popup_key(k)), enter = k == K_OK || k == K_EXE || (k == K_RIGHT && f_sel < 6);
        if(f_sel < 6 && (types || enter)) {
            f_typing = true;
            conic_go_home = false;
            if(conic_edit(&form.v[val[f_sel]], enter ? -1 : k, rows_behind)) d = 1;
            f_typing = false;
            g3_go_home = conic_go_home;
        }
        else if(!types) keypad_mod_clear();
        if(enter && f_sel == 6) {
            double q[6];
            if(g3_shape(&form, q)) return true;
            popup_message("Invalid Setting", NULL, rows_behind);
        }
        if(k == K_HOME) g3_go_home = true;
        if(k == K_BACK) return false;
        if(k == K_SETTINGS) g3_settings(rows_behind);
        if(k == K_UP) d = -1;
        if(k == K_DOWN) d = 1;
        if(d) do f_sel = (f_sel + 7 + d) % 7; while(f_sel == 3);
    }
    return false;
}

static void clear_row(int i)
{
    g3fn_t *f = &g3_fn[i];
    for(int p = 0; p < 3; p++) if(f->e[p]) m2_free(f->e[p]);
    static uint8_t const col[G3_N] = { 1, 2, 4 };
    *f = (g3fn_t){ .on = true, .line = col[i], .area = col[i] };
}

/* the template in form goes into the lit row */
static void store_form(void)
{
    g3fn_t *f = &g3_fn[fsel];
    uint8_t l = f->line, a = f->area;
    clear_row(fsel);
    *f = form;
    f->line = l; f->area = a; f->on = true;
    live = false;                       /* (measured: the row stays lit) */
}

/* Type > Templates: the lists, one in the other; BACK goes up one (measured) */
static void templates(int direct)
{
    int sel = direct < 0 ? 0 : direct, top = 0;
    while(!g3_go_home && (direct >= 0 || pick_template(0, &sel, &top) >= 0)) {
        direct = -1;
        int s2 = 0, t2 = 0;
        while(1) {
            int sub = sel < 3 ? pick_template(sel + 1, &s2, &t2) : 0;
            if(sub < 0) break;
            form = (g3fn_t){ .type = G3_LINE + sel, .sub = sub };
            if(sel < 3 ? cells_form() : rows_form()) { store_form(); return; }
            if(sel >= 3 || g3_go_home) break;
        }
    }
}

static void pick_type(void)
{
    g3fn_t *f = &g3_fn[fsel];
    char const *const nm[5] = { "Templates", "Z=", "Parametric", type_name[G3_XROT], type_name[G3_YROT] };
    int cur = !f->type ? -1 : is_template(f->type) ? 0 : f->type;
    popitem_t it[5];
    for(int i = 0; i < 5; i++) it[i] = (popitem_t){ nm[i], NULL, POP_CHECK_ANY | (i == cur ? POP_CHECK : 0) };
    popup_title_left = true;
    popup_right_picks = false;
    int r = popup_list("Type:", it, 5, 0, draw_function);
    popup_title_left = false;
    popup_right_picks = true;
    if(r < 0) { if(popup_exit_key == K_HOME) g3_go_home = true; return; }
    if(!r) { templates(-1); return; }
    if(f->type != r) {
        uint8_t l = f->line, a = f->area;
        clear_row(fsel);
        f->line = l; f->area = a;
        f->type = r;
        live = false;
    }
    fpart = 0;
    for(int p = 0; p < g3_part_count(r); p++) if(!f->e[p]) f->e[p] = m2_new(NULL, 0, false);
    type_line(-1);
}

/* OK, EXE, an arrow or a key on a row */
static void open_row(int first)
{
    g3fn_t *f = &g3_fn[fsel];
    if(!f->type) pick_type();
    else if(!is_template(f->type)) type_line(first);
    else if(first == -1) {
        form = *f;
        if(f->type < G3_CYL ? cells_form() : rows_form()) store_form();
    }
}

//--- Tools --------------------------------------------------------------------------------------

static void tools_art(int i, int y, bool sel)
{
    if(i == 2 || i == 3) popup_swatch(at_mid_x(296), at_mid_y(y), popup_colours[i == 2 ? g3_fn[fsel].line : g3_fn[fsel].area], sel ? OS_WHITE : OS_BLACK);
}
static bool confirm(char const *q)
{
    static char const *const yn[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;
    bool ok = popup_ask(q, yn, 2, draw_function) == 0;
    popup_ask_title_y = 45;
    return ok;
}
static void delete_menu(int what)
{
    if(what == 0 ? !confirm("Delete Equation?") : !confirm("Delete All?")) return;
    if(what) { for(int i = 0; i < G3_N; i++) clear_row(i); fsel = 0; }
    else clear_row(fsel);
    fpart = 0;
    if(fsel > rows()) fsel = rows();
    live = false;
}
static void tools_loop(void)
{
    static char const *const cols[7] = { "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red", "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow" };
    static popitem_t const dl[2] = { { "Delete Equation", NULL, 0 }, { "Delete All", NULL, 0 } };
    g3fn_t *f = &g3_fn[fsel];
    bool full = filled(fsel);
    int s = 0;
    while(1) {
        popitem_t it[5] = { { "Select", NULL, f->on ? POP_TOGGLE_ON : POP_TOGGLE_OFF }, { "Enter Equation", NULL, 0 }, { "Line Color", NULL, POP_CHEVRON },
            { "Area Color", NULL, POP_CHEVRON }, { "Delete", NULL, POP_CHEVRON } };
        if(!full) it[2] = it[4];
        popup_art = full ? tools_art : NULL;
        s = popup_list("Tools", full ? it : it + 1, full ? 5 : 2, s, draw_function);
        popup_art = NULL;
        if(s < 0) { if(popup_exit_key == K_HOME) g3_go_home = true; return; }
        int t = full ? s : s ? 4 : 1;
        if(t == 0) { f->on = !f->on; live = false; }
        if(t == 1) { held = -1; pick_type(); return; }
        if(t == 2 || t == 3) {
            uint8_t *c = t == 2 ? &f->line : &f->area;
            popitem_t o[7];
            for(int i = 0; i < 7; i++) o[i] = (popitem_t){ cols[i], NULL, POP_CHECK_ANY | (i == *c ? POP_CHECK : 0) };
            int r = popup_list(t == 2 ? "Tools > Line Color" : "Tools > Area Color", o, 7, 0, draw_function);
            if(r < 0 && popup_exit_key == K_HOME) { g3_go_home = true; return; }
            if(r >= 0 && r != *c) { *c = r; live = false; }
        }
        if(t == 4) {
            int r = popup_list("Tools > Delete", dl, 2, 0, draw_function);
            if(r < 0) { if(popup_exit_key == K_HOME) { g3_go_home = true; return; } continue; }
            held = -1;
            delete_menu(r);
            return;
        }
    }
}
static void tools(void)
{
    if(fsel < 0 || fsel >= rows()) return;
    held = fsel;
    held_fn = g3_fn[fsel];
    tools_loop();
    held = -1;
}

/* a setting changed: the graph is drawn anew, from the Function tab (measured) */
void g3_settings(void (*behind)(void))
{
    int n;
    uint8_t const *items = settings_items(SA_3D, &n);
    int ang = ev_angle, was[5] = { set_v[SI_VWIN], set_v[SI_3DAXES], set_v[SI_BOX], set_v[SI_3DLABEL], set_v[SI_COMPLEX] };
    settings_run(items, n, behind);
    int now[5] = { set_v[SI_VWIN], set_v[SI_3DAXES], set_v[SI_BOX], set_v[SI_3DLABEL], set_v[SI_COMPLEX] };
    if(ang != ev_angle || memcmp(was, now, sizeof was)) live = false;
}

//--- the View Window -------------------------------------------------------------------------------

/* (measured: a Grid becomes a whole number from 2 to 50, the angles -180 < theta <= 180 and 0 <= phi < 360) */
static int vw_q;
static char const *vw_check(double *v)
{
    int q = vw_q;
    double x = *v;
    if(q == VXG || q == VYG || q == VSG || q == VTG) { x = floor(x + 0.5); *v = x < 2 ? 2 : x > 50 ? 50 : x; return NULL; }
    if(q == VTH) return x > -180 && x <= 180 ? NULL : "Out of Domain";
    if(q == VPH) return x >= 0 && x < 360 ? NULL : "Out of Domain";
    bool low = q == VX0 || q == VY0 || q == VZ0 || q == VS0 || q == VT0;
    return (low ? x >= g3_vw[q + 1] : x <= g3_vw[q - 1]) ? "Invalid Setting" : NULL;
}

bool g3_view_window(void (*under)(void), bool with_draw, bool angles_now)
{
    static char const *const nm[G3_VWN] = { "\x90 Minimum", "\x90 Maximum", "\x90 Grid", "\xE6\xF0 Minimum", "\xE6\xF0 Maximum", "\xE6\xF0 Grid",
        "\xE6\xF2 Minimum", "\xE6\xF2 Maximum", "S Minimum", "S Maximum", "S Grid", "T Minimum", "T Maximum", "T Grid", "Angle \xE6\x47", "Angle \xE5\x55" };
    char (*v)[24] = tabs_work->v;
    popitem_t *it = tabs_work->it;
    int sel = 0, d = with_draw;
    if(angles_now) { g3_vw[VTH] = g3_theta; g3_vw[VPH] = g3_phi; }
    while(1) {
        int n = 0;
        if(with_draw) it[n++] = (popitem_t){ "", NULL, POP_PILL };
        it[n++] = (popitem_t){ "Pre-set Windows", NULL, POP_CHEVRON };
        for(int q = 0; q < G3_VWN; q++) { gt_value_text(g3_vw[q], v[q], 24); it[n++] = (popitem_t){ nm[q], v[q], POP_VALUE }; }
        gt_pill_set(with_draw ? 0 : -1, true);
        sel = gt_form_run("View Window", it, n, sel, under);
        if(sel < 0) { if(popup_exit_key == K_HOME) g3_go_home = true; return false; }
        gt_form = (gt_form_t){ "View Window", it, n, popup_from, under };
        if(with_draw && !sel) return true;
        if(sel == d) {
            static popitem_t const pre[1] = { { "Initialize", NULL, 0 } };
            if(popup_list("View Window > Pre-set Windows", pre, 1, 0, under) == 0) { memcpy(g3_vw, vw_init, sizeof g3_vw); live = false; sel = 0; }
            else if(popup_exit_key == K_HOME) { g3_go_home = true; return false; }
            continue;
        }
        int q = sel - d - 1;
        char label[32];
        snprintf(label, sizeof label, "%s:", nm[q]);
        double x = g3_vw[q];
        vw_q = q;
        gt_form_check = vw_check;
        bool typed = gt_form_edit(label, &x);
        gt_form_check = NULL;
        if(!typed) continue;
        if(x != g3_vw[q] && !(angles_now && q >= VTH)) live = false;
        g3_vw[q] = x;
        if(sel < n - 1) sel++;
    }
}

//--- to the graph --------------------------------------------------------------------------------------

/* "One Moment Please" and its bar. The bar is the time: what has gone by and about how much is left (g3_points_left, and the
   first drawing), so it only grows, gets slower or quicker if the estimate was wrong, and is full as the picture comes.
   Casio's comes at once, whatever the graph; with CG100+'s extras only if the first picture is over POP_MS away */
#define POP_MS 500
#define BAR_MS 40                       /* the bar moves this often, or when it has grown by BAR_GROW millionths */
#define BAR_GROW 50000
#define BAR_MOST 95000                  /* ... and by no more than this at a time */
#define QUICK_MS 90                     /* about what a quick picture takes */
static void (*made_over)(void);
static bool popped;
static uint32_t bar_at;                 /* the time the bar stands for (cg_us) */
static int bar_is, bar_seen;            /* millionths: now, and on the screen */
static uint32_t draw_at;                /* the first drawing began */
static void behind_error(void) { made_over(); if(popped) popup_progress("One Moment Please", 0); }
static void pop_up(void)
{
    popped = true;
    behind_error();
    dupdate();
    work_icon_now();                    /* (measured: the busy icon is there with the panel) */
    bar_at = cg_us();
    bar_is = bar_seen = 0;
}
/* left: ms still to go (0: done) */
static void bar(int left)
{
    int gone = (int)(cg_us() - bar_at) / 1000;
    if(!popped || work_halted()) return;
    int is = left ? bar_is + (int)((int64_t)(1000000 - bar_is) * gone / (gone + left)) : 1000000;
    if(left && gone < BAR_MS && is - bar_seen < BAR_GROW) return;
    bar_at += gone * 1000;
    do {
        bar_is = is - bar_seen > BAR_MOST ? bar_seen + BAR_MOST : is;
        popup_progress_bar(bar_is / 1000, bar_seen / 1000);
        bar_seen = bar_is;
        work_icon_keep();
        os_update_rows(OS_Y + 126, OS_Y + 146, OS_X + 40, OS_X + 343);
    } while(!left && bar_is < is);
}
/* the first drawing: by the estimate, then by its own pace */
static bool bar_drawn(int done, int of)
{
    int gone = (int)(cg_us() - draw_at) / 1000, all = g3_render_ms();
    if(6 * done > of) all = (int)((int64_t)gone * of / done);
    bar((int)((int64_t)all * (of - done) / of) + 1);
    return !work_stop();
}

bool g3_is_live(void) { return live; }
bool g3_make(void (*under)(void), int what)
{
    bool steps = os_extras && g3_in_steps();
    uint32_t t0 = cg_us();
    made_over = under;
    popped = live = false;
    work_begin();
    if(!os_extras) pop_up();
    int err = g3_points_open(), last = !steps ? G3_EDGES : g3_points_slow() ? G3_ROUGH : G3_POINTS;
    while(!err && g3_points_stage() <= last) {
        int left = g3_points_left(last) + (steps ? QUICK_MS : g3_render_ms());
        if(!popped && steps && (int)(cg_us() - t0) / 1000 + left > POP_MS) pop_up();
        bar(left);
        err = g3_points_step();
    }
    if(!err) {
        if(what != G3_AS_IT_WAS) { g3_theta = g3_vw[VTH]; g3_phi = g3_vw[VPH]; }
        if(what == G3_NEW_GRAPH) g3_new_graph();
        if(what == G3_NEW_WINDOW) g3_new_window();
        if(popped) { draw_at = cg_us(); if(!g3_plot(steps, bar_drawn) && g3_no_room) err = EV_MEMORY; else bar(0); }
    }
    int how = work_end();
    if(how) {                           /* V200STOP (measured): Break over the View Window, then the Function tab */
        if(!err) g3_free();
        work_break(how, behind_error);
        return false;
    }
    if(err) { g3_free(); popup_message(ev_message(err), NULL, behind_error); return false; }
    return live = true;
}
/* the graph as it was left (measured). Its points went when the app was left: worked out again, with the view as it was */
static bool back_to_it(void)
{
    if(g3_points_stage() != G3_NONE_YET) return true;
    double t = g3_theta, p = g3_phi;
    bool ok = g3_make(draw_function, G3_AS_IT_WAS);
    g3_theta = t; g3_phi = p;
    return ok;
}
static bool go_graph(void)
{
    bool any = false;
    for(int i = 0; i < G3_N; i++) any |= g3_drawn(i);
    if(!any) { popup_message("No item is selected", NULL, draw_function); return false; }
    if(live) {                  /* (V200G3DHW: after BACK, HOME and the app again this went to the tab without points: an empty box) */
        if(!back_to_it()) return false;
        g3_show_tabs();
        tab = 1;
        return true;
    }
    if(set_v[SI_VWIN] && !g3_view_window(draw_function, true, false)) return false;
    if(!g3_make(set_v[SI_VWIN] ? gt_behind_form : draw_function, G3_NEW_GRAPH)) return false;
    tab = 1;
    return true;
}

//--- Undo / Redo ------------------------------------------------------------------------------------------

static void pack_rows(vpack_t *w)
{
    for(int i = 0; i < G3_N; i++) {
        g3fn_t const *f = &g3_fn[i];
        vp_u8(w, f->type); vp_u8(w, f->sub); vp_u8(w, f->on); vp_u8(w, f->line); vp_u8(w, f->area);
        for(int p = 0; p < g3_part_count(f->type); p++) vp_expr(w, f->e[p]);
        if(is_template(f->type)) for(int k = 0; k < 9; k++) vp_d(w, f->v[k]);
    }
}
static bool unpack_rows(vread_t *r, g3fn_t *out)
{
    bool ok = true;
    for(int i = 0; i < G3_N; i++) {
        g3fn_t *f = &out[i];
        memset(f, 0, sizeof *f);
        f->type = vr_u8(r); f->sub = vr_u8(r); f->on = vr_u8(r); f->line = vr_u8(r); f->area = vr_u8(r);
        if(r->bad || f->type > G3_CONE || f->sub > 3 || f->line >= POPUP_COLOURS || f->area >= POPUP_COLOURS) { f->type = 0; ok = false; break; }
        for(int p = 0; p < g3_part_count(f->type); p++) { f->e[p] = vr_expr(r); if(!f->e[p]) f->e[p] = m2_new(NULL, 0, false); }
        if(is_template(f->type)) {
            for(int k = 0; k < 9; k++) { f->v[k] = vr_d(r); ok = ok && isfinite(f->v[k]); }
            double q[6];
            ok = ok && g3_shape(f, q);
        }
    }
    return ok && !r->bad;
}
static void take_rows(g3fn_t const *in) { for(int i = 0; i < G3_N; i++) { clear_row(i); g3_fn[i] = in[i]; } }
static void drop_rows(g3fn_t *in) { for(int i = 0; i < G3_N; i++) for(int p = 0; p < 3; p++) if(in[i].e[p]) m2_free(in[i].e[p]); }

static void *u_snap(int *size)
{
    vpack_t w;
    memset(&w, 0, sizeof w);
    vp_u8(&w, fsel + 1); vp_u8(&w, fpart);
    pack_rows(&w);
    if(w.fail) { free(w.p); return NULL; }
    *size = w.n;
    return w.p;
}
static void u_put(void const *d, int size)
{
    vread_t r = { d, size, 0, false };
    int s = vr_u8(&r) - 1, p = vr_u8(&r);
    g3fn_t in[G3_N] = { 0 };
    if(!unpack_rows(&r, in)) { drop_rows(in); return; }
    take_rows(in);
    fsel = s; fpart = p;
    live = false;
}
static undo_grid_t const g3_undo = { u_snap, u_put, 2 };

//--- the record -------------------------------------------------------------------------------------------

#define G3_STATE 1
static void g3_pack(void)
{
    vpack_t w;
    vp_begin(&w, G3_STATE);
    vp_u8(&w, fsel + 1); vp_u8(&w, fpart);
    for(int k = 0; k < G3_VWN; k++) vp_d(&w, g3_vw[k]);
    pack_rows(&w);
    vp_end(&w, VA_APP_G3D);
}
static void g3_load(void)
{
    static bool done;
    if(done) return;
    done = true;
    memcpy(g3_vw, vw_init, sizeof g3_vw);
    for(int i = 0; i < G3_N; i++) clear_row(i);
    vread_t r;
    if(!vr_begin(&r, VA_APP_G3D, G3_STATE)) return;
    int s = vr_u8(&r) - 1, p = vr_u8(&r);
    double w[G3_VWN];
    bool ok = s <= G3_N && p < 3;
    for(int k = 0; k < G3_VWN; k++) { w[k] = vr_d(&r); ok = ok && isfinite(w[k]); }
    ok = ok && w[VX0] < w[VX1] && w[VY0] < w[VY1] && w[VZ0] < w[VZ1] && w[VS0] < w[VS1] && w[VT0] < w[VT1];
    static uint8_t const g[4] = { VXG, VYG, VSG, VTG };
    for(int k = 0; k < 4; k++) ok = ok && w[g[k]] >= 2 && w[g[k]] <= 50;
    g3fn_t in[G3_N] = { 0 };
    if(!ok || !unpack_rows(&r, in) || !vr_done(&r)) { drop_rows(in); return; }
    take_rows(in);
    memcpy(g3_vw, w, sizeof w);
    fsel = s > rows() ? 0 : s;
    fpart = fsel >= 0 && fsel < rows() && p < parts(fsel) ? p : 0;
}

//--- the key loop -----------------------------------------------------------------------------------------------

static void function_tab(void)
{
    bool undo_due = false;
    while(!g3_go_home && !tab) {
        if(undo_due) { undo_due = false; undo_grid_done(&g3_undo); }
        draw_function();
        dupdate();
        int k = key_wait(), n = rows();
        bool row = fsel >= 0 && fsel < n;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(k == K_UNDO || k == K_REDO) { undo_grid(&g3_undo, k); continue; }
        if(k != K_UP && k != K_DOWN && k != K_NEXTTAB && k != K_SETTINGS && k != K_BACK) { undo_grid_save(&g3_undo); undo_due = true; }
        if(row && k != K_DEL && k != K_LEFT && k != K_RIGHT && (eq_types_something(k) || k == K_VARIABLE || (k == K_CATALOG && !keypad_mod()))) {
            if(g3_part_count(g3_fn[fsel].type)) open_row(k);
            else keypad_mod_clear();
            continue;
        }
        keypad_mod_clear();
        if(k == K_HOME) g3_go_home = true;
        else if(k == K_UP) next_stop(-1);
        else if(k == K_DOWN) next_stop(1);
        else if(k == K_NEXTTAB) go_graph();
        else if(k == K_TOOLS) tools();
        else if(k == K_SETTINGS) g3_settings(draw_function);
        else if(k == K_DEL && row) delete_menu(0);
        else if(k == K_OK || k == K_EXE || k == K_RIGHT) {
            if(fsel == -1) g3_view_window(draw_function, false, false);
            else if(!row) { if(k != K_RIGHT) go_graph(); }
            else if(k != K_RIGHT || !is_template(g3_fn[fsel].type)) open_row(-1);
        }
        else if(k == K_LEFT && row && !is_template(g3_fn[fsel].type)) open_row(-2);
        else if(k == K_AC && row) delete_menu(1);
    }
}

/* from HOME's search: a template straight on the first empty row (all three used: the rows as they are) */
static int preset = -1;
void g3_preset(int t) { preset = t; }
static void run_preset(void)
{
    int t = preset, i = 0;
    preset = -1;
    while(i < G3_N && g3_fn[i].type) i++;
    if(t < 0) return;
    tab = 0;
    if(i == G3_N) return;
    fsel = i; fpart = 0;
    undo_grid_save(&g3_undo);
    templates(t);
    undo_grid_done(&g3_undo);
}

os_next_t g3d_run(void)
{
    key_wait_release();
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    g3_go_home = false;
    if(!conic_open() || !art_open()) { conic_close(); popup_message("Memory ERROR", NULL, NULL); popup_whole_frame = whole; return GO_HOME; }
    g3_load();
    vars_app_hook(g3_pack);
    if(!os_extras && os_last_app != os_cur_app) { fsel = fpart = tab = 0; live = false; }       /* V200G3DHW (measured): after another app its first row, and a new graph */
    run_preset();
    if(tab && live && !back_to_it()) tab = 0;
    while(!g3_go_home) {
        if(!tab) function_tab();
        else {
            bool drawn = g3_graph_tab();
            if(!g3_go_home) tab = 0;
            if(!drawn) { live = false; g3_free(); popup_message(ev_message(EV_MEMORY), NULL, draw_function); }
        }
    }
    g3_free();
    free(tabs_work);
    conic_close();
    popup_whole_frame = whole;
    return GO_HOME;
}
