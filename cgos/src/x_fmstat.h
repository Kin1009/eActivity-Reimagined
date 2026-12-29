/* V200FMOPTS: Further Maths statistics that Edexcel's Further Statistics 1 and 2 and OCR A's Statistics ask and MEI's
   and AQA's don't, part of x_furth.c, after x_aqafm3.h: probability generating functions, tests and intervals for a
   variance, for two variances and for two means, the rank-sum and sign tests, estimators. */

//--- Probability generating functions ------------------------------------------------------

/* 0 X is, 1 G(t), 2 n or r, 3 p or lambda, 4 Y's G(t), 5 a, 6 b of aX+b, 7 P(X=) */
static cx pgf_read(A, int f)
{
    bool ok = true;
    cx g = fparse(a[f], f, &ok, false);
    if(!ok) return 0;
    if(c_free_of(g, ST_)) { if(!c_free_of(g, S_X)) g = cas_subst(g, S_X, c_sym(ST_)); else { fail("Syntax ERROR", "G(t): with T (ALPHA \xb9)", f); return 0; } }
    return g;
}
static cx pgf_one(cx g)
{
    cx s = cas_subst(g, ST_, c_int(1)), v = 0;
    bool e = cas_error;
    if(!e && fletter(s, -1) < 0) { cx q = near_rat(lev(s, -1, 0)); if(q && c_type(q) != C_FLT) return q; }
    for(int i = 0; i < 3 && !e; i++) {      /* what one of them can't do another does */
        v = i == 0 ? cas_simplify_more(cas_expand(s)) : i == 1 ? cas_simplify_more(cas_together(s)) : sm(s);
        if(!cas_error && isfinite(lev(v, -1, 0))) return v;
        cas_error = 0;
    }
    return e ? v : s;
}
static int txt_len(cx e) { char b[300]; b[0] = 0; cas_text(e, b, sizeof b); return (int)strlen(b); }
static cx tidy_or(cx e) { cx s = shortest(sm(e)); if(cas_error) { cas_error = 0; return e; } return txt_len(s) <= txt_len(e) ? s : e; }
/* its mean and variance; *E and *V set: a distribution's own, known. false: no value at t=1 */
static bool pgf_ev(cx g, char const *nm, cx *E, cx *V)
{
    cx d1 = cas_diff(g, ST_), d2 = cas_diff(d1, ST_), g1, g2;
    char b[60];
    if(cas_error) { cas_error = 0; return false; }
    if(*E) { g1 = *E; g2 = cas_simplify_more(cas_expand(c_sub(c_add(*V, c_mul(*E, *E)), *E))); }
    else {
        g1 = pgf_one(d1); g2 = pgf_one(d2);
        if(cas_error || !isfinite(lev(g1, -1, 0)) || !isfinite(lev(g2, -1, 0))) { cas_error = 0; return false; }
        *E = g1; *V = tidy_or(c_sub(c_add(g2, g1), c_mul(g1, g1)));
    }
    if(cas_error) { cas_error = 0; return false; }
    head("Mean and variance");
    bool big = fletter(g, ST_) >= 0 && txt_len(d1) > 60;    /* (tidying it would fill the CAS) */
    cx s1 = big ? d1 : tidy_or(d1), s2 = big ? d2 : tidy_or(d2);
    if(txt_len(s1) < 90) fw("G'(t) = " R0, s1); else fl("Differentiate G(t) (quotient or product rule)");
    snprintf(b, sizeof b, "E(%s) = G'(1) = " R0, nm); fw(b, g1);
    if(txt_len(s2) < 90) fw("G''(t) = " R0, s2);
    fw("G''(1) = " R0, g2);
    snprintf(b, sizeof b, "Var(%s) = G''(1)+G'(1)-(G'(1))" SQ, nm); fl(b);
    fw("= " R0 "+" R1 "-(" R1 ")" SQ " = " R2, g2, g1, *V);
    if(cas_error) { cas_error = 0; return false; }
    snprintf(b, sizeof b, "E(%s)=", nm); S->value(plab(b), *E); snprintf(b, sizeof b, "Var(%s)=", nm); S->value(plab(b), *V);
    return true;
}
/* P(X=r) of a named distribution */
static cx pgf_p(int w, cx n, cx p, int r)
{
    cx q = p ? sm(c_sub(c_int(1), p)) : 0, one = c_int(1);
    double nv = n && fletter(n, -1) < 0 ? lev(n, -1, 0) : NAN;
    if(w == 2) return c_mul(c_pow(c_sym(S_E), c_neg(p)), c_div(c_powi(p, r), c_int((int64_t)llround(tgamma(r + 1.0)))));
    if(w == 3) return r < 1 ? c_int(0) : c_mul(p, c_powi(q, r - 1));
    if(w == 5) return r >= 1 && r <= nv ? c_div(one, n) : c_int(0);
    if(!isfinite(nv)) return 0;
    if(w == 1) return r > nv ? c_int(0) : c_mul(c_int((int64_t)llround(exp(lgamma(nv + 1) - lgamma(r + 1.) - lgamma(nv - r + 1)))), c_mul(c_powi(p, r), c_powi(q, (int)nv - r)));
    return r < nv ? c_int(0) : c_mul(c_int((int64_t)llround(exp(lgamma((double)r) - lgamma(nv) - lgamma(r - nv + 1)))), c_mul(c_powi(p, (int)nv), c_powi(q, r - (int)nv)));
}
static bool t_spgf(A, uint8_t const *ch)
{
    int w = ch[0] < 6 ? ch[0] : 0;
    cx T = c_sym(ST_), one = c_int(1), G = 0, n = 0, p = 0;
    bool ok = true;
    char const *nm = "X";
    if(!w) {
        if(!a[1][0]) return fail("Missing Value", "G(t): with T (ALPHA \xb9),\nor choose X's distribution", 1);
        G = pgf_read(a, 1);
        if(!G) return false;
    }
    else {
        if(w != 2 && w != 3) { if(!a[2][0]) return fail("Missing Value", w == 4 ? "r: the success it waits for" : "n", 2); n = fparse(a[2], 2, &ok, false); }
        if(w != 5) { if(!a[3][0]) return fail("Missing Value", w == 2 ? "The mean " LAM : "p: the probability", 3); if(ok) p = fparse(a[3], 3, &ok, false); }
        if(!ok) return false;
        cx q = p ? sm(c_sub(one, p)) : 0;
        double pv = p ? lev(p, -1, 0) : 0.5;
        if(w != 2 && w != 5 && fletter(p, -1) < 0 && !(pv > 0 && pv <= 1)) return fail("Range ERROR", "p: from 0 to 1", 3);
        head("G(t) from the probabilities");
        fw("G(t) = E(t\x04X\x03) = " "\xe5\x51" " t\x04x\x03P(X=x)");
        if(w == 1) {
            fw("X~B(" R0 ", " R1 "): P(X=x) = C(" R0 ", x)(" R1 ")\x04x\x03(" R2 ")\x04" "n-x\x03", n, p, q);
            fw("t\x04x\x03 goes with p\x04x\x03: the binomial expansion of (" R0 "+" R1 "t)\x04" R2 "\x03", q, p, n);
            G = c_pow(c_add(q, c_mul(p, T)), n);
        }
        else if(w == 2) {
            fw("X~Po(" R0 "): P(X=x) = " FRA("e" SUP("-" LAM) LAM "\x04x\x03", "x!") ", " LAM " = " R0, p);
            fw("G(t) = e" SUP("-" LAM) "\xe5\x51" FRA("(" LAM "t)\x04x\x03", "x!") " = e" SUP("-" LAM) "e" SUP(LAM "t"));
            G = c_pow(c_sym(S_E), c_mul(p, c_sub(T, one)));
        }
        else if(w == 3) {
            fw("X~Geo(" R0 "): P(X=x) = (" R0 ")(" R1 ")\x04x-1\x03, x = 1, 2, 3, ...", p, q);
            fw("G(t) = pt(1+qt+(qt)" SQ "+...): a geometric series, ratio qt");
            G = c_div(c_mul(p, T), c_sub(one, c_mul(q, T)));
        }
        else if(w == 4) {
            fw("X = X" S1 "+X" S2 "+...: " R0 " waits for one success, each Geo(" R1 ")", n, p);
            fl("They are independent, so the generating functions multiply:");
            G = c_pow(c_div(c_mul(p, T), c_sub(one, c_mul(q, T))), n);
        }
        else {
            double v = lev(n, -1, 0);
            if(fletter(n, -1) >= 0 || v < 1 || v != floor(v) || v > 40) return fail("Range ERROR", "n: a whole number, up to 40", 2);
            fw("Each of 1, 2, ..., " R0 " has probability " FRA("1", R0), n);
            G = 0;
            for(int i = 1; i <= (int)v; i++) G = G ? c_add(G, c_powi(T, i)) : T;
            G = c_div(G, n);
        }
        if(cas_error) return fail("Math ERROR", NULL, 2);
        if(w == 3) G = tidy_or(cas_together(G));
        if(w == 4) G = c_pow(tidy_or(cas_together(c_div(c_mul(p, T), c_sub(one, c_mul(q, T))))), n);
        fw("G(t) = " R0, G);
        fa(plab("G(t)="), R0, G);
        next_part();
    }
    cx G1 = pgf_one(G);
    if(cas_error || !isfinite(lev(G1, -1, 0))) return fail("Math ERROR", "G has no value at t=1", 1);
    if(!w) {
        head("The probabilities add up to 1");
        fw("G(1) = " R0, G1);
        int l = fletter(G1, -1);
        if(l >= 0) {
            cx so = cas_solve(c_sub(G1, one), l), r = 0;
            cas_work_reset();
            if(!so || cas_error) return fail("Math ERROR", "G(1)=1 has no solution", 1);
            for(int i = 0; i < n_roots(so); i++) {      /* the one that makes every probability 0 or more */
                cx q = root_at(so, i), H = cas_subst(G, l, q);
                bool good = c_free_of(q, S_I);
                for(int k = 0; k < 6 && good; k++) { double v = lev(cas_subst(H, ST_, c_int(0)), -1, 0); if(isfinite(v) && v < -1e-9) good = false; H = cas_diff(H, ST_); if(cas_error) { cas_error = 0; break; } }
                if(good && !r) r = q;
            }
            if(!r) return fail("Math ERROR", "No value makes every\nprobability 0 or more", 1);
            r = shortest(sm(r));
            fw("G(1) = 1, so " R0 " = " R1, c_sym(l), r);
            char b[8]; snprintf(b, sizeof b, "%c=", (char)('a' + l));
            S->value(plab(b), r);
            G = cas_subst(G, l, r);
        }
        else if(fabs(fval(G1) - 1) > 1e-9) { fl("Not 1: this can't be a probability generating function"); return fail("Math ERROR", "G(1) is not 1: not a pgf", 1); }
        else fl("= 1, as it must be");
        next_part();
    }
    cx E = 0, V = 0, iq = p ? sm(c_sub(one, p)) : 0;
    if(w == 1) { E = sm(c_mul(n, p)); V = sm(c_mul(E, iq)); }
    if(w == 2) E = V = p;
    if(w == 3 || w == 4) { E = sm(c_div(w == 4 ? n : one, p)); V = sm(c_div(c_mul(w == 4 ? n : one, iq), c_mul(p, p))); }
    cas_mark_t pm = cas_mark();
    #define PGF_KEEP() do { cx kv[6] = { G, E ? E : one, V ? V : one, one, one, one }; int e_ = cas_error; cas_error = 0; cas_work_reset(); cas_keep(pm, kv, 3); G = kv[0]; if(E) E = kv[1]; if(V) V = kv[2]; cas_error = e_; } while(0)
    bool has = pgf_ev(G, nm, &E, &V);
    PGF_KEEP();
    if(has) next_part();
    /* probabilities: the coefficients */
    int want[8], nw = 0, top = 4;
    if(a[7][0]) {
        double v[8];
        nw = num_list(a, 7, v, 8);
        if(!nw) return false;
        for(int i = 0; i < nw; i++) { if(v[i] < 0 || v[i] != floor(v[i]) || v[i] > 30) return fail("Range ERROR", "P(X=): 0 to 30", 7); want[i] = (int)v[i]; if(want[i] > top || !i) top = want[i]; }
    }
    if(w && n && fletter(n, -1) >= 0) goto sums;
    head("Probabilities: the coefficients");
    fw("P(X=r) is the coefficient of t\x04r\x03 (or G\x04(r)\x03(0)\xb9r!)");
    cx d = G, sum = c_int(0);
    double f = 1;
    for(int r = 0; r <= top; r++) {
        if(r && !w) { d = cas_diff(d, ST_); f *= r; if(r % 3 == 0) d = sm(d); }
        cx v = w ? pgf_p(w, n, p, r) : cas_simplify_more(c_div(cas_subst(d, ST_, c_int(0)), f < 1e15 ? c_int((int64_t)f) : c_flt(f)));
        if(v) v = sm(v);
        if(!v || cas_error || !isfinite(lev(v, -1, 0))) { cas_error = 0; fl("(not found from here on)"); break; }
        bool say = !nw;
        for(int i = 0; i < nw; i++) say |= want[i] == r;
        sum = sm(c_add(sum, v));
        if(!say) continue;
        char b[60];
        snprintf(b, sizeof b, "P(X=%d) = " R0, r); fw(b, v);
        snprintf(b, sizeof b, "P(X=%d)=", r); S->value(plab(b), v);
        if(nw && r) { snprintf(b, sizeof b, "P(X" LE "%d) = " R0, r); fw(b, sum); }
    }
    next_part();
sums:
    PGF_KEEP();
    if(a[4][0]) {
        cx H = pgf_read(a, 4), Z, e2 = 0, v2 = 0;
        if(!H) return false;
        double h1 = lev(pgf_one(H), -1, 0);
        if(fletter(H, ST_) < 0 && fabs(h1 - 1) > 1e-9) return fail("Math ERROR", "Y's G(1) is not 1", 4);
        head("X+Y, independent");
        Z = shortest(sm(c_mul(G, H)));
        fl("Independent, so the generating functions multiply:");
        fw("G(t) = " R0 "\xa9" R1 " = " R2, G, H, Z);
        fa(plab("X+Y: G(t)="), R0, Z);
        next_part();
        if(pgf_ev(Z, "X+Y", &e2, &v2)) next_part();
        PGF_KEEP();
    }
    if(a[5][0] || a[6][0]) {
        double k = 1, c = 0;
        if((a[5][0] && !value_of(a[5], &k, 5, "A whole number")) || (a[6][0] && !value_of(a[6], &c, 6, "A whole number"))) return false;
        if(k != floor(k) || c != floor(c) || !k) return fail("Range ERROR", "Whole numbers, a not 0", 5);
        char t[60];
        snprintf(t, sizeof t, k == 1 ? "X%s%s" : "%sX%s%s", k == 1 ? c < 0 ? "" : "+" : nv(k), k == 1 ? nv(c) : c < 0 ? "" : c ? "+" : "", k == 1 ? "" : c ? nv(c) : "");
        if(k == 1) snprintf(t, sizeof t, "X%s%s", c < 0 ? "" : "+", nv(c));
        char b[120];
        snprintf(b, sizeof b, "Y = %s", t); head(b);
        fw("G(t) = E(t\x04" "aX+b\x03) = t\x04" "b\x03G(t\x04" "a\x03)");
        cx Z = tidy_or(c_mul(c_pow(T, c_int((int64_t)c)), cas_subst(G, ST_, c_pow(T, c_int((int64_t)k)))));
        fw("= " R0, Z);
        fa(plab("Y: G(t)="), R0, Z);
        if(!has) return true;
        cx ey = sm(cas_expand(c_add(c_mul(c_int((int64_t)k), E), c_int((int64_t)c)))), vy = sm(cas_expand(c_mul(c_int((int64_t)(k * k)), V)));
        fw("E(Y) = aE(X)+b = " R0 ", Var(Y) = a" SQ "Var(X) = " R1, ey, vy);
        S->value(plab("E(Y)="), ey); S->value(plab("Var(Y)="), vy);
        next_part();
    }
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Variances -----------------------------------------------------------------------------

typedef struct { double n, m, v; } sm_t;
/* a sample: its data, or n, mean and unbiased variance (fm < 0: no mean asked) */
static bool sm_read(A, int fd, int fn, int fm, int fv, char const *nm, sm_t *o, double *mem)
{
    char t[60];
    if(a[fd][0]) {
        fl_t L;
        if(!fs_list(a[fd], fd, &L, mem)) return false;
        if(L.n < 2) return fail("Range ERROR", "Two values or more", fd);
        double s = 0, q = 0;
        for(int i = 0; i < L.n; i++) { s += L.x[i]; q += L.x[i] * L.x[i]; }
        o->n = L.n; o->m = s / L.n; o->v = fmax(0, (q - s * s / L.n) / (L.n - 1));
        snprintf(t, sizeof t, "Sample%s%s", nm[0] ? " " : "", nm); head(t);
        sy("n=%d, " SGMA "x=%s, " SGMA "x" SQ "=%s, mean = %s", L.n, gg(s), gg(q), gn(o->m, 6));
        sy("s" SQ " = (%s-%s" SQ DIV "%d)" DIV "%d = %s", gg(q), gb(s), L.n, L.n - 1, gn(o->v, 6));
        an("%s%smean=%s", nm, nm[0] ? ": " : "", gn(o->m, 6)); an("%s%ss" SQ "=%s", nm, nm[0] ? ": " : "", gn(o->v, 6));
        next_part();
        return true;
    }
    if(!a[fn][0]) return fail("Missing Value", "The data, or n and s" SQ, fd);
    if(!fs_n(a, fn, &o->n)) return false;
    if(fm >= 0) { if(!a[fm][0]) return fail("Missing Value", "The sample's mean", fm); if(!value_of(a[fm], &o->m, fm, "The sample's mean")) return false; }
    if(!a[fv][0]) return fail("Missing Value", "The variance (an SD s: s" SQ ")", fv);
    if(!value_of(a[fv], &o->v, fv, "The variance")) return false;
    return o->v > 0 || fail("Range ERROR", "More than 0", fv);
}
static double f_inv(double d1, double d2, double p) { dist_t T = { D_F, d1, d2, 0 }; double x; return dm_inverse(&T, TAIL_LE, p, &x) ? x : NAN; }
static bool ci_of(A, int f, double *c) { bool h; if(!fs_num(a, f, c, &h)) return false; if(!h) { *c = 0; return true; } if(*c > 1) *c /= 100; return (*c > 0 && *c < 1) || fail("Range ERROR", "e.g. 95", f); }
/* a sample variance not given: which values of it reject H0 (the critical region) */
static bool svar_region(A, bool two, int h, double lv, double s0)
{
    double n, m = 0, vx, vy;
    bool hx, hy, hn;
    if(!fs_num(a, 2, &n, &hn) || !fs_num(a, 3, &vx, &hx) || !fs_num(a, 7, &vy, &hy)) return false;
    if(!hn || !(n >= 2)) return fail("Missing Value", "n, or the data", 2);
    double q = h == 2 ? lv / 2 : lv;
    head("The critical region");
    if(!two) {
        double df = n - 1, lo = fs_inv(D_CHI2, df, q), hi = fs_inv(D_CHI2, df, 1 - q);
        sy(CHIS " = (n-1)s" SQ DIV SIG SQ " with %s degrees of freedom", gg(df));
        for(int w = 0; w < 2; w++) if(h == 2 || h == w) {
            double c = w ? hi : lo;
            sy("Reject H0 when %s" TM "s" SQ DIV "%s %s %s", gg(df), gg(s0), w ? ">" : "<", gn(c, 5));
            sy("s" SQ " %s %s" TM "%s" DIV "%s = %s", w ? ">" : "<", gn(c, 5), gg(s0), gg(df), gn(c * s0 / df, 5));
            an("Reject if s" SQ "%s%s", w ? ">" : "<", gn(c * s0 / df, 5));
        }
        next_part();
        return true;
    }
    if(!fs_num(a, 6, &m, &hn)) return false;
    if(!hn || !(m >= 2)) return fail("Missing Value", "n of Y", 6);
    for(int w = 0; w < 2; w++) {            /* w: X's on top */
        if(h != 2 && h != w) continue;
        double du = (w ? n : m) - 1, dd = (w ? m : n) - 1, cv = f_inv(du, dd, 1 - q);
        char const *U = w ? "x" : "y", *D = w ? "y" : "x";
        sy("F = s%s" SQ DIV "s%s" SQ ", %s and %s degrees of freedom, %s%% above it: %s", U, D, gg(du), gg(dd), gg(q * 100), gn(cv, 4));
        sy("Reject H0 when s%s" SQ DIV "s%s" SQ " > %s", U, D, gn(cv, 4));
        if(!hx && !hy) an("Reject if s%s" SQ DIV "s%s" SQ ">%s", U, D, gn(cv, 4));
        else {
            double k = hx ? vx : vy, c = (w == 1) == hx ? k / cv : k * cv;
            sy("s%s" SQ " = %s, so s%s" SQ " %s %s", hx ? "x" : "y", gg(k), hx ? "y" : "x", (w == 1) == hx ? "<" : ">", gn(c, 5));
            an("Reject if s%s" SQ "%s%s", hx ? "y" : "x", (w == 1) == hx ? "<" : ">", gn(c, 5));
        }
    }
    next_part();
    return true;
}
/* 0 Test of, 1 data, 2 n, 3 s2, 4 H0 value, 5 second data, 6 n, 7 s2, 8 H1, 9 level, 10 interval % */
static bool t_svar(A, uint8_t const *ch)
{
    sm_t X, Y;
    bool two = ch[0] == 1, hm;
    double s0, lv = 0, ci;
    int h = ch[8] < 3 ? ch[8] : 0;
    char h0[60], h1[60], t[160];
    if(!fs_num(a, 4, &s0, &hm) || !ci_of(a, 10, &ci)) return false;
    bool test = two || hm;
    if(!test && !ci) return fail("Missing Value", "H0's value, or an interval's %", 4);
    if(test && !level_of(a[9], &lv, 9)) return false;
    if(!two && hm && !(s0 > 0)) return fail("Range ERROR", "More than 0", 4);
    double *mem = ML(M_A);
    if(test) {
        if(two) { snprintf(h0, sizeof h0, SIG "x" SQ "=" SIG "y" SQ); snprintf(h1, sizeof h1, SIG "x" SQ "%s" SIG "y" SQ, rel3[h]); }
        else { snprintf(h0, sizeof h0, SIG SQ "=%s", gg(s0)); snprintf(h1, sizeof h1, SIG SQ "%s%s", rel3[h], gg(s0)); }
        fs_hyp(h0, h1, two ? "where " SIG "x" SQ ", " SIG "y" SQ " are the variances of the two populations" : "where " SIG SQ " is the variance of the population");
    }
    if(test && !ci && a[2][0] && ((!a[1][0] && !a[3][0]) || (two && !a[5][0] && !a[7][0] && a[6][0] && !a[1][0]))) return svar_region(a, two, h, lv, s0);
    if(!sm_read(a, 1, 2, -1, 3, two ? "X" : "", &X, mem)) return false;
    if(X.n < 2) return fail("Range ERROR", "n: 2 or more", 2);
    if(!two) {
        double df = X.n - 1, st = df * X.v / s0;
        if(test) {
            head("Test statistic");
            sy(CHIS " = (n-1)s" SQ DIV SIG SQ " = %s" TM "%s" DIV "%s = %s", gg(df), gn(X.v, 6), gg(s0), gn(st, 5));
            an(CHIS "=%s", gn(st, 5));
            next_part();
            head("Compare with the critical value");
            sy(CHIS " with n-1 = %s degrees of freedom, %s%%, %s-tailed", gg(df), gg(lv * 100), h == 2 ? "2" : "1");
            double q = h == 2 ? lv / 2 : lv, lo = fs_inv(D_CHI2, df, q), hi = fs_inv(D_CHI2, df, 1 - q);
            bool rej = h == 0 ? st < lo : h == 1 ? st > hi : st < lo || st > hi;
            if(h == 2) snprintf(t, sizeof t, "Critical values %s, %s", gn(lo, 5), gn(hi, 5)); else snprintf(t, sizeof t, "Critical value %s", gn(h ? hi : lo, 5));
            sy_put(t); answer_text(plab(t));
            if(h == 2) sy(rej ? "%s is outside %s to %s" : "%s is between %s and %s", gn(st, 5), gn(lo, 5), gn(hi, 5)); else sy("%s %s %s", gn(st, 5), st < (h ? hi : lo) ? "<" : ">", gn(h ? hi : lo, 5));
            next_part();
            snprintf(t, sizeof t, "the variance of ___ %s %s", h == 0 ? "is less than" : h == 1 ? "is greater than" : "is different from", gg(s0));
            fs_end(rej, lv, t, "the masses");
        }
        if(ci) {
            double q = (1 - ci) / 2, lo = fs_inv(D_CHI2, df, q), hi = fs_inv(D_CHI2, df, 1 - q), l = df * X.v / hi, u = df * X.v / lo;
            snprintf(t, sizeof t, "%s%% interval for " SIG SQ, gg(ci * 100)); head(t);
            sy("(n-1)s" SQ DIV SIG SQ " is " CHIS " with %s degrees of freedom: between %s and %s", gg(df), gn(lo, 5), gn(hi, 5));
            sy("%s" DIV "%s < " SIG SQ " < %s" DIV "%s", gn(df * X.v, 6), gn(hi, 5), gn(df * X.v, 6), gn(lo, 5));
            sy("%s < " SIG SQ " < %s", gn(l, 5), gn(u, 5));
            an(SIG SQ ": (%s, %s)", gn(l, 4), gn(u, 4));
            sy("Square roots: %s < " SIG " < %s", gn(sqrt(l), 5), gn(sqrt(u), 5));
            an(SIG ": (%s, %s)", gn(sqrt(l), 4), gn(sqrt(u), 4));
            if(hm) sy("%s is %s the interval", gg(s0), s0 > l && s0 < u ? "in" : "not in");
            next_part();
        }
        head("What it assumes");
        sy("The population of ___ is Normally distributed, and the sample is random.");
        return true;
    }
    if(!sm_read(a, 5, 6, -1, 7, "Y", &Y, mem + FSN)) return false;
    if(Y.n < 2) return fail("Range ERROR", "n: 2 or more", 6);
    bool top = h == 1 || (h == 2 && X.v >= Y.v);       /* X's variance on top */
    double u = top ? X.v : Y.v, d = top ? Y.v : X.v, du = (top ? X.n : Y.n) - 1, dd = (top ? Y.n : X.n) - 1, st = u / d, q = h == 2 ? lv / 2 : lv, cv = f_inv(du, dd, 1 - q);
    char const *U = top ? "x" : "y", *D = top ? "y" : "x";
    head("Test statistic");
    sy(h == 2 ? "The greater variance on top:" : "The one H1 says is greater on top:");
    sy("F = s%s" SQ DIV "s%s" SQ " = %s" DIV "%s = %s", U, D, gn(u, 6), gn(d, 6), gn(st, 5));
    an("F=%s", gn(st, 5));
    next_part();
    head("Compare with the critical value");
    sy("F distribution, %s and %s degrees of freedom, %s%%, %s-tailed%s", gg(du), gg(dd), gg(lv * 100), h == 2 ? "2" : "1", h == 2 ? ": half of it at the top" : "");
    sy("Critical value %s", gn(cv, 4)); an("Critical value %s", gn(cv, 4));
    sy("%s %s %s", gn(st, 5), st > cv ? ">" : "<", gn(cv, 4));
    next_part();
    snprintf(t, sizeof t, h == 2 ? "the variances of ___ and ___ are different" : "the variance of ___ is %s than that of ___", h == 1 ? "greater" : "less");
    fs_end(st > cv, lv, t, "the masses from machine X");
    if(h == 2 && !(st > cv)) { head("What it is used for"); sy("The variances may be taken as equal: a t test for two means with a pooled variance can be used."); next_part(); }
    if(ci) {
        double p = (1 - ci) / 2, r = X.v / Y.v, a1 = f_inv(X.n - 1, Y.n - 1, 1 - p), b1 = f_inv(Y.n - 1, X.n - 1, 1 - p);
        snprintf(t, sizeof t, "%s%% interval for " SIG "x" SQ DIV SIG "y" SQ, gg(ci * 100)); head(t);
        sy("%s" DIV "%s to %s" TM "%s", gn(r, 5), gn(a1, 4), gn(r, 5), gn(b1, 4));
        an("(%s, %s)", gn(r / a1, 4), gn(r * b1, 4));
        next_part();
    }
    head("What it assumes");
    sy("Both populations are Normally distributed, and the samples are random and independent.");
    return true;
}

//--- Two means -----------------------------------------------------------------------------

/* 0 the way, 1 data X, 2 n, 3 mean, 4 variance, 5 data Y, 6 n, 7 mean, 8 variance, 9 H0's difference, 10 H1, 11 level, 12 interval % */
static bool t_stwo(A, uint8_t const *ch)
{
    sm_t X, Y;
    bool z = ch[0] == 1, h9, hl = a[11][0];
    double d0, lv = 0, ci;
    int h = ch[10] < 3 ? ch[10] : 0;
    char h0[60], h1[60], t[180];
    if(!fs_num(a, 9, &d0, &h9) || !ci_of(a, 12, &ci)) return false;
    if(!h9) d0 = 0;
    if(!hl && !ci) return fail("Missing Value", "Level: of the test, or an\ninterval's % below", 11);
    if(hl && !level_of(a[11], &lv, 11)) return false;
    if(hl) {
        if(d0 == 0) { snprintf(h0, sizeof h0, MU "x=" MU "y"); snprintf(h1, sizeof h1, MU "x%s" MU "y", rel3[h]); }
        else { snprintf(h0, sizeof h0, MU "x-" MU "y=%s", gg(d0)); snprintf(h1, sizeof h1, MU "x-" MU "y%s%s", rel3[h], gg(d0)); }
        fs_hyp(h0, h1, "where " MU "x and " MU "y are the population means of ___ and ___");
    }
    if(!sm_read(a, 1, 2, 3, 4, "X", &X, ML(M_A)) || !sm_read(a, 5, 6, 7, 8, "Y", &Y, ML(M_B))) return false;
    double df = X.n + Y.n - 2, se, sp2 = 0, dm = X.m - Y.m;
    if(!z && (df < 1)) return fail("Range ERROR", "n: 2 or more", 2);
    if(z) {
        head("The standard error");
        sy(ROOT "(" SIG "x" SQ DIV "n+" SIG "y" SQ DIV "m) = " ROOT "(%s" DIV "%s+%s" DIV "%s)", gn(X.v, 6), gg(X.n), gn(Y.v, 6), gg(Y.n));
        se = sqrt(X.v / X.n + Y.v / Y.n);
        sy("= %s", gn(se, 5));
    }
    else {
        head("The pooled estimate of variance");
        sp2 = ((X.n - 1) * X.v + (Y.n - 1) * Y.v) / df;
        sy("s" SQ " = ((n-1)sx" SQ "+(m-1)sy" SQ ")" DIV "(n+m-2)");
        sy("= (%s" TM "%s+%s" TM "%s)" DIV "%s = %s", gg(X.n - 1), gn(X.v, 6), gg(Y.n - 1), gn(Y.v, 6), gg(df), gn(sp2, 5));
        an("Pooled s" SQ "=%s", gn(sp2, 5));
        se = sqrt(sp2 * (1 / X.n + 1 / Y.n));
        sy("Standard error: s" ROOT "(1" DIV "n+1" DIV "m) = %s" ROOT "(1" DIV "%s+1" DIV "%s) = %s", gn(sqrt(sp2), 5), gg(X.n), gg(Y.n), gn(se, 5));
    }
    next_part();
    char const *nm = z ? "z" : "t";
    int D = z ? D_NORMAL : D_STUDENT;
    if(hl) {
        double st = (dm - d0) / se, tail = h == 2 ? lv / 2 : lv, cv = fs_inv(D, df, 1 - tail), pv = h == 0 ? fs_up(D, df, -st) : h == 1 ? fs_up(D, df, st) : 2 * fs_up(D, df, fabs(st));
        bool rej = h == 0 ? st < -cv : h == 1 ? st > cv : fabs(st) > cv;
        head("Test statistic");
        sy("%s = ((mean of X-mean of Y)-%s)" DIV "standard error", nm, gb(d0));
        sy("= (%s-%s-%s)" DIV "%s = %s", gn(X.m, 6), gb(Y.m), gb(d0), gn(se, 5), gn(st, 4));
        an("%s=%s", nm, gn(st, 4));
        next_part();
        head("Compare with the critical value");
        if(z) sy("Normal N(0, 1), %s%%, %s-tailed", gg(lv * 100), h == 2 ? "2" : "1"); else sy("t distribution, n+m-2 = %s degrees of freedom, %s%%, %s-tailed", gg(df), gg(lv * 100), h == 2 ? "2" : "1");
        char const *cs = gn(cv, 4), *ss = gn(st, 4);
        sy("Critical value %s%s", h == 0 ? "\x87" : h == 2 ? PM : "", cs);
        if(h == 0) snprintf(t, sizeof t, "%s %s \x87%s", ss, rej ? "<" : ">", cs);
        else if(h == 1) snprintf(t, sizeof t, "%s %s %s", ss, rej ? ">" : "<", cs);
        else snprintf(t, sizeof t, "|%s| %s %s", ss, rej ? ">" : "<", cs);
        sy_put(t); an("%s", t);
        sy("(or: p-value %s %s %s)", gn(pv, 4), rej ? "<" : ">", gg(lv));
        next_part();
        if(d0 == 0) snprintf(t, sizeof t, "the mean of ___ is %s that of ___", h == 0 ? "less than" : h == 1 ? "greater than" : "different from");
        else snprintf(t, sizeof t, "the mean of ___ less the mean of ___ is %s %s", h == 0 ? "less than" : h == 1 ? "more than" : "not", gg(d0));
        fs_end(rej, lv, t, "the plants with fertiliser");
    }
    if(ci) {
        double k = fs_inv(D, df, 1 - (1 - ci) / 2);
        snprintf(t, sizeof t, "%s%% interval for " MU "x-" MU "y", gg(ci * 100)); head(t);
        sy("(%s-%s) " PM " %s" TM "%s %s", gn(X.m, 6), gb(Y.m), gn(k, 4), gn(se, 5), z ? "" : "(t with the same degrees of freedom)");
        sy("%s < " MU "x-" MU "y < %s", gn(dm - k * se, 5), gn(dm + k * se, 5));
        an("(%s, %s)", gn(dm - k * se, 4), gn(dm + k * se, 4));
        bool in = dm - k * se < 0 && dm + k * se > 0;
        sy(in ? "0 is in it: the means may be equal" : "0 is not in it: evidence that the means are different");
        next_part();
    }
    head("What it assumes");
    if(z) sy(X.n >= 30 && Y.n >= 30 ? "The samples are random and independent. They are large, so their means are nearly Normal (Central Limit Theorem) and s" SQ " can stand for " SIG SQ "." : "Both populations are Normal with known variances, and the samples are random and independent.");
    else sy("Both populations are Normally distributed with equal variances (an F test can check that), and the samples are random and independent.");
    return true;
}

//--- Rank-sum and sign tests ---------------------------------------------------------------

/* P(W <= s) table for the rank sum of m of m+n: *cv the greatest c with P(W<=c) <= p; the return P(W<=w) */
static double ranksum(int m, int n, double w, double p, int *cv)
{
    int N = m + n, top = m * N - m * (m - 1) / 2, lo = m * (m + 1) / 2;
    double *c = calloc((size_t)(m + 1) * (top + 1), sizeof *c), tot = 0, s = 0, pw = 0;
    *cv = -1;
    if(!c) return NAN;
    c[0] = 1;
    for(int r = 1; r <= N; r++) for(int k = r < m ? r : m; k >= 1; k--) for(int t = top; t >= r; t--) c[k * (top + 1) + t] += c[(k - 1) * (top + 1) + t - r];
    for(int t = lo; t <= top; t++) tot += c[m * (top + 1) + t];
    for(int t = lo; t <= top; t++) { s += c[m * (top + 1) + t]; if(s / tot <= p + 1e-12) *cv = t; if(t <= w + 1e-9) pw = s / tot; }
    free(c);
    return pw;
}
/* 0 Test, 1 data X, 2 data Y, 3 median, 4 rank sum or number above, 5 m, 6 n, 7 H1, 8 level */
static bool t_srank(A, uint8_t const *ch)
{
    bool sign = ch[0] == 1, hw, hm;
    double lv, w0, med;
    int h = ch[7] < 3 ? ch[7] : 0;
    char h0[60], h1[70], t[420];
    if(!level_of(a[8], &lv, 8) || !fs_num(a, 4, &w0, &hw) || !fs_num(a, 3, &med, &hm)) return false;
    double tail = h == 2 ? lv / 2 : lv;
    if(sign) {
        int up = 0, dn = 0, z = 0;
        bool pairs = a[1][0] && a[2][0];
        if(!hm) med = 0;
        snprintf(h0, sizeof h0, pairs ? "median difference = %s" : "median = %s", gg(med));
        snprintf(h1, sizeof h1, pairs ? "median difference %s %s" : "median %s %s", rel3[h], gg(med));
        fs_hyp(h0, h1, "(of the population) If H0 is true, each value is above or below with probability " "1\xb9" "2");
        head("Count the signs");
        if(a[1][0]) {
            fl_t P, Q;
            if(!fs_list(a[1], 1, &P, ML(M_A)) || (pairs && !fs_list(a[2], 2, &Q, ML(M_B)))) return false;
            if(pairs && P.n != Q.n) return fail("Dimension ERROR", "As many values in each list", 2);
            int k = snprintf(t, sizeof t, "Signs:");
            for(int i = 0; i < P.n; i++) { double d = P.x[i] - (pairs ? Q.x[i] : 0) - med; if(fabs(d) < 1e-11) z++; else if(d > 0) up++; else dn++; if(k < 400) k += snprintf(t + k, sizeof t - k, " %s", fabs(d) < 1e-11 ? "0" : d > 0 ? "+" : "\x87"); }
            sy(pairs ? "First data - second data%s" : "Value - %s", pairs ? "" : gb(med));
            sy_put(t);
        }
        else {
            double n;
            if(!hw) return fail("Missing Value", "The data, or how many are above", 1);
            if(!fs_n(a, 6, &n)) return false;
            if(w0 < 0 || w0 > n || w0 != floor(w0)) return fail("Range ERROR", "From 0 to n", 4);
            up = (int)w0; dn = (int)n - up;
        }
        int n = up + dn, k = h == 0 ? up : h == 1 ? dn : up < dn ? up : dn;
        if(!n) return fail("Range ERROR", "All equal to the median", 1);
        sy("%d above, %d below%s", up, dn, z ? ", those equal left out" : "");
        an("+: %d, \x87: %d, n=%d", up, dn, n);
        next_part();
        head("The probability");
        dist_t B = { D_BINOMIAL, n, 0.5, 0 };
        double p = dm_prob(&B, TAIL_LE, k, 0);
        sy("X~B(%d, 0.5)", n);
        sy(h == 2 ? "The fewer of the two: P(X" LE "%d) = %s" : "H1 makes these few: P(X" LE "%d) = %s", k, gn(p, 4));
        an("P(X" LE "%d)=%s", k, gn(p, 4));
        bool rej = p <= tail;
        sy("%s %s %s%s", gn(p, 4), rej ? "<" : ">", gg(tail), h == 2 ? " (half of the level at each end)" : "");
        int c = -1;
        while(c < n && dm_prob(&B, TAIL_LE, c + 1, 0) <= tail) c++;
        if(c >= 0) sy("Critical region X" LE "%d%s", c, h == 2 ? " (of the fewer sign)" : ""); else sy("No critical region: n is too small");
        next_part();
        snprintf(t, sizeof t, "the median ___ %s %s", h == 0 ? "is less than" : h == 1 ? "is greater than" : "is not", gg(med));
        fs_end(rej, lv, t, "waiting time");
        head("What it assumes");
        sy("Only that the values are independent. It uses the signs, not how far off they are, so it is less powerful than a Wilcoxon test.");
        return true;
    }
    double m, n, R = NAN;
    if(a[1][0]) {
        fl_t P, Q;
        if(!fs_list(a[1], 1, &P, ML(M_A))) return false;
        if(!a[2][0]) return fail("Missing Value", "The second sample's data", 2);
        if(!fs_list(a[2], 2, &Q, ML(M_B))) return false;
        m = P.n; n = Q.n;
        fs_hyp("same median", h == 2 ? "medians differ" : h ? "X's is greater" : "X's is less", "(H0: the two populations are the same)");
        head("Rank all the values together");
        double rx = 0, ry = 0;
        bool ties = false;
        for(int s = 0; s < 2; s++) {
            fl_t *L = s ? &Q : &P;
            int k = snprintf(t, sizeof t, s ? "Ranks of Y:" : "Ranks of X:");
            for(int i = 0; i < L->n; i++) {
                int less = 0, eq = 0;
                for(int j = 0; j < P.n + Q.n; j++) { double e = (j < P.n ? P.x[j] : Q.x[j - P.n]) - L->x[i]; if(fabs(e) < 1e-11) eq++; else if(e < 0) less++; }
                double r = less + (eq + 1) / 2.0;
                ties |= eq > 1;
                *(s ? &ry : &rx) += r;
                if(k < 400) k += snprintf(t + k, sizeof t - k, " %s%s", gg(r), i < L->n - 1 ? "," : "");
            }
            sy_put(t);
        }
        if(ties) sy("(equal values share the mean of their ranks)");
        sy("Sum for X = %s, for Y = %s", gg(rx), gg(ry));
        sy("Check: together %s = N(N+1)" DIV "2", gg(rx + ry));
        an("X: %s, Y: %s", gg(rx), gg(ry));
        next_part();
        R = m <= n ? rx : ry;
        if(m > n) { double q = m; m = n; n = q; if(h < 2) h = !h; }
    }
    else {
        if(!hw) return fail("Missing Value", "The two samples, or the rank sum", 1);
        if(!fs_n(a, 5, &m) || !fs_n(a, 6, &n)) return false;
        R = w0;
        if(m > n) return fail("Range ERROR", "m: the smaller sample, whose\nranks were added", 5);
        fs_hyp("same median", h == 2 ? "medians differ" : h ? "the first's is greater" : "the first's is less", "(H0: the two populations are the same)");
        if(R < m * (m + 1) / 2 || R > m * (m + 1) / 2 + m * n) return fail("Range ERROR", "That rank sum isn't possible", 4);
    }
    double O = m * (m + n + 1) - R, W_ = h == 0 ? R : h == 1 ? O : fmin(R, O);
    head("Test statistic");
    sy("The smaller sample has m = %s, the other n = %s; its rank sum is Rm = %s", gg(m), gg(n), gg(R));
    sy("m(m+n+1)-Rm = %s" TM "%s-%s = %s", gg(m), gg(m + n + 1), gg(R), gg(O));
    sy(h == 2 ? "W is the smaller: W = %s" : "H1 makes this one small: W = %s", gg(W_));
    an("W=%s", gg(W_));
    next_part();
    if(m <= 25 && n <= 25) {
        int cv;
        double p = ranksum((int)m, (int)n, W_, tail, &cv);
        if(!isfinite(p)) return fail("Memory ERROR", NULL, -1);
        head("Compare with the critical value");
        sy("Rank-sum table, m = %s, n = %s, %s%%, %s-tailed", gg(m), gg(n), gg(lv * 100), h == 2 ? "2" : "1");
        if(cv < 0) { sy("No critical value: the samples are too small"); an("No critical value"); }
        else { sy("Critical value %d: reject H0 when W is %d or less", cv, cv); sy("%s %s %d", gg(W_), W_ <= cv ? LE : ">", cv); an("%s%s%d", gg(W_), W_ <= cv ? LE : ">", cv); }
        sy("(P(W" LE "%s) = %s)", gg(W_), gn(p, 4));
        next_part();
        snprintf(t, sizeof t, "the median of ___ is %s that of ___", h == 2 ? "different from" : (h == 0) == (ch[7] == 0) ? ch[7] == 0 ? "less than" : "greater than" : ch[7] == 0 ? "less than" : "greater than");
        fs_end(cv >= 0 && W_ <= cv, lv, t, "the first group");
    }
    head("Large samples: Normal");
    double mu = m * (m + n + 1) / 2, va = m * n * (m + n + 1) / 12, st = (W_ + 0.5 - mu) / sqrt(va), zc = fs_inv(D_NORMAL, 0, 1 - tail);
    sy("Mean m(m+n+1)" DIV "2 = %s, variance mn(m+n+1)" DIV "12 = %s", gg(mu), gn(va, 6));
    sy("W is whole, so add 0.5: z = (%s+0.5-%s)" DIV ROOT "%s = %s", gg(W_), gg(mu), gn(va, 6), gn(st, 4));
    an("Normal: z=%s", gn(st, 4));
    sy("%s %s \x87%s", gn(st, 4), st < -zc ? "<" : ">", gn(zc, 4));
    if(m > 25 || n > 25) { next_part(); snprintf(t, sizeof t, "the median of ___ is %s that of ___", h == 2 ? "different from" : ch[7] == 0 ? "less than" : "greater than"); fs_end(st < -zc, lv, t, "the first group"); }
    else { sy("(use this one for samples beyond the table)"); next_part(); }
    head("What it assumes");
    sy("The two populations have the same shape, and the samples are random and independent. They need not be Normal.");
    return true;
}

//--- Estimators ----------------------------------------------------------------------------

#define TIDY(e) shortest(cas_simplify_more(e))
static cx es_tidy1(cx e) { cx q = cas_factor(cas_together(cas_expand(e))); if(q && !cas_error) return q; cas_error = 0; return TIDY(cas_together(e)); }
/* in one fraction with its factors taken out; the CAS's work is given back */
static cx es_tidy(cx e)
{
    cas_mark_t m = cas_mark();
    cx r = es_tidy1(e);
    cas_work_reset();
    cas_keep(m, &r, 1);
    return r;
}
/* the multipliers of many values: c[i] of them with k[i], or k a formula in R for r = 1 to c[0]. The sum of the
   multipliers and of their squares, with the rows that say so */
static bool estm_sums(cx const *k, int n, cx const *c, int nc, int f, char const *T, cx *s1, cx *s2)
{
    bool form = n == 1 && nc == 1 && !c_free_of(k[0], 17);
    cx tot = c_int(0);
    for(int i = 0; i < nc; i++) tot = c_add(tot, c[i]);
    if(n > 1 && n != nc) return fail("Dimension ERROR", "A number of values for each\nmultiplier: 2,N-2", 9);
    head(T);
    *s1 = *s2 = c_int(0);
    if(form) {
        fw("T = the sum of (" R0 ")\xa9(value number r), for r = 1 to " R1, k[0], c[0]);
        *s1 = cas_sumseries(k[0], 17, c_int(1), c[0]);
        *s2 = cas_sumseries(sm(cas_expand(c_mul(k[0], k[0]))), 17, c_int(1), c[0]);
        if(!*s1 || !*s2 || cas_error) { cas_error = 0; return fail("Math ERROR", "That can't be added up here", f); }
    }
    else for(int i = 0; i < n; i++) {
        cx m = n > 1 ? c[i] : tot;
        fw(R0 " values, each times " R1, m, k[i]);
        *s1 = c_add(*s1, c_mul(m, k[i])); *s2 = c_add(*s2, c_mul(m, c_mul(k[i], k[i])));
    }
    *s1 = shortest(cas_simplify_more(cas_expand(*s1)));
    *s2 = es_tidy(*s2);
    if(cas_error) return fail("Math ERROR", NULL, f);
    fw("Sum of the multipliers = " R0, *s1);
    fw("Sum of their squares = " R0, *s2);
    return true;
}
/* what makes E(T) = th: one letter of the multipliers */
static bool t_sestm(A, uint8_t const *ch)
{
    bool ok = true;
    cx X = c_sym(S_X);
    char b[90];
    if(ch[0] == 1) {                        /* the largest of n: 5 F(x) or f, 6 from, 7 to, 8 n */
        cx F = 0, lo = 0, hi = 0, n = 0;
        for(int i = 5; i < 9; i++) if(!a[i][0]) return fail("Missing Value", i == 5 ? "F(x): the cdf, e.g. x/A" : i == 8 ? "n: N, or a number" : "The least and greatest x", i);
        F = fparse(a[5], 5, &ok, false);
        if(ok) lo = fparse(a[6], 6, &ok, false);
        if(ok) hi = fparse(a[7], 7, &ok, false);
        if(ok) n = fparse(a[8], 8, &ok, false);
        if(!ok) return false;
        if(fabs(lev(cas_subst(F, S_X, hi), -1, 0) - 1) > 1e-9 || fabs(lev(cas_subst(F, S_X, lo), -1, 0)) > 1e-9) return fail("Math ERROR", "F must go from 0 to 1 there", 5);
        head("The distribution of the largest");
        fl("M is x or less when all n values are x or less:");
        cx G = c_pow(F, n), g = cas_simplify_more(cas_diff(G, S_X));
        fw("P(M" LE "x) = (F(x))\x04n\x03 = " R0, G);
        fw("its density: " R0, g);
        fa(plab("M: F(x)="), R0, G); fa("  ", "f(x)=" R0, g);
        if(cas_error) return fail("Math ERROR", NULL, 5);
        next_part();
        /* F = (x/h)^k: worked out for a letter n too; else by integration */
        cx E[2] = { 0, 0 };
        cx wd = sm(c_sub(hi, lo)), r = cas_simplify_more(c_div(c_mul(c_sub(X, lo), cas_diff(F, S_X)), F));    /* k = (x-lo)F'/F constant: F = ((x-lo)/w)^k */
        cas_error = 0;
        head("Its mean and variance");
        cx K = r && c_free_of(r, S_X) ? sm(c_mul(r, n)) : 0, one = c_int(1), k1 = K ? c_add(K, one) : 0, k2 = K ? c_add(K, c_int(2)) : 0, V = 0;
        bool sy_ = K && fletter(K, -1) >= 0;      /* n a letter: kept in factors */
        if(K) {
            V = c_div(c_mul(K, c_powi(wd, 2)), c_mul(k2, c_powi(k1, 2)));
            if(!sy_) V = shortest(cas_simplify_more(V));
            E[0] = shortest(cas_simplify_more(cas_together(c_add(lo, c_div(c_mul(wd, K), k1)))));
            E[1] = c_is(lo, 0) ? shortest(sm(c_div(c_mul(K, c_powi(hi, 2)), k2))) : 0;
        }
        for(int j = 0; j < 2; j++) {
            if(!K) { cx I = fs_int(cas_expand(cas_simplify_more(c_mul(c_powi(X, j + 1), g)))); if(I && !cas_error) E[j] = shortest(sm(cas_expand(c_sub(cas_subst(I, S_X, hi), cas_subst(I, S_X, lo))))); }
            if((!K && !E[j]) || cas_error) return fail("Math ERROR", "Not found with a letter: put\na number for n", 8);
            if(E[j]) fw(j ? "E(M" SQ ") = " INTG "x" SQ "f(x)dx = " R0 : "E(M) = " INTG "xf(x)dx = " R0, E[j]);
        }
        if(!V) V = shortest(cas_simplify_more(cas_together(c_sub(E[1], c_mul(E[0], E[0])))));
        fw("Var(M) = E(M" SQ ")-E(M)" SQ " = " R0, V);
        S->value(plab("E(M)="), E[0]); S->value(plab("Var(M)="), V);
        next_part();
        int l = fletter(hi, -1);
        if(l >= 0) {
            cx th = c_sym(l), c = cas_simplify_more(c_div(E[0], th));
            head("Biased or not");
            cx bi = shortest(cas_simplify_more(cas_together(c_sub(E[0], th))));
            fw("Bias = E(M)-" R0 " = " R1, th, bi);
            S->value(plab("Bias="), bi);
            if(c_is(bi, 0)) answer_text(plab("Unbiased"));
            else if(c_free_of(c, l)) {
                bool z0 = c_is(lo, 0);
                cx k = sy_ && z0 ? c_div(k1, K) : shortest(cas_simplify_more(c_pow(c, c_int(-1)))), kv = sy_ && z0 ? c_div(c_powi(hi, 2), c_mul(K, k2)) : shortest(cas_simplify_more(c_mul(c_mul(k, k), V)));
                fw("E(M) = " R0 "\xa9" R1 ", so " R2 "M is unbiased", c, th, k);
                fa(plab("Unbiased: "), "(" R0 ")M", k);
                fw("its variance: (" R0 ")" SQ "Var(M) = " R1, k, kv);
                fa("     ", "variance " R0, kv);
            }
            else {                          /* E(M) = p a+q: (M-q)/p */
                cx p = sm(cas_diff(E[0], l)), q = sm(cas_expand(c_sub(E[0], c_mul(p, th))));
                if(!cas_error && c_free_of(p, l) && c_free_of(q, l)) { fw("E(M) = " R0 "\xa9" R1 "+(" R2 "): take away and divide", p, th, q); fa(plab("Unbiased: "), FRA("M-(" R0 ")", R1), shortest(q), p); }
            }
            if(!c_free_of(n, SN_)) { cas_error = 0; double z = lev(cas_subst(bi, SN_, c_int(1000000)), -1, 0), v = lev(cas_subst(V, SN_, c_int(1000000)), -1, 0); if(fabs(z) < 1e-3 && fabs(v) < 1e-3) { fl("As n grows the bias and the variance both go to 0: M is consistent"); answer_text(plab("Consistent")); } }
        }
        return !cas_error || fail("Math ERROR", NULL, 5);
    }
    /* 1 E(X), 2 Var(X), one or a list; 3, 4 the multipliers of two estimators */
    cx mu[12], va[12], k[2][12];
    int nm = 0, nv_ = 0, nk[2] = { 0, 0 };
    if(!(nm = fs_cxs(a[1], 1, mu, 12)) || !(nv_ = fs_cxs(a[2], 2, va, 12))) return false;
    cx V[2] = { 0, 0 };
    int l = fletter(mu[0], -1), un[2] = { 0, 0 };
    if(l < 0) return fail("Syntax ERROR", "E(X): with the letter that is\nestimated, e.g. M", 1);
    cx th = c_sym(l);
    cx cnt[12];                             /* V200FMOPTS: how many of each */
    int nc = a[9][0] ? fs_cxs(a[9], 9, cnt, 12) : 0;
    if(a[9][0] && !nc) return false;
    if(nc && (nm > 1 || nv_ > 1)) return fail("Math ERROR", "How many of each: with one\nmean and one variance", 9);
    for(int t = 0; t < 2; t++) {
        if(t && !a[4][0]) break;
        if(!(nk[t] = fs_cxs(a[3 + t], 3 + t, k[t], 12))) return false;
        int n = nk[t];
        if((nm > 1 && nm != n) || (nv_ > 1 && nv_ != n)) return fail("Dimension ERROR", "One mean and variance for all,\nor one for each multiplier", nm > 1 ? 1 : 2);
        cx E = c_int(0), W_ = c_int(0), sk = c_int(0), sq = c_int(0);
        for(int i = 0; i < n; i++) { E = c_add(E, c_mul(k[t][i], mu[nm > 1 ? i : 0])); W_ = c_add(W_, c_mul(c_mul(k[t][i], k[t][i]), va[nv_ > 1 ? i : 0])); sk = c_add(sk, k[t][i]); sq = c_add(sq, c_mul(k[t][i], k[t][i])); }
        snprintf(b, sizeof b, a[4][0] ? "T%s: its mean" : "The mean of T", t ? S2 : S1);
        if(nc) {
            if(!estm_sums(k[t], n, cnt, nc, 3 + t, b, &sk, &sq)) return false;
            E = cas_simplify_more(c_mul(sk, mu[0])); W_ = c_mul(sq, va[0]);
        }
        else { E = sm(cas_expand(E)); W_ = sm(cas_expand(W_)); head(b); }
        if(n <= 6 && !nc) {
            static char const *const RF[6] = { R0, R1, R2, R3, R4, R5 };
            int o = snprintf(b, sizeof b, "T =");
            for(int i = 0; i < n; i++) o += snprintf(b + o, sizeof b - o, "%s%s(X%s)", i ? "+" : " ", RF[i], sub_n(i + 1));
            fw(b, k[t][0], n > 1 ? k[t][1] : 0, n > 2 ? k[t][2] : 0, n > 3 ? k[t][3] : 0, n > 4 ? k[t][4] : 0, n > 5 ? k[t][5] : 0);
        }
        if(nm == 1) fw("E(T) = (" R0 ")E(X) = " R1, sm(sk), E); else fw("E(T) = " R0, E);
        cx bi = sm(cas_expand(c_sub(E, th)));
        int f = -1;
        for(int i = 0; i < 26 && f < 0; i++) if(i != l && !(nc && (i == 13 || i == 17))) for(int j = 0; j < n; j++) if(!c_free_of(k[t][j], i)) f = i;
        if(f >= 0 && !c_is(bi, 0)) {
            cx r = c_free_of(bi, f) ? 0 : lin1(bi, f);
            if(!r || cas_error) { cas_error = 0; return fail("Math ERROR", "No value makes it unbiased", 3 + t); }
            r = shortest(cas_simplify_more(r));
            fw("Unbiased when E(T) = " R0 ": " R1 " = " R2, th, c_sym(f), r);
            fa(plab("Unbiased when "), R0 " = " R1, c_sym(f), r);
            if(nc) { sq = es_tidy(cas_subst(sq, f, r)); W_ = c_mul(sq, va[0]); }
            else W_ = sm(cas_expand(cas_subst(W_, f, r)));
            un[t] = 1;
            int f2 = -1;
            for(int i = 0; i < 26 && f2 < 0; i++) if(i != l && i != f && !(nc && i == 13) && !c_free_of(r, i)) f2 = i;
            f = f2;
        }
        else {
            fw("Bias = E(T)-" R0 " = " R1, th, bi);
            if(c_is(bi, 0)) { answer_text(plab("Unbiased")); un[t] = 1; }
            else { S->value(plab("Bias="), bi); cx c = cas_simplify_more(c_div(E, th)); if(c_free_of(c, l) && !c_is(c, 0)) { fw(R0 "T is unbiased", shortest(cas_simplify_more(c_pow(c, c_int(-1))))); fa("     ", R0 "T is unbiased", shortest(cas_simplify_more(c_pow(c, c_int(-1))))); } }
        }
        next_part();
        head("Its variance");
        fl("Independent: Var(T) is the sum of (multiplier)" SQ "\xa9variance");
        fw("Var(T) = " R0, W_);
        S->value(plab("Var(T)="), W_);
        if(nc && f >= 0 && !c_free_of(sq, f)) {      /* least: worked on the sum of the squares alone */
            cx d = sm(cas_expand(cas_diff(sq, f))), p = sm(cas_diff(d, f)), r = p && c_free_of(p, f) ? es_tidy(c_div(c_neg(cas_subst(d, f, c_int(0))), p)) : 0;
            if(r && !cas_error) {
                cx w = c_mul(es_tidy(cas_subst(sq, f, r)), va[0]);
                fw("Least when the derivative of its multiplier is 0: " R0 " = 0", d);
                fw(R0 " = " R1 ", then Var(T) = " R2, c_sym(f), r, w);
                fa(plab("Least when "), R0 " = " R1, c_sym(f), r);
                fa("     ", "Var(T) = " R0, w);
                W_ = w;
            }
            cas_error = 0;
        }
        else if(f >= 0 && !c_free_of(W_, f)) {
            cx d = sm(cas_expand(cas_diff(W_, f))), r = lin1(d, f);
            if(r && !cas_error) {
                r = shortest(cas_simplify_more(r));
                fw("Least when its derivative is 0: " R0 " = 0", d);
                cx w = shortest(cas_simplify_more(cas_expand(cas_subst(W_, f, r))));
                fw(R0 " = " R1 ", then Var(T) = " R2, c_sym(f), r, w);
                fa(plab("Least when "), R0 " = " R1, c_sym(f), r);
                fa("     ", "Var(T) = " R0, w);
                W_ = w;
            }
            cas_error = 0;
        }
        V[t] = W_;
        if(un[t] && !c_free_of(W_, 13)) { double z = lev(W_, 13, 1e7), y = lev(W_, 13, 1e3); if(fabs(z) < 1e-3 * fabs(y)) { fl("As n grows its variance goes to 0, so T is consistent too"); answer_text(plab("Consistent")); } }
        cas_error = 0;
        next_part();
    }
    if(V[1]) {
        double p = lev(V[0], -1, 0), q = lev(V[1], -1, 0);
        head("Which is better?");
        fw("Var(T" S1 ") = " R0 ", Var(T" S2 ") = " R1, V[0], V[1]);
        int fr = 0, sg = 0;                 /* from which n on the better one stays the better one */
        if(!c_free_of(c_add(V[0], V[1]), 13)) for(int i = 1000; i >= 2; i--) {
            double x = lev(V[0], 13, i), y = lev(V[1], 13, i);
            int g = !isfinite(x + y) || fabs(x - y) < 1e-12 * (fabs(x) + fabs(y)) ? 0 : x < y ? 1 : -1;
            if(i == 1000) sg = g;
            if(!g && sg) { snprintf(b, sizeof b, "(When n = %d they are equally good.)", i); fl(b); continue; }
            if(g != sg) { fr = i + 1; break; }
        }
        if(sg) { p = sg > 0 ? 0 : 1; q = 1 - p; }
        if(un[0] && un[1] && isfinite(p) && isfinite(q)) {
            if(fabs(p - q) < 1e-12 * (fabs(p) + fabs(q))) { fl("The same variance: neither is better"); answer_text(plab("Equally good")); }
            else { fl(p < q ? "Both unbiased, and T" S1 " has the smaller variance" : "Both unbiased, and T" S2 " has the smaller variance"); if(fr) { snprintf(b, sizeof b, "T%s is better for n" GE "%d", p < q ? S1 : S2, fr); fl(b); answer_text(plab(b)); } else answer_text(plab(p < q ? "T" S1 " is better" : "T" S2 " is better")); cx r = cas_simplify_more(p < q ? c_div(V[0], V[1]) : c_div(V[1], V[0])); if(!cas_error && fletter(r, -1) < 0) fw("(relative efficiency " R0 ")", r); cas_error = 0; }
        }
        else { fl("The unbiased one is preferred, if its variance isn't much greater"); if(un[0] != un[1]) answer_text(plab(un[0] ? "T" S1 ": it is unbiased" : "T" S2 ": it is unbiased")); }
    }
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- A line from Sxx, Syy, Sxy; the residual sum of squares --------------------------------

/* 0 n, 1 mean x, 2 mean y, 3 Sxx, 4 Syy, 5 Sxy, 6 the line, 7 RSS, 8 r, 9 estimate at x, 10 a point */
static bool t_frss(A)
{
    double n, mx, my, xx, yy, xy, rs, r, at, b = NAN, c = NAN;
    bool hn, hx, hy, h3, h4, h5, h7, hr, ha, ok = true;
    if(!fs_num(a, 0, &n, &hn) || !fs_num(a, 1, &mx, &hx) || !fs_num(a, 2, &my, &hy) || !fs_num(a, 3, &xx, &h3) || !fs_num(a, 4, &yy, &h4) || !fs_num(a, 5, &xy, &h5)
        || !fs_num(a, 7, &rs, &h7) || !fs_num(a, 8, &r, &hr) || !fs_num(a, 9, &at, &ha)) return false;
    if((h3 && !(xx > 0)) || (h4 && !(yy > 0))) return fail("Range ERROR", "Sxx and Syy: more than 0", h3 && !(xx > 0) ? 3 : 4);
    if(h7 && !(rs >= 0)) return fail("Range ERROR", "RSS: 0 or more", 7);
    if(hr && !(fabs(r) <= 1)) return fail("Range ERROR", "r: -1 to 1", 8);
    bool hb = false, hc = false, line = a[6][0];
    if(line) {
        cx e = fparse(a[6], 6, &ok, false);
        if(!ok) return false;
        if(c_type(e) == C_REL) e = c_arg(e, 1);
        c = ev_at(e, S_X, 0, -1, 0); b = ev_at(e, S_X, 1, -1, 0) - c;
        if(!isfinite(b) || fabs(ev_at(e, S_X, 3, -1, 0) - c - 3 * b) > 1e-9 * (1 + fabs(b) + fabs(c))) return fail("Syntax ERROR", "The line: y=1.2x+3", 6);
        hb = hc = true;
    }
    head("What the values give");
    if(line) sy("The line's gradient: b = %s", gg(b));
    bool said = false;
    for(int go = 0; go < 6; go++) {
        if(!hb && h5 && h3) { b = xy / xx; hb = said = true; sy("b = Sxy" DIV "Sxx = %s" DIV "%s = %s", gb(xy), gg(xx), g5(b)); }
        if(!hb && hr && h3 && h4) { b = r * sqrt(yy / xx); hb = said = true; sy("b = r" ROOT "(Syy" DIV "Sxx) = %s" TM ROOT "(%s" DIV "%s) = %s", gb(r), gg(yy), gg(xx), g5(b)); }
        if(!h5 && hb && h3) { xy = b * xx; h5 = said = true; sy("Sxy = b" TM "Sxx = %s" TM "%s = %s", g5(b), gg(xx), g5(xy)); }
        if(!h3 && hb && h5 && b != 0) { xx = xy / b; h3 = said = true; sy("Sxx = Sxy" DIV "b = %s" DIV "%s = %s", gg(xy), gb(b), g5(xx)); }
        if(!h7 && h4 && h3 && h5) {
            rs = yy - xy * xy / xx; h7 = said = true;
            if(rs < -1e-9 * yy) return fail("Range ERROR", "Check the values: Sxy" SQ " can't be\nmore than Sxx" TM "Syy", 5);
            if(rs < 1e-12 * yy) rs = 0;
            sy("RSS = Syy-Sxy" SQ DIV "Sxx = %s-%s" SQ DIV "%s = %s", gg(yy), gb(xy), gg(xx), g5(rs));
        }
        if(!h7 && h4 && hr) { rs = yy * (1 - r * r); h7 = said = true; sy("RSS = Syy(1-r" SQ ") = %s(1-%s" SQ ") = %s", gg(yy), gb(r), g5(rs)); }
        if(!h4 && h7 && h3 && h5) { yy = rs + xy * xy / xx; h4 = said = true; sy("RSS = Syy-Sxy" SQ DIV "Sxx, so Syy = %s+%s" SQ DIV "%s = %s", gg(rs), gb(xy), gg(xx), g5(yy)); }
        if(!h4 && h7 && hr && fabs(r) < 1) { yy = rs / (1 - r * r); h4 = said = true; sy("RSS = Syy(1-r" SQ "), so Syy = %s" DIV "(1-%s" SQ ") = %s", gg(rs), gb(r), g5(yy)); }
        if(!h3 && h7 && h4 && h5 && yy > rs) { xx = xy * xy / (yy - rs); h3 = said = true; sy("RSS = Syy-Sxy" SQ DIV "Sxx, so Sxx = %s" SQ DIV "(%s-%s) = %s", gb(xy), gg(yy), gg(rs), g5(xx)); }
        if(!h5 && h7 && h4 && h3 && hr) { xy = (r < 0 ? -1 : 1) * sqrt(xx * (yy - rs)); h5 = said = true; sy("Sxy" SQ " = Sxx(Syy-RSS): Sxy = %s", g5(xy)); }
    }
    if(h7 && h4 && rs > yy * (1 + 1e-9)) return fail("Range ERROR", "RSS can't be more than Syy", 7);
    if(!said && !hb && !h7) return fail("Missing Value", "Two or three of Sxx, Syy, Sxy,\nthe line, RSS and r", 3);
    if(a[7][0] == 0 && h7) an("RSS=%s", g5(rs));
    if(!a[3][0] && h3) an("Sxx=%s", g5(xx));
    if(!a[4][0] && h4) an("Syy=%s", g5(yy));
    if(!a[5][0] && h5) an("Sxy=%s", g5(xy));
    next_part();
    if(!hr && h4 && ((h3 && h5) || h7)) {
        head("Correlation coefficient r");
        double q = h3 && h5 ? xy / sqrt(xx * yy) : sqrt(fmax(0, 1 - rs / yy));
        if(h3 && h5) sy("r = Sxy" DIV ROOT "(Sxx" TM "Syy) = %s" DIV ROOT "(%s" TM "%s) = %s", gg(xy), gg(xx), gg(yy), gn(q, 4));
        else {
            sy("RSS = Syy(1-r" SQ "): r" SQ " = 1-%s" DIV "%s = %s", gg(rs), gg(yy), gn(q * q, 5));
            if(hb && b < 0) q = -q;
            sy(hb ? "r has the sign of the gradient: r = %s" : "r = %s, or minus this if the line goes down", gn(q, 4));
        }
        an("r=%s", gn(q, 4));
        sy("r" SQ " = %s: the part of the variation in y that the line explains.", gn(q * q, 4));
        next_part();
    }
    if(hb && !hc && hx && hy) {
        c = my - b * mx; hc = true;
        head("The regression line of y on x");
        sy("a = y mean-b" TM XBAR " = %s-%s" TM "%s = %s", gg(my), gb(b), gb(mx), g5(c));
        char q[80];
        snprintf(q, sizeof q, "y=%s%s%sx", g5(c), b < 0 ? "\x87" : "+", g5(fabs(b)));
        sy_put(q);
        an("%s", q);
        next_part();
    }
    else if(hb && !hc) { an("b=%s", g5(b)); if(hx || hy) sy("(The line needs both means.)"); }
    if(hc && line && hx != hy) {
        head("The other mean");
        sy("The line goes through (" XBAR ", y mean):");
        double v = hx ? c + b * mx : (my - c) / b;
        sy(hx ? "y mean = %s" : XBAR " = %s", g5(v));
        an(hx ? "y mean=%s" : XBAR "=%s", g5(v));
        next_part();
    }
    if(ha) {
        if(!hc) return fail("Missing Value", "The means, or the line", 1);
        head("Estimate y");
        sy("y = %s%s%s" TM "%s = %s", g5(c), b < 0 ? "\x87" : "+", g5(fabs(b)), gb(at), g5(c + b * at));
        sy("Reliable only if x = %s is inside the data.", gg(at));
        an("y=%s", gn(c + b * at, 5));
        next_part();
    }
    if(a[10][0]) {
        fl_t p;
        if(!hc) return fail("Missing Value", "The means, or the line", 1);
        if(!fs_list(a[10], 10, &p, ML(M_C))) return false;
        if(p.n != 2) return fail("Syntax ERROR", "Point: x,y", 10);
        double f = c + b * p.x[0], e = p.x[1] - f;
        head("Residual");
        sy("The line gives y = %s at x = %s", g5(f), gg(p.x[0]));
        sy("Residual = observed-predicted = %s-%s = %s", gg(p.x[1]), gb(f), g5(e));
        an("Residual=%s", g5(e));
        if(h7 && rs > 0) sy("Its square, %s, is %s%% of the RSS.", g5(e * e), gn(100 * e * e / rs, 3));
        next_part();
    }
    if(hn && h7 && n > 2) { head("Mean square of the residuals"); sy("RSS" DIV "(n-2) = %s" DIV "%s = %s", g5(rs), gg(n - 2), g5(rs / (n - 2))); next_part(); }
    head("Is a line a good model?");
    sy("The residuals add up to 0. A small RSS (near 0 beside Syy) means the points are close to the line.");
    sy("If the residuals go up then down (a pattern, not random), a straight line is not a good model.");
    sy("A point with a much bigger residual than the others may be an outlier.");
    return true;
}

//--- A test of p from the tries needed; n from the two errors ----------------------------------

static double nb_ge(double r, double p, double j)       /* P(X>=j): fewer than r successes in the first j-1 tries */
{
    if(j <= r) return 1;
    if(r == 1) return pow(1 - p, j - 1);
    dist_t B = { D_BINOMIAL, j - 1, p, 0 };
    return dm_prob(&B, TAIL_LE, r - 1, 0);
}
/* t_fptest's rows: X the number of the try with success number n (1: the first) */
static bool fp_geo(A, uint8_t const *ch)
{
    double p, lv, x, r, p1, c = NAN, d = NAN, lo = -INFINITY, hi = INFINITY;
    bool h, hx, hr, ht, hc, hd;
    int h1 = ch[2] < 3 ? ch[2] : 0, given = ch[8] < 4 ? ch[8] : 0;
    if(!a[1][0]) return fail("Missing Value", "H0's value", 1);
    if(!fs_num(a, 1, &p, &h) || !level_of(a[3], &lv, 3) || !fs_num(a, 4, &x, &hx) || !fs_num(a, 5, &r, &hr) || !fs_num(a, 7, &p1, &ht) || !fs_num(a, 9, &c, &hc) || !fs_num(a, 10, &d, &hd)) return false;
    if(!hr) r = 1;
    if(!(r >= 1 && r == floor(r))) return fail("Range ERROR", "n: 1 for the first success,\n3 for the third", 5);
    if(!(p > 0 && p < 1) || (ht && !(p1 > 0 && p1 < 1))) return fail("Range ERROR", "p: between 0 and 1", p > 0 && p < 1 ? 7 : 1);
    if(hx && !(x >= r && x == floor(x))) return fail("Range ERROR", "The number of tries", 4);
    if((given && !hc) || (given == 3 && !hd)) return fail("Missing Value", "The region's end", hc ? 10 : 9);
    char dn[60], dt[60], s0[40], s1[40];
    snprintf(dn, sizeof dn, r == 1 ? "X~Geo(%s)" : "X~NB(%s, %s)", gg(r == 1 ? p : r), gg(p));
    if(ht) snprintf(dt, sizeof dt, r == 1 ? "X~Geo(%s)" : "X~NB(%s, %s)", gg(r == 1 ? p1 : r), gg(p1));
    snprintf(s0, sizeof s0, "p = %s", gg(p)); snprintf(s1, sizeof s1, "p %s %s", rel3[h1], gg(p));
    fs_hyp(s0, s1, "p: the probability of ___ each time");
    double part = h1 == 2 ? lv / 2 : lv;
    if(hx) {
        head("The test");
        if(r == 1) sy("X is the number of tries until the first success."); else sy("X is the number of tries until success number %s.", gg(r));
        sy("If H0 is true, %s", dn);
        bool big = h1 == 0 || (h1 == 2 && x > r / p);
        sy(big ? "A smaller p needs more tries: P(X" GE "%s)" : "A larger p needs fewer tries: P(X" LE "%s)", gg(x));
        double v = big ? nb_ge(r, p, x) : 1 - nb_ge(r, p, x + 1);
        if(r == 1) sy(big ? "= (1-p)^%s = %s" : "= 1-(1-p)^%s = %s", gg(big ? x - 1 : x), g5(v));
        else sy(big ? "= P(at most %s successes in %s tries) = %s" : "= 1-P(at most %s successes in %s tries) = %s", gg(r - 1), gg(big ? x - 1 : x), g5(v));
        an("%s=%s", h1 == 2 ? "P (one tail)" : "p-value", g5(v));
        bool rej = v <= part;
        sy(h1 == 2 ? "%s %s %s (half the level)" : "%s %s %s", g5(v), rej ? LE : ">", gg(part));
        next_part();
        fs_end(rej, lv, h1 == 0 ? "___ is less likely." : h1 == 1 ? "___ is more likely." : "___ has changed.", "the probability");
    }
    head("The critical region");
    if(given) { if(given != 2) lo = c; if(given == 2) hi = c; if(given == 3) hi = d; }
    else {
        sy("If H0 is true, %s", dn);
        if(h1 == 2) sy("Two tails: at most %s in each", gg(part));
        if(h1 != 1) {
            double j = r;
            while(j < 1e5 && nb_ge(r, p, j) > part) j++;
            if(r == 1) {
                sy("P(X" GE "c) = (%s)^(c-1) " LE " %s", gg(1 - p), gg(part));
                sy("c-1 " GE " ln %s" DIV "ln %s = %s", gg(part), gg(1 - p), g5(log(part) / log(1 - p)));
            }
            sy("P(X" GE "%s) = %s > %s", gg(j - 1), g5(nb_ge(r, p, j - 1)), gg(part));
            sy("P(X" GE "%s) = %s " LE " %s", gg(j), g5(nb_ge(r, p, j)), gg(part));
            hi = j;
        }
        if(h1 != 0) {
            double j = r;
            while(j < 1e5 && 1 - nb_ge(r, p, j + 1) <= part) j++;
            if(r == 1) sy("P(X" LE "c) = 1-(%s)^c " LE " %s", gg(1 - p), gg(part));
            if(j > r) sy("P(X" LE "%s) = %s " LE " %s", gg(j - 1), g5(1 - nb_ge(r, p, j)), gg(part));
            sy("P(X" LE "%s) = %s > %s", gg(j), g5(1 - nb_ge(r, p, j + 1)), gg(part));
            if(j > r) lo = j - 1;
        }
    }
    bool L = isfinite(lo), H = isfinite(hi);
    if(!L && !H) { sy("No value of X is unlikely enough: H0 is never rejected"); an("No critical region"); return true; }
    char cr[80], ac[80];
    snprintf(cr, sizeof cr, "%s%s%s%s%s", L ? "X" LE : "", L ? gg(lo) : "", L && H ? " or " : "", H ? "X" GE : "", H ? gg(hi) : "");
    if(L && H) snprintf(ac, sizeof ac, "%s" LE "X" LE "%s", gg(lo + 1), gg(hi - 1)); else snprintf(ac, sizeof ac, "X%s%s", L ? GE : LE, gg(L ? lo + 1 : hi - 1));
    sy("Critical region: %s", cr);
    an("CR: %s", cr);
    sy("Acceptance region: %s", ac);
    next_part();
    for(int w = 0; w < (ht ? 2 : 1); w++) {
        double q = w ? p1 : p, P = (L ? 1 - nb_ge(r, q, lo + 1) : 0) + (H ? nb_ge(r, q, hi) : 0);
        head(w ? "Type II error, power" : "Type I error");
        sy(w ? "Power: rejecting H0 when p is really %s" : "Rejecting H0 when it is true (p = %s)", gg(q));
        sy("P(%s) when %s = %s", cr, w ? dt : dn, g5(P));
        if(w) { an("Power=%s", g5(P)); sy("P(Type II) = 1-power = %s", g5(1 - P)); an("P(Type II)=%s", g5(1 - P)); }
        else an("P(Type I)=%s", g5(P));
        next_part();
    }
    if(r == 1) {
        char pw[80];
        snprintf(pw, sizeof pw, "%s%s%s%s%s%s", L ? "1-(1-p)^" : "", L ? gg(lo) : "", L && H ? "+" : "", H ? "(1-p)^" : "", H ? gg(hi - 1) : "", "");
        head("The power function");
        sy("For any p, P(%s) = %s", cr, pw);
        an("Power: %s", pw);
        next_part();
    }
    return true;
}
/* a Normal mean: the sample size that keeps P(Type II) to b at the true mean m1 */
static bool fp_design(double m0, double m1, double sd, double part, bool two, double b)
{
    double z1 = fs_inv(D_NORMAL, 0, 1 - part), z2 = fs_inv(D_NORMAL, 0, 1 - b), df = fabs(m1 - m0), k = (z1 + z2) * sd / df, n = ceil(k * k - 1e-9);
    bool up = m1 > m0;
    head("The size of the sample");
    sy("c is the end of the critical region%s.", two ? " on that side" : "");
    sy("Type I: P(mean%sc) = %s when " "\xe6\x4b" " = %s:", up ? ">" : "<", gg(part), gg(m0));
    sy("c = %s%s%s" TM "%s" DIV ROOT "n", gg(m0), up ? "+" : "-", g5(z1), gg(sd));
    sy("Type II: P(mean%sc) " LE " %s when " "\xe6\x4b" " = %s:", up ? "<" : ">", gg(b), gg(m1));
    sy("c = %s%s%s" TM "%s" DIV ROOT "n", gg(m1), up ? "-" : "+", g5(z2), gg(sd));
    sy("Subtract: %s = (%s+%s)" TM "%s" DIV ROOT "n", gg(df), g5(z1), g5(z2), gg(sd));
    sy(ROOT "n = %s, n = %s: round up", g5(k), g5(k * k));
    an("n=%s", gg(n));
    double c = up ? m0 + z1 * sd / sqrt(n) : m0 - z1 * sd / sqrt(n);
    sy("With n = %s, c = %s", gg(n), g5(c));
    an("c=%s", g5(c));
    next_part();
    return true;
}
