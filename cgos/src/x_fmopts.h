/* V200FMOPTS: the Further Maths options of every board (OCR MEI Extra Pure, OCR A Additional Pure, Edexcel Further Pure 1
   and 2), part of x_furth.c, with the helpers of x_further.h, x_further2.h and x_aqafm.h: recurrence relations, surfaces,
   groups, binary operations. x_fmopts2.h: number theory, counting, series, substitutions. x_fnum.h: Numerical Methods.
   Every answer is checked by numbers before it is shown; tables and lists are on the heap. */

//--- Recurrence relations ------------------------------------------------------------------

#define U_N "u" SN
#define U_N1 "u" SN "\xe5\xdb" S1
#define U_N2 "u" SN "\xe5\xdb" S2
#define N_ c_sym(SN_)
/* e's value with N = n (letters: numbers of their own) */
static double at_n(cx e, double n) { double v[S_COUNT]; for(int i = 0; i < S_COUNT; i++) v[i] = i < 26 ? 1.3 + 0.17 * i : NAN; v[S_PI] = M_PI; v[S_E] = M_E; v[SN_] = n; return cas_eval(e, v); }
/* a term of f(n) as (rest) b^n: b, and what is left in *rest */
static cx pow_base(cx t, cx *rest)
{
    cx b = c_int(1), r = c_int(1);
    for(int i = 0; i < (c_type(t) == C_MUL ? c_n(t) : 1); i++) {
        cx u = c_type(t) == C_MUL ? c_arg(t, i) : t;
        cx ex = c_type(u) == C_POW ? c_arg(u, 1) : 0, k = ex && c_free_of(c_arg(u, 0), SN_) && !c_free_of(ex, SN_) ? cas_diff(ex, SN_) : 0;
        if(k && !c_free_of(k, SN_)) return 0;
        if(!k) { r = c_mul(r, u); continue; }
        b = c_mul(b, c_pow(c_arg(u, 0), k));
        r = c_mul(r, c_pow(c_arg(u, 0), sm(cas_subst(ex, SN_, c_int(0)))));
    }
    *rest = r;
    return sm(b);
}
static bool same(cx a, cx b) { return !cas_error && c_is(sm(cas_expand(c_sub(a, b))), 0); }
/* c2 u(n+2) + c1 u(n+1) + c0 u(n) as a row, = q */
static void rec_row(cx const *c, int ord, cx q)
{
    cx r[4];
    char t[110];
    static char const *const nm[3] = { U_N2, U_N1, U_N };
    snprintf(t, sizeof t, "%s = \x06" "3", lin_txt(c + 2 - ord, nm + 2 - ord, ord + 1, r));
    fwm(t, r[0], r[1], ord == 2 ? r[2] : r[0], q);
}
/* the next term by a rule that is no straight line: V = g(U). The terms, where it stays, what it does (n0 the first n) */
static bool rec_nl(A, cx e, int lo)
{
    bool ok = true;
    cas_error = 0;
    cx X = c_sym(S_X), g = lin1(e, 19 + lo), r[8];
    if(!g || cas_error) return fail("Math ERROR", "The next term by itself:\nV=3U-U" SQ, 0);
    g = cas_subst(g, 18 + lo, X);
    if(lo != 2) g = cas_subst(g, SN_, c_add(N_, c_int(2 - lo)));
    bool hn = !c_free_of(g, SN_);
    double n0 = 0, w[24];
    if(a[1][0] && (!value_of(a[1], &n0, 1, "A whole number") || n0 != floor(n0) || fabs(n0) > 99)) return fail("Range ERROR", "A whole number", 1);
    cx u0 = a[2][0] ? fparse(a[2], 2, &ok, false) : 0;
    if(!ok) return false;
    int lt = fletter(hn ? cas_subst(g, SN_, c_int(2)) : g, -1), nr = 0;
    char t[200];
    if(u0) {
        head("The terms, one from the last");
        cx u = u0, nx[3];
        fw(U_N1 " = " R0, cas_subst(g, S_X, c_sym(20)));
        for(int i = 0; i < (lt >= 0 ? 3 : 6); i++) {
            cx v = sm(cas_expand(cas_subst(cas_subst(g, S_X, u), SN_, c_int((int64_t)n0 + i))));
            int64_t p, q;
            if(cas_error || !v) return fail("Math ERROR", "A term has no value", 2);
            if(c_rational(v, &p, &q) ? q > 9999 || llabs(p) > 999999 : lt < 0 && fletter(v, -1) < 0) v = c_flt(at_n(v, 0));
            if(lt >= 0 && i && c_has_float(v)) break;       /* too long to read, and no question goes there */
            snprintf(t, sizeof t, "n=%d: " R0, (int)n0 + i + 1);
            fw(t, v);
            if(i < 3) nx[i] = v;
            u = v;
        }
        if(lt < 0) { snprintf(t, sizeof t, "n=%d, %d, %d: ", (int)n0 + 1, (int)n0 + 2, (int)n0 + 3); fa(plab(t), R0 ", " R1 ", " R2, nx[0], nx[1], nx[2]); }
        next_part();
    }
    if(!hn) {
        head("Where it stays the same");
        fl("A constant sequence, or a limit x, has " U_N1 " = " U_N " = x:");
        fw("x = " R0, g);
        cx q = sm(cas_together(c_sub(X, g))), tp = q ? cas_top(q) : 0;
        if(cas_error || !tp) { cas_error = 0; tp = c_sub(X, g); }
        cx z = c_is(q, 0) ? 0 : cas_solve(c_rel(R_EQ, cas_expand(tp), c_int(0)), S_X);
        if(z && !cas_error) for(int i = 0; i < (c_type(z) == C_LIST ? c_n(z) : 1) && nr < 8; i++) {
            cx p = c_type(z) == C_LIST ? c_arg(z, i) : z;
            if(c_type(p) == C_REL) p = c_arg(p, 1);
            if(!isfinite(lev(p, -1, 0)) || !c_free_of(p, S_X)) continue;
            r[nr++] = sm(p);
            fw("x = " R0, r[nr - 1]);
            fa(nr > 1 ? "" : plab("Stays at "), "x = " R0, r[nr - 1]);
        }
        cas_error = 0;
        if(!nr) fl("No exact value found");
        if(nr) {
            next_part();
            head("Do the terms go there?");
            cx d = sm(cas_diff(g, S_X));
            fw("The slope of the rule: " R0, d);
            for(int i = 0; i < nr && !cas_error; i++) {
                cx m = sm(cas_expand(cas_subst(d, S_X, r[i])));
                double mv = fabs(fval(m));
                fw(!isfinite(mv) ? "x = " R0 ": slope " R1 ", terms near it go to it if that is between -1 and 1" : mv < 1 - 1e-9 ? "x = " R0 ": slope " R1 ", between -1 and 1: terms near it go to it" : mv > 1 + 1e-9 ? "x = " R0 ": slope " R1 ", not between -1 and 1: terms near it move away" : "x = " R0 ": slope " R1 ": this doesn't say", r[i], m);
            }
            cas_error = 0;
        }
        if(lt >= 0 && u0 && fletter(u0, -1) < 0) {  /* the letter that keeps the first term */
            cx c = cas_expand(c_sub(cas_subst(g, S_X, u0), u0)), z = cas_solve(c_rel(R_EQ, c, c_int(0)), lt);
            if(z && !cas_error) {
                next_part();
                head("For every term to be the first one");
                fw(R0 " = " R1, cas_subst(g, S_X, u0), u0);
                bool first = true;
                for(int i = 0; i < (c_type(z) == C_LIST ? c_n(z) : 1); i++) {
                    cx p = c_type(z) == C_LIST ? c_arg(z, i) : z;
                    if(c_type(p) == C_REL) p = c_arg(p, 1);
                    if(!isfinite(fval(p))) continue;
                    fw(R0 " = " R1, c_sym(lt), p); fa(first ? plab("Constant if ") : "", R0 " = " R1, c_sym(lt), p);
                    first = false;
                }
            }
            cas_error = 0;
        }
    }
    if(u0 && lt < 0 && fletter(u0, -1) < 0) {
        double v[S_COUNT], x = at_n(u0, 0), half = 0;
        int k = 0, up = 0, dn = 0, per = 0, turn = 0, big = 0;
        for(int i = 0; i < S_COUNT; i++) v[i] = NAN;
        v[S_PI] = M_PI; v[S_E] = M_E;
        #define STEP(x, n) (v[S_X] = (x), v[SN_] = (n), cas_eval(g, v))
        double last = 0;
        for(k = 0; k < 3000; k++) {
            double y = STEP(x, n0 + k), d = y - x;
            if(!isfinite(y) || fabs(y) > 1e15) { big = isfinite(y) || fabs(x) > 1e9 ? 1 : 2; break; }
            if(k < 40 && fabs(d) > 1e-9) { if(d > 0) up++; else dn++; if(last * d < 0) turn++; last = d; }
            if(k == 1500) half = y;
            x = y;
        }
        next_part();
        head("As n gets large");
        if(big == 1) { fl(dn && up ? "The terms swing further and further apart: it diverges" : up ? "The terms get larger without limit: it diverges" : "The terms go down without limit: it diverges"); answer_text(plab("It diverges")); }
        else if(big) { fl("A term has no value: the rule stops there"); answer_text(plab("It stops: no value")); }
        else if(!hn) {
            w[0] = x;
            for(int i = 1; i <= 12; i++) { w[i] = STEP(w[i - 1], 0); if(!per && fabs(w[i] - w[0]) < 1e-8 * (1 + fabs(x))) per = i; }
            int at = -1;
            for(int i = 0; i < nr; i++) if(fabs(lev(r[i], -1, 0) - x) < (per == 1 ? 1e-6 : 1e-2) && (per == 1 || fabs(lev(r[i], -1, 0) - x) < 0.8 * fabs(lev(r[i], -1, 0) - half))) at = i;
            if(per == 1 || at >= 0) {
                cx l = at >= 0 ? r[at] : c_flt(x);
                fl(!up && !dn ? "Every term is the same" : turn > 2 ? "The terms are in turn above and below, closer each time" : turn ? "The terms settle" : up ? "The terms go up all the time, by less and less" : "The terms go down all the time, by less and less");
                fw("so " U_N " " TO_ " " R0, l); fa(plab(""), U_N " " TO_ " " R0, l);
            }
            else if(per > 1) {
                int m = snprintf(t, sizeof t, "It goes round %d values: ", per);
                for(int i = 0; i < per && m < 150; i++) m += snprintf(t + m, sizeof t - m, "%s%s", i ? ", " : "", dtx(round(w[i] * 1e8) / 1e8));
                fl(t); fl("so it doesn't settle to one value"); answer_text(plab(t));
            }
            else { fl("No limit and no short cycle after 3000 terms"); answer_text(plab("No limit found")); }
        }
        else { double y = STEP(x, n0 + k); if(fabs(y - x) < 1e-7 * (1 + fabs(x))) { fw("so " U_N " " TO_ " " R0, c_flt(x)); fa(plab(""), U_N " " TO_ " " R0, c_flt(x)); } else fl("No limit after 3000 terms"); }
        double nd, gv;
        if(a[4][0]) {
            if(!value_of(a[4], &nd, 4, "A whole number")) return false;
            if(nd != floor(nd) || nd < n0 || nd > n0 + 100000) return fail("Range ERROR", "n: a whole number", 4);
            x = at_n(u0, 0);
            for(k = 0; k < (int)(nd - n0); k++) x = STEP(x, n0 + k);
            if(!isfinite(x)) return fail("Math ERROR", "That term has no value", 4);
            snprintf(t, sizeof t, "n=%s: ", dtx(nd));
            S->value(plab(t), c_flt(x));
        }
        if(a[5][0]) {
            if(!value_of(a[5], &gv, 5, "A number")) return false;
            x = at_n(u0, 0);
            bool above = x <= gv;
            double b4 = x;
            for(k = 0; k < 20000 && isfinite(x) && !(above ? x > gv : x < gv); k++) { b4 = x; x = STEP(x, n0 + k); }
            if(k >= 20000 || !isfinite(x)) return fail("No Solution", "It never goes past that", 5);
            next_part();
            head("When it passes the value");
            snprintf(t, sizeof t, "n=%s: %s; n=%s: %s", dtx(n0 + k - 1), dtx(b4), dtx(n0 + k), dtx(x)); fl(t);
            snprintf(t, sizeof t, "First %s %s: n=%s", above ? "above" : "below", dtx(gv), dtx(n0 + k)); fl(t); answer_text(plab(t));
        }
        #undef STEP
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}
/* 0 the equation (U: u(n), V and W the next two, T and S the two before), 1 the first n, 2 u there, 3 the next u,
   4 find u(n) for this n, 5 the least n with u(n) past this */
static bool t_frec(A)
{
    bool ok = true;
    cx e = eq_of(a[0], 0, &ok), c[3], c0 = c_int(0);      /* c[0] u(n+2), c[1] u(n+1), c[2] u(n) */
    if(!ok) return false;
    int lo = 9, hi = -9;
    for(int i = 0; i < 5; i++) if(!c_free_of(e, 18 + i)) { if(lo == 9) lo = i; hi = i; }
    int ord = hi - lo;
    if(lo == 9 || ord < 1 || ord > 2) return fail("Syntax ERROR", U_N " as U, " U_N1 " as V, " U_N2 " as W:\nV=3U+2, W-4V+4U=3N", 0);
    cx F = e;
    for(int i = 0; i < 3; i++) {
        c[2 - i] = lo + i < 5 ? sm(cas_diff(e, 18 + lo + i)) : c0;
        if(lo + i < 5) F = cas_subst(F, 18 + lo + i, c0);
    }
    for(int i = 0; i < 3; i++) for(int s = 18; s < 23; s++) if(!c[i] || !c_free_of(c[i], s) || !c_free_of(c[i], SN_)) return ord == 1 ? rec_nl(a, e, lo) : fail("Math ERROR", "Only numbers in front of\nU, V and W", 0);
    if(lo != 2) F = cas_subst(F, SN_, c_add(N_, c_int(2 - lo)));       /* written with u(n) as the lowest */
    F = cas_expand(c_neg(sm(F)));
    if(c_type(c[2 - ord]) == C_NUM && c_float(c[2 - ord]) < 0) { for(int i = 0; i < 3; i++) c[i] = sm(c_neg(c[i])); F = cas_expand(c_neg(F)); }
    if(cas_error) return fail("Math ERROR", NULL, 0);
    double n0 = 0;
    if(a[1][0] && (!value_of(a[1], &n0, 1, "A whole number") || n0 != floor(n0) || fabs(n0) > 99)) return fail("Range ERROR", "A whole number", 1);
    cx u0 = a[2][0] ? fparse(a[2], 2, &ok, false) : 0, u1 = a[3][0] ? fparse(a[3], 3, &ok, false) : 0;
    if(!ok) return false;
    if(ord == 2 && !u0 != !u1) return fail("Missing Value", "Both first terms, or neither", u0 ? 3 : 2);
    if(!u0 && (a[4][0] || a[5][0])) return fail("Missing Value", "The first terms", 2);

    head("Auxiliary equation");
    rec_row(c, ord, F);
    cx M = c_sym(12), m[2], cf, uA = c_sym(0), uB = c_sym(1), ub[2] = { 0 };
    bool rep = false, cpl = false;
    if(ord == 1) {
        m[0] = m[1] = sm(c_div(c_neg(c[2]), c[1]));
        fw(R0 " = 0, so m = " R1, c_add(c_mul(c[1], M), c[2]), m[0]);
        ub[0] = c_pow(m[0], N_);
        cf = c_mul(uA, ub[0]);
    }
    else {
        cx D = sm(cas_expand(c_sub(c_mul(c[1], c[1]), c_mul(c_int(4), c_mul(c[0], c[2]))))), p = sm(c_div(c_neg(c[1]), c_mul(c_int(2), c[0])));
        cx tw = c_mul(c_int(2), c[0]);
        fw(R0 " = 0", c_add(c_add(c_mul(c[0], c_powi(M, 2)), c_mul(c[1], M)), c[2]));
        double dv = at_n(D, 0);
        if(!isfinite(dv)) return fail("Math ERROR", NULL, 0);
        rep = c_is(D, 0); cpl = !rep && dv < 0;
        if(rep) {
            m[0] = m[1] = p;
            fw("m = " R0 " (twice)", p);
            ub[0] = c_pow(p, N_); ub[1] = c_mul(N_, ub[0]);
            cf = c_mul(c_add(uA, c_mul(uB, N_)), ub[0]);
        }
        else if(!cpl) {
            cx h = sm(c_div(c_sqrt(D), tw));
            m[0] = sm(c_add(p, h)); m[1] = sm(c_sub(p, h));
            fw("m = " R0 " or m = " R1, m[0], m[1]);
            for(int i = 0; i < 2; i++) ub[i] = c_pow(m[i], N_);
            cf = c_add(c_mul(uA, ub[0]), c_mul(uB, ub[1]));
        }
        else {
            cx h = sm(c_div(c_sqrt(sm(c_neg(D))), tw)), r = sm(c_sqrt(sm(c_div(c[2], c[0]))));
            if(fval(h) < 0) h = sm(c_neg(h));
            fw(root_txt(p, h), p, h);
            cx th = fangle(atan2(fval(h), fval(p)));
            if(!isfinite(fval(th))) return fail("Math ERROR", "Letters: only with real roots", 0);
            fw("modulus r = " R0 ", argument " THETA " = " R1, r, th);
            fl("so " U_N " = r" "\x04" "n\x03" "(a cos n" THETA "+b sin n" THETA ")");
            cx rn = c_pow(r, N_), an = c_mul(N_, th);
            ub[0] = c_mul(rn, c_fn(F_COS, an)); ub[1] = c_mul(rn, c_fn(F_SIN, an));
            cf = c_mul(rn, c_add(c_mul(uA, c_fn(F_COS, an)), c_mul(uB, c_fn(F_SIN, an))));
            m[0] = m[1] = r;
        }
    }
    bool hom = c_is(F, 0);
    fw(hom ? U_N " = " R0 : "Complementary function: " R0, cf);

    cx P = c0;                              /* a particular solution, one b^n at a time */
    if(!hom) {
        next_part();
        head("Particular solution");
        cx left = F;
        for(int guard = 0; guard < 6 && !c_is(left, 0); guard++) {
            cx b = 0, q = c0, rest = c0;
            for(int i = 0; i < (c_type(left) == C_ADD ? c_n(left) : 1); i++) {
                cx t = c_type(left) == C_ADD ? c_arg(left, i) : left, r, bt = pow_base(t, &r);
                if(!bt || cas_error) return fail("Math ERROR", "f(n): powers of n, numbers and\nkd^n", 0);
                if(!b) b = bt;
                if(same(b, bt)) q = c_add(q, r); else rest = c_add(rest, t);
            }
            cx qc[8], tl = c0, k[8];
            int d = c_free_of(q = cas_expand(q), SN_) ? 0 : cas_poly(q, SN_, qc, 6);
            if(d < 0) return fail("Math ERROR", "f(n): powers of n, numbers and\nkd^n", 0);
            if(!d) qc[0] = q;
            int mu = 0;                     /* how often b is a root */
            if(!cpl) mu = same(b, m[0]) + (ord == 2 && same(b, m[1]));
            static uint8_t const lt[7] = { 2, 3, 4, 5, 6, 7, 9 };
            for(int i = 0; i <= d; i++) tl = c_add(tl, c_mul(c_sym(lt[i]), c_powi(N_, d - i)));
            cx bn = c_is(b, 1) ? c_int(1) : c_pow(b, N_), tr = c_mul(d ? tl : c_sym(lt[0]), c_mul(c_powi(N_, mu), bn));
            if(mu) fw(mu == 2 ? R0 " and n" "\xa9" R0 " are in it already: times n" SQ : R0 " is in it already: times n", c_is(b, 1) ? c_int(1) : c_pow(b, N_));
            fw("Try " U_N " = " R0, tr);
            cx pl = c_mul(tl, c_powi(N_, mu)), L = c0;     /* L[pl b^n] / b^n */
            for(int i = 0; i <= ord; i++) L = c_add(L, c_mul(c_mul(c[2 - i], c_powi(b, i)), cas_subst(pl, SN_, c_add(N_, c_int(i)))));
            L = cas_expand(sm(cas_expand(c_sub(L, q))));
            if(!c_is(b, 1)) fw("Put it in and divide by " R0 ": " R1 " = " R2, bn, sm(cas_expand(c_add(L, q))), q);
            else fw("Put it in: " R0 " = " R1, cas_expand(c_add(L, q)), q);
            cx val = pl;
            for(int i = 0; i <= d; i++) {   /* from the highest power down */
                cx lc = cas_expand(L);
                for(int j = 0; j < d - i; j++) lc = c_mul(cas_diff(lc, SN_), c_rat(1, j + 1));
                lc = cas_expand(cas_subst(lc, SN_, c0));
                k[i] = lin1(lc, lt[i]);
                if(!k[i] || cas_error) return fail("Math ERROR", "No particular solution found", 0);
                char t[40];
                snprintf(t, sizeof t, d - i > 1 ? "n\x04%d\x03: " : d - i ? "n: " : d ? "numbers: " : "", d - i);
                strcat(t, R0 " = 0, " R1 " = " R2);
                if(d) fw(t, lc, c_sym(lt[i]), k[i]); else fw(R0 " = " R1, c_sym(lt[i]), k[i]);
                L = sm(cas_expand(cas_subst(L, lt[i], k[i])));
                val = cas_subst(val, lt[i], k[i]);
            }
            P = c_add(P, c_mul(sm(cas_expand(val)), bn));
            left = cas_expand(rest);
        }
        fw("Particular solution: " R0, P);
    }
    next_part();
    cx gen = c_add(cf, P);
    head("General solution");
    fwm(U_N " = " R0, gen);
    if(!u0) { fa(plab(""), U_N " = " R0, gen); return !cas_error || fail("Math ERROR", NULL, 0); }

    next_part();
    head("Put in the first terms");
    cx sol, e0 = sm(cas_subst(gen, SN_, c_int((int64_t)n0))), va = 0, vb = 0;
    fwm("n = " R0 ": " R1 " = " R2, c_int((int64_t)n0), e0, u0);
    if(ord == 1) {
        va = lin1(cas_expand(c_sub(e0, u0)), 0);
        if(!va) return fail("Math ERROR", "The first term doesn't fit", 2);
        fw(R0 " = " R1, uA, va);
        sol = cas_subst(gen, 0, va);
    }
    else {
        cx e1 = sm(cas_subst(gen, SN_, c_int((int64_t)n0 + 1)));
        fwm("n = " R0 ": " R1 " = " R2, c_int((int64_t)n0 + 1), e1, u1);
        if(!lin_solve(cas_expand(c_sub(e0, u0)), cas_expand(c_sub(e1, u1)), 0, 1, &va, &vb)) return fail("Math ERROR", "The first terms don't fit", 2);
        fw(R0 " = " R1 ", " R2 " = " R3, uA, va, uB, vb);
        sol = cas_subst(cas_subst(gen, 0, va), 1, vb);
    }
    /* the terms themselves, by the relation, must agree */
    double x0 = at_n(u0, 0), x1 = u1 ? at_n(u1, 0) : 0;
    double cn[3] = { at_n(c[0], 0), at_n(c[1], 0), at_n(c[2], 0) };
    if(!u1 || ord == 1) x1 = (at_n(F, n0) - cn[2] * x0) / cn[1];
    double s0 = x0, s1 = x1;
    char row[160];
    int k = snprintf(row, sizeof row, "Terms: %s, %s", dtx(x0), dtx(x1));
    for(int i = 2; i < 7; i++) {
        double x2 = ord == 1 ? (at_n(F, n0 + i - 1) - cn[2] * s1) / cn[1] : (at_n(F, n0 + i - 2) - cn[1] * s1 - cn[2] * s0) / cn[0];
        double y = at_n(sol, n0 + i);
        if(!isfinite(y) || fabs(y - x2) > 1e-7 * (1 + fabs(x2))) return fail("Math ERROR", "No exact formula found", 0);
        s0 = s1; s1 = x2;
        if(i < 6 && k < 130) k += snprintf(row + k, sizeof row - k, ", %s", dtx(x2));
    }
    fwm(U_N " = " R0, sol);
    fa(plab(""), U_N " = " R0, sol);
    if(isfinite(fval(u0)) && fletter(sol, SN_) < 0) fl(row);

    bool num_ok = fletter(sol, SN_) < 0 || (fletter(sol, SN_) == 13);
    if(num_ok && !cpl) {                    /* what it does as n grows: the largest |b| with something in front */
        cx pe = cas_expand(P), bb = 0, co = c0;
        double best = -1;
        int np = c_type(pe) == C_ADD ? c_n(pe) : 1;
        for(int i = 0; i < np + 2; i++) {
            cx t = i < 2 ? (i ? (vb ? vb : c0) : va) : c_type(pe) == C_ADD ? c_arg(pe, i - 2) : pe, r = t, b = i < 2 ? m[i] : pow_base(t, &r);
            if(!b || cas_error) { cas_error = 0; best = -1; break; }
            if(c_is(t, 0)) continue;
            cx rc[8];
            int d = i < 2 ? i && rep : c_free_of(r, SN_) ? 0 : cas_poly(r, SN_, rc, 6);
            double v = fabs(fval(b)) * 100 + d;         /* (a power of n breaks a tie) */
            if(i >= 2 && d > 0) r = rc[d];
            r = c_mul(r, c_powi(N_, d));
            if(best >= 0 && fabs(v - best) < 1e-9 && same(b, bb)) co = sm(c_add(co, r));
            else if(v > best) { best = v; bb = b; co = r; }
        }
        if(best >= 0 && bb) {
            double bv = fval(bb);
            next_part();
            head("As n gets large");
            if(best < 100 - 1e-9) { fw("Every power " TO_ " 0, so " U_N " " TO_ " 0"); answer_text(plab(U_N " " TO_ " 0")); }
            else if(c_is(bb, 1) && c_free_of(co, SN_)) { fw("The powers " TO_ " 0, so " U_N " " TO_ " " R0, co); fa(plab(""), U_N " " TO_ " " R0, co); }
            else {
                cx lead = c_mul(co, c_is(bb, 1) ? c_int(1) : c_pow(bb, N_));
                fw("The largest part is " R0, lead);
                if(bv > 0 && !c_is(bb, 1) && c_free_of(co, SN_)) { fw(FRA(U_N, R0) " " TO_ " " R1, c_pow(bb, N_), co); fa(plab(""), FRA(U_N, R0) " " TO_ " " R1, c_pow(bb, N_), co); }
                char const *w = bv < 0 ? best > 100 + 1e-9 || !c_free_of(co, SN_) ? U_N " oscillates and diverges" : U_N " oscillates" : fval(cas_subst(co, SN_, c_int(1))) > 0 ? U_N " increases without limit" : U_N " decreases without limit";
                fl(w); answer_text(plab(w));
            }
        }
        cas_error = 0;
    }
    if(a[4][0]) {
        cx nv = fparse(a[4], 4, &ok, false), v;
        double nd;
        if(!ok) return false;
        if(!isfinite(nd = fval(nv)) || nd != floor(nd)) return fail("Range ERROR", "n: a whole number", 4);
        next_part();
        v = sm(cas_subst(sol, SN_, nv));
        if(!v || cas_error) { cas_error = 0; v = c_flt(at_n(sol, nd)); }
        head("The term asked for");
        fw("n = " R0 ": " R1, nv, v);
        char l[24];
        snprintf(l, sizeof l, "n=%s: ", dtx(nd));
        S->value(plab(l), v);
    }
    if(a[5][0]) {
        double g;
        if(!value_of(a[5], &g, 5, "A number")) return false;
        double first = at_n(sol, n0);
        bool up = first < g;
        int i = 0;
        for(; i < 5000; i++) { double y = at_n(sol, n0 + i); if(!isfinite(y)) break; if(up ? y > g : y < g) break; }
        double y = at_n(sol, n0 + i), b4 = at_n(sol, n0 + i - 1);
        if(i >= 5000 || !isfinite(y)) return fail("No Solution", "It never goes past that", 5);
        next_part();
        head("When it passes the value");
        char t[96];
        snprintf(t, sizeof t, "n=%s: %s; n=%s: %s", dtx(n0 + i - 1), dtx(b4), dtx(n0 + i), dtx(y)); fl(t);
        snprintf(t, sizeof t, "First %s %s: n=%s", up ? "above" : "below", dtx(g), dtx(n0 + i)); fl(t); answer_text(plab(t));
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Surfaces z = f(x, y) and g(x, y, z) = c -------------------------------------------------

typedef struct { cx v[4]; } pt4_t;          /* x, y, z and the multiplier (letter L) */
typedef struct { pt4_t s[12]; int n; bool whole, stuck; } sys_t;
static int const sys_sym[4] = { S_X, SY, SZ, 11 };
/* the value every other letter has while a sign is looked at (a surface z = x^3-3axy); none: no value */
static double sys_let = NAN;
static void sys_vals(double *v) { for(int i = 0; i < S_COUNT; i++) v[i] = i < 26 ? sys_let * (1 + 0.07 * i) : NAN; v[S_PI] = M_PI; v[S_E] = M_E; }
static double num_at(cx e, double const *x) { double v[S_COUNT]; sys_vals(v); for(int i = 0; i < 4; i++) v[sys_sym[i]] = x[i]; return cas_eval(e, v); }
static double xval(cx e) { double v[S_COUNT]; sys_vals(v); for(int i = 0; i < 4; i++) v[sys_sym[i]] = NAN; return cas_eval(e, v); }
/* x^n = c with letters in c, c an nth power: a^3 gives a; 0 when it is not that */
static cx sys_root(cx e, int s)
{
    cx c[7];
    int d = cas_poly(e, s, c, 6);
    if(cas_error || d < 2) { cas_error = 0; return 0; }
    for(int i = 1; i < d; i++) if(!c_is(c[i], 0)) return 0;
    cx v = sm(cas_factor(sm(c_div(c_neg(c[0]), c[d])))), r = c_int(1);
    if(cas_error || !v) { cas_error = 0; return 0; }
    for(int i = 0; i < (c_type(v) == C_MUL ? c_n(v) : 1); i++) {
        cx u = c_type(v) == C_MUL ? c_arg(v, i) : v;
        int64_t k;
        if(c_type(u) == C_NUM) {
            if(c_float(u) < 0 && !(d & 1)) return 0;
            u = c_float(u) < 0 ? c_neg(sm(c_pow(c_neg(u), c_rat(1, d)))) : sm(c_pow(u, c_rat(1, d)));
        }
        else if(c_type(u) == C_POW && c_integer(c_arg(u, 1), &k) && k % d == 0) u = c_powi(c_arg(u, 0), (int)(k / d));
        else return 0;
        r = c_mul(r, u);
    }
    r = sm(r);
    if(cas_error) { cas_error = 0; return 0; }
    if(d & 1) return r;
    cx two[2] = { r, sm(c_neg(r)) };
    return c_raw(C_LIST, two, 2);
}
/* every real solution of the equations e[i] = 0 in the first nv letters: a factor at a time, a letter that is alone in one
   (its number in front not 0, or 0 with the rest) put into the others, then a root of an equation in one letter */
static void sys_go(cx const *e0, int n, int nv, pt4_t at, int depth, sys_t *o)
{
    cx e[8];
    int m = 0;
    if(cas_error || depth > 14 || o->n >= 12) { o->stuck = true; return; }
    for(int i = 0; i < n; i++) {
        cx q = cas_expand(sm(cas_together(e0[i]))), num = 0;
        if(!q || cas_error) { o->stuck = true; return; }
        if(c_is(q, 0)) continue;
        /* a fraction is 0 where its top is */
        num = cas_top(sm(cas_together(q)));
        if(num && !cas_error) q = cas_expand(num);
        cas_error = 0;
        bool any = false;
        for(int k = 0; k < nv; k++) any |= !c_free_of(q, sys_sym[k]);
        if(!any) return;                    /* a number that is not 0: none here */
        e[m++] = q;
    }
    if(!m) {
        for(int k = 0; k < nv; k++) if(!at.v[k]) { o->whole = true; return; }
        for(int k = 0; k < nv; k++) if(!isfinite(xval(at.v[k]))) return;
        for(int i = 0; i < o->n; i++) { bool eq = true; for(int k = 0; k < nv; k++) eq &= fabs(xval(o->s[i].v[k]) - xval(at.v[k])) < 1e-9; if(eq) return; }
        o->s[o->n++] = at;
        return;
    }
    for(int i = 0; i < m; i++) {            /* a product: each factor by itself */
        cx f = cas_factor(e[i]);
        if(!f || cas_error) { cas_error = 0; continue; }
        cx parts[8]; int np = 0;
        if(c_type(f) == C_MUL || c_type(f) == C_POW) for(int j = 0; j < (c_type(f) == C_MUL ? c_n(f) : 1) && np < 8; j++) {
            cx u = c_type(f) == C_MUL ? c_arg(f, j) : f;
            if(c_type(u) == C_POW) u = c_arg(u, 0);
            for(int k = 0; k < nv; k++) if(!c_free_of(u, sys_sym[k])) { parts[np++] = u; break; }
        }
        /* a letter that every term has: cas_factor may leave it in */
        if(np < 2) for(int k = 0; k < nv; k++) if(!c_free_of(e[i], sys_sym[k]) && c_is(sm(cas_subst(e[i], sys_sym[k], c_int(0))), 0)) {
            cx q = cas_expand(sm(c_div(e[i], c_sym(sys_sym[k]))));
            if(q && !cas_error && c_type(e[i]) != C_SYM) { parts[0] = c_sym(sys_sym[k]); parts[1] = q; np = 2; break; }
            cas_error = 0;
        }
        if(np < 2) { if(np == 1) e[i] = cas_expand(parts[0]); continue; }
        for(int j = 0; j < np; j++) {
            bool any = false;
            for(int k = 0; k < nv; k++) any |= !c_free_of(parts[j], sys_sym[k]);
            if(!any) continue;
            cx g[8];
            memcpy(g, e, sizeof g);
            g[i] = parts[j];
            sys_go(g, m, nv, at, depth + 1, o);
        }
        return;
    }
    int bi = -1, bk = 0, bw = 99;           /* the equation and letter to use: a number in front first */
    cx bq = 0;
    for(int i = 0; i < m; i++) for(int k = 0; k < nv; k++) {
        if(c_free_of(e[i], sys_sym[k])) continue;
        cx q = cas_expand(cas_diff(e[i], sys_sym[k]));
        if(cas_error || !q) { cas_error = 0; continue; }
        if(!c_free_of(q, sys_sym[k])) continue;
        int w = c_type(q) == C_NUM ? 0 : isfinite(xval(q)) ? 1 : 3;
        if(w < bw) { bw = w; bi = i; bk = k; bq = q; }
    }
    if(bi >= 0 && (bw < 3 || m > 1)) {
        int s = sys_sym[bk];
        cx rest = cas_expand(cas_subst(e[bi], s, c_int(0))), v = sm(c_div(c_neg(rest), bq)), g[8];
        int k = 0;
        for(int i = 0; i < m; i++) if(i != bi) g[k++] = cas_subst(e[i], s, v);
        /* the other letters are found first; then this one from them */
        sys_t *t = calloc(1, sizeof *t);
        if(!t) { o->stuck = true; return; }
        pt4_t from = at;
        from.v[bk] = c_int(0);              /* (a place holder: worked out below) */
        sys_go(g, k, nv, from, depth + 1, t);
        o->whole |= t->whole; o->stuck |= t->stuck;
        for(int i = 0; i < t->n && o->n < 12; i++) {
            pt4_t p = t->s[i];
            cx z = v, q0 = bq;
            for(int j = 0; j < nv; j++) if(j != bk) { z = cas_subst(z, sys_sym[j], p.v[j]); q0 = cas_subst(q0, sys_sym[j], p.v[j]); }
            if(cas_error || fabs(xval(q0)) < 1e-12) { cas_error = 0; continue; }
            p.v[bk] = sm(z);
            sys_go(NULL, 0, nv, p, depth + 1, o);
        }
        free(t);
        if(bw == 3 && !c_is(rest, 0)) {     /* its number in front 0, and the rest 0 too */
            k = 0;
            for(int i = 0; i < m; i++) if(i != bi) g[k++] = e[i];
            if(k < 6) { g[k++] = bq; g[k++] = rest; sys_go(g, k, nv, at, depth + 1, o); }
        }
        return;
    }
    for(int i = 0; i < m; i++) {            /* one letter only: its roots */
        int s = -1, c = 0;
        for(int k = 0; k < nv; k++) if(!c_free_of(e[i], sys_sym[k])) { s = k; c++; }
        if(c != 1) continue;
        cx r = isfinite(sys_let) ? sys_root(e[i], sys_sym[s]) : 0;
        if(!r) r = cas_solve(c_rel(R_EQ, e[i], c_int(0)), sys_sym[s]);
        if(cas_error || !r) { cas_error = 0; continue; }
        for(int j = 0; j < (c_type(r) == C_LIST ? c_n(r) : 1); j++) {
            cx v = c_type(r) == C_LIST ? c_arg(r, j) : r, g[8];
            if(c_type(v) == C_REL) v = c_arg(v, 1);
            if(!isfinite(xval(v))) continue;
            int k = 0;
            pt4_t w = at;
            w.v[s] = v;
            for(int q = 0; q < m; q++) if(q != i) g[k++] = cas_subst(e[q], sys_sym[s], v);
            sys_go(g, k, nv, w, depth + 1, o);
        }
        return;
    }
    /* two of one shape (squares): one less the other */
    if(m >= 2 && depth < 8) for(int i = 0; i < m; i++) for(int j = 0; j < m; j++) for(int k = 0; k < nv; k++) {
        if(i == j) continue;
        cx p[7], q[7];
        int dp = cas_poly(e[i], sys_sym[k], p, 6), dq = cas_poly(e[j], sys_sym[k], q, 6);
        if(cas_error) { cas_error = 0; continue; }
        if(dp < 2 || dq != dp || c_type(p[dp]) != C_NUM || c_type(q[dq]) != C_NUM) continue;
        cx g[8];
        memcpy(g, e, sizeof g);
        g[i] = cas_expand(c_sub(e[i], c_mul(e[j], c_div(p[dp], q[dq]))));
        sys_go(g, m, nv, at, depth + 1, o);
        return;
    }
    o->stuck = true;
}
/* the solutions, each tried in the equations; false: they could not all be found */
static bool sys_solve(cx const *e, int n, int nv, sys_t *o)
{
    memset(o, 0, sizeof *o);
    sys_go(e, n, nv, (pt4_t){ { 0 } }, 0, o);
    cas_error = 0;
    int k = 0;
    for(int i = 0; i < o->n; i++) {
        double x[4] = { 0 };
        bool good = true;
        for(int j = 0; j < nv; j++) x[j] = xval(o->s[i].v[j]);
        for(int j = 0; j < n; j++) { double v = num_at(e[j], x); if(!(fabs(v) < 1e-6)) good = false; }
        if(good) o->s[k++] = o->s[i];
    }
    o->n = k;
    for(int i = 0; i < k; i++) for(int j = i + 1; j < k; j++) {       /* in order of x, then y */
        double d = xval(o->s[i].v[0]) - xval(o->s[j].v[0]);
        if(fabs(d) < 1e-9) d = xval(o->s[i].v[1]) - xval(o->s[j].v[1]);
        if(d > 1e-9) { pt4_t t = o->s[i]; o->s[i] = o->s[j]; o->s[j] = t; }
    }
    return !o->stuck;
}
#define CURLY "\xe6\xb9"
#define DLTA "\xe6\x43"                     /* the small delta */
/* (1,2,3) or 1,2,3: how many; 0 when it can't be read */
static int nums_read(char const *s, int f, cx *v, int max)
{
    int n = 0, L = (int)strlen(s);
    (void)f;
    char b[200];
    if(L > 1 && s[0] == '(' && s[L - 1] == ')') { snprintf(b, sizeof b, "%s", s + 1); b[L - 2] = 0; s = b; }
    if(!*s) return 0;
    while(1) {
        cx e = cas_parse_arg(&s);
        if(!e || cas_error || n >= max || (*s && *s != ',')) { cas_error = 0; return 0; }
        v[n++] = cas_subst(e, 23, c_sym(S_X));
        if(!*s) return n;
        s++;
    }
}
static char const *const xyz_nm[3] = { "x", "y", "z" };
/* the row "dg/dx = ..." of a partial derivative */
static void pd_row(char const *top, int k, cx d) { char t[40]; snprintf(t, sizeof t, "\x01" CURLY "%s\x02" CURLY "%s\x03 = \x06" "0", top, xyz_nm[k]); fw(t, d); }

/* 0 Find, 1 the surface, 2 the point, 3 the normal's direction, 4 the section x=, y= or z=, 5 small change in x, y */
static bool fsurf_do(A, uint8_t const *ch)
{
    bool ok = true;
    cx g = eq_of(a[1], 1, &ok), Z = c_sym(SZ), f = 0;
    if(!ok) return false;
    int w = ch[0] < 4 ? ch[0] : 0;
    cx fz = cas_diff(g, SZ);
    if(!cas_error && !c_is(fz, 0) && c_type(fz) == C_NUM) f = cas_expand(sm(c_sub(Z, c_div(g, fz))));        /* z = f(x, y) */
    cas_error = 0;
    if(c_free_of(g, S_X) && c_free_of(g, SY)) return fail("Syntax ERROR", "In x, Y and Z: Z=x" SQ "Y-3xY,\nor x" SQ "+Y" SQ "-Z" SQ "=4", 1);
    int lt = fletter(g, -1);
    if(!c_free_of(g, 11)) return fail("Math ERROR", "Not the letter L: use A or K", 1);
    if(lt >= 0) sys_let = 1.3;
    cx G = f ? c_sub(f, Z) : g, d[3];
    for(int k = 0; k < 3; k++) d[k] = sm(cas_expand(cas_diff(f && k < 2 ? f : G, sys_sym[k])));
    if(cas_error) return fail("Math ERROR", NULL, 1);
    int nv = f ? 2 : 3;
    if(w == 2) {                            /* a section or a contour */
        cx s = eq_of(a[4], 4, &ok);
        if(!ok) return false;
        int k = 0;
        while(k < 3 && c_free_of(s, sys_sym[k])) k++;
        for(int j = 2; j > k; j--) if(!c_free_of(s, sys_sym[j])) k = j;       /* y = 2x: y */
        cx v = k < 3 ? lin1(s, sys_sym[k]) : 0;
        if(!v) return fail("Syntax ERROR", "Section: x=2, Y=0, Y=x,\nor Z=3 (a contour)", 4);
        head(k == 2 ? "The contour" : "The section");
        char t[60];
        snprintf(t, sizeof t, "Put %s = \x06" "0 in:", xyz_nm[k]);
        fw(t, v);
        cx r = f ? cas_expand(sm(cas_subst(f, sys_sym[k], v))) : cas_expand(sm(cas_subst(g, sys_sym[k], v)));
        if(f && k < 2) {
            cx fc = cas_factor(r);
            if(cas_error || !fc) { cas_error = 0; fc = 0; }
            int o = k ? S_X : SY;
            cx pc[8];
            if(fletter(r, -1) >= 0) {       /* letters: a power of x at a time */
                int d = cas_poly(r, o, pc, 6);
                if(!cas_error && d > 0) { r = c_int(0); for(int i = d; i >= 0; i--) { cx u = cas_factor(pc[i]); if(cas_error || !u) { cas_error = 0; u = pc[i]; } r = c_add(r, c_mul(u, c_powi(c_sym(o), i))); } }
                cas_error = 0;
            }
            fw("z = " R0, r);
            fa(plab(""), "z = " R0, r);
            if(fc && c_type(fc) != C_ADD && c_cmp(fc, r)) fw("= " R0, fc);
            /* its turning points */
            cx dr = sm(cas_diff(r, o)), z = c_free_of(dr, o) ? 0 : cas_solve(c_rel(R_EQ, dr, c_int(0)), o);
            if(z && !cas_error) {
                next_part();
                head("Where the section turns");
                snprintf(t, sizeof t, "\x01" "dz\x02" "d%s\x03 = \x06" "0 = 0", k ? "x" : "y");
                fw(t, dr);
                bool any = false;
                for(int i = 0; i < (c_type(z) == C_LIST ? c_n(z) : 1); i++) {
                    cx p = c_type(z) == C_LIST ? c_arg(z, i) : z;
                    if(c_type(p) == C_REL) p = c_arg(p, 1);
                    if(!isfinite(xval(p))) continue;
                    snprintf(t, sizeof t, "%s = \x06" "0, z = \x06" "1", k ? "x" : "y");
                    cx q = sm(cas_subst(r, o, p));
                    fw(t, p, q); fa(any ? "" : plab(""), t, p, q);
                    any = true;
                }
                if(!any) fl("Nowhere");
            }
            cas_error = 0;
        }
        else {
            cx c = cas_expand(cas_subst(cas_subst(cas_subst(r, S_X, c_int(0)), SY, c_int(0)), SZ, c_int(0))), l = f ? r : sm(c_sub(r, c));
            if(cas_error) { cas_error = 0; c = c_int(0); l = r; }
            fw(R0 " = " R1, l, f ? v : c_neg(c));
            fa(plab(""), R0 " = " R1, l, f ? v : c_neg(c));
            conic_t C;
            if(f) l = c_sub(r, v); else l = r;
            if(k == 2 && con_of(l, &C)) { next_part(); con_about(&C, ""); }
            cas_error = 0;
        }
        return !cas_error || fail("Math ERROR", NULL, 1);
    }
    sys_t *o = malloc(sizeof *o);
    if(!o) return fail("Memory ERROR", NULL, -1);
    if(!w) {                                /* stationary points */
        head("Partial derivatives");
        for(int k = 0; k < 2; k++) pd_row(f ? "z" : "g", k, d[k]);
        next_part();
        head("Both are 0 at a stationary point");
        for(int k = 0; k < 2; k++) {
            cx fc = cas_factor(d[k]);
            if(cas_error || !fc) { cas_error = 0; fc = d[k]; }
            fw(R0 " = 0", fc);
        }
        if(!f) fw("and on the surface: " R0 " = 0", g);
        cx e[3] = { d[0], d[1], g };
        bool all = sys_solve(e, nv, nv, o);
        if(o->whole) { free(o); return fail("Math ERROR", "A whole line of stationary points", 1); }
        if(!o->n) { free(o); if(!all) return fail("Math ERROR", "The two equations have no exact\nsolution found", 1); fl("No values do both"); answer_text(plab("No stationary points")); return true; }
        for(int i = 0; i < o->n; i++) {
            cx *p = o->s[i].v;
            if(f) p[2] = sm(cas_subst(cas_subst(f, S_X, p[0]), SY, p[1]));
            fw("x = " R0 ", y = " R1 ": z = " R2, p[0], p[1], p[2]);
        }
        for(int i = 0; i < o->n; i++) { cx *p = o->s[i].v; fa(i ? "     " : plab(""), "(" R0 ", " R1 ", " R2 ")", p[0], p[1], p[2]); }
        if(!all) fl("There may be more, not found exactly");
        next_part();
        head("Which kind each one is");
        cx F2[3];                           /* zxx, zyy, zxy */
        if(f) { F2[0] = sm(cas_diff(d[0], S_X)); F2[1] = sm(cas_diff(d[1], SY)); F2[2] = sm(cas_diff(d[0], SY)); }
        else {                              /* g(x,y,z)=c where gx=gy=0: zxx = -gxx/gz */
            fl("There " FRA(CURLY SQ "z", CURLY "x" SQ) " = -" FRA(CURLY SQ "g", CURLY "x" SQ) "\xb9" FRA(CURLY "g", CURLY "z") ", the others the same way:");
            F2[0] = sm(c_neg(c_div(cas_diff(d[0], S_X), d[2]))); F2[1] = sm(c_neg(c_div(cas_diff(d[1], SY), d[2]))); F2[2] = sm(c_neg(c_div(cas_diff(d[0], SY), d[2])));
        }
        fw("p = " FRA(CURLY SQ "z", CURLY "x" SQ) " = " R0, F2[0]);
        fw("q = " FRA(CURLY SQ "z", CURLY "y" SQ) " = " R0, F2[1]);
        fw("s = " FRA(CURLY SQ "z", CURLY "x" CURLY "y") " = " R0, F2[2]);
        for(int i = 0; i < o->n; i++) {
            cx *p = o->s[i].v, v[3], D;
            for(int k = 0; k < 3; k++) { v[k] = F2[k]; for(int j = 0; j < 3; j++) v[k] = cas_subst(v[k], sys_sym[j], p[j]); v[k] = sm(v[k]); }
            D = sm(cas_expand(c_sub(c_mul(v[0], v[1]), c_mul(v[2], v[2]))));
            if(cas_error) { free(o); return fail("Math ERROR", NULL, 1); }
            fw(f ? "At (" R0 ", " R1 "): pq-s" SQ " = (" R2 ")(" R3 ")-(" R4 ")" SQ " = " R5 : "At (" R0 ", " R1 ", " R6 "): pq-s" SQ " = (" R2 ")(" R3 ")-(" R4 ")" SQ " = " R5, p[0], p[1], v[0], v[1], v[2], D, p[2]);
            double dv = xval(D);
            char const *kind;
            char both[80];
            if(lt >= 0 && fabs(dv) > 1e-9) {        /* a letter: what it is for a > 0 and for a < 0 */
                static char const *const kn[4] = { "minimum", "maximum", "saddle point", "not a point" };
                static double const T[8] = { 0.2, 1.3, 7, 40, -0.2, -1.3, -7, -40 };
                int r[2] = { -1, -1 };
                for(int j = 0; j < 8; j++) {
                    sys_let = T[j];
                    double y = xval(D), h = xval(v[0]), x0 = xval(p[0]) + xval(p[1]) + xval(p[2]);
                    int q = !isfinite(x0) || !isfinite(y) || fabs(y) < 1e-12 ? 3 : y < 0 ? 2 : h > 0 ? 0 : 1;
                    if(r[j / 4] == -1) r[j / 4] = q; else if(r[j / 4] != q) r[j / 4] = 9;
                }
                sys_let = 1.3;
                char l = (char)(lt + 'a');
                if(r[0] == 9 || r[1] == 9 || fletter(g, lt) >= 0) { fl("less than 0: a saddle point; more than 0: a minimum if p > 0, a maximum if p < 0"); snprintf(both, sizeof both, "depends on %c", l); if(r[0] == r[1] && r[0] < 3) snprintf(both, sizeof both, "%s", kn[r[0]]); }
                else if(r[0] == r[1]) { fl(r[0] == 2 ? "less than 0: a saddle point" : r[0] ? "more than 0, and p less than 0: a maximum" : "more than 0, and p more than 0: a minimum"); snprintf(both, sizeof both, "%s", kn[r[0]]); }
                else {
                    for(int j = 0; j < 2; j++) {
                        char tt[110];
                        snprintf(tt, sizeof tt, "%c %c 0: %s", l, j ? '<' : '>', r[j] == 3 ? "not a point" : r[j] == 2 ? "pq-s" SQ " less than 0, a saddle point" : r[j] ? "pq-s" SQ " more than 0, p less than 0: a maximum" : "pq-s" SQ " more than 0, p more than 0: a minimum");
                        fl(tt);
                    }
                    snprintf(both, sizeof both, "%s if %c>0, %s if %c<0", kn[r[0]], l, kn[r[1]], l);
                }
                kind = both;
            }
            else if(fabs(dv) > 1e-9) {
                kind = dv < 0 ? "saddle point" : xval(v[0]) > 0 ? "minimum" : "maximum";
                fl(dv < 0 ? "less than 0: a saddle point" : xval(v[0]) > 0 ? "more than 0, and p more than 0: a minimum" : "more than 0, and p less than 0: a maximum");
            }
            else {                          /* the test says nothing: z all round the point */
                bool up = false, down = false;
                char where[2][60] = { "", "" };
                double x[4] = { xval(p[0]), xval(p[1]), xval(p[2]), 0 }, z0 = x[2];
                for(int k = 0; f && k < 72; k++) {
                    double h = 0.01, y[4] = { x[0] + h * cos(k * M_PI / 36), x[1] + h * sin(k * M_PI / 36), 0, 0 }, z = num_at(f, y) - z0;
                    int u = z > 1e-13 ? 0 : z < -1e-13 ? 1 : 2;
                    if(u < 2 && !where[u][0]) snprintf(where[u], sizeof where[u], "(%s, %s)", dtx(round(y[0] * 1e4) / 1e4), dtx(round(y[1] * 1e4) / 1e4));
                    up |= u == 0; down |= u == 1;
                }
                fl("0: this test doesn't say. Near it:");
                char t[110];
                if(up) { snprintf(t, sizeof t, "z is higher at %s", where[0]); fl(t); }
                if(down) { snprintf(t, sizeof t, "z is lower at %s", where[1]); fl(t); }
                kind = up && down ? "saddle point" : up ? "minimum" : down ? "maximum" : "not decided";
                if(up != down) fl(up ? "and nowhere lower: a minimum" : "and nowhere higher: a maximum");
                else if(up) fl("higher and lower: a saddle point");
            }
            char t[120];
            snprintf(t, sizeof t, f ? "(" R0 ", " R1 "): %s" : "(" R0 ", " R1 ", " R2 "): %s", kind);
            fa(i ? "" : plab(""), t, p[0], p[1], p[2]);
        }
        free(o);
        return !cas_error || fail("Math ERROR", NULL, 1);
    }
    cx v[3];
    if(w == 3) {                            /* where the normal is along a given vector */
        free(o);
        o = NULL;
        if(nums_read(a[3], 3, v, 3) != 3) return fail("Syntax ERROR", "Normal: (1,2,-1), or the\nplane's numbers", 3);
        head("Partial derivatives");
        for(int k = 0; k < 3; k++) pd_row("g", k, d[k]);
        if(f) fw("(g = " R0 ")", G);
        next_part();
        head("grad g is along the normal there");
        cx e[4];
        for(int k = 0; k < 3; k++) { e[k] = c_sub(d[k], c_mul(c_sym(11), v[k])); }
        fw("(" R0 ", " R1 ", " R2 ") = " LAM "(" R3 ", " R4 ", " R5 ")", d[0], d[1], d[2], v[0], v[1], v[2]);
        for(int k = 0; k < 3; k++) if(c_free_of(d[k], sys_sym[(k + 1) % 3]) && c_free_of(d[k], sys_sym[(k + 2) % 3]) && !c_free_of(d[k], sys_sym[k])) {
            cx s = lin1(e[k], sys_sym[k]);
            if(s) { char t[40]; snprintf(t, sizeof t, "%s = %s", xyz_nm[k], c_type(s) == C_NUM ? R0 : R1 LAM); if(c_type(s) == C_NUM) fw(t, s); else { cx q = sm(c_div(s, c_sym(11))); if(q && c_free_of(q, 11)) { if(c_is(q, 1)) snprintf(t, sizeof t, "%s = " LAM, xyz_nm[k]); else snprintf(t, sizeof t, "%s = \x06" "0" LAM, xyz_nm[k]); fw(t, q); } cas_error = 0; } }
        }
        e[3] = G;
        fl("Put these in the surface's equation:");
        o = malloc(sizeof *o);
        if(!o) return fail("Memory ERROR", NULL, -1);
        bool all = sys_solve(e, 4, 4, o);
        if(o->whole || (!o->n && !all)) { free(o); return fail("Math ERROR", "No exact solution found", 1); }
        if(!o->n) { free(o); fl("No values fit"); answer_text(plab("No such point")); return true; }
        for(int i = 0; i < o->n; i++) { cx *p = o->s[i].v; fw(LAM " = " R0 ": (" R1 ", " R2 ", " R3 ")", p[3], p[0], p[1], p[2]); }
        for(int i = 0; i < o->n; i++) { cx *p = o->s[i].v; fa(i ? "     " : plab(""), "(" R0 ", " R1 ", " R2 ")", p[0], p[1], p[2]); }
        next_part();
        head("Tangent planes there");
        for(int i = 0; i < o->n; i++) {
            cx *p = o->s[i].v, k = c_int(0);
            for(int j = 0; j < 3; j++) k = c_add(k, c_mul(v[j], p[j]));
            k = sm(cas_expand(k));
            cx l = c_add(c_add(c_mul(v[0], c_sym(S_X)), c_mul(v[1], c_sym(SY))), c_mul(v[2], c_sym(SZ)));
            fw(R0 " = " R1, l, k); fa(i ? "" : plab(""), R0 " = " R1, l, k);
        }
        free(o);
        return !cas_error || fail("Math ERROR", NULL, 1);
    }
    free(o);
    cx p[3], n[3];                          /* the tangent plane and the normal at a point */
    int np = nums_read(a[2], 2, p, 3);
    if(np != 3 && !(np == 2 && f)) return fail("Syntax ERROR", "Point: (1,2) or (1,2,3)", 2);
    if(f) {
        cx z = sm(cas_subst(cas_subst(f, S_X, p[0]), SY, p[1]));
        if(np == 2) { p[2] = z; fw("z = " R0 " there", z); }
    }
    cx at = G;
    for(int k = 0; k < 3; k++) at = cas_subst(at, sys_sym[k], p[k]);
    if(cas_error || !(fabs(xval(at)) < 1e-9)) return fail("Math ERROR", "That point is not on the surface", 2);
    head("Partial derivatives");
    if(f) fw("g = " R0 " (0 on the surface)", G);
    for(int k = 0; k < 3; k++) pd_row("g", k, d[k]);
    next_part();
    head("The normal at the point");
    for(int k = 0; k < 3; k++) { n[k] = d[k]; for(int j = 0; j < 3; j++) n[k] = cas_subst(n[k], sys_sym[j], p[j]); n[k] = sm(n[k]); }
    fw("At (" R0 ", " R1 ", " R2 "): grad g = (" R3 ", " R4 ", " R5 ")", p[0], p[1], p[2], n[0], n[1], n[2]);
    if(c_is(n[0], 0) && c_is(n[1], 0) && c_is(n[2], 0)) return fail("Math ERROR", "grad g is 0 there: no normal", 2);
    fa(plab("grad g="), "(" R0 ", " R1 ", " R2 ")", n[0], n[1], n[2]);
    v3_t nn = { { n[0], n[1], n[2] } };     /* the same direction, tidy */
    cx n0[3] = { n[0], n[1], n[2] };
    v_tidy(&nn);
    if(cas_error) { cas_error = 0; for(int k = 0; k < 3; k++) nn.v[k] = n0[k]; }
    fw("Normal line: r = (" R0 ", " R1 ", " R2 ")+" LAM "(" R3 ", " R4 ", " R5 ")", p[0], p[1], p[2], nn.v[0], nn.v[1], nn.v[2]);
    fa("Normal line r=", "(" R0 ", " R1 ", " R2 ")+" LAM "(" R3 ", " R4 ", " R5 ")", p[0], p[1], p[2], nn.v[0], nn.v[1], nn.v[2]);
    next_part();
    head("The tangent plane");
    cx k = c_int(0), l = c_int(0);
    for(int j = 0; j < 3; j++) { k = c_add(k, c_mul(nn.v[j], p[j])); l = c_add(l, c_mul(nn.v[j], c_sym(sys_sym[j]))); }
    k = sm(cas_expand(k));
    fw("r.n = a.n: " R0 " = " R1, l, k);
    fa(plab(""), R0 " = " R1, l, k);
    fa("", "r.(" R0 ", " R1 ", " R2 ") = " R3, nn.v[0], nn.v[1], nn.v[2], k);
    if(a[5][0]) {
        cx h[3];
        if(!f || nums_read(a[5], 5, h, 2) != 2) return fail("Syntax ERROR", "The changes in x and y:\n(0.01,-0.02), with z=f(x,y)", 5);
        next_part();
        head("A small change");
        cx t = sm(cas_expand(c_add(c_mul(n[0], h[0]), c_mul(n[1], h[1]))));
        fl(DLTA "z " "\xe6\xb1" " " FRA(CURLY "z", CURLY "x") DLTA "x + " FRA(CURLY "z", CURLY "y") DLTA "y");
        fw("= (" R0 ")(" R1 ")+(" R2 ")(" R3 ") = " R4, n[0], h[0], n[1], h[1], t);
        S->value(plab("Change in z" "\xe6\xb1"), t);
        S->value(plab("New z" "\xe6\xb1"), sm(c_add(p[2], t)));
    }
    return !cas_error || fail("Math ERROR", NULL, 1);
}
static bool t_fsurf(A, uint8_t const *ch) { sys_let = NAN; bool ok = fsurf_do(a, ch); sys_let = NAN; return ok; }

//--- Groups --------------------------------------------------------------------------------

#define GRN 24                              /* the most elements */
typedef struct {
    int n, e;                               /* how many; the identity (-1) */
    char nm[GRN][14];
    uint8_t t[GRN][GRN], ord[GRN], inv[GRN];
    cx v[GRN];
    uint32_t sub[64];                       /* its subgroups, a bit an element */
    int ns;
} grp_t;
static char const *const digs_sup[10] = { "\xe5\xc0", "\xe5\xc1", "\xe5\xc2", "\xe5\xc3", "\xe5\xc4", "\xe5\xc5", "\xe5\xc6", "\xe5\xc7", "\xe5\xc8", "\xe5\xc9" };
static char const *sup_n(int k) { static char b[4][14]; static int j; j = (j + 1) & 3; char d[8]; snprintf(d, sizeof d, "%d", k); b[j][0] = 0; for(char *p = d; *p; p++) strcat(b[j], digs_sup[*p - '0']); return b[j]; }
/* the table as a row of the Working, its header the elements */
static void grp_table(grp_t const *g)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    cursor_t c = { e, 0 };
    int m = g->n + 1;
    m2_insert_grid(&c, m, m);
    for(int i = 0; e->n && i < m * m; i++) {
        expr_t *cell = m2_grid_cell(&e->it[0], i);
        if(!cell) break;
        int r = i / m - 1, k = i % m - 1;
        cursor_t q = { cell, 0 };
        m2_insert_string(&q, r < 0 && k < 0 ? "*" : r < 0 ? g->nm[k] : k < 0 ? g->nm[r] : g->nm[g->t[r][k]]);
    }
    xsi_row(e, false);
}
/* names split at commas: how many (each up to 13 characters, letters shown small) */
static int grp_names(char const *s, char nm[][14], int max)
{
    int n = 0, k = 0;
    char const *end = s + strlen(s);
    if(*s == '{' || (*s == '(' && end[-1] == ')')) { s++; end--; }
    if(s >= end) return 0;
    for(; s <= end; s++) {
        if(s == end || *s == ',') { if(!k || n >= max) return -1; nm[n++][k] = 0; k = 0; }
        else if(k < 13 && n < max) nm[n][k++] = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s;
    }
    return n;
}
static uint32_t grp_close(grp_t const *g, uint32_t s)
{
    for(bool more = true; more; ) {
        more = false;
        for(int i = 0; i < g->n; i++) if(s >> i & 1) for(int j = 0; j < g->n; j++) if(s >> j & 1 && !(s >> g->t[i][j] & 1)) { s |= 1u << g->t[i][j]; more = true; }
    }
    return s;
}
static int bits(uint32_t s) { int n = 0; for(; s; s &= s - 1) n++; return n; }
static void grp_set(grp_t const *g, uint32_t s, char *o, int size)
{
    int k = snprintf(o, size, "{");
    for(int i = 0; i < g->n; i++) if(s >> i & 1 && k < size - 16) k += snprintf(o + k, size - k, "%s%s", k > 1 ? ", " : "", g->nm[i]);
    snprintf(o + k, size - k, "}");
}
static int igcd(int a, int b) { while(b) { int t = a % b; a = b; b = t; } return a < 0 ? -a : a; }

/* 0 the kind, 1 n, 2 the elements, 3 the rule a*b, 4.. the table's rows */
static bool grp_read(A, uint8_t const *ch, grp_t *g, int *mod)
{
    int k = ch[0] < 6 ? ch[0] : 0;
    double nv = 0;
    *mod = 0;
    if(k == 5) {                            /* (x, y): x mod the first, y mod the second (and a third) */
        cx c[3];
        int d[3] = { 1, 1, 1 }, q = nums_read(a[1], 1, c, 3);
        for(int i = 0; i < q; i++) { int64_t z; if(!c_integer(c[i], &z) || z < 2 || z > 12) q = 0; else d[i] = (int)z; }
        if(q < 2) return fail("Syntax ERROR", "n: the number for each place,\ne.g. 3,4", 1);
        if(d[0] * d[1] * d[2] > GRN) return fail("Range ERROR", "At most 24 elements", 1);
        g->n = d[0] * d[1] * d[2];
        #define PT(i, j) ((j) == 0 ? (i) / d[1] / d[2] : (j) == 1 ? (i) / d[2] % d[1] : (i) % d[2])
        for(int i = 0; i < g->n; i++) {
            if(q == 3) snprintf(g->nm[i], sizeof g->nm[i], "(%d,%d,%d)", PT(i, 0), PT(i, 1), PT(i, 2)); else snprintf(g->nm[i], sizeof g->nm[i], "(%d,%d)", PT(i, 0), PT(i, 1));
            for(int j = 0; j < g->n; j++) { int r = 0; for(int p = 0; p < 3; p++) r = r * d[p] + (PT(i, p) + PT(j, p)) % d[p]; g->t[i][j] = (uint8_t)r; }
        }
        #undef PT
        return true;
    }
    if(a[1][0] && k != 3) { if(!value_of(a[1], &nv, 1, "A whole number")) return false; if(nv != floor(nv) || nv < 2 || nv > 999) return fail("Range ERROR", "A whole number, 2 to 999", 1); }
    if((k < 2 || k == 4) && !a[1][0]) return fail("Missing Value", k == 4 ? "How many sides" : "mod n: the number after mod", 1);
    int m = (int)nv;
    if(k < 3) *mod = m;
    if(k == 4) {                            /* e, r, r^2 .., s, rs, r^2 s .. (s first, then the turn) */
        if(2 * m > GRN) return fail("Range ERROR", "At most 12 sides", 1);
        g->n = 2 * m;
        for(int i = 0; i < 2 * m; i++) {
            int r = i % m;
            snprintf(g->nm[i], sizeof g->nm[i], "%s%s%s", r ? "r" : i ? "" : "e", r > 1 ? sup_n(r) : "", i >= m ? "s" : "");
            for(int j = 0; j < 2 * m; j++) { int q = j % m; g->t[i][j] = (uint8_t)(((i < m ? r + q : r - q + m) % m) + ((i >= m) != (j >= m) ? m : 0)); }
        }
        return true;
    }
    if(k == 3) {                            /* a table typed in: its first row names the elements when they are not given */
        char (*row)[14] = malloc(GRN * 14);
        if(!row) return fail("Memory ERROR", NULL, -1);
        int nr = 0;
        while(nr < 8 && a[4 + nr][0]) nr++;
        g->n = grp_names(a[2][0] ? a[2] : a[4], g->nm, GRN);
        bool ok = g->n >= 1;
        if(!ok) fail("Syntax ERROR", "Elements: E,A,B,C", a[2][0] ? 2 : 4);
        else if(nr != g->n) ok = fail("Dimension ERROR", "As many rows as elements, up to 8", 4);
        for(int i = 0; ok && i < nr; i++) {
            if(grp_names(a[4 + i], row, GRN) != g->n) { ok = fail("Dimension ERROR", "Each row: an entry for each\nelement, commas between", 4 + i); break; }
            for(int j = 0; j < g->n; j++) {
                int q = 0;
                while(q < g->n && strcmp(row[j], g->nm[q])) q++;
                g->t[i][j] = (uint8_t)(q < g->n ? q : 255);
                if(q == g->n) { ok = fail("Math ERROR", "An entry that is no element:\nnot closed, so not a group", 4 + i); break; }
            }
        }
        free(row);
        return ok;
    }
    cx rule = 0;
    bool ok = true;
    if(k == 2) { rule = fparse(a[3], 3, &ok, true); if(!ok) return false; if(!a[2][0]) return fail("Missing Value", "The elements: 0,1,2,3", 2); }
    if(!a[2][0]) {
        for(int i = 0; i < m; i++) if(!k ? igcd(i, m) == 1 : true) { if(g->n >= GRN) return fail("Range ERROR", "At most 24 elements", 1); g->v[g->n++] = c_int(i); }
    }
    else {
        static char const *const eg = "Elements: 1,3,7,9";
        char const *s = a[2];
        char b[200];
        int L = (int)strlen(s);
        if(L > 1 && (s[0] == '{' || (s[0] == '(' && s[L - 1] == ')'))) { snprintf(b, sizeof b, "%s", s + 1); b[strlen(b) - 1] = 0; s = b; }
        while(*s) {
            cx e = cas_parse_arg(&s);
            if(!e || cas_error || (*s && *s != ',')) return fail("Syntax ERROR", eg, 2);
            if(g->n >= GRN) return fail("Range ERROR", "At most 24 elements", 2);
            g->v[g->n++] = sm(cas_subst(e, 8, Ii()));
            if(*s) s++;
        }
    }
    for(int i = 0; i < g->n; i++) {
        char t[60];
        cas_text(g->v[i], t, sizeof t);
        int64_t z;
        if(c_integer(g->v[i], &z)) snprintf(g->nm[i], sizeof g->nm[i], "%d", (int)z);
        else {
            cz_t w;
            bool z2 = cz_of(g->v[i], &w) && c_rational(w.r, &z, &(int64_t){ 0 }) && c_rational(w.i, &z, &(int64_t){ 0 });
            cas_error = 0;
            if(z2) {
                double re = fval(w.r), im = fval(w.i);
                char s[8] = "";
                if(re) snprintf(s, sizeof s, "%g", re);
                char u[5] = "";
                if(fabs(im) != 1) snprintf(u, sizeof u, "%g", fabs(im));
                g->nm[i][0] = 0;
                strcat(g->nm[i], s); strcat(g->nm[i], im < 0 ? "-" : re ? "+" : ""); strcat(g->nm[i], u); strcat(g->nm[i], "i");
            }
            else { int q = 0; for(char *p = t; *p && q < 13; p++) if(*p != '*') g->nm[i][q++] = *p == 'I' ? 'i' : *p; g->nm[i][q] = 0; }
        }
        if(m && !c_integer(g->v[i], &z)) return fail("Range ERROR", "Whole numbers", 2);
    }
    for(int i = 0; i < g->n; i++) for(int j = 0; j < g->n; j++) {
        cx r;
        if(k < 2) r = k ? c_add(g->v[i], g->v[j]) : c_mul(g->v[i], g->v[j]);
        else {
            r = cas_subst(cas_subst(rule, 0, c_sym(S_K1)), 1, c_sym(S_K2));
            r = sm(cas_expand(cas_subst(cas_subst(r, S_K1, g->v[i]), S_K2, g->v[j])));
        }
        int64_t z;
        if(cas_error) return fail("Math ERROR", "The rule has no value for some\nof them", 3);
        if(m) { if(!c_integer(r, &z)) return fail("Math ERROR", "The rule must give whole\nnumbers", 3); r = c_int(((z % m) + m) % m); }
        int q = 0;
        while(q < g->n && !(c_cmp(r, g->v[q]) == 0 || (c_type(r) != C_NUM && same(r, g->v[q])))) q++;
        g->t[i][j] = (uint8_t)(q < g->n ? q : 255);
        if(q == g->n) {
            head("Closure");
            char t[90];
            snprintf(t, sizeof t, m ? "%s*%s = " R0 " (mod %d)" : "%s*%s = " R0, g->nm[i], g->nm[j], m);
            fw(t, r);
            fl("which is not in the set: not closed");
            answer_text(plab("Not closed:")); answer_text("not a group");
            g->e = -9;
            return true;
        }
    }
    return true;
}
static char const *grp_known(grp_t const *g, bool abel, int gen)
{
    static char b[64];
    int n = g->n, two = 0, big = 0;
    for(int i = 0; i < n; i++) { two += g->ord[i] == 2; if(g->ord[i] > big) big = g->ord[i]; }
    if(gen >= 0) { snprintf(b, sizeof b, "C%s, cyclic of order %d", sub_n(n), n); return b; }
    if(abel) {
        if(n == 4) return "Klein four-group (C\xe5\xd2" "\xa9" "C\xe5\xd2)";
        if(n == 16 && big == 4) return two == 3 ? "C\xe5\xd4" "\xa9" "C\xe5\xd4" : "C\xe5\xd4" "\xa9" "C\xe5\xd2" "\xa9" "C\xe5\xd2";
        if(n == 18 && big == 6) return "C\xe5\xd6" "\xa9" "C\xe5\xd3";
        if(n == 8) return big == 4 ? "C\xe5\xd4" "\xa9" "C\xe5\xd2" : "C\xe5\xd2" "\xa9" "C\xe5\xd2" "\xa9" "C\xe5\xd2";
        if(n == 9) return "C\xe5\xd3" "\xa9" "C\xe5\xd3";
        if(big * 2 == n && big % 2 == 0) { snprintf(b, sizeof b, "C%s" "\xa9" "C\xe5\xd2", sub_n(big)); return b; }
        return NULL;
    }
    if(n == 8 && two == 1) return "Quaternion group Q\xe5\xd8";
    if(n == 12 && two == 3) return "A\xe5\xd4, rotations of a tetrahedron";
    if(n % 2 == 0 && big * 2 == n && two >= n / 2) { snprintf(b, sizeof b, "D%s, symmetries of a%s", sub_n(n / 2), n == 6 ? "n equilateral triangle" : n == 8 ? " square" : n == 10 ? " regular pentagon" : n == 12 ? " regular hexagon" : " regular polygon"); return b; }
    return NULL;
}
static bool fgrp_do(A, uint8_t const *ch, grp_t *g)
{
    int k = ch[0] < 6 ? ch[0] : 0, m, n;
    char t[240];
    g->e = -1;
    if(!grp_read(a, ch, g, &m)) return false;
    if(g->e == -9) return true;
    n = g->n;
    head("The group table");
    if(k == 4) fl("r: a turn of 360" DEG "\xb9n, s: a reflection. rs: s first, then r");
    if(k == 5) fl("(x,y)*(u,v) = (x+u, y+v), each place with its own mod");
    if(n <= 12) grp_table(g); else fl("(more than 12 elements: not drawn)");
    next_part();
    head("Closure");
    fl("Every entry of the table is in the set: closed");
    next_part();
    head("Associativity");
    int bad[3] = { -1, 0, 0 };
    for(int i = 0; i < n && bad[0] < 0; i++) for(int j = 0; j < n && bad[0] < 0; j++) for(int l = 0; l < n; l++) if(g->t[g->t[i][j]][l] != g->t[i][g->t[j][l]]) { bad[0] = i; bad[1] = j; bad[2] = l; break; }
    if(bad[0] >= 0) {
        char const *x = g->nm[bad[0]], *y = g->nm[bad[1]], *z = g->nm[bad[2]];
        snprintf(t, sizeof t, "(%s*%s)*%s = %s*%s = %s", x, y, z, g->nm[g->t[bad[0]][bad[1]]], z, g->nm[g->t[g->t[bad[0]][bad[1]]][bad[2]]]); fl(t);
        snprintf(t, sizeof t, "%s*(%s*%s) = %s*%s = %s", x, y, z, x, g->nm[g->t[bad[1]][bad[2]]], g->nm[g->t[bad[0]][g->t[bad[1]][bad[2]]]]); fl(t);
        fl("Not the same: not associative, so not a group");
        answer_text(plab("Not associative:")); answer_text("not a group");
        return true;
    }
    if(k == 5) fl("Adding is associative, in each place");
    else if(k < 2) { snprintf(t, sizeof t, "%s of whole numbers mod %d is associative", k ? "Addition" : "Multiplication", m); fl(t); }
    else fl(k == 4 ? "Doing one after another is associative" : "(x*y)*z = x*(y*z) for every three: associative");
    next_part();
    head("Identity");
    for(int i = 0; i < n && g->e < 0; i++) { bool ok = true; for(int j = 0; j < n; j++) ok &= g->t[i][j] == j && g->t[j][i] == j; if(ok) g->e = i; }
    if(g->e < 0) { fl("No row and column are the same as the header: no identity, so not a group"); answer_text(plab("No identity:")); answer_text("not a group"); return true; }
    snprintf(t, sizeof t, "The row and the column of %s are the header: the identity is %s", g->nm[g->e], g->nm[g->e]); fl(t);
    next_part();
    head("Inverses");
    int L = 0;
    t[0] = 0;
    for(int i = 0; i < n; i++) {
        int j = 0;
        while(j < n && !(g->t[i][j] == g->e && g->t[j][i] == g->e)) j++;
        if(j == n) { snprintf(t, sizeof t, "%s has no inverse: no %s in its row", g->nm[i], g->nm[g->e]); fl(t); fl("So it is not a group"); snprintf(t, sizeof t, "%s has no inverse:", g->nm[i]); answer_text(plab(t)); answer_text("not a group"); return true; }
        g->inv[i] = (uint8_t)j;
        if(L < 200) L += snprintf(t + L, sizeof t - L, "%s%s" INV1 "=%s", L ? ", " : "", g->nm[i], g->nm[j]);
    }
    fl(t);
    fl("All four hold: it is a group");
    snprintf(t, sizeof t, "A group of order %d", n); answer_text(plab(t));
    snprintf(t, sizeof t, "Identity %s", g->nm[g->e]); answer_text(t);
    next_part();
    head("Order of each element");
    int gen = -1;
    for(int i = 0; i < n; i++) {
        int p = i, o = 1;
        L = snprintf(t, sizeof t, "%s: ", g->nm[i]);
        while(p != g->e) { p = g->t[p][i]; o++; if(L < 190) {
            char pw[40];
            if(k == 1 || k == 5) snprintf(pw, sizeof pw, "%d" "\xa9" "%s", o, g->nm[i]); else snprintf(pw, sizeof pw, strlen(g->nm[i]) > 1 && (g->nm[i][0] < '0' || g->nm[i][0] > '9') ? "(%s)%s" : "%s%s", g->nm[i], sup_n(o));
            L += snprintf(t + L, sizeof t - L, "%s%s=%s", o > 2 ? ", " : "", pw, g->nm[p]);
        } }
        g->ord[i] = (uint8_t)o;
        if(o == n) { if(gen < 0) gen = i; }
        snprintf(t + L, sizeof t - L, "%sorder %d", o > 1 ? ": " : "", o);
        fl(t);
    }
    for(int o = 1; o <= n; o++) {
        L = 0;
        for(int i = 0; i < n; i++) if(g->ord[i] == o && L < 200) L += L ? snprintf(t + L, sizeof t - L, ", %s", g->nm[i]) : snprintf(t, sizeof t, "Order %d: %s", o, g->nm[i]);
        if(L) answer_text(o == 1 ? plab(t) : t);
    }
    next_part();
    head("Abelian? Cyclic?");
    bool abel = true;
    for(int i = 0; i < n && abel; i++) for(int j = 0; j < i; j++) if(g->t[i][j] != g->t[j][i]) {
        snprintf(t, sizeof t, "%s*%s = %s but %s*%s = %s: not abelian", g->nm[j], g->nm[i], g->nm[g->t[j][i]], g->nm[i], g->nm[j], g->nm[g->t[i][j]]); fl(t);
        abel = false;
        break;
    }
    if(abel && k == 5) fl("Adding gives the same in either order, in each place: abelian");
    else if(abel) fl("The table is symmetrical about its diagonal: x*y = y*x, so it is abelian");
    answer_text(plab(abel ? "Abelian" : "Not abelian"));
    if(gen >= 0) {
        snprintf(t, sizeof t, "%s has order %d, the order of the group, so its powers are every element: cyclic", g->nm[gen], n); fl(t);
        L = snprintf(t, sizeof t, "Generators: ");
        for(int i = 0, c = 0; i < n; i++) if(g->ord[i] == n && L < 200) L += snprintf(t + L, sizeof t - L, "%s%s", c++ ? ", " : "", g->nm[i]);
        fl(t); answer_text("Cyclic"); answer_text(t);
    }
    else { snprintf(t, sizeof t, "No element has order %d: not cyclic", n); fl(t); answer_text("Not cyclic"); }
    char const *nm = grp_known(g, abel, gen);
    if(nm) {
        snprintf(t, sizeof t, "Isomorphic to %s", nm); fl(t); answer_text(t);
        if(gen >= 0) {
            snprintf(t, sizeof t, k == 1 || k == 5 ? "Pair k (adding mod %d) with k\xa9%s:" : "Pair k (adding mod %d) with the power k of %s:", n, g->nm[gen]);
            int p = g->e;
            fl(t);
            for(int i = 0, l2 = 0; i < n; i++) { if(!i) l2 = 0; l2 += snprintf(t + l2, sizeof t - l2, "%s%d" "\xe6\x94" "%s", i ? ", " : "", i, g->nm[p]); p = g->t[p][gen]; if(l2 > 200) break; }
            fl(t);
        }
        else fl("Another group is isomorphic to it if as many elements have each order (small groups): pair elements of the same order");
    }
    next_part();
    head("Subgroups");
    L = 0;
    for(int i = 1; i <= n; i++) if(n % i == 0) L += snprintf(t + L, sizeof t - L, "%s%d", L ? ", " : "", i);
    char q[260];
    snprintf(q, sizeof q, "By Lagrange's theorem the order divides %d: %s", n, t); fl(q);
    /* made by one element, by two, by a found one and another, until there are no more */
    g->sub[g->ns++] = 1u << g->e;
    for(int i = 0; i < g->ns; i++) for(int j = 0; j < n && g->ns < 64; j++) {
        if(g->sub[i] >> j & 1) continue;
        uint32_t s = grp_close(g, g->sub[i] | 1u << j);
        int l = 0;
        while(l < g->ns && g->sub[l] != s) l++;
        if(l == g->ns) g->sub[g->ns++] = s;
    }
    bool first = true;
    for(int o = 1; o <= n; o++) for(int i = 0; i < g->ns; i++) if(bits(g->sub[i]) == o) {
        char s[220];
        grp_set(g, g->sub[i], s, sizeof s);
        snprintf(q, sizeof q, "Order %d: %s", o, o == n ? "the whole group" : s);
        fl(q);
        answer_text(first ? plab(q) : q);
        first = false;
    }
    bool pr = n > 3, comp = false;          /* the orders of the smaller ones: prime ones are cyclic */
    for(int i = 0; i < g->ns; i++) { int o = bits(g->sub[i]); if(o == 1 || o == n) continue; for(int d = 2; d < o; d++) if(o % d == 0) pr = false; comp = true; }
    if(comp) fl("A subgroup of prime order is cyclic (any element but the identity has that order), so it is abelian");
    if(comp && pr) fl("Here every smaller one has order 1 or a prime, so each is cyclic and abelian");
    if(k == 4) {                            /* what r^k s is on the polygon */
        m = n / 2;
        next_part();
        head("Which symmetry each one is");
        fl("Corners A, B, C, ... anticlockwise; s: the reflection in the line through A");
        snprintf(q, sizeof q, "r: a turn of %s" DEG " anticlockwise", dtx(360.0 / m)); fl(q); answer_text(plab(q));
        for(int i = 0; i < m; i++) {
            char const *nm = g->nm[m + i];
            if(m & 1) snprintf(q, sizeof q, "%s: reflection, line through %c", nm, 'A' + i * (m + 1) / 2 % m);
            else if(i & 1) snprintf(q, sizeof q, "%s: reflection, middles of %c%c and %c%c", nm, 'A' + i / 2, 'A' + (i / 2 + 1) % m, 'A' + (i / 2 + m / 2) % m, 'A' + (i / 2 + 1 + m / 2) % m);
            else snprintf(q, sizeof q, "%s: reflection, line through %c and %c", nm, 'A' + i / 2, 'A' + i / 2 + m / 2);
            fl(q); answer_text(q);
        }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}
static bool t_fgrp(A, uint8_t const *ch)
{
    grp_t *g = calloc(1, sizeof *g);
    if(!g) return fail("Memory ERROR", NULL, -1);
    bool ok = fgrp_do(a, ch, g);
    free(g);
    return ok;
}

/* a*b on the real (or complex) numbers: 0 the rule in A and B, 1 a number left out of the set */
static bool t_fbin(A)
{
    bool ok = true;
    cx r = fparse(a[0], 0, &ok, true), x = a[1][0] ? fparse(a[1], 1, &ok, true) : 0;
    if(!ok) return false;
    if(c_free_of(r, 0) || c_free_of(r, 1)) return fail("Syntax ERROR", "In A and B: A+B+AB", 0);
    int t1 = S_K1, t2 = S_K2;
    cx a_ = c_sym(0), b_ = c_sym(1), c_ = c_sym(2), g = cas_subst(cas_subst(r, 0, c_sym(t1)), 1, c_sym(t2));
    #define OP(p, q) cas_subst(cas_subst(g, t1, p), t2, q)
    char const *fails = NULL;
    head("Closure");
    cx fs[8], f = c_int(1);
    int nf = letter_factors(x ? cas_expand(c_sub(r, x)) : r, fs, 8);
    if(nf > 0) f = nf > 1 ? c_raw(C_MUL, fs, nf) : fs[0];
    if(x) {
        cx d = cas_error || !f ? 0 : f, at = cas_expand(sm(cas_subst(r, 0, x)));
        cas_error = 0;
        if(d && c_type(d) != C_ADD) { fw(c_is(x, 0) ? "a*b = " R1 : "a*b-(" R0 ") = " R1, x, d); fw("It is 0 only if a or b is " R0 ", so a*b is never " R0 ": closed", x); }
        else if(at) fw("With a = " R0 ": a*b = " R1 ". Check that a*b can't be " R0, x, at);
    }
    else fw("a*b = " R0 ": a value for every a and b, so closed (if the bottom of a fraction can't be 0)", r);
    cas_error = 0;
    next_part();
    head("Associativity");
    cx l1 = cas_expand(sm(OP(r, c_))), l2 = cas_expand(sm(OP(a_, cas_subst(cas_subst(g, t1, b_), t2, c_))));
    if(cas_error) return fail("Math ERROR", NULL, 0);
    fw("(a*b)*c = " R0, l1);
    fw("a*(b*c) = " R0, l2);
    bool as = same(l1, l2);
    if(!as) {
        fails = "Not associative";
        bool said = false;
        for(int i = 1; i < 60 && !said; i++) {
            cx p = c_int(i % 4), q = c_int(i / 4 % 4), s = c_int(i / 16);
            cx u = sm(cas_subst(cas_subst(cas_subst(l1, 0, p), 1, q), 2, s)), v = sm(cas_subst(cas_subst(cas_subst(l2, 0, p), 1, q), 2, s));
            if(cas_error) { cas_error = 0; continue; }
            if(!same(u, v)) { fw("a=" R0 ", b=" R1 ", c=" R2 ": " R3 " and " R4, p, q, s, u, v); said = true; }
        }
    }
    fl(as ? "The same: associative" : "Not the same: not associative");
    answer_text(plab(as ? "Associative" : "Not associative"));
    bool com = same(r, OP(b_, a_));
    fw("b*a = " R0, sm(cas_expand(OP(b_, a_))));
    fl(com ? "The same as a*b: commutative" : "Not the same as a*b: not commutative");
    answer_text(com ? "Commutative" : "Not commutative");
    next_part();
    head("Identity e");
    cx E_ = c_sym(4), e1 = cas_expand(sm(c_sub(cas_subst(r, 1, E_), a_))), e = 0;
    fw("a*e = a: " R0 " = a", cas_subst(r, 1, E_));
    e = lin1(e1, 4);
    if(e && !c_free_of(e, 0)) { fw("so e = " R0 ", not the same for every a", e); e = 0; }
    if(e && !same(sm(OP(e, a_)), a_)) { fw("but e*a = " R0 " is not a", sm(cas_expand(OP(e, a_)))); e = 0; }
    if(!e) { cas_error = 0; fl("No one number does it for every a: no identity"); answer_text(plab("No identity")); answer_text("Not a group"); return true; }
    fw("so e = " R0, e);
    S->value(plab("Identity e="), e);
    next_part();
    head("Inverse of a");
    cx eq = cas_expand(sm(c_sub(r, e))), iv = lin1(eq, 1);
    fw("a*b = e: " R0 " = " R1, r, e);
    if(!iv) { cas_error = 0; return fail("Math ERROR", "No formula for the inverse found", 0); }
    fw("b = " R0, iv);
    fa(plab("a" INV1 "="), R0, iv);
    cx q = cas_expand(cas_diff(eq, 1)), no = c_free_of(q, 0) ? 0 : lin1(q, 0);
    cas_error = 0;
    if(no) {
        fw("There is none if " R0 " = 0: a = " R1, q, no);
        fa("No inverse for ", "a = " R0, no);
        if(x && same(no, x)) fl("which is left out: every element has an inverse");
        else { fails = "Not a group"; fw("so " R0 " must be left out of the set for a group", no); }
    }
    else fl("Every element has one");
    cx self = cas_solve(c_rel(R_EQ, sm(cas_subst(r, 1, a_)), e), 0);
    if(self && !cas_error && c_type(self) == C_LIST) {
        next_part();
        head("Its own inverse: a*a = e");
        fw(R0 " = " R1, sm(cas_expand(cas_subst(r, 1, a_))), e);
        for(int i = 0; i < c_n(self); i++) { cx v = c_arg(self, i); if(c_type(v) == C_REL) v = c_arg(v, 1); fw("a = " R0, v); fa(i ? "" : plab(""), c_cmp(v, e) ? "a = " R0 ": order 2" : "a = " R0 ": the identity", v); }
    }
    cas_error = 0;
    next_part();
    head("Is it a group?");
    if(fails) { fl(strcmp(fails, "Not a group") ? "Not associative: not a group" : "Some elements have no inverse: not a group unless they are left out"); answer_text(plab(strcmp(fails, "Not a group") ? fails : "Not a group as it is")); }
    else { fl("Closed, associative, an identity, an inverse for each: a group"); answer_text(plab(com ? "An abelian group" : "A group")); }
    return true;
}
