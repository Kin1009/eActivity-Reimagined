/* V200AQAFM: AQA's Further statistics that MEI's hasn't (x_fstats.h's helpers): a test of a Poisson mean, a proportion
   or a normal mean with its critical region, its two kinds of error and its power; the exponential distribution */

/* P(lo<=X<=hi) for whole numbers; either end may be left out */
static double tp_range(dist_t const *D, double lo, double hi)
{
    if(hi < 0 || hi < lo) return 0;
    if(!isfinite(hi)) return lo <= 0 ? 1 : dm_prob(D, TAIL_GE, lo, 0);
    return lo <= 0 ? dm_prob(D, TAIL_LE, hi, 0) : dm_prob(D, TAIL_RANGE, lo, hi);
}
/* 0 what is tested, 1 H0's value, 2 H1, 3 level, 4 observed, 5 n (Poisson: times as long), 6 SD, 7 the true value,
   8 the region given, 9 its first end, 10 its second */
static bool fp_chi(A)
{
    double lv, x, n;
    if(!level_of(a[3], &lv, 3)) return false;
    if(!a[4][0]) return fail("Missing Value", "The value of the statistic", 4);
    if(!value_of(a[4], &x, 4, "A number") || !fs_n(a, 5, &n)) return false;
    double cv = fs_inv(D_CHI2, n, 1 - lv);
    head("Hypotheses");
    sy("H0: there is no association between ___ and ___ (or: the model fits)");
    sy("H1: there is an association (or: it does not fit)");
    next_part();
    head("Critical value");
    sy("Rows" TM "columns: degrees of freedom = (rows-1)" TM "(columns-1), one row or column less if an expected frequency under 5 is joined to another");
    sy("\xe6\x56" SQ " with %s degrees of freedom, %s%%: %s", gg(n), gg(lv * 100), g5(cv));
    an("Critical value=%s", g5(cv));
    next_part();
    bool rej = x > cv;
    head("Compare");
    sy("%s %s %s", gg(x), rej ? ">" : LE, g5(cv));
    fs_end(rej, lv, "there is an association between ___ and ___.", NULL);
    return true;
}
static bool fp_geo(A, uint8_t const *ch);                /* x_fmstat.h */
static bool fp_design(double m0, double m1, double sd, double part, bool two, double b);
static bool t_fptest(A, uint8_t const *ch)
{
    static char const *const nm[3] = { "\xe6\x4a", "p", "\xe6\x4b" };
    static char const *const def[3] = { "\xe6\x4a: the mean number of ___", "p: the probability (proportion) of ___", "\xe6\x4b: the population mean of ___" };
    if(ch[0] == 3) return fp_chi(a);
    if(ch[0] == 4) return fp_geo(a, ch);
    int k = ch[0] < 3 ? ch[0] : 0, h1 = ch[2] < 3 ? ch[2] : 0, given = ch[8] < 4 ? ch[8] : 0;
    double m0, lv, x, n, sd, m1, c = NAN, d = NAN;
    bool h, ho, hn, hs, ht, hc, hd;
    if(!a[1][0]) return fail("Missing Value", "H0's value", 1);
    if(!fs_num(a, 1, &m0, &h) || !level_of(a[3], &lv, 3) || !fs_num(a, 4, &x, &ho) || !fs_num(a, 5, &n, &hn) || !fs_num(a, 6, &sd, &hs) || !fs_num(a, 7, &m1, &ht)
        || !fs_num(a, 9, &c, &hc) || !fs_num(a, 10, &d, &hd)) return false;
    if(k == 1 && !(hn && n >= 1 && n == floor(n))) return fail("Missing Value", "n: how many tries", 5);
    double bt;
    bool hb = false;
    if(k == 2 && !fs_num(a, 11, &bt, &hb)) return false;
    if(hb && !hn && hs && sd > 0) {          /* n from both errors */
        if(!ht || m1 == m0) return fail("Missing Value", "The true mean", 7);
        if(bt > 1) bt /= 100;
        if(!(bt > 0 && bt < 1)) return fail("Range ERROR", "P(Type II): 0 to 1", 11);
        return fp_design(m0, m1, sd, h1 == 2 ? lv / 2 : lv, h1 == 2, bt);
    }
    if(k == 2 && !(hn && n >= 1)) return fail("Missing Value", "n: how many in the sample", 5);
    if(k == 2 && !(hs && sd > 0)) return fail("Missing Value", "SD: the population's", 6);
    if(k == 1 && (!(m0 > 0 && m0 < 1) || (ht && !(m1 >= 0 && m1 <= 1)))) return fail("Range ERROR", "p: between 0 and 1", m0 > 0 && m0 < 1 ? 7 : 1);
    if(!k && (!(m0 > 0) || (ht && !(m1 > 0)))) return fail("Range ERROR", "A mean above 0", m0 > 0 ? 7 : 1);
    if(given && !hc) return fail("Missing Value", "The region's end", 9);
    if(given == 3 && !hd) return fail("Missing Value", "The region's upper end", 10);
    if(k < 2 && ((hc && c != floor(c)) || (hd && d != floor(d)) || (ho && x != floor(x)))) return fail("Range ERROR", "A whole number", hc && c != floor(c) ? 9 : ho && x != floor(x) ? 4 : 10);
    if(!hn) n = 1;
    char s0[40], s1[40];
    snprintf(s0, sizeof s0, "%s = %s", nm[k], gg(m0));
    snprintf(s1, sizeof s1, "%s %s %s", nm[k], rel3[h1], gg(m0));
    fs_hyp(s0, s1, def[k]);
    double part = h1 == 2 ? lv / 2 : lv, lo = -INFINITY, hi = INFINITY;     /* rejected: X<=lo, X>=hi */
    dist_t D = { k == 1 ? D_BINOMIAL : k ? D_NORMAL : D_POISSON, k == 1 ? n : k ? m0 : m0 * n, k == 1 ? m0 : k ? sd / sqrt(n) : 0, 0 }, T = D;
    if(k == 1) T.b = m1; else T.a = k ? m1 : m1 * n;
    char const *X = k == 2 ? "mean" : "X";
    char dn[60], dt[60];
    for(int w = 0; w < 2; w++) {
        dist_t *q = w ? &T : &D;
        if(k == 1) snprintf(w ? dt : dn, sizeof dn, "X~B(%s, %s)", gg(n), gg(q->b));
        else if(k) snprintf(w ? dt : dn, sizeof dn, "mean~N(%s, %s" SQ DIV "%s)", gg(q->a), gg(sd), gg(n));
        else snprintf(w ? dt : dn, sizeof dn, "X~Po(%s)", gg(q->a));
    }
    if(ho) {                                /* the test itself */
        head("The test");
        if(!k && n != 1) sy("For the whole time the mean is %s" TM "%s = %s", gg(m0), gg(n), gg(m0 * n));
        sy("If H0 is true, %s", dn);
        double p;
        bool up;
        if(k == 2) {
            double z = (x - m0) / (sd / sqrt(n)), cv = fs_inv(D_NORMAL, 0, 1 - part);
            char b[160];
            snprintf(b, sizeof b, "z = " FRA("%s-%s", "%s" DIV ROOT "%s") " = %s", gg(x), gb(m0), gg(sd), gg(n), g5(z));
            fw(b);
            an("z=%s", g5(z));
            up = h1 == 1 || (h1 == 2 && z > 0);
            p = up ? fs_norm(z, INFINITY) : fs_norm(-INFINITY, z);
            sy("Critical value: %s%s", h1 == 2 ? PM : up ? "" : "-", g5(cv));
            sy("P(mean%s%s) = %s", up ? GE : LE, gg(x), g5(p));
        }
        else {
            up = h1 == 1 || (h1 == 2 && x > (k ? n * m0 : m0 * n));
            p = fs_dprob(&D, up ? 3 : 1, x, "X");
        }
        an("%s=%s", h1 == 2 ? "P (one tail)" : "p-value", g5(p));
        bool rej = p <= part;
        if(h1 == 2) sy("%s %s %s (half of %s%%: H1 is " NE ")", g5(p), rej ? LE : ">", gg(part), gg(lv * 100));
        else sy("%s %s %s", g5(p), rej ? LE : ">", gg(part));
        next_part();
        char what[70];
        snprintf(what, sizeof what, "___ has %s.", h1 == 0 ? "decreased" : h1 == 1 ? "increased" : "changed");
        fs_end(rej, lv, what, k == 1 ? "the proportion" : "the mean number");
    }
    if(given) {
        if(given != 2) lo = c;
        if(given == 2) hi = c;
        if(given == 3) hi = d;
    }
    head("The critical region");
    if(!given) {
        sy("If H0 is true, %s", dn);
        if(k == 2) {
            double z = fs_inv(D_NORMAL, 0, 1 - part), se = sd / sqrt(n);
            sy("%s" TM "%s" DIV ROOT "%s = %s", g5(z), gg(sd), gg(n), g5(z * se));
            if(h1 != 1) { lo = m0 - z * se; sy("%s-%s = %s", gg(m0), g5(z * se), g5(lo)); }
            if(h1 != 0) { hi = m0 + z * se; sy("%s+%s = %s", gg(m0), g5(z * se), g5(hi)); }
        }
        else {
            if(h1 == 2) sy("Two tails: at most %s in each", gg(part));
            if(h1 != 1) {
                double j = 0;
                while(j < 1e5 && tp_range(&D, 0, j) <= part) j++;
                if(j > 0) sy("P(X" LE "%s) = %s " LE " %s", gg(j - 1), g5(tp_range(&D, 0, j - 1)), gg(part));
                sy("P(X" LE "%s) = %s > %s", gg(j), g5(tp_range(&D, 0, j)), gg(part));
                lo = j - 1;
            }
            if(h1 != 0) {
                double j = floor(k ? n * m0 : m0 * n);
                while(j < 1e5 && tp_range(&D, j, INFINITY) > part) j++;
                sy("P(X" GE "%s) = %s > %s", gg(j - 1), g5(tp_range(&D, j - 1, INFINITY)), gg(part));
                if(k != 1 || j <= n) sy("P(X" GE "%s) = %s " LE " %s", gg(j), g5(tp_range(&D, j, INFINITY)), gg(part));
                hi = k == 1 && j > n ? INFINITY : j;
            }
            if(lo < 0) lo = -INFINITY;
        }
    }
    bool L = isfinite(lo), H = isfinite(hi);
    if(!L && !H) { sy("No value of X is unlikely enough: H0 is never rejected"); an("No critical region"); return true; }
    char cr[80], ac[80];
    snprintf(cr, sizeof cr, "%s%s%s%s%s%s%s", L ? X : "", L ? LE : "", L ? g5(lo) : "", L && H ? " or " : "", H ? X : "", H ? GE : "", H ? g5(hi) : "");
    if(k == 2) snprintf(ac, sizeof ac, "%s%s%s%s%s", L ? g5(lo) : "", L ? "<" : "", X, H ? "<" : "", H ? g5(hi) : "");
    else if(!H) snprintf(ac, sizeof ac, "X" GE "%s", gg(lo + 1));
    else snprintf(ac, sizeof ac, "%s%s%s%s%s", L ? gg(lo + 1) : "", L ? LE : "", X, H ? LE : "", H ? gg(hi - 1) : "");
    sy("Critical region: %s", cr);
    an("CR: %s", cr);
    sy("Acceptance region: %s", ac);
    next_part();
    head("Type I error");
    sy("Rejecting H0 when it is true");
    double t1;
    if(k == 2) t1 = (L ? fs_norm(-INFINITY, (lo - m0) / D.b) : 0) + (H ? fs_norm((hi - m0) / D.b, INFINITY) : 0);
    else t1 = (L ? tp_range(&D, 0, lo) : 0) + (H ? tp_range(&D, hi, INFINITY) : 0);
    sy("P(%s) when %s", cr, dn);
    if(L && H && k < 2) sy("= %s+%s", g5(tp_range(&D, 0, lo)), g5(tp_range(&D, hi, INFINITY)));
    sy("= %s", g5(t1));
    if(k < 2) sy("(the actual significance level)");
    an("P(Type I)=%s", g5(t1));
    next_part();
    if(ht) {
        head("Type II error, power");
        sy("Not rejecting H0 when it is false");
        double t2;
        if(k == 2) t2 = fs_norm(L ? (lo - m1) / T.b : -INFINITY, H ? (hi - m1) / T.b : INFINITY);
        else t2 = tp_range(&T, L ? lo + 1 : 0, H ? hi - 1 : INFINITY);
        sy("P(%s) when %s", ac, dt);
        if(k < 2 && L && !H) sy("= 1-P(X" LE "%s) = 1-%s", gg(lo), g5(tp_range(&T, 0, lo)));
        else if(k < 2 && L) sy("= P(X" LE "%s)-P(X" LE "%s)", gg(hi - 1), gg(lo));
        sy("= %s", g5(t2));
        an("P(Type II)=%s", g5(t2));
        sy("Power = 1-P(Type II) = %s", g5(1 - t2));
        an("Power=%s", g5(1 - t2));
        next_part();
    }
    head("In words");
    sy("Type I: deciding ___ has %s when it has not.", h1 == 0 ? "decreased" : h1 == 1 ? "increased" : "changed");
    sy("Type II: not finding that ___ has %s when it has.", h1 == 0 ? "decreased" : h1 == 1 ? "increased" : "changed");
    sy("Power: the probability of rejecting H0 when it is false. A larger sample makes it larger.");
    return true;
}

/* 0 rate, 1 mean, 2 SD, 3 X<, 4 X>, 5 a, 6 b, 7 given X>, 8 P(X<x) */
static bool t_fexpo(A)
{
    double r = NAN, m, sd, v;
    bool hr, hm, hs, h;
    char b[200];
    bool ok = true, let = false;            /* a letter for the rate: everything with lambda, the proofs too */
    bool only = true;                       /* (a probability needs its number: said below) */
    for(int i = 1; i < 9; i++) only &= !a[i][0];
    if(a[0][0] && only) { cx q = parse(a[0], 0, &ok); if(!ok) return false; let = !isfinite(fval(q)); }
    hr = false;
    if((!let && !fs_num(a, 0, &r, &hr)) || !fs_num(a, 1, &m, &hm) || !fs_num(a, 2, &sd, &hs)) return false;
    if(!hr && hm) r = 1 / m;
    else if(!hr && hs) r = 1 / sd;
    bool num_ = hr || hm || hs;
    if(num_ && !(r > 0 && isfinite(r))) return fail("Range ERROR", "More than 0", hr ? 0 : hm ? 1 : 2);
    char L[32], l[40], e[60];
    snprintf(L, sizeof L, "%s", num_ ? g5(r) : "\xe6\x4a");
    snprintf(l, sizeof l, "%s", num_ && r == 1 ? "" : L);
    snprintf(e, sizeof e, "-%sx", l);
    head("The distribution");
    if(!hr && hm) { sy("Mean = 1" DIV "\xe6\x4a, so \xe6\x4a = 1" DIV "%s = %s", gg(m), g5(r)); an("\xe6\x4a=%s", g5(r)); }
    else if(!hr && hs) { sy("SD = mean = 1" DIV "\xe6\x4a, so \xe6\x4a = 1" DIV "%s = %s", gg(sd), g5(r)); an("\xe6\x4a=%s", g5(r)); }
    snprintf(b, sizeof b, "f(x) = %se" SUP("%s") " for x" GE "0, 0 otherwise", l, e); fw(b);
    fa(plab(""), b);
    snprintf(b, sizeof b, "F(x) = 1-e" SUP("%s"), e); fw(b);
    fa(plab(""), b);
    snprintf(b, sizeof b, "(\xe6\xbb" "0 to x of f: [-e" SUP("%s") "] = -e" SUP("%s") "+1)", e, e); fw(b);
    if(num_) { an("Mean=%s", g5(1 / r)); an("Variance=%s", g5(1 / (r * r))); an("SD=%s", g5(1 / r)); }
    else { an("Mean=1" DIV "\xe6\x4a, SD=1" DIV "\xe6\x4a"); an("Variance=1" DIV "\xe6\x4a" SQ); }
    an("Median=%s", num_ ? g5(log(2) / r) : "(ln 2)" DIV "\xe6\x4a");
    if(num_) sy("How many happen in one unit of time: Poisson, mean \xe6\x4a = %s", g5(r));
    next_part();
    if(num_) {
        double x, y;
        if(a[3][0]) {
            if(!value_of(a[3], &x, 3, "A number")) return false;
            head("Less than");
            v = x > 0 ? 1 - exp(-r * x) : 0;
            snprintf(b, sizeof b, "P(X<%s) = 1-e" SUP("-%s\xa9%s") " = %s", gg(x), L, gg(x), g5(v)); fw(b);
            an("P(X<%s)=%s", gg(x), g5(v));
            next_part();
        }
        if(a[4][0]) {
            if(!value_of(a[4], &x, 4, "A number")) return false;
            head("More than");
            v = x > 0 ? exp(-r * x) : 1;
            snprintf(b, sizeof b, "P(X>%s) = e" SUP("-%s\xa9%s") " = %s", gg(x), L, gg(x), g5(v)); fw(b);
            an("P(X>%s)=%s", gg(x), g5(v));
            if(a[7][0]) {
                if(!value_of(a[7], &y, 7, "A number")) return false;
                if(!(x >= y && y >= 0)) return fail("Range ERROR", "Given X>: less than the\nvalue above", 7);
                snprintf(b, sizeof b, "P(X>%s given X>%s) = " FRA("P(X>%s)", "P(X>%s)") " = " FRA("e" SUP("-%s\xa9%s"), "e" SUP("-%s\xa9%s")), gg(x), gg(y), gg(x), gg(y), L, gg(x), L, gg(y)); fw(b);
                v = exp(-r * (x - y));
                snprintf(b, sizeof b, "= e" SUP("-%s\xa9%s") " = %s", L, gg(x - y), g5(v)); fw(b);
                sy("The same as P(X>%s): it has no memory of the time already waited", gg(x - y));
                an("P(X>%s, given >%s)=%s", gg(x), gg(y), g5(v));
            }
            next_part();
        }
        if(a[5][0] || a[6][0]) {
            if(!value_of(a[5], &x, 5, "A number") || !value_of(a[6], &y, 6, "A number")) return false;
            if(!(y > x && x >= 0)) return fail("Range ERROR", "Between: 0 or more, a then b", 5);
            head("Between");
            v = exp(-r * x) - exp(-r * y);
            snprintf(b, sizeof b, "P(%s<X<%s) = F(%s)-F(%s)", gg(x), gg(y), gg(y), gg(x)); fw(b);
            snprintf(b, sizeof b, "= e" SUP("-%s\xa9%s") "-e" SUP("-%s\xa9%s") " = %s", L, gg(x), L, gg(y), g5(v)); fw(b);
            an("P(%s<X<%s)=%s", gg(x), gg(y), g5(v));
            next_part();
        }
        if(!fs_num(a, 8, &v, &h)) return false;
        if(h) {
            if(!(v > 0 && v < 1)) return fail("Range ERROR", "A probability", 8);
            head("The value with this probability below");
            snprintf(b, sizeof b, "1-e" SUP("%s") " = %s, so e" SUP("%s") " = %s", e, gg(v), e, gg(1 - v)); fw(b);
            sy("x = -ln(%s)" DIV "%s = %s", gg(1 - v), L, g5(-log(1 - v) / r));
            an("x=%s", g5(-log(1 - v) / r));
            next_part();
        }
    }
    head("Show the mean and the variance");
    snprintf(b, sizeof b, "E(X) = \xe6\xbb" "%sxe" SUP("%s") "dx, 0 to \x7f\x53", l, e); fw(b);
    snprintf(b, sizeof b, "= [-xe" SUP("%s") "]+\xe6\xbb" "e" SUP("%s") "dx (by parts)", e, e); fw(b);
    snprintf(b, sizeof b, "= 0+[-" FRA("1", "%s") "e" SUP("%s") "] = " FRA("1", "%s"), L, e, L); fw(b);
    snprintf(b, sizeof b, "E(X" SQ ") = [-x" SQ "e" SUP("%s") "]+\xe6\xbb" "2xe" SUP("%s") "dx = " FRA("2", "%s") "E(X) = " FRA("2", "%s" SQ), e, e, L, L); fw(b);
    snprintf(b, sizeof b, "Var(X) = " FRA("2", "%s" SQ) "-(" FRA("1", "%s") ")" SQ " = " FRA("1", "%s" SQ), L, L, L); fw(b);
    next_part();
    head("When is it exponential?");
    sy("The time (or distance) between events of a Poisson distribution: %s events in each unit, on average", L);
    sy("They happen randomly, independently, one at a time, at a constant average rate");
    return !cas_error || fail("Math ERROR", NULL, 0);
}

//--- Part discrete, part continuous: t_fpdf's pieces, and values X can be exactly ---------------------------------

#define MXN 6
/* the sum of g(x) P(X=x) over the exact values, with its line */
static cx mx_sum(cx const *x, cx const *p, int nx, cx g, char const *nm)
{
    cx T = c_int(0), t[MXN][2];
    for(int i = 0; i < nx; i++) { t[i][0] = sm(cas_subst(g, S_X, x[i])); t[i][1] = p[i]; T = c_add(T, c_mul(t[i][0], p[i])); }
    char b[100];
    snprintf(b, sizeof b, "%s" R0 "\xa9" R1 "%s", nm, nx > 1 ? "+" R2 "\xa9" R3 : "");
    if(nx < 3) fw(b, t[0][0], t[0][1], nx > 1 ? t[1][0] : 0, nx > 1 ? t[1][1] : 0);
    return sm(cas_expand(T));
}
/* P(X<=v): the exact values up to v and the area up to v */
static double mx_F(pc_t const *q, int n, double const *xv, double const *pv, int nx, double v, bool with)
{
    double t = 0;
    for(int i = 0; i < nx; i++) if(xv[i] < v - 1e-9 || (with && xv[i] < v + 1e-9)) t += pv[i];
    for(int i = 0; i < n; i++) {
        double lo = lev(q[i].lo, -1, 0), hi = is_inf(q[i].hi) ? INFINITY : lev(q[i].hi, -1, 0);
        if(v > lo) t += lev(q[i].F, S_X, v < hi ? v : hi);
    }
    return t;
}
static bool t_mixed(A, pc_t *q, int n)
{
    cx x[MXN], p[MXN], X = c_sym(S_X), sp = c_int(0), EX = 0;
    double xv[MXN], pv[MXN];
    bool ok = true;
    if(!a[16][0] || !a[17][0]) return fail("Missing Value", "The exact values and their P:\nboth", a[16][0] ? 17 : 16);
    int nx = fs_cxs(a[16], 16, x, MXN), np = nx ? fs_cxs(a[17], 17, p, MXN) : 0, L[2], nl = 0;
    if(!np) return false;
    if(nx != np) return fail("Dimension ERROR", "One P for each exact value", 17);
    if(a[8][0]) { EX = parse(a[8], 8, &ok); if(!ok) return false; }
    if(a[14][0] || a[9][0]) return fail("Math ERROR", "Not with exact values:\nleave this empty", a[14][0] ? 14 : 9);
    for(int s = 0; s < 26; s++) {
        bool in = false;
        if(s == 23) continue;
        for(int i = 0; i < n; i++) if(!c_free_of(q[i].f, s) || !c_free_of(q[i].lo, s) || !c_free_of(q[i].hi, s)) in = true;
        for(int i = 0; i < nx; i++) if(!c_free_of(p[i], s)) in = true;
        if(!in) continue;
        if(nl == 2) return fail("Range ERROR", "At most two letters", 1);
        L[nl++] = s;
    }
    head("Total probability is 1");
    for(int i = 0; i < nx; i++) sp = c_add(sp, p[i]);
    sp = sm(cas_expand(sp));
    cx area = fs_total(q, n, 0, "Area = ");
    if(!area) return fail("Math ERROR", "No exact integral found", 1);
    fw("Exact values: their P add to " R0, sp);
    cx tot = sm(cas_expand(c_add(sp, area)));
    fw("Area under f(x): " R0 ", so " R1 "+" R0 " = " R2, area, sp, tot);
    if(nl) {
        cx eq[2] = { sm(cas_expand(c_sub(tot, c_int(1)))), 0 }, v[2] = { 0 };
        fw(R0 " = 1", tot);
        if(EX) {
            cx m = fs_total(q, n, X, NULL);
            if(!m) return fail("Math ERROR", "No exact integral found", 8);
            m = sm(cas_expand(c_add(m, mx_sum(x, p, nx, X, "Exact values in E(X): "))));
            fw("E(X): " R0 " = " R1, m, EX);
            eq[1] = sm(cas_expand(c_sub(m, EX)));
        }
        if(!fs_elim(eq, EX ? 2 : 1, L, nl, v)) {
            if(nl == 2) return fail("Missing Value", "Two letters: fill in E(X)", 8);
            cx so = cas_solve(c_rel(R_EQ, eq[0], c_int(0)), L[0]);
            cas_work_reset();
            int ns = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
            cas_error = 0;
            for(int j = 0; j < ns && !v[0]; j++) {      /* the one that leaves every probability 0 or more */
                cx w = c_type(so) == C_LIST ? c_arg(so, j) : so;
                bool good = isfinite(fval(w)) && fval(sm(cas_subst(area, L[0], w))) >= 0;
                for(int i = 0; i < nx; i++) if(!(fval(sm(cas_subst(p[i], L[0], w))) >= 0)) good = false;
                if(good) v[0] = w;
            }
            if(!v[0]) return fail("Math ERROR", "The letter can't be found", 1);
        }
        for(int j = 0; j < nl; j++) {
            fw(R0 " = " R1, c_sym(L[j]), v[j]);
            fa(plab(""), R0 "=" R1, c_sym(L[j]), v[j]);
            for(int i = 0; i < n; i++) { q[i].f = sm(cas_subst(q[i].f, L[j], v[j])); q[i].lo = sm(cas_subst(q[i].lo, L[j], v[j])); if(!is_inf(q[i].hi)) q[i].hi = sm(cas_subst(q[i].hi, L[j], v[j])); }
            for(int i = 0; i < nx; i++) p[i] = sm(cas_subst(p[i], L[j], v[j]));
        }
    }
    else if(!(fabs(fval(tot) - 1) < 1e-6)) return fail("Math ERROR", "Its total probability is not 1", 17);
    for(int i = 0; i < nx; i++) {
        xv[i] = fval(x[i]); pv[i] = fval(p[i]);
        if(!isfinite(xv[i])) return fail("Math ERROR", "Exact values: numbers", 16);
        if(!(pv[i] >= 0 && pv[i] <= 1)) return fail("Math ERROR", "A probability is 0 to 1", 17);
    }
    for(int i = 0; i < n; i++) {
        double lo = fval(q[i].lo), hi = is_inf(q[i].hi) ? lo + 20 : fval(q[i].hi);
        if(!(lo < hi)) return fail("Math ERROR", "The ends are the wrong way\nround", 2);
        for(int k = 1; k < 20; k++) if(lev(q[i].f, S_X, lo + (hi - lo) * k / 20) < -1e-12) return fail("Math ERROR", "f(x) is below 0 there", 1);
        cx G = fs_int(q[i].f), l = G ? at_x(G, q[i].lo) : 0;
        if(!l) return fail("Math ERROR", "No exact integral found", 1);
        q[i].F = cas_expand(c_sub(G, l));               /* the area from this piece's start */
    }
    next_part();
    head("E(X) and Var(X): add the exact values to the integral");
    cx M = fs_total(q, n, X, "\xe6\xbb" "xf(x)dx = "), Q = M ? fs_total(q, n, c_mul(X, X), "\xe6\xbb" "x" SQ "f(x)dx = ") : 0;
    if(M) {
        cx s1 = mx_sum(x, p, nx, X, "Exact values: "), m1 = sm(cas_expand(c_add(M, s1)));
        fw("E(X) = " R0 "+" R1 " = " R2, s1, M, m1);
        S->value(plab("E(X)="), m1);
        if(Q) {
            cx s2 = mx_sum(x, p, nx, c_mul(X, X), "Exact values, x" SQ ": "), m2 = sm(cas_expand(c_add(Q, s2))), V = sm(cas_expand(c_sub(m2, c_mul(m1, m1))));
            fw("E(X" SQ ") = " R0 "+" R1 " = " R2, s2, Q, m2);
            fw("Var(X) = E(X" SQ ")-E(X)" SQ " = " R0, V);
            S->value(plab("Var(X)="), V);
            sy("Standard deviation = " ROOT "Var(X) = %s", g5(sqrt(fval(V))));
            an("SD=%s", g5(sqrt(fval(V))));
        }
    }
    else sy("E(X): the integral is not finite, or has no exact value");
    cas_error = 0;
    next_part();
    head("Median and quartiles");
    double lo0 = fval(q[0].lo), hi0 = is_inf(q[n - 1].hi) ? lo0 + 1 : fval(q[n - 1].hi);
    for(int i = 0; i < nx; i++) { if(xv[i] < lo0) lo0 = xv[i]; if(xv[i] > hi0) hi0 = xv[i]; }
    for(int k = 0; k < 40 && mx_F(q, n, xv, pv, nx, hi0, true) < .76; k++) hi0 = lo0 + (hi0 - lo0) * 2;
    for(int w = 0; w < 3; w++) {
        static char const *const nm[3] = { "Median", "Lower quartile", "Upper quartile" };
        double P = w == 0 ? .5 : w == 1 ? .25 : .75, l = lo0, h = hi0, jump = NAN;
        for(int i = 0; i < nx; i++) if(mx_F(q, n, xv, pv, nx, xv[i], false) < P + 1e-9 && mx_F(q, n, xv, pv, nx, xv[i], true) > P - 1e-9) jump = xv[i];
        if(isfinite(jump)) { sy("P(X<%s) = %s, P(X" LE "%s) = %s: %s is reached there, so %s = %s", gg(jump), gn(mx_F(q, n, xv, pv, nx, jump, false), 4), gg(jump), gn(mx_F(q, n, xv, pv, nx, jump, true), 4), gg(P), w ? "the quartile" : "the median", gg(jump)); h = jump; }
        else {
            for(int k = 0; k < 60; k++) { double m = (l + h) / 2; if(mx_F(q, n, xv, pv, nx, m, true) < P) l = m; else h = m; }
            sy("%s: P(X" LE "x) = %s at x = %s", nm[w], gg(P), gn(h, 5));
        }
        if(!w) an("Median=%s", gn(h, 5));
    }
    next_part();
    if(a[12][0]) {
        cx g = parse(a[12], 12, &ok);
        if(!ok) return false;
        g = cas_subst(g, 23, X);
        head("E of the new variable");
        cx s1 = mx_sum(x, p, nx, g, "Exact values: "), v = fs_total(q, n, g, "Integral: ");
        if(!v || !s1 || cas_error) return fail("Math ERROR", "No exact integral found", 12);
        cx r = sm(cas_expand(c_add(s1, v)));
        fw("E(" R0 ") = " R1 "+" R2 " = " R3, g, s1, v, r);
        S->value(plab("E="), r);
        next_part();
    }
    if(a[10][0] || a[11][0]) {
        double lo = 0, hi = 0;
        if(a[10][0] && !value_of(a[10], &lo, 10, "A number")) return false;
        if(a[11][0] && !value_of(a[11], &hi, 11, "A number")) return false;
        head("The probability");
        double v = a[11][0] ? mx_F(q, n, xv, pv, nx, hi, true) : 1, u = a[10][0] ? mx_F(q, n, xv, pv, nx, lo, false) : 0, e = 0;
        if(a[10][0] && a[11][0] && hi < lo) return fail("Math ERROR", "From is above to", 10);
        sy("The exact values from there and the area under f(x):");
        if(a[10][0] && a[11][0]) sy("P(%s" LE "X" LE "%s) = %s", gg(lo), gg(hi), gn(v - u, 6));
        else if(a[10][0]) sy("P(X" GE "%s) = %s", gg(lo), gn(v - u, 6));
        else sy("P(X" LE "%s) = %s", gg(hi), gn(v - u, 6));
        an("P=%s", gn(v - u, 6));
        for(int i = 0; i < nx; i++) if((a[10][0] && fabs(xv[i] - lo) < 1e-9) || (a[11][0] && fabs(xv[i] - hi) < 1e-9 && !(a[10][0] && hi == lo))) e += pv[i];
        if(e > 0) { sy("(ends counted; without them %s)", gn(v - u - e, 6)); an("Without ends=%s", gn(v - u - e, 6)); }
    }
    cas_error = 0;
    return true;
}
