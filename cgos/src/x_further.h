/* V110FMPURE: Further Maths (Core Pure) question types for Solve a Question, part of x_furth.c (its rows, heads
   and commands). Listed after every A-level type (x_solve.h's order) and found by their own words only.
   This file: complex numbers, the Argand diagram, matrices, planes, 3D vectors. x_further2.h: the rest.
   Angles are in radians here whatever the setting (the questions' form); an angle between vectors says its unit. */
typedef struct { cx r, i; } cz_t;           /* a complex number's parts */
typedef struct { cx m[12]; int r, c; } fm_t; /* a matrix, row by row */

//--- Complex numbers -----------------------------------------------------------------------

/* e = r + i im, exactly: sums, products, whole powers and e^(..i) taken apart (a complex bottom too) */
static bool cz_mul(cz_t a, cz_t b, cz_t *o)
{
    cx r = c_sub(c_mul(a.r, b.r), c_mul(a.i, b.i)), i = c_add(c_mul(a.r, b.i), c_mul(a.i, b.r));
    o->r = sm_ex(r); o->i = sm_ex(i);
    return o->r && o->i;
}
static bool cz_of(cx e, cz_t *o)
{
    if(cas_error || !e) return false;
    if(c_free_of(e, S_I)) { o->r = e; o->i = c_int(0); return true; }
    int64_t n;
    cz_t a, b;
    switch(c_type(e)) {
    case C_SYM: o->r = c_int(0); o->i = c_int(1); return true;
    case C_ADD:
        a.r = a.i = c_int(0);
        for(int k = 0; k < c_n(e); k++) { if(!cz_of(c_arg(e, k), &b)) return false; a.r = c_add(a.r, b.r); a.i = c_add(a.i, b.i); }
        o->r = sm(a.r); o->i = sm(a.i);
        return !cas_error;
    case C_MUL:
        a.r = c_int(1); a.i = c_int(0);
        for(int k = 0; k < c_n(e); k++) if(!cz_of(c_arg(e, k), &b) || !cz_mul(a, b, &a)) return false;
        *o = a;
        return true;
    case C_POW:
        if(c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == S_E) {       /* e^(a+ib) = e^a(cos b + i sin b) */
            if(!cz_of(c_arg(e, 1), &a)) return false;
            cx m = c_pow(c_sym(S_E), a.r);
            o->r = c_mul(m, c_fn(F_COS, a.i)); o->i = c_mul(m, c_fn(F_SIN, a.i));
            return !cas_error;
        }
        if(!c_integer(c_arg(e, 1), &n) || n == 0 || n > 12 || n < -12 || !cz_of(c_arg(e, 0), &a)) return false;
        b.r = c_int(1); b.i = c_int(0);
        for(int64_t k = 0; k < (n < 0 ? -n : n); k++) if(!cz_mul(b, a, &b)) return false;
        if(n < 0) {
            cx d = sm_ex(c_add(c_mul(b.r, b.r), c_mul(b.i, b.i)));
            if(!d || c_is(d, 0)) return false;
            b.r = sm_div(b.r, d); b.i = sm_div(c_neg(b.i), d);
        }
        *o = b;
        return !cas_error;
    }
    return false;
}
static cx cz_cx(cz_t z) { return c_add(z.r, c_mul(z.i, Ii())); }
static bool cz_num(cz_t z) { return isfinite(fval(z.r)) && isfinite(fval(z.i)); }
static cx cz_mod(cz_t z) { return sm(c_sqrt(sm_ex(c_add(c_mul(z.r, z.r), c_mul(z.i, z.i))))); }
static cx cz_arg(cz_t z) { return fangle(atan2(fval(z.i), fval(z.r))); }

/* modulus and argument with the lines for them; name: z or w */
static void mod_arg(char const *name, cz_t z, cx *R, cx *th)
{
    char b[96];
    *R = cz_mod(z); *th = cz_arg(z);
    double x = fval(z.r), y = fval(z.i);
    /* (a negative number in brackets before its square) */
    snprintf(b, sizeof b, x < 0 && y < 0 ? "|%s| = " RT("(" R0 ")" SQ "+(" R1 ")" SQ) " = " R2 : x < 0 ? "|%s| = " RT("(" R0 ")" SQ "+" R1 SQ) " = " R2
             : y < 0 ? "|%s| = " RT(R0 SQ "+(" R1 ")" SQ) " = " R2 : "|%s| = " RT(R0 SQ "+" R1 SQ) " = " R2, name);
    fw(b, z.r, z.i, *R);
    if(x != 0 && y != 0) {
        cx t = sm_div(z.i, z.r), ac = fangle(atan(fabs(y / x)));
        if(fval(t) < 0) t = sm(c_neg(t));
        fw("tan " AL " = " R0 ", " AL " = " R1, t, ac);
        if(x < 0) fl(y > 0 ? "x<0, y>0: arg = " PIC "-" AL : "x<0, y<0: arg = -" PIC "+" AL);
        else if(y < 0) fl("x>0, y<0: arg = -" AL);
    }
    snprintf(b, sizeof b, "arg(%s) = " R0, name);
    fw(b, *th);
}
/* a+ib as r(cos t + i sin t) and re^(it), as answer rows */
static void polar_rows(char const *name, cx R, cx th)
{
    char l[24];
    snprintf(l, sizeof l, "%s=", name);
    if(c_is(R, 1)) { fw("cos " R1 "+" IU " sin " R1, R, th); fa(plab(l), "cos " R1 "+" IU " sin " R1, R, th); fa(plab(l), "e" SUP(IU R1), R, th); return; }
    if(c_is(th, 0)) return;                 /* a positive number: nothing to add */
    fw(R0 "(cos " R1 "+" IU " sin " R1 ")", R, th);
    fa(plab(l), R0 "(cos " R1 "+" IU " sin " R1 ")", R, th);
    fa(plab(l), R0 "e" SUP(IU R1), R, th);
}

/* Complex number: x+iy, z*, Re, Im, modulus and argument; a second one: zw, z/w; an expression in z */
/* e as a fraction with a complex bottom: top and bottom times the bottom's conjugate, as rows starting with l */
static void conj_rows(char const *l, cx e)
{
    cx top = c_int(1), bot = c_int(1);
    int nf = c_type(e) == C_MUL ? c_n(e) : 1;
    for(int k = 0; k < nf; k++) {
        cx q = c_type(e) == C_MUL ? c_arg(e, k) : e;
        int64_t n;
        if(c_type(q) == C_POW && c_integer(c_arg(q, 1), &n) && n < 0) bot = c_mul(bot, c_pow(c_arg(q, 0), c_int(-n)));
        else top = c_mul(top, q);
    }
    if(c_free_of(bot, S_I)) return;
    cz_t T, B, C, N;
    if(!cz_of(top, &T) || !cz_of(bot, &B)) return;
    C.r = B.r; C.i = c_neg(B.i);
    cx t = cz_cx(T), D = sm_ex(c_add(c_mul(B.r, B.r), c_mul(B.i, B.i)));
    char b[80];
    snprintf(b, sizeof b, c_type(t) == C_ADD ? "%s" FRA("(" R0 ")(" R2 ")", "(" R1 ")(" R2 ")") : "%s" FRA(R0 "\xa9" "(" R2 ")", "(" R1 ")(" R2 ")"), l);
    fw(b, t, cz_cx(B), cz_cx(C));
    if(cz_mul(T, C, &N)) fw("= " FRA(R0, R1), cz_cx(N), D);
}
static bool t_fz(A)
{
    bool ok = true;
    cx e = fparse(a[0], 0, &ok, true), we = a[1][0] ? fparse(a[1], 1, &ok, true) : 0, f = a[2][0] ? fparse(a[2], 2, &ok, true) : 0;
    if(!ok) return false;
    cz_t z, w = { 0, 0 };
    if(!cz_of(e, &z) || (we && !cz_of(we, &w))) return fail("Math ERROR", "z: a+bi, a fraction or re^(i" THETA ")", 0);
    head("In the form x+" IU "y");
    conj_rows("z = ", e);
    if(c_type(e) == C_MUL && !c_free_of(e, S_THETA) && !c_free_of(e, S_E)) {      /* (3-e^(it))(3-e^(-it)) multiplied out */
        cx x = cas_expand(e);
        if(!cas_error && c_type(x) == C_ADD) { fw("Multiply out: " R0, x); fl("e^(" IU THETA ")+e^(-" IU THETA ") = 2 cos " THETA ", e^(" IU THETA ")-e^(-" IU THETA ") = 2" IU " sin " THETA); }
        cas_error = 0;
    }
    fw("z = " R0, cz_cx(z));
    val_p("z=", cz_cx(z));
    cz_t zc = { z.r, sm(c_neg(z.i)) };
    fw("z* = " R0 "   (change the sign of the " IU " part)", cz_cx(zc));
    val_p("z*=", cz_cx(zc));
    fw("Re(z) = " R0 ", Im(z) = " R1, z.r, z.i);
    next_part();
    cx R = 0, th = 0, Rw = 0, tw = 0;
    if(cz_num(z) && (fval(z.r) != 0 || fval(z.i) != 0)) {
        head("Modulus-argument form");
        mod_arg("z", z, &R, &th);
        val_p("|z|=", R);
        val_p("arg(z)=", th);
        polar_rows("z", R, th);
        next_part();
    }
    if(we) {
        cz_t p, q, wi;
        if(cz_num(w) && R && (fval(w.r) != 0 || fval(w.i) != 0)) {
            head("The other number, w");
            mod_arg("w", w, &Rw, &tw);
            polar_rows("w", Rw, tw);
            next_part();
        }
        head("Product zw");
        if(cz_mul(z, w, &p)) { fw("zw = " R0, cz_cx(p)); val_p("zw=", cz_cx(p)); }
        if(Rw) {
            cx t = fangle(remainder(fval(th) + fval(tw), 2 * M_PI)), m = sm(c_mul(R, Rw));
            fl("Multiply the moduli, add the arguments:");
            fw("|zw| = " R0 "\xa9" R1 " = " R2 ", arg = " R3 "+" R4 " = " R5, R, Rw, m, th, tw, t);
            polar_rows("zw", m, t);
        }
        part_head("Quotient z/w");
        cx d = sm_ex(c_add(c_mul(w.r, w.r), c_mul(w.i, w.i)));
        if(d && !c_is(d, 0)) {
            wi.r = sm_div(w.r, d); wi.i = sm_div(c_neg(w.i), d);
            conj_rows("", c_div(cz_cx(z), cz_cx(w)));
            if(cz_mul(z, wi, &q)) { fw(FRA("z", "w") " = " R0, cz_cx(q)); val_p("z/w=", cz_cx(q)); }
            if(Rw) {
                cx t = fangle(remainder(fval(th) - fval(tw), 2 * M_PI)), m = sm_div(R, Rw);
                fl("Divide the moduli, take away the arguments:");
                fw("modulus = " R0 "\xb9" R1 " = " R2 ", arg = " R3 "-" R4 " = " R5, R, Rw, m, th, tw, t);
                polar_rows("z/w", m, t);
            }
        }
        next_part();
    }
    if(f) {
        cz_t v;
        /* W is w when there is one, else z* (Conjg(Z), fparse) */
        bool has_w = we && strchr(a[2], 'W') && !strstr(a[2], "Conjg(W)");
        cx zs = cz_cx(zc), g = cas_subst(cas_subst(f, SZ, e), 21, we ? cz_cx((cz_t){ w.r, sm(c_neg(w.i)) }) : c_sym(21));
        if(has_w && strstr(a[2], "Conjg(Z)")) return fail("Syntax ERROR", "Find: Conjg(Z) or W, not both", 2);
        g = cas_subst(g, 22, has_w ? we : zs);
        if(!cz_of(g, &v)) return fail("Math ERROR", "Find: typed in z, e.g. " IU "z", 2);
        head("Put z in");
        fw("= " R0, cas_subst_raw(cas_subst_raw(f, SZ, e), 22, has_w ? we : zs));
        conj_rows("= ", sm(cas_subst(cas_subst(f, SZ, cz_cx(z)), 22, has_w ? cz_cx(w) : zs)));
        fw("= " R0, cz_cx(v));
        fw("so Re = " R0 ", Im = " R1, v.r, v.i);
        val_p("Value=", cz_cx(v));
        if(c_is(v.i, 0)) { fl("The " IU " part is 0: it is real"); answer_p("It is real"); }
        else { val_p("Re=", v.r); val_p("Im=", v.i); }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

/* z^n = w, every root as re^(it), and where they are on an Argand diagram */
static bool z_power(cx c0, cx cn, int n)
{
    cz_t w;
    if(!cz_of(sm_div(c_neg(c0), cn), &w) || !cz_num(w)) return fail("Math ERROR", "Every number must be given", 0);
    cx R, th;
    cx Z = c_pow(c_sym(SZ), c_int(n));
    head("The right side: modulus, argument");
    fw(R0 " = " R1, Z, cz_cx(w));
    mod_arg("w", w, &R, &th);
    fw(R0 " = " R1 "e" SUP(IU R2), Z, R, th);
    part_head("The roots");
    cx r = sm_ex(c_pow(cas_expand(c_mul(R, R)), c_rat(1, 2 * n)));
    fw("r" SUP(R0) " = " R1 ", so r = " R2, c_int(n), R, r);
    fw(R0 THETA " = " R1 "+2k" PIC ", so " THETA " = " FRA(R1 "+2k" PIC, R0), c_int(n), th);
    double t0 = fval(th);
    double an[24];
    for(int k = 0; k < n; k++) { an[k] = (t0 + 2 * M_PI * k) / n; if(an[k] > M_PI + 1e-9) an[k] -= 2 * M_PI; }
    for(int k = 1; k < n; k++) for(int j = k; j > 0 && an[j] < an[j - 1]; j--) { double t = an[j]; an[j] = an[j - 1]; an[j - 1] = t; }
    bool imag = false, real = false, u1 = c_is(r, 1);
    for(int k = 0; k < n; k++) {
        cx t = fangle(an[k]);
        cx x = sm(c_mul(r, c_fn(F_COS, t))), y = sm(c_mul(r, c_fn(F_SIN, t)));
        bool nice = c_type(t) != C_FLT && fabs(remainder(an[k] * 12 / M_PI, 2)) < 1e-6 ? true : c_type(t) != C_FLT && fabs(remainder(an[k] * 4 / M_PI, 1)) < 1e-6;
        cx c = c_add(x, c_mul(y, Ii()));
        if(u1) { fw(nice ? "z = e" SUP(IU R0) " = " R1 : "z = e" SUP(IU R0) " = cos " R0 "+" IU " sin " R0, t, c); fa(plab("z="), nice ? "e" SUP(IU R0) " = " R1 : "e" SUP(IU R0), t, c); }
        else { fw(nice ? "z = " R0 "e" SUP(IU R1) " = " R2 : "z = " R0 "e" SUP(IU R1), r, t, c); fa(plab("z="), nice ? R0 "e" SUP(IU R1) " = " R2 : R0 "e" SUP(IU R1), r, t, c); }
        if(fabs(cos(an[k])) < 1e-9) imag = true;
        if(fabs(sin(an[k])) < 1e-9) real = true;
    }
    char b[96];
    if(an[0] < -1e-9) {                     /* the question may want 0 <= theta < 2pi */
        cx p[8];
        int q = snprintf(b, sizeof b, "Between 0 and 2" PIC ": " THETA " = "), j = 0;
        if(n <= 8) {
            for(int k = 0; k < n; k++) if(an[k] >= -1e-9) p[j++] = fangle(an[k]);
            for(int k = 0; k < n; k++) if(an[k] < -1e-9) p[j++] = fangle(an[k] + 2 * M_PI);
            for(int k = 0; k < n; k++) q += snprintf(b + q, sizeof b - q, "%s\x06%d", k ? ", " : "", k);
            for(int k = n; k < 8; k++) p[k] = p[0];
            fw(b, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]); fa(plab(""), b, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
        }
        else fl("(for 0 to 2" PIC " add 2" PIC " to the negative angles)");
    }
    part_head("On an Argand diagram");
    static char const *const shape[] = { "triangle", "square", "pentagon", "hexagon", "heptagon", "octagon" };
    fw("On the circle, centre O, radius " R0 ",", r);
    snprintf(b, sizeof b, "%d points, angle " R0 " apart", n);
    fw(b, c_mul(c_rat(2, n), Pi()));
    if(n >= 3 && n <= 8) { snprintf(b, sizeof b, "(a regular %s)", shape[n - 3]); fl(b); }
    for(int k = 0; k < n; k++) {
        char p[2][16];
        double rv = fval(r);
        num(rv * cos(an[k]), 3, p[0], sizeof p[0]);
        num(rv * sin(an[k]), 3, p[1], sizeof p[1]);
        snprintf(b, sizeof b, "Point (%s, %s)", p[0], p[1]);
        fl(b);
    }
    if(imag) fl("Label the one on the Im axis");
    else if(real) fl("Label the one on the Re axis");
    fa(plab("Circle, centre O, radius "), R0, r);
    fl("The sum of the roots is 0");
    return !cas_error || fail("Math ERROR", NULL, 0);
}

/* the roots of a real quadratic az²+bz+c as rows */
static void quad_rows(cx q, int s)
{
    cx c[3];
    if(cas_poly(q, s, c, 2) != 2) return;
    cx D = sm(c_sub(c_mul(c[1], c[1]), c_times(4, c_mul(c[2], c[0]))));
    fw(R0 " = 0", q);
    fw(R0 " = " FRA(R1 "\xe5\xbe" RT(R2), R3), c_sym(s), sm(c_neg(c[1])), D, sm(c_times(2, c[2])));
    cx p = sm_div(c_neg(c[1]), c_times(2, c[2])), h = c_div(c_sqrt(D), c_times(2, c[2]));
    if(fval(D) < 0) h = c_mul(Ii(), c_div(c_sqrt(c_neg(D)), c_times(2, c[2])));
    h = sm(h);
    if(c_is(D, 0)) { val_p("Root ", p); return; }
    val_p("Root ", sm(c_add(p, h)));
    val_p("Root ", sm(c_sub(p, h)));
}
/* two linear equations in one or two letters (both = 0): their values */

/* Equation in z: z^n = w, one with z* (typed W), a real polynomial (with a root given, its letters too) */
/* two equations in z and w (z* typed U or Conjg(Z), w* V): z = a+bi, w = c+di, real and imaginary parts */
static bool fz_two(A)
{
    bool ok = true;
    cx E[4], M[4][5], x[4];
    static int const s[4] = { 0, 1, 2, 3 };
    cx z = c_add(c_sym(0), c_mul(c_sym(1), Ii())), zc = c_sub(c_sym(0), c_mul(c_sym(1), Ii())), w = c_add(c_sym(2), c_mul(c_sym(3), Ii())), wc = c_sub(c_sym(2), c_mul(c_sym(3), Ii()));
    for(int k = 0; k < 2; k++) {
        char t[200];
        int n = 0;
        for(char const *p = a[k * 2]; *p && n < 190; ) {
            if(!strncmp(p, "Conjg(Z)", 8) || !strncmp(p, "Conjg(W)", 8)) { t[n++] = '('; t[n++] = p[6] == 'Z' ? 'U' : 'V'; t[n++] = ')'; p += 8; }
            else t[n++] = *p++;
        }
        t[n] = 0;
        cx e = fparse(t, k * 2, &ok, true);
        cz_t v;
        if(!ok) return false;
        if(c_type(e) != C_REL) return fail("Syntax ERROR", "An equation in Z and W, with =", k * 2);
        e = c_sub(c_arg(e, 0), c_arg(e, 1));
        for(int i = 0; i < 4; i++) if(!c_free_of(e, i)) return fail("Syntax ERROR", "Letters: Z and W, with U for z*\nand V for w*", k * 2);
        e = cas_subst(cas_subst(cas_subst(cas_subst(e, SZ, z), 22, w), 20, zc), 21, wc);
        if(!cz_of(e, &v)) return fail("Math ERROR", "Equations: in z, w, z*, w*", k * 2);
        E[2 * k] = cas_expand(v.r); E[2 * k + 1] = cas_expand(v.i);
        if(cas_error) return fail("Math ERROR", NULL, k * 2);
    }
    head("Put z=a+b" IU ", w=c+d" IU);
    fl("z*=a-b" IU ", w*=c-d" IU);
    for(int k = 0; k < 2; k++) {
        fw(k ? "2nd, real parts: " R0 " = 0" : "1st, real parts: " R0 " = 0", E[2 * k]);
        fw("imaginary parts: " R0 " = 0", E[2 * k + 1]);
    }
    next_part();
    for(int i = 0; i < 4; i++) {
        cx c0 = E[i];
        for(int j = 0; j < 4; j++) {
            M[i][j] = sm(cas_diff(E[i], s[j]));
            for(int l = 0; l < 4; l++) if(!c_free_of(M[i][j], s[l])) return fail("Math ERROR", "Only z, w, z*, w* times numbers", 0);
            c0 = cas_subst(c0, s[j], c_int(0));
        }
        M[i][4] = sm(c_neg(c0));
    }
    for(int c = 0; c < 4; c++) {
        int p = -1;
        for(int i = c; i < 4 && p < 0; i++) if(!c_is(M[i][c], 0)) p = i;
        if(p < 0) return fail("Math ERROR", "Not one answer: the equations\nsay the same, or disagree", 0);
        for(int j = 0; j < 5; j++) { cx t = M[p][j]; M[p][j] = M[c][j]; M[c][j] = t; }
        for(int i = 0; i < 4; i++) {
            if(i == c || c_is(M[i][c], 0)) continue;
            cx f = sm(c_div(M[i][c], M[c][c]));
            for(int j = 0; j < 5; j++) M[i][j] = sm(cas_expand(c_sub(M[i][j], c_mul(f, M[c][j]))));
        }
    }
    head("Solve the four together");
    for(int i = 0; i < 4; i++) { x[i] = sm(c_div(M[i][4], M[i][i])); fw(R0 " = " R1, c_sym(s[i]), x[i]); }
    if(cas_error) return fail("Math ERROR", NULL, 0);
    for(int k = 0; k < 2; k++) {
        cx v = c_add(x[2 * k], c_mul(x[2 * k + 1], Ii()));
        fw(k ? "w = " R0 : "z = " R0, v);
        S->value(plab(k ? "w=" : "z="), v);
    }
    return true;
}
static bool t_fzeq(A)
{
    if(a[2][0]) return fz_two(a);
    bool ok = true;
    cx e = fparse(a[0], 0, &ok, true), k = a[1][0] ? fparse(a[1], 1, &ok, true) : 0;
    if(!ok) return false;
    if(c_type(e) == C_REL) e = c_sub(c_arg(e, 0), c_arg(e, 1));
    int s = !c_free_of(e, SZ) ? SZ : S_X;
    if(s == S_X) { e = cas_subst(e, S_X, c_sym(SZ)); s = SZ; }
    e = cas_expand(e);
    if(cas_error || c_free_of(e, SZ)) return fail("Syntax ERROR", "Equation: in z", 0);
    if(!c_free_of(e, 22)) {                 /* z* : z = x + iy */
        cx X = c_sym(S_X), Y = c_sym(SY);
        cz_t v;
        cx g = cas_subst(cas_subst(e, SZ, c_add(X, c_mul(Y, Ii()))), 22, c_sub(X, c_mul(Y, Ii())));
        if(!cz_of(g, &v)) return fail("Math ERROR", "Equation: in z and z* only", 0);
        head("Put z=x+" IU "y, z*=x-" IU "y");
        fw("Real parts: " R0 " = 0", v.r);
        fw("Imaginary parts: " R0 " = 0", v.i);
        part_head("Solve the two together");
        cx pr[8][2];
        int n = 0;
        cx fi = cas_factor(v.i);
        if(cas_error || !fi) { cas_error = 0; fi = v.i; }
        int nf = c_type(fi) == C_MUL ? c_n(fi) : 1;
        if(nf > 1) fw("Factorise: " R0 " = 0", fi);
        for(int i = 0; i < nf; i++) {
            cx q = c_type(fi) == C_MUL ? c_arg(fi, i) : fi;
            if(c_free_of(q, S_X) && c_free_of(q, SY)) continue;
            int u = !c_free_of(q, SY) ? SY : S_X, o = u == SY ? S_X : SY;
            if(!c_free_of(cas_diff(q, u), u)) { u = o; o = u == SY ? S_X : SY; }
            cx du = cas_diff(q, u);
            if(!c_free_of(du, S_X) || !c_free_of(du, SY) || c_is(du, 0)) return fail("Math ERROR", "Can't solve this one exactly", 0);
            cx uv = sm_div(c_neg(cas_subst(q, u, c_int(0))), du);
            cx g1 = sm_ex(cas_subst(v.r, u, uv));
            if(cas_error) break;
            fw(R0 " = " R1 ": " R2 " = 0", c_sym(u), uv, g1);
            cx sol = cas_solve(g1, o);
            cas_work_reset();
            if(cas_error || !sol) { cas_error = 0; fl("no real solution"); continue; }
            int ns = c_type(sol) == C_LIST ? c_n(sol) : 1, real = 0;
            for(int j = 0; j < ns && n < 8; j++) {
                cx ov = c_type(sol) == C_LIST ? c_arg(sol, j) : sol;
                if(!isfinite(fval(ov))) continue;
                real++;
                cx uu = sm(cas_subst(uv, o, ov));
                pr[n][0] = u == S_X ? uu : ov; pr[n][1] = u == S_X ? ov : uu;
                fw("x = " R0 ", y = " R1, pr[n][0], pr[n][1]);
                n++;
            }
            if(!real) fl("no real solution");
        }
        if(cas_error) return fail("Math ERROR", NULL, 0);
        for(int i = 0; i < n; i++) {
            cx z = c_add(pr[i][0], c_mul(pr[i][1], Ii()));
            fw("z = " R0, z);
            val_p("z=", z);
        }
        if(!n) answer_p("No solution");
        return true;
    }
    cx c[13];
    int n = cas_poly(e, SZ, c, 12);
    if(cas_error || n < 1) { cas_error = 0; return fail("Math ERROR", "Equation: powers of z", 0); }
    if(n >= 2) {
        bool two = true;
        for(int i = 1; i < n; i++) two &= c_is(c[i], 0);
        if(two && !c_is(c[0], 0) && !k) return z_power(c[0], c[n], n);
    }
    bool realc = true;
    for(int i = 0; i <= n; i++) realc &= c_free_of(c[i], S_I);
    if(k) {
        cz_t r, v;
        if(!cz_of(k, &r) || !cz_num(r)) return fail("Math ERROR", "Known root: a number, e.g. 2+" IU, 1);
        int l1 = fletter(e, -1), l2 = l1 < 0 ? -1 : fletter(e, l1);
        if(l1 >= 0) {
            if(!cz_of(cas_subst(e, SZ, k), &v)) return fail("Math ERROR", NULL, 0);
            head("Put the known root in");
            fw("Real parts: " R0 " = 0", v.r);
            fw("Imaginary parts: " R0 " = 0", v.i);
            cx v1 = 0, v2 = 0;
            if(!lin_solve(v.r, v.i, l1, l2, &v1, &v2)) return fail("Math ERROR", "The letters can't be found", 0);
            char b[16];
            snprintf(b, sizeof b, "%c=", l1 + 'a');
            val_p(b, v1);
            fw(R0 " = " R1, c_sym(l1), v1);
            e = cas_subst(e, l1, v1);
            if(l2 >= 0) { snprintf(b, sizeof b, "%c=", l2 + 'a'); val_p(b, v2); fw(R0 " = " R1, c_sym(l2), v2); e = cas_subst(e, l2, v2); }
            e = cas_expand(e);
            next_part();
        }
        if(!cz_of(cas_subst(e, SZ, k), &v) || !c_is(v.r, 0) || !c_is(v.i, 0)) return fail("Math ERROR", "That is not a root", 1);
        head("The other roots");
        cx quo = e, Z = c_sym(SZ);
        if(!c_is(r.i, 0)) {
            cx b = c_sub(r.r, c_mul(r.i, Ii()));
            if(realc) fl("Real coefficients: roots come in conjugate pairs");
            fw("so " R0 " is a root too", b);
            cx m2 = sm_ex(c_add(c_mul(r.r, r.r), c_mul(r.i, r.i)));
            cx q = c_add(c_sub(c_mul(Z, Z), c_mul(c_times(2, r.r), Z)), m2);
            fw("(z-(" R0 "))(z-(" R1 ")) = " R2, k, b, q);
            val_p("Root ", b);
            cx qr = cas_polydiv(e, q, SZ);
            cas_work_reset();
            if(!qr || cas_error || c_type(qr) != C_LIST || !c_is(c_arg(qr, 1), 0)) return fail("Math ERROR", NULL, 0);
            quo = c_arg(qr, 0);
            fw("Divide by it: " R0 " = (" R1 ")(" R2 ")", e, q, quo);
        }
        else {
            cx qr = cas_polydiv(e, c_sub(Z, k), SZ);
            cas_work_reset();
            if(!qr || cas_error || c_type(qr) != C_LIST) return fail("Math ERROR", NULL, 0);
            quo = c_arg(qr, 0);
            fw("Divide by (z-(" R0 ")): " R1, k, quo);
        }
        cx qc[4];
        int d = cas_poly(quo, SZ, qc, 3);
        if(d == 1) { cx v1 = sm_div(c_neg(qc[0]), qc[1]); fw("z = " R0, v1); val_p("Root ", v1); }
        else if(d == 2) quad_rows(quo, SZ);
        else if(d == 3) { cx rs = cas_csolve(quo, SZ, true); take(); for(int i = 0; rs && i < c_n(rs); i++) val_p("Root ", c_arg(rs, i)); }
        return !cas_error || fail("Math ERROR", NULL, 0);
    }
    head("Solve");
    if(n == 2 && realc && fletter(e, -1) < 0) { quad_rows(e, SZ); return !cas_error || fail("Math ERROR", NULL, 0); }
    cx rs = cas_csolve(e, SZ, true);
    if(!rs || cas_error) return fail("Math ERROR", "A letter as well as z: type the known root", 0);
    take();
    for(int i = 0; i < c_n(rs); i++) val_p("z=", c_arg(rs, i));
    return true;
}

/* A regular polygon on the Argand diagram: from one corner (and the centre) the others, their equation and sum,
   its side and area */
static bool t_fpgon(A)
{
    bool ok = true;
    cx ne = fparse(a[0], 0, &ok, false), v = fparse(a[1], 1, &ok, true), c0 = a[2][0] ? fparse(a[2], 2, &ok, true) : c_int(0);
    int64_t n;
    cz_t z, ce, d;
    if(!ok) return false;
    if(!c_integer(ne, &n) || n < 3 || n > 12) return fail("Math ERROR", "Sides: 3 to 12", 0);
    if(!cz_of(v, &z) || !cz_num(z) || !cz_of(c0, &ce) || !cz_num(ce)) return fail("Math ERROR", "A number, e.g. 1 or 2+" IU, 1);
    d.r = sm(c_sub(z.r, ce.r)); d.i = sm(c_sub(z.i, ce.i));
    if(c_is(d.r, 0) && c_is(d.i, 0)) return fail("Math ERROR", "The corner is the centre", 1);
    bool at0 = c_is(ce.r, 0) && c_is(ce.i, 0), one = at0 && c_is(d.r, 1) && c_is(d.i, 0), nice = n == 3 || n == 4 || n == 6 || n == 8 || n == 12;
    cx R = cz_mod(d), ph = c_mul(c_rat(2, n), Pi()), hf = c_mul(c_rat(1, n), Pi());
    char b[120];
    head("From one corner to the next");
    snprintf(b, sizeof b, "Turn by 2" PIC "\xb9%d = " R0 " about the centre: times w", (int)n);
    fw(b, ph);
    fw("w = cos " R0 "+" IU " sin " R0, ph);
    fa(plab("w="), "cos " R0 "+" IU " sin " R0, ph);
    int k = snprintf(b, sizeof b, "%s", one ? "1, w" : at0 ? "z, zw" : "z-c, (z-c)w");
    for(int i = 2; i < n && k < 100; i++) k += snprintf(b + k, sizeof b - k, i == 2 ? ", %sw" SQ : ", %sw\x04%d\x03", one ? "" : at0 ? "z" : "(z-c)", i);
    if(!at0) fl("(c: the centre; add c again at the end)");
    fw(b);
    if(at0) fa(plab(""), b);
    for(int i = 1; i < n; i++) {
        cz_t t = { c_fn(F_COS, c_mul(c_int(i), ph)), c_fn(F_SIN, c_mul(c_int(i), ph)) }, o;
        if(nice && cz_mul(d, t, &o)) {
            cx r = sm_ex(c_add(o.r, ce.r)), m = sm_ex(c_add(o.i, ce.i));
            char const *l = i == 1 ? plab("Corners: ") : "         ";
            if(c_type(cas_expand(m)) == C_ADD && !c_is(r, 0)) { fw("Corner: " R0 "+(" R1 ")" IU, r, m); fa(l, R0 "+(" R1 ")" IU, r, m); }
            else { fw("Corner: " R0, c_add(r, c_mul(m, Ii()))); fa(l, R0, c_add(r, c_mul(m, Ii()))); }
        }
        else {
            double x = fval(d.r), y = fval(d.i), p = 2 * M_PI * i / n, re = x * cos(p) - y * sin(p) + fval(ce.r), im = x * sin(p) + y * cos(p) + fval(ce.i);
            char q[2][24];
            num(re, 5, q[0], sizeof q[0]); num(fabs(im), 5, q[1], sizeof q[1]);
            snprintf(b, sizeof b, "Corner: %s%c%s" IU, q[0], im < 0 ? '-' : '+', q[1]);
            fl(b);
            if(!one) answer_p(b);
        }
    }
    if(at0) {                      /* the same corners as re^(i theta) */
        cx th = cz_arg(d);
        next_part();
        head("In the form re^(" IU THETA ")");
        fw("r = " R0 ", add " R1 " to " THETA " each time (take away 2" PIC " above " PIC ")", R, ph);
        for(int i = 0; i < n; i++) {
            cx t = sm(c_add(th, c_mul(c_int(i), ph)));
            if(fval(t) > M_PI + 1e-9) t = sm(c_sub(t, c_mul(c_int(2), Pi())));
            bool neg = fval(t) < 0;
            char const *f = c_is(t, 0) ? R0 : neg ? R0 "e" SUP("-" IU R1) : R0 "e" SUP(IU R1);
            fw(f, R, neg ? sm(c_neg(t)) : t);
            fa(plab(""), f, R, neg ? sm(c_neg(t)) : t);
        }
    }
    next_part();
    if(cas_error) return fail("Math ERROR", NULL, 1);
    head("The equation they are the roots of");
    snprintf(b, sizeof b, "w\x04%d\x03 = cos 2" PIC "+" IU " sin 2" PIC " = 1", (int)n);
    fw(b);
    fl("so each corner has the same nth power:");
    cz_t p = d;
    bool pw = true;
    for(int i = 1; i < n && pw; i++) { cz_t o; pw = cz_mul(p, d, &o); if(pw) { p = o; p.r = sm_ex(p.r); p.i = sm_ex(p.i); } }
    if(pw && !cas_error) {
        cx lhs = c_pow(at0 ? c_sym(SZ) : c_sub(c_sym(SZ), c0), ne);
        fw(R0 " = " R1, lhs, cz_cx(p));
        fa(plab(""), R0 " = " R1, lhs, cz_cx(p));
    }
    cas_error = 0;
    part_head("Their sum");
    snprintf(b, sizeof b, "1+w+...+w\x04%d\x03 = " FRA("1-w\x04%d\x03", "1-w"), (int)n - 1, (int)n);
    fw(b);
    snprintf(b, sizeof b, "(a geometric series), and w\x04%d\x03 = 1: it is 0", (int)n);
    fw(b);
    cx sum = sm_ex(c_mul(ne, c0));
    if(!at0) fw("so only the centres are left: " R0 "\xa9(" R1 ") = " R2, ne, c0, sum);
    val_p("Sum of the corners=", sum);
    part_head("The length of a side");
    fl(one ? "From 1 to w: |w-1|" : "|w-1| times the centre to corner");
    fw("|w-1|" SQ " = (cos " R0 "-1)" SQ "+sin" SQ " " R0, ph);
    fw("= 2-2cos " R0 " (cos" SQ "+sin" SQ " = 1)", ph);
    fw("cos " R0 " = 1-2sin" SQ " " R1 ":", ph, hf);
    fw("|w-1|" SQ " = 4sin" SQ " " R0 ", |w-1| = 2sin " R0, hf);
    cx R2x = sm(c_times(2, R)), sd = nice ? sm_ex(c_mul(R2x, c_fn(F_SIN, hf))) : 0;
    if(!one) fw("Centre to corner = " R0, R);
    if(sd && !cas_error) { fw("Side = " R0 "\xa9sin " R1 " = " R2, R2x, hf, sd); val_p("Side=", sd); }
    else {
        cas_error = 0;
        snprintf(b, sizeof b, " = %s", dtx(2 * fval(R) * sin(M_PI / n)));
        char t[60];
        snprintf(t, sizeof t, "Side = " R0 " sin " R1 "%s", b);
        fw(t, R2x, hf);
        fa(plab("Side="), R0 " sin " R1, R2x, hf);
    }
    part_head("Its area");
    snprintf(b, sizeof b, "%d triangles, each " FRA("1", "2") "\xa9" R0 SQ "\xa9sin " R1, (int)n);
    fw(b, R, ph);
    cx ar = nice ? sm_ex(c_mul(c_mul(c_rat(n, 2), c_mul(R, R)), c_fn(F_SIN, ph))) : 0;
    if(!ar || cas_error) { cas_error = 0; ar = c_flt(n / 2.0 * fval(R) * fval(R) * sin(2 * M_PI / n)); }
    fw("Area = " R0, ar);
    val_p("Area=", ar);
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- The Argand diagram: loci and regions --------------------------------------------------

typedef struct {
    int kind;                               /* 0 a line, 1 a circle, 2 a half-line */
    cx p, q, r;                             /* the circle's centre and radius, or the half-line's end (r: its angle) */
    cx m, k;                                /* the line y = mx + k (m 0: none, x = k) */
    double th;
    int rel;                                /* 0 = 1 < 2 > 3 <= 4 >=; 5: between two angles, the other one below */
    cx r2, m2, k2;
    double th2, bx, by;                     /* and the second point of |z-p|=|z-q| */
} loc_t;
/* |az+b| or arg(z+b) (typed text's arg( is read as ln( ): the point z is measured from, |a| */
static bool loc_side(cx e, bool *arg, cz_t *p, cx *co)
{
    *co = c_int(1);
    if(c_type(e) == C_MUL && c_n(e) == 2 && c_type(c_arg(e, 0)) == C_NUM) { *co = c_arg(e, 0); e = c_arg(e, 1); }
    if(c_type(e) != C_FN || (c_kind(e) != F_ABS && c_kind(e) != F_LN)) return false;
    *arg = c_kind(e) == F_LN;
    cx u = c_arg(e, 0), al = cas_diff(u, SZ), be = cas_subst(u, SZ, c_int(0));
    if(cas_error || !c_free_of(al, SZ) || c_is(al, 0)) return false;
    cz_t ma;
    if(!cz_of(al, &ma)) return false;
    *co = sm(c_mul(*co, cz_mod(ma)));
    return cz_of(sm_div(c_neg(be), al), p) || cz_of(c_mul(c_neg(be), c_pow(al, c_int(-1))), p);
}
static void pt_txt(char const *l, cx x, cx y) { char b[64]; snprintf(b, sizeof b, "%s(" R0 ", " R1 ")", l); fw(b, x, y); }

static cx near_rat(double v);
/* the line a half-line lies on, y = mx+k; false: x = the end's own */
static bool ray_line(cx ang, cx px, cx py, cx *m, cx *k)
{
    double th = fval(ang);
    *m = 0; *k = px;
    if(fabs(cos(th)) < 1e-9) return false;
    *m = sm(c_div(c_fn(F_SIN, ang), c_fn(F_COS, ang)));
    if(cas_error || c_type(*m) == C_FLT || !c_free_of(*m, S_PI) || c_type(*m) == C_MUL || c_type(*m) == C_POW) { bool e = cas_error; cx q = near_rat(tan(th)); if(q && c_type(q) != C_FLT) { cas_error = 0; *m = q; } else if(e) return false; }
    *k = sm(cas_expand(c_sub(py, c_mul(*m, px))));
    return true;
}
static void ray_says(double th, cx m, cx k, cx px)
{
    if(!m) { fw("x = " R0, k); return; }
    fw(cos(th) > 0 ? "On it: y = " R0 ", x > " R1 : "On it: y = " R0 ", x < " R1, c_add(c_mul(m, c_sym(S_X)), k), px);
    fa(plab("Its equation: "), cos(th) > 0 ? "y = " R0 ", x > " R1 : "y = " R0 ", x < " R1, c_add(c_mul(m, c_sym(S_X)), k), px);
}

static int arc_locus(cx e, cx ang, int f);      /* x_fmopts3.h */
static bool one_locus(char const *txt, int f, loc_t *L)
{
    char s[3][120];
    int n = 0, k = 0, rel = 0, rel2 = 0;
    for(char const *p = txt; *p; p++) {     /* the sides, at the relations */
        if(*p == '<' || *p == '>' || *p == '=') {
            int r = *p == '=' ? 0 : *p == '<' ? 1 : 2;
            if(p[1] == '=') { p++; r += 2; }
            if(n >= 2) return fail("Syntax ERROR", "One condition in each row", f);
            s[n++][k] = 0; k = 0;
            if(n == 1) rel = r; else rel2 = r;
            continue;
        }
        if(k < 118) s[n][k++] = *p;
    }
    s[n][k] = 0;
    if(n < 1) return fail("Syntax ERROR", "Type it as printed: |z-2| = 3", f);
    bool ok = true, g1 = false, g2 = false;
    cx e[3] = { 0 };
    for(int i = 0; i <= n; i++) { e[i] = fparse(s[i], f, &ok, true); if(!ok) return false; }
    cz_t P, Q;
    cx c1, c2;
    if(n == 2) {                            /* a <= arg(z-p) <= b */
        if(!loc_side(e[1], &g1, &P, &c1) || !g1) return fail("Syntax ERROR", "Type it as printed: |z-2| = 3", f);
        head("Half-lines from a point");
        pt_txt("From ", P.r, P.i);
        fw("one at angle " R0 ", one at " R1, e[0], e[2]);
        ray_line(e[0], P.r, P.i, &L->m, &L->k); ray_line(e[2], P.r, P.i, &L->m2, &L->k2);
        L->p = P.r; L->q = P.i; L->r = e[0]; L->r2 = e[2]; L->th = fval(e[0]); L->th2 = fval(e[2]);
        ray_says(L->th, L->m, L->k, P.r); ray_says(L->th2, L->m2, L->k2, P.r);
        fl("Shade between them");
        answer_p("Shade between the"); fa("     ", "angles " R0 " and " R1, e[0], e[2]);
        (void)rel2;
        L->kind = isfinite(L->th) && isfinite(L->th2) && L->th < L->th2 ? 3 : -1;
        L->rel = 5;
        next_part();
        return true;
    }
    if(loc_side(e[1], &g1, &P, &c1) && !loc_side(e[0], &g2, &Q, &c2)) {  /* r >= |z| : turned round */
        cx t = e[0]; e[0] = e[1]; e[1] = t;
        rel = rel == 0 ? 0 : (rel & 1) ? rel + 1 : rel - 1;
    }
    if(!loc_side(e[0], &g1, &P, &c1)) {
        int w = rel || !e[1] ? 0 : arc_locus(e[0], e[1], f);
        L->kind = -1;
        return w > 0 || (!w && fail("Syntax ERROR", "Type it as printed: |z-2| = 3", f));
    }
    L->rel = rel;
    bool less = rel == 1 || rel == 3, strict = rel == 1 || rel == 2;
    char const *edge = strict ? "Draw it dashed (not included)" : "Draw it solid (included)";
    if(g1) {
        L->kind = 2; L->p = P.r; L->q = P.i; L->r = e[1]; L->th = fval(e[1]);
        if(!isfinite(L->th)) return fail("Math ERROR", "The angle, e.g. 3" PIC "/4", f);
        head("A half-line");
        pt_txt("Starts at ", P.r, P.i);
        fw("(not included), at angle " R0 " to the Re axis", e[1]);
        answer_p("Half-line"); fa("     ", "from (" R0 ", " R1 ")", P.r, P.i); fa("     ", "at angle " R0, e[1]);
        ray_line(e[1], P.r, P.i, &L->m, &L->k);
        ray_says(L->th, L->m, L->k, P.r);
        if(rel) { fl(edge); fl(less ? "Shade below it: smaller angles" : "Shade above it: greater angles"); }
        next_part();
        return true;
    }
    if(!loc_side(e[1], &g2, &Q, &c2)) {     /* a circle */
        L->kind = 1; L->p = P.r; L->q = P.i; L->r = sm_div(e[1], c1);
        if(!c_free_of(L->r, SZ)) return fail("Syntax ERROR", "Type it as printed: |z-2| = 3", f);
        head("A circle");
        pt_txt("Centre ", P.r, P.i);
        fw("Radius " R0, L->r);
        fw(R0 " = " R1, c_add(c_powi(c_sub(c_sym(S_X), P.r), 2), c_powi(c_sub(c_sym(SY), P.i), 2)), sm(c_mul(L->r, L->r)));
        answer_p("Circle"); fa("     ", "centre (" R0 ", " R1 ")", P.r, P.i); fa("     ", "radius " R0, L->r);
        if(rel) { fl(edge); fl(less ? "Shade inside" : "Shade outside"); answer_p(less ? "Shade inside" : "Shade outside"); }
        next_part();
        return true;
    }
    if(g2) return fail("Syntax ERROR", "Type it as printed: |z-2| = 3", f);
    if(c_cmp(c1, c2)) {                     /* |z-p| = k|z-q|: a circle */
        cx X = c_sym(S_X), Y = c_sym(SY), k2 = sm(c_mul(c_div(c2, c1), c_div(c2, c1)));
        cx l1 = c_add(c_powi(c_sub(X, P.r), 2), c_powi(c_sub(Y, P.i), 2)), l2 = c_add(c_powi(c_sub(X, Q.r), 2), c_powi(c_sub(Y, Q.i), 2));
        head("A circle");
        fl("Put z=x+" IU "y and square both sides:");
        fw(R0 " = " R1 "(" R2 ")", l1, k2, l2);
        cx d = cas_expand(c_sub(l1, c_mul(k2, l2))), g = cas_diff(cas_diff(d, S_X), S_X);
        d = cas_expand(c_mul(d, c_div(c_int(2), g)));
        fw(R0 " = 0", d);
        cx dx = cas_subst(cas_subst(cas_diff(d, S_X), S_X, c_int(0)), SY, c_int(0)), dy = cas_subst(cas_subst(cas_diff(d, SY), S_X, c_int(0)), SY, c_int(0));
        L->kind = 1; L->p = sm_div(dx, c_int(-2)); L->q = sm_div(dy, c_int(-2));
        cx r2 = sm(c_sub(c_add(c_mul(L->p, L->p), c_mul(L->q, L->q)), cas_subst(cas_subst(d, S_X, c_int(0)), SY, c_int(0))));
        L->r = sm(c_sqrt(r2));
        fw("Centre (" R0 ", " R1 "), radius " R2, L->p, L->q, L->r);
        answer_p("Circle"); fa("     ", "centre (" R0 ", " R1 ")", L->p, L->q); fa("     ", "radius " R0, L->r);
        if(rel) { bool in = less == (fval(k2) < 1); fl(edge); answer_p(in ? "Shade inside" : "Shade outside"); }
        next_part();
        return true;
    }
    /* |z-p| = |z-q|: the perpendicular bisector */
    head("A perpendicular bisector");
    pt_txt("Distance from ", P.r, P.i);
    pt_txt("against distance from ", Q.r, Q.i);
    L->kind = 0; L->p = P.r; L->q = P.i; L->bx = fval(Q.r); L->by = fval(Q.i);
    cx mx = sm_div(c_add(P.r, Q.r), c_int(2)), my = sm_div(c_add(P.i, Q.i), c_int(2));
    cx dx = sm(c_sub(Q.r, P.r)), dy = sm(c_sub(Q.i, P.i));
    pt_txt("Midpoint ", mx, my);
    if(c_is(dy, 0)) { L->m = 0; L->k = mx; fw("Perpendicular: x = " R0, mx); fa(plab("Line "), "x = " R0, mx); }
    else {
        L->m = sm(c_neg(c_div(dx, dy)));
        L->k = sm(c_sub(my, c_mul(L->m, mx)));
        if(!c_is(dx, 0)) fw("Gradient of the join " R0 ", so the line's gradient " R1, sm_div(dy, dx), L->m);
        cx y = c_add(c_mul(L->m, c_sym(S_X)), L->k);
        fw("Line: y = " R0, y);
        fa(plab("Line "), "y = " R0, y);
        fl("It cuts the axes at:");
        fw("(0, " R0 ")", L->k);
        if(!c_is(L->m, 0) && !c_is(L->k, 0)) fw("(" R0 ", 0)", sm_div(c_neg(L->k), L->m));
    }
    if(rel) {
        cz_t N = less ? P : Q;              /* the points nearer this one */
        fl(edge);
        fw("Shade the side with (" R0 ", " R1 ")", N.r, N.i);
        fa(plab("Shade side of "), "(" R0 ", " R1 ")", N.r, N.i);
    }
    next_part();
    return true;
}
/* on a half-line's own side of its end */
static bool on_ray(loc_t const *L, double x, double y)
{
    if(L->kind != 2) return true;
    return (x - fval(L->p)) * cos(L->th) + (y - fval(L->q)) * sin(L->th) > 1e-9;
}
/* V200AQAFM: on a circle, or in the region it bounds: the greatest and least |z|, and arg z */
static void circle_ends(loc_t const *C, char const *txt)
{
    cx d2 = sm(cas_expand(c_add(c_mul(C->p, C->p), c_mul(C->q, C->q)))), d = sm(c_sqrt(d2));
    double D = fval(d), r = fval(C->r);
    bool in = strchr(txt, '<') || strchr(txt, '\x10'), out = strchr(txt, '>') || strchr(txt, '\x12');
    if(cas_error || !isfinite(D) || !isfinite(r) || D < 1e-9 || out) { cas_error = 0; return; }
    head("Greatest and least |z|");
    fw("O to the centre: " RT(R0 SQ "+" R1 SQ) " = " R2, C->p, C->q, d);
    fl("On the line from O through the centre:");
    cx g = sm(c_add(d, C->r)), l = sm(D >= r ? c_sub(d, C->r) : c_sub(C->r, d));
    fw("Greatest |z| = " R0 "+" R1 " = " R2, d, C->r, g);
    S->value(plab("Greatest |z|="), g);
    if(in && D <= r) { fl("O is in the region: least |z| = 0"); answer_text(plab("Least |z|=0")); }
    else { fw(D >= r ? "Least |z| = " R0 "-" R1 " = " R2 : "Least |z| = " R1 "-" R0 " = " R2, d, C->r, l); S->value(plab("Least |z|="), l); }
    if(D > r * (1 + 1e-9)) {
        next_part();
        head("Greatest and least arg z");
        double al = asin(r / D), ph = atan2(fval(C->q), fval(C->p));
        cx a1 = fangle(al), f1 = fangle(ph);
        fl("Where a line from O touches the circle: it is at right angles to the radius");
        fw("sin " "\xe6@" " = " FRA("r", "OC") " = " FRA(R0, R1) ", " "\xe6@" " = " R2, C->r, d, a1);
        fw("arg of the centre = " R0, f1);
        for(int k = 1; k >= -1; k -= 2) {
            cx v = c_type(a1) == C_FLT || c_type(f1) == C_FLT ? c_flt(ph + k * al) : sm(k > 0 ? c_add(f1, a1) : c_sub(f1, a1));
            fw(k > 0 ? "Greatest: " R0 "+" R1 " = " R2 : "Least: " R0 "-" R1 " = " R2, f1, a1, v);
            S->value(plab(k > 0 ? "Greatest arg z=" : "Least arg z="), v);
        }
        fw("O to where it touches: " RT(R0 SQ "-" R1 SQ) " = " R2, d, C->r, sm(c_sqrt(sm(c_sub(d2, c_mul(C->r, C->r))))));
    }
    cas_error = 0;
}
/* is the point in the locus, or in the region it shades? */
static bool loc_has(loc_t const *L, double x, double y)
{
    double dx = x - fval(L->p), dy = y - fval(L->q), g, tol = 1e-7;
    if(L->kind == 1) g = sqrt(dx * dx + dy * dy) - fval(L->r);
    else if(L->kind == 0) g = sqrt(dx * dx + dy * dy) - sqrt((x - L->bx) * (x - L->bx) + (y - L->by) * (y - L->by));
    else {
        if(fabs(dx) + fabs(dy) < tol) return true;          /* its end: as near as wanted */
        double a = atan2(dy, dx), pi2 = 2 * M_PI;
        if(L->rel == 5) return (a > L->th - tol && a < L->th2 + tol) || (a + pi2 > L->th - tol && a + pi2 < L->th2 + tol);
        g = a - L->th;
        if(!L->rel && fabs(g) > M_PI) g = pi2 - fabs(g);
    }
    return !L->rel ? fabs(g) < tol : L->rel & 1 ? g < tol : g > -tol;
}
/* the least and greatest |z| over one locus or two: at a foot from O, on the line through a centre, at a corner */
static void loc_ends(loc_t const *L, int n, bool fresh)
{
    struct { cx x, y; int how, i; } c[20];
    int nc = 0;
    cx z = c_int(0), one = c_int(1);
    struct { cx m, k; } ln[4];
    int li[4], nl = 0;
    loc_t const *C[2];
    int cn = 0;
    #define PT(a, b, h, w) do { if(nc < 20) { c[nc].x = (a); c[nc].y = (b); c[nc].how = (h); c[nc++].i = (w); } } while(0)
    for(int i = 0; i < n; i++) {
        if(L[i].kind == 1) {
            C[cn++] = &L[i];
            cx d = sm(c_sqrt(sm(cas_expand(c_add(c_mul(L[i].p, L[i].p), c_mul(L[i].q, L[i].q))))));
            if(fval(d) > 1e-9) for(int k = -1; k <= 1; k += 2) { cx t = sm(c_add(one, c_mul(c_int(k), c_div(L[i].r, d)))); PT(sm(cas_expand(c_mul(L[i].p, t))), sm(cas_expand(c_mul(L[i].q, t))), 1, i); }
            continue;
        }
        ln[nl].m = L[i].m; ln[nl].k = L[i].k; li[nl++] = i;
        if(L[i].kind == 3) { ln[nl].m = L[i].m2; ln[nl].k = L[i].k2; li[nl++] = i; }
        if(L[i].kind) PT(L[i].p, L[i].q, 3, i);
    }
    PT(z, z, 0, 0);
    for(int i = 0; i < nl; i++) {
        cx m = ln[i].m, k = ln[i].k;
        if(!m) PT(k, z, 2, i);
        else { cx b = sm(c_add(one, c_mul(m, m))); PT(sm(c_div(c_neg(c_mul(m, k)), b)), sm(c_div(k, b)), 2, i); }
        for(int j = 0; j < cn; j++) {       /* the line and the circle */
            cx p = C[j]->p, q = C[j]->q, r2 = c_mul(C[j]->r, C[j]->r);
            if(!m) { cx h = sm(cas_expand(c_sub(r2, c_mul(c_sub(k, p), c_sub(k, p))))); if(fval(h) >= 0) for(int s = -1; s <= 1; s += 2) PT(k, sm(c_add(q, c_mul(c_int(s), c_sqrt(h)))), 4, i); continue; }
            cx A2 = c_add(one, c_mul(m, m)), e = c_sub(k, q), B2 = c_sub(c_mul(m, e), p), C2 = c_sub(c_add(c_mul(p, p), c_mul(e, e)), r2);
            cx D = sm(cas_expand(c_sub(c_mul(B2, B2), c_mul(A2, C2))));
            if(fval(D) >= 0) for(int s = -1; s <= 1; s += 2) { cx x = sm(c_div(c_add(c_neg(B2), c_mul(c_int(s), sm(c_sqrt(D)))), A2)); PT(x, sm(cas_expand(c_add(c_mul(m, x), k))), 4, i); }
        }
        for(int j = 0; j < i; j++) {
            if(li[i] == li[j]) continue;
            cx m1 = ln[j].m, k1 = ln[j].k, x;
            if(!m && !m1) continue;
            if(!m) x = k; else if(!m1) x = k1;
            else { cx dm = sm(c_sub(m, m1)); if(c_is(dm, 0)) continue; x = sm(c_div(c_sub(k1, k), dm)); }
            PT(x, sm(cas_expand(m ? c_add(c_mul(m, x), k) : c_add(c_mul(m1, x), k1))), 4, i);
        }
    }
    #undef PT
    int lo = -1, hi = -1;
    double dl = 1e99, dh = -1;
    for(int i = 0; i < nc; i++) {
        double x = c[i].x ? fval(c[i].x) : NAN, y = c[i].y ? fval(c[i].y) : NAN, d = sqrt(x * x + y * y);
        if(!isfinite(d)) continue;
        bool in = true;
        for(int j = 0; j < n; j++) in = in && loc_has(&L[j], x, y);
        if(!in) continue;
        if(d < dl - 1e-9) { dl = d; lo = i; }
        if(d > dh + 1e-9) { dh = d; hi = i; }
    }
    if(cas_error || lo < 0) { cas_error = 0; return; }
    bool shut = false;
    for(int i = 0; i < n; i++) if(L[i].kind == 1 && L[i].rel != 2 && L[i].rel != 4) shut = true;
    for(int t = 0; t < (shut ? 2 : 1); t++) {
        int w = t ? hi : lo;
        cx x = c[w].x, y = c[w].y, d = sm(c_sqrt(sm(cas_expand(c_add(c_mul(x, x), c_mul(y, y))))));
        if(t || !fresh) next_part();
        head(t ? "Greatest |z|" : "Least |z|");
        fl("|z| is how far z is from O");
        if(c[w].how == 0) fl("O itself is in the region");
        if(c[w].how == 1) fl("On the line from O through the centre:");
        if(c[w].how == 3) fl("At the end of the half-line:");
        if(c[w].how == 4) fl("At a corner, where two edges cross:");
        if(c[w].how == 2) {
            cx m = ln[c[w].i].m, k = ln[c[w].i].k;
            fl("The perpendicular from O to the line:");
            if(m && !c_is(m, 0)) { fw("y = " R0 " and y = " R1, c_add(c_mul(m, c_sym(S_X)), k), sm(c_div(c_neg(c_sym(S_X)), m))); fl("They cross at:"); }
        }
        fw("x = " R0 ", y = " R1, x, y);
        fw("|z| = " RT("x" SQ "+y" SQ) " = " R0, d);
        S->value(plab(t ? "Greatest |z|=" : "Least |z|="), d);
        if(c_type(sm(x)) == C_NUM && c_type(sm(y)) == C_NUM) fa("     ", "at z = " R0, c_add(x, c_mul(y, Ii())));
        else { bool neg = fval(y) < 0; fa("     ", neg ? "at z = " R0 "-" IU "(" R1 ")" : "at z = " R0 "+" IU "(" R1 ")", x, neg ? sm(cas_expand(c_neg(y))) : y); }
    }
    cas_error = 0;
}
static bool t_floci(A)
{
    loc_t L[2] = { { 0 } };
    if(!one_locus(a[0], 0, &L[0])) return false;
    if(!a[1][0]) { if(L[0].kind == 1) circle_ends(&L[0], a[0]); else if(L[0].kind >= 0) loc_ends(L, 1, true); return true; }
    if(!one_locus(a[1], 1, &L[1])) return false;
    if(L[0].kind < 0 || L[1].kind < 0) return true;
    if(L[0].kind == 3 || L[1].kind == 3) { loc_ends(L, 2, true); return true; }
    bool region = L[0].rel || L[1].rel;
    cx X = c_sym(S_X), Y = c_sym(SY), px[2], py[2];
    int np = 0;
    head("Where they meet");
    loc_t *C = L[0].kind == 1 ? &L[0] : L[1].kind == 1 ? &L[1] : NULL, *N = C == &L[0] ? &L[1] : &L[0];
    loc_t both;
    if(C && N->kind == 1) {                 /* two circles: take one from the other */
        fl("Take one circle from the other:");
        cx d = cas_expand(c_sub(c_add(c_powi(c_sub(X, C->p), 2), c_powi(c_sub(Y, C->q), 2)), c_add(c_powi(c_sub(X, N->p), 2), c_powi(c_sub(Y, N->q), 2))));
        d = cas_expand(c_sub(d, c_sub(c_mul(C->r, C->r), c_mul(N->r, N->r))));
        fw(R0 " = 0", d);
        cx dy = cas_diff(d, SY), dx = cas_diff(d, S_X);
        both.kind = 0;
        if(c_is(dy, 0) && c_is(dx, 0)) return fail("Math ERROR", "The circles have the same centre", 1);
        if(c_is(dy, 0)) { both.m = 0; both.k = sm_div(c_neg(cas_subst(d, S_X, c_int(0))), dx); }
        else { both.m = sm(c_neg(c_div(dx, dy))); both.k = sm_div(c_neg(cas_subst(cas_subst(d, S_X, c_int(0)), SY, c_int(0))), dy); }
        N = &both;
    }
    if(C) {
        cx lx = N->m ? X : N->k, ly = N->m ? c_add(c_mul(N->m, X), N->k) : Y;
        int s = N->m ? S_X : SY;
        cx r2 = sm(c_mul(C->r, C->r));
        if(N->m) fw("y = " R0 " into the circle:", ly); else fw("x = " R0 " into the circle:", lx);
        fw("(" R0 ")" SQ "+(" R1 ")" SQ " = " R2, c_sub(lx, C->p), c_sub(ly, C->q), r2);
        cx q = cas_expand(c_sub(c_add(c_powi(c_sub(lx, C->p), 2), c_powi(c_sub(ly, C->q), 2)), r2));
        fw(R0 " = 0", q);
        cx c[3];
        if(cas_error || cas_poly(q, s, c, 2) != 2) return fail("Math ERROR", NULL, 0);
        cx D = sm_ex(c_sub(c_mul(c[1], c[1]), c_times(4, c_mul(c[2], c[0]))));
        double dv = fval(D);
        fw("Discriminant = " R0, D);
        cx sol = dv < -1e-12 ? 0 : cas_solve(q, s);
        cas_work_reset();
        if(dv < -1e-12) { fl("Negative: they do not meet"); answer_p("They do not meet"); return true; }
        if(!sol || cas_error) return fail("Math ERROR", NULL, 0);
        int ns = c_type(sol) == C_LIST ? c_n(sol) : 1;
        if(ns == 1) fl("0: they touch, at one point only");
        for(int i = 0; i < ns && np < 2; i++) {
            cx v = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
            cx x = N->m ? v : lx, y = N->m ? sm_ex(cas_subst(ly, S_X, v)) : v;
            if(!on_ray(&L[0], fval(x), fval(y)) || !on_ray(&L[1], fval(x), fval(y))) { fw("x = " R0 ", y = " R1 ": not on the half-line", x, y); continue; }
            px[np] = x; py[np++] = y;
        }
        if(ns == 1 && np == 1) {
            fw("x = " R0 ", y = " R1, px[0], py[0]);
            fw("So the only value is z = " R0, c_add(px[0], c_mul(py[0], Ii())));
            val_p("Only value: z=", c_add(px[0], c_mul(py[0], Ii())));
            return true;
        }
    }
    else {                                  /* two lines */
        cx x, y;
        if(!L[0].m && !L[1].m) return fail("Math ERROR", "The lines are parallel", 1);
        if(!L[0].m || !L[1].m) { loc_t *V = !L[0].m ? &L[0] : &L[1], *O = !L[0].m ? &L[1] : &L[0]; x = V->k; y = sm(c_add(c_mul(O->m, x), O->k)); }
        else {
            cx dm = sm(c_sub(L[0].m, L[1].m));
            if(c_is(dm, 0)) return fail("Math ERROR", "The lines are parallel", 1);
            fw(R0 " = " R1, c_add(c_mul(L[0].m, X), L[0].k), c_add(c_mul(L[1].m, X), L[1].k));
            x = sm_div(c_sub(L[1].k, L[0].k), dm); y = sm_ex(c_add(c_mul(L[0].m, x), L[0].k));
        }
        if(on_ray(&L[0], fval(x), fval(y)) && on_ray(&L[1], fval(x), fval(y))) { px[np] = x; py[np++] = y; }
        else fw("x = " R0 ", y = " R1 ": not on the half-line", x, y);
    }
    if(!np) { answer_p("They do not meet"); return true; }
    for(int i = 0; i < np; i++) {
        fw("x = " R0 ", y = " R1 ", so z = " R2, px[i], py[i], c_add(px[i], c_mul(py[i], Ii())));
        val_p("Meet at z=", c_add(px[i], c_mul(py[i], Ii())));
    }
    if(region) loc_ends(L, 2, false);
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Matrices ------------------------------------------------------------------------------

static cx mat_at(fm_t const *m, int r, int c) { return m->m[r * m->c + c]; }
static fm_t fm_mul(fm_t const *a, fm_t const *b)
{
    fm_t p = { { 0 }, a->r, b->c };
    for(int i = 0; i < a->r; i++) for(int j = 0; j < b->c; j++) {
        cx s = c_int(0);
        for(int k = 0; k < a->c; k++) s = c_add(s, c_mul(mat_at(a, i, k), mat_at(b, k, j)));
        p.m[i * p.c + j] = sm_ex(s);
    }
    return p;
}
static bool mat_same(fm_t const *a, fm_t const *b)
{
    if(a->r != b->r || a->c != b->c) return false;
    for(int i = 0; i < a->r * a->c; i++) if(!c_is(sm_ex(c_sub(a->m[i], b->m[i])), 0)) return false;
    return true;
}
/* a row of text with a matrix at each '#' */
static expr_t *mat_expr(char const *t, va_list ap)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return NULL;
    cursor_t c = { e, 0 };
    char b[96];
    int k = 0;
    bool low = cas_show_lower;
    cas_show_lower = true;
    for(char const *p = t; ; p++) {
        if(*p && *p != '#') { if(k < 95) b[k++] = *p; continue; }
        b[k] = 0; k = 0;
        c.e = e; c.pos = e->n;
        if(b[0]) m2_insert_string(&c, b);
        if(!*p) break;
        fm_t const *m = va_arg(ap, fm_t const *);
        c.e = e; c.pos = e->n;
        int at = e->n;
        m2_insert_grid(&c, m->r, m->c);
        for(int i = 0; i < m->r * m->c && at < e->n; i++) cas_show(m->m[i], m2_grid_cell(&e->it[at], i));
    }
    cas_show_lower = low;
    return e;
}
static void mw(char const *t, ...)
{
    if(cas_error) return;
    va_list ap;
    va_start(ap, t);
    expr_t *e = mat_expr(t, ap);
    va_end(ap);
    if(e) xsi_row(e, false);
}
static void ma(char const *l, char const *t, ...)
{
    if(cas_error) return;
    char b[96];
    snprintf(b, sizeof b, "%s%s", l, t);
    va_list ap;
    va_start(ap, t);
    expr_t *e = mat_expr(b, ap);
    va_end(ap);
    if(e) S->shown(NULL, e);
}
/* the rows typed a,b or a,b,c from field f; 0 rows: empty. Points typed (0,0),(1,0).. in one row are its columns */
static bool mat_read(A, int f, fm_t *m)
{
    m->r = m->c = 0;
    bool ok = true;
    if(a[f][0] == '(' && !a[f + 1][0] && strstr(a[f], "),(")) {
        char const *s = a[f];
        cx v[4][3];
        int n = 0, d = 0;
        while(*s == '(' && n < 4) {
            int k = 0;
            for(s++; k < 3; ) { cx e = cas_parse_arg(&s); if(!e || cas_error) break; v[n][k++] = e; if(*s != ',') break; s++; }
            if(cas_error || *s != ')' || k < 2 || (n && k != d)) return fail("Syntax ERROR", "Points: (0,0),(1,0),(1,1)", f);
            d = k; n++; s++;
            if(*s == ',') s++;
        }
        if(*s) return fail("Syntax ERROR", "Points: up to 4", f);
        m->r = d; m->c = n;
        for(int i = 0; i < n; i++) for(int j = 0; j < d; j++) m->m[j * n + i] = v[i][j];
        return true;
    }
    for(int r = 0; r < 3 && a[f + r][0]; r++) {
        char const *s = a[f + r];
        int n = 0;
        while(1) {
            cx v = cas_parse_arg(&s);
            if(!v || cas_error || n >= 4 || (*s && *s != ',')) return fail("Syntax ERROR", "Each row as 1,2 or 1,2,3", f + r);
            if(r && n >= m->c) return fail("Dimension ERROR", "Each row the same length", f + r);
            m->m[r * m->c + n++] = v;
            if(!*s) break;
            s++;
        }
        if(!r) m->c = n;
        else if(n != m->c) return fail("Dimension ERROR", "Each row the same length", f + r);
        m->r++;
        (void)ok;
    }
    return true;
}
/* e, or the whole number it is for every x (cosh^2 - sinh^2 = 1) */
static cx hyp_tidy(cx e)
{
    double q = 0;
    if(!e || cas_error || c_free_of(e, S_X)) return e;
    for(int i = 0; i < 3; i++) {
        double v[S_COUNT], r;
        for(int k = 0; k < S_COUNT; k++) v[k] = NAN;
        v[S_X] = 0.3 + 0.55 * i;
        r = cas_eval(e, v);
        if(!isfinite(r) || (i ? fabs(r - q) > 1e-9 : fabs(r - round(r)) > 1e-9)) return e;
        q = r;
    }
    return c_int((int64_t)llround(q));
}
static cx det_of(fm_t const *m)
{
    cx const *v = m->m;
    if(m->r == 2) return hyp_tidy(sm_ex(c_sub(c_mul(v[0], v[3]), c_mul(v[1], v[2]))));
    cx s = c_int(0);
    for(int k = 0; k < 3; k++) {
        int p = k == 0 ? 1 : 0, q = k == 2 ? 1 : 2;
        cx t = c_mul(v[k], c_sub(c_mul(v[3 + p], v[6 + q]), c_mul(v[3 + q], v[6 + p])));
        s = k == 1 ? c_sub(s, t) : c_add(s, t);
    }
    return sm_ex(s);
}
/* det's lines */
static cx det_lines(char const *name, fm_t const *m)
{
    cx const *v = m->m, d = det_of(m);
    char b[80];
    if(m->r == 2) { snprintf(b, sizeof b, "det %s = " R0 "\xa9" R1 "-" R2 "\xa9" R3 " = " R4, name); fw(b, v[0], v[3], v[1], v[2], d); return d; }
    cx mi[3];
    for(int k = 0; k < 3; k++) {
        int p = k == 0 ? 1 : 0, q = k == 2 ? 1 : 2;
        mi[k] = sm_ex(c_sub(c_mul(v[3 + p], v[6 + q]), c_mul(v[3 + q], v[6 + p])));
    }
    snprintf(b, sizeof b, "det %s = " R0 "(" R1 ")-" R2 "(" R3 ")+" R4 "(" R5 ")", name);
    fw(b, v[0], mi[0], v[1], mi[1], v[2], mi[2]);
    fw("= " R0, d);
    return d;
}
/* cofactors, and the transposed (adjugate) */
static void cofactors(fm_t const *m, fm_t *co, fm_t *adj)
{
    *co = *adj = *m;
    int n = m->r;
    if(n == 2) { co->m[0] = m->m[3]; co->m[1] = sm(c_neg(m->m[2])); co->m[2] = sm(c_neg(m->m[1])); co->m[3] = m->m[0]; }
    else for(int i = 0; i < 3; i++) for(int j = 0; j < 3; j++) {
        int r1 = i == 0 ? 1 : 0, r2 = i == 2 ? 1 : 2, c1 = j == 0 ? 1 : 0, c2 = j == 2 ? 1 : 2;
        cx d = c_sub(c_mul(mat_at(m, r1, c1), mat_at(m, r2, c2)), c_mul(mat_at(m, r1, c2), mat_at(m, r2, c1)));
        co->m[i * 3 + j] = sm_ex((i + j) & 1 ? c_neg(d) : d);
    }
    for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) adj->m[j * n + i] = co->m[i * n + j];
}
static bool quiet_inv;                      /* in the Working only */
static void inverse_lines(char const *name, fm_t const *m, cx d, fm_t *adj)
{
    fm_t co;
    char b[80];
    cofactors(m, &co, adj);
    if(m->r == 3) { mw("Cofactors: #", &co); mw("Transposed: #", adj); }
    if(c_is(d, 0)) { fl("det = 0: singular, no inverse"); snprintf(b, sizeof b, "%s has no inverse (det=0)", name); answer_p(b); return; }
    expr_t *e = NULL;
    for(int w = 0; w < 2 - quiet_inv; w++) {            /* 1/det (adjugate), in the Working and as the answer */
        snprintf(b, sizeof b, "%s%s" "\xe5\xca" " = ", w ? plab("") : "", name);
        e = text_row(b);
        if(!e) return;
        cursor_t c = { e, e->n };
        cas_work_reset();
        if(!c_is(d, 1)) {
            expr_t *f = m2_new(NULL, 0, false);
            cas_work_text("", FRA("1", R0), (cx[]){ d }, 1);
            if(f) { bool low = cas_show_lower; cas_show_lower = true; cas_work_row_expr(0, f); cas_show_lower = low; m2_insert_expr(&c, f); }
            m2_free(f);
        }
        cas_work_reset();
        c.e = e; c.pos = e->n;
        int at = e->n;
        m2_insert_grid(&c, adj->r, adj->c);
        bool low = cas_show_lower;
        cas_show_lower = true;
        for(int i = 0; i < adj->r * adj->c; i++) cas_show(adj->m[i], m2_grid_cell(&e->it[at], i));
        cas_show_lower = low;
        if(w) S->shown(NULL, e); else xsi_row(e, false);
    }
}
/* the plane's transformation of a 2 x 2 matrix of numbers in words; false: no single one */
static bool transf_name(double const *v, char *o, int size)
{
    double a = v[0], b = v[1], c = v[2], d = v[3], D = a * d - b * c;
    #define EQ(p, q) (fabs((p) - (q)) < 1e-9)
    if(EQ(a, 1) && EQ(d, 1) && EQ(b, 0) && EQ(c, 0)) { snprintf(o, size, "No change (identity)"); return true; }
    if(EQ(b, 0) && EQ(c, 0)) {
        if(EQ(a, -1) && EQ(d, -1)) snprintf(o, size, "Rotation 180" DEG " about O");
        else if(EQ(a, 1) && EQ(d, -1)) snprintf(o, size, "Reflection in the x-axis");
        else if(EQ(a, -1) && EQ(d, 1)) snprintf(o, size, "Reflection in the y-axis");
        else if(EQ(a, d)) snprintf(o, size, "Enlargement, centre O, scale factor %s", dtx(a));
        else if(EQ(d, 1)) snprintf(o, size, "Stretch parallel to the x-axis, scale factor %s", dtx(a));
        else if(EQ(a, 1)) snprintf(o, size, "Stretch parallel to the y-axis, scale factor %s", dtx(d));
        else snprintf(o, size, "Stretch: %s parallel to the x-axis, %s parallel to the y-axis", dtx(a), dtx(d));
        return true;
    }
    if(EQ(a, 0) && EQ(d, 0) && EQ(b, 1) && EQ(c, 1)) { snprintf(o, size, "Reflection in y=x"); return true; }
    if(EQ(a, 0) && EQ(d, 0) && EQ(b, -1) && EQ(c, -1)) { snprintf(o, size, "Reflection in y=-x"); return true; }
    if(EQ(a, 1) && EQ(d, 1) && EQ(c, 0)) { snprintf(o, size, "Shear, x-axis fixed, (0, 1) goes to (%s, 1)", dtx(b)); return true; }
    if(EQ(a, 1) && EQ(d, 1) && EQ(b, 0)) { snprintf(o, size, "Shear, y-axis fixed, (1, 0) goes to (1, %s)", dtx(c)); return true; }
    if(EQ(a, d) && EQ(b, -c) && D > 0) {
        double k = sqrt(D), t = atan2(c, a) * 180 / M_PI;
        char const *w = t >= 0 ? "anticlockwise" : "clockwise";
        if(EQ(k, 1)) snprintf(o, size, "Rotation %s" DEG " %s about O", dtx(fabs(t)), w);
        else snprintf(o, size, "Rotation %s" DEG " %s about O, and enlargement, scale factor %s", dtx(fabs(t)), w, dtx(k));
        return true;
    }
    if(EQ(a, -d) && EQ(b, c) && EQ(D, -1)) {
        double t = atan2(c, a) / 2, m = tan(t);
        snprintf(o, size, "Reflection in y=%sx (at %s" DEG ")", dtx(m), dtx(t * 180 / M_PI));
        return true;
    }
    #undef EQ
    return false;
}
/* a long line cut at spaces for the headline's width */
static void say(char const *t, bool work)
{
    char b[48];
    bool first = true;
    while(*t) {
        size_t n = strlen(t);
        if(n > (first ? 30 : 34)) { n = first ? 30 : 34; while(n > 8 && t[n] != ' ') n--; }
        memcpy(b, t, n); b[n] = 0;
        if(work) fl(b); else answer_text(first ? plab(b) : b);
        t += n;
        while(*t == ' ') t++;
        first = false;
    }
}
static bool mat_num(fm_t const *m, double *v)
{
    for(int i = 0; i < m->r * m->c; i++) { v[i] = fval(m->m[i]); if(!isfinite(v[i])) return false; }
    return true;
}
/* the same for letters: a shear, a stretch, an enlargement, a turn through an angle */
static bool letter_name(char const *name, fm_t const *m)
{
    char h[32];
    if(m->r != 2) return false;
    cx a = m->m[0], b = m->m[1], c = m->m[2], d = m->m[3];
    bool dg = c_is(b, 0) && c_is(c, 0), x1 = c_is(a, 1), y1 = c_is(d, 1);
    int what = x1 && y1 && c_is(c, 0) ? 1 : x1 && y1 && c_is(b, 0) ? 2 : dg && !c_cmp(a, d) ? 3 : dg && y1 ? 4 : dg && x1 ? 5
             : !c_cmp(a, d) && c_type(a) == C_FN && c_kind(a) == F_COS && !c_cmp(c, c_fn(F_SIN, c_arg(a, 0))) && !c_cmp(b, sm(c_neg(c))) ? 6 : 0;
    if(!what) return false;
    snprintf(h, sizeof h, "What %s does", name);
    head(h);
    fw("(1, 0) goes to (" R0 ", " R1 "), its 1st column", a, c);
    fw("(0, 1) goes to (" R0 ", " R1 "), its 2nd column", b, d);
    static char const *const nm[7][2] = { { 0 }, { "Shear, x-axis fixed", "(0, 1) goes to (" R0 ", 1)" }, { "Shear, y-axis fixed", "(1, 0) goes to (1, " R0 ")" },
        { "Enlargement, centre O", "scale factor " R0 }, { "Stretch, parallel to x", "scale factor " R0 }, { "Stretch, parallel to y", "scale factor " R0 }, { "Rotation about O", "angle " R0 ", anticlockwise" } };
    cx v = what == 1 ? b : what == 2 ? c : what == 5 ? d : what == 6 ? c_arg(a, 0) : a;
    fl(what == 1 ? "Shear with the x-axis fixed (every point of it stays)," : what == 2 ? "Shear with the y-axis fixed (every point of it stays)," : what == 4 ? "Stretch parallel to the x-axis," : what == 5 ? "Stretch parallel to the y-axis," : nm[what][0]);
    fw(nm[what][1], v);
    static char const *const an[7][2] = { { 0 }, { "Shear", "x-axis fixed" }, { "Shear", "y-axis fixed" }, { "Enlargement", "centre O" }, { "Stretch", "parallel to x-axis" }, { "Stretch", "parallel to y-axis" }, { "Rotation about O", "anticlockwise" } };
    char ab[32];
    snprintf(ab, sizeof ab, "   %s", an[what][1]);
    answer_p(an[what][0]);
    answer_text(ab);
    fa("   ", what == 1 ? "(0,1)\xe6\x91(" R0 ",1)" : what == 2 ? "(1,0)\xe6\x91(1," R0 ")" : what == 6 ? "angle " R0 : "scale factor " R0, v);
    next_part();
    return true;
}
static void name_part(char const *name, fm_t const *m)
{
    double v[9];
    char t[128], h[32];
    if(m->r != 2) return;
    if(!mat_num(m, v)) { letter_name(name, m); return; }
    snprintf(h, sizeof h, "What %s does", name);
    head(h);
    fw("(1, 0) goes to (" R0 ", " R1 "), its 1st column", m->m[0], m->m[2]);
    fw("(0, 1) goes to (" R0 ", " R1 "), its 2nd column", m->m[1], m->m[3]);
    fw("(1, 1) goes to (" R0 ", " R1 ")", sm(c_add(m->m[0], m->m[1])), sm(c_add(m->m[2], m->m[3])));
    if(transf_name(v, t, sizeof t)) { say(t, false); say(t, true); next_part(); return; }
    /* two of them: S after R, for a simple R */
    static signed char const pre[7][4] = { { 1, 0, 0, -1 }, { -1, 0, 0, 1 }, { 0, 1, 1, 0 }, { 0, -1, -1, 0 }, { 0, -1, 1, 0 }, { 0, 1, -1, 0 }, { -1, 0, 0, -1 } };
    double D = v[0] * v[3] - v[1] * v[2];
    for(int k = 0; k < 9; k++) {
        double r[4];
        if(k < 7) for(int i = 0; i < 4; i++) r[i] = pre[k][i];
        else { r[1] = r[2] = 0; r[0] = k == 7 ? D : 1; r[3] = k == 7 ? 1 : D; }
        double dr = r[0] * r[3] - r[1] * r[2];
        if(fabs(dr) < 1e-9 || fabs(D) < 1e-9) continue;
        double q[4] = { r[3] / dr, -r[1] / dr, -r[2] / dr, r[0] / dr };
        double s[4] = { v[0] * q[0] + v[1] * q[2], v[0] * q[1] + v[1] * q[3], v[2] * q[0] + v[3] * q[2], v[2] * q[1] + v[3] * q[3] };
        char t1[128], t2[128];
        if(!transf_name(s, t2, sizeof t2) || !transf_name(r, t1, sizeof t1) || strstr(t2, "No change") || strstr(t1, "No change")) continue;
        fm_t R = { { 0 }, 2, 2 }, Sm = R;
        for(int i = 0; i < 4; i++) { R.m[i] = c_flt(r[i]); Sm.m[i] = c_flt(s[i]); if(r[i] == floor(r[i])) R.m[i] = c_int((int64_t)r[i]); if(fabs(s[i] - round(s[i])) < 1e-9) Sm.m[i] = c_int(llround(s[i])); }
        snprintf(t, sizeof t, "First: %s", t1); say(t, false); say(t, true);
        snprintf(t, sizeof t, "Then: %s", t2); say(t, false); say(t, true);
        fl("(the first one on the right)");
        mw("## = #", &Sm, &R, m);
        next_part();
        return;
    }
    answer_p("Not one simple"); answer_text("     transformation");
    next_part();
}
/* invariant points and lines of a 2 x 2 matrix */
static void invariant_part(fm_t const *m)
{
    cx a = m->m[0], b = m->m[1], c = m->m[2], d = m->m[3], X = c_sym(S_X), M = c_sym(12), K = c_sym(2);
    int lm = 12, l = -1;
    for(int i = 0; i < 4; i++) if(l < 0) l = fletter(m->m[i], -1);
    if(l == 12) { lm = 18; M = c_sym(18); }                 /* the matrix has an m: the gradient is s */
    if(l == 2) K = c_sym(10);
    head("Invariant lines");
    cx y = c_add(c_mul(M, X), K);
    fw("A point on y = " R0 ":", y);
    cx x1 = c_add(c_mul(a, X), c_mul(b, y)), y1 = c_add(c_mul(c, X), c_mul(d, y));
    fw("x' = " R0, x1);
    fw("y' = " R0, y1);
    fw("On the line too: y' = " R0 "x'+" R1, M, K);
    cx e = sm_ex(c_sub(c_add(c, c_mul(d, M)), c_mul(M, c_add(a, c_mul(b, M))))), f = sm(c_sub(c_sub(d, c_mul(b, M)), c_int(1)));
    if(cas_error) { cas_error = 0; return; }
    if(!c_is(e, 0)) { cx le = c_neg(e); fw("Terms in x: " R0 " = 0", c_is(b, 0) ? e : cas_expand(le)); }
    fw("Numbers: " R0 "(" R1 ") = 0", K, f);
    bool any = false;
    char const *kn = c_kind(K) == 2 ? "c" : "k";
    char b1[64];
    cx co[3];
    int dg = c_is(e, 0) ? 0 : cas_poly(e, lm, co, 2);
    cx D = dg == 2 ? sm_ex(c_sub(c_mul(co[1], co[1]), c_times(4, c_mul(co[2], co[0])))) : 0;
    if(l >= 0 && D && fletter(D, -1) >= 0) {        /* a letter in the matrix: when there are none */
        fw("Discriminant = " R0, D);
        bool all = false;
        cx in = cas_solve_ineq(c_rel(R_LT, D, c_int(0)), l, &all);
        cas_work_reset();
        if(!in || cas_error || (c_type(in) == C_LIST && !c_n(in))) { cas_error = 0; in = 0; fl("never negative: there are some through O"); }
        else fl("None through O when it is negative:");
        if(in) for(int i = 0; i < (c_type(in) == C_LIST ? c_n(in) : 1); i++) { cx q = c_type(in) == C_LIST ? c_arg(in, i) : in; fw(R0, q); val_p("No invariant lines: ", q); }
        cas_error = 0;
        if(in) { next_part(); return; }
    }
    cx sol = 0, k[3];
    if(D && l >= 0 && cas_poly(D, l, k, 2) == 2 && c_is(sm_ex(c_sub(c_mul(k[1], k[1]), c_times(4, c_mul(k[0], k[2])))), 0)) {
        cx h = sm_ex(c_mul(c_sqrt(k[2]), c_add(c_sym(l), c_div(k[1], c_times(2, k[2]))))), t = c_times(2, co[2]), r[2];
        fw("= (" R0 ")" SQ ", so its root is " R0, h);    /* (a-1)^2: no root left in the answers */
        for(int i = 0; i < 2; i++) r[i] = sm_div(cas_expand(c_add(c_neg(co[1]), i ? h : c_neg(h))), t);
        sol = c_list(r, 2);
    }
    cas_error = 0;
    if(!sol && dg > 0) sol = cas_solve(e, lm);
    cas_work_reset();
    if(cas_error) { cas_error = 0; sol = 0; }
    if(dg == 0 && c_is(e, 0)) { answer_p("Every line thru O"); any = true; }
    for(int i = 0; sol && i < (c_type(sol) == C_LIST ? c_n(sol) : 1); i++) {
        cx mv = c_type(sol) == C_LIST ? c_arg(sol, i) : sol;
        if(!isfinite(fval(mv)) && l < 0) continue;
        any = true;
        cx fv = sm(cas_subst(f, lm, mv));
        bool allc = c_is(fv, 0);
        fw(R0 " = " R1 ":", M, mv);
        if(allc) {
            snprintf(b1, sizeof b1, "any %s works", kn);
            fl(b1);
            cx ln = c_add(c_mul(mv, X), K);
            fa(plab("Every line "), "y = " R0, ln);
            if(c_is(mv, 0)) { fl("y does not change, so every line parallel to the"); fl("x-axis is an invariant line"); { answer_text("All lines parallel"); answer_text("to the x-axis"); }; }
        }
        else { snprintf(b1, sizeof b1, "%s = 0", kn); fl(b1); fw("Invariant line y = " R0, c_mul(mv, X)); fa(plab("Invariant line "), "y = " R0, c_mul(mv, X)); }
    }
    if(c_is(b, 0)) {                        /* x' = ax: lines x = k */
        fw("Lines x = " R1 ": x' = " R0 "x", a, K);
        if(c_is(a, 1)) { fw("x does not change: every line x = " R0, K); fa(plab("Every line "), "x = " R0, K); }
        else if(l >= 0 && !c_cmp(a, d) && c_is(c, 0)) fl("another line through O");
        else { fl("so only x = 0"); answer_p("Invariant line x=0"); }
        any = true;
    }
    if(!any) { fl("No real gradient: no invariant lines"); answer_p("No invariant lines"); }
    /* points that stay where they are */
    cx dI = sm_ex(c_sub(c_mul(c_sub(a, c_int(1)), c_sub(d, c_int(1))), c_mul(b, c)));
    if(dI && c_is(dI, 0)) {
        cx p = !c_is(c_sub(a, c_int(1)), 0) || !c_is(b, 0) ? c_sub(a, c_int(1)) : c, q = !c_is(c_sub(a, c_int(1)), 0) || !c_is(b, 0) ? b : c_sub(d, c_int(1));
        if(c_is(q, 0) && !c_is(p, 0)) answer_p("Its points don't move");
        else if(!c_is(q, 0)) fa(plab("Line of invariant points "), "y = " R0, sm(c_mul(c_neg(c_div(p, q)), X)));
    }
    else if(l < 0) { fl("Invariant points: x'=x, y'=y gives only (0, 0)"); }
    next_part();
}
/* the image of a shape (N: its corners as columns): each side by Pythagoras, and the area by det M */
static void shape_part(fm_t const *M, fm_t const *N, fm_t const *P)
{
    int n = N->c, o[4];
    double x[4], y[4], mx = 0, my = 0, ar = 0;
    for(int i = 0; i < n; i++) { x[i] = fval(mat_at(N, 0, i)); y[i] = fval(mat_at(N, 1, i)); mx += x[i] / n; my += y[i] / n; o[i] = i; if(!isfinite(x[i] + y[i])) return; }
    for(int i = 1; i < n; i++) for(int j = i; j > 0 && atan2(y[o[j]] - my, x[o[j]] - mx) < atan2(y[o[j - 1]] - my, x[o[j - 1]] - mx); j--) { int t = o[j]; o[j] = o[j - 1]; o[j - 1] = t; }
    head("The shape it goes to: its sides");
    fl("(each side" SQ " by Pythagoras)");
    cx L[4];
    bool same = true;
    for(int i = 0; i < n; i++) {
        int p = o[i], q = o[(i + 1) % n];
        cx dx = sm(c_sub(mat_at(P, 0, q), mat_at(P, 0, p))), dy = sm(c_sub(mat_at(P, 1, q), mat_at(P, 1, p)));
        L[i] = sm_ex(c_add(c_mul(dx, dx), c_mul(dy, dy)));
        fw("(" R0 ", " R1 ") to (" R2 ", " R3 "):", mat_at(P, 0, p), mat_at(P, 1, p), mat_at(P, 0, q), mat_at(P, 1, q));
        fw("side" SQ " = (" R0 ")" SQ "+(" R1 ")" SQ " = " R2, dx, dy, L[i]);
        if(i && !c_is(sm_ex(c_sub(L[i], L[0])), 0)) same = false;
        ar += (x[p] * y[q] - x[q] * y[p]) / 2;
    }
    if(cas_error) return;
    if(same) {
        fl(n == 4 ? "All four sides are equal: a rhombus" : "All the sides are equal");
        answer_p(n == 4 ? "Image: a rhombus" : "Image: equal sides");
        fa(plab("Each side="), RT(R0), L[0]);
    }
    next_part();
    int64_t t = llround(ar * 2);
    if(fabs(ar * 2 - t) > 1e-9 || !t) return;
    cx A0 = c_rat(t < 0 ? -t : t, 2), d = det_of(M);
    head("The area of the image");
    fw("Area of the shape = " R0, A0);
    det_lines("M", M);
    if(!c_free_of(M->m[0], S_X) && c_is(d, 1)) fl("(cosh" SQ "x-sinh" SQ "x = 1)");
    fl("Areas are multiplied by |det M|:");
    if(fval(d) < 0) d = sm(c_neg(d));
    fw("Area = " R0 "\xa9" R1 " = " R2, A0, d, sm(c_mul(A0, d)));
    val_p("Area of the image=", sm(c_mul(A0, d)));
    next_part();
}
/* Matrices: what M does, its determinant, inverse and invariant lines; with N: the products, do they commute */
/* V200AQAFM: letters in MN and NM: when they are equal (each place of MN-NM is 0); false: no letters */
static bool commute_letter(fm_t const *P, fm_t const *Q)
{
    cx e[9], v[4];
    int n = 0, l = -1, l2 = -1, nv = 0;
    for(int i = 0; i < P->r * P->c; i++) {
        cx d = cas_expand(c_sub(P->m[i], Q->m[i]));
        if(c_is(sm(d), 0)) continue;
        bool dup = false;
        for(int k = 0; k < n; k++) dup |= !c_cmp(e[k], d) || c_is(sm(cas_expand(c_add(e[k], d))), 0);
        if(l < 0) l = fletter(d, -1);
        if(l >= 0 && l2 < 0) l2 = fletter(d, l);
        if(fletter(d, -1) < 0) { cas_error = 0; return false; }    /* a number that isn't 0: never equal */
        if(!dup) e[n++] = d;
    }
    if(l < 0 || !n) return false;
    fl("MN = NM when each place of one equals the other's:");
    for(int k = 0; k < n; k++) {
        cx f = cas_factor(e[k]);
        fw(R0 " = 0", f && !cas_error ? f : e[k]);
        cas_error = 0;
    }
    if(l2 >= 0) {                           /* two letters: one from the first row, if it does for all */
        cx r = lin1(e[0], l);
        bool all = r != 0;
        for(int k = 1; k < n && all; k++) all = c_is(sm(cas_expand(cas_subst(e[k], l, r))), 0);
        cas_error = 0;
        if(all) { fw("so " R0 " = " R1, c_sym(l), r); fa(plab("Commute when "), R0 " = " R1, c_sym(l), r); }
        else for(int k = 0; k < n; k++) fa(plab(k ? "and " : "Commute when "), R0 " = 0", e[k]);
        return true;
    }
    cx s = cas_solve(e[0], l);
    cas_work_reset();
    if(cas_error || !s) { cas_error = 0; fa(plab("Commute when "), R0 " = 0", e[0]); return true; }
    for(int i = 0; i < (c_type(s) == C_LIST ? c_n(s) : 1) && nv < 4; i++) {
        cx x = c_type(s) == C_LIST ? c_arg(s, i) : s;
        bool all = c_free_of(x, S_I);
        for(int k = 1; k < n && all; k++) all = fabs(fval(cas_subst(e[k], l, x))) < 1e-9;
        if(all) v[nv++] = x;
    }
    cas_error = 0;
    if(!nv) { fw("No value of " R0 " makes them all 0", c_sym(l)); answer_text(plab("They never commute")); return true; }
    if(n > 1) fl("All of them are 0 when");
    for(int i = 0; i < nv; i++) { fw(R0 " = " R1, c_sym(l), v[i]); fa(plab(i ? "or when " : "Commute when "), R0 " = " R1, c_sym(l), v[i]); }
    return true;
}
static bool t_fmat(A)
{
    fm_t M, N;
    if(!mat_read(a, 1, &M) || !mat_read(a, 5, &N)) return false;
    if(!M.r) return fail("Missing Value", "M: its rows, e.g. 1,2", 1);
    if(M.c > 3) return fail("Dimension ERROR", "Each row as 1,2 or 1,2,3", 1);
    bool sq = M.r == M.c && M.r >= 2;
    if(N.r) {
        bool mn = M.c == N.r, nm = N.c == M.r, shape = mn && M.r == 2 && M.c == 2 && N.c > 2;
        head(shape ? "The image of each corner: MN" : "Multiply each way round");
        fm_t P, Q;
        if(mn) { P = fm_mul(&M, &N); mw("MN = ## = #", &M, &N, &P); ma(plab(""), "MN = #", &P); }
        if(nm) { Q = fm_mul(&N, &M); mw("NM = ## = #", &N, &M, &Q); ma(plab(""), "NM = #", &Q); }
        if(shape) { fl("(each column is a corner, then its image)"); next_part(); shape_part(&M, &N, &P); return !cas_error || fail("Math ERROR", NULL, 1); }
        if(!mn && !nm) return fail("Dimension ERROR", "These can't be multiplied", 5);
        if(mn && nm && P.r == Q.r) {
            if(mat_same(&P, &Q)) { fl("MN = NM: they commute"); answer_p("They commute"); }
            else if(commute_letter(&P, &Q)) ;
            else {
                fl("MN and NM are not equal");
                answer_p("They do not commute");
                fl("So the order of the transformations matters:");
                fl("M then N is not the same as N then M");
                answer_p("So their order"); answer_text("     matters");
            }
        }
        next_part();
        if(sq && N.r == N.c && M.r == N.r) {
            fm_t Pi1, Mi, Ni;
            cx dp = det_of(&P);
            if(dp && !c_is(dp, 0)) {
                head("Inverse of MN");
                det_lines("(MN)", &P);
                inverse_lines("(MN)", &P, dp, &Pi1);
                part_head("The rule: (MN)\xe5\xca = N\xe5\xcaM\xe5\xca");
                quiet_inv = true;
                det_lines("M", &M); inverse_lines("M", &M, det_of(&M), &Mi);
                det_lines("N", &N); inverse_lines("N", &N, det_of(&N), &Ni);
                quiet_inv = false;
                Pi1 = fm_mul(&Ni, &Mi);
                fw("N\xe5\xcaM\xe5\xca: " FRA("1", R0) " in front of", dp);
                mw("## = #", &Ni, &Mi, &Pi1);
                fl("the same as (MN)\xe5\xca above");
                answer_p("(MN)\xe5\xca = N\xe5\xcaM\xe5\xca");
                next_part();
            }
        }
    }
    name_part("M", &M);
    if(N.r == 2 && N.c == 2) name_part("N", &N);
    if(!sq) return true;
    head("Determinant");
    cx d = det_lines("M", &M);
    val_p("det M=", d);
    double dv = fval(d);
    if(isfinite(dv)) {
        fw(M.r == 2 ? "Area scale factor " R0 : "Volume scale factor " R0, dv < 0 ? sm(c_neg(d)) : d);
        fl(dv < 0 ? "Negative: orientation reversed (a reflection)" : dv > 0 ? "Positive: orientation kept" : "0: everything goes onto a line or plane");
    }
    else {
        int l = fletter(d, -1);
        cx s = l >= 0 ? cas_solve(d, l) : 0;
        cas_work_reset();
        if(s && !cas_error) { for(int i = 0; i < (c_type(s) == C_LIST ? c_n(s) : 1); i++) { cx v = c_type(s) == C_LIST ? c_arg(s, i) : s; if(c_free_of(v, S_I)) { fw("det = 0 when " R0 " = " R1, c_sym(l), v); fa(plab("Singular when "), R0 " = " R1, c_sym(l), v); } } }
        cas_error = 0;
    }
    next_part();
    bool inx = false;                       /* (an x in M is not the x of the plane) */
    for(int i = 0; i < M.r * M.c; i++) inx |= !c_free_of(M.m[i], S_X);
    if(M.r == 2 && !inx) invariant_part(&M);
    head("Inverse");
    fm_t adj;
    inverse_lines("M", &M, d, &adj);
    if(N.r == M.r && N.c == 1 && !c_is(d, 0) && !cas_error) {       /* a column: the equations Mx = N */
        fm_t x = fm_mul(&adj, &N);
        next_part();
        head("Solve M\xa9(x, y, z) = N");
        fl("Multiply both sides by M\xe5\xca, on the left:");
        mw("M\xe5\xcaN: ## = #, then divide by det M", &adj, &N, &x);
        for(int i = 0; i < x.r; i++) x.m[i] = cas_factor(sm(c_div(x.m[i], d)));
        mw("= #", &x);
        ma(plab(""), "M\xe5\xcaN = #", &x);
        static char const *const v[3] = { "x=", "y=", "z=" };
        for(int i = 0; i < x.r && i < 3; i++) S->value(plab(v[i]), x.m[i]);
    }
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Three planes --------------------------------------------------------------------------

static bool plane_of(char const *s, int f, cx *n, cx *d)
{
    bool ok = true;
    cx e = fparse(s, f, &ok, false);
    if(!ok) return false;
    if(c_type(e) != C_REL) return fail("Syntax ERROR", "A plane as printed: 2x+y+2z=0", f);
    e = cas_expand(c_sub(c_arg(e, 0), c_arg(e, 1)));
    cx r = e;
    static int const v[3] = { S_X, SY, SZ };
    for(int i = 0; i < 3; i++) {
        n[i] = cas_diff(e, v[i]);
        if(cas_error || !c_free_of(n[i], S_X) || !c_free_of(n[i], SY) || !c_free_of(n[i], SZ)) return fail("Syntax ERROR", "A plane as printed: 2x+y+2z=0", f);
        r = cas_subst(r, v[i], c_int(0));
    }
    *d = sm(c_neg(r));
    return !cas_error || fail("Math ERROR", NULL, f);
}
static bool t_fplanes(A)
{
    fm_t M = { { 0 }, 3, 3 }, B = { { 0 }, 3, 1 }, co, adj;
    for(int i = 0; i < 3; i++) if(!plane_of(a[i], i, &M.m[3 * i], &B.m[i])) return false;
    head("The determinant");
    mw("M = #", &M);
    cx d = det_lines("M", &M);
    val_p("det=", d);
    int l = -1, l2;
    for(int s = 0; s < 26 && l < 0; s++) if(!c_free_of(d, s)) l = s;
    cx zero[4];
    int nz = 0;
    if(l >= 0) {
        /* linear in a letter: that one */
        for(int s = 0; s < 26; s++) if(!c_free_of(d, s) && c_free_of(cas_diff(d, s), s)) l = s;
        cx c[3];
        int dg = cas_poly(d, l, c, 2);
        if(dg == 2) {
            cx D = sm_ex(c_sub(c_mul(c[1], c[1]), c_times(4, c_mul(c[2], c[0]))));
            fw("det = 0? Discriminant = " R0 "-4\xa9" R1 "\xa9" R2 " = " R3, c_mul(c[1], c[1]), c[2], c[0], D);
            if(fval(D) < 0) {
                fl("Negative: no real roots, so det is never 0");
                fl("So the planes meet at one point for every value");
                answer_p("Never 0: always meet");
                answer_text("at one point");
            }
        }
        cx s = cas_solve(d, l);
        cas_work_reset();
        if(cas_error) { cas_error = 0; s = 0; }
        for(int i = 0; s && i < (c_type(s) == C_LIST ? c_n(s) : 1) && nz < 4; i++) {
            cx v = c_type(s) == C_LIST ? c_arg(s, i) : s;
            if(!c_free_of(v, S_I)) continue;
            zero[nz++] = v;
            fw("det = 0 when " R0 " = " R1, c_sym(l), v);
            answer_p("One point, unless"); fa("     ", R0 " = " R1, c_sym(l), v);
        }
        if(nz) { fl("For any other value: one point"); }
    }
    else fl(c_is(d, 0) ? "0: they do not meet at one point" : "Not 0: they meet at one point");
    next_part();
    cofactors(&M, &co, &adj);
    fm_t P = fm_mul(&adj, &B);
    if(!c_is(d, 0)) {
        head("The point, by the inverse matrix");
        fm_t A2;
        inverse_lines("M", &M, d, &A2);
        mw("(x, y, z) = M\xe5\xca#", &B);
        fw("= " FRA("1", R0) " \xa9 (" R1 ", " R2 ", " R3 ")", d, P.m[0], P.m[1], P.m[2]);
        static char const *const nm[3] = { "x=", "y=", "z=" };
        for(int i = 0; i < 3; i++) { cx v = sm_div(P.m[i], d); val_p(nm[i], v); fw(i == 0 ? "x = " R0 : i == 1 ? "y = " R0 : "z = " R0, v);
            if(l >= 0 && c_free_of(v, l)) { char t[40]; snprintf(t, sizeof t, "%c does not depend on " R0, "xyz"[i]); fw(t, c_sym(l)); fa("     ", "for every " R0, c_sym(l)); } }
        next_part();
    }
    /* det = 0: a sheaf or a prism */
    for(int i = 0; i < (l < 0 ? c_is(d, 0) : nz); i++) {
        fm_t Mz = M, Bz = B, cz, az;
        if(l >= 0) for(int k = 0; k < 9; k++) { Mz.m[k] = sm_ex(cas_subst(M.m[k], l, zero[i])); if(k < 3) Bz.m[k] = sm_ex(cas_subst(B.m[k], l, zero[i])); }
        head("No single point: a sheaf or a prism?");
        if(l >= 0) fw("With " R0 " = " R1 ":", c_sym(l), zero[i]);
        for(int p = 0; p < 3; p++) for(int q = p + 1; q < 3; q++) {      /* two parallel planes */
            cx const *u = &Mz.m[3 * p], *v = &Mz.m[3 * q];
            bool par = c_is(sm_ex(c_sub(c_mul(u[0], v[1]), c_mul(u[1], v[0]))), 0) && c_is(sm_ex(c_sub(c_mul(u[0], v[2]), c_mul(u[2], v[0]))), 0) && c_is(sm_ex(c_sub(c_mul(u[1], v[2]), c_mul(u[2], v[1]))), 0);
            if(par) { char t[64]; snprintf(t, sizeof t, "Planes %d and %d are parallel", p + 1, q + 1); fl(t); answer_p(t); return true; }
        }
        cofactors(&Mz, &cz, &az);
        /* a row of the cofactors down a column: how the left sides combine to 0 */
        int k = 0;
        while(k < 3 && c_is(cz.m[k], 0) && c_is(cz.m[3 + k], 0) && c_is(cz.m[6 + k], 0)) k++;
        if(k == 3 || cas_error) return fail("Math ERROR", NULL, 0);
        cx u[3] = { cz.m[k], cz.m[3 + k], cz.m[6 + k] };
        int64_t pn, qn, g = 0;                      /* its common factor out */
        bool whole = true;
        for(int j = 0; j < 3; j++) { if(!c_rational(u[j], &pn, &qn) || qn != 1) { whole = false; break; } int64_t x = pn < 0 ? -pn : pn; while(x) { int64_t t = g % x; g = x; x = t; } }
        if(whole && g > 1) for(int j = 0; j < 3; j++) u[j] = sm_div(u[j], c_int(g));
        cx r = sm_ex(c_add(c_add(c_mul(u[0], Bz.m[0]), c_mul(u[1], Bz.m[1])), c_mul(u[2], Bz.m[2])));
        fl("Add up the equations to lose x, y and z:");
        fw(R0 "\xa9(1)+" R1 "\xa9(2)+" R2 "\xa9(3)", u[0], u[1], u[2]);
        fw("Left: 0.  Right: " R0, r);
        l2 = fletter(r, -1);
        if(l2 >= 0) {
            cx s = cas_solve(r, l2);
            cas_work_reset();
            if(!s || cas_error) { cas_error = 0; continue; }
            fw("A sheaf (they share a line) needs " R0 " = 0", r);
            for(int j = 0; j < (c_type(s) == C_LIST ? c_n(s) : 1); j++) { cx v = c_type(s) == C_LIST ? c_arg(s, j) : s; fw(R0 " = " R1, c_sym(l2), v); fa(plab("Sheaf when "), R0 " = " R1, c_sym(l2), v); }
            fl("Any other value: a prism (no common point)");
        }
        else if(c_is(r, 0)) { fl("0 = 0: consistent, so they share a line: a sheaf"); answer_p("A sheaf (one line)"); }
        else { fl("0 is not that: inconsistent, no common point"); answer_p("A prism (no point)"); }
        next_part();
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- 3D vectors: lines and planes ----------------------------------------------------------

typedef struct { cx v[3]; } v3_t;
static cx v3_dot(v3_t a, v3_t b) { return sm_ex(c_add(c_add(c_mul(a.v[0], b.v[0]), c_mul(a.v[1], b.v[1])), c_mul(a.v[2], b.v[2]))); }
static v3_t v3_sub(v3_t a, v3_t b) { v3_t o; for(int i = 0; i < 3; i++) o.v[i] = sm(c_sub(a.v[i], b.v[i])); return o; }
static v3_t v3_cross(v3_t a, v3_t b)
{
    v3_t o;
    for(int i = 0; i < 3; i++) { int p = (i + 1) % 3, q = (i + 2) % 3; o.v[i] = sm_ex(c_sub(c_mul(a.v[p], b.v[q]), c_mul(a.v[q], b.v[p]))); }
    return o;
}
static cx v3_len(v3_t a) { return sm(c_sqrt(v3_dot(a, a))); }
static bool v3_zero(v3_t a) { return c_is(a.v[0], 0) && c_is(a.v[1], 0) && c_is(a.v[2], 0); }
static void v3w(char const *l, v3_t a) { char b[80]; snprintf(b, sizeof b, "%s(" R0 ", " R1 ", " R2 ")", l); fw(b, a.v[0], a.v[1], a.v[2]); }

/* (a,b,c), or ai+bj+ck; n characters of s */
static bool v3_read(char const *s, int n, v3_t *o)
{
    char t[200];
    if(n <= 0 || n >= (int)sizeof t) return false;
    memcpy(t, s, n); t[n] = 0;
    if(strchr(t, ',')) {
        char const *p = t;
        if(*p == '(') p++;
        for(int i = 0; i < 3; i++) {
            o->v[i] = cas_parse_arg(&p);
            if(!o->v[i] || cas_error) { cas_error = 0; return false; }
            if(*p == ',') p++; else if(i < 1) return false; else if(i == 1) { o->v[2] = c_int(0); break; }
        }
        return true;
    }
    cx e = cas_parse(t);
    if(!e || cas_error) { cas_error = 0; return false; }
    e = cas_expand(cas_subst(e, 8, Ii()));
    static int const u[3] = { S_I, 9, 10 };
    cx r = e;
    for(int i = 0; i < 3; i++) { o->v[i] = cas_diff(e, u[i]); r = cas_subst(r, u[i], c_int(0)); }
    if(cas_error || !c_is(sm(r), 0)) { cas_error = 0; return false; }
    return true;
}
/* a line as printed: (x-3)/2=(y-1)/b=(z+5)/3, or (3,1,-5)+t(2,b,3) */
static bool line_read(char const *s, int f, v3_t *p, v3_t *d)
{
    if(!strncmp(s, "r=", 2)) s += 2;
    char const *c = strchr(s, ',');
    if(c) {
        int dep = 0, k = 0;
        for(; s[k]; k++) { if(s[k] == '(') dep++; else if(s[k] == ')' && --dep == 0) { k++; break; } }
        if(!v3_read(s, k, p) || !s[k]) return fail("Syntax ERROR", "A line as printed, or\n(3,1,2)+T(1,0,4)", f);
        char const *q = s + k;
        bool neg = *q == '-';
        while(*q && *q != '(') q++;
        if(!v3_read(q, (int)strlen(q), d)) return fail("Syntax ERROR", "A line as printed, or\n(3,1,2)+T(1,0,4)", f);
        if(neg) for(int i = 0; i < 3; i++) d->v[i] = c_neg(d->v[i]);
        return true;
    }
    static int const v[3] = { S_X, SY, SZ };
    bool got[3] = { false };
    for(int n = 0; n < 3; n++) {
        char t[120];
        int k = 0;
        while(s[k] && s[k] != '=' && k < 118) { t[k] = s[k]; k++; }
        t[k] = 0;
        bool ok = true;
        cx e = fparse(t, f, &ok, false);
        if(!ok) return false;
        int w = !c_free_of(e, S_X) ? 0 : !c_free_of(e, SY) ? 1 : 2;
        cx al = cas_diff(e, v[w]), be = cas_subst(e, v[w], c_int(0));
        if(cas_error || got[w] || c_is(al, 0) || !c_free_of(al, v[w])) return fail("Syntax ERROR", "A line as printed, or\n(3,1,2)+T(1,0,4)", f);
        got[w] = true;
        d->v[w] = sm_div(c_int(1), al);
        p->v[w] = sm(c_neg(c_div(be, al)));
        s += k;
        if(*s == '=') s++;
        else if(n < 2) return fail("Syntax ERROR", "A line as printed, or\n(3,1,2)+T(1,0,4)", f);
    }
    return true;
}
static bool g_vname;
static void angle_rows(char const *l, double deg)
{
    char b[80];
    snprintf(b, sizeof b, "%s = %s" DEG " (%s rad)", THETA, dtx(deg), dtx(deg * M_PI / 180));
    fl(b);
    answer_p(l);
    snprintf(b, sizeof b, "     %s" DEG, dtx(deg));       /* (its own line: beside the label it runs off the screen) */
    answer_text(b);
}
/* the angle between directions u and v; sine: between a direction and a plane of normal v */
static void vec_angle(char const *un, char const *vn, v3_t u, v3_t v, bool sine, char const *l)
{
    char b[80];
    cx dt = v3_dot(u, v), lu = v3_len(u), lv = v3_len(v);
    snprintf(b, sizeof b, "%s.%s = " R0 "\xa9" R1 "+" R2 "\xa9" R3 "+" R4 "\xa9" R5, un, vn);
    fw(b, u.v[0], v.v[0], u.v[1], v.v[1], u.v[2], v.v[2]);
    fw("= " R0, dt);
    snprintf(b, sizeof b, "|%s| = " R0 ", |%s| = " R1, un, vn);
    fw(b, lu, lv);
    int s = fletter(dt, -1);
    if(s < 0) s = fletter(lu, -1);
    if(s < 0) s = fletter(lv, -1);
    if(s >= 0) {                            /* a letter: when they are at right angles */
        cx k = cas_solve(dt, s);
        cas_work_reset();
        if(k && !cas_error) for(int i = 0; i < (c_type(k) == C_LIST ? c_n(k) : 1); i++) {
            cx v1 = c_type(k) == C_LIST ? c_arg(k, i) : k;
            fw("At right angles when " R0 " = 0: " R1 " = " R2, dt, c_sym(s), v1);
            fa(plab("Perpendicular when "), R0 " = " R1, c_sym(s), v1);
        }
        cas_error = 0;
        return;
    }
    double c = fval(dt) / (fval(lu) * fval(lv)), an = acos(c > 1 - 1e-13 ? 1 : c < 1e-13 - 1 ? -1 : c) * 180 / M_PI;
    fw("cos " AL " = " FRA(R0, R1 "\xa9" R2) " = " R3, dt, lu, lv, sm_div(dt, c_mul(lu, lv)));
    snprintf(b, sizeof b, AL " = %s" DEG, dtx(an));
    fl(b);
    if(sine) {
        fl("That is with the normal. With the plane it is 90" DEG " less:");
        double t = fabs(90 - an);
        snprintf(b, sizeof b, THETA " = 90" DEG "-%s" DEG, dtx(an > 90 ? 180 - an : an));
        fl(b);
        angle_rows(l, t);
    }
    else {
        if(an > 90) { snprintf(b, sizeof b, "Acute angle: 180" DEG "-%s" DEG, dtx(an)); fl(b); }
        angle_rows(l, an > 90 ? 180 - an : an);
    }
    if(c_is(dt, 0)) answer_p(sine ? "Parallel to plane" : "Perpendicular");
}
/* the distance from P to the plane n.r = d; its square (0: failed) */
static cx pt_plane(v3_t P, v3_t n, cx d, char const *nm)
{
    cx t = sm_ex(c_sub(v3_dot(P, n), d)), L = v3_len(n);
    char b[80];
    snprintf(b, sizeof b, "Point to %s: |n.A-d|\xb9|n|", nm);
    fl(b);
    fw("n.A = " R0 "\xa9" R1 "+" R2 "\xa9" R3 "+" R4 "\xa9" R5 " = " R6, n.v[0], P.v[0], n.v[1], P.v[1], n.v[2], P.v[2], v3_dot(P, n));
    fw("d = " R0 ", |n| = " R1, d, L);
    cx v = sm_div(t, L);
    double q = fval(v);
    if(isfinite(q) && q < 0) v = sm(c_neg(v));
    fw("= " FRA("|" R0 "|", R1) " = " R2, t, L, v);
    return v;
}
/* from P to the line A + t d: |AP x d| / |d| */
static cx pt_line(v3_t P, v3_t Q, v3_t d, char const *nm, cx *sq)
{
    char b[80];
    snprintf(b, sizeof b, "Point to %s:", nm);
    fl(b);
    v3_t w = v3_sub(P, Q), c = v3_cross(w, d);
    v3w("On the line: C", Q);
    v3w("CA = ", w);
    v3w("Direction d = ", d);
    v3w("CA\xa9""d = ", c);
    cx l = v3_len(c), m = v3_len(d), v = sm_div(l, m);
    fw("Distance = " FRA("|CA\xa9" "d|", "|d|") " = " FRA(R0, R1), l, m);
    *sq = sm_div(v3_dot(c, c), v3_dot(d, d));
    return v;
}
static void v3_put(v3_t *v, int s, cx x) { for(int i = 0; i < 3; i++) v->v[i] = sm_ex(cas_subst(v->v[i], s, x)); }
static v3_t v3_on(v3_t p, v3_t d, cx t) { v3_t o; for(int i = 0; i < 3; i++) o.v[i] = sm_ex(c_add(p.v[i], c_mul(t, d.v[i]))); return o; }
/* two lines with letters k1, k2 in them (k2 -1: one): what "at right angles" with "they meet" makes them, and what
   "parallel" does. false: neither gives values */
static bool lines_pair(v3_t p1, v3_t d1, v3_t p2, v3_t d2, int k1, int k2)
{
    static char const *const ax[3] = { "x: ", "y: ", "z: " };
    bool did = false;
    cx dt = v3_dot(d1, d2), T = c_sym(19), M = c_sym(20);
    int s = !c_free_of(dt, k1) ? k1 : k2, o = s == k1 ? k2 : k1;
    cx v = k2 >= 0 ? lin1(dt, s) : 0;
    if(v && c_free_of(v, o)) {
        v3_t q1 = p1, e1 = d1, q2 = p2, e2 = d2;
        v3_put(&q1, s, v); v3_put(&e1, s, v); v3_put(&q2, s, v); v3_put(&e2, s, v);
        v3_t a = v3_on(q1, e1, T), b = v3_on(q2, e2, M);
        cx df[3], t, m;
        int g[3], n = 0, r = 0;
        for(int i = 0; i < 3; i++) { df[i] = sm(c_sub(a.v[i], b.v[i])); if(c_free_of(df[i], o)) g[n++] = i; else r = i; }
        cx u = n == 2 && lin_solve(df[g[0]], df[g[1]], 19, 20, &t, &m) ? lin1(sm_ex(cas_subst(cas_subst(df[r], 19, t), 20, m)), o) : 0;
        cas_error = 0;
        if(u) {
            did = true;
            head("If they meet at right angles");
            fw("Directions: d" S1 ".d" S2 " = 0");
            fw(R0 " = 0, so " R1 " = " R2, dt, c_sym(s), v);
            fl("Where they meet x, y and z are the same:");
            for(int i = 0; i < 3; i++) { char l[24]; snprintf(l, sizeof l, "%s" R0 " = " R1, ax[i]); fw(l, a.v[i], b.v[i]); }
            fw("The two without " R0 ": t = " R1 ", u = " R2, c_sym(o), t, m);
            fw("The other one: " R0 " = " R1, c_sym(o), u);
            v3_t w = v3_on(q1, e1, t);
            v3_put(&w, o, u);
            v3w("They meet at ", w);
            answer_p("At right angles:");
            fa("     ", R0 " = " R1 ", " R2 " = " R3, c_sym(s), v, c_sym(o), u);
            fa("     ", "at (" R0 ", " R1 ", " R2 ")", w.v[0], w.v[1], w.v[2]);
            next_part();
        }
    }
    int at = -1;
    for(int i = 0; i < 3; i++) if(at < 0 && isfinite(fval(d1.v[i])) && isfinite(fval(d2.v[i])) && !c_is(d1.v[i], 0) && !c_is(d2.v[i], 0)) at = i;
    if(at < 0) return did;
    cx q = sm_div(d1.v[at], d2.v[at]), kv[2] = { 0, 0 };
    v3_t e1 = d1, e2 = d2;
    for(int pass = 0; pass < 2; pass++) for(int i = 0; i < 3; i++) {    /* d1 = q d2: each letter from its own row */
        cx e = sm_ex(c_sub(e1.v[i], c_mul(q, e2.v[i])));
        if(!e || cas_error) { cas_error = 0; return did; }
        if(c_is(e, 0)) continue;
        int w = !c_free_of(e, k1) ? 0 : 1;
        if(w && (k2 < 0 || c_free_of(e, k2))) return did;               /* two different numbers: never parallel */
        cx x = lin1(e, w ? k2 : k1);
        if(!x || !isfinite(fval(x))) { if(pass) return did; continue; }
        kv[w] = x;
        v3_put(&e1, w ? k2 : k1, x); v3_put(&e2, w ? k2 : k1, x);
    }
    if(!kv[0] && !kv[1]) return did;
    head("If they are parallel");
    fl("One direction is a number times the other:");
    fw("(" R0 ", " R1 ", " R2 ") = " R3 "(" R4 ", " R5 ", " R6 ")", d1.v[0], d1.v[1], d1.v[2], q, d2.v[0], d2.v[1], d2.v[2]);
    { char l[40]; snprintf(l, sizeof l, "(" R0 " from the %c numbers)", ax[at][0]); fw(l, q); }
    answer_p("Parallel:");
    for(int w = 0; w < 2; w++) if(kv[w]) {
        int c = w ? k2 : k1;
        fw(R0 " = " R1, c_sym(c), kv[w]);
        fa("     ", R0 " = " R1, c_sym(c), kv[w]);
        v3_put(&p1, c, kv[w]); v3_put(&p2, c, kv[w]);
    }
    next_part();
    if(!c_free_of(p1.v[0], k1) || cas_error) return true;
    head("The distance between them then");
    cx sqd, L = pt_line(p1, p2, e2, "line 2 (from line 1)", &sqd);
    fw("= " R0, L);
    val_p("Distance=", L);
    next_part();
    return true;
}
/* the angle is given (its sine: a line and a plane; its cosine: two of the same kind), a letter is not */
static bool angle_letter(v3_t u, v3_t v, cx c, bool sine, char const *us, char const *vs)
{
    cx dt = v3_dot(u, v), a2 = v3_dot(u, u), b2 = v3_dot(v, v), e = sm(cas_expand(c_sub(c_mul(dt, dt), c_mul(c_mul(c, c), c_mul(a2, b2)))));
    int k = fletter(e, -1);
    if(cas_error || k < 0) { cas_error = 0; return fail("Math ERROR", "No letter to find: leave the\nangle's row empty", 8); }
    if(!(fabs(fval(c)) <= 1)) return fail("Math ERROR", "Its sine or cosine: -1 to 1", 8);
    char b[120];
    head("The letter from the angle");
    snprintf(b, sizeof b, "%s = ", us); v3w(b, u);
    snprintf(b, sizeof b, "%s = ", vs); v3w(b, v);
    if(sine) fl("n is at right angles to the plane, so sin " THETA " goes with the dot product:");
    snprintf(b, sizeof b, "%s " THETA " = " FRA("|%s.%s|", "|%s||%s|"), sine ? "sin" : "cos", us, vs, us, vs); fw(b);
    snprintf(b, sizeof b, "%s.%s = " R0, us, vs); fw(b, dt);
    snprintf(b, sizeof b, "|%s| = " RT(R0) ", |%s| = " RT(R1), us, vs); fw(b, a2, b2);
    fw("(" R0 ")" SQ " = " R1 "\xa9" R2 "(" R3 ")", dt, sm(c_mul(c, c)), a2, b2);
    cx tp = whole_poly(e, k), so = cas_solve(tp ? tp : e, k);
    cas_work_reset();
    fw(R0 " = 0", tp ? tp : e);
    double x[4]; cx rt4[4];
    int n = so && !cas_error ? real_roots(so, x, rt4, 4) : 0;
    if(cas_error || !n) { cas_error = 0; return fail("Math ERROR", "No value found", 8); }
    for(int i = 0; i < n; i++) { fw(R0 " = " R1, c_sym(k), rt4[i]); fa(plab(""), R0 " = " R1, c_sym(k), rt4[i]); }
    if(n > 1) fl("Keep the one the question allows (a whole number, positive)");
    return true;
}
/* Vectors: lines and planes. What the fields give decides the parts: angles, where they meet, distances */
#define LAM_ "\xe6J"
static void lines_plane(v3_t p, v3_t d1, char const *how, v3_t e);       /* x_fmopts3.h */
static bool t_fvec(A)
{
    enum { fA, fB, fV, fL1, fL2, fP1, fP2, fC };
    v3_t P, B, V, Cp, p1, d1, p2, d2, n1, n2;
    cx k1 = 0, k2 = 0;
    bool hA = a[fA][0], hB = a[fB][0], hV = a[fV][0], l1 = a[fL1][0], l2 = a[fL2][0], q1 = a[fP1][0], q2 = a[fP2][0], ab = false;
    static char const *const eg = "A point or vector as (4,1,0)";
    if(hA && !v3_read(a[fA], (int)strlen(a[fA]), &P)) return fail("Syntax ERROR", eg, fA);
    if(hB && !v3_read(a[fB], (int)strlen(a[fB]), &B)) return fail("Syntax ERROR", eg, fB);
    if(hV && !v3_read(a[fV], (int)strlen(a[fV]), &V)) return fail("Syntax ERROR", "(3,2,1) or 3i+2j+k", fV);
    if(l1 && !line_read(a[fL1], fL1, &p1, &d1)) return false;
    if(l2 && !line_read(a[fL2], fL2, &p2, &d2)) return false;
    if(q1 && !plane_of(a[fP1], fP1, n1.v, &k1)) return false;
    if(q2 && !plane_of(a[fP2], fP2, n2.v, &k2)) return false;
    if(q2 && !q1) { n1 = n2; k1 = k2; q1 = true; q2 = false; }
    if(l2 && !l1) { p1 = p2; d1 = d2; l1 = true; l2 = false; }
    bool hC = a[fC][0];                     /* V200AQAFM: three points: their plane, and the triangle */
    if(hC && !v3_read(a[fC], (int)strlen(a[fC]), &Cp)) return fail("Syntax ERROR", eg, fC);
    if(hC && !(hA && hB)) return fail("Missing Value", "Points A and B too", hA ? fB : fA);
    if(hC) {
        v3_t u = v3_sub(B, P), w = v3_sub(Cp, P), n = v3_cross(u, w);
        if(v3_zero(n)) return fail("Math ERROR", "A, B and C are on one line", fC);
        head("The plane through A, B and C");
        v3w("AB = B-A = ", u);
        v3w("AC = C-A = ", w);
        v3w("AB\xa9" "AC = ", n);
        v3_t m = n;
        int64_t g = 0, x;
        bool whole = true;
        for(int i = 0; i < 3; i++) { if(c_integer(n.v[i], &x)) g = gcd64(g, x); else whole = false; }
        if(whole && g > 1) { for(int i = 0; i < 3; i++) m.v[i] = sm(c_div(n.v[i], c_int(g))); v3w("Normal n = ", m); }
        cx k = v3_dot(P, m), e = c_int(0);
        for(int i = 0; i < 3; i++) e = c_add(e, c_mul(m.v[i], c_sym(i == 0 ? S_X : i == 1 ? SY : SZ)));
        fw("a.n = " R0 ", so the plane is " R1 " = " R0, k, sm(e));
        fa(plab("Plane "), R0 " = " R1, sm(e), k);
        fa(plab("Normal "), "(" R0 ", " R1 ", " R2 ")", m.v[0], m.v[1], m.v[2]);
        next_part();
        head("Triangle ABC");
        cx len = v3_len(n), ar = sm(c_mul(c_rat(1, 2), len));
        fw("Area = " FRA("1", "2") "|AB\xa9" "AC| = " FRA("1", "2") "\xa9" R0 " = " R1, len, ar);
        S->value(plab("Area ABC="), ar);
        S->value(plab("Parallelogram="), len);
        vec_angle("AB", "AC", u, w, false, "Angle BAC:");
        next_part();
        if(q1 && !q2) { n2 = n1; k2 = k1; q2 = true; }
        n1 = m; k1 = k; q1 = true;
        hA = hB = false;
        if(!hV && !l1 && !q2) return !cas_error || fail("Math ERROR", NULL, 0);
    }
    if(hA && hB && !l1) { p1 = P; d1 = v3_sub(B, P); l1 = ab = true; }
    if(ab && !hV && !l2 && !q1) {           /* the line AB: each way its equation is written */
        head("The line through A and B");
        v3w("Direction AB = B-A = ", d1);
        fw("r = (" R0 ", " R1 ", " R2 ")+" LAM_ "(" R3 ", " R4 ", " R5 ")", p1.v[0], p1.v[1], p1.v[2], d1.v[0], d1.v[1], d1.v[2]);
        fa(plab("r = "), "(" R0 ", " R1 ", " R2 ")+" LAM_ "(" R3 ", " R4 ", " R5 ")", p1.v[0], p1.v[1], p1.v[2], d1.v[0], d1.v[1], d1.v[2]);
        fw("(r-(" R0 ", " R1 ", " R2 "))\xa9(" R3 ", " R4 ", " R5 ") = 0", p1.v[0], p1.v[1], p1.v[2], d1.v[0], d1.v[1], d1.v[2]);
        if(!c_is(d1.v[0], 0) && !c_is(d1.v[1], 0) && !c_is(d1.v[2], 0)) {
            char const *ce = FRA(R0, R1) " = " FRA(R2, R3) " = " FRA(R4, R5);
            cx x0 = sm(c_sub(c_sym(S_X), p1.v[0])), y0 = sm(c_sub(c_sym(SY), p1.v[1])), z0 = sm(c_sub(c_sym(SZ), p1.v[2]));
            fw(ce, x0, d1.v[0], y0, d1.v[1], z0, d1.v[2]);
            fa(plab(""), ce, x0, d1.v[0], y0, d1.v[1], z0, d1.v[2]);
        }
        cx len = v3_len(d1);
        fw("Length AB = " R0, len);
        S->value(plab("AB="), len);
        return !cas_error;
    }
    if(a[8][0]) {
        bool ok = true;
        cx c = fparse(a[8], 8, &ok, false);
        if(!ok) return false;
        if(l1 && l2) return angle_letter(d1, d2, c, false, "d" S1, "d" S2);
        if(q1 && q2) return angle_letter(n1, n2, c, false, "n" S1, "n" S2);
        if(q1 && (l1 || hV)) return angle_letter(l1 ? d1 : V, n1, c, true, l1 ? "d" : "v", "n");
        if(l1 && hV) return angle_letter(V, d1, c, false, "v", "d");
        return fail("Missing Value", "The angle is between two of\nthem: a line and a plane, ...", 3);
    }
    if(hA && !hB && hV && !l1 && !q1 && !cas_error) {     /* a point and a vector: the line along it, the plane it is normal to */
        head("The line through A along the vector");
        fw("r = (" R0 ", " R1 ", " R2 ")+" LAM_ "(" R3 ", " R4 ", " R5 ")", P.v[0], P.v[1], P.v[2], V.v[0], V.v[1], V.v[2]);
        fa(plab("Line "), "(" R0 ", " R1 ", " R2 ")+" LAM_ "(" R3 ", " R4 ", " R5 ")", P.v[0], P.v[1], P.v[2], V.v[0], V.v[1], V.v[2]);
        next_part();
        head("The plane through A with it as the normal");
        cx k = v3_dot(P, V), e = c_int(0);
        for(int i = 0; i < 3; i++) e = c_add(e, c_mul(V.v[i], c_sym(i == 0 ? S_X : i == 1 ? SY : SZ)));
        fl("r.n = a.n:");
        fw("r.(" R0 ", " R1 ", " R2 ") = " R3, V.v[0], V.v[1], V.v[2], k);
        fw(R0 " = " R1, sm(e), k);
        fa(plab("Plane "), R0 " = " R1, sm(e), k);
        return !cas_error;
    }
    if(!(hV && q1) && !l1 && !q1) return fail("Missing Value", "Two of them: a line and a plane,\na point and a line, ...", 0);
    g_vname = true;
    int before = part;
    cx D1 = 0, D1s = 0, D2 = 0, D2s = 0, sn = 0;
    v3_t meet = { { 0 } };
    if(hV && q1) {
        head("Vector and plane: the angle");
        v3w("Vector v = ", V);
        v3w("Normal n = ", n1);
        fl("(the numbers in front of x, y, z in the plane)");
        vec_angle("v", "n", V, n1, true, "Angle:");
        next_part();
    }
    if(hV && l1 && !q1) { head("Vector and line: the angle"); v3w("Vector v = ", V); v3w("Direction d = ", d1); vec_angle("v", "d", V, d1, false, "Angle:"); next_part(); }
    int letter = -1;
    for(int i = 0; i < 3 && l1; i++) { if(letter < 0) letter = fletter(d1.v[i], -1); if(letter < 0) letter = fletter(p1.v[i], -1); }
    for(int k = 0; l1 && k < q1 + q2 && !(hA && !hB && letter >= 0); k++) {
        v3_t n = k ? n2 : n1;
        cx kk = k ? k2 : k1;
        char const *pn = q2 ? k ? "Line and plane 2" : "Line and plane 1" : "Line and plane";
        head(pn);
        if(ab) v3w("AB = B-A = ", d1); else v3w("Direction d = ", d1);
        v3w("Normal n = ", n);
        vec_angle("d", "n", d1, n, true, q2 ? k ? "Angle, plane 2:" : "Angle, plane 1:" : "Angle:");
        cx dn = v3_dot(d1, n), r = sm_ex(c_sub(kk, v3_dot(p1, n))), T = c_sym(19);
        if(c_is(dn, 0)) {
            if(c_is(r, 0)) { fl("A point of the line is in the plane: it lies in it"); answer_p("It is in the plane"); }
            else { cx v = pt_plane(p1, n, kk, "the plane (any point of the line)"); val_p("Distance=", v); }
        }
        else {
            v3w("A point of the line: ", (v3_t){ { c_add(p1.v[0], c_mul(T, d1.v[0])), c_add(p1.v[1], c_mul(T, d1.v[1])), c_add(p1.v[2], c_mul(T, d1.v[2])) } });
            cx tv = sm_div(r, dn);
            fw("In the plane: " R0 "+" R1 "t = " R2 ", so t = " R3, v3_dot(p1, n), dn, kk, tv);
            v3_t m;
            for(int i = 0; i < 3; i++) m.v[i] = sm_ex(c_add(p1.v[i], c_mul(tv, d1.v[i])));
            v3w("They meet at ", m);
            fa(plab("Meet at "), "(" R0 ", " R1 ", " R2 ")", m.v[0], m.v[1], m.v[2]);
            if(!k) { meet = m; sn = sm_div(fval(dn) < 0 ? c_neg(dn) : dn, c_mul(v3_len(d1), v3_len(n))); }
        }
        next_part();
    }
    if(q1 && q2 && v3_zero(v3_cross(n1, n2)) && !cas_error) {
        head("The two planes: parallel");
        v3w("Normal n" S1 " = ", n1);
        v3w("Normal n" S2 " = ", n2);
        fl("One is a number times the other: the planes are parallel");
        cx q = 0;
        for(int i = 0; i < 3 && !q; i++) if(!c_is(n2.v[i], 0)) q = sm(c_div(n1.v[i], n2.v[i]));
        cx kq = sm(c_mul(k2, q)), df = sm(cas_expand(c_sub(k1, kq))), L = v3_len(n1);
        if(!c_is(q, 1)) fw("Plane 2 times " R0 ": the same left side, = " R1, q, kq);
        answer_text(plab("Parallel planes"));
        if(c_is(df, 0)) { fl("The same plane"); answer_text(plab("The same plane")); }
        else {
            cx v = sm(c_div(fval(df) < 0 ? c_neg(df) : df, L));
            fl("From O along n each is d\xb9|n| away:");
            fw("Distance = " FRA("|" R0 "-(" R1 ")|", R2) " = " R3, k1, kq, L, v);
            S->value(plab("Distance between="), v);
        }
        next_part();
    }
    else if(q1 && q2) {
        head("The two planes: the angle");
        v3w("Normal n" S1 " = ", n1);
        v3w("Normal n" S2 " = ", n2);
        vec_angle("n" S1, "n" S2, n1, n2, false, "Between planes:");
        next_part();
        v3_t d = v3_cross(n1, n2), p;
        bool ok = false;
        for(int i = 2; i >= 0 && !ok; i--) {        /* a point with one coordinate 0 */
            int u = (i + 1) % 3, w = (i + 2) % 3;
            if(c_is(d.v[i], 0)) continue;
            p.v[i] = c_int(0);
            p.v[u] = sm_div(cas_expand(c_sub(c_mul(k1, n2.v[w]), c_mul(k2, n1.v[w]))), d.v[i]);
            p.v[w] = sm_div(cas_expand(c_sub(c_mul(n1.v[u], k2), c_mul(n2.v[u], k1))), d.v[i]);
            ok = !cas_error;
        }
        if(ok) {
            head("Their line of intersection");
            v3w("Direction n" S1 "\xa9n" S2 " = ", d);
            v3w("A point on both: ", p);
            fa(plab("Line "), "(" R0 ", " R1 ", " R2 ")", p.v[0], p.v[1], p.v[2]);
            fa(plab(" + " LAM), "(" R0 ", " R1 ", " R2 ")", d.v[0], d.v[1], d.v[2]);
            next_part();
            if(hA) { head("Point A to that line"); cx s, v = pt_line(P, p, d, "the line", &s); fw("= " R0, v); val_p("Distance A to it=", v); next_part(); }
        }
    }
    int k = letter, k2l = -1;
    for(int i = 0; i < 3 && l1 && l2; i++) { if(k < 0) k = fletter(d2.v[i], -1); if(k < 0) k = fletter(p2.v[i], -1); }
    for(int i = 0; i < 12 && k >= 0 && l1 && l2 && k2l < 0; i++) k2l = fletter((i < 3 ? d1 : i < 6 ? d2 : i < 9 ? p1 : p2).v[i % 3], k);
    if(k2l >= 0 && lines_pair(p1, d1, p2, d2, k, k2l)) ;
    else if(l1 && l2) {
        head("The two lines");
        cx L = c_sym(19), M = c_sym(20);
        v3w("Line 1: ", (v3_t){ { c_add(p1.v[0], c_mul(L, d1.v[0])), c_add(p1.v[1], c_mul(L, d1.v[1])), c_add(p1.v[2], c_mul(L, d1.v[2])) } });
        v3w("Line 2: ", (v3_t){ { c_add(p2.v[0], c_mul(M, d2.v[0])), c_add(p2.v[1], c_mul(M, d2.v[1])), c_add(p2.v[2], c_mul(M, d2.v[2])) } });
        v3_t cr = v3_cross(d1, d2), w = v3_sub(p2, p1);
        if(v3_zero(cr)) {
            fl("The directions are multiples: parallel");
            answer_p("Parallel lines");
            cx s, v = pt_line(p1, p2, d2, "line 2 (from line 1)", &s);
            fw("= " R0, v);
            val_p("Distance=", v);
            next_part();
            if(!v3_zero(v3_cross(d1, w))) lines_plane(p1, d1, "(A" S2 "-A" S1 ")", w);
        }
        else {
            cx trip = v3_dot(w, cr);
            bool meet = c_is(trip, 0);
            if(!meet && k >= 0) {
                fl("They meet when the shortest distance is 0:");
                v3w("d" S1 "\xa9" "d" S2 " = ", cr);
                fw("(A" S2 "-A" S1 ").(d" S1 "\xa9" "d" S2 ") = " R0 " = 0", trip);
                if(c_free_of(trip, k)) k = fletter(trip, -1);
                if(k < 0) return fail("Math ERROR", "These lines never meet", fL1);
                cx s = cas_solve(trip, k);
                cas_work_reset();
                if(!s || cas_error || (c_type(s) == C_LIST && !c_n(s))) return fail("Math ERROR", NULL, fL1);
                cx v = c_type(s) == C_LIST ? c_arg(s, 0) : s;
                fw(R0 " = " R1, c_sym(k), v);
                fa(plab("They meet when "), R0 " = " R1, c_sym(k), v);
                for(int i = 0; i < 3; i++) { p1.v[i] = sm(cas_subst(p1.v[i], k, v)); d1.v[i] = sm(cas_subst(d1.v[i], k, v)); p2.v[i] = sm(cas_subst(p2.v[i], k, v)); d2.v[i] = sm(cas_subst(d2.v[i], k, v)); }
                cr = v3_cross(d1, d2); w = v3_sub(p2, p1); meet = true;
            }
            if(meet) {                      /* t from the two equations that fix it */
                cx tv = 0;
                for(int i = 0; i < 3 && !tv; i++) if(!c_is(cr.v[i], 0)) { int u = (i + 1) % 3, q = (i + 2) % 3; tv = sm_div(cas_expand(c_sub(c_mul(w.v[u], d2.v[q]), c_mul(w.v[q], d2.v[u]))), cr.v[i]); }
                v3_t m;
                for(int i = 0; i < 3; i++) m.v[i] = sm_ex(c_add(p1.v[i], c_mul(tv, d1.v[i])));
                fw("x, y and z equal: t = " R0, tv);
                v3w("They meet at ", m);
                fa(plab("Meet at "), "(" R0 ", " R1 ", " R2 ")", m.v[0], m.v[1], m.v[2]);
            }
            else {
                fl("Not parallel. Shortest distance:");
                v3w("d" S1 "\xa9" "d" S2 " = ", cr);
                v3w("A" S2 "-A" S1 " = ", w);
                cx ln = v3_len(cr), v = sm_div(fval(trip) < 0 ? c_neg(trip) : trip, ln);
                fw("Distance = " FRA("|" R0 "|", R1) " = " R2, trip, ln, v);
                fl("Not 0, so they do not meet: skew");
                answer_p("Skew: never meet");
                val_p("Shortest distance=", v);
            }
            part_head("The angle between them");
            vec_angle("d" S1, "d" S2, d1, d2, false, "Between lines:");
            next_part();
            if(meet) lines_plane(p1, d1, "d" S2, d2);
        }
    }
    if(hA && !ab) {
        if(q1) { head("Point A to the plane"); D1 = pt_plane(P, n1, k1, "the plane"); D1s = sm_ex(c_mul(D1, D1)); val_p(l1 ? "To the plane=" : "Distance=", D1); next_part();
            if(!c_is(D1, 0) && !cas_error) {        /* its foot, and its image in the plane */
                cx nn = v3_dot(n1, n1), t = sm(c_div(cas_expand(c_sub(k1, v3_dot(P, n1))), nn)), T = c_sym(19);
                v3_t ft = v3_on(P, n1, t), im = v3_on(P, n1, sm(c_mul(c_int(2), t)));
                head("Reflect A in the plane");
                fl("Go from A along n, at right angles to the plane:");
                v3w("r = ", v3_on(P, n1, T));
                fw("In the plane: " R0 "+" R1 "t = " R2 ", so t = " R3, v3_dot(P, n1), nn, k1, t);
                v3w("Foot of the perpendicular: ", ft);
                fw("The image is as far again: t = " R0, sm(c_mul(c_int(2), t)));
                v3w("Image of A: ", im);
                fa(plab("Foot "), "(" R0 ", " R1 ", " R2 ")", ft.v[0], ft.v[1], ft.v[2]);
                fa("Image ", "(" R0 ", " R1 ", " R2 ")", im.v[0], im.v[1], im.v[2]);
                next_part();
            } }
        if(q2) { head("Point A to plane 2"); cx v = pt_plane(P, n2, k2, "plane 2"); val_p("To plane 2=", v); next_part(); }
        bool on = l1 && letter < 0 && v3_zero(v3_cross(v3_sub(P, p1), d1));
        if(on) {                            /* the same t from each coordinate */
            head("Is A on the line?");
            cx T = c_sym(19);
            for(int i = 0; i < 3; i++) {
                if(c_is(d1.v[i], 0)) { fw("Always " R0 ": the same as A's", p1.v[i]); continue; }
                fw(R0 " = " R1 ", so t = " R2, c_add(p1.v[i], c_mul(T, d1.v[i])), P.v[i], sm_div(c_sub(P.v[i], p1.v[i]), d1.v[i]));
            }
            fl("The same t each time: A is on the line");
            answer_p("A is on the line");
            next_part();
            if(q1 && sn && !cas_error) {
                v3_t am = v3_sub(meet, P);
                cx len = v3_len(am);
                head("Check: A to the plane by the angle");
                v3w("A to where they meet: ", am);
                fw("Its length = " R0, len);
                fw("sin " THETA " = " R0 " (" THETA ": the angle found above)", sn);
                fw("Length\xa9sin " THETA " = " R0 "\xa9" R1 " = " R2, len, sn, sm(c_mul(len, sn)));
                fl("the same as the distance to the plane");
                val_p("Check=", sm(c_mul(len, sn)));
                next_part();
            }
        }
        if(l1 && !on) { head("Point A to the line"); D2 = pt_line(P, p1, d1, "the line", &D2s); fw("= " R0, D2); val_p(q1 ? "To the line=" : "Distance=", D2); next_part(); }
        if(q1 && l1 && !on && !cas_error) {
            cx df = sm_ex(c_sub(cas_together(D1s), cas_together(D2s)));
            int k = fletter(df, -1);
            if(k >= 0) {
                head("The same distance from both");
                fw(R0 " = " R1, D1, D2);
                fw("Square: " R0 " = " R1, D1s, D2s);
                cx tp = whole_poly(cas_top(cas_together(df)), k), s = cas_solve(tp, k);
                cas_work_reset();
                fw(R0 " = 0", tp);
                if(!s || cas_error) return fail("Math ERROR", "No value found", fL1);
                for(int i = 0; i < (c_type(s) == C_LIST ? c_n(s) : 1); i++) {
                    cx v = c_type(s) == C_LIST ? c_arg(s, i) : s;
                    if(!c_free_of(v, S_I)) continue;
                    fw(R0 " = " R1, c_sym(k), v);
                    fa(plab(""), R0 " = " R1, c_sym(k), v);
                }
            }
            else if(c_is(df, 0)) answer_p("Equidistant");
        }
    }
    if(part == before) return fail("Missing Value", "Two of them: a line and a plane,\na point and a line, ...", 0);
    return !cas_error || fail("Math ERROR", NULL, 0);
}

static bool cross_triple(A, v3_t u, v3_t v, v3_t uv);
static bool cross_zero(v3_t u, v3_t v);
     /* x_fmopts3.h */
/* u x v by its rows; a given u x v with letters: the letters; the angle by sin */
static bool t_fcross(A)
{
    v3_t u, v, w, g;
    static char const *const eg = "(-2,1,2) or -2i+j+2k";
    if(!v3_read(a[0], (int)strlen(a[0]), &u)) return fail("Syntax ERROR", eg, 0);
    if(!v3_read(a[1], (int)strlen(a[1]), &v)) return fail("Syntax ERROR", eg, 1);
    bool has = a[2][0];
    if(has && !v3_read(a[2], (int)strlen(a[2]), &g)) return fail("Syntax ERROR", eg, 2);
    g_vname = true;
    head("The vector product u\xa9v");
    v3w("u = ", u);
    v3w("v = ", v);
    w = v3_cross(u, v);
    static char const *const nm[3] = { "Top", "Middle", "Bottom" };
    for(int i = 0; i < 3; i++) {
        int p = (i + 1) % 3, q = (i + 2) % 3;
        char b[64];
        snprintf(b, sizeof b, "%s: (" R0 ")(" R1 ")-(" R2 ")(" R3 ") = " R4, nm[i]);
        fw(b, u.v[p], v.v[q], u.v[q], v.v[p], w.v[i]);
    }
    v3w("u\xa9v = ", w);
    if(!has) fa(plab("u\xa9v = "), "(" R0 ", " R1 ", " R2 ")", w.v[0], w.v[1], w.v[2]);
    next_part();
    if(has) {
        head("Compare with the one given");
        for(int i = 0; i < 3; i++) fw(R0 " = " R1, w.v[i], g.v[i]);
        for(int turn = 0; turn < 3; turn++) for(int i = 0; i < 3; i++) {
            cx e = sm_ex(c_sub(w.v[i], g.v[i])), k[3];
            int l = fletter(e, -1);
            if(l < 0 || fletter(e, l) >= 0 || cas_poly(e, l, k, 2) != 1) { cas_error = 0; continue; }
            cx r = sm_div(c_neg(k[0]), k[1]);
            fw("so " R0 " = " R1, c_sym(l), r);
            fa(plab(""), R0 " = " R1, c_sym(l), r);
            v3_t *all[4] = { &u, &v, &w, &g };
            for(int j = 0; j < 3; j++) for(int m = 0; m < 4; m++) all[m]->v[j] = sm_ex(cas_subst(all[m]->v[j], l, r));
        }
        for(int i = 0; i < 3; i++) {
            cx e = sm_ex(c_sub(w.v[i], g.v[i]));
            if(cas_error) return fail("Math ERROR", NULL, 2);
            if(!c_is(e, 0) && fletter(e, -1) < 0) return fail("Math ERROR", "No letter makes them equal", 2);
        }
        next_part();
        if(v3_zero(g) && !v3_zero(w)) return cross_zero(u, v);
    }
    if(a[3][0]) return cross_triple(a, u, v, w);
    for(int i = 0; i < 3; i++) if(fletter(u.v[i], -1) >= 0 || fletter(v.v[i], -1) >= 0) return !cas_error || fail("Math ERROR", NULL, 0);
    if(v3_zero(w)) { fl("u\xa9v = 0: u and v are parallel"); answer_p("They are parallel"); return true; }
    cx L = v3_len(w), lu = v3_len(u), lv = v3_len(v), sn = sm_div(L, c_mul(lu, lv));
    double t = asin(fmin(1, fval(sn))) * 180 / M_PI, dt = fval(v3_dot(u, v));
    head("The angle: |u\xa9v| = |u||v| sin " THETA);
    fw("|u\xa9v| = " R0, L);
    fw("|u| = " R0 ", |v| = " R1, lu, lv);
    fw("sin " THETA " = " FRA(R0, R1 "\xa9" R2) " = " R3, L, lu, lv, sn);
    angle_rows("Acute angle:", t);
    if(dt < 0) fw("(u.v is negative, so between u and v it is 180-" THETA " = " R0 ")", c_flt(180 - t));
    part_head("Areas");
    fw("Parallelogram on u and v: |u\xa9v| = " R0, L);
    fw("Triangle: half of it = " R0, sm_div(L, c_int(2)));
    val_p("Triangle area=", sm_div(L, c_int(2)));
    return !cas_error || fail("Math ERROR", NULL, 0);
}
