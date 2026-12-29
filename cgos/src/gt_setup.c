/* CG100+: Graph&Table's menus: SETTINGS (settings.c's shared list) and the
   Function tab's Tools (Select, Change Symbol, Line Style,
   Line Color, Built-In Function, Linear Equation (templates), Delete).

   Measured on OS 02.20 (scrape: Graph&Table/survey, survey2: tab0 settings and tools):
   the same 21 rows on all three tabs; every list opens on its first row
   with a check on the current choice; BACK goes back to the list it came
   from. */
#include "parts.h"
#include "gt.h"
#include "settings.h"
#include "x_eqx.h"
#include "art.h"          /* OPT1: the shared pictures (art.c) */

gt_setup_t gt_set = { .grid = 2, .axes = 2, .coord = true, .label = true, .showeq = true,
                      .plot = 4 };

//--- drawing on a popup (x, y in the popup's coordinates) -----------------------------

static void pop_px(int x, int y, uint16_t c)
{
    x = at_mid_x(x); y = at_mid_y(y);
    if(x >= 0 && x < FR_W && y >= 0 && y < FR_H) gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}

static void pop_swatch(int x, int y, uint16_t fill, uint16_t edge)
{
    popup_swatch(at_mid_x(x), at_mid_y(y), fill, edge);
}

static void pop_text(int x, int y, uint16_t c, char const *s)
{
    os_text(FR_X + at_mid_x(x), FR_Y + at_mid_y(y), OSF_MENU, c, s);
}

/* The line pictures (Line Style, Sketch Line): the stroke inside a 28 x 17
   box, at (4, 3). 0 Normal, 1 Thick, 2 Broken, 3 Dot, 4 Thin. */

static void stroke_box(int x, int y, int k, bool sel)
{
    uint16_t fg = sel ? OS_WHITE : OS_BLACK;
    pop_swatch(x, y, sel ? OS_BLACK : OS_WHITE, fg);
    for(int j = 0; j < 11; j++)
        for(int i = 0; i < 20; i++)
            if((stroke_art[k][j] >> (19 - i)) & 1) pop_px(x + 4 + i, y + 3 + j, fg);
}


//--- the lists -------------------------------------------------------------------------

/* What popup_art draws on the rows of the list on show */
static char const *const *art_syms;     /* Change Symbol's signs */
static uint8_t const *art_strokes;      /* a stroke picture per row (Line Style, Sketch Line) */
static char const *const *art_names;
static int art_kind;                    /* 0 none, 2 strokes, 5 Tools, 6 signs */
static int tools_fn;
static uint8_t tools_map[10];           /* the Tools list's rows as numbers of the whole list (V1APPS3: Change Symbol only on a y= or X= row; V110DYNA: Dyna Graph's fewer) */

static void rows_art(int i, int y, bool sel)
{
    uint16_t fg = sel ? OS_WHITE : OS_BLACK;
    switch(art_kind) {
    case 2:
        stroke_box(85 + popup_num_dx(), y, art_strokes[i], sel);
        pop_text(119 + popup_num_dx(), y, fg, art_names[i]);
        break;
    case 6:             /* (measured: the signs 4 px right of a label's place) */
        pop_text(89 + popup_num_dx(), y, fg, art_syms[i]);
        break;
    case 5:
        i = tools_map[i];
        if(i == 1) {      /* (measured: 4 px left of the other values' edge) */
            char const *t = gt_rel_text[gt_fn[tools_fn].rel];
            pop_text(318 - os_text_width(OSF_MENU, t), y, fg, t);
        }
        if(i == 2) stroke_box(296, y, gt_fn[tools_fn].style, sel);
        if(i == 3) pop_swatch(296, y, popup_colours[gt_fn[tools_fn].colour], fg);
        break;
    }
}

static int menu(int kind, char const *title, popitem_t const *it, int n, int sel, void (*under)(void))
{
    art_kind = kind;
    popup_art = kind ? rows_art : NULL;
    int r = popup_list(title, it, n, sel, under);
    popup_art = NULL;
    return r;
}

/* A list of n choices with a check on cur; opens on its first row. */
static int choose(char const *title, char const *const *labels, int n, int cur, void (*under)(void))
{
    popitem_t o[8];
    for(int i = 0; i < n; i++)
        o[i] = (popitem_t){ labels[i], NULL, POP_CHECK_ANY | (i == cur ? POP_CHECK : 0) };
    return menu(0, title, o, n, 0, under);
}

/* The same with a stroke picture before each name */
static int choose_stroke(char const *title, uint8_t const *strokes, char const *const *names, int cur,
                         void (*under)(void))
{
    popitem_t o[5];
    for(int i = 0; i < 5; i++) o[i] = (popitem_t){ "", NULL, POP_CHECK_ANY | (i == cur ? POP_CHECK : 0) };
    art_strokes = strokes;
    art_names = names;
    return menu(2, title, o, 5, 0, under);
}

/* (Recursion's Tools: the same line pictures) */
void gt_stroke_box(int x, int y, int k, bool sel) { stroke_box(x, y, k, sel); }
int gt_stroke_list(char const *t, uint8_t const *st, char const *const *names, int cur, void (*u)(void)) { return choose_stroke(t, st, names, cur, u); }

static char const *const colour_labels[7] = { "\x03" "0Black", "\x03" "1Blue", "\x03" "2Red",
    "\x03" "3Magenta", "\x03" "4Green", "\x03" "5Cyan", "\x03" "6Yellow" };

/* SETTINGS. V110KEYS (measured): the values every app shares (settings.c); gt_set is Graph&Table's copy of them,
   which Recursion, Conic Graphs and Dyna Graph fill in their own way while they draw */
void gt_setup_load(void)
{
    gt_set.with_table = set_v[SI_TABLEGRAPH]; gt_set.intersect = !set_v[SI_INEQ];
    gt_set.coord = set_v[SI_COORD]; gt_set.label = set_v[SI_LABEL]; gt_set.showeq = set_v[SI_SHOWEQ];
    gt_set.simul = set_v[SI_SIMUL];
    gt_set.grid = set_v[SI_GRID]; gt_set.axes = set_v[SI_AXES]; gt_set.plot = set_v[SI_PLOTCOL];
    gt_set.sketch = set_v[SI_SKETCH]; gt_set.plot_type = set_v[SI_DRAWTYPE];
    gt_show_vwin = set_v[SI_VWIN]; gt_derivative = set_v[SI_DERIV];
}

void gt_setup_menu(void (*under)(void))
{
    settings_app(SA_GT, under);
    gt_setup_load();
}

//--- the Function tab's Tools ---------------------------------------------------------

/* The relation signs, as Change Symbol lists them */
char const *const gt_rel_text[5] = { "=", ">", "<", "\x12", "\x10" };

/* The Built-In Functions (Tools > Built-In Function) */
#define Y_ "\xE6\xF0="
static char const *const builtins[7] = { Y_ "A\x90+B", Y_ "A(\x90-B)^2+C", Y_ "A\x90^2+B\x90+C",
    Y_ "A\x90^3+B\x90^2+C\x90+D", Y_ "Asin(B\x90+C)", Y_ "Acos(B\x90+C)", Y_ "Atan(B\x90+C)" };

/* Tools on the Function tab. f: the row the cursor is on (a defined function
   when f < gt_nfn). Returns what to do: 0 nothing, 1 Delete Formula, 2
   Delete All, 10 + n Built-In Function n, 20 Linear Equation (templates). */
static int func_tools(int f, void (*under)(void));
/* APPS1: while the Tools popup is open the list behind it keeps the look it had (measured: Select
   flips the switch, the row's box changes when the popup closes) */
int gt_select_held = -1;
bool gt_select_was;
uint8_t gt_colour_was;
int gt_func_tools(int f, void (*under)(void))
{
    gt_select_held = f >= 0 && f < gt_nfn ? f : -1;
    if(gt_select_held >= 0) { gt_select_was = gt_fn[f].on; gt_colour_was = gt_fn[f].colour; }
    int r = func_tools(f, under);
    gt_select_held = -1;
    return r;
}

static int func_tools(int f, void (*under)(void))
{
    static popitem_t const dl[2] = { { "Delete Formula", NULL, 0 }, { "Delete All", NULL, 0 } };
    bool on_fn = f >= 0 && f < gt_nfn;
    int sel = 0;
    while(1) {
        int t;
        if(on_fn) {
            func_t *g = &gt_fn[f];
            int c0 = 0;
            tools_fn = f;
            popitem_t tl[10] = { { "Select", NULL, g->on ? POP_TOGGLE_ON : POP_TOGGLE_OFF },
                { "Change Symbol", NULL, POP_CHEVRON }, { "Line Style", NULL, POP_CHEVRON },
                { "Line Color", NULL, POP_CHEVRON }, { "Built-In Function", NULL, POP_CHEVRON },
                { "Linear Equation (templates)", NULL, 0 }, { "Delete", NULL, POP_CHEVRON },
                { "Solve", NULL, 0 } };          /* CG100+: on an Equation row */
            /* HOMES4 (CG100+ extras): Transformation on a y= row, Cartesian / Area / dy/dx on a Param row */
            int n = os_extras && g->type == GT_EQ ? 8 : 7;
            /* V1APPS3 (measured, OS 02.20): Change Symbol is on y= and X= rows only, not on a
               Line, r= or Param row */
            bool sym = ((g->type == GT_Y || g->type == GT_X) && !gt_lin_kind(f, NULL))
                || (os_extras && g->type == GT_EQ && gt_eq_rel(g->e, &c0) >= 0);     /* V110IMPLICIT: x^2+y^2=9 to <=9 */
            if(g->type == GT_EQ) g->rel = sym ? c0 : 0;
            if(gt_dyna) n = 7;
            if(os_extras && g->type == GT_Y && !gt_dyna) {
                tl[n++] = (popitem_t){ "Transformation", NULL, 0 };
                tl[n++] = (popitem_t){ "Inverse", NULL, 0 };         /* PFIX2 */
                tl[n++] = (popitem_t){ "Composite", NULL, 0 };
            }
            if(os_extras && g->type == GT_PARAM && !gt_dyna) {
                tl[n++] = (popitem_t){ "Cartesian", NULL, 0 };
                tl[n++] = (popitem_t){ "Area", NULL, 0 };
                tl[n++] = (popitem_t){ "dy/dx", NULL, 0 };
            }
            if(os_extras && solve_off() && (g->type == GT_Y || g->type == GT_PARAM)) for(int i = 7; i < n; i++) tl[i].flags |= POP_OFF;
            /* V110DYNA (measured): Dyna Graph has Select, Line Color, Built-In Function and Delete, and on a
               row it can't draw (an inequality, X=) no Select or Line Color but Change Symbol */
            int hide = sym ? 0 : 2;
            if(gt_dyna) hide = gt_dyna_can(f) ? 0x26 : g->rel ? 0x2d : 0x2f;
            int m = 0;
            for(int i = 0; i < n; i++) if(!(hide >> i & 1)) { tl[m] = tl[i]; tools_map[m++] = i; }
            t = sel = menu(5, "Tools", tl, m, sel, under);
            if(t >= 0) t = tools_map[t];
            if(t == 7 && g->type == GT_EQ) { gt_eq_solve(f, under); return 0; }
            if(t >= 7 && g->type == GT_Y) { xq_home = xq_gt(t == 7 ? 0 : t == 8 ? 5 : 6, f, under); return 0; }
            if(t >= 7 && g->type == GT_PARAM) { xq_home = xq_gt(2 + t - 7, f, under); return 0; }
        }
        else {
            static popitem_t const tl[3] = { { "Built-In Function", NULL, POP_CHEVRON },
                { "Linear Equation (templates)", NULL, 0 }, { "Delete", NULL, POP_CHEVRON } },
                dtl[2] = { { "Built-In Function", NULL, POP_CHEVRON }, { "Delete", NULL, POP_CHEVRON } };
            t = sel = menu(0, "Tools", gt_dyna ? dtl : tl, gt_dyna ? 2 : 3, sel, under);
            if(t >= 0) t += t && gt_dyna ? 5 : 4;
        }
        if(t < 0) return 0;
        func_t *g = &gt_fn[on_fn ? f : 0];
        int c;
        switch(t) {
        case 0: g->on = !g->on; continue;      /* APPS1: the popup stays, its switch flipped (measured) */
        case 1:
            {
                popitem_t o[5];
                for(int i = 0; i < 5; i++) o[i] = (popitem_t){ "", NULL, POP_CHECK_ANY | (i == g->rel ? POP_CHECK : 0) };
                art_syms = gt_rel_text;
                c = menu(6, "Tools > Change Symbol", o, 5, 0, under);
            }
            if(c < 0) continue;
            g->rel = c;
            g->style = gt_strict(c) ? GT_BROKEN : GT_NORMAL;
            if(g->type == GT_EQ) gt_eq_symbol(g->e, c);
            continue;
        case 2: {
            static uint8_t const st[5] = { 0, 1, 2, 4, 3 };
            static char const *const names[5] = { "Normal", "Thick", "Broken", "Thin", "Dot" };
            int cur = 0;
            for(int i = 0; i < 5; i++) if(st[i] == g->style) cur = i;
            c = choose_stroke("Tools > Line Style", st, names, cur, under);
            if(c < 0) continue;
            g->style = st[c];
            continue;
        }
        case 3:
            c = choose("Tools > Line Color", colour_labels, 7, g->colour, under);
            if(c < 0) continue;
            g->colour = c;
            continue;
        case 4: {
            popitem_t o[7];
            for(int i = 0; i < 7; i++) o[i] = (popitem_t){ builtins[i], NULL, 0 };
            c = menu(0, "Tools > Built-In Function", o, 7, 0, under);
            if(c < 0) continue;
            return 10 + c;
        }
        case 5: return 20;
        case 6:
            c = menu(0, "Tools > Delete", dl, 2, 0, under);
            if(c < 0) continue;
            return 1 + c;
        }
    }
}
