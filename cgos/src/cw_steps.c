/* V210CAS: Working that Calculate has not: row reduction, a determinant, an inverse, and a Laplace transform from the table (cw.h). Every step is
   exact, the matrices in whole fractions; and unless the last line is the answer the page has already checked, there is no Working at all */
#include "cw.h"
#include "cas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef long long ll;
enum { MAXR = 4, MAXC = 8, ROWS = 48 };
typedef struct { ll n, d; } q_t;            /* d > 0, no common factor */
static bool bad;                            /* a number got too long, or no memory: no Working */

/*--- the rows ---------------------------------------------------------------------------------------------------------------------------------*/
static expr_t *row(void)
{
    if(!cas_work_rows) cas_work_rows = calloc(ROWS, sizeof *cas_work_rows);
    expr_t *e = cas_work_rows && cas_work_nrows < ROWS ? m2_new(NULL, 0, false) : NULL;
    if(!e) { bad = true; return NULL; }
    return cas_work_rows[cas_work_nrows++] = e;
}
static void drop(void)
{
    for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]);
    free(cas_work_rows);
    cas_work_rows = NULL;
    cas_work_nrows = 0;
}
static void put(expr_t *e, char const *t)   /* \x01: a times sign */
{
    if(!e) return;
    cursor_t c = { e, e->n };
    for(; *t; t++) m2_insert_char(&c, *t == 1 ? 0xA9 : (uint8_t)*t);
}
static void lower(expr_t *to, expr_t const *e)      /* the letters as the page shows them */
{
    for(int i = 0; i < e->n && i < to->n; i++) {
        item_t const *a = &e->it[i];
        item_t *b = &to->it[i];
        if(a->kind == IT_CHAR) { if(a->code >= 'A' && a->code <= 'Z') b->code = m2_shown_code(e, i); continue; }
        if(a->a && b->a) lower(b->a, a->a);
        if(a->b && b->b) lower(b->b, a->b);
    }
}
static void tree(expr_t *e, wx a)
{
    expr_t *x = e ? m2_new(NULL, 0, false) : NULL, *y;
    if(!x) { bad = true; return; }
    w_show(a, x);
    y = m2_copy(x, NULL, 0);
    if(y) {
        cursor_t c = { e, e->n };
        lower(y, x);
        m2_insert_expr(&c, y);
        m2_free(y);
    }
    else bad = true;
    m2_free(x);
}

/*--- exact numbers ----------------------------------------------------------------------------------------------------------------------------*/
static q_t q(ll n, ll d)
{
    ll a = n < 0 ? -n : n, b = d < 0 ? -d : d;
    if(!d) { bad = true; return (q_t){ 0, 1 }; }
    while(b) { ll r = a % b; a = b; b = r; }
    if(d < 0) a = -a;
    q_t r = { n / a, d / a };
    if(r.n > 999999999 || r.n < -999999999 || r.d > 999999999) { bad = true; return (q_t){ 0, 1 }; }
    return r;
}
static q_t mul(q_t a, q_t b) { return q(a.n * b.n, a.d * b.d); }
static q_t over(q_t a, q_t b) { return b.n < 0 ? q(-a.n * b.d, a.d * -b.n) : q(a.n * b.d, a.d * b.n); }
static q_t less(q_t a, q_t b) { q_t r = q(1, a.d); r = mul(r, q(1, b.d)); return bad ? r : q(a.n * b.d - b.n * a.d, a.d * b.d); }
static bool whole(char const *t) { if(strlen(t) > 9) return false; for(; *t; t++) if(*t < '0' || *t > '9') return false; return true; }
static bool number(wx a, q_t *r)
{
    q_t x, y;
    wx k = wn[a].kid;
    switch(wn[a].op) {
    case W_NUM: if(!whole(w_name(a))) return false; *r = (q_t){ atoll(w_name(a)), 1 }; return true;
    case W_NEG: if(!number(k, &x)) return false; *r = (q_t){ -x.n, x.d }; return true;
    case W_DIV: if(!number(k, &x) || !number(wn[k].next, &y) || !y.n) return false; *r = over(x, y); return !bad;
    }
    return false;
}
static wx qtree(q_t a)
{
    ll n = a.n < 0 ? -a.n : a.n;
    wx r = a.d == 1 ? w_int((long)n) : w_new(W_DIV, 0, w_int((long)n), w_int((long)a.d));
    return a.n < 0 ? w_new(W_NEG, 0, r, 0) : r;
}
static void num(expr_t *e, q_t a, bool factor)      /* factor: a minus in brackets */
{
    if(factor && a.n < 0) put(e, "(");
    tree(e, qtree(a));
    if(factor && a.n < 0) put(e, ")");
}
typedef struct { int r, c; q_t v[MAXR][MAXC]; } mat_t;
static bool matrix(wx a, mat_t *m)
{
    int i = 0, j;
    if(!a || wn[a].op != W_LIST) return false;
    m->r = w_count(a);
    m->c = -1;
    if(!m->r || m->r > MAXR) return false;
    W_KIDS(k, a) {
        if(wn[k].op != W_LIST || w_count(k) > MAXC || (m->c >= 0 && w_count(k) != m->c)) return false;
        m->c = w_count(k);
        j = 0;
        W_KIDS(x, k) if(!number(x, &m->v[i][j++])) return false;
        i++;
    }
    return m->c > 0;
}
static void show(mat_t const *m)
{
    wx a = w_new(W_LIST, 0, 0, 0);
    for(int i = 0; i < m->r; i++) {
        wx l = w_new(W_LIST, 0, 0, 0);
        for(int j = 0; j < m->c; j++) w_add(l, qtree(m->v[i][j]));
        w_add(a, l);
    }
    tree(row(), a);
}
/* is it the page's answer (from column 'from' of m)? */
static bool agrees(mat_t const *m, int from, wx val)
{
    static mat_t v;
    if(!matrix(val, &v) || v.r != m->r || v.c != m->c - from) return false;
    for(int i = 0; i < v.r; i++) for(int j = 0; j < v.c; j++) if(v.v[i][j].n != m->v[i][j + from].n || v.v[i][j].d != m->v[i][j + from].d) return false;
    return true;
}

/*--- row reduction: one column after the other ------------------------------------------------------------------------------------------------*/
static void reduce(mat_t *m, int cols)      /* cols: those that get a leading 1 */
{
    char t[64];
    int at = 0;
    for(int c = 0; c < cols && at < m->r && !bad; c++) {
        int p = -1, did = 0;
        for(int i = at; i < m->r; i++) if(m->v[i][c].n && (p < 0 || (m->v[i][c].d == 1 && m->v[i][c].n == 1 && !(m->v[p][c].d == 1 && m->v[p][c].n == 1)))) p = i;
        if(p < 0) continue;
        if(p != at) {
            for(int j = 0; j < m->c; j++) { q_t x = m->v[p][j]; m->v[p][j] = m->v[at][j]; m->v[at][j] = x; }
            snprintf(t, sizeof t, "Swap Row %d and Row %d", at + 1, p + 1);
            put(row(), t);
            did++;
        }
        q_t k = m->v[at][c];
        if(k.n != k.d) {
            for(int j = 0; j < m->c; j++) m->v[at][j] = over(m->v[at][j], k);
            expr_t *e = row();
            snprintf(t, sizeof t, k.d == 1 && k.n > 1 ? "Divide Row %d by " : "Multiply Row %d by ", at + 1);
            put(e, t);
            num(e, k.d == 1 && k.n > 1 ? k : over((q_t){ 1, 1 }, k), false);
            did++;
        }
        for(int i = 0; i < m->r && !bad; i++) if(i != at && m->v[i][c].n) {
            k = m->v[i][c];
            for(int j = 0; j < m->c; j++) m->v[i][j] = less(m->v[i][j], mul(k, m->v[at][j]));
            expr_t *e = row();
            snprintf(t, sizeof t, "Row %d %c ", i + 1, k.n < 0 ? '+' : '-');
            put(e, t);
            if(k.n < 0) k.n = -k.n;
            if(k.n != k.d) { num(e, k, false); put(e, "\x01"); }
            snprintf(t, sizeof t, "Row %d", at + 1);
            put(e, t);
            did++;
        }
        if(did) show(m);
        at++;
    }
}

/*--- determinants -----------------------------------------------------------------------------------------------------------------------------*/
static q_t two(q_t a, q_t b, q_t c, q_t d) { return less(mul(a, d), mul(b, c)); }
static void two_text(expr_t *e, q_t a, q_t b, q_t c, q_t d) { num(e, a, true); put(e, "\x01"); num(e, d, true); put(e, "-"); num(e, b, true); put(e, "\x01"); num(e, c, true); }
static q_t det2(mat_t const *m)
{
    q_t r = two(m->v[0][0], m->v[0][1], m->v[1][0], m->v[1][1]);
    expr_t *e = row();
    put(e, "det=ad-bc=");
    two_text(e, m->v[0][0], m->v[0][1], m->v[1][0], m->v[1][1]);
    put(e = row(), "det=");
    num(e, r, false);
    return r;
}
static q_t det3(mat_t const *m)
{
    q_t part[3], r = { 0, 1 };
    put(row(), "Along the top row, signs + - +");
    for(int j = 0; j < 3; j++) {
        int a = j ? 0 : 1, b = j == 2 ? 1 : 2;
        char t[40];
        part[j] = two(m->v[1][a], m->v[1][b], m->v[2][a], m->v[2][b]);
        expr_t *e = row();
        snprintf(t, sizeof t, "Without row 1, column %d: ", j + 1);
        put(e, t);
        two_text(e, m->v[1][a], m->v[1][b], m->v[2][a], m->v[2][b]);
        put(e, "=");
        num(e, part[j], false);
    }
    expr_t *e = row();
    put(e, "det=");
    for(int j = 0; j < 3; j++) {
        if(j) put(e, j == 1 ? "-" : "+");
        num(e, m->v[0][j], true);
        put(e, "\x01");
        num(e, part[j], true);
        q_t x = mul(m->v[0][j], part[j]);
        if(j != 1) x.n = -x.n;
        r = less(r, x);
    }
    put(e = row(), "det=");
    num(e, r, false);
    return r;
}

/*--- a Laplace transform, from the table ------------------------------------------------------------------------------------------------------*/
static int T, S;
static wx sum2(wx a, wx b) { return w_new(W_ADD, 0, a, b); }
static wx times(wx a, wx b) { return w_new(W_MUL, 0, a, b); }
static wx square(wx a) { return w_new(W_POW, 0, a, w_int(2)); }
static bool is_one(wx a) { return wn[a].op == W_NUM && !strcmp(w_name(a), "1"); }
static wx minus(wx a, wx b) { return wn[b].op == W_NEG ? sum2(a, w_copy(wn[b].kid)) : sum2(a, w_new(W_NEG, 0, b, 0)); }
/* a is k t: k, or 0 */
static wx rate(wx a)
{
    if(wn[a].op == W_SYM) return wn[a].sub == T ? w_int(1) : 0;
    if(wn[a].op == W_NEG) { wx k = rate(wn[a].kid); return !k ? 0 : wn[k].op == W_NEG ? w_copy(wn[k].kid) : w_new(W_NEG, 0, k, 0); }
    if(wn[a].op == W_DIV) { wx b = wn[wn[a].kid].next, k = w_has(b, T) ? 0 : rate(wn[a].kid); return k ? w_new(W_DIV, 0, k, w_copy(b)) : 0; }
    if(wn[a].op != W_MUL) return 0;
    wx r = w_new(W_MUL, 0, 0, 0);
    int n = 0;
    W_KIDS(k, a) if(w_has(k, T)) { if(wn[k].op != W_SYM || n++) return 0; } else w_add(r, w_copy(k));
    return n != 1 ? 0 : !wn[r].kid ? w_int(1) : !wn[wn[r].kid].next ? w_copy(wn[r].kid) : r;
}
/* (k t) again */
static wx by_t(wx k) { return is_one(k) ? w_sym(T) : wn[k].op == W_NEG ? w_new(W_NEG, 0, by_t(wn[k].kid), 0) : times(w_copy(k), w_sym(T)); }
typedef struct { wx k, shift, wave; int pow, kind; bool neg; } term_t;     /* k t^pow e^(shift t) sin, cos, sinh, cosh(wave t) */
static bool factor(wx a, term_t *t)
{
    static char const *const f[] = { "", "sin", "cos", "sinh", "cosh" };
    if(!w_has(a, T)) { if(wn[a].op == W_NEG) { t->neg = !t->neg; return factor(wn[a].kid, t); } if(!is_one(a)) t->k = t->k ? times(t->k, w_copy(a)) : w_copy(a); return true; }
    switch(wn[a].op) {
    case W_NEG: t->neg = !t->neg; return factor(wn[a].kid, t);
    case W_MUL: W_KIDS(x, a) if(!factor(x, t)) return false; return true;
    case W_DIV: { wx b = wn[wn[a].kid].next; if(w_has(b, T) || !factor(wn[a].kid, t)) return false;
        wx o = w_new(W_DIV, 0, w_int(1), w_copy(b)); t->k = t->k ? times(t->k, o) : o; return true; }
    case W_SYM: t->pow++; return true;
    case W_POW: { wx b = wn[a].kid, e = wn[b].next;
        if(wn[b].op == W_SYM && wn[b].sub == WS_E) { if(t->shift || !(t->shift = rate(e))) return false; return true; }
        if(wn[b].op != W_SYM || wn[e].op != W_NUM || !whole(w_name(e)) || atoi(w_name(e)) > 12) return false;
        t->pow += atoi(w_name(e));
        return true; }
    case W_CALL:
        if(w_is(a, "exp")) return !t->shift && (t->shift = rate(wn[a].kid));
        for(int i = 1; i < 5; i++) if(w_is(a, f[i])) return !t->kind && (t->wave = rate(wn[a].kid)) && (t->kind = i);
    }
    return false;
}
static bool laplace(wx a, wx val)
{
    wx f = w_arg(a, 0), v = w_arg(a, 1), s = w_arg(a, 2);
    if(!f || !v || !s || wn[v].op != W_SYM || wn[s].op != W_SYM || w_has(f, wn[s].sub)) return false;
    T = wn[v].sub; S = wn[s].sub;
    wx all = w_new(W_ADD, 0, 0, 0), first = wn[f].op == W_ADD ? wn[f].kid : f;
    int n = 0;
    put(row(), "Each part from the table:");
    for(wx k = first; k; k = wn[f].op == W_ADD ? wn[k].next : 0) {
        term_t t = { 0 };
        if(++n > 8 || !factor(k, &t) || (t.kind && t.pow)) return false;
        /* the table's own line, with s; then s-a for s when there is e^(at) */
        wx g = 0, G = 0, Gs = 0;
        for(int in = 0; in < 2; in++) {
            wx z = in && t.shift ? minus(w_sym(S), w_copy(t.shift)) : w_sym(S), top, bot;
            if(t.kind) {
                top = t.kind == 1 || t.kind == 3 ? w_copy(t.wave) : w_copy(z);
                bot = sum2(square(z), t.kind < 3 ? square(w_copy(t.wave)) : w_new(W_NEG, 0, square(w_copy(t.wave)), 0));
            }
            else {
                long m = 1;
                for(int i = 2; i <= t.pow; i++) m *= i;
                top = w_int(m);
                bot = t.pow ? w_new(W_POW, 0, z, w_int(t.pow + 1)) : z;
            }
            *(in ? &Gs : &G) = w_new(W_DIV, 0, top, bot);
        }
        static char const *const name[] = { "", "sin", "cos", "sinh", "cosh" };
        wx arg = t.kind ? by_t(t.wave) : 0;
        g = t.kind ? w_call(name[t.kind], arg) : !t.pow ? w_int(1) : t.pow == 1 ? w_sym(T) : w_new(W_POW, 0, w_sym(T), w_int(t.pow));
        expr_t *e;
        if(!t.shift || t.kind || t.pow) { e = row(); tree(e, g); put(e, " gives "); tree(e, G); }
        if(t.shift) {
            wx p = w_new(W_POW, 0, w_sym(WS_E), by_t(t.shift));
            e = row();
            if(t.kind || t.pow) { put(e, "With "); tree(e, p); put(e, ", "); tree(e, minus(w_sym(S), w_copy(t.shift))); put(e, " for "); tree(e, w_sym(S)); put(e, ": "); }
            else { tree(e, p); put(e, " gives "); }
            tree(e, Gs);
        }
        wx r = w_copy(Gs);
        if(t.k || t.neg) {
            wx k2 = t.k ? w_copy(t.k) : w_int(1);
            e = row(); put(e, "Times "); tree(e, t.neg ? w_new(W_NEG, 0, k2, 0) : k2);
            if(t.k) r = times(w_copy(t.k), r);
        }
        w_add(all, t.neg ? w_new(W_NEG, 0, r, 0) : r);
    }
    wx sum = n == 1 ? wn[all].kid : all;
    if(n > 1 || wn[sum].op != W_DIV) { put(row(), n > 1 ? "Added:" : "So:"); tree(row(), sum); }
    /* the same as the answer the page has, wherever s and the letters are */
    int same = 0;
    for(int i = 0; i < 12; i++) {
        double x, y;
        for(int j = 0; j < WS_COUNT; j++) { cw_env[j].re = .41 + .23 * ((i * 7 + j * 5) % 11); cw_env[j].im = 0; }
        cw_env[S].re = 9.3 + 1.7 * i;
        if(!w_real(sum, &x) || !w_real(val, &y)) continue;
        if(!(fabs(x - y) <= 1e-9 * (fabs(x) + fabs(y)) + 1e-14)) return false;
        same++;
    }
    return same >= 6;
}

static bool steps(wx a, wx val)
{
    static mat_t m;
    wx x = w_arg(a, 0);
    if(w_is(a, "laplace")) return laplace(a, val);
    bool const power = wn[a].op == W_POW && wn[wn[wn[a].kid].next].op == W_NEG && is_one(wn[wn[wn[a].kid].next].kid);
    if(power) x = wn[a].kid;
    if(!matrix(x, &m)) return false;
    if(w_is(a, "rref")) {
        reduce(&m, m.c);
        if(!bad && !cas_work_nrows) put(row(), "It is reduced already");
        return !bad && agrees(&m, 0, val);
    }
    if(w_is(a, "det") && m.r == m.c && (m.r == 2 || m.r == 3)) {
        q_t v, d = m.r == 2 ? det2(&m) : det3(&m);
        return !bad && number(val, &v) && v.n == d.n && v.d == d.d;
    }
    if((power || w_is(a, "inverse")) && m.r == m.c && m.r > 1) {
        if(m.r == 2) {
            q_t d = det2(&m), t = m.v[0][0];
            if(bad || !d.n) return false;
            m.v[0][0] = m.v[1][1]; m.v[1][1] = t;
            m.v[0][1].n = -m.v[0][1].n; m.v[1][0].n = -m.v[1][0].n;
            put(row(), "Swap a and d, change the signs of b and c:");
            show(&m);
            if(d.n != d.d) {
                expr_t *e = row();
                put(e, "Divide by det, "); num(e, d, false); put(e, ":");
                for(int i = 0; i < 4; i++) m.v[i / 2][i % 2] = over(m.v[i / 2][i % 2], d);
                show(&m);
            }
            return !bad && agrees(&m, 0, val);
        }
        for(int i = 0; i < m.r; i++) for(int j = 0; j < m.r; j++) m.v[i][m.r + j] = (q_t){ i == j, 1 };
        m.c = 2 * m.r;
        put(row(), "The identity beside it:");
        show(&m);
        reduce(&m, m.r);
        put(row(), "The inverse is the right half");
        return !bad && agrees(&m, m.r, val);
    }
    return false;
}
bool cw_steps(wx line, wx val)
{
    bad = false;
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    bool ok = line && val && steps(line, val) && !bad && !cw_full && cas_work_nrows > 0;
    if(!ok) drop();
    return ok;
}
