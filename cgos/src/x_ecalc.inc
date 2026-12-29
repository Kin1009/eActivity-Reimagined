/* EDXCALC: Edexcel A-level calculus. Solve a Question's calculus types as Pearson's mark schemes want them, with the
   givens its papers print (a given dy/dx, a second line, a point instead of t, a letter to find): part of x_solve.c
   (its rows, parts and commands), kept apart because only Edexcel sees it. The other boards' types are untouched.
   Their forms are x_eqx.c's eforms[]. Calculus is in radians whatever the setting (xs_radians). */

#define PI "\xe6\x4f"
extern bool cas_show_tidy;                       /* cas_show.c: e^(-kt), not 1/e^(kt) */
static bool e_deg_note;                         /* the setting was not radians and the question has a sin, cos, tan */
bool xs_radians(int t)
{
    if(!board()->edx) return false;
    return t == XS_STAT || t == XS_TANGENT || t == XS_AREA || t == XS_PFRAC || t == XS_PARTS || t == XS_SUBST || t == XS_PARAM
        || t == XS_IMPLICIT || t == XS_ROOT || t == XS_DE || t == XS_RATES || t == XS_BINOM;
}
static void radians_line(void) { if(e_deg_note) line("Calculus: angles in radians", false); e_deg_note = false; }

//--- Letters ---------------------------------------------------------------------------------

/* the letter to work in: x, else the one in the question (t, r, h... before a constant's A, B, k) */
static int e_var(cx f)
{
    static int8_t const order[] = { S_X, S_THETA, 19, S_R, 17, 7, 21, 13, 15, 18, 20, 22, 25, 24 };
    for(unsigned i = 0; i < sizeof order; i++) if(!c_free_of(f, order[i])) return order[i];
    int s = cas_main_symbol(f);
    return s < 0 ? S_X : s;
}
/* another letter in f (a constant to find or to keep), or -1 */
static int e_other(cx f, int v)
{
    for(int s = 0; s < S_PI; s++) if(s != v && !c_free_of(f, s)) return s;
    return !c_free_of(f, S_N) && v != S_N ? S_N : -1;
}
static char const *vname(int v)                 /* as shown */
{
    static char b[2][3];
    static int k;
    if(v == S_X) return "x";
    if(v == S_THETA) return THETA;
    if(v == S_R) return "r";
    k ^= 1;
    b[k][0] = (char)(v < 26 ? 'a' + v : 'n'); b[k][1] = 0;
    return b[k];
}
/* a tree as the commands read it: its letters as typed, always Standard */
static bool ascii_of(cx v, char *out, int size)
{
    bool low = cas_show_lower, (*ix)(void) = cas_index_on;
    cas_show_lower = false;
    cas_index_on = NULL;
    expr_t *e = m2_new(NULL, 0, false);
    if(e) { cas_show(v, e); m2_to_ascii(e, out, size); m2_free(e); }
    cas_index_on = ix;
    cas_show_lower = low;
    return e != NULL;
}
/* a Working or answer row: text, a value, text... %k marks, as cas_work_text's */
static void work1(char const *txt, cx const *ref, int n) { cas_work_text("", txt, ref, n); }
#define WK(txt, ...) work1(txt, (cx[]){ __VA_ARGS__ }, sizeof((cx[]){ __VA_ARGS__ }) / sizeof(cx))
double ev1(cx f, int v, double x) { return (ev_at)(f, v, x, -1, 0); }
#define at(f, v, x) ev1(f, v, x)
static cx eq0(cx f) { return c_rel(R_EQ, f, c_int(0)); }
static bool zero(cx f) { cx s = cas_simplify(cas_expand(f)); return !cas_error && c_is(s, 0); }

//--- Roots -----------------------------------------------------------------------------------

/* a fraction p/q (q <= 12) within 0.02 of z that is exactly a root of f, or 0 */
static cx near_exact(cx f, int v, double z)
{
    int e0 = cas_error;
    for(int q = 1; q <= 12; q++) {
        double p = round(z * q), d = p / q;
        if(fabs(d - z) > 0.02 || fabs(p) > 1e6) continue;
        double y = at(f, v, d);
        if(!isfinite(y) || fabs(y) > 1e-9) continue;
        cx r = c_rat((int64_t)p, q), s = simp_sub(f, v, r);
        if(!cas_error && c_is(s, 0)) return r;
        cas_error = e0;
    }
    return 0;
}
/* every root of f from lo to hi in order: the CAS's exact ones, and any its exact methods leave out found by sign
   changes (decimals; *some_dec says so). lo > hi: no range given (*turn: a sin, cos, tan: one turn from 0) */
static int e_roots(cx f, int v, double lo, double hi, cx *out, int max, bool *some_dec, bool *turn)
{
    bool trig = cas_has_trig(f, v), given = lo <= hi;
    int n = 0, e0 = cas_error, nw = cas_work_n();
    *some_dec = false;
    *turn = trig && !given;
    if(!given) { lo = trig ? 0 : -60; hi = trig ? 2 * DM_PI : 60; }
    cx L = c_flt(lo), H = c_flt(hi), r = 0;
    { int64_t k = (int64_t)round(lo); if(fabs(lo - k) < 1e-12) L = c_int(k); k = (int64_t)round(hi); if(fabs(hi - k) < 1e-12) H = c_int(k); }
    if(trig && !given) H = c_times(2, c_sym(S_PI));
    r = trig ? cas_trigsolve(eq0(f), v, L, H, c_sym(S_PI)) : cas_solve(eq0(f), v);
    if(cas_error || !r) { cas_error = e0; r = 0; }
    cas_work_trim(nw);
    double x[24];
    int m = r ? c_type(r) == C_LIST ? c_n(r) : 1 : 0;
    for(int i = 0; i < m && n < max; i++) {
        cx q = c_type(r) == C_LIST ? c_arg(r, i) : r;
        if(c_type(q) == C_REL) q = c_arg(q, 1);
        double d = c_free_of(q, S_I) ? cas_eval(q, NULL) : NAN;
        if(!isfinite(d) || ((given || trig) && (d < lo - 1e-9 || d > hi + 1e-9))) continue;
        double fv = at(f, v, d);
        if(!isfinite(fv)) { double a = at(f, v, d + 1e-7), b = at(f, v, d - 1e-7); if(!(fabs(a) < 1e-3 || fabs(b) < 1e-3)) continue; }
        int j = n;
        while(j > 0 && x[j - 1] > d) { x[j] = x[j - 1]; out[j] = out[j - 1]; j--; }
        x[j] = d; out[j] = q; n++;
    }
    double p = NAN, px = lo;
    for(int i = 0; i <= 6000; i++) {
        double t = lo + (hi - lo) * i / 6000, y = at(f, v, t);
        if(isfinite(y) && isfinite(p) && p != 0 && (y == 0 || (y < 0) != (p < 0))) {
            double l = px, h = t, lv = p;
            for(int k = 0; k < 60; k++) { double c = (l + h) / 2, cv = at(f, v, c); if((cv < 0) == (lv < 0) && cv != 0) { l = c; lv = cv; } else h = c; }
            double z = (l + h) / 2, step = (hi - lo) / 6000;
            bool pole = fabs(at(f, v, z + 1e-9 * (1 + fabs(z)))) > 10 * (fabs(p) + fabs(y)) + 1e3, have = pole;
            for(int j = 0; j < n; j++) if(fabs(x[j] - z) < 1e-6 * (1 + fabs(z)) || fabs(x[j] - z) < step * 1e-3) have = true;
            if(!have && n < max) {
                cx ex = near_exact(f, v, z);
                if(ex) z = cas_eval(ex, NULL);
                for(int j = 0; j < n; j++) if(fabs(x[j] - z) < 1e-9) have = true;
                if(have) { if(isfinite(y)) { p = y; px = t; } continue; }
                int j = n;
                while(j > 0 && x[j - 1] > z) { x[j] = x[j - 1]; out[j] = out[j - 1]; j--; }
                x[j] = z; out[j] = ex ? ex : c_flt(z); n++;
                if(!ex) *some_dec = true;
            }
        }
        /* touching 0 without crossing it (a tangent): only where a whole number or fraction is exactly a root */
        else if(isfinite(y) && isfinite(p) && fabs(y) < 1e-3 * (1 + fabs(t))) {
            cx ex = near_exact(f, v, t);
            bool have = !ex;
            for(int j = 0; j < n && !have; j++) if(fabs(x[j] - cas_eval(ex, NULL)) < 1e-9) have = true;
            if(!have && n < max) {
                double z = cas_eval(ex, NULL);
                int j = n;
                while(j > 0 && x[j - 1] > z) { x[j] = x[j - 1]; out[j] = out[j - 1]; j--; }
                x[j] = z; out[j] = ex; n++;
            }
        }
        if(isfinite(y)) { p = y; px = t; } else p = NAN;
    }
    cas_error = e0;
    return n;
}
/* cube roots and the like of numbers side by side (the CAS keeps a root of 1050 as four): better as a decimal */
static int odd_roots(cx a)
{
    int64_t p, q;
    int n = c_type(a) == C_POW && c_type(c_arg(a, 0)) == C_NUM && c_rational(c_arg(a, 1), &p, &q) && q > 2;
    for(int i = 0; i < c_n(a); i++) n += odd_roots(c_arg(a, i));
    return n;
}
/* "x = -1 or x = 4" into t with refs from r0 */
static int or_text(char *t, int size, char const *name, int n, int r0)
{
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < n && k < size - 16; i++) k += snprintf(t + k, size - k, "%s%s = \x06%c", i ? " or " : "", name, '0' + r0 + i);
    return k;
}
/* the solution of rel in v as an answer row: "Decreasing: x<-1 or x>4"; false when it cannot be written */
static bool ineq_row(char const *l, cx rel, int v)
{
    bool all = false;
    int e0 = cas_error, nw = cas_work_n();
    cx r = cas_has_trig(rel, v) ? 0 : cas_solve_ineq(rel, v, &all);
    cas_work_trim(nw);
    if(cas_error || (!r && !all)) { cas_error = e0; return false; }
    if(!all && c_type(r) == C_LIST && !c_n(r)) return true;
    if(!all && odd_roots(r) > 1) r = cas_to_decimal(r);
    expr_t *e = text_row(l);
    if(!e) return true;
    cursor_t c = { e, e->n };
    if(all) { m2_insert_string(&c, "every "); m2_insert_string(&c, vname(v)); }
    bool low = cas_show_lower;
    cas_show_lower = true;
    for(int i = 0; !all && i < (c_type(r) == C_LIST ? c_n(r) : 1); i++) {
        expr_t *q = m2_new(NULL, 0, false);
        if(!q) break;
        cas_show(c_type(r) == C_LIST ? c_arg(r, i) : r, q);
        if(i) m2_insert_string(&c, " or ");
        m2_insert_expr(&c, q);
        m2_free(q);
    }
    cas_show_lower = low;
    expr_t *w = m2_copy(e, NULL, 0);
    if(w) xsi_row(w, false);
    S->shown(NULL, e);
    return true;
}
/* v itself, or its decimal when the exact form is long (9+8sin(cos⁻¹(3/4))-6cos⁻¹(3/4)) */
static cx short_of(cx v)
{
    if(!v || !isfinite(cas_eval(v, NULL))) return v;
    char t[200];
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return v;
    cas_show(v, e);
    m2_to_linear(e, t, sizeof t);
    m2_free(e);
    return strlen(t) > 22 || odd_roots(v) > 1 ? c_flt(cas_eval(v, NULL)) : v;
}
/* a decimal beside an exact value too long to copy: "x = 14.0" to the accuracy asked, else 3 s.f. */
static void dec_txt(double d, char *out, int size)
{
    int was = xs_acc;
    if(!xs_acc) xs_acc = 1;
    fmt_acc(d, out, size);
    xs_acc = was;
}

//--- Differentiate ---------------------------------------------------------------------------

/* part: dy/dx of a[0], its rules in the Working. The derivative (valid until the next command) */
static cx e_diff(char const *f, int *v, char const *name)
{
    if(!cas_ready()) return 0;
    bool ok = true;
    cx F = parse(f, 0, &ok);
    if(!ok) return 0;
    *v = e_var(F);
    char c[300], vs[12], l[24];
    ascii_of(c_sym(*v), vs, sizeof vs);
    snprintf(c, sizeof c, *v == S_X ? "diff(%s)" : "diff(%s,%s)", f, *v == S_THETA ? "theta" : vs);
    if(!cmd(c, 0)) return 0;
    head("Differentiate");
    radians_line();
    put_rows(0, cmd_n);
    if(*v == S_X) snprintf(l, sizeof l, "%s", name);
    else snprintf(l, sizeof l, "f'(%s)=", vname(*v));       /* not dy/dx: the question has its own letters */
    work_answer(l);
    cx d = cas_last;
    put_answer(lab(l), NULL, 0);
    cmd_free();
    part++;
    return d;
}

/* D = 0 rearranged to v = target ("show that the maximum occurs when t = 26/(1+ln(t+1)) - 1"): the top of D is linear
   in v once its one ln or e^ is a letter; false (nothing written) when it is not, or the target does not follow */
static cx swap_fn(cx a, int v, cx *u, cx with)
{
    bool fn = (c_type(a) == C_FN || (c_type(a) == C_POW && c_type(c_arg(a, 0)) == C_SYM && c_kind(c_arg(a, 0)) == S_E)) && !c_free_of(a, v);
    if(fn) { if(!*u) *u = a; return c_cmp(*u, a) ? a : with; }
    int n = c_n(a);
    if(!n || (c_type(a) != C_ADD && c_type(a) != C_MUL && c_type(a) != C_POW)) return a;
    cx r = c_type(a) == C_ADD ? c_int(0) : c_int(1);
    if(c_type(a) == C_POW) return c_pow(swap_fn(c_arg(a, 0), v, u, with), c_arg(a, 1));
    for(int i = 0; i < n; i++) { cx t = swap_fn(c_arg(a, i), v, u, with); r = c_type(a) == C_ADD ? c_add(r, t) : c_mul(r, t); }
    return r;
}
static bool rearrange_to(cx N, int v, cx target)
{
    int nw = cas_work_n(), e0 = cas_error;
    cx u = 0, Q = c_sym(S_K1), co[2];
    cx M = cas_expand(swap_fn(cas_expand(N), v, &u, Q));
    if(cas_error || !u || cas_poly(M, v, co, 1) != 1) goto no;
    if(!c_free_of(M, v) && !c_free_of(cas_subst(M, S_K1, c_int(2)), v) && c_is(co[1], 0)) goto no;
    {
        /* whole numbers, x's bracket with a positive lead */
        cx A1 = cas_simplify(co[1]), B1 = cas_simplify(c_neg(co[0]));
        cx one = cas_factor(A1);
        (void)one;
        cx k = c_int(1);
        cx lead = cas_simplify(cas_diff(A1, S_K1));
        int64_t p, q;
        if(!cas_error && c_rational(lead, &p, &q) && p) k = c_rat(q, p);
        A1 = cas_expand(c_mul(A1, k)); B1 = cas_expand(c_mul(B1, k));
        { cx c0 = simp_sub(B1, S_K1, c_int(0)), c1 = cas_simplify(cas_diff(B1, S_K1)), c2 = simp_sub(A1, S_K1, c_int(0));
          int64_t d = 1, p1, q1;
          cx cs[3] = { c0, c1, c2 };
          for(int i = 0; i < 3; i++) if(!cas_error && c_rational(cs[i], &p1, &q1) && d % q1) d *= q1;
          if(d > 1 && d < 1000) { A1 = cas_expand(c_mul(A1, c_int(d))); B1 = cas_expand(c_mul(B1, c_int(d))); } }
        cx A2 = cas_subst(A1, S_K1, u), B2 = cas_subst(B1, S_K1, u), res = c_div(B2, A2), V = c_sym(v);
        if(cas_error) goto no;
        int same = 0;
        for(int i = 1; i <= 40; i++) {
            double x = 0.31 * i - 2.3, a = at(res, v, x), b = at(target, v, x);
            if(!isfinite(a) || !isfinite(b)) continue;
            if(fabs(a - b) > 1e-8 * (1 + fabs(a))) goto no;
            same++;
        }
        if(same < 5) goto no;
        WK("\x06" "0 = 0", N);
        WK("Collect \x06" "0: \x06" "0\xa9(\x06" "1) = \x06" "2", V, A2, B2);
        WK("\x06" "0 = \x01\x06" "1\x02\x06" "2\x03", V, B2, A2);
        WK("\x06" "0 = \x06" "1, as asked", V, target);
        return true;
    }
no:
    cas_error = e0;
    cas_work_trim(nw);
    return false;
}

//--- Stationary Points -----------------------------------------------------------------------

/* a: Curve, From, To, Stationary at, Show it is; ch[1] what is typed (y, dy/dx), ch[6] small angles */
static bool e_stat(A, uint8_t const *ch)
{
    if(!a[2][0] != !a[3][0]) return fail("Missing Value", "Fill in both From and To, or neither", a[2][0] ? 3 : 2);
    cx miss = 0;
    bool fits = false;
    double lo = 1, hi = 0;
    if(a[2][0] && (!value_of(a[2], &lo, 2, "A number") || !value_of(a[3], &hi, 3, "A number"))) return false;
    if(a[2][0] && !(lo < hi)) return fail("Range ERROR", "From must be less than To", 2);
    bool given = ch[1] == 1, ok = true;
    int v = S_X;
    cx D = 0, F = 0;
    if(given) {
        if(!cas_ready()) return false;
        D = parse(a[0], 0, &ok);
        if(!ok) return false;
        v = e_var(D);
    }
    else {
        D = e_diff(a[0], &v, "dy/dx=");
        if(!D) return e_title ? false : fail("Math ERROR", NULL, 0);
        F = parse(a[0], 0, &ok);
        if(!ok) return false;
    }
    cx D0 = D;                              /* EDXFIX2: term by term, before it is one fraction */
    D = cas_simplify(D);
    char const *vn = vname(v);
    char d1[24], d2n[32], t[200], hd[60];
    if(v == S_X) { snprintf(d1, sizeof d1, "dy/dx"); snprintf(d2n, sizeof d2n, "d" SQ "y/dx" SQ); }
    else { snprintf(d1, sizeof d1, "f'(%s)", vn); snprintf(d2n, sizeof d2n, "f''(%s)", vn); }
    /* small angles: "alpha is small" */
    if(ch[6] == 1) {
        snprintf(hd, sizeof hd, "Small angles: %s=0", d1);
        head(hd);
        cx P = cas_smallangle(D, v);
        if(!P || cas_error) return fail("Math ERROR", cas_small_why ? cas_small_why : "No small angle form", 0);
        cx r[8];
        bool dec, turn;
        int n = e_roots(P, v, 1, 0, r, 8, &dec, &turn), k = 0;
        if(!n) return fail("Math ERROR", "It is never 0 for a small angle", 0);
        WK("\x06" "0 = 0", P);
        or_text(t, sizeof t, vn, n, 0);
        cas_work_text("", t, r, n);
        for(int i = 1; i < n; i++) if(fabs(cas_eval(r[i], NULL)) < fabs(cas_eval(r[k], NULL))) k = i;
        double z = cas_eval(r[k], NULL);
        char z1[40];
        int was = xs_acc;
        if(!xs_acc) xs_acc = 6;                         /* 3 d.p. */
        fmt_acc(z, z1, sizeof z1);
        snprintf(t, sizeof t, "Small, so %s = %s (%s)", vn, z1, acc_name[xs_acc]);
        xs_acc = was;
        take();
        line(t, false);
        snprintf(t, sizeof t, "%s=", vn);
        val_l(t, r[k]);
        snprintf(t, sizeof t, "%s=%s", vn, z1);
        answer_text(t);
        return true;
    }
    /* a letter from the turning point given: dy/dx = 0 there */
    int k = e_other(D, v);
    if(a[4][0]) {
        cx X0 = parse_num(a[4], 4, &ok);
        if(!ok) return false;
        if(k < 0) return fail("Math ERROR", "No other letter in it to find", 4);
        cx E = simp_sub(D, v, X0), sol = cas_solve(eq0(E), k);
        if(cas_error || !sol || c_type(sol) != C_LIST || !c_n(sol)) return fail("Math ERROR", "No value of the letter does this", 4);
        snprintf(hd, sizeof hd, "Turning point: %s=0 there", d1);
        head(hd);
        snprintf(t, sizeof t, "%s = \x06" "0, %s = 0:", vn, d1);
        cas_work_text("", t, (cx[]){ X0 }, 1);
        WK("\x06" "0 = 0", cas_subst_raw(D, v, X0));
        if(!c_is(c_sub(E, c_sym(k)), 0)) WK("\x06" "0 = 0", E);
        for(int i = 0; i < c_n(sol); i++) {
            cx q = c_arg(sol, i);
            if(c_type(q) == C_REL) q = c_arg(q, 1);
            WK("\x06" "0 = \x06" "1", c_sym(k), q);
        }
        take();
        for(int i = 0; i < c_n(sol); i++) {
            cx q = c_arg(sol, i);
            if(c_type(q) == C_REL) q = c_arg(q, 1);
            snprintf(t, sizeof t, "%s=", vname(k));
            S->value(i ? t : lab(t), q);
        }
        if(c_n(sol) > 1) return true;
        part++;
        cx q = c_arg(sol, 0);
        if(c_type(q) == C_REL) q = c_arg(q, 1);
        D = simp_sub(D, k, q);
        D0 = cas_subst(D0, k, q);
        if(F) F = simp_sub(F, k, q);
        k = e_other(D, v);
        if(cas_error) return fail("Math ERROR", NULL, -1);
    }
    cx N = cas_drop_never0(D, v);
    if(cas_error) { cas_error = 0; N = D; }
    snprintf(hd, sizeof hd, "Stationary points: %s=0", d1);
    if(a[5][0]) {
        cx T = parse(a[5], 5, &ok);
        if(!ok) return false;
        if(!cas_has_letter(T) && isfinite(cas_eval(T, NULL))) {      /* "verify that C has a stationary point at x=1" */
            cx w = simp_sub(D, v, T);
            double d = cas_eval(w, NULL);
            if(cas_error || (!isfinite(d) && k < 0)) return fail("Math ERROR", "Undefined at this value", 5);
            snprintf(t, sizeof t, "Put in %s", vn);
            head(t);
            snprintf(t, sizeof t, "%s = \x06" "0: %s = \x06" "1", vn, d1);
            cas_work_text("", t, (cx[]){ T, cas_subst_raw(D, v, T) }, 2);
            cas_work_mark_asis();
            bool zero = c_is(w, 0) || fabs(d) < 1e-9;
            WK("= \x06" "0", zero ? c_int(0) : w);
            if(isfinite(d)) cas_work(zero ? "0, so it is a stationary point" : "Not 0, so it is not a stationary point", 0);
            take();
            if(zero || isfinite(d)) S->shown(lab(zero ? "Shown: stationary there" : "Not stationary there"), NULL);
            part++;
            goto shown;
        }
        head(hd);
        if(!rearrange_to(N, v, T)) { cas_error = 0; miss = T; goto shown; }      /* never "it is not so": the roots say, below */
        take();
        expr_t *e = text_row(lab(""));
        if(e) { cursor_t c = { e, e->n }; m2_insert_string(&c, "Shown: "); m2_insert_string(&c, vn); m2_insert_string(&c, " as asked"); S->shown(NULL, e); }
        part++;
    }
shown:
    /* another letter stays: when there are stationary points at all (at least one: b²-4ac >= 0) */
    if(k >= 0) {
        cx co[3];
        N = cas_expand(N);
        if(cas_poly(N, v, co, 2) == 2) {
            cx ds = cas_simplify(cas_expand(c_sub(c_mul(co[1], co[1]), c_times(4, c_mul(co[2], co[0])))));
            if(!cas_error && e_other(ds, k) < 0 && !c_free_of(ds, k)) {
                head(hd);
                WK("\x06" "0 = 0", N);
                cas_work("At least one: b" SQ "-4ac\x12" "0", 0);
                WK("(\x06" "0)" "\x04" "2\x03" "-4(\x06" "1)(\x06" "2) \x12 0", co[1], co[2], co[0]);
                WK("\x06" "0 \x12 0", ds);
                take();
                snprintf(t, sizeof t, "(%c) At least one when ", part);
                if(ineq_row(t, c_rel(R_GE, ds, c_int(0)), k)) return true;
            }
        }
        if(!a[5][0]) return fail("Math ERROR", "Another letter: fill in Stationary at", 4);
        return true;
    }
    cx r[8];
    bool dec, turn;
    int n = e_roots(N, v, lo, hi, r, 8, &dec, &turn), m = 0;
    for(int i = 0; i < n; i++) {
        double x = cas_eval(r[i], NULL), h = 1e-4 * (1 + fabs(x));
        if(F && !isfinite(at(F, v, x))) continue;
        if(!isfinite(at(D, v, x)) && at(D, v, x - h) * at(D, v, x + h) > 0) continue;      /* |x-1|+2x at 1: goes up both sides */
        r[m++] = r[i];
        if(miss) fits |= near(at(miss, v, x), x);
    }
    if(miss) return fail("Math ERROR", fits ? "Not shown: it fits the turning\npoint, but no steps were found" : "Not shown: check what is typed,\nit does not fit the turning point", 5);
    n = m;
    for(int i = 0; i < n; i++) if(odd_roots(r[i]) > 1) r[i] = short_of(r[i]);
    if(a[5][0]) snprintf(hd, sizeof hd, "Its value: %s=0", d1);
    head(hd);
    cx Nf = cas_factor(N);
    if(cas_error || !Nf) { cas_error = 0; Nf = N; }
    if(F) xa_calls.clear(D0, v);
    WK("\x06" "0 = 0", Nf);
    if(turn) { snprintf(t, sizeof t, "From 0 to 2" PI " (fill in From, To for more)"); }
    if(!n) {
        cas_work(a[2][0] || turn ? "No roots in the range: no stationary points there" : "No real roots: no stationary points", 0);
        if(turn) cas_work(t, 0);
        take();
        answer_text(lab(a[2][0] || turn ? "None in this range" : "No stationary points"));
    }
    else {
        if(turn) cas_work(t, 0);
        char o[120];
        or_text(o, sizeof o, vn, n, 0);
        cas_work_text("", o, r, n);
        if(dec) cas_work("(decimals: solved numerically)", 0);
        for(int i = 0; i < n; i++) {
            double x = cas_eval(r[i], NULL);
            int64_t p, q;
            char z[40];
            if(c_rational(r[i], &p, &q)) continue;
            dec_txt(x, z, sizeof z);
            snprintf(o, sizeof o, "\x06" "0 = %s (%s)", z, acc_name[xs_acc ? xs_acc : 1]);
            cas_work_text("", o, (cx[]){ r[i] }, 1);
        }
        if(turn) S->shown("Searched 0 to 2" PI ": for more use From, To", NULL);
    }
    cx D2 = cas_quot_tidy(cas_simplify(cas_diff(D, v)), v);
    if(cas_error || !D2) { cas_error = 0; D2 = cas_diff(D, v); }
    if(fabs(at(D2, v, 0.37)) + fabs(at(D2, v, -7.1)) + fabs(at(D2, v, 5.3)) < 1e-9) D2 = c_int(0);      /* 2(x+4)/|x+4| differentiated */
    for(int i = 0; i < n; i++) {
        double x = cas_eval(r[i], NULL), y = F ? at(F, v, x) : 0;
        cx yv = F ? simp_sub(F, v, r[i]) : 0;
        if(cas_error || (yv && !isfinite(cas_eval(yv, NULL)))) { cas_error = 0; yv = c_flt(y); }
        yv = short_of(yv);
        if(yv) { snprintf(t, sizeof t, "%s = \x06" "0: y = \x06" "1", vn); cas_work_text("", t, (cx[]){ r[i], yv }, 2); }
    }
    if(n) {
        take();
        part++;
        snprintf(hd, sizeof hd, "Nature: %s", d2n);
        head(hd);
        snprintf(t, sizeof t, "%s = \x06" "0", d2n);
        cas_work_text("", t, (cx[]){ D2 }, 1);
        part--;
    }
    for(int i = 0; i < n; i++) {
        double x = cas_eval(r[i], NULL), kv = at(D2, v, x);
        char const *what, *kind;
        char z[40], kz[40];
        dec_txt(x, z, sizeof z);
        num(kv, 4, kz, sizeof kz);
        if(isfinite(kv) && fabs(kv) > 1e-9) { what = kv < 0 ? "< 0, so a maximum" : "> 0, so a minimum"; kind = kv < 0 ? "Max" : "Min"; }
        else {
            double h = 1e-3 * (1 + fabs(x)), l = at(D, v, x - h), g = at(D, v, x + h);
            what = l > 0 && g < 0 ? ": + then -, a maximum" : l < 0 && g > 0 ? ": - then +, a minimum" : ": same sign each side, an inflection";
            kind = l > 0 && g < 0 ? "Max" : l < 0 && g > 0 ? "Min" : "Inflection";
            snprintf(kz, sizeof kz, "0, %s", d1);
            if(!isfinite(at(D, v, x))) {            /* |x+4| at -4 */
                if(kind[0] == 'I') continue;
                snprintf(kz, sizeof kz, "none (a corner), %s", d1);
            }
        }
        int64_t p, q;
        if(c_rational(r[i], &p, &q)) snprintf(t, sizeof t, "%s = \x06" "0: %s = %s %s", vn, d2n, kz, what);
        else snprintf(t, sizeof t, "%s = %s: %s = %s %s", vn, z, d2n, kz, what);
        cas_work_text("", t, (cx[]){ r[i] }, 1);
        /* the answer: the point, with its decimals to 3 s.f. where the exact value is long */
        snprintf(t, sizeof t, F ? "%s%s " : "%s%s %s=", i ? "" : lab(""), kind, vn);
        char l[80];
        snprintf(l, sizeof l, "%s", t);
        cx yv = F ? simp_sub(F, v, r[i]) : 0;
        if(cas_error || (yv && !isfinite(cas_eval(yv, NULL)))) { cas_error = 0; yv = F ? c_flt(at(F, v, x)) : 0; }
        yv = short_of(yv);
        S->value(l, F ? c_list((cx[]){ r[i], yv }, 2) : r[i]);
        if(!c_rational(r[i], &p, &q)) { snprintf(t, sizeof t, "at %s=%s (%s)", vn, z, acc_name[xs_acc ? xs_acc : 1]); answer_text(t); }
    }
    take();
    part++;
    if(n) part++;
    /* where it goes up and down, and bends: only when the curve is there for every x (a point left out is fine) */
    bool whole = true;
    for(int i = 0, gap = 0; i <= 400 && whole; i++) { gap = isfinite(at(F ? F : D, v, -40 + 0.2 * i + 0.01)) ? 0 : gap + 1; whole = gap < 2; }
    if(whole && !cas_has_trig(D, v)) {
        /* EDXFIX5: d2y/dx2 = 0 and its sign each side (9MA0/01 Oct20 Q15b) */
        bool dec, turn;
        n = c_free_of(D2, v) ? 0 : e_roots(D2, v, lo, hi, r, 8, &dec, &turn);
        cas_error = 0;
        for(int i = 0, one = 0; i < n; i++) {
            double x = cas_eval(r[i], NULL), h = 1e-3 * (1 + fabs(x)), a1 = at(D2, v, x - h), b1 = at(D2, v, x + h);
            if(!(a1 * b1 < 0) || !(fmin(fabs(a1), fabs(b1)) > 1e-9) || !isfinite(at(D2, v, x))) continue;     /* (|x+4|: 0 all along but for rounding) */
            if(!one++) head("Points of inflection");
            snprintf(t, sizeof t, "%s = 0: %s = \x06" "0. It is %s before and %s after", d2n, vn, a1 < 0 ? "<0" : ">0", b1 < 0 ? "<0" : ">0");
            WK(t, r[i]);
            take();
            snprintf(t, sizeof t, "Inflection %s=", vn);
            val_l(t, r[i]);
            if(i == n - 1) part++;
        }
        head("Increasing, decreasing, concave");
        snprintf(t, sizeof t, "Increasing (%s>0): ", d1);
        ineq_row(t, c_rel(R_GT, D, c_int(0)), v);
        snprintf(t, sizeof t, "Decreasing (%s<0): ", d1);
        ineq_row(t, c_rel(R_LT, D, c_int(0)), v);
        snprintf(t, sizeof t, "Concave (%s<0): ", d2n);
        ineq_row(t, c_rel(R_LT, D2, c_int(0)), v);
        snprintf(t, sizeof t, "Convex (%s>0): ", d2n);
        ineq_row(t, c_rel(R_GT, D2, c_int(0)), v);
    }
    return true;
}

//--- Tangent and Normal ----------------------------------------------------------------------

/* y = kx + c with a ln (or root) in c, as whole numbers: 25y - 3x = 150ln 5; 0 when whole_form does it, or can't */
static cx whole_ln(cx l)
{
    if(!l || c_type(l) != C_REL) return 0;
    cx r = c_arg(l, 1), X = c_sym(S_X), Y = c_sym(24);
    cx k = cas_simplify(cas_diff(r, S_X)), c0 = cas_expand(cas_subst(r, S_X, c_int(0)));
    int64_t p, q, cp, cq, L;
    if(cas_error || !c_rational(k, &p, &q) || c_rational(c0, &cp, &cq)) return 0;
    L = q;
    int n = c_type(c0) == C_ADD ? c_n(c0) : 1;
    for(int i = 0; i < n; i++) {
        cx t = c_type(c0) == C_ADD ? c_arg(c0, i) : c0, f = c_type(t) == C_MUL ? c_arg(t, 0) : t;
        if(!c_rational(f, &cp, &cq)) cq = 1;
        int64_t g = L, h = cq;
        while(h) { int64_t w = g % h; g = h; h = w; }
        L = L / g * cq;
    }
    if(L == 1 || L > 100000) return 0;
    cx lhs = c_raw(C_ADD, (cx[]){ c_mul(c_int(L), Y), c_mul(c_int(-p * (L / q)), X) }, 2);
    cx rhs = cas_expand(c_mul(c_int(L), c0));
    return cas_error ? 0 : c_rel(R_EQ, lhs, rhs);
}
/* a line's own lines: y-y1=m(x-x1), y=mx+c, whole numbers with the constant on the right and with 0 */
static void line_rows(cx pt, cx ln, char const *l)
{
    cx w0 = whole_form(ln), w1 = 0, wl = whole_ln(ln);
    if(w0) {
        cx s = c_arg(w0, 0), c = c_int(0), rest = 0;
        for(int i = 0; i < c_n(s); i++) { cx t = c_arg(s, i); if(c_type(t) == C_NUM) c = c_neg(t); else rest = rest ? c_raw(C_ADD, (cx[]){ rest, t }, 2) : t; }
        if(rest && !c_is(c, 0)) w1 = c_rel(R_EQ, rest, c);
    }
    if(pt) cas_work("", pt);
    cas_work("", ln);
    if(w1) cas_work("", w1);
    if(w0) cas_work("", w0);
    if(wl) cas_work("", wl);
    take();
    S->value(l, ln);
    if(w1) S->value("", w1);
    if(w0) S->value("", w0);
    if(wl) S->value("", wl);
}
/* the tangent and the normal through (x0, y0), gradient m: two parts */
static bool e_lines(cx m, cx x0, cx y0)
{
    cx ln[4];
    int n = cas_tangent_lines(m, x0, y0, ln);
    if(n < 2 || cas_error) return fail("Math ERROR", NULL, -1);
    bool flat = c_is(m, 0);
    head("Tangent: y-y" "\xe5\xd1" "=m(x-x" "\xe5\xd1" ")");
    if(flat) cas_work("Gradient 0: the tangent is flat", 0);
    line_rows(flat ? 0 : ln[0], flat ? ln[0] : ln[1], lab("Tangent: "));
    { cx tl = flat ? ln[0] : ln[1]; if(c_type(tl) == C_REL) carry("line", c_arg(tl, 1)); }
    part++;
    head("Normal: gradient -1" DIV "m");
    if(flat) { cas_work("Gradient 0: the normal is upright", 0); cas_work("", ln[1]); take(); val_l("Normal: ", ln[1]); return true; }
    cx k = cas_simplify(c_neg(c_div(c_int(1), m)));
    int64_t p, q;
    if(c_rational(m, &p, &q)) WK("Gradient = -1" DIV "(\x06" "0) = \x06" "1", m, k);
    else WK("Gradient = -\x01" "1\x02\x06" "0\x03 = \x06" "1", m, k);
    line_rows(ln[2], ln[3], lab("Normal: "));
    return true;
}

/* where the line through (x0, y0), gradient k (up: x = x0), meets the curve F = 0 again: the known root taken out,
   then the others, or why there are none ("prove that the normal does not meet C again") */
static void e_meets(cx F, cx k, bool up, cx x0, cx y0, char const *name)
{
    cx x = c_sym(S_X), y = c_sym(24);
    bool useY = up || (c_is(y0, 0) && !c_is(x0, 0) && !c_is(k, 0));
    int v = useY ? 24 : S_X;
    cx sub = useY ? up ? x0 : cas_simplify(cas_expand(c_add(x0, c_div(c_sub(y, y0), k)))) : cas_simplify(cas_expand(c_add(y0, c_mul(k, c_sub(x, x0)))));
    cx p = cas_expand(cas_subst(F, useY ? S_X : 24, sub)), v0 = useY ? y0 : x0, co[7];
    int d = cas_error ? -1 : cas_poly(p, v, co, 6);
    char t[120];
    if(d < 1) { cas_error = 0; line("Meeting again: put the line into the curve and solve", false); return; }
    snprintf(t, sizeof t, "Does the %s meet the curve again?", name);
    head(t);
    WK(useY ? "Put x = \x06" "0 into the curve" : "Put y = \x06" "0 into the curve", sub);
    WK("\x06" "0 = 0", p);
    cx f = c_sub(c_sym(v), v0), q = p;
    int times = 0, nw = cas_work_n();
    for(; times < d; times++) {
        cx r = cas_polydiv(q, f, v);
        if(cas_error || !r || c_type(r) != C_LIST || !c_is(cas_simplify(c_arg(r, 1)), 0)) { cas_error = 0; break; }
        q = cas_simplify(c_arg(r, 0));
    }
    if(!times) { cas_work_reset(); return; }
    int64_t a1, b1;
    /* whole numbers: -1/8 (y^3+60y) */
    cx lead = 0, qc[7];
    int dq = cas_poly(q, v, qc, 6);
    if(dq >= 0 && c_rational(qc[dq], &a1, &b1)) { cx m = cas_expand(c_div(q, qc[dq])); lead = qc[dq]; q = m; dq = cas_poly(q, v, qc, 6); }
    cas_work_trim(nw);
    snprintf(t, sizeof t, times > 1 ? "\x06" "0(\x06" "1)\x04%d\x03(\x06" "2) = 0" : "\x06" "0(\x06" "1)(\x06" "2) = 0", times);
    if(c_is(v0, 0)) snprintf(t, sizeof t, times > 1 ? "\x06" "0\xa9\x06" "1\x04%d\x03(\x06" "2) = 0" : "\x06" "0\xa9\x06" "1(\x06" "2) = 0", times);
    if(dq > 0) WK(t, lead ? lead : c_int(1), f, q);
    snprintf(t, sizeof t, "%s = \x06" "0 is the point itself", useY ? "y" : "x");
    WK(t, v0);
    cx ox[6], oy[6];
    int no = 0;
    if(dq == 2 && c_is(cas_simplify(qc[1]), 0) && cas_eval(qc[0], NULL) > 0) WK("\x06" "0 = 0: \x06" "1 = \x06" "2, below 0: no real roots", q, c_powi(c_sym(v), 2), cas_simplify(c_neg(qc[0])));
    else if(dq == 2) {
        cx D = cas_simplify(c_sub(c_powi(qc[1], 2), c_times(4, qc[0])));
        WK(cas_eval(D, NULL) < 0 ? "\x06" "0 = 0: b\xe5\xc2-4ac = \x06" "1 < 0: no real roots" : "\x06" "0 = 0: b\xe5\xc2-4ac = \x06" "1", q, D);
    }
    if(dq > 0) {
        cx r[6];
        bool dec, turn;
        int n = e_roots(q, v, 1, 0, r, 6, &dec, &turn);
        for(int i = 0; i < n; i++) {
            cx o = simp_sub(sub, v, r[i]);
            if(cas_error) { cas_error = 0; o = c_flt(at(sub, v, cas_eval(r[i], NULL))); }
            ox[no] = useY ? o : r[i]; oy[no] = useY ? r[i] : o;
            WK("x = \x06" "0, y = \x06" "1", ox[no], oy[no]);
            no++;
        }
    }
    if(!no) { snprintf(t, sizeof t, "So the %s does not meet the curve again", name); cas_work(t, 0); }
    take();
    if(!no) { snprintf(t, sizeof t, "The %s does not meet it again", name); answer_text(lab(t)); }
    for(int i = 0; i < no; i++) S->value(i ? "" : lab("Meets again at "), c_list((cx[]){ ox[i], oy[i] }, 2));
    part++;
}
/* Implicit curve, at a point: the gradient, the tangent and the normal in lines, and where one meets the curve again */
static bool e_point(cx F, cx m, cx x0, cx y0, int again)
{
    head("The gradient there");
    WK("At (\x06" "0, \x06" "1): dy/dx = \x06" "2", x0, y0, m);
    take();
    val_l("Gradient=", m);
    part++;
    if(!e_lines(m, x0, y0)) return false;
    part++;
    bool flat = c_is(m, 0);
    if(again == 1) e_meets(F, flat ? 0 : cas_simplify(c_neg(c_div(c_int(1), m))), flat, x0, y0, "normal");
    if(again == 2) e_meets(F, m, false, x0, y0, "tangent");
    return true;
}

/* a: Curve, At x, At y (dy/dx given: the point's y), Typed is */
static bool e_tangent(A, uint8_t const *ch)
{
    bool given = ch[3] == 1, ok = true;
    int v = S_X;
    cx D, F = 0;
    if(given) {
        if(!a[2][0]) return fail("Missing Value", "At y: the point's y (dy/dx typed)", 2);
        if(!cas_ready()) return false;
        D = parse(a[0], 0, &ok);
        if(!ok) return false;
        v = e_var(D);
    }
    else {
        D = e_diff(a[0], &v, "dy/dx=");
        if(!D) return e_title ? false : fail("Math ERROR", NULL, 0);
        F = parse(a[0], 0, &ok);
    }
    cx X0 = parse_num(a[1], 1, &ok), y = given ? parse_num(a[2], 2, &ok) : 0;
    if(!ok) return false;
    int k = e_other(D, v);
    if(k >= 0 && !given && !isfinite(cas_eval(cas_simplify(cas_subst(D, v, X0)), NULL))) k = k;       /* (letters are kept) */
    cx m = cas_simplify(cas_subst(D, v, X0));
    if(!given) y = cas_simplify(cas_subst(F, v, X0));
    if(!given && k < 0 && (cas_error || !isfinite(cas_eval(y, NULL)) || !isfinite(cas_eval(m, NULL)))) return no_gradient(F, D, v, X0);
    if(cas_error || (k < 0 && !isfinite(cas_eval(m, NULL)))) return fail("Math ERROR", "dy/dx is undefined at this x", 1);
    head("Gradient and point");
    char t[60];
    snprintf(t, sizeof t, "%s = \x06" "0: m = \x06" "1 = \x06" "2", vname(v));
    cas_work_text("", t, (cx[]){ X0, cas_subst_raw(D, v, X0), m }, 3);
    cas_work_mark_asis();
    if(!given) { WK("y = \x06" "0 = \x06" "1", cas_subst_raw(F, v, X0), y); cas_work_mark_asis(); }
    take();
    val_l("Gradient=", m);
    S->value("Point ", c_list((cx[]){ X0, y }, 2));
    if(!given && a[2][0] && board()->edx) {         /* At y typed as well: a check, no more */
        cx w = parse_num(a[2], 2, &ok);
        if(!ok) return false;
        if(!near(cas_eval(y, NULL), cas_eval(w, NULL))) {
            WK("At y = \x06" "0 is not used: the curve has y = \x06" "1", w, y);
            take();
            answer_text("At y is not used");
        }
    }
    part++;
    return e_lines(m, X0, y);
}

//--- Area Between ----------------------------------------------------------------------------

/* f as a sum of powers before it is integrated, written with indices: y = x^(3/2)/4 - 3x^(1/2)/2 + 2x^(-1/2) */
static void powers_line(cx f, int v)
{
    if(c_type(f) == C_ADD) return;
    cx e = cas_expand(f);
    if(cas_error) { cas_error = 0; return; }
    if(c_type(e) != C_ADD || !c_cmp(e, f)) return;
    for(int i = 0; i < c_n(e); i++) {              /* each a number times a power */
        cx t = c_arg(e, i), g = c_type(t) == C_MUL && c_type(c_arg(t, 0)) == C_NUM ? c_div(t, c_arg(t, 0)) : t;
        if(!c_free_of(g, v) && !(c_type(g) == C_SYM || (c_type(g) == C_POW && c_type(c_arg(g, 0)) == C_SYM && c_type(c_arg(g, 1)) == C_NUM))) return;
    }
    expr_t *r = text_row("y = "), *q = m2_new(NULL, 0, false);
    bool ix = cas_show_index, low = cas_show_lower;
    cas_show_index = true; cas_show_lower = true;
    if(r && q) { cas_show(e, q); cursor_t c = { r, r->n }; m2_insert_expr(&c, q); xsi_row(r, false); r = NULL; }
    cas_show_index = ix; cas_show_lower = low;
    m2_free(r); m2_free(q);
}
/* one piece: the integral of |g - f| from lo to hi, its lines; 0: the error is set */
static cx piece(cx f, cx g, int v, cx lo, cx hi)
{
    cx d = cas_expand(c_sub(g, f));
    double l = cas_eval(lo, NULL), h = cas_eval(hi, NULL), s = 0;
    for(int i = 1; i < 200; i++) {
        double y = at(d, v, l + (h - l) * i / 200);
        if(!isfinite(y)) { fail("Math ERROR", "The curve is undefined between the limits", 0); return 0; }
        if(fabs(y) > 1e-9 && s && (y > 0) != (s > 0)) { fail("Math ERROR", "The curve crosses the line between the ends", 0); return 0; }
        if(fabs(y) > 1e-9) s = y;
    }
    if(s < 0) d = cas_expand(c_neg(d));
    WK("\x06I\x06" "0\x02\x06" "1\x03(\x06" "2) dx", lo, hi, d);
    int st = 0;
    cx r = cas_defint(d, v, lo, hi, &st);
    if(!r || cas_error) { fail("Math ERROR", st == 3 ? "The curve is undefined between the limits" : "No exact integral found", 0); return 0; }
    return r;
}
/* a: Curve, -, Line, Line 2, From, To; the region between the curve and the x-axis, a line, or two lines that meet */
static bool e_area(A, uint8_t const *ch)
{
    static char b[5][200];
    if(!a[3][0]) {
        /* one line: as every board's (its fields in that order) */
        static uint8_t c1[5];
        for(int i = 0; i < 5; i++) { snprintf(b[i], sizeof b[i], "%s", a[i < 3 ? i : i + 1]); c1[i] = 0; }
        c1[1] = ch[1];
        if(!cas_ready()) return false;
        radians_line();
        bool ok = true;
        cx f = parse(a[0], 0, &ok);
        if(!ok) return false;
        powers_line(f, S_X);
        cx F1 = f, G = 0, L = 0, H = 0;
        if(!t_area((char const (*)[200])b, c1)) { if(e_field >= 3) e_field++; return false; }
        /* From, To typed where the curve and the line do not meet: said, not left to look like the whole answer */
        if(ch[1] == 1 && a[4][0]) {
            if(!cas_ready()) return true;
            F1 = parse(a[0], 0, &ok); G = parse(a[2], 2, &ok); L = parse_num(a[4], 4, &ok); H = parse_num(a[5], 5, &ok);
            if(!ok) return false;
            cx d = c_sub(F1, G);
            double dl = at(d, S_X, cas_eval(L, NULL)), dh = at(d, S_X, cas_eval(H, NULL));
            if((isfinite(dl) && fabs(dl) > 1e-6) || (isfinite(dh) && fabs(dh) > 1e-6)) {
                bool lo = isfinite(dl) && fabs(dl) > 1e-6;
                char t[80], z[40];
                num(cas_eval(lo ? L : H, NULL), 6, z, sizeof z);
                snprintf(t, sizeof t, "Edge taken: the upright line x=%s", z);
                answer_text(t);
                line(t, false);
                answer_text("Another line there? Fill in Line 2");
            }
        }
        return true;
    }
    if(ch[1] != 1 || !a[2][0]) return fail("Missing Value", "Line: y=, and fill in Line y=", ch[1] == 1 ? 2 : 1);
    if(!cas_ready()) return false;
    bool ok = true;
    cx f = parse(a[0], 0, &ok), g1 = parse(a[2], 2, &ok), g2 = parse(a[3], 3, &ok);
    cx L = a[4][0] ? parse_num(a[4], 4, &ok) : 0, H = a[5][0] ? parse_num(a[5], 5, &ok) : 0;
    if(!ok) return false;
    cx mt = cas_solve(c_rel(R_EQ, g1, g2), S_X);
    if(cas_error || !mt || c_type(mt) != C_LIST || c_n(mt) != 1) return fail("Math ERROR", "The two lines do not meet once", 3);
    cx P = c_arg(mt, 0);
    double p = cas_eval(P, NULL);
    cx rt[2][8];
    int nr[2];
    bool dec, turn;
    nr[0] = e_roots(cas_expand(c_sub(f, g1)), S_X, 1, 0, rt[0], 8, &dec, &turn);
    nr[1] = e_roots(cas_expand(c_sub(f, g2)), S_X, 1, 0, rt[1], 8, &dec, &turn);
    /* the nearest meeting of each line with the curve, one either side of where the lines meet */
    cx best[2] = { 0, 0 };
    double w = INFINITY;
    int first = 0;
    for(int o = 0; o < 2; o++) {                    /* o: the line used on the left */
        cx l = 0, r = 0;
        for(int i = 0; i < nr[o]; i++) { double x = cas_eval(rt[o][i], NULL); if(x < p - 1e-9 && isfinite(x)) l = rt[o][i]; }
        for(int i = nr[!o] - 1; i >= 0; i--) { double x = cas_eval(rt[!o][i], NULL); if(x > p + 1e-9 && isfinite(x)) r = rt[!o][i]; }
        if(L) l = L;
        if(H) r = H;
        if(!l || !r) continue;
        double d = cas_eval(r, NULL) - cas_eval(l, NULL), miss = fabs(at(c_sub(f, o ? g2 : g1), S_X, cas_eval(l, NULL))) + fabs(at(c_sub(f, o ? g1 : g2), S_X, cas_eval(r, NULL)));
        if(isfinite(miss)) d += 1000 * miss;
        if(d < w) { w = d; best[0] = l; best[1] = r; first = o; }
    }
    if(!best[0] || !(cas_eval(best[0], NULL) < p && p < cas_eval(best[1], NULL)))
        return fail("Math ERROR", "The lines and the curve enclose no region here", 3);
    cx gl = first ? g2 : g1, gr = first ? g1 : g2;
    head("Where they meet");
    WK("Lines: \x06" "0 = \x06" "1, x = \x06" "2", gl, gr, P);
    WK("Curve and y = \x06" "0: x = \x06" "1", gl, best[0]);
    WK("Curve and y = \x06" "0: x = \x06" "1", gr, best[1]);
    take();
    val_l("Lines meet at x=", P);
    part++;
    head("Left: line - curve");
    cx A1 = piece(f, gl, S_X, best[0], P);
    if(!A1) return false;
    take();
    head("Right: line - curve");
    cx A2 = piece(f, gr, S_X, P, best[1]);
    if(!A2) return false;
    take();
    cx T = cas_simplify(c_add(A1, A2));
    if(cas_error) return fail("Math ERROR", NULL, -1);
    head("Area: add the two");
    WK("Area = \x06" "0 + \x06" "1 = \x06" "2", A1, A2, T);
    take();
    val_l("Area=", T);
    return true;
}

//--- Partial Fractions -----------------------------------------------------------------------

/* I(letter) = given: the letter, by rearranging; the rows */
static bool find_letter(cx I, cx V, int v, int fld)
{
    int k = e_other(I, v);
    if(k < 0) return fail("Math ERROR", "No letter in it to find", fld);
    cx s = cas_solve(c_rel(R_EQ, I, V), k);
    if(cas_error || !s || c_type(s) != C_LIST || !c_n(s)) return fail("Math ERROR", "No value of the letter does this", fld);
    char t[40];
    head("Use the value given");
    WK("\x06" "0 = \x06" "1", I, V);
    for(int i = 0; i < c_n(s); i++) {
        cx q = c_arg(s, i);
        if(c_type(q) == C_REL) q = c_arg(q, 1);
        q = cas_expand(q);
        WK("\x06" "0 = \x06" "1", c_sym(k), q);
        take();
        snprintf(t, sizeof t, "%s=", vname(k));
        S->value(i ? t : lab(t), q);
    }
    return true;
}
/* a: Fraction, -, From, To, Integral= (to find a letter), Terms */
static bool e_pfrac(A, uint8_t const *ch)
{
    char c[700], p[400];
    snprintf(c, sizeof c, "partfrac(%s)", a[0]);
    if(!cmd(c, 0)) return false;
    head("Partial fractions");
    cas_work_reset();
    cx r = cas_last;
    if(!r || e_other(r, S_X) >= 0 || !pfrac_typed(a[0], r, p, sizeof p)) {
        put_rows(0, cmd_n);
        cas_work_reset();
        if(r && e_other(r, S_X) < 0) pfrac_identity(a[0], r);
        work_answer("");
        if(!r || !ascii_of(r, p, sizeof p)) m2_to_ascii(cmd_out, p, sizeof p);
        put_answer(lab(""), NULL, 0);
    }
    cmd_free();
    part++;
    if(ch[1] == 1) {
        if(!a[2][0] != !a[3][0]) return fail("Missing Value", "Fill in both limits, or neither", a[2][0] ? 3 : 2);
        if(a[5][0] && !a[2][0]) return fail("Missing Value", "Integral: fill in From and To", 2);
        if(a[2][0]) snprintf(c, sizeof c, "integrate(%s,x,%s,%s)", p, a[2], a[3]);
        else snprintf(c, sizeof c, "integrate(%s,x)", p);
        if(!cmd(c, -1)) return false;
        head("Integrate");
        put_rows(0, cmd_n);
        work_answer(a[2][0] ? "Integral=" : "");
        cx I = cas_last;
        put_answer(lab(a[2][0] ? "Integral=" : ""), p, sizeof p);
        cmd_free();
        if(a[2][0] && !a[5][0]) one_ln(p);
        part++;
        if(!a[5][0]) return true;
        bool ok = true;
        cx V = parse(a[5], 5, &ok);
        return ok && find_letter(I, V, S_X, 4);
    }
    if(ch[1] == 2) {
        double n = 3;
        if(a[4][0] && !value_of(a[4], &n, 4, "Terms: a whole number")) return false;
        if(!(n >= 1 && n <= 8 && n == floor(n))) return fail("Range ERROR", "Terms: a whole number 1 to 8", 4);
        snprintf(c, sizeof c, "binomial(%s,x,%d)", p, (int)n - 1);
        if(!cmd(c, -1)) return false;
        head("Binomial expansion");
        put_rows(0, cmd_n);
        if(!put_expansion(lab(""), false)) put_answer(lab(""), NULL, 0);
        cmd_free();
    }
    return true;
}


//--- Parametric Curve ------------------------------------------------------------------------

/* a with tan u as K, 1/cos² u as 1+K²: y = 2sec²t+3 with tan t; free of u when it all went */
static cx tan_of(cx a, int v, cx K, cx *u)
{
    int64_t n;
    if(c_type(a) == C_FN && c_kind(a) == F_TAN && !c_free_of(a, v)) { if(!*u) *u = c_arg(a, 0); return c_cmp(*u, c_arg(a, 0)) ? a : K; }
    if(c_type(a) == C_POW && c_type(c_arg(a, 0)) == C_FN && c_kind(c_arg(a, 0)) == F_COS && c_integer(c_arg(a, 1), &n) && n < 0 && n % 2 == 0) {
        cx w = c_arg(c_arg(a, 0), 0);
        if(!*u) *u = w;
        return c_cmp(*u, w) ? a : c_pow(c_add(c_int(1), c_mul(K, K)), c_int(-n / 2));
    }
    if(c_type(a) != C_ADD && c_type(a) != C_MUL && c_type(a) != C_POW) return a;
    if(c_type(a) == C_POW) return c_pow(tan_of(c_arg(a, 0), v, K, u), c_arg(a, 1));
    cx r = c_type(a) == C_ADD ? c_int(0) : c_int(1);
    for(int i = 0; i < c_n(a); i++) { cx t = tan_of(c_arg(a, i), v, K, u); r = c_type(a) == C_ADD ? c_add(r, t) : c_mul(r, t); }
    return r;
}
/* the Cartesian equation: sec² = 1+tan² when x has tan and y sec² (pcart leaves inverse tans), else pcart's */
static bool e_cartesian(char const *sx, char const *sy, cx X, cx Y, int v)
{
    cx K = c_sym(S_K1), u = 0, co[2];
    cx Xk = tan_of(X, v, K, &u), Yk = tan_of(Y, v, K, &u);
    if(!cas_error && u && c_free_of(Xk, v) && c_free_of(Yk, v) && cas_poly(Xk, S_K1, co, 1) == 1) {
        cx T = c_fn_raw(F_TAN, u), x = c_sym(S_X), w = simp_div(c_sub(x, co[0]), co[1]);
        cx y = cas_expand(cas_subst(Yk, S_K1, w));
        if(cas_error) return fail("Math ERROR", NULL, 0);
        head("Cartesian: sec" SQ "=1+tan" SQ);
        WK("\x06" "0 = \x06" "1", T, w);
        WK("sec\x04" "2\x03(\x06" "0) = 1+tan\x04" "2\x03(\x06" "0)", u);
        WK("y = \x06" "0", cas_subst(Yk, S_K1, c_raw(C_MUL, (cx[]){ w }, 1)));
        cx sq = cas_compsq(y, S_X);
        if(cas_error) { cas_error = 0; sq = 0; }
        if(sq && c_type(sq) != C_REL) WK("y = \x06" "0", sq);
        WK("y = \x06" "0", y);
        take();
        if(sq && c_type(sq) != C_REL) { val_l("y=", sq); S->value("y=", y); }
        else val_l("y=", y);
        next_part();
        return true;
    }
    cas_error = 0;
    char c[600];
    snprintf(c, sizeof c, "pcart(%s,%s)", sx, sy);
    if(!cmd(c, 0)) return false;
    head("Cartesian equation");
    put_rows(0, cmd_n);
    work_answer("");
    put_answer(lab(""), NULL, 0);
    cmd_free();
    next_part();
    return true;
}
/* the t of a point: X(t) = x0 (and Y(t) = y0) in t's range; NAN-free exact value or 0 with the error set */
static cx t_of(cx X, cx x0, cx Y, cx y0, int v, double lo, double hi, int f)
{
    cx r[8], hit = 0;
    bool dec, turn;
    int n = e_roots(c_sub(X, x0), v, lo, hi, r, 8, &dec, &turn), k = 0;
    for(int i = 0; i < n; i++) {
        double t = cas_eval(r[i], NULL);
        if(Y && y0 && fabs(at(Y, v, t) - cas_eval(y0, NULL)) > 1e-7 * (1 + fabs(cas_eval(y0, NULL)))) continue;
        hit = r[i]; k++;
    }
    if(k == 1) return hit;
    fail("Math ERROR", !k ? "No t gives this point" : lo <= hi ? "More than one t: narrow t from, t to" : "More than one t: fill in t from, t to", f);
    return 0;
}
/* sin u cos u in a term as sin(2u)/2, then sin²w, cos²w as (1-+cos 2w)/2: what the integral needs (a scheme's
   8-8cos 4t+48sin²t cos t); a term with an odd power left (sin²t cos t) stays: it integrates as it is */
static cx half_angles(cx a, int v)
{
    a = cas_expand(a);
    int n = c_type(a) == C_ADD ? c_n(a) : 1;
    cx out = c_int(0);
    for(int i = 0; i < n; i++) {
        cx t = c_type(a) == C_ADD ? c_arg(a, i) : a, rest = c_int(1), arg[4];
        int s[4] = { 0 }, c[4] = { 0 }, na = 0;
        for(int j = 0; j < (c_type(t) == C_MUL ? c_n(t) : 1); j++) {
            cx f = c_type(t) == C_MUL ? c_arg(t, j) : t, b = f;
            int64_t e = 1;
            if(c_type(f) == C_POW && c_integer(c_arg(f, 1), &e)) b = c_arg(f, 0);
            if(e > 0 && c_type(b) == C_FN && (c_kind(b) == F_SIN || c_kind(b) == F_COS) && !c_free_of(b, v)) {
                int g = 0;
                while(g < na && c_cmp(arg[g], c_arg(b, 0))) g++;
                if(g == na) { if(na == 4) return a; arg[na++] = c_arg(b, 0); }
                if(c_kind(b) == F_SIN) s[g] += (int)e; else c[g] += (int)e;
            }
            else rest = c_mul(rest, f);
        }
        /* sin u cos u beside a function of 2u becomes one of 2u */
        for(int g = 0; g < na; g++) for(int h = 0; h < na; h++) {
            if(h == g || s[g] < 1 || c[g] != s[g] || !zero(c_sub(arg[h], c_times(2, arg[g])))) continue;
            rest = c_mul(rest, c_powi(c_rat(1, 2), s[g]));
            s[h] += s[g]; s[g] = c[g] = 0;
        }
        for(int g = 0; g < na; g++) {
            cx w = arg[g];
            if(s[g] == c[g] && s[g] == 2) { rest = c_mul(rest, c_rat(1, 4)); w = c_times(2, w); s[g] = 2; c[g] = 0; }
            bool alone = true;
            for(int h = 0; h < na; h++) if(h != g && (s[h] || c[h])) alone = false;
            cx c2 = c_fn(F_COS, c_times(2, w));
            if(alone && s[g] == 2 && !c[g]) rest = c_mul(rest, c_mul(c_rat(1, 2), c_sub(c_int(1), c2)));
            else if(alone && c[g] == 2 && !s[g]) rest = c_mul(rest, c_mul(c_rat(1, 2), c_add(c_int(1), c2)));
            else rest = c_mul(rest, c_mul(c_powi(c_fn(F_SIN, w), s[g]), c_powi(c_fn(F_COS, w), c[g])));
        }
        out = c_add(out, cas_expand(rest));
    }
    return out;
}
/* its integral over v from lo to hi, checked by values; the lines. 0: the error is set */
static cx trig_int(cx g, int v, cx lo, cx hi)
{
    cx h = half_angles(g, v);
    double l = cas_eval(lo, NULL), r = cas_eval(hi, NULL);
    bool same = !cas_error && c_cmp(cas_expand(g), h) == 0;
    int e0 = cas_error;
    for(int i = 1; i < 8 && !cas_error && !same && isfinite(l) && isfinite(r); i++) {
        double x = l + (r - l) * i / 8.3;
        if(fabs(at(g, v, x) - at(h, v, x)) > 1e-8 * (1 + fabs(at(g, v, x)))) e0 = 1;
    }
    if(cas_error || e0) { cas_error = 0; h = g; same = true; }
    if(!same) {
        bool k = cas_show_kfirst;
        cas_work("Double angle:", h);
        cas_show_kfirst = k;
    }
    int st = 0;
    cx I = cas_defint(h, v, lo, hi, &st);
    if(cas_error || !I) { fail("Math ERROR", "No exact integral found", -1); return 0; }
    return I;
}

/* a: x, y, At t, At x, At y, t from, t to, Area from x, Area to x; ch[9] Cartesian, ch[10] stationary points */
static bool e_param(A, uint8_t const *ch)
{
    if(!cas_ready()) return false;
    bool ok = true;
    cx X = parse(a[0], 0, &ok), Y = parse(a[1], 1, &ok);
    if(!ok) return false;
    /* x typed for t: it can only mean t here */
    bool xt = !c_free_of(X, S_X) || !c_free_of(Y, S_X);
    if(xt && (!c_free_of(X, 19) || !c_free_of(Y, 19))) return fail("Math ERROR", "Use one letter for t (ALPHA T)", 0);
    if(xt) { X = cas_subst(X, S_X, c_sym(19)); Y = cas_subst(Y, S_X, c_sym(19)); }
    int v = xt ? 19 : c_free_of(X, 19) && c_free_of(Y, 19) ? cas_main_symbol(c_free_of(X, S_THETA) ? c_add(X, Y) : X) : 19;
    if(v < 0) return fail("Math ERROR", "x, y: in terms of t", 0);
    char sx[200], sy[200], c[500];
    ascii_of(X, sx, sizeof sx); ascii_of(Y, sy, sizeof sy);
    if(cas_error) return fail("Math ERROR", NULL, 0);
    snprintf(c, sizeof c, "paramdiff(%s,%s)", sx, sy);
    if(!cmd(c, 0)) return false;
    head("dy/dx=(dy/dt)" DIV "(dx/dt)");
    radians_line();
    if(xt) line("(x typed on the right is read as t)", false);
    put_rows(0, cmd_n);
    work_answer("dy/dx=");
    put_answer(lab("dy/dx="), NULL, 0);
    cmd_free();
    next_part();
    if(!cas_ready()) return false;
    X = parse(sx, 0, &ok); Y = parse(sy, 1, &ok);
    if(!ok) return false;
    if(ch[9] == 1) {
        if(!e_cartesian(sx, sy, X, Y, v)) return false;
        if(!cas_ready()) return false;
        X = parse(sx, 0, &ok); Y = parse(sy, 1, &ok);
    }
    cx dX = cas_simplify(cas_diff(X, v)), dY = cas_simplify(cas_diff(Y, v));
    if(cas_error || !ok) return fail("Math ERROR", NULL, 0);
    double lo = 1, hi = 0;
    if(!a[5][0] != !a[6][0]) return fail("Missing Value", "Fill in both ends of t, or neither", a[5][0] ? 6 : 5);
    if(a[5][0] && (!value_of(a[5], &lo, 5, "A number") || !value_of(a[6], &hi, 6, "A number"))) return false;
    if(a[5][0] && !(lo < hi)) return fail("Range ERROR", "t from must be less than t to", 5);
    char const *tn = vname(v);
    char t[120];
    if(a[2][0] || a[3][0] || a[4][0]) {
        cx T0, x1 = a[3][0] ? parse_num(a[3], 3, &ok) : 0, y1 = a[4][0] ? parse_num(a[4], 4, &ok) : 0;
        if(a[2][0]) T0 = parse_num(a[2], 2, &ok);
        else if(!ok) return false;
        else T0 = x1 ? t_of(X, x1, Y, y1, v, lo, hi, 3) : t_of(Y, y1, 0, 0, v, lo, hi, 4);
        if(!ok || !T0) return false;
        cx x0 = simp_sub(X, v, T0), y0 = simp_sub(Y, v, T0);
        cx dx0 = simp_sub(dX, v, T0), dy0 = simp_sub(dY, v, T0);
        if(cas_error || !isfinite(cas_eval(x0, NULL)) || !isfinite(cas_eval(y0, NULL))) return fail("Math ERROR", "No point at this t", 2);
        if(fabs(cas_eval(dx0, NULL)) < 1e-12) return fail("Math ERROR", "dx/dt=0 here: the tangent is upright", 2);
        cx m = simp_div(dy0, dx0);
        head("The point and its gradient");
        if(!a[2][0]) {
            if(x1 && y1) { snprintf(t, sizeof t, "\x06" "0 = \x06" "1 and \x06" "2 = \x06" "3: %s = \x06" "4", tn); WK(t, X, x1, Y, y1, T0); }
            else { snprintf(t, sizeof t, "\x06" "0 = \x06" "1: %s = \x06" "2", tn); WK(t, x1 ? X : Y, x1 ? x1 : y1, T0); }
        }
        WK("x = \x06" "0, y = \x06" "1", x0, y0);
        WK("dy/dx = \x01\x06" "0\x02\x06" "1\x03 = \x06" "2", dy0, dx0, m);
        take();
        if(!a[2][0]) { snprintf(t, sizeof t, "%s=", tn); val_l(t, T0); S->value("Point ", c_list((cx[]){ x0, y0 }, 2)); }
        else val_l("Point ", c_list((cx[]){ x0, y0 }, 2));
        S->value("Gradient=", m);
        next_part();
        if(!e_lines(m, x0, y0)) return false;
        next_part();
    }
    if(!a[7][0] != !a[8][0]) return fail("Missing Value", "Area: fill in both x values", a[7][0] ? 8 : 7);
    if(a[7][0]) {
        cx xa = parse_num(a[7], 7, &ok), xb = parse_num(a[8], 8, &ok);
        if(!ok) return false;
        cx ta = t_of(X, xa, 0, 0, v, lo, hi, 7);
        if(!ta) return false;
        cx tb = t_of(X, xb, 0, 0, v, lo, hi, 8);
        if(!tb) return false;
        head("Area=\xe6\xbb" "y dx: limits in t");
        snprintf(t, sizeof t, "x = \x06" "0: %s = \x06" "1", tn);
        WK(t, xa, ta);
        WK(t, xb, tb);
        snprintf(t, sizeof t, "dx/d%s = \x06" "0", tn);
        WK(t, dX);
        cx g = c_raw(C_MUL, (cx[]){ Y, dX }, 2);
        snprintf(t, sizeof t, "Area = \x06I\x06" "0\x02\x06" "1\x03 \x06" "2 d%s", tn);
        WK(t, ta, tb, g);
        cx I = trig_int(c_mul(Y, dX), v, ta, tb);
        if(!I) return false;
        take();
        snprintf(t, sizeof t, "Limits: %s=", tn);
        val_l(t, c_list((cx[]){ ta, tb }, 2));
        double iv = cas_eval(I, NULL);
        S->value(iv < 0 ? "Integral=" : "Area=", I);
        if(iv < 0) S->value("Area=", cas_simplify(c_neg(I)));
        next_part();
    }
    if(ch[10] == 1) return true;
    head("Stationary points: dy/dt=0");
    cx r[8], pts[8];
    bool dec, turn;
    WK("dy/dt = \x06" "0 = 0", dY);
    int n = e_roots(dY, v, lo, hi, r, 8, &dec, &turn), np = 0;
    if(turn) { snprintf(t, sizeof t, "(%s from 0 to 2" PI ": t from, t to for others)", tn); line(t, false); }
    for(int j = 0; j < n; j++) {
        double tv = cas_eval(r[j], NULL), dxv = at(dX, v, tv);
        cx x1 = simp_sub(X, v, r[j]), y1 = simp_sub(Y, v, r[j]);
        if(cas_error) { cas_error = 0; x1 = c_flt(at(X, v, tv)); y1 = c_flt(at(Y, v, tv)); }
        if(!isfinite(cas_eval(x1, NULL)) || !isfinite(cas_eval(y1, NULL))) continue;
        x1 = short_of(x1); y1 = short_of(y1);
        if(fabs(cas_eval(x1, NULL)) > 1e9 || fabs(cas_eval(y1, NULL)) > 1e9) continue;       /* tan, sec at 90 degrees */
        if(!isfinite(dxv) || fabs(dxv) < 1e-12) { snprintf(t, sizeof t, "%s = \x06" "0: dx/dt = 0 too, not stationary", tn); WK(t, r[j]); continue; }
        snprintf(t, sizeof t, "%s = \x06" "0: x = \x06" "1, y = \x06" "2", tn);
        WK(t, r[j], x1, y1);
        cx pt = c_list((cx[]){ x1, y1 }, 2);
        bool same = false;                              /* t = 0, \xe6\x4f, 2\xe6\x4f: one point */
        for(int k = 0; k < np; k++) if(!c_cmp(pts[k], pt)) same = true;
        if(!same) pts[np++] = pt;
    }
    if(!np) cas_work("None found", 0);
    take();
    for(int i = 0; i < np; i++) S->value(i ? "" : plab("Stationary "), pts[i]);
    if(!np) answer_p("No stationary points found");
    return true;
}

//--- Binomial Expansion ----------------------------------------------------------------------

/* a: Bracket, Terms, Estimate at x, Times, Integral from, to: the terms, then the expansion times a factor integrated */
static bool e_binom(A)
{
    if(!a[5][0]) return t_binom(a);
    if(!a[3][0] || !a[4][0]) return fail("Missing Value", "Times: fill in the limits too", a[3][0] ? 4 : 3);
    static char b[6][200];                          /* the expansion on its own first */
    memcpy(b, a, sizeof b);
    b[3][0] = b[4][0] = 0;
    if(!t_binom(b)) return false;
    if(a[2][0]) next_part();
    if(!cas_ready()) return false;
    bool ok = true;
    cx E = parse(binom_ex, 0, &ok), T = a[5][0] ? parse(a[5], 5, &ok) : c_int(1), L = parse_num(a[3], 3, &ok), H = parse_num(a[4], 4, &ok);
    if(!ok) return false;
    cx g = cas_expand(c_mul(T, E));
    bool asc = cas_show_ascending;
    head("Integrate the expansion");
    if(cas_error) return fail("Math ERROR", NULL, 5);
    int st = 0;
    cas_show_ascending = true;
    if(a[5][0]) WK("\x06" "0(\x06" "1) = \x06" "2", T, E, g);
    WK("\x06I\x06" "0\x02\x06" "1\x03(\x06" "2) dx", L, H, g);
    cx I = cas_defint(g, S_X, L, H, &st);
    if(!I || cas_error) { cas_show_ascending = asc; return fail("Math ERROR", "No exact integral found", 5); }
    double d = cas_eval(I, NULL);
    char n1[40], t[60];
    num(d, 4, n1, sizeof n1);
    take();
    cas_show_ascending = asc;
    sy("Estimate = %s (4 s.f.)", n1);
    val_p("Estimate=", c_flt(d));
    snprintf(t, sizeof t, "=%s (4 s.f.)", n1);
    answer_text(t);
    return true;
}

//--- Integration by Substitution -------------------------------------------------------------

/* b as k h² with h a sin, cos, tan or sec of v (h taken positive, as the question's range has it), or 0 */
static cx square_of(cx b, int v, cx *h)
{
    cx V = c_sym(v), c1 = c_div(c_sym(S_PI), c_int(3));
    cx hs[4] = { c_fn(F_COS, V), c_fn(F_SIN, V), c_pow(c_fn(F_COS, V), c_int(-1)), c_fn(F_TAN, V) };
    for(int i = 0; i < 4; i++) {
        cx h1 = simp_sub(hs[i], v, c1), k = simp_div(cas_subst(b, v, c1), c_mul(h1, h1));
        if(cas_error) { cas_error = 0; continue; }
        cx d = c_sub(b, c_mul(k, c_mul(hs[i], hs[i])));
        bool same = true;
        double sv[S_COUNT];
        for(int j = 1; j <= 5 && same; j++) {
            for(int q = 0; q < S_COUNT; q++) sv[q] = 1.3 + 0.7 * j + 0.19 * q;
            sv[v] = 0.23 * j;
            double e = cas_eval(d, sv);
            same = isfinite(e) && fabs(e) < 1e-9 * (1 + fabs(cas_eval(b, sv)));
        }
        if(same) { *h = hs[i]; return k; }
    }
    return 0;
}
/* the roots of v's sums taken: (a - a sin²θ)^(1/2) is a^(1/2) cos θ */
static cx trig_roots(cx a, int v)
{
    int64_t p, q;
    if(c_type(a) == C_POW && c_rational(c_arg(a, 1), &p, &q)) {
        cx b = trig_roots(c_arg(a, 0), v), h, k;
        if(!c_free_of(b, v) && (q == 2 || c_type(b) == C_ADD) && (k = square_of(b, v, &h))) return c_mul(c_pow(k, c_arg(a, 1)), c_powi(h, 1) == h && q == 2 ? c_pow(h, c_int(p)) : c_pow(h, c_rat(2 * p, q)));
        return c_pow(b, c_arg(a, 1));
    }
    if(c_type(a) != C_ADD && c_type(a) != C_MUL) return a;
    cx r = c_type(a) == C_ADD ? c_int(0) : c_int(1);
    for(int i = 0; i < c_n(a); i++) { cx t = trig_roots(c_arg(a, i), v); r = c_type(a) == C_ADD ? c_add(r, t) : c_mul(r, t); }
    return r;
}
/* x = g(θ), g a sin, cos, tan: a[1] the text after x= ; a: f, u, -, From, To */
static bool e_sub_trig(A, char const *gt)
{
    if(!cas_ready()) return false;
    bool ok = true;
    cx f = parse(a[0], 0, &ok), G = parse(gt, 1, &ok), L = a[3][0] ? parse(a[3], 3, &ok) : 0, H = a[4][0] ? parse(a[4], 4, &ok) : 0;
    if(!ok) return false;
    int v = -1;
    for(int s = 0; s < S_PI && v < 0; s++) if(s != S_X && cas_has_trig(G, s)) v = s;
    if(v < 0 && cas_has_trig(G, S_X)) { v = S_THETA; G = cas_subst(G, S_X, c_sym(v)); }     /* x typed for the question's angle */
    if(v < 0) return fail("Math ERROR", "x=: in another letter, e.g. sin " THETA, 1);
    char const *vn = vname(v);
    char t[120];
    cx dG = cas_simplify(cas_diff(G, v));
    head("Substitute");
    radians_line();
    snprintf(t, sizeof t, "x = \x06" "0, dx/d%s = \x06" "1", vn);
    WK(t, G, dG);
    cx raw = cas_subst(f, S_X, G);
    snprintf(t, sizeof t, "\xe6\xbb\x06" "0\xa9(\x06" "1) d%s", vn);
    WK(t, raw, dG);
    cx s = trig_roots(raw, v), g = cas_expand(c_mul(s, dG));
    if(cas_error) return fail("Math ERROR", NULL, 0);
    for(int j = 1; j <= 4; j++) {                   /* the same for an angle in the first quarter turn */
        double sv[S_COUNT];
        for(int q = 0; q < S_COUNT; q++) sv[q] = 1.7 + 0.31 * j + 0.17 * q;
        sv[v] = 0.27 * j;
        double x = cas_eval(raw, sv) * cas_eval(dG, sv), y = cas_eval(g, sv);
        if(isfinite(x) && !(fabs(x - y) < 1e-8 * (1 + fabs(x)))) { g = cas_simplify(c_mul(raw, dG)); break; }
    }
    snprintf(t, sizeof t, "= \xe6\xbb\x06" "0 d%s", vn);
    WK(t, g);
    /* k sin²θ cos²θ is (k/4) sin²2θ */
    cx k2 = 0, sc = c_mul(c_powi(c_fn(F_SIN, c_sym(v)), 2), c_powi(c_fn(F_COS, c_sym(v)), 2)), q = simp_div(g, sc);
    if(!cas_error && c_free_of(q, v)) k2 = simp_div(q, c_int(4));
    cas_error = 0;
    if(k2) { g = c_mul(k2, c_powi(c_fn(F_SIN, c_times(2, c_sym(v))), 2)); WK("sin 2\x06" "0 = 2sin \x06" "0 cos \x06" "0:", c_sym(v)); WK(t, g); }
    if(!L) {
        cx I = cas_integrate(half_angles(g, v), v);
        if(!I || cas_error) return fail("Math ERROR", "No exact integral found", 0);
        cas_work("Integrate:", I);
        take();
        snprintf(t, sizeof t, "In %s, +c: ", vn);
        val_l(t, I);
        return true;
    }
    /* the limits: the first angle from 0 that gives each */
    cx lim[2], ends[2] = { L, H };
    for(int i = 0; i < 2; i++) {
        lim[i] = 0;
        static uint8_t const num12[] = { 0, 2, 3, 4, 6 };       /* twelfths of pi */
        for(unsigned j = 0; j < 5 && !lim[i]; j++) {
            cx th = c_mul(c_rat(num12[j], 12), c_sym(S_PI)), y = cas_subst(G, v, th);
            if(!cas_error && isfinite(cas_eval(cas_subst(cas_subst(y, 0, c_int(1)), 1, c_int(1)), NULL)) && zero(c_sub(y, ends[i]))) lim[i] = th;
            cas_error = 0;
        }
        if(!lim[i] && !cas_has_letter(ends[i])) {
            cx r[8];
            bool dec, turn;
            int n = e_roots(c_sub(G, ends[i]), v, 0, DM_PI / 2, r, 8, &dec, &turn);
            if(n) lim[i] = r[0];
        }
        if(!lim[i]) return fail("Math ERROR", "No angle from 0 to " PI DIV "2 gives this limit", 3 + i);
        snprintf(t, sizeof t, "x = \x06" "0: %s = \x06" "1", vn);
        WK(t, ends[i], lim[i]);
    }
    snprintf(t, sizeof t, "= \x06I\x06" "0\x02\x06" "1\x03 \x06" "2 d%s", vn);
    WK(t, lim[0], lim[1], g);
    take();
    snprintf(t, sizeof t, "\xe6\xbb, %s from ", vn);
    { expr_t *e = text_row(lab("")), *w = m2_new(NULL, 0, false);
      bool low = cas_show_lower;
      cas_show_lower = true;
      if(e && w) {
          cursor_t cu = { w, 0 }, c = { e, e->n };
          m2_insert_template(&cu, IT_INTEG);
          expr_t *p = m2_new(NULL, 0, false);
          cx part3[3] = { lim[0], lim[1], g };
          for(int i = 0; i < 3 && p; i++) { m2_clear(p); cas_show(part3[i], p); m2_insert_expr(&cu, p); m2_right(&cu); }
          m2_free(p);
          m2_insert_expr(&c, w);
          m2_insert_string(&c, " d");
          m2_insert_string(&c, vn);
          S->shown(NULL, e);
          e = NULL;
      }
      cas_show_lower = low;
      m2_free(e); m2_free(w);
    }
    part++;
    head("Integrate");
    cx I = trig_int(g, v, lim[0], lim[1]);
    if(!I) return false;
    take();
    val_l("Integral=", I);
    return true;
}
/* a: f, u or x, -, From, To; ch[1]: what the substitution is written as */
static bool e_subst(A, uint8_t const *ch)
{
    if(!a[3][0] != !a[4][0]) return fail("Missing Value", "Fill in both limits, or neither", a[3][0] ? 4 : 3);
    if(!a[2][0]) return fail("Missing Value", "Fill in the substitution", 2);
    static char b[5][200];
    char const *g = strchr(a[2], '=');
    bool isx = ch[1] == 1 || (g && a[2][0] == 'x');
    g = g ? g + 1 : a[2];
    snprintf(b[0], sizeof b[0], "%s", a[0]);
    snprintf(b[3], sizeof b[3], "%s", a[3]);
    snprintf(b[4], sizeof b[4], "%s", a[4]);
    b[2][0] = 0;
    if(isx && (strstr(g, "sin(") || strstr(g, "cos(") || strstr(g, "tan("))) {
        bool r = e_sub_trig((char const (*)[200])b, g);
        if(!r && e_field == 1) e_field = 2;
        return r;
    }
    if(isx) snprintf(b[1], sizeof b[1], "x=%s", g);
    else snprintf(b[1], sizeof b[1], "%s", a[2]);
    radians_line();
    bool r = t_int((char const (*)[200])b, true);
    if(!r && e_field == 1) e_field = 2;
    return r;
}

//--- Locate a Root ---------------------------------------------------------------------------

/* "0.432": half a unit in its last place either side, as exact text; false when it has no decimals */
static bool dp_ends(char const *s, char *lo, char *hi, int size, int *dp)
{
    char const *d = strchr(s, '.');
    double v;
    if(!d || strlen(d + 1) > 8 || lt_value(s, &v) != LT_OK) return false;
    *dp = (int)strlen(d + 1);
    double h = 0.5 * pow(10, -*dp);
    char f[12];
    snprintf(f, sizeof f, "%%.%df", *dp + 1);
    snprintf(lo, size, f, v - h);
    snprintf(hi, size, f, v + h);
    return true;
}
/* a: f, From, To, Root to show, -, g, -, Start, Steps, -; ch: 4 method, 6 start as */
static bool e_root(A, uint8_t const *ch)
{
    static char b[8][200];
    static uint8_t c1[8];
    static uint8_t const from[8] = { 0, 1, 2, 4, 5, 6, 7, 8 };
    for(int i = 0; i < 8; i++) { snprintf(b[i], sizeof b[i], "%s", a[from[i]]); c1[i] = ch[from[i]]; }
    radians_line();
    char t[120];
    if(a[3][0]) {
        int dp = 0;
        double v;                                   /* (its own interval is used: From and To only have to be numbers) */
        for(int i = 1; i < 3; i++) if(a[i][0] && !value_of(a[i], &v, i, "A number")) return false;
        if(!dp_ends(a[3], b[1], b[2], sizeof b[1], &dp)) return fail("Math ERROR", "Root to show: with its decimals, 0.432", 3);
        snprintf(t, sizeof t, "%s to %d d.p.: between %s and %s", a[3], dp, b[1], b[2]);
        line(t, false);
        answer_text(t);
    }
    else if(!a[1][0] && !a[2][0] && !a[7][0]) return fail("Missing Value", "Fill in From and To, or Start", 1);
    bool iter = ch[4] == 1 && a[7][0];
    if(!iter) {
        bool r = t_root((char const (*)[200])b, c1);
        if(!r) for(int i = 0; i < 8; i++) if(e_field == i) { e_field = from[i]; break; }
        return r;
    }
    snprintf(b[6], sizeof b[6], "%s", "");          /* the sign change first, then the iteration here */
    if(b[1][0] && !t_root((char const (*)[200])b, c1)) { if(e_field == 3 || e_field > 3) e_field++; return false; }
    if(!a[5][0]) return fail("Missing Value", "Fill in g(x)", 5);
    double n = 4;
    if(a[8][0] && !value_of(a[8], &n, 8, "Steps: a whole number")) return false;
    if(!(n >= 1 && n <= 20 && n == floor(n))) return fail("Range ERROR", "Steps: a whole number 1 to 20", 8);
    char c[600];
    snprintf(c, sizeof c, "fixedpt(%s,%s,%d)", a[5], a[7], (int)n);
    cas_iter_first = ch[6];
    bool ok = cmd(c, 5);
    cas_iter_first = 1;
    if(!ok) return false;
    head("Iterate x=g(x)");
    put_rows(0, cmd_n);
    cx r = cas_last;
    int m = r && c_type(r) == C_LIST ? c_n(r) : 0;
    for(int i = 1; i < m; i++) {
        int k = i + (ch[6] ? 1 : 0);
        char l[24], z[40];
        snprintf(l, sizeof l, k > 9 ? "x\xe7%d\xe7%d=" : "x\xe7%d=", k > 9 ? k / 10 : k, k % 10);
        if(i > 3 && i < m - 1) continue;            /* the first three and the last */
        double d = cas_eval(c_arg(r, i), NULL);
        if(xs_acc) { fmt_acc(d, z, sizeof z); snprintf(t, sizeof t, "%s%s", l, z); answer_text(i == 1 ? lab(t) : t); }
        else S->value(i == 1 ? lab(l) : l, c_arg(r, i));
    }
    /* where it settles: iterated on, so four steps are never taken for the limit */
    bool ok2 = true;
    double x = m ? cas_eval(c_arg(r, m - 1), NULL) : NAN, p = NAN;
    cmd_free();
    if(!cas_ready()) return false;
    cx G = parse(a[5], 5, &ok2);
    int extra = 0;
    for(; ok2 && extra < 500 && isfinite(x); extra++) { p = x; x = at(G, S_X, p); if(fabs(x - p) < 1e-13 * (1 + fabs(x))) break; }
    part++;
    if(ok2 && isfinite(x) && extra < 500) {
        char z[40];
        int was = xs_acc;
        if(!xs_acc) xs_acc = 6;
        fmt_acc(x, z, sizeof z);
        head("The limit: go on until it settles");
        if(extra > 1) line("Not settled yet above: more steps give", false);
        num(x, 10, c, sizeof c);
        sy("%s = %s (%s)", c, z, acc_name[xs_acc]);
        snprintf(t, sizeof t, "Limit=%s (%s)", z, acc_name[xs_acc]);
        answer_text(lab(t));
        xs_acc = was;
        double h = 1e-5, gd = (at(G, S_X, x + h) - at(G, S_X, x - h)) / (2 * h);
        head(gd > 0 ? "Draw it: a staircase" : "Draw it: a cobweb");
        line("Up from the start to y=g(x),", false);
        line("across to y=x, up or down to y=g(x),", false);
        line("and so on: it closes on where they meet", false);
    }
    else answer_text(lab("It does not settle: no limit"));
    return true;
}

//--- Rates -----------------------------------------------------------------------------------

/* a's fractions that end as decimals written so (27/5 as 5.4), powers left; *any when one was */
static cx dec_tree(cx a, bool *any)
{
    int64_t p, q;
    if(c_type(a) == C_NUM && c_rational(a, &p, &q) && q > 1) {
        double d = (double)p / q * 1e4;
        if(fabs(d - round(d)) > 1e-9) return a;
        *any = true;
        return c_flt((double)p / q);
    }
    if(c_type(a) != C_ADD && c_type(a) != C_MUL && c_type(a) != C_REL) return a;
    if(c_type(a) == C_REL) return c_rel(c_kind(a), c_arg(a, 0), dec_tree(c_arg(a, 1), any));
    cx r = c_type(a) == C_ADD ? c_int(0) : c_int(1);
    for(int i = 0; i < c_n(a); i++) { cx t = dec_tree(c_arg(a, i), any); r = c_type(a) == C_ADD ? c_add(r, t) : c_mul(r, t); }
    return r;
}
/* the least n (to 10^6) that makes f's coefficients in v whole: (0.48-0.1h)/24 is (24-5h)/1200; 0: none, or 1 */
static int whole_times(cx f, int v, cx *nf)
{
    cx c[4];
    int d = cas_poly(cas_expand(f), v, c, 3);
    int64_t n = 1, p, q;
    if(cas_error || d < 1) { cas_error = 0; return 0; }
    for(int i = 0; i <= d; i++) {
        if(!c_rational(c[i], &p, &q)) return 0;
        int64_t g = n, h = q;
        while(h) { int64_t r = g % h; g = h; h = r; }
        n = n / g * q;
        if(n > 1000000) return 0;
    }
    *nf = cas_expand(c_mul(f, c_int(n)));
    return cas_error || n < 2 ? 0 : (int)n;
}
/* the same in the question's letters: V=24h and dV/dt=0.48-0.1h give 1200dh/dt=24-5h (9MA0/02 Oct21 Q14a) */
static bool e_linked(cx Y, cx R, cx X0, int dep, int v, bool given_y)
{
    char dn[4], vn[4], t[80], l[16];
    cx nf;
    snprintf(dn, sizeof dn, "%s", dep < 0 ? "y" : dep < 26 && dep != 24 ? (char const[]){ (char)('A' + dep), 0 } : vname(dep));
    if(dep >= 0 && strchr("SHM", dn[0])) dn[0] += 32;
    snprintf(vn, sizeof vn, "%s", vname(v));
    cx D = cas_simplify(cas_diff(Y, v));
    if(cas_error || c_is(D, 0)) return fail("Math ERROR", "y does not change with x", 0);
    snprintf(l, sizeof l, "d%s/d%s=", dn, vn);
    head(l);
    snprintf(t, sizeof t, "%s = \x06" "0", dn); WK(t, Y);
    snprintf(t, sizeof t, "%s\x06" "0", l); WK(t, D);
    take();
    val_l(l, D);
    next_part();
    snprintf(t, sizeof t, given_y ? "Chain rule: d%s/dt=(d%s/dt)" DIV "(d%s/d%s)" : "Chain rule: d%s/dt=(d%s/d%s)" "\xa9" "(d%s/dt)", given_y ? vn : dn, dn, given_y ? dn : vn, vn);
    head(t);
    bool any = false;
    cx Rd = dec_tree(R, &any);
    snprintf(t, sizeof t, "d%s/dt = \x06" "0", given_y ? dn : vn); WK(t, Rd);
    cx r = cas_simplify(given_y ? c_div(R, D) : c_mul(D, R));
    if(cas_error) return fail("Math ERROR", NULL, -1);
    snprintf(l, sizeof l, "d%s/dt=", given_y ? vn : dn);
    snprintf(t, sizeof t, given_y ? "%s\x01\x06" "0\x02\x06" "1\x03" : "%s\x06" "1\xa9\x06" "0", l); WK(t, Rd, D);
    if(X0) {
        cx w = simp_sub(r, v, X0);
        double d = cas_eval(w, NULL);
        if(cas_error || (!isfinite(d) && !cas_has_letter(w))) return fail("Math ERROR", "Undefined at this value", 3);
        snprintf(t, sizeof t, "%s = \x06" "0: \x06" "1", vn); WK(t, X0, w);
        take();
        val_l(l, w);
        if(isfinite(d)) acc_line(l, d, "");
        return true;
    }
    int n = whole_times(r, v, &nf);
    if(n) { snprintf(t, sizeof t, "\xa9 %d: %d%s\x06" "0", n, n, l); WK(t, nf); }
    take();
    val_l(l, r);
    if(n) { snprintf(t, sizeof t, "%d%s", n, l); S->value(t, nf); }
    return true;
}
/* a: y, -, Rate, At x; ch[1]: the rate given (dy/dt, dx/dt) or none: the rate of change itself, dy/dx at x */
static bool e_rates(A, uint8_t const *ch)
{
    if(ch[1] != 2) {
        if(!a[2][0]) return fail("Missing Value", "Rate: its value", 2);
        bool ok = true;
        cx Y = parse(a[0], 0, &ok), R = parse(a[2], 2, &ok), X0 = a[3][0] ? parse(a[3], 3, &ok) : 0;
        if(!ok) return false;
        int dep = -1;
        if(c_type(Y) == C_REL) {
            if(c_kind(Y) != R_EQ || c_type(c_arg(Y, 0)) != C_SYM) return fail("Syntax ERROR", "As V=24h: one letter, =, then the rest", 0);
            dep = c_kind(c_arg(Y, 0));
            Y = c_arg(Y, 1);
        }
        int v = e_var(Y);
        if(dep < 0 && v == S_X && (!board()->edx || !whole_times(R, v, &(cx){ 0 }))) return t_rates(a, ch);
        if(dep >= 0 && !c_free_of(R, dep)) return fail("Math ERROR", "Write the rate with the other letter", 2);
        cas_show_posfirst = cas_rows_posfirst = true;       /* (24-5h, as printed) */
        ok = e_linked(Y, R, X0, dep, v, ch[1] == 0);
        cas_show_posfirst = cas_rows_posfirst = false;
        return ok;
    }
    if(!a[3][0]) return fail("Missing Value", "At: the moment asked", 3);
    int v = S_X;
    cx D = e_diff(a[0], &v, "dy/dx=");
    if(!D) return e_title ? false : fail("Math ERROR", NULL, 0);
    bool ok = true;
    cx X0 = parse_num(a[3], 3, &ok);
    if(!ok) return false;
    cx r = simp_sub(D, v, X0);
    double d = cas_eval(r, NULL);
    if(cas_error || (!isfinite(d) && !cas_has_letter(r))) return fail("Math ERROR", "Undefined at this value", 3);
    head("Rate of change there");
    char t[60], z[40];
    snprintf(t, sizeof t, "%s = \x06" "0: \x06" "1 = \x06" "2", vname(v));
    cas_work_text("", t, (cx[]){ X0, cas_subst_raw(D, v, X0), r }, 3);
    cas_work_mark_asis();
    take();
    val_l("Rate=", r);
    int64_t p, q;
    if(isfinite(d) && !c_rational(r, &p, &q)) {
        dec_txt(d, z, sizeof z);
        snprintf(t, sizeof t, "= %s (%s)", z, acc_name[xs_acc ? xs_acc : 1]);
        line(t, false);
        answer_text(t);
    }
    if(isfinite(d)) { line(d > 0 ? "Positive: increasing" : d < 0 ? "Negative: decreasing" : "0: stationary", false); }
    return true;
}

//--- Trig Equation ---------------------------------------------------------------------------

/* the distinct angles inside sin, cos, tan of v: each is a x + p; false when one is not */
static bool angles_in(cx f, int v, cx *ang, int *n)
{
    if(c_type(f) == C_FN && !c_free_of(f, v)) {
        int k = c_kind(f);
        if(k != F_SIN && k != F_COS && k != F_TAN) return false;
        cx u = c_arg(f, 0);
        if(!c_free_of(cas_simplify(cas_diff(u, v)), v)) return false;
        for(int i = 0; i < *n; i++) if(!c_cmp(ang[i], u)) return true;
        if(*n > 3) return false;
        ang[(*n)++] = u;
        return true;
    }
    if(c_type(f) == C_SYM && c_kind(f) == v) return false;              /* x outside a sin: not one of these */
    for(int i = 0; i < c_n(f); i++) if(!angles_in(c_arg(f, i), v, ang, n)) return false;
    return true;
}
/* f with tan u = sin u/cos u and an angle twice the base one opened out */
static cx in_sc(cx f, cx base, int v, int *used)
{
    if(c_free_of(f, v)) return f;
    if(c_type(f) == C_FN) {
        cx u = c_arg(f, 0), sn = c_fn(F_SIN, base), cn = c_fn(F_COS, base);
        bool twice = c_cmp(u, base) != 0;
        cx s = twice ? c_times(2, c_mul(sn, cn)) : sn, c = twice ? c_add(c_times(2, c_powi(cn, 2)), c_int(-1)) : cn;
        int k = c_kind(f);
        if(k == F_TAN) *used |= 1;
        if(twice && k != F_COS) *used |= 2;
        if(twice && k != F_SIN) *used |= 4;
        return k == F_SIN ? s : k == F_COS ? c : c_div(s, c);
    }
    if(c_type(f) == C_POW) return c_pow(in_sc(c_arg(f, 0), base, v, used), c_arg(f, 1));
    cx r = c_type(f) == C_ADD ? c_int(0) : c_int(1);
    if(c_type(f) != C_ADD && c_type(f) != C_MUL) return f;
    for(int i = 0; i < c_n(f); i++) { cx t = in_sc(c_arg(f, i), base, v, used); r = c_type(f) == C_ADD ? c_add(r, t) : c_mul(r, t); }
    return r;
}
/* m (rows x n, n <= 7) z = 0: z when there is just one such line of answers */
static bool one_null(double m[][7], int rows, int n, double *z)
{
    int col[7], rk = 0;
    for(int j = 0; j < n; j++) col[j] = j;
    double big = 0;
    for(int k = 0; k < n && k < rows; k++) {
        int pr = k, pc = k;
        for(int i = k; i < rows; i++) for(int j = k; j < n; j++) if(fabs(m[i][col[j]]) > fabs(m[pr][col[pc]])) { pr = i; pc = j; }
        double p = m[pr][col[pc]];
        if(!k) big = fabs(p);
        if(fabs(p) <= 1e-9 * big) break;
        for(int j = 0; j < n; j++) { double t = m[k][j]; m[k][j] = m[pr][j]; m[pr][j] = t; }
        int t = col[k]; col[k] = col[pc]; col[pc] = t;
        for(int i = k + 1; i < rows; i++) { double q = m[i][col[k]] / p; for(int j = k; j < n; j++) m[i][col[j]] -= q * m[k][col[j]]; }
        rk++;
    }
    if(rk != n - 1) return false;
    z[col[n - 1]] = 1;
    for(int k = n - 2; k >= 0; k--) {
        double s = 0;
        for(int j = k + 1; j < n; j++) s += m[k][col[j]] * z[col[j]];
        z[col[k]] = -s / m[k][col[k]];
    }
    return true;
}
/* z[0..n-1] as whole numbers in their lowest terms, z[first] > 0 */
static bool whole_set(double *z, int n)
{
    double lead = 0;
    for(int i = 0; i < n; i++) if(fabs(z[i]) > fabs(lead)) lead = z[i];
    if(lead == 0) return false;
    for(int i = 0; i < n; i++) if(fabs(z[i] / lead) < 1e-9) z[i] = 0;
    double small = lead;
    for(int i = 0; i < n; i++) if(z[i] != 0 && fabs(z[i]) < fabs(small)) small = z[i];
    int first = 0;
    while(z[first] == 0) first++;
    if((small < 0) != (z[first] < 0)) small = -small;
    for(int d = 1; d <= 60; d++) {
        bool ok = true;
        for(int i = 0; i < n && ok; i++) { double w = z[i] / small * d; ok = fabs(w - round(w)) < 1e-6 * (1 + fabs(w)) && fabs(w) < 1e6; }
        if(!ok) continue;
        for(int i = 0; i < n; i++) z[i] = round(z[i] / small * d);
        return true;
    }
    return false;
}
#define NSMP 14
/* (cas_eval works in radians whatever the unit) */
static double smp(int i, int v, cx base)        /* sample angles away from the axes, the base angle 12..75 degrees in turn */
{
    double k = at(cas_diff(base, v), v, 0), u = 12.3 + 23.7 * i + (i % 3) * 5.1;
    return u * DM_PI / 180 / (k != 0 ? k : 1);
}
/* h sin^i cos^j of the base angle at a sample */
static double times_sc(double h, double x, cx base, int v, int i, int j)
{
    return h * pow(at(c_fn(F_SIN, base), v, x), i) * pow(at(c_fn(F_COS, base), v, x), j);
}
static void identities(int used, cx base)
{
    if(used & 1) WK("Use tan \x06" "0 = \x01sin \x06" "0\x02" "cos \x06" "0\x03", base);
    if(used & 2) WK(used & 1 ? "and sin \x06" "1 = 2 sin \x06" "0 cos \x06" "0" : "Use sin \x06" "1 = 2 sin \x06" "0 cos \x06" "0", base, cas_simplify(c_times(2, base)));
    if(used & 4) WK(used & 3 ? "and cos \x06" "1 = 2cos\xe5\xc2\x06" "0 - 1" : "Use cos \x06" "1 = 2cos\xe5\xc2\x06" "0 - 1", base, cas_simplify(c_times(2, base)));
}
/* the equation h = 0 (E as typed) as sin^i cos^j (a quadratic or cubic in sin or cos) = 0, in lines: false when it
   is not one, or its numbers are not whole */
static bool one_function(cx E, cx h, cx base, int v)
{
    static int8_t const try[][2] = { {0,0}, {0,1}, {0,2}, {1,0}, {1,1}, {-1,0}, {-1,1}, {-1,2}, {0,-1}, {1,2}, {2,0}, {0,3}, {-1,-1}, {-1,3} };
    for(unsigned q = 0; q < sizeof try / 2; q++) for(int w = 0; w < 2; w++) for(int deg = 1; deg <= 3; deg++) {
        double m[NSMP][7], z[7];
        for(int r = 0; r < NSMP; r++) {
            double x = smp(r, v, base), g = at(c_fn(w ? F_SIN : F_COS, base), v, x), p = 1;
            for(int k = deg; k >= 0; k--) { m[r][k] = p; p *= g; }
            m[r][deg + 1] = -times_sc(at(h, v, x), x, base, v, try[q][0], try[q][1]);
            if(!isfinite(m[r][deg + 1])) return false;
        }
        if(!one_null(m, NSMP, deg + 2, z) || fabs(z[deg + 1]) < 1e-9) continue;
        if(!whole_set(z, deg + 1) || z[0] == 0) return false;
        int used = 0;
        cx G = c_fn(w ? F_SIN : F_COS, base), P = c_int(0), sc = in_sc(c_kind(E) == R_EQ ? c_arg(E, 0) : h, base, v, &used), sr = in_sc(c_arg(E, 1), base, v, &used);
        for(int k = 0; k <= deg; k++) P = c_add(P, c_mul(c_int((int64_t)z[k]), c_powi(G, deg - k)));
        cx out = c_mul(c_powi(c_fn(F_SIN, base), -try[q][0] > 0 ? -try[q][0] : 0), c_powi(c_fn(F_COS, base), -try[q][1] > 0 ? -try[q][1] : 0));
        identities(used, base);
        if(used) WK("\x06" "0 = \x06" "1", sc, sr);
        if(try[q][0] > 0 || try[q][1] > 0)
            WK("\xa9 \x06" "0, and use \x06" "1:", c_mul(c_powi(c_fn(F_SIN, base), try[q][0] > 0 ? try[q][0] : 0), c_powi(c_fn(F_COS, base), try[q][1] > 0 ? try[q][1] : 0)),
               c_rel(R_EQ, c_powi(c_fn(w ? F_COS : F_SIN, base), 2), c_add(c_int(1), c_neg(c_powi(G, 2)))));
        else WK("Use \x06" "0:", c_rel(R_EQ, c_powi(c_fn(w ? F_COS : F_SIN, base), 2), c_add(c_int(1), c_neg(c_powi(G, 2)))));
        if(c_is(out, 1)) WK("\x06" "0 = 0", P); else WK("\x06" "0(\x06" "1) = 0", out, P);
        cx U = c_sym(20), pu = c_int(0);
        for(int k = 0; k <= deg; k++) pu = c_add(pu, c_mul(c_int((int64_t)z[k]), c_powi(U, deg - k)));
        cx fc = cas_factor(pu);
        if(fc && !cas_error && c_type(fc) == C_MUL) WK("\x06" "0 = 0", cas_subst(c_is(out, 1) ? fc : c_mul(out, fc), 20, G));
        cas_error = 0;
        return true;
    }
    return false;
}
static void fns_in(cx f, int v, cx *fn, int *nf)
{
    if(c_type(f) == C_FN && !c_free_of(f, v)) {
        for(int i = 0; i < *nf; i++) if(!c_cmp(fn[i], f)) return;
        if(*nf < 4) fn[(*nf)++] = f;
        return;
    }
    for(int i = 0; i < c_n(f); i++) fns_in(c_arg(f, i), v, fn, nf);
}
/* P sin u + Q cos u = 0 from shifted angles: the compound-angle lines, then tan u: the exact value, or 0 */
static cx to_tan(cx E, cx h, int v, cx const *ang, int na, cx *u)
{
    cx a = cas_simplify(cas_diff(ang[0], v)), rt = cas_angle_unit == 1 ? c_int(90) : cas_angle_unit ? c_int(100) : c_mul(c_rat(1, 2), c_sym(S_PI));
    bool moved = false;
    for(int i = 0; i < na; i++) {
        if(c_cmp(cas_simplify(cas_diff(ang[i], v)), a)) return 0;
        if(!c_is(simp_sub(ang[i], v, c_int(0)), 0)) moved = true;
    }
    { int64_t p, q; if(!moved || !c_rational(a, &p, &q)) return 0; }
    *u = c_mul(a, c_sym(v));
    cx hr = cas_trig_radians(h), sr = cas_trig_radians(c_fn(F_SIN, *u)), cr = cas_trig_radians(c_fn(F_COS, *u));
    cx Q = simp_sub(hr, v, c_int(0)), P = simp_sub(hr, v, simp_div(rt, a));
    if(cas_error || c_is(P, 0) || c_is(Q, 0)) { cas_error = 0; return 0; }
    for(int i = 0; i < 6; i++) {
        double x = 0.37 + 1.13 * i, y = cas_eval(P, NULL) * at(sr, v, x) + cas_eval(Q, NULL) * at(cr, v, x);
        if(!(fabs(at(hr, v, x) - y) < 1e-8 * (1 + fabs(y)))) return 0;
    }
    cx t = cas_tidy_surd(cas_simplify(c_neg(c_div(Q, P))));
    if(!t || cas_error) { cas_error = 0; return 0; }
    cx fn[4];
    int nf = 0;
    fns_in(E, v, fn, &nf);
    for(int i = 0; i < nf; i++) {
        cx p = simp_sub(c_arg(fn[i], 0), v, c_int(0));
        if(c_is(p, 0)) continue;
        bool neg = cas_eval(p, NULL) < 0, sn = c_kind(fn[i]) == F_SIN;
        cx m = neg ? cas_simplify(c_neg(p)) : p, cv = cas_simplify(cas_trig_radians(c_fn(F_COS, m))), sv = cas_simplify(cas_trig_radians(c_fn(F_SIN, m)));
        WK(sn ? neg ? "\x06" "0 = sin \x06" "1 cos \x06" "2 - cos \x06" "1 sin \x06" "2" : "\x06" "0 = sin \x06" "1 cos \x06" "2 + cos \x06" "1 sin \x06" "2"
              : neg ? "\x06" "0 = cos \x06" "1 cos \x06" "2 + sin \x06" "1 sin \x06" "2" : "\x06" "0 = cos \x06" "1 cos \x06" "2 - sin \x06" "1 sin \x06" "2", fn[i], *u, m);
        WK(sn == !neg ? sn ? "= \x06" "0 sin \x06" "2 + \x06" "1 cos \x06" "2" : "= \x06" "0 cos \x06" "2 + \x06" "1 sin \x06" "2"
                      : sn ? "= \x06" "0 sin \x06" "2 - \x06" "1 cos \x06" "2" : "= \x06" "0 cos \x06" "2 - \x06" "1 sin \x06" "2", cv, sv, *u);
    }
    if(cas_eval(P, NULL) < 0) P = cas_simplify(c_neg(P)); else Q = cas_simplify(c_neg(Q));
    WK("Collect: (\x06" "0) sin \x06" "2 = (\x06" "1) cos \x06" "2", P, Q, *u);
    WK(DIV " cos \x06" "0: tan \x06" "0 = \x06" "1", *u, t);
    return t;
}
/* the form part (a) gives, with letters to find or none: 1 shown, 0 not */
static int to_form(cx h, cx T, cx base, int v)
{
    int let[4], nl = 0;
    for(int s = 0; s < S_PI; s++) if(s != v && !c_free_of(T, s)) { if(nl == 4) return 0; let[nl++] = s; }
    cx t0 = T, tl[4];
    for(int i = 0; i < nl; i++) t0 = cas_subst(t0, let[i], c_int(0));
    for(int i = 0; i < nl; i++) {
        tl[i] = T;
        for(int j = 0; j < nl; j++) tl[i] = cas_subst(tl[i], let[j], c_int(i == j));
        if(!c_free_of(cas_simplify(cas_diff(T, let[i])), let[i])) return 0;
    }
    bool has0 = false;
    for(int r = 0; r < 4; r++) if(fabs(at(t0, v, smp(r, v, base))) > 1e-9) has0 = true;
    static int8_t const ex[] = { 0, 1, -1, 2, -2, 3 };
    for(int p = 0; p < 6; p++) for(int q = 0; q < 6; q++) {
        double m[NSMP][7], z[7];
        int n = 0;
        for(int r = 0; r < NSMP; r++) {
            double x = smp(r, v, base);
            n = 0;
            for(int i = 0; i < nl; i++) m[r][n++] = at(tl[i], v, x);
            for(int i = 0; i < nl; i++) if(has0) m[r][i] -= at(t0, v, x);
            if(has0) m[r][n++] = at(t0, v, x);
            m[r][n++] = -times_sc(at(h, v, x), x, base, v, ex[p], ex[q]);
            if(!isfinite(m[r][n - 1])) return 0;
        }
        if(!one_null(m, NSMP, n, z) || fabs(z[n - 1]) < 1e-9) continue;
        cx F = T, val[4];
        if(has0) {
            if(fabs(z[nl]) < 1e-9) continue;
            for(int i = 0; i < nl; i++) {
                double d = z[i] / z[nl];
                int den = 1;
                while(den < 60 && fabs(d * den - round(d * den)) > 1e-7) den++;
                val[i] = den < 60 ? c_rat((int64_t)round(d * den), den) : c_flt(d);
            }
        }
        else {
            if(!whole_set(z, nl)) continue;
            for(int i = 0; i < nl; i++) val[i] = c_int((int64_t)z[i]);
        }
        for(int i = 0; i < nl; i++) F = cas_subst(F, let[i], val[i]);
        WK("In the form asked: \x06" "0 = 0", F);
        head("Show that");
        take();
        for(int i = 0; i < nl; i++) { char l[24]; snprintf(l, sizeof l, "%s=", vname(let[i])); S->value(i ? l : lab(l), val[i]); }
        if(!nl) answer_text(lab("Shown"));
        return 1;
    }
    return 0;
}
/* "Given that x is obtuse": which root is which, when both kinds are there */
static bool trig_roots_named(A)
{
    if(!t_trig(a)) return false;
    cx r = cas_last, k[2][8];
    int n[2] = { 0, 0 };
    if(!r || c_type(r) != C_LIST) return true;
    double turn = cas_eval(cas_trig_half(), NULL);
    for(int i = 0; i < c_n(r); i++) {
        cx q = c_arg(r, i);
        double d = cas_eval(q, NULL);
        int o = d > turn / 2 + 1e-9;
        if(d > 1e-9 && d < turn - 1e-9 && fabs(d - turn / 2) > 1e-9 && n[o] < 8) k[o][n[o]++] = q;
    }
    if(n[0] != 1 || n[1] != 1) return true;
    WK("Acute: \x06" "0. Obtuse: \x06" "1", k[0][0], k[1][0]);
    take();
    return true;
}
static bool e_trig(A)
{
    if(!cas_ready()) return false;
    bool ok = true;
    cx E = parse(a[0], 0, &ok), T = a[3][0] ? parse(a[3], 3, &ok) : 0;
    if(!ok) return false;
    int v = !c_free_of(E, S_X) ? S_X : S_THETA;
    if(c_type(E) != C_REL || c_kind(E) != R_EQ) return trig_roots_named(a);
    cx h = c_add(c_arg(E, 0), c_neg(c_arg(E, 1))), ang[4], u = 0;
    int na = 0;
    if(!angles_in(h, v, ang, &na) || !na) { cas_error = 0; return trig_roots_named(a); }
    if(T) T = c_type(T) == C_REL ? c_add(c_arg(T, 0), c_neg(c_arg(T, 1))) : T;
    static char b[5][200];
    snprintf(b[0], sizeof b[0], "%s", a[0]);
    snprintf(b[1], sizeof b[1], "%s", a[1]);
    snprintf(b[2], sizeof b[2], "%s", a[2]);
    b[3][0] = b[4][0] = 0;
    int nw = cas_work_n();
    /* EDXFIX2: "hence solve" (9MA0/01 Oct21 Q10b): a side that is tan 2x by the identity of part (a), first */
    for(int i = 0; i < 2 && !T; i++) {
        double bad[6], turn = ev_angle == ANGLE_DEG ? 360 : ev_angle == ANGLE_GRA ? 400 : 2 * DM_PI;
        cx w, o = c_arg(E, 1 - i);
        int nb = cas_ratio_tan(c_arg(E, i), &w, bad, 6);
        if(nb < 0) continue;
        double p0 = at(w, v, 0), p1 = at(w, v, 1) - p0;
        cx Or = cas_trig_radians(o);
        for(int j = 0; j < nb; j++) for(int k = 0; k < 8; k++) {        /* (a root the cancelled bracket would let in) */
            double x = (atan(bad[j]) * turn / (2 * DM_PI) + k * turn / 2 - p0) / p1;
            if(!(fabs(at(Or, v, x) - bad[j]) > 1e-7)) nb = -1;
        }
        if(cas_error || nb < 0) { cas_error = 0; cas_work_trim(nw); break; }
        cx eq = c_rel(R_EQ, c_fn(F_TAN, w), o);
        line("The identity first", true);
        WK("So \x06" "0", eq);
        take();
        ascii_of(eq, b[0], sizeof b[0]);
        return trig_roots_named((char const (*)[200])b);
    }
    cx t = to_tan(E, h, v, ang, na, &u);
    if(t) {
        if(T) {
            /* the target must be the same tan */
            bool same = true;
            cx tu = c_add(c_fn(F_TAN, u), c_neg(t));
            double k = NAN;
            for(int i = 0; i < 6 && same; i++) { double x = smp(i, v, u), r = at(T, v, x) / at(tu, v, x); if(i && !(fabs(r - k) < 1e-7 * (1 + fabs(k)))) same = false; k = r; }
            if(!same) { cas_work_trim(nw); return trig_roots_named(a); }
            cas_error = 0;
            head("Show that");
            take();
            answer_text(lab("Shown"));
        }
        else { line("Write it with tan", true); take(); }
        part += T != 0;
        cx eq = c_rel(R_EQ, c_fn(F_TAN, u), t);
        ascii_of(eq, b[0], sizeof b[0]);
        return trig_roots_named((char const (*)[200])b);
    }
    cas_work_trim(nw);
    /* one angle, or one and its double */
    cx base = ang[0];
    for(int i = 1; i < na; i++) if(fabs(at(cas_diff(ang[i], v), v, 0)) < fabs(at(cas_diff(base, v), v, 0))) base = ang[i];
    for(int i = 0; i < na; i++) if(c_cmp(ang[i], base) && c_cmp(cas_simplify(c_div(ang[i], base)), c_int(2))) base = 0, i = na;
    if(cas_error || !base) { cas_error = 0; return trig_roots_named(a); }
    if(T) {
        bool lines = one_function(E, h, base, v);
        if(!lines) cas_work_trim(nw);
        if(!to_form(h, T, base, v)) { cas_work_trim(nw); return trig_roots_named(a); }
        part++;
        return trig_roots_named((char const (*)[200])b);
    }
    /* its own lines already: "In one function", "Factorise" */
    char c[500];
    snprintf(c, sizeof c, "trigsolve(%s,%s,%s,%s)", a[0], v == S_X ? "x" : "theta", a[1], a[2]);
    bool said = !cmd(c, 0) || na < 1 || row_with("In one function", 0) < cmd_n || row_with("Factorise", 0) < cmd_n || (na == 1 && row_with("tan=sin", 0) < cmd_n);
    cmd_free();
    if(said || !cas_ready()) return trig_roots_named(a);
    E = parse(a[0], 0, &ok);
    h = c_add(c_arg(E, 0), c_neg(c_arg(E, 1)));
    na = 0;
    angles_in(h, v, ang, &na);
    base = ang[0];
    for(int i = 1; i < na; i++) if(fabs(at(cas_diff(ang[i], v), v, 0)) < fabs(at(cas_diff(base, v), v, 0))) base = ang[i];
    nw = cas_work_n();
    if(one_function(E, h, base, v)) { line("In one function", true); take(); }
    else cas_work_trim(nw);
    return trig_roots_named(a);
}

//--- R Form, Sine or Cosine Model, Exponential Model ------------------------------------------

/* s with its angle (0.5t, the same in every sin and cos) as x: "3+4cos(0.5t)-2sin(0.5t)" into out as 3+4cos(x)-2sin(x),
   and the angle in w; false: it is in x already, or not of that kind (out, w untouched) */
static bool angle_out(char const *s, char *out, char *w, int size)
{
    if(!cas_ready()) return false;
    cx f = cas_parse(s), ang[4];
    int n = 0, v = f && !cas_error ? e_var(f) : -1;
    /* (a constant's letter comes after the angle's in e_var's order, or is outside) */
    for(int i = 0; v >= 0 && i < S_PI && !(angles_in(f, v, ang, &n) && n); i++) { n = 0; v = !c_free_of(f, i) ? i : v; }
    bool ok = !cas_error && v >= 0 && n == 1 && !(c_type(ang[0]) == C_SYM && v == S_X);
    if(ok) {
        cx g = cas_subst(f, v, c_div(c_sub(c_sym(S_K1), cas_subst(ang[0], v, c_int(0))), cas_simplify(cas_diff(ang[0], v))));
        g = cas_subst(cas_simplify(g), S_K1, c_sym(S_X));
        ok = !cas_error && c_free_of(g, v == S_X ? S_K1 : v) && ascii_of(g, out, size) && ascii_of(ang[0], w, size);
    }
    cas_error = 0;
    return ok;
}
static bool r_below(cx E, cx F, cx W, double lev, int form);
static void r_middle(cx F, cx W);
/* its constants when the angle was typed too: the fields rewritten in x, then e_rform1 */
static bool e_rform1(A, uint8_t const *ch);
static bool e_rform(A, uint8_t const *ch)
{
    char (*b)[200] = malloc(8 * sizeof *b), w[2][200] = { "", "" };       /* (the heap: static memory is nearly full) */
    if(!b) return fail("Memory ERROR", NULL, -1);
    memcpy(b, a, 8 * sizeof *b);
    bool e = angle_out(a[0], b[0], w[0], 200), m = a[2][0] && angle_out(a[2], b[2], w[1], 200);
    if(e || m) {
        if(e && m && strcmp(w[0], w[1])) { free(b); return fail("Math ERROR", "The two angles are not the same", 2); }
        rf_w = w[!e]; rf_e = e ? a[0] : NULL;
        if(!a[4][0]) snprintf(b[4], 200, "%s", rf_w);
        else {                                      /* both 2x and "x stands for 2x": the same, or not to be told */
            bool ok = cas_ready();
            cx W = parse(rf_w, 0, &ok), V = parse(a[4], 4, &ok);
            if(ok && !zero(c_sub(W, V))) ok = fail("Math ERROR", "The angle is typed already:\nleave x stands for empty", 4);
            if(!ok) { rf_w = NULL; free(b); return false; }
        }
    }
    bool ok = e_rform1((char const (*)[200])b, ch);
    rf_w = NULL;
    free(b);
    return ok;
}
/* AQA's three rows, the angle typed as printed too */
static bool a_rform(A, uint8_t const *ch)
{
    char (*b)[200] = malloc(3 * sizeof *b), w[2][200] = { "", "" };
    if(!b) return fail("Memory ERROR", NULL, -1);
    memcpy(b, a, 3 * sizeof *b);
    bool e = angle_out(a[0], b[0], w[0], 200), m = a[2][0] && angle_out(a[2], b[2], w[1], 200);
    bool same = !(e && m && strcmp(w[0], w[1]));
    rf_w = e || m ? w[!e] : NULL; rf_e = e ? a[0] : NULL;
    bool done = same && t_rform((char const (*)[200])b, ch);
    rf_w = NULL;
    free(b);
    return same ? done : fail("Math ERROR", "The two angles are not the same", 2);
}
/* a: Expression, (Form), Max min of, Its greatest is, x stands for, Value at t, Below; ch[1] the form. "R = A + 140cos(30t) -
   480sin(30t), its maximum is 1500": A, the least value, and the times */
static bool e_rform1(A, uint8_t const *ch)
{
    if(!a[3][0] && !a[4][0] && !a[5][0] && !a[6][0]) {
        /* a letter in Max, min of: the greatest value given finds it */
        if(!a[2][0] || !cas_ready()) return t_rform(a, ch);
        bool ok = true;
        cx F = parse(a[2], 2, &ok);
        if(!ok) return false;
        if(e_other(F, S_X) >= 0) return fail("Missing Value", "A letter in it: fill in Its greatest is", 3);
        return t_rform(a, ch);
    }
    static char b[8][200];
    for(int i = 0; i < 8; i++) b[i][0] = 0;
    snprintf(b[0], 200, "%s", a[0]);
    if(a[2][0]) {                                   /* the model's own greatest and least; with a letter in it they come below */
        if(!cas_ready()) return false;
        bool ok = true;
        cx F = parse(a[2], 2, &ok);
        if(!ok) return false;
        if(e_other(F, S_X) < 0) snprintf(b[2], 200, "%s", a[2]);
    }
    if(!t_rform((char const (*)[200])b, ch)) return false;
    if(!cas_ready()) return false;
    bool ok = true, deg = ev_angle == ANGLE_DEG;
    cx E = parse(a[0], 0, &ok), F = a[2][0] ? parse(a[2], 2, &ok) : E, W = a[4][0] ? parse(a[4], 4, &ok) : 0;
    if(!ok) return false;
    double q = deg ? 90 : DM_PI / 2, rad = deg ? DM_PI / 180 : 1;
    cx Er = cas_trig_radians(E), Fr = cas_trig_radians(F);
    double c0 = at(Er, S_X, 0), s0 = at(Er, S_X, q), R = hypot(s0, c0), phi = atan2(s0, c0) / rad;
    int L = e_other(F, S_X);
    char t[200], n1[40], n2[40], n3[40];
    cx M = 0;
    if(L >= 0) {
        if(!a[3][0]) return fail("Missing Value", "A letter in it: fill in Its greatest is", 3);
        M = parse_num(a[3], 3, &ok);
        if(!ok) return false;
        /* linear in the letter, and in the expression: F = p + r E */
        cx F0 = cas_subst(Fr, L, c_int(0)), F1 = cas_subst(Fr, L, c_int(1));
        double xb = phi, x2 = phi + 2 * q, top = at(F0, S_X, xb), bot = at(F0, S_X, x2), k = at(F1, S_X, xb) - top;
        if(!isfinite(top) || !isfinite(bot) || fabs(k) < 1e-12 || fabs(at(F1, S_X, x2) - bot - k) > 1e-9 * (1 + fabs(k)) || fabs(at(cas_subst(Fr, L, c_int(3)), S_X, xb) - top - 3 * k) > 1e-7 * (1 + fabs(top)))
            return fail("Math ERROR", "Max, min of: the letter must be added on, as A+...", 2);
        double hi = top > bot ? top : bot, v = (cas_eval(M, NULL) - hi) / k;
        part_head("The constant from the greatest value");
        num(R, 10, n1, sizeof n1); num(hi, 10, n2, sizeof n2); num(v, 10, n3, sizeof n3);
        sy("The R form is at most %s", n1);
        char ln[3] = { (char)(L < 26 ? 'A' + L : 'n'), 0 };
        if(fabs(k - 1) < 1e-12) snprintf(t, sizeof t, "Greatest: %s + %s = \x06" "0, so %s = %s", ln, n2, ln, n3);
        else snprintf(t, sizeof t, "Greatest = \x06" "0, so %s = %s", ln, n3);
        WK(t, M);
        cx V = fabs(v - round(v)) < 1e-9 ? c_int((int64_t)round(v)) : c_flt(v);
        F = cas_subst(F, L, V); Fr = cas_trig_radians(F);
        cx sh = W ? cas_subst(F, S_X, W) : F;
        WK("Model: \x06" "0", sh);
        take();
        snprintf(t, sizeof t, "%s=", ln);
        val_l(t, V);
        fmt_acc(at(Fr, S_X, top > bot ? x2 : xb), n1, sizeof n1);
        snprintf(t, sizeof t, "Least=%s", n1); answer_text(t);
        S->value("Model: ", sh);
    }
    else if(a[3][0]) return fail("Math ERROR", "Its greatest is: for a letter in Max, min of", 3);
    if(!W && !a[5][0] && !a[6][0]) return true;
    bool model = W != 0;
    if(!W) W = c_sym(S_X);
    int v = e_var(W);
    cx k = cas_simplify(cas_diff(W, v)), p0 = cas_simplify(cas_subst(W, v, c_int(0)));
    if(cas_error || !c_free_of(k, v) || c_is(k, 0)) { cas_error = 0; return fail("Math ERROR", "x stands for: like 30t or 2t+10", 4); }
    double kv = cas_eval(k, NULL), pv = cas_eval(p0, NULL), turn = 4 * q, per = turn / fabs(kv);
    double xm[2] = { phi, phi + 2 * q };
    bool up = L < 0 || at(Fr, S_X, xm[0]) >= at(Fr, S_X, xm[1]);
    next_part();
    line("When it is greatest and least", true);
    for(int i = 0; i < 2; i++) {
        double tv = L >= 0 ? turn_first((xm[i] - pv) / kv, per) : rf_first(i, kv, pv, turn);
        double ang = kv * tv + pv;
        fmt_acc(tv, n1, sizeof n1); num(ang, 7, n2, sizeof n2);
        snprintf(t, sizeof t, "%s: \x06" "0 = %s%s, %s = %s", (i == 0) == up ? "Greatest" : "Least", n2, deg ? DEG : "", vname(v), n1);
        WK(t, W);
        snprintf(t, sizeof t, "%s first at %s=%s", (i == 0) == up ? "Greatest" : "Least", vname(v), n1);
        take();
        answer_text(i ? t : lab(t));
    }
    num(per, 10, n1, sizeof n1);
    snprintf(t, sizeof t, "and again every %s%s\xb9\x06" "0 = %s", deg ? "360" : "2" PI, deg ? DEG : "", n1);
    WK(t, k);
    take();
    if(a[5][0]) {
        cx T = parse_num(a[5], 5, &ok);
        if(!ok) return false;
        next_part();
        double tv = cas_eval(T, NULL), yv = at(Fr, S_X, kv * tv + pv);
        head("Its value then");
        num(yv, 7, n1, sizeof n1);
        snprintf(t, sizeof t, "%s = \x06" "0: \x06" "1 = %s", vname(v), n1);
        WK(t, T, cas_subst(F, S_X, cas_subst_raw(W, v, T)));
        take();
        ans_num("Value=", yv, "");
    }
    if(a[6][0]) {
        double lev;
        if(!value_of(a[6], &lev, 6, "A number")) return false;
        if(!r_below(Er, Fr, W, lev, ch[1] < 4 ? ch[1] : 0)) return false;
    }
    if(model) r_middle(Fr, W);
    return true;
}
/* "P is below the water level for T seconds in a turn" (9MA0/02 Oct21 Q15c): F = p + r E below lev, E = R cos(x-phi) in
   the form asked; x = W(t). E, F in radians of the setting's x */
static bool r_below(cx E, cx F, cx W, double lev, int form)
{
    bool deg = ev_angle == ANGLE_DEG;
    double q = deg ? 90 : DM_PI / 2, rad = deg ? DM_PI / 180 : 1, c0 = at(E, S_X, 0), s0 = at(E, S_X, q), phi = atan2(s0, c0) / rad;
    double top = at(F, S_X, phi), bot = at(F, S_X, phi + 2 * q), p = (top + bot) / 2, r = (top - bot) / 2;
    for(int i = 0; i < 9; i++) { double x = phi + 4 * q * i / 7.3; if(!(fabs(at(F, S_X, x) - p - r * cos((x - phi) * rad)) < 1e-8 * (1 + fabs(p) + fabs(r)))) return fail("Math ERROR", "Below: only for a number+the expression", 6); }
    int v = e_var(W);
    double kv = cas_eval(cas_diff(W, v), NULL), pv = cas_eval(cas_subst(W, v, c_int(0)), NULL), per = 4 * q / fabs(kv), c = (lev - p) / r;
    char t[200], n[8][40];
    char const *u = deg ? DEG : "", *vn = vname(v), *fn = form < 2 ? "sin" : "cos";
    next_part();
    num(lev, 10, n[0], 40);
    snprintf(t, sizeof t, "Below %s, in each turn", n[0]);
    head(t);
    if(fabs(c) >= 1) {
        bool all = fmax(top, bot) < lev;
        snprintf(t, sizeof t, all ? "It is always below %s" : "It is never below %s", n[0]);
        line(t, false); answer_text(lab(t));
        return true;
    }
    /* the form's own angle x+sh: E = R sin(x+sh) or R cos(x+sh) */
    double turn = 4 * q, sh = fmod(form < 2 ? q - phi : -phi, turn);
    if(sh > turn / 2) sh -= turn;
    if(sh < -turn / 2) sh += turn;
    double a0 = (form < 2 ? asin(c) : acos(c)) / rad, u1, u2;       /* below from u1 to u2 */
    if(form < 2) { u1 = r > 0 ? 2 * q - a0 : a0; u2 = r > 0 ? turn + a0 : 2 * q - a0; }
    else { u1 = r > 0 ? a0 : -a0; u2 = r > 0 ? turn - a0 : a0; }
    double t1 = (u1 - sh - pv) / kv, t2 = (u2 - sh - pv) / kv;
    if(t1 > t2) { double z = t1; t1 = t2; t2 = z; z = u1; u1 = u2; u2 = z; }
    double by = -floor(t1 / per + 1e-12);
    t1 += by * per; t2 += by * per; u1 += by * per * kv; u2 += by * per * kv;
    double x1 = kv * t1 + pv, xm = kv * (t1 + t2) / 2 + pv;         /* (checked on the model itself) */
    if(fabs(at(F, S_X, x1) - lev) > 1e-7 * (1 + fabs(lev) + fabs(r)) || at(F, S_X, xm) > lev) return fail("Math ERROR", NULL, 6);
    num(fabs(p), 6, n[1], 40); num(fabs(r) * 1, 6, n[2], 40); num(fabs(sh), 4, n[3], 40); num(c, 4, n[4], 40);
    char an[80];
    cx sg = fabs(sh) < 1e-12 ? W : 0;
    snprintf(an, sizeof an, sg ? "%s(\x06" "0)" : "%s(\x06" "0%s%s)", fn, sh < 0 ? "-" : "+", n[3]);
    if(fabs(p) < 1e-12) snprintf(t, sizeof t, "%s%s %s = %s", r < 0 ? "-" : "", n[2], an, n[0]);
    else snprintf(t, sizeof t, "%s%s%s%s %s = %s", p < 0 ? "-" : "", n[1], r < 0 ? "-" : "+", n[2], an, n[0]);
    WK(t, W);
    snprintf(t, sizeof t, "%s = (%s-%s%s%s)" DIV "%s%s%s = %s", an, n[0], p < 0 ? "(-" : "", n[1], p < 0 ? ")" : "", r < 0 ? "(-" : "", n[2], r < 0 ? ")" : "", n[4]);
    WK(t, W);
    num(u1, 5, n[5], 40); num(u2, 5, n[6], 40);
    snprintf(t, sizeof t, sg ? "\x06" "0 = %s%s and %s%s" : "\x06" "0%s%s = %s%s and %s%s", sg ? n[5] : sh < 0 ? "-" : "+", sg ? u : n[3], sg ? n[6] : n[5], u, sg ? u : n[6], u);
    WK(t, W);
    num(t1, 6, n[5], 40); num(t2, 6, n[6], 40); fmt_acc(t2 - t1, n[7], 40);
    snprintf(t, sizeof t, "%s = %s and %s = %s", vn, n[5], vn, n[6]);
    cas_work(t, 0);
    snprintf(t, sizeof t, "Below %s between them: %s-%s = %s", n[0], n[6], n[5], n[7]);
    cas_work(t, 0);
    take();
    snprintf(t, sizeof t, "Below %s for ", n[0]);
    ans_num(t, t2 - t1, "");
    return true;
}
/* what the number added on stands for, and how a refined model changes it (Q15d) */
static void r_middle(cx F, cx W)
{
    double q = ev_angle == ANGLE_DEG ? 90 : DM_PI / 2, p = 0;
    for(int i = 0; i < 4; i++) p += at(F, S_X, q * i) / 4;
    if(!isfinite(p) || fabs(p) < 1e-9 || !cas_has_letter(W)) return;
    char n[40];
    num(p, 7, n, sizeof n);
    line("Refine the model", true);
    sy("%s is the middle value (of a wheel: the height of its centre). If that is not constant, put a function of %s in place of %s", n, vname(e_var(W)), n);
}

/* a: (Model), a, b, k, alpha, Greatest, Least, y at t=0, Period, y at t; ch[0] the model, ch[8] which way at the start.
   What the question gives finds the rest; then the equation, its greatest and least and when */
static bool t_wave(A, uint8_t const *ch)
{
    enum { WA = 1, WB, WK_, WP, WG, WL, WS, WU, WT, WY };
    int m = ch[0] < 3 ? ch[0] : 0;
    /* EDXFIX9: k=π/6 on Degree gave 8.18 for 10: a k or an angle with π in it is in radians */
    bool turned = ev_angle != ANGLE_RAD && (strstr(a[WK_], "pi") || strstr(a[WP], "pi"));
    bool deg = ev_angle == ANGLE_DEG && !turned, mod = m == 2;
    double v[11], turn = deg ? 360 : 2 * DM_PI, rad = deg ? DM_PI / 180 : 1;
    for(int i = 1; i <= WY; i++) {
        v[i] = NAN;
        if(i != WU && a[i][0] && !value_of(a[i], &v[i], i, "A number")) return false;
    }
    char t[200], n[8][40];
    char const *fn = m == 1 ? "cos" : "sin", *u = deg ? DEG : "";
    #define HAS(i) (!isnan(v[i]))
    #define N1(i, x) (num(x, 10, n[i], 40), n[i])
    head(mod ? "The constants of y=|A sin(kt+" AL ")|" : "The constants");
    if(mod) {
        if(!HAS(WB)) {
            if(!HAS(WG)) return fail("Missing Value", "Fill in b= or Greatest y=", WG);
            v[WB] = v[WG];
            sy("|sin| is at most 1: A = greatest = %s", N1(0, v[WB]));
        }
        v[WA] = 0;
    }
    else {
        if(!HAS(WB)) {
            if(HAS(WG) && HAS(WL)) { v[WB] = (v[WG] - v[WL]) / 2; sy("b = (greatest - least)" DIV "2 = %s", N1(0, v[WB])); }
            else if(HAS(WA) && HAS(WG)) { v[WB] = v[WG] - v[WA]; sy("a + b = %s, so b = %s", N1(0, v[WG]), N1(1, v[WB])); }
            else if(HAS(WA) && HAS(WL)) { v[WB] = v[WA] - v[WL]; sy("a - b = %s, so b = %s", N1(0, v[WL]), N1(1, v[WB])); }
            else return fail("Missing Value", "Fill in b=, or Greatest and Least", WB);
        }
        if(!HAS(WA)) {
            if(HAS(WG)) { v[WA] = v[WG] - fabs(v[WB]); sy("%s is at most 1: a + %s = %s, a = %s", fn, N1(0, fabs(v[WB])), N1(1, v[WG]), N1(2, v[WA])); }
            else if(HAS(WL)) { v[WA] = v[WL] + fabs(v[WB]); sy("%s is at least -1: a - %s = %s, a = %s", fn, N1(0, fabs(v[WB])), N1(1, v[WL]), N1(2, v[WA])); }
            else return fail("Missing Value", "Fill in a=, or Greatest y=", WA);
        }
    }
    if(v[WB] == 0) return fail("Math ERROR", "It does not go up and down: b is 0", WB);
    double top = mod ? fabs(v[WB]) : v[WA] + fabs(v[WB]), low = mod ? 0 : v[WA] - fabs(v[WB]);
    if((HAS(WG) && fabs(top - v[WG]) > 1e-7 * (1 + fabs(top))) || (!mod && HAS(WL) && fabs(low - v[WL]) > 1e-7 * (1 + fabs(low))))
        return fail("Math ERROR", "a, b and the greatest, least don't agree", WG);
    if(!HAS(WK_)) {
        if(!HAS(WU + 1)) return fail("Missing Value", "Fill in k= or Period=", WT);
        if(!(v[WT] > 0)) return fail("Math ERROR", "Period: above 0", WT);
        v[WK_] = turn / (mod ? 2 : 1) / v[WT];
        fmt_acc(v[WK_], n[1], 40);
        if(mod) sy("|sin| repeats every %s%s: k = %s" DIV "%s = %s", deg ? "180" : PI, u, deg ? "180" : PI, N1(0, v[WT]), n[1]);
        else sy("%s repeats every %s%s: k = %s" DIV "%s = %s", fn, deg ? "360" : "2" PI, u, deg ? "360" : "2" PI, N1(0, v[WT]), n[1]);
    }
    if(v[WK_] == 0) return fail("Math ERROR", "k: not 0", WK_);
    if(!HAS(WP)) {
        if(!HAS(WS)) { v[WP] = 0; line(AL " not given: 0 (fill in y at t=0 to find it)", false); }
        else {
            double r = (v[WS] - v[WA]) / v[WB];
            if(fabs(r) > 1 + 1e-9 || (mod && r < 0)) return fail("Math ERROR", "The model never reaches that start", WS);
            r = r > 1 ? 1 : r < -1 ? -1 : r;
            bool down = ch[WU] == 1, wantup = !down == (v[WB] * v[WK_] > 0);
            double p = m == 1 ? acos(r) / rad : asin(r) / rad;
            /* the one that goes the way asked at the start (cos: sin p < 0 going up) */
            if(m == 1) { if(wantup && p > 1e-9 && p < turn / 2 - 1e-9) p = turn - p; }
            else if(!wantup) p = turn / 2 - p;
            if(p < 0) p += turn;
            v[WP] = p;
            fmt_acc(p, n[3], 40);
            N1(0, v[WS]); N1(1, v[WA]); N1(2, v[WB]);
            if(mod) sy("t=0: %s = %s sin " AL ", so sin " AL " = %s" DIV "%s", n[0], n[2], n[0], n[2]);
            else sy("t=0: %s = %s%s%s %s " AL, n[0], n[1], v[WB] < 0 ? "" : "+", n[2], fn);
            sy("%s%s " AL " = %s: " AL " = %s%s", "", fn, N1(4, r), n[3], u);
            if(fabs(fabs(r) - 1) > 1e-9) line(down ? "(going down at the start)" : "(going up at the start)", false);
        }
    }
    fmt_acc(v[WB], n[0], 40); fmt_acc(fabs(v[WK_]), n[1], 40); fmt_acc(fabs(v[WP]), n[2], 40); fmt_acc(v[WA], n[3], 40);
    char ph[60];
    ph[0] = 0;
    if(fabs(v[WP]) > 1e-12) snprintf(ph, sizeof ph, "%s%s", v[WP] < 0 ? "-" : "+", n[2]);
    char const *ks = !strcmp(n[1], "1") ? "" : n[1], *kn = v[WK_] < 0 ? "-" : "";
    if(mod) snprintf(t, sizeof t, "y=|%s sin(%s%st%s)%s|", n[0], kn, ks, ph, u);
    else if(v[WA] == 0) snprintf(t, sizeof t, "y=%s %s(%s%st%s)%s", n[0], fn, kn, ks, ph, u);
    else snprintf(t, sizeof t, "y=%s%s%s %s(%s%st%s)%s", n[3], v[WB] < 0 ? "" : "+", n[0], fn, kn, ks, ph, u);
    line(t, false);
    answer_p(t);
    next_part();
    /* greatest and least, and when first */
    head("Greatest and least, and when");
    double per = turn / fabs(v[WK_]) / (mod ? 2 : 1);
    for(int i = 0; i < 2; i++) {                    /* the angle: 90, 270 for sin; 0, 180 for cos; |sin|: 90, 0 */
        bool hi = (i == 0) == (mod || v[WB] > 0);
        double ang = mod ? (i ? 0 : turn / 4) : m == 1 ? (i ? turn / 2 : 0) : i ? turn * 0.75 : turn / 4;
        double tv = fmod((ang - v[WP]) / v[WK_], per);
        if(tv < -1e-9 * per) tv += per;
        if(tv < 0) tv = 0;
        double g = v[WK_] * tv + v[WP];
        fmt_acc(tv, n[4], 40);
        fmt_acc(hi ? top : low, n[6], 40);
        sy("%s %s: %s%st%s = %s%s, t = %s", hi ? "Greatest" : "Least", n[6], kn, ks, ph, N1(5, g), u, n[4]);
        snprintf(t, sizeof t, "%s %s at t=%s", hi ? "Greatest" : "Least", n[6], n[4]);
        answer_text(i ? t : lab(t));
    }
    fmt_acc(per, n[4], 40);
    sy("and again every %s", n[4]);
    if(HAS(WY)) {
        part_head("Its value then");
        double s = v[WK_] * v[WY] + v[WP], y = v[WA] + v[WB] * (m == 1 ? cos(s * rad) : sin(s * rad));
        if(mod) y = fabs(y);
        fmt_acc(y, n[5], 40);
        sy("t=%s: y=%s", N1(7, v[WY]), n[5]);
        ans_num("y=", y, "");
    }
    line("Why this model", true);
    sy("It repeats: good for something that goes round again and again, every %s", n[4]);
    if(mod) {
        line("But it comes down to y=0 each time (the ground): with +d, d>0, the least is d, so it stays above it", false);
    }
    else line("(a quadratic goes up and down once only)", false);
    line("Limits: every turn is the same height and takes the same time, which a real one may not", false);
    if(turned) {
        line("Worked in radians, not degrees", true);
        line("There is a " PI " in k or " AL ", so the angle is in radians", false);
        answer_text("Worked in radians");
    }
    #undef HAS
    #undef N1
    return true;
}

/* y = c + Ae^(-kx) from its start value and its starting rate: "85 at first, cooling at 7.5 per minute" */
static bool e_model(A, uint8_t const *ch)
{
    if(ch[1] != 3) return t_model(a, ch);
    if(ch[0] != 0 && ch[0] != 3) return fail("Math ERROR", "From a rate: for Ae^(kx) or c+Ae^(-kx)", 0);
    bool plus = ch[0] == 3;
    double c = 0, y0, r;
    char t[160], cs[40], ys[40], rs[40], As[40], ks[40], n1[40];
    if(plus && !a[11][0]) return fail("Missing Value", "Fill in c=", 11);
    if(!a[4][0]) return fail("Missing Value", "Fill in y" S1 ", the value at x=0", 4);
    if(!a[12][0]) return fail("Missing Value", "Fill in the rate at the start", 12);
    if((plus && !value_of(a[11], &c, 11, "A number")) || !value_of(a[4], &y0, 4, "A number") || !value_of(a[12], &r, 12, "A number")) return false;
    double x0 = 0;
    if(a[3][0] && !value_of(a[3], &x0, 3, "A number")) return false;
    if(x0 != 0) return fail("Math ERROR", "The rate is at the start: x" S1 " is 0", 3);
    double Av = y0 - c, k = r / Av;                 /* dy/dx = kA at x=0 */
    if(Av == 0 || r == 0) return fail("Math ERROR", "y never changes from that start", 4);
    if(plus) {                                      /* "cooling at 7.5": typed without its minus sign */
        k = -k;
        if(k < 0) { k = -k; r = -r; }
    }
    num(c, 10, cs, sizeof cs); num(y0, 10, ys, sizeof ys); num(r, 10, rs, sizeof rs); num(Av, 10, As, sizeof As); fmt_acc(k, ks, sizeof ks);
    head("The start value");
    if(plus) sy("x=0: %s = %s+A, so A = %s", ys, cs, As); else sy("x=0: %s = A", ys);
    snprintf(t, sizeof t, "A=%s", As); answer_text(lab(t));
    part_head("The starting rate: differentiate");
    line(plus ? "dy/dx = -kA e^(-kx)" : "dy/dx = kA e^(kx)", false);
    sy("x=0: %s = %s%sk, so k = %s", rs, plus ? "\x87" : "", As, ks);
    if(plus && r < 0) line("(falling: the rate is negative)", false);
    ans_num("k=", k, "");
    if(plus) snprintf(t, sizeof t, "y=%s%s%se^(-%sx)", cs, Av < 0 ? "" : "+", As, ks); else snprintf(t, sizeof t, "y=%se^(%sx)", As, ks);
    line(t, false);
    answer_text(t);
    double kk = plus ? -k : k;
    if(a[9][0]) {
        double xv;
        if(!value_of(a[9], &xv, 9, "A number")) return false;
        part_head("Use the model");
        double yv = c + Av * exp(kk * xv);
        fmt_acc(yv, n1, sizeof n1); num(xv, 10, ys, sizeof ys);
        sy("x=%s: y=%s", ys, n1);
        ans_num("y=", yv, "");
    }
    if(a[10][0]) {
        double yv;
        if(!value_of(a[10], &yv, 10, "A number")) return false;
        double w = (yv - c) / Av, xv = log(w) / kk;
        if(!(w > 0) || !isfinite(xv)) return fail("Math ERROR", "The model never reaches this y", 10);
        part_head("Solve the model for x");
        num(w, 10, n1, sizeof n1);
        sy("e^(%s%sx) = %s", kk < 0 ? "-" : "", ks, n1);
        fmt_acc(xv, ys, sizeof ys);
        sy("x = ln(%s)" DIV "(%s%s) = %s", n1, kk < 0 ? "-" : "", ks, ys);
        ans_num("x=", xv, "");
    }
    if(plus) { sy("After a long time y gets close to %s", cs); }
    model_limits(plus ? 0 : k > 0 ? 1 : -1);
    return true;
}

//--- Differential Equation -------------------------------------------------------------------

static bool de_out(bool ok) { map_dep = NULL; return ok; }
/* k ln y = a sum with ln in it: y = y0 times each bracket over its start value, to its power: 3(2x-1)/(x+1); or 0 */
static cx ln_product(cx H, cx G, int ys, cx x0, cx y0)
{
    cx k = cas_simplify(c_div(H, c_fn(F_LN, c_fn(F_ABS, c_sym(ys))))), r = y0;
    if(!cas_error && !c_free_of(k, ys)) k = cas_simplify(c_div(H, c_fn(F_LN, c_sym(ys))));
    if(cas_error || !c_free_of(k, ys) || c_type(G) != C_ADD) { cas_error = 0; return 0; }
    cx g = cas_expand(c_div(G, k)), rest = c_int(0);
    int n = c_type(g) == C_ADD ? c_n(g) : 1, nl = 0;
    for(int i = 0; i < n; i++) {
        cx t = c_type(g) == C_ADD ? c_arg(g, i) : g, c = c_int(1), l = 0;
        if(c_type(t) == C_MUL) { for(int j = 0; j < c_n(t); j++) { cx u = c_arg(t, j); if(c_type(u) == C_FN && c_kind(u) == F_LN && !l) l = u; else c = c_mul(c, u); } }
        else if(c_type(t) == C_FN && c_kind(t) == F_LN) l = t;
        if(!l || !c_free_of(c, S_X)) { rest = c_add(rest, t); continue; }
        cx b = c_arg(l, 0);
        if(c_type(b) == C_FN && c_kind(b) == F_ABS) b = c_arg(b, 0);
        r = c_mul(r, c_pow(c_div(b, cas_simplify(cas_subst(b, S_X, x0))), c));
        nl++;
    }
    if(!nl) return 0;
    if(!c_is(rest, 0)) r = c_mul(r, c_pow(c_sym(S_E), cas_simplify(c_sub(rest, cas_subst(rest, S_X, x0)))));
    r = cas_simplify(r);
    if(cas_error || !isfinite(ev_at(r, S_X, cas_eval(x0, NULL), -1, 0))) { cas_error = 0; return 0; }
    cx f = cas_factor(r);
    if(cas_error || !f) { cas_error = 0; f = r; }
    return f;
}
/* a: (Rate), the other side, When x, y, Rate then, and when x, y, Find x when y, Find y when x. y is Y (24), x is X here */
static bool e_de(A, uint8_t const *ch)
{
    enum { YS = 24 };
    int k = ch[0] < 12 ? ch[0] : 0;
    char const *dl = de_dep[k], *il = de_ind[k];
    if(!a[2][0] != !a[3][0]) return fail("Missing Value", "Fill in both start values, or neither", a[2][0] ? 3 : 2);
    if(!a[5][0] != !a[6][0]) return fail("Missing Value", "Fill in both, or neither", a[5][0] ? 6 : 5);
    if(!a[2][0] && (a[4][0] || a[5][0] || a[7][0] || a[8][0])) return fail("Missing Value", "Fill in the start values first", 2);
    if(!cas_ready()) return false;
    bool ok = true;
    cx f = de_rate(a, dl, il, &ok), v[9];
    for(int i = 2; i < 9; i++) v[i] = a[i][0] ? parse_num(a[i], i, &ok) : 0;
    if(!ok) return false;
    int ds = de_sym(dl), is = de_sym(il);
    f = cas_subst(cas_subst(f, ds, c_sym(S_K1)), is, c_sym(S_K2));
    if(!c_free_of(f, YS) || !c_free_of(f, S_X)) {
        static char w[80];
        snprintf(w, sizeof w, "Rate is d%s/d%s: type it in %s and %s", dl, il, dl, il);
        return fail("Math ERROR", w, 1);
    }
    f = cas_subst(cas_subst(f, S_K1, c_sym(YS)), S_K2, c_sym(S_X));
    if(cas_error) return fail("Syntax ERROR", "Check each field", 1);
    int L = -1;
    for(int s = 0; s < S_PI; s++) if(s != YS && s != S_X && !c_free_of(f, s)) { if(L >= 0) return fail("Math ERROR", "One letter to find at most", 1); L = s; }
    if(L < 0 && (v[4] || v[5])) return fail("Math ERROR", "These find a letter such as k: there is none", v[4] ? 4 : 5);
    if(L == S_C) L = -1;
    map_dep = dl; map_ind = il;
    if(c_type(f) == C_ADD) { cx ff = cas_factor(f); if(ff && !cas_error) f = ff; cas_error = 0; }
    char t[200], d1[40], ln[4] = "";
    if(L >= 0) snprintf(ln, sizeof ln, "%s", vname(L));
    /* the letter from the rate at the start: 0.9 = k/\x8616 */
    if(v[4]) {
        cx at0 = cas_subst(cas_subst(f, S_X, v[2]), YS, v[3]), sol = cas_solve(c_rel(R_EQ, at0, v[4]), L);
        if(!sol || cas_error || c_type(sol) != C_LIST || c_n(sol) != 1) { cas_error = 0; return de_out(fail("Math ERROR", "This rate does not give the letter", 4)); }
        cx kv = c_arg(sol, 0);
        cas_work_reset();
        head("The letter from the rate");
        WK("x = \x06" "0, y = \x06" "1: \x06" "2 = \x06" "3", v[2], v[3], v[4], cas_subst_raw(cas_subst_raw(f, S_X, v[2]), YS, v[3]));
        snprintf(t, sizeof t, "%s = \x06" "0", ln);
        WK(t, kv);
        take_mapped();
        snprintf(t, sizeof t, "%s=", ln);
        val_l(t, kv);
        next_part();
        f = cas_simplify(cas_subst(f, L, kv));
        L = -1;
    }
    cx gx = c_int(1), hy = c_int(1);
    if(!de_split(f, &gx, &hy)) { cas_error = 0; return de_out(fail("Math ERROR", "Not separable: not (x part)(y part)", 1)); }
    gx = cas_simplify(gx);
    cx inv = cas_simplify(c_div(c_int(1), hy));
    /* y(P + Qy): partial fractions, and the form P/(... - Q) */
    cx co[3], P = 0, Q = 0;
    if(cas_poly(cas_expand(hy), YS, co, 2) == 2 && c_is(cas_simplify(co[0]), 0) && c_free_of(co[1], YS)) { P = cas_simplify(co[1]); Q = cas_simplify(co[2]); }
    if(cas_error) { cas_error = 0; P = 0; }
    if(P && (c_is(P, 0) || c_is(Q, 0))) P = 0;
    cx y = c_sym(YS), H, pq = 0;
    if(P) {
        pq = c_add(P, c_mul(Q, y));
        H = c_mul(c_div(c_int(1), P), c_fn(F_LN, c_fn(F_ABS, c_div(y, pq))));
    }
    else H = integ(inv, YS);
    cx G = integ(gx, S_X), parts = 0;
    if(!G) {                                    /* 3/((2x-1)(x+1)) */
        parts = cas_partfrac(gx, S_X);
        if(cas_error) { cas_error = 0; parts = 0; }
        if(parts && c_type(parts) == C_ADD) {
            G = c_int(0);
            for(int i = 0; i < c_n(parts) && G; i++) { cx w = integ(c_arg(parts, i), S_X); G = w ? c_add(G, w) : 0; }
        }
    }
    if(G && !parts && c_type(G) == C_ADD && c_type(gx) != C_ADD) {
        parts = cas_partfrac(gx, S_X);
        if(cas_error || (parts && c_type(parts) != C_ADD)) { cas_error = 0; parts = 0; }
    }
    cas_work_reset();
    if(!H || !G || cas_error) return de_out(fail("Math ERROR", "No exact integral found", 1));
    head("Separate the variables");
    WK("\xe6\xbb\x06" "0 dy = \xe6\xbb\x06" "1 dx", P ? c_div(c_int(1), c_mul(y, pq)) : inv, gx);
    if(P) WK("Partial fractions: \x06" "0 = \x01" "1\x02\x06" "3\x03(\x06" "1 + \x06" "2)", c_div(c_int(1), c_mul(y, pq)), c_div(c_int(1), y), c_div(c_neg(Q), pq), P);
    if(parts) WK("Partial fractions: \x06" "0 = \x06" "1", gx, parts);
    take_mapped();
    part_head("Integrate both sides");
    if(P) WK("\x01" "1\x02\x06" "0\x03(ln|y| - ln|\x06" "1|) = \x06" "2 + c", P, pq, G);
    else WK("\x06" "0 = \x06" "1 + c", H, G);
    take_mapped();
    if(!v[2]) {
        if(P) value_mapped(plab(""), c_rel(R_EQ, c_mul(c_div(c_int(1), P), c_fn(F_LN, c_fn(F_ABS, c_div(y, pq)))), c_add(G, c_sym(S_C))));
        else value_mapped(plab(""), c_rel(R_EQ, H, c_add(G, c_sym(S_C))));
        return de_out(true);
    }
    next_part();
    cx X0 = v[2], Y0 = v[3], h0 = cas_simplify(cas_subst(H, YS, Y0)), g0 = cas_simplify(cas_subst(G, S_X, X0)), C = cas_simplify(c_sub(h0, g0));
    if(cas_error || !isfinite(cas_eval(h0, NULL)) || !isfinite(cas_eval(cas_subst(g0, L < 0 ? S_K1 : L, c_int(1)), NULL))) return de_out(fail("Math ERROR", "Undefined at the start values", 2));
    head("Use the start values");
    WK("x = \x06" "0, y = \x06" "1: \x06" "2 = \x06" "3 + c", X0, Y0, h0, g0);
    WK("c = \x06" "0", C);
    take_mapped();
    if(v[5] && L >= 0) {
        next_part();
        cx h1 = cas_simplify(cas_subst(H, YS, v[6])), g1 = cas_simplify(cas_subst(G, S_X, v[5]));
        cx sol = cas_solve(c_rel(R_EQ, h1, c_add(g1, C)), L);
        if(!sol || cas_error || c_type(sol) != C_LIST || c_n(sol) != 1 || !isfinite(cas_eval(c_arg(sol, 0), NULL))) return de_out(fail("Math ERROR", "The second values don't give the letter", 5));
        cx kv = c_arg(sol, 0);
        cas_work_reset();
        head("The letter from the second values");
        WK("x = \x06" "0, y = \x06" "1: \x06" "2 = \x06" "3", v[5], v[6], h1, c_add(g1, C));
        snprintf(t, sizeof t, "%s = \x06" "0", ln);
        WK(t, kv);
        take_mapped();
        snprintf(t, sizeof t, "%s=", ln);
        val_l(t, kv);
        G = cas_simplify(cas_subst(G, L, kv));
        C = cas_simplify(cas_subst(C, L, kv));
        f = cas_simplify(cas_subst(f, L, kv));
        gx = cas_simplify(cas_subst(gx, L, kv));
        L = -1;
    }
    next_part();
    cx rhs = cas_simplify(cas_expand(c_add(G, C))), ans = 0, sol = 0, lim = 0;
    double x0 = cas_eval(X0, NULL), y0 = cas_eval(Y0, NULL);
    int64_t p, q;
    head("Rearrange");
    if(P) {
        /* y/(P+Qy) = B e^(PG), so y = P/((1/B)e^(-PG) - Q) */
        cx G0 = cas_simplify(c_sub(G, g0)), PG = cas_expand(c_mul(P, G0)), B = cas_simplify(c_div(Y0, cas_subst(pq, YS, Y0)));
        cx E = c_pow(c_sym(S_E), PG), Em = c_pow(c_sym(S_E), cas_expand(c_neg(PG)));
        WK("\xa9 \x06" "0: ln|\x06" "1| = \x06" "2 + ln|\x06" "3|", P, c_div(y, pq), PG, B);
        WK("Take e: \x06" "0 = \x06" "1", c_div(y, pq), c_mul(B, E));
        WK("y = \x06" "1(\x06" "0)", pq, c_mul(B, E));
        cx top = cas_simplify(c_mul(P, B)), bot = cas_simplify(c_neg(c_mul(Q, B)));
        WK("y = \x01\x06" "0\x02\x06" "1\x03", c_mul(top, E), c_add(c_int(1), c_mul(bot, E)));
        sol = c_div(top, c_add(Em, bot));
        WK(DIV " top and bottom by \x06" "0:", E);
        ans = c_rel(R_EQ, y, sol);
        WK("\x06" "0", ans);
        double pg = cas_eval(cas_subst(PG, S_X, c_int(50)), NULL) - cas_eval(cas_subst(PG, S_X, c_int(0)), NULL);
        if(pg > 0) lim = cas_simplify(c_div(top, bot));
        if(cas_error) return de_out(fail("Math ERROR", NULL, -1));
    }
    else {
        cx n = 0, kk = 0;                       /* H = kk y^n: y^n = ... */
        cx t1 = cas_simplify(c_div(c_mul(y, cas_diff(H, YS)), H));
        if(!cas_error && c_rational(t1, &p, &q) && !(p == q) && p > 0) { n = t1; kk = cas_simplify(c_div(H, c_pow(y, n))); }
        cas_error = 0;
        if(n && kk && c_free_of(kk, YS)) {
            cx r = cas_simplify(cas_expand(c_div(rhs, kk)));
            ans = c_rel(R_EQ, c_pow(y, n), r);
            WK("\x06" "0", ans);
            bool any = false;
            cx dc = dec_tree(ans, &any);
            if(any) WK("(\x06" "0)", dc);
            if(L < 0) sol = de_root(r, n, y0);
            if(sol && y0 < 0 && p % 2 == 0) WK("y is negative at the start: y = \x06" "0", sol);
        }
        else if((sol = ln_product(H, G, YS, X0, Y0)) != 0) {
            ans = c_rel(R_EQ, y, sol);
            WK("\x06" "0 = \x06" "1", H, rhs);
            cas_work("Take e of both sides", 0);
            WK("\x06" "0", ans);
        }
        else {
            cx s = cas_solve(c_rel(R_EQ, H, rhs), YS);
            if(cas_error) { cas_error = 0; s = 0; }
            cas_work_reset();
            int ns = s ? c_type(s) == C_LIST ? c_n(s) : 1 : 0;
            for(int i = 0; i < ns && L < 0; i++) {
                cx r = c_type(s) == C_LIST ? c_arg(s, i) : s;
                if(c_type(r) == C_REL) r = c_arg(r, 1);
                double yv = c_free_of(r, YS) ? ev_at(r, S_X, x0, -1, 0) : NAN;
                if(isfinite(yv) && fabs(yv - y0) < 1e-7 * (1 + fabs(y0))) sol = tidy_exp(r);
            }
            if(!sol && L < 0) sol = de_log(H, rhs);
            ans = sol ? c_rel(R_EQ, y, sol) : c_rel(R_EQ, H, rhs);
            WK("\x06" "0", ans);
        }
    }
    take_mapped();
    value_mapped(plab(""), ans);
    if(sol) carry("de", c_rel(R_EQ, y, sol));
    #define NEED_L(i) if(L >= 0) { static char w[80]; snprintf(w, sizeof w, "Find %s first: fill in the second values", ln); return de_out(fail("Missing Value", w, v[6] ? i : 5)); }
    if(v[7]) {                                  /* the time y is reached */
        NEED_L(7)
        next_part();
        cx h1 = cas_simplify(cas_subst(H, YS, v[7])), s = cas_solve(c_rel(R_EQ, rhs, h1), S_X), best = 0;
        if(cas_error) { cas_error = 0; s = 0; }
        cas_work_reset();
        for(int i = 0; s && i < (c_type(s) == C_LIST ? c_n(s) : 1); i++) {
            cx r = c_type(s) == C_LIST ? c_arg(s, i) : s;
            double d = cas_eval(r, NULL);
            double xe, ye;
            if(sol && isfinite(d) && (fabs(ev_at(sol, S_X, d, -1, 0) - cas_eval(v[7], NULL)) > 1e-6 * (1 + fabs(cas_eval(v[7], NULL))) || de_stops(sol, f, gx, x0, d, &xe, &ye))) continue;     /* (past an end, or the other root's) */
            if(isfinite(d) && d >= x0 - 1e-9 && (!best || d < cas_eval(best, NULL))) best = r;
        }
        cx up = lim ? lim : de_limit(sol, x0, y0);
        double xe, ye;
        if(!best && up && de_never(y0, cas_eval(up, NULL), cas_eval(v[7], NULL)) && !de_stops(sol, f, gx, x0, x0 + 900, &xe, &ye)) {
            snprintf(t, sizeof t, "When %s reaches it", dl);
            head(t);
            num(cas_eval(v[7], NULL), 7, d1, sizeof d1);
            snprintf(t, sizeof t, "%s never reaches %s", dl, d1);
            line(t, false);
            answer_p(t);
            goto then;
        }
        double yb = best && sol ? ev_at(sol, S_X, cas_eval(best, NULL), -1, 0) : NAN, yw = cas_eval(v[7], NULL);
        if(!best || (sol && !(fabs(yb - yw) < 1e-6 * (1 + fabs(yw))))) return de_out(fail("Math ERROR", "y never gets there after the start", 7));
        snprintf(t, sizeof t, "When %s reaches it", dl);
        head(t);
        WK("y = \x06" "0: \x06" "1 = \x06" "2", v[7], h1, rhs);
        fmt_acc(cas_eval(best, NULL), d1, sizeof d1);
        snprintf(t, sizeof t, "x = \x06" "0 = %s", d1);
        WK(t, best);
        if(is == 19) {
            char d2[40];
            fmt_acc(cas_eval(best, NULL) * 60, d2, sizeof d2);
            snprintf(t, sizeof t, "(t in hours: \xa9 60 = %s minutes)", d2);
            WK(t, best);
        }
        take_mapped();
        snprintf(t, sizeof t, "%s=", il);
        cx b2 = short_of(best);
        val_p(t, b2);
        if(!c_rational(b2, &p, &q) || q > 1) { snprintf(t, sizeof t, "=%s", d1); answer_text(t); }
    }
then:
    if(v[8]) {
        NEED_L(8)
        next_part();
        if(!sol) return de_out(fail("Math ERROR", "No y= form to put it in", 8));
        double yv = ev_at(sol, S_X, cas_eval(v[8], NULL), -1, 0);
        head("Its value then");
        if(de_past(sol, f, gx, x0, cas_eval(v[8], NULL), dl, il)) return de_out(true);
        if(!isfinite(yv)) return de_out(fail("Math ERROR", "No value there", 8));
        fmt_acc(yv, d1, sizeof d1);
        if(!P && c_type(c_arg(ans, 0)) == C_POW) WK("x = \x06" "0: \x06" "1 = \x06" "2", v[8], c_arg(ans, 0), cas_simplify(cas_subst(c_arg(ans, 1), S_X, v[8])));
        snprintf(t, sizeof t, "x = \x06" "0: y = %s", d1);
        WK(t, v[8]);
        take_mapped();
        snprintf(t, sizeof t, "%s=", dl);
        ans_num(t, yv, "");
    }
    if(L >= 0) return de_out(true);
    /* after a long time */
    if(!lim) lim = de_limit(sol, x0, y0);
    bool power = lim != 0;
    if(!lim && sol) {                           /* 3(2t-1)/(t+1): the numbers in front of the top powers */
        double a1 = ev_at(sol, S_X, 1e7, -1, 0), a2 = ev_at(sol, S_X, 1e9, -1, 0), w = NAN;
        int den = 1;
        for(; den < 60; den++) { w = round(a2 * den) / den; if(fabs(a2 - w) < 1e-7) break; }
        if(isfinite(a1) && den < 60 && fabs(a1 - a2) < 1e-4 && fabs(a1 - w) > 20 * fabs(a2 - w)) lim = c_rat((int64_t)round(w * den), den);
    }
    if(!P && sol && is == 19 && x0 > 0 && y0 != 0) {    /* it starts later: 0 first at some time after 0 (a time only) */
        cx r[4];
        bool dec, turn;
        int n = e_roots(sol, S_X, 0, x0, r, 4, &dec, &turn);
        double z = n ? cas_eval(r[n - 1], NULL) : 0;
        if(z > 1e-9 && z < x0 - 1e-9) {
            part_head("When it was 0 (the time delay, if it starts there)");
            WK("y = 0 when \x06" "0 = 0: x = \x06" "1", sol, r[n - 1]);
            if(is == 19) { fmt_acc(z * 60, d1, sizeof d1); snprintf(t, sizeof t, "(t in hours: \xa9 60 = %s minutes)", d1); WK(t, y); }
            take_mapped();
            snprintf(t, sizeof t, "%s=0 at %s=", dl, il);
            val_l(t, r[n - 1]);
        }
    }
    double xe, ye;
    if(lim && !de_stops(sol, f, gx, x0, x0 + 900, &xe, &ye)) {
        part_head("After a long time");
        WK(power ? "As x gets large the power of e tends to 0, so y \xe6\x9e \x06" "0" : "As x gets large, y \xe6\x9e \x06" "0", lim);
        WK(cas_eval(lim, NULL) >= y0 ? "y gets closer to \x06" "0 and never passes it: its upper limit" : "y gets closer to \x06" "0 and never passes it: its lower limit", lim);
        if(k == 3 && cas_eval(lim, NULL) > y0) {    /* (h: a depth) */
            num(cas_eval(lim, NULL), 5, d1, sizeof d1);
            snprintf(t, sizeof t, "A tank deeper than %s never becomes full", d1);
            cas_work(t, 0);
        }
        take_mapped();
        snprintf(t, sizeof t, "Limit of %s=", dl);
        val_l(t, lim);
    }
    return de_out(true);
}

static bool is_zero(cx e)
{
    double d = cas_has_letter(e) ? NAN : cas_eval(e, NULL);
    return c_is(e, 0) || fabs(d) < 1e-9;
}
/* "The normal at (-1,-4) is 19x+26y+123=0. Find p and q" (9MA0/02 Oct21 Q8b): the point in the curve and the gradient
   there are an equation each; one letter: the gradient's, and the point has to fit. F = 0 the curve, D its dy/dx */
static bool e_given_line(A, cx F, cx D)
{
    bool ok = true, nor = a[5][0];
    int fl = nor ? 5 : 6, K[3], nk = 0;
    if(a[5][0] && a[6][0]) return fail("Math ERROR", "The normal or the tangent, not both", 6);
    cx L = parse(a[fl], fl, &ok), P[2] = { 0, 0 };
    for(int i = 0; i < 2; i++) if(ok && a[1 + i][0]) P[i] = parse(a[1 + i], 1 + i, &ok);
    if(!ok) return false;
    if(c_type(L) != C_REL) return fail("Syntax ERROR", "An equation, with =", fl);
    if(!P[0] && !P[1]) return fail("Missing Value", "Fill in the point's x or y", 1);
    L = c_sub(c_arg(L, 0), c_arg(L, 1));
    cx lx = cas_simplify(cas_diff(L, S_X)), ly = cas_simplify(cas_diff(L, 24));
    if(cas_error || cas_has_letter(lx) || cas_has_letter(ly) || cas_has_letter(cas_subst(cas_subst(L, S_X, c_int(0)), 24, c_int(0)))) { cas_error = 0; return fail("Math ERROR", "A straight line in x and y", fl); }
    for(int s = 0; s < 26; s++) if(s != 24 && s != S_X && !c_free_of(F, s)) { if(nk < 3) K[nk] = s; nk++; }
    if(nk < 1 || nk > 2) return fail("Math ERROR", nk ? "At most two letters to find" : "No letter to find in the curve", 0);
    for(int i = 0; i < 2; i++) if(!P[i]) {          /* the point's other coordinate is on the line */
        cx l = cas_subst(L, i ? S_X : 24, P[!i]), c = i ? ly : lx;
        if(c_is(c, 0)) return fail("Missing Value", "Fill in both x and y", 1 + i);
        P[i] = cas_simplify(c_neg(c_div(cas_subst(l, i ? 24 : S_X, c_int(0)), c)));
        head("The point is on the line");
        WK(i ? "x = \x06" "0: y = \x06" "1" : "y = \x06" "0: x = \x06" "1", P[!i], P[i]); take();
        val_l(i ? "y=" : "x=", P[i]);
        next_part();
    }
#define THERE(e) simp_sub(cas_subst(e, S_X, P[0]), 24, P[1])
    if(!is_zero(THERE(L))) return fail("Math ERROR", "That point is not on the line", fl);
    cx fx = THERE(cas_diff(F, S_X)), fy = THERE(cas_diff(F, 24)), G = cas_expand(THERE(F));
    cx H = cas_expand(nor ? c_add(c_mul(lx, fx), c_mul(ly, fy)) : c_sub(c_mul(ly, fx), c_mul(lx, fy)));
    head("The point is on the curve");
    WK("At (\x06" "0, \x06" "1): \x06" "2 = 0", P[0], P[1], G); take();
    head(nor ? "The gradient there, from the normal" : "The gradient there, from the tangent");
    cx tm = nor ? (c_is(lx, 0) ? 0 : simp_div(ly, lx)) : c_is(ly, 0) ? 0 : cas_simplify(c_neg(c_div(lx, ly)));
    if(nor && !c_is(ly, 0) && tm) WK("Normal's gradient \x06" "0, so the tangent's is \x06" "1", cas_simplify(c_neg(c_div(lx, ly))), tm);
    else if(tm) WK("Tangent's gradient \x06" "0", tm);
    if(tm) WK("dy/dx = \x06" "0 = \x06" "1", THERE(D), tm);
    WK("so \x06" "0 = 0", H); take();
    cx v[2] = { 0, 0 };
    if(cas_error) return fail("Math ERROR", NULL, 0);
    if(nk == 2) {           /* both linear in the two letters, as every such question has them */
        cx c[2][3], e[2] = { G, H }, z = c_int(0);
        for(int i = 0; i < 2; i++) {
            for(int j = 0; j < 2; j++) { c[i][j] = cas_simplify(cas_diff(e[i], K[j])); if(cas_has_letter(c[i][j])) return cas_error = 0, fail("Math ERROR", "Can't find the letters here", 0); }
            c[i][2] = simp_sub(cas_subst(e[i], K[0], z), K[1], z);
        }
        cx det = cas_simplify(c_sub(c_mul(c[0][0], c[1][1]), c_mul(c[0][1], c[1][0])));
        if(cas_error || c_is(det, 0)) { cas_error = 0; return fail("Math ERROR", "The line does not fix both letters", fl); }
        v[0] = simp_div(c_sub(c_mul(c[0][1], c[1][2]), c_mul(c[1][1], c[0][2])), det);
        v[1] = simp_div(c_sub(c_mul(c[1][0], c[0][2]), c_mul(c[0][0], c[1][2])), det);
    }
    else {
        bool use = !c_free_of(H, K[0]);
        cx r = cas_solve(c_rel(R_EQ, use ? H : G, c_int(0)), K[0]);
        if(!r || cas_error || n_roots(r) != 1) { cas_error = 0; return fail("Math ERROR", "Can't find the letter here", 0); }
        v[0] = root_at(r, 0);
    }
    for(int i = 0; i < nk; i++) { G = cas_subst(G, K[i], v[i]); H = cas_subst(H, K[i], v[i]); fx = cas_subst(fx, K[i], v[i]); fy = cas_subst(fy, K[i], v[i]); }
    if(cas_error || !is_zero(cas_simplify(G)) || !is_zero(cas_simplify(H)) || (is_zero(cas_simplify(fx)) && is_zero(cas_simplify(fy)))) { cas_error = 0; return fail("No Solution", "The point and the line do not both fit", fl); }
#undef THERE
    head(nk == 2 ? "Solve the two together" : "Solve");
    char l[24];
    for(int i = 0; i < nk; i++) { snprintf(l, sizeof l, "%s = \x06" "0", vname(K[i])); WK(l, v[i]); }
    take();
    for(int i = 0; i < nk; i++) { snprintf(l, sizeof l, "%s=", vname(K[i])); S->value(i ? l : plab(l), v[i]); }
    return !cas_error;
}

//--- Arc and Sector ---------------------------------------------------------------------------

/* the rows of the engine, then two lines it leaves out: r = arc/angle as a division, and what the angle leaves of a
   straight line ("two congruent triangles joined to a sector": each has half of it) */
/* r, the angle or a length in letters ("find the area of the logo in terms of r and theta", 9MA0/02 Oct21 Q6): v holds the
   rows as they were typed, v[7] the r of two equal sectors that fill the straight line beside it */
static bool sector_letters(cx *v)
{
    static uint8_t const third[3] = { 2, 3, 6 };
    cx r = v[0], th = v[1], two = c_int(2), half = c_rat(1, 2), pi = c_sym(S_PI);
    char const *need = "In letters: r and " THETA ", or one of them and Arc, Sector or Perimeter";
    char n[40];
    int g = 0, k = 0;
    for(int i = 0; i < 3; i++) if(v[third[i]]) { g = third[i]; k++; }
    if(v[4] || v[5] || (r && th ? k : k != 1) || (!r && !th)) return fail("Math ERROR", need, v[4] ? 4 : v[5] ? 5 : r && th ? g : r ? 1 : 0);
    head(r && th ? "Arc length" : th ? "Find r first" : "Find " THETA " first");
    if(!r) {
        r = cas_simplify(g == 2 ? c_div(v[2], th) : g == 3 ? c_pow(c_div(c_mul(two, v[3]), th), half) : c_div(v[6], c_add(two, th)));
        WK(g == 2 ? "r" THETA " = \x06" "0, r = \x06" "1" : g == 3 ? "\x01" "1\x02" "2\x03r" SQ THETA " = \x06" "0, r = \x06" "1" : "2r+r" THETA " = \x06" "0, r = \x06" "1", v[g], r);
        take(); S->value("r=", r);
    }
    if(!th) {
        th = cas_simplify(g == 2 ? c_div(v[2], r) : g == 3 ? c_div(c_mul(two, v[3]), c_mul(r, r)) : c_div(c_sub(v[6], c_mul(two, r)), r));
        WK(g == 2 ? "r" THETA " = \x06" "0, " THETA " = \x06" "1" : g == 3 ? "\x01" "1\x02" "2\x03r" SQ THETA " = \x06" "0, " THETA " = \x06" "1" : "2r+r" THETA " = \x06" "0, " THETA " = \x06" "1", v[g], th);
        take(); S->value(THETA "=", th);
    }
    double rv = cas_has_letter(r) ? 1 : cas_eval(r, NULL), tv = cas_has_letter(th) ? 1 : cas_eval(th, NULL);
    if(cas_error || !(rv > 0) || !(tv > 0) || tv > 2 * DM_PI) return fail("Range ERROR", rv > 0 ? THETA ": radians, 0 to 2" PI : "r: more than 0", rv > 0);
    cx arc = cas_simplify(c_mul(r, th)), sec = cas_simplify(c_mul(half, c_mul(c_mul(r, r), th))), tri = cas_simplify(c_mul(half, c_mul(c_mul(r, r), c_fn(F_SIN, th))));
    WK("Arc = r" THETA " = \x06" "0", arc); take();
    val_p("Arc=", arc);
    part_head("Sector's area");
    WK("Sector = \x01" "1\x02" "2\x03r" SQ THETA " = \x06" "0", sec); take();
    val_p("Sector=", sec);
    part_head("Segment = sector - triangle");
    WK("Triangle = \x01" "1\x02" "2\x03r" SQ "sin " THETA " = \x06" "0", tri); take();
    val_p("Segment=", cas_simplify(c_sub(sec, tri)));
    part_head("Chord, and the sector's perimeter");
    cx ch = cas_simplify(c_mul(c_mul(two, r), c_fn(F_SIN, c_mul(half, th)))), per = cas_simplify(c_add(c_mul(two, r), arc));
    WK("Chord = 2r sin \x01" THETA "\x02" "2\x03 = \x06" "0", ch);
    WK("Perimeter = 2r+r" THETA " = \x06" "0", per); take();
    val_p("Chord=", ch);
    val_p("Perimeter=", per);
    answer_text("(of one sector)");
    if(cas_error || tv >= DM_PI) return cas_error ? fail("Math ERROR", NULL, 0) : v[7] ? fail("Math ERROR", "Beside it: the angle must be less than " PI, 1) : true;
    part_head("Left over on a straight line");
    cx left = cas_simplify(c_mul(half, c_sub(pi, th)));
    WK("Two equal angles beside it: \x01" PI "-" THETA "\x02" "2\x03 = \x06" "0", left); take();
    val_p("Each angle beside it=", left);
    if(!v[7]) return !cas_error;
    cx s = v[7], each = cas_simplify(c_mul(half, c_mul(c_mul(s, s), left))), all = cas_simplify(c_add(sec, c_mul(two, each))), q = simp_div(c_mul(two, all), c_mul(s, s));
    cx ratio = simp_div(r, s), arc2 = cas_simplify(c_mul(s, left));
    if(!cas_has_letter(s) && !(cas_eval(s, NULL) > 0)) return fail("Range ERROR", "r: more than 0", 7);
    part_head("The three sectors together");
    WK("Each beside it: \x01" "1\x02" "2\x03" "\xa9" "(\x06" "0)" SQ "\xa9" "(\x06" "1) = \x06" "2", s, left, each);
    WK("Area = \x06" "0 + 2" "\xa9" "(\x06" "1) = \x06" "2", sec, each, all);
    if(c_type(s) == C_SYM) WK("= \x01" "1\x02" "2\x03\x06" "0" SQ "(\x06" "1)", s, q);
    take();
    val_p("Area of all three=", all);
    if(!cas_has_letter(all)) { num(cas_eval(all, NULL), 10, n, sizeof n); sy("= %s", n); }
    if(cas_has_letter(ratio) || cas_error) { cas_error = 0; line("Perimeter: only when one r is a number times the other", false); return true; }
    cx edge = cas_simplify(c_mul(two, cas_eval(ratio, NULL) >= 1 ? r : c_sub(c_mul(two, s), r))), P = cas_simplify(c_add(edge, c_add(arc, c_mul(two, arc2))));
    part_head("Perimeter of the three together");
    WK("Arcs: \x06" "0 and 2" "\xa9" "(\x06" "1)", arc, arc2);
    WK("Straight edges: the line 2" "\xa9" "(\x06" "0) and what is left of each side of the middle one: \x06" "1 in all", s, edge);
    WK("Perimeter = \x06" "0", P); take();
    val_p("Perimeter of all three=", P);
    if(!cas_has_letter(P)) { num(cas_eval(P, NULL), 10, n, sizeof n); sy("= %s", n); }
    return !cas_error || fail("Math ERROR", NULL, 0);
}
/* EDXFIX5: two circles that cross, radii v[0] and v[8], centres v[9] apart: round the outside of both, and of the part they
   share (9MA0/01 Oct20 Q11) */
static bool two_circles_round(cx const *v)
{
    double r[2], d = cas_eval(v[9], NULL), out = 0, in = 0;
    char n[6][40];
    for(int i = 0; i < 2; i++) r[i] = v[i * 8] ? cas_eval(v[i * 8], NULL) : NAN;
    if(!(r[0] > 0) || !(r[1] > 0)) return fail("Missing Value", "Both circles' r, and how far apart their centres are", r[0] > 0 ? 8 : 0);
    if(!(d < r[0] + r[1] && d > fabs(r[0] - r[1]))) return fail("Math ERROR", "These circles do not cross", 9);
    for(int i = 0; i < 2; i++) {
        double a = r[i], b = r[!i], c = (a * a + d * d - b * b) / (2 * a * d), th = 2 * acos(c);
        head(i ? "The other circle's angle" : "The angle at this circle's centre");
        nb(a, 7, n[0]); nb(b, 7, n[1]); nb(d, 7, n[2]); nb(c, 7, n[3]); nb(th, 7, n[4]); nb(2 * DM_PI - th, 7, n[5]);
        sy("Half of it, by the cosine rule: cos(" THETA DIV "2) = (%s" SQ "+%s" SQ "-%s" SQ ")" DIV "(2\xa9%s\xa9%s) = %s", n[0], n[2], n[1], n[0], n[2], n[3]);
        sy(THETA " = %s", n[4]);
        sy("Left outside: 2" PI "-" THETA " = %s", n[5]);
        ans_num(i ? "Other " THETA "=" : THETA "=", th, "rad");
        in += a * th; out += a * (2 * DM_PI - th);
        next_part();
    }
    head("Perimeter of both together: the major arcs");
    nb(out, 7, n[2]);
    sy("Add r(2" PI "-" THETA ") for each circle: %s", n[2]);
    ans_num("Outline=", out, "");
    part_head("Overlap's perimeter: the two minor arcs");
    nb(in, 7, n[2]);
    sy("Add r" THETA " for each circle: %s", n[2]);
    ans_num("Overlap=", in, "");
    return true;
}
static bool p3_sector(A);           /* x_paper3.h: an angle with pi stays exact */
static bool e_sector(A)
{
    bool letters = a[7][0], ok = cas_ready();
    cx v[10];
    int ang = ev_angle;
    ev_angle = ANGLE_RAD;
    for(int i = 0; ok && i < 10; i++) if((v[i] = a[i][0] ? parse(a[i], i, &ok) : 0)) letters |= ok && cas_has_letter(v[i]);
    bool done = ok && letters && !v[8] && !v[9] && sector_letters(v);
    ev_angle = ang;
    if(!ok) return false;
    if(v[8] || v[9]) return v[9] ? two_circles_round(v) : fail("Missing Value", "How far apart the centres are", 9);
    if(letters) return done;
    if(!p3_sector(a) && !t_mech(a, 16, map_arc, 7)) return false;      /* (exact with pi in the angle) */
    double th, s, r;
    char n1[40], n2[40], n3[40];
    bool gt = a[1][0] && lt_value(a[1], &th) == LT_OK, gs = a[2][0] && lt_value(a[2], &s) == LT_OK, gr = a[0][0] && lt_value(a[0], &r) == LT_OK;
    if((gt && gs) || (gr && gs)) {
        double by = gt ? th : r;
        if(!(by > 0)) return true;
        num(s, 10, n1, sizeof n1); num(by, 10, n2, sizeof n2); num(s / by, 10, n3, sizeof n3);
        line("From the arc", true);
        sy(gt ? "r = Arc" DIV THETA " = %s" DIV "%s = %s" : THETA " = Arc" DIV "r = %s" DIV "%s = %s", n1, n2, n3);
        if(!gt) { th = s / by; gt = true; }
    }
    if(gt && th > 0 && th < DM_PI - 1e-9) {
        num(th, 10, n1, sizeof n1); num(DM_PI - th, 7, n2, sizeof n2); num((DM_PI - th) / 2, 7, n3, sizeof n3);
        line("Left over on a straight line", true);
        sy(PI "-%s = %s", n1, n2);
        sy("Two equal angles: (" PI "-%s)" DIV "2 = %s", n1, n3);
    }
    return true;
}

/* type t the Edexcel way; false: it has none of its own (x_solve.c's is used) */
bool xs_was_deg;
static bool e_solve(int t, char const (*a)[200], uint8_t const *ch, bool *ok)
{
    switch(t) {
    case XS_STAT: *ok = e_stat(a, ch); break;
    case XS_TANGENT: *ok = e_tangent(a, ch); break;
    case XS_AREA: *ok = e_area(a, ch); break;
    case XS_PFRAC: *ok = e_pfrac(a, ch); break;
    case XS_PARAM: *ok = e_param(a, ch); break;
    case XS_BINOM: *ok = e_binom(a); break;
    case XS_SUBST: *ok = e_subst(a, ch); break;
    case XS_ROOT: *ok = e_root(a, ch); break;
    case XS_RATES: *ok = e_rates(a, ch); break;
    case XS_TRIG: *ok = e_trig(a); break;
    case XS_SECTOR: *ok = e_sector(a); break;
    case XS_RFORM: *ok = e_rform(a, ch); break;
    case XS_MODEL: *ok = e_model(a, ch); break;
    case XS_DE: cas_show_tidy = true; *ok = e_de(a + 1, ch); cas_show_tidy = false; break;     /* e^(-kt) stays so */
    case XS_WAVE: *ok = t_wave(a, ch); break;
    default: return false;
    }
    return true;
}
