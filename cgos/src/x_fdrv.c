/* A discrete random variable with letters in its table (XS_FDRV): Further Maths' (V110FMSTATS), but Edexcel's A-level
   (9MA0) asks it too, so it is in A-level Maths' part, not with x_fstats.h */
#include "x_fbase.h"
#include "board.h"
#include "eval.h"
#include "letters.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shortcall.h"

#define DRV 20
/* Two equations = 0 in two letters, one of them not linear (b and b^2 in the table): one letter from the equation it
   is linear in, put into the other; the answer that makes every p a probability */
static bool fs_two(cx e1, cx e2, int l1, int l2, cx const *p, int n, cx *v1, cx *v2)
{
    for(int k = 0; k < 4; k++) {
        cx e = k & 1 ? e2 : e1, o = k & 1 ? e1 : e2;
        int s = k & 2 ? l2 : l1, u = k & 2 ? l1 : l2;       /* s is made the subject, u solved for */
        cx c = sm(cas_diff(e, s));
        if(!c || c_is(c, 0) || !c_free_of(c, s) || !c_free_of(c, u)) continue;
        cx sub = sm_ex(c_neg(c_div(cas_subst(e, s, c_int(0)), c))), q = sub ? sm_ex(cas_subst(o, s, sub)) : 0;
        if(!q || cas_error || c_free_of(q, u)) { cas_error = 0; continue; }
        cx so = cas_solve(c_rel(R_EQ, q, c_int(0)), u);
        cas_work_reset();
        int m = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
        cas_error = 0;
        for(int i = 0; i < m; i++) {
            cx vu = c_type(so) == C_LIST ? c_arg(so, i) : so, vs = sm(cas_subst(sub, u, vu));
            bool good = vs != 0;
            for(int j = 0; j < n && good; j++) { double w = fval(sm(cas_subst(cas_subst(p[j], s, vs), u, vu))); good = w >= -1e-9 && w <= 1 + 1e-9; }
            if(!good) continue;
            fw(R0 " = " R1 ", so " R2 " = 0", c_sym(s), sub, q);
            if(m > 1) sy("(the other answer gives a probability below 0 or over 1)");
            *v1 = k & 2 ? vu : vs; *v2 = k & 2 ? vs : vu;
            return true;
        }
    }
    return false;
}
/* p = (its share of) log to the base B of w: the number B, w and the share's 1; false: p is no logarithm */
static bool fs_log(cx p, cx *w, double *B)
{
    cx ln = 0;
    if(c_type(p) == C_FN && c_kind(p) == F_LN) ln = p;
    if(c_type(p) == C_MUL) for(int i = 0; i < c_n(p); i++) if(c_type(c_arg(p, i)) == C_FN && c_kind(c_arg(p, i)) == F_LN) ln = c_arg(p, i);
    if(!ln) return false;
    double k = fval(sm_div(p, ln));
    if(!(k > 0)) return false;
    *w = c_arg(ln, 0);
    *B = exp(1 / k);
    if(fabs(*B - round(*B)) < 1e-7 * *B) *B = round(*B);
    return true;
}
/* Several letters and no second equation (Edexcel, 9MA0/31 Oct21 Q6): the probabilities add to 1, and each is above 0. kind 0:
   that equation is as far as it goes; 1 whole numbers, 2 all different: every way that fits is looked for. The values
   go into p and x. *done: found, one way only */
#define FL_MAX 4
#define FL_RNG 200
static bool fs_letters(cx *p, cx *x, int n, cx T, int const *ls, int nl, int kind, cx EX, bool *done)
{
    char const *nm[FL_MAX];
    char t[240], b[FL_MAX][8];
    *done = false;
    for(int i = 0; i < nl; i++) { fm_sym_name(ls[i], b[i]); nm[i] = b[i]; }
    head("The probabilities add up to 1");
    cx W[DRV], pr = c_int(1);
    double B = 0, b1;
    bool log = true, bare = true;
    for(int i = 0; i < n && log; i++) {
        log = fs_log(p[i], &W[i], &b1) && (!i || fabs(b1 - B) < 1e-9 * B);
        if(!log) break;
        B = b1; pr = c_mul(pr, W[i]);
        if(c_type(W[i]) != C_SYM) bare = false;
    }
    double tot = 0;                             /* what the letters multiply to */
    if(log) {
        pr = sm(pr);
        sy("log a+log b=log ab, all to the base %J:", B);
        fw("log(" R0 ") = 1, base " R1, pr, B == floor(B) ? c_int((int64_t)B) : c_flt(B));
        fw("so " R0 " = " R1, pr, B == floor(B) ? c_int((int64_t)B) : c_flt(B));
        tot = B;
        fa(plab(""), R0 "=" R1, pr, B == floor(B) ? c_int((int64_t)B) : c_flt(B));
        if(bare) {
            sy("Each probability is more than 0, and a log is more than 0 only for a number above 1:");
            int m = 0;
            t[0] = 0;
            for(int i = 0; i < nl; i++) m += snprintf(t + m, sizeof t - m, "%s%s>1", i ? ", " : "", nm[i]);
            sy_put(t);
            answer_text(t);
        }
    }
    else { fw(R0 " = 1", T); fa(plab(""), R0 "=1", T); sy("and each probability is more than 0"); }
    if(!kind) {
        sy("That is one equation for %J letters. If the question says they are whole numbers (integers), set Letters are:", (double)nl);
        if(nl == 2) sy("If it gives E(X), fill in E(X) given");
        sy("E(X), Var(X) and the rest need their values");
        answer_text(nl == 2 ? "Next: E(X) given, or Letters are" : "Whole numbers? Set Letters are");
        return true;
    }
    part_head(kind == 2 ? "Different whole numbers" : "Whole numbers");
    /* each letter's share of the total at 1, 2 ... : every probability must have one letter only */
    double *g = malloc(FL_MAX * (FL_RNG + 1) * sizeof *g);
    if(!g) return fail("Memory ERROR", NULL, -1);
    double c0 = 0;
    int one[DRV];
    bool ok = true, same = true;
    for(int i = 0; i < n && ok; i++) {
        one[i] = -1;
        for(int k = 0; k < nl; k++) if(!c_free_of(p[i], ls[k])) { if(one[i] >= 0) ok = false; one[i] = k; }
        if(one[i] < 0) c0 += fval(p[i]);
    }
    for(int k = 0; k < nl && ok; k++) {
        double sv[S_COUNT];
        for(int s = 0; s < S_COUNT; s++) sv[s] = NAN;
        bool any = false;
        for(int v = 1; v <= FL_RNG; v++) {
            double u = 0;
            sv[ls[k]] = v;
            for(int i = 0; i < n; i++) if(one[i] == k) { double q = cas_eval(p[i], sv); any = true; u = q > 1e-12 && q <= 1 + 1e-9 ? u + q : NAN; }
            g[k * (FL_RNG + 1) + v] = u;
        }
        if(!any || !isnan(g[k * (FL_RNG + 1) + FL_RNG])) ok = false;    /* (no end to the search, or a letter only in x) */
        for(int v = 1; v <= FL_RNG && k; v++) { double u = g[k * (FL_RNG + 1) + v], w = g[v]; if(isnan(u) != isnan(w) || (!isnan(u) && fabs(u - w) > 1e-12)) same = false; }
    }
    if(!ok) { free(g); return fail("Can't Solve", "Whole numbers: only when each\nprobability has one letter in it", 8); }
    int v[FL_MAX] = { 0 }, sol[6][FL_MAX], ns = 0, k = 0;
    double part_[FL_MAX + 1] = { c0 };
    v[0] = 0;
    while(k >= 0) {                             /* depth first, stopping as soon as the total passes 1 */
        if(++v[k] > FL_RNG) { k--; continue; }
        double u = g[k * (FL_RNG + 1) + v[k]];
        if(isnan(u) || part_[k] + u > 1 + 1e-9) continue;
        bool dup = false;
        for(int i = 0; i < k && kind == 2; i++) if(v[i] == v[k]) dup = true;
        if(dup) continue;
        part_[k + 1] = part_[k] + u;
        if(k < nl - 1) { v[k + 1] = same ? v[k] - 1 : 0; k++; continue; }
        if(fabs(part_[nl] - 1) > 1e-9) continue;
        if(EX) {                                /* E(X) given too */
            double sv[S_COUNT], E = 0;
            for(int s = 0; s < S_COUNT; s++) sv[s] = NAN;
            for(int i = 0; i < nl; i++) sv[ls[i]] = v[i];
            for(int i = 0; i < n; i++) E += cas_eval(x[i], sv) * cas_eval(p[i], sv);
            if(!(fabs(E - fval(EX)) < 1e-6 * (1 + fabs(E)))) continue;
        }
        if(ns < 6) memcpy(sol[ns], v, sizeof v);
        ns++;
    }
    free(g);
    if(!ns) return fail("No Solution", "No whole numbers make the\nprobabilities add to 1", 1);
    if(log && bare && B == floor(B)) {          /* 36=2x2x3x3 */
        int r = (int)B, m = snprintf(t, sizeof t, "%d = ", r), c = 0;
        for(int q = 2; q <= r && m < 200; q++) while(r % q == 0) { m += snprintf(t + m, sizeof t - m, "%s%d", c++ ? TM : "", q); r /= q; }
        sy("Prime factors: %s", t);
        sy("%J %swhole numbers above 1 that multiply to %J:", (double)nl, kind == 2 ? "different " : "", tot);
    }
    else sy("The %swhole numbers that make every probability more than 0, and the total 1:", kind == 2 ? "different " : "");
    for(int i = 0; i < ns && i < 6; i++) {
        int m = 0;
        for(int j = 0; j < nl; j++) m += snprintf(t + m, sizeof t - m, "%s%s=%d", j ? ", " : "", nm[j], sol[i][j]);
        sy_put(t);
        if(i) { char o[250]; snprintf(o, sizeof o, "or %s", t); answer_text(o); } else answer_p(t);
    }
    if(same) sy("(or the same numbers in another order: the smallest is first here)");
    if(ns > 6) { sy("and more"); answer_text("... and more"); }
    if(ns > 1) { sy("More than one way: the question's other facts choose"); answer_text("The question's other facts choose"); return true; }
    sy("No other way");
    next_part();
    for(int i = 0; i < n; i++) for(int j = 0; j < nl; j++) { p[i] = sm(cas_subst(p[i], ls[j], c_int(sol[0][j]))); x[i] = sm(cas_subst(x[i], ls[j], c_int(sol[0][j]))); }
    /* logs: decimals from here, the exact form fills the screen */
    if(log) for(int i = 0; i < n; i++) p[i] = c_flt(fval(p[i]));
    *done = true;
    return true;
}
/* P(X1+X2=k), X taken twice, independently (Edexcel) */
static bool fs_twice(cx const *x, cx const *p, int n, A)
{
    double X[DRV], P[DRV], r = 0, k;
    char t[400];
    int m = 0, c = 0;
    if(!value_of(a[10], &k, 10, "Total: a number")) return false;
    for(int i = 0; i < n; i++) { X[i] = fval(x[i]); P[i] = fval(p[i]); if(!isfinite(P[i]) || !isfinite(X[i])) return fail("Can't Solve", "Total of two: a letter is still\nnot known", 10); }
    head("Total of two values of X");
    sy("Every pair with the total %J, in both orders:", k);
    for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(fabs(X[i] + X[j] - k) < 1e-9 * (1 + fabs(k))) {
        r += P[i] * P[j]; c++;
        if(m < 340) m += snprintf(t + m, sizeof t - m, "%s%s" TM "%s", m ? "+" : "", gn(P[i], 4), gn(P[j], 4));
    }
    if(!c) sy("No pair has that total"); else sy("%s%s = %E", t, m < 340 ? "" : "+...", r);
    an("P(total %J)=%E", k, r);
    next_part();
    return true;
}

/* a new variable's answers */
static void fs_ey(cx E, cx V)
{
    double s = sqrt(fval(V));
    val_p("E(Y)=", E);
    val_p("Var(Y)=", V);
    if(isfinite(s)) { sy("SD of Y = " ROOT "Var(Y) = %E", s); an("SD of Y=%E", s); }
    next_part();
}
/* every probability that is a number is from 0 to 1 */
static bool fs_pok(cx const *p, int n, int f)
{
    for(int i = 0; i < n; i++) { double u = fval(p[i]); if(u < -1e-9 || u > 1 + 1e-9) return fail("Range ERROR", "A probability below 0 or\nabove 1: check P and E(X)", f); }
    return true;
}
/* 0 x values, 1 P, 2 E(X) given, 3 New variable, 4 How many added, 5 the letter's value, 6 from, 7 to */
static bool t_fdrv(A, uint8_t const *ch)
{
    cx x[DRV], p[DRV], X = c_sym(S_X), EX = 0, bad;
    bool ok = true;
    int n = fs_cxs(a[0], 0, x, DRV);
    if(!n) return false;
    int np = fs_cxs(a[1], 1, p, DRV);
    if(!np) return false;
    if(np == 1 && n > 1) {                  /* a formula in x (or r: the letter the question uses) */
        cx f = p[0];
        int s = !c_free_of(f, S_X) ? S_X : !c_free_of(f, 17) ? 17 : S_X;
        head("The probabilities");
        for(int i = 0; i < n; i++) { p[i] = sm(cas_subst(f, s, x[i])); if(!p[i]) return fail("Math ERROR", NULL, 1); fw("P(X=" R0 ") = " R1, x[i], p[i]); }
        fa(plab("P: "), R0 ", " R1 "...", p[0], p[1]);
        next_part();
    }
    else if(np != n) return fail("Dimension ERROR", "One probability for each x", 1);
    if(a[2][0]) { EX = parse(a[2], 2, &ok); if(!ok) return false; }
    cx T = c_int(0), M = c_int(0);
    for(int i = 0; i < n; i++) { T = c_add(T, p[i]); M = c_add(M, c_mul(x[i], p[i])); }
    T = sm_ex(T); M = sm_ex(M);
    if(!T || !M) return fail("Math ERROR", NULL, 1);
    int l1 = -1, l2 = -1;
    for(int i = 0; i < n; i++) for(int s = 0; s < 26; s++) if(s != 23 && (!c_free_of(p[i], s) || !c_free_of(x[i], s)) && s != l1 && s != l2) { if(l1 < 0) l1 = s; else if(l2 < 0) l2 = s; }
    int ls[FL_MAX], nl = 0;
    if(board()->edx) for(int s = 0; s < 26; s++) for(int i = 0; i < n; i++) if(s != 23 && (!c_free_of(p[i], s) || !c_free_of(x[i], s))) {
        if(nl == FL_MAX) return fail("Can't Solve", "At most 4 letters", 1);
        ls[nl++] = s;
        break;
    }
    if(nl && (ch[9] || nl > 2 || (nl == 2 && !EX))) {
        bool done;
        if(nl > 2 && EX && !ch[9]) return fail("Can't Solve", "3 letters: two equations are not\nenough for their values", 1);
        if(!c_is(sm_ex(c_sub(T, c_int(1))), 0)) {
            if(!fs_letters(p, x, n, T, ls, nl, ch[9], EX, &done)) return false;
            if(!done) return !cas_error || fail("Math ERROR", NULL, 1);
            l1 = l2 = -1;
        }
    }
    if(l1 >= 0) {
        cx e1 = sm_ex(c_sub(T, c_int(1))), e2 = EX ? sm_ex(c_sub(M, EX)) : 0, v1 = 0, v2 = 0;
        bool one = !c_is(e1, 0);
        if(one || e2) {
            head("Find the letters");
            if(one && n > 1 && board()->edx) fw(R0 " = 1", c_raw(C_ADD, p, n));       /* k/10+k/20+...: the method mark (9MA0/31 Oct20 Q4a) */
            if(one) fw("Probabilities add up to 1: " R0 " = 1", T);
            if(e2) fw("E(X) = " SGMA "xP(X=x): " R0 " = " R1, M, EX);
            if(l2 >= 0 && !one) {                /* E(X) = a+0.4: one letter from it, the other stays in */
                cx v = 0;
                int s = -1;
                for(int k = 0; k < 4 && s < 0; k++) {      /* first a letter that comes out as a number */
                    int t = k & 1 ? l1 : l2;
                    cx c = sm(cas_diff(e2, t));
                    if(!c || c_is(c, 0) || !c_free_of(c, l1) || !c_free_of(c, l2)) continue;
                    v = sm_ex(c_neg(c_div(cas_subst(e2, t, c_int(0)), c)));
                    if(v && (k >= 2 || (c_free_of(v, l1) && c_free_of(v, l2)))) s = t;
                }
                if(s < 0) return fail("Math ERROR", NULL, 2);
                fw("so " R0 " = " R1, c_sym(s), v);
                fa(plab(""), R0 "=" R1, c_sym(s), v);
                next_part();
                for(int i = 0; i < n; i++) { p[i] = sm_ex(cas_subst(p[i], s, v)); x[i] = sm(cas_subst(x[i], s, v)); }
                if(s == l1) l1 = l2;
                l2 = -1;
                goto found;
            }
            if(l2 >= 0) {
                if(!e2) return fail("Math ERROR", "Two letters need E(X) too", 2);
                if(!lin_solve(e1, e2, l1, l2, &v1, &v2) && !fs_two(e1, e2, l1, l2, p, n, &v1, &v2)) return fail("Math ERROR", "No values make probabilities", 1);
            }
            else {
                cx q = one ? e1 : e2, so = cas_solve(c_rel(R_EQ, q, c_int(0)), l1);
                cas_work_reset();
                int m = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
                cas_error = 0;
                for(int i = 0; i < m && !v1; i++) {     /* the one with every probability from 0 to 1 */
                    cx v = c_type(so) == C_LIST ? c_arg(so, i) : so;
                    bool good = true;
                    for(int j = 0; j < n; j++) { double u = fval(sm(cas_subst(p[j], l1, v))); if(!(u >= -1e-9 && u <= 1 + 1e-9)) good = false; }
                    if(good) v1 = v;
                }
                if(m > 1 && v1) sy("(the other answer gives a probability below 0 or over 1)");
                if(!v1) return fail("Math ERROR", "No value makes probabilities", 1);
            }
            fw(R0 " = " R1, c_sym(l1), v1);
            if(v2) fw(R0 " = " R1, c_sym(l2), v2);
            fa(plab(""), R0 "=" R1, c_sym(l1), v1);
            if(v2) fa(plab(""), R0 "=" R1, c_sym(l2), v2);
            next_part();
            for(int i = 0; i < n; i++) {
                p[i] = sm(cas_subst(p[i], l1, v1)); x[i] = sm(cas_subst(x[i], l1, v1));
                if(v2) { p[i] = sm(cas_subst(p[i], l2, v2)); x[i] = sm(cas_subst(x[i], l2, v2)); }
            }
            l1 = l2 = -1;
        found:;
        }
    }
    else if(fabs(fval(T) - 1) > 1e-6) return fail("Range ERROR", "The probabilities must add\nup to 1", 1);
    cx Q = c_int(0);
    M = c_int(0);
    if(!fs_pok(p, n, 1)) return false;
    head("E(X)");
    for(int i = 0; i < n; i++) { M = c_add(M, c_mul(x[i], p[i])); Q = c_add(Q, c_mul(c_mul(x[i], x[i]), p[i])); }
    M = sm_ex(M); Q = sm_ex(Q);
    cx V = M && Q ? sm_ex(c_sub(Q, c_mul(M, M))) : 0;
    if(!V || cas_error) return fail("Math ERROR", NULL, 1);
    if(EX && !agree(a, 2, "E(X)", fval(EX), fval(M))) return false;
    if(n <= 6) {
        if(n == 2) fw("E(X) = " SGMA "xP(X=x) = " R0 TM R1 "+" R2 TM R3, x[0], p[0], x[1], p[1]);
        else if(n == 3) fw("E(X) = " R0 TM R1 "+" R2 TM R3 "+" R4 TM R5, x[0], p[0], x[1], p[1], x[2], p[2]);
        else fw("E(X) = " SGMA "xP(X=x) = " R0 TM R1 "+" R2 TM R3 "+...", x[0], p[0], x[1], p[1]);
    }
    else fw("E(X) = " SGMA "xP(X=x)", M);
    fw("E(X) = " R0, M);
    val_p("E(X)=", M);
    part_head("Var(X)");
    if(n == 2) fw("E(X" SQ ") = " R0 SQ TM R1 "+" R2 SQ TM R3 " = " R4, x[0], p[0], x[1], p[1], Q);
    else fw("E(X" SQ ") = " SGMA "x" SQ "P(X=x) = " R0, Q);
    fw("Var(X) = E(X" SQ ")-E(X)" SQ " = " R0 "-(" R1 ")" SQ " = " R2, Q, M, V);
    val_p("Var(X)=", V);
    if(isfinite(fval(V))) sy("SD = " ROOT "Var(X) = %E", sqrt(fval(V)));
    next_part();
    if(l1 >= 0 && a[5][0]) {
        cx w = parse(a[5], 5, &ok);
        if(!ok) return false;
        cx M2 = sm(cas_subst(M, l1, w)), V2 = sm(cas_subst(V, l1, w));
        head("With the letter's value");
        fw(R0 " = " R1, c_sym(l1), w);
        fw("E(X) = " R0, M2);
        fw("Var(X) = " R0 " = " R1, V, V2);
        val_p("E(X)=", M2);
        val_p("Var(X)=", V2);
        next_part();
        M = M2; V = V2;
        for(int i = 0; i < n; i++) p[i] = sm(cas_subst(p[i], l1, w));
        if(!fs_pok(p, n, 5)) return false;
        l1 = -1;
    }
    if(a[3][0]) {
        cx g = parse(a[3], 3, &ok);
        if(!ok) return false;
        g = cas_subst(g, 23, X);
        cx m = sm(cas_diff(g, S_X)), c0 = m && c_free_of(m, S_X) ? sm(cas_subst(g, S_X, c_int(0))) : 0, EY, VY;    /* (1/x has no value at 0) */
        head("The new variable");
        fw("Y = " R0, g);
        if(m && c_free_of(m, S_X)) {
            EY = sm_ex(c_add(c_mul(m, M), c0)); VY = sm_ex(c_mul(c_mul(m, m), V));
            fw("E(aX+b) = aE(X)+b = " R0 TM "(" R1 ")+(" R2 ") = " R3, m, M, c0, EY);
            fw("Var(aX+b) = a" SQ "Var(X) = (" R0 ")" SQ TM R1 " = " R2, m, V, VY);
        }
        else {
            cx e = c_int(0), e2 = c_int(0);
            for(int i = 0; i < n; i++) { cx u = cas_subst(g, S_X, x[i]); e = c_add(e, c_mul(u, p[i])); e2 = c_add(e2, c_mul(c_mul(u, u), p[i])); }
            EY = sm_ex(e); e2 = sm_ex(e2);
            VY = EY && e2 ? sm_ex(c_sub(e2, c_mul(EY, EY))) : 0;
            fw("E(Y) = " SGMA "yP(X=x) = " R0, EY);
            fw("Var(Y) = " R0 "-(" R1 ")" SQ " = " R2, e2, EY, VY);
        }
        if(!EY || !VY || cas_error) return fail("Math ERROR", NULL, 3);
        fs_ey(EY, VY);
    }
    if(a[4][0]) {
        double k;
        if(!fs_n(a, 4, &k)) return false;
        cx K = c_int((int64_t)k), EY = sm_ex(c_mul(K, M)), VY = sm_ex(c_mul(K, V));
        head("Added together");
        sy("Y = X" S1 "+X" S2 "+...+X%J, %J independent values of X", k, k);
        sy("E(Y) = E(X" S1 ")+E(X" S2 ")+...+E(X%J)", k);
        fw("= " R0 "E(X) = " R0 TM R1 " = " R2, K, M, EY);
        sy("Var(Y) = Var(X" S1 ")+Var(X" S2 ")+...+Var(X%J)", k);
        fw("= " R0 "Var(X) = " R0 TM R1 " = " R2, K, V, VY);
        sy("(variances add because they are independent)");
        fs_ey(EY, VY);
    }
    if(a[6][0] || a[7][0]) {
        double lo = -INFINITY, hi = INFINITY;
        if((a[6][0] && !value_of(a[6], &lo, 6, "A number")) || (a[7][0] && !value_of(a[7], &hi, 7, "A number"))) return false;
        bad = c_int(0);
        for(int i = 0; i < n; i++) { double u = fval(x[i]); if(u >= lo - 1e-9 && u <= hi + 1e-9) bad = c_add(bad, p[i]); }
        bad = sm_ex(bad);
        head("The probability");
        sy("Add P(X=x) for the values of x asked");
        fw("P = " R0, bad);
        val_p("P=", bad);
        next_part();
    }
    if(a[8][0]) {                           /* P(X from..to | X > c): c is often E(X) */
        double lo = -INFINITY, hi = INFINITY, c;
        if((a[6][0] && !value_of(a[6], &lo, 6, "A number")) || (a[7][0] && !value_of(a[7], &hi, 7, "A number")) || !value_of(a[8], &c, 8, "A number")) return false;
        cx B = c_int(0), AB = c_int(0);
        char vb[80] = "", va[80] = "";
        for(int i = 0; i < n; i++) {
            double u = fval(x[i]);
            if(!(u > c + 1e-9)) continue;
            int k = (int)strlen(vb), j = (int)strlen(va);
            B = c_add(B, p[i]);
            snprintf(vb + k, sizeof vb - k, "%s%s", k ? ", " : "", gg(u));
            if(u < lo - 1e-9 || u > hi + 1e-9) continue;
            AB = c_add(AB, p[i]);
            snprintf(va + j, sizeof va - j, "%s%s", j ? ", " : "", gg(u));
        }
        B = sm(cas_expand(B)); AB = sm(cas_expand(AB));
        head("Given that X > a value");
        fl("P(A|B) = P(A and B)\xb9P(B)");
        if(c_is(B, 0)) return fail("Math ERROR", "X is never more than that", 8);
        sy("X > %s: x = %s", gg(c), vb);
        fw("P(X > " R0 ") = " R1, c_flt(c), B);
        if(a[6][0] || a[7][0]) {
            sy("and the values asked: x = %s", va[0] ? va : "none");
            fw("P(both) = " R0, AB);
            cx r = sm(c_div(AB, B));
            fw("P = " FRA(R0, R1) " = " R2, AB, B, r);
            S->value(plab("P(given)="), r);
            if(isfinite(fval(r))) sy("= %s", g5(fval(r)));
        }
        else S->value(plab("P="), B);
        next_part();
    }
    if(board()->edx && a[10][0] && !fs_twice(x, p, n, a)) return false;
    if(l1 >= 0 && l2 < 0) {                     /* Var(X) with a letter: its greatest value, by completing the square */
        cx d1 = sm(cas_diff(V, l1)), d2 = d1 ? sm(cas_diff(d1, l1)) : 0;
        if(d2 && c_free_of(d2, l1) && !c_is(d2, 0)) {
            cx at = sm(c_neg(c_div(cas_subst(d1, l1, c_int(0)), d2))), top = at ? sm(cas_subst(V, l1, at)) : 0;
            bool good = top != 0;
            for(int i = 0; i < n && good; i++) { double u = fval(sm(cas_subst(p[i], l1, at))); good = u >= -1e-9 && u <= 1 + 1e-9; }
            if(good) {
                bool up = fval(d2) < 0;
                head(up ? "Greatest Var(X)" : "Least Var(X)");
                sy("Complete the square:");
                cx h2 = sm_div(d2, c_int(2)), w = sm(c_sub(c_sym(l1), at));
                if(c_is(h2, -1)) fw("Var(X) = " R0 "-(" R1 ")" SQ, top, w);
                else fw("Var(X) = " R0 "+(" R1 ")(" R2 ")" SQ, top, h2, w);
                sy(up ? "The square is 0 or more and is taken away, so Var(X) is greatest when it is 0" : "The square is 0 or more, so Var(X) is least when it is 0");
                fw(R0 " = " R1 ", Var(X) = " R2, c_sym(l1), at, top);
                sy("= %E", fval(top));
                fa(plab(up ? "Greatest Var=" : "Least Var="), R0, top);
                fa("", "at " R0 "=" R1, c_sym(l1), at);
                next_part();
            }
        }
        cas_error = 0;
    }
    else if(l1 >= 0 && !a[2][0]) {               /* two letters: Var(X)=0 when X is certain to be one value */
        bool any = false;
        for(int k = 0; k < 4; k++) {
            cx u1 = c_int(k & 1), u2 = c_int(k >> 1);
            int ones = 0, at = 0;
            bool good = true;
            for(int i = 0; i < n && good; i++) { double u = fval(sm(cas_subst(cas_subst(p[i], l1, u1), l2, u2))); if(fabs(u - 1) < 1e-9) { ones++; at = i; } else good = fabs(u) < 1e-9; }
            if(!good || ones != 1) continue;
            if(!any) { head("Least Var(X)"); sy("Var(X) is never below 0. It is 0 when X is certain to be one value: one probability is 1, the others 0"); an("Least Var(X)=0"); }
            any = true;
            fw("X=" R0 ": " R1 "=" R2 ", " R3 "=" R4, x[at], c_sym(l1), u1, c_sym(l2), u2);
            fa("", R0 "=" R1 ", " R2 "=" R3, c_sym(l1), u1, c_sym(l2), u2);
        }
        if(any) next_part();
        cas_error = 0;
    }
    if(l1 < 0 && n >= 3 && n <= 12 && !a[4][0]) {
        cx s2 = c_int(0);
        for(int i = 0; i < n; i++) s2 = c_add(s2, c_mul(p[i], p[i]));
        s2 = sm(s2);
        head("Two values of X");
        fw("P(both the same) = " SGMA "P(X=x)" SQ " = " R0, s2);
        fw("P(first is greater) = (1-" R0 ")" DIV "2 = " R1, s2, sm_div(c_sub(c_int(1), s2), c_int(2)));
        if(s2) val_p("P(same)=", s2);
    }
    return true;
}

bool xs_fdrv(A, uint8_t const *ch)
{
    int ang = ev_angle;
    ev_angle = ANGLE_RAD;
    bool ok = cas_ready() && t_fdrv(a, ch);
    ev_angle = ang;
    if(ok) cas_error = 0;
    return ok;
}
