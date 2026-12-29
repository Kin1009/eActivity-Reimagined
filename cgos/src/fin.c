/* CG100+ (V110FIN): Financial (HOME badge F). The formulas are finmath.c's.

   Measured on OS 02.20 (scrape "Financial/", 87 frames; emulator): two tabs or three. Financial: the nine
   calculations in a list. Setup: the calculation's name (LEFT and RIGHT change it, OK lists them), "Solve for" and
   what is worked out (LEFT and RIGHT; OK works it out and lights its row), then the values, five in view. One value for each
   letter, shared by the nine. A key that types starts a value afresh, OK or EXE edits it with the cursor before it; EXE
   moves on. Dates open the Date dialog, Csh a list's number. TOOLS: Mode, Solve for, Display Memorandum (Bond), Graph Color.
   The next tab works the value out first, and shows the graph (Depreciation: the table, then the graph); Conversion,
   Cost/Sell/Margin and Days have none. The graph's only tool is Trace; BACK from it leaves the graph without its tab
   bar, BACK again goes to the tab before. */
#include "apps.h"
#include "catalog.h"
#include "conic.h"
#include "gt.h"
#include "settings.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"
#include "vars.h"
#include "inflate.h"
#include "matrix_ui.h"
#include "fin.h"
#include "country.h"
#include "fin_art.h"
#include "cards.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t const img_calc_status;

#define BLUE 0x001f
#define RED 0xf800
#define ROWS 5

bool eq_types_something(int k);         /* equation.c: a key that types */
bool stat_list_no(int *l, char const *title, void (*behind)(void));     /* stat.c */
extern bool stat_list_stay;

//--- the nine calculations ------------------------------------------------------------------

enum { R_NUM, R_RES, R_DATE, R_DRES, R_LIST, R_TEXT };
typedef struct { char label[6]; uint8_t kind, v; } frow_t;
typedef struct { char const *text, *name; uint8_t row; } fitem_t;        /* on Solve for's row, in Tools, the row it lights */
typedef struct { char const *title; uint8_t nrow, nitem; frow_t const *row; fitem_t const *item; } fmode_t;
#define NUM(l, x) { l, R_NUM, FV_ ## x }
#define RES(l, x) { l, R_RES, FV_ ## x }
#define SIG "\xE5\x51"

static frow_t const r_si[] = { NUM("n", n), NUM("I%", I), NUM("PV", PV), RES("SI", SI), RES("FV", FV) };
static frow_t const r_cmpd[] = { NUM("n", n), NUM("I%", I), NUM("PV", PV), NUM("PMT", PMT), NUM("FV", FV), NUM("P/Y", PY), NUM("C/Y", CY) };
static frow_t const r_cash[] = { NUM("I%", I), { "Csh", R_LIST, 0 }, RES("NPV", NPV), RES("IRR", IRR), RES("PBP", PBP), RES("NFV", NFV) };
static frow_t const r_amt[] = { NUM("PM1", PM1), NUM("PM2", PM2), NUM("n", n), NUM("I%", I), NUM("PV", PV), NUM("PMT", PMT), NUM("FV", FV),
    NUM("P/Y", PY), NUM("C/Y", CY), RES("BAL", BAL), RES("INT", INT), RES("PRN", PRN), RES(SIG "INT", SINT), RES(SIG "PRN", SPRN) };
static frow_t const r_cnvt[] = { NUM("n", n), NUM("EFF", EFF), NUM("APR", APR) };
static frow_t const r_cost[] = { NUM("Cst", CST), NUM("Sel", SEL), NUM("Mrg", MRG) };
static frow_t const r_days[] = { { "d1", R_DATE, FD_D1 }, { "d2", R_DATE, FD_D2 }, NUM("D", D), RES("d2-d1", DD),
    { "d1+D", R_DRES, FD_AFTER }, { "d1-D", R_DRES, FD_BEFORE } };
static frow_t const r_depr[] = { NUM("n", n), NUM("I%", I), NUM("PV", PV), NUM("FV", FV), NUM("j", J), NUM("Y-1", Y1), RES("FP", FP),
    RES("SYD", SYD), RES("DB", DB), RES("SL1", SL1), RES("SLj", SLJ), RES("SLk", SLK), { "", R_TEXT, 0 } };
static frow_t const r_bond[] = { { "d1", R_DATE, FD_B1 }, { "d2", R_DATE, FD_B2 }, NUM("RDV", RDV), NUM("CPN", CPN), NUM("PRC", PRC),
    NUM("YLD", YLD), RES("INT", BINT), RES("CST", BCST) };

static fitem_t const i_si[] = { { "SI", "Simple Interest", 3 }, { "FV (SI)", "Future Value (SI)", 4 } };
static fitem_t const i_cmpd[] = { { "n", "Number of Periods", 0 }, { "I%", "Annual Interest Rate", 1 }, { "PV", "Present Value", 2 },
    { "PMT", "Payment", 3 }, { "FV", "Future Value", 4 } };
static fitem_t const i_cash[] = { { "NPV", "Net Present Value", 2 }, { "IRR", "Internal Rate of Return", 3 }, { "PBP", "Payback Period", 4 },
    { "NFV", "Net Future Value", 5 } };
static fitem_t const i_amt[] = { { "BAL", "Balance", 9 }, { "INT", "Interest Portion", 10 }, { "PRN", "Principal Portion", 11 },
    { SIG "INT", "Total Interest", 12 }, { SIG "PRN", "Total Principal", 13 } };
static fitem_t const i_cnvt[] = { { "EFF", "Effective Interest Rate", 1 }, { "APR", "Annual Percent Rate", 2 } };
static fitem_t const i_cost[] = { { "Cst", "Cost Price", 0 }, { "Sel", "Selling Price", 1 }, { "Mrg", "Margin (%)", 2 } };
static fitem_t const i_days[] = { { "d2-d1", "Number of Days", 3 }, { "d1+D", "Days After", 4 }, { "d1-D", "Days Before", 5 } };
static fitem_t const i_depr[] = { { "SL", "Straight-Line", 9 }, { "FP", "Fixed Percent", 6 }, { "SYD", "Sum-of-the-Years'-Digits", 7 },
    { "DB", "Declining Balance", 8 }, { "I%", "Depreciation Rate (%)", 1 } };
static fitem_t const i_bond[] = { { "PRC", "Bond's Price", 4 }, { "YLD", "Yield to Maturity", 5 }, { "INT", "Accrued Interest", 6 },
    { "CST", "Dirty Price", 7 } };
#define N(a) (sizeof(a) / sizeof(a[0]))
#define MODE(t, x) { t, N(r_ ## x), N(i_ ## x), r_ ## x, i_ ## x }
static fmode_t const modes[FM_MODES] = { MODE("Simple Interest", si), MODE("Compound Interest", cmpd), MODE("Cash Flow", cash),
    MODE("Amortization", amt), MODE("Conversion", cnvt), MODE("Cost/Sell/Margin", cost), MODE("Days Calculation", days),
    MODE("Depreciation", depr), MODE("Bond Calculation", bond) };

static int tab;                         /* 0 Financial, 1 Setup, 2 Table (Depreciation), 3 Graph */
static int mode, ltop;
static int lmode;                      /* the list's own row (measured: < > and Mode in Setup leave it, and Setup opens at it again) */
static uint8_t item[FM_MODES];          /* each one's Solve for */
static int srow, stop_;                 /* Setup's lit row: -2 the name, -1 Solve for, 0.. a value; the first in view */
static int typing = -1;
static uint8_t cash_list;
static uint8_t colour = 1;              /* Graph Color: Blue */
static bool go_home;
static bool door;                       /* opened at a calculation from HOME's search: BACK in Setup leaves */
static int done = -1;                   /* the calculation whose answer is as its values are now: Show Working */

static void put(int x, int y, osfont_t f, uint16_t c, char const *s) { os_text(FR_X + x, FR_Y + y, f, c, s); }
static void box(int x0, int y0, int x1, int y1, uint16_t c) { drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c); }
static void px(int x, int y, uint16_t c) { if(x >= 0 && x < FR_W && y >= 0 && y < FR_H) dpixel(FR_X + x, FR_Y + y, c); }
static bool has_graph(int m) { return m != FM_CNVT && m != FM_COST && m != FM_DAYS; }
/* the tab bar with its last tab lit; no arrow at the left when a is the first */
static void tabs3(char const *a, char const *b)
{
    int y = at_bottom(193);
    conic_tabs(3);
    box(0, y - 1, FR_W - 1, y - 1, OS_WHITE);
    box(32, y + 2, 170, y + 19, OS_BLACK);
    box(212, y + 2, 340, y + 19, OS_WHITE);
    put(108 - os_text_width(OSF_MENU, a) / 2, y + 2, OSF_MENU, OS_WHITE, a);
    put(274 - os_text_width(OSF_MENU, b) / 2, y + 2, OSF_MENU, OS_BLACK, b);
    if(a[0] != 'F') return;
    box(0, y, 32, y + 21, OS_BLACK);
    box(0, y + 22, 30, y + 22, OS_BLACK);
    box(26, y, 26, y + 17, OS_WHITE);
    static uint8_t const bend[4][2] = { {27, 27}, {27, 28}, {28, 29}, {29, 31} };
    px(27, y + 17, OS_WHITE);
    for(int r = 0; r < 4; r++) box(bend[r][0], y + 18 + r, bend[r][1], y + 18 + r, OS_WHITE);
}
/* the text's characters (Casio's are one byte or two), in the language on show, with no spaces after it */
static int cells(char const *s)
{
    int n = 0, l = 1, m = 0;
    for(unsigned char const *q = (unsigned char const *)TR(s); *q; q += l) { math_cell(q, &l); n++; if(*q != ' ') m = n; }
    return m;
}

static void c_list_draw(void), c_draw(void), c_run(void);      /* fin_cards.inc: with the + on */

//--- the status bar -------------------------------------------------------------------------

/* the settings' marks, 32 x 12, from the OS: ->End, Bgn->, Annu, Semi, 365, 360 */
enum { MK_END, MK_BGN, MK_ANNU, MK_SEMI, MK_365, MK_360 };
static uint32_t const mark_bits[6][12] = {
    { 0x003f8006, 0x003f8006, 0x04300006, 0x06300006, 0x0730361e, 0x7fbf3f3e, 0x7fbf3b76, 0x07303366, 0x06303366, 0x04303376, 0x003fb33e, 0x003fb31e },
    { 0x7c000000, 0x7e000000, 0x67000010, 0x63000018, 0x673ed81c, 0x7e7efdfe, 0x7e66edfe, 0x6766cc1c, 0x637ecc18, 0x673ecc10, 0x7e06cc00, 0x7c7ecc00 },
    { 0x38000000, 0x38000000, 0x38000000, 0x38000000, 0x6cdcdcc6, 0x6cfefec6, 0x6ce6e6c6, 0x6cc6c6c6, 0xfec6c6c6, 0xfec6c6ce, 0xc6c6c6fe, 0xc6c6c676 },
    { 0x1f00000c, 0x3f80000c, 0x3180000c, 0x30000000, 0x381f3b9c, 0x1e3fbfdc, 0x0f31b6cc, 0x03bfb6cc, 0x01bfb6cc, 0x31b036cc, 0x3fbfb6de, 0x1f1fb6de },
    { 0x0703c7f0, 0x0f87e7f0, 0x1dce6600, 0x18cc0600, 0x01cf87c0, 0x078fc7e0, 0x078ee670, 0x01cc6030, 0x18cc6630, 0x1dcee770, 0x0f87c3e0, 0x070381c0 },
    { 0x0381e0e0, 0x07c3f1f0, 0x0ee733b8, 0x0c660318, 0x00e7c318, 0x03c7e318, 0x03c77318, 0x00e63318, 0x0c663318, 0x0ee773b8, 0x07c3e1f0, 0x0381c0e0 },
};
/* V200LANG: the marks that are words, which the OS changes in French alone: End, Beginning, Semi-annual (measured) */
static uint32_t const mark_fr[4][12] = {
    { 0x003f9800, 0x003f9800, 0x04301800, 0x06300000, 0x073038dc, 0x7fbf38fe, 0x7fbf18e6, 0x073018c6, 0x063018c6, 0x043018c6, 0x00303cc6, 0x00303cc6 },
    { 0x7c0cc000, 0x7e1cc000, 0x6718c010, 0x6300c018, 0x633cf01c, 0x637ef9fe, 0x6366ddfe, 0x637ecc1c, 0x637ecc18, 0x6760dc10, 0x7e7ef800, 0x7c3ef000 },
    { 0 },
    { 0x3e000000, 0x7f000000, 0x63000000, 0x60000000, 0x703cee3c, 0x3c7eff7e, 0x1e66db66, 0x077edb7e, 0x037edb7e, 0x6360db60, 0x7f7edb7e, 0x3e3edb3e },
};
static void mark(int x, int m)
{
    box(x + 1, 2, x + 32, 19, OS_WHITE);
    box(x, 3, x + 33, 18, OS_WHITE);
    box(x + 1, 3, x + 32, 18, OS_BLACK);
    uint32_t const *bits = lang_cur == LANG_FR && m <= MK_SEMI && m != MK_ANNU ? mark_fr[m] : mark_bits[m];
    if(bits == mark_bits[MK_BGN]) box(x + 10, 17, x + 14, 17, OS_WHITE);
    for(int r = 0; r < 12; r++) for(int i = 0; i < 32; i++) if(bits[r] >> (31 - i) & 1) px(x + 1 + i, 5 + r, OS_WHITE);
}
static void status(void)
{
    os_status(&img_calc_status);        /* (measured: Norm1, Fix, Sci and no more) */
    box(24, 1, 104, 21, OS_BLACK);
    box(163, 1, FR_W - 1, 21, OS_BLACK);
    if(!tab) return;
    if(mode == FM_SI || mode == FM_DAYS || mode == FM_BOND) mark(274, set_v[SI_DAYS] ? MK_360 : MK_365);
    if(mode == FM_BOND) mark(238, set_v[SI_INTEREST] ? MK_SEMI : MK_ANNU);
    if(mode == FM_CMPD || mode == FM_AMT) mark(274, set_v[SI_PAYMENT] ? MK_END : MK_BGN);
}

//--- the Financial tab ----------------------------------------------------------------------

static void lit(int y, int x1)
{
    box(0, y, x1, y + 23, OS_BLACK);
    theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 23);
}
/* a thumb on rows y0..y1, its ends one pixel narrower */
static void thumb(int y0, int y1)
{
    box(LIST_SB_X - 2, y0 + 1, LIST_SB_X, y1 - 1, OS_BLACK);
    px(LIST_SB_X - 1, y0, OS_BLACK);
    px(LIST_SB_X - 1, y1, OS_BLACK);
}

static void draw_list(void)
{
    if(os_extras) { c_list_draw(); return; }
    if(lmode < ltop) ltop = lmode;
    if(lmode > ltop + 5) ltop = lmode - 5;
    os_clear();
    status();
    put(0, 24, OSF_MATH, BLUE, "Financial");
    for(int k = ltop, y = 48; k < FM_MODES && page_row(y, 24, 48, TO_TABS); k++, y += 24, page_row_end()) {
        if(k == lmode) lit(y, at_right(377));
        put(18, y, OSF_MATH, k == lmode ? OS_WHITE : OS_BLACK, modes[k].title);
    }
    thumb(48 + 144 * ltop / FM_MODES, 47 + 144 * (ltop + 6) / FM_MODES);
    conic_tabs2(0, "Financial", "Setup");
}

static void list_tab(void)
{
    while(!go_home && !tab) {
        draw_list();
        dupdate();
        int k = key_wait();
        if(k == K_HOME || (k == K_BACK && os_from_search)) go_home = true;
        else if(k == K_UP) lmode = list_step(k, lmode, FM_MODES);
        else if(k == K_DOWN) lmode = list_step(k, lmode, FM_MODES);
        else if(k == K_PGUP) { lmode = lmode > 5 ? lmode - 5 : 0; page_on(k, lmode, FM_MODES); }      /* V200HOLD */
        else if(k == K_PGDOWN) { lmode = lmode < FM_MODES - 6 ? lmode + 5 : FM_MODES - 1; page_on(k, lmode, FM_MODES); }
        else if(k == K_OK || k == K_EXE || k == K_NEXTTAB) { mode = lmode; tab = 1; srow = -2; stop_ = 0; }
        else if(k == K_SETTINGS) {
            int n;
            uint8_t const *it = settings_items(SA_FIN, &n);
            settings_run(it, n, draw_list);
        }
        else if(k == K_SHIFT || k == K_ALPHA) keypad_type(&(cursor_t){ NULL, 0 }, k);
    }
}

//--- the Setup tab --------------------------------------------------------------------------

static void date_text(fdate_t d, char *t, int size)
{
    static char const wd[7][6] = { "(WED)", "(THU)", "(FRI)", "(SAT)", "(SUN)", "(MON)", "(TUE)" };
    snprintf(t, size, "%02d%s%02d%s%d%s%s", d.m, TR(LANG_ID(2623, "M")), d.d, TR(LANG_ID(2622, "D")), d.y, TR(LANG_ID(2625, "Y")),
             TR(wd[fin_day(d) % 7]));
}
/* t cut to n characters */
static void cut(char *t, int n)
{
    int l;
    while(*t && n-- > 0) { math_cell((unsigned char const *)t, &l); t += l; }
    *t = 0;
}

/* An amount as text (measured, whatever Display is). Plain from 0.01 up to six characters before the
   point: ten characters, the rest cut off; else 1.2345x10^06, six characters and the power. small
   (tables, Trace): rounded to ten digits, then six characters with the power among them, 1.23E6. */
static bool amount(double v, bool small, char *t)
{
    int sig = small ? 10 : 14, e = 0;
    if(!v) { strcpy(t, "0"); return false; }
    ev_num_text(v, sig, (char)0x87, t, 40);
    char *dot = strchr(t, '.');
    if(small && !strchr(t, 'E')) v = strtod(t[0] == (char)0x87 ? t + 1 : t, NULL) * (v < 0 ? -1 : 1);
    double a = fabs(v) * (1 + 1e-14);
    bool pow_ = a < 0.01 || a >= (v < 0 ? 1e5 : 1e6);
    int most = small ? 6 : 10;
    char x[12] = "";
    if(pow_) {
        e = (int)floor(log10(a));
        ev_num_text(v / pow(10, e), sig, (char)0x87, t, 40);
        if(small) snprintf(x, sizeof x, "\x0f%s%d", e < 0 ? "\x87" : "", abs(e));
        else {
            int d = abs(e);
            char const b[] = { (char)0xe6, (char)0xfc, (char)0xe6, (char)(e < 0 ? 0xfe : 0xfd), (char)0xe5, (char)(0xc0 + d / 10), (char)0xe5, (char)(0xc0 + d % 10), 0 };
            strcpy(x, b);
        }
        most = small ? 6 - (int)strlen(x) : 6;
        dot = strchr(t, '.');
    }
    if(dot) {
        int n = (int)strlen(t);
        if(n > most) n = most > dot - t ? most : (int)(dot - t);
        while(n > dot - t && t[n - 1] == '0') n--;
        if(t[n - 1] == '.') n--;
        t[n] = 0;
    }
    strcat(t, x);
    return pow_;
}
static void amount_draw(double v, int x, int y, uint16_t c, bool right)
{
    char t[48];
    if(!amount(v, false, t)) { put(right ? x - 18 * (int)strlen(t) : x, y, OSF_MATH, c, t); return; }
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t cur = { e, 0 };
    m2_insert_string(&cur, t);
    int w = 0, up, down;
    if(right) m2_measure(e, &w, &up, &down);
    m2_draw_color(e, x - w, y, c);
    m2_free(e);
}

/* < and > round a row: three pixels wide, 18 rows */
static void arrow(int x, int y, bool right, uint16_t c)
{
    for(int r = 0; r < 18; r++) {
        int k = r < 9 ? r : 17 - r, i = right ? x + k : x + 8 - k;
        box(i + (!k && right), y + r, i + 2 - (!k && !right), y + r, c);
    }
}

static void header(bool on)
{
    if(on) box(0, 24, at_right(377), 47, BLUE);
    uint16_t c = on ? OS_WHITE : BLUE;
    char const *t = modes[mode].title;
    put((at_right(378) - 18 * cells(t)) / 2, 24, OSF_MATH, c, t);
    arrow(4, 26, false, c);
    arrow(at_right(364), 26, true, c);
}

static void value(frow_t const *r, int x, int y, uint16_t fg, bool on)
{
    char t[24];
    if(r->kind == R_LIST) { snprintf(t, sizeof t, "%s%d", TR(LANG_ID(2590, "List")), cash_list + 1); os_text_raw(FR_X + x, FR_Y + y, OSF_MATH, fg, t); return; }
    bool days0 = r->kind == R_DRES && !fin_d[r->v].y;
    if(days0) { put(x, y, OSF_MATH, fg, "0"); return; }
    if(r->kind != R_DATE && r->kind != R_DRES) { amount_draw(fin_v[r->v], x, y, fg, false); return; }
    date_text(fin_d[r->v], t, sizeof t);
    int most = (on && r->kind == R_DATE ? at_right(366) - x : FR_W - x) / 18;          /* (measured: no part of a character) */
    cut(t, most);
    put(x, y, OSF_MATH, fg, t);
}

static void draw_setup(void)
{
    if(os_extras) { c_draw(); return; }
    static uint8_t const chev[10] = { 0xc0, 0xe0, 0x70, 0x38, 0x1c, 0x1c, 0x38, 0x70, 0xe0, 0xc0 };
    fmode_t const *m = &modes[mode];
    int n = m->nrow, at = typing >= 0 ? typing : srow;
    if(at < 0) stop_ = 0;
    else if(at < stop_) stop_ = at;
    else if(at > stop_ + ROWS - 1) stop_ = at - ROWS + 1;
    if(mode == FM_DEPR && at == n - 2) stop_ = n - ROWS;
    os_clear();
    status();
    keypad_mod_icon(FR_X + 16, FR_Y);
    header(srow == -2 && typing < 0);
    conic_pill(18, 48, 99, "Solve for", srow == -1 && typing < 0);
    int colon = (os_text_width(OSF_MENU, "Solve for") + 55) / 18 * 18;      /* V200LANG: the first cell clear of the button: 126 */
    put(colon, 48, OSF_MATH, OS_BLACK, ":");
    char const *t = m->item[item[mode]].text;
    arrow(colon + 22, 50, false, OS_BLACK);
    put(at_mid_x(252) - 252 + (252 + (colon - 126) / 2 - 9 * cells(t) + 17) / 18 * 18, 48, OSF_MATH, OS_BLACK, t);      /* (measured: on the grid of 18) */
    arrow(at_right(364), 50, true, OS_BLACK);
    int eq = mode == FM_DAYS ? 108 : 90;
    for(int i = stop_, y = 72; i < n && page_row(y, 24, 72, TO_TABS); i++, y += 24, page_row_end()) {
        frow_t const *r = &m->row[i];
        if(r->kind == R_TEXT) { put(18, y, OSF_MATH, OS_BLACK, "(k=n+1)"); page_row_end(); break; }
        bool on = i == srow && typing < 0;
        uint16_t fg = on ? OS_WHITE : OS_BLACK;
        if(on) lit(y, at_right(377));
        lang_last = true;
        put(18, y, OSF_MATH, fg, r->label[1] ? r->label : r->label[0] == 'D' ? LANG_ID(2622, "D") : r->label);
        lang_last = false;
        put(eq, y, OSF_MATH, fg, "=");
        if(i == typing) conic_edit_draw(eq + 18, y);
        else value(r, eq + 18, y, fg, on);
        if(on && r->kind == R_NUM) conic_mask(CM_PENCIL, at_right(362) - 362, y - 72, OS_WHITE);
        if(on && (r->kind == R_DATE || r->kind == R_LIST))
            for(int q = 0; q < 10; q++) for(int w = 0; w < 6; w++) if(chev[q] >> (7 - w) & 1) px(at_right(366) + w, y + 7 + q, OS_WHITE);
    }
    if(n > ROWS) thumb(72 + 120 * stop_ / n, 71 + 120 * (stop_ + ROWS) / n);
    if(has_graph(mode)) conic_tabs2(mode == FM_DEPR ? 1 : 2, "Setup", mode == FM_DEPR ? "Table" : "Graph");
    else tabs3("Financial", "Setup");
}

/* (measured: only these are checked as they are typed) */
static char const *check(double v)
{
    int i = modes[mode].row[srow].v;
    if(i != FV_PY && i != FV_CY && i != FV_D) return NULL;
    return v < 1 || v > 9999 ? "Out of Domain" : v != floor(v) ? "Input value must be integer" : NULL;
}
static void edit_row(int first)
{
    double *v = &fin_v[modes[mode].row[srow].v];
    typing = srow;
    conic_go_home = false;
    conic_dead = !os_extras;
    conic_check = check;
    bool ok = conic_edit(v, first, draw_setup);
    if(ok) done = -1;
    conic_dead = false;
    conic_check = NULL;
    typing = -1;
    if(conic_go_home) go_home = true;
    if(ok && v == &fin_v[FV_PY]) fin_v[FV_CY] = *v;      /* (measured, and in the manual) */
    if(ok && srow < modes[mode].nrow - 1) srow++;
}
static void edit_date(void)
{
    fdate_t *d = &fin_d[modes[mode].row[srow].v];
    int v[3] = { d->m, d->d, d->y };
    while(mat_ui_date(v, draw_setup)) {
        if(!fin_date_ok(v[2], v[0], v[1])) { popup_message("Invalid Setting", NULL, draw_setup); continue; }
        done = -1;
        *d = (fdate_t){ (int16_t)v[2], (uint8_t)v[0], (uint8_t)v[1] };
        srow++;
        return;
    }
}

static void take_settings(void)
{
    fin_begin = !set_v[SI_PAYMENT];
    fin_360 = set_v[SI_DAYS];
    fin_semi = set_v[SI_INTEREST];
    fin_strict = !os_extras;
    fin_ncf = vars_list_len(cash_list);
    fin_cf = fin_ncf ? vars_list_data(cash_list) : NULL;
}
static bool said(int e, void (*behind)(void))
{
    static char const *const t[] = { "", "Invalid Setting", "Out of Domain", "Input value must be integer", "No Data", "Math ERROR",
        "Iteration Limit", "Wrong argument size" };
    if(e) popup_message(t[e], e == FE_ORDER ? "relationship." : NULL, behind);
    return !e;
}
static bool solve(void)
{
    take_settings();
    bool ok = said(fin_solve(mode, item[mode]), draw_setup);
    done = ok ? mode : -1;
    return ok;
}

static bool scale(void);
static int trow, tcol, ttop;            /* the Table tab's lit cell, the first year in view */
static void mode_to(int m) { mode = m; stop_ = 0; }

static int pick_mode(char const *title)
{
    popitem_t o[FM_MODES];
    for(int i = 0; i < FM_MODES; i++) o[i] = (popitem_t){ i == 1 ? LANG_ID(2489, "Compound Interest") : i == FM_COST ? LANG_ID(2493, "Cost/Sell/Margin")
            : i == FM_BOND ? LANG_ID(2496, "Bond Calculation") : modes[i].title, NULL, POP_CHECK_ANY | (i == mode ? POP_CHECK : 0) };
    int c = popup_list(title, o, FM_MODES, 0, draw_setup);
    if(c < 0) { go_home |= popup_exit_key == K_HOME; return -1; }
    mode_to(c);
    srow = -2;
    return c;
}

static int swatch_row;
static void tools_art(int i, int y, bool sel)
{
    if(i == swatch_row) popup_swatch(at_mid_x(296), at_mid_y(y), popup_colours[colour % POPUP_COLOURS], sel ? OS_WHITE : OS_BLACK);
}
static void memo(void);
static void behind_tools(void);
/* Show Working's first line: the values as Setup has them */
static void show_work(void)
{
    char s[200] = "", t[40];
    fmode_t const *m = &modes[mode];
    int res = m->item[item[mode]].row;
    for(int i = 0; i < m->nrow; i++) {
        if(m->row[i].kind != R_NUM || i == res) continue;
        int v = m->row[i].v;
        if(mode == FM_CMPD && ((v == FV_PMT && !fin_v[v]) || (v >= FV_PY && fin_v[FV_PY] == 1 && fin_v[FV_CY] == 1))) continue;
        if(mode == FM_DEPR && (v == FV_I || v == FV_J)) continue;
        ev_num_text(fin_v[v], 10, (char)0x87, t, sizeof t);
        int n = (int)strlen(s);
        snprintf(s + n, sizeof s - n, "%s%s=%s", n ? ", " : "", m->row[i].label, t);
    }
    fin_work(m->title, s, mode, item[mode]);
}
static popitem_t tool[5];
static int ntool;
static void tools(void)
{
    static char const *const names[7] = { "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red", "\x03" "3Magenta", "\x03" "4Green",
        "\x03" "5Cyan", "\x03" "6Yellow" };
    int s = 0;
    while(!go_home) {
        fmode_t const *m = &modes[mode];
        ntool = 0;
        tool[ntool++] = (popitem_t){ "Mode", NULL, POP_CHEVRON };
        tool[ntool++] = (popitem_t){ "Solve for", NULL, POP_CHEVRON };
        if(mode == FM_BOND) tool[ntool++] = (popitem_t){ "Display Memorandum", NULL, 0 };
        swatch_row = ntool;
        tool[ntool++] = (popitem_t){ "Graph Color", NULL, POP_CHEVRON };
        /* CG100+: the method, when the answer shown is worked out from the values shown */
        bool work = os_extras && done == mode && fin_can_work(mode, item[mode]);
        if(work) tool[ntool++] = (popitem_t){ "Show Working", NULL, 0 };
        popup_art = tools_art;
        s = popup_list("Tools", tool, ntool, s, draw_setup);
        popup_art = NULL;
        if(s < 0) { go_home |= popup_exit_key == K_HOME; return; }
        popitem_t o[7];
        if(s == 0) { if(pick_mode("Tools > Mode") >= 0) return; }
        else if(s == 1) {
            for(int i = 0; i < m->nitem; i++) o[i] = (popitem_t){ m->item[i].name, NULL, POP_CHECK_ANY | (i == item[mode] ? POP_CHECK : 0) };
            int c = popup_list("Tools > Solve for", o, m->nitem, 0, draw_setup);
            if(c < 0) { go_home |= popup_exit_key == K_HOME; continue; }
            if(item[mode] != c) done = -1;
            item[mode] = (uint8_t)c;
            return;
        }
        else if(s == swatch_row) {
            for(int i = 0; i < 7; i++) o[i] = (popitem_t){ names[i], NULL, POP_CHECK_ANY | (i == colour ? POP_CHECK : 0) };
            int c = popup_list("Tools > Graph Color", o, 7, 0, draw_setup);
            if(c < 0) go_home |= popup_exit_key == K_HOME;
            else colour = (uint8_t)c;
        }
        else if(work && s == ntool - 1) { show_work(); return; }
        else {
            fbond_t b;
            take_settings();
            int no = fin_bond(&b);          /* (the memorandum says it in its own words: measured) */
            if(said(no == FE_ORDER ? FE_SETTING : no, behind_tools)) { memo(); return; }
        }
    }
}
static void behind_tools(void)
{
    popup_art = tools_art;
    popup_draw("Tools", tool, ntool, 2, draw_setup);
    popup_art = NULL;
}

/* the rows a row's UP and DOWN stop at: not the text under SLk */
static int last_row(void) { return modes[mode].nrow - 1 - (mode == FM_DEPR); }

static void setup_tab(void)
{
    while(!go_home && tab == 1) {
        draw_setup();
        dupdate();
        fmode_t const *m = &modes[mode];
        if(srow >= 0 && m->row[srow].kind == R_NUM) clip_offer_num(fin_v[m->row[srow].v]);      /* SHIFT 0: Copy, as in every app */
        int k = key_wait(), last = last_row();
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        int kind = srow >= 0 ? m->row[srow].kind : -1;
        /* (measured: CATALOG and VARIABLE are dead in this app; CG100+ opens them) */
        if(kind == R_NUM && ((field_popup_key(k) && os_extras) || eq_types_something(k))) { edit_row(k); continue; }
        keypad_mod_clear();
        bool ok = k == K_OK || k == K_EXE;
        if(k == K_HOME) go_home = true;
        else if(k == K_UP || k == K_DOWN) srow = list_step(k, srow + 2, last + 3) - 2;       /* V200HOLD: rows -2 to last */
        else if(k == K_PGUP) srow = srow >= 0 ? -1 : -2;
        else if(k == K_PGDOWN) {        /* the page's last row, then five more */
            int end = stop_ + ROWS - 1;
            srow = srow < 0 ? srow + 1 : srow < end ? end : srow + ROWS;
            if(srow > last) srow = last;
        }
        else if(k == K_BACK && door && os_from_search) go_home = true;
        else if(k == K_BACK || k == K_PREVTAB) { tab = 0; door = false; }
        else if(k == K_NEXTTAB) {
            if(has_graph(mode) && !(mode == FM_DEPR && item[mode] == 4) && solve() && scale()) { tab = mode == FM_DEPR ? 2 : 3; trow = tcol = ttop = 0; }
        }
        else if(k == K_TOOLS) tools();
        else if(k == K_SETTINGS) {
            int n;
            uint8_t const *it = settings_items(SA_FIN, &n);
            settings_run(it, n, draw_setup);
            done = -1;
        }
        else if(srow == -2) {
            if(k == K_LEFT) mode_to((mode + FM_MODES - 1) % FM_MODES);
            else if(k == K_RIGHT) mode_to((mode + 1) % FM_MODES);
            else if(ok) pick_mode("Mode");
        }
        else if(srow == -1) {
            uint8_t *i = &item[mode];
            if(k == K_LEFT) *i = (uint8_t)((*i + m->nitem - 1) % m->nitem);
            else if(k == K_RIGHT) *i = (uint8_t)((*i + 1) % m->nitem);
            else if(ok && solve()) srow = m->item[*i].row;
        }
        else if(kind == R_NUM && (ok || k == K_RIGHT)) edit_row(-1);
        else if(kind == R_DATE && (ok || k == K_RIGHT)) edit_date();
        else if(kind == R_LIST && (ok || k == K_RIGHT)) {
            int l = cash_list;
            m2_no_box = stat_list_stay = true;
            if(stat_list_no(&l, "Select List No.", draw_setup)) { cash_list = (uint8_t)l; srow++; }
            m2_no_box = stat_list_stay = false;
        }
    }
}

//--- the Bond memorandum --------------------------------------------------------------------

static uint8_t *memo_art;
static int coupon = -1;                 /* the payment day shown, or -1: the numbers */
static fbond_t bond;
static void draw_memo(void)
{
    char t[32];
    os_clear();
    status();
    header(false);
    if(coupon >= 0) {
        gt_status_prompt(coupon < bond.n - 1 ? "[OK]: Next CPD" : "");
        date_text(fin_coupon(coupon), t, sizeof t);
        put(0, 48, OSF_MATH, OS_BLACK, "CPD");
        put(72, 48, OSF_MATH, OS_BLACK, "=");
        put(90, 48, OSF_MATH, OS_BLACK, t);
    }
    else {
        static char const *const l[5] = { "PRD", "N", "A", "B", "D" };
        int32_t const v[5] = { bond.prd, bond.n, bond.a, bond.b, bond.d };
        for(int i = 0; i < 5; i++) {
            snprintf(t, sizeof t, "=%d", (int)v[i]);
            put(0, 48 + 24 * i, OSF_MATH, OS_BLACK, l[i]);
            put(72, 48 + 24 * i, OSF_MATH, OS_BLACK, t);
        }
        if(memo_art) for(int y = 0; y < FIN_MEMO_H; y++) for(int x = 0; x < FIN_MEMO_W; x++) {
            int c = memo_art[y * FIN_MEMO_W + x];
            if(c) px(at_right(178) + x, 52 + y, fin_memo_pal[c]);
        }
    }
    conic_tabs2(2, "Setup", "Graph");
}
static void memo(void)
{
    static popitem_t const it[1] = { { "Show Coupon Payment Day", NULL, 0 } };
    fin_bond(&bond);
    memo_art = malloc(FIN_MEMO_W * FIN_MEMO_H);
    if(memo_art && zinflate_packed(memo_art, FIN_MEMO_W * FIN_MEMO_H, fin_memo_z, fin_memo_zlen) < 0) { free(memo_art); memo_art = NULL; }
    coupon = -1;
    while(!go_home) {
        draw_memo();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) go_home = true;
        else if(k == K_BACK) { if(coupon < 0) break; coupon = -1; }
        else if((k == K_OK || k == K_EXE) && coupon >= 0 && coupon < bond.n - 1) coupon++;
        else if(k == K_TOOLS && coupon < 0 && popup_list("Tools", it, 1, 0, draw_memo) == 0) coupon = 0;
    }
    free(memo_art);
    memo_art = NULL;
}

//--- the Depreciation table -----------------------------------------------------------------

static int dep_kind(void) { return item[FM_DEPR]; }
static void draw_table(void)
{
    static char const *const h[4] = { "SL", "FP", "SYD", "DB" };
    int n = fin_dep_rows(), k = dep_kind();
    if(trow < ttop) ttop = trow;
    if(trow > ttop + 3) ttop = trow - 3;
    os_clear();
    status();
    header(false);
    char t[48];
    double big = 0;
    bool err = false;
    uint16_t const col[3] = { OS_BLACK, RED, BLUE };
    for(int c = 0; c < 3; c++) {
        char const *s = c == 0 ? "j" : c == 1 ? h[k] : "RDV";
        int x0 = 48 + 84 * c;
        put(x0 + 36 - os_text_width(OSF_MENU, s) / 2, 48, OSF_MENU, col[c], s);
        box(x0, 66, x0 + 69, 66, BLUE);
    }
    int shown = n - ttop < 4 ? n - ttop : 4;
    for(int r = 0; r < shown; r++) {
        double v[3] = { ttop + r + 1, 0, 0 };
        bool ok = fin_dep(k, ttop + r + 1, &v[1], &v[2]);
        for(int c = 0; c < 3; c++) {
            int x0 = 48 + 84 * c, y = 78 + 24 * r;
            bool on = ttop + r == trow && c == tcol;
            if(ok || !c) amount(v[c], true, t); else strcpy(t, "ERROR");
            if(on) {
                box(x0, y - 3, x0 + 71, y + 17, col[c]);
                big = v[c]; err = !ok && c;
            }
            put(x0 + 72 - os_text_width(OSF_MENU, t), y, OSF_MENU, on ? OS_WHITE : col[c], t);
        }
    }
    int last = 78 + 24 * (shown - 1) + (ttop + 4 < n ? 11 : 12);
    box(36, 78, 36, last, BLUE);
    box(297, 78, 297, last, BLUE);
    if(!ttop) { box(36, 78, 42, 78, BLUE); box(291, 78, 297, 78, BLUE); }
    if(ttop + 4 >= n) { box(36, last, 42, last, BLUE); box(291, last, 297, last, BLUE); }
    if(err) put(at_right(378) - 18 * 5, at_bottom(168), OSF_MATH, OS_BLACK, "ERROR");
    else {
        amount_draw(big, at_right(378), at_bottom(168), OS_BLACK, true);
        clip_offer_num(big);
    }
    conic_tabs2(2, "Table", "Graph");
}
static void table_tab(void)
{
    while(!go_home && tab == 2) {
        take_settings();
        draw_table();
        dupdate();
        int k = key_wait(), n = fin_dep_rows(), at = trow * 3 + tcol;
        if(k == K_HOME) go_home = true;
        else if(k == K_BACK || k == K_PREVTAB) tab = os_extras ? 4 : 1;
        else if(k == K_NEXTTAB || k == K_OK || k == K_EXE) tab = 3;
        else if(k == K_UP) trow = list_step(k, trow, n);
        else if(k == K_DOWN) trow = list_step(k, trow, n);
        else if(k == K_LEFT || k == K_RIGHT) { at = (at + (k == K_LEFT ? 3 * n - 1 : 1)) % (3 * n); trow = at / 3; tcol = at % 3; }
    }
}

//--- the graph ------------------------------------------------------------------------------

/* the plot: columns 3 to 381, rows 27 to 213 (Full Screen: to the frame's edges) */
#define PL 3
#define PR at_right(381)
#define PT 27
#define PB at_bottom(213)
static bool full;                       /* no tab bar */
static int trace = -1;                  /* the point traced, or -1 */
static uint16_t ink;

static int gx(double u) { return (int)floor(PL + (PR - PL) * u + 0.5); }
static double gmax;                     /* the largest amount: up to the plot's edge */
static int from(int y0, double h) { return y0 - (h < 0 ? -1 : 1) * (int)floor(fmin(fabs(h), 1e6) + 0.5); }     /* h rows above row y0 */
static int gy(double v) { return from((PT + PB) / 2, gmax ? (PB - PT) / 2.0 * v / gmax : 0); }
static void clip_box(int x0, int y0, int x1, int y1, uint16_t c)
{
    if(x0 < PL) x0 = PL;
    if(x1 > PR) x1 = PR;
    if(y0 < PT) y0 = PT;
    if(y1 > PB) y1 = PB;
    if(x0 <= x1 && y0 <= y1) box(x0, y0, x1, y1, c);
}
static void vline(int x, int y0, int y1, uint16_t c) { clip_box(x - 1, y0 < y1 ? y0 - 1 : y1 - 1, x + 1, (y0 < y1 ? y1 : y0) + 1, c); }
static void axis(int y) { clip_box(PL, y - 1, PR, y + 1, OS_BLACK); }
/* the red square round an amount */
static void square(int x, int y)
{
    clip_box(x - 4, y - 4, x + 4, y - 3, RED); clip_box(x - 4, y + 3, x + 4, y + 4, RED);
    clip_box(x - 4, y - 4, x - 3, y + 4, RED); clip_box(x + 3, y - 4, x + 4, y + 4, RED);
}

/* point i of Trace: where, and its lines (the letter, the amount): 1 or 3; the count of points */
static int ticks(void) { double n = floor(fin_v[FV_n]); return n < 1 ? 1 : n > 5000 ? 5000 : (int)n; }
static double tick(int k) { int m = ticks(); return m == 1 ? 1 : (fin_v[FV_n] - (m - 1 - k + fin_begin)) / fin_v[FV_n]; }
typedef struct { int x, y, n; char const *l[3]; double v[3]; } fpoint_t;
static fbond_t gb;
static double dep_max(void) { return fabs(fin_v[FV_PV]) > 0 ? fin_v[FV_PV] : 1; }
/* (fitted to 185 frames of the OS, all to the pixel: from -0.3696 of the largest amount up to it) */
static int dep_y(double v) { return (int)floor(PB - (0.3696 + v / dep_max()) * (PB - PT) / 1.3696 + 0.5); }
static int points(int i, fpoint_t *p)
{
    double n = fin_v[FV_n];
    fpoint_t q = { 0 };
    int count = 0;
    #define ONE(name, val, ux, uy) (q = (fpoint_t){ ux, uy, 1, { name }, { val } })
    if(mode == FM_SI) {
        double si = item[mode] ? fin_v[FV_FV] + fin_v[FV_PV] : fin_v[FV_SI], fv = si - fin_v[FV_PV];
        count = 3;
        if(i == 0) ONE("PV", fin_v[FV_PV], gx(0), gy(fin_v[FV_PV]));
        if(i == 1) ONE("SI", si, gx(1), gy(si));
        if(i == 2) ONE("FV", fv, gx(1), gy(fv));
    }
    if(mode == FM_CMPD) {
        /* (measured: whole payments back from the end; Trace has the first one only) */
        count = 3;
        if(i == 0) ONE("PV", fin_v[FV_PV], gx(0), gy(fin_v[FV_PV]));
        if(i == 1) ONE("PMT", fin_v[FV_PMT], gx(tick(0)), gy(fin_v[FV_PMT]));
        if(i == 2) ONE("FV", fin_v[FV_FV], gx(1), gy(fin_v[FV_FV]));
    }
    if(mode == FM_CASH) {
        count = fin_ncf;
        if(i < count) ONE("CF", fin_cf[i], gx(count > 1 ? (double)i / (count - 1) : 0), gy(fin_cf[i]));
    }
    if(mode == FM_AMT) {
        count = (int)floor(n);
        double in, pr;
        fin_payment(i + 1, &in, &pr);
        double pmt = fin_v[FV_PMT];
        double up = pmt ? fabs(in / pmt) : 0;
        q = (fpoint_t){ gx((double)(i + 1) / count), PB - (int)floor((PB - PT) * (up > 99 ? 99 : up) + 0.5), 3, { "n", "INT", "PRN" }, { i + 1, in, pr } };
    }
    if(mode == FM_DEPR) {
        static char const *const h[4] = { "SL", "FP", "SYD", "DB" };
        double c, r;
        count = fin_dep_rows();
        fin_dep(dep_kind(), i + 1, &c, &r);
        q = (fpoint_t){ gx((i + 1) / (1.1 * count)), dep_y(c), 3, { "n", "RD", h[dep_kind()] }, { i + 1, r, c } };
    }
    if(mode == FM_BOND) {
        double rdv = fin_v[FV_RDV], prc = fabs(fin_v[FV_PRC]), s = (PB - PT) / (1.1 * rdv + 1.286 * prc), top = PT + 1.1 * rdv * s;
        double w = 375.0 / 378;
        #define AT(h) (int)floor(top - (h) * s + 0.5)
        count = 3;
        if(i == 0) ONE("PRC", fin_v[FV_PRC], gx(gb.a ? w / 2 / gb.n : 0), AT(-prc));
        else if(i == 1) ONE("CPN", fin_v[FV_CPN], gx(w * 1 / gb.n), AT(rdv / (gb.n + 2)));
        else ONE("RDV", rdv, gx(w), AT(rdv));
    }
    if(p) *p = q;
    return count;
}

/* the largest amount on the graph; false: all are 0 */
static bool scale(void)
{
    gmax = 0;
    double n0 = fin_v[FV_n];
    if((mode == FM_SI && !n0) || (mode == FM_CMPD && n0 <= 0) || (mode == FM_AMT && (n0 < 1 || !fin_v[FV_PMT]))) {
        popup_message("Range ERROR", NULL, draw_setup);
        return false;
    }
    if(mode > FM_CASH) return true;
    fpoint_t p;
    int n = points(0, NULL);
    for(int i = 0; i < n; i++) {
        points(i, &p);
        double v = fabs(p.v[0]);
        if(v > gmax) gmax = v;
    }
    if(gmax) return true;
    popup_message("Range ERROR", NULL, draw_setup);
    return false;
}

static void plot(void)
{
    int n = points(0, NULL), mid = (PT + PB) / 2;
    fpoint_t p;
    if(mode <= FM_CASH) {
        axis(mid);
        for(int i = 0; i < n; i++) {
            points(i, &p);
            vline(p.x, mid, p.y, ink);
            for(int k = 1, x = p.x; mode == FM_CMPD && i == 1 && k < ticks(); k++) {
                int x1 = gx(tick(k));
                if(x1 != x) vline(x1, mid, p.y, ink);
                x = x1;
            }
        }
    }
    else if(mode == FM_AMT) {
        clip_box(PL, PT, PL + 1, PB, OS_BLACK);
        clip_box(PL, PT, PR, PT + 1, OS_BLACK);
        clip_box(PL, PB - 1, PR, PB, OS_BLACK);
        int y = -1;
        for(int i = 0; i < n; i++) {
            points(i, &p);
            /* (measured: a point some 1000 rows up is drawn at the one before's height: with Beginning, at the foot) */
            if(os_extras || p.y > PB - 900) y = p.y;
            clip_box(p.x, y, p.x, y, ink);
        }
    }
    else if(mode == FM_DEPR) {
        int y0 = dep_y(0);
        clip_box(PL, PT, PL + 1, PB, OS_BLACK);
        axis(y0);
        for(int i = 0; i < n; i++) {
            points(i, &p);
            if(i < fin_v[FV_n]) vline(p.x, y0, dep_y(p.v[1]), ink);      /* (measured: also at 0; not the part year after year n) */
            square(p.x, p.y);
        }
    }
    else {
        double rdv = fin_v[FV_RDV], s = (PB - PT) / (1.1 * rdv + 1.286 * fabs(fin_v[FV_PRC]));
        int y0 = (int)floor(PT + 1.1 * rdv * s + 0.5);
        axis(y0);
        points(1, &p);
        int yc = p.y;
        points(0, &p); vline(p.x, y0, p.y, ink);
        for(int k = 1; k <= gb.n; k++) {
            int x = PL + (int)floor((PR - PL - 3.0) * k / gb.n + 0.5);
            if(k < gb.n) { vline(x, y0, yc, ink); square(x, yc); }
        }
        points(2, &p); vline(p.x, y0, p.y, ink); square(p.x, yc);
    }
}

static void readout(int eq, int y, char const *l, double v)
{
    char t[56], n[48];
    amount(v, true, n);
    snprintf(t, sizeof t, "%s=%s", l, n);
    int w = os_text_width(OSF_MENU, l);
    gt_readout(eq - w, y, OS_BLACK, t);
}

static void draw_graph(void)
{
    os_clear();
    status();
    ink = popup_colours[colour % POPUP_COLOURS];
    plot();
    if(set_v[SI_LABEL]) {
        gt_readout(15, 75, OS_BLACK, "CASH");
        gt_readout(at_right(321), 153, OS_BLACK, "TIME");
    }
    if(trace >= 0) {
        fpoint_t p;
        points(trace, &p);
        int y = at_bottom(198);
        if(p.n == 1) readout(48, y, p.l[0], p.v[0]);
        else {
            bool d = mode == FM_DEPR;
            readout(48, d ? y : y - 21, p.l[0], p.v[0]);
            readout(d ? 240 : 48, d ? y - 21 : y, p.l[1], p.v[1]);
            readout(240, y, p.l[2], p.v[2]);
        }
        gt_pointer(p.x, p.y, 0xf81f);
        box(0, 23, PL - 1, FR_H - 1, OS_WHITE);         /* (measured: no pointer outside the plot) */
        if(PR + 1 < FR_W) box(PR + 1, 23, FR_W - 1, FR_H - 1, OS_WHITE);
        box(0, 23, FR_W - 1, PT - 1, OS_WHITE);
        box(0, PB + 1, FR_W - 1, FR_H - 1, OS_WHITE);
    }
    else if(full) gt_full_marks();
    else tabs3(mode == FM_DEPR ? "Table" : os_extras ? "Answer" : "Setup", "Graph");
}

static void graph_tab(void)
{
    static popitem_t const it[1] = { { "Trace", NULL, 0 } };
    take_settings();
    if(mode == FM_BOND) fin_bond(&gb);
    scale();
    while(!go_home && tab == 3) {
        draw_graph();
        dupdate();
        int k = key_wait(), n = points(0, NULL);
        if(k == K_HOME) go_home = true;
        else if(trace >= 0) {
            if(k == K_LEFT) trace = (trace + n - 1) % n;
            else if(k == K_RIGHT) trace = (trace + 1) % n;
            else if(k == K_BACK) { trace = -1; full = true; }
        }
        else if(k == K_SHIFT && os_shift_unused) { keypad_mod_clear(); full = true; }
        /* (measured: every key with nothing to do here takes the tab bar away; PAGE UP brings it back) */
        else if(k == K_SHIFT || k == K_ALPHA) keypad_type(&(cursor_t){ NULL, 0 }, k);
        else if(keypad_mod() == 1) { keypad_mod_clear(); full = true; }          /* (SHIFT and a key) */
        else if(k == K_BACK || k == K_PREVTAB) { tab = mode == FM_DEPR ? 2 : os_extras ? 4 : 1; full = false; }
        else if(k == K_PGUP) full = false;
        else if(k == K_TOOLS) {
            if(popup_list("Tools", it, 1, 0, draw_graph) == 0) trace = 0;
            else { go_home |= popup_exit_key == K_HOME; full = true; }
        }
        else if(k != K_NEXTTAB) full = true;
    }
}

#include "fin_cards.inc"

//--- the record and the app -----------------------------------------------------------------

#define FN_STATE 1
static void fn_pack(void)
{
    vpack_t w;
    vp_begin(&w, FN_STATE);
    vp_u8(&w, tab ? 1 : 0); vp_u8(&w, mode); vp_u8(&w, colour); vp_u8(&w, cash_list);
    vp_bytes(&w, item, sizeof item);
    vp_bytes(&w, fin_v, sizeof fin_v);
    vp_bytes(&w, fin_d, sizeof fin_d);
    vp_end(&w, VA_APP_FIN);
}
static void fn_unpack(void)
{
    vread_t r;
    if(!vr_begin(&r, VA_APP_FIN, FN_STATE)) return;
    int t = vr_u8(&r), m = vr_u8(&r), c = vr_u8(&r), l = vr_u8(&r);
    uint8_t it[FM_MODES];
    double v[FV_COUNT];
    fdate_t d[FD_COUNT];
    bool ok = t < 2 && m < FM_MODES && c < POPUP_COLOURS && l < 26 && vr_bytes(&r, it, sizeof it) && vr_bytes(&r, v, sizeof v)
        && vr_bytes(&r, d, sizeof d) && vr_done(&r);
    for(int i = 0; ok && i < FM_MODES; i++) ok = it[i] < modes[i].nitem;
    for(int i = 0; ok && i < FV_COUNT; i++) ok = isfinite(v[i]);
    for(int i = 0; ok && i < FD_COUNT; i++) ok = !d[i].y || fin_date_ok(d[i].y, d[i].m, d[i].d);
    if(!ok) return;
    tab = t; mode = lmode = m; colour = (uint8_t)c; cash_list = (uint8_t)l;
    memcpy(item, it, sizeof item);
    memcpy(fin_v, v, sizeof fin_v);
    memcpy(fin_d, d, sizeof fin_d);
    srow = -2;
}

static int preset = -1;
void fin_preset(int m) { preset = m; }
os_next_t fin_main(void)
{
    static bool inited;
    key_wait_release();
    if(!inited) { inited = true; srow = -2; if(os_extras) item[FM_CMPD] = 4; fn_unpack(); }      /* (cards: the end amount, till another is chosen) */
    vars_app_hook(fn_pack);
    door = preset >= 0;
    if(door) { tab = 1; mode = lmode = preset; srow = -2; stop_ = 0; }
    preset = -1;
    if(!os_extras && tab > 3) tab = 1;      /* (the + was put off on one of the cards) */
    done = -1;
    go_home = false;
    if(!conic_open()) { popup_message("Memory ERROR", NULL, NULL); return GO_HOME; }
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    popup_bar_short = true;                 /* (measured: every list of the app) */
    while(!go_home) {
        if(os_extras && tab != 2 && tab != 3) c_run();
        else if(tab == 0) list_tab();
        else if(tab == 1) setup_tab();
        else if(tab == 2) table_tab();
        else graph_tab();
    }
    popup_whole_frame = whole;
    popup_bar_short = false;
    conic_close();
    return GO_HOME;
}
