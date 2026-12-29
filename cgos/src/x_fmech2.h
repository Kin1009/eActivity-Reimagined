/* V110FMMECH: Further Maths mechanics, second part (x_fmech.h's helpers): centres of mass, toppling, forces at a point,
   a lamina with a couple, a rod or prism against a wall, projectiles on a slope, springs, motion with vectors, variable
   forces, the sentences for "explain". */
#define YBAR "\xc3"

/* the points (x,y),(x,y) of a field; a single number is (x,0). 0: none (or an error, ok false) */
static cx pts_z[8];                         /* the third coordinates, 0 when there are none */
static int pts_of(A, int f, cx (*p)[2], int max, bool *ok)
{
    for(int i = 0; i < 8; i++) pts_z[i] = 0;
    char it[8][80];
    if(!*ok || !a[f][0]) return 0;
    int n = split_top(a[f], it, 8);
    if(n == 2 && it[0][0] != '(') { p[0][0] = parse(it[0], f, ok); p[0][1] = parse(it[1], f, ok); return *ok ? 1 : 0; }     /* x,y without brackets */
    if(n > max) n = max;
    for(int i = 0; i < n; i++) {
        char *s = it[i];
        int m = (int)strlen(s);
        char q[3][80];
        if(s[0] == '(' && s[m - 1] == ')') { s[m - 1] = 0; s++; }
        int k = split_top(s, q, 3);
        if(k < 1) { *ok = fail("Syntax ERROR", "Type each point as (x,y)", f); return 0; }
        p[i][0] = deg_trig(parse(q[0], f, ok));
        p[i][1] = k > 1 && *ok ? deg_trig(parse(q[1], f, ok)) : c_int(0);
        if(k > 2 && *ok) pts_z[i] = deg_trig(parse(q[2], f, ok));
        if(!*ok) return 0;
    }
    return n;
}
/* a polygon's area (0: its corners are in a line) and centre */
static cx poly_area(cx (*p)[2], int n, cx *g)
{
    cx s = c_int(0), gx = c_int(0), gy = c_int(0);
    for(int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        cx k = mul_sub(p[i][0], p[j][1], c_mul(p[j][0], p[i][1]));
        s = c_add(s, k);
        gx = c_add(gx, c_mul(c_add(p[i][0], p[j][0]), k));
        gy = c_add(gy, c_mul(c_add(p[i][1], p[j][1]), k));
    }
    s = xp((s));
    if(cas_error || c_is(s, 0)) return 0;
    g[0] = sm_div(cas_expand(gx), c_times(3, s));
    g[1] = sm_div(cas_expand(gy), c_times(3, s));
    if(sval(s) < 0) s = c_neg(s);
    return sm_div(s, c_int(2));
}
static cx whole_frac(cx v)
{
    if(isnumv(v) && c_type(v) == C_ADD) { cx w = nice(v); if(w && !cas_error) return w; cas_error = 0; }     /* with e in it: one fraction */
    return flat(v);
}
/* hung from p: G is straight below it */
static void hung(cx const *p, cx const *g)
{
    part_head("Hung up: G is straight below that point");
    cx dx = sm_less(g[0], p[0]), dy = sm_less(g[1], p[1]);
    fwd("From it to G: " R0 " across, " R1 " up", dx, dy);
    if(c_is(dx, 0) || c_is(dy, 0)) { fl("G is in line with it: no turn"); return; }
    cx t = sm_div(dx, dy);
    if(sval(t) < 0) t = sm_neg(t);
    fwd("tan " THETA " = " FRA(R0, R1), sval(dx) < 0 ? c_neg(dx) : dx, sval(dy) < 0 ? c_neg(dy) : dy);
    if(!isnumv(t)) { sv(plab("tan(y-direction, vertical)="), t); return; }
    double d = dg(atan(fval(t)));
    fwd("The y-direction makes " R0 DEG " with the vertical, the x-direction " R1 DEG, c_flt(d), c_flt(90 - d));
    ans_num("x-direction with vertical=", 90 - d, DEG);
    ans_num("y-direction with vertical=", d, DEG);
}

/* Centre of mass of parts: each (shape, size, where); then densities, hung from */
/* in 3D: the angle each axis makes with the vertical, which goes from the point through G */
static void hung3(cx const *p, cx pz, cx const *g, cx gz)
{
    part_head("Hung up: G is straight below that point");
    cx d[3] = { sm_less(g[0], p[0]), sm_less(g[1], p[1]), sm_less(gz, pz) };
    cx D = rt(xp(c_add(mul_add(d[0], d[0], c_mul(d[1], d[1])), c_mul(d[2], d[2]))));
    fwd("From it to G: (" R0 ", " R1 ", " R2 "), length " R3, d[0], d[1], d[2], D);
    for(int k = 0; k < 3; k++) {
        double c = fval(d[k]) / fval(D);
        if(!isfinite(c)) return;
        char t[60];
        snprintf(t, sizeof t, "%c-direction: cos " THETA " = " R0 "\xb9" R1 ", " THETA " = " R2 DEG, 'x' + k);
        fwd(t, d[k], D, c_flt(dg(acos(c))));
        snprintf(t, sizeof t, "%c-direction with vertical=", 'x' + k);
        ans_num(t, dg(acos(c)), DEG);
    }
}
static bool t_mcomp(A, uint8_t const *ch)
{
    enum { PART, POLY, ROD, SUP, SDN, SRT, SLF, DISC, CYL, CONE, HEMI, SHELL, TUBE, BALL };
    static char const *const sh[] = { "mass", "area", "length", "semicircle", "semicircle", "semicircle", "semicircle", "circle", "cylinder", "cone", "hemisphere", "hollow hemisphere", "hollow cylinder", "sphere" };
    bool ok = true, twod = false;
    cx Z = c_int(0), pz[4];                 /* masses in 3D: (x,y,z) */
    bool three = false;
    cx M = c_int(0), X[2] = { c_int(0), c_int(0) }, pi = Pi(), dens[4] = { 0 };
    char t[200], it[4][80];
    int nd = a[12][0] ? split_top(a[12], it, 4) : 0, n = 0;
    for(int i = 0; i < nd; i++) dens[i] = parse(it[i], 12, &ok);
    head("Each part: how much, and its centre");
    cx mk[4], pk[4][2];
    for(int i = 0; i < 4 && ok; i++) {
        int k = ch[3 * i];
        if(!a[3 * i + 1][0]) continue;
        cx p[8][2], z[8][2], m = 0, g[2] = { c_int(0), c_int(0) };
        int np = pts_of(a, 3 * i + 2, p, 1, &ok);
        cx gz = np && pts_z[0] ? pts_z[0] : 0;
        int nz = pts_of(a, 3 * i + 1, z, 8, &ok);
        if(!ok) return false;
        three |= gz != 0;
        pz[n] = gz ? gz : c_int(0);
        if(np) { g[0] = p[0][0]; g[1] = p[0][1]; }
        cx r = z[0][0], h = z[0][1], q = c_div(c_times(4, r), c_times(3, pi));
        switch(k) {
        case PART: m = r; break;
        case POLY: if(nz < 3) return fail("Missing Value", "Corners: (0,0),(4,0),(4,3)\nin order round it", 3 * i + 1); { cx c[2]; m = poly_area(z, nz, c); if(!m) return fail("Math ERROR", "The corners are in a line", 3 * i + 1); g[0] = sm_add(g[0], c[0]); g[1] = sm_add(g[1], c[1]); } break;
        case ROD: if(nz < 2) return fail("Missing Value", "Its two ends: (0,0),(4,3)", 3 * i + 1); { cx d[2] = { sm_less(z[1][0], z[0][0]), sm_less(z[1][1], z[0][1]) }; m = vmagn(d); for(int j = 0; j < 2; j++) g[j] = sm_add(g[j], c_div(c_add(z[0][j], z[1][j]), c_int(2))); } break;
        case SUP: case SDN: g[1] = k == SUP ? c_add(g[1], q) : c_sub(g[1], q); m = mul_div(pi, c_mul(r, r), c_int(2)); break;
        case SRT: case SLF: g[0] = k == SRT ? c_add(g[0], q) : c_sub(g[0], q); m = mul_div(pi, c_mul(r, r), c_int(2)); break;
        case DISC: m = c_mul(pi, c_mul(r, r)); break;
        case CYL: case CONE: case TUBE:
            if(c_is(h, 0)) return fail("Missing Value", "Size: radius,height", 3 * i + 1);
            g[0] = c_add(g[0], c_div(h, c_int(k == CONE ? 4 : 2)));
            if(sval(h) < 0) h = c_neg(h);
            m = k == TUBE ? c_times(2, c_mul(pi, c_mul(r, h))) : mul_mul(pi, c_mul(r, r), h);
            if(k == CONE) m = c_div(m, c_int(3));
            break;
        case HEMI: case SHELL:
            g[0] = c_add(g[0], c_mul(k == HEMI ? c_rat(3, 8) : c_rat(1, 2), r));
            if(sval(r) < 0) r = c_neg(r);
            m = k == HEMI ? c_mul(c_rat(2, 3), c_mul(pi, c_powi(r, 3))) : c_times(2, c_mul(pi, c_mul(r, r)));
            break;
        case BALL: m = c_mul(c_rat(4, 3), c_mul(pi, c_powi(r, 3))); break;
        }
        if(i < nd) m = c_mul(m, dens[i]);
        m = sm(m); g[0] = sm(g[0]); g[1] = sm(g[1]);
        if(!m || cas_error) return fail("Math ERROR", "Check that part's size", 3 * i + 1);
        snprintf(t, sizeof t, gz ? (k ? "Part %d (%s): " R0 " at (" R1 ", " R2 ", " R3 ")" : "%d: %s " R0 " at (" R1 ", " R2 ", " R3 ")") : k ? "Part %d (%s): " R0 " at (" R1 ", " R2 ")" : "%d: %s " R0 " at (" R1 ", " R2 ")", i + 1, sh[k]);
        fw(t, m, g[0], g[1], gz ? gz : c_int(0));
        Z = c_add(Z, c_mul(m, pz[n]));
        if(!c_is(g[1], 0)) twod = true;
        mk[n] = m; pk[n][0] = g[0]; pk[n][1] = g[1]; n++;
        M = c_add(M, m);
        for(int j = 0; j < 2; j++) X[j] = c_add(X[j], c_mul(m, g[j]));
    }
    if(!ok) return false;
    if(!n) return fail("Missing Value", "Fill in Part 1's size", 1);
    M = sm(M);
    if(c_is(M, 0)) return fail("Math ERROR", "Nothing is left", 1);
    part_head("Moments: total" TMS "centre = each part" TMS "its centre");
    cx G[2];
    for(int j = 0; j < (twod ? 2 : 1); j++) {
        int k = snprintf(t, sizeof t, c_type(M) == C_ADD ? "(\x06" "9)%s = " : "\x06" "9%s = ", j ? YBAR : XBAR);
        cx rf[10];
        for(int i = 0; i < n; i++) { k += snprintf(t + k, sizeof t - k, "%s\x06%d" TMS "\x06%d", i ? "+" : "", 2 * i, 2 * i + 1); rf[2 * i] = mk[i]; rf[2 * i + 1] = pk[i][j]; }
        for(int i = 2 * n; i < 10; i++) rf[i] = c_int(0);
        rf[9] = M;
        fw(t, rf[0], rf[1], rf[2], rf[3], rf[4], rf[5], rf[6], rf[7], rf[8], rf[9]);
        G[j] = sm_div(X[j], M);
        snprintf(t, sizeof t, "%s = " R0, j ? YBAR : XBAR);
        fw(t, whole_frac(G[j]));
        snprintf(t, sizeof t, "%s=", j ? YBAR : XBAR);
        if(isnumv(G[j]) && has_fn(G[j])) ans_num(t, fval(G[j]), ""); else val_p(t, isnumv(G[j]) && c_type(G[j]) != C_ADD ? G[j] : whole_frac(G[j]));
    }
    if(!twod) G[1] = c_int(0);
    cx Gz = 0;
    if(three) {
        int k = snprintf(t, sizeof t, c_type(M) == C_ADD ? "(\x06" "9)z = " : "\x06" "9z = ");
        cx rf[10];
        for(int i = 0; i < 10; i++) rf[i] = c_int(0);
        for(int i = 0; i < n; i++) { k += snprintf(t + k, sizeof t - k, "%s\x06%d" TMS "\x06%d", i ? "+" : "", 2 * i, 2 * i + 1); rf[2 * i] = mk[i]; rf[2 * i + 1] = pz[i]; }
        rf[9] = M;
        fw(t, rf[0], rf[1], rf[2], rf[3], rf[4], rf[5], rf[6], rf[7], rf[8], rf[9]);
        Gz = sm_div(Z, M);
        fw("z = " R0, whole_frac(Gz));
        val_p("z=", whole_frac(Gz));
    }
    cx at_[2];
    if(a[14][0] && vec2(a, 14, at_, &ok)) {     /* where G is said to be: the letter in it */
        part_head("G is there: find the letter");
        for(int i = 0; i < (twod ? 2 : 1); i++) if(!isnumv(G[i])) { cx f = cas_together(G[i]); if(f && !cas_error) G[i] = f; cas_error = 0; }
        for(int i = 0; i < 26; i++) {       /* masses 7M, 2M, KM: the M cancels */
            cx one = cas_subst(M, i, c_int(1));
            if(c_free_of(M, i) || !c_is(sm_less(c_mul(one, c_sym(i)), M), 0)) continue;
            for(int z = 0; z < 2; z++) { X[z] = xp(cas_subst(X[z], i, c_int(1))); G[z] = sm_at(G[z], i, c_int(1)); }
            M = xp(one);
            fw("Divide by " R0, c_sym(i));
            break;
        }
        int s = only_letter(c_sub(G[0], at_[0])), j = 0;
        if(s < 0 && twod) { j = 1; s = only_letter(c_sub(G[1], at_[1])); }
        if(s < 0) return fail("Missing Value", "One letter to find in the sizes", 14);
        cx e = cas_top(c_sub(G[j], at_[j])), rs;
        fw(R0 " = " R1, whole_frac(G[j]), at_[j]);
        fw(R0 " = " R1 TMS "(" R2 ")", sm(X[j]), at_[j], M);
        cx ex_ = xp(c_sub(X[j], c_mul(at_[j], M)));
        cx pf = xp(c_div(ex_, pi));
        fw(R0 " = 0", c_free_of(pf, S_PI) ? pf : ex_);
        rs = zeros_of(e, s);
        if(!rs || cas_error) { cas_error = 0; rs = cas_solve_numeric(c_rel(R_EQ, e, c_int(0)), s); }
        if(!rs || cas_error) return fail("Math ERROR", "No answer: check the values", 14);
        int k = 0;
        for(int i = 0; i < (c_type(rs) == C_LIST ? c_n(rs) : 1); i++) {
            cx z = c_type(rs) == C_LIST ? c_arg(rs, i) : rs;
            if(c_type(z) == C_REL) z = c_arg(z, 1);
            double d = fval(z), mv = fval(cas_subst(M, s, z));
            if(!isfinite(d)) continue;
            if(d <= 1e-9 || mv <= 1e-9) { fw(R0 " = " R1 ": not possible", c_sym(s), dn(z)); continue; }
            fw(R0 " = " R1, c_sym(s), dn(z));
            char nm[8], l[12];
            fm_sym_name(s, nm);
            snprintf(l, sizeof l, "%s=", nm);
            av(l, z, ""); k++;
            if(!twod) continue;
            cx o_ = c_sub(at_[1 - j], cas_subst(G[1 - j], s, z));      /* the other part gives the other letter */
            int s1 = only_letter(o_);
            if(s1 < 0 || s1 == s) continue;
            cx y = root1(cas_top(o_), s1);
            if(!y || cas_error) { cas_error = 0; continue; }
            fw(R0 " = " R1 ": " R2 " = " R3, at_[1 - j], sm_at(G[1 - j], s, z), c_sym(s1), dn(y));
            fm_sym_name(s1, nm);
            snprintf(l, sizeof l, "%s=", nm);
            av(l, y, "");
        }
        if(!k) answer_p("Not possible");
    }
    cx p[1][2];
    if(pts_of(a, 13, p, 1, &ok)) {
        if(three) hung3(p[0], pts_z[0] ? pts_z[0] : c_int(0), G, Gz); else hung(p[0], G);
    }
    return ok && !cas_error;
}

/* the integral of f from lo to hi: exactly, else a number (letters: 0) */
static cx dint(cx f, int s, cx lo, cx hi, cx *F)
{
    f = sm(f);
    cx I = f ? integ(f, s) : 0;
    *F = 0;
    cas_work_reset();
    if(I && !cas_error) { *F = I; cx v = sm_less(cas_subst(I, s, hi), cas_subst(I, s, lo)); if(v && !cas_error) return v; }
    cas_error = 0;
    double L = fval(lo), H = fval(hi), r = 0;
    if(!isfinite(L) || !isfinite(H)) return 0;
    for(int i = 0; i < 400; i++) {          /* Gauss, 2 points a strip: no value at the ends needed */
        double w = (H - L) / 400, m = L + (i + 0.5) * w, k = w / 2 / sqrt(3);
        r += w / 2 * (ev_at(f, s, m - k, -1, 0) + ev_at(f, s, m + k, -1, 0));
    }
    return isfinite(r) ? c_flt(r) : 0;
}
/* Centre of mass under a curve: 0 lamina, solid about x, about y; 1 y=, 2 from, 3 to, 4 lower, 5 then y=, 6 to, 7 cut off, 8 could it be, 9 hung from, 10 density */
static bool t_mcomc(A, uint8_t const *ch)
{
    bool ok = true;
    int kind = ch[0], s = S_X;
    cx f[2] = { fe(a, 1, &ok), fe(a, 5, &ok) }, lo = fe(a, 2, &ok), hi = fe(a, 3, &ok), low = fe(a, 4, &ok), h2 = fe(a, 6, &ok), be = fe(a, 8, &ok), rho = fe(a, 10, &ok);
    if(!ok) return false;
    bool sol = kind == 1 || kind == 2;
    if(kind == 3) { f[0] = c_int(1); f[1] = low = 0; if(!rho) return fail("Missing Value", "Fill in the density", 10); }
    if(!f[0]) return fail("Missing Value", "Fill in the curve", 1);
    if(rho && a[7][0]) return fail("Math ERROR", "Not with a density that varies", 7);
    if(f[1] && !h2) return fail("Missing Value", "Fill in where the second one\nends", 6);
    if(kind == 2 && !c_free_of(f[0], SY)) s = SY;
    if(kind == 2 && s == S_X && !c_free_of(f[0], S_X)) return fail("Syntax ERROR", "About the y-axis: x= in Y\n(make x the subject)", 1);
    if(kind == 2) s = SY;
    if(!lo) lo = c_int(0);
    if(!low) low = c_int(0);
    if(!hi) {                               /* to where the curve meets the axis (or the lower curve) */
        cx e = c_sub(f[0], low), z = zeros_of(e, s);
        if(!z || cas_error) { cas_error = 0; z = cas_solve_numeric(c_rel(R_EQ, e, c_int(0)), s); }
        double b = INFINITY;
        for(int i = 0; z && !cas_error && i < (c_type(z) == C_LIST ? c_n(z) : 1); i++) {
            cx q = c_type(z) == C_LIST ? c_arg(z, i) : z;
            if(c_type(q) == C_REL) q = c_arg(q, 1);
            double d = fval(q);
            if(d > fval(lo) + 1e-9 && d < b) { b = d; hi = q; }
        }
        cas_error = 0;
        if(!hi) return fail("Missing Value", "Fill in where it ends", 3);
        head(c_is(low, 0) ? "Where it meets the axis" : "Where the curves meet");
        fw(R0 " = " R1 ": " R2 " = " R3, f[0], low, c_sym(s), hi);
        av(s == SY ? "Meets it at y=" : "Meets it at x=", hi, "");
        next_part();
    }
    char const *mn = rho ? "M" : kind ? "V" : "A", *de = rho ? RHO : "";
    char const *v = s == SY ? "y" : "x", *y = s == SY ? "x" : "y";
    char t[200];
    cx M = c_int(0), X[2] = { c_int(0), c_int(0) }, F;
    for(int k = 0; k < (f[1] ? 2 : 1); k++) {
        cx p = k ? hi : lo, q = k ? h2 : hi, g = f[k], w = c_sym(s), sq = mul_sub(g, g, k ? c_int(0) : c_mul(low, low));
        if(f[1]) { snprintf(t, sizeof t, "%s = " R0 ", from " R1 " to " R2, y); }
        head(rho ? k ? "Mass and moments, second part" : "Mass and moments" : kind ? k ? "Volume and moment, second part" : "Volume and moment" : k ? "Area and moments, second part" : "Area and moments");
        if(f[1]) fw(t, g, p, q);
        cx d = kind == 3 ? c_int(1) : kind ? sq : k ? g : c_sub(g, low);
        if(rho) { d = c_mul(rho, d); sq = c_mul(rho, sq); }
        cx A_ = dint(d, s, p, q, &F);
        snprintf(t, sizeof t, sol ? "%s = " PIC INTG "%s%s" SQ "d%s = " PIC INTG "(" R0 ")d%s" : "%s = " INTG "%s%sd%s = " INTG "(" R0 ")d%s", mn, de, kind == 3 ? "" : y, v, v);
        fw(t, xp((d)));
        if(!A_) return fail("Math ERROR", "That can't be integrated here", 1);
        fw(sol ? "= " PIC TMS R0 " (from " R1 " to " R2 ") = " PIC TMS R3 : "= " R0 " (from " R1 " to " R2 ") = " R3, F ? F : c_int(0), p, q, A_);
        cx mx = dint(c_mul(w, d), s, p, q, &F);
        if(!mx) return fail("Math ERROR", "That can't be integrated here", 1);
        snprintf(t, sizeof t, sol ? "%s%s = " PIC INTG "%s%s%s" SQ "d%s = " PIC TMS R0 : "%s%s = " INTG "%s%s%sd%s = " R0, mn, s == SY ? YBAR : XBAR, v, de, kind == 3 ? "" : y, v);
        fw(t, mx);
        if(F) fw("(integral: " R0 ")", F);
        M = c_add(M, A_); X[0] = c_add(X[0], mx);
        if(!kind) {
            cx my = dint(c_div(sq, c_int(2)), s, p, q, &F);
            if(!my) return fail("Math ERROR", "That can't be integrated here", 1);
            fw(rho ? "M" YBAR " = " HALF INTG RHO "y" SQ "dx = " R0 : "A" YBAR " = " HALF INTG "y" SQ "dx = " R0, my);
            if(F) fw("(integral: " R0 ")", F);
            X[1] = c_add(X[1], my);
        }
        next_part();
    }
    if(!kind && a[7][0]) {
        cx p[8][2], g[2];
        int n = pts_of(a, 7, p, 8, &ok);
        if(!ok) return false;
        cx ar = n >= 3 ? poly_area(p, n, g) : 0;
        if(!ar) return fail("Syntax ERROR", "Cut off: at least 3 corners,\n(K,0),(4,0),(4,4)", 7);
        head("Take away the part cut off");
        if(n == 3) fl("A triangle's centre is the mean of its corners");
        fw("Area = " R0 ", centre (" R1 ", " R2 ")", ar, g[0], g[1]);
        fw("A = " R0 "-" R1, sm(M), ar);
        fw("A" XBAR " = " R0 "-" R1 TMS R2, sm(X[0]), ar, g[0]);
        fw("A" YBAR " = " R0 "-" R1 TMS R2, sm(X[1]), ar, g[1]);
        M = c_sub(M, ar);
        for(int j = 0; j < 2; j++) X[j] = c_sub(X[j], c_mul(ar, g[j]));
        next_part();
    }
    head("Centre of mass");
    if(!kind && !rho && !f[1] && !a[7][0] && c_is(sm(c_add(lo, hi)), 0) && c_is(sm(c_sub(c_sub(f[0], low), cas_subst(c_sub(f[0], low), S_X, c_neg(c_sym(S_X))))), 0)) fl("It is symmetrical about the y-axis, so " XBAR " = 0");
    cas_error = 0;
    cx G[2] = { 0, 0 };
    for(int j = 0; j < (kind ? 1 : 2); j++) {
        char const *b = kind == 2 || j ? YBAR : XBAR;
        G[j] = cas_simplify_more(sm_div(sm(X[j]), sm(M)));
        if(!G[j] || cas_error) { cas_error = 0; G[j] = sm_div(X[j], M); }
        if(!G[j] || cas_error) return fail("Math ERROR", "Check the curve and its ends", 1);
        cx w = isnumv(G[j]) && c_type(G[j]) != C_ADD ? G[j] : whole_frac(G[j]);
        snprintf(t, sizeof t, "%s = " FRA(R0, R1) " = " R2, b);
        fw(t, sm(X[j]), sm(M), w);
        snprintf(t, sizeof t, "%s=", b);
        val_p(t, w);
    }
    if(be) {                                /* can it be there: solve for the letter; the letter is a corner between the ends */
        cx g = kind ? G[0] : G[1];
        int l = only_letter(g);
        if(l < 0) return fail("Math ERROR", "It has no letter to find", 8);
        part_head("Could it be there?");
        cx r = root1(c_sub(cas_top(c_sub(g, be)), c_int(0)), l);
        fw(R0 " = " R1, whole_frac(g), be);
        if(!r) { fl("There is no value of the letter, so it cannot be"); answer_p("No: it cannot be"); return true; }
        fw(R0 " = " R1, c_sym(l), r);
        double d = fval(r), L = fval(lo), H = fval(f[1] ? h2 : hi);
        bool in = d > L && d < H;
        fw(in ? "This is between " R0 " and " R1 ", so it can be" : "But it is between " R0 " and " R1 ", so the centre of mass cannot be there", lo, f[1] ? h2 : hi);
        fa(plab(in ? "Yes: " : "No: "), in ? R0 "=" R1 : R0 "=" R1 " is not from " R2 " to " R3, c_sym(l), r, lo, f[1] ? h2 : hi);
    }
    cx p[1][2];
    if(pts_of(a, 9, p, 1, &ok)) {
        if(kind) { cx g[2] = { kind == 2 ? c_int(0) : G[0], kind == 2 ? G[0] : c_int(0) }; hung(p[0], g); }
        else hung(p[0], G);
    }
    return ok && !cas_error;
}

/* Slide or topple: 0 width, 1 height, 2 mu, 3 G up, 4 G from the lower edge, 5 slope */
static bool t_mtop(A)
{
    bool ok = true;
    cx w = fe(a, 0, &ok), h = fe(a, 1, &ok), mu = fe(a, 2, &ok), y = fe(a, 3, &ok), x = fe(a, 4, &ok);
    ang_t g;
    bool hg = ang_of(a, 5, AL, &g, &ok);
    if(!ok) return false;
    if(!y && !h) return fail("Missing Value", "Fill in its height", 1);
    if(!x && !w && mu) {                    /* the width for which it slides before it topples */
        cx k = sm_mul(mu, c_times(2, y ? y : c_div(h, c_int(2))));
        head("Width so that it slides first");
        fl("About to slide: F = " MU "R, mg sin " AL " = " MU "mg cos " AL ", so tan " AL " = " MU);
        fwd("tan " AL " = " R0, mu);
        if(isnumv(mu)) fwd(AL " = " R0 DEG, c_flt(dg(atan(fval(mu)))));
        fw("About to topple: G is above the lower edge, tan " AL " = w\xb9" R0, y ? dn(c_times(2, y)) : dn(h));
        fl("It slides first when that angle is the smaller one:");
        fw(R0 " < w\xb9" R1 ", so w > " R2, dn(mu), y ? dn(c_times(2, y)) : dn(h), dn(k));
        fa(plab("Slides first: "), "w > " R0, dn(k));
        fa(plab("Topples first: "), "w < " R0, dn(k));
        return !cas_error;
    }
    if(!x && !w) return fail("Missing Value", "Fill in its width along\nthe slope", 0);
    if(!x) x = sm_div(w, c_int(2));
    if(!y) y = sm_div(h, c_int(2));
    head("When it topples");
    fl("About to topple: G is straight above the lower edge");
    cx t = sm_div(x, y);
    fw("tan " AL " = " R0 "\xb9" R1 " = " R2, x, y, isnumv(t) ? dn(t) : t);
    double dt = NAN, ds = NAN;
    if(isnumv(t)) { dt = dg(atan(fval(t))); fwd(AL " = " R0 DEG, c_flt(dt)); ans_num("Topples at " AL "=", dt, DEG); }
    else sv(plab("Topples at tan " AL "="), t);
    if(mu) {
        part_head("When it slides");
        fl("Along the slope F = mg sin " AL ", across it R = mg cos " AL);
        fl("About to slide: F = " MU "R, so tan " AL " = " MU);
        if(isnumv(mu)) { ds = dg(atan(fval(mu))); fwd("tan " AL " = " R0 ", " AL " = " R1 DEG, mu, c_flt(ds)); ans_num("Slides at " AL "=", ds, DEG); }
        else sv(plab("Slides at tan " AL "="), mu);
        part_head("Which is first");
        if(isfinite(dt) && isfinite(ds)) {
            fwd(dt < ds ? "" R0 " < " R1 ", so it topples first, without sliding" : R1 " < " R0 ", so it slides first, without toppling", t, mu);
            answer_p(dt < ds ? "It topples first" : "It slides first");
        }
        else {
            fw("It topples first if " R0 " < " R1, t, mu);
            cx df = sm(c_sub(t, mu)), k = 0;
            int L = -1, n = 0;
            for(int i = 0; i < 26; i++) if(!c_free_of(df, i)) { L = i; n++; }
            if(n == 1) k = root1(cas_top(df), L);
            cas_error = 0;
            double lo = k ? fval(gf(cas_subst(df, L, c_mul(c_rat(1, 2), k)))) : NAN;
            if(k && sval(k) > 0 && isfinite(lo)) {      /* one letter left: its values */
                cx l = c_sym(L);
                fa(plab("Topples first: "), lo < 0 ? R0 " < " R1 : R0 " > " R1, l, k);
                fw(lo < 0 ? "It slides first if " R0 " > " R1 : "It slides first if " R0 " < " R1, l, k);
                fa(plab("Slides first: "), lo < 0 ? R0 " > " R1 : R0 " < " R1, l, k);
            }
            else fa(plab(""), "It topples first if " R0 " < " R1, t, mu);
        }
    }
    if(hg && g.num && isfinite(dt)) {
        part_head("On this slope");
        bool tp = fval(g.t) > fval(t) + 1e-12, sl = mu && isnumv(mu) && fval(g.t) > fval(mu) + 1e-12;
        fwd("tan " AL " = " R0, g.t);
        answer_p(tp && sl ? "It slides and it would topple" : tp ? "It topples" : sl ? "It slides" : "It stays in equilibrium");
    }
    return !cas_error;
}

/* Forces at a point in equilibrium: size and direction (degrees from the right, anticlockwise) of up to 4; what is empty is found */
/* a force in terms of one letter (a weight W, 2mg): answers come out as multiples of it */
static bool mpt_weight(cx f, int *W)
{
    if(c_type(f) != C_SYM && c_type(f) != C_MUL) return false;
    int s = c_type(f) == C_SYM ? c_kind(f) : -1;
    for(int i = 0; s < 0 && i < c_n(f); i++) if(c_type(c_arg(f, i)) == C_SYM) s = c_kind(c_arg(f, i));
    if(s < 0 || (*W >= 0 && *W != s)) return false;
    *W = s;
    return true;
}
static void opposite(double f) { if(f < -1e-9) answer_text("(the opposite way)"); }
static bool t_mpt(A)
{
    int W = -1, wm = -1, wl_ = 12;
    bool ok = true;
    double F[4], D[4], sx = 0, sy = 0;
    int us = 0, ud = 0, is[4], id[4], tot = 0, em = 0;
    for(int i = 0; i < 8; i++) em += !a[i][0] && (i < 6 || a[i ^ 1][0]);   /* two empty: a letter is a given size */
    for(int i = 0; i < 4; i++) {
        F[i] = D[i] = NAN;
        if(!a[2 * i][0] && !a[2 * i + 1][0]) { if(i < 3) { us++; ud++; is[us - 1] = id[ud - 1] = i; } else F[i] = D[i] = 0; continue; }
        cx f = fe(a, 2 * i, &ok), d = fe(a, 2 * i + 1, &ok);
        if(!ok) return false;
        if(d && c_type(d) == C_LIST) {      /* along (0.8,-0.6): a direction read off a diagram's lengths */
            if(c_n(d) != 2 || !isnumv(c_arg(d, 0)) || !isnumv(c_arg(d, 1))) return fail("Syntax ERROR", "Direction: an angle, or (0.8,-0.6)", 2 * i + 1);
            d = c_flt(dg(atan2(fval(c_arg(d, 1)), fval(c_arg(d, 0)))));
            char q[60], n1[16];
            num(fval(d) < 0 ? fval(d) + 360 : fval(d), 5, n1, sizeof n1);
            snprintf(q, sizeof q, "Direction %d: %s" DEG, i + 1, n1);
            fl(q);
        }
        if(f && !isnumv(f) && em < 2 && wm < 0 && !c_free_of(f, SG) && c_type(f) == C_MUL) {      /* a weight Mg with the mass to find */
            cx r = sm_div(f, c_sym(SG));
            if(c_type(r) == C_SYM) { wm = i; wl_ = c_kind(r); f = 0; }
        }
        if(wm == i) F[i] = NAN;
        if(f) { F[i] = fval(f); if(!isfinite(F[i])) { if(em >= 2 && mpt_weight(f, &W)) { F[i] = fval(cas_subst(f, W, c_int(1))); if(c_type(f) != C_SYM && !isfinite(F[i])) return fail("Syntax ERROR", "A number, or empty to find it", 2 * i); } else if(c_type(f) == C_SYM) F[i] = NAN; else return fail("Syntax ERROR", "A number, or empty to find it", 2 * i); } }
        if(d) { D[i] = fval(d); if(!isfinite(D[i])) { if(c_type(d) == C_SYM) D[i] = NAN; else return fail("Syntax ERROR", "A number, or empty to find it", 2 * i + 1); } }
        if(isnan(F[i])) is[us++] = i;
        if(isnan(D[i])) id[ud++] = i;
    }
    tot = us + ud;
    if(tot == 1 && us == 1 && !isnan(D[is[0]])) {     /* one size to find: the others balance across it */
        double k = M_PI / 180, c = cos(D[is[0]] * k), s = sin(D[is[0]] * k), al = 0, ac = 0, bg = 0;
        char t[200], b1[40], b2[40];
        head("In equilibrium: resolve along that force");
        int m = 0;
        for(int i = 0; i < 4; i++) if(i != is[0] && !(F[i] == 0 && D[i] == 0)) {
            double q = (D[i] - D[is[0]]) * k;
            al += F[i] * cos(q); ac += F[i] * sin(q); bg += fabs(F[i]);
            num(F[i], 5, b1, sizeof b1); num(fabs(fmod(D[i] - D[is[0]] + 540, 360) - 180), 5, b2, sizeof b2);
            m += snprintf(t + m, sizeof t - m, "%s%s cos %s" DEG, m ? "+" : "", b1, b2);
        }
        (void)c; (void)s;
        if(fabs(ac) > 1e-3 * bg || !m) return fail("Math ERROR", "These can't be in equilibrium", 0);
        snprintf(t + m, sizeof t - m, "+F%d = 0", is[0] + 1);
        fl(t);
        fl("(each angle is from the direction of the force to find)");
        num(-al, 6, b1, sizeof b1);
        linef("F%d = %s N", is[0] + 1, b1);
        snprintf(t, sizeof t, "F%d=", is[0] + 1);
        ans_num(t, -al, "N");
        opposite(-al);
        if(wm == is[0]) {
            m_g = c_rat(49, 5);
            char nm[8];
            fm_sym_name(wl_, nm);
            fw(R0 "g = " R1 ", so " R0 " = " R1 "\xb9" R2 " = " R3, c_sym(wl_), dn(c_flt(-al)), dn(m_g), dn(c_flt(-al / 9.8)));
            snprintf(t, sizeof t, "%s=", nm);
            ans_num(t, -al / 9.8, "kg");
        }
        return true;
    }
    if(tot && tot != 2) return fail("Missing Value", "Leave two empty: the sizes or\ndirections to find", 0);
    double k = M_PI / 180;
    char wl[12] = "", un[14] = " N";
    if(W >= 0) { fm_sym_name(W, wl); snprintf(un, sizeof un, "%s", wl); }
    for(int i = 0; i < 4; i++) if(!isnan(F[i]) && !isnan(D[i])) { sx += F[i] * cos(D[i] * k); sy += F[i] * sin(D[i] * k); }
    head(tot ? "In equilibrium: resolve both ways" : "Resultant: resolve both ways");
    char t[200], b1[40], b2[24];
    for(int j = 0; j < 2; j++) {
        int m = snprintf(t, sizeof t, j ? "Up: " : "Right: ");
        for(int i = 0, q = 0; i < 4; i++) {
            if(F[i] == 0 && D[i] == 0) continue;
            if(isnan(F[i])) snprintf(b1, sizeof b1, "F%d", i + 1); else if(W >= 0 && F[i] == 1) snprintf(b1, sizeof b1, "%s", wl);
            else { num(F[i], 5, b1, sizeof b1); if(W >= 0) strcat(b1, wl); }
            if(isnan(D[i])) snprintf(b2, sizeof b2, THETA); else { num(D[i], 5, b2, sizeof b2); strcat(b2, DEG); }
            m += snprintf(t + m, sizeof t - m, "%s%s %s %s", q++ ? "+" : "", b1, j ? "sin" : "cos", b2);
        }
        if(tot) snprintf(t + m, sizeof t - m, " = 0");
        else { num(j ? sy : sx, 5, b1, sizeof b1); snprintf(t + m, sizeof t - m, " = %s", b1); }
        fl(t);
    }
    if(!tot) {
        double R = hypot(sx, sy), an = fmod(atan2(sy, sx) / k + 360, 360), ac = fmod(an, 90);
        num(R, 6, b1, sizeof b1);
        snprintf(t, sizeof t, "Resultant = " RT("across" SQ "+up" SQ) " = %s N", b1); fw(t);
        if(R < 1e-9) { answer_text("They are in equilibrium"); return true; }
        ans_num("Resultant=", R, "N");
        ans_num("Its direction=", an, DEG);
        ans_num("to the horizontal=", fmod(an, 180) < 90 ? ac : 90 - ac, DEG);
        fl("To keep it in equilibrium: the same size, the opposite way");
        ans_num("Balanced by the same force at ", fmod(an + 180, 360), DEG);
        return true;
    }
    double r1[2] = { NAN, NAN }, r2[2] = { NAN, NAN };
    int ns = 0;
    if(us == 1 && ud == 1 && is[0] == id[0]) { r1[0] = hypot(sx, sy); r2[0] = atan2(-sy, -sx) / k; ns = 1; }
    else if(us == 2) {
        double c1 = cos(D[is[0]] * k), s1 = sin(D[is[0]] * k), c2 = cos(D[is[1]] * k), s2 = sin(D[is[1]] * k), det = c1 * s2 - c2 * s1;
        if(fabs(det) < 1e-12) return fail("Math ERROR", "Those two are in one line", 0);
        r1[0] = (-sx * s2 + sy * c2) / det; r2[0] = (-c1 * sy + s1 * sx) / det; ns = 1;
    }
    else if(us == 1) {                      /* the size of one, the direction of another: across the first one */
        double cd = cos(D[is[0]] * k), sd = sin(D[is[0]] * k), q = -(-sx * sd + sy * cd) / F[id[0]];
        if(fabs(q) > 1) return fail("Math ERROR", "These can't be in equilibrium", 0);
        double ph = asin(q);
        for(int j = 0; j < 2; j++) {
            double p = j ? M_PI - ph : ph, P = -(sx * cd + sy * sd) - F[id[0]] * cos(p);
            if(P < -1e-9 || (j && fabs(cos(ph)) < 1e-12)) continue;
            r1[ns] = P; r2[ns] = p / k + D[is[0]]; ns++;
        }
        fl("At right angles to the force of unknown size:");
        num(q, 5, b1, sizeof b1);
        snprintf(t, sizeof t, "sin(angle between them) = %s", b1);
        fl(t);
    }
    else {
        double R = hypot(sx, sy), f1 = F[id[0]], f2 = F[id[1]], c = R ? (f1 * f1 + R * R - f2 * f2) / (2 * f1 * R) : NAN;
        if(!(fabs(c) <= 1)) return fail("Math ERROR", "These can't be in equilibrium", 0);
        double base = atan2(-sy, -sx);
        fl("The three make a closed triangle: cosine rule");
        for(int j = 0; j < 2; j++) { double p = base + (j ? -1 : 1) * acos(c); r1[j] = p / k; r2[j] = atan2(-sy - f1 * sin(p), -sx - f1 * cos(p)) / k; ns++; }
    }
    for(int j = 0; j < ns; j++) {
        if(ns > 1) { snprintf(t, sizeof t, "Solution %d:", j + 1); answer_text(t); }
        double *o[2] = { &r1[j], &r2[j] };
        int w[2] = { us ? is[0] : id[0], us == 2 ? is[1] : us == 1 ? id[0] : id[1] };
        for(int q = 0; q < 2; q++) {
            bool sz = us == 2 || (us == 1 && q == 0);
            double v = *o[q];
            if(!sz) { v = fmod(v, 360); if(v < -1e-9) v += 360; }
            snprintf(t, sizeof t, sz ? "F%d=" : "F%d's direction=", w[q] + 1);
            if(sz && W >= 0) {              /* sin 30, cos 45 and so on squared are tidy: W/2, not 0.5W */
                cx z = c_flt(v);
                double z2 = v * v * 144;
                if(fabs(z2 - round(z2)) < 1e-9 && round(z2) < 1e6) z = c_mul(c_int(v < 0 ? -1 : 1), rt(c_rat((int)round(z2), 144)));
                sv(t, sm_mul(z, c_sym(W)));
            }
            else ans_num(t, v, sz ? "N" : DEG);
            num(v, 6, b1, sizeof b1);
            linef("%s%s%s", t, b1, sz ? un : DEG);
            if(sz) opposite(v);
            else { double ac = fmod(v, 90); ans_num("to the horizontal=", fmod(v, 180) < 90 ? ac : 90 - ac, DEG); }
        }
    }
    return true;
}

/* A lamina with forces and a couple: 0 shape, 1-2 its lengths, 3-6 A-D, 7 forces along sides, 8-11 forces at A-D, 12 extra force at */
static bool t_mcpl(A, uint8_t const *ch)
{
    bool ok = true, have[4] = { 0 };
    cx P[4][2];
    char t[200], it[8][80];
    cx p1 = fe(a, 1, &ok), p2 = fe(a, 2, &ok), z = c_int(0);
    if(!ok) return false;
    if(ch[0]) {
        if(!p1 || !p2) return fail("Missing Value", "Fill in both lengths", p1 ? 2 : 1);
        cx x = c_div(ch[0] == 1 ? p2 : p1, c_int(ch[0] == 1 ? 2 : 1)), y = c_div(ch[0] == 1 ? p1 : p2, c_int(ch[0] == 1 ? 2 : 1));
        cx const q[2][4][2] = { { { z, c_neg(y) }, { x, z }, { z, y }, { c_neg(x), z } }, { { z, z }, { x, z }, { x, y }, { z, y } } };
        for(int i = 0; i < 4; i++) { P[i][0] = q[ch[0] - 1][i][0]; P[i][1] = q[ch[0] - 1][i][1]; have[i] = true; }
    }
    else for(int i = 0; i < 4; i++) { cx p[1][2]; if(pts_of(a, 3 + i, p, 1, &ok)) { P[i][0] = p[0][0]; P[i][1] = p[0][1]; have[i] = true; } }
    if(!ok) return false;
    cx sx = z, sy = z, mo = z, fo[12][2], at[12][2];
    int n = 0;
    head("Each force: its parts across and up");
    if(ch[0]) fl(ch[0] == 1 ? "O is the centre, AC up the page, BD across it" : "A is at (0, 0), AB across, AD up");
    int ns = a[7][0] ? split_top(a[7], it, 8) : 0;
    for(int i = 0; i < ns; i++) {
        int l = (int)strlen(it[i]);
        while(l > 2 && (it[i][l - 1] == ')' || it[i][l - 1] == ' ')) l--;
        int q = l >= 2 ? it[i][l - 1] - 'A' : -1, k = l - 2;
        if(k > 0 && it[i][k] == '*') k--;
        int p = k >= 0 ? it[i][k] - 'A' : -1;
        if(p < 0 || p > 3 || q < 0 || q > 3 || p == q || !have[p] || !have[q]) return fail("Syntax ERROR", "Forces along sides: 2AB,4BC\n(2 N from A to B)", 7);
        it[i][k] = 0;
        while(k && it[i][k - 1] == '*') it[i][--k] = 0;
        cx f = it[i][0] ? parse(it[i], 7, &ok) : c_int(1);
        if(!ok) return false;
        cx d[2] = { sm_less(P[q][0], P[p][0]), sm_less(P[q][1], P[p][1]) }, L = vmagn(d);
        for(int j = 0; j < 2; j++) { fo[n][j] = sm_div(c_mul(f, d[j]), L); at[n][j] = P[p][j]; }
        snprintf(t, sizeof t, R0 " N along %c%c (length " R3 "): (" R1 ", " R2 ")", 'A' + p, 'A' + q);
        fw(t, f, fo[n][0], fo[n][1], L);
        n++;
    }
    for(int i = 0; i < 4 && n < 12; i++) {
        cx f[2];
        if(!vec2(a, 8 + i, f, &ok)) { if(!ok) return false; continue; }
        if(!have[i]) return fail("Missing Value", "Fill in where that point is", 3 + i);
        for(int j = 0; j < 2; j++) { fo[n][j] = f[j]; at[n][j] = P[i][j]; }
        snprintf(t, sizeof t, "At %c (" R0 ", " R1 "): " V0, 'A' + i);
        vrow(NULL, t, VS(f), P[i][0], P[i][1]);
        n++;
    }
    if(!n) return fail("Missing Value", "Fill in the forces", 7);
    for(int i = 0; i < n; i++) { sx = c_add(sx, fo[i][0]); sy = c_add(sy, fo[i][1]); mo = c_add(mo, mul_sub(at[i][0], fo[i][1], c_mul(at[i][1], fo[i][0]))); }
    sx = sm(sx); sy = sm(sy);
    part_head("Resolve: total across and up");
    fw("Across: " R0 ", up: " R1, sx, sy);
    int l = only_letter(c_is(sx, 0) ? sy : sx);
    int e = ch[12];                         /* 0 none: they are a couple; 1-4: at A-D */
    if(!e) {
        if(l >= 0) {
            cx r = root1(c_is(sx, 0) ? sy : sx, l);
            if(!r) return fail("Math ERROR", "They can't be a couple", 8);
            fw("A couple: the total force is 0, so " R0 " = " R1, c_sym(l), r);
            char nm[8], b[16];
            fm_sym_name(l, nm);
            snprintf(b, sizeof b, "%s=", nm);
            sv(plab(b), r);
            sx = sm_at(sx, l, r); sy = sm_at(sy, l, r); mo = cas_subst(mo, l, r);
        }
        if(!c_is(sx, 0) || !c_is(sy, 0)) {
            cx v[2] = { sx, sy };
            fl("Not 0: they are not a couple");
            av_vec("Total force=", v, "N"); av("Its size=", vmagn(v), "N");
        }
    }
    else {
        cx v[2] = { sm_neg(sx), sm_neg(sy) }, F = vmagn(v);
        vrow(NULL, "In equilibrium the extra force is " V0, VS(v));
        av("F=", F, "N");
        char const *dr = NULL;
        if(c_is(v[0], 0)) dr = sval(v[1]) > 0 ? "up the page" : "down the page";
        else if(c_is(v[1], 0)) dr = sval(v[0]) > 0 ? "to the right" : "to the left";
        if(dr) {
            snprintf(t, sizeof t, "Direction: %s", dr);
            if(ch[0] == 1) snprintf(t + strlen(t), sizeof t - strlen(t), ", %s", c_is(v[0], 0) ? (sval(v[1]) > 0 ? "A to C" : "C to A") : sval(v[0]) > 0 ? "D to B" : "B to D");
            fl(t);
            answer_p(t);
        }
        else if(isnumv(v[0]) && isnumv(v[1])) { double d = dg(atan2(fval(v[1]), fval(v[0]))); fwd("tan = " R0 "\xb9" R1 ": " R2 DEG " from the right, anticlockwise", v[1], v[0], c_flt(d < 0 ? d + 360 : d)); ans_num("Direction from the right=", d < 0 ? d + 360 : d, DEG); }
        /* its moment about the origin goes with the others' */
        int q = e - 1;
        if(!have[q]) return fail("Missing Value", "Fill in where that point is", 3 + q);
        mo = c_add(mo, mul_sub(P[q][0], v[1], c_mul(P[q][1], v[0])));
    }
    next_part();
    int q = e ? e - 1 : -1;
    if(q >= 0) snprintf(t, sizeof t, "Moments about %c", 'A' + q); else snprintf(t, sizeof t, "Moments about %s", ch[0] == 1 ? "the centre" : "(0, 0)");
    head(t);
    for(int i = 0; i < n; i++) {
        cx x = at[i][0], y = at[i][1];
        if(q >= 0) { x = c_sub(x, P[q][0]); y = c_sub(y, P[q][1]); }
        cx m = sm_less(c_mul(x, fo[i][1]), c_mul(y, fo[i][0]));
        if(c_is(m, 0)) continue;
        fw("(" R0 ")" TMS "(" R1 ")-(" R2 ")" TMS "(" R3 ") = " R4, sm(x), fo[i][1], sm(y), fo[i][0], m);
    }
    mo = xp((mo));
    fw("Total = " R0 " (+ is anticlockwise)", mo);
    bool cw = sval(mo) < 0;
    cx G = cw ? sm_neg(mo) : mo;
    if(e) {
        snprintf(t, sizeof t, "The couple balances it: G = " R0 ", %s", cw ? "anticlockwise" : "clockwise");
        fwd(t, G);
        av("G=", G, cw ? "N m, anticlockwise" : "N m, clockwise");
    }
    else av("Couple=", G, cw ? "N m, clockwise" : "N m, anticlockwise");
    return !cas_error;
}

/* A rod AB or a right-angled prism on the floor at A, its top B against a wall: 0 angle, 1 AB, 2 third corner, 3 weight, 4 G from A, 5 mu floor,
   6 mu wall, 7 load, 8 load from A, 9 push, 10 push at, 11 its direction, 12 about to */
#define SS_ (S_F0 + 5)
#define CC_ (S_F0 + 6)
static bool t_mrod(A, uint8_t const *ch)
{
    static char const *const nm[] = { "R", "S", "F", MU, "P", "sin " THETA, "cos " THETA };
    bool ok = true, up = ch[12] == 2;
    cx L = fe(a, 1, &ok), k = fe(a, 2, &ok), Wt = fe(a, 3, &ok), gA = fe(a, 4, &ok), m1 = fe(a, 5, &ok), m2 = fe(a, 6, &ok), ld = fe(a, 7, &ok), lx = fe(a, 8, &ok), P = fe(a, 9, &ok);
    ang_t g;
    bool hg = ang_of(a, 0, THETA, &g, &ok);
    if(!ok) return false;
    if(hg && !strchr(a[0], '=') && c_type(g.th) == C_SYM && (m1 || P)) hg = false;       /* its letter: the angle is to find */
    if(!L) return fail("Missing Value", "Fill in the length from the\nfloor to the wall", 1);
    if(ld && !lx) return fail("Missing Value", "Fill in where the load is", 8);
    /* with a push either can happen, and friction's way decides the answer (9MA0/32 Oct21 Q3b: 9/10, not -1/10) */
    if(P && !ch[12] && (m1 || m2)) return fail("Missing Value", "About to: move up the wall for\nthe greatest push, slip down\nfor the least", 12);
    if(!Wt) Wt = c_sym(22);
    if(!m2) m2 = c_int(0);
    slots(nm, 7);
    cx s = c_sym(SS_), c = c_sym(CC_), z = c_int(0), R = c_sym(S_F0), Q = c_sym(S_F0 + 1), Fr = c_sym(S_F0 + 2);
    /* along AB from A, then at right angles to it (away from the wall): x to the wall, y up */
    cx Gu = gA ? gA : c_div(L, c_int(k ? 3 : 2)), Gv = k && !gA ? c_div(k, c_int(3)) : z;
#define PX(u, v) mul_sub(u, c, c_mul(v, s))
#define PY(u, v) mul_add(u, s, c_mul(v, c))
    cx GX = xp((PX(Gu, Gv))), bx = c_mul(L, c), by = c_mul(L, s);
    bool psym = P && !isnumv(P) && c_type(P) == C_SYM;
    cx px = z, py = z, ax = z, ay = z;
    if(P) {
        cx pv = psym ? c_sym(S_F0 + 4) : P;
        int w = ch[10], d = ch[11];
        if(w == 0 && !k) w = 1;
        if(w == 2 && !lx) return fail("Missing Value", "Load from A: where it pushes", 8);
        ax = w == 0 ? PX(z, k) : w == 1 ? bx : c_mul(lx, c); ay = w == 0 ? PY(z, k) : w == 1 ? by : c_mul(lx, s);
        px = d == 0 ? pv : d == 1 ? c_neg(pv) : d == 4 ? c_neg(c_mul(pv, s)) : z;
        py = d == 2 ? pv : d == 3 ? c_neg(pv) : d == 4 ? c_mul(pv, c) : z;
    }
    bool mfind = !m1;                       /* the friction needed, then mu = F/R */
    cx F = mfind ? Fr : c_mul(m1, R), Fw = c_mul(m2, Q);
    if(up) { F = c_neg(F); Fw = c_neg(Fw); }
    cx ex = c_add(c_sub(F, Q), px), ey = c_add(c_sub(c_sub(c_add(R, Fw), Wt), ld ? ld : z), py);
    cx em = c_sub(c_add(mul_sub(by, Q, c_mul(GX, Wt)), c_mul(bx, Fw)), ld ? mul_mul(lx, c, ld) : z);
    em = c_add(em, mul_sub(ax, py, c_mul(ay, px)));
    char t[200];
    head("Resolve the forces");
    fl("At A: R up and friction F. At the wall: S straight out and friction");
    snprintf(t, sizeof t, "Across: S = %s%s", up ? "-F" : "F", c_is(px, 0) ? "" : ch[11] == 1 ? "-P" : ch[11] == 4 ? "-P sin " THETA : "+P");
    if(up && !c_is(px, 0)) snprintf(t, sizeof t, "Across: P = F+S (F acts away from the wall)");
    fl(t);
    if(up) fw(c_is(m2, 0) ? "Up: R = " R0 : "Up: R = " R0 "+(friction at the wall, down)", ld ? sm_add(Wt, ld) : Wt);
    else fw(c_is(m2, 0) ? "Up: R = " R0 : "Up: R+(friction at the wall, up) = " R0, ld ? sm_add(Wt, ld) : Wt);
    if(!mfind || !c_is(m2, 0)) fw(c_is(m2, 0) ? "About to move: F = " R0 "R" : mfind ? "About to move: friction at the wall = " R1 "S" : "About to move: F = " R0 "R, friction at the wall = " R1 "S", mfind ? z : m1, m2);
    next_part();
    if(k || gA) { head("Centre of mass"); fw(k && !gA ? "G is a third of the way along each side: " R0 " and " R1 : "G is " R0 " along from A", Gu, Gv); fw("Its distance across from A = " R0, GX); next_part(); }
    head("Moments about A");
    fl("Each force" TMS "its distance from A:");
    fw(R0 " = 0", cas_expand(em));
    /* R, S (and F) from the first two, or with moments too */
    int un[4], nu = 0;
    cx E[3] = { ex, ey, em }, o[4];
    un[nu++] = S_F0; un[nu++] = S_F0 + 1;
    if(psym) un[nu++] = S_F0 + 4;
    else if(mfind) un[nu++] = S_F0 + 2;
    cx rs = 0, rc = 0;
    if(psym && mfind) return fail("Missing Value", "Fill in " MU " at the floor\n(0: smooth)", 5);
    if(nu == 3) {
        if(!lsolve(E, 3, un, 3, o)) return fail("Math ERROR", "It can't be in equilibrium", 0);
        next_part();
        if(psym) {
            head("Solve for the push");
            fw("From the first two: S = " R0, ({ cx q[2]; int u2[2] = { S_F0, S_F0 + 1 }; cx e2[2] = { ex, ey }; lsolve(e2, 2, u2, 2, q) ? q[1] : z; }));
            cx pv = whole_frac(o[2]), d = z;
            double ds = 1;
            if(hg && g.num) {                   /* a push below 0: not that way */
                double v = sval(sm_at(cas_subst(o[2], SS_, g.s), CC_, g.c));
                if(isfinite(v) && v < 0) return fail("Math ERROR", up ? "The push comes out below 0: check\nPush is and About to" : "The push comes out below 0: it\nstays up without one. About to:\nmove up the wall?", 12);
            }
            if(hg && g.num) { pv = sm_at(cas_subst(o[2], SS_, g.s), CC_, g.c); fw(R0 " = " R1, P, dn(pv)); av("Push=", pv, "N"); return true; }
            fw(R0 " = " R1, P, pv);
            fa(plab(""), R0 "=" R1, P, pv);
            /* when it can happen: the bottom positive, and G on the wall's side of A */
            cx tg = cas_together(o[2]);
            for(int i = 0; i < c_n(tg) && c_type(tg) == C_MUL; i++) { cx q = c_arg(tg, i); int64_t w; if(c_type(q) == C_POW && c_integer(c_arg(q, 1), &w) && w < 0) d = c_arg(q, 0); }
            if(c_type(pv) == C_MUL && c_n(pv) == 2 && c_type(c_arg(pv, 1)) == C_POW) d = c_arg(c_arg(pv, 1), 0);
            (void)ds;
            if(!c_is(d, 0) && !c_free_of(d, SS_) && !c_free_of(d, CC_)) {
                part_head("Where " THETA " can be");
                rs = sm(cas_diff(d, SS_)); rc = sm(cas_diff(d, CC_));
                cx lo = sm_neg(c_div(rc, rs)), hi = c_is(Gv, 0) ? 0 : sm_div(Gu, Gv);
                double a0 = dg(atan(fval(lo))), a1 = hi ? dg(atan(fval(hi))) : 90;
                fw("The push is more than 0, so " R0 " > 0", d);
                fw("tan " THETA " > " R0 ", " THETA " > " R1 DEG, lo, dn(c_flt(a0)));
                if(hi) { fl("Resting against the wall without the push, G must be on the wall's side of A:"); fw(R0 " > 0, tan " THETA " < " R1 ", " THETA " < " R2 DEG, GX, hi, dn(c_flt(a1))); }
                if(isfinite(a0) && isfinite(a1)) {
                    char b1[24], b2[24];
                    fmt_acc(a0, b1, sizeof b1); fmt_acc(a1, b2, sizeof b2);
                    snprintf(t, sizeof t, "%s" DEG " < " THETA " < %s" DEG, b1, b2);
                    fl(t);
                    answer_p(t);
                }
            }
            return !cas_error;
        }
        if(!hg) return fail("Missing Value", MU " at the floor, or the angle:\nfill in one", 5);
        head("The forces, and " MU " at the floor");
        cx mu = sm_div(o[2], o[0]);
        for(int i = 0; i < 3; i++) o[i] = sm_at(cas_subst(o[i], SS_, g.s), CC_, g.c);
        mu = sm_at(cas_subst(mu, SS_, g.s), CC_, g.c);
        fwd("R = " R0 ", S = " R1 ", F = " R2, o[0], o[1], o[2]);
        av("R=", o[0], "N"); av("S=", o[1], "N"); av("F=", o[2], "N");
        fwd(MU " " GE " F\xb9R = " R0, mu);
        av("Least " MU "=", mu, "");
        if(lx && c_type(lx) == C_SYM && isnumv(L) && !c_free_of(mu, c_kind(lx))) {      /* the load anywhere on it: the worst place */
            cx k1 = sm(cas_diff(mu, c_kind(lx)));
            if(isnumv(k1) && !cas_error) {
                bool in = fval(k1) > 0;
                part_head("The load anywhere on it");
                fw(in ? "F increases as " R0 " increases: everything else in it is constant" : "F decreases as " R0 " increases: everything else in it is constant", lx);
                cx at = in ? L : c_int(0), F_ = sm_at(o[2], c_kind(lx), at), m_ = sm_at(mu, c_kind(lx), at);
                fw("The worst is " R0 " = " R1 ": F = " R2, lx, at, dn(F_));
                fwd("F " LE " " MU "R: " R0 " " LE " " R1 MU, F_, o[0]);
                fwd(MU " " GE " " R0, m_);
                av("Greatest F=", F_, "N");
                fa(plab("Never slips: "), MU " " GE " " R0, dn(m_));
            }
            cas_error = 0;
        }
        if(isnumv(o[0]) && isnumv(o[2])) av("Contact force at A=", c_sqrt(sm_add(c_mul(o[0], o[0]), c_mul(o[2], o[2]))), "N");
        return !cas_error;
    }
    if(!lsolve(E, 2, un, 2, o)) return fail("Math ERROR", "It can't be in equilibrium", 0);
    cx q = xp((cas_subst(cas_subst(em, S_F0, o[0]), S_F0 + 1, o[1])));
    next_part();
    if(!hg) {
        head("Solve for " THETA);
        rs = sm(cas_diff(q, SS_)); rc = sm(cas_diff(q, CC_));
        if(cas_error || c_is(rs, 0) || !c_free_of(rs, CC_) || !c_free_of(rc, SS_)) return fail("Math ERROR", "The angle can't be found", 0);
        fwd("R = " R0 ", S = " R1, o[0], o[1]);
        fw(R0 " = 0", q);
        cx tt = sm_neg(c_div(rc, rs));
        fw("tan " THETA " = " R0, tt);
        av("R=", o[0], "N"); av("S=", o[1], "N");
        if(isnumv(tt)) { if(fval(tt) <= 0) return fail("Math ERROR", "It can't be in equilibrium", 5); fwd(THETA " = " R0 DEG, c_flt(dg(atan(fval(tt))))); sv(plab("tan " THETA "="), tt); ans_num(THETA "=", dg(atan(fval(tt))), DEG); }
        else sv(plab("tan " THETA "="), tt);
        return !cas_error;
    }
    q = sm_at(cas_subst(q, SS_, g.s), CC_, g.c);
    head("Solve for the letter");
    for(int i = 0; i < 2; i++) o[i] = sm_at(cas_subst(o[i], SS_, g.s), CC_, g.c);
    int l = only_letter(q);
    if(l < 0) return fail("Too Many Values", "Leave what to find empty, or\ntype a letter for it", 5);
    cx r = root1(q, l);
    if(!r) return fail("Math ERROR", "It can't be in equilibrium", 0);
    char nm1[8], b[16];
    fm_sym_name(l, nm1);
    snprintf(b, sizeof b, "%s=", nm1);
    fw(R0 " = " R1, c_sym(l), dn(r));
    av(b, r, "");
    av("R=", cas_subst(o[0], l, r), "N"); av("S=", cas_subst(o[1], l, r), "N");
    return !cas_error;
}

/* A projectile on a slope: 0 U, 1 angle, 2 it is from, 3 the slope, 4 up or down it, 5 g, 6 range */
static bool t_mipl(A, uint8_t const *ch)
{
    bool ok = true, dn_ = ch[4] == 1;
    cx U = fe(a, 0, &ok), R = fe(a, 6, &ok);
    ang_t th, al;
    bool ht = ang_of(a, 1, THETA, &th, &ok), hal = ang_of(a, 3, AL, &al, &ok);
    g_of(a[5], 5, &ok);
    if(!ok) return false;
    char t[200], n1[60], n2[24];
    cx one = c_int(1), two = c_int(2), g = G_();
    if(!hal && R && U && !ht) {              /* the greatest range is given: the slope from it */
        head("The slope, from the greatest range");
        cx q = sm_less(mul_div(U, U, c_mul(g, R)), one);
        if(dn_) q = sm_neg(q);
        fw(dn_ ? "Greatest range = U" SQ "\xb9(g(1-sin " AL ")) = " R0 : "Greatest range = U" SQ "\xb9(g(1+sin " AL ")) = " R0, R);
        fwd("sin " AL " = " R0, gf(q));
        double d = fval(gf(q));
        if(!(fabs(d) < 1)) return fail("Math ERROR", "No slope gives that range", 6);
        double ad = dg(asin(d));
        ans_num(AL "=", ad, DEG);
        fl(dn_ ? "Greatest when " THETA " = 45" DEG "+" AL "\xb9" "2" : "Greatest when " THETA " = 45" DEG "-" AL "\xb9" "2");
        ans_num(THETA "=", dn_ ? 45 + ad / 2 : 45 - ad / 2, DEG);
        return true;
    }
    if(!hal) return fail("Missing Value", "Fill in the slope's angle", 3);
    snprintf(n2, sizeof n2, "%s", al.txt);
    if(R && U && !ht) {                     /* the angle for a range: R = U^2(sin(2T+A)-sin A)/(g cos^2 A) */
        head("The angle for that range");
        cx k = c_add(mul_div(c_mul(g, R), c_mul(al.c, al.c), c_mul(U, U)), dn_ ? c_neg(al.s) : al.s);
        double q = fval(gf(k)), ad = fval(al.th);
        if(!isfinite(q)) return fail("Missing Value", "Numbers are needed to find " THETA, 0);
        fl(dn_ ? "Range = U" SQ "(sin(2" THETA "-" AL ")+sin " AL ")\xb9(g cos" SQ AL ")" : "Range = U" SQ "(sin(2" THETA "+" AL ")-sin " AL ")\xb9(g cos" SQ AL ")");
        fwd(dn_ ? "sin(2" THETA "-" AL ") = " R0 : "sin(2" THETA "+" AL ") = " R0, gf(k));
        if(fabs(q) > 1) return fail("Math ERROR", "It can't reach that far", 6);
        double w = dg(asin(q)), sg = dn_ ? 1 : -1;
        ans_num(THETA " (from the slope)=", (w + sg * ad) / 2, DEG);
        ans_num("or " THETA "=", (180 - w + sg * ad) / 2, DEG);
        return true;
    }
    if(!ht) {                               /* neither angle nor range: the greatest range */
        if(!U) U = c_sym(20);
        head("Greatest range as the angle changes");
        fl(THETA ": the angle from the slope");
        fl(dn_ ? "Range = 2U" SQ "sin " THETA " cos(" THETA "-" AL ")\xb9(g cos" SQ AL ")" : "Range = 2U" SQ "sin " THETA " cos(" THETA "+" AL ")\xb9(g cos" SQ AL ")");
        fl(dn_ ? "2 sin " THETA " cos(" THETA "-" AL ") = sin(2" THETA "-" AL ")+sin " AL : "2 sin " THETA " cos(" THETA "+" AL ") = sin(2" THETA "+" AL ")-sin " AL);
        fl(dn_ ? "Greatest when 2" THETA "-" AL " = 90" DEG : "Greatest when 2" THETA "+" AL " = 90" DEG);
        cx mx = sm_div(c_mul(U, U), c_mul(g, dn_ ? c_sub(one, al.s) : c_add(one, al.s)));
        fw(dn_ ? "Greatest = U" SQ "\xb9(g(1-sin " AL ")) = " R0 : "Greatest = U" SQ "\xb9(g(1+sin " AL ")) = " R0, isnumv(gf(mx)) ? dn(gf(mx)) : mx);
        double ad = fval(al.th);
        if(isfinite(ad)) ans_num(THETA " (from the slope)=", dn_ ? 45 + ad / 2 : 45 - ad / 2, DEG);
        else { snprintf(t, sizeof t, dn_ ? "45" DEG "+%s\xb9" "2" : "45" DEG "-%s\xb9" "2", n2); fa(THETA " (from the slope)=", t); }
        av("Greatest range=", isnumv(gf(mx)) ? gf(mx) : mx, "m");
        return !cas_error;
    }
    cx s = th.s, c = th.c;
    snprintf(n1, sizeof n1, "%s", th.txt);
    if(ch[2] == 1) {                        /* from the horizontal: take the slope off (add it, down) */
        cx s1 = c_mul(th.s, al.c), s2 = c_mul(th.c, al.s), c1 = c_mul(th.c, al.c), c2 = c_mul(th.s, al.s);
        s = sm(dn_ ? c_add(s1, s2) : c_sub(s1, s2)); c = sm(dn_ ? c_sub(c1, c2) : c_add(c1, c2));
        snprintf(n1, sizeof n1, "(%s%c%s)", th.txt, dn_ ? '+' : '-', al.txt);
    }
    if(!U) {
        if(!R) U = c_sym(20);
        else {
            head("The speed, from the range");
            cx sp = dn_ ? mul_sub(c, al.c, c_mul(c_neg(s), al.s)) : mul_sub(c, al.c, c_mul(s, al.s));
            U = rt((sm_div(c_mul(R, c_mul(g, c_mul(al.c, al.c))), c_mul(two, c_mul(s, sp)))));
            fl("Range = 2U" SQ " sin " THETA " cos(" THETA "+" AL ")\xb9(g cos" SQ AL ")");
            fwd("U = " R0, gf(U));
            av("U=", U, "m/s");
            next_part();
        }
    }
    head("Along the slope and at right angles to it");
    linef(dn_ ? "Acceleration: g sin %s along, -g cos %s away from it" : "Acceleration: -g sin %s along, -g cos %s away from it", n2, n2);
    snprintf(t, sizeof t, "Start speed: " R0 " cos %s along, " R0 " sin %s away from it", n1, n1); fw(t, U);
    if(isnumv(s)) fwd("= " R0 " along, " R1 " away from it", c_mul(U, c), c_mul(U, s));
    part_head("Time to hit the slope");
    fw("Away from the slope: s = ut+" HALF "at" SQ " = 0");
    snprintf(t, sizeof t, "0 = " R0 " sin %s" TMS "t-" HALF "g cos %s" TMS "t" SQ, n1, n2);
    fw(t, U);
    cx T = sm_div(c_mul(two, c_mul(U, s)), c_mul(g, al.c));
    fw("t = " R0, isnumv(gf(T)) ? dn(gf(T)) : T);
    av("t=", T, "s");
    part_head("Velocity just before it hits");
    cx ga = dn_ ? c_mul(g, al.s) : c_neg(c_mul(g, al.s)), x = sm_add(c_mul(U, c), c_mul(ga, T)), y = sm_neg(c_mul(U, s));
    snprintf(t, sizeof t, dn_ ? "Along: v = u+at = " R0 " cos %s+g sin %s" TMS "t = " R1 : "Along: v = u+at = " R0 " cos %s-g sin %s" TMS "t = " R1, n1, n2);
    fw(t, U, dn(gf(x)));
    snprintf(t, sizeof t, "Away from it: v = " R0 " sin %s-g cos %s" TMS "t = " R1, n1, n2);
    fw(t, U, dn(gf(y)));
    av("Along the slope=", gf(x), "m/s");
    av("At right angles=", gf(y), "m/s");
    if(isnumv(gf(x)) && isnumv(gf(y))) av("Speed=", c_flt(hypot(fval(gf(x)), fval(gf(y)))), "m/s");
    part_head("Distance along the slope");
    cx OA = sm_add(mul_mul(U, c, T), mul_mul(c_rat(1, 2), ga, c_mul(T, T)));
    snprintf(t, sizeof t, dn_ ? "s = ut+" HALF "at" SQ " = " R0 " cos %s" TMS "t+" HALF "g sin %s" TMS "t" SQ : "s = ut+" HALF "at" SQ " = " R0 " cos %s" TMS "t-" HALF "g sin %s" TMS "t" SQ, n1, n2);
    fw(t, U);
    if(isnumv(gf(OA))) { fwd("= " R0, gf(OA)); av("Distance=", gf(OA), "m"); }
    else {
        cx k = sm_div(c_mul(two, c_mul(U, U)), g);
        char const *pm = dn_ ? "-" : "+", *mp = dn_ ? "+" : "-";
        snprintf(t, sizeof t, "= " FRA(R0 "sin %s(cos %s cos %s%ssin %s sin %s)", "cos" SQ "%s"), n1, n1, n2, mp, n1, n2, n2);
        fw(t, k);
        fl(dn_ ? "cos A cos B+sin A sin B = cos(A-B)" : "cos A cos B-sin A sin B = cos(A+B)");
        snprintf(t, sizeof t, "= " FRA(R0 "sin %s cos(%s%s%s)", "cos" SQ "%s"), n1, n1, pm, n2, n2);
        fw(t, k);
        fa(plab("Distance="), t + 2, k);
        part_head("Greatest distance as the angle changes");
        linef("2 sin %s cos(%s%s%s) = sin(2%s%s%s)%ssin %s", n1, n1, pm, n2, n1, pm, n2, mp, n2);
        fl("Greatest when that sine is 1");
        cx mx = sm_div(c_mul(U, U), c_mul(g, dn_ ? c_sub(one, al.s) : c_add(one, al.s)));
        fw("Greatest = " R0, mx);
        sv(plab("Greatest="), mx);
        return !cas_error;
    }
    if(isnumv(gf(x)) && isnumv(gf(y)) && !cas_error) {
        part_head("Greatest angle after it bounces");
        double p = dg(atan2(-fval(gf(y)), fval(gf(x)))), ad = fval(al.th);
        fl("Greatest when nothing is lost: e=1, so the speed away from the slope is the same");
        snprintf(t, sizeof t, "To the slope: tan = " R0 "\xb9" R1 ", " R2 DEG);
        fwd(t, c_neg(gf(y)), gf(x), c_flt(p));
        double q = dn_ ? p - ad : p + ad;
        snprintf(t, sizeof t, "To the horizontal: " R0 DEG "%s" R1 DEG " = " R2 DEG, dn_ ? "-" : "+");
        fwd(t, c_flt(p), al.th, c_flt(q));
        ans_num("After, to the horizontal: up to ", q, DEG);
    }
    return !cas_error;
}

/* let go from rest when stretched by x: its energy, its speed at a length d, speeding up or slowing down there,
   where it is fastest, when it goes slack. G: g, or its part along a slope (0: a smooth table) */
static bool spr_let_go(cx lm, cx l, cx m, cx x, cx d, cx G, char const *mg, bool fr)
{
    char t[100];
    if(!lm || !l || !m) return fail("Missing Value", "Fill in " LAM ", l and m", 0);
    if(!x) return fail("Missing Value", "Fill in the extension at the\nstart", 3);
    bool flat = c_is(sm(G), 0);
    cx W_ = sm(c_mul(m, G)), kl = c_div(lm, c_mul(c_int(2), l)), E0 = sm(c_mul(kl, c_mul(x, x))), L0 = sm(c_add(l, x));
    head("Elastic energy at the start");
    fw("E = " LAM "x" SQ "\xb9(2l) = " FRA(R0 TMS R1, "2" TMS R2) " = " R3, dn(lm), sq(x), dn(l), dn(E0));
    av("Elastic energy=", E0, "J");
    if(d) {
        next_part();
        cx x1 = sm(c_sub(d, l)), up = sm(c_sub(L0, d));
        bool taut = sval(gf(x1)) > 1e-12;
        cx E1 = taut ? sm(c_mul(kl, c_mul(x1, x1))) : c_int(0), pe = sm(c_mul(W_, up));
        if(!flat) {
            head(fr ? "Work done against friction" : "Potential energy gained");
            fw(fr ? "It has moved " R0 "-" R1 " = " R2 : "It has gone up " R0 "-" R1 " = " R2, dn(L0), dn(d), dn(up));
            snprintf(t, sizeof t, "%s" TMS R0 " = " R1, mg);
            fw(t, dn(up), gd(pe));
            av(fr ? "Work against friction=" : "PE gained=", pe, "J");
            next_part();
        }
        head("Speed there: energy");
        if(taut) fw("Extension there = " R0 ": elastic energy = " R1, dn(x1), dn(E1)); else fl("The string is not stretched there: elastic energy = 0");
        fl(flat ? "KE gained = elastic energy lost" : fr ? "KE gained = elastic energy lost - work against friction" : "KE gained = elastic energy lost - PE gained");
        cx K = sm(c_sub(c_sub(E0, E1), pe)), v2 = sm(c_div(c_mul(c_int(2), K), m));
        fw(flat ? HALF TMS R0 "v" SQ " = " R1 "-" R2 : HALF TMS R0 "v" SQ " = " R1 "-" R2 "-" R3, dn(m), dn(E0), dn(E1), gd(pe));
        bool gets = !(sval(gf(v2)) < 0);
        if(gets) { fw("v" SQ " = " R0 ", v = " R1, gd(v2), gd(rt(v2))); av("v=", rt(v2), "m/s"); }
        else { fl("Less than 0: it stops before it gets there"); answer_text(plab("It does not get there")); }
        next_part();
        if(gets) {
            head("Speeding up or slowing down there?");
            cx T1 = taut ? sm(c_div(c_mul(lm, x1), l)) : c_int(0);
            fw("T = " LAM "x\xb9l = " R0, gd(T1));
            double df = sval(gf(sm(c_sub(T1, W_))));
            if(flat) fl(taut ? "T is the only force along the table, in the direction it moves: speeding up" : "No force along the table: its speed stays the same");
            else {
                snprintf(t, sizeof t, "%s = " R0, mg);
                fw(t, gd(W_));
                if(isfinite(df)) fl(fr && fabs(df) > 1e-12 ? df > 0 ? "T is bigger than the friction, so it is speeding up" : "T is less than the friction, so it is slowing down" : df > 1e-12 ? "T is bigger, so the total force is up, the way it moves: it is speeding up" : df < -1e-12 ? "T is smaller, so the total force is down, against its motion: it is slowing down" : "They balance: this is its greatest speed");
                if(isfinite(df)) answer_text(plab(df > 1e-12 ? "Its speed is increasing" : df < -1e-12 ? "Its speed is decreasing" : "It is at its greatest speed"));
            }
        }
    }
    next_part();
    cx xe = sm(c_div(c_mul(W_, l), lm)), vm;
    if(!flat && sval(gf(sm(c_sub(x, xe)))) < 0) { fl(fr ? "The pull of the string is less than the greatest friction: it does not move" : "The pull of the string is less than its weight at the start, so it moves down"); if(fr) answer_text(plab("It does not move")); return !cas_error; }
    vm = rt(sm(c_div(c_mul(c_int(2), c_sub(c_sub(E0, c_mul(kl, c_mul(xe, xe))), c_mul(W_, c_sub(x, xe)))), m)));
    if(!flat) {
        head("Greatest speed: where the forces balance");
        snprintf(t, sizeof t, LAM "x\xb9l = %s: x = " R0 ", length " R1, mg);
        fw(t, gd(xe), gd(sm(c_add(l, xe))));
        snprintf(t, sizeof t, HALF "mv" SQ " = " R0 "-" LAM "x" SQ "\xb9(2l)-%s(" R1 "-x): v = " R2, mg);
        fw(t, dn(E0), dn(x), gd(vm));
        av("Greatest speed=", vm, "m/s");
        next_part();
    }
    head("When the string goes slack");
    cx Ks = sm(c_sub(E0, c_mul(W_, x)));
    double ks = sval(gf(Ks));
    if(isfinite(ks) && ks < 1e-12) { fl("A string: it stops before the string is slack, then goes back"); return !cas_error; }
    cx vs = rt(sm(c_div(c_mul(c_int(2), Ks), m)));
    fw(flat ? HALF "mv" SQ " = " R0 ": v = " R2 : HALF "mv" SQ " = " R0 "-" R1 ": v = " R2, dn(E0), gd(sm(c_mul(W_, x))), gd(vs));
    av("Speed when slack=", vs, "m/s");
    if(!flat && isfinite(ks)) {
        cx h = sm(c_div(E0, W_)), s = sm(c_sub(L0, h));
        double o = sval(gf(s));
        snprintf(t, sizeof t, fr ? "It stops when friction has taken all the energy: %s" TMS "d = " R0 ", d = " R1 : "At its highest all the energy is PE: %s" TMS "h = " R0 ", h = " R1, mg);
        if(o > -1e-12) { fw(t, dn(E0), gd(h)); av(fr ? "Slides=" : "Rises by=", h, "m"); }
        else fl("It goes past the fixed end");
    }
    return !cas_error;
}

/* pulled along a table by P (at an angle above it) away from the fixed end, from a length s: where the forces balance,
   the greatest speed, the speed at a length d or that it stops before it, how far it goes */
static bool spr_pull(cx lm, cx l, cx m, cx s, cx d, cx P, ang_t const *al, cx mu, cx g)
{
    char t[160];
    if(!lm || !l || !m) return fail("Missing Value", "Fill in " LAM ", l and m", 0);
    if(!P) return fail("Missing Value", "Fill in the pull", 16);
    if(!s) s = l;
    cx mg = sm(c_mul(m, g)), R = sm(al ? c_sub(mg, c_mul(P, al->s)) : mg), F = mu ? sm(c_mul(mu, R)) : c_int(0), Pa = sm(al ? c_mul(P, al->c) : P), N = sm(c_sub(Pa, F));
    cx kl = c_div(lm, c_mul(c_int(2), l)), x0 = sm(c_sub(s, l)), E0 = sval(gf(x0)) > 1e-12 ? sm(c_mul(kl, c_mul(x0, x0))) : c_int(0);
    head("Forces along the table");
    if(al) { snprintf(t, sizeof t, "Along the table the pull is P cos %s = " R0, al->txt); fw(t, gd(Pa)); }
    if(mu) {
        snprintf(t, sizeof t, al ? "Up: R = mg-P sin %s = " R0 : "Up: R = mg = " R0, al ? al->txt : "");
        fw(t, gd(R));
        fw("Friction = " MU "R = " R0, gd(F));
        av("Friction=", F, "N");
        fw("Pull-friction = " R0, gd(N));
    }
    next_part();
    if(sval(gf(N)) <= 0) { fl("The pull is not more than the greatest friction"); answer_text(plab("It does not move")); return !cas_error; }
    head("Where the forces balance");
    cx xe = sm(c_div(c_mul(N, l), lm)), Le = sm(c_add(l, xe)), De = sm(c_sub(Le, s));
    fw("T = " LAM "x\xb9l = " R0 ": x = " R1, gd(N), gd(xe));
    av("Extension=", xe, "m");
    fw("Its length is " R0 "+" R1 ", so it has moved " R0 "+" R1 "-" R2 " = " R3, dn(l), gd(xe), dn(s), gd(De));
    av("Moved by then=", De, "m");
    next_part();
    head("Greatest speed: there, by energy");
    fl("KE = work done by (pull-friction) - elastic energy gained");
    cx v2 = sm(c_div(c_mul(c_int(2), c_sub(c_add(c_mul(N, De), E0), c_mul(kl, c_mul(xe, xe)))), m));
    fw(HALF TMS R0 "v" SQ " = " R1 TMS R2 "-(" LAM "x" SQ "\xb9(2l)-" R3 ")", dn(m), gd(N), gd(De), dn(E0));
    fw("v" SQ " = " R0 ", v = " R1, gd(v2), gd(rt(v2)));
    av("Greatest speed=", rt(v2), "m/s");
    if(d) {
        next_part();
        head("Does it get to that length?");
        cx x1 = sm(c_sub(d, l)), W_ = sm(c_mul(N, c_sub(d, s))), E1 = sval(gf(x1)) > 1e-12 ? sm(c_sub(c_mul(kl, c_mul(x1, x1)), E0)) : sm(c_neg(E0)), K = sm(c_sub(W_, E1));
        fw("Work done by then = " R0 TMS "(" R1 "-" R2 ") = " R3, gd(N), dn(d), dn(s), gd(W_));
        fw("Elastic energy gained = " R0, gd(E1));
        double k = sval(gf(K));
        if(k < 0) { fl("That is more than the work done, so it stops before it gets there"); answer_text(plab("It does not get there")); }
        else {
            cx w2 = sm(c_div(c_mul(c_int(2), K), m));
            fw("KE = " R0 ", so it gets there, with v = " R1, gd(K), gd(rt(w2)));
            answer_text(plab("It gets there")); av("v there=", rt(w2), "m/s");
        }
    }
    double n_ = sval(gf(N)), a_ = sval(gf(sm(kl))), c_ = sval(gf(sm(c_add(c_mul(N, c_sub(l, s)), E0))));
    if(isfinite(n_) && isfinite(a_) && isfinite(c_)) {      /* a x^2 = N(l+x-s)+E0 */
        double X_ = (n_ + sqrt(n_ * n_ + 4 * a_ * c_)) / (2 * a_), L_ = sval(gf(l)) + X_;
        next_part();
        head("How far it goes: at rest again");
        fl("Work done = elastic energy gained");
        fw(R0 TMS "(" R1 "+x-" R2 ") = " LAM "x" SQ "\xb9(2l)-" R3 ": x = " R4, gd(N), dn(l), dn(s), dn(E0), dn(c_flt(X_)));
        ans_num("Greatest length=", L_, "m");
    }
    return !cas_error;
}

/* Springs: 0 modulus, 1 natural length, 2 mass, 3 extension, 4 tension, 5 energy, 6 motion, 7 start speed, 8 resistance, 9 support's acceleration, 10 g */
static bool verify_de(cx x, cx c1, cx c0, cx rhs, char const *rt)      /* x'' + c1 x' + c0 x = rhs, x in T */
{
    int T = 19;
    cx d1 = sm(cas_diff(x, T)), d2 = sm(cas_diff(d1, T));
    if(!d2 || cas_error) return false;
    fwd(FRA("dx", "dt") " = " R0, d1);
    fwd(FRA("d" SQ "x", "dt" SQ) " = " R0, d2);
    cx r = cas_simplify_more(cas_expand(c_add(c_add(d2, c_mul(c1, d1)), c_mul(c0, x))));
    fwd("Left side = (" R0 ")+" R1 "(" R2 ")", d2, c0, x);
    if(!c_is(c1, 0)) fwd("+" R0 "(" R1 ")", c1, d1);
    bool same = r && !cas_error && (c_cmp(r, sm(rhs)) == 0 || c_is(xp((c_sub(r, rhs))), 0));
    if(!same) { cas_error = 0; cx z = xp((c_sub(r, rhs))); cas_error = 0; double sv = 0; for(int i = 0; i < 1; i++) sv = z ? sval(z) : 1; same = fabs(sv) < 1e-7; }
    if(same) { fw("= " R0, rhs); fl(rt); }
    return same;
}
static bool t_mspr(A, uint8_t const *ch)
{
    enum { LM, NL, MS, EX, TN, EN };
    static char const *const nm[] = { LAM, "l", "m", "x", "T", "E" };
    static char const *const un[] = { "N", "m", "kg", "m", "N", "J" };
    bool ok = true;
    cx q[6];
    int mo = ch[6];
    for(int i = 0; i < 6; i++) q[i] = fe(a, i, &ok);
    cx v0 = fe(a, 7, &ok), cr = fe(a, 8, &ok), ya = fe(a, 9, &ok);
    g_of(a[10], 10, &ok);
    cx K = fe(a, 11, &ok), pu = fe(a, 13, &ok);
    ang_t sl;
    bool hs = ang_of(a, 12, AL, &sl, &ok);
    if(!ok) return false;
    slots(nm, 6);
    cx x[6], g = G_();
    char st_[80];
    if(hs && mo == 4 && c_is(sl.s, 0) && fe(a, 18, &ok)) hs = false;    /* a slope of 0 is the table */
    if(hs) g = sm(c_mul(g, sl.s));          /* on a smooth slope: the weight's part along it */
    if(mo >= 4) {
        cx d = fe(a, 14, &ok), s0 = fe(a, 15, &ok), P = fe(a, 16, &ok), mu = fe(a, 18, &ok);
        ang_t pa;
        bool hp = ang_of(a, 17, THETA, &pa, &ok);
        if(!ok) return false;
        if(K && !q[LM] && q[NL]) q[LM] = sm(c_mul(K, q[NL]));
        if(!q[EX] && s0 && q[NL]) q[EX] = sm(c_sub(s0, q[NL]));
        if(mo == 5) return spr_pull(q[LM], q[NL], q[MS], s0 ? s0 : q[EX] && q[NL] ? sm(c_add(q[NL], q[EX])) : 0, d, P, hp ? &pa : NULL, mu, g);
        if(mu) {                            /* a rough table: friction instead of the weight */
            if(hs) return fail("Range ERROR", MU " here is for a level table", 18);
            head("Friction");
            fw("F = " MU "R = " MU "mg = " R0, gd(sm(c_mul(mu, c_mul(q[MS] ? q[MS] : c_sym(12), g)))));
            next_part();
            return spr_let_go(q[LM], q[NL], q[MS], q[EX], d, sm(c_mul(mu, g)), "F", true);
        }
        if(hs) snprintf(st_, sizeof st_, "mg sin %s", sl.txt);
        return spr_let_go(q[LM], q[NL], q[MS], q[EX], d, g, hs ? st_ : "mg", false);
    }
    if(K && (q[NL] || q[LM])) {             /* the stiffness k = modulus / length */
        head("Stiffness");
        if(!q[LM]) { q[LM] = sm_mul(K, q[NL]); fwd("k = " LAM "\xb9l: " LAM " = " R0 TMS R1 " = " R2, K, q[NL], q[LM]); av(LAM "=", q[LM], "N"); }
        else if(!q[NL]) { q[NL] = sm_div(q[LM], K); fwd("k = " LAM "\xb9l: l = " R0, q[NL]); av("Natural length=", q[NL], "m"); }
        next_part();
    }
    else if(!mo && !q[LM] && !q[NL] && (K || q[EX])) {     /* a spring known by its stiffness alone: T = kx */
        static char const *const n4[] = { "k", "T", "x", "E" }, *const l4[] = { "Stiffness k=", "Tension=", "Extension=", "Energy=" }, *const u4[] = { "N/m", "N", "m", "J" };
        cx y[4] = { K, q[TN], q[EX], q[EN] }, z[4];
        head("Hooke's law: T = kx");
        if(q[MS] && !y[1]) { y[1] = sm_mul(q[MS], g); fw("At rest: T = mg = " R0, gd(y[1])); }
        slots(n4, 4);
        for(int i = 0; i < 4; i++) z[i] = y[i] ? y[i] : c_sym(S_F0 + i);
        int got = 0;
        for(int pass = 0; pass < 2; pass++) for(int k = 0; k < 2; k++) {
            cx ek = k ? c_sub(z[3], c_mul(c_rat(1, 2), c_mul(z[0], c_mul(z[2], z[2])))) : c_sub(z[1], c_mul(z[0], z[2]));
            int s = -1, c = 0;
            for(int i = 0; i < 4; i++) if(!y[i] && !c_free_of(ek, S_F0 + i)) { s = i; c++; }
            if(c != 1) continue;
            cx r = root1(ek, S_F0 + s);
            if(!r) return fail("Math ERROR", "No answer: check the values", s);
            if(k) { part_head("Energy stored: " "E = " "\xe5\x52" "kx\xe5\xc2"); fw(R0 " = " HALF TMS R1 TMS R2, gd(z[3]), gd(z[0]), y[2] ? sq(z[2]) : c_mul(z[2], z[2])); }
            else fw(R0 " = " R1 TMS R2, gd(z[1]), gd(z[0]), dn(z[2]));
            snprintf(st_, sizeof st_, "%s = " R0, n4[s]);
            fw(st_, gd(r));
            av(l4[s], r, u4[s]);
            y[s] = z[s] = r; got++;
        }
        return got ? !cas_error : fail("Missing Value", "Not enough given to find it", 0);
    }
    if(mo == 3) {                           /* dropped from the fixed point (or let go at its natural length: height 0) */
        if(!q[LM] || !q[NL] || !q[MS]) return fail("Missing Value", "Fill in " LAM ", l and m", 0);
        cx X = c_sym(S_F0 + 3), u2 = v0 ? xp(c_mul(v0, v0)) : c_int(0), ku = sm_mul(c_rat(1, 2), c_mul(q[MS], u2));
        bool su = v0 && !c_is(v0, 0), nums = isnumv(q[MS]) && isnumv(q[NL]) && isnumv(gf(q[LM])) && isnumv(gf(ku));
        cx kl = c_div(q[LM], c_times(2, q[NL])), mg = c_mul(q[MS], g), r;
        if(q[EX]) {                         /* the speed at that extension */
            head("Speed there: energy");
            if(su) fw(HALF TMS R0 "v" SQ " = " HALF TMS R0 TMS R1 "+" R0 "g(" R2 "+x)-" FRA(R3 "x" SQ, "2" TMS R2), dn(q[MS]), sq(v0), dn(q[NL]), dn(q[LM]));
            else fw(HALF TMS R0 "v" SQ " = " R0 "g(" R2 "+x)-" FRA(R3 "x" SQ, "2" TMS R2), dn(q[MS]), c_int(0), dn(q[NL]), dn(q[LM]));
            cx v2 = xp(c_div(c_times(2, c_sub(c_add(ku, c_mul(mg, c_add(q[NL], q[EX]))), c_mul(kl, c_mul(q[EX], q[EX])))), q[MS]));
            fw("x = " R0 ": v" SQ " = " R1, q[EX], v2);
            fa(plab("v\xe5\xc2="), R0, v2);
            if(isnumv(gf(v2))) { if(fval(gf(v2)) < 0) return fail("Math ERROR", "It stops before it gets there", 3); av("v=", rt(v2), "m/s"); }
            next_part();
        }
        head("Greatest extension: energy");
        fl(su ? "At the lowest point it is at rest: KE and PE lost = elastic energy" : "At the lowest point it is at rest: PE lost = elastic energy");
        fw(su ? HALF TMS R0 TMS R3 "+" R0 TMS "g(" R1 "+x) = " FRA(R2 "x" SQ, "2" TMS R1) : R0 TMS "g(" R1 "+x) = " FRA(R2 "x" SQ, "2" TMS R1), dn(q[MS]), dn(q[NL]), dn(q[LM]), su ? sq(v0) : c_int(0));
        cx e = c_sub(c_add(ku, c_mul(mg, c_add(q[NL], X))), c_mul(kl, c_mul(X, X)));
        if(nums) e = gf(e);
        r = root1(e, S_F0 + 3);
        if(!r) return fail("Math ERROR", "No answer: check the values", 0);
        fwd("x = " R0, r);
        av("Greatest extension=", r, "m"); av("Greatest length=", c_add(q[NL], r), "m");
        part_head("Greatest speed: where the forces balance");
        cx eq = sm_div(c_mul(mg, q[NL]), q[LM]), v2 = sm_div(c_times(2, c_sub(c_add(ku, c_mul(mg, c_add(q[NL], eq))), c_mul(kl, c_mul(eq, eq)))), q[MS]);
        fwd("mg = " LAM "x\xb9l: x = " R0, gf(eq));
        fw(su ? HALF "mv" SQ " = " HALF "mu" SQ "+mg(l+x)-" LAM "x" SQ "\xb9(2l), v = " R0 : HALF "mv" SQ " = mg(l+x)-" LAM "x" SQ "\xb9(2l), v = " R0, gd(rt(v2)));
        av("Greatest speed=", rt(v2), "m/s");
        if(su) {                            /* it comes back through the top end as fast as it left */
            part_head("Greatest height above the top end");
            cx up = sm_div(u2, c_times(2, g)), past = sm_less(up, q[NL]);
            double o_ = sval(gf(past));
            fwd("Back at the top end its speed is " R0 " again", v0);
            if(isfinite(o_) && o_ <= 1e-12) { fw("v" SQ " = 2gs: s = " R0 ", and the string is slack", gd(up)); av("Greatest height above=", up, "m"); return !cas_error; }
            fw("v" SQ " = 2gs would give " R0 ", more than l, so the string gets tight again", gd(up));
            fw(HALF TMS R0 TMS R3 " = " R0 TMS "g(" R1 "+x)+" FRA(R2 "x" SQ, "2" TMS R1), dn(q[MS]), dn(q[NL]), dn(q[LM]), sq(v0));
            e = c_sub(c_sub(ku, c_mul(mg, c_add(q[NL], X))), c_mul(kl, c_mul(X, X)));
            if(nums) e = gf(e);
            r = root1(e, S_F0 + 3);
            if(!r) return fail("Math ERROR", "No answer: check the values", 0);
            fwd("x = " R0, r);
            av("Greatest height above=", c_add(q[NL], r), "m");
        }
        return !cas_error;
    }
    if(q[MS] && !q[TN] && (mo || !(q[LM] && q[NL] && q[EX]))) { q[TN] = sm_mul(q[MS], g); head(hs ? "At rest on the slope" : "Hanging at rest"); if(hs) { snprintf(st_, sizeof st_, "Along the slope: T = mg sin %s = " R0, sl.txt); fw(st_, gd(q[TN])); } else fw("Forces balance: T = mg = " R0, q[TN]); }
    else head("Hooke's law");
    for(int i = 0; i < 6; i++) x[i] = q[i] ? q[i] : c_sym(S_F0 + i);
    cx e[2] = { mul_sub(x[TN], x[NL], c_mul(x[LM], x[EX])), mul_sub(c_times(2, x[EN]), x[NL], c_mul(x[LM], c_mul(x[EX], x[EX]))) };
    int did = 0;
    fl("Hooke's law: T = " LAM "x\xb9l");
    for(int pass = 0; pass < 2; pass++) for(int k = 0; k < 2; k++) {
        int s = -1, c = 0;
        for(int i = 0; i < 6; i++) if(!q[i] && !c_free_of(e[k], S_F0 + i)) { s = i; c++; }
        if(c != 1) continue;
        if(!k) fw(R0 " = " FRA(R1 TMS R2, R3), x[TN], x[LM], x[EX], x[NL]); else fw("Elastic energy E = " LAM "x" SQ "\xb9(2l): " R0 " = " FRA(R1 TMS R2, "2" TMS R3), x[EN], x[LM], sq(x[EX]), x[NL]);
        cx r = root1(e[k], S_F0 + s);
        if(!r) return fail("Math ERROR", "No answer: check the values", s);
        char t[60];
        snprintf(t, sizeof t, "%s = " R0, nm[s]);
        fw(t, isnumv(gf(r)) ? dn(gf(r)) : r);
        q[s] = x[s] = r;
        for(int j = 0; j < 2; j++) e[j] = cas_subst(e[j], S_F0 + s, r);
        snprintf(t, sizeof t, "%s=", s == EX ? "Extension" : s == TN ? "Tension" : s == EN ? "Energy" : nm[s]);
        av(t, r, un[s]);
        if(s == EX && q[NL]) av("Length=", c_add(q[NL], r), "m");
        did++;
    }
    if(!did && !q[EX]) return fail("Missing Value", "Not enough given to find it", 0);
    if(q[MS] && q[TN] && !c_free_of(q[TN], SG) && !mo) return !cas_error;
    if(!mo) return !cas_error;
    if(!q[LM] || !q[NL] || !q[MS]) return fail("Missing Value", "Fill in " LAM ", l and m", 0);
    int T = 19;
    cx w2 = sm_div(q[LM], c_mul(q[MS], q[NL])), w = rt((w2)), e0 = sm_div(g, w2), Tt = c_sym(T);
    next_part();
    if(mo == 2) {                           /* the support goes up y, y'' = ya: extension x */
        if(!ya) return fail("Missing Value", "Fill in the support's\nacceleration, in T", 9);
        cx C = c_mul(c_sym(24), c_int(1));
        head("How far P has gone up");
        fl("The top goes up y and the extension goes from the first one to x, so P goes up");
        fw("z = " R0, c_sub(c_add(C, e0), c_sym(S_X)));
        val_p("Up from the start=", c_sub(c_add(C, e0), c_sym(S_X)));
        part_head("Acceleration of P, upwards");
        fl("Differentiate twice (the first extension is constant)");
        fw("= " R0 "-" FRA("d" SQ "x", "dt" SQ), ya);
        fa(plab("Acceleration="), R0 "-" FRA("d" SQ "x", "dt" SQ), ya);
        part_head("Equation of motion: T-mg = ma");
        fw("T = " LAM "x\xb9l = " FRA(R0 "x", R1), q[LM], q[NL]);
        fw(FRA(R0 "x", R1) "-" R2 "g = " R2 "(" R3 "-" FRA("d" SQ "x", "dt" SQ) ")", q[LM], q[NL], q[MS], ya);
        fw("Divide by " R0 ": " R1 "x-g = " R2 "-" FRA("d" SQ "x", "dt" SQ), q[MS], w2, ya);
        cx rhs = sm_add(ya, g);
        fw(FRA("d" SQ "x", "dt" SQ) "+" R0 "x = " R1, w2, rhs);
        fa(plab(""), FRA("d" SQ "x", "dt" SQ) "+" R0 "x=" R1, w2, rhs);
        next_part();
        /* x = the particular part + A cos wt + B sin wt, from x = g/w2, x' = 0 */
        if(cas_diff(cas_diff(ya, T), T) && !c_is(sm(cas_diff(cas_diff(ya, T), T)), 0)) return true;
        cx pt = sm_div(rhs, w2), B = sm_neg(c_div(cas_subst(cas_diff(pt, T), T, c_int(0)), w)), A0 = sm_less(e0, cas_subst(pt, T, c_int(0)));
        cx X = sm_add(c_add(pt, c_mul(B, c_fn(F_SIN, c_mul(w, Tt)))), c_mul(A0, c_fn(F_COS, c_mul(w, Tt))));
        cx Xs = cas_together(X);
        if(!Xs || cas_error) { cas_error = 0; Xs = X; }
        head("Verify the solution");
        fw("x = " R0, Xs);
        sv(plab("x="), Xs);
        if(!verify_de(X, c_int(0), w2, rhs, "= the right side, so it satisfies the equation")) return fail("Math ERROR", "That motion can't be solved here", 9);
        fw("At t=0: x = " R0 ", the first extension, and " FRA("dx", "dt") " = " R1, e0, sm_at(cas_diff(X, T), T, c_int(0)));
        fl("so the start is right too");
        part_head("How it moves");
        cx d = ff(sm(cas_diff(X, T)));
        fw("" FRA("dx", "dt") " = " R0, d);
        fw("cos is never more than 1, so " FRA("dx", "dt") " " GE " 0 all the time: the extension never gets less");
        fl("P is never nearer the ceiling than at the start: it is always moving away from it, or still");
        answer_p("dx\xb9" "dt " GE " 0: it never moves nearer");
        return !cas_error;
    }
    /* mo 1: from the rest position with speed v0, down (or let go pu further down); resistance cr times speed */
    if(!v0 && !pu) return fail("Missing Value", "Fill in its speed at the start,\nor how far it is pulled", 7);
    if(!v0) v0 = c_int(0);
    if(!pu) pu = c_int(0);
    if(isnumv(gf(w2)) && isnumv(gf(e0))) { w2 = gf(w2); e0 = gf(e0); w = rt(w2); g = gf(g); }
    cx c1 = cr ? sm_div(cr, q[MS]) : c_int(0), b = sm_div(c1, c_int(2)), n2 = sm_less(w2, c_mul(b, b));
    head("Equation of motion, x down from the rest position");
    fw("T = " FRA(R0 "(" R1 "+x)", R2), q[LM], isnumv(gf(e0)) ? dn(gf(e0)) : e0, q[NL]);
    if(cr) fw("mg-T-" R0 "" FRA("dx", "dt") " = " R1 FRA("d" SQ "x", "dt" SQ), cr, q[MS]); else { snprintf(st_, sizeof st_, hs ? "mg sin %s-T = " R0 FRA("d" SQ "x", "dt" SQ) : "mg-T = " R0 FRA("d" SQ "x", "dt" SQ), hs ? sl.txt : ""); fw(st_, q[MS]); }
    fl("At rest the weight balances the first extension, so those go:");
    fw(cr ? FRA("d" SQ "x", "dt" SQ) "+" R0 "" FRA("dx", "dt") "+" R1 "x = 0" : FRA("d" SQ "x", "dt" SQ) "+" R1 "x = 0", c1, w2);
    if(!cr) fl("The acceleration is -(a constant)x: simple harmonic motion");
    fa(plab(""), cr ? FRA("d" SQ "x", "dt" SQ) "+" R0 "" FRA("dx", "dt") "+" R1 "x=0" : FRA("d" SQ "x", "dt" SQ) "+" R1 "x=0", c1, w2);
    next_part();
    if(isnumv(n2) && fval(n2) <= 0) { fl("Heavy damping: it does not oscillate"); answer_p("It does not oscillate"); return true; }
    if(!cr) {                               /* undamped: amplitude, period, slack */
        cx A2 = xp(mul_add(pu, pu, mul_div(v0, v0, w2))), A_ = c_is(v0, 0) ? pu : c_is(pu, 0) ? sm_div(v0, w) : rt(A2);
        head("Amplitude and period");
        fwd(OMEGA SQ " = " R0 ", " OMEGA " = " R1, w2, w);
        if(c_is(pu, 0)) fwd("Fastest at the rest position: " R0 " = A" OMEGA ", A = " R1, v0, A_);
        else if(c_is(v0, 0)) fwd("Let go from rest there, so A = " R0, A_);
        else fwd("v" SQ " = " OMEGA SQ "(A" SQ "-x" SQ "): A = " R0, A_);
        av("Amplitude=", A_, "m");
        fwd(c_is(pu, 0) ? "x = A sin " OMEGA "t = " R0 "sin(" R1 "t)" : c_is(v0, 0) ? "x = A cos " OMEGA "t = " R0 "cos(" R1 "t)" : "A = " R0 ", " OMEGA " = " R1, A_, w);
        cx per = sm_div(c_times(2, Pi()), w), vm = sm_mul(A_, w);
        fwd("Period = 2" PIC "\xb9" OMEGA " = " R0, per);
        av("Period=", per, "s"); av("Greatest speed=", vm, "m/s");
        cx dA = sm_less(A_, e0), ra = sm_div(e0, A_);
        double sg = sval(dA), rd = fval(ra);
        if(!isfinite(sg)) return !cas_error;
        part_head("Is it ever slack?");
        fwd("It is slack " R0 " above the rest position", e0);
        if(sg <= 1e-12) { fl("The amplitude is not more than that: a string stays taut"); answer_p("A string stays taut"); ans_num("Shortest length=", fval(gf(q[NL])) + fval(e0) - fval(A_), "m"); return true; }
        fl("The amplitude is more than that, so a string goes slack");
        cx vs2 = xp(c_mul(w2, mul_sub(A_, A_, c_mul(e0, e0)))), vs = rt(vs2);
        fwd("There v" SQ " = " OMEGA SQ "(A" SQ "-x" SQ ") = " R0 ", v = " R1, vs2, vs);
        av("Speed when slack=", vs, "m/s");
        if(isfinite(rd)) {
            double ph = c_is(pu, 0) ? M_PI + asin(rd) : M_PI - acos(rd), f12 = ph / M_PI * 12;
            if(c_is(pu, 0) || c_is(v0, 0)) {
                cx pc = fabs(f12 - round(f12)) < 1e-9 ? c_mul(c_rat((int)round(f12), 12), Pi()) : c_flt(ph), ts = sm_div(pc, w);
                fw(c_is(pu, 0) ? "sin " OMEGA "t = -" R0 ": " OMEGA "t = " R1 ", t = " R2 : "cos " OMEGA "t = -" R0 ": " OMEGA "t = " R1 ", t = " R2, dn(ra), pc, dn(ts));
                av("First slack at t=", ts, "s");
            }
        }
        part_head("Slack: only gravity, up to its highest");
        cx up = sm_div(vs2, c_times(2, g)), ds = sm_less(q[NL], up);
        fwd(hs ? "v" SQ " = 2g sin " AL TMS "s: s = " R0 " more" : "v" SQ " = 2gs: s = " R0 " more", up);
        if(sval(ds) > 0) { fwd("Distance from the fixed end = " R0 "-" R1 " = " R2, q[NL], up, ds); av("Shortest distance=", ds, "m"); }
        else fl("It would reach the fixed end");
        return !cas_error;
    }
    cx n = rt((n2)), X = c_mul(c_pow(c_sym(S_E), c_neg(c_mul(b, Tt))), mul_add(c_div(c_add(v0, c_mul(b, pu)), n), c_fn(F_SIN, c_mul(n, Tt)), c_mul(pu, c_fn(F_COS, c_mul(n, Tt)))));
    X = sm(X);
    head("Verify the solution");
    fw("x = " R0, X);
    sv(plab("x="), X);
    if(!verify_de(X, c1, w2, c_int(0), "so it satisfies the equation")) return fail("Math ERROR", "That motion can't be solved here", 7);
    fw("At t=0: x = " R1 " and " FRA("dx", "dt") " = " R0 ", as it starts", v0, pu);
    part_head("Greatest distance, and is it ever slack?");
    double nd = fval(n), bd = fval(b), vd = fval(v0), ed = fval(gf(e0));
    if(isfinite(nd) && isfinite(bd) && isfinite(vd) && c_is(pu, 0)) {
        double t1 = atan2(nd, bd) / nd, x1 = vd / nd * exp(-bd * t1) * sin(nd * t1), t2 = t1 + M_PI / nd, x2 = vd / nd * exp(-bd * t2) * sin(nd * t2);
        fwd("" FRA("dx", "dt") " = 0 first at t = " R0 ": x = " R1, c_flt(t1), c_flt(x1));
        fwd("Then at t = " R0 ": x = " R1 ", its highest", c_flt(t2), c_flt(x2));
        ans_num("Greatest x=", x1, "m"); ans_num("Highest: x=", x2, "m");
        fwd(-x2 < ed ? "Slack only if it goes " R0 " above rest; " R1 " < " R0 ", so it stays taut" : "Slack when it goes " R0 " above rest; " R1 " > " R0 ", so it goes slack", c_flt(ed), c_flt(-x2));
        answer_p(-x2 < ed ? "The string stays taut" : "The string goes slack");
        ans_num("Period=", 2 * M_PI / nd, "s");
    }
    else { sv(plab("Period="), sm_div(c_times(2, Pi()), n)); }
    return !cas_error;
}

/* Motion with vectors: 0 given, 1 i part, 2 j part, 3 mass, 4 start v, 5 start r, 6 at t, 7 parallel to, 8 speed, 9 size of a */
static void t_roots(cx eq, int f, cx const *test, cx const *v, char const *l)   /* its roots t >= 0 as answers; test (or NULL): v must point along it */
{
    cx r = zeros_of(eq, 19);
    cas_work_reset();
    (void)f;
    if(!r || cas_error) {
        cas_error = 0;
        r = cas_solve_numeric(c_rel(R_EQ, eq, c_int(0)), 19);
        cas_work_reset();
        if(!r || cas_error) { cas_error = 0; fl("No value of t found"); return; }
    }
    int n = c_type(r) == C_LIST ? c_n(r) : 1, k = 0;
    for(int i = 0; i < n; i++) {
        cx t = c_type(r) == C_LIST ? c_arg(r, i) : r;
        if(c_type(t) == C_REL) t = c_arg(t, 1);
        if(!c_free_of(t, S_I)) continue;                /* (not a time) */
        double d = fval(t);
        if(isfinite(d) && d < -1e-12) { fwd("t = " R0 ": before the start, not used", t); continue; }
        if(test) {
            cx a0 = sm_at(v[0], 19, t), a1 = sm_at(v[1], 19, t);
            double dt = fval(a0) * fval(test[0]) + fval(a1) * fval(test[1]);
            cx w[3] = { a0, a1, vdim > 2 ? sm(cas_subst(v[2], 19, t)) : 0 };       /* (V200CRASH: the k part too) */
            vrow(NULL, "t = " R0 ": v = " V0, VS(w), dn(t));
            if(dt < 0) fl("(the opposite direction, still parallel)");
            fwd("Speed = " RT("(" R0 ")" SQ "+(" R1 ")" SQ) " = " R2, a0, a1, vmagn(w));
            av("t=", t, "s"); av("Speed then=", vmagn(w), "m/s");
        }
        else { fwd("t = " R0, t); av(l, t, "s"); }
        k++;
    }
    if(!k) { fl("There is no such time"); answer_p("No such time"); }
}
static bool t_mvec(A, uint8_t const *ch)
{
    bool ok = true;
    int T = 19, give = ch[0];               /* 0 r, 1 v, 2 a, 3 force */
    cx p[3] = { fe(a, 1, &ok), fe(a, 2, &ok), fe(a, 12, &ok) }, m = fe(a, 3, &ok), v0[3], r0[3], at = fe(a, 6, &ok), par[3], sp = fe(a, 8, &ok), am = fe(a, 9, &ok);
    vdim = p[2] ? 3 : 2;
    bool hv = vec2(a, 4, v0, &ok), hr = vec2(a, 5, r0, &ok), hp = vec2(a, 7, par, &ok);
    cx t0 = fe(a, 10, &ok), pp[3];          /* when it has that velocity and position (0) */
    bool hpp = vec2(a, 11, pp, &ok);
    if(!ok) return false;
    if(!t0) t0 = c_int(0);
    if(!p[1]) p[1] = c_int(0);
    cx r[3] = { 0 }, v[3] = { 0 }, ac[3] = { 0 };
    if(give == 3) {
        if(!m) return fail("Missing Value", "Fill in the mass", 3);
        head("Acceleration: F=ma");
        for(int k = 0; k < vdim; k++) ac[k] = sm_div(p[k], m);
        vrow(NULL, "a = " FRA(V0, R0) " = " V1, VS(p, ac), m);
        av_vec("a=", ac, "");
        next_part();
    }
    else for(int k = 0; k < vdim; k++) *(give == 0 ? &r[k] : give == 1 ? &v[k] : &ac[k]) = p[k];
    if(give == 0) {
        head("Velocity: differentiate r");
        for(int k = 0; k < vdim; k++) v[k] = xp((cas_diff(r[k], T)));
        vrow(NULL, "v = " V0, VS(v));
        av_vec("v=", v, "");
        next_part();
    }
    if(give >= 2) {
        head("Velocity: integrate a");
        for(int k = 0; k < vdim; k++) {
            cx q = xp(integ(ac[k], T));
            if(!q) return fail("Math ERROR", "That can't be integrated", 1 + k);
            v[k] = q;
        }
        vrow(NULL, "v = " V0 "+c", VS(v));
        if(hv) {
            cx c[3];
            for(int k = 0; k < vdim; k++) { c[k] = sm_less(v0[k], cas_subst(v[k], T, t0)); v[k] = sm_add(v[k], c[k]); }
            vrow(NULL, "At t = " R0 ", v = " V0 ": c = " V1, VS(v0, c), t0);
            vrow(NULL, "v = " V0, VS(v));
        }
        vrow(plab("v="), hv ? V0 : V0 "+c", VS(v));
        next_part();
    }
    if(give < 2) {
        head("Acceleration: differentiate v");
        for(int k = 0; k < vdim; k++) ac[k] = xp((cas_diff(v[k], T)));
        vrow(NULL, "a = " V0, VS(ac));
        av_vec("a=", ac, "");
        next_part();
    }
    if(give && hr && (give == 1 || hv)) {
        head("Position: integrate v");
        for(int k = 0; k < vdim; k++) {
            cx q = integ(v[k], T);
            q = q ? cas_expand(q) : q;
            if(!q) return fail("Math ERROR", "That can't be integrated", 1 + k);
            r[k] = q;
        }
        vrow(NULL, "r = " V0 "+d", VS(r));
        cx c[3];
        for(int k = 0; k < vdim; k++) { c[k] = sm_less(r0[k], cas_subst(r[k], T, t0)); r[k] = xp(c_add(r[k], c[k])); }
        vrow(NULL, "At t = " R0 ", r = " V0 ": d = " V1, VS(r0, c), t0);
        vrow(NULL, "r = " V0, VS(r));
        av_vec("r=", r, "");
        next_part();
    }
    if(cas_error) return fail("Math ERROR", "Check the parts", 1);
    if(m && give != 3) {
        head("Force: F=ma");
        cx F[3] = { sm_mul(m, ac[0]), sm_mul(m, ac[1]), ac[2] ? sm_mul(m, ac[2]) : 0 };
        vrow(NULL, "F = " R0 "(" V0 ") = " V1, VS(ac, F), m);
        av_vec("F=", F, "");
        next_part();
    }
    if(at || m) {
        cx t = at ? at : c_int(0);
        char b[40];
        head(at ? "At that time" : "At the start");
        if(r[0]) { cx w[3] = { sm_at(r[0], T, t), sm_at(r[1], T, t), vdim > 2 ? sm_at(r[2], T, t) : 0 }; vrow(NULL, "r = " V0, VS(w)); av_vec("r=", w, "m"); }
        cx w[3] = { 0 }, q[3] = { 0 };
        for(int k = 0; k < vdim; k++) { w[k] = sm_at(v[k], T, t); q[k] = sm_at(ac[k], T, t); }
        vrow(NULL, "v = " V0 ", speed = " R0, VS(w), dn(vmagn(w)));
        av_vec("v=", w, "m/s"); av("Speed=", vmagn(w), "m/s");
        if(vdim == 2 && isnumv(w[0]) && isnumv(w[1]) && fval(vmagn(w)) > 0) { double d = dg(atan2(fval(w[1]), fval(w[0]))); snprintf(b, sizeof b, "from " IU ", anticlockwise="); ans_num(b, d < 0 ? d + 360 : d, DEG); }
        vrow(NULL, "a = " V0 ", size " R0, VS(q), dn(vmagn(q)));
        av("Size of a=", vmagn(q), "m/s" SQ);
        if(m) { cx K = sm(kin(m, vmagn(w))); fwd("KE = " HALF TMS R0 TMS R1 SQ " = " R2, m, vmagn(w), K); av("KE=", K, "J"); }
        next_part();
    }
    if(hp) {
        head("Moving parallel to it");
        cx e = xp((mul_sub(par[0], v[1], c_mul(par[1], v[0]))));
        fl("The parts of v are in the same ratio:");
        fw(FRA(R0, R1) " = " FRA(R2, R3), v[1], v[0], par[1], par[0]);
        fw(R0 "(" R1 ") = " R2 "(" R3 ")", par[0], v[1], par[1], v[0]);
        fw(R0 " = 0", e);
        t_roots(e, 7, par, v, "t=");
        next_part();
    }
    if(hpp) {
        head("Moving at right angles to it");
        cx e = xp(c_add(mul_add(pp[0], v[0], c_mul(pp[1], v[1])), vdim > 2 ? c_mul(pp[2], v[2]) : c_int(0)));
        fl("The scalar product is 0:");
        if(vdim == 2) fw(R0 "(" R1 ")+" R2 "(" R3 ") = 0", pp[0], v[0], pp[1], v[1]);
        else fw(R0 "(" R1 ")+" R2 "(" R3 ")+" R4 "(" R5 ") = 0", pp[0], v[0], pp[1], v[1], pp[2], v[2]);
        fw(R0 " = 0", e);
        t_roots(e, 11, NULL, NULL, "t=");
        next_part();
    }
    for(int k = 0; k < 2; k++) {
        cx s = k ? am : sp, *w = k ? ac : v;
        if(!s) continue;
        head(k ? "Size of the acceleration" : "Speed");
        if(vdim == 2) fw("(" R0 ")" SQ "+(" R1 ")" SQ " = " R2, dn(w[0]), dn(w[1]), sq(s));
        else fw("(" R0 ")" SQ "+(" R1 ")" SQ "+(" R3 ")" SQ " = " R2, dn(w[0]), dn(w[1]), sq(s), dn(w[2]));
        cx e = xp(mul_sub(vmagn(w), vmagn(w), c_mul(s, s)));
        t_roots(e, 8 + k, NULL, NULL, "t=");
        next_part();
    }
    if(r[0] && vdim == 2 && !cas_error) {                /* the path, when x gives t */
        cx tt = lin1(c_sub(r[0], c_sym(S_X)), T);
        if(!tt || cas_error || !c_free_of(tt, T)) {     /* x = At^2+B: t is its root */
            cas_error = 0;
            cx q = sm_at(r[0], T, c_sqrt(c_sym(S_F0)));
            tt = q ? lin1(c_sub(q, c_sym(S_X)), S_F0) : 0;
            if(tt && !cas_error && c_free_of(tt, S_F0)) tt = sm(c_sqrt(tt)); else tt = 0;
            cas_error = 0;
        }
        if(tt && !c_free_of(r[0], T) && !c_free_of(r[1], T)) {
            cx y = xp((cas_subst(r[1], T, tt)));
            if(y && !cas_error) { head("Path: take t out"); fw("x = " R0 ", so t = " R1, r[0], tt); fw("y = " R0, r[1]); fw("y = " R0, y); sv(plab("Path: y="), y); }
        }
        cas_error = 0;
    }
    return !cas_error;
}

/* ln|v-5| with the sign the inside has at the start: ln(5-v) */
static cx no_abs(cx e, cx v0)
{
    if(c_type(e) < C_FN) return e;
    if(c_type(e) == C_FN && c_kind(e) == F_ABS) { cx x = c_arg(e, 0); return sval(cas_subst(x, SV, c_add(v0, c_flt(1e-6)))) < 0 ? sm_neg(x) : x; }
    cx v[24];
    int n = c_n(e), t = c_type(e);
    if(n > 24) return e;
    for(int i = 0; i < n; i++) v[i] = no_abs(c_arg(e, i), v0);
    return t == C_FN ? c_fn(c_kind(e), v[0]) : t == C_ADD ? c_sum(v, n) : t == C_MUL ? c_prod(v, n) : t == C_POW ? c_pow(v[0], v[1]) : e;
}
/* A variable force along a line: 0 m, 1 force, 2 resistance (in V, x or T), 3 v at the start, 4 x at the start, 5 find */
/* the ln in q (its only one); 0: none, or more */
static cx ln_in(cx q)
{
    if(c_type(q) == C_FN && c_kind(q) == F_LN) return q;
    cx r = 0;
    for(int i = 0; c_type(q) >= C_FN && i < c_n(q); i++) { cx z = ln_in(c_arg(q, i)); if(z) { if(r) return 0; r = z; } }
    return r;
}
/* the integral of n/d in v when d is a+bv with letters, which integ() can't divide: v^2/(k-v) = -v-k+k^2/(k-v). 0: not that */
static cx int_over_line(cx e)
{
    cx z = nice(e), n = c_int(1), d = c_int(1), v = c_sym(SV);
    if(!z || cas_error) { cas_error = 0; return 0; }
    for(int i = 0; i < (c_type(z) == C_MUL ? c_n(z) : 1); i++) {
        cx f = c_type(z) == C_MUL ? c_arg(z, i) : z;
        int64_t p;
        if(c_type(f) == C_POW && c_integer(c_arg(f, 1), &p) && p < 0) d = c_mul(d, c_powi(c_arg(f, 0), (int)-p)); else n = c_mul(n, f);
    }
    cx b = sm(cas_diff(d, SV)), a0 = sm_at(d, SV, c_int(0)), c[5], r = 0, w = n;
    if(cas_error || c_is(b, 0) || !c_free_of(b, SV)) { cas_error = 0; return 0; }
    int k = 0, fact = 1;
    for(; k < 5; k++) { c[k] = sm_div(cas_subst(w, SV, c_int(0)), c_int(fact)); fact *= k + 1; w = sm(cas_diff(w, SV)); if(c_is(w, 0)) break; }
    if(k == 5 || cas_error) { cas_error = 0; return 0; }
    cx rt0 = sm_neg(c_div(a0, b)), q = c[k];     /* down the powers: synthetic division by v-rt0 */
    r = c_int(0);
    for(int i = k; i > 0; i--) { r = c_add(r, mul_div(c_div(q, b), c_powi(v, i), c_int(i))); q = sm_add(c[i - 1], c_mul(q, rt0)); }
    r = xp(c_add(r, c_mul(c_div(q, b), c_fn(F_LN, d))));
    if(cas_error) { cas_error = 0; return 0; }
    return r;
}
/* A force in x (r: v squared) or in the time (r: v, r2: x): what is asked "until" a speed uv, an acceleration (da = 0) or a value ux of s,
   from s0 on, and the work the force does on the way */
static bool mvf_until(cx F, cx R, cx r, cx r2, cx uv, cx da, cx ux, cx s0, int s)
{
    bool wx = s == S_X;
    if(!uv && !da && !ux) return true;
    next_part();
    head(ux ? wx ? "Until x is that" : "Until t is that" : uv ? "Until the speed is that" : "Until the acceleration is that");
    if(!ux) {
        cx e = da ? da : c_sub(r, wx ? c_mul(uv, uv) : uv), v[8], so;
        double x[8], b = INFINITY, lo = fval(s0);
        fw(R0 " = 0", sm(cas_expand(e)));
        so = cas_solve(c_rel(R_EQ, cas_expand(e), c_int(0)), s);
        cas_work_reset();
        int n = so && !cas_error ? real_roots(so, x, v, 8) : 0;
        cas_error = 0;
        for(int i = 0; i < n; i++) if(x[i] > lo + 1e-9 && x[i] < b) { b = x[i]; ux = v[i]; }
        if(!ux) return fail("Math ERROR", uv ? "It never has that speed" : "It never has that acceleration", uv ? 7 : 8);
        fw(wx ? "x = " R0 : "t = " R0, dn(ux));
        av(wx ? "x then=" : "t then=", ux, wx ? "m" : "s");
    }
    cx v = sm(cas_subst(r, s, ux));
    if(wx) {
        if(!(fval(v) >= -1e-9) && isfinite(fval(v))) return fail("Math ERROR", "It stops before it gets there", 9);
        fw("v" SQ " = " R0, dn(v));
        v = pos_roots(sm(c_sqrt(v)));
    }
    fw("v = " R0, dn(v));
    av("v then=", v, "m/s");
    if(!wx && r2) { cx w = sm(cas_subst(r2, s, ux)); fw("x = " R0, dn(w)); av("x then=", w, "m"); }
    if(wx) for(int i = 0; i < 2; i++) {         /* the work of each: the area under its graph */
        cx f = i ? R : F, G = c_is(f, 0) ? 0 : integ(f, S_X), w = G ? sm(cas_expand(c_sub(cas_subst(G, S_X, ux), cas_subst(G, S_X, s0)))) : 0;
        if(!w || cas_error) { cas_error = 0; continue; }
        fw(i ? "Work against resistance = " INTG "(" R0 ")dx, " R1 " to " R2 ", = " R3 : "Work done by the force = " INTG "(" R0 ")dx, " R1 " to " R2 ", = " R3, f, s0, ux, dn(w));
        av(i ? "Work against resistance=" : "Work done=", w, "J");
    }
    return !cas_error;
}
static bool t_mvf(A, uint8_t const *ch)
{
    bool ok = true;
    cx m = fe(a, 0, &ok), F = fe(a, 1, &ok), R = fe(a, 2, &ok), v0 = fe(a, 3, &ok), x0 = fe(a, 4, &ok);
    cx uv = fe(a, 7, &ok), ua = fe(a, 8, &ok), ux = fe(a, 9, &ok);
    int mv = ch[6];                         /* 0 level, 1 falling, 2 straight up: the weight is put in */
    g_of(a[10], 10, &ok);
    if(!ok) return false;
    if(!m) m = c_sym(12);
    if(!F) F = c_int(0);
    if(mv) {
        cx W = c_mul(m, isnumv(m) ? m_g : G_());
        F = sm(mv == 1 ? c_add(F, W) : c_sub(F, W));
    }
    if(!R) R = c_int(0);
    if(!v0) v0 = c_int(0);
    if(!x0) x0 = c_int(0);
    int T = 19;
    cx f = sm_div(c_sub(F, R), m), v = c_sym(SV), q, C;
    bool hv = !c_free_of(f, SV), hx = !c_free_of(f, S_X), ht = !c_free_of(f, T);
    if(hv) { cx z = nice(f); if(z && !cas_error) f = z; cas_error = 0; }
    if(hv + hx + ht > 1) return fail("Math ERROR", "Forces in one of V, x or T only", 1);
    bool wx = hx || (hv && ch[5] == 1);
    head(mv ? "F=ma, with the weight" : "F=ma");
    if(c_is(R, 0)) fw(wx ? R0 "v " FRA("dv", "dx") " = " R1 : R0 FRA("dv", "dt") " = " R1, m, F);
    else fw(wx ? R0 "v " FRA("dv", "dx") " = " R1 "-(" R2 ")" : R0 FRA("dv", "dt") " = " R1 "-(" R2 ")", m, F, R);
    fw(wx ? "v " FRA("dv", "dx") " = " R0 : "" FRA("dv", "dt") " = " R0, f);
    fa(plab(""), wx ? "v " FRA("dv", "dx") "=" R0 : "" FRA("dv", "dt") "=" R0, f);
    if(hv) {                                /* and with the v's on one side: 100v/(980-v^2) dv/dx = 1 */
        cx z = nice(c_div(wx ? v : c_int(1), f));
        if(z && !cas_error) { fw(wx ? "(" R0 ")" FRA("dv", "dx") " = 1" : "(" R0 ")" FRA("dv", "dt") " = 1", z); fa("", wx ? "(" R0 ")" FRA("dv", "dx") "=1" : "(" R0 ")" FRA("dv", "dt") "=1", z); }
        cas_error = 0;
    }
    next_part();
    if(!hv) {
        int s = hx ? S_X : T;
        q = integ(f, s);
        if(!q) return fail("Math ERROR", "That force can't be integrated", 1);
        head("Integrate");
        if(hx) {
            C = sm_less(mul_div(v0, v0, c_int(2)), cas_subst(q, s, x0));
            if(!C || cas_error) return fail("Missing Value", "Fill in where it starts: x\n(or where its speed is known)", 4);
            fw(HALF "v" SQ " = " R0 "+c", q);
            fw("At the start: c = " R0, C);
            cx r = sm(c_times(2, c_add(q, C)));
            fw("v" SQ " = " R0, r);
            sv(plab("v\xe5\xc2="), r);
            return !cas_error && mvf_until(F, R, r, 0, uv, ua ? c_sub(f, ua) : 0, ux, x0, S_X);
        }
        cx r = sm_add(q, c_sub(v0, cas_subst(q, T, c_int(0))));
        fw("v = " R0 "+c = " R1, q, r);
        sv(plab("v="), r);
        cx r2 = integ(r, T);
        if(r2) { r2 = sm(c_add(r2, c_sub(x0, cas_subst(r2, T, c_int(0))))); fw("x = " R0, r2); sv(plab("x="), r2); }
        return !cas_error && mvf_until(F, R, r, r2, uv, ua ? c_sub(f, ua) : 0, ux, c_int(0), T);
    }
    cx in = sm_div(wx ? v : c_int(1), f);
    head("Separate and integrate");
    fw(wx ? INTG "(" R0 ")dv = " INTG "dx" : INTG "(" R0 ")dv = " INTG "dt", in);
    q = integ(in, SV);
    if(!q || cas_error) { cas_error = 0; q = int_over_line(in); }
    if(!q) return fail("Math ERROR", "That force can't be integrated", 1);
    fw(wx ? "x = " R0 "+c" : "t = " R0 "+c", q);
    C = sm_less(wx ? x0 : c_int(0), cas_subst(q, SV, v0));
    fw("At the start v = " R0 ": c = " R1, v0, C);
    cx r = sm(no_abs(sm_add(q, C), v0));
    fw(wx ? "x = " R0 : "t = " R0, r);
    sv(plab(wx ? "x=" : "t="), r);
    if(!cas_error) {                        /* v from it: the logs' inside is as at the start */
        int s = wx ? S_X : T;
        cx lg = ln_in(q), kk = lg ? sm_div(q, lg) : 0, sj = 0;
        cas_error = 0;
        if(kk && c_free_of(kk, SV)) {       /* s = k ln(in)+C: in = (in at the start) e^((s-s0)/k), and v or v^2 from that */
            cx in_ = c_arg(lg, 0);
            if(c_type(in_) == C_FN && c_kind(in_) == F_ABS) in_ = c_arg(in_, 0);
            cx i0 = sm_at(in_, SV, v0), ex_ = c_mul(i0, c_pow(c_sym(S_E), sm_div(c_sub(c_sym(s), wx ? x0 : c_int(0)), kk)));
            bool two = c_free_of(sm_at(in_, SV, c_sqrt(c_sym(S_F0))), SV) && !lin1(in_, SV);
            cas_error = 0;
            cx o = lin1(c_sub(two ? sm_at(in_, SV, c_sqrt(c_sym(S_F0))) : in_, c_sym(S_F0 + 1)), two ? S_F0 : SV);
            if(o && !cas_error) {
                part_head(two ? "Make v\xe5\xc2 the subject" : "Make v the subject");
                fw(R0 " = " R1, in_, ex_);
                sj = sm_ex(cas_subst(o, S_F0 + 1, ex_));
                if(!sj || cas_error) { cas_error = 0; sj = sm_at(o, S_F0 + 1, ex_); }
                fw(two ? "v" SQ " = " R0 : "v = " R0, sj);
                fa(plab(""), two ? "v" SQ "=" R0 : "v=" R0, sj);
            }
            cas_error = 0;
        }
        if(uv || ua || ux) {
            part_head(ua ? "Until the acceleration is that" : uv ? "Until the speed is that" : wx ? "Until x is that" : "Until t is that");
            double vv = uv ? fval(uv) : NAN, ss = NAN, lo = fval(v0);
            if(ua) {
                cx z = root1(cas_top(c_sub(f, ua)), SV);
                fw(R0 " = " R1, f, ua);
                vv = z ? fval(z) : NAN;
                cas_error = 0;
                if(!isfinite(vv)) return fail("Math ERROR", "It never has that acceleration", 8);
                fwd("v = " R0, z);
                ans_num("v then=", vv, "m/s");
            }
            if(ux) {
                ss = fval(ux);
                cx z = sj ? sm_at(sj, s, ux) : 0;
                double w = z ? fval(z) : NAN;
                cas_error = 0;
                if(!(w >= 0)) return fail("Math ERROR", "No speed found there", 9);
                bool two = lg && !lin1(c_arg(lg, 0), SV);
                cas_error = 0;
                vv = two ? sqrt(w) : w;
                fwd("v = " R0, c_flt(vv));
                ans_num("v then=", vv, "m/s");
            }
            else {
                ss = fval(cas_subst(r, SV, c_flt(vv)));
                if(!isfinite(ss)) return fail("Math ERROR", "It never has that speed", 7);
                fwd(wx ? "x = " R0 : "t = " R0, c_flt(ss));
                ans_num(wx ? "x then=" : "t then=", ss, wx ? "m" : "s");
            }
            double M = fval(m), Fd = fval(gf(F));
            if(wx && isfinite(M) && isfinite(Fd) && !c_is(R, 0)) {
                double d = ss - fval(x0), pe = Fd * d, ke = M * (vv * vv - lo * lo) / 2;
                part_head("Work done against the resistance");
                fwd(mv == 1 ? "PE lost = mgx = " R0 : mv == 2 ? "Work of the other forces = " R0 : "Work done by the force = " R0, c_flt(pe));
                fwd("KE gained = " HALF TMS R0 TMS "(" R1 SQ "-" R2 SQ ") = " R3, m, c_flt(vv), v0, c_flt(ke));
                fwd("Work against resistance = " R0 "-" R1 " = " R2, c_flt(pe), c_flt(ke), c_flt(pe - ke));
                ans_num("Work against resistance=", pe - ke, "J");
            }
        }
        cx b = sj ? 0 : no_abs(r, v0), V = b ? zeros_of(c_sub(b, c_sym(s)), SV) : 0;
        if(V && !cas_error && c_type(V) == C_LIST) V = c_n(V) == 1 ? c_arg(V, 0) : 0;
        if(V && !cas_error && c_type(V) == C_REL) V = c_arg(V, 1);
        if(V && !cas_error && c_free_of(V, SV) && !c_free_of(V, s)) {
            part_head("Make v the subject");
            V = tidy(V);
            fwd("v = " R0, V);
            sv(plab("v="), V);
        }
        cas_error = 0;
        next_part();
        cx lim = root1(cas_top(f), SV);
        if(lim && sval(lim) > 0 && !cas_error) { head("Greatest speed: no acceleration"); fw("v = " R0, lim); sv(plab("Greatest speed="), lim); }
        cas_error = 0;
    }
    return !cas_error;
}

/* The words for "explain", "state an assumption", "suggest an improvement" */
static bool t_msay(uint8_t const *ch)
{
    static struct { char const *h, *l[3]; } const say[] = {
        { "Improve the model (pulleys)", { "Give the rope (string) a mass, or let it stretch", "Give the blocks or the ball their real size, not a particle", "Include friction at the pulley, or use a more accurate g" } },
        { "Smooth spheres: why along the line of centres", { "The spheres are smooth, so there is no friction between them: the impulse is at right angles to the surfaces that touch, along the line of centres. So neither sphere's speed at right angles to that line changes", NULL, NULL } },
        { "Particle", { "Its size is ignored, so all its weight acts at one point", "It does not turn or spin, and there is no air resistance", NULL } },
        { "Light string or rod", { "It has no mass, so the tension is the same all along it", NULL, NULL } },
        { "Inextensible string", { "It does not stretch, so both ends have the same speed and the same size of acceleration", NULL, NULL } },
        { "Smooth pulley, peg or ring", { "There is no friction, so the tension is the same on both sides", NULL, NULL } },
        { "Constant resistance", { "Not realistic: air resistance depends on the speed, so the resistance should get bigger as the speed does", NULL, NULL } },
        { "Perfectly elastic (e=1)", { "Not realistic: some kinetic energy is always lost in an impact, as heat and sound, so e is less than 1", NULL, NULL } },
        { "Spring or elastic: a bigger load", { "It may be past its elastic limit, so Hooke's law may not hold: the extension would not be in proportion", NULL, NULL } },
        { "Uniform", { "Its weight acts at its middle (its centre of symmetry)", NULL, NULL } },
        { "Rigid or lamina", { "Rigid: it does not bend. Lamina: it is flat, with no thickness", NULL, NULL } },
        { "Triangle of forces", { "Only three forces act and it is in equilibrium, so their total is 0: drawn end to end they make a closed triangle", NULL, NULL } },
        { "Friction not needed to know", { "Moments are taken about the edge where the friction acts, so friction has no moment: only where the weight acts matters", NULL, NULL } },
        { "No energy lost", { "The surface is smooth and there is no air resistance, so only gravity does work and mechanical energy is conserved", NULL, NULL } },
        { "Rough, not smooth", { "There is also friction, along the surface", "In an impact that is an impulse along the surface as well as the one at right angles, so the total impulse is bigger: " RT("I" SQ "+J" SQ) " > I", "Along the surface its speed gets less, so more energy is lost" } },
        { "Why an inequality", { "The model has no air resistance and no friction", "In reality some energy is lost on the way, so it needs more speed at the start than the model gives", "So write u > (or " GE ") the value found, not u = it" } },
    };
    int k = ch[0] < (int)(sizeof say / sizeof *say) ? ch[0] : 0;
    head(say[k].h);
    for(int i = 0; i < 3 && say[k].l[i]; i++) { fl(say[k].l[i]); }
    answer_p(say[k].h);
    return true;
}

/* Simple harmonic motion: 0 a, 1 period, 2 omega, 3 x, 4 v, 5 greatest speed, 6 greatest acceleration, 7 starts, 8 at t */
static bool t_mshm(A, uint8_t const *ch)
{
    enum { AM, PE, OM, X, V, VM, AC };
    static char const *const nm[] = { "a", "T", OMEGA, "x", "v", "vmax", "amax" };
    static char const *const lb[] = { "Amplitude a=", "Period=", OMEGA "=", "x=", "v=", "Greatest speed=", "Greatest accel.=" };
    static char const *const un[] = { "m", "s", "rad/s", "m", "m/s", "m/s", "m/s\xe5\xc2" };
    bool ok = true;
    cx q[7], x[7], T = fe(a, 8, &ok);
    for(int i = 0; i < 7; i++) { q[i] = fe(a, i, &ok); x[i] = q[i] ? q[i] : c_sym(S_F0 + i); }
    if(!ok) return false;
    slots(nm, 7);
    g_of(NULL, 0, &ok);
    cas_slot_name[14] = "T";                /* a period given as T is not the time t */
    for(int i = 0; i < 7; i++) if(q[i]) q[i] = x[i] = cas_subst(q[i], 19, c_sym(S_F0 + 14));
    cx two = c_int(2), e[4] = {
        mul_sub(x[PE], x[OM], c_mul(two, Pi())), c_sub(x[VM], c_mul(x[AM], x[OM])), c_sub(x[AC], c_mul(x[AM], c_mul(x[OM], x[OM]))),
        mul_sub(x[V], x[V], mul_mul(x[OM], x[OM], mul_sub(x[AM], x[AM], c_mul(x[X], x[X])))) };
    static char const *const law[4] = { "Period: T = 2" PIC "\xb9" OMEGA, "Greatest speed (at the centre): vmax = a" OMEGA, "Greatest acceleration (at the ends): amax = a" OMEGA SQ, "Speed at x: v" SQ " = " OMEGA SQ "(a" SQ "-x" SQ ")" };
    char t[60];
    int did = 0;
    head("Simple harmonic motion");
    fl("Acceleration = -" OMEGA SQ "x, x from the centre");
    if(q[VM] && q[AC] && !q[OM]) {          /* amax/vmax = omega */
        q[OM] = x[OM] = sm_div(q[AC], q[VM]);
        fwd("amax\xb9vmax = " OMEGA " = " R0, q[OM]);
        av(OMEGA "=", q[OM], un[OM]); did++;
        for(int k = 0; k < 4; k++) e[k] = cas_subst(e[k], S_F0 + OM, q[OM]);
    }
    for(int pass = 0; pass < 5; pass++) for(int k = 0; k < 4; k++) {
        int s = -1, c = 0;
        for(int i = 0; i < 7; i++) if(!q[i] && !c_free_of(e[k], S_F0 + i)) { s = i; c++; }
        if(c != 1) continue;
        cx r = root1(e[k], S_F0 + s);
        if(!r || (isnumv(r) && fval(r) < -1e-12) || (!isnumv(r) && !isfinite(sval(r)))) return fail("Math ERROR", "No answer: x is at most a, and v\nat most a" OMEGA, s);
        fl(law[k]);
        snprintf(t, sizeof t, "%s = " R0, nm[s]);
        fwd(t, r);
        av(lb[s], r, un[s]);
        q[s] = x[s] = r; did++;
        for(int j = 0; j < 4; j++) e[j] = cas_subst(e[j], S_F0 + s, r);
    }
    cx bx = fe(a, 9, &ok);
    if(!ok) return false;
    if(!did && !T && !bx) return fail("Missing Value", "Fill in two of them", 0);
    if(q[OM]) { cx w2 = sm_mul(q[OM], q[OM]); fa(plab(""), FRA("d" SQ "x", "dt" SQ) "=-" R0 "x", dn(w2)); }
    if(bx) {
        if(!q[AM]) return fail("Missing Value", "Fill in the amplitude", 0);
        return mshm_box(bx, q[AM], q[OM] ? q[OM] : c_div(c_times(2, Pi()), c_sym(S_F0 + 14)), q[PE]);
    }
    if(!q[AM] || !q[OM]) return !T || fail("Missing Value", "The amplitude and the period\nare needed", 0);
    part_head(ch[7] ? "Starting from one end" : "Starting from the centre");
    cx w = c_mul(q[OM], c_sym(19)), X_ = c_mul(q[AM], c_fn(ch[7] ? F_COS : F_SIN, w)), V_ = sm(cas_diff(X_, 19));
    fw(ch[7] ? "x = a cos " OMEGA "t = " R0 : "x = a sin " OMEGA "t = " R0, X_);
    fwd("v = " FRA("dx", "dt") " = " R0, V_);
    if(T) {
        cx a0 = sm_at(X_, 19, T), a1 = sm_at(V_, 19, T);
        fwd("At t = " R0 ": x = " R1 ", v = " R2, T, a0, a1);
        av("x then=", a0, "m"); av("v then=", a1, "m/s");
    }
    double xv = q[X] ? fval(q[X]) : NAN, av_ = fval(q[AM]), ov = fval(q[OM]);
    if(isfinite(xv) && isfinite(av_) && isfinite(ov) && fabs(xv) < av_ && fabs(xv) > 0) {
        double tt = (ch[7] ? acos(xv / av_) : asin(xv / av_)) / ov;
        fwd("First at x = " R0 " when t = " R1, q[X], c_flt(tt));
        ans_num(ch[7] ? "Time from the end to x=" : "Time from centre to x=", tt, "s");
    }
    return !cas_error;
}
static bool t_fmech1(int t, A, uint8_t const *ch)
{
    m_exp = t == XS_MVEC || t == XS_MVF || t == XS_MCOMC || t == XS_MIMP;
    m_gt = false; m_g = c_rat(49, 5);       /* (a type that has no g field: not 0, or 0.9mg read "0 N") */
    switch(t) {
    case XS_MDIM: return t_mdim(a);
    case XS_MCOL: return t_mcol(a);
    case XS_MOBL: return t_mobl(a, ch);
    case XS_MWALL: return t_mwall(a, ch);
    case XS_MSUC: return t_msuc(a, ch);
    case XS_MIMP: return t_mimp(a);
    case XS_MPOW: return t_mpow(a, ch);
    case XS_MWE: return t_mwe(a, ch);
    case XS_MBLK: return t_mblk(a, ch);
    case XS_MHC: return t_mhc(a, ch);
    case XS_MVC: return t_mvc(a, ch);
    case XS_MCOMP: return t_mcomp(a, ch);
    case XS_MCOMC: return t_mcomc(a, ch);
    case XS_MTOP: return t_mtop(a);
    case XS_MPT: return t_mpt(a);
    case XS_MCPL: return t_mcpl(a, ch);
    case XS_MROD: return t_mrod(a, ch);
    case XS_MIPL: return t_mipl(a, ch);
    case XS_MSPR: return t_mspr(a, ch);
    case XS_MSHM: return t_mshm(a, ch);
    case XS_MVEC: return t_mvec(a, ch);
    case XS_MVF: return t_mvf(a, ch);
    case XS_MPEG: return t_mpeg(a, ch);
    case XS_MAIR: return t_mair(a);
    case XS_MTRJ: return t_mtrj(a);
    case XS_MSAY: return t_msay(ch);
    }
    return fail("Math ERROR", NULL, -1);
}
/* the types in this file and x_fmech.h */
static bool t_fmech(int t, A, uint8_t const *ch)
{
    if(!cas_ready()) return false;
    slots(cn, 7);
    vswap = false; vdim = 2;
    /* a function from the Catalog brings its own ")": the one typed too goes (as in t_further) */
    static char (*even)[200];
    if(!even && !(even = malloc(20 * 200))) return fail("Memory ERROR", NULL, -1);
    for(int i = 0; i < 20; i++) {
        int open = 0;
        snprintf(even[i], 200, "%s", a[i]);
        for(char const *p = even[i]; *p; p++) open += *p == '(' ? 1 : *p == ')' ? -1 : 0;
        for(int n = (int)strlen(even[i]); open < 0 && n > 1 && even[i][n - 1] == ')'; open++) even[i][--n] = 0;
    }
    a = (char const (*)[200])even;
    int ang = ev_angle;
    ev_angle = ANGLE_RAD;
    cas_rows_posfirst = cas_show_posfirst = true;               /* 1-e^2, not -e^2+1 */
    bool ok = t_fmech1(t, a, ch);
    cas_rows_posfirst = cas_show_posfirst = false;
    ev_angle = ang;
    if(ok) cas_error = 0;
    return ok;
}
#undef sm
#undef cas_expand
#undef cas_diff
#undef cas_subst
#undef cas_together
#undef cas_factor
#undef cas_top
#undef cas_solve
#undef integ
#undef lin1
