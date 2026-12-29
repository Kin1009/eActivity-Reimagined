/* CG100+: the OS's list popup (Tools, Settings...), drawn like the real one.

   Geometry from the Calculate Tools popup on OS 02.20: the screen behind is
   dimmed with a checkerboard; the panel's outline, border and shadow are
   copied pixel for pixel (popup_assets.h); title in the menu font centred
   at y = 45; items in the menu font at x = 67, y = 72 + 25 k; the selected
   item has a black bar (x 31-346, y-4 .. y+21, corners cut) with white text;
   others have a dotted line (x 32-344, every other pixel) at y+21;
   the panel (popup_panel.h) is cut from the Tools popup over an empty screen; number badges at x 40, y-2. */
#include "parts.h"
#include "os.h"
#include "cards.h"
#include <stdio.h>
#include <string.h>
#include "math2d.h"
#include "catalog.h"
#include "osfont.h"
#include "popup_assets.h"
#include "popup_panel.h"
#include "badges.h"
#include "fmt_labels.h"
#include "err_assets.h"
#include "settings.h"
#include "theme.h"
#include "elog.h"
#include "menuanim.h"
#include "database.h"
#include <stdlib.h>
bool eq_types_something(int k);         /* equation.c: a key that types */
bool keypad_type(cursor_t *c, int k);
extern bool keypad_flat, keypad_line;   /* calc.c */


#define ITEM0   72
#define PITCH   25
#define TEXT_X  67
#define BADGE_X 40

//--- The frame and its bars (declared in os.h) -----------------------------------

__attribute__((noinline)) void os_clear(void)
{
    ELOG(elog_screen, __builtin_return_address(0));     /* V101CRASH: where the error log says the student was */
    /* EZ2: each pixel written once: the panel white by gint's dclear (a DMA fill), then the
       black border round the frame (4 rows above and below it, 6 columns each side; none in
       Full Screen). It was the panel black, then the frame white over it (most pixels twice,
       the second time 2 at a time by the CPU into uncached VRAM): on every full redraw */
    theme_sel_drop();           /* THEME1: a lit row drawn before is gone */
    theme_black_drop();         /* V103THEME: ... and a black page */
    theme_glass_drop();
    anim_clear();               /* V110MYTHEME */
    dclear(OS_WHITE);
    if(FR_Y > 0) {
        drect(0, 0, DWIDTH - 1, FR_Y - 1, OS_BLACK);
        drect(0, FR_Y + FR_H, DWIDTH - 1, DHEIGHT - 1, OS_BLACK);
    }
    if(FR_X > 0) {
        drect(0, FR_Y, FR_X - 1, FR_Y + FR_H - 1, OS_BLACK);
        drect(FR_X + FR_W, FR_Y, DWIDTH - 1, FR_Y + FR_H - 1, OS_BLACK);
    }
}

/* The image's columns left .. left + w - 1 (rows top .. top + h - 1) at frame x, y */
static void columns(int x, int y, bopti_image_t const *img, int left, int top, int w, int h)
{
    dsubimage(FR_X + x, FR_Y + y, img, left, top, w, h, DIMAGE_NONE);
}

void os_strip_rows(int y, bopti_image_t const *img, int top, int h, int split)
{
    int gap = split < OS_W ? split : OS_W - 1;
    columns(0, y, img, 0, top, split, h);
    for(int i = 0; i < FR_DR; i++) columns(split + i, y, img, gap, top, 1, h);
    if(split < OS_W) columns(at_right(split), y, img, split, top, OS_W - split, h);
    if(lang_cur) lang_strip(y, img, top, h);    /* V200LANG: the bar's words */
    /* V110FIXES: Casio's tab bar ends one row early (its last row is the page's white from the active tab on):
       in Full Screen that is a white line along the panel's edge, so the bar goes on to the last row
       (theme.c does the same for a theme in Casio's frame) */
    if(os_full_screen && y + h == FR_H) {
        uint16_t *q = gint_vram + DWIDTH * (DHEIGHT - 1);
        for(int x = 0; x < DWIDTH; x++) if(q[x] == 0xffff && q[x - DWIDTH] == 0) q[x] = 0;
    }
}

void os_strip(int y, bopti_image_t const *img, int split)
{
    os_strip_rows(y, img, 0, img->height, split);
}

/* GT5: the status pictures cut with "Rad" in them (the same 25 columns from
   x 77 as Calculate's) get Calculate's Deg / Gra word over it */
extern int ev_angle;
extern bopti_image_t img_calc_status_deg, img_calc_status_gra, img_status_list, img_stat_status,
                     img_eq_status_abi, img_dist_status, img_ps_status, img_calc_status;
char const *os_back_to;
void os_status(bopti_image_t const *img)
{
    anim_status();              /* V200ANIMALL */
    os_strip(0, img, OS_W);
    if(ev_angle != 0 /* ANGLE_RAD */ && (img == &img_status_list || img == &img_stat_status || img == &img_eq_status_abi
                         || img == &img_dist_status))
        columns(77, 0, ev_angle == 1 /* ANGLE_DEG */ ? &img_calc_status_deg : &img_calc_status_gra, 77, 0, 25, 23);
    settings_status_art(img);           /* Settings: the mode words */
    if(os_back_to && (img == &img_status_list || img == &img_stat_status || img == &img_dist_status || img == &img_ps_status
                      || img == &img_calc_status || img == &img_calc_status_deg || img == &img_calc_status_gra)) {
        /* EACT3: inside an eActivity strip: [HOME] and the page it goes back to, right of the mode words */
        int room = at_right(366) - 240 - 41, w = os_text_raw_width(OSF_MENU, os_back_to);
        /* (a long title: small letters, cut when they are too long too) */
        bool const small = w > room;
        if(small) { w = os_text_raw_width(OSF_SMALL, os_back_to); if(w > room) w = room; }
        int x = at_right(366) - w;
        card_cap(x - 41, 3, "HOME", OS_WHITE, OS_BLACK);
        if(small && os_text_raw_width(OSF_SMALL, os_back_to) <= room) os_text_raw(FR_X + x, FR_Y + 6, OSF_SMALL, OS_WHITE, os_back_to);
        else card_text(x, 3, room, OS_WHITE, false, os_back_to, 0, 22);
    }
}

/* V101GEOM2: the sim links no packed_assets.c (its pictures come unpacked) */
__attribute__((weak)) int assets_unpack_img(bopti_image_t const *img) { (void)img; return 1; }
__attribute__((weak)) int assets_unpack_rest(void) { return 1; }

void os_tabs(bopti_image_t const *img)
{
    os_strip(at_bottom(193), img, OS_SPLIT);
    anim_tabs(img);             /* V110MYTHEME */
}

//--- Popups ----------------------------------------------------------------------

/* Popup coordinates: the OS's own, in the middle of the panel */
/* v110g3d: a list drawn lower (3D Graph's "Enter Value" sits 26 down, measured) */
int popup_drop;
static int pop_dy;
#undef OS_Y
#define OS_Y ((DHEIGHT - OS_H) / 2 + pop_dy)
static void px(int x, int y, uint16_t c)
{
    if((unsigned)(OS_X + x) < DWIDTH && (unsigned)(OS_Y + y) < DHEIGHT)
        gint_vram[DWIDTH * (OS_Y + y) + OS_X + x] = c;
}

/* the checkerboard over h rows of w pixels (w even), the first row's first pixel black (V103PERF: 16 pixels at a time) */
__attribute__((optimize("O2")))
static void dim_checks(uint16_t *p, int w, int h)
{
    for(int y = 0; y < h; y++, p += DWIDTH) {
        uint16_t *q = p + (y & 1), *e = p + w;
        for(; q + 16 <= e; q += 16) { q[0] = OS_BLACK; q[2] = OS_BLACK; q[4] = OS_BLACK; q[6] = OS_BLACK; q[8] = OS_BLACK; q[10] = OS_BLACK; q[12] = OS_BLACK; q[14] = OS_BLACK; }
        for(; q < e; q += 2) *q = OS_BLACK;
    }
}

void popup_dim(void)
{
    m2_blink_drop();            /* INP2: nothing blinks behind a popup */
    anim_popup();               /* V110MYTHEME */
    if(theme_cur) { theme_popup_dim(); return; }    /* (what is lit behind it stays lit, dimmed: V110POLISH) */
    if(theme_behind_style() != BM_CASIO) { theme_dim_plain(); return; }     /* V200DIM: Behind Menus */
    /* Content rows only: the status bar stays as it is. One checkerboard
       over the whole frame */
    dim_checks(gint_vram + DWIDTH * (FR_Y + 24) + FR_X, FR_W, FR_H - 24);
}

/* V200HOLD: a box of one colour in VRAM (screen coordinates, on the screen), two pixels at a write */
__attribute__((optimize("O2")))
void os_fill(int x0, int y0, int x1, int y1, uint16_t c)
{
    typedef uint32_t __attribute__((may_alias)) two_t;
    uint32_t cc = (uint32_t)c << 16 | c;
    for(int y = y0; y <= y1; y++) {
        uint16_t *p = gint_vram + DWIDTH * y + x0;
        int n = x1 - x0 + 1;
        if(n > 0 && ((uintptr_t)p & 2)) { *p++ = c; n--; }
        for(; n >= 8; n -= 8, p += 8) { two_t *q = (two_t *)p; q[0] = cc; q[1] = cc; q[2] = cc; q[3] = cc; }
        while(n-- > 0) *p++ = c;
    }
}

/* a popup's panel, about to be drawn over the screen (os.h) */
void popup_surface(int x, int y, int w, int h)
{
    PANEL_BOX(x, y, w, h);
    theme_popup_shadow();       /* POLISH: its last 2 columns and rows are its shadow */
}
panel_ink_t const panel_plain = { OS_BLACK, OS_BLACK, 0, 0, 0, 0 }, panel_sign = { OS_BLACK, 0xf800, 0, 0, 0, 0 },
                  panel_blank = { OS_BLACK, OS_WHITE, 21, ERR_H - 14, 11, ERR_W - 15 };
/* one row of it, drawn n times from y down: found once as runs of a colour, each filled at once (V103PERF: it was a look at the
   bits, two comparisons and a multiplication for each of a panel's 55,608 pixels) */
__attribute__((optimize("O2")))
static void panel_row(uint8_t const *bits, int w, int r, int x, int y, int n, panel_ink_t const *ink)
{
    int i = r * w, end = i + w, b0 = 0, b1 = 0;
    if(r >= ink->b0 && r < ink->b1) { b0 = i + ink->c0; b1 = i + ink->c1; }
    if(y < 0) { n += y; y = 0; }
    if(y + n > DHEIGHT) n = DHEIGHT - y;
    x -= i;
    while(i < end) {
        int v = (bits[i >> 2] >> (6 - 2 * (i & 3))) & 3, a = i++, whole = v * 0x55;
        /* on to the first pixel that is another */
        while(i < end) {
            if(!(i & 3)) {
                while(i + 4 <= end && bits[i >> 2] == whole) i += 4;
                if(i >= end) break;
            }
            if(((bits[i >> 2] >> (6 - 2 * (i & 3))) & 3) != v) break;
            i++;
        }
        if(!v) continue;
        uint16_t c = v == 1 ? OS_WHITE : v == 2 ? ink->c2 : ink->c3;
        for(int s = a, e; s < i; s = e) {       /* (cut where the blank part begins and ends) */
            bool blank = s >= b0 && s < b1;
            e = blank ? b1 : s < b0 ? b0 : i;
            if(e > i) e = i;
            int x0 = x + s, x1 = x + e - 1;
            if(x0 < 0) x0 = 0;
            if(x1 > DWIDTH - 1) x1 = DWIDTH - 1;
            if(x0 <= x1) os_fill(x0, y, x1, y + n - 1, blank ? OS_WHITE : c);
        }
    }
}
void os_panel(uint8_t const *bits, int w, int r0, int r1, int x, int y, panel_ink_t const *ink)
{
    for(int r = r0; r < r1; r++) panel_row(bits, w, r, x, y + r, 1, ink);
}

#define POP_ROWS 5

/* THEME1: a list row's bar (popup coordinates: x 31-346, rows y-4 .. y+21,
   corners cut) takes the theme's selection colours */
int popup_bar_end;
bool popup_scrolls;             /* V101FIX: os.h POP_BAR_END (the bar to x 351, 347 by a scrollbar; was 346) */
bool popup_bar_short;           /* V110GEOM: the bar to 347 with no scrollbar (Geometry's View Window, cgemu) */
/* the end of the bar's top and bottom rows: the OS cuts the corner, CG100+ squares it */
#define POP_EDGE_END (os_extras ? POP_BAR_END : POP_BAR_END - 1)
int popup_row_more;             /* rows this much taller than 25 (catalog.c: the constants) */
static void lit_row(int y)
{
    int y1 = y + 21 + popup_row_more;
    theme_sel_rect(OS_X + 31, OS_Y + y - 3, OS_X + POP_BAR_END, OS_Y + y1 - 1);
    theme_sel_rect(OS_X + 32, OS_Y + y - 4, OS_X + POP_EDGE_END, OS_Y + y - 4);
    theme_sel_rect(OS_X + 32, OS_Y + y1, OS_X + POP_EDGE_END, OS_Y + y1);
}

static void bits1(int x, int y, uint32_t const *rows, int h, int w, uint16_t c);

/* V1APPS: the CSV lists' icons, 12 x 13 from the row's top + 2 (measured on
   OS 02.20, Matrix Tools > CSV > Load): a folder, and a page with its corner turned */
static uint16_t const folder_bits[13] = { 0, 0xfc00, 0xfe00, 0, 0xfff0, 0xfff0, 0xfff0, 0xfff0,
    0xfff0, 0xfff0, 0xfff0, 0xfff0, 0 };
static uint16_t const doc_bits[13] = { 0xfe00, 0xff00, 0xc380, 0xc3c0, 0xc3e0, 0xc060, 0xc060,
    0xc060, 0xc060, 0xc060, 0xc060, 0xffe0, 0xffe0 };
#define NODATA_Y 122
#define CSV_ERR_X 204
#define FN_X 180
#define FN_Y 120
/* The settings switch (26 x 15), on or off */
static void toggle(int x, int y, bool on, uint16_t c, bool named)
{
    if(named) anim_toggle(OS_X + x, OS_Y + y, OS_X + x + 25, OS_Y + y + 14, on);
    if(on) { bits1(x, y, toggle_on_bits, 15, 26, c); return; }
    uint32_t off[15];
    for(int r = 0; r < 15; r++) {
        uint32_t v = toggle_on_bits[r], o = 0;
        for(int b = 0; b < 26; b++) if((v >> (31 - b)) & 1) o |= 1u << (31 - (25 - b));
        off[r] = o;
    }
    bits1(x, y, off, 15, 26, c);
}

void popup_toggle(int x, int y, bool on, uint16_t c)
{
    toggle(x - FR_DR / 2, y - FR_DB / 2, on, c, true);
}

static void bits1(int x, int y, uint32_t const *rows, int h, int w, uint16_t c)
{
    for(int r = 0; r < h; r++)
        for(uint32_t i = 0, b = rows[r]; b && i < (unsigned)w; i++, b <<= 1)
            if(b >> 31) px(x + i, y + r, c);
}

/* row r (0 to 21) of number k's badge (0 up: 1 to 9, 0, A to Z), 24 pixels, the top bit the left one: a disc with the number cut out */
static uint32_t badge_ink(int k, int r)
{
    static uint8_t const edge[22] = { 12, 12, 10, 8, 6, 5, 5, 4, 4, 3, 3, 3, 3, 4, 4, 5, 5, 6, 8, 10, 12, 12 };
    uint32_t disc = 0xffffff >> 2 * edge[r] << edge[r];
    return r >= 4 && r <= 16 ? disc & ~((uint32_t)badge_marks[k][r - 4] << 7) : disc;
}

static void badge(int x, int y, int k, bool sel)
{
    if(k < 0 || k >= BADGES || !set_v[SI_OPTNUM]) return;
    for(int r = 0; r < 22; r++)
        for(int i = 0, b = badge_ink(k, r); i < 24 && (b || sel); i++, b = b << 1 & 0xffffff) {
            bool on = b >> 23;
            if(sel) on = !on;
            if(on) px(x + i, y + r, OS_BLACK);
            else if(sel) px(x + i, y + r, OS_WHITE);
        }
}

uint16_t popup_colours[POPUP_COLOURS] = { 0x0000, 0x001f, 0xf800, 0xf81f, 0x07e0, 0x07ff, 0xffe0 };

/* A 28 x 17 colour swatch with rounded corners, outlined in edge */
static void swatch(int x, int y, uint16_t fill, uint16_t edge)
{
    for(int r = 0; r < 17; r++)
        for(int c = 0; c < 28; c++) {
            int cx = c < 14 ? c : 27 - c, cy = r < 8 ? r : 16 - r;
            if(cx + cy == 0) continue;
            bool line = cx == 0 || cy == 0 || (cx == 1 && cy == 1);
            px(x + c, y + r, line ? edge : fill);
        }
}

/* V101SHEET2: Spreadsheet's Paint Style pictures (measured): the swatch's outline, a ring of the
   row's own colour, then solid (Normal) or every other pixel (Lighter), the corners left out */
void popup_style_icon(int x, int y, bool lighter, uint16_t ink, uint16_t bg)
{
    x -= FR_DR / 2;
    y -= FR_DB / 2;
    swatch(x, y, bg, ink);
    for(int r = 2; r <= 14; r++)
        for(int c = 2; c <= 25; c++) {
            if((r == 2 || r == 14) && (c == 2 || c == 25)) continue;
            if(!lighter || ((x + c + y + r) & 1)) px(x + c, y + r, ink);
        }
}

void popup_swatch(int x, int y, uint16_t fill, uint16_t edge)
{
    swatch(x - FR_DR / 2, y - FR_DB / 2, fill, edge);
}

bool popup_whole_frame;
int popup_fit;                  /* V101PROBSIM: see os.h */
int popup_typed = -1;
bool popup_right_picks = true;          /* v110g3d: off, RIGHT, LEFT and TOOLS do nothing (3D Graph's "Type:", measured) */
bool popup_settings_key;                /* v110g3d: the SETTINGS key closes the list (Settings itself, measured) */
int popup_from;
/* The status bar's ALPHA icon (lock: A-LOCK's), drawn there already: a small a in place of its A: Python, Memory's text editor.
   (the OS's: one bit a pixel, 10 rows) */
void os_mod_small(bool lock)
{
    static uint16_t const al[10] = { 0x7e00, 0xff00, 0xc300, 0x0300, 0x3f00, 0x7f00, 0xe300, 0xc300, 0xff00, 0x7d00 };   /* the lock's, 8 wide */
    static uint16_t const a1[10] = { 0x3f00, 0x7f80, 0x6180, 0x0180, 0x1f80, 0x3f80, 0x7180, 0x6180, 0x7fc0, 0x3ec0 };
    int x = FR_X + 16, y = FR_Y, x0 = x + (lock ? 3 : 5);
    drect(x0, y + 4, x + (lock ? 11 : 16), y + 17, OS_WHITE);
    if(lock) drect(x + 12, y + 14, x + 12, y + 17, OS_WHITE);
    for(int r = 0; r < 10; r++) for(int i = 0; i < 10; i++) if((lock ? al : a1)[r] >> (15 - i) & 1) dpixel(x0 + i + (lock ? 2 : 1), y + 8 + r, OS_BLACK);
}

int popup_ask_title_y = 45;
bool popup_ask_stretched;       /* V101SHEET2: the stretched panel with another title row (Delete Sheet?) */
bool popup_ask_framed;          /* V1DB: popup_frame's panel with the title at 45 (Database's Init All Atomic) */
bool popup_title_left;          /* APPS1: popup_choose's long lists: the title at the left */
char const *popup_title_more;
int popup_exit_key;             /* V1APPS: the key that closed popup_list (-1 returned) */   /* V1APPS: with popup_title_left, the title in blue and this after it in black ("Load" " \\DATA") */
static bool drawing_only;
void (*popup_art)(int i, int y, bool sel);
int (*popup_key)(int k);        /* V110PYTHON: os.h */
int popup_exit_also;
bool popup_ask_letters;
bool (*popup_ask_off)(void);
bool popup_art_rule;            /* V110FILES: popup_art draws only a rule (Large Text: os.h) */

static uint32_t const toggle_off_bits[17] = { 0x07fffe00, 0x1c000380, 0x300000c0, 0x63e00060,
    0x47f00020, 0xcff80030, 0x9ffc0010, 0x9ffc0010, 0x9ffc0010, 0x9ffc0010, 0x9ffc0010,
    0xcff80030, 0x47f00020, 0x63e00060, 0x300000c0, 0x1c000380, 0x07fffe00 };

/* An "on" toggle on the selected row, drawn in white (measured: Distribution's
   Settings > Label) */
static uint32_t const toggle_sel_bits[17] = { 0x07fffe00, 0x1c000380, 0x300000c0, 0x60007c60,
    0x4000fe20, 0xc001ff30, 0x8003ff90, 0x8003ff90, 0x8003ff90, 0x8003ff90, 0x8003ff90,
    0xc001ff30, 0x4000fe20, 0x60007c60, 0x300000c0, 0x1c000380, 0x07fffe00 };

/* The greyed badge (measured, Graph&Table's value rows): the disc's outline
   stays solid and its inside is dithered, the digit in the other phase;
   on the selected row the same picture inverted */
static void badge_grey(int x, int y, int k, bool sel)
{
    if(k >= BADGES || !set_v[SI_OPTNUM]) return;
    uint32_t on[24] = { 0 }, disc[24] = { 0 };
    for(int r = 0; r < 22; r++) {
        int first = -1, last = -1;
        for(int i = 0; i < 24; i++)
            if(badge_ink(k, r) >> (23 - i) & 1) {
                on[r] |= 1u << i;
                if(first < 0) first = i;
                last = i;
            }
        for(int i = first; i >= 0 && i <= last; i++) disc[r] |= 1u << i;
    }
    for(int r = 0; r < 22; r++)
        for(int i = 0; i < 24; i++) {
            bool b = false;
            if((disc[r] >> i) & 1) {
                bool edge = r == 0 || r == 21 || i == 0 || i == 23 || !((disc[r - 1] >> i) & 1)
                    || !((disc[r + 1] >> i) & 1) || !((disc[r] >> (i - 1)) & 1) || !((disc[r] >> (i + 1)) & 1);
                bool in = (on[r] >> i) & 1;
                b = edge || (in && !((i + r) & 1));
            }
            if(sel) px(x + i, y + r, b ? OS_WHITE : OS_BLACK);
            else if(b) px(x + i, y + r, OS_BLACK);
        }
}

/* Speed: a popup's key loop draws the screen behind it once (popup_under), and
   popup_list then draws only the rows that a key changed: "rows" below is
   ROWS_ALL for the whole popup, ROWS_LIST for the list inside the panel that
   is already there (it scrolled), or the row that was lit before (it and the
   row lit now are drawn again, and the row above each for its dotted line).
   The panel is white inside, so a row is cleared with a white band. */
bool popup_keep_under, popup_art_whole;
#define ROWS_ALL  -1
#define ROWS_LIST -2
void popup_under(void (*behind)(void), bool *first)
{
    if(*first || OS_SLOW) { if(behind) behind(); popup_dim(); }
    *first = false;
}

/* The first n characters of s. (Not snprintf's "%.*s": the calculator's libc,
   fxlibc, has no '*' in printf. It skips the star and takes the count as the
   string's address, which printed whatever is in memory there.) */
static void head(char *out, int size, char const *s, int n)
{
    if(n > size - 1) n = size - 1;
    if(n < 0) n = 0;
    memcpy(out, s, n);
    out[n] = 0;
}

/* V1APPS: the CSV file lists (popup_title_more set) draw their dotted rules a little
   differently: the one under the title to x 346, those between rows to 342, and the
   scrollbar over 125 rows (measured: Matrix Tools > CSV > Load) */
#define FILE_LIST (popup_title_left && popup_title_more)
static void title_rule(void)
{
    if(!FILE_LIST) { popup_row(ITEM0 - PITCH, false, true, false); return; }
    for(int x = 32; x <= 346; x += 2) px(x, ITEM0 - PITCH + 21, OS_BLACK);
}


/* V110FILES: System > CG100+ > Large Text: a list's or a question's choices in the maths font's letters
   (24 rows, as Calculate's lines and the System Manager's own rows; set close: OSF_LARGE), 3 px higher on the row, when every
   choice still fits its row; a list where one would not keeps the menu font for all (no mixed rows).
   Titles, pictures and icons stay as they are */
static bool large_on(void) { return os_extras && set_v[SI_LARGETEXT] == 1; }
static bool large_fits(int x, char const *s, int end) { return x + os_text_width(OSF_LARGE, s) <= end; }
static bool large_rows(popitem_t const *items, int n, int dx)
{
    if(!large_on()) return false;
    for(int i = 0; i < n; i++) {
        popitem_t const *it = &items[i];
        char const *l = it->label;
        int x = TEXT_X + dx, end = 344;
        if(it->flags & POP_PILL) return false;     /* (a button: popup_art draws it) */
        if(l[0] == '\x02') continue;
        if(l[0] == '\x04' || l[0] == '\x05' || l[0] == '\x06') { x += 20; l++; }
        else if(l[0] == '\x03') { x += 34; l += 2; }
        if(it->value && it->value[0] == '\x01') end = 300;
        else if(it->value) end = ((it->flags & POP_VALUE) ? 336 : 322) - os_text_width(OSF_LARGE, it->value) - 10;
        if(it->flags & (POP_TOGGLE_ON | POP_TOGGLE_OFF)) end = 290;
        if(it->flags & POP_CHEVRON) end = 326;
        if(popup_art && !popup_art_rule) end = 290;     /* (a picture at the row's end) */
        if(!large_fits(x, l, end)) return false;
    }
    return true;
}
static bool large_items(char const *const *items, int n, int x)
{
    if(!large_on()) return false;
    for(int i = 0; i < n; i++) if(!large_fits(x, items[i], 344)) return false;
    return true;
}

static void draw_rows(char const *title, popitem_t const *items, int n, int sel, int top,
                 void (*behind)(void), int rows)
{
    int rule_end = FILE_LIST ? 342 : 344;
    /* The screen behind the popup (drawn without dupdate), dimmed, then the panel */
    int page = !strncmp(title, "Settings", 8) ? LANG_SETTINGS : !strncmp(title, "Catalog", 7) ? LANG_CATALOG : LANG_APP;
    if(rows != ROWS_ALL) goto list;
    if(!popup_keep_under || (OS_SLOW && behind)) {
        pop_dy = 0;
        if(behind) behind();
        popup_dim();
    }
    pop_dy = popup_drop;
    if(popup_whole_frame) {
        popup_frame(POP_Y, popup_fit > 0 && popup_fit < POP_ROWS ? POP_H - PITCH * (POP_ROWS - popup_fit) : POP_H);
        if(sel != top && !(items[top].flags & POP_PILL)) title_rule();   /* under the title (measured: none over a button) */
    }
    else {
        popup_surface(POP_X, POP_Y, POP_W, POP_H);
        os_panel(pop_panel, POP_W, 0, POP_H, OS_X + POP_X, OS_Y + POP_Y, &panel_plain);
    }

    lang_page = page;      /* (after behind(): the app's own page) */
    char const *gt = popup_whole_frame ? strstr(title, " > ") : NULL;
    char const *gt2 = gt ? strstr(gt + 3, " > ") : NULL;
    if(gt2 && lang_cur) {       /* V200LANG: "... > Formato numero > Fijar decimales" is too long as well: the first two go */
        char mid[32];
        head(mid, sizeof mid, gt + 3, (int)(gt2 - gt - 3));
        if(os_text_width(OSF_MENU, "\xe5\x94") + os_text_width(OSF_MENU, mid) + os_text_width(OSF_MENU, gt2 + 3) + 40 > 275) title = gt2, gt = gt2, gt2 = NULL;
    }
    if(gt2) {
        /* "Tools > Graph Solve > ∫dx": a chevron between each pair */
        char part[3][32];
        head(part[0], 32, title, (int)(gt - title));
        head(part[1], 32, gt + 3, (int)(gt2 - gt - 3));
        snprintf(part[2], 32, "%s", gt2 + 3);
        if(lang_cur && !strcmp(part[0], "\xe6\x9e")) strcpy(part[0], "\xe5\x94");      /* V200LANG: not gt_graph.c's title_dots: the title is elsewhere */
        int w = 40;
        for(int i = 0; i < 3; i++) w += os_text_width(OSF_MENU, part[i]);
        if(lang_cur && w > 275) {       /* V200LANG: as below */
            w += os_text_width(OSF_MENU, "\xe5\x94") - os_text_width(OSF_MENU, part[0]);
            strcpy(part[0], "\xe5\x94");
        }
        int x = 191 - w / 2;
        for(int i = 0; i < 3; i++) {
            os_text(OS_X + x, OS_Y + 45, OSF_MENU, OS_BLACK, part[i]);
            x += os_text_width(OSF_MENU, part[i]);
            if(i < 2)
                for(int r = 0; r < 10; r++)
                    for(int b = 0; b < 6; b++)
                        if((chevron_bits[r] >> (7 - b)) & 1) px(x + 7 + b, 49 + r, OS_BLACK);
            x += 20;
        }
    }
    else if(gt) {
        /* "Settings > Angle": the OS draws the row chevron between the words,
           7 px after the first, the second 20 px after it (measured) */
        char first[32];
        head(first, sizeof first, title, (int)(gt - title));
        /* V200LANG: too long for the title (278 is, 275 is not: measured in five languages): "..." for the first */
        if(lang_cur && (gt == title || !strcmp(first, "\xe6\x9e") || os_text_width(OSF_MENU, first) + 20 + os_text_width(OSF_MENU, gt + 3) > 275)) strcpy(first, "\xe5\x94");
        int w1 = os_text_width(OSF_MENU, first);
        int x = 191 - (w1 + 20 + os_text_width(OSF_MENU, gt + 3)) / 2;
        os_text(OS_X + x, OS_Y + 45, OSF_MENU, OS_BLACK, first);
        for(int r = 0; r < 10; r++)
            for(int b = 0; b < 6; b++)
                if((chevron_bits[r] >> (7 - b)) & 1) px(x + w1 + 7 + b, 49 + r, OS_BLACK);
        os_text(OS_X + x + w1 + 20, OS_Y + 45, OSF_MENU, OS_BLACK, gt + 3);
    }
    else if(popup_title_left && popup_title_more) {
        os_text(OS_X + 43, OS_Y + 45, OSF_MENU, 0x001f, title);
        os_text(OS_X + 45 + os_text_width(OSF_MENU, title), OS_Y + 45, OSF_MENU, OS_BLACK, popup_title_more);
    }
    else {
        int tw = os_text_width(OSF_MENU, title);
        os_text(OS_X + (popup_title_left ? 43 : 191 - tw / 2), OS_Y + 45, OSF_MENU, OS_BLACK, title);
    }
    if(n == 0 && popup_whole_frame) title_rule();       /* V110PYTHON: Python's empty Variable (measured) */
    if(n == 0 && FILE_LIST) {
        /* V1APPS: an empty file list (measured: Matrix Tools > CSV > Load); other popups draw
           their panel with no rows first (the Variable list) and must stay blank */
        title_rule();
        os_text(OS_X + 192 - os_text_width(OSF_MENU, "No Data") / 2, OS_Y + NODATA_Y, OSF_MENU, OS_BLACK, "No Data");
    }

list:;
    lang_page = page;
    pop_dy = popup_drop;
    popup_scrolls = n > POP_ROWS || popup_bar_short;       /* V101FIX */
    bool checks = false;
    for(int i = 0; i < n; i++) if(items[i].flags & POP_CHECK_ANY) checks = true;
    int dx = checks ? 18 : 0;
    dx += popup_num_dx();       /* no badges: the text moves left */
    bool big = large_rows(items, n, dx);         /* V110FILES: Large Text */
    osfont_t LF = big ? OSF_LARGE : OSF_MENU, ly = big ? -3 : 0;

    for(int k = 0; k < POP_ROWS && top + k < n; k++) {
        int i = top + k, y = ITEM0 + PITCH * k;
        popitem_t const *it = &items[i];
        if(rows >= 0 && i != sel && i != rows) {
            /* the row above a row that changed: only its dotted line */
            if(i + 1 != sel && i + 1 != rows) continue;
            for(int x = 31; x <= POP_BAR_END; x++) px(x, y + 21, OS_WHITE);
            if((it->flags & POP_PILL) ? i < n - 1
               : (i + 1 != sel || (items[sel].flags & POP_PILL)) && k < POP_ROWS - 1 && !(popup_fit && i == n - 1))
                for(int x = 32; x <= rule_end; x += 2) px(x, y + 21, OS_BLACK);
            continue;
        }
        if(rows != ROWS_ALL) {
            /* (the lit row's bar covers its band but for the cut corners) */
            if(i == sel && !(it->flags & POP_PILL)) {
                if(!k) os_fill(OS_X + 31, OS_Y + y - 4, OS_X + POP_BAR_END, OS_Y + y - 4, OS_WHITE);
                os_fill(OS_X + 31, OS_Y + y + 21, OS_X + POP_BAR_END, OS_Y + y + 21, OS_WHITE);
            }
            else os_fill(OS_X + 31, OS_Y + (k ? y - 3 : y - 4), OS_X + POP_BAR_END, OS_Y + y + 21, OS_WHITE);
            if(k == 0 && popup_whole_frame && sel != top && !(it->flags & POP_PILL)) title_rule();      /* (measured: none over a button) */
        }
        bool s = (i == sel), lit = s;      /* lit: a pill row's button */
        uint16_t fg = s ? OS_WHITE : OS_BLACK;
        if(it->flags & POP_OFF) fg = OS_OFF_INK(s);
        if(it->flags & POP_PILL) {
            s = false;                         /* the button itself lights up */
            fg = OS_BLACK;
            if(i < n - 1)
                for(int x = 32; x <= 344; x += 2) px(x, y + 21, OS_BLACK);
        }
        else if(s) {
            popup_row(y, true, false, false);
        }
        else if((i + 1 != sel || (items[sel].flags & POP_PILL)) && k < POP_ROWS - 1 && !(popup_fit && i == n - 1)) {
            for(int x = 32; x <= rule_end; x += 2)
                px(x, y + 21, OS_BLACK);
        }
        /* a list that scrolls also has the line above its first row */
        if(k == 0 && !s && n > POP_ROWS && !popup_whole_frame)
            for(int x = 32; x <= 344; x += 2)
                px(x, y - 4, OS_BLACK);
        /* (measured: a toggle's row is not indented for the check column) */
        int bx = popup_whole_frame && (it->flags & (POP_TOGGLE_ON | POP_TOGGLE_OFF)) ? popup_num_dx() : dx;
        if(items[sel].flags & POP_VALUE) badge_grey(BADGE_X + bx, y - 2, i, s);
        else if(!popup_key) badge(BADGE_X + bx, y - 2, i, s);
        if(it->flags & POP_CHECK)
            for(int r = 0; r < 7; r++)
                for(int b = 0; b < 10; b++)
                    if((check_bits[r] >> (15 - b)) & 1) px(44 + b, y + 5 + r, s ? OS_WHITE : 0x001f);
        uint8_t lang = lang_cur;
        if(it->flags & POP_RAW) lang_cur = LANG_EN;     /* V200LANG */
        if(it->label[0] == '\x02') {           /* a label cut from the OS (icons) */
            uint8_t const *b = it->label[1] == '0' ? fmt_label0 : fmt_label1;
            int w = it->label[1] == '0' ? FMT_LABEL0_W : FMT_LABEL1_W, nb = (w + 7) / 8;
            for(int r = 0; r < 18; r++)
                for(int i = 0; i < w; i++)
                    if((b[r * nb + i / 8] >> (7 - i % 8)) & 1) px(TEXT_X + dx + i, y + r, fg);
        }
        else if(it->label[0] == '\x04' || it->label[0] == '\x05' || it->label[0] == '\x06') {
            /* V1APPS: a folder or a file in the CSV lists: its icon, the name 21 px on
               (V101SHEET2: \x06, a spreadsheet in Tools > File's lists: 14 on, measured) */
            bool folder = it->label[0] == '\x04';
            int ix = TEXT_X + bx + (folder ? 0 : 1);
            for(int r = 0; r < 13; r++)
                for(int b = 0; b < 12; b++)
                    if(((folder ? folder_bits : doc_bits)[r] >> (15 - b)) & 1) px(ix + b, y + 2 + r, fg);
            os_text_raw(OS_X + TEXT_X + bx + (it->label[0] == '\x06' ? 16 : 20), OS_Y + y + ly, LF, fg, it->label + 1);
        }
        else if(it->label[0] == '\x03') {      /* a colour swatch and its name */
            uint16_t fill = it->label[1] == '7' ? OS_WHITE : popup_colours[(it->label[1] - '0') % POPUP_COLOURS];   /* V101SHEET2: 7 White */
            swatch(TEXT_X + dx, y, s && fill == OS_BLACK ? theme_ink_colour() : fill, s && fill == OS_WHITE ? OS_BLACK : fg);   /* V101SHEET2: White lit, its edge black (measured) */
            os_text(OS_X + TEXT_X + dx + 34, OS_Y + y + ly, LF, fg, it->label + 2);
        }
        else os_text(OS_X + TEXT_X + bx, OS_Y + y + ly, LF, fg, it->label);
        if(popup_art) popup_art(i, y, (it->flags & POP_PILL) ? lit : s);
        lang_last = it->value != NULL;
        if(it->value && it->value[0] == '\x01')          /* icon: Fraction Result */
            bits1(304, y + 1, frac_icon_bits, 16, 17, fg);
        else if(it->value && (it->flags & POP_VALUE)) {
            int vw = os_text_width(LF, it->value);
            os_text(OS_X + 336 - vw, OS_Y + y + ly, LF, fg, it->value);
            for(int x = 337 - vw; x < 335; x++) px(x, y + 18, fg);
        }
        else if(it->value) {
            int vw = os_text_width(LF, it->value);
            os_text(OS_X + 322 - vw, OS_Y + y + ly, LF, fg, it->value);
        }
        lang_last = false;
        lang_cur = lang;
        if(popup_whole_frame && s && (it->flags & (POP_TOGGLE_ON | POP_TOGGLE_OFF)))
            anim_toggle(OS_X + 296, OS_Y + y, OS_X + 323, OS_Y + y + 16, it->flags & POP_TOGGLE_ON);
        if(popup_whole_frame && s && (it->flags & POP_TOGGLE_ON))
            bits1(296, y, toggle_sel_bits, 17, 28, OS_WHITE);
        else if(popup_whole_frame && !s && (it->flags & POP_TOGGLE_OFF))
            bits1(296, y, toggle_off_bits, 17, 28, OS_BLACK);
        else if(it->flags & (POP_TOGGLE_ON | POP_TOGGLE_OFF))
            toggle(297, y + 1, it->flags & POP_TOGGLE_ON, fg, !popup_whole_frame);
        if(it->flags & POP_CHEVRON)
            for(int r = 0; r < 10; r++)
                for(int b = 0; b < 6; b++)
                    if((chevron_bits[r] >> (7 - b)) & 1) px(333 + b, y + 4 + r, fg);
    }

    if(n > POP_ROWS && rows < 0) {
        int t0 = 68, t1 = 194, track = t1 - t0 + 1;
        if(rows == ROWS_LIST)
            for(int y = t0; y <= t1; y++)
                for(int x = 349; x <= 351; x++) px(x, y, OS_WHITE);
        int len = track * POP_ROWS / n;
        /* measured over 10 rows in Distribution: 68, 80, 93, 105, 118, 131 */
        int y0 = popup_whole_frame ? t0 + (track - 1) * top / n : t0 + (track * top + n / 2) / n;
        int y1 = y0 + len - 1;
        if(popup_whole_frame) {
            /* both ends cut from the 126 rows, each rounded on its own (fits
               7 to 26 items, Graph&Table; Statistics' 19 Settings) */
            int h = FILE_LIST ? 125 : 126;
            y0 = t0 + h * top / n;
            y1 = t0 + h * (top + POP_ROWS) / n - 1;
        }
        if(y1 > t1) { y1 = t1; y0 = t1 - len + 1; }
        for(int y = y0; y <= y1; y++) px(350, y, OS_BLACK);
        for(int y = y0 + 1; y < y1; y++) { px(349, y, OS_BLACK); px(351, y, OS_BLACK); }
    }
    popup_scrolls = false;
    lang_page = LANG_APP;
    pop_dy = 0;
    if(!drawing_only) dupdate();
}

static void draw(char const *title, popitem_t const *items, int n, int sel, int top,
                 void (*behind)(void))
{
    draw_rows(title, items, n, sel, top, behind, ROWS_ALL);
    ELOG(elog_popup, title);    /* V101CRASH: (after behind(): its os_clear forgets the last one) */
}

void popup_draw(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void))
{
    int top = sel >= POP_ROWS ? sel - POP_ROWS + 1 : 0;
    bool was = drawing_only;
    drawing_only = true;
    draw(title, items, n, sel, top, behind);
    drawing_only = was;
}

/* V1DB: popup_draw scrolled to top (Database's search lists put the found row first) */
void popup_draw_top(char const *title, popitem_t const *items, int n, int sel, int top, void (*behind)(void))
{
    bool was = drawing_only;
    drawing_only = true;
    draw(title, items, n, sel, top, behind);
    drawing_only = was;
}

/* The row of n that key k picks: 1-9, 0, then the letters on the keys, A to Z; or -1. Measured in the OS's lists of 19, 21 and 29 rows:
   A to L also without ALPHA, M on (the digits' and × ÷ + -) only after it */
int popup_pick(int k, int n, bool alpha)
{
    static uint8_t const keys[BADGES] = { K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9, K_0,
        K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS, K_TAN, K_LPAR, K_RPAR,
        K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    int const end = alpha ? BADGES : 22;
    for(int i = alpha ? 10 : 0; i < n && i < end; i++) if(k == keys[i]) return i;
    return -1;
}

int list_page(int k, int sel, int top, int vis, int n)
{
    if(k == K_PGDOWN) { int end = top + vis - 1; sel = sel < end ? end : sel + vis; if(sel >= n) sel = n ? n - 1 : 0; }
    if(k == K_PGUP) { sel = sel > top ? top : sel - vis; if(sel < 0) sel = 0; }
    page_on(k, sel, n);         /* V200HOLD */
    return sel;
}

/* cards.h's two that the menus use too: here, for cards.c is in Geometry and Financial's part, and a menu may not open that.
   card_key: which choice a key is (0 up), from the top of the whole list as Casio's popups count; 0 the tenth, then A to E,
   with ALPHA or (V200UX: as on HOME and in every popup) without; -1: none */
int card_key(int k, int n)
{
    bool const alpha = keypad_mod() == 2 || keypad_mod() == 3;
    if(!os_extras) return -1;
    return popup_pick(k, n < 15 ? n : 15, alpha);
}
int card_number(int x, int y, int i, uint16_t ink, uint16_t bg, int c0, int c1)
{
    static uint8_t const wide[15] = { 5, 3, 2, 1, 1, 0, 0, 0, 0, 0, 1, 1, 2, 3, 5 };
    if(popup_num_dx() || !os_extras || i > 14) return 0;       /* (Settings > Show Option Numbers off) */
    char const t[2] = { i < 9 ? '1' + i : i == 9 ? '0' : 'A' + i - 10, 0 };
    if(c0 < 0) c0 = 0;
    if(c1 > FR_H - 1) c1 = FR_H - 1;
    for(int r = 0; r < 15; r++) for(int c = wide[r]; c < 15 - wide[r]; c++)
        if(x + c >= 0 && x + c < FR_W && y + r >= c0 && y + r <= c1) gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + x + c] = ink;
    if(y + 3 >= c0 && y + 3 <= c1) os_text_raw(FR_X + x + (16 - os_text_raw_width(OSF_SMALL, t)) / 2, FR_Y + y + 3, OSF_SMALL, bg, t);
    return 19;
}

/* V200MENUNUM: the numbers of the full-screen menus (os.h): a badge of the OS's lists on the row, as there: its disc 12 px from the
   row's end and 6 from the text, in the middle of the row's height */
bool menu_nums(void) { return os_extras && set_v[SI_MENUNUM]; }
void menu_number(int y, int h, int i, bool lit)
{
    if(!menu_nums() || i < 0 || i >= BADGES) return;
    y += FR_Y + (h - 22) / 2;
    for(int r = 0; r < 22 && y + r < DHEIGHT; r++)
        for(uint32_t b = badge_ink(i, r) << 8, c = FR_X + MENU_NUM_X; b; b <<= 1, c++)
            if(b >> 31) gint_vram[DWIDTH * (y + r) + c] = lit ? OS_WHITE : OS_BLACK;
}
/* V200READING: a row's words (os.h, menu_list): the name, the shorter one, or the name on two small lines, broken at the space nearest its
   middle, as the OS breaks "Fundamental / Physical Constants" in a row twice as high */
#ifdef M2_HOST
/* (SIM_FITALL, tests/v200langtexttest.py: a name that none of its forms gets on one line, in the language on show) */
void menu_name_fit(char const *full, char const *list)
{
    int const room = 18 * 18;       /* (with Menu Numbers on) */
    char const *s = lang_short(full);
    int w = s ? os_text_raw_width(OSF_MATH, s) : 999, f = os_text_width(OSF_MATH, full);
    if(list && f > room) f = os_text_width(OSF_MATH, list);
    if(w < f) f = w;
    if(f > room) fprintf(stderr, "FIT row %d|%s|\n", f - room, full);
}
#endif
static void menu_words(int y, bool lit, char const *full, char const *list)
{
    uint16_t c = lit ? OS_WHITE : OS_BLACK;
    int const room = at_right(360) - MENU_X, x = FR_X + MENU_X;
    y += FR_Y;
#ifdef M2_HOST
    if(getenv("SIM_LONGNAME") && lit) { full = getenv("SIM_LONGNAME"); list = NULL; }     /* (v200readingtest: no name of ours is that long) */
#endif
    char const *const name = full;
    if(list && os_text_width(OSF_MATH, full) > room) full = list;
    if(os_text_width(OSF_MATH, full) <= room) { os_text(x, y, OSF_MATH, c, full); return; }
    char const *s = lang_short(name);       /* (V200LANGTEXT: the name fits in English, its translation doesn't) */
    if(s && os_text_raw_width(OSF_MATH, s) <= room) { os_text_raw(x, y, OSF_MATH, c, s); return; }
    s = TR(full);
    char a[64];
    int n = (int)strlen(s), cut = 0;
    if(n > (int)sizeof a - 1) n = sizeof a - 1;
    for(int i = 1; i < n; i++) if(s[i] == ' ' && abs(2 * i - n) < abs(2 * cut - n)) cut = i;
    memcpy(a, s, n);
    a[n] = 0;
    if(cut) a[cut] = 0;
    os_text_raw(x, y + (cut ? 1 : 6), OSF_SMALL, c, a);
    if(cut) os_text_raw(x, y + 12, OSF_SMALL, c, a + cut + 1);
}
/* V200SUBJSEARCH: that CATALOG searches here, said as My files says it: grey, at the right of the title; beside a long one there is no room:
   above it, in the status bar */
static void find_hint(char const *title)
{
    char const *h = "[CATALOG]: Search";
    int const x = at_right(376) - os_text_width(OSF_MENU, h);
    bool const by = x > os_text_width(OSF_MATH, title) + 10;
    os_text(FR_X + x, FR_Y + (by ? 27 : 3), OSF_MENU, by ? 0x8410 : OS_WHITE, h);
}
bool (*menu_find)(void);
/* V210NOTES: a list of long names (a subject's topics): the letters of the pop-up lists, rows of 20; what is before a tab (a topic's number)
   in a column of its own. No name is too long for it */
bool menu_small;
static int small_col(menu_name_t name, int n)
{
    int w = 0;
    for(int i = 0; i < n; i++) {
        char t[24];
        char const *s = name(i, false), *tab = strchr(s, '\t');
        if(!tab || tab - s > 23) continue;
        memcpy(t, s, (size_t)(tab - s));
        t[tab - s] = 0;
        int const l = os_text_raw_width(OSF_MENU, t);
        if(l > w) w = l;
    }
    return w ? w + 10 : 0;
}
static void small_words(int y, bool lit, char const *s, int col, bool sb)
{
    char t[120];
    snprintf(t, sizeof t, "%s", s);
    char *tab = strchr(t, '\t');
    int const x = FR_X + 10;
    uint16_t const c = lit ? OS_WHITE : OS_BLACK;
    if(tab) { *tab = 0; os_text_raw(x, y, OSF_MENU, lit ? OS_WHITE : 0x7bef, t); }
    char *l = tab ? tab + 1 : t;
    int const room = FR_X + list_end(sb) - 6 - x - col;
    for(int k = (int)strlen(l); k > 4 && os_text_width(OSF_MENU, l) > room; ) { while(k > 4 && l[k - 1] != ' ') k--; while(k > 4 && l[k - 1] == ' ') k--; strcpy(l + k, "..."); }
    os_text(x + col, y, OSF_MENU, c, l);
}
int menu_list(char const *title, menu_name_t name, int n, int *at, int *top)
{
    bool const small = menu_small;
    int const Y = 48, H = small ? 20 : 24;
    menu_small = false;
    bool (*const find)(void) = os_extras ? menu_find : NULL;
    menu_find = NULL;
    int const vis = (FR_H - Y) / H, col = small ? small_col(name, n) : 0;
    key_wait_release();
    while(1) {
        if(*at < *top) *top = *at;
        if(*at >= *top + vis) *top = *at - vis + 1;
        bool sb = n > vis;
        os_clear();
        db_title(title);
        if(find) find_hint(title);
        for(int r = *top, y = Y; r < n && page_row(y, H, Y, TO_PAGE); r++, y += H, page_row_end()) {
            bool lit = r == *at;
            if(lit) {
                drect(FR_X, FR_Y + y, FR_X + list_end(sb), FR_Y + y + H - 1, OS_BLACK);
                theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(sb), FR_Y + y + H - 1);
            }
            if(small) { small_words(FR_Y + y + 1, lit, name(r, false), col, sb); continue; }
            menu_number(y, H, r, lit);
            menu_words(y, lit, name(r, false), name(r, true));
            db_chevron(y, lit ? OS_WHITE : OS_BLACK);
        }
        if(sb) {
            int track = FR_H - Y - 2, t0 = Y + track * *top / n, t1 = Y + track * (*top + vis) / n - 1, x = FR_X + LIST_SB_X;
            drect(x, FR_Y + t0, x, FR_Y + t1, OS_BLACK);
            drect(x - 1, FR_Y + t0 + 1, x + 1, FR_Y + t1 - 1, OS_BLACK);
        }
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return -2;
        if(k == K_BACK) return -1;
        if(k == K_CATALOG && find) { if(find()) return -2; key_wait_release(); continue; }
        if(k == K_UP || k == K_DOWN) *at = list_step(k, *at, n);
        *at = list_page(k, *at, *top, vis, n);
        int key = menu_num_key(k, n);
        if(key >= 0) *at = key;
        if(key >= 0 || k == K_OK || k == K_RIGHT || k == K_EXE) return *at;
    }
}
int menu_num_key(int k, int n)
{
    if(!menu_nums()) return -1;
    if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); return -1; }
    int const mod = keypad_mod();       /* (a number after SHIFT or ALPHA picks no row, as in the pop-up lists) */
    int i = mod == 1 || mod == 4 ? -1 : popup_pick(k, n, mod != 0);
    keypad_mod_clear();
    if(i >= 0) os_key_last = K_EXE;     /* (the row opens as with EXE: its animation too) */
    return i;
}

/* V110AUDITGRAPH (measured): a key where a number can be typed, before its box is open: 1 it starts the number
   (every key that types: π, sin and √ too), -1 it was SHIFT or ALPHA (kept for the next key), 0 neither */
int popup_value_key(int k)
{
    if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); return -1; }
    if(k == K_COMMA && !keypad_mod()) return 0;
    if(!os_extras && keypad_mod() && (k == K_POW || k == K_FRAC)) return 0;
    return eq_types_something(k);
}

int popup_list(char const *title, popitem_t const *items, int n, int sel, void (*behind)(void))
{
    int top = 0;
    return popup_list_top(title, items, n, sel, &top, behind);
}

/* EZ1: popup_list that opens scrolled as *top was (the row picked kept on the
   screen) and leaves the scroll there: the real OS's Settings list stays put
   when a toggle is switched or a sub-list closes (measured: Calculate, rows
   5-9 with π√ Result lit stay 5-9 after OK) */
/* V110AUDITMATHS (measured in Calculate, Statistics, Spreadsheet and Financial): the key that opened a menu, and
   AC, close all of it from any depth ("Tools > Mode": back to the app, not to Tools); another menu's key does
   nothing in it. The menu is known by its title. */
int popup_closing;                      /* AC, or the key of the menu being left whole; the next key ends it (os_key_filter) */
static int menu_key(char const *title)
{
    static struct { char const *t; int k; } const m[5] = { { "Tools", K_TOOLS }, { "Settings", K_SETTINGS },
        { "Catalog", K_CATALOG }, { "Variable", K_VARIABLE }, { "Mode", K_TOOLS } };     /* (Financial's, from its title too) */
    for(int i = 0; i < 5; i++) if(!strncmp(title, m[i].t, strlen(m[i].t))) return m[i].k;
    return 0;
}

int popup_list_top(char const *title, popitem_t const *items, int n, int sel, int *at, void (*behind)(void))
{
    static int closed;
    int menu = menu_key(title);
    if(popup_closing && (popup_closing == K_AC || menu == popup_closing) && closed++ < 8) { popup_exit_key = K_AC; return -1; }
    closed = 0;
    int top = *at, was = ROWS_ALL, was_top = 0;
    if(sel < 0 || sel >= n) sel = 0;
    if(n == 0) sel = -1;
    if(top < 0 || top > n - POP_ROWS) top = n > POP_ROWS ? n - POP_ROWS : 0;
    if(top < 0) top = 0;
    popup_typed = -1;
    os_type_stop();
    bool drawn = false;
    int after_mod = 0, mod_was = 0;     /* V110AUDITGRAPH (measured): a digit after SHIFT or ALPHA picks no row.
                                           V110KEYS (measured): a letter badge's key does after ALPHA (2), whose letter it is */
    while(1) {
        if(sel < top) top = sel;
        if(sel >= top + POP_ROWS) top = sel - POP_ROWS + 1;
        if(n == 0) {        /* V1APPS: "No Data": only leaving does anything */
            draw_rows(title, items, n, 0, 0, behind, ROWS_ALL);
            int k = key_wait();
            if(k == K_BACK || (menu && k == menu) || (!strcmp(title, "Variable") ? k == K_OK || k == K_EXE : k == K_LEFT)      /* (Python's empty Variable, measured) */
               || k == K_AC || k == K_HOME) { sel = -1; popup_exit_key = k; break; }
            continue;
        }
        if(was >= 0 && (top != was_top || ((items[sel].flags ^ items[was].flags) & POP_VALUE))) was = ROWS_LIST;
        /* (art that draws outside its own row: the whole panel again, not the screen behind) */
        if(popup_art_whole && was != ROWS_ALL) { was = ROWS_ALL; popup_keep_under = true; }
        if(!behind && drawn) popup_keep_under = true;       /* V200DIM: (over what is on the screen: that is dimmed already) */
        draw_rows(title, items, n, sel, top, behind, OS_SLOW ? ROWS_ALL : was);
        popup_keep_under = false;
        drawn = true;
        was = sel; was_top = top;
        int k = key_wait();
        after_mod = mod_was;
        mod_was = k == K_ALPHA && mod_was != 2 ? 2 : k == K_SHIFT && mod_was != 1 ? 1 : 0;
        if(k == K_UP) sel = list_step(k, sel, n);
        if(k == K_DOWN) sel = list_step(k, sel, n);
        /* V110FIN (measured in Calculate and Financial): the page keys go to the page's end, then a page on; RIGHT
           opens a row that has a list and does nothing on the others; LEFT leaves a list a row opened, not the first */
        sel = list_page(k, sel, top, POP_ROWS, n);
        popup_from = sel;
        if(k == K_RIGHT && !(items[sel].flags & (POP_CHEVRON | POP_VALUE))) continue;
        if(k == K_LEFT && popup_title_left) continue;
        if(k == K_LEFT && !strstr(title, " > ") && (!os_extras || !strcmp(title, "Tools") || !strcmp(title, "Settings"))) continue;
        if(k == K_OK || k == K_EXE || k == K_RIGHT) break;
        if(items[sel].flags & POP_VALUE) {
            /* on a value the number keys type it (its badges are greyed). V110AUDITGRAPH (measured): so does every
               key that types, SHIFT's and ALPHA's too: π was a 7, sin and √ did nothing */
            int t = popup_value_key(k);
            if(t < 0) continue;
            if(t) { popup_typed = k; break; }
        }
        else if(popup_key) {
            int i = popup_key(k);
            if(i >= 0) {
                sel = i & ~(POP_PICK | POP_TOP);
                if(i & POP_PICK) goto done;
                if(i & POP_TOP) top = sel > n - POP_ROWS ? n > POP_ROWS ? n - POP_ROWS : 0 : sel;
            }
        }
        else if(after_mod != 1) {
            int i = popup_pick(k, n, after_mod == 2);
            if(i >= 0) { keypad_mod_clear(); sel = i; goto done; }
        }
        if(popup_exit_also && k == popup_exit_also) { sel = -1; popup_exit_key = k; break; }
        /* V110AUDITGRAPH: AC in a list with another title closes the ones it came from too */
        if((menu && k == menu) || k == K_AC) { popup_closing = k; sel = -1; popup_exit_key = k; break; }
        if(k == K_BACK || (k == K_LEFT && popup_right_picks) || k == K_HOME || (k == K_SETTINGS && popup_settings_key)) { sel = -1; popup_exit_key = k; break; }
    }
done:
    *at = top;
    key_wait_release();
    return sel;
}

int popup_menu(char const *title, char const *const *labels, int n, void (*behind)(void))
{
    popitem_t items[16];
    if(n > 16) n = 16;
    for(int i = 0; i < n; i++) { items[i].label = labels[i]; items[i].value = NULL; items[i].flags = 0; }
    return popup_list(title, items, n, 0, behind);
}


/* POPWRAP: a popup's text wraps by itself. Its lines, cut at '\n', then between words
   (a word wider than the line is cut between letters); returns how many. Text that fits is one line,
   drawn where it always was */
#define WRAP_MAX 16
#define WRAP_LINE 96
#define TEXT_END 354            /* the last column inside the frame: a line written to end there stays one line */
#define WRAP_END 342            /* where wrapped text ends */
typedef struct { char const *s; int n; } wline_t;
static bool wide(int x, char const *s) { return x + os_text_raw_width(OSF_MENU, s) > TEXT_END; }
static void put_line(int x, int y, uint16_t c, wline_t const *l)
{
    char t[WRAP_LINE];
    head(t, sizeof t, l->s, l->n);
    os_text_raw(OS_X + x, OS_Y + y, OSF_MENU, c, t);
}
/* (V200LANG: s is in the language on show already) */
static int wrap_text(char const *s, int x, wline_t *out, int n)
{
    while(s && *s && n < WRAP_MAX) {
        int len = 0, fit = 0, word = 0, comma = 0, room;
        char const *nl = lang_break(s);
        room = nl ? (int)(nl - s) : (int)strlen(s);
        char t[WRAP_LINE];
        head(t, sizeof t, s, room);
        if(room < WRAP_LINE && !wide(x, t)) fit = room;
        else while(len < room) {
            uint8_t c = (uint8_t)s[len];
            int k = len + ((c == 0x7f || (c >= 0xe5 && c <= 0xe9)) && len + 1 < room ? 2 : 1);  /* one character */
            if(k >= WRAP_LINE) break;
            head(t, sizeof t, s, k);
            if(x + os_text_raw_width(OSF_MENU, t) > WRAP_END && s[len] != ' ') break;
            if(s[len] == ' ') word = len;
            if(s[len] == ',') comma = k;
            len = fit = k;
        }
        if(fit < room && (word || comma)) fit = word ? word : comma;      /* (a function's arguments: no space in them) */
        if(!fit && room) fit = 1;
        out[n].s = s;
        out[n++].n = fit;
        s += fit;
        while(fit < room && *s == ' ') s++;
        if(*s == '\n') s++;
    }
    return n;
}
static void wrap_bar(int y0, int y1, int top, int shown, int n)
{
    int h = y1 - y0 + 1, a = y0 + h * top / n, b = y0 + h * (top + shown) / n - 1;
    for(int y = a; y <= b; y++) px(350, y, OS_BLACK);
    for(int y = a + 1; y < b; y++) { px(349, y, OS_BLACK); px(351, y, OS_BLACK); }
}

/* A question (Delete All? OK / Cancel): the error panel's frame stretched to
   132 rows from y 35, the title at the top left (x 43, y 45), the options
   from y 111 (measured on Graph&Table's Delete All). */
#define ASK_Y   35
#define ASK_H   132
#define ASK_ITEM0 111

static void stretched_panel(int y0, int h, int from)
{
    popup_surface(ERR_X, y0, ERR_W, h);
    /* the picture's first 14 rows and its last, its 15th in between as often as it takes */
    int x = OS_X + ERR_X, y = OS_Y + y0, mid = from > 14 ? from : 14;
    os_panel(err_panel, ERR_W, from, 14, x, y, &panel_blank);
    if(h - 14 > mid) panel_row(err_panel, ERR_W, 14, x, y + mid, h - 14 - mid, &panel_blank);
    os_panel(err_panel, ERR_W, ERR_H - 14, ERR_H, x, y + h - ERR_H, &panel_blank);
    /* V1APPS2: two pixels of the bitmap's lower right corner are white where
       the stretched dialog's frame is black (i_over1/2, measured) */
    px(ERR_X + ERR_W - 5, y0 + h - 3, OS_BLACK);
    px(ERR_X + ERR_W - 6, y0 + h - 2, OS_BLACK);
}

/* POPWRAP: the question's lines. Three fit the panel; it grows for two more (up to y 27, down to 197), then
   PGUP and PGDOWN scroll them */
#define ASK_TEXT 5
static int ask_top;
static int ask_lines(char const *title, wline_t *l)
{
    if(!lang_cur) return wrap_text(TR(title), 43, l, 0);
    char const *whole = lang_own(title, lang_cur);          /* V200LANG: ours of several lines; the OS's go line by line */
    if(whole) return wrap_text(whole, 43, l, 0);
    static char buf[192];
    snprintf(buf, sizeof buf, "%s", title);
    int n = 0;
    for(char *s = buf, *nl; s; s = nl) {
        nl = (char *)lang_break(s);
        if(nl) *nl++ = 0;
        n = wrap_text(TR(s), 43, l, n);
    }
    return n;
}
/* popup_ask's panel, drawn alone (V1APPS: also the dialog left dimmed under the next one) */
void popup_ask_draw(char const *title, char const *const *items, int n, int sel)
{
    wline_t l[WRAP_MAX];
    int nl = ask_lines(title, l), more = nl > 3 ? (nl < ASK_TEXT ? nl : ASK_TEXT) - 3 : 0;
    int y0 = ASK_Y - 5 * more, item0 = ASK_ITEM0 + 13 * more;
    /* (Graph&Table's, measured with its title row, has the whole frame) */
    int h = ASK_H + 18 * more + (n > 2 ? PITCH * (n - 2) : 0);     /* V110PYTHON: Yes, No, Cancel (measured) */
    if((popup_ask_title_y != 45 && !popup_ask_stretched) || popup_ask_framed) popup_frame(y0, h);
    else stretched_panel(y0, h, 0);
    /* V1APPS: a title of several lines ("[Mat_A.csv]\nAlready Exists\nOverwrite OK?"),
       18 apart, from 4 px lower (measured) */
    int ty = popup_ask_title_y - 5 * more + (nl > 1 ? 4 : 0);
    for(int i = 0; i < 3 + more && ask_top + i < nl; i++) put_line(43, ty + 18 * i, OS_BLACK, &l[ask_top + i]);
    if(nl > 3 + more) wrap_bar(ty, ty + 18 * (3 + more) - 2, ask_top, 3 + more, nl);
    /* V1APPS: the dotted rule over the first choice once it is not lit (measured) */
    bool big = large_items(items, n, TEXT_X);       /* V110FILES: Large Text */
    if(sel != 0) for(int x = 32; x <= 344; x += 2) px(x, item0 - 4, OS_BLACK);
    for(int k = 0; k < n; k++) {
        int y = item0 + PITCH * k;
        bool s = (k == sel);
        if(s)
            for(int r = y - 4; r <= y + 21; r++) {
                bool edge = (r == y - 4 || r == y + 21);
                int end = POP_BAR_END - (popup_num_dx() && !os_extras ? 5 : 0);       /* V110KEYS (measured) */
                for(int x = edge ? 32 : 31; x <= (edge ? end - 1 : end); x++) px(x, r, OS_BLACK);
            }
        if(s) lit_row(y);
        else if(n > 2 && k + 1 < n && k + 1 != sel) for(int x = 32; x <= 344; x += 2) px(x, y + 21, OS_BLACK);
        badge(BADGE_X, y - 2, k, s);
        os_text(OS_X + TEXT_X + popup_num_dx(), OS_Y + y - (big ? 3 : 0), big ? OSF_LARGE : OSF_MENU, s ? OS_WHITE : OS_BLACK, items[k]);
    }
}

int popup_ask(char const *title, char const *const *items, int n, void (*behind)(void))
{
    int sel = 0;
    bool first = true;
    wline_t l[WRAP_MAX];
    int last = ask_lines(title, l) - ASK_TEXT;
    ask_top = 0;
    os_type_stop();
    while(1) {
        popup_under(behind, &first);
        popup_ask_draw(title, items, n, sel);
        dupdate();
        os_hotkeys = true;          /* V110KEYS (measured): not a digit after SHIFT or ALPHA */
        int k;
        do k = popup_ask_off ? os_key_wait_watch(150) : key_wait();
        while(k < 0 && !(popup_ask_off && popup_ask_off()));
        os_hotkeys = false;
        if(k < 0) { sel = -1; break; }
        if(k == K_UP) sel = list_step(k, sel, n);
        if(k == K_DOWN) sel = list_step(k, sel, n);
        if(k == K_OK || k == K_EXE) break;
        if(!popup_ask_letters) {
            if(k == K_1 && n >= 1) { sel = 0; break; }
            if(k == K_2 && n >= 2) { sel = 1; break; }
            if(k == K_3 && n >= 3) { sel = 2; break; }
        }
        if(k == K_BACK || k == K_AC || k == K_HOME) { sel = -1; break; }     /* V110DAILY: HOME too (os_home_forced) */
        if(k == K_PGDOWN && ask_top < last) ask_top++;
        if(k == K_PGUP && ask_top > 0) ask_top--;
    }
    ask_top = 0;
    key_wait_release();
    return sel;
}
bool popup_clear_all(void (*behind)(void))
{
    static char const *const yes[2] = { "OK", "Cancel" };
    int was = popup_ask_title_y;
    popup_ask_title_y = 49;                 /* ("Delete All?", measured) */
    bool ok = popup_ask("Clear All?", yes, 2, behind) == 0;
    popup_ask_title_y = was;
    return ok;
}


/* BAT1: Casio's compact choice popup (System > Power Properties): the panel
   fits the rows, the title is left-aligned, the current choice is checked and
   the bar starts on the first row; rows apart are dotted. 1, 2, 3 pick at once.
   Returns the row picked, or -1 (BACK, AC). */
#define CH_Y      61
#define CH_TITLE  10
#define CH_ITEM0  37
#define CH_DX     18        /* the check column, as popup_list's */
#define CH_PLAIN_DX 0
/* KEYS1: plain: the title centred and no check column (the Clipboard popup of SHIFT 0,
   measured on OS 02.20: the same panel, rows and badges) */
static int choose(char const *title, char const *const *items, int n, int checked, void (*behind)(void), bool plain, int at)
{
    /* APPS1: more than five choices (System > Language, measured): the list popup's
       panel from y 35, five rows that scroll with its scrollbar, the title at the left.
       V101FIX (Sayer: "giac digits menu also not properly formatted"): five too (giac Digits);
       the compact panel holds four rows (its fifth ran off the screen at y 229, and 4 and 5
       did not pick) */
    if(n > 4 && n <= 16 && !plain) {
        popitem_t it[16];
        for(int k = 0; k < n; k++) it[k] = (popitem_t){ items[k], NULL, POP_CHECK_ANY | (k == checked ? POP_CHECK : 0) };
        bool wf = popup_whole_frame;
        popup_title_left = popup_whole_frame = true;
        int r = popup_list(title, it, n, at, behind);
        popup_title_left = false;
        popup_whole_frame = wf;
        return r;
    }
    int sel = at > 0 && at < n ? at : 0, dx = plain ? CH_PLAIN_DX : CH_DX;
    int cy = n == 4 && !plain ? 35 : CH_Y;      /* V200COUNTRY: four rows (System > Country) start where the list popup does (measured) */
    bool first = true, big = large_items(items, n, TEXT_X + dx);  /* V110FILES: Large Text */
    os_type_stop();
    while(1) {
        popup_under(behind, &first);
        popup_frame(cy, CH_ITEM0 + 6 + PITCH * n);
        int tx = plain ? (OS_W - os_text_width(OSF_MENU, title)) / 2 : 43;
        os_text(OS_X + tx, OS_Y + cy + CH_TITLE, OSF_MENU, OS_BLACK, title);
        /* BAT2: the rule under the title, when the bar is not on the first row
           (measured: bat2_ref/bat_popup_row2.png; as popup_list's) */
        if(sel != 0) popup_row(cy + CH_ITEM0 - PITCH, false, true, false);
        for(int k = 0; k < n; k++) {
            int y = cy + CH_ITEM0 + PITCH * k;
            bool scrolls = popup_scrolls;
            if(popup_num_dx() && !os_extras) popup_scrolls = true;      /* V110KEYS (measured): the lit row shorter with no numbers */
            popup_row(y, k == sel, k < n - 1, k == checked);
            popup_scrolls = scrolls;
            badge(BADGE_X + dx, y - 2, k, k == sel);
            os_text(OS_X + TEXT_X + dx + popup_num_dx(), OS_Y + y - (big ? 3 : 0), big ? OSF_LARGE : OSF_MENU, k == sel ? OS_WHITE : OS_BLACK, items[k]);
        }
        dupdate();
        os_hotkeys = true;          /* V110KEYS (measured): not a digit after SHIFT or ALPHA */
        int k = key_wait();
        os_hotkeys = false;
        if(k == K_UP) sel = list_step(k, sel, n);
        if(k == K_DOWN) sel = list_step(k, sel, n);
        if(k == K_PGUP || k == K_PGDOWN) sel = k == K_PGUP ? 0 : n - 1;       /* V110AUDITMATHS (measured) */
        if(!plain && (k == K_LEFT || k == K_RIGHT)) continue;          /* V110AUDITMATHS (measured) */
        if(k == K_OK || k == K_EXE || k == K_RIGHT) break;
        if(k == K_1 && n >= 1) { sel = 0; break; }
        if(k == K_2 && n >= 2) { sel = 1; break; }
        if(k == K_3 && n >= 3) { sel = 2; break; }
        if(k == K_4 && n >= 4) { sel = 3; break; }      /* V110DAILY: the fourth row too (HOME's Recent) */
        if(k == K_BACK || k == K_AC || k == K_LEFT || k == K_HOME) { sel = -1; break; }
    }
    key_wait_release();
    return sel;
}

int popup_choose(char const *title, char const *const *items, int n, int checked, void (*behind)(void))
{
    return choose(title, items, n, checked, behind, false, 0);
}

int popup_choose_at(char const *title, char const *const *items, int n, int checked, void (*behind)(void))
{
    return choose(title, items, n, checked, behind, false, checked);
}

int popup_plain(char const *title, char const *const *items, int n, void (*behind)(void))
{
    return choose(title, items, n, -1, behind, true, 0);
}

/* Number entry (X:, Y:, x Minimum:...): the error popup's panel without the
   icon, the label at (48, 86) in the menu font, the expression in the maths
   font at (54, 120), a 2-row underline at rows 144-145 from x 54 to 326
   (measured: Graph&Table x-Cal "Y:"). Returns true on EXE. */
bool keypad_type(cursor_t *c, int k);
int keypad_mod(void);
bool popup_input_right;
int popup_input_n;               /* V110AUDITMATHS: the old name's length: the underline is no shorter (measured) */
int popup_input_x;
int popup_input_pos;            /* V110AUDITGRAPH: where the cursor was when it returned: first -3 opens there again */
static bool input_box(char const *label, expr_t *e, void (*behind)(void), int first)
{
    cursor_t c = { e, first == -2 ? 0 : first == -3 && popup_input_pos < e->n ? popup_input_pos : e->n };   /* -2: cursor before the old value */
    if(first >= 0) keypad_type(&c, first);
    bool once = true, was_tall = false;
    int mod = -1, hi = 0, lo = 0;
    key_wait_release();
    while(1) {
        /* (the screen behind shows SHIFT and ALPHA in its status bar) */
        if(keypad_mod() != mod) { mod = keypad_mod(); once = true; }
        /* (an expression taller or wider than the line runs over the panel's edge) */
        { int w_, up_, down_;
          m2_measure(e, &w_, &up_, &down_);
          bool tall = up_ + down_ > 21 || w_ > 260;
          if(tall || was_tall) once = true;
          was_tall = tall;
          /* V110AUDITGRAPH: a fraction or a tall root went through the line and out of the panel: it grows to hold it */
          hi = lo = 0;
          if(!popup_input_right && !m2_empty(e)) { hi = up_ > 8 ? up_ - 6 : 0; lo = down_ > 28 ? down_ - 22 : 0; }
          if(lo > 56) lo = 56;
          if(hi + lo > 56) hi = 56 - lo; }
        popup_under(behind, &once);
        if(hi || lo) popup_frame(ERR_Y, ERR_H + hi + lo);
        else {
        popup_surface(ERR_X, ERR_Y, ERR_W, ERR_H);
        os_panel(err_panel, ERR_W, 0, ERR_H, OS_X + ERR_X, OS_Y + ERR_Y, &panel_blank);
        }
        os_text(OS_X + 48, OS_Y + 86, OSF_MENU, OS_BLACK, label);
        if(popup_whole_frame && m2_empty(e))   /* measured: just the cursor */
            for(int y = 120; y < 142; y++) { px(54, y, OS_BLACK); px(55, y, OS_BLACK); px(56, y, OS_BLACK); }
        else if(popup_input_right && popup_input_x) {
            /* V101SHEET2: Spreadsheet's Statistics "Cell Range:" (measured): from 162, under it to 326;
               empty, just the cursor */
            if(m2_empty(e))
                for(int y = 120; y < 142; y++) for(int x = 0; x < 3; x++) px(popup_input_x + x, y, OS_BLACK);
            else m2_draw(e, at_mid_x(popup_input_x), at_mid_y(120), &c);
            for(int x = popup_input_x; x <= 326; x++) { px(x, 144, OS_BLACK); px(x, 145, OS_BLACK); }
        }
        else if(popup_input_right) {
            /* V101SHEET: Spreadsheet's cell names (measured: "1st Cell:" A1, "Cell Range:"
               B1:B3): the underline from 312 - 30 per character to 326, the name on it */
            int x0 = 312 - 30 * (e->n > popup_input_n ? e->n : popup_input_n);
            if(x0 < 54) x0 = 54;
            if(m2_empty(e)) for(int y = 120; y < 142; y++) for(int x = 0; x < 3; x++) px(x0 + x, y, OS_BLACK);
            else m2_draw(e, at_mid_x(x0), at_mid_y(120), &c);
            for(int x = x0; x <= 326; x++) { px(x, 144, OS_BLACK); px(x, 145, OS_BLACK); }
        }
        else {
            /* v110g3d: cut at the end of its line (measured); CG100+ keeps the end being typed in sight */
            int y0_, y1_, x0_, x1_, over = 0;
            if(os_extras && c.e == e && c.pos == e->n) { int w_, u_, d_; m2_measure(e, &w_, &u_, &d_); over = w_ > 270 ? w_ - 270 : 0; }
            m2_clip_get(&y0_, &y1_, &x0_, &x1_);
            m2_clip_x(at_mid_x(54), at_mid_x(326));
            m2_draw(e, at_mid_x(54 - over), at_mid_y(120) + hi, &c);
            m2_clip_x(x0_, x1_);
        }
        if(!popup_input_right || (popup_whole_frame && m2_empty(e)))
            for(int x = 54; x <= 326; x++) { px(x, 144 + hi + lo, OS_BLACK); px(x, 145 + hi + lo, OS_BLACK); }
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) { popup_input_pos = c.e == e ? c.pos : e->n; key_wait_release(); return true; }
        if(k == K_BACK || k == K_HOME) { key_wait_release(); return false; }
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        keypad_type(&c, k);
    }
}
bool popup_input(char const *label, expr_t *e, void (*behind)(void), int first)
{
    bool flat = keypad_flat, line = keypad_line;
    if(!os_extras) keypad_flat = keypad_line = true;
    bool ok = input_box(label, e, behind, first);
    keypad_flat = flat;
    keypad_line = line;
    return ok;
}

/* V200UX: a tip (where something is, a fact) in the same panel: a blue i, where a mistake has Casio's red triangle. For the next message only */
bool popup_tip;
#define TIP_X1 (OS_X + 70 - ERR_X)      /* the triangle's place ends */
static void tip_icon(void)
{
    static uint8_t const half[10] = { 3, 6, 7, 8, 9, 9, 10, 10, 10, 10 };       /* the disc's rows, from its top */
    int const cx = ERR_X + 11 + 10, cy = ERR_Y + ERR_H / 2;
    for(int r = -10; r < 10; r++) {
        int h = half[r < 0 ? r + 10 : 9 - r];
        for(int c = -h; c < h; c++) {
            bool dot = c >= -2 && c < 2 && r >= -7 && r < -3, stem = c >= -2 && c < 2 && r >= -1 && r < 7;
            px(cx + c, cy + r, dot || stem ? OS_WHITE : 0x001f);
        }
    }
}
/* A message in the error panel (warning icon, a tip's i or popup_complete's tick); any key closes it. One line at
   y 104, two at 86 and 104 (measured: Graph&Table Modify "Equation does not / have a parameter ."),
   three at 78, 96, 114 (UX5). More (POPWRAP): the panel grows about its middle up to MSG_TEXT lines,
   then UP and DOWN scroll */
#define MSG_TEXT 7
int popup_msg3_y = 78;          /* (V101GEOM3, cgemu: Geometry's is 8 lower) */
/* V200LANG: a message's lines in the language on show: its own sentence, looked up whole ("one\ntwo"), or each
   line as the OS has it, with the line more the OS's own message can need. Then wrapped. at: where the first
   line goes when that is the OS's place for it, else 0 */
static int message_lines(char const *l1, char const *l2, char const *l3, wline_t *out, int *at)
{
    char const *l[3] = { l1, l2 && *l2 ? l2 : NULL, l3 };
    *at = 0;
    if(lang_cur && l[1]) {
        char all[192];
        snprintf(all, sizeof all, "%s\n%s%s%s", l1, l[1], l3 ? "\n" : "", l3 ? l3 : "");
        bool os = true;
        for(int i = 0; i < 3; i++) if(l[i] && *l[i] && !lang_os_word(l[i])) os = false;
        char const *t = os ? NULL : lang_own(all, lang_cur);
        if(t) return wrap_text(t, 72, out, 0);
    }
    if(lang_cur && !l3) {
        char const *up = l[1] ? NULL : lang_beside(l1, -1), *down = lang_beside(l[1] ? l[1] : l1, 1);
        if(up || down) {
            int n = up ? wrap_text(up, 72, out, 0) : 0, want = 1 + (up != NULL) + (l[1] != NULL) + (down != NULL);
            n = wrap_text(TR(l1), 72, out, n);
            if(l[1]) n = wrap_text(TR(l[1]), 72, out, n);
            n = wrap_text(down, 72, out, n);
            if(n == want) *at = up || l[1] ? 86 : 104;
            return n;
        }
    }
    int n = 0;
    for(int i = 0; i < 3; i++) if(l[i]) n = wrap_text(TR(l[i]), 72, out, n);
    return n;
}
static void err_panel_sign(void);
static void plain_err_panel(void);
static void done_sign(void);
static void done_disc(void);
/* V200ANIM: what was typed is wrong, or something failed: the panel shakes once. A plain note does not */
static void shake_if_wrong(char const *l1)
{
    static char const *const w[] = { "ERROR", "rror", "damaged", "Invalid", "Out of Domain", "does not", "Too " };
    for(unsigned i = 0; i < sizeof w / sizeof *w; i++) if(l1 && strstr(l1, w[i])) { anim_shake(); return; }
}
static void message_draw(wline_t const *l, int n, int top, int at, bool done)
{
    int shown = n < MSG_TEXT ? n : MSG_TEXT, y0 = ERR_Y, h = ERR_H;
    if(shown <= 3) { if(done) plain_err_panel(); else err_panel_sign(); }
    else {
        h += 18 * (shown - 3);
        y0 -= 9 * (shown - 3);
        stretched_panel(y0, h, 0);
        if(popup_tip && !done) tip_icon();
        else for(int r = 20; r < ERR_H - 14 && !done; r++)       /* the sign, still in the middle */
            for(int c = 11; c < 43; c++) {
                int i = r * ERR_W + c, v = (err_panel[i >> 2] >> (6 - 2 * (i & 3))) & 3;
                if(v > 1) px(ERR_X + c, ERR_Y + r, v == 2 ? OS_BLACK : 0xf800);
            }
    }
    if(done) done_sign();
    int ty = at ? at : shown == 1 ? 104 : shown == 2 ? 86 : shown == 3 ? popup_msg3_y : y0 + 6;
    for(int i = 0; i < shown; i++) put_line(72, ty + 18 * i, OS_BLACK, &l[top + i]);
    if(n > shown) wrap_bar(ty, ty + 18 * shown - 2, top, shown, n);
}
static void message(char const *l1, char const *l2, char const *l3, bool done, void (*behind)(void))
{
    if(!done && (work_no_message(l1) || part_told)) return;     /* V200STOP: what a stopped work would say is not so; V210PARTERR: nor what comes of a part that can't be opened */
    if(!done) ELOG(elog_message, l1, l2);       /* V101CRASH: "File damaged", no memory: a record in CG100P.LOG */
    wline_t l[WRAP_MAX];
    if(behind) behind();        /* NB1, V1SMALL: NULL = over what is on screen (gt_func's Linear Equation passed NULL: a jump to 0) */
    popup_dim();
    if(!done) shake_if_wrong(l1);
    int at, n = message_lines(l1, l2, l3, l, &at), top = 0;      /* (after behind(): it looks texts up too) */
    message_draw(l, n, 0, at, done);
    if(done && anim_opens()) {      /* V200ANIM: the green disc first, then its tick is drawn */
        done_disc();
        dupdate();
        if(behind) behind();
        popup_dim();
        message_draw(l, n, 0, at, done);
        anim_tick();
    }
    dupdate();
    os_type_stop();
    while(1) {
        int k = os_message_wait();      /* V110AUDITMATHS: SHIFT and ALPHA leave it up (measured) */
        if(n <= MSG_TEXT || (k != K_UP && k != K_DOWN)) break;
        if(k == K_UP && top > 0) top--;
        if(k == K_DOWN && top < n - MSG_TEXT) top++;
        message_draw(l, n, top, at, done);
        dupdate();
    }
    popup_tip = false;
    key_wait_release();
}
void popup_message(char const *l1, char const *l2, void (*behind)(void)) { message(l1, l2, NULL, false, behind); }
/* CG100+ (UX5): the same panel with three lines (the Formula Solver's reasons) */
void popup_message3(char const *l1, char const *l2, char const *l3, void (*behind)(void)) { message(l1, l2, l3, false, behind); }

/* Calculate's own error box puts a one-line reason under the sign (x 46) and a longer one on two rows beside
   it; what fits neither comes here */
bool popup_reason(char const *msg, char const *why, void (*behind)(void))
{
    wline_t l[WRAP_MAX];
    char const *m = TR(msg), *w = why ? TR(why) : NULL;
    if(!why) { if(wrap_text(m, 72, l, 0) <= 2) return false; }
    else {
        int n = lang_break(w) || strlen(w) > 63 || wide(46, w) ? wrap_text(w, 72, l, 0) : 1;
        if(n <= 2 && !lang_break(m)) return false;
    }
    message(msg, why, NULL, false, behind);
    return true;
}

/* For popups with their own rows (Distribution's Tail list): the question
   dialog's frame at any height, and a list row's selection bar and badge. */
void popup_frame(int y, int h)
{
    /* measured: the list popup's top corners over the question dialog's
       sides and bottom */
    stretched_panel(y, h, 16);
    popup_surface(POP_X, y, POP_W, h);
    os_panel(pop_panel, POP_W, 0, 16, OS_X + POP_X, OS_Y + y, &panel_plain);
    /* the cut edges' checks fall one row out at some heights: these pixels
       are black at every height */
    for(int r = 8; r < h - 8; r++) { px(POP_X, y + r, OS_BLACK); px(POP_X + POP_W - 1, y + r, OS_BLACK); }
    int b = y + h - 1;
    px(28, b - 7, OS_BLACK);
    for(int i = 0; i < 5; i++) px(356 - i, b - 5 + i, OS_BLACK);
}

void popup_row(int y, bool sel, bool dotted, bool checked)
{
    int y1 = y + 21 + popup_row_more;
    if(sel) {
        os_fill(OS_X + 32, OS_Y + y - 4, OS_X + POP_EDGE_END, OS_Y + y - 4, OS_BLACK);      /* (V200HOLD: no check per pixel) */
        os_fill(OS_X + 31, OS_Y + y - 3, OS_X + POP_BAR_END, OS_Y + y1 - 1, OS_BLACK);
        os_fill(OS_X + 32, OS_Y + y1, OS_X + POP_EDGE_END, OS_Y + y1, OS_BLACK);
        lit_row(y);
    }
    else if(dotted)
        for(int x = 32; x <= 344; x += 2) px(x, y1, OS_BLACK);
    if(checked)
        for(int r = 0; r < 7; r++)
            for(int b = 0; b < 10; b++)
                if((check_bits[r] >> (15 - b)) & 1) px(44 + b, y + 5 + r, sel ? OS_WHITE : 0x001f);
}

void popup_badge(int x, int y, int k, bool sel)
{
    badge(x, y, k, sel);
}

int popup_lines(char const *(*line)(int i), int n, int top, void (*behind)(void))
{
    int k;
    if(top > n - 5) top = n > 5 ? n - 5 : 0;
    key_wait_release();
    while(1) {
        behind();
        popup_dim();
        popup_frame(47, 144);
        for(int r = 0; r < 5 && top + r < n; r++) {
            char const *t = line(top + r);
            if(*t) os_text(OS_X + (*t == '\t' ? 55 : 43), OS_Y + 61 + 18 * r, OSF_MENU, OS_BLACK, t + (*t == '\t'));
        }
        if(n > 5)
            for(int y0 = 61 + 89 * top / n, y1 = 61 + 89 * (top + 5) / n - 1, y = y0; y <= y1; y++)
                for(int x = 350; x <= 352; x++) if(x == 351 || (y > y0 && y < y1)) px(x, y, OS_BLACK);
        popup_row(160, true, false, false);
        popup_badge(40, 158, 0, true);
        os_text(OS_X + 67 + popup_num_dx(), OS_Y + 160, OSF_MENU, OS_WHITE, "OK");
        dupdate();
        k = key_wait();
        if(k == K_UP && top > 0) top--;
        if(k == K_DOWN && top + 5 < n) top++;
        if(k == K_PGUP) top = top > 5 ? top - 5 : 0;
        if(k == K_PGDOWN) top = top + 10 <= n ? top + 5 : n > 5 ? n - 5 : 0;
        page_on(k, top, n - 4);     /* V200HOLD */
        if(k == K_OK || k == K_EXE || k == K_1 || k == K_BACK || k == K_AC || k == K_HOME) break;
    }
    key_wait_release();
    return k;
}

int popup_num_dx(void) { return set_v[SI_OPTNUM] ? 0 : -24; }

/* "Enter Value" (measured, Distribution): popup_input's expression and
   underline in a taller panel with the title at the top over a dotted rule */
bool popup_value(char const *title, expr_t *e, void (*behind)(void), int first)
{
    cursor_t c = { e, 0 };          /* (before the old value) */
    if(first >= 0) flat_type(&c, first, NULL);          /* V110AUDITMATHS: one line */
    bool once = true, was_tall = false;
    int mod = -1;
    key_wait_release();
    while(1) {
        if(keypad_mod() != mod) { mod = keypad_mod(); once = true; }
        /* (an expression taller or wider than the line runs over the panel's edge) */
        { int w_, up_, down_;
          m2_measure(e, &w_, &up_, &down_);
          bool tall = up_ + down_ > 21 || w_ > 260;
          if(tall || was_tall) once = true;
          was_tall = tall; }
        popup_under(behind, &once);
        popup_frame(53, 108);
        os_text(OS_X + 48, OS_Y + 67, OSF_MENU, OS_BLACK, title);
        for(int x = 32; x <= 344; x += 2) px(x, 108, OS_BLACK);
        m2_draw(e, at_mid_x(54), at_mid_y(120), &c);
        for(int x = 54; x <= 326; x++) { px(x, 144, OS_BLACK); px(x, 145, OS_BLACK); }
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) { key_wait_release(); return true; }
        if(k == K_BACK || k == K_HOME) { key_wait_release(); return false; }
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        flat_type(&c, k, NULL);
    }
}


//--- V1APPS: the CSV dialogs (Matrix and Statistics Tools > CSV) ------------------

/* The error panel without its warning sign (popup_input's) */
static void plain_err_panel(void)
{
    popup_surface(ERR_X, ERR_Y, ERR_W, ERR_H);
    os_panel(err_panel, ERR_W, 0, ERR_H, OS_X + ERR_X, OS_Y + ERR_Y, &panel_blank);
}

static void err_panel_sign(void)
{
    popup_surface(ERR_X, ERR_Y, ERR_W, ERR_H);
    static panel_ink_t const tip = { OS_BLACK, 0xf800, 20, ERR_H - 14, 11, TIP_X1 };
    os_panel(err_panel, ERR_W, 0, ERR_H, OS_X + ERR_X, OS_Y + ERR_Y, popup_tip ? &tip : &panel_sign);
    if(popup_tip) tip_icon();
}

static void wait_any_key(void)
{
    dupdate();
    os_type_stop();
    os_message_wait();
    key_wait_release();
}

/* The file's progress panel while it is read or written (measured, Matrix
   Tools > CSV, a 999-row file): the stretched panel from y 60, 108 rows; the
   file's name at (43, 74); a rounded bar 43-340, rows 130-142, filled blue to
   permille/1000 */
void popup_progress(char const *name, int permille)
{
    stretched_panel(60, 108, 0);
    os_text(OS_X + 43, OS_Y + 74, OSF_MENU, OS_BLACK, name);
    static uint8_t const in[13] = { 4, 2, 1, 1, 0, 0, 0, 0, 0, 1, 1, 2, 4 };   /* the ends' inset */
    for(int r = 0; r < 13; r++) {
        int y = 130 + r;
        if(r == 0 || r == 12) { for(int x = 47; x <= 336; x++) px(x, y, OS_BLACK); continue; }
        int a = 43 + in[r], b = 340 - in[r];
        px(a, y, OS_BLACK); px(b, y, OS_BLACK);
        if(r == 1 || r == 11) { px(a + 1, y, OS_BLACK); px(b - 1, y, OS_BLACK); }
        if(r == 2 || r == 10) { px(a + 1, y, OS_BLACK); px(b - 1, y, OS_BLACK); }
    }
    popup_progress_bar(permille, 0);
}
/* V200G3D: only its blue, when the rest is there and it has grown from was */
void popup_progress_bar(int permille, int was)
{
    for(int r = 3; r <= 9; r++) {
        int f0 = 46 + (r == 3 || r == 9 ? 2 : r == 4 || r == 8 ? 1 : 0);
        int f1 = f0 + (291 - 2 * (f0 - 46)) * permille / 1000;
        for(int x = f0 + (291 - 2 * (f0 - 46)) * was / 1000; x <= f1; x++) px(x, 130 + r, 0x001f);
    }
}

/* "Complete!": the panel with a green tick where the warning sign is
   (measured: Matrix Tools > CSV > Save As); any key closes it */
static uint32_t const done_ink[19] = { 0x03f80000, 0x0e0e0000, 0x38038000, 0x20008000, 0x6000c000,
    0x40004000, 0xc00c6000, 0x801c2000, 0x8c382000, 0x8e702000, 0x87e02000, 0x83c02000, 0xc1806000,
    0x40004000, 0x6000c000, 0x20008000, 0x38038000, 0x0e0e0000, 0x03f80000 };
static uint32_t const done_fill[19] = { 0, 0x01f00000, 0x07fc0000, 0x1fff0000, 0x1fff0000, 0x3fff8000,
    0x3ff38000, 0x7fe3c000, 0x73c7c000, 0x718fc000, 0x781fc000, 0x7c3fc000, 0x3e7f8000, 0x3fff8000,
    0x1fff0000, 0x1fff0000, 0x07fc0000, 0x01f00000, 0 };
static void done_sign(void)
{
    bits1(41, 103, done_ink, 19, 19, OS_BLACK);
    bits1(41, 103, done_fill, 19, 19, 0x07e0);
}
static void done_disc(void)
{
    uint32_t disc[19];
    for(int r = 0; r < 19; r++) { uint32_t v = done_fill[r]; disc[r] = v ? (0xffffffffu >> __builtin_clz(v)) & ~((1u << __builtin_ctz(v)) - 1) : 0; }
    bits1(41, 103, disc, 19, 19, 0x07e0);
}
void popup_complete(char const *text, void (*behind)(void)) { message(text, NULL, NULL, true, behind); }

/* "CSV error / in row [r] / or column [c]" (the OS's own strings, measured):
   three lines 18 apart from y 86, the numbers at x 205 */
void popup_csv_error(int row, int col, void (*behind)(void))
{
    if(behind) behind();
    popup_dim();
    anim_shake();
    err_panel_sign();
    char b[16];
    os_text(OS_X + 72, OS_Y + 86, OSF_MENU, OS_BLACK, "CSV error");
    os_text(OS_X + 72, OS_Y + 104, OSF_MENU, OS_BLACK, "  in row");
    os_text(OS_X + 72, OS_Y + 122, OSF_MENU, OS_BLACK, "  or column");
    snprintf(b, sizeof b, "[%d]", row);
    os_text(OS_X + CSV_ERR_X, OS_Y + 104, OSF_MENU, OS_BLACK, b);
    snprintf(b, sizeof b, "[%d]", col);
    os_text(OS_X + CSV_ERR_X, OS_Y + 122, OSF_MENU, OS_BLACK, b);
    wait_any_key();
}

/* "File Name:" (Save As): up to max letters and digits, typed with the alpha
   lock on as it opens (its icon in the status bar); ALPHA turns it off for
   digits, ALPHA again types one letter, SHIFT ALPHA locks it again. The name
   in the maths font from x 181 over a rule (181-326, rows 144-145); the
   cursor, popup_input's bar, at the insertion point (measured). EXE or OK
   with a name: true; BACK: false. */
extern bopti_image_t img_mod_shift, img_mod_alpha, img_mod_alock;
static char fn_letter(int k)
{
    static int const keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS,
        K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(int i = 0; i < 26; i++) if(keys[i] == k) return (char)('A' + i);
    return 0;
}
static int fn_alpha_next(int mode)
{
    if(!os_extras) return mode ? 0 : 1;     /* (as the OS: capitals, off) */
    /* ALPHA: upper -> lower -> off; from either lock, advance to the
       next unlocked case (upper lock -> lower, lower lock -> off). */
    switch(mode) {
    case 0: return 1; /* off -> upper */
    case 1: return 2; /* upper -> lower */
    case 2: return 0; /* lower -> off */
    case 3: return 2; /* locked upper -> lower */
    default: return 0; /* locked lower -> off */
    }
}
static char fn_digit(int k)
{
    static int const keys[10] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    for(int i = 0; i < 10; i++) if(keys[i] == k) return (char)('0' + i);
    return 0;
}
bopti_image_t const *popup_fn_icon;        /* the status icon as File Name closed (the OS keeps it there) */
char const *popup_filename_title;
/* the dialog's panel, its words and the name (V101SHEET2: also drawn again, dimmed, under the
   question that follows it: popup_filename_again) */
static char const *fn_label, *fn_title;
static char fn_name[FILE_NAME_MAX + 1];
static void (*fn_behind)(void);
char const *popup_filename_foot;    /* V110GEOM: os.h */
bool popup_filename_space;          /* V200NOTEFIND: [.] types a space (My files' words), and the foot is no Input Symbol */
bool popup_filename_empty;          /* V101GEOM3: EXE with nothing typed is taken (Geometry's label: none) */
bool popup_filename_end;            /* V200UX: the cursor after the old name (a theme's): os.h */
static int fn_x = FN_X;
void (*popup_filename_icon)(void);  /* V110PYTHON: os.h */
int (*popup_filename_type)(int k);
int popup_filename_x;
/* V110AUDIT: a name longer than its line (a theme's 15 letters, Geometry's text of 31) moves left under the cursor:
   the first letter shown. It ran out of the panel, and past 15 letters over the stack */
static int fn_from;
static int fn_width(char const *s, int n)
{
    char t[32];
    if(n > 31) n = 31;
    memcpy(t, s, n);
    t[n] = 0;
    return os_text_raw_width(OSF_MATH, t);
}
static void fn_panel(char const *title, char const *label, char const *name, int dy)
{
    char part[32];
    int len = (int)strlen(name), from = fn_from < len ? fn_from : 0, n = len - from, room = 330 - fn_x;
    if(n > 31) n = 31;
    while(n > 1 && fn_width(name + from, n) > room) n--;
    memcpy(part, name + from, n);
    part[n] = 0;
    if(popup_filename_foot) {
        /* (cgemu, Geometry's Option > Text) a tall panel: the label at the top, the line under it
           from the left, a dotted rule at 145 and the help under it */
        popup_frame(35, 168);
        os_text(OS_X + 48, OS_Y + 63, OSF_MENU, OS_BLACK, label);
        for(int x = 32; x <= 344; x += 2) px(x, 145, OS_BLACK);
        os_text(OS_X + 48, OS_Y + 151, OSF_MENU, OS_BLACK, popup_filename_foot);
    }
    else if(title) {
        popup_frame(53, 132);
        os_text(OS_X + 48, OS_Y + 67, OSF_MENU, OS_BLACK, title);
        for(int x = 32; x <= 344; x += 2) px(x, 108, OS_BLACK);
        os_text(OS_X + 48, OS_Y + 115, OSF_MENU, OS_BLACK, label);
    }
    else {
        plain_err_panel();
        os_text(OS_X + 48, OS_Y + 86, OSF_MENU, OS_BLACK, label);
    }
    os_text_raw(OS_X + fn_x, OS_Y + FN_Y + dy, OSF_MATH, OS_BLACK, part);
    for(int x = fn_x; x <= 326; x++) { px(x, 144 + dy, OS_BLACK); px(x, 145 + dy, OS_BLACK); }
}
void popup_filename_done(void) { fn_label = fn_title = NULL; fn_behind = NULL; }     /* V210DOC: they were a part's, which may go now */
void popup_filename_again(void)
{
    if(fn_behind) fn_behind();
    popup_dim();
    if(fn_label) fn_panel(fn_title, fn_label, fn_name, popup_filename_foot ? -24 : fn_title ? 24 : 0);
}
bool popup_filename(char const *label, char *name, int max, void (*behind)(void))
{
    /* V101SHEET2 (measured, Spreadsheet's File New / Save As): with a title, Select List No.'s
       taller panel: the title over a dotted rule at 108, the label at 115, the name on row 144 */
    char const *title = popup_filename_title;
    int dy = popup_filename_foot ? -24 : title ? 24 : 0;
    fn_x = popup_filename_foot ? popup_filename_empty ? 72 : 54 : popup_filename_x ? popup_filename_x : FN_X;     /* (cgemu: a label's line starts further in than a text's) */
    enum { M_NONE, M_UP, M_LOW, M_LOCK_UP, M_LOCK_LOW };
    int mode = M_LOCK_UP, pos = popup_filename_space || popup_filename_end ? (int)strlen(name) : 0;      /* (My files: after the letter that opened it) */
    bool shift = false, ok = false, shift_was = false;
    int mode_was = mode;
    bool old = popup_filename_end && name[0];
    fn_from = 0;
    key_wait_release();
    os_mod_own = true;
    while(1) {
        if(behind) behind();
        popup_dim();
        bopti_image_t const *mi = shift ? &img_mod_shift : mode == M_LOCK_UP || mode == M_LOCK_LOW ? &img_mod_alock
            : mode == M_UP || mode == M_LOW ? &img_mod_alpha : NULL;
        if(popup_filename_icon) popup_filename_icon();
        else if(mi) dsubimage(FR_X + 16, FR_Y, mi, 0, 0, 23, 23, DIMAGE_NONE);
        int n = (int)strlen(name);
        if(fn_from > pos) fn_from = pos;
        while(fn_width(name + fn_from, pos - fn_from) > 330 - fn_x) fn_from++;
        while(fn_from && fn_width(name + fn_from - 1, n - fn_from + 1) <= 330 - fn_x) fn_from--;
        fn_panel(title, label, name, dy);
        int cx = fn_x + fn_width(name + fn_from, pos - fn_from);
        if(old) {                               /* (the cursor is at its end, so all of it from fn_from on is on show) */
            os_fill(OS_X + fn_x - 1, OS_Y + 120 + dy, OS_X + cx - 1, OS_Y + 141 + dy, OS_BLACK);
            theme_sel_rect(OS_X + fn_x - 1, OS_Y + 120 + dy, OS_X + cx - 1, OS_Y + 141 + dy);
            os_text_raw(OS_X + fn_x, OS_Y + FN_Y + dy, OSF_MATH, OS_WHITE, name + fn_from);
        }
        m2_blink_mark(OS_X - FR_X + cx, OS_Y - FR_Y + 120 + dy, OS_X - FR_X + cx + 2, OS_Y - FR_Y + 141 + dy);   /* it blinks (measured) */
        for(int y = 120 + dy; y < 142 + dy; y++) for(int x = cx; x < cx + 3; x++) px(x, y, OS_BLACK);
        m2_blink_drawn();
        m2_blink_char(name[pos] ? fn_width(name + pos, 1) : 18);     /* V200CARET */
        dupdate();
        int k = key_wait();
        if(os_type_again()) { mode = mode_was; shift = shift_was; }
        else if(k != K_SHIFT && k != K_ALPHA) { mode_was = mode; shift_was = shift; }
        if(k == K_BACK || k == K_HOME) break;
        if((k == K_EXE || k == K_OK) && (n || popup_filename_empty)) {
            popup_fn_icon = mi; ok = true;
            fn_label = label; fn_title = title; fn_behind = behind;
            snprintf(fn_name, sizeof fn_name, "%s", name);
            break;
        }
        int own = popup_filename_type && k != K_LEFT && k != K_RIGHT && k != K_AC && k != K_DEL ? popup_filename_type(k) : 0;
        if(own < 0) continue;
        if(popup_filename_type) ;
        else if(k == K_SHIFT) {
            if(!os_extras) shift = !shift;
            else if(mode == M_UP) { mode = M_LOCK_UP; shift = false; }
            else if(mode == M_LOW) { mode = M_LOCK_LOW; shift = false; }
            else shift = !shift;
            continue;
        }
        else if(k == K_ALPHA) {
            if(shift) { mode = mode == M_LOW || mode == M_LOCK_LOW ? M_LOCK_LOW : M_LOCK_UP; shift = false; }
            else mode = fn_alpha_next(mode);
            continue;
        }
        shift = false;
        if(old && (mode != M_NONE ? fn_letter(k) : fn_digit(k))) { name[0] = 0; pos = n = 0; }
        old = false;
        if(k == K_CATALOG && popup_filename_foot && !popup_filename_space) {     /* V110AUDIT (cgemu): the foot's [CATALOG]: Input Symbol; the key did nothing */
            static char const *const sym[4] = { "'", "*", "/", "\x9C" };
            os_mod_own = false;
            int s = popup_menu("Catalog", sym, 4, behind);
            os_mod_own = true;
            if(s >= 0 && s < 4 && n < max) {
                memmove(name + pos + 1, name + pos, n - pos + 1);
                name[pos++] = sym[s][0];
            }
            continue;
        }
        if(k == K_LEFT && pos > 0) pos--;
        else if(k == K_RIGHT && pos < n) pos++;
        else if(k == K_AC) { name[0] = 0; pos = 0; }
        /* DEL: the letter before the cursor; at the start, the one after it (measured:
           DEL x5 on "Mat_A" with the cursor at the start leaves it empty) */
        else if(k == K_DEL && pos > 0) { memmove(name + pos - 1, name + pos, n - pos + 1); pos--; }
        else if(k == K_DEL && n) memmove(name, name + 1, n);
        else {
            char c = popup_filename_type ? own : popup_filename_space && k == K_DOT && pos ? ' ' : mode != M_NONE ? fn_letter(k) : fn_digit(k);
            if(!popup_filename_type && (mode == M_LOW || mode == M_LOCK_LOW) && c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if(c && n < max) {
                memmove(name + pos + 1, name + pos, n - pos + 1);
                name[pos++] = c;
                os_typed();
            }
            if(c && (mode == M_UP || mode == M_LOW)) mode = M_NONE;
        }
    }
    os_mod_own = false;
    key_wait_release();
    return ok;
}
