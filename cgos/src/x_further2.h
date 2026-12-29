/* V110FMPURE: Further Maths (Core Pure) question types, second part (x_further.h's helpers): polar curves,
   induction, sums of series, Maclaurin, roots of polynomials, linear and linked differential equations,
   integrals, de Moivre, hyperbolic equations. */

//--- Polar curves --------------------------------------------------------------------------

static double pol_at(cx f, double t) { double v[S_COUNT]; for(int i = 0; i < S_COUNT; i++) v[i] = i < 26 ? 1 : NAN; v[S_THETA] = t; return cas_eval(f, v); }
/* the angles in lo..hi where f is 0, exact in pi where they are; n */
static int pol_zeros(cx f, double lo, double hi, double *o, int max)
{
    int n = 0, N = 720;
    double pt = lo, pv = pol_at(f, lo);
    if(fabs(pv) < 1e-9 && n < max) o[n++] = lo;
    for(int i = 1; i <= N; i++) {
        double t = lo + (hi - lo) * i / N, v = pol_at(f, t);
        double z = NAN;
        if(fabs(v) < 1e-9) z = t;
        else if(isfinite(pv) && isfinite(v) && fabs(pv) >= 1e-9 && (pv < 0) != (v < 0)) {
            double x = pt, y = t, fx = pv;
            for(int k = 0; k < 60; k++) { double m = (x + y) / 2, fm = pol_at(f, m); if((fm < 0) == (fx < 0)) { x = m; fx = fm; } else y = m; }
            z = (x + y) / 2;
            if(fabs(pol_at(f, z)) > 1e-6) z = NAN;
        }
        if(isfinite(z) && n < max && (!n || fabs(z - o[n - 1]) > 1e-6)) o[n++] = z;
        pt = t; pv = v;
    }
    return n;
}
static void pol_point(char const *l, cx r, cx f, double t, bool ans)
{
    cx th = fangle(t), v = sm(cas_subst(f, S_THETA, th));
    char vt[200] = "";
    if(v) cas_text(v, vt, sizeof vt);
    if(c_type(th) == C_FLT || strstr(vt, "sin") || strstr(vt, "cos")) {               /* not a fraction of pi: r exact by its value when it is a surd of a */
        double x = pol_at(f, t);
        int64_t p;
        v = 0;
        for(int s = 1; s <= 30 && !v; s++) for(int q = 1; q <= 4 && !v; q++) { double k = fabs(x) * q / sqrt(s); p = llround(k); if(p > 0 && p < 100 && fabs(k - p) < 1e-9) v = c_mul(c_rat(x < 0 ? -p : p, q), c_sqrt(c_int(s))); }
        if(!v) v = fabs(x) < 1e-12 ? c_int(0) : c_flt(x);
        for(int s = 0; s < 26; s++) if(!c_free_of(f, s)) { v = c_mul(v, c_sym(s)); break; }
    }
    (void)r;
    char b[64];
    snprintf(b, sizeof b, "%s" THETA " = " R0 ", r = " R1, l);
    fw(b, th, v);
    if(ans) { fa(plab(l), "r = " R0, v); fa("     ", "at " THETA " = " R0, th); }
}
/* 1/2 of the integral of r2 over lo..hi, with its lines; G: the integral found already. Gives the integral
   (or the area itself when G was given); 0: none */
static cx pol_area(cx r2, cx G, cx lo, cx hi, char const *hd, char const *ans)
{
    cx T = c_sym(S_THETA), half = c_rat(1, 2), F = G;
    head(hd);
    fw("Area = " FRA("1", "2") "\xe6\xbb" "r" SQ "d" THETA ", from " R0 " to " R1, lo, hi);
    if(!F) {
        cx R2e = cas_expand(r2), g = c_int(0), sn = c_fn(F_SIN, T), cs = c_fn(F_COS, T);
        fw("r" SQ " = " R0, R2e);
        int nt = c_type(R2e) == C_ADD ? c_n(R2e) : 1;
        bool did = false;
        for(int i = 0; i < nt; i++) {       /* sin², cos², sin cos as double angles */
            cx t = c_type(R2e) == C_ADD ? c_arg(R2e, i) : R2e, k = c_int(1), sq2 = 0, a1 = 0, a2 = 0;
            int nf = c_type(t) == C_MUL ? c_n(t) : 1, kd = 0;
            bool plain = true;
            for(int j = 0; j < nf; j++) {
                cx q = c_type(t) == C_MUL ? c_arg(t, j) : t, u = c_type(q) == C_POW && c_is(c_arg(q, 1), 2) ? c_arg(q, 0) : q;
                if(c_free_of(q, S_THETA)) k = c_mul(k, q);
                else if(c_type(u) != C_FN || (c_kind(u) != F_SIN && c_kind(u) != F_COS)) plain = false;
                else if(u != q && !sq2 && !a1) { sq2 = q; kd = c_kind(u); a1 = c_arg(u, 0); }
                else if(u == q && !sq2 && c_kind(u) == F_SIN && !a1) a1 = c_arg(u, 0);
                else if(u == q && !sq2 && c_kind(u) == F_COS && !a2) a2 = c_arg(u, 0);
                else plain = false;
            }
            if(!plain || (!sq2 && !(a1 && a2 && !c_cmp(a1, a2)))) { g = c_add(g, t); continue; }
            cx d2 = c_fn(sq2 ? F_COS : F_SIN, c_times(2, a1));
            t = !sq2 ? c_mul(half, d2) : kd == F_SIN ? c_mul(half, c_sub(c_int(1), d2)) : c_mul(half, c_add(c_int(1), d2));
            fw("Identity: " R0 " = " R1, sq2 ? sq2 : c_mul(sn, cs), t);
            did = true;
            g = c_add(g, cas_expand(c_mul(k, t)));
        }
        if(did) fw("r" SQ " = " R0, g);
        F = cas_integrate(g, S_THETA);
        cas_work_reset();
        if(!F || cas_error) { cas_error = 0; F = cas_integrate(R2e, S_THETA); cas_work_reset(); }
        if(!F || cas_error) { cas_error = 0; fl("No exact integral found"); next_part(); return 0; }
        F = cas_expand(F);
    }
    cx f1 = sm(cas_subst(F, S_THETA, hi)), f0 = sm(cas_subst(F, S_THETA, lo)), v = sm_ex(c_mul(half, c_sub(f1, f0)));
    fw("\xe6\xbb" "r" SQ "d" THETA " = " R0, F);
    fw("At " R0 ": " R1, hi, f1);
    fw("At " R0 ": " R1, lo, f0);
    fw("Area = " FRA("1", "2") "(" R0 "-(" R1 ")) = " R2, f1, f0, v);
    val_p(ans, v);
    next_part();
    return cas_error ? 0 : G ? v : F;
}
/* cos = sym 9, sin = sym 10 in k: as sines and cosines of theta; dbl: of 2 theta where it is one */
static cx cs_trig(cx k, bool dbl)
{
    cx C = c_sym(9), P = c_int(0), Q = c_int(0), T = c_sym(S_THETA), s2t = c_fn(F_SIN, c_times(2, T)), ps[9], pc[9];
    int n = cas_poly(k, 10, ps, 8);
    if(n < 0 || cas_error) return 0;
    for(int i = 0; i <= n; i++) { cx t = c_mul(ps[i], c_pow(c_sub(c_int(1), c_mul(C, C)), c_int(i / 2))); if(i & 1) Q = c_add(Q, t); else P = c_add(P, t); }
    P = sm_ex(P); Q = sm_ex(Q);
    if(!P || !Q) return 0;
    bool p0 = c_is(P, 0), q0 = c_is(Q, 0);
    if(q0 && c_free_of(P, 9)) return P;
    if(dbl && p0 && cas_poly(Q, 9, pc, 8) == 1 && c_is(pc[0], 0)) return sm(c_mul(c_div(pc[1], c_int(2)), s2t));
    if(q0) {
        int d = cas_poly(P, 9, pc, 8);
        if(d == 2 && c_is(pc[1], 0) && dbl && c_is(sm_ex(c_add(pc[2], c_times(2, pc[0]))), 0)) return sm(c_mul(c_neg(pc[0]), c_fn(F_COS, c_times(2, T))));
        if(d == 2 && c_is(pc[1], 0) && c_is(sm_ex(c_add(pc[2], pc[0])), 0)) return sm(c_mul(pc[0], c_pow(c_fn(F_SIN, T), c_int(2))));
        if(d == 4 && dbl && c_is(pc[0], 0) && c_is(pc[1], 0) && c_is(pc[3], 0) && c_is(sm_ex(c_add(pc[4], pc[2])), 0)) return sm(c_mul(c_div(pc[2], c_int(4)), c_pow(s2t, c_int(2))));
    }
    cas_error = 0;
    cx co = c_fn(F_COS, T);
    return sm(c_add(cas_subst(P, 9, co), c_mul(c_fn(F_SIN, T), cas_subst(Q, 9, co))));
}
/* a Cartesian equation (x and y): its polar form's lines. Gives r^m (m: 1 or 2), 0: not one this finds */
static cx cart_polar(cx rel, int *m)
{
    cx R = c_sym(17), side[2], k[9], g[2] = { 0, 0 };
    head("x=r cos " THETA ", y=r sin " THETA);
    fl("so x" SQ "+y" SQ " = r" SQ);
    for(int w = 0; w < 2; w++) {
        cx e = cas_expand(cas_subst(cas_subst(c_arg(rel, w), S_X, c_mul(R, c_sym(9))), SY, c_mul(R, c_sym(10))));
        int n = cas_poly(e, 17, k, 8);
        if(n < 0 || cas_error) { cas_error = 0; return 0; }
        side[w] = c_int(0);
        for(int i = 0; i <= n; i++) { cx t = cs_trig(k[i], false); if(!t) return 0; side[w] = c_add(side[w], c_mul(t, c_pow(R, c_int(i)))); }
    }
    fw(R0 " = " R1, sm(side[0]), sm(side[1]));
    int n = cas_poly(cas_expand(cas_subst(cas_subst(c_sub(c_arg(rel, 0), c_arg(rel, 1)), S_X, c_mul(R, c_sym(9))), SY, c_mul(R, c_sym(10)))), 17, k, 8), lo = -1, hi = -1;
    if(n < 0 || cas_error) { cas_error = 0; return 0; }
    for(int i = 0; i <= n; i++) {
        cx t = cs_trig(k[i], false);
        if(!t) return 0;
        if(c_is(t, 0)) continue;
        if(lo < 0) lo = i; else if(hi < 0) hi = i; else return 0;
    }
    if(hi < 0 || hi - lo > 2) return 0;
    *m = hi - lo;
    for(int d = 0; d < 2; d++) g[d] = sm_div(c_neg(cs_trig(k[lo], d)), cs_trig(k[hi], d));
    if(!g[0] || !g[1] || cas_error) { cas_error = 0; return 0; }
    if(lo) fw("Divide by " R0 ":", c_pow(R, c_int(lo)));
    cx L = c_pow(R, c_int(*m));
    fw(R0 " = " R1, L, g[0]);
    if(c_cmp(g[0], g[1])) {
        char t[120] = "";
        cas_text(g[1], t, sizeof t);
        fl(strstr(t, "sin") ? "sin 2" THETA " = 2 sin " THETA " cos " THETA ":" : "cos 2" THETA " = cos" SQ THETA "-sin" SQ THETA ":");
        fw(R0 " = " R1, L, g[1]);
    }
    fa(plab(""), R0 " = " R1, L, g[1]);
    next_part();
    return g[1];
}
static cx pos_roots(cx e);
/* r squared = f: where there is a curve, how far it goes, one loop's area and all of them. false: f is never negative */
static bool pol_square(cx f, double L, double H)
{
    double z[12], lo = 0;
    int n = pol_zeros(f, L, H, z, 12), ns = 0, one = -1;
    for(int k = 0; k <= 720; k++) lo = fmin(lo, pol_at(f, L + (H - L) * k / 720));
    if(lo > -1e-9 || !n) return false;
    head("Where there is a curve: r" SQ GE "0");
    for(int i = 0; i <= n; i++) {
        double p = i ? z[i - 1] : L, q = i < n ? z[i] : H;
        if(q - p < 1e-6 || pol_at(f, (p + q) / 2) <= 0) continue;
        fw(R0 "\x10" THETA "\x10" R1, fangle(p), fangle(q));
        ns++;
        if(one < 0 && i && i < n) one = i;
        if(one < 0 && !i && fabs(pol_at(f, L)) < 1e-9) one = 0;
        if(i == n && n > 1 && fabs(H - L - 2 * M_PI) < 1e-9 && fabs(pol_at(f, L)) > 1e-9) ns--;    /* round to the first one */
    }
    fl("In between r" SQ " < 0: no curve there. Integrating straight through takes those parts away, so it gives the wrong area");
    next_part();
    cx d = sm(cas_diff(f, S_THETA));
    double zd[12], best = 0;
    int nd = d && !cas_error ? pol_zeros(d, L, H - 1e-9, zd, 12) : 0;
    cas_error = 0;
    for(int i = 0; i < nd; i++) best = fmax(best, pol_at(f, zd[i]));
    if(best > 0) {
        head("Furthest from the pole: r greatest");
        fw("r" SQ " is greatest when its derivative is 0:");
        fw(R0 " = 0", d);
        bool said = false;
        for(int i = 0; i < nd; i++) if(fabs(pol_at(f, zd[i]) - best) < 1e-9) {
            cx t = fangle(zd[i]), v = sm(cas_subst(f, S_THETA, t));
            fw(THETA " = " R0 ": r" SQ " = " R1 ", r = " R2, t, v, pos_roots(sm(c_sqrt(v))));
            if(!said) val_p("Greatest r=", pos_roots(sm(c_sqrt(v))));
            said = true;
        }
        next_part();
    }
    if(one < 0) return true;
    cx p = fangle(one ? z[one - 1] : L), q = fangle(z[one]);
    cx F = pol_area(f, 0, p, q, "Area of one loop: from r=0 to r=0", "One loop=");
    if(F && ns > 1 && !cas_error) {
        cx v = sm_ex(c_mul(c_rat(1, 2), c_sub(sm(cas_subst(F, S_THETA, q)), sm(cas_subst(F, S_THETA, p)))));
        char b[40];
        head("All the loops");
        snprintf(b, sizeof b, "%d loops: %d\xa9" R0 " = " R1, ns, ns);
        fw(b, v, sm(c_mul(c_int(ns), v)));
        val_p("All the loops=", sm(c_mul(c_int(ns), v)));
        next_part();
    }
    cas_error = 0;
    return true;
}
/* r = f(theta): a table to sketch from, the inner loop, furthest, highest and lowest points, the area, Cartesian form */
static bool near_eq(cx p, cx q, int s);
static bool t_fpolar(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), lo = a[1][0] ? fparse(a[1], 1, &ok, false) : c_int(0), hi = a[2][0] ? fparse(a[2], 2, &ok, false) : c_times(2, Pi());
    if(!ok) return false;
    cas_mark_t pm = cas_mark();
    bool sq = false;
    if(c_type(f) == C_REL && !c_free_of(f, S_X) && !c_free_of(f, SY)) {     /* the Cartesian equation: its polar form first */
        int m = 0;
        f = cart_polar(f, &m);
        if(!f) return fail("Math ERROR", "No r=... form found for this one", 0);
        sq = m == 2;
        if(c_free_of(f, S_THETA)) { cx r = sm(sq ? c_sqrt(f) : f); fw("r = " R0 ": a circle, centre O", r); fa(plab("r="), R0, r); return true; }
    }
    else if(c_type(f) == C_REL) {           /* r=.. or r²=.. typed whole */
        cx l = c_arg(f, 0);
        if(c_cmp(l, c_sym(S_R)) && c_cmp(l, c_sym(17)) && c_cmp(l, c_pow(c_sym(S_R), c_int(2))) && c_cmp(l, c_pow(c_sym(17), c_int(2)))) return fail("Syntax ERROR", "r=: what r equals, in " THETA, 0);
        sq = c_type(l) == C_POW;
        f = c_arg(f, 1);
    }
    f = cas_subst(cas_subst(f, S_X, c_sym(S_THETA)), 19, c_sym(S_THETA));
    if(!sq) {                               /* r = 3root(sin 2theta): only where the root has a value, so by r^2 */
        cx b = 0;
        for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) { cx t = c_type(f) == C_MUL ? c_arg(f, i) : f; int64_t pw; if(c_type(t) == C_POW && !c_integer(c_arg(t, 1), &pw) && !c_free_of(c_arg(t, 0), S_THETA)) b = c_arg(t, 0); }
        bool neg = false;
        for(int k = 0; b && k < 90; k++) neg = neg || pol_at(b, k * M_PI / 45) < -1e-6;
        if(neg) { f = sm(cas_expand(c_mul(f, f))); sq = true; fw("r" SQ " = " R0, f); }
    }
    double L = fval(lo), H = fval(hi);
    if(!isfinite(L) || !isfinite(H) || H <= L) return fail("Range ERROR", "From, To: e.g. 0 and 2" PIC, 1);
    if(c_free_of(f, S_THETA)) return fail("Syntax ERROR", "r=: what r equals, in " THETA, 0);
    cx T = c_sym(S_THETA), r2 = sq ? f : c_mul(f, f), rr = sq ? c_sqrt(f) : f;
    double z[12];
    bool rose = false;
    if(!sq) {
        head("Points to plot");
        for(int k = 0; k <= 12; k++) pol_point("", 0, rr, L + (H - L) * k / 12, false);
        double up = 0, dn = 0;              /* as far out with r < 0 as with r > 0: loops all alike (a rose) */
        for(int k = 0; k <= 720; k++) { double y = pol_at(f, L + (H - L) * k / 720); if(y > up) up = y; if(y < dn) dn = y; }
        rose = up > 0 && fabs(up + dn) < 1e-3 * up;
        if(L <= 1e-9) pol_point("On " THETA "=0: ", 0, rr, 0, true);
        next_part();
        int n = pol_zeros(f, L, H, z, 12);
        if(n) {
            head("At the pole: r=0");
            fw(R0 " = 0", f);
            for(int k = 0; k < 2; k++) {        /* p+q sin theta, p+q cos theta: sin theta = -p/q */
                cx s = c_fn(k ? F_COS : F_SIN, c_sym(S_THETA)), half = c_mul(c_rat(1, 2), Pi());
                cx p = sm(cas_subst(f, S_THETA, k ? half : c_int(0))), q = sm(c_sub(cas_subst(f, S_THETA, k ? c_int(0) : half), p));
                if(!cas_error && !c_is(q, 0) && c_is(sm_ex(c_sub(f, c_add(p, c_mul(q, s)))), 0)) { fw(R0 " = " R1, s, sm_div(c_neg(p), q)); break; }
                cas_error = 0;
            }
            for(int i = 0; i < n; i++) { fw(THETA " = " R0, fangle(z[i])); fa(plab("r=0 at "), THETA " = " R0, fangle(z[i])); }
            bool neg = false;
            double e = (H - L) * 1e-3;
            for(int i = 0; i <= n; i++) {       /* r < 0: the inner loop */
                double p = i ? z[i - 1] : L, q = i < n ? z[i] : H;
                if(q - p < 2 * e || pol_at(f, (p + q) / 2) >= 0) continue;
                if(!neg) fl(rose ? "r<0 here (a broken line, if asked for):" : "r<0 is the inner loop:");
                neg = true;
                fw(R0 " < " THETA " < " R1, fangle(p), fangle(q));
                answer_p(rose ? "r<0:" : "Inner loop (r<0):");
                fa("     ", R0 " < " THETA " < " R1, fangle(p), fangle(q));
            }
            next_part();
        }
        cx d = sm(cas_diff(f, S_THETA));
        n = d && !cas_error ? pol_zeros(d, L, H - 1e-9, z, 12) : 0;
        if(n) {
            head("Furthest from the pole: dr/d" THETA "=0");
            fw("dr/d" THETA " = " R0 " = 0", d);
            double best = 0;
            for(int i = 0; i < n; i++) { pol_point("", 0, rr, z[i], false); if(fabs(pol_at(f, z[i])) > best) best = fabs(pol_at(f, z[i])); }
            for(int i = 0; i < n; i++) if(fabs(fabs(pol_at(f, z[i])) - best) < 1e-9) pol_point("Furthest: ", 0, rr, z[i], true);
            next_part();
        }
        for(int v = 0; v < 2; v++) {        /* y = r sin, x = r cos */
            cx y = c_mul(f, c_fn(v ? F_COS : F_SIN, T)), dy = cas_diff(y, S_THETA);
            cas_error = 0;
            n = pol_zeros(dy, L, H - 1e-9, z, 12);
            if(!n) continue;
            head(v ? "Furthest left, right: x=r cos " THETA : "Highest, lowest: y=r sin " THETA);
            fw(v ? "x = " R0 : "y = " R0, y);
            fw("Its derivative = 0: " R0 " = 0", sm(dy));
            for(int i = 0; i < n; i++) {
                double t = z[i], yy = pol_at(y, t), h = 0.01, s = pol_at(y, t - h) + pol_at(y, t + h) - 2 * yy;
                if(fabs(s) < 1e-7) continue;
                pol_point(v ? (s > 0 ? "Left: " : "Right: ") : s > 0 ? "Lowest: " : "Highest: ", 0, rr, t, !v);
            }
            next_part();
        }
    }
    if(sq && pol_square(f, L, H)) return !cas_error || fail("Math ERROR", NULL, 0);
    cx G = pol_area(r2, 0, lo, hi, "Area", "Area=");
    if(!sq && G && rose) {                  /* one loop: from r=0 to the next r=0 */
        if(H - L > 6.28 && fabs(pol_at(f, 0.3 + M_PI) + pol_at(f, 0.3)) < 1e-9 && fabs(pol_at(f, 0.7 + M_PI) + pol_at(f, 0.7)) < 1e-9) {
            cx all = sm_ex(c_mul(c_rat(1, 4), c_sub(sm(cas_subst(G, S_THETA, hi)), sm(cas_subst(G, S_THETA, lo)))));
            head("The area inside the curve");
            fl("From 0 to 2" PIC " it is drawn twice, so half:");
            fw("Area = " R0, all);
            val_p("Area inside=", all);
            next_part();
        }
        int n = pol_zeros(f, L, H, z, 12);
        for(int i = 0; i + 1 < n; i++) {
            if(pol_at(f, (z[i] + z[i + 1]) / 2) <= 0 || (n == 2 && z[0] - L < 1e-9 && H - z[1] < 1e-9)) continue;
            cx p = fangle(z[i]), q = fangle(z[i + 1]);
            if(c_type(p) != C_FLT && c_type(q) != C_FLT) pol_area(r2, G, p, q, "Area of one loop: from r=0 to r=0", "One loop=");
            break;
        }
    }
    if(!sq && G && !rose) {                 /* the loop where r < 0, and the region between the two loops */
        int n = pol_zeros(f, L, H, z, 12);
        for(int i = 0; i + 1 < n && H - L > 6.28; i++) {
            if(pol_at(f, (z[i] + z[i + 1]) / 2) >= 0) continue;
            cx p = fangle(z[i]), q = fangle(z[i + 1]);
            if(c_type(p) == C_FLT || c_type(q) == C_FLT) break;
            fl("(that counts the inner loop twice)");
            answer_text("(that counts the inner loop twice)");
            cx in = pol_area(r2, G, p, q, "Area of the inner loop", "Inner="), all = sm_ex(c_mul(c_rat(1, 2), c_sub(sm(cas_subst(G, S_THETA, hi)), sm(cas_subst(G, S_THETA, lo)))));
            if(!in || cas_error) break;
            head("Between the two loops");
            fl("The first area is outer + inner,");
            fl("so take the inner loop away twice:");
            cx v = sm_ex(c_sub(all, c_times(2, in)));
            fw(R0 "-2\xa9(" R1 ") = " R2, all, in, v);
            val_p("Between the loops=", v);
            next_part();
            break;
        }
    }
    cas_error = 0;
    {                                       /* the solution so far may have filled the arena */
        cx kv[2] = { f, T };
        cas_keep(pm, kv, 2);
        f = kv[0]; T = kv[1];
    }
    if(!sq) {                               /* V200AQAFM: k/(p+a cos+b sin): a conic, focus O, or a line */
        cx g = cas_together(c_div(c_int(1), f)), h0 = c_int(0), h1 = c_mul(c_rat(1, 2), Pi());
        cx g0 = sm(cas_subst(g, S_THETA, h0)), g1 = sm(cas_subst(g, S_THETA, h1)), g2 = sm(cas_subst(g, S_THETA, Pi()));
        cx p = sm(c_mul(c_rat(1, 2), c_add(g0, g2))), ca = sm(c_sub(g0, p)), cb = sm(c_sub(g1, p)), X = c_sym(S_X), Y = c_sym(SY);
        if(!cas_error && !c_free_of(g, S_THETA) && isfinite(fval(g0)) && near_eq(g, c_add(p, c_add(c_mul(ca, c_fn(F_COS, T)), c_mul(cb, c_fn(F_SIN, T)))), S_THETA)) {
            /* the bottom's own whole numbers: k = 1 over their common bottom */
            int64_t m = 1, u, w;
            cx const cc[3] = { p, ca, cb };
            for(int i = 0; i < 3; i++) if(c_rational(cc[i], &u, &w)) m = m / gcd64(m, w) * w;
            cx M = c_int(m), l = sm(c_add(c_mul(c_mul(M, ca), X), c_mul(c_mul(M, cb), Y)));
            p = sm(c_mul(M, p));
            head("Cartesian equation");
            cx pr = c_is(p, 1) ? c_sym(17) : c_mul(p, c_sym(17));
            fw(c_is(p, 0) ? "Multiply up: " R1 " = " R2 : "Multiply up: " R0 " = " R2, c_add(pr, sm(c_add(c_mul(c_mul(M, ca), c_mul(c_sym(17), c_fn(F_COS, T))), c_mul(c_mul(M, cb), c_mul(c_sym(17), c_fn(F_SIN, T)))))), sm(c_add(c_mul(c_mul(M, ca), c_mul(c_sym(17), c_fn(F_COS, T))), c_mul(c_mul(M, cb), c_mul(c_sym(17), c_fn(F_SIN, T))))), M);
            fl("r cos " THETA " = x, r sin " THETA " = y, r" SQ " = x" SQ "+y" SQ);
            if(c_is(p, 0)) { fw(R0 " = " R1 ", a straight line", l, M); fa(plab(""), R0 " = " R1, l, M); }
            else {
                cx rs = sm(c_sub(M, l)), e = whole_poly(cas_expand(c_sub(c_mul(c_mul(p, p), c_add(c_mul(X, X), c_mul(Y, Y))), c_mul(rs, rs))), S_X);
                fw(R0 " = " R1 ", then square:", pr, rs);
                fw(c_is(p, 1) ? "x" SQ "+y" SQ " = (" R1 ")" SQ : R0 "(x" SQ "+y" SQ ") = (" R1 ")" SQ, sm(c_mul(p, p)), rs);
                fw(R0 " = 0", e);
                fa(plab(""), R0 " = 0", e);
                double P2 = fval(c_mul(p, p)), q2 = fval(c_add(c_mul(c_mul(M, ca), c_mul(M, ca)), c_mul(c_mul(M, cb), c_mul(M, cb))));
                answer_text(plab(fabs(P2 - q2) < 1e-9 ? "A parabola" : P2 > q2 ? "An ellipse" : "A hyperbola"));
            }
            next_part();
        }
        cas_error = 0;
    }
    /* a cos + b sin: a circle */
    cx ca = sm(cas_subst(f, S_THETA, c_int(0))), cb = sm(cas_subst(f, S_THETA, c_mul(c_rat(1, 2), Pi())));
    if(!sq && !cas_error && c_is(sm_ex(c_sub(f, c_add(c_mul(ca, c_fn(F_COS, T)), c_mul(cb, c_fn(F_SIN, T))))), 0)) {
        cx X = c_sym(S_X), Y = c_sym(SY), h = sm_div(ca, c_int(2)), k = sm_div(cb, c_int(2)), rs = sm_ex(c_add(c_mul(h, h), c_mul(k, k))), rad = sm(c_sqrt(rs));
        head("Cartesian equation");
        fl("Times r: r" SQ "=x" SQ "+y" SQ ", r cos " THETA "=x, r sin " THETA "=y");
        cx rhs = c_add(c_mul(ca, X), c_mul(cb, Y));
        fw("x" SQ "+y" SQ " = " R0, rhs);
        fw("(" R0 ")" SQ "+(" R1 ")" SQ " = " R2, c_sub(X, h), c_sub(Y, k), rs);
        fa(plab(""), "x" SQ "+y" SQ " = " R0, rhs);
        int s = fletter(rad, -1);
        if(s >= 0) rad = sm(cas_subst(cas_subst(rad, s, c_int(1)), s, c_int(1))), rad = c_mul(rad, c_sym(s));
        fw("A circle, radius " R0, rad);
        fa(plab("A circle, radius "), R0, rad);
        fa(plab("centre "), "(" R0 ", " R1 ")", h, k);
    }
    cas_error = 0;
    return true;
}

//--- Proof by induction --------------------------------------------------------------------

static void induct_end(void)
{
    fl("So if it is true for n=k, it is true for n=k+1");
    fl("It is true for n=1, so it is true for all n" GE "1");
    answer_p("Proved (below)");
}
#define IK c_sym(10)
/* f(n) divisible by d: b^(pn+q) terms and a polynomial */
static bool t_finddiv(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), dv = fparse(a[1], 1, &ok, false);
    int64_t d, p, q;
    if(!ok) return false;
    if(!c_integer(dv, &d) || d < 2) return fail("Math ERROR", "Divisible by: a whole number", 1);
    int s = !c_free_of(f, 13) ? 13 : !c_free_of(f, S_X) ? S_X : fletter(f, -1);
    if(s < 0) return fail("Syntax ERROR", "Expression: in n (ALPHA 8)", 0);
    f = cas_subst(f, s, c_sym(13));
    s = 13;
    for(int n = 1; n <= 8; n++) {
        cx v = sm(cas_subst(f, s, c_int(n)));
        if(!v || !c_rational(v, &p, &q) || q != 1) return fail("Math ERROR", "Not a whole number for each n", 0);
        if(p % d) { static char w[64]; snprintf(w, sizeof w, "Not true: n=%d gives %lld", n, (long long)p); return fail("Math ERROR", w, 0); }
    }
    cx v1 = sm(cas_subst(f, s, c_int(1)));
    c_integer(v1, &p);
    head("n=1");
    fw("f(1) = " R0 " = " R1 "\xa9" R2 ": true for n=1", v1, dv, c_int(p / d));
    part_head("Assume it is true for n=k");
    cx fk = cas_subst(f, s, IK), M = c_sym(12);
    fw(R0 " = " R1 "m, m a whole number", fk, dv);
    part_head("Then for n=k+1");
    /* the terms: c b^k with multiplier m, and the rest a polynomial */
    int nt = c_type(f) == C_ADD ? c_n(f) : 1, ne = 0;
    cx tm[8], poly = c_int(0);
    int64_t mu[8];
    for(int i = 0; i < nt; i++) {
        cx t = c_type(f) == C_ADD ? c_arg(f, i) : f, r = sm_ex(c_div(cas_subst(t, s, c_add(c_sym(s), c_int(1))), t));
        int64_t m;
        if(c_free_of(t, s)) poly = c_add(poly, t);
        else if(r && !cas_error && c_integer(r, &m) && ne < 8) { tm[ne] = cas_subst(t, s, IK); mu[ne++] = m; }
        else { cas_error = 0; poly = c_add(poly, t); }
    }
    cx co[8];
    poly = cas_expand(poly);
    if(cas_poly(poly, s, co, 7) < 0 || cas_error) return fail("Math ERROR", "Powers such as 8^n and n" SQ " only", 0);
    cx pk = cas_subst(poly, s, IK), pk1 = cas_expand(cas_subst(poly, s, c_add(IK, c_int(1))));
    cx f1 = c_int(0);
    for(int i = 0; i < ne; i++) f1 = c_add(f1, c_raw(C_MUL, (cx[]){ c_int(mu[i]), tm[i] }, 2));
    int64_t b0 = ne ? mu[0] : 1;
    for(int i = 1; i < ne; i++) if(mu[i] < b0) b0 = mu[i];
    int at = 0;
    while(at < ne && mu[at] != b0) at++;
    /* f(k+1) = b f(k) + what is left: each part a multiple of d */
    char t[160];
    int n = 0;
    cx ref[10];
    n = snprintf(t, sizeof t, "f(k+1) = ");
    int nr = 0;
    for(int g = 0; g < 2; g++) for(int i = 0; i < ne && nr < 8; i++) {      /* those added first */
        bool neg = pol_at(cas_subst(tm[i], 10, c_int(1)), 0) < 0;
        if(neg != (g == 1)) continue;
        ref[nr] = c_int(mu[i]); ref[nr + 1] = neg ? sm(c_neg(tm[i])) : tm[i];
        n += snprintf(t + n, sizeof t - n, "%s\x06%d\xa9\x06%d", neg ? "-" : nr ? "+" : "", nr, nr + 1);
        nr += 2;
    }
    if(!c_is(pk1, 0)) { ref[nr] = pk1; n += snprintf(t + n, sizeof t - n, "%s\x06%d", ne ? "+" : "", nr); nr++; }
    cas_work_reset(); cas_work_text("", t, ref, nr); take();
    cx rest = c_int(0), restd = c_int(0);
    n = snprintf(t, sizeof t, b0 == 1 ? "= (\x06" "1)" : "= \x06" "0(\x06" "1)");
    ref[0] = c_int(b0); ref[1] = fk; nr = 2;
    for(int i = 0; i < ne && nr < 8; i++) {
        if(mu[i] == b0) continue;
        ref[nr] = c_int(mu[i] - b0); ref[nr + 1] = tm[i];
        bool neg = pol_at(cas_subst(tm[i], 10, c_int(1)), 0) < 0;
        if(neg) ref[nr + 1] = sm(c_neg(tm[i]));
        n += snprintf(t + n, sizeof t - n, "%s\x06%d\xa9\x06%d", neg ? "-" : "+", nr, nr + 1);
        nr += 2;
        rest = c_add(rest, c_mul(c_int(mu[i] - b0), tm[i]));
        restd = c_add(restd, c_mul(c_rat(mu[i] - b0, d), tm[i]));
    }
    cx pr = cas_expand(c_sub(pk1, c_mul(c_int(b0), pk)));
    if(!c_is(pr, 0)) { ref[nr] = pr; n += snprintf(t + n, sizeof t - n, "+(\x06%d)", nr); nr++; rest = c_add(rest, pr); restd = c_add(restd, cas_expand(c_div(pr, dv))); }
    cas_work_reset(); cas_work_text("", t, ref, nr); take();
    (void)at;
    bool whole = true;
    for(int k = 1; k <= 6; k++) { cx v = sm(cas_subst(restd, 10, c_int(k))); whole &= v && c_rational(v, &p, &q) && q == 1; }
    if(!whole || cas_error) return fail("Math ERROR", "This one needs another method", 0);
    fw(b0 == 1 ? "= " R1 "m+" R1 "(" R2 ")" : "= " R0 "\xa9" R1 "m+" R1 "(" R2 ")", c_int(b0), dv, restd);
    fw("= " R0 "(" R1 ")", dv, c_add(c_mul(c_int(b0), M), restd));
    if(cas_poly(cas_expand(c_mul(restd, dv)), 10, co, 7) > 0) {     /* a polynomial that is only whole because of its factors */
        bool intc = true;
        cx rp = cas_expand(restd);
        int dg = cas_poly(rp, 10, co, 7);
        for(int i = 0; i <= dg; i++) intc &= c_rational(co[i], &p, &q) && q == 1;
        if(!intc) { cx fa1 = cas_factor(pr); if(fa1 && !cas_error) fw("(" R0 " is a multiple of " R1 ": numbers in a row)", fa1, dv); cas_error = 0; }
    }
    fw("which is divisible by " R0, dv);
    part_head("Conclusion");
    induct_end();
    return true;
}
static bool mat_true(fm_t const *P, fm_t const *Q)
{
    for(int i = 0; i < P->r * P->c; i++) {
        for(int k = 1; k <= 5; k++) {
            double v[S_COUNT];
            for(int s = 0; s < S_COUNT; s++) v[s] = s < 26 ? 1.37 + 0.31 * s : NAN;
            v[10] = k;
            double x = cas_eval(P->m[i], v), y = cas_eval(Q->m[i], v);
            if(!isfinite(x) || !isfinite(y) || fabs(x - y) > 1e-7 * (1 + fabs(x))) return false;
        }
    }
    return true;
}
/* a sum to n */
static bool t_findsum(A)
{
    bool ok = true;
    cx t = fparse(a[0], 0, &ok, false), f = fparse(a[1], 1, &ok, false);
    if(!ok) return false;
    int s = !c_free_of(t, 17) ? 17 : !c_free_of(t, S_R) ? S_R : !c_free_of(t, S_X) ? S_X : 13;
    if(c_free_of(f, 13)) return fail("Syntax ERROR", "Sum to n: in n (ALPHA 8)", 1);
    cx one = c_int(1), k1 = c_add(IK, one), t1 = sm(cas_subst(t, s, one)), f1 = sm(cas_subst(f, 13, one));
    head("n=1");
    fw("Left side: the first term = " R0, t1);
    fw("Right side = " R0, f1);
    if(cas_error || !c_is(sm(c_sub(t1, f1)), 0)) return fail("Math ERROR", "Not true for n=1:\ncheck both fields", 1);
    fl("Equal: true for n=1");
    part_head("Assume it is true for n=k");
    cx fk = cas_subst(f, 13, IK), tk = cas_subst(t, s, k1), fk1 = cas_subst(f, 13, k1);
    fw("Sum of the first k terms = " R0, fk);
    part_head("Then for n=k+1");
    fl("Add the next term, r=k+1:");
    fw("Sum = " R0 "+" R1, fk, tk);
    fm_t P = { { c_add(fk, tk) }, 1, 1 }, Q = { { fk1 }, 1, 1 };
    if(cas_error || !mat_true(&P, &Q)) return fail("Math ERROR", "Not true for n=k+1:\ncheck both fields", 1);
    cx g = cas_together(P.m[0]), h = g && !cas_error ? cas_factor(g) : 0;
    if(cas_error) { cas_error = 0; h = 0; }
    if(!h) h = g ? sm(g) : 0;
    if(h && !cas_error) fw("= " R0, h);
    cas_error = 0;
    char t1s[300] = "", t2s[300] = "";
    cx fs = sm(fk1);
    if(h) cas_text(h, t1s, sizeof t1s);
    if(fs) cas_text(fs, t2s, sizeof t2s);
    cas_error = 0;
    if(fs && (!h || strlen(t2s) < strlen(t1s))) fw("= " R0, fs);
    cas_error = 0;
    fw("The formula with n=k+1: " R0, cas_subst_raw(f, 13, k1));
    part_head("Conclusion");
    induct_end();
    return true;
}
/* M^n = ... */
static bool t_findmat(A)
{
    fm_t M, F, Fk, F1, P, Fr;
    if(!mat_read(a, 1, &M) || !mat_read(a, 5, &F)) return false;
    if(!M.r || M.r != M.c) return fail("Missing Value", "M: its rows, e.g. 1,2", 1);
    if(F.r != M.r || F.c != M.c) return fail("Missing Value", "M" "\xe5\xde" ": its rows, e.g. 2" "\xe5\xde" ",0", 5);
    int s = 13;
    bool has = false;
    for(int i = 0; i < F.r * F.c; i++) has |= !c_free_of(F.m[i], 13);
    if(!has) return fail("Syntax ERROR", "The power is n (ALPHA 8)", 5);
    head("n=1");
    F1 = Fk = Fr = F;
    bool raw = false;
    for(int i = 0; i < F.r * F.c; i++) { Fr.m[i] = cas_subst_raw(F.m[i], s, c_int(1)); raw |= c_type(F.m[i]) != C_NUM; F1.m[i] = sm(cas_subst(F.m[i], s, c_int(1))); Fk.m[i] = cas_subst(F.m[i], s, IK); }
    fw("The formula with n=1 (n put in as 1):");
    if(raw) mw("# = #", &Fr, &F1); else mw("#", &F1);
    if(cas_error || !mat_same(&F1, &M)) return fail("Math ERROR", "Not true for n=1", 5);
    fl("which is M: true for n=1");
    part_head("Assume it is true for n=k");
    mw("M^k = #", &Fk);
    part_head("Then for n=k+1");
    P = fm_mul(&Fk, &M);
    for(int i = 0; i < F.r * F.c; i++) F1.m[i] = cas_subst(F.m[i], s, c_add(IK, c_int(1)));
    mw("M^(k+1) = M^k M = ##", &Fk, &M);
    mw("= #", &P);
    mw("= #", &F1);
    fl("the formula with n=k+1");
    if(cas_error || !mat_true(&P, &F1)) return fail("Math ERROR", "Not true for n=k+1", 5);
    part_head("Conclusion");
    induct_end();
    bool lt = c_is(M.m[0], 1);
    for(int i = 0; i < F.r * F.c; i++) lt |= c_type(M.m[i]) != C_NUM;
    next_part();
    if(lt) letter_name("M\xe5\xde", &F);      /* n of them as one transformation */
    return true;
}
/* u1, u(n+1) in u, and the formula for u(n) */
static bool t_findseq(A)
{
    bool ok = true;
    cx u1 = fparse(a[0], 0, &ok, false), g = fparse(a[1], 1, &ok, false), f = fparse(a[2], 2, &ok, false);
    if(!ok) return false;
    int U = 20;
    if(c_free_of(g, U)) { if(!c_free_of(g, S_X)) g = cas_subst(g, S_X, c_sym(U)); else return fail("Syntax ERROR", "u" "\xe5\xde" " typed as U (ALPHA 1)", 1); }
    head("n=1");
    cx v = sm(cas_subst(f, 13, c_int(1)));
    fw("The formula gives " R0, v);
    if(cas_error || !c_is(sm_ex(c_sub(v, u1)), 0)) return fail("Math ERROR", "Not true for n=1", 2);
    fl("which is u" S1 ": true for n=1");
    part_head("Assume it is true for n=k");
    cx fk = cas_subst(f, 13, IK), fk1 = cas_subst(f, 13, c_add(IK, c_int(1))), r = cas_subst(cas_subst(g, 13, IK), U, fk);
    fw("The kth term = " R0, fk);
    part_head("Then for n=k+1");
    fw("The next term = " R0, cas_subst_raw(cas_subst(g, 13, IK), U, fk));
    cx e = cas_expand(r);
    fw("= " R0, e);
    fw("= " R0 ", the formula with n=k+1", fk1);
    fm_t P = { { r }, 1, 1 }, Q = { { fk1 }, 1, 1 };
    if(cas_error || !mat_true(&P, &Q)) return fail("Math ERROR", "Not true for n=k+1", 2);
    part_head("Conclusion");
    induct_end();
    return true;
}

static cx shortest(cx e);
static bool near_eq(cx p, cx q, int s);
/* f(x) and the formula for its nth derivative; then the Maclaurin series it gives */
static bool t_findder(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), g = fparse(a[1], 1, &ok, false), N = c_sym(13), X = c_sym(S_X);
    if(!ok) return false;
    if(c_free_of(f, S_X) || c_free_of(g, 13)) return fail("Syntax ERROR", "The formula: in n and x", 1);
    cx d1 = shortest(sm(cas_diff(f, S_X))), g1 = sm(cas_subst(g, 13, c_int(1)));
    head("n=1");
    fw("Differentiate: " R0, d1);
    char t[200] = "";
    cx rw = cas_subst_raw(g, 13, c_int(1));
    cas_text(rw, t, sizeof t);
    if(strstr(t, "factorial")) { fw("The formula gives " R0, rw); fw("= " R0, g1); }
    else fw("The formula gives " R0, g1);
    if(cas_error || !near_eq(c_add(d1, c_int(1)), c_add(g1, c_int(1)), S_X)) return fail("Math ERROR", "Not true for n=1", 1);
    fl("the same: true for n=1");
    next_part();
    cx gk = cas_subst(g, 13, IK), gk1 = cas_subst(g, 13, c_add(IK, c_int(1))), d = sm(cas_diff(gk, S_X));
    cas_work_reset();
    head("Assume it is true for n=k");
    fw("The kth derivative = " R0, gk);
    part_head("Then for n=k+1: differentiate it");
    if(cas_error) return fail("Math ERROR", "Its derivative can't be found", 1);
    fw("The next one = " R0, d);
    for(int k = 1; k <= 4; k++) {
        cx p = c_add(cas_subst(d, 10, c_int(k)), c_int(1)), q = c_add(cas_subst(gk1, 10, c_int(k)), c_int(1));
        if(cas_error || !near_eq(p, q, S_X)) return fail("Math ERROR", "Not true for n=k+1", 1);
    }
    t[0] = 0;
    cas_text(d, t, sizeof t);
    char ft[60] = "";
    cas_text(c_fn(F_FACT, c_sub(IK, c_int(1))), ft, sizeof ft);
    if(ft[0] && strstr(t, ft)) fl("k(k-1)! = k!:");
    else if(strstr(t, "factorial")) fl("(k+1)k! = (k+1)!:");
    if(strstr(t, "(-1)**")) fw("(-1)(-1)" SUP("k") " = (-1)" SUP("k+1") ":");
    fw("= " R0, gk1);
    fl("the formula with n=k+1");
    part_head("Conclusion");
    induct_end();
    /* at x=0, over n!: the series */
    cx f0 = sm(cas_subst(f, S_X, c_int(0))), gn = sm(cas_subst(g, S_X, c_int(0)));
    if(cas_error || !isfinite(fval(f0)) || !gn) { cas_error = 0; return true; }
    cx tm = c_int(1), se = f0;
    bool fact = false;
    for(int i = 0; i < (c_type(gn) == C_MUL ? c_n(gn) : 1); i++) {      /* (n-1)!/n! = 1/n */
        cx q = c_type(gn) == C_MUL ? c_arg(gn, i) : gn;
        if(!fact && c_type(q) == C_FN && c_kind(q) == F_FACT && c_is(sm_ex(c_sub(c_arg(q, 0), c_sub(N, c_int(1)))), 0)) { fact = true; q = c_div(c_int(1), N); }
        tm = c_mul(tm, q);
    }
    if(!fact) tm = c_mul(gn, c_div(c_int(1), c_fn(F_FACT, N)));
    int64_t nf = 1;
    for(int n = 1; n <= 4; n++) { nf *= n; se = c_add(se, c_mul(sm_div(cas_subst(gn, 13, c_int(n)), c_int(nf)), c_pow(X, c_int(n)))); }
    if(cas_error) { cas_error = 0; return true; }
    part_head("The Maclaurin series from it");
    fw("f(0) = " R0, f0);
    fw("nth derivative at x=0: " R0, gn);
    for(int n = 1; n <= 3; n++) { static char const *const nm[] = { "f'(0) = " R0, "f''(0) = " R0, "f'''(0) = " R0 }; cx r = cas_subst_raw(gn, 13, c_int(n)); t[0] = 0; cas_text(r, t, sizeof t); fw(nm[n - 1], strstr(t, "factorial") ? r : sm(cas_subst(gn, 13, c_int(n)))); }
    fw(fact ? "Over n! ((n-1)!\xb9n! = 1\xb9n): " R0 : "Over n!: " R0, tm);
    fw("so the term in x" SUP("n") " is " R0 "x" SUP("n"), tm);
    fa(plab("nth term: "), R0 "x" SUP("n"), tm);
    cas_show_ascending = true;
    fw("f(x) = " R0 "+...", se);
    fa(plab("f(x)="), R0 "+...", se);
    cas_show_ascending = false;
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Sums of series ------------------------------------------------------------------------

/* the fractions w[i]/(p0(j+sh)+q0) of a term, as text with refs (from ref[*nr]): 1/2-1/6 */
static int frac_terms(char *t, int size, cx *ref, int *nr, cx const *w, int64_t const *sh, int nt, cx j, cx p0, int64_t q0)
{
    int n = 0;
    for(int i = 0; i < nt; i++) {
        cx b = sm(c_add(c_mul(p0, c_add(j, c_int(sh[i]))), c_int(q0)));
        bool neg = fval(w[i]) < 0;
        int64_t tp = 1, tq = 1;
        c_rational(neg ? c_neg(w[i]) : w[i], &tp, &tq);
        ref[*nr] = c_mul(c_int(tq), b);
        n += snprintf(t + n, size - n, "%s\x01%lld\x02\x06%d\x03", neg ? "-" : i ? "+" : "", (long long)tp, *nr);
        (*nr)++;
    }
    return n;
}
/* the sum of f(r) for r = lo..n: differences for a fraction, the standard results for a polynomial */
static double lev(cx e, int s, double v);
static cx near_rat(double v);
/* a term that is F(r+1)-F(r): (a polynomial)b^r, or a root, a logarithm, a factorial; F, or 0 */
static cx shift_of(cx f, int s)
{
    cx R = c_sym(s), P = f, b = 0;
    for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) {
        cx u = c_type(f) == C_MUL ? c_arg(f, i) : f, m;
        if(c_type(u) != C_POW || !c_free_of(c_arg(u, 0), s) || c_free_of(c_arg(u, 1), s)) continue;
        m = sm(cas_diff(c_arg(u, 1), s));
        if(cas_error || !c_free_of(m, s) || b) { cas_error = 0; return 0; }
        b = sm(c_pow(c_arg(u, 0), m));
        P = sm(c_mul(c_div(f, u), c_pow(c_arg(u, 0), cas_subst(c_arg(u, 1), s, c_int(0)))));
    }
    cx c[6], q[6];
    if(b) {
        int d = cas_poly(cas_expand(P), s, c, 4);
        cx b1 = sm(c_sub(b, c_int(1)));
        if(d < 0 || cas_error || c_is(b1, 0)) { cas_error = 0; return 0; }
        cx Q = c_int(0);
        for(int k = d; k >= 0; k--) {       /* b Q(r+1)-Q(r) = P(r), the highest power first */
            cx t = c[k];
            int64_t C = 1;
            for(int j = k + 1; j <= d; j++) { C = C * j / (j - k); t = c_sub(t, c_mul(b, c_mul(c_int(C), q[j]))); }
            q[k] = sm(cas_expand(c_div(t, b1)));
            Q = c_add(Q, c_mul(q[k], c_powi(R, k)));
        }
        return cas_error ? 0 : c_mul(cas_factor(Q), c_pow(b, R));
    }
    for(int w = 0; w < 6; w++) for(int a = 1; a <= 3; a++) for(int k = -2; k <= 4; k++) {
        cx u = c_add(c_mul(c_int(a), R), c_int(k)), F = w == 0 ? c_sqrt(u) : w == 1 ? c_div(c_int(1), c_sqrt(u)) : w == 2 ? c_fn(F_LN, u) : w == 3 ? c_fn(F_ATAN, u) : w == 4 ? c_mul(R, c_sqrt(u)) : c_powi(c_div(c_int(1), u), 2);
        double r0 = 0;
        bool ok = true;
        for(int r = 3; r < 7 && ok; r++) {
            double x = (lev(F, s, r + 1) - lev(F, s, r)) / lev(f, s, r);
            if(r == 3) r0 = x;
            ok = isfinite(x) && fabs(x) > 1e-9 && fabs(x - r0) < 1e-9 * fabs(x);
        }
        cas_error = 0;
        cx rr = ok ? near_rat(r0) : 0;
        if(rr) return sm(c_div(F, rr));
    }
    return 0;
}
static bool shift_sum(cx f, int s, int64_t l0, cx hi)
{
    cx F = shift_of(f, s), N = c_sym(13), R = c_sym(s), up;
    if(!F || cas_error) { cas_error = 0; return false; }
    #define AT_(x) cas_subst(F, s, (x))
    up = AT_(c_add(R, c_int(1)));
    for(int r = 2; r < 7; r++) if(!(fabs(lev(up, s, r) - lev(F, s, r) - lev(f, s, r)) < 1e-8 * (1 + fabs(lev(f, s, r))))) return false;
    head("Write the term as a difference");
    fw("Let F(r) = " R0, F);
    fw("F(r+1) = " R0, up);
    fw("F(r+1)-F(r) = " R0 ", the term", f);
    fa(plab(""), "F(r) = " R0, F);
    fl("(put F(r+1) and F(r) in and simplify to show it)");
    next_part();
    head("Write out the terms");
    for(int k = 0; k < 2; k++) fw("r = " R0 ": F(" R1 ")-F(" R0 ")", c_int(l0 + k), c_int(l0 + k + 1));
    fl("...");
    fl("r = n: F(n+1)-F(n)");
    fl("Add: everything in the middle cancels");
    cx top = AT_(c_add(N, c_int(1))), bot = sm(AT_(c_int(l0))), tot = c_sub(top, bot);
    fw("Sum = F(n+1)-F(" R0 ")", c_int(l0));
    fw("= " R0, tot);
    fa(plab("Sum to n="), R0, tot);
    double big = lev(top, 13, 700);
    if(isfinite(big) && fabs(big) < 1e-9) {
        next_part();
        head("Sum to infinity");
        cx v = sm(c_neg(bot));
        fw("As n gets large F(n+1) goes to 0, so it is " R0, v);
        S->value(plab("Sum to infinity="), v);
    }
    if(c_type(hi) != C_SYM || c_kind(hi) != 13) {
        next_part();
        head("To the last term asked");
        cx v = sm(cas_subst(tot, 13, hi));
        fw("n = " R0 ": sum = " R1, hi, v);
        S->value(plab("Sum="), v);
    }
    return true;
}
static bool t_fsum(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), lo = a[1][0] ? fparse(a[1], 1, &ok, false) : c_int(1), hi = a[2][0] ? fparse(a[2], 2, &ok, false) : c_sym(13);
    int64_t l0;
    if(!ok) return false;
    if(!c_integer(lo, &l0)) return fail("Math ERROR", "From r: a whole number", 1);
    int s = !c_free_of(f, 17) ? 17 : !c_free_of(f, S_R) ? S_R : !c_free_of(f, S_X) ? S_X : !c_free_of(f, 13) ? 13 : fletter(f, -1);
    if(s < 0) return fail("Syntax ERROR", "Term: in r (ALPHA 6)", 0);
    f = cas_subst(f, s, c_sym(17));
    s = 17;
    cx N = c_sym(13), R = c_sym(s), c[8];
    cx pe = cas_expand(f);
    int dg = cas_poly(pe, s, c, 6);
    if(cas_error) { cas_error = 0; dg = -1; }
    if(dg >= 0) {                           /* a polynomial */
        head("Standard results");
        fw("Term = " R0, pe);
        cx tot = cas_sumseries(f, s, c_int(1), N);
        cas_work_reset();
        if(!tot || cas_error) return fail("Math ERROR", "No formula found", 0);
        if(dg >= 1) fw("Sum of r = " FRA("1", "2") "n(n+1)");
        if(dg >= 2) fw("Sum of r" SQ " = " FRA("1", "6") "n(n+1)(2n+1)");
        if(dg >= 3) fw("Sum of r" "\xe5\xc3" " = " FRA("1", "4") "n" SQ "(n+1)" SQ);
        if(dg <= 3) {
            char t[200];
            int n = snprintf(t, sizeof t, "Sum = "), nr = 0;
            cx ref[4];
            for(int k = dg; k >= 0; k--) {
                if(c_is(c[k], 0)) continue;
                static char const *const st[4] = { "n", FRA("1", "2") "n(n+1)", FRA("1", "6") "n(n+1)(2n+1)", FRA("1", "4") "n" SQ "(n+1)" SQ };
                bool neg = c_float(c[k]) < 0;
                cx cc = neg ? c_neg(c[k]) : c[k];
                n += snprintf(t + n, sizeof t - n, "%s", neg ? "-" : nr ? "+" : "");
                n += snprintf(t + n, sizeof t - n, c_is(cc, 1) ? "%.0d%s" : "\x06%d\xa9%s", c_is(cc, 1) ? 0 : nr, st[k]);
                ref[nr++] = cc;
            }
            cas_work_reset(); cas_work_text("", t, ref, nr); take();
        }
        fw("= " R0, tot);
        val_p("Sum to n=", tot);
        if(l0 != 1 || c_type(hi) != C_SYM || c_kind(hi) != 13) {
            part_head("To the last term asked");
            cx b = cas_subst(tot, 13, hi), e = sm(cas_subst(tot, 13, c_int(l0 - 1))), v = cas_factor(sm_ex(c_sub(b, e)));
            if(l0 == 1) { fw("Put " R0 " in place of n:", hi); fw("= " R0 " = " R1, cas_subst_raw(tot, 13, hi), v); }
            else { fw("(Sum to " R0 ")-(sum to " R1 ")", hi, c_int(l0 - 1)); fw("= " R0 "-(" R1 ") = " R2, sm(b), e, v); }
            val_p("Sum=", v);
        }
        return !cas_error || fail("Math ERROR", NULL, 0);
    }
    /* a fraction: partial fractions that shift along */
    if(shift_sum(f, s, l0, hi)) return true;        /* V200AQAFM: r 2^r, 1/(root(r+1)+root r) */
    cx pf = cas_partfrac(cas_subst(f, s, c_sym(S_X)), S_X);
    cas_work_reset();
    if(!pf || cas_error || c_type(pf) != C_ADD) { cas_error = 0; return fail("Math ERROR", "Term: a polynomial in r, or a\nfraction that splits up", 0); }
    int nt = c_n(pf);
    cx A1[4], p0 = 0, q0[4];
    int64_t sh[4];
    double qv[4];
    if(nt > 4) return fail("Math ERROR", "Too many parts", 0);
    for(int i = 0; i < nt; i++) {           /* A / (p x + q), p the same in all */
        cx t = c_arg(pf, i), iv = cas_together(c_div(c_int(1), t)), al = cas_diff(iv, S_X);
        if(cas_error || !c_free_of(al, S_X) || c_is(al, 0)) { cas_error = 0; return fail("Math ERROR", "Its parts don't cancel along", 0); }
        A1[i] = al; q0[i] = sm(cas_subst(iv, S_X, c_int(0)));   /* 1/(al x + q0) */
    }
    /* scaled to a common whole p: p = al m */
    for(int i = 0; i < nt; i++) qv[i] = fval(c_div(q0[i], A1[i]));      /* x + qv */
    double qmin = qv[0];
    for(int i = 1; i < nt; i++) if(qv[i] < qmin) qmin = qv[i];
    int64_t P = 1, smax = 0;
    for(; P <= 12; P++) if(fabs(qmin * P - round(qmin * P)) < 1e-9) break;
    p0 = c_int(P);
    int64_t Q0 = llround(qmin * P);
    cx w[4], sumw = c_int(0);
    for(int i = 0; i < nt; i++) {
        double k = qv[i] - qmin;
        if(fabs(k - round(k)) > 1e-9) return fail("Math ERROR", "Its parts don't cancel along", 0);
        sh[i] = llround(k); if(sh[i] > smax) smax = sh[i];
        w[i] = sm_div(p0, A1[i]);        /* 1/(al(x+qv)) = w / (P x + P qv) */
        sumw = c_add(sumw, w[i]);
    }
    if(!c_is(sm(sumw), 0) || smax > 8 || smax < 1) return fail("Math ERROR", "Its parts don't cancel along", 0);
    for(int i = 0; i < nt; i++) for(int j = i + 1; j < nt; j++) if(sh[j] < sh[i]) { int64_t t = sh[i]; sh[i] = sh[j]; sh[j] = t; cx u = w[i]; w[i] = w[j]; w[j] = u; }
    #define BOT(j) c_add(c_mul(p0, (j)), c_int(Q0))
    head("Partial fractions");
    {
        char xs[60];
        /* the identity, and the values that find the letters */
        char t[160];
        int n = snprintf(t, sizeof t, "\x06" "0 = ");
        cx ref[8] = { f };
        for(int i = 0; i < nt; i++) { n += snprintf(t + n, sizeof t - n, "%s\x01%c\x02\x06%d\x03", i ? "+" : "", 'A' + i, i + 1); ref[i + 1] = BOT(c_add(R, c_int(sh[i]))); }
        cas_work_reset(); cas_work_text("", t, ref, nt + 1); take();
        cx bot = c_int(1);
        for(int i = 0; i < nt; i++) bot = c_mul(bot, ref[i + 1]);
        cx top = sm_ex(c_mul(f, bot));
        n = snprintf(t, sizeof t, "\x06" "0 = ");
        ref[0] = top;
        for(int i = 0; i < nt; i++) { cx o = c_int(1); for(int j = 0; j < nt; j++) if(j != i) o = c_mul(o, BOT(c_add(R, c_int(sh[j])))); n += snprintf(t + n, sizeof t - n, c_type(o) == C_ADD ? "%s%c(\x06%d)" : "%s%c\x06%d", i ? "+" : "", 'A' + i, i + 1); ref[i + 1] = o; }
        cas_work_reset(); cas_work_text("", t, ref, nt + 1); take();
        for(int i = 0; i < nt; i++) {
            cx rv = sm_div(c_neg(c_int(Q0 + P * sh[i])), p0);
            snprintf(xs, sizeof xs, "r = " R0 ": %c = " R1, 'A' + i);
            fw(xs, rv, w[i]);
        }
        n = snprintf(t, sizeof t, "\x06" "0 = ");
        ref[0] = f;
        int nr = 1;
        frac_terms(t + n, (int)sizeof t - n, ref, &nr, w, sh, nt, R, p0, Q0);
        cas_work_reset(); cas_work_text("", t, ref, nr); take();
        fa(plab(""), t, ref[0], ref[1], ref[2], ref[3], ref[4]);
    }
    part_head("Write out the terms");
    for(int k = 0; k < 5; k++) {
        if(k == 3) fl("...");
        cx j = k < 3 ? c_int(l0 + k) : k == 3 ? c_sub(N, c_int(1)) : N, ref[8] = { j };
        char t[160];
        int n = snprintf(t, sizeof t, "r = \x06" "0: "), nr = 1;
        frac_terms(t + n, (int)sizeof t - n, ref, &nr, w, sh, nt, j, p0, Q0);
        cas_work_reset(); cas_work_text("", t, ref, nr); take();
    }
    fl("Add: the terms in the middle cancel");
    /* what is left: front (fractions that start too early) and back */
    cx front = c_int(0), back = c_int(0);
    for(int i = 0; i < nt; i++) {
        for(int64_t j = l0 + sh[i]; j < l0 + smax; j++) front = c_add(front, c_div(w[i], c_int(P * j + Q0)));
        for(int64_t j = 1; j <= sh[i]; j++) back = c_add(back, c_div(w[i], BOT(c_add(N, c_int(j)))));
    }
    back = sm_ex(back);
    cx backs = c_int(0);                    /* one fraction over each bottom */
    for(int64_t j = 1; j <= smax; j++) { cx q = c_int(0); for(int i = 0; i < nt; i++) if(sh[i] >= j) q = c_add(q, w[i]); backs = c_add(backs, c_div(q, BOT(c_add(N, c_int(j))))); }
    front = sm(front);
    fw("Left over: " R0 , c_add(front, backs));
    cx one = cas_together(backs), tn = c_neg(cas_top(one)), bn = cas_factor(sm_div(c_neg(tn), one));
    if(cas_error || !bn) { cas_error = 0; bn = sm_div(c_neg(tn), one); }
    cx tw = whole_poly(tn, 13), tk = sm_div(tw, tn);       /* (2n+3)/(2(n+1)(n+2)), not (n+3/2)/... */
    if(!cas_error && c_free_of(tk, 13)) { tn = tw; bn = cas_factor(sm(c_mul(bn, tk))); }
    if(fval(cas_subst(tn, 13, c_int(5))) < 0 && fval(cas_subst(bn, 13, c_int(5))) < 0) { tn = sm(c_neg(tn)); bn = sm(c_neg(bn)); }
    /* the ends again, straight from the terms, before anything is shown */
    for(int n = (int)l0 + 1; n < l0 + 6; n++) {
        double tot = 0, fv = fval(cas_subst(c_add(front, backs), 13, c_int(n)));
        for(int r = (int)l0; r <= n; r++) tot += fval(cas_subst(f, s, c_int(r)));
        if(!(fabs(tot - fv) < 1e-9 * (1 + fabs(tot)))) return fail("Math ERROR", "No sum found", 0);
    }
    if(fval(cas_subst(tn, 13, c_int(5))) < 0) { fw("= " R0 "+" FRA(R1, R2), front, sm(c_neg(tn)), bn); fa(plab("Sum to n="), R0 "+" FRA(R1, R2), front, sm(c_neg(tn)), bn); }
    else { fw("= " R0 "-" FRA(R1, R2), front, tn, bn); fa(plab("Sum to n="), R0 "-" FRA(R1, R2), front, tn, bn); }
    cx single = cas_factor(cas_together(c_add(front, one)));
    if(single && !cas_error) { fw("As one fraction: " R0, single); val_p("One fraction=", single); }
    cas_error = 0;
    part_head("Sum to infinity");
    fl("As n gets large the fractions with n go to 0");
    fw("Sum to infinity = " R0, front);
    val_p("Sum to infinity=", front);
    if(c_type(hi) != C_SYM || c_kind(hi) != 13) {
        part_head("To the value given");
        cx v = sm(cas_subst(c_add(front, one), 13, hi));
        fw("n = " R0 ": sum = " R1, hi, v);
        val_p("Sum=", v);
    }
    return true;
}

/* the least n whose sum goes past a value; the sum itself is found first */
static bool sum_least(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), lo = a[1][0] ? fparse(a[1], 1, &ok, false) : c_int(1), K = fparse(a[3], 3, &ok, false);
    if(!ok) return false;
    int s = !c_free_of(f, 17) ? 17 : !c_free_of(f, S_R) ? S_R : !c_free_of(f, S_X) ? S_X : 13;
    int l0 = (int)fval(lo), n = l0;
    double k = lev(K, -1, 0), t = lev(f, s, l0), p = 0;
    if(!isfinite(k) || !isfinite(t)) return fail("Math ERROR", "Sum passes: a number", 3);
    bool up = t < k;
    while(n < l0 + 20000 && (up ? t <= k : t >= k)) { p = t; t += lev(f, s, ++n); }
    if(up ? t <= k : t >= k) return fail("Math ERROR", "The sum never passes it (tried to\nn=20000)", 3);
    next_part();
    head("The least n");
    char b[90], v[40];
    char const *sg = up ? ">" : "<";
    fw(up ? "Sum to n > " R0 : "Sum to n < " R0, K);
    fl("Solve this for n, or try values:");
    if(n > l0) { num(p, 9, v, sizeof v); snprintf(b, sizeof b, "n = %d: %s, not yet", n - 1, v); fl(b); }
    num(t, 9, v, sizeof v);
    snprintf(b, sizeof b, "n = %d: %s, %s " R0, n, v, sg);
    fw(b, K);
    S->value(plab("Least n="), c_int(n));
    return true;
}

/* the sum found against the terms themselves (n, k = 6) */
static bool cis_check(cx f, int s, int th, cx lo, cx hi, cx sum)
{
    double tot = 0, v[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) v[i] = NAN;
    v[th] = 0.7; v[13] = 6; v[10] = 6; v[S_PI] = M_PI; v[S_E] = M_E;
    double h = hi ? cas_eval(hi, v) : 400, got = cas_eval(sum, v);
    if(!isfinite(h) || !isfinite(got) || h > 5000) return true;
    for(int r = (int)fval(lo); r <= h; r++) { v[s] = r; tot += cas_eval(f, v); }
    return fabs(got - tot) < 1e-7 * (1 + fabs(tot));
}
/* k e^(i t) as text: no 1, no e^(i0) */
static char const *cis_txt(cx k, cx t, int a, char sg)
{
    static char b[4][32];
    static int u;
    char *o = b[u = (u + 1) & 3];
    if(c_is(t, 0)) snprintf(o, 32, "\x06%d", a);
    else if(c_is(k, 1)) snprintf(o, 32, "e\x04%s" IU "\x06%d\x03", sg == '-' ? "-" : "", a + 1);
    else snprintf(o, 32, "\x06%de\x04%s" IU "\x06%d\x03", a, sg == '-' ? "-" : "", a + 1);
    return o;
}
/* C + iS: a series of a^r cos or sin((p r + q)theta) */
static bool t_fcis(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), lo = a[1][0] ? fparse(a[1], 1, &ok, false) : c_int(0), hi = a[2][0] ? fparse(a[2], 2, &ok, false) : 0;
    if(!ok) return false;
    if(!(fabs(fval(lo)) <= 1000) || fval(lo) != floor(fval(lo))) return fail("Syntax ERROR", "From r: a whole number", 1);     /* (a letter: no end to the check's sum) */
    int s = !c_free_of(f, 17) ? 17 : S_R, th = !c_free_of(f, S_THETA) ? S_THETA : S_X;
    if(c_free_of(f, s) || c_free_of(f, th)) return fail("Syntax ERROR", "Term: in r and " THETA ",\ne.g. (1/2)^r cos(r" THETA ")", 0);
    cx k = c_int(1), ang = 0;
    bool sine = false;
    int n = c_type(f) == C_MUL ? c_n(f) : 1;
    for(int i = 0; i < n; i++) {
        cx q = c_type(f) == C_MUL ? c_arg(f, i) : f;
        if(c_type(q) == C_FN && (c_kind(q) == F_SIN || c_kind(q) == F_COS) && !ang) { ang = c_arg(q, 0); sine = c_kind(q) == F_SIN; }
        else k = c_mul(k, q);
    }
    cx R = c_sym(s), T = c_sym(th), one = c_int(1);
    if(!ang || !c_free_of(k, th)) return fail("Math ERROR", "Term: a number to the r, times\none cos or sin", 0);
    cx rat = sm_div(cas_subst(k, s, c_add(R, one)), k), t0 = sm_div(cas_subst(ang, s, lo), T), al = sm_div(cas_expand(c_sub(cas_subst(ang, s, c_add(R, one)), ang)), T);
    if(cas_error || !c_free_of(rat, s) || !c_free_of(al, s) || !c_free_of(al, th) || !c_free_of(t0, th)) return fail("Math ERROR", "Term: a number to the r, times\none cos or sin", 0);
    cx k0 = sm(cas_subst(k, s, lo));
    if(!hi && !(fabs(fval(rat)) < 1)) return fail("Math ERROR", "The sum to infinity needs a\nratio between -1 and 1", 2);
    cx a0 = c_mul(t0, T), aT = c_mul(al, T), c2 = c_fn(F_COS, aT);
    head("C+" IU "S is a geometric series");
    fl(sine ? "S is this series; C has cos in place of sin" : "C is this series; S has sin in place of cos");
    fl("cos " THETA "+" IU " sin " THETA " = e^(" IU THETA "), so:");
    char tb[160];
    snprintf(tb, sizeof tb, "First term %s", cis_txt(k0, a0, 0, '+')); fw(tb, k0, a0);
    snprintf(tb, sizeof tb, "Common ratio %s", cis_txt(rat, aT, 0, '+')); fw(tb, rat, aT);
    fw("(each term is " R0 " as long as the one before,", rat);
    fw(" and turned round by the angle " R0 ")", aT);
    next_part();
    int64_t rp, rq;
    if(!hi && c_rational(rat, &rp, &rq) && rq > 1) {        /* the fractions cleared first, as it is done by hand */
        cx P = c_int(rp), Q = c_int(rq), kq = sm(c_mul(k0, Q)), am = sm_ex(c_sub(a0, aT)), a2 = sm_ex(c_add(a0, aT));
        head("Sum to infinity: a/(1-r)");
        snprintf(tb, sizeof tb, "C+" IU "S = %s+%s+...", cis_txt(k0, a0, 0, '+'), cis_txt(sm(c_mul(k0, rat)), a2, 2, '+')); fw(tb, k0, a0, sm(c_mul(k0, rat)), a2);
        snprintf(tb, sizeof tb, "= \x01%s\x02" "1-%s\x03", cis_txt(k0, a0, 0, '+'), cis_txt(rat, aT, 2, '+')); fw(tb, k0, a0, rat, aT);
        char const *sg = rp < 0 ? "+" : "-";
        cx Pa = c_int(rp < 0 ? -rp : rp);
        snprintf(tb, sizeof tb, "= \x01%s\x02\x06" "4%s%s\x03", cis_txt(kq, a0, 0, '+'), sg, cis_txt(Pa, aT, 2, '+')); fw(tb, kq, a0, Pa, aT, Q);
        part_head("Top and bottom times the conjugate");
        snprintf(tb, sizeof tb, "Times \x06" "2%s%s", sg, cis_txt(Pa, aT, 0, '-')); fw(tb, Pa, aT, Q);
        fw("Bottom: " R0 "-(" R1 ")(e" SUP(IU R2) "+e" SUP("-" IU R2) ")", c_int(rp * rp + rq * rq), c_int(rp * rq), aT);
        fl("e^(" IU "x)+e^(-" IU "x) = 2 cos x:");
        cx dn = c_sub(c_int(rp * rp + rq * rq), c_mul(c_int(2 * rp * rq), c2));
        fw("Bottom = " R0, dn);
        cx K1 = sm(c_mul(kq, Q)), K2 = sm(c_mul(kq, Pa));
        snprintf(tb, sizeof tb, "Top = %s%s%s", cis_txt(K1, a0, 0, '+'), sg, cis_txt(K2, am, 2, '+')); fw(tb, K1, a0, K2, am);
        fl("Put in e^(" IU "x) = cos x+" IU " sin x:");
        cx tr = sm(c_sub(c_mul(K1, c_fn(F_COS, a0)), c_mul(c_mul(kq, P), sm(c_fn(F_COS, am))))), ti = sm(c_sub(c_mul(K1, c_fn(F_SIN, a0)), c_mul(c_mul(kq, P), sm(c_fn(F_SIN, am)))));
        fw("Top = " R0 "+" IU "(" R1 ")", tr, ti);
        cx tt = sine ? ti : tr;
        fl(sine ? "S is the imaginary part:" : "C is the real part:");
        fw(sine ? "S = " FRA(R0, R1) : "C = " FRA(R0, R1), tt, dn);
        fa(plab(sine ? "S=" : "C="), FRA(R0, R1), tt, dn);
        if(cas_error) return fail("Math ERROR", NULL, 0);
        if(!cis_check(f, s, th, lo, hi, c_div(tt, dn))) return fail("Math ERROR", "No sum found", 0);
        return true;
    }
    head(hi ? "Sum of the terms: a(1-r\xe5\xde)/(1-r)" : "Sum to infinity: a/(1-r)");
    cx den = sm_ex(c_add(c_sub(one, c_mul(c_times(2, rat), c2)), c_mul(rat, rat)));
    cx top;
    #define TR(x) c_fn(sine ? F_SIN : F_COS, (x))
    if(!hi) {
        snprintf(tb, sizeof tb, "C+" IU "S = \x01%s\x02" "1-%s\x03", cis_txt(k0, a0, 0, '+'), cis_txt(rat, aT, 2, '+'));
        fw(tb, k0, a0, rat, aT);
        top = c_sub(c_mul(k0, TR(a0)), c_mul(c_mul(k0, rat), TR(sm(c_sub(a0, aT)))));
    }
    else {
        cx m = sm_ex(c_add(c_sub(hi, lo), one)), rn = c_pow(rat, m), last = sm_ex(c_add(a0, c_mul(m, aT)));
        cx mt = sm_ex(c_mul(m, aT));
        snprintf(tb, sizeof tb, "C+" IU "S = \x01%s(1-%s)\x02" "1-%s\x03", cis_txt(k0, a0, 0, '+'), cis_txt(rn, mt, 4, '+'), cis_txt(rat, aT, 2, '+'));
        fw(tb, k0, a0, rat, aT, rn, mt);
        if(c_is(rat, 1)) {                  /* 1-e^(2ip) = -2i sin p e^(ip), top and bottom */
            cx p = sm_div(aT, c_int(2)), q = sm_ex(c_div(mt, c_int(2))), t = sm_ex(c_add(a0, c_sub(q, p)));
            part_head("Halve the angles");
            fw("1-e" SUP(IU "x") " = -2" IU " sin " FRA("x", "2") " e" SUP(IU "x/2") ", top and bottom:");
            snprintf(tb, sizeof tb, "C+" IU "S = %s\x01sin(\x06" "2)\x02sin(\x06" "3)\x03", cis_txt(k0, t, 0, '+'));
            fw(tb, k0, t, q, p);
            cx v = c_div(c_mul(k0, c_mul(c_fn(sine ? F_SIN : F_COS, t), c_fn(F_SIN, q))), c_fn(F_SIN, p));
            fl(sine ? "S is its imaginary part:" : "C is its real part:");
            fw(sine ? "S = " R0 : "C = " R0, v);
            val_p(sine ? "S=" : "C=", v);
            if(!cis_check(f, s, th, lo, hi, v)) return fail("Math ERROR", "No sum found", 0);
            return !cas_error || fail("Math ERROR", NULL, 0);
        }
        top = c_sub(c_sub(c_mul(k0, TR(a0)), c_mul(c_mul(k0, rat), TR(sm_ex(c_sub(a0, aT))))), c_mul(c_mul(k0, rn), TR(last)));
        top = c_add(top, c_mul(c_mul(c_mul(k0, rn), rat), TR(sm_ex(c_sub(last, aT)))));
    }
    part_head("Top and bottom times the conjugate");
    snprintf(tb, sizeof tb, "Times 1-%s", cis_txt(rat, aT, 0, '-')); fw(tb, rat, aT);
    fw("Bottom: 1-" R0 "(e" SUP(IU R1) "+e" SUP("-" IU R1) ")+" R2, rat, aT, sm(c_mul(rat, rat)));
    fl("e^(" IU "x)+e^(-" IU "x) = 2 cos x:");
    fw("Bottom = " R0, den);
    fw(sine ? "Imaginary part of the top: " R0 : "Real part of the top: " R0, top);
    cx tt = top;
    /* whole-number coefficients, top and bottom */
    int64_t g = 1;
    for(int i = 0; i < 2; i++) { cx e = i ? cas_expand(tt) : den; for(int j = 0; j < (c_type(e) == C_ADD ? c_n(e) : 1); j++) { cx q = c_type(e) == C_ADD ? c_arg(e, j) : e; int64_t p, d = 1; if(c_type(q) == C_NUM) c_rational(q, &p, &d); else if(c_type(q) == C_MUL && c_type(c_arg(q, 0)) == C_NUM) c_rational(c_arg(q, 0), &p, &d); if(g < 100000) { int64_t x = g, y = d; while(y) { int64_t t = x % y; x = y; y = t; } g = g / x * d; } } }
    if(g > 1) { tt = cas_expand(c_mul(tt, c_int(g))); den = cas_expand(c_mul(den, c_int(g))); }
    fw(sine ? "S = " FRA(R0, R1) : "C = " FRA(R0, R1), tt, den);
    fa(plab(sine ? "S=" : "C="), FRA(R0, R1), tt, den);
    #undef TR
    if(cas_error) return fail("Math ERROR", NULL, 0);
    if(!cis_check(f, s, th, lo, hi, c_div(tt, den))) return fail("Math ERROR", "No sum found", 0);
    return true;
}

//--- Maclaurin series ----------------------------------------------------------------------

/* sqrt(a^2) of a letter as the letter (the questions' letters are positive) */
static cx pos_roots(cx e)
{
    if(!e || cas_error || !c_n(e)) return e;
    int ty = c_type(e);
    if(ty == C_POW && c_type(c_arg(e, 0)) == C_POW && c_is(c_arg(c_arg(e, 0), 1), 2) && !c_cmp(c_arg(e, 1), c_rat(1, 2)) && c_type(c_arg(c_arg(e, 0), 0)) == C_SYM) return c_arg(c_arg(e, 0), 0);
    if(ty == C_POW) return c_pow(pos_roots(c_arg(e, 0)), pos_roots(c_arg(e, 1)));
    if(ty == C_ADD || ty == C_MUL) { cx r = c_int(ty == C_ADD ? 0 : 1); for(int i = 0; i < c_n(e); i++) r = ty == C_ADD ? c_add(r, pos_roots(c_arg(e, i))) : c_mul(r, pos_roots(c_arg(e, i))); return r; }
    return e;
}
/* how long it is to write: digits and each power of e weigh more */
static int text_cost(char const *t)
{
    if(!t) return 9999;
    int k = 0;
    for(char const *p = t; *p; p++) k += *p == ' ' ? 0 : *p >= '0' && *p <= '9' ? 3 : !strncmp(p, "exp(", 4) || (*p == 'E' && p[1] == '*') ? 9 : 1;
    return k;
}
/* e as it is, simplified, expanded or factorised, whichever is written shortest */
static cx shortest(cx e)
{
    if(!e || cas_error) return e;
    cx best = e;
    char t[600];
    int l = text_cost(cas_text(e, t, sizeof t) > 0 ? t : NULL);
    for(int i = 0; i < 3; i++) {
        cx o = i == 2 ? cas_factor(e) : i ? cas_expand(e) : cas_simplify(e);
        if(!o || cas_error) { cas_error = 0; continue; }
        int k = text_cost(cas_text(o, t, sizeof t) > 0 ? t : NULL);
        if(k < l) { l = k; best = o; }
    }
    cas_error = 0;
    return best;
}
/* f, f', f'' ... at 0, then the series; its value at x against the true one; the x that gives a surd */
/* the greatest m with e in x^m alone (0: no x): ln(1+x^3) 3 */
static int64_t x_step(cx e)
{
    int64_t n, g = 0;
    if(c_type(e) == C_SYM) return c_kind(e) == S_X;
    if(c_type(e) == C_POW && c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == S_X && c_integer(c_arg(e, 1), &n)) return n > 0 ? n : 1;
    for(int i = 0; i < c_n(e); i++) { n = x_step(c_arg(e, i)); if(n) g = g ? gcd64(g, n) : n; }
    return g;
}
/* the same with u for x^m */
static cx x_as_u(cx e, int64_t m)
{
    int64_t n;
    if(c_type(e) == C_POW && c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == S_X && c_integer(c_arg(e, 1), &n)) return c_powi(c_sym(20), (int)(n / m));
    if(!c_n(e)) return e;
    if(c_type(e) == C_ADD || c_type(e) == C_MUL) { cx r = c_int(c_type(e) == C_ADD ? 0 : 1); for(int i = 0; i < c_n(e); i++) r = c_type(e) == C_ADD ? c_add(r, x_as_u(c_arg(e, i), m)) : c_mul(r, x_as_u(c_arg(e, i), m)); return r; }
    if(c_type(e) == C_POW) return c_pow(x_as_u(c_arg(e, 0), m), x_as_u(c_arg(e, 1), m));
    if(c_type(e) == C_FN) return c_fn(c_kind(e), x_as_u(c_arg(e, 0), m));
    return e;
}
/* where F(s) equals its series: 1 inside |s| < R; 2 that and s=R; 3 that and s=-R; 0 every s; -1 not known */
static int mac_range(cx F, int s, cx *R)
{
    int64_t n;
    cx k[2], g = F, c = c_int(1);
    if(c_type(g) == C_MUL) { cx q = c_int(1); for(int i = 0; i < c_n(g); i++) if(c_free_of(c_arg(g, i), s)) c = c_mul(c, c_arg(g, i)); else q = c_mul(q, c_arg(g, i)); g = q; }
    (void)c;
    bool ln = c_type(g) == C_FN && c_kind(g) == F_LN, pw = c_type(g) == C_POW && c_free_of(c_arg(g, 1), s);
    if(pw && c_integer(c_arg(g, 1), &n) && n >= 0) return 0;
    if(!ln && !pw) {
        bool all = (c_type(g) == C_FN && (c_kind(g) == F_SIN || c_kind(g) == F_COS || c_kind(g) == F_SINH || c_kind(g) == F_COSH)) || (c_type(g) == C_POW && c_type(c_arg(g, 0)) == C_SYM && c_kind(c_arg(g, 0)) == S_E);
        return all && cas_poly(c_type(g) == C_FN ? c_arg(g, 0) : c_arg(g, 1), s, k, 1) == 1 ? 0 : (cas_error = 0, -1);
    }
    if(cas_poly(c_arg(g, 0), s, k, 1) != 1 || cas_error) { cas_error = 0; return -1; }
    double q = fval(k[1]) / fval(k[0]);
    if(!isfinite(q) || fval(k[0]) <= 0) return -1;
    *R = sm_div(k[0], q < 0 ? c_neg(k[1]) : k[1]);
    return !ln ? 1 : q > 0 ? 2 : 3;
}
/* the term in x^r of the standard series, a number times x in it */
static void mac_general(cx f, int s)
{
    cx u = 0, X = c_sym(s), R = c_sym(17), one = c_int(1), k;
    int kd = c_type(f) == C_FN ? c_kind(f) : -1;
    if(kd >= 0) u = c_arg(f, 0);
    else if(c_type(f) == C_POW && c_type(c_arg(f, 0)) == C_SYM && c_kind(c_arg(f, 0)) == S_E) { u = c_arg(f, 1); kd = -2; }
    else return;
    if(kd == F_LN) u = sm(c_sub(u, one));
    k = sm(c_div(u, X));
    if(cas_error || !c_free_of(k, s) || c_is(k, 0) || (kd != -2 && kd != F_SIN && kd != F_COS && kd != F_SINH && kd != F_COSH && kd != F_LN)) { cas_error = 0; return; }
    bool n1 = fval(k) < 0 && kd == F_LN;
    cx p = c_mul(n1 ? c_neg(k) : k, X);
    char b[100];
    bool br = !c_is(k, 1);
    char const *pw = kd == F_SIN || kd == F_SINH ? "2r+1" : kd == F_COS || kd == F_COSH ? "2r" : "r";
    snprintf(b, sizeof b, "%s" FRA("%s" R0 "%s" SUP("%s"), "%s%s"), n1 ? "-" : kd == F_SIN || kd == F_COS ? "(-1)" SUP("r") : kd == F_LN ? "(-1)" SUP("r+1") : "",
             br ? "(" : "", br ? ")" : "", pw, pw[1] ? kd == F_COS || kd == F_COSH ? "(2r)" : "(2r+1)" : "r", kd == F_LN ? "" : "!");
    char w[130];
    snprintf(w, sizeof w, "General term: %s", b); fw(w, p); fa(plab(""), w, p);
    fl(kd == F_LN ? "(r = 1, 2, 3, ...)" : "(r = 0, 1, 2, ...)");
    (void)R;
    cas_error = 0;
}
static bool t_fmac(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false);
    double n = 0;
    if(!ok) return false;
    if(a[1][0] && !value_of(a[1], &n, 1, "Up to power: a whole number")) return false;
    if(n != 0 && !(n >= 1 && n <= 12 && n == floor(n))) return fail("Range ERROR", "Up to power: 1 to 12", 1);
    if(c_free_of(f, S_X)) return fail("Syntax ERROR", "f(x): in x", 0);
    /* x^3 alone in it: its series in u = x^3 */
    int64_t m = x_step(f);
    if(m > 1 && n != 0 && n <= 4 && a[1][0]) m = 1;
    cx f0 = f, v[14], ser = c_int(0);
    int s = S_X, N = m > 1 && n > 0 ? (int)(n / (double)m) : (int)n, terms = 0;
    if(m > 1) { s = 20; f = x_as_u(f, m); if(cas_error || !c_free_of(f, S_X)) { cas_error = 0; m = 1; s = S_X; f = f0; N = (int)n; } }
    if(N < 1 && n > 0) N = 1;
    int want = n > 0 ? 99 : 3;              /* (empty: the first three terms) */
    if(!N) N = 8;
    cx X = c_sym(s), d = f;
    head("Differentiate");
    if(m > 1) { fw("Let u = " R0 ":", c_powi(c_sym(S_X), (int)m)); fw("f(u) = " R0, f); }
    else fw("f(x) = " R0, f);
    static char const *const pr[4] = { "f(0)", "f'(0)", "f''(0)", "f'''(0)" };
    static char const *const px[4] = { "f(x)=", "f'(x)=", "f''(x)=", "f'''(x)=" }, *const pu[4] = { "f(u)=", "f'(u)=", "f''(u)=", "f'''(u)=" };
    char const *const *pn = m > 1 ? pu : px;
    char b[80];
    bool by_series = false;
    cas_mark_t fm = cas_mark();
    /* only f, the last derivative and the numbers found stay: a long derivative fills the arena */
    #define KEEP_F() { cx kv[18] = { f, d, X, f0 }; int e_ = cas_error; for(int i = 0; i < k; i++) kv[4 + i] = v[i]; cas_keep(fm, kv, 4 + k); f = kv[0]; d = kv[1]; X = kv[2]; f0 = kv[3]; for(int i = 0; i < k; i++) v[i] = kv[4 + i]; cas_error = e_; }
    for(int k = 0; k <= N; k++) {
        KEEP_F();
        if(k && !by_series) {
            cx raw = d = cas_diff(d, s);
            if(cas_error) return fail("Math ERROR", "Can't differentiate it that often", 0);
            KEEP_F();
            raw = d;
            d = shortest(raw);
            if(!d || cas_error) d = raw;    /* no room to tidy it */
            cas_error = 0;
            KEEP_F();
            if(!d || cas_error) return fail("Math ERROR", "Can't differentiate it that often", 0);
            if(k <= 3) { snprintf(b, sizeof b, "%s " R0, pn[k]); fw(b, d); }
            else { snprintf(b, sizeof b, "Derivative %d = " R0, k); fw(b, d); }
            if(k <= 2 && m == 1) val_p(pn[k], d);
        }
        v[k] = sm(cas_subst(d, s, c_int(0)));
        if(!v[k] || cas_error || !isfinite(ev_at(v[k], 0, 1, -1, 0))) {     /* too long to differentiate again: its own series' number */
            cas_error = 0;
            KEEP_F();
            cx sr = cas_series(f, s, k), cf[14];
            cas_work_reset();
            int sd = sr && !cas_error ? cas_poly(sr, s, cf, 13) : -1;
            int64_t kf = 1;
            for(int i = 2; i <= k; i++) kf *= i;
            if(sd >= 0 && !cas_error) { v[k] = k <= sd ? sm(c_mul(cf[k], c_int(kf))) : c_int(0); by_series = true; }
        }
        if(!v[k] || cas_error || !isfinite(ev_at(v[k], 0, 1, -1, 0))) return fail("Math ERROR", "It has no value at x=0:\nno Maclaurin series", 0);
        if(!c_is(v[k], 0) && ++terms == want && k) { N = k; break; }
        if(c_is(d, 0)) { N = k; break; }
    }
    part_head(m > 1 ? "Put in u=0" : "Put in x=0");
    int64_t fac = 1;
    for(int k = 0; k <= N; k++) {
        if(k) fac *= k;
        if(k <= 3) snprintf(b, sizeof b, "%s = " R0, pr[k]); else snprintf(b, sizeof b, "Derivative %d at 0 = " R0, k);
        fw(b, v[k]);
        ser = c_add(ser, c_mul(c_mul(v[k], c_rat(1, fac)), c_powi(X, k)));
    }
    part_head("The series");
    fw(m > 1 ? "f(u) = f(0)+f'(0)u+" FRA("f''(0)", "2!") "u" SQ "+..." : "f(x) = f(0)+f'(0)x+" FRA("f''(0)", "2!") "x" SQ "+...");
    cas_show_ascending = true;
    {
        cas_work_reset();
        if(m > 1) {
            cas_work("f(u) =", ser);
            ser = cas_expand(cas_subst(ser, s, c_powi(c_sym(S_X), (int)m)));
        }
        cas_work("f(x) =", ser);
        take();
        tree_row(plab(""), ser, true, true);
    }
    cas_show_ascending = false;
    /* where it may be used */
    cx Rg = 0, rx = 0;
    int kind = mac_range(f, s, &Rg);
    bool lo_in = false, hi_in = false;
    if(kind == 0) fl("It works for every x");
    if(kind > 0) {
        rx = m > 1 ? sm(c_pow(Rg, c_rat(1, m))) : Rg;
        if(m & 1) { hi_in = kind == 2; lo_in = kind == 3; } else hi_in = lo_in = kind == 2;
        fw(hi_in && lo_in ? "It only works for -" R0 "\x10x\x10" R0 : hi_in ? "It only works for -" R0 "<x\x10" R0 : lo_in ? "It only works for -" R0 "\x10x<" R0 : "It only works for -" R0 "<x<" R0, rx);
        fa(plab("Valid: "), hi_in && lo_in ? "-" R0 "\x10x\x10" R0 : hi_in ? "-" R0 "<x\x10" R0 : lo_in ? "-" R0 "\x10x<" R0 : "-" R0 "<x<" R0, rx);
    }
    if(m <= 1) mac_general(f, s);
    next_part();
    f = f0; X = c_sym(S_X);
    #define OUTSIDE(q) (kind > 0 && (fval(q) > fval(rx) + 1e-12 || fval(q) < -fval(rx) - 1e-12 || (!hi_in && fabs(fval(q) - fval(rx)) < 1e-12) || (!lo_in && fabs(fval(q) + fval(rx)) < 1e-12)))
    if(a[2][0]) {
        cx x0 = fparse(a[2], 2, &ok, false);
        if(!ok) return false;
        cx y = sm(cas_subst(ser, S_X, x0));
        double t = fval(cas_subst(f, S_X, x0)), ap = fval(y);
        head("At that x");
        fw("Series at x = " R0 ": " R1, x0, y);
        if(OUTSIDE(x0)) { fw("But " R0 " is outside where the series works,", x0); fl("so this is not near the true value"); answer_p("Outside: not valid"); }
        val_p("Series=", y);
        if(isfinite(t)) {
            snprintf(b, sizeof b, "Calculator: f = %s", dtx(t)); fl(b);
            snprintf(b, sizeof b, "Error: (%s-%s)\xb9%s\xa9" "100", dtx(ap), dtx(t), dtx(t)); fl(b);
            snprintf(b, sizeof b, "= %s%%", dtx(fabs((ap - t) / t) * 100)); fl(b);
            val_p("Percentage error=", c_flt(fabs((ap - t) / t) * 100));
        }
        else if(!cas_has_letter(x0)) { fl("f has no value there"); answer_p("f has no value there"); }
        next_part();
    }
    if(a[3][0]) {                           /* the surd wanted: f(x) = it over a whole number, x small */
        cx E = fparse(a[3], 3, &ok, false), bx = 0;
        if(!ok) return false;
        int bm = 0;
        for(int m = 1; m <= 12 && !(bx && c_type(f) == C_FN); m++) {
            cx er = 0;                      /* ln(..) = ln(1.125): what is inside = 9/8 */
            if(c_type(f) == C_FN && c_kind(f) == F_LN) {
                double ev = exp(fval(E) / m);
                for(int q = 1; q <= 1000 && !er; q++) if(fabs(ev * q - round(ev * q)) < 1e-9 * q && round(ev * q) > 0) er = c_rat(llround(ev * q), q);
                if(!er) continue;
            }
            cx s = er ? cas_solve(c_rel(R_EQ, c_arg(f, 0), er), S_X) : c_type(f) == C_FN ? cas_solve(c_rel(R_EQ, f, c_div(E, c_int(m))), S_X)
                 : cas_solve(c_rel(R_EQ, c_mul(f, f), sm_ex(c_div(c_mul(E, E), c_int(m * m)))), S_X);
            cas_work_reset();
            if(!s || cas_error) { cas_error = 0; continue; }
            for(int i = 0; i < (c_type(s) == C_LIST ? c_n(s) : 1); i++) {
                cx x = c_type(s) == C_LIST ? c_arg(s, i) : s;
                int64_t p, q;
                if(c_type(x) == C_REL) x = c_arg(x, 1);
                if(!c_rational(x, &p, &q) || !p) continue;
                double fv = fval(cas_subst(f, S_X, x));
                if(fabs(fv * m - fval(E)) < 1e-9 && (!bx || fabs(fval(x)) < fabs(fval(bx)))) { bx = x; bm = m; }
            }
        }
        if(!bx) return fail("Math ERROR", "No simple x gives that value", 3);
        cx y = sm(cas_subst(ser, S_X, bx)), r = sm(c_mul(y, c_int(bm)));
        head("A suitable x");
        fw(bm == 1 ? "x = " R0 ": f(x) = " R1 : "x = " R0 ": f(x) = " FRA(R1, R2), bx, E, c_int(bm));
        cas_show_ascending = true;
        fw("Put it in: " R0, cas_subst_raw(ser, S_X, bx));
        cas_show_ascending = false;
        fw("The series at x = " R0 ": " R1, bx, y);
        if(OUTSIDE(bx)) {
            fw("But x = " R0 " is outside where the series works,", bx);
            fl("so it can't be used for this");
            fa(plab("Needs x="), R0, bx);
            answer_text("not valid there");
            return !cas_error || fail("Math ERROR", NULL, 0);
        }
        #undef OUTSIDE
        if(bm > 1) fw(R0 " is about " R1 "\xa9" R2 " = " R3, E, c_int(bm), y, r);
        else fw(R0 " is about " R1, E, r);
        fa(plab("Use x="), R0, bx);
        fa(plab(""), R0 " is about " R1, E, r);
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Roots of polynomials ------------------------------------------------------------------

/* "((1-i,1+i,2),C=-6)": each part an answer row */
static void root_rows(char *p)
{
    while(*p == ' ') p++;
    if(p[0] >= 'a' && p[0] <= 'z' && p[1] == '=') p[0] = (char)(p[0] - 32);
    int n = (int)strlen(p), d = 0, at = 0, parts = 0;
    if(p[0] == '(') {                       /* a bracket round it all: off */
        while(p[at] && (at == 0 || d)) { d += p[at] == '(' ? 1 : p[at] == ')' ? -1 : 0; at++; }
        if(at == n && strchr(p, ',')) { p[n - 1] = 0; p++; }
    }
    d = 0;
    for(char *q = p, *s = p; ; q++) {      /* (a leaf is p itself: no comma in it) */
        if(*q == '(') d++;
        if(*q == ')') d--;
        if(*q && (*q != ',' || d)) continue;
        bool end = !*q;
        *q = 0;
        if(!end || parts++) root_rows(s);
        else {
            cx v = *p ? cas_parse(p) : 0;
            if(v && !cas_error) { if(c_type(v) == C_REL) fa(plab(""), R0 " = " R1, c_arg(v, 0), c_arg(v, 1)); else val_p("Root ", v); }
            cas_error = 0;
        }
        if(end) break;
        parts++;
        s = q + 1;
    }
}
/* a pattern of roots (A, B, A+B), an equation with new roots (2A-1, 1/A), a sum such as 1/A+1/B+1/C */
/* g, the same for every root, from the sums s1, s2, s3 of n roots, with its rows (f: the field to blame) */
static cx roots_sym(cx g, int n, cx s1, cx s2, cx s3, int f)
{
    cx t = cas_together(g), tp = t ? cas_top(t) : 0, bt = tp ? sm(c_div(tp, t)) : 0;
    /* a symmetric polynomial in A, B(, C) by s1, s2, s3: its leading term taken off each time */
    if(!c_is(bt, 1)) fw(R0 " = " FRA(R1, R2), g, tp, bt);
    cx out[2];
    for(int h = 0; h < 2; h++) {
        cx rs = c_int(0);           /* the same with a letter for each sum: 18, 15, 19 */
        static int const sl[3] = { 18, 15, 19 };
        cx p = cas_expand(h ? bt : tp), r = c_int(0), sy[3], sv[3] = { n == 2 ? s1 : s1, s2, n == 3 ? s3 : c_int(0) };
        cx A0 = c_sym(0), B0 = c_sym(1), C0 = c_sym(2);
        sy[0] = n == 3 ? c_add(c_add(A0, B0), C0) : c_add(A0, B0);
        sy[1] = n == 3 ? c_add(c_add(c_mul(A0, B0), c_mul(B0, C0)), c_mul(A0, C0)) : c_mul(A0, B0);
        sy[2] = n == 3 ? c_mul(A0, c_mul(B0, C0)) : c_int(0);
        for(int it = 0; it < 24 && !c_is(p, 0); it++) {
            cx cf[9], q = p;
            int ex[3];
            for(int v = 0; v < 3; v++) { int dd = cas_poly(q, v, cf, 8); if(dd < 0 || cas_error) { fail("Math ERROR", f == 2 ? "New root: in A (and B), e.g.\n2A-1 or A+1/B" : "Find: the same for every root,\ne.g. 1/A+1/B+1/C", f); return 0; }; ex[v] = dd; q = cf[dd]; }
            if(ex[0] < ex[1] || ex[1] < ex[2] || (n == 2 && ex[2])) { fail("Math ERROR", f == 2 ? "New root: in A (and B), e.g.\n2A-1 or A+1/B" : "Find: the same for every root,\ne.g. 1/A+1/B+1/C", f); return 0; };
            cx m = q, mv = q, ms = q;
            int pw[3] = { ex[0] - ex[1], ex[1] - ex[2], ex[2] };
            for(int v = 0; v < 3; v++) for(int u = 0; u < pw[v]; u++) { m = c_mul(m, sy[v]); mv = c_mul(mv, sv[v]); ms = c_mul(ms, c_sym(sl[v])); }
            rs = c_add(rs, ms);
            p = cas_expand(c_sub(p, m)); r = c_add(r, mv);
        }
        if(!c_is(p, 0) || cas_error) { fail("Math ERROR", f == 2 ? "New root: in A (and B), e.g.\n2A-1 or A+1/B" : "Find: the same for every root,\ne.g. 1/A+1/B+1/C", f); return 0; };
        out[h] = sm(cas_expand(r));
        cx in = rs, nu = rs;
        for(int v = 0; v < n; v++) { in = cas_subst_raw(in, sl[v], sy[v]); nu = cas_subst_raw(nu, sl[v], sv[v]); }
        if(c_type(rs) == C_NUM) continue;
        fw(R0 " = " R1, h ? bt : tp, in);
        fw("= " R0 " = " R1, nu, out[h]);
    }
    cx v = sm(c_div(out[0], out[1]));
    if(!c_is(bt, 1)) fw("So " R0 " = " FRA(R1, R2) " = " R3, g, out[0], out[1], v);
    return cas_error ? 0 : v;
}
/* the equation with roots g(A), g(B)(, g(C)), or g(A,B) and g(B,A), from their sums and products */
static cx roots_new(cx g, int n, cx s1, cx s2, cx s3)
{
    cx A0 = c_sym(0), B0 = c_sym(1), C0 = c_sym(2), W1 = c_sym(22), r[3] = { g, 0, 0 };
    r[1] = cas_subst(cas_subst(cas_subst(g, 1, c_sym(21)), 0, B0), 21, A0);
    if(n == 3) r[2] = cas_subst(g, 0, C0);
    head("The new roots' sum and product");
    cx e[3] = { n == 3 ? c_add(c_add(r[0], r[1]), r[2]) : c_add(r[0], r[1]), n == 3 ? c_add(c_add(c_mul(r[0], r[1]), c_mul(r[1], r[2])), c_mul(r[0], r[2])) : c_mul(r[0], r[1]), n == 3 ? c_mul(c_mul(r[0], r[1]), r[2]) : 0 }, v[3] = { 0, 0, 0 };
    static char const *const nm[2][3] = { { "New sum: ", "New product: ", "" }, { "New sum: ", "New pairs: ", "New product: " } };
    for(int i = 0; i < n; i++) {
        char b[40];
        snprintf(b, sizeof b, "%s" R0, nm[n == 3][i]);
        fw(b, e[i]);
        cx x = cas_expand(e[i]);
        v[i] = x && !cas_error ? roots_sym(x, n, s1, s2, s3, 2) : 0;
        if(!v[i]) return 0;
    }
    fl(n == 3 ? "w\xe5\xc3-(sum)w" SQ "+(pairs)w-product = 0" : "w" SQ "-(sum)w+product = 0");
    return n == 3 ? cas_expand(c_sub(c_add(c_sub(c_powi(W1, 3), c_mul(v[0], c_powi(W1, 2))), c_mul(v[1], W1)), v[2])) : cas_expand(c_add(c_sub(c_powi(W1, 2), c_mul(v[0], W1)), v[1]));
}
static bool t_froots(A)
{
    char c[700];
    bool ok = true;
    cx e = fparse(a[0], 0, &ok, false);
    if(!ok) return false;
    if(c_type(e) == C_REL) e = c_sub(c_arg(e, 0), c_arg(e, 1));
    e = cas_expand(e);
    int s = !c_free_of(e, S_X) ? S_X : !c_free_of(e, SZ) ? SZ : -1;
    if(s < 0) return fail("Syntax ERROR", "Equation: in x or z", 0);
    e = cas_subst(e, s, c_sym(S_X));
    cx k[7];
    int n = cas_poly(e, S_X, k, 6);
    if(n < 2 || cas_error) return fail("Math ERROR", "Equation: powers of x, up to 6", 0);
    if(!a[1][0] && !a[2][0] && !a[3][0]) return fail("Missing Value", "Roots, New root or Find:\nfill in one", 1);
    if(a[1][0]) {
        /* the pattern's letters must not be the equation's */
        snprintf(c, sizeof c, "rootpat(%s,%s%s%s)", a[0], a[1], a[4][0] ? "," : "", a[4]);
        if(!cmd(c, 1)) return false;
        head("Sums and products of the roots");
        int so = row_with("So ", 0);
        put_rows(0, so);
        part_head("Solve for the roots");
        put_rows(so, cmd_n);
        /* each root on its own row, then the letters found */
        static char an[400];
        m2_to_ascii(cmd_out, an, sizeof an);
        cmd_free();
        if(!cas_ready()) return false;
        root_rows(an);
        next_part();
        e = fparse(a[0], 0, &ok, false);
        if(c_type(e) == C_REL) e = c_sub(c_arg(e, 0), c_arg(e, 1));
        e = cas_expand(cas_subst(e, s, c_sym(S_X)));
        n = cas_poly(e, S_X, k, 6);
    }
    if(a[2][0] || a[3][0]) {
        head("The roots' sums and products");
        cx s1 = sm(c_neg(c_div(k[n - 1], k[n]))), s2 = n >= 2 ? sm_div(k[n - 2], k[n]) : 0, s3 = n >= 3 ? sm(c_neg(c_div(k[n - 3], k[n]))) : 0;
        fw("Sum of roots = -" FRA("b", "a") " = " R0, s1);
        fw((n == 2 ? "Product = " FRA("c", "a") " = " R0 : "Sum of pairs = " FRA("c", "a") " = " R0), s2);
        if(n >= 3) fw((n == 3 ? "Product = -" FRA("d", "a") " = " R0 : "Sum of threes = -" FRA("d", "a") " = " R0), s3);
        next_part();
        if(a[2][0]) {
            cx g = fparse(a[2], 2, &ok, false), W1 = c_sym(22), X = c_sym(S_X);
            if(!ok) return false;
            int l = fletter(g, -1);
            if(l < 0) return fail("Syntax ERROR", "New root: in A, e.g. 2A-1", 2);
            cx g0 = g;
            bool two = n == 2 && l == 0 && !c_free_of(g, 1) && c_free_of(e, 1);     /* A+2/B: both roots in it */
            g = cas_subst(g, l, X);
            cx q = 0, inv = 0, ig = cas_together(c_div(c_int(1), g));
            cx dg = cas_diff(g, S_X), di = ig ? cas_diff(ig, S_X) : 0;
            if(cas_error) { cas_error = 0; di = 0; }
            bool sq = c_is(sm(c_sub(g, c_mul(X, X))), 0), lin = c_free_of(dg, S_X) || (di && c_free_of(di, S_X));
            if(!two && (lin || sq)) head("Equation with the new roots");
            if(!two && (lin || sq)) fw("w = " R0, g);
            if(two || (!lin && !sq)) {
                if(l || n > 3) return fail("Math ERROR", "New root: in A (and B), e.g.\n2A-1 or A+1/B", 2);
                q = roots_new(g0, n, s1, s2, s3);
                if(!q || cas_error) return cas_error ? fail("Math ERROR", NULL, 2) : false;
            }
            else if(c_free_of(dg, S_X)) inv = sm(c_div(c_sub(W1, cas_subst(g, S_X, c_int(0))), dg));
            else if(di && c_free_of(di, S_X)) inv = sm(c_div(c_sub(c_div(c_int(1), W1), cas_subst(ig, S_X, c_int(0))), di));
            else {     /* squares: odd and even powers apart */
                cx ev = c_int(0), od = c_int(0);
                for(int i = 0; i <= n; i++) if(i & 1) od = c_add(od, c_mul(k[i], c_powi(W1, i / 2))); else ev = c_add(ev, c_mul(k[i], c_powi(W1, i / 2)));
                fw("Put x" SQ " = w, odd powers alone: x(" R0 ") = " R1, od, sm(c_neg(ev)));
                fw("Square: w(" R0 ")" SQ " = (" R1 ")" SQ, od, sm(c_neg(ev)));
                q = cas_expand(c_sub(c_mul(ev, ev), c_mul(W1, c_mul(od, od))));
            }
            if(inv) {
                fw("so x = " R0, inv);
                fw("Put it in: " R0 " = 0", cas_subst_raw(e, S_X, inv));
                q = cas_together(cas_subst(e, S_X, inv));
                q = cas_expand(cas_top(q));
            }
            /* whole numbers, a positive lead */
            cx cw[8];
            int m = cas_poly(q, 22, cw, 7);
            int64_t g1 = 1, p1, q1;
            for(int i = 0; i <= m; i++) if(c_rational(cw[i], &p1, &q1)) { int64_t x = g1, y = q1; while(y) { int64_t t = x % y; x = y; y = t; } g1 = g1 / x * q1; }
            if(m > 0 && c_type(cw[m]) == C_NUM && c_float(cw[m]) < 0) g1 = -g1;
            q = cas_expand(c_mul(q, c_int(g1)));
            if(cas_error || m < 1) return fail("Math ERROR", NULL, 2);
            fw(R0 " = 0", q);
            fa(plab(""), R0 " = 0", q);
            next_part();
        }
        if(a[3][0]) {
            cx g = fparse(a[3], 3, &ok, false);
            if(!ok) return false;
            if(n > 3) return fail("Math ERROR", "Find: for 2 or 3 roots", 3);
            head("In terms of them");
            cx v = roots_sym(g, n, s1, s2, s3, 3);
            if(!v) return false;
            fa(plab(""), R0 " = " R1, g, v);
        }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Linear differential equations ---------------------------------------------------------

static bool near_eq(cx p, cx q, int s)     /* the same function of s (letters 1.3, 1.6 ...) */
{
    int used = 0;
    for(int i = 1; i <= 5; i++) {
        double v[S_COUNT];
        for(int j = 0; j < S_COUNT; j++) v[j] = j < 26 ? 1.3 + 0.17 * j : NAN;
        v[s] = 0.23 * i + 0.11; v[S_C] = 0.7;
        double x = cas_eval(p, v), y = cas_eval(q, v);
        if(!isfinite(x) || !isfinite(y)) continue;
        used++;
        if(fabs(x - y) > 1e-7 * (1 + fabs(x))) return false;
    }
    return used >= 2;
}
/* fw with x and y shown as the question's letters */
static void fwm(char const *t, ...)
{
    if(cas_error) return;
    va_list ap;
    va_start(ap, t);
    vlog(t, ap);
    va_end(ap);
    take_mapped();
}
/* written with a minus in front */
static bool minus(cx e)
{
    double v = cas_error ? 0 : fval(e);
    if(isfinite(v)) return v < 0;
    if(c_type(e) == C_NUM) return c_float(e) < 0;
    return c_type(e) == C_MUL && c_type(c_arg(e, 0)) == C_NUM && c_float(c_arg(e, 0)) < 0;
}
/* c0 x''+c1 x'+c2 x as text: no 1, no (0), signs kept; n rows of refs from ref[0] */
static char const *lin_txt(cx const *c, char const *const *nm, int n, cx *ref)
{
    static char t[90];
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < n; i++) {
        ref[i] = c[i];
        if(c_is(c[i], 0)) continue;
        bool neg = minus(c[i]);
        if(neg) ref[i] = c_neg(c[i]);
        char const *sg = neg ? "-" : k ? "+" : "";
        if(c_is(ref[i], 1)) k += snprintf(t + k, sizeof t - k, "%s%s", sg, nm[i]);
        else k += snprintf(t + k, sizeof t - k, c_type(ref[i]) == C_ADD ? "%s(\x06%d)%s" : "%s\x06%d%s", sg, i, nm[i]);
    }
    return t;
}
/* p +- h i as text's refs p, h */
static char const *root_txt(cx p, cx h)
{
    return c_is(p, 0) ? c_is(h, 1) ? "m = \xe5\xbe" IU : "m = \xe5\xbe" R1 IU : c_is(h, 1) ? "m = " R0 "\xe5\xbe" IU : "m = " R0 "\xe5\xbe" R1 IU;
}
/* the first order: divide, the integrating factor, integrate, the constant */
static double lev(cx e, int s, double v);   /* e's value, letters as numbers */
/* |u| without the bars, by u's sign at the start value: ln|t-200| from t=0 is ln(200-t) */
static cx bars_off(cx e, cx x0)
{
    if(c_type(e) == C_FN && c_kind(e) == F_ABS) {
        double s = fval(cas_subst(c_arg(e, 0), S_X, x0));
        return s < 0 ? cas_expand(c_neg(c_arg(e, 0))) : s > 0 ? c_arg(e, 0) : e;
    }
    if(!c_n(e)) return e;
    if(c_type(e) == C_ADD || c_type(e) == C_MUL) { cx r = c_int(c_type(e) == C_ADD ? 0 : 1); for(int i = 0; i < c_n(e); i++) r = c_type(e) == C_ADD ? c_add(r, bars_off(c_arg(e, i), x0)) : c_mul(r, bars_off(c_arg(e, i), x0)); return r; }
    if(c_type(e) == C_POW) return c_pow(bars_off(c_arg(e, 0), x0), bars_off(c_arg(e, 1), x0));
    if(c_type(e) == C_FN) return c_fn(c_kind(e), bars_off(c_arg(e, 0), x0));
    return e;
}
static cx de_when;                          /* "Value at": 0 when not asked */
static cx de_sol;                           /* V200FMOPTS: the solution found (t_fdsb) */
static void de_value(cx best)
{
    if(!de_when || cas_error) return;
    cx v = sm(cas_subst(best, S_X, de_when));
    double d = v ? fval(v) : NAN;
    if(cas_error || !isfinite(d)) { cas_error = 0; return; }
    char l[24];
    part_head("Its value then");
    fwm("x = " R0 ": y = " R1, de_when, cas_subst(best, S_X, de_when));
    snprintf(l, sizeof l, "= %s", dtx(d));
    fl(l);
    snprintf(l, sizeof l, "%s=", map_dep ? map_dep : "y");
    val_p(l, v);
}
static bool de_first(cx P, cx Q, cx F, cx x0, cx y0, bool cond, bool time)
{
    cx Y = c_sym(SY), p = sm_div(Q, P), q = sm_div(F, P);
    if(cas_error) return fail("Math ERROR", NULL, 2);
    head("Divide by what is in front of it");
    {
        cx lr[3];
        char lt[110];
        snprintf(lt, sizeof lt, "%s = \x06" "2", lin_txt((cx const[]){ c_int(1), p }, (char const *const[]){ "dy/dx", "y" }, 2, lr));
        fwm(lt, lr[0], lr[1], q);
    }
    part_head("Integrating factor");
    cx G = integ(p, S_X);
    if(!G) { cas_error = 0; cx e = cas_expand(p); G = integ(e, S_X); }
    if(!G || cas_error) return fail("Math ERROR", "No exact integral found", 2);
    G = cas_subst(G, S_C, c_int(0));
    if(cond) { G = bars_off(G, x0); cas_error = 0; }
    cx mu = 0, l1 = c_int(1), rest = c_int(0);
    int ng = c_type(G) == C_ADD ? c_n(G) : 1;
    cx Ge = cas_expand(G);
    ng = c_type(Ge) == C_ADD ? c_n(Ge) : 1;
    for(int i = 0; i < ng; i++) {           /* e^(k ln u) = u^k */
        cx t = c_type(Ge) == C_ADD ? c_arg(Ge, i) : Ge, co = c_int(1), ln = 0;
        for(int j = 0; j < (c_type(t) == C_MUL ? c_n(t) : 1); j++) { cx u = c_type(t) == C_MUL ? c_arg(t, j) : t; if(!ln && c_type(u) == C_FN && c_kind(u) == F_LN) ln = c_arg(u, 0); else co = c_mul(co, u); }
        if(ln && c_free_of(co, S_X)) { if(c_type(ln) == C_FN && c_kind(ln) == F_ABS) ln = c_arg(ln, 0); l1 = c_mul(l1, c_pow(ln, co)); }
        else rest = c_add(rest, t);
    }
    mu = c_mul(l1, c_pow(c_sym(S_E), rest));
    cx mt = sm(mu);
    if(mt && !cas_error && c_type(mt) != C_ADD) mu = mt;     /* (t+100)^2 stays as it is */
    cas_error = 0;
    cas_work_reset();
    cas_work_text("", "e" SUP("\xe6\xbb" "(\x06" "0)dx") " = e" SUP("\x06" "1"), (cx[]){ p, G }, 2);
    cas_work_text("", "= \x06" "0", (cx[]){ mu }, 1);
    take_mapped();
    value_mapped(plab("Factor="), mu);
    part_head("Multiply by it and integrate");
    cx rq = sm(c_mul(mu, q));
    cas_work_reset();
    bool sum = c_type(mu) == C_ADD;
    cas_work_text("", sum ? FRA("d", "dx") "((\x06" "0)\xa9y) = \x06" "1" : FRA("d", "dx") "(\x06" "0\xa9y) = \x06" "1", (cx[]){ mu, rq }, 2);
    cx H = integ(rq, S_X);
    if(!H) { cas_error = 0; H = integ(cas_expand(rq), S_X); }
    if(!H || cas_error) { cas_error = 0; take_mapped(); return fail("Math ERROR", "No exact integral found", 3); }
    H = cas_subst(H, S_C, c_int(0));
    if(cond) { H = bars_off(H, x0); cas_error = 0; }
    cas_work_text("", sum ? "(\x06" "0)\xa9y = \x06" "1+c" : "\x06" "0\xa9y = \x06" "1+c", (cx[]){ mu, H }, 2);
    take_mapped();
    next_part();
    cx C = c_sym(S_C);
    if(cond) {
        head("Use the start values");
        cx m0 = sm(cas_subst(mu, S_X, x0)), h0 = sm(cas_subst(H, S_X, x0));
        C = sm_ex(c_sub(c_mul(m0, y0), h0));
        if(cas_error || !C) return fail("Math ERROR", "Undefined at the start values", 4);
        cas_work_reset();
        cas_work_text("", "x = \x06" "0, y = \x06" "1: \x06" "2 = \x06" "3+c", (cx[]){ x0, y0, sm(c_mul(m0, y0)), h0 }, 4);
        cas_work_text("", "c = \x06" "0", (cx[]){ C }, 1);
        take_mapped();
        next_part();
    }
    head("Divide by the integrating factor");
    cx im = sm_div(c_int(1), mu), ys = c_mul(im, c_add(H, C)), best = shortest(ys);
    if(!near_eq(best, ys, S_X)) best = ys;
    if(cond) {                              /* two logs as one: 10 ln 200 - 10 ln(200-t) = 10 ln(200/(200-t)) */
        cx in = c_add(H, C), lg[2] = { 0 }, k = 0, ot = c_int(0);
        int nn = c_type(in) == C_ADD ? c_n(in) : 1, nl = 0;
        for(int i = 0; i < nn; i++) {
            cx t = c_type(in) == C_ADD ? c_arg(in, i) : in, co = c_int(1), u = 0;
            for(int j = 0; j < (c_type(t) == C_MUL ? c_n(t) : 1); j++) { cx q = c_type(t) == C_MUL ? c_arg(t, j) : t; if(!u && c_type(q) == C_FN && c_kind(q) == F_LN) u = c_arg(q, 0); else co = c_mul(co, q); }
            if(!u) ot = c_add(ot, t);
            else if(!c_free_of(u, S_X)) { if(k) nl = 9; k = co; lg[1] = u; }
        }
        for(int i = 0; i < nn && k; i++) {  /* the logs of numbers: 30 ln 2+20 ln 5 against -10 ln(..) is ln 200 */
            cx t = c_type(in) == C_ADD ? c_arg(in, i) : in, co = c_int(1), u = 0;
            int64_t e;
            for(int j = 0; j < (c_type(t) == C_MUL ? c_n(t) : 1); j++) { cx q = c_type(t) == C_MUL ? c_arg(t, j) : t; if(!u && c_type(q) == C_FN && c_kind(q) == F_LN) u = c_arg(q, 0); else co = c_mul(co, q); }
            if(!u || !c_free_of(u, S_X)) continue;
            if(!c_integer(sm(c_neg(c_div(co, k))), &e)) { nl = 9; break; }
            lg[0] = sm(c_mul(lg[0] ? lg[0] : c_int(1), c_pow(u, c_int(e))));
            if(nl < 2) nl = 2;
        }
        if(k) k = sm(c_neg(k));             /* k ln(lg0/lg1) */
        cas_error = 0;
        if(nl == 2) {
            if(lev(k, -1, 0) < 0) { cx q = lg[0]; lg[0] = lg[1]; lg[1] = q; k = sm(c_neg(k)); }
            cx two = c_mul(im, c_add(ot, c_mul(k, c_fn(F_LN, c_div(lg[0], lg[1])))));
            bool eq = near_eq(two, ys, S_X);
            cas_error = 0;
            if(eq || fabs(fval(cas_subst(two, S_X, c_add(x0, c_rat(1, 7)))) - fval(cas_subst(ys, S_X, c_add(x0, c_rat(1, 7))))) < 1e-9) {
                cas_work_reset();
                cas_work_text("", "ln a-ln b = ln(a/b):", NULL, 0);
                take();
                best = two;
            }
            cas_error = 0;
        }
    }
    /* it fits the equation */
    cx chk = c_sub(c_add(cas_diff(best, S_X), c_mul(p, best)), q);
    bool fits = near_eq(c_add(chk, c_int(1)), c_int(1), S_X);
    if(!fits && cond) {                     /* (the test points may lie outside where it is defined) */
        double v = fval(cas_subst(chk, S_X, c_add(x0, c_rat(1, 7)))), w = fval(cas_subst(chk, S_X, c_add(x0, c_rat(2, 9))));
        fits = fabs(v) < 1e-7 && fabs(w) < 1e-7;
    }
    if(!fits && !cond) {                    /* root(x^2-9): tried further out, where there is one */
        static double const at[6] = { 1.37, 2.61, 4.3, 7.1, 11.7, 19.3 };
        int n = 0;
        cas_error = 0;
        fits = true;
        for(int i = 0; i < 6; i++) { double v = lev(chk, S_X, at[i]), g = lev(q, S_X, at[i]); if(isfinite(v)) { n++; if(fabs(v) > 1e-7 * (1 + fabs(g))) fits = false; } }
        fits = fits && n >= 2;
    }
    if(!fits) return fail("Math ERROR", "No solution found", 1);
    cx ans = c_rel(R_EQ, Y, best);
    de_sol = best;
    cas_work_reset();
    cas_work("", ans);
    take_mapped();
    value_mapped(plab(""), ans);
    if(cond && !cas_error) {                /* its greatest or least value, when it can be said exactly */
        cx dy = cas_log_tidy(sm(cas_diff(best, S_X)), S_X), so = cas_error ? 0 : cas_solve(dy, S_X);
        cas_work_reset();
        if(!so || cas_error) { cas_error = 0; so = 0; }
        cx in = 0;                          /* x(2 ln x+3) = 0: without the x it solves exactly */
        if(!so || c_type(c_type(so) == C_LIST && c_n(so) ? c_arg(so, 0) : so) == C_FLT) {
            in = sm_ex(c_div(dy, c_sym(S_X)));
            cx s = in && !cas_error ? cas_solve(in, S_X) : 0;
            cas_work_reset();
            if(s && !cas_error && c_type(c_type(s) == C_LIST && c_n(s) ? c_arg(s, 0) : s) != C_FLT) so = s; else in = 0;
            cas_error = 0;
        }
        cx one = 0;
        int no = 0;                         /* (x = 0 is no answer where ln x is) */
        for(int i = 0; so && i < (c_type(so) == C_LIST ? c_n(so) : 1); i++) { cx r = c_type(so) == C_LIST ? c_arg(so, i) : so; if(isfinite(lev(best, S_X, fval(r))) && isfinite(lev(dy, S_X, fval(r)))) { one = r; no++; } }
        if(no != 1) one = 0;
        if(one && isfinite(fval(one)) && (!time || fval(one) > fval(x0))) {
            cx d2 = cas_diff(dy, S_X), yv = sm(cas_subst(best, S_X, one));
            double s2 = fval(cas_subst(d2, S_X, one));
            if(!cas_error && s2 != 0 && isfinite(fval(yv))) {
                part_head(s2 < 0 ? "Where it is greatest" : "Where it is least");
                fwm("y' = " R0 " = 0", dy);
                if(in) fwm("x(" R0 ") = 0", in);
                fwm("x = " R0, one);
                fwm("then y = " R0, yv);
                value_mapped(plab(s2 < 0 ? "Greatest: " : "Least: "), c_rel(R_EQ, c_sym(S_X), one));
                value_mapped(plab(""), c_rel(R_EQ, Y, yv));
            }
        }
        cas_error = 0;
        double kp = c_free_of(p, S_X) && c_free_of(q, S_X) ? fval(p) : 0;
        if(time && kp > 0 && !c_is(q, 0)) {     /* y' = q-py: towards q/p */
            cx lim = sm_div(q, p);
            part_head("In the long run");
            fwm("As x gets large the e^ term goes to 0, so y goes to " R0, lim);
            if(fval(y0) < fval(lim)) fwm("(y' = 0 when y = " R0 ": it gets no greater)", lim);
            value_mapped(plab(fval(y0) < fval(lim) ? "Greatest: " : "Long term "), c_rel(R_EQ, Y, lim));
        }
        de_value(best);
    }
    return !cas_error || fail("Math ERROR", NULL, -1);
}
/* a y'' + b y' + c y = f, letters allowed in a, b, c when f = 0 */
/* cond: start values at x0 (y0, d0; 0: not given); far: 1 y goes to 0 as x grows, 2 it stays finite */
static bool de_second(cx P2, cx P1, cx P0, cx F, cx x0, cx y0, cx d0, int far, bool time)
{
    bool cond = y0 || d0 || far;
    cx sol = 0;
    double g1 = 0, g2 = 0;                  /* how fast each half of the CF grows */
    char c[700], s[5][160];
    cx v[5] = { P2, P1, P0, F, 0 };
    (void)v; (void)s; (void)c;
    if(!c_free_of(P2, S_X) || !c_free_of(P1, S_X) || !c_free_of(P0, S_X)) return fail("Math ERROR", "The numbers in front can't have x", 1);
    cx D = sm_ex(c_sub(c_mul(P1, P1), c_times(4, c_mul(P2, P0))));
    head("Auxiliary equation");
    fw(R0 " = 0", c_add(c_add(c_mul(P2, c_powi(c_sym(12), 2)), c_mul(P1, c_sym(12))), P0));
    cx p = sm(c_div(c_neg(P1), c_mul(c_int(2), P2))), h = c_int(0);
    double dv = ev_at(D, -1, 0, -1, 0);
    bool letters = !isfinite(dv);
    cx E = c_sym(S_E), X = c_sym(S_X), A0 = c_sym(0), B0 = c_sym(1), cf, u1, u2;
    if(letters) { double lv[S_COUNT]; for(int i = 0; i < S_COUNT; i++) lv[i] = i < 26 ? 1 + 0.1 * i : NAN; dv = cas_eval(D, lv); }
    if(c_is(D, 0)) {
        fw("m = " R0 " (twice)", p);
        u1 = c_pow(E, c_mul(p, X)); u2 = c_mul(X, u1);
        cf = c_mul(c_add(A0, c_mul(B0, X)), u1);
        g1 = g2 = fval(p);
    }
    else if(dv > 0) {
        h = sm_div(c_sqrt(D), c_times(2, P2));
        cx m1 = sm(c_add(p, h)), m2 = sm(c_sub(p, h));
        fw("m = " R0 " or m = " R1, m1, m2);
        u1 = c_pow(E, c_mul(m1, X)); u2 = c_pow(E, c_mul(m2, X));
        cf = c_add(c_mul(A0, u1), c_mul(B0, u2));
        g1 = fval(m1); g2 = fval(m2);
    }
    else {
        h = sm_div(c_sqrt(c_neg(D)), c_times(2, P2));
        fw(root_txt(p, h), p, h);
        cx ex = c_pow(E, c_mul(p, X));
        u1 = c_mul(ex, c_fn(F_COS, c_mul(h, X))); u2 = c_mul(ex, c_fn(F_SIN, c_mul(h, X)));
        g1 = g2 = fval(p);
        cf = c_mul(ex, c_add(c_mul(A0, c_fn(F_COS, c_mul(h, X))), c_mul(B0, c_fn(F_SIN, c_mul(h, X)))));
    }
    if(cas_error) return fail("Math ERROR", NULL, 0);
    if(c_is(F, 0)) answer_p("General solution");
    value_mapped(c_is(F, 0) ? "     " : plab("CF "), c_rel(R_EQ, c_sym(SY), cf));
    fl(c_is(F, 0) ? "General solution:" : "Complementary function:");
    fwm("y = " R0, cf);
    de_sol = cf;
    if(time && c_is(F, 0) && !letters) {
        if(c_is(P1, 0) && dv < 0) {
            cx per = sm_div(c_times(2, Pi()), h);
            fl("No first derivative term: simple harmonic motion");
            fw("Period = " FRA("2" PIC, R0) " = " R1, h, per);
            answer_p("Simple harmonic motion");
            val_p("Period=", per);
        }
        else if(!c_is(P1, 0)) {
            char const *w = c_is(D, 0) ? "Critically damped" : dv < 0 ? "Under-damped" : "Over-damped";
            fw("Discriminant " R0, D);
            fl(c_is(D, 0) ? "0, equal roots: critically damped" : dv < 0 ? "negative, complex roots: under-damped" : "positive, two real roots: over-damped");
            answer_p(w);
        }
    }
    next_part();
    cx pi = c_int(0);
    if(!c_is(F, 0)) {
        if(letters) return fail("Math ERROR", "Letters only with 0 on the right", 3);
        cx r = cas_dsolve2(P2, P1, P0, F, S_X, SY, c_int(0), c_int(0));
        /* the particular integral: the general solution less the CF, from the engine's own lines */
        cx y = 0;
        for(int i = 0; i < cas_work_n(); i++) if(!strncmp(cas_work_label(i), "PI", 2) && cas_work_expr(i)) y = cas_work_expr(i);
        cas_work_reset();
        if(!r || cas_error || !y) return fail("Math ERROR", "No particular integral found", 3);
        pi = c_type(y) == C_REL ? c_arg(y, 1) : y;
        head("Particular integral");
        /* the trial, by the right side's shape */
        cx tc[6], g[5];                     /* one group for each kind of term */
        static int const lt[8] = { 15, 16, 17, 18, 19, 20, 21, 22 };
        cx fe = cas_expand(F), po = c_int(0);
        int nl = 0, ng = 0;
        for(int i = 0; i < (c_type(fe) == C_ADD ? c_n(fe) : 1) && ng < 4 && nl < 6; i++) {
            cx t = c_type(fe) == C_ADD ? c_arg(fe, i) : fe, b = c_int(1);
            for(int j = 0; j < (c_type(t) == C_MUL ? c_n(t) : 1); j++) { cx q = c_type(t) == C_MUL ? c_arg(t, j) : t; if(!c_free_of(q, S_X)) b = c_mul(b, q); }
            if(cas_poly(b, S_X, tc, 4) >= 0 && !cas_error) { po = c_add(po, t); continue; }
            cas_error = 0;
            if(c_type(b) == C_FN) {         /* sin and cos together, once for each angle */
                cx w = c_arg(b, 0);
                bool had = false;
                for(int j = 0; j < ng; j++) had |= c_type(g[j]) == C_ADD && !c_cmp(c_arg(c_arg(g[j], 0), c_n(c_arg(g[j], 0)) - 1), c_fn(F_COS, w));
                if(had) continue;
                g[ng++] = c_add(c_mul(c_sym(lt[nl]), c_fn(F_COS, w)), c_mul(c_sym(lt[nl + 1]), c_fn(F_SIN, w)));
                nl += 2;
            }
            else g[ng++] = c_mul(c_sym(lt[nl++]), b);
        }
        int pd = c_is(po, 0) ? -1 : cas_poly(po, S_X, tc, 4);
        cas_error = 0;
        if(pd >= 0) {
            g[ng] = c_int(0);
            for(int i = pd; i >= 0 && nl < 8; i--) g[ng] = c_add(g[ng], c_mul(c_sym(lt[nl++]), c_powi(X, i)));
            ng++;
        }
        cx tr = c_int(0);
        for(int j = 0; j < ng; j++) {       /* a shape that the CF has: times x (twice for a repeated root) */
            for(int k = 0; k < 2; k++) {
                bool in = false;
                for(int i = 0; i < (c_type(g[j]) == C_ADD ? c_n(g[j]) : 1); i++) {
                    cx t = c_type(g[j]) == C_ADD ? c_arg(g[j], i) : g[j];
                    in |= c_free_of(sm_div(t, u1), S_X) || c_free_of(sm_div(t, u2), S_X);
                    cas_error = 0;
                }
                if(!in) break;
                fl(k ? "still in the CF (a repeated root): again" : "That shape is in the CF, so times the letter:");
                g[j] = cas_expand(c_mul(X, g[j]));
            }
            tr = c_add(tr, g[j]);
        }
        fwm("Trial: y = " R0, tr);
        cx d1 = shortest(cas_diff(tr, S_X)), d2 = shortest(cas_diff(cas_expand(d1), S_X));
        fwm("y' = " R0, d1);
        fwm("y'' = " R0, d2);
        fwm("Put them in and compare: " R0 " = " R1, sm_ex(c_add(c_add(c_mul(P2, d2), c_mul(P1, d1)), c_mul(P0, tr))), F);
        cas_error = 0;
        cx pe = cas_expand(pi);
        for(int j = 0; j < nl; j++) {       /* each letter: its shape's number in the particular integral */
            cx b = cas_diff(tr, lt[j]), v = c_int(0);
            for(int i = 0; i < (c_type(pe) == C_ADD ? c_n(pe) : 1); i++) {
                cx q = sm_div(c_type(pe) == C_ADD ? c_arg(pe, i) : pe, b);
                if(q && !cas_error && c_free_of(q, S_X)) v = c_add(v, q);
                cas_error = 0;
            }
            fw(R0 " = " R1, c_sym(lt[j]), v);
        }
        fwm("gives y = " R0, pi);
        if(!near_eq(c_add(c_add(c_mul(P2, cas_diff(cas_diff(pi, S_X), S_X)), c_mul(P1, cas_diff(pi, S_X))), c_mul(P0, pi)), F, S_X)) return fail("Math ERROR", "No particular integral found", 3);
        part_head("General solution: CF+PI");
        fwm("y = " R0, c_add(cf, pi));
        answer_p("General solution");
        value_mapped("     ", c_rel(R_EQ, c_sym(SY), c_add(cf, pi)));
        de_sol = c_add(cf, pi);
        next_part();
    }
    if(cond) {
        head("Use the start values");
        cx zero = c_int(0), av = 0, bv = 0;
        if(far) {                           /* the parts that grow can't be there */
            bool k1 = g1 > 0 || (g1 == 0 && far == 1), k2 = g2 > 0 || (g2 == 0 && far == 1);
            if(k1) { fwm(far == 1 ? "As x gets large " R0 " doesn't go to 0," : "As x gets large " R0 " grows without limit,", u1); fw("so " R0 " = 0", A0); av = zero; }
            if(k2) { fwm(far == 1 ? "As x gets large " R0 " doesn't go to 0," : "As x gets large " R0 " grows without limit,", u2); fw("so " R0 " = 0", B0); bv = zero; }
        }
        cx gs = c_add(cf, pi);
        if(av) gs = cas_subst(gs, 0, av);
        if(bv) gs = cas_subst(gs, 1, bv);
        cx dg = cas_diff(gs, S_X), g0 = sm_ex(cas_subst(gs, S_X, x0)), h0 = sm_ex(cas_subst(dg, S_X, x0));
        if(av || bv) fwm("y = " R0, gs);
        if(y0) fwm("x = " R2 ", y = " R0 ": " R1 " = " R0, y0, g0, x0);
        if(d0) { fwm("y' = " R0, shortest(dg)); fwm("x = " R2 ", y' = " R0 ": " R1 " = " R0, d0, h0, x0); }
        int need = !av + !bv, have = (y0 != 0) + (d0 != 0);
        if(have < need) return fail("Missing Value", need == 2 ? "The start values: both the\nvalue and its derivative" : "One start value: y or dy/dx", y0 ? 7 : 6);
        cx e1 = y0 ? cas_expand(c_sub(g0, y0)) : 0, e2 = d0 ? cas_expand(c_sub(h0, d0)) : 0, k[2];
        if(need == 2) { if(!lin_solve(e1, e2, 0, 1, &av, &bv)) return fail("Math ERROR", "The constants can't be found", 6); }
        else if(need == 1) {
            int l = av ? 1 : 0;
            cx e = e1 ? e1 : e2;
            if(cas_poly(e, l, k, 1) != 1 || cas_error) return fail("Math ERROR", "The constants can't be found", 6);
            cx r = sm_div(c_neg(k[0]), k[1]);
            if(l) bv = r; else av = r;
        }
        fw(R2 " = " R0 ", " R3 " = " R1, av, bv, A0, B0);
        cx y = c_add(c_add(c_mul(av, u1), c_mul(bv, u2)), pi);
        part_head("The solution");
        cx yf = shortest(y);
        sol = de_sol = yf;
        fwm("y = " R0, yf);
        value_mapped(plab(""), c_rel(R_EQ, c_sym(SY), yf));
        /* two e^ terms: where it is 0 */
        cx ye = cas_expand(y), ce[2], ex[2];
        bool two = c_type(ye) == C_ADD && c_n(ye) == 2 && !letters;
        for(int i = 0; two && i < 2; i++) {
            cx t = c_arg(ye, i);
            ce[i] = c_int(1); ex[i] = c_int(0);
            for(int j = 0; j < (c_type(t) == C_MUL ? c_n(t) : 1); j++) {
                cx q = c_type(t) == C_MUL ? c_arg(t, j) : t;
                if(c_free_of(q, S_X)) ce[i] = c_mul(ce[i], q);
                else if(c_type(q) == C_POW && c_type(c_arg(q, 0)) == C_SYM && c_kind(c_arg(q, 0)) == S_E) ex[i] = c_add(ex[i], c_arg(q, 1));
                else two = false;
            }
        }
        if(two) {
            cx df = sm_ex(c_sub(ex[0], ex[1])), r = sm_div(c_neg(ce[1]), ce[0]), m = cas_diff(df, S_X);
            if(!cas_error && c_free_of(m, S_X) && !c_is(m, 0) && fval(r) > 0) {
                if(fval(m) < 0) { m = sm(c_neg(m)); r = sm_div(c_int(1), r); df = sm(c_neg(df)); }
                cx z = sm_div(sm(c_fn(F_LN, r)), m);
                part_head("Where y is 0");
                fwm(R0 " = 0", yf);
                fwm("e" SUP(R0) " = " R1, df, r);
                fwm("x = " R0, z);
                value_mapped(plab("y=0 when "), c_rel(R_EQ, c_sym(S_X), z));
            }
            cas_error = 0;
        }
        if(dv < 0 && c_is(P1, 0) && c_is(F, 0) && !letters) {
            cx am = sm(c_sqrt(sm_ex(c_add(c_mul(av, av), c_mul(bv, bv)))));
            fw("Amplitude = " RT("A" SQ "+B" SQ) " = " R0, am);
            val_p("Amplitude=", am);
        }
    }
    if(!c_is(F, 0) && time && fval(p) < 0) {
        fl("In the long term the e^ terms go to 0, leaving");
        fwm("y = " R0, pi);
        value_mapped(plab("Long term "), c_rel(R_EQ, c_sym(SY), pi));
        cx fe = pi;                         /* its period */
        while(c_type(fe) == C_ADD || c_type(fe) == C_MUL) fe = c_arg(fe, c_n(fe) - 1);
        if(c_type(fe) == C_FN && (c_kind(fe) == F_SIN || c_kind(fe) == F_COS)) {
            cx w = cas_diff(c_arg(fe, 0), S_X), per = sm_div(c_times(2, Pi()), w);
            fl("which is simple harmonic motion");
            fw("Period = " FRA("2" PIC, R0) " = " R1, w, per);
            val_p("Its period=", per);
        }
    }
    if(sol) de_value(sol);
    return !cas_error || fail("Math ERROR", NULL, -1);
}
static bool t_fde(A, uint8_t const *ch)
{
    int k = ch[0] < 12 ? ch[0] : 0;
    char const *dl = de_letter(k, false), *il = de_letter(k, true);
    int ds = de_sym(dl), is = de_sym(il);
    bool ok = true;
    cx v[8];
    for(int i = 1; i <= 7; i++) {
        v[i] = a[i][0] ? parse(a[i], i, &ok) : 0;
        if(!ok) return false;
        if(v[i] && il[0] == 'x') v[i] = cas_subst(v[i], 23, c_sym(S_X));       /* ALPHA X means x */
        if(v[i]) v[i] = cas_subst(cas_subst(v[i], ds == S_X ? 23 : ds, c_sym(SY)), is, c_sym(S_X));
    }
    map_dep = dl; map_ind = il;
    cx P2 = v[1] ? v[1] : c_int(0), P1 = v[2] ? v[2] : c_int(v[1] ? 0 : 1), P0 = v[3] ? v[3] : c_int(0), F = v[4] ? v[4] : c_int(0);
    if(!v[1] && !v[2] && !v[3]) return fail("Missing Value", "The numbers or functions in\nfront of each term", 2);
    for(int i = 1; i <= 4; i++) if(v[i] && !c_free_of(v[i], SY)) return fail("Syntax ERROR", "Leave the changing letter out:\nonly what is in front of it", i);
    int far = ch[8] < 3 ? ch[8] : 0;
    de_when = a[9][0] ? parse(a[9], 9, &ok) : 0;
    if(de_when && ok && !isfinite(fval(de_when))) return fail("Syntax ERROR", "Value at: a number", 9);
    if(!ok) return false;
    if(de_when && !v[5]) return fail("Missing Value", "The start values come first", 5);
    bool res;
    if(c_is(P2, 0) && !v[5] != !v[6]) return fail("Missing Value", "Fill in both start values, or neither", v[5] ? 6 : 5);
    if(!c_is(P2, 0)) {
        if((v[6] || v[7]) && !v[5]) return fail("Missing Value", "The start values: where they are", 5);
        res = de_second(P2, P1, P0, F, v[5] ? v[5] : c_int(0), v[6], v[7], far, il[0] == 't');
    }
    else res = de_first(P1, P0, F, v[5], v[6], v[5] != 0, il[0] == 't');
    map_dep = NULL;
    return res;
}

/* two linked equations: dx/dt = px + qy + f, dy/dt = rx + sy + g (numbers or letters) */
static bool t_fsys(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), g = fparse(a[1], 1, &ok, false), X = c_sym(S_X), Y = c_sym(SY), T = c_sym(19), E = c_sym(S_E);
    if(!ok) return false;
    cx p = cas_diff(f, S_X), q = cas_diff(f, SY), r = cas_diff(g, S_X), s = cas_diff(g, SY);
    cx f0 = sm(cas_subst(cas_subst(f, S_X, c_int(0)), SY, c_int(0))), g0 = sm(cas_subst(cas_subst(g, S_X, c_int(0)), SY, c_int(0)));
    cx all[4] = { p, q, r, s };
    for(int i = 0; i < 4; i++) if(cas_error || !c_free_of(all[i], S_X) || !c_free_of(all[i], SY) || !c_free_of(all[i], 19)) return fail("Math ERROR", "Each: numbers times x and y", i / 2);
    bool kons = !c_is(f0, 0) || !c_is(g0, 0);    /* numbers on their own: a constant particular integral */
    if(!c_free_of(f0, 19) || !c_free_of(g0, 19)) return fail("Math ERROR", "Only x, y and numbers", c_free_of(f0, 19) ? 1 : 0);
    if(c_is(q, 0)) return fail("Math ERROR", "dx/dt needs a term in y", 0);
    if(!a[2][0] != !a[3][0]) return fail("Missing Value", "Fill in both start values, or neither", a[2][0] ? 3 : 2);
    head("One equation in x");
    fw("dx/dt = " R0 ". Differentiate:", f);
    {
        cx lr[2];
        char lt[110];
        snprintf(lt, sizeof lt, "x'' = %s", lin_txt((cx const[]){ p, q }, (char const *const[]){ "x'", "y'" }, 2, lr));
        fw(lt, lr[0], lr[1]);
    }
    fw("Put in y' = " R0 ":", g);
    fw(minus(q) ? "x'' = " R0 "x'-" R1 "(" R2 ")" : "x'' = " R0 "x'+" R1 "(" R2 ")", p, minus(q) ? sm(c_neg(q)) : q, g);
    cx y_of = c_add(c_mul(p, X), f0);
    if(kons) fw("From the first: y = " FRA("x'-(" R0 ")", R1), y_of, q); else fw("From the first: y = " FRA("x'-" R0 "x", R1), p, q);
    cx tr = sm_ex(c_add(p, s)), dt = sm_ex(c_sub(c_mul(p, s), c_mul(q, r)));
    {
        cx lc[3] = { c_int(1), sm(c_neg(tr)), dt }, lr[3];
        char lt[110];
        snprintf(lt, sizeof lt, "so %s = \x06" "3", lin_txt(lc, (char const *const[]){ "x''", "x'", "x" }, 3, lr));
        fw(lt, lr[0], lr[1], lr[2], sm(cas_expand(c_sub(c_mul(q, g0), c_mul(s, f0)))));
    }
    cx xc = c_int(0), yc = xc;
    if(kons) {
        if(cas_error || c_is(dt, 0)) return fail("Math ERROR", "These numbers don't settle:\nno constant solution", 0);
        xc = sm(c_div(cas_expand(c_sub(c_mul(q, g0), c_mul(s, f0))), dt));
        yc = sm(c_div(cas_expand(c_neg(c_add(c_mul(p, xc), f0))), q));
    }
    part_head("Auxiliary equation");
    cx M = c_sym(12), D = sm_ex(c_sub(c_mul(tr, tr), c_times(4, dt)));
    fw(R0 " = 0", c_add(c_sub(c_mul(M, M), c_mul(tr, M)), dt));
    double lv[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) lv[i] = i < 26 ? 1 + 0.1 * i : NAN;
    lv[S_PI] = M_PI; lv[S_E] = M_E;
    double dv = cas_eval(D, lv);
    if(!isfinite(dv)) return fail("Math ERROR", NULL, 0);
    cx h = sm_div(c_sqrt(dv < 0 ? c_neg(D) : D), c_int(2)), m0 = sm_div(tr, c_int(2)), A0 = c_sym(0), B0 = c_sym(1);
    cx nq = 0;                              /* a surd of letters: n for it, as the question does */
    if(!c_free_of(h, fletter(h, -1) < 0 ? 0 : fletter(h, -1)) && c_type(h) != C_SYM && fletter(h, -1) >= 0) { nq = h; h = c_sym(13); fw("Let n = " R0, nq); }
    if(!c_free_of(f, 0) || !c_free_of(g, 0) || !c_free_of(f, 1) || !c_free_of(g, 1)) { A0 = c_sym(15); B0 = c_sym(16); }     /* the letters a, b are taken */
    cx u1, u2;
    if(c_is(D, 0)) { fw("m = " R0 " (twice)", m0); u1 = c_pow(E, c_mul(m0, T)); u2 = c_mul(T, u1); }
    else if(dv > 0) {
        cx m1 = sm(c_add(m0, h)), m2 = sm(c_sub(m0, h));
        fw("m = " R0 " or m = " R1, m1, m2);
        u1 = c_pow(E, c_mul(m1, T)); u2 = c_pow(E, c_mul(m2, T));
    }
    else { fw(root_txt(m0, h), m0, h); cx e = c_pow(E, c_mul(m0, T)); u1 = c_mul(e, c_fn(F_COS, c_mul(h, T))); u2 = c_mul(e, c_fn(F_SIN, c_mul(h, T))); }
    cx gx = c_add(c_mul(A0, u1), c_mul(B0, u2));
    if(kons) {
        fw("Complementary function: x = " R0, gx);
        fw("Particular integral: x is a number, x'=x''=0: x = " R0, xc);
        gx = c_add(gx, xc);
    }
    fw("x = " R0, gx);
    val_p("x=", gx);
    if(nq) fa(plab("where n="), R0, nq);
    if(c_kind(A0) == 15) fl("(P and Q are the arbitrary constants, your A and B)");
    part_head("Then y");
    cx dx = cas_diff(gx, 19), y1 = sm_div(cas_expand(c_sub(cas_diff(u1, 19), c_mul(p, u1))), q), y2 = sm_div(cas_expand(c_sub(cas_diff(u2, 19), c_mul(p, u2))), q);
    cx gy = c_add(c_mul(A0, y1), c_mul(B0, y2));
    fw("x' = " R0, dx);
    if(kons) { gy = c_add(gy, yc); fw("y = " FRA("x'-(" R0 ")", R1), y_of, q); }
    else fw("y = " FRA("x'-" R0 "x", R1), p, q);
    fw("= " R0, gy);
    val_p("y=", gy);
    next_part();
    if(!a[2][0]) return !cas_error || fail("Math ERROR", NULL, 0);
    cx x0 = fparse(a[2], 2, &ok, false), y0 = fparse(a[3], 3, &ok, false), av, bv;
    if(!ok) return false;
    head("Start values, t=0");
    cx ex = sm_ex(cas_subst(gx, 19, c_int(0))), ey = sm_ex(cas_subst(gy, 19, c_int(0)));
    fw("x = " R0 ": " R1 " = " R0, x0, ex);
    fw("y = " R0 ": " R1 " = " R0, y0, ey);
    if(!lin_solve(c_sub(ex, x0), c_sub(ey, y0), c_kind(A0), c_kind(B0), &av, &bv)) return fail("Math ERROR", "The constants can't be found", 2);
    fw(R2 " = " R0 ", " R3 " = " R1, av, bv, A0, B0);
    cx sx = c_add(c_mul(av, u1), c_mul(bv, u2)), sy = c_add(cas_expand(c_mul(av, y1)), cas_expand(c_mul(bv, y2)));
    if(kons) { sx = c_add(sx, xc); sy = c_add(sy, yc); }
    fw("x = " R0, sx);
    fw("y = " R0, sy);
    val_p("x=", sx);
    val_p("y=", sy);
    next_part();
    double dva = ev_at(av, -1, 0, -1, 0), dvb = ev_at(bv, -1, 0, -1, 0);
    if(!isfinite(dva) || !isfinite(dvb) || cas_error) {
        if(!cas_error && dv > 0) {          /* letters for the start: when the growing term goes */
            head("When neither takes over");
            cx av0 = sm_div(cas_expand(c_sub(c_mul(y2, x0), c_mul(y0, u2))), c_int(1));
            (void)av0;
            fw("The growing term goes when its number is 0: " R0 " = 0", av);
            fa(plab("Neither takes over when "), R0 " = 0", av);
            if(isfinite(fval(c_sub(m0, h))) && fval(c_sub(m0, h)) < 0) { fl("Then only the other term is left, and it goes to 0:"); fw("x = " R0 ", y = " R1, c_mul(B0, u2), c_mul(B0, y2)); fl("both numbers go to 0 (both die out)"); answer_p("Then both go to 0"); }
        }
        cas_error = 0;
        return true;
    }
    if(a[4][0]) {
        cx t0 = fparse(a[4], 4, &ok, false);
        if(ok && !isfinite(fval(t0))) return fail("Syntax ERROR", "Values at t: a number", 4);
        if(!ok) return false;
        head("At that time");
        double x1 = fval(cas_subst(sx, 19, t0)), y3 = fval(cas_subst(sy, 19, t0));
        char b[64];
        snprintf(b, sizeof b, "t = " R0 ": x = %s", dtx(x1)); fw(b, t0);
        snprintf(b, sizeof b, "y = %s", dtx(y3)); fl(b);
        val_p("x=", c_flt(x1)); val_p("y=", c_flt(y3));
        next_part();
    }
    if(kons) {                              /* where each first gets to 0: tried in small steps */
        head("Do they reach 0?");
        char b[80];
        for(int i = 0; i < 2; i++) {
            cx e = i ? sy : sx;
            double t = 0, w = 0, v0 = lev(e, 19, 1e-6);
            for(t = 0.02; t < 60; t += 0.02) if((w = lev(e, 19, t)) * v0 <= 0 || !isfinite(w)) break;
            if(t >= 60 || !isfinite(w)) { fl(i ? "y does not reach 0" : "x does not reach 0"); answer_text(plab(i ? "y does not reach 0" : "x does not reach 0")); continue; }
            double l = t - 0.02, h1 = t;
            for(int j = 0; j < 40; j++) { double c1 = (l + h1) / 2; if(lev(e, 19, c1) * v0 > 0) l = c1; else h1 = c1; }
            snprintf(b, sizeof b, "%c = 0 when t = %s", i ? 'y' : 'x', dtx(l)); fl(b); answer_text(plab(b));
        }
        fl("(after that the model no longer fits)");
        return !cas_error || fail("Math ERROR", NULL, 0);
    }
    if(dv > 0) {
        /* K1 e^(m1 t) + K2 e^(m2 t) = 0: e^((m1-m2)t) = -K2/K1 */
        cx k1[3], k2[3];
        cx yk1 = sm_div(cas_subst(y1, 19, c_int(0)), c_int(1)), yk2 = sm(cas_subst(y2, 19, c_int(0)));
        k1[0] = sm(c_sub(av, cas_expand(c_mul(av, yk1)))); k2[0] = sm(c_sub(bv, cas_expand(c_mul(bv, yk2))));
        k1[1] = av; k2[1] = bv;
        k1[2] = sm_ex(c_mul(av, yk1)); k2[2] = sm_ex(c_mul(bv, yk2));
        static char const *const hd[3] = { "When x and y are equal", "Does x reach 0?", "Does y reach 0?" };
        static char const *const an[3] = { "Equal at t=", "x=0 at t=", "y=0 at t=" };
        static char const *const no[3] = { "Never equal", "x never reaches 0", "y never reaches 0" };
        cx dm = sm(c_times(2, h));
        for(int i = 0; i < 3; i++) {
            head(hd[i]);
            if(!i) {
                fw(R0 " = " R1, sx, sy);
                cx l = k1[0], rr = sm(c_neg(k2[0]));
                if(fval(l) < 0) { l = sm(c_neg(l)); rr = sm(c_neg(rr)); }
                fw("Collect: " R0 "e" SUP(R1) " = " R2 "e" SUP(R3), l, c_mul(sm(c_add(m0, h)), T), rr, c_mul(sm(c_sub(m0, h)), T));
            }
            else fw(R0 " = 0", i == 1 ? sx : sy);
            if(c_is(k1[i], 0)) { fl("One term only: never 0"); answer_p(no[i]); next_part(); continue; }
            cx rt = sm(c_neg(c_div(k2[i], k1[i])));
            double rv = fval(rt);
            fw("e" SUP(R0) " = " R1, c_mul(dm, T), rt);
            if(!(rv > 0)) { fl(rv < 0 ? "e^ is never negative: no solution" : "e^ is never 0: no solution"); answer_p(no[i]); next_part(); continue; }
            cx tv = c_div(c_fn(F_LN, rt), dm);
            double tn = fval(tv);
            fw(R0 "t = ln(" R1 ")", dm, rt);
            char b[64];
            snprintf(b, sizeof b, "t = " R0 " = %s", dtx(tn));
            fw(b, tv);
            if(tn < -1e-9) { fl("Before t=0: not after the start"); answer_p(no[i]); }
            else val_p(an[i], c_flt(tn));
            next_part();
        }
    }
    (void)X; (void)Y;
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Integrals with a square root, mean values, volumes ------------------------------------

/* the integral of 1/sqrt(Q) or 1/Q (Q a quadratic) by completing the square; F, with its lines */
static cx quad_int(cx Q, bool root, int s, cx k, bool show)     /* (a letter counts as positive) */
{
    cx c[3], X = c_sym(s);
    if(cas_poly(Q, s, c, 2) != 2) { cas_error = 0; return 0; }
    cx av = c[2], p = sm_div(c[1], c_times(2, av)), q = sm(c_sub(c[0], c_mul(av, c_mul(p, p))));
    double A1 = lev(av, -1, 0), q1 = lev(q, -1, 0);
    if(!isfinite(A1) || !isfinite(q1) || fabs(q1) < 1e-12) return 0;
    cx u = c_add(X, p), aa = A1 < 0 ? sm(c_neg(av)) : av;
    cx a2 = sm_div(q1 < 0 ? c_neg(q) : q, aa), al = pos_roots(sm(c_sqrt(a2))), ra = pos_roots(sm(c_sqrt(aa))), F;
    if(show && !cas_error) { cas_work_reset(); cas_square_rows(Q, av, u, q, root); take(); }
    if(root) {
        if(A1 < 0 && q1 > 0) {
            F = c_div(c_fn(F_ASIN, c_div(u, al)), ra);
        }
        else if(A1 > 0 && q1 > 0) {
            F = c_div(c_fn(F_ASINH, sm_div(u, al)), ra);
        }
        else if(A1 > 0) {
            F = c_div(c_fn(F_ACOSH, sm_div(u, al)), ra);
        }
        else return 0;
    }
    else {
        if((A1 < 0) == (q1 < 0)) {
            F = c_mul(c_div(c_int(1), c_mul(av, al)), c_fn(F_ATAN, sm_div(u, al)));
        }
        else return 0;                      /* two real factors: partial fractions do it */
    }
    F = c_mul(k, F);
    if(show) fw("Integral = " R0, F);
    return cas_error ? 0 : F;
}
/* f as k/sqrt(Q), k/Q, or (polynomial)/sqrt(Q) or times sqrt(Q) */
static cx root_int(cx f, int s, bool show)
{
    cx k = c_int(1), Q = 0, ot = c_int(1);
    int64_t p, q;
    int sg = 0;
    bool half = false;
    for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) {
        cx t = c_type(f) == C_MUL ? c_arg(f, i) : f;
        if(c_free_of(t, s)) { k = c_mul(k, t); continue; }
        if(c_type(t) == C_POW && c_rational(c_arg(t, 1), &p, &q) && !Q && ((q == 2 && (p == 1 || p == -1)) || (q == 1 && p == -1))) {
            cx c[3];
            if(cas_poly(c_arg(t, 0), s, c, 2) == 2 && !cas_error) { Q = c_arg(t, 0); half = q == 2; sg = (int)p; continue; }
            cas_error = 0;
        }
        ot = c_mul(ot, t);
    }
    if(!Q) return 0;
    if(c_free_of(ot, s) && sg == -1) return quad_int(Q, half, s, c_mul(k, ot), show);
    if(!half) return 0;
    /* N/sqrt(Q) = d/dx((..)sqrt(Q)) + K/sqrt(Q), the top a polynomial up to degree 2 (times sqrt(Q): Q/sqrt(Q)) */
    cx N = cas_expand(c_mul(ot, sg == 1 ? Q : c_int(1))), n[4], c[3];
    int dn = cas_poly(N, s, n, 3);
    if(dn < 1 || dn > 2 || cas_error) { cas_error = 0; return 0; }
    cas_poly(Q, s, c, 2);
    if(dn == 1) n[2] = c_int(0);
    /* (lx + m) sqrt(Q): derivative (l Q + (lx+m)(2 c2 x + c1)/2)/sqrt(Q) */
    cx l = sm_div(n[2], c_times(2, c[2]));
    cx m = sm_div(c_sub(n[1], c_mul(c_rat(3, 2), c_mul(l, c[1]))), c[2]);
    cx K1 = sm_ex(c_sub(n[0], c_add(c_mul(l, c[0]), c_div(c_mul(m, c[1]), c_int(2)))));
    cx P = c_add(c_mul(l, c_sym(s)), m), r = c_sqrt(Q), F = c_mul(c_mul(k, P), r);
    if(show) {
        fw("Write " R0 "\xb9" RT(R1), N, Q);
        fw("as the derivative of (" R0 ")" RT(R1), P, Q);
        fw("(by parts, or a substitution) plus " FRA(R0, RT(R1)), K1, Q);
    }
    if(!c_is(K1, 0)) { cx g = quad_int(Q, true, s, c_mul(k, K1), show); if(!g) return 0; F = c_add(F, g); }
    if(show) fw("Integral = " R0, F);
    return cas_error ? 0 : F;
}
/* arsinh, arcosh of a number as a logarithm */
static cx inv_logs(cx e)
{
    if(!e || cas_error) return e;
    if(c_type(e) == C_ADD || c_type(e) == C_MUL) {
        cx r = c_int(c_type(e) == C_ADD ? 0 : 1);
        for(int i = 0; i < c_n(e); i++) r = c_type(e) == C_ADD ? c_add(r, inv_logs(c_arg(e, i))) : c_mul(r, inv_logs(c_arg(e, i)));
        return r;
    }
    if(c_type(e) != C_FN || !isfinite(fval(c_arg(e, 0)))) return e;
    cx u = c_arg(e, 0), one = c_int(1);
    if(c_kind(e) == F_ASINH || c_kind(e) == F_ACOSH) {
        if(c_kind(e) == F_ASINH && fval(u) < 0) return c_neg(c_fn(F_LN, sm(c_add(sm(c_neg(u)), sm(c_sqrt(sm(c_add(c_mul(u, u), one))))))));
        cx v = sm_ex(c_mul(u, u));
        return c_fn(F_LN, sm(c_add(u, sm(c_sqrt(sm(c_kind(e) == F_ASINH ? c_add(v, one) : c_sub(v, one)))))));
    }
    if(c_kind(e) == F_ATANH) return c_mul(c_rat(1, 2), c_fn(F_LN, sm_div(c_add(one, u), c_sub(one, u))));
    return e;
}
/* e at s = v, any letters in it given values */
static double lev(cx e, int s, double v)
{
    double x[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) x[i] = i < 26 ? 1 + 0.07 * i : NAN;
    x[S_PI] = M_PI; x[S_E] = M_E;
    if(s >= 0) x[s] = v;
    return cas_eval(e, x);
}
static double simpson(cx f, int s, double a0, double b0)
{
    /* three points in each strip (Gauss): an end with no value is left out. (2000 midpoints took the calculator over a second,
       and the reduction formula asks five times) */
    int n = 160;
    double t = 0, h = (b0 - a0) / n, d = .3872983346207417 * h;
    for(int i = 0; i < n; i++) {
        double m = a0 + (i + .5) * h;
        t += 5 * (lev(f, s, m - d) + lev(f, s, m + d)) + 8 * lev(f, s, m);
    }
    return t * h / 18;
}
/* the value given, R = k: the letter in it (none: a check) */
static bool given_value(char const *t, int f, cx R)
{
    bool ok = true;
    if(!t[0]) return true;
    cx g = fparse(t, f, &ok, false);
    if(!ok) return false;
    int l = fletter(R, -1);
    if(l < 0) return fail("Math ERROR", "No letter to find: leave\nIts value empty", f);
    part_head("Equal to the value given");
    fw(R0 " = " R1, R, g);
    cx so = cas_solve(c_rel(R_EQ, R, g), l);
    cas_work_reset();
    if(!so || cas_error) { cas_error = 0; return fail("Math ERROR", "The letter can't be found exactly", f); }
    int n = c_type(so) == C_LIST ? c_n(so) : 1;
    for(int i = 0; i < n; i++) {
        cx v = c_type(so) == C_LIST ? c_arg(so, i) : so;
        if(!c_free_of(v, S_I)) continue;
        fw(R0 " = " R1, c_sym(l), v);
        fa(plab(""), R0 " = " R1, c_sym(l), v);
    }
    return true;
}
static bool t_fint(A, uint8_t const *ch)
{
    bool ok = true;
    int want = ch[0];
    cx f = fparse(a[1], 1, &ok, false), lo = a[2][0] ? fparse(a[2], 2, &ok, false) : 0, hi = a[3][0] ? fparse(a[3], 3, &ok, false) : 0;
    if(!ok) return false;
    int s = want == 4 && !c_free_of(f, SY) ? SY : !c_free_of(f, S_X) ? S_X : cas_main_symbol(f);
    if(s < 0) s = S_X;
    if(want && (!lo || !hi)) return fail("Missing Value", "From and To", lo ? 3 : 2);
    cx g = f, yx = 0;
    if(want == 4 && s == S_X && !c_free_of(f, S_X)) {     /* typed as y=f(x): x in terms of y first */
        cx so = cas_solve(c_rel(R_EQ, c_sym(SY), f), S_X);
        cas_work_reset();
        double m = (lev(lo, -1, 0) + lev(hi, -1, 0)) / 2, best = 1e99;
        int n = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
        for(int i = 0; i < n; i++) {
            cx v = c_type(so) == C_LIST ? c_arg(so, i) : so;
            double xv = lev(v, SY, m);
            if(isfinite(xv) && (fabs(xv) < best - 1e-9 || (xv > 0 && fabs(xv) < best + 1e-9))) { best = fabs(xv); yx = v; }
        }
        cas_error = 0;
        if(!yx) return fail("Math ERROR", "Type x in terms of Y: x=...", 1);
        yx = cas_together(yx);
        s = SY;
    }
    if(want) {
        head(want == 1 ? "Mean value" : want == 2 ? "RMS value" : "Volume of revolution");
        if(want == 1) fl("Mean = (1/(b-a))\xe6\xbb" "f(x)dx");
        if(want == 2) fl("Mean of f" SQ " = (1/(b-a))\xe6\xbb" "f(x)" SQ "dx, then its root");
        if(want >= 3) {
            fl(want == 3 ? "Why: cut it into thin discs across the x-axis, each " "\xe6\x43" "x thick" : "Why: cut it into thin discs across the y-axis, each " "\xe6\x43" "y thick");
            fl(want == 3 ? "A disc has radius y: its volume is " PIC "y" SQ "\xe6\x43" "x" : "A disc has radius x: its volume is " PIC "x" SQ "\xe6\x43" "y");
            fl("V is about the sum of the discs from a to b");
            fl("As the thickness goes to 0 the sum becomes the integral:");
        }
        if(want == 3) fl("V = " PIC "\xe6\xbb" "y" SQ "dx");
        if(want == 4) fl("V = " PIC "\xe6\xbb" "x" SQ "dy");
        if(yx) { fw("y = " R0 ", so x = " R1, f, yx); fl("From and To are values of y"); f = yx; }
        if(want >= 2) { g = cas_expand(c_mul(f, f)); cx g2 = sm(g); if(g2 && !cas_error) g = g2; cas_error = 0; fw("Squared: " R0, g); }
        next_part();
    }
    cx F = root_int(g, s, false);
    bool own = F && !cas_error;
    cas_error = 0;
    char c[700];
    head("Integrate");
    if(own) F = root_int(g, s, true);
    else {
        /* a double angle first for sin², cos² ; the CAS's own method lines otherwise */
        F = 0;
        if(c_type(g) == C_FN && (c_kind(g) == F_ASIN || c_kind(g) == F_ACOS || c_kind(g) == F_ATAN || c_kind(g) == F_ASINH || c_kind(g) == F_ACOSH)) {
            cx X = c_sym(s), u = g, dv = sm(cas_diff(g, s));
            fl("By parts, with 1 as the other part:");
            fw("u = " R0 ", v' = 1", u);
            fw("u' = " R0 ", v = " R1, dv, X);
            cx r = c_mul(X, dv), R1i = root_int(r, s, false);
            cas_error = 0;
            if(!R1i) { R1i = cas_integrate(r, s); cas_error = 0; cas_work_reset(); }
            if(!R1i) return fail("Math ERROR", "No exact integral found", 1);
            fw("= " R0 "-\xe6\xbb" "(" R1 ")d" R2, c_mul(X, u), r, X);
            F = c_sub(c_mul(X, u), R1i);
            fw("= " R0, F);
        }
        else {
            F = cas_integrate(g, s);
            if(!F || cas_error) { cas_error = 0; cas_work_reset(); F = integ(g, s); }
            if(!F || cas_error) { cas_error = 0; return fail("Math ERROR", "No exact integral found", 1); }
            take();
            fw("Integral = " R0, F);
        }
        (void)c;
    }
    if(!F) return fail("Math ERROR", "No exact integral found", 1);
    /* its derivative is the function */
    if(!near_eq(cas_diff(F, s), g, s)) {
        bool good = false;                  /* (the test points may lie outside where it is defined) */
        double L = lo ? lev(lo, -1, 0) : 1, H = hi ? lev(hi, -1, 0) : L + 1;
        for(int i = 1; i <= 3; i++) { double x = L + (H - L) * i / 4.3, h = 1e-5, d = (lev(F, s, x + h) - lev(F, s, x - h)) / (2 * h), v = lev(g, s, x); if(!isfinite(d) || !isfinite(v)) continue; if(fabs(d - v) > 1e-4 * (1 + fabs(v))) { good = false; break; } good = true; }
        cas_error = 0;
        if(!good) return fail("Math ERROR", "No exact integral found", 1);
    }
    if(!lo) { fa(plab("Integral="), R0 "+c", F); return true; }
    next_part();
    cx f1, f0 = sm(cas_subst(F, s, lo)), v;
    head("Put in the limits");
    bool im_lo = !isfinite(lev(g, s, lev(lo, -1, 0)));
    if(im_lo && (cas_error || !isfinite(lev(f0, -1, 0)))) {        /* x ln x-x at 0: its limit, 0 */
        cas_error = 0;
        double w = lev(F, s, lev(lo, -1, 0) + 1e-11);
        cx lm = isfinite(w) ? fangle(fabs(w) < 1e-8 ? 0 : w) : 0;
        f0 = lm && c_type(lm) != C_FLT ? lm : c_flt(w);
    }
    bool im_hi = hi && !isfinite(lev(g, s, lev(hi, -1, 0)));
    if(!hi) {
        int st = 0;
        cx lm = cas_limit_inf(F, s, 1, &st);
        cas_work_reset();
        fl("Improper: the top limit is infinite");
        fw("Integral from " R0 " to t: " R1 "-(" R2 ")", lo, cas_subst(F, s, c_sym(19)), f0);
        double big = lev(F, s, 1e7), big2 = lev(F, s, 1e9);
        if(cas_error || !lm || st) {
            cas_error = 0;
            if(!isfinite(big2) || fabs(big2 - big) > 1e-3) { fl("As t gets large this has no limit"); answer_p("It has no finite value"); return true; }
            lm = fangle(big2);
            if(c_type(lm) == C_FLT) lm = c_flt(big2);
        }
        fw("As t gets large the first part goes to " R0, lm);
        f1 = lm;
    }
    else {
        f1 = sm(cas_subst(F, s, hi));
        if(im_lo || im_hi) {
            cx bad = im_lo ? lo : hi, t = c_sym(c_free_of(F, 0) ? 0 : 19);
            fw("Improper: the function has no value at " R0 " = " R1, c_sym(s), bad);
            double e = 1e-9, w = lev(F, s, im_lo ? lev(lo, -1, 0) + e : lev(hi, -1, 0) - e), w2 = lev(F, s, im_lo ? lev(lo, -1, 0) + 1e-5 : lev(hi, -1, 0) - 1e-5);
            if(!isfinite(w) || fabs(w - w2) > 0.05 * (1 + fabs(w2))) { fl("The integral has no limit there"); answer_p("It has no finite value"); cas_error = 0; return true; }
            fw("so stop at " R0 " = " R1 ", then let " R1 "\xe6\x91" R2 ":", c_sym(s), t, bad);
            if(im_lo) fw("Integral from " R0 " to " R1 " = " R2 "-(" R3 ")", t, hi, f1, cas_subst(F, s, t));
            else fw("Integral from " R0 " to " R1 " = " R2 "-(" R3 ")", lo, t, cas_subst(F, s, t), f0);
            fw("As " R0 "\xe6\x91" R1 ", " R2 " \xe6\x91 " R3, t, bad, cas_subst(F, s, t), im_lo ? f0 : f1);
        }
    }
    if(cas_error) { cas_error = 0; return fail("Math ERROR", "It has no value at a limit", 2); }
    cx e1 = inv_logs(f1), e0 = inv_logs(f0);
    if(hi) fw("At " R0 ": " R1, hi, f1); else fw("At the top limit: " R0, f1);
    if(c_cmp(e1, f1)) fw("= " R0 " as a logarithm", e1);
    fw("At " R0 ": " R1, lo, f0);
    if(c_cmp(e0, f0)) fw("= " R0 " as a logarithm", e0);
    v = c_is(e0, 0) ? sm(e1) : cas_tidy(cas_expand(c_sub(e1, e0)));
    cx lc = c_is(e0, 0) ? 0 : cas_logcombine(v);
    if(cas_error) { cas_error = 0; lc = 0; }
    if(lc && c_cmp(lc, v)) { char t1[400], t2[400]; if(cas_text(lc, t1, sizeof t1) > 0 && cas_text(v, t2, sizeof t2) > 0 && strlen(t1) < strlen(t2)) v = lc; }
    fw("Take away: " R0, v);
    double got = lev(v, -1, 0);
    if(hi && isfinite(got)) {
        double nm = simpson(g, s, lev(lo, -1, 0), lev(hi, -1, 0));
        if(isfinite(nm) && fabs(nm - got) > ((im_lo || im_hi) ? 0.05 : 1e-3) * (1 + fabs(nm))) return fail("Math ERROR", "The function breaks between the limits", 2);
    }
    if(!want) {
        val_p("Integral=", v);
        if(c_type(v) == C_ADD && c_n(v) == 2) for(int i = 0; i < 2; i++) {  /* 2+3 ln 3 = 2+ln 27, the form p+ln q */
            cx t = c_arg(v, i);
            int64_t k, m;
            if(c_type(t) != C_MUL || c_n(t) != 2 || c_type(c_arg(t, 1)) != C_FN || c_kind(c_arg(t, 1)) != F_LN) continue;
            if(!c_integer(c_arg(t, 0), &k) || k < 2 || !c_integer(c_arg(c_arg(t, 1), 0), &m) || k * log((double)m) > log(1e6)) continue;
            char b[48];                     /* (as text: the CAS would write ln 27 as 3 ln 3) */
            long long w = llround(pow((double)m, (double)k));
            snprintf(b, sizeof b, "In one: " R0 " = ln(%lld)", w);
            fw(b, t);
            snprintf(b, sizeof b, R0 "+ln(%lld)", w);
            fw(b, c_arg(v, 1 - i));
            fa("or ", b, c_arg(v, 1 - i));
        }
        return given_value(a[4], 4, v) && (!cas_error || fail("Math ERROR", NULL, 1));
    }
    val_p("Integral=", v);
    next_part();
    cx w = sm(c_sub(hi, lo));
    if(want <= 2) {
        head(want == 1 ? "Divide by b-a" : "Divide by b-a, then the root");
        cx m = sm_div(v, w);
        fw("b-a = " R0 "-" R1 " = " R2, hi, lo, w);
        fw("Mean = " R0 "\xb9" R1 " = " R2, v, w, m);
        if(want == 1) { val_p("Mean value=", m); if(!given_value(a[4], 4, m)) return false; }
        else { cx r = pos_roots(sm(c_sqrt(m))); fw("RMS = " RT(R0) " = " R1, m, r); val_p("RMS=", r); }
    }
    else {
        head("Times " PIC);
        cx m = sm_ex(c_mul(Pi(), v));
        fw("V = " R0, c_mul(Pi(), v));
        val_p("Volume=", c_mul(Pi(), v));
        if(!given_value(a[4], 4, m)) return false;
    }
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- de Moivre -----------------------------------------------------------------------------

static int64_t choose(int n, int k) { int64_t r = 1; for(int i = 1; i <= k; i++) r = r * (n - k + i) / i; return r; }
/* sin^m cos^n in multiple angles (z = cos t + i sin t), or sin nt, cos nt, tan nt in powers */
/* cos n theta = k once it is a polynomial in c = cos theta: its roots, and which come twice */
static bool dm_solve(cx e, cx o, cx k, int N, bool cs)
{
    double kv = fval(k), th[12], x[12];
    if(!isfinite(kv) || fabs(kv) > 1) return fail("Math ERROR", "After =: a number from -1 to 1", 0);
    int n = 0, tw[12] = { 0 };
    char b[90];
    next_part();
    head("Solve the equation");
    cx P = whole_poly(sm(cas_expand(c_sub(e, k))), c_kind(o)), F = cas_factor(P);
    snprintf(b, sizeof b, "%s %d" THETA " = " R0 " makes it", cs ? "cos" : "sin", N); fw(b, k);
    fw(cs ? R0 " = 0, with " R1 "=cos " THETA : R0 " = 0, with " R1 "=sin " THETA, P, o);
    if(F && !cas_error && c_type(F) != C_ADD) fw("= " R0, F);
    cas_error = 0;
    double a0 = cs ? acos(kv) : asin(kv);
    for(int i = 0; i < N; i++) {
        double t = (a0 + 2 * M_PI * i) / N, v = cs ? cos(t) : sin(t);
        int j = 0;
        while(j < n && fabs(x[j] - v) > 1e-9) j++;
        if(j < n) { tw[j]++; continue; }
        th[n] = t; x[n++] = v;
    }
    snprintf(b, sizeof b, "%d" THETA " = " R0 "+2k" PIC ", so the roots are:", N); fw(b, fangle(a0));
    bool two = false;
    for(int i = 0; i < n; i++) {
        snprintf(b, sizeof b, R0 " = %s " R1 " = %s%s", cs ? "cos" : "sin", dtx(x[i]), tw[i] ? " (twice)" : "");
        fw(b, o, fangle(th[i])); fa(plab(""), b, o, fangle(th[i]));
        two = two || tw[i];
    }
    if(two) fl(cs ? "Twice: " THETA " and 2" PIC "-" THETA " have the same cosine (z and z* have the same real part, one above the other on the Argand diagram)" : "Twice: " THETA " and " PIC "-" THETA " have the same sine");
    cx so = F ? cas_solve(P, c_kind(o)) : 0;
    cas_work_reset();
    if(so && !cas_error) for(int i = 0; i < (c_type(so) == C_LIST ? c_n(so) : 1); i++) {
        cx v = c_type(so) == C_LIST ? c_arg(so, i) : so;
        if(c_type(v) == C_FLT || !isfinite(fval(v))) continue;
        snprintf(b, sizeof b, "Exactly: " R0 " = " R1 " = %s", dtx(fval(v))); fw(b, o, v);
        fa(plab(""), b, o, v);
    }
    cas_error = 0;
    return true;
}
static bool t_fdm(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), eqk = 0;
    if(!ok) return false;
    if(c_type(f) == C_REL) { eqk = c_arg(f, 1); f = c_arg(f, 0); }
    int s = !c_free_of(f, S_THETA) ? S_THETA : !c_free_of(f, S_X) ? S_X : fletter(f, -1);
    if(s < 0) return fail("Syntax ERROR", "Express: in " THETA ", e.g. sin(" THETA ")" "\xe5\xc5", 0);
    cx T = c_sym(s);
    f = c_type(f) == C_MUL || c_type(f) == C_POW || c_type(f) == C_FN ? f : sm(f);
    int m = 0, n = 0;
    int64_t p;
    bool pw = true;
    for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) {
        cx t = c_type(f) == C_MUL ? c_arg(f, i) : f, b = t;
        p = 1;
        if(c_type(t) == C_POW) { b = c_arg(t, 0); if(!c_integer(c_arg(t, 1), &p) || p < 1 || p > 9) pw = false; }
        if(c_type(b) == C_FN && !c_cmp(c_arg(b, 0), T) && c_kind(b) == F_SIN) m += (int)p;
        else if(c_type(b) == C_FN && !c_cmp(c_arg(b, 0), T) && c_kind(b) == F_COS) n += (int)p;
        else pw = false;
    }
    int N = m + n;
    char b[120];
    if(pw && N >= 2 && N <= 10) {
        head("Let z=cos " THETA "+" IU " sin " THETA);
        fw("z-" FRA("1", "z") " = 2" IU " sin " THETA ", z+" FRA("1", "z") " = 2cos " THETA);
        fw("de Moivre: z" SUP("n") " = cos n" THETA "+" IU " sin n" THETA);
        fw(FRA("1", "z" SUP("n")) " = z" SUP("-n") " = cos(-n" THETA ")+" IU " sin(-n" THETA ") = cos n" THETA "-" IU " sin n" THETA);
        fl("Take them away, add them:");
        fw("z" SUP("n") "-" FRA("1", "z" SUP("n")) " = 2" IU " sin n" THETA ", z" SUP("n") "+" FRA("1", "z" SUP("n")) " = 2cos n" THETA);
        part_head("Expand");
        if(m) { fw("(z-" FRA("1", "z") ")" SUP(R0) " = (2" IU ")" SUP(R0) " sin" SUP(R0) THETA, c_int(m)); }
        if(n) { fw("(z+" FRA("1", "z") ")" SUP(R0) " = " R1 " cos" SUP(R0) THETA, c_int(n), c_int((int64_t)1 << n)); }
        /* the coefficients of z^k in (z-1/z)^m (z+1/z)^n */
        int64_t co[21] = { 0 };
        for(int i = 0; i <= m; i++) for(int j = 0; j <= n; j++) co[10 + N - 2 * i - 2 * j] += (i & 1 ? -1 : 1) * choose(m, i) * choose(n, j);
        /* written z^5-5z^3+10z-10/z+5/z^3-1/z^5 */
        int q = snprintf(b, sizeof b, "= "), first = 1;
        static char t2[400];
        q = snprintf(t2, sizeof t2, "= ");
        for(int k = N; k >= -N; k--) {
            int64_t c1 = co[10 + k], ac = c1 < 0 ? -c1 : c1;
            if(!c1) continue;
            q += snprintf(t2 + q, sizeof t2 - q, "%s", c1 < 0 ? "-" : first ? "" : "+");
            first = 0;
            if(k > 0) { if(ac != 1) q += snprintf(t2 + q, sizeof t2 - q, "%lld", (long long)ac); q += snprintf(t2 + q, sizeof t2 - q, k == 1 ? "z" : "z\x04%d\x03", k); }
            else if(!k) q += snprintf(t2 + q, sizeof t2 - q, "%lld", (long long)ac);
            else q += snprintf(t2 + q, sizeof t2 - q, k == -1 ? "\x01%lld\x02z\x03" : "\x01%lld\x02z\x04%d\x03\x03", (long long)ac, -k);
        }
        for(char *w = t2; *w; ) {           /* (a working row holds a limited text: cut at a sign) */
            char cut = 0;
            size_t len = strlen(w), at = len;
            if(len > 60) { at = 60; int dep = 0; size_t last = 0; for(size_t i = 0; i < 60; i++) { if(w[i] == 1 || w[i] == 4) dep++; if(w[i] == 3) dep--; if(!dep && i && (w[i] == '+' || w[i] == '-')) last = i; } at = last ? last : 60; cut = 1; }
            char row[80];
            memcpy(row, w, at); row[at] = 0;
            fw(row);
            w += at;
            if(!cut) break;
        }
        part_head("Pair the terms");
        bool sine = m & 1;
        static char t3[300];
        q = snprintf(t3, sizeof t3, "= "); first = 1;
        cx ans = c_int(0);
        int64_t den = (int64_t)1 << N;
        for(int k = N; k > 0; k--) {
            int64_t c1 = co[10 + k];
            if(!c1) continue;
            q += snprintf(t3 + q, sizeof t3 - q, "%s", c1 < 0 ? "-" : first ? "" : "+");
            if(c1 != 1 && c1 != -1) q += snprintf(t3 + q, sizeof t3 - q, "%lld", (long long)(c1 < 0 ? -c1 : c1));
            q += k == 1 ? snprintf(t3 + q, sizeof t3 - q, "(z%s\x01" "1\x02z\x03)", sine ? "-" : "+") : snprintf(t3 + q, sizeof t3 - q, "(z\x04%d\x03%s\x01" "1\x02z\x04%d\x03\x03)", k, sine ? "-" : "+", k);
            if(q > 48) { fw(t3); q = snprintf(t3, sizeof t3, "  "); }
            first = 0;
            ans = c_add(ans, c_mul(c_rat(2 * c1, den), c_fn(sine ? F_SIN : F_COS, c_mul(c_int(k), T))));
        }
        if(co[10]) q += snprintf(t3 + q, sizeof t3 - q, "%s%lld", co[10] < 0 ? "-" : "+", (long long)(co[10] < 0 ? -co[10] : co[10])), ans = c_add(ans, c_rat(co[10], den));
        if(q > 2) fw(t3);
        /* i^m : i for odd m (sign), 1 or -1 for even */
        int im = m & 3, neg = sine ? im == 3 : im == 2;
        if(neg) ans = c_neg(ans);
        q = snprintf(t3, sizeof t3, "= "); first = 1;
        for(int k = N; k > 0; k--) {
            int64_t c1 = 2 * co[10 + k];
            if(!c1) continue;
            q += snprintf(t3 + q, sizeof t3 - q, k == 1 ? "%s%lld%s %s " THETA : "%s%lld%s %s %d" THETA, c1 < 0 ? "-" : first ? "" : "+", (long long)(c1 < 0 ? -c1 : c1), sine ? IU : "", sine ? "sin" : "cos", k);
            first = 0;
        }
        if(co[10]) snprintf(t3 + q, sizeof t3 - q, "%s%lld", co[10] < 0 ? "-" : "+", (long long)(co[10] < 0 ? -co[10] : co[10]));
        fw(t3);
        cx lead = c_mul(c_int(den * (neg ? -1 : 1)), sine ? Ii() : c_int(1));
        fw("The left side is " R0 "\xa9" R1, lead, f);
        part_head("Divide");
        /* the largest angle first, as the question's form */
        q = snprintf(t3, sizeof t3, "\x06" "0 = "); first = 1;
        for(int k = N; k >= 0; k--) {
            int64_t p1 = (k ? 2 : 1) * co[10 + k] * (neg ? -1 : 1), g = gcd64(p1, den), pa = (p1 < 0 ? -p1 : p1) / g, d1 = den / g;
            if(!p1) continue;
            q += snprintf(t3 + q, sizeof t3 - q, "%s", p1 < 0 ? "-" : first ? "" : "+");
            first = 0;
            if(d1 != 1) q += snprintf(t3 + q, sizeof t3 - q, "\x01%lld\x02%lld\x03", (long long)pa, (long long)d1);
            else if(pa != 1 || !k) q += snprintf(t3 + q, sizeof t3 - q, "%lld", (long long)pa);
            if(k) q += snprintf(t3 + q, sizeof t3 - q, k == 1 ? "%s " THETA : "%s %d" THETA, sine ? "sin" : "cos", k);
        }
        fw("Divide by " R0 ":", lead);
        if(q > 98) { fw(R0 " = " R1, f, ans); fa(plab(""), R0 " = " R1, f, ans); }
        else { fw(t3, f); fa(plab(""), t3, f); }
        if(!near_eq(f, ans, s)) return fail("Math ERROR", NULL, 0);
        return true;
    }
    /* sin nt, cos nt, tan nt (cot nt: 1/tan nt) */
    bool ct = c_type(f) == C_POW && c_is(c_arg(f, 1), -1) && c_type(c_arg(f, 0)) == C_FN && c_kind(c_arg(f, 0)) == F_TAN;
    if(ct) f = c_arg(f, 0);
    for(int n = 2; !ct && n <= 10; n++) {   /* cot( from the Catalog: cos over sin */
        cx nt = c_mul(c_int(n), T);
        if(!c_cmp(f, c_div(c_fn(F_COS, nt), c_fn(F_SIN, nt)))) { f = c_fn(F_TAN, nt); ct = true; }
    }
    cx w = c_type(f) == C_FN ? c_arg(f, 0) : 0, kk = w ? sm_div(w, T) : 0;
    if(!w || cas_error || !c_integer(kk, &p) || p < 2 || p > 10 || c_kind(f) > F_TAN) { cas_error = 0; return fail("Math ERROR", "Express: sin(" THETA ")" "\xe5\xc5" ", or sin(5" THETA ")", 0); }
    N = (int)p;
    int kd = c_kind(f);
    head("de Moivre's theorem");
    fw("cos " R0 THETA "+" IU " sin " R0 THETA " = (cos " THETA "+" IU " sin " THETA ")" SUP(R0), c_int(N));
    fl("Write c=cos " THETA ", s=sin " THETA ". Expand:");
    cx C = c_sym(2), Sn = c_sym(18), re = c_int(0), im = c_int(0);
    char t4[300];
    int q = snprintf(t4, sizeof t4, "= ");
    for(int k = 0; k <= N; k++) {
        cx t = c_mul(c_int(choose(N, k)), c_mul(c_powi(C, N - k), c_powi(Sn, k)));
        if(k & 1) im = c_add(im, c_mul(c_int((k & 3) == 1 ? 1 : -1), t)); else re = c_add(re, c_mul(c_int((k & 3) == 0 ? 1 : -1), t));
        static char const *const ip[4] = { "+", "+" IU, "-", "-" IU };
        cas_work_reset();
        q += snprintf(t4 + q, sizeof t4 - q, "%s", k ? ip[k & 3] : "");
        int64_t c1 = choose(N, k);
        if(c1 != 1) q += snprintf(t4 + q, sizeof t4 - q, "%lld", (long long)c1);
        if(N - k) q += snprintf(t4 + q, sizeof t4 - q, N - k == 1 ? "c" : "c\x04%d\x03", N - k);
        if(k) q += snprintf(t4 + q, sizeof t4 - q, k == 1 ? "s" : "s\x04%d\x03", k);
        if(q > 48) { fw(t4); q = snprintf(t4, sizeof t4, "  "); }
    }
    if(q > 2) fw(t4);
    next_part();
    if(kd != F_COS) { head("Imaginary parts"); fw("sin " R0 THETA " = " R1, c_int(N), im); next_part(); }
    if(kd != F_SIN) { head("Real parts"); fw("cos " R0 THETA " = " R1, c_int(N), re); next_part(); }
    cx ans;
    if(ct) {                                /* cos nt over sin nt, both by s^n: powers of cot t */
        head("Divide, top and bottom by s" "\xe5\xde");
        /* (the letters are only in the text) */
        fl("cot = cos\xb9" "sin, and c\xb9s = cot " THETA);
        char n_[2][120];
        for(int j = 0; j < 2; j++) {        /* written with cot, not a letter */
            int q = 0;
            n_[j][0] = 0;
            for(int k = j; k <= N; k += 2) {
                int64_t c1 = ((k >> 1) & 1 ? -1 : 1) * choose(N, k), ac = c1 < 0 ? -c1 : c1;
                int po = N - k;
                q += snprintf(n_[j] + q, sizeof n_[j] - q, "%s", c1 < 0 ? "-" : q ? "+" : "");
                if(ac != 1 || !po) q += snprintf(n_[j] + q, sizeof n_[j] - q, "%lld", (long long)ac);
                if(po) q += po == 1 ? snprintf(n_[j] + q, sizeof n_[j] - q, "cot " THETA) : snprintf(n_[j] + q, sizeof n_[j] - q, "cot" SUP("%d") THETA, po);
            }
        }
        static char ro[300];
        snprintf(ro, sizeof ro, "cot %d" THETA " = " FRA("%s", "%s"), N, n_[0], n_[1]);
        fw(ro);
        fa(plab(""), ro);
        return true;
    }
    if(kd == F_TAN) {
        head("Divide, top and bottom by c" "\xe5\xde");
        cx tn = c_fn(F_TAN, T), t1 = c_int(0), b1 = c_int(0);
        for(int k = 0; k <= N; k++) { cx t = c_mul(c_int(((k >> 1) & 1 ? -1 : 1) * choose(N, k)), c_powi(tn, k)); if(k & 1) t1 = c_add(t1, t); else b1 = c_add(b1, t); }
        fw("tan " R0 THETA " = " FRA(R1, R2), c_int(N), t1, b1);
        fa(plab(""), "tan " R0 THETA " = " FRA(R1, R2), c_int(N), t1, b1);
        return true;
    }
    cx e = kd == F_SIN ? im : re, one = c_int(1);
    /* one function only: s² = 1-c², c² = 1-s² */
    head("In one function");
    bool toc = kd == F_COS || !(N & 1);
    if(kd == F_SIN && !(N & 1)) e = cas_expand(c_div(e, Sn));
    int from = toc ? 18 : 2;
    cx o = toc ? C : Sn, cc[11], r = c_int(0);
    int dg = cas_poly(e, from, cc, 10);
    fw(toc ? "Use s" SQ " = 1-c" SQ : "Use c" SQ " = 1-s" SQ);
    for(int k = 0; k <= dg; k += 2) r = c_add(r, c_mul(cc[k], c_powi(c_sub(one, c_mul(o, o)), k / 2)));
    r = cas_expand(r);
    ans = cas_subst(cas_subst(r, 2, c_fn(F_COS, T)), 18, c_fn(F_SIN, T));
    if(kd == F_SIN && !(N & 1)) ans = c_mul(c_fn(F_SIN, T), ans);
    if(cas_error || !near_eq(f, ans, s)) return fail("Math ERROR", NULL, 0);
    fw(R0 " = " R1, f, ans);
    fa(plab(""), R0 " = " R1, f, ans);
    return !eqk || (kd == F_SIN && !(N & 1)) || dm_solve(r, o, eqk, N, toc);
}

//--- Hyperbolic functions ------------------------------------------------------------------

/* cosh, sinh, tanh of anything as exponentials */
static cx to_exp(cx e)
{
    if(!e || cas_error) return e;
    int ty = c_type(e);
    if(ty == C_REL) return c_rel(c_kind(e), to_exp(c_arg(e, 0)), to_exp(c_arg(e, 1)));
    if(ty == C_ADD || ty == C_MUL) { cx r = c_int(ty == C_ADD ? 0 : 1); for(int i = 0; i < c_n(e); i++) r = ty == C_ADD ? c_add(r, to_exp(c_arg(e, i))) : c_mul(r, to_exp(c_arg(e, i))); return r; }
    if(ty == C_POW) return c_pow(to_exp(c_arg(e, 0)), to_exp(c_arg(e, 1)));
    if(ty == C_FN) {
        cx u = c_arg(e, 0), p = c_pow(c_sym(S_E), u), m = c_pow(c_sym(S_E), c_neg(u)), h = c_rat(1, 2);
        if(c_kind(e) == F_COSH) return c_mul(h, c_add(p, m));
        if(c_kind(e) == F_SINH) return c_mul(h, c_sub(p, m));
        if(c_kind(e) == F_TANH) return c_div(c_sub(p, m), c_add(p, m));
    }
    return e;
}
static cx hyp_swap(cx e, int s, cx C, cx Sn)    /* cosh(x), sinh(x) as letters (tanh: their quotient) */
{
    int ty = c_type(e);
    if(ty == C_ADD || ty == C_MUL) { cx r = c_int(ty == C_ADD ? 0 : 1); for(int i = 0; i < c_n(e); i++) r = ty == C_ADD ? c_add(r, hyp_swap(c_arg(e, i), s, C, Sn)) : c_mul(r, hyp_swap(c_arg(e, i), s, C, Sn)); return r; }
    if(ty == C_POW) return c_pow(hyp_swap(c_arg(e, 0), s, C, Sn), c_arg(e, 1));
    if(ty == C_FN && !c_cmp(c_arg(e, 0), c_sym(s))) { if(c_kind(e) == F_COSH) return C; if(c_kind(e) == F_SINH) return Sn; if(c_kind(e) == F_TANH) return c_div(Sn, C); }
    if(ty == C_FN && c_is(sm_div(c_arg(e, 0), c_sym(s)), 2)) {
        if(c_kind(e) == F_COSH) return c_add(c_mul(C, C), c_mul(Sn, Sn));
        if(c_kind(e) == F_SINH) return c_times(2, c_mul(Sn, C));
    }
    return e;
}
/* e^(kx) as u^k; 0: not only those */
static cx exp_u(cx e, int s, cx U)
{
    int ty = c_type(e);
    if(!e || cas_error) return 0;
    if(ty == C_ADD || ty == C_MUL) { cx r = c_int(ty == C_ADD ? 0 : 1); for(int i = 0; i < c_n(e); i++) { cx q = exp_u(c_arg(e, i), s, U); if(!q) return 0; r = ty == C_ADD ? c_add(r, q) : c_mul(r, q); } return r; }
    if(ty == C_POW) {
        int64_t k;
        if(c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == S_E) return c_integer(sm(c_div(c_arg(e, 1), c_sym(s))), &k) ? c_powi(U, (int)k) : 0;
        cx q = exp_u(c_arg(e, 0), s, U);
        return q && c_free_of(c_arg(e, 1), s) ? c_pow(q, c_arg(e, 1)) : 0;
    }
    return c_free_of(e, s) ? e : 0;
}
static bool t_fhyp(A)
{
    bool ok = true;
    cx e = fparse(a[0], 0, &ok, false);
    if(!ok) return false;
    if(c_type(e) != C_REL) return fail("Syntax ERROR", "Equation: with = in it", 0);
    int s = !c_free_of(e, S_X) ? S_X : cas_main_symbol(e);
    if(s < 0) return fail("Syntax ERROR", "Equation: in x", 0);
    cx l = c_arg(e, 0), r = c_arg(e, 1), X = c_sym(s);
    if(near_eq(l, r, s)) {                  /* true for every x: a proof by exponentials */
        cx pl = to_exp(l), pr = to_exp(r), xl = cas_expand(pl), xr = cas_expand(pr), U = c_sym(20), ul = 0, ur = 0;
        if(!cas_error && (!c_free_of(l, S_X) || !c_free_of(r, S_X)) && fletter(e, s) < 0) {   /* one fraction in u = e^x each */
            ul = exp_u(pl, s, U); ur = ul ? exp_u(pr, s, U) : 0;
            if(ur) { ul = cas_factor(cas_together(ul)); ur = cas_factor(cas_together(ur)); }
            if(cas_error || !ur || c_cmp(ul, ur)) { cas_error = 0; ul = ur = 0; }
        }
        head("Use the exponential definitions");
        fw("cosh u = " FRA("1", "2") "(e" SUP("u") "+e" SUP("-u") "), sinh u = " FRA("1", "2") "(e" SUP("u") "-e" SUP("-u") ")");
        part_head("The left side");
        fw(R0 " = " R1, l, pl);
        if(ur) { fw("With u = e" SUP(R0) ", as one fraction:", X); fw("= " R0, ul); } else fw("= " R0, xl);
        part_head("The right side");
        fw(R0 " = " R1, r, pr);
        fw("= " R0, ur ? ur : xr);
        fl("The same as the left side: shown");
        answer_p("Shown (below)");
        return !cas_error || fail("Math ERROR", NULL, 0);
    }
    if(c_type(r) == C_POW && c_free_of(l, s)) { cx q = l; l = r; r = q; }
    if(c_type(l) == C_POW && c_is(c_times(2, c_arg(l, 1)), 1) && c_free_of(r, s) && fval(r) >= 0) {
        cx q = c_arg(l, 0), p = sm(c_mul(r, r));
        head("Square both sides");
        fw(R0 " = " R1, q, p);
        next_part();
        l = q; r = p;
    }
    cx d = c_sub(l, r), C = c_sym(2), Sn = c_sym(18), h = cas_expand(hyp_swap(d, s, C, Sn)), c[9], xs[8];
    int nx = 0;
    cx one = c_int(1), v[4];
    int use = -1, dg = -1;
    if(!cas_error && c_free_of(h, s)) {
        /* sinh² = cosh²-1 when sinh comes in even powers only, or the other way round */
        for(int t = 0; t < 2 && use < 0; t++) {
            int out = t ? 2 : 18, in = t ? 18 : 2;
            int k = cas_poly(h, out, c, 4);
            if(k < 0 || cas_error) { cas_error = 0; break; }
            bool even = true;
            for(int i = 1; i <= k; i += 2) even &= c_is(c[i], 0);
            if(!even) continue;
            cx q = c_int(0), sq = c_mul(c_sym(in), c_sym(in));
            for(int i = 0; i <= k; i += 2) q = c_add(q, c_mul(c[i], c_powi(t ? c_add(sq, one) : c_sub(sq, one), i / 2)));
            q = cas_expand(q);
            dg = cas_poly(q, in, c, 4);
            if(dg < 1 || dg > 2 || cas_error) { cas_error = 0; continue; }
            use = t;
            head(t ? "Everything in sinh" : "Everything in cosh");
            {
                char td[300] = "";
                cas_text(d, td, sizeof td);
                if(strstr(td, "cosh((2*")) fl("cosh 2x = cosh" SQ "x+sinh" SQ "x");
                if(strstr(td, "sinh((2*")) fl("sinh 2x = 2 sinh x cosh x");
            }
            if(k) fl("cosh" SQ "x-sinh" SQ "x = 1, so:");
            if(k) fl(t ? "cosh" SQ "x = 1+sinh" SQ "x" : "sinh" SQ "x = cosh" SQ "x-1");
            cx F = cas_subst(q, in, c_fn(t ? F_SINH : F_COSH, X));
            if(fval(c[dg]) < 0) { F = c_neg(F); q = cas_expand(c_neg(q)); }
            fw(R0 " = 0", F);
            cx fc = dg == 2 ? cas_factor(q) : 0;
            if(cas_error) { cas_error = 0; fc = 0; }
            if(fc && c_type(fc) == C_MUL) fw(R0 " = 0", cas_subst(fc, in, c_fn(t ? F_SINH : F_COSH, X)));
            cx sol = cas_solve(q, in);
            cas_work_reset();
            if(!sol || cas_error) return fail("Math ERROR", NULL, 0);
            int ns = c_type(sol) == C_LIST ? c_n(sol) : 1;
            for(int i = 0; i < ns; i++) v[i] = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
            for(int i = 0; i < ns; i++) fw(t ? "sinh x = " R0 : "cosh x = " R0, v[i]);
            part_head("As logarithms");
            fl(t ? "arsinh k = ln(k+\x86(k" SQ "+1))" : "arcosh k = ln(k+\x86(k" SQ "-1))");
            for(int i = 0; i < ns; i++) {
                double k1 = fval(v[i]);
                if(!isfinite(k1) || (!t && k1 < 1 - 1e-12)) { fw("cosh x = " R0 ": no solution, cosh x is at least 1", v[i]); continue; }
                cx L = c_fn(F_LN, sm(c_add(v[i], sm(c_sqrt(sm_ex(t ? c_add(c_mul(v[i], v[i]), one) : c_sub(c_mul(v[i], v[i]), one)))))));
                if(t || fabs(k1 - 1) < 1e-12) { fw("x = " R0, L); xs[nx++] = L; }
                else { fw("x = \xe5\xbe" R0, L); xs[nx++] = L; xs[nx++] = c_neg(L); }
            }
            break;
        }
    }
    if(use < 0) {                           /* e^x: a polynomial after multiplying up */
        cx P = to_exp(d), U = c_sym(20), g;
        head("Put in the exponentials");
        fl("cosh x = (e^x+e^-x)/2, sinh x = (e^x-e^-x)/2");
        fw(R0 " = 0", P);
        /* e^(kx) as U^k, whatever k's sign */
        g = cas_expand(P);
        cx w = cas_subst(g, s, c_fn(F_LN, U));
        w = cas_top(cas_together(w));
        w = cas_expand(w);
        dg = cas_error ? -1 : cas_poly(w, 20, c, 8);
        if(dg < 1) { cas_error = 0; return fail("Math ERROR", "Can't solve it exactly", 0); }
        w = whole_poly(w, 20);
        fw("Let u = e" SUP("x") ", multiply up: " R0 " = 0", w);
        cx fc = cas_factor(w);
        if(cas_error) { cas_error = 0; fc = 0; }
        if(fc && c_type(fc) == C_MUL) fw(R0 " = 0", fc);
        cx sol = cas_solve(w, 20);
        cas_work_reset();
        if(!sol || cas_error) return fail("Math ERROR", "Can't solve it exactly", 0);
        part_head("As logarithms");
        for(int i = 0; i < (c_type(sol) == C_LIST ? c_n(sol) : 1) && nx < 8; i++) {
            cx u = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
            double uv = fval(u);
            if(!isfinite(uv)) continue;
            if(uv <= 0) { fw("e" SUP("x") " = " R0 ": no solution, e" SUP("x") " is positive", u); continue; }
            cx L = c_fn(F_LN, u);
            fw("e" SUP("x") " = " R0 ", x = " R1, u, L);
            xs[nx++] = L;
        }
    }
    for(int i = 0; i < nx; i++) {
        double lv = ev_at(l, s, fval(xs[i]), -1, 0), rv = ev_at(r, s, fval(xs[i]), -1, 0);
        if(!(fabs(lv - rv) < 1e-6 * (1 + fabs(lv)))) return fail("Math ERROR", NULL, 0);
        val_p("x=", xs[i]);
    }
    if(!nx) answer_p("No real solution");
    return !cas_error || fail("Math ERROR", NULL, 0);
}

#include "x_aqafm.h"                /* V200AQAFM */
#include "x_aqafm2.h"
#include "x_fmopts.h"               /* V200FMOPTS */
#include "x_fmopts2.h"
#include "x_fnum.h"
#include "x_fmopts3.h"

/* the Further types, in radians (their questions' unit), the CAS made ready again for it */
static bool t_further(int t, A, uint8_t const *ch)
{
    int ang = ev_angle;
    ev_angle = ANGLE_RAD;
    bool ok = cas_ready();
    /* a function from the Catalog brings its own ")" (as on the OS): the one typed too leaves one over */
    static char even[14][200];
    for(int i = 0; i < 14; i++) {
        int open = 0;
        snprintf(even[i], sizeof even[i], "%s", a[i]);
        for(char const *p = even[i]; *p; p++) open += *p == '(' ? 1 : *p == ')' ? -1 : 0;
        for(int n = (int)strlen(even[i]); open < 0 && n > 1 && even[i][n - 1] == ')'; open++) even[i][--n] = 0;
    }
    a = (char const (*)[200])even;
    if(ok) switch(t) {
    case XS_FZ: ok = t_fz(a); break;
    case XS_FZEQ: ok = t_fzeq(a); break;
    case XS_FPGON: ok = t_fpgon(a); break;
    case XS_FLOCI: ok = t_floci(a); break;
    case XS_FMAT: ok = t_fmat(a); break;
    case XS_FPLANES: ok = t_fplanes(a); break;
    case XS_FVEC: ok = t_fvec(a); break;
    case XS_FPOLAR: ok = t_fpolar(a); break;
    case XS_FINDDIV: ok = t_finddiv(a); break;
    case XS_FINDSUM: ok = t_findsum(a); break;
    case XS_FINDMAT: ok = t_findmat(a); break;
    case XS_FINDDER: ok = t_findder(a); break;
    case XS_FINDSEQ: ok = t_findseq(a); break;
    case XS_FSUM: ok = t_fsum(a) && (!a[3][0] || sum_least(a)); break;
    case XS_FCIS: ok = t_fcis(a); break;
    case XS_FMAC: ok = t_fmac(a); break;
    case XS_FROOTS: ok = t_froots(a); break;
    case XS_FDE: ok = t_fde(a, ch); break;
    case XS_FSYS: ok = t_fsys(a); break;
    case XS_FINT: ok = t_fint(a, ch); break;
    case XS_FDM: ok = t_fdm(a); break;
    case XS_FHYP: ok = t_fhyp(a); break;
    case XS_FCROSS: ok = t_fcross(a); break;
    case XS_FEIG: ok = t_feig(a); break;
    case XS_FDET: ok = t_fdet(a); break;
    case XS_FTRM: ok = t_ftrm(a, ch); break;
    case XS_FLIM: ok = t_flim(a, ch); break;
    case XS_FINEQ: ok = t_fineq(a, ch); break;
    case XS_FRAT: ok = t_frat(a); break;
    case XS_FCON: ok = t_fcon(a); break;
    case XS_FARC: ok = t_farc(a, ch); break;
    case XS_FRED: ok = t_fred(a); break;
    case XS_FSIMP: ok = t_fsimp(a, ch); break;
    case XS_FEUL: ok = t_feul(a, ch); break;
    case XS_FOSC: ok = t_fosc(a); break;
    case XS_FHFN: ok = t_fhfn(a, ch); break;
    case XS_FREC: ok = t_frec(a); break;
    case XS_FSURF: ok = t_fsurf(a, ch); break;
    case XS_FGRP: ok = t_fgrp(a, ch); break;
    case XS_FBIN: ok = t_fbin(a); break;
    case XS_FHCF: ok = t_fhcf(a); break;
    case XS_FMOD: ok = t_fmod(a); break;
    case XS_FPOW: ok = t_fpow(a); break;
    case XS_FBASE: ok = t_fbase(a, ch); break;
    case XS_FDIV: ok = t_fdiv(a); break;
    case XS_FCNT: ok = t_fcnt(a, ch); break;
    case XS_FTAY: ok = t_ftay(a); break;
    case XS_FDSR: ok = t_fdsr(a); break;
    case XS_FLBN: ok = t_flbn(a); break;
    case XS_FTAN: ok = t_ftan(a); break;
    case XS_FDSB: ok = t_fdsb(a); break;
    case XS_FCH: ok = t_fch(a); break;
    case XS_FWPL: ok = t_fwpl(a); break;
    case XS_FDIR: ok = t_fdir(a); break;
    case XS_FCNB: ok = t_fcnb(a, ch); break;
    case XS_NITR: ok = t_nitr(a, ch); break;
    case XS_NSEQ: ok = t_nseq(a); break;
    case XS_NQUA: ok = t_nqua(a); break;
    case XS_NDIF: ok = t_ndif(a, ch); break;
    case XS_NPOL: ok = t_npol(a, ch); break;
    case XS_NERR: ok = t_nerr(a, ch); break;
    default: ok = false;
    }
    ev_angle = ang;
    if(ok) cas_error = 0;
    return ok;
}
