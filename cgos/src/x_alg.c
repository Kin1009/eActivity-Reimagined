/* CG100+ (EDXALG): x_alg.h. Exact throughout; a letter is carried through or the form says what to type. A set of
   values of k found by algebra is checked by counting the roots at values either side before it is shown. */
#include "x_solve_in.h"
#include "x_alg.h"
#undef A
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shortcall.h"

#define ZERO c_int(0)
#define ONE c_int(1)
#define Y_ 24
#define SQ "\xe5\xc2"
#define INV "\xe5\xca"
#define UNION "\xe6\xc3"
#define LE "\x10"
#define GE "\x12"
#define NE "\x11"
#define ROOT "\x86"
#define TIMES "\xa9"
#define R0 "\x06" "0"
#define R1 "\x06" "1"
#define R2 "\x06" "2"
#define R3 "\x06" "3"
#define R4 "\x06" "4"
#define R5 "\x06" "5"
#define FR "\x01"
#define DN "\x02"
#define OUT "\x03"
#define PW "\x04"
#define W(lab, txt, ...) cas_work_text(lab, txt, (cx[]){ __VA_ARGS__ }, (int)(sizeof((cx[]){ __VA_ARGS__ }) / sizeof(cx)))
#define T(txt) cas_work(txt, 0)

static char const *why;
static int bad;
static bool no(char const *w, int f) { why = w; bad = f; return false; }

//--- The parts, as x_solve.c's -----------------------------------------------------------------------
static bool xa_first, xa_more;
/* the lines so far are done; a part starts: its blue heading */
static void xa_head(char const *t)
{
    if(xa_first) cas_work_reset();
    else { take(); next_part(); }
    xa_first = xa_more = false;
    head(t);
}
static cx xa_round(cx v)                /* its decimals to the Accuracy: asked */
{
    int t = c_type(v), n = c_n(v);
    if(t == C_FLT) {
        char b[40], *p = b;
        double d = c_float(v);
        fmt_acc(d, b, sizeof b);
        for(char *q = b; *q; q++) if((unsigned char)*q == 0x87) *q = '-';
        d = strtod(b, &p);
        return *b && !*p ? c_flt(d) : v;
    }
    if(!n || n > 8 || (t != C_REL && t != C_LIST && t != C_ADD && t != C_MUL)) return v;
    cx a[8];
    for(int i = 0; i < n; i++) a[i] = xa_round(c_arg(v, i));
    return t == C_REL ? c_rel(c_kind(v), a[0], a[1]) : t == C_LIST ? c_list(a, n) : t == C_ADD ? c_sum(a, n) : c_prod(a, n);
}
static void xa_ans(char const *l, cx v)
{
    bool more = xa_more;                /* (the part's letter once) */
    xa_more = true;
    bool low = cas_show_lower;
    cas_show_lower = true;
    S->value(more ? l ? l : "" : lab(l), c_has_float(v) ? xa_round(v) : v);
    cas_show_lower = low;
}
//--- Reading the fields ----------------------------------------------------------------------------

static cx rd(char const *s, int f)
{
    if(!s[0]) return 0;
    cx e = cas_parse(s);
    if(!e || cas_error) { no("Check each field", f); return 0; }
    return e;
}
/* a number field: exact as typed; a letter as everywhere (letters.h): its stored value, or refused on the field */
static bool refused;                    /* parse_num() has said why itself */
static cx nd(char const *s, int f)
{
    bool ok = true;
    if(!s[0]) return 0;
    cx e = parse_num(s, f, &ok);
    if(ok) return e;
    refused = true;
    no(NULL, f);
    return 0;
}
static cx eq_of(cx l, cx r) { return c_rel(R_EQ, l, r); }
static bool is_eq(cx e) { return c_type(e) == C_REL && c_kind(e) == R_EQ; }
static cx sides(cx e) { return is_eq(e) ? c_sub(c_arg(e, 0), c_arg(e, 1)) : e; }
static double val(cx e) { return cas_eval(e, NULL); }
static double at1(cx e, int s, double x)
{
    double v[S_COUNT];
    for(int i = 0; i < S_COUNT; i++) v[i] = NAN;
    v[s] = x;
    return cas_eval(e, v);
}
static bool number(cx e) { return e && !cas_has_letter(e) && isfinite(val(e)); }
/* the text's parts at its top-level commas (its own brackets off first); how many (max) */
static int split(char const *s, char part[][100], int max)
{
    char t[200];
    snprintf(t, sizeof t, "%s", s);
    int n = (int)strlen(t), d = 0, commas = 0;
    if(n > 2 && t[0] == '(' && t[n - 1] == ')') {
        bool whole = true;
        for(int i = 0; i < n; i++) { d += t[i] == '(' ? 1 : t[i] == ')' ? -1 : 0; if(!d && i < n - 1) whole = false; if(t[i] == ',' && d == 1) commas++; }
        if(whole && commas) { memmove(t, t + 1, n - 2); t[n - 2] = 0; }
    }
    int k = 0, from = 0;
    d = 0;
    for(int i = 0; ; i++) {
        if(t[i] == '(' || t[i] == '{') d++;
        else if(t[i] == ')' || t[i] == '}') d--;
        else if(!t[i] || (t[i] == ',' && !d)) {
            if(k < max) { int l = i - from > 99 ? 99 : i - from; memcpy(part[k], t + from, l); part[k][l] = 0; }
            k++;
            from = i + 1;
            if(!t[i]) break;
        }
    }
    return k;
}
static bool point_any(char const *s, int f, cx *x, cx *y)      /* letters too: (3k/2,k) */
{
    char p[3][100];
    if(split(s, p, 3) != 2) return no("Type the point as (x,y)", f);
    *x = rd(p[0], f);
    *y = *x ? rd(p[1], f) : 0;
    return *x && *y;
}
static int only_letter(cx e, int const *not, int n)     /* the one letter of e besides not[]; -1 none, -2 more */
{
    int k = -1;
    for(int q = 0; q < S_PI; q++) {
        bool skip = c_free_of(e, q);
        for(int i = 0; i < n; i++) if(not[i] == q) skip = true;
        if(skip) continue;
        if(k >= 0) return -2;
        k = q;
    }
    return k;
}
/* the real roots of e = 0 in s (no lines), at most max; -1: can't */
static int roots_of(cx e, int s, cx *r, int max)
{
    int e0 = cas_error, w = cas_work_n(), n = 0;
    cx l = cas_solve(e, s);
    cas_work_trim(w);
    if(cas_error || !l || c_type(l) != C_LIST) { cas_error = e0; return -1; }
    for(int i = 0; i < c_n(l) && n < max; i++) if(c_free_of(c_arg(l, i), S_I)) r[n++] = c_arg(l, i);
    return n;
}
/* EDXFIX9: q = 0 in the letter has no root: every value when q is 0 itself (u3=2 from u(n+1)=K-u(n), u1=2) */
static bool no_root(cx q, int n, int f)
{
    if(!c_is(q, 0)) return no(n < 0 ? "Can't solve it exactly" : "No real value of the letter", f);
    T("True whatever the letter is");
    answer_text("Every value works");
    return true;
}
/* "x = 2 or x = 5" under label */
static void or_roots(char const *lab, int s, cx const *r, int n)
{
    char t[90] = "";
    cx ref[8] = { c_sym(s) };
    for(int i = 0; i < n && i < 7; i++) { snprintf(t + strlen(t), sizeof t - strlen(t), "%s" R0 " = \x06%c", i ? " or " : "", '1' + i); ref[i + 1] = r[i]; }
    cas_work_text(lab, t, ref, n + 1 > 8 ? 8 : n + 1);
}
/* e over its numbers' common factor, its lead positive: as the question prints it (3k2-62k+40) */
static cx neat(cx e, int s)
{
    cx c[13];
    e = cas_top(e);
    int d = cas_poly(e, s, c, 12);
    if(d < 1) return e;
    int64_t g = 0, p, q;
    for(int i = 0; i <= d; i++) {
        if(!c_rational(c[i], &p, &q) || q != 1) return cas_expand(e);
        p = p < 0 ? -p : p;
        while(p) { int64_t t = g % p; g = p; p = t; }
    }
    if(!g) return e;
    return cas_expand(c_div(e, c_int(c_float(c[d]) < 0 ? -g : g)));
}

/* EDXFIX2: e = 0 with one bottom b in s (2x+(4x-4)/(2x^2-4x+5), k-24/(k-12)): "2x(2x^2-4x+5)+(4x-4) = 0", the step a
   "show that" is marked on. Nothing when there is no bottom, or more than one */
static void xa_clear(cx e, int s)
{
    if(!e || c_type(e) != C_ADD) return;
    int e0 = cas_error, m = 0;
    cx b = 0, P = ZERO, top[12];
    int pw[12], nt = 0;
    for(int i = 0; i < c_n(e); i++) {
        cx t = c_arg(e, i), num = ONE, d = 0;
        int64_t k = 0, q;
        for(int j = 0, n = c_type(t) == C_MUL ? c_n(t) : 1; j < n; j++) {
            cx w = c_type(t) == C_MUL ? c_arg(t, j) : t;
            if(c_type(w) == C_POW && c_integer(c_arg(w, 1), &q) && q < 0 && !c_free_of(w, s)) { if(d) return; d = c_arg(w, 0); k = -q; }
            else num = c_mul(num, w);
        }
        if(!d) { P = c_add(P, t); continue; }
        if((b && c_cmp(b, d)) || k > 3 || nt == 12) return;
        b = d; top[nt] = num; pw[nt++] = (int)k;
        if(k > m) m = (int)k;
    }
    if(!b || c_is(P, 0)) return;
    cx rest = ZERO, B = m > 1 ? c_raw(C_POW, (cx[]){ b, c_int(m) }, 2) : b;
    for(int i = 0; i < nt; i++) rest = c_add(rest, c_mul(top[i], c_powi(b, m - pw[i])));
    if(cas_error) { cas_error = e0; return; }
    cx lead = c_type(rest) == C_MUL ? c_arg(rest, 0) : rest;
    bool neg = c_type(lead) == C_NUM && c_float(lead) < 0;
    cas_work_text("Multiply by the bottom:", neg ? "\x06" "0 - \x06" "1 = 0" : "\x06" "0 + \x06" "1 = 0", (cx[]){ c_raw(C_MUL, (cx[]){ P, B }, 2), neg ? c_neg(rest) : rest }, 2);
}

/* EDXFIX2: "U1+2U2+U3=0" with its terms as letters nothing else uses (slot[1..5]); hi: the last one. 0: refused */
static cx terms_eq(char const (*a)[200], int f, int *slot, int *hi)
{
    char t[260];
    int n = 0;
    *hi = 0;
    for(int i = 1, c = 'P'; i <= 5; i++, c++) {
        while(c <= 'Z' && (c == 'U' || c == 'X' || strchr(a[0], c) || strchr(a[1], c) || strchr(a[f], c))) c++;
        if(c > 'Z') { no("Too many letters", f); return 0; }
        slot[i] = c - 'A';
    }
    for(char const *s = a[f]; *s && n < 250; s++) {
        if(*s != 'U') { t[n++] = *s; continue; }
        if(s[1] == '*') s++;
        if(s[1] < '1' || s[1] > '5' || (s[2] >= '0' && s[2] <= '9')) { no("Equation: U1, U2 up to U5\nare the terms", f); return 0; }
        s++;
        t[n++] = '('; t[n++] = (char)('A' + slot[*s - '0']); t[n++] = ')';
        if(*s - '0' > *hi) *hi = *s - '0';
    }
    t[n] = 0;
    cx e = rd(t, f);
    if(e && (!is_eq(e) || *hi < 2)) { no("Equation: e.g. U1+2U2+U3=0", f); return 0; }
    return e;
}

static bool holds(cx r, int K, double k);
/* the set of values r (relations in K) as an answer and as its last line, in set notation */
static void set_answer(cx r, int K, char const *lab, cx const *ne, int nn)       /* ne: the nn values it leaves out */
{
    char t[120] = "";
    cx ref[8] = { c_sym(K) };
    int n = c_type(r) == C_LIST ? c_n(r) : 1;
    if(!n) { answer_text("No value does this"); T("No value does this"); return; }
    for(int i = 0; i < n && i < 4; i++) {
        ref[i + 1] = c_type(r) == C_LIST ? c_arg(r, i) : r;
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s{" R0 " : \x06%c", i ? " " UNION " " : "", '1' + i);
        for(int j = 0; j < nn; j++) if(holds(ref[i + 1], K, val(ne[j]))) {       /* EDXFIX9: k is not 0 there too */
            ref[5 + j] = c_rel(R_NE, c_sym(K), ne[j]);
            snprintf(t + strlen(t), sizeof t - strlen(t), ", \x06%c", '5' + j);
        }
        strcat(t, "}");
    }
    cas_work_text("In set notation:", t, ref, 8);
    for(int i = 0; i < n && i < 4; i++) xa_ans(i ? "or " : lab, ref[i + 1]);
}

//--- The image of a point ----------------------------------------------------------------------------

/* P on y=f(x) under y=3f(x-2)+2 (9MA0/01 Jun22 Q1, 9MA0/02 Jun24 Q3) */
static bool t_image(char const (*a)[200])
{
    cx p, q, im = 0;
    if(!point_any(a[0], 0, &p, &q)) return false;
    if(!c_free_of(p, S_X) || !c_free_of(q, S_X)) return no("Type the point as (x,y)", 0);
    char g[260];
    int k = 0;
    for(char const *s = a[1]; *s && k < 240; s++) {
        if((*s == 'F' || *s == 'G' || *s == 'H') && s[1] == '(') { memcpy(g + k, "acosh", 5); k += 5; }
        else g[k++] = *s;
    }
    g[k] = 0;
    cx e = rd(g, 1);
    if(!e) return false;
    if(cas_has_letter(p) && strstr(g, "acosh(abs(")) return no("f(|x|): the point's x as a number", 0);
    xa_head("Where the point goes");
    if(!cas_transf_name(e, S_X, p, q, &im) || !im)
        return no(val(p) < 0 && strstr(g, "acosh(abs(") ? "f(|x|) has no image of this point" : "Type it like 3F(x-2)+1:\nF: ALPHA, then the bracket", 1);
    xa_ans("Image: ", im);
    return true;
}

//--- Functions f and g ---------------------------------------------------------------------------------

/* a domain as typed ("x>2", "0<x<=4", "x\x11" "0"): the ends and which are left out; an x\x11 a is no end */
static bool domain(char const *s, int f, int v, cx *lo, cx *hi, int *open)
{
    *lo = *hi = 0;
    *open = 0;
    if(!s[0]) return true;
    cas_chain = true;
    cx r = rd(s, f);
    cas_chain = false;
    if(!r) return false;
    if(c_type(r) != C_REL || c_kind(r) == R_EQ) return no("The domain: like x>2 or 0<x<4", f);
    if(c_kind(r) == R_NE) return true;
    cx l = c_arg(r, 0), h = c_arg(r, 1);
    int k = c_kind(r);
    if(c_type(l) == C_REL) {
        if(!(k == R_LT || k == R_LE) || !(c_kind(l) == R_LT || c_kind(l) == R_LE) || c_cmp(c_arg(l, 1), c_sym(v))) return no("The domain: like x>2 or 0<x<4", f);
        *lo = c_arg(l, 0); *hi = h;
        *open = (c_kind(l) == R_LT) | (k == R_LT ? 2 : 0);
    }
    else {
        bool less = k == R_LT || k == R_LE, strict = k == R_LT || k == R_GT;
        if(!c_cmp(h, c_sym(v))) { cx t = l; l = h; h = t; less = !less; }
        if(c_cmp(l, c_sym(v))) return no("The domain: like x>2 or 0<x<4", f);
        if(less) { *hi = h; *open = strict ? 2 : 0; } else { *lo = h; *open = strict; }
    }
    if((*lo && !number(*lo)) || (*hi && !number(*hi))) return no("The domain's ends: numbers", f);
    return true;
}
/* the range of e on a domain, in name's own words: "f(x)" ...; the relation, in S_F0 */
static cx range_on(cx e, int v, cx lo, cx hi, int open)
{
    cas_range_open = open;
    int w = cas_work_n();
    cx r = cas_fnrange(e, v, lo, hi);
    cas_range_open = 0;
    if(!r) { cas_work_trim(w); no(cas_range_why ? cas_range_why : "No range found", 1); return 0; }
    return r;
}
static void range_answer(cx r, char const *name)
{
    cas_slot_name[0] = name;
    if(c_type(r) == C_LIST) for(int i = 0; i < c_n(r); i++) xa_ans(i ? "or " : "Range: ", c_arg(r, i));
    else xa_ans("Range: ", r);
}
/* a range as the next function's domain */
static bool ends_of(cx r, cx *lo, cx *hi, int *open)
{
    if(c_type(r) != C_REL) return false;
    cx l = c_arg(r, 0), h = c_arg(r, 1);
    int k = c_kind(r);
    *lo = *hi = 0;
    *open = 0;
    if(c_type(l) == C_REL) {
        if(c_free_of(c_arg(l, 0), S_INF)) { *lo = c_arg(l, 0); *open |= c_kind(l) == R_LT; }
        if(c_free_of(h, S_INF)) { *hi = h; if(k == R_LT) *open |= 2; }
        return true;
    }
    if(k == R_GT || k == R_GE) { *lo = h; *open = k == R_GT; return true; }
    if(k == R_LT || k == R_LE) { *hi = h; *open = k == R_LT ? 2 : 0; return true; }
    return false;
}
/* 9MA0/02 Jun22 Q10, 9MA0/01 Jun23 Q7, Jun24 Q8. find: the question's own symbols */
enum { FN_VAL, FN_FGVAL, FN_FG, FN_RANGE, FN_INV, FN_INVVAL, FN_INVRANGE, FN_FGRANGE, FN_FGINV, FN_GFVAL, FN_GF };
static bool t_func(char const (*a)[200], uint8_t const *ch)
{
    static uint8_t const asked[] = { FN_VAL, FN_FGVAL, FN_GFVAL, FN_FG, FN_GF, FN_RANGE, FN_INV, FN_INVVAL, FN_INVRANGE, FN_FGRANGE, FN_FGINV };
    int find = asked[ch[0] < sizeof asked ? ch[0] : 0], open[2];
    bool gf = find == FN_GFVAL || find == FN_GF;            /* f first, then g: the two change places */
    if(gf) find = find == FN_GFVAL ? FN_FGVAL : FN_FG;
    cx f = rd(a[1], 1), g = 0, lo[2], hi[2], x = 0;
    if(!f) return false;
    int v = cas_main_symbol(f) >= 0 ? cas_main_symbol(f) : S_X;
    if(only_letter(f, &v, 1) != -1) return no("f(x): x and numbers only", 1);
    if(!domain(a[2], 2, v, &lo[0], &hi[0], &open[0])) return false;
    bool two = find == FN_FGVAL || find == FN_FG || find == FN_FGRANGE || find == FN_FGINV;
    if(two) {
        if(!a[3][0]) return no("Fill in g(x)", 3);
        if(!(g = rd(a[3], 3))) return false;
        if(only_letter(g, &v, 1) != -1) return no("g(x): x and numbers only", 3);
        if(!domain(a[4], 4, v, &lo[1], &hi[1], &open[1])) return false;
        if(gf) { cx t = f; f = g; g = t; }
    }
    if(find == FN_VAL || find == FN_FGVAL || find == FN_INVVAL) {
        if(!a[5][0]) return no("Fill in the value of x", 5);
        if(!(x = nd(a[5], 5))) return false;
        if(!number(x)) return no("x: a number", 5);
    }
    if(find == FN_VAL || find == FN_FGVAL) {
        cx in = x;
        xa_head(gf ? "Work out f first, then g" : two ? "Work out g first, then f" : "Put the value in");
        if(two) {
            in = simp_sub(g, v, x);
            if(cas_error || !number(in)) return no(gf ? "f has no value there" : "g has no value there", 5);
            W("", gf ? "f(" R0 ") = " R1 " = " R2 : "g(" R0 ") = " R1 " = " R2, x, cas_subst_raw(g, v, x), in);
        }
        cx r = simp_sub(f, v, in);
        if(cas_error || !number(r)) return no(gf ? "g has no value there" : "f has no value there", 5);
        W("", gf ? "g(" R0 ") = " R1 " = " R2 : "f(" R0 ") = " R1 " = " R2, in, cas_subst_raw(f, v, in), r);
        xa_ans(gf ? "gf= " : two ? "fg= " : "f= ", r);
        return true;
    }
    if(find == FN_FG) {
        cx r = simp_sub(f, v, g);
        if(cas_error || !r) return no(gf ? "Can't put f into g" : "Can't put g into f", 3);
        xa_head(gf ? "gf(x): f goes in place of x in g" : "fg(x): g goes in place of x in f");
        W("", gf ? "gf(x) = " R0 : "fg(x) = " R0, cas_subst_raw(f, v, g));
        /* EDXFIX5: (3(3x-7)-7(x-2))/((3x-7)-2(x-2)), the line the scheme marks */
        cx P[4] = { cas_top(f), 0, cas_top(g), 0 }, t[2], pc[2];
        P[1] = simp_div(P[0], f); P[3] = simp_div(P[2], g);
        bool line = !cas_error && !c_free_of(P[3], v);
        for(int i = 0; i < 2 && line; i++) {
            line = cas_poly(P[i], v, pc, 1) >= 0;
            if(line) t[i] = cas_poly(P[i], v, pc, 1) ? c_raw(C_ADD, (cx[]){ c_raw(C_MUL, (cx[]){ pc[1], P[2] }, 2), c_raw(C_MUL, (cx[]){ pc[0], P[3] }, 2) }, 2) : c_mul(pc[0], P[3]);
        }
        cas_error = 0;
        if(line) W("Every term \xa9 the small bottom:", "= \x01" R0 "\x02" R1 "\x03", t[0], t[1]);
        W("", "= " R0, r);
        xa_ans(gf ? "gf(x)= " : "fg(x)= ", r);
        return true;
    }
    if(find == FN_RANGE) {
        xa_head("The range of f");
        cx r = range_on(f, v, lo[0], hi[0], open[0]);
        if(!r) return false;
        range_answer(r, "f(x)");
        return true;
    }
    bool one = (find != FN_INV && find != FN_INVVAL && find != FN_INVRANGE) || !cas_many_to_one(f, v, lo[0], hi[0]);
    if(find == FN_FGINV && cas_many_to_one(g, v, lo[1], hi[1])) return no("g is not one-to-one:\nfill in its domain", 4);
    if(!one && find != FN_INV) return no("f is not one-to-one:\nfill in its domain", 2);
    if(find == FN_INVVAL) {
        cx r[8];
        int n = roots_of(c_sub(f, x), v, r, 8), m = 0;
        if(n < 0) return no("Can't solve f(x)=that exactly", 5);
        for(int i = 0; i < n; i++) {
            double d = val(r[i]);
            if((lo[0] && d < val(lo[0]) - 1e-9) || (hi[0] && d > val(hi[0]) + 1e-9)) continue;
            r[m++] = r[i];
        }
        if(!m) return no("f never takes that value", 5);
        xa_head("The inverse undoes f: solve f(x)=the value");
        W("", "f" INV "(" R0 ") = x means f(x) = " R0, x);
        cas_work("", eq_of(f, x));
        cx top = cas_top(c_sub(f, x)), pc[3];
        if(!cas_error && cas_poly(top, v, pc, 2) == 1) cas_work("", eq_of(cas_expand(c_mul(pc[1], c_sym(v))), c_neg(pc[0])));
        or_roots("", v, r, m);
        if(m > 1) return no("Two values: fill in f's domain", 2);
        xa_ans("Value= ", r[0]);
        return true;
    }
    if(find == FN_INV || find == FN_INVRANGE) {
        xa_head("Let y=f(x), make x the subject, swap");
        int w = cas_work_n();
        cx r = lo[0] || hi[0] ? cas_inverse_on(f, v, lo[0], hi[0], open[0]) : cas_inverse(f, v);
        if(!one) {                                      /* x^2-4x: x=2+root(y+4) alone is not its inverse */
            if(lo[0] || hi[0] || !r || c_type(r) != C_LIST || c_type(c_arg(r, c_n(r) - 1)) != C_REL) {     /* (else it is said there) */
                cas_work_trim(w);
                T("Two x give the same f(x): f is not one-to-one, so it has no inverse");
            }
            cas_draw_fn = 0;
            answer_text("No inverse");
            return true;
        }
        if(!r) { cas_work_trim(w); return no("No inverse found: is f's\ndomain filled in?", 2); }
        bool pair = c_type(r) == C_LIST && c_n(r) == 2 && c_type(c_arg(r, 1)) == C_REL;
        if(c_type(r) == C_LIST && !pair) {
            cx d = c_n(r) == 1 ? c_arg(r, 0) : 0;
            if(!d) return no("f is not one-to-one:\nfill in its domain", 2);
            r = d;
        }
        if(find == FN_INV) {
            xa_ans("f" INV "(x)= ", pair ? c_arg(r, 0) : r);
            if(pair) xa_ans("Domain: ", c_arg(r, 1));
            /* a value left out: 9/2 for 9x/2 ..: where the inverse is undefined */
            if(!pair) {
                cx nu, bot = 0, z[4];
                nu = cas_together(r);
                if(c_type(nu) == C_POW && c_type(c_arg(nu, 1)) == C_NUM && c_float(c_arg(nu, 1)) < 0) bot = c_arg(nu, 0);
                for(int i = 0; c_type(nu) == C_MUL && i < c_n(nu); i++) { cx t = c_arg(nu, i); if(c_type(t) == C_POW && c_type(c_arg(t, 1)) == C_NUM && c_float(c_arg(t, 1)) < 0) bot = c_arg(t, 0); }
                int nz = bot && !c_free_of(bot, v) ? roots_of(bot, v, z, 4) : 0;
                if(nz == 1) { W("The bottom can't be 0:", R0 " " NE " " R1, c_sym(v), z[0]); xa_ans("Domain: ", c_rel(R_NE, c_sym(v), z[0])); }
            }
            return true;
        }
        if(!lo[0] && !hi[0]) return no("Fill in f's domain", 2);
        cx F = c_sym(S_F0), rr;
        bool o1 = open[0] & 1, o2 = open[0] & 2;
        rr = !hi[0] ? c_rel(o1 ? R_GT : R_GE, F, lo[0]) : !lo[0] ? c_rel(o2 ? R_LT : R_LE, F, hi[0]) : c_rel(o2 ? R_LT : R_LE, c_rel(o1 ? R_LT : R_LE, lo[0], F), hi[0]);
        range_answer(rr, "f" INV "(x)");
        return true;
    }
    /* the range of fg or f g^-1: the inner one's range is what goes into f */
    cx rin;
    if(find == FN_FGRANGE) {
        xa_head("The range of g goes into f");
        rin = range_on(g, v, lo[1], hi[1], open[1]);
        if(!rin) { bad = 3; return false; }
        cas_slot_name[0] = "g(x)";
    }
    else {
        if(!lo[1] && !hi[1]) return no("Fill in g's domain", 4);
        xa_head("The range of g" INV " is the domain of g");
        cx F = c_sym(S_F0);
        bool o1 = open[1] & 1, o2 = open[1] & 2;
        rin = !hi[1] ? c_rel(o1 ? R_GT : R_GE, F, lo[1]) : !lo[1] ? c_rel(o2 ? R_LT : R_LE, F, hi[1]) : c_rel(o2 ? R_LT : R_LE, c_rel(o1 ? R_LT : R_LE, lo[1], F), hi[1]);
        cas_slot_name[0] = "g" INV "(x)";
    }
    W("", "so " R0 " goes into f", rin);
    int op;
    cx l, h;
    if(!ends_of(rin, &l, &h, &op)) return no("g's range has a gap: too hard here", 3);
    cas_slot_name[0] = "f(x)";
    cx r = range_on(f, v, l, h, op);
    if(!r) return false;
    range_answer(r, find == FN_FGRANGE ? "fg(x)" : "fg" INV "(x)");
    return true;
}

//--- A model's constants from data ------------------------------------------------------------------------

/* one "T=2,H=2.6" or "(2,2.6)": the values of the two letters (dep 0 when only one is given) */
static bool given(char const *s, int f, int ind, int dep, cx *x, cx *y)
{
    char p[3][100];
    int n = split(s, p, 3);
    *x = *y = 0;
    if(n > 2) return no("One point in each row", f);
    for(int i = 0; i < n; i++) {
        cx e = rd(p[i], f);
        if(!e) return false;
        if(is_eq(e) && c_type(c_arg(e, 0)) == C_SYM) {
            int k = c_kind(c_arg(e, 0));
            if(k == ind || (ind == S_X && k == 23)) *x = c_arg(e, 1);
            else if(k == dep) *y = c_arg(e, 1);
            else return no("A letter that is not in the model", f);
        }
        else if(i) *y = e; else *x = e;
    }
    if(!*x || !number(*x) || (*y && !number(*y))) return no("Type it like (2,2.6)", f);
    return true;
}
typedef struct { cx e[8]; int n; int u[6]; int nu; cx v[6]; } fit_t;
/* the equations solved for the constants u: one linear in a letter at a time; false: can't / not one answer */
static bool fit_solve(fit_t *F)
{
    cx e[8];
    bool used[8] = { 0 };
    int order[6], no_ = 0;
    memcpy(e, F->e, sizeof e);
    for(int i = 0; i < F->nu; i++) F->v[i] = 0;
    for(int step = 0; step < F->nu; step++) {
        int bi = -1, bu = -1, best = 99;
        cx bv = 0;
        for(int i = 0; i < F->n; i++) {
            if(used[i]) continue;
            int left = 0, lu = -1;
            for(int k = 0; k < F->nu; k++) if(!F->v[k] && !c_free_of(e[i], F->u[k])) { left++; lu = k; }
            if(!left) continue;
            for(int k = 0; k < F->nu; k++) {
                cx c[2];
                if(F->v[k] || c_free_of(e[i], F->u[k]) || cas_poly(cas_expand(e[i]), F->u[k], c, 1) != 1) continue;
                int sc = left * 4 + (c_type(c[1]) == C_NUM || c_type(c[1]) == C_FLT ? 0 : 2);
                if(cas_error || sc >= best) continue;
                best = sc; bi = i; bu = k; bv = simp_div(c_neg(c[0]), c[1]);
            }
            if(left == 1 && best > 5) {                     /* not linear: b^8 = 5.2: its one positive root */
                cx r[8], pos = 0;
                int n = roots_of(e[i], F->u[lu], r, 8), np = 0;
                for(int j = 0; j < n; j++) if(val(r[j]) > 0) { pos = r[j]; np++; }
                if(n == 1) { pos = r[0]; np = 1; }
                if(np == 1) { best = 5; bi = i; bu = lu; bv = pos; }
            }
        }
        if(bi < 0 || !bv || cas_error) return false;
        used[bi] = true;
        F->v[bu] = bv;
        order[no_++] = bu;
        for(int i = 0; i < F->n; i++) if(!used[i]) e[i] = simp_sub(e[i], F->u[bu], bv);
        if(cas_error) return false;
    }
    for(int k = no_ - 1; k >= 0; k--) for(int j = no_ - 1; j > k; j--) F->v[order[k]] = simp_sub(F->v[order[k]], F->u[order[j]], F->v[order[j]]);
    if(cas_error) return false;
    for(int k = 0; k < F->nu; k++) if(!number(F->v[k])) return false;
    for(int i = 0; i < F->n; i++) {                          /* every equation holds */
        cx z = F->e[i];
        for(int k = 0; k < F->nu; k++) z = cas_subst(z, F->u[k], F->v[k]);
        if(!(fabs(val(z)) < 1e-6)) return false;
    }
    return true;
}
static void num_text(double v, char *t, int size)           /* 3 significant figures (words) */
{
    v *= HALF_UP;
    if(fabs(v) >= 100 && fabs(v) < 1e7) snprintf(t, size, "%.0f", v);
    else snprintf(t, size, "%.3g", v);
}
/* 9MA0/01 Jun22 Q5 (h2=at+b), Q6 (a cubic from its turning points), Jun23 Q13 (H=a-b(t-20)2), 9MA0/02 Jun24 Q9 */
static bool t_fit(char const (*a)[200], uint8_t const *ch)
{
    int type = ch[0], ind = S_X, dep = Y_;
    fit_t F = { .n = 0 };
    cx eq;
    bool dec = false;
    for(int i = 1; i < 9; i++) if(strchr(a[i], '.')) dec = true;
    cx X = c_sym(S_X);
    if(type == 1) eq = eq_of(c_sym(Y_), c_add(c_add(c_mul(c_sym(0), c_powi(X, 2)), c_mul(c_sym(1), X)), c_sym(2)));
    else if(type == 2) eq = eq_of(c_sym(Y_), c_add(c_add(c_mul(c_sym(0), c_powi(X, 3)), c_mul(c_sym(1), c_powi(X, 2))), c_add(c_mul(c_sym(2), X), c_sym(3))));
    else {
        if(!a[1][0]) return no("Fill in the equation", 1);
        if(!(eq = rd(a[1], 1))) return false;
        if(!is_eq(eq)) return no("The equation: like H=AT+B", 1);
    }
    if(!type) {
        /* the letters the points give values to; without names: x and Y, or T and the subject */
        cx l = c_arg(eq, 0);
        while(c_type(l) == C_POW) l = c_arg(l, 0);
        if(c_type(l) != C_SYM) return no("Its subject first: H=..., H" SQ "=...", 1);
        dep = c_kind(l);
        ind = !c_free_of(eq, S_X) ? S_X : !c_free_of(eq, 19) && dep != 19 ? 19 : -1;
        for(int i = 2; i <= 6 && ind < 0; i++)
            for(char const *s = a[i]; *s; s++) if(s[1] == '=' && *s >= 'A' && *s <= 'Z' && *s - 'A' != dep) { ind = *s - 'A'; break; }
        if(ind < 0 || c_free_of(eq, ind)) return no("Name the letters: T=2,H=2.6", 2);
    }
    for(int q = 0; q < S_PI; q++) {
        if(q == ind || q == dep || c_free_of(eq, q)) continue;
        if(F.nu == 6) return no("Too many letters", 1);
        F.u[F.nu++] = q;
    }
    if(!F.nu) return no("No letter to find in it", 1);
    cx f = sides(eq), rhs = !c_cmp(c_arg(eq, 0), c_sym(dep)) && c_free_of(c_arg(eq, 1), dep) ? c_arg(eq, 1) : 0, d1 = 0;
    xa_head("Put the given values in the equation");
    if(type) cas_work("Let", eq);
    int npts = 0;
    cx tp[2][2];
    int ntp = 0;
    for(int i = 2; i <= 6; i++) {
        if(!a[i][0]) continue;
        cx x, y;
        bool turn = i >= 5;
        if(!given(a[i], i, ind, dep, &x, &y)) return false;
        if(!turn && !y) return no("Type both values: (2,2.6)", i);
        if(y) {
            cx l = simp_sub(cas_subst(c_arg(eq, 0), ind, x), dep, y), r = simp_sub(cas_subst(c_arg(eq, 1), ind, x), dep, y);
            if(dec) l = cas_to_decimal(l);
            W("", "(" R0 ", " R1 "): " R2 " = " R3, dec ? cas_to_decimal(x) : x, dec ? cas_to_decimal(y) : y, l, dec ? cas_to_decimal(r) : r);
            cx z = simp_sub(cas_subst(f, ind, x), dep, y);
            if(F.n < 8 && !c_is(z, 0)) F.e[F.n++] = z;
        }
        npts++;
        if(turn) {
            if(!rhs) return no("A turning point needs y=...", i);
            if(!d1) { d1 = cas_simplify(cas_diff(rhs, ind)); W("Turning point: gradient 0.", FR "d" R0 DN "d" R1 OUT " = " R2, c_sym(dep), c_sym(ind), d1); }
            cx z = simp_sub(d1, ind, x);
            W("", "at " R0 " = " R1 ": " R2 " = 0", c_sym(ind), x, z);
            if(!c_is(z, 0) && number(z)) return no("It can't turn there", i);
            if(F.n < 8 && !c_is(z, 0)) F.e[F.n++] = z;
            if(y) { tp[ntp][0] = x; tp[ntp++][1] = y; }
        }
    }
    if(cas_error) return no("Check each field", 1);
    if(!npts) return no("Fill in the points given", 2);
    if(F.n < F.nu) return no("Not enough given to find\nevery letter", 3);
    if(!fit_solve(&F)) return no("No single answer fits all\nthe values given", 2);
    char t[90] = "";
    cx ref[12];
    int nr = 0;
    for(int k = 0; k < F.nu && nr < 10; k++) {
        bool plain = !dec && !c_has_float(F.v[k]);
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s\x06%c = \x06%c", k ? ", " : "", '0' + nr, '1' + nr);
        ref[nr++] = c_sym(F.u[k]);
        ref[nr++] = plain ? F.v[k] : c_flt(val(F.v[k]));
    }
    cas_work_text("Solve them together:", t, ref, nr);
    cx m = eq, md;
    for(int k = 0; k < F.nu; k++) {
        cx v = dec ? c_flt(val(F.v[k])) : F.v[k];
        int64_t whole;
        if(c_integer(F.v[k], &whole)) v = F.v[k];
        m = cas_subst(m, F.u[k], v);
        xa_ans(k ? NULL : "", eq_of(c_sym(F.u[k]), v));
    }
    (void)md;
    cas_work("The equation:", m);
    xa_ans("", m);
    cx mf = !c_cmp(c_arg(m, 0), c_sym(dep)) ? c_arg(m, 1) : 0;
    if(mf && !dec && ntp) {                                  /* as (x-6)2 x/4 too */
        int e0 = cas_error;
        cx fa = cas_factor(mf);
        if(fa && !cas_error && c_cmp(fa, mf) && c_type(fa) == C_MUL) { cas_work("Factorised:", eq_of(c_sym(dep), fa)); }
        cas_error = e0;
    }
    cx qc[3];
    if(mf && cas_poly(mf, ind, qc, 2) == 2 && number(qc[0]) && number(qc[1]) && number(qc[2])) {
        /* EDXFIX2: a height's or a path's greatest value, and where it is 0: the ground (9MA0/01 Oct21 Q12b) */
        bool mx = val(qc[2]) < 0, fl = dec || c_has_float(mf);
        cx x0 = simp_div(c_neg(qc[1]), c_times(2, qc[2])), y0 = simp_sub(mf, ind, x0), z[4];
        if(fl) { x0 = c_flt(val(x0)); y0 = c_flt(val(y0)); }
        xa_head(mx ? "Its greatest value, and where it is 0" : "Its least value, and where it is 0");
        W("At the turning point", FR "d" R0 DN "d" R1 OUT " = " R2 " = 0", c_sym(dep), c_sym(ind), cas_simplify(cas_diff(mf, ind)));
        W("", R0 " = " R1 ", " R2 " = " R3, c_sym(ind), x0, c_sym(dep), y0);
        W(mx ? "Greatest: " : "Least: ", R0 " = " R1, c_sym(dep), y0);
        xa_ans(mx ? "Greatest: " : "Least: ", eq_of(c_sym(dep), y0));
        xa_ans("at ", eq_of(c_sym(ind), x0));
        int nz = cas_error ? 0 : roots_of(mf, ind, z, 4);
        W("On the ground, or on the axis:", R0 " = 0: " R1 " = 0", c_sym(dep), mf);
        if(nz < 1) T("No real roots: it is never 0");
        for(int i = 0; i < nz; i++) {
            char h[60], dt[40];
            num(val(z[i]), 6, dt, sizeof dt);
            snprintf(h, sizeof h, R0 " = " R1 "%s%s", number(z[i]) && !c_has_float(z[i]) && val(z[i]) != round(val(z[i])) ? " = " : "", number(z[i]) && !c_has_float(z[i]) && val(z[i]) != round(val(z[i])) ? dt : "");
            W("", h, c_sym(ind), z[i]);
            xa_ans(i ? "or " : "It is 0 at ", eq_of(c_sym(ind), z[i]));
        }
    }
    if(type == 2 && ntp == 2) {
        /* its sketch: f'(x)<0 between the maximum and the minimum; y=k meets it once outside their y values */
        int mx = val(tp[0][1]) > val(tp[1][1]) ? 0 : 1;
        cx x0 = tp[mx][0], x1 = tp[1 - mx][0], hi = tp[mx][1], lo = tp[1 - mx][1];
        bool left = val(x0) < val(x1);
        cx K = c_sym(10);
        xa_head("From the sketch: gradient and y=k");
        cx rg = left ? c_rel(R_LT, c_rel(R_LT, x0, c_sym(S_X)), x1) : 0;
        if(rg) { cas_work("Going down, f'(x)<0:", rg); xa_ans("f'(x)<0: ", rg); }
        else { cas_work("Going up, f'(x)>0:", c_rel(R_LT, c_rel(R_LT, x1, c_sym(S_X)), x0)); }
        T("y=k is a horizontal line. Above the maximum or below the");
        T("minimum it meets the curve only once:");
        set_answer(c_list((cx[]){ c_rel(R_LT, K, lo), c_rel(R_GT, K, hi) }, 2), 10, "Once: ", 0, 0);
    }
    if(a[7][0]) {
        cx x, y;
        if(!given(a[7], 7, ind, dep, &x, &y)) return false;
        xa_head("Use the equation");
        cx z = cas_subst(m, ind, x), r[8];
        W("", R0 " = " R1 ": " R2, c_sym(ind), x, z);
        int n = roots_of(sides(z), dep, r, 8), np = 0;
        cx best = 0;
        for(int i = 0; i < n; i++) if(n == 1 || val(r[i]) > 0) { best = r[i]; np++; }
        if(np != 1) return no("No single value there", 7);
        cx w = eq_of(c_sym(dep), c_has_float(best) || dec ? c_flt(val(best)) : best);
        cas_work("So", w);
        xa_ans("", w);
        if(a[8][0]) {
            cx real = nd(a[8], 8);
            if(!real || !number(real)) return no("Real value: a number", 8);
            double p = val(best), q = val(real), pc = fabs(p - q) / (fabs(q) > 1e-12 ? fabs(q) : 1) * 100;
            char b1[24], b2[24], b3[24], l[90];
            num_text(p, b1, sizeof b1); num_text(q, b2, sizeof b2); num_text(pc, b3, sizeof b3);
            xa_head("Is the model good?");
            snprintf(l, sizeof l, "Model %s, real value %s: %s%% out", b1, b2, b3);
            T(l);
            char const *verdict = pc <= 5 ? "Close, so a good (reliable) model" : pc >= 10 ? "Not close, so not a good model" : "Some way out: a fair model only";
            T(verdict);
            answer_text(l);
            answer_text(verdict);
        }
    }
    return true;
}

//--- Which k: how many times they meet --------------------------------------------------------------------

static cx pieces_of(cx D, int K, int how)       /* D>0, =0, <0, >=0 for how 0..3; 0: can't */
{
    int e0 = cas_error, w = cas_work_n();
    static int const kd[] = { R_GT, R_EQ, R_LT, R_GE };
    cx r;
    if(how == 1) {
        cx z[8];
        int n = roots_of(D, K, z, 8);
        if(n < 0) return 0;
        for(int i = 0; i < n; i++) z[i] = eq_of(c_sym(K), z[i]);
        return c_list(z, n);
    }
    bool all = false;
    r = cas_solve_ineq(c_rel(kd[how], D, ZERO), K, &all);
    cas_work_trim(w);
    if(cas_error || !r) { cas_error = e0; return 0; }
    if(all) return c_list((cx[]){ c_rel(R_LT, c_rel(R_LT, c_neg(c_sym(S_INF)), c_sym(K)), c_sym(S_INF)) }, 1);
    return r;
}
static bool holds(cx r, int K, double k)
{
    if(c_type(r) == C_LIST) { for(int i = 0; i < c_n(r); i++) if(holds(c_arg(r, i), K, k)) return true; return false; }
    if(c_type(r) != C_REL) return false;
    cx l = c_arg(r, 0), h = c_arg(r, 1);
    if(c_type(l) == C_REL && !holds(l, K, k)) return false;
    double a = c_type(l) == C_REL ? k : at1(l, K, k), b = at1(h, K, k);
    if(!c_free_of(h, S_INF)) b = INFINITY;
    if(!c_free_of(l, S_INF)) a = -INFINITY;
    switch(c_kind(r)) {
    case R_LT: return a < b;
    case R_GT: return a > b;
    case R_LE: return a <= b;
    case R_GE: return a >= b;
    case R_EQ: return fabs(a - b) < 1e-9 * (1 + fabs(b));
    }
    return false;
}
/* centre and r2 of a circle in x, Y; false: not one */
static bool circle_of(cx e, cx *h, cx *k, cx *r2)
{
    cx f = cas_expand(sides(e)), c[3], d[3];
    if(cas_poly(f, S_X, c, 2) != 2 || cas_poly(c[0], Y_, d, 2) != 2 || c_cmp(c[2], d[2]) || !c_free_of(c[1], Y_) || !c_free_of(c[2], Y_)) { cas_error = 0; return false; }
    *h = simp_div(c_neg(c[1]), c_times(2, c[2]));
    *k = simp_div(c_neg(d[1]), c_times(2, c[2]));
    *r2 = cas_simplify(c_sub(c_add(c_powi(*h, 2), c_powi(*k, 2)), c_div(d[0], c[2])));
    return !cas_error;
}
static char const *const how_word[] = { "Two points", "One point", "No points", "At least one point" };
/* two circles, one radius with the letter (9MA0/02 Jun24 Q14b) */
static bool two_circles(cx const *h, cx const *k, cx const *r2, int K, int how)
{
    int i = c_free_of(r2[0], K) ? 1 : 0;                 /* the one with the letter */
    cx R = cas_simplify(c_sqrt(r2[i])), r = cas_simplify(c_sqrt(r2[1 - i]));
    if(c_type(r2[i]) == C_POW && c_is(c_arg(r2[i], 1), 2)) R = c_arg(r2[i], 0);
    if(!number(r2[1 - i]) || val(r2[1 - i]) <= 0 || !number(h[0]) || !number(h[1]) || !number(k[0]) || !number(k[1])) return no("One circle must be all numbers,\nthe other radius the letter", 0);
    if(c_cmp(R, c_sym(K)) && c_cmp(r2[i], c_sym(K))) return no("The radius: the letter on its own", 1);
    bool sq = c_cmp(R, c_sym(K)) != 0;                   /* (r2 = k) */
    cx dx = cas_simplify(c_sub(h[0], h[1])), dy = cas_simplify(c_sub(k[0], k[1]));
    cx d = cas_simplify(c_sqrt(c_add(c_powi(dx, 2), c_powi(dy, 2))));
    xa_head("Distance between the centres and radii");
    W("Centres:", "(" R0 ", " R1 ") and (" R2 ", " R3 ")", h[1 - i], k[1 - i], h[i], k[i]);
    W("Radii:", R0 " and " R1, r, sq ? c_sqrt(c_sym(K)) : c_sym(K));
    W("Distance:", "d = \x05(" R0 ")" PW "2" OUT "+(" R1 ")" PW "2" OUT OUT " = " R2, dx, dy, d);
    cx in = cas_simplify(c_sub(d, r)), out = cas_simplify(c_add(d, r));
    if(val(in) < 0) in = c_neg(in);
    W("Touching outside:", R0 "+r = " R1 ", so r = " R2, r, d, cas_simplify(c_sub(d, r)));
    W("Touching inside:", "r-" R0 " = " R1 ", so r = " R2, r, d, out);
    if(val(d) < val(r)) W("", "(d is less than " R0 ": inside when " R0 "-r = " R1 ", r = " R2 ")", r, d, in);
    if(c_is(d, 0)) return no("The same centre: they never cross", 1);
    if(sq) { in = cas_simplify(c_powi(in, 2)); out = cas_simplify(c_powi(out, 2)); T("The letter is the radius squared"); }
    cx s = c_sym(K), res;
    if(how == 0) res = c_rel(R_LT, c_rel(R_LT, in, s), out);
    else if(how == 3) res = c_rel(R_LE, c_rel(R_LE, in, s), out);
    else if(how == 1) res = c_is(in, 0) ? eq_of(s, out) : c_list((cx[]){ eq_of(s, in), eq_of(s, out) }, 2);
    else res = c_is(in, 0) ? c_rel(R_GT, s, out) : c_list((cx[]){ c_rel(R_LT, c_rel(R_LT, ZERO, s), in), c_rel(R_GT, s, out) }, 2);
    if(how == 0) T("Two points: the radius is between these");
    set_answer(res, K, "", 0, 0);
    return !cas_error;
}
/* 9MA0/02 Jun22 Q16c, 9MA0/01 Jun23 Q10b, Jun24 Q6c, Q8d */
/* r with its end k0 taken in or left out (0: nothing left); *hit: it had that end */
static cx end_at(cx r, int K, double k0, bool in, bool *hit)
{
    if(c_type(r) == C_LIST) {
        cx o[8];
        int n = 0;
        for(int i = 0; i < c_n(r) && n < 8; i++) { cx p = end_at(c_arg(r, i), K, k0, in, hit); if(p) o[n++] = p; }
        return c_list(o, n);
    }
    if(c_type(r) != C_REL) return r;
    cx l = c_arg(r, 0), h = c_arg(r, 1);
    if(c_type(l) == C_REL) l = end_at(l, K, k0, in, hit);
    int k = c_kind(r);
    if((c_type(h) == C_NUM && fabs(val(h) - k0) < 1e-9) || (c_type(l) == C_NUM && fabs(val(l) - k0) < 1e-9)) {
        *hit = true;
        if(k == R_EQ && !in) return 0;
        k = in ? k == R_LT ? R_LE : k == R_GT ? R_GE : k : k == R_LE ? R_LT : k == R_GE ? R_GT : k;
    }
    return c_rel(k, l, h);
}
/* c2 x^2+c1 x+c0=0 where the letter makes c2 zero: not a quadratic, so b^2-4ac doesn't say it. *r put right there, and the
   values it must leave out in ne. how: two, one, none, at least one. -1: can't */
static int xa_lead(cx const *c, int v, int K, int how, cx *r, cx *ne)
{
    cx k0[2];
    int n0 = c_free_of(c[2], K) ? 0 : roots_of(c[2], K, k0, 2), n = 0;
    for(int i = 0; i < n0; i++) {
        double k = val(k0[i]);
        cx b = simp_sub(c[1], K, k0[i]), c0 = simp_sub(c[0], K, k0[i]);
        bool hit = false;
        if(!c_is(b, 0)) {
            if(how == 3) W("", R0 " = " R1 ": " R2 " = 0, one root, so it counts", c_sym(K), k0[i], c_add(c_mul(b, c_sym(v)), c0));
            else if(how != 2) W("", R0 " " NE " " R1 ": then there is no " R2 " term", c_sym(K), k0[i], c_powi(c_sym(v), 2));
            if(how == 0 && holds(*r, K, k)) ne[n++] = k0[i];
            continue;
        }
        if(c_is(c0, 0)) { W("", R0 " = " R1 ": 0 = 0, true for every " R2, c_sym(K), k0[i], c_sym(v)); if(how == 1) *r = end_at(*r, K, k, false, &hit); continue; }
        W("", how == 2 ? R0 " = " R1 ": " R2 " = 0, never true, so it counts" : R0 " " NE " " R1 ": then " R2 " = 0, never true", c_sym(K), k0[i], c0);
        *r = end_at(*r, K, k, how == 2, &hit);
        if(how == 2 && c_type(*r) == C_LIST && c_n(*r) == 2 && holds(c_arg(*r, 0), K, k) && holds(c_arg(*r, 1), K, k) && c_type(c_arg(c_arg(*r, 0), 0)) != C_REL && c_type(c_arg(c_arg(*r, 1), 0)) != C_REL)
            *r = c_list((cx[]){ c_rel(R_LT, c_rel(R_LT, c_neg(c_sym(S_INF)), c_sym(K)), c_sym(S_INF)) }, 1);   /* K<=0 or K>=0 */
        if(how == 2 && !hit) *r = c_type(*r) == C_LIST && !c_n(*r) ? eq_of(c_sym(K), k0[i]) : c_list((cx[]){ *r, eq_of(c_sym(K), k0[i]) }, 2);
        if(how == 3 && !hit) ne[n++] = k0[i];
    }
    return n0 < 0 ? -1 : n;
}
static bool t_cross(char const (*a)[200], uint8_t const *ch)
{
    int how = ch[2] < 4 ? ch[2] : 0;
    cx e1 = rd(a[0], 0), e2 = 0, lo = 0, hi = 0;
    if(!e1) return false;
    if(a[1][0] && !(e2 = rd(a[1], 1))) return false;
    if((a[3][0] && !(lo = nd(a[3], 3))) || (a[4][0] && !(hi = nd(a[4], 4)))) return false;
    if((lo && !number(lo)) || (hi && !number(hi))) return no("From, To: numbers", lo && !number(lo) ? 3 : 4);
    if(e2) {
        /* a bare f(x) is y=f(x) */
        if(!is_eq(e1)) e1 = eq_of(c_sym(Y_), e1);
        if(!is_eq(e2)) e2 = eq_of(c_sym(Y_), e2);
        if(c_type(e1) != C_REL || c_type(e2) != C_REL) return no("Type two equations", 0);
    }
    cx both = e2 ? c_add(sides(e1), c_mul(c_sym(S_F0 + 2), sides(e2))) : sides(e1);
    int v = !c_free_of(both, S_X) ? S_X : !c_free_of(both, S_THETA) ? S_THETA : !c_free_of(both, 19) ? 19 : 23;
    if(c_free_of(both, v)) return no("x is missing", 0);
    int skip[3] = { v, Y_, S_F0 + 2 }, K = only_letter(both, skip, 3);
    if(K == -1) return no("Type the letter to find:\nk is ALPHA and (", 0);
    if(K == -2) return no("One letter to find, not more", 0);
    cx G = 0;
    if(e2) {
        cx h[2], k[2], r2[2];
        if(v == S_X && circle_of(e1, &h[0], &k[0], &r2[0]) && circle_of(e2, &h[1], &k[1], &r2[1])) return two_circles(h, k, r2, K, how);
        /* one of them linear in y */
        cx E[2] = { e1, e2 }, c[2];
        for(int i = 0; i < 2 && !G; i++) {
            if(cas_poly(cas_expand(sides(E[i])), Y_, c, 1) != 1 || c_type(c[1]) != C_NUM) continue;
            cx y = simp_div(c_neg(c[0]), c[1]);
            xa_head("Put one equation into the other");
            cas_work("", eq_of(c_sym(Y_), y));
            cx o = E[1 - i];
            cas_work("", eq_of(cas_subst_raw(c_arg(o, 0), Y_, y), cas_subst_raw(c_arg(o, 1), Y_, y)));
            G = cas_subst(sides(o), Y_, y);
        }
        cas_error = 0;
        if(!G) return no("One of them must give y=...", 0);
    }
    else {
        xa_head("Everything on one side");
        G = sides(e1);
        if(!c_free_of(G, Y_)) {
            if(!is_eq(e1) || c_cmp(c_arg(e1, 0), c_sym(Y_))) return no("Fill in Equation 2 as well", 1);
            T("Meets the x-axis: y=0");
            G = c_arg(e1, 1);
        }
    }
    cx c[3];
    cx top = cas_top(G);
    int deg = cas_poly(top, v, c, 2);
    cas_error = 0;
    if(deg == 2) for(int i = 0; i < 3; i++) if(!c_free_of(c[i], v)) deg = -1;
    /* as a quadratic: a, b, c and the discriminant */
    if(deg == 2) {
        if(!c_has_float(c[2]) && c_type(c[2]) == C_NUM && c_float(c[2]) < 0) for(int i = 0; i < 3; i++) c[i] = cas_expand(c_neg(c[i]));
        cx tm[3];
        int nt = 0;
        for(int i = 2; i >= 0; i--) if(!c_is(c[i], 0)) tm[nt++] = c_mul(c[i], c_powi(c_sym(v), i));
        cas_work("", eq_of(c_raw(C_ADD, tm, nt), ZERO));
        if(!lo && !hi) W("", "a = " R0 ", b = " R1 ", c = " R2, c[2], c[1], c[0]);
    }
    if(deg == 2 && !lo && !hi) {
        cx D = cas_expand(c_sub(c_powi(c[1], 2), c_times(4, c_mul(c[2], c[0]))));
        static char const *const cond[] = { "Two points: b" SQ "-4ac>0", "One point: b" SQ "-4ac=0", "No points: b" SQ "-4ac<0", "At least one: b" SQ "-4ac" GE "0" };
        static int const kd[] = { R_GT, R_EQ, R_LT, R_GE };
        T(cond[how]);
        W("", "b" SQ "-4ac = (" R0 ")" PW "2" OUT "-4(" R1 ")(" R2 ")", c[1], c[2], c[0]);
        cx nd = neat(D, K);
        bool flip = val(simp_div(nd, D)) < 0;
        cas_work("", c_rel(kd[how], D, ZERO));
        if(c_cmp(nd, D)) cas_work("", c_rel(!flip || how == 1 ? kd[how] : how == 0 ? R_LT : how == 2 ? R_GT : R_LE, nd, ZERO));
        cx z[8];
        int nz = roots_of(D, K, z, 8);
        if(nz > 0 && how != 1) or_roots("Critical values:", K, z, nz);
        cx r = pieces_of(D, K, how);
        if(!r) return no("Can't solve that for the letter", 0);
        /* checked: the roots counted at 60 values of the letter */
        for(int i = 0; i < 60; i++) {
            double kv = -30 + i * 1.0237, A = at1(c[2], K, kv), B = at1(c[1], K, kv), C = at1(c[0], K, kv), q = B * B - 4 * A * C;
            if(nz > 0) kv = val(z[i % nz]) + (i & 1 ? 1 : -1) * (0.011 + i * i * 0.013), A = at1(c[2], K, kv), B = at1(c[1], K, kv), C = at1(c[0], K, kv), q = B * B - 4 * A * C;
            if(!isfinite(q) || fabs(A) < 1e-6 || fabs(q) < 1e-7) continue;
            if(holds(r, K, kv) != (how == 0 || how == 3 ? q > 0 : how == 2 ? q < 0 : false)) return no("Can't be sure of the answer", 0);
        }
        cx ne[2];
        int n = xa_lead(c, v, K, how, &r, ne);
        if(n < 0) return no("Can't solve that for the letter", 0);
        set_answer(r, K, "", ne, n);
        for(int i = 0; i < n; i++) xa_ans("but ", c_rel(R_NE, c_sym(K), ne[i]));
        return !cas_error;
    }
    /* the letter made the subject: k = g(x), a horizontal line against y = g(x) */
    cx kc[2];
    if(cas_poly(cas_expand(G), K, kc, 1) != 1) { cas_error = 0; return no("Can't work this one out:\nthe letter comes in squared", 0); }
    cx g = simp_div(c_neg(kc[0]), kc[1]);
    if(cas_error || !g) return no("Can't make the letter the subject", 0);
    cas_work("Make it the subject:", eq_of(c_sym(K), g));
    T("Count where the horizontal line y=k meets this graph:");
    cx r = cas_crossings(g, v, lo, hi, how, K);
    if(!r) return no(cas_range_why ? cas_range_why : "Can't work this one out", 0);
    static char w[48];
    snprintf(w, sizeof w, "%s for:", how_word[how]);
    T(w);
    set_answer(r, K, "", 0, 0);
    return !cas_error;
}

//--- Sequences with a letter ----------------------------------------------------------------------------------

/* base p and exponent of a power p^(..k..) (a whole number is a power too) */
static bool as_power(cx t, int64_t p, cx *e)
{
    cx l = cas_expand(c_div(c_fn(F_LN, c_is(t, 0) ? ONE : ONE), ONE));
    (void)l;
    if(c_type(t) == C_NUM) {
        int64_t n, k = 0;
        if(!c_integer(t, &n) || n < 1) return false;
        while(n % p == 0) { n /= p; k++; }
        *e = c_int(k);
        return n == 1;
    }
    if(c_type(t) == C_MUL) {
        cx s = ZERO, x;
        for(int i = 0; i < c_n(t); i++) { if(!as_power(c_arg(t, i), p, &x)) return false; s = c_add(s, x); }
        *e = s;
        return true;
    }
    if(c_type(t) != C_POW) return false;
    cx x;
    if(c_type(c_arg(t, 0)) != C_NUM || !as_power(c_arg(t, 0), p, &x)) return false;
    *e = cas_expand(c_mul(x, c_arg(t, 1)));
    return true;
}
static cx trig_free(cx e) { return cas_simplify_more(e); }
static bool has_trig(cx e)
{
    if(c_type(e) == C_FN && c_kind(e) <= F_TAN) return true;
    for(int i = 0; i < c_n(e); i++) if(has_trig(c_arg(e, i))) return true;
    return false;
}
/* the sum to infinity (geometric) and the sum of n terms, for first terms t1, t2 in numbers */
static bool sums(cx t1, cx t2, bool geo, cx n)
{
    cx r = geo ? cas_tidy_surd(simp_div(t2, t1)) : cas_simplify(c_sub(t2, t1));
    if(cas_error || !number(r)) return no("Check each field", 1);
    if(geo) {
        double rv = val(r);
        W("", "a = " R0 ", r = " R1 " " "\xb9" " " R0 " = " R2, t1, t2, r);
        if(fabs(rv) < 1 - 1e-12) {
            cx S = cas_tidy_surd(simp_div(t1, c_sub(ONE, r)));
            if(!S || cas_error || fabs(val(S) - val(t1) / (1 - rv)) > 1e-7 * (1 + fabs(val(S)))) { cas_error = 0; S = c_flt(val(t1) / (1 - rv)); }
            T("-1<r<1, so it converges");
            W("", "S = " FR "a" DN "1-r" OUT " = " FR R0 DN "1-(" R1 ")" OUT " = " R2, t1, r, S);
            xa_ans("r= ", r);
            xa_ans("Sum to infinity= ", S);
            cx fa = cas_factor(S);
            int64_t p, q;
            if(c_type(S) == C_ADD && !cas_error && fa && !c_cmp(fa, S)) {       /* 9-9root3 as 9(1-root3) */
                cx c0 = c_arg(S, 0);
                for(int i = 0; i < c_n(S); i++) if(c_type(c_arg(S, i)) == C_NUM) c0 = c_arg(S, i);
                if(c_rational(c0, &p, &q)) { cx in = cas_expand(c_div(S, c0)); fa = c_raw(C_MUL, (cx[]){ c0, in }, 2); }
            }
            if(fa && !cas_error && c_type(fa) == C_MUL && c_cmp(fa, S)) { cas_work("=", fa); xa_ans("= ", fa); }
            cas_error = 0;
        }
        else { T("r is not between -1 and 1: it does not converge"); xa_ans("r= ", r); answer_text("Does not converge"); }
    }
    else { W("", "a = " R0 ", d = " R1 "-" R0 " = " R2, t1, t2, r); xa_ans("d= ", r); }
    if(n) {
        cx S = geo ? simp_div(c_mul(t1, c_sub(ONE, c_pow(r, n))), c_sub(ONE, r))
                   : cas_simplify(c_mul(c_div(n, c_int(2)), c_add(c_times(2, t1), c_mul(c_sub(n, ONE), r))));
        if(cas_error || !S) { cas_error = 0; return true; }
        cas_work(geo ? "Sum=a(1-r^n)/(1-r)=" : "Sum=n/2(2a+(n-1)d)=", S);
        xa_ans("Sum of n terms= ", S);
    }
    return true;
}
/* 9MA0/02 Jun22 Q15, 9MA0/01 Jun23 Q9, Jun24 Q9, 9MA0/02 Jun23 Q8b */
static bool t_terms(char const (*a)[200], uint8_t const *ch)
{
    bool geo = ch[0] == 0;
    cx t[3], n = 0, given_v = 0;
    for(int i = 0; i < 3; i++) if(!(t[i] = rd(a[1 + i], 1 + i))) return false;
    if(a[5][0]) { n = rd(a[5], 5); int64_t w; if(!n || !c_integer(n, &w) || w < 1) return no("Number of terms: 1, 2, 3 ...", 5); }
    if(a[4][0] && !(given_v = nd(a[4], 4))) return false;
    if(given_v && is_eq(given_v)) given_v = c_arg(given_v, 1);
    if(given_v && !number(given_v)) return no("The letter's value: a number", 4);
    if(given_v && !c_free_of(given_v, S_PI)) cas_angle_unit = 0;       /* (5pi/6: radians) */
    cx all = c_list(t, 3);
    int K = only_letter(all, NULL, 0);
    if(K == -1) return no("The terms have no letter:\nuse the Formula Solver", 1);
    if(K == -2) return no("One letter in the terms, not more", 1);
    bool trig = has_trig(t[0]) || has_trig(t[1]) || has_trig(t[2]);
    cx sol[8];
    int ns = 0;
    cx E = geo ? c_sub(c_powi(t[1], 2), c_mul(t[0], t[2])) : c_sub(c_times(2, t[1]), c_add(t[0], t[2]));
    cx z0 = trig ? trig_free(E) : cas_simplify(E);
    if(cas_error || !z0) return no("Check each field", 1);
    if(c_is(z0, 0)) {
        /* true for every value: cos x, cos x+sin x, cos x+2sin x */
        cx d = cas_simplify(geo ? c_div(t[1], t[0]) : c_sub(t[1], t[0]));
        xa_head(geo ? "The common ratio" : "The common difference");
        W("", geo ? "r = (" R1 ") \xb9 (" R0 ") = " R2 : "d = (" R1 ") - (" R0 ") = " R2, t[0], t[1], d);
        xa_ans(geo ? "r= " : "d= ", d);
        if(geo || !n) return n ? no("Sum: for arithmetic terms only", 5) : true;
        cx in = cas_expand(c_add(c_times(2, t[0]), c_mul(c_sub(n, ONE), d))), S = cas_expand(c_mul(c_div(n, c_int(2)), in));
        xa_head("The sum of the first n terms");
        W("", "S = " FR "n" DN "2" OUT "(2a+(n-1)d)", ZERO);
        W("", "= " FR R0 DN "2" OUT "(" R1 ") = " R2, n, in, S);
        xa_ans("Sum= ", S);
        if(trig) {
            /* a cos x + b sin x: its greatest value R, at x = alpha */
            cx cs = c_fn(F_COS, c_sym(K)), sn = c_fn(F_SIN, c_sym(K)), pc[2], ps[2];
            cx ex = cas_subst_expr(cas_subst_expr(S, cs, c_sym(S_F0 + 1)), sn, c_sym(S_F0 + 2));
            if(c_free_of(ex, K) && cas_poly(ex, S_F0 + 1, pc, 1) == 1 && cas_poly(pc[0], S_F0 + 2, ps, 1) == 1 && c_is(ps[0], 0) && number(pc[1]) && number(ps[1])) {
                cx R = cas_simplify(c_sqrt(c_add(c_powi(pc[1], 2), c_powi(ps[1], 2))));
                double al = atan2(val(ps[1]), val(pc[1]));
                if(al < 0) al += 2 * 3.14159265358979323846;
                double u = cas_angle_unit == 1 ? 180 / 3.14159265358979323846 : 1;
                xa_head("Its greatest value: R cos(x-\xe6\x40)");
                W("", "R = \x05(" R0 ")" PW "2" OUT "+(" R1 ")" PW "2" OUT OUT " = " R2, pc[1], ps[1], R);
                W("", "tan \xe6\x40 = " R0 " \xb9 " R1, ps[1], pc[1]);
                T("Greatest when x=\xe6\x40, where cos(x-\xe6\x40)=1");
                W("", R0 " = " R1, c_sym(K), c_flt(al * u));
                xa_ans("Greatest sum= ", R);
                xa_ans(cas_angle_unit == 1 ? "in degrees, at " : "in radians, at ", eq_of(c_sym(K), c_flt(al * u)));
            }
        }
        cas_error = 0;
        return true;
    }
    xa_head(geo ? "Geometric: the same ratio each time" : "Arithmetic: the same difference");
    int64_t ps[] = { 2, 3, 5, 7 };
    cx ex[3], t2[3];
    bool pw = false;
    for(int i = 0; geo && !trig && i < 4 && !pw; i++) {
        pw = as_power(t[0], ps[i], &ex[0]) && as_power(t[1], ps[i], &ex[1]) && as_power(t[2], ps[i], &ex[2]);
        if(!pw) continue;
        cx P = c_int(ps[i]);
        for(int j = 0; j < 3; j++) t2[j] = c_raw(C_POW, (cx[]){ P, ex[j] }, 2);
        W("As powers of one number:", R0 ", " R1 ", " R2, t2[0], t2[1], t2[2]);
        W("", FR "u" "\xe5\xd2" DN "u" "\xe5\xd1" OUT " = " FR "u" "\xe5\xd3" DN "u" "\xe5\xd2" OUT ": subtract the powers", P);
        W("", R0 "-(" R1 ") = " R2 "-(" R0 ")", ex[1], ex[0], ex[2]);
        E = cas_expand(c_sub(c_sub(c_times(2, ex[1]), ex[0]), ex[2]));
    }
    if(!pw) {
        if(geo) {
            W("", FR "u" "\xe5\xd2" DN "u" "\xe5\xd1" OUT " = " FR "u" "\xe5\xd3" DN "u" "\xe5\xd2" OUT ", so u" "\xe5\xd2" PW "2" OUT " = u" "\xe5\xd1" " " TIMES " u" "\xe5\xd3", ZERO);
            W("", "(" R0 ")" PW "2" OUT " = (" R1 ")(" R2 ")", t[1], t[0], t[2]);
        }
        else {
            T("u\xe5\xd2-u\xe5\xd1=u\xe5\xd3-u\xe5\xd2");
            W("", "(" R1 ")-(" R0 ") = (" R2 ")-(" R1 ")", t[0], t[1], t[2]);
        }
    }
    if(trig) {
        /* tan = sin/cos, cos2 = 1-sin2: an equation in sin (or cos) */
        cx s = c_fn(F_SIN, c_sym(K)), c = c_fn(F_COS, c_sym(K)), S = c_sym(S_F0 + 1), q = 0;
        int which = 0;
        for(; which < 2 && !q; which++) {
            cx m = which ? s : c, o = which ? c : s;        /* m2 goes to 1-o2 */
            cx p = cas_expand(cas_simplify(cas_subst_expr(E, c_fn(F_TAN, c_sym(K)), c_div(s, c))));
            for(int k = 1; k <= 2; k++) p = cas_subst_expr(p, c_powi(m, 2 * k), c_powi(c_sub(ONE, c_powi(o, 2)), k));
            p = cas_expand(cas_subst_expr(p, o, S));
            if(!cas_error && c_free_of(p, K)) { q = neat(p, S_F0 + 1); break; }
            cas_error = 0;
        }
        if(!q) return no("Can't make one equation in\nsin or cos of it", 1);
        cx fnn = which ? c : s, rt[8];
        if(!c_free_of(t[2], K)) T("tan=sin\xb9" "cos: cos cancels");
        cas_work("So", eq_of(cas_subst(q, S_F0 + 1, fnn), ZERO));
        xa_ans("", eq_of(cas_subst(q, S_F0 + 1, fnn), ZERO));
        int nr = roots_of(q, S_F0 + 1, rt, 8), ok = 0;
        if(nr < 0) return no("Can't solve it exactly", 1);
        for(int i = 0; i < nr; i++) {
            bool in = fabs(val(rt[i])) <= 1 + 1e-12;
            W("", in ? R0 " = " R1 : R0 " = " R1 ": no, it is between -1 and 1", fnn, rt[i]);
            if(in) rt[ok++] = rt[i];
        }
        if(!ok) return no("No angle does this", 1);
        double u = cas_angle_unit == 1 ? 3.14159265358979323846 / 180 : 1;
        if(!given_v) {
            T("Give the angle in Letter= for the sums");
            for(int i = 0; i < ok; i++) xa_ans(i ? "or " : "", eq_of(fnn, rt[i]));
            return true;
        }
        double av = val(given_v), fv = which ? cos(av * u) : sin(av * u);
        bool match = false;
        for(int i = 0; i < ok; i++) if(fabs(fv - val(rt[i])) < 1e-6) match = true;
        if(!match) return no(cas_angle_unit == 1 ? "That angle does not solve it\n(degrees: SETTINGS)" : "That angle does not solve it\n(radians: SETTINGS)", 4);
        cx rad = cas_angle_unit == 1 ? simp_div(c_mul(given_v, c_sym(S_PI)), c_int(180)) : given_v;
        cx v[3];
        xa_head("The terms with that angle put in");
        for(int i = 0; i < 3; i++) { v[i] = simp_sub(t[i], K, rad); if(cas_error || !number(v[i])) return no("Check each field", 4); }
        W("", R0 " = " R1 ": " R2 ", " R3 ", " R4, c_sym(K), given_v, v[0], v[1], v[2]);
        return sums(v[0], v[1], geo, n);
    }
    cx q = neat(E, K);
    cas_work("So", eq_of(q, ZERO));
    if(!c_is(q, 0)) xa_ans("", eq_of(q, ZERO));
    ns = roots_of(q, K, sol, 8);
    if(ns < 1) return no_root(q, ns, 1);
    or_roots("", K, sol, ns);
    if(given_v) {
        bool match = false;
        for(int i = 0; i < ns; i++) if(fabs(val(sol[i]) - val(given_v)) < 1e-9) match = true;
        if(!match) return no("That value does not solve it", 4);
        sol[0] = given_v; ns = 1;
    }
    for(int i = 0; i < ns; i++) {
        cx v[3];
        char h[40];
        snprintf(h, sizeof h, ns > 1 ? "Value %d of the letter" : "The terms", i + 1);
        xa_head(h);
        for(int j = 0; j < 3; j++) v[j] = simp_sub(t[j], K, sol[i]);
        if(cas_error) return no("Check each field", 1);
        W("", R0 " = " R1 ": " R2 ", " R3 ", " R4, c_sym(K), sol[i], v[0], v[1], v[2]);
        xa_ans("", eq_of(c_sym(K), sol[i]));
        if(!number(v[0]) || !number(v[1]) || c_is(v[0], 0)) { T("Not a sequence"); continue; }
        if(!sums(v[0], v[1], geo, n)) return false;
    }
    if(geo && ns > 1) T("Converges: only the value with -1<r<1");
    return true;
}

/* u(n+1) = k u(n) - 5, u1 = 6, u3 = -1 (9MA0/02 Jun24 Q4) */
static bool t_recur(char const (*a)[200], uint8_t const *ch)
{
    int U = 20, N = 13, m = 2 + (ch[2] < 3 ? ch[2] : ch[2] - 3), tot = ch[2] >= 3;
    /* options: u2, u3, u4, u1+u2, u1+u2+u3, u1+..+u4 */
    cx u1 = rd(a[0], 0), f = u1 ? rd(a[1], 1) : 0, g = 0, u[6];
    if(!u1 || !f) return false;
    if(is_eq(f)) f = c_arg(f, 1);
    if(c_free_of(f, U)) return no("Next term: in U, e.g. KU-5\n(U: ALPHA and 1)", 1);
    if(a[3][0] && !(g = nd(a[3], 3))) return false;
    int skip[7] = { U, N }, slot[6], hi = 0;
    cx eq = 0;
    if(a[5][0]) {                           /* EDXFIX2: u1+2u2+u3=0 (9MA0/01 Oct21 Q3) */
        if(!(eq = terms_eq(a, 5, slot, &hi))) return false;
        for(int i = 1; i <= 5; i++) skip[i + 1] = slot[i];
        m = hi; tot = 0; g = ZERO;
    }
    int K = only_letter(c_list((cx[]){ u1, f, eq ? eq : ONE }, 3), skip, eq ? 7 : 2);
    if(K == -2) return no("One letter to find, not more", 1);
    if(K == -1 && eq) return no("No letter to find: leave this empty", 5);
    if(K == -1 && g) g = 0;
    u[1] = u1;
    xa_head("Each term from the one before");
    char l[12];
    cx S = u1;
    W("", "u\xe5\xd1 = " R0, u1);
    cx E = 0;
    for(int i = 2; i <= (g ? m : 4); i++) {
        cx fn = cas_subst(f, N, c_int(i - 1));
        u[i] = cas_expand(cas_subst(fn, U, u[i - 1]));
        if((cas_error || !u[i]) && !g && K >= 0 && i == 4) { cas_error = 0; break; }     /* EDXFIX2: (too long in the letter: u2 and u3 are there) */
        if(cas_error || !u[i]) return no("Check each field", 1);
        snprintf(l, sizeof l, "u\xe5%c = ", 0xd0 + i);
        char t[40];
        snprintf(t, sizeof t, "%s" R0 " = " R1, l);
        if(!g || i <= m) {
            if(K < 0) W("", t, cas_subst_raw(cas_subst_raw(f, N, c_int(i - 1)), U, u[i - 1]), u[i]);
            else if(number(u[i - 1])) { snprintf(t, sizeof t, "%s" R0, l); W("", t, u[i]); }      /* (k6-5 reads as k6) */
            else W("", t, cas_subst_raw(fn, U, u[i - 1]), u[i]);
        }
        S = cas_expand(c_add(S, u[i]));
        if(g && i == m && eq) {
            cx l_ = c_arg(eq, 0), r_ = c_arg(eq, 1), lr = l_, rr = r_;
            for(int j = 1; j <= m; j++) {
                lr = cas_subst_raw(lr, slot[j], u[j]); rr = cas_subst_raw(rr, slot[j], u[j]);
                l_ = cas_subst(l_, slot[j], u[j]); r_ = cas_subst(r_, slot[j], u[j]);
            }
            if(cas_error) return no("Check each field", 5);
            W("Put them in:", R0 " = " R1, lr, rr);
            E = cas_expand(c_sub(l_, r_));
            break;
        }
        if(g && i == m) { E = tot ? S : u[i]; break; }
        if(!g && i <= 4) { snprintf(t, sizeof t, "%s", l); xa_ans(t, u[i]); }
    }
    if(!g && K >= 0) T("Of order 2: u\xe5\xd3=u\xe5\xd1. Of order 3: u\xe5\xd4=u\xe5\xd1. Give that term u\xe5\xd1's value to find the letter");
    if(!g) return true;                     /* EDXFIX2: "(empty: just the terms)", in the letter too */
    bool again = !eq && !tot && m > 2 && !c_cmp(cas_simplify(g), cas_simplify(u1));       /* EDXFIX5: periodic (9MA0/01 Oct20 Q13) */
    if(again) T(m == 4 ? "It repeats every 3 terms (order 3): u\xe5\xd4 = u\xe5\xd1" : "It repeats every 2 terms (order 2): u\xe5\xd3 = u\xe5\xd1");
    if(eq) W("", R0 " = 0", E);
    else if(tot) W("Their sum:", R0 " = " R1, E, g); else W("", R0 " = " R1, E, g);
    xa_clear(cas_expand(c_sub(E, g)), K);
    cx q = neat(c_sub(E, g), K), r[8];
    cas_work("So", eq_of(q, ZERO));
    if(!c_is(q, 0)) xa_ans("", eq_of(q, ZERO));
    int n = roots_of(q, K, r, 8), k = 0;
    if(n < 1) return no_root(q, n, 3);
    or_roots("", K, r, n);
    int64_t whole;
    for(int i = 0; i < n; i++) if(ch[4] == 0 || (ch[4] == 3 ? c_integer(r[i], &whole) : ch[4] == 1 ? val(r[i]) > 0 : val(r[i]) < 0)) r[k++] = r[i];
    if(!k) return no(ch[4] == 3 ? "No whole number does it" : "No value with that sign", 4);
    if(k < n) W(ch[4] == 3 ? "It is a whole number:" : ch[4] == 1 ? "It is positive:" : "It is negative:", R0 " = " R1, c_sym(K), r[0]);
    for(int i = 0; i < k; i++) {
        xa_head("The terms and their sums");
        xa_ans("", eq_of(c_sym(K), r[i]));
        cx v[4], s = ZERO;
        char t[60];
        for(int j = 0; j < 4; j++) {
            v[j] = j ? simp_sub(cas_subst(cas_subst(f, N, c_int(j)), K, r[i]), U, v[j - 1]) : simp_sub(u1, K, r[i]);
            s = cas_simplify(c_add(s, v[j]));
            snprintf(t, sizeof t, "u\xe5%c = " R0 ", sum so far " R1, 0xd1 + j);
            W("", t, v[j], s);
            if(j == 1 || j == 2) { snprintf(t, sizeof t, "u\xe5%c = ", 0xd1 + j); xa_ans(t, v[j]); }       /* EDXFIX2: "find u3" once k is known */
            if(j == 2) xa_ans("u\xe5\xd1+u\xe5\xd2+u\xe5\xd3= ", s);
        }
        if(again && !c_cmp(v[0], v[1])) { T("Every term is the same: order 1, so not this value"); answer_text("(order 1: every term the same)"); }
    }
    return !cas_error;
}

//--- Logs in terms of a and b -------------------------------------------------------------------------------------

/* 9MA0/01 Jun23 Q6; an integral of logs from another's value: 9MA0/02 Jun22 Q5b */
static bool t_logs(char const (*a)[200])
{
    cx base = rd(a[0], 0), P = base ? rd(a[1], 1) : 0, Q = 0, E;
    if(!base || !P) return false;
    bool natural = c_type(base) == C_SYM && c_kind(base) == S_E;
    int64_t bn = 0;
    if(!natural && (!c_integer(base, &bn) || bn < 2)) return no("Base: a whole number, or e", 0);
    if(a[2][0] && !(Q = rd(a[2], 2))) return false;
    if(!(E = rd(a[3], 3))) return false;
    /* E = c P^m Q^n: m, n from values, c what is left */
    int syms[4], ns = 0;
    cx all = c_list((cx[]){ P, Q ? Q : ONE, E }, 3);
    for(int q = 0; q < S_PI; q++) if(!c_free_of(all, q)) { if(ns == 4) return no("Too many letters", 3); syms[ns++] = q; }
    if(!ns) return no("a= and b= need x in them", 1);
    static double const sm[7] = { 1.3, 2.7, 4.1, 5.9, 8.3, 11.7, 3.3 };
    double L[7][3];
    int k = 0;
    for(int i = 0; i < 7; i++) {
        double v[S_COUNT];
        for(int j = 0; j < S_COUNT; j++) v[j] = NAN;
        for(int j = 0; j < ns; j++) v[syms[j]] = sm[(i + 2 * j) % 7] + 0.17 * j;
        double p = cas_eval(P, v), q = Q ? cas_eval(Q, v) : 1, e = cas_eval(E, v);
        if(!(p > 0 && q > 0 && e > 0)) continue;
        L[k][0] = log(p); L[k][1] = log(q); L[k][2] = log(e);
        k++;
    }
    if(k < 4) return no("Logs need values above 0", 3);
    double m = 0, n = 0, a1 = L[1][0] - L[0][0], b1 = L[1][1] - L[0][1], c1 = L[1][2] - L[0][2], a2 = L[2][0] - L[0][0], b2 = L[2][1] - L[0][1], c2 = L[2][2] - L[0][2];
    if(Q) {
        double d = a1 * b2 - a2 * b1;
        if(fabs(d) < 1e-12) return no("a and b are the same log", 2);
        m = (c1 * b2 - c2 * b1) / d; n = (a1 * c2 - a2 * c1) / d;
    }
    else { if(fabs(a1) < 1e-12) return no("a= needs x in it", 1); m = c1 / a1; }
    cx mc = 0, nc = 0;
    for(int q = 1; q <= 12; q++) {
        if(!mc && fabs(m * q - round(m * q)) < 1e-9) mc = c_rat((int64_t)round(m * q), q);
        if(!nc && fabs(n * q - round(n * q)) < 1e-9) nc = c_rat((int64_t)round(n * q), q);
    }
    double lc = L[0][2] - m * L[0][0] - n * L[0][1];
    for(int i = 0; i < k; i++) if(fabs(L[i][2] - m * L[i][0] - n * L[i][1] - lc) > 1e-8) mc = 0;
    if(!mc || !nc) return no("It is not made of those logs", 3);
    double C = exp(lc);
    cx c = 0;
    for(int q = 1; q <= 1000 && !c; q++) if(fabs(C * q - round(C * q)) < 1e-9 * q) c = c_rat((int64_t)round(C * q), q);
    if(!c) return no("It is not made of those logs", 3);
    /* log c: whole or a fraction in that base, else left as a log */
    double lb = natural ? lc : lc / log((double)bn);
    cx lcx = 0;
    for(int q = 1; q <= 4 && !lcx; q++) if(fabs(lb * q - round(lb * q)) < 1e-9) lcx = c_rat((int64_t)round(lb * q), q);
    if(!lcx) lcx = c_div(c_fn(F_LN, c), natural ? ONE : c_fn(F_LN, base));
    char lg[20] = "ln";
    if(!natural) {
        char d[12];
        snprintf(d, sizeof d, "%d", (int)bn);
        strcpy(lg, "log");
        for(char *p = d; *p && strlen(lg) < 16; p++) { char s[3] = { (char)0xe5, (char)(0xd0 + *p - '0'), 0 }; strcat(lg, s); }
    }
    char t[100];
    cx A = c_sym(0), B = c_sym(1);
    xa_head("The laws of logs");
    /* the product, then its logs added, the powers in front */
    cx fs[3];
    int nf = 0;
    if(!c_is(c, 1)) fs[nf++] = c;
    if(!c_is(mc, 0)) fs[nf++] = c_pow(P, mc);
    if(!c_is(nc, 0)) fs[nf++] = c_pow(Q, nc);
    cx prod = nf > 1 ? c_raw(C_MUL, fs, nf) : nf ? fs[0] : ONE;
    if(c_cmp(prod, E)) { snprintf(t, sizeof t, "%s(" R0 ") = %s(" R1 ")", lg, lg); W("", t, E, prod); }
    if(nf > 1) {
        T("log of a product: add. Of a quotient: subtract");
        t[0] = 0;
        cx ref[3];
        int nr = 0;
        for(int i = 0; i < 3; i++) {
            cx pw = i == 0 ? ONE : i == 1 ? mc : nc, b = i == 0 ? c : i == 1 ? P : Q;
            if((i == 0 && c_is(c, 1)) || (i && c_is(pw, 0))) continue;
            bool neg = i && val(pw) < 0;
            if(neg) pw = c_neg(pw);
            snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s(\x06%c)", neg ? " - " : nr ? " + " : "= ", lg, '0' + nr);
            ref[nr++] = i ? c_pow(b, pw) : b;
        }
        cas_work_text("", t, ref, nr);
    }
    if(!c_is(mc, 0) && !c_is(mc, 1) && !c_is(mc, -1)) { snprintf(t, sizeof t, "%s(" R0 ") = " R1 "%s(" R2 ")", lg, lg); cx am = val(mc) < 0 ? c_neg(mc) : mc; W("A power comes in front:", t, c_pow(P, am), am, P); }
    else if(!c_is(nc, 0) && !c_is(nc, 1) && !c_is(nc, -1)) { snprintf(t, sizeof t, "%s(" R0 ") = " R1 "%s(" R2 ")", lg, lg); cx am = val(nc) < 0 ? c_neg(nc) : nc; W("A power comes in front:", t, c_pow(Q, am), am, Q); }
    if(!c_is(c, 1)) { snprintf(t, sizeof t, "%s(" R0 ") = " R1, lg); W("", t, c, lcx); }
    if(a[4][0]) {
        /* the integral of a from From to To is known: the integral of E */
        cx I = rd(a[4], 4), lo = a[5][0] ? nd(a[5], 5) : 0, hi = a[6][0] ? nd(a[6], 6) : 0;
        if(why) return false;
        if(!c_is(nc, 0)) return no("Only for one known integral:\nleave b= empty", 2);
        if(!lo || !hi) return no("Fill in From and To", lo ? 6 : 5);
        cx w = cas_simplify(c_sub(hi, lo)), r = cas_simplify(c_add(c_mul(lcx, w), c_mul(mc, I)));
        if(strchr(a[4], '.')) { r = cas_to_decimal(r); I = cas_to_decimal(I); }
        xa_ans("Inside: ", c_add(c_mul(mc, A), lcx));
        xa_head("Integrate each part from the known one");
        if(!c_is(lcx, 0)) W("A number:", "\xe6\xbb" R0 " dx = " R0 TIMES "(" R1 "-" R2 ") = " R3, lcx, hi, lo, cas_simplify(c_mul(lcx, w)));
        W("", c_is(mc, 1) ? "Total = " R1 " + " R2 " = " R3 : c_is(lcx, 0) ? "= " R0 TIMES R1 " = " R3 : "Total = " R0 TIMES R1 " + " R2 " = " R3, mc, I, cas_simplify(c_mul(lcx, w)), r);
        xa_ans("Integral= ", r);
        return true;
    }
    cx r = c_add(c_add(c_mul(mc, A), c_mul(nc, B)), lcx);
    cas_work("So", r);
    xa_ans("= ", r);
    return !cas_error;
}

//--- Proofs -------------------------------------------------------------------------------------------------------------

enum { P_PQ, P_N2, P_AP, P_GP, P_PAIRS, P_INEQ, P_MEET };
static void sayl(char const *const *l) { for(; *l; l++) cas_work_text("", *l, NULL, 0); }
/* what the shared Proof (x_paper2.h) has not: a converse, the sums' formulas, no whole-number solutions, an inequality from
   another, a common point */
static bool t_proof(char const (*a)[200], uint8_t const *ch)
{
    static char const *const pq[] = { "Assume the opposite: pq is even, but p and q are both odd.", "Let p=2m+1 and q=2n+1 (m, n whole numbers).",
        "pq = (2m+1)(2n+1) = 4mn+2m+2n+1", "= 2(2mn+m+n)+1, which is odd.", "But pq is even: a contradiction.", "So at least one of p and q is even.", NULL };
    static char const *const n2[] = { "Assume the opposite: n" SQ " is even, but n is odd.", "Let n=2k+1 (k a whole number).", "n" SQ " = (2k+1)" SQ " = 4k" SQ "+4k+1",
        "= 2(2k" SQ "+2k)+1, which is odd.", "But n" SQ " is even: a contradiction.", "So n is even.", NULL };
    static char const *const ap[] = { "S = a + (a+d) + ... + (a+(n-1)d)", "Backwards: S = (a+(n-1)d) + (a+(n-2)d) + ... + a", "Add the two, term by term: each pair makes 2a+(n-1)d",
        "There are n pairs: 2S = n(2a+(n-1)d)", "So S = " FR "n" DN "2" OUT "(2a+(n-1)d)", NULL };
    static char const *const gp[] = { "S = a + ar + ar" SQ " + ... + ar" PW "n-1" OUT, "Times r: rS = ar + ar" SQ " + ... + ar" PW "n" OUT, "Subtract: S - rS = a - ar" PW "n" OUT " (the rest cancel)",
        "S(1-r) = a(1-r" PW "n" OUT ")", "So S = " FR "a(1-r" PW "n" OUT ")" DN "1-r" OUT ", r " NE " 1", NULL };
    static char const *const *const card[] = { pq, n2, ap, gp };
    int k = ch[0];
    if(k <= P_GP) {
        xa_head(k <= P_N2 ? "Proof by contradiction" : "Proof: write the sum twice");
        sayl(card[k]);
        answer_text("Copy the proof below:");
        return true;
    }
    if(k == P_INEQ) {
        if(!a[1][0] || !a[2][0]) return no("Fill in both inequalities", a[1][0] ? 2 : 1);
        cx l = rd(a[1], 1), r = l ? rd(a[2], 2) : 0;
        if(!l || !r) return false;
        if(c_type(l) != C_REL || is_eq(l) || c_type(r) != C_REL || is_eq(r)) return no("Type both with < or >", is_eq(l) || c_type(l) != C_REL ? 1 : 2);
        xa_head("From what is given to what to show");
        double w;
        int ok = cas_showthat(l, r, S_X, &w);
        if(ok < 1) return no("Can't get from one to the other", 2);
        answer_text(ok == 3 ? cas_shown_if : "Shown");
        return true;
    }
    if(k == P_MEET) {
        /* both curves' y at that x, the same (9MA0/01 Jun22 Q11a) */
        if(!a[1][0] || !a[2][0] || !a[3][0]) return no("Fill in both curves and x", !a[1][0] ? 1 : !a[2][0] ? 2 : 3);
        cx f = rd(a[1], 1), g = f ? rd(a[2], 2) : 0, x = g ? nd(a[3], 3) : 0;
        if(!f || !g || !x) return false;
        if(is_eq(f)) f = c_arg(f, 1);
        if(is_eq(g)) g = c_arg(g, 1);
        int v = S_X;
        if(!number(x)) return no("x: a number", 3);
        if(only_letter(f, &v, 1) != -1 || only_letter(g, &v, 1) != -1) return no("Curves: y= in x only", only_letter(f, &v, 1) != -1 ? 1 : 2);
        cx p = simp_sub(f, v, x), q = simp_sub(g, v, x);
        if(cas_error || !number(p) || !number(q)) return no("A curve has no value there", 3);
        xa_head("Put x into each curve");
        W("Curve 1:", "y = " R0 " = " R1, cas_subst_raw(f, v, x), p);
        W("Curve 2:", "y = " R0 " = " R1, cas_subst_raw(g, v, x), q);
        if(fabs(val(p) - val(q)) > 1e-9 * (1 + fabs(val(p)))) { T("Different y values: they do not meet there"); answer_text("They do not meet there"); return true; }
        W("", "The same y at x = " R0 ", so the curves meet at (" R0 ", " R1 ")", x, p);
        xa_ans("They meet at ", c_list((cx[]){ x, p }, 2));
        return true;
    }
    /* (3x+2y)(2x-5y)=28 has no positive whole-number solutions (9MA0/01 Jun24 Q15ii): every pair of factors */
    if(!a[1][0] || !a[3][0]) return no("Fill in the left side and\nthe number", !a[1][0] ? 1 : 3);
    cx p = rd(a[1], 1), q = p && a[2][0] ? rd(a[2], 2) : 0, N = nd(a[3], 3);
    int64_t n;
    if(!p || (a[2][0] && !q) || !N) return false;
    if(!q) {                                /* EDXFIX5: 4p\xe5\xc2-q\xe5\xc2=25 (9MA0/01 Oct20 Q16): factorised here */
        q = cas_factor_letters(p);
        if(!q || c_type(q) != C_MUL || c_n(q) != 2 || !cas_has_letter(c_arg(q, 0))) return no("Not two brackets: factorise it\nas (3x+2Y)(2x-5Y)", 1);
        xa_head("Factorise the left side");
        cas_work("", eq_of(p, q));
        p = c_arg(q, 0); q = c_arg(q, 1);
    }
    if(!c_integer(N, &n) || n < 1 || n > 200) return no("The number: 1 to 200", 3);
    int v[2], nv = 0;
    cx all = c_list((cx[]){ p, q }, 2);
    for(int s = 0; s < S_PI; s++) if(!c_free_of(all, s)) { if(nv == 2) return no("Two letters in the brackets", 1); v[nv++] = s; }
    if(nv != 2) return no("Two letters in the brackets", 1);
    if(v[1] == S_X) { v[1] = v[0]; v[0] = S_X; }
    double m[2][3];
    for(int i = 0; i < 2; i++) {
        cx e = cas_expand(i ? q : p), c[2], d[2];
        if(cas_poly(e, v[0], c, 1) < 0 || cas_poly(c[0], v[1], d, 1) < 0) return no("Each bracket: like 3x+2Y", 1 + i);
        m[i][0] = cas_poly(e, v[0], c, 1) == 1 ? val(c[1]) : 0;
        m[i][1] = cas_poly(c[0], v[1], d, 1) == 1 ? val(d[1]) : 0;
        m[i][2] = val(d[0]);
        for(int j = 0; j < 3; j++) if(!isfinite(m[i][j]) || m[i][j] != floor(m[i][j])) return no("Each bracket: like 3x+2Y", 1 + i);
    }
    double det = m[0][0] * m[1][1] - m[0][1] * m[1][0];
    if(det == 0) return no("The brackets are parallel", 1);
    bool pos = m[0][0] >= 0 && m[0][1] >= 0 && m[0][2] >= 0, pos2 = m[1][0] >= 0 && m[1][1] >= 0 && m[1][2] >= 0;
    xa_head("Assume there are, and try every pair");
    T("Assume positive whole numbers do make it true.");
    if(!pos && !pos2) return no("One bracket must be a sum\n(positive), like 3x+2Y", 1);
    W("", pos ? "(" R0 ") is positive, so (" R1 ") is positive too." : "(" R1 ") is positive, so (" R0 ") is positive too.", p, q);
    W("Both are factors of", R0, N);
    int nsol = 0;
    for(int64_t f = n; f >= 1; f--) {
        if(n % f) continue;
        double A = (double)f - m[0][2], B = (double)(n / f) - m[1][2];
        cx x = c_rat((int64_t)(A * m[1][1] - B * m[0][1]), (int64_t)det), y = c_rat((int64_t)(m[0][0] * B - m[1][0] * A), (int64_t)det);
        int64_t w;
        bool whole = c_integer(x, &w) && c_integer(y, &w), good = whole && val(x) > 0 && val(y) > 0;
        nsol += good;
        W("", R0 " = " R1 ", " R2 " = " R3 ":", p, c_int(f), q, c_int(n / f));
        W("", good ? R0 " = " R1 ", " R2 " = " R3 ": they do work" : whole ? R0 " = " R1 ", " R2 " = " R3 ": not both positive" : R0 " = " R1 ", " R2 " = " R3 ": not whole numbers", c_sym(v[0]), x, c_sym(v[1]), y);
    }
    if(nsol) { answer_text("There are such numbers:"); answer_text("the statement is false"); return true; }
    T("No pair works: a contradiction.");
    T("So there are no such positive whole numbers.");
    answer_text("No pair works, so proved");
    return true;
}

//--- The door ------------------------------------------------------------------------------------------------------------

static char const *xa_field_name(int t, int i, uint8_t const *ch)
{
    if(t == XA_PROOF && i >= 1 && i <= 3 && ch[0] == P_INEQ) return i == 1 ? "Given: " : i == 2 ? "Show: " : NULL;
    if(t == XA_PROOF && i >= 1 && i <= 3 && ch[0] == P_MEET) return i == 1 ? "Curve 1 y=" : i == 2 ? "Curve 2 y=" : "x=";
    return NULL;
}
static bool xa_solve(char const (*a)[200], uint8_t const *ch, int t)
{
    why = NULL;
    bad = -1;
    refused = false;
    xa_first = true;
    bool ok = false, paren = cas_show_paren;
    cas_show_paren = true;
    switch(t) {
    case XA_IMAGE: ok = t_image(a); break;
    case XA_FUNC: ok = t_func(a, ch); break;
    case XA_FIT: ok = t_fit(a, ch); break;
    case XA_CROSS: ok = t_cross(a, ch); break;
    case XA_TERMS: ok = t_terms(a, ch); break;
    case XA_RECUR: ok = t_recur(a, ch); break;
    case XA_LOGS: ok = t_logs(a); break;
    case XA_PROOF: ok = t_proof(a, ch); break;
    }
    cas_show_paren = paren;
    cas_slot_name[0] = "f(x)";
    if(ok && cas_error) { ok = false; why = NULL; }
    if(refused) return false;
    if(!ok) return fail(why && !strncmp(why, "Fill in", 7) ? "Missing Value" : "Math ERROR", why ? why : cas_error == CAS_MEMORY ? "Too large to work on" : "Check each field", bad);
    take();
    return true;
}
xa_calls_t const xa_calls = { xa_solve, xa_lead, xa_field_name, xa_clear };
