/* CG100+: the Recursion app's graphs: Graph Points (and Joined), Web Graph
   and Phase Graph.

   Measured on OS 02.20 (scrape Recursion/wf2, wf3; emulator): the axes,
   grid and labels are Graph&Table's (drawn by gt_graph_screen with no
   functions, in the Recursion app's own View Window); points are 3 x 3 dots,
   Joined is 3 px lines from point to point. Web Graph: y=x a 1 px black
   line, y=f(x) the 3 px curve, status "Press [OK]"; each OK draws one more
   1 px magenta line, with the trace pointer at its end, the formula at
   (0, 24) and X= / Y= along the bottom. After a key the tab bar goes
   (Graph&Table's full graph); the arrows move the window 36 columns or
   rows. */
#include "recur_graph.h"
#include "theme.h"
#include "lines.h"
#include "settings.h"
#include <gint/display.h>

int rg_mode;
double rg_webstart[RC_NSEQ];
static double win[6] = { -6.3, 6.3, 1, -3.1, 3.1, 1 }, other[6];
static int depth;
static bool full;               /* the tab bar is gone */
static int web_at = -1;         /* Web Graph: the point the pointer is on; -1 not started */
static int web_lines[RC_NSEQ];  /* ... and how many lines of each sequence's are drawn */
static int web_seq, ph_a, ph_b;
static bool ph_sums;
bool rg_go_home;                /* HOME was pressed in a tool */
static gt_setup_t set_keep;
static bool vwin_keep, bare_keep, full_keep, split_keep;
static int nfn_keep, nmark_keep;

static void get_window(double *w) { w[0] = gt_xmin; w[1] = gt_xmax; w[2] = gt_xscl; w[3] = gt_ymin; w[4] = gt_ymax; w[5] = gt_yscl; }
static void put_window(double const *w) { gt_xmin = w[0]; gt_xmax = w[1]; gt_xscl = w[2]; gt_ymin = w[3]; gt_ymax = w[4]; gt_yscl = w[5]; }

static void web_clear(void) { memset(web_lines, 0, sizeof web_lines); }
static void draw_extra(void);
static bool auto_range(double *w);
static void draw_tabs(void) { rc_tabs(1); }
static void web_status(void) { gt_status_prompt("Press [OK]"); }

/* Between these two, Graph&Table's drawing and tools (gt_graph.c) are this app's, as Conic Graphs
   does it (V110KEYS: Zoom, Sketch, Pan and the half window were not here): its own View Window,
   Settings and tab bar, no functions, the points or the web over the axes */
static void enter(void)
{
    if(depth++) return;
    get_window(other); put_window(win);
    set_keep = gt_set; vwin_keep = gt_show_vwin; bare_keep = gt_bare_axes; full_keep = gt_graph_full;
    split_keep = gt_split_graph_on;
    nfn_keep = gt_nfn; nmark_keep = gt_nmark;
    gt_set.grid = set_v[SI_GRID]; gt_set.axes = set_v[SI_AXES]; gt_set.coord = set_v[SI_COORD];
    gt_set.label = false; gt_set.showeq = set_v[SI_SHOWEQ]; gt_set.plot = set_v[SI_PLOTCOL];
    gt_set.sketch = set_v[SI_SKETCH]; gt_set.plot_type = set_v[SI_DRAWTYPE];
    gt_show_vwin = set_v[SI_VWIN];
    gt_nfn = 0; gt_nmark = 0;
    gt_bare_axes = true;
    gt_graph_full = full;
    gt_split_graph_on = rc_split_on;
    gt_extra_draw = draw_extra;
    gt_auto_range = auto_range;
    gt_tabs_draw = draw_tabs;
    gt_status_draw = rg_mode == RG_WEB ? web_status : NULL;
    gt_split_right = rc_split_right;
}
static void leave(void)
{
    if(--depth) return;
    get_window(win); put_window(other);
    full = gt_graph_full;
    gt_set = set_keep; gt_show_vwin = vwin_keep; gt_bare_axes = bare_keep; gt_graph_full = full_keep;
    gt_split_graph_on = split_keep;
    gt_nfn = nfn_keep; gt_nmark = nmark_keep;
    gt_extra_draw = NULL;
    gt_auto_range = NULL;
    gt_tabs_draw = NULL;
    gt_status_draw = NULL;
    gt_split_right = NULL;
}
/* Table with Graph: the half window the active one (rc_split_on) */
static bool half(void) { return set_v[SI_TABLEGRAPH]; }
static void enter_half(void) { enter(); if(half()) gt_split_enter(); }
static void leave_half(void) { if(half()) gt_split_leave(); leave(); }
static void behind(void) { enter_half(); gt_behind_graph(); leave_half(); }
static void behind_tool(void) { enter_half(); gt_behind_tool(); leave_half(); }

void rg_reset(void) { rg_mode = RG_NONE; web_at = -1; web_clear(); full = false; rc_split_on = false; gt_sketch_clear(); }

static void px(int x, int y, uint16_t c)
{
    if(x >= PX0 && x <= PX1 && y >= PY0 && y <= PY1) gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = c;
}

static void line1(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    /* only what can be seen: an end far off the screen is not walked to */
    for(int k = 0; k < 3000; k++) {
        px(x0, y0, c);
        if(x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if(e2 >= dy) { e += dy; x0 += sx; }
        if(e2 <= dx) { e += dx; y0 += sy; }
    }
}

static void dot(int x, int y, uint16_t c)
{
    for(int i = -1; i <= 1; i++) for(int j = -1; j <= 1; j++) px(x + i, y + j, c);
}

static void points(int a, int b, bool sums, bool joined)
{
    bool smooth = joined && gt_ln_begin(popup_colours[rc_seq[a].colour], GT_NORMAL);       /* V200SMOOTH */
    /* b < 0: the terms of a against n */
    uint16_t c = popup_colours[rc_seq[a].colour];
    int lx = 0, ly = 0;
    bool have = false;
    for(int r = 0; r < rc_rows; r++) {
        work_done(r, rc_rows);
        rc_cell_t u = rc_term(r, a, b >= 0 && sums);
        rc_cell_t v = b < 0 ? u : rc_term(r, b, sums);
        if(u.err || v.err) { have = false; if(smooth) ln_lift(); continue; }
        if(smooth) { ln_to(gt_px(b < 0 ? rc_n0 + r : u.v), gt_py(v.v)); continue; }
        int x = gt_sx(b < 0 ? rc_n0 + r : u.v), y = gt_sy(v.v);
        if(joined) {
            if(have && abs(x - lx) < 2000 && abs(y - ly) < 2000) gt_curve_line(lx, ly, x, y, c);
        }
        else dot(x, y, c);
        lx = x; ly = y; have = true;
    }
    if(smooth) ln_end();
}

static int fc_s;
static bool fc_at(double col, double *row)
{
    bool ok;
    *row = gt_py(rc_formula(fc_s, rc_n0, gt_frac_x(col), &ok));
    return ok && !isnan(*row);
}
static void formula_curve(int s)
{
    fc_s = s;
    if(gt_ln_curve(fc_at, false, popup_colours[rc_seq[s].colour], GT_NORMAL)) return;
    int lx = 0, ly = 0;
    bool have = false;
    for(int x = CX0; x <= CX1; x += 3) {
        bool ok;
        double v = rc_formula(s, rc_n0, gt_col_x(x), &ok);
        if(!ok) { have = false; continue; }
        int y = gt_sy(v);               /* (measured: a half goes up) */
        y = y < -2000 ? -2000 : y > 2000 ? 2000 : y;
        if(have) gt_curve_line(lx, ly, x, y, popup_colours[rc_seq[s].colour]);
        lx = x; ly = y; have = true;
    }
}

/* y = x (measured): sampled every third column like the curves and joined as
   gt_curve_line joins them, 1 px thick */
static void diagonal(void)
{
    if(gt_ln_begin(OS_BLACK, GT_THIN)) {
        ln_move(PX0 - 1, gt_py(gt_frac_x(PX0 - 1))); ln_to(PX1 + 1, gt_py(gt_frac_x(PX1 + 1)));
        ln_end();
        return;
    }
    for(int x0 = CX0; x0 + 3 <= CX1; x0 += 3) {
        int y0 = gt_sy(gt_col_x(x0)), y1 = gt_sy(gt_col_x(x0 + 3));
        int dy = abs(y1 - y0), sy = y1 < y0 ? -1 : 1, n = dy > 3 ? dy : 3, m = dy > 3 ? 3 : dy;
        for(int k = 0; k <= n && k < 3000; k++) {
            int j = (2 * k * m + n - 1) / (2 * n);
            if(dy >= 3) px(x0 + j, y0 + sy * k, OS_BLACK);
            else px(x0 + k, y0 + sy * j, OS_BLACK);
        }
    }
}

/* The web's points: (start, 0), up to the curve, across to y = x, ... Draws
   the first lines of them and returns point number at in *x, *y */
static void web_walk(int seq, int lines, int at, double *x, double *y)
{
    double a = rg_webstart[seq], b = 0;
    *x = a; *y = b;
    for(int k = 1; k <= lines || k <= at; k++) {
        double na = a, nb = b;
        if(k & 1) {
            bool ok;
            nb = rc_formula(seq, rc_n0, a, &ok);
            if(!ok) break;
        }
        else na = b;
        if(k <= lines) line1(gt_sx(a), gt_sy(b), gt_sx(na), gt_sy(nb), 0xf81f);
        a = na; b = nb;
        if(k == at) { *x = a; *y = b; }
    }
}

/* the trace pointer, cut at the plot's left, top and bottom edges (measured) */
static void pointer(int cx, int cy)
{
    uint16_t keep[19][19];
    for(int pass = 0; pass < 2; pass++) {
        for(int r = 0; r < 19; r++)
            for(int c = 0; c < 19 && !pass; c++) {
                int x = cx - 9 + c, y = cy - 9 + r;
                if((x >= PX0 && y >= PY0 && y <= PY1) || x < 0 || x >= FR_W || y < 0 || y >= FR_H) continue;
                uint16_t *p = &gint_vram[DWIDTH * (FR_Y + y) + FR_X + x];
                keep[r][c] = *p;
            }
        if(pass) break;
        gt_pointer(cx, cy, 0xf81f);
        /* (measured: inside the outline is not quite white) */
        for(int y = cy - 9; y <= cy + 9; y++) {
            if(y < 23 || y > PY1) continue;
            uint16_t *row = &gint_vram[DWIDTH * (FR_Y + y) + FR_X];
            int a = cx - 9, z = cx + 9;
            while(a <= cx + 9 && row[a < 0 ? 0 : a] != 0xf81f) a++;
            while(z >= a && row[z] != 0xf81f) z--;
            for(int x = a < PX0 ? PX0 : a; x <= z && x < FR_W; x++) if(row[x] == OS_WHITE) row[x] = 0xffdf;
        }
    }
    for(int r = 0; r < 19; r++)
        for(int c = 0; c < 19; c++) {
            int x = cx - 9 + c, y = cy - 9 + r;
            if((x >= PX0 && y >= PY0 && y <= PY1) || x < 0 || x >= FR_W || y < 0 || y >= FR_H) continue;
            gint_vram[DWIDTH * (FR_Y + y) + FR_X + x] = keep[r][c];
        }
}

static void readout(int x, char const *head, double v)
{
    char t[48], a[24];
    ev_num_text(v, 10, (char)0x87, a, sizeof a);
    snprintf(t, sizeof t, "%s=%s", head, a);
    gt_readout(x, at_bottom(198), OS_BLACK, t);
}

static void draw_extra(void)
{
    if(rg_mode == RG_POINTS || rg_mode == RG_JOINED)
        for(int i = 0; i < rc_ncol; i++) {
            work_span_t was = work_part(i, i + 1, rc_ncol);
            points(rc_cols[i], -1, false, rg_mode == RG_JOINED);
            work_whole(was);
        }
    if(rg_mode == RG_PHASE) points(ph_a, ph_b, ph_sums, false);
    if(rg_mode == RG_WEB) {
        double x, y;
        for(int i = 0; i < rc_ncol; i++) {
            work_span_t was = work_part(i, i + 1, rc_ncol + 1);
            formula_curve(rc_cols[i]);
            work_whole(was);
        }
        diagonal();
        for(int i = 0; i < rc_ncol; i++) web_walk(rc_cols[i], web_lines[rc_cols[i]], 0, &x, &y);
    }
}

/* Zoom Auto (measured): x stays, y from the lowest point to the highest; the web's from y=x and the curves */
static bool auto_range(double *w)
{
    double lo = 1e300, hi = -1e300;
    for(int i = 0; i < rc_ncol; i++) {
        if(rg_mode == RG_WEB) {
            for(int x = GX0; x <= GX1; x++) {
                bool ok;
                double v = rc_formula(rc_cols[i], rc_n0, gt_col_x(x), &ok);
                if(ok && fabs(v) < 1e50) { if(v < lo) lo = v; if(v > hi) hi = v; }
            }
            if(w[0] < lo) lo = w[0];
            if(w[1] > hi) hi = w[1];
            continue;
        }
        if(rg_mode == RG_PHASE && rc_cols[i] != ph_b) continue;
        for(int r = 0; r < rc_rows; r++) {
            rc_cell_t c = rc_term(r, rc_cols[i], rg_mode == RG_PHASE && ph_sums);
            if(!c.err && fabs(c.v) < 1e50) { if(c.v < lo) lo = c.v; if(c.v > hi) hi = c.v; }
        }
    }
    if(lo > hi) return false;
    if(lo == hi) { lo -= 1; hi += 1; }
    w[2] = lo; w[3] = hi;
    return true;
}

/* the graph screen; tabs false: behind a popup */
void rg_draw(bool tabs)
{
    enter_half();
    if(rg_mode == RG_WEB && web_at >= 0) {
        double x, y;
        char t[200];
        gt_draw_bare();
        rc_linear(web_seq, t, sizeof t);
        gt_readout(0, 24, popup_colours[rc_seq[web_seq].colour], t);
        web_walk(web_seq, 0, web_at, &x, &y);
        readout(0, "X", x);
        readout(at_mid_x(192), "Y", y);
        int cx = gt_sx(x), cy = gt_sy(y);
        if(cx >= PX0 && cx <= PX1 && cy >= PY0 && cy <= PY1) pointer(cx, cy);
    }
    else if(tabs) gt_graph_screen();
    else gt_behind_graph();
    leave_half();
}
/* Table with Graph with the table active: the graph above row 168, under the table */
void rg_split(void)
{
    enter();
    bool was = gt_graph_full;
    gt_graph_full = false;
    gt_split_graph();
    gt_graph_full = was;
    leave();
}

/* Values as the View Window writes them here (measured: nine figures and at most 8 decimals, cut, not
   rounded; false where the value needs an exponent) */
static bool cut_value_text(double v, char *out, int size)
{
    char t[40];
    ev_num_text(v, 15, (char)0x87, t, sizeof t);
    if(strchr(t, 'E') || strchr(t, 0x0F)) return false;
    int n = 0, figures = 0, decimals = -1;
    for(; t[n]; n++) {
        if(t[n] == '.') { decimals = 0; continue; }
        if(t[n] < '0' || t[n] > '9') continue;
        if(figures || t[n] != '0') figures++;
        if(decimals >= 0 && (figures > 9 || ++decimals > 8)) break;
    }
    t[n] = 0;
    if(decimals >= 0) {
        while(t[n - 1] == '0') t[--n] = 0;
        if(t[n - 1] == '.') t[--n] = 0;
    }
    snprintf(out, size, "%s", t);
    return true;
}

bool rg_view_window(void (*under)(void), bool with_draw)
{
    enter();
    gt_value_hook = cut_value_text;
    bool r = gt_view_window(under, with_draw);
    gt_value_hook = NULL;
    leave();
    return r;
}

bool rg_open(int mode, int a, int b, bool sums, void (*under)(void))
{
    if(set_v[SI_VWIN] && !half() && !rg_view_window(under, true)) return false;
    rg_reset();
    rg_mode = mode;
    ph_a = a; ph_b = b; ph_sums = sums;
    web_seq = rc_cols[0];
    rc_split_on = half();       /* (measured: no View Window there, the graph's window is the active one at once) */
    return true;
}
void rg_bare(void)
{
    enter_half();
    gt_draw_bare();
    leave_half();
}
void rg_full(void) { full = true; }
/* Tools > Switch Active Window, or OK on the table */
void rg_switch(void)
{
    if(rg_mode == RG_NONE) { rg_reset(); rg_mode = RG_POINTS; }
    full = false;
    rc_split_on = true;
}

/* Trace along the plotted terms (LEFT, RIGHT; UP, DOWN change sequence). V110KEYS (measured): the formula at the top,
   n= and the term at the bottom; Phase Graph has n= on a line of its own over its two terms */
static void trace(void)
{
    int r = 0, s = 0;
    bool phase = rg_mode == RG_PHASE;
    key_wait_release();
    while(rc_rows && !rg_go_home) {
        int a = phase ? ph_a : rc_cols[s];
        rc_cell_t u = rc_term(r, a, phase && ph_sums), v = phase ? rc_term(r, ph_b, ph_sums) : u;
        double x = phase ? u.v : rc_n0 + r;
        gt_draw_bare();
        char t[400], l1[200], l2[200];
        rc_linear(a, l1, sizeof l1);
        if(phase) {
            rc_linear(ph_b, l2, sizeof l2);
            char *e1 = strchr(l1, '='), *e2 = strchr(l2, '=');
            if(e1 && e2) {
                *e1 = *e2 = 0;
                snprintf(t, sizeof t, "{%s,%s}=%s,%s", l1, l2, e1 + 1, e2 + 1);
            }
            else snprintf(t, sizeof t, "%s", l1);
        }
        else snprintf(t, sizeof t, "%s", l1);
        gt_readout(0, 24, popup_colours[rc_seq[a].colour], t);
        snprintf(t, sizeof t, "n=%d", rc_n0 + r);
        gt_readout(0, at_bottom(phase ? 174 : 198), OS_BLACK, t);
        char nm[16];
        int sg = phase && ph_sums ? snprintf(nm, sizeof nm, "\xE5\x51") : 0;
        if(phase && !u.err) {
            snprintf(nm + sg, sizeof nm - sg, "%c" SUB_N, "uvw"[a]);
            readout(0, nm, u.v);
        }
        if(!v.err) {
            snprintf(nm + sg, sizeof nm - sg, "%c" SUB_N, "uvw"[phase ? ph_b : a]);
            readout(at_mid_x(192), nm, v.v);
        }
        if(!u.err && !v.err) {
            int cx = gt_sx(x), cy = gt_sy(v.v);
            if(cx >= PX0 && cx <= PX1 && cy >= PY0 && cy <= PY1) pointer(cx, cy);
        }
        dupdate();
        int k = key_wait();
        if(k == K_HOME) rg_go_home = true;
        if(k == K_BACK || k == K_AC || k == K_HOME) break;
        if(k == K_RIGHT && r < rc_rows - 1) r++;
        if(k == K_LEFT && r > 0) r--;
        if(!phase && (k == K_UP || k == K_DOWN)) s = (s + (k == K_DOWN ? 1 : rc_ncol - 1)) % rc_ncol;
    }
}

static void tools(void)
{
    enum { SWITCH, WINDOW, START, TRACE, ZOOM, SKETCH, PAN };
    static popitem_t const all[7] = { { "Switch Active Window", NULL, 0 }, { "View Window", NULL, 0 },
        { "Set Web Graph Start", NULL, 0 }, { "Trace", NULL, 0 }, { "Zoom", NULL, POP_CHEVRON },
        { "Sketch", NULL, POP_CHEVRON }, { "Pan", NULL, 0 } };
    static popitem_t const sl[8] = { { "Clear Screen", NULL, 0 }, { "Plot", NULL, 0 }, { "Line", NULL, 0 },
        { "Circle", NULL, 0 }, { "Vertical Line", NULL, 0 }, { "Horizontal Line", NULL, 0 },
        { "Pen", NULL, 0 }, { "Text", NULL, 0 } };
    static uint8_t const sketch_of[8] = { 0, 4, 5, 6, 7, 8, 9, 10 };        /* Graph&Table's numbers for them */
    popitem_t it[7];
    int ids[7], n = 0, sel = 0;
    for(int i = 0; i < 7; i++) {
        if((i == SWITCH && !half()) || (i == START && rg_mode != RG_WEB) || (i == PAN && half())) continue;
        it[n] = all[i]; ids[n++] = i;
    }
    while((sel = popup_list("Tools", it, n, sel, behind)) >= 0) {
        int t = ids[sel];
        if(t == SWITCH) { rc_split_on = false; return; }
        if(t == START) { rc_web_start(behind); full = true; web_clear(); return; }
        if(t == TRACE && rg_mode == RG_WEB) { web_clear(); web_at = 0; web_seq = rc_cols[0]; full = true; return; }       /* (measured: as OK) */
        enter_half();
        gt_hold_graph();
        bool done = true;
        if(t == WINDOW) { gt_value_hook = cut_value_text; gt_view_window(behind_tool, false); gt_value_hook = NULL; }
        if(t == TRACE) trace();
        if(t == ZOOM) done = gt_zoom_menu(behind);
        if(t == SKETCH) {
            int s = popup_list("Tools > Sketch", sl, 8, 0, behind);
            if((done = s >= 0)) gt_sketch(sketch_of[s]);
        }
        if(t == PAN) gt_pan();
        if(done) gt_graph_full = true;
        leave_half();
        if(done) { web_clear(); break; }
    }
    if(sel < 0) full = true;            /* (measured) */
    if(sel < 0 && popup_exit_key == K_HOME) rg_go_home = true;
}

bool rg_busy(void) { return web_at >= 0; }

bool rg_key(int k)
{
    if(web_at >= 0) {           /* a web is being drawn (measured): OK the next line, UP and DOWN another sequence's web,
                                   BACK and AC stop (the lines stay until the graph is drawn anew), no other key */
        if(k == K_BACK || k == K_AC) web_at = -1;
        if((k == K_OK || k == K_EXE) && web_at < 400 && ++web_at > web_lines[web_seq]) web_lines[web_seq] = web_at;
        for(int i = 0; (k == K_UP || k == K_DOWN) && rc_ncol > 1 && i < rc_ncol; i++)
            if(rc_cols[i] == web_seq) { web_seq = rc_cols[(i + (k == K_DOWN ? 1 : rc_ncol - 1)) % rc_ncol]; web_at = 0; break; }
        return true;
    }
    if(k == K_BACK) return false;
    if(k == K_TOOLS) { tools(); return true; }
    if(k == K_SHIFT && os_shift_unused) full = true;
    if(k == K_SHIFT || k == K_ALPHA) return true;
    web_clear();
    if(rg_mode == RG_WEB && (k == K_OK || k == K_EXE)) { web_at = 0; web_seq = rc_cols[0]; full = true; return true; }
    enter_half();
    gt_graph_key(k);
    leave_half();
    return true;
}

/* SAVE1: Recursion's View Window, for its state record (recur.c) */
void rg_window(double *w, bool set)
{
    if(set) memcpy(win, w, sizeof win);
    else if(depth) get_window(w);
    else memcpy(w, win, sizeof win);
}
