/* V200FMOPTS: mechanics the other boards' Further options ask for (Edexcel Further Mechanics, OCR A Mechanics):
   another collision after a wall or a third ball, and a wall along any vector. Part of x_solve.c, after x_fmech.h. */
#define SFW 5                               /* the letter F: the wall's e when it is not given */

/* where Q > 0 for the letter s, from 0 to top (the other letters positive): a row and an answer for each part.
   0 nowhere, 1 everywhere, 2 a part, -1 can't */
static int pos_range(cx Q, int s, double top, char const *lab)
{
    cx l = cas_solve(c_rel(R_EQ, cas_top(Q), c_int(0)), s), bx[8];
    double b[8];
    int n = 0, said = 0;
    if(cas_error) { cas_error = 0; l = 0; }
    for(int i = 0; l && i < (c_type(l) == C_LIST ? c_n(l) : 1) && n < 8; i++) {
        cx r = nice(sm(c_type(l) == C_LIST ? c_arg(l, i) : l));
        double d = sval(r);
        if(!isfinite(d) || d <= 1e-12 || d >= top - 1e-12) continue;
        int j = n++;
        while(j && b[j - 1] > d) { b[j] = b[j - 1]; bx[j] = bx[j - 1]; j--; }
        b[j] = d; bx[j] = r;
    }
    cas_error = 0;
#define QAT(v) sval(cas_subst(Q, s, c_flt(v)))
    bool up[9];
    int yes = 0;
    for(int i = 0; i <= n; i++) {
        double x0 = i ? b[i - 1] : 0, x1 = i < n ? b[i] : isfinite(top) ? top : 2 * x0 + 1, v = QAT((x0 + x1) / 2);
        if(!isfinite(v)) return -1;
        up[i] = v > 1e-12;
        yes += up[i];
    }
    if(!yes) return 0;
    if(yes == n + 1 && (!isfinite(top) || QAT(top) > 1e-12)) return 1;
    for(int i = 0; i <= n; i++) {
        if(!up[i]) continue;
        cx lo = i ? bx[i - 1] : c_int(0), hi = i < n ? bx[i] : isfinite(top) ? c_flt(top) : 0;
        bool l0 = !i && isfinite(top) && QAT(0) > 1e-12, h0 = i == n && hi && QAT(top) > 1e-12;
        char t[40];
        if(hi && i == n) hi = c_int((int)top);
        if(hi) snprintf(t, sizeof t, R0 " %s " R1 " %s " R2, l0 ? LE : "<", h0 ? LE : "<"); else snprintf(t, sizeof t, R1 " > " R0);
        fw(t, lo, c_sym(s), hi ? hi : c_int(0));
        fa(plab(said++ ? "or " : lab), t, lo, c_sym(s), hi ? hi : c_int(0));
    }
#undef QAT
    return 2;
}
static bool mass_ok(cx m, int f) { return !isnumv(m) || fval(m) > 0 || fail("Math ERROR", "A mass is more than 0", f); }
static bool e_ok(cx e, int f) { return !e || !isnumv(e) || (fval(e) >= 0 && fval(e) <= 1) || fail("Math ERROR", "e is from 0 to 1", f); }
/* A hits B, then B hits a wall or a third ball: do A and B meet again?
   0 wall or ball, 1 mA, 2 mB, 3 uA, 4 uB, 5 e, 6 wall's e, 7 distance to the wall, 8 mC, 9 uC, 10 e of B and C */
static bool t_msuc(A, uint8_t const *ch)
{
    bool ok = true, ball = ch[0] == 1;
    cx m0 = fe(a, 1, &ok), m1 = fe(a, 2, &ok), u0 = fe(a, 3, &ok), u1 = fe(a, 4, &ok), e = fe(a, 5, &ok), f = fe(a, 6, &ok), d = fe(a, 7, &ok), m2 = fe(a, 8, &ok), u2 = fe(a, 9, &ok), e2 = fe(a, 10, &ok);
    if(!ok) return false;
    if(!m0 || !m1) return fail("Missing Value", "The masses, or letters for\nthem: M, 2M", m0 ? 2 : 1);
    if(!u0) return fail("Missing Value", "A's speed, or a letter: U", 3);
    if(ball && !m2) return fail("Missing Value", "Fill in the mass of C", 8);
    if(!mass_ok(m0, 1) || !mass_ok(m1, 2) || (ball && !mass_ok(m2, 8)) || !e_ok(e, 5) || !e_ok(f, 6) || !e_ok(e2, 10)) return false;
    if(!u1) u1 = c_int(0);
    if(!u2) u2 = c_int(0);
    bool he = e, hf = f;
    if(!e) e = c_sym(SEL);
    if(!ball && !f) f = c_sym(SFW);
    if(!e2) e2 = e;
    if(!(sval(c_sub(u0, u1)) > 0)) return fail("Math ERROR", "A must be faster than B\n(towards B is +)", 3);
    col_t c = { { m0, m1 }, { u0, u1 }, { 0, 0 }, e };
    head("A hits B");
    if(!col_solve(&c)) return false;
    cx vA = c.v[0], vB = c.v[1], Q, bk = 0;
    av("vA=", vA, "m/s"); av("vB=", vB, "m/s");
    next_part();
    if(!ball) {
        head("B hits the wall");
        bk = nice(sm(c_mul(f, vB)));
        fw("B comes back at e" TMS "its speed: " R0 TMS "(" R1 ") = " R2, dn(f), dn(vB), dn(bk));
        av("B back from the wall=", bk, "m/s");
        next_part();
        head("Do A and B meet again?");
        fl("Towards the wall is +, so B now has minus that speed.");
        fl("They meet again if A is not getting away from B faster than B comes: vA > -(B's speed back)");
        fw(R0 " > -(" R1 ")", dn(vA), dn(bk));
        Q = sm(c_add(vA, c_mul(f, vB)));
    }
    else {
        head("B hits C");
        if(!(sval(c_sub(vB, u2)) > 0)) { fw("vB = " R0 " is not more than C's speed " R1, dn(vB), dn(u2)); answer_text(plab("B never reaches C")); return true; }
        fl("Now B's speed after is wB, C's is wC. Momentum:");
        fw(R0 TMS "(" R1 ")+" R2 TMS R3 " = " R0 TMS "wB+" R2 TMS "wC", dn(m1), dn(vB), dn(m2), dn(u2));
        fl("Restitution: wC-wB = e(vB-uC)");
        fw("wC-wB = " R0 "(" R1 "-" R2 ")", dn(e2), dn(vB), dn(u2));
        cx M = c_add(m1, m2), ap = c_sub(vB, u2);
        cx wB = c_is(u2, 0) ? c_mul(vB, nice(sm(c_div(c_sub(m1, c_mul(e2, m2)), M)))) : nice(sm(c_div(c_sub(c_add(c_mul(m1, vB), c_mul(m2, u2)), c_mul(c_mul(e2, m2), ap)), M))), wC = c_is(u2, 0) ? c_mul(vB, nice(sm(c_div(c_mul(m1, c_add(c_int(1), e2)), M)))) : nice(sm(c_add(wB, c_mul(e2, ap))));
        fw("wB = " R0 ", wC = " R1, dn(wB), dn(wC));
        av("B after C=", wB, "m/s"); av("vC=", wC, "m/s");
        next_part();
        head("Do A and B meet again?");
        fl("They meet again if A is now faster than B: vA > wB");
        fw(R0 " > " R1, dn(vA), dn(wB));
        Q = sm(c_sub(vA, wB));
    }
    if(!Q || cas_error) return fail("Math ERROR", NULL, 1);
    cx gap = Q;
    int ul = only_letter(u0);
    if(ul >= 0) { cx r = sm(cas_subst(Q, ul, c_int(1))); if(r && !cas_error && fabs(sval(r) * sval(c_sym(ul)) - sval(Q)) < 1e-9) Q = r; cas_error = 0; }     /* U cancels */
    int s = -1;
    double top = 1;
    bool fr = !ball && !hf;
    if(fr) s = SFW;
    else if(!he || !c_free_of(Q, SEL)) s = SEL;
    else {                                  /* a mass with a letter, that the other masses don't have */
        top = INFINITY;
        for(int i = 0; i < 26 && s < 0; i++) {
            if(c_free_of(Q, i) || !c_free_of(u0, i) || !c_free_of(u1, i) || !c_free_of(u2, i)) continue;
            int in = !c_free_of(m0, i) + !c_free_of(m1, i) + (ball && !c_free_of(m2, i));
            if(in && in < (ball ? 3 : 2)) s = i;
        }
        if(s < 0 && e2 != e && fletter(e2, -1) >= 0) { s = fletter(e2, -1); top = 1; }
    }
    if(fr && !c_free_of(Q, SEL)) {          /* both not known: the wall's in terms of the first */
        cx r = root1(Q, SFW);
        if(!r) return fail("Math ERROR", NULL, 6);
        fw("The wall's e (f here): f > " R0, nice(r));
        fa(plab("Again if f > "), R0, nice(r));
        fl("f is from 0 to 1.");
    }
    else {
        int k = s >= 0 ? pos_range(Q, s, top, "Meet again if ") : -1;
        if(k < 0) { double v = sval(Q); k = v > 1e-12; if(fabs(v) <= 1e-12) fl("The same speed the same way: never closer"); }
        if(k < 2) { fl(k ? "This is true: they meet again" : "This is not true: they do not meet again"); answer_text(plab(k ? "Yes: A and B meet again" : "No: they don't meet again")); }
        if(!k) return !cas_error;
        if(k == 2 && isfinite(top)) fl("(e is from 0 to 1)");
    }
    if(!ball && d) {
        next_part();
        head("Where they meet again");
        cx t1 = nice(sm(c_div(d, vB))), x1 = nice(sm(c_mul(vA, t1))), g = nice(sm(c_sub(d, x1))), cl = nice(gap), t2 = nice(sm(c_div(g, cl))), x = nice(sm(c_mul(bk, t2)));
        fw("B reaches the wall after " R0 "\xb9" "(" R1 ") = " R2 " s", dn(d), dn(vB), dn(t1));
        fw("A has gone vA" TMS "that = " R0 ", so it is " R1 "-(" R0 ") = " R2 " from the wall", dn(x1), dn(d), dn(g));
        fw("They close at vA+B's speed back = " R0, dn(cl));
        fw("so they meet after " R0 "\xb9" "(" R1 ") = " R2 " s more", dn(g), dn(cl), dn(t2));
        fw("B has come back (" R0 ")" TMS "(" R1 ") = " R2, dn(bk), dn(t2), dn(x));
        av("From the wall=", x, "m");
        av("Time after the first hit=", nice(sm(c_add(t1, t2))), "s");
    }
    return !cas_error;
}

/* a wall along any vector: the part along it stays, the part into it is times -e.
   1 along, 2 before, 4 after, 5 e, 6 mass, 7 impulse, 8 energy lost (t_mwall's rows) */
static bool wall_along(A)
{
    bool ok = true;
    cx w[2], u[2], v[2], e = fe(a, 5, &ok), m = fe(a, 6, &ok), p[2], q[2];
    bool hw = vec2(a, 1, w, &ok), hu = vec2(a, 2, u, &ok), hv = vec2(a, 4, v, &ok);
    if(!ok) return false;
    if(!hu && !hv) return fail("Missing Value", "The velocity before, as a\nvector: 3\x7f\x50-4J", 2);
    if(!e_ok(e, 5)) return false;
    if(!hw) {                               /* the impulse is at right angles to the wall */
        if(!hu || !hv) return fail("Missing Value", "The wall's direction, or both\nvelocities to find it", 1);
        head("The wall's direction");
        cx I[2] = { sm(c_sub(v[0], u[0])), sm(c_sub(v[1], u[1])) };
        fl("The change of velocity is at right angles to a smooth wall:");
        vrow(NULL, "v-u = " V0, VS(I));
        double g = 1, x = fval(I[0]), y = fval(I[1]);
        if(isfinite(x) && isfinite(y) && x == floor(x) && y == floor(y) && (x || y)) g = (double)gcd64((int64_t)fabs(x), (int64_t)fabs(y));
        w[0] = sm(c_neg(c_div(I[1], c_flt(g)))); w[1] = sm(c_div(I[0], c_flt(g)));
        if(sval(w[0]) < 0 || (c_is(w[0], 0) && sval(w[1]) < 0)) for(int i = 0; i < 2; i++) w[i] = sm(c_neg(w[i]));
        vrow(NULL, "Swap the parts and change one sign: along " V0, VS(w));
        av_vec("The wall is along ", w, "");
        next_part();
    }
    cx D = sm(c_add(c_mul(w[0], w[0]), c_mul(w[1], w[1])));
    if(c_is(D, 0)) return fail("Math ERROR", "The wall's direction: not 0", 1);
    head("Along the wall and into it");
    vrow(NULL, "w = " V0 " is along the wall; w.w = " R0, VS(w), D);
    cx const *k0 = hu ? u : v;
    cx dt = sm(c_add(c_mul(k0[0], w[0]), c_mul(k0[1], w[1])));
    vrow(NULL, hu ? "Before: u = " V0 ", u.w = " R0 : "After: v = " V0 ", v.w = " R0, VS(k0), dt);
    for(int i = 0; i < 2; i++) { p[i] = sm(c_mul(c_div(dt, D), w[i])); q[i] = sm(c_sub(k0[i], p[i])); }
    vrow(NULL, "Along it: (" R0 "\xb9" R1 ")w = " V0, VS(p), dt, D);
    vrow(NULL, hu ? "Into it: the rest, " V0 : "Away from it: the rest, " V0, VS(q));
    fl("Smooth: the part along the wall does not change.");
    if(c_is(q[0], 0) && c_is(q[1], 0)) return fail("Math ERROR", "It moves along the wall, so it\ndoes not hit it", 2);
    if(hu && hv) {
        cx j = sm(c_sub(v[0], p[0])), l = sm(c_sub(v[1], p[1])), r = c_is(q[0], 0) ? sm(c_neg(c_div(l, q[1]))) : sm(c_neg(c_div(j, q[0])));
        cx z = sm(c_add(c_mul(c_sub(v[0], u[0]), w[0]), c_mul(c_sub(v[1], u[1]), w[1])));
        if(isnumv(z) && fabs(fval(z)) > 1e-9) return fail("Math ERROR", "The part along the wall changes:\ncheck the velocities", 4);
        cx y[2] = { j, l };
        vrow(NULL, "After, away from it: v-(along) = " V0, VS(y));
        fw("That is -e" TMS "the part into it: e = " R0, dn(r));
        if(isnumv(r) && (fval(r) < 0 || fval(r) > 1 + 1e-9)) return fail("Math ERROR", "e would not be from 0 to 1", 4);
        e = r;
        av("e=", e, "");
    }
    else {
        if(!e) e = c_sym(SEL);
        cx y[2];
        for(int i = 0; i < 2; i++) { y[i] = nice(sm(hu ? c_neg(c_mul(e, q[i])) : c_neg(c_div(q[i], e)))); (hu ? v : u)[i] = nice(sm(c_add(p[i], y[i]))); }
        vrow(NULL, hu ? "After, away from it: -e" TMS "that = " V0 : "Before, into it: that\xb9(-e) = " V0, VS(y));
        vrow(NULL, hu ? "v = " V0 "+(" V1 ")" : "u = " V0 "+(" V1 ")", VS(p, y));
        av_vec(hu ? "Velocity after=" : "Velocity before=", hu ? v : u, "m/s");
    }
    next_part();
    head("Speed, angle, energy");
    cx U2 = sm(c_add(c_mul(u[0], u[0]), c_mul(u[1], u[1]))), W2 = sm(c_add(c_mul(v[0], v[0]), c_mul(v[1], v[1])));
    av("Speed before=", vmagn(u), "m/s"); av("Speed after=", vmagn(v), "m/s");
    double x = fval(u[0]), y = fval(u[1]), r = fval(v[0]), t = fval(v[1]);
    if(isfinite(x + y + r + t)) {
        fw("u.v = " R0 ", cos " THETA " = u.v\xb9(|u||v|)", sm(c_add(c_mul(u[0], v[0]), c_mul(u[1], v[1]))));
        ans_num("Turns through=", dg(atan2(fabs(x * t - y * r), x * r + y * t)), DEG);
        double p0 = fval(w[0]), p1 = fval(w[1]);
        ans_num("Angle with the wall before=", dg(atan2(fabs(x * p1 - y * p0), fabs(x * p0 + y * p1))), DEG);
        ans_num("After=", dg(atan2(fabs(r * p1 - t * p0), fabs(r * p0 + t * p1))), DEG);
    }
    cx part = nice(sm(c_div(c_sub(U2, W2), U2)));
    fw("Kinetic energy: before " HALF "m" TMS R0 ", after " HALF "m" TMS R1, dn(U2), dn(nice(W2)));
    fw("Part lost = " R0, dn(part));
    av("Fraction of energy lost=", part, "");
    if(m) {
        next_part();
        head("Impulse and energy lost");
        cx I[2] = { nice(sm(c_mul(m, c_sub(v[0], u[0])))), nice(sm(c_mul(m, c_sub(v[1], u[1])))) };
        vrow(NULL, "Impulse = m(v-u) = " V0, VS(I));
        av_vec("Impulse=", I, "N s");
        av("Its size=", vmagn(I), "N s");
        cx L = nice(sm(c_mul(c_div(m, c_int(2)), c_sub(U2, W2))));
        fw("Energy lost = " HALF TMS R0 "(" R1 "-" R2 ") = " R3, dn(m), dn(U2), dn(nice(W2)), dn(L));
        av("Energy lost=", L, "J");
    }
    return !cas_error;
}
