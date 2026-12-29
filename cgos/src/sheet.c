/* CG100+ (V101SHEET, 1.0.1): the Spreadsheet app (HOME badge B), built as CG100+'s other apps
   are (Graph&Table, Equation, Memory): its own screens, Casio's popups, TOOLS and Settings, its state
   and cells saved in CG100P.VAR. The cells and formulas are sheet_calc.c's.

   Measured on OS 02.20 (scrape "Spreadsheet/...", tests/v101sheet_ref from the emulator):
   - Grid: the header row y 24-45 (line 46), five rows y 47 + 24k (23 high, line under each), the row
     numbers x 1-45 (line 46), four columns x 47 + 84k (83 wide, line after each). Headers light blue
     (#94CEFF), the cursor's row and column dark blue (#006DE6) with white writing; header lines
     #738194, the cells' #838183. The top left cell holds the file's name as far as it fits (SHEE).
   - The cursor: a 3-pixel black frame over the cell's own lines. SHIFT 0 starts a range: its cells
     and frame thicker, the edit box shows A1:B2. LEFT from column A takes the whole row (A1:Z1), UP
     from row 1 the whole column (A1:A999), both: every cell (the edit box shows the file's name).
   - The edit box (y 168, maths font): the cell's content right-aligned (Settings > Edit Box Shows:
     the formula or its value); while typing, the line from the left with its cursor.
   - EXE (or OK) on the grid without typing: the Setup tab, as NEXTTAB. DEL empties the cell, AC asks
     "Delete All?". A typed cell moves the cursor down (Settings > Cursor Moves: or right).
   - TOOLS: Fill, Sequence, Copy & Paste, Cut & Paste, Edit >, Delete >, Insert >, Clear >, File >,
     CSV >, View Window, Color, Memory >, Recalculate. Copy/Cut & Paste: "[OK]: Paste" over the
     status bar; OK pastes and moves on, BACK ends it.
   - Setup: "Select Type" (the Select Type: popup opens on entering the tab). */
#include "theme.h"
#include "menuanim.h"
#include "apps.h"
#include "sheet.h"
#include "catalog.h"
#include "eqapp.h"
#include "settings.h"
#include "csvio.h"
#include "gt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_sheet_status, img_sheet_tabs, img_calc_status_deg, img_calc_status_gra;
bool keypad_type(cursor_t *c, int k);
extern bool keypad_flat;         /* V101SHEET2: calc.c: x² and ^ as characters */
int keypad_mod(void);

#define HDR_BG   0x967F         /* #94CEFF */
#define HDR_SEL  0x037C         /* #006DE6 */
#define HDR_LINE 0x7412         /* #738194 */
#define GRID     0x8410         /* #838183 */
#define VCOLS 4
#define VROWS 5
#define CW 84
#define RH 24
#define X0 47
#define Y0 47

/* V101SHEET2: TOOLS > File. The open sheet's name; the other sheets (files[]) keep their cells
   packed as CG100P.VAR keeps them, all in the app's record */
#define SH_NAME 8
#define SH_FILES 16
static char file_name[SH_NAME + 1] = "SHEET";
typedef struct { char name[SH_NAME + 1]; uint8_t *blob; uint32_t n; } sfile_t;
static sfile_t files[SH_FILES];
static int nfiles;

static int cc, cr;              /* the cursor: column (-1: the row header), row (-1: the column header) */
static int left, top;           /* the first column and row in view */
static bool hide_here;          /* draw_typing_still: the cursor's cell left out */
static bool ranging;            /* SHIFT 0: a range from (ac, ar) to the cursor */
static int ac, ar;
static int tab;                 /* 0 Spreadsheet, 1 Setup */
static bool go_home;
static int pasting;             /* 1 Copy & Paste, 2 Cut & Paste */
static int sc0, sr0, sc1, sr1;  /* the cells copied or cut */
static sh_cell_t *clip;         /* their copies */
static int nclip;

//--- Cell colours (V101SHEET2: TOOLS > Color) ---------------------------------------------------

/* Measured (OS 02.20, cgemu): Color Select has Char Color (8 colours, Black first), Area Color (the
   same, White the default) and Paint Style (Normal, Lighter the default: every other pixel of the
   area colour). Each choice is put on the selected cells at once and Color Select stays open on
   its row; BACK leaves it. Clear > Format (and All) take the colours off again. Empty cells keep
   their colours. */
#define C_WHITE 7
typedef struct { uint16_t at; uint8_t ch, area, light; } sfmt_t;
static sfmt_t *fmt;
static int nfmt, capfmt;

static sfmt_t const fmt_none = { 0, 0, C_WHITE, 1 };
static sfmt_t const *fmt_at(int c, int r)
{
    for(int i = 0; i < nfmt; i++) if(fmt[i].at == SH_AT(c, r)) return &fmt[i];
    return NULL;
}
static uint16_t colour_of(int k) { return k == C_WHITE ? OS_WHITE : popup_colours[k % POPUP_COLOURS]; }

/* what = 0 char colour, 1 area colour, 2 paint style */
static void fmt_set(int c, int r, int what, int v)
{
    sfmt_t *f = (sfmt_t *)fmt_at(c, r);
    if(!f) {
        if(nfmt == capfmt) {
            sfmt_t *p = realloc(fmt, (capfmt + 64) * sizeof *p);
            if(!p) return;
            fmt = p;
            capfmt += 64;
        }
        f = &fmt[nfmt++];
        *f = fmt_none;
        f->at = SH_AT(c, r);
    }
    if(what == 0) f->ch = v;
    else if(what == 1) f->area = v;
    else f->light = v;
    if(f->ch == 0 && f->area == C_WHITE && f->light == 1) *f = fmt[--nfmt];
}

static void fmt_clear(int c0, int r0, int c1, int r1)
{
    for(int i = nfmt - 1; i >= 0; i--) {
        int c = SH_COL(fmt[i].at), r = SH_ROW(fmt[i].at);
        if(c >= c0 && c <= c1 && r >= r0 && r <= r1) fmt[i] = fmt[--nfmt];
    }
}

/* rows (or columns) from k on moved by d, as sh_shift_rows moves the cells */
static void fmt_shift(bool rows, int k, int d)
{
    for(int i = nfmt - 1; i >= 0; i--) {
        int c = SH_COL(fmt[i].at), r = SH_ROW(fmt[i].at), *p = rows ? &r : &c, lim = rows ? SH_ROWS : SH_COLS;
        if(*p < k) continue;
        if(d < 0 && *p < k - d) { fmt[i] = fmt[--nfmt]; continue; }
        *p += d;
        if(*p >= lim) { fmt[i] = fmt[--nfmt]; continue; }
        fmt[i].at = SH_AT(c, r);
    }
}

/* the cells and their colours, in the app's record and in a closed sheet's bytes */
static void pack_sheet(vpack_t *w)
{
    sh_pack_cells(w);
    vp_u16(w, nfmt);
    for(int i = 0; i < nfmt; i++) { vp_u16(w, fmt[i].at); vp_u8(w, fmt[i].ch); vp_u8(w, fmt[i].area); vp_u8(w, fmt[i].light); }
}
static bool unpack_sheet(vread_t *r)
{
    nfmt = 0;
    if(!sh_unpack_cells(r)) return false;
    int n = vr_u16(r);
    for(int i = 0; i < n && !r->bad; i++) {
        int at = vr_u16(r), ch = vr_u8(r), area = vr_u8(r), light = vr_u8(r);
        if(SH_COL(at) >= SH_COLS || SH_ROW(at) >= SH_ROWS || ch > C_WHITE || area > C_WHITE || light > 1) return false;
        fmt_set(SH_COL(at), SH_ROW(at), 0, ch);
        fmt_set(SH_COL(at), SH_ROW(at), 1, area);
        fmt_set(SH_COL(at), SH_ROW(at), 2, light);
    }
    return !r->bad;
}

//--- Drawing ---------------------------------------------------------------------------------

static void bar(int x0, int y0, int x1, int y1, uint16_t c) { drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c); }
static int put(int x, int y, osfont_t f, uint16_t c, char const *s) { return os_text(FR_X + x, FR_Y + y, f, c, s); }

/* The cells, the row numbers and the file's name: the small maths font, 12 pixels a character
   (Casio-coded: a lead byte 0x7F, 0xE5-0xE7, 0xF7 or 0xF9 and the next are one character) */
#define SMALL_ADV 12
static bool lead(int b) { return b == 0x7F || (b >= 0xE5 && b <= 0xE7) || b == 0xF7 || b == 0xF9 || b == 0xE9; }
static int small_len(char const *s)
{
    int n = 0;
    for(unsigned char const *p = (unsigned char const *)s; *p; p += lead(*p) && p[1] ? 2 : 1) n++;
    return n;
}
#ifdef SIM_WRAP_TEXT
void sim_cell_log(int c, int r, char const *str);      /* (the simulator's SIM_TEXTLOG) */
#define CELL_LOG(c, r, s) sim_cell_log(c, r, s)
#else
#define CELL_LOG(c, r, s) ((void)0)
#endif
static void small(int x, int y, uint16_t c, char const *s)
{
    for(unsigned char const *p = (unsigned char const *)s; *p; x += SMALL_ADV) {
        int code = *p++;
        if(lead(code) && *p) code = code << 8 | *p++;
        m2_small_char(x + OS_X, y + OS_Y, code, c);   /* frame coordinates, as measured in the panel */
    }
}

/* Text cells and ERROR: each glyph's ink, then 2 blank columns (measured: E R R O R, A B);
   a blank glyph (space) takes 6. The width from the first ink to the last. */
static int prop_w(char const *s)
{
    int w = 0;
    for(unsigned char const *p = (unsigned char const *)s; *p; ) {
        int code = *p++, x0 = 0;
        if(lead(code) && *p) code = code << 8 | *p++;
        int n = m2_small_ink(code, &x0);
        w += (n ? n : 4) + 2;
    }
    return w > 2 ? w - 2 : 0;
}
static void prop(int x, int y, uint16_t c, char const *s)
{
    for(unsigned char const *p = (unsigned char const *)s; *p; ) {
        int code = *p++, x0 = 0;
        if(lead(code) && *p) code = code << 8 | *p++;
        int n = m2_small_ink(code, &x0);
        if(n) m2_small_char(x - x0, y + OS_Y, code, c);
        x += (n ? n : 4) + 2;
    }
}

/* the cells the cursor takes in: c0..c1, r0..r1 */
static void selection(int *c0, int *r0, int *c1, int *r1)
{
    if(cc < 0 && cr < 0) { *c0 = 0; *r0 = 0; *c1 = SH_COLS - 1; *r1 = SH_ROWS - 1; return; }
    if(cc < 0) { *c0 = 0; *c1 = SH_COLS - 1; *r0 = *r1 = cr; return; }
    if(cr < 0) { *r0 = 0; *r1 = SH_ROWS - 1; *c0 = *c1 = cc; return; }
    *c0 = cc; *c1 = cc; *r0 = cr; *r1 = cr;
    if(ranging) {
        if(ac < *c0) *c0 = ac; else *c1 = ac > *c1 ? ac : *c1;
        if(ar < *r0) *r0 = ar; else *r1 = ar > *r1 ? ar : *r1;
    }
}

static bool single(void) { return cc >= 0 && cr >= 0 && (!ranging || (ac == cc && ar == cr)); }

static void ref_name(char *p, int c, int r) { sprintf(p, "%c%d", 'A' + c, r + 1); }

#include "sheet_sfont.h"
/* the open sheet's name after "Real" (measured: letters 2 apart, digits in 12-pixel cells) */
static void status_name(char const *s)
{
    for(int x = 229; *s; s++) {
        char const *c = strchr(sb_chars, *s);
        if(!c) continue;
        int g = (int)(c - sb_chars), w = sb_width[g];
        bool dig = *s >= '0' && *s <= '9';
        int at = x + (dig ? (8 - w) / 2 + 1 : 0);
        for(int r = 0; r < 14; r++)
            for(int i = 0; i < w; i++)
                if((sb_rows[g][r] >> (15 - i)) & 1) dpixel(FR_X + at + i, FR_Y + 4 + r, OS_WHITE);
        x += dig ? 12 : w + 2;
    }
}

static void status(int k)
{
    assets_unpack_img(&img_sheet_status);
    os_strip_rows(0, &img_sheet_status, 23 * (k == 0 ? 1 : k), 23, OS_W);
    if(k != 2) settings_status_art(&img_status_list);       /* V110KEYS (measured): Fix3, a+bi ... */
    if(k == 0) status_name(file_name);
    if(k < 2 && ev_angle != ANGLE_RAD)
        dsubimage(FR_X + 77, FR_Y, ev_angle == ANGLE_DEG ? &img_calc_status_deg : &img_calc_status_gra,
                  77, 0, 25, 23, DIMAGE_NONE);
    keypad_mod_icon(FR_X + 16, FR_Y);
}

static void tabs(int k) { os_strip_rows(at_bottom(193), &img_sheet_tabs, 23 * k, 23, OS_SPLIT); }

static void frame_box(int x0, int y0, int x1, int y1, int t)
{
    bar(x0, y0, x1, y0 + t - 1, OS_BLACK);
    bar(x0, y1 - t + 1, x1, y1, OS_BLACK);
    bar(x0, y0, x0 + t - 1, y1, OS_BLACK);
    bar(x1 - t + 1, y0, x1, y1, OS_BLACK);
}

/* The copied cells and SHIFT 0's first cell: a black line each side of the
   cells' own outline, which turns white (measured); only the sides in view */
static void double_box(int c0, int r0, int c1, int r1)
{
    int vc0 = c0 < left ? left : c0, vc1 = c1 > left + VCOLS - 1 ? left + VCOLS - 1 : c1;
    int vr0 = r0 < top ? top : r0, vr1 = r1 > top + VROWS - 1 ? top + VROWS - 1 : r1;
    if(vc0 > vc1 || vr0 > vr1) return;
    int x0 = X0 + CW * (vc0 - left) - 2, x1 = X0 + CW * (vc1 - left + 1);
    int y0 = Y0 + RH * (vr0 - top) - 2, y1 = Y0 + RH * (vr1 - top + 1);
    for(int i = 0; i < 3; i++) {
        uint16_t k = i == 1 ? OS_WHITE : OS_BLACK;
        if(vr0 == r0) bar(x0 + i, y0 + i, x1 - i, y0 + i, k);
        if(vr1 == r1) bar(x0 + i, y1 - i, x1 - i, y1 - i, k);
        if(vc0 == c0) bar(x0 + i, y0 + i, x0 + i, y1 - i, k);
        if(vc1 == c1) bar(x1 - i, y0 + i, x1 - i, y1 - i, k);
    }
}

static void draw_grid_at(expr_t const *e, cursor_t const *c)
{
    if(cc >= 0) {
        if(cc < left) left = cc;
        if(cc >= left + VCOLS) left = cc - VCOLS + 1;
    }
    if(cr >= 0) {
        if(cr < top) top = cr;
        if(cr >= top + VROWS) top = cr - VROWS + 1;
    }
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    os_clear();
    status(pasting ? 2 : 0);
    bool all = cc < 0 && cr < 0;
    /* the top left cell: the file's name, as far as it fits */
    bar(1, 24, 45, 45, OS_WHITE);       /* white even with the whole sheet taken (measured) */
    char nm[12];
    strcpy(nm, file_name);
    /* as far as fits (4 characters), each glyph's ink then 2 blank columns, from column 4
       (measured: SHEE, IJKL) */
    /* (measured: letters their ink and 2 blank columns, digits in 12-column cells; Z67, YZ0) */
    for(int i = 0, x = 4; nm[i]; i++) {
        int x0 = 0, n = m2_small_ink((unsigned char)nm[i], &x0);
        bool dig = nm[i] >= '0' && nm[i] <= '9';
        int at = x + (dig ? 1 + (8 - n) / 2 : 0);
        if(dig ? x + 11 > 45 : at + n - 1 > 45) break;     /* (a digit's whole cell must fit) */
        m2_small_char(at - x0, 25 + OS_Y, (unsigned char)nm[i], OS_BLACK);
        x += dig ? 12 : n + 2;
    }
    bar(46, 24, 46, 166, HDR_LINE);
    bar(1, 46, 46, 46, HDR_LINE);
    for(int k = 0; k < VCOLS; k++) {
        int col = left + k, x = X0 + CW * k;
        bool on = col >= c0 && col <= c1 && (cr < 0 || cc < 0 ? cr < 0 : true);
        if(cc < 0 && cr >= 0) on = false;
        bar(x, 24, x + CW - 2, 45, on ? HDR_SEL : HDR_BG);
        bar(x + CW - 1, 24, x + CW - 1, 46, HDR_LINE);
        bar(x, 46, x + CW - 2, 46, HDR_LINE);
        char t[2] = { (char)('A' + col), 0 };
        small(x + 30, 25, on ? OS_WHITE : OS_BLACK, t);
    }
    for(int k = 0; k < VROWS; k++) {
        int row = top + k, y = Y0 + RH * k;
        bool on = row >= r0 && row <= r1 && !(cr < 0 && cc >= 0);
        bar(1, y, 45, y + RH - 2, on ? HDR_SEL : HDR_BG);
        bar(1, y + RH - 1, 45, y + RH - 1, HDR_LINE);
        char t[6];
        sprintf(t, "%d", row + 1);
        small(39 - SMALL_ADV * small_len(t), y, on ? OS_WHITE : OS_BLACK, t);
        bar(X0, y + RH - 1, X0 + CW * VCOLS - 2, y + RH - 1, GRID);
    }
    for(int k = 1; k <= VCOLS; k++) bar(X0 + CW * k - 1, Y0, X0 + CW * k - 1, Y0 + RH * VROWS - 1, GRID);
    /* V101SHEET2: the cells' area colours (Lighter: every other pixel) */
    for(int i = 0; i < nfmt; i++) {
        int col = SH_COL(fmt[i].at) - left, row = SH_ROW(fmt[i].at) - top;
        if(col < 0 || col >= VCOLS || row < 0 || row >= VROWS || fmt[i].area == C_WHITE) continue;
        int xx = X0 + CW * col, yy = Y0 + RH * row;
        uint16_t k = colour_of(fmt[i].area);
        /* inside the cursor's frame a white ring is left (measured) */
        int c = SH_COL(fmt[i].at), r = SH_ROW(fmt[i].at), in = c >= c0 && c <= c1 && r >= r0 && r <= r1 ? 2 : 0;
        for(int y = yy + in; y <= yy + RH - 2 - in; y++)
            for(int x = xx + in; x <= xx + CW - 2 - in; x++)
                if(!fmt[i].light || !((x + y) & 1)) bar(x, y, x, y, k);
    }
    /* the cells in view */
    for(int i = 0; i < sh_count; i++) {
        sh_cell_t const *x = &sh_cell[i];
        int col = SH_COL(x->at) - left, row = SH_ROW(x->at) - top;
        if(col < 0 || col >= VCOLS || row < 0 || row >= VROWS) continue;
        if(hide_here && x->at == SH_AT(cc, cr)) continue;
        char t[40];
        bool lft;
        sh_cell_text(x, t, sizeof t, &lft);
        CELL_LOG(SH_COL(x->at), SH_ROW(x->at), t);
        int xx = X0 + CW * col, yy = Y0 + RH * row;
        sfmt_t const *f = fmt_at(SH_COL(x->at), SH_ROW(x->at));
        uint16_t ink = f ? colour_of(f->ch) : OS_BLACK;
        if(lft) {
            /* the text's bar: the cell's height, one column in; inside the cursor's frame a ring
               narrower (V101SHEET2, measured: os/u0, s2-tb*) */
            int col_ = SH_COL(x->at), row_ = SH_ROW(x->at);
            if(col_ >= c0 && col_ <= c1 && row_ >= r0 && row_ <= r1) bar(xx + 2, yy + 2, xx + 6, yy + RH - 4, ink);
            else bar(xx + 1, yy, xx + 6, yy + RH - 2, ink);
            prop(xx + 10, yy + 1, ink, t);
        }
        else if(!strcmp(t, "ERROR")) prop(xx + CW - 8 - prop_w(t), yy + 1, ink, t);
        else small(xx + CW - 12 - SMALL_ADV * small_len(t), yy + 1, ink, t);
    }
    if(pasting) double_box(sc0, sr0, sc1, sr1);
    /* the cursor's frame: over the cells in view */
    int vc0 = c0 < left ? left : c0, vc1 = c1 > left + VCOLS - 1 ? left + VCOLS - 1 : c1;
    int vr0 = r0 < top ? top : r0, vr1 = r1 > top + VROWS - 1 ? top + VROWS - 1 : r1;
    if(vc0 <= vc1 && vr0 <= vr1) {
        int x0 = X0 + CW * (vc0 - left) - 2, x1 = X0 + CW * (vc1 - left + 1) - 2 + 2;
        int y0 = Y0 + RH * (vr0 - top) - 2, y1 = Y0 + RH * (vr1 - top + 1) - 2 + 2;
        /* SHIFT 0's first cell: black, the cell's own lines in white, black (measured) */
        bool anchor = ranging && ac >= vc0 && ac <= vc1 && ar >= vr0 && ar <= vr1;
        if(single() && !ranging) { frame_box(x0, y0, x1, y1, 3); anim_ring(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, 3); }
        else {
            if(anchor) double_box(ac, ar, ac, ar);
            /* every other cell its own 3-pixel frame; a whole row, column or the
               sheet frames its header cells too */
            for(int col = vc0; col <= vc1; col++)
                for(int row = vr0; row <= vr1; row++) {
                    if(anchor && col == ac && row == ar) continue;
                    int a = X0 + CW * (col - left) - 2, b = Y0 + RH * (row - top) - 2;
                    frame_box(a, b, a + CW + 2, b + RH + 2, 3);
                }
            if(cr < 0) for(int col = vc0; col <= vc1; col++) {
                int a = X0 + CW * (col - left) - 2;
                frame_box(a, 24, a + CW + 2, Y0, 3);
            }
            if(cc < 0) for(int row = vr0; row <= vr1; row++) {
                int b = Y0 + RH * (row - top) - 2;
                frame_box(0, b, X0, b + RH + 2, 3);
            }
            if(cc < 0 && cr < 0) frame_box(0, 24, X0, Y0, 3);
        }
    }
    /* the edit box */
    /* (V110KEYS, measured: empty, the cursor alone) */
    if(e) field_flat(e, c, 0, at_right(377), at_bottom(168));
    else if(single() && !ranging) {
        sh_cell_t const *x = sh_find(cc, cr);
        expr_t *v = sh_edit_expr(x, set_get(SI_EDITBOX) == 1);
        if(v) {
            int w, up, down;
            bool lower = m2_lower;
            m2_lower = false;                   /* references are capitals, as typed */
            m2_measure(v, &w, &up, &down);
            m2_draw_color(v, at_right(378) - w, at_bottom(168), OS_BLACK);
            m2_lower = lower;
            m2_free(v);
        }
    }
    else {
        char t[24];
        if(all) strcpy(t, file_name);
        else { ref_name(t, c0, r0); strcat(t, ":"); ref_name(t + strlen(t), c1, r1); }
        put(0, at_bottom(168), OSF_MATH, OS_BLACK, t);
    }
    tabs(0);
}

static void draw_grid(void) { draw_grid_at(NULL, NULL); }

static expr_t const *typing_e;
static cursor_t const *typing_c;
static void draw_typing(void) { draw_grid_at(typing_e, typing_c); }
/* behind an entry's error: the line without its cursor, the cell not yet showing ERROR (measured) */
static void draw_typing_still(void) { hide_here = true; draw_grid_at(typing_e, NULL); hide_here = false; }

static void draw_setup(void)
{
    os_clear();
    status(1);
    bar(0, 24, list_end(false), 47, EQ_BLUE);
    put(0, 24, OSF_MATH, OS_WHITE, "Select Type");
    /* its chevron (Statistics' form bar) */
    static uint8_t const chev[10] = { 0xc0, 0xe0, 0x70, 0x38, 0x1c, 0x1c, 0x38, 0x70, 0xe0, 0xc0 };
    for(int j = 0; j < 10; j++)
        for(int i = 0; i < 6; i++)
            if((chev[j] >> (7 - i)) & 1) bar(at_right(366) + i, 31 + j, at_right(366) + i, 31 + j, OS_WHITE);
    theme_blue_sel(FR_X, FR_Y + 24, FR_X + list_end(false), FR_Y + 47);     /* V103THEME2 */
    tabs(1);
}

static void draw(void) { if(tab) draw_setup(); else draw_grid(); }

//--- Messages --------------------------------------------------------------------------------

static void error(int rc, void (*behind)(void))
{
    eq_error(rc == SH_CIRC ? "Circular ERROR" : ev_message(rc), NULL, behind);
}

//--- Moving ----------------------------------------------------------------------------------

static void move(int dc, int dr)
{
    if(cc < 0 && cr < 0) {                      /* every cell: RIGHT the column header, DOWN the row header */
        if(dc > 0) cc = left;
        if(dr > 0) cr = top;
        return;
    }
    if(cc < 0) {                                /* a whole row */
        if(dc > 0) { cc = left; return; }
        if(dr) {
            int r = cr + dr;
            if(r < 0) { cr = -1; return; }      /* UP from row 1: every cell */
            if(r < SH_ROWS) cr = r;
        }
        return;
    }
    if(cr < 0) {                                /* a whole column */
        if(dr > 0) { cr = top; return; }
        if(dc) {
            int c = cc + dc;
            if(c < 0) { cc = -1; return; }
            if(c < SH_COLS) cc = c;
        }
        return;
    }
    int c = cc + dc, r = cr + dr;
    if(c < 0) { if(!ranging) cc = -1; return; }
    if(r < 0) { if(!ranging) cr = -1; return; }
    if(c < SH_COLS) cc = c;
    if(r < SH_ROWS) cr = r;
}

static void after_entry(void)
{
    if(set_get(SI_CURSOR) == 1) { if(cc < SH_COLS - 1) cc++; }
    else if(cr < SH_ROWS - 1) cr++;
}

//--- Typing into a cell ----------------------------------------------------------------------

static bool open_popup(int k, cursor_t *c, void (*behind)(void))
{
    if(k == K_VARIABLE) {
        varmenu_whole_frame = true;
        varmenu_run(c, behind);
        varmenu_whole_frame = false;
        return true;
    }
    if(k == K_CATALOG && (keypad_mod() == 0 || (os_extras && keypad_mod() == 1))) {      /* (V200UX: SHIFT CATALOG, the search) */
        catalog_behind = behind;
        popup_whole_frame = true;
        catalog_solid_edge = true;      /* measured: the panel's bottom right corner solid over the tabs */
        catalog_run(c, 10);
        catalog_solid_edge = false;
        popup_whole_frame = false;
        return true;
    }
    return false;
}

/* first: the key that started it, or -1 to edit the cell's content (Tools > Edit > Cell) */
static void edit_cell(int first)
{
    if(!single()) return;
    ranging = false;
    bool lower = m2_lower;
    m2_lower = false;                           /* references are capitals */
    keypad_flat = true;                         /* V110AUDITMATHS: linear, as on the OS: 1⌟2, √(, 2^3 (measured) */
    expr_t *e = m2_new(NULL, 0, false);
    cursor_t c = { e, 0 };
    typing_e = e;
    typing_c = &c;
    if(first == -1) {
        expr_t *v = sh_edit_expr(sh_find(cc, cr), false);
        if(v) { m2_insert_expr(&c, v); m2_free(v); }
        c.pos = 0;
    }
    else if(open_popup(first, &c, draw_grid)) { if(m2_empty(e)) goto done; }
    else keypad_type(&c, first);
    while(1) {
        draw_grid_at(e, &c);
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; break; }
        if(k == K_BACK) break;
        if(k == K_EXE || k == K_OK) {
            if(m2_empty(e)) { if(!os_extras) after_entry(); break; }     /* V110KEYS (measured) */
            int rc = sh_enter(cc, cr, e);
            if(rc == EV_OK) { after_entry(); break; }
            error(rc, draw_typing_still);
            if(go_home) break;
            /* a formula is kept (ERROR in its cell); a constant is typed again */
            if(e->n && e->it[0].kind == IT_CHAR && e->it[0].code == '=' && rc != EV_MEMORY) { after_entry(); break; }
            sh_err_cursor(&c, e);
            continue;
        }
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(k == K_NEXTTAB || k == K_PREVTAB || k == K_TOOLS || k == K_SETTINGS || (k == K_FORMAT && keypad_mod() != 2 /* ALPHA: Ans */)) continue;
        if(open_popup(k, &c, draw_typing)) continue;
        field_type(&c, k, draw_typing);
    }
done:
    keypad_flat = false;
    m2_free(e);
    m2_lower = lower;
}

//--- Tools -----------------------------------------------------------------------------------

static int menu_sel(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void))
{
    popup_whole_frame = true;
    int r = popup_list(title, items, n, sel, behind);
    popup_whole_frame = false;
    if(r < 0 && popup_exit_key == K_HOME) go_home = true;
    return r;
}

static int menu(char const *title, popitem_t const *items, int n, void (*behind)(void))
{
    return menu_sel(title, items, n, 0, behind);
}

/* a submenu closed by BACK goes back to Tools, on its item (measured) */
static bool back(int k) { return k < 0 && !go_home && (popup_exit_key == K_BACK || popup_exit_key == K_LEFT); }

static bool ask_delete_all(void)
{
    static char const *const yes[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;             /* measured, as Graph&Table's */
    int r = popup_ask("Delete All?", yes, 2, draw_grid);
    popup_ask_title_y = 45;
    return r == 0;
}

static void clear_range(int c0, int r0, int c1, int r1)
{
    for(int i = sh_count - 1; i >= 0; i--) {
        int c = SH_COL(sh_cell[i].at), r = SH_ROW(sh_cell[i].at);
        if(c >= c0 && c <= c1 && r >= r0 && r <= r1) sh_erase(c, r);
    }
    if(sh_auto) sh_recalc();
}

/* V110DAILY: Copy / Cut & Paste also put the cells' values in the clipboard every app's input pastes
   from (SHIFT .): one cell its value (a fraction as the cell has it), a row or column of them a list
   {1,2,3}; text cells are left out, and a larger range leaves the clipboard as it was */
static void to_clipboard(int c0, int r0, int c1, int r1)
{
    if(c0 != c1 && r0 != r1) return;
    int n = (c1 - c0) + (r1 - r0) + 1;
    if(n > 99) return;
    expr_t *e = m2_new(NULL, 0, false), *v = m2_new(NULL, 0, false);
    int got = 0;
    for(int i = 0; e && v && i < n; i++) {
        sh_cell_t const *s = sh_find(c0 + (c1 > c0 ? i : 0), r0 + (r1 > r0 ? i : 0));
        if(!s || s->kind == CK_TEXT || s->err) continue;
        m2_clear(v);
        ev_show(s->q > 0 ? ev_frac(s->p, s->q) : ev_real(s->v), s->q > 0 ? 1 : 2, v);
        cursor_t c = { e, e->n };
        if(got++) m2_insert_string(&c, ",");
        m2_insert_expr(&c, v);
    }
    if(got > 1 || (got && n > 1)) {
        cursor_t c = { e, 0 };
        m2_insert_string(&c, "{");
        c.pos = e->n;
        m2_insert_string(&c, "}");
    }
    if(got) clip_put(e);
    m2_free(e);
    m2_free(v);
}

static void start_paste(int how)
{
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    for(int i = 0; i < nclip; i++) free(clip[i].src);
    free(clip);
    clip = NULL;
    nclip = 0;
    int n = 0;
    for(int i = 0; i < sh_count; i++) {
        int c = SH_COL(sh_cell[i].at), r = SH_ROW(sh_cell[i].at);
        if(c >= c0 && c <= c1 && r >= r0 && r <= r1) n++;
    }
    clip = n ? malloc(n * sizeof *clip) : NULL;
    if(n && !clip) { error(EV_MEMORY, draw_grid); return; }
    for(int i = 0; i < sh_count; i++) {
        int c = SH_COL(sh_cell[i].at), r = SH_ROW(sh_cell[i].at);
        if(c < c0 || c > c1 || r < r0 || r > r1) continue;
        clip[nclip] = sh_cell[i];
        clip[nclip].src = NULL;
        if(sh_cell[i].n) {
            clip[nclip].src = malloc(sh_cell[i].n);
            if(clip[nclip].src) memcpy(clip[nclip].src, sh_cell[i].src, sh_cell[i].n);
            else clip[nclip].n = 0;
        }
        nclip++;
    }
    sc0 = c0; sr0 = r0; sc1 = c1; sr1 = r1;
    if(os_extras) to_clipboard(c0, r0, c1, r1);       /* V110DAILY */
    pasting = how;
    ranging = false;
    if(cc < 0) cc = c0;
    if(cr < 0) cr = r0;
}

static void paste(void)
{
    int tc = cc < 0 ? 0 : cc, tr = cr < 0 ? 0 : cr;
    int dc = tc - sc0, dr = tr - sr0;
    if(sc1 + dc >= SH_COLS || sr1 + dr >= SH_ROWS) { eq_error("Range ERROR", NULL, draw_grid); return; }
    if(pasting == 2) clear_range(sc0, sr0, sc1, sr1);
    clear_range(tc, tr, tc + sc1 - sc0, tr + sr1 - sr0);
    for(int i = 0; i < nclip; i++)
        if(!sh_copy_cell(&clip[i], SH_COL(clip[i].at) + dc, SH_ROW(clip[i].at) + dr)) { error(EV_MEMORY, draw_grid); break; }
    sh_recalc();
    if(pasting == 2) pasting = 0;
    /* on to the next cell (Cursor Moves; V110AUDITMATHS: after Cut & Paste too, measured) */
    after_entry();
}

/* Sort Ascending / Descending: a range in one column or one row, numbers only */
static int sort_dir;
static int by_value(void const *a, void const *b)
{
    double x = ((sh_cell_t const *)a)->v, y = ((sh_cell_t const *)b)->v;
    return sort_dir * ((x > y) - (x < y));
}
static void sort_range(int dir)
{
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    if(c0 != c1 && r0 != r1) { eq_error("Invalid Range", NULL, draw_grid); return; }
    sh_cell_t *t = malloc((sh_count + 1) * sizeof *t);
    if(!t) { error(EV_MEMORY, draw_grid); return; }
    int n = 0;
    for(int i = 0; i < sh_count; i++) {
        int c = SH_COL(sh_cell[i].at), r = SH_ROW(sh_cell[i].at);
        if(c < c0 || c > c1 || r < r0 || r > r1) continue;
        if(sh_cell[i].kind != CK_NUM) { free(t); eq_error("Invalid Type", NULL, draw_grid); return; }
        t[n++] = sh_cell[i];
    }
    sort_dir = dir;
    qsort(t, n, sizeof *t, by_value);
    /* the numbers go back from the first cell of the range, in order */
    for(int i = sh_count - 1; i >= 0; i--) {
        int c = SH_COL(sh_cell[i].at), r = SH_ROW(sh_cell[i].at);
        if(c >= c0 && c <= c1 && r >= r0 && r <= r1) { sh_cell[i].src = NULL; sh_erase(c, r); }
    }
    for(int i = 0; i < n; i++) {
        int c = c0 == c1 ? c0 : c0 + i, r = c0 == c1 ? r0 + i : r0;
        sh_cell_t *x = sh_make(c, r);
        if(!x) break;
        uint16_t at = x->at;
        *x = t[i];
        x->at = at;
    }
    free(t);
    if(sh_auto) sh_recalc();
}

static void jump_menu(void)
{
    static popitem_t const it[5] = { { "Go", NULL, 0 }, { "Move to the Top Row", NULL, 0 },
        { "Move to the First Column", NULL, 0 }, { "Move to the Bottom Row", NULL, 0 },
        { "Move to the Last Column", NULL, 0 } };
    int r = menu("Tools > Edit > Jump", it, 5, draw_grid);
    if(cc < 0) cc = left;
    if(cr < 0) cr = top;
    ranging = false;
    switch(r) {
    case 0: {
        expr_t *e = m2_new(NULL, 0, false);
        bool lower = m2_lower;
        m2_lower = false;
        if(popup_input("Cell:", e, draw_grid, -1)) {
            char t[40];
            m2_to_ascii(e, t, sizeof t);
            int c = t[0] - 'A', row = atoi(t + 1);
            if(t[0] >= 'A' && t[0] <= 'Z' && row >= 1 && row <= SH_ROWS) { cc = c; cr = row - 1; }
            else eq_error("Syntax ERROR", NULL, draw_grid);
        }
        m2_lower = lower;
        m2_free(e);
        break;
    }
    case 1: cr = 0; break;
    case 2: cc = 0; break;
    case 3: {
        int last = 0;
        for(int i = 0; i < sh_count; i++) if(SH_COL(sh_cell[i].at) == cc && SH_ROW(sh_cell[i].at) > last) last = SH_ROW(sh_cell[i].at);
        cr = last;
        break;
    }
    case 4: {
        int last = 0;
        for(int i = 0; i < sh_count; i++) if(SH_ROW(sh_cell[i].at) == cr && SH_COL(sh_cell[i].at) > last) last = SH_COL(sh_cell[i].at);
        cc = last;
        break;
    }
    }
}

static bool csv_cell(int r, int c, double *v) { return sh_number(c, r, v); }

/* false: closed by BACK (back to Tools) */
static bool csv_menu(void)
{
    static popitem_t const it[2] = { { "Load", NULL, 0 }, { "Save As", NULL, 0 } };
    int r = menu("Tools > CSV", it, 2, draw_grid);
    if(back(r)) return false;
    if(r == 0) {
        csv_data_t d;
        memset(&d, 0, sizeof d);
        if(!csv_load(&d, SH_COLS, false, draw_grid)) return true;
        int c0 = cc < 0 ? 0 : cc, r0 = cr < 0 ? 0 : cr;
        if(c0 + d.cols > SH_COLS || r0 + d.rows > SH_ROWS) { csv_free(&d); eq_error("Range ERROR", NULL, draw_grid); return true; }
        for(int i = 0; i < d.rows; i++)
            for(int j = 0; j < d.cols; j++) {
                if(i >= d.len[j]) { sh_erase(c0 + j, r0 + i); continue; }
                sh_cell_t *x = sh_make(c0 + j, r0 + i);
                if(!x) { csv_free(&d); error(EV_MEMORY, draw_grid); return true; }
                x->kind = CK_NUM; x->err = 0; x->frac = 0; x->v = d.v[i * d.cols + j]; x->p = x->q = 0;
            }
        csv_free(&d);
        if(sh_auto) sh_recalc();
    }
    if(r == 1) {
        int rows = 0, cols = 0;
        for(int i = 0; i < sh_count; i++) {
            if(SH_ROW(sh_cell[i].at) + 1 > rows) rows = SH_ROW(sh_cell[i].at) + 1;
            if(SH_COL(sh_cell[i].at) + 1 > cols) cols = SH_COL(sh_cell[i].at) + 1;
        }
        csv_save(file_name, rows, cols, csv_cell, NULL, draw_grid);
    }
    return true;
}

//--- Fill and Sequence -------------------------------------------------------------------------

/* Their forms (measured, OS 02.20): the title in blue, then a line per field in the
   maths font, "Label     :" with the colon under Cell Range's; the lit line is a black
   bar with a pencil at the right; last the Execute button (one column left of Solver's).
   Six lines show at once. */
extern bopti_image_t img_eq_execute;

#define F_COLON 180
#define F_ROWS 6

typedef struct { char const *label; expr_t *e; char const *ask; } fline_t;    /* ask: typed in a dialog */

static char const *f_title;
static fline_t *f_line;
static int f_n, f_sel, f_top;
static int f_edit = -1;
static bool f_moved;            /* the scrollbar shows once the cursor has moved (measured) */
static cursor_t const *f_cur;
static bool f_ask_next;         /* V101SHEET2: after a dialog the cursor goes on (the Memory forms, measured) */

static void pencil_at(int y)
{
    static uint16_t const rows[15] = { 0x0018, 0x003c, 0x001e, 0x00ce, 0x01e4, 0x03f0, 0x07f0,
        0x0fe0, 0x1fc0, 0x3f80, 0x7f00, 0xfe00, 0xfc00, 0xf800, 0xf000 };
    for(int j = 0; j < 15; j++)
        for(int i = 0; i < 15; i++)
            if((rows[j] >> (15 - i)) & 1) bar(at_right(362 + i), y + 4 + j, at_right(362 + i), y + 4 + j, OS_WHITE);
}

static void chevron_at(int y)
{
    static uint8_t const rows[10] = { 0xc0, 0xe0, 0x70, 0x38, 0x1c, 0x1c, 0x38, 0x70, 0xe0, 0xc0 };
    for(int j = 0; j < 10; j++)
        for(int i = 0; i < 6; i++)
            if((rows[j] >> (7 - i)) & 1) bar(at_right(366 + i), y + 7 + j, at_right(366 + i), y + 7 + j, OS_WHITE);
}

static void draw_form(void)
{
    os_clear();
    status(0);
    put(0, 24, OSF_MATH, EQ_BLUE, f_title);
    bool sb = f_n + 1 > F_ROWS && f_moved;
    for(int i = f_top, y = 48; i < f_n + 1 && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end()) {
        bool lit = i == f_sel && f_edit < 0;
        if(i == f_n) {
            dsubimage(FR_X + at_right(288), FR_Y + y, &img_eq_execute, 0, lit ? 24 : 0, 90, 24, DIMAGE_NONE);
            continue;
        }
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        if(lit) bar(0, y, list_end(sb), y + 23, OS_BLACK);
        put(0, y, OSF_MATH, fg, f_line[i].label);
        put(F_COLON, y, OSF_MATH, fg, ":");
        if(i == f_edit) field_line(f_line[i].e, f_cur, F_COLON + 18, at_right(377), y, -1000, 1000);
        else if(!m2_empty(f_line[i].e)) m2_draw_color(f_line[i].e, F_COLON + 18, y, fg);
        if(lit && f_line[i].ask) chevron_at(y);
        else if(lit) pencil_at(y);
    }
    if(sb) {
        int track = 143, l = track * F_ROWS / (f_n + 1), a = 48 + (track - l) * f_top / (f_n + 1 - F_ROWS);
        bar(LIST_SB_X, a, LIST_SB_X, a + l, OS_BLACK);
        bar(LIST_SB_X - 1, a + 1, LIST_SB_X + 1, a + l - 1, OS_BLACK);
    }
    tabs(0);
}

/* type into line i (first: the key that started it, -1: OK, the line kept); true: EXE */
static bool form_type(int i, int first)
{
    expr_t *e = f_line[i].e;
    expr_t *keep = m2_copy(e, NULL, 0);
    if(first >= 0) m2_clear(e);
    cursor_t c = { e, 0 };          /* V110AUDITMATHS: before the old value (measured) */
    f_edit = i;
    f_cur = &c;
    if(first >= 0 && !open_popup(first, &c, draw_form)) keypad_type(&c, first);
    bool ok = false;
    while(1) {
        draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; break; }
        if(k == K_BACK) break;
        if(k == K_EXE || k == K_OK) { ok = true; break; }
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        if(k == K_UP || k == K_DOWN) { ok = true; break; }
        if(k == K_NEXTTAB || k == K_PREVTAB || k == K_TOOLS || k == K_SETTINGS || k == K_FORMAT) continue;
        if(open_popup(k, &c, draw_form)) continue;
        field_type(&c, k, draw_form);
    }
    f_edit = -1;
    if(!ok && keep) { m2_clear(e); cursor_t r = { e, 0 }; m2_insert_expr(&r, keep); }
    if(keep) m2_free(keep);
    return ok;
}

/* V110AUDITMATHS: the keys that open a line: LEFT, DEL, TOOLS ... leave it as it is (measured) */
static bool form_key(int k)
{
    if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); return false; }
    return k == K_OK || k == K_EXE || k == K_RIGHT || k == K_VARIABLE || k == K_CATALOG || eq_types_something(k) || field_starts(k);
}

/* the form's keys; true: Execute */
static bool f_again;        /* V200STOP: the form was stopped with AC: Execute lit again, as Casio's other forms */
static bool form_run(char const *title, fline_t *l, int n)
{
    f_title = title; f_line = l; f_n = n; f_sel = f_again ? n : 0; f_top = 0; f_moved = false;
    f_again = false;
    key_wait_release();
    while(1) {
        if(f_sel < f_top) f_top = f_sel;
        if(f_sel >= f_top + F_ROWS) f_top = f_sel - F_ROWS + 1;
        draw_form();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; return false; }
        if(k == K_BACK || k == K_AC) return false;
        if(k == K_UP) { f_sel = list_step(k, f_sel, n + 1); f_moved = true; continue; }
        if(k == K_DOWN) { f_sel = list_step(k, f_sel, n + 1); f_moved = true; continue; }
        if(f_sel == n) { if(k == K_OK || k == K_EXE) return true; continue; }
        if(l[f_sel].ask) {
            /* the dialog; the cursor stays on the line (measured) */
            if(!form_key(k)) continue;
            if(k == K_RIGHT || k == K_OK || k == K_EXE) k = -2;     /* V110AUDITMATHS: the cursor before the old value (measured) */
            expr_t *keep = m2_copy(l[f_sel].e, NULL, 0);
            if(k >= 0) m2_clear(l[f_sel].e);     /* a key types a new name */
            /* V110AUDITMATHS: what is no cell or range is typed again (measured) */
            popup_input_n = keep ? keep->n : 0;
            bool ok;
            while(1) {
                int a, b, c, d;
                popup_input_right = true;
                ok = popup_input(l[f_sel].ask, l[f_sel].e, draw_form, k);
                popup_input_right = false;
                /* (the OS wants A1:A1 for one cell; CG100+ takes A1) */
                if(!ok || (sheet_parse_range(l[f_sel].e, &a, &b, &c, &d)
                           && (os_extras || !strchr(l[f_sel].ask, 'R') || l[f_sel].e->n > 4))) break;
                eq_error("Range ERROR", NULL, draw_form);
                k = -1;
            }
            popup_input_n = 0;
            if(!ok && keep) {
                m2_clear(l[f_sel].e);
                cursor_t r = { l[f_sel].e, 0 };
                m2_insert_expr(&r, keep);
            }
            if(keep) m2_free(keep);
            if(popup_exit_key == K_HOME) go_home = true;
            if(go_home) return false;
            if(ok && f_ask_next && f_sel < n - 1) { f_sel++; f_moved = true; }     /* (not onto Execute) */
            continue;
        }
        if(!form_key(k)) continue;
        bool typed = k == K_OK || k == K_EXE || k == K_RIGHT ? form_type(f_sel, -1) : form_type(f_sel, k);
        if(go_home) return false;
        if(typed && f_sel < n) { f_sel++; f_moved = true; }
    }
}

static void set_line(expr_t *e, char const *t)
{
    m2_clear(e);
    cursor_t c = { e, 0 };
    m2_insert_string(&c, t);
}

/* "A1" or "A1:B3" (either corner first) */
bool sheet_parse_range(expr_t const *e, int *c0, int *r0, int *c1, int *r1)
{
    char a[64];
    m2_to_ascii(e, a, sizeof a);
    int n = 0, c[2], r[2];
    char const *p = a;
    while(n < 2) {
        if(*p < 'A' || *p > 'Z') return false;
        c[n] = *p++ - 'A';
        if(*p < '1' || *p > '9') return false;
        int v = 0;
        while(*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0';
        if(v < 1 || v > SH_ROWS) return false;
        r[n++] = v - 1;
        if(*p == ':') p++;
        else break;
    }
    if(*p) return false;
    if(n == 1) { c[1] = c[0]; r[1] = r[0]; }
    *c0 = c[0] < c[1] ? c[0] : c[1]; *c1 = c[0] < c[1] ? c[1] : c[0];
    *r0 = r[0] < r[1] ? r[0] : r[1]; *r1 = r[0] < r[1] ? r[1] : r[0];
    return true;
}

static void fill(void)
{
    static expr_t *formula, *range;
    if(!formula) formula = m2_new(NULL, 0, false);
    if(!range) range = m2_new(NULL, 0, false);
    if(!formula || !range) return;
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    char t[24];
    ref_name(t, c0, r0); strcat(t, ":"); ref_name(t + strlen(t), c1, r1);
    set_line(range, t);
    /* V110AUDITMATHS: the first cell's content is the formula to start with (measured) */
    m2_clear(formula);
    expr_t *had = sh_edit_expr(sh_find(c0, r0), false);
    if(had) { m2_insert_expr(&(cursor_t){ formula, 0 }, had); m2_free(had); }
    fline_t l[2] = { { "Formula", formula, NULL }, { "Cell Range", range, "Cell Range:" } };
    bool lower = m2_lower;
    m2_lower = false;
    while(form_run("Fill", l, 2)) {
        if(!sheet_parse_range(range, &c0, &r0, &c1, &r1) || m2_empty(formula)) { error(EV_SYNTAX, draw_form); continue; }
        bool keep = sh_auto;
        sh_auto = false;
        int rc = sh_enter(c0, r0, formula);
        sh_cell_t *x = sh_find(c0, r0);
        for(int c = c0; rc == EV_OK && x && c <= c1; c++)
            for(int r = r0; r <= r1; r++) {
                if(c == c0 && r == r0) continue;
                if(!sh_copy_cell(sh_find(c0, r0), c, r)) { rc = EV_MEMORY; break; }
            }
        sh_auto = keep;
        sh_recalc();
        if(rc != EV_OK && rc != SH_CIRC && !(x && x->kind == CK_FORM)) { error(rc, draw_form); continue; }
        cc = c0; cr = r0; ranging = false;
        break;
    }
    m2_lower = lower;
}

static void sequence(void)
{
    static expr_t *f[6];
    for(int i = 0; i < 6; i++) if(!f[i] && !(f[i] = m2_new(NULL, 0, false))) return;
    char t[8];
    ref_name(t, cc < 0 ? 0 : cc, cr < 0 ? 0 : cr);
    set_line(f[5], t);
    fline_t l[6] = { { "Expression", f[0], NULL }, { "Variable", f[1], NULL }, { "Start", f[2], NULL },
                     { "End", f[3], NULL }, { "Increment", f[4], NULL }, { "1st Cell", f[5], "1st Cell:" } };
    bool lower = m2_lower;
    m2_lower = false;
    keypad_flat = true;         /* the OS's Sequence lines are linear: A², A^3 (measured) */
    while(form_run("Sequence", l, 6)) {
        char a[400], v[16];
        int c0, r0, c1, r1, rc = EV_OK;
        value_t s, e, d;
        sh_ascii(f[1], v, sizeof v);
        int vi = v[0] >= 'A' && v[0] <= 'Z' && !v[1] ? v[0] - 'A' : v[0] == 'x' && !v[1] ? 26 : -1;
        if(vi < 0 || !sheet_parse_range(f[5], &c0, &r0, &c1, &r1) || c0 != c1 || r0 != r1) rc = EV_SYNTAX;
        if(!rc) { sh_ascii(f[2], a, sizeof a); rc = sh_eval(a, &s); }
        if(!rc) { sh_ascii(f[3], a, sizeof a); rc = sh_eval(a, &e); }
        if(!rc) { sh_ascii(f[4], a, sizeof a); rc = sh_eval(a, &d); }
        if(!rc && (d.d == 0 || (e.d - s.d) / d.d < 0)) rc = EV_ARG;
        if(!rc && (e.d - s.d) / d.d + r0 >= SH_ROWS) rc = EV_DIM;
        if(rc) { error(rc, draw_form); continue; }
        sh_ascii(f[0], a, sizeof a);
        value_t was = ev_vars[vi], k = s, *y = malloc((SH_ROWS - r0) * sizeof *y);
        int n = 0;
        if(!y) rc = EV_MEMORY;
        work_begin();                       /* V200STOP: all of them first: after AC no cell has changed */
        for(; !rc && n < SH_ROWS - r0; n++) {
            if(d.d > 0 ? k.d > e.d + 1e-12 * (e.d < 0 ? -e.d : e.d) : k.d < e.d - 1e-12 * (e.d < 0 ? -e.d : e.d)) break;
            ev_vars[vi] = k;
            rc = work_stop() ? EV_STOP : sh_eval(a, &y[n]);
            k = ev_add(k, d);
        }
        if(work_end()) rc = EV_STOP;
        ev_vars[vi] = was;
        for(int i = 0; i < (rc == EV_STOP ? 0 : rc ? n - 1 : n); i++) {      /* (up to the one with the error, as before) */
            int bad = sh_put_value(c0, r0 + i, &y[i]);
            if(bad) { rc = bad; break; }
        }
        free(y);
        if(rc == EV_STOP) { error(rc, draw_form); f_again = true; continue; }
        if(sh_auto) sh_recalc();
        if(rc) { error(rc, draw_form); continue; }
        cc = c0; cr = r0; ranging = false;
        break;
    }
    keypad_flat = false;
    m2_lower = lower;
}

/* Color Select's rows: their colours on the right (measured: the swatch at 296) */
static sfmt_t col_now;
static void colour_art(int i, int y, bool sel)
{
    uint16_t edge = sel ? OS_WHITE : OS_BLACK;
    if(i == 0) popup_swatch(at_mid_x(296), at_mid_y(y), colour_of(col_now.ch), edge);
    if(i == 1) popup_swatch(at_mid_x(296), at_mid_y(y), colour_of(col_now.area), edge);
    if(i == 2) popup_style_icon(at_mid_x(296), at_mid_y(y), col_now.light, edge, sel ? OS_BLACK : OS_WHITE);
}
#define TEXT_COLX 85      /* the swatch of a checked list's colour row (popup.c's TEXT_X + 18) */
/* Paint Style's Lighter swatch: grey every other pixel */
static void style_art(int i, int y, bool sel)
{
    popup_style_icon(at_mid_x(TEXT_COLX), at_mid_y(y), i == 1, sel ? OS_WHITE : OS_BLACK, sel ? OS_BLACK : OS_WHITE);
}

static void colour_menu(void)
{
    static char const *const names[8] = { "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red", "\x03" "3Magenta",
        "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow", "\x03" "7White" };
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    /* a whole row, column or the sheet: the cells that hold something */
    bool whole = cc < 0 || cr < 0;
    for(int at = 0; !go_home; ) {
        sfmt_t const *f = fmt_at(c0, r0);
        col_now = f ? *f : fmt_none;
        static popitem_t const it[3] = { { "Char Color", NULL, POP_CHEVRON }, { "Area Color", NULL, POP_CHEVRON },
            { "Paint Style", NULL, POP_CHEVRON } };
        popup_art = colour_art;
        int r = menu_sel("Color Select", it, 3, at, draw_grid);
        popup_art = NULL;
        if(r < 0) return;
        at = r;
        int v = -1;
        if(r < 2) {
            popitem_t c[8];
            int cur = r == 0 ? col_now.ch : col_now.area;
            for(int i = 0; i < 8; i++) c[i] = (popitem_t){ names[i], NULL, POP_CHECK_ANY | (i == cur ? POP_CHECK : 0) };
            v = menu(r == 0 ? "Color Select > Char Color" : "Color Select > Area Color", c, 8, draw_grid);
        }
        else {
            popitem_t c[2] = { { "\x03" "7Normal", NULL, POP_CHECK_ANY | (!col_now.light ? POP_CHECK : 0) },
                               { "\x03" "7Lighter", NULL, POP_CHECK_ANY | (col_now.light ? POP_CHECK : 0) } };
            popup_art = style_art;
            v = menu("Color Select > Paint Style", c, 2, draw_grid);
            popup_art = NULL;
        }
        if(v < 0) continue;
        if(whole) {
            for(int i = 0; i < sh_count; i++) {
                int c = SH_COL(sh_cell[i].at), rr = SH_ROW(sh_cell[i].at);
                if(c >= c0 && c <= c1 && rr >= r0 && rr <= r1) fmt_set(c, rr, r, v);
            }
        }
        else
            for(int c = c0; c <= c1; c++)
                for(int rr = r0; rr <= r1; rr++) fmt_set(c, rr, r, v);
    }
}

//--- Files (V101SHEET2: TOOLS > File) ---------------------------------------------------------

/* Measured (OS 02.20, cgemu): New and Save As ask "Spreadsheet Name:" under their title (alpha
   lock on, 8 characters); New with a name that is there opens it. Open ("Load") and Delete list
   every sheet by name, the open one too; Delete asks "Delete Sheet?", and deleting the open sheet
   opens the first one left (none left: an empty SHEET). Save As over another sheet asks
   "[A] / Already Exists / Overwrite OK?". The name shows in the top left cell and the status bar. */
static bool blob_of_cells(uint8_t **p, uint32_t *n)
{
    vpack_t w;
    memset(&w, 0, sizeof w);
    pack_sheet(&w);
    if(w.fail) { free(w.p); return false; }
    *p = w.p;
    *n = w.n;
    return true;
}

static void cells_of_blob(uint8_t const *p, uint32_t n)
{
    vread_t r = { p, n, 0, false };
    if(!unpack_sheet(&r) || r.at != r.n) { sh_erase_all(); nfmt = 0; }
    sh_recalc();
}

/* V110DAILY: Undo / Redo on the sheet (undo.c): the cursor, then the cells and their colours as a closed
   sheet keeps them. Every key on the grid that may change cells is one step (undo_grid_done drops a step
   that changed nothing) */
#include "undo.h"
static void *sheet_snap(int *size)
{
    uint8_t *p;
    uint32_t n;
    if(!blob_of_cells(&p, &n)) return NULL;
    uint8_t *d = malloc(n + 4 * sizeof(int));
    if(d) {
        int cur[4] = { cc, cr, left, top };
        memcpy(d, cur, sizeof cur);
        memcpy(d + sizeof cur, p, n);
        *size = n + sizeof cur;
    }
    free(p);
    return d;
}
static void sheet_put(void const *d, int size)
{
    int cur[4];
    memcpy(cur, d, sizeof cur);
    cells_of_blob((uint8_t const *)d + sizeof cur, size - sizeof cur);
    cc = cur[0]; cr = cur[1]; left = cur[2]; top = cur[3];
    ranging = false;
}
static undo_grid_t const sheet_undo = { sheet_snap, sheet_put, 4 * sizeof(int) };

static int find_file(char const *name)
{
    for(int i = 0; i < nfiles; i++) if(!strcmp(files[i].name, name)) return i;
    return -1;
}

/* the open sheet kept under its name in files[] */
static bool stow(void)
{
    uint8_t *p;
    uint32_t n;
    if(nfiles >= SH_FILES || !blob_of_cells(&p, &n)) { error(EV_MEMORY, draw_grid); return false; }
    strcpy(files[nfiles].name, file_name);
    files[nfiles].blob = p;
    files[nfiles].n = n;
    nfiles++;
    return true;
}

static void drop_file(int i)
{
    free(files[i].blob);
    files[i] = files[--nfiles];
}

/* files[i] opened: its cells loaded, and it leaves files[] */
static void take_file(int i)
{
    cells_of_blob(files[i].blob, files[i].n);
    strcpy(file_name, files[i].name);
    drop_file(i);
}

static void home_cursor(void) { cc = cr = 0; left = top = 0; ranging = false; pasting = 0; }

static bool ask_name(char const *title, char *out)
{
    out[0] = 0;
    popup_filename_title = title;
    bool ok = popup_filename("Spreadsheet Name:", out, SH_NAME, draw_grid);
    popup_filename_title = NULL;
    return ok;
}

static void file_new(void)
{
    char nm[SH_NAME + 1];
    if(!ask_name("File New", nm) || !strcmp(nm, file_name)) return;
    int i = find_file(nm);
    if(!stow()) return;
    if(i >= 0) take_file(i);
    else { sh_erase_all(); nfmt = 0; strcpy(file_name, nm); }
    home_cursor();
}

static void file_save_as(void)
{
    char nm[SH_NAME + 1];
    if(!ask_name("Save As", nm)) return;
    int i = find_file(nm);
    bool here = !strcmp(nm, file_name);
    if(i >= 0 || here) {
        static char const *const ok[2] = { "OK", "Cancel" };
        char q[48];
        snprintf(q, sizeof q, "[%s]\nAlready Exists\nOverwrite OK?", nm);
        if(popup_ask(q, ok, 2, popup_filename_again) != 0 || here) return;   /* over the dialog (measured) */
    }
    if(!stow()) return;             /* the old name keeps what it holds now */
    if(i >= 0) drop_file(i);
    strcpy(file_name, nm);
}

/* every sheet by name, the open one too: -1 none chosen, nfiles the open one, else files[] */
static int by_name(void const *a, void const *b) { return strcmp(*(char const *const *)a, *(char const *const *)b); }
static popitem_t pf_it[SH_FILES + 1];
static int pf_n, pf_sel;
static char const *pf_title;
/* the list dimmed under Delete Sheet? (measured) */
static void pick_behind(void)
{
    bool wf = popup_whole_frame, tl = popup_title_left;
    char const *tm = popup_title_more;
    popup_whole_frame = popup_title_left = true;
    popup_title_more = "";
    popup_draw(pf_title, pf_it, pf_n, pf_sel, draw_grid);
    popup_whole_frame = wf;
    popup_title_left = tl;
    popup_title_more = tm;
}
static int pick_file(char const *title)
{
    char const *nm[SH_FILES + 1];
    static char lab[SH_FILES + 1][SH_NAME + 2];
    popitem_t *it = pf_it;
    int n = 0;
    nm[n++] = file_name;
    for(int i = 0; i < nfiles; i++) nm[n++] = files[i].name;
    qsort(nm, n, sizeof *nm, by_name);
    for(int i = 0; i < n; i++) {
        lab[i][0] = '\x06';           /* the file's icon, the name closer than csvio.c's (popup.c) */
        strcpy(lab[i] + 1, nm[i]);
        it[i] = (popitem_t){ lab[i], NULL, 0 };
    }
    bool tl = popup_title_left;
    char const *tm = popup_title_more;
    popup_title_left = true;
    popup_title_more = "";              /* the title in blue */
    int r = menu(title, it, n, draw_grid);
    popup_title_left = tl;
    popup_title_more = tm;
    pf_n = n; pf_sel = r; pf_title = title;
    if(r < 0) return -1;
    return nm[r] == file_name ? nfiles : find_file(nm[r]);
}

static void file_open(void)
{
    int i = pick_file("Load");
    if(i < 0 || i == nfiles) return;
    char keep[SH_NAME + 1];
    strcpy(keep, files[i].name);
    if(!stow()) return;
    take_file(find_file(keep));
    home_cursor();
}

static void sheet_delete(void)
{
    int i = pick_file("Delete");
    if(i < 0) return;
    static char const *const yes[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;             /* measured: the title as Delete All?'s, the panel stretched */
    popup_ask_stretched = true;
    int r = popup_ask("Delete Sheet?", yes, 2, pick_behind);
    popup_ask_stretched = false;
    popup_ask_title_y = 45;
    if(r != 0) return;
    if(i < nfiles) { drop_file(i); return; }
    /* the open sheet: the first one left by name, else an empty SHEET */
    int first = -1;
    for(int k = 0; k < nfiles; k++) if(first < 0 || strcmp(files[k].name, files[first].name) < 0) first = k;
    if(first >= 0) take_file(first);
    else { sh_erase_all(); nfmt = 0; strcpy(file_name, "SHEET"); }
    home_cursor();
}

//--- Memory (V101SHEET2: TOOLS > Memory > Store / Recall) ----------------------------------------

/* Measured (OS 02.20, cgemu): Store: Alpha, List, File, Matrix, Vector; Recall: List, File, Matrix,
   Vector. Each is a form ("Store in List Memory": Cell Range (the selection), List[1~26]: 1, Execute;
   "Recall From List Mem": List[1~26]: 1, 1st Cell: the cursor's cell, Execute). After a dialog the
   cursor goes on to the next line. Execute does it and goes back to the grid. An empty or text
   cell is stored as 0 (A1:A9 with A6-A9 empty gave List 1 = 2,4,4,5,7,0,0,0,0). */
static bool cell_value(int c, int r, value_t *v)
{
    sh_cell_t const *x = sh_find(c, r);
    if(!x || x->kind == CK_TEXT || x->err) { *v = ev_real(0); return false; }
    *v = x->q > 0 ? ev_frac(x->p, x->q) : ev_real(x->v);
    return true;
}

/* a letter A-Z typed in a field: 0-25, else -1 */
static int field_letter(expr_t const *e)
{
    char t[8];
    m2_to_ascii(e, t, sizeof t);
    return t[0] >= 'A' && t[0] <= 'Z' && !t[1] ? t[0] - 'A' : t[0] >= 'a' && t[0] <= 'z' && !t[1] ? t[0] - 'a' : -1;
}
/* a whole number lo..hi typed in a field, else -1 */
static int field_number(expr_t const *e, int lo, int hi)
{
    char t[40];
    value_t v;
    m2_to_ascii(e, t, sizeof t);
    if(sh_eval(t, &v) != EV_OK || v.d != (int)v.d || v.d < lo || v.d > hi) return -1;
    return (int)v.d;
}


static void memory_store(int k)
{
    static char const *const titles[5] = { "Store in Variable Mem", "Store in List Memory", "Store in File Memory",
        "Store in Mat Memory", "Store in Vct Memory" };
    static char const *const names[5] = { "Var Name", "List[1~26]", "File[1~6]", "Mat Name", "Vct Name" };
    static expr_t *range, *what;
    if(!range) range = m2_new(NULL, 0, false);
    if(!what) what = m2_new(NULL, 0, false);
    if(!range || !what) return;
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    char t[24];
    ref_name(t, c0, r0);
    if(k) { strcat(t, ":"); ref_name(t + strlen(t), c1, r1); }
    set_line(range, t);
    set_line(what, k == 1 || k == 2 ? "1" : "A");
    fline_t l[2] = { { k ? "Cell Range" : "Cell", range, k ? "Cell Range:" : "Cell:" }, { names[k], what, NULL } };
    bool lower = m2_lower;
    m2_lower = false;
    f_ask_next = true;
    while(form_run(titles[k], l, 2)) {
        int n = k == 1 ? field_number(what, 1, 26) : k == 2 ? field_number(what, 1, 6) : field_letter(what);
        if(n < 0 || !sheet_parse_range(range, &c0, &r0, &c1, &r1) || (!k && (c0 != c1 || r0 != r1))) {
            error(EV_SYNTAX, draw_form);
            continue;
        }
        if(k == 1) n--;
        if(k == 2) n--;
        int rows = r1 - r0 + 1, cols = c1 - c0 + 1, rc = EV_OK;
        if((k == 1 || k == 4) && rows > 1 && cols > 1) { eq_error("Range ERROR", NULL, draw_form); continue; }
        value_t v;
        if(k == 0) {
            cell_value(c0, r0, &v);
            vars_set_alpha(n, v);
            break;
        }
        double *d = malloc(rows * cols * sizeof *d);
        if(!d) { error(EV_MEMORY, draw_form); continue; }
        for(int r = 0; r < rows; r++)
            for(int c = 0; c < cols; c++) { cell_value(c0 + c, r0 + r, &v); d[r * cols + c] = v.d; }
        bool ok = true;
        if(k == 1) ok = vars_list_store(n, d, rows * cols);
        if(k == 2) {                    /* each column a list of File n */
            int keep = vars_list_file;
            vars_list_file = n;
            double *col = malloc(rows * sizeof *col);
            ok = col != NULL;
            for(int c = 0; ok && c < cols && c < VARS_LISTS; c++) {
                for(int r = 0; r < rows; r++) col[r] = d[r * cols + c];
                ok = vars_list_store(c, col, rows);
            }
            free(col);
            vars_list_file = keep;
        }
        if(k == 3) ok = vars_set_mat(n, rows, cols, d);
        if(k == 4) ok = vars_set_vct(n, rows, cols, d);
        free(d);
        if(!ok) rc = EV_MEMORY;
        if(rc) { error(rc, draw_form); continue; }
        break;
    }
    f_ask_next = false;
    m2_lower = lower;
}

static void memory_recall(int k)
{
    static char const *const titles[4] = { "Recall From List Mem", "Recall From File Mem", "Recall From Mat Mem",
        "Recall From Vct Mem" };
    static char const *const names[4] = { "List[1~26]", "File[1~6]", "Mat Name", "Vct Name" };
    static expr_t *what, *first;
    if(!what) what = m2_new(NULL, 0, false);
    if(!first) first = m2_new(NULL, 0, false);
    if(!what || !first) return;
    char t[8];
    ref_name(t, cc < 0 ? 0 : cc, cr < 0 ? 0 : cr);
    set_line(first, t);
    set_line(what, k < 2 ? "1" : "A");
    fline_t l[2] = { { names[k], what, NULL }, { "1st Cell", first, "1st Cell:" } };
    bool lower = m2_lower;
    m2_lower = false;
    f_ask_next = true;
    while(form_run(titles[k], l, 2)) {
        int n = k == 0 ? field_number(what, 1, 26) : k == 1 ? field_number(what, 1, 6) : field_letter(what);
        int c0, r0, c1, r1;
        if(n < 0 || !sheet_parse_range(first, &c0, &r0, &c1, &r1) || c0 != c1 || r0 != r1) { error(EV_SYNTAX, draw_form); continue; }
        if(k < 2) n--;
        /* what goes where: rows x cols of values */
        int rows = 0, cols = 0;
        double const *d = NULL;
        double *tmp = NULL;
        if(k == 0) { rows = vars_list_len(n); cols = 1; d = vars_list_data(n); }
        if(k == 1) {
            for(int i = 0; i < VARS_LISTS; i++) if(vars_list_len_in(n, i)) { cols = i + 1; if(vars_list_len_in(n, i) > rows) rows = vars_list_len_in(n, i); }
            if(rows && (tmp = calloc(rows * cols, sizeof *tmp))) {
                for(int i = 0; i < cols; i++) {
                    double const *s = vars_list_data_in(n, i);
                    for(int r = 0; s && r < vars_list_len_in(n, i); r++) tmp[r * cols + i] = s[r];
                }
                d = tmp;
            }
            else if(rows) { error(EV_MEMORY, draw_form); continue; }
        }
        if(k >= 2) {
            vars_mat_t const *m = k == 2 ? vars_mat(n) : vars_vct(n);
            if(m) { rows = m->rows; cols = m->cols; d = m->v; }
        }
        if(!rows || !d) { free(tmp); eq_error("No Data", NULL, draw_form); continue; }
        if(c0 + cols > SH_COLS || r0 + rows > SH_ROWS) { free(tmp); eq_error("Range ERROR", NULL, draw_form); continue; }
        int rc = EV_OK;
        for(int r = 0; !rc && r < rows; r++)
            for(int c = 0; !rc && c < cols; c++) {
                value_t v = ev_real(d[r * cols + c]);
                rc = sh_put_value(c0 + c, r0 + r, &v);
            }
        free(tmp);
        if(sh_auto) sh_recalc();
        if(rc) { error(rc, draw_form); continue; }
        break;
    }
    f_ask_next = false;
    m2_lower = lower;
}

/* V110AUDITMATHS (measured): a whole row or column (its header lit) has its own Tools, and every cell only Color:
   the number of the full list's row, below */
static int header_tools(int at)
{
    static popitem_t const it[9] = {
        { "Copy & Paste", NULL, 0 }, { "Cut & Paste", NULL, 0 }, { "Edit", NULL, POP_CHEVRON }, { "Delete", NULL, 0 },
        { "Insert", NULL, 0 }, { "Clear", NULL, POP_CHEVRON }, { "View Window", NULL, 0 }, { "Color", NULL, 0 },
        { "Recalculate", NULL, 0 } };
    static int8_t const is[9] = { 2, 3, 4, 5, 6, 7, 10, 11, 13 };
    if(cc < 0 && cr < 0) return menu("Tools", it + 7, 1, draw_grid) < 0 ? -1 : 11;
    int sel = 0;
    for(int i = 0; i < 9; i++) if(is[i] == at) sel = i;
    int r = menu_sel("Tools", it, 9, sel, draw_grid);
    return r < 0 ? -1 : is[r];
}

static void tools(void)
{
    static popitem_t const it[14] = {
        { LANG_ID(2332, "Fill"), NULL, 0 }, { "Sequence", NULL, 0 }, { "Copy & Paste", NULL, 0 }, { "Cut & Paste", NULL, 0 },
        { "Edit", NULL, POP_CHEVRON }, { "Delete", NULL, POP_CHEVRON }, { "Insert", NULL, POP_CHEVRON },
        { "Clear", NULL, POP_CHEVRON }, { "File", NULL, POP_CHEVRON }, { "CSV", NULL, POP_CHEVRON },
        { "View Window", NULL, 0 }, { "Color", NULL, 0 }, { "Memory", NULL, POP_CHEVRON },
        { "Recalculate", NULL, 0 } };
    int c0, r0, c1, r1;
    selection(&c0, &r0, &c1, &r1);
    for(int at = 0; ; ) {
    bool head = cc < 0 || cr < 0;
    int line = cc < 0 ? 1 : 2;                  /* Delete's and Insert's row of its submenu for a whole row, column */
    int r = head ? header_tools(at) : menu_sel("Tools", it, 14, at, draw_grid);
    at = r;
    switch(r) {
    case 2: start_paste(1); break;
    case 3: start_paste(2); break;
    case 4: {
        static popitem_t const e[4] = { { "Cell", NULL, 0 }, { "Jump", NULL, POP_CHEVRON },
            { "Sort Ascending", NULL, 0 }, { "Sort Descending", NULL, 0 } };
        int k = head ? menu("Tools > Edit", e + 2, 2, draw_grid) : menu("Tools > Edit", e, 4, draw_grid);
        if(back(k)) continue;
        if(head && k >= 0) k += 2;
        if(k == 0) edit_cell(-1);
        if(k == 1) jump_menu();
        if(k == 2) sort_range(1);
        if(k == 3) sort_range(-1);
        break;
    }
    case 5: {
        static popitem_t const e[3] = { { "All", NULL, 0 }, { "Row", NULL, 0 }, { "Column", NULL, 0 } };
        int k = head ? line : menu("Tools > Delete", e, 3, draw_grid);
        if(back(k)) continue;
        if(k == 0 && ask_delete_all()) { sh_erase_all(); nfmt = 0; ranging = false; }
        if(k == 1) { sh_shift_rows(r0, -(r1 - r0 + 1), 0); fmt_shift(true, r0, -(r1 - r0 + 1)); ranging = false; }
        if(k == 2) { sh_shift_cols(c0, -(c1 - c0 + 1), 0); fmt_shift(false, c0, -(c1 - c0 + 1)); ranging = false; }
        break;
    }
    case 6: {
        static popitem_t const e[2] = { { "Row", NULL, 0 }, { "Column", NULL, 0 } };
        int k = head ? line - 1 : menu("Tools > Insert", e, 2, draw_grid);
        if(back(k)) continue;
        bool ok = true;
        for(int i = 0; k == 0 && ok && i <= r1 - r0; i++) if((ok = sh_shift_rows(r0, 1, 0))) fmt_shift(true, r0, 1);
        for(int i = 0; k == 1 && ok && i <= c1 - c0; i++) if((ok = sh_shift_cols(c0, 1, 0))) fmt_shift(false, c0, 1);
        if(!ok) eq_error("Range ERROR", NULL, draw_grid);
        break;
    }
    case 7: {
        static popitem_t const e[3] = { { "Content", NULL, 0 }, { "Format", NULL, 0 }, { "All", NULL, 0 } };
        int k = menu("Tools > Clear", e, 3, draw_grid);
        if(back(k)) continue;
        if(k == 0 || k == 2) clear_range(c0, r0, c1, r1);
        if(k == 1 || k == 2) fmt_clear(c0, r0, c1, r1);       /* V101SHEET2: the colours */
        break;
    }
    case 9: if(!csv_menu()) continue; break;
    case 13: sh_recalc(); break;
    case 8: {
        static popitem_t const e[4] = { { "New", NULL, 0 }, { LANG_ID(2267, "Open"), NULL, 0 }, { "Save As", NULL, 0 }, { "Delete", NULL, 0 } };
        int k = menu("Tools > File", e, 4, draw_grid);
        if(back(k)) continue;
        if(k == 0) file_new();
        if(k == 1) file_open();
        if(k == 2) file_save_as();
        if(k == 3) sheet_delete();
        break;
    }
    case 12: {
        static popitem_t const e[2] = { { "Store", NULL, POP_CHEVRON }, { "Recall", NULL, POP_CHEVRON } };
        int k = menu("Tools > Memory", e, 2, draw_grid);
        if(back(k)) continue;
        if(k == 0) {
            static popitem_t const s[5] = { { "Alpha", NULL, 0 }, { "List", NULL, 0 }, { "File", NULL, 0 },
                { "Matrix", NULL, 0 }, { "Vector", NULL, 0 } };
            int q = menu("Tools > Memory > Store", s, 5, draw_grid);
            if(q >= 0) memory_store(q);
        }
        if(k == 1) {
            static popitem_t const s[4] = { { "List", NULL, 0 }, { "File", NULL, 0 }, { "Matrix", NULL, 0 },
                { "Vector", NULL, 0 } };
            int q = menu("Tools > Memory > Recall", s, 4, draw_grid);
            if(q >= 0) memory_recall(q);
        }
        break;
    }
    case 0: fill(); break;
    case 1: sequence(); break;
    case 10:        /* V101SHEET2: the shared View Window (Graph&Table's), dimmed as the sheet's popups */
        popup_whole_frame = true;
        gt_view_window(draw_grid, false);
        popup_whole_frame = false;
        break;
    case 11: colour_menu(); break;
    }
    return;
    }
}

//--- Setup -----------------------------------------------------------------------------------

#define SELECT_H 143

/* "Select Type:": Statistics' left-titled list (its frame, title and rows) */
static int select_type(void)
{
    static char const *const t[2] = { "Calculate Summary Statistics", "Draw Statistics Graph" };
    int sel = 0;
    bool under1 = true;
    key_wait_release();
    while(1) {
        popup_under(draw_setup, &under1);
        popup_frame(35, SELECT_H);
        put(at_mid_x(43), at_mid_y(45), OSF_MENU, OS_BLACK, "Select Type:");
        if(sel != 0) popup_row(47, false, true, false);
        for(int i = 0; i < 2; i++) {
            int y = 72 + 25 * i;
            bool s = i == sel;
            popup_row(y, s, i + 1 != sel, false);
            popup_badge(58, y - 2, i, s);
            put(at_mid_x(85 + popup_num_dx()), at_mid_y(y), OSF_MENU, s ? OS_WHITE : OS_BLACK, t[i]);
        }
        dupdate();
        int k = key_wait();
        if(k == K_UP || k == K_DOWN) sel ^= 1;
        if(k == K_PGUP || k == K_PGDOWN) sel = k == K_PGDOWN;
        if(k == K_OK || k == K_EXE) break;          /* (LEFT, RIGHT and TOOLS do nothing: measured) */
        if(k == K_1 || k == K_2) { sel = k == K_2; break; }
        if(k == K_HOME) go_home = true;
        if(k == K_BACK || k == K_AC || k == K_HOME) { sel = -1; break; }
    }
    key_wait_release();
    return sel;
}

static void sheet_settings(void (*behind)(void))
{
    int n;
    uint8_t const *items = settings_items(SA_SHEET, &n);
    popup_whole_frame = true;
    settings_run(items, n, behind);
    popup_whole_frame = false;
    sh_auto = set_get(SI_AUTOCALC);
}

/* V101SHEET2: the Select Type popup opens by itself until a type is chosen; then the
   tab is that type's form (Statistics' own, stat.c, on cells), and BACK there is the grid */
static void setup_open(void)
{
    tab = 1;
    int t = stat_sheet_type();
    if(t < 0 && (t = select_type()) < 0) return;
    if(stat_sheet_run(t, sheet_settings)) go_home = true;
    tab = 0;
}

//--- Keys ------------------------------------------------------------------------------------

static void key_grid(int k)
{
    int m = keypad_mod();
    if(pasting) {
        if(k == K_BACK) { pasting = 0; return; }
        if(k == K_OK || k == K_EXE) { paste(); return; }
        if(k != K_LEFT && k != K_RIGHT && k != K_UP && k != K_DOWN) return;
        if((k == K_LEFT && cc == 0) || (k == K_UP && cr == 0)) return;      /* (not onto the names) */      /* V110AUDITMATHS (measured) */
    }
    /* V110AUDITMATHS (measured): with a whole row or column lit, DEL, AC and typing do nothing (Tools > Clear empties it) */
    if((cc < 0 || cr < 0) && (k == K_DEL || k == K_AC || k == K_VARIABLE || k == K_CATALOG || eq_types_something(k)
                              || field_starts(k)) && k != K_SHIFT && k != K_ALPHA) { keypad_mod_clear(); return; }
    switch(k) {
    case K_SHIFT: case K_ALPHA:
        keypad_type(&(cursor_t){ NULL, 0 }, k);
        return;
    case K_LEFT: keypad_mod_clear(); move(-1, 0); return;
    case K_RIGHT: keypad_mod_clear(); move(1, 0); return;
    case K_UP: keypad_mod_clear(); move(0, -1); return;
    case K_DOWN: keypad_mod_clear(); move(0, 1); return;
    /* V110AUDITMATHS (measured): the last or first row in view, then a page on or back */
    case K_PGDOWN:
        keypad_mod_clear();
        if(cr >= 0) cr = cr < top + VROWS - 1 ? top + VROWS - 1 : cr + VROWS < SH_ROWS ? cr + VROWS : SH_ROWS - 1;
        page_on(k, cr, SH_ROWS);                /* V200HOLD */
        return;
    case K_PGUP:
        keypad_mod_clear();
        if(cr >= 0) cr = cr > top ? top : cr > VROWS ? cr - VROWS : 0;
        page_on(k, cr, SH_ROWS);
        return;
    case K_BACK:
        ranging = false;                        /* (V110AUDITMATHS, measured: a whole row or column stays lit) */
        return;
    case K_EXE: case K_OK: case K_NEXTTAB:
        ranging = false;
        setup_open();
        return;
    case K_AC:
        if(m) { keypad_mod_clear(); return; }
        if(ask_delete_all()) { sh_erase_all(); nfmt = 0; home_cursor(); }       /* (A1 lit after it: measured) */
        return;
    case K_DEL:
        if(m) { keypad_mod_clear(); return; }
        {
            int c0, r0, c1, r1;
            selection(&c0, &r0, &c1, &r1);
            clear_range(c0, r0, c1, r1);
        }
        return;
    case K_TOOLS: keypad_mod_clear(); tools(); return;
    case K_FORMAT:
        if(!os_extras && m == 2) break;         /* V110KEYS (measured): ALPHA FORMAT types Ans */
        /* fall through */
    case K_PREVTAB: keypad_mod_clear(); return;
    }
    if(k == K_0 && m == 1) {                    /* SHIFT 0: a range */
        keypad_mod_clear();
        if(single()) { ranging = true; ac = cc; ar = cr; }
        return;
    }
    if(k == K_VARIABLE || k == K_CATALOG || eq_types_something(k) || field_starts(k)) {
        if(cc < 0) cc = left;
        if(cr < 0) cr = top;
        ranging = false;
        edit_cell(k);
    }
}

static void key_setup(int k)
{
    if(k == K_BACK || k == K_PREVTAB) { tab = 0; return; }
    if(k == K_OK || k == K_EXE || k == K_RIGHT) setup_open();
}

//--- Saved state -----------------------------------------------------------------------------

#define SHEET_STATE 2         /* V101SHEET2: + the Setup tab's forms (1: without) */
static void sheet_pack(void)
{
    vpack_t w;
    vp_begin(&w, SHEET_STATE);
    vp_u8(&w, tab); vp_u8(&w, cc + 1); vp_u16(&w, cr + 1); vp_u8(&w, left); vp_u16(&w, top);
    pack_sheet(&w);
    stat_sheet_pack(&w);
    vp_text(&w, file_name);
    vp_u8(&w, nfiles);
    for(int i = 0; i < nfiles; i++) { vp_text(&w, files[i].name); vp_i32(&w, files[i].n); vp_bytes(&w, files[i].blob, files[i].n); }
    vp_end(&w, VA_APP_SHEET);
}

static void sheet_unpack(void)
{
    vread_t r;
    int ver = SHEET_STATE;
    if(!vr_begin(&r, VA_APP_SHEET, ver) && !vr_begin(&r, VA_APP_SHEET, ver = 1)) return;
    int t = vr_u8(&r), c = vr_u8(&r) - 1, rw = vr_u16(&r) - 1, l = vr_u8(&r), tp = vr_u16(&r);
    bool ok = (ver < 2 ? sh_unpack_cells(&r) : unpack_sheet(&r)) && (ver < 2 || stat_sheet_unpack(&r));
    /* V101SHEET2: the sheet's name and the other sheets */
    char nm[SH_NAME + 1] = "SHEET";
    int nf = 0;
    static sfile_t got[SH_FILES];
    if(ok && ver >= 2) {
        vr_text(&r, nm, sizeof nm);
        nf = vr_u8(&r);
        ok = nf <= SH_FILES && nm[0];
        for(int i = 0; ok && i < nf; i++) {
            vr_text(&r, got[i].name, sizeof got[i].name);
            int32_t n = vr_i32(&r);
            got[i].n = n;
            got[i].blob = n > 0 && n < 1 << 20 ? malloc(n) : NULL;
            if(!got[i].blob || !vr_bytes(&r, got[i].blob, n)) { free(got[i].blob); nf = i; ok = false; }
        }
    }
    if(!ok || !vr_done(&r) || t > 1 || c >= SH_COLS || rw >= SH_ROWS || l >= SH_COLS || tp >= SH_ROWS) {
        for(int i = 0; i < nf; i++) free(got[i].blob);
        sh_erase_all();
        nfmt = 0;
        return;
    }
    if(ver >= 2) {
        stat_sheet_take();
        strcpy(file_name, nm);
        memcpy(files, got, nf * sizeof *got);
        nfiles = nf;
    }
    tab = t; cc = c; cr = rw; left = l; top = tp;
    sh_recalc();
}

static bool sheet_inited;
static void sheet_ready(void)
{
    sh_ready();
    if(!sheet_inited) {
        sheet_inited = true;
        sheet_unpack();
    }
}

/* V101GEOM2: Geometry's animation table (its TOOLS > Store > Spreadsheet, manual: "opens automatically the
   next time you start up the Spreadsheet app"): the open sheet is kept under its own name as File > Save As
   would, and a new one of this name holds the table, its headers as text in row 1 and the values under them */
bool sheet_store_table(char const *name, char const *const *heads, double const *v, int rows, int cols)
{
    sheet_ready();
    int i = find_file(name);
    if(i >= 0) drop_file(i);
    if(strcmp(file_name, name) && sh_count) {
        uint8_t *p;
        uint32_t n;
        if(nfiles >= SH_FILES || !blob_of_cells(&p, &n)) return false;
        strcpy(files[nfiles].name, file_name);
        files[nfiles].blob = p;
        files[nfiles].n = n;
        nfiles++;
    }
    sh_erase_all();
    nfmt = 0;
    strncpy(file_name, name, SH_NAME);
    file_name[SH_NAME] = 0;
    for(int c = 0; c < cols && c < SH_COLS; c++) {
        int l = strlen(heads[c]);
        uint8_t *s = malloc(l + 1);
        sh_cell_t *x = s ? sh_make(c, 0) : NULL;
        if(!x) { free(s); return false; }
        memcpy(s, heads[c], l + 1);
        x->kind = CK_TEXT; x->src = s; x->n = l; x->err = 0;
        for(int r = 0; r < rows && r + 1 < SH_ROWS; r++) {
            double d = v[r * cols + c];
            if(d != d) continue;
            value_t val;
            memset(&val, 0, sizeof val);
            val.d = d;
            if(sh_put_value(c, r + 1, &val) != EV_OK) return false;
        }
    }
    home_cursor();
    tab = 0;
    sheet_pack();
    return true;
}

os_next_t sheet_run(void)
{
    sheet_ready();
    sh_auto = set_get(SI_AUTOCALC);
    vars_app_hook(sheet_pack);
    /* opened after another app: the Spreadsheet tab, the cursor on A1 (measured). V110DAILY: with CG100+'s extras the
       sheet opens where it was left (the tab, the cursor, the view), as every app does */
    if(!os_extras && os_last_app != os_cur_app) { tab = 0; cc = cr = 0; left = top = 0; }
    ranging = false; pasting = 0;
    key_wait_release();
    while(1) {
        draw();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK && os_from_search && !tab && !ranging && !pasting) return GO_HOME;     /* V110SEARCH: opened from HOME's search: BACK here is the results again */
        if(k == K_SETTINGS && !keypad_mod()) sheet_settings(draw);
        else if(tab) key_setup(k);
        else if(k == K_UNDO || k == K_REDO) undo_grid(&sheet_undo, k);       /* V110DAILY */
        else if(k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN || k == K_SHIFT || k == K_ALPHA || k == K_BACK) key_grid(k);
        else { undo_grid_save(&sheet_undo); key_grid(k); undo_grid_done(&sheet_undo); }
        if(go_home) { go_home = false; return GO_HOME; }
    }
}
