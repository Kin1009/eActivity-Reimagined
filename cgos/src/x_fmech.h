/* V110FMMECH: Further Maths mechanics (OCR B (MEI) Y421, Y431) question types for Solve a Question, part of x_furth.c:
   its rows, heads and commands, and x_further.h's helpers (fw, fa, fl, fparse, fangle, lin1, fval).
   Every field takes letters. g stays a letter until the end, so an answer is there in terms of g and as a number.
   This file: dimensions, collisions, impulse, power, work and energy, circles. x_fmech2.h: the rest. */
#define SG 6                                /* the letters G (g), E (restitution), J (the vector), V */
#define SEL 4
#define SJ 9
#define SV 21
#define OMEGA "\xe6\x58"
#define TMS "\xa9"
#define INTG "\xe6\xbb"
#define HALF FRA("1", "2")

/* a long solution with letters in it filled the CAS's store: what a step leaves behind goes with the step */
#define KEPT(call) { cas_mark_t m_ = cas_mark(); cx r_ = call; cas_work_reset(); cas_keep(m_, &r_, 1); return r_; }
static cx k_sm(cx e) KEPT(sm(e))
static cx k_expand(cx e) KEPT(cas_expand(e))
static cx k_diff(cx e, int s) KEPT(cas_diff(e, s))
static cx k_subst(cx e, int s, cx v) KEPT(cas_subst(e, s, v))
static cx k_together(cx e) KEPT(cas_together(e))
static cx k_factor(cx e) KEPT(cas_factor(e))
static cx k_top(cx e) KEPT(cas_top(e))
static cx k_solve(cx e, int s) KEPT(cas_solve(e, s))
static cx k_integ(cx e, int s) KEPT(integ(e, s))
static cx k_lin1(cx e, int s) KEPT(lin1(e, s))
#define sm k_sm
#define cas_expand k_expand
#define cas_diff k_diff
#define cas_subst k_subst
#define cas_together k_together
#define cas_factor k_factor
#define cas_top k_top
#define cas_solve k_solve
#define integ k_integ
#define lin1 k_lin1

static bool m_gt;                           /* g was typed */
static bool m_exp;                          /* a typed E is e = 2.718 here (not a coefficient of restitution) */
static cx m_g;                              /* g's value: 49/5, what was typed, or the letter */
static void g_of(char const *s, int f, bool *ok)
{
    m_g = c_rat(49, 5);
    m_gt = s && *s;
    if(m_gt) m_g = parse(s, f, ok);
}
static cx G_(void) { return c_sym(SG); }
static cx gf(cx v) { return v ? sm_at(v, SG, m_g) : 0; }
/* sin(30) typed in a field is in degrees (sin(2T) and sin(pi/6) are not) */
static cx deg_trig(cx e)
{
    int ty = c_type(e), n = c_n(e);
    if(ty == C_FN && c_kind(e) <= F_TAN && isfinite(fval(c_arg(e, 0))) && c_free_of(e, S_PI)) return c_fn(c_kind(e), c_mul(c_arg(e, 0), c_div(Pi(), c_int(180))));
    if(ty != C_ADD && ty != C_MUL && ty != C_POW && ty != C_LIST && ty != C_REL) return e;
    cx v[24];
    if(n > 24) return e;
    for(int i = 0; i < n; i++) v[i] = deg_trig(c_arg(e, i));
    return ty == C_ADD ? c_sum(v, n) : ty == C_MUL ? c_prod(v, n) : ty == C_POW ? c_pow(v[0], v[1]) : ty == C_LIST ? c_list(v, n) : c_rel(c_kind(e), v[0], v[1]);
}
/* what a field's text is split into at its top commas: "(0,0),(5A,0)" is 2 */
static int split_top(char const *s, char (*o)[80], int max)
{
    int n = 0, d = 0, k = 0;
    for(char const *p = s; ; p++) {
        if(!*p || (*p == ',' && !d)) { if(n < max && k) { o[n][k] = 0; n++; } k = 0; if(!*p) break; continue; }
        d += (*p == '(') - (*p == ')');
        if(n < max && k < 79) o[n][k++] = *p;
    }
    return n;
}
/* field f's expression (0: empty); "V,U" or (3,-2): a list */
static cx fe(A, int f, bool *ok)
{
    if(!*ok || !a[f][0]) return 0;
    cx e;
    if(strchr(a[f], ',')) {
        char it[8][80], b[200];
        int n = split_top(a[f], it, 8), k = (int)strlen(a[f]);
        if(n == 1 && a[f][0] == '(' && a[f][k - 1] == ')') { memcpy(b, a[f] + 1, k - 2); b[k - 2] = 0; n = split_top(b, it, 8); }
        cx v[8];
        for(int i = 0; i < n; i++) { v[i] = parse(it[i], f, ok); if(!*ok) return 0; }
        e = c_list(v, n);
    }
    else e = parse(a[f], f, ok);
    if(!*ok) return 0;
    e = cas_subst(deg_trig(e), 23, c_sym(S_X));
    if(m_exp) e = cas_subst(e, SEL, c_sym(S_E));                /* E in a function of t or x is the number e */
    if(cas_error) { *ok = fail("Syntax ERROR", "Check each field", f); return 0; }
    return e;
}
static double sval(cx v);
/* nice(): a value with letters as one fraction, what every term has taken out and cancelled: u(5-4e)/3,
   (3k-1)/(4k). (cas_factor and cas_together are for one letter.) To be shown */
typedef struct { cx b[12]; int p[12], n; int64_t k; } mono_t;      /* k times each b^p */
typedef struct { cx n; mono_t d; bool bad; } frac_t;                /* n over d (d.k: 1) */
static void mono_times(mono_t *m, cx b, int p)
{
    for(int i = 0; i < m->n; i++) if(!c_cmp(m->b[i], b)) { m->p[i] += p; return; }
    if(m->n < 12) { m->b[m->n] = b; m->p[m->n++] = p; }
}
static void mono_of(cx t, mono_t *m)
{
    m->n = 0; m->k = 1;
    for(int i = 0; i < (c_type(t) == C_MUL ? c_n(t) : 1); i++) {
        cx q = c_type(t) == C_MUL ? c_arg(t, i) : t;
        int64_t e = 1, d;
        if(c_type(q) == C_NUM && c_rational(q, &e, &d) && d == 1) { m->k *= e; continue; }
        e = 1;
        if(c_type(q) == C_POW && c_integer(c_arg(q, 1), &e) && e > 0) q = c_arg(q, 0); else e = 1;
        mono_times(m, q, (int)e);
    }
}
static cx mono_val(mono_t const *m)
{
    cx r = c_int(1);
    for(int i = 0; i < m->n; i++) r = c_mul(r, c_powi(m->b[i], m->p[i]));
    return r;
}
/* the sum s's common part into c, what is left returned (0: decimals in it) */
static cx content(cx s, mono_t *c)
{
    int n = c_type(s) == C_ADD ? c_n(s) : 1;
    if(n > 40) return 0;
    for(int i = 0; i < n; i++) {
        mono_t m;
        cx t = n > 1 ? c_arg(s, i) : s;
        if(c_type(t) == C_FLT || (c_type(t) == C_MUL && c_type(c_arg(t, 0)) == C_FLT)) return 0;
        mono_of(t, &m);
        if(!i) { *c = m; continue; }
        c->k = gcd64(c->k, m.k);
        for(int j = 0; j < c->n; j++) {
            int p = 0;
            for(int q = 0; q < m.n; q++) if(!c_cmp(m.b[q], c->b[j])) p = m.p[q];
            if(p < c->p[j]) c->p[j] = p;
        }
    }
    if(n == 1) return c_int(1);
    if(c->k < 0) c->k = -c->k;
    cx d = c_mul(c_int(c->k), mono_val(c)), v[40];
    for(int i = 0; i < n; i++) v[i] = simp_div(c_arg(s, i), d);
    return c_sum(v, n);
}
/* times the numbers' common bottom, so that none has one; l: by what */
static cx no_fracs(cx n, int64_t *l)
{
    *l = 1;
    for(int i = 0; i < (c_type(n) == C_ADD ? c_n(n) : 1); i++) {
        cx q = c_type(n) == C_ADD ? c_arg(n, i) : n;
        int64_t p, r;
        if(c_type(q) == C_MUL) q = c_arg(q, 0);
        if(c_type(q) == C_NUM && c_rational(q, &p, &r) && *l < 1000000 && r < 1000000) *l = *l / gcd64(*l, r) * r;
    }
    return *l > 1 ? cas_expand(c_mul(c_int(*l), n)) : n;
}
/* n divided by the sum p exactly, in a letter whose highest power in p has a number: 0 when it does not go */
static cx divides(cx n, cx p)
{
    for(int s = 0; s < S_COUNT; s++) {
        cx a[13], b[5];
        if(c_free_of(p, s)) continue;
        int db = cas_poly(p, s, b, 4), da = db > 0 ? cas_poly(n, s, a, 12) : -1;
        if(cas_error) { cas_error = 0; continue; }
        if(db < 1 || da < db || c_type(b[db]) != C_NUM) continue;
        cx r = c_int(0);
        for(int i = da - db; i >= 0; i--) {
            cx q = cas_expand(c_div(a[i + db], b[db]));
            for(int j = 0; j <= db; j++) a[i + j] = cas_expand(c_sub(a[i + j], c_mul(q, b[j])));
            r = c_add(r, c_mul(q, c_powi(c_sym(s), i)));
        }
        bool zero = !cas_error;
        for(int j = 0; j < db; j++) zero = zero && c_is(a[j], 0);
        if(cas_error) cas_error = 0;
        if(zero) return cas_expand(r);
        return 0;
    }
    return 0;
}
static void frac_div(frac_t *f, cx b, int p)       /* f over (b)^p, b a sum or one thing, without fractions of its own */
{
    int64_t l;
    mono_t c;
    b = no_fracs(cas_expand(b), &l);
    cx s = content(b, &c);
    if(!s || cas_error || !c.k) { f->bad = true; return; }
    if(!c_is(s, 1) && sval(s) < 0) { s = cas_expand(c_neg(s)); c.k = -c.k; }
    f->n = c_mul(f->n, c_powi(c_rat(l, c.k), p));
    for(int i = 0; i < c.n; i++) mono_times(&f->d, c.b[i], c.p[i] * p);
    if(!c_is(s, 1)) mono_times(&f->d, s, p);
}
static frac_t frac_of(cx e)
{
    frac_t r = { e, { { 0 }, { 0 }, 0, 1 }, false };
    int64_t k;
    if(c_type(e) == C_POW && c_type(c_arg(e, 1)) == C_NUM && c_float(c_arg(e, 1)) < 0) {
        cx b = c_arg(e, 0);
        r.n = c_int(1);
        if(!c_integer(c_arg(e, 1), &k)) { mono_times(&r.d, c_pow(b, c_neg(c_arg(e, 1))), 1); return r; }
        frac_t q = frac_of(b);
        if(q.bad) return q;
        r.n = c_powi(mono_val(&q.d), (int)-k);
        frac_div(&r, q.n, (int)-k);
    }
    else if(c_type(e) == C_POW && c_integer(c_arg(e, 1), &k)) {
        r = frac_of(c_arg(e, 0));
        r.n = cas_expand(c_powi(r.n, (int)k));
        for(int i = 0; i < r.d.n; i++) r.d.p[i] *= (int)k;
    }
    else if(c_type(e) == C_MUL) {
        r.n = c_int(1);
        for(int i = 0; i < c_n(e) && !r.bad; i++) {
            frac_t q = frac_of(c_arg(e, i));
            r.n = cas_expand(c_mul(r.n, q.n));
            for(int j = 0; j < q.d.n; j++) mono_times(&r.d, q.d.b[j], q.d.p[j]);
            r.bad |= q.bad;
        }
    }
    else if(c_type(e) == C_ADD) {
        r.n = c_int(0);
        for(int i = 0; i < c_n(e) && !r.bad; i++) {
            frac_t q = frac_of(c_arg(e, i));
            mono_t m = r.d, up = r.d, uq = r.d;          /* the common bottom, and what each top is short of */
            for(int j = 0; j < q.d.n; j++) {
                int z = 0;
                while(z < m.n && c_cmp(m.b[z], q.d.b[j])) z++;
                if(z == m.n) { if(m.n == 12) { r.bad = true; return r; } m.b[z] = q.d.b[j]; m.p[z] = 0; m.n++; }
                if(q.d.p[j] > m.p[z]) m.p[z] = q.d.p[j];
            }
            up = uq = m;
            for(int j = 0; j < r.d.n; j++) up.p[j] -= r.d.p[j];
            for(int z = 0; z < m.n; z++) for(int j = 0; j < q.d.n; j++) if(!c_cmp(m.b[z], q.d.b[j])) uq.p[z] -= q.d.p[j];
            r.n = cas_expand(mul_add(r.n, mono_val(&up), c_mul(q.n, mono_val(&uq))));
            r.d = m;
            r.bad |= q.bad;
        }
    }
    if(cas_error) r.bad = true;
    return r;
}
static cx nice1(cx v)
{
    if(!v || cas_error || isfinite(fval(v)) || c_type(v) == C_LIST || c_type(v) == C_REL || !c_free_of(v, S_I) || !c_free_of(v, SJ)) return v;
    frac_t f = frac_of(v);
    int64_t l = 1;
    if(!f.bad) f.n = no_fracs(cas_expand(f.n), &l);
    if(f.bad || cas_error) { cas_error = 0; return v; }
    if(c_is(f.n, 0)) return f.n;
    for(int i = 0; i < f.d.n; i++) while(c_type(f.d.b[i]) == C_ADD && f.d.p[i] > 0) {
        cx q = divides(f.n, f.d.b[i]);
        if(!q) break;
        f.n = q; f.d.p[i]--;
    }
    mono_t c;
    cx s = content(f.n, &c), w[28];
    if(!s || cas_error) { cas_error = 0; return v; }
    for(int i = 0; i < f.d.n; i++) mono_times(&c, f.d.b[i], -f.d.p[i]);
    if(c_type(s) == C_ADD) {                /* all minus: the minus in front */
        bool neg = true;
        for(int i = 0; i < c_n(s); i++) { mono_t m; mono_of(c_arg(s, i), &m); neg = neg && m.k < 0; }
        if(neg) { s = cas_expand(c_neg(s)); c.k = -c.k; }
    }
    for(int i = -1; i < c.n && c.k < 0; i++) {     /* -v/(ek-1): v/(1-ek) */
        cx *q = i < 0 ? &s : &c.b[i];
        if(c_type(*q) != C_ADD || (i >= 0 && !(c.p[i] & 1))) continue;
        bool minus = false;
        for(int j = 0; j < c_n(*q); j++) { mono_t o; mono_of(c_arg(*q, j), &o); minus = minus || o.k < 0; }
        if(!minus) continue;
        *q = cas_expand(c_neg(*q)); c.k = -c.k;
    }
    int m = 0;
    cx k = c_rat(c.k, l);
    if(!c_is(k, 1)) w[m++] = k;
    for(int i = 0; i < c.n; i++) if(c.p[i] > 0) w[m++] = c_powi(c.b[i], c.p[i]);
    if(!c_is(s, 1)) w[m++] = s;
    for(int i = 0; i < c.n; i++) if(c.p[i] < 0) w[m++] = c_raw(C_POW, (cx[]){ c.b[i], c_int(c.p[i]) }, 2);
    cx r = !m ? c_int(1) : m == 1 ? w[0] : c_raw(C_MUL, w, m);
    if(cas_error) { cas_error = 0; return v; }
    return r;
}
static cx nice(cx v) KEPT(nice1(v))
/* simplified for the next step: a letter in a bottom keeps its bracket (multiplied out it never cancels) */
/* the square root of a value with letters, all of them lengths, masses, ... above 0: of n^2 it is n */
static cx rt1(cx v)
{
    if(!v || cas_error || isfinite(fval(v))) return c_sqrt(v);
    cx t = nice(v), r = c_int(1), in = c_int(1);
    for(int i = 0; i < (c_type(t) == C_MUL ? c_n(t) : 1); i++) {
        cx q = c_type(t) == C_MUL ? c_arg(t, i) : t;
        int64_t k;
        if(c_type(q) == C_POW && c_integer(c_arg(q, 1), &k) && !(k & 1)) r = c_mul(r, c_powi(c_arg(q, 0), (int)k / 2)); else in = c_mul(in, q);
    }
    return c_mul(r, c_sqrt(in));
}
static cx rt(cx v) KEPT(cas_simplify(rt1(v)))
/* the same everywhere in an answer, and e^(ln 5-t) as 5e^(-t) */
static cx tidy1(cx e)
{
    int t = c_type(e), n = c_n(e);
    if(t < C_FN || t > C_ADD || n > 24) return e;
    cx v[24];
    for(int i = 0; i < n; i++) v[i] = tidy1(c_arg(e, i));
    if(t == C_FN) return c_fn(c_kind(e), v[0]);
    if(t == C_ADD) return c_sum(v, n);
    if(t == C_MUL) return c_prod(v, n);
    if(c_cmp(v[1], c_rat(1, 2)) == 0) return rt1(v[0]);
    if(c_cmp(v[1], c_rat(-1, 2)) == 0) return rt1(c_div(c_int(1), v[0]));
    if(c_type(v[0]) == C_SYM && c_kind(v[0]) == S_E && c_type(v[1]) == C_ADD) {
        cx f = c_int(1), r = c_int(0);
        for(int i = 0; i < c_n(v[1]); i++) {
            cx q = c_arg(v[1], i), k = c_int(1), l = q;
            if(c_type(q) == C_MUL && c_n(q) == 2 && c_type(c_arg(q, 0)) == C_NUM) { k = c_arg(q, 0); l = c_arg(q, 1); }
            if(c_type(l) == C_FN && c_kind(l) == F_LN) f = c_mul(f, c_pow(c_arg(l, 0), k)); else r = c_add(r, q);
        }
        return c_mul(f, c_pow(v[0], r));
    }
    return c_pow(v[0], v[1]);
}
static cx tidy(cx e) KEPT(cas_simplify(tidy1(e)))
/* one fraction multiplied out top and bottom: (42+12k)/(20+9k), as "in the form (a+bk)/(c+dk)" wants it */
static cx flat1(cx v)
{
    cx t = nice(v), n = c_int(1), d = c_int(1);
    if(c_type(t) != C_MUL) return t;
    for(int i = 0; i < c_n(t); i++) {
        cx q = c_arg(t, i);
        int64_t k, p, r;
        if(c_type(q) == C_NUM && c_rational(q, &p, &r)) { n = c_mul(n, c_int(p)); d = c_mul(d, c_int(r)); }
        else if(c_type(q) == C_POW && c_integer(c_arg(q, 1), &k) && k < 0) d = c_mul(d, c_powi(c_arg(q, 0), (int)-k));
        else n = c_mul(n, q);
    }
    n = cas_expand(n); d = cas_expand(d);
    if(cas_error) { cas_error = 0; return t; }
    return c_is(d, 1) ? n : c_raw(C_MUL, (cx[]){ n, c_raw(C_POW, (cx[]){ d, c_int(-1) }, 2) }, 2);
}
static cx flat(cx v)
{
    cx n = nice(v);                         /* only a bracket has something to multiply out */
    for(int i = 0; n && c_type(n) == C_MUL && i < c_n(n); i++) { cx q = c_arg(n, i); if(c_type(q) == C_POW) q = c_arg(q, 0); if(c_type(q) == C_ADD) KEPT(flat1(v)); }
    return n;
}
static bool under(cx e)
{
    int64_t k;
    if(c_type(e) == C_POW && c_integer(c_arg(e, 1), &k) && k < 0 && c_type(c_arg(e, 0)) == C_ADD) return true;
    for(int i = 0; c_type(e) >= C_FN && i < c_n(e); i++) if(under(c_arg(e, i))) return true;
    return false;
}
static cx xp(cx e) { return under(e) ? nice(e) : sm_ex(e); }
/* factorised where the CAS can (a number, or when it can't: as it is) */
static cx ff(cx v)
{
    if(!v || cas_error || isfinite(fval(v))) return v;
    int s = -1, n = 0;
    for(int i = 0; i < S_COUNT; i++) if(i != S_PI && i != S_E && !c_free_of(v, i)) { s = i; n++; }
    cx g = n == 1 && s >= 0 ? cas_factor(v) : nice(v);
    if(!g || cas_error) { cas_error = 0; return v; }
    return g;
}
static bool isnumv(cx v) { return v && isfinite(fval(v)); }
/* a value as a Working line has it: whole, or a decimal of 5 figures; letters as they are */
static cx dn(cx v)
{
    if(!v) return c_int(0);
    double d = fval(v);
    if(!isfinite(d)) return nice(v);
    if(fabs(d - round(d)) < 1e-9 * (1 + fabs(d)) && fabs(d) < 1e15) return c_int((int64_t)llround(d));
    return c_flt(c_sf(d, 5));
}
/* fw with each value as dn() gives it */
static void fwd(char const *t, ...)
{
    int n = 0;
    cx r[10];
    va_list ap;
    va_start(ap, t);
    for(char const *p = t; *p; p++) if(*p == 6 && p[1] && p[1] - '0' >= n) n = p[1] - '0' + 1;
    for(int i = 0; i < n && i < 10; i++) r[i] = dn((cx)va_arg(ap, int));
    va_end(ap);
    if(cas_error) return;
    cas_work_reset();
    cas_work_text("", t, r, n);
    take();
}
/* the same with g as a number, unless other letters are left: then g stays */
static cx gd(cx v) { cx w = gf(v); return isnumv(w) || m_gt ? dn(w) : dn(v); }
static bool has_sum(cx v)
{
    if(c_type(v) == C_ADD) return true;
    for(int i = 0; c_type(v) >= C_FN && i < c_n(v); i++) if(has_sum(c_arg(v, i))) return true;
    return false;
}
/* g under a root: "in terms of g" helps nobody */
static bool g_root(cx v)
{
    int64_t k;
    if(c_type(v) == C_POW && !c_integer(c_arg(v, 1), &k)) return !c_free_of(v, SG);
    for(int i = 0; c_type(v) >= C_FN && i < c_n(v); i++) if(g_root(c_arg(v, i))) return true;
    return false;
}
static cx sq(cx v) { return c_raw(C_POW, (cx[]){ dn(v), c_int(2) }, 2); }      /* squared, as a Working line has it: (3u)^2 */
static bool has_fn(cx v)
{
    if(c_type(v) == C_FN || c_type(v) == C_FLT) return true;
    for(int i = 0; i < c_n(v) && c_type(v) >= C_FN; i++) if(has_fn(c_arg(v, i))) return true;
    return false;
}
/* 4gm/(root 2(1+root 3)): 1.0353gm. A number in front with a root in a sum is a decimal */
static cx coeff1(cx v)
{
    cx t = nice(v), k = c_int(1), r = c_int(1);
    bool ugly = false;
    if(c_type(t) != C_MUL) return v;
    for(int i = 0; i < c_n(t); i++) {
        cx q = c_arg(t, i);
        if(!isfinite(fval(q))) { r = c_mul(r, q); continue; }
        k = c_mul(k, q);
        if(c_type(q) == C_ADD || (c_type(q) == C_POW && c_type(c_arg(q, 0)) == C_ADD) || (c_type(q) == C_FN && c_kind(q) <= F_TAN)) ugly = true;
    }
    if(!ugly) return v;
    return c_mul(c_flt(c_sf(fval(k), 5)), r);
}
static cx coeff(cx v) KEPT(coeff1(v))
static void sv(char const *l, cx v) { S->value(l, nice(v)); }
/* an answer: a number with its unit (and in terms of g when that is exact), letters as they are */
static void av(char const *l, cx v, char const *unit)
{
    v = sm(v);
    if(!v || cas_error) return;
    double d = fval(gf(v));
    if(!isfinite(d)) { sv(plab(l), coeff(tidy(m_gt ? gf(v) : v))); return; }
    ans_num(l, d, unit);
    if(!c_free_of(v, SG) && !has_fn(v) && !g_root(v) && !has_sum(nice(v))) fa("", "= " R0 "   (in terms of g)", v);
}
/* the letters at sample values: which sign an expression has */
static double sval(cx v)
{
    double sv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) sv[i] = i < 26 ? 1.31 + 0.071 * i : NAN;
    sv[S_X] = 1.17; sv[S_THETA] = 0.52; sv[S_R] = 1.61; sv[S_PI] = M_PI; sv[S_E] = M_E; sv[SEL] = 0.6; sv[SG] = 9.8; sv[S_F0 + 14] = 2.2;     /* (a period T) */
    return cas_eval(v, sv);
}
/* the only letter in v (g not counted); -1: none or more */
static int only_letter(cx v)
{
    int r = -1;
    for(int s = 0; s < S_N; s++) {
        if(s == SG || s == S_PI || s == S_E || s == S_I || s == S_INF || c_free_of(v, s)) continue;
        if(r >= 0) return -1;
        r = s;
    }
    return r;
}
/* the equation e = 0 for s: its root that is positive at the letters' sample values, else its first; 0: none */
static cx root1(cx e, int s)
{
    cx r = lin1(cas_expand(e), s);
    if(r) return r;
    cx l = zeros_of(e, s);
    if(!l || cas_error) { cas_error = 0; return 0; }
    cas_work_reset();
    if(c_type(l) != C_LIST) return l;
    for(int i = 0; i < c_n(l); i++) if(sval(c_arg(l, i)) > 0) return tidy(c_arg(l, i));
    return c_n(l) ? sm(c_arg(l, 0)) : 0;
}
/* ne equations e = 0, linear in the ns symbols s[]: their values in o[]. false: not linear or not one solution */
static bool lsolve(cx const *e, int ne, int const *s, int ns, cx *o)
{
    cx M[8][7];
    if(ne > 8 || ns > 6) return false;
    for(int i = 0; i < ne; i++) {
        cx k = cas_expand(e[i]);
        for(int j = 0; j < ns; j++) {
            M[i][j] = sm(cas_diff(k, s[j]));
            if(cas_error) return false;
            for(int q = 0; q < ns; q++) if(!c_free_of(M[i][j], s[q])) return false;
        }
        for(int j = 0; j < ns; j++) k = cas_subst(k, s[j], c_int(0));
        M[i][ns] = sm_neg(k);
    }
    int row = 0;
    for(int j = 0; j < ns; j++) {
        int p = row;
        while(p < ne && (c_is(M[p][j], 0) || fabs(sval(M[p][j])) < 1e-12)) p++;
        if(p == ne) return false;
        for(int q = 0; q <= ns; q++) { cx t = M[p][q]; M[p][q] = M[row][q]; M[row][q] = t; }
        for(int i = 0; i < ne; i++) {
            if(i == row || c_is(M[i][j], 0)) continue;
            cx k = sm_div(M[i][j], M[row][j]);
            for(int q = j; q <= ns; q++) M[i][q] = xp((c_sub(M[i][q], c_mul(k, M[row][q]))));
        }
        row++;
        if(cas_error) return false;
    }
    for(int i = row; i < ne; i++) if(fabs(sval(M[i][ns])) > 1e-9) return false;
    for(int j = 0; j < ns; j++) o[j] = sm_div(M[j][ns], M[j][j]);
    return !cas_error;
}
/* an angle: 30, a letter, or tan(T)=5/12 as printed. s, c, t: its sin, cos, tan; txt: as the lines name it */
typedef struct { cx s, c, t, th; bool num; char txt[24]; } ang_t;
static void ang_set(ang_t *o, double deg)
{
    cx r = c_mul(c_flt(deg), c_div(Pi(), c_int(180)));
    if(fabs(deg - round(deg)) < 1e-12) r = c_mul(c_rat((int64_t)llround(deg), 180), Pi());
    o->s = sm(c_fn(F_SIN, r)); o->c = sm(c_fn(F_COS, r));
    o->t = c_is(o->c, 0) ? 0 : sm_div(o->s, o->c);
    o->num = true;
    o->th = c_flt(deg);
}
static bool ang_of(A, int f, char const *nm, ang_t *o, bool *ok)
{
    memset(o, 0, sizeof *o);
    if(!*ok || !a[f][0]) return false;
    char const *eq = strchr(a[f], '='), *s = eq ? eq + 1 : a[f];
    cx v = parse(s, f, ok);
    if(!*ok) return false;
    v = deg_trig(v);
    int k = eq ? !strncmp(a[f], "sin", 3) ? 1 : !strncmp(a[f], "cos", 3) ? 2 : !strncmp(a[f], "tan", 3) ? 3 : 0 : 0;
    if(!k && c_type(v) == C_FN && c_kind(v) >= F_ASIN && c_kind(v) <= F_ATAN) { k = c_kind(v) - F_ASIN + 1; v = c_arg(v, 0); }    /* sin^-1(3/5) */
    if(k) {
        cx one = c_int(1), sq = sm_mul(v, v);
        if(k == 1) { o->s = v; o->c = rt((sm_less(one, sq))); }
        else if(k == 2) { o->c = v; o->s = rt((sm_less(one, sq))); }
        else { cx h = rt((sm_add(one, sq))); o->s = sm_div(v, h); o->c = sm_div(one, h); }
        o->t = k == 3 ? v : c_is(o->c, 0) ? 0 : sm_div(o->s, o->c);
        o->num = isnumv(o->s);
        if(o->num) o->th = c_flt(atan2(fval(o->s), fval(o->c)) * 180 / M_PI);
        else if(cas_error || !isfinite(sval(o->s))) { *ok = fail("Math ERROR", "sin, cos: at most 1", f); return false; }
        if(o->num && !isfinite(fval(o->c))) { *ok = fail("Math ERROR", "sin, cos: at most 1", f); return false; }
        snprintf(o->txt, sizeof o->txt, "%s", nm);
        return !cas_error;
    }
    if(isnumv(v)) {
        ang_set(o, fval(v));
        char b[20];
        num(fval(v), 6, b, sizeof b);
        snprintf(o->txt, sizeof o->txt, "%s" DEG, b);
        return true;
    }
    o->th = v;
    cx co = sm_less(c_int(90), v);        /* 90-T: its sin is cos T */
    if(co && c_type(co) == C_SYM && c_type(v) == C_ADD) { o->s = c_fn(F_COS, co); o->c = c_fn(F_SIN, co); o->t = c_div(o->s, o->c); }
    else { o->s = c_fn(F_SIN, v); o->c = c_fn(F_COS, v); o->t = c_fn(F_TAN, v); }
    expr_t *e = m2_new(NULL, 0, false);
    o->txt[0] = 0;
    if(e) { bool low = cas_show_lower; cas_show_lower = true; cas_show(v, e); cas_show_lower = low; char b[60]; m2_to_linear(e, b, sizeof b); snprintf(o->txt, sizeof o->txt, c_type(v) == C_ADD ? "(%s)" : "%s", b); m2_free(e); }
    return !cas_error;
}
/* sin T/cos T as tan T is left alone: cos^2 = 1-sin^2 already is sm()'s */
static double dg(double r) { return r * 180 / M_PI; }

/* a vector typed in i and j (3i-2J), as (3,-2), or a number (along i): its two parts */
static bool vswap;                          /* v[0] is the j part (a line of centres along j) */
static int vdim = 2;                        /* 3: with a k part */
static bool vec2(A, int f, cx *o, bool *ok)
{
    o[0] = o[1] = 0;
    cx e = fe(a, f, ok);
    if(!e) return false;
    if(c_type(e) == C_LIST) {
        if(c_n(e) != vdim) { *ok = fail("Syntax ERROR", vdim == 3 ? "Type it as 3" IU "-2J+K or (3,-2,1)" : "Type it as 3" IU "-2J or (3,-2)", f); return false; }
        for(int i = 0; i < vdim; i++) o[i] = c_arg(e, i);
        return true;
    }
    e = cas_expand(cas_subst(e, 8, Ii()));
    if(vdim == 3) { o[2] = sm(cas_diff(e, 10)); e = cas_subst(e, 10, c_int(0)); }
    if(c_free_of(e, S_I) && c_free_of(e, SJ)) { o[0] = e; o[1] = c_int(0); return true; }
    o[0] = sm(cas_diff(e, S_I)); o[1] = sm(cas_diff(e, SJ));
    cx rest = sm_at(cas_subst(e, S_I, c_int(0)), SJ, c_int(0));
    if(cas_error || !c_is(rest, 0)) { *ok = fail("Syntax ERROR", "Type it as 3" IU "-2J or (3,-2)", f); return false; }
    return true;
}
static cx vcx(cx const *v) { return sm_add(c_mul(v[0], Ii()), c_mul(v[1], c_sym(SJ))); }
static cx vmagn(cx const *v)
{
    cx q = mul_add(v[0], v[0], c_mul(v[1], v[1]));
    if(vdim == 3) q = c_add(q, c_mul(v[2], v[2]));
    return rt(xp(q));
}
/* rows with vectors in them: V0, V1, V2 in the text are vs[0], ... written (4t-12)i+(3t^2-8)j; R0.. the values after */
#define V0 "\x07" "0"
#define V1 "\x07" "1"
#define V2 "\x07" "2"
static void vrow(char const *lab, char const *t, cx const *const *vs, ...)
{
    char o[240];
    cx r[10];
    int n = 0, k = 0;
    for(char const *p = t; *p; p++) if(*p == 6 && p[1] - '0' >= n) n = p[1] - '0' + 1;
    va_list ap;
    va_start(ap, vs);
    for(int i = 0; i < 10; i++) r[i] = i < n ? (cx)va_arg(ap, int) : c_int(0);
    va_end(ap);
    for(char const *p = t; *p && k < 200; p++) {
        if(*p != 7) { o[k++] = *p; continue; }
        cx const *v = vs[*++p - '0'];
        bool any = false;
        for(int j = 0; j < vdim; j++) {
            int i = vswap ? 1 - j : j;
            cx c = dn(v[i]);
            if(c_is(c, 0)) continue;
            bool sum = c_type(c) == C_ADD;
            cx k0 = c_type(c) == C_MUL ? c_arg(c, 0) : c;       /* (its sign in front, not its value: sin(2t) is both) */
            bool neg = !sum && isnumv(k0) && fval(k0) < 0;
            if(neg) c = dn(c_neg(c));
            if(neg) o[k++] = '-'; else if(any) o[k++] = '+';
            if(!c_is(c, 1) && n < 10) { k += snprintf(o + k, sizeof o - k, sum ? "(\x06%d)" : "\x06%d", n); r[n++] = c; }
            k += snprintf(o + k, sizeof o - k, j == 2 ? "k" : j ? "j" : IU);
            any = true;
        }
        if(!any) o[k++] = '0';
    }
    o[k] = 0;
    if(lab) fa(lab, o, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9]);
    else fw(o, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9]);
}
#define VS(...) (cx const *const[]){ __VA_ARGS__ }
static void av_vec(char const *l, cx const *v, char const *unit)
{
    char t[40];
    snprintf(t, sizeof t, V0 "%s%s", *unit ? " " : "", unit);
    vrow(plab(l), t, VS(v));
}
/* where lo <= q <= hi for the letter s > 0 (and s < top when there is one): said in one answer row and one line */
static bool range_row(cx q, int s, cx lo, cx hi, double top)
{
    double b[12];
    cx bx[12];
    int n = 0;
    for(int k = 0; k < 2; k++) {
        cx l = cas_solve(c_rel(R_EQ, q, k ? hi : lo), s);
        cas_work_reset();
        if(!l || cas_error) { cas_error = 0; continue; }
        for(int i = 0; i < (c_type(l) == C_LIST ? c_n(l) : 1) && n < 11; i++) {
            cx r = sm(c_type(l) == C_LIST ? c_arg(l, i) : l);
            double d = fval(r);
            if(!isfinite(d) || d <= 1e-12 || d >= top) continue;
            int j = n++;
            while(j && b[j - 1] > d) { b[j] = b[j - 1]; bx[j] = bx[j - 1]; j--; }
            b[j] = d; bx[j] = r;
        }
    }
    double L = fval(lo), H = fval(hi);
    bool any = false;
    for(int i = 0; i <= n; i++) {
        double x0 = i ? b[i - 1] : 0, x1 = i < n ? b[i] : isfinite(top) ? top : 2 * x0 + 1, v = ev_at(q, s, (x0 + x1) / 2, -1, 0);
        if(!isfinite(v) || v < L || v > H) continue;
        cx S_ = c_sym(s);
        char const *t = i && i < n ? R0 " " LE " " R1 " " LE " " R2 : i ? R1 " " GE " " R0 : i < n ? "0 < " R1 " " LE " " R2 : "any " R1 " > 0";
        fw(t, i ? bx[i - 1] : c_int(0), S_, i < n ? bx[i] : c_int(0));
        fa(plab(""), t, i ? bx[i - 1] : c_int(0), S_, i < n ? bx[i] : c_int(0));
        any = true;
    }
    return any;
}

//--- Dimensions -----------------------------------------------------------------------------

/* fields 1..13: what the formula's letters are, and each kind's M, L, T */
static struct { char const *nm; int8_t d[3]; } const dkind[] = {
    { "mass", { 1, 0, 0 } }, { "length", { 0, 1, 0 } }, { "time", { 0, 0, 1 } }, { "speed", { 0, 1, -1 } }, { "acceleration", { 0, 1, -2 } },
    { "force", { 1, 1, -2 } }, { "density", { 1, -3, 0 } }, { "pressure", { 1, -1, -2 } }, { "energy", { 1, 2, -2 } }, { "power", { 1, 2, -3 } },
    { "area", { 0, 2, 0 } }, { "angular speed", { 0, 0, -1 } }, { "stiffness", { 1, 0, -2 } }, { "mass per length", { 1, -1, 0 } }, { "number", { 0, 0, 0 } },
};
#define NDK ((int)(sizeof dkind / sizeof *dkind))
static cx dim_of[S_F0][3];                  /* each letter's (0: not said) */
/* M, L, T to these powers, as text */
static void dimtxt(cx const *d, char *o, int size)
{
    int n = 0;
    o[0] = 0;
    for(int k = 0; k < 3; k++) {
        int64_t p, q;
        if(!c_rational(d[k], &p, &q) || !p) continue;
        n += snprintf(o + n, size - n, "%c", "MLT"[k]);
        if(p == 1 && q == 1) continue;
        n += q == 1 ? snprintf(o + n, size - n, SUP("%d"), (int)p) : snprintf(o + n, size - n, SUP("%d/%d"), (int)p, (int)q);
    }
    if(!n) snprintf(o, size, "1 (no dimensions)");
}
/* e's dimensions, the powers as expressions (an unknown letter's are the slots S_F0+3j+k). false: can't */
static bool dims(cx e, cx *d)
{
    switch(c_type(e)) {
    case C_SYM: {
        int s = c_kind(e);
        for(int k = 0; k < 3; k++) d[k] = s < S_F0 && dim_of[s][k] ? dim_of[s][k] : c_int(0);
        return true; }
    case C_POW: {
        cx b[3];
        if(!dims(c_arg(e, 0), b)) return false;
        for(int k = 0; k < 3; k++) d[k] = xp((c_mul(b[k], c_arg(e, 1))));
        return true; }
    case C_MUL:
        d[0] = d[1] = d[2] = c_int(0);
        for(int i = 0; i < c_n(e); i++) {
            cx b[3];
            if(!dims(c_arg(e, i), b)) return false;
            for(int k = 0; k < 3; k++) d[k] = xp((c_add(d[k], b[k])));
        }
        return true;
    case C_ADD: return dims(c_arg(e, 0), d);
    default: d[0] = d[1] = d[2] = c_int(0); return true;
    }
}
static bool slot_in(cx const *d) { for(int k = 0; k < 3; k++) for(int s = S_F0; s < S_COUNT; s++) if(!c_free_of(d[k], s)) return true; return false; }
static void pow_letters(cx e, bool in, bool *pw)
{
    if(c_type(e) == C_SYM) { if(in) pw[c_kind(e)] = true; return; }
    if(c_type(e) < C_FN) return;
    for(int i = 0; i < c_n(e); i++) pow_letters(c_arg(e, i), in || (c_type(e) == C_POW && i == 1 && !(c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == S_E)), pw);
}
static bool t_mdim(A)
{
    bool ok = true;
    char t[160], u[64];
    memset(dim_of, 0, sizeof dim_of);
    bool said[S_F0] = { 0 }, pw[S_COUNT] = { 0 };
    head("Dimensions");
    int nsaid = 0;
    for(int k = 0; k < NDK; k++) {
        cx e = fe(a, k + 1, &ok);
        if(!ok) return false;
        cx d[3] = { c_int(dkind[k].d[0]), c_int(dkind[k].d[1]), c_int(dkind[k].d[2]) };
        dimtxt(d, u, sizeof u);
        for(int i = 0; e && i < (c_type(e) == C_LIST ? c_n(e) : 1); i++) {
            cx s = c_type(e) == C_LIST ? c_arg(e, i) : e;
            if(c_type(s) == C_REL && c_type(c_arg(s, 0)) == C_SYM && c_kind(c_arg(s, 0)) < S_F0) {     /* I=ML^2: any letter's own dimensions */
                static uint8_t const mlt[3] = { 12, 11, 19 };
                cx r = c_arg(s, 1), v[3];
                int l = c_kind(c_arg(s, 0));
                for(int j = 0; j < 3; j++) { v[j] = sm_div(c_mul(c_sym(mlt[j]), cas_diff(r, mlt[j])), r); if(cas_error || !isnumv(v[j])) return fail("Syntax ERROR", "Type it as I=ML" SQ, k + 1); }
                for(int j = 0; j < 3; j++) dim_of[l][j] = v[j];
                said[l] = true; nsaid++;
                char w[64];
                dimtxt(v, w, sizeof w);
                snprintf(t, sizeof t, "[" R0 "] = %s", w);
                fw(t, c_arg(s, 0));
                continue;
            }
            if(c_type(s) != C_SYM || c_kind(s) >= S_F0) return fail("Syntax ERROR", "Letters only, commas between", k + 1);
            int q = c_kind(s);
            said[q] = true; nsaid++;
            for(int j = 0; j < 3; j++) dim_of[q][j] = d[j];
            snprintf(t, sizeof t, "[" R0 "] = %s   (%s)", u, TR(dkind[k].nm));
            fw(t, s);
            if(!a[0][0]) { snprintf(t, sizeof t, "[" R0 "] = %s", u); fa(plab(""), t, s); }
        }
    }
    if(!a[0][0]) {
        if(nsaid) return true;
        for(int k = 0; k < NDK - 1; k++) {      /* nothing typed: the list to learn */
            cx d[3] = { c_int(dkind[k].d[0]), c_int(dkind[k].d[1]), c_int(dkind[k].d[2]) };
            dimtxt(d, u, sizeof u);
            snprintf(t, sizeof t, "[%s] = %s", dkind[k].nm, u);
            fw(t);
            fa(plab(""), t);
        }
        return true;
    }
    cx F = fe(a, 0, &ok);
    if(!ok) return false;
    if(c_type(F) != C_REL) return fail("Syntax ERROR", "Formula: with its = sign", 0);
    pow_letters(F, false, pw);
    /* the terms on both sides */
    cx T[16];
    int nt = 0, un[4], nu = 0, ps[6], np = 0;
    for(int k = 0; k < 2; k++) {
        cx e = c_arg(F, k);
        for(int i = 0; i < (c_type(e) == C_ADD ? c_n(e) : 1) && nt < 16; i++) T[nt++] = c_type(e) == C_ADD ? c_arg(e, i) : e;
    }
    for(int s = 0; s < S_F0; s++) {
        if(s == S_PI || s == S_E || s == S_THETA || c_free_of(F, s) || said[s]) continue;
        if(pw[s]) { if(np < 6) ps[np++] = s; continue; }
        if(nu == 4) return fail("Missing Value", "Say what more of the letters are", 1);
        for(int k = 0; k < 3; k++) dim_of[s][k] = c_sym(S_F0 + 3 * nu + k);
        un[nu++] = s;
    }
    next_part();
    /* a letter nobody said: from two terms without unknown powers, in which it is the only one */
    for(int pass = 0; pass < nu; pass++) for(int j = 0; j < nu; j++) {
        int s = un[j];
        if(said[s]) continue;
        bool done = false;
        for(int i = 0; i < nt && !done; i++) for(int m = 0; m < nt && !done; m++) {
            if(m == i || c_free_of(T[i], s) || !c_free_of(T[m], s)) continue;
            bool p = false;
            for(int q = 0; q < np; q++) if(!c_free_of(T[i], ps[q]) || !c_free_of(T[m], ps[q])) p = true;
            cx di[3], dm[3], v[3], e[3];
            if(p || !dims(T[i], di) || !dims(T[m], dm)) continue;
            int sl[3] = { S_F0 + 3 * j, S_F0 + 3 * j + 1, S_F0 + 3 * j + 2 };
            for(int k = 0; k < 3; k++) e[k] = c_sub(di[k], dm[k]);
            if(slot_in(dm) || !lsolve(e, 3, sl, 3, v) || slot_in(v)) { cas_error = 0; continue; }
            char nm[8], r[64];
            fm_sym_name(s, nm);
            headf("Dimensions of %s", nm);
            fl("Terms that are equal or added have the same dimensions:");
            fw("[" R0 "] = [" R1 "]", T[i], T[m]);
            for(int k = 0; k < 3; k++) dim_of[s][k] = c_int(0);
            dims(T[i], di);
            dimtxt(di, u, sizeof u); dimtxt(dm, r, sizeof r);
            int64_t pp, qq;                 /* (the letter's own power there) */
            cx po = c_int(1);
            for(int q = 0; q < c_n(T[i]) && c_type(T[i]) == C_MUL; q++) { cx y = c_arg(T[i], q); if(c_type(y) == C_POW && c_type(c_arg(y, 0)) == C_SYM && c_kind(c_arg(y, 0)) == s) po = c_arg(y, 1); }
            char pt[32] = "";
            if(c_rational(po, &pp, &qq) && !(pp == 1 && qq == 1)) { if(qq == 1) snprintf(pt, sizeof pt, SUP("%d"), (int)pp); else snprintf(pt, sizeof pt, SUP("%d/%d"), (int)pp, (int)qq); }
            if(!strncmp(u, "1 ", 2)) snprintf(t, sizeof t, "[%s]%s = %s", nm, pt, r);
            else snprintf(t, sizeof t, "[%s]%s " TMS " %s = %s", nm, pt, u, r);
            fw(t);
            for(int k = 0; k < 3; k++) dim_of[s][k] = v[k];
            dimtxt(v, u, sizeof u);
            snprintf(t, sizeof t, "[%s] = %s", nm, u);
            fw(t);
            fa(plab(""), t);
            said[s] = done = true;
            next_part();
        }
    }
    if(np) {
        for(int j = 0; j < nu; j++) if(!said[un[j]]) {
            static char ms[72];
            char nm[8];
            fm_sym_name(un[j], nm);
            snprintf(ms, sizeof ms, "Say what %s is. Its dimensions\nfound before: at Mass\xb9length", nm);
            return fail("Missing Value", ms, 14);
        }
        cx e[48], v[6], d0[3], dp[3];
        int ne = 0, tp = -1, tk = -1;
        for(int i = 0; i < nt; i++) {
            bool p = false;
            for(int q = 0; q < np; q++) if(!c_free_of(T[i], ps[q])) p = true;
            if(p && tp < 0) tp = i;
            if(!p && tk < 0) tk = i;
        }
        bool allp = tk < 0;                 /* unknown powers on both sides: M^A V^B = P^C */
        if(allp && nt > 1) { tk = 0; tp = 1; }
        if(tk < 0 || !dims(T[tk], d0) || !dims(T[tp], dp)) return fail("Math ERROR", "Formula: type both sides", 0);
        head("Powers: match M, L and T");
        fw("[" R0 "] = [" R1 "]", T[tk], T[tp]);
        dimtxt(d0, u, sizeof u);
        int n = snprintf(t, sizeof t, "%s = ", u);
        cx rf[8];
        int nr = 0;
        for(int i = 0; i < (c_type(T[tp]) == C_MUL ? c_n(T[tp]) : 1); i++) {
            cx y = c_type(T[tp]) == C_MUL ? c_arg(T[tp], i) : T[tp], b = c_type(y) == C_POW ? c_arg(y, 0) : y, db[3];
            if(c_type(b) != C_SYM || c_kind(b) >= S_F0) continue;
            dims(b, db);
            dimtxt(db, u, sizeof u);
            if(u[0] == '1') continue;
            if(c_type(y) == C_POW && nr < 8) { rf[nr] = c_arg(y, 1); n += snprintf(t + n, sizeof t - n, "(%s)\x04\x06%d\x03", u, nr); nr++; }
            else n += snprintf(t + n, sizeof t - n, "(%s)", u);
        }
        while(nr < 8) rf[nr++] = c_int(0);
        if(!allp) fw(t, rf[0], rf[1], rf[2], rf[3], rf[4], rf[5], rf[6], rf[7]);
        for(int i = tp; i < nt; i++) {
            if(!dims(T[i], dp)) continue;
            for(int k = 0; k < 3; k++) {
                cx q = sm_less(dp[k], d0[k]);
                if(c_is(q, 0) || ne > 7) continue;
                e[ne++] = q;
                if(i == tp) { snprintf(t, sizeof t, "%c:  " R0 " = " R1, "MLT"[k]); fw(t, d0[k], dp[k]); }
            }
        }
        if(!lsolve(e, ne, ps, np, v)) return fail("Math ERROR", "Those powers can't be found:\ncheck what each letter is", 1);
        for(int q = 0; q < np; q++) {
            fw(R0 " = " R1, c_sym(ps[q]), v[q]);
            char nm[8], l[12];
            fm_sym_name(ps[q], nm);
            snprintf(l, sizeof l, "%s=", nm);
            sv(plab(l), v[q]);
        }
        if(!allp) {                         /* the formula with its powers: which letters it goes up or down with */
            cx y = T[tp];
            for(int q = 0; q < np; q++) y = cas_subst(y, ps[q], v[q]);
            if(!cas_error) fw(R0 " = " R1, T[tk], y);
            cas_error = 0;
        }
        return true;
    }
    if(!nu) {
        head("Is the formula consistent?");
        bool same = true;
        cx d0[3], d[3];
        dims(T[0], d0);
        for(int i = 0; i < nt; i++) {
            dims(T[i], d);
            dimtxt(d, u, sizeof u);
            snprintf(t, sizeof t, "[" R0 "] = %s", u);
            fw(t, T[i]);
            for(int k = 0; k < 3; k++) if(c_cmp(d[k], d0[k])) same = false;
        }
        fl(same ? "Every term has the same dimensions, so the formula is dimensionally consistent." : "The dimensions are not the same, so the formula is not dimensionally consistent.");
        answer_p(same ? "Dimensionally consistent" : "Not dimensionally consistent");
    }
    else for(int j = 0; j < nu; j++) if(!said[un[j]]) return fail("Missing Value", "Say what more of the letters are", 1);
    return !cas_error;
}

//--- Collisions ------------------------------------------------------------------------------

/* two bodies along one line: m, u before, v after (0: not known), e */
typedef struct { cx m[2], u[2], v[2], e; } col_t;
static char const *const cn[7] = { "mA", "mB", "uA", "uB", "vA", "vB", "e" };
static cx *col_f(col_t *c, int k) { return k < 2 ? &c->m[k] : k < 4 ? &c->u[k - 2] : k < 6 ? &c->v[k - 4] : &c->e; }
static void slots(char const *const *nm, int n) { for(int i = 0; i < 15; i++) cas_slot_name[i] = i < n ? nm[i] : "?"; }
static cx cv(col_t *c, int k) { cx v = *col_f(c, k); return v ? dn(v) : c_sym(S_F0 + k); }
static void col_lines(col_t *c, bool mom, bool nel)
{
    if(mom) {
        fl("Momentum is conserved: mA uA+mB uB = mA vA+mB vB");
        fw(R0 TMS R1 "+" R2 TMS R3 " = " R0 TMS R4 "+" R2 TMS R5, cv(c, 0), cv(c, 2), cv(c, 1), cv(c, 3), cv(c, 4), cv(c, 5));
    }
    if(nel) {
        fl("Restitution: vB-vA = e(uA-uB)");
        fw(R0 "-" R1 " = " R2 "(" R3 "-" R4 ")", cv(c, 5), cv(c, 4), cv(c, 6), cv(c, 2), cv(c, 3));
    }
}
/* the unknown ones (two at most) from momentum and restitution, with their lines */
static bool col_solve(col_t *c)
{
    slots(cn, 7);
    int un[7], n = 0;
    cx q[7];
    for(int k = 0; k < 7; k++) { cx v = *col_f(c, k); q[k] = v ? v : c_sym(S_F0 + k); if(!v) un[n++] = k; }
    if(n > 2) return fail("Missing Value", "Leave empty only two of the\nspeeds, masses and e", un[0]);
    cx E[2] = { c_sub(mul_add(q[0], q[2], c_mul(q[1], q[3])), mul_add(q[0], q[4], c_mul(q[1], q[5]))),
                c_sub(c_sub(q[5], q[4]), c_mul(q[6], c_sub(q[2], q[3]))) };
    if(!n) return true;
    bool in[2][2];
    for(int i = 0; i < 2; i++) for(int j = 0; j < n; j++) in[i][j] = !c_free_of(E[i], S_F0 + un[j]);
    int first = n == 1 ? (in[0][0] ? 0 : 1) : in[0][0] != in[0][1] ? 0 : in[1][0] != in[1][1] ? 1 : -1;
    if(first < 0) {
        int s[2] = { S_F0 + un[0], S_F0 + un[1] };
        cx o[2];
        col_lines(c, true, true);
        if(!lsolve(E, 2, s, 2, o)) return fail("Math ERROR", "Not enough to find both", un[0]);
        fl("Solve the two equations together:");
        for(int j = 0; j < 2; j++) { *col_f(c, un[j]) = o[j]; fw(R0 " = " R1, c_sym(s[j]), dn(o[j])); }
        return true;
    }
    for(int k = 0; k < n; k++) {
        int i = k ? 1 - first : first, j = in[i][0] && !*col_f(c, un[0]) ? 0 : 1;
        cx e = cas_subst(E[i], S_F0 + un[1 - j < n ? 1 - j : j], n > 1 && *col_f(c, un[1 - j]) ? *col_f(c, un[1 - j]) : c_sym(S_F0 + un[1 - j < n ? 1 - j : j]));
        col_lines(c, i == 0, i == 1);
        cx r = root1(e, S_F0 + un[j]);
        if(!r) return fail("Math ERROR", "No answer: check the values", un[j]);
        *col_f(c, un[j]) = r;
        fw(R0 " = " R1, c_sym(S_F0 + un[j]), dn(r));
    }
    return true;
}
static cx kin(cx m, cx v) { return c_mul(c_rat(1, 2), c_mul(m, c_mul(v, v))); }
/* e from the kinetic energy lost: e^2, its range as one, and (one letter left in it) what that letter can be */
static bool col_loss(col_t *c, cx loss, bool along)
{
    cx w = c_sub(c->u[0], c->u[1]), M = c_add(c->m[0], c->m[1]), E = c_sym(SEL);
    col_t k = *c;
    k.v[0] = k.v[1] = 0; k.e = E;
    if(!col_solve(&k)) return false;
    fl(along ? "Kinetic energy along the line of centres (the rest does not change):" : "Kinetic energy lost = before - after:");
    fw("before: " HALF TMS R0 TMS R1 "+" HALF TMS R2 TMS R3, dn(c->m[0]), sq(c->u[0]), dn(c->m[1]), sq(c->u[1]));
    fw("after: " HALF TMS R0 TMS R1 "+" HALF TMS R2 TMS R3, dn(c->m[0]), sq(k.v[0]), dn(c->m[1]), sq(k.v[1]));
    cx ls = ff(sm_div(mul_mul(c->m[0], c->m[1], c_mul(c_sub(c_int(1), c_mul(E, E)), c_mul(w, w))), c_times(2, M)));
    fw("before - after = " R0 " = " R1, ls, dn(loss));
    cx e2 = nice(c_sub(c_int(1), c_div(c_times(2, c_mul(loss, M)), mul_mul(c->m[0], c->m[1], c_mul(w, w)))));
    if(!e2 || cas_error) return fail("Math ERROR", "Check the kinetic energy lost", -1);
    fw("e" SQ " = " R0, nice(e2));
    int s = only_letter(e2);
    if(isnumv(e2)) {
        double d = fval(e2);
        if(d < -1e-9 || d > 1 + 1e-9) return fail("Math ERROR", "That much energy can't be lost\nhere (e is from 0 to 1)", -1);
        c->e = rt((e2));
        fwd("e = " R0, c->e);
        av("e=", c->e, "");
        *c = (col_t){ { c->m[0], c->m[1] }, { c->u[0], c->u[1] }, { k.v[0], k.v[1] }, c->e };
        for(int i = 0; i < 2; i++) c->v[i] = sm_at(c->v[i], SEL, c->e);
        return true;
    }
    sv(plab("e\xe5\xc2="), nice(e2));
    c->v[0] = k.v[0]; c->v[1] = k.v[1]; c->e = E;
    if(s >= 0) { part_head("Range: e is from 0 to 1"); fw("0 " LE " " R0 " " LE " 1", e2); range_row(e2, s, c_int(0), c_int(1), INFINITY); }
    return true;
}
/* what follows from the speeds: impulse, energy lost, which way A goes, joined together */
static void col_after(col_t *c, bool answers)
{
    if(answers) { av("vA=", c->v[0], "m/s"); av("vB=", c->v[1], "m/s"); }
    if(isnumv(c->v[0]) && fval(c->v[0]) < -1e-12) fl("vA is negative: A goes back the way it came");
    part_head("Impulse = change in momentum");
    cx I = sm_mul(c->m[1], c_sub(c->v[1], c->u[1]));
    fwd("On B: " R0 TMS R1 "-" R0 TMS R2 " = " R3, c->m[1], c->v[1], c->u[1], I);
    fl("On A: the same size, the other way");
    av("Impulse=", ff(I), "N s");
    part_head("Kinetic energy lost");
    cx b = c_add(kin(c->m[0], c->u[0]), kin(c->m[1], c->u[1])), f = c_add(kin(c->m[0], c->v[0]), kin(c->m[1], c->v[1])), L = xp((c_sub(b, f)));
    fw("before: " HALF TMS R0 TMS R1 "+" HALF TMS R2 TMS R3 " = " R4, dn(c->m[0]), sq(c->u[0]), dn(c->m[1]), sq(c->u[1]), dn(sm(b)));
    fw("after: " HALF TMS R0 TMS R1 "+" HALF TMS R2 TMS R3 " = " R4, dn(c->m[0]), sq(c->v[0]), dn(c->m[1]), sq(c->v[1]), dn(sm(f)));
    fwd("lost = " R0, L);
    av("Energy lost=", ff(L), "J");
}
static bool t_mcol(A)
{
    bool ok = true;
    col_t c;
    for(int k = 0; k < 7; k++) *col_f(&c, k) = fe(a, k, &ok);
    cx loss = fe(a, 7, &ok), I = fe(a, 8, &ok);
    if(!ok) return false;
    for(int k = 0; k < 2; k++) if(c.m[k] && isnumv(c.m[k]) && fval(c.m[k]) <= 0) return fail("Math ERROR", "A mass is more than 0", k);
    if(c.e && isnumv(c.e) && (fval(c.e) < 0 || fval(c.e) > 1)) return fail("Math ERROR", "e is from 0 to 1", 6);
    if(!c.m[0] && !c.m[1]) {                /* no masses: restitution alone finds one speed, or e */
        int k1 = -1, n = 0;
        for(int k = 0; k < 7; k++) if(k > 1 && !*col_f(&c, k)) { k1 = k; n++; }
        if(n != 1) return fail("Missing Value", n ? "Fill in the masses" : "Leave empty what to find", 0);
        slots(cn, 7);
        *col_f(&c, k1) = c_sym(S_F0 + k1);
        cx E = c_sub(c_sub(c.v[1], c.v[0]), c_mul(c.e, c_sub(c.u[0], c.u[1])));
        *col_f(&c, k1) = 0;
        head("Restitution");
        col_lines(&c, false, true);
        cx r = root1(E, S_F0 + k1);
        if(!r) return fail("Math ERROR", "No answer: check the values", k1);
        fw(R0 " = " R1, c_sym(S_F0 + k1), dn(r));
        char l[8];
        snprintf(l, sizeof l, "%s=", cn[k1]);
        av(l, r, k1 < 6 ? "m/s" : "");
        *col_f(&c, k1) = r;
        if(c_is(c.e, 1)) { part_head("Kinetic energy lost"); fl("Perfectly elastic (e=1): no kinetic energy is lost"); av("Energy lost=", c_int(0), "J"); }
        return !cas_error;
    }
    int un = 0;
    for(int k = 0; k < 7; k++) un += !*col_f(&c, k);
    if(loss && un > 2) {
        head("e from the energy lost");
        if(!c.u[0] || !c.u[1] || !c.m[0] || !c.m[1]) return fail("Missing Value", "Fill in the masses and the\nspeeds before", 0);
        if(!col_loss(&c, loss, false)) return false;
        if(!isnumv(c.e) && c_type(c.e) == C_SYM) return true;
        part_head("Speeds after");
        col_after(&c, true);
        return true;
    }
    if(I && c.m[1] && c.m[0]) {              /* the impulse on B is +I, on A -I */
        head("Impulse = change in momentum");
        for(int k = 0; k < 2; k++) if(!c.v[k] && c.u[k]) {
            c.v[k] = sm_add(c.u[k], c_div(k ? I : c_neg(I), c.m[k]));
            fwd(k ? "B: " R0 " = " R1 "(vB-" R2 "), vB = " R3 : "A: -" R0 " = " R1 "(vA-" R2 "), vA = " R3, I, c.m[k], c.u[k], c.v[k]);
        }
        else if(!c.u[k] && c.v[k]) {
            c.u[k] = sm_less(c.v[k], c_div(k ? I : c_neg(I), c.m[k]));
            fwd(k ? "B: " R0 " = " R1 "(" R2 "-uB), uB = " R3 : "A: -" R0 " = " R1 "(" R2 "-uA), uA = " R3, I, c.m[k], c.v[k], c.u[k]);
        }
        next_part();
        un = 0;
        for(int k = 0; k < 7; k++) un += !*col_f(&c, k);
    }
    if(un > 2 && !c.e) { c.e = c_sym(SEL); un--; }
    col_t c0 = c;
    bool two = c0.v[0] && !c0.v[1] && !c0.e && isnumv(c0.v[0]) && fval(c0.v[0]) != 0;     /* a speed: it may go either way */
    int shown = 0;
    for(int way = 0; way < (two ? 2 : 1); way++) {
        c = c0;
        if(way) c.v[0] = c_neg(c.v[0]);
        head(!two ? "Speeds after the collision" : way ? "If A comes back the other way" : "If A goes on the same way");
        if(!col_solve(&c)) return false;
        if(isnumv(c.e) && (fval(c.e) < -1e-9 || fval(c.e) > 1 + 1e-9)) {
            fl("e must be from 0 to 1, so this can't happen");
            if(two && (way == 0 || shown)) { if(way == 0) next_part(); continue; }
            return fail("Math ERROR", "e would not be from 0 to 1:\ncheck the speeds and their signs", 4);
        }
        shown++;
        for(int k = 0; k < 7; k++) if(k != 4 && k != 5 && !*col_f(&c0, k)) { char l[8]; snprintf(l, sizeof l, "%s=", cn[k]); av(l, *col_f(&c, k), k < 2 ? "kg" : k < 6 ? "m/s" : ""); }
        if(two) { av("vB=", c.v[1], "m/s"); if(way == 0) next_part(); continue; }
        col_after(&c, true);
    }
    if(two) return true;
    /* e a letter: when A turns back; e = 0: they join */
    if(!c_free_of(c.v[0], SEL)) {
        cx r = root1(c.v[0], SEL);
        double d = r ? fval(r) : NAN;
        cx v0 = sm_at(c.v[0], SEL, c_int(0)), v1 = sm_at(c.v[0], SEL, c_int(1));
        double u0 = sval(c.u[0]);
        if(isfinite(d) && d > 0 && d < 1 && sval(v0) * u0 > 0 && sval(v1) * u0 < 0) {
            part_head("A goes back when vA is negative");
            fw(R0 " < 0", c.v[0]);
            fw("e > " R0 ", and e " LE " 1", r);
            fa(plab(""), "A goes back when " R0 " < e " LE " 1", r);
        }
        part_head("If they join together (e=0)");
        cx j = sm_div(mul_add(c.m[0], c.u[0], c_mul(c.m[1], c.u[1])), c_add(c.m[0], c.m[1]));
        fwd(R0 TMS R1 "+" R2 TMS R3 " = (" R0 "+" R2 ")v", c.m[0], c.u[0], c.m[1], c.u[1]);
        fwd("v = " R0, j);
        av("Joined: v=", j, "m/s");
    }
    return !cas_error;
}

/* "speed, angle" as parts along and across the line of centres */
static bool vec_pol(A, int f, bool pol, cx *o, bool *ok)
{
    if(!vec2(a, f, o, ok)) return false;
    if(!pol) return true;
    cx sp = o[0], th = o[1];
    double d = fval(th);
    ang_t g;
    if(isfinite(d)) ang_set(&g, d); else { g.c = c_fn(F_COS, th); g.s = c_fn(F_SIN, th); }
    o[0] = sm_mul(sp, g.c); o[1] = sm_mul(sp, g.s);
    return true;
}
static void ang_ans(char const *l, char const *w, cx const *v)
{
    if(c_is(v[0], 0) && c_is(v[1], 0)) return;
    if(isnumv(v[0]) && isnumv(v[1])) {
        double d = dg(atan2(fabs(fval(v[1])), fabs(fval(v[0]))));
        if(c_is(v[1], 0)) return;
        char t[90];
        snprintf(t, sizeof t, "%s: tan = " R0 "\xb9" R1 ", angle with %s = " R2 DEG, w, vswap ? "j" : IU);
        fwd(t, c_flt(fabs(fval(v[1]))), c_flt(fabs(fval(v[0]))), c_flt(d));
        ans_num(l, d, DEG);
    }
    else if(!c_is(v[1], 0) && !c_is(v[0], 0)) {
        cx t = sm_div(v[1], v[0]);
        char b[60];
        snprintf(b, sizeof b, "%s: tan(angle with %s) = " R0, w, vswap ? "j" : IU);
        fw(b, t);
        snprintf(b, sizeof b, "%s: tan of its angle=", w);
        sv(plab(b), t);
    }
}
/* they stick together: one velocity after, the impulse on each */
static bool mobl_join(cx const *m, cx (*u)[2], bool const *hu)
{
    if(!m[0] || !m[1]) return fail("Missing Value", "Fill in the masses", m[0] ? 1 : 0);
    if(!hu[0] && !hu[1]) return fail("Missing Value", "Fill in the velocities before", 3);
    for(int k = 0; k < 2; k++) if(!hu[k]) u[k][0] = u[k][1] = c_int(0);
    cx M = sm(c_add(m[0], m[1])), p[2], v[2], I[2], J[2];
    for(int k = 0; k < 2; k++) {
        p[k] = sm(c_add(c_mul(m[0], u[0][k]), c_mul(m[1], u[1][k])));
        v[k] = sm(c_div(p[k], M));
        I[k] = sm(c_mul(m[0], c_sub(v[k], u[0][k]))); J[k] = sm(c_neg(I[k]));
    }
    head("They move on together: momentum");
    vrow(NULL, R0 "(" V0 ")+" R1 "(" V1 ") = " R2 "v", VS(u[0], u[1]), dn(m[0]), dn(m[1]), dn(M));
    vrow(NULL, "v = (" V0 ")\xb9" R0 " = " V1, VS(p, v), dn(M));
    av_vec("v=", v, "m/s"); av("Speed=", vmagn(v), "m/s");
    next_part();
    head("Impulse on A = mv-mu");
    vrow(NULL, "I = " R0 "(" V0 ")-" R0 "(" V1 ") = " V2, VS(v, u[0], I), dn(m[0]));
    av_vec("I on A=", I, "N s");
    fw("Size = " RT("(" R0 ")" SQ "+(" R1 ")" SQ) " = " R2, dn(I[0]), dn(I[1]), dn(vmagn(I)));
    av("Size of I=", vmagn(I), "N s");
    double x = fval(gf(I[0])), y = fval(gf(I[1]));
    if(isfinite(x) && isfinite(y) && fabs(x) > 1e-12 && fabs(y) > 1e-12) {
        double d = dg(atan(fabs(y / x)));
        fw("Angle with the " IU " direction: tan" SUP("-1") "(" FRA(R0, R1) ") = " R2 DEG, dn(c_flt(fabs(y))), dn(c_flt(fabs(x))), dn(c_flt(d)));
        ans_num("Angle with " IU "=", d, DEG);
    }
    next_part();
    head("Impulse on B");
    fl("Equal and opposite, by Newton's third law");
    av_vec("I on B=", J, "N s");
    next_part();
    head("Kinetic energy lost");
    cx a_ = sm(kin(m[0], vmagn(u[0]))), b_ = sm(kin(m[1], vmagn(u[1]))), c_ = sm(kin(M, vmagn(v)));
    fw(R0 "+" R1 "-" R2 " = " R3, dn(a_), dn(b_), dn(c_), dn(sm(c_sub(c_add(a_, b_), c_))));
    av("Energy lost=", sm(c_sub(c_add(a_, b_), c_)), "J");
    return !cas_error;
}
static bool t_mobl(A, uint8_t const *ch)
{
    bool ok = true, pol = ch[2] == 1;
    vswap = ch[2] == 2;                     /* the line of centres is along j: its part first in here */
    char const *li = vswap ? "j" : IU, *lo = vswap ? IU : "j";
    char tx[120];
    cx m[2] = { fe(a, 0, &ok), fe(a, 1, &ok) }, u[2][2], v[2][2], e = fe(a, 7, &ok), loss = fe(a, 8, &ok);
    bool hu[2], hv[2];
    for(int k = 0; k < 2; k++) { hu[k] = vec_pol(a, 3 + k, pol, u[k], &ok); hv[k] = vec_pol(a, 5 + k, pol, v[k], &ok); }
    if(vswap) for(int k = 0; k < 2; k++) { cx w = u[k][0]; u[k][0] = u[k][1]; u[k][1] = w; w = v[k][0]; v[k][0] = v[k][1]; v[k][1] = w; }
    ang_t af[2];
    bool ha[2] = { ang_of(a, 9, THETA, &af[0], &ok), ang_of(a, 10, THETA, &af[1], &ok) };
    if(!ok) return false;
    if(ch[2] == 3) return mobl_join(m, u, hu);
    if(!m[0] || !m[1]) return fail("Missing Value", "Fill in the masses", m[0] ? 1 : 0);
    headf("Along the line of centres (%s)", li);
    linef("Smooth spheres: the impulse is along the line of centres, so only the %s parts change", li);
    if(!hu[0] && !hu[1] && !(hv[0] && hv[1])) return fail("Missing Value", "Fill in the velocities before,\nor both after", 3);
    int miss = -1;                          /* the one whose velocity before is to find: its j part is as after */
    for(int k = 0; k < 2; k++) if(hu[1 - k] && !hu[k]) {
        if(hv[k]) { miss = k; u[k][0] = 0; u[k][1] = v[k][1]; }
        else u[k][0] = u[k][1] = c_int(0);
    }
    if(hu[0] || hu[1]) hu[0] = hu[1] = true;
    if(miss >= 0) {
        char t[120];
        snprintf(t, sizeof t, c_is(v[miss][1], 0) ? "At right angles to the line the speed does not change: %c has 0 after, so it had 0 before: it moved along the line" : "At right angles to the line the speed does not change: %c had the same %s part before", 'A' + miss, lo);
        fl(t);
    }
    col_t c = { { m[0], m[1] }, { u[0][0] ? u[0][0] : 0, u[1][0] ? u[1][0] : 0 }, { hv[0] ? v[0][0] : 0, hv[1] ? v[1][0] : 0 }, e };
    bool back = !hu[0];
    if(back) c.u[0] = c.u[1] = 0;
    for(int k = 0; k < 2; k++) {
        if(back) u[k][1] = v[k][1]; else if(!hv[k]) v[k][1] = u[k][1];
        if(ha[k] && !c.v[k] && !c_is(v[k][1], 0) && af[k].t) {
            c.v[k] = sm_div(v[k][1], af[k].t);
            char t[80];
            snprintf(t, sizeof t, "%c after: tan %s = " R0 "\xb9v, v = " R1, 'A' + k, af[k].txt);
            fwd(t, v[k][1], c.v[k]);
        }
    }
    if(loss && !e) {
        if(!col_loss(&c, loss, true)) return false;
        part_head("Velocities after");
    }
    else {
        bool fe_ = !c.e;
        int un = !c.u[0] + !c.u[1] + !c.v[0] + !c.v[1] + !c.e;
        if(un > 2 && !c.e) { c.e = c_sym(SEL); fe_ = false; }
        if(!col_solve(&c)) return false;
        if(fe_) {
            if(isnumv(c.e) && (fval(c.e) < -1e-9 || fval(c.e) > 1 + 1e-9)) return fail("Math ERROR", "e would not be from 0 to 1:\ncheck the velocities", 5);
            av("e=", c.e, "");
        }
    }
    for(int k = 0; k < 2; k++) { u[k][0] = c.u[k]; v[k][0] = c.v[k]; }
    if(back) for(int k = 0; k < 2; k++) av_vec(k ? "uB=" : "uA=", u[k], "m/s");
    else {
        linef("The %s parts do not change", lo);
        if(miss >= 0) { av_vec(miss ? "uB=" : "uA=", u[miss], "m/s"); av(miss ? "Speed of B before=" : "Speed of A before=", vmagn(u[miss]), "m/s"); }
        for(int k = 0; k < 2; k++) {
            av_vec(k ? "vB=" : "vA=", v[k], "m/s");
            if(!c_is(v[k][1], 0) && isnumv(v[k][0]) && isnumv(v[k][1])) av(k ? "Speed of B=" : "Speed of A=", vmagn(v[k]), "m/s");
        }
        part_head("Directions");
        for(int k = 0; k < 2; k++) { snprintf(tx, sizeof tx, "%c, angle with %s=", 'A' + k, li); ang_ans(tx, k ? "B" : "A", v[k]); }
        if(!c_is(u[1][1], 0) && isnumv(vmagn(u[1])) && isnumv(vmagn(v[1])) && fval(vmagn(v[1])) > 0) {      /* B turned through */
            double b0 = dg(atan2(fval(u[1][1]), fval(u[1][0]))), b1 = dg(atan2(fval(v[1][1]), fval(v[1][0]))), d = fabs(b1 - b0);
            if(d > 180) d = 360 - d;
            fwd("B: from " R0 DEG " to " R1 DEG ", it turns through " R2 DEG, c_flt(b0), c_flt(b1), c_flt(d));
            ans_num("B turns through=", d, DEG);
        }
        /* A turned through: between u and v */
        if(!c_is(u[0][1], 0)) {
            cx cr = xp((mul_sub(u[0][0], v[0][1], c_mul(u[0][1], v[0][0])))), dt = xp((mul_add(u[0][0], v[0][0], c_mul(u[0][1], v[0][1]))));
            if(isnumv(cr) && isnumv(dt)) { double d = dg(atan2(fabs(fval(cr)), fval(dt))); fwd("A turns through " R0 DEG, c_flt(d)); ans_num("A turns through=", d, DEG); }
            else if(!c_is(dt, 0)) {
                cx t = sm_div(cr, dt);
                int s = only_letter(t);
                if(s >= 0 && c_type(u[0][0]) != C_NUM && !c_free_of(t, s)) {   /* in tan of the angle: sin = T cos */
                    cx tt = cas_subst(cas_subst(t, s, c_fn(F_ATAN, c_sym(19))), 19, c_sym(19)), r = sm(tt);
                    if(r && !cas_error && !has_fn(r)) {
                        fw("A turns through " THETA ": tan " THETA " = " R0 ", t = tan " R1, r, c_sym(s));
                        fa(plab("A turns: "), "tan " THETA "=" R0 ", t=tan " R1, r, c_sym(s));
                        cx d = cas_diff(r, 19), z = d ? root1(cas_top(d), 19) : 0;
                        if(z && fval(z) > 0) {
                            double mx = dg(atan(ev_at(r, 19, fval(z), -1, 0)));
                            fw("Greatest when t = " R0 ": tan " THETA " = " R1, z, sm_at(r, 19, z));
                            ans_num("Greatest turn=", mx, DEG);
                        }
                        cas_error = 0;
                    }
                    else { cas_error = 0; sv(plab("tan of A's turn="), t); }
                }
            }
        }
    }
    next_part();
    headf("Impulse of A on B, along %s", li);
    cx I = sm_mul(m[1], c_sub(v[1][0], u[1][0])), If = ff(I);
    fwd("= " R0 TMS R1 "-" R0 TMS R2, m[1], v[1][0], u[1][0]);
    if(!If || cas_error) { cas_error = 0; If = I; }
    snprintf(tx, sizeof tx, "= " R0 "  in the direction of %s", li);
    fw(tx, isnumv(I) ? dn(I) : If);
    snprintf(tx, sizeof tx, "Impulse (along %s)=", li);
    if(isnumv(I)) av("Impulse=", I, "N s"); else sv(plab(tx), If);
    if(!loss) {
        part_head("Kinetic energy lost");
        cx L = xp((c_sub(c_add(kin(m[0], u[0][0]), kin(m[1], u[1][0])), c_add(kin(m[0], v[0][0]), kin(m[1], v[1][0])))));
        linef("Only the %s parts change:", li);
        fw("before: " HALF TMS R0 TMS R1 "+" HALF TMS R2 TMS R3, dn(m[0]), sq(u[0][0]), dn(m[1]), sq(u[1][0]));
        fw("after: " HALF TMS R0 TMS R1 "+" HALF TMS R2 TMS R3, dn(m[0]), sq(v[0][0]), dn(m[1]), sq(v[1][0]));
        cx f = isnumv(L) ? L : ff(L);
        if(!f || cas_error) { cas_error = 0; f = L; }
        fwd("lost = " R0, f);
        av("Energy lost=", f, "J");
        cx all = sm_add(kin(m[0], vmagn(u[0])), kin(m[1], vmagn(u[1]))), p = c_is(all, 0) ? 0 : gf(sm_div(c_times(100, L), all));
        if(p && isnumv(p) && fval(p) > 0) { fwd("Total before = " R0 ", so " R1 "% is lost", all, p); ans_num("% of KE lost=", fval(p), "%"); }
        cas_error = 0;
    }
    return !cas_error;
}

static bool wall_along(A);               /* x_fmopts4.h */
/* one body and a smooth wall or floor: the part along the wall stays, the part into it is times -e */
static bool t_mwall(A, uint8_t const *ch)
{
    bool ok = true, vert = ch[0] == 1;      /* wall along j (into it: i), or floor along i (into it: j) */
    cx u[2], v[2], e = fe(a, 5, &ok), m = fe(a, 6, &ok), I = fe(a, 7, &ok), loss = fe(a, 8, &ok), t = fe(a, 9, &ok), h1 = fe(a, 10, &ok), h2 = fe(a, 11, &ok);
    bool hu = vec2(a, 2, u, &ok), hv = vec2(a, 4, v, &ok);
    ang_t g;
    bool hg = ang_of(a, 3, THETA, &g, &ok);
    g_of(a[14], 14, &ok);
    m_g = gf(G_());
    if(!ok) return false;
    if(ch[0] == 2) return wall_along(a);
    int n = vert ? 0 : 1, p = 1 - n;        /* the part into the wall, the part along it */
    if(hu && c_is(u[1], 0) && c_free_of(cas_parse(a[2]), S_I)) {      /* a speed: straight at it, or at the angle given */
        cx sp = u[0];
        if(hg) { u[n] = sm_mul(sp, g.s); u[p] = sm_mul(sp, g.c); } else { u[n] = sp; u[p] = c_int(0); }
        if(!vert) u[1] = c_neg(u[1]);
    }
    cas_error = 0;
    head("Into the surface and along it");
    if(!hu && h1) {
        u[p] = c_int(0);
        u[n] = sm_neg(c_sqrt(c_times(2, c_mul(m_g, h1))));
        fwd("Falls " R0 " m: u" SQ " = 2" TMS "g" TMS R0 ", u = " R1, h1, c_neg(u[n]));
        hu = true;
    }
    if(!hu) return fail("Missing Value", "Fill in the velocity before,\nor the height it falls", 2);
    cx vn = hv ? (c_is(v[1], 0) && c_free_of(cas_parse(a[4]), S_I) ? (sval(u[n]) < 0 ? v[0] : c_neg(v[0])) : v[n]) : 0;
    cas_error = 0;
    if(h2 && !vn) {
        vn = rt((c_times(2, c_mul(m_g, h2))));
        if(sval(u[n]) > 0) vn = c_neg(vn);
        fwd("Rises " R0 " m: v" SQ " = 2" TMS "g" TMS R0 ", v = " R1, h2, sval(vn) < 0 ? c_neg(vn) : vn);
    }
    fl("Smooth: the speed along the surface does not change");
    cx kp = fe(a, 12, &ok), tot = fe(a, 13, &ok);
    if(!ok) return false;
    if(kp && !e && !vn) {                   /* its kinetic energy after is kp % of before */
        cx U2 = sm_add(c_mul(u[n], u[n]), c_mul(u[p], u[p])), k = sm_div(kp, c_int(100));
        cx e2 = sm_div(mul_sub(k, U2, c_mul(u[p], u[p])), c_mul(u[n], u[n]));
        fwd("Before: into it " R0 ", along it " R1, sval(u[n]) < 0 ? c_neg(u[n]) : u[n], sval(u[p]) < 0 ? c_neg(u[p]) : u[p]);
        fwd("After: away from it " R0 "e, along it " R1, sval(u[n]) < 0 ? c_neg(u[n]) : u[n], sval(u[p]) < 0 ? c_neg(u[p]) : u[p]);
        fwd("KE after = " R0 TMS "KE before:", k);
        fw(HALF "m(" R0 "e" SQ "+" R1 ") = " R2 TMS HALF "m(" R0 "+" R1 ")", sq(u[n]), sq(u[p]), dn(k));
        fw("e" SQ " = " R0, dn(e2));
        if(isnumv(e2) && (fval(e2) < 0 || fval(e2) > 1)) return fail("Math ERROR", "It can't keep that much:\ncheck the values", 12);
        e = rt(e2);
        fwd("e = " R0, e);
        av("e=", e, "");
    }
    if(tot && !e && !vn && c_is(u[p], 0)) {     /* 2u/g (1/2+e+e^2+...) = tot */
        cx t0 = sm_div(sval(u[n]) < 0 ? c_neg(u[n]) : u[n], m_g), k = sm_div(tot, t0);
        fwd("First fall: t = u\xb9g = " R0, t0);
        fwd("Each bounce takes 2" TMS "(speed up)\xb9g: " R0 "e, " R0 "e" SQ ", ...", sm(c_times(2, t0)));
        fwd("Sum to infinity: " R0 "+" FRA(R1 "e", "1-e") " = " R2, t0, sm(c_times(2, t0)), tot);
        e = sm_div(c_sub(k, c_int(1)), c_add(k, c_int(1)));
        fw("e = " R0, dn(e));
        if(isnumv(e) && (fval(e) < 0 || fval(e) > 1)) return fail("Math ERROR", "It falls for longer than that:\ncheck the values", 13);
        av("e=", e, "");
    }
    if(!vn && I && m) { vn = sm(sval(u[n]) > 0 ? c_sub(u[n], c_div(I, m)) : c_add(u[n], c_div(I, m))); fwd("Impulse = change in momentum: v = " R0 "-" R1 "\xb9" R2 " = " R3, sval(u[n]) > 0 ? u[n] : c_neg(u[n]), I, m, sval(u[n]) > 0 ? vn : c_neg(vn)); }
    if(!vn && loss && m && !e) {
        cx e2 = sm_less(c_int(1), c_div(c_times(2, loss), c_mul(m, c_mul(u[n], u[n]))));
        fw("Energy lost: " HALF TMS R0 TMS R1 "(1-e" SQ ") = " R2, dn(m), sq(sval(u[n]) > 0 ? u[n] : c_neg(u[n])), dn(loss));
        fw("e" SQ " = " R0, dn(e2));
        if(isnumv(e2) && fval(e2) < 0) return fail("Math ERROR", "More energy is lost than it has", 8);
        e = rt((e2));
        fwd("e = " R0, e);
        av("e=", e, "");
    }
    else if(vn && !e) {
        e = sm(c_neg(c_div(vn, u[n])));
        fw("e = speed away\xb9speed towards = " R0 "\xb9" R1 " = " R2, dn(sval(vn) < 0 ? c_neg(vn) : vn), dn(sval(u[n]) < 0 ? c_neg(u[n]) : u[n]), dn(e));
        if(isnumv(e) && (fval(e) < 0 || fval(e) > 1 + 1e-9)) return fail("Math ERROR", "e would not be from 0 to 1", 4);
        av("e=", e, "");
    }
    if(!e) e = c_sym(SEL);
    if(!vn) { vn = sm_neg(c_mul(e, u[n])); fwd("Speed away = e" TMS R0 " = " R1, sval(u[n]) < 0 ? c_neg(u[n]) : u[n], sval(vn) < 0 ? c_neg(vn) : vn); }
    cx w[2];
    w[n] = vn; w[p] = u[p];
    if(c_is(u[p], 0)) av("Speed after=", sval(vn) < 0 ? c_neg(vn) : vn, "m/s");
    else {
        vrow(NULL, "Velocity after = " V0, VS(w));
        av_vec("Velocity after=", w, "m/s");
        av("Speed after=", vmagn(w), "m/s");
        if(isnumv(w[0]) && isnumv(w[1])) {
            double d = dg(atan2(fabs(fval(u[0]) * fval(w[1]) - fval(u[1]) * fval(w[0])), fval(u[0]) * fval(w[0]) + fval(u[1]) * fval(w[1]))), q = dg(atan2(fabs(fval(w[n])), fabs(fval(w[p]))));
            fwd("Angle with the surface: tan = " R0 "\xb9" R1 ", " R2 DEG, c_flt(fabs(fval(w[n]))), c_flt(fabs(fval(w[p]))), c_flt(q));
            fwd("It turns through " R0 DEG, c_flt(d));
            ans_num("Angle with the surface=", q, DEG);
            ans_num("Turns through=", d, DEG);
        }
    }
    if(a[14][0] && !vert && isnumv(u[n]) && isnumv(u[p]) && isnumv(e) && fval(e) < 1) {      /* g filled in: bouncing until it stops */
        part_head("It keeps bouncing");
        cx up = sm(sval(u[n]) < 0 ? c_neg(u[n]) : u[n]), T1 = sm_div(c_times(2, up), m_g), q = sm_less(c_int(1), e);
        bool drop = h1 != 0;
        if(drop) T1 = sm_div(up, m_g);
        fwd(drop ? "Falling: 0+gt = " R0 ", t = " R1 : "Up at " R0 " and back: 0 = " R0 "t-" HALF "gt" SQ ", T1 = " R1, up, T1);
        av(drop ? "First fall: t=" : "T1=", T1, "s");
        fwd("Each bounce: e" TMS "the speed, so e" TMS "the time, e = " R0, e);
        if(drop) fwd("The n th bounce takes " R0 TMS "(" R1 ")\x04n\x03", sm(c_times(2, T1)), e);
        else { fwd("Tn = T1" TMS "e\x04n-1\x03 = " R0 TMS "(" R1 ")\x04n-1\x03", T1, e); fa(plab("Tn="), R0 TMS "(" R1 ")\x04n-1\x03", dn(T1), dn(e)); }
        cx S_ = drop ? sm_add(T1, mul_div(c_times(2, T1), e, q)) : sm_div(T1, q);
        fwd(drop ? "Sum to infinity: t+2te\xb9(1-e) = " R0 : "Sum to infinity: T1\xb9(1-e) = " R0, S_);
        av("Stops bouncing after=", S_, "s");
        if(!c_is(u[p], 0)) {
            cx s = sm(sval(u[p]) < 0 ? c_neg(u[p]) : u[p]), X = sm_mul(s, S_);
            fwd("Distance along = " R0 TMS R1 " = " R2, s, S_, X);
            av("Distance while bouncing=", X, "m");
            fwd("Then it goes on along the ground at a steady " R0 " m/s (smooth: nothing slows it)", s);
            av("Then slides at a steady ", s, "m/s");
        }
    }
    if(!m && !(I && !m)) return true;
    part_head("Impulse and energy lost");
    cx dv = sm_less(vn, u[n]);
    if(sval(dv) < 0) dv = sm_neg(dv);
    if(!m) { m = sm_div(I, dv); fwd("m = " R0 "\xb9" R1 " = " R2, I, dv, m); av("Mass=", m, "kg"); }
    else if(!I) { I = sm_mul(m, dv); fwd("Impulse = m(v-u) = " R0 TMS R1 " = " R2, m, dv, I); av("Impulse=", I, "N s"); }
    if(t) {
        cx N = sm_div(I, t), W = c_mul(m, m_g);
        fwd("Impulse = Ft: F = " R0 "\xb9" R1 " = " R2, I, t, N);
        av("Force=", N, "N");
        if(!vert) { fwd("Normal contact force: F+mg = " R0, sm_add(N, W)); av("Contact force with weight=", c_add(N, W), "N"); }
    }
    if(!loss) {
        cx L = sm_mul(c_mul(c_rat(1, 2), m), mul_sub(u[n], u[n], c_mul(vn, vn)));
        fw("Energy lost = " HALF TMS R0 "(" R1 "-" R2 ") = " R3, dn(m), sq(sval(u[n]) < 0 ? c_neg(u[n]) : u[n]), sq(sval(vn) < 0 ? c_neg(vn) : vn), dn(L));
        av("Energy lost=", L, "J");
    }
    return !cas_error;
}

/* one body: impulse = Ft = mv-mu, numbers or vectors; a force that depends on t is integrated */
/* a vector with a k part: 2i+J-2K, (1,2,-2), 5(1,2,-2); or a size and a direction: 15,(1,2,-2) */
static int vec3(A, int f, cx *o, cx *size, bool *ok)
{
    char it[8][80], b[160];
    char const *s = a[f];
    *size = 0;
    o[0] = o[1] = o[2] = c_int(0);
    if(!s[0]) return 0;
    if(split_top(s, it, 8) == 2 && (strchr(it[1], '(') || strchr(it[1], 'J'))) { *size = parse(it[0], f, ok); if(!*ok) return 0; s = it[1]; }
    char const *q = strchr(s, '(');
    int k = (int)strlen(s), n = 0;
    if(q && s[k - 1] == ')') { int d = k - (int)(q - s) - 2; if(d > 0 && d < (int)sizeof b) { memcpy(b, q + 1, d); b[d] = 0; n = split_top(b, it, 8); } }
    if(n == 2 || n == 3) {
        cx c = c_int(1);
        if(q > s) { int d = (int)(q - s); if((unsigned char)s[d - 1] == 0xA9) d--; memcpy(b, s, d); b[d] = 0; c = !strcmp(b, "-") || !strcmp(b, "\x87") ? c_int(-1) : parse(b, f, ok); }
        for(int i = 0; i < n && *ok; i++) o[i] = sm_mul(c, deg_trig(parse(it[i], f, ok)));
        return *ok ? n : 0;
    }
    cx e = parse(s, f, ok);
    if(!*ok || !e || c_type(e) == C_LIST) return 0;
    e = cas_expand(cas_subst(e, 8, Ii()));
    if(c_free_of(e, S_I) && c_free_of(e, SJ)) return 0;
    cx z = sm_at(cas_subst(e, S_I, c_int(0)), SJ, c_int(0));     /* what is left: the k part (a K beside i or j is a letter) */
    o[0] = sm(cas_diff(e, S_I)); o[1] = sm(cas_diff(e, SJ)); o[2] = c_is(z, 0) ? z : sm(cas_diff(z, 10));
    if(cas_error || c_free_of(o[2], 10) == 0) { cas_error = 0; return 0; }
    return c_is(o[2], 0) ? 2 : 3;
}
/* true: there is a k part, or an impulse given by its size and direction (done here) */
static bool mimp3(A, bool *res)
{
    bool ok = true, any = false;
    cx v[3][3], sz[3];
    int n[3];
    for(int i = 0; i < 3; i++) { n[i] = vec3(a, i + 1, v[i], &sz[i], &ok); if(!ok) { *res = false; return true; } any |= n[i] == 3 || (n[i] && sz[i]); }
    if(!any) { cas_error = 0; return false; }
    cx m = fe(a, 0, &ok);
    *res = false;
    if(!ok) return true;
    if(!m) return fail("Missing Value", "Fill in the mass", 0), true;
    if(!!n[0] + !!n[1] + !!n[2] != 2) return fail("Missing Value", "Fill in two of: velocity before,\nvelocity after, impulse", 1), true;
    vdim = 3;
    head("Impulse = change in momentum");
    for(int i = 0; i < 3; i++) if(sz[i]) {
        cx g = vmagn(v[i]), w[3];
        for(int k = 0; k < 3; k++) w[k] = sm_div(c_mul(sz[i], v[i][k]), g);
        vrow(NULL, "Size of " V0 " = " R0, VS(v[i]), dn(g));
        vrow(NULL, i == 2 ? "I = " R0 "\xb9" R1 TMS "(" V0 ") = " V1 : "Velocity = " R0 "\xb9" R1 TMS "(" V0 ") = " V1, VS(v[i], w), dn(sz[i]), dn(g));
        for(int k = 0; k < 3; k++) v[i][k] = w[k];
    }
    fl("I = mv-mu");
    cx *u = v[0], *w = v[1], *I = v[2];
    if(!n[2]) { for(int k = 0; k < 3; k++) I[k] = sm_mul(m, c_sub(w[k], u[k])); vrow(NULL, "I = " R0 "(" V0 ")-" R0 "(" V1 ") = " V2, VS(w, u, I), dn(m)); av_vec("I=", I, "N s"); av("Size of I=", vmagn(I), "N s"); }
    else {
        cx *x = n[0] ? w : u, *y = n[0] ? u : w;
        for(int k = 0; k < 3; k++) x[k] = sm(n[0] ? c_add(y[k], c_div(I[k], m)) : c_sub(y[k], c_div(I[k], m)));
        vrow(NULL, n[0] ? V1 " = " R0 "v-" R0 "(" V0 ")" : V1 " = " R0 "(" V0 ")-" R0 "u", VS(y, I), dn(m));
        vrow(NULL, n[0] ? "v = " V0 : "u = " V0, VS(x));
        av_vec(n[0] ? "v=" : "u=", x, "m/s");
        av("Speed=", vmagn(x), "m/s");
    }
    part_head("Change in kinetic energy");
    cx vv = vmagn(w), uu = vmagn(u), K = sm_less(kin(m, vv), kin(m, uu));
    fw(HALF TMS R0 TMS R1 "-" HALF TMS R0 TMS R2 " = " R3, dn(m), sq(vv), sq(uu), dn(K));
    av("Change in energy=", K, "J");
    *res = !cas_error;
    return true;
}
static bool t_mimp(A)
{
    bool ok = true;
    if(mimp3(a, &ok)) return ok;
    if(cas_error) return false;
    cx m = fe(a, 0, &ok), t = fe(a, 5, &ok), u[2], v[2], I[2], F[2];
    bool hu = vec2(a, 1, u, &ok), hv = vec2(a, 2, v, &ok), hI = vec2(a, 3, I, &ok), hF = vec2(a, 4, F, &ok);
    if(!ok) return false;
    head("Impulse = change in momentum");
    bool vec = false;
    for(int k = 0; k < 2; k++) if((hu && !c_is(u[1], 0)) || (hv && !c_is(v[1], 0)) || (hI && !c_is(I[1], 0)) || (hF && !c_is(F[1], 0))) vec = true;
    bool nI = !hI;
    if(!hI && hF && t) {
        for(int k = 0; k < 2; k++) {
            if(c_free_of(F[k], 19)) I[k] = sm_mul(F[k], t);
            else { cx q = integ(F[k], 19); if(!q) return fail("Math ERROR", "That force can't be integrated", 4); I[k] = sm_less(cas_subst(q, 19, t), cas_subst(q, 19, c_int(0))); }
        }
        vrow(NULL, !vec ? (c_free_of(F[0], 19) ? "Impulse = Ft = " R1 TMS R0 " = " R2 : "Impulse = " INTG "F dt from 0 to " R0 " = " R2) : c_free_of(vcx(F), 19) ? "Impulse = Ft = (" V0 ")" TMS R0 " = " V1 : "Impulse = " INTG "F dt from 0 to " R0 " = " V1, VS(F, I), dn(t), dn(F[0]), dn(I[0]));
        hI = true;
    }
    if(!m && hI && hu && hv) {
        int k = c_is(sm_less(v[0], u[0]), 0) ? 1 : 0;
        m = sm_div(I[k], c_sub(v[k], u[k]));
        fwd(R0 " = m(" R1 "-" R2 "), m = " R3, I[k], v[k], u[k], m);
        av("Mass=", m, "kg");
        return true;
    }
    if(!m && nI && hI && !hu && !hv) {      /* a force and its time alone: the impulse is the answer */
        if(vec) { av_vec("I=", I, "N s"); av("Size of I=", vmagn(I), "N s"); } else av("I=", I[0], "N s");
        return !cas_error;
    }
    if(!m) return fail("Missing Value", "Fill in the mass", 0);
    if(!hI && !(hu && hv)) return fail("Missing Value", "Fill in two of: velocity before,\nvelocity after, impulse", 1);
    fl("I = mv-mu");
    if(!hI) {
        for(int k = 0; k < 2; k++) I[k] = sm_mul(m, c_sub(v[k], u[k]));
        vrow(NULL, vec ? "I = " R0 "(" V0 ")-" R0 "(" V1 ") = " V2 : "I = " R0 "(" R1 ")-" R0 "(" R2 ") = " R3, VS(v, u, I), dn(m), dn(v[0]), dn(u[0]), dn(I[0]));
    }
    else if(!hv) {
        if(!hu) u[0] = u[1] = c_int(0);
        for(int k = 0; k < 2; k++) v[k] = sm_add(u[k], c_div(I[k], m));
        vrow(NULL, vec ? V1 " = " R0 "v-" R0 "(" V0 ")" : R2 " = " R0 "v-" R0 "(" R1 ")", VS(u, I), dn(m), dn(u[0]), dn(I[0]));
        vrow(NULL, vec ? "v = " V0 : "v = " R0, VS(v), dn(v[0]));
    }
    else if(!hu) {
        for(int k = 0; k < 2; k++) u[k] = sm_less(v[k], c_div(I[k], m));
        vrow(NULL, vec ? V1 " = " R0 "(" V0 ")-" R0 "u, u = " V2 : R2 " = " R0 "(" R1 ")-" R0 "u, u = " R3, VS(v, I, u), dn(m), dn(v[0]), dn(I[0]), dn(u[0]));
    }
    if(vec) {
        if(nI) { av_vec("I=", I, "N s"); av("Size of I=", vmagn(I), "N s"); }
        else if(!hv) {
            av_vec("v=", v, "m/s");
            fwd("Speed = " RT("(" R0 ")" SQ "+(" R1 ")" SQ) " = " R2, v[0], v[1], vmagn(v));
            av("Speed=", vmagn(v), "m/s");
        }
        else av_vec("u=", u, "m/s");
    }
    else { if(nI) av("I=", I[0], "N s"); else if(!hv) av("v=", v[0], "m/s"); else av("u=", u[0], "m/s"); }
    if(t && !hF) {
        part_head("Force = impulse\xb9time");
        for(int k = 0; k < 2; k++) F[k] = sm_div(I[k], t);
        vrow(NULL, vec ? "F = (" V0 ")\xb9" R0 " = " V1 : "F = " R1 "\xb9" R0 " = " R2, VS(I, F), dn(t), dn(I[0]), dn(F[0]));
        if(vec) av_vec("F=", F, "N"); else av("F=", F[0], "N");
    }
    part_head("Change in kinetic energy");
    cx vv = xp((mul_add(v[0], v[0], c_mul(v[1], v[1])))), uu = xp((mul_add(u[0], u[0], c_mul(u[1], u[1])))), K = sm_mul(c_mul(c_rat(1, 2), m), c_sub(vv, uu));
    fwd(HALF TMS R0 TMS R1 "-" HALF TMS R0 TMS R2 " = " R3, m, vv, uu, K);
    av("Change in energy=", K, "J");
    fl("Modelled as a particle: no spin, no air resistance or weight during the impact");
    return !cas_error;
}

//--- Power, work and energy ---------------------------------------------------------------------

/* fields: power, speed, resistance, mass, slope, road, acceleration, driving force, g; then distance, time, end speed */
static bool t_mpow(A, uint8_t const *ch)
{
    static char const *const nm[] = { "P", "v", "R", "m", "a", "D" };
    static char const *const un[] = { "W", "m/s", "N", "kg", "m/s\xe5\xc2", "N" };
    static int8_t const fld[] = { 0, 1, 2, 3, 6, 7 };
    bool ok = true;
    cx q[6];
    ang_t g;
    for(int i = 0; i < 6; i++) q[i] = fe(a, fld[i], &ok);
    bool hg = ang_of(a, 4, THETA, &g, &ok);
    g_of(a[8], 8, &ok);
    if(!ok) return false;
    if(q[1] && c_type(q[1]) == C_SYM && q[0] && q[2] && q[4] && isnumv(q[0])) q[1] = 0;       /* V typed for the speed to find */
    int road = hg ? ch[5] : 0;
    if(hg && road == 0) road = 1;           /* (an angle: not a level road) */
    if(!hg && ch[5]) return fail("Missing Value", "Fill in the slope's angle", 4);
    slots(nm, 6);
    ang_t fa_;
    bool hf = ang_of(a, 13, AL, &fa_, &ok);
    if(!ok) return false;
    if(q[5] && q[1] && !q[0] && (hf || (!q[2] && !q[4]))) {      /* a force (at an angle to the motion) and a speed: P = Fv cos */
        head("Power = force along the motion" TMS "speed");
        cx p = sm_mul(c_mul(q[5], hf ? fa_.c : c_int(1)), q[1]);
        char l[120];
        if(hf) snprintf(l, sizeof l, "P = Fv cos %s = " R0 TMS R1 " cos %s = " R2, fa_.txt, fa_.txt);
        else snprintf(l, sizeof l, "P = Fv = " R0 TMS R1 " = " R2);
        fw(l, dn(q[5]), dn(q[1]), gd(p));
        av("Power=", p, "W");
        return !cas_error;
    }
    bool r0g = q[2] != 0;
    {
        cx d = fe(a, 9, &ok), T = fe(a, 10, &ok), ve = fe(a, 11, &ok);
        if(!ok) return false;
        char t[160];
        cx mg = hg && q[3] ? gf(mul_mul(q[3], G_(), road == 2 ? c_neg(g.s) : g.s)) : c_int(0);
        if(q[0] && q[1] && q[3] && T && ve && !d && !r0g && !a[12][0] && !q[4]) {      /* the average power over a time, between two speeds */
            head("Work done against the resistance");
            cx K = sm_less(kin(q[3], ve), kin(q[3], q[1])), E = sm_mul(q[0], T), s = sm_mul(c_div(c_add(q[1], ve), c_int(2)), T), W = sm_less(c_sub(E, K), c_mul(mg, s));
            fwd("Work done by the engine = Pt = " R0 TMS R1 " = " R2, q[0], T, E);
            fw("Change in KE = " HALF TMS R0 TMS R1 "-" HALF TMS R0 TMS R2 " = " R3, dn(q[3]), sq(ve), sq(q[1]), dn(K));
            if(road) { fl("Speeding up steadily: d = " HALF "(u+v)t"); snprintf(t, sizeof t, "Change in PE = mg" TMS "d sin %s = " R0 TMS R1, g.txt); fwd(t, mg, s); }
            fw(road ? "Pt = (change in KE)+(change in PE)+W" : "Pt = (change in KE)+W");
            fwd("W = " R0, W);
            av("Work against resistance=", W, "J");
            part_head("The resistance, if it is constant");
            fwd("Speeding up steadily: d = " HALF "(u+v)t = " HALF "(" R0 "+" R1 ")" TMS R2 " = " R3, q[1], ve, T, s);
            cx r = sm_div(W, s);
            fwd("W = Rd: R = " R0 "\xb9" R1 " = " R2, W, s, r);
            av("Distance=", s, "m"); av("Resistance=", r, "N");
            return !cas_error;
        }
        if(!q[0] && q[1] && q[3] && ve && r0g && !T && !a[12][0] && (d || q[4]) && c_free_of(q[2], SV)) {      /* the power a motion needs: the most is at the end */
            cx ac = q[4];
            head("Force and power");
            if(d) {
                ac = sm_div(mul_sub(ve, ve, c_mul(q[1], q[1])), c_times(2, d));
                fw("v" SQ " = u" SQ "+2as: " R0 " = " R1 "+2a" TMS R2, sq(ve), sq(q[1]), dn(d));
                fwd("a = " R0, ac);
                av("Acceleration=", ac, "m/s\xe5\xc2");
            }
            if(road) snprintf(t, sizeof t, "F=ma along the road: D-R%cmg sin %s = ma", road == 1 ? '-' : '+', g.txt); else snprintf(t, sizeof t, "F=ma along the road: D-R = ma");
            fl(t);
            cx D = sm_add(c_add(q[2], mg), c_mul(q[3], ac));
            if(road) fwd("D-" R0 "-(" R1 ") = " R2 TMS R3, q[2], mg, q[3], ac); else fwd("D-" R0 " = " R1 TMS R2, q[2], q[3], ac);
            fwd("D = " R0, D);
            av("Driving force=", D, "N");
            cx vm = fval(ve) > fval(q[1]) ? ve : q[1], P = sm_mul(D, vm);
            fwd("P = Dv, the most at the greatest speed: " R0 TMS R1 " = " R2, D, vm, P);
            av("Greatest power needed=", P, "W");
            fl("The engine must be able to give this much power");
            return !cas_error;
        }
    }
    if(!q[2] && !(q[0] && q[1] && (q[3] || (q[4] && c_is(q[4], 0)))) && !(q[5] && q[3])) q[2] = c_int(0);
    bool rv = q[2] && !c_free_of(q[2], SV);  /* a resistance in v */
    cx x[6];
    for(int i = 0; i < 6; i++) x[i] = q[i] ? q[i] : c_sym(S_F0 + i);
    if(rv) x[2] = cas_subst(q[2], SV, x[1]);
    cx W = hg ? mul_mul(x[3], G_(), g.s) : c_int(0);
    if(road == 2) W = c_neg(W);
    cx e1 = c_sub(x[0], c_mul(x[5], x[1])), e2 = c_sub(c_sub(c_sub(x[5], x[2]), W), c_mul(x[3], x[4]));
    char t[120], f2[120];
    if(road) snprintf(f2, sizeof f2, "D-R%cmg sin %s = ma", road == 1 ? '-' : '+', g.txt); else snprintf(f2, sizeof f2, "D-R = ma");
    cx wr = fe(a, 12, &ok);
    if(!ok) return false;
    int unk = 0;
    for(int i = 0; i < 6; i++) unk += !q[i];
    if(wr) unk = 0;
    bool did = false;
    if(unk && unk <= 3) {
        head(!q[4] ? "Acceleration" : c_is(q[4], 0) ? "Steady speed: no acceleration" : "Force and power");
        for(int pass = 0; pass < 3; pass++) for(int k = 0; k < 2; k++) {
            cx e = gf(k ? e2 : e1);
            int s = -1, c = 0;
            for(int i = 0; i < 6; i++) if(!q[i] && !c_free_of(e, S_F0 + i)) { s = i; c++; }
            if(c != 1) continue;
            cx r = root1(e, S_F0 + s);
            if(!r || !isfinite(sval(r))) return fail("Math ERROR", "No answer: check the values", fld[s]);
            if(!k) {
                fl(s == 5 ? "Power = driving force" TMS "speed: D = P\xb9v" : "Power = driving force" TMS "speed: P = Dv");
                if(s == 5) fwd("D = " R0 "\xb9" R1 " = " R2, x[0], x[1], r);
                else fwd(R0 " = " R1 TMS R2, x[0], x[5], x[1]);
            }
            else {
                linef("F=ma along the road: %s", f2);
                if(road) snprintf(t, sizeof t, R0 "-" R1 "%c" R2 TMS R3 TMS "sin %s = " R2 TMS R4, road == 1 ? '-' : '+', g.txt); else snprintf(t, sizeof t, R0 "-" R1 " = " R2 TMS R4);
                fwd(t, x[5], x[2], x[3], m_g, x[4]);
            }
            if(k || s != 5) { snprintf(t, sizeof t, "%s = " R0 " %s", nm[s], un[s]); fwd(t, r); }
            q[s] = x[s] = r;
            e1 = cas_subst(e1, S_F0 + s, r); e2 = cas_subst(e2, S_F0 + s, r);
            snprintf(t, sizeof t, "%s=", s == 5 ? "Driving force" : s == 2 ? "Resistance" : s == 0 ? "Power" : s == 4 ? "Acceleration" : nm[s]);
            av(t, r, un[s]);
            did = true;
        }
        for(int i = 0; i < 6 && did; i++) if(!q[i] && i != 3 && i != 4) did = false;
    }
    cx d = fe(a, 9, &ok), T = fe(a, 10, &ok), ve = fe(a, 11, &ok);
    if(!ok) return false;
    /* the greatest speed: a = 0 */
    if(q[0] && q[2] && (r0g || !(d || T || ve || wr)) && (q[3] || !road) && !(q[4] && c_is(q[4], 0)) ) {
        cx V = c_sym(SV), r0 = rv ? fe(a, 2, &ok) : q[2], W1 = road ? cas_subst(W, S_F0 + 3, q[3]) : W, e = gf(c_sub(q[0], c_mul(V, c_add(r0, W1)))), r = root1(e, SV);
        if(r && sval(r) > 0) {
            if(did) next_part();
            head("Greatest steady speed: a=0");
            fl(road == 1 ? "D = R+mg sin " THETA ", and P = Dv" : road ? "D = R-mg sin " THETA ", and P = Dv" : "D = R, and P = Dv");
            fw(R0 " = " R1 TMS "v", dn(q[0]), rv ? r0 : dn(gf(c_add(r0, W1))));
            fwd("v = " R0, r);
            av("Greatest speed=", r, "m/s");
            did = true;
        }
        cas_error = 0;
    }
    if(d || T || ve || wr) {                /* constant power for a time T over a distance d */
        if(!q[0] || !q[1] || !q[3] || rv) return fail("Missing Value", "Power, speed and mass are\nneeded for this", 0);
        bool fw_ = !wr && !r0g && d && T && ve;     /* the work done against the resistance is what is asked */
        if(!fw_ && !d + !T + !ve != 1) return fail("Missing Value", "Of distance, time and speed at\nthe end, leave one empty", 9);
        if(did) next_part();
        head("Work-energy: constant power");
        static char const *const n3[] = { "d", "t", "v" };
        if(wr || fw_) {
            static char const *const n4[] = { "d", "t", "v", "Wr" };
            slots(n4, 4);
            cx D = d ? d : c_sym(S_F0), Tm = T ? T : c_sym(S_F0 + 1), Ve = ve ? ve : c_sym(S_F0 + 2), Wr = wr ? wr : c_sym(S_F0 + 3), mgs = road ? gf(cas_subst(W, S_F0 + 3, q[3])) : c_int(0);
            fl("Work done by the engine = Pt");
            fwd("Pt = " R0 TMS R1, q[0], Tm);
            fw("Change in KE = " HALF TMS R0 TMS R1 "-" HALF TMS R0 TMS R2, dn(q[3]), sq(Ve), sq(q[1]));
            if(road) { snprintf(t, sizeof t, "Change in PE = mg" TMS "d sin %s = " R0 TMS R1, g.txt); fwd(t, mgs, D); }
            fl(road ? "Pt-(work against resistance)-(change in PE) = change in KE" : "Pt-(work against resistance) = change in KE");
            cx e = sm_less(c_sub(mul_sub(q[0], Tm, Wr), c_mul(mgs, D)), c_sub(kin(q[3], Ve), kin(q[3], q[1])));
            int s = fw_ ? 3 : !d ? 0 : !T ? 1 : 2;
            if(c_free_of(e, S_F0 + s)) return fail("Missing Value", "On a level road the distance\ndoes not change the energy", 9);
            cx r = root1(e, S_F0 + s);
            if(!r || cas_error) return fail("Math ERROR", "No answer: check the values", 9 + s);
            snprintf(t, sizeof t, "%s = " R0, n4[s]);
            fwd(t, r);
            av(s == 0 ? "Distance=" : s == 1 ? "Time=" : s == 2 ? "Speed at the end=" : "Work against resistance=", r, s == 0 ? "m" : s == 1 ? "s" : s == 2 ? "m/s" : "J");
            return !cas_error;
        }
        slots(n3, 3);
        cx D = d ? d : c_sym(S_F0), Tm = T ? T : c_sym(S_F0 + 1), Ve = ve ? ve : c_sym(S_F0 + 2);
        cx e = gf(c_sub(mul_sub(q[0], Tm, c_mul(c_add(q[2], cas_subst(W, S_F0 + 3, q[3])), D)), c_sub(kin(q[3], Ve), kin(q[3], q[1]))));
        int s = !d ? 0 : !T ? 1 : 2;
        cx r = root1(e, S_F0 + s);
        if(!r || cas_error) return fail("Math ERROR", "No answer: check the values", 9 + s);
        fw(road ? "Pt-Rd-(change in PE) = " HALF "mv" SQ "-" HALF "mu" SQ : "Pt-Rd = " HALF "mv" SQ "-" HALF "mu" SQ);
        fw(R0 TMS R1 "-" R2 TMS R3 "-" R4 TMS R3 " = " HALF TMS R5 TMS R6 "-" HALF TMS R5 TMS "\x06" "7", dn(q[0]), dn(Tm), dn(q[2]), dn(D), dn(gf(cas_subst(W, S_F0 + 3, q[3]))), dn(q[3]), sq(Ve), sq(q[1]));
        snprintf(t, sizeof t, "%s = " R0, n3[s]);
        fwd(t, r);
        av(s == 0 ? "Distance=" : s == 1 ? "Time=" : "Speed at the end=", r, s == 0 ? "m" : s == 1 ? "s" : "m/s");
        did = true;
    }
    if(!did) return fail("Missing Value", "Not enough given to find it", 0);
    return !cas_error;
}

/* Work-energy for one body: field 0 m, 1 u, 2 v, 3 d, 4 slope, 5 which way, 6 mu, 7 resistance, 8 pull, 9 its angle, 10 other work, 11 g */
/* The angle of the pull P (typed as a letter), from both speeds and the distance: P cos b d + mu P sin b d = C */
static bool mwe_angle(cx m, cx u, cx v, cx d, ang_t *g, int way, cx mu, cx rs, cx P, cx wk)
{
    cx mg = c_mul(m, G_()), pe = mul_mul(mg, d, g->s), z = c_int(0);
    if(!mu || way >= 3) mu = z;
    if(!rs) rs = z;
    if(!wk) wk = z;
    if(way == 2 || way == 4) pe = c_neg(pe);
    cx ke = sm_less(kin(m, v), kin(m, u)), lose = sm_mul(c_add(rs, c_mul(mu, c_mul(mg, g->c))), d);
    cx C = sm_add(c_add(ke, c_sub(pe, wk)), lose), Pd = sm_mul(P, d);
    head("Work-energy principle");
    fl("Work done by the pull = Pd cos " AL ", " AL " its angle");
    fw("Change in KE = " HALF TMS R0 "(" R1 "-" R2 ") = " R3, dn(m), sq(v), sq(u), dn(ke));
    if(way) fw("Change in PE = " R0, gd(pe));
    if(!c_is(rs, 0)) fwd("Work against the resistance = " R0 TMS R1 " = " R2, rs, d, sm_mul(rs, d));
    double A_ = fval(gf(Pd)), k = fval(mu), c = fval(gf(C)), al;
    if(!isfinite(A_) || !isfinite(k) || !isfinite(c)) return fail("Missing Value", "Numbers are needed to find the\npull's angle", 9);
    if(k == 0) {
        fw(R0 TMS R1 " cos " AL " = " R2, dn(P), dn(d), gd(C));
        fw("cos " AL " = " R0, gd(sm_div(C, Pd)));
        if(fabs(c) > fabs(A_)) return fail("Math ERROR", "The pull is too small for that:\ncheck the values", 8);
        al = dg(acos(c / A_));
    }
    else {
        double h = A_ * sqrt(1 + k * k), f = dg(atan(k));
        fl("R = mg cos " THETA "-P sin " AL ", friction = " MU "R");
        fw(R0 "(cos " AL "+" R1 " sin " AL ") = " R2, gd(Pd), dn(mu), gd(C));
        fw(R0 " cos(" AL "-" R1 DEG ") = " R2, dn(c_flt(h)), dn(c_flt(f)), gd(C));
        if(fabs(c) > h) return fail("Math ERROR", "The pull is too small for that:\ncheck the values", 8);
        al = f + dg(acos(c / h));
    }
    fwd(AL " = " R0 DEG, c_flt(al));
    ans_num("Pull's angle=", al, DEG);
    return !cas_error;
}

static bool t_mwe(A, uint8_t const *ch)
{
    static char const *const nm[] = { "m", "u", "v", "d", MU, "R", "P", "W" };
    static char const *const un[] = { "kg", "m/s", "m/s", "m", "", "N", "N", "J" };
    static int8_t const fld[] = { 0, 1, 2, 3, 6, 7, 8, 10 };
    enum { M, U, V, D, Q, RS, P, WK };
    bool ok = true;
    cx q[8], x[8];
    ang_t g, al;
    for(int i = 0; i < 8; i++) q[i] = fe(a, fld[i], &ok);
    int way = ch[5];                        /* 0 level, 1 up the slope, 2 down it, 3 straight up, 4 straight down */
    bool hg = ang_of(a, 4, THETA, &g, &ok), hal = ang_of(a, 9, AL, &al, &ok);
    g_of(a[11], 11, &ok);
    if(!ok) return false;
    if(hg && way == 0) way = 1;
    if(!hg && (way == 1 || way == 2)) return fail("Missing Value", "Fill in the slope's angle", 4);
    if(way >= 3) { ang_set(&g, 90); snprintf(g.txt, sizeof g.txt, "90" DEG); hg = true; }
    if(way == 0) { ang_set(&g, 0); snprintf(g.txt, sizeof g.txt, "0" DEG); }
    if(!q[M]) q[M] = c_sym(12);             /* (it cancels when nothing else is a force) */
    int n = 0, s = -1;
    /* the first empty one is what to find: v, d, mu, resistance, pull, u, work */
    static int8_t const order[] = { V, D, P, Q, RS, U, WK };
    char const *miss = NULL;
    for(int i = 0; i < 7; i++) if(!q[order[i]]) n++;
    slots(nm, 8);
    if(q[V] && q[D] && q[U]) {              /* both speeds and the distance: the force on it */
        s = q[P] ? (q[Q] ? RS : q[RS] ? Q : RS) : (q[Q] || q[RS]) ? P : RS;
        if(!q[P] && s != P) s = RS;
        if(!q[P] && s == RS) {              /* it needs a force that way, not a resistance: a lift */
            cx up = mul_mul(c_mul(q[M], G_()), q[D], g.s), f = c_sub(c_sub(kin(q[M], q[V]), kin(q[M], q[U])), q[WK] ? q[WK] : c_int(0));
            if(fval(gf(way == 2 || way == 4 ? c_sub(f, up) : c_add(f, up))) > 1e-9) s = P;
        }
    }
    else s = !q[V] ? V : !q[D] ? D : U;
    if(!q[U] && s != U) q[U] = c_int(0);
    for(int i = 0; i < 8; i++) { if(!q[i] && i != s) q[i] = i == V ? 0 : c_int(0); if(!q[i] && i != s) miss = nm[i]; x[i] = q[i] ? q[i] : c_sym(S_F0 + i); }
    if(miss || !n) return fail("Missing Value", n ? "Fill in the speeds or the distance" : "Leave empty what to find", 1);
    cx ca = hal ? al.c : c_int(1), sa = hal ? al.s : c_int(0), mg = c_mul(x[M], G_());
    if(hal && !al.num && c_type(al.th) == C_SYM && q[P] && q[V] && q[U] && q[D]) return mwe_angle(q[M], q[U], q[V], q[D], &g, way, q[Q], q[RS], q[P], q[WK]);
    cx N = way >= 3 ? c_int(0) : mul_sub(mg, g.c, c_mul(x[P], sa)), Fr = c_mul(x[Q], N);
    cx pe = mul_mul(mg, x[D], g.s);
    bool down = way == 2 || way == 4, fric = q[Q] ? !c_is(q[Q], 0) : true, pull = q[P] ? !c_is(q[P], 0) : true, res = q[RS] ? !c_is(q[RS], 0) : true, oth = !c_is(q[WK] ? q[WK] : c_int(1), 0);
    char t[200];
    if(fric && way < 3) {
        head("Friction");
        fl("Across the slope the forces balance:");
        snprintf(t, sizeof t, pull && hal ? "R = mg cos %s-P sin %s = " R0 : "R = mg cos %s = " R0, g.txt, al.txt);
        fw(t, N);
        if(q[Q]) fw("F = " MU "R = " R0 TMS R1 " = " R2, dn(x[Q]), N, sm(Fr)); else fl("F = " MU "R");
        if(q[Q] && (q[P] || !hal)) {
            cx wf = sm_mul(Fr, x[D]);
            fw("Work done against friction = Fd = " R0, wf);
            av("Friction=", sm(Fr), "N");
            if(q[D]) av("Work against friction=", wf, "J");
        }
        next_part();
    }
    head("Work-energy principle");
    fl("Change in KE = work done by the forces along the motion");
    int k = snprintf(t, sizeof t, HALF TMS R0 TMS R1 "-" HALF TMS R0 TMS R2 " = ");
    if(pull) k += snprintf(t + k, sizeof t - k, hal ? R3 TMS "cos %s" TMS R4 : R3 TMS R4, al.txt);
    if(oth) k += snprintf(t + k, sizeof t - k, "%s\x06" "7", pull ? "+" : "");
    if(way) k += snprintf(t + k, sizeof t - k, way >= 3 ? "%s" R0 TMS "g" TMS R4 : "%s" R0 TMS "g" TMS R4 TMS "sin %s", down ? (pull || oth ? "+" : "") : "-", g.txt);
    if(fric && way < 3) k += snprintf(t + k, sizeof t - k, q[Q] ? "-" R5 TMS R4 : "-" MU TMS R5 TMS R4);
    if(res) k += snprintf(t + k, sizeof t - k, "-" R6 TMS R4);
    fw(t, dn(x[M]), sq(x[V]), sq(x[U]), dn(x[P]), dn(x[D]), q[Q] ? gd((Fr)) : gd((N)), dn(x[RS]), dn(x[WK]));
    cx e = c_sub(c_sub(kin(x[M], x[V]), kin(x[M], x[U])), c_sub(c_add(mul_add(c_mul(x[P], ca), x[D], x[WK]), down ? pe : c_neg(pe)), c_mul(c_add(Fr, x[RS]), x[D])));
    cx r = root1(e, S_F0 + s), rn = gf(r);
    if(!r || cas_error || (isnumv(rn) ? fval(rn) < -1e-12 : false)) {
        if(r && s == RS && isnumv(rn)) return fail("Math ERROR", "It would need a push: fill in\nthe other forces", 8);
        return fail("Math ERROR", s == V || s == U ? "It stops before then: check\nthe values" : "No answer: check the values", fld[s]);
    }
    snprintf(t, sizeof t, "%s = " R0 " %s", nm[s], un[s]);
    fw(t, gd(r));
    snprintf(t, sizeof t, "%s=", s == RS ? "Resistance" : s == D ? "Distance" : s == P ? "Pull" : nm[s]);
    av(t, r, un[s]);
    if(s == P) { cx w = sm_mul(c_mul(r, ca), x[D]); fw(hal ? "Work done by it = Pd cos " AL " = " R0 : "Work done by it = Pd = " R0, gd(w)); av("Work done by it=", w, "J"); }
    if(s == RS && way < 3 && !fric) {        /* the resistance as friction */
        cx mu = sm_div(r, mul_sub(mg, g.c, c_mul(x[P], sa)));
        if(isnumv(gf(mu)) && !cas_error) { part_head("If it is friction: F = " MU "R"); fw(MU " = " R0 "\xb9" R1 " = " R2, dn(rn), gd((mul_sub(mg, g.c, c_mul(x[P], sa)))), gd((mu))); av(MU "=", mu, ""); }
        cas_error = 0;
    }
    return !cas_error;
}

/* a block on a ramp or table and one hanging, a rope over a pulley: 0 mA, 1 ramp, 2 mu, 3 mB, 4 u, 5 v, 6 d, 7 which way, 8 g */
static bool t_mblk(A, uint8_t const *ch)
{
    static char const *const nm[] = { "mA", MU, "mB", "u", "v", "d" };
    static int8_t const fld[] = { 0, 2, 3, 4, 5, 6 };
    enum { MA, Q, MB, U, V, D };
    bool ok = true, up = ch[7] == 0;
    cx q[6], x[6];
    ang_t g;
    for(int i = 0; i < 6; i++) q[i] = fe(a, fld[i], &ok);
    bool hg = ang_of(a, 1, THETA, &g, &ok);
    g_of(a[8], 8, &ok);
    if(!ok) return false;
    if(!hg) { ang_set(&g, 0); snprintf(g.txt, sizeof g.txt, "0" DEG); }
    if(!q[MA] || !q[MB]) return fail("Missing Value", "Fill in both masses", q[MA] ? 3 : 0);
    if(!q[U]) q[U] = c_int(0);
    int s = -1;
    if(q[V] && q[D]) { if(!q[Q]) s = Q; else return fail("Too Many Values", "Leave empty what to find:\nv, d or " MU, 5); }
    else { if(!q[Q]) q[Q] = c_int(0); s = q[V] ? D : V; if(s == V && !q[D]) q[D] = c_sym(3); }
    slots(nm, 6);
    for(int i = 0; i < 6; i++) x[i] = q[i] ? q[i] : c_sym(S_F0 + i);
    cx N = sm_mul(c_mul(x[MA], G_()), g.c), F = sm_mul(x[Q], N), dl = q[D] ? q[D] : c_sym(3);
    char t[200];
    bool fric = s == Q || !c_is(q[Q], 0);
    if(fric) {
        head("Work done against friction");
        snprintf(t, sizeof t, hg ? "A, across the ramp: R = mA g cos %s = " R0 : "A: R = mA g = " R0, g.txt);
        fw(t, N);
        if(s != Q) {
            fw("F = " MU "R = " R0 TMS R1 " = " R2, x[Q], N, F);
            fw("Work done = F" TMS "d = " R0, sm_mul(F, dl));
            cx w = sm_mul(F, dl);
            if(isnumv(gf(w))) av("Work against friction=", w, "J"); else sv(plab("Work against friction="), w);
        }
        else fl("F = " MU "R, work done = F" TMS "d");
        next_part();
    }
    head("Work-energy for both blocks");
    cx pB = sm_mul(c_mul(x[MB], G_()), x[D]), pA = sm_mul(mul_mul(x[MA], G_(), x[D]), g.s), M2 = sm_add(x[MA], x[MB]);
    fw(up ? "PE lost by B: mB gd = " R0 : "PE gained by B: mB gd = " R0, pB);
    if(hg) { snprintf(t, sizeof t, "PE %s by A: mA gd sin %s = " R0, up ? "gained" : "lost", g.txt); fw(t, pA); }
    fw("KE gained: " HALF TMS R0 "(" R2 "-" R3 ")+" HALF TMS R1 "(" R2 "-" R3 ")", dn(x[MA]), dn(x[MB]), sq(x[V]), sq(x[U]));
    linef("KE gained = PE lost%s", fric ? " - work against friction" : "");
    cx ke = mul_mul(c_rat(1, 2), M2, mul_sub(x[V], x[V], c_mul(x[U], x[U]))), pl = up ? c_sub(pB, pA) : c_sub(pA, pB), fw_ = c_mul(F, x[D]);
    fw(fric ? R0 " = " R1 "-" R2 : R0 " = " R1, isnumv(ke) ? dn(ke) : sm(ke), sm(pl), sm(fw_));
    cx r = root1(c_sub(ke, c_sub(pl, fw_)), S_F0 + s), rn = gf(r);
    if(!r || cas_error || (isnumv(rn) && fval(rn) < 0)) return fail("Math ERROR", "It would not move that way:\nchange Moves", 7);
    snprintf(t, sizeof t, "%s = " R0, nm[s]);
    fwd(t, rn);
    snprintf(t, sizeof t, "%s=", nm[s]);
    if(isnumv(rn)) ans_num(t, fval(rn), s == D ? "m" : s == V ? "m/s" : ""); else av(t, r, "");
    {                                       /* the model */
        part_head("To improve the model");
        fl("Give the rope a mass, or let the pulley have friction, or give the blocks their size, or use a more accurate g");
        answer_p("Include the rope's mass");
    }
    return !cas_error;
}

//--- Circles -----------------------------------------------------------------------------------

/* turns in a minute, for a speed of w radians a second */
static void turns_min(cx w)
{
    cx n = sm(c_div(c_mul(c_int(60), w), c_mul(c_int(2), Pi())));
    fw("In a minute: 60" OMEGA "\xb9(2" PIC ") = " R0 " revolutions", gd(n));
    av("Turns a minute=", n, "");
}

/* the horizontal circle: 0 held by, 1 m, 2 length, 3 angle, 4 omega, 5 speed, 6 radius, 7 T, 8 lower string's angle, 9 its tension, 10 g */
static bool mhc_cone(cx m, ang_t const *g, cx w, cx r, cx l, cx h, cx T, char const *al);     /* x_fmech3.h */
static bool mhc_table(cx m, cx r, cx w, cx v, cx T);
static bool mhc_ring(cx m, ang_t *g, ang_t *b, cx w, cx r, cx h, cx T);
static bool mvc_fall(cx r, cx H, double cth, double v2, bool down);
static bool t_mhc(A, uint8_t const *ch)
{
    static char const *const nm[] = { "m", "l", OMEGA, "v", "r", "T", "S" };
    static int8_t const fld[] = { 1, 2, 4, 5, 6, 7, 9 };
    enum { M, L, W, V, R, T, T2 };
    static char const *const who[] = { "T", "N", "N", "T", "T", "T" };
    bool ok = true, str = ch[0] == 0;
    char const *F1 = who[ch[0] < 6 ? ch[0] : 0];
    cx q[7];
    ang_t g, b;
    char pc[8][80];
    bool two = ch[0] == 5 && split_top(a[2], pc, 8) == 2;         /* a ring: the string's two parts, 2,1.3 */
    for(int i = 0; i < 7; i++) q[i] = two && i == L ? 0 : fe(a, fld[i], &ok);
    bool hg = ang_of(a, 3, THETA, &g, &ok), hb = ang_of(a, 8, AL, &b, &ok);
    if(two) {
        cx p1 = parse(pc[0], 2, &ok), p2 = parse(pc[1], 2, &ok);
        if(!ok) return false;
        if(!q[R]) return fail("Missing Value", "Fill in the circle's radius", 6);
        if(!(fval(p1) >= fval(q[R]) && fval(p2) >= fval(q[R]))) return fail("Math ERROR", "Each part must be longer than\nthe radius", 2);
        head("The angles with the vertical");
        for(int k = 0; k < 2; k++) {
            ang_t *w = k ? &b : &g;
            memset(w, 0, sizeof *w);
            w->s = sm_div(q[R], k ? p2 : p1); w->c = rt(sm_less(c_int(1), c_mul(w->s, w->s)));
            strcpy(w->txt, k ? AL : THETA);
            w->num = true; w->th = c_flt(dg(asin(fval(w->s))));
            fwd(k ? "Lower part: sin " AL " = r\xb9" R1 " = " R0 ", cos " AL " = " R2 : "Upper part: sin " THETA " = r\xb9" R1 " = " R0 ", cos " THETA " = " R2, w->s, k ? p2 : p1, w->c);
        }
        next_part();
        hg = hb = true;
    }
    g_of(a[10], 10, &ok);
    if(!ok) return false;
    char t[200];
    cx dep = fe(a, 11, &ok), hw = fe(a, 12, &ok);
    if(!ok) return false;
    if(!q[M]) q[M] = c_sym(12);
    if(hw && !q[T]) { q[T] = sm_mul(hw, G_()); head("The mass that hangs"); fw("It is at rest: T = " R0 "g = " R1, dn(hw), gd(q[T])); av("Tension=", q[T], "N"); next_part(); }
    if(ch[0] == 3) {
        if(!hg) return fail("Missing Value", "Fill in the angle between the\ncone's side and its axis", 3);
        if(!q[W] && q[V] && q[R]) q[W] = sm_div(q[V], q[R]);
        return mhc_cone(q[M], &g, q[W], q[R], q[L], dep, q[T], g.txt);
    }
    if(ch[0] == 4) return mhc_table(q[M], q[R] ? q[R] : q[L], q[W], q[V], q[T]);
    if(ch[0] == 5) {
        if(!q[W] && q[V] && q[R]) q[W] = sm_div(q[V], q[R]);
        return mhc_ring(q[M], hg ? &g : NULL, hb ? &b : NULL, q[W], q[R], dep, q[T]);
    }
    if(ch[0] == 2) q[L] = 0;
    if(hb && !hg) return fail("Missing Value", "Fill in the first string's angle", 3);
    cx mg = c_mul(q[M], G_());
    /* the angle: from T, or from l and r, or from l (r) and omega */
    if(!hg && !hb) {
        head("The angle");
        double c = NAN;
        if(q[T]) {
            cx k = sm_div(mg, q[T]);
            snprintf(t, sizeof t, "Vertically: %s cos " THETA " = mg", F1); fl(t);
            fwd(R0 "cos " THETA " = " R1 "g", q[T], q[M]);
            fw("cos " THETA " = " R0, gd((k)));
            c = fval(gf(k));
            g.c = k; g.s = rt((sm_less(c_int(1), c_mul(k, k))));
        }
        else if(q[L] && q[R]) { g.s = sm_div(q[R], q[L]); g.c = rt((sm_less(c_int(1), c_mul(g.s, g.s)))); fwd("sin " THETA " = r\xb9l = " R0, g.s); c = fval(g.c); }
        else if(q[L] && q[W]) {
            g.c = sm_div(G_(), c_mul(q[L], c_mul(q[W], q[W]))); g.s = rt((sm_less(c_int(1), c_mul(g.c, g.c))));
            fl("Vertically: T cos " THETA " = mg"); fl("Towards the centre: T sin " THETA " = mr" OMEGA SQ ", r = l sin " THETA ", so T = ml" OMEGA SQ);
            fw("cos " THETA " = g\xb9(l" OMEGA SQ ") = " R0, gd((g.c)));
            c = fval(gf(g.c));
        }
        else if(q[R] && (q[W] || q[V])) {
            cx w2 = q[W] ? c_mul(q[R], c_mul(q[W], q[W])) : mul_div(q[V], q[V], q[R]);
            g.t = sm_div(w2, G_());
            linef("Vertically: %s cos " THETA " = mg", F1);
            snprintf(t, sizeof t, "Towards the centre: %s sin " THETA " = %s", F1, q[W] ? "mr" OMEGA SQ : "mv" SQ "\xb9r"); fl(t);
            fw("Divide: tan " THETA " = " R0, gd((g.t)));
            cx h = rt((sm_add(c_int(1), c_mul(g.t, g.t))));
            g.s = sm_div(g.t, h); g.c = sm_div(c_int(1), h);
            c = fval(gf(g.c));
        }
        else return fail("Missing Value", "Fill in the angle, or the\ntension, or the length and " OMEGA, 3);
        if(isfinite(c)) {
            if(c > 1 || c < -1) return fail("Math ERROR", q[T] ? "The string must hold the weight:\ncheck T and m" : "Too slow: the string would\nhang straight down", q[T] ? 7 : 4);
            double d = dg(acos(c));
            fwd(THETA " = " R0 DEG, c_flt(d));
            ans_num(THETA "=", d, DEG);
            snprintf(g.txt, sizeof g.txt, THETA);
            g.s = c_flt(sin(d * M_PI / 180)); g.c = c_flt(c); g.t = c_flt(tan(d * M_PI / 180));
        }
        else { sv(plab("cos " THETA "="), g.c); snprintf(g.txt, sizeof g.txt, THETA); if(!g.t) g.t = sm_div(g.s, g.c); }
        next_part();
    }
    if(!q[R] && q[L]) { q[R] = sm_mul(q[L], g.s); head("Radius"); snprintf(t, sizeof t, "r = l sin %s = " R0, g.txt); fw(t, gd((q[R]))); av("r=", q[R], "m"); next_part(); }
    cx ac = 0;
    if(q[W] && q[R]) ac = c_mul(q[R], c_mul(q[W], q[W]));
    else if(q[V] && q[R]) ac = mul_div(q[V], q[V], q[R]);
    if(hb) {                                /* two strings: AP up at theta, BP down at alpha (to the vertical) */
        if(!ac) { q[W] = c_sym(22); if(!q[R]) q[R] = c_sym(S_R); ac = c_mul(q[R], c_mul(q[W], q[W])); }
        head("Two strings: T above, S below");
        linef("Vertically: T cos %s-S cos %s = mg", g.txt, b.txt);
        snprintf(t, sizeof t, "Towards the centre: T sin %s+S sin %s = mr" OMEGA SQ, g.txt, b.txt); fl(t);
        int sl[2] = { S_F0 + T, S_F0 + T2 };
        slots(nm, 7);
        cx e[2] = { c_sub(mul_sub(c_sym(sl[0]), g.c, c_mul(c_sym(sl[1]), b.c)), mg), c_sub(mul_add(c_sym(sl[0]), g.s, c_mul(c_sym(sl[1]), b.s)), c_mul(q[M], ac)) }, o[2];
        if(q[T]) { e[0] = cas_subst(e[0], sl[0], q[T]); e[1] = cas_subst(e[1], sl[0], q[T]); }
        if(!lsolve(e, 2, sl, 2, o)) return fail("Math ERROR", "The strings can't be in one line", 8);
        fw("T = " R0, gd((o[0]))); fw("S = " R0, gd((o[1])));
        av("T (upper)=", o[0], "N"); av("S (lower)=", o[1], "N");
        double so = fval(gf(o[1]));
        if(isfinite(so)) { fl(so > 0 ? "S > 0, so both strings are taut" : "S is not more than 0: the lower string would be slack"); if(so <= 0) answer_p("The lower string is slack"); return true; }
        fl("Both strings are taut when S > 0");
        cx k = root1(o[1], c_type(q[W]) == C_SYM ? c_kind(q[W]) : 22);
        if(k && c_type(q[W]) == C_SYM) { fw("S > 0 when " OMEGA SQ " > " R0, sm_mul(k, k)); sv(plab("Taut: " OMEGA "\xe5\xc2>"), sm_mul(k, k)); }
        cas_error = 0;
        return true;
    }
    bool fT = !q[T];
    head(str ? "Forces on the particle" : "Forces: weight and contact force");
    linef("Vertically: %s cos %s = mg", F1, g.txt);
    if(fT) { q[T] = sm_div(mg, g.c); snprintf(t, sizeof t, "%s = " R0, F1); fw(t, gd((q[T]))); }
    snprintf(t, sizeof t, "Towards the centre: %s sin %s = %s", F1, g.txt, q[V] && !q[W] ? "mv" SQ "\xb9r" : "mr" OMEGA SQ); fl(t);
    cx t1 = sm(g.t ? g.t : c_div(g.s, g.c));
    if(q[R]) fw(R0 TMS R1 " = " R2 TMS R3 TMS OMEGA SQ, gd((q[T])), dn(g.s), dn(q[M]), gd((q[R])));
    if(fT) av(str ? "Tension=" : "Contact force=", q[T], "N");
    if(!q[W] && q[V] && q[R]) { q[W] = sm_div(q[V], q[R]); }
    if(!q[W] && q[R]) { q[W] = rt((sm_div(c_mul(G_(), t1), q[R]))); fw(OMEGA " = " R0, gd((q[W]))); av(OMEGA "=", q[W], "rad/s"); }
    if(!q[R] && q[W]) { q[R] = sm_div(c_mul(G_(), t1), c_mul(q[W], q[W])); fw("r = " R0, gd((q[R]))); av("r=", q[R], "m"); }
    if(!q[R] && q[V]) { q[R] = sm_div(c_mul(q[V], q[V]), c_mul(G_(), t1)); fw("r = v" SQ "\xb9(g tan " THETA ") = " R0, gd((q[R]))); av("r=", q[R], "m"); q[W] = sm_div(q[V], q[R]); }
    if(!q[W] || !q[R]) return true;
    part_head("Speed, energy and period");
    cx v = q[V] ? q[V] : sm_mul(q[R], q[W]), K = sm(kin(q[M], v)), P = sm_div(c_times(2, Pi()), q[W]);
    fw("v = r" OMEGA " = " R0, gd((v)));
    fw("KE = " HALF "mv" SQ " = " R0, gd((K)));
    fw("Period = 2" PIC "\xb9" OMEGA " = " R0, gd((P)));
    av("v=", v, "m/s"); av("KE=", K, "J"); av("Period=", P, "s");
    turns_min(q[W]);
    return !cas_error;
}

/* the vertical circle: 0 moves on, 1 m, 2 r, 3 starts, 4 its value, 5 u, 6 at angle, 7 force there, 8 difference, 9 g */
static bool t_mvc(A, uint8_t const *ch)
{
    bool ok = true;
    int kind = ch[0], st = ch[3];           /* 0 string or inside a bowl, 1 wire or rod, 2 outside a sphere */
    cx m = fe(a, 1, &ok), r = fe(a, 2, &ok), u = fe(a, 5, &ok), R1_ = fe(a, 7, &ok), df = fe(a, 8, &ok), h = 0;
    ang_t s0, th;
    char t[200], nm[8];
    bool hs = false, hth = ang_of(a, 6, THETA, &th, &ok);
    cx fH = fe(a, 11, &ok);
    bool top = kind == 2 || ch[10] == 3;    /* the angle is from the upward vertical */
    if(hth && ch[10] && ch[10] < 3) {                     /* asked from the horizontal: its sin and cos change places */
        cx s_ = th.s;
        th.s = th.c; th.c = ch[10] == 2 ? c_neg(s_) : s_;
        th.t = 0;
        if(th.num) { double d = ch[10] == 2 ? 90 + fval(th.th) : 90 - fval(th.th); char b[20]; num(d, 6, b, sizeof b); snprintf(th.txt, sizeof th.txt, "%s" DEG, b); }
    }
    if(st == 5) h = fe(a, 4, &ok); else if(st && st != 6) hs = ang_of(a, 4, AL, &s0, &ok);
    g_of(a[9], 9, &ok);
    if(!ok) return false;
    if(!m) m = c_sym(12);
    if(!r) r = c_sym(S_R);
    if(st == 5 ? !h : (st > 0 && st != 4 && st != 6) && !hs) return fail("Missing Value", "Fill in where it starts", 4);
    if(!u) u = st == 5 || st == 1 ? c_int(0) : c_sym(20);
    strcpy(nm, kind == 0 ? "R" : "R");
    /* cos of the start's angle from the downward vertical */
    cx c0 = st == 0 ? c_int(1) : st == 1 ? s0.c : st == 2 ? s0.s : st == 3 ? c_neg(s0.s) : st == 4 ? c_int(-1) : st == 6 ? c_int(0) : 0;
    cx g_ = G_(), h0 = h ? h : sm_mul(r, c_sub(c_int(1), c0)), C = c_sym(S_F0);
    if(top) C = c_neg(C);
    cx hP = c_mul(r, c_sub(c_int(1), C));
    static char const *const sn[] = { "cos " THETA };
    slots(sn, 1);
    cx v2 = xp((mul_add(u, u, c_mul(c_times(2, g_), c_sub(h0, hP)))));
    head("Speed at P: energy is conserved");
    fl(top ? THETA ": between OP and the upward vertical" : THETA ": between OP and the downward vertical");
    fw("At the start: height above the lowest point = " R0 ", PE = mg" TMS R0, h0);
    fl(top ? "At P: height = r(1+cos " THETA ")" : "At P: height = r(1-cos " THETA ")");
    fw(HALF TMS R0 TMS R1 "+" R0 "g" TMS R2 " = " HALF TMS R0 "v" SQ "+" R0 "g" TMS R3, dn(m), sq(u), dn(h0), c_mul(r, c_sub(c_int(1), C)));
    fw("v" SQ " = " R0, v2);
    fa(plab("v\xe5\xc2="), R0, v2);
    next_part();
    /* towards O: R - mg cos = m v^2 / r (outside: mg cos up - R ...) */
    cx cen = mul_div(m, v2, r), Rf = xp((kind == 2 ? c_sub(c_neg(mul_mul(m, g_, C)), cen) : mul_add(c_mul(m, g_), C, cen)));
    head(kind == 0 ? "Force on P: towards the centre" : kind == 2 ? "Force on P from the surface" : "Force on P from the wire: towards the centre");
    if(kind == 2) { fl("Towards the centre: weight's part-R = mv" SQ "\xb9r"); fwd(R0 "g cos " THETA "-R = " FRA(R0 "v" SQ, R1), m, r); }
    else { fl(top ? "F=ma towards O: R+mg cos " THETA " = mv" SQ "\xb9r" : "F=ma towards O: R-mg cos " THETA " = mv" SQ "\xb9r"); fw(top ? "R+" R0 "g cos " THETA " = " FRA(R0, R1) "(" R2 ")" : "R-" R0 "g cos " THETA " = " FRA(R0, R1) "(" R2 ")", dn(m), dn(r), v2); }
    fw("R = " R0, Rf);
    fa(plab("R (or T)="), R0, Rf);
    cx cP = 0;
    if(ch[12]) {                            /* the vertical part of its acceleration: v^2/r inwards, g sin along the circle */
        part_head("Acceleration, downwards");
        cx y = c_sym(S_F0), s2_ = c_sub(c_int(1), c_mul(y, y)), ai = c_div(v2, r), dw = xp(mul_add(top ? ai : c_neg(ai), y, c_mul(g_, s2_)));
        fw("Towards O: v" SQ "\xb9r = " R0, xp(ai));
        fl("Along the circle: mg sin " THETA " = ma, so g sin " THETA);
        fl(top ? "Down: (v" SQ "\xb9r)cos " THETA "+g sin " THETA TMS "sin " THETA : "Down: g sin " THETA TMS "sin " THETA "-(v" SQ "\xb9r)cos " THETA);
        fl("sin" SQ THETA " = 1-cos" SQ THETA);
        fw("a = " R0, dw);
        fa(plab("Down: a="), R0, dw);
        cx dd = cas_diff(dw, S_F0), c1 = dd ? lin1(dd, S_F0) : 0;
        double cd = c1 ? fval(gf(c1)) : NAN;
        if(isfinite(cd) && fabs(cd) <= 1) {
            part_head("When that is greatest");
            fw("Differentiate by cos " THETA ": " R0 " = 0", xp(dd));
            fw("cos " THETA " = " R0, c1);
            cx am = sm_at(dw, S_F0, c1), Rm = sm_at(Rf, S_F0, c1);
            fw("a = " R0 ", R = " R1, am, Rm);
            fa(plab("cos " THETA "="), R0 " there", c1);
            sv(plab("Greatest a="), am);
            fa(plab("Force there="), R0 " N", Rm);
        }
        cas_error = 0;
    }
    if(hth && R1_ && c_type(u) == C_SYM && !c_free_of(Rf, c_kind(u))) {     /* the force at that angle is known: the start speed */
        int s = c_kind(u);
        part_head("The start speed, from the force there");
        cx RR = sm_at(Rf, S_F0, th.c);
        fwd("cos " THETA " = " R0 ", R = " R1, th.c, R1_);
        fw(R0 " = " R1, RR, dn(R1_));
        cx u2 = lin1(sm_less(cas_subst(RR, s, c_sqrt(c_sym(S_F0 + 1))), R1_), S_F0 + 1);
        if(!u2 || cas_error || (isnumv(gf(u2)) && fval(gf(u2)) < 0)) return fail("Math ERROR", "No start speed gives that", 7);
        fw(R0 SQ " = " R1, u, u2);
        cx r_ = rt(u2);
        fw(R0 " = " R1, u, r_);
        fa(plab(""), R0 "=" R1, u, r_);
        if(isnumv(gf(r_)) && !isnumv(r_)) av("u=", gf(r_), "m/s");
        return !cas_error;
    }
    if(hth) {
        next_part();
        headf("When " THETA " = %s", th.txt);
        cx vv = sm_at(v2, S_F0, th.c), RR = sm_at(Rf, S_F0, th.c);
        if(isnumv(gf(vv)) && fval(gf(vv)) < 0) return fail("Math ERROR", "It does not get that high", 6);
        fw("v" SQ " = " R0 ", R = " R1, gd((vv)), gd((RR)));
        if(isnumv(gf(vv))) av("v=", c_sqrt(gf(vv)), "m/s"); else sv(plab("v\xe5\xc2="), vv);
        av("R=", RR, "N");
        cx ta = sm_mul(g_, th.s);
        fw("Along the circle: mg sin " THETA " = ma, a = g sin " THETA " = " R0, gd(ta));
        av("Acceleration along it=", ta, "m/s\xe5\xc2");
        cx om = rt(c_div(vv, c_mul(r, r)));
        fw("Angular speed = v\xb9r = " R0, gd(om));
        av("Angular speed=", om, "rad/s");
        if(fH && !R1_ && isnumv(gf(vv)) && isnumv(th.c)) { double cc = top ? -fval(th.c) : fval(th.c); return mvc_fall(r, fH, cc, fval(gf(vv)), isnumv(h0) && fval(h0) > fval(r) * (1 - cc)); }
    }
    if(R1_ || df) {
        next_part();
        cx e;
        if(df) {
            head("Difference of the two forces");
            cx Rs = sm_add(mul_mul(m, g_, c0 ? c0 : c_int(1)), mul_div(m, c_mul(u, u), r));
            fw("At the start: R = " R0, Rs);
            e = c_sub(c_sub(Rf, Rs), cas_subst(df, 23, c_sym(S_X)));
            fw("(" R0 ")-(" R1 ") = " R2, Rf, Rs, df);
        }
        else { head("Where the force has that size"); e = c_sub(Rf, R1_); fw(R0 " = " R1, Rf, R1_); }
        cP = lin1(e, S_F0);
        if(!cP) return fail("Math ERROR", "No answer: check the values", df ? 8 : 7);
        fw("cos " THETA " = " R0, cP);
        double d = fval(gf(cP));
        if(isfinite(d) && fabs(d) > 1) return fail("Math ERROR", "cos " THETA " would be more than 1:\nit never has that force", df ? 8 : 7);
        sv(plab("cos " THETA "="), cP);
        if(isfinite(d)) {
            double q = dg(acos(d));
            fwd(top ? THETA " = " R0 DEG : THETA " = " R0 DEG ", and " R1 DEG " to the horizontal", c_flt(q), c_flt(fabs(90 - q)));
            ans_num(THETA "=", q, DEG);
            if(!top) ans_num("to the horizontal=", fabs(90 - q), DEG);
        }
        cx hh = sm_mul(r, top ? c_add(c_int(1), cP) : c_sub(c_int(1), cP));
        fw(top ? "Height above the lowest point = r+r" TMS R0 " = " R1 : "Height above the lowest point = r-r" TMS R0 " = " R1, cP, hh);
        sv(plab("Height above the lowest="), hh);
        if(fH && isfinite(d)) {
            double v2n = fval(gf(cas_subst(v2, S_F0, cP)));
            if(!(v2n >= 0)) return fail("Missing Value", "Numbers are needed after it\nbreaks", 11);
            return mvc_fall(r, fH, top ? -d : d, v2n, isnumv(h0) && fval(h0) > fval(r) * (top ? 1 + d : 1 - d));
        }
    }
    /* round the whole circle; leaving it */
    if(kind < 2 && !(st == 3 && kind == 0) && !ch[12]) {
        part_head("To go right round");
        cx c_top = c_int(top ? 1 : -1), tp = sm_at(kind == 0 ? Rf : v2, S_F0, c_top);
        linef("At the top cos " THETA " = %d, and %s", top ? 1 : -1, kind == 0 ? "R " GE " 0" : "v" SQ " > 0");
        fw(R0 " " GE " 0", tp);
        int s = h && c_type(h) == C_SYM ? c_kind(h) : c_type(u) == C_SYM ? c_kind(u) : -1;
        if(s >= 0) {
            cx k = h ? lin1(tp, s) : 0;
            if(!h) { cx W = cas_subst(tp, s, c_sqrt(c_sym(S_F0 + 1))); k = lin1(W, S_F0 + 1); }
            if(k && !cas_error) { fw(h ? R0 " " GE " " R1 : R0 SQ " " GE " " R1, c_sym(s), k); fa(plab("Right round: "), h ? R0 " " GE " " R1 : R0 SQ " " GE " " R1, c_sym(s), k); }
            cas_error = 0;
        }
        else {
            double tv = fval(gf(tp)), vt = fval(gf(sm_at(v2, S_F0, c_top)));
            if(isfinite(tv)) {
                bool all = tv >= -1e-9 && vt >= -1e-9;
                fl(all ? "It is, so it goes right round" : "It is not, so it does not go right round");
                answer_p(all ? "It goes right round" : "It does not go right round");
            }
        }
        if(kind == 0 && !cas_error) {
            cx cl = lin1(Rf, S_F0);
            double d = cl ? fval(gf(cl)) : NAN;
            if(isfinite(d) && fabs(d) < 1 && (top ? d > 0 : d < 0)) {
                part_head("It leaves the circle when R=0");
                fw("cos " THETA " = " R0, gd((cl)));
                fw("Height = " R0, gd(c_mul(r, c_sub(c_int(1), top ? c_neg(cl) : cl))));
                ans_num("Leaves at " THETA "=", dg(acos(d)), DEG);
                av("at height=", c_mul(r, c_sub(c_int(1), top ? c_neg(cl) : cl)), "m");
            }
            cas_error = 0;
        }
    }
    if(kind == 2 && !cas_error) {
        part_head("It leaves the surface when R=0");
        cx cl = lin1(Rf, S_F0);
        if(cl) { cx up = cl; fw("cos " THETA " = " R0, up); sv(plab("Leaves: cos " THETA "="), up); double d = fval(gf(up)); if(isfinite(d) && fabs(d) <= 1) ans_num(THETA " (from the top)=", dg(acos(d)), DEG); }
        cas_error = 0;
    }
    if(st == 3 && kind == 0 && !cas_error) {   /* a bowl with its rim above the centre: it comes out and must not fall back in */
        part_head("Out of the bowl, not back into it");
        cx wd = sm_mul(c_times(2, r), s0.c);
        fw("The rim is as high as the start, so P leaves it with speed " R0, u);
        linef("Its direction is at right angles to the radius: 90" DEG "-%s to the horizontal", s0.txt);
        snprintf(t, sizeof t, "Width of the rim = 2r cos %s = " R0, s0.txt);
        fw(t, wd);
        cx T = sm_div(c_times(2, c_mul(u, s0.c)), g_), X = sm_mul(c_mul(u, s0.s), T);
        snprintf(t, sizeof t, "Back at that height: 0 = " R0 " cos %s" TMS "t-" HALF "gt" SQ, s0.txt);
        fw(t, u);
        fw("t = " R0, T);
        snprintf(t, sizeof t, "Distance across = " R0 " sin %s" TMS "t = " R1, s0.txt);
        fw(t, u, X);
        fl("It must be wider than the rim:");
        fw(R0 " > " R1, X, wd);
        cx lim = sm_div(c_mul(g_, r), s0.s);
        fw(R0 SQ " > " R1, u, lim);
        fa(plab(""), R0 SQ " > " R1, u, lim);
    }
    return !cas_error;
}
