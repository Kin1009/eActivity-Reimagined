/* CG100+: Discrete, zero-sum games (dm.h; 7367 section DF): play-safe strategies, stable solution, dominance, mixed strategies, as a linear programme. */
#include "dm_simplex.h"

static cs_sheet_t const s_pay = { "Pay-off matrix", SH_PAY, SK_GRID, 6, 6, "A|X", "row", "rows", NULL };
#define GN 6
typedef struct { int r, c; rat_t a[GN][GN]; char rn[GN][6], cn[GN][6]; } game_t;
static rat_t const zero = { 0, 1 }, one = { 1, 1 };

static bool read_game(game_t *g)
{
    cs_size(&s_pay, &g->r, &g->c);
    if(!g->r || !g->c) return cs_err("Fill in the pay-off matrix", "for the player of the rows");
    for(int i = 0; i < g->r; i++) snprintf(g->rn[i], 6, "%s", cs_rname(&s_pay, i));
    for(int j = 0; j < g->c; j++) snprintf(g->cn[j], 6, "%s", cs_cname(&s_pay, j));
    for(int i = 0; i < g->r; i++) for(int j = 0; j < g->c; j++) {
        char const *s = cs_cellat(&s_pay, i, j);
        static char t[40];
        if(!s[0] || !rat_read(s, &g->a[i][j])) { snprintf(t, sizeof t, "Row %s, column %s:", g->rn[i], g->cn[j]); return cs_err(t, "a number"); }
    }
    return true;
}
/* the same game for the column player: turned round, every sign changed */
static void turned(game_t const *g, game_t *h)
{
    h->r = g->c; h->c = g->r;
    memcpy(h->rn, g->cn, sizeof h->rn);
    memcpy(h->cn, g->rn, sizeof h->cn);
    for(int i = 0; i < h->r; i++) for(int j = 0; j < h->c; j++) { h->a[i][j] = g->a[j][i]; h->a[i][j].n = -h->a[i][j].n; }
}
static void show(game_t const *g, unsigned rows, unsigned cols, bool sides)
{
    cs_tab(__builtin_popcount(cols) + 1 + sides);
    cs_cell(" ");
    for(int j = 0; j < g->c; j++) if(cols >> j & 1) cs_cell("%s", g->cn[j]);
    if(sides) cs_cell("Row min");
    for(int i = 0; i < g->r; i++) if(rows >> i & 1) {
        cs_cell("%s", g->rn[i]);
        rat_t m = zero;
        bool any = false;
        for(int j = 0; j < g->c; j++) if(cols >> j & 1) { cs_cell("%s", rat_str(g->a[i][j])); if(!any || rat_cmp(g->a[i][j], m) < 0) m = g->a[i][j]; any = true; }
        if(sides) cs_cell("%s", rat_str(m));
    }
    if(sides) {
        cs_cell("Col max");
        for(int j = 0; j < g->c; j++) if(cols >> j & 1) { rat_t m = g->a[0][j]; for(int i = 1; i < g->r; i++) if(rat_cmp(g->a[i][j], m) > 0) m = g->a[i][j]; cs_cell("%s", rat_str(m)); }
        cs_cell(" ");
    }
    cs_tab_end();
}
/* both players' best probabilities and the value, by simplex: every number made positive, then the most of sum y with M y <= 1 */
static bool solve(game_t const *g, unsigned rows, unsigned cols, rat_t *p, rat_t *q, rat_t *v)
{
    tab_t *t = cs_mem((int)sizeof *t);
    if(!t) return false;
    rat_t low = zero;
    int R[GN], C[GN], r = 0, c = 0;
    for(int i = 0; i < g->r; i++) { p[i] = zero; if(rows >> i & 1) R[r++] = i; }
    for(int j = 0; j < g->c; j++) { q[j] = zero; if(cols >> j & 1) C[c++] = j; }
    for(int i = 0; i < r; i++) for(int j = 0; j < c; j++) if(rat_cmp(g->a[R[i]][C[j]], low) < 0) low = g->a[R[i]][C[j]];
    rat_t up = rat_sub(one, low);
    t->m = r + 1; t->n = c + r + 1; t->p = "P";
    for(int i = 0; i < TR_; i++) for(int j = 0; j < TC_; j++) t->a[i][j] = t->big[j] = zero;
    for(int j = 0; j < c; j++) t->a[0][j] = (rat_t){ -1, 1 };
    for(int i = 0; i < r; i++) {
        for(int j = 0; j < c; j++) t->a[i + 1][j] = rat_add(g->a[R[i]][C[j]], up);
        t->a[i + 1][c + i] = one;
        t->a[i + 1][t->n - 1] = one;
        t->basis[i + 1] = c + i;
    }
    if(sx_run(t, false) || rat_lost) return cs_err("The numbers are too long", NULL);
    rat_t w = rat_div(one, t->a[0][t->n - 1]);
    for(int j = 0; j < c; j++) q[C[j]] = rat_mul(sx_var(t, j), w);
    for(int i = 0; i < r; i++) p[R[i]] = rat_mul(t->a[0][c + i], w);
    *v = rat_sub(w, up);
    return true;
}
static char *mix(char const nm[GN][6], rat_t const *p, int n)
{
    static char t[2][160];
    static int k;
    char *o = t[k++ & 1];
    int z = 0;
    o[0] = 0;
    for(int i = 0; i < n; i++) if(z < 150) z += snprintf(o + z, 160 - z, "%s%s: %s", z ? ", " : "", nm[i], rat_str(p[i]));
    return o;
}
/* "2p + 1" */
static char *line_text(rat_t m, rat_t c, char const *x)
{
    static char t[6][60];
    static int k;
    char *o = t[k++ % 6];
    rat_t a = m, b = c;
    if(a.n < 0) a.n = -a.n;
    if(b.n < 0) b.n = -b.n;
    if(!m.n) snprintf(o, 60, "%s", rat_str(c));
    else {
        int n = snprintf(o, 60, "%s%s%s", m.n < 0 ? "-" : "", a.n == 1 && a.d == 1 ? "" : a.d == 1 ? rat_str(a) : "", a.d == 1 ? x : "");
        if(a.d != 1) n += snprintf(o + n, 60 - n, "(%s)%s", rat_str(a), x);
        if(c.n) snprintf(o + n, 60 - n, " %s %s", c.n < 0 ? "-" : "+", rat_str(b));
    }
    return o;
}
static double num(rat_t a) { return (double)a.n / (double)a.d; }
/* a player with two strategies, i and k: a line for each of the other's; least: the best of the lowest points (the row player) */
static bool two_lines(game_t const *g, int i, int k, unsigned cols, char const *x)
{
    rat_t bp = zero, bv = zero;
    int bj = -1, bl = -1;
    bool any = false;
    cs_say("Play %s with probability %s, %s with 1 - %s", g->rn[i], x, g->rn[k], x);
    cs_note("Expected pay-off against each strategy");
    #define M(j) rat_sub(g->a[i][j], g->a[k][j])
    for(int j = 0; j < g->c; j++) if(cols >> j & 1) cs_say("%s: (%s)%s + (%s)(1 - %s) = %s", g->cn[j], rat_str(g->a[i][j]), x, rat_str(g->a[k][j]), x, line_text(M(j), g->a[k][j], x));
    /* the highest point under all the lines: at 0, at 1 or where two meet */
    for(int j = 0; j < g->c; j++) if(cols >> j & 1) for(int l = -2; l < g->c; l++) {
        rat_t p = l == -2 ? zero : one;
        if(l >= 0) {
            if(l <= j || !(cols >> l & 1)) continue;
            rat_t d = rat_sub(M(j), M(l));
            if(!d.n) continue;
            p = rat_div(rat_sub(g->a[k][l], g->a[k][j]), d);
            if(p.n < 0 || rat_cmp(p, one) > 0) continue;
        }
        rat_t v = zero;
        bool f = false;
        for(int z = 0; z < g->c; z++) if(cols >> z & 1) { rat_t w = rat_add(rat_mul(M(z), p), g->a[k][z]); if(!f || rat_cmp(w, v) < 0) v = w; f = true; }
        int c = any ? rat_cmp(v, bv) : 1;
        if(c > 0 || (!c && bl < 0 && l >= 0)) { bv = v; bp = p; bj = j; bl = l; any = true; }
    }
    /* the picture */
    double lo = 0, hi = 0;
    bool f = false;
    for(int j = 0; j < g->c; j++) if(cols >> j & 1) for(int e = 0; e < 2; e++) { double v = num(g->a[e ? i : k][j]); if(!f || v < lo) lo = v; if(!f || v > hi) hi = v; f = true; }
    if(lo > 0) lo = 0;
    if(hi < 0) hi = 0;
    if(hi - lo < 1e-9) hi = lo + 1;
    enum { X0 = 60, W = 250, H = 130 };
    #define YY(v) (12 + H - (int)(((v) - lo) * H / (hi - lo) + 0.5))
    cs_pic(H + 38);
    int step = 1;
    while((hi - lo) / step > 7) step = step == 1 ? 2 : step == 2 ? 5 : step * 2;
    for(int v = -step * 200; v <= hi; v += step) if(v >= lo) {
        char s[12];
        snprintf(s, sizeof s, "%d", v);
        cs_pline(X0, YY(v), X0 + W, YY(v), v ? PC_FILL : PC_BLACK);
        cs_ptext(X0 - 6 - 10 * (int)strlen(s), YY(v) - 8, PC_BLACK, "%s", s);
    }
    cs_pline(X0, 6, X0, 12 + H, PC_BLACK);
    cs_pline(X0 + W, 6, X0 + W, 12 + H, PC_BLACK);
    int last[GN], nl = 0;
    for(int j = 0; j < g->c; j++) if(cols >> j & 1) {
        int y0 = YY(num(g->a[k][j])), y1 = YY(num(g->a[i][j])), y = y1 - 8;
        cs_pline(X0, y0, X0 + W, y1, PC_BLUE);
        for(int z = 0; z < nl; z++) if(abs(last[z] - y) < 14) { y = last[z] + 14; z = -1; }
        last[nl++] = y;
        cs_ptext(X0 + W + 5, y, PC_BLUE, "%s", g->cn[j]);
    }
    for(int s = 0; s < W; s += 2) {                     /* the lowest of the lines, thick */
        double p = (double)s / W, v = 0;
        bool z = false;
        for(int j = 0; j < g->c; j++) if(cols >> j & 1) { double w = num(M(j)) * p + num(g->a[k][j]); if(!z || w < v) v = w; z = true; }
        cs_prect(X0 + s, YY(v), X0 + s + 1, YY(v) + 1, PC_RED);
    }
    int px = X0 + (int)(num(bp) * W + 0.5), py = YY(num(bv));
    cs_prect(px - 3, py - 3, px + 3, py + 3, PC_BLACK);
    cs_ptext(X0 - 5, H + 16, PC_BLACK, "0");
    cs_ptext(X0 + W - 5, H + 16, PC_BLACK, "1");
    cs_ptext(px - 5 < X0 + 14 ? X0 + 14 : px > X0 + W - 20 ? X0 + W - 20 : px - 5, H + 16, PC_BLACK, "%s", x);
    cs_pic_end();
    cs_note("Red: the least that can come out for each %s. The best %s is at its highest point", x, x);
    if(bl >= 0) {
        cs_say("%s and %s meet there: %s = %s", g->cn[bj], g->cn[bl], line_text(M(bj), g->a[k][bj], x), line_text(M(bl), g->a[k][bl], x));
        cs_say("%s = %s", x, rat_str(bp));
    }
    else cs_say("That is at %s = %s", x, rat_str(bp));
    cs_say("%s: %s, %s: %s", g->rn[i], rat_str(bp), g->rn[k], rat_str(rat_sub(one, bp)));
    cs_say("Value: %s", rat_str(bv));
    return true;
    #undef M
}
static cs_field_t const f_game[] = { { "Pay-offs:", CF_SHEET, NULL, "", &s_pay }, { "Opponent plays:", CF_NODES, NULL, "" } };
static bool run_game(void)
{
    game_t *g = cs_mem((int)sizeof *g), *h = cs_mem((int)sizeof *h);
    rat_lost = false;
    if(!g || !h || !read_game(g)) return false;
    rat_t lo[GN], hi[GN], best = zero, least = zero, p[GN], q[GN], v;
    unsigned rows = (1u << g->r) - 1, cols = (1u << g->c) - 1;
    for(int i = 0; i < g->r; i++) { lo[i] = g->a[i][0]; for(int j = 1; j < g->c; j++) if(rat_cmp(g->a[i][j], lo[i]) < 0) lo[i] = g->a[i][j]; if(!i || rat_cmp(lo[i], best) > 0) best = lo[i]; }
    for(int j = 0; j < g->c; j++) { hi[j] = g->a[0][j]; for(int i = 1; i < g->r; i++) if(rat_cmp(g->a[i][j], hi[j]) > 0) hi[j] = g->a[i][j]; if(!j || rat_cmp(hi[j], least) < 0) least = hi[j]; }
    char sr[60] = "", sc[60] = "", a[120], b[120];
    int kr = 0, kc = 0;
    for(int i = 0; i < g->r; i++) if(!rat_cmp(lo[i], best)) CS_APP(sr, kr, "%s%s", kr ? " or " : "", g->rn[i]);
    for(int j = 0; j < g->c; j++) if(!rat_cmp(hi[j], least)) CS_APP(sc, kc, "%s%s", kc ? " or " : "", g->cn[j]);
    bool stable = !rat_cmp(best, least);
    int opp = -1;
    if(cs_txt(1)[0]) { for(int j = 0; j < g->c; j++) if(!strcmp(g->cn[j], cs_txt(1))) opp = j; if(opp < 0) return cs_err("Opponent plays: one of the columns", cs_txt(1)); }
    if(!solve(g, rows, cols, p, q, &v)) return false;
    if(stable) cs_answer("Stable solution, value %s", rat_str(best)); else cs_answer("No stable solution, value %s", rat_str(v));
    cs_answer("Play-safe: %s (rows), %s (columns)", sr, sc);
    /* dominance, one strategy after another */
    struct { uint8_t col, i, by; } gone[2 * GN];
    int ng = 0;
    for(bool more = true; more; ) {
        more = false;
        for(int i = 0; i < g->r && !more; i++) if(rows >> i & 1) for(int k = 0; k < g->r && !more; k++) if(k != i && rows >> k & 1) {
            bool under = true;
            for(int j = 0; j < g->c && under; j++) if(cols >> j & 1 && rat_cmp(g->a[i][j], g->a[k][j]) > 0) under = false;
            if(under) { rows &= ~(1u << i); gone[ng].col = 0; gone[ng].i = (uint8_t)i; gone[ng++].by = (uint8_t)k; more = true; }
        }
        for(int j = 0; j < g->c && !more; j++) if(cols >> j & 1) for(int k = 0; k < g->c && !more; k++) if(k != j && cols >> k & 1) {
            bool over = true;
            for(int i = 0; i < g->r && over; i++) if(rows >> i & 1 && rat_cmp(g->a[i][j], g->a[i][k]) < 0) over = false;
            if(over) { cols &= ~(1u << j); gone[ng].col = 1; gone[ng].i = (uint8_t)j; gone[ng++].by = (uint8_t)k; more = true; }
        }
    }
    int nr = __builtin_popcount(rows), nc = __builtin_popcount(cols);
    if(!stable) {
        if(!solve(g, rows, cols, p, q, &v)) return false;
        cs_answer("Rows' best mix: %s", mix(g->rn, p, g->r));
        cs_answer("Columns' best mix: %s", mix(g->cn, q, g->c));
    }
    if(opp >= 0) {
        int bi = 0;
        for(int i = 1; i < g->r; i++) if(rat_cmp(g->a[i][opp], g->a[bi][opp]) > 0) bi = i;
        cs_answer("Against %s always: play %s, pay-off %s", g->cn[opp], g->rn[bi], rat_str(g->a[bi][opp]));
    }
    cs_working();
    cs_note("Play-safe strategies");
    show(g, (1u << g->r) - 1, (1u << g->c) - 1, true);
    cs_say("max(row minima) = %s, min(col maxima) = %s", rat_str(best), rat_str(least));
    cs_say("Row player's play-safe: %s. Column player's: %s", sr, sc);
    if(stable) {
        cs_say("%s = %s, so there is a stable solution (saddle point). Value of the game: %s", rat_str(best), rat_str(least), rat_str(best));
        rat_t n = best;
        n.n = -n.n;
        cs_say("(to the column player: %s)", rat_str(n));
        cs_say("Neither player gains by changing alone");
    }
    else {
        cs_say("%s is not equal to %s, so there is no stable solution", rat_str(best), rat_str(least));
        cs_say("The value V: %s " CS_LE " V " CS_LE " %s", rat_str(best), rat_str(least));
    }
    if(ng) {
        cs_note("Dominated strategies");
        unsigned rr = (1u << g->r) - 1, cc = (1u << g->c) - 1;
        for(int z = 0; z < ng; z++) {
            int i = gone[z].i, k = gone[z].by, ka = 0;
            a[0] = 0;
            if(!gone[z].col) {
                for(int j = 0; j < g->c; j++) if(cc >> j & 1) CS_APP(a, ka, "%s%s " CS_LE " %s", ka ? ", " : "", rat_str(g->a[i][j]), rat_str(g->a[k][j]));
                cs_say("%s never: %s, so %s dominates %s", g->rn[i], a, g->rn[k], g->rn[i]);
                rr &= ~(1u << i);
            }
            else {
                for(int j = 0; j < g->r; j++) if(rr >> j & 1) CS_APP(a, ka, "%s%s " CS_GE " %s", ka ? ", " : "", rat_str(g->a[j][i]), rat_str(g->a[j][k]));
                cs_say("%s never: %s, so %s dominates %s (the column player loses less)", g->cn[i], a, g->cn[k], g->cn[i]);
                cc &= ~(1u << i);
            }
        }
        if(!stable) show(g, rows, cols, false);
    }
    else if(!stable && (nr > 2 || nc > 2)) cs_say("No strategy is dominated");
    if(!stable) {
        int R[GN], C[GN], r = 0, c = 0;
        turned(g, h);
        /* three by two: the columns first, then only the rows on the best point count */
        unsigned urows = 0, ucols = 0;
        for(int i = 0; i < g->r; i++) if(p[i].n) urows |= 1u << i;
        for(int j = 0; j < g->c; j++) if(q[j].n) ucols |= 1u << j;
        for(int i = 0; i < g->r; i++) if(rows >> i & 1) R[r++] = i;
        for(int j = 0; j < g->c; j++) if(cols >> j & 1) C[c++] = j;
        if(nr == 2) {
            cs_note("Mixed strategy of the row player");
            two_lines(g, R[0], R[1], cols, "p");
            r = 0;
            for(int j = 0; j < g->c; j++) if(ucols >> j & 1) C[r++] = j;
            cs_note("Mixed strategy of the column player");
            if(r == 2) {
                rat_t aa = g->a[R[0]][C[0]], bb = g->a[R[0]][C[1]], cc = g->a[R[1]][C[0]], dd = g->a[R[1]][C[1]];
                if(nc > 2) cs_say("Only the strategies whose lines meet at that point: %s and %s", g->cn[C[0]], g->cn[C[1]]);
                snprintf(a, sizeof a, "%s", line_text(rat_sub(aa, bb), bb, "q"));
                snprintf(b, sizeof b, "%s", line_text(rat_sub(cc, dd), dd, "q"));
                cs_say("%s with probability q, %s with 1 - q. What it pays:", g->cn[C[0]], g->cn[C[1]]);
                cs_say("against %s: %s, against %s: %s", g->rn[R[0]], a, g->rn[R[1]], b);
                cs_say("Equal: %s = %s, so q = %s", a, b, rat_str(q[C[0]]));
            }
            cs_say("%s", mix(g->cn, q, g->c));
        }
        else if(nc == 2) {
            cs_note("Mixed strategy of the column player (two strategies)");
            cs_say("The matrix for the column player: turned round, every sign changed");
            two_lines(h, C[0], C[1], rows, "q");
            cs_note("Mixed strategy of the row player");
            r = 0;
            for(int i = 0; i < g->r; i++) if(urows >> i & 1) R[r++] = i;
            if(r == 2) {
                rat_t aa = g->a[R[0]][C[0]], bb = g->a[R[1]][C[0]], cc = g->a[R[0]][C[1]], dd = g->a[R[1]][C[1]];
                cs_say("Only the strategies whose lines meet at that point: %s and %s", g->rn[R[0]], g->rn[R[1]]);
                snprintf(a, sizeof a, "%s", line_text(rat_sub(aa, bb), bb, "p"));
                snprintf(b, sizeof b, "%s", line_text(rat_sub(cc, dd), dd, "p"));
                cs_say("%s with probability p, %s with 1 - p", g->rn[R[0]], g->rn[R[1]]);
                cs_say("against %s: %s, against %s: %s", g->cn[C[0]], a, g->cn[C[1]], b);
                cs_say("Equal: %s = %s, so p = %s", a, b, rat_str(p[R[0]]));
            }
            cs_say("%s", mix(g->rn, p, g->r));
        }
        else cs_say("%d x %d: found as a linear programme (Game as LP, Simplex shows it)", nr, nc);
        rat_t n = v;
        n.n = -n.n;
        cs_say("Value of the game: %s to the row player, %s to the column player", rat_str(v), rat_str(n));
    }
    if(opp >= 0) {
        cs_note("If the opponent always plays %s", g->cn[opp]);
        int k = 0;
        a[0] = 0;
        for(int i = 0; i < g->r; i++) CS_APP(a, k, "%s%s: %s", k ? ", " : "", g->rn[i], rat_str(g->a[i][opp]));
        cs_say("Pay-offs %s. Take the largest, every time", a);
    }
    cs_note("The matrix for the column player: turned round, every sign changed");
    turned(g, h);
    show(h, (1u << h->r) - 1, (1u << h->c) - 1, false);
    return !rat_lost || cs_err("The numbers are too long", NULL);
}

//--- As a linear programme ----------------------------------------------------------------------------

static cs_field_t const f_glp[] = { { "Pay-offs:", CF_SHEET, NULL, "", &s_pay }, { "Player of", CF_CHOICE, "the rows|the columns", "0" } };
static bool run_glp(void)
{
    game_t *g = cs_mem((int)sizeof *g), *h = cs_mem((int)sizeof *h);
    tab_t *t = cs_mem((int)sizeof *t);
    rat_lost = false;
    if(!g || !h || !t || !read_game(g)) return false;
    if(cs_opt(1)) { turned(g, h); g = h; }
    rat_t p[GN], q[GN], v, safe = zero, low = zero, up = zero;
    if(!solve(g, (1u << g->r) - 1, (1u << g->c) - 1, p, q, &v)) return false;
    for(int i = 0; i < g->r; i++) { rat_t m = g->a[i][0]; for(int j = 0; j < g->c; j++) { if(rat_cmp(g->a[i][j], m) < 0) m = g->a[i][j]; if(rat_cmp(g->a[i][j], low) < 0) low = g->a[i][j]; } if(!i || rat_cmp(m, safe) > 0) safe = m; }
    if(safe.n < 0) up = (rat_t){ -low.n, low.d };             /* v could be negative: every pay-off up by the same */
    cs_answer("Value of the game: %s", rat_str(v));
    cs_answer("Best mix: %s", mix(g->rn, p, g->r));
    cs_working();
    if(cs_opt(1)) { cs_note("The matrix for the column player"); show(g, (1u << g->r) - 1, (1u << g->c) - 1, false); }
    if(up.n) { cs_say("The value could be negative, and v must be " CS_GE " 0: add %s to every pay-off, and take it off v at the end", rat_str(up)); for(int i = 0; i < g->r; i++) for(int j = 0; j < g->c; j++) g->a[i][j] = rat_add(g->a[i][j], up); show(g, (1u << g->r) - 1, (1u << g->c) - 1, false); }
    cs_note("Let v = the value of the game, and");
    for(int i = 0; i < g->r; i++) cs_say("p%d = the probability of playing %s", i + 1, g->rn[i]);
    cs_note("Linear programme");
    cs_say("Maximise P = v");
    cs_say("subject to");
    char s[200];
    int k;
    for(int j = 0; j < g->c; j++) {
        k = 0;
        s[0] = 0;
        for(int i = 0; i < g->r; i++) if(g->a[i][j].n) {
            rat_t a = g->a[i][j];
            if(a.n < 0) a.n = -a.n;
            CS_APP(s, k, "%s%s%sp%d", !k ? g->a[i][j].n < 0 ? "-" : "" : g->a[i][j].n < 0 ? " - " : " + ", a.n == 1 && a.d == 1 ? "" : rat_str(a), a.d == 1 ? "" : " ", i + 1);
        }
        cs_say("%s " CS_GE " v", k ? s : "0");
    }
    k = 0;
    for(int i = 0; i < g->r; i++) CS_APP(s, k, "%sp%d", k ? " + " : "", i + 1);
    cs_say("%s " CS_LE " 1", s);
    k = 0;
    for(int i = 0; i < g->r; i++) CS_APP(s, k, "%sp%d", k ? ", " : "", i + 1);
    cs_say("%s " CS_GE " 0", s);
    cs_note("Each " CS_GE " v becomes v - (...) + slack = 0");
    t->m = g->c + 2;
    t->p = "P";
    for(int i = 0; i < TR_; i++) for(int j = 0; j < TC_; j++) t->a[i][j] = t->big[j] = zero;
    strcpy(t->cn[0], "v");
    for(int i = 0; i < g->r; i++) snprintf(t->cn[i + 1], 6, "p%d", i + 1);
    for(int j = 0; j <= g->c; j++) snprintf(t->cn[g->r + 1 + j], 6, "s%d", j + 1);
    t->n = g->r + g->c + 3;
    t->a[0][0] = (rat_t){ -1, 1 };
    for(int j = 0; j < g->c; j++) {
        t->a[j + 1][0] = one;
        for(int i = 0; i < g->r; i++) { t->a[j + 1][i + 1] = g->a[i][j]; t->a[j + 1][i + 1].n = -g->a[i][j].n; }
        t->a[j + 1][g->r + 1 + j] = one;
        t->basis[j + 1] = g->r + 1 + j;
    }
    for(int i = 0; i < g->r; i++) t->a[g->c + 1][i + 1] = one;
    t->a[g->c + 1][g->r + 1 + g->c] = one;
    t->a[g->c + 1][t->n - 1] = one;
    t->basis[g->c + 1] = g->r + 1 + g->c;
    if(sx_run(t, true) || rat_lost) return cs_err("The numbers are too long", NULL);
    k = 0;
    for(int i = 0; i < g->r; i++) CS_APP(s, k, "%s%s: %s", k ? ", " : "", g->rn[i], rat_str(sx_var(t, i + 1)));
    cs_say("Optimal: v = %s", rat_str(sx_var(t, 0)));
    cs_say("%s", s);
    if(up.n) cs_say("Value of the game: %s - %s = %s", rat_str(sx_var(t, 0)), rat_str(up), rat_str(v));
    cs_note("Why p1 + ... " CS_LE " 1: probabilities can't add to more than 1 (at the best they add to 1). Why " CS_GE " 0: a probability is never negative");
    return true;
}
/* given probabilities */
static cs_field_t const f_exp[] = { { "Pay-offs:", CF_SHEET, NULL, "", &s_pay }, { "Rows' chances:", CF_WORD, NULL, "" }, { "Columns':", CF_WORD, NULL, "" } };
static bool chances(char const *s, int n, char const *whose, rat_t *p, bool *given)
{
    char it[GN][20];
    *given = s[0] != 0;
    if(!*given) return true;
    int k = cs_list(s, it, GN);
    rat_t sum = zero;
    if(k != n) return cs_err(whose, "one probability for each strategy");
    for(int i = 0; i < n; i++) { if(!rat_read(it[i], &p[i]) || p[i].n < 0) return cs_err("Not a probability:", it[i]); sum = rat_add(sum, p[i]); }
    if(rat_cmp(sum, one)) return cs_err("The probabilities add up to", rat_str(sum));
    return true;
}
static bool run_exp(void)
{
    game_t *g = cs_mem((int)sizeof *g);
    rat_t p[GN], q[GN], ev = zero;
    bool gp, gq;
    rat_lost = false;
    if(!g || !read_game(g) || !chances(cs_txt(1), g->r, "Rows' chances:", p, &gp) || !chances(cs_txt(2), g->c, "Columns' chances:", q, &gq)) return false;
    if(!gp && !gq) return cs_err("Type one player's probabilities", "e.g. 1/4,3/4");
    for(int side = gp ? 0 : 1; side < 2; side++) {
        if(side ? !gq : !gp) continue;
        int n = side ? g->r : g->c, m = side ? g->c : g->r, b = 0;
        rat_t e[GN];
        for(int j = 0; j < n; j++) { e[j] = zero; for(int i = 0; i < m; i++) e[j] = rat_add(e[j], rat_mul(side ? q[i] : p[i], side ? g->a[j][i] : g->a[i][j])); if(side ? rat_cmp(e[j], e[b]) > 0 : rat_cmp(e[j], e[b]) < 0) b = j; }
        cs_answer(side ? "Rows' best reply: %s, pay-off %s" : "Columns' best reply: %s, pay-off %s to the rows", side ? g->rn[b] : g->cn[b], rat_str(e[b]));
        for(int j = 0; j < n; j++) {
            char s[200] = "";
            int k = 0;
            for(int i = 0; i < m; i++) CS_APP(s, k, "%s%s x %s", k ? " + " : "", rat_str(side ? q[i] : p[i]), rat_str(side ? g->a[j][i] : g->a[i][j]));
            cs_say("against %s: %s = %s", side ? g->rn[j] : g->cn[j], s, rat_str(e[j]));
        }
        if(!side && gq) for(int j = 0; j < n; j++) ev = rat_add(ev, rat_mul(q[j], e[j]));
    }
    if(gp && gq) cs_answer("Expected pay-off, both so: %s", rat_str(ev));
    return !rat_lost || cs_err("The numbers are too long", NULL);
}
#define EX_PAY "=A:B:C|X:Y:Z/1:3:4/3:2:1/0:1:1"
static cs_tool_t const tools[] = {
    { "Zero-Sum Game", "Zero-Sum Game", "game theory pay-off matrix payoff play-safe strategy stable solution saddle point value of the game dominated strategy dominance mixed strategy optimal zero sum expected", 2, f_game, run_game, NULL, NULL, EX_PAY ";" },
    { "Game as LP, Simplex", "Game as Linear Prog.", "game theory linear programming simplex formulate mixed strategy value of the game pay-off matrix probability", 2, f_glp, run_glp, NULL, NULL, "=A:B:C|X:Y:Z/3:1:4/2:3:2/6:2:1;0", .list = "Game as LP" },
    { "Expected Pay-off", "Expected Pay-off", "expected pay-off payoff probability strategy best reply game theory", 3, f_exp, run_exp, NULL, NULL, EX_PAY ";2/7,5/7,0;" },
};
cs_topic_t const dm_games = { "Game Theory", (int)(sizeof tools / sizeof *tools), tools };
CS_KEEP(dm_games);
