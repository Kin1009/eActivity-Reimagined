/* CG100+: Discrete, linear programming (dm.h; 7367 section DD): the graphical method with its feasible region, the simplex algorithm, a tableau read. */
#include "dm_simplex.h"

cs_sheet_t const dm_lp_sheet = { "Objective, constraints", SH_LP, SK_ROWS, 11, 6, "Nx|Ny|Nz|Nw|SSign|NValue", "row", "rows", "P=|#" };
static cs_sheet_t const s_tab = { "Tableau", SH_TAB, SK_GRID, 8, 13, "R1|P", "row", "rows", NULL };
static char const vn[4][2] = { "x", "y", "z", "w" };

typedef struct { int n, m; rat_t c[4], a[10][4], b[10]; int sign[10]; } lp_t;       /* sign: 1 <=, 2 >=, 3 = */
static bool read_lp(lp_t *l, int most)
{
    int nr, nc;
    cs_size(&dm_lp_sheet, &nr, &nc);
    if(!nr) return cs_err("Fill in the table", "Row P: the objective. Then the constraints");
    static char t[32];
    for(int c = 0; c < 4; c++) {
        char const *s = cs_cellat(&dm_lp_sheet, 0, c);
        if(!rat_read(s, &l->c[c])) return cs_err("P: not a number", s);
        for(int r = 0; r < nr; r++) if(cs_cellat(&dm_lp_sheet, r, c)[0]) l->n = c + 1;
    }
    if(!l->n) return cs_err("Fill in the numbers before x, y", NULL);
    if(l->n > most) return cs_err("The graph has only x and y", "More letters: Simplex");
    if(l->n < 2) l->n = 2;
    for(int r = 1; r < nr; r++) {
        bool any = false;
        for(int c = 0; c < 4; c++) {
            char const *s = cs_cellat(&dm_lp_sheet, r, c);
            any |= s[0] != 0;
            snprintf(t, sizeof t, "Constraint %d: not a number", r);
            if(!rat_read(s, &l->a[l->m][c])) return cs_err(t, s);
        }
        char const *v = cs_cellat(&dm_lp_sheet, r, 5);
        if(!any && !v[0]) continue;
        snprintf(t, sizeof t, "Constraint %d:", r);
        if(!any) return cs_err(t, "no x, y, z or w in it");
        if(!v[0] || !rat_read(v, &l->b[l->m])) return cs_err(t, "Value: a number");
        char s = cs_cellat(&dm_lp_sheet, r, 4)[0];
        l->sign[l->m++] = s == '2' ? 2 : s == '3' ? 3 : 1;
    }
    if(!l->m) return cs_err("No constraints typed yet", "The rows under P");
    return true;
}
static char *side(rat_t const *a, int n)             /* "2x + 3y" */
{
    static char t[4][90];
    static int k;
    char *o = t[k++ & 3];
    int z = 0;
    o[0] = 0;
    for(int i = 0; i < n; i++) if(a[i].n) {
        rat_t b = a[i];
        if(b.n < 0) b.n = -b.n;
        z += snprintf(o + z, 90 - z, "%s%s%s%s", !z ? a[i].n < 0 ? "-" : "" : a[i].n < 0 ? " - " : " + ", b.d == 1 && b.n != 1 ? rat_str(b) : b.d != 1 ? "(" : "", b.d != 1 ? rat_str(b) : "", b.d != 1 ? ")" : "");
        z += snprintf(o + z, 90 - z, "%s", vn[i]);
    }
    if(!z) snprintf(o, 90, "0");
    return o;
}
static char const *sg(int s) { return s == 2 ? CS_GE : s == 3 ? "=" : CS_LE; }

//--- Two variables: the graph -------------------------------------------------------------------------

typedef struct { rat_t x, y; int i, j; } pt_t;
#define FAR 100000
static cs_field_t const f_graph[] = { { "Find", CF_CHOICE, "Maximum|Minimum", "0" }, { "P and rules:", CF_SHEET, NULL, "", &dm_lp_sheet }, { "x, y are:", CF_CHOICE, "0 or more|whole numbers|any numbers", "0" } };
static bool inside(lp_t const *l, rat_t x, rat_t y)
{
    for(int k = 0; k < l->m; k++) { int c = rat_cmp(rat_add(rat_mul(l->a[k][0], x), rat_mul(l->a[k][1], y)), l->b[k]); if(l->sign[k] == 1 ? c > 0 : l->sign[k] == 2 ? c < 0 : c) return false; }
    return true;
}
static double num(rat_t a) { return (double)a.n / (double)a.d; }
static bool far(pt_t const *p) { return num(p->x) >= FAR || num(p->x) <= -FAR || num(p->y) >= FAR || num(p->y) <= -FAR; }
static int fl(double v) { int i = (int)v; return i > v ? i - 1 : i; }
static bool run_graph(void)
{
    lp_t *l = cs_mem((int)sizeof *l);
    pt_t *p = cs_mem(40 * (int)sizeof *p);
    rat_lost = false;
    if(!l || !p || !read_lp(l, 2)) return false;
    int how = cs_opt(2), sign = cs_opt(0) ? -1 : 1, typed = l->m, np = 0;
    /* the axes, and a box far out: a corner on it means the region does not end there */
    rat_t A[20][2], B[20];
    int m = 0;
    #define LINE(a_, b_, c_) do { A[m][0] = (a_); A[m][1] = (b_); B[m++] = (c_); } while(0)
    for(int i = 0; i < typed; i++) LINE(l->a[i][0], l->a[i][1], l->b[i]);
    rat_t o = { 0, 1 }, u = { 1, 1 };
    if(how != 2) { LINE(u, o, o); LINE(o, u, o); }
    int real = m;
    rat_t lo = how == 2 ? (rat_t){ -FAR, 1 } : o, hi = { FAR, 1 };
    LINE(u, o, hi); LINE(o, u, hi);
    if(how == 2) { LINE(u, o, lo); LINE(o, u, lo); }
    #define IN(x_, y_) (rat_cmp(x_, lo) >= 0 && rat_cmp(y_, lo) >= 0 && rat_cmp(x_, hi) <= 0 && rat_cmp(y_, hi) <= 0 && inside(l, x_, y_))
    for(int i = 0; i < m; i++) for(int j = i + 1; j < m; j++) {
        rat_t d = rat_sub(rat_mul(A[i][0], A[j][1]), rat_mul(A[j][0], A[i][1]));
        if(!d.n) continue;
        rat_t x = rat_div(rat_sub(rat_mul(B[i], A[j][1]), rat_mul(B[j], A[i][1])), d), y = rat_div(rat_sub(rat_mul(A[i][0], B[j]), rat_mul(A[j][0], B[i])), d);
        if(!IN(x, y)) continue;
        bool had = false;
        for(int k = 0; k < np; k++) had |= !rat_cmp(p[k].x, x) && !rat_cmp(p[k].y, y);
        if(!had && np < 40) p[np++] = (pt_t){ x, y, i, j };
    }
    if(rat_lost) return cs_err("The numbers are too long", NULL);
    char const *obj = side(l->c, 2);
    if(!np) {
        cs_answer("There is no feasible region");
        cs_working();
        cs_say("No point satisfies all of these at once:");
        for(int i = 0; i < typed; i++) cs_say("%s %s %s", side(l->a[i], 2), sg(l->sign[i]), rat_str(l->b[i]));
        return true;
    }
    /* round the middle, in order */
    double mx = 0, my = 0;
    for(int i = 0; i < np; i++) { mx += num(p[i].x) / np; my += num(p[i].y) / np; }
    #define HALF(q) (num((q).y) - my > 0 || (num((q).y) == my && num((q).x) > mx) ? 0 : 1)
    for(int i = 1; i < np; i++) for(int j = i; j; j--) {
        pt_t a = p[j - 1], b = p[j];
        double cr = (num(a.x) - mx) * (num(b.y) - my) - (num(b.x) - mx) * (num(a.y) - my);
        if(HALF(a) < HALF(b) || (HALF(a) == HALF(b) && cr >= 0)) break;
        p[j - 1] = b; p[j] = a;
    }
    int best = -1, ties = 0, open = 0;
    #define P_AT(x_, y_) rat_add(rat_mul(l->c[0], x_), rat_mul(l->c[1], y_))
    rat_t bp = o;
    for(int i = 0; i < np; i++) {
        rat_t v = P_AT(p[i].x, p[i].y);
        int c = best < 0 ? 1 : sign * rat_cmp(v, bp);
        if(c > 0 || (!c && far(&p[best]) && !far(&p[i]))) { ties = c > 0 ? 0 : ties; best = i; bp = v; }
        open += far(&p[i]);
    }
    for(int i = 0; i < np; i++) if(i != best && !rat_cmp(P_AT(p[i].x, p[i].y), bp)) ties++;
    bool none = far(&p[best]);                  /* it grows without end */
    rat_t ix = o, iy = o, ip = o;
    bool gotint = false;
    if(how == 1 && !none) {
        double a = 1e9, b = -1e9;
        for(int i = 0; i < np; i++) { double v = num(p[i].x); if(v < a) a = v; if(v > b) b = v; }
        if(b > a + 5000) b = a + 5000;
        for(long x = -fl(-a); x <= fl(b); x++) {              /* for each whole x the least and the greatest y */
            double y0 = 0, y1 = FAR;
            bool ok = true;
            for(int k = 0; k < typed; k++) {
                double c = num(l->a[k][1]), r = num(l->b[k]) - num(l->a[k][0]) * (double)x;
                if(c == 0) { rat_t e = rat_sub(rat_mul(l->a[k][0], (rat_t){ x, 1 }), l->b[k]); if(l->sign[k] == 1 ? e.n > 0 : l->sign[k] == 2 ? e.n < 0 : e.n) ok = false; continue; }
                r /= c;
                bool le = (l->sign[k] == 1) == (c > 0);
                if(l->sign[k] == 3 || le) { if(r < y1) y1 = r; }
                if(l->sign[k] == 3 || !le) { if(r > y0) y0 = r; }
            }
            if(!ok || y0 > y1 + 1.5) continue;
            for(int e = 0; e < 2; e++) for(int d = -1; d < 2; d++) {
                rat_t xx = { x, 1 }, yy = { (e ? fl(y1) : -fl(-y0)) + d, 1 };
                if(yy.n < 0 || !inside(l, xx, yy)) continue;
                rat_t v = P_AT(xx, yy);
                if(!gotint || sign * rat_cmp(v, ip) > 0) { gotint = true; ix = xx; iy = yy; ip = v; }
            }
        }
    }
    if(none) cs_answer("P has no %s: the region goes on for ever", sign > 0 ? "maximum" : "minimum");
    else if(how == 1 && !gotint) cs_answer("No whole numbers fit");
    else if(how == 1) { cs_answer("%s P = %s", sign > 0 ? "Maximum" : "Minimum", rat_str(ip)); cs_answer("at x = %s, y = %s", rat_str(ix), rat_str(iy)); }
    else { cs_answer("%s P = %s", sign > 0 ? "Maximum" : "Minimum", rat_str(bp)); cs_answer("at x = %s, y = %s", rat_str(p[best].x), rat_str(p[best].y)); }
    /* the picture: scaled to the corners and, where they are near, to where the lines meet the axes */
    double X = 0, Y = 0, X0 = 0, Y0 = 0;
    for(int i = 0; i < np; i++) if(!far(&p[i])) { double a = num(p[i].x), b = num(p[i].y); if(a > X) X = a; if(b > Y) Y = b; if(a < X0) X0 = a; if(b < Y0) Y0 = b; }
    double cx = X > 0 ? X : 1, cy = Y > 0 ? Y : 1;
    for(int i = 0; i < typed; i++) {
        double a = num(A[i][0]), b = num(A[i][1]), c = num(B[i]);
        if(a != 0 && c / a > X && (c / a < 2.2 * cx || open)) X = c / a;
        if(b != 0 && c / b > Y && (c / b < 2.2 * cy || open)) Y = c / b;
    }
    if(X <= X0) X = X0 + 1;
    if(Y <= Y0) Y = Y0 + 1;
    X += (X - X0) * 0.08; Y += (Y - Y0) * 0.08;
    enum { GX = 40, GW = 316, GH = 146 };
    #define SX(v) (GX + (int)(((v) - X0) * GW / (X - X0) + 0.5))
    #define SY(v) (4 + GH - (int)(((v) - Y0) * GH / (Y - Y0) + 0.5))
    cs_pic(GH + 24);
    for(int s = 0; s <= GW; s += 2) {                    /* the feasible region, column by column */
        double x = X0 + (X - X0) * s / GW, y0 = Y0, y1 = Y;
        bool ok = true;
        for(int k = 0; k < typed && ok; k++) {
            double a = num(l->a[k][0]), b = num(l->a[k][1]), c = num(l->b[k]);
            if(l->sign[k] == 3) { ok = false; break; }
            if(b == 0) { if(l->sign[k] == 1 ? a * x > c : a * x < c) ok = false; continue; }
            double r = (c - a * x) / b;
            if((l->sign[k] == 1) == (b > 0)) { if(r < y1) y1 = r; } else if(r > y0) y0 = r;
        }
        if(ok && y1 > y0) cs_prect(GX + s, SY(y1), GX + s + 1, SY(y0), PC_FILL);
    }
    #define CLIP(a_, b_, c_, col_, tag_) do { double qx[2], qy[2]; int q_ = 0; double e_[4][2]; int ne_ = 0; \
        if((b_) != 0) { e_[ne_][0] = X0; e_[ne_++][1] = ((c_) - (a_) * X0) / (b_); e_[ne_][0] = X; e_[ne_++][1] = ((c_) - (a_) * X) / (b_); } \
        if((a_) != 0) { e_[ne_][1] = Y0; e_[ne_++][0] = ((c_) - (b_) * Y0) / (a_); e_[ne_][1] = Y; e_[ne_++][0] = ((c_) - (b_) * Y) / (a_); } \
        for(int z_ = 0; z_ < ne_ && q_ < 2; z_++) if(e_[z_][0] >= X0 - 1e-9 && e_[z_][0] <= X + 1e-9 && e_[z_][1] >= Y0 - 1e-9 && e_[z_][1] <= Y + 1e-9 \
            && (!q_ || e_[z_][0] - qx[0] > (X - X0) * 1e-6 || qx[0] - e_[z_][0] > (X - X0) * 1e-6 || e_[z_][1] - qy[0] > (Y - Y0) * 1e-6 || qy[0] - e_[z_][1] > (Y - Y0) * 1e-6)) { qx[q_] = e_[z_][0]; qy[q_++] = e_[z_][1]; } \
        if(q_ == 2) { cs_pline(SX(qx[0]), SY(qy[0]), SX(qx[1]), SY(qy[1]), col_); if(tag_) { int w_ = qy[0] > qy[1] ? 0 : 1, tx_ = SX(qx[w_]) + 3, ty_ = SY(qy[w_]) + 1; if(tx_ > GX + GW - 10) tx_ -= 16; cs_ptext(tx_, ty_, PC_BLUE, "%d", tag_); } } } while(0)
    for(int i = 0; i < typed; i++) { double a = num(A[i][0]), b = num(A[i][1]), c = num(B[i]); CLIP(a, b, c, PC_BLACK, i + 1); }
    if(!none) { double a = num(l->c[0]), b = num(l->c[1]), c = how == 1 && gotint ? num(ip) : num(bp); CLIP(a, b, c, PC_RED, 0); }
    cs_pline(GX, 4, GX, 4 + GH, PC_BLACK);
    cs_pline(GX, 4 + GH, GX + GW, 4 + GH, PC_BLACK);
    static double const st[] = { 0.1, 0.2, 0.5, 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000 };
    for(int ax = 0; ax < 2; ax++) {
        double a = ax ? Y0 : X0, b = ax ? Y : X, s = st[17];
        for(int i = 17; i >= 0; i--) if((b - a) / st[i] <= (ax ? 5 : 6)) s = st[i];
        for(int i = -fl(-a / s); i * s <= b; i++) {
            char t[16];
            snprintf(t, sizeof t, "%.4g", i * s);
            if(ax) { cs_pline(GX - 3, SY(i * s), GX, SY(i * s), PC_BLACK); if(i || X0 < 0) cs_ptext(GX - 5 - 10 * (int)strlen(t), SY(i * s) - 8, PC_BLACK, "%s", t); }
            else { cs_pline(SX(i * s), GH + 4, SX(i * s), GH + 7, PC_BLACK); if(SX(i * s) + 5 * (int)strlen(t) < 366) cs_ptext(SX(i * s) - 5 * (int)strlen(t), GH + 7, PC_BLACK, "%s", t); }
        }
    }
    for(int i = 0; i < np; i++) if(!far(&p[i])) { int x = SX(num(p[i].x)), y = SY(num(p[i].y)); cs_prect(x - 2, y - 2, x + 2, y + 2, i == best && how != 1 ? PC_RED : PC_BLACK); }
    if(how == 1 && gotint) { int x = SX(num(ix)), y = SY(num(iy)); cs_prect(x - 2, y - 2, x + 2, y + 2, PC_RED); }
    cs_pic_end();
    cs_note("Shaded: the feasible region. Red: P at its %s", sign > 0 ? "maximum" : "minimum");
    cs_working();
    cs_say("%s P = %s", sign > 0 ? "Maximise" : "Minimise", obj);
    cs_say("subject to");
    for(int i = 0; i < typed; i++) {
        rat_t const *a = l->a[i];
        char w[80] = "";
        int k = 0;
        if(a[0].n && a[1].n && l->b[i].n) CS_APP(w, k, "   through (%s, 0), (0, %s)", rat_str(rat_div(l->b[i], a[0])), rat_str(rat_div(l->b[i], a[1])));
        cs_say("%d: %s %s %s%s", i + 1, side(a, 2), sg(l->sign[i]), rat_str(l->b[i]), w);
    }
    if(how != 2) cs_say("x " CS_GE " 0, y " CS_GE " 0%s", how == 1 ? ", whole numbers" : "");
    cs_note("P at each corner of the region");
    cs_tab(3);
    cs_cell("Corner"); cs_cell("Where"); cs_cell("P");
    for(int i = 0; i < np; i++) {
        if(far(&p[i])) continue;
        char w[2][10];
        for(int k = 0; k < 2; k++) { int j = k ? p[i].j : p[i].i; if(j < typed) snprintf(w[k], 10, "%d", j + 1); else snprintf(w[k], 10, "%s", j == typed ? "x=0" : "y=0"); }
        cs_cell("(%s, %s)", rat_str(p[i].x), rat_str(p[i].y)); cs_cell("%s and %s", w[0], w[1]); cs_cell("%s%s", rat_str(P_AT(p[i].x, p[i].y)), i == best && !none ? sign > 0 ? "  greatest" : "  least" : "");
    }
    cs_tab_end();
    (void)real;
    if(open) cs_say("The region is not closed: it goes on for ever on one side");
    if(ties && !none) cs_say("Two corners have it: every point of the edge between them is as good");
    cs_note("Or the objective line %s = k, moved %s without turning: the last point of the region it touches", obj, sign > 0 ? "to make k larger" : "to make k smaller");
    if(how == 1 && !none && gotint) {
        cs_note("Whole numbers");
        if(!rat_cmp(ip, bp)) cs_say("The corner's x and y are whole already, or another point is as good");
        else cs_say("The best corner, P = %s, is not at whole numbers. Of the points of the region with whole x and y near it, (%s, %s) is best: P = %s", rat_str(bp), rat_str(ix), rat_str(iy), rat_str(ip));
    }
    if(rat_lost) return cs_err("The numbers are too long", NULL);
    return true;
}

//--- Simplex ------------------------------------------------------------------------------------------

static cs_field_t const f_simplex[] = { { "Find", CF_CHOICE, "Maximum|Minimum", "0" }, { "P and rules:", CF_SHEET, NULL, "", &dm_lp_sheet }, { "With " CS_GE " or =", CF_CHOICE, "Two-stage|Big-M", "0" } };
static void add_col(tab_t *t, char const *name, bool art) { snprintf(t->cn[t->n], 6, "%s", name); t->art[t->n++] = art; }
static bool run_simplex(void)
{
    lp_t *l = cs_mem((int)sizeof *l);
    tab_t *t = cs_mem((int)sizeof *t);
    rat_lost = false;
    if(!l || !t || !read_lp(l, 4)) return false;
    bool least = cs_opt(0);
    int nart = 0, slack[10], nsl = 0;
    static char const names[] = "rstuvabcde";
    for(int i = 0; i < l->m; i++) if(l->b[i].n < 0) { l->b[i].n = -l->b[i].n; for(int c = 0; c < 4; c++) l->a[i][c].n = -l->a[i][c].n; if(l->sign[i] < 3) l->sign[i] = 3 - l->sign[i]; }
    t->m = l->m + 1;
    t->p = least ? "Q" : "P";
    for(int c = 0; c < TC_; c++) { t->big[c] = (rat_t){ 0, 1 }; for(int r = 0; r < TR_; r++) t->a[r][c] = (rat_t){ 0, 1 }; }
    for(int c = 0; c < l->n; c++) add_col(t, vn[c], false);
    for(int i = 0; i < l->m; i++) { slack[i] = -1; if(l->sign[i] < 3) { char s[2] = { names[nsl++], 0 }; slack[i] = t->n; add_col(t, s, false); } }
    for(int i = 0; i < l->m; i++) if(l->sign[i] > 1) { char s[6]; snprintf(s, sizeof s, "a%d", ++nart); t->basis[i + 1] = t->n; add_col(t, s, true); } else t->basis[i + 1] = slack[i];
    int v = t->n++;
    for(int c = 0; c < l->n; c++) { t->a[0][c] = l->c[c]; if(!least) t->a[0][c].n = -t->a[0][c].n; }
    for(int i = 0; i < l->m; i++) {
        for(int c = 0; c < l->n; c++) t->a[i + 1][c] = l->a[i][c];
        if(slack[i] >= 0) t->a[i + 1][slack[i]] = (rat_t){ l->sign[i] == 1 ? 1 : -1, 1 };
        if(t->art[t->basis[i + 1]]) t->a[i + 1][t->basis[i + 1]] = (rat_t){ 1, 1 };
        t->a[i + 1][v] = l->b[i];
        if(l->sign[i] > 1) for(int c = 0; c < t->n; c++) if(!t->art[c]) t->big[c] = rat_sub(t->big[c], t->a[i + 1][c]);
    }
    if(nart) { t->bigm = cs_opt(2); t->phase1 = !t->bigm; }
    /* the result first, then the same again with its working */
    tab_t *u = cs_mem((int)sizeof *u);
    if(!u) return false;
    *u = *t;
    int res = sx_run(u, false);
    rat_t val = u->a[0][v];
    if(least) val.n = -val.n;
    if(res == 3) return cs_err("The numbers are too long", NULL);
    if(res == 1) cs_answer("P has no %s: it goes on for ever", least ? "minimum" : "maximum");
    if(res == 2) cs_answer("No values fit all the constraints");
    char s[120] = "";
    int k = 0;
    if(!res) {
        cs_answer("%s P = %s", least ? "Minimum" : "Maximum", rat_str(val));
        for(int c = 0; c < l->n; c++) CS_APP(s, k, "%s%s = %s", k ? ", " : "", vn[c], rat_str(sx_var(u, c)));
        cs_answer("at %s", s);
    }
    cs_working();
    cs_say("%s P = %s", least ? "Minimise" : "Maximise", side(l->c, l->n));
    if(least) cs_say("Minimising P is maximising Q = -P");
    rat_t neg[4];
    for(int c = 0; c < 4; c++) neg[c] = t->a[0][c];
    char *ob = side(neg, l->n);
    cs_say(ob[0] == '-' ? "%s - %s = 0" : "%s + %s = 0", t->p, ob[0] == '-' ? ob + 1 : ob);
    cs_note(nart ? "Slack variables for " CS_LE ", surplus and artificial variables for " CS_GE " and =" : "With a slack variable for each " CS_LE);
    for(int i = 0; i < l->m; i++) {
        char w[60] = "";
        int z = 0;
        if(slack[i] >= 0) CS_APP(w, z, " %s %s", l->sign[i] == 1 ? "+" : "-", t->cn[slack[i]]);
        if(t->art[t->basis[i + 1]]) CS_APP(w, z, " + %s", t->cn[t->basis[i + 1]]);
        cs_say("%s%s = %s", side(l->a[i], l->n), w, rat_str(l->b[i]));
    }
    cs_say("All variables " CS_GE " 0");
    if(t->phase1) cs_note("First stage: maximise I = -(the artificial variables added up) until it is 0");
    if(t->bigm) cs_note("Big-M: each artificial variable costs M, a very large number");
    sx_run(t, true);
    if(!res) {
        cs_say("No negative number in the %s row%s: optimal", t->p, t->bigm ? " (M is large)" : "");
        k = 0;
        for(int c = 0; c < v; c++) if(!t->art[c]) CS_APP(s, k, "%s%s = %s", k ? ", " : "", t->cn[c], rat_str(sx_var(t, c)));
        cs_say("%s", s);
        cs_say("(a variable with 1 and 0s in its column has its row's value; the others are 0)");
        if(least) cs_say("P = -Q = %s", rat_str(val));
        else { rat_t neg = { -val.n, val.d }; cs_say("(if the question wants the minimum of Q = -P: %s, at the same place)", rat_str(neg)); }
        for(int i = 0; i < l->m; i++) if(slack[i] >= 0) {
            rat_t r = sx_var(t, slack[i]);
            if(r.n) cs_say("Constraint %d: %s %s", i + 1, rat_str(r), l->sign[i] == 1 ? "to spare" : "over what is needed"); else cs_say("Constraint %d: nothing %s", i + 1, l->sign[i] == 1 ? "to spare" : "over");
        }
        for(int c = 0; c < v; c++) if(!t->art[c] && !t->a[0][c].n) { bool in = false; for(int r = 1; r < t->m; r++) in |= t->basis[r] == c; if(!in) { cs_note("0 under %s in the %s row: other values give the same P", t->cn[c], t->p); break; } }
    }
    else if(res == 1) cs_say("No positive number in the pivot column: nothing limits it");
    else cs_say("An artificial variable is still not 0: there is no feasible solution");
    if(rat_lost) return cs_err("The numbers are too long", NULL);
    return true;
}

//--- A tableau as printed -----------------------------------------------------------------------------

static cs_field_t const f_tab[] = { { "Variables:", CF_CHOICE, "x, y|x, y, z|x, y, z, w|own names", "0" }, { "Tableau:", CF_SHEET, NULL, "", &s_tab } };
/* dm_sheet.c asks: a column's name that nobody typed: P, the variables, r, s, t, ..., value */
char const *dm_tab_name(int c, int n)
{
    static char t[2];
    int v = cs_opt(0) + 2;
    if(c == n - 1) return "value";
    if(!c) return "P";
    if(c <= v && v < 5) return vn[c - 1];
    t[0] = "rstuvabcdefgh"[(c - 1 - (v < 5 ? v : 0)) % 13];
    return t;
}
static bool run_tab(void)
{
    tab_t *t = cs_mem((int)sizeof *t);
    int nr, nc;
    rat_lost = false;
    if(!t) return false;
    cs_size(&s_tab, &nr, &nc);
    if(nr < 2 || nc < 4) return cs_err("Fill in the tableau", "the objective row first, value last");
    t->m = nr; t->n = nc - 1; t->p = "P";
    for(int c = 0; c < t->n; c++) { snprintf(t->cn[c], 6, "%s", cs_cname(&s_tab, c + 1)); t->big[c] = (rat_t){ 0, 1 }; }
    for(int r = 0; r < nr; r++) for(int c = 0; c < t->n; c++) { char const *s = cs_cellat(&s_tab, r, c + 1); if(!rat_read(s, &t->a[r][c])) return cs_err("Not a number:", s); }
    for(int r = 1; r < nr; r++) {
        t->basis[r] = -1;
        if(t->a[r][t->n - 1].n < 0) return cs_err("A value under the first row", "is negative: check the tableau");
        for(int c = 0; c < t->n - 1 && t->basis[r] < 0; c++) {
            bool unit = t->a[r][c].n == 1 && t->a[r][c].d == 1;
            for(int q = 0; q < nr && unit; q++) if(q != r && t->a[q][c].n) unit = false;
            if(unit) t->basis[r] = c;
        }
        if(t->basis[r] < 0) { static char e[24]; snprintf(e, sizeof e, "Row R%d:", r + 1); return cs_err(e, "no column has only its 1"); }
    }
    int pr, pc;
    bool go = sx_pivot(t, &pr, &pc, false);
    char s[160] = "";
    int k = 0;
    cs_answer(pc < 0 ? "Optimal: P = %s" : "Not optimal yet: P = %s now", rat_str(t->a[0][t->n - 1]));
    for(int c = 0; c < t->n - 1; c++) CS_APP(s, k, "%s%s = %s", k ? ", " : "", t->cn[c], rat_str(sx_var(t, c)));
    cs_answer("%s", s);
    if(go) cs_answer("Next pivot: %s in column %s, row R%d", rat_str(t->a[pr][pc]), t->cn[pc], pr + 1);
    cs_working();
    cs_say(pc < 0 ? "No negative number in the first row: optimal" : "There is a negative number in the first row: not optimal");
    cs_say("A column with one 1 and 0s: its variable has that row's value. The others are 0");
    int res = sx_run(t, true);
    if(pc >= 0) {
        if(res == 0) {
            k = 0;
            for(int c = 0; c < t->n - 1; c++) CS_APP(s, k, "%s%s = %s", k ? ", " : "", t->cn[c], rat_str(sx_var(t, c)));
            cs_say("Optimal now: P = %s", rat_str(t->a[0][t->n - 1]));
            cs_say("%s", s);
        }
        else if(res == 1) cs_say("No positive number in the pivot column: P goes on for ever");
    }
    if(rat_lost) return cs_err("The numbers are too long", NULL);
    return true;
}
#define EX_LP ";5:4/6:4::::24/1:2::::6/-1:1::::1"
static cs_tool_t const tools[] = {
    { "Graphical Method", "Graphical Method", "linear programming graph feasible region objective line vertex method maximise minimise profit cost inequalities constraints integer solution", 3, f_graph, run_graph, NULL, NULL, "0" EX_LP ";0", NULL, NULL, NULL, "x and y" },
    { "Simplex Algorithm", "Simplex Algorithm", "simplex initial tableau linear programming slack surplus artificial variables two stage big m maximise minimise pivot iteration optimal", 3, f_simplex, run_simplex, NULL, NULL, "0" EX_LP ";0" },
    { "Read a Tableau", "Read a Tableau", "simplex tableau optimal iteration pivot next iteration interpret value of the variable slack", 2, f_tab, run_tab, NULL, NULL, "0;1:-3:-2:0:0:0/0:2:1:1:0:18/0:2:3:0:1:42" },
};
cs_topic_t const dm_lp = { "Linear Programming", (int)(sizeof tools / sizeof *tools), tools };
CS_KEEP(dm_lp);
