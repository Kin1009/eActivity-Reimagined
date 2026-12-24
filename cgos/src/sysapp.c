/* CG100+: the System app. "System Manager" is drawn like OS 02.20's (status
   bar; title in the maths font, blue, at y 24; rows of 24 px from y 48 with
   an icon at x 0, the name at x 36 and a chevron at x 360; the selected row
   is a black bar to x 378 with white text; 9 rows, so it scrolls, with a
   scrollbar at x 380-382). CG100+'s Full Screen sits in Display Settings. */
#include "os.h"
#include "osfont.h"
#include "sys_assets.h"
#include "theme.h"
#include "settings.h"
#include "lock.h"
#include "batt.h"
#include "batlog.h"
#include "badges.h"
#include "vars.h"
#include "advanced.h"
#include "giac_fb.h"
#include "oshook.h"
#include "owner.h"
#include "website.h"
#include "mytheme.h"
#include "country.h"
#include <stdlib.h>
#include <string.h>

#define BATT_ASK_H 159          /* measured (bat2_ref/bat_confirm.png) */

extern bopti_image_t img_sys_status;
void calc_save_settings(void);

/* APPS1: OS 02.20 has ten rows (Capture Format between CSV Format and User
   Name; emulator, tests/apps1_ref/sys_manager_*.png); the list keeps its place
   when the app is left and opened again (measured), until CG100+ restarts. */
/* SET2: with CG100+'s extras an eleventh row, CG100+ (its own settings, grouped: cg_page), after
   Casio's ten, so theirs keep their places */
#define ROWS_ALL 11
static bool cg_there;       /* the CG100+ row: only with something on its page (Level; sys_run asks once, adv_count is slow) */
#define ROWS (cg_there ? 11 : 10)
#define VIS  7
static char const *const names[ROWS_ALL] = { "Reset", "Version", "Language", "Country",
    LANG_ID(1999, "Display Settings"), LANG_ID(2000, "Power Properties"), LANG_ID(2001, "Battery Settings"), "CSV Format",
    "Capture Format", "User Name", "CG100+" };
/* which icon each row uses (sys_icons: 0-6 the OS's first seven, 7 CG100+'s, 8-10 cut in APPS1) */
static int const icon_of[ROWS_ALL] = { 0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 7 };
static int sel, top;

static void px(int x, int y, uint16_t c) { gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c; }

static void icon(int k, int y, bool hl)
{
    for(int r = 0; r < 24; r++)
        for(int c = 0; c < 32; c++) {
            uint16_t v = sys_icons[k][r][c];
            if(v == 0xffff) continue;
            if(hl) {
                int R = (v >> 11) << 3, G = ((v >> 5) & 63) << 2, B = (v & 31) << 3;
                int gr = R - G < 24 && G - R < 24 && G - B < 24 && B - G < 24;
                /* black and greys invert; BAT2: but the battery's black charge (measured:
                   bat2_ref/sysmenu_battery.png) */
                if(k == 6 && v == 0 && r >= 10 && r <= 17 && c >= 15 && c <= 21) ;
                else if(gr) v = 0xffff - v;
                else if((R > G ? R : G) < 140) v = 0xffff;       /* navy goes white */
            }
            px(c, y + r, v);
        }
}

/* APPS1: a lit icon as cut from the OS (the bar's black left out) */
static void icon_lit(int k, int y)
{
    for(int r = 0; r < 24; r++)
        for(int c = 0; c < 32; c++)
            if(sys_icons[k][r][c] != 0) px(c, y + r, sys_icons[k][r][c]);
}

static void chevron(int y, uint16_t c)
{
    for(int r = 0; r < 24; r++)
        for(int b = 0; b < 18; b++)
            if((sys_chevron[r] >> (17 - b)) & 1) px(at_right(360) + b, y + r, c);
}

/* 3 px scrollbar at x 380-382 over the rows (as Calculate's), hung on the
   right edge; its track ends the same distance above the bottom */
static void scrollbar(int n, int vis, int first)
{
    if(n <= vis) return;
    /* thumb length measured on the real screen (116 px for 7 of 9 rows);
       BOOT2: other lists in proportion (Power Properties: 3 of 4, 112 px) */
    int len = 116 * vis * 9 / (n * 7), t = 48 + (at_bottom(167) - len) * first / (n - vis), x = FR_X + LIST_SB_X;
    drect(x, FR_Y + t, x, FR_Y + t + len - 1, OS_BLACK);
    drect(x - 1, FR_Y + t + 1, x - 1, FR_Y + t + len - 2, OS_BLACK);
    drect(x + 1, FR_Y + t + 1, x + 1, FR_Y + t + len - 2, OS_BLACK);
}

static void title(char const *t)
{
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, t);
}

/* APPS1: the System Manager's own scrollbar (measured on the real 10-row list:
   rows 48-163 for the first 7, 98-214 for the last): a 167-row track, the
   thumb from the share of rows above the view to the share up to its end; the
   middle column whole, the outer two a row shorter at each end */
static void mgr_scrollbar(int n, int vis, int first)
{
    if(n <= vis) return;                /* V101FIX: no scrollbar, the bars run the whole width */
    int t = 48 + 167 * first / n, b = 48 + 167 * (first + vis) / n - 1, x = FR_X + LIST_SB_X;
    b += FR_DB * (first + vis) / n;
    drect(x, FR_Y + t, x, FR_Y + b, OS_BLACK);
    drect(x - 1, FR_Y + t + 1, x - 1, FR_Y + b - 1, OS_BLACK);
    drect(x + 1, FR_Y + t + 1, x + 1, FR_Y + b - 1, OS_BLACK);
}

static void draw_manager(void)
{
    title("System Manager");
    for(int i = top; i < top + VIS && i < ROWS; i++) {
        int y = 48 + 24 * (i - top);
        bool hl = i == sel;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(ROWS > VIS), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(ROWS > VIS), FR_Y + y + 23);
        }
        /* (APPS1's three icons have their lit pictures too: 11-13, as cut; and
           Language's, 14: the rule below is 15 pixels off for it, measured) */
        if(icon_of[i] >= 8 && hl) icon_lit(icon_of[i] + 3, y);
        else if(icon_of[i] == 2 && hl) icon_lit(14, y);
        else if(icon_of[i] == 3 && hl) icon_lit(15, y);     /* V200COUNTRY: Country's globe, as cut */
        else if(icon_of[i] >= 0) icon(icon_of[i], y, hl);
        os_text(FR_X + 36, FR_Y + y, OSF_MATH, fg, i == 9 && os_extras ? "Password/Username" : names[i]);     /* LOCK (lockui.c); (no room before the arrow for " & ") */
        chevron(y, fg);
    }
    mgr_scrollbar(ROWS, VIS, top);
}

void popup_toggle(int x, int y, bool on, uint16_t c);

#ifndef M2_HOST
#include "backlight.h"
#else
#define BACKLIGHT_MAX 34
static int sim_bl = 29;
static bool backlight_init(void) { return true; }
static int backlight_get(void) { return sim_bl; }
static void backlight_set(int l) { sim_bl = l; }
static int backlight_from_os_level(int l) { int t[6] = {0, 20, 24, 29, 31, 34}; return t[l]; }
#endif

/* Backlight Level: Casio's own page (cut from the real OS through Screen
   Receiver: bl_a = the page at level 1, bl_z = the slider band at level 5;
   any dot position rebuilds the real frames exactly). CG100+ has 34 steps
   where the OS has 5; the dot moves in finer steps along the same track. */
extern bopti_image_t img_bl_a, img_bl_z;

/* V110KEYS (measured): Casio's five levels, with the + off: the nearest */
static int os_step(int level)
{
    int best = 1;
    for(int l = 2; l <= 5; l++)
        if(abs(backlight_from_os_level(l) - level) < abs(backlight_from_os_level(best) - level)) best = l;
    return best;
}

static void draw_backlight(int level)
{
    /* the page is frame-anchored: status bar and body grow with Full Screen */
    os_clear();
    drect(FR_X, FR_Y, FR_X + FR_W - 1, FR_Y + 22, OS_BLACK);
    assets_unpack_img(&img_bl_a);
    dimage(FR_X, FR_Y, &img_bl_a);
    if(lang_cur) {                      /* V200LANG: the page's two lines are in the picture */
        drect(FR_X, FR_Y + 23, FR_X + FR_W - 1, FR_Y + 72, OS_WHITE);
        os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "Display Settings");
        os_text(FR_X + 18, FR_Y + 48, OSF_MATH, OS_BLACK, "Backlight Level");
    }
    int left = 66 + (level - 1) * 240 / (BACKLIGHT_MAX - 1);   /* dot's left column: 66 .. 306 */
    if(!os_extras) left = 66 + 60 * (os_step(level) - 1);
    if(left - 3 > 0) dsubimage(FR_X, FR_Y + 96, &img_bl_z, 0, 0, left - 3, 24, DIMAGE_NONE);
    drect(FR_X + left - 3, FR_Y + 96, FR_X + left + 14, FR_Y + 119, OS_WHITE);
    dsubimage(FR_X + left, FR_Y + 96, &img_bl_a, 66, 96, 12, 24, DIMAGE_NONE);
}

static os_next_t backlight_page(void)
{
    if(!backlight_init()) return GO_QUIT;
    int level = os_backlight > 0 ? os_backlight : backlight_get();
    if(level < 1) level = backlight_from_os_level(3);
    int start = level;
    os_next_t next = GO_QUIT;
    while(1) {
        draw_backlight(level);
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { next = GO_HOME; break; }
        if(!os_extras && (k == K_LEFT || k == K_RIGHT)) {       /* V110KEYS (measured): a level a key; OK and EXE do nothing */
            int l = os_step(level) + (k == K_RIGHT ? 1 : -1);
            if(l >= 1 && l <= 5) backlight_set(level = backlight_from_os_level(l));
            continue;
        }
        if(k == K_BACK || (os_extras && (k == K_OK || k == K_EXE))) break;
        if(k == K_LEFT && level > 1) backlight_set(--level);
        if(k == K_RIGHT && level < BACKLIGHT_MAX) backlight_set(++level);
    }
    if(level != start) { os_backlight = level; calc_save_settings(); }
    return next;
}

/* V103THEME2: Display Settings > Theme: one list, as System's own (Sayer
   20 Dec: "a better theme selector that's more simplistic"). A row per theme: a small chip of its
   colours (its page, bar, lit row, text and Casio's blue: never mapped by the theme in use,
   theme_raw_rect) and its name; Casio's check before the theme in use. Moving previews the theme at
   once: the whole screen is shown in the theme of the lit row. OK or EXE keeps it (saved); BACK
   (or HOME) goes back to the theme there was. UP / DOWN a row (round from the last to the first),
   PGUP / PGDOWN a page. The light themes come first, then the dark ones, then Femboy's four
   (Sayer: "at the very bottom of the themes"); the saved value is the palette's index, so a theme
   added later keeps every saved one. THEME2's cards (a small HOME per theme, six to a page) were a
   wall of pictures that showed the look only in miniature. */
#define TP_VIS  7               /* rows in view (as System Manager's) */
#define TP_MAX  48
#define TP_CX   26              /* the chip: x, width, height (in a 24 px row) */
#define TP_CW   44
#define TP_CH   18
#define TP_NX   80              /* the name */

/* a chip's colour: never one of the theme layer's tags (theme.h) */
static uint16_t tp_c(uint16_t c)
{
    return c == TH_T_DIM || c == TH_T_SEL || c == TH_T_SEL_INK || c == TH_T_INK || c == TH_T_GRID
        || c == TH_T_BLK || c == TH_T_BLK_INK ? c ^ 0x0020 : c;
}
static void tp_rect(int x0, int y0, int x1, int y1, uint16_t c)
{
    drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, tp_c(c));
}

/* theme t's chip, its top-left corner at x, y (frame): the page with its status bar on top, a line of
   text in its ink, a word in Casio's blue, and a lit row in its lit colour with text on it */
static void theme_chip(int t, int x, int y)
{
    palette_t const *p = theme_pal(t);
    tp_rect(x, y, x + TP_CW - 1, y + TP_CH - 1, p->bg);
    for(int r = 0; r < 4; r++)
        for(int i = 0; i < TP_CW; i++) px(x + i, y + r, tp_c(theme_card_bar(t, i, TP_CW, r)));
    tp_rect(x + 3, y + 1, x + 8, y + 2, p->bar_ink);
    tp_rect(x + 3, y + 6, x + 16, y + 7, p->ink);
    tp_rect(x + 19, y + 6, x + 26, y + 7, p->accent);
    tp_rect(x + 2, y + 10, x + TP_CW - 3, y + 15, p->sel);
    tp_rect(x + 5, y + 12, x + 18, y + 13, p->sel_ink);
    /* (rounded: the page's colour at the bar's corners, the frame's grey round it) */
    px(x, y, tp_c(0x8410)); px(x + TP_CW - 1, y, tp_c(0x8410));
}

/* the list's four groups (V110MYTHEME): one's own themes with "New Theme" on top, light themes, dark ones, then those
   with extras (Femboy's four, at the very bottom) */
#define TP_NEW 255
static uint8_t tp_order[TP_MAX];
static int tp_n, tp_k, tp_top, tp_cur;
static int theme_group(int t) { return t >= TH_CUSTOM ? 0 : palettes[t].extras ? 3 : theme_dark(t) ? 2 : 1; }

/* the list's rows, theme t's lit */
static void theme_rows(int t)
{
    int n = 0;
    tp_order[n++] = TP_NEW;
    for(int i = 0; i < theme_customs(); i++) tp_order[n++] = (uint8_t)(TH_CUSTOM + i);
    for(int pass = 1; pass < 4; pass++)
        for(int i = 0; i < theme_count && n < TP_MAX; i++)
            if(theme_group(i) == pass) tp_order[n++] = (uint8_t)i;
    tp_n = n;
    tp_k = 0;
    for(int i = 0; i < n; i++) if(tp_order[i] == t) tp_k = i;
    tp_top = tp_k - TP_VIS / 2;
    if(tp_top > n - TP_VIS) tp_top = n - TP_VIS;
    if(tp_top < 0) tp_top = 0;
}

/* the picker: the list scrolled to tp_top, the row tp_k lit, the theme kept is tp_cur */
static void draw_themes(void)
{
    title("Theme");
    bool sb = tp_n > TP_VIS;
    for(int i = tp_top; i < tp_top + TP_VIS && i < tp_n; i++) {
        int y = 48 + 24 * (i - tp_top), t = tp_order[i];
        bool hl = i == tp_k;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(sb), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(sb), FR_Y + y + 23);
        }
        if(t == tp_cur)
            for(int r = 0; r < 7; r++)
                for(int c = 0; c < 10; c++)
                    if((check_bits[r] >> (15 - c)) & 1) px(9 + c, y + 9 + r, hl ? OS_WHITE : 0x001f);
        /* the chip in a grey frame (a light chip on a light page still has an edge) */
        int cy = y + (24 - TP_CH) / 2, x0 = FR_X + TP_CX, y0 = FR_Y + cy;
        if(t == TP_NEW) {               /* (an empty one with a plus in it) */
            drect(x0 - 1, y0 - 1, x0 + TP_CW, y0 + TP_CH, fg);
            drect(x0, y0, x0 + TP_CW - 1, y0 + TP_CH - 1, hl ? OS_BLACK : OS_WHITE);
            drect(x0 + 17, y0 + 8, x0 + 26, y0 + 9, fg);
            drect(x0 + 21, y0 + 4, x0 + 22, y0 + 13, fg);
            os_text(FR_X + TP_NX, FR_Y + y + 2, OSF_MENU, fg, "New Theme");
            continue;
        }
        drect(x0 - 1, y0 - 1, x0 + TP_CW, y0 + TP_CH, hl ? OS_WHITE : 0x8410);
        theme_chip(t, TP_CX, cy);
        theme_raw_rect(x0, y0, x0 + TP_CW - 1, y0 + TP_CH - 1);
        os_text(FR_X + TP_NX, FR_Y + y + 2, OSF_MENU, fg, theme_pal(t)->name);
    }
    if(sb) scrollbar(tp_n, TP_VIS, tp_top);
}

static void theme_keep(int t)
{
    if(t != set_v[SI_THEME]) {
        set_v[SI_THEME] = (uint8_t)t;
        calc_save_settings();
    }
}

/* Returns 1: back to Display Settings, 0: HOME */
static int theme_page(void)
{
    mytheme_load();
    if(theme_cur >= TH_CUSTOM) theme_set(theme_cur);    /* (its file may have changed) */
    tp_cur = theme_cur;
    theme_rows(tp_cur);
    key_wait_release();
    mytheme_note(draw_themes);
    while(1) {
        draw_themes();
        dupdate();
        int key = key_wait(), t = tp_order[tp_k], edit = -1;
        if(key == K_HOME || key == K_BACK) {
            if(theme_cur != tp_cur) theme_set(tp_cur);
            return key == K_BACK;
        }
        bool copy = true;
        if(key == K_OK || key == K_EXE) {
            if(t != TP_NEW) {
                theme_keep(t);
                if(t != theme_cur) theme_set(t);
                return 1;
            }
            edit = tp_cur;
        }
        else if(key == K_TOOLS) {
            static char const *const own[4] = { "Edit", "Copy and Edit", "Delete", "Theme Files" };
            static char const *const others[2] = { "Copy and Edit", "Theme Files" };
            int p = t >= TH_CUSTOM && t != TP_NEW ? popup_menu("Tools", own, 4, draw_themes)     /* (TP_NEW is above TH_CUSTOM) */
                                              : popup_menu("Tools", others + (t == TP_NEW), 2 - (t == TP_NEW), draw_themes);
            if(p < 0) continue;
            if(t < TH_CUSTOM || t == TP_NEW) p = p || t == TP_NEW ? 3 : 1;
            if(p == 3) { mytheme_files(); continue; }
            if(p == 2) {
                static char const *const yn[2] = { "OK", "Cancel" };
                if(popup_ask("Delete Theme?", yn, 2, draw_themes) || !mytheme_delete(t, draw_themes)) continue;
                /* the ones after it move up: so does the one in use; the one in use deleted: Light */
                if(tp_cur == t) tp_cur = 0;
                else if(tp_cur > t) tp_cur--;
                theme_keep(tp_cur);
                theme_set(tp_cur);
                theme_rows(tp_cur);
                continue;
            }
            edit = t;
            copy = p == 1;
        }
        if(edit >= 0) {
            bool home;
            int r = mytheme_edit(edit, copy, &home, draw_themes);
            if(r >= 0) theme_keep(tp_cur = r);          /* (saved: in use) */
            theme_set(tp_cur);
            if(home) return 0;
            theme_rows(r >= 0 ? r : t);
            if(r < 0 && t != TP_NEW) theme_set(t);
            key_wait_release();
            continue;
        }
        int k = tp_k, n = tp_n;
        if(key == K_UP) k = k > 0 ? k - 1 : n - 1;
        if(key == K_DOWN) k = k < n - 1 ? k + 1 : 0;
        k = list_page(key, k, tp_top, TP_VIS, n);
        /* RIGHT: the next group's first theme (from Light: Dark); LEFT: this group's first, or from
           there the group before's (round from either end) */
        if(key == K_RIGHT || key == K_LEFT) {
            int g = theme_group(t);
            int want = key == K_RIGHT ? (g + 1) % 4 : k > 0 && theme_group(tp_order[k - 1]) == g ? g : (g + 3) % 4;
            for(int i = 0; i < n; i++) if(theme_group(tp_order[i]) == want) { k = i; break; }
        }
        if(k < tp_top) tp_top = k;
        if(k >= tp_top + TP_VIS) tp_top = k - TP_VIS + 1;
        /* the preview: the whole screen in that theme (New Theme: the one in use, which it starts from) */
        if(k != tp_k) theme_set(tp_order[k] == TP_NEW ? tp_cur : tp_order[k]);
        tp_k = k;
    }
}

void sys_preview(void) { draw_manager(); }      /* (mytheme.c) */

/* V1ONB: the Theme picker for the welcome tour's first choices (onboard.c); 0 when left with HOME */
int sys_theme_page(void) { return theme_page(); }

/* BAT1: System Manager > Power Properties, as OS 02.20's (tests/bat1_ref/):
   two rows of two lines, the name and under it the value, right-aligned; the
   selected row is a black bar with a chevron after the value. OK opens the
   choices in Casio's list popup (the current one checked, the bar on the first).
   The settings are the OS's own (keywait.c reads and writes them), so they
   are the same in and out of CG100+.
   V110FIXES: two more, CG100+'s own (only with its extras): Power Mode, the CPU clock
   (settings.c, lib/clock.h), and Start in CG100+ (the loader's start flag). Four rows of
   48 px do not fit, so with the extras the page shows three and scrolls a row at a time,
   with the scrollbar of the System Manager's list. */
/* V103POWER: Start in CG100+ can't work on this calculator: says why and what to do
   (true), over behind; false when it can */
bool sys_start_no(void (*behind)(void))
{
    int why = oshook_start_no();
    if(why == 1) popup_message("This OS can't start CG100+:", "flash it with Casio Unlocked", behind);
    else if(why == 2) popup_message("This loader can't start CG100+:", "Add apps with Casio Unlocked", behind);
    return why != 0;
}

#define WVIS 3
static int wsel, wtop;
static char const *const wnames[4] = { "Auto Power Off:", "Backlight:", "Power Mode:", "Start in CG100+:" };
static int wrows(void) { return os_extras ? 4 : 2; }
/* Battery Saver: a slower CPU; Normal (the default): the OS's own clock, never touched; Fast: a faster
   CPU while CG100+ works, the OS's clock while it waits (CLK1) */
char const *const sys_pm_names[3] = { "Battery Saver", "Normal", "Fast" };   /* V1ONB: the tour's last page too */
static char const *const on_names[2] = { "On", "Off" };
static char const *const off_names[2] = { "10 Min.", "60 Min." };
static int const off_ms[2] = { 600000, 3600000 };
static char const *const dim_names[3] = { "30 Sec.", "1 Min.", "3 Min." };
static int const dim_ms[3] = { 30000, 60000, 180000 };

static int choice(int ms, int const *table, int n)
{
    for(int i = 0; i < n; i++) if(table[i] == ms) return i;
    return 0;
}

/* row i's choices, and the one it has */
static char const *const *power_opts(int i, int *n, int *cur)
{
    if(os_extras && i < 2) {        /* V200BOOT: more of them (powertime.c) */
        *n = i ? PT_DIMS : PT_OFFS;
        *cur = i ? pt_dim() : pt_off();
        return i ? pt_dim_names : pt_off_names;
    }
    *n = i == 0 || i == 3 ? 2 : 3;
    *cur = i == 0 ? choice(os_off_ms(), off_ms, 2) : i == 1 ? choice(os_dim_ms(), dim_ms, 3)
         : i == 2 ? set_v[SI_POWERMODE] % 3 : set_v[SI_BOOTSTART] != 1;
    return i == 0 ? off_names : i == 1 ? dim_names : i == 2 ? sys_pm_names : on_names;
}

static void draw_power(void)
{
    title("Power Properties");
    for(int i = wtop; i < wrows() && i < wtop + WVIS; i++) {
        int y = 48 + 48 * (i - wtop);
        bool hl = i == wsel;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        int n, cur;
        char const *const *o = power_opts(i, &n, &cur);
        char const *v = o[cur];
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(wrows() > WVIS), FR_Y + y + 47, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(wrows() > WVIS), FR_Y + y + 47);
        }
        os_text(FR_X + 18, FR_Y + y, OSF_MATH, fg, wnames[i]);
        /* (V110KEYS, measured: "1 Min." is Casio's with a space after it) */
        int pad = !os_extras && i == 1 && cur ? os_text_width(OSF_MATH, " ") : 0;
        os_text(FR_X + at_right(360) - pad - os_text_width(OSF_MATH, v), FR_Y + y + 24, OSF_MATH, fg, v);
        if(hl) chevron(y + 24, fg);
    }
    scrollbar(wrows(), WVIS, wtop);
}

static os_next_t power_page(int row)
{
    wsel = row; wtop = row >= WVIS ? row - WVIS + 1 : 0;
    while(1) {
        draw_power();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;      /* back to the manager */
        if(k == K_UP) wsel = (wsel + wrows() - 1) % wrows();
        if(k == K_DOWN) wsel = (wsel + 1) % wrows();
        wsel = list_page(k, wsel, wtop, os_extras ? WVIS : 2, wrows());
        if(wsel < wtop) wtop = wsel;
        if(wsel >= wtop + WVIS) wtop = wsel - WVIS + 1;
        if(k == K_OK || k == K_EXE || k == K_RIGHT) {
            int n, cur;
            char const *const *o = power_opts(wsel, &n, &cur);
            if(os_extras && wsel < 2) {
                /* V200BOOT: the Backlight is never longer than Auto Power Off (Casio's rule too): when that changes
                   it, the page shows it and a box says why */
                int p = popup_choose_at(wnames[wsel], o, n, cur, draw_power);
                if(p >= 0 && (wsel ? pt_set_dim(p) : pt_set_off(p))) {
                    char l[40] = "Backlight is now ";
                    strcat(strcat(l, pt_dim_names[pt_dim()]), ",");
                    popup_message(l, "the same as Auto Power Off", draw_power);
                }
                continue;
            }
            int p = popup_choose(wnames[wsel], o, n, cur, draw_power);
            if(p >= 0 && wsel == 0) os_casio_set_off_ms(off_ms[p]);
            if(p >= 0 && wsel == 1) os_casio_set_dim_ms(dim_ms[p]);
            if(p < 0 || p == cur || wsel < 2) continue;
            if(wsel == 2) { set_v[SI_POWERMODE] = (uint8_t)p; calc_save_settings(); settings_power_apply(); }
            else if(p == 1 && lock_exists()) popup_message("The password needs this.", "Delete it first.", draw_power);     /* LOCK */
            else if(p == 1 || !sys_start_no(draw_power)) {      /* V103POWER: Off when it can't work, saying why */
                set_v[SI_BOOTSTART] = p == 0;
                settings_files_later();     /* V1HOOKS: CG100P.CFG and the start hook's entry, written later */
            }
        }
    }
}

/* BAT2: System Manager > Battery Settings, as OS 02.20's (tests/bat2_ref/, its
   code at 0x8039E150): one row, the battery type, selected, with a chevron.
   OK opens Casio's list popup (the current type checked, the bar on the first
   row); the pick, even the same type, is asked again in the OS's Warning
   (strings 0x7FA, 0x7FB: "Battery capacity detection / depends on battery
   type. OK?", OK or Cancel); OK sets it as the OS's setter does (batt.c). The
   type is the OS's own: the same in and out of CG100+, and the thresholds of
   the battery icon follow it. */
static char const *const batt_names[2] = { "Alkaline batteries", "Ni-MH" };
/* BATLOG1, V110FIXES: with the extras two more rows: Battery Log, and Battery Warning (V1HOOKS: CG100+'s
   own low-battery warning, batt.c), a switch */
static int bsel;
static int brows(void) { return os_extras ? 3 : 1; }

static void draw_battery(void)
{
    title("Battery Settings");
    for(int i = 0; i < brows(); i++) {
        int y = 48 + 24 * i;
        bool hl = i == bsel;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
        }
        os_text(FR_X + 18, FR_Y + y, OSF_MATH, fg, i == 0 ? batt_names[os_batt_type() == 2] : i == 1 ? "Battery Log" : "Battery Warning");
        if(i == 2) popup_toggle(at_right(344), y + 4, set_v[SI_BATTWARN] == 1, fg);
        else if(hl) chevron(y, fg);
    }
}

/* the warning sign (gt_graph.c's, the same picture) */
static int8_t const warn_sign[19][3] = {
    {3,-1,-1}, {5,2,-1}, {7,4,-1}, {7,6,-1}, {8,6,0}, {8,7,1}, {9,7,1}, {9,8,1}, {9,8,1}, {9,8,1},
    {9,8,0}, {9,8,-1}, {9,7,0}, {8,7,1}, {8,6,0}, {7,6,-1}, {7,4,-1}, {5,2,-1}, {3,-1,-1},
};

/* The OS's warning question: the (!) sign centred at x sx, its title 16 px on, a
   dotted rule, two lines, then n numbered choices; the choice, or n - 1 for BACK/AC */
static void warn_line(int y, char const *s)
{
    size_t n = strlen(s);
    if(n < 2 || strcmp(s + n - 2, " .")) { os_text(OS_X + 43, OS_Y + y, OSF_MENU, OS_BLACK, s); return; }
    char b[48];         /* "... name ." : the OS sets its last period 4 px nearer (measured) */
    memcpy(b, s, n - 1);
    b[n - 1] = 0;
    os_text(OS_X + 43, OS_Y + y, OSF_MENU, OS_BLACK, b);
    os_text(OS_X + 43 + os_text_width(OSF_MENU, b) - 4, OS_Y + y, OSF_MENU, OS_BLACK, ".");
}

/* -2 for HOME when home is set (the OS then leaves for HOME) */
static int warn_ask(int sx, char const *head, char const *l1, char const *l2,
    char const *const *labels, int n, void (*behind)(void), bool home)
{
    int sel = 0;
    bool first = true;
    key_wait_release();
    while(1) {
        popup_under(behind, &first);
        popup_frame(35, BATT_ASK_H - 25 * (2 - n));
        for(int r = 0; r < 19; r++)
            for(int k = -9; k <= 9; k++) {
                int d = k < 0 ? -k : k;
                if(d > warn_sign[r][0]) continue;
                gint_vram[DWIDTH * (OS_Y + 43 + r) + OS_X + sx + k] =
                    d > warn_sign[r][1] || d <= warn_sign[r][2] ? OS_BLACK : 0xffe0;
            }
        os_text(OS_X + sx + 16, OS_Y + 45, OSF_MENU, OS_BLACK, head);
        for(int x = 32; x <= 344; x += 2) gint_vram[DWIDTH * (OS_Y + 71) + OS_X + x] = OS_BLACK;
        warn_line(76, l1);
        warn_line(94, l2);
        if(sel != 0) popup_row(138 - 25, false, true, false);     /* the rule over OK (measured) */
        for(int i = 0; i < n; i++) {
            int y = 138 + 25 * i;
            popup_row(y, i == sel, false, false);
            popup_badge(40, y - 2, i, i == sel);
            os_text(OS_X + 67 + popup_num_dx(), OS_Y + y, OSF_MENU, i == sel ? OS_WHITE : OS_BLACK, labels[i]);
        }
        dupdate();
        int k = key_wait();
        if(n > 1 && (k == K_UP || k == K_DOWN)) sel = (sel + (k == K_UP ? n - 1 : 1)) % n;
        if(k >= K_1 && k < K_1 + n) { sel = k - K_1; break; }
        if(k == K_OK || k == K_EXE) break;
        if(k == K_BACK || k == K_AC || k == K_LEFT) { sel = n - 1; break; }
        if(k == K_HOME && home) { sel = -2; break; }
    }
    key_wait_release();
    return sel;
}

/* the OS's question: true for OK */
static bool battery_ask(void)
{
    static char const *const labels[2] = { "OK", "Cancel" };
    return warn_ask(141, "Warning", "Battery capacity detection", "depends on battery type. OK?",
        labels, 2, draw_battery, false) == 0;
}

static os_next_t battery_page(int row)
{
    bsel = row;
    while(1) {
        draw_battery();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;      /* back to the manager */
        if(k == K_UP) bsel = (bsel + brows() - 1) % brows();
        if(k == K_DOWN) bsel = (bsel + 1) % brows();
        bsel = list_page(k, bsel, 0, brows(), brows());
        if(bsel == 2) {
            if(k == K_OK || k == K_EXE) { set_v[SI_BATTWARN] = set_v[SI_BATTWARN] != 1; calc_save_settings(); }
            continue;
        }
        if((k == K_OK || k == K_EXE || k == K_RIGHT) && bsel == 1) {
            if(batlog_page(title)) return GO_HOME;
        }
        else if(k == K_OK || k == K_EXE || k == K_RIGHT) {
            int p = popup_choose("Battery Settings:", batt_names, 2, os_batt_type() == 2, draw_battery);
            if(p >= 0 && battery_ask()) os_batt_set_type(p + 1);
        }
    }
}

//--- APPS1: Reset, Version, Language, Country, CSV Format, Capture Format, User Name -------------
/* Each page as OS 02.20 draws it (emulator frames, tests/apps1_ref/sys_*.png). CG100+
   says so plainly where it cannot do what the OS does (a Reset of storage). */
void calc_reset_memory(void);
extern bopti_image_t img_sys_lang_art, img_sys_country_art, img_sys_country_art2, img_mod_alock;

/* the page's one row: its value, lit, with the chevron (as Battery Settings) */
/* System's Tools popups have the whole frame (measured: its bottom edge; as Distribution's) */
static int sys_list(char const *title, popitem_t const *it, int n, void (*behind)(void))
{
    popup_whole_frame = true;
    int r = popup_list(title, it, n, 0, behind);
    popup_whole_frame = false;
    return r;
}

static void value_row(int y, char const *v, bool hl)
{
    uint16_t fg = hl ? OS_WHITE : OS_BLACK;
    if(hl) {
        drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
        theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
    }
    os_text(FR_X + 18, FR_Y + y, OSF_MATH, fg, v);
    if(hl) chevron(y, fg);
}

/* a page of one value: OK (or EXE, RIGHT) opens the choices; returns GO_HOME or GO_QUIT */
static os_next_t one_value_page(void (*draw)(void), char const *ask, char const *const *opts, int n,
    int (*cur)(void), void (*pick)(int))
{
    while(1) {
        draw();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;
        if(k == K_OK || k == K_EXE || k == K_RIGHT) {
            int p = popup_choose(ask, opts, n, cur(), draw);
            if(p >= 0) pick(p);
        }
    }
}

/* Version: the OS's (CG100+ runs on OS 02.20); TOOLS has OS Update, which an add-in cannot do */
static void draw_version(void)
{
    title("Version");
    os_text(FR_X + 18, FR_Y + 66, OSF_MENU, OS_BLACK, "OS");
    os_text(FR_X + 18, FR_Y + 96, OSF_MATH, OS_BLACK, "02.20.0202");
    os_text(FR_X + 18, FR_Y + at_bottom(183), OSF_MENU, OS_BLACK, "(C) 2024 CASIO COMPUTER CO., LTD.");
}

/* V101TLB: the licence notice (GPL-3 section 5(d)) and where the source of what is in this file can be
   had, as the public README and NOTICE.md say it. Both builds: CG100+ is GPL-3.0-or-later from 1.0.0. */
static struct { int x, y; char const *s; } const licence_lines[] = {
    { 8, 52, "CG100+ is free software: GPL-3.0 or later," },
    { 8, 70, "no warranty. Source:" },
    { 22, 88, "github.com/PointOfPressure/cg100-plus" },
    { 22, 106, "(lib/: LGPL-3.0 or later)" },
    { 8, 132, "giac (C) Bernard Parisse, GPL-3.0 or later," },
    { 8, 150, "and gint-cu, both on branch v1giac:" },
    { 22, 168, "github.com/PointOfPressure/khicas-cg100" },
    { 22, 186, "github.com/PointOfPressure/gint-cu" },
};
static void draw_licence(void)
{
    title("Licence");
    for(int i = 0; i < (int)(sizeof licence_lines / sizeof *licence_lines); i++)
        os_text(FR_X + licence_lines[i].x, FR_Y + licence_lines[i].y, OSF_NARROW, OS_BLACK, licence_lines[i].s);
}
static os_next_t licence_page(void)
{
    while(1) {
        draw_licence();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT || k == K_EXE || k == K_OK) return GO_QUIT;
    }
}

static os_next_t version_page(void)
{
    while(1) {
        draw_version();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;
        if(k == K_TOOLS) {
            /* V1GIAC: the licence's notice (GPL-3 section 5(d)) as one more Tools item, with the extras only
               (Casio's own list stays one item). V101TLB: in both builds (CG100+ is GPL-3 without giac too),
               a page of its own with where the source is */
            static popitem_t const t[2] = { { "OS Update", NULL, 0 }, { "Licence", NULL, 0 } };
            int p = sys_list("Tools", t, os_extras ? 2 : 1, draw_version);
            if(p == 0)
                popup_message("OS Update: leave CG100+", "and use the OS's System app", draw_version);
            else if(p == 1 && licence_page() == GO_HOME)
                return GO_HOME;
        }
    }
}

/* Language and Country: the value, and Casio's picture under it */
static char const *const lang_names[6] = { LANG_RAW("English"), LANG_RAW("Espa\xe6\x12ol"), LANG_RAW("Fran\xe6\x08" "ais"),
    LANG_RAW("Italiano"), LANG_RAW("Portugu\xe6\x0b" "s"), LANG_RAW("Nederlands") };
static char const *const country_names[4] = { "International", "Portugal", "United Kingdom", "United States" };
static uint8_t const lang_order[6] = { LANG_EN, LANG_ES, LANG_FR, LANG_IT, LANG_PT, LANG_NL };
static void draw_language(void)
{
    title("Language");
    int l = 0;
    while(l < 5 && lang_order[l] != lang_cur) l++;
    value_row(48, lang_names[l], true);
    assets_unpack_img(&img_sys_lang_art);
    dimage(FR_X + at_mid_x(83), FR_Y + at_mid_y(107), &img_sys_lang_art);
}
static void draw_country(void)
{
    title("Country");
    value_row(48, country_names[country_cur], true);
    /* (in two halves: the globe has more colours than one picture holds) */
    assets_unpack_img(&img_sys_country_art); assets_unpack_img(&img_sys_country_art2);
    dimage(FR_X + at_mid_x(79), FR_Y + at_mid_y(104), &img_sys_country_art);
    dimage(FR_X + at_mid_x(178), FR_Y + at_mid_y(104), &img_sys_country_art2);
}
static int cur_language(void)
{
    int l = 0;
    while(l < 5 && lang_order[l] != lang_cur) l++;
    return l;
}
static int cur_country(void) { return country_cur; }
static void pick_language(int p)
{
    /* V200LANG: an OS whose texts are not where they are known to be (lang.c) */
    if(!lang_known()) { if(p != 0) popup_message("English only: the texts of", "this OS version are not known", draw_language); }
    else lang_choose(lang_order[p]);
}
static void pick_country(int p) { country_choose(p); }

/* CSV Format: three rows of two lines (as Power Properties), saved with the settings */
static int csel;
static char const *const sep_names[2] = { "Comma", "Semi-Colon" };
static char const *const dec_names[2] = { "Period", "Comma" };
static char const *const sub_names[2] = { "On", "Off" };
static char const *const csv_labels[3] = { "Separator:", "Decimal Separator:", "Import Sub Name:" };
static char const *csv_value(int i)
{
    return i == 0 ? sep_names[set_v[SI_CSVSEP] & 1] : i == 1 ? dec_names[set_v[SI_CSVDEC] & 1]
         : sub_names[set_v[SI_CSVSUB] == 1 ? 0 : 1];
}
static void draw_csv(void)
{
    title("CSV Format");
    for(int i = 0; i < 3; i++) {
        int y = 48 + 48 * i;
        bool hl = i == csel;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        char const *v = csv_value(i);
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 47, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 47);
        }
        os_text(FR_X + 18, FR_Y + y, OSF_MATH, fg, csv_labels[i]);
        os_text(FR_X + at_right(360) - os_text_width(OSF_MATH, v), FR_Y + y + 24, OSF_MATH, fg, v);
        if(hl) chevron(y + 24, fg);
    }
}
static bool csv_att;        /* the Attention note was left with HOME (shown again on return) */
static os_next_t csv_page(int row)
{
    csel = row;
    bool att = csv_att;
    csv_att = false;
    while(1) {
        if(att) {
            /* picking On, even again, shows the OS's note over the old setting; OK, EXE,
               BACK or AC then sets On; HOME leaves it as it was, the note waiting there
               if System is opened again next (emulator, OS 02.20) */
            static char const *const ok[1] = { "OK" };
            att = false;
            if(warn_ask(133, "Attention", "Only letters and numbers", "are allowed for sub name .",
                        ok, 1, draw_csv, true) == -2) {
                csv_att = true;
                return GO_HOME;
            }
            set_v[SI_CSVSUB] = 1;
            calc_save_settings();
            continue;
        }
        draw_csv();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;
        if(k == K_UP) csel = (csel + 2) % 3;
        if(k == K_DOWN) csel = (csel + 1) % 3;
        csel = list_page(k, csel, 0, 3, 3);
        if(k != K_OK && k != K_EXE && k != K_RIGHT) continue;
        char t[24];
        strcpy(t, csv_labels[csel]);
        int p;
        if(csel == 0) {
            p = popup_choose(t, sep_names, 2, set_v[SI_CSVSEP] & 1, draw_csv);
            if(p < 0) continue;
            set_v[SI_CSVSEP] = (uint8_t)p;
            if(p == 0) set_v[SI_CSVDEC] = 0;    /* a comma between values: the decimal point is a period */
        }
        else if(csel == 1) {
            p = popup_choose(t, dec_names, 2, set_v[SI_CSVDEC] & 1, draw_csv);
            if(p < 0) continue;
            /* the manual: with Comma as the separator, Comma cannot be chosen here */
            if(p == 1 && set_v[SI_CSVSEP] == 0) { popup_message("Condition ERROR", NULL, draw_csv); continue; }     /* V110KEYS (measured) */
            set_v[SI_CSVDEC] = (uint8_t)p;
        }
        else {
            p = popup_choose(t, sub_names, 2, set_v[SI_CSVSUB] == 1 ? 0 : 1, draw_csv);
            if(p < 0) continue;
            if(p == 0) { att = true; continue; }
            set_v[SI_CSVSUB] = 0;
        }
        calc_save_settings();
    }
}

/* Capture Format: Memory (.g4p) or Bitmap (.bmp). CG100+'s capture (capture.c)
   can only write .bmp; the setting is kept as the OS shows it */
static char const *const capture_names[2] = { "Memory", "Bitmap" };
static void draw_capture(void)
{
    title("Capture Format");
    value_row(48, capture_names[set_v[SI_CAPTURE] & 1], true);
}
static int cur_capture(void) { return set_v[SI_CAPTURE] & 1; }
static void pick_capture(int p)
{
    if(p == set_v[SI_CAPTURE]) return;
    set_v[SI_CAPTURE] = (uint8_t)p;
    calc_save_settings();
}

/* User Name: two lines of up to 19 characters (CG100P.USR), typed with the
   alpha lock on as the page opens (its icon in the status bar); ALPHA turns it
   off for digits. The lit line has Casio's pencil at its end. "ID" is the
   calculator's number, read where the OS reads it (website.c) */
#define UN_MAX 19
static char uname[2][UN_MAX + 1];
static int usel;
static bool ualock;
static uint16_t const pencil[15] = { 0x0018,0x003c,0x001e,0x00ce,0x01e4,0x03f0,0x07f0,0x0fe0,0x1fc0,0x3f80,
    0x7f00,0xfe00,0xfc00,0xf800,0xf000 };

static void user_load(void)
{
    if(lock_exists())                   /* LOCK: the names are the lock's */
        for(int i = 0; i < 2; i++) strncpy(uname[i], lock_name(i), UN_MAX);
    else owner_read(uname[0], uname[1]);     /* V110FIXES: the OS's own name, the one its off screen shows */
}
static void user_save(void)
{
    owner_write(uname[0], uname[1]);
    owner_changed();
    oshook_sync();                      /* (the power-off picture outside CG100+ carries it) */
}

static void draw_user(void)
{
    title("User Name");
    if(ualock) dsubimage(FR_X + 16, FR_Y, &img_mod_alock, 0, 0, 23, 23, DIMAGE_NONE);
    for(int i = 0; i < 2; i++) {
        int y = 48 + 72 * i;
        bool hl = i == usel;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
            for(int r = 0; r < 15; r++)
                for(int c = 0; c < 16; c++)
                    if((pencil[r] >> (15 - c)) & 1) px(at_right(362) + c, y + 4 + r, fg);
        }
        os_text_raw(FR_X + 18, FR_Y + y, OSF_MATH, fg, uname[i]);
        drect(FR_X + 18, FR_Y + y + 26, FR_X + at_right(359), FR_Y + y + 26, OS_BLACK);
    }
    os_text(FR_X, FR_Y + 96, OSF_MATH, 0x001f, "Organization");
    char id[16] = "ID: ";
    website_id(id + 4);                 /* V1APPS: the calculator's own ID, as the OS reads it */
    os_text(FR_X + 24, FR_Y + at_bottom(183), OSF_MENU, OS_BLACK, id);
}

/* the letter each key types with ALPHA (the orange legends) */
char sys_alpha_char(int k)
{
    static int const keys[27] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS,
        K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS,
        K_0, K_DOT };
    for(int i = 0; i < 27; i++) if(keys[i] == k) return i < 26 ? (char)('A' + i) : ' ';
    return 0;
}
char sys_digit_char(int k)
{
    static int const keys[11] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9, K_DOT };
    for(int i = 0; i < 11; i++) if(keys[i] == k) return "0123456789."[i];
    return 0;
}

static os_next_t user_page(void)
{
    user_load();
    usel = 0;
    ualock = true;
    uint8_t key[LOCK_KEY];              /* LOCK: with a password, the first change asks for it */
    bool have_key = !lock_exists();
    os_next_t next = GO_QUIT;
    while(1) {
        draw_user();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { next = GO_HOME; break; }
        if(k == K_BACK) break;
        if(k == K_UP || k == K_DOWN) { usel ^= 1; continue; }
        if(k == K_PGUP || k == K_PGDOWN) { usel = k == K_PGDOWN; continue; }
        if(k == K_ALPHA) { ualock = !ualock; continue; }
        if(!have_key && (k == K_TOOLS || k == K_DEL || k == K_AC || (ualock ? sys_alpha_char(k) : sys_digit_char(k)))) {
            have_key = lock_ask(key);
            continue;
        }
        if(k == K_TOOLS) {
            static popitem_t const t[1] = { { "Delete All", NULL, 0 } };
            if(sys_list("Tools", t, 1, draw_user) == 0) uname[0][0] = uname[1][0] = 0;
            continue;
        }
        char *s = uname[usel];
        int n = (int)strlen(s);
        if(k == K_DEL && n) s[n - 1] = 0;
        else if(k == K_AC) s[0] = 0;
        else if(k == K_OK || k == K_EXE) usel ^= 1;
        else {
            char c = ualock ? sys_alpha_char(k) : sys_digit_char(k);
            if(c && n < UN_MAX) { s[n] = c; s[n + 1] = 0; }
        }
    }
    if(have_key) {
        if(lock_exists()) lock_set_names(key, (char const (*)[UN_MAX + 1])uname);
        user_save();
    }
    lock_wipe(key, sizeof key);
    return next;
}

/* LOCK: with CG100+'s extras the row is Password & Username (lockui.c). Its rows as the System Manager's, then what
   ALPHA types (abc: 0 ABC, 1 abc, 2 123; -1: not said) */
void sys_names_draw(char const name[2][UN_MAX + 1], int cur, bool open, int abc)
{
    char id[16] = "";
    website_id(id);
    char const *const label[4] = { "Password", "Username", "Organization", "ID" };
    char const *const value[4] = { lock_exists() ? "On" : "None", name[0], name[1], id };
    title("Password & Username");
    for(int i = 0; i < 4; i++) {
        int y = 48 + 24 * i;
        bool hl = i == cur;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
        }
        os_text(FR_X + 8, FR_Y + y, OSF_MATH, fg, label[i]);
        int room = at_right(352) - 8 - os_text_width(OSF_MATH, label[i]) - 12;
        osfont_t f = OSF_MENU;
        while(f == OSF_MENU && os_text_width(f, value[i]) > room) f = OSF_SMALL;
        os_text_raw(FR_X + at_right(352) - os_text_width(f, value[i]), FR_Y + y + (f == OSF_MENU ? 3 : 7), f, fg, value[i]);
        if(!i) chevron(y, fg);
        else if(open && hl)
            for(int r = 0; r < 15; r++)
                for(int c = 0; c < 16; c++)
                    if((pencil[r] >> (15 - c)) & 1) px(at_right(360) + c, y + 4 + r, fg);
    }
    if(abc >= 0) {
        static char const *const kinds[3] = { "ALPHA: ABC", "ALPHA: abc", "ALPHA: 123" };
        os_text(FR_X + 8, FR_Y + at_bottom(183), OSF_MENU, OS_BLACK, kinds[abc]);
    }
}
static os_next_t names_page(void) { return os_extras ? lock_page() : user_page(); }

/* Reset: the OS's five kinds. Settings and Main Memory are CG100+'s own (its
   settings, and its variables, lists, matrices, functions and history); the
   storage ones would wipe the calculator's files, CG100+ included, so they
   are left to the OS's own System app, and the page says so. */
static int rsel;
static char const *const reset_names[5] = { "Settings", "Main Memory", "Storage Memory", "Main&Storage",
    "Initialize All" };
static void draw_reset(void)
{
    title("Reset");
    for(int i = 0; i < 5; i++) {
        int y = 48 + 24 * i;
        bool hl = i == rsel;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
        }
        os_text(FR_X + 18, FR_Y + y, OSF_MATH, hl ? OS_WHITE : OS_BLACK, reset_names[i]);
    }
}
static os_next_t reset_page(void)
{
    rsel = 0;
    while(1) {
        draw_reset();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;
        if(k == K_UP) rsel = (rsel + 4) % 5;
        if(k == K_DOWN) rsel = (rsel + 1) % 5;
        rsel = list_page(k, rsel, 0, 5, 5);
        if(k != K_OK && k != K_EXE) continue;
        /* V110KEYS (measured): it asks first */
        static char const *const ask[3] = { "Reset OK?\nStorage Memory", "Reset OK?\nMain Memory\nStorage Memory", "Reset OK?\nInitialize All" };
        static char const *const yn2[2] = { "OK", "Cancel" };
        if(rsel >= 2) {
            if(!os_extras && popup_ask(ask[rsel - 2], yn2, 2, draw_reset) != 0) continue;
            popup_message("Storage is reset by", "the OS's own System app", draw_reset);
            continue;
        }
        static char const *const yn[2] = { "OK", "Cancel" };
        if(popup_ask(rsel ? "Reset OK?\nMain Memory" : "Reset OK?\nSettings", yn, 2, draw_reset) != 0) continue;
        if(rsel == 0) settings_reset_setup();
        else { vars_reset_all(); calc_reset_memory(); }
        popup_message("Reset!", NULL, draw_reset);
    }
}

/* V110FIXES: CG100+'s own settings are on Casio's pages, after Casio's rows and only with the extras
   (Sayer, 21 Dec): the look in Display Settings (display_page), Power Mode and Start in CG100+ in Power
   Properties, Battery Warning in Battery Settings, how answers are written and read in Calculate's
   Settings (settings.c, l_calc). System Manager > CG100+ keeps the one Casio has no page for, Level (the
   tube: advanced.h), and is there only when Level does something (a giac build). The same values (set_v, os_full_screen), so a CG100P.CFG keeps
   them. Display Settings and CG100+ are drawn here: rows of 24 px as the System Manager's. A switch is
   Casio's toggle (OK flips it); a choice shows its value before the chevron and OK opens Casio's list
   popup (Theme: the picker). */
enum { CK_PAGE, CK_LINE, CK_TOG, CK_LIST, CK_THEME, CK_FULL };
enum { PG_DISPLAY, PG_CG };
typedef struct { char const *name; uint8_t page, kind, item; } cgrow_t;
static cgrow_t const cg_all[] = {
    { "Backlight Level", PG_DISPLAY, CK_PAGE, 0 },      /* Casio's one row: first, its place */
    { "Theme", PG_DISPLAY, CK_THEME, SI_THEME },
    { "Full Screen", PG_DISPLAY, CK_FULL, CG_FULL },
    /* V1IMP: a toggle row fits 18 letters (to x 332); v1imptest checks every row */
    { "Power-off Effect", PG_DISPLAY, CK_LIST, SI_OFFANIM },     /* V1PWR: CG100+, Casio, Off */
    /* V110FILES: bigger letters in lists and menus (popup.c), graph colours apart for colour-blind eyes (theme.c) */
    { "Large Text", PG_DISPLAY, CK_TOG, SI_LARGETEXT },
    { "Colour-blind Safe", PG_DISPLAY, CK_TOG, SI_GRAPHCOL },
    { "Question on HOME", PG_DISPLAY, CK_TOG, SI_HOMEQ },       /* V102 */
    { "Menu Animations", PG_DISPLAY, CK_TOG, SI_MENUANIM },     /* V110MYTHEME (menuanim.c) */
    { "Level", PG_CG, CK_LIST, SI_LEVEL },
    { NULL, PG_CG, CK_LINE, 0 },        /* what Advanced adds (advanced.c): only when it adds something */
};
#define CG_ALL (int)(sizeof cg_all / sizeof *cg_all)
static char const *const cg_titles[2] = { "Display Settings", "CG100+" };
static int cg_pg;
static char const *const level_names[2] = { "Student", "Advanced" };
/* V1PWR: Power-off Effect's choices as the list shows them, and their values (SI_OFFANIM) */
static char const *const pfx_names[3] = { "CG100+", "Casio", "Off" };
static uint8_t const pfx_values[3] = { 1, 2, 0 };
static int pfx_pick(void) { int v = set_v[SI_OFFANIM]; return v == 2 ? 1 : v == 0 ? 2 : 0; }
static cgrow_t const *cg_rows[CG_ALL];
static int cg_n, cg_sel, cg_top;

static bool cg_lit(int i) { return cg_rows[i]->kind != CK_LINE; }

static char const *cg_value(cgrow_t const *r)
{
    if(r->kind == CK_THEME) return theme_pal(theme_cur)->name;
    if(r->item == SI_LEVEL) return level_names[set_v[SI_LEVEL] & 1];
    if(r->item == SI_OFFANIM) return pfx_names[pfx_pick()];
    return NULL;
}

static void draw_cg(void)
{
    title(cg_titles[cg_pg]);
    for(int i = cg_top; i < cg_top + VIS && i < cg_n; i++) {
        cgrow_t const *r = cg_rows[i];
        int y = 48 + 24 * (i - cg_top);
        bool hl = i == cg_sel;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(r->kind == CK_LINE) { os_text(FR_X + 8, FR_Y + y + 3, OSF_MENU, OS_BLACK, adv_summary()); continue; }
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(cg_n > VIS), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(cg_n > VIS), FR_Y + y + 23);
        }
        os_text(FR_X + 8, FR_Y + y, OSF_MATH, fg, r->name);     /* (x 8: Display Settings' rows) */
        if(r->kind == CK_PAGE) { chevron(y, fg); continue; }
        if(r->kind == CK_TOG || r->kind == CK_FULL) {
            popup_toggle(at_right(344), y + 4, r->kind == CK_FULL ? os_full_screen : set_v[r->item] == 1, fg);
            continue;
        }
        if(r->item == SI_OFFANIM) {
            /* V1PWR: Power-off Effect's choice where a toggle's switch is, no chevron: after
               "Power-off Effect" (to x 296) a value and a chevron have 4 letters' room, and
               "CG100+" and "Casio" are longer (the maths font when it fits, as below) */
            char const *v = cg_value(r);
            int vw = os_text_width(OSF_MATH, v);
            if(FR_X + at_right(378) - vw < FR_X + 8 + os_text_width(OSF_MATH, r->name) + 18)
                os_text(FR_X + at_right(378) - os_text_width(OSF_MENU, v), FR_Y + y + 3, OSF_MENU, fg, v);
            else os_text(FR_X + at_right(378) - vw, FR_Y + y, OSF_MATH, fg, v);
            continue;
        }
        /* the value before the chevron (a long theme name in the menu font, as it was in Display Settings) */
        char const *v = cg_value(r);
        int vw = os_text_width(OSF_MATH, v);
        if(FR_X + at_right(352) - vw < FR_X + 8 + os_text_width(OSF_MATH, r->name) + 18)
            os_text(FR_X + at_right(352) - os_text_width(OSF_MENU, v), FR_Y + y + 3, OSF_MENU, fg, v);
        else os_text(FR_X + at_right(352) - vw, FR_Y + y, OSF_MATH, fg, v);
        chevron(y, fg);
    }
    mgr_scrollbar(cg_n, VIS, cg_top);
}

/* the lit row in view, with Level's line just above it */
static void cg_scroll(void)
{
    int want = cg_sel;
    while(want > 0 && !cg_lit(want - 1)) want--;
    if(want < cg_top) cg_top = want;
    if(cg_sel >= cg_top + VIS) cg_top = cg_sel - VIS + 1;
    if(cg_top > cg_n - VIS) cg_top = cg_n > VIS ? cg_n - VIS : 0;
    if(cg_top < 0) cg_top = 0;
    if(cg_sel < cg_top) cg_top = cg_sel;
}

/* page cg_pg's rows, the given setting lit (SI_*, CG_FULL; anything else: the first) */
static void cg_rows_build(int item)
{
    cg_n = 0;
    for(int i = 0; i < CG_ALL; i++)
    {
        cgrow_t const *r = &cg_all[i];
        if(r->page != cg_pg || (r->kind != CK_PAGE && !os_extras)) continue;
        /* Level and its line only once the Advanced tube adds something (advanced.c): a
           switch that changes nothing would only confuse */
        if(r->item == SI_LEVEL && r->kind == CK_LIST && !adv_count()) continue;
        if(r->kind != CK_LINE || adv_summary()) cg_rows[cg_n++] = r;
    }
    cg_sel = 0;
    while(cg_sel < cg_n - 1 && !cg_lit(cg_sel)) cg_sel++;
    for(int i = 0; i < cg_n; i++) if(cg_lit(i) && cg_rows[i]->item == item) cg_sel = i;
}

/* item: the setting to light first (SI_*, CG_FULL; anything else: the first row) */
static os_next_t cg_page(int page, int item)
{
    cg_pg = page;
    cg_rows_build(item);
    cg_top = 0;
    cg_scroll();
    key_wait_release();
    while(1) {
        draw_cg();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return GO_HOME;
        if(k == K_BACK || k == K_LEFT) return GO_QUIT;      /* back to the manager */
        if(k == K_UP || k == K_DOWN) {
            do cg_sel = (cg_sel + (k == K_UP ? cg_n - 1 : 1)) % cg_n; while(!cg_lit(cg_sel));
            cg_scroll();
            continue;
        }
        if(k == K_PGUP || k == K_PGDOWN) {
            cg_sel = list_page(k, cg_sel, cg_top, VIS, cg_n);
            while(!cg_lit(cg_sel)) cg_sel = (cg_sel + 1) % cg_n;
            cg_scroll();
            continue;
        }
        if(k != K_OK && k != K_EXE && k != K_RIGHT) continue;
        cgrow_t const *r = cg_rows[cg_sel];
        if(r->kind == CK_PAGE) { if(backlight_page() == GO_HOME) return GO_HOME; continue; }
        if(r->kind == CK_THEME) { if(!theme_page()) return GO_HOME; continue; }
        if(r->kind == CK_FULL || r->kind == CK_TOG) {
            if(k == K_RIGHT) continue;                       /* (a switch: OK, as Full Screen's was) */
            if(r->kind == CK_FULL) os_full_screen = !os_full_screen;
            else set_v[r->item] = set_v[r->item] != 1;
            calc_save_settings();
            if(r->item == SI_GRAPHCOL) theme_graph_colours();     /* V110FILES */
            if(r->item == SI_MENUANIM && set_v[SI_MENUANIM] == 1 && !set_v[SI_POWERMODE])
                popup_message("Menu Animations are off", "while Power Mode is Battery Saver", draw_cg);
            continue;
        }
        if(r->item == SI_OFFANIM) {         /* V1PWR */
            int cur = pfx_pick();
            int p = popup_choose("Power-off Effect:", pfx_names, 3, cur, draw_cg);
            if(p >= 0 && p != cur) {
                set_v[SI_OFFANIM] = pfx_values[p];
                settings_files_later();     /* V101FIX: CG100P.CFG and CUHOOKS.BIN, written later */
            }
            continue;
        }
        int cur = set_v[SI_LEVEL] & 1;
        int p = popup_choose("Level:", level_names, 2, cur, draw_cg);
        if(p >= 0 && p != cur) {
            set_v[SI_LEVEL] = (uint8_t)p;
            calc_save_settings();
            cg_rows_build(SI_LEVEL);
            cg_scroll();
        }
    }
}

/* SET2: a page opened straight from search (settings.c, settings_search_open); BACK goes back
   to where the search was */
os_next_t sys_open(int page, int row)
{
    key_wait_release();
    switch(page) {
    case SP_BACKLIGHT: return backlight_page();
    case SP_POWER:     return power_page(row);
    case SP_BATTERY:   return battery_page(row);
    case SP_DISPLAY:   return cg_page(PG_DISPLAY, row);
    case SP_CSV:       csv_att = false; return csv_page(row);
    case SP_CAPTURE:   return one_value_page(draw_capture, "Capture Format:", capture_names, 2, cur_capture, pick_capture);
    case SP_LANGUAGE:  return one_value_page(draw_language, "Language:", lang_names, 6, cur_language, pick_language);
    case SP_COUNTRY:   return one_value_page(draw_country, "Country:", country_names, CTRY_COUNT, cur_country, pick_country);
    case SP_USER:      return names_page();
    case SP_RESET:     return reset_page();
    case SP_CG:        return cg_page(PG_CG, row);
    }
    return GO_QUIT;
}

/* the manager's row sel opened; again: as it was left with HOME (its row kept) */
static os_next_t sys_page(bool again)
{
    switch(sel) {
    case 0: return reset_page();
    case 1: return version_page();
    case 2: return one_value_page(draw_language, "Language:", lang_names, 6, cur_language, pick_language);
    case 3: return one_value_page(draw_country, "Country:", country_names, CTRY_COUNT, cur_country, pick_country);
    case 4: return os_extras ? cg_page(PG_DISPLAY, -1) : backlight_page();     /* V110KEYS (measured): Casio's is the level at once */
    case 5: return power_page(again ? wsel : 0);
    case 6: return battery_page(0);
    case 7: if(!again) csv_att = false;
            return csv_page(again ? csel : 0);
    case 8: return one_value_page(draw_capture, "Capture Format:", capture_names, 2, cur_capture, pick_capture);
    case 9: return names_page();
    case 10: return cg_page(PG_CG, -1);
    }
    return GO_QUIT;
}

os_next_t sys_run(void)
{
    static bool in_page;        /* HOME was pressed on a page */
    key_wait_release();
    cg_there = os_extras && adv_count();
    /* APPS1: the list keeps its place (sel, top) from the last time. V1APPS: as the OS,
       only when no other app was opened since (HOME 1 HOME, then System: at Reset), and
       a page left with HOME opens again as it was (measured: CSV Format, its row kept) */
    if(os_last_app != os_cur_app) { sel = top = 0; in_page = csv_att = false; }
    if(in_page) {
        in_page = false;
        if(sys_page(true) == GO_HOME) { in_page = true; return GO_HOME; }
    }
    while(1) {
        if(sel < top) top = sel;
        if(sel >= top + VIS) top = sel - VIS + 1;
        draw_manager();
        dupdate();
        int k = key_wait();
        if(k == K_HOME || k == K_BACK) return GO_HOME;
        if(k == K_UP) sel = (sel + ROWS - 1) % ROWS;
        if(k == K_DOWN) sel = (sel + 1) % ROWS;
        sel = list_page(k, sel, top, VIS, ROWS);
        if(k != K_OK && k != K_EXE && k != K_RIGHT) continue;
        if(sys_page(false) == GO_HOME) { in_page = true; return GO_HOME; }
    }
}
