/* CG100+ (V1DB): Database > Fundamental Physical Constants, as OS 02.20.

   Measured on the fx-CG100 emulator with Casio's own OS 02.20 (tests/v1db_ref):
   - The categories: "Physical Constants" in blue (maths font, y 23), six rows of
     24 px from y 48 (Universal ... My Drawer) at x 18, a chevron at the right; the
     lit row black. OK or RIGHT opens one; BACK goes back to Database's menu.
   - A category: its name in blue; a row per constant: the symbol (the OS's own,
     assets/db/csym.png), "=" at x 72 and the value from x 90 in the maths font;
     the lit row black with the "..." badge at x 356; 7 rows, then it scrolls a row
     at a time (UP on the first goes to the last); a scrollbar past 7.
     The value: 10 significant digits (Norm 1: ᴇ from 1E10 and below 0.01), cut to
     13 characters, its last zeros dropped (6.62607015ᴇ-34 is "6.6260701ᴇ-34").
   - OK or TOOLS > Description: the constant's dialog (the OS's own text,
     assets/db/cdNN.png) with ① OK; OK, EXE or BACK closes it.
   - TOOLS: Edit, Store Const. as Variable, Description, Store in My Drawer,
     Initialize > (Selected Constant, All: "Initialize All?"). My Drawer's: Store
     Const. as Variable, Description, Delete > (Selected Constant, All: "Delete All?").
   - Edit (RIGHT, TOOLS > Edit, or a digit, which starts a new value): the row
     unlit, the cursor in the value; OK stores it (15 digits kept; "5+" Syntax
     ERROR), BACK leaves it as it was.
   - Store Const. as Variable: "Store Alpha Mem." with [A~Z]:, alpha lock on; a
     letter then OK stores the value in that letter.
   - Store in My Drawer: "Complete!". My Drawer lists them in the order stored;
     "No Data" when empty.
   The values edited and My Drawer stay (CG100P.VAR, VA_APP_DB). The 39 values are
   CODATA 2022's, as the OS has them. */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "vars.h"
#include "eqapp.h"
#include "eval.h"
#include "db_assets.h"
#include "database.h"
#include "homesearch.h"   /* V110SEARCH */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_sys_status, img_mod_alock;

#define NCONST 39
#define BLUE 0x001f

static char const *const defaults[NCONST] = {
    "299792458", "1.25663706127e-6", "8.8541878188e-12", "376.730313412", "6.67430e-11", "6.62607015e-34",
    "1.054571817e-34", "2.176434e-8", "1.616255e-35", "5.391247e-44",
    "1.602176634e-19", "2.067833848e-15", "7.748091729e-5", "483597.8484e9", "25812.80745", "9.2740100657e-24",
    "5.0507837393e-27",
    "7.2973525643e-3", "10973731.568157", "5.29177210544e-11", "9.1093837139e-31", "-9.2847646917e-24",
    "1.883531627e-28", "-4.49044830e-26", "3.16754e-27", "1.67262192595e-27", "1.41060679545e-26",
    "1.67492750056e-27", "-9.6623653e-27",
    "6.02214076e23", "1.66053906892e-27", "96485.33212", "8.314462618", "1.380649e-23", "22.71095464e-3",
    "5.670374419e-8",
    "483597.9e9", "25812.807", "9.80665",
};
static int const cat_first[6] = { 0, 10, 17, 29, 36, 39 };
static char const *const cat_names[6] = { "Universal", "Electromagnetic", "Atomic & Nuclear", "Physico-Chemical",
                                          "Adopted Values", "My Drawer" };
/* Catalog labels are text, not cropped pixels.  '_' and '^' are laid out as
   real subscript/superscript glyphs by catalog.c. */
static char const *const const_symbols[NCONST] = {
    "c", "mu_0", "epsilon_0", "Z_0", "G", "h", "hbar", "l_P", "l_P", "t_P",
    "e", "Phi_0", "G_0", "K_J", "R_K", "mu_B", "mu_N",
    "alpha", "R_inf", "a_0", "m_e", "mu_e", "m_mu", "mu_mu", "m_tau", "m_p",
    "mu_p", "m_n", "mu_n", "N_A", "m_u", "F", "R", "k", "V_m", "sigma",
    "K_90", "R_K90", "g_n"
};

static double *value;           /* NCONST (on the heap: the giac build's static RAM is full) */
static uint8_t edited[NCONST / 8 + 1];
static int8_t drawer[NCONST];
static int ndrawer;
static bool loaded;

static double def_value(int i) { return strtod(defaults[i], NULL); }

/* V1CONST: the (possibly edited) value, for Catalog > Sci Constants: insert it directly */
static void load(void);
double db_const_value(int i)
{
    if(i < 0 || i >= NCONST) return 0;
    load();
    return value[i];
}

char const *db_const_symbol(int i)
{
    return i >= 0 && i < NCONST ? const_symbols[i] : "";
}

/* SCSYM: the OS's picture of each symbol (csym.png, 72 x 24 a row) as 24 rows of bits, bit 63 the
   picture's column 0, for Catalog > Sci Constants and the maths line; the picture is let go after */
static uint64_t *masks;             /* NCONST x 24 (on the heap) */
static uint8_t mask_w[NCONST];
int db_const_mask(int i, uint64_t const **rows)
{
    if(i < 0 || i >= NCONST) return 0;
    if(!masks) {
        int w, h;
        uint16_t const *p = db_img(DBI_CSYM, &w, &h);
        uint64_t *m = p ? malloc(NCONST * 24 * sizeof *m) : NULL;
        if(!m) return 0;
        for(int k = 0; k < NCONST; k++) {
            int right = 0;
            for(int r = 0; r < 24; r++) {
                uint64_t b = 0;
                for(int c = 0; c < 64 && c < w; c++)
                    if(p[(24 * k + r) * w + c] != OS_WHITE) { b |= (uint64_t)1 << (63 - c); if(c > right) right = c; }
                m[24 * k + r] = b;
            }
            mask_w[k] = (uint8_t)(right + 4);       /* (c: 18, as a character of the maths font) */
        }
        masks = m;
        db_img_drop(DBI_CSYM);
    }
    *rows = masks + 24 * i;
    return mask_w[i];
}

/* SCSYM: the value as the evaluator reads it, with its brackets: (1.602176634*10^(-19)) */
void db_const_ascii(int i, char *out, int size)
{
    char t[32];
    snprintf(t, sizeof t, "%.15g", db_const_value(i));
    char *e = strchr(t, 'e');
    if(e) { *e = 0; snprintf(out, size, "(%s*10^(%d))", t, atoi(e + 1)); }
    else snprintf(out, size, "(%s)", t);
}

static void pack(void)
{
    vpack_t w;
    vp_begin(&w, 1);
    int n = 0;
    for(int i = 0; i < NCONST; i++) if(edited[i / 8] >> (i % 8) & 1) n++;
    vp_u8(&w, n);
    for(int i = 0; i < NCONST; i++) if(edited[i / 8] >> (i % 8) & 1) { vp_u8(&w, i); vp_d(&w, value[i]); }
    vp_u8(&w, ndrawer);
    for(int i = 0; i < ndrawer; i++) vp_u8(&w, drawer[i]);
    db_table_pack(&w);
    vp_end(&w, VA_APP_DB);
}

static void load(void)
{
    if(loaded) return;
    if(!value) value = malloc(NCONST * sizeof *value);
    if(!value) return;
    loaded = true;
    for(int i = 0; i < NCONST; i++) value[i] = def_value(i);
    memset(edited, 0, sizeof edited);
    ndrawer = 0;
    vread_t r;
    if(!vr_begin(&r, VA_APP_DB, 1)) { db_table_commit(false); return; }
    double v[NCONST];
    uint8_t e[sizeof edited] = { 0 };
    int8_t d[NCONST];
    for(int i = 0; i < NCONST; i++) v[i] = value[i];
    int n = vr_u8(&r);
    for(int k = 0; k < n && k < NCONST; k++) {
        int i = vr_u8(&r);
        double x = vr_d(&r);
        if(i < 0 || i >= NCONST) r.bad = true;
        else { v[i] = x; e[i / 8] |= 1 << (i % 8); }
    }
    int nd = vr_u8(&r);
    for(int k = 0; k < nd && k < NCONST; k++) {
        d[k] = (int8_t)vr_u8(&r);
        if(d[k] < 0 || d[k] >= NCONST) r.bad = true;
    }
    db_table_read(&r);
    if(!vr_done(&r) || nd > NCONST) { db_table_commit(false); return; }
    db_table_commit(true);
    memcpy(value, v, NCONST * sizeof *value);
    memcpy(edited, e, sizeof edited);
    memcpy(drawer, d, nd);
    ndrawer = nd;
}

static void changed(void) { pack(); vars_touch(); }
void db_load(void) { load(); vars_app_hook(pack); }
void db_changed(void) { changed(); }

/* the value as the list shows it (Casio text, the maths font's ᴇ) */
void db_value_text(double x, char *out, int size)
{
    char s[40];
    if(x == 0) { snprintf(out, size, "0"); return; }
    double a = fabs(x);
    bool sci = a >= 1e10 || a < 0.01;
    int ex = 0;
    if(sci) {
        snprintf(s, sizeof s, "%.9e", x);
        char *e = strchr(s, 'e');
        ex = atoi(e + 1);
        *e = 0;
    }
    else {
        /* 10 significant digits */
        int digits = (int)floor(log10(a)) + 1;
        int dec = 10 - (digits > 0 ? digits : 0);   /* (0.0227109546: 10 decimals, measured) */
        if(dec < 0) dec = 0;
        char f[8];                          /* (no "%.*f" in the calculator's printf) */
        snprintf(f, sizeof f, "%%.%df", dec);
        snprintf(s, sizeof s, f, x);
        /* (printf's rounding can make 999.99... into 1000.0: still 10 digits shown below) */
    }
    char ep[8] = "";
    if(sci) snprintf(ep, sizeof ep, "%d", ex);
    int room = 13 - (sci ? 1 + (int)strlen(ep) : 0);
    int n = (int)strlen(s);
    if(n > room) n = room;
    s[n] = 0;
    if(strchr(s, '.')) {
        while(n > 0 && s[n - 1] == '0') s[--n] = 0;
        if(n > 0 && s[n - 1] == '.') s[--n] = 0;
    }
    int o = 0;
    for(int i = 0; s[i] && o < size - 2; i++) out[o++] = s[i] == '-' ? (char)0x87 : s[i];
    if(sci) {
        out[o++] = 0x0f;
        for(int i = 0; ep[i] && o < size - 2; i++) out[o++] = ep[i] == '-' ? (char)0x87 : ep[i];
    }
    out[o] = 0;
}

//--- Drawing --------------------------------------------------------------------------

static int cat, sel, top, nrows;
static int8_t rows_of[NCONST];       /* the constants of the open category */
static char editbuf[40];
static int editlen, editpos;
static bool editing, nocursor;          /* (no cursor behind an error: measured) */

static void sym(int i, int y, bool lit)
{
    int w, h;
    uint16_t const *p = db_img(DBI_CSYM, &w, &h);
    if(!p) return;
    for(int r = 0; r < 24 && FR_Y + y + r < DHEIGHT; r++) for(int c = 0; c < 72; c++) {
        uint16_t v = p[(24 * i + r) * w + c];
        if(lit) v = v == OS_WHITE ? OS_BLACK : OS_WHITE;
        gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + c] = v;
    }
}

/* V110LEARN: shared with dblearn.c (database.h) */
void db_title(char const *t)
{
    os_status(&img_sys_status);
    eq_title(t);
}

static void lit_bar(int y)
{
    drect(FR_X, FR_Y + y, FR_X + list_end(nrows > 7), FR_Y + y + 23, OS_BLACK);       /* V101FIX */
    theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(nrows > 7), FR_Y + y + 23);
}
void db_lit_bar(int y)          /* V110LEARN: a row of a list without a scrollbar */
{
    drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
    theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
}

/* the chevron (measured: 10 rows from 7 down, 3 px strokes at x 366) */
void db_chevron(int y, uint16_t fg)
{
    static uint8_t const cs[10] = { 0, 0, 1, 2, 3, 3, 2, 1, 0, 0 }, cl[10] = { 2, 3, 3, 3, 3, 3, 3, 3, 3, 2 };
    for(int k = 0; k < 10; k++) {
        int x = FR_X + at_right(366) + cs[k];
        drect(x, FR_Y + y + 7 + k, x + cl[k] - 1, FR_Y + y + 7 + k, fg);
    }
}

void db_badge_at(int x, int y)
{
    /* the "..." badge (from the OS's lit row: 17x17 at x 360, 3 px down) */
    static char const *const b[17] = {
        "######.....######",
        "####.........####",
        "##.............##",
        "##.............##",
        "#...............#",
        "#...............#",
        ".................",
        "..###..###..###..",
        "..###..###..###..",
        "..###..###..###..",
        ".................",
        "#...............#",
        "#...............#",
        "##.............##",
        "##.............##",
        "####.........####",
        "######.....######",
    };
    for(int r = 0; r < 17; r++) for(int c = 0; c < 17; c++)
        if(b[r][c] == '.') gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + x + c] = OS_WHITE;
}

static void badge(int y) { db_badge_at(at_right(360), y + 3); }

static void scrollbar(int n, int first)
{
    if(n <= 7) return;
    int track = 168 + FR_DB;
    int t = 48 + track * first / n, b = 48 + track * (first + 7) / n - 1, x = FR_X + LIST_SB_X;
    drect(x, FR_Y + t, x, FR_Y + b, OS_BLACK);
    drect(x - 1, FR_Y + t + 1, x - 1, FR_Y + b - 1, OS_BLACK);
    drect(x + 1, FR_Y + t + 1, x + 1, FR_Y + b - 1, OS_BLACK);
}

static void draw_list(void)
{
    os_clear();
    static char const *const title[6] = { LANG_ID(3464, "Universal"), LANG_ID(3465, "Electromagnetic"), LANG_ID(3466, "Atomic & Nuclear"),
        LANG_ID(3467, "Physico-Chemical"), LANG_ID(3468, "Adopted Values"), LANG_ID(3469, "My Drawer") };
    db_title(title[cat]);
    if(!nrows) {
        /* (on the maths font's columns: measured in six languages) */
        os_text(FR_X + at_mid_x(18 * ((22 - os_text_width(OSF_MATH, "No Data") / 18) / 2)), FR_Y + 96, OSF_MATH, OS_BLACK, "No Data");
        return;
    }
    for(int r = 0, y = 48; r < nrows - top && page_row(y, 24, 48, TO_PAGE); r++, y += 24, page_row_end()) {
        int i = rows_of[top + r];
        bool lit = top + r == sel && !editing;
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        if(lit) lit_bar(y);
        sym(i, y, lit);
        os_text(FR_X + 72, FR_Y + y, OSF_MATH, fg, "=");
        if(editing && top + r == sel) {
            char t[44];
            memcpy(t, editbuf, editlen);
            t[editlen] = 0;
            os_text(FR_X + 90, FR_Y + y, OSF_MATH, OS_BLACK, t);
            t[editpos] = 0;
            int cx = FR_X + 90 + os_text_width(OSF_MATH, t);
            if(!nocursor) drect(cx, FR_Y + y, cx + 2, FR_Y + y + 21, OS_BLACK);
            continue;
        }
        char v[40];
        db_value_text(value[i], v, sizeof v);
        os_text(FR_X + 90, FR_Y + y, OSF_MATH, fg, v);
        if(lit) badge(y);
    }
    scrollbar(nrows, top);
}

static void draw_cats(void)
{
    os_clear();
    db_title("Physical Constants");
    for(int r = 0; r < 6; r++) {
        int y = 48 + 24 * r;
        bool lit = r == cat;
        if(lit) lit_bar(y);
        menu_number(y, 24, r, lit);
        os_text(FR_X + MENU_X, FR_Y + y, OSF_MATH, lit ? OS_WHITE : OS_BLACK, cat_names[r]);
        db_chevron(y, lit ? OS_WHITE : OS_BLACK);
    }
}

//--- Dialogs --------------------------------------------------------------------------

/* V200LANG: a constant's picture (DBI_CD00 + i, at 29, 49) has its name on one or two lines, its formula, "Symbol:" and
   "Unit:", 18 rows each: the name in the language, the formula on the line it then has, the signs after their word. The
   OS has three texts to a constant, one after the other; an empty one takes no line */
static void description_words(int i)
{
    enum { X = 43, Y = 60, SX = 14, SY = 11, H = 18 };
    int w, h, n = 0, src = 0;
    uint16_t const *p = db_img(DBI_CD00 + i, &w, &h);
    char const *const first = "speed of light in vacuum";
    if(!p || !lang_after(first, 3 * i)) return;
    drect(FR_X + X, FR_Y + Y, FR_X + X + w - SX - 4, FR_Y + Y + 5 * H - 1, OS_WHITE);
    for(int k = 0; k < 3; k++) {
        char const *t = lang_after(first, 3 * i + k), *en = lang_english();
        bool drawn = en && !strcmp(en, " ") && t && !*t;        /* (a formula drawn after a space, or after none) */
        if(drawn) db_blit_rect(DBI_CD00 + i, X, Y + H * n, SX + 4, SY + H * src, w - SX - 7, H);
        else if(t && *t && strcmp(t, en)) os_text_raw(FR_X + X, FR_Y + Y + 1 + H * n, OSF_MENU, OS_BLACK, t);
        else if(t && *t) db_blit_rect(DBI_CD00 + i, X, Y + H * n, SX, SY + H * src, w - SX - 3, H);
        if(drawn || (t && *t)) n++;
        if(en && *en) src++;
    }
    if(src < 3 && n == src) db_blit_rect(DBI_CD00 + i, X, Y + H * n, SX, SY + H * src, w - SX - 3, H * (3 - n));     /* (drawn: a root) */
    static char const *const word[2] = { "Symbol:", "Unit:" };
    for(int k = 0; k < 2; k++) {
        int y = Y + H * (3 + k), we = os_text_raw_width(OSF_MENU, word[k]);
        os_text(FR_X + X, FR_Y + y + 1, OSF_MENU, OS_BLACK, word[k]);
        db_blit_rect(DBI_CD00 + i, X + os_text_width(OSF_MENU, word[k]), y, SX + we, SY + H * (3 + k), w - SX - we - 40, H);
    }
    lang_word(FR_X + 67, FR_Y + 160, -1, OSF_MENU, "OK", OS_BLACK, OS_WHITE);
}

static void describe(int i)
{
    draw_list();
    popup_dim();
    db_panel(DBI_CDLG, 26, 46);
    db_over(DBI_CD00 + i, 29, 49);
    if(lang_cur) description_words(i);
    dupdate();
    key_wait_release();
    while(1) {
        int k = key_wait();
        if(k == K_OK || k == K_EXE || k == K_BACK || k == K_1 || k == K_AC || k == K_HOME) break;
    }
    db_img_drop(DBI_CD00 + i);
    key_wait_release();
}

char db_letter_of(int k)
{
    static int const keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS,
        K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(int i = 0; i < 26; i++) if(keys[i] == k) return (char)('A' + i);
    return 0;
}

/* "Store Alpha Mem." / "[A~Z]:": the letter, or 0 */
char db_ask_letter(void (*behind)(void))
{
    char c = 0;
    key_wait_release();
    os_mod_own = true;
    while(1) {
        behind();
        popup_dim();
        dsubimage(FR_X + 16, FR_Y, &img_mod_alock, 0, 0, 23, 23, DIMAGE_NONE);
        db_panel(DBI_CSTORE, 26, 46);
        if(lang_cur) lang_word(FR_X + 48, FR_Y + 67, -1, OSF_MENU, LANG_ID(3099, "Store Alpha Mem."), OS_WHITE, OS_BLACK);
        if(c) {
            char t[2] = { c, 0 };
            os_text(OS_X + 306, OS_Y + 144, OSF_MATH, OS_BLACK, t);
        }
        int cx = OS_X + 306 + (c ? 18 : 0);
        drect(cx, OS_Y + 144, cx + 2, OS_Y + 165, OS_BLACK);
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME) { c = 0; break; }
        if((k == K_OK || k == K_EXE) && c) break;
        if(k == K_DEL) c = 0;
        char l = db_letter_of(k);
        if(l) c = l;
    }
    os_mod_own = false;
    key_wait_release();
    return c;
}

static int menu(char const *t, char const *const *items, int n, unsigned chev)
{
    popitem_t it[6];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ items[i], NULL, (chev >> i) & 1 ? POP_CHEVRON : 0 };
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list(t, it, n, 0, draw_list);
    popup_whole_frame = whole;
    return r;
}

static bool ask(char const *q)
{
    static char const *const ok[2] = { "OK", "Cancel" };
    int keep = popup_ask_title_y;
    popup_ask_title_y = 49;             /* measured: as Graph&Table's */
    int r = popup_ask(q, ok, 2, draw_list);
    popup_ask_title_y = keep;
    return r == 0;
}

static void build_rows(void)
{
    nrows = 0;
    if(cat == 5) for(int k = 0; k < ndrawer; k++) rows_of[nrows++] = drawer[k];
    else for(int i = cat_first[cat]; i < cat_first[cat + 1]; i++) rows_of[nrows++] = i;
    if(sel >= nrows) sel = nrows ? nrows - 1 : 0;
    if(sel < top) top = sel;
    if(sel >= top + 7) top = sel - 6;
    if(top < 0) top = 0;
}

/* the edit line -> a number (false: the error shown) */
static bool edit_value(double *out)
{
    char ascii[96];
    int o = 0;
    for(int i = 0; i < editlen && o < 80; i++) {
        uint8_t c = (uint8_t)editbuf[i];
        char const *t = c == 0x0f ? "*10^" : c == 0x87 ? "-" : c == 0xa9 ? "*" : c == 0xb9 ? "/" : NULL;
        if(t) { int n = (int)strlen(t); memcpy(ascii + o, t, n); o += n; }
        else ascii[o++] = (char)c;
    }
    ascii[o] = 0;
    double v;
    if(!o || !ev_value(ascii, &v)) { nocursor = true; popup_message("Syntax ERROR", NULL, draw_list); nocursor = false; return false; }
    if(!isfinite(v)) { nocursor = true; popup_message("Math ERROR", NULL, draw_list); nocursor = false; return false; }
    *out = v;
    return true;
}

static uint8_t key_char(int k)
{
    static int const digit[10] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    for(int i = 0; i < 10; i++) if(k == digit[i]) return (uint8_t)('0' + i);
    switch(k) {
    case K_DOT: return '.';
    case K_EXP10: return 0x0f;
    case K_PLUS: return '+';
    case K_MINUS: return '-';
    case K_MUL: return 0xa9;
    case K_DIV: return 0xb9;
    case K_LPAR: return '(';
    case K_RPAR: return ')';
    }
    return 0;
}

/* edit the lit constant (first: a key typed that starts a new value, else 0) */
static void edit(int i, uint8_t first)
{
    editing = true;
    if(first) { editbuf[0] = (char)first; editlen = 1; editpos = 1; }
    else {
        char v[40];
        db_value_text(value[i], v, sizeof v);
        editlen = (int)strlen(v);
        memcpy(editbuf, v, editlen);
        editpos = 0;
    }
    while(1) {
        draw_list();
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_OK || k == K_EXE) {
            double v;
            if(edit_value(&v)) {
                value[i] = v;
                edited[i / 8] |= 1 << (i % 8);
                changed();
                break;
            }
            continue;
        }
        if(k == K_LEFT && editpos > 0) editpos--;
        else if(k == K_RIGHT && editpos < editlen) editpos++;
        else if(k == K_DEL && editpos > 0) { memmove(editbuf + editpos - 1, editbuf + editpos, editlen - editpos); editlen--; editpos--; }
        else if(k == K_AC) { editlen = editpos = 0; }
        else {
            uint8_t c = key_char(k);
            if(c && editlen < 30) {
                memmove(editbuf + editpos + 1, editbuf + editpos, editlen - editpos);
                editbuf[editpos++] = (char)c;
                editlen++;
            }
        }
    }
    editing = false;
    key_wait_release();
}

static void tools(void)
{
    if(!nrows) return;
    int i = rows_of[sel];
    if(cat == 5) {
        static char const *const t[3] = { "Store Const. as Variable", "Description", "Delete" };
        int r = menu("Tools", t, 3, 4);
        if(r == 0) { char c = db_ask_letter(draw_list); if(c) vars_set_alpha_d(c - 'A', value[i]); }
        if(r == 1) describe(i);
        if(r == 2) {
            static char const *const d[2] = { LANG_ID(3479, "Selected Constant"), "All" };
            int s = menu("Tools > Delete", d, 2, 0);
            if(s == 0) {
                memmove(drawer + sel, drawer + sel + 1, ndrawer - sel - 1);
                ndrawer--;
                changed();
            }
            if(s == 1 && ask("Delete All?")) { ndrawer = 0; changed(); }
        }
        return;
    }
    static char const *const t[5] = { "Edit", "Store Const. as Variable", "Description", "Store in My Drawer", "Initialize" };
    int r = menu("Tools", t, 5, 16);
    if(r == 0) edit(i, 0);
    if(r == 1) { char c = db_ask_letter(draw_list); if(c) vars_set_alpha_d(c - 'A', value[i]); }
    if(r == 2) describe(i);
    if(r == 3) {
        bool there = false;
        for(int k = 0; k < ndrawer; k++) if(drawer[k] == i) there = true;
        if(!there && ndrawer < NCONST) { drawer[ndrawer++] = (int8_t)i; changed(); }
        popup_complete("Complete!", draw_list);
    }
    if(r == 4) {
        static char const *const t2[2] = { LANG_ID(3475, "Selected Constant"), "All" };
        int s = menu("Tools > Initialize", t2, 2, 0);
        if(s == 0) { value[i] = def_value(i); edited[i / 8] &= ~(1 << (i % 8)); changed(); }
        if(s == 1 && ask("Initialize All?")) {
            for(int k = 0; k < NCONST; k++) value[k] = def_value(k);
            memset(edited, 0, sizeof edited);
            changed();
        }
    }
}

/* a category's list: true for HOME */
static int open_at = -1;        /* V110SEARCH: the row lit first (db_const_open) */
static bool in_list;            /* V110AUDITMATHS: HOME left it here (db_resume) */
static bool list_run(bool resume)
{
    if(!resume) {
        sel = open_at >= 0 ? open_at : 0;
        top = sel >= 7 ? sel - 6 : 0;
    }
    open_at = -1;
    in_list = true;
    while(1) {
        build_rows();
        draw_list();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return true;
        if(k == K_BACK) { in_list = false; return false; }
        if(!nrows) continue;
        if(k == K_UP) sel = list_step(k, sel, nrows);
        if(k == K_DOWN) sel = list_step(k, sel, nrows);
        sel = list_page(k, sel, top, 7, nrows);
        if(k == K_OK || k == K_EXE) describe(rows_of[sel]);
        if(k == K_TOOLS) tools();
        if(cat != 5 && k == K_RIGHT) edit(rows_of[sel], 0);
        if(cat != 5) {
            uint8_t c = key_char(k);
            if(c && ((c >= '0' && c <= '9') || c == '.')) edit(rows_of[sel], c);
        }
    }
}

/* V110SEARCH: HOME's search: constant i lit in its category's list; BACK leaves (true: HOME) */
static int open_one = -1;
bool db_const_open(int i) { open_one = i; return db_const_run(); }

bool db_const_run(void)
{
    int one = open_one;
    open_one = -1;
    load();
    if(!value) return false;
    vars_app_hook(pack);
    bool resume = db_resume;
    db_resume = false;
    if(!resume) cat = 0;
    key_wait_release();
    if(one >= 0 && one < NCONST) {          /* V110SEARCH */
        while(cat < 4 && one >= cat_first[cat + 1]) cat++;
        open_at = one - cat_first[cat];
        return list_run(false);
    }
    if(resume && in_list && list_run(true)) return true;
    in_list = false;
    while(1) {
        draw_cats();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return true;
        if(k == K_BACK) return false;
        if(k == K_UP) cat = list_step(k, cat, 6);
        if(k == K_DOWN) cat = list_step(k, cat, 6);
        cat = list_page(k, cat, 0, 6, 6);
        int at = menu_num_key(k, 6);
        if(at >= 0) cat = at;
        if(at >= 0 || k == K_OK || k == K_RIGHT || k == K_EXE) {
            if(list_run(false)) return true;
            key_wait_release();
        }
    }
}
