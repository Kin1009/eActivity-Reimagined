/* CG100+ (V101PROBSIM, 1.0.3): Prob Sim (HOME badge H), built as CG100+'s other apps are (Distribution,
   Spreadsheet): its own screens, Casio's popups, TOOLS and Settings, its setups and results kept in
   CG100P.VAR. Casio's random generator is probsim_rng.c's (found in the OS: every result is the OS's).

   Measured on OS 02.20 (scrape "Prob Sim/...", tests/v101probsim_ref from cgemu, 20 Dec 2026):
   - Probability tab: "Probability Sim" in the maths font, blue, at (0, 24); three 48-row items from
     row 48 (menu font at x 18, row + 15; pictures cut from the OS at x 304), the lit one a black bar,
     the list's scroll bar. UP/DOWN wrap. OK, EXE or NEXTTAB: that activity's Setup. BACK: nothing.
   - Setup: the activity's name as the title; 24-row lines from row 48 in the maths font, the label
     to 12 characters, ':' and the value (six in view, then the Execute button as one more line).
     OK or EXE on a number: its panel with the value and the cursor before it; a digit: the panel with
     that digit. On a choice: Casio's list, its title on the left, a tick on the value, the first row
     lit. Out of range: "Out of Domain". BACK or PREVTAB: the Probability tab. Execute or NEXTTAB:
     the Result (NEXTTAB keeps a result that is there).
   - Result: "[OK]: Toss Again" (Roll, Spin, Grab, Draw, Try) in the status bar; the last five
     trials in brackets on the left; the bar chart on the right (counts; the tallest 106 rows);
     the replacement mark top left when draws go back. OK: the same number of trials again.
     UP/DOWN: the table. BACK or PREVTAB: "Simulation data is cleared. Continue?", then Setup
     with Execute lit.
   - The random numbers are Casio's (probsim_rng.c). Coins, dice, spinner, marbles: Int(Ran# x n)
     each, weighted by Bias (the running total). Cards: the deck in order (hearts, clubs, spades,
     diamonds; A to K, or A and 7 to K in a 32-card pack), Int(Ran# x cards left) into what is left.
     Replacement Off: when the bag or the deck is empty the run stops with "No More Marbles" / "No
     More Cards" over the result and its running count (Again then only shows the message). Random Numbers: Int(Ran# x
     (end - start + 1)) + start each, drawn again when Repeat is Off and it is already in the try. */
#include "apps.h"
#include "probsim.h"
#include "settings.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"
#include "vars.h"
#include "probsim_anim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_ps_status, img_ps_tabs, img_ps_icons, img_dist_execute;
bool keypad_type(cursor_t *c, int k);
/* V101PROBSIM2: time and marks while a run draws (the simulator's clock and keys: sim.c) */
#ifdef SIM_WRAP_TEXT
void sim_wait_ms(int ms);
bool sim_at(char const *name, long v);
bool sim_watching(void);
#define PS_WAIT(ms) sim_wait_ms(ms)
#define PS_WATCH() sim_watching()
#define PS_AT(i) sim_at("TRIAL", i)
#else
#define PS_WAIT(ms) cg_sleep_ms(ms)
#define PS_WATCH() true
#define PS_AT(i) ((void)0)
#endif

#define BLUE 0x001f
#define RED  0xf800
#define PINK 0xf81f
#define CLEAR_DOT_DX 0
#define HDR_X 31        /* the headers' left (measured: "Roll" from x 32) */

//--- Drawing helpers ----------------------------------------------------------------------------

static void px(int x, int y, uint16_t c)
{
    if(x >= 0 && x < FR_W && y >= 0 && y < FR_H)
        gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}
static void bar(int x0, int y0, int x1, int y1, uint16_t c) { drect(FR_X + x0, FR_Y + y0, FR_X + x1, FR_Y + y1, c); }
static int put(int x, int y, osfont_t f, uint16_t c, char const *s) { return os_text(FR_X + x, FR_Y + y, f, c, s) - FR_X; }
static void part(int x, int y, bopti_image_t const *img, int left, int top, int w, int h)
{
    dsubimage(FR_X + x, FR_Y + y, img, left, top, w, h, DIMAGE_NONE);
}

static void bits(int x, int y, uint32_t const *r, int h, int w, uint16_t c)
{
    for(int j = 0; j < h; j++)
        for(int i = 0; i < w; i++)
            if((r[j] >> (31 - i)) & 1) px(x + i, y + j, c);
}
static uint32_t const chevron[10] = { 0xc0000000, 0xe0000000, 0x70000000, 0x38000000, 0x1c000000,
    0x1c000000, 0x38000000, 0x70000000, 0xe0000000, 0xc0000000 };

/* Prob Sim's symbols, cut from the OS's frames */
/* g_circ: 10x10 at (121,36) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const g_circ[10] = { 0x1e000000, 0x73800000, 0x40800000, 0xc0c00000, 0x80400000, 0x80400000, 0xc0c00000, 0x40800000, 0x73800000, 0x1e000000 };
/* g_dot: 10x10 at (241,174) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const g_dot[10] = { 0x1e000000, 0x7f800000, 0x7f800000, 0xffc00000, 0xffc00000, 0xffc00000, 0xffc00000, 0x7f800000, 0x7f800000, 0x1e000000 };
/* g_diam: 11x13 at (133,63) colours {(np.int64(248), np.int64(0), np.int64(0))} */
static uint32_t const g_diam[13] = { 0x04000000, 0x0e000000, 0x1f000000, 0x1f000000, 0x3f800000, 0x7fc00000, 0xffe00000, 0x7fc00000, 0x3f800000, 0x1f000000, 0x1f000000, 0x0e000000, 0x04000000 };
/* g_club: 11x12 at (133,87) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const g_club[12] = { 0x0e000000, 0x1f000000, 0x1f000000, 0x1f000000, 0x6ec00000, 0xffe00000, 0xffe00000, 0xffe00000, 0x75c00000, 0x04000000, 0x0e000000, 0x1f000000 };
/* g_heart: 11x11 at (133,112) colours {(np.int64(248), np.int64(0), np.int64(0))} */
static uint32_t const g_heart[11] = { 0x71c00000, 0xfbe00000, 0xffe00000, 0xffe00000, 0xffe00000, 0x7fc00000, 0x7fc00000, 0x3f800000, 0x1f000000, 0x0e000000, 0x04000000 };
/* g_spade: 11x12 at (133,135) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const g_spade[12] = { 0x04000000, 0x0e000000, 0x1f000000, 0x3f800000, 0x7fc00000, 0x7fc00000, 0xffe00000, 0xffe00000, 0x75c00000, 0x04000000, 0x0e000000, 0x1f000000 };
/* g_repl: 20x25 at (0,24) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const g_repl[25] = { 0xffffe000, 0x00003000, 0x00001000, 0x00001000, 0x01f81000, 0x03fc1000, 0x07fe1000, 0x0f0f1000, 0x0e071000, 0x0e071000, 0x0e071000, 0x0e071000, 0x0e071000, 0x0e071000, 0x0e071000, 0x6ec71000, 0x7fc71000, 0x3f871000, 0x1f071000, 0x0e001000, 0x04001000, 0x00001000, 0x00001000, 0x00003000, 0xffffe000 };
/* g_more: 11x17 at (372,171) colours {(np.int64(248), np.int64(0), np.int64(248))} */
static uint32_t const g_more[17] = { 0x20000000, 0x30000000, 0x38000000, 0x3c000000, 0xfe000000, 0xff000000, 0xff800000, 0xffc00000, 0xffe00000, 0xffc00000, 0xff800000, 0xff000000, 0xfe000000, 0x3c000000, 0x38000000, 0x30000000, 0x20000000 };
/* the card suits of Store's legend (maths font size) */
/* m_heart: 16x17 at (1,74) colours {(np.int64(248), np.int64(0), np.int64(0))} */
static uint32_t const m_heart[17] = { 0x1c380000, 0x7e7e0000, 0x7e7e0000, 0xffff0000, 0xffff0000, 0xffff0000, 0xffff0000, 0xffff0000, 0x7ffe0000, 0x7ffe0000, 0x3ffc0000, 0x3ffc0000, 0x1ff80000, 0x0ff00000, 0x07e00000, 0x03c00000, 0x01800000 };
/* m_club: 16x18 at (73,74) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const m_club[18] = { 0x03c00000, 0x07e00000, 0x0ff00000, 0x0ff00000, 0x0ff00000, 0x0ff00000, 0x07e00000, 0x3bdc0000, 0x7ffe0000, 0xffff0000, 0xffff0000, 0xffff0000, 0xffff0000, 0x7dbe0000, 0x399c0000, 0x03c00000, 0x0ff00000, 0x0ff00000 };
/* m_spade: 16x17 at (163,75) colours {(np.int64(0), np.int64(0), np.int64(0))} */
static uint32_t const m_spade[17] = { 0x01800000, 0x03c00000, 0x07e00000, 0x0ff00000, 0x1ff80000, 0x3ffc0000, 0x3ffc0000, 0x7ffe0000, 0x7ffe0000, 0xffff0000, 0xffff0000, 0xffff0000, 0x7dbe0000, 0x399c0000, 0x03c00000, 0x0ff00000, 0x0ff00000 };
/* m_diam: 15x19 at (254,73) colours {(np.int64(248), np.int64(0), np.int64(0))} */
static uint32_t const m_diam[19] = { 0x01000000, 0x03800000, 0x07c00000, 0x0fe00000, 0x0fe00000, 0x1ff00000, 0x3ff80000, 0x3ff80000, 0x7ffc0000, 0xfffe0000, 0x7ffc0000, 0x3ff80000, 0x3ff80000, 0x1ff00000, 0x0fe00000, 0x0fe00000, 0x07c00000, 0x03800000, 0x01000000 };
/* Graph's Trace marker, 19 x 19 round the bar's top */
static uint32_t const g_trace[19] = { 0x03f80000, 0x03f80000, 0x03180000, 0x03180000, 0x03180000, 0x03180000, 0xff1fe000, 0xff5fe000, 0xc0e06000, 0xc1b06000, 0xc0e06000, 0xff5fe000, 0xff1fe000, 0x03180000, 0x03180000, 0x03180000, 0x03180000, 0x03f80000, 0x03f80000 };

static void scrollbar(int slots, int vis, int top)
{
    if(slots <= vis) return;
    int track = at_bottom(144);
    int y0 = 48 + track * top / slots, y1 = 48 + track * (top + vis) / slots - 1;
    int x = LIST_SB_X;
    for(int y = y0; y <= y1; y++) px(x, y, OS_BLACK);
    for(int y = y0 + 1; y < y1; y++) { px(x - 1, y, OS_BLACK); px(x + 1, y, OS_BLACK); }
}

//--- The activities and their setups ---------------------------------------------------------------

enum { A_COIN, A_DICE, A_SPIN, A_MARBLE, A_CARD, A_RANDOM, A_N };
static char const *const act_name[A_N] = { "Coin Toss", "Dice Roll", "Spinner", "Marble Grab", "Card Draw",
    "Random Numbers" };
static char const *const act_verb[A_N] = { "Toss", "Roll", "Spin", "Grab", "Draw", "Try" };

/* A setup's lines */
enum { F_TRIALS, F_COINS, F_DICE, F_SIDES, F_SECTIONS, F_TYPES, F_REPL, F_DECKS, F_DECKSIZE, F_NUMS,
       F_START, F_END, F_REPEAT, F_REFRESH, F_SEED, F_EXEC };
static uint8_t const act_fields[A_N][8] = {
    { F_TRIALS, F_COINS, F_REFRESH, F_SEED, F_EXEC },
    { F_TRIALS, F_DICE, F_SIDES, F_REFRESH, F_SEED, F_EXEC },
    { F_TRIALS, F_SECTIONS, F_REFRESH, F_SEED, F_EXEC },
    { F_TRIALS, F_TYPES, F_REPL, F_REFRESH, F_SEED, F_EXEC },
    { F_TRIALS, F_DECKS, F_DECKSIZE, F_REPL, F_REFRESH, F_SEED, F_EXEC },
    { F_TRIALS, F_NUMS, F_START, F_END, F_REPEAT, F_REFRESH, F_SEED, F_EXEC },
};
static int nfields(int a) { int n = 0; while(n < 8 && (n == 0 || act_fields[a][n])) n++; return n; }

static char const *const f_label[] = { "# of Trials", "Coins", "Dice", "Die Sides", "Sections", "Marble Types",
    "Replacement", "Decks", "Deck Size", "# of RanNums", "Range Start", "Range End", "Repeat", "Refresh Freq",
    "Random Seed" };

#define NW 20       /* Bias weights (up to 20 sides) or the marbles of each type */
typedef struct {
    int16_t trials;
    uint8_t coins, dice, sides, sections, types, repl, decks, decksize, nums, start, end, repeat, refresh;
    int32_t seed;
    uint16_t w[NW];             /* Bias (coin, dice, spinner) or the marbles of each type */
} setup_t;

static setup_t su[A_N];
static setup_t const su_default = { 1, 1, 1, 6, 4, 5, 1, 1, 52, 6, 1, 40, 1, 0, 1, { 0 } };

static void su_init(int a)
{
    su[a] = su_default;
    for(int i = 0; i < NW; i++) su[a].w[i] = a == A_MARBLE ? 10 : 1;
}

/* The values a field can take (choice lists) */
static uint8_t const v_coins[] = { 1, 2, 3 }, v_sides[] = { 4, 6, 8, 12, 20 }, v_sections[] = { 2, 3, 4, 5, 6, 7, 8 },
    v_types[] = { 2, 3, 4, 5 }, v_decksize[] = { 32, 52 }, v_nums[] = { 1, 2, 3, 4, 5, 6 };
static char const *const refresh_text[4] = { "1", "20", "50", "Last" };

static uint8_t *field_byte(setup_t *s, int f)
{
    switch(f) {
    case F_COINS: return &s->coins;     case F_DICE: return &s->dice;     case F_SIDES: return &s->sides;
    case F_SECTIONS: return &s->sections; case F_TYPES: return &s->types; case F_REPL: return &s->repl;
    case F_DECKS: return &s->decks;     case F_DECKSIZE: return &s->decksize; case F_NUMS: return &s->nums;
    case F_START: return &s->start;     case F_END: return &s->end;       case F_REPEAT: return &s->repeat;
    case F_REFRESH: return &s->refresh;
    }
    return NULL;
}

static void field_text(setup_t const *s, int f, char *t, int size)
{
    switch(f) {
    case F_TRIALS: snprintf(t, size, "%d", s->trials); return;
    case F_SEED: snprintf(t, size, "%ld", (long)s->seed); return;
    case F_REPL: case F_REPEAT: snprintf(t, size, "%s", *field_byte((setup_t *)s, f) ? "On" : "Off"); return;
    case F_REFRESH: snprintf(t, size, "%s", refresh_text[s->refresh & 3]); return;
    default: snprintf(t, size, "%d", *field_byte((setup_t *)s, f)); return;
    }
}

//--- State ------------------------------------------------------------------------------------------

static int tab;                 /* 0 Probability, 1 Setup, 2 Result */
static int act;                 /* the activity */
static int ltop;                /* the list's first row in view */
static int row[A_N], rtop[A_N]; /* Setup's lit line and first line in view, per activity */
static bool go_home;

/* The results: per trial, vals[] values (each coin, each die, the section, the marble type, the card,
   each random number) */
#define MAXT 9999        /* in all (measured: "Too Many Trials / Max: 9999"); a run is up to 999 */
static uint8_t *res;
static int rcap;                /* trials res has room for */
static int ntrial, per;         /* trials done; values per trial */
static int run_act = -1;        /* the activity they are for (-1: none) */
static setup_t run_su;          /* its setup when it ran */
static int ttop;                /* the table's first trial in view */
static uint16_t left_n[NW];      /* marbles left (Replacement Off) */
static uint8_t *deck;           /* cards left (Replacement Off): each card's index in one ordered pack */
static int deck_n;
static void settings(void (*behind)(void));
static int menu(char const *title, char const *const *items, int n, unsigned chev, void (*behind)(void));

/* a probability as the OS shows it: rounded to 4 decimals, no trailing zeros ("0.1667", "0.5", "1") */
static void prob_text(uint32_t num, uint32_t den, char *out, int size)
{
    if(!den) { snprintf(out, size, "0"); return; }
    uint32_t q = (uint32_t)(((uint64_t)num * 20000 + den) / (2 * (uint64_t)den));
    if(q >= 10000) { snprintf(out, size, "1"); return; }
    if(!q) { snprintf(out, size, "0"); return; }
    char d[8];
    snprintf(d, sizeof d, "%04u", (unsigned)q);
    int n = 4;
    while(n > 1 && d[n - 1] == '0') n--;
    d[n] = 0;
    snprintf(out, size, "0.%s", d);
}

//--- Status bar and tabs ----------------------------------------------------------------------------

static void blank(void) { os_clear(); }
static void status(char const *text)
{
    os_status(&img_ps_status);
    if(text) put(39, 3, OSF_MENU, OS_WHITE, text);
}
static void tabs(int k) { os_strip_rows(at_bottom(193), &img_ps_tabs, 23 * k, 23, OS_SPLIT); }

//--- Probability tab --------------------------------------------------------------------------------

static void draw_list(void)
{
    if(act < ltop) ltop = act;
    if(act > ltop + 2) ltop = act - 2;
    blank();
    status(NULL);
    put(0, 24, OSF_MATH, BLUE, "Probability Sim");
    for(int i = ltop, y = 48; i < A_N && page_row(y, 48, 48, TO_TABS); i++, y += 48, page_row_end()) {
        bool s = i == act;
        int x1 = list_end(true);              /* V101FIX */
        if(s) { bar(0, y, x1, y + 47, OS_BLACK); theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 47); }
        menu_number(y, 48, i, s);
        put(MENU_X, y + 15, OSF_MENU, s ? OS_WHITE : OS_BLACK, act_name[i]);
        part(at_right(304), y, &img_ps_icons, 0, 48 * (i + (s ? A_N : 0)), 72, 48);
    }
    scrollbar(A_N, 3, ltop);
    tabs(0);
}

//--- Setup ------------------------------------------------------------------------------------------

static void draw_setup(void)
{
    int n = nfields(act), *r = &row[act], *t = &rtop[act];
    if(*r >= n) *r = n - 1;
    if(*r < *t) *t = *r;
    if(*r > *t + 5) *t = *r - 5;
    if(*t > n - 6) *t = n > 6 ? n - 6 : 0;
    blank();
    status(NULL);
    put(0, 24, OSF_MATH, BLUE, act_name[act]);
    for(int i = *t, y = 48; i < n && page_row(y, 24, 48, TO_TABS); i++, y += 24, page_row_end()) {
        int f = act_fields[act][i];
        bool sel = i == *r;
        if(f == F_EXEC) {
            part(at_right(288), y, &img_dist_execute, 0, sel ? 24 : 0, 92, 24);
            continue;
        }
        uint16_t fg = sel ? OS_WHITE : OS_BLACK;
        if(sel) bar(0, y, list_end(n > 6), y + 23, OS_BLACK);     /* V101FIX */
        char line[40], v[16];
        field_text(&su[act], f, v, sizeof v);
        snprintf(line, sizeof line, "%-12s:%s", f_label[f], v);
        put(0, y, OSF_MATH, fg, line);
        if(sel) bits(at_right(366), y + 7, chevron, 10, 6, OS_WHITE);
    }
    scrollbar(n, 6, *t);
    tabs(1);
}

/* A number's panel: the title, "[lo~hi]:", the value on a short line (cursor before it) */
static void (*panel_behind)(void);
static char const *np_label;    /* instead of "[lo~hi]:" (Select List No.'s "List[1~26]:") */
static bool np_empty;           /* start with nothing typed (Select List No.) */
static bool (*np_valid)(int32_t x);     /* more than the range (Range Start, End): else "Out of Domain" */
static bool number_panel(char const *title, int lo, int hi, int maxlen, int32_t *v, int first)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return false;
    cursor_t c = { e, 0 };
    char t[12];
    bool ok = false;
    while(1) {
        if(first >= 0) {
            m2_clear(e);
            c.e = e; c.pos = 0;
            m2_insert_char(&c, '0' + first);
            os_typed();
            first = -1;
        }
        else if(!e->n && !np_empty) {
            snprintf(t, sizeof t, "%ld", (long)*v);
            m2_insert_string(&c, t);
            c.pos = 0;
        }
        bool once = true;
        while(1) {
            popup_under(panel_behind, &once);
            popup_frame(53, 132);
            os_text(OS_X + 48, OS_Y + 67, OSF_MENU, OS_BLACK, title);
            for(int x = 32; x <= 344; x += 2) gint_vram[DWIDTH * (OS_Y + 108) + OS_X + x] = OS_BLACK;
            char lab[24];
            if(np_label) snprintf(lab, sizeof lab, "%s", np_label);
            else snprintf(lab, sizeof lab, "[%d~%d]:", lo, hi);
            os_text(OS_X + 48, OS_Y + 115, OSF_MENU, OS_BLACK, lab);
            int x0 = 324 - 18 * maxlen;
            if(m2_empty(e)) drect(OS_X + x0, OS_Y + 144, OS_X + x0 + 2, OS_Y + 165, OS_BLACK);    /* just the cursor */
            else m2_draw(e, OS_X + x0 - 6, OS_Y + 140, &c);
            drect(OS_X + x0, OS_Y + 168, OS_X + 326, OS_Y + 169, OS_BLACK);
            dupdate();
            int k = key_wait();
            if(k == K_HOME) { go_home = true; goto done; }
            if(k == K_BACK) goto done;
            if((k == K_EXE || k == K_OK) && m2_empty(e)) continue;          /* (V110AUDITMATHS, measured) */
            if(k == K_EXE || k == K_OK) break;
            if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
            if(!os_extras && (k == K_SHIFT || k == K_ALPHA)) { keypad_type(&c, k); continue; }      /* V110KEYS (measured): a digit after it is dead */
            if(!os_extras && keypad_mod() && k != K_LEFT && k != K_RIGHT && k != K_DEL) { keypad_mod_clear(); continue; }
            if(k >= 0 && (k == K_0 || k == K_1 || k == K_2 || k == K_3 || k == K_4 || k == K_5 || k == K_6
                          || k == K_7 || k == K_8 || k == K_9) && e->n >= maxlen) continue;
            if(k == K_LEFT || k == K_RIGHT || k == K_DEL || k == K_0 || k == K_1 || k == K_2 || k == K_3
               || k == K_4 || k == K_5 || k == K_6 || k == K_7 || k == K_8 || k == K_9)
                keypad_type(&c, k);
        }
        /* the value */
        int32_t x = 0;
        bool good = e->n > 0;
        for(int i = 0; i < e->n; i++) {
            int code = e->it[i].code;
            if(e->it[i].kind != 0 || code < '0' || code > '9') { good = false; break; }
            x = x * 10 + (code - '0');
        }
        if(good && x >= lo && x <= hi && (!np_valid || np_valid(x))) { *v = x; ok = true; goto done; }
        popup_message("Out of Domain", NULL, NULL);
    }
done:
    m2_free(e);
    key_wait_release();
    return ok;
}

static int digit_of(int k)
{
    static int const keys[10] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
    for(int i = 0; i < 10; i++) if(k == keys[i]) return i;
    return -1;
}

/* V110AUDITMATHS (measured): a digit, EXE or OK after SHIFT or ALPHA does nothing on these screens (it is handed
   on as another SHIFT, which every loop passes over) */
static int tab_key(void)
{
    int k = key_wait();
    if(k != K_SHIFT && k != K_ALPHA) return k;
    int was = k;
    k = key_wait();
    if(k == was || digit_of(k) >= 0 || k == K_EXE || k == K_OK) return K_SHIFT;
    return k;
}

/* A choice: Casio's list, the title on the left, a tick on the value, the first row lit */
static int choice(char const *title, char const *const *labels, int n, int cur)
{
    /* (measured: up to three choices in the compact panel, four and more in the list popup) */
    if(n <= 3) return popup_choose(title, labels, n, cur, panel_behind);
    popitem_t it[8];
    for(int i = 0; i < n; i++) { it[i].label = labels[i]; it[i].value = NULL; it[i].flags = POP_CHECK_ANY | (i == cur ? POP_CHECK : 0); }
    popup_title_left = true;
    popup_whole_frame = true;
    popup_fit = n;
    int r = popup_list(title, it, n, 0, panel_behind);
    popup_fit = 0;
    popup_whole_frame = false;
    popup_title_left = false;
    if(r < 0 && popup_exit_key == K_HOME) go_home = true;
    return r;
}

static void clear_results(void);
static bool results_there(void) { return run_act == act && ntrial > 0; }

/* Random Numbers' range: Start <= End, and room for a try's numbers when Repeat is Off (measured:
   "Out of Domain" otherwise; Start = End is allowed) */
static bool start_ok(int32_t x)
{
    setup_t const *s = &su[act];
    return x <= s->end && (s->repeat || s->end - x + 1 >= s->nums);
}
static bool end_ok(int32_t x)
{
    setup_t const *s = &su[act];
    return x >= s->start && (s->repeat || x - s->start + 1 >= s->nums);
}

static void edit_field(int f, int first)
{
    setup_t *s = &su[act];
    panel_behind = draw_setup;
    int32_t v;
    char nums[8][8];
    char const *lab[8];
    uint8_t const *vals = NULL;
    int nv = 0;
    char const *title = NULL;
    switch(f) {
    case F_TRIALS:
        v = s->trials;
        if(number_panel("Number of Trials", 1, 999, 3, &v, first)) s->trials = (int16_t)v;
        return;
    case F_SEED:
        v = s->seed;
        if(number_panel("Random Seed", 1, 99999, 5, &v, first)) { s->seed = v; ps_rng_seed(v); }
        return;
    case F_START:
        v = s->start;
        np_valid = start_ok;
        if(number_panel("Range Start", 0, 98, 2, &v, first)) s->start = (uint8_t)v;
        np_valid = NULL;
        return;
    case F_END:
        v = s->end;
        np_valid = end_ok;
        if(number_panel("Range End", 1, 99, 2, &v, first)) s->end = (uint8_t)v;
        np_valid = NULL;
        return;
    case F_COINS: title = "Coins:"; vals = v_coins; nv = 3; break;
    case F_DICE: title = "Dice:"; vals = v_coins; nv = 3; break;
    case F_DECKS: title = "Decks:"; vals = v_coins; nv = 3; break;
    case F_SIDES: title = "Die Sides:"; vals = v_sides; nv = 5; break;
    case F_SECTIONS: title = "Sections:"; vals = v_sections; nv = 7; break;
    case F_TYPES: title = "Marble Types:"; vals = v_types; nv = 4; break;
    case F_DECKSIZE: title = "Deck Size:"; vals = v_decksize; nv = 2; break;
    case F_NUMS: title = "Number of RanNums:"; vals = v_nums; nv = 6; break;
    case F_REPL: case F_REPEAT: {
        static char const *const onoff[2] = { "On", "Off" };
        uint8_t *b = field_byte(s, f);
        if(first >= 0) return;
        int r = choice(f == F_REPL ? "Replacement:" : "Repeat:", onoff, 2, *b ? 0 : 1);
        /* Repeat Off with fewer numbers in the range than a try takes (measured) */
        if(r == 1 && f == F_REPEAT && s->end - s->start + 1 < s->nums) popup_message("Invalid Setting", NULL, NULL);    /* over the choice */
        else if(r >= 0) *b = r == 0;
        return;
    }
    case F_REFRESH: {
        static char const *const rl[4] = { "After 1 Trial", "After 20 Trials", "After 50 Trials", "After Last Trial" };
        if(first >= 0) return;
        int r = choice("Refresh Frequency:", rl, 4, s->refresh);
        if(r >= 0) s->refresh = (uint8_t)r;
        return;
    }
    default: return;
    }
    if(first >= 0) return;
    uint8_t *b = field_byte(s, f);
    int cur = 0;
    for(int i = 0; i < nv; i++) {
        snprintf(nums[i], sizeof nums[i], "%d", vals[i]);
        lab[i] = nums[i];
        if(vals[i] == *b) cur = i;
    }
    while(1) {
        int r = choice(title, lab, nv, cur);
        /* Repeat Off: more numbers than the range has is "Out of Domain" over the list, then the list
           again (measured) */
        if(r >= 0 && f == F_NUMS && !s->repeat && vals[r] > s->end - s->start + 1) {
            popup_message("Out of Domain", NULL, NULL);
            continue;
        }
        if(r >= 0) *b = vals[r];
        return;
    }
}

//--- Running the simulation ----------------------------------------------------------------------

static int outcomes(setup_t const *s, int a)
{
    switch(a) {
    case A_COIN: return s->coins + 1;
    case A_DICE: return s->dice * s->sides - s->dice + 1;
    case A_SPIN: return s->sections;
    case A_MARBLE: return s->types;
    default: return 0;
    }
}

static int per_trial(setup_t const *s, int a)
{
    switch(a) {
    case A_COIN: return s->coins;
    case A_DICE: return s->dice;
    case A_RANDOM: return s->nums;
    default: return 1;
    }
}

#ifdef SIM_WRAP_TEXT
void sim_ps_log(int act, uint8_t const *v, int n);      /* (the simulator's SIM_TEXTLOG: one line a trial) */
#define PS_LOG(a, v, n) sim_ps_log(a, v, n)
#else
#define PS_LOG(a, v, n) ((void)0)
#endif

static int view, trace;
/* V101PROBSIM2: a run being drawn (Refresh Freq): the table and the chart show the trials up to the last
   refresh (shown), the status bar the busy icon (and the result's "[OK]: ... Again" only on Again) */
static bool run_view, run_busy, run_keep;
static int shown, busy_phase;
static int nshow(void) { return run_view ? shown : ntrial; }
static void clear_results(void)
{
    view = 0;
    trace = -1;
    free(res); res = NULL; rcap = 0;
    free(deck); deck = NULL;
    ntrial = 0;
    run_act = -1;
}

static void deck_fill(void)
{
    int one = run_su.decksize, n = one * run_su.decks;
    free(deck);
    deck = malloc(n);
    deck_n = deck ? n : 0;
    for(int i = 0; i < deck_n; i++) deck[i] = (uint8_t)(i % one);
    for(int i = 0; i < NW; i++) left_n[i] = run_su.w[i];
}

static void one_trial(uint8_t *out)
{
    setup_t const *s = &run_su;
    switch(run_act) {
    case A_COIN:
        for(int i = 0; i < s->coins; i++) out[i] = (uint8_t)ps_rng_pick(s->w, 2);
        break;
    case A_DICE:
        for(int i = 0; i < s->dice; i++)
            out[i] = (uint8_t)(1 + ps_rng_pick(s->w, s->sides));
        break;
    case A_SPIN:
        out[0] = (uint8_t)(1 + ps_rng_pick(s->w, s->sections));
        break;
    case A_MARBLE:
        if(s->repl) out[0] = (uint8_t)ps_rng_pick(s->w, s->types);
        else {
            uint16_t w[NW];
            for(int i = 0; i < s->types; i++) w[i] = left_n[i];
            int k = ps_rng_pick(w, s->types);
            out[0] = (uint8_t)k;
            if(left_n[k]) left_n[k]--;
        }
        break;
    case A_CARD:
        if(s->repl) out[0] = (uint8_t)(ps_rng_int(s->decksize * s->decks) % s->decksize);
        else {
            int k = ps_rng_int(deck_n);
            out[0] = deck[k];
            memmove(deck + k, deck + k + 1, deck_n - k - 1);
            deck_n--;
        }
        break;
    case A_RANDOM: {
        int span = s->end - s->start + 1;
        for(int i = 0; i < s->nums; i++) {
            int v, tries = 0;
            again:
            v = s->start + ps_rng_int(span);
            if(!s->repeat && tries++ < 1000)
                for(int j = 0; j < i; j++) if(out[j] == v) goto again;
            out[i] = (uint8_t)v;
        }
        break;
    }
    }
}

/* Replacement Off: nothing left to draw */
static bool none_left(void)
{
    if(run_su.repl) return false;
    if(run_act == A_CARD) return deck_n == 0;
    if(run_act == A_MARBLE) {
        for(int i = 0; i < run_su.types; i++) if(left_n[i]) return false;
        return true;
    }
    return false;
}

static int counted;             /* the trials the last run drew (its count's box) */
static void draw_stopped(void);
static void run_start(bool again);
static void run_step(int i, int n);
static void play_anim(uint8_t const *t);
static bool run_view, run_busy;

/* n more trials (Execute: from none) */
static void simulate(int n, bool again)
{
    if(run_act != act) {
        clear_results();
        run_act = act;
        run_su = su[act];
        per = per_trial(&run_su, act);
        deck_fill();
    }
    int want = n;
    if(ntrial + n > MAXT) n = MAXT - ntrial;
    if(ntrial + n > rcap) {
        uint8_t *p = realloc(res, (size_t)(ntrial + n) * per);
        if(!p) n = rcap - ntrial;
        else { res = p; rcap = ntrial + n; }
    }
    int done = 0, start = ntrial;
    bool anim = set_get(SI_ANIM) && n > 0 && !none_left();
    work_begin();                   /* V200STOP */
    work_icon_own();
    run_start(again);
    run_view = run_busy = true;
    for(; done < n && !none_left() && !(done && work_stop()); done++) {
        one_trial(res + per * ntrial);
        PS_LOG(run_act, res + per * ntrial, per);
        ntrial++;
        if(!PS_WATCH()) continue;
        if(done == 0 && anim) play_anim(res + per * (ntrial - 1));
        run_step(done + 1, n);
    }
    int how = work_end();
    if(n > 1 && !how && done && PS_WATCH()) PS_WAIT(300);      /* (the last frame stays a while before the Result: measured) */
#ifndef M2_HOST
    if(anim) os_keys_taken();   /* (a key pressed during the animation does nothing, as on the OS: its press is taken here) */
#endif
    {
        /* (what the table showed at the last refresh, drawn or not) */
        static uint8_t const every[4] = { 1, 20, 50, 0 };
        int e = every[run_su.refresh & 3];
        shown = start + (e ? done - done % e : 0);
        if(how) shown = ntrial;     /* (measured: AC: every trial done is in the table) */
    }
    run_view = run_busy = false;
    ttop = ntrial > 5 ? ntrial - 5 : 0;
    /* the bag or the deck is empty (Replacement Off), or 9999 in all: the OS stops there; behind
       its message, the result with this run's count in its box when it drew any (measured) */
    counted = done;
    if(how) work_break(how, draw_stopped);
    else if(done < n) popup_message(run_act == A_MARBLE ? "No More Marbles" : "No More Cards", NULL, draw_stopped);
    else if(done < want) popup_message("Too Many Trials", "Max: 9999", draw_stopped);
}

//--- Result -----------------------------------------------------------------------------------------

/* The outcome a trial counts for on the chart (0 .. outcomes - 1) */
static int outcome(uint8_t const *t)
{
    switch(run_act) {
    case A_COIN: { int h = 0; for(int i = 0; i < run_su.coins; i++) h += t[i]; return run_su.coins == 1 ? t[0] : h; }
    case A_DICE: { int s = 0; for(int i = 0; i < run_su.dice; i++) s += t[i]; return s - run_su.dice; }
    case A_SPIN: return t[0] - 1;
    case A_MARBLE: return t[0];
    }
    return 0;
}

static char const *const ranks[13] = { "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };

static char const *card_rank(int c);
/* a card (its place in one ordered pack: hearts, clubs, spades, diamonds) -> its rank (0 A .. 12 K)
   and suit; a 32-card pack has A, 7-K in each suit (measured: the OS's draws with Replacement Off) */
static int card_r(int c)
{
    static uint8_t const r32[8] = { 0, 6, 7, 8, 9, 10, 11, 12 };
    return run_su.decksize == 32 ? r32[c % 8] : c % 13;
}
static int card_s(int c) { return (run_su.decksize == 32 ? c / 8 : c / 13) % 4; }

/* One cell of the table: trial i, column col (Card: the rank; its suit is drawn after it) */
static void cell_text(int i, int col, char *out, int size)
{
    uint8_t const *t = res + per * i;
    switch(run_act) {
    case A_COIN: {
        /* one coin: the ○s so far; more: the ○s of this toss */
        int h = 0;
        if(run_su.coins == 1) for(int j = 0; j <= i; j++) h += res[per * j];
        else for(int c = 0; c < run_su.coins; c++) h += t[c];
        snprintf(out, size, "%d", h);
        return;
    }
    case A_DICE: { int s = 0; for(int c = 0; c < run_su.dice; c++) s += t[c]; snprintf(out, size, "%d", s); return; }
    case A_SPIN: snprintf(out, size, "%d", t[0]); return;
    case A_MARBLE: snprintf(out, size, "%c", 'A' + t[0]); return;
    case A_CARD: snprintf(out, size, "%s", card_rank(t[0])); return;
    case A_RANDOM: snprintf(out, size, "%d", t[col]); return;
    }
    out[0] = 0;
}

/* The OS draws the table and the chart's labels in 12 px cells: s right-aligned in k cells from x */
#define CELL 12
static void cells(int x, int y, int k, uint16_t c, char const *s)
{
    int n = strlen(s);
    for(int i = 0; i < n; i++) {
        char ch[2] = { s[i], 0 };
        int cx = x + CELL * (k - n + i);
        /* (A-E, J and K sit a column left of the digits' rule: measured; Q does not) */
        put(cx + (CELL - os_text_width(OSF_MENU, ch)) / 2 - ((ch[0] >= 'A' && ch[0] <= 'E') || ch[0] == 'J' || ch[0] == 'K'),
            y, OSF_MENU, c, ch);
    }
}

/* a table's bracket; its feet only where the data starts (top) and ends (bottom) */
static void bracket(int x, int y0, int y1, int dir, bool top, bool bottom)
{
    for(int y = y0; y <= y1; y++) px(x, y, OS_BLACK);
    for(int i = 0; i <= 6; i++) {
        if(top) px(x + dir * i, y0, OS_BLACK);
        if(bottom) px(x + dir * i, y1, OS_BLACK);
    }
}

static int cleft;               /* the chart's first outcome in view */

static char const *card_rank(int c) { return ranks[card_r(c)]; }

/* a chart's label under its bar (centre xm; the OS's cells) */
static void chart_label(int i, int xm)
{
    char t[8];
    switch(run_act) {
    case A_COIN:
        if(run_su.coins == 1) { bits(xm - 5, 174, i ? g_circ : g_dot, 10, 10, OS_BLACK); return; }
        snprintf(t, sizeof t, "%d", i);
        cells(xm - CELL, 171, 1, OS_BLACK, t);
        bits(xm + 1, 174, g_circ, 10, 10, OS_BLACK);
        return;
    case A_DICE: snprintf(t, sizeof t, "%d", i + run_su.dice); break;
    case A_SPIN: snprintf(t, sizeof t, "%d", i + 1); break;
    case A_MARBLE: snprintf(t, sizeof t, "%c", 'A' + i); break;
    default: return;
    }
    int k = strlen(t);
    cells(xm - CELL * k / 2, 171, k, OS_BLACK, t);
}

/* Results Display (view): 0 Graph + Table, 1 Table, 2 Graph */

/* the chart: the Result's (beside the table, six bars in view) or Graph's (the whole width, 13) */
typedef struct { int16_t axis, tick, vis, arrow_l, arrow_r; int16_t const *x0, *pitch, *w; } chart_t;
static int16_t const n_x0[7] = { 0, 0, 217, 214, 208, 208, 208 }, n_pitch[7] = { 0, 0, 84, 56, 44, 34, 28 },
    n_w[7] = { 0, 0, 59, 37, 33, 25, 21 };
static int16_t const g_x0[14] = { 0, 0, 95, 65, 30, 21, 21, 20, 20, 21, 21, 21, 21, 21 },
    g_pitch[14] = { 0, 0, 135, 101, 92, 75, 61, 52, 46, 40, 36, 32, 29, 27 },
    g_w[14] = { 0, 0, 59, 55, 51, 41, 33, 29, 25, 21, 21, 21, 21, 21 };      /* (n = 9 cannot happen) */
static chart_t const ch_result = { 194, 5, 6, 202, 372, n_x0, n_pitch, n_w },
    ch_graph = { 5, 4, 13, 15, 369, g_x0, g_pitch, g_w };
/* (trace: Graph's Trace, the outcome under the marker; -1: off) */

/* each outcome's count */
static int counts(int *cnt, int n)
{
    int max = 0;
    for(int i = 0; i < n; i++) cnt[i] = 0;
    for(int i = 0, nt = nshow(); i < nt; i++) {
        int o = outcome(res + per * i);
        if(o >= 0 && o < n) cnt[o]++;
    }
    for(int i = 0; i < n; i++) if(cnt[i] > max) max = cnt[i];
    return max;
}

#define MS_DX (-1)
static void draw_chart(chart_t const *c)
{
    int n = outcomes(&run_su, run_act);
    if(n <= 0 || n > 64) return;
    int vis = n < c->vis ? n : c->vis;
    if(trace >= 0) { if(trace < cleft) cleft = trace; if(trace >= cleft + vis) cleft = trace - vis + 1; }
    if(cleft > n - vis) cleft = n - vis;
    if(cleft < 0) cleft = 0;
    int cnt[64], max = counts(cnt, n);
    for(int y = 25; y <= 160; y++) px(c->axis, y, OS_BLACK);
    for(int x = c->axis; x <= 381; x++) px(x, 160, OS_BLACK);
    for(int x = c->axis; x < c->axis + c->tick; x++) px(x, 54, OS_BLACK);     /* (also with no bars yet: measured) */
    for(int k = 0; k < vis; k++) {
        int i = cleft + k, x0 = c->x0[vis] + c->pitch[vis] * k, x1 = x0 + c->w[vis] - 1;
        if(max && cnt[i]) {
            int top = 160 - cnt[i] * 106 / max;
            for(int x = x0; x <= x1; x++) px(x, top, OS_BLACK);
            for(int y = top; y <= 160; y++) { px(x0, y, OS_BLACK); px(x1, y, OS_BLACK); }
            for(int y = top + 1; y < 160; y++)
                for(int x = x0 + 1; x < x1; x++) px(x, y, (x + y) & 1 ? BLUE : OS_WHITE);
        }
        chart_label(i, x0 + c->w[vis] / 2);
    }
    if(max && trace < 0 && set_get(SI_MAXSCALE)) {
        /* Settings > Maximum Scale: the tallest bar's count by the axis's top (measured) */
        char t[8];
        snprintf(t, sizeof t, "%d", max);
        put(c->axis + c->tick + MS_DX, 31, OSF_MENU, OS_BLACK, t);
    }
    if(cleft + vis < n) bits(c->arrow_r, 171, g_more, 17, 11, PINK);
    if(cleft > 0)                       /* (the same arrow, mirrored) */
        for(int j = 0; j < 17; j++)
            for(int i = 0; i < 11; i++)
                if((g_more[j] >> (31 - i)) & 1) px(c->arrow_l - i, 171 + j, PINK);
    if(trace >= 0 && trace < n) {
        /* Trace (measured): the count and its share at the top, the marker on the bar's top */
        int k = trace - cleft, xm = c->x0[vis] + c->pitch[vis] * k + c->w[vis] / 2;
        int top = max ? 160 - cnt[trace] * 106 / max : 160;
        char t[24], p[16];
        /* (the value a column further than the font's space puts it: measured) */
        snprintf(t, sizeof t, "%d", cnt[trace]);
        put(put(8, 25, OSF_MENU, OS_BLACK, "Freq: ") + 1, 25, OSF_MENU, OS_BLACK, t);
        prob_text(cnt[trace], ntrial, p, sizeof p);
        put(put(197, 25, OSF_MENU, OS_BLACK, "Prob: ") + 1, 25, OSF_MENU, OS_BLACK, p);
        /* (filled inside: the cross's arms, x 6-12 and rows 6-12 of its 19) */
        bar(xm - 3, top - 9, xm + 3, top + 9, 0xffdf);      /* (the OS's 248,248,248: measured) */
        bar(xm - 9, top - 3, xm + 9, top + 3, 0xffdf);
        bits(xm - 9, top - 9, g_trace, 19, 19, PINK);
        /* (its centre white, pink every other 0.5 s: the shared cursor blink, math2d.h; measured) */
        px(xm, top, PINK);
        m2_blink_mark(OS_X - FR_X + xm, OS_Y - FR_Y + top, OS_X - FR_X + xm, OS_Y - FR_Y + top);
        px(xm, top, OS_WHITE);
        m2_blink_drawn();
    }
}

static void draw_suit(int x, int y, int card)
{
    static uint32_t const *const g[4] = { g_heart, g_club, g_spade, g_diam };
    static uint8_t const h[4] = { 11, 12, 12, 13 }, dy[4] = { 2, 1, 1, 1 };
    int s = card_s(card);
    bits(x, y + dy[s], g[s], h[s], 11, s == 0 || s == 3 ? RED : OS_BLACK);
}

/* the table's columns: Graph + Table one (the sum, the ○s, the section...), Table also each coin and die */
static int table_cols(void)
{
    if(view == 1 && run_act == A_COIN) return run_su.coins + 1;
    if(view == 1 && run_act == A_DICE) return run_su.dice + 1;
    return run_act == A_RANDOM ? run_su.nums : 1;
}

static void draw_table(void)
{
    int nt = nshow();
    int rows = nt < 5 ? nt : 5;
    if(run_view) ttop = nt > 5 ? nt - 5 : 0;
    if(ttop > nt - rows) ttop = nt - rows;
    if(ttop < 0) ttop = 0;
    bool wide = run_act == A_RANDOM;
    int ncol = table_cols();
    bool each = view == 1 && (run_act == A_COIN || run_act == A_DICE);    /* a column per coin, die */
    /* Replacement / Repeat On (not on Table: measured) */
    if(view == 0 && ((run_act == A_MARBLE || run_act == A_CARD) ? run_su.repl : run_act == A_RANDOM && run_su.repeat))
        bits(0, 24, g_repl, 25, 20, OS_BLACK);
    /* headers */
    put(HDR_X, 33, OSF_MENU, OS_BLACK, act_verb[run_act]);
    for(int x = 24; x <= 86; x++) px(x, 51, OS_BLACK);
    for(int c = 0; c < ncol; c++) {
        int x0 = wide ? 101 + 41 * c : 95 + 71 * c, x1 = wide ? x0 + 26 : x0 + 62, xm = wide ? 114 + 41 * c : 126 + 71 * c;
        char h[8];
        if(wide || (each && c < ncol - 1)) { snprintf(h, sizeof h, "%d", c + 1); cells(xm - 6, 33, 1, OS_BLACK, h); }
        else if(run_act == A_COIN) bits(xm - 5, 36, g_circ, 10, 10, OS_BLACK);
        else put(x0 + 7, 33, OSF_MENU, OS_BLACK, run_act == A_DICE ? LANG_ID(3728, "Sum") : run_act == A_SPIN ? "Sect" :
                 run_act == A_MARBLE ? LANG_ID(3732, "Type") : "Card");
        for(int x = x0; x <= x1; x++) px(x, 51, OS_BLACK);
    }
    /* (none yet, while a run draws: the brackets of one row, measured) */
    int y0 = 62, y1 = 62 + 24 * (rows ? rows : 1) - 7;
    int xr = wide ? 342 - 41 * (6 - ncol) : 166 + 71 * (ncol - 1);
    bool top = ttop == 0, bottom = ttop + rows == nt;
    int seen = rows;
    if(os_extras && !bottom) { y1 = TABS_END; seen = nt - ttop; }      /* V200EDGES: the next row, cut above the tabs */
    bracket(14, y0, y1, 1, top, bottom);
    bracket(xr, y0, y1, -1, top, bottom);
    if(!rows) return;
    /* the values' cells: centred on their column, right-aligned */
    int k = run_act == A_COIN && run_su.coins == 1 ? 4 : run_act == A_DICE || wide ? 2 : run_act == A_CARD ? 3 : 1;
    for(int r = 0, y = 62; r < seen && page_row(y, 24, 62, TO_TABS); r++, y += 24, page_row_end()) {
        int i = ttop + r;
        uint8_t const *tr = res + per * i;
        char t[16];
        snprintf(t, sizeof t, "%d", i + 1);
        cells(31, y, 4, OS_BLACK, t);
        for(int c = 0; c < ncol; c++) {
            int xm = wide ? 114 + 41 * c : 126 + 71 * c;
            if(each && c < ncol - 1) {
                if(run_act == A_COIN) bits(xm - 5, y + 3, tr[c] ? g_circ : g_dot, 10, 10, OS_BLACK);
                else { snprintf(t, sizeof t, "%d", tr[c]); cells(xm - CELL, y, 2, OS_BLACK, t); }
                continue;
            }
            cell_text(i, c, t, sizeof t);
            if(run_act == A_CARD) {
                int card = tr[0];
                uint16_t col = card_s(card) == 0 || card_s(card) == 3 ? RED : OS_BLACK;
                cells(xm - CELL * k / 2, y, 2, col, t);
                draw_suit(xm + 7, y, card);
            }
            else cells(xm - CELL * k / 2, y, k, OS_BLACK, t);
        }
    }
}

/* the status bar's busy icon while a run draws (measured: four turns) */
static void busy_icon(void) { busy_draw(busy_phase); }

static void status_result(void)
{
    char t[32];
    snprintf(t, sizeof t, "[OK]: %s Again", act_verb[run_act]);
    status(t);
}

static void draw_result(void)
{
    blank();
    if(!results_there()) { status(NULL); tabs(2); return; }
    if(view == 0 && (!run_busy || run_keep)) status_result();
    else status(NULL);
    if(run_busy) busy_icon();
    if(view != 2) draw_table();
    if(view == 0 && run_act <= A_MARBLE) draw_chart(&ch_result);
    if(view == 2) draw_chart(&ch_graph);
    tabs(2);
}

/* "Simulation data is cleared . / Continue?" OK / Cancel (popup_ask's panel; the OS's space before
   the full stop is narrower than the font's: measured) */
#define COUNT_Y 32
/* the running count, as the OS shows it while it draws (a 39 x 23 box, the number right-aligned) */
static void draw_count(int n)
{
    drect(FR_X + 270, FR_Y + 27, FR_X + 308, FR_Y + 49, OS_WHITE);
    bar(270, 27, 308, 27, OS_BLACK); bar(270, 49, 308, 49, OS_BLACK);
    bar(270, 27, 270, 49, OS_BLACK); bar(308, 27, 308, 49, OS_BLACK);
    char t[8];
    snprintf(t, sizeof t, "%d", n);
    cells(271, COUNT_Y, 3, OS_BLACK, t);
}
/* behind "No More Marbles" and "Too Many Trials": the run's last frame (the table as at its last refresh:
   with After Last Trial, the one from before the run; measured) */
static void draw_stopped(void)
{
    bool v = run_view;
    run_view = counted > 0;
    draw_result();
    run_view = v;
    if(counted) draw_count(counted);
}

//--- The animations and the run (V101PROBSIM2) --------------------------------------------------------

/* Measured in cgemu (OS 02.20): after Execute (NEXTTAB) the screen gets the busy icon at once; the
   activity's animation of the first trial starts about 100 ms later (60 ms sooner on Again), its frames
   at the OS's times (probsim_anim_data.c), in a panel over the Result (status bar: the busy icon, and
   "[OK]: ... Again" only when it was there). Its last frame stays about 0.6 s. Keys pressed meanwhile
   do nothing. Then the run: each trial puts its number in the count's box; every Refresh Freq trials
   the table and the chart are drawn again (After Last Trial: never while it runs). The busy icon turns a
   quarter at the run's first frame, then about every 0.8 s. At the end, the Result. */
static uint32_t an_t0, busy_at, box_at;
static int an_off;
static bool an_first;

static void an_at(int ms)
{
    int d = (int)(an_t0 + (uint32_t)(ms - an_off) - cg_ms());
#ifndef M2_HOST
    for(; d > 20 && !work_halted(); d = (int)(an_t0 + (uint32_t)(ms - an_off) - cg_ms())) PS_WAIT(20);     /* V200STOP: AC ends it */
#endif
    if(d > 0 && !work_halted()) PS_WAIT(d);
}

/* the animation's panel: a black frame with a shadow right and below, white inside (measured) */
static void an_panel(void)
{
    static uint16_t const rows[17][5] = { { 25, 119, 263 }, { 26, 117, 265 }, { 27, 116, 119, 263, 266 },
        { 28, 115, 117, 265, 267 }, { 29, 114, 116, 266, 268 }, { 30, 114, 115, 267, 268 }, { 31, 113, 115, 267, 269 },
        { 32, 113, 114, 268, 270 }, { 184, 113, 115, 267, 271 }, { 185, 114, 115, 267, 271 }, { 186, 114, 116, 266, 270 },
        { 187, 115, 117, 265, 270 }, { 188, 116, 119, 263, 269 }, { 189, 117, 268 }, { 190, 118, 267 },
        { 191, 119, 266 }, { 192, 120, 264 } };
    for(int y = 33; y <= 183; y++) {
        bar(113, y, 114, y, OS_BLACK); bar(115, y, 267, y, OS_WHITE); bar(268, y, 271, y, OS_BLACK);
    }
    for(int i = 0; i < 17; i++) {
        uint16_t const *r = rows[i];
        bar(r[1], r[0], r[2], r[0], OS_BLACK);
        if(r[3]) { bar(r[2] + 1, r[0], r[3] - 1, r[0], OS_WHITE); bar(r[3], r[0], r[4], r[0], OS_BLACK); }
    }
    theme_shadow_rect(FR_X + 113, FR_Y + 25, FR_X + 271, FR_Y + 192);
}

/* a sprite (probsim_anim.h's run-length code) with its top left at (x, y); ink >= 0: in that colour;
   only rows an_y0 - an_y1 */
static int an_y0 = 0, an_y1 = 215;
static void an_ink(int id, int x, int y, int ink)
{
    psa_spr_t const *s = &psa_spr[id];
    uint8_t const *p = psa_rle + s->off;
    int n = s->w * s->h;
    for(int i = 0; i < n; p++) {
        int c = *p >> 5, k = (*p & 31) + 1;
        if(c == 7) c = *++p;
        if(c) for(int j = i; j < i + k; j++) {
            int yy = y + j / s->w;
            if(yy >= an_y0 && yy <= an_y1) px(x + j % s->w, yy, ink >= 0 ? ink : psa_pal[c]);
        }
        i += k;
    }
}
static void an_spr(int id, int x, int y) { an_ink(id, x, y, -1); }


/* a frame at ms: the Result behind it the first time, then the empty panel (the caller draws in it) */
static void an_frame(int ms)
{
    an_at(ms);
    if(an_first) { draw_result(); an_first = false; }
    if(run_act != A_RANDOM) an_panel();
}

/* frames of sprites at their times, up to (not at) ms */
static void an_puts(psa_put_t const *f, int ms)
{
    for(; f->spr >= 0 && f->ms < ms && !work_halted(); f++) {
        an_frame(f->ms);
        an_spr(f->spr, f->x, f->y);
        dupdate();
    }
}

/* The spinner's arrow at angle a (degrees, clockwise from up), drawn: its shaft a red line between black
   ones, its head and feathers filled red, outlined black (shaped after the OS's frames, not its code) */
static double an_c, an_s;
static void an_pt(int x, int y, double *ox, double *oy)
{
    *ox = psa_spin.cx + x * an_c - y * an_s;
    *oy = psa_spin.cy + x * an_s + y * an_c;
}
static int an_rd(double v) { return (int)floor(v + 0.5); }
static void an_line(int x0, int y0, int x1, int y1, int c)
{
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
    for(int k = 0; k <= n; k++) {
        double x = n ? x0 + (double)(x1 - x0) * k / n : x0, y = n ? y0 + (double)(y1 - y0) * k / n : y0;
        px(an_rd(x), an_rd(y), c);
    }
}
static void an_poly(int8_t const (*p)[2], int n, int flip)
{
    double vx[8], vy[8];
    int rx[8], ry[8];
    for(int i = 0; i < n; i++) {
        an_pt(p[i][0], p[i][1] * flip, &vx[i], &vy[i]);
        rx[i] = an_rd(vx[i]); ry[i] = an_rd(vy[i]);
    }
    double y0 = vy[0], y1 = vy[0];
    for(int i = 1; i < n; i++) { if(vy[i] < y0) y0 = vy[i]; if(vy[i] > y1) y1 = vy[i]; }
    for(int y = (int)y0 - 1; y <= (int)y1 + 1; y++) {
        double xs[8];
        int k = 0;
        for(int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            if((vy[i] <= y && y < vy[j]) || (vy[j] <= y && y < vy[i]))
                xs[k++] = vx[i] + (y - vy[i]) * (vx[j] - vx[i]) / (vy[j] - vy[i]);
        }
        for(int a = 1; a < k; a++) for(int b = a; b > 0 && xs[b] < xs[b - 1]; b--) { double t = xs[b]; xs[b] = xs[b - 1]; xs[b - 1] = t; }
        for(int a = 0; a + 1 < k; a += 2)
            for(int x = (int)ceil(xs[a]); x <= (int)floor(xs[a + 1]); x++) px(x, y, RED);
    }
    for(int i = 0; i < n; i++) an_line(rx[i], ry[i], rx[(i + 1) % n], ry[(i + 1) % n], OS_BLACK);
}
static void an_arrow(double a)
{
    static int8_t const head[7][2] = { { 25, 0 }, { 15, -4 }, { 14, -3 }, { 16, -1 }, { 16, 1 }, { 14, 3 }, { 15, 4 } };
    static int8_t const feather[5][2] = { { -24, -3 }, { -17, -3 }, { -14, 0 }, { -21, 0 }, { -25, -2 } };
    double r = (a - 90) * 3.14159265358979323846 / 180, x, y;
    an_c = cos(r); an_s = sin(r);
    an_pt(-18, 0, &x, &y); int ax = an_rd(x), ay = an_rd(y);
    an_pt(17, 0, &x, &y); int bx = an_rd(x), by = an_rd(y);
    int ox = 0, oy = 1;
    if(abs(by - ay) > abs(bx - ax)) { ox = 1; oy = 0; }
    an_line(ax - ox, ay - oy, bx - ox, by - oy, OS_BLACK);
    an_line(ax + ox, ay + oy, bx + ox, by + oy, OS_BLACK);
    an_poly(feather, 5, 1);
    an_poly(feather, 5, -1);
    an_poly(head, 7, 1);
    an_line(ax, ay, bx, by, RED);
}

/* Random Numbers' number v in box x0's digits, moved down dy, rows 97-120 only */
static void an_num(int x0, int v, int dy)
{
    an_y0 = 97; an_y1 = 120;
    an_spr(psa_rand.digit[v % 10], x0 + 23, 98 + dy);
    if(v >= 10) an_spr(psa_rand.digit[v / 10 % 10], x0 + 5, 98 + dy);
    an_y0 = 0; an_y1 = 215;
}

/* the spinner's frame with its arrow at a */
static void an_spin(double a)
{
    psa_spin_t const *p = &psa_spin;
    int n = run_su.sections;
    an_spr(p->ring[0], p->ring[1], p->ring[2]);
    an_spr(p->wheel[n - 2][0], p->wheel[n - 2][1], p->wheel[n - 2][2]);
    double m = fmod(a, 360);
    int sec = (int)(m * n / 360);
    an_spr(p->dig[sec < 0 ? 0 : sec > n - 1 ? n - 1 : sec], p->dig_x, p->dig_y);
    an_arrow(a);
    an_spr(p->hub[0], p->hub[1], p->hub[2]);
}

static void play_anim(uint8_t const *t)
{
    an_first = true;
    if(!psa_open()) return;            /* (no memory for the sprites: the run goes on without) */
    switch(run_act) {
    case A_COIN: {
        psa_coin_t const *c = &psa_coin;
        an_puts(psa_coin_fly, c->face_ms);  /* (up to its { -1 }: without one the toss read on past the table and hung) */
        an_frame(c->face_ms);
        for(int i = 0; i < run_su.coins; i++) an_spr(t[i] ? c->tails : c->heads, c->x, c->ys[run_su.coins - 1][i]);
        dupdate();
        an_at(c->end_ms);
        break;
    }
    case A_DICE: {
        psa_dice_t const *d = &psa_dice;
        int k = 0;
        while(k < 4 && v_sides[k] != run_su.sides) k++;
        an_puts(d->roll[k], d->face_ms);
        an_frame(d->face_ms);
        for(int i = 0; i < run_su.dice; i++) {
            int16_t const (*f)[3] = d->face[k];
            int x = d->x, y = d->ys[run_su.dice - 1][i];
            if(run_su.sides == 6) { an_spr(f[t[i] - 1][0], x + f[t[i] - 1][1], y + f[t[i] - 1][2]); continue; }
            x += f[0][1]; y += f[0][2];
            an_spr(f[0][0], x, y);
            an_spr(f[t[i]][0], x + f[t[i]][1], y + f[t[i]][2]);
        }
        dupdate();
        an_at(d->end_ms);
        break;
    }
    case A_MARBLE: {
        psa_marb_t const *m = &psa_marb;
        for(int k = 0; k < m->n && !work_halted(); k++) {
            an_frame(m->fr[k][1]);
            if(m->fr[k][0] >= 0) an_spr(m->marble[t[0]], m->x, m->fr[k][0]);
            an_spr(m->bag, m->bag_x, m->bag_y);
            dupdate();
        }
        an_at(m->end_ms);
        break;
    }
    case A_SPIN: {
        /* (measured: from section 1's middle a turn and more clockwise, about 10 degrees a frame, then
           five of 5 degrees to 5 degrees short of the result's middle; its last frame stays 0.6 s) */
        int n = run_su.sections;
        double w = 360.0 / n, start = w / 2, rot = 355 + w * (t[0] - 1);
        int k = (int)((rot - 25) / 10), f0 = psa_spin.first[n - 2], j;
        for(j = 0; j <= k + 5 && !work_halted(); j++) {
            an_frame(f0 + j * 41 / 4);
            an_spin(j <= k ? start + (rot - 25) * j / k : start + rot - 25 + 5 * (j - k));
            dupdate();
        }
        an_at(f0 + (j - 1) * 41 / 4 + 600);
        break;
    }
    case A_RANDOM: {
        /* (measured: each box from its number less 11 up to it, a half-way frame between two (the new one
           coming down from above), the first from the number itself; slower the more numbers) */
        int K = run_su.nums, span = run_su.end - run_su.start + 1;
        psa_rand_t const *r = &psa_rand;
        int16_t const *p = r->panel[K - 1];
        /* (the half-way frames shorter than the whole ones by d ms; one-digit numbers a little faster) */
        int d = K > 4 ? 20 : 5 * (K - 1), quick = run_su.end < 10 ? 8 * (K - 1) : 0;
        int first = r->first[K - 1], last = r->last[K - 1] - quick, two = 2 * (last - first) + d;
        for(int j = 0; j < 24 && !work_halted(); j++) {
            an_frame(first + (two * j / 23 - (j & 1) * d) / 2);
            an_spr(p[0], p[1], p[2]);
            for(int i = 0; i < K; i++) {
                int x0 = 193 - 25 * K + 50 * i;
                int w = run_su.start + ((t[i] - run_su.start - 11 + j / 2) % span + span) % span;
                if(j & 1) an_num(x0, w, 0);
                else {
                    int old = j ? run_su.start + ((w - run_su.start - 1) % span + span) % span : t[i];
                    an_num(x0, w, -12);
                    an_num(x0, old, 12);
                }
            }
            dupdate();
        }
        an_at(r->end[K - 1] - quick);
        break;
    }
    case A_CARD: {
        psa_card_t const *c = &psa_card;
        an_puts(c->fr, c->face_ms);
        an_frame(c->face_ms);
        an_spr(c->back[0], c->back[1], c->back[2]);
        int x = c->blank[1], y = c->blank[2], r = card_r(t[0]), s = card_s(t[0]);
        int ink = s == 0 || s == 3 ? RED : OS_BLACK;
        int16_t const *rk = c->rank[r], *sk = c->suit[s];
        an_spr(c->blank[0], x, y);
        an_ink(rk[0], x + rk[1] - psa_spr[rk[0]].w + 1, y + rk[2], ink);
        an_ink(rk[0], x + rk[3], y + rk[4], ink);
        an_ink(sk[0], x + sk[1], y + sk[2], ink);
        an_ink(sk[0], x + sk[3], y + sk[4], ink);
        dupdate();
        an_at(c->end_ms);
        break;
    }
    }
    psa_close();
}

/* the run's start: the busy icon on what is on screen */
static void run_start(bool again)
{
    an_t0 = box_at = cg_ms();
    an_off = again ? 60 : 0;
    run_keep = again && view == 0;
    busy_phase = 0;
    shown = ntrial;
    if(!PS_WATCH()) return;
    an_at(65);                  /* (the busy icon comes about 65 ms after the key: measured) */
    busy_icon();
    dupdate();
}

#define RUN_FULL_MS 50      /* (the simulator's clock: a frame of the table and the chart, as the OS's) */
#define RUN_BOX_MS 3        /* (... and one of the count's box alone) */
/* trial i of n done: its count, and the table and the chart at each refresh */
static void run_step(int i, int n)
{
    static uint8_t const every[4] = { 1, 20, 50, 0 };
    int e = every[run_su.refresh & 3];
    bool refresh = e && i % e == 0;
    uint32_t now = cg_ms();
    if(i > 1 && (int)(now - busy_at) >= 900) { busy_phase++; busy_at = now; }
    counted = i;
    if(refresh) shown = ntrial;
    /* (the first trial's frame is a whole one too: the panel goes; the busy icon turns 10 ms later
       but after the coin and the dice, and the Result of one trial follows 20 ms after) */
    if(refresh || i == 1) {
        draw_result();
        if(n > 1) draw_count(i);        /* (a run of one trial has no count: measured) */
        dupdate();
        box_at = now;
        int wait = n == 1 ? 20 : RUN_FULL_MS;
        if(i == 1) {
            int late = run_act == A_COIN || run_act == A_DICE ? 0 : 10;
            if(late) PS_WAIT(late);
            busy_phase++; busy_at = cg_ms();
            busy_icon();
            dupdate();
            if(n > 1) wait -= late;
        }
        PS_WAIT(wait);
    }
    else {
        draw_count(i);
        busy_icon();
        /* (the box alone: on the calculator at most every 20 ms) */
        if(i == n || (int)(now - box_at) >= 20 || PS_WATCH()) { dupdate(); box_at = now; }
        PS_WAIT(RUN_BOX_MS);
    }
    PS_AT(i);
}

static bool ask_clear(void (*behind)(void))
{
    static char const *const it[2] = { "OK", "Cancel" };
    static char const l1[] = "Simulation data is cleared";
    int sel = 0;
    bool first = true;
    key_wait_release();
    while(1) {
        popup_under(behind, &first);
        popup_ask_framed = true;           /* (measured: the whole frame) */
        char const *t = lang_after("Simulation data is cleared.", 0);
        if(t) {                 /* V200LANG: the OS's three lines, a full stop in them */
            char const *t2 = lang_after("Simulation data is cleared.", 1), *t3 = lang_after("Simulation data is cleared.", 2);
            char all[160];
            snprintf(all, sizeof all, LANG_RAW("") "%s\n" LANG_RAW("") "%s\n" LANG_RAW("") "%s", t, t2, t3);
            popup_ask_draw(all, it, 2, sel);
        }
        else popup_ask_draw("Simulation data is cleared\nContinue?", it, 2, sel);
        popup_ask_framed = false;
        if(!t) os_text(OS_X + 43 + os_text_width(OSF_MENU, l1) + CLEAR_DOT_DX, OS_Y + popup_ask_title_y + 4, OSF_MENU,
                OS_BLACK, ".");
        dupdate();
        int k = key_wait();
        if(k == K_UP || k == K_DOWN) sel ^= 1;
        if(k == K_OK || k == K_EXE) break;
        if(k == K_1) { sel = 0; break; }
        if(k == K_2) { sel = 1; break; }
        if(k == K_BACK || k == K_AC) { sel = -1; break; }
        if(k == K_HOME) { go_home = true; sel = -1; break; }
    }
    key_wait_release();
    return sel == 0;
}

//--- Store in List Memory ------------------------------------------------------------------------

/* Its lines (measured): the activity's lists, each "List n" (1, 2, 3... at first), then Execute;
   Card Draw has two lines of what the numbers mean first. The lists' SUB names are the OS's. */
#define ST_MAX 8
static int st_n, st_list[ST_MAX], st_row, st_top;
static char st_label[ST_MAX][16], st_sub[ST_MAX][8];
static int st_info(void) { return run_act == A_CARD ? 2 : 0; }

static void st_add(char const *label, char const *sub)
{
    if(st_n >= ST_MAX) return;
    snprintf(st_label[st_n], sizeof st_label[0], "%s", label);
    snprintf(st_sub[st_n], sizeof st_sub[0], "%s", sub);
    st_list[st_n] = st_n;
    st_n++;
}

static void st_build(void)
{
    char l[16], s[8];
    st_n = 0;
    st_row = st_top = 0;
    static char const *const first[A_N][2] = { { "Tosses", "Tosses" }, { "Rolls", "Rolls" }, { "Spins", "Spins" },
        { "Grabs", "Grabs" }, { "Draws", "Draws" }, { "Tries", "Tries" } };
    st_add(first[run_act][0], first[run_act][1]);
    switch(run_act) {
    case A_COIN:
        for(int i = 0; i < run_su.coins; i++) { snprintf(l, sizeof l, "Coin %d", i + 1); st_add(l, l); }
        if(run_su.coins == 1) st_add("Cumul Heads", "CumH");
        else st_add("Total Heads", "TotH");
        break;
    case A_DICE:
        for(int i = 0; i < run_su.dice; i++) { snprintf(l, sizeof l, "Die %d", i + 1); st_add(l, l); }
        st_add("Sum", "Sum");
        break;
    case A_SPIN: st_add("Section", "Sect"); break;
    case A_MARBLE:
        for(int i = 0; i < run_su.types; i++) {
            snprintf(l, sizeof l, "Marble %c", 'A' + i);
            snprintf(s, sizeof s, "Mrb %c", 'A' + i);
            st_add(l, s);
        }
        break;
    case A_CARD: st_add("Value", "Value"); st_add("Suit", "Suit"); break;
    case A_RANDOM:
        for(int i = 0; i < run_su.nums; i++) {
            snprintf(l, sizeof l, "Result %d", i + 1);
            snprintf(s, sizeof s, "Rslt %d", i + 1);
            st_add(l, s);
        }
        break;
    }
}

/* the value list j holds for trial i */
static double st_value(int j, int i)
{
    uint8_t const *t = res + per * i;
    if(j == 0) return i + 1;
    switch(run_act) {
    case A_COIN: {
        if(j <= run_su.coins) return t[j - 1];
        int h = 0;
        if(run_su.coins == 1) for(int k = 0; k <= i; k++) h += res[per * k];
        else for(int c = 0; c < run_su.coins; c++) h += t[c];
        return h;
    }
    case A_DICE: {
        if(j <= run_su.dice) return t[j - 1];
        int s = 0;
        for(int c = 0; c < run_su.dice; c++) s += t[c];
        return s;
    }
    case A_SPIN: return t[0];
    case A_MARBLE: return t[0] == j - 1;
    case A_CARD: return j == 1 ? card_r(t[0]) + 1 : card_s(t[0]) + 1;
    case A_RANDOM: return t[j - 1];
    }
    return 0;
}

static void draw_store(void)
{
    int info = st_info(), lines = info + st_n + 1, vis = 6 - info, n = st_n + 1;
    if(st_row < st_top) st_top = st_row;
    if(st_row > st_top + vis - 1) st_top = st_row - vis + 1;
    blank();
    status(NULL);
    put(0, 24, OSF_MATH, BLUE, "Store in List Memory");
    if(info) {
        static uint32_t const *const g[4] = { m_heart, m_club, m_spade, m_diam };
        static uint8_t const h[4] = { 17, 18, 17, 19 }, w[4] = { 16, 16, 16, 15 }, dx[4] = { 1, 1, 1, 2 }, dy[4] = { 2, 2, 3, 1 };
        put(0, 48, OSF_MATH, OS_BLACK, "A=1,J=11,Q=12,K=13");
        put(0, 72, OSF_MATH, OS_BLACK, " =1, =2 , =3 , =4");
        for(int s = 0; s < 4; s++) {
            int x = 18 * (s == 0 ? 0 : s == 1 ? 4 : s == 2 ? 9 : 14);
            bits(x + dx[s], 72 + dy[s], g[s], h[s], w[s], s == 0 || s == 3 ? RED : OS_BLACK);
        }
    }
    for(int slot = 0; slot < vis && st_top + slot < n; slot++) {
        int i = st_top + slot, y = 48 + 24 * (info + slot);
        bool sel = i == st_row;
        if(i == st_n) { part(at_right(288), y, &img_dist_execute, 0, sel ? 24 : 0, 92, 24); continue; }
        if(sel) bar(0, y, list_end(lines > 6), y + 23, OS_BLACK);     /* V101FIX */
        char line[40];
        snprintf(line, sizeof line, "%-13s:List%d", st_label[i], st_list[i] + 1);
        put(0, y, OSF_MATH, sel ? OS_WHITE : OS_BLACK, line);
        if(sel) bits(at_right(366), y + 7, chevron, 10, 6, OS_WHITE);
    }
    if(n > vis) {
        /* (the scroll bar beside the lines under the card's two) */
        int track = 24 * vis, y0 = 48 + 24 * info + track * st_top / n, y1 = 48 + 24 * info + track * (st_top + vis) / n - 1;
        for(int y = y0; y <= y1; y++) px(LIST_SB_X, y, OS_BLACK);
        for(int y = y0 + 1; y < y1; y++) { px(LIST_SB_X - 1, y, OS_BLACK); px(LIST_SB_X + 1, y, OS_BLACK); }
    }
    tabs(2);
}

/* the lists, each with its SUB name; then the Result again */
/* a list holds 999: past that, the last 999 trials (measured: after 1998, List 1 is 1000-1998) */
static void st_execute(void)
{
    int from = ntrial > VARS_LIST_MAX ? ntrial - VARS_LIST_MAX : 0, n = ntrial - from;
    double *v = malloc(sizeof(double) * (n ? n : 1));
    if(!v) return;
    for(int j = 0; j < st_n; j++) {
        for(int i = 0; i < n; i++) v[i] = st_value(j, from + i);
        vars_list_store(st_list[j], v, n);
        vars_set_list_sub(st_list[j], st_sub[j]);
    }
    free(v);
}

static void store_screen(void)
{
    st_build();
    while(!go_home) {
        draw_store();
        dupdate();
        int k = key_wait();
        int n = st_n + 1;
        if(k == K_HOME) { go_home = true; return; }
        if(k == K_UP) st_row = list_step(k, st_row, n);
        else if(k == K_DOWN) st_row = list_step(k, st_row, n);
        else if(k == K_BACK || k == K_PREVTAB) return;
        else if(k == K_OK || k == K_EXE) {
            if(st_row == st_n) { st_execute(); return; }
            int32_t l = st_list[st_row] + 1;
            panel_behind = draw_store;
            np_label = "List[1~26]:";
            np_empty = true;
            if(number_panel("Select List No.", 1, 26, 2, &l, -1)) st_list[st_row] = l - 1;
            np_label = NULL;
            np_empty = false;
        }
        else if(k == K_SETTINGS) settings(draw_store);
    }
}

//--- Bias -----------------------------------------------------------------------------------------

/* Measured: the outcomes' weights (marbles: how many of each) and their probabilities in the maths
   font, five lines from row 48 under a blue header; the lit cell's value at the bottom right, or what
   is being typed at the bottom left. UP/DOWN in a column, LEFT/RIGHT along the cells, both wrapping.
   A digit types; EXE takes it (weights 0-999, not all 0; a probability 0-1: the others then take
   what is left, each up to its old share in order, the last the rest, as whole thousandths over
   their common factor); BACK drops it. With nothing typed, OK, EXE and BACK go back to Setup. */
static int bi_row, bi_col, bi_top;
static char bi_buf[12];
static int bi_len = -1, bi_cur;          /* -1: nothing typed */

static int bias_n(void)
{
    setup_t const *s = &su[act];
    return act == A_COIN ? 2 : act == A_DICE ? s->sides : act == A_SPIN ? s->sections : s->types;
}
static uint32_t bias_total(void)
{
    uint32_t t = 0;
    for(int i = 0; i < bias_n(); i++) t += su[act].w[i];
    return t;
}

static void draw_bias(void)
{
    setup_t *s = &su[act];
    int n = bias_n(), cols = act == A_MARBLE ? 1 : 2;
    if(bi_row < bi_top) bi_top = bi_row;
    if(bi_row > bi_top + 4) bi_top = bi_row - 4;
    blank();
    status(NULL);
    if(act != A_MARBLE) {       /* V200LANG: a column each */
        put(0, 24, OSF_MATH, BLUE, act == A_SPIN ? "Section" : "Side");
        put(144, 24, OSF_MATH, BLUE, LANG_ID(3663, "Weight"));
        put(270, 24, OSF_MATH, BLUE, LANG_ID(3664, "Prob"));
    }
    else put(0, 24, OSF_MATH, BLUE, "Marbles");
    uint32_t tot = bias_total();
    char t[24], v[24];
    for(int slot = 0; slot < 5 && bi_top + slot < n; slot++) {
        int i = bi_top + slot, y = 48 + 24 * slot;
        if(act == A_COIN) snprintf(t, sizeof t, "%s", i ? "Heads" : "Tails");
        else if(act == A_MARBLE) snprintf(t, sizeof t, "Marble %c", 'A' + i);
        else snprintf(t, sizeof t, "%2d", i + 1);
        put(0, y, OSF_MATH, OS_BLACK, t);
        snprintf(v, sizeof v, "%d", s->w[i]);
        bool lw = i == bi_row && bi_col == 0, lp = i == bi_row && bi_col == 1;
        if(lw) bar(162, y, 215, y + 23, OS_BLACK);
        put(216 - 18 * (int)strlen(v), y, OSF_MATH, lw ? OS_WHITE : OS_BLACK, v);
        if(cols == 2) {
            prob_text(s->w[i], tot, v, sizeof v);
            if(lp) bar(252, y, 359, y + 23, OS_BLACK);
            put(360 - 18 * (int)strlen(v), y, OSF_MATH, lp ? OS_WHITE : OS_BLACK, v);
        }
    }
    if(n > 5) {
        int y0 = 48 + 120 * bi_top / n, y1 = 48 + 120 * (bi_top + 5) / n - 1;
        for(int y = y0; y <= y1; y++) px(LIST_SB_X, y, OS_BLACK);
        for(int y = y0 + 1; y < y1; y++) { px(LIST_SB_X - 1, y, OS_BLACK); px(LIST_SB_X + 1, y, OS_BLACK); }
    }
    if(bi_len >= 0) {
        bi_buf[bi_len] = 0;
        put(0, 168, OSF_MATH, OS_BLACK, bi_buf);
        bar(18 * bi_cur, 168, 18 * bi_cur + 2, 189, OS_BLACK);       /* the cursor */
    }
    else {
        if(bi_col == 0) snprintf(v, sizeof v, "%d", s->w[bi_row]);
        else prob_text(s->w[bi_row], tot, v, sizeof v);
        put(378 - 18 * (int)strlen(v), 168, OSF_MATH, OS_BLACK, v);
    }
    tabs(1);
}

/* Casio's probability edit (measured on coins and dice, see above) */
static bool bias_prob(int i, double p)
{
    setup_t *s = &su[act];
    int n = bias_n();
    double tot = bias_total(), left = 1 - p, q[24];
    int last = i == n - 1 ? n - 2 : n - 1;
    for(int j = 0; j < n; j++) {
        if(j == i) { q[j] = p; continue; }
        double old = s->w[j] / tot;
        q[j] = j == last ? left : old < left ? old : left;
        left -= q[j];
        if(left < 0) left = 0;
    }
    uint32_t w[24], g = 0;
    for(int j = 0; j < n; j++) {
        w[j] = (uint32_t)(q[j] * 1000 + 1e-7);
        uint32_t a = g, b = w[j];
        while(b) { uint32_t r = a % b; a = b; b = r; }
        g = a;
    }
    if(!g) return false;
    for(int j = 0; j < n; j++) s->w[j] = (uint16_t)(w[j] / g);
    return true;
}

/* EXE on what was typed: 0 taken, 1 out of range (still typed), 2 every weight 0 (dropped: measured) */
static int bias_take(void)
{
    setup_t *s = &su[act];
    bi_buf[bi_len] = 0;
    char *end;
    double x = strtod(bi_buf, &end);
    if(end == bi_buf || *end) return 1;
    if(bi_col == 0) {
        if(x != (int)x || x < 0 || x > 999) return 1;
        uint16_t old = s->w[bi_row];
        s->w[bi_row] = (uint16_t)x;
        if(!bias_total()) { s->w[bi_row] = old; return 2; }
        return 0;
    }
    if(x < 0 || x > 1) return 1;
    return bias_prob(bi_row, x) ? 0 : 2;
}

static void bias_screen(void)
{
    bi_row = bi_col = bi_top = 0;
    bi_len = -1;
    int cols = act == A_MARBLE ? 1 : 2;
    while(!go_home) {
        int n = bias_n();
        draw_bias();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) { go_home = true; return; }
        int d = digit_of(k);
        bool dot = k == K_DOT && bi_col == 1;
        if(bi_len >= 0) {
            int max = bi_col == 0 ? 3 : 8;
            if((d >= 0 || dot) && bi_len < max) {
                memmove(bi_buf + bi_cur + 1, bi_buf + bi_cur, bi_len - bi_cur);
                bi_buf[bi_cur++] = dot ? '.' : '0' + d;
                bi_len++;
            }
            else if(k == K_DEL && bi_cur > 0) {
                memmove(bi_buf + bi_cur - 1, bi_buf + bi_cur, bi_len - bi_cur);
                bi_cur--; bi_len--;
            }
            else if(k == K_AC) bi_len = bi_cur = 0;
            else if(k == K_LEFT && bi_cur > 0) bi_cur--;
            else if(k == K_RIGHT && bi_cur < bi_len) bi_cur++;
            else if(k == K_BACK) bi_len = -1;
            else if(k == K_EXE || k == K_OK) {
                int r = bias_take();
                if(r != 1) bi_len = -1;
                if(r) popup_message("Out of Domain", NULL, draw_bias);
            }
            continue;
        }
        if(d >= 0 || dot) { bi_buf[0] = dot ? '.' : '0' + d; bi_len = bi_cur = 1; }
        else if(k == K_UP) bi_row = list_step(k, bi_row, n);
        else if(k == K_DOWN) bi_row = list_step(k, bi_row, n);
        else if(k == K_RIGHT || k == K_LEFT) {
            int c = bi_row * cols + bi_col + (k == K_RIGHT ? 1 : -1);
            c = (c + n * cols) % (n * cols);
            bi_row = c / cols; bi_col = c % cols;
        }
        else if(k == K_OK || k == K_EXE || k == K_BACK || k == K_PREVTAB) return;
        else if(k == K_TOOLS) {
            static char const *const it[2] = { "Edit", "Initialize" };
            int r = menu("Tools", it, 2, 0, draw_bias);
            if(r == 0) {
                /* the lit value to edit, the cursor before it (measured) */
                char v[16];
                if(bi_col == 0) snprintf(v, sizeof v, "%d", su[act].w[bi_row]);
                else prob_text(su[act].w[bi_row], bias_total(), v, sizeof v);
                bi_len = (int)strlen(v) < 8 ? (int)strlen(v) : 8;
                memcpy(bi_buf, v, bi_len);
                bi_cur = 0;
            }
            else if(r == 1) for(int i = 0; i < NW; i++) su[act].w[i] = act == A_MARBLE ? 10 : 1;
        }
        else if(k == K_SETTINGS) settings(draw_bias);
    }
}

//--- TOOLS ------------------------------------------------------------------------------------------

/* Tools and its submenus, as Memory's (the line under the title; chevron rows by mask) */
static int menu(char const *title, char const *const *items, int n, unsigned chev, void (*behind)(void))
{
    popitem_t it[6];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ items[i], NULL, (chev >> i) & 1 ? POP_CHEVRON : 0 };
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    int r = popup_list(title, it, n, 0, behind);
    popup_whole_frame = whole;
    if(r < 0 && popup_exit_key == K_HOME) go_home = true;
    return r;
}

static void setup_tools(void)
{
    static char const *const it2[2] = { "Bias", "Initialize" };
    static char const *const it1[1] = { "Initialize" };
    bool bias = act <= A_MARBLE;
    int r = menu("Tools", bias ? it2 : it1, bias ? 2 : 1, 0, draw_setup);
    if(r < 0) return;
    if(!bias) r++;
    if(r == 0) bias_screen();
    else if(r == 1) { su_init(act); row[act] = rtop[act] = 0; if(run_act == act) clear_results(); }
}

static void delete_results(void)
{
    if(ask_clear(draw_result)) { clear_results(); tab = 1; }       /* (V110AUDITMATHS: the row it had: measured) */
}

static void more_trials(int first)
{
    int32_t v = 1;
    panel_behind = draw_result;
    if(number_panel("Number of Trials", 1, 999, 3, &v, first)) simulate((int)v, true);
}

static void result_tools(void)
{
    /* (measured: Graph + Table: Increase trials, then Results Display where there is a chart; Table and
       Graph: Results Display, Store, Delete, and Graph Trace) */
    char const *it[5];
    int id[5], n = 0;
    enum { T_MORE, T_DISPLAY, T_STORE, T_DELETE, T_TRACE };
    if(view == 0) { it[n] = "Increase trials (n)"; id[n++] = T_MORE; }
    if(run_act <= A_MARBLE) { it[n] = "Results Display"; id[n++] = T_DISPLAY; }
    it[n] = "Store"; id[n++] = T_STORE;
    it[n] = "Delete"; id[n++] = T_DELETE;
    if(view == 2) { it[n] = "Trace"; id[n++] = T_TRACE; }
    unsigned chev = 0;
    for(int i = 0; i < n; i++) if(id[i] == T_DISPLAY) chev |= 1u << i;
    int r = menu("Tools", it, n, chev, draw_result);
    if(r < 0) return;
    switch(id[r]) {
    case T_MORE: more_trials(-1); break;
    case T_DISPLAY: {
        /* the other two of Graph + Table, Table, Graph */
        static char const *const names[3] = { "Graph + Table", "Table", "Graph" };
        char const *sub[2];
        int to[2], m = 0;
        for(int v = 0; v < 3; v++) if(v != view) { sub[m] = names[v]; to[m++] = v; }
        int s = menu("Tools > Results Display", sub, 2, 0, draw_result);
        if(s >= 0) { view = to[s]; cleft = 0; }
        break;
    }
    case T_STORE: store_screen(); break;
    case T_DELETE: delete_results(); break;
    case T_TRACE: trace = cleft; break;
    }
}

//--- The tabs' key loops ----------------------------------------------------------------------------

static void settings(void (*behind)(void))
{
    int n;
    uint8_t const *items = settings_items(SA_PROBSIM, &n);
    settings_run(items, n, behind);
}

static void list_tab(void)
{
    while(!go_home && tab == 0) {
        draw_list();
        dupdate();
        int k = tab_key(), num = menu_num_key(k, A_N);
        if(num >= 0) { act = num; k = K_EXE; }
        if(k == K_HOME || (k == K_BACK && os_from_search)) { go_home = true; return; }     /* V110SEARCH: opened from HOME's search: BACK here is the results again */
        if(k == K_UP) act = list_step(k, act, A_N);
        else if(k == K_DOWN) act = list_step(k, act, A_N);
        else if(k == K_OK || k == K_EXE || k == K_NEXTTAB) { tab = 1; row[act] = rtop[act] = 0; }
        else if(k == K_SETTINGS) settings(draw_list);
    }
}

static void execute(void)
{
    clear_results();
    simulate(su[act].trials, false);
    tab = 2;
}

static void setup_tab(void)
{
    while(!go_home && tab == 1) {
        draw_setup();
        dupdate();
        int k = tab_key();
        int n = nfields(act), f = act_fields[act][row[act]];
        if(k == K_HOME) { go_home = true; return; }
        if(k == K_UP) row[act] = list_step(k, row[act], n);
        else if(k == K_DOWN) row[act] = list_step(k, row[act], n);
        else if(k == K_BACK || k == K_PREVTAB) tab = 0;
        else if(k == K_NEXTTAB) { if(!results_there()) execute(); else tab = 2; }
        else if(k == K_OK || k == K_EXE) { if(f == F_EXEC) execute(); else edit_field(f, -1); }
        else if(k == K_RIGHT && f != F_EXEC) edit_field(f, -1);         /* V110AUDITMATHS (measured) */
        else if(digit_of(k) >= 0 && f != F_EXEC) edit_field(f, digit_of(k));
        else if(k == K_TOOLS) setup_tools();
        else if(k == K_SETTINGS) settings(draw_setup);
    }
}

/* V110DAILY: the results for SHIFT 0's Clipboard: each outcome's relative frequency (Prob, as Trace
   shows it), named as the outcome; with Trace on, the traced one alone */
static bool ps_clip_row(int i, popitem_t *it, expr_t *out)
{
    static char (*name)[12], (*val)[12];        /* (the heap: static RAM is short in the giac build) */
    int n = outcomes(&run_su, run_act), cnt[64];
    if(n <= 0 || n > 64 || i >= n || !ntrial) return false;
    if(!name) { name = malloc(64 * sizeof *name); val = malloc(64 * sizeof *val); }
    if(!name || !val) return false;
    counts(cnt, n);
    switch(run_act) {
    case A_COIN:
        if(run_su.coins == 1) snprintf(name[i], sizeof name[i], "%s", i ? "Heads" : "Tails");
        else snprintf(name[i], sizeof name[i], "%d Heads", i);
        break;
    case A_DICE: snprintf(name[i], sizeof name[i], "Sum %d", i + run_su.dice); break;
    case A_SPIN: snprintf(name[i], sizeof name[i], "Sector %d", i + 1); break;
    case A_MARBLE: snprintf(name[i], sizeof name[i], "Type %c", 'A' + i); break;
    default: return false;
    }
    prob_text(cnt[i], ntrial, val[i], sizeof val[i]);
    it->label = name[i];
    it->value = val[i];
    it->flags = 0;
    if(out) ev_show(ev_real((double)cnt[i] / ntrial), 2, out);
    return true;
}
static void ps_offer(void)
{
    if(!results_there() || run_act > A_MARBLE || view == 1) return;
    int n = outcomes(&run_su, run_act), cnt[64];
    if(trace >= 0 && n > 0 && n <= 64 && trace < n && ntrial) { counts(cnt, n); clip_offer_num((double)cnt[trace] / ntrial); }
    else clip_offer_rows(n, cleft, ps_clip_row);
}

static void result_tab(void)
{
    while(!go_home && tab == 2) {
        draw_result();
        dupdate();
        if(os_extras) ps_offer();      /* V110DAILY */
        int k = tab_key();
        if(k == K_HOME) { go_home = true; return; }
        if(!results_there()) {
            if(k == K_BACK || k == K_PREVTAB) tab = 1;
            continue;
        }
        if(trace >= 0) {
            /* Trace: LEFT/RIGHT along the bars, BACK ends it */
            int n = outcomes(&run_su, run_act);
            if(k == K_LEFT && trace > 0) trace--;
            else if(k == K_RIGHT && trace < n - 1) trace++;
            else if(k == K_BACK || k == K_AC) trace = -1;
            continue;
        }
        if((k == K_OK || k == K_EXE) && view == 0) simulate(run_su.trials, true);
        else if(view == 0 && digit_of(k) >= 0) more_trials(digit_of(k));        /* V110AUDITMATHS: that many more (measured) */
        else if(k == K_UP && view != 2) { if(ttop > 0) ttop--; }
        else if(k == K_DOWN && view != 2) { if(ttop + 5 < ntrial) ttop++; }
        else if(k == K_LEFT && view != 1) { if(cleft > 0) cleft--; }
        else if(k == K_RIGHT && view != 1) cleft++;
        else if(k == K_BACK || k == K_PREVTAB) delete_results();
        else if(k == K_TOOLS) result_tools();
        else if(k == K_SETTINGS) settings(draw_result);
    }
}

//--- Saved state (CG100P.VAR): the setups, the generator, the results, where you were ----------------

#define PS_STATE 1
static void pack_su(vpack_t *w, setup_t const *s)
{
    vp_u16(w, s->trials);
    uint8_t const b[14] = { s->coins, s->dice, s->sides, s->sections, s->types, s->repl, s->decks, s->decksize,
        s->nums, s->start, s->end, s->repeat, s->refresh, 0 };
    vp_bytes(w, b, sizeof b);
    vp_i32(w, s->seed);
    for(int i = 0; i < NW; i++) vp_u16(w, s->w[i]);
}

static void unpack_su(vread_t *r, setup_t *s)
{
    s->trials = (int16_t)vr_u16(r);
    uint8_t b[14] = { 0 };
    vr_bytes(r, b, sizeof b);
    s->coins = b[0]; s->dice = b[1]; s->sides = b[2]; s->sections = b[3]; s->types = b[4]; s->repl = b[5];
    s->decks = b[6]; s->decksize = b[7]; s->nums = b[8]; s->start = b[9]; s->end = b[10]; s->repeat = b[11];
    s->refresh = b[12];
    s->seed = vr_i32(r);
    for(int i = 0; i < NW; i++) s->w[i] = (uint16_t)vr_u16(r);
}

/* a setup the screens can show (a damaged record is dropped whole) */
static bool su_good(setup_t const *s)
{
    int t = 0;
    for(int i = 0; i < NW; i++) t += s->w[i] <= 999;
    return s->trials >= 1 && s->trials <= 999 && s->coins >= 1 && s->coins <= 3 && s->dice >= 1 && s->dice <= 3
        && s->sides >= 4 && s->sides <= 20 && s->sections >= 2 && s->sections <= 8 && s->types >= 2 && s->types <= 5
        && s->repl <= 1 && s->decks >= 1 && s->decks <= 3 && (s->decksize == 32 || s->decksize == 52)
        && s->nums >= 1 && s->nums <= 6 && s->start <= s->end && s->end <= 99 && s->repeat <= 1 && s->refresh < 4
        && s->seed >= 1 && s->seed <= 99999 && t == NW;
}

static void ps_pack(void)
{
    vpack_t w;
    vp_begin(&w, PS_STATE);
    vp_u8(&w, tab); vp_u8(&w, act); vp_u8(&w, ltop);
    for(int a = 0; a < A_N; a++) { vp_u8(&w, row[a]); vp_u8(&w, rtop[a]); pack_su(&w, &su[a]); }
    uint8_t g[PS_RNG_BYTES];
    ps_rng_get(g);
    vp_bytes(&w, g, sizeof g);
    bool there = run_act >= 0 && res;
    vp_u8(&w, there ? run_act + 1 : 0);
    if(there) {
        pack_su(&w, &run_su);
        vp_u16(&w, ntrial); vp_u8(&w, per); vp_u16(&w, ttop); vp_u8(&w, view);
        vp_bytes(&w, res, ntrial * per);
        for(int i = 0; i < NW; i++) vp_u16(&w, left_n[i]);
        vp_u16(&w, deck ? deck_n : 0);
        if(deck && deck_n) vp_bytes(&w, deck, deck_n);
    }
    vp_end(&w, VA_APP_PROBSIM);
}

static void ps_unpack(void)
{
    vread_t r;
    if(!vr_begin(&r, VA_APP_PROBSIM, PS_STATE)) return;
    int t = vr_u8(&r), a = vr_u8(&r), lt = vr_u8(&r);
    static setup_t s[A_N];
    int rw[A_N], rt[A_N];
    bool ok = t <= 2 && a < A_N && lt <= A_N - 3;
    for(int i = 0; i < A_N; i++) {
        rw[i] = vr_u8(&r); rt[i] = vr_u8(&r);
        unpack_su(&r, &s[i]);
        ok = ok && su_good(&s[i]) && rw[i] < nfields(i) && rt[i] < nfields(i);
    }
    uint8_t g[PS_RNG_BYTES];
    ok = ok && vr_bytes(&r, g, sizeof g);
    int ra = vr_u8(&r) - 1, nt = 0, pr = 0, tt = 0, vw = 0, dn = 0;
    setup_t rs;
    uint8_t *rb = NULL, *db = NULL;
    uint16_t ln[NW];
    if(ok && ra >= 0) {
        unpack_su(&r, &rs);
        nt = vr_u16(&r); pr = vr_u8(&r); tt = vr_u16(&r); vw = vr_u8(&r);
        ok = ra < A_N && su_good(&rs) && pr == per_trial(&rs, ra) && nt <= MAXT && tt <= nt && vw <= 2;
        rb = ok ? malloc((size_t)(nt > 0 ? nt : 1) * pr) : NULL;
        ok = rb && vr_bytes(&r, rb, nt * pr);
        for(int i = 0; i < NW; i++) ln[i] = (uint16_t)vr_u16(&r);
        dn = vr_u16(&r);
        ok = ok && dn <= rs.decksize * rs.decks;
        db = ok ? malloc(rs.decksize * rs.decks) : NULL;
        ok = ok && db && (!dn || vr_bytes(&r, db, dn));
    }
    if(!ok || ra >= A_N || !vr_done(&r) || (t == 2 && ra < 0)) { free(rb); free(db); return; }
    memcpy(su, s, sizeof su);
    memcpy(row, rw, sizeof row); memcpy(rtop, rt, sizeof rtop);
    tab = t; act = a; ltop = lt;
    ps_rng_set(g);
    if(ra >= 0) {
        clear_results();
        run_act = ra; run_su = rs; per = pr; ntrial = nt; ttop = tt; view = vw; res = rb; rcap = nt > 0 ? nt : 1;
        memcpy(left_n, ln, sizeof left_n);
        deck = db; deck_n = dn;
    }
}

static bool inited;

os_next_t probsim_main(void)
{
    key_wait_release();
    if(!inited) { for(int a = 0; a < A_N; a++) su_init(a); inited = true; ps_unpack(); }
    vars_app_hook(ps_pack);
    go_home = false;
    while(!go_home) {
        if(tab == 0) list_tab();
        else if(tab == 1) setup_tab();
        else result_tab();
    }
    return GO_HOME;
}
