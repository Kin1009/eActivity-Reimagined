/* V200FMOPTS: what the options of the other boards ask of types that were here already, part of x_furth.c: the arc
   arg((z-a)/(z-b)) = angle, triple products and volumes, foci, directrices, tangents and normals of a conic, a second
   order equation by differences, a symmetric matrix with orthogonal eigenvectors. */

static bool arc_side(cx e, cx *a, cx *b)
{
    cx u, t, d;
    int k = c_type(e);
    if(k == C_FN && c_kind(e) == F_LN) {    /* one arg( of a fraction */
        u = cas_together(c_arg(e, 0));
        t = cas_top(u); d = sm(c_div(t, u));
        if(cas_error || c_free_of(t, SZ) || c_free_of(d, SZ)) { cas_error = 0; return false; }
    }
    else if(k == C_ADD && c_n(e) == 2) {    /* arg( )-arg( ) */
        cx p = c_arg(e, 0), q = c_arg(e, 1), m = 0, s = 0;
        for(int i = 0; i < 2; i++) { cx w = i ? q : p; if(c_type(w) == C_FN && c_kind(w) == F_LN) m = c_arg(w, 0); else if(c_type(w) == C_MUL && c_n(w) == 2 && c_is(c_arg(w, 0), -1) && c_type(c_arg(w, 1)) == C_FN && c_kind(c_arg(w, 1)) == F_LN) s = c_arg(c_arg(w, 1), 0); }
        if(!m || !s) return false;
        t = m; d = s;
    }
    else return false;
    cx r[2] = { t, d };
    for(int i = 0; i < 2; i++) {
        cx c = cas_diff(r[i], SZ);
        if(cas_error || !c_free_of(c, SZ) || c_is(c, 0)) { cas_error = 0; return false; }
        r[i] = sm(cas_expand(c_div(c_neg(cas_subst(r[i], SZ, c_int(0))), c)));
    }
    *a = r[0]; *b = r[1];
    return !cas_error;
}
/* arg((z-a)/(z-b)) = t: the arc on which AB is seen at the angle t */
static int arc_locus(cx e, cx ang, int f)
{
    cx a, b;
    cz_t A_, B_;
    if(!arc_side(e, &a, &b)) return 0;
    double t = fval(ang);
    if(!isfinite(t) || !cz_of(a, &A_) || !cz_of(b, &B_)) { cas_error = 0; return 0; }
    if(fabs(t) > M_PI + 1e-9) { fail("Range ERROR", "An angle from -" PIC " to " PIC, f); return -1; }
    head("Two angles taken away");
    fw("A is " R0 ", B is " R1, a, b);
    fw("arg(z-A)-arg(z-B) = " R0, ang);
    cx half = c_rat(1, 2), mx = sm(c_mul(half, c_add(A_.r, B_.r))), my = sm(c_mul(half, c_add(A_.i, B_.i))), dx = sm(c_sub(A_.r, B_.r)), dy = sm(c_sub(A_.i, B_.i));
    if(fabs(t) < 1e-9 || fabs(fabs(t) - M_PI) < 1e-9) {
        bool out = fabs(t) < 1e-9;
        fl(out ? "The same direction from both: on the line AB, outside AB" : "Opposite directions: on the line AB, between A and B");
        answer_text(plab(out ? "The line AB without AB itself" : "The straight line from A to B")); answer_text("(A and B not included)");
        next_part();
        return 1;
    }
    fl("AB is seen from z at this angle: equal angles stand on an arc of a circle");
    fl(fabs(fabs(t) - M_PI / 2) < 1e-9 ? "A right angle: a semicircle on AB" : fabs(t) < M_PI / 2 ? "Less than a right angle: the greater arc" : "More than a right angle: the smaller arc");
    next_part();
    head("The circle");
    cx s = c_fn(F_SIN, ang), cot = sm(c_div(c_fn(F_COS, ang), s)), L = sm(c_sqrt(sm(cas_expand(c_add(c_mul(dx, dx), c_mul(dy, dy))))));
    fw("AB = " R0, L);
    cx r = shortest(sm(c_div(L, c_mul(c_int(2), s))));
    if(fval(r) < 0) r = sm(c_neg(r));
    fw("The angle at the centre is twice as great, so sin " R0 " = " FRA("AB\xb9" "2", "r"), t < 0 ? sm(c_neg(ang)) : ang);
    fw("r = " R0, r);
    /* the centre: from the middle of AB, at right angles to it */
    cx cxx = sm(cas_expand(c_sub(mx, c_mul(half, c_mul(dy, cot))))), cy = sm(cas_expand(c_add(my, c_mul(half, c_mul(dx, cot)))));
    fw("Middle of AB (" R0 ", " R1 "), then " FRA("AB\xb9" "2", "tan " R2) " at right angles:", mx, my, t < 0 ? sm(c_neg(ang)) : ang);
    fw("Centre (" R0 ", " R1 ")", cxx, cy);
    answer_text(plab("Arc of a circle")); fa("     ", "centre (" R0 ", " R1 ")", cxx, cy); fa("     ", "radius " R0, r);
    cx X = c_sym(S_X), Y = c_sym(SY), r2 = sm(cas_expand(c_mul(r, r)));
    fa("     ", R0 " = " R1, c_add(c_powi(c_sub(X, cxx), 2), c_powi(c_sub(Y, cy), 2)), r2);
    /* which side of AB: i(A-B) turned from the middle */
    cx nx = t > 0 ? sm(c_neg(dy)) : dy, ny = t > 0 ? dx : sm(c_neg(dx));
    double vx = fval(nx), vy = fval(ny);
    char const *side = fabs(vx) < 1e-9 ? vy > 0 ? "above AB" : "below AB" : fabs(vy) < 1e-9 ? vx > 0 ? "right of AB" : "left of AB" : vy > 0 ? "above the line AB" : "below the line AB";
    char q[80];
    snprintf(q, sizeof q, "Only the arc %s", side);
    fl(q); answer_text(plab(q));
    cx tx = sm(cas_expand(c_add(cxx, c_div(c_mul(r, nx), L)))), ty = sm(cas_expand(c_add(cy, c_div(c_mul(r, ny), L))));
    fw("Its middle: (" R0 ", " R1 ")", tx, ty);
    fl("A and B are not included");
    if(cas_error) { fail("Math ERROR", NULL, f); return -1; }
    next_part();
    return 1;
}

//--- Three vectors -------------------------------------------------------------------------

static bool cross_triple(A, v3_t u, v3_t v, v3_t uv)
{
    v3_t w;
    if(!v3_read(a[3], (int)strlen(a[3]), &w)) return fail("Syntax ERROR", "(-2,1,2) or -2i+j+2k", 3);
    cx T = v3_dot(uv, w), m = c_free_of(T, S_X) && fletter(T, -1) < 0 && fval(T) < 0 ? sm(c_neg(T)) : T;
    head("The scalar triple product");
    v3w("w = ", w);
    fw("(u\xa9v).w = (" R0 ")(" R1 ")+(" R2 ")(" R3 ")+(" R4 ")(" R5 ") = " R6, uv.v[0], w.v[0], uv.v[1], w.v[1], uv.v[2], w.v[2], T);
    fl("(the same as u.(v\xa9w) and as the determinant with rows u, v, w)");
    S->value(plab("u.(v\xa9w)="), T);
    if(c_is(T, 0)) { fl("0: the three are in one plane"); answer_text(plab("u, v, w are coplanar")); }
    else {
        int l = fletter(T, -1);
        if(l >= 0 && fletter(T, l) < 0) { cx k[3]; if(cas_poly(T, l, k, 2) == 1) { cx z = sm(c_div(c_neg(k[0]), k[1])); fw("0 when " R0 " = " R1 ": then they are in one plane", c_sym(l), z); fa(plab("Coplanar when "), R0 " = " R1, c_sym(l), z); } cas_error = 0; }
        next_part();
        head("Volumes");
        fw("Parallelepiped with edges u, v, w: |" R0 "|", T);
        if(fletter(m, -1) >= 0) fa(plab("Parallelepiped="), "|" R0 "|", m); else S->value(plab("Parallelepiped="), m);
        fw("Prism on the triangle u, v: " FRA("1", "2") " of it = " R0, sm(c_div(m, c_int(2))));
        fa(plab("Triangular prism="), fletter(m, -1) >= 0 ? "|" R0 "|" : R0, sm(c_div(m, c_int(2))));
        fw("Tetrahedron with edges u, v, w: " FRA("1", "6") " of it = " R0, sm(c_div(m, c_int(6))));
        fa(plab("Tetrahedron="), fletter(m, -1) >= 0 ? "|" R0 "|" : R0, sm(c_div(m, c_int(6))));
        fl("(corners given: first take one corner from each of the other three)");
    }
    next_part();
    head("The vector triple product");
    v3_t vw = v3_cross(v, w), t = v3_cross(u, vw);
    v3w("v\xa9w = ", vw);
    v3w("u\xa9(v\xa9w) = ", t);
    fw("Check: (u.w)v-(u.v)w, with u.w = " R0 ", u.v = " R1, v3_dot(u, w), v3_dot(u, v));
    fa(plab("u\xa9(v\xa9w)="), "(" R0 ", " R1 ", " R2 ")", t.v[0], t.v[1], t.v[2]);
    return !cas_error || fail("Math ERROR", NULL, 3);
}

/* the plane that two lines are in: a point of it, two directions (the second by its name) */
static void lines_plane(v3_t p, v3_t d1, char const *how, v3_t e)
{
    v3_t n = v3_cross(d1, e);
    int64_t g = 0, x;
    char b[40];
    if(cas_error || v3_zero(n)) { cas_error = 0; return; }
    head("The plane they are both in");
    snprintf(b, sizeof b, "Normal d" S1 "\xa9%s = ", how);
    v3w(b, n);
    bool whole = true;
    for(int i = 0; i < 3; i++) { if(c_integer(n.v[i], &x)) g = gcd64(g, x); else whole = false; }
    if(whole && fval(n.v[0]) <= 0 && (fval(n.v[0]) < 0 || fval(n.v[1]) < 0 || (c_is(n.v[1], 0) && fval(n.v[2]) < 0))) g = -g;
    if(whole && g && g != 1) { for(int i = 0; i < 3; i++) n.v[i] = sm(c_div(n.v[i], c_int(g))); v3w("The same direction: n = ", n); }
    cx k = v3_dot(p, n), l = c_int(0);
    for(int i = 0; i < 3; i++) l = c_add(l, c_mul(n.v[i], c_sym(i == 0 ? S_X : i == 1 ? SY : SZ)));
    if(whole) {                             /* in the order x, y, z */
        char t[80];
        int j = 0;
        t[0] = 0;
        for(int i = 0; i < 3; i++) {
            int q = (int)fval(n.v[i]);
            if(!q) continue;
            j += snprintf(t + j, sizeof t - j, "%s", q < 0 ? "-" : j ? "+" : "");
            if(q != 1 && q != -1) j += snprintf(t + j, sizeof t - j, "%d", q < 0 ? -q : q);
            j += snprintf(t + j, sizeof t - j, "%c", "xyz"[i]);
        }
        char u[120];
        snprintf(u, sizeof u, "r.n = A" S1 ".n: %s = " R0, t); fw(u, k);
        snprintf(u, sizeof u, "%s = " R0, t); fa(plab("Plane of both "), u, k);
    }
    else { fw("r.n = A" S1 ".n: " R0 " = " R1, sm(l), k); fa(plab("Plane of both "), R0 " = " R1, sm(l), k); }
    cas_error = 0;
    next_part();
}

//--- Direction cosines ---------------------------------------------------------------------

/* 0 a vector, 1..3 the angles with the axes (degrees, or with pi) */
static bool t_fdir(A)
{
    static char const *const ax[3] = { "x", "y", "z" }, *const lm[3] = { "l", "m", "n" };
    bool ok = true;
    char t[120];
    if(a[0][0]) {
        v3_t v;
        if(a[1][0] || a[2][0] || a[3][0]) return fail("Syntax ERROR", "The vector or the angles,\nnot both", 1);
        if(!v3_read(a[0], (int)strlen(a[0]), &v)) return fail("Syntax ERROR", "(2,-1,3) or 2i-j+3k", 0);
        cx L = v3_len(v);
        if(cas_error || c_is(L, 0)) return fail("Math ERROR", "The vector is 0", 0);
        head("Direction cosines");
        v3w("v = ", v);
        fw("|v| = " R0, L);
        cx c[3];
        for(int i = 0; i < 3; i++) { c[i] = sm(c_div(v.v[i], L)); snprintf(t, sizeof t, "%s = cos(angle with the %s-axis) = " FRA(R0, R1) " = " R2, lm[i], ax[i]); fw(t, v.v[i], L, c[i]); }
        fa(plab("Cosines "), "(" R0 ", " R1 ", " R2 ")", c[0], c[1], c[2]);
        fl("(l" SQ "+m" SQ "+n" SQ " = 1)");
        next_part();
        head("The angles");
        for(int i = 0; i < 3; i++) {
            double q = fval(c[i]);
            if(!isfinite(q)) continue;
            q = round(acos(fmax(-1, fmin(1, q))) * 180 / M_PI * 1e8) / 1e8;
            snprintf(t, sizeof t, "With the %s-axis: %s" DEG, ax[i], dtx(q)); fl(t);
            snprintf(t, sizeof t, "%s-axis: %s" DEG, ax[i], dtx(round(q * 100) / 100)); answer_text(i ? t : plab(t));
        }
        return !cas_error || fail("Math ERROR", NULL, 0);
    }
    cx c[3], sum = c_int(0);
    int no = -1, n = 0;
    head("The cosines of the angles");
    for(int i = 0; i < 3; i++) {
        c[i] = 0;
        if(!a[i + 1][0]) { no = i; continue; }
        cx e = fparse(a[i + 1], i + 1, &ok, false);
        if(!ok) return false;
        double d = fval(e);
        bool rad = !c_free_of(e, S_PI);
        if(!isfinite(d) || d < 0 || d > (rad ? M_PI : 180) + 1e-9) return fail("Range ERROR", "An angle from 0 to 180 degrees\n(or with \xe6\x4f)", i + 1);
        c[i] = sm(c_fn(F_COS, rad ? e : c_div(c_mul(e, Pi()), c_int(180))));
        if(cas_error || (c_type(c[i]) == C_FN)) { cas_error = 0; c[i] = c_flt(cos(rad ? d : d * M_PI / 180)); }
        snprintf(t, sizeof t, "%s = cos(" R0 "%s) = " R1, lm[i], rad ? "" : DEG);
        fw(t, e, c[i]);
        sum = sm(cas_expand(c_add(sum, c_powi(c[i], 2))));
        n++;
    }
    if(n < 2) return fail("Missing Value", "A vector, or two of the angles", 0);
    double s = fval(sum);
    next_part();
    if(n == 3) {
        head("Check: l" SQ "+m" SQ "+n" SQ " = 1");
        fw("l" SQ "+m" SQ "+n" SQ " = " R0, sum);
        if(fabs(s - 1) > 1e-3) { fl("Not 1: no line makes these three angles"); answer_text(plab("No such line")); return true; }
        fa(plab("Direction "), "(" R0 ", " R1 ", " R2 ")", c[0], c[1], c[2]);
        return !cas_error;
    }
    head("The third from l" SQ "+m" SQ "+n" SQ " = 1");
    cx q = sm(cas_expand(c_sub(c_int(1), sum)));
    snprintf(t, sizeof t, "%s" SQ " = 1-(" R0 ") = " R1, lm[no]);
    fw(t, sum, q);
    double qv = fval(q);
    if(qv < -1e-9) { fl("Less than 0: no line makes these two angles"); answer_text(plab("No such line")); return true; }
    cx r = fabs(qv) < 1e-9 ? c_int(0) : sm(c_sqrt(q));
    bool z = c_is(r, 0);
    snprintf(t, sizeof t, z ? "%s = " R0 : "%s = \xe5\xbe" R0, lm[no]);
    fw(t, r);
    double an_ = round(acos(fval(r)) * 180 / M_PI * 1e8) / 1e8;
    snprintf(t, sizeof t, z ? "Angle with the %s-axis: %s" DEG : "Angle with the %s-axis: %s" DEG " or %s" DEG, ax[no], dtx(an_), dtx(180 - an_)); fl(t);
    snprintf(t, sizeof t, z ? "%s-axis: %s" DEG : "%s-axis: %s" DEG " or %s" DEG, ax[no], dtx(round(an_ * 100) / 100), dtx(round((180 - an_) * 100) / 100)); answer_text(plab(t));
    next_part();
    head("The unit vectors that way");
    for(int k = 0; k < (z ? 1 : 2); k++) {
        c[no] = k ? sm(c_neg(r)) : r;
        fw("(" R0 ", " R1 ", " R2 ")", c[0], c[1], c[2]);
        fa(k ? "" : plab("Direction "), "(" R0 ", " R1 ", " R2 ")", c[0], c[1], c[2]);
    }
    fl("A vector of length k that way: k times it");
    return !cas_error || fail("Math ERROR", NULL, 1);
}

/* u x v = 0 with letters in several places: u = 0, v = 0, or one a multiple of the other */
static bool cross_zero(v3_t u, v3_t v)
{
    cx K = c_sym(10), K0 = c_int(0), kv = 0;
    int l[3];
    v3_t at;
    for(int i = 0; i < 3; i++) {            /* one letter to a place */
        int p = fletter(u.v[i], -1), q = fletter(v.v[i], -1);
        l[i] = p >= 0 ? p : q;
        if((p >= 0 && q >= 0 && p != q) || (p >= 0 && fletter(u.v[i], p) >= 0) || (q >= 0 && fletter(v.v[i], q) >= 0) || l[i] == 10) return fail("Math ERROR", "One other letter in a place,\nand not K", 0);
        for(int j = 0; j < i; j++) if(l[i] >= 0 && l[i] == l[j]) return fail("Math ERROR", "One letter in two places:\nnot found", 0);
    }
    head("When a vector product is 0");
    fl("u\xa9v = 0 when u = 0, when v = 0, or when one is a multiple of the other (parallel)");
    char t[80];
    for(int w = 0; w < 2; w++) {
        v3_t const *z = w ? &v : &u;
        bool can = true;
        for(int i = 0; i < 3; i++) {
            at.v[i] = 0;
            if(c_is(z->v[i], 0)) continue;
            if(fletter(z->v[i], -1) < 0 || !(at.v[i] = lin1(z->v[i], l[i]))) can = false;
        }
        next_part();
        head(w ? "v = 0" : "u = 0");
        if(!can) { fl(w ? "v has a number that is not 0: it can't be 0" : "u has a number that is not 0: it can't be 0"); continue; }
        bool first = true;
        for(int i = 0; i < 3; i++) if(at.v[i]) { fw(R0 " = 0: " R1 " = " R2, z->v[i], c_sym(l[i]), at.v[i]); fa(first ? plab(w ? "v=0: " : "u=0: ") : "", R0 " = " R1, c_sym(l[i]), at.v[i]); first = false; }
        for(int i = 0; i < 3; i++) if(!at.v[i] && l[i] >= 0) { snprintf(t, sizeof t, "(%c: any number)", 'a' + l[i]); fl(t); }
    }
    next_part();
    head("One a multiple of the other");
    fl("v = ku, a place at a time:");
    for(int i = 0; i < 3; i++) if(l[i] < 0 && !c_is(u.v[i], 0)) { cx k = sm(c_div(v.v[i], u.v[i])); if(kv && !same(k, kv)) { fl("Two places need different multiples: never"); return !cas_error; } kv = k; fw(R0 " = k(" R1 "), so k = " R2, v.v[i], u.v[i], k); }
        else if(l[i] < 0 && !c_is(v.v[i], 0)) { fw(R0 " = k\xa9" "0: never", v.v[i]); return !cas_error; }
    bool first = true;
    for(int i = 0; i < 3; i++) if(l[i] >= 0) {
        cx e = lin1(cas_expand(c_sub(v.v[i], c_mul(kv ? kv : K, u.v[i]))), l[i]);
        at.v[i] = 0;
        if(!e || cas_error) { cas_error = 0; continue; }
        cx tg = cas_together(e);
        if(tg && !cas_error) e = tg;
        cas_error = 0;
        at.v[i] = e;
        snprintf(t, sizeof t, "\x06" "0 = %s(\x06" "1): \x06" "2 = \x06" "3", kv ? "\x06" "4" : "k");
        fw(t, v.v[i], u.v[i], c_sym(l[i]), e, kv ? kv : K0);
        fa(first ? plab(kv ? "Parallel: " : "Or, any k: ") : "", R0 " = " R1, c_sym(l[i]), e);
        first = false;
    }
    if(!kv) {                               /* the multiples that make every letter a whole number */
        next_part();
        head("Whole numbers only");
        int n = 0;
        for(int k = -60; k <= 60 && n < 12; k++) {
            int64_t z[3];
            bool ok = k != 0;
            for(int i = 0; i < 3 && ok; i++) if(at.v[i]) { double x = lev(at.v[i], 10, k); ok = isfinite(x) && fabs(x - round(x)) < 1e-9 && fabs(x) < 1e6; z[i] = ok ? llround(x) : 0; }
            if(!ok) continue;
            int m = snprintf(t, sizeof t, "k=%d: ", k);
            for(int i = 0, c = 0; i < 3; i++) if(at.v[i]) m += snprintf(t + m, sizeof t - m, "%s%c=%d", c++ ? ", " : "", 'a' + l[i], (int)z[i]);
            fl(t); answer_text(n++ ? t : plab(t));
        }
        fl(n ? "(k a whole number from -60 to 60)" : "None with k a whole number");
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- A conic from two of its numbers --------------------------------------------------------

/* 0 the curve, 1 a, 2 b, 3 e, 4 a focus's x, 5 a directrix's x, 6 an asymptote's slope */
static bool t_fcnb(A, uint8_t const *ch)
{
    enum { cA = 1, cB, cE, cF, cD, cM };
    int w = ch[0] < 3 ? ch[0] : 0, n = 0;
    cx v[7] = { 0 }, one = c_int(1), a2[2] = { 0 }, e2[2] = { 0 }, X = c_sym(S_X), Y = c_sym(SY);
    bool ok = true;
    for(int i = 1; i < 7; i++) {
        if(!a[i][0]) continue;
        v[i] = fparse(a[i], i, &ok, false);
        if(!ok) return false;
        double d = fval(v[i]);
        if(!isfinite(d) || d == 0) return fail("Range ERROR", "A number, not 0", i);
        if(d < 0 && (w < 2 || i < cF)) v[i] = sm(c_neg(v[i]));
        n++;
    }
    if(w == 2) {                            /* y^2 = 4ax */
        if(v[cB] || v[cE] || v[cM] || n != 1) return fail("Missing Value", "Parabola: only a, or the focus,\nor the directrix", 1);
        cx p = v[cA] ? v[cA] : v[cF] ? v[cF] : sm(c_neg(v[cD]));
        head("The parabola y" SQ " = 4ax");
        fl("Focus (a, 0), directrix x = -a, e = 1");
        fw("a = " R0 ", so y" SQ " = " R1, p, sm(c_mul(c_mul(c_int(4), p), X)));
        fa(plab(""), "y" SQ " = " R0, sm(c_mul(c_mul(c_int(4), p), X)));
        fa("", "Focus (" R0 ", 0)", p); fa("", "Directrix x = " R0, sm(c_neg(p)));
        fl("Any point: (at" SQ ", 2at)");
        return !cas_error;
    }
    if(n != 2) return fail("Missing Value", n < 2 ? "Two of a, b, e, the focus,\nthe directrix, the asymptote" : "Two of them only", 1);
    if(!w && v[cM]) return fail("Math ERROR", "An ellipse has no asymptotes", cM);
    if(v[cE] && (w ? fval(v[cE]) <= 1 : fval(v[cE]) >= 1)) return fail("Range ERROR", w ? "A hyperbola has e more than 1" : "An ellipse has e less than 1", cE);
    #define SQR(z) sm(cas_expand(c_powi(z, 2)))
    #define EB(E) sm(w ? c_sub(E, one) : c_sub(one, E))         /* b^2/a^2 */
    char const *rel = w ? "b" SQ " = a" SQ "(e" SQ "-1)" : "b" SQ " = a" SQ "(1-e" SQ ")";
    head(w ? "Hyperbola: what is known" : "Ellipse: what is known");
    fl(rel);
    fl(w ? "Foci (\xe5\xbe" "ae, 0), directrices x = \xe5\xbe" "a\xb9" "e, asymptotes y = \xe5\xbe(b\xb9" "a)x" : "Foci (\xe5\xbe" "ae, 0), directrices x = \xe5\xbe" "a\xb9" "e");
    if(v[cF]) fw("ae = " R0, v[cF]);
    if(v[cD]) fw(FRA("a", "e") " = " R0, v[cD]);
    if(v[cM]) fw(FRA("b", "a") " = " R0, v[cM]);
    next_part();
    head("Find a and b");
    if(v[cF] && v[cD]) { a2[0] = sm(c_mul(v[cF], v[cD])); e2[0] = sm(c_div(v[cF], v[cD])); fw("ae\xa9" FRA("a", "e") " = a" SQ " = " R0, a2[0]); fw("e" SQ " = " R0, e2[0]); }
    else if(v[cA]) {
        a2[0] = SQR(v[cA]);
        if(v[cB]) { cx q = sm(c_div(SQR(v[cB]), a2[0])); e2[0] = sm(w ? c_add(one, q) : c_sub(one, q)); fw(w ? "e" SQ " = 1+" FRA("b" SQ, "a" SQ) " = " R0 : "e" SQ " = 1-" FRA("b" SQ, "a" SQ) " = " R0, e2[0]); }
        else if(v[cE]) e2[0] = SQR(v[cE]);
        else if(v[cF]) { cx e = sm(c_div(v[cF], v[cA])); fw("e = " R0, e); e2[0] = SQR(e); }
        else if(v[cD]) { cx e = sm(c_div(v[cA], v[cD])); fw("e = " R0, e); e2[0] = SQR(e); }
        else { e2[0] = sm(c_add(one, SQR(v[cM]))); fw("b = " R0, sm(c_mul(v[cA], v[cM]))); }
    }
    else if(v[cM]) {                        /* b = am: e^2 = 1+m^2 */
        if(v[cE]) return fail("Math ERROR", "e and the asymptotes say the\nsame: one more length needed", cE);
        e2[0] = sm(c_add(one, SQR(v[cM])));
        fw("b = ma, so e" SQ " = 1+m" SQ " = " R0, e2[0]);
        a2[0] = v[cB] ? sm(c_div(SQR(v[cB]), SQR(v[cM]))) : v[cF] ? sm(c_div(SQR(v[cF]), e2[0])) : sm(c_mul(SQR(v[cD]), e2[0]));
        fw("a" SQ " = " R0, a2[0]);
    }
    else if(v[cE]) {
        e2[0] = SQR(v[cE]);
        a2[0] = v[cB] ? sm(c_div(SQR(v[cB]), EB(e2[0]))) : v[cF] ? sm(c_div(SQR(v[cF]), e2[0])) : sm(c_mul(SQR(v[cD]), e2[0]));
        fw(v[cB] ? (w ? "a" SQ " = " FRA("b" SQ, "e" SQ "-1") " = " R0 : "a" SQ " = " FRA("b" SQ, "1-e" SQ) " = " R0) : "a" SQ " = " R0, a2[0]);
    }
    else if(v[cF]) {                        /* b and ae */
        a2[0] = sm(w ? c_sub(SQR(v[cF]), SQR(v[cB])) : c_add(SQR(v[cF]), SQR(v[cB])));
        fw(w ? "b" SQ " = (ae)" SQ "-a" SQ ", so a" SQ " = " R0 "-" R1 " = " R2 : "b" SQ " = a" SQ "-(ae)" SQ ", so a" SQ " = " R0 "+" R1 " = " R2, SQR(v[cF]), SQR(v[cB]), a2[0]);
        if(!(fval(a2[0]) > 0)) return fail("Math ERROR", "The focus is too near for this b", cF);
        e2[0] = sm(c_div(SQR(v[cF]), a2[0]));
    }
    else {                                  /* b and a/e = d: b^2 = d^2 E |1-E|, E = e^2 */
        cx d2 = SQR(v[cD]), b2 = SQR(v[cB]), q = sm(c_div(b2, d2)), D = sm(w ? c_add(one, c_mul(c_int(4), q)) : c_sub(one, c_mul(c_int(4), q))), h = c_rat(1, 2);
        fw(w ? "a = e\xa9" R0 ": " R1 " = " R2 "e" SQ "(e" SQ "-1)" : "a = e\xa9" R0 ": " R1 " = " R2 "e" SQ "(1-e" SQ ")", v[cD], b2, d2);
        if(fval(D) < -1e-12) return fail("Math ERROR", "No ellipse has these two", cD);
        cx rt = sm(c_sqrt(D));
        e2[0] = sm(c_mul(h, c_add(one, rt)));
        if(!w && !c_is(D, 0)) e2[1] = sm(c_mul(h, c_sub(one, rt)));
        fw(e2[1] ? "e" SQ " = " R0 " or " R1 : "e" SQ " = " R0, e2[0], e2[1]);
        for(int i = 0; i < 2; i++) if(e2[i]) a2[i] = sm(cas_expand(c_mul(d2, e2[i])));
    }
    for(int i = 0; i < 2 && e2[i] && !cas_error; i++) {
        cx b2 = sm(cas_expand(c_mul(a2[i], EB(e2[i])))), e = sm(c_sqrt(e2[i])), A_ = sm(c_sqrt(a2[i])), B_ = sm(c_sqrt(b2));
        if(!(fval(b2) > 0)) return fail("Math ERROR", w ? "e must be more than 1" : "e must be less than 1", v[cE] ? cE : cF);
        char const *eq = w ? FRA("x" SQ, R0) "-" FRA("y" SQ, R1) " = 1" : FRA("x" SQ, R0) "+" FRA("y" SQ, R1) " = 1";
        fw("a = " R0 ", e = " R1 ", so b" SQ " = " R2, A_, e, b2);
        next_part();
        head("The curve");
        fw(eq, a2[i], b2);
        fa(plab(""), eq, a2[i], b2);
        fa("", "a = " R0 ", b = " R1, A_, B_);
        fa("", "e = " R0, e);
        cx f = sm(c_mul(A_, e)), d = sm(c_div(A_, e));
        fw("Foci (\xe5\xbe" R0 ", 0)", f); fa("", "Foci (\xe5\xbe" R0 ", 0)", f);
        fw("Directrices x = \xe5\xbe" R0, d); fa("", "x = \xe5\xbe" R0, d);
        if(w) { cx m = sm(c_div(B_, A_)); fw("Asymptotes y = \xe5\xbe" R0, sm(c_mul(m, X))); fa("", "Asymptotes y = \xe5\xbe" R0, sm(c_mul(m, X))); }
        fl(w ? "Any point: (a sec " THETA ", b tan " THETA ") or (a cosh t, b sinh t)" : "Any point: (a cos " THETA ", b sin " THETA ")");
    }
    (void)Y;
    #undef SQR
    #undef EB
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Conics --------------------------------------------------------------------------------

/* foci, directrices and eccentricity */
static void con_foci(conic_t const *C)
{
    cx a2 = 0, b2 = 0, e, f, d;
    double p = C->kind == 1 ? lev(C->p, -1, 0) : 1, q = C->kind == 1 ? lev(C->q, -1, 0) : 1;
    bool up = false;
    if(!C->kind || cas_error) return;
    if(C->kind == 1 && p > 0 && q > 0 && (fabs(p - q) < 1e-9 * p || fletter(C->p, -1) >= 0 || fletter(C->q, -1) >= 0)) return;
    head("Eccentricity, foci, directrices");
    if(C->kind >= 3) {
        up = C->kind == 4;
        f = sm(c_div(C->p, c_int(4)));
        fw(up ? "(x-h)" SQ " = 4a(y-k): 4a = " R0 ", a = " R1 : "(y-k)" SQ " = 4a(x-h): 4a = " R0 ", a = " R1, C->p, f);
        cx fx = up ? C->h : sm(c_add(C->h, f)), fy = up ? sm(c_add(C->k, f)) : C->k;
        d = up ? sm(c_sub(C->k, f)) : sm(c_sub(C->h, f));
        fl("a from the vertex to the focus, and as far back to the directrix; e = 1");
        fw("Focus (" R0 ", " R1 ")", fx, fy);
        fa(plab(""), "Focus (" R0 ", " R1 ")", fx, fy);
        fw(up ? "Directrix y = " R0 : "Directrix x = " R0, d);
        fa(plab(""), up ? "Directrix y = " R0 : "Directrix x = " R0, d);
        next_part();
        return;
    }
    if(C->kind == 2) {
        cx r2 = c_sqrt(c_int(2)), c2 = C->p;
        bool neg = lev(c2, -1, 0) < 0;
        cx c = pos_roots(sm(c_sqrt(sm(neg ? c_neg(c2) : c2)))), g = sm(c_mul(r2, c));
        fl("Rectangular: e = " "\x86" "2");
        fa(plab(""), "e = " R0, r2);
        fw("c" SQ " = " R0 ", foci at a distance 2c from the centre", sm(neg ? c_neg(c2) : c2));
        for(int k = 1; k >= -1; k -= 2) { cx x = sm(c_add(C->h, c_mul(c_int(k), g))), y = sm(c_add(C->k, c_mul(c_int(neg ? -k : k), g))); fw("(" R0 ", " R1 ")", x, y); fa(plab(""), "Focus (" R0 ", " R1 ")", x, y); }
        for(int k = 1; k >= -1; k -= 2) { cx s = sm(cas_expand(c_add(c_add(C->h, neg ? c_neg(C->k) : C->k), c_mul(c_int(k), g)))); fa(plab(""), neg ? "Directrix x-y = " R0 : "Directrix x+y = " R0, s); }
        next_part();
        return;
    }
    if(p > 0 && q > 0) { up = q > p; a2 = up ? C->q : C->p; b2 = up ? C->p : C->q; }
    else { up = p < 0; a2 = up ? C->q : C->p; b2 = sm(c_neg(up ? C->p : C->q)); }
    bool el = p > 0 && q > 0;
    cx a_ = pos_roots(sm(c_sqrt(a2)));
    fw(el ? "a" SQ " = " R0 " (the greater), b" SQ " = " R1 : "a" SQ " = " R0 " (the positive one), b" SQ " = " R1, a2, b2);
    e = shortest(pos_roots(sm(c_sqrt(sm(cas_together(el ? c_sub(c_int(1), c_div(b2, a2)) : c_add(c_int(1), c_div(b2, a2))))))));
    fw(el ? "b" SQ " = a" SQ "(1-e" SQ "): e = " RT("1-" FRA("b" SQ, "a" SQ)) " = " R0 : "b" SQ " = a" SQ "(e" SQ "-1): e = " RT("1+" FRA("b" SQ, "a" SQ)) " = " R0, e);
    f = shortest(pos_roots(sm(c_mul(a_, e)))); d = shortest(pos_roots(sm(c_div(a_, e))));
    if(cas_error) { cas_error = 0; return; }
    S->value(plab("e="), e);
    fw("ae = " R0 ", a\xb9" "e = " R1, f, d);
    for(int k = 1; k >= -1; k -= 2) { cx g = c_mul(c_int(k), f), x = up ? C->h : sm(c_add(C->h, g)), y = up ? sm(c_add(C->k, g)) : C->k; fw("Focus: ae from the centre, (" R0 ", " R1 ")", x, y); fa(plab(""), "Focus (" R0 ", " R1 ")", x, y); }
    for(int k = 1; k >= -1; k -= 2) { cx x = sm(c_add(up ? C->k : C->h, c_mul(c_int(k), d))); fw(up ? "Directrix: y = " R0 : "Directrix: x = " R0, x); fa(plab(""), up ? "Directrix y = " R0 : "Directrix x = " R0, x); }
    fl(el ? "The distances from a point on it to the foci add up to 2a" : "The distances from a point on it to the foci differ by 2a");
    next_part();
}
/* p x + q y = r without fractions and common factors, as an equation */
static bool con_even(cx e, int64_t k)
{
    int n = c_type(e) == C_ADD ? c_n(e) : 1;
    for(int i = 0; i < n; i++) {
        cx t = c_type(e) == C_ADD ? c_arg(e, i) : e;
        int64_t v;
        if(c_type(t) == C_MUL) t = c_arg(t, 0);
        if(c_type(t) != C_NUM) { if(k > 1) return false; continue; }
        if(!c_integer(t, &v) || v % k) return false;
    }
    return true;
}
static cx con_line(cx p, cx q, cx r, cx *rhs)
{
    cx X = c_sym(S_X), Y = c_sym(SY), z = c_int(0);
    p = cas_simplify_more(p); q = cas_simplify_more(q); r = cas_simplify_more(r);
    cx e = cas_expand(cas_top(cas_together(c_sub(c_add(c_mul(p, X), c_mul(q, Y)), r))));
    for(int l = 0; l < 28 && !cas_error; l++) if(l != S_X && l != SY && l != S_THETA && !c_free_of(e, l)) for(int i = 0; i < 6 && zero_e(cas_subst(e, l, z)); i++) e = cas_expand(c_div(e, c_sym(l)));
    static uint8_t const pr[] = { 2, 3, 5, 7, 11, 13 };
    if(cas_error) return 0;
    cx k = cas_simplify_more(cas_subst(cas_subst(e, S_X, z), SY, z)), cp = cas_simplify_more(cas_diff(e, S_X)), cq = cas_simplify_more(cas_diff(e, SY));
    e = cas_expand(c_add(c_add(c_mul(cp, X), c_mul(cq, Y)), k));
    for(int i = 2; i <= 720 && !cas_error && !con_even(e, 1); i++) { cx w = cas_expand(c_mul(e, c_int(i))); if(con_even(w, 1)) e = w; }
    for(int i = 0; i < 6 && !cas_error; i++) while(con_even(e, pr[i])) e = sm(cas_expand(c_div(e, c_int(pr[i]))));
    if(cas_error) return 0;
    k = sm(cas_subst(cas_subst(e, S_X, z), SY, z));
    cx l = sm(cas_expand(c_sub(e, k))), c1 = sm(cas_diff(l, S_X));
    if(c_is(c1, 0)) c1 = sm(cas_diff(l, SY));
    if(c_type(c1) == C_MUL) c1 = c_arg(c1, 0);
    if(c_type(c1) == C_NUM && fval(c1) < 0) l = sm(cas_expand(c_neg(l))); else k = sm(cas_expand(c_neg(k)));
    *rhs = shortest(cas_simplify_more(k));
    return l;
}
/* the tangent and the normal at a point, numbers or with a letter */
static bool con_tangent(A, cx e, int f)
{
    char s[210];
    v3_t t;
    snprintf(s, sizeof s, "%s", a[f]);
    char *q = strrchr(s, ')');
    int depth = 0;
    if(s[0] == '(' && q && !q[1]) for(char *c = s; c < q; c++) { depth += *c == '('; depth -= *c == ')'; }
    if(depth == 1) *q = 0; else if(strlen(s) < 200) { memmove(s + 1, s, strlen(s) + 1); s[0] = '('; }
    if(strlen(s) > 200) return fail("Syntax ERROR", "The point, e.g. (4,3)", f);
    strcat(s, ",0)");
    if(!v3_read(s, (int)strlen(s), &t)) return fail("Syntax ERROR", "The point, e.g. (4,3) or\n(5cos T,3sin T)", f);
    cx x0 = t.v[0], y0 = t.v[1], z = c_int(0);
    if(!zero_e(cas_simplify_more(cas_subst(cas_subst(e, S_X, x0), SY, y0)))) {
        double r = lev(cas_subst(cas_subst(e, S_X, x0), SY, y0), -1, 0);
        if(cas_error || !(fabs(r) < 1e-9)) return fail("Math ERROR", "That point isn't on the curve", f);
    }
    cas_error = 0;
    cx Fx = cas_diff(e, S_X), Fy = cas_diff(e, SY);
    head("The gradient at the point");
    int l = !c_free_of(x0, S_THETA) || !c_free_of(y0, S_THETA) ? S_THETA : !c_free_of(x0, ST_) || !c_free_of(y0, ST_) ? ST_ : fletter(y0, -1);
    if(l >= 0 && l != S_THETA && c_free_of(x0, l)) l = -1;
    cx gx = sm(cas_subst(cas_subst(Fx, S_X, x0), SY, y0)), gy = sm(cas_subst(cas_subst(Fy, S_X, x0), SY, y0)), m = 0;
    if(l >= 0) {
        cx dx = sm(cas_diff(x0, l)), dy = sm(cas_diff(y0, l));
        char b[80];
        snprintf(b, sizeof b, "dx/d%s = " R0 ", dy/d%s = " R1, l == S_THETA ? THETA : l == ST_ ? "t" : "p", l == S_THETA ? THETA : l == ST_ ? "t" : "p");
        fw(b, dx, dy);
        if(!zero_e(dx)) { m = shortest(cas_simplify_more(c_div(dy, dx))); fw("dy/dx = " FRA(R0, R1) " = " R2, dy, dx, m); }
    }
    else {
        fl("Differentiate each term with respect to x:");
        fw(R0 "+(" R1 ")" FRA("dy", "dx") " = 0", sm(Fx), sm(Fy));
        if(!zero_e(gy)) { m = shortest(sm(c_neg(c_div(gx, gy)))); fw("At (" R0 ", " R1 "): dy/dx = " R2, x0, y0, m); }
    }
    if(cas_error) return fail("Math ERROR", NULL, f);
    if(!m) fl("Not defined: the tangent is straight up");
    for(int k = 0; k < 2; k++) {
        cx p = k ? gy : gx, r = k ? sm(c_neg(gx)) : gy, c = sm(cas_expand(c_add(c_mul(p, x0), c_mul(r, y0)))), R, L;
        next_part();
        head(k ? "The normal" : "The tangent");
        if(k && m) { if(c_is(m, 0)) fl("At right angles to a level tangent: straight up"); else fw("Its gradient: -1\xb9(" R0 ") = " R1, m, shortest(cas_simplify_more(c_neg(c_pow(m, c_int(-1)))))); }
        cx g = k ? m && !c_is(m, 0) ? shortest(cas_simplify_more(c_neg(c_pow(m, c_int(-1))))) : m ? 0 : z : m;
        if(g) fw("y-(" R0 ") = " R1 "(x-(" R2 "))", y0, g, x0);
        L = con_line(p, r, c, &R);
        if(!L || cas_error) return fail("Math ERROR", NULL, f);
        fw(R0 " = " R1, L, R);
        fa(plab(k ? "Normal: " : "Tangent: "), R0 " = " R1, L, R);
        cx px = cas_diff(L, S_X), py = cas_diff(L, SY);
        if(!zero_e(px) && !zero_e(py)) {
            cx ax = shortest(cas_simplify_more(c_div(R, px))), ay = shortest(cas_simplify_more(c_div(R, py)));
            fw("It cuts the axes at (" R0 ", 0) and (0, " R1 ")", ax, ay);
            fa("     ", "Axes: (" R0 ", 0), (0, " R1 ")", ax, ay);
        }
        cas_error = 0;
    }
    return true;
}

//--- y'' by differences --------------------------------------------------------------------

/* y''=F(x,y,dy/dx) linear in dy/dx (D): from y0 and either dy/dx there or y1 */
static bool eul_second(A)
{
    bool ok = true;
    cx f = fparse(a[1], 1, &ok, false);
    double x, y, h, X1, d0 = 0, y1 = 0;
    if(!ok) return false;
    if(!value_of(a[2], &x, 2, "A number") || !value_of(a[3], &y, 3, "A number") || !value_of(a[4], &h, 4, "A number") || !value_of(a[5], &X1, 5, "A number")) return false;
    if(!a[6][0] && !a[7][0]) return fail("Missing Value", "dy/dx at the start, or the next y", 6);
    if(a[6][0] && !value_of(a[6], &d0, 6, "A number")) return false;
    if(a[7][0] && !value_of(a[7], &y1, 7, "A number")) return false;
    int SD = 'D' - 'A';
    cx P = sm(cas_diff(f, SD));
    if(cas_error || !c_free_of(P, SD)) return fail("Math ERROR", "dy/dx (D) to the power 1 only", 1);
    cx Q = sm(cas_expand(cas_subst(f, SD, c_int(0))));
    double k = (X1 - x) / h, v[S_COUNT];
    int n = (int)llround(k);
    if(!h || n < 1 || n > 30 || fabs(k - n) > 1e-6) return fail("Argument ERROR", "A whole number of steps h must\nreach that x (30 at most)", 5);
    for(int i = 0; i < S_COUNT; i++) v[i] = NAN;
    head("The approximations");
    fw(FRA("d" SQ "y", "dx" SQ) " \xe6\xb1 " FRA("y" S1 "-2y\xe5\xd0+y\xe5\xda", "h" SQ) ", " FRA("dy", "dx") " \xe6\xb1 " FRA("y" S1 "-y\xe5\xda", "2h"));
    fw("d" SQ "y/dx" SQ " = " R0 " (D is dy/dx)", f);
    if(!c_is(P, 0)) fw("= (" R0 ")D+" R1, P, Q);
    next_part();
    double yp = 0, yc = y;
    int i = 0;
    if(a[7][0]) {
        head("The first two values are given");
        flf("y\xe5\xd0 = %s, y" S1 " = %s", nv(y), nv(y1));
        yp = y; yc = y1; i = 1;
    }
    else {
        head("The first step");
        v[S_X] = x; v[SY] = y; v[SD] = d0;
        double F0 = cas_eval(f, v);
        if(!isfinite(F0)) return fail("Math ERROR", "No value there", 1);
        flf("At x = %s: d" SQ "y/dx" SQ " = %s", nv(x), nv(F0));
        flf("(y" S1 "-y\xe5\xda)\xb9%s = %s, so y\xe5\xda = y" S1 "-(%s)", nv(2 * h), nv(d0), nv(2 * h * d0));
        flf("(y" S1 "-2\xa9%s+y\xe5\xda)\xb9%s = %s", nv(y), nv(h * h), nv(F0));
        yc = y + h * d0 + h * h * F0 / 2; yp = y; i = 1;
        flf("2y" S1 " = %s, y" S1 " = %s", nv(2 * yc), nv(yc));
        anf(plab(""), "x=%s: y=%s", nv(x + h), nv(yc));
    }
    if(n > 1) { next_part(); head("The steps after it"); fl("Put both in at x\xe5\xde and take y\xe5\xde\xe5\xdb" S1 " out:"); }
    for(; i < n; i++) {
        double xr = x + i * h, p, q, ny;
        v[S_X] = xr; v[SY] = yc; v[SD] = NAN;
        p = cas_eval(P, v); q = cas_eval(Q, v);
        double co = 1 - p * h / 2, rh = 2 * yc - yp - p * h * yp / 2 + h * h * q;
        if(!isfinite(co) || !isfinite(rh) || fabs(co) < 1e-12) return fail("Math ERROR", "No value on the way", 1);
        ny = rh / co;
        if(p == 0) flf("x=%s: y%s = 2\xa9%s-(%s)+%s\xa9(%s) = %s", nv(xr), sub_n(i + 1), nv(yc), nv(yp), nv(h * h), nv(q), nv(ny));
        else { flf("x=%s: (y%s-2\xa9%s+%s)\xb9%s", nv(xr), sub_n(i + 1), nv(yc), nv(yp), nv(h * h)); flf("= (%s)(y%s-(%s))\xb9%s+(%s)", nv(p), sub_n(i + 1), nv(yp), nv(2 * h), nv(q)); flf("%s y%s = %s, y%s = %s", nv(co), sub_n(i + 1), nv(rh), sub_n(i + 1), nv(ny)); }
        yp = yc; yc = ny;
        anf(plab(""), "x=%s: y=%s", nv(xr + h), nv(yc));
    }
    char t[4][32];
    for(int j = 0; j < 4; j++) sig_txt(yc, 6 - j, t[j], 32);
    anf("", "%s (5 s.f.), %s (4 s.f.)", t[1], t[2]);
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- A symmetric matrix --------------------------------------------------------------------

/* unit eigenvectors at right angles: P orthogonal, P^T M P = D */
static void eig_orth(fm_t const *M, v3_t *v, cx const *lam, int n)
{
    for(int i = 0; i < n; i++) for(int j = 0; j < i; j++) if(!zero_e(c_sub(mat_at(M, i, j), mat_at(M, j, i)))) return;
    head("M is symmetric: P orthogonal");
    for(int k = 0; k < n; k++) for(int j = 0; j < k; j++) {
        cx d = v3_dot(v[k], v[j]);
        if(zero_e(d)) continue;
        if(!zero_e(c_sub(lam[k], lam[j]))) return;
        fw(LAM " = " R0 " twice: make the second one at right angles to the first", lam[k]);
        cx s = v3_dot(v[j], v[j]);          /* v_k-(v_k.v_j/|v_j|^2)v_j */
        for(int i = 0; i < 3; i++) v[k].v[i] = sm(cas_expand(c_sub(v[k].v[i], c_mul(c_div(d, s), v[j].v[i]))));
        v_tidy(&v[k]);
        fw("take away its part along the first: (" R0 ", " R1 ", " R2 ")", v[k].v[0], v[k].v[1], v[k].v[2]);
    }
    fl("Its eigenvectors are at right angles. Divide each by its length:");
    fm_t P = { { 0 }, n, n };
    for(int k = 0; k < n; k++) {
        cx L = v3_len(v[k]);
        fw(n == 3 ? "|(" R0 ", " R1 ", " R2 ")| = " R3 : "|(" R0 ", " R1 ")| = " R3, v[k].v[0], v[k].v[1], v[k].v[2], L);
        for(int i = 0; i < n; i++) P.m[i * n + k] = shortest(sm(c_div(v[k].v[i], L)));
    }
    mw("P = #", &P);
    ma(plab(""), "P = #", &P);
    fw("P" "\x04T\x03P = I, so P" INV1 " is P" "\x04T\x03: rows and columns swapped");
    fw("P" "\x04T\x03MP = D, the " LAM "s in the same order");
    answer_text("(P orthogonal, D as above)");
    next_part();
    cas_error = 0;
}
