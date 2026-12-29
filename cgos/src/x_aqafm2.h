/* V200AQAFM: AQA's Further Maths, second part (x_aqafm.h's helpers) */

//--- Rational functions --------------------------------------------------------------------

/* does y = f(x) reach this value: f(x)-v has a root (an asymptote's value may have none) */
static bool frat_at(cx f, cx v)
{
    cx g = cas_expand(cas_top(cas_together(c_sub(f, v))));
    bool r = !c_free_of(g, S_X);
    if(cas_error) { cas_error = 0; return true; }
    return r;
}

/* top and bottom as polynomials up to degree 2 (3 on top): their numbers; false: not that */
static bool rat_parts(cx f, cx *T, cx *B, cx *t, cx *b, int *dt, int *db)
{
    cx g = cas_together(f);
    if(!g || cas_error) { cas_error = 0; return false; }
    *T = cas_expand(cas_top(g)); *B = cas_expand(sm(c_div(cas_top(g), g)));
    *dt = cas_poly(*T, S_X, t, 3); *db = cas_poly(*B, S_X, b, 3);
    if(cas_error || *dt < 0 || *db < 1 || *db > 2) { cas_error = 0; return false; }
    for(int i = *dt + 1; i < 4; i++) t[i] = c_int(0);
    for(int i = *db + 1; i < 4; i++) b[i] = c_int(0);
    return true;
}
/* a quadratic's row, as it is written by hand: a sum in brackets, no 1x, minus signs taken out */
static void quad_row(cx c2, cx c1, cx c0, cx x)
{
    cx c[3] = { c2, c1, c0 }, r[6], u[3] = { c_powi(x, 2), x, c_int(1) };
    char b[90] = "";
    int n = 0, k = 0;
    for(int i = 0; i < 3; i++) {
        if(c_is(c[i], 0)) continue;
        cx m = c_neg(c[i]);
        bool sum = c_type(c[i]) == C_ADD, neg = !sum && (c_type(c[i]) == C_NUM ? lev(c[i], -1, 0) < 0 : c_type(c[i]) == C_MUL && c_type(c_arg(c[i], 0)) == C_NUM && lev(c_arg(c[i], 0), -1, 0) < 0);
        n += snprintf(b + n, sizeof b - n, "%s", neg ? "-" : k ? "+" : "");
        if(neg) c[i] = m;
        if(!c_is(c[i], 1) || i == 2) { n += snprintf(b + n, sizeof b - n, sum && i < 2 ? "(\x06%d)" : "\x06%d", k); r[k++] = c[i]; }
        if(i < 2) { n += snprintf(b + n, sizeof b - n, "\x06%d", k); r[k++] = u[i]; }
    }
    snprintf(b + n, sizeof b - n, " = 0");
    while(k < 6) r[k++] = c_int(0);
    fw(b, r[0], r[1], r[2], r[3], r[4], r[5]);
}
static bool t_frat(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), T, B, t[4], b[4], X = c_sym(S_X), Y = c_sym(SY);
    int dt, db;
    if(!ok) return false;
    if(!rat_parts(f, &T, &B, t, b, &dt, &db)) return fail("Math ERROR", "A fraction with x or x" SQ "\nbelow, e.g. (x+1)/(x" SQ "-4)", 0);
    if(fletter(f, S_X) >= 0) {              /* letters: their asymptotes, to put equal to the question's */
        head("Asymptotes");
        if(db == 1) { cx x1 = sm(c_div(c_neg(b[0]), b[1])); fw("Bottom 0: " R0 " = 0", B); fw("x = " R0, x1); fa(plab(""), "Asymptote x = " R0, x1); }
        else fw("Where the bottom is 0: " R0 " = 0", B);
        if(dt < db) { fl("For large x: y" TO_ "0"); fa(plab(""), "Asymptote y = 0"); }
        else if(dt == db) { cx k = sm(c_div(t[dt], b[db])); fw("For large x, y" TO_ FRA(R0, R1) " = " R2, t[dt], b[db], k); fa(plab(""), "Asymptote y = " R0, k); }
        fl("Put these equal to the ones in the question to find the letters");
        cx y0 = c_is(b[0], 0) ? 0 : sm(c_div(t[0], b[0]));
        if(y0) fw("(and it cuts the y-axis at " R0 ")", y0);
        return !cas_error || fail("Math ERROR", NULL, 0);
    }
    double x[4], bx[4];
    cx v[4], bv[4];
    int nb = roots_in(B, 0, 0, false, bv, bx, 4), nt = c_free_of(T, S_X) ? 0 : roots_in(T, 0, 0, false, v, x, 4);
    if(nb < 0) nb = 0;
    head("Where it cuts the axes");
    cx y0 = c_is(b[0], 0) ? 0 : sm(c_div(t[0], b[0]));
    if(y0) { fw("x = 0: y = " R0, y0); fa(plab(""), "y-axis: (0, " R0 ")", y0); } else fl("x = 0: the bottom is 0, so it does not cut the y-axis");
    if(nt > 0) for(int i = 0; i < nt; i++) { fw("y = 0: top 0, x = " R0, v[i]); fa(plab(""), "x-axis: (" R0 ", 0)", v[i]); }
    else fl("y = 0: the top is never 0, so it does not cut the x-axis");
    next_part();
    head("Asymptotes");
    for(int i = 0; i < nb; i++) { fw("Bottom 0: x = " R0, bv[i]); fa(plab(""), "Asymptote x = " R0, bv[i]); }
    if(!nb) { cx d = sm(c_sub(c_mul(b[1], b[1]), c_mul(c_int(4), c_mul(b[2], b[0])))); fw("Bottom: discriminant = " R0 ", negative, so it is never 0", d); }
    if(dt < db) { fl("For large x the bottom is far bigger: y" TO_ "0"); fa(plab(""), "Asymptote y = 0"); }
    else if(dt == db) {
        cx k = sm(c_div(t[dt], b[db]));
        fw("Divide top and bottom by " R0 ":", c_powi(X, db));
        if(c_is(b[db], 1)) fw("for large x, y" TO_ R0, k); else fw("for large x, y" TO_ FRA(R0, R1) " = " R2, t[dt], b[db], k);
        fa(plab(""), "Asymptote y = " R0, k);
    }
    else if(dt == db + 1) {
        cx q = cas_polydiv(T, B, S_X);
        if(!q || cas_error || c_type(q) != C_LIST) return fail("Math ERROR", NULL, 0);
        fw("Divide: y = " R0 "+" FRA(R1, R2), c_arg(q, 0), c_arg(q, 1), B);
        fl("For large x the fraction goes to 0: an oblique asymptote");
        fa(plab(""), "Asymptote y = " R0, c_arg(q, 0));
    }
    for(int i = 0; i < nb; i++) {
        double l = lev(f, S_X, bx[i] - 1e-5), r = lev(f, S_X, bx[i] + 1e-5);
        if(!isfinite(l) || !isfinite(r)) continue;
        fw(l > 0 ? "Just left of x = " R0 ": y goes up without limit" : "Just left of x = " R0 ": y goes down without limit", bv[i]);
        fw(r > 0 ? "Just right of it: y goes up without limit" : "Just right of it: y goes down without limit", bv[i]);
    }
    next_part();
    /* the values y can take: y B - T = 0 has real roots in x */
    if(dt <= 2 && (db == 2 || dt == 2)) {
        cx k[3];
        head("The values y can take");
        for(int i = 0; i < 3; i++) k[i] = cas_expand(c_sub(c_mul(Y, b[i]), t[i]));
        fw("y(" R0 ") = " R1 ", so", B, T);
        quad_row(k[2], k[1], k[0], X);
        fl("x is real, so its discriminant is 0 or more:");
        cx D = cas_expand(c_sub(c_mul(k[1], k[1]), c_mul(c_int(4), c_mul(k[2], k[0]))));
        fw("(" R0 ")" SQ "-4(" R1 ")(" R2 ") " GE " 0", k[1], k[2], k[0]);
        cx dy = cas_expand(cas_subst(D, SY, X)), pf = cas_factor(D);
        fw(R0 " " GE " 0", D);
        if(pf && !cas_error && c_type(pf) != C_ADD) fw(R0 " " GE " 0", pf);
        cas_error = 0;
        double yx[4];
        cx yv[4];
        int ny = c_free_of(dy, S_X) ? 0 : roots_in(dy, 0, 0, false, yv, yx, 4);
        if(ny < 0) return fail("Math ERROR", NULL, 0);
        if(!ny) {
            bool all = lev(dy, S_X, 0.3) >= 0;
            fl(all ? "always true: y can be any value" : "never true");
            fa(plab(""), "y can be any value");
        }
        else if(ny == 1) {
            bool up = lev(dy, S_X, yx[0] + 1) >= 0, down = lev(dy, S_X, yx[0] - 1) >= 0;
            if(up && down) fa(plab(""), "y can be any value");
            else {
                bool at = frat_at(f, yv[0]);
                if(!at) fw("(y = " R0 " is the asymptote: never reached)", yv[0]);
                char const *m = up ? at ? "y " GE " " R0 : "y > " R0 : at ? "y " LE " " R0 : "y < " R0;
                fw(m, yv[0]);
                fa(plab(""), m, yv[0]);
            }
        }
        else {
            bool mid = lev(dy, S_X, (yx[0] + yx[1]) / 2) >= 0;
            bool a0 = frat_at(f, yv[0]), a1 = frat_at(f, yv[1]);
            for(int i = 0; i < 2; i++) if(!(i ? a1 : a0)) fw("(y = " R0 " is the asymptote: never reached)", yv[i]);
            char m[60];
            snprintf(m, sizeof m, mid ? R0 " %s y %s " R1 : "y %s " R0 " or y %s " R1, a0 ? LE : "<", mid ? a1 ? LE : "<" : a1 ? GE : ">");
            fw(m, yv[0], yv[1]);
            fa(plab(""), m, yv[0], yv[1]);
            if(!mid) fw("No points between y = " R0 " and y = " R1, yv[0], yv[1]);
            /* (y = the horizontal asymptote is met only where its line is) */
        }
        if(ny > 0) {
            next_part();
            head("Stationary points, without calculus");
            fl("At an end of the range the two values of x are equal:");
            fw("x = -" FRA("b", "2a") " = -" FRA(R0, "2(" R1 ")"), k[1], k[2]);
            int shown = 0;
            for(int i = 0; i < ny; i++) {
                cx k2 = cas_subst(k[2], SY, yv[i]), k1 = cas_subst(k[1], SY, yv[i]);
                if(zero_e(k2)) continue;
                cx xs = shortest(cas_simplify_more(c_neg(c_div(k1, c_mul(c_int(2), k2)))));
                double chk = lev(f, S_X, fval(xs));
                if(!isfinite(chk) || fabs(chk - yx[i]) > 1e-6 * (1 + fabs(yx[i]))) continue;
                fw("y = " R0 ": x = " R1, yv[i], xs);
                fw("Stationary point (" R0 ", " R1 ")", xs, yv[i]);
                /* which one, from the curve each side (the range says the same); short, so the point is on the line */
                double h = 1e-3 * (1 + fabs(fval(xs))), d = lev(f, S_X, fval(xs) - h) + lev(f, S_X, fval(xs) + h) - 2 * yx[i];
                fa(plab(""), d < 0 ? "Maximum (" R0 ", " R1 ")" : d > 0 ? "Minimum (" R0 ", " R1 ")" : "Point (" R0 ", " R1 ")", xs, yv[i]);
                shown++;
            }
            if(!shown) fl("None");
        }
        next_part();
    }
    else if(dt == 1 && db == 1) {
        fl("No stationary points: a hyperbola in two pieces, one each side of the vertical asymptote");
        next_part();
    }
    if(a[1][0]) {
        cx g = fparse(a[1], 1, &ok, false);
        if(!ok) return false;
        head("Where it meets the line");
        cx e = cas_expand(c_sub(T, c_mul(g, B)));
        fw(FRA(R0, R1) " = " R2, T, B, g);
        fw(R0 " = 0", whole_poly(e, S_X));
        int n = c_free_of(e, S_X) ? 0 : roots_in(e, 0, 0, false, v, x, 4);
        if(n < 0) return fail("Math ERROR", NULL, 1);
        if(!n) { fl("No real roots: they do not meet"); answer_text(plab("They do not meet")); }
        for(int i = 0; i < n; i++) { cx yy = shortest(sm(cas_subst(g, S_X, v[i]))); fw("x = " R0 ", y = " R1, v[i], yy); fa(plab(""), "Meets it at (" R0 ", " R1 ")", v[i], yy); }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Conics --------------------------------------------------------------------------------

typedef struct { int kind; cx h, k, p, q; } conic_t;     /* 1: (x-h)^2/p+(y-k)^2/q = 1; 2: (x-h)(y-k) = p; 3: (y-k)^2 = p(x-h); 4: (x-h)^2 = p(y-k); 0: another */
/* the equation (= 0) as one of them */
static bool con_of(cx e, conic_t *C)
{
    cx c[3], X = c_sym(S_X);
    (void)X;
    C->kind = 0;
    e = cas_expand(cas_top(cas_together(e)));
    if(cas_error) return false;
    int dx = cas_poly(e, S_X, c, 2);
    if(dx < 1 || cas_error) { cas_error = 0; return false; }
    cx z = c_int(0), two = c_int(2);
    cx A2 = dx == 2 ? c[2] : z, L = c[1], R = c[0], r[3];
    if(!c_free_of(A2, SY)) return false;
    cx Bxy = sm(cas_diff(L, SY)), D = sm(cas_subst(L, SY, z));
    int dy = cas_poly(R, SY, r, 2);
    if(dy < 0 || cas_error || !c_free_of(Bxy, SY)) { cas_error = 0; return false; }
    cx C2 = dy == 2 ? r[2] : z, E = dy >= 1 ? r[1] : z, F = r[0];
    bool a0 = c_is(A2, 0), c0 = c_is(C2, 0);
    if(!c_is(Bxy, 0)) {
        if(!a0 || !c0) return true;
        C->kind = 2;
        C->h = sm(c_neg(c_div(E, Bxy))); C->k = sm(c_neg(c_div(D, Bxy)));
        C->p = sm(cas_expand(c_sub(c_div(c_mul(D, E), c_mul(Bxy, Bxy)), c_div(F, Bxy))));
        C->q = z;
        return !cas_error;
    }
    if(!a0 && !c0) {
        C->h = sm(c_neg(c_div(D, c_mul(two, A2)))); C->k = sm(c_neg(c_div(E, c_mul(two, C2))));
        cx sq2 = sm(cas_expand(c_sub(c_add(c_mul(A2, c_mul(C->h, C->h)), c_mul(C2, c_mul(C->k, C->k))), F)));
        if(c_is(sq2, 0)) return true;
        C->p = sm(c_div(sq2, A2)); C->q = sm(c_div(sq2, C2));
        C->kind = 1;
        return !cas_error;
    }
    if(a0 && !c0 && !c_is(D, 0)) {          /* C2 y^2 + E y + D x + F = 0 */
        C->kind = 3;
        C->k = sm(c_neg(c_div(E, c_mul(two, C2)))); C->p = sm(c_neg(c_div(D, C2)));
        C->h = sm(c_div(c_sub(c_mul(C2, c_mul(C->k, C->k)), F), D)); C->q = z;
        return !cas_error;
    }
    if(c0 && !a0 && !c_is(E, 0)) {
        C->kind = 4;
        C->h = sm(c_neg(c_div(D, c_mul(two, A2)))); C->p = sm(c_neg(c_div(E, A2)));
        C->k = sm(c_div(c_sub(c_mul(A2, c_mul(C->h, C->h)), F), E)); C->q = z;
        return !cas_error;
    }
    return true;
}
/* the line through (h, k) in the direction (1, m) or (0, 1), as text and as an answer */
static void line_row(char const *l, cx px, cx py, cx dx, cx dy, bool ans)
{
    char b[60];
    if(zero_e(dx)) { snprintf(b, sizeof b, "%sx = " R0, l); if(ans) fa(plab(""), b, px); else fw(b, px); return; }
    cx m = shortest(cas_simplify_more(c_div(dy, dx))), y = shortest(sm(cas_expand(c_add(c_mul(m, c_sub(c_sym(S_X), px)), py))));
    snprintf(b, sizeof b, "%sy = " R0, l);
    if(ans) fa(plab(""), b, y); else fw(b, y);
    cx w = ans || c_is(m, 0) ? 0 : sm(cas_expand(c_sub(y, c_sym(SY)))), n = c_int(1);
    double d = 0;                           /* and with whole numbers, everything on one side */
    for(int k = 1; w && k <= 60 && !d; k++) if(fabs(remainder(lev(c_mul(m, c_int(k)), -1, 0), 1)) < 1e-9 && fabs(remainder(lev(cas_subst(y, S_X, c_int(0)), -1, 0) * k, 1)) < 1e-9) d = k;
    if(d && !cas_error) { n = c_int((int64_t)d); w = sm(cas_expand(c_mul(w, n))); if(lev(m, -1, 0) < 0) w = sm(cas_expand(c_neg(w))); fw(R0 " = 0", w); }
    cas_error = 0;
}
/* the asymptotes' directions: up to 2; n */
static int con_asym(conic_t const *C, cx *dx, cx *dy)
{
    cx one = c_int(1), z = c_int(0);
    if(C->kind == 2) { dx[0] = z; dy[0] = one; dx[1] = one; dy[1] = z; return 2; }
    double p = C->kind == 1 ? lev(C->p, -1, 0) : 1, q = C->kind == 1 ? lev(C->q, -1, 0) : 1;
    if(p * q > 0) return 0;
    cx m = pos_roots(sm(c_sqrt(sm(c_neg(c_div(C->q, C->p))))));
    dx[0] = dx[1] = one; dy[0] = m; dy[1] = sm(c_neg(m));
    return 2;
}
/* (x-h)^2/p+(y-k)^2/q */
static cx con_eq(conic_t const *C) { return c_add(c_div(c_powi(c_sub(c_sym(S_X), C->h), 2), C->p), c_div(c_powi(c_sub(c_sym(SY), C->k), 2), C->q)); }
static bool con_about(conic_t const *C, char const *nm)
{
    double p = C->kind == 1 ? lev(C->p, -1, 0) : 1, q = C->kind == 1 ? lev(C->q, -1, 0) : 1;
    char b[60];
    if(!C->kind || (C->kind == 1 && p < 0 && q < 0)) return false;
    char const *t = C->kind == 1 ? p > 0 && q > 0 ? fabs(p - q) < 1e-9 * p ? "Circle" : "Ellipse" : "Hyperbola" : C->kind == 2 ? "Rectangular hyperbola" : "Parabola";
    snprintf(b, sizeof b, "%s%s", nm, t);
    fl(b);
    answer_text(plab(b));
    cx dx[2], dy[2];
    if(C->kind >= 3) {
        fw("Vertex (" R0 ", " R1 ")", C->h, C->k); fa(plab(""), "Vertex (" R0 ", " R1 ")", C->h, C->k);
        fl("A parabola has no asymptotes");
        return true;
    }
    fw("Centre (" R0 ", " R1 ")", C->h, C->k); fa(plab(""), "Centre (" R0 ", " R1 ")", C->h, C->k);
    if(C->kind == 1) {
        fw(R0 " = 1", con_eq(C));
        if(p > 0) { cx s = pos_roots(sm(c_sqrt(C->p))); if(c_is(C->h, 0)) fw("Level with the centre: x = \xe5\xbe" R0, s); else fw("Level with the centre: x = " R0 "\xe5\xbe" R1, C->h, s); fa(plab(""), "Cuts y = " R0 " at x = " R1 " and " R2, C->k, sm(c_sub(C->h, s)), sm(c_add(C->h, s))); }
        if(q > 0) { cx s = pos_roots(sm(c_sqrt(C->q))); if(c_is(C->k, 0)) fw("Straight above and below it: y = \xe5\xbe" R0, s); else fw("Straight above and below it: y = " R0 "\xe5\xbe" R1, C->k, s); fa(plab(""), "Cuts x = " R0 " at y = " R1 " and " R2, C->h, sm(c_sub(C->k, s)), sm(c_add(C->k, s))); }
    }
    int n = con_asym(C, dx, dy);
    if(n && C->kind == 1) { fl("For large x and y the 1 doesn't matter:"); fw(R0 " = " R1 ", then the square root", c_powi(c_sub(c_sym(SY), C->k), 2), c_mul(sm(c_neg(c_div(C->q, C->p))), c_powi(c_sub(c_sym(S_X), C->h), 2))); }
    for(int i = 0; i < n; i++) { line_row("Asymptote ", C->h, C->k, dx[i], dy[i], false); line_row("Asymptote ", C->h, C->k, dx[i], dy[i], true); }
    return true;
}
static cx eq_of(char const *s, int f, bool *ok)
{
    cx e = fparse(s, f, ok, false);
    if(!*ok) return 0;
    if(c_type(e) != C_REL) { *ok = fail("Syntax ERROR", "An equation, with =", f); return 0; }
    return c_sub(c_arg(e, 0), c_arg(e, 1));
}
static void con_foci(conic_t const *C);         /* x_fmopts3.h */
static bool con_tangent(A, cx e, int f);
static bool eul_second(A);
static bool t_fcon(A)
{
    bool ok = true;
    cx e = eq_of(a[0], 0, &ok), X = c_sym(S_X), Y = c_sym(SY), z = c_int(0);
    conic_t C;
    if(!ok) return false;
    bool ln = (a[2][0] || a[3][0]) && !c_free_of(e, SY) && lin1(e, SY) && c_free_of(sm(cas_diff(lin1(e, SY), S_X)), S_X);     /* a straight line: its image */
    ln |= (a[2][0] || a[3][0]) && c_free_of(e, SY) && lin1(e, S_X);
    cas_error = 0;
    if(!ln) {
        if(!con_of(e, &C)) return fail("Math ERROR", "An equation in x and y with\nsquares, or xy", 0);
        head("What the curve is");
        if(!con_about(&C, "")) return fail("Math ERROR", "Not an ellipse, hyperbola\nor parabola", 0);
        next_part();
        if(a[6][0]) return con_tangent(a, e, 6);
        if(!a[1][0] && !a[2][0] && !a[3][0] && !a[5][0]) con_foci(&C);
    }
    if(a[1][0]) {                           /* a line: a tangent's letter, or where they meet */
        cx l = eq_of(a[1], 1, &ok), sub, q, c[3];
        if(!ok) return false;
        head("The line and the curve");
        bool inx = c_free_of(l, SY);
        sub = inx ? lin1(l, S_X) : lin1(l, SY);
        if(!sub || cas_error) return fail("Syntax ERROR", "Line: e.g. y=mx+4", 1);
        int s = inx ? SY : S_X;
        fw(inx ? "Put x = " R0 " in the curve:" : "Put y = " R0 " in the curve:", sub);
        q = cas_expand(cas_top(cas_together(cas_subst(e, inx ? S_X : SY, sub))));
        int d = cas_poly(q, s, c, 2);
        if(cas_error || d < 1) return fail("Math ERROR", NULL, 1);
        if(d == 2) quad_row(c[2], c[1], c[0], c_sym(s));
        else fw(R0 " = 0", q);
        cx D = d == 2 ? sm(cas_expand(c_sub(c_mul(c[1], c[1]), c_mul(c_int(4), c_mul(c[2], c[0]))))) : 0;
        int let = D ? fletter(D, -1) : -1;
        if(let >= 0 && fletter(D, let) < 0) {
            fl("A tangent meets it once: the discriminant is 0");
            fw("b" SQ "-4ac = " R0 " = 0", D);
            cx f = cas_factor(D);
            if(f && !cas_error && c_type(f) != C_ADD) fw(R0 " = 0", f);
            cas_error = 0;
            double x[4]; cx v[4];
            cx so = cas_solve(D, let);
            cas_work_reset();
            if(!so || cas_error) return fail("Math ERROR", NULL, 1);
            int n = real_roots(so, x, v, 4), k = 0;
            for(int i = 0; i < n; i++) {
                if(zero_e(cas_subst(c[2], let, v[i]))) { fw(R0 " = " R1 ": then there is no " R2 " term", c_sym(let), v[i], c_powi(c_sym(s), 2)); continue; }
                fw(R0 " = " R1, c_sym(let), v[i]);
                fa(plab("Tangent when "), R0 " = " R1, c_sym(let), v[i]);
                k++;
            }
            if(!k) { fl("No real value: never a tangent"); answer_text(plab("Never a tangent")); }
        }
        else if(let >= 0) {
            fl("A tangent meets it once: the discriminant is 0");
            fw(R0 " = 0", D);
            cx f = cas_factor(D);
            fa(plab("Tangent when "), R0 " = 0", f && !cas_error ? f : D);
            cas_error = 0;
        }
        else {
            double x[4]; cx v[4];
            if(D) fw("Discriminant = " R0, D);
            int n;
            cx q2 = s == SY ? cas_subst(q, SY, X) : q;
            n = roots_in(q2, 0, 0, false, v, x, 4);
            if(n < 0) return fail("Math ERROR", NULL, 1);
            if(!n) { fl("Negative: they do not meet"); answer_text(plab("They do not meet")); }
            if(n == 1 && d == 2) fl("0: the line is a tangent");
            for(int i = 0; i < n; i++) {
                cx o = shortest(sm(cas_subst(sub, s, v[i]))), px = inx ? sub : v[i], py = inx ? v[i] : o;
                fw("(" R0 ", " R1 ")", px, py);
                fa(plab(n == 1 && d == 2 ? "Touches at " : "Meet at "), "(" R0 ", " R1 ")", px, py);
            }
        }
        next_part();
    }
    cx tx = z, ty = z, m[4] = { c_int(1), z, z, c_int(1) };
    bool mat = a[3][0] || a[4][0], mov = a[2][0];
    if(mov) {
        v3_t t;
        char s[210];
        snprintf(s, sizeof s, "%s", a[2]);
        char *p = strrchr(s, ')');
        if(p) *p = 0;
        if(strlen(s) < 200) strcat(s, ",0)");
        if(s[0] != '(') { memmove(s + 1, s, strlen(s) + 1); s[0] = '('; }
        if(!v3_read(s, (int)strlen(s), &t)) return fail("Syntax ERROR", "Moved by: the vector, 7,0", 2);
        tx = t.v[0]; ty = t.v[1];
    }
    if(mat) {
        fm_t M;
        if(!mat_read(a, 3, &M)) return false;
        if(M.r != 2 || M.c != 2) return fail("Dimension ERROR", "The matrix: 2 rows of 2", 3);
        for(int i = 0; i < 4; i++) m[i] = M.m[i];
    }
    if(mat || mov) {
        fm_t M = { { m[0], m[1], m[2], m[3] }, 2, 2 };
        cx d = det_of(&M);
        if(zero_e(d)) return fail("Math ERROR", "This matrix is singular", 3);
        head(ln ? "The new line" : "The new curve");
        if(mat) { mw("The point (x, y) goes to (X, Y): # (x, y)", &M); }
        if(mov) fw(mat ? "then move by (" R0 ", " R1 ")" : "Every point moves by (" R0 ", " R1 ")", tx, ty);
        cx u = c_sub(X, tx), w = c_sub(Y, ty);
        cx ox = sm(cas_expand(c_div(c_sub(c_mul(m[3], u), c_mul(m[1], w)), d))), oy = sm(cas_expand(c_div(c_sub(c_mul(m[0], w), c_mul(m[2], u)), d)));
        fw("so the old x = " R0 " and the old y = " R1, ox, oy);
        fl("(x and y the new point's): put them in");
        cx tmp = cas_subst(cas_subst(e, S_X, c_sym(S_K1)), SY, c_sym(S_K2)), n = cas_expand(cas_subst(cas_subst(tmp, S_K1, ox), S_K2, oy));
        if(ln) {
            fw(R0 " = 0", n);
            cx yy = c_free_of(n, SY) ? 0 : lin1(n, SY), y0 = c_free_of(e, SY) ? 0 : lin1(e, SY), xx = yy ? 0 : lin1(n, S_X), x0 = y0 ? 0 : lin1(e, S_X);
            if(cas_error || (!yy && !xx)) return fail("Math ERROR", NULL, 0);
            yy = yy ? sm(cas_expand(yy)) : 0; xx = xx ? sm(xx) : 0;
            fa(plab("New line: "), yy ? "y = " R0 : "x = " R0, yy ? yy : xx);
            if((yy && y0 && zero_e(sm(cas_expand(c_sub(yy, y0))))) || (xx && x0 && zero_e(sm(c_sub(xx, x0))))) { fl("The same line: it is invariant"); answer_text(plab("It is an invariant line")); }
            return !cas_error;
        }
        conic_t N;
        bool named = con_of(n, &N) && N.kind;
        if(named && N.kind == 1) {
            fa(plab("New curve:"), "");
            fa("     ", FRA(R0, R1) "+" FRA(R2, R3) " = 1", c_powi(c_sub(X, N.h), 2), N.p, c_powi(c_sub(Y, N.k), 2), N.q);
        }
        else fa(plab(""), R0 " = 0", n);
        fw(R0 " = 0", n);
        next_part();
        cx dx[2], dy[2];
        int k = con_asym(&C, dx, dy);
        if(k) {
            head("The new curve's asymptotes");
            if(named) { cx ex[2], ey[2]; int j = con_asym(&N, ex, ey); fl("From the new equation:"); for(int i = 0; i < j; i++) line_row("", N.h, N.k, ex[i], ey[i], false); fl("From the old asymptotes, transformed:"); }
            cx px = sm(cas_expand(c_add(c_add(c_mul(m[0], C.h), c_mul(m[1], C.k)), tx))), py = sm(cas_expand(c_add(c_add(c_mul(m[2], C.h), c_mul(m[3], C.k)), ty)));
            for(int i = 0; i < k; i++) {
                cx nx = sm(cas_expand(c_add(c_mul(m[0], dx[i]), c_mul(m[1], dy[i])))), ny = sm(cas_expand(c_add(c_mul(m[2], dx[i]), c_mul(m[3], dy[i]))));
                fw("direction (" R0 ", " R1 ") goes to (" R2 ", " R3 "):", dx[i], dy[i], nx, ny);
                line_row("", px, py, nx, ny, false);
                line_row("Asymptote ", px, py, nx, ny, true);
            }
            if(named) fl("The same lines both ways");
            next_part();
        }
    }
    if(a[5][0]) {                           /* what takes this curve to a second one */
        cx e2 = eq_of(a[5], 5, &ok);
        conic_t N;
        if(!ok) return false;
        if(!con_of(e2, &N) || N.kind != 1 || C.kind != 1) return fail("Math ERROR", "Two ellipses or two hyperbolas", 5);
        head("From the first curve to the second");
        fw("Second: centre (" R0 ", " R1 ")", N.h, N.k);
        fw(R0 " = 1", con_eq(&N));
        double r1 = lev(N.p, -1, 0) / lev(C.p, -1, 0), r2 = lev(N.q, -1, 0) / lev(C.q, -1, 0);
        if(!(r1 > 0 && r2 > 0)) return fail("Math ERROR", "No stretch and translation\ntakes one to the other", 5);
        cx sx = pos_roots(sm(c_sqrt(sm(c_div(N.p, C.p))))), sy = pos_roots(sm(c_sqrt(sm(c_div(N.q, C.q))))), hx = sm(c_sub(N.h, c_mul(sx, C.h))), hy = sm(c_sub(N.k, c_mul(sy, C.k)));
        bool any = false;
        if(!c_is(sx, 1)) { fw("Across: width times " R0, sx); fa(plab("Stretch parallel to the x-axis,"), ""); fa("     ", "scale factor " R0, sx); any = true; }
        if(!c_is(sy, 1)) { fw("Up: height times " R0, sy); fa(plab("Stretch parallel to the y-axis,"), ""); fa("     ", "scale factor " R0, sy); any = true; }
        if(!c_is(hx, 0) || !c_is(hy, 0)) { fw("The centre then moves by (" R0 ", " R1 ")", hx, hy); fa(plab(any ? "Then translation (" : "Translation ("), R0 ", " R1 ")", hx, hy); any = true; }
        if(!any) answer_text(plab("They are the same curve"));
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Arc length and surface area -----------------------------------------------------------

/* the arguments of e's hyperbolic, trig and e^ parts */
static int fn_args(cx e, cx *o, int n)
{
    int t = c_type(e);
    if(t == C_NUM || t == C_FLT || t == C_SYM || n >= 4) return n;
    if(t == C_FN || (t == C_POW && !c_free_of(c_arg(e, 0), S_E))) {
        cx u = c_arg(e, t == C_FN ? 0 : 1);
        bool dup = false;
        for(int i = 0; i < n; i++) dup |= !c_cmp(o[i], u);
        if(!dup) o[n++] = u;
        if(t == C_FN) return n;
    }
    for(int i = 0; i < c_n(e) && n < 4; i++) n = fn_args(c_arg(e, i), o, n);
    return n;
}
/* q times the root of c0, with a letter of g if it takes one: at the one value lev() gives a letter a^2 can look like a
   fraction, so it is checked at another */
static cx sq_times(cx g, cx q, double c0, int s)
{
    cx to = c_rat(17, 7), at = c_rat(7, 10);
    for(int l = 0; l <= 26; l++) {
        cx c, r = 0;
        if(l < 26 && (l == s || c_free_of(g, l))) continue;
        double lv = l < 26 ? lev(c_sym(l), -1, 0) : 1;
        if((c = near_rat(c0 / (lv * lv))) && c_type(c) != C_FLT) r = l < 26 ? c_mul(c_mul(c_sym(l), c_sqrt(c)), q) : c_mul(c_sqrt(c), q);
        for(int k = 0; k < 26 && r; k++) if(k != s && !c_free_of(g, k)) {
            double v = lev(cas_subst(cas_subst(r, k, to), s, at), -1, 0), w = lev(cas_subst(cas_subst(g, k, to), s, at), -1, 0);
            if(!isfinite(v) || fabs(v * v - w) > 1e-7 * (1 + fabs(w))) r = 0;
        }
        if(r) return r;
    }
    return 0;
}
/* a function whose square is g between L and H, positive there; 0: none found */
static cx sq_root(cx g, int s, double L, double H)
{
    double m = L + (H - L) * 0.37;
    cx t = cas_together(g), r = 0;
    if(t && !cas_error) {
        cx tp = cas_top(t), bt = sm(c_div(tp, t)), pr = c_int(1);
        bool good = true;
        for(int w = 0; w < 2 && good; w++) {
            cx f = cas_factor(w ? bt : tp);
            if(!f || cas_error) { good = false; break; }
            for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) {
                cx u = c_type(f) == C_MUL ? c_arg(f, i) : f, h;
                int64_t k;
                if(c_type(u) == C_POW && c_integer(c_arg(u, 1), &k) && !(k & 1)) h = c_powi(c_arg(u, 0), (int)k / 2);
                else if(c_free_of(u, s)) h = pos_roots(sm(c_sqrt(u)));
                else if(c_type(u) == C_POW && c_cmp(c_arg(u, 0), c_sym(S_E)) == 0) h = c_pow(c_arg(u, 0), c_div(c_arg(u, 1), c_int(2)));
                else { good = false; break; }
                pr = w ? c_div(pr, h) : c_mul(pr, h);
            }
        }
        if(good) r = sm(pr);
    }
    cas_error = 0;
    if(!r) {                                /* a number times one of these, squared */
        cx ar[4];
        int n = fn_args(g, ar, 0);
        for(int i = 0; i < n && !r; i++) for(int k = 4; k < 32 && !r; k++) {       /* sin^a cos^b, sinh^a cosh^b: 3 sin t cos t */
            int hy = k & 16, p1 = k >> 2 & 3, p2 = k & 3;
            if(!p1 && !hy) continue;
            cx q = c_mul(c_powi(c_fn(hy ? F_SINH : F_SIN, ar[i]), p1), c_powi(c_fn(hy ? F_COSH : F_COS, ar[i]), p2));
            double c0 = 0;
            bool same = p1 + p2 > 0;
            for(int j = 1; j <= 5 && same; j++) {
                double x = L + (H - L) * j / 6.3, d = lev(q, s, x), v = lev(g, s, x) / (d * d);
                if(!isfinite(v)) same = false;
                else if(j == 1) c0 = v;
                else same = fabs(v - c0) < 1e-8 * (1 + fabs(c0));
            }
            if(same && c0 > 0 && (q = sq_times(g, q, c0, s))) r = q;
        }
        for(int i = 0; i < n && !r; i++) for(int k = 0; k < 6 && !r; k++) {
            cx u = ar[i], h = c_div(u, c_int(2));
            cx q = k == 0 ? c_fn(F_COSH, u) : k == 1 ? c_fn(F_SINH, u) : k == 2 ? c_pow(c_fn(F_COS, u), c_int(-1)) : k == 3 ? c_fn(F_SIN, h) : k == 4 ? c_fn(F_COS, h) : c_fn(F_COSH, h);
            double c0 = 0;
            bool same = true;
            for(int j = 1; j <= 5 && same; j++) {
                double x = L + (H - L) * j / 6.3, d = lev(q, s, x), v = lev(g, s, x) / (d * d);
                if(!isfinite(v)) same = false;
                else if(j == 1) c0 = v;
                else same = fabs(v - c0) < 1e-8 * (1 + fabs(c0));
            }
            if(!same || c0 <= 0) continue;
            r = sq_times(g, q, c0, s);
        }
    }
    if(!r || cas_error) { cas_error = 0; return 0; }
    double v = lev(r, s, m), w = lev(g, s, m);
    if(!isfinite(v) || fabs(v * v - w) > 1e-7 * (1 + fabs(w))) return 0;
    return v < 0 ? cas_expand(c_neg(r)) : r;
}
static bool t_farc(A, uint8_t const *ch)
{
    bool ok = true, par = a[1][0], surf = ch[0] >= 1, yax = ch[0] == 2, pol = a[5][0];
    int s = pol ? S_THETA : par ? ST_ : S_X;
    if(pol && (par || a[2][0])) return fail("Syntax ERROR", "x and y, or r: not both", 5);
    if(!pol && !a[2][0]) return fail("Missing Value", "y: in x, or in T", 2);
    cx rp = pol ? fparse(a[5], 5, &ok, false) : 0;
    if(!ok) return false;
    if(pol) {                               /* x = r cos, y = r sin: r^2+(dr/d theta)^2 is all it needs */
        if(c_free_of(rp, S_THETA) && !c_free_of(rp, ST_)) rp = cas_subst(rp, ST_, c_sym(S_THETA));
        if(!c_free_of(rp, S_X)) return fail("Syntax ERROR", "r: in " THETA " (SHIFT 2)", 5);
    }
    cx x = pol ? c_mul(rp, c_fn(F_COS, c_sym(s))) : par ? fparse(a[1], 1, &ok, false) : c_sym(S_X), y = pol ? c_mul(rp, c_fn(F_SIN, c_sym(s))) : fparse(a[2], 2, &ok, false);
    if(!ok) return false;
    if(par && !c_free_of(y, S_THETA)) { x = cas_subst(x, S_THETA, c_sym(s)); y = cas_subst(y, S_THETA, c_sym(s)); }
    cx lo = fparse(a[3], 3, &ok, false), hi = fparse(a[4], 4, &ok, false);
    if(!ok) return false;
    double L = lev(lo, -1, 0), H = lev(hi, -1, 0);
    if(!isfinite(L) || !isfinite(H)) return fail("Syntax ERROR", "From and To: numbers", 3);
    if(c_free_of(y, s) && par && c_free_of(x, s)) return fail("Syntax ERROR", "x and y in T (ALPHA \xb9)", 1);
    char const *v = pol ? THETA : par ? "t" : "x";
    char b[90];
    head(pol ? "Differentiate r" : par ? "Differentiate x and y" : "Differentiate y");
    cx dx = pol ? rp : par ? cas_expand(cas_diff(x, s)) : c_int(1), dy = cas_expand(cas_diff(pol ? rp : y, s)), g;
    if(pol) fw("dr/d" THETA " = " R0, dy); else if(par) { fw("dx/dt = " R0, dx); fw("dy/dt = " R0, dy); } else fw("dy/dx = " R0, dy);
    if(cas_error) return fail("Math ERROR", NULL, 2);
    cx sum = c_add(c_mul(dx, dx), c_mul(dy, dy));
    g = sm(cas_expand(sum));
    if(pol) { cx q = cas_simplify_more(g); if(q && !cas_error && (c_type(q) == C_ADD ? c_n(q) : 1) < (c_type(g) == C_ADD ? c_n(g) : 1)) g = q; cas_error = 0; }
    fw(pol ? "r" SQ "+(dr/d" THETA ")" SQ " = " R0 : par ? "(dx/dt)" SQ "+(dy/dt)" SQ " = " R0 : "1+(dy/dx)" SQ " = " R0, g);
    cx r = sq_root(g, s, L, H);
    if(r) { fw("which is (" R0 ")" SQ, r); }
    next_part();
    head(surf ? "The surface area" : "The arc length");
    if(surf) snprintf(b, sizeof b, pol ? yax ? "S = 2" PIC INTG "r cos" THETA " " RT("%s") " d%s, " R0 " to " R1 : "S = 2" PIC INTG "r sin" THETA " " RT("%s") " d%s, " R0 " to " R1 : yax ? "S = 2" PIC INTG "x" RT("%s") " d%s, " R0 " to " R1 : "S = 2" PIC INTG "y" RT("%s") " d%s, " R0 " to " R1, pol ? "r" SQ "+(dr/d" THETA ")" SQ : par ? "(dx/dt)" SQ "+(dy/dt)" SQ : "1+(dy/dx)" SQ, v);
    else snprintf(b, sizeof b, "s = " INTG RT("%s") " d%s, " R0 " to " R1, pol ? "r" SQ "+(dr/d" THETA ")" SQ : par ? "(dx/dt)" SQ "+(dy/dt)" SQ : "1+(dy/dx)" SQ, v);
    fw(b, lo, hi);
    cx root = r ? r : c_sqrt(g), gc[9];
    int gd2 = r ? -1 : cas_poly(g, s, gc, 8), low = 0;
    if(cas_error) { cas_error = 0; gd2 = -1; }
    while(low <= gd2 && c_is(gc[low], 0)) low++;
    if(low >= 2 && L >= 0 && H >= 0) {      /* root(9t^4+4t^2) = t root(9t^2+4): then it integrates */
        cx q = c_int(0);
        low &= ~1;
        for(int i = low; i <= gd2; i++) q = c_add(q, c_mul(gc[i], c_pow(c_sym(s), c_int(i - low))));
        root = c_mul(c_pow(c_sym(s), c_int(low / 2)), c_sqrt(sm(q)));
        fw(RT(R0) " = " R1, g, root);
    }
    cx f = surf ? c_mul(c_mul(c_int(2), Pi()), c_mul(yax ? x : y, root)) : root, F = 0;
    if(surf && !r) {                        /* r^2 = a^2 cos 2 theta: the roots cancel in y root(...) */
        cx w = yax ? x : y, q = sq_root(cas_simplify_more(c_mul(c_mul(w, w), g)), s, L, H);
        if(q) f = c_mul(c_mul(c_int(2), Pi()), q);
        cas_error = 0;
    }
    cx fe = r ? cas_expand(f) : f;
    /* the root found is positive in the middle: where it changes sign the pieces are taken one by one */
    cx cut[9] = { lo };
    int nc = 1;
    double cv[9] = { L }, num_v = 0, sg[8];
    if(r) for(int i = 1; i <= 400; i++) {
        double p = L + (H - L) * (i - 1) / 400, q = L + (H - L) * i / 400, a0 = lev(r, s, p), a1 = lev(r, s, q);
        if(!(a0 * a1 < 0 || (a1 == 0 && i < 400)) || nc > 6) continue;
        if(a1 == 0) { q += (H - L) / 1000; if(a0 * lev(r, s, q) > 0) continue; }
        for(int j = 0; j < 60; j++) { double m = (p + q) / 2; if(a0 * lev(r, s, m) > 0) p = m; else q = m; }
        cx e = near_rat(q / M_PI);
        if(e && c_type(e) != C_FLT) e = sm(c_mul(e, Pi())); else e = near_rat(q);
        cut[nc] = e ? e : c_flt(q); cv[nc++] = q;
    }
    cut[nc] = hi; cv[nc] = H;
    for(int i = 0; i < nc; i++) { sg[i] = r && lev(r, s, (cv[i] + cv[i + 1]) / 2) < 0 ? -1 : 1; num_v += sg[i] * simpson(f, s, cv[i], cv[i + 1]); }
    if(cas_error || !isfinite(num_v)) return fail("Math ERROR", NULL, 2);
    if(nc > 1) { snprintf(b, sizeof b, "The root is positive or 0: " R0 " changes sign at %s = " R1, v); fw(b, r, cut[1]); fl("so take the pieces one by one, each positive:"); }
    snprintf(b, sizeof b, "= " INTG "(" R0 ")d%s", v);
    fw(b, f);
    if(r && c_cmp(f, fe)) fw(b, fe);
    F = cas_integrate(fe, s);
    cas_work_reset();
    if(!F || cas_error) { cas_error = 0; F = cas_integrate(f, s); cas_work_reset(); }
    if(!F || cas_error) { cas_error = 0; F = root_int(f, s, false); }
    if(!F || cas_error) { cas_error = 0; F = integ(fe, s); cas_work_reset(); }
    cas_error = 0;
    if(F) {
        cx vs[9], val = c_int(0);
        for(int i = 0; i <= nc; i++) vs[i] = cas_simplify_more(cas_expand(cas_subst(F, s, cut[i])));
        for(int i = 0; i < nc && !cas_error; i++) val = c_add(val, sg[i] < 0 ? c_sub(vs[i], vs[i + 1]) : c_sub(vs[i + 1], vs[i]));
        val = cas_error ? 0 : cas_expand(sm(val));
        if(val && !cas_error) { cx iv = inv_logs(val); if(iv && !cas_error) val = iv; }
        cas_error = 0;
        if(val && fabs(lev(val, -1, 0) - num_v) < 1e-3 * (1 + fabs(num_v))) {
            fw("= [" R0 "]", F);
            snprintf(b, sizeof b, "At %s=" R0 ": " R1, v);
            for(int i = nc; i >= 0; i--) fw(b, cut[i], vs[i]);
            cx sh = shortest(val);
            fw(nc > 1 ? "The pieces added: " R0 : "Take away: " R0, sh);
            S->value(plab(surf ? "S=" : "Length="), sh);
            return !cas_error || fail("Math ERROR", NULL, 2);
        }
        cas_error = 0;
    }
    for(int l = 0; l < 26; l++) if(l != s && (!c_free_of(f, l) || !c_free_of(lo, l) || !c_free_of(hi, l))) return fail("Math ERROR", "No exact value found: put a\nnumber for the letter", 2);
    fl("No exact value found: by numbers");
    { char t[40]; num(num_v, 7, t, sizeof t); snprintf(b, sizeof b, "%s about %s", surf ? "S is" : "Length is", t); fl(b); answer_text(plab(b)); }
    return true;
}

//--- Reduction formulae --------------------------------------------------------------------

typedef struct { cx B, co; int step; } red_t;      /* I_n = [B] + co I_(n-step) */
static bool red_find(cx f, red_t *o, cx *base, cx *rest)
{
    cx n = c_sym(SN_), X = c_sym(S_X), one = c_int(1), k = c_int(1), nm1 = c_sub(n, one);
    *base = 0; *rest = one;
    for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) {
        cx t = c_type(f) == C_MUL ? c_arg(f, i) : f;
        if(c_type(t) == C_POW && !c_cmp(c_arg(t, 1), n) && !*base) *base = c_arg(t, 0);
        else if(!c_free_of(t, SN_)) return false;
        else if(c_free_of(t, S_X)) k = c_mul(k, t);
        else *rest = c_mul(*rest, t);
    }
    if(!*base) return false;
    cx b = *base, r = *rest;
    o->step = 2;
    if(c_type(b) == C_FN && c_is(r, 1)) {
        cx u = c_arg(b, 0), d = cas_diff(u, S_X);
        int fk = c_kind(b);
        if(!c_free_of(d, S_X)) return false;
        cx nd = c_mul(n, d), q = c_div(nm1, n);
        #define F2(z) c_fn(z, u)
        switch(fk) {
        case F_SIN: o->B = c_neg(c_div(c_mul(c_pow(b, nm1), F2(F_COS)), nd)); o->co = q; break;
        case F_COS: o->B = c_div(c_mul(c_pow(b, nm1), F2(F_SIN)), nd); o->co = q; break;
        case F_SINH: o->B = c_div(c_mul(c_pow(b, nm1), F2(F_COSH)), nd); o->co = c_neg(q); break;
        case F_COSH: o->B = c_div(c_mul(c_pow(b, nm1), F2(F_SINH)), nd); o->co = q; break;
        case F_TAN: o->B = c_div(c_pow(b, nm1), c_mul(nm1, d)); o->co = c_int(-1); break;
        case F_TANH: o->B = c_neg(c_div(c_pow(b, nm1), c_mul(nm1, d))); o->co = one; break;
        case F_LN: if(c_cmp(u, X)) return false; o->B = c_mul(X, c_pow(b, n)); o->co = c_neg(n); o->step = 1; break;
        default: return false;
        }
        #undef F2
    }
    else if(c_type(b) == C_FN && c_kind(b) == F_LN && !c_cmp(c_arg(b, 0), X)) {      /* x^m (ln x)^n */
        cx m = !c_cmp(r, X) ? one : c_type(r) == C_POW && !c_cmp(c_arg(r, 0), X) && c_free_of(c_arg(r, 1), S_X) ? c_arg(r, 1) : 0;
        if(!m || c_is(sm(c_add(m, one)), 0)) return false;
        cx m1 = sm(c_add(m, one));
        o->B = c_div(c_mul(c_pow(X, m1), c_pow(b, n)), m1); o->co = c_neg(c_div(n, m1)); o->step = 1;
    }
    else if(!c_cmp(b, X)) {
        if(c_type(r) == C_FN || (c_type(r) == C_POW && c_free_of(c_arg(r, 0), S_X))) {
            cx u = c_type(r) == C_FN ? c_arg(r, 0) : c_arg(r, 1), d = cas_diff(u, S_X);
            if(!c_free_of(d, S_X)) return false;
            if(c_type(r) == C_POW) { cx g = c_type(c_arg(r, 0)) == C_SYM && c_kind(c_arg(r, 0)) == S_E ? d : c_mul(d, c_fn(F_LN, c_arg(r, 0))); o->B = c_div(c_mul(c_pow(X, n), r), g); o->co = c_neg(c_div(n, g)); o->step = 1; }
            else {
                cx P = c_pow(X, n), Q = c_mul(n, c_pow(X, nm1)), d2 = c_mul(d, d), c = c_div(c_mul(n, nm1), d2);
                #define F2(z) c_fn(z, u)
                switch(c_kind(r)) {
                case F_COS: o->B = c_add(c_div(c_mul(P, F2(F_SIN)), d), c_div(c_mul(Q, F2(F_COS)), d2)); o->co = c_neg(c); break;
                case F_SIN: o->B = c_sub(c_div(c_mul(Q, F2(F_SIN)), d2), c_div(c_mul(P, F2(F_COS)), d)); o->co = c_neg(c); break;
                case F_COSH: o->B = c_sub(c_div(c_mul(P, F2(F_SINH)), d), c_div(c_mul(Q, F2(F_COSH)), d2)); o->co = c; break;
                case F_SINH: o->B = c_sub(c_div(c_mul(P, F2(F_COSH)), d), c_div(c_mul(Q, F2(F_SINH)), d2)); o->co = c; break;
                default: return false;
                }
                #undef F2
            }
        }
        else if(c_type(r) == C_POW && c_type(c_arg(r, 1)) == C_NUM) {                /* x^n (a+bx)^p */
            cx q = c_arg(r, 0), p = c_arg(r, 1), bb = cas_diff(q, S_X), aa = cas_subst(q, S_X, c_int(0));
            if(!c_free_of(bb, S_X)) {       /* x^n (a+bx^m)^p: m powers down at a time */
                cx c[9];
                int m = cas_poly(q, S_X, c, 8);
                if(cas_error || m < 2 || m > 8 || c_is(c[0], 0)) { cas_error = 0; return false; }
                for(int i = 1; i < m; i++) if(!c_is(c[i], 0)) return false;
                cx p1 = sm(c_add(p, one)), nm = c_sub(n, c_int(m - 1)), den = c_add(n, sm(c_add(c_mul(p, c_int(m)), one))), db = c_mul(den, c[m]);
                int64_t pn, pd;             /* n+5/2 in the bottom: 2n+5 */
                if(c_rational(sm(c_mul(p, c_int(m))), &pn, &pd) && pd > 1 && pd < 20) db = c_mul(c_int(pd), db), db = c_mul(c[m], cas_expand(c_mul(c_int(pd), den))); else pd = 1;
                if(c_type(c[m]) == C_NUM && c_float(c[m]) < 0) { db = cas_expand(c_neg(db)); pd = -pd; }
                o->B = c_div(c_mul(c_int(pd), c_mul(c_pow(X, nm), c_pow(q, p1))), db);
                o->co = lev(cas_subst(db, SN_, c_int(3)), -1, 0) < 0 ? c_div(c_mul(c_mul(c_int(pd), c[0]), nm), sm(cas_expand(c_neg(db)))) : c_neg(c_div(c_mul(c_mul(c_int(pd), c[0]), nm), db)); o->step = m;
                if(!c_is(k, 1)) o->B = c_mul(k, o->B);
                return !cas_error;
            }
            cx den = c_mul(bb, c_add(n, sm(c_add(p, one))));
            o->B = c_div(c_mul(c_pow(X, n), c_pow(q, sm(c_add(p, one)))), den); o->co = c_neg(c_div(c_mul(aa, n), den)); o->step = 1;
        }
        else return false;
    }
    else if(c_is(r, 1)) {                   /* (a+bx^2)^n, or (a+bx)^n: no reduction needed */
        cx c[3];
        if(cas_poly(b, S_X, c, 2) != 2 || cas_error || !c_is(c[1], 0)) { cas_error = 0; return false; }
        cx den = c_add(c_mul(c_int(2), n), one);
        o->B = c_div(c_mul(X, c_pow(b, n)), den); o->co = c_div(c_mul(c_mul(c_int(2), n), c[0]), den); o->step = 1;
    }
    else return false;
    if(!c_is(k, 1)) o->B = c_mul(k, o->B);
    return !cas_error;
}
/* B at an end: a power of 0 is 0, the rest exact (n still a letter) */
static cx red_end(cx B, cx at, bool inf, int start)
{
    double t = 0;
    if(inf) return c_int(0);
    cx nn = c_sym(SN_), e = c_int(0);
    for(int i = 0; i < (c_type(B) == C_ADD ? c_n(B) : 1); i++) {
        cx u = c_type(B) == C_ADD ? c_arg(B, i) : B, w;
        double p = lev(cas_subst(u, SN_, c_int(start + 1)), S_X, lev(at, -1, 0)), q = lev(cas_subst(u, SN_, c_int(start + 2)), S_X, lev(at, -1, 0));
        t = lev(at, -1, 0);
        if(!isfinite(p)) { p = lev(cas_subst(u, SN_, c_int(start + 1)), S_X, t + 1e-9); q = lev(cas_subst(u, SN_, c_int(start + 2)), S_X, t + 1e-9); if(fabs(p) < 1e-5) p = 0; if(fabs(q) < 1e-5) q = 0; }
        if(fabs(p) < 1e-12 && fabs(q) < 1e-12) continue;
        w = cas_subst(u, S_X, at);
        e = c_add(e, w);
    }
    (void)nn;
    return e;
}
/* an antiderivative of (a+bx^2)^p, p a half such as 3/2: down to p = 1/2 by the same reduction */
static cx half_pow(cx f)
{
    cx c[3], X = c_sym(S_X), p, q;
    int64_t u, d;
    if(c_type(f) != C_POW) return 0;
    q = c_arg(f, 0); p = c_arg(f, 1);
    if(cas_poly(q, S_X, c, 2) != 2 || cas_error || !c_is(c[1], 0) || !c_rational(p, &u, &d) || d != 2 || u > 15) { cas_error = 0; return 0; }
    if(u < 3) { cx r = cas_integrate(f, S_X); cas_work_reset(); return cas_error ? 0 : r; }
    cx in = half_pow(sm(c_pow(q, c_rat(u - 2, 2))));
    if(!in || cas_error) return 0;
    return c_div(c_add(c_mul(X, f), c_mul(c_mul(c_int(u), c[0]), in)), c_int(u + 1));
}
/* -(1-n)/(n+4) as (n-1)/(n+4): a factor that is negative for the n asked about is turned round */
static cx red_sign(cx e)
{
    cx r = c_int(1), k = c_int(1);
    int m = c_type(e) == C_MUL ? c_n(e) : 1;
    for(int i = 0; i < m; i++) {
        cx q = m > 1 ? c_arg(e, i) : e;
        if(c_type(q) == C_ADD && lev(q, SN_, 3) < 0) { q = sm(cas_expand(c_neg(q))); k = c_neg(k); }
        if(c_type(q) == C_NUM) k = c_mul(k, q); else r = c_mul(r, q);
    }
    r = c_is(k, 1) ? r : c_mul(k, r);
    if(cas_error) { cas_error = 0; return e; }
    return r;
}
static bool t_fred(A)
{
    bool ok = true, inf = !a[2][0];
    cx f = fparse(a[0], 0, &ok, false), base, rest;
    if(!ok) return false;
    red_t R;
    if(c_free_of(f, SN_)) return fail("Syntax ERROR", "The power as N (ALPHA 8),\ne.g. cos(x)^N", 0);
    if(!red_find(f, &R, &base, &rest)) { cas_error = 0; return fail("Math ERROR", "One power of N: (sin x)^N,\nx^N e^x, (ln x)^N, (1-x" SQ ")^N", 0); }
    cx lo = a[1][0] ? fparse(a[1], 1, &ok, false) : c_int(0), hi = inf ? 0 : fparse(a[2], 2, &ok, false), n = c_sym(SN_);
    if(!ok) return false;
    if(!c_is(rest, 1) && inf && !(lev(rest, S_X, 700) < 1e-6)) return fail("Math ERROR", "To=: it has no value for\nan infinite end", 2);
    double L = lev(lo, -1, 0), H = inf ? 0 : lev(hi, -1, 0);
    if(!isfinite(L) || !isfinite(H)) return fail("Syntax ERROR", "From and To: numbers", 1);
    char Im[24];
    snprintf(Im, sizeof Im, "I" SN SMN "\xe5%c", 0xd0 + R.step);
    char b[120];
    int bk = c_type(base) == C_FN ? c_kind(base) : -1;
    cx nm1 = c_sub(n, c_int(1)), X = c_sym(S_X);
    head("Integrate by parts");
    if(bk == F_TAN || bk == F_TANH) {
        fw("Split off a square: " R0 " = " R1 "\xa9" R2 SQ, f, c_pow(base, c_sub(n, c_int(2))), base);
        fl(bk == F_TAN ? "tan" SQ " = sec" SQ "-1:" : "tanh" SQ " = 1-sech" SQ ":");
        fw(bk == F_TAN ? "I" SN " = " INTG R0 "sec" SQ " dx-" INTG R0 " dx" : "I" SN " = " INTG R0 " dx-" INTG R0 "sech" SQ " dx", c_pow(base, c_sub(n, c_int(2))));
        fl(bk == F_TAN ? "sec" SQ " is the derivative of tan, so" : "sech" SQ " is the derivative of tanh, so");
    }
    else if(bk == F_SIN || bk == F_COS || bk == F_SINH || bk == F_COSH) {
        static char const *const id[4] = { "cos" SQ " = 1-sin" SQ, "sin" SQ " = 1-cos" SQ, "cosh" SQ " = 1+sinh" SQ, "sinh" SQ " = cosh" SQ "-1" };
        cx u = c_pow(base, nm1);
        fw("u = " R0 ", dv/dx = " R1, u, base);
        cx vv = cas_integrate(base, S_X);
        cas_work_reset();
        fw("du/dx = " R0, c_mul(c_mul(nm1, c_pow(base, c_sub(n, c_int(2)))), cas_diff(base, S_X)));
        if(vv) fw("v = " R0, vv);
        cas_error = 0;
        fw("I" SN " = [" R0 "]-" INTG "v(du/dx)dx", c_mul(n, R.B));
        snprintf(b, sizeof b, "Use %s in what is left:", id[bk == F_SIN ? 0 : bk == F_COS ? 1 : bk == F_SINH ? 2 : 3]);
        fl(b);
        snprintf(b, sizeof b, "I" SN " = [" R0 "]%s(n-1)%s-(n-1)I" SN, bk == F_SINH ? "-" : "+", Im);
        fw(b, c_mul(n, R.B));
        snprintf(b, sizeof b, "so nI" SN " = [" R0 "]%s(n-1)%s", bk == F_SINH ? "-" : "+", Im);
        fw(b, c_mul(n, R.B));
    }
    else if(bk == F_LN) fw("u = " R0 ", dv/dx = " R1, c_pow(base, n), rest);
    else if(!c_cmp(base, X)) {
        if(c_type(rest) == C_POW && c_type(c_arg(rest, 1)) == C_NUM && !c_free_of(cas_diff(c_arg(rest, 0), S_X), S_X)) {
            int m = R.step;                 /* x^(m-1) goes with the bracket: that can be integrated */
            cx br = c_arg(rest, 0), p = c_arg(rest, 1), p1 = sm(c_add(p, c_int(1))), nm = c_sub(n, c_int(m - 1)), c[9];
            cas_poly(br, S_X, c, 8);
            cx vb = sm(c_mul(c_mul(c_int(m), c[m]), p1)), dv = c_mul(c_powi(X, m - 1), rest);
            fw("Split " R0 " as " R1 "\xa9" R2 ":", c_pow(X, n), c_pow(X, nm), c_powi(X, m - 1));
            fw("u = " R0 ", dv/dx = " R1, c_pow(X, nm), dv);
            fw("du/dx = " R0 ", v = " R1, c_mul(nm, c_pow(X, c_sub(n, c_int(m)))), c_div(c_pow(br, p1), vb));
            fw("I" SN " = [" R0 "]-" R1 INTG R2 " dx", c_div(c_mul(c_pow(X, nm), c_pow(br, p1)), vb), cas_factor(sm(c_div(nm, vb))), c_mul(c_pow(X, c_sub(n, c_int(m))), c_pow(br, p1)));
            snprintf(b, sizeof b, "Write " R0 " as (" R1 ")" R2 ": what is left is %s%s%s%s" "I" SN, c_is(c[0], 1) ? "" : R3, Im, lev(c[m], -1, 0) < 0 ? "-" : "+", c_is(c[m], 1) || c_is(c[m], -1) ? "" : R4);
            fw(b, c_pow(br, p1), br, rest, c[0], lev(c[m], -1, 0) < 0 ? sm(c_neg(c[m])) : c[m]);
            fl("Put the two I" SN " together and divide:");
        }
        else {
        fw("u = " R0 ", dv/dx = " R1, c_pow(X, n), rest);
        fw("du/dx = " R0, c_mul(n, c_pow(X, nm1)));
        }
        if(R.step == 2 && c_type(rest) == C_FN) fl("Then by parts once more on what is left");
        if(R.step == 1 && c_type(rest) == C_POW && c_type(c_arg(rest, 1)) == C_NUM) fw("Write the bracket left over as (" R0 ") times the rest: part of it is I" SN " again", c_arg(rest, 0));
    }
    else {
        cx c[3];
        cas_poly(base, S_X, c, 2);
        fw("u = " R0 ", dv/dx = 1", c_pow(base, n));
        fw("I" SN " = [" R0 "]-" INTG R1 " dx", c_mul(X, c_pow(base, n)), c_mul(c_mul(c_mul(c_int(2), n), c_mul(c[2], c_mul(X, X))), c_pow(base, nm1)));
        fw("Write " R0 " as (" R1 ")-(" R2 "):", c_mul(c[2], c_mul(X, X)), base, c[0]);
        fw("I" SN " = [" R0 "]-2nI" SN "+" R1 "I" SN SMN S1, c_mul(X, c_pow(base, n)), c_mul(c_mul(c_int(2), n), c[0]));
    }
    int n0 = 0, st0 = R.step > 2 ? R.step : 2;
    cx B1 = inf ? c_int(0) : red_end(R.B, hi, false, st0), B0 = red_end(R.B, lo, false, st0), Bn = cas_error ? 0 : sm(c_sub(B1, B0));
    if(!Bn || cas_error) return fail("Math ERROR", NULL, 0);
    /* its last term as it is written: +(n-1)I, -nI, +I */
    bool cn = c_type(R.co) == C_NUM ? lev(R.co, -1, 0) < 0 : lev(cas_subst(R.co, SN_, c_int(3)), -1, 0) < 0;
    cx ca = red_sign(cn ? sm(c_neg(R.co)) : R.co);
    char last[40];
    snprintf(last, sizeof last, "%s%s%s", cn ? "-" : "+", c_is(ca, 1) ? "" : c_type(ca) == C_ADD ? "(\x06" "1)" : "\x06" "1", Im);
    snprintf(b, sizeof b, "I" SN " = [" R0 "]%s", last);
    fw(b, R.B, ca);
    if(inf) { fw("At " INFT ": 0. At " R0 ": " R1, lo, B0); }
    else { fw("At " R0 ": " R1, hi, B1); fw("At " R0 ": " R1, lo, B0); }
    /* k (1/sqrt 2)^(n-1)/sqrt 2: written as one power where both are the same */
    cx nice = Bn;
    if(!inf && !cas_has_letter(cas_subst(Bn, SN_, c_int(3)))) for(int64_t w = 2; w <= 4 && !c_is(Bn, 0); w++) for(int q = 1; q <= 2; q++) {
        cx t = c_pow(c_int(w), c_neg(c_div(n, c_int(q)))), k = 0;
        double r3 = lev(cas_subst(c_div(c_mul(Bn, n), t), SN_, c_int(3)), -1, 0), r4 = lev(cas_subst(c_div(c_mul(Bn, n), t), SN_, c_int(4)), -1, 0), r7 = lev(cas_subst(c_div(c_mul(Bn, n), t), SN_, c_int(7)), -1, 0);
        if(!isfinite(r3) || fabs(r3 - r4) > 1e-9 || fabs(r3 - r7) > 1e-9 || !(k = near_rat(r3))) continue;
        nice = c_div(k, c_mul(n, c_pow(c_int(w), c_div(n, c_int(q)))));
        w = 9;
        break;
    }
    if(cas_error) { cas_error = 0; nice = Bn; }
    /* the formula against the integral itself, twice */
    for(int k = 5 + (R.step > 2) * R.step; k <= 6 + (R.step > 2) * R.step; k++) {
        double top = inf ? L + 120 : H;
        cx fk = cas_subst(f, SN_, c_int(k)), fm = cas_subst(f, SN_, c_int(k - R.step));
        double i1 = simpson(fk, S_X, L, top), i2 = simpson(fm, S_X, L, top), g = lev(cas_subst(Bn, SN_, c_int(k)), -1, 0) + lev(cas_subst(R.co, SN_, c_int(k)), -1, 0) * i2;
        if(!isfinite(i1) || !isfinite(g) || fabs(i1 - g) > 2e-3 * (1 + fabs(i1))) { cas_error = 0; return fail("Math ERROR", "No reduction formula found", 0); }
    }
    cas_error = 0;
    snprintf(b, sizeof b, c_is(Bn, 0) ? "I" SN " = %s" : "I" SN " = " R0 "%s", last + (c_is(Bn, 0) && !cn));
    fw(b, nice, ca); fa(plab(""), b, nice, ca);
    next_part();
    if(a[3][0]) {
        double nv;
        if(!value_of(a[3], &nv, 3, "A whole number")) return false;
        int N = (int)nv;
        if(nv != N || N < 0 || N > 12) return fail("Argument ERROR", "Then n=: 0 to 12", 3);
        head("Use it down to where it can be done");
        n0 = N % R.step;
        cx f0 = sm(cas_subst(f, SN_, c_int(n0))), F0 = 0, I0 = 0;
        int st = 1;
        if(bk == F_TAN || bk == F_TANH || bk >= 0 || !c_cmp(base, X) || c_free_of(f0, S_X)) F0 = c_free_of(f0, S_X) ? c_mul(f0, X) : cas_integrate(f0, S_X);
        cas_work_reset();
        if(!F0 && !inf) { cas_error = 0; F0 = half_pow(n0 ? f0 : rest); }
        if(F0 && !cas_error && !inf) I0 = cas_simplify_more(c_sub(cas_subst(F0, S_X, hi), cas_subst(F0, S_X, lo)));
        else if(!cas_error && inf) { I0 = cas_defint(f0, S_X, lo, c_sym(S_INF), &st); cas_work_reset(); }
        if(!I0 || cas_error) { cas_error = 0; return fail("Math ERROR", "The first one can't be done\nexactly", 3); }
        snprintf(b, sizeof b, "I(%d) = " INTG "(" R0 ")dx = " R1, n0);
        fw(b, f0, I0);
        cx I = I0;
        for(int k = n0 + R.step; k <= N; k += R.step) {
            cx Bk = sm(cas_subst(nice, SN_, c_int(k))), ck = sm(cas_subst(R.co, SN_, c_int(k))), J;
            J = cas_expand(sm(c_add(Bk, cas_expand(c_mul(ck, I)))));
            bool z = c_is(Bk, 0), kn = lev(ck, -1, 0) < 0;
            if(kn) ck = sm(c_neg(ck));
            snprintf(b, sizeof b, "I(%d) = %s%s%sI(%d) = \x06" "2", k, z ? "" : "\x06" "0", kn ? "-" : z ? "" : "+", c_is(ck, 1) ? "" : "\x06" "1", k - R.step);
            fw(b, Bk, ck, J);
            I = J;
        }
        cx fN = cas_subst(f, SN_, c_int(N));
        double w = simpson(fN, S_X, L, inf ? L + 120 : H), got = lev(I, -1, 0);
        if(cas_error || fabs(w - got) > 3e-3 * (1 + fabs(w))) { cas_error = 0; return fail("Math ERROR", NULL, 3); }
        cx one = cas_together(I);
        if(one && !cas_error && c_cmp(one, I)) fw("= " R0, one);
        cas_error = 0;
        snprintf(b, sizeof b, "I(%d)=", N);
        S->value(plab(b), shortest(I));
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Simpson's rule, the mid-ordinate rule -------------------------------------------------

static bool t_fsimp(A, uint8_t const *ch)
{
    bool ok = true, mid = ch[0] == 1, list = a[6][0];
    double yv[41], L, H, n = 0;
    cx f = 0;
    if(!a[1][0] && !list) return fail("Missing Value", "y= or its y values", 1);
    cx lo = fparse(a[2], 2, &ok, false), hi = fparse(a[3], 3, &ok, false);
    if(!ok) return false;
    L = fval(lo); H = fval(hi);
    if(!isfinite(L) || !isfinite(H) || H <= L) return fail("Syntax ERROR", "From and To: numbers", 2);
    int ny = 0;
    if(list) {
        for(char const *p = a[6]; *p && ny < 41; ) {
            char t[40]; int k = 0;
            while(*p && *p != ',' && k < 39) t[k++] = *p++;
            t[k] = 0;
            if(*p == ',') p++;
            if(!value_of(t, &yv[ny++], 6, "Numbers with commas")) return false;
        }
        n = mid ? ny : ny - 1;
    }
    else if(a[4][0]) { if(!value_of(a[4], &n, 4, "A whole number")) return false; }
    else if(a[5][0]) { if(!value_of(a[5], &n, 5, "A whole number")) return false; if(!mid) n--; }
    else return fail("Missing Value", "Strips or ordinates", 4);
    if(n != floor(n) || n < 1 || n > 40) return fail("Argument ERROR", "1 to 40 strips", 4);
    if(!mid && ((int)n & 1)) return fail("Argument ERROR", "Simpson's rule: an even number\nof strips (odd ordinates)", a[4][0] ? 4 : 5);
    if(!list) f = fparse(a[1], 1, &ok, false);
    if(!ok) return false;
    int N = (int)n;
    double h = (H - L) / N, s = 0;
    char b[120], t[3][32];
    head("The strips");
    fw("h = (" R0 "-" R1 ")\xb9" R2, hi, lo, c_int(N));
    cx he = sm(c_div(c_sub(hi, lo), c_int(N)));
    fw("h = " R0, he);
    for(int i = 0; i < (mid ? N : N + 1); i++) {
        double x = L + h * (mid ? i + .5 : i);
        if(!list) yv[i] = lev(f, S_X, x);
        if(!isfinite(yv[i])) return fail("Math ERROR", "y has no value at one of the\nordinates", 1);
        num(x, 6, t[0], 32); num(yv[i], 8, t[1], 32);
        snprintf(b, sizeof b, mid ? "x=%s: y=%s (middle of strip %d)" : "x=%s: y=%s (y%d)", t[0], t[1], mid ? i + 1 : i);
        fl(b);
    }
    next_part();
    if(mid) {
        head("Mid-ordinate rule");
        fl("h(y1+y2+...+yn), y in the middle of each strip");
        for(int i = 0; i < N; i++) s += yv[i];
        num(s, 9, t[0], 32);
        fw("= " R0 "\xa9(the sum of them)", he);
        snprintf(b, sizeof b, "the sum = %s", t[0]);
        fl(b);
        s *= h;
        fl("Too big or too small? Each strip is as big as the trapezium under the tangent at its middle:");
        fl("curve bending down (like a hill): the tangent is above it, so an over-estimate");
        fl("curve bending up (like a valley): the tangent is below it, so an under-estimate");
        if(f) {
            double x = simpson(f, S_X, L, H);
            if(isfinite(x)) { fl(s > x ? "Here: an over-estimate" : "Here: an under-estimate"); answer_text(plab(s > x ? "An over-estimate" : "An under-estimate")); }
        }
    }
    else {
        head("Simpson's rule");
        double e = yv[0] + yv[N], od = 0, ev = 0;
        for(int i = 1; i < N; i++) if(i & 1) od += yv[i]; else ev += yv[i];
        fl("h\xb9" "3\xa9((first+last)+4(odd ones)+2(other even ones))");
        num(e, 9, t[0], 32); num(od, 9, t[1], 32); num(ev, 9, t[2], 32);
        snprintf(b, sizeof b, "= " FRA("1", "3") "\xa9" R0 "\xa9(%s+4\xa9%s+2\xa9%s)", t[0], t[1], t[2]);
        fw(b, he);
        s = h / 3 * (e + 4 * od + 2 * ev);
    }
    num(s, 10, t[0], 32);
    snprintf(b, sizeof b, "= %s", t[0]);
    fl(b);
    S->value(plab("Estimate="), c_flt(s));
    num(s, 3, t[0], 32); snprintf(t[1], 32, "%.2f", s); snprintf(t[2], 32, "%.3f", s);
    snprintf(b, sizeof b, "%s (3 s.f.)", t[0]); answer_text(b); fl(b);
    snprintf(b, sizeof b, "%s (2 d.p.), %s (3 d.p.)", t[1], t[2]); answer_text(b); fl(b);
    next_part();
    head("A better estimate");
    fl("Use the same rule with more strips (more ordinates): h is smaller");
    if(f) {
        double x = simpson(f, S_X, L, H);
        if(isfinite(x)) { num(x, 7, t[0], 32); snprintf(b, sizeof b, "(the integral itself is about %s)", t[0]); fl(b); }
    }
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Euler's method ------------------------------------------------------------------------

/* v to n significant figures, its last noughts kept: 14.740 */
static void sig_txt(double v, int n, char *o, int size)
{
    int e = v ? (int)floor(log10(fabs(v)) + 1e-12) : 0;
    double p = pow(10, e - n + 1);
    if(fabs(round(v / p)) >= pow(10, n)) e++;
    if(e > 8 || e < -4 || e - n + 1 >= 0) { num(v, n, o, size); return; }
    char f[8] = "%.0f";
    f[2] = (char)('0' + n - 1 - e);
    if(n - 1 - e > 9) { num(v, n, o, size); return; }
    snprintf(o, size, f, v);
}
static bool t_feul(A, uint8_t const *ch)
{
    bool ok = true, imp = ch[0] == 1, mod = ch[0] == 3, rk = ch[0] == 4;       /* V200FMOPTS: modified Euler, Runge-Kutta */
    if(ch[0] == 2) return eul_second(a);
    cx f = fparse(a[1], 1, &ok, false);
    double x, y, h, X1, v[S_COUNT];
    if(!ok) return false;
    if(!value_of(a[2], &x, 2, "A number") || !value_of(a[3], &y, 3, "A number") || !value_of(a[4], &h, 4, "A number") || !value_of(a[5], &X1, 5, "A number")) return false;
    double k = (X1 - x) / h;
    int n = (int)llround(k);
    if(h == 0 || n < 1 || n > 400 || fabs(k - n) > 1e-6) return fail("Argument ERROR", "A whole number of steps h must\nreach that x (400 at most)", 5);
    for(int i = 0; i < S_COUNT; i++) v[i] = NAN;
    char b[120], t[5][32];
    head("The formulae (booklet)");
    if(mod || rk) {
        fl("k1 = h f(x, y)");
        fl(mod ? "k2 = h f(x+h, y+k1)" : "k2 = h f(x+h\xf7" "2, y+k1\xf7" "2)");
        if(rk) { fl("k3 = h f(x+h\xf7" "2, y+k2\xf7" "2)"); fl("k4 = h f(x+h, y+k3)"); }
        fl(mod ? "next y = y+(k1+k2)\xf7" "2, next x = x+h" : "next y = y+(k1+2k2+2k3+k4)\xf7" "6, next x = x+h");
    }
    else fl("y(r+1) = y(r)+h f(x(r), y(r)), x(r+1) = x(r)+h");
    if(imp) { fl("once, then the mid-point formula:"); fl("y(r+1) = y(r-1)+2h f(x(r), y(r))"); }
    fw("f(x, y) = " R0, f);
    next_part();
    head(imp ? "Euler once, then the mid-point formula" : "Step by step");
    double yp = y, yc = y;
    double x0 = x;
    for(int i = 0; i < n; i++) {
        double xr = x0 + i * h;
        v[S_X] = xr; v[SY] = yc;
        double fr = cas_eval(f, v), nx;
        if(!isfinite(fr)) return fail("Math ERROR", "dy/dx has no value on the way", 1);
        bool show = n <= 30 || i < 3 || i >= n - 3;
        if(i == 3 && n > 30) fl("... and so on, the same way (a Spreadsheet does it: a column each for x and y)");
        if(mod || rk) {
            double q[4] = { h * fr }, dx[4] = { 0, mod ? h : h / 2, h / 2, h }, dy[4] = { 0, mod ? 1 : 0.5, 0.5, 1 };
            for(int j = 1; j < (mod ? 2 : 4); j++) { v[S_X] = xr + dx[j]; v[SY] = yc + dy[j] * q[j - 1]; q[j] = h * cas_eval(f, v); if(!isfinite(q[j])) return fail("Math ERROR", "dy/dx has no value on the way", 1); }
            nx = yc + (mod ? (q[0] + q[1]) / 2 : (q[0] + 2 * q[1] + 2 * q[2] + q[3]) / 6);
            num(xr, 8, t[0], 32); num(yc, 9, t[1], 32); num(nx, 10, t[2], 32); num(x0 + (i + 1) * h, 8, t[3], 32);
            if(show) {
                snprintf(b, sizeof b, "From x = %s, y = %s:", t[0], t[1]); fl(b);
                for(int j = 0; j < (mod ? 2 : 4); j++) { num(xr + dx[j], 8, t[0], 32); num(yc + (j ? dy[j] * q[j - 1] : 0), 9, t[1], 32); num(q[j], 9, t[4], 32); snprintf(b, sizeof b, "k%d = h f(%s, %s) = %s", j + 1, t[0], t[1], t[4]); fl(b); }
                snprintf(b, sizeof b, "y = %s", t[2]); fl(b);
                snprintf(b, sizeof b, "x=%s: y=%s", t[3], t[2]); answer_text(plab(b));
            }
            yc = nx;
            continue;
        }
        bool m = imp && i;
        nx = m ? yp + 2 * h * fr : yc + h * fr;
        num(xr, 8, t[0], 32); num(yc, 9, t[1], 32); num(fr, 9, t[2], 32); num(m ? yp : yc, 9, t[3], 32); num(m ? 2 * h : h, 8, t[4], 32);
        snprintf(b, sizeof b, "f(%s, %s) = %s", t[0], t[1], t[2]); if(show) fl(b);
        num(nx, 10, t[1], 32);
        snprintf(b, sizeof b, "y%d = %s+%s\xa9(%s) = %s", i + 1, t[3], t[4], t[2], t[1]); if(show) fl(b);
        yp = yc; yc = nx;
        num(x0 + (i + 1) * h, 8, t[0], 32);
        snprintf(b, sizeof b, "x=%s: y=%s", t[0], t[1]);
        if(show) answer_text(plab(b));
    }
    for(int i = 0; i < 4; i++) sig_txt(yc, 6 - i, t[i], 32);
    snprintf(b, sizeof b, "%s (6 s.f.), %s (5 s.f.)", t[0], t[1]); fl(b); answer_text(b);
    snprintf(b, sizeof b, "%s (4 s.f.), %s (3 s.f.)", t[2], t[3]); fl(b); answer_text(b);
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Oscillations and damping --------------------------------------------------------------

/* let go or pushed at t=0, no other force: where v is greatest (its derivative is 0) */
static void osc_fast(cx m, cx R, cx k, cx x0, cx v0)
{
    cx X = c_sym(S_X), E = c_sym(S_E), p = sm(c_div(R, c_mul(c_int(2), m))), D = sm(c_sub(c_mul(p, p), c_div(k, m))), x, c = sm(cas_expand(c_add(v0, c_mul(p, x0))));
    double d = fval(D), T1 = 0;
    if(!isfinite(d) || !isfinite(fval(x0)) || !isfinite(fval(v0)) || cas_error) { cas_error = 0; return; }
    cx w = fabs(d) < 1e-12 ? 0 : sm(c_sqrt(sm(d < 0 ? c_neg(D) : D))), dec = c_pow(E, c_neg(c_mul(p, X)));
    if(!w) x = c_mul(c_add(x0, c_mul(c, X)), dec);
    else if(d < 0) x = c_mul(dec, c_add(c_mul(x0, c_fn(F_COS, c_mul(w, X))), c_mul(sm(c_div(c, w)), c_fn(F_SIN, c_mul(w, X)))));
    else {
        cx q = sm(c_div(c, w)), h = c_int(2);
        x = c_add(c_mul(sm(c_div(c_add(x0, q), h)), c_pow(E, c_mul(sm(c_sub(w, p)), X))), c_mul(sm(c_div(c_sub(x0, q), h)), c_pow(E, c_neg(c_mul(sm(c_add(w, p)), X)))));
    }
    cx v = cas_diff(x, S_X), acc = cas_diff(v, S_X);
    if(cas_error) { cas_error = 0; return; }
    double step = 0.02 / (sqrt(fabs(fval(k) / fval(m))) + 1e-9), a0 = lev(acc, S_X, step / 10), t = step;
    for(int i = 0; i < 2000 && lev(acc, S_X, t) * a0 > 0; i++) t += step;
    if(!(lev(acc, S_X, t) * a0 <= 0)) return;
    double l = t - step;
    for(int i = 0; i < 45; i++) { T1 = (l + t) / 2; if(lev(acc, S_X, T1) * a0 > 0) l = T1; else t = T1; }
    double vm = lev(v, S_X, T1), vs = fval(v0);
    next_part();
    head("The greatest speed");
    char b[60];
    if(!w && !c_is(c, 0)) {                 /* critical damping: exact */
        cx vf = c_mul(sm(cas_expand(c_sub(v0, c_mul(c_mul(p, c), X)))), dec);
        fwm("v = dx/dt = " R0, vf);
        fwm("dv/dt = " R0 " = 0", c_mul(sm(cas_expand(c_sub(c_mul(c_mul(p, p), c_mul(c, X)), c_mul(p, c_add(c, v0))))), dec));
        cx te = sm(c_div(c_add(c, v0), c_mul(p, c))), ve = sm(cas_subst(vf, S_X, te));
        if(!cas_error && fabs(fval(te) - T1) < 1e-6 * (1 + T1) && fabs(fval(ve) - vm) < 1e-6 * (1 + fabs(vm)) && fabs(vm) >= fabs(vs)) {
            fw("t = " R0, te);
            fw("v = " R0, ve);
            S->value(plab("Greatest speed="), fval(ve) < 0 ? sm(c_neg(ve)) : ve);
            fa(plab("at t="), R0, te);
            return;
        }
        cas_error = 0;
    }
    else { fwm("v = dx/dt = " R0, sm(v)); fl("dv/dt = 0 there, so m\xa9" "0 = -Rv-kx"); }
    snprintf(b, sizeof b, "First at t = %s", dtx(T1)); fl(b);
    snprintf(b, sizeof b, "v = %s", dtx(vm)); fl(b);
    if(fabs(vm) < fabs(vs)) fl("Slower than at the start: the start speed is the greatest");
    S->value(plab("Greatest speed="), fabs(vm) < fabs(vs) ? v0 : c_flt(fabs(vm)));
}

static bool t_fosc(A)
{
    bool ok = true;
    cx v[12];
    for(int i = 0; i < 12; i++) { v[i] = i != 6 && a[i][0] ? fparse(a[i], i, &ok, false) : 0; if(!ok) return false; }
    cx z = c_int(0), X = c_sym(S_X), E = c_sym(S_E), m = v[0], k = v[1], R = v[2] ? v[2] : z, F = v[3] ? v[3] : z;
    if(!m) return fail("Missing Value", "The mass, or M", 0);
    map_dep = "x"; map_ind = "t";
    if(v[7] || v[9]) {                      /* two strings, one above the other */
        if(!v[7] || !v[8] || !v[9] || !v[10] || !v[11]) { map_dep = NULL; return fail("Missing Value", "Two strings: all five rows", v[7] ? v[8] ? v[9] ? v[10] ? 11 : 10 : 9 : 8 : 7); }
        cx g = v[3] ? v[3] : sm(c_mul(m, c_rat(49, 5))), gap = sm(c_sub(v[11], c_add(v[8], v[10]))), ks = sm(c_add(v[7], v[9]));
        head("At rest: the two strings");
        fl("Extensions e (upper) and d (lower)");
        fw("e+d = " R0 "-" R1 "-" R2 " = " R3, v[11], v[8], v[10], gap);
        fw("Up = down: " R0 "e = " R1 "+" R2 "d", v[7], g, v[9]);
        fl(v[3] ? "(the force down is what Other force says)" : "(the weight is m\xa9" "9.8. On a slope type mg sin\xe6\x40 in Other force)");
        cx e1 = sm(c_div(c_add(g, c_mul(v[9], gap)), ks)), e2 = sm(c_sub(gap, e1));
        fw("so e = " R0 " and d = " R1, e1, e2);
        S->value(plab("Upper extension="), e1);
        S->value(plab("Lower extension="), e2);
        next_part();
        k = ks; F = z;
        head("Its equation of motion");
        fl("x: how far below that rest position");
        fw("Upper pulls up with " R0 "(" R1 "+x)", v[7], e1);
        fw("Lower pulls down with " R0 "(" R1 "-x)", v[9], e2);
        fw("F=ma down: " R0 "a = " R1 "+" R2 "(" R3 "-x)-" R4 "(" R5 "+x)", m, g, v[9], e2, v[7], e1);
        if(!c_is(R, 0)) fw("and the resistance: -" R0 "v", R);
        fl("At rest they balance, so only x is left:");
    }
    else {
        if(!k) { map_dep = NULL; return fail("Missing Value", "Stiffness: the k in T=kx", 1); }
        head("Its equation of motion");
        fw("Tension back to the centre: " R0 "x", k);
        if(!c_is(R, 0)) fw("Resistance against the motion: " R0 "v", R);
        if(!c_is(F, 0)) fw("The other force: " R0, F);
        fl("F = ma, with a = d" SQ "x/dt" SQ " and v = dx/dt:");
    }
    cx ref[4];
    char b[140];
    if(!c_is(F, 0)) { if(c_is(R, 0)) fw(R0 "a = " R1 "-" R2 "x", m, F, k); else fw(R0 "a = " R1 "-" R2 "x-" R3 "v", m, F, k, R); }
    else if(c_is(R, 0)) fw(R0 "a = -" R1 "x", m, k); else fw(R0 "a = -" R1 "x-" R2 "v", m, k, R);
    char const *const nm[3] = { "d" SQ "x/dt" SQ, "dx/dt", "x" };
    cx c[3] = { m, R, k };
    snprintf(b, sizeof b, "%s = \x06" "3", lin_txt(c, nm, 3, ref));
    fw(b, ref[0], ref[1], ref[2], F);
    fa(plab(""), b, ref[0], ref[1], ref[2], F);
    if(!c_is(m, 1)) {
        cx d[3] = { c_int(1), sm(c_div(R, m)), sm(c_div(k, m)) };
        snprintf(b, sizeof b, "%s = \x06" "3", lin_txt(d, nm, 3, ref));
        fw(b, ref[0], ref[1], ref[2], sm(c_div(F, m)));
        fa("     ", b, ref[0], ref[1], ref[2], sm(c_div(F, m)));
    }
    next_part();
    cx D = sm(cas_expand(c_sub(c_mul(R, R), c_mul(c_int(4), c_mul(k, m)))));
    double dv = fval(D);
    head("What kind of motion");
    if(c_is(R, 0)) {
        cx w = pos_roots(sm(c_sqrt(sm(c_div(k, m)))));
        fl("No resistance: simple harmonic motion, d" SQ "x/dt" SQ " = -\xe6\x58" SQ "x");
        fw("\xe6\x58" SQ " = " R0 "\xb9" R1 ", \xe6\x58 = " R2, k, m, w);
        answer_text(plab("Simple harmonic motion"));
        S->value(plab("\xe6\x58="), w);
        S->value(plab("Period="), sm(c_div(c_mul(c_int(2), Pi()), w)));
    }
    else {
        fw("R" SQ "-4km = " R0, D);
        if(isfinite(dv)) {
            char const *w = fabs(dv) < 1e-9 ? "0: critical damping" : dv < 0 ? "Negative: light damping, it oscillates" : "Positive: heavy damping, no oscillation";
            fl(w);
            answer_text(plab(fabs(dv) < 1e-9 ? "Critical damping" : dv < 0 ? "Light damping (it oscillates)" : "Heavy damping (no oscillation)"));
        }
        else {
            fl("R" SQ "<4km: light damping (it oscillates)");
            fl("R" SQ "=4km: critical damping");
            fl("R" SQ ">4km: heavy damping (no oscillation)");
            cx so = 0;
            int l = !c_free_of(R, 17) ? 17 : fletter(D, -1);
            if(l >= 0 && fletter(D, l) < 0) { so = cas_solve(D, l); cas_work_reset(); double x[4]; cx r[4]; int n = so && !cas_error ? real_roots(so, x, r, 4) : 0; cas_error = 0; for(int i = 0; i < n; i++) if(x[i] > 0) { fw("Critical when " R0 " = " R1, c_sym(l), r[i]); fa(plab("Critical when "), R0 " = " R1, c_sym(l), r[i]); } }
        }
    }
    next_part();
    if(isfinite(dv) && isfinite(fval(m)) && isfinite(fval(k))) {
        if(v[4] && !v[5]) { v[5] = z; fl("No speed given at t=0: let go from rest, dx/dt=0"); }
        if(v[5] && !v[4]) { v[4] = z; fl("No position given at t=0: x=0"); }
        bool r = de_second(m, R, k, F, z, v[4], v[5], 0, true);
        if(r && v[4] && c_is(F, 0) && !c_is(R, 0)) osc_fast(m, R, k, v[4], v[5]);
        else if(r && v[4] && c_is(F, 0)) {
            cx w2 = sm(c_div(k, m)), am = pos_roots(sm(c_sqrt(sm(c_add(c_mul(v[4], v[4]), c_div(c_mul(v[5], v[5]), w2)))))), vm = sm(c_mul(pos_roots(sm(c_sqrt(w2))), am));
            if(!cas_error) { next_part(); head("The greatest speed"); fw("Amplitude a = " R0, am); fw("Greatest speed = a\xe6\x58 = " R0, vm); S->value(plab("Amplitude="), am); S->value(plab("Greatest speed="), vm); }
            cas_error = 0;
        }
        map_dep = NULL;
        return r;
    }
    /* letters: the oscillating solution, as the question's condition 4km > R^2 has it */
    head("Solve it");
    int al = c_free_of(m, 12) && c_free_of(R, 12) && c_free_of(k, 12) ? 12 : 15;    /* m is its root, unless m is the mass */
    char const *an_ = al == 12 ? "m" : "p";
    char rw[90];
    cx p = c_sym(al);
    fw("Auxiliary equation: " R0 " = 0", c_add(c_add(c_mul(m, c_powi(p, 2)), c_mul(R, p)), k));
    cx nD = sm(c_neg(D)), tm = c_mul(c_int(2), m);
    if(c_is(R, 0)) { snprintf(rw, sizeof rw, "%s = \xe5\xbe" IU RT(FRA(R0, R1)), an_); fw(rw, k, m); }
    else {
        snprintf(rw, sizeof rw, "%s = " FRA("-" R0 "\xe5\xbe" RT(R1), R2), an_); fw(rw, R, D, tm);
        fw("4km>R" SQ ": the root is imaginary, " IU RT(R0), nD);
        snprintf(rw, sizeof rw, "%s = -" FRA(R0, R1) "\xe5\xbe" FRA(RT(R2), R1) IU, an_); fw(rw, R, tm, nD);
    }
    cx w = c_is(R, 0) ? pos_roots(sm(c_sqrt(sm(c_div(k, m))))) : c_div(c_sqrt(nD), tm), wt = c_mul(w, X);
    cx osc = c_add(c_mul(c_sym(0), c_fn(F_COS, wt)), c_mul(c_sym(1), c_fn(F_SIN, wt))), dec = c_is(R, 0) ? c_int(1) : c_pow(E, c_neg(c_div(c_mul(R, X), tm)));
    if(!c_is(F, 0)) {
        fw("Particular integral: x = q, so " R0 "q = " R1, k, F);
        fw("q = " FRA(R0, R1), F, k);
    }
    cx pi = c_is(F, 0) ? z : sm(c_div(F, k));
    if(c_is(R, 0)) { fwm("x = " R0 "+" R1, osc, pi); }
    else {
        if(c_is(F, 0)) fwm("x = " R0 "(" R1 ")", dec, osc); else fwm("x = " R0 "(" R1 ")+" R2, dec, osc, pi);
    }
    fl("(A and B: constants, from the start values)");
    cx sol = c_add(c_mul(dec, osc), pi);
    value_mapped(plab("x="), sol);
    map_dep = NULL;
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- The hyperbolic functions --------------------------------------------------------------

static bool t_fhfn(A, uint8_t const *ch)
{
    static char const *const nm[12] = { "sinh", "cosh", "tanh", "sech", "cosech", "coth", "sinh" INV1, "cosh" INV1, "tanh" INV1, "sin" INV1, "cos" INV1, "tan" INV1 };
    static char const *const def[12] = { FRA("e^x-e^(-x)", "2"), FRA("e^x+e^(-x)", "2"), FRA("sinh x", "cosh x"), FRA("1", "cosh x"), FRA("1", "sinh x"), FRA("1", "tanh x"),
        "ln(x+" RT("x" SQ "+1") ")", "ln(x+" RT("x" SQ "-1") ")", FRA("1", "2") "ln(" FRA("1+x", "1-x") ")",
        "the y with sin y = x", "the y with cos y = x", "the y with tan y = x" };
    static char const *const dom[12] = { "all real x", "all real x", "all real x", "all real x", "all real x except 0", "all real x except 0", "all real x", "x " GE " 1", "-1 < x < 1", "-1 " LE " x " LE " 1", "-1 " LE " x " LE " 1", "all real x" };
    static char const *const ran[12] = { "all real values", "y " GE " 1", "-1 < y < 1", "0 < y " LE " 1", "all real values except 0", "y < -1 or y > 1", "all real values", "y " GE " 0", "all real values",
        "-" FRA(PIC, "2") " " LE " y " LE " " FRA(PIC, "2"), "0 " LE " y " LE " " PIC, "-" FRA(PIC, "2") " < y < " FRA(PIC, "2") };
    static char const *const der[12] = { "cosh x", "sinh x", "sech" SQ " x", "-sech x tanh x", "-cosech x coth x", "-cosech" SQ " x", FRA("1", RT("x" SQ "+1")), FRA("1", RT("x" SQ "-1")), FRA("1", "1-x" SQ),
        FRA("1", RT("1-x" SQ)), "-" FRA("1", RT("1-x" SQ)), FRA("1", "1+x" SQ) };
    static char const *const gr[12] = { "through O, always rising, a half turn symmetry", "a U shape, lowest at (0, 1), the y-axis its mirror line", "through O, always rising, asymptotes y=-1 and y=1",
        "highest at (0, 1), the y-axis its mirror line, asymptote y=0", "two pieces, asymptotes x=0 and y=0", "two pieces, asymptotes x=0, y=1 and y=-1",
        "sinh x reflected in y=x: through O, always rising", "starts at (1, 0) and rises", "through O, asymptotes x=-1 and x=1",
        "from (-1, -" PIC DIV "2) up through O to (1, " PIC DIV "2)", "from (-1, " PIC ") down through (0, " PIC DIV "2) to (1, 0)", "through O, always rising, asymptotes y=-" PIC DIV "2 and y=" PIC DIV "2" };
    /* the inverse ones, y = f(x): its other way round, that differentiated, the identity, the sign, the end */
    static char const *const pf[6][4] = {
        { "sinh y", "cosh y", "cosh" SQ "y = 1+sinh" SQ "y = 1+x" SQ, "cosh y > 0, so cosh y = " RT("1+x" SQ) },
        { "cosh y", "sinh y", "sinh" SQ "y = cosh" SQ "y-1 = x" SQ "-1", "y " GE " 0, so sinh y = +" RT("x" SQ "-1") },
        { "tanh y", "sech" SQ "y", "sech" SQ "y = 1-tanh" SQ "y = 1-x" SQ, NULL },
        { "sin y", "cos y", "cos" SQ "y = 1-sin" SQ "y = 1-x" SQ, "y is from -" PIC DIV "2 to " PIC DIV "2, so cos y = +" RT("1-x" SQ) },
        { "cos y", "-sin y", "sin" SQ "y = 1-cos" SQ "y = 1-x" SQ, "y is from 0 to " PIC ", so sin y = +" RT("1-x" SQ) },
        { "tan y", "sec" SQ "y", "sec" SQ "y = 1+tan" SQ "y = 1+x" SQ, NULL } };
    int k = ch[0] < 12 ? ch[0] : 0;
    char b[140];
    bool ok = true;
    head("The facts");
    snprintf(b, sizeof b, "%s x = %s", nm[k], def[k]);
    fw(b); if(k < 9) fa(plab(""), b);
    snprintf(b, sizeof b, "Domain: %s", dom[k]); fl(b); answer_text(plab(b));
    snprintf(b, sizeof b, "Range: %s", ran[k]); if(k < 9) { fl(b); answer_text(plab(b)); } else { fw(b); fa(plab(""), b); }
    snprintf(b, sizeof b, "Its derivative: %s", der[k]); fw(b); fa(plab("dy/dx="), der[k]);
    snprintf(b, sizeof b, "Graph: %s", gr[k]); fl(b);
    next_part();
    if(k >= 6) {
        char const *const *p = pf[k - 6];
        head("Prove its derivative");
        snprintf(b, sizeof b, "y = %s x, so %s = x", nm[k], p[0]); fl(b);
        snprintf(b, sizeof b, "Differentiate by x: %s " FRA("dy", "dx") " = 1", p[1]); fw(b);
        fl(p[2]);
        if(p[3]) fw(p[3]);
        snprintf(b, sizeof b, "so " FRA("dy", "dx") " = %s", der[k]); fw(b);
        next_part();
    }
    if(k >= 9) { }
    else if(k == 6 || k == 7) {
        head("Prove its logarithm form");
        fw(k == 6 ? "y = sinh" INV1 "x, so x = sinh y = " FRA("e^y-e^(-y)", "2") : "y = cosh" INV1 "x, so x = cosh y = " FRA("e^y+e^(-y)", "2"));
        fl("Times 2e^y:");
        fl(k == 6 ? "(e^y)" SQ "-2x(e^y)-1 = 0" : "(e^y)" SQ "-2x(e^y)+1 = 0");
        fw(k == 6 ? "e^y = " FRA("2x\xe5\xbe" RT("4x" SQ "+4"), "2") " = x\xe5\xbe" RT("x" SQ "+1") : "e^y = " FRA("2x\xe5\xbe" RT("4x" SQ "-4"), "2") " = x\xe5\xbe" RT("x" SQ "-1"));
        fw(k == 6 ? "e^y>0 and " RT("x" SQ "+1") ">x, so only the + sign" : "y" GE "0, so e^y" GE "1: only the + sign");
        fw(k == 6 ? "y = ln(x+" RT("x" SQ "+1") ")" : "y = ln(x+" RT("x" SQ "-1") ")");
    }
    else if(k == 8) {
        head("Prove its logarithm form");
        fw("y = tanh" INV1 "x, so x = tanh y = " FRA("e^(2y)-1", "e^(2y)+1"));
        fl("x e^(2y)+x = e^(2y)-1");
        fl("e^(2y)(1-x) = 1+x");
        fw("e^(2y) = " FRA("1+x", "1-x"));
        fw("y = " FRA("1", "2") "ln(" FRA("1+x", "1-x") ")");
    }
    else if(k == 2) {
        head("Why it stays between -1 and 1");
        fw("tanh x = " FRA("e^(2x)-1", "e^(2x)+1") " = 1-" FRA("2", "e^(2x)+1"));
        fl("e^(2x)>0, so the fraction is between 0 and 2");
        fw("x" TO_ INFT ": tanh x" TO_ "1. x" TO_ "-" INFT ": tanh x" TO_ "-1");
    }
    else {
        head("Identities to use");
        fl("cosh" SQ "x-sinh" SQ "x = 1");
        fl("sech" SQ "x = 1-tanh" SQ "x");
        fl("cosech" SQ "x = coth" SQ "x-1");
        fl("sinh 2x = 2 sinh x cosh x");
        fl("cosh 2x = cosh" SQ "x+sinh" SQ "x");
        fw("Divide them: tanh 2x = " FRA("2 tanh x", "1+tanh" SQ "x"));
    }
    if(a[1][0]) {
        cx u = fparse(a[1], 1, &ok, false);
        if(!ok) return false;
        next_part();
        double v = fval(u);
        if(!isfinite(v)) {                  /* the domain of f(u): u linear in x */
            cx d = cas_diff(u, S_X);
            if(!c_free_of(d, S_X) || c_is(d, 0) || (fletter(u, S_X) >= 0)) return fail("Math ERROR", "Of: a number, or px+q", 1);
            head("Its domain");
            cx x0 = lin1(u, S_X);
            if(k >= 7 && k <= 10) {
                cx x1 = lin1(c_sub(u, c_int(1)), S_X), x2 = lin1(c_add(u, c_int(1)), S_X);
                bool up = fval(d) > 0;
                if(k == 7) { fw(R0 " " GE " 1", u); fw(up ? "x " GE " " R0 : "x " LE " " R0, x1); fa(plab("Domain: "), up ? "x " GE " " R0 : "x " LE " " R0, x1); }
                else {
                    char const *m = k == 8 ? R0 " < x < " R1 : R0 " " LE " x " LE " " R1;
                    fw(k == 8 ? "-1 < " R0 " < 1" : "-1 " LE " " R0 " " LE " 1", u); fw(m, up ? x2 : x1, up ? x1 : x2); fa(plab("Domain: "), m, up ? x2 : x1, up ? x1 : x2);
                }
            }
            else if(k == 4 || k == 5) { fw(R0 " is not 0", u); fa(plab("Domain: "), "all x except " R0, x0); }
            else { fl("Every x: the function takes any number"); answer_text(plab("Domain: all real x")); }
            return !cas_error || fail("Math ERROR", NULL, 1);
        }
        head("Its value");
        double w = k == 0 ? sinh(v) : k == 1 ? cosh(v) : k == 2 ? tanh(v) : k == 3 ? 1 / cosh(v) : k == 4 ? 1 / sinh(v) : k == 5 ? 1 / tanh(v) : k == 6 ? asinh(v) : k == 7 ? acosh(v) : k == 8 ? atanh(v) : k == 9 ? asin(v) : k == 10 ? acos(v) : atan(v);
        if(!isfinite(w)) return fail("Math ERROR", "Outside its domain", 1);
        if(k >= 6) {
            cx r = k > 8 ? sm(c_fn(k == 9 ? F_ASIN : k == 10 ? F_ACOS : F_ATAN, u)) : inv_logs(c_fn(k == 6 ? F_ASINH : k == 7 ? F_ACOSH : F_ATANH, u));
            if(cas_error || fabs(fval(r) - w) > 1e-9 * (1 + fabs(w))) { cas_error = 0; r = c_flt(w); }
            snprintf(b, sizeof b, "%s(" R0 ") = " R1, nm[k]);
            fw(b, u, r);
            S->value(plab("Value="), r);
        }
        else {
            cx ex = sm(c_pow(c_sym(S_E), u)), em = sm(c_div(c_int(1), ex)), one = c_int(1);
            cx sh = sm(c_div(c_sub(ex, em), c_int(2))), co = sm(c_div(c_add(ex, em), c_int(2)));
            cx r = sm(k == 0 ? sh : k == 1 ? co : k == 2 ? c_div(sh, co) : k == 3 ? c_div(one, co) : k == 4 ? c_div(one, sh) : c_div(co, sh));
            fw("e^(" R0 ") = " R1, u, ex);
            if(cas_error || fabs(fval(r) - w) > 1e-9 * (1 + fabs(w))) { cas_error = 0; r = c_flt(w); }
            snprintf(b, sizeof b, "%s(" R0 ") = " R1, nm[k]);
            fw(b, u, r);
            S->value(plab("Value="), r);
        }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}
