/* CG100+: Discrete, the simplex tableau (dm_simplex.h). Laid out as AQA does: the objective in the first row, the value in the last column. */
#include "dm_simplex.h"

static char *big_text(rat_t m, rat_t c)              /* "3M - 5" */
{
    static char t[4][60];
    static int k;
    char *o = t[k++ & 3];
    if(!m.n) { snprintf(o, 60, "%s", rat_str(c)); return o; }
    rat_t a = m;
    if(a.n < 0) a.n = -a.n;
    int n = a.n == 1 && a.d == 1 ? snprintf(o, 60, "%sM", m.n < 0 ? "-" : "") : snprintf(o, 60, "%sM", rat_str(m));
    if(c.n) { rat_t b = c; if(b.n < 0) b.n = -b.n; snprintf(o + n, 60 - n, "%s%s", c.n < 0 ? "-" : "+", rat_str(b)); }
    return o;
}
static bool shown(tab_t const *t, int c) { return !t->art[c] || t->phase1 || t->bigm; }
void sx_show(tab_t const *t, int pr, int pc)
{
    int cols = 2;
    for(int c = 0; c < t->n; c++) cols += shown(t, c);
    bool ratio = pc >= 0;
    cs_tab(cols + ratio);
    cs_cell(" "); cs_cell("%s", t->p);
    for(int c = 0; c < t->n - 1; c++) if(shown(t, c)) cs_cell("%s", t->cn[c]);
    cs_cell("value");
    if(ratio) cs_cell("Ratio");
    for(int r = t->phase1 ? -1 : 0; r < t->m; r++) {
        if(r < 0) cs_cell("I"); else cs_cell("R%d", r + 1);
        cs_cell("%d", r == 0);
        for(int c = 0; c < t->n; c++) if(shown(t, c)) {
            char const *s = r < 0 ? rat_str(t->big[c]) : !r && t->bigm ? big_text(t->big[c], t->a[0][c]) : rat_str(t->a[r][c]);
            if(r == pr && c == pc && r >= 0) cs_cell("[%s]", s); else cs_cell("%s", s);
        }
        if(ratio) { if(r > 0 && t->a[r][pc].n > 0) cs_cell("%s", rat_str(rat_div(t->a[r][t->n - 1], t->a[r][pc]))); else cs_cell(" "); }
    }
    cs_tab_end();
}
/* less than nothing in the objective row? the artificial part first */
static int obj_cmp(tab_t const *t, int a, int b)
{
    if(t->phase1) return rat_cmp(t->big[a], t->big[b]);
    int c = t->bigm ? rat_cmp(t->big[a], t->big[b]) : 0;
    return c ? c : rat_cmp(t->a[0][a], t->a[0][b]);
}
static bool obj_neg(tab_t const *t, int c)
{
    if(t->phase1) return t->big[c].n < 0;
    if(t->bigm && t->big[c].n) return t->big[c].n < 0;
    return t->a[0][c].n < 0;
}
bool sx_pivot(tab_t const *t, int *pr, int *pc, bool bland)
{
    *pr = *pc = -1;
    for(int c = 0; c < t->n - 1; c++) if((!t->art[c] || t->phase1 || t->bigm) && obj_neg(t, c) && (*pc < 0 || (!bland && obj_cmp(t, c, *pc) < 0))) *pc = c;
    if(*pc < 0) return false;
    rat_t best = { 0, 1 };
    for(int r = 1; r < t->m; r++) if(t->a[r][*pc].n > 0) {
        rat_t q = rat_div(t->a[r][t->n - 1], t->a[r][*pc]);
        int c = *pr < 0 ? -1 : rat_cmp(q, best);
        if(c < 0 || (!c && (bland ? t->basis[r] < t->basis[*pr] : t->art[t->basis[r]] && !t->art[t->basis[*pr]]))) { best = q; *pr = r; }
    }
    return *pr >= 0;
}
static void row_op(char const *name, char const *less, rat_t k)
{
    if(!k.n) return;
    rat_t a = k;
    if(a.n < 0) a.n = -a.n;
    bool one = a.n == 1 && a.d == 1;
    cs_say("%s %s %s%snew %s", name, k.n < 0 ? "+" : "-", one ? "" : rat_str(a), one ? "" : " x ", less);
}
void sx_turn(tab_t *t, int pr, int pc, bool say)
{
    char pn[8], rn[12];
    snprintf(pn, sizeof pn, "R%d", pr + 1);
    rat_t v = t->a[pr][pc];
    if(say) {
        cs_say("Pivot column %s: the most negative in the %s row. Pivot row R%d: the least ratio. Pivot %s", t->cn[pc], t->phase1 ? "I" : t->p, pr + 1, rat_str(v));
        if(v.n == 1 && v.d == 1) cs_say("new R%d = R%d", pr + 1, pr + 1); else cs_say("new R%d = R%d / %s", pr + 1, pr + 1, v.d == 1 && v.n > 0 ? rat_str(v) : "pivot");
    }
    for(int c = 0; c < t->n; c++) t->a[pr][c] = rat_div(t->a[pr][c], v);
    for(int r = 0; r < t->m; r++) if(r != pr) {
        rat_t k = t->a[r][pc];
        if(!k.n) continue;
        snprintf(rn, sizeof rn, "R%d", r + 1);
        if(say && (r || !t->bigm || !t->big[pc].n)) row_op(rn, pn, k);
        for(int c = 0; c < t->n; c++) t->a[r][c] = rat_sub(t->a[r][c], rat_mul(k, t->a[pr][c]));
    }
    rat_t k = t->big[pc];
    if(k.n) {
        if(say && t->phase1) row_op("I", pn, k);
        if(say && t->bigm) cs_say("R1 - (%s) x new R%d", big_text(k, (rat_t){ 0, 1 }), pr + 1);
        for(int c = 0; c < t->n; c++) t->big[c] = rat_sub(t->big[c], rat_mul(k, t->a[pr][c]));
    }
    t->basis[pr] = pc;
    t->step++;
}
rat_t sx_var(tab_t const *t, int c)
{
    for(int r = 1; r < t->m; r++) if(t->basis[r] == c) return t->a[r][t->n - 1];
    return (rat_t){ 0, 1 };
}
int sx_run(tab_t *t, bool say)
{
    int pr, pc;
    for(int k = 0; k < 60; k++) {
        bool go = sx_pivot(t, &pr, &pc, k >= 25);
        if(rat_lost) return 3;
        if(say) { cs_note(t->step ? "Tableau %d" : "Initial tableau", t->step + 1); sx_show(t, pr, go ? pc : -1); }
        if(!go && pc >= 0) return 1;
        if(!go) {
            if(!t->phase1 && !t->bigm) return 0;
            rat_t left = { 0, 1 };                      /* what the artificial variables still are */
            for(int r = 1; r < t->m; r++) if(t->art[t->basis[r]]) left = rat_add(left, t->a[r][t->n - 1]);
            if(left.n) return 2;
            if(t->bigm) return 0;
            /* one at 0 that is still in: turned out, or its row says nothing */
            for(int r = 1; r < t->m; r++) if(t->art[t->basis[r]]) for(int c = 0; c < t->n - 1; c++) if(!t->art[c] && t->a[r][c].n) { sx_turn(t, r, c, false); break; }
            t->phase1 = false;
            if(say) cs_note("I = 0: a feasible solution. Second stage: without row I and the artificial variables");
            continue;
        }
        sx_turn(t, pr, pc, say);
    }
    return 3;
}
