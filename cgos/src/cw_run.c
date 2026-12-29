/* V210CAS: one line of the CAS app worked out (cw.h). giac_run.h's giac answers; every answer that numbers can check is checked here, by
   CG100+ itself, before it is shown: an integral is differentiated or added up, a root is put in, a limit is walked up to. What fails is
   not shown. What can't be checked says so. */
#include "cw.h"
#include "os.h"
#include "cas.h"
#include "eval.h"
#include "giac_run.h"
#include "parts.h"
#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cw_out_t *R;
static int asked;                           /* what the last question to giac came to: GIAC_... */
static char *in_, *out_;                    /* its text and the answer's */
enum { IN = 6000, OUT = 12000, LIMIT_MS = 60000, DEEP = 6 };
static bool own_used;                       /* CG100+'s own maths answered one of them */

static wx no(int err, char const *why)
{
    if(!R->err) { R->err = err; snprintf(R->why, sizeof R->why, "%s", why ? why : ""); }
    return 0;
}
static wx math(char const *why) { return no(CW_MATH, why); }
static void note(char const *t)                 /* two at most, side by side */
{
    int n = (int)strlen(R->note);
    if(!n) snprintf(R->note, sizeof R->note, "%s", t);
    else if(!strstr(R->note, t) && !strchr(R->note, ';') && n + strlen(t) + 3 < 60) snprintf(R->note + n, sizeof R->note - (size_t)n, "; %s", t);
}
#define NOT_CHECKED "Not checked by CG100+"
static bool dead(void)
{
    if(!R->err && work_stop()) R->err = CW_STOP;
    if(!R->err && cw_full) no(CW_LONG, NULL);
    return R->err != 0;
}
static bool isnum(wx a, int n) { char t[12]; snprintf(t, sizeof t, "%d", n); return a && wn[a].op == W_NUM && !strcmp(w_name(a), t); }
static bool issym(wx a, int s) { return a && wn[a].op == W_SYM && wn[a].sub == s; }
static wx A2(int op, wx a, wx b) { return w_new(op, 0, w_copy(a), w_copy(b)); }
static wx minus(wx a, wx b) { return w_new(W_ADD, 0, w_copy(a), w_new(W_NEG, 0, w_copy(b), 0)); }
static bool is_name(int s) { return s < WS_LETTERS || s >= WS_C0; }
static wx rel(wx a, int r, wx b) { return w_new(W_REL, r, w_copy(a), w_copy(b)); }
static wx row_of(int op, int n, ...)
{
    va_list v;
    va_start(v, n);
    wx r = w_new(op, 0, 0, 0);
    while(n-- > 0) w_add(r, w_copy(va_arg(v, int)));
    va_end(v);
    return r;
}

/*--- giac asked ---------------------------------------------------------------------------------------------------------------------------------*/
uint8_t cw_assumed[WS_LETTERS];
bool cw_told;
static uint32_t told_at;
bool cw_cplx;
static bool trig_all, cplx_all;             /* giac was told to give every angle, to go into C: put back */

static int raw(char const *t)
{
    char o[96];
    int r = giac_run(t, o, sizeof o, 5000, 12);
#ifdef M2_HOST
    if(getenv("SIM_CASLOG")) fprintf(stderr, "TELL %s\t%d\t%s\n", t, r, o);
#endif
    return r;
}
/* giac keeps what it assumed on the way (x > 0 after an integral from 0 or from -inf), and an answer would hang on what was asked before
   it. purge() doesn't always find it, and other names don't help: its table is kept by the address of a name, and a new name can get the
   address of one that is gone. So after a question that can leave something giac starts again, which takes it 4 ms; as at every line,
   for Calculate asks it too. */
static bool soiled;
static void tell(void)
{
    char t[48];
    if(cw_told && !soiled && told_at == giac_starts()) return;
    giac_close();
    soiled = false;
    if(raw(trig_all ? "all_trig_solutions:=1" : "all_trig_solutions:=0") || raw(cplx_all ? "complex_mode:=1" : "complex_mode:=0")) return;
    for(int i = 0; i < WS_LETTERS; i++) {
        if(!cw_assumed[i]) continue;
        static char const *const how[] = { "", ">0", "<0", ">=0" };
        char l[16];
        w_giac(w_sym(i), l, sizeof l);
        if(cw_assumed[i] == AS_WHOLE) snprintf(t, sizeof t, "assume(%s,integer)", l);
        else snprintf(t, sizeof t, "assume(%s%s)", l, how[cw_assumed[i]]);
        raw(t);
    }
    cw_told = true;
    told_at = giac_starts();
}
static bool all_angles(bool on)
{
    if(on == trig_all) return true;
    if(raw(on ? "all_trig_solutions:=1" : "all_trig_solutions:=0")) return false;
    trig_all = on;
    return true;
}
static void into_c(bool on) { if(on != cplx_all && !raw(on ? "complex_mode:=1" : "complex_mode:=0")) cplx_all = on; }
void cw_leave(void)
{
    if(cw_told) giac_close();
    cw_told = false;
}
/* y(x), a function nobody defined: Calculate would read y times x */
static bool own_name(wx a)
{
    if(wn[a].op == W_DASH || (wn[a].op == W_CALL && !w_name(a)[1])) return true;
    W_KIDS(k, a) if(own_name(k)) return true;
    return false;
}
/* CG100+'s own symbolic maths asked: only without giac */
static wx ask_own(wx call)
{
    static char const *const names[][2] = { { "canonical_form", "compsq" }, { "lncollect", "logcombine" }, { "normal", "together" } };
    if(!cas_here() || own_name(call)) { asked = GIAC_ABSENT; return 0; }
    int n = w_cas(call, in_, IN);
    char *t = in_;
    if(n < 0) { asked = GIAC_MATH; return 0; }
    for(unsigned i = 0; i < 3; i++) {
        size_t k = strlen(names[i][0]);
        if(strncmp(in_, names[i][0], k) || in_[k] != '(') continue;
        snprintf(out_, OUT, "%s%s", names[i][1], in_ + k);
        t = out_;
        break;
    }
    expr_t *e = m2_new(NULL, 0, false);
    int code = EV_SYNTAX;
    wx a = 0;
    if(e && n < 250 && cas_line(t, e, &code)) {
        char lin[40];
        m2_to_linear(e, lin, sizeof lin);
        int low = 0;
        while(lin[low] >= 'a' && lin[low] <= 'z') low++;
        if(code == EV_OK && !strncmp(lin, "True", 4)) a = w_sym(WS_TRUE);
        else if(code == EV_OK && !cw_full && !(lin[0] >= 'A' && lin[0] <= 'Z' && lin[1] >= 'a' && lin[1] <= 'z' && lin[2] >= 'a' && lin[2] <= 'z')) a = w_line(e, NULL);
        /* its constant, which the note says: C, of the letters not in the question */
        if(a && w_is(call, "integrate") && !w_arg(call, 2) && !w_has(call, 2) && wn[a].op == W_ADD) {
            wx r = w_new(W_ADD, 0, 0, 0);
            W_KIDS(k, a) if(!issym(k, 2)) w_add(r, w_copy(k));
            a = wn[r].kid && wn[wn[r].kid].next ? r : wn[r].kid;
        }
        asked = a ? GIAC_OK : code == EV_STOP ? GIAC_BREAK : code == EV_MEMORY ? GIAC_MEMORY : GIAC_MATH;
        own_used = true;
        if(!a) snprintf(out_, OUT, "%s", ev_reason ? ev_reason : "");
    }
    else asked = GIAC_ABSENT;
    for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]);
    free(cas_work_rows); cas_work_rows = NULL; cas_work_nrows = 0;
    m2_free(e);
    return a;
}
static bool only_shorter;                   /* the answer is there, this is about a nicer way to write it: a few seconds, and no error if it is too hard */
static wx ask(wx call)
{
    if(dead() || !call) { asked = GIAC_BREAK; return 0; }
    if(!giac_on()) return ask_own(call);
    tell();
    int long_ = w_giac(call, in_, IN);
    if(long_ < 0) { no(CW_LONG, NULL); asked = GIAC_LONG; return 0; }
    static char const tidy_ones[] = " simplify expand diff factor normal evalf subst det tcollect texpand partfrac ";
    { char t[24]; snprintf(t, sizeof t, " %.20s ", w_name(call)); if(wn[call].op != W_CALL || !strstr(tidy_ones, t)) soiled = true; }
    asked = giac_run(in_, out_, OUT, only_shorter ? 8000 : LIMIT_MS, 12);
#ifdef M2_HOST
    if(getenv("SIM_CASLOG")) fprintf(stderr, "GIAC %s\t%d\t%s\n", in_, asked, out_);
#endif
    if(asked == GIAC_BREAK) { R->err = CW_STOP; return 0; }
    if(only_shorter && (asked == GIAC_MEMORY || asked == GIAC_LONG)) return 0;
    if(asked == GIAC_MEMORY) { no(CW_MEMORY, NULL); return 0; }
    if(asked == GIAC_LONG) { no(CW_SLOW, NULL); return 0; }
    if(asked) { soiled = true; return 0; }  /* (an error can leave it in C) */
    wx a = w_read(out_);
    if(!a && !cw_full) asked = GIAC_MATH;
    return a;
}
/* what went wrong, when nothing better is known */
static wx failed(char const *why)
{
    if(R->err) return 0;
    if(asked == GIAC_ABSENT || (!giac_on() && !strncmp(why, "No ", 3) && strncmp(why, "No value", 8) && strncmp(why, "No limit:", 9)) || (!giac_on() && strstr(why, "can't be solved"))) return no(CW_ABSENT, NULL);
    return math(why);
}
#define ASK1(name, a) ask(w_call(name, w_copy(a)))
static wx shorter(wx a)
{
    only_shorter = true;
    wx s = ASK1("simplify", a);
    only_shorter = false;
    return s;
}
static wx ask2(char const *name, wx a, wx b) { wx c = w_call(name, w_copy(a)); w_add(c, w_copy(b)); return ask(c); }
static wx ask3(char const *name, wx a, wx b, wx d) { wx c = w_call(name, w_copy(a)); w_add(c, w_copy(b)); w_add(c, w_copy(d)); return ask(c); }
static wx ask4(char const *name, wx a, wx b, wx d, wx e) { wx c = w_call(name, w_copy(a)); w_add(c, w_copy(b)); w_add(c, w_copy(d)); w_add(c, w_copy(e)); return ask(c); }

/*--- values: a number or a matrix of them ------------------------------------------------------------------------------------------------------*/
enum { MD = 6 };
typedef struct { int r, c; cz v[MD * MD]; } mat_t;      /* r 0: a number, v[0] */
static cz cadd(cz a, cz b) { cz r = { a.re + b.re, a.im + b.im }; return r; }
static cz csub(cz a, cz b) { cz r = { a.re - b.re, a.im - b.im }; return r; }
static cz cmul(cz a, cz b) { cz r = { a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re }; return r; }
static double cabs_(cz a) { return hypot(a.re, a.im); }
static cz cdiv(cz a, cz b) { double d = b.re * b.re + b.im * b.im; cz r = { (a.re * b.re + a.im * b.im) / d, (a.im * b.re - a.re * b.im) / d }; return r; }

static cz mdet(mat_t *m, mat_t *inv)            /* by elimination; m is used up; inv: its inverse */
{
    int n = m->r;
    cz d = { 1, 0 }, zero = { 0, 0 };
    if(inv) { inv->r = inv->c = n; for(int i = 0; i < n * n; i++) { inv->v[i] = zero; if(i % (n + 1) == 0) inv->v[i].re = 1; } }
    for(int k = 0; k < n; k++) {
        int p = k;
        for(int i = k + 1; i < n; i++) if(cabs_(m->v[i * n + k]) > cabs_(m->v[p * n + k])) p = i;
        if(cabs_(m->v[p * n + k]) < 1e-12) return zero;
        if(p != k) {
            d.re = -d.re; d.im = -d.im;
            for(int j = 0; j < n; j++) { cz t = m->v[k * n + j]; m->v[k * n + j] = m->v[p * n + j]; m->v[p * n + j] = t;
                if(inv) { t = inv->v[k * n + j]; inv->v[k * n + j] = inv->v[p * n + j]; inv->v[p * n + j] = t; } }
        }
        cz q = m->v[k * n + k];
        d = cmul(d, q);
        for(int j = 0; j < n; j++) { m->v[k * n + j] = cdiv(m->v[k * n + j], q); if(inv) inv->v[k * n + j] = cdiv(inv->v[k * n + j], q); }
        for(int i = 0; i < n; i++) {
            if(i == k) continue;
            cz f = m->v[i * n + k];
            for(int j = 0; j < n; j++) { m->v[i * n + j] = csub(m->v[i * n + j], cmul(f, m->v[k * n + j])); if(inv) inv->v[i * n + j] = csub(inv->v[i * n + j], cmul(f, inv->v[k * n + j])); }
        }
    }
    return d;
}
static bool mmul(mat_t const *a, mat_t const *b, mat_t *r)
{
    if(!a->r || !b->r) {
        mat_t const *m = a->r ? a : b, *s = a->r ? b : a;
        cz k = s->v[0];
        int n = m->r ? m->r * m->c : 1;
        mat_t t;
        t.r = m->r; t.c = m->c;
        for(int i = 0; i < n; i++) t.v[i] = cmul(k, m->v[i]);
        *r = t;
        return true;
    }
    if(a->c != b->r) return false;
    mat_t t;
    t.r = a->r; t.c = b->c;
    for(int i = 0; i < a->r; i++) for(int j = 0; j < b->c; j++) {
        cz s = { 0, 0 };
        for(int k = 0; k < a->c; k++) s = cadd(s, cmul(a->v[i * a->c + k], b->v[k * b->c + j]));
        t.v[i * b->c + j] = s;
    }
    *r = t;
    return true;
}
static bool has_list(wx a) { if(wn[a].op == W_LIST) return true; W_KIDS(k, a) if(has_list(k)) return true; return false; }
/* a's value now; [a,b,c] is a column */
static bool mval(wx a, mat_t *m)
{
    if(!a) return false;
    if(!has_list(a)) { m->r = m->c = 0; return w_eval(a, &m->v[0]); }
    wx k = wn[a].kid;
    switch(wn[a].op) {
    case W_LIST: {
        int rows = w_count(a), cols = k && wn[k].op == W_LIST ? w_count(k) : 1, i = 0;
        if(!rows || rows > MD || cols > MD || !cols) return false;
        m->r = rows; m->c = cols;
        for(; k; k = wn[k].next) {
            if(wn[k].op == W_LIST) {
                if(w_count(k) != cols) return false;
                W_KIDS(q, k) if(!w_eval(q, &m->v[i++])) return false;
            }
            else if(cols > 1 || !w_eval(k, &m->v[i++])) return false;
        }
        return true; }
    case W_ADD: {
        mat_t t;
        if(!mval(k, m)) return false;
        for(k = wn[k].next; k; k = wn[k].next) {
            if(!mval(k, &t) || t.r != m->r || t.c != m->c) return false;
            for(int i = 0; i < m->r * m->c; i++) m->v[i] = cadd(m->v[i], t.v[i]);
        }
        return true; }
    case W_MUL: {
        mat_t t;
        if(!mval(k, m)) return false;
        for(k = wn[k].next; k; k = wn[k].next) if(!mval(k, &t) || !mmul(m, &t, m)) return false;
        return true; }
    case W_NEG: if(!mval(k, m)) return false; for(int i = 0; i < m->r * m->c; i++) { m->v[i].re = -m->v[i].re; m->v[i].im = -m->v[i].im; } return true;
    case W_DIV: { mat_t t; if(!mval(k, m) || !mval(wn[k].next, &t) || t.r || cabs_(t.v[0]) == 0) return false; cz one = { 1, 0 }; t.v[0] = cdiv(one, t.v[0]); return mmul(m, &t, m); }
    case W_POW: {
        double n;
        mat_t b, t;
        if(!mval(k, &b) || b.r != b.c || !b.r || !w_real(wn[k].next, &n) || n != floor(n) || fabs(n) > 40) return false;
        if(n < 0) { t = b; if(cabs_(mdet(&t, &b)) == 0) return false; n = -n; }
        m->r = m->c = b.r;
        for(int i = 0; i < b.r * b.r; i++) { m->v[i].re = i % (b.r + 1) == 0; m->v[i].im = 0; }
        for(int i = 0; i < (int)n; i++) mmul(m, &b, m);
        return true; }
    }
    return false;
}
static double mbig(mat_t const *a) { double b = 0; int n = a->r ? a->r * a->c : 1; for(int i = 0; i < n; i++) b = fmax(b, cabs_(a->v[i])); return b; }
static bool mclose(mat_t const *a, mat_t const *b, double tol)
{
    if(a->r != b->r || a->c != b->c) return false;
    double most = fmax(mbig(a), mbig(b)) + 1e-9;
    int n = a->r ? a->r * a->c : 1;
    for(int i = 0; i < n; i++) if(cabs_(csub(a->v[i], b->v[i])) > tol * most + 1e-13) return false;
    return true;
}

/*--- values for the letters --------------------------------------------------------------------------------------------------------------------*/
static uint32_t seed;
static double rnd(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; }
/* set 0: from 0.3 to 2.7, 1: 0.05 to 0.95, 2: -3 to 3 */
static void letters_at(int set)
{
    for(int i = 0; i < WS_COUNT; i++) {
        double r = rnd(), v = set == 0 ? .3 + 2.4 * r : set == 1 ? .05 + .9 * r : 6 * r - 3;
        int as = i < WS_LETTERS ? cw_assumed[i] : i >= WS_N0 ? AS_WHOLE : 0;
        if(as == AS_POS || as == AS_NONNEG) v = fabs(v);
        if(as == AS_NEG) v = -fabs(v);
        if(as == AS_WHOLE) v = set == 2 ? floor(6 * r) - 2 : 1 + floor(4 * r);
        cw_env[i].re = v;
        cw_env[i].im = 0;
    }
}
enum { DIFFER, SAME, POSITIVE, UNKNOWN };           /* POSITIVE: for positive letters */
static bool has_i(wx a) { return w_has(a, WS_I) || w_has_call(a, "conj") || w_has_call(a, "arg") || w_has_call(a, "re"); }
static int same(wx a, wx b)
{
    if(!a || !b) return DIFFER;
    if(w_same(a, b)) return SAME;
    static mat_t x, y;
    int good = 0, tries = w_letters(a) || w_letters(b) ? 5 : 1;
    bool complex_ = has_i(a) || has_i(b), odd = false;
    seed = 12345;
    for(int set = 0; set < 3; set++) for(int i = 0; i < tries; i++) {
        letters_at(set);
        if(tries == 1 && set) break;
        if(!mval(a, &x)) continue;
        if(!complex_ && tries > 1 && !x.r && fabs(x.v[0].im) > 1e-9 * (1 + fabs(x.v[0].re))) continue;     /* no real value there: a root's or log's sides needn't agree */
        if(!mval(b, &y)) continue;
        double big = 0;
        if(!x.r) { cz t; big = w_most; w_eval(a, &t); big = fmax(big, w_most); }
        if(!mclose(&x, &y, 1e-7) && !(x.r == y.r && !x.r && cabs_(csub(x.v[0], y.v[0])) < 1e-10 * big)) {
            if(set == 2) { odd = true; continue; }
            return DIFFER;
        }
        good++;
    }
    return !good || (tries > 1 && good < 3) ? UNKNOWN : odd ? POSITIVE : SAME;
}
/* the shorter of the ways to write it */
static wx nicer(wx a)
{
    if(!a || dead()) return 0;
    wx t = w_tidy(a);
    if(w_size(t) < 3 || has_list(t)) return t;
    wx s = shorter(a);
    if(!s) return R->err ? 0 : t;
    s = w_tidy(s);
    return s && w_size(s) < w_size(t) && same(a, s) == SAME ? s : t;
}

/*--- added up between limits --------------------------------------------------------------------------------------------------------------------*/
static int V;                               /* the letter it goes along */
static wx F;
static bool at(double x, double *y) { cw_env[V].re = x; cw_env[V].im = 0; return w_real(F, y); }
enum { Q_OK, Q_DIVERGES, Q_UNSURE, Q_NOWHERE };

/* tanh-sinh from a to b, halved where it doesn't settle */
static double ts(double a, double b, double tol, int depth, double *err)
{
    double mid = (a + b) / 2, half = (b - a) / 2, y, s, was = 0, now = 0;
    s = at(mid, &y) ? y * M_PI / 2 : 0;
    double h = 1;
    for(int level = 0; level < 5; level++, h /= 2) {
        for(double t = h; t < 3.6; t += level ? 2 * h : h) {
            double u = M_PI / 2 * sinh(t), c = cosh(u), w = M_PI / 2 * cosh(t) / (c * c), d = half * (1 - tanh(u));
            if(at(b - d, &y)) s += w * y;
            if(at(a + d, &y)) s += w * y;
        }
        if(work_stop()) { *err = 1; return 0; }
        was = now;
        now = s * h * half;
        if(level > 1 && fabs(now - was) < tol) { *err += fabs(now - was); return now; }
    }
    if(!depth) { *err += fabs(now - was); return now; }
    return ts(a, mid, tol / 2, depth - 1, err) + ts(mid, b, tol / 2, depth - 1, err);
}
/* from a on to infinity (up 1) or to -infinity (-1) */
static double tail(double a, int up, double *err)
{
    double s = 0, was = 0, now = 0, y, h = .5;
    if(at(a + up, &y)) s = y * M_PI / 2;
    for(int level = 0; level < 5; level++, h /= 2) {
        for(double t = h; t < 4.5; t += level ? 2 * h : h) for(int sg = -1; sg <= 1; sg += 2) {
            double g = exp(M_PI / 2 * sinh(sg * t)), w = M_PI / 2 * cosh(t) * g;
            if(g > 1e80 || g < 1e-80) continue;
            if(at(a + up * g, &y) && y) s += w * y;
        }
        if(work_stop()) { *err = 1; return 0; }
        was = now;
        now = s * h;
        if(level > 1 && fabs(now - was) < 1e-10 * (1 + fabs(now))) break;
    }
    *err += fabs(now - was);
    return now;
}
/* does |f| rise like 1/h or faster at p, from the side sg? */
static bool blows(double p, int sg)
{
    double g[3], h = 1e-3, y;
    for(int i = 0; i < 3; i++, h /= 100) g[i] = at(p + sg * h * (1 + fabs(p)), &y) ? fabs(y) * h : 0;
    return g[2] > 1e-7 && g[2] > .5 * g[1] && g[1] > .3 * g[0];
}
/* does it stay as large as 1/x far out? */
static int far_out(int up)
{
    double y, g[2];
    for(int i = 0; i < 2; i++) {
        double x = up * (i ? 1e6 : 1e4), big = 0;
        int turns = 0, was = 0;
        for(int k = 0; k < 40; k++) {
            if(!at(x + k * .73, &y)) return k ? Q_UNSURE : Q_OK;      /* (e^(x^2) overflows: seen below) */
            big = fmax(big, fabs(y));
            int s = (y > 0) - (y < 0);
            if(s && was && s != was) turns++;
            if(s) was = s;
        }
        if(turns > 2) return Q_UNSURE;
        g[i] = big * fabs(x);
    }
    return g[1] > 1e-7 && g[1] > .55 * g[0] ? Q_DIVERGES : Q_OK;
}
static int quad(wx f, int v, double a, double b, double *val)
{
    F = f; V = v;
    double sign = 1, y;
    if(a > b) { double t = a; a = b; b = t; sign = -1; }
    if(a == b) { *val = 0; return Q_OK; }
    double lo = isinf(a) ? (isinf(b) ? -30 : b - 40) : a, hi = isinf(b) ? (isinf(a) ? 30 : a + 40) : b, cut[14];
    int n = 0, gone = 0;
    if(isinf(b)) {
        int r = far_out(1);
        if(r) return r;
        for(double x = isinf(a) ? 1 : a + 1; x < 1e5; x += fabs(x) * .5 + .5) if(at(x, &y) && fabs(y) > 1e60) return Q_DIVERGES;
        if(!at(hi, &y) && !at(hi * 3, &y)) return Q_UNSURE;
    }
    if(isinf(a)) { int r = far_out(-1); if(r) return r; }
    if(!isinf(a) && blows(a, 1)) return Q_DIVERGES;
    if(!isinf(b) && blows(b, -1)) return Q_DIVERGES;
    enum { STEPS = 240 };
    double w = (hi - lo) / STEPS, p2 = 0, p1 = 0;
    bool g2 = false, g1 = false;
    for(int i = 1; i < STEPS && !work_stop(); i++) {
        double x = lo + w * (i + .0137), p0;
        bool g0 = at(x, &p0);
        p0 = fabs(p0);
        gone = g0 ? 0 : gone + 1;
        if(gone > 1) return Q_NOWHERE;
        if((g1 && g2 && g0 && p1 >= p2 && p1 >= p0 && p1 > 0) || (!g1 && i > 2)) {
            double l = x - 2 * w, r = x, q = .381966;            /* up its peak, to see if it has a top */
            for(int k = 0; k < 90; k++) {
                double m1 = l + q * (r - l), m2 = r - q * (r - l), y1, y2;
                bool a1 = at(m1, &y1), a2 = at(m2, &y2);
                if(!a1 || (a2 && fabs(y1) > fabs(y2))) r = m2;
                else l = m1;
            }
            double p = (l + r) / 2;
            if(fabs(p - round(p * 720) / 720) < 1e-9) p = round(p * 720) / 720;
            if(blows(p, 1) || blows(p, -1)) return Q_DIVERGES;
            double top;
            if((!at(p, &top) || fabs(top) > 50 * (fmin(p2, p0) + 1e-9)) && n < 14 && p > lo && p < hi) cut[n++] = p;
        }
        p2 = p1; g2 = g1; p1 = p0; g1 = g0;
    }
    /* 0, and the ends of what was looked through, are places to halve at */
    double s = 0, err = 0, from = isinf(a) ? (isinf(b) ? 0 : b - 1) : a, to = isinf(b) ? (isinf(a) ? 0 : a + 1) : b;
    double rough = 1e-9;
    if(isinf(a)) s += tail(from, -1, &err);
    if(isinf(b)) s += tail(to, 1, &err);
    for(int i = 0; i <= n && to > from; i++) {
        double e = i < n && cut[i] < to ? cut[i] : to;
        if(e <= from) continue;
        s += ts(from, e, rough, 7, &err);
        from = e;
    }
    if(isinf(a) || isinf(b)) for(int i = 0; i < n; i++) if((isinf(a) && cut[i] < (isinf(b) ? 0 : b - 1)) || (isinf(b) && cut[i] > to)) err = 1;
    if(work_stop()) return Q_UNSURE;
    *val = s * sign;
    return isfinite(s) && err < 1e-6 * (1 + fabs(s)) ? Q_OK : Q_UNSURE;
}
static double end_of(wx a)                          /* a limit's value: a number or infinite; NAN */
{
    double v;
    if(issym(a, WS_INF) || issym(a, WS_OO)) return INFINITY;
    if(wn[a].op == W_NEG && (issym(wn[a].kid, WS_INF) || issym(wn[a].kid, WS_OO))) return -INFINITY;
    return w_real(a, &v) ? v : NAN;
}
static bool infinite(wx a) { return a && (issym(a, WS_INF) || issym(a, WS_OO) || (wn[a].op == W_NEG && infinite(wn[a].kid))); }
static bool nowhere(wx a) { return !a || w_has(a, WS_UNDEF); }

static wx number_of(double v)
{
    char t[40];
    if(!isfinite(v)) return 0;
    if(fabs(v) < 1e-300) v = 0;
    snprintf(t, sizeof t, "%.10g", fabs(v));
    wx a = w_num(t, (int)strlen(t));
    return v < 0 ? w_new(W_NEG, 0, a, 0) : a;
}
static wx decimal(double v) { R->approx = true; return number_of(v); }

/* "if a≠0" for the letters an answer has under a fraction bar (not: letter v) */
static bool plain_text(wx a, char *t, int size, bool in)
{
    int n = (int)strlen(t);
    if(n > size - 8) return false;
    switch(wn[a].op) {
    case W_NUM: if(strlen(w_name(a)) > 8) return false; strcat(t, w_name(a)); return true;
    case W_SYM:
        if(wn[a].sub < 26) { t[n] = (char)('a' + wn[a].sub); t[n + 1] = 0; return true; }
        if(wn[a].sub > WS_PI) return false;
        strcat(t, wn[a].sub == WS_X ? "\x90" : wn[a].sub == WS_THETA ? "\xE6\x47" : wn[a].sub == WS_R ? "r" : "\xE6\x4F");
        return true;
    case W_ADD:
        if(in) strcat(t, "(");
        W_KIDS(k, a) { if(k != wn[a].kid && wn[k].op != W_NEG) strcat(t, "+"); if(!plain_text(k, t, size, false)) return false; }
        if(in) strcat(t, ")");
        return true;
    case W_MUL: W_KIDS(k, a) if(!plain_text(k, t, size, true)) return false; return true;
    case W_NEG: strcat(t, "-"); return plain_text(wn[a].kid, t, size, true);
    case W_POW: if(!plain_text(wn[a].kid, t, size, true) || !isnum(wn[wn[a].kid].next, 2)) return false; strcat(t, "\xE5\xC2"); return true;
    }
    return false;
}
static wx bottom(wx a, int v)
{
    if(wn[a].op == W_DIV) { wx b = wn[wn[a].kid].next; if(w_letters(b) && !w_has(b, v) && !issym(b, WS_C0)) return b; }
    if(wn[a].op == W_POW) { wx b = wn[a].kid, e = wn[b].next; if(wn[e].op == W_NEG && w_letters(b) && !w_has(b, v)) return b; }
    W_KIDS(k, a) { wx b = bottom(k, v); if(b) return b; }
    return 0;
}
static void letters_note(wx a, int v)
{
    wx b = bottom(a, v);
    if(!b) return;
    if(wn[b].op == W_MUL && wn[wn[b].kid].op == W_NUM && !wn[wn[wn[b].kid].next].next) b = wn[wn[b].kid].next;
    if(wn[b].op == W_POW && w_letters(wn[b].kid)) b = wn[b].kid;
    if(wn[b].op == W_SYM && wn[b].sub < WS_LETTERS && cw_assumed[wn[b].sub] && cw_assumed[wn[b].sub] <= AS_NEG) return;
    char t[48] = "Only if ";
    if(plain_text(b, t, 40, false)) strcat(t, "\x11""0");
    else strcpy(t, "Only where no bottom is 0");
    note(t);
}

/*--- the letter a command goes along -----------------------------------------------------------------------------------------------------------*/
static int first_letter(wx a)
{
    if(wn[a].op == W_SYM && wn[a].sub < WS_LETTERS) return wn[a].sub;
    W_KIDS(k, a) { int s = first_letter(k); if(s >= 0) return s; }
    return -1;
}
/* x if it is in it, else the only letter there is */
static int letter_of(wx a)
{
    if(w_has(a, WS_X)) return WS_X;
    int s = first_letter(a);
    if(s < 0) return WS_X;
    for(int i = 0; i < WS_LETTERS; i++) if(i != s && w_has(a, i)) return -1;
    return s;
}
static int arg_letter(wx call, int i)
{
    wx a = w_arg(call, i);
    if(!a) { int s = letter_of(w_arg(call, 0)); if(s < 0) math("Say which letter: ,x) at the end"); return s; }
    if(wn[a].op == W_REL && wn[a].sub == WR_EQ) a = wn[a].kid;
    if(wn[a].op != W_SYM || wn[a].sub >= WS_LETTERS) { math("A letter belongs there, such as x"); return -1; }
    return wn[a].sub;
}
static bool angles_in(wx a, int v)          /* sin, cos or tan of something with it */
{
    if((w_is(a, "sin") || w_is(a, "cos") || w_is(a, "tan")) && w_has(a, v)) return true;
    W_KIDS(k, a) if(angles_in(k, v)) return true;
    return false;
}
static bool degree_trap(wx a)               /* sin(30): a plain number that was meant in degrees? */
{
    if(w_is(a, "sin") || w_is(a, "cos") || w_is(a, "tan")) { wx k = wn[a].kid; if(!w_letters(k) && !w_has(k, WS_PI) && !isnum(k, 0)) return true; }
    W_KIDS(k, a) if(degree_trap(k)) return true;
    return false;
}

/*--- derivatives, integrals --------------------------------------------------------------------------------------------------------------------*/
static cz g_at(wx f, int v, double x, bool *good) { cz r; cw_env[v].re = x; cw_env[v].im = 0; *good = *good && w_eval(f, &r); return r; }
/* is d f'? SAME, DIFFER, UNKNOWN */
static int is_slope(wx f, wx d, int v)
{
    int good = 0;
    seed = 777;
    for(int i = 0; i < 16 && good < 5; i++) {
        letters_at(i % 3);
        double x = cw_env[v].re, re[2], im[2], big = 0;
        if(v < WS_LETTERS && cw_assumed[v] == AS_WHOLE) x += .37;
        bool ok = true;
        cz y;
        for(int j = 0; j < 2; j++) {                /* two sizes of step: they must agree, or this is no place to measure */
            double h = j ? 5e-4 : 1e-3;
            cz a = g_at(f, v, x + h, &ok), b = g_at(f, v, x - h, &ok), c = g_at(f, v, x + 2 * h, &ok), e = g_at(f, v, x - 2 * h, &ok);
            re[j] = (8 * (a.re - b.re) - (c.re - e.re)) / (12 * h);
            im[j] = (8 * (a.im - b.im) - (c.im - e.im)) / (12 * h);
            big = fmax(big, cabs_(a));
        }
        if(!ok) continue;
        cw_env[v].re = x;
        if(!w_eval(d, &y)) continue;
        double size = hypot(re[1], im[1]) + cabs_(y) + 1e-6, rough = hypot(re[0] - re[1], im[0] - im[1]) + big * 1e-11;
        if(rough > 1e-5 * size) continue;
        if(hypot(re[1] - y.re, im[1] - y.im) > 1e-4 * size) return DIFFER;
        good++;
    }
    return good >= 2 ? SAME : UNKNOWN;
}
static wx run_diff(wx c)
{
    wx f = w_arg(c, 0), ls = w_arg(c, 1);
    int unsure = 0;
    if(!f) return no(CW_SYNTAX, NULL);
    if(wn[f].op == W_LIST) {                        /* (a vector's: each part) */
        wx r = w_new(W_LIST, 0, 0, 0);
        W_KIDS(k, f) { wx one = w_call("diff", w_copy(k)); for(wx l = ls; l; l = wn[l].next) w_add(one, w_copy(l)); wx d = run_diff(one); if(!d) return 0; w_add(r, d); }
        return r;
    }
    if(wn[f].op == W_REL) return math("An equation has no derivative");
    wx g = f;
    int v = -1;
    if(!ls) { v = letter_of(f); if(v < 0) return math("Say which letter: diff(...,x)"); }
    for(bool first = true; ls || first; first = false) {
        int times = 1;
        if(ls) {
            if(wn[ls].op == W_NUM && v >= 0) { times = atoi(w_name(ls)) - 1; }
            else if(wn[ls].op == W_SYM && wn[ls].sub < WS_LETTERS) v = wn[ls].sub;
            else return math("diff(sum,letter) or diff(sum,letter,times)");
            ls = wn[ls].next;
        }
        if(times < 0 || times > 12) return math("1 to 13 times");
        while(times--) {
            wx d = ask2("diff", g, w_sym(v));
            if(!d) return failed("No derivative was found");
            int r = is_slope(g, d, v);
            if(r == DIFFER) return math("No answer that passed CG100+'s check");
            unsure |= r == UNKNOWN;
            g = w_tidy(d);
        }
    }
    if(unsure) note(NOT_CHECKED);
    return nicer(g);
}
#define IS(t) (!strcmp(n, t))
static wx slope(wx f, wx l) { wx d = w_call("diff", w_copy(f)); w_add(d, w_copy(l)); return f && l ? run_diff(d) : 0; }
static wx run_slopes(char const *n, wx c)           /* grad, divergence, curl ... made of derivatives, each checked */
{
    wx f = w_arg(c, 0), l = w_arg(c, 1);
    bool field = IS("divergence") || IS("curl");
    int k = l ? w_count(l) : 0;
    if(!f || !l || wn[l].op != W_LIST || field != (wn[f].op == W_LIST) || (field && w_count(f) != k) || (IS("curl") && k != 3)) return math(field ? "Such as ([x\xE5\xC2,y],[x,y])" : "Such as (x\xE5\xC2y,[x,y])");
    if(IS("grad") || IS("hessian")) {
        wx r = w_new(W_LIST, 0, 0, 0);
        W_KIDS(v, l) {
            wx d = slope(f, v), row = IS("hessian") ? w_new(W_LIST, 0, 0, 0) : 0;
            if(!d) return 0;
            if(row) W_KIDS(u, l) { wx e = slope(d, u); if(!e) return 0; w_add(row, e); }
            w_add(r, row ? row : d);
        }
        return r;
    }
    if(IS("curl")) {
        wx r = w_new(W_LIST, 0, 0, 0);
        for(int i = 0; i < 3; i++) {
            int a = (i + 1) % 3, b = (i + 2) % 3;
            wx p = slope(w_arg(f, b), w_arg(l, a)), q = R->err ? 0 : slope(w_arg(f, a), w_arg(l, b)), t = p && q ? nicer(minus(p, q)) : 0;
            if(!t) return 0;
            w_add(r, t);
        }
        return r;
    }
    wx sum = w_new(W_ADD, 0, 0, 0);
    for(int i = 0; i < k; i++) {
        wx d = slope(field ? w_arg(f, i) : f, w_arg(l, i));
        if(d && !field) d = slope(d, w_arg(l, i));
        if(!d) return 0;
        w_add(sum, d);
    }
    return nicer(sum);
}
#undef IS
/* the first piecewise(v<c,A,B) in f: *c where it changes, *l and *r f with its two sides */
static bool two_sides(wx f, int v, wx *c, wx *l, wx *r)
{
    if((w_is(f, "piecewise") || w_is(f, "when")) && w_count(f) == 3) {
        wx t = wn[f].kid, x = wn[t].kid, y;
        if(wn[t].op != W_REL || wn[t].sub == WR_EQ || wn[t].sub == WR_NE) return false;
        y = wn[x].next;
        bool less = wn[t].sub == WR_LT || wn[t].sub == WR_LE;
        if(!issym(x, v)) { wx q = x; x = y; y = q; less = !less; }
        if(!issym(x, v) || w_letters(y)) return false;
        *c = w_copy(y);
        *l = w_copy(w_arg(f, less ? 1 : 2)); *r = w_copy(w_arg(f, less ? 2 : 1));
        return true;
    }
    int i = 0;
    W_KIDS(k, f) {
        wx p, q;
        if(two_sides(k, v, c, &p, &q)) {
            wx s[2];
            for(int j = 0; j < 2; j++) { s[j] = w_new(wn[f].op, wn[f].sub, 0, 0); wn[s[j]].val = wn[f].val; int m = 0; W_KIDS(o, f) { w_add(s[j], m == i ? (j ? q : p) : w_copy(o)); m++; } }
            *l = s[0]; *r = s[1];
            return true;
        }
        i++;
    }
    return false;
}
static wx run_definite(wx f, int v, wx a, wx b)
{
    wx c, fl, fr;
    double pa = end_of(a), pb = end_of(b), pc;
    if(two_sides(f, v, &c, &fl, &fr) && w_real(c, &pc) && pa < pb) {
        if(pc <= pa) return run_definite(fr, v, a, b);
        if(pc >= pb) return run_definite(fl, v, a, b);
        wx p = run_definite(fl, v, a, c), q = p ? run_definite(fr, v, c, b) : 0;
        return q ? nicer(w_new(W_ADD, 0, p, q)) : 0;
    }
    bool letters = w_letters(a) || w_letters(b), num;
    for(int i = 0; i < WS_COUNT && !letters; i++) if(i != v && (i < WS_LETTERS || i >= WS_C0) && w_has(f, i)) letters = true;
    double lo, hi, want = 0;
    int q;
    if(!letters) {
        lo = end_of(a); hi = end_of(b);
        if(isnan(lo) || isnan(hi)) return math("The limits must be real numbers");
        q = has_i(f) ? Q_UNSURE : quad(f, v, lo, hi, &want);
        if(dead()) return 0;
        if(q == Q_DIVERGES) return math("No value: the integral diverges");
        if(q == Q_NOWHERE) return math("Undefined between the limits");
    }
    else {
        letters_at(0);
        lo = end_of(a); hi = end_of(b);
        q = isnan(lo) || isnan(hi) || has_i(f) ? Q_UNSURE : quad(f, v, lo, hi, &want);
        if(q == Q_DIVERGES) return math("No value: the integral diverges");
    }
    num = q == Q_OK;
    wx r = ask4("integrate", f, w_sym(v), a, b);
    if(R->err) return 0;
    if(!r || nowhere(r) || w_has_call(r, "integrate") || w_has_call(r, "rootof") || w_has_call(r, "limit")) {
        if(num && !letters) { note("No exact form: a decimal"); return decimal(want); }
        if(r && nowhere(r) && q != Q_UNSURE) return math("No value: the integral diverges");
        return failed(letters ? "No answer found. Assume letters > 0?" : "No answer found");
    }
    if(infinite(r)) return q == Q_OK ? decimal(want) : math("No value: the integral diverges");
    if(num) {
        double got = NAN, size = 0;
        bool bad_ = false;
        for(int t = 0; t < (letters ? 3 : 1) && !bad_; t++) {
            if(letters) {
                seed = 99 + (uint32_t)t * 7; letters_at(t == 1);
                lo = end_of(a); hi = end_of(b);
                if(isnan(lo) || isnan(hi) || quad(f, v, lo, hi, &want) != Q_OK) continue;
            }
            got = w_term(r, &size);
            if(isnan(got) || fabs(got - want) > 2e-6 * (1 + fabs(want)) + 1e-11 * size) bad_ = true;
            if(dead()) return 0;
        }
        if(bad_ && !letters) { note("No exact form: a decimal"); return decimal(quad(f, v, lo, hi, &want) == Q_OK ? want : NAN); }
        if(bad_) return math("No answer that passed CG100+'s check");
        for(int t = 0; letters && t < 4; t++) {     /* and with letters below 0? */
            seed = 160 + (uint32_t)t * 7; letters_at(2);
            lo = end_of(a); hi = end_of(b);
            int k = isnan(lo) || isnan(hi) ? Q_UNSURE : quad(f, v, lo, hi, &want);
            if(dead()) return 0;
            if(k == Q_UNSURE) continue;
            got = w_term(r, &size);
            if(k != Q_OK || isnan(got) || fabs(got - want) > 2e-6 * (1 + fabs(want)) + 1e-11 * size) { note("For letters above 0"); break; }
        }
    }
    else note(NOT_CHECKED);
    r = nicer(r);
    if(r && letters) letters_note(r, v);
    return r;
}
static wx run_integrate(wx c)
{
    wx f = w_arg(c, 0), a = w_arg(c, 2), b = w_arg(c, 3);
    if(!f) return no(CW_SYNTAX, NULL);
    int v = arg_letter(c, 1);
    if(v < 0) return 0;
    if(wn[f].op == W_REL || has_list(f)) return math("Integrate one sum at a time");
    if(a) return b ? run_definite(f, v, a, b) : math("integrate(sum,letter,from,to)");
    wx r = ask2("integrate", f, w_sym(v));
    if(R->err) return 0;
    if(!r || nowhere(r) || w_has_call(r, "integrate") || w_has_call(r, "rootof")) return failed("No exact integral was found");
    int ok = is_slope(r, f, v);
    if(ok == DIFFER) {                              /* (one it can't put right by itself: the sum opened out first) */
        wx f2 = ASK1("simplify", f);
        r = f2 ? ask2("integrate", f2, w_sym(v)) : 0;
        if(R->err) return 0;
        if(!r || w_has_call(r, "integrate") || (ok = is_slope(r, f, v)) == DIFFER) return math("No answer that passed CG100+'s check");
    }
    wx t = w_tidy(r), s = w_size(t) > 3 ? shorter(r) : 0;
    if(R->err) return 0;
    if(s && w_size(s = w_tidy(s)) < w_size(t) && is_slope(s, f, v) == SAME) t = s;
    if(ok == UNKNOWN) note(NOT_CHECKED);
    letters_note(t, v);
    note("+ c, any constant");
    return t;
}

/*--- limits, series, sums ----------------------------------------------------------------------------------------------------------------------*/
/* where f goes on the way to p from the side sg (infinite p: outwards). false: can't be seen */
static bool heading(wx f, int v, double p, int sg, double *to)
{
    double y[7];
    int n = 0;
    F = f; V = v;
    for(int i = 0; i < 7; i++) {
        double x = isinf(p) ? (p > 0 ? 1 : -1) * pow(10, .5 * i + 1.5) : p + sg * (1 + fabs(p)) * pow(10, -.5 * i - 1.5);
        if(!at(x, &y[n])) { if(isinf(p) && n > 2) break; return false; }
        n++;
    }
    double d1 = y[n - 1] - y[n - 2], d2 = y[n - 2] - y[n - 3];
    if(fabs(y[n - 1]) > 1e2 && fabs(y[n - 1]) > 1.8 * fabs(y[n - 2]) && fabs(y[n - 2]) > 1.8 * fabs(y[n - 3])) { *to = y[n - 1] > 0 ? INFINITY : -INFINITY; return true; }
    if(fabs(d1) < 1e-9 * (1 + fabs(y[n - 1]))) { *to = y[n - 1]; return true; }
    double q = d1 / d2;
    if(!(fabs(q) < .6)) return false;
    *to = y[n - 1] + d1 * q / (1 - q);
    return fabs(d1) < .05 * (1 + fabs(*to));
}
static wx one_limit(wx f, int v, wx p, int sg)
{
    wx c = w_call("limit", w_copy(f));
    w_add(c, w_sym(v)); w_add(c, w_copy(p));
    if(sg) w_add(c, w_int(sg));
    return ask(c);
}
static wx run_limit(wx c)
{
    wx f = w_arg(c, 0), p = w_arg(c, 2), side = w_arg(c, 3);
    wx l = w_arg(c, 1);
    if(l && wn[l].op == W_REL) { side = p; p = wn[wn[l].kid].next; }
    if(!f || !p) return math("limit(sum,letter,value)");
    int v = arg_letter(c, 1), sg = 0;
    if(v < 0) return 0;
    if(side) { double s; if(!w_real(side, &s) || !s) return math("The side is 1 (above) or -1 (below)"); sg = s > 0 ? 1 : -1; }
    if(issym(p, WS_OO)) p = w_sym(WS_INF);
    wx r = one_limit(f, v, p, sg);
    if(R->err) return 0;
    if(asked == GIAC_ABSENT) return no(CW_ABSENT, NULL);
    if(!sg && !infinite(p) && (!r || issym(r, WS_OO) || nowhere(r))) {
        wx a = one_limit(f, v, p, -1), b = R->err ? 0 : one_limit(f, v, p, 1);
        if(R->err) return 0;
        if(a && b && !nowhere(a) && !nowhere(b) && !w_has_call(a, "bounded_function") && !w_has_call(b, "bounded_function")) {
            if(same(a, b) == SAME || (infinite(a) && w_same(a, b))) r = a;
            else {
                char t[72] = "No limit: ";
                bool ok = true;
                for(int i = 0; i < 2 && ok; i++) {
                    wx q = i ? b : a;
                    if(wn[q].op == W_NEG && infinite(q)) { strcat(t, "-"); q = wn[q].kid; }
                    if(infinite(q)) strcat(t, "\x7F\x53");
                    else ok = plain_text(w_tidy(q), t, 40, false);
                    strcat(t, i ? " above" : " below, ");
                }
                return math(ok ? t : "No limit: the two sides differ");
            }
        }
    }
    if(!r || nowhere(r)) return failed("No limit was found");
    if(w_has_call(r, "bounded_function")) return math("No limit: it keeps swinging");
    if(w_has_call(r, "limit")) return failed("No limit was found");
    /* walked up to */
    int seen = 0;
    for(int t = 0; t < 2; t++) {
        seed = 31 + (uint32_t)t; letters_at(0);
        double q = end_of(p), to, want = end_of(r);
        if(isnan(q) || isnan(want)) break;
        for(int s = -1; s <= 1; s += 2) {
            if((sg && s != sg) || (isinf(q) && s > 0)) continue;
            if(!heading(f, v, q, s, &to)) continue;
            if(isinf(to) != isinf(want) || (isinf(to) ? to != want : fabs(to - want) > .02 * (1 + fabs(want)))) {
                if(isinf(to) != isinf(want) && fabs(end_of(r)) > 50) continue;
                return math("No answer that passed CG100+'s check");
            }
            seen++;
        }
    }
    if(!seen) note(NOT_CHECKED);
    return infinite(r) ? w_copy(r) : nicer(r);
}
static wx without(wx a, char const *call)           /* a sum's terms that don't have it */
{
    if(wn[a].op != W_ADD) return w_copy(a);
    wx r = w_new(W_ADD, 0, 0, 0);
    W_KIDS(k, a) if(!w_has_call(k, call)) w_add(r, w_copy(k));
    return !wn[r].kid ? w_int(0) : wn[wn[r].kid].next ? r : wn[r].kid;
}
static wx run_series(wx c)
{
    wx f = w_arg(c, 0), l = w_arg(c, 1), n = w_arg(c, 2), p = 0;
    if(!f) return no(CW_SYNTAX, NULL);
    int v = arg_letter(c, 1);
    if(v < 0) return 0;
    if(l && wn[l].op == W_REL) p = w_copy(wn[wn[l].kid].next);
    else if(w_arg(c, 3)) { p = n; n = w_arg(c, 3); }
    else p = w_int(0);
    double k = 5, x0;
    if(n && (!w_real(n, &k) || k != floor(k) || k < 0 || k > 20)) return math("The highest power: 0 to 20");
    wx r = ask3("series", f, rel(w_sym(v), WR_EQ, p), w_int((long)k));
    if(!r) return failed("No series was found there");
    if(nowhere(r) || w_has(r, WS_OO)) return failed("No series was found there");
    r = without(r, "order_size");
    /* the powers past the one asked for */
    if(wn[r].op == W_ADD) {
        wx keep = w_new(W_ADD, 0, 0, 0);
        W_KIDS(t, r) {
            letters_at(0);
            double a, b; bool good = true;
            if(w_real(p, &x0)) {
                a = g_at(t, v, x0 + 1e-2, &good).re; b = g_at(t, v, x0 + 2e-2, &good).re;
                if(good && a && b / a > 0 && log2(b / a) > k + .5) continue;
            }
            w_add(keep, w_copy(t));
        }
        if(wn[keep].kid) r = wn[wn[keep].kid].next ? keep : wn[keep].kid;
    }
    letters_at(0);
    if(w_real(p, &x0)) {                            /* what is left out shrinks as the next power does */
        bool good = true;
        double h = .08, e[2];
        for(int i = 0; i < 2; i++, h /= 2) { cz a = g_at(f, v, x0 + h, &good), b = g_at(r, v, x0 + h, &good); e[i] = hypot(a.re - b.re, a.im - b.im) / (1 + fabs(a.re)); }
        if(!good) note(NOT_CHECKED);
        else if(e[1] > 1e-11 && e[1] > e[0] / pow(2, k + .3)) return math("No answer that passed CG100+'s check");
    }
    else note(NOT_CHECKED);
    char t[60];
    snprintf(t, sizeof t, "Up to power %d; more terms follow", (int)k);
    note(t);
    wx out = wn[r].op == W_ADD ? w_new(W_ADD, 0, 0, 0) : w_tidy(r);
    if(wn[r].op == W_ADD) W_KIDS(t2, r) w_add(out, w_tidy(t2));
    return out;
}
static bool add_up(wx f, int v, double a, double b, bool times, double *s)
{
    double y, last = 1;
    F = f; V = v;
    *s = times;
    for(double k = a; k <= b; k++) { if(!at(k, &y)) { if(k > a + 50 && fabs(last) < 1e-15) return true; return false; } last = y; if(times) *s *= y; else *s += y; if(((int)k & 63) == 0 && work_stop()) return false; }
    return true;
}
static wx run_sum(wx c, bool times)
{
    wx f = w_arg(c, 0), a = w_arg(c, 2), b = w_arg(c, 3);
    char const *name = times ? "product" : "sum";
    if(!f || !a || !b) return math(times ? "product(term,letter,from,to)" : "sum(term,letter,from,to)");
    int v = arg_letter(c, 1);
    if(v < 0) return 0;
    bool letters = w_letters(a) || w_letters(b);
    for(int i = 0; i < WS_COUNT && !letters; i++) if(i != v && is_name(i) && w_has(f, i)) letters = true;
    double lo = end_of(a), hi = end_of(b), s = 0;
    if(!letters) {
        if(isnan(lo) || lo != floor(lo) || isnan(hi) || (!isinf(hi) && hi != floor(hi))) return math("From and to must be whole numbers");
        if(hi < lo) return w_int(times);
        if(isinf(hi) && !times) {
            /* a term that doesn't go to 0: no sum */
            double y[2] = { 0, 0 }; bool good = true;
            for(int i = 0; i < 2; i++) for(int j = 0; j < 24 && good; j++) y[i] = fmax(y[i], fabs(g_at(f, v, floor(lo) + (i ? 1000000 : 1000) + j, &good).re));
            if(good && y[0] > 1e-9 && y[1] > .8 * y[0]) return math("No value: the sum diverges");
        }
    }
    wx r = ask4(name, f, w_sym(v), a, b);
    if(R->err) return 0;
    if(!r || nowhere(r) || w_has_call(r, name) || infinite(r)) {
        if(infinite(r)) return math("No value: the sum diverges");
        if(!letters && !isinf(hi) && hi - lo < 5000 && add_up(f, v, lo, hi, times, &s)) { note("No exact form: a decimal"); return decimal(s); }
        return failed(r && nowhere(r) ? "No value: the sum diverges" : "No answer found");
    }
    int good = 0;
    for(int t = 0; t < (letters ? 4 : 1); t++) {
        seed = 5 + (uint32_t)t; letters_at(0);
        if(letters) for(int i = 0; i < WS_LETTERS; i++) if(w_has(a, i) || w_has(b, i)) cw_env[i].re = 3 + t;      /* (a count) */
        lo = end_of(a); hi = end_of(b);
        if(isnan(lo) || isnan(hi)) continue;
        cz g;
        if(!w_eval(r, &g)) continue;
        if(!isinf(hi)) {
            if(hi - lo > 5000 || !add_up(f, v, lo, hi, times, &s)) continue;
            cw_env[v].re = 0;
            if(hypot(g.re - s, g.im) > 1e-7 * (1 + fabs(s))) return math("No answer that passed CG100+'s check");
        }
        else {                                      /* nearer with twice as many terms */
            double s1, s2;
            if(!add_up(f, v, lo, lo + 400, times, &s1) || !add_up(f, v, lo, lo + 801, times, &s2)) continue;
            double e1 = hypot(s1 - g.re, g.im), e2 = hypot(s2 - g.re, g.im);
            if(e2 > 1e-8 * (1 + fabs(g.re)) && e2 > .8 * e1) { if(letters) continue; return math("No answer that passed CG100+'s check"); }
        }
        good++;
    }
    if(!good) note(NOT_CHECKED);
    if(letters) letters_note(r, -1);
    /* n(n+1)/2: factors are the usual way to write one */
    if(letters) {
        wx q = ASK1("factor", r);
        if(R->err) return 0;
        if(q && same(r, q) == SAME && w_size(w_tidy(q)) <= w_size(w_tidy(r)) + 2) { r = w_tidy(q); return r; }
    }
    return nicer(r);
}

static wx cw_plain(cz z, bool *any);
static bool has_point(wx a) { if(wn[a].op == W_NUM && strchr(w_name(a), '.')) return true; W_KIDS(k, a) if(has_point(k)) return true; return false; }
/* sums of decimals added up: 82.7/54 is 1.53 */
static wx worked(wx a)
{
    cz z;
    bool any;
    int op = wn[a].op;
    if(!has_point(a) || op == W_NUM) return w_copy(a);
    if(op != W_LIST && op != W_SEQ && op != W_REL && op != W_AND && op != W_OR && !w_letters(a) && w_eval(a, &z)) return cw_plain(z, &any);
    wx r = w_new(op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) w_add(r, worked(k));
    return r;
}
/*--- equations ---------------------------------------------------------------------------------------------------------------------------------*/
static bool has_other(wx a, int v) { for(int i = 0; i < WS_COUNT; i++) if(i != v && is_name(i) && w_has(a, i)) return true; return false; }
static bool is_poly(wx a, int v)
{
    if(!w_has(a, v)) return true;
    wx k = wn[a].kid;
    switch(wn[a].op) {
    case W_SYM: return true;
    case W_ADD: case W_MUL: case W_NEG: W_KIDS(m, a) if(!is_poly(m, v)) return false; return true;
    case W_DIV: return is_poly(k, v) && !w_has(wn[k].next, v);
    case W_POW: return is_poly(k, v) && wn[wn[k].next].op == W_NUM && !strchr(w_name(wn[k].next), '.');
    }
    return false;
}
/* g at v = root: fits, doesn't, or can't be told */
static int root_ok(wx g, int v, wx root)
{
    bool letters = w_letters(root) || has_other(g, v);
    int good = 0, bad_ = 0;
    for(int t = 0; t < (letters ? 6 : 1); t++) {
        cz z, y;
        seed = 200 + (uint32_t)t;
        letters_at(t < 4 ? 0 : 2);
        if(!w_eval(root, &z)) continue;
        cw_env[v] = z;
        if(!w_eval(g, &y)) { if(!letters) return DIFFER; continue; }
        if(cabs_(y) > 1e-7 * (w_most + 1e-3) + 1e-12 * cabs_(z)) bad_++;
        else good++;
    }
    return bad_ && !good ? DIFFER : bad_ ? POSITIVE : good ? SAME : UNKNOWN;
}
/* any rootof(...) in it as a decimal */
static wx no_rootof_(wx a);
static wx no_rootof(wx a) { if(!w_has_call(a, "rootof")) return a; wx r = no_rootof_(a); return r ? worked(r) : 0; }
static wx no_rootof_(wx a)
{
    if(!w_has_call(a, "rootof")) return a;
    if(w_is(a, "rootof")) { wx d = ASK1("evalf", a); R->approx = true; return d; }
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0), keep = r;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) { wx m = no_rootof_(k); if(!m) return 0; w_add(r, m == k ? w_copy(k) : w_copy(m)); }
    return keep;
}
/* where g is 0 along the real line, as its sign shows it: up to n of them, the nearest to 0 */
static int kept(double *found, int k, int n, double m)
{
    int far = 0;
    if(k < n) { found[k] = m; return k + 1; }
    for(int j = 1; j < k; j++) if(fabs(found[j]) > fabs(found[far])) far = j;
    if(fabs(m) < fabs(found[far])) found[far] = m;
    return k;
}
static int scan(wx g, int v, double *found, int n)
{
    enum { STEPS = 900 };
    double was = 0, xw = 0, was2 = 0, xw2 = 0;
    int k = 0, seen = 0;                                        /* seen: how many before this one have a value */
    F = g; V = v;
    for(int i = 0; i <= STEPS; i++) {
        double u = 2.0 * i / STEPS - 1 + .00031, x = 40 * sinh(4 * u) / sinh(4), y;
        if((i & 31) == 0 && work_stop()) return k;
        bool ok = at(x, &y);
        if(ok && seen && (y > 0) != (was > 0) && was && y) {
            double a = xw, b = x, ya = was, m = 0, ym;
            bool in = true;
            for(int j = 0; j < 80 && in; j++) { m = (a + b) / 2; in = at(m, &ym); if(!in) break; if((ym > 0) == (ya > 0) && ym) { a = m; ya = ym; } else b = m; }
            if(in && at(m, &ym) && fabs(ym) < 1e-6 * (fabs(was) + fabs(y))) k = kept(found, k, n, m);
        }
        else if(ok && seen > 1 && (was2 > 0) == (was > 0) && (was > 0) == (y > 0) && fabs(was) <= fabs(was2) && fabs(was) <= fabs(y) && was2 && y) {     /* it only touches 0 */
            double a = xw2, b = x, y1, y2;
            bool in = true;
            for(int j = 0; j < 90 && in; j++) {
                double m1 = a + (b - a) * .381966, m2 = a + (b - a) * .618034;
                in = at(m1, &y1) && at(m2, &y2);
                if(in && fabs(y1) < fabs(y2)) b = m2;
                else a = m1;
            }
            if(in && at((a + b) / 2, &y1) && fabs(y1) < 1e-13 * (1 + fabs(was2) + fabs(y))) {
                double m = (a + b) / 2, d = 1e-4 * (1 + fabs(m));       /* the middle of two equal heights: nearer than its lowest place */
                double l = m - 50 * d, r = m + 50 * d;
                for(int j = 0; j < 50; j++) { double c = (l + r) / 2; if(!at(c - d, &y1) || !at(c + d, &y2)) break; if(fabs(y1) > fabs(y2)) l = c; else r = c; }
                if(fabs((l + r) / 2 - m) < d) m = (l + r) / 2;
                k = kept(found, k, n, m);
            }
        }
        else if(i && ok != (seen > 0)) {                        /* where its values end */
            double a = ok ? x : xw, b = ok ? xw : x, y1;
            for(int j = 0; j < 90; j++) { double m = (a + b) / 2; if(at(m, &y1)) a = m; else b = m; }
            double m = round(a * 720720) / 720720;
            if(fabs(m - a) < 1e-9 * (1 + fabs(a)) && at(m, &y1) && fabs(y1) < 1e-12) k = kept(found, k, n, m);
        }
        seen = ok ? seen + 1 : 0;
        was2 = was; xw2 = xw;
        was = y; xw = x;
    }
    return k;
}
/* the roots of a polynomial without other letters, all of them, in decimals (Durand and Kerner's way). How many, or 0 */
enum { PR = 16 };
static int all_roots(wx p, int v, cz *z)
{
    cz y;
    double big[2];
    if(!is_poly(p, v)) return 0;
    for(int i = 0; i < 2; i++) { cw_env[v].re = i ? 2e5 : 1e5; cw_env[v].im = 0; if(!w_eval(p, &y)) return 0; big[i] = cabs_(y); }
    int n = big[0] > 0 ? (int)floor(log2(big[1] / big[0]) + .5) : 0;
    if(n < 1 || n > PR) return 0;
    cw_env[v].re = 1e5;
    w_eval(p, &y);
    cz lead = { y.re / pow(1e5, n), y.im / pow(1e5, n) }, w = { 1, 0 }, step = { .41, .92 };
    /* the leading one is a little off with the next power's: put right by a fit at two places */
    cw_env[v].re = -1e5;
    cz y2;
    if(w_eval(p, &y2)) { double s = n & 1 ? -1 : 1; lead.re = (y.re + s * y2.re) / 2 / pow(1e5, n); lead.im = (y.im + s * y2.im) / 2 / pow(1e5, n); }
    cw_env[v].re = 0;
    w_eval(p, &y);
    double r = pow(fmax(cabs_(y) / cabs_(lead), 1e-3), 1.0 / n);
    if(fabs(lead.re - round(lead.re)) < 1e-6 * fabs(lead.re)) lead.re = round(lead.re);
    for(int i = 0; i < n; i++) { w = cmul(w, step); z[i].re = w.re * r / cabs_(w); z[i].im = w.im * r / cabs_(w); }
    for(int t = 0; t < 400; t++) {
        double moved = 0;
        for(int i = 0; i < n; i++) {
            cw_env[v] = z[i];
            if(!w_eval(p, &y)) return 0;
            cz d = lead;
            for(int j = 0; j < n; j++) if(j != i) d = cmul(d, csub(z[i], z[j]));
            if(cabs_(d) == 0) { z[i].re += 1e-3; continue; }
            d = cdiv(y, d);
            z[i] = csub(z[i], d);
            moved = fmax(moved, cabs_(d) / (cabs_(z[i]) + 1e-3));
        }
        if(work_stop()) return 0;
        if(moved < 1e-14) break;
    }
    for(int i = 0; i < n; i++) { if(fabs(z[i].im) < 1e-6 * (cabs_(z[i]) + 1e-9)) { cz q = { z[i].re, 0 }; cw_env[v] = q; if(w_eval(p, &y) && cabs_(y) <= 1e-9 * w_most) z[i] = q; } }
    return n;
}
static bool near_one(wx list, double x)
{
    W_KIDS(k, list) {
        bool n = false;
        for(int i = WS_N0; i < WS_COUNT; i++) n |= w_has(k, i);
        for(int c = n ? -60 : 0; c <= (n ? 60 : 0); c++) {
            double y;
            for(int i = WS_N0; i < WS_COUNT; i++) { cw_env[i].re = c; cw_env[i].im = 0; }
            if(w_real(k, &y) && fabs(y - x) < 1e-6 * (1 + fabs(x))) return true;
        }
    }
    return false;
}
static wx unlist(wx r)                              /* the parts of list[..], [..], "a,b" */
{
    if(!r) return 0;
    wx l = w_new(W_LIST, 0, 0, 0);
    if(wn[r].op == W_LIST || wn[r].op == W_SEQ || wn[r].op == W_OR) { W_KIDS(k, r) w_add(l, w_copy(k)); }
    else w_add(l, w_copy(r));
    return l;
}
static wx word(char const *t) { R->show = w_word(t); return w_copy(R->show); }
static wx shown_roots(wx list, int v)               /* x=1 or x=2; the value is 1, or [1,2] */
{
    int n = w_count(list);
    wx s = n > 1 ? w_new(W_OR, 0, 0, 0) : 0;
    W_KIDS(k, list) { wx one = rel(w_sym(v), WR_EQ, k); if(s) w_add(s, one); else s = one; if(n == 1) break; }
    R->show = s;
    for(int i = WS_N0; i < WS_COUNT; i++) if(w_has(list, i)) { note("n: any whole number"); break; }
    return n == 1 ? w_copy(wn[list].kid) : list;
}
static wx run_equation(wx e, int v, bool cplx)
{
    wx g = minus(wn[e].kid, wn[wn[e].kid].next);
    bool letters = has_other(g, v), angles = angles_in(g, v);
    if(!w_has(g, v)) return math("The letter isn't in the equation");
    if(!cplx && angles && giac_on()) { tell(); all_angles(true); }
    wx r = ask2(cplx ? "csolve" : "solve", e, w_sym(v));
    int was = asked;
    if(trig_all) all_angles(false);
    if(R->err) return 0;
    if(was == GIAC_ABSENT) return no(CW_ABSENT, NULL);
    wx l = r ? unlist(r) : w_new(W_LIST, 0, 0, 0), good = w_new(W_LIST, 0, 0, 0);
    bool unsure = false, some = false, lost = false;
    W_KIDS(k, l) {
        wx q = wn[k].op == W_REL && wn[k].sub == WR_EQ && issym(wn[k].kid, v) ? wn[wn[k].kid].next : k;
        if(issym(q, v) || issym(q, WS_TRUE)) {      /* every x */
            letters_at(0);
            if(same(g, w_int(0)) == SAME) { char t[32]; snprintf(t, sizeof t, "True for every %s", v == WS_X ? "\x90" : "value"); return word(t); }
            continue;
        }
        if(w_has(q, v) || nowhere(q) || infinite(q)) { lost = true; continue; }
        if(w_has_call(q, "rootof")) {
            if(letters) { lost = true; continue; }
            q = no_rootof(q);
            if(!q) { if(R->err) return 0; lost = true; continue; }
            note("No exact form: a decimal");
        }
        q = nicer(q);
        if(!q) return 0;
        for(int i = WS_N0; i < WS_COUNT; i++) if(w_has(q, i)) { wx o = ASK1("expand", q); if(R->err) return 0; if(o && same(q, o) == SAME) q = w_tidy(o); break; }     /* n pi/2+pi/4 */
        int ok = root_ok(g, v, q);
        if(ok == DIFFER) { lost = true; continue; }
        cz z;
        if(!cplx && !w_letters(q) && w_eval(q, &z) && fabs(z.im) > 1e-9 * (1 + fabs(z.re))) continue;
        unsure |= ok == UNKNOWN;
        some |= ok == POSITIVE;
        bool twice = false;
        W_KIDS(m, good) if(same(m, q) == SAME) twice = true;
        if(!twice) w_add(good, w_copy(q));
    }
    cz pr[PR];
    int np = letters ? 0 : all_roots(g, v, pr), more = 0;
    for(int i = 0; i < np; i++) {                   /* a polynomial's: all of them */
        bool had = false, any;
        cz z;
        if(!cplx && pr[i].im) continue;
        W_KIDS(k, good) if(w_eval(k, &z) && cabs_(csub(z, pr[i])) < 1e-4 * (1 + cabs_(z))) had = true;      /* (a double one is only near) */
        if(!had) { w_add(good, cw_plain(pr[i], &any)); more++; }
    }
    if(more) { R->approx = true; note("No exact form: a decimal"); }
    if(dead()) return 0;
    if(!letters && !cplx && !np) {                  /* any it missed */
        double x[8];
        int n = scan(g, v, x, 8), added = 0;
        if(dead()) return 0;
        for(int i = 0; i < n; i++) if(!near_one(good, x[i])) { w_add(good, number_of(x[i])); added++; }
        if(added) { R->approx = true; note(added == 8 ? "Decimals, the 8 nearest 0" : "No exact form: a decimal"); }
    }
    if(!letters && w_count(good) > 8 && has_point(good)) {      /* only the 8 nearest 0 */
        wx m = w_new(W_LIST, 0, 0, 0);
        cz z;
        double far = INFINITY, d;
        for(int c = 2 * w_count(good); c > 0; c--) {
            int in = 0;
            double most = 0;
            W_KIDS(k, good) if(w_eval(k, &z) && (d = cabs_(z)) < far) { in++; most = fmax(most, d); }
            if(in <= 8) break;
            far = most;
        }
        W_KIDS(k, good) if(w_eval(k, &z) && cabs_(z) < far) w_add(m, w_copy(k));
        good = m;
        note("Decimals, the nearest to 0");
    }
    if(!wn[good].kid) {
        if(letters || (cplx && lost)) return math("It can't be solved for that letter");
        if(is_poly(g, v) && !lost) return word(cplx ? "No solutions" : "No real solutions");
        return word("No solutions were found");
    }
    if(unsure) note(NOT_CHECKED);
    if(some) note("Not for every value of the letters");
    if(letters) letters_note(good, v);
    return shown_roots(good, v);
}
static bool ends_ok(wx whole, wx a, wx e, int v)    /* at each end the answer has: in it only if the sum allows it there */
{
    if(wn[a].op == W_REL) {
        double c, l, r;
        wx q = issym(wn[a].kid, v) ? wn[wn[a].kid].next : wn[a].kid;
        if(!w_real(q, &c)) return false;
        cw_env[v].re = c;
        int want = w_truth(e);
        if(wn[e].op == W_REL && w_real(wn[e].kid, &l) && w_real(wn[wn[e].kid].next, &r)) { if(fabs(l - r) < 1e-9 * (1 + fabs(l) + w_most)) want = wn[e].sub == WR_LE || wn[e].sub == WR_GE; }
        else if(wn[e].op != W_REL) return true;
        if(want < 0) want = 0;
        cw_env[v].re = c;
        return w_truth(whole) == want || !want == (w_truth(whole) != 1);
    }
    W_KIDS(k, a) if(!ends_ok(whole, k, e, v)) return false;
    return true;
}
static wx run_inequality(wx e, int v)
{
    if(has_other(e, v)) return math("An inequality with one letter only");
    wx r = ask2("solve", e, w_sym(v));
    if(R->err) return 0;
    if(!r) return failed("It can't be solved");
    wx l = unlist(r);
    if(w_has_call(l, "rootof")) { l = no_rootof(l); if(!l) return failed("It can't be solved"); note("Decimals: no exact form"); }
    {
        wx m = w_new(W_LIST, 0, 0, 0);              /* x<=0 and nothing below: x=0 */
        W_KIDS(k, l) w_add(m, issym(k, v) ? w_sym(WS_TRUE) : wn[k].op == W_REL || wn[k].op == W_AND || wn[k].op == W_OR ? w_copy(k) : rel(w_sym(v), WR_EQ, k));
        l = m;
    }
    l = w_tidy(l);
    int yes = 0, all = 0;
    for(int i = 0; i < 600; i++) {
        double u = i / 299.7 - 1.0007, x = 60 * sinh(4 * u) / sinh(4);
        for(int j = 0; j < WS_COUNT; j++) { cw_env[j].re = x; cw_env[j].im = 0; }
        int a = w_truth(e) == 1, b = w_truth(l) == 1;
        if(a != b) return math("No answer that passed CG100+'s check");
        yes += a; all++;
        if((i & 63) == 0 && dead()) return 0;
    }
    if(!wn[l].kid) return word("Never true");
    if(yes == all && w_has(l, WS_TRUE)) return word("Always true");
    if(!ends_ok(l, l, e, v)) return math("No answer that passed CG100+'s check");
    if(!wn[wn[l].kid].next) l = wn[l].kid;
    else wn[l].op = W_OR;
    R->show = l;
    return w_copy(l);
}
static bool put_all(wx sol, wx vars)                /* the letters get the solution's values */
{
    cz z[8];
    int n = 0;
    wx s = wn[sol].kid;
    W_KIDS(k, vars) { if(!s || n == 8 || !w_eval(s, &z[n])) return false; n++; s = wn[s].next; }
    n = 0;
    W_KIDS(k, vars) cw_env[wn[k].sub] = z[n++];
    return true;
}
static wx run_system(wx eqs, wx vars, bool cplx)
{
    if(!vars) {                                     /* every letter in it */
        vars = w_new(W_LIST, 0, 0, 0);
        for(int i = 0; i < WS_LETTERS; i++) if(w_has(eqs, i)) w_add(vars, w_sym(i));
    }
    vars = unlist(vars);
    if(w_count(vars) > 8 || !w_count(vars)) return math("1 to 8 letters");
    W_KIDS(k, vars) if(wn[k].op != W_SYM || wn[k].sub >= WS_LETTERS) return math("Letters belong there: [x,y]");
    wx es = w_new(W_LIST, 0, 0, 0);
    W_KIDS(k, eqs) { if(wn[k].op == W_REL && wn[k].sub != WR_EQ) return math("Equations only, here"); w_add(es, wn[k].op == W_REL ? w_copy(k) : rel(k, WR_EQ, w_int(0))); }
    wx r = ask2(cplx ? "csolve" : "solve", es, vars);
    if(R->err) return 0;
    if(!r) return failed("These can't be solved");
    wx l = wn[r].kid && wn[wn[r].kid].op != W_LIST && w_count(r) == w_count(vars) && wn[r].op == W_LIST ? w_new(W_LIST, 0, w_copy(r), 0) : unlist(r), good = w_new(W_LIST, 0, 0, 0);
    wx show = w_new(W_OR, 0, 0, 0);
    bool lost = false, free_ = false, unsure = false;
    W_KIDS(k, l) {
        if(wn[k].op != W_LIST || w_count(k) != w_count(vars)) { lost = true; continue; }
        if(w_has_call(k, "rootof")) note("No exact form: a decimal");
        wx s = no_rootof(k);
        if(!s) { if(R->err) return 0; lost = true; continue; }
        wx t = w_new(W_LIST, 0, 0, 0), one = w_new(W_AND, 0, 0, 0);
        W_KIDS(q, s) { wx z = nicer(q); if(!z) return 0; w_add(t, z); }
        int ok = 0, no_ = 0;
        for(int i = 0; i < 5; i++) {
            seed = 300 + (uint32_t)i; letters_at(i > 3 ? 2 : 0);
            if(!put_all(t, vars)) continue;
            bool fits = true, known = true;
            W_KIDS(q, es) { cz y; if(!w_eval(minus(wn[q].kid, wn[wn[q].kid].next), &y)) known = false; else if(cabs_(y) > 1e-7 * (w_most + 1e-3)) fits = false; }
            if(!fits) no_++;
            else if(known) ok++;
        }
        if(no_ && !ok) { lost = true; continue; }
        if(no_) note("Not for every value of the letters");
        unsure |= !ok;
        wx q = wn[t].kid;
        W_KIDS(m, vars) { if(w_same(q, m)) free_ = true; else w_add(one, rel(m, WR_EQ, q)); q = wn[q].next; }
        w_add(good, t);
        w_add(show, wn[one].kid && !wn[wn[one].kid].next ? wn[one].kid : one);
    }
    int n = w_count(good);
    if(!n) return lost ? math("These can't be solved") : word("No solutions were found");
    if(lost) note("There may be more solutions");
    if(unsure) note(NOT_CHECKED);
    if(free_) note("The other letters: any value");
    letters_note(good, -1);
    R->show = n == 1 ? wn[show].kid : show;
    return n == 1 ? w_copy(wn[good].kid) : good;
}
static wx run_solve(wx c, bool cplx)
{
    wx e = w_arg(c, 0);
    if(!e) return no(CW_SYNTAX, NULL);
    if(wn[e].op == W_LIST) return run_system(e, w_arg(c, 1), cplx);
    if(w_arg(c, 1) && wn[w_arg(c, 1)].op == W_REL) {    /* solve(x+y=3,x-y=1,x,y) */
        wx es = w_new(W_LIST, 0, 0, 0), vs = w_new(W_LIST, 0, 0, 0);
        W_KIDS(k, c) w_add(wn[k].op == W_REL ? es : vs, w_copy(k));
        return run_system(es, wn[vs].kid ? vs : 0, cplx);
    }
    if(wn[e].op == W_SYM && (wn[e].sub == WS_TRUE || wn[e].sub == WS_FALSE)) return w_copy(e);
    int v = arg_letter(c, 1);
    if(v < 0) return 0;
    if(wn[e].op == W_AND || wn[e].op == W_OR || (wn[e].op == W_REL && wn[e].sub != WR_EQ)) return cplx ? math("An inequality has real solutions only") : run_inequality(e, v);
    if(wn[e].op != W_REL) e = rel(e, WR_EQ, w_int(0));
    if(cw_cplx && !cplx) { wx g = minus(wn[e].kid, wn[wn[e].kid].next); cplx = g && !has_other(g, v) && is_poly(g, v); }
    return run_equation(e, v, cplx);
}
static wx run_nsolve(wx c)
{
    wx e = w_arg(c, 0), s = w_arg(c, 2);
    int v = arg_letter(c, 1);
    double x0 = 0, a, b, ya, yb, m = 0, ym = 0;
    if(v < 0) return 0;
    if(!e || (s && !w_real(s, &x0))) return math("nsolve(equation,letter,start)");
    wx g = wn[e].op == W_REL ? minus(wn[e].kid, wn[wn[e].kid].next) : e;
    if(has_other(g, v)) return math("Numbers for the other letters first");
    F = g; V = v;
    double best = NAN, w = .02 * (1 + fabs(x0) * .1);
    /* outwards from the start, both ways, to the first place it changes sign */
    for(int i = 0; i < 4000 && isnan(best); i++) for(int sg = -1; sg <= 1; sg += 2) {
        a = x0 + sg * w * i; b = a + sg * w * 1.0001;
        if((i & 63) == 0 && dead()) return 0;
        if(!at(a, &ya) || !at(b, &yb) || (ya > 0) == (yb > 0)) { if(at(a, &ya) && !ya && isnan(best)) best = a; continue; }
        double y0 = fabs(ya) + fabs(yb);
        for(int j = 0; j < 90; j++) { m = (a + b) / 2; if(!at(m, &ym)) break; if((ym > 0) == (ya > 0)) a = m; else b = m; }
        if(at(m, &ym) && fabs(ym) < 1e-6 * y0 && (isnan(best) || fabs(m - x0) < fabs(best - x0))) best = m;
    }
    if(isnan(best)) return math("No solution was found near there");
    wx r = decimal(best);
    R->show = rel(w_sym(v), WR_EQ, r);
    note("A decimal, the solution nearest the start");
    return r;
}

/*--- differential equations, recurrences -------------------------------------------------------------------------------------------------------*/
static int dash_letter(wx a, int *order)
{
    int s = -1;
    if(wn[a].op == W_DASH) { s = wn[a].sub; if(!wn[a].kid && wn[a].val > *order) *order = wn[a].val; }
    W_KIDS(k, a) { int t = dash_letter(k, order); if(t >= 0) s = t; }
    return s;
}
static wx put_solution(wx a, int y, int v, wx const *d)  /* y, y', y(0) replaced */
{
    char u[2] = { (char)('A' + y), 0 };
    if(issym(a, y)) return w_copy(d[0]);
    if(wn[a].op == W_DASH && wn[a].sub == y && wn[a].val < 5) return wn[a].kid ? w_put(d[wn[a].val], v, wn[a].kid) : w_copy(d[wn[a].val]);
    if(w_is(a, u)) return w_put(d[0], v, wn[a].kid);
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    wn[r].val = wn[a].val;
    W_KIDS(k, a) w_add(r, put_solution(k, y, v, d));
    return r;
}
static wx run_desolve(wx c)
{
    wx es = w_new(W_LIST, 0, 0, 0);
    int y = -1, v = -1, order = 0, k2 = 0;
    W_KIDS(k, c) {
        if(wn[k].op == W_LIST) { W_KIDS(q, k) w_add(es, w_copy(q)); }
        else if(wn[k].op == W_SYM && wn[k].sub < WS_LETTERS && k != wn[c].kid) { if(k2++) y = wn[k].sub; else v = wn[k].sub; }
        else if(w_name(k)[0] && wn[k].op == W_CALL && !w_name(k)[1] && k != wn[c].kid) y = w_name(k)[0] - 'A';
        else w_add(es, w_copy(k));
    }
    int s = dash_letter(es, &order);
    if(y < 0) { y = s; if(v == y) v = -1; }         /* desolve(y'=2y,y): the one letter named is the function */
    if(v < 0) v = WS_X;
    if(y < 0 || y > 25 || !order) return math("Write y' for dy/d\x90, y'' for the second");
    if(order > 4) return math("Up to the fourth order");
    W_KIDS(k, es) if(wn[k].op != W_REL) { wx z = w_new(W_REL, WR_EQ, w_copy(k), w_int(0)); wn[k] = (wn_t){ .op = W_REL, .sub = WR_EQ, .kid = wn[z].kid, .next = wn[k].next }; }
    wx r = ask3("desolve", w_count(es) == 1 ? wn[es].kid : es, w_sym(v), w_sym(y));
    if(R->err) return 0;
    char u[2] = { (char)('A' + y), 0 };
    if(!r) return failed("No solution was found");
    wx l = unlist(r), good = w_new(W_LIST, 0, 0, 0);
    bool unsure = false;
    W_KIDS(k, l) {
        wx q = wn[k].op == W_REL && issym(wn[k].kid, y) ? wn[wn[k].kid].next : k;
        if(w_has(q, y) || w_has_call(q, "integrate") || w_has_call(q, "desolve") || w_has_call(q, "rootof") || w_has_call(q, u) || nowhere(q)) continue;
        q = nicer(q);
        if(!q) return 0;
        wx d[5] = { q };
        for(int i = 1; i <= order; i++) { d[i] = ask2("diff", d[i - 1], w_sym(v)); if(!d[i]) return failed("No solution was found"); if(is_slope(d[i - 1], d[i], v) == DIFFER) unsure = true; }
        bool bad_ = false;
        W_KIDS(e, es) {
            wx z = put_solution(e, y, v, d), g = minus(wn[z].kid, wn[wn[z].kid].next);
            int ok = 0;
            for(int i = 0; i < 8; i++) {
                cz t;
                seed = 400 + (uint32_t)i; letters_at(i % 2);
                if(!w_eval(g, &t)) continue;
                if(cabs_(t) > 1e-7 * (w_most + 1e-3)) { bad_ = true; break; }
                ok++;
            }
            if(!ok) unsure = true;
        }
        if(!bad_) w_add(good, w_copy(q));
    }
    if(!wn[good].kid) return math("No solution of the form y=... was found");
    for(int i = WS_C0; i < WS_N0; i++) if(w_has(good, i)) { note("c: any constants"); break; }
    if(unsure) note(NOT_CHECKED);
    letters_note(good, v);
    wx val = shown_roots(good, y);
    return val;
}
static wx put_terms(wx a, char const *u, int n, wx sol)
{
    if(w_is(a, u)) return w_put(sol, n, wn[a].kid);
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    wn[r].val = wn[a].val;
    W_KIDS(k, a) w_add(r, put_terms(k, u, n, sol));
    return r;
}
static wx run_rsolve(wx c)
{
    wx e = w_arg(c, 0), un = w_arg(c, 1);
    if(!e || !un || wn[un].op != W_CALL || w_name(un)[1] || !issym(wn[un].kid, wn[wn[un].kid].sub) || wn[e].op != W_REL) return math("rsolve(u(n+1)=...,u(n),u(0)=1)");
    int n = wn[wn[un].kid].sub;
    char u[2] = { w_name(un)[0], 0 };
    wx q = w_call("rsolve", w_copy(e)), start = w_new(W_LIST, 0, 0, 0);
    w_add(q, w_copy(un));
    for(wx k = wn[un].next; k; k = wn[k].next) { if(wn[k].op == W_LIST) { W_KIDS(m, k) w_add(start, w_copy(m)); } else w_add(start, w_copy(k)); }
    if(w_count(start) == 1) w_add(q, w_copy(wn[start].kid));
    else if(w_count(start)) W_KIDS(k, start) w_add(q, w_copy(k));
    wx r = ask(q);
    if(!r) return failed("No formula was found");
    wx s = wn[r].op == W_LIST ? wn[r].kid : r;
    if(!s || nowhere(s) || w_has_call(s, "rsolve") || w_has_call(s, u)) return math("No formula was found");
    W_KIDS(k, start) if(wn[k].op != W_REL) return math("The start values look like u(0)=1");
    int seen = 0;
    wx k = e;
    for(int first = 1; k; first = 0, k = first ? 0 : k == e ? wn[start].kid : wn[k].next) {
        wx z = put_terms(k, u, n, s), g = minus(wn[z].kid, wn[wn[z].kid].next);
        for(int i = 0; i < 5; i++) {
            cz t;
            seed = 500; letters_at(0);
            cw_env[n].re = i + 1;
            if(!w_eval(g, &t)) continue;
            if(cabs_(t) > 1e-7 * (w_most + 1e-3)) return math("No answer that passed CG100+'s check");
            seen++;
        }
        if(k == e && !wn[start].kid) break;
    }
    if(!seen) note(NOT_CHECKED);
    s = nicer(s);
    for(int i = WS_C0; i < WS_N0; i++) if(s && w_has(s, i)) note("c: any constants");
    R->show = rel(un, WR_EQ, s);
    return s;
}

/*--- transforms ----------------------------------------------------------------------------------------------------------------------------------*/
static int other_letter(wx c, int i, int usual, wx f, int v)
{
    wx a = w_arg(c, i);
    int s = usual;
    if(a) { if(wn[a].op != W_SYM || wn[a].sub >= WS_LETTERS) { math("A letter belongs there"); return -1; } s = wn[a].sub; }
    if(s == v || w_has(f, s)) { math("The new letter must be another one"); return -1; }
    return s;
}
static wx kernel(wx f, int s, int t) { return w_new(W_MUL, 0, w_copy(f), w_new(W_POW, 0, w_sym(WS_E), w_new(W_NEG, 0, w_new(W_MUL, 0, w_sym(s), w_sym(t)), 0))); }
/* f(t) against its transform G(s), added up at a few s. 1 fits, 0 doesn't, -1 can't be told */
/* for what is smooth from a to b, in 200 places instead of thousands: two ways of cutting it have to agree */
static bool smooth(wx f, int v, double a, double b, double *val)
{
    static double const at8[4] = { .1834346424956498, .5255324099163290, .7966664774136267, .9602898564975363 },
                        w8[4] = { .3626837833783620, .3137066458778873, .2223810344533745, .1012285362903763 };
    double sum[2] = { 0, 0 }, y;
    F = f; V = v;
    for(int k = 0; k < 2; k++) {
        int const n = k ? 15 : 10;
        double const half = (b - a) / 2 / n;
        for(int i = 0; i < n; i++) for(int j = 0; j < 8; j++) {
            if(!at(a + half * (2 * i + 1 + (j & 1 ? at8[j / 2] : -at8[j / 2])), &y)) return false;
            sum[k] += w8[j / 2] * half * y;
        }
        if(work_stop()) return false;
    }
    *val = sum[1];
    return fabs(sum[1] - sum[0]) < 1e-9 * (fabs(sum[1]) + 1e-3);
}
/* over the whole line, for what is gone soon on both sides; it may have a corner at 0 */
static bool smooth_line(wx f, int v, double *val)
{
    double y, l = 6, a, b;
    F = f; V = v;
    for(int far = 0; far < 3; l *= 2) {
        far = 0;
        for(int i = 0; i < 3; i++) far += at(l * (1 + .13 * i), &y) && fabs(y) < 1e-9 && at(-l * (1 + .13 * i), &y) && fabs(y) < 1e-9;
        if(l > 40) return false;
    }
    l /= 2;
    if(!smooth(f, v, -l, 0, &a) || !smooth(f, v, 0, l, &b)) return false;
    *val = a + b;
    return true;
}
static int laplace_fits(wx f, int t, wx G, int s)
{
    /* e^(t^2) and its like outgrow every e^(s t), however late: what they have is a formula, but no integral */
    double r[2] = { 0, 0 }, u;
    seed = 600; letters_at(1);
    F = f; V = t;
    for(int i = 0; i < 4; i++) r[i / 2] = fmax(r[i / 2], !at((i / 2 ? 25 : 7) * (1 + .04 * (i & 1)), &u) ? i / 2 ? 1e3 : 0 : log(fmax(fabs(u), 1)) / (i / 2 ? 25 : 7));
    if(r[1] > 1.5 * r[0] + .2) return 0;
    wx k = kernel(f, s, t);
    int good = 0, never = 0;
    for(int i = 0; i < 5 && good < 2; i++) {
        double at_ = i == 0 ? 3.3 : i == 1 ? 4.7 : i == 2 ? 7.1 : i == 3 ? 2.6 : 11.9, want, got, size;
        seed = 600 + (uint32_t)i; letters_at(1);
        cw_env[s].re = at_;
        double far = 36 / at_, y;
        F = k; V = t;                           /* (e^(t^2) looks small for a while) */
        bool gone = at(2 * far, &y) && fabs(y) < 1e-12 && at(5 * far, &y) && fabs(y) < 1e-12 && at(2000 * far, &y) && fabs(y) < 1e-12;
        int q = gone && smooth(k, t, 0, far, &want) ? Q_OK : quad(k, t, 0, INFINITY, &want);
        if(q != Q_OK) { if(dead()) return -1; never += q == Q_DIVERGES; continue; }
        cw_env[s].re = at_;
        got = w_term(G, &size);
        if(isnan(got)) continue;
        if(fabs(got - want) > 2e-6 * (fabs(want) + 1e-3) + 1e-11 * size) return 0;
        good++;
    }
    return good ? 1 : never == 5 ? 0 : -1;
}
static int usual_t(wx f, int a) { return w_has(f, a) ? a : letter_of(f); }
static wx run_laplace(wx c, bool back)
{
    wx f = w_arg(c, 0);
    if(!f) return no(CW_SYNTAX, NULL);
    int v = w_arg(c, 1) ? arg_letter(c, 1) : usual_t(f, back ? 18 : 19);
    if(v < 0) return R->err ? 0 : math("Say which letter: ,t,s) at the end");
    int s = other_letter(c, 2, back ? 19 : 18, f, v);
    if(s < 0) return 0;
    if(!back && giac_on() && !cw_assumed[s]) {      /* (it guesses otherwise whether e^(-s t) goes away, now one way, now the other) */
        char l[16], t[32];
        tell();
        w_giac(w_sym(s), l, sizeof l);
        snprintf(t, sizeof t, "assume(%s>0)", l);
        raw(t);
    }
    wx r = ask3(back ? "ilaplace" : "laplace", f, w_sym(v), w_sym(s));
    if(R->err) return 0;
    if(!back && (!r || isnum(r, 0) || w_has_call(r, "limit") || w_has_call(r, "integrate"))) {      /* a power of t: its formula */
        wx p = ask2("diff", f, w_sym(v));
        p = p ? ASK1("simplify", w_new(W_DIV, 0, w_new(W_MUL, 0, w_sym(v), p), w_copy(f))) : 0;
        if(R->err) return 0;
        double q;
        if(p && !w_has(p, v) && (!w_real(p, &q) || q > -1)) {
            wx p1 = w_new(W_ADD, 0, w_copy(p), w_int(1));
            r = w_new(W_DIV, 0, w_new(W_MUL, 0, w_put(f, v, w_int(1)), w_call("Gamma", p1)), w_new(W_POW, 0, w_sym(s), w_copy(p1)));
            r = ask(r);
            if(R->err) return 0;
        }
    }
    if(!r || nowhere(r) || w_has_call(r, "laplace") || w_has_call(r, "ilaplace") || w_has_call(r, "integrate") || w_has_call(r, "limit") || w_has(r, v)) return failed("No transform was found");
    int ok = back ? laplace_fits(r, s, f, v) : laplace_fits(f, v, r, s);
    if(R->err) return 0;
    if(!ok) return math("No answer that passed CG100+'s check");
    if(ok < 0) note(NOT_CHECKED);
    if(back) { char t[24] = "For "; plain_text(w_sym(s), t, 20, false); strcat(t, " \x12 0"); note(t); }
    return nicer(r);
}
static wx run_z(wx c, bool back)
{
    wx f = w_arg(c, 0);
    if(!f) return no(CW_SYNTAX, NULL);
    int v = w_arg(c, 1) ? arg_letter(c, 1) : usual_t(f, back ? 25 : 13);
    if(v < 0) return R->err ? 0 : math("Say which letter: ,n,z) at the end");
    int s = other_letter(c, 2, back ? 13 : 25, f, v);
    if(s < 0) return 0;
    wx r = ask3(back ? "invztrans" : "ztrans", f, w_sym(v), w_sym(s));
    if(R->err) return 0;
    if(!r || nowhere(r) || w_has_call(r, "ztrans") || w_has_call(r, "invztrans") || w_has_call(r, "sum")) return failed("No transform was found");
    wx seq = back ? r : f, G = back ? f : r;
    int n = back ? s : v, z = back ? v : s, good = 0;
    wx term = w_new(W_MUL, 0, w_copy(seq), w_new(W_POW, 0, w_sym(z), w_new(W_NEG, 0, w_sym(n), 0)));
    for(int i = 0; i < 3; i++) {
        double sum, g, size;
        seed = 700 + (uint32_t)i; letters_at(1);
        cw_env[z].re = 7.3 + 3 * i;
        if(!add_up(term, n, 0, 90, false, &sum)) continue;
        g = w_term(G, &size);
        if(isnan(g)) continue;
        if(fabs(g - sum) > 1e-7 * (1 + fabs(sum))) return math("No answer that passed CG100+'s check");
        good++;
    }
    if(!good) note(NOT_CHECKED);
    return nicer(r);
}
static wx run_fourier(wx c)
{
    wx f = w_arg(c, 0);
    if(!f) return no(CW_SYNTAX, NULL);
    int v = w_arg(c, 1) ? arg_letter(c, 1) : usual_t(f, 19);
    if(v < 0) return R->err ? 0 : math("Say which letter: ,t,w) at the end");
    int w = other_letter(c, 2, 22, f, v);
    if(w < 0) return 0;
    wx wt = w_new(W_MUL, 0, w_sym(w), w_sym(v)), r = 0;
    wx cosine = w_new(W_MUL, 0, w_copy(f), w_call("cos", w_copy(wt))), sine = w_new(W_MUL, 0, w_copy(f), w_call("sin", w_copy(wt)));
    wx inf = w_sym(WS_INF), minf = w_new(W_NEG, 0, w_sym(WS_INF), 0);
    /* e^(quadratic) by its formula; giac has none for it */
    wx l1 = ask3("diff", w_call("ln", w_copy(f)), w_sym(v), w_sym(v));
    if(R->err) return 0;
    if(l1) l1 = ASK1("simplify", l1);
    if(l1 && !w_has(l1, v) && !isnum(l1, 0)) {
        wx a = w_new(W_DIV, 0, w_new(W_NEG, 0, w_copy(l1), 0), w_int(2));
        wx b = w_put(ask2("diff", w_call("ln", w_copy(f)), w_sym(v)), v, w_int(0)), c0 = w_put(f, v, w_int(0));
        if(R->err || !b) return failed("No transform was found");
        wx q = w_new(W_ADD, 0, b, w_new(W_NEG, 0, w_new(W_MUL, 0, w_sym(WS_I), w_sym(w)), 0));
        r = w_new(W_MUL, 0, c0, w_call("sqrt", w_new(W_DIV, 0, w_sym(WS_PI), a)));
        w_add(r, w_new(W_POW, 0, w_sym(WS_E), w_new(W_DIV, 0, w_new(W_POW, 0, q, w_int(2)), w_new(W_MUL, 0, w_int(4), w_copy(a)))));
        r = ask(r);
    }
    else {
        wx k = w_new(W_MUL, 0, w_copy(f), w_new(W_POW, 0, w_sym(WS_E), w_new(W_NEG, 0, w_new(W_MUL, 0, w_sym(WS_I), wt), 0)));
        r = ask4("integrate", k, w_sym(v), minf, inf);
    }
    if(R->err) return 0;
    if(!r || nowhere(r) || infinite(r) || w_has_call(r, "integrate") || w_has(r, v)) return failed("No transform was found");
    int good = 0;
    for(int i = 0; i < 3; i++) {
        double re, im;
        cz g;
        seed = 800 + (uint32_t)i; letters_at(0);
        if((!smooth_line(cosine, v, &re) && quad(cosine, v, -INFINITY, INFINITY, &re) != Q_OK) || (!smooth_line(sine, v, &im) && quad(sine, v, -INFINITY, INFINITY, &im) != Q_OK)) { if(dead()) return 0; continue; }
        if(!w_eval(r, &g)) continue;
        if(hypot(g.re - re, g.im + im) > 2e-6 * (1 + hypot(re, im))) return math("No answer that passed CG100+'s check");
        good++;
    }
    if(!good) note(NOT_CHECKED);
    note("The integral of f\xA9""e^(-iwt)");
    return nicer(r);
}
static wx run_fseries(wx c)
{
    wx f = w_arg(c, 0), a = w_arg(c, 2), b = w_arg(c, 3), n = w_arg(c, 4);
    int v = arg_letter(c, 1);
    double k = 3;
    if(v < 0) return 0;
    if(!f || !a || !b || (n && (!w_real(n, &k) || k != floor(k) || k < 1 || k > 8))) return math("fseries(sum,letter,from,to,1 to 8)");
    wx T = nicer(minus(b, a)), sum = w_new(W_ADD, 0, 0, 0);
    if(!T) return 0;
    /* round 0 an even one has no sines, an odd one nothing else */
    int side = 0;
    if(same(a, w_new(W_NEG, 0, w_copy(b), 0)) == SAME) {
        wx g = w_put(f, v, w_new(W_NEG, 0, w_sym(v), 0));
        side = same(f, g) == SAME ? 1 : same(w_new(W_NEG, 0, w_copy(f), 0), g) == SAME ? 2 : 0;
    }
    wx mid = side == 2 ? w_int(0) : run_definite(f, v, a, b);
    if(!mid) return 0;
    mid = nicer(w_new(W_DIV, 0, mid, w_copy(T)));
    if(!mid) return 0;
    if(!isnum(mid, 0)) w_add(sum, mid);
    for(int i = 1; i <= (int)k; i++) {
        wx ang = nicer(w_new(W_DIV, 0, w_new(W_MUL, 0, w_new(W_MUL, 0, w_int(2 * i), w_sym(WS_PI)), w_sym(v)), w_copy(T)));
        if(!ang) return 0;
        for(int s = 0; s < 2; s++) {
            if(side == (s ? 1 : 2)) continue;
            wx t = w_call(s ? "sin" : "cos", w_copy(ang)), q = run_definite(w_new(W_MUL, 0, w_copy(f), w_copy(t)), v, a, b);
            if(!q) return 0;
            q = nicer(w_new(W_DIV, 0, w_new(W_MUL, 0, w_int(2), q), w_copy(T)));
            if(!q) return 0;
            if(!isnum(q, 0)) w_add(sum, w_tidy(w_new(W_MUL, 0, q, t)));
        }
    }
    char t[60];
    snprintf(t, sizeof t, "Up to n=%d; more terms follow", (int)k);
    R->note[0] = 0;
    note(t);
    wx k0 = wn[sum].kid;
    return !k0 ? w_int(0) : wn[k0].next ? sum : k0;
}

/*--- matrices --------------------------------------------------------------------------------------------------------------------------------------*/
static wx mat_sym(char c, wx m) { return rel(w_sym(c - 'A'), WR_EQ, m); }
static wx nicer_all(wx m)                           /* each entry */
{
    if(!m) return 0;
    if(wn[m].op != W_LIST) return nicer(m);
    wx r = w_new(W_LIST, 0, 0, 0);
    W_KIDS(k, m) { wx t = nicer_all(k); if(!t) return 0; w_add(r, t); }
    return r;
}
enum { MT = 5 };
static mat_t *mt;                                   /* MT of them, on the heap */
static bool shape(wx a, int *r, int *c)
{
    for(int t = 0; t < 4; t++) { letters_at(t % 3); if(mval(a, &mt[0])) { *r = mt[0].r; *c = mt[0].c; return true; } }
    return false;
}
static double grow(mat_t const *a) { return 1 + mbig(a); }
static int rank_of(mat_t *m)
{
    int k = 0;
    double big = grow(m);
    for(int c = 0; c < m->c && k < m->r; c++) {
        int p = k;
        for(int i = k; i < m->r; i++) if(cabs_(m->v[i * m->c + c]) > cabs_(m->v[p * m->c + c])) p = i;
        if(cabs_(m->v[p * m->c + c]) < 1e-10 * big) { cz z = { 0, 0 }; for(int i = k; i < m->r; i++) m->v[i * m->c + c] = z; continue; }
        for(int j = 0; j < m->c; j++) { cz t = m->v[k * m->c + j]; m->v[k * m->c + j] = m->v[p * m->c + j]; m->v[p * m->c + j] = t; }
        cz q = m->v[k * m->c + c];
        for(int j = 0; j < m->c; j++) m->v[k * m->c + j] = cdiv(m->v[k * m->c + j], q);
        for(int i = 0; i < m->r; i++) if(i != k) { cz f = m->v[i * m->c + c]; for(int j = 0; j < m->c; j++) m->v[i * m->c + j] = csub(m->v[i * m->c + j], cmul(f, m->v[k * m->c + j])); }
        k++;
    }
    return k;
}
/* det(m - l) is 0, next to what its size could be */
static wx cw_plain(cz z, bool *any);
static bool is_eigen(mat_t const *a, cz l)
{
    mat_t *m = &mt[4];
    *m = *a;
    double s = pow(grow(a) + cabs_(l), a->r);
    for(int i = 0; i < a->r; i++) m->v[i * (a->r + 1)] = csub(m->v[i * (a->r + 1)], l);
    return cabs_(mdet(m, NULL)) < 1e-7 * s;
}
static wx run_eigen(char const *n, wx A, int size)
{
    bool values = !strcmp(n, "eigenvalues"), vectors = !strcmp(n, "eigenvectors"), diag = !strcmp(n, "diagonalise");
    if(values) {
        wx r = ASK1("eigenvals", A);
        if(R->err) return 0;
        wx l = r ? unlist(r) : 0;
        if(!l || w_count(l) != size || w_has_call(l, "rootof") || nowhere(l)) {        /* the roots of its polynomial, in C */
            wx p = ask2("charpoly", A, w_sym(WS_X));
            if(!p) return failed("No eigenvalues were found");
            cz pr[PR];
            int np = w_letters(A) ? 0 : all_roots(p, WS_X, pr);
            if(!np) return math("No exact form for its eigenvalues");
            bool any;
            l = w_new(W_LIST, 0, 0, 0);
            for(int i = 0; i < np; i++) w_add(l, cw_plain(pr[i], &any));
            R->approx = true;
            note("No exact form: decimals");
        }
        if(!l) return failed("No eigenvalues were found");
        l = nicer_all(l);
        if(!l) return 0;
        int good = 0;
        for(int t = 0; t < 3; t++) {
            seed = 900 + (uint32_t)t; letters_at(0);
            if(!mval(A, &mt[0])) continue;
            W_KIDS(k, l) { cz z; if(!w_eval(k, &z)) continue; if(!is_eigen(&mt[0], z)) return math("No answer that passed CG100+'s check"); good++; }
        }
        if(!good) note(NOT_CHECKED);
        wx show = w_new(W_SEQ, 0, 0, 0);
        W_KIDS(k, l) w_add(show, w_copy(k));
        R->show = show;
        return l;
    }
    wx r = ASK1("jordan", A);
    if(!r && !R->err && asked == GIAC_MATH) { into_c(true); r = ASK1("jordan", A); into_c(false); }
    if(R->err) return 0;
    if(!r || w_count(r) != 2) return failed("No answer found");
    if(w_has_call(r, "rootof")) return math("No exact form for its eigenvalues");
    wx P = nicer_all(wn[r].kid), J = nicer_all(wn[wn[r].kid].next);
    if(!P || !J) return 0;
    int good = 0;
    for(int t = 0; t < 4; t++) {                    /* A P = P J, and P can be turned back */
        seed = 910 + (uint32_t)t; letters_at(0);
        if(!mval(A, &mt[0]) || !mval(P, &mt[1]) || !mval(J, &mt[2])) continue;
        if(!mmul(&mt[0], &mt[1], &mt[3]) || !mmul(&mt[1], &mt[2], &mt[2]) || !mclose(&mt[3], &mt[2], 1e-7)) return math("No answer that passed CG100+'s check");
        mt[3] = mt[1];
        if(cabs_(mdet(&mt[3], NULL)) < 1e-12) return math("No answer that passed CG100+'s check");
        good++;
    }
    if(!good) note(NOT_CHECKED);
    bool flat = true;
    int own_[MD], i = 0;
    W_KIDS(row, J) { int j = 0; W_KIDS(e, row) { if(i < MD && j == i + 1 && !isnum(e, 0)) flat = false; if(j == i + 1 && j < MD) own_[j] = isnum(e, 0); j++; } i++; }
    own_[0] = 1;
    if(diag && !flat) return math("This matrix can't be diagonalised");
    if(vectors) {
        /* the columns that are eigenvectors, and their values */
        wx show = w_new(W_SEQ, 0, 0, 0), vals = w_new(W_LIST, 0, 0, 0);
        for(int j = 0; j < size; j++) {
            if(!own_[j]) continue;
            wx col = w_new(W_LIST, 0, 0, 0);
            W_KIDS(row, P) w_add(col, w_new(W_LIST, 0, w_copy(w_arg(row, j)), 0));
            wx one = w_call("for", w_copy(w_arg(w_arg(J, j), j)));
            w_add(one, col);
            w_add(show, one);
            wx v1 = w_new(W_LIST, 0, 0, 0);
            W_KIDS(row, P) w_add(v1, w_copy(w_arg(row, j)));
            w_add(vals, v1);
        }
        R->show = show;
        note("value: its vector, or any multiple of it");
        return vals;
    }
    R->show = row_of(W_SEQ, 2, (int)mat_sym('P', P), (int)mat_sym(diag ? 'D' : 'J', J));
    note(diag ? "A=PDP\xE5\xCA" : "A=PJP\xE5\xCA");
    return row_of(W_LIST, 2, (int)P, (int)J);
}
static wx mat_text(mat_t const *m)                  /* a matrix of small whole numbers */
{
    wx r = w_new(W_LIST, 0, 0, 0);
    for(int i = 0; i < m->r; i++) { wx l = w_new(W_LIST, 0, 0, 0); for(int j = 0; j < m->c; j++) w_add(l, w_int((long)m->v[i * m->c + j].re)); w_add(r, l); }
    return r;
}
static wx run_matrix(char const *n, wx c)
{
    wx A = w_arg(c, 0), B = w_arg(c, 1), r;
    int rows = 0, cols = 0;
    if(!A) return no(CW_SYNTAX, NULL);
    if(!has_list(A)) return math("A matrix belongs there: CATALOG");
    if(!mt) mt = part_malloc(MT * sizeof *mt);
    if(!mt) return no(CW_MEMORY, NULL);
#define IS(t) (!strcmp(n, t))
    if(IS("dot") || IS("cross") || IS("norm")) {
        if(IS("norm")) B = A;
        if(!B || wn[A].op != W_LIST || wn[B].op != W_LIST || w_count(A) != w_count(B)) return math("Two vectors of the same length");
        W_KIDS(k, A) if(wn[k].op == W_LIST) return math("A vector looks like [1,2,3]");
        if(IS("cross")) {
            if(w_count(A) != 3) return math("Vectors with 3 numbers each");
            r = w_new(W_LIST, 0, 0, 0);
            for(int i = 0; i < 3; i++) {
                int j = (i + 1) % 3, k = (i + 2) % 3;
                wx t = nicer(minus(A2(W_MUL, w_arg(A, j), w_arg(B, k)), A2(W_MUL, w_arg(A, k), w_arg(B, j))));
                if(!t) return 0;
                w_add(r, t);
            }
            return r;
        }
        r = w_new(W_ADD, 0, 0, 0);
        for(int i = 0; i < w_count(A); i++) w_add(r, A2(W_MUL, w_arg(A, i), w_arg(B, i)));
        if(IS("norm")) r = w_call("sqrt", r);
        wx t = ask(w_copy(r));
        if(!t) return failed("No answer found");
        if(same(r, t) == DIFFER) return math("No answer that passed CG100+'s check");
        return nicer(t);
    }
    if(!shape(A, &rows, &cols) || !rows) return math("A matrix of up to 6 by 6");
    bool letters = w_letters(A), square = rows == cols;
    if(IS("rank")) {
        letters_at(0);
        if(!mval(A, &mt[0])) return failed("No answer found");
        if(letters) note("For most values of the letters");
        return w_int(rank_of(&mt[0]));
    }
    if(!square && !IS("transpose") && !IS("rref") && !IS("qr")) return math("It needs as many rows as columns");
    if(IS("eigenvalues") || IS("eigenvectors") || IS("diagonalise") || IS("jordan")) return run_eigen(n, A, rows);
    if(IS("inverse")) {
        bool any = false;
        for(int t = 0; t < 3; t++) { letters_at(t); if(mval(A, &mt[0])) { double s = pow(grow(&mt[0]), rows); if(cabs_(mdet(&mt[0], NULL)) > 1e-12 * s) any = true; } }
        if(!any) return math("No inverse: its determinant is 0");
    }
    if(IS("lu") || IS("qr")) {
        r = ASK1(n, A);
        if(R->err) return 0;
        int parts = IS("lu") ? 3 : 2;
        if(!r || w_count(r) != parts) return failed("No answer found");
        wx X = w_arg(r, parts - 2), Y = w_arg(r, parts - 1);
        X = nicer_all(X); Y = nicer_all(Y);
        if(!X || !Y) return 0;
        int good = 0;
        for(int t = 0; t < 3; t++) {
            seed = 920 + (uint32_t)t; letters_at(0);
            if(!mval(A, &mt[0]) || !mval(X, &mt[1]) || !mval(Y, &mt[2])) continue;
            if(parts == 3) {                        /* its rows in the order giac says */
                wx p = w_arg(r, 0);
                mat_t *q = &mt[4];
                memset(q, 0, sizeof *q);
                q->r = q->c = rows;
                int i = 0;
                W_KIDS(k, p) { double at_; if(i >= rows || !w_real(k, &at_) || at_ < 0 || at_ >= rows) return failed("No answer found"); q->v[i++ * rows + (int)at_].re = 1; }
                if(!mmul(q, &mt[0], &mt[0])) continue;
                for(int a = 0; a < rows; a++) for(int b = 0; b < rows; b++) if((b > a && cabs_(mt[1].v[a * rows + b]) > 1e-9) || (b < a && cabs_(mt[2].v[a * rows + b]) > 1e-9)) return math("No answer that passed CG100+'s check");
            }
            if(!mmul(&mt[1], &mt[2], &mt[3]) || !mclose(&mt[3], &mt[0], 1e-7)) return math("No answer that passed CG100+'s check");
            good++;
        }
        if(!good) note(NOT_CHECKED);
        if(parts == 3) {
            wx p = mat_text(&mt[4]);
            R->show = row_of(W_SEQ, 3, (int)mat_sym('P', p), (int)mat_sym('L', X), (int)mat_sym('U', Y));
            note("PA=LU");
            letters_note(X, -1);
            return row_of(W_LIST, 3, (int)p, (int)X, (int)Y);
        }
        R->show = row_of(W_SEQ, 2, (int)mat_sym('Q', X), (int)mat_sym('R', Y));
        note("A=QR");
        return row_of(W_LIST, 2, (int)X, (int)Y);
    }
    if(IS("charpoly")) {
        int v = B ? arg_letter(c, 1) : WS_X;
        if(v < 0) return 0;
        r = ask2("charpoly", A, w_sym(v));
        if(!r) return failed("No answer found");
        if(wn[r].op == W_LIST) {                    /* with letters: only its coefficients */
            wx p = w_new(W_ADD, 0, 0, 0);
            int i = w_count(r) - 1;
            W_KIDS(k, r) { w_add(p, w_new(W_MUL, 0, w_copy(k), w_new(W_POW, 0, w_sym(v), w_int(i)))); i--; }
            r = ASK1("collect", p);
            if(!r) return failed("No answer found");
        }
        int good = 0;
        for(int t = 0; t < 4; t++) {
            cz g;
            seed = 930 + (uint32_t)t; letters_at(t % 3);
            if(!mval(A, &mt[0]) || !w_eval(r, &g)) continue;
            for(int i = 0; i < rows * rows; i++) { mt[0].v[i].re *= -1; mt[0].v[i].im *= -1; if(i % (rows + 1) == 0) mt[0].v[i] = cadd(mt[0].v[i], cw_env[v]); }
            double s = pow(grow(&mt[0]), rows);
            if(cabs_(csub(mdet(&mt[0], NULL), g)) > 1e-8 * s) return math("No answer that passed CG100+'s check");
            good++;
        }
        if(!good) note(NOT_CHECKED);
        return w_tidy(r);
    }
    r = ASK1(IS("inverse") ? "inv" : IS("transpose") ? "tran" : n, A);
    if(R->err) return 0;
    if(!r || nowhere(r)) return failed("No answer found");
    r = nicer_all(r);
    if(!r) return 0;
    int good = 0;
    for(int t = 0; t < 4; t++) {
        seed = 940 + (uint32_t)t; letters_at(t % 2);
        if(!mval(A, &mt[0]) || !mval(r, &mt[1])) continue;
        bool ok = true;
        if(IS("det")) { double s = pow(grow(&mt[0]), rows); ok = !mt[1].r && cabs_(csub(mdet(&mt[0], NULL), mt[1].v[0])) < 1e-8 * s; }
        else if(IS("trace")) { cz s = { 0, 0 }; for(int i = 0; i < rows; i++) s = cadd(s, mt[0].v[i * (rows + 1)]); ok = !mt[1].r && cabs_(csub(s, mt[1].v[0])) < 1e-9 * grow(&mt[0]) * rows; }
        else if(IS("transpose")) { ok = mt[1].r == cols && mt[1].c == rows; for(int i = 0; ok && i < rows; i++) for(int j = 0; j < cols; j++) ok = ok && cabs_(csub(mt[0].v[i * cols + j], mt[1].v[j * rows + i])) < 1e-9 * grow(&mt[0]); }
        else if(IS("inverse")) { mt[2] = mt[0]; if(cabs_(mdet(&mt[2], &mt[3])) == 0) continue; ok = mclose(&mt[3], &mt[1], 1e-6); }
        else if(IS("rref")) { rank_of(&mt[0]); ok = mclose(&mt[0], &mt[1], 1e-7); }
        if(!ok) return math("No answer that passed CG100+'s check");
        good++;
    }
    if(!good) note(NOT_CHECKED);
    if(IS("rref") && letters) note("For most values of the letters");
    letters_note(r, -1);
    return r;
}

/*--- whole numbers ---------------------------------------------------------------------------------------------------------------------------------*/
typedef unsigned long long ull;
static ull mulmod(ull a, ull b, ull m)
{
    if(!((a | b) >> 32)) return a * b % m;
    ull r = 0;
    for(a %= m; b; b >>= 1) { if(b & 1) r = r >= m - a ? r - (m - a) : r + a; a = a >= m - a ? a - (m - a) : a + a; }
    return r;
}
static ull powmod_(ull a, ull n, ull m) { ull r = 1 % m; for(a %= m; n; n >>= 1, a = mulmod(a, a, m)) if(n & 1) r = mulmod(r, a, m); return r; }
static bool prime(ull n)                            /* Miller and Rabin's, sure below 2^64 */
{
    static uint8_t const p[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37 };
    if(n < 2) return false;
    for(int i = 0; i < 12; i++) if(n % p[i] == 0) return n == p[i];
    ull d = n - 1;
    int s = 0;
    while(!(d & 1)) { d >>= 1; s++; }
    for(int i = 0; i < 12; i++) {
        ull x = powmod_(p[i], d, n);
        if(x == 1 || x == n - 1) continue;
        int k = 1;
        while(k < s && (x = mulmod(x, x, n)) != n - 1) k++;
        if(k >= s) return false;
    }
    return true;
}
static bool whole(wx a, long long *v)               /* up to 18 digits */
{
    int neg = 0;
    if(a && wn[a].op == W_NEG) { neg = 1; a = wn[a].kid; }
    if(!a || wn[a].op != W_NUM || strlen(w_name(a)) > 18 || strpbrk(w_name(a), ".e")) return false;
    *v = strtoll(w_name(a), NULL, 10);
    if(neg) *v = -*v;
    return true;
}
static bool any_whole(wx a) { if(a && wn[a].op == W_NEG) a = wn[a].kid; return a && wn[a].op == W_NUM && !strpbrk(w_name(a), ".e"); }
static wx big_int(ull v) { char t[24]; return w_num(t, snprintf(t, sizeof t, "%llu", v)); }
static wx sll(long long v) { return v < 0 ? w_new(W_NEG, 0, big_int(0ull - (ull)v), 0) : big_int((ull)v); }
/* a's value modulo p, exactly: whole numbers of any length, products, powers, fractions */
static bool residue(wx a, ull p, ull *r)
{
    wx k = wn[a].kid;
    ull x, y;
    switch(wn[a].op) {
    case W_NUM: { *r = 0; for(char const *t = w_name(a); *t; t++) { if(*t < '0' || *t > '9') return false; *r = (*r * 10 + (ull)(*t - '0')) % p; } return true; }
    case W_ADD: *r = 0; W_KIDS(m, a) { if(!residue(m, p, &x)) return false; *r = (*r + x) % p; } return true;
    case W_MUL: *r = 1; W_KIDS(m, a) { if(!residue(m, p, &x)) return false; *r = *r * x % p; } return true;
    case W_NEG: if(!residue(k, p, &x)) return false; *r = (p - x) % p; return true;
    case W_DIV: if(!residue(k, p, &x) || !residue(wn[k].next, p, &y) || !y) return false; *r = x * powmod_(y, p - 2, p) % p; return true;
    case W_POW: { long long n; if(!residue(k, p, &x) || !whole(wn[k].next, &n)) return false; if(n < 0) { if(!x) return false; x = powmod_(x, p - 2, p); n = -n; } *r = powmod_(x, (ull)n, p); return true; }
    case W_FACT: { long long n; if(!whole(k, &n) || n < 0 || n > 20000) return false; *r = 1; for(long long i = 2; i <= n; i++) *r = *r * (ull)i % p; return true; }
    }
    return false;
}
static int same_exact(wx a, wx b)                   /* UNKNOWN: not whole numbers and fractions */
{
    static ull const ps[] = { 2147483647, 1000000007, 998244353 };
    for(int i = 0; i < 3; i++) { ull x, y; if(!residue(a, ps[i], &x) || !residue(b, ps[i], &y)) return UNKNOWN; if(x != y) return DIFFER; }
    return SAME;
}
static wx run_factor(wx f, wx call);
static wx run_number(char const *n, wx c)
{
    wx a[3] = { 0 };
    long long v[3] = { 0 };
    int k = 0, small = 0;
    W_KIDS(q, c) {
        if(k == 3) return math("Too many numbers in the brackets");
        a[k] = w_copy(q);
        if(!any_whole(q) && !has_list(q) && !w_letters(q)) { a[k] = ask(w_copy(q)); if(!a[k]) return failed("Whole numbers belong there"); }
        if(whole(a[k], &v[k])) small++;
        k++;
    }
    if(!k) return no(CW_SYNTAX, NULL);
    bool all = small == k;
    if((IS("gcd") || IS("lcm")) && k >= 2 && !any_whole(a[0])) {     /* of polynomials */
        wx r = ask2(n, a[0], a[1]);
        if(!r) return failed("No answer found");
        note(NOT_CHECKED);
        r = ASK1("factor", r);
        return r ? w_tidy(r) : failed("No answer found");
    }
    if(IS("ichinrem")) {
        if(k < 2 || !has_list(a[0]) || !has_list(a[1])) return math("ichinrem([remainder,number],[...])");
        wx r = ask2(n, a[0], a[1]);
        long long x, m, p, q;
        if(!r || !whole(w_arg(r, 0), &x) || !whole(w_arg(r, 1), &m) || m <= 0) return failed("No number leaves these remainders");
        x = (x % m + m) % m;
        for(int i = 0; i < 2; i++) if(!whole(w_arg(a[i], 0), &p) || !whole(w_arg(a[i], 1), &q) || !q || (x - p) % q) return math("No number leaves these remainders");
        wx s = w_new(W_ADD, 0, sll(x), w_new(W_MUL, 0, sll(m), w_sym(WS_N0)));
        R->show = rel(w_sym(WS_X), WR_EQ, s);
        note("n: any whole number");
        return sll(x);
    }
    for(int i = 0; i < k; i++) if(!any_whole(a[i])) return math("Whole numbers belong there");
    if(IS("ifactor")) return run_factor(a[0], 0);
    if(IS("isprime")) {
        bool is;
        if(all) is = v[0] > 1 && prime((ull)v[0]);
        else {
            wx r = ASK1("isprime", a[0]);
            if(!r) return failed("No answer found");
            is = !(issym(r, WS_FALSE) || isnum(r, 0));
            if(is) note("Prime by a test that is almost sure");
        }
        return word(is ? "Prime" : "Not prime");
    }
    if(IS("nextprime") || IS("prevprime")) {
        int d = IS("nextprime") ? 1 : -1;
        if(all && v[0] < 900000000000000000ll) {
            long long p = v[0] + d;
            if(d < 0 && v[0] <= 2) return math("No prime is smaller than 2");
            if(p < 2) p = 2;
            while(!prime((ull)p)) { p += d; if(dead()) return 0; }
            return sll(p);
        }
        wx r = ASK1(n, a[0]);
        if(!r) return failed("No answer found");
        note(NOT_CHECKED);
        return r;
    }
    if(IS("idivis") || IS("euler")) {
        if(all && v[0] <= 0) return math("Whole numbers above 0");
        wx r = ASK1(n, a[0]);
        if(!r) return failed("No answer found");
        if(!all || v[0] > 1000000000000ll) { note(NOT_CHECKED); return r; }
        /* its divisors counted, its phi worked out, by trial */
        ull m = (ull)v[0], phi = m, count = 1;
        for(ull p = 2; p * p <= m; p++) { if((p & 4095) == 0 && dead()) return 0; int e = 0; while(m % p == 0) { m /= p; e++; } if(e) { phi = phi / p * (p - 1); count *= (ull)e + 1; } }
        if(m > 1) { phi = phi / m * (m - 1); count *= 2; }
        if(IS("euler")) return big_int(phi);
        if((ull)w_count(r) != count) return math("No answer that passed CG100+'s check");
        wx s = w_new(W_LIST, 0, 0, 0);              /* in order */
        long long last = 0;
        for(ull i = 0; i < count; i++) { long long best = 0, q; W_KIDS(t, r) if(whole(t, &q) && q > last && (!best || q < best)) best = q; if(!best || v[0] % best) return math("No answer that passed CG100+'s check"); w_add(s, sll(best)); last = best; }
        R->show = w_new(W_SEQ, 0, 0, 0);
        W_KIDS(t, s) w_add(R->show, w_copy(t));
        return s;
    }
    if(IS("powmod")) {
        if(k != 3) return math("powmod(number,power,modulo)");
        if(!small || !all || v[2] <= 0) { if(all) return math("The last number must be above 0"); }
        else if(v[1] >= 0) { long long b = v[0] % v[2]; if(b < 0) b += v[2]; return big_int(powmod_((ull)b, (ull)v[1], (ull)v[2])); }
        wx r = ask3("powmod", a[0], a[1], a[2]);
        if(!r) return failed("No answer found");
        note(NOT_CHECKED);
        return r;
    }
    if(k != 2) return math("Two whole numbers belong there");
    if(all && (IS("mod") || IS("iquo") || IS("invmod")) && v[1] <= 0) return math("The second number must be above 0");
    if(all) {
        long long x = v[0] < 0 ? -v[0] : v[0], y = v[1] < 0 ? -v[1] : v[1], u0 = 1, u1 = 0, w0 = 0, w1 = 1;
        long long r = v[0] % (v[1] ? v[1] : 1);
        if(IS("mod")) return sll(r < 0 ? r + v[1] : r);
        if(IS("iquo")) return sll((v[0] - (r < 0 ? r + v[1] : r)) / v[1]);
        while(y) { long long q = x / y, t = x - q * y; x = y; y = t; t = u0 - q * u1; u0 = u1; u1 = t; t = w0 - q * w1; w0 = w1; w1 = t; }
        if(v[0] < 0) u0 = -u0;
        if(v[1] < 0) w0 = -w0;
        if(IS("gcd")) return sll(x);
        if(IS("lcm")) { if(!x) return w_int(0); ull p = (ull)((v[0] < 0 ? -v[0] : v[0]) / x), q = (ull)(v[1] < 0 ? -v[1] : v[1]); if(q && p > 9000000000000000000ull / q) { wx s = ask2("lcm", a[0], a[1]); if(s) note(NOT_CHECKED); return s ? s : failed("No answer found"); } return big_int(p * q); }
        if(IS("invmod")) return x != 1 ? math("No inverse: they share a factor") : sll((u0 % v[1] + v[1]) % v[1]);
        if(IS("egcd")) {
            R->show = w_new(W_REL, WR_EQ, w_new(W_ADD, 0, w_new(W_MUL, 0, sll(v[0]), sll(u0)), w_new(W_MUL, 0, sll(v[1]), sll(w0))), sll(x));
            return w_new(W_LIST, 0, 0, 0) ? row_of(W_LIST, 3, (int)sll(x), (int)sll(u0), (int)sll(w0)) : 0;
        }
    }
    wx r = ask2(IS("mod") ? "irem" : IS("egcd") ? "iegcd" : IS("invmod") ? "invmod" : n, a[0], a[1]);
    if(!r) return failed("Too long a number for this");
    note(NOT_CHECKED);
    return r;
}

/*--- algebra ----------------------------------------------------------------------------------------------------------------------------------------*/
static wx checked(wx a, wx r, bool form)            /* r says the same as a, or it isn't shown */
{
    if(R->err) return 0;
    if(!r || nowhere(r)) return failed(r ? "Undefined" : "No answer found");
    int ok = same(a, r);
    if(ok == UNKNOWN || (!w_letters(a) && ok == SAME)) { int e = same_exact(a, r); if(e != UNKNOWN) ok = e; }
    if(ok == DIFFER) return math("No answer that passed CG100+'s check");
    if(ok == POSITIVE) note("For letters above 0");
    if(ok == UNKNOWN) note(NOT_CHECKED);
    return form ? w_tidy(r) : r;
}
static bool prime_parts(wx a)                       /* a product of powers of primes, those short enough looked at */
{
    long long v;
    if(wn[a].op == W_NUM) return !whole(a, &v) || prime((ull)v) || v == 1;
    if(wn[a].op == W_POW) return prime_parts(wn[a].kid);
    if(wn[a].op != W_MUL && wn[a].op != W_NEG) return false;
    W_KIDS(k, a) if(!prime_parts(k)) return false;
    return true;
}
static wx run_factor(wx f, wx call)
{
    (void)call;
    if(!w_letters(f) && !any_whole(f)) { wx t = ask(w_copy(f)); if(!t) return failed("No answer found"); if(any_whole(t)) f = t; }
    if(any_whole(f)) {
        if(isnum(f, 0) || isnum(f, 1)) return w_copy(f);
        wx r = giac_on() ? ASK1("ifactor", f) : ASK1("factor", f);
        if(!r) return failed("No answer found");
        if(same_exact(f, r) != SAME || !prime_parts(r)) return math("No answer that passed CG100+'s check");
        return r;
    }
    wx r = ASK1("factor", f);
    r = checked(f, r, true);
    if(r && w_letters(f) && w_same(r, w_tidy(f)) && wn[f].op == W_ADD && is_poly(f, first_letter(f))) note("No factors with whole numbers");
    return r;
}
static wx run_algebra(char const *n, wx c)
{
    wx f = w_arg(c, 0), g = w_arg(c, 1);
    if(!f) return no(CW_SYNTAX, NULL);
    if(IS("factor")) {
        if(wn[f].op == W_REL) return math("Take everything to one side first");
        if(!g) return run_factor(f, c);
        return checked(f, ask(w_copy(c)), true);
    }
    if(IS("subst")) {
        if(!g || (wn[g].op != W_REL && wn[g].op != W_LIST) || (wn[g].op == W_REL && wn[g].sub != WR_EQ)) return math("subst(sum,x=value)");
        wx l = unlist(g), r = f;
        /* all at once: by way of letters nobody typed */
        int i = 0;
        W_KIDS(k, l) { if(wn[k].op != W_REL || wn[wn[k].kid].op != W_SYM || i > 9) return math("subst(sum,x=value)"); r = w_put(r, wn[wn[k].kid].sub, w_sym(WS_N0 + i++)); }
        i = 0;
        W_KIDS(k, l) r = w_put(r, WS_N0 + i++, wn[wn[k].kid].next);
        wx t = ask(w_copy(r));
        if(R->err) return 0;
        if(t && (infinite(t) || nowhere(t))) return math("Undefined there");
        t = checked(r, t, false);
        return t ? nicer(t) : 0;
    }
    if(IS("compsq")) {
        int v = arg_letter(c, 1);
        if(v < 0) return 0;
        return checked(f, ask2("canonical_form", f, w_sym(v)), true);
    }
    if(IS("together")) return checked(f, ASK1("normal", f), true);
    if(IS("logcombine")) return checked(f, ASK1("lncollect", f), true);
    if(IS("polydiv") || IS("quo") || IS("rem")) {
        if(!g) return math("polydiv(top,bottom)");
        int v = letter_of(f);
        if(v < 0) v = first_letter(g);
        if(v < 0 || !is_poly(f, v) || !is_poly(g, v)) return math("Polynomials in one letter belong there");
        wx r = ask3("quorem", f, g, w_sym(v));
        if(!r || w_count(r) != 2) return failed("No answer found");
        wx q = wn[r].kid, m = wn[q].next;
        if(!IS("polydiv")) return checked(f, w_new(W_ADD, 0, A2(W_MUL, q, g), w_copy(m)), false) ? w_tidy(IS("quo") ? q : m) : 0;
        wx t = isnum(m, 0) ? w_copy(q) : w_new(W_ADD, 0, w_copy(q), A2(W_DIV, m, g));
        char s[60] = "Remainder ";
        if(plain_text(w_tidy(m), s, 50, false)) note(s);
        return checked(A2(W_DIV, f, g), t, true);
    }
    return no(CW_SYNTAX, NULL);
}
static wx run_plain(wx a)
{
    if(wn[a].op == W_NUM && !strpbrk(w_name(a), ".e")) return w_copy(a);
    if(wn[a].op == W_WORD) return w_copy(a);
    if(wn[a].op == W_SEQ) { wx r = w_new(W_SEQ, 0, 0, 0); W_KIDS(k, a) { wx t = run_plain(k); if(!t) return 0; w_add(r, t); } return r; }
    if(wn[a].op == W_SYM && !nowhere(a)) return w_copy(a);
    if(wn[a].op == W_REL || wn[a].op == W_AND || wn[a].op == W_OR) {
        if(!w_letters(a)) { for(int i = 0; i < WS_COUNT; i++) cw_env[i].re = 0; int t = w_truth(a); return t < 0 ? math("Undefined") : word(t ? "True" : "False"); }
        int v = letter_of(a);
        if(v < 0) return math("Say for which letter: solve(...,a)");
        return run_solve(w_call("solve", w_copy(a)), false);
    }
    bool deg = degree_trap(a);
    wx r = ask(w_copy(a));
    if(R->err) return 0;
    if(!r) return failed("Undefined");
    if(nowhere(r) || (infinite(r) && !w_has(a, WS_INF))) return math("Undefined");
    if(infinite(r)) return r;
    wx q = checked(a, r, false);
    if(!q) return 0;
    if(deg) note("Angles in radians. In degrees: 30\x8C");
    return nicer(q);
}

/*--- a formula made ready --------------------------------------------------------------------------------------------------------------------------------*/
void cw_forget_all(void) { memset(cw_assumed, 0, sizeof cw_assumed); cw_told = false; }
static wx real_root(wx n, wx b)                     /* b^(1/n), -(-b)^(1/n) for b below 0; what comes out of it whole is out: 16^(1/3) is 2*2^(1/3) */
{
    double x;
    long long v, m;
    if(w_real(b, &x) && x < 0) return w_new(W_NEG, 0, real_root(n, wn[b].op == W_NEG ? wn[b].kid : w_tidy(w_new(W_NEG, 0, w_copy(b), 0))), 0);
    if(wn[b].op == W_DIV && whole(wn[b].kid, &v) && whole(wn[wn[b].kid].next, &m)) {
        wx const top = real_root(n, wn[b].kid);
        return w_new(W_DIV, 0, top, real_root(n, wn[wn[b].kid].next));
    }
    long out = 1;
    if(whole(b, &v) && whole(n, &m) && m > 1 && m < 40 && v > 1 && v < 1000000000000LL) {
        for(long k = 2; k <= 10000; k++) {
            long long p = 1;
            for(int i = 0; i < m && p <= v; i++) p *= k;
            if(p > v) break;
            while(v % p == 0) { v /= p; out *= k; }
        }
        if(out > 1) {
            char t[24];
            if(v == 1) return w_int(out);
            snprintf(t, sizeof t, "%lld", v);
            return w_new(W_MUL, 0, w_int(out), w_new(W_POW, 0, w_num(t, (int)strlen(t)), w_new(W_DIV, 0, w_int(1), w_copy(n))));
        }
    }
    return w_new(W_POW, 0, w_copy(b), w_new(W_DIV, 0, w_int(1), w_copy(n)));
}
static bool root_power(wx a)                        /* 8^(1/3) */
{
    long long v, n;
    wx b = wn[a].op == W_POW ? wn[a].kid : 0, e = b ? wn[b].next : 0;
    return e && whole(b, &v) && v > 1 && wn[e].op == W_DIV && isnum(wn[e].kid, 1) && whole(wn[wn[e].kid].next, &n) && n > 2;
}
static bool num_root(wx a)                          /* a root of a number in it */
{
    if(((w_is(a, "root") || w_is(a, "surd")) && !w_letters(a)) || root_power(a)) return true;
    W_KIDS(k, a) if(num_root(k)) return true;
    return false;
}
static wx fill(wx a, int deep)
{
    if(!a || deep > 60) { cw_full = true; return 0; }
    int op = wn[a].op;
    wx r = w_new(op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) { wx v = fill(k, deep + 1); if(!v) return 0; w_add(r, v); }
    if(op == W_POW) {                               /* (-8)^(1/3) is the real root, -2, as in Calculate */
        wx b = wn[r].kid, e = wn[b].next, q = wn[e].op == W_DIV ? wn[wn[e].kid].next : 0;
        double x;
        if(q && wn[q].op == W_NUM && strchr("13579", w_name(q)[strlen(w_name(q)) - 1]) && !w_letters(b) && w_real(b, &x) && x < 0) {
            wx root = real_root(q, b);
            return isnum(wn[e].kid, 1) ? root : w_new(W_POW, 0, root, w_copy(wn[e].kid));
        }
        if(root_power(r)) return real_root(q, b);
    }
    if(w_is(r, "root") || w_is(r, "surd")) {        /* a number's: as a power, which giac makes shorter inside a sum too (its surd(8,3)/24 stays that) */
        wx q = wn[r].kid, b = q ? wn[q].next : 0;
        double x;
        if(b && w_is(r, "surd")) { wx t = q; q = b; b = t; }
        if(b && wn[q].op == W_NUM && !strpbrk(w_name(q), ".e") && !isnum(q, 0) && !w_letters(b) && w_real(b, &x) && (x > 0 || (x < 0 && strchr("13579", w_name(q)[strlen(w_name(q)) - 1])))) return real_root(q, b);
    }
    return r;
}
static wx cw_filled(wx a) { return fill(a, 0); }

/*--- a line ------------------------------------------------------------------------------------------------------------------------------------------*/
static bool is_ordinary(char const *n)              /* a function of numbers, no question */
{
    static char const names[] = " sin cos tan asin acos atan ln log10 log exp sqrt root logb surd abs floor ceil sign re im conj arg sinh cosh tanh asinh acosh atanh sec csc cot erf Gamma Heaviside Si Ci Ei LambertW comb perm factorial round piecewise when ";
    char t[24];
    if(!n[1]) return true;
    snprintf(t, sizeof t, " %.20s ", n);
    return strstr(names, t) != NULL;
}
static wx run_call(wx c)
{
    char const *n = w_name(c);
    if(w_is(c, "simplify")) {
        wx f = w_arg(c, 0);
        if(!f || w_arg(c, 1)) return no(CW_SYNTAX, NULL);
        wx a = ASK1("simplify", f);
        if(a && giac_on() && same(f, a) == DIFFER) { soiled = true; a = ASK1("simplify", f); }     /* (sqrt(x^2) came back as x: something was assumed) */
        wx r = checked(f, a, true);
        return r && w_size(r) > w_size(w_tidy(f)) && !R->note[0] ? w_tidy(f) : r;
    }
    if(IS("diff")) return run_diff(c);
    if(IS("integrate")) return run_integrate(c);
    if(IS("limit")) return run_limit(c);
    if(IS("series")) return run_series(c);
    if(IS("sum") || IS("product")) return run_sum(c, IS("product"));
    if(IS("solve") || IS("csolve") || IS("linsolve")) return run_solve(c, IS("csolve"));
    if(IS("nsolve")) return run_nsolve(c);
    if(IS("desolve")) return run_desolve(c);
    if(IS("rsolve")) return run_rsolve(c);
    if(IS("laplace") || IS("ilaplace")) return run_laplace(c, IS("ilaplace"));
    if(IS("ztrans") || IS("invztrans")) return run_z(c, IS("invztrans"));
    if(IS("fourier")) return run_fourier(c);
    if(IS("fseries")) return run_fseries(c);
    static char const mats[] = " det inverse transpose rref rank trace eigenvalues eigenvectors diagonalise jordan lu qr charpoly dot cross norm ",
        nums[] = " isprime ifactor nextprime prevprime gcd lcm mod iquo powmod invmod egcd idivis euler ichinrem ",
        algs[] = " factor subst compsq together logcombine polydiv quo rem ", vecs[] = " grad divergence curl laplacian hessian ";
    char t[24];
    snprintf(t, sizeof t, " %.20s ", n);
    if(strstr(mats, t)) return run_matrix(n, c);
    if(strstr(nums, t)) return run_number(n, c);
    if(strstr(algs, t)) return run_algebra(n, c);
    if(strstr(vecs, t)) return run_slopes(n, c);
    cw_cmd_t const *q = cw_cmd(n);
    wx r = ask(w_copy(c));
    if(R->err) return 0;
    if(!r) return failed("No answer found");
    if(w_is(r, n) && !wn[wn[r].kid].next && !q) return math("giac left it as it is");
    if(q && (q->flags & CM_EQ)) return checked(w_arg(c, 0), r, true);
    if(nowhere(r)) return math("Undefined");
    note(NOT_CHECKED);
    return w_tidy(r);
}
#undef IS
bool cw_ordinary(wx a) { if(wn[a].op == W_CALL && !is_ordinary(w_name(a))) return false; W_KIDS(k, a) if(!cw_ordinary(k)) return false; return true; }
static bool is_work(wx a) { return wn[a].op == W_CALL && !is_ordinary(w_name(a)); }
/* every question inside it answered, from the inside out */
static wx resolve(wx a, bool top)
{
    if(R->err || !a) return 0;
    if(wn[a].op == W_CALL && (w_is(a, "desolve") || w_is(a, "rsolve"))) return run_call(a);
    wx r = w_new(wn[a].op, wn[a].sub, 0, 0);
    if(!r) return dead(), (wx)0;
    wn[r].val = wn[a].val;
    W_KIDS(k, a) { wx v = resolve(k, false); if(!v) return 0; w_add(r, v); }
    if(!is_work(r)) return r;
    wx s = R->show;
    if(!top) R->show = 0;
    wx v = run_call(r);
    if(!top) { R->show = s; if(v && wn[v].op == W_WORD) return math("A word can't be used in a sum"); }
    return v;
}
static wx run_assume(wx c)
{
    wx show = 0;
    int s = -1, how = -1;
    W_KIDS(k, c) {
        if(wn[k].op == W_SYM && wn[k].sub < WS_LETTERS) { s = wn[k].sub; how = -1; continue; }
        if(wn[k].op == W_WORD && s >= 0) how = AS_WHOLE;
        else if(wn[k].op == W_REL && wn[wn[k].kid].op == W_SYM && wn[wn[k].kid].sub < WS_LETTERS && isnum(wn[wn[k].kid].next, 0)) {
            s = wn[wn[k].kid].sub;
            how = wn[k].sub == WR_GT ? AS_POS : wn[k].sub == WR_LT ? AS_NEG : wn[k].sub == WR_GE ? AS_NONNEG : -1;
        }
        if(how < 0) return math("a>0, a<0, a\x12""0 or n,integer");
        cw_assumed[s] = (uint8_t)how;
        cw_told = false;
        show = 1;
    }
    if(!show) return math("a>0, a<0, a\x12""0 or n,integer");
    return word("Assumed");
}
/* a number added to a row of values, or such a row squared: giac adds it to the last of them (a polynomial's constant), or multiplies the row by
   itself. On Calculate it is an error too */
static bool only_number(wx a) { if(wn[a].op == W_LIST || wn[a].op == W_CALL || wn[a].op == W_WORD || wn[a].op == W_REL) return false; W_KIDS(k, a) if(!only_number(k)) return false; return true; }
static bool mixes(wx a)
{
    bool row = false, num = false;
    if(wn[a].op == W_POW && wn[wn[a].kid].op == W_LIST && wn[wn[a].kid].kid && wn[wn[wn[a].kid].kid].op != W_LIST) return true;
    W_KIDS(k, a) {
        if(mixes(k)) return true;
        wx const v = wn[k].op == W_NEG ? wn[k].kid : k;
        if(wn[v].op == W_LIST) row = true;
        else num |= only_number(v);
    }
    return wn[a].op == W_ADD && row && num;
}
void cw_work(wx a, expr_t const *typed, cw_out_t *r)
{
    (void)typed;
    memset(r, 0, sizeof *r);
    R = r;
    own_used = false;
    trig_all = cplx_all = false;
    in_ = part_malloc(IN + OUT);
    if(!in_) { r->err = CW_MEMORY; return; }
    out_ = in_ + IN;
    wx v = 0;
    if(w_is(a, "assume")) v = run_assume(a);
    else if(wn[a].op == W_STO) no(CW_SYNTAX, NULL);
    else if(mixes(a)) no(CW_MATH, "A number and a list don't go together");
    else {
        wx f = cw_filled(a);
        if(!f) dead();
        else {
            bool q = is_work(f);
            v = resolve(f, true);
            if(v && !q) v = run_plain(v);
            if(v && !r->err && !r->show && num_root(v)) {      /* subst(root(3,x)/x,x=8): what came out is a number now */
                wx s = fill(v, 0);
                if(s && (s = nicer(s)) != 0 && same(v, s) == SAME) v = s;
            }
        }
    }
    if(v && has_point(v) && !has_point(a)) { r->approx = true; note("No exact form: a decimal"); }
    if(!v && !r->err) no(cw_full ? CW_LONG : CW_MATH, "No answer found");
    if(work_stop()) r->err = CW_STOP;
    r->val = v;
    if(!r->show) r->show = v;
    r->own = own_used;
    free(in_);
    free(mt);
    in_ = NULL; mt = NULL;
}

/*--- as decimals -------------------------------------------------------------------------------------------------------------------------------------*/
static wx cw_plain(cz z, bool *any)
{
    double big = fmax(fabs(z.re), fabs(z.im));
    *any = true;
    if(fabs(z.im) <= 1e-12 * big) return number_of(z.re);
    wx im = fabs(fabs(z.im) - 1) < 1e-13 ? w_sym(WS_I) : w_new(W_MUL, 0, number_of(fabs(z.im)), w_sym(WS_I));
    if(z.im < 0) im = w_new(W_NEG, 0, im, 0);
    return fabs(z.re) < 1e-12 * big ? im : w_new(W_ADD, 0, number_of(z.re), im);
}
static wx dec(wx a, bool *any)
{
    cz z;
    int op = wn[a].op;
    if(op == W_NUM || op == W_WORD || op == W_DASH) return w_copy(a);
    bool part = op != W_LIST && op != W_SEQ && op != W_REL && op != W_AND && op != W_OR && op != W_STO;
    if(part && !w_letters(a)) {
        if(issym(a, WS_I) || infinite(a) || !w_eval(a, &z)) return w_copy(a);
        return cw_plain(z, any);
    }
    wx r = w_new(op, wn[a].sub, 0, 0);
    if(!r) return 0;
    wn[r].val = wn[a].val;
    if(op == W_MUL || op == W_ADD) {                /* its numbers first, as one */
        wx nums = w_new(op, 0, 0, 0), rest = w_new(op, 0, 0, 0);
        W_KIDS(k, a) w_add(w_letters(k) || issym(k, WS_I) ? rest : nums, w_copy(k));
        if(wn[nums].kid) { wx one = wn[wn[nums].kid].next ? dec(nums, any) : dec(wn[nums].kid, any); if(op == W_MUL) w_add(r, one); W_KIDS(k, rest) w_add(r, dec(k, any)); if(op == W_ADD) w_add(r, one); return wn[wn[r].kid].next ? r : wn[r].kid; }
    }
    int i = 0;
    W_KIDS(k, a) w_add(r, op == W_POW && i++ && wn[k].op == W_NUM ? w_copy(k) : dec(k, any));
    return r;
}
wx cw_decimal(wx a)
{
    bool any = false;
    wx r = a ? dec(a, &any) : 0;
    return any && !cw_full ? r : 0;
}

/*--- CG100+'s own working for the same sum ------------------------------------------------------------------------------------------------------------*/
static bool truth_like(wx a)                        /* an inequality or some */
{
    if(wn[a].op == W_REL) return wn[a].sub != WR_EQ;
    if(wn[a].op != W_AND && wn[a].op != W_OR && wn[a].op != W_SEQ) return false;
    W_KIDS(k, a) if(truth_like(k)) return true;
    return false;
}
static bool in_other(wx k, wx b) { W_KIDS(m, b) { int s = same(wn[k].op == W_REL ? wn[wn[k].kid].next : k, wn[m].op == W_REL ? wn[wn[m].kid].next : m); if(s == SAME || s == POSITIVE) return true; } return false; }
bool cw_working(wx line, wx val)
{
    static cw_out_t quiet;
    memset(&quiet, 0, sizeof quiet);
    R = &quiet;
    wx f = cw_filled(line);
    if(!f || !val || wn[val].op == W_WORD || wn[f].op == W_STO || !cas_here()) return false;
    if(wn[f].op == W_REL) f = w_call("solve", f);
    char *t = part_malloc(300);
    expr_t *e = m2_new(NULL, 0, false);
    int code = EV_SYNTAX;
    bool ok = false;
    if(t && e && w_cas(f, t, 250) >= 0 && cas_line(t, e, &code) && code == EV_OK && cas_work_nrows > 0) {
        wx r = w_line(e, NULL);
        if(r && wn[r].op == W_LIST && wn[r].kid && wn[wn[r].kid].op == W_REL && wn[wn[r].kid].sub != WR_EQ) wn[r].op = wn[wn[r].kid].next ? W_OR : W_AND;
        if(r) {
            bool sums = truth_like(r) || truth_like(val);
            if(sums) {
                ok = true;
                for(int i = 0; i < 200 && ok; i++) { double x = (i - 99.63) * .31; for(int j = 0; j < WS_COUNT; j++) { cw_env[j].re = x; cw_env[j].im = 0; } ok = (w_truth(r) == 1) == (w_truth(val) == 1); }
            }
            else if(w_is(f, "integrate") && !w_arg(f, 2)) {       /* (they may differ by a constant) */
                int v = w_arg(f, 1) ? wn[w_arg(f, 1)].sub : WS_X;
                wx d = without(r, "none");
                if(wn[d].op == W_ADD) { wx q = w_new(W_ADD, 0, 0, 0); W_KIDS(k, d) if(w_has(k, v)) w_add(q, w_copy(k)); d = wn[q].kid ? q : d; }
                ok = is_slope(d, w_arg(f, 0), v) == SAME;
            }
            else if(wn[r].op == W_SEQ || wn[r].op == W_REL || wn[r].op == W_LIST || wn[val].op == W_LIST) {
                wx a = unlist(r), b = unlist(val);
                ok = w_count(a) == w_count(b);
                W_KIDS(k, a) ok = ok && in_other(k, b);
                if(!ok && !has_list(val)) ok = false;
            }
            else { int s = same(r, val); ok = s == SAME || s == POSITIVE; }
        }
    }
    if(!ok) { for(int i = 0; i < cas_work_nrows; i++) m2_free(cas_work_rows[i]); free(cas_work_rows); cas_work_rows = NULL; cas_work_nrows = 0; }
    m2_free(e);
    free(t);
    return ok;
}
