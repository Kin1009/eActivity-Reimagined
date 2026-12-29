/* CG100+ (V110DYNA): Dyna Graph (HOME badge A): graphs with a letter in them, drawn for one value of it after
   another. The Function tab is Graph&Table's (gt_func.c, gt_dyna); this file is the Setup tab, its Tools, the
   moving graph and the app's record. The tab bar, buttons and value rows are Conic Graphs' (conic.c).

   Measured on OS 02.20 (scrape "Dyna Graph/", 90 frames; emulator):
   - Setup: the formula in blue ("Too Many Functions" for two or more), "Variable    :A", then the other letters
     (A-Z but T, X, Y: the shared Alpha memories) and Execute, five rows in view under the Variable row;
     OK on Variable: a list of the letters; EXE on a value edits it with the cursor before it.
   - TOOLS: Range (Start, End, Step: 1, 5, 1), Speed (Stop&Go, Slow, Normal, Fast), View Window.
   - Execute shows the View Window, then over it "Invalid Setting" (a Step that never gets to End), "Memory ERROR"
     (too many steps) or "One Moment Please" while the graphs are worked out.
   - The graph has no tab bar: the formula with the moving letter in red, "A=1" in red at the bottom left. It
     goes from Start to End and back, both ends shown twice, ten times (Looping: until AC), a frame every
     560, 1070 or 1565 ms, then back to Setup. Only AC stops it. Stop&Go: LEFT and RIGHT, round the ends.
     Locus: every step's curve thin in the Plot/Line Color under the one shown. A row's Line Style is not used.
   - The moving letter is left at the last value shown (A in Calculate).
   CG100+'s extras: BACK and HOME leave a moving graph too, and it may have more steps (each frame is drawn as it
   comes, none is kept in memory). */
#include "apps.h"
#include "conic.h"
#include "gt.h"
#include "settings.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"
#include "vars.h"
#include "catalog.h"
#include "fn_fnmem.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLUE 0x001f
#define RED 0xf800
#define ROWS 5                          /* the rows in view under the Variable row */
#define OS_STEPS 63                     /* the OS's most steps */
#define MAX_STEPS 999

static int var;                         /* the letter that moves, 0-25 */
static double range[3] = { 1, 5, 1 };   /* Start, End, Step */
static int speed = 2;                   /* Stop&Go, Slow, Normal, Fast */
static int sel, top;                    /* Setup's lit row: 0 Variable, 1.. the letters, then Execute */
static bool typing;
static uint8_t let[26];                 /* the letters in the functions on, the moving one first */
static int nlet;

bool eq_types_something(int k);         /* equation.c: a key that types */
static void put(int x, int y, osfont_t f, uint16_t c, char const *s) { os_text(FR_X + x, FR_Y + y, f, c, s); }
static bool on(int i) { return gt_fn[i].on && !m2_empty(gt_fn[i].e); }
/* the one function on; -1: more */
static int only(void)
{
    int f = -1;
    for(int i = 0; i < gt_nfn; i++) if(on(i)) { if(f >= 0) return -1; f = i; }
    return f;
}
/* false: no function on has a letter */
static bool find_letters(void)
{
    uint32_t set = 0;
    for(int i = 0; i < gt_nfn; i++) if(on(i)) set |= gt_letter_set(i);
    set &= DYNA_LETTERS;
    if(!set) return false;
    if(!(set >> var & 1)) for(var = 0; !(set >> var & 1); var++) ;
    nlet = 0;
    for(int v = 0; v < 26; v++) if(set >> v & 1 && v != var) let[nlet++] = v;
    if(sel > nlet + 1) sel = 0;
    return true;
}

//--- Setup ----------------------------------------------------------------------------------

/* a function on one line, "y1=(A\xe2\x8c\x9f(x+1))+B" (measured: a power x^(3); CG100+'s extras as the graph's own label) */
static void formula(int f, char *t, int size)
{
    static char const *const nm[3] = { "\xE6\xF1", "\xE5\xB2", "f" };
    func_t const *g = &gt_fn[f];
    char a[96] = "", b[96] = "";
    void (*line)(expr_t const *, char *, int) = os_extras ? m2_to_label : m2_to_os;
    line(g->e, a, sizeof a);
    if(g->type == GT_PARAM && g->e2) line(g->e2, b, sizeof b);
    if(g->type == GT_EQ) snprintf(t, size, "Eq%d:%s", f + 1, a);
    else snprintf(t, size, g->type == GT_PARAM ? "%s%d=%s,%s" : "%s%d=%s", nm[g->type % 3], f + 1, a, b);
}
static int clen(char const *s) { uint8_t c = (uint8_t)*s; return (c == 0xE5 || c == 0xE6 || c == 0xE7 || c == 0x7F || c == 0xF7 || c == 0xF9 || c == 0xE9) && s[1] ? 2 : 1; }

/* (measured: no Norm1 and no list mark in it) */
void dyna_status(void)
{
    conic_status();
    drect(FR_X + 104, FR_Y + 1, FR_X + 167, FR_Y + 21, OS_BLACK);
}

static void bar(int y)
{
    int x1 = at_right(377);
    drect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 23, OS_BLACK);
    theme_sel_rect(FR_X, FR_Y + y, FR_X + x1, FR_Y + y + 23);
}

static void draw_setup(void)
{
    char t[210];
    os_clear();
    dyna_status();
    keypad_mod_icon(FR_X + 16, FR_Y);
    int f = only();
    if(f < 0) strcpy(t, "Too Many Functions");
    else {
        formula(f, t, sizeof t);
        int n = 0, k = 0;
        while(t[k] && n < 21) { k += clen(t + k); n++; }        /* (measured: cut at 21 characters) */
        t[k] = 0;
    }
    put(0, 24, OSF_MATH, BLUE, t);

    int row = typing ? -1 : sel;
    if(!row) {
        bar(48);
        static uint8_t const chev[10] = { 0xc0, 0xe0, 0x70, 0x38, 0x1c, 0x1c, 0x38, 0x70, 0xe0, 0xc0 };
        for(int r = 0; r < 10; r++) for(int i = 0; i < 6; i++) if(chev[r] >> (7 - i) & 1) dpixel(FR_X + at_right(366) + i, FR_Y + 55 + r, OS_WHITE);
    }
    snprintf(t, sizeof t, "Variable    :%c", m2_shown_letter('A' + var));
    put(0, 48, OSF_MATH, row ? OS_BLACK : OS_WHITE, t);

    int n = nlet + 1, at = sel - 1;
    if(at < 0) top = 0;
    if(at >= 0 && at < top) top = at;
    if(at > top + ROWS - 1) top = at - ROWS + 1;
    for(int i = top, y = 72; i < n && page_row(y, 24, 72, TO_TABS); i++, y += 24, page_row_end()) {
        bool lit = i + 1 == row;
        if(i == nlet) { conic_pill(at_right(290), y, 89, "Execute", lit); page_row_end(); break; }
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        if(lit) { bar(y); conic_mask(CM_PENCIL, at_right(362) - 362, y - 72, OS_WHITE); }
        snprintf(t, sizeof t, "%c=", m2_shown_letter('A' + let[i]));
        put(18, y, OSF_MATH, fg, t);
        if(typing && i == at) conic_edit_draw(54, y);
        else conic_value_draw(vars_alpha_d(let[i]), 54, y, fg);
    }
    if(n > ROWS) {
        int y0 = 72 + 119 * top / (n + 1), y1 = 71 + 119 * (top + ROWS + 1) / (n + 1);      /* (measured) */
        drect(FR_X + LIST_SB_X - 2, FR_Y + y0 + 1, FR_X + LIST_SB_X, FR_Y + y1 - 1, OS_BLACK);
        dpixel(FR_X + LIST_SB_X - 1, FR_Y + y0, OS_BLACK);
        dpixel(FR_X + LIST_SB_X - 1, FR_Y + y1, OS_BLACK);
    }
    conic_tabs2(2, NULL, NULL);
}

static void edit_value(int first)
{
    double v = vars_alpha_d(let[sel - 1]);
    typing = true;
    bool ok = conic_edit(&v, first, draw_setup);
    typing = false;
    if(!ok) return;
    vars_set_alpha_d(let[sel - 1], v);
    sel++;
}

static void pick_letter(void)
{
    char name[26][2];
    popitem_t it[26];
    int n = 0, who[26];
    for(int v = 0; v < 26; v++) {
        bool has = v == var;
        for(int i = 0; i < nlet; i++) has |= let[i] == v;
        if(!has) continue;
        name[n][0] = m2_shown_letter('A' + v); name[n][1] = 0;
        it[n] = (popitem_t){ name[n], NULL, POP_CHECK_ANY | (v == var ? POP_CHECK : 0) };
        who[n++] = v;
    }
    popup_title_left = true;
    int r = popup_list("Variable:", it, n, 0, draw_setup);
    popup_title_left = false;
    if(r < 0) { if(popup_exit_key == K_HOME) conic_go_home = true; return; }
    var = who[r];
    find_letters();
}

/* Tools > Range (measured: a value entered moves on to the next row) */
static void range_menu(void)
{
    static char const *const name[3] = { "Start", "End", "Step" };
    char v[3][24], label[8];
    popitem_t it[3];
    int r = 0;
    while(1) {
        for(int i = 0; i < 3; i++) { gt_value_text(range[i], v[i], sizeof v[i]); it[i] = (popitem_t){ name[i], v[i], POP_VALUE }; }
        gt_pill_set(-1, true);
        r = gt_form_run("Tools > Range", it, 3, r, draw_setup);
        if(r < 0) return;
        gt_form = (gt_form_t){ "Tools > Range", it, 3, popup_from, draw_setup };
        snprintf(label, sizeof label, "%s:", name[r]);
        if(gt_form_edit(label, &range[r]) && r < 2) r++;
    }
}

static void tools(void)
{
    static char const *const sp[4] = { "Stop&Go", "Slow", "Normal", "Fast" };
    int s = 0;
    while(1) {
        popitem_t const it[3] = { { "Range", NULL, POP_CHEVRON }, { "Speed", sp[speed], POP_CHEVRON }, { "View Window", NULL, 0 } };
        s = popup_list("Tools", it, 3, s, draw_setup);
        if(s < 0) { if(popup_exit_key == K_HOME) conic_go_home = true; return; }
        if(s == 0) range_menu();
        if(s == 1) {
            popitem_t o[4];
            for(int i = 0; i < 4; i++) o[i] = (popitem_t){ sp[i], NULL, POP_CHECK_ANY | (i == speed ? POP_CHECK : 0) };
            int c = popup_list("Tools > Speed", o, 4, 0, draw_setup);
            if(c >= 0) speed = c;
        }
        if(s == 2) { gt_view_window(draw_setup, false); return; }
    }
}

void dyna_settings(void (*behind)(void))
{
    int n;
    uint8_t const *items = settings_items(SA_DYNA, &n);
    settings_run(items, n, behind);
}

//--- the graph ------------------------------------------------------------------------------

static uint16_t *page;                  /* the window with its grid, axes and Locus: every frame starts from it */
#define PAGE (sizeof(uint16_t) * DWIDTH * DHEIGHT)
static char label[210];                 /* the formula, and which of its characters are the moving letter */
static uint8_t red[210];

static double value_at(int k) { return gt_clean(range[0] + k * range[2], fabs(range[2]) * 1000 + fabs(range[0])); }

static void make_label(void)
{
    label[0] = 0;
    memset(red, 0, sizeof red);
    int f = only();
    if(f < 0 || !gt_set.showeq) return;
    /* the same formula with another letter in its place shows where it is ("Abs(A" has one A that moves) */
    char other[210];
    formula(f, label, sizeof label);
    expr_t *e[2] = { gt_fn[f].e, gt_fn[f].e2 }, *c[2] = { NULL, NULL };
    for(int i = 0; i < 2; i++) if(e[i]) { c[i] = m2_copy(e[i], NULL, 0); if(c[i]) gt_letter_swap(c[i], 'A' + var, var == 25 ? 'Q' : 'Z'); }
    if(c[0]) gt_fn[f].e = c[0];
    if(c[1]) gt_fn[f].e2 = c[1];
    formula(f, other, sizeof other);
    gt_fn[f].e = e[0]; gt_fn[f].e2 = e[1];
    m2_free(c[0]);
    if(c[1]) m2_free(c[1]);
    if(strlen(other) == strlen(label)) for(int i = 0; label[i]; i++) red[i] = label[i] != other[i];
}

static void draw_label(void)
{
    put(1, 25, OSF_MENU, OS_WHITE, label);
    int x = 0;
    for(int i = 0; label[i]; ) {
        int n = clen(label + i);
        char t[3] = { label[i], n > 1 ? label[i + 1] : 0, 0 };
        put(x, 24, OSF_MENU, red[i] || (n > 1 && red[i + 1]) ? RED : BLUE, t);
        x += os_text_width(OSF_MENU, t);
        i += n;
    }
}

static void curves(double v, bool locus)
{
    gt_set_var(var, v);
    fnmem_forget();
    for(int i = 0; i < gt_nfn; i++)
        if(on(i)) gt_curve_now(i, locus ? gt_set.plot : -1, locus ? GT_THIN : GT_NORMAL);
}

static int turn;
/* false: AC while the curves were worked out (V200STOP): a short tap too */
static int frame_how;
static bool frame(int k)
{
    double v = value_at(k);
    memcpy(gint_vram, page, PAGE);
    work_begin();
    curves(v, false);
    if((frame_how = work_end())) return false;
    draw_label();
    if(gt_set.showeq) {
        char n[24], t[32];
        gt_value_text(v, n, sizeof n);
        snprintf(t, sizeof t, "%c=%s", m2_shown_letter('A' + var), n);
        gt_readout(4, at_bottom(198), RED, t);
    }
    if(!speed) gt_status_prompt("Use [\xe6\x90]/[\xe6\x91]keys.");
    return true;
}
static void busy(void) { busy_draw(turn++); }


static bool stop_key(int k) { return k == K_AC || (os_extras && (k == K_BACK || k == K_HOME)); }
/* until t (cg_ms), the busy icon turning; true: a key that stops the graph */
static bool wait_until(uint32_t t)
{
    while(1) {
        int left = (int)(t - cg_ms());
        if(left <= 0) return false;
        int k = key_wait_timeout(left > 200 ? 200 : left);
        if(stop_key(k)) { conic_go_home = k == K_HOME; return true; }
        if(k < 0 && (int)(t - cg_ms()) > 0) { busy(); cg_update_rect(FR_X + at_right(354), FR_Y, FR_X + at_right(383), FR_Y + 22); }     /* V200POWER: the icon alone */
    }
}

static void apply_settings(void)
{
    gt_set.grid = set_v[SI_GRID]; gt_set.axes = set_v[SI_AXES]; gt_set.label = set_v[SI_LABEL];
    gt_set.showeq = set_v[SI_SHOWEQ]; gt_set.plot = set_v[SI_PLOTCOL]; gt_set.plot_type = set_v[SI_DRAWTYPE];
}

static void (*under)(void);
static int steps, nfn;
/* Locus: every step's curve, under the grid and the axes (measured) */
static void draw_locus(void)
{
    uint32_t last = cg_ms();
    gt_nfn = nfn;
    for(int k = 0; k < steps && !gt_syntax_hit && !work_stop(); k++) {
        curves(value_at(k), true);
        if(cg_ms() - last < 250 || work_halted()) continue;
        memcpy(page, gint_vram, PAGE);
        under();
        popup_progress("One Moment Please", 1000 * (k + 1) / steps);
        work_icon_keep();
        dupdate();
        memcpy(gint_vram, page, PAGE);
        last = cg_ms();
    }
    gt_nfn = 0;
}

static void behind_error(void) { under(); popup_progress("One Moment Please", 0); }      /* (measured) */
static void play(void)
{
    static uint16_t const ms[4] = { 0, 1565, 1070, 560 };
    /* the page: the window alone, with Locus's curves */
    int n = steps;
    nfn = gt_nfn;
    gt_syntax_hit = false;
    gt_status_draw = dyna_status;
    if(set_v[SI_LOCUS]) gt_under_draw = draw_locus;
    gt_nfn = 0;
    work_begin();
    gt_draw_bare();
    gt_nfn = nfn;
    gt_under_draw = NULL;
    gt_status_draw = NULL;
    int how = work_end();
    if(how) { work_break(how, behind_error); return; }      /* (measured: over "One Moment Please", then Setup) */
    memcpy(page, gint_vram, PAGE);
    make_label();
    int k = 0, way = 1, trips = 0;
    uint32_t due = cg_ms();
    turn = 0;
    bool shown = false;
    while(1) {
        if(!frame(k)) {             /* (measured: "Break" before the first graph shows, only the way back once they play) */
            if(!shown) work_break(frame_how, behind_error);
            return;
        }
        shown = true;
        if(gt_syntax_hit) { popup_message("Syntax ERROR", NULL, behind_error); return; }
        if(!speed) {
            dupdate();
            int key = key_wait();
            if(key == K_HOME) conic_go_home = true;
            if(key == K_HOME || key == K_BACK || key == K_AC) return;
            if(key == K_RIGHT) k = (k + 1) % n;
            if(key == K_LEFT) k = (k + n - 1) % n;
            continue;
        }
        busy();
        dupdate();
        /* (a curve that takes longer than its turn to draw moves the next one on, not two at once) */
        due += ms[speed];
        if((int)(cg_ms() - due) > 0) due = cg_ms() + 1;
        if(wait_until(due)) return;
        k += way;
        if(k < 0 || k >= n) {
            k -= way;
            way = -way;
            if(++trips == 20 && !set_v[SI_LOOP]) return;
        }
    }
}

static void execute(void)
{
    gt_setup_t keep = gt_set;
    apply_settings();
    under = draw_setup;
    if(set_v[SI_VWIN]) {
        if(!gt_view_window(draw_setup, true)) { gt_set = keep; return; }
        under = gt_behind_form;
    }
    double st = range[2] ? (range[1] - range[0]) / range[2] : -1;
    if(!(st >= 0)) popup_message("Invalid Setting", NULL, under);
    else if(st + 1e-9 >= (os_extras ? MAX_STEPS : OS_STEPS) || !(page = malloc(PAGE))) popup_message("Memory ERROR", NULL, under);
    else {
        steps = (int)(st + 1e-9) + 1;
        play();
        vars_set_alpha_d(var, vars_alpha_d(var));       /* (measured: A keeps the last value shown) */
        fnmem_forget();
        free(page);
        page = NULL;
    }
    gt_set = keep;
}

//--- the app --------------------------------------------------------------------------------

static void setup_tab(void)
{
    if(!find_letters()) { gt_dyna_tab = 0; return; }
    while(!conic_go_home && gt_dyna_tab) {
        draw_setup();
        dupdate();
        int k = key_wait(), n = nlet + 2;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        bool value = sel > 0 && sel <= nlet;
        if(value && ((os_extras && field_popup_key(k)) || popup_value_key(k) > 0)) { edit_value(k); continue; }
        keypad_mod_clear();
        if(k == K_HOME) conic_go_home = true;
        else if(k == K_UP) sel = list_step(k, sel, n);
        else if(k == K_DOWN) sel = list_step(k, sel, n);
        else if(k == K_BACK || k == K_PREVTAB) gt_dyna_tab = 0;
        else if(k == K_NEXTTAB) execute();
        else if(k == K_RIGHT && !sel) pick_letter();       /* V110AUDITGRAPH (measured) */
        else if(k == K_RIGHT && value) edit_value(-1);
        else if(k == K_OK || k == K_EXE) {
            if(!sel) pick_letter();
            else if(value) edit_value(-1);
            else execute();
        }
        else if(k == K_TOOLS) tools();
        else if(k == K_SETTINGS) dyna_settings(draw_setup);
    }
}

#define DY_STATE 1
static void dyna_pack(void)
{
    vpack_t w;
    vp_begin(&w, DY_STATE);
    vp_u8(&w, gt_dyna_tab); vp_u8(&w, var); vp_u8(&w, speed);
    vp_bytes(&w, range, sizeof range);
    for(int i = 0; i < 4; i++) vp_u8(&w, gt_sel[1] >> (8 * i) & 255);
    vp_end(&w, VA_APP_DYNA);
}
static bool used;                       /* there is a record, or the app has been open */
void dyna_touch(void) { if(used) dyna_pack(); }
void dyna_load(void)
{
    static bool done;
    if(done) return;
    done = true;
    vread_t r;
    if(!vr_begin(&r, VA_APP_DYNA, DY_STATE)) return;
    int t = vr_u8(&r), v = vr_u8(&r), s = vr_u8(&r);
    double g[3];
    bool ok = t < 2 && v < 26 && s < 4 && vr_bytes(&r, g, sizeof g) && isfinite(g[0]) && isfinite(g[1]) && isfinite(g[2]);
    uint32_t m = 0;
    for(int i = 0; i < 4; i++) m |= (uint32_t)vr_u8(&r) << (8 * i);
    if(!ok || !vr_done(&r)) return;
    used = true;
    gt_dyna_tab = t; var = v; speed = s; gt_sel[1] = m;
    memcpy(range, g, sizeof range);
}

static void dyna_keep(void) { gt_fn_pack(); dyna_pack(); }      /* V110AUDIT: the functions too */

os_next_t dyna_run(void)
{
    key_wait_release();
    bool whole = popup_whole_frame;
    popup_whole_frame = true;
    conic_go_home = false;
    if(!conic_open()) { popup_message("Memory ERROR", NULL, NULL); return GO_HOME; }
    gt_dyna_load();
    vars_app_hook(dyna_keep);
    used = true;
    sel = 0;
    while(!conic_go_home) {
        if(gt_dyna_tab) setup_tab();
        else if(gt_dyna_func()) { gt_dyna_tab = 1; sel = 0; }
        else break;
    }
    gt_dyna_leave();
    conic_close();
    popup_whole_frame = whole;
    return GO_HOME;
}
