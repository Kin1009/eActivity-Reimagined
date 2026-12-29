/* CG100+: the Statistics app.

   Measured on OS 02.20 (scrape: Statistics/wf1..wf6):
   List Editor: lines on columns 37, 121, 205, 289, 373 over rows 24-167 and
   on rows 46 and 70; four rows of data from row 71, 24 apart; the cursor is a
   black cell; the entry line (maths font) is at (0, 168), where the value of
   the cell under the cursor shows right-aligned.
   Setup: the kind of calculation as a blue title on row 24, then 24-row lines
   in the maths font.
   Results: blue title, six lines from row 48; names at x 18, '=' at 108,
   values with 10 significant digits cut to 10 characters.
   Graphs: columns 3-381; the data's smallest and largest x leave a sixth of
   their difference at each side; the smallest y is on row 176 and the
   largest on row 64.

   Coordinates are the frame's (os.h). With Full Screen on, what the OS hangs
   on the right or bottom edge follows that edge, the list's columns and rows
   spread, and a graph keeps its scale and fills the larger plot. The pop_
   helpers draw on top of popups, in the popup's own centred coordinates. */
#include "parts.h"
#include "memory.h"
#include "os.h"
#include "board.h"
#include "theme.h"
#include "lines.h"
#include "menuanim.h"
#include "osfont.h"
#include "math2d.h"
#include "catalog.h"
#include "conic.h"
#include "eval.h"
#include "statmath.h"
#include "vars.h"
#include "binomtest.h"
#include "fn_dist.h"
#include "stattests.h"
#include "fn_stat.h"
#include "x_statnotes.h"
#include "x_eqx.h"
#include "art.h"          /* OPT1: the shared pictures (art.c) */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "csvio.h"
#include "sheet.h"
#include "settings.h"
#include "numfmt.h"
#include "homesearch.h"   /* V110SEARCH */
#include "sci.h"             /* its histogram, for unequal classes */
#include "gt.h"           /* V110KEYS: the graphs are drawn on Graph&Table's plane */

extern bopti_image_t img_stat_status, img_stat_tabs, img_dist_execute;
extern bopti_image_t img_calc_status_deg, img_calc_status_gra;
bool keypad_type(cursor_t *c, int k);
int keypad_mod(void);

#define BLUE  0x001f
#define CYAN  0x07ff
#define NEG   ((char)0x87)

#define NLIST VARS_LISTS
#define LROWS VARS_LIST_MAX

enum { TB_LIST, TB_CALC_SETUP, TB_RESULTS, TB_GRAPH_SETUP, TB_TEST_SETUP,
       TB_GRAPH_MORE, TB_GRAPH, TB_PIE, TB_TEST_RESULTS,
       TB_GRAPH_RESULTS };      /* V101SHEET2: "Graph | Results", Results lit (the Spreadsheet's box plot) */
#define TB_GRESULT TB_TEST_RESULTS     /* "Results | Graph" */

enum { SC_LIST, SC_SETUP, SC_SUB, SC_OUT };
enum { ST_CALC, ST_GRAPH, ST_TEST, ST_INTERVAL };

/* the lists themselves are the shared variables (vars.h) */
/* Tools > Color. V110KEYS (measured): the colour is the lit cell's own; it goes with its value when one is deleted, put in
   or sorted. The cells that are not black (list: the file's 26 x file + the list) */
#define NCELLCOL 255
static struct { uint8_t list, colour; uint16_t row; } cellcol[NCELLCOL];
static int ncellcol;

static int screen;
static int lcol, lrow, ltop, lleft;     /* lrow: -1 the name, 0 SUB, 1.. data */
static int stype;                       /* ST_* */
static int row, rtop;                   /* selected line of the form */
static int gsel;                        /* which graph the sub-form shows */
bool stat_go_home;
#define go_home stat_go_home

/* Calculate Statistics */
enum { C_1VAR, C_2VAR, C_REG0, C_COUNT = C_REG0 + REG_COUNT };
static int ctype;
static int c1x = 0, c1f = -1, c2x = 0, c2y = 1, c2f = -1;   /* list, -1: frequency 1 */

/* Draw Statistic Graph */
enum { G_NONE, G_SCATTER, G_XYLINE, G_BOX, G_HIST, G_BROKEN, G_PIE, G_BAR, G_NPP,
       G_NORMAL, G_LINEAR, G_MEDMED, G_QUAD, G_CUBIC, G_QUART, G_LOG, G_EXPE,
       G_EXPAB, G_POWER, G_SIN, G_LOGISTIC, G_COUNT };
typedef struct { int type, x, y, f, mark, colour; } graph_t;
static graph_t graphs[3] = { { G_SCATTER, 0, 1, -1, 0, 1 }, { G_NONE, 0, 1, -1, 0, 1 },
                             { G_NONE, 0, 1, -1, 0, 1 } };      /* V110KEYS (measured): all three are blue */
static int drawn = 0;                   /* the graph being shown */
static double hist_start = 1, hist_width = 1;

/* Tests and intervals: stattests.c; here CG100+'s binomial test */
static double bin_x, bin_n = 10, bin_p = 0.5;
double tlevel = 0.05;                   /* CG100+: the conclusion's Level */
int tdata_tail;                         /* 0 not equal, 1 less, 2 greater */

static int out_kind;                    /* what SC_OUT shows */
enum { O_CALC, O_GRAPH, O_TEST, O_INTERVAL, O_GRESULT, O_TGRAPH,     /* TGRAPH: a test's graph */
       O_RGRAPH,        /* ST3: the Results' "Regression Graph" tab */
       O_G1RESULT };    /* V101SHEET2: the Spreadsheet's 1-Variable results beside a box plot, histogram... */
static int otop;

//--- Drawing helpers -----------------------------------------------------------

static void px(int x, int y, uint16_t c)
{
    if(x >= 0 && x < FR_W && y >= 0 && y < FR_H)
        gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}

static void bar(int x0, int y0, int x1, int y1, uint16_t c)
{
    drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c);
}

static int put_text(int x, int y, osfont_t f, uint16_t c, char const *s)
{
    return os_text(FR_X + x, FR_Y + y, f, c, s) - FR_X;
}

static void bits(int x, int y, uint32_t const *r, int h, int w, uint16_t c)
{
    for(int j = 0; j < h; j++)
        for(int i = 0; i < w; i++)
            if((r[j] >> (31 - i)) & 1) px(x + i, y + j, c);
}

/* The same on top of a popup: x, y in the popup's coordinates */
static void pop_px(int x, int y, uint16_t c) { px(at_mid_x(x), at_mid_y(y), c); }
static void pop_bar(int x0, int y0, int x1, int y1, uint16_t c)
{
    bar(at_mid_x(x0), at_mid_y(y0), at_mid_x(x1), at_mid_y(y1), c);
}
static void pop_text(int x, int y, osfont_t f, uint16_t c, char const *s)
{
    put_text(at_mid_x(x), at_mid_y(y), f, c, s);
}
static void pop_bits(int x, int y, uint32_t const *r, int h, int w, uint16_t c)
{
    bits(at_mid_x(x), at_mid_y(y), r, h, w, c);
}
static void pop_swatch(int x, int y, uint16_t fill, uint16_t edge)
{
    popup_swatch(at_mid_x(x), at_mid_y(y), fill, edge);
}

static uint32_t const chevron[10] = { 0xc0000000, 0xe0000000, 0x70000000, 0x38000000, 0x1c000000,
    0x1c000000, 0x38000000, 0x70000000, 0xe0000000, 0xc0000000 };
static uint32_t const pencil[15] = { 0x00180000, 0x003c0000, 0x001e0000, 0x00ce0000, 0x01e40000,
    0x03f00000, 0x07f00000, 0x0fe00000, 0x1fc00000, 0x3f800000, 0x7f000000, 0xfe000000,
    0xfc000000, 0xf8000000, 0xf0000000 };

static void blank(void)
{
    os_clear();
}

static void status_bar(void)
{
    os_status(&img_stat_status);
    if(ev_angle != ANGLE_RAD)
        dsubimage(FR_X + 77, FR_Y, ev_angle == ANGLE_DEG ? &img_calc_status_deg
                  : &img_calc_status_gra, 77, 0, 25, 23, DIMAGE_NONE);
}

static void tabs(int k)
{
    os_strip_rows(at_bottom(193), &img_stat_tabs, 23 * k, 23, OS_SPLIT);
    anim_tabs((char const *)&img_stat_tabs + k);        /* V200ANIM: which tab (never read) */
}

/* A scroll bar over rows y0..191 (to the bottom): vis of n lines in view from
   line top */
static void scrollbar(int y0, int n, int vis, int top)
{
    if(n <= vis) return;
    int h = at_bottom(191) - y0, a = y0 + h * top / n, b = y0 + h * (top + vis) / n - 1;
    int x = LIST_SB_X;
    for(int y = a; y <= b; y++) px(x, y, OS_BLACK);
    for(int y = a + 1; y < b; y++) { px(x - 1, y, OS_BLACK); px(x + 1, y, OS_BLACK); }
}

//--- Numbers as text -------------------------------------------------------------

/* v with 10 significant digits, then cut to fit n characters; below 0.01 in
   Norm 1's exponent form */
static void fit_text(double v, int n, char *out, int size)
{
    char t[48];
    double a = fabs(v);
    if(!(a < 1e300)) { snprintf(out, size, "Error"); return; }
    if(a < 1e-13) v = a = 0;
    if(a > 0 && a < 0.01) {
        int e = (int)floor(log10(a));
        double m = v / pow(10, e);
        if(fabs(m) >= 9.9999999995) { e++; m /= 10; }
        ev_num_text(m, 10, NEG, t, sizeof t);
        char ex[12];
        snprintf(ex, sizeof ex, "\x0f%s%02d", e < 0 ? "\x87" : "", e < 0 ? -e : e);
        int room = n - (int)strlen(ex);
        if(room < 1) room = 1;
        if((int)strlen(t) > room) t[room] = 0;
        int k = (int)strlen(t);
        if(k && t[k - 1] == '.') t[k - 1] = 0;
        snprintf(out, size, "%s%s", t, ex);
        return;
    }
    ev_num_text(v, 10, NEG, t, sizeof t);
    if((int)strlen(t) > n) {
        char *dot = strchr(t, '.');
        if(dot && !strchr(t, '\x0f') && !strchr(t, 'E') && dot - t <= n) {
            t[n] = 0;
            if(t[n - 1] == '.') t[n - 1] = 0;
            if(strchr(t, '.')) {        /* no zeros left at the end */
                int k = (int)strlen(t);
                while(k && t[k - 1] == '0') t[--k] = 0;
                if(k && t[k - 1] == '.') t[--k] = 0;
            }
        }
        else
            for(int sig = 9; sig >= 1 && (int)strlen(t) > n; sig--)
                ev_num_text(v, sig, NEG, t, sizeof t);
    }
    snprintf(out, size, "%s", t);
}

/* V101SHEET2: the Spreadsheet's Setup tab (stat_sheet_run) is this app's Setup, Results and
   Graph tabs with ranges of cells for lists: a "list" number SR_BASE and up is a range, the cells
   (c0, r0) to (c1, r1), one column or one row */
#define SR_BASE 100
static bool sheet_mode;
static int sr_id(int c0, int r0, int c1, int r1) { return SR_BASE + SH_AT(c0, r0) * 26000 + SH_AT(c1, r1); }
static void sr_corners(int id, int *c0, int *r0, int *c1, int *r1)
{
    int a = (id - SR_BASE) / 26000, b = (id - SR_BASE) % 26000;
    *c0 = SH_COL(a); *r0 = SH_ROW(a); *c1 = SH_COL(b); *r1 = SH_ROW(b);
}
/* the cells in a range, -1 when it is not one column or one row */
static int sr_len(int id)
{
    int c0, r0, c1, r1;
    sr_corners(id, &c0, &r0, &c1, &r1);
    if(c0 != c1 && r0 != r1) return -1;
    return c1 - c0 + r1 - r0 + 1;
}
static void sr_cell(int id, int i, int *c, int *r)
{
    int c0, r0, c1, r1;
    sr_corners(id, &c0, &r0, &c1, &r1);
    *c = c0 == c1 ? c0 : c0 + i;
    *r = c0 == c1 ? r0 + i : r0;
}
/* a cell's number: 0, 1 empty, 2 text or an ERROR (measured: "No Data", "Syntax ERROR") */
static int sr_get(int id, int i, double *v)
{
    int c, r;
    sr_cell(id, i, &c, &r);
    sh_cell_t const *x = sh_find(c, r);
    if(!x) return 1;
    if(x->kind == CK_TEXT || x->err) return 2;
    *v = x->v;
    return 0;
}

static void list_name(int l, char *out, int size)
{
    if(l < 0) snprintf(out, size, "1");
    else if(l >= SR_BASE) {
        int c0, r0, c1, r1;
        sr_corners(l, &c0, &r0, &c1, &r1);
        snprintf(out, size, "%c%d:%c%d", 'A' + c0, r0 + 1, 'A' + c1, r1 + 1);
    }
    else snprintf(out, size, "%s%d", TR(LANG_ID(1248, "List")), l + 1);
}

/* Pie Area's "Auto" swatch */
static uint32_t const auto_art[17] = { 0x7fffffe0, 0xeaaaaab0, 0xc0555550, 0xaeaa0ab0, 0xce556550, 0x8e006030, 0xdb36f390, 0x9b36f7d0, 0xdb3666d0, 0x9b3666d0, 0xbfb666d0, 0xbfb666d0, 0xb1be77d0, 0xb19e3390, 0x84000010, 0xeaaaaab0, 0x7fffffe0 };


//--- Left-titled lists -------------------------------------------------------

static int pick_style;     /* the next pick: 0 as n asks, 1 full height, 2 short */

/* "Select Type:" and its kind: the list popup's frame with the title at the
   top left over a dotted rule (measured: the Tail list of Distribution has the
   same geometry). cur: the checked item or -1; sub: bit i set for a chevron. */
static int pick(char const *title, char const *const *items, int n, int cur,
                unsigned sub, int sel, void (*behind)(void))
{
    int top = 0, vis = n < 5 ? n : 5, ph = n == 4 ? 143 : 168;
    /* the tests' menus keep one height; a form field's few choices sit in a
       short panel from row 61 (dy: how far its rows are moved down) */
    int style = pick_style, dy = 0;
    pick_style = 0;
    if(!style && n == 2) style = 2;     /* V110KEYS (measured): two choices, a short panel */
    if(style == 1) ph = 168;
    if(style == 3) ph = 143;
    if(style == 2) { ph = 43 + 25 * n; dy = 26; }
    if(sel < 0 || sel >= n) sel = 0;
    bool under1 = true;
    key_wait_release();
    while(1) {
        if(sel < top) top = sel;
        if(sel >= top + vis) top = sel - vis + 1;
        popup_under(behind, &under1);
        popup_frame(35 + dy, ph);
        pop_text(43, 45 + dy, OSF_MENU, OS_BLACK, title);
        if(sel != top) popup_row(47 + dy, false, true, false);
        int dx = cur >= 0 || cur == -2 ? 18 : 0;
        popup_scrolls = n > 5;          /* V101FIX */
        for(int k = 0; k < vis; k++) {
            int i = top + k, y = 72 + dy + 25 * k;
            bool s = (i == sel);
            popup_row(y, s, i + 1 != sel && k < (style == 2 ? n - 1 : ph == 143 ? 3 : 4), false);
            if(i == cur) popup_row(y, false, false, true);
            if(i == cur && s) popup_row(y, true, false, true);
            popup_badge(40 + dx, y - 2, i, s);
            pop_text(67 + dx + popup_num_dx(), y, OSF_MENU, s ? OS_WHITE : OS_BLACK, items[i]);
            if(sub & (1u << i))
                pop_bits(333, y + 4, chevron, 10, 6, s ? OS_WHITE : OS_BLACK);
        }
        popup_scrolls = false;
        if(n > 5) {
            int track = 127, l = track * 5 / n, a = 68 + (track - 1) * top / n;
            for(int y = a; y < a + l; y++) pop_px(350, y, OS_BLACK);
            for(int y = a + 1; y < a + l - 1; y++) { pop_px(349, y, OS_BLACK); pop_px(351, y, OS_BLACK); }
        }
        dupdate();
        int k = key_wait();
        if(k == K_UP) sel = list_step(k, sel, n);
        if(k == K_PGUP || k == K_PGDOWN) sel = k == K_PGUP ? 0 : n - 1;       /* V110AUDITMATHS (measured) */
        if(k == K_DOWN) sel = list_step(k, sel, n);
        if(k == K_OK || k == K_EXE) break;
        if(k == K_TOOLS || k == K_LEFT || k == K_RIGHT) continue;       /* V101SHEET2, V110AUDITMATHS (measured) */
        int hit = popup_pick(k, n, false);
        if(hit >= 0) { sel = hit; break; }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_AC || k == K_HOME) { sel = -1; break; }
    }
    key_wait_release();
    return sel;
}

static int menu(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void))
{
    popup_whole_frame = true;
    int r = popup_list(title, items, n, sel, behind);
    popup_whole_frame = false;
    return r;
}

static int cell_key(int l) { return NLIST * vars_list_file + l; }
static int cell_colour(int l, int row)
{
    for(int i = 0; i < ncellcol; i++) if(cellcol[i].list == cell_key(l) && cellcol[i].row == row) return cellcol[i].colour;
    return 0;
}
static void cell_colour_set(int l, int row, int c)
{
    int i = 0;
    while(i < ncellcol && !(cellcol[i].list == cell_key(l) && cellcol[i].row == row)) i++;
    if(i == ncellcol) {
        if(!c || i == NCELLCOL) return;
        ncellcol++;
    }
    if(!c) { cellcol[i] = cellcol[--ncellcol]; return; }
    cellcol[i].list = cell_key(l); cellcol[i].row = row; cellcol[i].colour = c;
}
/* the value of row a goes to row b, those between move by one; b = 0: row a goes; a = 0: a new row b */
static void cell_colour_move(int l, int a, int b)
{
    int c = a ? cell_colour(l, a) : 0;
    if(a) cell_colour_set(l, a, 0);
    for(int i = 0; i < ncellcol; i++) if(cellcol[i].list == cell_key(l)) {
        int r = cellcol[i].row, to = r;
        if(a && r > a) to--;
        if(b && to >= b) to++;
        cellcol[i].row = to;
    }
    if(a && b) cell_colour_set(l, b, c);
}

static int menu_at;     /* the row a Tools menu opens on */

static unsigned off;                    /* the next labels_menu's grey rows */
static int labels_menu(char const *title, char const *const *l, int n, unsigned sub,
                       void (*behind)(void))
{
    popitem_t it[16];
    for(int i = 0; i < n && i < 16; i++) {
        it[i].label = l[i];
        it[i].value = NULL;
        it[i].flags = (uint16_t)(((sub & (1u << i)) ? POP_CHEVRON : 0) | ((off & (1u << i)) ? POP_OFF : 0));
    }
    off = 0;
    int at = menu_at;
    menu_at = 0;
    return menu(title, it, n, at, behind);
}

//--- List Editor ---------------------------------------------------------------

/* V110AUDITMATHS: as every table cell of the OS (vars.c): 1.0905, 1.23E6. Eight characters ran out of the column */
static void cell_text(double v, char *out, int size) { vars_element_text(v, out, size); }

static void draw_list_at(expr_t const *e, cursor_t const *c)
{
    if(lcol < lleft) lleft = lcol;
    if(lcol > lleft + 3) lleft = lcol - 3;
    if(lrow >= 1) {
        if(lrow < ltop) ltop = lrow;
        if(lrow > ltop + 3) ltop = lrow - 3;
    }
    else ltop = 1;
    if(ltop < 1) ltop = 1;
    blank();
    status_bar();
    /* Full Screen: the four columns and the four rows each take their share of
       the extra room; the entry line stays over the tab bar */
    int cw = 84 + FR_DR / 4, rh = 24 + FR_DB / 4, down = FR_DB / 8;
    for(int k = 0; k <= 4; k++) bar(37 + cw * k, 24, 37 + cw * k, at_bottom(167), OS_BLACK);
    bar(37, 46, at_right(373), 46, OS_BLACK);
    bar(37, 70, at_right(373), 70, OS_BLACK);
    put_text(0, 51, OSF_MENU, OS_BLACK, "SUB");
    for(int k = 0; k < 4; k++) {
        int l = lleft + k, x = 38 + cw * k;
        char t[24];
        bool on = (l == lcol);
        if(on && lrow == -1) bar(x, 24, x + cw - 2, 45, OS_BLACK);
        snprintf(t, sizeof t, "%s%d", TR(l < 9 ? LANG_ID(992, "List ") : LANG_ID(993, "List")), l + 1);     /* "List10" on (measured) */
        os_text_raw(FR_X + x + (cw - 2) / 2 - os_text_raw_width(OSF_MENU, t) / 2, FR_Y + 28, OSF_MENU,
                 on && lrow == -1 ? OS_WHITE : OS_BLACK, t);
        if(on && lrow == 0) bar(x, 47, x + cw - 2, 69, OS_BLACK);
        /* the sub name: the letters that fit in the cell (measured: an 8-letter
           CSV name "abcdefgh" shows "abcdefg") */
        char sb[24];
        strncpy(sb, vars_list_sub(l), sizeof sb - 1);
        sb[sizeof sb - 1] = 0;
        for(int n = strlen(sb); n > 0 && os_text_width(OSF_MENU, sb) > cw - 8; ) sb[--n] = 0;
        os_text_raw(FR_X + x + 6, FR_Y + 51, OSF_MENU, on && lrow == 0 ? OS_WHITE : OS_BLACK, sb);
        for(int r = 0; r < 4; r++) {
            int i = ltop + r, y = 71 + rh * r;
            bool s = on && lrow == i;
            uint16_t ink = i <= vars_list_len(l) ? popup_colours[cell_colour(l, i)] : OS_BLACK;
            if(s) bar(x, y, x + cw - 2, y + rh, ink);
            if(i <= vars_list_len(l)) {
                cell_text(vars_list_get(l, i - 1), t, sizeof t);
                put_text(x + cw - 4 - os_text_width(OSF_MENU, t), y + 4 + down, OSF_MENU,
                         s ? OS_WHITE : ink, t);
            }
        }
    }
    for(int r = 0; r < 4; r++) {
        char t[12];
        snprintf(t, sizeof t, "%d", ltop + r);
        put_text(38 - os_text_width(OSF_MENU, t), 75 + down + rh * r, OSF_MENU, OS_BLACK, t);
    }
    bool nb = m2_no_box;
    m2_no_box = true;               /* V110KEYS (measured): an empty entry is the cursor alone */
    if(e && c) field_flat(e, c, 0, at_right(377), at_bottom(168));
    else if(e) m2_draw(e, 0, at_bottom(168), c);
    m2_no_box = nb;
    if(e) ;
    else if(lrow >= 1 && lrow <= vars_list_len(lcol)) {
        char t[48];
        double v = vars_list_get(lcol, lrow - 1);
        if(!os_extras && set_display == SD_NORM1 && !set_v[SI_ENG] && conic_value_sci(v)) {      /* V110KEYS (measured) */
            expr_t *x = m2_new(NULL, 0, false);
            int w, up, down;
            value_t s = { 0 };
            s.d = v;
            ev_show(s, 2, x);
            m2_measure(x, &w, &up, &down);
            m2_draw(x, at_right(OS_W - 6) - w, at_bottom(168), NULL);
            m2_free(x);
        }
        else if(set_display != SD_NORM1 || set_v[SI_ENG]) {      /* V110KEYS (measured): as Settings > Display writes it */
            expr_t *x = m2_new(NULL, 0, false);
            cursor_t xc = { x, 0 };
            int w, up, down;
            nf_text(v, t, sizeof t);
            m2_insert_string(&xc, t);
            m2_measure(x, &w, &up, &down);
            m2_draw(x, at_right(OS_W - 6) - w, at_bottom(168), NULL);
            m2_free(x);
        }
        else {
            fit_text(v, 20, t, sizeof t);
            put_text(at_right(OS_W - 6) - os_text_width(OSF_MATH, t), at_bottom(168), OSF_MATH, OS_BLACK,
                     t);
        }
    }
    else if(lrow == 0) {
        char const *t = vars_list_sub(lcol);
        put_text(at_right(OS_W - 6) - os_text_width(OSF_MATH, t), at_bottom(168), OSF_MATH, OS_BLACK,
                 t);
    }
    tabs(TB_LIST);
}

static void draw_list(void) { draw_list_at(NULL, NULL); }

/* The List Editor behind a popup while a cell is being typed */
static expr_t const *edit_e;
static cursor_t const *edit_c;
static void draw_list_edit(void) { draw_list_at(edit_e, edit_c); }

static void stat_settings(void (*behind)(void));

static void error_box(char const *title, void (*behind)(void))
{
    popup_message(title, NULL, behind);         /* V110AUDITMATHS: the OS's box (measured) */
}

bool eq_types_something(int k);         /* equation.c: a key that types */
static bool types_something(int k) { return eq_types_something(k); }

#define FIRST_VARIABLE (-3)     /* enter_cell: the VARIABLE key on a cell */
#define FIRST_CATALOG (-4)      /* ... and CATALOG */

#include "matrix.h"
bool gt_view_window(void (*under)(void), bool with_draw);      /* (gt.h) */
#include "undo.h"               /* V110DAILY: the List Editor's Undo / Redo (lists_snap, below) */
static void *lists_snap(int *size);
static void lists_put(void const *d, int size);
static undo_grid_t const lists_undo = { lists_snap, lists_put, 4 * sizeof(int) };

/* V110AUDITMATHS: a line typed with a list's name lit gives the whole list (measured): List1×2, {1,2,3}, Seq(..).
   NULL, or the error */
static char const *enter_list(char const *ascii)
{
    value_t keep = ev_ans;
    expr_t *out = m2_new(NULL, 0, false);
    work_begin();                       /* V200STOP */
    int rc = ev_line(ascii, out);
    if(work_end()) rc = EV_STOP;
    m2_free(out);
    ev_ans = keep;
    value_t v = { 0 };
    bool got = mat_take_result(&v) && v.kind == EVK_LIST && !v.n;       /* (n: "No Solution") */
    int n = got ? mat_of(v)->rows * mat_of(v)->cols : 0;
    double *d = malloc((n + 1) * sizeof *d);
    for(int i = 0; d && i < n; i++) d[i] = mat_of(v)->v[i].d;
    mat_drop(&v);
    if(rc != EV_OK || !got || !d) {
        free(d);
        return rc != EV_OK ? ev_message(rc) : got ? "Memory ERROR" : "Input value must be a list";
    }
    undo_grid_save(&lists_undo);
    bool ok = vars_list_store(lcol, d, n);
    free(d);
    return ok ? NULL : "Memory ERROR";
}

/* V110KEYS (measured): a list or a matrix typed into one cell is "Invalid Type" */
static bool gives_list(char const *ascii)
{
    value_t keep = ev_ans, v = { 0 };
    expr_t *out = m2_new(NULL, 0, false);
    int rc = ev_line(ascii, out);
    m2_free(out);
    ev_ans = keep;
    bool got = mat_take_result(&v);
    if(got) mat_drop(&v);
    return rc == EV_OK && got;
}

/* Types into the cell under the cursor. first: a key, -1 the cell's value,
   -2 nothing, FIRST_VARIABLE the Variable menu's pick (measured: the popup is
   over the list, and picking starts the entry with the name) */
static bool list_tools_next;       /* APPFIX: TOOLS ended the typing (+ on): list_tools() next */
static void enter_cell(int first)
{
    list_tools_next = false;
    if(!lrow) return;
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    if(first == FIRST_VARIABLE || first == FIRST_CATALOG) {
        field_type(&c, first == FIRST_VARIABLE ? K_VARIABLE : K_CATALOG, draw_list);
        if(m2_empty(e)) { m2_free(e); return; }
    }
    else if(first >= 0) flat_type(&c, first, NULL);
    else if(first == -1) {
        char t[32];
        fit_text(vars_list_get(lcol, lrow - 1), 20, t, sizeof t);
        if(os_extras) m2_insert_string(&c, t);
        else conic_value_edit(e, vars_list_get(lcol, lrow - 1));
        c.pos = 0;                              /* V110KEYS (measured): the cursor before it */
    }
    edit_e = e;
    edit_c = &c;
    while(1) {
        draw_list_at(e, &c);
        dupdate();
        int k = key_wait();
        /* APPFIX: with the + on, TOOLS stores the value as EXE does, but stays on the cell: Delete, Insert,
           Color and Edit act on the one just typed */
        list_tools_next = k == K_TOOLS && os_extras;
        if(list_tools_next) k = K_EXE;
        if(k == K_EXE || k == K_OK) {
            if(m2_empty(e)) {
                if(!os_extras && lrow > 0 && lrow <= vars_list_len(lcol)) lrow++;      /* V110KEYS (measured): past a value left as it is */
                break;
            }
            char ascii[160];
            double v;
            sh_ascii(e, ascii, sizeof ascii);
            char const *why = lrow < 0 ? enter_list(ascii) : ev_value(ascii, &v) ? NULL : gives_list(ascii) ? "Invalid Type" : "Syntax ERROR";
            if(why) {                           /* the line stays (measured) */
                m2_cursor_off = true;
                error_box(why, draw_list_edit);
                m2_cursor_off = false;
                sh_err_cursor(&c, e);
                continue;
            }
            if(lrow < 0) { lrow = ltop = 1; break; }
            undo_grid_save(&lists_undo);       /* V110DAILY */
            if(!vars_list_set(lcol, lrow - 1, v)) { error_box("Memory ERROR", draw_list); continue; }
            if(lrow < LROWS && !list_tools_next) lrow++;
            break;
        }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        /* APPFIX: with the + on, SETTINGS works while a cell is typed (Casio's ignores it) */
        if(os_extras && k == K_SETTINGS) {
            edit_e = e;
            edit_c = &c;
            stat_settings(draw_list_edit);
            continue;
        }
        flat_type(&c, k, draw_list_edit);       /* V110AUDITMATHS: one line; CATALOG and VARIABLE too, as on the OS */
    }
    m2_free(e);
}

/* The SUB name: plain text, 8 characters at most (measured). EXE stores it and
   goes to row 1; a list with no elements gets one, 0 (measured). */
static void enter_sub(int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    int k = first;
    while(1) {
        if(k >= 0) {
            char before[2 * VARS_SUB_MAX + 2], after[96];
            m2_to_linear(e, before, sizeof before);
            if(field_popup_key(k)) {
                edit_e = e;
                edit_c = &c;
                field_type(&c, k, draw_list_edit);
            }
            else keypad_type(&c, k);
            /* characters only, and no more than fit: else as it was */
            bool ok = c.e == e && e->n <= VARS_SUB_MAX;
            for(int i = 0; ok && i < e->n; i++) ok = e->it[i].kind == IT_CHAR;
            m2_to_linear(e, after, sizeof after);
            if(!ok || strlen(after) > 2 * VARS_SUB_MAX) {
                m2_clear(e);
                c.e = e;
                c.pos = 0;
                m2_insert_string(&c, before);
            }
        }
        draw_list_at(e, &c);
        dupdate();
        k = key_wait();
        list_tools_next = k == K_TOOLS && os_extras;       /* APPFIX: the name kept, then Tools */
        if(list_tools_next) k = K_EXE;
        if(k == K_EXE || k == K_OK) {
            if(m2_empty(e) && !vars_list_sub(lcol)[0]) break;
            char t[2 * VARS_SUB_MAX + 2];
            m2_to_linear(e, t, sizeof t);
            if(strcmp(t, vars_list_sub(lcol))) undo_grid_save(&lists_undo);     /* V110AUDITMATHS: Undo took the value before it too */
            if(t[0] && !vars_list_len(lcol)) vars_list_resize(lcol, 1);
            vars_set_list_sub(lcol, t);
            if(!list_tools_next) lrow = 1;
            break;
        }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; k = -1; }
    }
    m2_free(e);
}

/* V110DAILY: Undo / Redo on the List Editor: every list of the file in use, with their SUB names, and the
   cursor (undo.c). A block: lcol, lrow, ltop, then per list its length (u16), SUB name and values */
static void *lists_snap(int *size)
{
    int sz = 4 * sizeof(int) + ncellcol * (int)sizeof *cellcol;
    for(int l = 0; l < NLIST; l++) sz += 2 + VARS_SUB_MAX * 2 + 1 + vars_list_len(l) * (int)sizeof(double);
    uint8_t *d = malloc(sz), *p = d;
    if(!d) return NULL;
    int cur[4] = { lcol, lrow, ltop, ncellcol };
    memcpy(p, cur, sizeof cur); p += sizeof cur;
    memcpy(p, cellcol, ncellcol * sizeof *cellcol); p += ncellcol * sizeof *cellcol;
    for(int l = 0; l < NLIST; l++) {
        uint16_t n = (uint16_t)vars_list_len(l);
        memcpy(p, &n, 2); p += 2;
        strncpy((char *)p, vars_list_sub(l), VARS_SUB_MAX * 2); p[VARS_SUB_MAX * 2] = 0; p += VARS_SUB_MAX * 2 + 1;
        if(n) memcpy(p, vars_list_data(l), n * sizeof(double));
        p += n * sizeof(double);
    }
    *size = sz;
    return d;
}
static void lists_put(void const *d, int size)
{
    uint8_t const *p = d;
    int cur[4];
    memcpy(cur, p, sizeof cur); p += sizeof cur;
    ncellcol = cur[3];
    memcpy(cellcol, p, ncellcol * sizeof *cellcol); p += ncellcol * sizeof *cellcol;
    for(int l = 0; l < NLIST; l++) {
        uint16_t n;
        memcpy(&n, p, 2); p += 2;
        vars_set_list_sub(l, (char const *)p); p += VARS_SUB_MAX * 2 + 1;
        double v[64], *a = n <= 64 ? v : malloc(n * sizeof(double));
        if(a) { memcpy(a, p, n * sizeof(double)); if(n) vars_list_store(l, a, n); else vars_list_resize(l, 0); }
        if(a && a != v) free(a);
        p += n * sizeof(double);
    }
    lcol = cur[0]; lrow = cur[1]; ltop = cur[2];
    (void)size;
}

static void list_delete_value(void)
{
    int n = vars_list_len(lcol);
    if(lrow < 1 || lrow > n) return;
    undo_grid_save(&lists_undo);
    double *v = vars_list_data(lcol);
    memmove(v + lrow - 1, v + lrow, (n - lrow) * sizeof *v);
    cell_colour_move(lcol, lrow, 0);
    vars_list_resize(lcol, n - 1);
    if(lrow == n && lrow > 1) lrow--;       /* INP2 (measured): the last value gone, the new last one is lit */
}

/* V110AUDITMATHS: "How Many Lists?" then each list, all sorted by the first, so a row's x and y stay together (measured, OS
   02.20: one list "Select List", more "Select Base List", "Select Second List"...). Only the list the cursor was in used
   to be sorted, without a word */
static char const *lno_title, *lno_label;
static void (*lno_behind)(void);
static int lno_max;
static char const *(*lno_check)(int l);
static bool list_no(int *l, int first);
static int sort_of[6], nsort_of;
static char const *sort_check(int l)
{
    if(!vars_list_len(l)) return "No Data";
    for(int i = 0; i < nsort_of; i++) if(sort_of[i] == l) return "Data is in use";
    return nsort_of && vars_list_len(l) != vars_list_len(sort_of[0]) ? "Dimension ERROR" : NULL;
}

static bool sort_ask(bool down)
{
    static char const *const nth[6] = { "Select Base List", "Select Second List", "Select Third List", "Select Fourth List",
        "Select Fifth List", "Select Sixth List" };
    int many;
    lno_title = down ? "Sort Lists Into Descending Order" : "Sort Lists Into Ascending Order";
    lno_label = "How Many Lists?:";
    lno_max = 6;
    if(!list_no(&many, -1)) return false;
    lno_label = "List No:";
    lno_max = 0;
    lno_check = sort_check;
    for(nsort_of = 0; nsort_of <= many; nsort_of++) {
        lno_title = many ? nth[nsort_of] : LANG_ID(970, "Select List");
        int l;
        if(!list_no(&l, -1)) return false;
        sort_of[nsort_of] = l;
    }
    return true;
}

static void sort_list(bool down)
{
    lno_behind = draw_list;
    bool go = sort_ask(down);
    lno_behind = NULL;
    lno_title = lno_label = NULL;
    lno_max = 0;
    lno_check = NULL;
    if(!go) return;
    int n = vars_list_len(sort_of[0]);
    undo_grid_save(&lists_undo);
    double *v = vars_list_data(sort_of[0]), t[6];
    for(int i = 1; i < n; i++) {
        int j = i;
        while(j > 0 && (down ? v[j - 1] < v[i] : v[j - 1] > v[i])) j--;
        if(j == i) continue;
        for(int k = 0; k < nsort_of; k++) {
            double *w = vars_list_data(sort_of[k]);
            t[k] = w[i];
            memmove(w + j + 1, w + j, (i - j) * sizeof *w);
            w[j] = t[k];
            if(ncellcol) cell_colour_move(sort_of[k], i + 1, j + 1);
        }
    }
    vars_touch();
}

/* A list goes with its SUB name (measured) */
static void delete_list(int l)
{
    vars_set_list_sub(l, "");
    vars_list_resize(l, 0);
    for(int i = ncellcol - 1; i >= 0; i--) if(cellcol[i].list == cell_key(l)) cellcol[i] = cellcol[--ncellcol];
}


static void colour_value(int i, int y, bool sel)
{
    if(i == 5) pop_swatch(296, y, popup_colours[cell_colour(lcol, lrow)], sel ? OS_WHITE : OS_BLACK);
}

/* "Delete All Lists?": popup_ask's dialog with the whole frame, and the
   title 4 rows lower (measured) */
static int ask(char const *title, char const *const *items, int n, void (*behind)(void))
{
    int sel = 0;
    bool under1 = true;
    key_wait_release();
    while(1) {
        popup_under(behind, &under1);
        popup_frame(35, 132);
        pop_text(43, 49, OSF_MENU, OS_BLACK, title);
        for(int k = 0; k < n; k++) {
            int y = 111 + 25 * k;
            popup_row(y, k == sel, false, false);
            popup_badge(40, y - 2, k, k == sel);
            pop_text(67 + popup_num_dx(), y, OSF_MENU, k == sel ? OS_WHITE : OS_BLACK, items[k]);
        }
        dupdate();
        int k = key_wait();
        if(k == K_UP) sel = list_step(k, sel, n);
        if(k == K_DOWN) sel = list_step(k, sel, n);
        if(k == K_OK || k == K_EXE) break;
        if(k == K_1) { sel = 0; break; }
        if(k == K_2 && n >= 2) { sel = 1; break; }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_AC || k == K_HOME) { sel = -1; break; }
    }
    key_wait_release();
    return sel;
}

static bool ask_delete(char const *title)
{
    static char const *const yn[2] = { "OK", "Cancel" };
    return ask(title, yn, 2, draw_list) == 0;
}

/* Tools > Delete > All Lists, and the AC key on the List Editor (measured) */
static void delete_all_lists(void)
{
    if(!ask_delete("Delete All Lists?")) return;
    undo_grid_save(&lists_undo);        /* V110DAILY */
    for(int l = 0; l < NLIST; l++) delete_list(l);
    lrow = 1;
    ltop = 1;
}

/* V1APPS: CSV files. The columns go into the lists from the cursor's (List)
   or from List 1 (File); past List 26 they are left out; each list as long as
   its last number, with 0 in the gaps; the header's names as sub names when
   System > CSV Format > Import Sub Name is on */
static void lists_from_csv(bool file)
{
    csv_data_t d;
    bool subs = csv_import_subs();
    if(!csv_load(&d, NLIST, subs, draw_list)) return;
    undo_grid_save(&lists_undo);        /* V110DAILY */
    int c0 = file ? 0 : lcol;
    if(file) {      /* measured: the cursor then goes to List 1, row 1 */
        for(int l = 0; l < NLIST; l++) delete_list(l);
        lcol = lleft = 0;
        lrow = ltop = 1;
    }
    bool ok = true;
    for(int j = 0; j < d.cols && c0 + j < NLIST; j++) {
        int l = c0 + j, n = d.len[j];
        if(!vars_list_resize(l, n)) { ok = false; break; }
        double *v = vars_list_data(l);
        for(int i = 0; i < n; i++) v[i] = d.v[i * d.cols + j];
        if(subs && d.header) vars_set_list_sub(l, j < CSV_SUBS ? d.sub[j] : "");
    }
    vars_touch();
    csv_free(&d);
    if(!ok) popup_message("Memory ERROR", NULL, draw_list);
}

static bool list_cell(int r, int c, double *v)
{
    if(r >= vars_list_len(c)) return false;
    *v = vars_list_data(c)[r];
    return true;
}

/* Save As: List 1 to the last list that has numbers, an empty cell where a
   list is shorter; with Import Sub Name on, a header row of the quoted sub
   names first. Nothing when every list is empty (measured). The name offered:
   the list file's, "FILE1" */
static void lists_to_csv(void)
{
    int cols = 0, rows = 0;
    for(int l = 0; l < NLIST; l++) {
        int n = vars_list_len(l);
        if(n) cols = l + 1;
        if(n > rows) rows = n;
    }
    if(!cols) return;
    char const *subs[NLIST];
    for(int l = 0; l < cols; l++) subs[l] = vars_list_sub(l);
    char name[9];
    snprintf(name, sizeof name, "FILE%d", vars_list_file + 1);
    csv_save(name, rows, cols, list_cell, csv_import_subs() ? subs : NULL, draw_list);
}

/* One run of the List Editor's Tools: the row picked, or -1; *again when its
   sub-list was left with BACK (the OS then shows Tools once more) */
static int list_tools_once(int at, bool *again)
{
    static char const *const top[8] = { "Sort/Jump", "Edit", "Delete", "Insert", "View Window",
        "Color", "CSV", "Sampling" };      /* CG100+ (STW1): Sampling, extras only */
    *again = false;
    popup_art = colour_value;
    int r;
    menu_at = at;
    if(lrow >= 1 && lrow <= vars_list_len(lcol))        /* V110KEYS (measured): no Color where there is no value */
        r = labels_menu("Tools", top, 7 + os_extras, 1u | (1u << 2) | (1u << 5) | (1u << 6), draw_list);
    else {      /* measured: one row fewer with the cursor off the data */
        static char const *const t6[7] = { "Sort/Jump", "Edit", "Delete", "Insert",
            "View Window", "CSV", "Sampling" };
        popup_art = NULL;
        menu_at = at == 6 ? 5 : at;
        r = labels_menu("Tools", t6, 6 + os_extras, 1u | (1u << 2) | (1u << 5), draw_list);
        if(r == 5) r = 6;
        else if(r == 6) r = 7;
    }
    popup_art = NULL;
    if(r == 0) {
        static char const *const s[4] = { "Sort Ascending", "Sort Descending", "Jump to Top",
            "Jump to Bottom" };
        int q = labels_menu("Tools > Sort/Jump", s, 4, 0, draw_list);
        if(q < 0) *again = true;
        if(q == 0) sort_list(false);
        if(q == 1) sort_list(true);
        if(q == 2) lrow = 1;
        if(q == 3) lrow = vars_list_len(lcol) < LROWS ? vars_list_len(lcol) + 1 : LROWS;       /* V110KEYS (measured): the empty row after */
    }
    if(r == 1 && (lrow < 1 || lrow <= vars_list_len(lcol))) enter_cell(-1);      /* V110AUDITMATHS: no value there: nothing (measured) */
    if(r == 2) {
        static char const *const d[3] = { "One Value", "One List", "All Lists" };
        int q = labels_menu("Tools > Delete", d, 3, 0, draw_list);
        if(q < 0) *again = true;
        if(q == 0) list_delete_value();
        if(q == 1 && ask_delete("Delete One List?")) {
            undo_grid_save(&lists_undo);    /* V110DAILY */
            delete_list(lcol);
            if(lrow > 1) lrow = ltop = 1;
        }
        if(q == 2) delete_all_lists();
    }
    int n = vars_list_len(lcol);
    /* (V110AUDITMATHS, measured: on the empty row after the last value too: a 0 there) */
    if(r == 3 && lrow >= 1 && lrow <= n + 1) undo_grid_save(&lists_undo);     /* V110DAILY */
    if(r == 3 && lrow >= 1 && lrow <= n + 1 && vars_list_resize(lcol, n + 1)) {
        double *v = vars_list_data(lcol);
        memmove(v + lrow, v + lrow - 1, (n + 1 - lrow) * sizeof *v);
        v[lrow - 1] = 0;
        cell_colour_move(lcol, 0, lrow);
        vars_touch();
    }
    if(r == 4) {                    /* V110AUDITMATHS: the shared View Window, as the Spreadsheet's */
        bool whole = popup_whole_frame;
        popup_whole_frame = true;
        gt_view_window(draw_list, false);
        popup_whole_frame = whole;
    }
    if(r == 5) {
        popitem_t o[7];
        for(int i = 0; i < 7; i++) {
            static char const *const labels[7] = { "\x03" "0Black", "\x03" "1Blue",
                "\x03" "2Red", "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan",
                "\x03" "6Yellow" };
            o[i].label = labels[i];
            o[i].value = NULL;
            o[i].flags = POP_CHECK_ANY | (i == cell_colour(lcol, lrow) ? POP_CHECK : 0);
        }
        int q = menu("Tools > Color", o, 7, 0, draw_list);
        if(q < 0) *again = true;
        else cell_colour_set(lcol, lrow, q);
    }
    if(r == 6) {
        /* V1APPS: CSV files (csvio.c). Load > List: from the list the cursor is in;
           Load > File: the whole list file, every list emptied first (measured) */
        popitem_t const o[2] = { { "Load", NULL, POP_CHEVRON }, { "Save As", NULL, 0 } };
        int q = menu("Tools > CSV", o, 2, 0, draw_list);
        if(q < 0) *again = true;
        if(q == 0) {
            static char const *const lf[2] = { "List", "File" };
            int w = labels_menu("Tools > CSV > Load", lf, 2, 0, draw_list);
            if(w >= 0) lists_from_csv(w == 1);
        }
        if(q == 1) lists_to_csv();
    }
    if(r == 7) sn_sampling(lcol, draw_list);       /* CG100+ (STW1) */
    return r;
}

static void list_tools(void)
{
    int at = 0;
    bool again;
    do {
        int r = list_tools_once(at, &again);
        if(r >= 0) at = r;
    } while(again && !go_home);
}

//--- Setup -----------------------------------------------------------------------------

static char const *const type_names[4] = { "Calculate Statistics", "Draw Statistic Graph",
    "Hypothesis Test", "Confidence Interval" };

#define XB "\xc2"
#define MID "\xe6\xaa"
static char const *const calc_names[C_COUNT] = { "1-Variable", "2-Variable",
    "LinearReg(a\x90+b)", "LinearReg(a+b\x90)", "Med-Med", "QuadReg", "CubicReg", "QuartReg",
    "LogReg", "ExpReg(a" MID "e^b\x90)", "ExpReg(a" MID "b^\x90)", "PowerReg", "SinReg",
    "LogisticReg" };
static char const *const calc_list[C_COUNT] = { "1-Variable", "2-Variable",
    "Linear Regression(a\x90+b)", "Linear Regression(a+b\x90)", "Med-Med Regression",
    "Quadratic Regression", "Cubic Regression", "Quartic Regression", "Logarithm Regression",
    "Exp Regression(a" MID "e^b\x90)", "Exp Regression(a" MID "b^\x90)", "Power Regression",
    "Sinusoidal Regression", "Logistic Regression" };
static char const *const graph_short[G_COUNT] = { "None", "Scatter", "xyLine", "Box Plot",
    "Hist", "Broken", "Pie", "Bar", "NPPlot", "NormalDC", "Linear", "Med-Med", "Quad",
    "Cubic", "Quart", "Log", "a" MID "e^bx", "a" MID "b^x", "Power", "Sin", "Logistic" };
static char const *const graph_long[G_COUNT] = { "None", "Scatter Plot", "xy Line Graph",
    "Box Plot", "Histogram", "Broken Line Graph", "Pie Chart", "Bar Graph",
    "Normal Probability Plot", "Normal Density Curve", "Linear Regression Graph",
    "Med-Med Regression Graph", "Quadratic Regression Graph", "Cubic Regression Graph",
    "Quartic Regression Graph", "Logarithm Regression Graph",
    "Exp Regression Graph(a" MID "e^b\x90)", "Exp Regression Graph(a" MID "b^\x90)",
    "Power Regression Graph", "Sinusoidal Regression Graph", "Logistic Regression Graph" };

/* The lines of a form under its title */
enum { F_CTYPE, F_XL1, F_FR1, F_XL2, F_YL2, F_FR2, F_G1, F_G2, F_G3, F_GX, F_GY, F_GF,
       F_MARK, F_GCOL, F_TTYPE, F_MU, F_BX, F_BN, F_BP, F_LEVEL,
       F_OUTLIERS, F_BOXC, F_WHISK, F_OUTC, F_MEDC, F_PDATA, F_PDISP, F_PAREA, F_PBORDER,
       F_D1, F_D2, F_D3, F_STICK, F_A1, F_B1, F_A2, F_B2, F_A3, F_B3, F_AREA, F_BORDER,
       F_PDATA2,        /* V101SHEET2: a Spreadsheet pie's Data (its Category is F_PDATA) */
       F_EXEC };

static bool graph_two(int t) { return t == G_SCATTER || t == G_XYLINE || t >= G_LINEAR; }

static int form_lines(int *k)
{
    int n = 0;
    if(screen == SC_SUB) {
        int t = graphs[gsel].type;
        if(t == G_BOX) {
            static int const l[7] = { F_GX, F_GF, F_OUTLIERS, F_BOXC, F_WHISK, F_OUTC, F_MEDC };
            for(int i = 0; i < 7; i++) k[n++] = l[i];
        }
        else if(t == G_PIE) {
            static int const l[4] = { F_PDATA, F_PDISP, F_PAREA, F_PBORDER };
            for(int i = 0; i < 4; i++) {
                k[n++] = l[i];
                if(i == 0 && sheet_mode) k[n++] = F_PDATA2;      /* V101SHEET2 (measured) */
            }
        }
        else if(t == G_BAR) {
            static int const l[10] = { F_D1, F_D2, F_D3, F_STICK, F_A1, F_B1, F_A2, F_B2,
                F_A3, F_B3 };
            for(int i = 0; i < 10; i++) k[n++] = l[i];
        }
        else if(t != G_NONE) {
            k[n++] = F_GX;
            if(graph_two(t)) k[n++] = F_GY;
            if(t != G_NPP && t != G_SIN && t != G_LOGISTIC) k[n++] = F_GF;
            if(t == G_SCATTER || t == G_XYLINE || t == G_NPP) k[n++] = F_MARK;
            if(t == G_HIST) { k[n++] = F_AREA; k[n++] = F_BORDER; }
            else k[n++] = F_GCOL;
        }
    }
    else if(stype == ST_CALC) {
        k[n++] = F_CTYPE;
        if(ctype == C_1VAR) { k[n++] = F_XL1; k[n++] = F_FR1; }
        else {
            k[n++] = F_XL2; k[n++] = F_YL2;
            if(ctype != C_REG0 + REG_SIN && ctype != C_REG0 + REG_LOGISTIC) k[n++] = F_FR2;
        }
    }
    else if(stype == ST_GRAPH) { k[n++] = F_G1; k[n++] = F_G2; k[n++] = F_G3; }
    else if(stype == ST_TEST && st_test == SK_BINOM) {
        k[n++] = F_TTYPE; k[n++] = F_MU; k[n++] = F_BP; k[n++] = F_BX; k[n++] = F_BN; k[n++] = F_LEVEL;
    }
    else {
        n = st_lines(stype == ST_INTERVAL, k);
        if(os_extras && stype == ST_TEST) {     /* CG100+: for the conclusion line (UX6: on every test) */
            /* issue 3: above Casio's Color, so the cursor lands on it after the last number;
               under Color it was off screen and the last test's Level went unseen */
            if(k[n - 1] == ST_FIELD + 'C') { k[n] = k[n - 1]; k[n - 1] = F_LEVEL; n++; }
            else k[n++] = F_LEVEL;
        }
    }
    if(!(screen == SC_SUB && graphs[gsel].type == G_NONE)) k[n++] = F_EXEC;
    return n;
}

static double *form_value(int f)
{
    if(f >= ST_FIELD) return st_value(f);
    return f == F_BX ? &bin_x : f == F_BN ? &bin_n : f == F_BP ? &bin_p : f == F_LEVEL ? &tlevel : NULL;
}

static void mark_art(int x, int y, int mark, uint16_t c)
{
    if(mark == 0)
        for(int i = 0; i < 15; i++)
            for(int j = 0; j < 15; j++) {
                if(i < 2 || i > 12 || j < 2 || j > 12) px(x - 1 + i, y - 2 + j, c);
            }
    else if(mark == 1)
        for(int i = 0; i < 12; i++) {
            px(x + i, y + i, c); px(x + i + 1, y + i, c);
            px(x + 11 - i, y + i, c); px(x + 12 - i, y + i, c);
        }
    else
        for(int i = 0; i < 12; i++) { px(x + 5, y + i, c); px(x + 6, y + i, c);
                                      px(x + i, y + 5, c); px(x + i, y + 6, c); }
}

static bool form_sb;        /* V101FIX: the form has its scrollbar */
/* One line: the label, ':' and what follows it */
static void form_line(int f, int y, bool sel, cursor_t const *edit, expr_t const *e)
{
    uint16_t fg = sel && !edit ? OS_WHITE : OS_BLACK;
    int lx = 18, cx = 162;
    char const *label = "";
    char val[48] = "";
    int sw = -1;                /* a swatch: a colour, 10 + colour half-tone, 100 Auto */
    bool pen = form_value(f) != NULL, chev = !pen;
    if(sel && !edit) bar(0, y, list_end(form_sb), y + 23, OS_BLACK);     /* V101FIX */
    graph_t const *g = &graphs[gsel];
    switch(f) {
    case F_CTYPE: put_text(0, y, OSF_MATH, fg, calc_names[ctype]); break;
    case F_TTYPE: put_text(0, y, OSF_MATH, fg, "Binomial Test"); break;
    case F_BX: label = "x"; fit_text(bin_x, 10, val, sizeof val); break;
    case F_BN: label = "n"; fit_text(bin_n, 10, val, sizeof val); break;
    case F_BP: label = "p"; fit_text(bin_p, 10, val, sizeof val); break;     /* UX6: p, not p0 (H0's p) */
    case F_LEVEL: label = "Level"; fit_text(tlevel, 10, val, sizeof val); break;
    case F_XL1: label = "1Var XList"; cx = 216; list_name(c1x, val, sizeof val); break;
    case F_FR1: label = "1Var Freq"; cx = 216; list_name(c1f, val, sizeof val); break;
    case F_XL2: label = "2Var XList"; cx = 216; list_name(c2x, val, sizeof val); break;
    case F_YL2: label = "2Var YList"; cx = 216; list_name(c2y, val, sizeof val); break;
    case F_FR2: label = "2Var Freq"; cx = 216; list_name(c2f, val, sizeof val); break;
    case F_G1: case F_G2: case F_G3:
        lx = 0; cx = 198;
        label = f == F_G1 ? "Graph1" : f == F_G2 ? "Graph2" : "Graph3";
        snprintf(val, sizeof val, "%s", graph_short[graphs[f - F_G1].type]);
        break;
    case F_GX: lx = 0; cx = 216; label = "XList"; list_name(g->x, val, sizeof val); break;
    case F_GY: lx = 0; cx = 216; label = "YList"; list_name(g->y, val, sizeof val); break;
    case F_GF: lx = 0; cx = 216; label = "Frequency"; list_name(g->f, val, sizeof val); break;
    case F_MARK: lx = 0; cx = 216; label = "Mark Type"; break;
    case F_GCOL: lx = 0; cx = 216; label = sheet_mode ? LANG_ID(1101, "Color") : LANG_ID(1100, "Color"); break;
    case F_MU: {                /* the binomial test's tail; UX6: "H1  :p>0.7", the p put in */
        char pv[24];
        fit_text(bin_p, 10, pv, sizeof pv);
        label = "H1";
        snprintf(val, sizeof val, "p%s%s", tdata_tail == 0 ? "\x11" : tdata_tail == 1 ? "<" : ">", pv);
        break;
    }
    case F_OUTLIERS: lx = 0; cx = 216; label = "Outliers"; snprintf(val, sizeof val, "Off"); break;
    case F_BOXC: lx = 0; cx = 216; label = "Box"; sw = 0; break;
    case F_WHISK: lx = 0; cx = 216; label = "Whisker"; sw = 0; break;
    case F_OUTC: lx = 0; cx = 216; label = "OutlierColor"; sw = 2; break;
    case F_MEDC: lx = 0; cx = 216; label = "MedianColor"; sw = 0;
        if(sheet_mode) { label = "Box Inside"; sw = 10 + g->colour; }     /* V101SHEET2 (measured) */
        break;
    case F_PDATA: lx = 0; cx = 216; label = "Data"; list_name(g->x, val, sizeof val); break;
    case F_PDATA2: lx = 0; cx = 216; label = "Data"; list_name(g->y, val, sizeof val); break;
    case F_PDISP: lx = 0; cx = 216; label = "Display"; snprintf(val, sizeof val, "%%"); break;
    case F_PAREA: lx = 0; cx = 216; label = "Pie Area"; sw = 100; break;
    case F_PBORDER: lx = 0; cx = 216; label = "Pie Border"; sw = 0; break;
    case F_D1: lx = 0; cx = 216; label = "Data1"; list_name(g->x, val, sizeof val); break;
    case F_D2: lx = 0; cx = 216; label = "Data2"; snprintf(val, sizeof val, "None"); break;
    case F_D3: lx = 0; cx = 216; label = "Data3"; snprintf(val, sizeof val, "None"); break;
    case F_STICK: lx = 0; cx = 216; label = "Stick Style"; snprintf(val, sizeof val, "Length"); break;
    case F_A1: lx = 0; cx = 216; label = "D1 Area"; sw = 10 + g->colour; break;
    case F_B1: lx = 0; cx = 216; label = "D1 Border"; sw = 0; break;
    case F_A2: lx = 0; cx = 216; label = "D2 Area"; sw = 12; break;
    case F_B2: lx = 0; cx = 216; label = "D2 Border"; sw = 0; break;
    case F_A3: lx = 0; cx = 216; label = "D3 Area"; sw = 14; break;
    case F_B3: lx = 0; cx = 216; label = "D3 Border"; sw = 0; break;
    case F_AREA: lx = 0; cx = 216; label = "Area"; sw = 10 + g->colour; break;
    case F_BORDER: lx = 0; cx = 216; label = "Border"; sw = 0; break;
    }
    if(sheet_mode && *label) {      /* V101SHEET2 (measured): cells for lists, the colon at 180 */
        static struct { uint8_t f; char const *l; } const cells[] = { { F_XL1, "1VarXCell" },
            { F_FR1, "1VarFreq" }, { F_XL2, "2VarXCell" }, { F_YL2, "2VarYCell" }, { F_FR2, "2VarFreq" },
            { F_GX, "XCellRange" }, { F_GY, "YCellRange" }, { F_OUTC, "Outl Color" },
            { F_PDATA, "Category" } };
        for(unsigned i = 0; i < sizeof cells / sizeof *cells; i++) if(cells[i].f == f) label = cells[i].l;
        if(cx == 216) cx = 180;
    }
    if(f == ST_FIELD + '=') put_text(0, y, OSF_MATH, fg, st_name(stype == ST_INTERVAL));
    else if(f >= ST_FIELD) st_field(f, stype == ST_INTERVAL, &label, val, sizeof val, &sw);
    if(*label) {
        put_text(lx, y, OSF_MATH, fg, label);
        put_text(cx, y, OSF_MATH, fg, ":");
        if(f == F_MARK) mark_art(cx + 21, y + 5, g->mark, fg);
        else if(sw == 100) bits(cx + 18, y + 3, auto_art, 17, 32, fg);
        else if(sw >= 10) {         /* a half-tone area */
            popup_swatch(cx + 18, y + 3, OS_WHITE, fg);
            for(int r = 1; r < 16; r++)
                for(int i = 1; i < 27; i++) {
                    bool corner = (r == 1 || r == 15) && (i == 1 || i == 26);
                    if(!corner && !((cx + 18 + i + y + 3 + r) & 1))
                        px(cx + 18 + i, y + 3 + r, popup_colours[sw - 10]);
                }
        }
        else if(sw >= 0) popup_swatch(cx + 18, y + 3, popup_colours[sw], fg);
        else if(f == F_GCOL)
            popup_swatch(cx + 18, y + 3, popup_colours[g->colour], fg);
        else if(edit && sel) {
            m2_clip_x(cx + 18, at_right(377));
            m2_draw(e, cx + 18, y, edit);
            m2_clip_x(-1000, 1000);         /* off again */
        }
        else put_text(cx + 18, y, OSF_MATH, fg, val);
    }
    if(sel && !edit) {
        if(pen) bits(at_right(362), y + 4, pencil, 15, 15, OS_WHITE);
        else if(chev) bits(at_right(366), y + 7, chevron, 10, 6, OS_WHITE);
    }
    else if(f == F_G1 || f == F_G2 || f == F_G3)
        bits(at_right(366), y + 7, chevron, 10, 6, OS_BLACK);
}

static void draw_form_at(cursor_t const *edit, expr_t const *e)
{
    int k[20], n = form_lines(k);
    if(row > n) row = n;
    blank();
    status_bar();
    /* the title is line 0 */
    bool tsel = (row == 0);
    if(tsel) bar(0, 24, list_end(false), 47, BLUE);      /* V101FIX (above the scrollbar's track) */
    uint16_t tc = tsel ? OS_WHITE : BLUE;
    if(screen == SC_SUB) {
        char t[16];
        snprintf(t, sizeof t, "Graph%d", gsel + 1);
        put_text(0, 24, OSF_MATH, tc, t);
        put_text(198, 24, OSF_MATH, tc, ":");
        put_text(216, 24, OSF_MATH, tc, graph_short[graphs[gsel].type]);
    }
    else put_text(0, 24, OSF_MATH, tc, type_names[stype]);
    bits(at_right(366), 31, chevron, 10, 6, tc);
    if(tsel) theme_blue_sel(FR_X, FR_Y + 24, FR_X + list_end(false), FR_Y + 47);     /* V103THEME2 */
    /* The tests keep their name line and scroll the five under it; the other
       forms scroll everything under the title */
    bool fixed = screen != SC_SUB && (stype == ST_TEST || stype == ST_INTERVAL);
    int first = fixed ? 1 : 0, vis = fixed ? 5 : 6, y0 = fixed ? 72 : 48;
    int sel = row - 1 - first;
    if(row == 0) rtop = 0;
    else if(sel >= 0) {
        if(sel < rtop) rtop = sel;
        if(sel >= rtop + vis) rtop = sel - vis + 1;
    }
    else rtop = 0;
    form_sb = false;
    if(fixed) form_line(k[0], 48, row == 1, edit, e);
    form_sb = n - first > vis;      /* V101FIX: as scrollbar() below */
    for(int i = first + rtop, y = y0; i < n && page_row(y, 24, y0, TO_TABS); i++, y += 24, page_row_end()) {
        if(k[i] == F_EXEC) {
            dsubimage(FR_X + at_right(288), FR_Y + y, &img_dist_execute, 0, row == i + 1 ? 24 : 0, 92, 24,
                      DIMAGE_NONE);
            if(row == i + 1) theme_sel_pill(FR_X + at_right(288), FR_Y + y, FR_X + at_right(288) + 92 - 1, FR_Y + y + 24 - 1);
        }
        else form_line(k[i], y, row == i + 1, edit, e);
    }
    scrollbar(y0, n - first, vis, rtop);
    tabs(screen == SC_SUB || stype == ST_GRAPH ? TB_GRAPH_SETUP
         : stype == ST_TEST && st_form_graphs() ? TB_TEST_SETUP : TB_CALC_SETUP);
}

static void draw_form(void) { draw_form_at(NULL, NULL); }
void stat_draw_form(void) { draw_form(); }      /* UX6: behind stattests.c's matrix editor */

/* (the OS ignores VARIABLE on the setup forms and Select List No.: checked on
   the emulator) */
/* UX8: CG100+'s Binomial Test (Distribution > Binomial > TOOLS > Hypothesis Test too) types
   with the one field editor (catalog.h); Casio's own tests stay as the OS */
static bool cg_form(void) { return stype == ST_TEST && st_test == SK_BINOM; }
static expr_t *typing_e;
static cursor_t *typing_c;
static void draw_typing(void) { draw_form_at(typing_c, typing_e); }
static bool tools_next;
static int edit_value(int f, int first)
{
    double *v = form_value(f);
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    typing_e = e;
    typing_c = &c;
    if((cg_form() || os_extras) && field_popup_key(first)) {     /* APPFIX: every form with the + on */
        field_type(&c, first, draw_typing);
        if(m2_empty(e)) { m2_free(e); return 0; }
    }
    else if(first >= 0) flat_type(&c, first, NULL);
    else {
        char t[32];
        fit_text(*v, 10, t, sizeof t);
        m2_insert_string(&c, t);
    }
    int move = 0;
    while(1) {
        draw_form_at(&c, e);
        dupdate();
        int k = key_wait();
        tools_next = k == K_TOOLS && os_extras;     /* APPFIX: as EXE, then the TOOLS menu */
        if(tools_next) k = K_EXE;
        if(k == K_EXE || k == K_OK || k == K_DOWN || k == K_UP) {
            if(k != K_EXE && k != K_OK && flat_type(&c, k, NULL)) continue;
            int step = k == K_UP ? -1 : 1;
            if(m2_empty(e)) { if(k == K_UP || k == K_DOWN) move = step; break; }
            char ascii[160];
            double r;
            sh_ascii(e, ascii, sizeof ascii);
            if(!ev_value(ascii, &r)) { error_box("Syntax ERROR", draw_typing); sh_err_cursor(&c, e); continue; }
            *v = r;
            if(f >= ST_FIELD) st_value_set(f);
            move = step;
            break;
        }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(k == K_SETTINGS && os_extras) { stat_settings(draw_typing); continue; }     /* APPFIX */
        flat_type(&c, k, cg_form() || os_extras ? draw_typing : NULL);
    }
    m2_free(e);
    return move;
}

/* "Select List No." (measured, OS 02.20, on every list field): the Enter
   Value panel, rows 53-184, its title over a dotted rule at 108; the label at
   (48, 115); the number in the maths font from (288, 144) over a 2-row
   underline at rows 168-169, x 288-326. A whole number 1-26 is taken. */
static cursor_t lno;
static char const *lno_title;           /* NULL: "Select List No." over the form */
static void (*lno_behind)(void);
/* V110AUDITMATHS: Tools > Sort's dialogs: another label, the largest number taken (0: a list's), and what is wrong with a
   list named (NULL: nothing) */
static char const *lno_label;
static int lno_max;
static char const *(*lno_check)(int l);
static void draw_list_no(void)
{
    if(lno_behind) lno_behind();
    else draw_form();
    popup_dim();
    popup_frame(53, 132);
    char const *title = lno_title ? lno_title : "Select List No.", *more = lang_beside(title, 1);
    pop_text(48, 67, OSF_MENU, OS_BLACK, title);
    if(more) pop_text(48, 85, OSF_MENU, OS_BLACK, more);        /* V200LANG */
    for(int x = 32; x <= 344; x += 2) pop_px(x, 108, OS_BLACK);
    pop_text(48, 115, OSF_MENU, OS_BLACK, lno_label ? lno_label : "List[1~26]:");
    m2_no_box = true;                       /* V110AUDITMATHS (measured): empty, the cursor and no box */
    m2_draw(lno.e, at_mid_x(288), at_mid_y(144), &lno);
    m2_no_box = false;
    pop_bar(288, 168, 326, 169, OS_BLACK);
}

bool stat_list_stay;                    /* V110FIN: OK with nothing typed stays (measured in Financial) */
static bool list_no(int *l, int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    lno.e = e;
    lno.pos = 0;
    if(first >= 0) keypad_type(&lno, first);
    bool ok = false;
    key_wait_release();
    while(1) {
        draw_list_no();
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) {
            char ascii[160];
            double r;
            m2_to_ascii(e, ascii, sizeof ascii);
            if(m2_empty(e)) { if(stat_list_stay || lno_label) continue; break; }
            if(!ev_value(ascii, &r)) { error_box("Syntax ERROR", draw_list_no); continue; }
            /* measured: 27 gives "Out of Domain" over the dimmed dialog */
            char const *no = r != floor(r) || r < 1 || r > (lno_max ? lno_max : NLIST) ? "Out of Domain" : lno_check ? lno_check((int)r - 1) : NULL;
            if(no) { m2_cursor_off = true; popup_message(no, NULL, draw_list_no); m2_cursor_off = false; continue; }
            *l = (int)r - 1;
            ok = true;
            break;
        }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); lno.e = e; lno.pos = 0; continue; }
        /* V110AUDITMATHS (measured): how many lists takes digits only */
        if(lno_max && k != K_SHIFT && k != K_ALPHA && k != K_DEL && k != K_LEFT && k != K_RIGHT) {
            if(keypad_mod()) { keypad_mod_clear(); continue; }
            if(!(k == K_0 || k == K_1 || k == K_2 || k == K_3 || k == K_4 || k == K_5 || k == K_6 || k == K_7 || k == K_8 || k == K_9)) continue;
        }
        keypad_type(&lno, k);
    }
    key_wait_release();
    m2_free(e);
    return ok;
}

/* A list for a field: "1" first when none is allowed */
/* V101SHEET2: "Cell Range:" (measured: OK puts the cursor before the range; a key types a new one) */
static void ask_range(int *l, int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    if(first == -1 && *l >= SR_BASE) {
        char t[24];
        list_name(*l, t, sizeof t);
        cursor_t c = { e, 0 };
        m2_insert_string(&c, t);
        first = -2;
    }
    bool lower = m2_lower;
    m2_lower = false;
    popup_input_right = true;
    popup_input_x = 162;
    while(popup_input("Cell Range:", e, draw_form, first)) {
        int c0, r0, c1, r1;
        if(sheet_parse_range(e, &c0, &r0, &c1, &r1)) { *l = sr_id(c0, r0, c1, r1); break; }
        popup_message("Range ERROR", NULL, draw_form);         /* (V110AUDITMATHS: its words, and for an empty one: measured) */
        first = -2;
    }
    popup_input_right = false;
    popup_input_x = 0;
    m2_lower = lower;
    m2_free(e);
}

static void pick_list(char const *title, int *l, bool one)
{
    if(sheet_mode) {
        static char const *const items[2] = { "1", "Cell Range" };
        if(!one) { ask_range(l, -1); return; }
        int cur = *l >= 0;
        pick_style = 2;             /* (measured: the short panel) */
        int r = pick(title, items, 2, cur, 0, cur, draw_form);
        if(r == 0) *l = -1;
        if(r == 1) ask_range(l, -1);
        return;
    }
    if(!one) { list_no(l, -1); return; }
    static char const *const items[2] = { "1", "List" };
    int cur = *l >= 0;
    int r = pick(title, items, 2, cur, 0, cur, draw_form);
    if(r == 0) *l = -1;
    if(r == 1) list_no(l, -1);
}

static void colour_popup(int *colour)
{
    static char const *const names[POPUP_COLOURS] = { "\x03" "0Black", "\x03" "1Blue",
        "\x03" "2Red", "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow" };
    popitem_t it[POPUP_COLOURS];
    for(int i = 0; i < POPUP_COLOURS; i++) {
        it[i].label = names[i];
        it[i].value = NULL;
        it[i].flags = POP_CHECK_ANY | (i == *colour ? POP_CHECK : 0);
    }
    int r = menu("Color Select", it, POPUP_COLOURS, 0, draw_form);
    if(r >= 0) *colour = r;
}

static void select_type(void)
{
    static char const *const t[4] = { "Calculate Summary Statistics", "Draw Statistics Graph",
        LANG_ID(1004, "Hypothesis Test"), LANG_ID(1005, "Confidence Interval") };
    if(sheet_mode) pick_style = 3;      /* V101SHEET2: the Spreadsheet's two (sheet.c's frame) */
    int r = pick("Select Type:", t, sheet_mode ? 2 : 4, stype, 0, 0, draw_form);
    /* (measured: the form starts again, with 1-Variable) */
    if(r >= 0) { stype = r; row = 0; rtop = 0; ctype = C_1VAR; }
}

//--- Calculation results ---------------------------------------------------------

#define MAXLINES (SM_MAX + 16)
typedef struct { char name[10]; char val[40]; char sign; bool isnum; double num; } rline_t;
static rline_t *rl;         /* from the heap: 1-Variable can list hundreds of modes */
static int nrl, rlcap;
static char const *out_title;
static sm_reg_t reg;

static bool room(void)
{
    if(nrl >= MAXLINES) return false;
    if(nrl < rlcap) return true;
    rline_t *p = realloc(rl, (rlcap + 32) * sizeof *p);
    if(!p) return false;
    rl = p;
    rlcap += 32;
    return true;
}

static void add(char const *name, double v)
{
    if(!room()) return;
    snprintf(rl[nrl].name, sizeof rl[nrl].name, "%s", name);
    fit_text(v, 10, rl[nrl].val, sizeof rl[nrl].val);
    rl[nrl].sign = '=';
    rl[nrl].isnum = true;
    rl[nrl].num = v;
    nrl++;
}

/* a line written from x = 0: the regression's formula */
static void add_text(char const *t)
{
    if(!room()) return;
    rl[nrl].sign = 0;
    rl[nrl].isnum = false;
    snprintf(rl[nrl].val, sizeof rl[nrl].val, "%s", t);
    nrl++;
}

/* The rows a calculation or graph works on, from the heap on first use */
static double *gx, *gy, *gf;
static bool work_arrays(void)
{
    if(!gx && (gx = malloc(3 * SM_MAX * sizeof *gx))) {
        gy = gx + SM_MAX;
        gf = gy + SM_MAX;
        memset(gx, 0, 3 * SM_MAX * sizeof *gx);
    }
    return gx != NULL;
}

/* x, y and frequency from the lists; the rows, or 0 with *why set */
static int gather(int xl, int yl, int fl, double *x, double *y, double *f, char const **why)
{
    if(xl >= SR_BASE) {         /* V101SHEET2: cells */
        int n = sr_len(xl);
        if(n < 0 || (yl >= SR_BASE && sr_len(yl) < 0) || (fl >= SR_BASE && sr_len(fl) < 0)) {
            *why = "Range ERROR";
            return 0;
        }
        if((yl >= SR_BASE && sr_len(yl) != n) || (fl >= SR_BASE && sr_len(fl) != n)) {
            *why = "Dimension ERROR";
            return 0;
        }
        if(n > SM_MAX || !x) { *why = "Memory ERROR"; return 0; }
        for(int i = 0; i < n; i++) {
            int rc = sr_get(xl, i, &x[i]);
            if(!rc && y) { y[i] = 0; if(yl >= SR_BASE) rc = sr_get(yl, i, &y[i]); }
            f[i] = 1;
            if(!rc && fl >= SR_BASE) rc = sr_get(fl, i, &f[i]);
            if(rc) { *why = rc == 1 ? "No Data" : "Syntax ERROR"; return 0; }
            if(f[i] < 0) { *why = "Math ERROR"; return 0; }
        }
        return n;
    }
    int n = vars_list_len(xl);
    if(!n) { *why = "No Data"; return 0; }
    if((yl >= 0 && vars_list_len(yl) != n) || (fl >= 0 && vars_list_len(fl) != n)) {
        *why = "Dimension ERROR";
        return 0;
    }
    if(n > SM_MAX || !x) { *why = "Memory ERROR"; return 0; }
    for(int i = 0; i < n; i++) {
        x[i] = vars_list_get(xl, i);
        if(y) y[i] = yl >= 0 ? vars_list_get(yl, i) : 0;
        f[i] = fl >= 0 ? vars_list_get(fl, i) : 1;
        if(f[i] < 0) { *why = "Math ERROR"; return 0; }
    }
    return n;
}

/* a graph's rows (V101SHEET2: a Spreadsheet pie's numbers are its Data cells, y) */
static int gather_g(graph_t const *g, char const **why)
{
    if(sheet_mode && g->type == G_PIE) return gather(g->y, -1, -1, gx, gy, gf, why);
    return gather(g->x, graph_two(g->type) ? g->y : -1, g->f, gx, gy, gf, why);
}

/* imp2: 8 KB each, on the heap from the first use on: static RAM is short. sums() fills one of them; they are read after it said true */
static sm_one_t *one, *two;
static bool sums(double const *v, double const *f, int n, sm_one_t **o)
{
    if(!*o) *o = calloc(1, sizeof **o);
    return *o && sm_one(v, f, n, *o);
}

/* V200STOP: the last fit is kept: a graph draws it again after every key, and SinReg's over long lists takes many seconds */
static bool fit(int type, int n, double const *x, double const *y, double const *f, sm_reg_t *g)
{
    static sm_reg_t kept;
    static uint32_t of;
    uint32_t h = 2166136261u + type * 64u + n;
    double const *a[] = { x, y, f };
    for(int k = 0; k < 3; k++) {
        for(int i = 0; a[k] && i < n; i++) {
            uint32_t w[2];
            memcpy(w, &a[k][i], sizeof w);
            h = (h ^ w[0]) * 16777619u; h ^= h >> 15;
            h = (h ^ w[1]) * 16777619u; h ^= h >> 15;
        }
    }
    if(!h) h = 1;
    if(h != of) {
        of = 0;
        if(!sm_regress(type, n, x, y, f, &kept)) return false;
        of = h;
    }
    *g = kept;
    return true;
}

#define Y_EQ "\xe6\xf0="
#define VX "\x90"
static char const *const formulas[REG_COUNT] = {
    Y_EQ "a" VX "+b", Y_EQ "a+b" VX, Y_EQ "a" VX "+b",
    Y_EQ "a" VX "\xe5\xc2+b" VX "+c",
    Y_EQ "a" VX "\xe5\xc3+b" VX "\xe5\xc2+c" VX "+d",
    Y_EQ "a" VX "\xe5\xc4+b" VX "\xe5\xc3+c" VX "\xe5\xc2+d" VX "+e",
    Y_EQ "a+b" MID "ln" VX, Y_EQ "a" MID "e^b" VX, Y_EQ "a" MID "b^" VX,
    Y_EQ "a" MID VX "^b", Y_EQ "a" MID "sin(b" VX "+c)+d",
    Y_EQ "c\xb9(1+a" MID "e^(\x87" "b" VX "))",
};

/* sx or sy: nothing after = for one value (n-1 is 0), as on the OS (measured) */
static void add_ssd(char const *name, sm_one_t const *o)
{
    add(name, o->ssd);
    if(o->count <= 1 && nrl) { rl[nrl - 1].val[0] = 0; rl[nrl - 1].isnum = false; }
}

static char const *calculate(void)
{
    char const *why = NULL;
    nrl = 0;
    out_title = ctype == 0 ? LANG_ID(1289, "1-Variable") : ctype == 1 ? LANG_ID(1290, "2-Variable") : calc_names[ctype];
    if(ctype == C_1VAR) {
        int n = gather(c1x, -1, c1f, gx, NULL, gf, &why);
        if(!n) return why;
        if(!sums(gx, gf, n, &one)) return "Math ERROR";
        dist_set_one_var(one->mean, one->sd);          /* for Calculate's t( */
        st_note_one(one->mean, one->ssd, one->count);   /* the tests' x-bar, sx, n */
        stat_vars_one(one);                         /* ST3: Calculate's x-bar, Q1 ... */
        add(XB, one->mean);
        add("\xe5\x51x", one->sum);
        add("\xe5\x51x\xe5\xc2", one->sum2);
        add("\xe6\x51x", one->sd);
        add_ssd("sx", one);
        add("n", one->count);
        add("minX", one->min);
        add("Q1", one->q1);
        add("Med", one->med);
        add("Q3", one->q3);
        add("maxX", one->max);
        for(int i = 0; i < one->nmode && !work_stop(); i++) add("Mod", one->mode[i]);
        add("Mod:n", one->nmode);
        add("Mod:F", one->modef);
        return NULL;
    }
    bool nofreq = ctype == C_REG0 + REG_SIN || ctype == C_REG0 + REG_LOGISTIC;
    int n = gather(c2x, c2y, nofreq ? -1 : c2f, gx, gy, gf, &why);
    if(!n) return why;
    if(ctype == C_2VAR) {
        if(!sums(gx, gf, n, &one) || !sums(gy, gf, n, &two)) return "Math ERROR";
        double sxy = 0;
        for(int i = 0; i < n; i++) sxy += gf[i] * gx[i] * gy[i];
        stat_vars_two(one, two, sxy);              /* ST3 */
        add(XB, one->mean);
        add("\xe5\x51x", one->sum);
        add("\xe5\x51x\xe5\xc2", one->sum2);
        add("\xe6\x51x", one->sd);
        add_ssd("sx", one);
        add("n", one->count);
        add("\xc3", two->mean);
        add("\xe5\x51y", two->sum);
        add("\xe5\x51y\xe5\xc2", two->sum2);
        add("\xe6\x51y", two->sd);
        add_ssd("sy", two);
        add("\xe5\x51xy", sxy);
        add("minX", one->min);
        add("maxX", one->max);
        add("minY", two->min);
        add("maxY", two->max);
        return NULL;
    }
    int t = ctype - C_REG0;
    if(!fit(t, n, gx, gy, gf, &reg)) return "Math ERROR";
    stat_vars_reg(&reg, t);                          /* ST3 */
    add("a", reg.a);
    add("b", reg.b);
    if(t == REG_QUAD || t == REG_CUBIC || t == REG_QUART || t == REG_SIN || t == REG_LOGISTIC)
        add("c", reg.c);
    if(t == REG_CUBIC || t == REG_QUART || t == REG_SIN) add("d", reg.d);
    if(t == REG_QUART) add("e", reg.e);
    if(t == REG_AXB || t == REG_ABX || t == REG_LOG || t == REG_EXPE || t == REG_EXPAB
       || t == REG_POWER) add("r", reg.r);
    if(t != REG_MEDMED && t != REG_SIN && t != REG_LOGISTIC) add("r\xe5\xc2", reg.r2);
    if(t != REG_MEDMED) add("MSe", reg.mse);
    add_text(formulas[t]);
    return NULL;
}

/* CG100+: the exact binomial test (STH01) with its conclusion (STH02) */
static void tail_p(char const *name, double v)      /* (small ones as the other tests write theirs) */
{
    char t[40];
    st_result_text(v, t, sizeof t);
    stat_line(name, '=', t);
    stat_note_value(v);
}
static char const *binom_run(void)
{
    nrl = 0;
    int n = (int)bin_n, x = (int)bin_x;
    if(bin_n != n || bin_x != x || n < 1 || n > BINOM_MAXN) return "Argument ERROR";
    double *w = malloc((n + 1) * sizeof *w);
    if(!w) return "Memory ERROR";
    binom_result_t b;
    int ok = binom_test(x, n, bin_p, tlevel, tdata_tail == 1 ? -1 : tdata_tail == 2 ? 1 : 2, &b, w);
    free(w);
    if(!ok) return "Argument ERROR";
    out_title = "Binomial Test";
    char t[40], pv[24], lv[24];
    char rc = tdata_tail == 0 ? '\x11' : tdata_tail == 1 ? '<' : '>';
    add("p", bin_p);
    if(nrl) rl[0].sign = rc;
    /* the tail probability of x, named: P(X\x12x) or P(X\x10x) (UX6; was "Prob") */
    bool upper = tdata_tail == 2 || (tdata_tail == 0 && !(x < n * bin_p));
    snprintf(t, sizeof t, "P(X%c%d)", upper ? '\x12' : '\x10', x);
    tail_p(t, b.p);
    if(b.lo_c >= 0 && b.hi_c <= n) snprintf(t, sizeof t, "CR: X\x10%d or X\x12%d", b.lo_c, b.hi_c);
    else if(b.lo_c >= 0) snprintf(t, sizeof t, "CR: X\x10%d", b.lo_c);
    else if(b.hi_c <= n) snprintf(t, sizeof t, "CR: X\x12%d", b.hi_c);
    else snprintf(t, sizeof t, "CR: none");
    add_text(t);
    /* V4 (AQA Nov20 Q18(b)(i)): the CR's own boundary probability, then the first one past the level, in
       H1's tail(s), as the mark schemes write them ("P(X<=11)=0.0295 < 0.05, P(X<=12)=0.0568 > 0.05"; each
       its own A1) and binomtest()'s Working orders them. Was "Sig", the actual level, which no screen
       explained. An empty region in a tail keeps only the first one past it (P(X<=0), P(X>=n)): why it is
       empty. "P(X>=1999)=" and 10 characters is 21 cells */
    if(b.tail != 1) {
        if(b.lo_c >= 0) { snprintf(t, sizeof t, "P(X\x10%d)", b.lo_c); tail_p(t, b.lo_sig); }
        if(b.lo_c < n) { snprintf(t, sizeof t, "P(X\x10%d)", b.lo_c + 1); tail_p(t, b.lo_next); }
    }
    if(b.tail != -1) {          /* hi_c is n + 1 for no region */
        if(b.hi_c <= n) { snprintf(t, sizeof t, "P(X\x12%d)", b.hi_c); tail_p(t, b.hi_sig); }
        if(b.hi_c > 0) { snprintf(t, sizeof t, "P(X\x12%d)", b.hi_c - 1); tail_p(t, b.hi_next); }
    }
    /* G10: the comparison for the M1 ("0.169 > 0.10"), as the Z tests' "p=...<0.05": the P(X...)
       value above against the level, half of it for p not equal. Its label stays on that row:
       "P(X>=18)=" in front makes 22+ cells, past the 21 left of the scroll bar */
    st_result_text(b.p, pv, sizeof pv);
    fit_text(b.compare, 10, lv, sizeof lv);
    snprintf(t, sizeof t, "%s%c%s", pv, !b.reject ? '>' : b.p < b.compare ? '<' : '\x10', lv);
    add_text(t);
    add_text(b.reject ? "Reject H\xe5\xd0" : "Do not reject H\xe5\xd0");
    /* G9: in context, as the 1-Proportion test's (stattests.c conclusion()): 21 cells a line */
    char c[TC_MAX], ln[8][TC_W];
    test_conclusion(c, sizeof c, b.reject, TC_PROP, tdata_tail == 1 ? '<' : tdata_tail == 2 ? '>' : '\x11', tlevel);
    for(int i = 0, k = test_lines(TR(c), 21, ln, 8); i < k; i++) add_text(ln[i]);
    add("x", x);
    add("n", n);
    /* G10: both hypotheses (the B1), last, as the Z/t tests write theirs (stattests.c hyp_lines) */
    ev_num_text(bin_p, 10, NEG, pv, sizeof pv);
    snprintf(t, sizeof t, "H\xe5\xd0:p=%s", pv);
    add_text(t);
    snprintf(t, sizeof t, "H\xe5\xd1:p%c%s", rc, pv);
    add_text(t);
    return NULL;
}

static void draw_text_results(void)
{
    blank();
    status_bar();
    put_text(0, 24, OSF_MATH, BLUE, out_title);
    if(otop > nrl - 6) otop = nrl - 6;
    if(otop < 0) otop = 0;
    for(int i = otop, y = 48; i < nrl && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end()) {
        rline_t const *l = &rl[i];
        if(!l->sign) { put_text(0, y, OSF_MATH, OS_BLACK, l->val); continue; }
        char sg[2] = { l->sign, 0 };
        put_text(18, y, OSF_MATH, OS_BLACK, l->name);
        /* a name longer than the column (UX6: "P(X\x12 21)") pushes the sign and value right */
        int sx = 18 + os_text_width(OSF_MATH, l->name);
        if(sx < 108) sx = 108;
        put_text(sx, y, OSF_MATH, OS_BLACK, sg);
        put_text(sx + 18, y, OSF_MATH, OS_BLACK, l->val);
    }
    scrollbar(48, nrl, 6, otop);
    if(out_kind == O_GRESULT) {
        /* "Results | Graph" with the longer name written over its second tab */
        tabs(TB_GRESULT);
        bar(212, at_bottom(195), 336, at_bottom(214), OS_BLACK);
        put_text(274 - os_text_width(OSF_MENU, "Regression Graph") / 2, at_bottom(195), OSF_MENU,
                 OS_WHITE, "Regression Graph");
    }
    else tabs(out_kind == O_G1RESULT ? TB_GRAPH_RESULTS : out_kind == O_TEST && st_has_graph() ? TB_TEST_RESULTS : TB_RESULTS);
}

//--- Graphs ------------------------------------------------------------------------------

/* V110KEYS (measured in cgemu): a statistics graph is drawn on Graph&Table's own plane: one View Window for both
   apps (a graph sets it from its data and leaves it so), the same grid, axes, numbers, Zoom, Sketch, View Window
   form and pan. Between sg_in and sg_out gt_graph.c's drawing and tools are this app's: no functions, the graphs
   as gt_data_draw, this tab bar and status bar. A pie has no plane and is drawn here. */
static bool st3_full;                   /* after a tool the tab bar stays away */
static int sg_depth, sg_fn = -1;        /* Draw Function's row, over the graphs; -1 none */
static int st3_rg_extra = -1;           /* Draw Regression Graph's choice (a REG_ type), or -1 */
static bool st3_stale;                  /* the graphs were drawn again: gx, gy, gf are not Trace's */
static uint32_t sg_count;               /* another picture's number whenever what is drawn changed */
static void sg_draw(void), sg_tabs(void);
static bool sg_auto(void);
static void out_leave(void), st3_point(int cx, int cy);
static void st3_reset(void), st3_trace(void), st3_ycal(void), st3_graph_key(int k), st3_rgraph_tools(void),
    st3_rgraph_key(int k), st3_open_rgraph(void), st3_pick_calc(void), st3_save_function(void);
static void status_bar(void);

static struct { bool full, points, split; int nfn, nmark; } sg_was;
static bool sg_plane(void) { return graphs[drawn].type != G_PIE; }
static void sg_in(void)
{
    if(sg_depth++) return;
    sg_was.full = gt_graph_full; sg_was.points = gt_points_mode; sg_was.split = gt_split_graph_on;
    sg_was.nfn = gt_nfn; sg_was.nmark = gt_nmark;
    gt_setup_load();
    gt_graph_full = st3_full;
    gt_points_mode = 0;
    gt_split_graph_on = false;
    gt_nfn = gt_nmark = 0;
    gt_data_draw = sg_draw;
    gt_data_key = sg_count;
    gt_no_y = !graph_two(graphs[drawn].type);
    gt_plain_axes = graphs[drawn].type == G_BAR;
    gt_tabs_draw = sg_tabs;
    gt_status_draw = status_bar;
    gt_graph_keep(true);
}
static void sg_out(void)
{
    if(--sg_depth) return;
    gt_graph_keep(false);
    st3_full = gt_graph_full;
    gt_graph_full = sg_was.full; gt_points_mode = sg_was.points; gt_split_graph_on = sg_was.split;
    gt_nfn = sg_was.nfn; gt_nmark = sg_was.nmark;
    gt_data_draw = NULL;
    gt_no_y = gt_plain_axes = false;
    gt_tabs_draw = NULL;
    gt_status_draw = NULL;
}

/* (kept near the plot: a line's far end is not walked to for ever) */
static int near_px(int v) { return v < -1900 ? -1900 : v > 1900 ? 1900 : v; }
static int gcol(double x) { return near_px(gt_sx(x)); }
static int grow(double y) { return near_px(gt_sy(y)); }
/* a box plot's rows do not follow the window (measured) */
#define BOX_ROW(r) (GY0 - 27 + (r))

static void gpx(int x, int y, uint16_t c)
{
    if(x >= PX0 && x <= PX1 && y >= PY0 && y <= PY1) px(x, y, c);
}

static bool line_thick;         /* a test graph's curve: a 3 x 3 brush */
static void dot(int x, int y, uint16_t c)
{
    int r = line_thick;
    for(int j = -r; j <= r; j++) for(int i = -r; i <= r; i++) gpx(x + i, y + j, c);
}
static void line(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    if(-dy > dx) {      /* steep: one pixel a row; halfway goes left (measured) */
        for(int y = y0; ; y += sy) {
            int num = 2 * (y - y0) * (x1 - x0), den = 2 * (y1 - y0);
            if(den < 0) { num = -num; den = -den; }
            int t = num - den / 2, q = t / den;     /* ceil((num - den / 2) / den) */
            if(t % den > 0) q++;
            dot(x0 + q, y, c);
            if(y == y1) break;
        }
        return;
    }
    int err = dx + dy;
    for(int n = 0; n < 4000; n++) {
        dot(x0, y0, c);
        if(x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if(e2 >= dy) { err += dy; x0 += sx; }
        if(e2 <= dx) { err += dx; y0 += sy; }
    }
}
void stat_thick_line(int x0, int y0, int x1, int y1, uint16_t c)
{
    line_thick = true;
    line(x0, y0, x1, y1, c);
    line_thick = false;
}

static void mark(int x, int y, int kind, uint16_t c)
{
    if(x < PX0 || x > PX1 || y < PY0 || y > PY1) return;        /* ST3 (measured after +): a point off the plot is not drawn */
    for(int i = -4; i <= 4; i++)
        for(int j = -4; j <= 4; j++) {
            bool on;
            if(kind == 0) on = abs(i) >= 3 || abs(j) >= 3;
            else if(kind == 1) on = abs(i) == abs(j) || i == j + 1 || -i == j + 1;
            else if(kind == 2) on = i == 0 || j == 0;
            else on = true;
            if(on) gpx(x + i, y + j, c);
        }
}

/* A filled box: every other pixel in the colour, a black outline */
static void box(int x0, int y0, int x1, int y1, uint16_t c)
{
    for(int y = y0 < PY0 ? PY0 : y0; y <= y1 && y <= PY1; y++)
        for(int x = x0 < PX0 ? PX0 : x0; x <= x1 && x <= PX1; x++) {
            if(x == x0 || x == x1 || y == y0 || y == y1) gpx(x, y, OS_BLACK);
            else if(!((x + y) & 1)) {   /* the grid stays on top */
                if(!(x >= 0 && x < FR_W && y >= 0 && y < FR_H
                     && gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] == theme_grid_colour()))
                    gpx(x, y, c);
            }
        }
}

/* V101SHEET2: a Spreadsheet pie's slices are named by its Category cells (measured) */
static int pie_cat = -1;
static void pie_name(int i, char *t, int size)
{
    if(pie_cat < SR_BASE) { snprintf(t, size, "%c", 'A' + i); return; }
    int c, r;
    bool left;
    sr_cell(pie_cat, i, &c, &r);
    sh_cell_t const *x = sh_find(c, r);
    if(x) sh_cell_text(x, t, size, &left);
    else t[0] = 0;
}

static int pie_r, pie_y, pie_step = 21;     /* EACT3: a card's: its radius (0: the app's own), middle row, list */
static void pie(int n)
{
    static uint16_t const col[6] = { BLUE, 0xf800, 0x07e0, 0xf81f, CYAN, 0xffe0 };
    double total = 0, at = 0;
    for(int i = 0; i < n; i++) total += gx[i];
    if(!(total > 0) || n > 26) return;
    double edge[27];
    for(int i = 0; i < n; i++) { edge[i] = at / total; at += gx[i]; }
    edge[n] = 1;
    /* measured: centre (291, 109); the rim is 5818 < d^2 <= 6123. It hangs on
       the right edge, half way down the plot */
    int const R = pie_r ? pie_r : 78, in = pie_r ? (R - 2) * (R - 2) : 5818, out = pie_r ? R * R + R / 2 : 6123;
    int cx = at_right(291), cy = pie_r ? pie_y : at_mid_y(109);
    for(int y = cy - R; y <= cy + R && !work_stop(); y++)
        for(int x = cx - R; x <= cx + R; x++) {
            int u = x - cx, v = y - cy, d = u * u + v * v;
            if(d > out) continue;
            double a = atan2(u, -v) / (2 * DM_PI);
            if(a < 0) a += 1;
            int i = 0;
            while(i + 1 < n && a >= edge[i + 1]) i++;
            /* (the OS's rim leaves out (+-71, +-28), though (7, 76), as far
               out, is on it) */
            if(d > in && !(abs(u) == 71 && abs(v) == 28)) px(x, y, OS_BLACK);
            else if(!((x + y) & 1)) px(x, y, col[i % 6]);
            else px(x, y, OS_WHITE);
        }
    for(int i = 0; i < n; i++) {
        double a = 2 * DM_PI * edge[i];
        int const whole[4] = { 0, 0, FR_W - 1, FR_H - 1 };
        if(ln_line(whole, cx, cy, cx + R * sin(a), cy - R * cos(a), OS_BLACK, GT_THIN)) continue;
        line(cx, cy, cx + (int)floor(R * sin(a) + 0.5),
             cy - (int)floor(R * cos(a) + 0.5), OS_BLACK);
    }
    for(int i = 0; i < n; i++) {
        /* a letter in each slice of 15 degrees or more, at the mean of the
           centre and the slice's start, middle and end on the rim: within a
           few pixels of the OS's places (its exact rule is not known). A
           white shadow one down and right. */
        double a0 = 2 * DM_PI * edge[i], a1 = 2 * DM_PI * edge[i + 1], am = (a0 + a1) / 2;
        char t[16];
        pie_name(i, t, sizeof t);
        if(edge[i + 1] - edge[i] >= 15.0 / 360) {
            double lx = cx + R * (sin(a0) + sin(am) + sin(a1)) / 4;
            double ly = cy - R * (cos(a0) + cos(am) + cos(a1)) / 4;
            int tx = (int)floor(lx - 4.5), ty = (int)floor(ly - 6.5);
            put_text(tx + 1, ty + 1, OSF_MENU, OS_WHITE, t);
            put_text(tx, ty, OSF_MENU, OS_BLACK, t);
        }
        if(i < (pie_r ? 6 : 8)) {
            int y = (pie_r ? pie_y - R : 29) + pie_step * i;
            for(int v = 0; v <= 10; v++)        /* the other pixels from box()'s */
                for(int u = 3; u <= 13; u++)
                    px(u, y + v, u == 3 || u == 13 || !v || v == 10 ? OS_BLACK
                       : ((u - 3 + v) & 1) ? col[i % 6] : OS_WHITE);
            put_text(15, y - 2, OSF_MENU, OS_BLACK, t);
            char v[16];
            fit_text(100 * gx[i] / total, 6, v, sizeof v);
            int l = (int)strlen(v);
            snprintf(v + l, sizeof v - l, "%%");
            int x0 = pie_cat >= SR_BASE ? 193 - 12 * (int)strlen(v) : 61;   /* V101SHEET2: to the right (measured) */
            for(int j = 0; v[j]; j++) {
                char one_char[2] = { v[j], 0 };
                put_text(x0 + 12 * j + 6 - os_text_width(OSF_MENU, one_char) / 2
                         + (v[j] == '%' ? 1 : 0), y - 2, OSF_MENU,
                         OS_BLACK, one_char);
            }
        }
    }
}

/* a normal probability plot's points: the data in order in gx, their z in gy */
static void npp_points(int n)
{
    for(int i = 1; i < n && !work_stop(); i++) {
        double v = gx[i];
        int j = i;
        while(j > 0 && gx[j - 1] > v) { gx[j] = gx[j - 1]; j--; }
        gx[j] = v;
    }
    for(int i = 0; i < n && !work_stop(); i++) { work_done(i, n); gy[i] = sm_invnorm((i + 0.5) / n); }
}

/* a histogram's classes: hist_width each from hist_start; how many, cnt[] their counts, *top the largest */
static int classes(int n, double *cnt, double *top)
{
    int nc = 0;
    memset(cnt, 0, 64 * sizeof *cnt);
    for(int i = 0; i < n; i++) {
        int k = (int)floor((gx[i] - hist_start) / hist_width + 1e-9);
        if(k < 0 || k >= 63) continue;
        cnt[k] += gf[i];
        if(k + 1 > nc) nc = k + 1;
    }
    *top = 0;
    for(int i = 0; i < nc; i++) if(cnt[i] > *top) *top = cnt[i];
    return nc;
}

/* V110KEYS (measured): the View Window a drawn graph sets (Settings > View Window: Auto): over all the graphs' data,
   a sixth of the range more at each side and a third below and above (a histogram's from its first class to one
   after its last, and 0 to the largest count; a normal curve's 0 to its peak); a box plot leaves y as it is; the
   scales stay as they are too. The window is Graph&Table's. false: every x or every y the same */
static bool sg_auto(void)
{
    double lo[2] = { 1e300, 1e300 }, hi[2] = { -1e300, -1e300 };
    bool first = true;
    if(set_v[SI_VIEWWIN] == 1) return true;
    for(int i = 0; i < 3; i++) {
        char const *why = NULL;
        int t = graphs[i].type, n = t == G_NONE ? 0 : gather_g(&graphs[i], &why);
        double *of[2] = { gx, graph_two(t) ? gy : NULL };
        if(!n) continue;
        if(t == G_PIE) return true;
        if(t == G_BAR && first) {       /* (measured: 1..5's -0.1..12.5, a largest value of 7 -3.26666..9.56666) */
            double top = 0;
            for(int j = 0; j < n; j++) if(gx[j] > top) top = gx[j];
            if(!(top > 0)) return true;
            gt_xmin = -0.1; gt_xmax = 12.5;
            gt_ymin = -top * 7 / 15; gt_ymax = top * 41 / 30;
            return true;
        }
        if((t == G_HIST || t == G_BROKEN) && first) {
            double cnt[64], top;
            int nc = classes(n, cnt, &top);
            if(!nc) return true;
            lo[0] = hist_start; hi[0] = hist_start + (nc + 1) * hist_width;
            lo[1] = 0; hi[1] = top;
            break;
        }
        for(int a = 0; a < 2; a++)
            for(int j = 0; of[a] && j < n; j++) {
                if(of[a][j] < lo[a]) lo[a] = of[a][j];
                if(of[a][j] > hi[a]) hi[a] = of[a][j];
            }
        if(first && t == G_NPP) { hi[1] = sm_invnorm((n - 0.5) / n); lo[1] = -hi[1]; }
        if(first && t == G_NORMAL && sums(gx, gf, n, &one) && one->sd > 0) {
            lo[1] = 0; hi[1] = 1 / (one->sd * sqrt(2 * DM_PI));
        }
        first = false;
    }
    double *to[2][2] = { { &gt_xmin, &gt_xmax }, { &gt_ymin, &gt_ymax } };
    if(lo[0] == hi[0] || lo[1] == hi[1]) return false;
    for(int a = 0; a < 2; a++) {
        if(lo[a] > hi[a]) continue;
        double d = hi[a] - lo[a];
        *to[a][0] = lo[a] - d / (a ? 3 : 6);
        *to[a][1] = hi[a] + d / (a ? 3 : 6);
    }
    return true;
}

static void plot_graph(graph_t const *g)
{
    int t = g->type;
    uint16_t c = popup_colours[g->colour];
    char const *why = NULL;
    int n = gather_g(g, &why);
    if(!n) return;
    if(graph_two(t)) {
        if(t == G_SCATTER || t == G_XYLINE) {
            if(t == G_XYLINE && gt_ln_begin(c, GT_NORMAL)) {       /* V200SMOOTH */
                for(int i = 0; i < n; i++) ln_to(gt_px(gx[i]), gt_py(gy[i]));
                ln_end();
            }
            else if(t == G_XYLINE)
                for(int i = 1; i < n; i++)
                    line(gcol(gx[i - 1]), grow(gy[i - 1]), gcol(gx[i]), grow(gy[i]), c);
            for(int i = 0; i < n && !work_stop(); i++) { work_done(i, n); mark(gcol(gx[i]), grow(gy[i]), g->mark, c); }
            return;
        }
        static int const kind[] = { REG_AXB, REG_MEDMED, REG_QUAD, REG_CUBIC, REG_QUART, REG_LOG,
            REG_EXPE, REG_EXPAB, REG_POWER, REG_SIN, REG_LOGISTIC };
        sm_reg_t r;
        int ty = kind[t - G_LINEAR];
        if(!fit(ty, n, gx, gy, gf, &r)) return;
        int last = 0;
        bool have = false, smooth = gt_ln_begin(c, GT_NORMAL);
        for(int col = PX0; col <= PX1 + 1; col++) {     /* (measured, a fit over the 11 curves: one sample a column) */
            double v = sm_eval(ty, &r, gt_col_x(col));
            if(!isfinite(v)) { have = false; if(smooth) ln_lift(); continue; }
            if(smooth) { ln_to(col, gt_py(v)); continue; }
            int y = grow(v);
            if(have) line(col - 1, last, col, y, c);
            else gpx(col, y, c);
            last = y;
            have = true;
        }
        if(smooth) ln_end();
        return;
    }
    if(t == G_PIE) { pie_cat = sheet_mode ? g->x : -1; pie(n); return; }
    if(!sums(gx, gf, n, &one)) return;
    if(t == G_BOX) {
        int a = gcol(one->min), q1 = gcol(one->q1), md = gcol(one->med), q3 = gcol(one->q3),
            b = gcol(one->max);
        line(a, BOX_ROW(60), a, BOX_ROW(78), OS_BLACK);
        line(b, BOX_ROW(60), b, BOX_ROW(78), OS_BLACK);
        line(a, BOX_ROW(69), q1, BOX_ROW(69), OS_BLACK);
        line(q3, BOX_ROW(69), b, BOX_ROW(69), OS_BLACK);
        box(q1, BOX_ROW(51), q3, BOX_ROW(87), c);
        line(md, BOX_ROW(51), md, BOX_ROW(87), OS_BLACK);
        return;
    }
    if(t == G_BAR) {        /* V110KEYS (measured): a bar a unit, 0.7 wide from 0.4 on; its number on row 174 whatever the window */
        for(int i = 0; i < n; i++) {
            box(gcol(i + 0.4), grow(gx[i]), gcol(i + 1.1), grow(0), c);
            char num[8];
            snprintf(num, sizeof num, "%d", i + 1);
            int w = os_text_width(OSF_MENU, num), x = (gcol(i + 0.4) + gcol(i + 1.1) + 1) / 2 - w / 2;
            if(x >= PX0 && x + w <= PX1 + 1) put_text(x, at_bottom(174), OSF_MENU, OS_BLACK, num);
        }
        return;
    }
    if(t == G_NPP) {
        work_span_t was = work_part(0, 3, 4);
        npp_points(n);
        work_whole(was);
        for(int i = 0; i < n && !work_stop(); i++) work_done(3 * n + i, 4 * n), mark(gcol(gx[i]), grow(gy[i]), g->mark, c);
        return;
    }
    if(t == G_NORMAL) {
        /* measured: the curve of the population's deviation, every column */
        if(!(one->sd > 0)) return;
        double peak = 1 / (one->sd * sqrt(2 * DM_PI));
        int last = 0;
        bool smooth = gt_ln_begin(c, GT_NORMAL);
        for(int col = PX0; col <= PX1; col++) {
            double u = (gt_col_x(col) - one->mean) / one->sd;
            if(smooth) { ln_to(col, gt_py(peak * exp(-u * u / 2))); continue; }
            int y = grow(peak * exp(-u * u / 2));
            if(col > PX0) line(col - 1, last, col, y, c);
            last = y;
        }
        if(smooth) ln_end();
        return;
    }
    /* Histogram and broken line: classes of hist_width from hist_start */
    static double cnt[64];
    double top;
    int nc = classes(n, cnt, &top);
    if(!(top > 0)) return;
    if(t == G_HIST) {
        for(int i = 0; i < nc; i++)
            if(cnt[i] > 0)
                box(gcol(hist_start + i * hist_width), grow(cnt[i]),
                    gcol(hist_start + (i + 1) * hist_width), grow(0), c);
    }
    else {
        int lx = 0, ly = 0;
        bool smooth = gt_ln_begin(c, GT_NORMAL);
        for(int i = 0; smooth && i <= nc; i++) ln_to(gt_px(hist_start + (i + 0.5) * hist_width), gt_py(i < nc ? cnt[i] : 0));
        if(smooth) ln_end();
        for(int i = 0; i <= nc && !smooth; i++) {
            int x = gcol(hist_start + (i + 0.5) * hist_width), y = grow(i < nc ? cnt[i] : 0);
            if(i) line(lx, ly, x, y, c);
            lx = x;
            ly = y;
        }
        for(int i = 0; i <= nc; i++)
        {
            int x = gcol(hist_start + (i + 0.5) * hist_width), y = grow(i < nc ? cnt[i] : 0);
            for(int u = -5; u <= 4; u++)
                for(int v = -5; v <= 4; v++) gpx(x + u, y + v, c);
        }
    }
}

static int graph_tabs(void)
{
    int t = graphs[drawn].type;
    if(t == G_PIE) return TB_PIE;
    return (t == G_SCATTER || t == G_XYLINE || t >= G_LINEAR) ? TB_GRAPH_MORE : TB_GRAPH;
}

static void st3_overlay(int ty);
static void sg_draw(void)
{
    int parts = 0, at = 0;              /* the loading bar's: a graph each, the regression as much again */
    for(int i = 0; i < 3; i++) parts += graphs[i].type != G_NONE;
    parts += out_kind == O_RGRAPH;
    for(int i = 0; i < 3; i++) if(graphs[i].type != G_NONE) {
        work_span_t was = work_part(at, at + 1, parts);
        plot_graph(&graphs[i]);
        work_whole(was);
        at++;
    }
    if(out_kind == O_RGRAPH) {
        if(ctype >= C_REG0) st3_overlay(ctype - C_REG0);
        if(st3_rg_extra >= 0) st3_overlay(st3_rg_extra);
    }
    if(sg_fn >= 0) {
        bool on = gt_fn[sg_fn].on;
        gt_fn[sg_fn].on = true;
        gt_curve_now(sg_fn, -1, gt_fn[sg_fn].style);
        gt_fn[sg_fn].on = on;
    }
    st3_stale = true;
}
/* V110KEYS: a test's graph (stattests.c), on the same plane in a window of its own: draw(false) under the grid,
   draw(true) over it; over: what a tool shows on it, without the tab bar; behind: under a popup */
static void (*tg_draw)(bool);
static void tg_under(void) { tg_draw(false); }
static void tg_curve(void) { tg_draw(true); }
static void tg_tabs(void) { stat_tabs_test(1); }
static bool tg_was_full;
static void tg_in(double const w[6], void (*draw)(bool), bool full)
{
    double *const to[6] = { &gt_xmin, &gt_xmax, &gt_xscl, &gt_ymin, &gt_ymax, &gt_yscl };
    tg_was_full = st3_full;
    st3_full = full;
    sg_in();
    tg_draw = draw;
    gt_data_draw = tg_curve;
    gt_data_under = tg_under;
    gt_no_y = true;
    gt_plain_axes = false;
    gt_tabs_draw = tg_tabs;
    for(int i = 0; i < 6; i++) *to[i] = w[i];      /* (measured: Graph&Table's own window, that stays) */
}
static void tg_out(void)
{
    gt_data_under = NULL;
    sg_out();
    st3_full = tg_was_full;
}
void stat_plane(double const w[6], void (*draw)(bool), void (*over)(void), bool full, bool behind)
{
    tg_in(w, draw, full || over);
    if(over) { gt_draw_bare(); over(); }
    else if(behind) gt_behind_graph();
    else gt_graph_screen();
    tg_out();
}
/* View Window over it: true once a value was entered */
bool stat_window(double const w[6], void (*draw)(bool))
{
    tg_in(w, draw, true);
    gt_vw_preset = false;
    popup_whole_frame = true;
    gt_hold_graph();
    gt_view_window(gt_behind_tool, false);
    popup_whole_frame = false;
    bool changed = gt_vw_preset;
    gt_vw_preset = false;
    tg_out();
    return changed;
}
int stat_col(double x) { return gcol(x); }
int stat_row(double y) { return grow(y); }
void stat_out_leave(void) { out_leave(); }

static void sg_tabs(void)
{
    if(out_kind != O_RGRAPH) { tabs(graph_tabs()); return; }
    /* "Results | Regression Graph", the second one chosen */
    stat_tabs_test(1);
    bar(212, at_bottom(195), 336, at_bottom(214), OS_WHITE);
    put_text(274 - os_text_width(OSF_MENU, "Regression Graph") / 2, at_bottom(195), OSF_MENU,
             OS_BLACK, "Regression Graph");
}

/* the graph (behind: under a popup; bare: under a tool, no tab bar and no marks) */
static void sg_screen(void (*how)(void))
{
    drawn = 0;
    while(drawn < 2 && graphs[drawn].type == G_NONE) drawn++;
    if(sg_plane()) { sg_in(); how(); sg_out(); return; }
    blank();
    anim_view();                /* V200ANIMALL */
    status_bar();
    plot_graph(&graphs[drawn]);
    if(!st3_full && !work_halted()) tabs(graph_tabs());
}
static void draw_graph(void) { sg_screen(gt_behind_graph); }

static void draw_out(void)
{
    if(out_kind == O_GRAPH || out_kind == O_RGRAPH) sg_screen(gt_graph_screen);
    else if(out_kind == O_TGRAPH) st_graph_draw();
    else if((out_kind == O_TEST || out_kind == O_INTERVAL) && st_view == SV_TABLE) st_table_draw();
    else draw_text_results();
}
/* V200STOP: AC while a graph's points or its curve are worked out: as Distribution's, Break over it, then the form (false) */
static bool show_out(void)
{
    if(work_left()) { out_leave(); return false; }      /* (Trace, stopped) */
    work_begin();
    work_meter(METER_LEFT);
    draw_out();
    int how = work_end();
    if(!how) return true;
    work_break(how, NULL);
    out_leave();
    return false;
}

/* A greyed number badge: the rim stays, the disc inside it is every other
   pixel; on the selected row the same in reverse */
static int hist_sel;
static bool hist_again;         /* V110KEYS (measured): Histogram Setting drawn again: the lit row shorter, the greys' other phase */
static void grey_badge(int x, int y, int k, bool sel)
{
    static bool on[22][24];
    pop_bar(x, y, x + 23, y + 21, OS_WHITE);
    popup_badge(x, y, k, false);
    for(int r = 0; r < 22; r++)
        for(int i = 0; i < 24; i++)
            on[r][i] = gint_vram[DWIDTH * (OS_Y + y + r) + OS_X + x + i] == OS_BLACK;
    int lo[22], hi[22];         /* the disc's span on each row */
    for(int r = 0; r < 22; r++) {
        lo[r] = 24;
        hi[r] = -1;
        for(int i = 0; i < 24; i++)
            if(on[r][i]) { if(i < lo[r]) lo[r] = i; hi[r] = i; }
    }
    for(int r = 0; r < 22; r++)
        for(int i = 0; i < 24; i++) {
            bool v = on[r][i];
            if(v) {
                bool rim = i == lo[r] || i == hi[r] || r == 0 || r == 21
                    || i < lo[r - 1] || i > hi[r - 1] || i < lo[r + 1] || i > hi[r + 1];
                bool half = !((x + i + y + r + (k == 2 && !(hist_again && hist_sel == 1)) + hist_again) & 1);      /* measured */
                v = sel ? !rim && half : rim || half;
            }
            else v = sel;
            pop_px(x + i, y + r, v ? OS_BLACK : OS_WHITE);
        }
}

/* "Histogram Setting": Start, Width and Execute. True on Execute. */
static void hist_draw(void)
{
    int sel = hist_sel;
    draw_form();
    popup_dim();
    popup_frame(35, 135);
    pop_text(43, 49, OSF_MENU, OS_BLACK, "Histogram Setting");
    if(sel != 0) popup_row(64, false, true, false);
    popup_scrolls = hist_again;
    for(int i = 0; i < 3; i++) {
        int y = 89 + 25 * i;
        bool s = (i == sel && i < 2);
        popup_row(y, s, i < 2 && (i + 1 != sel || sel == 2), false);
        /* while a value is selected the number keys type, and the badges are greyed */
        if(sel < 2) grey_badge(40, y - 2, i, s);
        else popup_badge(40, y - 2, i, false);
        if(i < 2) {
            pop_text(67 + popup_num_dx(), y, OSF_MENU, s ? OS_WHITE : OS_BLACK, i ? "Width" : "Start");
            char t[24];
            fit_text(i ? hist_width : hist_start, 8, t, sizeof t);
            int w = os_text_width(OSF_MENU, t);
            pop_text(336 - w, y, OSF_MENU, s ? OS_WHITE : OS_BLACK, t);
            pop_bar(337 - w, y + 18, 334, y + 18, s ? OS_WHITE : OS_BLACK);
        }
        else
            dsubimage(OS_X + 257, OS_Y + 136, &img_dist_execute, 0, sel == 2 ? 24 : 0, 92,
                      23, DIMAGE_NONE);
    }
    popup_scrolls = false;
    if(hist_again && sel < 2) {     /* (measured: a pixel less of the lit row, and of the form's behind the box) */
        pop_px(346, 85 + 25 * sel, OS_WHITE);
        if(sel) pop_bar(347, 111, 347, 134, OS_WHITE), pop_px(346, 135, OS_WHITE);
        for(int y = 25; y < 48; y += 2) pop_px(378, y, OS_WHITE);
    }
}

static void sf_num(cursor_t *c, double v);
static bool hist_setting(void)
{
    int n = 0;
    char const *why = NULL;
    graph_t const *g = &graphs[0];
    for(int i = 0; i < 3; i++)
        if(graphs[i].type == G_HIST || graphs[i].type == G_BROKEN) { g = &graphs[i]; break; }
    n = gather(g->x, -1, g->f, gx, NULL, gf, &why);
    if(!n) { popup_message(why, NULL, draw_form); return false; }
    double lo = gx[0], hi = gx[0];
    for(int i = 1; i < n; i++) { if(gx[i] < lo) lo = gx[i]; if(gx[i] > hi) hi = gx[i]; }
    hist_start = lo;
    hist_width = hi > lo ? floor((hi - lo) / 9 * 1000 + 0.5) / 1000 : 1;
    hist_sel = 0;
    hist_again = false;
    while(1) {
        hist_draw();
        dupdate();
        int k = key_wait(), sel = hist_sel;
        if(k == K_BACK || k == K_AC) return false;
        if(k == K_HOME) { go_home = true; return false; }
        if((k == K_NEXTTAB && !sheet_mode) || ((k == K_OK || k == K_EXE || k == K_3) && sel == 2)) break;   /* V101SHEET2: not NEXTTAB there (measured) */
        if(k != K_NEXTTAB) hist_again = true;       /* (nothing drawn again for a key that does nothing) */
        if(k == K_UP) hist_sel = (sel + 2) % 3;
        if(k == K_DOWN) hist_sel = (sel + 1) % 3;
        if(sel == 2 && (k == K_1 || k == K_2)) hist_sel = k == K_2;
        if(sel == 2 || !(k == K_OK || k == K_EXE || types_something(k))) continue;
        /* V110KEYS (measured): OK opens on the value, the cursor before it; EXE goes on to the next row */
        double *v = sel == 0 ? &hist_start : &hist_width;
        expr_t *e = m2_new(NULL, 0, false);
        cursor_t c = { e, 0 };
        bool typed = types_something(k);
        if(!typed) sf_num(&c, *v);
        if(popup_input(sel ? "Width:" : "Start:", e, hist_draw, typed ? k : -2) && !m2_empty(e)) {
            char ascii[160];
            double r;
            m2_to_ascii(e, ascii, sizeof ascii);
            if(ev_value(ascii, &r) && (sel == 0 || r > 0)) { *v = r; hist_sel++; }
        }
        m2_free(e);
    }
    if(!(hist_width > 0) || (hi - hist_start) / hist_width > 62) return false;
    /* CG100+: a grouped table with unequal classes (its frequencies, its middles or ends not evenly apart) would get bars of
       one width, as high as the frequencies: said, with where the frequency densities are. Values one by one are not such a table */
    if(board_gcse() && !sheet_mode && g->f >= 0 && g->type == G_HIST && n > 2) {
        bool up = true, even = true, grouped = false;
        for(int i = 1; i < n; i++) {
            up &= gx[i] > gx[i - 1];
            even &= fabs(gx[i] - gx[i - 1] - (gx[1] - gx[0])) < 1e-9 * (fabs(hi) + 1);
        }
        for(int i = 0; i < n; i++) grouped |= gf[i] > 1;
        if(up && !even && grouped) popup_message("Unequal class widths?", "Then use GCSE Maths > Histogram", draw_form);
    }
    return true;
}

static int out_from = SC_SETUP;         /* V110KEYS (measured): the form a graph was drawn from, where BACK goes */
static void out_leave(void) { screen = out_from; if(screen == SC_SETUP && gsel >= 0) rtop = 0; }
static bool rows_ok(void);
static void execute(void)
{
    char const *why = NULL;
    if(screen != SC_SUB && !rows_ok()) return;
    otop = 0;
    st3_reset();
    if(screen == SC_SUB || stype == ST_GRAPH) {
        bool any = false, hist = false;
        for(int i = 0; i < 3; i++) {
            if(graphs[i].type != G_NONE) any = true;
            if(graphs[i].type == G_HIST || graphs[i].type == G_BROKEN) hist = true;
        }
        if(!any) { popup_message("No item is selected", NULL, draw_form); return; }
        /* V110KEYS (measured): a pie and a bar graph only by themselves, a graph of two lists never with one of a single list */
        int one_list = 0, two_lists = 0, alone = 0;
        for(int i = 0; i < 3; i++) {
            int t = graphs[i].type;
            if(t == G_NONE) continue;
            if(graph_two(t)) two_lists++; else one_list++;
            alone += t == G_PIE || t == G_BAR;
        }
        if((one_list && two_lists) || (alone && one_list > 1)) { popup_message("Condition ERROR", NULL, draw_form); return; }
        for(int i = 0; i < 3; i++) {
            graph_t const *g = &graphs[i];
            if(g->type == G_NONE) continue;
            if(!gather_g(g, &why)) {
                popup_message(why, NULL, draw_form);
                return;
            }
        }
        if(hist && !hist_setting()) return;
        work_begin();
        work_meter(METER_LEFT);
        bool fits = sg_auto();
        int how = work_end();
        if(how) { work_break(how, draw_form); return; }
        if(!fits) { popup_message("Range ERROR", NULL, draw_form); return; }
        out_kind = O_GRAPH;
    }
    else {
        work_begin();                   /* V200STOP */
        work_meter(METER_LEFT);
        if(stype == ST_CALC) { why = calculate(); out_kind = O_CALC; }
        else {
            bool binom = stype == ST_TEST && st_test == SK_BINOM;
            why = st_run(stype == ST_INTERVAL);      /* (clears for the binomial too) */
            if(binom) why = binom_run();
            out_kind = stype == ST_TEST ? O_TEST : O_INTERVAL;
        }
        if(work_end()) why = "Break";
        if(why) { popup_message(why, NULL, draw_form); return; }
    }
    memory_mark(MEM_STAT | MEM_YSTAT);      /* V1APPS2: Main Memory's STAT and Y=DATA */
    out_from = screen == SC_SUB ? SC_SUB : SC_SETUP;
    screen = SC_OUT;
}

/* The Results tab beside a graph: the calculation the graph stands for */
static void graph_results(int c)
{
    graph_t const *g = &graphs[drawn];
    c2x = g->x;
    c2y = g->y;
    c2f = g->f;
    int old = ctype;
    ctype = c;
    work_begin();
    work_meter(METER_LEFT);
    char const *why = calculate();
    if(work_end()) why = "Break";
    if(why) { ctype = old; popup_message(why, NULL, draw_graph); return; }
    otop = 0;
    out_kind = O_GRESULT;
}

static int graph_calc_type(void)
{
    static int const reg_of[] = { REG_AXB, REG_MEDMED, REG_QUAD, REG_CUBIC, REG_QUART, REG_LOG,
        REG_EXPE, REG_EXPAB, REG_POWER, REG_SIN, REG_LOGISTIC };
    int t = graphs[drawn].type;
    return t >= G_LINEAR ? C_REG0 + reg_of[t - G_LINEAR] : C_2VAR;
}

/* "... > Calculate Summary Stats": the OS's three small dots stand for Tools
   (popup_list has no such title, so it is drawn with the rows) */
static void summary_title(int i, int y, bool sel)
{
    (void)i; (void)y; (void)sel;
    for(int k = 0; k < 3; k++) pop_bar(70 + 4 * k, 53, 71 + 4 * k, 54, OS_BLACK);
    static uint32_t const gt[10] = { 0xc0000000, 0xe0000000, 0x70000000, 0x38000000,
        0x1c000000, 0x1c000000, 0x38000000, 0x70000000, 0xe0000000, 0xc0000000 };
    pop_bits(88, 49, gt, 10, 6, OS_BLACK);
    pop_text(101, 45, OSF_MENU, OS_BLACK, "Calculate Summary Stats");
}

/* V110KEYS (measured): Save Residuals in List: the list asked, then each y less the fitted curve's */
static void save_residuals(void)
{
    int l = 0;
    char const *why = NULL;
    if(!gt_store_ask("Save Residuals in List", &l, draw_text_results)) return;
    bool nofreq = ctype == C_REG0 + REG_SIN || ctype == C_REG0 + REG_LOGISTIC;
    int n = gather(c2x, c2y, nofreq ? -1 : c2f, gx, gy, gf, &why);
    if(!n) return;
    for(int i = 0; i < n; i++) gy[i] -= sm_eval(ctype - C_REG0, &reg, gx[i]);
    if(!vars_list_store(l - 1, gy, n)) popup_message("Memory ERROR", NULL, draw_text_results);
}

static void result_tools(void)
{
    static char const *const t[3] = { "Calculate Summary Stats", "Save Function",
        "Save Residuals in List" };
    while(1) {
        int r = labels_menu("Tools", t, ctype >= C_REG0 ? 3 : 1, 1u, draw_text_results);
        if(r == 1) { st3_save_function(); return; }     /* ST3 */
        if(r == 2) { save_residuals(); return; }
        if(r != 0) return;
        popitem_t it[13];
        for(int i = 0; i < 13; i++) {
            it[i].label = calc_list[i + 1];
            it[i].value = NULL;
            it[i].flags = POP_CHECK_ANY | (i + 1 == ctype ? POP_CHECK : 0);
        }
        popup_art = summary_title;
        int q = menu("", it, 13, 0, draw_text_results);
        popup_art = NULL;
        if(q >= 0) { graph_results(q + 1); return; }
    }
}

static bool sg_tool(int item);
static void graph_tools(void)
{
    int ty = graphs[drawn].type;
    static char const *const a[6] = { "Draw Function", "Trace", "Zoom", "View Window", "Sketch",
        "Graph Solve" };
    static char const *const p[4] = { "%/Data", "Save % in List", "Trace", "Sketch" };
    bool pie_graph = ty == G_PIE;
    bool fn = ty == G_SCATTER || ty == G_XYLINE || ty >= G_LINEAR;
    int first = fn || pie_graph ? 0 : 1;        /* where the menu starts in a[] */
    int at = 0;
    while(!go_home) {
        menu_at = at;
        int r;
        if(pie_graph) r = labels_menu("Tools", p, 4, 1u << 3, draw_graph);
        else r = labels_menu("Tools", a + first, fn ? 6 : 4,
                             fn ? (1u << 2) | (1u << 4) | (1u << 5) : (1u << 1) | (1u << 3),
                             draw_graph);
        if(r < 0) { st3_full = !pie_graph; return; }      /* (measured: BACK takes the tab bar off as a tool does) */
        at = r;
        if(pie_graph || !sg_plane()) return;
        if(sg_tool(r + first)) return;
    }
}

static void out_tools(void)
{
    if(out_kind == O_GRESULT) { result_tools(); return; }
    if(out_kind == O_RGRAPH) { st3_rgraph_tools(); return; }
    if(out_kind == O_CALC) {
        static char const *const t[2] = { "Save Function", "Save Residuals in List" };
        if(os_extras) {     /* CG100+ (STW1): Comment after Casio's rows */
            static char const *const tc[3] = { "Save Function", "Save Residuals in List", "Comment" };
            int f = ctype >= C_REG0 ? 0 : 2, r = labels_menu("Tools", tc + f, 3 - f, 0, draw_text_results);
            if(r >= 0 && r + f == 0) st3_save_function();
            if(r + f == 1) save_residuals();
            if(r >= 0 && r + f == 2)
                sn_comment(ctype, ctype == C_1VAR ? c1x : c2x, c2y, ctype == C_1VAR ? c1f : c2f, draw_text_results);
            return;
        }
        int q = ctype >= C_REG0 ? labels_menu("Tools", t, 2, 0, draw_text_results) : -1;
        if(q == 0) st3_save_function();   /* ST3 */
        if(q == 1) save_residuals();
        return;
    }
    if(out_kind == O_TEST || out_kind == O_INTERVAL) { st_result_tools(); return; }
    graph_tools();
}

//--- Settings -------------------------------------------------------------------------

/* V110KEYS (measured): the values every app shares (settings.c); Statistics had its own, that no other app saw and
   that Display, Coord, Label ... of another app did not reach */
static void stat_settings(void (*behind)(void))
{
    set_v[SI_LISTFILE] = vars_list_file;
    uint8_t was[sizeof set_v];
    int angle = ev_angle;
    memcpy(was, set_v, sizeof was);
    settings_app(SA_STAT, behind);
    /* V110KEYS (measured): over a result, Setup again once a setting is changed; the graph loses its tab bar */
    if(screen == SC_OUT && !os_extras && (angle != ev_angle || memcmp(was, set_v, sizeof was))) out_leave();
    st3_full = true;
    sm_ondata = set_v[SI_Q1Q3] == 1;
    if(set_v[SI_LISTFILE] != vars_list_file) { vars_list_file = set_v[SI_LISTFILE]; lrow = ltop = 1; }
}

//--- What stattests.c uses --------------------------------------------------------

int stat_pick(char const *title, char const *const *items, int n, int cur, unsigned sub, int sel,
              bool small)
{
    pick_style = small ? 2 : 1;
    return pick(title, items, n, cur, sub, sel, draw_form);
}

bool stat_list_no(int *l, char const *title, void (*behind)(void))
{
    lno_title = title;
    lno_behind = behind;
    bool ok = list_no(l, -1);
    lno_title = NULL;
    lno_behind = NULL;
    return ok;
}

void stat_pick_list(char const *title, int *l, bool one) { pick_list(title, l, one); }
void stat_colour_popup(int *colour) { colour_popup(colour); }
void stat_list_name(int l, char *out, int size) { list_name(l, out, size); }
void stat_fit_text(double v, int n, char *out, int size) { fit_text(v, n, out, size); }

void stat_results_clear(char const *title)
{
    nrl = 0;
    otop = 0;
    out_title = title;
}

void stat_line(char const *name, char sign, char const *val)
{
    if(!room()) return;
    snprintf(rl[nrl].name, sizeof rl[nrl].name, "%s", name);
    snprintf(rl[nrl].val, sizeof rl[nrl].val, "%s", val);
    rl[nrl].sign = sign;
    rl[nrl].isnum = false;
    nrl++;
}

void stat_note_value(double v)
{
    if(nrl) { rl[nrl - 1].isnum = true; rl[nrl - 1].num = v; }
}

int stat_line_count(void) { return nrl; }

bool stat_line_value(int i, double *v)
{
    if(i < 0 || i >= nrl || !rl[i].isnum) return false;
    *v = rl[i].num;
    return true;
}

int stat_gather(int xl, int yl, int fl, double **x, double **y, double **f, char const **why)
{
    *x = gx;
    *y = gy;
    *f = gf;
    return gather(xl, yl, fl, gx, gy, gf, why);
}

void stat_draw_results(void) { draw_text_results(); }

void stat_draw_blank(void)
{
    blank();
    status_bar();
}

/* "Results | Graph" with Graph lit: the strip's "Setup | Graph" with the first
   name written over */
void stat_tabs_test(int kind)
{
    if(!kind) { tabs(TB_RESULTS); return; }
    tabs(TB_PIE);
    bar(48, at_bottom(195), 168, at_bottom(214), OS_BLACK);
    put_text(108 - os_text_width(OSF_MENU, "Results") / 2, at_bottom(195), OSF_MENU, OS_WHITE,
             "Results");
}

void stat_tabs_table(bool graph) { tabs(graph ? TB_TEST_RESULTS : TB_RESULTS); }

/* 11 x 10 (measured) */
void stat_arrow(int x, int y, bool left)
{
    static uint16_t const art[10] = { 0x030, 0x038, 0x01c, 0x00e, 0x7ff, 0x7ff, 0x00e, 0x01c,
        0x038, 0x030 };
    for(int j = 0; j < 10; j++)
        for(int i = 0; i < 11; i++)
            if((art[j] >> (10 - i)) & 1) px(x + (left ? 10 - i : i), y + j, BLUE);
}

//--- Keys ------------------------------------------------------------------------------

static void to_setup(void)
{
    screen = SC_SETUP;
    row = rtop = 0;
}

/* SHIFT and ALPHA before the first key of an entry: keypad_type keeps the
   state; another key that types nothing uses it up */
static bool modifier(int k)
{
    if(keypad_types_none(k)) { keypad_mod_clear(); return true; }       /* V110AUDITUI: SHIFT 0, nothing to paste: the cell stays (cgemu) */
    if(k != K_SHIFT && k != K_ALPHA && (!keypad_mod() || types_something(k))) return false;
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    keypad_type(&c, k);
    m2_free(e);
    return k == K_SHIFT || k == K_ALPHA;
}

static void key_list(int k)
{
    if(k == K_UNDO || k == K_REDO) { undo_grid(&lists_undo, k); return; }      /* V110DAILY */
    if(modifier(k)) return;
    int n = vars_list_len(lcol);
    if(k == K_UP) {
        if(lrow > -1) lrow--;
        else lrow = n + 1 <= LROWS ? n + 1 : LROWS;
    }
    if(k == K_DOWN) {
        if(lrow < 0) lrow++;
        else if(lrow == 0) lrow = 1;
        else if(lrow <= n && lrow < LROWS) lrow++;
        else lrow = -1;
    }
    if(k == K_LEFT && lcol > 0) lcol--;
    if(k == K_RIGHT && lcol < NLIST - 1) lcol++;
    n = vars_list_len(lcol);
    if((k == K_LEFT || k == K_RIGHT) && lrow > n + 1) lrow = n + 1;
    if(k == K_PGUP && lrow > 1) lrow = lrow > 4 ? lrow - 4 : 1;
    if(k == K_PGDOWN && lrow >= 1) lrow = lrow + 4 <= n + 1 ? lrow + 4 : n + 1;
    if(lrow > LROWS) lrow = LROWS;
    if(lrow >= 1) page_on(k, lrow - 1, n + 1 < LROWS ? n + 1 : LROWS);     /* V200HOLD */
    if(k == K_NEXTTAB) to_setup();
    if(k == K_TOOLS) list_tools();
    if(k == K_VARIABLE) {
        if(lrow) enter_cell(FIRST_VARIABLE);
        else enter_sub(k);
    }
    if(k == K_CATALOG) { if(lrow) enter_cell(FIRST_CATALOG); else enter_sub(k); }
    if(k == K_DEL) list_delete_value();
    if(k == K_AC) delete_all_lists();
    /* V1APPS2 (measured, OS 02.20 in cgemu): OK or EXE on a cell, the SUB row or a
       list's name, with nothing typed, goes to the Setup tab, as NEXTTAB does (the
       OS's "Select Type" popup there opens by itself only on a calculator where no
       type was ever chosen; CG100+ starts with Calculate Summary Statistics, as
       after a first use). A value is changed by typing over it. */
    if(k == K_EXE || k == K_OK) to_setup();
    else if(types_something(k)) {
        if(lrow == 0) enter_sub(k);
        else enter_cell(k);
    }
    while(list_tools_next && !go_home) { list_tools_next = false; list_tools(); }      /* (Tools > Edit types too) */
}

/* CRITDATAFIX: TOOLS > Input Descriptions: the rows of this form, as Distribution's */
static char const *desc_of(int f)
{
    switch(f) {
    case F_CTYPE: return "1-Variable: one list. 2-Variable and the regressions: x and y";
    case F_XL1: return "1Var XList: the list with the values";
    case F_FR1: return "1Var Freq: 1, or the list that says how many times each value comes";
    case F_XL2: return "2Var XList: the list with the x values";
    case F_YL2: return "2Var YList: the list with the y values";
    case F_FR2: return "2Var Freq: 1, or the list that says how many times each pair comes";
    case F_MU: return "H1: < decreased, > increased, \x11 changed (the question's word)";
    case F_BP: return "p: the proportion before, in H\xe5\xd0, from 0 to 1";
    case F_BX: return "x: how many in the sample have it";
    case F_BN: return "n: how many are in the sample";
    case F_LEVEL: return "Level: the significance level, 0.05 for 5%";
    }
    return f >= ST_FIELD ? st_describe(f) : NULL;
}
static char (*desc_t)[48];
static char const *desc_line(int i) { return desc_t[i]; }
static void descriptions(void)
{
    int kind[20], nk = form_lines(kind), n = 0;
    if(!(desc_t = malloc(4 * 20 * sizeof *desc_t))) return;
    for(int i = 0; i < nk; i++) {
        char const *d = desc_of(kind[i]);
        if(!d) continue;
        if(n) desc_t[n++][0] = 0;
        for(int l = 0; l < 3 && *d; l++) {
            /* as many words as go into the panel */
            int best = 0;
            for(int k = 1; k < (int)sizeof *desc_t; k++) {
                if(d[k] && d[k] != ' ') continue;
                memcpy(desc_t[n], d, k);
                desc_t[n][k] = 0;
                if(best && os_text_width(OSF_MENU, desc_t[n]) > 298) break;
                best = k;
                if(!d[k]) break;
            }
            desc_t[n++][best] = 0;
            d += best + (d[best] == ' ');
        }
    }
    if(popup_lines(desc_line, n, 0, draw_form) == K_HOME) go_home = true;
    free(desc_t);
}
/* what a test's own rows (+ on: Level, and the binomial test's) can't be, said by the row's name; its row is lit. True: all right */
static bool rows_ok(void)
{
    char const *why = NULL;
    char t[48];
    int f = 0, kind[20];
    if(!os_extras || stype != ST_TEST) return true;
    if(st_test == SK_BINOM) {
        if(!(bin_p >= 0 && bin_p <= 1)) f = F_BP, why = "p: from 0 to 1";
        else if(bin_n != floor(bin_n) || bin_n < 1 || bin_n > BINOM_MAXN) { f = F_BN; snprintf(t, sizeof t, "n: a whole number, 1 to %d", BINOM_MAXN); why = t; }
        else if(bin_x != floor(bin_x) || bin_x < 0 || bin_x > bin_n) f = F_BX, why = "x: a whole number from 0 to n";
    }
    if(!why && !(tlevel > 0 && tlevel < 1)) f = F_LEVEL, why = "Level: under 1, 0.05 for 5%";
    if(!why) return true;
    for(int i = 0, n = form_lines(kind); i < n; i++) if(kind[i] == f) row = i + 1;
    popup_message("Range ERROR", why, draw_form);
    return false;
}

static void key_form(int k)
{
    if(modifier(k)) return;
    int kind[20], n = form_lines(kind) + 1;     /* with the title */
    if(k == K_BACK) {
        if(screen == SC_SUB) { screen = SC_SETUP; row = gsel + 1; }
        else screen = SC_LIST;
        return;
    }
    if(k == K_PREVTAB) { screen = SC_LIST; return; }
    if(k == K_NEXTTAB) { execute(); return; }
    if(k == K_UP) row = list_step(k, row, n);
    if(k == K_DOWN) row = list_step(k, row, n);
    if(k == K_PGUP) row = row > 5 ? row - 5 : 0;
    if(k == K_PGDOWN) row = row + 5 < n ? row + 5 : n - 1;
    page_on(k, row, n);         /* V200HOLD */
    if(k == K_TOOLS) {
        if(!os_extras || sheet_mode || screen == SC_SUB || stype == ST_GRAPH || stype == ST_INTERVAL) return;    /* V110KEYS (measured): the OS has none here */
        /* CG100+ (STW1): Which Test?; (UX6) Binomial Test: CG100+'s own test, here so it is not
           only row 6 of Casio's list, under ANOVA (Casio's rows keep their numbers) */
        static char const *const t[3] = { "Input Descriptions", "Which Test?", "Binomial Test" };
        if(os_extras && stype == ST_CALC) {
            /* HOMES4: Linearise a Model (x_eqx.c) */
            static char const *const tc[2] = { "Input Descriptions", "Linearise a Model" };
            off = solve_off() ? 2u : 0;
            int r = labels_menu("Tools", tc, 2, 0, draw_form);
            if(r == 0) descriptions();
            if(r == 1 && xq_linmodel(draw_form)) go_home = true;
            return;
        }
        int r = labels_menu("Tools", t, os_extras && stype == ST_TEST ? 3 : 1, 0, draw_form);
        if(r == 0) descriptions();
        if(r == 1) sn_which_test(draw_form);
        if(r == 2) { st_test = SK_BINOM; row = 2; rtop = 0; }
        return;
    }
    bool go = (k == K_OK || k == K_EXE || k == K_RIGHT);
    if(row == 0) {
        if(!go) return;
        if(screen == SC_SUB) {
            int r = pick(gsel == 0 ? "Graph1:" : gsel == 1 ? "Graph2:" : "Graph3:", graph_long,
                         G_COUNT, graphs[gsel].type, 0, 0, draw_form);
            if(r >= 0) graphs[gsel].type = r;
        }
        else select_type();
        return;
    }
    int f = kind[row - 1];
    if(form_value(f)) {
        if(go || types_something(k) || ((cg_form() || os_extras) && field_starts(k))) {
            int move = edit_value(f, go ? -1 : k);
            if(move > 0 && row < n - 1) row++;
            if(move < 0 && row > 0) row--;
            if(tools_next) { tools_next = false; if(!go_home) key_form(K_TOOLS); }
        }
        return;
    }
    if(!go) {
        /* V101SHEET2 (measured): a key on a range's line types a new range */
        graph_t *g = &graphs[gsel];
        int *rf = f == F_XL1 ? &c1x : f == F_XL2 ? &c2x : f == F_YL2 ? &c2y : f == F_GX || f == F_PDATA ? &g->x
                : f == F_GY || f == F_PDATA2 ? &g->y : NULL;
        if(sheet_mode && rf && types_something(k)) ask_range(rf, k);
        return;
    }
    if(f >= ST_FIELD) {
        if(f == ST_FIELD + '=') st_choose(stype == ST_INTERVAL);
        else st_open(f, stype == ST_INTERVAL);
        return;
    }
    graph_t *g = &graphs[gsel];
    switch(f) {
    case F_CTYPE: {
        int r = pick("Select Type of Statistics:", calc_list, C_COUNT, ctype, 0, 0, draw_form);
        if(r >= 0) ctype = r;
        break;
    }
    case F_G1: case F_G2: case F_G3:
        gsel = f - F_G1;
        screen = SC_SUB;
        row = rtop = 0;
        break;
    case F_TTYPE: st_choose(false); break;
    case F_MU: {
        static char tb[3][40];      /* UX6: "p>0.7", with the form's p; named by the question's word */
        static char const *const said[3] = { "changed", "decreased", "increased" };
        char pv[24];
        fit_text(bin_p, 10, pv, sizeof pv);
        for(int i = 0; i < 3; i++) snprintf(tb[i], sizeof tb[i], "%s (p%s%s)", said[i], i == 0 ? "\x11" : i == 1 ? "<" : ">", pv);
        char const *const tp[3] = { tb[0], tb[1], tb[2] };
        int r = pick("H1:", tp, 3, tdata_tail, 0, tdata_tail, draw_form);
        if(r >= 0) tdata_tail = r;
        break;
    }
    case F_XL1: pick_list("1Var XList:", &c1x, false); break;
    case F_FR1: pick_list("1Var Freq:", &c1f, true); break;
    case F_XL2: pick_list("2Var XList:", &c2x, false); break;
    case F_YL2: pick_list("2Var YList:", &c2y, false); break;
    case F_FR2: pick_list("2Var Freq:", &c2f, true); break;
    case F_GX: pick_list("XList:", &g->x, false); break;
    case F_GY: pick_list("YList:", &g->y, false); break;
    case F_GF: pick_list("Frequency:", &g->f, true); break;
    case F_MARK: {
        static char const *const t[3] = { "Square", "Cross", "Plus" };
        int r = pick("Mark Type:", t, 3, g->mark, 0, g->mark, draw_form);
        if(r >= 0) g->mark = r;
        break;
    }
    case F_GCOL: case F_AREA: case F_A1: colour_popup(&g->colour); break;
    case F_PDATA: case F_D1: pick_list(f == F_D1 ? "Data1:" : "Data:", &g->x, false); break;
    case F_PDATA2: pick_list("Data:", &g->y, false); break;
    case F_EXEC: if(k != K_RIGHT) execute(); break;
    }
}

static void key_out(int k)
{
    if(out_kind == O_TGRAPH) {
        if(!st_graph_key(k)) out_kind = O_TEST;
        return;
    }
    if(out_kind == O_TEST && k == K_NEXTTAB && st_has_graph()) {
        st_graph_open();
        out_kind = O_TGRAPH;
        return;
    }
    if((out_kind == O_TEST || out_kind == O_INTERVAL) && st_view == SV_TABLE
       && (k == K_UP || k == K_DOWN || k == K_LEFT || k == K_RIGHT)) {
        st_table_key(k);
        return;
    }
    /* (measured: BACK leaves this tab as it is) */
    if(out_kind == O_RGRAPH) { st3_rgraph_key(k); return; }
    if(out_kind == O_GRESULT && k == K_NEXTTAB) { st3_open_rgraph(); return; }
    if(out_kind == O_GRESULT && (k == K_PREVTAB || k == K_NEXTTAB)) {
        out_kind = O_GRAPH;
        st3_reset();
        return;
    }
    if(out_kind == O_GRESULT && k == K_BACK) return;
    /* V101SHEET2 (measured): the Spreadsheet's box plot, histogram and broken line have a
       Results tab, their data's 1-Variable */
    if(out_kind == O_G1RESULT && (k == K_PREVTAB || k == K_BACK)) { out_kind = O_GRAPH; st3_reset(); return; }
    if(out_kind == O_G1RESULT && (k == K_TOOLS || k == K_NEXTTAB)) return;
    /* (V110KEYS, measured: Statistics' too, and OK, as NEXTTAB) */
    bool on = k == K_NEXTTAB || k == K_EXE || (k == K_OK && !sheet_mode);
    if(out_kind == O_GRAPH && on && graph_tabs() == TB_GRAPH && sg_plane()) {
        int x = c1x, f = c1f, old = ctype;
        c1x = graphs[drawn].x;
        c1f = graphs[drawn].f;
        ctype = C_1VAR;
        char const *why = calculate();
        c1x = x; c1f = f;
        if(why) { ctype = old; popup_message(why, NULL, draw_graph); return; }
        otop = 0;
        out_kind = O_G1RESULT;
        return;
    }
    if(out_kind == O_GRAPH && on && graph_tabs() == TB_GRAPH_MORE) {
        graph_results(graph_calc_type());
        st3_pick_calc();        /* ST3: "Select Type of Statistics" over it (measured) */
        return;
    }
    if(k == K_BACK || k == K_PREVTAB) { out_leave(); return; }
    if(k == K_TOOLS) { out_tools(); return; }
    if(out_kind == O_GRAPH) { st3_graph_key(k); return; }
    if(k == K_UP && !otop && out_kind == O_TEST && st_text_up()) return;
    if(k == K_UP && otop > 0) otop--;
    if(k == K_DOWN && otop + 6 < nrl) otop++;
    if(k == K_PGUP) otop = otop > 6 ? otop - 6 : 0;
    if(k == K_PGDOWN) otop = otop + 12 < nrl ? otop + 6 : nrl > 6 ? nrl - 6 : 0;
    page_on(k, otop, nrl - 5);  /* V200HOLD */
}

static void stat_pack(void), stat_unpack(void);     /* SAVE1: at the end of this file */

static bool stat_inited;
static void live_unpack(void);          /* EACT3 */

/* V110SEARCH: where HOME's search opens Statistics: a calculation (its list editor, the calculation set for
   Setup) or a test's form (which -1: the test it had) */
static int preset_st = -1, preset_which;
void stat_preset(int st, int which) { preset_st = st; preset_which = which; }
/* V110DAILY: the results' values for SHIFT 0's Clipboard list (calc.c clip_offer_rows) */
static bool stat_clip_row(int i, popitem_t *it, expr_t *out)
{
    if(i < 0 || i >= nrl || !rl[i].sign || !rl[i].isnum) return false;
    it->label = rl[i].name;
    it->value = rl[i].val;
    it->flags = 0;
    if(out) ev_show(ev_real(rl[i].num), 2, out);
    return true;
}
static void stat_offer(void)
{
    if(screen != SC_OUT || out_kind == O_GRAPH || out_kind == O_RGRAPH || out_kind == O_TGRAPH
       || ((out_kind == O_TEST || out_kind == O_INTERVAL) && st_view == SV_TABLE)) return;
    clip_offer_rows(nrl, otop, stat_clip_row);
}

os_next_t stat_run(void)
{
    if(!stat_inited || vars_app_stale(VA_APP_STAT)) {       /* EACT1 */
        stat_inited = true;
        screen = SC_LIST;
        lcol = lleft = 0;
        lrow = ltop = 1;
        live_unpack();
    }
    /* V110KEYS (measured): another app was open: the List Editor's first cell again, the forms as they were */
    if(!os_extras && os_last_app != os_cur_app) { screen = SC_LIST; lcol = lleft = 0; lrow = ltop = 1; row = rtop = 0; }
    if(preset_st >= 0) {
        stype = preset_st;
        row = rtop = 0;
        if(stype == ST_CALC) { ctype = preset_which; screen = SC_LIST; }
        else {
            if(preset_which >= 0) *(stype == ST_INTERVAL ? &st_interval : &st_test) = preset_which;
            screen = SC_SETUP;
            row = stype == ST_TEST && st_test == SK_BINOM ? 2 : 1;      /* (the binomial test's H1 line, as Distribution's Tools open it) */
        }
        preset_st = -1;
    }
    vars_app_hook(stat_pack);
    work_arrays();      /* before any gather(gx, ...) */
    sm_ondata = set_v[SI_Q1Q3] == 1;
    /* another app may have shortened the list under the cursor */
    if(lrow > vars_list_len(lcol) + 1) {
        lrow = vars_list_len(lcol) + 1;
        ltop = 1;
    }
    key_wait_release();
    while(1) {
        if(screen == SC_LIST) draw_list();
        else if(screen == SC_OUT) {
            if(!show_out()) continue;
        }
        else draw_form();
        dupdate();
        stat_offer();
        int k = work_left() ? K_BACK : hs_key();           /* V110SEARCH: the search row's facts first (homesearch.c) */
        if(k < 0) continue;
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK && os_from_search && (screen == SC_LIST || screen == SC_SETUP)) return GO_HOME;     /* V110SEARCH */
        if(k == K_SETTINGS)
            stat_settings(screen == SC_LIST ? draw_list : screen == SC_OUT ? draw_out : draw_form);
        else if(screen == SC_LIST) key_list(k);
        else if(screen == SC_OUT) key_out(k);
        else key_form(k);
        if(go_home) { go_home = false; return GO_HOME; }
    }
}

/* UX6: Distribution > Binomial > Tools > Hypothesis Test. This app's Binomial Test form
   with x, n and p put in and the H1 line lit; Execute, Results and Tools work as in
   Statistics, and BACK on the form comes back. tail: 0 p not equal, 1 p<, 2 p>, -1 as it
   was. Statistics' own screen is put back afterwards (a results tab as its form, the
   lines being the test's now). True when HOME was pressed. */
bool stat_binom_from(double x, double n, double p, int tail)
{
    if(!stat_inited) { stat_inited = true; lrow = 1; ltop = 1; stat_unpack(); }
    work_arrays();
    int s_screen = screen, s_stype = stype, s_test = st_test, s_row = row, s_rtop = rtop;
    stype = ST_TEST;
    st_test = SK_BINOM;
    bin_x = x; bin_n = n; bin_p = p;
    if(tail >= 0 && tail <= 2) tdata_tail = tail;
    screen = SC_SETUP;
    row = 2;                    /* the title, Binomial Test, then H1 */
    rtop = 0;
    bool home = false;
    key_wait_release();
    while(screen != SC_LIST) {
        if(screen == SC_OUT) { if(!show_out()) continue; }
        else draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(k == K_SETTINGS) stat_settings(screen == SC_OUT ? draw_out : draw_form);
        else if(screen == SC_OUT) key_out(k);
        else key_form(k);
        if(go_home) { go_home = false; home = true; break; }
    }
    screen = s_screen == SC_OUT ? SC_SETUP : s_screen;
    stype = s_stype; st_test = s_test; row = s_row; rtop = s_rtop;
    return home;
}

//--- SAVE1: Statistics' state in CG100P.VAR ---------------------------------------------
/* The lists are shared variables (vars.c). Kept here: the List Editor's cell
   and colours, the setup forms (Calculate's lists, the three graphs, the
   histogram, CG100+'s binomial test and Level) and the tab; the test and
   interval forms are stattests.c's own record. A results screen comes back
   as its setup form. */
void stattests_pack(void);
void stattests_unpack(void);
#define STAT_STATE 2        /* (1: a colour a list; V110KEYS: the coloured cells) */

static void stat_pack(void)
{
    vpack_t w;
    vp_begin(&w, STAT_STATE);
    vp_u8(&w, ncellcol);
    for(int i = 0; i < ncellcol; i++) { vp_u8(&w, cellcol[i].list); vp_u8(&w, cellcol[i].colour); vp_i32(&w, cellcol[i].row); }
    vp_u8(&w, screen == SC_OUT ? SC_SETUP : screen);
    vp_i32(&w, lcol); vp_i32(&w, lrow); vp_i32(&w, ltop); vp_i32(&w, lleft);
    vp_u8(&w, stype); vp_i32(&w, row); vp_i32(&w, rtop); vp_u8(&w, gsel);
    vp_i32(&w, ctype); vp_i32(&w, c1x); vp_i32(&w, c1f); vp_i32(&w, c2x); vp_i32(&w, c2y); vp_i32(&w, c2f);
    for(int g = 0; g < 3; g++) {
        graph_t const *x = &graphs[g];
        vp_i32(&w, x->type); vp_i32(&w, x->x); vp_i32(&w, x->y); vp_i32(&w, x->f); vp_i32(&w, x->mark); vp_i32(&w, x->colour);
    }
    vp_d(&w, hist_start); vp_d(&w, hist_width);
    vp_d(&w, bin_x); vp_d(&w, bin_n); vp_d(&w, bin_p); vp_d(&w, tlevel); vp_u8(&w, tdata_tail);
    vp_end(&w, VA_APP_STAT);
    stattests_pack();
    stat_vars_pack();       /* ST3 */
}

static bool in_range(int v, int lo, int hi) { return v >= lo && v <= hi; }

static void stat_unpack(void)
{
    stattests_unpack();
    vread_t r;
    bool old = false, ok = true;
    if(!vr_begin(&r, VA_APP_STAT, STAT_STATE) && !(old = vr_begin(&r, VA_APP_STAT, 1))) return;
    ncellcol = 0;
    int nc = old ? NLIST : vr_u8(&r);
    for(int i = 0; i < nc; i++) {
        int l = vr_u8(&r);
        if(old) continue;
        cellcol[i].list = l; cellcol[i].colour = vr_u8(&r); cellcol[i].row = vr_i32(&r);
        ok = ok && l < NLIST * VARS_FILES && cellcol[i].colour < POPUP_COLOURS;
    }
    int sc = vr_u8(&r), a = vr_i32(&r), b = vr_i32(&r), c = vr_i32(&r), d = vr_i32(&r);
    int sty = vr_u8(&r), rw = vr_i32(&r), rt = vr_i32(&r), gs = vr_u8(&r);
    int ct = vr_i32(&r), x1 = vr_i32(&r), f1 = vr_i32(&r), x2 = vr_i32(&r), y2 = vr_i32(&r), f2 = vr_i32(&r);
    graph_t g[3];
    for(int i = 0; i < 3; i++) {
        g[i].type = vr_i32(&r); g[i].x = vr_i32(&r); g[i].y = vr_i32(&r); g[i].f = vr_i32(&r);
        g[i].mark = vr_i32(&r); g[i].colour = vr_i32(&r);
        ok = ok && in_range(g[i].type, 0, G_COUNT - 1) && in_range(g[i].x, 0, NLIST - 1) && in_range(g[i].y, 0, NLIST - 1)
                && in_range(g[i].f, -1, NLIST - 1) && in_range(g[i].mark, 0, 15) && in_range(g[i].colour, 0, 15);
    }
    double hs = vr_d(&r), hw = vr_d(&r), bx = vr_d(&r), bn = vr_d(&r), bp = vr_d(&r), tl = vr_d(&r);
    int tt = vr_u8(&r);
    ok = ok && vr_done(&r) && sc <= SC_SUB && in_range(a, 0, NLIST - 1) && in_range(b, -1, VARS_LIST_MAX + 1)
         && in_range(c, -1, VARS_LIST_MAX + 1) && in_range(d, 0, NLIST - 1) && sty <= ST_INTERVAL
         && in_range(rw, 0, 40) && in_range(rt, 0, rw) && gs < 3 && in_range(ct, 0, C_COUNT - 1)
         && in_range(x1, 0, NLIST - 1) && in_range(f1, -1, NLIST - 1) && in_range(x2, 0, NLIST - 1)
         && in_range(y2, 0, NLIST - 1) && in_range(f2, -1, NLIST - 1) && hw > 0 && tl > 0 && tl < 1 && tt <= 2;
    if(!ok) return;
    ncellcol = old ? 0 : nc;
    screen = sc; lcol = a; lrow = b; ltop = c; lleft = d;
    stype = sty; row = rw; rtop = rt; gsel = gs;
    ctype = ct; c1x = x1; c1f = f1; c2x = x2; c2y = y2; c2f = f2;
    memcpy(graphs, g, sizeof graphs);
    hist_start = hs; hist_width = hw;
    bin_x = bx; bin_n = bn; bin_p = bp; tlevel = tl; tdata_tail = tt;
}


//--- ST3: Trace, y-Cal, pan, zoom and the View Window on a statistics graph ------------
/* Measured on OS 02.20 (emulator, 2 Dec 2026; List1 = 1..8, List2 = 2 4 5 4 5 7
   8 9): Trace and y-Cal draw the graph without the tab bar, to the bottom;
   "StatGraph1" at (0, 24) in the graph's colour (black for a box plot or a
   histogram), the 19 x 19 magenta pointer (Graph&Table's) on the point,
   X= at (0, 198) and Y= at (192, 198). Scatter / xyLine: LEFT / RIGHT from
   point to point in list order, stopping at the ends; a regression curve:
   from the middle column (x = 4.5) in steps of 3 columns; a box plot: minX,
   Q1, Med, Q3, maxX on the box's middle row; a histogram: each class, X= its
   start and f= its frequency, the pointer on the middle of its top. UP / DOWN
   go to the next graph drawn. BACK leaves with the tab bar still away (the
   status bar's chevron and the corner mark, Graph&Table's). Cursor keys on
   the graph pan by 36 pixels; + and - zoom by 2 about the middle (column
   192, row 120). */
static void st3_reset(void)
{
    st3_full = false;
    sg_fn = -1;
    sg_count++;
}

/* the keys on the drawn graph: Graph&Table's (the arrows, + and -, PAGE DOWN and PAGE UP) */
static void st3_graph_key(int k)
{
    if(k == K_SHIFT && os_shift_unused) st3_full = true;
    if(!sg_plane() || k == K_SHIFT || k == K_ALPHA) return;
    sg_in();
    gt_graph_key(k);
    sg_out();
}

/* What Trace stands on: graph g's data (gx, gy, gf), its fit and its classes. g ST3_FN: Draw Function's, ST3_REG: the
   Regression Graph tab's regression (measured: the one drawn last; Trace and y-Cal begin with it) */
enum { ST3_FN = 3, ST3_REG, ST3_N };
static int const st3_order[ST3_N] = { ST3_REG, 0, 1, 2, ST3_FN };
static int st3_reg_graph(int ty);
static int st3_reg_ty(void) { return st3_rg_extra >= 0 ? st3_rg_extra : ctype - C_REG0; }
static struct { int g, n, i, col, nc; sm_reg_t r; int ty; double cnt[64], x; } st3t;
static bool st3_load(int g);

/* The picture under the pointer (gt_graph.c keeps it between the keys) */
static void st3_picture(void)
{
    if(work_leaving) return;
    st3_stale = false;
    work_begin();                       /* V200STOP */
    work_meter(METER_LEFT);
    gt_draw_bare();
    if(st3_stale && st3t.g != ST3_FN) st3_load(st3t.g);
    work_leave(work_end());
}

static bool st3_traceable(int t)
{
    return t != G_NONE && t != G_PIE;
}

static bool st3_load(int g)
{
    graph_t const *p = &graphs[g == ST3_REG ? drawn : g];
    char const *why = NULL;
    int t = g == ST3_REG ? st3_reg_graph(st3_reg_ty()) : p->type;
    st3t.g = g;
    st3t.n = g == ST3_REG ? gather(p->x, p->y, p->f, gx, gy, gf, &why) : gather_g(p, &why);
    if(!st3t.n) return false;
    if(t >= G_LINEAR) {
        static int const kind[] = { REG_AXB, REG_MEDMED, REG_QUAD, REG_CUBIC, REG_QUART, REG_LOG,
            REG_EXPE, REG_EXPAB, REG_POWER, REG_SIN, REG_LOGISTIC };
        st3t.ty = kind[t - G_LINEAR];
        if(!fit(st3t.ty, st3t.n, gx, gy, gf, &st3t.r)) return false;
    }
    if((t == G_BOX || t == G_NORMAL) && !sums(gx, gf, st3t.n, &one)) return false;
    if(t == G_NPP) npp_points(st3t.n);
    if(t == G_HIST || t == G_BROKEN) {
        double top;
        st3t.nc = classes(st3t.n, st3t.cnt, &top);
        if(!st3t.nc) return false;
    }
    return true;
}

static void st3_label(int g, uint16_t c)
{
    if(g == ST3_FN) { gt_fn_label(sg_fn); return; }
    char t[16];
    if(g == ST3_REG) snprintf(t, sizeof t, "Regression");
    else if(graphs[g].type == G_BAR) snprintf(t, sizeof t, "Data1");
    else snprintf(t, sizeof t, "StatGraph%d", g + 1);
    gt_readout(0, 24, c, t);
}

static void st3_xy(double x, double y, uint16_t c, char const *yname)
{
    char v[24], t[40];
    ev_num_text(x, 10, NEG, v, sizeof v);
    snprintf(t, sizeof t, "X=%s", v);
    gt_readout(0, at_bottom(198), c, t);
    ev_num_text(y, 10, NEG, v, sizeof v);
    snprintf(t, sizeof t, "%s=%s", yname, v);
    gt_readout(at_mid_x(192), at_bottom(198), c, t);
}

/* Graph&Table's pointer; inside it the OS paints 0xffdf, not white (measured) */
void stat_point(int cx, int cy) { st3_point(cx, cy); }
static void st3_point(int cx, int cy)
{
    if(!(cx >= PX0 && cx <= PX1 && cy >= PY0 && cy <= PY1)) return;
    uint16_t keep[19][19];
    for(int r = 0; r < 19; r++)
        for(int c = 0; c < 19; c++) {
            int x = cx - 9 + c, y = cy - 9 + r;
            if(x < 0 || x >= FR_W || y < 0 || y >= FR_H) continue;
            uint16_t *p = &gint_vram[DWIDTH * (FR_Y + y) + FR_X + x];
            keep[r][c] = *p;
            *p = 0x0001;
        }
    gt_pointer(cx, cy, 0xf81f);
    for(int r = 0; r < 19; r++)
        for(int c = 0; c < 19; c++) {
            int x = cx - 9 + c, y = cy - 9 + r;
            if(x < 0 || x >= FR_W || y < 0 || y >= FR_H) continue;
            uint16_t *p = &gint_vram[DWIDTH * (FR_Y + y) + FR_X + x];
            if(*p == 0x0001) *p = keep[r][c];
            else if(*p == OS_WHITE) *p = 0xffdf;
        }
}

/* the traced curve's y */
static double st3_y(double x)
{
    if(st3t.g != ST3_REG && graphs[st3t.g].type == G_NORMAL) {
        double u = (x - one->mean) / one->sd;
        return exp(-u * u / 2) / (one->sd * sqrt(2 * DM_PI));
    }
    return sm_eval(st3t.ty, &st3t.r, x);
}
static void st3_trace_screen(void)
{
    st3_picture();
    if(st3t.g == ST3_FN) {      /* V110KEYS (measured): Draw Function's, X= and Y= in black */
        bool ok;
        double y = gt_fval(sg_fn, st3t.x, &ok);
        st3_label(ST3_FN, 0);
        if(ok) {
            st3_point(gcol(st3t.x), grow(y));
            st3_xy(st3t.x, y, OS_BLACK, "Y");
        }
        return;
    }
    graph_t const *p = &graphs[st3t.g == ST3_REG ? drawn : st3t.g];
    int t = st3t.g == ST3_REG ? G_LINEAR : p->type;
    bool black = t == G_BOX || t == G_HIST || t == G_BAR;
    uint16_t c = black ? OS_BLACK : popup_colours[p->colour];
    st3_label(st3t.g, c);
    if(st3t.g == ST3_REG) c = OS_BLACK;
    if(t == G_SCATTER || t == G_XYLINE || t == G_NPP) {
        int i = st3t.i;
        st3_point(gcol(gx[i]), grow(gy[i]));
        st3_xy(gx[i], gy[i], c, "Y");
    }
    else if(t >= G_LINEAR || t == G_NORMAL) {
        double x = gt_col_x(st3t.col), y = st3_y(x);
        if(isfinite(y)) {
            st3_point(st3t.col, grow(y));
            st3_xy(x, y, c, "Y");
        }
    }
    else if(t == G_BOX) {
        static char const *const names[5] = { "minX", "Q1", "Med", "Q3", "maxX" };
        double v[5] = { one->min, one->q1, one->med, one->q3, one->max };
        int i = st3t.i;
        st3_point(gcol(v[i]), BOX_ROW(69));
        char s[24], tx[32];
        ev_num_text(v[i], 10, NEG, s, sizeof s);
        gt_readout(0, at_bottom(198), c, names[i]);
        gt_readout(60, at_bottom(198), c, "=");     /* measured: "=" at 60, the value from 62 + its width */
        gt_readout(62 + os_text_width(OSF_MENU, "="), at_bottom(198), c, s);
        (void)tx;
    }
    else if(t == G_BAR) {           /* (measured: the bar's number, f= its value) */
        char n[8], v[24], f[32];
        st3_point(gcol(st3t.i + 0.75), grow(gx[st3t.i]));
        snprintf(n, sizeof n, "%d", st3t.i + 1);
        gt_readout(0, at_bottom(198), c, n);
        ev_num_text(gx[st3t.i], 10, NEG, v, sizeof v);
        snprintf(f, sizeof f, "f=%s", v);
        gt_readout(at_mid_x(192), at_bottom(198), c, f);
    }
    else {
        int i = st3t.i;
        double x0 = hist_start + i * hist_width;
        st3_point(gcol(x0 + hist_width / 2), grow(st3t.cnt[i]));
        st3_xy(x0, st3t.cnt[i], c, "f");
    }
}

static int st3_last(void)
{
    if(st3t.g >= ST3_FN) return 0;
    int t = graphs[st3t.g].type;
    if(t == G_SCATTER || t == G_XYLINE || t == G_NPP || t == G_BAR) return st3t.n - 1;
    if(t == G_BOX) return 4;
    if(t == G_HIST || t == G_BROKEN) return st3t.nc - 1;
    return 0;
}

static bool st3_start(int g)
{
    if(g == ST3_FN) {
        if(sg_fn < 0 || !gt_yfn(sg_fn)) return false;
        st3t.g = g;
        return true;
    }
    if(g == ST3_REG ? out_kind != O_RGRAPH || st3_reg_ty() < 0 : !st3_traceable(graphs[g].type)) return false;
    if(work_leaving) return false;
    work_begin();                       /* V200STOP */
    bool ok = st3_load(g);
    work_leave(work_end());
    if(!ok || work_leaving) return false;
    st3t.i = 0;
    st3t.col = (GX0 + GX1) / 2;
    return true;
}

static void st3_trace(void)
{
    int at = 0;
    while(at < ST3_N && !st3_start(st3_order[at])) at++;
    if(at == ST3_N) return;
    if(st3t.g == ST3_FN) st3t.x = gt_col_x((GX0 + GX1) / 2);
    key_wait_release();
    while(1) {
        st3_trace_screen();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_AC || k == K_HOME) break;          /* (V110KEYS, measured: OK and EXE do nothing) */
        int t = st3t.g == ST3_FN ? G_NONE : st3t.g == ST3_REG ? G_LINEAR : graphs[st3t.g].type;
        if((k == K_LEFT || k == K_RIGHT) && st3t.g == ST3_FN) {     /* (measured: the point's column, if past it, then 3 a key) */
            int dir = k == K_RIGHT ? 1 : -1, col = gcol(st3t.x);
            if((gt_col_x(col) - st3t.x) * dir <= 1e-9 * (gt_xmax - gt_xmin)) col += 3 * dir;
            if(col >= TX0 && col <= TX1) st3t.x = gt_col_x(col);
        }
        else if(k == K_LEFT || k == K_RIGHT) {
            if(t >= G_LINEAR || t == G_NORMAL) {
                st3t.col += k == K_RIGHT ? 3 : -3;
                if(st3t.col < TX0) st3t.col += 3;
                if(st3t.col > TX1) st3t.col -= 3;
            }
            else {
                st3t.i += k == K_RIGHT ? 1 : -1;
                if(st3t.i < 0) st3t.i = 0;
                if(st3t.i > st3_last()) st3t.i = st3_last();
            }
        }
        if(k == K_UP || k == K_DOWN) {
            int from = st3t.g, i = st3t.i, col = st3t.col;
            /* the function is met at the x the pointer was on, and the graph again where it was left (measured) */
            if(t == G_SCATTER || t == G_XYLINE) st3t.x = gx[i];
            else if(t >= G_LINEAR) st3t.x = gt_col_x(col);
            else if(t != G_NONE) st3t.x = gt_col_x((GX0 + GX1) / 2);
            bool moved = false;
            for(int s = 1; s < ST3_N && !moved; s++) {
                int to = (at + (k == K_DOWN ? s : ST3_N - s)) % ST3_N;
                if((moved = st3_start(st3_order[to]))) at = to;
            }
            if(!moved) st3_start(from);
            st3t.col = col;         /* (V110KEYS, measured: one column for every curve) */
            if(!moved || from == ST3_FN) st3t.i = i;
            if(st3t.g != ST3_FN && st3t.i > st3_last()) st3t.i = st3_last();
        }
    }
}

/* Graph Solve > y-Cal on a regression graph or Draw Function's (measured): "X:" over the graph
   (its name at the top), then the pointer on the curve, X= and Y= in black; any key asks
   again, BACK leaves */
static double st3_yx;
static bool st3_yshow, st3_ymany;
static bool st3_yval(double x, double *y)
{
    bool ok = true;
    *y = st3t.g == ST3_FN ? gt_fval(sg_fn, x, &ok) : sm_eval(st3t.ty, &st3t.r, x);
    return ok && isfinite(*y);
}
static void st3_ycal_screen(void)
{
    st3_picture();
    if(st3_ymany) os_status(&img_gt_status_select);
    st3_label(st3t.g, st3t.g == ST3_FN ? 0 : popup_colours[graphs[st3t.g == ST3_REG ? drawn : st3t.g].colour]);
    double y;
    if(!st3_yshow || !st3_yval(st3_yx, &y)) return;
    st3_point(gcol(st3_yx), grow(y));
    st3_xy(st3_yx, y, OS_BLACK, "Y");
}

/* the graphs y-Cal has: the regressions and Draw Function's */
static bool st3_ystart(int g)
{
    if(g < ST3_FN && graphs[g].type < G_LINEAR) return false;
    return st3_start(g);
}

static int st3_ynext(int at, int k)
{
    do at = (at + (k == K_DOWN ? 1 : ST3_N - 1)) % ST3_N; while(!st3_ystart(st3_order[at]));
    return at;
}

/* With more than one (measured): "Select graph", UP / DOWN go through them, the pointer in the middle of the one
   picked; OK, EXE or a digit asks for x. EXE asks again over the result, UP / DOWN go on to another graph */
static void st3_ycal(void)
{
    int at = -1, n = 0;
    for(int i = ST3_N - 1; i >= 0; i--) if(st3_ystart(st3_order[i])) { at = i; n++; }
    if(at < 0) return;
    st3_ymany = n > 1;
    st3_yshow = false;
    bool result = false;
    int first = -1;
    while(1) {
        int k;
        if(st3_ymany && !result) {
            st3_ycal_screen();
            double x = gt_col_x((GX0 + GX1) / 2), y;
            if(st3_yval(x, &y)) st3_point(gcol(x), grow(y));
            dupdate();
            k = key_wait();
            if(k == K_HOME) go_home = true;
            if(k == K_BACK || k == K_AC || k == K_HOME) break;
            if(k == K_UP || k == K_DOWN) { at = st3_ynext(at, k); continue; }
            if(k != K_OK && k != K_EXE && !types_something(k)) continue;
            first = types_something(k) ? k : -1;
        }
        m2_no_box = true;               /* (measured: the cursor alone while it is empty) */
        bool ok = gt_ask_number("X:", &st3_yx, first, st3_ycal_screen);
        m2_no_box = false;
        first = -1;
        if(!ok) break;
        st3_yshow = result = true;
        st3_ycal_screen();
        dupdate();
        k = key_wait();
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_AC || k == K_HOME) break;
        st3_yshow = k == K_EXE || k == K_OK;
        if(st3_ymany && (k == K_UP || k == K_DOWN)) { at = st3_ynext(at, k); result = false; }
    }
    st3_ymany = false;
}

/* Tools > Draw Function (measured): the function memories, the one picked drawn over the graphs in its colour and
   line until another tab is opened (an empty one: the one before stays) */
static int fn_pick(char const *title, void (*behind)(void));
static void sg_under(void) { sg_in(); gt_hold_graph(); gt_behind_tool(); sg_out(); }
static bool st3_draw_function(void)
{
    int q = fn_pick("Draw Function", sg_under);
    if(q < 0) return false;
    if(!vars_fn_empty(q)) {
        gt_fn_reload();
        sg_fn = q;
        sg_count++;
    }
    return true;
}

/* One of Tools' rows on a graph; false: BACK from its list */
enum { GTL_FUNCTION, GTL_TRACE, GTL_ZOOM, GTL_VWINDOW, GTL_SKETCH, GTL_SOLVE };
static bool sg_tool(int item)
{
    static char const *const zooms[9] = { "Zoom Box", "Zoom In", "Zoom Out", "Zoom Square",
        "Zoom Integer", "Zoom Round", "Zoom Original", "Zoom In/Out Factors", "Zoom Previous" };
    static char const *const sketches[8] = { "Clear Screen", "Plot", "Line", "Circle",
        "Vertical Line", "Horizontal Line", "Pen", "Text" };
    static uint8_t const sketch_of[8] = { 0, 4, 5, 6, 7, 8, 9, 10 };        /* Graph&Table's numbers for them */
    static char const *const solves[1] = { "y-Cal" };
    int q = 0;
    if(item == GTL_FUNCTION) { if(!st3_draw_function()) return false; }
    if(item == GTL_ZOOM && (q = labels_menu("Tools > Zoom", zooms, 9, 0, draw_graph)) < 0) return false;
    if(item == GTL_SKETCH && (q = labels_menu("Tools > Sketch", sketches, 8, 0, draw_graph)) < 0) return false;
    if(item == GTL_SOLVE && labels_menu("Tools > Graph Solve", solves, 1, 0, draw_graph) < 0) return false;
    sg_in();
    gt_hold_graph();
    popup_whole_frame = true;
    if(item == GTL_TRACE) st3_trace();
    if(item == GTL_ZOOM) gt_zoom(q + 1);
    if(item == GTL_VWINDOW) {
        gt_vw_preset = false;
        gt_view_window(gt_behind_tool, false);
        /* (measured: Setup once a value is entered, the same one too; CG100+ shows the new window) */
        if(gt_vw_preset && !os_extras) out_leave();
        gt_vw_preset = false;
    }
    if(item == GTL_SKETCH) gt_sketch(sketch_of[q]);
    if(item == GTL_SOLVE) st3_ycal();
    popup_whole_frame = false;
    gt_graph_full = true;
    sg_out();
    return true;
}

//--- ST3: from a graph to its numbers ------------------------------------------------------
/* Measured on OS 02.20 (emulator, 2 Dec 2026), Graph1 Scatter: > on the Graph tab
   opens "Select Type of Statistics" (2-Variable ticked) over the Results tab;
   a pick shows that calculation. > on Results opens "Regression Graph": the
   scatter plot with the chosen regression drawn over it in the graph's colour.
   Its Tools: Draw Regression Graph (a list of the 11 regressions: another one
   drawn over it, the tab bar goes), Draw Function, Trace, Zoom, View Window,
   Sketch, Graph Solve. Results > Tools > Save Function: "Save Function" with
   y1: .. y20:. */
static void st3_pick_calc(void)
{
    popitem_t it[13];
    for(int i = 0; i < 13; i++) {
        it[i].label = calc_list[i + 1];
        it[i].value = NULL;
        it[i].flags = POP_CHECK_ANY | (i + 1 == ctype ? POP_CHECK : 0);
    }
    int q = menu("Select Type of Statistics", it, 13, 0, draw_text_results);       /* (measured: the first row, whichever is ticked) */
    if(q >= 0) graph_results(q + 1);
}

/* the graph type that draws regression ty (a+bx: the same line as ax+b) */
static int st3_reg_graph(int ty)
{
    static int const kind[] = { REG_AXB, REG_MEDMED, REG_QUAD, REG_CUBIC, REG_QUART, REG_LOG,
        REG_EXPE, REG_EXPAB, REG_POWER, REG_SIN, REG_LOGISTIC };
    if(ty == REG_ABX) return G_LINEAR;
    for(int i = 0; i < 11; i++) if(kind[i] == ty) return G_LINEAR + i;
    return G_NONE;
}

static void st3_overlay(int ty)
{
    graph_t g = graphs[drawn];
    g.type = st3_reg_graph(ty);
    if(g.type != G_NONE) plot_graph(&g);
}

static void st3_open_rgraph(void)
{
    st3_rg_extra = -1;
    st3_reset();
    out_kind = O_RGRAPH;
}

static void st3_rgraph_key(int k)
{
    if(k == K_PREVTAB) {
        int extra = st3_rg_extra;
        out_kind = O_GRESULT;
        st3_reset();
        if(extra >= 0) graph_results(C_REG0 + extra);       /* (measured: the one drawn last) */
        return;
    }
    if(k == K_TOOLS) { st3_rgraph_tools(); return; }
    st3_graph_key(k);
}

static void st3_rgraph_tools(void)
{
    static char const *const a[7] = { "Draw Regression Graph", "Draw Function", "Trace", "Zoom",
        "View Window", "Sketch", "Graph Solve" };
    static int const kind[11] = { REG_AXB, REG_MEDMED, REG_QUAD, REG_CUBIC, REG_QUART, REG_LOG,
        REG_EXPE, REG_EXPAB, REG_POWER, REG_SIN, REG_LOGISTIC };
    char const *regs[11];
    for(int i = 0; i < 11; i++) regs[i] = calc_list[C_REG0 + kind[i]];
    int at = 0;
    while(!go_home) {
        menu_at = at;
        int r = labels_menu("Tools", a, 7, (1u << 0) | (1u << 3) | (1u << 5) | (1u << 6), draw_graph);
        if(r < 0) { st3_full = true; return; }
        at = r;
        if(r) { if(sg_tool(r - 1)) return; continue; }
        int q = labels_menu("Tools > Draw Regression Graph", regs, 11, 0, draw_graph);
        if(q < 0) continue;
        st3_rg_extra = kind[q];
        st3_full = true;
        sg_count++;
        return;
    }
}

/* Results > Tools > Save Function, as OS 02.20 writes it (emulator, 9 Dec 2026, every
   regression read back in Graph&Table): each coefficient with 15 digits, the terms joined
   by "+" (a negative one keeps its own sign: +-0.36), x² x³ x⁴, ln(x), e^(bx) and x^b as
   powers, a×(b^x), a sin(bx+c)+d, and c over 1+a e^(-bx). LinearReg t Test saves bx+a. A
   memory that was empty gets its row's colour and is left unselected. */
static void sf_num(cursor_t *c, double v)
{
    char t[40];
    ev_num_text(v, 15, NEG, t, sizeof t);
    for(char const *s = t; *s; s++)        /* ev_num_text's E-5 is Casio's ᴇ(-)5 */
        m2_insert_char(c, *s == 'E' ? 0x0F : *s == '-' ? 0x87 : (uint8_t)*s);
}

static void sf_pow(cursor_t *c, char const *exp)    /* a power of x: exp in its box */
{
    m2_insert_char(c, 0x90);
    m2_insert_pow(c, exp);
}

static void sf_build(cursor_t *c, int t, double const *k)
{
    double a = k[0], b = k[1], cc = k[2], d = k[3];
    switch(t) {
    case REG_ABX: sf_num(c, a); m2_insert_char(c, '+'); sf_num(c, b); m2_insert_char(c, 0x90); break;
    case REG_QUAD:
        sf_num(c, a); sf_pow(c, "2"); m2_insert_char(c, '+');
        sf_num(c, b); m2_insert_char(c, 0x90); m2_insert_char(c, '+'); sf_num(c, cc); break;
    case REG_CUBIC:
    case REG_QUART: {
        int n = t == REG_CUBIC ? 3 : 4;
        for(int i = 0; i <= n; i++) {
            if(i) m2_insert_char(c, '+');
            sf_num(c, k[i]);
            if(n - i >= 2) { char e[2] = { (char)('0' + n - i), 0 }; sf_pow(c, e); }
            else if(n - i == 1) m2_insert_char(c, 0x90);
        }
        break;
    }
    case REG_LOG:
        sf_num(c, a); m2_insert_char(c, '+'); sf_num(c, b);
        m2_insert_char(c, TOK_LN); m2_insert_char(c, 0x90); m2_insert_char(c, ')'); break;
    case REG_EXPE:
        sf_num(c, a); m2_insert_char(c, 'e');
        m2_insert_template(c, IT_POW); sf_num(c, b); m2_insert_char(c, 0x90); m2_right(c); break;
    case REG_EXPAB:
        sf_num(c, a); m2_insert_string(c, CH_MUL); m2_insert_char(c, '(');
        sf_num(c, b); m2_insert_pow(c, "\x90"); m2_insert_char(c, ')'); break;
    case REG_POWER:
        sf_num(c, a); m2_insert_char(c, 0x90);
        m2_insert_template(c, IT_POW); sf_num(c, b); m2_right(c); break;
    case REG_SIN:
        sf_num(c, a); m2_insert_char(c, TOK_SIN); sf_num(c, b); m2_insert_char(c, 0x90);
        m2_insert_char(c, '+'); sf_num(c, cc); m2_insert_char(c, ')');
        m2_insert_char(c, '+'); sf_num(c, d); break;
    case REG_LOGISTIC:
        m2_insert_frac(c); sf_num(c, cc); m2_right(c);
        m2_insert_string(c, "1+"); sf_num(c, a); m2_insert_char(c, 'e');
        m2_insert_template(c, IT_POW); m2_insert_char(c, 0x87); sf_num(c, b); m2_insert_char(c, 0x90);
        m2_right(c); m2_right(c); break;
    default:                                /* ax+b, Med-Med */
        sf_num(c, a); m2_insert_char(c, 0x90); m2_insert_char(c, '+'); sf_num(c, b); break;
    }
}

static int fn_pick(char const *title, void (*behind)(void))
{
    /* each row "y1:" and the function on it, cut to the row with "..." (as VARIABLE > Function) */
    char (*rows)[100] = malloc(20 * sizeof *rows);      /* (V110FIN: the heap: the giac build's static RAM is full) */
    if(!rows) return -1;
    popitem_t it[20];
    for(int i = 0; i < 20; i++) {
        int n = snprintf(rows[i], sizeof rows[i], "\xe6\xf1%d: ", i + 1);
        if(!vars_fn_empty(i)) vars_fn_text(i, 0, rows[i] + n, (int)sizeof rows[i] - n - 3);
        char *s = rows[i];
        if(os_text_width(OSF_MENU, s) > 269) {
            int at = strlen(s), room = 269 - os_text_width(OSF_MENU, "\xE5\x94");
            while(at > n && os_text_width(OSF_MENU, s) > room) {
                int k = 0, last = 0;
                while(k < at) {
                    last = k;
                    unsigned char ch = s[k];
                    k += (ch == 0x7F || (ch >= 0xE5 && ch <= 0xE7)) ? 2 : 1;
                }
                s[at = last] = 0;
            }
            strcat(s, "\xE5\x94");
        }
        it[i] = (popitem_t){ rows[i], NULL, 0 };
    }
    int q = menu(title, it, 20, 0, behind);
    free(rows);
    return q;
}

static void sf_save(int t, double const *k, void (*behind)(void))
{
    int q = fn_pick("Save Function", behind);
    if(q < 0) return;
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    cursor_t c = { e, 0 };
    sf_build(&c, t, k);
    vars_fnattr_t a = vars_fn_attr(q);
    if(vars_fn_empty(q)) a = (vars_fnattr_t){ 0, 0, 0, (uint8_t)("\1\2\4\3\0"[q % 5]), 0 };
    vars_set_fn(q, a, e, NULL);
    m2_free(e);
}

static void st3_save_function(void)
{
    double k[5] = { reg.a, reg.b, reg.c, reg.d, reg.e };
    sf_save(ctype - C_REG0, k, draw_text_results);
}

/* LinearReg t Test > Tools > Save Function (stattests.c): b x + a */
void stat_save_line(double a, double b, void (*behind)(void))
{
    double k[5] = { b, a, 0, 0, 0 };
    sf_save(REG_AXB, k, behind);
}

//--- V101SHEET2: the Spreadsheet's Setup tab ---------------------------------------------------
/* Measured (OS 02.20, cgemu): the Spreadsheet's Setup tab is this app's Calculate Statistics and
   Draw Statistic Graph forms, Results and Graph tabs, with ranges of cells for the lists: "1VarXCell
   :A1:A5" (the colon at 180), a list field opens "Cell Range:", a Freq field "1 / Cell Range"; TOOLS
   does nothing on the forms; an empty cell is "No Data", text "Syntax ERROR", a range over rows
   and columns "Range ERROR"; a pie has Category and Data. BACK on a form goes back to the grid, and
   NEXTTAB brings the form back with its title lit. The Spreadsheet keeps its own forms (sv) and
   Statistics' are put back when it leaves. */
typedef struct {
    int screen, stype, row, rtop, gsel, ctype, c1x, c1f, c2x, c2y, c2f, drawn, out_kind, otop;
    graph_t graphs[3];
    double hist_start, hist_width;
} sview_t;
#define A1A5 (SR_BASE + 4)                      /* sr_id(0, 0, 0, 4) */
#define B1B5 (SR_BASE + 1000 * 26000 + 1004)    /* sr_id(1, 0, 1, 4) */
static sview_t const sv_new = { SC_SETUP, -1, 0, 0, 0, C_1VAR, A1A5, -1, A1A5, B1B5, -1, 0, O_CALC, 0,
    { { G_SCATTER, A1A5, B1B5, -1, 0, 1 }, { G_NONE, A1A5, B1B5, -1, 0, 1 }, { G_NONE, A1A5, B1B5, -1, 0, 1 } },
    1, 1 };
static sview_t sv = sv_new, sv_read;

#define SV_SWAP(a, b) do { __typeof__(a) t_ = (a); (a) = (b); (b) = t_; } while(0)
static void sv_swap(void)
{
    SV_SWAP(screen, sv.screen); SV_SWAP(stype, sv.stype); SV_SWAP(row, sv.row); SV_SWAP(rtop, sv.rtop);
    SV_SWAP(gsel, sv.gsel); SV_SWAP(ctype, sv.ctype); SV_SWAP(c1x, sv.c1x); SV_SWAP(c1f, sv.c1f);
    SV_SWAP(c2x, sv.c2x); SV_SWAP(c2y, sv.c2y); SV_SWAP(c2f, sv.c2f); SV_SWAP(drawn, sv.drawn);
    SV_SWAP(out_kind, sv.out_kind); SV_SWAP(otop, sv.otop);
    SV_SWAP(hist_start, sv.hist_start); SV_SWAP(hist_width, sv.hist_width);
    for(int i = 0; i < 3; i++) SV_SWAP(graphs[i], sv.graphs[i]);
}

int stat_sheet_type(void) { return sv.stype; }

bool stat_sheet_run(int type, void (*settings)(void (*behind)(void)))
{
    sv_swap();
    sheet_mode = true;
    work_arrays();
    if(type >= 0 && type != stype) { stype = type; ctype = C_1VAR; }
    screen = SC_SETUP;
    row = rtop = 0;
    gsel = 0;
    bool home = false;
    key_wait_release();
    while(1) {
        if(screen == SC_OUT) { if(!show_out()) continue; }
        else draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(k == K_SETTINGS && settings) settings(screen == SC_OUT ? draw_out : draw_form);
        else if(screen == SC_OUT) key_out(k);
        else key_form(k);
        if(go_home) { go_home = false; home = true; break; }
        if(screen == SC_LIST) break;
    }
    sheet_mode = false;
    sv_swap();
    return home;
}

/* the forms in the Spreadsheet's record of CG100P.VAR */
void stat_sheet_pack(vpack_t *w)
{
    vp_u8(w, sv.stype + 1); vp_u8(w, sv.ctype);
    vp_i32(w, sv.c1x); vp_i32(w, sv.c1f); vp_i32(w, sv.c2x); vp_i32(w, sv.c2y); vp_i32(w, sv.c2f);
    for(int i = 0; i < 3; i++) {
        graph_t const *g = &sv.graphs[i];
        vp_u8(w, g->type); vp_i32(w, g->x); vp_i32(w, g->y); vp_i32(w, g->f); vp_u8(w, g->mark); vp_u8(w, g->colour);
    }
}

static bool sv_ok(int id, bool one)
{
    if(id == -1) return one;
    if(id < SR_BASE || id >= SR_BASE + 26000 * 26000) return false;
    int c0, r0, c1, r1;
    sr_corners(id, &c0, &r0, &c1, &r1);
    return c0 < SH_COLS && c1 < SH_COLS && r0 < SH_ROWS && r1 < SH_ROWS;
}

bool stat_sheet_unpack(vread_t *r)
{
    sview_t *s = &sv_read;
    *s = sv_new;
    s->stype = vr_u8(r) - 1; s->ctype = vr_u8(r);
    s->c1x = vr_i32(r); s->c1f = vr_i32(r); s->c2x = vr_i32(r); s->c2y = vr_i32(r); s->c2f = vr_i32(r);
    bool ok = s->stype >= -1 && s->stype <= ST_GRAPH && s->ctype < C_COUNT && sv_ok(s->c1x, false)
        && sv_ok(s->c1f, true) && sv_ok(s->c2x, false) && sv_ok(s->c2y, false) && sv_ok(s->c2f, true);
    for(int i = 0; i < 3; i++) {
        graph_t *g = &s->graphs[i];
        g->type = vr_u8(r); g->x = vr_i32(r); g->y = vr_i32(r); g->f = vr_i32(r); g->mark = vr_u8(r); g->colour = vr_u8(r);
        ok = ok && g->type < G_COUNT && sv_ok(g->x, false) && sv_ok(g->y, false) && sv_ok(g->f, true)
             && g->mark < 3 && g->colour < POPUP_COLOURS;
    }
    return ok;
}

void stat_sheet_take(void) { sv = sv_read; }
void stat_sheet_reset(void) { sv = sv_new; }

//--- EACT3: the chart or the lists on an eActivity card ----------------------------------
#include "eact_live.h"
double gt_nice_scale(double v);
extern bool gt_sketch_off;
char const *const stat_live_names[STAT_LIVE_KINDS] = { "Bar Graph", "Pie Chart", "Histogram", "Broken Line Graph",
    "xy Line Graph", "Scatter Plot", "Box Plot", "Linear Regression Graph", "Normal Density Curve" };
static uint8_t const live_type[STAT_LIVE_KINDS] = { G_BAR, G_PIE, G_HIST, G_BROKEN, G_XYLINE, G_SCATTER, G_BOX, G_LINEAR, G_NORMAL };
static char const *const box_places[5] = { "min", "Q1", "Med", "Q3", "max" };

/* the strip's record read; without one, the app's own first state (not the last strip's) */
static void live_unpack(void)
{
    graphs[0] = (graph_t){ G_SCATTER, 0, 1, -1, 0, 1 };
    graphs[1] = graphs[2] = (graph_t){ G_NONE, 0, 1, -1, 0, 1 };
    hist_start = hist_width = 1;
    stat_unpack();
}
int stat_live_now(void)
{
    live_unpack();
    for(int i = 0; i < STAT_LIVE_KINDS; i++) if(live_type[i] == graphs[0].type) return i;
    return -1;
}
/* classes that fit the data: 5 to 10 of them, their ends round numbers */
static void live_classes(void)
{
    char const *why;
    int n = work_arrays() ? gather(graphs[0].x, -1, graphs[0].f, gx, gy, gf, &why) : 0;
    double lo = 1e300, hi = -1e300;
    for(int i = 0; i < n; i++) { if(gx[i] < lo) lo = gx[i]; if(gx[i] > hi) hi = gx[i]; }
    if(!n || !(hi > lo)) return;
    hist_width = gt_nice_scale((hi - lo) / 5 * 1.0001);
    hist_start = floor(lo / hist_width + 1e-9) * hist_width;
}
void stat_live_type(int kind)
{
    live_unpack();
    graphs[0].type = live_type[kind];
    if(graphs[0].type == G_BAR || graphs[0].type == G_PIE) graphs[1].type = graphs[2].type = G_NONE;
    for(int i = 1; i < 3; i++)
        if(graphs[i].type != G_NONE && graph_two(graphs[i].type) != graph_two(graphs[0].type)) graphs[i].type = G_NONE;
    if(graphs[0].type == G_HIST || graphs[0].type == G_BROKEN) live_classes();
    stat_pack();
}

static void live_at(livecard_t *l, int col, int row, double x, double y)
{
    if(l->n >= LIVE_PTS || col < 3 || col > FR_W - 6 || row < l->y0 || row >= l->y0 + l->h) return;
    l->px[l->n] = (int16_t)col; l->py[l->n] = (int16_t)row;
    l->x[l->n] = x; l->y[l->n++] = y;
}
/* where LEFT and RIGHT go on graph 1 */
static void live_places(livecard_t *l)
{
    graph_t const *g = &graphs[drawn];
    char const *why = NULL;
    int t = g->type, n = gather_g(g, &why);
    snprintf(l->xn, sizeof l->xn, "\x90=");
    snprintf(l->yn, sizeof l->yn, "y=");
    if(t == G_SCATTER || t == G_XYLINE) for(int i = 0; i < n; i++) live_at(l, gcol(gx[i]), grow(gy[i]), gx[i], gy[i]);
    else if(t == G_BAR) {
        snprintf(l->xn, sizeof l->xn, "Bar ");
        snprintf(l->yn, sizeof l->yn, "= ");
        for(int i = 0; i < n; i++) live_at(l, (gcol(i + 0.4) + gcol(i + 1.1)) / 2, grow(gx[i]), i + 1, gx[i]);
    }
    else if(t == G_PIE) {
        double sum = 0, at = 0;
        for(int i = 0; i < n; i++) sum += gx[i];
        snprintf(l->xn, sizeof l->xn, "Part ");
        snprintf(l->yn, sizeof l->yn, "= ");
        l->unit = '%';
        for(int i = 0; i < n && sum > 0; i++) {
            double a = 2 * DM_PI * (at + gx[i] / 2) / sum;
            at += gx[i];
            live_at(l, at_right(291) + (int)(pie_r * 0.8 * sin(a)), pie_y - (int)(pie_r * 0.8 * cos(a)), i + 1, 100 * gx[i] / sum);
        }
    }
    else if(t == G_HIST || t == G_BROKEN) {
        double cnt[64], top;
        int nc = classes(n, cnt, &top);
        snprintf(l->xn, sizeof l->xn, "From ");
        snprintf(l->yn, sizeof l->yn, "count ");
        for(int i = 0; i < nc; i++) live_at(l, gcol(hist_start + (i + 0.5) * hist_width), grow(cnt[i]), hist_start + i * hist_width, cnt[i]);
    }
    else if(t == G_BOX && sums(gx, gf, n, &one)) {
        double const v[5] = { one->min, one->q1, one->med, one->q3, one->max };
        l->label = box_places;
        snprintf(l->yn, sizeof l->yn, "= ");
        for(int i = 0; i < 5; i++) live_at(l, gcol(v[i]), BOX_ROW(69), i, v[i]);
        if(l->n < 5) l->n = 0;
    }
    else if(t == G_NORMAL && sums(gx, gf, n, &one) && one->sd > 0) {
        for(int c = GX0 + 3; c < GX1 - 3; c += 3) {
            double x = gt_clean(gt_col_x(c), gt_xmax - gt_xmin), u = (x - one->mean) / one->sd, y = exp(-u * u / 2) / (one->sd * sqrt(2 * DM_PI));
            live_at(l, c, grow(y), x, y);
        }
    }
    else if(t == G_LINEAR) {
        sm_reg_t r;
        if(sm_regress(REG_AXB, n, gx, gy, gf, &r))
            for(int c = GX0 + 3; c < GX1 - 3; c += 3) {
                double x = gt_clean(gt_col_x(c), gt_xmax - gt_xmin), y = sm_eval(REG_AXB, &r, x);
                live_at(l, c, grow(y), x, y);
            }
    }
    l->first = (int16_t)(t == G_NORMAL || t == G_LINEAR ? l->n / 2 : 0);
}

static void live_lists(livecard_t *l)
{
    int most = 0;
    for(int i = 0; i < NLIST && l->ncol < LIVE_COLS; i++) {
        int n = vars_list_len(i), c = l->ncol;
        if(!n) continue;
        double const *d = vars_list_data(i);
        list_name(i, l->head[c], sizeof l->head[c]);
        l->ccol[c] = OS_BLACK;
        for(int r = 0; r < n && r < LIVE_ROWS; r++) cell_text(d[r], l->cell[r][c], sizeof l->cell[r][c]);
        if(n > most) most = n;
        l->ncol++;
    }
    if(!most) { snprintf(l->why, sizeof l->why, "No data yet"); return; }
    l->kind = LIVE_TABLE;
    l->n = (int16_t)(most < LIVE_ROWS ? most : LIVE_ROWS);
    l->more = (int16_t)(most - l->n);
}

bool stat_live(livecard_t *l, int view)
{
    if(!work_arrays()) { snprintf(l->why, sizeof l->why, "Memory ERROR"); return false; }
    double const w[6] = { gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl };
    gt_setup_t const set = gt_set;
    int const kind0 = out_kind, fn0 = sg_fn, vw = set_v[SI_VIEWWIN], extra = st3_rg_extra;
    bool const sheet = sheet_mode, full = st3_full, fs = os_full_screen;
    sheet_mode = os_full_screen = false;
    st3_full = true;
    out_kind = O_GRAPH;
    sg_fn = st3_rg_extra = -1;
    set_v[SI_VIEWWIN] = 0;
    live_unpack();
    drawn = 0;
    while(drawn < 2 && graphs[drawn].type == G_NONE) drawn++;
    int const t = graphs[drawn].type;
    char const *why = NULL;
    int n = view == LV_TABLE || t == G_NONE ? 0 : gather_g(&graphs[drawn], &why);
    if(n && sg_auto()) {
        char a[12], b[12];
        list_name(graphs[drawn].x, a, sizeof a);
        list_name(graphs[drawn].y, b, sizeof b);
        l->colour = OS_BLACK;
        snprintf(l->text, sizeof l->text, "%s  %s%s%s", graph_short[t], a, graph_two(t) ? ", " : "", graph_two(t) ? b : "");
        l->kind = LIVE_PICTURE;
        l->h = LIVE_H;
        if(t == G_PIE) {
            l->y0 = 30;
            pie_r = LIVE_H / 2 - 3;
            pie_y = l->y0 + LIVE_H / 2;
            pie_step = n < 5 ? 21 : n == 5 ? 20 : 17;
            blank();
            plot_graph(&graphs[drawn]);
            live_places(l);
            pie_r = 0;
            pie_step = 21;
        }
        else {
            l->y0 = (int16_t)((GY0 + GY1 - LIVE_H) / 2);
            if(t == G_BAR) {
                double top = 0;
                for(int i = 0; i < n; i++) if(gx[i] > top) top = gx[i];
                /* the axis just over the bars' numbers, the tallest bar 80 rows; as many bars as there are */
                double unit = (top > 0 ? top : 1) / 80;
                gt_ymin = -unit * (GY1 - (at_bottom(174) - 2));
                gt_ymax = gt_ymin + unit * GH;
                gt_xmin = -0.1;
                gt_xmax = n < 6 ? 6.6 : n + 1.6;
                l->y0 = (int16_t)(at_bottom(174) + 18 - LIVE_H);
            }
            else if(t == G_BOX) {
                gt_ymin = -(GY1 - BOX_ROW(105));
                gt_ymax = gt_ymin + GH;
                gt_yscl = 0;
                l->y0 = (int16_t)BOX_ROW(24);
            }
            else {
                /* the data in 84 rows, the axis or the lowest point 16 over the picture's end */
                double d = (gt_ymax - gt_ymin) * 3 / 5, lo = gt_ymin + d / 3, unit = d / 84;
                gt_ymin = lo - unit * (GY1 - (l->y0 + LIVE_H - 16));
                gt_ymax = gt_ymin + unit * GH;
            }
            if(t != G_BOX) gt_yscl = gt_nice_scale((gt_ymax - gt_ymin) / GH * 34);
            gt_xscl = t == G_HIST || t == G_BROKEN ? hist_width : gt_nice_scale((gt_xmax - gt_xmin) / 9);
            sg_count++;
            sg_in();
            gt_graph_keep(false);
            gt_set.axes = GT_AXES_SCALE;
            gt_set.label = false;
            gt_set.with_table = false;
            gt_sketch_off = true;
            gt_draw_bare();
            gt_sketch_off = false;
            live_places(l);
            sg_out();
        }
    }
    else live_lists(l);
    if(l->kind == LIVE_TABLE && view == LV_PICTURE) {       /* the chart asked for can't be drawn: why, over the lists */
        char b[12];
        list_name(graphs[drawn].y, b, sizeof b);
        if(n) snprintf(l->text, sizeof l->text, "All the values are the same");
        else if(graph_two(t) && vars_list_len(graphs[drawn].x) != vars_list_len(graphs[drawn].y))
            snprintf(l->text, sizeof l->text, "%s needs %s too", graph_short[t], b);
        else snprintf(l->text, sizeof l->text, "%s", why ? why : "Lists");
    }
    else if(l->kind == LIVE_TABLE) snprintf(l->text, sizeof l->text, "Lists");
    out_kind = kind0; sg_fn = fn0; set_v[SI_VIEWWIN] = vw; st3_rg_extra = extra;
    sheet_mode = sheet; st3_full = full; os_full_screen = fs;
    gt_xmin = w[0]; gt_xmax = w[1]; gt_xscl = w[2]; gt_ymin = w[3]; gt_ymax = w[4]; gt_yscl = w[5];
    gt_set = set;
    stat_inited = false;            /* (the app reads its own record again) */
    return l->kind != LIVE_NONE;
}
