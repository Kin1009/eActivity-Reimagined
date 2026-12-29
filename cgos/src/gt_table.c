/* CG100+: Graph&Table, the Table tab (and Table Setting, Store List). */
#include "gt.h"
#include "vars.h"
#include "settings.h"
#include "csvio.h"
#include "conic.h"
#include "catalog.h"

extern bool keypad_flat, keypad_line;   /* calc.c */
bool gt_home_next;              /* HOME pressed while an x was typed: gt_func.c's loop takes it */

double gt_tstart = 1, gt_tend = 5, gt_tstep = 1;
double gt_tx[NTABLE];
int gt_ntx, gt_trow, gt_tcol, gt_ttop, gt_tleft;
bool gt_tdirty = true;        /* the range changed: fill the table again */

//--- Table tab --------------------------------------------------------------------

/* Measured (Table, y1..y3): header row y 48 (menu font, centred, the
   function colours), a 1-row underline at y 66 per column; columns x 48-119,
   132-203, 216-287, 300-371; rows every 24 px from y 78, values right-
   aligned to the column's edge, cut to 6 characters; the selected cell is a
   black bar (y-4 .. y+17); a bracket at x 36; the selected row's number in
   the maths font right-aligned to x 381 at y 168. */
/* V110CONIC, V110AUDITGRAPH: a value in the bottom readouts (measured in both apps, Norm1): under 0.01 or from 10^10 as 6.27905195E-4 (nine
   digits, cut, a small E), else ten digits, cut to 12 characters (θ=0.062831853 for π/50) */
void gt_num_text(double v, char *out, int size)
{
    char t[32];
    if(v != 0 && isfinite(v) && (fabs(v) < 0.01 || fabs(v) >= 1e10)) {
        int e = (int)floor(log10(fabs(v)) + 1e-12);
        char m[24];
        ev_num_text(v / pow(10, e), 10, (char)0x87, m, sizeof m);
        int max = m[0] == (char)0x87 ? 11 : 10, n = (int)strlen(m);
        if(n > max) { n = max; while(n > 0 && m[n - 1] == '0') n--; m[n] = 0; }
        snprintf(t, sizeof t, "%s\x0f%s%d", m, e < 0 ? "\x87" : "", e < 0 ? -e : e);
    }
    else {
        ev_num_text(v, 10, (char)0x87, t, sizeof t);
        int max = t[0] == (char)0x87 ? 13 : 12, n = (int)strlen(t);
        if(n > max && strchr(t, '.')) { n = max; while(n > 0 && t[n - 1] == '0') n--; t[n] = 0; }
    }
    snprintf(out, size, "%s", t);
}
/* v as m x 10^e: m's digits cut to max characters, no 0s at the end; e */
static int sci_parts(double v, int max, char *m, int size)
{
    int e = (int)floor(log10(fabs(v)) + 1e-12);
    ev_num_text(v / pow(10, e), 10, (char)0x87, m, size);
    int n = (int)strlen(m);
    if(max < 1) max = 1;
    if(n > max) n = max;
    if(memchr(m, '.', n)) while(n > 0 && m[n - 1] == '0') n--;
    if(n > 1 && m[n - 1] == '.') n--;
    m[n] = 0;
    return e;
}
/* ... in a cell and beside a point: six characters, cut, the exponent among them (V110AUDITGRAPH, measured: 7.8E-3,
   -1E-3, 1.23E6 and -1.2E5: a number too long ran over the next column) */
void gt_cell_text(double v, char *out, int size)
{
    char t[32], m[24];
    if(v == 0 || !isfinite(v)) { ev_num_text(v, 10, (char)0x87, out, size); return; }
    if(fabs(v) >= 0.01 && fabs(v) < 1e10) {
        ev_num_text(v, 10, (char)0x87, t, sizeof t);
        int n = (int)strlen(t);
        char const *dot = strchr(t, '.');
        if(dot && dot - t <= 6 && n > 6) n = 6;
        if(n <= 6) {
            if(dot && dot - t < n) while(n > 0 && t[n - 1] == '0') n--;
            if(n > 0 && t[n - 1] == '.') n--;
            t[n] = 0;
            snprintf(out, size, "%s", t);
            return;
        }
    }
    int e = sci_parts(v, 6, m, sizeof m);
    int ex = snprintf(t, sizeof t, "%s%d", e < 0 ? "\x87" : "", e < 0 ? -e : e);
    sci_parts(v, 5 - ex, m, sizeof m);
    snprintf(out, size, "%s\x0f%s", m, t);
}
/* ... with a real x10 and the exponent raised, two digits of it or as many as it has: max characters in all */
void gt_x10_text(double v, int max, bool two, char *out, int size)
{
    char m[24], x[8];
    int e = sci_parts(v, 6, m, sizeof m), n = snprintf(x, sizeof x, two ? "%02d" : "%d", e < 0 ? -e : e);
    sci_parts(v, max - 2 - n, m, sizeof m);
    int o = snprintf(out, size, "%s\xe6\xfc\xe6%c", m, e < 0 ? 0xfe : 0xfd);
    for(int i = 0; x[i] && o < size - 2; i++) { out[o++] = (char)0xe5; out[o++] = (char)(0xc0 + x[i] - '0'); }
    out[o] = 0;
}

/* The y columns on show: up to 3 of the drawn functions from tleft. With
   Settings > Derivative each is followed by its y' column (DERIV set) */
#define DERIV 64
#define NCOLS (EQ_COLS * NFUNC)
#define YT 128                 /* GT4: a Param row's Yt column (its Xt column has no flag) */
#define COLROW(c) ((c) & 63)
#define EQ_COLS 4               /* an Equation row: a column for each y it has at one x, column q: q << EQ_Q */
#define EQ_Q 8

/* The y's of an Equation row at the x's last asked for (each key draws the whole table again), and how many columns each row has:
   the most y's at any of the x's looked at. Both go with what they were worked out from. On the heap, about 2 KB */
#define EQ_SEEN 32
static struct eq_seen {
    uint32_t key;
    int next, ntx;
    uint8_t cols[NFUNC];                /* + 1; 0: not looked at yet */
    struct { double x, y[EQ_COLS]; int8_t row, n; } at[EQ_SEEN];
} *seen;
void gt_eq_forget(void) { free(seen); seen = NULL; }
static bool eq_tabled(int i) { return os_extras && !gt_dyna && gt_fn[i].on && gt_fn[i].type == GT_EQ && !m2_empty(gt_fn[i].e); }
static int eq_ys(int i, double x, double *ys)
{
    if(seen) for(int k = 0; k < EQ_SEEN; k++) if(seen->at[k].row == i + 1 && seen->at[k].x == x) {
        memcpy(ys, seen->at[k].y, sizeof seen->at[k].y);
        return seen->at[k].n;
    }
    int n = gt_eq_ys(i, x, ys, EQ_COLS);
    if(seen && !work_halted()) {
        seen->at[seen->next].x = x; seen->at[seen->next].row = (int8_t)(i + 1); seen->at[seen->next].n = (int8_t)n;
        memcpy(seen->at[seen->next].y, ys, sizeof seen->at[0].y);
        seen->next = (seen->next + 1) % EQ_SEEN;
    }
    return n;
}
/* what is kept is of these rows, letters and settings, and of this many x's */
static void eq_look(void)
{
    uint32_t const key = gt_content_key();
    if(seen && seen->key == key && seen->ntx == gt_ntx) return;
    if(!seen && !(seen = malloc(sizeof *seen))) return;
    memset(seen, 0, sizeof *seen);
    seen->key = key;
    seen->ntx = gt_ntx;
}
int gt_eq_cols(int i)
{
    if(!eq_tabled(i)) return 0;
    if(seen && seen->cols[i]) return seen->cols[i] - 1;
    /* a long table: 16 of its x's, spread out */
    double ys[EQ_COLS];
    int most = gt_ntx ? 1 : gt_eq_ys(i, 1, ys, EQ_COLS) < 0 ? 0 : 1, step = gt_ntx > 16 ? gt_ntx / 16 : 1;
    for(int r = 0; r < gt_ntx && most < EQ_COLS; r += step) {
        int n = eq_ys(i, gt_tx[r], ys);
        if(n < 0) { most = 0; break; }
        if(n > most) most = n;
    }
    if(seen && !work_halted()) seen->cols[i] = (uint8_t)(most + 1);
    return most;
}
double gt_eq_col(int i, int q, double x, bool *ok)
{
    double ys[EQ_COLS];
    int n = eq_ys(i, x, ys);
    *ok = q < n;
    return *ok ? ys[q] : 0;
}
/* a cell with no value: ERROR, but empty where an Equation row has fewer y's than columns */
static char const *no_value(int c, double x)
{
    bool ok = false;
    if(gt_fn[COLROW(c)].type == GT_EQ && c >> EQ_Q) gt_eq_col(COLROW(c), 0, x, &ok);
    return ok ? "" : "ERROR";
}
static int table_funcs(int *out)
{
    int n = 0;
    if(os_extras) eq_look();
    for(int i = 0; i < gt_nfn; i++) {
        /* GT4: r= rows give an r column, Param rows Xt and Yt (measured) */
        bool on = gt_fn[i].on && !m2_empty(gt_fn[i].e);
        if(on && gt_fn[i].type == GT_R) { out[n++] = i; continue; }
        if(on && gt_fn[i].type == GT_PARAM) { out[n++] = i; out[n++] = i | YT; continue; }
        for(int q = 0, w = gt_eq_cols(i); q < w; q++) out[n++] = i | q << EQ_Q;
        if(gt_yfn(i)) {
            out[n++] = i;
            if(gt_derivative) out[n++] = i | DERIV;
        }
    }
    return n;
}

/* column c's value at x; slopes are given to 8 decimals */
static double col_value(int c, double x, bool *ok)
{
    func_t const *f = &gt_fn[COLROW(c)];                  /* GT4: theta / T for r= and Param */
    if(f->type == GT_R) return gt_eval_any(f->e, 27, x, ok);
    if(f->type == GT_PARAM) return (c & YT) ? (f->e2 ? gt_eval_any(f->e2, 19, x, ok) : (*ok = false, 0)) : gt_eval_any(f->e, 19, x, ok);
    if(f->type == GT_EQ) return gt_eq_col(COLROW(c), c >> EQ_Q, x, ok);
    if(!(c & DERIV)) return gt_fval_any(c, x, ok);
    bool o1, o2;
    double h = 1e-6 * (fabs(x) > 1 ? fabs(x) : 1);
    double d = (gt_fval_any(c - DERIV, x + h, &o1) - gt_fval_any(c - DERIV, x - h, &o2)) / (2 * h);
    *ok = o1 && o2;
    return round(d * 1e8) / 1e8 + 0.0;
}

static void table_fill(void)
{
    gt_ntx = 0;
    if(gt_tstep == 0) return;
    double span = (gt_tend - gt_tstart) / gt_tstep;
    if(!(span >= 0)) return;                    /* (NB1: NaN too) */
    /* NB1: no (int) of a huge span: it gave a negative row count (-2147483647) that passed the cap */
    int n = span >= NTABLE ? NTABLE : (int)floor(span + 1e-9) + 1;
    if(n > NTABLE) n = NTABLE;
    for(int i = 0; i < n; i++) {
        double v = gt_tstart + i * gt_tstep;
        gt_tx[i] = fabs(v) < 1e-9 * fabs(gt_tstep) ? 0 : v;
    }
    gt_ntx = n;
}

/* keep the selected cell on the screen */
static void table_view(void)
{
    int f[NCOLS], nf = table_funcs(f);
    if(gt_trow >= gt_ntx) gt_trow = gt_ntx ? gt_ntx - 1 : 0;
    if(gt_tcol > nf) gt_tcol = nf;
    if(gt_trow < gt_ttop) gt_ttop = gt_trow;
    if(gt_trow >= gt_ttop + 4) gt_ttop = gt_trow - 3;
    if(gt_ttop > gt_ntx - 4) gt_ttop = gt_ntx - 4;
    if(gt_ttop < 0) gt_ttop = 0;
    if(gt_tcol && gt_tcol - 1 < gt_tleft) gt_tleft = gt_tcol - 1;
    if(gt_tcol - 1 >= gt_tleft + 3) gt_tleft = gt_tcol - 3;
    if(gt_tleft > nf - 3) gt_tleft = nf - 3;
    if(gt_tleft < 0) gt_tleft = 0;
}


/* Readouts over the graph (the menu font, with the same white shadow) */
void gt_readout(int x, int y, uint16_t c, char const *t)
{
    os_text(FR_X + x + 1, FR_Y + y + 1, OSF_MENU, OS_WHITE, t);
    os_text(FR_X + x, FR_Y + y, OSF_MENU, c, t);
}

static bool linking;               /* GT4: Graph-Link: no tab bar, no value below */
static void table_cells(bool split);
static expr_t *line_e;                  /* V110AUDITGRAPH: the x being typed on the bottom line */
static cursor_t line_c;
static void table_screen_now(bool tabs)
{
    bool split = gt_set.with_table;          /* GT4: Table with Graph */
    if(split && gt_split_graph_on && !linking) { gt_split_screen(); return; }    /* V1APPS3: the graph window is the active one */
    work_span_t was = work_part(0, split, 2);
    if(split) gt_split_graph();
    else os_clear();
    work_whole(was);
    os_status(&img_status_list);
    work_part(split, 2, 2);
    table_cells(split);
    work_whole(was);
    if(tabs) os_tabs(&img_gt_tabs_table);
}
static void table_screen(bool tabs)         /* V200STOP */
{
    if(work_leaving) return;
    work_begin();
    work_meter(METER_LEFT);
    table_screen_now(tabs);
    work_leave(work_end());
}
/* V1APPS3: the table at the right of the active half window (draw_graph) */
void gt_split_rhs(void)
{
    drect(FR_X + GX0 + GT_SPLIT_W + 1, FR_Y + 24, FR_X + FR_W - 1, FR_Y + (gt_no_tabs ? FR_H - 1 : TABS_ROW - 1), OS_WHITE);
    table_cells(true);
}
static void table_cells(bool split)
{
    int sh = split ? 168 : 0;
    int f[NCOLS], nf = table_funcs(f);
    int cols[4], nc = 1;
    cols[0] = -1;
    for(int i = gt_tleft; i < nf && nc < (split ? 2 : 4); i++) cols[nc++] = f[i];
    int selc = gt_tcol ? gt_tcol - gt_tleft : 0;
    if(selc > 0 && selc < nc && !split) {
        if(cols[selc] & DERIV) gt_readout(0, 24, OS_BLACK, "d\xe6\xf0/d\x90");
        else gt_fn_label(COLROW(cols[selc]));
    }
    for(int c = 0; c < nc; c++) {
        int x0 = sh + 48 + 84 * c + FR_DR * c / 3, x1 = x0 + 71;
        uint16_t col = c ? gt_fcol(COLROW(cols[c])) : OS_BLACK;
        char h[8];
        if(c) snprintf(h, sizeof h, "\xE6\xF1%s%d", cols[c] & DERIV ? "'" : "", (cols[c] & ~DERIV) + 1);
        else snprintf(h, sizeof h, "\x90");
        /* GT4: r1, Xt1 / Yt1, and theta or T over the first column (the first row's kind) */
        int ty = nf ? gt_fn[COLROW(f[0])].type : GT_Y;
        if(c && gt_fn[COLROW(cols[c])].type == GT_R) snprintf(h, sizeof h, "r%d", COLROW(cols[c]) + 1);
        if(c && gt_fn[COLROW(cols[c])].type == GT_PARAM) snprintf(h, sizeof h, "%ct%d", cols[c] & YT ? 'Y' : 'X', COLROW(cols[c]) + 1);
        if(c && gt_fn[COLROW(cols[c])].type == GT_EQ) snprintf(h, sizeof h, "Eq%d", COLROW(cols[c]) + 1);
        if(!c && ty == GT_R) snprintf(h, sizeof h, "\xE6\x47");
        int nudge = !c && ty == GT_R ? -1 : 0;        /* (measured: the theta sits 1 px left of where an x would) */
        if(!c && ty == GT_PARAM) snprintf(h, sizeof h, "T");
        int w = os_text_width(OSF_MENU, h);
        os_text(FR_X + (x0 + x1 + (c ? -3 : -1) - w) / 2 + nudge, FR_Y + 48, OSF_MENU, col, h);
        drect(FR_X + x0, FR_Y + 66, FR_X + x1, FR_Y + 66, 0x001f);
    }
    char big[40] = "";
    for(int r = 0; r < 4 && gt_ttop + r < gt_ntx; r++) {
        int ri = gt_ttop + r, y = 78 + 24 * r;
        double x = gt_tx[ri];
        for(int c = 0; c < nc; c++) {
            int x0 = sh + 48 + 84 * c + FR_DR * c / 3, x1 = x0 + 71;
            work_done(r * nc + c, 4 * nc);
            bool s = (ri == gt_trow && c == selc) && !(split && gt_split_graph_on);
            char t[32];
            uint16_t col = c ? gt_fcol(COLROW(cols[c])) : OS_BLACK;
            bool ok = true;
            double v = c ? col_value(cols[c], x, &ok) : x;
            if(ok) gt_cell_text(v, t, sizeof t); else snprintf(t, sizeof t, "%s", no_value(cols[c], x));
            if(work_halted()) ok = t[0] = 0;        /* V200STOP: not worked out */
            if(s) {
                drect(FR_X + x0, FR_Y + y - 3, FR_X + x1, FR_Y + y + 17, col);
                col = OS_WHITE;
                if(ok && v != 0 && (fabs(v) < 0.01 || fabs(v) >= 1e10)) gt_x10_text(v, 20, true, big, sizeof big);     /* V110AUDITGRAPH (measured) */
                else if(ok) ev_num_text(v, 10, (char)0x87, big, sizeof big);
                else snprintf(big, sizeof big, "%s", t);
            }
            int w = os_text_width(OSF_MENU, t);
            os_text(FR_X + x1 + 1 - w, FR_Y + y, OSF_MENU, col, t);
        }
    }
    if(gt_ntx > 0) {
        /* the matrix bracket: a serif only where the table begins or ends */
        int shown = gt_ntx - gt_ttop < 4 ? gt_ntx - gt_ttop : 4;
        int last = 78 + 24 * (shown - 1) + 12;
        int first = shown == 1 ? 75 : 78;       /* (measured: a table of one row) */
        drect(FR_X + sh + 36, FR_Y + first, FR_X + sh + 36, FR_Y + last, 0x001f);
        int rb = FR_X + sh + 48 + 84 * (nc - 1) + FR_DR * (nc - 1) / 3 + 81;     /* the right bracket: 10 after the last column (V110AUDITGRAPH, measured with 1 and 2 functions) */
        /* (measured: none while more columns wait to the right) */
        bool right = gt_tleft + nc - 1 >= nf;
        if(right) drect(rb, FR_Y + first, rb, FR_Y + last, 0x001f);
        if(gt_ttop == 0) {
            drect(FR_X + sh + 36, FR_Y + first, FR_X + sh + 42, FR_Y + first, 0x001f);
            if(right) drect(rb - 6, FR_Y + first, rb, FR_Y + first, 0x001f);
        }
        if(gt_ttop + 4 >= gt_ntx) {
            drect(FR_X + sh + 36, FR_Y + last, FR_X + sh + 42, FR_Y + last, 0x001f);
            if(right) drect(rb - 6, FR_Y + last, rb, FR_Y + last, 0x001f);
        }
        /* the selected value in full, in the maths font */
        int cells = 0, len = 1;
        for(unsigned char const *q = (unsigned char const *)big; *q; q += len) { math_cell(q, &len); cells++; }
        if(!linking && !line_e) os_text(FR_X + at_right(381) - 18 * cells, FR_Y + at_bottom(168), OSF_MATH, OS_BLACK, big);
    }
    if(line_e && m2_empty(line_e)) drect(FR_X, FR_Y + at_bottom(169), FR_X + 2, FR_Y + at_bottom(190), OS_BLACK);
    else if(line_e) field_line(line_e, &line_c, 0, FR_W, at_bottom(168), at_bottom(144), at_bottom(192));
}

void gt_draw_table(void) { table_screen(true); }
static void draw_table_bare(void) { table_screen(false); }

#define NLISTS VARS_LISTS
static int tlist = -1;             /* -1: x from the range, else from this list */

void gt_table_ready(void)
{
    if(!gt_tdirty) return;
    if(tlist >= 0) {
        gt_ntx = vars_list_len(tlist);
        if(gt_ntx > NTABLE) gt_ntx = NTABLE;       /* lists run to 999 */
        if(gt_ntx) memcpy(gt_tx, vars_list_data(tlist), gt_ntx * sizeof *gt_tx);
    }
    else table_fill();
    gt_tdirty = false;
    gt_trow = gt_ttop = gt_tcol = gt_tleft = 0;
}

/* A table made from a list follows what the list holds now */
void gt_table_reload(void)
{
    if(tlist < 0) return;
    gt_tdirty = true;
    if(gt_tab == 2 || gt_points_mode) gt_table_ready();
}

static int list_pick(char const *title, int sel, void (*under)(void))
{
    static char names[NLISTS][8];
    static popitem_t it[NLISTS];
    for(int i = 0; i < NLISTS; i++) {
        snprintf(names[i], 8, "List%d", i + 1);
        /* (measured: indented for a tick on the list in use) */
        it[i] = (popitem_t){ names[i], NULL, POP_CHECK_ANY | (tlist == i && strstr(title, "Setting") ? POP_CHECK : 0) };
    }
    return popup_list(title, it, NLISTS, sel, under);
}

bool gt_table_no_data(void) { return tlist >= 0 && !vars_list_len(tlist); }

/* Table Setting > Range (measured): Start, End, Step and, from the Table tab, [Display Table].
   True when the table is to be shown. */
static bool table_range(void (*under)(void))
{
    bool pill = under == gt_draw_table;
    double val[3] = { gt_tstart, gt_tend, gt_tstep };
    int sel = 0;
    while(1) {
        static char v[3][24];
        static popitem_t it[4];
        static char const *const names[3] = { "Start", "End", "Step" };
        for(int q = 0; q < 3; q++) {
            gt_value_text(val[q], v[q], 24);
            it[q] = (popitem_t){ names[q], v[q], POP_VALUE };
        }
        it[3] = (popitem_t){ "", NULL, POP_PILL };
        gt_pill_set(3, false);
        sel = gt_form_run("Table Setting > Range", it, 3 + pill, sel, under);
        bool done = sel == 3 || sel < 0;
        if(done) {
            if(sel == 3 || val[0] != gt_tstart || val[1] != gt_tend || val[2] != gt_tstep) {
                gt_tstart = val[0]; gt_tend = val[1]; gt_tstep = val[2];
                tlist = -1;
                gt_tdirty = true;
                if(pill) gt_table_ready();
            }
            return sel == 3;
        }
        gt_form.title = "Table Setting > Range"; gt_form.it = it; gt_form.n = 3 + pill; gt_form.sel = popup_from;
        gt_form.under = under;
        char label[8];
        snprintf(label, sizeof label, "%s:", names[sel]);
        if(gt_form_edit(label, &val[sel]) && sel < 2 + pill) sel++;
    }
}

/* V110AUDITGRAPH (measured): the same list from the header's Setup and from the Table tab. A list picked comes
   back here with its name on the row; one with nothing in it is "No Data" when the Table tab is to show it, then
   the Function tab */
void gt_table_domain(void (*under)(void))
{
    int sel = 0;
    while(1) {
        char name[8] = "";
        if(tlist >= 0) snprintf(name, sizeof name, "List%d", tlist + 1);
        popitem_t const ts[2] = { { "Range", NULL, POP_CHEVRON | POP_CHECK_ANY | (tlist < 0 ? POP_CHECK : 0) },
                            { "List", tlist >= 0 ? name : NULL, POP_CHEVRON | POP_CHECK_ANY | (tlist >= 0 ? POP_CHECK : 0) } };
        sel = popup_list("Table Setting", ts, 2, sel, under);
        if(sel < 0) break;
        if(sel == 0 && tlist >= 0) { tlist = -1; gt_tdirty = true; }
        if(sel == 0 && table_range(under)) return;
        if(sel == 1) {
            int l = list_pick("Table Setting > List", tlist < 0 ? 0 : tlist, under);
            if(l >= 0 && l != tlist) { tlist = l; gt_tdirty = true; }
        }
    }
    if(under == gt_draw_table && gt_table_no_data()) {
        popitem_t const ts[2] = { { "Range", NULL, POP_CHEVRON | POP_CHECK_ANY },
                                  { "List", "List", POP_CHEVRON | POP_CHECK_ANY | POP_CHECK } };
        gt_form.title = "Table Setting"; gt_form.it = ts; gt_form.n = 2; gt_form.sel = 1; gt_form.under = under;
        popup_message("No Data", NULL, gt_behind_form);
        gt_tab = 0;
        return;
    }
    gt_table_ready();
}

/* Type a new x for the selected row (first: the key already typed, or -1: Tools > Edit). V110AUDITGRAPH (measured):
   on the bottom line, not in a box: AC empties it and it stays, BACK leaves, an error leaves what was typed */
static void table_edit_x(int first)
{
    if(gt_trow >= gt_ntx) return;
    expr_t *e = m2_new(NULL, 0, false);
    bool flat = keypad_flat, one = keypad_line;
    keypad_flat = keypad_line = true;       /* (one line, as the OS: a tall fraction went under the tab bar) */
    line_e = e;
    line_c = (cursor_t){ e, 0 };
    if(first < 0) { conic_value_expr(e, gt_tx[gt_trow]); line_c.pos = 0; }
    else keypad_type(&line_c, first);
    while(1) {
        table_view();
        gt_draw_table();
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) {
            if(m2_empty(e)) continue;
            char ascii[128];
            double v;
            m2_to_ascii(e, ascii, sizeof ascii);
            ev_value_err = 0;
            if(ev_value(ascii, &v)) { gt_tx[gt_trow] = v; break; }
            int err = ev_value_err ? ev_value_err : EV_SYNTAX;      /* (the table behind works its values out: it is lost) */
            popup_message(ev_message(err), NULL, gt_draw_table);
            /* (measured: 1/0 has the cursor before the 0) */
            if(err != EV_SYNTAX)
                while(line_c.pos > 0 && line_c.e == e && e->it[line_c.pos - 1].kind == IT_CHAR && e->it[line_c.pos - 1].code >= '0' && e->it[line_c.pos - 1].code <= '9') line_c.pos--;
            continue;
        }
        if(k == K_BACK) break;
        if(k == K_HOME) { gt_home_next = true; break; }
        if(k == K_AC) { m2_clear(e); line_c = (cursor_t){ e, 0 }; continue; }
        if(k == K_TOOLS || k == K_NEXTTAB || k == K_PREVTAB || (k == K_SETTINGS && !keypad_mod())) continue;
        if(os_extras) field_type(&line_c, k, gt_draw_table);
        else keypad_type(&line_c, k);
    }
    keypad_mod_clear();
    line_e = NULL;
    keypad_flat = flat;
    keypad_line = one;
    m2_free(e);
}

static void table_row_delete(void)
{
    if(gt_trow >= gt_ntx) return;
    memmove(gt_tx + gt_trow, gt_tx + gt_trow + 1, (gt_ntx - gt_trow - 1) * sizeof *gt_tx);
    gt_ntx--;
    if(gt_trow >= gt_ntx && gt_ntx) gt_trow = gt_ntx - 1;
}

/* AC, and Tools > Delete > Table (V110AUDITGRAPH, measured: it asks, then the Function tab) */
static bool table_delete(void)
{
    static char const *const yn[2] = { "OK", "Cancel" };
    popup_ask_title_y = 49;
    bool ok = popup_ask("Delete Table?", yn, 2, gt_draw_table) == 0;
    popup_ask_title_y = 45;
    if(ok) { gt_ntx = 0; gt_tdirty = true; }
    return ok;
}

static void table_insert(int at)
{
    if(gt_ntx >= NTABLE) return;
    memmove(gt_tx + at + 1, gt_tx + at, (gt_ntx - at) * sizeof *gt_tx);
    gt_tx[at] = gt_ntx ? gt_tx[at > gt_trow ? gt_trow : at + 1] : 0;       /* V110KEYS (measured): the lit row's x again, above or below it */
    gt_ntx++;
    gt_trow = at;
}

static void table_store(void)
{
    if(!gt_ntx) return;
    int l;
    if(!gt_store_ask("Store in List Memory", &l, gt_draw_table)) return;       /* V110KEYS (measured) */
    l--;
    double *p = malloc(gt_ntx * sizeof *p);      /* l may be the x list itself */
    if(!p) return;
    int f[NCOLS];
    table_funcs(f);
    for(int r = 0; r < gt_ntx; r++) {
        bool ok = true;
        double v = gt_tcol ? col_value(f[gt_tcol - 1], gt_tx[r], &ok) : gt_tx[r];
        p[r] = ok ? v : 0;
    }
    if(!vars_list_store(l, p, gt_ntx))
        popup_message("Memory ERROR", NULL, gt_draw_table);
    free(p);
}

/* V110FILES: Tools > CSV > Save As (CG100+'s extras only; the OS's Table has no CSV): the whole table as
   a file, as Statistics and Matrix save theirs (csvio.c: the folder list with My files lit, File Name,
   System > CSV Format's separators), every column of the table, x first, under a quoted heading row of
   letters and numbers only (X Y1 dY1dX ...: what Statistics' Load takes as sub names). A cell the table
   shows as ERROR is left empty */
static int csv_f[NCOLS], csv_nf;
static char csv_head[NCOLS + 1][9];
static char const *csv_subs[NCOLS + 1];
static bool csv_cell(int r, int c, double *v)
{
    bool ok = true;
    *v = c ? col_value(csv_f[c - 1], gt_tx[r], &ok) : gt_tx[r];
    return ok && isfinite(*v);
}
static void table_csv(void)
{
    if(!gt_ntx) return;
    csv_nf = table_funcs(csv_f);
    int ty = csv_nf ? gt_fn[COLROW(csv_f[0])].type : GT_Y;
    snprintf(csv_head[0], 9, "%s", ty == GT_R ? "theta" : ty == GT_PARAM ? "T" : "X");
    for(int c = 0; c < csv_nf; c++) {
        int k = csv_f[c], row = COLROW(k) + 1;
        char *h = csv_head[c + 1];
        if(gt_fn[COLROW(k)].type == GT_R) snprintf(h, 9, "r%d", row);
        else if(gt_fn[COLROW(k)].type == GT_PARAM) snprintf(h, 9, "%ct%d", k & YT ? 'Y' : 'X', row);
        else if(gt_fn[COLROW(k)].type == GT_EQ) snprintf(h, 9, "Eq%dY%d", row, (k >> EQ_Q) + 1);
        else if(k & DERIV) snprintf(h, 9, "dY%ddX", row);
        else snprintf(h, 9, "Y%d", row);
    }
    for(int c = 0; c <= csv_nf; c++) csv_subs[c] = csv_head[c];
    csv_save("TABLE", gt_ntx, csv_nf + 1, csv_cell, csv_subs, gt_draw_table);
}
static bool table_csv_menu(void)
{
    static popitem_t const cv[1] = { { "Save As", NULL, 0 } };
    int r = popup_list("Tools > CSV", cv, 1, 0, gt_draw_table);
    if(r < 0) return false;
    table_csv();
    return true;
}

/* Table > Tools. Returns the tab to be on afterwards. */
/* GT4: Table with Graph. Measured: Tools gains Switch Active Window (first)
   and, once the graph is drawn, Graph-Link; Switch draws the table's points
   in the half window and makes it the active one (no cell highlighted);
   there Tools is Switch Active Window, Graph-Link, View Window, Trace, Zoom,
   Sketch (Trace, Zoom and Sketch are not done here). Graph-Link: a pointer
   at the table cursor's point, UP / DOWN move both, BACK ends. */
static void graph_link(void)
{
    int f[NCOLS], nf = table_funcs(f);
    bool was = gt_split_graph_on;
    gt_split_graph_on = false;
    if(!gt_tcol) gt_tcol = 1;        /* (measured: the y cell is the one lit) */
    table_view();
    key_wait_release();
    linking = true;
    while(nf) {
        gt_no_tabs = true;
        table_screen(false);
        gt_no_tabs = false;
        bool ok = false;
        double y = 0;
        if(gt_trow < gt_ntx) {
            y = col_value(f[0], gt_tx[gt_trow], &ok);
            if(ok) gt_split_pointer(gt_tx[gt_trow], y);
        }
        gt_fn_label(COLROW(f[0]));
        char v[24], t[32];
        if(gt_trow < gt_ntx) {
            gt_num_text(gt_tx[gt_trow], v, sizeof v); snprintf(t, sizeof t, "X=%s", v);
            gt_readout(0, at_bottom(198), OS_BLACK, t);
            if(ok) { gt_num_text(y, v, sizeof v); snprintf(t, sizeof t, "Y=%s", v); gt_readout(at_mid_x(192), at_bottom(198), OS_BLACK, t); }
        }
        dupdate();
        int k = key_wait();
        if(k == K_BACK || k == K_AC || k == K_HOME || k == K_EXE) break;
        if(k == K_UP || k == K_DOWN) { gt_table_key(k); table_view(); }
    }
    linking = false;
    gt_split_graph_on = was;
}
/* V1APPS3 (measured): View Window, Trace, Zoom and Sketch work on the half window as the
   Graph tab's on the whole one (gt_split_enter): Trace and Sketch's Tangent / Normal go along
   the table's x values; afterwards the tab bar is hidden, as OK and PAGE DOWN hide it. */
static void split_behind(void) { gt_split_enter(); gt_behind_graph(); gt_split_leave(); }
static void split_behind_tool(void) { gt_split_enter(); gt_behind_tool(); gt_split_leave(); }
void gt_split_tools(void)
{
    static popitem_t const gt[6] = { { "Switch Active Window", NULL, 0 }, { "Graph-Link", NULL, 0 },
        { "View Window", NULL, 0 }, { "Trace", NULL, 0 }, { "Zoom", NULL, POP_CHEVRON }, { "Sketch", NULL, POP_CHEVRON } };
    static popitem_t const sl[11] = { { "Clear Screen", NULL, 0 }, { "Tangent Line", NULL, 0 },
        { "Normal Line", NULL, 0 }, { "Inverse", NULL, 0 }, { "Plot", NULL, 0 }, { "Line", NULL, 0 },
        { "Circle", NULL, 0 }, { "Vertical Line", NULL, 0 }, { "Horizontal Line", NULL, 0 },
        { "Pen", NULL, 0 }, { "Text", NULL, 0 } };
    gt_split_enter();
    gt_hold_graph();
    gt_split_leave();
    int t = popup_list("Tools", gt, 6, 0, split_behind);
    if(t == 0) { gt_split_graph_on = false; gt_graph_full = false; }
    if(t == 1) graph_link();
    if(t < 2) return;
    gt_split_enter();
    if(t == 2) { gt_view_window(split_behind_tool, false); gt_graph_full = true; }
    if(t == 3) { gt_trace(); gt_graph_full = true; }
    if(t == 4 && gt_zoom_menu(split_behind)) gt_graph_full = true;
    if(t == 5) {
        int s = popup_list("Tools > Sketch", sl, 11, 0, split_behind);
        if(s >= 0) {
            gt_sketch(s);
            gt_graph_full = true;
            if(s == 0) gt_nmark = 0;
        }
    }
    gt_split_leave();
}
/* a key while the half window is the active one (measured): BACK makes the table the
   active one again; the arrows, + and -, OK and PAGE DOWN / UP as on the Graph tab */
void gt_split_key(int k)
{
    if(k == K_TOOLS) { gt_split_tools(); return; }
    if(k == K_BACK) { gt_split_graph_on = false; gt_graph_full = false; return; }
    if(k == K_SHIFT || k == K_ALPHA || k == K_SETTINGS) return;
    gt_split_enter();
    gt_graph_key(k);
    gt_split_leave();
}
static int split_table_tools(void)
{
    popitem_t it[11];
    int map[11], n = 0;             /* (V200CRASH: all eleven, CSV too; it was 10) */
    it[n] = (popitem_t){ "Switch Active Window", NULL, 0 }; map[n++] = 100;
    it[n] = (popitem_t){ "Set Table Domain", NULL, 0 }; map[n++] = 0;
    it[n] = (popitem_t){ "Graph Points", NULL, 0 }; map[n++] = 101;
    it[n] = (popitem_t){ "Graph Points (Joined)", NULL, 0 }; map[n++] = 102;
    if(gt_split_pts) { it[n] = (popitem_t){ "Graph-Link", NULL, 0 }; map[n++] = 103; }
    it[n] = (popitem_t){ "View Window", NULL, 0 }; map[n++] = 3;
    it[n] = (popitem_t){ "Row", NULL, POP_CHEVRON }; map[n++] = 4;
    it[n] = (popitem_t){ "Edit", NULL, 0 }; map[n++] = 5;
    it[n] = (popitem_t){ "Store List", NULL, 0 }; map[n++] = 6;
    it[n] = (popitem_t){ "Delete", NULL, POP_CHEVRON }; map[n++] = 7;
    if(os_extras) { it[n] = (popitem_t){ "CSV", NULL, POP_CHEVRON }; map[n++] = 8; }   /* V110FILES */
    int t = popup_list("Tools", it, n, 0, gt_draw_table);
    if(t < 0) return -1;
    t = map[t];
    if(t == 100) { if(!gt_split_pts) gt_split_pts = 1; gt_split_graph_on = true; return -2; }
    if(t == 101 || t == 102) {
        if(gt_view_window(gt_draw_table, true)) { gt_split_pts = t - 100; gt_split_graph_on = true; }
        return -2;
    }
    if(t == 103) { graph_link(); return -2; }
    return t;
}

int gt_table_tools(void)
{
    static popitem_t const tt[9] = { { "Set Table Domain", NULL, 0 }, { "Graph Points", NULL, 0 },
        { "Graph Points (Joined)", NULL, 0 }, { "View Window", NULL, 0 }, { "Row", NULL, POP_CHEVRON },
        { "Edit", NULL, 0 }, { "Store List", NULL, 0 }, { "Delete", NULL, POP_CHEVRON },
        { "CSV", NULL, POP_CHEVRON } };     /* V110FILES: CSV, extras only */
    int t = 0;
    if(gt_set.with_table) {                 /* GT4 */
        t = split_table_tools();
        if(t == -2) return 2;
        if(t < 0) return 2;
        goto picked;
    }
again:      /* BACK in the Row or Delete list comes back to Tools (measured) */
    t = popup_list("Tools", tt, 8 + os_extras, t, gt_draw_table);
picked:
    if(t == 0) { gt_table_domain(gt_draw_table); return gt_tab; }
    if(t == 1 || t == 2) {
        if(gt_view_window(draw_table_bare, true)) { gt_points_mode = t; return 1; }
    }
    if(t == 3) gt_view_window(gt_draw_table, false);
    if(t == 4) {
        static popitem_t const rw[2] = { { "Insert", NULL, 0 }, { "Add", NULL, 0 } };
        int r = popup_list("Tools > Row", rw, 2, 0, gt_draw_table);
        if(r < 0) goto again;
        if(r == 0) table_insert(gt_trow);
        if(r == 1) table_insert(gt_ntx ? gt_trow + 1 : 0);
    }
    if(t == 5 && !gt_tcol) table_edit_x(-1);
    if(t == 6) table_store();
    if(t == 7) {
        static popitem_t const dl[2] = { { "Row", NULL, 0 }, { "Table", NULL, 0 } };
        int r = popup_list("Tools > Delete", dl, 2, 0, gt_draw_table);
        if(r < 0) goto again;
        if(r == 0 && gt_ntx > 1) { table_row_delete(); return 2; }
        if(r == 1) return gt_ntx && !table_delete() ? 2 : 0;
    }
    if(t == 8 && !table_csv_menu()) {
        if(gt_set.with_table) return 2;
        goto again;                 /* (BACK in CSV: Tools again, as Row and Delete) */
    }
    table_view();
    return 2;
}

void gt_table_key(int k)
{
    int f[NCOLS], nf = table_funcs(f);
    if(k == K_DOWN && gt_ntx) gt_trow = list_step(k, gt_trow, gt_ntx);
    if(k == K_UP && gt_ntx) gt_trow = list_step(k, gt_trow, gt_ntx);
    if(k == K_RIGHT && gt_tcol < nf) gt_tcol++;
    if(k == K_LEFT && gt_tcol > 0) gt_tcol--;
    /* PGDOWN: to the last row on show, then a screen at a time */
    if(k == K_PGDOWN) {
        if(gt_trow < gt_ttop + 3) gt_trow = gt_ttop + 3;
        else { gt_trow += 4; gt_ttop += 4; }
        if(gt_trow > gt_ntx - 1) gt_trow = gt_ntx ? gt_ntx - 1 : 0;
    }
    if(k == K_PGUP) {
        if(gt_trow > gt_ttop) gt_trow = gt_ttop;
        else { gt_trow -= 4; gt_ttop -= 4; }
        if(gt_trow < 0) gt_trow = 0;
    }
    page_on(k, gt_trow, gt_ntx);        /* V200HOLD */
    /* V110AUDITGRAPH (measured): EXE and OK open the View Window with [Draw] (the points), AC asks to delete the
       table, DEL deletes the row; on an x every key that types starts a new one */
    if(!linking && (k == K_EXE || k == K_OK)) {
        keypad_mod_clear();
        if(gt_set.with_table) { gt_split_pts = 1; gt_split_graph_on = true; }       /* (at once there: no View Window) */
        else if(gt_view_window(gt_draw_table, true)) { gt_points_mode = 1; gt_tab = 1; }
        return;
    }
    if(k == K_AC && gt_ntx) { keypad_mod_clear(); if(table_delete()) gt_tab = 0; return; }
    if(k == K_DEL && !keypad_mod()) { if(gt_ntx > 1) table_row_delete(); return; }
    if(gt_tcol == 0) {
        int t = popup_value_key(k);
        if(t < 0) return;
        if(t && (k != K_XTT || keypad_mod())) table_edit_x(k);
    }
    keypad_mod_clear();
    table_view();
}

/* only Equation rows that give no column (x^2=4, 1<y<3) */
static bool eq_alone(void)
{
    int n = 0;
    double ys[EQ_COLS];
    for(int i = 0; i < gt_nfn && os_extras; i++) if(gt_fn[i].on && !m2_empty(gt_fn[i].e)) {
        if(gt_fn[i].type != GT_EQ || gt_eq_ys(i, 1, ys, EQ_COLS) >= 0) return false;
        n++;
    }
    return n > 0;
}
/* GT4: a row that is on and cannot be tabled: an X= row, or a y= row with a
   domain or a family (measured: "Invalid Graph Type", then the Function tab) */
/* UX6: with Error Reasons (extras), the row the Table cannot show; NULL otherwise */
char const *gt_table_invalid_why(void)
{
    static char t[40];
    if(!os_extras) return NULL;
    if(eq_alone()) return "It has no y for a table";       /* CRITGRAPHFIX: said always: Casio's three words are about other types */
    if(!set_reasons) return NULL;
    for(int i = 0; i < gt_nfn; i++) {
        if(!gt_fn[i].on || m2_empty(gt_fn[i].e)) continue;
        if(gt_fn[i].type == GT_X || (gt_fn[i].type == GT_Y && gt_has_form(i))) {
            snprintf(t, sizeof t, "Table: turn row %d off", i + 1);
            return t;
        }
    }
    return NULL;
}

bool gt_table_invalid(void)
{
    /* CRITGRAPHFIX (+ on): equations with no y (x^2=4) alone: a table of x and nothing beside it; with a row that has one, that row's */
    if(eq_alone()) return true;
    for(int i = 0; i < gt_nfn; i++) {
        if(!gt_fn[i].on || m2_empty(gt_fn[i].e)) continue;
        if(gt_fn[i].type == GT_X) return true;
        if(gt_fn[i].type == GT_Y && gt_has_form(i)) return true;
    }
    return false;
}

//--- EACT3: an eActivity card's table (gt_func.c gt_live) ---------------------------------
#include "eact_live.h"
int gt_live_cols(int *out, int max)
{
    int f[NCOLS], n = table_funcs(f);
    if(n > max) n = max;
    memcpy(out, f, n * sizeof *f);
    return n;
}
/* column c of the card's: col, or x (-1) */
void gt_live_col(livecard_t *l, int c, int col)
{
    if(col < 0) {
        int const t = tlist;
        tlist = -1;                 /* (Table Setting's List is the app's, not the strip's) */
        gt_tdirty = true;
        table_fill();
        tlist = t;
        l->n = (int16_t)(gt_ntx < LIVE_ROWS ? gt_ntx : LIVE_ROWS);
        l->more = (int16_t)(gt_ntx - l->n);
    }
    int const row = col < 0 ? 0 : COLROW(col), ty = gt_fn[row].type;
    if(col < 0) {
        int f[NCOLS], n = table_funcs(f), t0 = n ? gt_fn[COLROW(f[0])].type : GT_Y;
        snprintf(l->head[c], sizeof l->head[c], "%s", t0 == GT_R ? "\xE6\x47" : t0 == GT_PARAM ? "T" : "\x90");
    }
    else if(ty == GT_R) snprintf(l->head[c], sizeof l->head[c], "r%d", row + 1);
    else if(ty == GT_PARAM) snprintf(l->head[c], sizeof l->head[c], "%ct%d", col & YT ? 'Y' : 'X', row + 1);
    else if(ty == GT_EQ) snprintf(l->head[c], sizeof l->head[c], "Eq%d", row + 1);
    else snprintf(l->head[c], sizeof l->head[c], "y%s%d", col & DERIV ? "'" : "", row + 1);
    l->ccol[c] = col < 0 ? OS_BLACK : gt_fcol(row);
    for(int r = 0; r < l->n; r++) {
        bool ok = true;
        double v = col < 0 ? gt_tx[r] : col_value(col, gt_tx[r], &ok);
        if(ok) gt_cell_text(v, l->cell[r][c], sizeof l->cell[r][c]);
        else snprintf(l->cell[r][c], sizeof l->cell[r][c], "%s", no_value(col, gt_tx[r]));
    }
    gt_tdirty = true;               /* (the app's own table is filled again) */
}
