/* V200FMOPTS: the Further Maths options, second part (see x_fmopts.h): whole numbers (Euclid, congruences, powers mod n,
   bases, divisibility), counting, Taylor and Leibnitz, the t = tan(x/2) substitution, differential equations by a
   substitution, Cayley-Hamilton, the transformation w = f(z). */

//--- Whole numbers -------------------------------------------------------------------------

static bool whole_of(A, int f, int64_t *v)
{
    double d;
    if(!value_of(a[f], &d, f, "A whole number")) return false;
    if(d != floor(d) || fabs(d) > 1e15) return fail("Range ERROR", "A whole number", f);
    *v = (int64_t)d;
    return true;
}
static void anf(char const *l, char const *f, ...)
{
    char t[260];
    int n = snprintf(t, sizeof t, "%s", l);
    va_list ap;
    va_start(ap, f);
    vsnprintf(t + n, sizeof t - n, f, ap);
    va_end(ap);
    answer_text(t);
}
#define EQV " \xe6\xb2 "                    /* congruent to */
/* Euclid's divisions of a by b (positive), then g = pa + qb back up them; lines: written out */
static int64_t euclid(int64_t a, int64_t b, int64_t *p, int64_t *q, bool lines)
{
    int64_t A0[48], Q[48], r = 0;
    int n = 0;
    int64_t x = a, y = b;
    while(y && n < 48) {
        A0[n] = x; Q[n] = x / y; r = x % y;
        if(lines) flf("%s = %s\xa9%s + %s", itx(x), itx(Q[n]), itx(y), itx(r));
        n++; x = y; y = r;
    }
    int64_t g = x;
    /* g = A0[n-2] - Q[n-2] A0[n-1], then each remainder put in for */
    if(n < 2) { *p = 0; *q = 1; if(lines) flf("The last remainder that is not 0 (here %s itself) is the highest common factor", itx(b)); return g; }
    if(lines) { flf("The last remainder that is not 0: %s", itx(g)); next_part(); head("Back through the lines"); }
    int64_t s = 1, t = -Q[n - 2];
    if(lines) flf("%s = %s - %s\xa9%s", itx(g), itx(A0[n - 2]), itx(Q[n - 2]), itx(A0[n - 1]));
    for(int i = n - 3; i >= 0; i--) {       /* A0[i+2] = A0[i] - Q[i] A0[i+1] */
        int64_t s2 = t, t2 = s - Q[i] * t;
        s = s2; t = t2;
        if(lines) flf("= %s\xa9%s %s %s\xa9%s", itx(s), itx(A0[i]), t < 0 ? "-" : "+", itx(t < 0 ? -t : t), itx(A0[i + 1]));
    }
    *p = s; *q = t;
    return g;
}
static int64_t mod_(int64_t a, int64_t n) { a %= n; return a < 0 ? a + n : a; }
static int64_t mulm(int64_t a, int64_t b, int64_t n) { int64_t r = 0; a = mod_(a, n); b = mod_(b, n); if(n < 2000000000) return a * b % n; for(; b; b >>= 1) { if(b & 1) r = (r + a) % n; a = a * 2 % n; } return r; }
static int64_t powm(int64_t a, int64_t k, int64_t n) { int64_t r = 1 % n; a = mod_(a, n); for(; k; k >>= 1) { if(k & 1) r = mulm(r, a, n); a = mulm(a, a, n); } return r; }
static bool prime_(int64_t n) { if(n < 2) return false; for(int64_t i = 2; i * i <= n && i < 2000000; i++) if(n % i == 0) return false; return true; }

/* 0 a, 1 b, 2 c of ax+by=c */
static bool t_fhcf(A)
{
    bool ok = true;
    cx ea = fparse(a[0], 0, &ok, false), eb = fparse(a[1], 1, &ok, false);
    if(!ok) return false;
    int l = fletter(ea, -1);
    if(l < 0) l = fletter(eb, -1);
    if(l < 0 && (!c_free_of(ea, S_X) || !c_free_of(eb, S_X))) l = S_X;
    if(l >= 0) {                            /* 7n+4 and 5n+3: a combination without n */
        cx p[4], q[4], k1, k2;
        int64_t c;
        int dp = cas_poly(cas_expand(ea), l, p, 3), dq = cas_poly(cas_expand(eb), l, q, 3);
        if(cas_error || dq != 1 || dp < 1) { cas_error = 0; return fail("Math ERROR", "Both with N: 7N+4 and 5N+3\n(b: aN+b)", 1); }
        cx K;
        if(dp == 1) {
            int64_t u, v;
            if(!c_integer(p[1], &u) || !c_integer(q[1], &v)) return fail("Range ERROR", "Whole numbers in front of N", 0);
            int64_t g = gcd_(u, v);
            k1 = c_int(v / g); k2 = c_int(u / g);
            K = sm(cas_expand(c_sub(c_mul(k1, ea), c_mul(k2, eb))));
            head("Take away multiples of them");
            fw(R0 "(" R1 ") - " R2 "(" R3 ") = " R4, k1, ea, k2, eb, K);
        }
        else {
            cx dv = cas_polydiv(cas_expand(c_mul(ea, c_powi(q[1], dp))), eb, l);
            if(!dv || cas_error || c_type(dv) != C_LIST) return fail("Math ERROR", NULL, 0);
            K = c_arg(dv, 1);
            head("Take away a multiple");
            if(!c_is(q[1], 1)) fw(R0 "(" R1 ") - (" R2 ")(" R3 ") = " R4, c_powi(q[1], dp), ea, eb, c_arg(dv, 0), K);
            else fw(R0 " - (" R1 ")(" R2 ") = " R3, ea, eb, c_arg(dv, 0), K);
        }
        if(!c_integer(K, &c) || !c) return fail("Math ERROR", "No whole number is left over", 0);
        if(c < 0) c = -c;
        flf("A number that divides both divides this too, so it divides %s", itx(c));
        bool one = true;
        int64_t big = 1;
        char res[200] = "";
        int n = 0;
        for(int64_t i = 0; i < c && c < 5000; i++) {
            int64_t x, y;
            if(!c_integer(sm(cas_subst(ea, l, c_int(i))), &x) || !c_integer(sm(cas_subst(eb, l, c_int(i))), &y)) break;
            int64_t g = gcd_(gcd_(x, y), c);
            if(g > 1) { one = false; if(g > big) big = g; if(n < 160) n += snprintf(res + n, sizeof res - n, "%s%s (hcf %s)", n ? ", " : "", itx(i), itx(g)); }
        }
        char nm[2] = { (char)(l == S_X ? 'x' : 'a' + l), 0 };
        if(one) { flf("The highest common factor is 1 for every %s", nm); answer_text(plab("HCF=1")); }
        else { flf("Tried with %s = 0 to %s (then it repeats): the hcf is 1 except for %s" EQV "%s (mod %s)", nm, itx(c - 1), nm, res, itx(c)); anf(plab(""), "HCF=1 unless %s" EQV "%s", nm, res); anf("", "(mod %s)", itx(c)); }
        return true;
    }
    int64_t x, y, p, q;
    if(!whole_of(a, 0, &x) || !whole_of(a, 1, &y)) return false;
    if(!x || !y) return fail("Range ERROR", "Not 0", x ? 1 : 0);
    int sx = x < 0 ? -1 : 1, sy = y < 0 ? -1 : 1;
    int64_t X = x * sx, Y = y * sy;
    bool sw = X < Y;
    head("Euclid's algorithm");
    int64_t g = euclid(sw ? Y : X, sw ? X : Y, &p, &q, true);
    if(sw) { int64_t t = p; p = q; q = t; }
    p *= sx; q *= sy;
    anf(plab(""), "HCF=%s", itx(g));
    flf("%s = %s\xa9(%s) + %s\xa9(%s)", itx(g), itx(x), itx(p), itx(y), itx(q));
    anf("", "%s = %s\xa9(%s) + %s\xa9(%s)", itx(g), itx(x), itx(p), itx(y), itx(q));
    if((double)X / (double)g * (double)Y < 9e17) { flf("Lowest common multiple = %s\xa9%s\xb9%s = %s", itx(X), itx(Y), itx(g), itx(X / g * Y)); anf("", "LCM=%s", itx(X / g * Y)); }
    if(a[2][0]) {
        int64_t c;
        if(!whole_of(a, 2, &c)) return false;
        next_part();
        char eq[80];
        snprintf(eq, sizeof eq, "%sx %s %sy = %s", x == 1 ? "" : itx(x), y < 0 ? "-" : "+", Y == 1 ? "" : itx(Y), itx(c));
        head("The equation");
        flf("%s", eq);
        if(c % g) { flf("%s does not divide %s: no whole-number solutions", itx(g), itx(c)); answer_text(plab("No solutions")); return true; }
        int64_t k = c / g, bx = y / g, by = x / g, x0, y0;
        flf("%s divides %s: multiply the line above by %s", itx(g), itx(c), itx(k));
        /* the x nearest 0 or above, so that the numbers stay small */
        int64_t B = bx < 0 ? -bx : bx;
        x0 = mulm(mod_(p, B), mod_(k, B), B);
        y0 = (c - x * x0) / y;
        if(fabs((double)p * (double)k) < 1e12) flf("One solution: x = %s, y = %s", itx(p * k), itx(q * k));
        if(p * k != x0) flf("Add %s to x and take %s from y as often as needed: x = %s, y = %s", itx(bx), itx(by), itx(x0), itx(y0));
        flf("Check: %s\xa9%s + %s\xa9(%s) = %s", itx(x), itx(x0), itx(y), itx(y0), itx(c));
        if(bx < 0) { bx = -bx; by = -by; }
        flf("All of them: x = %s + %st, y = %s %s %st, t a whole number", itx(x0), bx == 1 ? "" : itx(bx), itx(y0), by > 0 ? "-" : "+", by == 1 || by == -1 ? "" : itx(by < 0 ? -by : by));
        anf(plab(""), "x=%s+%st", itx(x0), bx == 1 ? "" : itx(bx));
        anf("", "y=%s%s%st", itx(y0), by > 0 ? "-" : "+", by == 1 || by == -1 ? "" : itx(by < 0 ? -by : by));
        answer_text("t: any whole number");
        if(by > 0 && y0 >= 0) {             /* how many with neither below 0 */
            int64_t n = y0 / by + 1;
            flf("Neither below 0: t = 0 to %s, %s solution%s", itx(n - 1), itx(n), n == 1 ? "" : "s");
            anf("", "%s with x, y \x12 0", itx(n));
        }
    }
    return true;
}

/* k a = b (mod n) as rows: x = *r (mod *m); false: none */
static bool cong_lin(int64_t p, int64_t b, int64_t n, int64_t *r, int64_t *m, char const *v)
{
    p = mod_(p, n); b = mod_(b, n);
    flf("%s%s" EQV "%s (mod %s)", p == 1 ? "" : itx(p), v, itx(b), itx(n));
    int64_t g = gcd_(p, n);
    if(b % g) { flf("%s divides %s and %s but not %s: no solution", itx(g), itx(p), itx(n), itx(b)); return false; }
    if(g > 1) { p /= g; b /= g; n /= g; flf("Divide all three by their common factor %s: %s%s" EQV "%s (mod %s)", itx(g), p == 1 ? "" : itx(p), v, itx(b), itx(n)); }
    if(p != 1 && n > 1) {
        int64_t s, t;
        euclid(n, p, &s, &t, false);
        t = mod_(t, n);
        flf("%s\xa9%s = %s = %s\xa9%s + 1, so multiply by %s", itx(t), itx(p), itx(t * p), itx(t * p / n), itx(n), itx(t));
        flf("%s" EQV "%s" EQV "%s (mod %s)", v, itx(t * b), itx(mulm(t, b, n)), itx(n));
        b = mulm(t, b, n);
    }
    *r = n == 1 ? 0 : b; *m = n;
    return true;
}
/* 0, 2, 4 the equations in x; 1, 3, 5 each one's mod */
static bool t_fmod(A)
{
    int64_t R = 0, M = 0;
    int used = 0;
    for(int i = 0; i < 3; i++) {
        if(!a[2 * i][0]) { if(a[2 * i + 1][0]) return fail("Missing Value", "The equation for this mod", 2 * i); continue; }
        if(!a[2 * i + 1][0]) return fail("Missing Value", "mod: the number after mod", 2 * i + 1);
        bool ok = true;
        int64_t n, c[9], r, m;
        cx e = eq_of(a[2 * i], 2 * i, &ok), p[9];
        if(!ok || !whole_of(a, 2 * i + 1, &n)) return false;
        if(n < 2 || n > 1000000000) return fail("Range ERROR", "2 or more", 2 * i + 1);
        int d = cas_poly(cas_expand(e), S_X, p, 8);
        if(cas_error || d < 1) { cas_error = 0; return fail("Syntax ERROR", "In x: 5x=3, x" SQ "=2", 2 * i); }
        for(int k = 0; k <= d; k++) if(!c_integer(p[k], &c[k])) return fail("Range ERROR", "Whole numbers only", 2 * i);
        for(int k = d; k > 1 && !mod_(c[k], n); k--) d = k - 1;
        used++;
        head(d == 1 ? "The congruence" : "Try every remainder");
        if(d > 1) {
            if(n > 2000) return fail("Range ERROR", "Powers of x: mod up to 2000", 2 * i + 1);
            char t[240], s[200];
            int k = 0, ns = 0, j = 0;
            bool sq = true;
            for(int q = 1; q < d; q++) sq &= !mod_(c[q], n);
            fw(R0 " = 0 (mod " R1 ")", cas_expand(e), c_int(n));
            if(n <= 30) {
                if(sq) k = snprintf(t, sizeof t, "x%s for x = 0 to %s:", sup_n(d), itx(n - 1)); else k = snprintf(t, sizeof t, "Its remainder for x = 0 to %s:", itx(n - 1));
            }
            for(int64_t x = 0; x < n; x++) {
                int64_t v = 0;
                for(int q = d; q >= 0; q--) v = mod_(mulm(v, x, n) + c[q], n);
                if(n <= 30 && k < 230) k += snprintf(t + k, sizeof t - k, " %s", itx(sq ? powm(x, d, n) : v));
                if(!v) { ns++; if(j < 180) j += snprintf(s + j, sizeof s - j, "%s%s", j ? ", " : "", itx(x)); }
            }
            if(n <= 30) fl(t);
            if(!ns) { fl("None fits: no solution"); answer_text(plab("No solution")); return true; }
            flf("It is 0 for x" EQV "%s (mod %s)", s, itx(n));
            anf(plab(""), "x" EQV "%s", s); anf("", "(mod %s)", itx(n));
            next_part();
            if(used == 1 && !a[2][0]) return true;
            return fail("Math ERROR", "Several together: only with x,\nno powers", 2 * i);
        }
        if(!cong_lin(c[1], -c[0], n, &r, &m, "x")) { answer_text(plab("No solution")); return true; }
        if(used == 1) {
            R = r; M = m;
            anf(plab(""), "x" EQV "%s (mod %s)", itx(r), itx(m));
            if(n != m) {                    /* the solutions with the first mod */
                char s[200];
                int j = 0;
                for(int64_t x = r; x < n && j < 180; x += m) j += snprintf(s + j, sizeof s - j, "%s%s", j ? ", " : "", itx(x));
                flf("mod %s: x" EQV "%s", itx(n), s);
                anf("", "x" EQV "%s", s); anf("", "(mod %s)", itx(n));
            }
        }
        else {
            next_part();
            head("Put them together");
            if(gcd_(M, m) == 1) flf("%s and %s have no common factor, so there is one answer mod %s (Chinese remainder theorem)", itx(M), itx(m), itx(M * m));
            flf("x = %s + %sk: %s + %sk" EQV "%s (mod %s)", itx(R), itx(M), itx(R), itx(M), itx(r), itx(m));
            int64_t k, km;
            if(!cong_lin(M, r - R, m, &k, &km, "k")) { fl("So no x does both"); answer_text(plab("No solution")); return true; }
            flf("k = %s + %sj, so x = %s + %s\xa9%s + %sj", itx(k), itx(km), itx(R), itx(M), itx(k), itx(M * km));
            R = R + M * k; M *= km;
            R = mod_(R, M);
            flf("x" EQV "%s (mod %s)", itx(R), itx(M));
            anf(plab(""), "x" EQV "%s (mod %s)", itx(R), itx(M));
        }
        next_part();
    }
    if(!used) return fail("Missing Value", "The equation: 5x=3", 0);
    return true;
}

/* 0 a, 1 its power (none: its order only), 2 mod n */
static bool t_fpow(A)
{
    int64_t b, k = 0, n;
    if(!whole_of(a, 0, &b) || (a[1][0] && !whole_of(a, 1, &k)) || !whole_of(a, 2, &n)) return false;
    if(n < 2 || n > 1000000000) return fail("Range ERROR", "2 or more", 2);
    if(k < 0) return fail("Range ERROR", "0 or more", 1);
    int64_t r = mod_(b, n), g = gcd_(b, n);
    bool pr = prime_(n);
    if(a[1][0]) {
        int64_t e = k;
        head("The power");
        if(r != b) flf("%s" EQV "%s (mod %s)", itx(b), itx(r), itx(n));
        if(pr && g == 1 && k >= n - 1) {
            flf("%s is prime and doesn't divide %s, so by Fermat's little theorem", itx(n), itx(b));
            fw(R0 SUP(R1) EQV "1 (mod " R2 ")", c_int(r), c_int(n - 1), c_int(n));
            e = k % (n - 1);
            flf("%s = %s\xa9%s + %s, so only the power %s is left", itx(k), itx(k / (n - 1)), itx(n - 1), itx(e), itx(e));
        }
        /* square and multiply, each remainder written */
        if(e > 1) {
            int64_t p = r;
            char u[100]; int un = 0;
            u[0] = 0;
            for(int64_t j = 1; j <= e; j *= 2) {
                if(j > 1) { int64_t q = mulm(p, p, n); fw(R0 SUP(R1) " = " R2 " (mod " R3 ")", c_int(r), c_int(j), c_int(q), c_int(n)); p = q; }
                if(e & j && un < 80) un += snprintf(u + un, sizeof u - un, "%s%s", un ? "\xa9" : "", itx(p));
            }
            if(e & (e - 1)) flf("Multiply the ones that add up to %s: %s" EQV "%s", itx(e), u, itx(powm(r, e, n)));
        }
        int64_t v = powm(r, e, n);
        fw(R0 SUP(R1) " has the remainder " R2 " on dividing by " R3, c_int(b), c_int(k), c_int(v), c_int(n));
        anf(plab(""), "Remainder %s", itx(v));
        next_part();
    }
    char t[240];
    snprintf(t, sizeof t, "The order of %s mod %s", itx(b), itx(n));
    head(t);
    if(g > 1) { flf("%s and %s have the common factor %s: no power is 1, so no order", itx(b), itx(n), itx(g)); answer_text(plab("No order")); return true; }
    int L = 0;
    int64_t p = r, o = 1;
    for(; p != 1 % n && o < 2000000; o++) { if(L < 200) L += snprintf(t + L, sizeof t - L, "%s%s%s=%s", L ? ", " : "", itx(r), o > 1 ? sup_n((int)o) : "", itx(p)); p = mulm(p, r, n); }
    if(L < 200) snprintf(t + L, sizeof t - L, "%s%s%s=1", L ? ", " : "", itx(r), o > 1 ? sup_n((int)o) : ""); else snprintf(t + L, sizeof t - L, ", ...");
    fl(t);
    flf("The first power that is 1: the order is %s", itx(o));
    if(pr) flf("It divides %s-1 = %s, as Fermat's little theorem says", itx(n), itx(n - 1));
    anf(plab(""), "Order %s", itx(o));
    if(pr && n > 2 && r) {
        next_part();
        snprintf(t, sizeof t, "Is %s a square mod %s?", itx(r), itx(n));
        head(t);
        int64_t v = powm(r, (n - 1) / 2, n);
        fw(R0 SUP(R1) " = " R2 " (mod " R3 ")", c_int(r), c_int((n - 1) / 2), v == 1 ? c_int(1) : c_int(-1), c_int(n));
        if(v == 1) { int64_t x = 1; while(x < n && mulm(x, x, n) != r) x++; flf("1: yes, %s%s" EQV "%s (mod %s)", itx(x), S2, itx(r), itx(n)); anf(plab(""), "Residue: %s%s" EQV "%s", itx(x), S2, itx(r)); }
        else { fl("-1: no square has this remainder"); answer_text(plab("Not a quadratic residue")); }
        if(n < 60) { L = 0; for(int64_t c = 1; c < n; c++) if(powm(c, (n - 1) / 2, n) == 1 && L < 220) L += snprintf(t + L, sizeof t - L, "%s%s", L ? ", " : "", itx(c)); flf("The quadratic residues mod %s: %s", itx(n), t); anf("", "Residues: %s", t); }
    }
    return true;
}

//--- Bases and divisibility ----------------------------------------------------------------

static char const dig36[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static bool base_val(char const *s, int64_t b, int f, int64_t *v)
{
    *v = 0;
    if(!*s) return fail("Missing Value", "The number", f);
    for(; *s; s++) {
        char const *p = strchr(dig36, *s);
        if(!p || p - dig36 >= b) return fail("Range ERROR", "A digit that is too big for\nits base", f);
        if(*v > 100000000000000ll) return fail("Range ERROR", "Too long", f);
        *v = *v * b + (p - dig36);
    }
    return true;
}
static char const *base_txt(int64_t v, int64_t b) { static char o[2][60]; static int k; k ^= 1; int n = 59; o[k][n] = 0; do o[k][--n] = dig36[v % b]; while((v /= b) && n); return o[k] + n; }
/* place values: 3x7^2+4x7+5 = ... */
static void base_row(char const *s, int64_t b, int64_t v)
{
    char t[240];
    int k = 0, L = (int)strlen(s);
    for(int i = 0; i < L && k < 190; i++) k += snprintf(t + k, sizeof t - k, i == L - 1 ? "%s%d" : i == L - 2 ? "%s%d\xa9%s" : "%s%d\xa9%s%s", i ? "+" : "", (int)(strchr(dig36, s[i]) - dig36), itx(b), sup_n(L - 1 - i));
    flf("%s in base %s = %s = %s", s, itx(b), t, itx(v));
}
/* 0 the number, 1 its base, 2 the base wanted, 3 then: nothing + - x, 4 the second number */
static bool t_fbase(A, uint8_t const *ch)
{
    int64_t p, q, v, w = 0;
    p = q = 10;                             /* (as the empty rows say) */
    if((a[1][0] && !whole_of(a, 1, &p)) || (a[2][0] && !whole_of(a, 2, &q))) return false;
    if(p < 2 || p > 36 || q < 2 || q > 36) return fail("Range ERROR", "A base from 2 to 36", p < 2 || p > 36 ? 1 : 2);
    int op = ch[3] < 4 ? ch[3] : 0;
    if(!base_val(a[0], p, 0, &v) || (op && !base_val(a[4], p, 4, &w))) return false;
    head("In base ten");
    base_row(a[0], p, v);
    if(op) base_row(a[4], p, w);
    if(op == 3 && (double)v * (double)w > 9e17) return fail("Range ERROR", "Too long", 4);
    if(op) { int64_t r = op == 1 ? v + w : op == 2 ? v - w : v * w; flf("%s %s %s = %s", itx(v), op == 1 ? "+" : op == 2 ? "-" : "\xa9", itx(w), itx(r)); v = r; }
    anf(plab(""), "%s in base 10", itx(v));
    if(v < 0) return fail("Range ERROR", "The answer is below 0", 4);
    if(q == 10) return true;
    next_part();
    char t[50];
    snprintf(t, sizeof t, "Into base %s", itx(q)); head(t);
    for(int64_t x = v; ; x /= q) { flf("%s \xb9 %s = %s remainder %s%s", itx(x), itx(q), itx(x / q), itx(x % q), x % q > 9 ? (char[]){ ' ', '(', dig36[x % q], ')', 0 } : ""); if(x < q) break; }
    flf("The remainders from the last up: %s", base_txt(v, q));
    anf(plab(""), "%s in base %s", base_txt(v, q), itx(q));
    return true;
}
/* 0 a number with letters for digits, 1 what divides it */
static bool t_fdiv(A)
{
    int64_t d;
    if(!whole_of(a, 1, &d)) return false;
    if(d < 2 || d > 100000) return fail("Range ERROR", "2 or more", 1);
    char const *s = a[0];
    int L = (int)strlen(s), nl = 0;
    char l[4] = "";
    if(L < 1 || L > 17) return fail("Range ERROR", "Up to 17 digits", 0);
    for(int i = 0; i < L; i++) {
        if(s[i] >= '0' && s[i] <= '9') continue;
        if(s[i] < 'A' || s[i] > 'Z') return fail("Syntax ERROR", "Digits, a letter for one that\nis not known: 52A4B", 0);
        if(!strchr(l, s[i])) { if(nl == 3) return fail("Range ERROR", "At most 3 letters", 0); l[nl++] = s[i]; l[nl] = 0; }
    }
    head("The test");
    char t[240];
    int k = 0;
    if(d == 3 || d == 9) {
        for(int i = 0; i < L; i++) k += snprintf(t + k, sizeof t - k, "%s%c", i ? "+" : "", s[i] >= 'A' ? s[i] + 32 : s[i]);
        flf("Divisible by %s when the sum of its digits is: 10" EQV "1 (mod %s)", itx(d), itx(d));
        fl(t);
    }
    else if(d == 11) {
        for(int i = L - 1; i >= 0; i--) k += snprintf(t + k, sizeof t - k, "%s%c", i == L - 1 ? "" : (L - 1 - i) & 1 ? "-" : "+", s[i] >= 'A' ? s[i] + 32 : s[i]);
        fl("Divisible by 11 when its digits, taken + and - in turn from the units, add to a multiple of 11: 10" EQV "-1 (mod 11)");
        fl(t);
    }
    else if(d == 2 || d == 5 || d == 10 || d == 4 || d == 25 || d == 8 || d == 125 || d == 100) {
        int m = d == 2 || d == 5 || d == 10 ? 1 : d == 8 || d == 125 ? 3 : 2;
        flf("%s divides %s, so only the last %s to be tried: %s", itx(d), m == 1 ? "10" : m == 2 ? "100" : "1000", m == 1 ? "digit has" : m == 2 ? "2 digits have" : "3 digits have", s + (L > m ? L - m : 0));
    }
    else {
        int64_t f[2] = { 0, 0 };
        for(int64_t i = 2; i * i <= d && !f[0]; i++) if(d % i == 0 && gcd_(i, d / i) == 1) { f[0] = i; f[1] = d / i; }
        if(f[0]) flf("%s = %s\xa9%s with no common factor: it must be divisible by both", itx(d), itx(f[0]), itx(f[1]));
        else flf("Divide by %s and look at the remainder", itx(d));
    }
    int n = 0, all = 1;
    bool gone = nl > 0;                     /* 1001a: the letters can't matter */
    int64_t rest = 0;
    for(int j = 0; j <= nl; j++) { int64_t w = 0, p = 1; for(int i = L - 1; i >= 0; i--) { if(j < nl ? s[i] == l[j] : s[i] <= '9') w = (w + p * (j < nl ? 1 : s[i] - '0')) % d; p = p * 10 % d; } if(j == nl) rest = w; else if(w) gone = false; }
    if(gone) {
        int64_t w = 0;
        for(int i = 0; i < L; i++) w = w * 10 + (s[i] == l[0]);
        flf("In the number %c is worth %s%c, and %s = %s\xa9%s", l[0] + 32, itx(w), l[0] + 32, itx(w), itx(w / d), itx(d));
        if(rest) { flf("The letters add nothing to the remainder: it is always %s", itx(rest)); anf(plab(""), "Never: remainder %s", itx(rest)); }
        else { flf("The same for each letter, so %s divides it whatever the digits are", itx(d)); answer_text(plab("Always divisible")); }
        return true;
    }
    for(int i = 0; i < nl; i++) all *= 10;
    k = 0;
    for(int c = 0; c < all; c++) {
        int64_t v = 0;
        int dg[3] = { c / (all / 10 ? all / 10 : 1), nl > 1 ? c / (all / 100) % 10 : 0, nl > 2 ? c % 10 : 0 };
        if(nl && s[0] == l[0] && !dg[0] && L > 1) continue;     /* (no number starts with 0) */
        for(int i = 0; i < L; i++) v = v * 10 + (s[i] <= '9' ? s[i] - '0' : dg[strchr(l, s[i]) - l]);
        if(v % d) { if(!nl) { flf("%s = %s\xa9%s + %s", itx(v), itx(v / d), itx(d), itx(v % d)); anf(plab(""), "Not divisible: rem. %s", itx(v % d)); return true; } continue; }
        if(!nl) { flf("%s = %s\xa9%s", itx(v), itx(v / d), itx(d)); answer_text(plab("Divisible")); return true; }
        n++;
        if(n <= 12) {
            char o[60];
            int j = 0;
            for(int i = 0; i < nl; i++) j += snprintf(o + j, sizeof o - j, "%s%c=%d", i ? ", " : "", l[i] + 32, dg[i]);
            flf("%s: %s = %s\xa9%s", o, itx(v), itx(v / d), itx(d));
            anf(n == 1 ? plab("") : "", "%s: %s", o, itx(v));
        }
    }
    if(n > 12) { flf("... %d in all", n); anf("", "%d in all", n); }
    if(!n) { fl("No digits do it"); answer_text(plab("No digits do it")); }
    return true;
}

//--- Counting ------------------------------------------------------------------------------

static double facd(int n) { double r = 1; for(int i = 2; i <= n; i++) r *= i; return r; }
static bool fs_n_(A, int i, double *n) { if(!value_of(a[i], n, i, "A whole number")) return false; return (*n >= 1 && *n == floor(*n)) || fail("Range ERROR", "A whole number", i); }
static double ncr(double n, double r) { double v = 1; for(int i = 1; i <= r; i++) v = v * (n - r + i) / i; return floor(v + 0.5); }
/* 0 what, 1 n (or a word), 2 r, 3 the ones that go together (or apart, as a word or how many), 4 groups, 5 how many from each */
static bool t_fcnt(A, uint8_t const *ch)
{
    int w = ch[0] < 7 ? ch[0] : 0;
    double n = 0, r = 0, v = 0, all = 0;
    char t[240];
    int k = 0;
    if(w <= 2) {                            /* in a row: all; a group together; no two next to each other */
        int cnt[26] = { 0 }, sel[26] = { 0 }, m = 0, L = (int)strlen(a[1]);
        bool word = L && a[1][0] >= 'A';
        if(!L) return fail("Missing Value", "How many things, or the word", 1);
        if(word) { for(int i = 0; i < L; i++) { char c = a[1][i]; if(c < 'A' || c > 'Z') return fail("Syntax ERROR", "A word, or a number", 1); cnt[c - 'A']++; } n = L; }
        else if(!fs_n_(a, 1, &n) || n > 150) return n > 150 ? fail("Range ERROR", "Up to 150", 1) : false;
        if(w) {
            if(!a[3][0]) return fail("Missing Value", "The ones it is about: how many,\nor the letters", 3);
            if(word) { for(char const *p = a[3]; *p; p++) { if(*p < 'A' || *p > 'Z' || ++sel[*p - 'A'] > cnt[*p - 'A']) return fail("Range ERROR", "Letters of the word", 3); m++; } }
            else { double q; if(!fs_n_(a, 3, &q)) return false; m = (int)q; }
            if(m > n) return fail("Range ERROR", "No more than there are", 3);
        }
        #define REPS(c, d, name) { d = 1; k = 0; name[0] = 0; for(int i = 0; i < 26; i++) if(c > 1) { d *= facd(c); k += snprintf(name + k, sizeof name - k, "%s%d!", k ? "\xa9" : "", c); } }
        char rp[80];
        double d;
        REPS(cnt[i], d, rp)
        all = facd((int)n) / d;
        head("Any order");
        if(d > 1) { flf("%s letters, some the same: %s!\xb9(%s) = %s", dtx(n), dtx(n), rp, dtx(all)); }
        else flf("%s different things in a row: %s! = %s", dtx(n), dtx(n), dtx(all));
        anf(plab(""), w ? "Any order: %s" : "%s ways", dtx(all));
        next_part();
        if(!w) return true;
        double in, d2;
        char rs[80];
        REPS(sel[i], d2, rs)
        in = facd(m) / d2;
        double left = n - m, dl;
        char rl[80];
        REPS(cnt[i] - sel[i], dl, rl)
        if(w == 1) {
            head("Together: count them as one");
            double o = facd((int)left + 1) / dl;
            flf("The group and the %s others: %s things%s%s%s: %s", dtx(left), dtx(left + 1), dl > 1 ? ", " : "", dl > 1 ? dtx(left + 1) : "", dl > 1 ? (snprintf(t, sizeof t, "!\xb9(%s)", rl), t) : "", dtx(o));
            if(d2 > 1) flf("Inside the group: %d!\xb9(%s) = %s", m, rs, dtx(in)); else flf("Inside the group: %d! = %s", m, dtx(in));
            v = o * in;
            flf("%s\xa9%s = %s", dtx(o), dtx(in), dtx(v));
            anf(plab(""), "Together: %s", dtx(v));
            flf("Not all together: %s-%s = %s", dtx(all), dtx(v), dtx(all - v));
            anf("", "Not all together: %s", dtx(all - v));
        }
        else {
            head("No two next to each other");
            double o = facd((int)left) / dl, g = left + 1 >= m ? ncr(left + 1, m) : 0;
            if(dl > 1) flf("The %s others in a row: %s!\xb9(%s) = %s", dtx(left), dtx(left), rl, dtx(o)); else flf("The %s others in a row: %s! = %s", dtx(left), dtx(left), dtx(o));
            flf("They leave %s gaps, ends too; %d of the gaps, one in each: " "%sC%d = %s", dtx(left + 1), m, dtx(left + 1), m, dtx(g));
            if(in > 1) { if(d2 > 1) flf("In order: %d!\xb9(%s) = %s", m, rs, dtx(in)); else flf("In order: %d! = %s", m, dtx(in)); }
            v = o * g * in;
            flf("%s\xa9%s\xa9%s = %s", dtx(o), dtx(g), dtx(in), dtx(v));
            anf(plab(""), "Apart: %s", dtx(v));
        }
        next_part();
        head("As a probability");
        cx p = v < 1e15 && all < 1e15 ? c_rat((int64_t)v, (int64_t)all) : c_flt(v / all);
        fw(FRA(R0, R1) " = " R2, c_flt(v), c_flt(all), p);
        S->value(plab("Probability="), p);
        return !cas_error;
    }
    if(w == 3) {                            /* round a table */
        if(!fs_n_(a, 1, &n)) return false;
        if(n > 150) return fail("Range ERROR", "Up to 150", 1);
        head("Round a circle");
        fl("Only the places next to each other count: fix one, arrange the rest");
        v = facd((int)n - 1);
        flf("(%s-1)! = %s", dtx(n), dtx(v));
        anf(plab(""), "%s ways", dtx(v));
        if(n > 2) { flf("If it can be turned over (a ring of beads): \xb9" "2 = %s", dtx(v / 2)); anf("", "Turned over the same: %s", dtx(v / 2)); }
        return true;
    }
    if(w == 4) {                            /* a selection, from one lot or from several */
        if(a[4][0]) {
            char const *p = a[4], *q = a[5];
            head("Choose from each, then multiply");
            v = 1;
            double tn = 0, tr = 0;
            int i = 0;
            while(*p) {
                cx x = cas_parse_arg(&p), y = *q ? cas_parse_arg(&q) : 0;
                double xn = x && !cas_error ? fval(x) : NAN, yr = y && !cas_error ? fval(y) : NAN;
                if(!(xn >= 0 && xn == floor(xn) && xn < 1000 && yr >= 0 && yr == floor(yr) && yr <= xn)) return fail("Syntax ERROR", "Groups: 5,4   From each: 2,1", i ? 5 : 4);
                double c = ncr(xn, yr);
                flf("%s from %s: %sC%s = %s", dtx(yr), dtx(xn), dtx(xn), dtx(yr), dtx(c));
                if(k < 180) k += snprintf(t + k, sizeof t - k, "%s%s", i ? "\xa9" : "", dtx(c));
                v *= c; tn += xn; tr += yr; i++;
                if(*p) p++;
                if(*q) q++;
            }
            flf("%s = %s", t, dtx(v));
            /* the totals, when they are typed too, must be the groups' own */
            for(int m = 1; m <= 2; m++) if(a[m][0]) {
                static char why[2][40];
                double typed;
                if(!value_of(a[m], &typed, m, m == 1 ? "How many there are" : "How many are chosen")) return false;
                snprintf(why[m - 1], sizeof why[0], m == 1 ? "The groups have %s together" : "From each: that is %s together", dtx(m == 1 ? tn : tr));
                if(typed != (m == 1 ? tn : tr)) return fail("Range ERROR", why[m - 1], m);
            }
            anf(plab(""), "%s ways", dtx(v));
            next_part();
            head("As a probability");
            all = ncr(tn, tr);
            flf("Any %s from %s: %sC%s = %s", dtx(tr), dtx(tn), dtx(tn), dtx(tr), dtx(all));
            cx pr = all < 1e15 ? c_rat((int64_t)v, (int64_t)all) : c_flt(v / all);
            fw(FRA(R0, R1) " = " R2, c_flt(v), c_flt(all), pr);
            S->value(plab("Probability="), pr);
            return !cas_error;
        }
        if(!fs_n_(a, 1, &n) || !value_of(a[2], &r, 2, "How many are chosen")) return false;
        if(r < 0 || r > n || r != floor(r) || n > 1000) return fail("Range ERROR", "0 to n", 2);
        head("The order doesn't count");
        flf("%sC%s = %s!\xb9(%s!\xa9%s!) = %s", dtx(n), dtx(r), dtx(n), dtx(r), dtx(n - r), dtx(ncr(n, r)));
        anf(plab(""), "%s ways", dtx(ncr(n, r)));
        next_part();
        head("If the order counts");
        double pr = 1;
        for(int i = 0; i < r; i++) { pr *= n - i; if(k < 200) k += snprintf(t + k, sizeof t - k, "%s%s", i ? "\xa9" : "", dtx(n - i)); }
        flf("%sP%s = %s = %s", dtx(n), dtx(r), r ? t : "1", dtx(pr));
        anf(plab(""), "In order: %s", dtx(pr));
        flf("If each can be used again: %s%s = %s", dtx(n), sup_n((int)r), dtx(pow(n, r)));
        anf("", "Used again: %s", dtx(pow(n, r)));
        return true;
    }
    if(w == 5) {                            /* n things into r boxes */
        if(!fs_n_(a, 1, &n) || !fs_n_(a, 2, &r)) return false;
        if(n > 60 || r > 60) return fail("Range ERROR", "Up to 60", n > 60 ? 1 : 2);
        head("Different things");
        flf("Each goes to one of %s: %s%s = %s", dtx(r), dtx(r), sup_n((int)n), dtx(pow(r, n)));
        anf(plab(""), "Different: %s", dtx(pow(r, n)));
        double on = 0;
        for(int j = 0; j <= r; j++) {
            double c = ncr(r, j) * pow(r - j, n);
            on += j & 1 ? -c : c;
            if(j < r && k < 180) k += snprintf(t + k, sizeof t - k, "%s%s\xa9%s%s", j ? j & 1 ? "-" : "+" : "", dtx(ncr(r, j)), dtx(r - j), sup_n((int)n));
        }
        flf("None left empty, by inclusion-exclusion: %s = %s", t, dtx(on < 0.5 ? 0 : on));
        anf("", "None empty: %s", dtx(on < 0.5 ? 0 : on));
        next_part();
        head("The same as each other");
        flf("%s things and %s dividers in a row: %sC%s = %s", dtx(n), dtx(r - 1), dtx(n + r - 1), dtx(r - 1), dtx(ncr(n + r - 1, r - 1)));
        anf(plab(""), "Identical: %s", dtx(ncr(n + r - 1, r - 1)));
        if(n >= r) { flf("At least one each: %sC%s = %s", dtx(n - 1), dtx(r - 1), dtx(ncr(n - 1, r - 1))); anf("", "One or more each: %s", dtx(ncr(n - 1, r - 1))); }
        return true;
    }
    /* the numbers from 1 to n that a, b (or c) divides: inclusion-exclusion */
    int64_t N, d[4];
    int m = 0;
    if(!whole_of(a, 1, &N)) return false;
    char const *p = a[4];
    while(*p) { cx x = cas_parse_arg(&p); if(m > 3 || !x || cas_error || !c_integer(x, &d[m]) || d[m] < 1) return fail("Syntax ERROR", "Divisible by: 4,6 or 2,3,5", 4); m++; if(*p) p++; }
    if(!m) return fail("Missing Value", "Divisible by: 4,6 or 2,3,5", 4);
    head("Count each, take away the overlaps");
    int64_t tot = 0;
    for(int s = 1; s < 1 << m; s++) {
        int64_t l = 1;
        int c = 0;
        for(int i = 0; i < m; i++) if(s >> i & 1) { l = l / gcd_(l, d[i]) * d[i]; c++; }
        tot += c & 1 ? N / l : -(N / l);
    }
    for(int c = 1; c <= m; c++) for(int s = 1; s < 1 << m; s++) {
        int64_t l = 1;
        int q = 0;
        k = 0;
        for(int i = 0; i < m; i++) if(s >> i & 1) { l = l / gcd_(l, d[i]) * d[i]; q++; k += snprintf(t + k, sizeof t - k, "%s%s", q > 1 ? " and " : "", itx(d[i])); }
        if(q != c) continue;
        flf(c == 1 ? "Divisible by %s: %s\xb9%s, %s of them" : "by %s: %s\xb9%s, %s", t, itx(N), itx(l), itx(N / l));
    }
    if(m > 1) flf("One at a time, less the pairs%s: %s", m > 2 ? ", plus the threes" : "", itx(tot));
    anf(plab(""), "Divisible by one: %s", itx(tot));
    anf("", "By none: %s-%s=%s", itx(N), itx(tot), itx(N - tot));
    flf("By none of them: %s-%s = %s", itx(N), itx(tot), itx(N - tot));
    return true;
}

//--- Series --------------------------------------------------------------------------------

/* c0+c1(x-at)+c2(x-at)^2.. as a row: at most 9 terms, the ones that are 0 left out */
static void ser_put(char const *l, cx const *c, int n, cx at, bool ans)
{
    char t[260];
    cx r[10];
    int k = snprintf(t, sizeof t, "%s", ans ? "" : l), nt = 0;
    bool any = false, zero = c_is(at, 0), neg = minus(at);
    r[9] = zero ? at : neg ? sm(c_neg(at)) : at;
    for(int i = 0; i <= n && nt < 9; i++) {
        if(c_is(c[i], 0)) continue;
        bool m = minus(c[i]);
        r[nt] = m ? sm(c_neg(c[i])) : c[i];
        char pw[24] = "";
        if(i) snprintf(pw, sizeof pw, "%s%s%s%s", zero ? "x" : neg ? "(x+\x06" "9)" : "(x-\x06" "9)", i > 1 ? "\x04" : "", i > 1 ? (char[]){ (char)('0' + i), 0 } : "", i > 1 ? "\x03" : "");
        bool one = i && c_is(r[nt], 1);
        k += snprintf(t + k, sizeof t - k, "%s", m ? "-" : any ? "+" : "");
        if(!one) k += snprintf(t + k, sizeof t - k, "\x06%d", nt);
        k += snprintf(t + k, sizeof t - k, "%s", pw);
        nt++; any = true;
    }
    if(!any) snprintf(t + k, sizeof t - k, "0");
    for(int i = nt; i < 9; i++) r[i] = c_int(0);
    if(ans) fa(l, t, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9]);
    else fwm(t, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9]);
}
static void ser_value(cx const *c, int n, cx at, cx x, char const *nm)
{
    cx h = sm(c_sub(x, at)), s = c_int(0);
    for(int i = 0; i <= n; i++) s = c_add(s, c_mul(c[i], c_powi(h, i)));
    s = sm(cas_expand(s));
    next_part();
    head("Its value from the series");
    if(!c_is(at, 0)) fw("x - " R0 " = " R1, at, h);
    double v = fval(s);
    char t[60];
    fw("x = " R0 ": " R1, x, s);
    snprintf(t, sizeof t, "= %s", dtx(v)); fl(t);
    S->value(plab(nm), s);
}
static char const *const ord_nm[6] = { "", "'", "''", "'''", "\x04" "(4)\x03", "\x04" "(5)\x03" };
static char const *nth_nm(int k) { static char b[16]; if(k < 6) return ord_nm[k]; snprintf(b, sizeof b, "\x04" "(%d)\x03", k); return b; }
/* 0 f(x), 1 about, 2 to this power, 3 its value at */
static bool t_ftay(A)
{
    bool ok = true;
    cx f = fparse(a[0], 0, &ok, false), at = a[1][0] ? fparse(a[1], 1, &ok, false) : c_int(0), x = a[3][0] ? fparse(a[3], 3, &ok, false) : 0, c[9];
    double n = 3;
    if(!ok || (a[2][0] && !fs_n_(a, 2, &n))) return false;
    if(n > 8) return fail("Range ERROR", "Up to the power 8", 2);
    if(!isfinite(fval(at))) return fail("Range ERROR", "About: a number", 1);
    head("Differentiate and put x=a in");
    fw("a = " R0, at);
    cx d = f;
    double fc = 1;
    for(int i = 0; i <= n; i++) {
        if(i) { d = shortest(sm(cas_diff(d, S_X))); fc *= i; }
        cx v = sm(cas_subst(d, S_X, at));
        if(cas_error || !v || !isfinite(fval(v))) return fail("Math ERROR", "No value there: no such series", 1);
        char t[60];
        snprintf(t, sizeof t, "f%s(x) = \x06" "0", nth_nm(i)); fw(t, d);
        snprintf(t, sizeof t, "f%s(a) = \x06" "0", nth_nm(i)); fw(t, v);
        c[i] = sm(c_div(v, c_int((int64_t)fc)));
    }
    next_part();
    head("Taylor's series");
    fw("f(x) = f(a)+f'(a)(x-a)+" FRA("f''(a)", "2!") "(x-a)" SQ "+...");
    ser_put("f(x) = ", c, (int)n, at, false);
    ser_put(plab("f(x)="), c, (int)n, at, true);
    /* by numbers: the error is of the next order */
    double h = 1e-2, a0 = fval(at), s = 0, y = lev(f, S_X, a0 + h);
    for(int i = (int)n; i >= 0; i--) s = s * h + fval(c[i]);
    if(isfinite(y) && fabs(y - s) > 1e-3 * (1 + fabs(y))) return fail("Math ERROR", NULL, 0);
    if(x) {
        ser_value(c, (int)n, at, x, "Value" "\xe6\xb1");
        double tv = lev(f, S_X, fval(x));
        if(isfinite(tv)) { char t[60]; snprintf(t, sizeof t, "(the true value is %s)", dtx(tv)); fl(t); }
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}
/* 0 y'' in x, Y and D (dy/dx), 1 or dy/dx, 2 x0, 3 y0, 4 dy/dx there, 5 to this power, 6 the value at */
static bool t_fdsr(A)
{
    bool ok = true;
    bool two = a[0][0] != 0;
    if(!two && !a[1][0]) return fail("Missing Value", "y'' = or dy/dx =", 0);
    if(two && a[1][0]) return fail("Syntax ERROR", "One of the two: y'' or dy/dx", 1);
    cx g = fparse(a[two ? 0 : 1], two ? 0 : 1, &ok, false), x0 = a[2][0] ? fparse(a[2], 2, &ok, false) : c_int(0), y0 = a[3][0] ? fparse(a[3], 3, &ok, false) : 0;
    cx d0 = two && a[4][0] ? fparse(a[4], 4, &ok, false) : 0, x = a[6][0] ? fparse(a[6], 6, &ok, false) : 0, v[10], c[9];
    double n = 4;
    if(!ok || (a[5][0] && !fs_n_(a, 5, &n))) return false;
    if(n > 8) return fail("Range ERROR", "Up to the power 8", 5);
    if(!y0) return fail("Missing Value", "y at the start", 3);
    if(two && !d0) return fail("Missing Value", "dy/dx at the start", 4);
    static char const *const nm[8] = { "y'", "y''", "y'''", "y''''", "y'''''", "y''''''", "y'''''''", "y''''''''" };
    char const *old[8];
    for(int i = 0; i < 8; i++) { old[i] = cas_slot_name[i]; cas_slot_name[i] = nm[i]; }
    #define YK(k) c_sym(S_F0 + (k) - 1)     /* the kth derivative as a letter */
    if(two) g = cas_subst(g, 3, YK(1));
    v[0] = y0; v[1] = d0;
    int k = two ? 2 : 1;
    head("Differentiate the equation");
    fl("(products and y by the chain rule: each y becomes y')");
    cx e[9] = { 0 };
    for(; k <= n && !cas_error; k++) {
        char t[40];
        snprintf(t, sizeof t, "%s = \x06" "0", nm[k - 1]);
        fw(t, g);
        e[k] = g;
        cx w = c_add(cas_diff(g, S_X), c_mul(cas_diff(g, SY), YK(1)));
        for(int j = 1; j < k; j++) w = c_add(w, c_mul(cas_diff(g, S_F0 + j - 1), YK(j + 1)));
        g = sm(cas_expand(w));
        if(k == n) break;
    }
    next_part();
    head("Their values at the start");
    fw("x = " R0 ", y = " R1, x0, y0);
    if(two) fw("y' = " R0, d0);
    bool good = !cas_error;
    for(int i = two ? 2 : 1; i <= n && good; i++) {
        cx q = cas_subst(cas_subst(e[i], S_X, x0), SY, y0);
        for(int j = 1; j < i; j++) q = cas_subst(q, S_F0 + j - 1, v[j]);
        v[i] = sm(q);
        good = !cas_error && isfinite(fval(v[i]));
        if(good) { char t[40]; snprintf(t, sizeof t, "%s = \x06" "0", nm[i - 1]); fw(t, v[i]); }
    }
    for(int i = 0; i < 8; i++) cas_slot_name[i] = old[i];
    if(!good) return fail("Math ERROR", "No value at the start", 2);
    if(n >= 2 && c_is(v[1], 0) && fval(v[2])) { fl(fval(v[2]) < 0 ? "y' = 0 and y'' is less than 0: a maximum there" : "y' = 0 and y'' is more than 0: a minimum there"); answer_text(plab(fval(v[2]) < 0 ? "A maximum at the start" : "A minimum at the start")); }
    double fc = 1;
    for(int i = 0; i <= n; i++) { if(i) fc *= i; c[i] = sm(c_div(v[i], c_int((int64_t)fc))); }
    next_part();
    head("The series");
    fw("y = y" "\xe5\xd0" "+y'(x-x" "\xe5\xd0" ")+" FRA("y''", "2!") "(x-x" "\xe5\xd0" ")" SQ "+...");
    ser_put("y = ", c, (int)n, x0, false);
    ser_put(plab("y="), c, (int)n, x0, true);
    if(x) ser_value(c, (int)n, x0, x, "y" "\xe6\xb1");
    return !cas_error || fail("Math ERROR", NULL, 0);
}

/* the rth derivative of e^(ax+b), sin, cos, ln(ax+b), 1/(ax+b) and (ax+b)^k: 0 when it is none of them */
static cx rth_deriv(cx u, cx r)
{
    cx k = c_int(1), g = u;
    if(c_type(u) == C_MUL) { cx c = c_int(1), rest = c_int(1); for(int i = 0; i < c_n(u); i++) { if(c_free_of(c_arg(u, i), S_X)) c = c_mul(c, c_arg(u, i)); else rest = c_mul(rest, c_arg(u, i)); } k = c; g = rest; }
    cx in = 0, res = 0;
    if(c_type(g) == C_POW && c_free_of(c_arg(g, 0), S_X)) {
        in = c_arg(g, 1);
        cx m = cas_diff(in, S_X);
        if(!c_free_of(m, S_X)) return 0;
        cx b = c_arg(g, 0);
        if(!(c_type(b) == C_SYM && c_kind(b) == S_E)) m = c_mul(m, c_fn(F_LN, b));
        res = c_mul(c_pow(sm(m), r), g);
    }
    else if(c_type(g) == C_FN && (c_kind(g) == F_SIN || c_kind(g) == F_COS)) {
        in = c_arg(g, 0);
        cx m = sm(cas_diff(in, S_X));
        if(!c_free_of(m, S_X)) return 0;
        res = c_mul(c_pow(m, r), c_fn_raw(c_kind(g), c_add(in, c_mul(r, c_div(Pi(), c_int(2))))));
    }
    else if(c_type(g) == C_FN && c_kind(g) == F_LN) {
        in = c_arg(g, 0);
        cx m = sm(cas_diff(in, S_X)), r1 = c_sub(r, c_int(1));
        if(!c_free_of(m, S_X)) return 0;
        res = c_mul(c_mul(c_mul(c_pow(c_int(-1), r1), c_fn(F_FACT, r1)), c_pow(m, r)), c_pow(in, c_neg(r)));
    }
    else if(c_type(g) == C_POW && c_is(c_arg(g, 1), -1)) {
        in = c_arg(g, 0);
        cx m = sm(cas_diff(in, S_X));
        if(!c_free_of(m, S_X)) return 0;
        res = c_mul(c_mul(c_mul(c_pow(c_int(-1), r), c_fn(F_FACT, r)), c_pow(m, r)), c_pow(in, c_neg(c_add(r, c_int(1)))));
    }
    return res && !cas_error ? c_mul(k, res) : 0;
}
/* 0 u, 1 v, 2 n */
static bool t_flbn(A)
{
    bool ok = true;
    cx u = fparse(a[0], 0, &ok, false), v = fparse(a[1], 1, &ok, false), nn = a[2][0] ? fparse(a[2], 2, &ok, false) : c_sym(13), p[9];
    if(!ok) return false;
    int64_t n = 0;
    bool num_ = c_integer(nn, &n);
    if(num_ && (n < 1 || n > 12)) return fail("Range ERROR", "n: 1 to 12, or empty for n", 2);
    int du = cas_poly(cas_expand(u), S_X, p, 8), dv = cas_poly(cas_expand(v), S_X, p, 8);
    cas_error = 0;
    if(dv < 0 && du >= 0) { cx t = u; u = v; v = t; dv = du; }
    if(dv < 0 && !num_) return fail("Math ERROR", "One of them a power of x (its\nderivatives stop at 0)", 1);
    int d = dv >= 0 ? dv : (int)n;
    if(num_ && d > n) d = (int)n;
    head("Leibnitz's theorem");
    fw("(uv)" "\x04" "(n)\x03" " = u" "\x04" "(n)\x03" "v+nu" "\x04" "(n-1)\x03" "v'+" FRA("n(n-1)", "2!") "u" "\x04" "(n-2)\x03" "v''+...");
    fw("u = " R0 ", v = " R1, u, v);
    cx dvs[13];
    dvs[0] = v;
    for(int i = 1; i <= d; i++) { dvs[i] = sm(cas_diff(dvs[i - 1], S_X)); char t[40]; snprintf(t, sizeof t, "v%s = \x06" "0", nth_nm(i)); fw(t, dvs[i]); }
    if(dv >= 0 && (!num_ || dv < n)) fl("and 0 after that");
    cx tot = c_int(0), ur;
    cx gen = rth_deriv(u, c_sym(17));
    cas_error = 0;
    if(!num_ && !gen) return fail("Math ERROR", "u: e" "\xe5\xca" "..., sin, cos, ln or 1/(ax+b),\nor give n a number", 0);
    if(gen) { fl("u differentiated r times:"); fw("= " R0, gen); }
    next_part();
    head("Put them in");
    cx bc = c_int(1);
    for(int i = 0; i <= d; i++) {
        if(i) bc = sm(c_div(c_mul(bc, c_sub(nn, c_int(i - 1))), c_int(i)));
        if(num_) { ur = u; for(int j = 0; j < n - i; j++) ur = shortest(sm(cas_diff(ur, S_X))); }
        else ur = rth_deriv(u, sm(c_sub(nn, c_int(i))));
        if(!ur || cas_error) return fail("Math ERROR", NULL, 0);
        fw(c_type(bc) == C_NUM ? "r = " R0 ": " R1 "\xa9(" R2 ")\xa9(" R3 ")" : "r = " R0 ": (" R1 ")\xa9(" R2 ")\xa9(" R3 ")", c_int(i), bc, ur, dvs[i]);
        tot = c_add(tot, c_mul(c_mul(bc, dvs[i]), ur));
    }
    if(num_) {                              /* checked by differentiating the product itself */
        cx z = c_mul(u, v), s = sm(tot);
        for(int j = 0; j < n; j++) z = cas_diff(z, S_X);
        if(cas_error || !near_eq(c_add(z, c_int(3)), c_add(s, c_int(3)), S_X)) return fail("Math ERROR", NULL, 0);
        tot = shortest(s);
    }
    else for(int q = d + 1; q < d + 3; q++) {
        cx z = c_mul(u, v);
        for(int j = 0; j < q; j++) z = cas_diff(z, S_X);
        double x = lev(z, S_X, 0.7), y = lev(cas_subst(tot, 13, c_int(q)), S_X, 0.7);
        if(cas_error || fabs(x - y) > 1e-7 * (1 + fabs(x))) return fail("Math ERROR", NULL, 0);
    }
    fw("Add them: " R0, tot);
    fa(plab(num_ ? "Derivative=" : "nth derivative="), R0, tot);
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- t = tan(x/2) --------------------------------------------------------------------------

/* e with sin x, cos x, tan x (and tan x/2) in t; *ok false: another angle in it */
static cx in_t(cx e, int s, bool *ok)
{
    cx t = c_sym(ST_), o1 = c_add(c_int(1), c_mul(t, t));
    if(c_free_of(e, s)) return e;
    int ty = c_type(e);
    if(ty == C_FN) {
        cx in = c_arg(e, 0);
        int k = c_kind(e);
        if(!c_cmp(in, c_sym(s))) {
            if(k == F_SIN) return c_div(c_mul(c_int(2), t), o1);
            if(k == F_COS) return c_div(c_sub(c_int(1), c_mul(t, t)), o1);
            if(k == F_TAN) return c_div(c_mul(c_int(2), t), c_sub(c_int(1), c_mul(t, t)));
        }
        else if(!c_cmp(in, c_mul(c_rat(1, 2), c_sym(s)))) {     /* sin and cos of the half: only their squares */
            if(k == F_TAN) return t;
        }
        *ok = false;
        return e;
    }
    if(ty == C_ADD || ty == C_MUL) { cx r = c_int(ty == C_MUL); for(int i = 0; i < c_n(e); i++) { cx q = in_t(c_arg(e, i), s, ok); r = ty == C_MUL ? c_mul(r, q) : c_add(r, q); } return r; }
    if(ty == C_POW && c_free_of(c_arg(e, 1), s)) return c_pow(in_t(c_arg(e, 0), s, ok), c_arg(e, 1));
    *ok = false;
    return e;
}
static void t_rules(void)
{
    head("t = tan(x/2)");
    fw("sin x = " FRA("2t", "1+t" SQ) ", cos x = " FRA("1-t" SQ, "1+t" SQ) ", tan x = " FRA("2t", "1-t" SQ));
}
/* 0 an equation, an identity or a function to integrate, 1 from, 2 to */
static bool t_ftan(A)
{
    bool ok = true;
    cx e = fparse(a[0], 0, &ok, false), L = a[1][0] ? fparse(a[1], 1, &ok, false) : 0, H = a[2][0] ? fparse(a[2], 2, &ok, false) : 0;
    if(!ok) return false;
    int s = c_free_of(e, S_X) && !c_free_of(e, S_THETA) ? S_THETA : S_X;
    if(s != S_X) e = cas_subst(e, S_THETA, c_sym(S_X));
    s = S_X;
    double lo = L ? fval(L) : 0, hi = H ? fval(H) : 2 * M_PI;
    if((L && !isfinite(lo)) || (H && !isfinite(hi))) return fail("Range ERROR", "From, To: numbers", L && !isfinite(lo) ? 1 : 2);
    cx T = c_sym(ST_);
    if(c_type(e) == C_REL) {
        cx l = in_t(c_arg(e, 0), s, &ok), r = in_t(c_arg(e, 1), s, &ok);
        if(!ok || cas_error) return fail("Math ERROR", "sin x, cos x and tan x of the\nsame angle x (or tan(x/2))", 0);
        t_rules();
        cx l1 = sm(cas_together(l)), r1 = sm(cas_together(r)), d = sm(cas_together(c_sub(l, r)));
        fw("Left side = " R0, l);
        if(c_cmp(l, l1)) fw("= " R0, l1);
        fw("Right side = " R0, r);
        if(c_cmp(r, r1)) fw("= " R0, r1);
        if(cas_error) return fail("Math ERROR", NULL, 0);
        if(c_is(cas_expand(d), 0) || c_is(d, 0)) { fl("The two sides are the same: proved"); answer_text(plab("Proved with t")); return true; }
        next_part();
        head("Solve for t");
        cx P = whole_poly(cas_top(d), ST_), pc[9], f = cas_factor(P);
        int n = cas_poly(P, ST_, pc, 8);
        if(cas_error || n < 1) { cas_error = 0; return fail("Math ERROR", "No equation in t is left", 0); }
        fl("Multiply by the bottoms:");
        fw(R0 " = 0", P);
        if(f && !cas_error && c_type(f) != C_ADD) fw(R0 " = 0", f);
        cas_error = 0;
        cx z = cas_solve(c_rel(R_EQ, P, c_int(0)), ST_);
        if(cas_error) { cas_error = 0; z = 0; }
        bool deg = hi > 4 * M_PI + 0.01 || lo < -4 * M_PI - 0.01;
        double turn = deg ? 360 : 2 * M_PI;
        double x[24];
        int nx = 0;
        cx xs[24];
        int nz = !z ? 0 : c_type(z) == C_LIST ? c_n(z) : 1;
        for(int i = 0; i < nz; i++) {
            cx v = c_type(z) == C_LIST ? c_arg(z, i) : z;
            if(c_type(v) == C_REL) v = c_arg(v, 1);
            double tv = fval(v);
            if(!isfinite(tv)) continue;
            double x0 = 2 * atan(tv) * (deg ? 180 / M_PI : 1);
            fw(deg ? "t = " R0 ": x = 2tan" INV1 "(" R0 ") = " R1 DEG " (+360" DEG "n)" : "t = " R0 ": x = 2tan" INV1 "(" R0 ") = " R1 " (+2" PIC "n)", v, deg ? c_flt(x0) : fangle(x0));
            for(double q = x0 + ceil((lo - x0) / turn - 1e-9) * turn; q <= hi + 1e-9 && nx < 24; q += turn) x[nx++] = q;
        }
        /* x = pi has no t: tried by itself */
        double at = lev(c_sub(c_arg(e, 0), c_arg(e, 1)), S_X, M_PI);
        if(isfinite(at) && fabs(at) < 1e-9) {
            fl(deg ? "x = 180" DEG " has no t; put into the equation it fits too" : "x = " PIC " has no t; put into the equation it fits too");
            for(double q = turn / 2 + ceil((lo - turn / 2) / turn - 1e-9) * turn; q <= hi + 1e-9 && nx < 24; q += turn) x[nx++] = q;
        }
        else fl(deg ? "(x = 180" DEG " has no t; put into the equation it doesn't fit)" : "(x = " PIC " has no t; put into the equation it doesn't fit)");
        for(int i = 0; i < nx; i++) for(int j = i + 1; j < nx; j++) if(x[j] < x[i]) { double q = x[i]; x[i] = x[j]; x[j] = q; }
        next_part();
        head("In the range asked for");
        int k = 0;
        for(int i = 0; i < nx; i++) {
            if(i && x[i] - x[i - 1] < 1e-7) continue;
            double rv = deg ? x[i] * M_PI / 180 : x[i], q = lev(c_sub(c_arg(e, 0), c_arg(e, 1)), S_X, rv);
            if(!isfinite(q) || fabs(q) > 1e-6) continue;
            xs[k] = deg ? c_flt(round(x[i] * 1e9) / 1e9) : fangle(x[i]);
            fw(deg ? "x = " R0 DEG : "x = " R0, xs[k]);
            S->value(k ? "     x=" : plab("x="), xs[k]);
            k++;
        }
        if(!k) { fl("None in the range"); answer_text(plab("No solution in the range")); }
        return !cas_error;
    }
    /* an integral */
    cx g = in_t(e, s, &ok), dx = c_div(c_int(2), c_add(c_int(1), c_mul(T, T)));
    if(!ok || cas_error) return fail("Math ERROR", "sin x, cos x and tan x of the\nsame angle x", 0);
    t_rules();
    fw("dx = " FRA("2", "1+t" SQ) "dt");
    next_part();
    head("The integral in t");
    cx h = sm(cas_together(c_mul(g, dx)));
    fw(INTG R0 "dx = " INTG R1 "\xa9" FRA("2", "1+t" SQ) "dt", e, g);
    fw("= " INTG R0 "dt", h);
    cx fh = cas_factor(h);
    if(fh && !cas_error && c_cmp(fh, h)) fw("= " INTG R0 "dt", fh);
    cas_error = 0;
    {                                       /* a number over a quadratic: the square completed */
        cx bt = cas_expand(sm(c_div(c_int(1), h))), c[3];
        int d = cas_error ? 0 : cas_poly(bt, ST_, c, 2);
        if(!cas_error && d == 2 && !c_is(c[1], 0)) {
            cx k = sm(c_div(c_int(1), c[2])), p = sm(c_div(c[1], c_mul(c_int(2), c[2]))), q = sm(c_sub(c_div(c[0], c[2]), c_mul(p, p)));
            bool ng = fval(q) < 0;
            if(!cas_error) fw(c_is(q, 0) ? "= " INTG FRA(R0, "(" R1 ")" SQ) "dt" : ng ? "= " INTG FRA(R0, "(" R1 ")" SQ "-" R2) "dt" : "= " INTG FRA(R0, "(" R1 ")" SQ "+" R2) "dt", k, sm(c_add(T, p)), ng ? sm(c_neg(q)) : q);
        }
        cas_error = 0;
    }
    cas_work_reset();
    cx F = cas_integrate(h, ST_);
    cas_work_reset();
    if(!F || cas_error) return fail("Math ERROR", "No exact integral found", 0);
    fw("= " R0 "+c", F);
    {                                       /* k ln u - k ln v: one logarithm */
        cx k = 0, u = c_int(1);
        bool all = c_type(F) == C_ADD;
        for(int i = 0; all && i < c_n(F); i++) {
            cx q = c_arg(F, i), w = 0, m = c_int(1);
            for(int j = 0; j < (c_type(q) == C_MUL ? c_n(q) : 1); j++) { cx s = c_type(q) == C_MUL ? c_arg(q, j) : q; if(!w && c_type(s) == C_FN && c_kind(s) == F_LN) w = c_arg(s, 0); else m = c_mul(m, s); }
            if(!w || !c_free_of(m, ST_)) { all = false; break; }
            m = sm(m);
            if(!k) k = m;
            if(same(k, m)) u = c_mul(u, w); else if(same(k, c_neg(m))) u = c_div(u, w); else all = false;
        }
        if(all && k && !cas_error) { if(fval(k) < 0) { k = sm(c_neg(k)); u = c_div(c_int(1), u); } F = c_mul(k, c_fn(F_LN, u)); fw("= " R0 "+c", F); }
        cas_error = 0;
    }
    cx B = cas_subst(F, ST_, c_fn(F_TAN, c_div(c_sym(S_X), c_int(2))));
    if(!L != !H) return fail("Missing Value", "Both limits, or neither", L ? 2 : 1);
    if(!L) { fw("Put t = tan(x/2) back: " R0 "+c", B); fa(plab("Integral="), R0 "+c", B); return !cas_error; }
    next_part();
    head("The limits in t");
    cx tl[2];
    for(int i = 0; i < 2; i++) {
        double v = i ? hi : lo, c = cos(v / 2);
        if(fabs(c) < 1e-9) { tl[i] = i ? c_sym(S_INF) : c_neg(c_sym(S_INF)); fw(i ? "x = " R0 ": t goes to infinity" : "x = " R0 ": t goes to -infinity", i ? H : L); continue; }
        tl[i] = sm(c_fn(F_TAN, c_div(i ? H : L, c_int(2))));
        fw("x = " R0 ": t = " R1, i ? H : L, tl[i]);
    }
    if(floor((lo / M_PI - 1) / 2 + 1e-9) != floor((hi / M_PI - 1) / 2 - 1e-9)) return fail("Math ERROR", "tan(x/2) has no value between\nthe limits: split it at \xe6\x4f", 2);
    int st = 0;
    cx v = cas_defint(h, ST_, tl[0], tl[1], &st);
    cas_work_reset();
    double num_ = simpson(e, S_X, lo, hi);
    if(!v || st || cas_error) { cas_error = 0; return fail("Math ERROR", st == 1 ? "The integral has no value" : "No exact value found", 0); }
    if(isfinite(num_) && fabs(num_ - fval(v)) > 1e-5 * (1 + fabs(num_))) return fail("Math ERROR", "No exact value found", 0);
    v = sm(v);
    fw("Integral = " R0, v);
    S->value(plab("Integral="), v);
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- A differential equation by a substitution ---------------------------------------------

/* 0 P, 1 Q, 2 R, 3 F of Py''+Qy'+Ry = F, or 4 dy/dx = f(x,y); 5 the substitution; 6 x0, 7 y0, 8 y'0 */
static bool t_fdsb(A)
{
    bool ok = true;
    cx X = c_sym(S_X), Y = c_sym(SY), Z = c_sym(SZ), c[4], f = 0, z0 = c_int(0);
    bool lin = a[0][0] || a[1][0] || a[2][0];
    if(!lin && !a[4][0]) return fail("Missing Value", "The numbers in front of y'', y'\nand y, or dy/dx=", 0);
    if(lin && a[4][0]) return fail("Syntax ERROR", "One of the two ways only", 4);
    for(int i = 0; i < 4; i++) { c[i] = a[i][0] ? fparse(a[i], i, &ok, false) : z0; if(!ok) return false; if(!c_free_of(c[i], SY)) return fail("Syntax ERROR", "Leave y out: only what is in\nfront of it", i); }
    if(a[4][0]) f = fparse(a[4], 4, &ok, false);
    if(!ok) return false;
    if(!a[5][0]) return fail("Missing Value", "The substitution: x=e^T,\nY=xZ, Z=1/Y", 5);
    cx sb = fparse(a[5], 5, &ok, false);
    if(!ok) return false;
    if(c_type(sb) != C_REL) return fail("Syntax ERROR", "The substitution: x=e^T,\nY=xZ, Z=1/Y", 5);
    cx x0 = a[6][0] ? fparse(a[6], 6, &ok, false) : 0, y0 = a[7][0] ? fparse(a[7], 7, &ok, false) : 0, d0 = a[8][0] ? fparse(a[8], 8, &ok, false) : 0;
    if(!ok) return false;
    if(!x0 != !y0) return fail("Missing Value", "Both start values, or neither", x0 ? 7 : 6);
    bool second = lin && !c_is(c[0], 0), hadT = !c_free_of(sb, ST_);
    /* y at two places: the general solution, then its constants from both */
    cx xa = 0, ya = 0, xb = 0, yb = 0;
    if(a[9][0] || a[10][0]) {
        if(!second || !x0 || d0 || !a[9][0] || !a[10][0]) return fail("Missing Value", second ? "x0, y0, x1 and y1 (no dy/dx)" : "Two places: only with d" SQ "y/dx" SQ, !a[9][0] ? 9 : !a[10][0] ? 10 : 6);
        xb = fparse(a[9], 9, &ok, false); yb = fparse(a[10], 10, &ok, false);
        if(!ok) return false;
        xa = x0; ya = y0; x0 = y0 = 0;
    }
    if(second && x0 && !d0) return fail("Missing Value", "dy/dx at the start, or y at\nanother x", 8);
    for(int s = 20; s < 23 && !hadT; s++) if(c_free_of(sb, SZ) && !c_free_of(sb, s)) {      /* the question's own letter: Y=xU */
        sb = cas_subst(sb, s, Z);
        flf("(Z is the question's %c)", 'u' + s - 20);
    }
    if(!hadT && c_free_of(sb, SZ)) return fail("Syntax ERROR", "In Z (the new y), or T (the\nnew x): Y=xZ, x=e^T", 5);
    cx eq = c_sub(c_arg(sb, 0), c_arg(sb, 1)), res = 0;
    bool two = false;                       /* y = +-..: both of them solutions */
    #define ROOT1(v, e, sy) { v = lin1(e, sy); if(!v) { cx z_ = cas_solve(c_rel(R_EQ, e, z0), sy); if(cas_error) { cas_error = 0; z_ = 0; } if(z_ && c_type(z_) == C_LIST) z_ = c_n(z_) ? c_arg(z_, c_n(z_) - 1) : 0; if(z_ && c_type(z_) == C_REL) z_ = c_arg(z_, 1); v = z_; } cas_work_reset(); }
    if(hadT) {                              /* a new x: x = h(t) */
        cx h, k, h1, h2, i1;
        ROOT1(h, eq, S_X)
        ROOT1(k, eq, ST_)
        if(!h || !k || !c_free_of(h, S_X) || !c_free_of(k, ST_)) return fail("Math ERROR", "x can't be found from it: x=e^T", 5);
        h1 = sm(cas_diff(h, ST_)); h2 = sm(cas_diff(h1, ST_)); i1 = sm(c_div(c_int(1), h1));
        head("The derivatives in t");
        fw("x = " R0 ", so " FRA("dx", "dt") " = " R1, h, h1);
        fw(FRA("dy", "dx") " = " FRA("dy", "dt") "\xb9" FRA("dx", "dt") " = " R0 FRA("dy", "dt"), i1);
        cx p[4];
        for(int i = 0; i < 4; i++) p[i] = lin ? cas_subst(c[i], S_X, h) : z0;
        if(!lin) {                          /* dy/dx = f(x, y) */
            cx g = sm(c_mul(cas_subst(f, S_X, h), h1)), q1 = sm(cas_diff(g, SY));
            next_part();
            head("The new equation");
            fw(FRA("dy", "dt") " = " R0, g);
            if(!c_free_of(q1, SY)) return fail("Math ERROR", "Only when it becomes linear", 4);
            p[1] = c_int(1); p[2] = sm(c_neg(q1)); p[3] = sm(cas_subst(g, SY, z0));
        }
        else {
            cx a2 = sm(c_mul(i1, i1)), b2 = sm(c_neg(c_mul(h2, c_powi(i1, 3)))), m;
            if(second) { cx r[2]; char t[110]; snprintf(t, sizeof t, FRA("d" SQ "y", "dx" SQ) " = %s", lin_txt((cx const[]){ a2, b2 }, (char const *const[]){ FRA("d" SQ "y", "dt" SQ), FRA("dy", "dt") }, 2, r)); fw(t, r[0], r[1]); }
            cx q[4] = { sm(c_mul(p[0], a2)), sm(c_add(c_mul(p[1], i1), c_mul(p[0], b2))), sm(p[2]), sm(p[3]) };
            m = second ? q[0] : q[1];
            next_part();
            head("The new equation");
            for(int i = 0; i < 4; i++) { p[i] = sm(cas_expand(q[i])); }
            if(!c_free_of(m, ST_)) for(int i = 0; i < 4; i++) p[i] = sm(cas_expand(c_div(q[i], m)));
            cx r[4]; char t[120];
            snprintf(t, sizeof t, "%s = \x06" "3", lin_txt(p, (char const *const[]){ FRA("d" SQ "y", "dt" SQ), FRA("dy", "dt"), "y" }, 3, r));
            fw(t, r[0], r[1], r[2], p[3]);
        }
        if(cas_error) return fail("Math ERROR", NULL, 5);
        cx t0 = x0 ? sm(cas_subst(k, S_X, x0)) : 0, e0 = d0 ? sm(c_mul(d0, cas_subst(h1, ST_, t0))) : 0;
        if(x0) { fw(second ? "x = " R0 ": t = " R1 ", and " FRA("dy", "dt") " = " R2 : "x = " R0 ": t = " R1, x0, t0, e0 ? e0 : z0); }
        next_part();
        for(int i = 0; i < 4; i++) p[i] = cas_subst(p[i], ST_, X);
        map_dep = "y"; map_ind = "t"; de_when = 0; de_sol = 0;
        bool good = second ? de_second(p[0], p[1], p[2], p[3], x0 ? t0 : z0, y0, e0, 0, false) : de_first(p[1], p[2], p[3], t0, y0, x0 != 0, false);
        map_dep = NULL;
        if(!good) return false;
        res = de_sol ? cas_subst(de_sol, S_X, k) : 0;
        next_part();
        head("Back to x");
        fw("t = " R0, k);
    }
    else {                                  /* a new y */
        cx g, k;
        ROOT1(k, eq, SZ)                    /* z = k(x, y) */
        ROOT1(g, eq, SY)                    /* y = g(x, z) */
        cx gs = cas_solve(c_rel(R_EQ, eq, z0), SY);        /* of two (y = +-1/root z): the one the start value has, else the positive one */
        cas_work_reset();
        cas_error = 0;
        cx sz = k && x0 ? sm(cas_subst(cas_subst(k, S_X, x0), SY, y0)) : 0;
        for(int i = 0; k && gs && c_type(gs) == C_LIST && i < c_n(gs); i++) {
            cx v = c_arg(gs, i);
            if(c_type(v) == C_REL) v = c_arg(v, 1);
            double q = sz ? fval(cas_subst(cas_subst(v, S_X, x0), SZ, sz)) - fval(y0) : lev(cas_subst(v, SZ, c_int(1)), S_X, 1);
            if(sz ? fabs(q) < 1e-9 : q > 0) g = v;
        }
        two = gs && c_type(gs) == C_LIST && c_n(gs) == 2;
        if(!k || !g || !c_free_of(g, SY) || !c_free_of(k, SZ)) return fail("Math ERROR", "y can't be found from it: Y=xZ", 5);
        cx gx = sm(cas_diff(g, S_X)), gz = sm(cas_diff(g, SZ));
        head("The derivatives");
        if(second) {
            if(!c_free_of(gz, SZ)) return fail("Math ERROR", "y'': only with y = (something\nin x) times z", 5);
            cx u = gz, w = sm(cas_subst(g, SZ, z0)), u1 = sm(cas_diff(u, S_X)), u2 = sm(cas_diff(u1, S_X)), w1 = cas_diff(w, S_X), w2 = cas_diff(w1, S_X), r[4], p[4];
            char t[120];
            fw("y = " R0, g);
            snprintf(t, sizeof t, FRA("dy", "dx") " = %s", lin_txt((cx const[]){ u, u1, w1 }, (char const *const[]){ FRA("dz", "dx"), "z", "" }, 3, r)); fw(t, r[0], r[1], r[2]);
            snprintf(t, sizeof t, FRA("d" SQ "y", "dx" SQ) " = %s", lin_txt((cx const[]){ u, sm(c_mul(c_int(2), u1)), u2, w2 }, (char const *const[]){ FRA("d" SQ "z", "dx" SQ), FRA("dz", "dx"), "z", "" }, 4, r)); fw(t, r[0], r[1], r[2], r[3]);
            p[0] = c_mul(c[0], u); p[1] = c_add(c_mul(c_mul(c_int(2), c[0]), u1), c_mul(c[1], u)); p[2] = c_add(c_add(c_mul(c[0], u2), c_mul(c[1], u1)), c_mul(c[2], u));
            p[3] = c_sub(c[3], c_add(c_add(c_mul(c[0], w2), c_mul(c[1], w1)), c_mul(c[2], w)));
            cx m = sm(p[0]);
            for(int i = 0; i < 4; i++) { p[i] = sm(cas_expand(sm(p[i]))); if(!c_free_of(m, S_X)) p[i] = sm(cas_expand(sm(cas_together(c_div(p[i], m))))); }
            next_part();
            head("The new equation");
            snprintf(t, sizeof t, "%s = \x06" "3", lin_txt(p, (char const *const[]){ FRA("d" SQ "z", "dx" SQ), FRA("dz", "dx"), "z" }, 3, r)); fw(t, r[0], r[1], r[2], p[3]);
            if(cas_error) return fail("Math ERROR", NULL, 5);
            cx s0 = 0, e0 = 0;
            if(x0) { s0 = sm(cas_subst(cas_subst(k, S_X, x0), SY, y0)); e0 = sm(c_div(c_sub(d0, c_add(c_mul(cas_subst(u1, S_X, x0), s0), cas_subst(w1, S_X, x0))), cas_subst(u, S_X, x0))); fw("At x = " R0 ": z = " R1 ", " FRA("dz", "dx") " = " R2, x0, s0, e0); }
            next_part();
            map_dep = "z"; map_ind = "x"; de_when = 0; de_sol = 0;
            bool good = de_second(p[0], p[1], p[2], p[3], x0 ? x0 : z0, s0, e0, 0, false);
            map_dep = NULL;
            if(!good) return false;
        }
        else {
            if(lin) f = sm(c_div(c_sub(c[3], c_mul(c[2], Y)), c[1]));
            /* y' = gx + gz z' (y given), or z' = kx + ky y' */
            cx zp;
            bool ye = !c_cmp(c_arg(sb, 0), Y);
            if(ye) {
                cx r[2]; char t[110];
                snprintf(t, sizeof t, "y = \x06" "2, so " FRA("dy", "dx") " = %s", lin_txt((cx const[]){ gx, gz }, (char const *const[]){ "", FRA("dz", "dx") }, 2, r));
                fw(t, r[0], r[1], g);
                zp = sm(c_div(c_sub(cas_subst(f, SY, g), gx), gz));
                next_part();
                head("The new equation");
                snprintf(t, sizeof t, "%s = \x06" "2", lin_txt((cx const[]){ gx, gz }, (char const *const[]){ "", FRA("dz", "dx") }, 2, r));
                fw(t, r[0], r[1], sm(cas_subst(f, SY, g)));
            }
            else {
                cx kx = sm(cas_diff(k, S_X)), ky = sm(cas_diff(k, SY));
                cx r[2]; char t[110];
                snprintf(t, sizeof t, "z = \x06" "2, so " FRA("dz", "dx") " = %s", lin_txt((cx const[]){ kx, ky }, (char const *const[]){ "", FRA("dy", "dx") }, 2, r));
                fw(t, r[0], r[1], k);
                zp = sm(cas_expand(cas_subst(sm(cas_expand(c_add(kx, c_mul(ky, f)))), SY, g)));
                next_part();
                head("The new equation");
                fw(FRA("dy", "dx") " = " R0, f);
            }
            if(cas_error || !zp) return fail("Math ERROR", NULL, 5);
            zp = sm(cas_expand(zp));
            fw(FRA("dz", "dx") " = " R0, zp);
            cx s0 = x0 ? sm(cas_subst(cas_subst(k, S_X, x0), SY, y0)) : 0;
            if(x0) fw("At x = " R0 ": z = " R1, x0, s0);
            cx q1 = sm(cas_expand(cas_diff(zp, SZ)));
            next_part();
            if(c_free_of(q1, SZ) && !c_is(q1, 0)) {     /* linear in z */
                map_dep = "z"; map_ind = "x"; de_when = 0; de_sol = 0;
                bool good = de_first(c_int(1), sm(c_neg(q1)), sm(cas_expand(cas_subst(zp, SZ, z0))), x0, s0, x0 != 0, false);
                map_dep = NULL;
                if(!good) return false;
            }
            else {                          /* the variables apart: dz/G(z) = H(x) dx */
                cx f1 = cas_factor(sm(cas_together(zp))), gz_ = c_int(1), hx = c_int(1);
                if(!f1 || cas_error) return fail("Math ERROR", NULL, 5);
                for(int i = 0; i < (c_type(f1) == C_MUL ? c_n(f1) : 1); i++) { cx u = c_type(f1) == C_MUL ? c_arg(f1, i) : f1; if(c_free_of(u, SZ)) hx = c_mul(hx, u); else if(c_free_of(u, S_X)) gz_ = c_mul(gz_, u); else return fail("Math ERROR", "The new equation has no exact\nsolution here", 5); }
                head("Separate the variables");
                cx iv = sm(c_div(c_int(1), gz_));
                fw(INTG R0 "dz = " INTG R1 "dx", iv, hx);
                cas_work_reset();
                cx G = cas_integrate(cas_subst(iv, SZ, X), S_X), Hh = cas_integrate(hx, S_X);
                cas_work_reset();
                if(!G || !Hh || cas_error) return fail("Math ERROR", "No exact integral found", 5);
                G = cas_subst(G, S_X, Z);
                fw(R0 " = " R1 "+c", G, Hh);
                cx C = c_sym(2), rhs = c_add(Hh, C);
                if(x0) { C = sm(c_sub(cas_subst(G, SZ, s0), cas_subst(Hh, S_X, x0))); if(!isfinite(fval(C))) return fail("Math ERROR", "No value at the start", 6); fw("x = " R0 ", z = " R1 ": c = " R2, x0, s0, C); rhs = c_add(Hh, C); }
                next_part();
                head("Back to y");
                cx sol = c_rel(R_EQ, sm(cas_subst(G, SZ, k)), rhs), v;
                fw("z = " R0 ": " R1 " = " R2, k, c_arg(sol, 0), rhs);
                cx zz = cas_solve(c_rel(R_EQ, cas_subst(G, SZ, Z), rhs), SZ);
                bool pm = zz && c_type(zz) == C_LIST && c_n(zz) == 2;
                for(int i = pm ? 1 : 0; zz && c_type(zz) == C_LIST && i >= 0; i--) {     /* z = +-: the start value's, else the positive one */
                    cx q = c_arg(zz, i);
                    if(c_type(q) == C_REL) q = c_arg(q, 1);
                    double w = x0 ? fval(cas_subst(q, S_X, x0)) - fval(s0) : lev(q, S_X, 1.1);
                    if(!pm || !i || (x0 ? fabs(w) < 1e-9 : w > 0)) { zz = q; break; }
                }
                if(zz && c_type(zz) == C_REL) zz = c_arg(zz, 1);
                cas_work_reset();
                v = zz && !cas_error && c_free_of(zz, SZ) ? shortest(sm(cas_subst(g, SZ, zz))) : 0;
                cas_error = 0;
                bool good = v != 0;
                if(v) {                     /* it fits the first equation (c as a number) */
                    cx chk = c_sub(cas_diff(v, S_X), cas_subst(f, SY, v));
                    int m = 0;
                    for(int i = 0; i < 8; i++) { double w = lev(chk, S_X, 0.4 + 0.61 * i); if(isfinite(w)) { m++; if(fabs(w) > 1e-6) good = false; } }
                    good = good && m && !cas_error;
                    cas_error = 0;
                }
                pm = pm && !x0 && c_is(sm(cas_subst(g, SZ, z0)), 0);
                if(good) { fw(pm ? "y = \xe5\xbe" R0 : "y = " R0, v); fa(plab(pm ? "y=\xe5\xbe" : "y="), R0, v); }
                else { fa(plab(""), R0 " = " R1, c_arg(sol, 0), rhs); }
                return !cas_error || fail("Math ERROR", NULL, 5);
            }
        }
        res = de_sol ? cas_subst(g, SZ, de_sol) : 0;
        next_part();
        head("Back to y");
        fw("y = " R0, g);
    }
    if(!res || cas_error) return fail("Math ERROR", "No solution found", 5);
    res = cas_subst(res, S_C, c_sym(2));
    cx r = shortest(sm(res));
    if(!near_eq(r, res, S_X)) { r = res; }
    cas_error = 0;
    /* by numbers, in the equation as it was given */
    cx d1 = cas_diff(r, S_X), d2 = cas_diff(d1, S_X), chk = lin ? c_sub(c_add(c_add(c_mul(c[0], d2), c_mul(c[1], d1)), c_mul(c[2], r)), c[3]) : c_sub(d1, cas_subst(f, SY, r));
    int m = 0;
    for(int i = 0; i < 8; i++) { double w = lev(chk, S_X, 0.37 + 0.43 * i); if(isfinite(w)) { m++; if(fabs(w) > 1e-6) return fail("Math ERROR", "No solution found", 5); } }
    if(!m) return fail("Math ERROR", "No solution found", 5);
    if(xa) {
        int p = fletter(r, -1), q = p < 0 ? -1 : fletter(r, p);
        cx va, vb, e1 = sm(cas_subst(r, S_X, xa)), e2 = sm(cas_subst(r, S_X, xb));
        fw("y = " R0, r);
        next_part();
        head("The two values given");
        fw("x = " R0 ": " R1 " = " R2, xa, e1, ya);
        fw("x = " R0 ": " R1 " = " R2, xb, e2, yb);
        if(q < 0 || cas_error || !lin_solve(cas_expand(c_sub(e1, ya)), cas_expand(c_sub(e2, yb)), p, q, &va, &vb)) return fail("Math ERROR", "No constants fit both", 9);
        fw(R0 " = " R1 ", " R2 " = " R3, c_sym(p), va, c_sym(q), vb);
        r = sm(cas_subst(cas_subst(r, p, va), q, vb));
    }
    two = two && !x0;
    fw(two ? "y = \xe5\xbe" R0 : "y = " R0, r);
    fa(plab(two ? "y=\xe5\xbe" : "y="), R0, r);
    return !cas_error || fail("Math ERROR", NULL, 5);
}

//--- Cayley-Hamilton -----------------------------------------------------------------------

static fm_t fm_lin(fm_t const *const *m, cx const *c, int n)
{
    fm_t o = *m[0];
    for(int i = 0; i < o.r * o.c; i++) { cx s = c_int(0); for(int j = 0; j < n; j++) s = c_add(s, c_mul(c[j], m[j]->m[i])); o.m[i] = sm(cas_expand(s)); }
    return o;
}
/* 0-2 the rows of M, 3 the power wanted */
static bool t_fch(A)
{
    fm_t M, I;
    if(!mat_read(a, 0, &M)) return false;
    if(M.r < 2 || M.r != M.c) return fail("Dimension ERROR", "2 rows of 2 or 3 rows of 3", M.r < 2 ? 1 : 0);
    int n = M.r;
    bool ok = true;
    cx nn = a[3][0] ? fparse(a[3], 3, &ok, false) : 0, L = c_sym(S_F0 + 14), p[4];
    int64_t N = 0;
    if(!ok) return false;
    if(nn && (!c_integer(nn, &N) || N < -6 || N > 40)) return fail("Range ERROR", "Power: a whole number to 40", 3);
    char const *was = cas_slot_name[14];
    I = M;
    for(int i = 0; i < n * n; i++) I.m[i] = c_int(i / n == i % n);
    fm_t B = M;
    for(int i = 0; i < n; i++) B.m[i * n + i] = c_sub(M.m[i * n + i], L);
    cx d = cas_expand(det_of(&B));
    if(n % 2) d = cas_expand(c_neg(d));
    if(cas_poly(d, S_F0 + 14, p, 3) != n || cas_error) return fail("Math ERROR", NULL, 0);
    cas_slot_name[14] = LAM;
    head("Characteristic equation");
    mw("M = #", &M);
    fl("det(M-" LAM "I) = 0:");
    mw("det#", &B);
    fw(R0 " = 0", d);
    fa(plab(""), R0 " = 0", d);
    cas_slot_name[14] = was;
    next_part();
    head("Cayley-Hamilton");
    fl("M satisfies its own characteristic equation");
    cx r[4], c[4];                          /* M^n = c[1] M^2 + c[2] M + c[3] I (n = 3), c[2] M + c[3] I (n = 2) */
    for(int i = 0; i < n; i++) c[i] = sm(c_neg(p[n - 1 - i]));
    static char const *const nm3[3] = { "M" SQ, "M", "I" };
    char t[120];
    snprintf(t, sizeof t, n == 3 ? "M\xe5\xc3" " = %s" : "M" SQ " = %s", lin_txt(c, nm3 + 3 - n, n, r));
    fw(t, r[0], r[1], n == 3 ? r[2] : r[0]);
    fa(plab(""), t, r[0], r[1], n == 3 ? r[2] : r[0]);
    fm_t M2 = fm_mul(&M, &M), M3 = fm_mul(&M2, &M);
    mw("M" SQ " = #", &M2);
    fm_t const *pw[3] = { &M2, &M, &I }, *const *b = (fm_t const *const *)(pw + 3 - n);
    fm_t chk = fm_lin(b, c, n);
    if(!mat_same(&chk, n == 3 ? &M3 : &M2)) return fail("Math ERROR", NULL, 0);
    if(n == 3) mw("so M\xe5\xc3" " = #", &chk);
    next_part();
    head("The inverse from it");
    if(c_is(p[0], 0)) { fl("det M = 0: M has no inverse"); answer_text(plab("No inverse")); }
    else {                                  /* times M^-1: M^(n-1)+.. = -p0 M^-1 */
        cx q[3], den = sm(c_neg(p[0]));
        for(int i = 0; i < n; i++) q[i] = p[n - i];
        fl("Multiply every term by M" INV1 ":");
        snprintf(t, sizeof t, "%s = \x06" "%d" "M" INV1, lin_txt(q, nm3 + 3 - n, n, r), n); r[n] = den;
        if(n == 3) fw(t, r[0], r[1], r[2], r[3]); else fw(t, r[0], r[1], r[2]);
        cx s[3];
        for(int i = 0; i < n; i++) s[i] = c_div(q[i], den);
        fm_t iv = fm_lin(b, s, n), one = fm_mul(&iv, &M);
        if(!mat_same(&one, &I)) return fail("Math ERROR", NULL, 0);
        mw("M" INV1 " = #", &iv);
        ma(plab(""), "M" INV1 " = #", &iv);
    }
    if(nn && (N > 1 || N < 0)) {
        next_part();
        head("The power");
        cx v[3] = { c_int(0), c_int(0), c_int(0) };    /* M^k by M^(n-1).. I */
        v[n - 2] = c_int(1);                /* M */
        if(N > 0) for(int k = 2; k <= N; k++) {
            cx top = v[0], w[3];
            for(int i = 0; i < n; i++) w[i] = sm(cas_expand(c_add(c_mul(top, c[i]), i + 1 < n ? v[i + 1] : c_int(0))));
            memcpy(v, w, sizeof w);
            if(k >= n && (k <= n + 5 || k == N)) {
                snprintf(t, sizeof t, "M\x04%d\x03 = %s", k, lin_txt(v, nm3 + 3 - n, n, r));
                fw(t, r[0], r[1], n == 3 ? r[2] : r[0]);
            }
            else if(k == n + 6) fl("... each one times M, with the line for the highest power put in");
        }
        else {                              /* M^-k: M^-1's line again and again */
            cx den = sm(c_neg(p[0])), iv[3];
            if(c_is(p[0], 0)) return fail("Math ERROR", "M has no inverse", 3);
            v[n - 2] = c_int(0); v[n - 1] = c_int(1);
            for(int i = 0; i < n; i++) iv[i] = sm(c_div(p[n - i], den));
            for(int k = 1; k <= -N; k++) {
                cx low = v[n - 1], w[3];
                for(int i = 0; i < n; i++) w[i] = sm(cas_expand(c_add(c_mul(low, iv[i]), i ? v[i - 1] : c_int(0))));
                memcpy(v, w, sizeof w);
                snprintf(t, sizeof t, "M\x04-%d\x03 = %s", k, lin_txt(v, nm3 + 3 - n, n, r));
                fw(t, r[0], r[1], n == 3 ? r[2] : r[0]);
            }
        }
        snprintf(t, sizeof t, "M\x04%d\x03 = %s", (int)N, lin_txt(v, nm3 + 3 - n, n, r));
        fa(plab(""), t, r[0], r[1], n == 3 ? r[2] : r[0]);
        fm_t R = fm_lin(b, v, n);
        snprintf(t, sizeof t, "M^%d = #", (int)N);
        mw(t, &R); ma("", t, &R);
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- The transformation w = f(z) -----------------------------------------------------------

/* F(x, y) = 0 of a locus typed in z, x and y */
static cx zlocus(char const *s, int f, bool *ok)
{
    cx e = fparse(s, f, ok, true);
    if(!*ok) return 0;
    if(c_type(e) != C_REL) { *ok = fail("Syntax ERROR", "An equation: |Z|=2, Y=x, x=1", f); return 0; }
    if(c_free_of(e, SZ)) return c_sub(c_arg(e, 0), c_arg(e, 1));
    bool g1 = false, g2 = false;
    cz_t P, Q;
    cx c1, c2, X = c_sym(S_X), Y = c_sym(SY), l = c_arg(e, 0), r = c_arg(e, 1);
    if(!loc_side(l, &g1, &P, &c1)) { cx t = l; l = r; r = t; cas_error = 0; }
    cas_error = 0;
    if(!loc_side(l, &g1, &P, &c1) || g1) { *ok = fail("Syntax ERROR", "An equation: |Z|=2, Y=x, x=1", f); return 0; }
    cx d1 = c_mul(c_mul(c1, c1), c_add(c_powi(c_sub(X, P.r), 2), c_powi(c_sub(Y, P.i), 2)));
    if(c_free_of(r, SZ)) return c_sub(d1, c_mul(r, r));
    if(!loc_side(r, &g2, &Q, &c2) || g2) { *ok = fail("Syntax ERROR", "An equation: |Z|=2, Y=x, x=1", f); return 0; }
    return c_sub(d1, c_mul(c_mul(c2, c2), c_add(c_powi(c_sub(X, Q.r), 2), c_powi(c_sub(Y, Q.i), 2))));
}
/* a circle or line in the letters x and y (shown as u and v) */
static bool zl_say(cx F, char const *what)
{
    cx X = c_sym(S_X), Y = c_sym(SY), z = c_int(0), D = cas_expand(F), q = sm(c_div(cas_diff(cas_diff(D, S_X), S_X), c_int(2))), qy = sm(c_div(cas_diff(cas_diff(D, SY), SY), c_int(2)));
    if(cas_error || !c_free_of(q, S_X) || !c_free_of(q, SY) || !same(q, qy)) { cas_error = 0; return false; }
    if(c_is(q, 0)) {
        cx a1 = sm(cas_diff(D, S_X)), b1 = sm(cas_diff(D, SY)), k = sm(cas_subst(cas_subst(D, S_X, z), SY, z));
        if(cas_error || !c_free_of(a1, S_X) || !c_free_of(a1, SY) || !c_free_of(b1, S_X) || !c_free_of(b1, SY)) { cas_error = 0; return false; }
        if(c_is(b1, 0)) { cx v = sm(c_div(c_neg(k), a1)); fwm("The line x = " R0, v); fa(plab(what), "line u = " R0, v); }
        else {
            cx y = sm(cas_expand(c_div(c_neg(c_add(c_mul(a1, X), k)), b1)));
            fwm("The line y = " R0, y);
            cx r[2]; char t[80];
            snprintf(t, sizeof t, "line v = %s", c_is(y, 0) ? "0" : lin_txt((cx const[]){ sm(c_div(c_neg(a1), b1)), sm(c_div(c_neg(k), b1)) }, (char const *const[]){ "u", "" }, 2, r));
            fa(plab(what), t, r[0], r[1]);
        }
        return true;
    }
    D = cas_expand(sm(c_div(D, q)));
    cx h = sm(c_div(cas_subst(cas_subst(cas_diff(D, S_X), S_X, z), SY, z), c_int(-2))), k = sm(c_div(cas_subst(cas_subst(cas_diff(D, SY), S_X, z), SY, z), c_int(-2)));
    cx r2 = sm(cas_expand(c_sub(c_add(c_mul(h, h), c_mul(k, k)), cas_subst(cas_subst(D, S_X, z), SY, z)))), test = cas_expand(c_sub(D, c_sub(c_add(c_powi(c_sub(X, h), 2), c_powi(c_sub(Y, k), 2)), r2)));
    if(cas_error || !c_is(sm(test), 0) || !(fval(r2) > 0)) { cas_error = 0; return false; }
    fwm(R0 " = 0", D);
    fwm(R0 " = " R1, c_add(c_powi(c_sub(X, h), 2), c_powi(c_sub(Y, k), 2)), r2);
    cx rad = sm(c_sqrt(r2));
    fw("A circle, centre " R0 ", radius " R1, c_add(h, c_mul(k, Ii())), rad);
    fa(plab(what), "circle"); fa("     ", "centre " R0, c_add(h, c_mul(k, Ii()))); fa("     ", "radius " R0, rad);
    return true;
}
/* 0 w in z, 1 where z is, 2 a region's point in z (none: no region) */
static bool t_fwpl(A)
{
    bool ok = true;
    cx e = fparse(a[0], 0, &ok, true), X = c_sym(S_X), Y = c_sym(SY), z = c_int(0), W = c_add(X, c_mul(Y, Ii()));
    if(!ok) return false;
    if(c_type(e) == C_REL) e = c_arg(e, 1);
    if(c_free_of(e, SZ)) return fail("Syntax ERROR", "In Z: (Z+1)/(Z-\x7f\x50)", 0);
    /* its fixed points, w = z */
    cx tg = sm(cas_together(e)), N = 0, D = c_int(1);
    for(int i = 0; tg && i < (c_type(tg) == C_MUL ? c_n(tg) : 1); i++) {
        cx u = c_type(tg) == C_MUL ? c_arg(tg, i) : tg;
        int64_t p;
        if(c_type(u) == C_POW && c_integer(c_arg(u, 1), &p) && p < 0) D = c_mul(D, c_powi(c_arg(u, 0), (int)-p));
        else N = N ? c_mul(N, u) : u;
    }
    if(!N) N = c_int(1);
    N = cas_expand(N); D = cas_expand(D);
    cx n[3], d[3];
    int dn = c_free_of(N, SZ) ? 0 : cas_poly(N, SZ, n, 2), dd = c_free_of(D, SZ) ? 0 : cas_poly(D, SZ, d, 2);
    if(!dn) n[0] = N;
    if(!dd) d[0] = D;
    if(cas_error || dn < 0 || dd < 0) { cas_error = 0; return fail("Math ERROR", "w: (aZ+b)/(cZ+d) or Z" SQ, 0); }
    map_dep = "v"; map_ind = "u";
    if(dn == 2 && !dd && c_is(n[1], 0)) {   /* w = a z^2 + b, a and b real */
        if(!a[1][0]) return fail("Missing Value", "Where z is: x=2, |Z|=3", 1);
        cx F = zlocus(a[1], 1, &ok), aa = sm(c_div(n[2], d[0])), b = sm(c_div(n[0], d[0]));
        if(!ok) return false;
        if(!isfinite(fval(aa)) || !isfinite(fval(b))) return fail("Math ERROR", "w: Z" SQ " with real numbers", 0);
        head("Real and imaginary parts");
        fl("z = x+" IU "y, w = u+" IU "v");
        cx u = c_add(c_mul(aa, c_sub(c_mul(X, X), c_mul(Y, Y))), b), v = c_mul(c_mul(c_int(2), aa), c_mul(X, Y));
        fw("u = " R0 ", v = " R1, u, v);
        next_part();
        head("Put in where z is");
        cx sx = c_free_of(F, SY) ? lin1(F, S_X) : 0, sy = !sx ? lin1(F, SY) : 0;
        if(sx && !c_is(sx, 0)) {            /* x = k: y = v/2ak */
            cx u1 = cas_subst(u, S_X, sx), v1 = cas_subst(v, S_X, sx), q = sm(c_div(Y, cas_diff(v1, SY))), r = sm(cas_expand(cas_subst(u1, SY, q)));
            fw("x = " R0 ": u = " R1 ", v = " R2, sx, u1, v1);
            fwm("so x = " R0, r);
            fl("a parabola");
            fa(plab("Parabola "), "u = " R0, cas_subst(r, SY, c_sym(21)));
            return !cas_error;
        }
        if(sy && c_free_of(sy, S_X) && !c_is(sy, 0)) {
            cx u1 = cas_subst(u, SY, sy), v1 = cas_subst(v, SY, sy), q = sm(c_div(Y, cas_diff(v1, S_X))), r = sm(cas_expand(cas_subst(u1, S_X, q)));
            fw("y = " R0 ": u = " R1 ", v = " R2, sy, u1, v1);
            fwm("so x = " R0, r);
            fl("a parabola");
            fa(plab("Parabola "), "u = " R0, cas_subst(r, SY, c_sym(21)));
            return !cas_error;
        }
        cx r2 = sm(cas_subst(cas_subst(cas_expand(c_sub(c_add(c_mul(X, X), c_mul(Y, Y)), F)), S_X, z), SY, z));
        if(!c_is(sm(cas_expand(c_sub(c_sub(c_add(c_mul(X, X), c_mul(Y, Y)), F), r2))), 0)) return fail("Math ERROR", "With Z" SQ ": x=k, Y=k or |Z|=k", 1);
        fw("|z| = " R0 ", so |z" SQ "| = " R1, sm(c_sqrt(r2)), r2);
        cx R = sm(c_mul(aa, r2));
        fw("A circle, centre " R0 ", radius " R1, b, R);
        fa(plab("Image: "), "circle"); fa("     ", "centre " R0, b); fa("     ", "radius " R0, R);
        return !cas_error;
    }
    if(dn > 1 || dd > 1) return fail("Math ERROR", "w: (aZ+b)/(cZ+d) or Z" SQ, 0);
    if(!dn) n[1] = z;
    if(!dd) d[1] = z;
    head("Fixed points: w = z");
    cx fp = cas_expand(c_sub(c_mul(c_sym(SZ), D), N)), fc[3];
    fw(R0 " = 0", fp);
    int fd = cas_poly(fp, SZ, fc, 2);
    if(fd == 1) { cx v = sm(c_div(c_neg(fc[0]), fc[1])); cz_t q; if(cz_of(v, &q)) v = cz_cx(q); fw("z = " R0, v); S->value(plab("Fixed point z="), v); }
    else if(fd == 2) {
        cz_t C0, C1, C2, q;
        cx ds = sm(cas_expand(c_sub(c_mul(fc[1], fc[1]), c_mul(c_int(4), c_mul(fc[2], fc[0])))));
        if(!cas_error && cz_of(ds, &C0) && cz_of(fc[1], &C1) && cz_of(fc[2], &C2)) {
            cx M_ = cz_mod(C0), p = sm(c_sqrt(sm(c_div(c_add(M_, C0.r), c_int(2))))), s = sm(c_sqrt(sm(c_div(c_sub(M_, C0.r), c_int(2)))));
            if(fval(C0.i) < 0) s = c_neg(s);
            for(int i = 0; i < (c_is(ds, 0) ? 1 : 2); i++) {
                cx rt = c_add(p, c_mul(s, Ii())), v = c_div(c_add(c_neg(fc[1]), i ? c_neg(rt) : rt), c_mul(c_int(2), fc[2]));
                if(cz_of(cas_expand(sm(v)), &q) || cz_of(v, &q)) { q.r = sm(cas_expand(q.r)); q.i = sm(cas_expand(q.i)); v = cz_cx(q); fw("z = " R0, v); S->value(i ? "     z=" : plab("Fixed: z="), v); }
            }
        }
        cas_error = 0;
    }
    cas_error = 0;
    if(!a[1][0]) return true;
    next_part();
    cx F = zlocus(a[1], 1, &ok);
    if(!ok) return false;
    head("z in terms of w");
    bool neg = c_is(n[1], 0);      /* (z = 1/w, not (-1)/(-w)) */
    if(neg) fw("w = " R0 ", so z = " FRA(R1, R2), e, sm(cas_expand(c_sub(n[0], c_mul(d[0], c_sym(22))))), c_mul(d[1], c_sym(22)));
    else fw("w = " R0 ", so z = " FRA(R1, R2), e, c_sub(c_mul(d[0], c_sym(22)), n[0]), c_sub(n[1], c_mul(d[1], c_sym(22))));
    cz_t T1, B1;
    cx num_ = cas_expand(c_sub(c_mul(d[0], W), n[0])), den = cas_expand(c_sub(n[1], c_mul(d[1], W)));
    if(!cz_of(num_, &T1) || !cz_of(den, &B1)) return fail("Math ERROR", "The numbers in w: exact", 0);
    cx m2 = sm(cas_expand(c_add(c_mul(B1.r, B1.r), c_mul(B1.i, B1.i))));
    cx xx = sm(cas_expand(c_add(c_mul(T1.r, B1.r), c_mul(T1.i, B1.i)))), yy = sm(cas_expand(c_sub(c_mul(T1.i, B1.r), c_mul(T1.r, B1.i))));
    fl("w = u+" IU "v, the bottom made real:");
    fwm("Re z = " FRA(R0, R1), xx, m2);
    fwm("Im z = " FRA(R0, R1), yy, m2);
    next_part();
    head("Put them in where z is");
    /* x^2+y^2 = |top|^2/|bottom|^2 keeps the powers low */
    cx q = sm(c_div(cas_diff(cas_diff(cas_expand(F), S_X), S_X), c_int(2))), qy = sm(c_div(cas_diff(cas_diff(cas_expand(F), SY), SY), c_int(2)));
    if(cas_error || !same(q, qy) || !c_free_of(q, S_X) || !c_free_of(q, SY)) return fail("Math ERROR", "z on a line or a circle", 1);
    cx rest = cas_expand(c_sub(F, c_mul(q, c_add(c_mul(X, X), c_mul(Y, Y))))), k0 = sm(cas_subst(cas_subst(rest, S_X, z), SY, z)), a1 = sm(cas_diff(rest, S_X)), b1 = sm(cas_diff(rest, SY));
    if(cas_error || !c_free_of(a1, S_X) || !c_free_of(a1, SY) || !c_free_of(b1, S_X) || !c_free_of(b1, SY)) return fail("Math ERROR", "z on a line or a circle", 1);
    cx t2 = sm(cas_expand(c_add(c_mul(T1.r, T1.r), c_mul(T1.i, T1.i))));
    cx G = cas_expand(c_add(c_add(c_mul(q, t2), c_mul(k0, m2)), c_add(c_mul(a1, xx), c_mul(b1, yy))));
    fwm("so " R0 " = 0", G);
    if(!zl_say(G, "Image: ")) return fail("Math ERROR", NULL, 1);
    if(a[2][0]) {                           /* which side */
        cz_t p;
        cx pt = fparse(a[2], 2, &ok, true);
        if(!ok) return false;
        if(!cz_of(pt, &p)) return fail("Syntax ERROR", "Point: a number, 2+\x7f\x50", 2);
        cx wp = sm(c_div(cas_expand(cas_subst(N, SZ, cz_cx(p))), cas_expand(cas_subst(D, SZ, cz_cx(p)))));
        cz_t w;
        if(cas_error || (!cz_of(wp, &w))) return fail("Math ERROR", "That point goes to infinity", 2);
        next_part();
        head("Which side");
        fw("z = " R0 " goes to w = " R1, pt, cz_cx(w));
        fw("so shade the side of the image with " R0, cz_cx(w));
        fa(plab("Shade the side"), ""); fa("     ", "with w = " R0, cz_cx(w));
    }
    return !cas_error || fail("Math ERROR", NULL, 0);
}

