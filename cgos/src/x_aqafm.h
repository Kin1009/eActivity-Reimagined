/* V200AQAFM: the Further Maths of AQA's 7367 that MEI's Core Pure doesn't have, part of x_furth.c (x_further.h's and
   x_further2.h's helpers): eigenvalues and M = UDU^-1, factorising a determinant, transformations to matrices, limits,
   inequalities, rational functions, conics, arc length and surface area, reduction formulae, Simpson's rule, Euler's
   method, oscillations and damping, the hyperbolic functions. Answers are checked by numbers before they are shown. */
#define INFT "\x7f\x53"
#define TO_ "\xe6\x91"
#define UNI "\xe6\xc3"
#define SN "\xe5\xde"
#define SMN "\xe5\xdc"
#define INTG "\xe6\xbb"
#define INV1 "\xe5\xca"
#define ST_ 19              /* T */
#define SN_ 13              /* N */

static bool zero_e(cx e) { double v = lev(e, S_X, 0.377); return !cas_error && isfinite(v) && fabs(v) < 1e-9 && c_is(sm(cas_expand(e)), 0); }
/* the real number v as a fraction with a small bottom when it is one; 0 */
static cx near_rat(double v)
{
    for(int q = 1; q <= 60; q++) if(fabs(v * q - round(v * q)) < 1e-9 * q && fabs(v * q) < 1e9) return c_rat((int64_t)llround(v * q), q);
    return 0;
}

//--- Eigenvalues and eigenvectors ----------------------------------------------------------

/* whole numbers with no common factor and a positive first one; else the last number that is not 0 made 1 */
static void v_tidy(v3_t *v)
{
    int64_t g = 1, h = 0, p, q;
    bool rat = true;
    for(int i = 0; i < 3; i++) {
        v->v[i] = sm(cas_expand(v->v[i]));
        if(!c_rational(v->v[i], &p, &q)) { rat = false; continue; }
        g = g / gcd64(g, q) * q;
    }
    if(rat) {
        for(int i = 0; i < 3; i++) { c_rational(v->v[i], &p, &q); if(p) h = gcd64(h, p * (g / q)); }
        if(!h) return;
        for(int i = 0; i < 3; i++) { double d = fval(v->v[i]); if(d == 0) continue; if(d < 0) h = -h; break; }
        for(int i = 0; i < 3; i++) v->v[i] = sm(c_mul(v->v[i], c_rat(g, h)));
        return;
    }
    for(int i = 2; i >= 0; i--) if(!c_is(v->v[i], 0)) {
        cx d = v->v[i];
        for(int j = 0; j < 3; j++) v->v[j] = cas_simplify_more(cas_together(c_div(v->v[j], d)));
        return;
    }
}
static fm_t v_col(v3_t const *v, int n) { fm_t m = { { v->v[0], v->v[1], v->v[2] }, n, 1 }; return m; }
/* the eigenvectors of B = M - lambda I: how many (they are independent); w: its lines */
static int eig_vecs(fm_t const *B, v3_t *o)
{
    int n = B->r;
    v3_t r[3];
    cx z = c_int(0), one = c_int(1);
    for(int i = 0; i < 3; i++) for(int j = 0; j < 3; j++) r[i].v[j] = i < n && j < n ? mat_at(B, i, j) : z;
    if(n == 3) for(int i = 0; i < 3; i++) for(int j = i + 1; j < 3; j++) {
        v3_t c = v3_cross(r[i], r[j]);
        if(zero_e(c.v[0]) && zero_e(c.v[1]) && zero_e(c.v[2])) { cas_error = 0; continue; }
        v_tidy(&c);
        o[0] = c;
        return 1;
    }
    for(int i = 0; i < n; i++) {
        cx a = r[i].v[0], b = r[i].v[1], c = r[i].v[2];
        bool za = zero_e(a), zb = zero_e(b), zc = zero_e(c);
        if(za && zb && zc) continue;
        if(n == 2) { o[0] = (v3_t){ { c_neg(b), a, z } }; v_tidy(&o[0]); return 1; }
        if(!za) { o[0] = (v3_t){ { c_neg(b), a, z } }; o[1] = (v3_t){ { c_neg(c), z, a } }; }
        else if(!zb) { o[0] = (v3_t){ { one, z, z } }; o[1] = (v3_t){ { z, c_neg(c), b } }; }
        else { o[0] = (v3_t){ { one, z, z } }; o[1] = (v3_t){ { z, one, z } }; }
        v_tidy(&o[0]); v_tidy(&o[1]);
        return 2;
    }
    for(int i = 0; i < n; i++) { o[i] = (v3_t){ { z, z, z } }; o[i].v[i] = one; }
    return n;
}
static cx mv_row(fm_t const *M, v3_t const *v, int r)
{
    cx s = c_int(0);
    for(int c = 0; c < M->c; c++) s = c_add(s, c_mul(mat_at(M, r, c), v->v[c]));
    return sm(cas_expand(s));
}
static void put_letter(fm_t *M, v3_t *v, cx *lam, int nv, int l, cx to)
{
    for(int i = 0; i < M->r * M->c; i++) M->m[i] = sm(cas_expand(cas_subst(M->m[i], l, to)));
    for(int k = 0; k < nv; k++) { v3_put(&v[k], l, to); if(lam[k]) lam[k] = sm(cas_expand(cas_subst(lam[k], l, to))); }
}
/* the letters and eigenvalues from the eigenvectors given: Mv = lambda v, row by row */
static bool eig_given(fm_t *M, v3_t *v, cx *lam, int nv)
{
    static char const *const nm[3] = { "x", "y", "z" };
    char b[80];
    head("Use Mv = " LAM "v, row by row");
    for(int turn = 0; turn < 8; turn++) {
        bool moved = false;
        for(int k = 0; k < nv; k++) {
            if(!lam[k]) for(int i = 0; i < M->r; i++) {
                cx w = mv_row(M, &v[k], i);
                if(!isfinite(fval(v[k].v[i])) || fval(v[k].v[i]) == 0 || !isfinite(fval(w))) continue;
                lam[k] = sm(c_div(w, v[k].v[i]));
                snprintf(b, sizeof b, "v%d, %s: " R0 " = " R1 LAM ", so " LAM " = " R2, k + 1, nm[i]);
                fw(b, w, v[k].v[i], lam[k]);
                moved = true;
                break;
            }
        }
        for(int k = 0; k < nv && !moved; k++) for(int i = 0; i < M->r && !moved; i++) {
            cx eq;
            int j = -1;
            if(lam[k]) eq = c_sub(mv_row(M, &v[k], i), c_mul(lam[k], v[k].v[i]));
            else {
                for(j = 0; j < M->r && (j == i || c_is(v[k].v[j], 0)); j++) { }
                if(j == M->r) continue;
                eq = c_sub(c_mul(mv_row(M, &v[k], i), v[k].v[j]), c_mul(mv_row(M, &v[k], j), v[k].v[i]));
            }
            eq = sm(cas_expand(eq));
            int l = fletter(eq, -1);
            if(l < 0) { if(!zero_e(eq)) return fail("Math ERROR", "Not an eigenvector of M", 6 + 2 * k); continue; }
            if(fletter(eq, l) >= 0) continue;
            cx so = cas_solve(eq, l);
            cas_work_reset();
            if(!so || cas_error) { cas_error = 0; continue; }
            int n = n_roots(so);
            if(!n) return fail("Math ERROR", "Not an eigenvector of M", 6 + 2 * k);
            if(j < 0) { snprintf(b, sizeof b, "v%d, %s: " R0 " = " R1, k + 1, nm[i]); fw(b, mv_row(M, &v[k], i), sm(cas_expand(c_mul(lam[k], v[k].v[i])))); }
            else { snprintf(b, sizeof b, "v%d: %s and %s give the same " LAM ":", k + 1, nm[i], nm[j]); fl(b); fw(R0 " = 0", whole_poly(eq, l)); }
            cx pick = 0;
            for(int q = 0; q < n; q++) {
                cx r = root_at(so, q);
                int64_t whole;
                if(!c_free_of(r, S_I)) continue;
                fw(R0 " = " R1, c_sym(l), r);
                if(!pick || (!c_integer(pick, &whole) && c_integer(r, &whole))) pick = r;
            }
            if(!pick) return fail("Math ERROR", "Not an eigenvector of M", 6 + 2 * k);
            if(n > 1) fw("The whole number: " R0 " = " R1, c_sym(l), pick);
            fa(plab(""), R0 " = " R1, c_sym(l), pick);
            put_letter(M, v, lam, nv, l, pick);
            moved = true;
        }
        if(!moved) break;
    }
    for(int k = 0; k < nv; k++) {
        if(!lam[k]) continue;
        snprintf(b, sizeof b, LAM "%d=", k + 1);
        S->value(plab(b), lam[k]);
    }
    next_part();
    return true;
}
/* M^n = U D^n U^-1 */
static void eig_power(fm_t const *U, cx const *lam, cx n)
{
    int k = U->r;
    fm_t D = { { 0 }, k, k }, adj, co, P;
    head("A power of M");
    fw("M^(" R0 ") = U D^(" R0 ") U" INV1 ", as each U" INV1 "U", n);
    fl("in the middle is I");
    for(int i = 0; i < k * k; i++) D.m[i] = c_int(0);
    for(int i = 0; i < k; i++) D.m[i * k + i] = c_is(lam[i], 0) || c_is(lam[i], 1) ? lam[i] : sm(c_pow(lam[i], n));
    fw("D^(" R0 "): each " LAM " to that power", n);
    cx d = det_of(U);
    cofactors(U, &co, &adj);
    P = fm_mul(U, &D);
    mw("U D^n = #", &P);
    P = fm_mul(&P, &adj);
    for(int i = 0; i < k * k; i++) P.m[i] = shortest(sm(c_div(P.m[i], d)));
    mw("times U" INV1 " = #", &P);
    char b[64], t[24];
    cas_text(n, t, sizeof t);
    snprintf(b, sizeof b, "M^(%s) = #", strlen(t) < 12 ? t : "n");
    ma(plab(""), b, &P);
}
static void eig_orth(fm_t const *M, v3_t *v, cx const *lam, int n);      /* x_fmopts3.h */
static bool t_feig(A)
{
    fm_t M;
    bool ok = true;
    char b[80];
    if(!mat_read(a, 1, &M)) return false;
    if(!M.r) return fail("Missing Value", "M: its rows, e.g. 1,2", 1);
    if(M.r != M.c || M.r < 2 || M.r > 3) return fail("Dimension ERROR", "2 rows of 2, or 3 rows of 3", 1);
    int n = M.r;
    if(a[4][0]) { cx k = fparse(a[4], 4, &ok, false); if(!ok) return false; for(int i = 0; i < n * n; i++) M.m[i] = sm(cas_expand(c_mul(k, M.m[i]))); }
    v3_t v[4];
    cx lam[4] = { 0, 0, 0, 0 };
    int nv = 0;
    for(int k = 0; k < 3; k++) {
        if(!a[6 + 2 * k][0]) continue;
        char t[210];
        snprintf(t, sizeof t, n == 2 && !strchr(a[6 + 2 * k], ')') ? "(%s,0)" : "%s", a[6 + 2 * k]);
        if(n == 2 && strchr(a[6 + 2 * k], ')')) { snprintf(t, sizeof t, "%s", a[6 + 2 * k]); char *e = strrchr(t, ')'); if(strlen(t) < 200) strcpy(e, ",0)"); }
        else if(n == 3 && !strchr(t, '(') && !strchr(t, ')')) snprintf(t, sizeof t, "(%s)", a[6 + 2 * k]);
        if(nv != k) return fail("Missing Value", "Eigenvectors: v1 first", 6);
        if(!v3_read(t, (int)strlen(t), &v[nv])) return fail("Syntax ERROR", "An eigenvector: 1,0,3", 6 + 2 * k);
        if(a[7 + 2 * k][0]) lam[nv] = fparse(a[7 + 2 * k], 7 + 2 * k, &ok, false);
        if(!ok) return false;
        nv++;
    }
    if(nv && !eig_given(&M, v, lam, nv)) return false;
    bool full = nv == n;
    for(int k = 0; k < nv; k++) if(!lam[k] || !isfinite(fval(lam[k])) || !isfinite(fval(v[k].v[0])) || !isfinite(fval(v[k].v[1])) || !isfinite(fval(v[k].v[2]))) full = false;
    if(!full) {
        cx X = c_sym(S_X), ch;
        map_dep = "y"; map_ind = LAM;
        fm_t B = M;
        for(int i = 0; i < n; i++) B.m[i * n + i] = c_sub(M.m[i * n + i], X);
        head("The characteristic equation");
        fl("det(M-" LAM "I) = 0");
        if(n == 2) fwm("(" R0 ")(" R1 ")-(" R2 ")(" R3 ") = 0", B.m[0], B.m[3], B.m[1], B.m[2]);
        else {
            fm_t co, adj;
            cofactors(&B, &co, &adj);
            fwm("(" R0 ")(" R1 ")+(" R2 ")(" R3 ")+(" R4 ")(" R5 ") = 0", B.m[0], cas_expand(co.m[0]), B.m[1], cas_expand(co.m[1]), B.m[2], cas_expand(co.m[2]));
        }
        ch = cas_expand(n == 3 ? c_neg(det_of(&B)) : det_of(&B));
        fwm(R0 " = 0", ch);
        cx f = cas_factor(ch);
        if(f && !cas_error && c_type(f) != C_ADD) fwm(R0 " = 0", f);
        cas_error = 0;
        cx so = cas_solve(ch, S_X), rt[4];
        cas_work_reset();
        if(!so || cas_error) return fail("Math ERROR", "The eigenvalues can't be found\nexactly", 1);
        int nr = 0;
        for(int i = 0; i < n_roots(so) && nr < 3; i++) { cx r = root_at(so, i); if(c_free_of(r, S_I)) rt[nr++] = r; }
        cas_work_reset();
        fa(plab(""), "Char. equation:");
        { cx keep = ch; expr_t *e = m2_new(NULL, 0, false); if(e) { bool low = cas_show_lower; cas_show_lower = true; cas_show(keep, e); cas_show_lower = low; map_xy(e, "y", LAM); expr_t *r = text_row("     "); if(r) { cursor_t c = { r, r->n }; m2_insert_expr(&c, e); c.e = r; c.pos = r->n; m2_insert_string(&c, "=0"); S->shown(NULL, r); } m2_free(e); } }
        if(!nr) {
            fl("No real roots: no real eigenvalues, so no invariant line through O");
            answer_text(plab("No real eigenvalues"));
            map_dep = NULL;
            for(int i = 0; n == 2 && i < n_roots(so); i++) {       /* the complex ones, by completing the square */
                cx r = root_at(so, i);
                fw("Complex: " LAM " = " R0 ", eigenvector (" R1 ", " R2 ")", r, M.m[1], sm(cas_expand(c_sub(r, M.m[0]))));
                fa(plab("Complex: "), LAM " = " R0, r);
            }
            return !cas_error || fail("Math ERROR", NULL, 1);
        }
        for(int i = 0; i < nr; i++) fw(LAM " = " R0, rt[i]);
        next_part();
        nv = 0;
        for(int i = 0; i < nr; i++) {
            v3_t o[3];
            head("An eigenvector for each " LAM);
            for(int j = 0; j < n * n; j++) B.m[j] = sm(cas_expand(M.m[j]));
            for(int j = 0; j < n; j++) B.m[j * n + j] = sm(cas_expand(c_sub(M.m[j * n + j], rt[i])));
            fw(LAM " = " R0 ": (M-" LAM "I)v = 0", rt[i]);
            char const *const xyz[3] = { "x", "y", "z" };
            for(int j = 0; j < n; j++) {
                cx ref[4];
                char t[110];
                bool dup = false;
                for(int q = 0; q < j && !dup; q++) { dup = true; for(int c = 0; c < n; c++) if(!zero_e(c_sub(mat_at(&B, j, c), mat_at(&B, q, c)))) dup = false; }
                bool z = true;
                for(int c = 0; c < n; c++) if(!zero_e(mat_at(&B, j, c))) z = false;
                if(z || dup) continue;
                snprintf(t, sizeof t, "%s = 0", lin_txt(&B.m[j * n], xyz, n, ref));
                fw(t, ref[0], ref[1], ref[2]);
            }
            int c = eig_vecs(&B, o);
            S->value(plab(LAM "="), rt[i]);
            for(int j = 0; j < c && nv < 3; j++) {
                fm_t col = v_col(&o[j], n);
                mw(j ? "and v = #" : "so v = #", &col);
                ma("     ", "v=#", &col);
                if(c_is(rt[i], 1)) fl(LAM "=1: every point on this line through O stays where it is");
                else if(c_is(rt[i], 0)) fl(LAM "=0: every point on this line goes to O");
                else fw("An invariant line through O: lengths on it are multiplied by " R0, rt[i]);
                lam[nv] = rt[i]; v[nv++] = o[j];
            }
            next_part();
        }
        map_dep = NULL;
        if(nv < n) { fl("Fewer than n separate eigenvectors: M can't be written as UDU" INV1); answer_text(plab("Can't be diagonalised")); return !cas_error || fail("Math ERROR", NULL, 1); }
    }
    /* U, D and U^-1 */
    fm_t U = { { 0 }, n, n }, D = { { 0 }, n, n }, adj;
    for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) { U.m[i * n + j] = v[j].v[i]; D.m[i * n + j] = i == j ? lam[i] : c_int(0); }
    cx d = det_of(&U);
    if(zero_e(d)) return fail("Math ERROR", "These eigenvectors are not\nindependent", 6);
    head("M = UDU" INV1);
    fl("U: the eigenvectors as columns");
    mw("U = #", &U);
    ma(plab(""), "U = #", &U);
    fl("D: their eigenvalues, in the same order");
    mw("D = #", &D);
    ma(plab(""), "D = #", &D);
    det_lines("U", &U);
    inverse_lines("U", &U, d, &adj);
    /* U D adj(U) / det U is M */
    fm_t P = fm_mul(&U, &D);
    P = fm_mul(&P, &adj);
    for(int i = 0; i < n * n; i++) { double x = lev(P.m[i], -1, 0) / lev(d, -1, 0), y = lev(M.m[i], -1, 0); if(!(fabs(x - y) < 1e-6 * (1 + fabs(y)))) return fail("Math ERROR", "Not eigenvectors of M", 6); }
    next_part();
    if(!a[12][0]) eig_orth(&M, v, lam, n);
    if(a[12][0]) {
        cx p = fparse(a[12], 12, &ok, false);
        if(!ok) return false;
        eig_power(&U, lam, p);
    }
    (void)b;
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Factorise a determinant ---------------------------------------------------------------

/* e at the root of the factor f is 0 (f is linear in one of its letters) */
static bool f_divides(cx f, cx e)
{
    int l = -1;
    for(int s = 0; s <= S_X; s++) if(!c_free_of(f, s)) { l = s; break; }
    cx r = l < 0 ? 0 : lin1(f, l);
    if(!r || cas_error) { cas_error = 0; return false; }
    return zero_e(cas_subst(e, l, r));
}
static cx over(cx e, cx f) { return cas_expand(sm(cas_together(c_div(e, f)))); }
/* p's factors with several letters in them, which cas_factor() doesn't look for: a, a-b, a+b+c, a-2; what is left last */
static int letter_factors(cx p, cx *fs, int max)
{
    cx cand[80];
    int l[5], nl = 0, nc = 0, n = 0;
    for(int s = 0; s < 27 && nl < 5; s++) if(!c_free_of(p, s)) l[nl++] = s;
    for(int i = 0; i < nl; i++) cand[nc++] = c_sym(l[i]);
    for(int i = 0; i < nl; i++) for(int j = i + 1; j < nl; j++) {
        cx a = c_sym(l[i]), b = c_sym(l[j]);
        cand[nc++] = nl == 3 && j == i + 2 ? c_sub(b, a) : c_sub(a, b); cand[nc++] = c_add(a, b);     /* (a-b)(b-c)(c-a) */
    }
    if(nl == 3) for(int g = 0; g < 4; g++) {
        cx a = c_sym(l[0]), b = c_sym(l[1]), c = c_sym(l[2]);
        cand[nc++] = c_add(g & 2 ? c_sub(a, b) : c_add(a, b), g & 1 ? c_neg(c) : c);
    }
    for(int i = 0; i < nl; i++) for(int k = 1; k <= 5 && nc < 78; k++) { cand[nc++] = c_sub(c_sym(l[i]), c_int(k)); cand[nc++] = c_add(c_sym(l[i]), c_int(k)); }
    for(int i = 0; i < nc && n < max - 1; ) {
        if(!f_divides(cand[i], p)) { i++; continue; }
        cx q = over(p, cand[i]);
        if(cas_error || !q) { cas_error = 0; i++; continue; }
        fs[n++] = cand[i];
        p = q;
        if(c_type(p) == C_NUM) break;
    }
    cx f = cas_factor(p);
    if(!f || cas_error) { cas_error = 0; f = p; }
    if(nl > 1 && n < max - 1 && c_type(f) == C_ADD ) {   /* -(a^2+b^2+c^2-ab-bc-ca): squares first */
        double v[S_COUNT], sq = 0;
        for(int i = 0; i < nl; i++) { for(int j = 0; j < S_COUNT; j++) v[j] = 0; v[l[i]] = 100; sq += cas_eval(p, v); }
        if(sq < 0) { fs[n++] = c_int(-1); f = cas_expand(c_neg(p)); }
    }
    if(!c_is(f, 1)) for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1) && n < max; i++) fs[n++] = c_type(f) == C_MUL ? c_arg(f, i) : f;
    return n;
}
static bool t_fdet(A)
{
    fm_t M;
    if(!mat_read(a, 0, &M)) return false;
    if(M.r != 3 || M.c != 3) return fail("Dimension ERROR", "3 rows of 3, e.g. 1,A,A" SQ, 0);
    cx d = det_of(&M), f = c_int(1), out = c_int(1), fs[8], all[10];
    if(cas_error || zero_e(d)) return fail("Math ERROR", cas_error ? NULL : "The determinant is 0", 0);
    head("Take out factors by rows and columns");
    mw("det = #", &M);
    int nf = 0, na = letter_factors(d, all, 10);
    for(int i = 0; i < na; i++) {
        cx t = all[i];
        int64_t m = 1;
        f = c_mul(f, t);
        if(c_type(t) == C_POW && c_integer(c_arg(t, 1), &m)) t = c_arg(t, 0);
        if(c_type(t) == C_NUM) continue;
        while(m-- > 0 && nf < 8) fs[nf++] = t;
    }
    static char const *const rc[2] = { "R", "C" };
    char b[96];
    for(int k = 0; k < nf; k++) {
        bool done = false;
        for(int op = 0; op < 5 && !done; op++) for(int way = 1; way >= 0 && !done; way--) for(int i = 0; i < 3 && !done; i++) for(int j = 0; j < (op == 1 || op == 2 ? 3 : 1) && !done; j++) {
            /* line i: as it is, less line j, plus line j, or all three added (4: and it is the first line only) */
            if((op == 1 || op == 2) && i == j) continue;
            if(op >= 3 && i) continue;
            if(op == 4) continue;
            cx n[3];
            bool all = true, some = false;
            for(int q = 0; q < 3 && all; q++) {
                #define AT(l) (way ? mat_at(&M, q, l) : mat_at(&M, l, q))
                n[q] = op == 0 ? AT(i) : op == 1 ? c_sub(AT(i), AT(j)) : op == 2 ? c_add(AT(i), AT(j)) : c_add(c_add(AT(0), AT(1)), AT(2));
                #undef AT
                n[q] = cas_expand(n[q]);
                if(!zero_e(n[q])) { some = true; all = f_divides(fs[k], n[q]); }
            }
            if(!all || !some) continue;
            for(int q = 0; q < 3; q++) M.m[way ? q * 3 + i : i * 3 + q] = over(n[q], fs[k]);
            out = c_mul(out, fs[k]);
            if(op == 0) snprintf(b, sizeof b, "Take (" R0 ") out of %s%d:", rc[way], i + 1);
            else if(op == 3) snprintf(b, sizeof b, "%s1+%s2+%s3 in place of %s1, take out (" R0 "):", rc[way], rc[way], rc[way], rc[way]);
            else snprintf(b, sizeof b, "%s%d%s%s%d, then take out (" R0 "):", rc[way], i + 1, op == 1 ? "-" : "+", rc[way], j + 1);
            fw(b, fs[k]);
            mw("det of #", &M);
            done = true;
        }
        if(!done) break;
        if(cas_error) return fail("Math ERROR", NULL, 0);
    }
    cx rest = det_of(&M), rf = c_int(1);
    fw("Expand what is left: " R0, rest);
    na = letter_factors(rest, all, 10);
    for(int i = 0; i < na; i++) rf = c_mul(rf, all[i]);
    if(c_type(rf) != C_ADD && c_cmp(rf, rest)) fw("= " R0, rf);
    cas_error = 0;
    fw("det = " R0, f);
    /* the product is the determinant */
    if(!near_eq(c_mul(out, rest), d, S_X)) return fail("Math ERROR", "Not factorised", 0);
    fa(plab(""), "det = " R0, f);
    next_part();
    head("When is it singular?");
    fl("When a bracket is 0:");
    for(int k = 0; k < nf; k++) { bool dup = false; for(int j = 0; j < k; j++) dup |= !c_cmp(fs[j], fs[k]); if(!dup) fw(R0 " = 0", fs[k]); }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Transformations as matrices -----------------------------------------------------------

/* choices: 0 rotation about O, 1 reflection in y = x tan, 2 reflection in y = mx, 3 enlargement, 4, 5 stretches, 6, 7 shears,
   8..10 rotations about the axes, 11..13 reflections in x, y, z = 0 */
static bool t_ftrm(A, uint8_t const *ch)
{
    int k = ch[0];
    bool ok = true, deg = false, d3 = k >= 8;
    cx v = 0, z = c_int(0), one = c_int(1), th = 0;
    if(k > 13) k = 0;
    if(k < 11) {
        if(!a[1][0]) return fail("Missing Value", "Fill in the angle, m\nor the scale factor", 1);
        v = fparse(a[1], 1, &ok, false);
        if(!ok) return false;
    }
    if(k == 0 || k == 1 || (k >= 8 && k <= 10)) {      /* degrees, unless it has a pi in it */
        deg = c_free_of(v, S_PI) && !cas_has_letter(v);
        th = deg ? sm(c_mul(v, c_div(Pi(), c_int(180)))) : v;
    }
    fm_t T = { { 0 }, d3 ? 3 : 2, d3 ? 3 : 2 };
    for(int i = 0; i < T.r * T.r; i++) T.m[i] = i % (T.r + 1) ? z : one;
    head("Its matrix");
    if(th) {
        cx w = k == 1 ? sm(c_mul(c_int(2), th)) : th, C = sm(c_fn(F_COS, w)), s = sm(c_fn(F_SIN, w));
        if(k == 0) fl("cos " THETA ", -sin " THETA " over sin " THETA ", cos " THETA " (booklet)");
        if(k == 1) fl("cos 2" THETA ", sin 2" THETA " over sin 2" THETA ", -cos 2" THETA " (booklet)");
        if(k >= 8) fl("(1, 0, 0), (0, 1, 0), (0, 0, 1) go to its columns");
        fw(k == 1 ? "cos 2" THETA " = " R0 ", sin 2" THETA " = " R1 : "cos " THETA " = " R0 ", sin " THETA " = " R1, C, s);
        cx n = sm(c_neg(s));
        if(k == 0) { T.m[0] = T.m[3] = C; T.m[1] = n; T.m[2] = s; }
        if(k == 1) { T.m[0] = C; T.m[1] = T.m[2] = s; T.m[3] = sm(c_neg(C)); }
        if(k == 8) { T.m[4] = T.m[8] = C; T.m[5] = n; T.m[7] = s; }
        if(k == 9) { T.m[0] = T.m[8] = C; T.m[2] = s; T.m[6] = n; }
        if(k == 10) { T.m[0] = T.m[4] = C; T.m[1] = n; T.m[3] = s; }
    }
    else if(k == 2) {
        cx q = c_add(one, c_mul(v, v)), C = sm(c_div(c_sub(one, c_mul(v, v)), q)), s = sm(c_div(c_mul(c_int(2), v), q));
        fw("y = x tan " THETA ", so tan " THETA " = " R0, v);
        double an = fval(v);
        if(isfinite(an)) { cx t = fangle(atan(an)); if(!c_free_of(t, S_PI)) fw(THETA " = " R0, t); }
        fl("cos 2" THETA ", sin 2" THETA " over sin 2" THETA ", -cos 2" THETA " (booklet)");
        fw("cos 2" THETA " = " FRA("1-tan" SQ THETA, "1+tan" SQ THETA) " = " R0, C);
        fw("sin 2" THETA " = " FRA("2tan " THETA, "1+tan" SQ THETA) " = " R0, s);
        T.m[0] = C; T.m[1] = T.m[2] = s; T.m[3] = sm(c_neg(C));
    }
    else if(k == 3) T.m[0] = T.m[3] = v;
    else if(k == 4) T.m[0] = v;
    else if(k == 5) T.m[3] = v;
    else if(k == 6) T.m[1] = v;
    else if(k == 7) T.m[2] = v;
    else { T.m[(k - 11) * 4] = c_int(-1); fl("Only that coordinate changes sign"); }
    if(k >= 3 && k <= 7) fl("(1, 0) goes to its 1st column, (0, 1) to its 2nd");
    mw("N = #", &T);
    ma(plab(""), "N = #", &T);
    next_part();
    fm_t M, F = T;
    if(!mat_read(a, 3, &M)) return false;
    if(M.r) {
        if(M.r != T.r || M.c != T.r) return fail("Dimension ERROR", d3 ? "3 rows of 3" : "2 rows of 2", 3);
        head("M first, then N");
        fl("The first one stands on the right: NM");
        F = fm_mul(&T, &M);
        mw("NM = ## = #", &T, &M, &F);
        ma(plab(""), "NM = #", &F);
        next_part();
    }
    if(a[6][0]) {
        v3_t p;
        char t[210];
        snprintf(t, sizeof t, "%s", a[6]);
        if(!d3) { char *e = strrchr(t, ')'); if(e && strlen(t) < 200) strcpy(e, ",0)"); }
        if(!v3_read(t, (int)strlen(t), &p)) return fail("Syntax ERROR", "Ends at: a point, (3,8)", 6);
        cx d = det_of(&F);
        if(zero_e(d)) return fail("Math ERROR", "Singular: no way back", 3);
        head("Where the point came from");
        fl("P = (matrix)" INV1 " times where it ends");
        fm_t co, adj, e = v_col(&p, F.r), o;
        det_lines(M.r ? "(NM)" : "N", &F);
        cofactors(&F, &co, &adj);
        o = fm_mul(&adj, &e);
        for(int i = 0; i < F.r; i++) o.m[i] = shortest(sm(c_div(o.m[i], d)));
        mw("P = #", &o);
        ma(plab(""), "P = #", &o);
        char x[2][24];
        num(fval(o.m[0]), 6, x[0], sizeof x[0]); num(fval(o.m[1]), 6, x[1], sizeof x[1]);
        char b[80];
        if(F.r == 2) { snprintf(b, sizeof b, "= (%s, %s)", x[0], x[1]); fl(b); answer_text(b); }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Limits --------------------------------------------------------------------------------

/* f as top over bottom: powers below 0 (and e^(-..) as x grows) go down */
static void lim_frac(cx f, bool grow, cx *N, cx *D)
{
    *N = *D = c_int(1);
    if(c_type(f) == C_ADD) { cx t = cas_together(f); if(t && !cas_error) f = t; cas_error = 0; }
    for(int i = 0; i < (c_type(f) == C_MUL ? c_n(f) : 1); i++) {
        cx t = c_type(f) == C_MUL ? c_arg(f, i) : f;
        bool down = false;
        int64_t p, q;
        if(c_type(t) == C_NUM && c_rational(t, &p, &q) && q > 1) { *N = c_mul(*N, c_int(p)); *D = c_mul(*D, c_int(q)); continue; }
        if(c_type(t) == C_POW) {
            cx e = c_arg(t, 1);
            if(c_type(e) == C_NUM) down = c_float(e) < 0;
            else if(grow) { double a1 = lev(e, S_X, 1e3), a2 = lev(e, S_X, 2e3); down = a2 < a1 && a2 < 0; }
        }
        if(down) *D = c_mul(*D, c_pow(c_arg(t, 0), sm(c_neg(c_arg(t, 1))))); else *N = c_mul(*N, t);
    }
}
/* what e does as x goes to a (at) or grows: 0 to a number (*v), 1 to infinity, 2 not known */
static int goes(cx e, bool inf, double at, double *v)
{
    if(!inf) {
        double w = lev(e, S_X, at);
        if(isfinite(w)) { *v = fabs(w) < 1e-10 ? 0 : w; return 0; }
        double h1 = lev(e, S_X, at + 1e-6), h2 = lev(e, S_X, at + 1e-9);
        if(!isfinite(h1)) { h1 = lev(e, S_X, at - 1e-6); h2 = lev(e, S_X, at - 1e-9); }
        if(!isfinite(h1) || !isfinite(h2)) return 2;
        if(fabs(h2) > fabs(h1) * 1.2 && fabs(h2) > 8) return 1;
        if(fabs(h1 - h2) < 1e-4 * (1 + fabs(h2))) { *v = fabs(h2) < 1e-4 ? 0 : h2; return 0; }
        return 2;
    }
    double p = lev(e, S_X, 40), q = lev(e, S_X, 400), r = lev(e, S_X, 700);
    if(isnan(q) || isnan(r) || isnan(p)) return 2;
    if(!isfinite(r) || (fabs(r) > fabs(q) * 1.05 && fabs(q) > fabs(p) * 1.2)) return 1;
    if(fabs(r) < 1e-6 || (fabs(r) < fabs(q) * 0.8 && fabs(q) < fabs(p) * 0.4)) { *v = 0; return 0; }
    if(fabs(r - q) < 1e-2 * (1 + fabs(r))) { *v = r; return 0; }
    return 2;
}
static bool t_flim(A, uint8_t const *ch)
{
    bool ok = true, inf = !a[2][0];
    cx f = fparse(a[1], 1, &ok, false), at = 0, X = c_sym(S_X);
    if(!ok) return false;
    if(!inf) {
        at = fparse(a[2], 2, &ok, false);
        if(!ok) return false;
        if(!c_free_of(at, S_INF)) inf = true;
        else if(!isfinite(fval(at))) return fail("Syntax ERROR", "x tends to: a number", 2);
    }
    double av = inf ? 0 : fval(at), nv = 0, dv = 0;
    cx N, D, res = 0;
    bool big = false;
    lim_frac(f, inf, &N, &D);
    /* 0 times infinity: x^k ln x is ln x over x^-k */
    int gn = goes(N, inf, av, &nv), gd = goes(D, inf, av, &dv);
    head(ch[0] == 1 && !inf && av == 0 ? "By the Maclaurin series" : "The form it takes");
    if(c_is(D, 1) && gn != 1 && c_type(N) == C_MUL) {
        cx lg = c_int(1), rest = c_int(1);
        for(int i = 0; i < c_n(N); i++) { cx t = c_arg(N, i); double w; if(goes(t, inf, av, &w) == 1) lg = c_mul(lg, t); else rest = c_mul(rest, t); }
        if(!c_is(lg, 1) && !c_is(rest, 1)) {
            fw("Write it as " R0 "\xb9(" R1 ")", lg, c_pow(rest, c_int(-1)));
            N = lg; D = sm(c_pow(rest, c_int(-1)));
            gn = goes(N, inf, av, &nv); gd = goes(D, inf, av, &dv);
        }
    }
    if(ch[0] == 1 && !inf && av == 0) {     /* both as series */
        cx s1 = 0, s2 = 0;
        int m1 = 0, m2 = 0;
        for(int n = 2; n <= 8 && !res; n += 2) {
            cx c1[13], c2[13];
            s1 = cas_series(N, S_X, n); s2 = cas_series(D, S_X, n);
            cas_work_reset();
            if(!s1 || !s2 || cas_error) { cas_error = 0; return fail("Math ERROR", "No series at 0: choose\nl'H\xe6\x15pital's rule", 0); }
            int d1 = cas_poly(s1, S_X, c1, 12), d2 = cas_poly(s2, S_X, c2, 12);
            if(d1 < 0 || d2 < 0 || cas_error) { cas_error = 0; continue; }
            for(m1 = 0; m1 <= d1 && c_is(c1[m1], 0); m1++) { }
            for(m2 = 0; m2 <= d2 && c_is(c2[m2], 0); m2++) { }
            if(m2 > d2 || m1 > d1) continue;
            fw("Top = " R0 "+...", s1);
            fw("Bottom = " R0 "+...", s2);
            if(m1 < m2) { big = true; res = c_int(0); break; }
            if(m2) fw("Divide top and bottom by " R0 ":", c_powi(X, m2));
            fw(FRA(R0 "+...", R1 "+..."), cas_expand(c_mul(s1, c_powi(X, -m2))), cas_expand(c_mul(s2, c_powi(X, -m2))));
            fw("As x" TO_ "0 the terms with x go to 0");
            res = m1 > m2 ? c_int(0) : sm(c_div(c1[m1], c2[m2]));
        }
        if(!res) return fail("Math ERROR", "No limit found", 1);
    }
    else for(int turn = 0; turn < 8; turn++) {
        char w[2][24];
        if(gn == 2 || gd == 2) return fail("Math ERROR", "No limit found", 1);
        bool z0 = gn == 0 && nv == 0 && gd == 0 && dv == 0, ii = gn == 1 && gd == 1;
        if(c_is(D, 1) && !turn) { }
        else if(z0) { fw("Top: " R0 TO_ "0", N); fw("Bottom: " R0 TO_ "0", D); }
        else if(ii) { fw("Top: " R0 " grows without limit", N); fw("Bottom: " R0 " grows without limit", D); }
        else {
            snprintf(w[0], 24, "%s", dtx(nv)); snprintf(w[1], 24, "%s", dtx(dv));
        }
        if(!z0 && !ii) {
            if(gn == 1 || (gd == 0 && dv == 0)) { big = true; res = c_int(0); }
            else if(gd == 1) { fl("The top stays finite and the bottom grows: the limit is 0"); res = c_int(0); }
            else {
                res = inf ? near_rat(nv / dv) : sm(c_div(cas_subst(N, S_X, at), cas_subst(D, S_X, at)));
                if(!res || cas_error || !isfinite(fval(res))) { cas_error = 0; res = near_rat(nv / dv); if(!res) return fail("Math ERROR", "No limit found", 1); }
                if(!inf) { fw("Put x = " R0 " in " R1 ":", at, c_div(N, D)); }
                fw("= " R0, res);
            }
            break;
        }
        if(turn) fl(z0 ? "Still 0\xb9" "0: differentiate both again" : "Still " INFT "\xb9" INFT ": differentiate both again");
        else fl(z0 ? "So it is 0\xb9" "0: l'H\xe6\x15pital's rule" : "So it is " INFT "\xb9" INFT ": l'H\xe6\x15pital's rule");
        if(!turn) fl("Differentiate the top and the bottom, each on its own:");
        cx n1 = sm(cas_diff(N, S_X)), d1 = sm(cas_diff(D, S_X));
        fw("Top' = " R0, n1);
        fw("Bottom' = " R0, d1);
        cx q = sm(cas_together(c_div(n1, d1)));
        if(cas_error || !q) return fail("Math ERROR", "No limit found", 1);
        cx N2, D2;
        lim_frac(q, inf, &N2, &D2);
        /* cancelled only where it gets shorter: 1/x over x^-3 is x^2 */
        if(ii || c_free_of(D2, S_X)) { if(c_cmp(N2, n1) || c_cmp(D2, d1)) fw("Top'\xb9" "Bottom' = " R0, c_div(N2, D2)); N = N2; D = D2; }
        else { N = n1; D = d1; }
        gn = goes(N, inf, av, &nv); gd = goes(D, inf, av, &dv);
        if(gd == 0 && dv != 0 && c_free_of(D, S_X) && gn == 1) { big = true; res = c_int(0); break; }
    }
    if(!res) return fail("Math ERROR", "No limit found", 1);
    char l[40];
    if(big) {
        fl("It grows without limit: there is no limit");
        answer_text(plab("No limit: it grows"));
        return true;
    }
    /* against the function's own values */
    double want = fval(res), g1 = lev(f, S_X, inf ? 600 : av + 1e-4), g2 = lev(f, S_X, inf ? 700 : av - 1e-4);
    if(!isfinite(g1)) g1 = g2;
    if(!inf) for(double h = 1e-3; h < 0.03; h *= 10) {      /* 1e-4 loses all its figures over x^4 */
        double g3 = lev(f, S_X, av + h);
        if(isfinite(g3) && fabs(g3 - want) < fabs(g1 - want)) g1 = g3;
    }
    if(isfinite(g1) && fabs(g1 - want) > 2e-2 * (1 + fabs(want))) return fail("Math ERROR", "No limit found", 1);
    snprintf(l, sizeof l, "Limit=");
    S->value(plab(l), res);
    if(inf) fw("So as x" TO_ INFT ", " R0 TO_ R1, f, res); else fw("So as x" TO_ R0 ", " R1 TO_ R2, at, f, res);
    return !cas_error || fail("Math ERROR", NULL, 1);
}

//--- Inequalities --------------------------------------------------------------------------

/* e with its first |..|s as +u or -u (bit k of sg: the kth one is -u) */
static cx abs_out(cx e, int sg, int *k)
{
    int t = c_type(e);
    if(t == C_NUM || t == C_FLT || t == C_SYM) return e;
    if(t == C_FN) {
        cx u = abs_out(c_arg(e, 0), sg, k);
        if(c_kind(e) != F_ABS) return c_fn(c_kind(e), u);
        int b = (*k)++;
        return sg >> b & 1 ? c_neg(u) : u;
    }
    if(t == C_POW) return c_pow(abs_out(c_arg(e, 0), sg, k), abs_out(c_arg(e, 1), sg, k));
    cx s = c_int(t == C_ADD ? 0 : 1);
    if(t != C_ADD && t != C_MUL) return e;
    for(int i = 0; i < c_n(e); i++) { cx u = abs_out(c_arg(e, i), sg, k); s = t == C_ADD ? c_add(s, u) : c_mul(s, u); }
    return s;
}
/* the roots of h(x) = 0 in lo..hi, exact, in order; -1: they can't be found */
static int roots_in(cx h, double lo, double hi, bool dom, cx *v, double *x, int max)
{
    int n = 0;
    double rx[16];
    cx rv[16], so;
    h = sm(h);
    if(cas_error) { cas_error = 0; return -1; }
    if(c_free_of(h, S_X)) return 0;
    if(cas_has_trig(h, S_X) && dom) so = cas_trigsolve(c_rel(R_EQ, h, c_int(0)), S_X, near_rat(lo) ? near_rat(lo) : fangle(lo), near_rat(hi) ? near_rat(hi) : fangle(hi), Pi());
    else so = cas_solve(h, S_X);
    cas_work_reset();
    if(cas_error || !so) { cas_error = 0; return -1; }
    int m = real_roots(so, rx, rv, 16);
    for(int i = 0; i < m && n < max; i++) if(!dom || (rx[i] > lo - 1e-9 && rx[i] < hi + 1e-9)) { v[n] = rv[i]; x[n++] = rx[i]; }
    return n;
}
static int add_crit(cx v, double x, int kind, cx *cv, double *cx_, uint8_t *ck, int n)
{
    int j = 0;
    while(j < n && cx_[j] < x - 1e-9) j++;
    if(j < n && fabs(cx_[j] - x) < 1e-9) { if(kind) ck[j] = 1; return n; }
    if(n >= 12) return n;
    for(int i = n; i > j; i--) { cv[i] = cv[i - 1]; cx_[i] = cx_[i - 1]; ck[i] = ck[i - 1]; }
    cv[j] = v; cx_[j] = x; ck[j] = (uint8_t)kind;
    return n + 1;
}
static bool t_fineq(A, uint8_t const *ch)
{
    static char const *const sg[4] = { "<", ">", LE, GE };
    bool ok = true, dom = a[3][0] || a[4][0];
    cx L = fparse(a[0], 0, &ok, false), R = a[2][0] ? fparse(a[2], 2, &ok, false) : c_int(0);
    if(!ok) return false;
    int o = ch[1] < 4 ? ch[1] : 0;
    double lo = -1e6, hi = 1e6;
    cx lx = a[3][0] ? fparse(a[3], 3, &ok, false) : 0, hx = a[4][0] ? fparse(a[4], 4, &ok, false) : 0;
    if(!ok) return false;
    if(!c_free_of(L, SY) || (fletter(L, S_X) >= 0) || (fletter(R, S_X) >= 0)) return fail("Syntax ERROR", "In x only, with numbers", 0);
    if(lx) lo = fval(lx);
    if(hx) hi = fval(hx);
    if((cas_has_trig(L, S_X) || cas_has_trig(R, S_X)) && !(lx && hx)) return fail("Missing Value", "From and To: the values of x\nthe question gives", 3);
    cx h = c_sub(L, R), cv[12];
    double cx_[12];
    uint8_t ck[12];
    int n = 0, na = 0;
    abs_out(h, 0, &na);
    char b[96];
    head("Where the two sides are equal");
    cx tg = na ? 0 : cas_together(h), top = 0, bot = 0;
    if(tg && !cas_error) { top = cas_top(tg); bot = cas_together(c_div(top, tg)); }
    cas_error = 0;
    bool frac = bot && !c_free_of(bot, S_X) && !cas_has_trig(h, S_X);
    if(na > 3) return fail("Math ERROR", "Too many | | for this", 0);
    if(frac) {
        cx tf = cas_factor(top), bf = cas_factor(bot);
        cas_error = 0;
        if(!c_is(R, 0)) fl("Take everything to one side, as one fraction:");
        snprintf(b, sizeof b, FRA(R0, R1) " %s 0", sg[o]);
        fw(b, tf && !cas_error ? tf : top, bf ? bf : bot);
        fl("(don't multiply by a bottom that can be negative)");
        double x[8]; cx v[8];
        int m = roots_in(top, lo, hi, dom, v, x, 8);
        if(m < 0) return fail("Math ERROR", "The top's zeros can't be\nfound exactly", 0);
        for(int i = 0; i < m; i++) { fw("Top 0: x = " R0, v[i]); n = add_crit(v[i], x[i], 0, cv, cx_, ck, n); }
        m = roots_in(bot, lo, hi, dom, v, x, 8);
        if(m < 0) return fail("Math ERROR", "The bottom's zeros can't be\nfound exactly", 0);
        for(int i = 0; i < m; i++) { fw("Bottom 0: x = " R0 " (never allowed)", v[i]); n = add_crit(v[i], x[i], 1, cv, cx_, ck, n); }
    }
    else for(int s = 0; s < 1 << na; s++) {
        int k = 0;
        cx e = abs_out(h, s, &k);
        k = 0;
        cx l1 = abs_out(L, s, &k), r1 = abs_out(R, s, &k);
        double x[12]; cx v[12];
        if(!na) {
            if(!c_is(R, 0) || cas_has_trig(h, S_X)) fw(R0 " = " R1, L, R);
            if(!c_is(R, 0) && !cas_has_trig(h, S_X)) fw(R0 " = 0", cas_expand(h));
            cx f = cas_has_trig(h, S_X) ? 0 : cas_factor(cas_expand(h));
            if(f && !cas_error && c_type(f) != C_ADD) fw(R0 " = 0", f);
            cas_error = 0;
        }
        else fw(s ? "Other sign: " R0 " = " R1 : "As it is: " R0 " = " R1, l1, r1);
        int m = roots_in(e, lo, hi, dom, v, x, 12);
        if(m < 0) return fail("Math ERROR", "Where they are equal can't be\nfound exactly", 0);
        for(int i = 0; i < m; i++) {
            double w = lev(h, S_X, x[i]);
            if(!isfinite(w) || fabs(w) > 1e-6 * (1 + fabs(x[i]))) { if(na) fw("x = " R0 ": not where the sides are equal", v[i]); continue; }
            fw("x = " R0, v[i]);
            n = add_crit(v[i], x[i], 0, cv, cx_, ck, n);
        }
        if(!m && na) fl("No real roots");
    }
    if(!n) fl("They are never equal");
    next_part();
    head("Try a value between them");
    double A0 = lx ? lo : n ? cx_[0] - 2 : -1, B0 = hx ? hi : n ? cx_[n - 1] + 2 : 1;
    bool in[13];
    char w[24], t[24];
    for(int i = 0; i <= n; i++) {
        double p = i ? cx_[i - 1] : A0, q = i < n ? cx_[i] : B0, m = (p + q) / 2;
        if(q - p < 1e-9) { in[i] = false; continue; }
        double nice = q - p > 1 ? (floor(m) > p + 1e-9 ? floor(m) : ceil(m)) : m;
        if(nice > p && nice < q) m = nice;
        double e = lev(h, S_X, m);
        /* no root missed: the same sign all along the gap */
        for(int j = 1; j < 40; j++) { double e2 = lev(h, S_X, p + (q - p) * j / 40); if(isfinite(e2) && isfinite(e) && e * e2 < -1e-12) return fail("Math ERROR", "Where they are equal can't be\nfound exactly", 0); }
        in[i] = isfinite(e) && (o & 1 ? e > 0 : e < 0);
        num(m, 4, t, sizeof t); num(e, 4, w, sizeof w);
        snprintf(b, sizeof b, "x=%s: left-right = %s, %s", t, w, in[i] ? "true" : "false");
        fl(b);
    }
    next_part();
    head("The values of x");
    /* the pieces: runs of gaps joined over an equal point that counts */
    bool eq = o >= 2;
    cx ref[10];
    char ans[160] = "", set[200] = "";
    int nr = 0, pieces = 0;
    for(int i = 0; i <= n; ) {
        bool pt = i < n && eq && !ck[i] && !in[i] && !in[i + 1];
        if(!in[i] && !pt) { i++; continue; }
        if(pt && !in[i]) {                  /* one point alone */
            if(nr > 9) break;
            int k = (int)strlen(ans), g = (int)strlen(set);
            snprintf(ans + k, sizeof ans - k, "%sx = \x06%d", pieces ? " or " : "", nr);
            snprintf(set + g, sizeof set - g, "%s{\x06%d}", pieces ? " " UNI " " : "", nr);
            ref[nr++] = cv[i]; pieces++; i++;
            continue;
        }
        int j = i;
        char ex[60] = "";                   /* a point left out in the middle: x<5, x not -3/2 */
        while(j < n && in[j + 1] && !ck[j] && (eq || nr < 7)) {
            if(!eq) { snprintf(ex + strlen(ex), sizeof ex - strlen(ex), ", x" NE "\x06%d", nr); ref[nr++] = cv[j]; }
            j++;
        }
        bool lf = i > 0 || lx, rt = j < n || hx, lc = i > 0 ? eq && !ck[i - 1] : true, rc = j < n ? eq && !ck[j] : true;
        if(nr > 8) break;
        char p[120];
        int m = 0;
        if(lf && !rt) { m = snprintf(p, sizeof p, "x%s\x06%d", lc ? GE : ">", nr); ref[nr++] = i ? cv[i - 1] : lx; }
        else {
            if(lf) { m = snprintf(p, sizeof p, "\x06%d%s", nr, lc ? LE : "<"); ref[nr++] = i ? cv[i - 1] : lx; }
            m += snprintf(p + m, sizeof p - m, "x");
            if(rt) { snprintf(p + m, sizeof p - m, "%s\x06%d", rc ? LE : "<", nr); ref[nr++] = j < n ? cv[j] : hx; }
            else snprintf(p + m, sizeof p - m, " is any value");
        }
        snprintf(p + strlen(p), sizeof p - strlen(p), "%s", ex);
        int k = (int)strlen(ans), g = (int)strlen(set);
        snprintf(ans + k, sizeof ans - k, "%s%s", pieces ? " or " : "", p);
        snprintf(set + g, sizeof set - g, "%s{x : %s}", pieces ? " " UNI " " : "", p);
        pieces++;
        i = j + 1;
    }
    if(!pieces) { fl("None"); answer_text(plab("No values of x")); return true; }
    for(int i = nr; i < 10; i++) ref[i] = c_int(0);
    fw(ans, ref[0], ref[1], ref[2], ref[3], ref[4], ref[5], ref[6], ref[7], ref[8], ref[9]);
    fw("In set notation: ");
    fw(set, ref[0], ref[1], ref[2], ref[3], ref[4], ref[5], ref[6], ref[7], ref[8], ref[9]);
    fa(plab(""), ans, ref[0], ref[1], ref[2], ref[3], ref[4], ref[5], ref[6], ref[7], ref[8], ref[9]);
    fa(plab(""), set, ref[0], ref[1], ref[2], ref[3], ref[4], ref[5], ref[6], ref[7], ref[8], ref[9]);
    return !cas_error || fail("Math ERROR", NULL, 0);
}
