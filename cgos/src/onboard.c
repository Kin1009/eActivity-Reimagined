/* V1ONB: CG100+'s welcome tour (onboard.h). Sayer, 17 Dec 22:38: "we should prolly have an
   onboarding screen". A new user landed on HOME with no idea what was new, where it was, or how to
   get back to Casio's own screens.

   Six pages, one screen each, no scrolling. The look is CG100+'s System pages (the System status
   bar, a blue title in the maths font at y 24) with the Help page's menu-font rows; a key is drawn
   as a small key cap so the words match the keyboard. Under the rows: BACK Skip on the left, the
   page dots in the middle, OK Next on the right.

   Keys: RIGHT, OK or EXE the next page; LEFT the one before; BACK or HOME leave the tour from any
   page (straight to HOME). The last page has five first choices, saved as System's own pages save
   them (the same rows, the same values), and a Start button, lit first, so OK on every page ends
   the tour. Leaving it any way sets SI_WELCOME, so it is not shown at start again.

   Every line says only what is built (REPORT-v1solve*, v1db, v1giac, v1pwr, v1hooks, set2): the
   giac line only in a giac build. Colours are Casio's (the theme recolours them, as every page). */
#include "os.h"
#include "osfont.h"
#include "settings.h"
#include "board.h"
#include "theme.h"
#include "giac_fb.h"
#include "oshook.h"
#include "onboard.h"
#include "lock.h"
#include <string.h>

extern bopti_image_t img_sys_status;
int sys_theme_page(void);               /* sysapp.c: the Theme picker; 0 when left with HOME */
extern char const *const sys_pm_names[3];
bool sys_start_no(void (*behind)(void));       /* V103POWER (sysapp.c) */

#define BLUE   0x001f
#define GREY   0x8410
#define ROW0   52                       /* the first row under the title */
#define PITCH  22
#define TAB_X  118                      /* the second column of a key row ('\t') */
#define FOOT_Y (at_bottom(194))
#define NPAGES 7
enum { PG_BOARD = NPAGES - 2, PG_CHOICES };     /* V110EDEXCEL: the exam board, then the first choices */

static int page, choice;                /* the page shown; the lit row of the last page (NCH: Start) */

/* a key as a small key cap: its name in the small font in a rounded box, as tall as a menu-font
   capital; returns the x after it */
static int keycap(int x, int y, char const *name, bool draw)
{
    int w = os_text_raw_width(OSF_SMALL, name) + 9;     /* (raw: the key says OK in every language) */
    if(!draw) return x + w;
    int x0 = FR_X + x, y0 = FR_Y + y + 1, x1 = x0 + w - 1, y1 = y0 + 15;
    drect(x0 + 2, y0, x1 - 2, y0, OS_BLACK);
    drect(x0 + 2, y1, x1 - 2, y1, OS_BLACK);
    drect(x0, y0 + 2, x0, y1 - 2, OS_BLACK);
    drect(x1, y0 + 2, x1, y1 - 2, OS_BLACK);
    gint_vram[DWIDTH * (y0 + 1) + x0 + 1] = OS_BLACK;
    gint_vram[DWIDTH * (y0 + 1) + x1 - 1] = OS_BLACK;
    gint_vram[DWIDTH * (y1 - 1) + x0 + 1] = OS_BLACK;
    gint_vram[DWIDTH * (y1 - 1) + x1 - 1] = OS_BLACK;
    os_text_raw(x0 + 5, y0 + 3, OSF_SMALL, OS_BLACK, name);
    return x + w;
}

/* one row of the menu font: [KEY] a key cap, {words} in blue, a tab the second column; the rest
   black. draw false: only the width. Returns the x after it */
static int rich(int x, int y, char const *s, bool draw)
{
    s = TR(s);              /* V200LANG: the whole row, its keys and headings marked in it */
    char buf[64];
    while(*s) {
        if(*s == '\t') { if(x < TAB_X) x = TAB_X; s++; continue; }
        char close = *s == '[' ? ']' : *s == '{' ? '}' : 0;
        char const *e = close ? strchr(s + 1, close) : NULL;
        if(e) {
            int n = (int)(e - s - 1);
            if(n > (int)sizeof buf - 1) n = sizeof buf - 1;
            memcpy(buf, s + 1, n);
            buf[n] = 0;
            if(*s == '[') x = keycap(x, y, buf, draw) + 4;
            else {
                if(draw) os_text_raw(FR_X + x, FR_Y + y, OSF_MENU, BLUE, buf);
                x += os_text_raw_width(OSF_MENU, buf);
            }
            s = e + 1;
            continue;
        }
        int n = (int)strcspn(s, "[{\t");
        if(!n) n = 1;                   /* a lone [ or { */
        if(n > (int)sizeof buf - 1) n = sizeof buf - 1;
        memcpy(buf, s, n);
        buf[n] = 0;
        if(draw) os_text_raw(FR_X + x, FR_Y + y, OSF_MENU, OS_BLACK, buf);
        x += os_text_raw_width(OSF_MENU, buf);
        s += n;
    }
    return x;
}

static void row(int i, char const *s) { rich(8, ROW0 + PITCH * i, s, true); }

/* CG100+'s mark, as its add-in icon: a white plus and a small orange one on a black tile */
static void logo(int cx, int y)
{
    int x0 = FR_X + cx - 34, y0 = FR_Y + y, x1 = x0 + 67, y1 = y0 + 39;
    drect(x0 + 3, y0, x1 - 3, y1, OS_BLACK);
    drect(x0, y0 + 3, x1, y1 - 3, OS_BLACK);
    drect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, OS_BLACK);
    int px = x0 + 22, py = y0 + 22;     /* the big plus, its middle */
    drect(px - 14, py - 4, px + 14, py + 4, OS_WHITE);
    drect(px - 4, py - 14, px + 4, py + 14, OS_WHITE);
    int ox = x0 + 49, oy = y0 + 11;     /* the small orange one */
    drect(ox - 8, oy - 2, ox + 8, oy + 2, 0xFD20);
    drect(ox - 2, oy - 8, ox + 2, oy + 8, 0xFD20);
}

/* the first choices' rows, as System's Display Settings draws them, from the same y (48) */
/* V102 (Sayer, 19 Dec): Question on HOME is a choice here (On by default) */
/* V110FIXES (Sayer, 21 Dec): Full Screen, On for a new setup (settings.c, settings_default_full) */
enum { CH_THEME, CH_FULL, CH_POWER, CH_START, CH_HOMEQ, NCH };
#define CH_Y0 48
static char const *const choice_names[NCH] = { "Theme", "Full Screen", "Power Mode", "Start in CG100+", "Question on HOME" };
static char const *const choice_hint[NCH + 1] = {
    "Colours of every screen: Light is Casio's",
    "On: the whole panel; Off: Casio's border",
    "Fast: quicker answers, more battery use",
    "On: the calculator switches on in CG100+",
    "On: Solve a Question has its cell on HOME",
    "Change these any time in System",
};
void popup_toggle(int x, int y, bool on, uint16_t c);

static void draw_choices(void)
{
    for(int i = 0; i < NCH; i++) {
        int y = CH_Y0 + 24 * i;
        bool hl = choice == i;
        uint16_t fg = hl ? OS_WHITE : OS_BLACK;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);     /* V101FIX */
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
        }
        os_text(FR_X + 8, FR_Y + y, OSF_MATH, fg, choice_names[i]);
        if(i == CH_FULL || i >= CH_START) {
            popup_toggle(at_right(344), y + 4, i == CH_FULL ? os_full_screen : set_v[i == CH_START ? SI_BOOTSTART : SI_HOMEQ] == 1, fg);
            continue;
        }
        char const *v = i == CH_THEME ? theme_pal(theme_cur)->name : sys_pm_names[set_v[SI_POWERMODE] % 3];
        int vw = os_text_width(OSF_MENU, v);
        os_text(FR_X + at_right(356) - vw, FR_Y + y + 3, OSF_MENU, fg, v);
        /* a chevron, as the System pages' (7 rows each way) */
        for(int r = 0; r < 7; r++) {
            drect(FR_X + at_right(362) + r, FR_Y + y + 5 + r, FR_X + at_right(363) + r, FR_Y + y + 5 + r, fg);
            drect(FR_X + at_right(362) + r, FR_Y + y + 18 - r, FR_X + at_right(363) + r, FR_Y + y + 18 - r, fg);
        }
    }
    os_text(FR_X + 8, FR_Y + CH_Y0 + 24 * NCH + 1, OSF_MENU, BLUE, choice_hint[choice]);
    /* Start: a Casio button, black when lit; in the foot's middle (the page dots move left: draw) */
    int w = 120, x0 = FR_X + (FR_W - w) / 2, y0 = FR_Y + at_bottom(190), x1 = x0 + w - 1, y1 = y0 + 23;
    bool hl = choice == NCH;
    drect(x0 + 2, y0, x1 - 2, y1, OS_BLACK);
    drect(x0, y0 + 2, x1, y1 - 2, OS_BLACK);
    drect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, OS_BLACK);
    if(hl) theme_sel_rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1);
    else drect(x0 + 2, y0 + 2, x1 - 2, y1 - 2, OS_WHITE);
    int tw = os_text_width(OSF_MATH, "Start");
    os_text(x0 + (w - tw) / 2, y0, OSF_MATH, hl ? OS_WHITE : OS_BLACK, "Start");
}

/* V110EDEXCEL: one question on a page of its own (the choices' page is full): the lit row is the answer */
static void draw_board(void)
{
    for(int i = 0; i < NBOARDS; i++) {
        int y = CH_Y0 + 24 * i;
        bool hl = set_v[SI_BOARD] == i;
        if(hl) {
            drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
            theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
        }
        os_text(FR_X + 8, FR_Y + y, OSF_MATH, hl ? OS_WHITE : OS_BLACK, boards[i].name);
    }
    int y = CH_Y0 + 24 * NBOARDS + 8;
    rich(8, y, "For its booklet, in {CATALOG} > Formulae, and", true);
    rich(8, y + PITCH, "answers the way its mark schemes want", true);
    rich(8, y + 2 * PITCH, "Not sure? Leave it as it is", true);
    rich(8, y + 3 * PITCH, "Change it in Calculate's {Settings}", true);
}

static char const *const titles[NPAGES] = {
    "Welcome to CG100+", "Keys that matter", "Solve a Question", "Also in CG100+",
    "Casio's own screens", "Which exam board?", "Your first choices",
};

static void draw(void)
{
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, BLUE, titles[page]);
    switch(page) {
    case 0:
        logo(FR_W / 2, 56);
        rich(8, 104, "Casio's calculator, plus tools for", true);   /* V101FIX: not "All of Casio's apps" (7 are to come) */
        rich(8, 126, "A-level and GCSE maths", true);
        rich(8, 148, "Casio's keys and menus work as always:", true);
        rich(8, 170, "CG100+ only adds to them", true);
        break;
    case 1:
        row(0, "[HOME]\tEvery app");
        row(1, "[CATALOG]\tOn HOME: search, like {tangent}");
        row(2, "[SHIFT] [ALPHA]\tThe words above the keys");
        row(3, "[TOOLS]\tOn an answer: Show Working");
        row(4, "[FORMAT]\tExact answer or decimal");
        row(5, "[SHIFT] [TOOLS]\tHelp, in Calculate");
        break;
    case 2:
        row(0, "Whole exam questions, part by part");
        row(1, "On HOME: {Question}, near the end: [ALPHA] [7]");   /* its HOME cell, badge M */
        row(2, "Pick the type, fill in what it gives:");
        row(3, "every answer, with the Working to write");
        if(giac_on()) {
            row(4, "Behind it all, {giac} checks the answers");
            row(5, "and does the maths CG100+'s own can't");
        }
        break;
    case 3:
        row(0, "{Periodic Table}: every element's data");
        row(1, "{eActivity}: your own notes and PDFs");
        row(2, "{Power Mode}: Battery Saver, Normal, Fast");
        row(3, "CG100+'s settings are with Casio's own:");
        row(4, "in {System} and Calculate's {Settings}");
        row(5, "Search finds any setting by its name");
        break;
    case 4:
        row(0, "Casio's apps look and work as Casio's");
        row(1, "Plain Casio: [HOME] [TOOLS] [OK], then [HOME]");
        row(2, "Back: [TOOLS] on Casio's HOME, then [EXE]");
        row(3, "Leave CG100+, start it on Casio's HOME");
        row(4, "Practise on Casio's own apps");
        break;
    case PG_BOARD:
        draw_board();
        break;
    case PG_CHOICES:
        draw_choices();
        break;
    }
    /* the foot: BACK Skip, the page dots, OK Next */
    int fy = FOOT_Y;
    if(page < NPAGES - 1) {
        rich(6, fy, "[BACK] Skip", true);
        int w = rich(0, fy, "Next [OK]", false);
        rich(at_right(378) - w, fy, "Next [OK]", true);
    }
    else {
        char const *t = choice == NCH ? "Start [OK]" : "Change [OK]";
        int w = rich(0, fy, t, false);
        rich(at_right(378) - w, fy, t, true);
    }
    int dots = NPAGES * 12 + 8, x = page == NPAGES - 1 ? 8 : (FR_W - dots) / 2, y = fy + 6;
    for(int i = 0; i < NPAGES; i++) {
        int w = i == page ? 14 : 6;
        uint16_t c = i == page ? BLUE : GREY;
        drect(FR_X + x + 1, FR_Y + y, FR_X + x + w - 2, FR_Y + y + 5, c);
        drect(FR_X + x, FR_Y + y + 1, FR_X + x + w - 1, FR_Y + y + 4, c);
        x += w + 6;
    }
}

static void draw_behind(void) { draw(); }

bool onb_run(void)
{
    page = 0;
    choice = NCH;
    bool home = false;
    key_wait_release();
    while(1) {
        draw();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(k == K_BACK) break;
        if(k == K_LEFT) { if(page) page--; continue; }
        if(page < NPAGES - 1) {
            if(k == K_RIGHT || k == K_OK || k == K_EXE) page++;
            if(page == PG_BOARD && (k == K_UP || k == K_DOWN)) {
                set_v[SI_BOARD] = (set_v[SI_BOARD] + (k == K_UP ? NBOARDS - 1 : 1)) % NBOARDS;
                calc_save_settings();
            }
            continue;
        }
        if(k == K_UP) choice = (choice + NCH) % (NCH + 1);
        if(k == K_DOWN) choice = (choice + 1) % (NCH + 1);
        if(k != K_OK && k != K_EXE) continue;
        if(choice == NCH) break;
        if(choice == CH_THEME) {
            if(!sys_theme_page()) { home = true; break; }
            key_wait_release();
        }
        else if(choice == CH_FULL) {
            os_full_screen = !os_full_screen;
            calc_save_settings();
        }
        else if(choice == CH_POWER) {
            int cur = set_v[SI_POWERMODE] % 3;
            int p = popup_choose("Power Mode:", sys_pm_names, 3, cur, draw_behind);
            if(p >= 0 && p != cur) {
                set_v[SI_POWERMODE] = (uint8_t)p;
                calc_save_settings();
                settings_power_apply();
            }
        }
        else if(choice == CH_START && lock_exists() && set_v[SI_BOOTSTART] == 1)      /* LOCK */
            popup_message("The password needs this.", "Delete it first.", draw_behind);
        else if(choice == CH_START) {
            if(set_v[SI_BOOTSTART] != 1 && sys_start_no(draw_behind)) {     /* V103POWER: it stays Off */
                key_wait_release();
                continue;
            }
            set_v[SI_BOOTSTART] = set_v[SI_BOOTSTART] != 1;
            settings_files_later();     /* V101FIX: written later (settings.c) */
        }
        else {
            set_v[SI_HOMEQ] = set_v[SI_HOMEQ] != 1;     /* V102 */
            calc_save_settings();
        }
    }
    if(set_v[SI_WELCOME] < ONB_VERSION) {
        set_v[SI_WELCOME] = ONB_VERSION;
        calc_save_settings();
    }
    key_wait_release();
    return home;
}

void onb_first_start(void)
{
    if(os_extras && set_v[SI_WELCOME] < ONB_VERSION) {
        assets_unpack_rest();       /* V110CONIC: the tour opens before HOME */
        onb_run();
    }
}
