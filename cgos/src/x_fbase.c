/* What the question types of A-level and Further Maths both work with, beside x_solve.c's own (x_fbase.h): exact steps
   (sm ...), a row of text and maths (fw, fa), a typed list */
#include "x_fbase.h"
#include "eval.h"
#include "letters.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shortcall.h"

cx sm(cx e) { return e && !cas_error ? cas_simplify(e) : 0; }
__attribute__((noinline)) cx sm_div(cx a, cx b) { return sm(c_div(a, b)); }      /* (a call each: shorter where they are used) */
__attribute__((noinline)) cx sm_ex(cx e) { return sm(cas_expand(e)); }
__attribute__((noinline)) cx sm_mul(cx a, cx b) { return sm(c_mul(a, b)); }
__attribute__((noinline)) cx sm_less(cx a, cx b) { return sm(c_sub(a, b)); }
__attribute__((noinline)) cx sm_add(cx a, cx b) { return sm(c_add(a, b)); }
__attribute__((noinline)) cx sm_neg(cx a) { return sm(c_neg(a)); }
__attribute__((noinline)) cx sm_at(cx a, int s, cx v) { return sm(cas_subst(a, s, v)); }
cx Ii(void) { return c_sym(S_I); }
cx Pi(void) { return c_sym(S_PI); }

/* a Working row: text with x_solve's marks; the refs are the values */
void vlog(char const *t, va_list ap)
{
    cx r[10];
    int n = 0;
    for(char const *p = t; *p; p++) if(*p == 6 && p[1]) { int k = p[1] - '0' + 1; if(k > n) n = k; }
    for(int i = 0; i < n && i < 10; i++) r[i] = (cx)va_arg(ap, int);
    cas_work_reset();
    cas_work_text("", t, r, n);
}
void fw(char const *t, ...)
{
    if(cas_error) return;
    va_list ap;
    va_start(ap, t);
    vlog(t, ap);
    va_end(ap);
    take();
}
/* a row of text and maths built the same way, as an answer after label l; same: in the Working too */
void fa(char const *l, char const *t, ...)
{
    if(cas_error) return;
    va_list ap;
    va_start(ap, t);
    vlog(t, ap);
    va_end(ap);
    expr_t *e = m2_new(NULL, 0, false), *r = text_row(l);
    if(e && r) {
        bool low = cas_show_lower;
        cas_show_lower = true;
        cas_work_row_expr(0, e);
        cas_show_lower = low;
        cursor_t c = { r, r->n };
        m2_insert_expr(&c, e);
        S->shown(NULL, r);
        r = NULL;
    }
    m2_free(e);
    m2_free(r);
    cas_work_reset();
}
void fl(char const *t) { line(t, false); }
/* a decimal as the answers give it */
char const *dtx(double v) { static char b[8][32]; static int k; k = (k + 1) & 7; num(v, 10, b[k], sizeof b[k]); return b[k]; }

int64_t gcd64(int64_t a, int64_t b) { if(a < 0) a = -a; if(b < 0) b = -b; while(b) { int64_t t = a % b; a = b; b = t; } return a ? a : 1; }
/* the typed text with X (ALPHA) as x; complex: a typed letter I is i, Conjg(z) the letter W (Conjg(w): V),
   Arg( read as ln( (one_locus) */
cx fparse(char const *s, int f, bool *ok, bool complex)
{
    static char const *const fr[6] = { "Conjg(Z)", "Conjg(x)", "Conjg(X)", "Conjg(W)", "Arg(", "Abs(" }, *const to[6] = { "(W)", "(W)", "(W)", "(V)", "ln(", "abs(" };
    char b[240];
    int n = 0;
    for(char const *p = s; complex && *p && n < 230; ) {
        int k = 0;
        while(k < 6 && strncmp(p, fr[k], strlen(fr[k]))) k++;
        if(k < 6) { n += snprintf(b + n, sizeof b - n, "%s", to[k]); p += strlen(fr[k]); }
        else b[n++] = *p++;
    }
    b[n] = 0;
    char d[240];                            /* R2^R printed for R times 2^R: a letter, then a number */
    char const *q = complex ? b : s;
    int m = 0;
    for(char const *p = q; *p && m < 236; p++) {
        d[m++] = *p;
        if(((*p >= 'A' && *p <= 'Z') || *p == 'x') && p[1] >= '0' && p[1] <= '9' && (p == q || !((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= 'A' && p[-1] <= 'Z') || (p[-1] & 0x80)))) d[m++] = '*';
        else if(*p == ')' && p[1] >= '0' && p[1] <= '9') d[m++] = '*';
    }
    d[m] = 0;
    cx e = parse(strlen(q) < 118 ? d : q, f, ok);
    if(!*ok) return 0;
    e = cas_subst(e, 23, c_sym(S_X));
    if(complex) e = cas_subst(e, 8, Ii());
    if(cas_error) *ok = fail("Syntax ERROR", "Check each field", f);
    return e;
}
/* the first letter of e that is not one of the working ones (not x, y, z); -1: none. skip: one more left out */
int fletter(cx e, int skip)
{
    for(int s = 0; s < 26; s++) if(s != 23 && s != SY && s != SZ && s != skip && !c_free_of(e, s)) return s;
    return -1;
}
/* the polynomial e in s with whole-number coefficients and a positive lead (letters: as it is) */
cx whole_poly(cx e, int s)
{
    cx c[13];
    e = cas_expand(e);
    int n = cas_poly(e, s, c, 12);
    int64_t g = 1, h = 0, p, q;
    if(n < 1 || cas_error) { cas_error = 0; return e; }
    for(int k = 0; k <= n; k++) {
        if(c_is(c[k], 0)) continue;
        if(!c_rational(c[k], &p, &q)) return e;
        g = g / gcd64(g, q) * q;
        h = h ? gcd64(h, p) : p;
    }
    for(int k = 0; k <= n && g > 1; k++) if(c_rational(c[k], &p, &q) && p) h = gcd64(h, p * (g / q));
    if(g > 100000000) return e;
    if(c_float(c[n]) < 0) h = h < 0 ? h : -h; else h = h < 0 ? -h : h;
    return h ? cas_expand(c_mul(e, c_rat(g, h))) : e;
}
double fval(cx e) { return ev_at(e, -1, 0, -1, 0); }
/* th as a fraction of pi when it is one (bottoms to 24), else its decimal */
cx fangle(double th)
{
    for(int q = 1; q <= 24; q++) {
        double k = th * q / M_PI;
        if(fabs(k - round(k)) < 1e-9) return c_mul(c_rat((int64_t)llround(k), q), Pi());
    }
    return c_flt(th);
}

/* e = 0 for s when it is linear in s; 0: it isn't */
cx lin1(cx e, int s)
{
    cx q = e ? cas_diff(e, s) : 0;
    if(!q || cas_error || c_is(q, 0) || !c_free_of(q, s)) { cas_error = 0; return 0; }
    return sm_div(c_neg(cas_subst(e, s, c_int(0))), q);
}

char const *sub_n(int k) { static char b[4][14]; static int j; j = (j + 1) & 3; char d[8]; snprintf(d, sizeof d, "%d", k); int n = 0; for(char *p = d; *p; p++) { b[j][n++] = (char)0xe5; b[j][n++] = (char)(0xd0 + *p - '0'); } b[j][n] = 0; return b[j]; }
/* a whole number as text, a minus in front in Casio's sign */
char const *itx(int64_t v)
{
    static char b[8][24];
    static int k;
    k = (k + 1) & 7;
    char d[24];
    int n = 0, m = 0;
    uint64_t u = v < 0 ? (uint64_t)-v : (uint64_t)v;
    do d[n++] = (char)('0' + u % 10); while(u /= 10);
    if(v < 0) b[k][m++] = '\x87';
    while(n) b[k][m++] = d[--n];
    b[k][m] = 0;
    return b[k];
}
void flf(char const *f, ...)
{
    char t[260];
    va_list ap;
    va_start(ap, f);
    vsnprintf(t, sizeof t, f, ap);
    va_end(ap);
    line(t, false);
}
int64_t gcd_(int64_t a, int64_t b) { if(a < 0) a = -a; if(b < 0) b = -b; while(b) { int64_t t = a % b; a = b; b = t; } return a; }
/* a letter as the question writes it */
void fm_sym_name(int s, char *o) { if(s < 26) { o[0] = (char)(s == 23 ? 'x' : 'a' + s); o[1] = 0; } else strcpy(o, s == S_THETA ? THETA : s == S_X ? "x" : s == S_R ? "r" : "?"); }
/* two equations = 0, linear in s1 and s2 (s2 -1: one letter that fits both) */
bool lin_solve(cx e1, cx e2, int s1, int s2, cx *v1, cx *v2)
{
    cx a1 = cas_diff(e1, s1), a2 = cas_diff(e2, s1);
    if(s2 < 0) {
        cx e = !c_is(a1, 0) ? e1 : e2, q = !c_is(a1, 0) ? a1 : a2;
        if(!c_free_of(q, s1) || c_is(q, 0)) return false;
        *v1 = sm_div(c_neg(cas_subst(e, s1, c_int(0))), q);
        return *v1 && c_is(sm_ex(cas_subst(e1, s1, *v1)), 0) && c_is(sm_ex(cas_subst(e2, s1, *v1)), 0);
    }
    cx b1 = cas_diff(e1, s2), b2 = cas_diff(e2, s2);
    cx c1 = c_neg(cas_subst(cas_subst(e1, s1, c_int(0)), s2, c_int(0))), c2 = c_neg(cas_subst(cas_subst(e2, s1, c_int(0)), s2, c_int(0)));
    cx d = sm_ex(c_sub(c_mul(a1, b2), c_mul(a2, b1)));
    if(!d || c_is(d, 0) || !c_free_of(d, s1) || !c_free_of(d, s2)) return false;
    *v1 = sm_div(cas_expand(c_sub(c_mul(c1, b2), c_mul(c2, b1))), d);
    *v2 = sm_div(cas_expand(c_sub(c_mul(a1, c2), c_mul(a2, c1))), d);
    return *v1 && *v2;
}

double *fs_mem;
/* a list typed with commas: its values into o */
bool fs_list(char const *s, int f, fl_t *o, double *mem)
{
    char b[64];
    int dep = 0, k = 0;
    size_t L = strlen(s);
    o->x = mem; o->n = 0;
    /* one pair of brackets round it all */
    if(L > 1 && (s[0] == '(' || s[0] == '{') && strchr(s, ',')) {
        int d = 0; size_t i = 0;
        for(; i < L; i++) { if(strchr("({", s[i])) d++; else if(strchr(")}", s[i])) d--; if(!d) break; }
        if(i >= L - 1) { s++; L -= 2; if(d) L++; }
    }
    for(size_t i = 0; i <= L; i++) {
        char c = i < L ? s[i] : ',';
        if(c == '(') dep++;
        if(c == ')') dep--;
        if((c == ',' && dep <= 0) || i == L) {
            b[k] = 0; k = 0;
            if(!b[0]) { if(i == L) break; continue; }
            if(o->n >= FSN) return fail("Range ERROR", "At most 60 values", f);
            if(!value_of(b, &o->x[o->n], f, "Values: commas between them")) return false;
            o->n++;
        }
        else if(k < 62) b[k++] = c;
    }
    return o->n > 0 || fail("Missing Value", "Values: commas between them", f);
}
/* field i's number when it has one; *has says so */
bool fs_num(A, int i, double *v, bool *has)
{
    *has = a[i][0] != 0;
    *v = NAN;
    return !*has || value_of(a[i], v, i, "A number");
}
bool fs_n(A, int i, double *n)
{
    if(!value_of(a[i], n, i, "A whole number")) return false;
    return (*n >= 1 && *n == floor(*n)) || fail("Range ERROR", "A whole number", i);
}
/* comma-separated expressions into o (letters allowed); the count, 0: the error is set */
int fs_cxs(char const *s, int f, cx *o, int max)
{
    char b[200];
    int n = 0, dep = 0, k = 0;
    size_t L = strlen(s);
    bool ok = true;
    for(size_t i = 0; i <= L; i++) {
        char c = i < L ? s[i] : ',';
        if(c == '(') dep++;
        if(c == ')') dep--;
        if((c == ',' && dep <= 0) || i == L) {
            b[k] = 0; k = 0;
            if(!b[0]) continue;
            if(n >= max) { fail("Range ERROR", "Too many values", f); return 0; }
            o[n] = parse(b, f, &ok);
            if(!ok) return 0;
            n++;
        }
        else if(k < 198) b[k++] = c;
    }
    if(!n) fail("Missing Value", "Values: commas between them", f);
    return n;
}

/* log_a b is irrational: a^p = b^q can't be (the Proof form's last standard proof) */
bool log_irr(A)
{
    int64_t g[2] = { 0, 0 }, r = 0;         /* the number, the base */
    char const *s = strrchr(a[0], '(');
    s = s ? s + 1 : a[0];
    for(int i = 1; i >= 0; i--) { while(*s >= '0' && *s <= '9' && g[i] < 10000000) g[i] = g[i] * 10 + *s++ - '0'; if(*s != (i ? ',' : ')') && *s) g[0] = 0; if(*s) s++; }
    if(g[0] < 2 || g[1] < 2 || g[0] > 1000000 || g[1] > 1000000) return fail("Syntax ERROR", "Expression: the log, with\nwhole numbers: log(2,3)", 0);
    int64_t b = g[0], c = g[1];
    char l[40];
    snprintf(l, sizeof l, "log%s(%s)", sub_n((int)c), itx(b));
    /* a^p = b^q for some p, q: the powers of every prime in proportion */
    int64_t x = b, y = c, p0 = 0, q0 = 0;
    bool rat = true;
    for(int64_t d = 2; d <= 1000000 && (x > 1 || y > 1); d++) {
        int64_t m = 0, n = 0;
        while(x % d == 0) { x /= d; m++; }
        while(y % d == 0) { y /= d; n++; }
        if(!m && !n) continue;
        if(!m || !n) { rat = false; if(!r) r = m ? d : -d; }
        else if(!q0) { p0 = m; q0 = n; }
        else if(m * q0 != n * p0) rat = false;
    }
    if(rat) {
        int64_t k = gcd_(p0, q0);
        head("Is it rational?");
        flf("%s = %s\xb9%s, because %s and %s are powers of one number: rational", l, itx(p0 / k), itx(q0 / k), itx(b), itx(c));
        answer_text(plab("Not true: rational"));
        return true;
    }
    head("Proof by contradiction");
    flf("Assume the opposite: %s is rational", l);
    flf("Then %s = p\xb9q, p and q positive whole numbers (it is more than 0)", l);
    fw("So " R0 "\x04p\xb9q\x03 = " R1, c_int(c), c_int(b));
    fw("To the power q: " R0 "\x04p\x03 = " R1 "\x04q\x03", c_int(c), c_int(b));
    if(r) {
        int64_t d = r < 0 ? -r : r, w = r < 0 ? c : b, o = r < 0 ? b : c;
        if(d == 2) flf("The side with %s is even, the side with %s is odd", itx(w), itx(o));
        else flf("%s divides the side with %s, but it is prime and doesn't divide %s, so it can't divide the other side", itx(d), itx(w), itx(o));
    }
    else fl("The same primes, but not in the same proportions: they can't be equal (a number is a product of primes in one way only)");
    fl("They can't be equal: a contradiction");
    flf("So %s is irrational", l);
    answer_text(plab("Proved"));
    return !cas_error;
}
