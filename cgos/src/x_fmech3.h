/* V110FMMECH: more Further Maths mechanics, part of x_furth.c between x_fmech.h (its helpers) and x_fmech2.h:
   a rod held by a peg or string, two particles that meet in the air, circles on a cone or a table, a string that breaks. */

/* A rod AB from the ground or a hinge at A. 0 A's end, 1 angle, 2 length, 3 weight, 4 G, 5 load, 6 where, 7 held by, 8 the string's angle to it, 9 where, 10 the peg's height, 11 mu */
static bool t_mpeg(A, uint8_t const *ch)
{
    bool ok = true, hinge = ch[0] == 1;
    int by = ch[7];                         /* 0 peg, 1 string at an angle to the rod, 2 level string, 3 upright string */
    cx L = fe(a, 2, &ok), W = fe(a, 3, &ok), G = fe(a, 4, &ok), Q = fe(a, 5, &ok), dq = fe(a, 6, &ok), D = fe(a, 9, &ok), H = fe(a, 10, &ok), mu = fe(a, 11, &ok);
    ang_t g, f;
    bool hg = ang_of(a, 1, THETA, &g, &ok), hf = ang_of(a, 8, AL, &f, &ok);
    m_gt = false; m_g = c_rat(49, 5);
    if(!ok) return false;
    if(!hg) return fail("Missing Value", "Fill in the rod's angle with\nthe horizontal", 1);
    if(!L && !(G && (D || H))) return fail("Missing Value", "Fill in the rod's length", 2);
    if(!W) W = c_sym(22);
    if(Q && !dq && !L) return fail("Missing Value", "Fill in where the load is", 6);
    if(Q && !dq) dq = L;
    if(!G) G = sm_div(L, c_int(2));
    char const *N = by ? "T" : "N";
    char t[200];
    if(H && !D) {
        head(by ? "Where the string is tied" : "Where the peg is");
        D = sm_div(H, g.s);
        snprintf(t, sizeof t, "From A: height\xb9sin %s = " R0 "\xb9sin %s = " R1, g.txt, g.txt);
        fwd(t, H, D);
        av(by ? "String from A=" : "Peg from A=", D, "m");
        next_part();
    }
    if(!D) D = L;
    for(int i = 4; i <= 6; i += 2) {
        cx q = i == 4 ? G : dq;
        if(L && q && isnumv(q) && isnumv(L) && fval(q) > fval(L) + 1e-9) return fail("Math ERROR", "That is past the end of the rod", i);
    }
    if(L && isnumv(D) && isnumv(L) && fval(D) > fval(L) + 1e-9) return fail("Math ERROR", "That is past the end of the rod", H ? 10 : 9);
    cx sp = by == 1 && hf ? f.s : by == 2 ? g.s : by == 3 ? g.c : c_int(1), cp = by == 1 && hf ? f.c : by == 2 ? g.c : by == 3 ? c_neg(g.s) : c_int(0);
    cx bk = sm_add(c_mul(g.c, cp), c_mul(g.s, sp)), up = sm_less(c_mul(g.c, sp), c_mul(g.s, cp));    /* its parts: back towards A, up */
    head("Moments about A");
    fl("Each force" TMS "its distance from A at right angles:");
    char wh[60];
    if(by == 0 || (by == 1 && !hf)) snprintf(wh, sizeof wh, "%s" TMS R0, N);
    else snprintf(wh, sizeof wh, by == 3 ? "%s" TMS R0 " cos %s" : "%s" TMS R0 " sin %s", N, by == 1 ? f.txt : g.txt);
    if(Q) snprintf(t, sizeof t, "%s = " R1 TMS R2 " cos %s+" R3 TMS R4 " cos %s", wh, g.txt, g.txt);
    else snprintf(t, sizeof t, "%s = " R1 TMS R2 " cos %s", wh, g.txt);
    fw(t, dn(D), dn(W), dn(G), Q ? dn(Q) : c_int(0), Q ? dn(dq) : c_int(0));
    cx mo = c_mul(W, G);
    if(Q) mo = c_add(mo, c_mul(Q, dq));
    cx n = sm_div(c_mul(mo, g.c), c_mul(D, sp));
    snprintf(t, sizeof t, "%s = " R0 " N", N);
    fw(t, gd(n));
    av(by ? "Tension=" : "Force at the peg=", n, "N");
    part_head(hinge ? "Force at the hinge: resolve" : "Forces at A: resolve");
    cx F = sm_mul(n, bk), T_ = Q ? sm_add(W, Q) : W, R = sm_less(T_, c_mul(n, up));
    if(!hinge && (isnumv(R) || only_letter(R) >= 0) && sval(R) < -1e-9) return fail("No Solution", "It tips up: R at A is below 0", Q ? 5 : 9);
    char const *fh = hinge ? "X" : "F", *fv = hinge ? "Y" : "R";
    if(by == 2) snprintf(t, sizeof t, "Across: %s = T = " R0, fh);
    else if(by == 3) snprintf(t, sizeof t, "Across: %s = 0", fh);
    else if(by == 1 && hf) snprintf(t, sizeof t, "Across: %s = T cos(%s-%s) = " R0, fh, f.txt, g.txt);
    else snprintf(t, sizeof t, "Across: %s = %s sin %s = " R0, fh, N, g.txt);
    fw(t, gd(F));
    if(by == 2) snprintf(t, sizeof t, "Up: %s = weight = " R1, fv);
    else if(by == 3) snprintf(t, sizeof t, "Up: %s+T = " R0 ", %s = " R1, fv, fv);
    else if(by == 1 && hf) snprintf(t, sizeof t, "Up: %s+T sin(%s-%s) = " R0 ", %s = " R1, fv, f.txt, g.txt, fv);
    else snprintf(t, sizeof t, "Up: %s+%s cos %s = " R0 ", %s = " R1, fv, N, g.txt, fv);
    fw(t, dn(T_), gd(R));
    av(hinge ? "X (across)=" : "Friction F=", F, "N");
    av(hinge ? "Y (up)=" : "Normal force R=", R, "N");
    cx S_ = rt(xp(mul_add(F, F, c_mul(R, R))));
    if(!hinge && !c_is(F, 0)) { fw("Total force at A = " RT("F" SQ "+R" SQ) " = " R0, gd(S_)); av("Total force at A=", S_, "N"); }
    if(hinge) {
        fw("Size = " RT("X" SQ "+Y" SQ) " = " R0, gd(S_));
        av("Force at the hinge=", S_, "N");
        double x = fval(gf(F)), y = fval(gf(R));
        if(isfinite(x) && isfinite(y)) {
            fwd("tan = " R0 "\xb9" R1, c_flt(fabs(y)), c_flt(fabs(x)));
            ans_num(y < 0 ? "below the horizontal by " : "above the horizontal by ", dg(atan2(fabs(y), fabs(x))), DEG);
        }
        return !cas_error;
    }
    part_head("It does not slip: F " LE " " MU "R");
    cx q = sm_div(gf(F), gf(R));
    fwd(MU " " GE " F\xb9R = " R0, q);
    fa(plab(""), MU " " GE " " R0, dn(q));
    if(mu && isnumv(q) && isnumv(mu)) {
        bool st = fval(mu) >= fval(q) - 1e-12;
        fwd(st ? R0 " is enough: it rests there" : R0 " is not enough: it slips", mu);
        answer_p(st ? "It stays in equilibrium" : "It slips");
    }
    return !cas_error;
}

/* Two particles in one upright line that meet in the air. 0 mP, 1 P's speed up, 2 mQ, 3 how far Q is above P, 4 Q's speed up, 5 P's start above the ground, 6 e */
static bool t_mair(A)
{
    bool ok = true;
    cx m = fe(a, 0, &ok), u = fe(a, 1, &ok), M = fe(a, 2, &ok), h = fe(a, 3, &ok), w = fe(a, 4, &ok), p0 = fe(a, 5, &ok), e = fe(a, 6, &ok);
    g_of(a[7], 7, &ok);
    if(!ok) return false;
    if(!w) w = c_int(0);
    if(!p0) p0 = c_int(0);
    double g = fval(m_g), ud = fval(u), wd = fval(w), hd = fval(h), pd = fval(p0);
    if(!isfinite(g) || !isfinite(ud) || !isfinite(wd) || !isfinite(hd) || !isfinite(pd)) return fail("Missing Value", "Numbers for the speeds and\nheights", 1);
    if(ud - wd <= 0) return fail("Math ERROR", "They never meet", 1);
    cx T = sm_div(h, c_sub(u, w)), hg = c_mul(c_rat(1, 2), c_mul(m_g, c_mul(T, T))), y = sm_less(c_add(p0, c_mul(u, T)), hg), v1 = sm_less(u, c_mul(m_g, T)), v2 = sm_less(w, c_mul(m_g, T));
    if(fval(y) <= 0) return fail("Math ERROR", "One reaches the ground before\nthey meet", 1);
    head("When and where they meet (up is +)");
    fwd("P: " R0 "t-" HALF "gt" SQ ". Q: " R1 "t-" HALF "gt" SQ ", from " R2 " above P", u, w, h);
    fwd("Together they cover " R0 " m: " R1 "t = " R0 ", t = " R2, h, sm_less(u, w), T);
    fwd("Height above the ground = " R0, y);
    av("They meet at t=", T, "s"); av("Height then=", y, "m");
    part_head("Speeds just before: v = u+at");
    fwd("P: " R0 "-g" TMS R1 " = " R2, u, T, v1);
    fwd("Q: " R0 "-g" TMS R1 " = " R2, w, T, v2);
    av("P before=", v1, "m/s"); av("Q before=", v2, "m/s");
    if(!m || !M || !e) return !cas_error;
    part_head("The collision (A: P, B: Q)");
    col_t c = { { m, M }, { v1, v2 }, { 0, 0 }, e };
    if(!col_solve(&c)) return false;
    av("P after=", c.v[0], "m/s"); av("Q after=", c.v[1], "m/s");
    for(int k = 0; k < 2; k++) {
        double v = fval(c.v[k]), yd = fval(y), t = (v + sqrt(v * v + 2 * g * yd)) / g;
        if(!isfinite(t)) return false;
        part_head(k ? "Q down to the ground" : "P down to the ground");
        fwd("s = ut+" HALF "at" SQ ": -" R0 " = " R1 "t-" HALF "gt" SQ, y, c.v[k]);
        fwd("t = " R0 " after they collide", c_flt(t));
        ans_num(k ? "Q: time to the ground=" : "P: time to the ground=", t, "s");
    }
    return !cas_error;
}

/* on the smooth outside of a cone (its top up), held by a string from the top: T along it, R out of it */
static bool mhc_cone(cx m, ang_t const *g, cx w, cx r, cx l, cx h, cx T, char const *al)
{
    char t[200];
    cx mg = c_mul(m, G_());
    if(!r) r = l ? sm_mul(l, g->s) : sm_mul(h ? h : c_sym(7), g->t);
    if(!w) w = c_sym(22);
    cx mw = sm_mul(m, c_mul(w, w));
    head("Forces: T along the cone, R at right angles to it");
    snprintf(t, sizeof t, "Vertically: T cos %s+R sin %s = " R0, al, al); fw(t, gd(mg));
    linef("Towards the axis: T sin %s-R cos %s = mr" OMEGA SQ, al, al);
    if(l) snprintf(t, sizeof t, "r = l sin %s = " R0, al); else snprintf(t, sizeof t, "r = depth" TMS "tan %s = " R0, al);
    fw(t, r);
    part_head("Take R out");
    linef("First" TMS "cos %s+second" TMS "sin %s:", al, al);
    snprintf(t, sizeof t, "T = " R0 " cos %s+" R1 TMS R2 TMS "sin %s", al, al);
    fw(t, gd(mg), dn(mw), dn(r));
    cx TT = sm_add(c_mul(mg, g->c), c_mul(mw, c_mul(r, g->s))), RR = sm_less(c_mul(mg, g->s), c_mul(mw, c_mul(r, g->c)));
    if(!T) {
        fw("T = " R0, gd(TT)); av("Tension=", TT, "N");
        fw("R = " R0, gd(RR)); av("Contact force=", RR, "N");
        part_head("It stays on the cone while R " GE " 0");
        cx lim = sm_div(c_mul(G_(), g->t), r);
        fw(OMEGA SQ " " LE " g tan " AL "\xb9r = " R0, gd(lim));
        av("Leaves at " OMEGA "=", rt(lim), "rad/s");
        return !cas_error;
    }
    cx Tg = gf(T);
    fw("and T = " R0, gd(T));
    if(!l && h && !isnumv(h)) {             /* k1 h sin^2 + k2 cos^2 = k3 cos: whole numbers */
        double k[3] = { fval(gf(mw)), fval(gf(mg)), fval(Tg) };
        linef("Times cos %s:", al);
        for(int d = 1; d <= 10000 && isfinite(k[0] + k[1] + k[2]); d *= 10) {
            int64_t z[3];
            bool all = true;
            for(int i = 0; i < 3; i++) { z[i] = llround(k[i] * d); all &= fabs(k[i] * d - (double)z[i]) < 1e-6 && z[i] > 0; }
            if(!all) continue;
            int64_t p = z[0];
            for(int i = 1; i < 3; i++) { int64_t q = z[i]; while(q) { int64_t s = p % q; p = q; q = s; } }
            snprintf(t, sizeof t, R0 "sin" SQ "%s+" R1 "cos" SQ "%s=" R2 "cos %s", al, al, al);
            cx c0 = sm_mul(c_int((int)(z[0] / p)), h), c1 = c_int((int)(z[1] / p)), c2 = c_int((int)(z[2] / p));
            fw(t, c0, c1, c2);
            fa(plab(""), t, c0, c1, c2);
            break;
        }
    }
    else {
        int s = only_letter(c_sub(TT, T));
        cx z = s >= 0 ? root1(gf(c_sub(TT, T)), s) : 0;
        if(z) { fw(R0 " = " R1, c_sym(s), dn(z)); snprintf(t, sizeof t, s == 22 ? OMEGA "=" : s == 7 ? "Depth=" : "="); av(t, z, s == 22 ? "rad/s" : "m"); }
        cas_error = 0;
    }
    part_head("Just in contact: R = 0");
    cx ca = sm_div(mg, T), hm = sm_div(c_mul(T, ca), mw);
    snprintf(t, sizeof t, "T cos %s = mg: cos %s = " R0, al, al); fw(t, gd(ca));
    linef("T sin %s = m" TMS "depth" TMS "tan %s" TMS OMEGA SQ, al, al);
    fw("depth = T cos " AL "\xb9(m" OMEGA SQ ") = " R0, gd(hm));
    av("Greatest depth in contact=", hm, "m");
    return !cas_error;
}
/* level on a smooth table: T alone holds it in */
static bool mhc_table(cx m, cx r, cx w, cx v, cx T)
{
    enum { TT, MM, RR, WW };
    static char const *const nm[] = { "T", "m", "r", OMEGA }, *const lb[] = { "Tension=", "Mass=", "r=", OMEGA "=" }, *const un[] = { "N", "kg", "m", "rad/s" };
    head("On a smooth table: only T pulls it in");
    fl("Up: the table's force = mg");
    slots(nm, 4);
    if(v && !w && r) { w = sm_div(v, r); fwd(OMEGA " = v\xb9r = " R0, w); }
    cx q[4] = { T, m, r, w }, x[4];
    int s = -1;
    for(int i = 0; i < 4; i++) { x[i] = q[i] ? q[i] : c_sym(S_F0 + i); if(!q[i]) { if(s >= 0) return fail("Missing Value", "Leave one of them empty", 6); s = i; } }
    fl("Towards the centre: T = mr" OMEGA SQ);
    fw(R0 " = " R1 TMS R2 TMS R3, gd(x[0]), dn(x[1]), dn(x[2]), q[3] ? sq(x[3]) : c_mul(x[3], x[3]));
    if(s >= 0) {
        cx z = root1(c_sub(x[0], c_mul(x[1], c_mul(x[2], c_mul(x[3], x[3])))), S_F0 + s);
        if(!z) return fail("Math ERROR", "No answer: check the values", -1);
        char t[40];
        snprintf(t, sizeof t, "%s = " R0, nm[s]);
        fw(t, gd(z)); av(lb[s], z, un[s]); q[s] = z;
    }
    cx V = sm(c_mul(q[RR], q[WW]));
    cx ac = sm(c_mul(q[RR], c_mul(q[WW], q[WW])));
    fw("v = r" OMEGA " = " R0, gd(V));
    fw("Acceleration = r" OMEGA SQ " = " R0 ", towards the centre", gd(ac));
    av("v=", V, "m/s"); av("Acceleration=", ac, "m/s\xe5\xc2"); av("Period=", c_div(c_times(2, Pi()), q[WW]), "s");
    turns_min(q[WW]);
    return !cas_error;
}

/* the string breaks (or it leaves the surface) at th from the downward vertical with v2 = v^2, O being H above the floor: down to it */
static bool mvc_fall(cx r, cx H, double cth, double v2, bool down)
{
    double R = fval(r), h = fval(H), g = fval(m_g), sth = sqrt(1 - cth * cth), v = sqrt(v2), dr = h - R * cth, V = sqrt(v2 + 2 * g * dr), vy = down ? v * sth : -v * sth, vx = fabs(v * cth);
    if(!isfinite(V) || !isfinite(R)) return fail("Missing Value", "Numbers are needed after it\nbreaks", 11);
    part_head("Then down to the floor: energy");
    fwd("Height to fall = " R0 "-" R1 TMS R2 " = " R3, H, r, c_flt(cth), c_flt(dr));
    fwd(HALF "V" SQ " = " HALF TMS R0 "+g" TMS R1, c_flt(v2), c_flt(dr));
    fwd("V = " R0, c_flt(V));
    ans_num("Speed at the floor=", V, "m/s");
    part_head("Where it lands");
    double t = (-vy + sqrt(vy * vy + 2 * g * dr)) / g, X = vx * t, off = R * sth;
    fwd("It leaves at " R0 ": down " R1 ", across " R2, c_flt(v), c_flt(vy), c_flt(vx));
    fwd("Down: " R0 " = " R1 "t+" HALF "gt" SQ ", t = " R2, c_flt(dr), c_flt(vy), c_flt(t));
    fwd("Across: " R0 TMS R1 " = " R2, c_flt(vx), c_flt(t), c_flt(X));
    fwd("O is r sin " THETA " = " R0 " across from there", c_flt(off));
    ans_num("Time to the floor=", t, "s"); ans_num("Distance across=", X, "m");
    double d = down ? off - X : off + X;
    bool under = fabs(d) < 0.02 * off;
    fwd(under ? "Nearly the same: it lands almost straight below O" : "It lands " R0 " from straight below O", c_flt(fabs(d)));
    ans_num("From straight below O=", fabs(d), "m");
    return true;
}

/* A smooth ring on one string tied at A and at B below it: the same tension in both parts. g the upper part's angle, b the lower one's (empty: level), h = AB */
static bool mhc_ring(cx m, ang_t *g, ang_t *b, cx w, cx r, cx h, cx T)
{
    char t[160];
    bool lev = !b || c_is(b->c, 0) || (isnumv(b->c) && fabs(fval(b->c)) < 1e-9);
    ang_t f;
    cx G = G_(), one = c_int(1), mg = c_mul(m, G);
    if(!g || (!g->num && c_type(g->th) == C_SYM)) {
        if(!lev) return fail("Missing Value", "Fill in the upper part's angle", 3);
        if(r && h) {                        /* both lengths: tan of the angle */
            memset(&f, 0, sizeof f);
            cx H = rt(xp(mul_add(r, r, c_mul(h, h))));
            f.s = sm_div(r, H); f.c = sm_div(h, H); f.t = sm_div(r, h);
            strcpy(f.txt, THETA);
            head("The angle");
            fwd("tan " THETA " = r\xb9" "AB = " R0, f.t);
            next_part();
            g = &f;
        }
    }
    if(!g) { g = &f; memset(&f, 0, sizeof f); f.th = c_sym(S_THETA); f.s = c_fn(F_SIN, f.th); f.c = c_fn(F_COS, f.th); f.t = c_fn(F_TAN, f.th); strcpy(f.txt, THETA); }
    bool sym = !isnumv(g->s);
    head("Forces on the ring");
    fl("The ring is smooth: the same tension T in both parts");
    if(lev) {
        linef("Vertically: T cos %s = mg", g->txt);
        linef("Towards the centre: T sin %s+T = mr" OMEGA SQ, g->txt);
    }
    else {
        linef("Vertically: T cos %s-T cos %s = mg", g->txt, b->txt);
        linef("Towards the centre: T sin %s+T sin %s = mr" OMEGA SQ, g->txt, b->txt);
    }
    cx up = lev ? g->c : c_sub(g->c, b->c), in = lev ? c_add(g->s, one) : c_add(g->s, b->s);
    if(isnumv(up) && fval(up) <= 0) return fail("Math ERROR", "The upper part must be nearer to\nthe vertical than the lower one", 3);
    if(!r && h) {
        if(lev) { snprintf(t, sizeof t, "r = AB tan %s = " R0 " tan %s", g->txt, g->txt); fwd(t, h); r = sm_mul(h, c_div(g->s, g->c)); }
        else { r = sm_div(h, c_add(c_div(g->c, g->s), c_div(b->c, b->s))); snprintf(t, sizeof t, "AB = r\xb9tan %s+r\xb9tan %s, r = " R0, g->txt, b->txt); fwd(t, r); }
        if(!sym) av("r=", r, "m");
    }
    if(!r && w) r = sm_div(c_mul(G, in), c_mul(up, c_mul(w, w)));
    if(!r) return fail("Missing Value", "Fill in how far B is below A,\nor the circle's radius", 11);
    if(sym && lev && h) {                   /* w^2 = g(1+sin)/(AB sin), and what w gives */
        cx k = sm_div(G, h), u = c_sym(S_F0);
        static char const *const sn[] = { "sin " THETA };
        slots(sn, 1);
        fwd("Divide: (1+sin " THETA ")\xb9" "cos " THETA " = r" OMEGA SQ "\xb9g, with r = " R0 TMS FRA("sin " THETA, "cos " THETA), h);
        cx w2 = sm_div(c_mul(G, c_add(one, u)), c_mul(h, u));
        fw(OMEGA SQ " = " R0, w2);
        fa(plab(OMEGA "\xe5\xc2="), R0, w2);
        part_head("What " OMEGA " can be");
        fw(OMEGA SQ " = " R0 "(" FRA("1", "sin " THETA) "+1)", k);
        fw("sin " THETA " < 1, so " OMEGA SQ " > " R0, sm(c_times(2, k)));
        fa(plab(""), OMEGA SQ " > " R0, sm(c_times(2, k)));
        if(!w || (c_type(w) == C_SYM && c_kind(w) != SG)) return !cas_error;
        part_head("With that " OMEGA);
        cx s_ = sm_div(G, mul_sub(h, c_mul(w, w), G));
        double d = fval(gf(s_));
        fwd("sin " THETA " = " R0, s_);
        if(!(d > 0 && d < 1)) return fail("Math ERROR", "Too slow for the lower part to\nbe level", 4);
        ans_num(THETA "=", dg(asin(d)), DEG);
        cx c_ = rt(sm_less(one, c_mul(s_, s_))), TT = sm_div(mg, c_);
        fw("cos " THETA " = " R0 ", T = mg\xb9" "cos " THETA " = " R1, c_, TT);
        fa(plab("Tension="), R0 " N", TT);
        if(isnumv(gf(TT))) av("Tension=", c_flt(fval(gf(TT))), "N");
        return !cas_error;
    }
    if(!T) { T = sm_div(mg, up); fw("T = " R0, gd(T)); av("Tension=", T, "N"); }
    cx w2 = sm_div(c_mul(G, in), c_mul(up, r));
    fw("Divide: " OMEGA SQ " = " R0, gd(w2));
    if(sym) { sv(plab(OMEGA "\xe5\xc2="), w2); return !cas_error; }
    av(OMEGA "=", rt(w2), "rad/s"); av("v=", c_mul(r, rt(w2)), "m/s");
    return !cas_error;
}

/* A box on a platform in SHM: R-mg = ma, a = -w^2 x upwards */
static bool mshm_box(cx m, cx A_, cx w, cx P)
{
    cx G = G_(), w2 = sm_mul(w, w), k = sm_mul(A_, w2), lo = sm_mul(m, c_sub(G, k)), hi = sm_mul(m, c_add(G, k));
    part_head("The box on it: contact force R");
    fl("Upwards: R-mg = ma = -m" OMEGA SQ "x, so R = m(g-" OMEGA SQ "x)");
    fwd("R = " R0 "(g-" R1 "x)", m, w2);
    fl("Least at the top (x = a), greatest at the bottom (x = -a)");
    fw("Least: R = " R0, gd(lo)); fw("Greatest: R = " R0, gd(hi));
    if(isnumv(gf(lo))) av("Least R=", lo, "N"); else sv(plab("Least R="), lo);
    if(isnumv(gf(hi))) av("Greatest R=", hi, "N"); else sv(plab("Greatest R="), hi);
    cx q = sm_div(c_add(G, k), c_sub(G, k));
    int64_t n, d;
    if(c_rational(q, &n, &d) && n > 0 && d > 0) {
        char t[80];
        snprintf(t, sizeof t, "%d:%d", (int)n, (int)d);
        fl("Greatest : least ="); fl(t);
        answer_p("Greatest:least = "); answer_p(t);
    }
    part_head("It stays on when R " GE " 0 at the top");
    fl("g " GE " a" OMEGA SQ ", and " OMEGA " = 2" PIC "\xb9T");
    cx T2 = sm_div(c_times(4, mul_mul(Pi(), Pi(), A_)), G);
    fw("T" SQ " " GE " " R0, T2);
    cx Tm = isnumv(gf(T2)) ? c_flt(2 * M_PI * sqrt(fval(A_) / fval(m_g))) : 0;
    if(Tm) { fwd("T " GE " " R0, Tm); av("Least period=", Tm, "s"); }
    else { fwd("T " GE " 2" PIC RT(FRA(R0, "g")), A_); fa(plab(""), "T " GE " 2" PIC RT(FRA(R0, "g")), dn(A_)); }
    double lv = fval(gf(lo));
    if(isfinite(lv) && P) { fl(lv >= 0 ? "Here R is never below 0, so it stays on" : "Here R would be below 0, so it leaves the platform"); answer_p(lv >= 0 ? "It stays on the platform" : "It leaves the platform"); }
    return !cas_error;
}

//--- Equation of the trajectory, and which points can be reached -----------------------------

static bool t_mtrj(A)
{
    bool ok = true;
    cx U = fe(a, 0, &ok), X = fe(a, 3, &ok), Y = fe(a, 4, &ok), R = fe(a, 5, &ok);
    ang_t al;
    bool ha = ang_of(a, 1, AL, &al, &ok);
    g_of(a[2], 2, &ok);
    if(!ok) return false;
    if(X && !Y) return fail("Missing Value", "Fill in y too", 4);
    if(!X && Y && (ha || !U)) return fail("Missing Value", "Fill in x too", 3);
    static char const *const sn[] = { "tan " AL };
    cx x = c_sym(S_X), one = c_int(1), two = c_int(2), g = m_gt ? m_g : gf(G_());
    char t[160];
    slots(sn, 1);
    if(!U && X) {                           /* the slowest throw that reaches it */
        head("The least speed to reach it");
        fl("On the edge of what it can reach:");
        fw("y = " FRA("U" SQ, "2g") "-" FRA("gx" SQ, "2U" SQ));
        fw("So U" SQ " = g(y+" RT("x" SQ "+y" SQ) ")");
        cx u2 = sm_mul(g, c_add(Y, rt(sm_add(c_mul(X, X), c_mul(Y, Y)))));
        cx v = rt(u2);
        fwd("U = " R0, v);
        av("Least U=", v, "m/s");
        cx tt = sm_div(c_mul(v, v), c_mul(g, X));
        if(isnumv(tt)) { fwd("tan " AL " = U" SQ "\xb9(gx) = " R0, tt); ans_num("at " AL "=", dg(atan(fval(tt))), DEG); }
        return !cas_error;
    }
    if(!U) U = c_sym(20);
    cx k = sm_div(c_mul(two, c_mul(U, U)), g);        /* 2U^2/g */
    head("Equation of the trajectory");
    if(ha) snprintf(t, sizeof t, "Across: x = " R0 " cos %s" TMS "t", al.txt); else snprintf(t, sizeof t, "Across: x = " R0 " cos " AL TMS "t");
    fw(t, U);
    if(ha) snprintf(t, sizeof t, "Up: y = " R0 " sin %s" TMS "t-" HALF TMS R1 "t" SQ, al.txt); else snprintf(t, sizeof t, "Up: y = " R0 " sin " AL TMS "t-" HALF TMS R1 "t" SQ);
    fw(t, U, dn(g));
    snprintf(t, sizeof t, "From the first: t = " FRA("x", R0 " cos %s"), ha ? al.txt : AL);
    fw(t, U);
    if(ha) {
        cx yy = sm_less(c_mul(x, al.t), mul_div(x, x, c_mul(k, c_mul(al.c, al.c))));
        snprintf(t, sizeof t, "y = x tan %s-" FRA(R0 "x" SQ, "2" TMS R1 TMS "cos" SQ "%s"), al.txt, al.txt);
        fw(t, dn(g), sq(U));
        fw("y = " R0, yy);
        fa(plab("y="), R0, yy);
        cx tp = sm_mul(c_mul(k, al.s), al.c);
        part_head("Range and greatest height");
        fwd("y = 0: x = " R0, tp);
        av("Range=", tp, "m");
        cx H = sm_div(c_mul(k, c_mul(al.s, al.s)), c_int(4));
        fwd("Half way, x = " R0 ": y = " R1, sm_div(tp, two), H);
        av("Greatest height=", H, "m");
        if(X) {
            cx yx = sm_at(yy, S_X, X);
            part_head("At that x");
            fwd("x = " R0 ": y = " R1, X, yx);
            av("Height there=", yx, "m");
            double d = fval(yx) - fval(Y);
            if(isfinite(d)) { fwd(fabs(d) < 1e-9 ? "It goes through the point" : d > 0 ? "It passes " R0 " m above the point" : "It passes " R0 " m below the point", c_flt(fabs(d))); answer_p(fabs(d) < 1e-9 ? "It goes through the point" : d > 0 ? "It passes above the point" : "It passes below the point"); }
        }
        return !cas_error;
    }
    fw("y = x tan " AL "-" FRA(R0 "x" SQ, "2" TMS R1 TMS "cos" SQ AL), dn(g), sq(U));
    fw("1\xb9" "cos" SQ AL " = 1+tan" SQ AL " and 2" TMS R0 "\xb9" R1 " = " R2 ":", sq(U), dn(g), k);
    fw("y = x tan " AL "-" FRA("x" SQ, R0) "(1+tan" SQ AL ")", k);
    fa(plab("y=x tan " AL "-"), FRA("x" SQ, R0) "(1+tan" SQ AL ")", k);
    fw(TMS " " R0 "\xb9x" SQ ":", k);
    char const *q0 = "tan" SQ AL "-" FRA(R0, "x") "tan " AL "+" FRA(R0 "y", "x" SQ) "+1 = 0";
    fw(q0, k);
    fa(plab(""), q0, k);
    part_head("Which points it can reach");
    fl("A quadratic in tan " AL ". Real roots when b" SQ "-4ac " GE " 0:");
    fw("(" FRA(R0, "x") ")" SQ "-4(" FRA(R0 "y", "x" SQ) "+1) " GE " 0", k);
    cx h = sm_div(k, c_int(4)), edge = sm_less(h, mul_div(x, x, k));
    fw(TMS " x" SQ "\xb9(4" TMS R0 "): y " LE " " R1, k, edge);
    fa(plab("Edge: "), "y=" R0, edge);
    fw("y < " R0 ": two values of tan " AL ", two angles reach it", edge);
    fw("y = " R0 ": one value, just one angle reaches it", edge);
    fw("y > " R0 ": no real root, it can't get there", edge);
    answer_p("Under the curve: two angles");
    answer_p("On the curve: one angle");
    answer_p("Above the curve: out of reach");
    part_head("Greatest range on level ground");
    cx mr = sm_div(k, two);
    fw("y = 0 on the edge: x" SQ " = " R0 TMS R1 ", x = " R2, k, h, mr);
    fl("At " AL " = 45" DEG);
    if(isnumv(mr)) av("Greatest range=", mr, "m"); else sv(plab("Greatest range="), mr);
    if(R && isnumv(mr) && isnumv(R)) {
        bool can = fval(R) <= fval(mr) + 1e-9;
        fwd(can ? R0 " " LE " " R1 ", so it can reach " R0 " m" : R0 " > " R1 ", so it can't reach " R0 " m", R, mr);
        answer_p(can ? "Yes: it can reach that far" : "No: it can't reach that far");
    }
    if(Y && !(X && isnumv(X) && isnumv(Y) && isnumv(k))) {     /* landing at a height: y = -h, x = X, or just y */
        cx x_ = X ? X : x, top = sm_less(c_mul(k, h), c_mul(k, Y));
        part_head("As far as it can go at that height");
        fw(X ? "x = " R0 ", y = " R1 ", all " TMS R2 ":" : "y = " R1 ", all " TMS R2 ":", x_, Y, sm_mul(x_, x_));
        cx b_ = sm_mul(k, x_), c_ = sm_add(c_mul(x_, x_), c_mul(k, Y)), xx = sm_mul(x_, x_);
        fw(R0 "tan" SQ AL "-" R1 "tan " AL "+" R2 " = 0", xx, b_, c_);
        fa(plab(""), R0 "tan" SQ AL "-" R1 "tan " AL "+" R2 " = 0", xx, b_, c_);
        fl("Real roots: b" SQ "-4ac " GE " 0");
        fw("(" R0 ")" SQ "-4" TMS R1 TMS "(" R2 ") " GE " 0", b_, xx, c_);
        fw(R0 " " LE " " R1, xx, top);
        fa(plab("Greatest: "), R0 "=" R1, xx, top);
        if(isnumv(top) && fval(top) >= 0) { fwd("x = " R0, rt(top)); av("Greatest x=", rt(top), "m"); }
        fl("Edge of the region: put y back for that height");
        fw("x" SQ " = " R0 "-" R1 "y, so y = " R2, sm_mul(k, h), k, edge);
        return !cas_error;
    }
    if(X) {
        part_head("The angles that reach that point");
        fwd("x = " R0 ", y = " R1 ":", X, Y);
        cx b = sm_div(k, X), c = sm_add(mul_div(k, Y, c_mul(X, X)), one);
        fwd("tan" SQ AL "-" R0 " tan " AL "+" R1 " = 0", b, c);
        double B = fval(b), D = B * B - 4 * fval(c);
        if(!isfinite(D)) return !cas_error;
        if(D < -1e-9) { fl("b" SQ "-4ac < 0: no angle reaches it"); answer_p("No angle reaches it"); return true; }
        D = D < 0 ? 0 : sqrt(D);
        for(int i = 0; i < (D > 0 ? 2 : 1); i++) {
            double v = (B + (i ? D : -D)) / 2;
            fwd("tan " AL " = " R0 ", " AL " = " R1 DEG, c_flt(v), c_flt(dg(atan(v))));
            ans_num(i ? "or " AL "=" : AL "=", dg(atan(v)), DEG);
        }
    }
    return !cas_error;
}
