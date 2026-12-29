/* V200FMOPTS: Numerical Methods (OCR MEI Y434) and the numerical parts of the other boards' options, part of x_furth.c
   (x_fmopts.h's helpers). The tables are the spreadsheet columns the questions print: the approximations, their
   differences and the ratios of the differences, then what they say about the order and the digits that are sure. */

static char const *nv(double v) { static char b[12][28]; static int k; k = (k + 1) % 12; if(fabs(v) < 5e-13) v = 0; num(v, 10, b[k], sizeof b[k]); return b[k]; }
static char const *nr(double v) { static char b[4][20]; static int k; k = (k + 1) & 3; num(v, 5, b[k], sizeof b[k]); return b[k]; }
#define DGM "\xe5\x43"                      /* capital delta */
static double f_at(cx f, double x) { return lev(f, S_X, x); }
static bool num_opt(A, int i, double *v, double none) { *v = none; return !a[i][0] || value_of(a[i], v, i, "A number"); }
static bool num_need(A, int i, double *v, char const *why) { if(!a[i][0]) return fail("Missing Value", why, i); return value_of(a[i], v, i, "A number"); }
static cx fun_of(A, int i, char const *why) { bool ok = true; if(!a[i][0]) { fail("Missing Value", why, i); return 0; } cx f = fparse(a[i], i, &ok, false); if(ok && c_free_of(f, S_X) && !c_free_of(f, S_THETA)) f = cas_subst(f, S_THETA, c_sym(S_X)); if(ok && cas_error) ok = fail("Math ERROR", NULL, i); if(ok && fletter(f, -1) >= 0) ok = fail("Math ERROR", "Only x in it", i); return ok ? f : 0; }
/* a list of numbers */
static int num_list(A, int f, double *v, int max)
{
    char const *s = a[f];
    char b[200];
    int n = 0, L = (int)strlen(s);
    if(L > 1 && (s[0] == '{' || (s[0] == '(' && s[L - 1] == ')'))) { snprintf(b, sizeof b, "%s", s + 1); b[strlen(b) - 1] = 0; s = b; }
    while(*s) {
        cx e = cas_parse_arg(&s);
        double d = e && !cas_error ? fval(e) : NAN;
        if(!isfinite(d) || (*s && *s != ',')) { fail("Syntax ERROR", "Values: commas between them", f); return 0; }
        if(n >= max) { fail("Range ERROR", "Too many values", f); return 0; }
        v[n++] = d;
        if(*s) s++;
    }
    if(!n) fail("Missing Value", "Values: commas between them", f);
    return n;
}
/* the most decimal places a value of the list was typed with */
static int dec_of(char const *p)
{
    int cap = 0;
    for(; *p; p++) if(*p == '.') { int q = (int)strspn(p + 1, "0123456789"); if(q > cap) cap = q; }
    return cap;
}
/* v[0..n-1] with differences and ratios as rows; the last ratio in *r, true when it can be told */
static bool diff_rows(char const *nm, double const *v, int n, double *r)
{
    bool any = false;
    double p = NAN;
    for(int i = 0; i < n; i++) {
        double d = i ? v[i] - v[i - 1] : NAN, q = i > 1 ? d / p : NAN;
        if(!i) flf("%s = %s", nm, nv(v[0]));
        else if(i == 1 || !isfinite(q)) flf("%s, difference %s", nv(v[i]), nv(d));
        else { flf("%s, difference %s, ratio %s", nv(v[i]), nv(d), nr(q)); *r = q; any = true; }
        p = d;
    }
    return any;
}
/* how many decimal places x and y agree to when both are rounded */
static int agree_dp(double x, double y)
{
    int k = -1;
    for(int d = 0; d <= 10; d++) { double p = pow(10, d); if(floor(x * p + 0.5) == floor(y * p + 0.5)) k = d; else break; }
    return k;
}
static void dp_txt(double v, int d, char *o, int size) { ev_num_text(floor(v * pow(10, d) + 0.5) / pow(10, d), 15, '\x87', o, size); if(d > 0) { char *p = strchr(o, '.'); int k = p ? (int)strlen(p + 1) : 0; int n = (int)strlen(o); if(!p && n < size - 1) o[n++] = '.'; while(k < d && n < size - 1) { o[n++] = '0'; k++; } o[n] = 0; } }

//--- A root by iteration -------------------------------------------------------------------

static char const *nrb(double v)             /* in brackets when it is negative */
{
    static char o[4][40];
    static int k;
    char *p = o[k++ & 3];
    snprintf(p, 40, v < 0 ? "(%s)" : "%s", nr(v));
    return p;
}
/* 0 the method, 1 f(x) or g(x), 2 the first value, 3 the second, 4 steps, 5 the relaxation's lambda, 6 decimal places */
static bool t_nitr(A, uint8_t const *ch)
{
    int w = ch[0] < 6 ? ch[0] : 0;
    double x0, x1 = 0, st, lam, dp;
    cx f = fun_of(a, 1, w == 3 || w == 5 ? "g(x): from x=g(x)" : "f(x): from f(x)=0"), d1 = 0;
    if(!f) return false;
    if(!num_need(a, 2, &x0, w < 3 ? "The two values to start with" : "The value to start with")) return false;
    if(w < 3 && !num_need(a, 3, &x1, "The second value")) return false;
    if(!num_opt(a, 4, &st, 0) || !num_opt(a, 5, &lam, NAN) || !num_opt(a, 6, &dp, 5)) return false;
    if(st != floor(st) || st < 0 || st > 30) return fail("Range ERROR", "Steps: 1 to 30", 4);
    double wide = 0;                        /* the greatest error allowed, instead of decimal places */
    if(dp > 0 && dp < 1) { wide = dp; dp = 0; while(0.5 * pow(10, -dp) > wide * 1.0000001) dp++; }
    if(dp != floor(dp) || dp < 0 || dp > 9) return fail("Range ERROR", "0 to 9 decimal places", 6);
    if(w >= 3) { d1 = cas_diff(f, S_X); if(cas_error) return fail("Math ERROR", NULL, 1); }
    int max = st > 0 ? (int)st : w ? 30 : 40;
    double tol = 0.5 * pow(10, -dp) * (w < 3 || w == 4 ? 0.01 : 0.02);
    double *v = malloc(64 * sizeof *v);
    if(!v) return fail("Memory ERROR", NULL, -1);
    int n = 0;
    double root = NAN;
    bool good = true;
    if(w == 0 || w == 1) {
        double p = x0, q = x1, fp = f_at(f, p), fq = f_at(f, q);
        if(p > q) { double t = p; p = q; q = t; t = fp; fp = fq; fq = t; }
        if(!isfinite(fp) || !isfinite(fq)) { free(v); return fail("Math ERROR", "f has no value there", 2); }
        head("A change of sign");
        flf("f(%s) = %s, f(%s) = %s", nv(p), nv(fp), nv(q), nv(fq));
        if((fp < 0) == (fq < 0) && fp != 0 && fq != 0) { free(v); return fail("Math ERROR", "No change of sign between them", 3); }
        fl("One is negative, one positive and f is continuous: a root between them");
        next_part();
        head(w ? "False position" : "Bisection");
        if(w) fw("x = " FRA("af(b)-bf(a)", "f(b)-f(a)")); else fw("x = " FRA("a+b", "2") ", the half with the change of sign kept");
        double w0 = q - p;
        for(; n < max; ) {
            double x = w ? (p * fq - q * fp) / (fq - fp) : (p + q) / 2, fx = f_at(f, x);
            if(!isfinite(x) || !isfinite(fx)) { good = false; break; }
            if(n < 12 || n == max - 1) flf("%d: a=%s, b=%s, x=%s, f(x)=%s", n + 1, nv(p), nv(q), nv(x), nr(fx)); else if(n == 12) fl("...");
            v[n++] = x;
            if(fx == 0) break;
            if((fx < 0) == (fp < 0)) { p = x; fp = fx; } else { q = x; fq = fx; }
            if(!st && (w ? n > 1 && fabs(v[n - 1] - v[n - 2]) < tol * 0.01 : (q - p) / 2 < tol)) break;
        }
        if(!good) { free(v); return fail("Math ERROR", "f has no value there", 1); }
        root = v[n - 1];
        anf(plab(""), "x%s=%s", sub_n(n), nv(root));
        flf("The root is between %s and %s", nv(p), nv(q));
        anf("", "In (%s, %s)", nv(p), nv(q));
        if(!w) {
            next_part();
            head("How far out it can be");
            flf("Each step halves the interval: after %d the greatest error is %s\xb9" "2%s = %s", n, nv(w0), sup_n(n), nr(w0 / pow(2, n)));
            anf(plab(""), "Greatest error %s", nr(w0 / pow(2, n)));
            double need = wide ? wide : 0.5 * pow(10, -dp);
            int k = 0;
            while(w0 / pow(2, k) >= need && k < 60) k++;
            if(wide) { flf("%s\xb9" "2" "\xe5\xde < %s: 2" "\xe5\xde > %s, n > %s, so %d steps", nv(w0), nv(wide), nr(w0 / wide), nr(log2(w0 / wide)), k); fl("(taking the middle of the last interval: one fewer)"); anf("", "Error under %s: %d steps", nv(wide), k); }
            else flf("For %s decimal places it has to be under %s: %d steps", nv(dp), nr(need), k);
            if(!wide) anf("", "%s d.p.: %d steps", nv(dp), k);
        }
    }
    else {
        head(w == 2 ? "The secant method" : w == 3 ? "Fixed point iteration" : w == 4 ? "Newton-Raphson" : "Relaxation");
        double al = NAN;
        if(w == 2) fw("x" SN "\xe5\xdb" S1 " = " FRA("x" SN "\xe5\xdc" S1 "f(x" SN ")-x" SN "f(x" SN "\xe5\xdc" S1 ")", "f(x" SN ")-f(x" SN "\xe5\xdc" S1 ")"));
        else if(w == 3) fw("x" SN "\xe5\xdb" S1 " = g(x" SN "), g(x) = " R0, f);
        else if(w == 4) { fw("f'(x) = " R0, shortest(sm(d1))); fw("x" SN "\xe5\xdb" S1 " = x" SN "-" FRA("f(x" SN ")", "f'(x" SN ")")); }
        else {
            if(!isfinite(lam)) {            /* the best one: 1/(1-g'(root)) */
                double x = x0;
                for(int i = 0; i < 80; i++) { double g = f_at(f, x) - x, h = f_at(d1, x) - 1; if(!isfinite(g) || !isfinite(h) || !h) break; x -= g / h; }
                double gd = f_at(d1, x);
                if(isfinite(gd) && fabs(f_at(f, x) - x) < 1e-8 && gd != 1) { al = x; lam = floor(100 / (1 - gd) + 0.5) / 100; flf("The best " LAM " is 1\xb9(1-g'(root)): near the root g'(x) = %s, so %s", nr(gd), nr(1 / (1 - gd))); flf("Used here: " LAM " = %s", nv(lam)); anf(plab(""), "Best " LAM "=%s", nr(1 / (1 - gd))); }
                else { free(v); return fail("Missing Value", LAM ": the relaxation's number", 5); }
            }
            (void)al;
            fw("x" SN "\xe5\xdb" S1 " = (1-" LAM ")x" SN "+" LAM "g(x" SN "), " LAM " = " R0 ", g(x) = " R1, c_flt(lam), f);
        }
        v[n++] = x0;
        if(w == 2) v[n++] = x1;
        if(w == 2) flf("x\xe5\xd0 = %s, x" S1 " = %s", nv(x0), nv(x1)); else flf("x\xe5\xd0 = %s", nv(x0));
        while(n < max + (w == 2 ? 2 : 1)) {
            double x = v[n - 1], y;
            if(w == 2) { double p = v[n - 2], fp = f_at(f, p), fx = f_at(f, x); y = fp == fx ? NAN : (p * fx - x * fp) / (fx - fp); }
            else if(w == 3) y = f_at(f, x);
            else if(w == 4) y = x - f_at(f, x) / f_at(d1, x);
            else y = (1 - lam) * x + lam * f_at(f, x);
            if(!isfinite(y) || fabs(y) > 1e12) { good = false; break; }
            v[n++] = y;
            double d = y - x, e = n > 2 ? x - v[n - 3] : NAN;
            if(n < 16 || n == max + 1) {
                if(isfinite(e) && e && fabs(d) > 1e-13) flf("x%s = %s, difference %s, ratio %s", sub_n(n - 1), nv(y), nr(d), nr(d / e)); else flf("x%s = %s, difference %s", sub_n(n - 1), nv(y), nr(d));
            }
            else if(n == 16) fl("...");
            if(!st && fabs(d) < tol) break;
            if(fabs(d) < 1e-14) break;
        }
        if(!good || (!st && n > 3 && fabs(v[n - 1] - v[n - 2]) > fabs(v[1] - v[0]))) {
            fl("It does not settle down: it diverges");
            answer_text(plab("It diverges"));
            if(w == 3 || w == 5) { double x = x0; for(int i = 0; i < 80; i++) { double g = f_at(f, x) - x, h = f_at(d1, x) - 1; if(!isfinite(g) || !isfinite(h) || !h) break; x -= g / h; } double gd = f_at(d1, x); if(isfinite(gd) && fabs(f_at(f, x) - x) < 1e-8) { flf("Near the root %s: g'(x) = %s, not between -1 and 1", nv(x), nr(gd)); anf("", "g'(root)=%s", nr(gd)); } }
            free(v);
            return true;
        }
        root = v[n - 1];
        anf(plab(""), "x%s=%s", sub_n(n - 1), nv(root));
        next_part();
        head("How fast: the ratio of differences");
        int m = n;
        while(m > 3 && fabs(v[m - 1] - v[m - 2]) < 1e-9 * (1 + fabs(root))) m--;
        double r1 = m > 3 ? (v[m - 1] - v[m - 2]) / (v[m - 2] - v[m - 3]) : NAN, r0 = m > 4 ? (v[m - 2] - v[m - 3]) / (v[m - 3] - v[m - 4]) : NAN;
        if(w == 3 || w == 5) {
            double xr = root;                /* (the root itself, not only the last step: g' is worked out there) */
            for(int i = 0; i < 40; i++) { double g = f_at(f, xr) - xr, h = f_at(d1, xr) - 1; if(!isfinite(g) || !isfinite(h) || !h) break; xr -= g / h; }
            if(!isfinite(xr) || !(fabs(xr - root) < 5 * fabs(v[n - 1] - v[n - 2]))) xr = root;
            double gd = f_at(d1, xr), k = w == 5 ? 1 - lam + lam * gd : gd;
            bool away = n > 3 && fabs(v[n - 1] - v[n - 2]) > fabs(v[1] - v[0]);
            if(away || fabs(k) >= 1) {      /* some steps were asked for, but it does not settle */
                if(away) fl("The differences get larger: it does not settle down");
                flf(w == 5 ? "1-" LAM "+" LAM "g'(x) there is %s: not between -1 and 1" : "g'(x) there is %s: not between -1 and 1", nr(k));
                fl("so it does not converge to a root there. Try another g(x) or start");
                answer_text(plab("It does not converge"));
                free(v);
                return true;
            }
            if(isfinite(r1)) flf("The ratio is about %s, constant: first order convergence", nr(r1));
            flf(w == 5 ? "It is 1-" LAM "+" LAM "g'(root) = %s" : "It is g'(root) = %s", nr(k));
            flf("Between -1 and 1, so it converges%s", k < 0 ? ", going from side to side (a cobweb)" : " from one side (a staircase)");
            answer_text(plab(fabs(k) < 0.02 ? "Very fast: ratio near 0" : "First order")); anf("", "Ratio %s", nr(k));
            if(isfinite(r1) && fabs(r1) < 1) { double lim = v[m - 1] + (v[m - 1] - v[m - 2]) * r1 / (1 - r1); flf("Extrapolated to infinity: %s + %s\xa9%s\xb9(1-%s) = %s", nv(v[m - 1]), nrb(v[m - 1] - v[m - 2]), nrb(r1), nrb(r1), nv(lim)); anf("", "Extrapolated %s", nv(lim)); }
        }
        else if(w == 4) {
            if(isfinite(r0) && isfinite(r1)) flf("The ratios %s, %s go to 0: faster than first order", nr(r0), nr(r1));
            double e1 = v[m - 2] - v[m - 3], e2 = v[m - 1] - v[m - 2];
            if(m > 2 && e1) flf("Difference \xb9 (difference before it)" SQ " = %s: nearly constant, so second order", nr(e2 / (e1 * e1)));
            answer_text(plab("Second order"));
        }
        else { if(isfinite(r0)) flf("The ratios %s, %s go to 0: faster than first order (order about 1.62)", nr(r0), nr(r1)); answer_text(plab("Faster than first order")); }
    }
    next_part();
    head("In a spreadsheet");
    if(w < 2) {
        fl("A2: a, B2: b");
        fl(w ? "C2: =(A2*f(B2)-B2*f(A2))/(f(B2)-f(A2))" : "C2: =(A2+B2)/2");
        fl("A3: =IF(f(A2)*f(C2)>0,C2,A2)");
        fl("B3: =IF(f(A2)*f(C2)>0,B2,C2)");
    }
    else {
        fl(w == 2 ? "A2 and A3: the two values to start with" : "A2: the value to start with");
        fl(w == 2 ? "A4: =(A2*f(A3)-A3*f(A2))/(f(A3)-f(A2))" : w == 3 ? "A3: =g(A2)" : w == 4 ? "A3: =A2-f(A2)/f'(A2)" : "A3: =(1-L)*A2+L*g(A2), L the relaxation number");
        fl("Difference B3: =A3-A2. Ratio C4: =B4/B3");
    }
    fl("(f(A2): the function typed with A2 for x.) Copy the formulas down");
    next_part();
    head("The root to be sure of");
    int D = (int)dp;
    char t[40];
    /* f changes sign round the rounded value */
    cx F = w == 3 || w == 5 ? c_sub(c_sym(S_X), f) : f;
    double r = root;
    for(int i = 0; i < 4; i++) { double p = pow(10, D), c = floor(r * p + 0.5) / p, h = 0.5 / p, l = f_at(F, c - h), u = f_at(F, c + h);
        if(isfinite(l) && isfinite(u) && (l < 0) != (u < 0)) {
            dp_txt(r, D, t, sizeof t);
            flf(w == 3 || w == 5 ? "With f(x) = x-g(x): f(%s) = %s and f(%s) = %s" : "f(%s) = %s and f(%s) = %s", nv(c - h), nr(l), nv(c + h), nr(u));
            flf("A change of sign, so the root is %s to %d decimal places", t, D);
            anf(plab(""), "%s (%d d.p.)", t, D);
            free(v);
            return true;
        }
        if(D > 0) D--; else break;
    }
    fl("(more steps are needed to be sure of the digits)");
    free(v);
    return true;
}

//--- A sequence of approximations ----------------------------------------------------------

/* 0 the values, 1 the ratio to use */
/* cap: the decimal places the values were given to (no more of the limit can be sure) */
static void extrap(double const *v, int n, double r, int cap, double r0)    /* r0: the ratio one step sooner */
{
    double d = v[n - 1] - v[n - 2], lim = v[n - 1] + d * r / (1 - r);
    next_part();
    head("Extrapolate to infinity");
    fl("The differences to come are d\xa9r, d\xa9r" SQ ", ...: they add up to dr\xb9(1-r)");
    flf("%s + %s\xa9%s\xb9(1-%s) = %s", nv(v[n - 1]), nrb(d), nrb(r), nrb(r), nv(lim));
    anf(plab(""), "Limit %s", nv(lim));
    int k = agree_dp(v[n - 1], lim);
    if(n > 2) { double l0 = v[n - 2] + (v[n - 2] - v[n - 3]) * r0 / (1 - r0); int k0 = isfinite(l0) ? agree_dp(l0, lim) : -1; if(r0 != r && isfinite(r0)) flf("One step sooner (ratio %s) it gives %s", nr(r0), nv(l0)); else if(isfinite(l0)) flf("One step sooner the same gives %s", nv(l0)); if(k0 > k) k = k0; }
    if(k > cap) k = cap;
    if(k >= 0) { char t[40]; dp_txt(lim, k, t, sizeof t); flf("They agree to %d decimal place%s: %s is secure", k, k == 1 ? "" : "s", t); anf("", "%s (%d d.p.) is secure", t, k); }
}
static bool t_nseq(A)
{
    double v[24], r = NAN, u;
    bool own = false;                       /* the ratio is the values' own */
    int n = num_list(a, 0, v, 24);
    if(!n) return false;
    if(n < 2) return fail("Missing Value", "Two values or more", 0);
    if(!num_opt(a, 1, &u, NAN)) return false;
    head("Differences and their ratios");
    bool any = diff_rows("Values", v, n, &r);
    if(isfinite(u) && (u <= -1 || u >= 1)) return fail("Range ERROR", "Between -1 and 1", 1);
    if(!any && !isfinite(u)) return fail("Missing Value", "Three values, or the ratio", 1);
    if(any) {
        double r0 = n > 3 ? (v[n - 2] - v[n - 3]) / (v[n - 3] - v[n - 4]) : NAN;
        anf(plab(""), "Last ratio %s", nr(r));
        next_part();
        head("What the ratio says");
        static struct { double r; char const *t; } const kn[] = { { 0.0625, "1\xb9" "16: Simpson's rule, fourth order" }, { 0.25, "1\xb9" "4: second order (mid-point, trapezium rule, central difference)" }, { 0.5, "1\xb9" "2: first order (forward difference)" } };
        int k = -1;
        for(int i = 0; i < 3; i++) if(fabs(r - kn[i].r) < 0.12 * kn[i].r) k = i;
        if(fabs(r) >= 1) { fl("Not between -1 and 1: the sequence does not converge"); answer_text(plab("Does not converge")); if(!isfinite(u)) return true; }
        else if(isfinite(r0) && fabs(r) < fabs(r0) / 3) { flf("%s then %s: going to 0, faster than first order", nr(r0), nr(r)); answer_text(plab("Faster than first order")); }
        else if(k >= 0) { flf("About %s, if h was halved each time", kn[k].t); answer_text(plab(k == 0 ? "Fourth order" : k == 1 ? "Second order" : "First order")); if(!isfinite(u)) u = kn[k].r; }
        else if(r > 0.26 && r < 0.48) { flf("Between 1\xb9" "4 and 1\xb9" "2 if h was halved: order log" S2 "(1\xb9%s) = %s, between first and second", nr(r), nr(-log2(r))); fl("(of an iteration: about constant is first order)"); anf(plab(""), "Order about %s", nr(-log2(r))); }
        else { fl("About constant: first order convergence of an iteration"); answer_text(plab("First order")); }
        if(!isfinite(u)) { u = r; own = true; }
    }
    double r0 = u;
    if(own) r0 = n > 3 ? (v[n - 2] - v[n - 3]) / (v[n - 3] - v[n - 4]) : NAN;
    if(!(fabs(r0) < 1)) r0 = NAN;
    extrap(v, n, u, dec_of(a[0]), r0);
    return true;
}

//--- M, T and S ----------------------------------------------------------------------------

/* 0 f(x), 1 from, 2 to, 3 the first n, 4 how many times it is doubled, 5 T(n) given, 6 M(n), M(2n).. given */
static bool t_nqua(A)
{
    double lo = 0, hi = 0, n0, k0, T[10], M[10], S_[10], r = NAN, tv = NAN;
    bool given = a[5][0] || a[6][0];
    int k;
    if(!num_opt(a, 3, &n0, 1) || !num_opt(a, 4, &k0, 3)) return false;
    if(n0 < 1 || n0 != floor(n0) || n0 > 64) return fail("Range ERROR", "First n: 1 to 64", 3);
    if(k0 < 0 || k0 != floor(k0) || k0 > 7) return fail("Range ERROR", "Doubled: 0 to 7 times", 4);
    if(given && a[0][0]) return fail("Syntax ERROR", "The function, or the values\ngiven: not both", 5);
    if(given) {
        if(!a[5][0]) return fail("Missing Value", "T: the trapezium value given", 5);
        int nt = num_list(a, 5, T, 8);
        if(!nt) return false;
        if(a[6][0]) { k = num_list(a, 6, M, 8); if(!k) return false; }
        else {                              /* only T: each M from two of them */
            if(nt < 2) return fail("Missing Value", "M, or more values of T", 6);
            k = nt - 1;
            head("The mid-point values");
            fw("T\xe5\xd2" SN " = " FRA("M" SN "+T" SN, "2") ", so M" SN " = 2T\xe5\xd2" SN "-T" SN);
            for(int j = 0; j < k; j++) { M[j] = 2 * T[j + 1] - T[j]; flf("M%s = 2\xa9%s-%s = %s", sub_n((int)n0 << j), nv(T[j + 1]), nv(T[j]), nv(M[j])); }
            next_part();
        }
    }
    else {
        cx f = fun_of(a, 0, "The function in x, or the M and T\nvalues given");
        if(!f || !num_need(a, 1, &lo, "The lower limit") || !num_need(a, 2, &hi, "The upper limit")) return false;
        k = (int)k0 + 1;
        for(int j = 0; j < k; j++) {
            int n = (int)n0 << j;
            double h = (hi - lo) / n, s = 0;
            for(int i = 0; i < n; i++) s += f_at(f, lo + (i + 0.5) * h);
            M[j] = h * s;
            if(!j) { s = (f_at(f, lo) + f_at(f, hi)) / 2; for(int i = 1; i < n; i++) s += f_at(f, lo + i * h); T[0] = h * s; }
            if(!isfinite(M[j]) || !isfinite(T[0])) return fail("Math ERROR", "The function has no value\nsomewhere between the limits", 0);
        }
        head("The first two");
        double h = (hi - lo) / n0;
        flf("n = %s, h = (%s-%s)\xb9%s = %s", nv(n0), nv(hi), nv(lo), nv(n0), nv(h));
        if(n0 <= 4) {
            char t[200]; int q = 0;
            for(int i = 0; i < n0; i++) q += snprintf(t + q, sizeof t - q, "%sf(%s)", i ? "+" : "", nv(lo + (i + 0.5) * h));
            flf("Mid-point rule: M%s = h(%s) = %s", sub_n((int)n0), t, nv(M[0]));
            if(n0 == 1) flf("Trapezium rule: T\xe5\xd1 = %s\xb9" "2\xa9(f(%s)+f(%s)) = %s", nv(h), nv(lo), nv(hi), nv(T[0]));
            else flf("Trapezium rule: T%s = %s", sub_n((int)n0), nv(T[0]));
        }
        else flf("M%s = %s, T%s = %s", sub_n((int)n0), nv(M[0]), sub_n((int)n0), nv(T[0]));
        next_part();
        double s4 = simpson(f, S_X, lo, hi);
        tv = s4;
    }
    int N = (int)n0;
    head("Each from the ones before");
    fw("T\xe5\xd2" SN " = " FRA("M" SN "+T" SN, "2") ", S\xe5\xd2" SN " = " FRA("2M" SN "+T" SN, "3"));
    for(int j = 0; j < k; j++) {
        int n = N << j;
        T[j + 1] = (M[j] + T[j]) / 2;
        S_[j] = (2 * M[j] + T[j]) / 3;
        flf("n=%d: M=%s, T=%s, S%s=%s", n, nv(M[j]), nv(T[j]), sub_n(2 * n), nv(S_[j]));
    }
    flf("T%s = %s", sub_n(N << k), nv(T[k]));
    anf(plab(""), "M%s=%s", sub_n(N << (k - 1)), nv(M[k - 1])); anf("", "T%s=%s", sub_n(N << k), nv(T[k])); anf("", "S%s=%s", sub_n(N << k), nv(S_[k - 1]));
    for(int w = 0; w < 3; w++) {
        double const *v = w == 0 ? M : w == 1 ? T : S_;
        int m = w == 1 ? k + 1 : k;
        if(m < 3) continue;
        next_part();
        head(w == 0 ? "Mid-point: differences" : w == 1 ? "Trapezium: differences" : "Simpson: differences");
        diff_rows(w == 0 ? "M" : w == 1 ? "T" : "S", v, m, &r);
        if(fabs(r - (w < 2 ? 0.25 : 0.0625)) > (w < 2 ? 0.05 : 0.02)) fl(w < 2 ? "It should go to 1\xb9" "4 (second order): not near it yet" : "It should go to 1\xb9" "16 (fourth order): not near it yet");
        else if(w < 2) fl("The ratio goes to 1\xb9" "4: second order, halving h divides the error by 4");
        else fl("The ratio goes to 1\xb9" "16: fourth order, halving h divides the error by 16");
    }
    if(k >= 2) {
        next_part();
        head("The best value");
        double d = S_[k - 1] - S_[k - 2], b = S_[k - 1] + d / 15;
        flf("Simpson's differences go down by 1\xb9" "16 each time: %s + %s\xb9" "15 = %s", nv(S_[k - 1]), nrb(d), nv(b));
        anf(plab(""), "Extrapolated %s", nv(b));
        int q = agree_dp(S_[k - 1], b);
        if(given) for(int f = 5; f < 7; f++) if(a[f][0] && dec_of(a[f]) && dec_of(a[f]) < q) q = dec_of(a[f]);     /* (a value typed 1 is 1.000000) */
        if(isfinite(tv)) { int z = agree_dp(b, tv); if(z < q) q = z; }
        if(q >= 0) { char t[40]; dp_txt(b, q, t, sizeof t); flf("It agrees with S%s to %d decimal place%s", sub_n(N << k), q, q == 1 ? "" : "s"); anf("", "%s (%d d.p.) is secure", t, q); }
    }
    if(k >= 1) flf("The integral is between M and T: one is too great, the other too small, if the curve bends one way only");
    return true;
}

//--- A derivative by differences -----------------------------------------------------------

/* 0 the way, 1 f(x), 2 x, 3 h, 4 halved this often, 5 or the values given, 6 f(x) once more (forward) */
static bool t_ndif(A, uint8_t const *ch)
{
    int w = ch[0] < 2 ? ch[0] : 0, k;
    double x, h, kd, v[12] = { 0 }, g[24], tv = NAN;
    if(!num_need(a, 2, &x, "x: where") || !num_need(a, 3, &h, "h: the step") || !num_opt(a, 4, &kd, 3)) return false;
    if(!h) return fail("Range ERROR", "Not 0", 3);
    if(kd < 0 || kd > 10 || kd != floor(kd)) return fail("Range ERROR", "0 to 10 times", 4);
    if(a[5][0]) {                           /* a table's values: f at x-h, x, x+h or at x, x+h */
        if(a[1][0]) return fail("Syntax ERROR", "The function or the values,\nnot both", 5);
        int n = num_list(a, 5, g, 24);
        if(!n) return false;
        head(w ? "Central difference" : "Forward difference");
        if(n != 2 && n != 3) return fail("Dimension ERROR", w ? "f(x-h), f(x+h)" : "f(x), f(x+h)", 5);
        double lo = g[0], hi = g[n - 1];
        if(n == 3 && !w) lo = g[1];
        double d = w ? (hi - lo) / (2 * h) : (hi - lo) / h;
        if(w) fw("f'(x) \xe6\xb1 " FRA("f(x+h)-f(x-h)", "2h")); else fw("f'(x) \xe6\xb1 " FRA("f(x+h)-f(x)", "h"));
        flf("= (%s-%s)\xb9%s = %s", nv(hi), nv(lo), nv(w ? 2 * h : h), nv(d));
        anf(plab(""), "f'(%s)\xe6\xb1%s", nv(x), nv(d));
        flf("So f(%s+k) is about f(%s)+k\xa9" "f'(%s): a small change k in x changes f by about %s\xa9k", nv(x), nv(x), nv(x), nrb(d));
        return true;
    }
    cx f = fun_of(a, 1, "f(x), or the values given");
    if(!f) return false;
    k = (int)kd + 1;
    head(w ? "Central difference" : "Forward difference");
    if(w) fw("f'(x) \xe6\xb1 " FRA("f(x+h)-f(x-h)", "2h")); else fw("f'(x) \xe6\xb1 " FRA("f(x+h)-f(x)", "h"));
    for(int i = 0; i < k; i++) {
        double q = h / pow(2, i), u = f_at(f, x + q), l = f_at(f, w ? x - q : x);
        v[i] = (u - l) / (w ? 2 * q : q);
        if(!isfinite(v[i])) return fail("Math ERROR", "f has no value there", 2);
        if(i < 2) flf("h = %s: (%s-%s)\xb9%s = %s", nv(q), nv(u), nv(l), nv(w ? 2 * q : q), nv(v[i])); else flf("h = %s: %s", nv(q), nv(v[i]));
    }
    anf(plab(""), "h=%s: %s", nv(h), nv(v[0]));
    if(k > 1) anf("", "h=%s: %s", nv(h / pow(2, k - 1)), nv(v[k - 1]));
    if(k > 2) {
        double r = NAN;
        next_part();
        head("Differences and ratios");
        diff_rows("Values", v, k, &r);
        fl(w ? "The ratio goes to 1\xb9" "4: second order, halving h divides the error by 4" : "The ratio goes to 1\xb9" "2: first order, halving h halves the error");
        answer_text(plab(w ? "Second order" : "First order"));
        extrap(v, k, w ? 0.25 : 0.5, 10, w ? 0.25 : 0.5);
    }
    cx d = cas_diff(f, S_X);
    if(!cas_error) tv = f_at(d, x);
    cas_error = 0;
    if(isfinite(tv)) flf("(by calculus f'(%s) = %s)", nv(x), nv(tv));
    return true;
}

//--- A polynomial through points -----------------------------------------------------------

/* 0 the way, 1 the x values, 2 the y values, 3 the value wanted at x */
static bool t_npol(A, uint8_t const *ch)
{
    cx X[8], Y[8], x = c_sym(S_X), P = c_int(0);
    bool approx = false;                    /* stopped at a lower degree: not through every point */
    int n = nums_read(a[1], 1, X, 8), m = nums_read(a[2], 2, Y, 8);
    cx at[8];
    int na = a[3][0] ? nums_read(a[3], 3, at, 8) : 0, up = 0;
    double ud = 0;
    if(a[3][0] && !na) return fail("Syntax ERROR", "x: one value, or some with\ncommas", 3);
    if(a[4][0]) { if(!value_of(a[4], &ud, 4, "A whole number")) return false; if(ud != floor(ud) || ud < 1 || ud > 7) return fail("Range ERROR", "1 to 7", 4); up = (int)ud; if(ch[0]) return fail("Syntax ERROR", "Lagrange's uses every point:\nleave it empty", 4); }
    if(n < 2) return fail("Syntax ERROR", "Values of x: 0,1,2,3 (up to 8)", 1);
    if(m != n) return fail("Dimension ERROR", "As many y values as x values", 2);
    for(int i = 0; i < n; i++) for(int j = 0; j < i; j++) if(same(X[i], X[j])) return fail("Range ERROR", "Each x once", 1);
    bool even = true;
    cx h = sm(c_sub(X[1], X[0]));
    for(int i = 2; i < n; i++) even &= same(c_sub(X[i], X[i - 1]), h);
    int w = ch[0] < 2 ? ch[0] : 0;
    if(!w && !even) return fail("Math ERROR", "Newton's needs equal steps in x:\nuse Lagrange's", 0);
    if(!w) {
        cx D[8], t;
        head("The table of differences");
        for(int i = 0; i < n; i++) D[i] = Y[i];
        fw("h = " R0, h);
        cx lead[8]; lead[0] = Y[0];
        int deg = 0;
        double unit = 0.5 * pow(10, -dec_of(a[2]));     /* the most each f can be rounded by */
        bool near = false;
        for(int k = 1; k < n; k++) {
            char s[200], u[24]; int q;
            for(int i = 0; i < n - k; i++) D[i] = sm(c_sub(D[i + 1], D[i]));
            q = snprintf(s, sizeof s, k == 1 ? DGM "f:" : DGM "%sf:", sup_n(k));
            for(int i = 0; i < n - k; i++) { double z = fval(D[i]); num(z, 8, u, sizeof u); if(q < 170) q += snprintf(s + q, sizeof s - q, " %s%s", u, i < n - k - 1 ? "," : ""); }
            fl(s);
            lead[k] = D[0];
            if(!c_is(D[0], 0)) deg = k;
            bool con = n - k > 1;
            for(int i = 1; i < n - k; i++) con &= same(D[i], D[0]);
            if(con && !c_is(D[0], 0)) { flf("The %s differences are constant: a polynomial of degree %d fits", k == 1 ? "first" : k == 2 ? "second" : k == 3 ? "third" : "last", k); anf(plab(""), "Degree %d", k); for(int j = k + 1; j < n; j++) lead[j] = c_int(0); deg = k; break; }
            if(n - k > 1 && !near && dec_of(a[2])) {        /* the same but for the rounding */
                double l = 1e300, g = -1e300;
                for(int i = 0; i < n - k; i++) { l = fmin(l, fval(D[i])); g = fmax(g, fval(D[i])); }
                if(l * g > 0 && (g - l <= 2 * pow(2, k) * unit * 1.0001 || (n - k > 2 && g - l < 0.1 * fabs(g + l)))) { near = true; flf("The %s differences are nearly constant: degree %d is about right", k == 1 ? "first" : k == 2 ? "second" : k == 3 ? "third" : "last", k); anf(plab(""), "About degree %d", k); }
            }
        }
        if(up && deg > up) { deg = up; approx = true; flf("Only up to degree %d, as asked", up); }
        next_part();
        head("Newton's forward difference");
        fw("f(x) = f" "\xe5\xd0" "+" FRA("x-x\xe5\xd0", "h") DGM "f" "\xe5\xd0" "+" FRA("(x-x\xe5\xd0)(x-x\xe5\xd1)", "2!h" SQ) DGM SQ "f" "\xe5\xd0" "+...");
        t = c_int(1);
        double fc = 1;
        for(int k = 0; k <= deg; k++) {
            if(k) { t = c_mul(t, c_sub(x, X[k - 1])); fc *= k; }
            cx c = sm(c_div(lead[k], c_mul(c_int((int64_t)fc), c_powi(h, k))));
            if(!c_is(c, 0)) { if(k) fw("+ " R0 "\xa9" R1, c, t); else fw(R0, c); }
            P = c_add(P, c_mul(c, t));
        }
    }
    else {
        head("Lagrange's form");
        for(int i = 0; i < n; i++) {
            cx t = c_int(1), b = c_int(1);
            for(int j = 0; j < n; j++) if(j != i) { t = c_mul(t, c_sub(x, X[j])); b = c_mul(b, c_sub(X[i], X[j])); }
            fw(i ? "+ " R0 "\xa9" FRA(R1, R2) : R0 "\xa9" FRA(R1, R2), Y[i], t, sm(b));
            P = c_add(P, c_mul(t, c_div(Y[i], b)));
        }
    }
    P = sm(cas_expand(P));
    for(int i = 0; i < n && !cas_error && !approx; i++) if(!same(cas_subst(P, S_X, X[i]), Y[i]) && fabs(fval(cas_subst(P, S_X, X[i])) - fval(Y[i])) > 1e-7) return fail("Math ERROR", NULL, 1);
    fw("f(x) = " R0, P);
    fa(plab("f(x)="), R0, P);
    for(int j = 0; j < na && !cas_error; j++) {
        cx v = sm(cas_expand(cas_subst(P, S_X, at[j])));
        if(!j) { next_part(); head("Its value"); }
        fw("f(" R0 ") = " R1, at[j], v);
        if(na > 1) { char t[40]; snprintf(t, sizeof t, "f(%s)=", nv(fval(at[j]))); S->value(j ? t : plab(t), v); } else S->value(plab("Estimate="), v);
        double q = fval(at[j]), lo = 1e300, hi = -1e300;
        for(int i = 0; i < n; i++) { double z = fval(X[i]); lo = fmin(lo, z); hi = fmax(hi, z); }
        fl(q < lo || q > hi ? "Outside the values given: extrapolation, so it may be far out" : "Between the values given: interpolation, likely to be reliable");
        answer_text(q < lo || q > hi ? "(extrapolation)" : "(interpolation)");
    }
    if(approx && !cas_error) fl("(higher differences left out, so it is near the points, not through all of them)");
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Errors --------------------------------------------------------------------------------

/* 0 what, 1 exact, 2 approximate, 3 decimal places, 4 how many numbers, 5 f(x), 6 x, 7 x's error */
static bool t_nerr(A, uint8_t const *ch)
{
    int w = ch[0] < 3 ? ch[0] : 0;
    double X, x, dp, n, e;
    if(!w) {
        if(!num_need(a, 1, &X, "The exact value") || !num_need(a, 2, &x, "The approximate value")) return false;
        head("Absolute error");
        flf("Approximate - exact = %s-(%s) = %s", nv(x), nv(X), nv(x - X));
        anf(plab(""), "Error %s", nv(x - X)); anf("", "Absolute error %s", nv(fabs(x - X)));
        next_part();
        head("Relative error");
        if(!X) return fail("Math ERROR", "Exact 0: no relative error", 1);
        flf("Error\xb9" "exact = %s\xb9%s = %s", nv(x - X), nv(X), nr((x - X) / X));
        flf("As a percentage: %s%%", nr(100 * (x - X) / X));
        anf(plab(""), "Relative %s", nr((x - X) / X)); anf("", "= %s%%", nr(100 * (x - X) / X));
        return true;
    }
    if(w == 1) {
        if(!num_need(a, 3, &dp, "Decimal places kept") || !num_opt(a, 4, &n, 1)) return false;
        if(dp != floor(dp) || fabs(dp) > 12) return fail("Range ERROR", "A whole number", 3);
        if(n < 1 || n != floor(n)) return fail("Range ERROR", "1 or more", 4);
        double u = pow(10, -dp);
        head("Rounded to that many places");
        flf("Each is out by at most half of %s: %s", nv(u), nv(u / 2));
        if(n > 1) flf("%s of them added: at most %s\xa9%s = %s", nv(n), nv(n), nv(u / 2), nv(n * u / 2));
        fl("Up and down are as likely: the expected error is 0");
        anf(plab(""), "Rounded: up to \xe5\xbe%s", nv(n * u / 2));
        answer_text("Expected 0");
        next_part();
        head("Chopped (cut off) instead");
        flf("Each is too small by 0 to %s, %s on average", nv(u), nv(u / 2));
        if(n > 1) flf("%s of them: too small by up to %s, on average %s", nv(n), nv(n * u), nv(n * u / 2));
        fl("(negative numbers: cut off towards 0, so too great)");
        anf(plab(""), "Chopped: up to %s", nv(n * u)); anf("", "Expected %s", nv(n * u / 2));
        next_part();
        head("When numbers are taken away");
        fl("Two nearly equal numbers: the first digits go and the error stays, so the relative error is much greater (loss of significant figures)");
        fl("Change the formula so that there is no such subtraction, or keep more figures");
        return true;
    }
    cx f = fun_of(a, 5, "f(x)");
    if(!f || !num_need(a, 6, &x, "x: the value used") || !num_need(a, 7, &e, "Its greatest error, e.g. 0.05")) return false;
    cx d = cas_diff(f, S_X);
    if(cas_error) return fail("Math ERROR", NULL, 5);
    double v = f_at(f, x), g = f_at(d, x), l = f_at(f, x - e), u = f_at(f, x + e);
    if(!isfinite(v) || !isfinite(g)) return fail("Math ERROR", "f has no value there", 6);
    e = fabs(e);
    head("The error in f(x)");
    fw("error " "\xe6\xb1" " f'(x)\xa9h, f'(x) = " R0, shortest(sm(d)));
    flf("f'(%s) = %s: %s\xa9%s = %s", nv(x), nv(g), nv(g), nv(e), nv(fabs(g * e)));
    flf("f(%s) = %s", nv(x), nv(v));
    anf(plab(""), "Error \xe6\xb1\xe5\xbe%s", nr(fabs(g * e)));
    if(v && x) { flf("Relative: %s in f(x), %s in x", nr(fabs(g * e / v)), nr(fabs(e / x))); anf("", "Relative %s", nr(fabs(g * e / v))); }
    if(isfinite(l) && isfinite(u)) {
        next_part();
        head("The range of values");
        flf("f(%s) = %s, f(%s) = %s", nv(x - e), nv(l), nv(x + e), nv(u));
        bool mono = true;                   /* no turn between */
        for(int i = 0; i <= 40; i++) { double y = f_at(f, x - e + 2 * e * i / 40); if(!(y >= fmin(l, u) - 1e-12 && y <= fmax(l, u) + 1e-12)) mono = false; }
        if(mono) { flf("From %s to %s", nv(fmin(l, u)), nv(fmax(l, u))); anf(plab(""), "%s to %s", nv(fmin(l, u)), nv(fmax(l, u))); }
        else fl("(it turns between them: the ends are not its least and greatest)");
    }
    return !cas_error || fail("Math ERROR", NULL, 5);
}
