/* V1ONB: CG100+'s welcome tour (onboard.h). Sayer, 17 Dec 22:38: "we should prolly have an
   onboarding screen". A new user landed on HOME with no idea what was new, where it was, or how to
   get back to Casio's own screens.

   Six or seven pages, one screen each, no scrolling. The look is CG100+'s System pages (the System status
   bar, a blue title in the maths font at y 24) with the Help page's menu-font rows; a key is drawn
   as a small key cap so the words match the keyboard. Under the rows: BACK Skip on the left, the
   page dots in the middle, OK Next on the right.

   Keys: RIGHT, OK or EXE the next page; LEFT the one before; BACK or HOME leave the tour from any
   page (straight to HOME). The last page has the settings in five groups (V200ONB, Sayer, 26 Dec: "a lot has been added and people might
   never see some of the features") and a Start button, lit first, so OK on every page ends the tour. A group opens System's own rows
   (sysapp.c, cg_page): the same table, values and saving. BACK is back at the groups, HOME is Start from anywhere.
   Leaving the tour any way sets SI_WELCOME, so it is not shown at start again. Somebody who saw it before gets the groups alone, once.
   V200SUBJ: the page before the last asks what the person studies (subject.c's rows); somebody who saw the tour before there was
   that page gets it alone. Left without an answer it is A-level Maths, AQA.
   V200ONEASK (Sayer, 26 Dec: "there's a double chooser now"): the installer asks it; the page is there only while nobody has answered
   (SI_SUBJASKED): files copied by hand, another installer. Without it the tour has six pages.

   Every line says only what is built (REPORT-v1solve*, v1db, v1giac, v1pwr, v1hooks, set2): the
   giac line only in a giac build. Colours are Casio's (the theme recolours them, as every page). */
#include "os.h"
#include "osfont.h"
#include "settings.h"
#include "subject.h"
#include "theme.h"
#include "giac_fb.h"
#include "oshook.h"
#include "onboard.h"
#include "usblink.h"
#include "lock.h"
#include <stdio.h>
#include <string.h>

extern bopti_image_t img_sys_status;

#define BLUE   0x001f
#define GREY   0x8410
#define ROW0   52                       /* the first row under the title */
#define PITCH  22
#define TAB_X  118                      /* the second column of a key row ('\t') */
#define FOOT_Y (at_bottom(194))
#define NPAGES 7
enum { PG_SUBJ = NPAGES - 2, PG_CHOICES };      /* the subjects, then the settings */
static enum { AL_NO, AL_SUBJ, AL_NEW } alone;   /* only one page: the subjects, or the settings as what is new */
static bool asks;                       /* the subjects' page is in this tour */
static int beside(int p, int d) { p += d; return p == PG_SUBJ && !asks ? p + d : p; }     /* the page after (1) or before (-1) */

static int page, choice;                /* the page shown; the lit row of the last page (NCH: Start) */
#define NCH SYS_TOUR_GROUPS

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
#ifdef M2_HOST
static bool fit_on;     /* (onb_fit_all) */
static int but_l, but_r;        /* (the button's sides, for the words beside it) */
#endif
static int rich(int x, int y, char const *s, bool draw)
{
    s = TR(s);              /* V200LANG: the whole row, its keys and headings marked in it */
#ifdef M2_HOST
    char const *const all = s;
    int const x0 = x;
#endif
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
        int n = 0;              /* (V200LANGTEXT: over Casio's two-byte codes: an e with a grave ends in the byte of a tab) */
        while(s[n] && s[n] != '[' && s[n] != '{' && s[n] != '\t') n += (((uint8_t)s[n] >= 0xe5 && (uint8_t)s[n] <= 0xe9) || s[n] == 0x7f) && s[n + 1] ? 2 : 1;
        if(!n) n = 1;                   /* a lone [ or { */
        if(n > (int)sizeof buf - 1) n = sizeof buf - 1;
        memcpy(buf, s, n);
        buf[n] = 0;
        if(draw) os_text_raw(FR_X + x, FR_Y + y, OSF_MENU, OS_BLACK, buf);
        x += os_text_raw_width(OSF_MENU, buf);
        s += n;
    }
#ifdef M2_HOST
    if(draw && fit_on && but_r && y == FOOT_Y && (x0 > FR_W / 2 ? x0 < but_r + 4 : x > but_l)) fprintf(stderr, "FIT tour foot %d %d|%s|\n", x0, x, all);
    if(draw && fit_on && x > at_right(380)) fprintf(stderr, "FIT tour %d|%s|\n", x - at_right(380), all);
#endif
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

#define CH_Y0 48

/* a Casio button, black when lit; in the foot's middle */
static void button(char const *name, bool hl)
{
    int tw = os_text_width(OSF_MATH, name), w = tw > 108 ? tw + 12 : 120;      /* (Portuguese: Começar) */
    int x0 = FR_X + (FR_W - w) / 2, y0 = FR_Y + at_bottom(190), x1 = x0 + w - 1, y1 = y0 + 23;
#ifdef M2_HOST
    but_l = x0 - FR_X; but_r = x1 - FR_X;
#endif
    drect(x0 + 2, y0, x1 - 2, y1, OS_BLACK);
    drect(x0, y0 + 2, x1, y1 - 2, OS_BLACK);
    drect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, OS_BLACK);
    if(hl) theme_sel_rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1);
    else drect(x0 + 2, y0 + 2, x1 - 2, y1 - 2, OS_WHITE);
    os_text(x0 + (w - tw) / 2, y0 + 2, OSF_MATH, hl ? OS_WHITE : OS_BLACK, name);
}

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
        menu_number(y, 24, i, hl);      /* (Menu Numbers shows here at once) */
        os_text(FR_X + (menu_nums() ? MENU_X : 8), FR_Y + y, OSF_MATH, fg, sys_tour_name(i));
        /* a chevron, as the System pages' (7 rows each way) */
        for(int r = 0; r < 7; r++) {
            drect(FR_X + at_right(362) + r, FR_Y + y + 5 + r, FR_X + at_right(363) + r, FR_Y + y + 5 + r, fg);
            drect(FR_X + at_right(362) + r, FR_Y + y + 18 - r, FR_X + at_right(363) + r, FR_Y + y + 18 - r, fg);
        }
    }
    char what[96];
    if(choice < NCH) sys_tour_what(choice, what, sizeof what);
    int const y = FR_Y + CH_Y0 + 24 * NCH + 1;
    if(choice < NCH) os_text_raw(FR_X + 8, y, OSF_MENU, BLUE, what);
    else os_text(FR_X + 8, y, OSF_MENU, BLUE, alone ? "New settings: change any, now or in System" : "Change what you like, now or in System");
    char const *go = lang_cur ? lang_own("Start using CG100+", lang_cur) : NULL;       /* V200LANGTEXT: to begin, not a table's first value */
    button(alone ? "Done" : go ? go : "Start", choice == NCH);
}

/* the foot's two sides */
static void foot(char const *left, char const *right)
{
    rich(6, FOOT_Y, left, true);
    rich(at_right(378) - rich(0, FOOT_Y, right, false), FOOT_Y, right, true);
}
void onb_group_keys(void) { foot("[BACK] Back", alone ? "Done [HOME]" : "Start [HOME]"); }

static char const *const titles[NPAGES] = {
    "Welcome to CG100+", "Keys that matter", "Solve a Question", "Also new in 2.0.0",
    "Casio's own screens", "What do you study?", "Make it yours",
};

static void draw(void)
{
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, BLUE, alone == AL_NEW ? "New in CG100+ 2.0.0" : titles[page]);
    switch(page) {
    case 0:
        logo(FR_W / 2, 56);
        rich(8, 104, "Casio's calculator, plus tools for", true);   /* V101FIX: not "All of Casio's apps" (7 are to come) */
        rich(8, 126, "A-level maths and sciences, GCSE maths", true);
        rich(8, 148, "Casio's keys and menus work as always:", true);
        rich(8, 170, "CG100+ only adds to them", true);
        break;
    case 1:
        row(0, "[HOME]\tEvery app");
        row(1, "[CATALOG]\tOn HOME: search, like {tangent}");
        row(2, "[SHIFT] [ALPHA]\tThe words above the keys");
        row(3, "[TOOLS]\tOn an answer: Show Working");
        row(4, "[FORMAT]\tExact answer or decimal");
        if(set_v[SI_HELP]) row(5, "[SHIFT] [TOOLS]\tHelp, in Calculate");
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
        row(3, "CG100+'s settings are with Casio's own,");
        row(4, "in {System}; search finds them by name");
        row(5, "{Display Settings}: themes, animations");     /* V200ANIM */
        break;
    case 4:
        row(0, "Casio's apps look and work as Casio's");
        row(1, "Plain Casio: [HOME] [TOOLS] [OK], then [HOME]");
        row(2, "Back: [TOOLS] on Casio's HOME, then [EXE]");
        row(3, "Leave CG100+, start it on Casio's HOME");
        row(4, "Practise on Casio's own apps");
        break;
    case PG_SUBJ:
        subject_rows(47);
        break;
    case PG_CHOICES:
        draw_choices();
        break;
    }
    /* the foot: BACK Skip, the page dots, OK Next */
    int fy = FOOT_Y;
    if(page == PG_SUBJ) {               /* (OK ticks here: Next is a button under the rows, as Start on the last page) */
        bool hl = subject_lit == NSJ;
        button(alone ? "Done" : "Next", hl);
        char const *t = hl ? (alone ? "Done [OK]" : "Next [OK]") : subject_taken(subject_lit) ? "Change [OK]" : "Tick [OK]";
        int w = rich(0, fy, t, false);
        rich(at_right(378) - w, fy, t, true);
        if(hl) { rich(6, fy, "[UP] Change", true); return; }     /* (on Next, nothing else says that the subjects can be changed) */
        if(alone) { rich(6, fy, "[BACK] Skip", true); return; }
    }
    else if(page < NPAGES - 1) {
        rich(6, fy, "[BACK] Skip", true);
        int w = rich(0, fy, "Next [OK]", false);
        rich(at_right(378) - w, fy, "Next [OK]", true);
    }
    else {
        char const *t = choice < NCH ? "Open [OK]" : alone ? "Done [OK]" : "Start [OK]";
        int w = rich(0, fy, t, false);
        rich(at_right(378) - w, fy, t, true);
        if(alone) { rich(6, fy, "[BACK] Skip", true); return; }
    }
    int n = NPAGES - !asks, at = page - (page > PG_SUBJ && !asks);
    int dots = n * 12 + 8, x = page >= PG_SUBJ ? 8 : (FR_W - dots) / 2, y = fy + 6;
    for(int i = 0; i < n; i++) {
        int w = i == at ? 14 : 6;
        uint16_t c = i == at ? BLUE : GREY;
        drect(FR_X + x + 1, FR_Y + y, FR_X + x + w - 2, FR_Y + y + 5, c);
        drect(FR_X + x, FR_Y + y + 1, FR_X + x + w - 1, FR_Y + y + 4, c);
        x += w + 6;
    }
}
#ifdef M2_HOST
/* (SIM_FITALL, tests/v200langtexttest.py: every page's rows, in the language on show) */
void onb_fit_all(void)
{
    fit_on = true;
    for(page = 0; page < NPAGES; page++) {
        int w = os_text_width(OSF_MATH, titles[page]);
        if(w > 380) fprintf(stderr, "FIT tour title %d|%s|\n", w - 380, titles[page]);
        but_r = 0;
        for(choice = subject_lit = 0; choice <= NCH; choice++, subject_lit = choice) draw();
        if(page == PG_SUBJ) for(subject_lit = 0; subject_lit <= NSJ; subject_lit++) draw();
    }
    but_r = 0;
    for(int i = 0; i < NCH; i++) {
        int w = 8 + os_text_width(OSF_MATH, sys_tour_name(i));
        if(w > 350) fprintf(stderr, "FIT tour group %d|%s|\n", w - 350, sys_tour_name(i));
    }
    static char const *const last[] = { "New settings: change any, now or in System", "Change what you like, now or in System" };
    for(int i = 0; i < 2; i++) {
        int w = 8 + os_text_width(OSF_MENU, last[i]);
        if(w > 380) fprintf(stderr, "FIT tour hint %d|%s|\n", w - 380, last[i]);
    }
    onb_group_keys();
    page = choice = subject_lit = 0;
    fit_on = false;
}
#endif

static void draw_behind(void) { draw(); }

static bool run(void)
{
    page = alone == AL_SUBJ ? PG_SUBJ : alone ? PG_CHOICES : 0;
    asks = !subject_asked();
    subject_moved = false;
    choice = NCH;
    subject_next = true;
    subject_lit = NSJ;          /* V200UX: on Next, as the last page is on Start: OK, OK, OK reads the tour through */
    bool home = false;
    key_wait_release();
    while(1) {
        draw();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { home = true; break; }
        if(k == K_BACK) break;
        if(page == PG_SUBJ && subject_key(k, draw_behind)) continue;
        if(alone == AL_SUBJ && k != K_OK && k != K_EXE && k != K_RIGHT) continue;
        bool const on = k == K_RIGHT || k == K_OK || k == K_EXE;
        if(page == PG_SUBJ && on) subject_answered();
        if(alone == AL_SUBJ) break;
        if(alone && k == K_LEFT) continue;
        if(k == K_LEFT) { if(page) page = beside(page, -1); continue; }
        if(page < NPAGES - 1) {
            if(on) page = beside(page, 1);
            continue;
        }
        if(k == K_UP) choice = list_step(k, choice, NCH + 1);
        if(k == K_DOWN) choice = list_step(k, choice, NCH + 1);
        int const key = menu_num_key(k, NCH);
        if(key >= 0) choice = key;
        else if(k != K_OK && k != K_EXE && (k != K_RIGHT || choice == NCH)) continue;
        if(choice == NCH) break;
        if(sys_tour_page(choice)) { home = true; break; }
        key_wait_release();
    }
    if(asks && subject_moved) subject_answered();       /* (ticked, then BACK or HOME) */
    int const seen = alone == AL_SUBJ ? ONB_STUDY : ONB_VERSION;      /* (after the subjects the settings wait for the next start) */
    if(set_v[SI_WELCOME] < seen) {
        set_v[SI_WELCOME] = (uint8_t)seen;
        calc_save_settings();
    }
    key_wait_release();
    return home;
}

/* (the installer's answers may not be read yet: Calculate was opened at the start, not HOME) */
bool onb_run(void) { subject_take(); alone = AL_NO; return run(); }

void onb_first_start(void)
{
    if(os_extras && set_v[SI_WELCOME] < ONB_VERSION) {
        assets_unpack_rest();       /* V110CONIC: the tour opens before HOME */
        subject_take();             /* V200SUBJ: the installer's answers */
        alone = !set_v[SI_WELCOME] ? AL_NO : set_v[SI_WELCOME] < ONB_STUDY && !subject_asked() ? AL_SUBJ : AL_NEW;     /* never both at one start */
        run();
        alone = AL_NO;
    }
}
