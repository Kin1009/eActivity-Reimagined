/* V110FMSTATS: Further Maths statistics (OCR B (MEI) H645: Y422, Y432) for Solve a Question, part of x_furth.c, after
   x_further2.h (its helpers). Listed after every A-level type and found by their own words. Each type writes what a
   mark scheme's lines have: the model, the values put in, the comparison, and the conclusion's sentence with ___ for
   the question's own words. Lines: sy, fw; answers: an, short enough for the big font (about 20 characters). */
#include "x_fstats_tab.h"
#define CHIS "\xe6\x56" SQ
#define RHO "\xe6\x50"
#define NU "\xe6\x4d"
static double fs_inv(int d, double df, double p)    /* the value with p below it */
{
    dist_t T = { d, d == D_NORMAL ? 0 : df, d == D_NORMAL ? 1 : 0, 0 };
    double x;
    return dm_inverse(&T, TAIL_LE, p, &x) ? x : NAN;
}
static double fs_up(int d, double df, double x)     /* the probability above x */
{
    dist_t T = { d, d == D_NORMAL ? 0 : df, d == D_NORMAL ? 1 : 0, 0 };
    return dm_prob(&T, TAIL_GE, x, 0);
}
static double fs_norm(double a, double b)           /* P(a<Z<b); an end may be infinite */
{
    double l = 0, h = 0, u;
    if(isfinite(a)) dm_norm_pq(a, &l, &u);
    if(isfinite(b)) dm_norm_pq(b, &h, &u); else h = 1;
    if(!isfinite(b) && isfinite(a)) { dm_norm_pq(a, &l, &u); return u; }
    return h - l;
}

/* the hypotheses as a part; def: what the letter stands for */
static void fs_hyp(char const *h0, char const *h1, char const *def)
{
    char t[120];
    head("Hypotheses");
    snprintf(t, sizeof t, "H0: %s", h0); sy_put(t);
    if(strlen(t) > 17) { an("Hypotheses"); answer_text(t); } else an("%s", t);
    snprintf(t, sizeof t, "H1: %s", h1); sy_put(t); answer_text(t);
    if(def) sy_put(def);
    next_part();
}
/* the conclusion as a part: what H1 says, eg for ___ */
static void fs_end(bool rej, double lv, char const *what, char const *eg)
{
    head("Conclusion");
    sy(rej ? "Significant: reject H0." : "Not significant: do not reject H0.");
    sy("There is %s evidence at the %J%% level to suggest that %s", rej ? "sufficient" : "insufficient", lv * 100, what);
    if(eg) ctx_hint(eg);
    an("%s H0", rej ? "Reject" : "Do not reject");
    next_part();
}
static char const *const rel3[3] = { "<", ">", NE };

//--- A sample's mean and spread --------------------------------------------------------------

typedef struct { double n, m, s; bool data; fl_t d; } fsam_t;
/* from the data (or pairs of them), its sums, or its mean and SD; fields first..: Data, Second data, n, Mean, SD,
   sum x, sum x2. Writes its part */
static bool fs_sample(A, int f0, fsam_t *o, bool sigma)
{
    double sx = 0, sxx = 0;
    bool hm, hs, h1, h2;
    double sd, x1, x2;
    if(!fs_num(a, f0 + 3, &o->m, &hm) || !fs_num(a, f0 + 4, &sd, &hs) || !fs_num(a, f0 + 5, &x1, &h1) || !fs_num(a, f0 + 6, &x2, &h2)) return false;
    o->data = a[f0][0] != 0;
    if(o->data) {
        if(!fs_list(a[f0], f0, &o->d, ML(M_A))) return false;
        if(a[f0 + 1][0]) {
            fl_t e;
            if(!fs_list(a[f0 + 1], f0 + 1, &e, ML(M_B))) return false;
            if(e.n != o->d.n) return fail("Dimension ERROR", "As many values in each list", f0 + 1);
            head("Differences");
            sy("Pairs: d = first data - second data");
            char t[420];
            int k = snprintf(t, sizeof t, "d:");
            for(int i = 0; i < e.n; i++) { o->d.x[i] -= e.x[i]; if(fabs(o->d.x[i]) < 1e-11) o->d.x[i] = 0; if(k < 390) k += snprintf(t + k, sizeof t - k, " %s%s", gg(o->d.x[i]), i < e.n - 1 ? "," : ""); }
            sy_put(t);
            next_part();
        }
        o->n = o->d.n;
        for(int i = 0; i < o->d.n; i++) { sx += o->d.x[i]; sxx += o->d.x[i] * o->d.x[i]; }
    }
    else {
        if(!a[f0 + 2][0]) return fail("Missing Value", "Type the data, or n and its\nmean and SD (or its sums)", hm || h1 ? f0 + 2 : f0);
        if(!fs_n(a, f0 + 2, &o->n)) return false;
        if(h1) { sx = x1; sxx = x2; if(!h2 && !(sigma && hs)) return fail("Missing Value", "Fill in " SGMA "x" SQ " too", f0 + 6); }
        else if(!hm) return fail("Missing Value", "Mean, or " SGMA "x and " SGMA "x" SQ, f0 + 3);
        else if(!hs) return fail("Missing Value", "SD, or " SGMA "x and " SGMA "x" SQ, f0 + 4);
    }
    if(o->data || h1) {
        head(sigma ? "Sample mean" : "Sample mean and variance");
        if(o->data) sy("n=%J, " SGMA "x=%J, " SGMA "x" SQ "=%J", o->n, sx, sxx);
        o->m = sx / o->n;
        sy(XBAR " = " SGMA "x" DIV "n = %J" DIV "%J = %E", sx, o->n, o->m);
        an("Mean=%F", o->m);
        o->s = NAN;
        if(o->n > 1 && (o->data || h2)) {
            double v = (sxx - sx * sx / o->n) / (o->n - 1);
            if(v < -1e-9 * fabs(sxx)) return fail("Range ERROR", "Check " SGMA "x and " SGMA "x" SQ, f0 + 5);
            if(v < 0) v = 0;
            o->s = sqrt(v);
            if(!sigma) {
                sy("s" SQ " = (" SGMA "x" SQ "-(" SGMA "x)" SQ DIV "n)" DIV "(n-1)");
                sy("= (%J-%B" SQ DIV "%J)" DIV "%J = %E", sxx, sx, o->n, o->n - 1, v);
                sy("s = " ROOT "%E = %E", v, o->s);
                an("s" SQ "=%E", v); an("s=%E", o->s);
            }
        }
        next_part();
    }
    else o->s = sd;
    if(sigma) { if(!hs) return fail("Missing Value", "SD: the population's " SIG, f0 + 4); o->s = sd; }
    if(!(o->s >= 0)) return fail("Range ERROR", "SD: 0 or more", f0 + 4);
    return true;
}

//--- Confidence interval -----------------------------------------------------------------------

/* 0 Data, 1 Second data, 2 n, 3 Mean, 4 SD, 5 sum x, 6 sum x2, 7 SD is, 8 Population, 9 Level, 10 +-, 11 Claimed, 12 Lower, 13 Upper */
static bool t_fci(A, uint8_t const *ch)
{
    double lv = 0.95, pm, cl, lo, hi, n;
    double wsd = NAN;                       /* the SD used, for the width wanted */
    bool hpm, hcl, hlo, hhi, sigma = ch[7] == 1, normal = ch[8] == 1;
    if(a[9][0]) { if(!value_of(a[9], &lv, 9, "Level: e.g. 95")) return false; if(lv >= 1) lv /= 100; }
    if(!(lv > 0 && lv < 1)) return fail("Range ERROR", "Level: e.g. 95", 9);
    if(!fs_num(a, 10, &pm, &hpm) || !fs_num(a, 11, &cl, &hcl) || !fs_num(a, 12, &lo, &hlo) || !fs_num(a, 13, &hi, &hhi)) return false;
    char L[32];
    nb(lv * 100, 10, L);
    double p = (1 + lv) / 2, z = fs_inv(D_NORMAL, 0, p), k;
    if(hlo || hhi) {                        /* the interval given: what made it */
        if(!hlo || !hhi) return fail("Missing Value", "Fill in both ends", hlo ? 13 : 12);
        if(!(lo < hi)) return fail("Range ERROR", "Lower end, then upper end", 12);
        double m = (lo + hi) / 2, h = (hi - lo) / 2;
        head("Mean from the interval");
        sy(XBAR " is halfway: (%B+%B)" DIV "2 = %J", lo, hi, m);
        an("Mean=%J", m);
        part_head("Half its width");
        sy("k" TM "SD" DIV ROOT "n = (%J-%B)" DIV "2 = %J", hi, lo, h);
        if(a[2][0]) {
            if(!fs_n(a, 2, &n)) return false;
            bool t = !sigma && n < 30 && n > 1;
            k = t ? fs_inv(D_STUDENT, n - 1, p) : z;
            sy("k = %D (%s, %s%%)", k, t ? "t, n-1 degrees of freedom" : "Normal", L);
            sy("SD = %J" TM ROOT "%J" DIV "%D = %E", h, n, k, h * sqrt(n) / k);
            sy("Variance = %E", h * h * n / k / k);
            an("SD=%E", h * sqrt(n) / k);
            if(t) { sy("(with the Normal value %D: SD = %E)", z, h * sqrt(n) / z); }
        }
        else if(a[4][0]) {
            double sd;
            if(!value_of(a[4], &sd, 4, "SD: a number")) return false;
            double q = z * sd / h; q *= q;
            sy("k = %D (Normal, %s%%)", z, L);
            sy(ROOT "n = %D" TM "%J" DIV "%J = %E", z, sd, h, sqrt(q));
            sy("n = %E, so n = %J", q, round(q));
            an("n=%J", round(q));
        }
        else an("Half-width=%J", h);
        next_part();
    }
    else if(hpm) {                          /* the software's line: a mean and +- */
        double m;
        if(!value_of(a[3], &m, 3, "Mean: a number")) return false;
        lo = m - fabs(pm); hi = m + fabs(pm);
        head("As a<" MU "<b");
        sy("%J-%J = %J, %J+%J = %J", m, fabs(pm), lo, m, fabs(pm), hi);
        sy("%F < " MU " < %F", lo, hi);
        an("%E<" MU "<%E", lo, hi);
        next_part();
    }
    else {
        fsam_t D;
        if(!fs_sample(a, 0, &D, sigma)) return false;
        n = D.n;
        bool small = n < 30, t = !sigma && small;
        k = t ? fs_inv(D_STUDENT, n - 1, p) : z;
        if(!isfinite(k)) return fail("Range ERROR", "n: 2 or more", 2);
        double se = D.s / sqrt(n);
        wsd = D.s;
        lo = D.m - k * se; hi = D.m + k * se;
        head("Confidence interval");
        if(sigma) sy(SIG " is known%s: Normal distribution", normal ? ", the population is Normal" : small ? "" : ", n is large (Central Limit Theorem)");
        else if(t) sy(SIG " is not known, n is small: t distribution, n-1 = %J degrees of freedom", n - 1);
        else sy("n is large: " XBAR " is nearly Normal (Central Limit Theorem), s used for " SIG);
        sy("Standard error = %s" DIV ROOT "n = %E" DIV ROOT "%J = %E", sigma ? SIG : "s", D.s, n, se);
        sy("(it is the standard deviation of the sample mean " XBAR ")");
        sy(XBAR " " PM " k" TM "%s" DIV ROOT "n, k = %D", sigma ? SIG : "s", k);
        sy("= %F " PM " %D" TM "%E" DIV ROOT "%J", D.m, k, D.s, n);
        sy("= %F " PM " %E", D.m, k * se);
        sy("%F < " MU " < %F", lo, hi);
        an("%E<" MU "<%E", lo, hi);
        if(!t && !sigma) sy("(t with %J degrees of freedom, k = %D, is allowed too)", n - 1, fs_inv(D_STUDENT, n - 1, p));
        part_head("Is it valid?");
        if(small && !normal) sy("Only if the population of ___ is Normal: n = %J is small, so the Central Limit Theorem does not help.", n);
        else if(small) sy("Yes: the population of ___ is Normal%s.", sigma ? "" : ", so the t distribution can be used although n is small");
        else {
            sy("Yes: n = %J is large, so by the Central Limit Theorem the sample mean is nearly Normal, whatever the population is.", n);
            sy("With a small sample (10, say): if the population is Normally distributed, the t distribution can be used.");
            sy("If it is not (or we do not know), the interval could not be found: the sample is too small for the Central Limit Theorem.");
        }
        sy("The sample must be random.");
        an(small && !normal ? "Only if Normal" : "Valid");
        next_part();
    }
    if(hcl) {
        bool in = lo <= cl && cl <= hi;
        head("The value claimed");
        if(in) {
            sy("%J is in the interval, so it may be right: the interval gives some support for ___.", cl);
            sy("But it is not proved: %s other values are in the interval too%s.", "many", fabs(cl - (lo + hi) / 2) > 0.7 * (hi - lo) / 2 ? ", and it is near one end" : "");
        }
        else sy("%J is not in the interval (it is %s it), so the interval suggests that %J is not right: the mean seems to be %s.", cl, cl < lo ? "below" : "above", cl, cl < lo ? "higher" : "lower");
        sy("The width is %E-%E = %E: a %s", hi, lo, hi - lo, "wide interval, or a large SD, means the values of ___ vary a lot.");
        sy("Against an earlier interval: a narrower one, a smaller SD or a centre nearer %J means more accurate now.", cl);
        an("%J %s", cl, in ? "is in it" : "is not in it");
        next_part();
    }
    if(a[14][0]) {
        double w, s = hlo || hhi || hpm ? NAN : wsd;
        if(!value_of(a[14], &w, 14, "Width: a number")) return false;
        if(!isfinite(s) && (!a[4][0] || !value_of(a[4], &s, 4, "SD: a number"))) return fail("Missing Value", "Fill in the SD", 4);
        if(!(w > 0)) return fail("Range ERROR", "Width: more than 0", 14);
        double q = 2 * z * s / w;
        head("Sample size for that width");
        sy("Width = 2" TM "%D" TM "%E" DIV ROOT "n " LE " %J", z, s, w);
        sy(ROOT "n " GE " 2" TM "%D" TM "%E" DIV "%J = %E", z, s, w, q);
        sy("n " GE " %E, so the smallest n is %J", q * q, ceil(q * q - 1e-9));
        an("n" GE "%J", ceil(q * q - 1e-9));
        next_part();
    }
    head("In words");
    sy("%s%% of the intervals found this way, from many samples, contain the population mean.", L);
    sy("A larger sample (or a lower level) makes the interval narrower.");
    if(hcl && cl != 0) return true;
    if(lo <= 0 && hi >= 0) sy("If ___ is a difference (after-before): 0 is in the interval, so it suggests there may be no difference.");
    else sy("If ___ is a difference (after-before): 0 is not in the interval, so it suggests there is a difference in the means.");
    return true;
}

//--- One sample's mean or median: t, Normal, Wilcoxon ---------------------------------------------

static bool fs_wilcoxon(fl_t *D, double m0, int h, double lv, bool pairs)
{
    double *d = ML(M_C), *rk = ML(M_D);
    int n = 0;
    char t[420];
    for(int i = 0; i < D->n; i++) { double v = D->x[i] - m0; if(fabs(v) > 1e-11) d[n++] = v; }
    char h0[60], h1[60];
    snprintf(h0, sizeof h0, "median = %s", gg(m0));
    snprintf(h1, sizeof h1, "median %s %s", rel3[h], gg(m0));
    fs_hyp(h0, h1, pairs ? "(the population median of the differences ___)" : "(the population median ___)");
    if(n < 2) return fail("Range ERROR", "More values are needed", 0);
    for(int i = 0; i < n; i++) {
        int less = 0, same = 0;
        for(int j = 0; j < n; j++) { double e = fabs(d[j]) - fabs(d[i]); if(fabs(e) < 1e-9) same++; else if(e < 0) less++; }
        rk[i] = less + (same + 1) / 2.0;
    }
    head("Rank the differences");
    if(m0 != 0 || !pairs) {
        int k = snprintf(t, sizeof t, "Value-%s:", gb(m0));
        for(int i = 0; i < n && k < 390; i++) k += snprintf(t + k, sizeof t - k, " %s%s", gn(d[i], 6), i < n - 1 ? "," : "");
        sy_put(t);
    }
    if(n < D->n) sy("(%d with no difference left out: n = %d)", D->n - n, n);
    double wp = 0, wm = 0;
    sy("Ranks by size, 1 the smallest%s:", "");
    int k = snprintf(t, sizeof t, "Ranks:");
    for(int i = 0; i < n && k < 390; i++) k += snprintf(t + k, sizeof t - k, " %s%s", gg(rk[i]), i < n - 1 ? "," : "");
    sy_put(t);
    for(int s = 0; s < 2; s++) {
        k = snprintf(t, sizeof t, s ? "W- (below) = " : "W+ (above) = ");
        double w = 0;
        bool any = false;
        for(int i = 0; i < n; i++) if((d[i] < 0) == (s == 1)) { w += rk[i]; if(k < 390) k += snprintf(t + k, sizeof t - k, "%s%s", any ? "+" : "", gg(rk[i])); any = true; }
        if(k < 390) snprintf(t + k, sizeof t - k, any ? " = %s" : "%s", any ? gg(w) : "0");
        sy_put(t);
        if(s) wm = w; else wp = w;
    }
    sy("Check: W+ + W- = %J = n(n+1)" DIV "2", wp + wm);
    double T = h == 0 ? wp : h == 1 ? wm : fmin(wp, wm);
    if(h < 2) sy("H1 says %s, so W%s should be small: T = %J", h ? "greater" : "less", h ? "-" : "+", T);
    else sy("T is the smaller: T = %J", T);
    an("W+=%J, W-=%J", wp, wm);
    answer_text("T is the test statistic");
    part_head("Compare with the critical value");
    double tail = h == 2 ? lv / 2 : lv;
    int c = fabs(tail - .05) < 1e-9 ? 0 : fabs(tail - .025) < 1e-9 ? 1 : fabs(tail - .01) < 1e-9 ? 2 : fabs(tail - .005) < 1e-9 ? 3 : -1;
    if(c < 0 || n < 5 || n > 50) return fail("Range ERROR", c < 0 ? "Level: not in the Wilcoxon tables" : "Wilcoxon tables: n from 5 to 50", c < 0 ? 9 : 0);
    int cv = wilc_cv[n - 5][c];
    sy("Wilcoxon table, n = %d, %J%%, %s-tailed", n, lv * 100, h == 2 ? "2" : "1");
    if(cv < 0) { sy("No critical value: n is too small to reject H0 at this level."); an("No critical value"); }
    else { sy("Critical value %d", cv); sy("%J %s %d", T, T <= cv ? LE : ">", cv); sy("(reject H0 when T is the critical value or less)"); an("%J%s%d", T, T <= cv ? LE : ">", cv); }
    next_part();
    snprintf(t, sizeof t, "the median ___ %s %s", h == 0 ? "is less than" : h == 1 ? "is greater than" : "is not", gg(m0));
    fs_end(cv >= 0 && T <= cv, lv, t, "concentration of nitrate");
    head("What it assumes");
    sy("The population of ___ is symmetrical about its median, and the sample is random. It need not be Normal.");
    return true;
}
/* 0 Data, 1 Second data, 2 n, 3 Mean, 4 SD, 5 sum x, 6 sum x2, 7 H0 value, 8 H1, 9 Level, 10 Test, 11 normality p, 12 plot */
static bool t_fmean(A, uint8_t const *ch)
{
    double m0, lv, pn;
    bool hp;
    if(!value_of(a[7], &m0, 7, "The value in H0") || !level_of(a[9], &lv, 9) || !fs_num(a, 11, &pn, &hp)) return false;
    int h = ch[8] < 3 ? ch[8] : 0, test = ch[10], plot = ch[12];
    bool pairs = a[1][0] != 0;
    if(hp && pn > 1) pn /= 100;
    bool curved = plot == 2 || (hp && pn < 0.05);
    if(!test) test = plot || hp ? (curved ? 3 : 1) : 1;
    char const *pop = pairs ? "differences" : "___";
    if(ch[10] == 0 || plot || hp) {
        head("Which test?");
        if(plot) sy(plot == 1 ? "The Normal probability plot is roughly straight, which fits a Normal distribution." : "The Normal probability plot is not close to a straight line, which does not fit a Normal distribution.");
        if(hp) sy("(H0 of the test for Normality: the Normal distribution fits the data)");
        if(hp) sy("The p-value %J is %s: %s", pn, pn < 0.05 ? "low (below 0.05)" : "not low (above 0.05)", pn < 0.05 ? "evidence that the data do not come from a Normal distribution." : "consistent with the data coming from a Normal distribution.");
        if(test == 1) {
            sy("Use a t test: it needs the population of %s to be Normal, and " SIG " is not known%s.", pop, pairs ? " (a paired t test, on the differences)" : "");
            if(!plot && !hp) sy("(Nothing says it is Normal? Then a Wilcoxon test.)");
        }
        else if(test == 2) sy("Use a Normal test: " SIG " is known, or the sample is large.");
        else sy("Use a Wilcoxon test, on the median: a t test needs a Normal population.");
        an(test == 1 ? pairs ? "Paired t test" : "t test" : test == 2 ? "Normal test" : "Wilcoxon test");
        next_part();
    }
    if(test == 3) {
        fl_t D;
        if(!a[0][0]) return fail("Missing Value", "A Wilcoxon test needs the data", 0);
        if(!fs_list(a[0], 0, &D, ML(M_A))) return false;
        if(pairs) {
            fl_t e;
            if(!fs_list(a[1], 1, &e, ML(M_B))) return false;
            if(e.n != D.n) return fail("Dimension ERROR", "As many values in each list", 1);
            head("Differences");
            sy("d = first data - second data, for each pair");
            char t[420];
            int k = snprintf(t, sizeof t, "d:");
            for(int i = 0; i < e.n; i++) { D.x[i] -= e.x[i]; if(fabs(D.x[i]) < 1e-11) D.x[i] = 0; if(k < 390) k += snprintf(t + k, sizeof t - k, " %s%s", gg(D.x[i]), i < e.n - 1 ? "," : ""); }
            sy_put(t);
            next_part();
        }
        return fs_wilcoxon(&D, m0, h, lv, pairs);
    }
    char h0[60], h1[60], t[160];
    snprintf(h0, sizeof h0, MU "=%s", gg(m0));
    snprintf(h1, sizeof h1, MU "%s%s", rel3[h], gg(m0));
    fs_hyp(h0, h1, pairs ? "where " MU " is the population mean of the differences ___" : "where " MU " is the population mean ___");
    fsam_t D;
    bool sigma = test == 2 && a[4][0];
    if(!fs_sample(a, 0, &D, sigma)) return false;
    if(!(D.s > 0)) return fail("Range ERROR", "SD: more than 0", 4);
    double st = (D.m - m0) / (D.s / sqrt(D.n)), df = D.n - 1, tail = h == 2 ? lv / 2 : lv;
    int d = test == 2 ? D_NORMAL : D_STUDENT;
    char const *nm = test == 2 ? "z" : "t";
    if(test == 1 && D.n < 2) return fail("Range ERROR", "n: 2 or more", 2);
    head("Test statistic");
    sy("%s = (" XBAR "-" MU ")" DIV "(%s" DIV ROOT "n)", nm, sigma ? SIG : "s");
    sy("= (%F-%B)" DIV "(%E" DIV ROOT "%J) = %D", D.m, m0, D.s, D.n, st);
    an("%s=%D", nm, st);
    part_head("Compare with the critical value");
    double cv = fs_inv(d, df, 1 - tail), pv = h == 0 ? fs_up(d, df, -st) : h == 1 ? fs_up(d, df, st) : 2 * fs_up(d, df, fabs(st));
    if(test == 1) sy("t distribution, n-1 = %J degrees of freedom, %J%%, %s-tailed", df, lv * 100, h == 2 ? "2" : "1");
    else sy("Normal N(0, 1), %J%%, %s-tailed", lv * 100, h == 2 ? "2" : "1");
    char const *cs = gn(cv, 4), *ss = gn(st, 4);
    bool rej = h == 0 ? st < -cv : h == 1 ? st > cv : fabs(st) > cv;
    sy("Critical value %s%s", h == 0 ? "\x87" : h == 2 ? PM : "", cs);
    if(h == 0) snprintf(t, sizeof t, "%s %s \x87%s", ss, rej ? "<" : ">", cs);
    else if(h == 1) snprintf(t, sizeof t, "%s %s %s", ss, rej ? ">" : "<", cs);
    else snprintf(t, sizeof t, "|%s| %s %s", ss, rej ? ">" : "<", cs);
    sy_put(t);
    sy("(or: p-value %D %s %J)", pv, rej ? "<" : ">", lv);
    an("%s", t);
    next_part();
    snprintf(t, sizeof t, "the mean ___ %s %s", h == 0 ? "is less than" : h == 1 ? "exceeds" : "is different from", gg(m0));
    fs_end(rej, lv, t, "percentage of the chemical");
    head("What it assumes");
    if(test == 1) sy("The population of %s is Normally distributed, and the sample is random.", pop);
    else sy("The sample is random%s.", D.n < 30 ? ", and the population is Normally distributed" : "; it is large, so the sample mean is nearly Normal (Central Limit Theorem)");
    return true;
}

//--- Chi squared ------------------------------------------------------------------------------------

/* 4 decimal places, as the spreadsheets in the questions */
static char const *g4d(double v) { return gg(floor(v * 1e4 + .5) / 1e4); }
static void fs_chi_end(double X, double df, double lv, char const *what, char const *eg)
{
    head("Compare with the critical value");
    double cv = fs_inv(D_CHI2, df, 1 - lv);
    sy(CHIS " with %J degree%s of freedom, %J%%: critical value %D", df, df == 1 ? "" : "s", lv * 100, cv);
    bool rej = X > cv;
    sy("%D %s %D", X, rej ? ">" : "<", cv);
    sy("(or: p-value %D %s %J)", fs_up(D_CHI2, df, X), rej ? "<" : ">", lv);
    an("%D%s%D", X, rej ? ">" : "<", cv);
    next_part();
    fs_end(rej, lv, what, eg);
}
/* 0..5 rows, 6 Level */
static bool t_fchi(A)
{
    double lv, *o = ML(M_A), rs[6] = { 0 }, cs[12] = { 0 }, N = 0, X = 0;
    int r = 0, c = 0;
    if(!level_of(a[6], &lv, 6)) return false;
    for(int i = 0; i < 6 && a[i][0]; i++) {
        fl_t q;
        if(!fs_list(a[i], i, &q, ML(M_H))) return false;
        if(q.n > 10 || q.n < 2) return fail("Range ERROR", "A row: 2 to 10 numbers", i);
        if(!i) c = q.n;
        if(q.n != c) return fail("Dimension ERROR", "As many numbers in each row", i);
        for(int j = 0; j < c; j++) { if(q.x[j] < 0) return fail("Range ERROR", "How many: 0 or more", i); o[i * 10 + j] = q.x[j]; rs[i] += q.x[j]; cs[j] += q.x[j]; N += q.x[j]; }
        r++;
    }
    if(r < 2) return fail("Missing Value", "At least two rows", r);
    for(int j = 0; j < c; j++) if(!(cs[j] > 0)) return fail("Range ERROR", "A column adds up to 0", 0);
    for(int i = 0; i < r; i++) if(!(rs[i] > 0)) return fail("Range ERROR", "A row adds up to 0", i);
    char t[420];
    fs_hyp("no association", "an association", "between ___ and ___ (the two things in the table)");
    head("Expected frequencies");
    sy("Row total" TM "column total" DIV "total, e.g. %J" TM "%J" DIV "%J = %s", rs[0], cs[0], N, g4d(rs[0] * cs[0] / N));
    bool low = false;
    for(int i = 0; i < r; i++) {
        int k = snprintf(t, sizeof t, "Row %d: ", i + 1);
        for(int j = 0; j < c; j++) { double e = rs[i] * cs[j] / N; if(e < 5) low = true; k += snprintf(t + k, sizeof t - k, "%s%s", g4d(e), j < c - 1 ? ", " : ""); }
        sy_put(t);
        if(i < 4 && c <= 3) {
            char u[80];
            int m = i ? snprintf(u, sizeof u, "    ") : 0;
            for(int j = 0; j < c; j++) m += snprintf(u + m, sizeof u - m, "%s%s", gn(rs[i] * cs[j] / N, 4), j < c - 1 ? ", " : "");
            if(!i) an("%s", u); else answer_text(u);
        }
    }
    if(low) sy("An expected frequency is under 5: combine that row or column with the next one, then test again.");
    part_head("Contributions (O-E)" SQ DIV "E");
    int bi = 0, bj = 0; double best = -1;
    for(int i = 0; i < r; i++) {
        int k = snprintf(t, sizeof t, "Row %d: ", i + 1);
        for(int j = 0; j < c; j++) {
            double e = rs[i] * cs[j] / N, q = (o[i * 10 + j] - e) * (o[i * 10 + j] - e) / e;
            X += q;
            if(q > best) { best = q; bi = i; bj = j; }
            k += snprintf(t + k, sizeof t - k, "%s%s", g4d(q), j < c - 1 ? ", " : "");
        }
        sy_put(t);
        if(i < 4 && c <= 3) {
            char u[80];
            int m = i ? snprintf(u, sizeof u, "    ") : 0;
            for(int j = 0; j < c; j++) { double e = rs[i] * cs[j] / N; m += snprintf(u + m, sizeof u - m, "%s%s", gn((o[i * 10 + j] - e) * (o[i * 10 + j] - e) / e, 4), j < c - 1 ? ", " : ""); }
            if(!i) an("%s", u); else answer_text(u);
        }
    }
    sy("X" SQ " = their sum = %E", X);
    snprintf(t, sizeof t, "    X" SQ "=%s", g5(X)); answer_text(t);
    next_part();
    sy("Degrees of freedom: (%d-1)" TM "(%d-1) = %d", r, c, (r - 1) * (c - 1));
    fs_chi_end(X, (r - 1) * (c - 1), lv, "there is an association between ___ and ___", "place and distance");
    if(r == 2 && c == 2) {                  /* V200AQAFM: AQA's 2 by 2 table: Yates' correction */
        double Y = 0;
        head("With Yates' correction (AQA)");
        sy("A 2 by 2 table has 1 degree of freedom: take 0.5 from each |O-E|");
        for(int i = 0; i < 4; i++) {
            double ex = rs[i / 2] * cs[i % 2] / N, df = fabs(o[i / 2 * 10 + i % 2] - ex) - .5, q = df * df / ex;
            Y += q;
            sy("(|%s-%s|-0.5)" SQ DIV "%s = %s", gg(o[i / 2 * 10 + i % 2]), g4d(ex), g4d(ex), g4d(q));
        }
        sy("X" SQ " = %s", g5(Y));
        an("Yates X" SQ "=%s", g5(Y));
        next_part();
        fs_chi_end(Y, 1, lv, "there is an association between ___ and ___", NULL);
    }
    head("What the contributions show");
    double e = rs[bi] * cs[bj] / N;
    sy("Largest: row %d, column %d, %D. Observed %J is %s than expected %D, so ___ is %s likely there than if there were no association.", bi + 1, bj + 1, best, o[bi * 10 + bj], o[bi * 10 + bj] > e ? "more" : "fewer", e, o[bi * 10 + bj] > e ? "more" : "less");
    for(int w = 0; w < 2; w++) for(int i = 0; i < (w ? c : r); i++) {      /* each row, then each column: its largest */
        int m = w ? r : c, at = 0;
        double top = -1, O = 0, E = 0;
        for(int j = 0; j < m; j++) {
            int y = w ? j : i, x = w ? i : j;
            double ex = rs[y] * cs[x] / N, ob = o[y * 10 + x], q = (ob - ex) * (ob - ex) / ex;
            if(q > top) { top = q; at = j; O = ob; E = ex; }
        }
        char const *R = w ? "Column" : "Row", *K = w ? "row" : "column";
        if(top < .5) sy("%s %d: all small, so about as many as expected.", R, i + 1);
        else sy(O > E ? "%s %d: largest in %s %d, %D. More there than expected (%J, not %D)." : "%s %d: largest in %s %d, %D. Fewer there than expected (%J, not %D).",
                R, i + 1, K, at + 1, top, O, E);
    }
    sy("Small contributions (under 1): about as many as expected.");
    return true;
}
/* 0 Observed, 1 Model, 2 list, 3 First x, 4 n, 5 p or lambda, 6 Last class, 7 Level */
static bool t_fgof(A, uint8_t const *ch)
{
    static char const *const mn[6] = { "uniform", "", "", "binomial", "Poisson", "geometric" };
    fl_t O, Q;
    double lv, N = 0, sxf = 0, x0 = 0, n = 0, par = NAN;
    int mod = ch[1];
    bool more = ch[6] == 0, est = false;
    double *E = ML(M_C), *P = ML(M_D), *OO = ML(M_E1);
    char t[420];
    if(!fs_list(a[0], 0, &O, ML(M_A)) || !level_of(a[7], &lv, 7)) return false;
    int c = O.n;
    if(c < 2) return fail("Range ERROR", "2 or more classes", 0);
    if(mod == 5) x0 = 1;
    if(a[3][0] && !value_of(a[3], &x0, 3, "A whole number")) return false;
    for(int i = 0; i < c; i++) { N += O.x[i]; sxf += (x0 + i) * O.x[i]; }
    if(!(N > 0)) return fail("Range ERROR", "Observed: how many in each", 0);
    if(mod == 0) for(int i = 0; i < c; i++) P[i] = 1.0 / c;
    else if(mod == 1 || mod == 2) {
        double s = 0;
        if(!a[2][0]) return fail("Missing Value", "Type the model's numbers", 2);
        if(!fs_list(a[2], 2, &Q, ML(M_B))) return false;
        if(Q.n != c) return fail("Dimension ERROR", "One for each observed number", 2);
        for(int i = 0; i < c; i++) { if(Q.x[i] < 0) return fail("Range ERROR", "0 or more", 2); s += Q.x[i]; }
        for(int i = 0; i < c; i++) P[i] = Q.x[i] / s;
    }
    else {
        double m = sxf / N;
        if(mod == 3 && !fs_n(a, 4, &n)) return false;
        if(a[5][0]) { if(!value_of(a[5], &par, 5, "A number")) return false; }
        else {
            est = true;
            head("Estimate from the data");
            sy("Mean = " SGMA "xf" DIV SGMA "f = %J" DIV "%J = %E", sxf, N, m);
            if(mod == 3) { par = m / n; sy("p = mean" DIV "n = %E" DIV "%J = %E", m, n, par); an("p=%E", par); }
            else if(mod == 4) { par = m; sy("so " LAM " = %E", par); an("Mean=%E", par); }
            else { par = 1 / m; sy("p = 1" DIV "mean = %E", par); an("p=%E", par); }
            next_part();
        }
        if(!(par > 0) || (mod != 4 && par > 1)) return fail("Range ERROR", "p: 0 to 1, or the mean", 5);
        dist_t T = { mod == 3 ? D_BINOMIAL : mod == 4 ? D_POISSON : D_GEOMETRIC, mod == 3 ? n : par, mod == 3 ? par : 0, 0 };
        for(int i = 0; i < c; i++) P[i] = i == c - 1 && more ? (x0 + i > 0 ? dm_prob(&T, TAIL_GE, x0 + i, 0) : 1) : dm_pdf(&T, x0 + i);
    }
    if(mod == 0) fs_hyp("the uniform model fits", "it does not fit", "(all ___ are equally likely)");
    else if(mod < 3) fs_hyp("the model fits", "it does not fit", "(___ is in the proportions given)");
    else {
        char h0[60];
        snprintf(h0, sizeof h0, "the %s model fits", mn[mod]);
        fs_hyp(h0, "it does not fit", "for ___");
    }
    head("Expected frequencies");
    if(mod == 3) sy("X~B(%J, %E): %J" TM "P(X=x)", n, par, N);
    else if(mod == 4) sy("X~Po(%E): %J" TM "P(X=x)", par, N);
    else if(mod == 5) sy("X~Geo(%E): %J" TM "P(X=x)", par, N);
    else sy("%J" TM "each probability", N);
    int k = snprintf(t, sizeof t, "Expected:");
    for(int i = 0; i < c; i++) {
        E[i] = N * P[i]; OO[i] = O.x[i];
        if(mod >= 3 && c <= 12) sy("P(X%s%J)=%D, expected %E", i == c - 1 && more ? GE : "=", x0 + i, P[i], E[i]);
        if(k < 390) k += snprintf(t + k, sizeof t - k, " %s%s", gn(E[i], 4), i < c - 1 ? "," : "");
    }
    if(mod < 3) sy_put(t);
    an("%s", c <= 4 ? t : "Expected: below");
    /* classes under 5 joined to their neighbour */
    int g = c;
    bool joined = false;
    while(g > 2) {
        int w = -1;
        for(int i = 0; i < g; i++) if(E[i] < 5 && (w < 0 || E[i] < E[w])) w = i;
        if(w < 0) break;
        int b = w == 0 ? 0 : w == g - 1 ? w - 1 : E[w - 1] < E[w + 1] ? w - 1 : w;
        E[b] += E[b + 1]; OO[b] += OO[b + 1];
        for(int i = b + 1; i < g - 1; i++) { E[i] = E[i + 1]; OO[i] = OO[i + 1]; }
        g--;
        joined = true;
    }
    if(joined) {
        sy("Classes with an expected frequency under 5 are combined:");
        k = snprintf(t, sizeof t, "Observed:");
        for(int i = 0; i < g && k < 390; i++) k += snprintf(t + k, sizeof t - k, " %s%s", gg(OO[i]), i < g - 1 ? "," : "");
        sy_put(t);
        k = snprintf(t, sizeof t, "Expected:");
        for(int i = 0; i < g && k < 390; i++) k += snprintf(t + k, sizeof t - k, " %s%s", gn(E[i], 4), i < g - 1 ? "," : "");
        sy_put(t);
    }
    part_head("Contributions (O-E)" SQ DIV "E");
    double X = 0;
    k = 0;
    for(int i = 0; i < g; i++) { double q = (OO[i] - E[i]) * (OO[i] - E[i]) / E[i]; X += q; if(k < 390) k += snprintf(t + k, sizeof t - k, "%s%s", gn(q, 4), i < g - 1 ? ", " : ""); }
    sy_put(t);
    sy("X" SQ " = their sum = %E", X);
    an("X" SQ "=%E", X);
    next_part();
    int df = g - 1 - (est ? 1 : 0);
    if(df < 1) return fail("Math ERROR", "Too few classes for this test", 0);
    sy("Degrees of freedom: %d class%s-1%s = %d", g, "es", est ? "-1 (a value found from the data)" : "", df);
    snprintf(t, sizeof t, "the %s model %s", mod < 3 && mod ? "given" : mn[mod], "does not fit ___");
    fs_chi_end(X, df, lv, t, "the number of goals");
    if(X <= fs_inv(D_CHI2, df, 1 - lv)) sy("So the model may be suitable: the test does not prove it.");
    return true;
}

//--- Correlation and regression ----------------------------------------------------------------------

/* the test of a coefficient r (rho: Pearson's; or Spearman's), cv known */
static void fs_rtest(double r, double n, double cv, int h, double lv, bool sp, char const *tbl)
{
    char t[160];
    head("Compare with the critical value");
    sy("n = %J, %J%%, %s-tailed%s", n, lv * 100, h == 2 ? "2" : "1", tbl);
    if(!(cv > 0)) { sy("No critical value: n is too small to reject H0 at this level."); an("No critical value"); next_part(); }
    else {
        char const *cs = gn(cv, 4), *rs = gn(r, 4);
        bool rej = h == 0 ? r < -cv : h == 1 ? r > cv : fabs(r) > cv;
        sy("Critical value %s%s", h == 0 ? "\x87" : "", cs);
        if(h == 0) snprintf(t, sizeof t, "%s %s \x87%s", rs, rej ? "<" : ">", cs);
        else if(h == 1) snprintf(t, sizeof t, "%s %s %s", rs, rej ? ">" : "<", cs);
        else if(r < 0) snprintf(t, sizeof t, "|%s| %s %s", rs, rej ? ">" : "<", cs);
        else snprintf(t, sizeof t, "%s %s %s", rs, rej ? ">" : "<", cs);
        sy_put(t);
        an("%s", t);
        next_part();
        snprintf(t, sizeof t, "there is %s%s between ___ and ___", h == 0 ? "negative " : h == 1 ? "positive " : "", sp ? "association" : "correlation");
        fs_end(rej, lv, t, "speed and distance");
    }
}
static bool fs_pearson_cv(double n, int h, double lv, double *cv)
{
    double tv = fs_inv(D_STUDENT, n - 2, 1 - (h == 2 ? lv / 2 : lv));
    *cv = tv / sqrt(n - 2 + tv * tv);
    return isfinite(*cv);
}
/* 0 n, 1-5 sums x y x2 y2 xy, 6 x data, 7 y data, 8 y at x, 9 x at y, 10 Point, 11 H1, 12 Level */
static bool t_freg(A, uint8_t const *ch)
{
    double n = 0, s[5] = { 0 }, lv = 0, lo = NAN, hi = NAN, ylo = NAN, yhi = NAN;
    bool have[5], data = a[6][0] || a[7][0], hx, hy;
    double ax, ay;
    fl_t X, Y;
    if(a[12][0] && !level_of(a[12], &lv, 12)) return false;
    if(!fs_num(a, 8, &ax, &hx) || !fs_num(a, 9, &ay, &hy)) return false;
    if(data) {
        if(!fs_list(a[6], 6, &X, ML(M_A)) || !fs_list(a[7], 7, &Y, ML(M_B))) return false;
        if(X.n != Y.n) return fail("Dimension ERROR", "As many x values as y values", 7);
        n = X.n;
        lo = hi = X.x[0]; ylo = yhi = Y.x[0];
        for(int i = 0; i < X.n; i++) {
            double x = X.x[i], y = Y.x[i];
            s[0] += x; s[1] += y; s[2] += x * x; s[3] += y * y; s[4] += x * y;
            lo = fmin(lo, x); hi = fmax(hi, x); ylo = fmin(ylo, y); yhi = fmax(yhi, y);
        }
        for(int i = 0; i < 5; i++) have[i] = true;
        head("The sums");
        sy("n=%J, " SGMA "x=%J, " SGMA "y=%J", n, s[0], s[1]);
        sy(SGMA "x" SQ "=%J, " SGMA "y" SQ "=%J, " SGMA "xy=%J", s[2], s[3], s[4]);
        next_part();
    }
    else {
        if(!a[0][0]) return fail("Missing Value", "n and the sums, or the data", 0);
        if(!fs_n(a, 0, &n)) return false;
        for(int i = 0; i < 5; i++) if(!fs_num(a, i + 1, &s[i], &have[i])) return false;
        if(!have[0] || !have[1] || !have[4]) return fail("Missing Value", "The sums the question gives", !have[0] ? 1 : !have[1] ? 2 : 5);
        if(!have[2] && !have[3]) return fail("Missing Value", SGMA "x" SQ " or " SGMA "y" SQ, 3);
    }
    if(n < 3) return fail("Range ERROR", "n: 3 or more", 0);
    double Sxy = s[4] - s[0] * s[1] / n, Sxx = s[2] - s[0] * s[0] / n, Syy = s[3] - s[1] * s[1] / n;
    if((have[2] && !(Sxx > 0)) || (have[3] && !(Syy > 0))) return fail("Range ERROR", "Check the sums", 1);
    head(have[2] && have[3] ? "Correlation coefficient r" : "Sxy and Sxx");
    sy("Sxy = " SGMA "xy-" SGMA "x" SGMA "y" DIV "n = %J-%B" TM "%B" DIV "%J = %E", s[4], s[0], s[1], n, Sxy);
    if(have[2]) sy("Sxx = " SGMA "x" SQ "-(" SGMA "x)" SQ DIV "n = %J-%B" SQ DIV "%J = %E", s[2], s[0], n, Sxx);
    if(have[3]) sy("Syy = " SGMA "y" SQ "-(" SGMA "y)" SQ DIV "n = %J-%B" SQ DIV "%J = %E", s[3], s[1], n, Syy);
    double r = NAN;
    if(have[2] && have[3]) {
        r = Sxy / sqrt(Sxx * Syy);
        if(fabs(r) > 1 + 1e-9) return fail("Range ERROR", "Check the sums: r is over 1", 1);
        sy("r = Sxy" DIV ROOT "(Sxx" TM "Syy) = %E" DIV ROOT "(%E" TM "%E) = %D", Sxy, Sxx, Syy, r);
        sy("r" SQ " = %D", r * r);
        an("r=%D", r);
    }
    next_part();
    if(lv > 0 && isfinite(r)) {
        int h = ch[11] < 3 ? ch[11] : 0;
        char h1[40];
        double cv;
        snprintf(h1, sizeof h1, RHO "%s0", rel3[h]);
        fs_hyp(RHO "=0", h1, "where " RHO " is the population correlation coefficient (pmcc) between ___ and ___");
        if(!fs_pearson_cv(n, h, lv, &cv)) return fail("Math ERROR", NULL, 0);
        fs_rtest(r, n, cv, h, lv, false, " (table for r)");
        head("Why a test on r?");
        sy("The points on the scatter diagram should be roughly in an ellipse: then the population may be bivariate Normal, which the test needs.");
        sy("Both variables must be random. If ___ is chosen (not random), it has no probability distribution, so no test on r.");
        sy("Not an ellipse? Use Spearman's rank test.");
        next_part();
    }
    double mx = s[0] / n, my = s[1] / n;
    for(int w = 0; w < 2; w++) {            /* y on x, then x on y */
        if(!have[2 + w]) continue;
        double m = Sxy / (w ? Syy : Sxx), c = w ? mx - m * my : my - m * mx;
        char const *Yv = w ? "x" : "y", *Xv = w ? "y" : "x";
        head(w ? "Regression line of x on y" : "Regression line of y on x");
        sy("gradient b = Sxy" DIV "%s = %E" DIV "%E = %E", w ? "Syy" : "Sxx", Sxy, w ? Syy : Sxx, m);
        sy(XBAR "=%F, y mean=%F", mx, my);
        sy("%s-%B = %E(%s-%B)", Yv, w ? mx : my, m, Xv, w ? my : mx);
        char q[80];
        snprintf(q, sizeof q, "%s=%s%s%s%s", Yv, g5(m), Xv, c < 0 ? "\x87" : "+", g5(fabs(c)));
        sy_put(q);
        an("%s", q);
        next_part();
        if(w ? hy : hx) {
            double v = w ? ay : ax, e = m * v + c, L = w ? ylo : lo, H = w ? yhi : hi;
            char hd[40];
            snprintf(hd, sizeof hd, "Estimate %s when %s=%s", Yv, Xv, gg(v));
            head(hd);
            sy("%s = %E" TM "%B%s%E = %E", Yv, m, v, c < 0 ? "\x87" : "+", fabs(c), e);
            if(isfinite(r)) sy("r" SQ "=%C: %s", r * r, r * r >= .8 ? "close to 1, so the points lie close to the line" : r * r >= .5 ? "not very close to 1, so only moderately reliable" : "low, so not reliable");
            if(isfinite(L)) sy(v < L || v > H ? "%s is outside the data (%s to %s): extrapolation, not reliable." : "%s is inside the data (%s to %s): interpolation.", gg(v), gg(L), gg(H));
            an("%s=%D", Yv, e);
            next_part();
        }
    }
    if(a[10][0]) {
        fl_t p;
        if(!fs_list(a[10], 10, &p, ML(M_C))) return false;
        if(p.n != 2 || !have[2]) return fail("Syntax ERROR", "Point: x,y", 10);
        double m = Sxy / Sxx, c = my - m * mx, f = m * p.x[0] + c;
        head("Residual");
        sy("The line gives y = %E at x = %J", f, p.x[0]);
        sy("Residual = observed-predicted = %J-%B = %E", p.x[1], f, p.x[1] - f);
        an("Residual=%E", p.x[1] - f);
        next_part();
    }
    head("Which line?");
    sy("To estimate y use the line of y on x; to estimate x use x on y (when both are random). Both go through (" XBAR ", y mean).");
    return true;
}
/* 0 Line, 1 r2, 2 r, 3 at, 4 from, 5 to */
static bool t_fest(A)
{
    bool ok = true, h2, hr, hl, hh;
    double r2, r, lo, hi;
    cx e = fparse(a[0], 0, &ok, false);
    if(!ok) return false;
    fl_t P;
    if(!fs_num(a, 1, &r2, &h2) || !fs_num(a, 2, &r, &hr) || !fs_num(a, 4, &lo, &hl) || !fs_num(a, 5, &hi, &hh) || !fs_list(a[3], 3, &P, ML(M_A))) return false;
    if(!h2 && hr) r2 = r * r;
    if(h2 && !(r2 >= 0 && r2 <= 1)) return fail("Range ERROR", "r" SQ ": 0 to 1", 1);
    bool any = h2 || hr;
    int in = S_X;
    if(c_type(e) == C_REL) {
        cx l = c_arg(e, 0), rr = c_arg(e, 1);
        in = c_type(l) == C_SYM ? (c_free_of(rr, S_X) ? SY : S_X) : S_X;
        if(c_type(l) == C_SYM) e = rr;
        else { cx q = lin1(c_sub(l, rr), SY); if(!q) return fail("Syntax ERROR", "Line: as printed, y=...", 0); e = q; }
    }
    else if(c_free_of(e, S_X)) in = SY;
    char const *Xv = in == SY ? "y" : "x", *Yv = in == SY ? "x" : "y";
    double v[8];
    head("Put the values in the line");
    int n = P.n > 8 ? 8 : P.n;
    for(int i = 0; i < n; i++) {
        v[i] = ev_at(e, in, P.x[i], -1, 0);
        if(!isfinite(v[i])) return fail("Math ERROR", NULL, 3);
        sy("%s = %J: %s = %F", Xv, P.x[i], Yv, v[i]);
        if(!i) an("%s=%J: %D", Xv, P.x[i], v[i]); else { char t[90]; snprintf(t, sizeof t, "     %s=%s: %s", Xv, gg(P.x[i]), gn(v[i], 4)); answer_text(t); }
    }
    sy("(the answers: to 3 significant figures)");
    part_head("How reliable?");
    char const *cl = r2 >= .8 ? "close to 1" : r2 >= .5 ? "not very close to 1" : "low";
    for(int i = 0; i < n; i++) {
        bool out = (hl && P.x[i] < lo) || (hh && P.x[i] > hi);
        if(!hl && !hh) sy("%s = %J: reliable only if it is inside the data (interpolation).", Xv, P.x[i]);
        else if(out) sy("%s = %J: %s reliable, it is outside the data (%J to %J): extrapolation. The line may not go on there.", Xv, P.x[i], any && r2 < .8 ? "even less" : "not", lo, hi);
        else {
            sy("%s = %J: inside the data (interpolation)%s", Xv, P.x[i], any ? r2 >= .8 ? "." : ", but the points do not lie close to the line," : ". If the points lie close to the line, it is reliable.");
            if(any) sy("and r" SQ " = %D is %s, so the estimate is %s.", r2, cl, r2 >= .8 ? "reliable" : r2 >= .5 ? "only moderately reliable" : "not reliable");
        }
        char t[96];
        snprintf(t, sizeof t, "%s=%s: %s", Xv, gg(P.x[i]), out ? "not reliable" : !hl && !hh ? "if inside data" : !any ? "inside the data" : r2 >= .8 ? "reliable" : r2 >= .5 ? "moderately" : "not reliable");
        if(!i) an("%s", t); else { char u[104]; snprintf(u, sizeof u, "     %s", t); answer_text(u); }
    }
    part_head("Which line?");
    sy("%s is the independent (control) variable, on the horizontal axis; %s is a random variable.", Xv, Yv);
    sy("A line of %s on %s estimates %s. Do not use it backwards to estimate %s.", Yv, Xv, Yv, Xv);
    if(any) sy("r" SQ " = %D: %C%% of the variation in %s is explained by the line.", r2, r2 * 100, Yv);
    return true;
}
/* 0 x, 1 y, 2 rs, 3 n, 4 H1, 5 Level */
static bool t_fspear(A, uint8_t const *ch)
{
    double rs, n, lv = 0, *rk = ML(M_C), *ry = ML(M_D);
    bool hr;
    char t[420];
    if(a[5][0] && !level_of(a[5], &lv, 5)) return false;
    if(!fs_num(a, 2, &rs, &hr)) return false;
    if(!hr) {
        fl_t X, Y;
        if(!fs_list(a[0], 0, &X, ML(M_A)) || !fs_list(a[1], 1, &Y, ML(M_B))) return false;
        if(X.n != Y.n) return fail("Dimension ERROR", "As many x values as y values", 1);
        if(X.n < 3) return fail("Range ERROR", "3 values or more", 0);
        n = X.n;
        bool tied = false;
        for(int w = 0; w < 2; w++) {
            double *v = w ? Y.x : X.x, *o = w ? ry : rk;
            for(int i = 0; i < X.n; i++) { int less = 0, same = 0; for(int j = 0; j < X.n; j++) if(v[j] < v[i] - 1e-12) less++; else if(v[j] <= v[i] + 1e-12) same++; o[i] = less + (same + 1) / 2.0; if(same > 1) tied = true; }
        }
        head("Ranks");
        sy("1 for the smallest value:");
        double d2 = 0;
        for(int w = 0; w < 4; w++) {
            int k = snprintf(t, sizeof t, w == 0 ? "x ranks:" : w == 1 ? "y ranks:" : w == 2 ? "d:" : "d" SQ ":");
            for(int i = 0; i < X.n; i++) { double d = rk[i] - ry[i], q = w == 0 ? rk[i] : w == 1 ? ry[i] : w == 2 ? d : d * d; if(w == 3) d2 += q; if(k < 390) k += snprintf(t + k, sizeof t - k, " %s%s", gg(q), i < X.n - 1 ? "," : ""); }
            sy_put(t);
        }
        sy(SGMA "d" SQ " = %J", d2);
        part_head("Spearman's coefficient");
        rs = 1 - 6 * d2 / (n * (n * n - 1));
        sy("rs = 1-6" SGMA "d" SQ DIV "(n(n" SQ "-1)) = 1-6" TM "%J" DIV "(%J" TM "%J) = %D", d2, n, n * n - 1, rs);
        if(tied) {                          /* V200FMOPTS: the formula is only exact without ties; Edexcel asks for r of the ranks then */
            double sx = 0, sy2 = 0, sxy = 0, m = (n + 1) / 2;
            for(int i = 0; i < X.n; i++) { sx += (rk[i] - m) * (rk[i] - m); sy2 += (ry[i] - m) * (ry[i] - m); sxy += (rk[i] - m) * (ry[i] - m); }
            if(!(sx > 0 && sy2 > 0)) return fail("Math ERROR", "All the values are equal", sx > 0 ? 1 : 0);
            double r = sxy / sqrt(sx * sy2);
            sy("(Equal values share the mean of their ranks. The formula is then only approximate.)");
            sy("Exactly: r (pmcc) of the ranks = Sxy" DIV ROOT "(Sxx" TM "Syy) = %s" DIV ROOT "(%s" TM "%s) = %s", gg(sxy), gg(sx), gg(sy2), gn(r, 4));
            if(board()->edx) { rs = r; an("rs=%s", gn(r, 4)); }
            else { an("rs=%s", gn(rs, 4)); an("r of ranks=%s", gn(r, 4)); }
        }
        else an("rs=%D", rs);
        next_part();
    }
    else if(!fs_n(a, 3, &n)) return false;
    if(!(fabs(rs) <= 1 + 1e-9)) return fail("Range ERROR", "rs: -1 to 1", 2);
    if(!(lv > 0)) return true;
    int h = ch[4] < 3 ? ch[4] : 0;
    snprintf(t, sizeof t, "%s association", h == 0 ? "a negative" : h == 1 ? "a positive" : "an");
    fs_hyp("no association", t, "in the population, between ___ and ___");
    double tail = h == 2 ? lv / 2 : lv, cv;
    int c = fabs(tail - .05) < 1e-9 ? 0 : fabs(tail - .025) < 1e-9 ? 1 : fabs(tail - .01) < 1e-9 ? 2 : fabs(tail - .005) < 1e-9 ? 3 : -1;
    if(c < 0 || n < 4 || n > 60) return fail("Range ERROR", c < 0 ? "Level: not in Spearman's tables" : "Spearman's tables: n from 4 to 60", c < 0 ? 5 : hr ? 3 : 0);
    cv = spear_cv[(int)n - 4][c] / 10000.0;
    fs_rtest(rs, n, cv, h, lv, true, " (Spearman's table)");
    head("Why Spearman's?");
    sy("The scatter diagram is not roughly an ellipse, so the population may not be bivariate Normal, which a test on r (pmcc) needs. Spearman's uses only the ranks. The sample must be random.");
    return true;
}

//--- Discrete distributions ---------------------------------------------------------------------------

/* first or r-th success. 0 p, 1 r, 2 on, 3 more than, 4 at most, 5 at least, 6 P given, 7 p is */
/* "within one standard deviation of its mean" */
static void fs_within(double mu, double sd, dist_t const *D, double r, double p)
{
    double lo = ceil(mu - sd - 1e-9), hi = floor(mu + sd + 1e-9);
    if(D && lo < 0) lo = 0;
    if(!D && lo < r) lo = r;
    sy("SD = " ROOT "Var(X) = %E", sd);
    double v;
    if(D) v = dm_prob(D, TAIL_RANGE, lo, hi);
    else {                                  /* the try number of the rth success */
        dist_t B1 = { D_BINOMIAL, hi, p, 0 }, B0 = { D_BINOMIAL, lo - 1, p, 0 };
        double u = r == 1 ? pow(1 - p, hi) : dm_prob(&B1, TAIL_LE, r - 1, 0), w = lo - 1 < r ? 1 : r == 1 ? pow(1 - p, lo - 1) : dm_prob(&B0, TAIL_LE, r - 1, 0);
        v = w - u;
    }
    sy("Within 1 SD of the mean: %E to %E, so P(%J" LE "X" LE "%J) = %E", mu - sd, mu + sd, lo, hi, v);
}
static bool t_fgeo(A, uint8_t const *ch)
{
    double p, r = 1, k, P;
    bool hp, hon, h;
    if(!fs_num(a, 0, &p, &hp) || !fs_num(a, 6, &P, &h) || !fs_num(a, 2, &k, &hon)) return false;
    if(a[1][0] && !fs_n(a, 1, &r)) return false;
    if(hon && !(k >= r && k == floor(k))) return fail("Range ERROR", "Try number: a whole number,\nthe success number or more", 2);
    if(!hp) {                               /* p from the probability of the first success on try k */
        if(!h || !hon) return fail("Missing Value", "p; or the try number and its\nprobability, to find p", h ? 2 : 0);
        if(!(P > 0 && P < 1)) return fail("Range ERROR", "Probability: 0 to 1", 6);
        double nCr = 1;
        for(int i = 1; i < (int)r; i++) nCr = nCr * (k - r + i) / i;
        double top = r / k, best = nCr * pow(top, r) * pow(1 - top, k - r), z[2];
        head("Find p");
        if(r == 1) sy("%J failure%s, then a success:", k - 1, k == 2 ? "" : "s");
        else sy("%J successes in the first %J tries, then a success:", r - 1, k - 1);
        if(r == 1 && k == 2) {
            double D = 1 - 4 * P;
            sy("p(1-p) = %J", P);
            sy("p" SQ "-p+%J = 0", P);
            if(D < -1e-12) return fail("Math ERROR", "No p gives this probability", 6);
            if(D < 0) D = 0;
            z[0] = (1 - sqrt(D)) / 2; z[1] = (1 + sqrt(D)) / 2;
        }
        else {
            if(P > best) return fail("Math ERROR", "No p gives this probability", 6);
            if(r == 1) sy("p(1-p)^%J = %J", k - 1, P);
            else sy("%J" TM "p^%J" TM "(1-p)^%J = %J", nCr, r, k - r, P);
            for(int w = 0; w < 2; w++) {
                double lo = w ? top : 0, hi = w ? 1 : top;
                for(int i = 0; i < 60; i++) { double m = (lo + hi) / 2, f = nCr * pow(m, r) * pow(1 - m, k - r); if((f < P) == (w == 0)) lo = m; else hi = m; }
                z[w] = (lo + hi) / 2;
            }
        }
        sy("p = %F or p = %F", z[0], z[1]);
        if(!ch[7]) { sy("Choose with the question's other fact:"); for(int w = 0; w < 2; w++) sy("p = %F: P(2 successes in 2) = p" SQ " = %E", z[w], z[w] * z[w]); an("p=%F or %F", z[0], z[1]); return true; }
        p = z[ch[7] == 2];
        sy("p" SQ " = %E or %E, and it is %s: p = %F", z[0] * z[0], z[1] * z[1], ch[7] == 2 ? "the larger" : "the smaller", p);
        an("p=%F", p);
        next_part();
        hon = false;
    }
    if(!(p > 0 && p <= 1)) return fail("Range ERROR", "p: 0 to 1", 0);
    double q = 1 - p;
    if(hon) {
        head(r == 1 ? "First success on that try" : "That success on that try");
        dist_t B = { D_BINOMIAL, k - 1, p, 0 };
        if(r == 1) {
            sy("%J failures, then a success: %J^%J" TM "%J", k - 1, q, k - 1, p);
            P = pow(q, k - 1) * p;
        }
        else {
            double b = dm_pdf(&B, r - 1);
            sy("%J successes in the first %J tries, B(%J, %J), then a success:", r - 1, k - 1, k - 1, p);
            sy("%E" TM "%J", b, p);
            P = b * p;
        }
        sy("P(X=%J) = %E", k, P);
        an("P(X=%J)=%E", k, P);
        next_part();
    }
    for(int i = 3; i <= 5; i++) {
        if(!a[i][0]) continue;
        double n;
        if(!value_of(a[i], &n, i, "A whole number")) return false;
        if(!(n >= 0 && n == floor(n))) return fail("Range ERROR", "A whole number", i);
        double m = i == 5 ? n - 1 : n, up;  /* P(X>m): fewer than r successes in m */
        if(r == 1) up = pow(q, m < 0 ? 0 : m);
        else { dist_t B = { D_BINOMIAL, m, p, 0 }; up = m < r ? 1 : dm_prob(&B, TAIL_LE, r - 1, 0); }
        head(i == 3 ? "More than n tries" : i == 4 ? "At most n tries" : "At least n tries");
        char const *rl = i == 3 ? ">" : i == 4 ? LE : GE;
        if(r == 1) sy("P(X>%J) = no success in the first %J = %J^%J = %E", m, m, q, m, up);
        else sy("P(X>%J) = at most %J successes in %J tries, B(%J, %J) = %E", m, r - 1, m, m, p, up);
        double v = i == 4 ? 1 - up : up;
        if(i == 4) sy("P(X" LE "%J) = 1-%E = %E", n, up, v);
        an("P(X%s%J)=%E", rl, n, v);
        next_part();
    }
    head("Mean and variance");
    if(r == 1) {
        sy("X~Geo(%J), the try with the first success", p);
        sy("E(X) = 1" DIV "p = %E", 1 / p);
        sy("Var(X) = (1-p)" DIV "p" SQ " = %E", q / p / p);
    }
    else { sy("E(X) = r" DIV "p = %E", r / p); sy("Var(X) = r(1-p)" DIV "p" SQ " = %E", r * q / p / p); }
    fs_within(r / p, sqrt(r * q) / p, NULL, r, p);
    an("E(X)=%E", r / p);
    an("Var(X)=%E", r * q / p / p);
    part_head("What it assumes");
    sy("Each try is independent of the others, and the probability of success is the same each time.");
    sy("It may not be: a person may get tired, or get better with practice.");
    return true;
}
/* one probability of a discrete variable, with its line in P(X<=k); rel 0 =, 1 <=, 2 <, 3 >=, 4 > */
static double fs_dprob(dist_t const *D, int rel, double k, char const *nm)
{
    static char const *const rl[5] = { "=", LE, "<", GE, ">" };
    double m = rel == 1 || rel == 4 ? k : k - 1, v, c = m >= 0 ? dm_prob(D, TAIL_LE, m, 0) : 0;
    if(rel == 0) v = dm_pdf(D, k);
    else if(rel <= 2) v = c;
    else v = m < 0 ? 1 : dm_prob(D, TAIL_GE, m + 1, 0);
    if(rel == 0 || rel == 1) sy("P(%s%s%J) = %E", nm, rl[rel], k, v);
    else if(rel == 2) sy("P(%s<%J) = P(%s" LE "%J) = %E", nm, k, nm, m, v);
    else sy("P(%s%s%J) = 1-P(%s" LE "%J) = 1-%E = %E", nm, rl[rel], k, nm, m, c, v);
    return v;
}
/* 0 Mean, 1 n, 2 p, 3 times, 4 second mean, (5 head) 6..10 = <= < >= >, 11 a, 12 b */
static bool t_fpois(A)
{
    static char const *const rl[5] = { "=", LE, "<", GE, ">" };
    double lam, sd, n, p, k, m2_;
    bool h, hs, hn, hp, hk, h2;
    if(!fs_num(a, 0, &lam, &h) || !fs_num(a, 1, &sd, &hs) || !fs_num(a, 2, &n, &hn) || !fs_num(a, 3, &p, &hp) || !fs_num(a, 4, &k, &hk) || !fs_num(a, 5, &m2_, &h2)) return false;
    if(!h && hs) {
        head("The mean");
        sy("Poisson: mean = variance = SD" SQ " = %J" SQ " = %J", sd, sd * sd);
        an("Mean=%J", sd * sd);
        next_part();
        lam = sd * sd;
    }
    else if(!h) {
        if(!hn || !hp) return fail("Missing Value", "The mean, or n and p", hn ? 3 : 0);
        if(!(p >= 0 && p <= 1)) return fail("Range ERROR", "p: 0 to 1", 3);
        head("Why Poisson?");
        sy("X~B(%J, %E): a fixed number of tries, each one is a success or not, independent, with the same probability.", n, p);
        sy("n = %J is large and p = %E is small, so a Poisson distribution is also a good model.", n, p);
        lam = n * p;
        sy("Mean = np = %J" TM "%E = %E", n, p, lam);
        an("Mean=%E", lam);
        next_part();
    }
    if((h || hs) && (hk || h2)) {
        head("The mean needed");
        if(hk) { sy("%J" TM "%J = %J", lam, k, lam * k); lam *= k; }
        if(h2) { sy("Independent Poisson variables add: %J+%J = %J", lam, m2_, lam + m2_); lam += m2_; }
        an("Mean=%E", lam);
        next_part();
    }
    if(!(lam > 0)) return fail("Range ERROR", "Mean: more than 0", 0);
    dist_t D = { D_POISSON, lam, 0, 0 };
    head("The probabilities");
    sy("X~Po(%F)", lam);
    for(int i = 0; i < 5; i++) {
        double x;
        if(!a[7 + i][0]) continue;
        if(!value_of(a[7 + i], &x, 7 + i, "A whole number")) return false;
        if(x != floor(x) || x < 0) return fail("Range ERROR", "A whole number", 7 + i);
        if(i == 0) sy("= e^(-%E)" TM "%E^%J" DIV "%J!", lam, lam, x, x);
        double v = fs_dprob(&D, i, x, "X");
        an("P(X%s%J)=%E", rl[i], x, v);
        next_part();
    }
    if(a[12][0] || a[13][0]) {
        double x, y;
        if(!value_of(a[12], &x, 12, "A whole number") || !value_of(a[13], &y, 13, "A whole number")) return false;
        if(x > y || x != floor(x) || y != floor(y) || x < 0) return fail("Range ERROR", "Whole numbers, a up to b", 12);
        double v = dm_prob(&D, TAIL_RANGE, x, y);
        if(x > 0) sy("P(%J" LE "X" LE "%J) = P(X" LE "%J)-P(X" LE "%J) = %E", x, y, y, x - 1, v);
        an("%J" LE "X" LE "%J: %E", x, y, v);
        next_part();
    }
    bool none = true;
    for(int i = 7; i < 14; i++) if(a[i][0]) none = false;
    if(none && !hs) {                       /* nothing asked but the mean: its variance and SD */
        sy("Poisson: variance = mean = %s", g5(lam));
        sy("SD = " ROOT "variance = %s", g5(sqrt(lam)));
        an("Variance=%s", g5(lam)); an("SD=%s", g5(sqrt(lam)));
        next_part();
    }
    head("When is it Poisson?");
    sy("Variance = mean = %E: a sample's mean and variance should be close.", lam);
    fs_within(lam, sqrt(lam), &D, 0, 0);
    sy("___ happen randomly, independently (not in groups), one at a time, at a constant average rate.");
    return true;
}
/* 0 one is, 1 n, 2 p or mean, 3 rel, 4 x, 5 groups, 6 rel, 7 y */
static bool t_fgroup(A, uint8_t const *ch)
{
    static uint8_t const r1[5] = { 3, 0, 1, 4, 2 }, r2[5] = { 1, 0, 3, 4, 2 };
    static char const *const rl[5] = { "=", LE, "<", GE, ">" };
    double n = 0, p, x = 1, g, y, P1;
    int kind = ch[0], a1 = r1[ch[3] < 5 ? ch[3] : 0], a2 = r2[ch[6] < 5 ? ch[6] : 0];
    if(kind == 0 && !fs_n(a, 1, &n)) return false;
    if(!value_of(a[2], &p, 2, "A number")) return false;
    if(!(p >= 0) || (kind != 1 && p > 1)) return fail("Range ERROR", "p: 0 to 1", 2);
    if(a[4][0] && !value_of(a[4], &x, 4, "A whole number")) return false;
    if(!fs_n(a, 5, &g) || !value_of(a[7], &y, 7, "A whole number")) return false;
    if(x != floor(x) || y != floor(y) || x < 0 || y < 0) return fail("Range ERROR", "Whole numbers", x != floor(x) ? 4 : 7);
    head("One group");
    if(kind == 2) { P1 = p; sy("P = %J", p); }
    else {
        dist_t D = { kind ? D_POISSON : D_BINOMIAL, kind ? p : n, kind ? 0 : p, 0 };
        if(kind) sy("X~Po(%J)", p); else sy("X~B(%J, %E)", n, p);
        if(!kind && a1 == 3 && x == 1) {
            sy("P(none) = (1-%E)^%J = %F", p, n, pow(1 - p, n));
            P1 = 1 - pow(1 - p, n);
            sy("P(X" GE "1) = 1-%F = %E", pow(1 - p, n), P1);
        }
        else P1 = fs_dprob(&D, a1, x, "X");
        an("P(X%s%J)=%E", rl[a1], x, P1);
    }
    part_head("All the groups");
    dist_t D = { D_BINOMIAL, g, P1, 0 };
    sy("Y, the number of them: Y~B(%J, %E)", g, P1);
    double v = fs_dprob(&D, a2, y, "Y");
    an("P(Y%s%J)=%E", rl[a2], y, v);
    next_part();
    sy("(E(Y) = %J" TM "%E = %E)", g, P1, g * P1);
    return true;
}
/* simulation: 0 count <= t, 1 out of */
static bool t_fsim(A)
{
    double c, N;
    if(!value_of(a[0], &c, 0, "How many of the rows") || !fs_n(a, 1, &N)) return false;
    if(!(c >= 0 && c <= N)) return fail("Range ERROR", "At most the number of rows", 0);
    head("From the table");
    sy("P(T" LE "t) = number" DIV "rows = %J" DIV "%J = %E", c, N, c / N);
    an("P(T" LE "t)=%E", c / N);
    part_head("The rest");
    sy("P(T>t) = 1-%E = %J" DIV "%J = %E", c / N, N - c, N, 1 - c / N);
    an("P(T>t)=%E", 1 - c / N);
    part_head("How good is it?");
    sy("An estimate: another simulation gives a different answer. More rows give a better one.");
    return true;
}

//--- Continuous uniform, discrete uniform ----------------------------------------------------------------

/* P of the sum or the mean, Normal by the Central Limit Theorem: nm its letter */
static void fs_between(char const *nm, double mu, double var, bool hl, double lo, bool hh, double hi)
{
    double sd = sqrt(var), zl = hl ? (lo - mu) / sd : -INFINITY, zh = hh ? (hi - mu) / sd : INFINITY, v = fs_norm(zl, zh);
    char ev[60];
    if(hl && hh) snprintf(ev, sizeof ev, "P(%s<%s<%s)", gg(lo), nm, gg(hi));
    else if(hl) snprintf(ev, sizeof ev, "P(%s>%s)", nm, gg(lo));
    else snprintf(ev, sizeof ev, "P(%s<%s)", nm, gg(hi));
    if(hl) sy("z = (%B-%B)" DIV ROOT "%E = %D", lo, mu, var, zl);
    if(hh) sy("z = (%B-%B)" DIV ROOT "%E = %D", hi, mu, var, zh);
    sy("%s = %D", ev, v);
    an("%s=%D", ev, v);
    if(hl && hh) sy("Outside: 1-%D = %D", v, 1 - v);
}
/* the mean (or total) of whole numbers goes up in steps: the continuity correction, one-sided probabilities */
static void fs_cc(char const *nm, double mu, double var, double n, bool h8, double l8, bool h9, double l9)
{
    if(h8 == h9) return;
    double x = h8 ? l8 : l9, h = .5 / n, u = x - h, v = x + h, sd = sqrt(var);
    double p1 = h8 ? fs_norm((v - mu) / sd, INFINITY) : fs_norm(-INFINITY, (u - mu) / sd), p2 = h8 ? fs_norm((u - mu) / sd, INFINITY) : fs_norm(-INFINITY, (v - mu) / sd);
    char const *sg = h8 ? ">" : "<", *ge = h8 ? GE : LE;
    if(n > 1) sy("X is whole numbers, so the mean goes up in steps of 1" DIV "%J: use a continuity correction of half a step, %J", n, h);
    else sy("It is a whole number: use a continuity correction of 0.5");
    sy("P(%s%s%J): use %J: %D", nm, sg, x, h8 ? v : u, p1);
    sy("P(%s%s%J): use %J: %D", nm, ge, x, h8 ? u : v, p2);
    an("corrected %s: %D", sg, p1);
    an("corrected %s: %D", ge, p2);
}
/* 0 kind, 1 a, 2 b, 3 from, 4 to, 5 split, 6 added, 7 sample, 8 from, 9 to */
static bool t_funif(A, uint8_t const *ch)
{
    bool ok = true, disc = ch[0] == 1, hf, ht, hc, h8, h9;
    double f, t, c, l8, l9, k = 1, n = 1;
    cx ca = parse(a[1], 1, &ok), cb = parse(a[2], 2, &ok);
    if(!ok || !fs_num(a, 3, &f, &hf) || !fs_num(a, 4, &t, &ht) || !fs_num(a, 5, &c, &hc) || !fs_num(a, 8, &l8, &h8) || !fs_num(a, 9, &l9, &h9)) return false;
    if((a[6][0] && !fs_n(a, 6, &k)) || (a[7][0] && !fs_n(a, 7, &n))) return false;
    cx M = sm_div(c_add(ca, cb), c_int(2)), w0 = sm(c_sub(cb, ca)), m = disc ? sm(c_add(w0, c_int(1))) : 0, V, half = c_rat(1, 2);
    double av = fval(ca), bv = fval(cb);
    bool num = isfinite(av) && isfinite(bv);
    if(num && !(av < bv)) return fail("Range ERROR", "a below b", 2);
    head("Mean and variance");
    if(disc) {
        fw("X is " R0 " to " R1 ": " R2 " values, each " FRA("1", R2), ca, cb, m);
        V = sm_div(c_sub(c_mul(m, m), c_int(1)), c_int(12));
        fw("E(X) = (" R0 "+" R1 ")" DIV "2 = " R2, ca, cb, M);
        fw("Var(X) = " FRA("1", "12") "((" R0 ")" SQ "-1) = " R1, m, V);
    }
    else {
        fw("f(x) = " R0 ", " R1 LE "x" LE R2, sm_div(c_int(1), w0), ca, cb);
        V = sm_div(c_mul(w0, w0), c_int(12));
        fw("E(X) = " FRA("a+b", "2") " = " FRA(R0 "+" R1, "2") " = " R2, ca, cb, M);
        fw("Var(X) = " FRA("1", "12") "(b-a)" SQ " = " FRA("1", "12") "(" R1 "-(" R0 "))" SQ " = " R2, ca, cb, V);
    }
    if(!V || cas_error) return fail("Math ERROR", NULL, 1);
    val_p("E(X)=", M);
    val_p("Var(X)=", V);
    next_part();
    if(!num) {                  /* letters: "prove that the mean and variance are" */
        head("Prove them");
        if(disc && c_is(ca, 1)) {
            fw("E(X) = sum of xP(X=x) = " FRA("1", "n") "(1+2+...+n)");
            fw("= " FRA("1", "n") "\xa9" FRA("1", "2") "n(n+1) = " FRA("n+1", "2"));
            fw("E(X" SQ ") = " FRA("1", "n") "(1" SQ "+2" SQ "+...+n" SQ ") = " FRA("1", "n") "\xa9" FRA("1", "6") "n(n+1)(2n+1)");
            fw("Var(X) = E(X" SQ ")-E(X)" SQ " = " FRA("(n+1)(2n+1)", "6") "-" FRA("(n+1)" SQ, "4"));
            fw("= " FRA("n+1", "12") "(2(2n+1)-3(n+1)) = " FRA("(n+1)(n-1)", "12") " = " FRA("n" SQ "-1", "12"));
        }
        else if(!disc) {
            fw("E(X) = \xe6\xbb" FRA("x", "b-a") "dx, a to b, = [" FRA("x" SQ, "2(b-a)") "] = " FRA("b" SQ "-a" SQ, "2(b-a)"));
            fw("= " FRA("(b-a)(b+a)", "2(b-a)") " = " FRA("a+b", "2"));
            fw("E(X" SQ ") = [" FRA("x" "\xe5\xc3", "3(b-a)") "] = " FRA("b" "\xe5\xc3" "-a" "\xe5\xc3", "3(b-a)") " = " FRA("a" SQ "+ab+b" SQ, "3"));
            fw("Var(X) = " FRA("a" SQ "+ab+b" SQ, "3") "-" FRA("(a+b)" SQ, "4"));
            fw("= " FRA("4a" SQ "+4ab+4b" SQ "-3a" SQ "-6ab-3b" SQ, "12") " = " FRA("(b-a)" SQ, "12"));
            fw("SD = " FRA("b-a", RT("12")) " = " FRA("b-a", "2" RT("3")));
        }
        next_part();
    }
    for(int w = 10; w < 12; w++) {                /* X less than, X more than: letters too, n even and odd apart */
        if(!a[w][0]) continue;
        cx t = parse(a[w], w, &ok);
        if(!ok) return false;
        char const *sg = w == 10 ? "<" : ">";
        head("Probability for X");
        cx q = sm_ex(w == 10 ? c_sub(t, ca) : c_sub(cb, t));
        if(!q) return fail("Math ERROR", NULL, w);
        if(!disc) {
            fw("length" DIV "total length = " FRA(R0, R1), q, w0);
            val_p(w == 10 ? "P: X<" : "P: X>", sm_div(q, w0));
            next_part();
            continue;
        }
        int s = -1;
        for(int k = 0; k < 26; k++) if(k != 23 && (!c_free_of(t, k) || !c_free_of(m, k))) s = k;
        /* whole when the letter is even, odd? (a half: the values stop half a step before) */
        bool wh[2];
        for(int o = 0; o < 2; o++) { double v = fval(s < 0 ? sm(t) : sm(cas_subst(t, s, c_int(40 + o)))); wh[o] = fabs(v - floor(v + .5)) < 1e-9; if(!wh[o] && s >= 0 && fabs(v * 2 - floor(v * 2 + .5)) > 1e-9) return fail("Range ERROR", "Half steps only, e.g. (N+25)/2", w); }
        if(s < 0) {
            double x = fval(sm(t)), c0 = w == 10 ? ceil(x - 1e-9) - fval(ca) : fval(cb) - floor(x + 1e-9);
            sy("X%s%J: %J of the values", sg, x, c0);
            q = sm_div(c_int((int64_t)c0), m);
            char lb[40];
            snprintf(lb, sizeof lb, "P(X%s%s)=", sg, gg(x));
            fw("P = " R0, q);
            val_p(lb, q);
            next_part();
            continue;
        }
        for(int o = 0; o < (wh[0] == wh[1] ? 1 : 2); o++) {
            cx c0 = wh[o] ? q : sm_ex(c_add(q, half)), p = sm_div(c0, m), two = c_int(2);
            if(!p) return fail("Math ERROR", NULL, w);
            if(wh[0] != wh[1]) fw(o ? R0 " odd:" : R0 " even:", c_sym(s));
            if(wh[o]) fw(R0 " is a whole number: " R1 " values", t, c0); else fw(R0 " is not whole: " R1 " values", t, c0);
            char const *Lb = plab(wh[0] == wh[1] ? "P=" : o ? "Odd: P=" : "Even: P=");
            cx tp = sm_ex(c_mul(two, c0));
            if(c_free_of(p, s)) { fw("P = " FRA(R0, R1) " = " R2, c0, m, p); fa(Lb, R0, p); }
            else if(wh[o] && c_is(sm(c_sub(tp, c_mul(two, c0))), 0) && c_type(c0) != C_ADD && c_type(c0) != C_MUL) { fw("P = " FRA(R0, R1), c0, m); fa(Lb, FRA(R0, R1), c0, m); }
            else { fw("P = " FRA(R0, R1) " = " FRA(R2, "2(" R1 ")"), c0, m, tp); fa(Lb, FRA(R0, "2(" R1 ")"), tp, m); }
        }
        next_part();
    }
    if(!num) {                                   /* a letter in a or b: P(X<=10) = 10/k */
        if(a[7][0]) {
            cx VM = sm_ex(c_div(V, c_int((int64_t)n)));
            head("The mean of a sample");
            fw("Var(mean) = Var(X)" DIV R0 " = " R1, c_int((int64_t)n), VM);
            val_p("E(mean)=", M);
            val_p("Var(mean)=", VM);
            next_part();
        }
        if(!hf && !ht) return true;
        cx lo = hf ? parse_num(a[3], 3, &ok) : ca, hi = ht ? parse_num(a[4], 4, &ok) : cb, q = sm(c_sub(hi, lo));
        if(!ok || !q) return false;
        if(disc) q = sm(c_add(q, c_int(1)));
        head("Probability for X");
        fw(disc ? R0 " of the " R1 " values: " FRA(R0, R1) : "length" DIV "total length = " FRA(R0, R1), q, disc ? m : w0);
        val_p("P=", sm_div(q, disc ? m : w0));
        next_part();
        return true;
    }
    double mu = fval(M), var = fval(V), N = bv - av + 1;
    if(hf || ht) {
        double lo = hf ? f : av, hi = ht ? t : bv, v;
        if(lo < av) lo = av;
        if(hi > bv) hi = bv;
        head("Probability for X");
        if(disc) { v = floor(hi + 1e-9) - ceil(lo - 1e-9) + 1; if(v < 0) v = 0; sy("%J values out of %J", v, N); v /= N; }
        else { v = hi > lo ? (hi - lo) / (bv - av) : 0; sy("length" DIV "total length = (%J-%B)" DIV "(%J-%B) = %E", hi, lo, bv, av, v); }
        an("P=%E", v);
        next_part();
    }
    if(a[14][0]) {                               /* 2(X-mean)/SD > 1: more than half an SD away */
        double z, sd = sqrt(var), far;
        if(!value_of(a[14], &z, 14, "How many SDs")) return false;
        if(!(z > 0)) return fail("Range ERROR", "More than 0", 14);
        double lo = mu - z * sd, hi = mu + z * sd;
        head("How far from the mean");
        sy("SD = " ROOT "Var(X) = %E", sd);
        sy("mean" PM "%J" TM "SD: %E" PM "%J" TM "%E = %E and %E", z, mu, z, sd, lo, hi);
        if(disc) {
            double b = 0, t = 0;
            for(double x = av; x <= bv + 1e-9 && b < 1e5 && x < lo - 1e-9; x++) b++;
            for(double x = bv; x >= av - 1e-9 && t < 1e5 && x > hi + 1e-9; x--) t++;
            sy("X<%E: %J values; X>%E: %J values", lo, b, hi, t);
            far = (b + t) / N;
            cx q = c_rat((int64_t)(b + t), (int64_t)N);
            fw("P(far) = " R0, sm(q));
            fw("P(near) = " R0, sm(c_sub(c_int(1), q)));
        }
        else {
            far = 1 - ((hi < bv ? hi : bv) - (lo > av ? lo : av)) / (bv - av);
            sy("P(near) = length" DIV "total length = %E", 1 - far);
            sy("P(far) = %E", far);
        }
        an("P(far)=%E", far);
        an("P(near)=%E", 1 - far);
        next_part();
    }
    if(hc) {
        if(!(c > av && c < bv)) return fail("Range ERROR", "Split: between a and b", 5);
        double nv = 2, nb = 1, C = 1;
        if((a[12][0] && !fs_n(a, 12, &nv)) || (a[13][0] && !value_of(a[13], &nb, 13, "How many below it"))) return false;
        if(!(nb >= 0 && nb <= nv && nb == floor(nb) && nv <= 60)) return fail("Range ERROR", "How many below: 0 to how many\nvalues are taken", 13);
        cx cs = parse_num(a[5], 5, &ok), p, q;
        if(!ok) return false;
        if(disc) { p = c_rat((int64_t)(ceil(c - 1e-9) - av), (int64_t)N); q = c_rat((int64_t)(bv - floor(c + 1e-9)), (int64_t)N); }
        else { p = sm_div(c_sub(cs, ca), w0); q = p ? sm(c_sub(c_int(1), p)) : 0; }
        for(int i = 1; i <= (int)nb; i++) C = C * (nv - nb + i) / i;
        cx r = p && q ? sm(c_mul(c_int((int64_t)(C + .5)), c_mul(c_pow(p, c_int((int64_t)nb)), c_pow(q, c_int((int64_t)(nv - nb)))))) : 0;
        if(!r || cas_error) return fail("Math ERROR", NULL, 5);
        head(nv == 2 && nb == 1 ? "Two values, one each side" : "Several values");
        fw("P(X<" R0 ") = " R1 ", P(X>" R0 ") = " R2, cs, p, q);
        if(nv == 2 && nb == 1) fw("Either can be first: 2" TM R0 TM R1 " = " R2, p, q, r);
        else {
            sy("%J of the %J below, in any order: %J ways", nb, nv, C);
            fw(R0 TM "(" R1 ")^" R2 TM "(" R3 ")^" R4 " = " R5, c_int((int64_t)(C + .5)), p, c_int((int64_t)nb), q, c_int((int64_t)(nv - nb)), r);
        }
        sy("= %E", fval(r));
        val_p("P=", r);
        next_part();
    }
    if(k > 1) {
        cx Kc = c_int((int64_t)k), MT = sm(c_mul(Kc, M)), VT = sm(c_mul(Kc, V));
        head("T, the sum of the values");
        fw("E(T) = " R0 TM R1 " = " R2, Kc, M, MT);
        fw("Var(T) = " R0 TM R1 " = " R2, Kc, V, VT);
        fw("P(T" LE R0 ") = 0.5: T is symmetrical about its mean", MT);
        val_p("E(T)=", MT);
        val_p("Var(T)=", VT);
        an("P(T" LE "%J)=0.5", k * mu);
        next_part();
        mu *= k; var *= k;
    }
    if(n > 1 || h8 || h9) {
        char const *nm = n > 1 ? XBAR : k > 1 ? "T" : "X";
        head(n > 1 ? "The mean of a sample" : "Normal approximation");
        if(n > 1) { sy("E(mean) = %E, Var(mean) = %E" DIV "%J = %E", mu, var, n, var / n); var /= n; }
        if(n > 1 || k > 1) sy("By the Central Limit Theorem it is approximately Normal: N(%E, %E)", mu, var);
        else return fail("Missing Value", "How many added, or n", 6);
        an("N(%E, %E)", mu, var);
        if(h8 || h9) fs_between(nm, mu, var, h8, l8, h9, l9);
        if(disc && n > 1) fs_cc(nm, mu, var, n, h8, l8, h9, l9);
        next_part();
    }
    return true;
}

//--- Normal variables added --------------------------------------------------------------------------------

/* (V200FMOPTS: NB(r,p) too) */
/* A distribution typed as the question prints it, a number in front if it is multiplied: N(25,4) with its variance,
   B(20,0.3), Po(3), U(0,10), 0.65N(205,121). 0: not one of these, -1: an error */
static int fs_dist(char const *s, int f, double *mu, double *sd, bool *clt, dist_t *D)
{
    char num0[24], in[100];
    int k = 0;
    double c = 1, v;
    while(*s && !((*s | 32) >= 'a' && (*s | 32) <= 'z')) { if(*s == ',' || k > 22) return 0; num0[k++] = *s++; }
    num0[k] = 0;
    char t = *s | 32;
    if(t == 'n' && (s[1] | 32) == 'b') t = 'm';
    char const *p = strchr(s, '(');
    if(!t || !p || p - s > 3 || !strchr("nbpugm", t)) return 0;
    if(k && !value_of(num0, &c, f, "The number in front")) return -1;
    size_t L = strlen(++p);
    if(L > 98) return 0;
    memcpy(in, p, L + 1);
    if(L && in[L - 1] == ')') in[L - 1] = 0;
    fl_t q;
    if(!fs_list(in, f, &q, ML(M_A))) return -1;
    double a = q.x[0], b = q.n > 1 ? q.x[1] : 0;
    if(q.n != (t == 'p' || t == 'g' ? 1 : 2)) { fail("Syntax ERROR", "N(25,4), B(20,0.3), Po(3)\nor U(0,10)", f); return -1; }
    if(t == 'n') { *mu = a; v = b; sy("N(%J, %J): mean %J, variance %J", a, b, a, b); }
    else if(t == 'b') { *mu = a * b; v = a * b * (1 - b); sy("B(%J, %J): mean np = %J, variance np(1-p) = %J", a, b, *mu, v); }
    else if(t == 'p') { *mu = v = a; sy("Po(%J): mean %J, variance %J", a, a, a); }
    else if(t == 'm') { *mu = a / b; v = a * (1 - b) / b / b; sy("NB(%s, %s): mean r" DIV "p = %s, variance r(1-p)" DIV "p" SQ " = %s", gg(a), gg(b), g5(*mu), g5(v)); }
    else if(t == 'g') { *mu = 1 / a; v = (1 - a) / a / a; sy("Geo(%J): mean 1" DIV "p = %E, variance (1-p)" DIV "p" SQ " = %E", a, *mu, v); }
    else { *mu = (a + b) / 2; v = (b - a) * (b - a) / 12; sy("U(%J, %J): mean (a+b)" DIV "2 = %J, variance (b-a)" SQ DIV "12 = %E", a, b, *mu, v); }
    if(!(v >= 0) || !isfinite(*mu)) { fail("Range ERROR", NULL, f); return -1; }
    if(c != 1) { *mu *= c; v *= c * c; sy(TM "%J: mean" TM "%J = %J, variance" TM "%J" SQ " = %J", c, c, *mu, c, v); }
    if(t != 'n') *clt = true;
    *sd = sqrt(v);
    if(c != 1 || t == 'n' || t == 'u' || t == 'm') return 1;
    dist_t T = { t == 'b' ? D_BINOMIAL : t == 'p' ? D_POISSON : D_GEOMETRIC, a, b, 0 };
    *D = T;
    return 2;                               /* whole numbers */
}
/* the probabilities of a total of whole-number variables, -FL to FL: `copies` more values of D, each times step */
#define FL 200
static void fs_conv(double *cur, double *nx, dist_t const *D, int step, int copies)
{
    double p[FL + 1];
    int top = 0;
    for(int v = 0; v <= FL; v++) { p[v] = D->d == D_GEOMETRIC && !v ? 0 : dm_pdf(D, v); if(!(p[v] > 1e-13)) p[v] = 0; else top = v; if(v > top + 40) break; }
    while(copies-- > 0) {
        for(int i = 0; i <= 2 * FL; i++) nx[i] = 0;
        for(int i = 0; i <= 2 * FL; i++) if(cur[i] > 0) for(int v = 0; v <= top; v++) { int j = i + v * step; if(j >= 0 && j <= 2 * FL) nx[j] += cur[i] * p[v]; }
        memcpy(cur, nx, (2 * FL + 1) * sizeof *cur);
    }
}
/* 0 Each is, 1 Find, 2 A, 3 how many, 4 B, 5, 6 C, 7, 8 D, 9, 10 They are, 11 From, 12 To, 13 Probability, 14 Mean of n */
static bool t_flin(A, uint8_t const *ch)
{
    head(ch[1] == 2 ? "The sample mean" : ch[1] == 1 ? "D = A total-(the others)" : "W = the total");
    double mu[4], sd[4], k[4] = { 1, 1, 1, 1 }, lo, hi, P, M = 0, V = 0, of = 1;
    bool hl, hh, hp, diff = ch[1] == 1, mean = ch[1] == 2, one = ch[10] == 1, vr[4] = { false }, clt = ch[0] == 1;
    int n = 0;
    dist_t T[4];
    bool whole = true;                      /* only counts: B, Po, Geo */
    for(int i = 0; i < 4; i++) {
        fl_t q;
        if(!a[2 + 2 * i][0]) { if(!i) return fail("Missing Value", "Mean, SD: e.g. 3.125,0.03", 2); break; }
        int d = fs_dist(a[2 + 2 * i], 2 + 2 * i, &mu[i], &sd[i], &clt, &T[i]);
        if(d < 0) return false;
        vr[i] = d > 0;
        if(d != 2) whole = false;
        if(!d) {
            if(!fs_list(a[2 + 2 * i], 2 + 2 * i, &q, ML(M_A))) return false;
            if(q.n != 2 || !(q.x[1] >= 0)) return fail("Syntax ERROR", "Mean, SD: e.g. 3.125,0.03", 2 + 2 * i);
            mu[i] = q.x[0]; sd[i] = q.x[1];
        }
        if(a[3 + 2 * i][0] && !value_of(a[3 + 2 * i], &k[i], 3 + 2 * i, "A number")) return false;
        if(!one && k[i] < 0 && k[i] == floor(k[i])) one = true;       /* X-2Y: a number times one value */
        if(!one && !(k[i] >= 1 && k[i] == floor(k[i]))) return fail("Range ERROR", "A whole number", 3 + 2 * i);
        n++;
    }
    if(!fs_num(a, 11, &lo, &hl) || !fs_num(a, 12, &hi, &hh) || !fs_num(a, 13, &P, &hp) || (a[14][0] && !fs_n(a, 14, &of))) return false;
    if(diff && n < 2) return fail("Missing Value", "B: the other one", 4);
    if(mean && n > 1) return fail("Range ERROR", "A mean: A only", 4);
    if(mean && !(k[0] > 1)) return fail("Missing Value", "How many A: the sample size", 3);
    char const *nm = mean ? XBAR : diff ? "D" : "W";
    char t[260], u[260];
    int j = snprintf(t, sizeof t, "E(%s) = ", nm), w = snprintf(u, sizeof u, "Var(%s) = ", nm);
    for(int i = 0; i < n; i++) {
        double sg = diff && i ? -1 : 1, kk = mean ? 1 : k[i];
        char const *op = !i ? "" : sg < 0 ? "-" : "+";
        M += sg * kk * mu[i];
        V += (mean ? 1 / k[0] : one ? k[i] * k[i] : k[i]) * sd[i] * sd[i];
        if(kk == 1) j += snprintf(t + j, sizeof t - j, "%s%s", op, gb(mu[i])); else j += snprintf(t + j, sizeof t - j, "%s%s" TM "%s", op, gb(kk), gb(mu[i]));
        if(mean) w += snprintf(u + w, sizeof u - w, "%s%s" DIV "%s", gg(vr[i] ? sd[i] * sd[i] : sd[i]), vr[i] ? "" : SQ, gg(k[0]));
        else {
            char const *v = gg(vr[i] ? sd[i] * sd[i] : sd[i]), *s2 = vr[i] ? "" : SQ, *pl = i ? "+" : "";
            if(kk == 1) w += snprintf(u + w, sizeof u - w, "%s%s%s", pl, v, s2);
            else w += snprintf(u + w, sizeof u - w, "%s%s%s" TM "%s%s", pl, gb(kk), one ? SQ : "", v, s2);
        }
    }
    sy("%s = %J", t, M);
    sy("%s = %J", u, V);
    if(one) sy("(one value times a number: the number is squared)");
    else if(!mean) sy("(separate, independent items: variances are added%s)", diff ? ", for a difference too" : "");
    if(of > 1) {
        sy("Mean of %J of them: the same mean, variance" DIV "%J = %E", of, of, V / of);
        V /= of;
    }
    double all = 0;
    for(int i = 0; i < n; i++) all += (one ? 1 : k[i]) * (!whole ? 1 : T[i].d == D_BINOMIAL ? T[i].a : T[i].d == D_POISSON ? 3 * T[i].a : 1);     /* a big n or mean: nearly Normal by itself */
    bool few = clt && ch[0] != 1 && all * of < 30;       /* U(0,6)+U(0,4): not Normal, only its mean and variance */
    bool po = whole && !diff && !one && !mean && of == 1;
    for(int i = 0; i < n && po; i++) po = T[i].d == D_POISSON;
    if(po) { sy("A total of independent Poisson variables is Poisson: %s~Po(%J), and Poisson Distribution finds its probabilities.", nm, M); an("%s~Po(%G)", nm, M); }
    if(po && !hl && !hh && !hp) few = true;
    if(few) {
        if(!po) sy("Not Normal: too few of them for the Central Limit Theorem.%s", hl || hh || hp ? " The Normal values below are only rough." : "");
        an("E(%s)=%G", nm, M);
        an("Var(%s)=%E", nm, V);
    }
    else {
        if(clt) sy("n is large, so by the Central Limit Theorem it is approximately Normal.");
        sy("%s~N(%J, %E)", nm, M, V);
        an("%s~N(%G,%E)", nm, M, V);
    }
    next_part();
    if(!(V > 0)) return fail("Range ERROR", "SD: more than 0", 2);
    if(diff && !hl && !hh && !hp) {
        hh = true; hi = 0;
        head("A less than the others: D<0");
        fs_between(nm, M, V, false, 0, true, 0);
        sy("(A more than them, D>0: %D)", fs_norm(-M / sqrt(V), INFINITY));
        next_part();
    }
    else if(hl || hh) {
        head("The probability");
        fs_between(nm, M, V, hl, lo, hh, hi);
        if(whole && !mean) fs_cc(nm, M, V, of, hl, lo, hh, hi);
        next_part();
    }
    if(a[15][0]) {
        double x, pr = 0;
        if(!value_of(a[15], &x, 15, "A whole number")) return false;
        if(!whole || mean) return fail("Range ERROR", "Exactly: for counts only,\nB(6,0.4), Po(3)", 15);
        if(x != floor(x) || fabs(x) > FL) return fail("Range ERROR", "A whole number", 15);
        double *m = malloc(3 * (2 * FL + 1) * sizeof *m), *r = m + 2 * FL + 1, *nx = r + 2 * FL + 1;
        if(!m) return fail("Memory ERROR", NULL, -1);
        for(int i = 0; i <= 2 * FL; i++) m[i] = r[i] = i == FL;
        for(int i = 0; i < n; i++) {
            int sg = diff && i ? -1 : 1, kk = (int)k[i];
            fs_conv(i ? r : m, nx, &T[i], one ? sg * kk : sg, one ? 1 : kk > 30 ? 30 : kk);
        }
        head(diff ? "The exact probability of D" : "The exact probability of W");
        int shown = 0;
        for(int i = 0; i <= 2 * FL; i++) {
            int j = (int)x + FL - (i - FL);
            double q;
            if(j < 0 || j > 2 * FL || !((q = m[i] * r[j]) > 1e-12)) continue;
            pr += q;
            if(shown++ < 8 && n > 1) sy("A total %d, the others %d: %E" TM "%E = %E", i - FL, diff ? FL - j : j - FL, m[i], r[j], q);
        }
        if(shown > 8 && n > 1) sy("... and so on: %d ways", shown);
        free(m);
        sy(n > 1 ? "P(%s=%J) = their sum = %E" : "P(%s=%J) = %E", nm, x, pr);
        an("P(%s=%J)=%E", nm, x, pr);
        next_part();
    }
    if(hp) {
        if(P >= 1) P /= 100;
        if(!(P > 0 && P < 1)) return fail("Range ERROR", "Probability: 0 to 1", 13);
        double z = fs_inv(D_NORMAL, 0, P);
        head("The value with that below it");
        sy("P(%s<w) = %J: z = %E", nm, P, z);
        sy("w = %J+%B" TM ROOT "%E = %F", M, strtod(gn(z, 5), NULL), V, M + z * sqrt(V));
        sy("(with %J above it: %F)", P, M - z * sqrt(V));
        an("w=%F", M + z * sqrt(V));
        next_part();
    }
    return true;
}

//--- pdf and cdf --------------------------------------------------------------------------------------------

typedef struct { cx f, lo, hi, F; } pc_t;
static bool is_inf(cx x) { return c_type(x) == C_SYM && c_kind(x) == S_INF; }
static cx at_x(cx F, cx x)
{
    if(!is_inf(x)) return sm_ex(cas_subst(F, S_X, x));
    int st = 2;
    cx l = cas_limit_inf(F, S_X, 1, &st);
    cas_work_reset();
    return st == 0 ? sm(l) : 0;
}
static cx fs_int(cx f)
{
    cx g = cas_expand(f), F = cas_integrate(g, S_X);
    if(!F || cas_error) { cas_error = 0; F = integ(f, S_X); }
    cas_work_reset();
    if(!F || cas_error) { cas_error = 0; return 0; }
    return cas_expand(F);
}
/* the whole integral of g f over the pieces (g 0: 1), with a line for each when nm */
static cx fs_total(pc_t const *q, int n, cx g, char const *nm)
{
    cx T = c_int(0);
    for(int i = 0; i < n; i++) {
        cx f = g ? cas_expand(c_mul(g, q[i].f)) : q[i].f, G = fs_int(f), h, l;
        if(!G || !(h = at_x(G, q[i].hi)) || !(l = at_x(G, q[i].lo))) return 0;
        cx v = sm_ex(c_sub(h, l));
        if(nm) {
            char t[120];
            snprintf(t, sizeof t, "%s\xe6\xbb" "(" R0 ")dx, " R1 " to %s, = [" R2 "]", i ? "+" : nm, is_inf(q[i].hi) ? "infinity" : R3);
            fw(t, f, q[i].lo, G, q[i].hi);
        }
        T = c_add(T, v);
    }
    return sm_ex(T);
}
static double pc_F(pc_t const *q, int n, double x)
{
    for(int i = 0; i < n; i++) if(is_inf(q[i].hi) || x <= lev(q[i].hi, -1, 0) + 1e-12) return lev(q[i].F, S_X, x);
    return 1;
}
/* x with F(x) = p, -1 its piece: none */
static double pc_inv(pc_t const *q, int n, double p, int *at)
{
    for(int i = 0; i < n; i++) {
        double lo = lev(q[i].lo, -1, 0), hi = is_inf(q[i].hi) ? INFINITY : lev(q[i].hi, -1, 0);
        if(!isfinite(hi)) for(hi = lo + 1; lev(q[i].F, S_X, hi) < p && hi - lo < 1e7; ) hi = lo + (hi - lo) * 2;
        if(lev(q[i].F, S_X, hi) < p - 1e-12) continue;
        for(int k = 0; k < 80; k++) { double m = (lo + hi) / 2; if(lev(q[i].F, S_X, m) < p) lo = m; else hi = m; }
        *at = i;
        return (lo + hi) / 2;
    }
    *at = -1;
    return NAN;
}
static void F_rows(pc_t const *q, int n, bool ans)
{
    fw("F(x) = 0, x<" R0, q[0].lo);
    for(int i = 0; i < n; i++) {
        if(is_inf(q[i].hi)) fw("F(x) = " R0 ", x" GE R1, q[i].F, q[i].lo);
        else fw("F(x) = " R0 ", " R1 LE "x" LE R2, q[i].F, q[i].lo, q[i].hi);
        if(ans) fa(plab(i ? "      " : "F(x)="), R0, q[i].F);
    }
    if(!is_inf(q[n - 1].hi)) fw("F(x) = 1, x>" R0, q[n - 1].hi);
}
/* 0 Given, 1 f, 2 from, 3 to, 4 f, 5 to, 6 f, 7 to, 8 E(X), 9 median to check, 10 P from, 11 P to, 12 E of */
/* A single piece with a letter left in it: the median, E(X) and Var(X) in terms of the letter */
static bool pc_letter(pc_t const *q, int s)
{
    cx X = c_sym(S_X), F = q->F, two = c_int(2);
    head("Median m: F(m) = 0.5");
    fw(R0 " = " FRA("1", "2"), cas_subst(F, S_X, c_sym(12)));
    cx so = cas_solve(c_rel(R_EQ, F, c_rat(1, 2)), S_X), ex = 0;
    cas_work_reset();
    int ns = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
    cas_error = 0;
    double lo = fval(sm(cas_subst(q->lo, s, two))), hi = is_inf(q->hi) ? INFINITY : fval(sm(cas_subst(q->hi, s, two)));
    for(int j = 0; j < ns; j++) { cx v = c_type(so) == C_LIST ? c_arg(so, j) : so; double w = fval(sm(cas_subst(v, s, two))); if(w >= lo && w <= hi) ex = v; }
    if(ex) {
        fw("m = " R0, ex);
        if(ns > 1) fw("(the other answer is not from " R0 " to " R1 ")", q->lo, q->hi);
        val_p("Median=", ex);
    }
    else sy("It has no exact answer here: fill in the letter's value");
    part_head("E(X) and Var(X)");
    cx M = fs_total(q, 1, X, "E(X) = "), Q = M ? fs_total(q, 1, c_mul(X, X), "E(X" SQ ") = ") : 0;
    if(M) { fw("E(X) = " R0, M); val_p("E(X)=", M); }
    if(Q) {
        cx V = sm_ex(c_sub(Q, c_mul(M, M)));
        fw("E(X" SQ ") = " R0, Q);
        fw("Var(X) = E(X" SQ ")-E(X)" SQ " = " R0, V);
        val_p("Var(X)=", V);
    }
    cas_error = 0;
    return true;
}
/* Equations = 0 in up to 3 letters L (a times another too: a(x^2+bx+c)): one letter at a time from an equation it is linear in */
static bool fs_elim(cx const *eq, int ne, int const *L, int nl, cx *v)
{
    for(int pass = 0; pass < 2; pass++) for(int i = 0; i < ne; i++) for(int j = 0; j < nl; j++) {
        if(!eq[i] || c_free_of(eq[i], L[j])) continue;
        cas_error = 0;
        cx d = sm_ex(cas_diff(eq[i], L[j]));
        if(!d || cas_error || c_is(d, 0) || !c_free_of(d, L[j])) continue;
        bool pure = true;
        for(int k = 0; k < nl; k++) if(!c_free_of(d, L[k])) pure = false;
        if(!pass && !pure) continue;
        cx sub = sm_ex(c_neg(c_div(sm(cas_subst(eq[i], L[j], c_int(0))), d)));
        if(!sub || cas_error) continue;
        if(nl == 1) { v[0] = sub; return true; }
        cx e2[8], v2[3];
        int L2[3], m = 0, n2 = 0;
        for(int k = 0; k < nl; k++) if(k != j) L2[m++] = L[k];
        for(int k = 0; k < ne; k++) if(k != i && eq[k]) { cx u = sm_ex(cas_subst(eq[k], L[j], sub)); if(u && !c_is(u, 0)) e2[n2++] = u; }
        if(cas_error || !fs_elim(e2, n2, L2, m, v2)) continue;
        m = 0;
        for(int k = 0; k < nl; k++) if(k != j) { sub = cas_subst(sub, L[k], v2[m]); v[k] = v2[m++]; }
        v[j] = sm_ex(sub);
        return v[j] && !cas_error;
    }
    cas_error = 0;
    return false;
}
static bool t_mixed(A, pc_t *q, int n);
static bool t_fpdf(A, uint8_t const *ch)
{
    static uint8_t const ff[3] = { 1, 4, 6 }, fh[3] = { 3, 5, 7 };
    pc_t q[3];
    int n = 0, l1 = -1, l2 = -1, l3 = -1;
    bool ok = true, cdf = ch[0] == 1;
    cx X = c_sym(S_X), EX = 0, half = c_rat(1, 2);
    for(int i = 0; i < 3 && a[ff[i]][0]; i++) {
        q[i].f = fparse(a[ff[i]], ff[i], &ok, false);
        if(ok && c_type(q[i].f) == C_REL) q[i].f = c_arg(q[i].f, 1);
        if(ok) q[i].lo = i ? q[i - 1].hi : parse(a[2], 2, &ok);
        if(!ok) return false;
        if(a[fh[i]][0]) q[i].hi = parse(a[fh[i]], fh[i], &ok); else q[i].hi = c_sym(S_INF);
        if(!ok) return false;
        n++;
    }
    if(!n) return fail("Missing Value", NULL, 1);
    for(int i = 0; i + 1 < n; i++) if(is_inf(q[i].hi)) return fail("Missing Value", "Where this piece ends", fh[i]);
    if(a[16][0] || a[17][0]) return cdf ? fail("Math ERROR", "Exact values: fill in f(x),\nnot F(x)", 0) : t_mixed(a, q, n);
    if(a[8][0]) { EX = parse(a[8], 8, &ok); if(!ok) return false; }
    for(int i = 0; i < n; i++) for(int s = 0; s < 26; s++) {
        if(s == 23 || s == l1 || s == l2 || s == l3) continue;
        if(c_free_of(q[i].f, s) && c_free_of(q[i].lo, s) && c_free_of(q[i].hi, s)) continue;
        if(l1 < 0) l1 = s; else if(l2 < 0) l2 = s; else if(l3 < 0) l3 = s; else return fail("Range ERROR", "At most three letters", ff[i]);
    }
    int par = -1;                           /* a letter that stays: the question's "in terms of a" */
    #define IN_ENDS(s) (!c_free_of(q[0].lo, s) || !c_free_of(q[n - 1].hi, s))
    if(a[14][0] != a[15][0] && (!a[14][0] || !a[15][0])) return fail("Missing Value", "P(X<k)=p: both", a[14][0] ? 15 : 14);
    if(l1 >= 0 && l3 < 0) {
        int s = l2 >= 0 && IN_ENDS(l2) && !IN_ENDS(l1) ? l2 : l1;
        if(a[13][0]) {
            cx v = parse(a[13], 13, &ok);
            if(!ok) return false;
            for(int i = 0; i < n; i++) { q[i].f = sm(cas_subst(q[i].f, s, v)); q[i].lo = sm(cas_subst(q[i].lo, s, v)); if(!is_inf(q[i].hi)) q[i].hi = sm(cas_subst(q[i].hi, s, v)); }
            fw("With " R0 " = " R1 ":", c_sym(s), v);
            if(s == l1) l1 = l2;
            l2 = -1;
        }
        else if(!EX && n == 1 && IN_ENDS(s)) par = s;
    }
    cx eq[8]; int ne = 0;                   /* what the letters must satisfy, each = 0 */
    if(cdf) {
        for(int i = 0; i < n; i++) q[i].F = q[i].f;
        head("The letters, or a check");
        cx c0 = at_x(q[0].F, q[0].lo), c1;
        if(c0) { fw("F(" R0 ") = 0: " R1 " = 0", q[0].lo, c0); eq[ne++] = c0; }
        for(int i = 0; i + 1 < n; i++) {
            cx u = at_x(q[i].F, q[i].hi), v = at_x(q[i + 1].F, q[i].hi);
            if(!u || !v) return fail("Math ERROR", NULL, ff[i]);
            fw("At " R0 " the two parts agree: " R1 " = " R2, q[i].hi, u, v);
            eq[ne++] = sm_ex(c_sub(u, v));
        }
        c1 = at_x(q[n - 1].F, q[n - 1].hi);
        if(c1) { if(is_inf(q[n - 1].hi)) fw("F tends to 1: " R0 " = 1", c1); else fw("F(" R0 ") = 1: " R1 " = 1", q[n - 1].hi, c1); eq[ne++] = sm_ex(c_sub(c1, c_int(1))); }
        if(l1 < 0) next_part();
    }
    else {
        head(l1 >= 0 ? "Cumulative distribution function" : "Cumulative distribution F(x)");
        cx acc = c_int(0);
        for(int i = 0; i < n; i++) {
            cx G = fs_int(q[i].f), l;
            if(!G || !(l = at_x(G, q[i].lo))) return fail("Math ERROR", "No exact integral found", ff[i]);
            fw("\xe6\xbb" "(" R0 ")dx = " R1 "+c", q[i].f, G);
            cx c = sm_ex(c_sub(acc, l));
            if(!c) return fail("Math ERROR", NULL, ff[i]);
            if(i) fw("F(" R0 ") = " R1 ": c = " R2, q[i].lo, acc, c); else fw("F(" R0 ") = 0: c = " R1, q[i].lo, c);
            q[i].F = sm_ex(c_add(G, c));
            { cx s = q[i].F, x2 = cas_expand(c_add(G, c)); if(!s || c_type(s) != C_ADD) q[i].F = x2; else q[i].F = x2; }
            acc = at_x(q[i].F, q[i].hi);
            if(!acc) return fail("Math ERROR", "It has no total probability", fh[i]);
        }
        F_rows(q, n, true);
        next_part();
        eq[ne++] = sm_ex(c_sub(acc, c_int(1)));
        if(l1 < 0 && !(fabs(fval(acc) - 1) < 1e-6)) return fail("Math ERROR", "Its total probability is not 1", 1);
    }
    if(a[14][0]) {                          /* a probability given: P(X<k) = p */
        cx K[3], P[3];
        int nk = fs_cxs(a[14], 14, K, 3), np = nk ? fs_cxs(a[15], 15, P, 3) : 0;
        if(!np) return false;
        if(nk != np) return fail("Dimension ERROR", "One p for each k", 15);
        for(int j = nk - 1; j >= 0; j--) {          
            cx r = 0;
            double kv = fval(K[j]);
            for(int i = 0; i < n && !r; i++) { double h = is_inf(q[i].hi) ? INFINITY : fval(sm(q[i].hi)); if(!isfinite(h) || kv <= h + 1e-12) r = at_x(q[i].F, K[j]); }
            if(!r || ne > 7) return fail("Math ERROR", NULL, 14);
            fw("P(X<" R0 ") = F(" R0 "): " R1 " = " R2, K[j], r, P[j]);
            eq[ne++] = sm_ex(c_sub(r, P[j]));
        }
        par = -1;
    }
    if(par >= 0 && l2 < 0) {                /* one letter, in the ends: found from the total, or it stays */
        bool any = false;
        for(int i = 0; i < ne; i++) if(eq[i] && !c_free_of(eq[i], par)) any = true;
        if(any) par = -1; else l1 = -1;
    }
    if(l1 >= 0) {
        cx v1 = 0, v2 = 0, v3 = 0;
        if(!cdf) {
            head("Total probability is 1");
            if(is_inf(q[n - 1].hi)) fw("F tends to 1: " R0 " = 1", sm_ex(c_add(eq[0], c_int(1)))); else fw("F(" R0 ") = 1: " R1 " = 1", q[n - 1].hi, sm_ex(c_add(eq[0], c_int(1))));
            if(EX) {
                cx m = fs_total(q, n, X, NULL);
                if(!m) return fail("Math ERROR", "No exact integral found", 8);
                fw("E(X) = \xe6\xbb" "xf(x)dx: " R0 " = " R1, m, EX);
                eq[ne++] = sm_ex(c_sub(m, EX));
            }
        }
        if(l2 >= 0 && par < 0) {            /* two or three letters, together */
            int L[3] = { l1, l2, l3 };
            cx v[3] = { 0 };
            bool got = fs_elim(eq, ne, L, l3 >= 0 ? 3 : 2, v);
            for(int r = 1; r < ne && !got; r++) {       /* another one first: F(20) = 0 before F(25) = 11/24 */
                cx t = eq[0];
                for(int i = 0; i + 1 < ne; i++) eq[i] = eq[i + 1];
                eq[ne - 1] = t;
                got = fs_elim(eq, ne, L, l3 >= 0 ? 3 : 2, v);
            }
            if(!got) return fail("Missing Value", "More letters than facts:\nfill in E(X), or P(X<k)", 8);
            v1 = v[0]; v2 = v[1]; v3 = v[2];
            sy("Solve these together:");
        }
        else if(par >= 0) {                 /* the other letter in terms of it */
            int u = par == l1 ? l2 : l1;
            for(int i = 0; i < ne && !v1; i++) {
                if(!eq[i] || c_free_of(eq[i], u)) continue;
                cx d = sm_ex(cas_diff(eq[i], u));
                if(d && !cas_error && !c_is(d, 0) && c_free_of(d, u)) { v1 = sm(c_neg(c_div(sm(cas_subst(eq[i], u, c_int(0))), d))); if(v1) continue; }
                cas_error = 0;
                cx so = cas_solve(c_rel(R_EQ, eq[i], c_int(0)), u);
                cas_work_reset();
                if(so && !cas_error && c_type(so) != C_LIST) v1 = so;
                cas_error = 0;
            }
            l1 = u; l2 = -1;
        }
        else for(int i = 0; i < ne && !v1; i++) {
            if(!eq[i] || c_free_of(eq[i], l1)) continue;
            cx so = cas_solve(c_rel(R_EQ, eq[i], c_int(0)), l1);
            cas_work_reset();
            if(!so || cas_error) { cas_error = 0; continue; }
            int m = c_type(so) == C_LIST ? c_n(so) : 1;
            for(int j = 0; j < m && !v1; j++) {     /* the one that makes f(x) 0 or more */
                cx v = c_type(so) == C_LIST ? c_arg(so, j) : so;
                bool good = isfinite(fval(v));
                for(int k = 0; good && k < n; k++) {
                    cx f = cas_subst(cdf ? cas_diff(q[k].F, S_X) : q[k].f, l1, v);
                    double lo = fval(sm(cas_subst(q[k].lo, l1, v))), hi = is_inf(q[k].hi) ? lo + 3 : fval(sm(cas_subst(q[k].hi, l1, v)));
                    if(!(lo < hi)) good = false;
                    for(int s = 1; good && s < 12; s++) if(ev_at(f, S_X, lo + (hi - lo) * s / 12, -1, 0) < -1e-9) good = false;
                }
                if(good) v1 = v;
            }
            if(m > 1 && v1) sy("(the other answer makes f(x) negative, or the ends the wrong way round)");
        }
        if(!v1) return fail("Math ERROR", "The letter can't be found", 1);
        fw(R0 " = " R1, c_sym(l1), v1);
        fa(plab(""), R0 "=" R1, c_sym(l1), v1);
        if(v2) { fw(R0 " = " R1, c_sym(l2), v2); fa(plab(""), R0 "=" R1, c_sym(l2), v2); }
        if(v3) { fw(R0 " = " R1, c_sym(l3), v3); fa(plab(""), R0 "=" R1, c_sym(l3), v3); }
        for(int i = 0; i < n; i++) {
            cx *e[4] = { &q[i].f, &q[i].lo, &q[i].hi, &q[i].F };
            for(int k = 0; k < 4; k++) if(!is_inf(*e[k])) { *e[k] = cas_subst(*e[k], l1, v1); if(v2) *e[k] = cas_subst(*e[k], l2, v2); if(v3) *e[k] = cas_subst(*e[k], l3, v3); *e[k] = cas_expand(k == 0 || k == 3 ? *e[k] : sm(*e[k])); }
        }
        if(!cdf) F_rows(q, n, false);
        next_part();
    }
    if(cdf) {
        head("f(x) = dF/dx");
        for(int i = 0; i < n; i++) {
            q[i].f = sm(cas_diff(q[i].F, S_X));
            if(!q[i].f) return fail("Math ERROR", NULL, ff[i]);
            if(is_inf(q[i].hi)) fw("f(x) = " R0 ", x" GE R1, q[i].f, q[i].lo); else fw("f(x) = " R0 ", " R1 LE "x" LE R2, q[i].f, q[i].lo, q[i].hi);
            fa(plab(i ? "      " : "f(x)="), R0, q[i].f);
        }
        fl("f(x) = 0 otherwise");
        bool pos = true;
        for(int i = 0; i < n; i++) { double lo = lev(q[i].lo, -1, 0), hi = is_inf(q[i].hi) ? lo + 20 : lev(q[i].hi, -1, 0); for(int k = 1; k < 60; k++) if(lev(q[i].f, S_X, lo + (hi - lo) * k / 60) < -1e-12) pos = false; }
        if(par < 0 && isfinite(lev(q[0].lo, -1, 0))) sy(pos ? "f(x)" GE "0 all the way, so F(x) is non-decreasing." : "f(x) is below 0 somewhere: this F(x) is not a cumulative distribution function.");
        next_part();
    }
    if(cas_error) return fail("Math ERROR", NULL, 1);
    if(par >= 0) return pc_letter(q, par);
    /* the median */
    int at;
    double m = pc_inv(q, n, .5, &at);
    if(at >= 0) {
        head("Median m: F(m) = 0.5");
        cx F = q[at].F, w = 0, ex = 0;
        fw(R0 " = " FRA("1", "2"), cas_subst(F, S_X, c_sym(12)));
        for(int k = 0; k <= 4 && !w; k++) {
            cx e = cas_expand(c_mul(c_sub(F, half), c_pow(X, c_int(k)))), c[9];
            int d = cas_poly(e, S_X, c, 8);
            if(d >= 1 && !cas_error) {
                w = whole_poly(e, S_X);
                if(k) fw("Multiply by " R0 " and the bottoms: " R1 " = 0", c_pow(c_sym(12), c_int(k)), cas_subst(w, S_X, c_sym(12)));
                else fw(R0 " = 0", cas_subst(w, S_X, c_sym(12)));
                bool pure = true;
                for(int j = 1; j < d; j++) if(!c_is(c[j], 0)) pure = false;
                if(d <= 2 || pure) {
                    cx so = cas_solve(c_rel(R_EQ, w, c_int(0)), S_X);
                    cas_work_reset();
                    int ns = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
                    cas_error = 0;
                    for(int j = 0; j < ns; j++) { cx v = c_type(so) == C_LIST ? c_arg(so, j) : so; if(c_free_of(v, S_I) && fabs(fval(v) - m) < 1e-7) ex = v; }
                }
            }
            cas_error = 0;
        }
        if(!w && !ex) {                     /* e^(-kx) */
            cx so = cas_solve(c_rel(R_EQ, F, half), S_X);
            cas_work_reset();
            int ns = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
            cas_error = 0;
            for(int j = 0; j < ns; j++) { cx v = c_type(so) == C_LIST ? c_arg(so, j) : so; if(c_free_of(v, S_I) && fabs(fval(v) - m) < 1e-7) ex = v; }
        }
        if(ex) { fw("m = " R0, ex); if(c_type(ex) != C_NUM) sy("(= %E)", m); val_p("Median=", ex); }
        else { sy("m = %E", m); an("Median=%E", m); }
        if(a[9][0]) {
            double g, h = .5;
            if(!value_of(a[9], &g, 9, "The median to check")) return false;
            char const *dot = strchr(ev_letters(a[9]) ? gg(g) : a[9], '.');       /* (a stored letter: its value's places) */
            int dp = dot ? (int)strlen(dot + 1) : 0;
            for(int i = 0; i < dp; i++) h /= 10;
            double f1 = pc_F(q, n, g - h), f2 = pc_F(q, n, g + h);
            sy("Check %J to %d d.p.: F(%J) = %D, F(%J) = %D", g, dp, g - h, f1, g + h, f2);
            if((f1 < .5) == (f2 > .5)) sy("0.5 is between them, so the median is %J to %d decimal places.", g, dp);
            else sy("0.5 is not between them: the median is not %J.", g);
            if(w) sy("(the equation's left side: %D at %J, %D at %J: a change of sign)", lev(w, S_X, g - h), g - h, lev(w, S_X, g + h), g + h);
            an("F(%J)=%D", g - h, f1); an("     F(%J)=%D", g + h, f2);
        }
        int a1, a3;
        double q1 = pc_inv(q, n, .25, &a1), q3 = pc_inv(q, n, .75, &a3);
        sy("Quartiles: F = 0.25 at %E, F = 0.75 at %E; interquartile range %E", q1, q3, q3 - q1);
        sy("Percentiles: F = 0.1 at %E, F = 0.9 at %E, F = 0.95 at %E", pc_inv(q, n, .1, &a1), pc_inv(q, n, .9, &a1), pc_inv(q, n, .95, &a1));
        for(int w = 0; w < 2 && ex; w++) {  /* exact, when the median was */
            int b = w ? a3 : a1;
            cx pq = c_rat(w ? 3 : 1, 4), so = cas_solve(c_rel(R_EQ, q[b].F, pq), S_X);
            double num0 = w ? q3 : q1;
            cas_work_reset();
            int ns = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
            cas_error = 0;
            for(int j = 0; j < ns; j++) { cx v = c_type(so) == C_LIST ? c_arg(so, j) : so; if(c_free_of(v, S_I) && fabs(fval(v) - num0) < 1e-7) { fw(w ? "Upper quartile: " R0 " = " R1 ", x = " R2 : "Lower quartile: " R0 " = " R1 ", x = " R2, q[b].F, pq, v); break; } }
        }
        next_part();
    }
    /* mean and variance */
    head("E(X) and Var(X)");
    cx M = fs_total(q, n, X, "E(X) = ");
    if(!M) sy("E(X): the integral has no exact value here");
    else {
        fw("E(X) = " R0, M);
        val_p("E(X)=", M);
        cx Q = fs_total(q, n, c_mul(X, X), "E(X" SQ ") = ");
        if(Q) {
            cx V = sm_ex(c_sub(Q, c_mul(M, M)));
            fw("E(X" SQ ") = " R0, Q);
            fw("Var(X) = E(X" SQ ")-E(X)" SQ " = " R0, V);
            val_p("Var(X)=", V);
            double mu = fval(M), sd = sqrt(fval(V)), f2 = pc_F(q, n, mu + sd), f1 = pc_F(q, n, mu - sd);
            sy("Standard deviation = " ROOT "Var(X) = %E", sd);
            sy("Within 1 SD of the mean: F(%E)-F(%E) = %D-%D = %D", mu + sd, mu - sd, f2, f1, f2 - f1);
        }
        else sy("Var(X): E(X" SQ ") is not finite, or has no exact value");
    }
    cas_error = 0;
    next_part();
    if(a[12][0]) {
        cx g = parse(a[12], 12, &ok);
        if(!ok) return false;
        g = cas_subst(g, 23, X);
        head("E of the new variable");
        cx v = fs_total(q, n, g, "E = ");
        if(!v) return fail("Math ERROR", "No exact integral found", 12);
        fw("E(" R0 ") = " R1, g, v);
        val_p("E=", v);
        next_part();
    }
    /* the mode */
    {
        double best = -1, bx = 0, dv;
        int bi = 0, bk = 0;
        for(int i = 0; i < n; i++) {
            double lo = lev(q[i].lo, -1, 0), hi = is_inf(q[i].hi) ? lo + 20 : lev(q[i].hi, -1, 0);
            for(int k = 0; k <= 200; k++) { double x = lo + (hi - lo) * k / 200, v = lev(q[i].f, S_X, x); if(isfinite(v) && v > best * (1 + 1e-9) + 1e-12) { best = v; bx = x; bi = i; bk = k; } }
        }
        cx d1 = sm_ex(cas_diff(q[bi].f, S_X)), d2 = d1 ? sm_ex(cas_diff(d1, S_X)) : 0;
        cas_error = 0;
        head("Mode: where f(x) is greatest");
        if(d1 && c_is(d1, 0)) sy("f(x) is constant here: there is no single mode.");
        else if(d1 && d2) {
            fw("f'(x) = " R0, d1);
            if(bk > 0 && bk < 200) {
                cx so = cas_solve(c_rel(R_EQ, d1, c_int(0)), S_X), ex = 0;
                cas_work_reset();
                int ns = !so || cas_error ? 0 : c_type(so) == C_LIST ? c_n(so) : 1;
                double hw = (is_inf(q[bi].hi) ? 20 : lev(q[bi].hi, -1, 0) - lev(q[bi].lo, -1, 0)) / 200;
                cas_error = 0;
                for(int j = 0; j < ns; j++) { cx v = c_type(so) == C_LIST ? c_arg(so, j) : so; if(c_free_of(v, S_I) && fabs(fval(v) - bx) < 2 * hw) ex = v; }
                fw("f''(x) = " R0, d2);
                if(ex) { fw("f'(x) = 0: x = " R0, ex); dv = lev(d2, S_X, fval(ex)); sy("There f''(x) = %D < 0, so f has its maximum: the mode", dv); val_p("Mode=", ex); }
                else { sy("f'(x) = 0: x = %D, the maximum: the mode", bx); an("Mode=%D", bx); }
            }
            else {
                /* at an end of its piece: does f rise (or fall) all the way? */
                double lo = lev(q[bi].lo, -1, 0), hi = is_inf(q[bi].hi) ? lo + 20 : lev(q[bi].hi, -1, 0);
                bool rise = true, fall = true, up2 = true;
                for(int k = 1; k < 100; k++) { double x = lo + (hi - lo) * k / 100, v = lev(d1, S_X, x), z = lev(d2, S_X, x); if(v < -1e-12) rise = false; if(v > 1e-12) fall = false; if(z < 0) up2 = false; }
                char const *Ls = gg(lo), *Hs = is_inf(q[bi].hi) ? "infinity" : gg(hi);
                fw("f''(x) = " R0, d2);
                if(rise && up2 && !is_inf(q[bi].hi)) sy("f'(%s) = %D and f''(x)>0, so f'(x)>0 for %s<x<%s", Ls, lev(d1, S_X, lo), Ls, Hs);
                if(rise) sy("f'(x)>0 for %s<x<%s: f is increasing, so it is greatest where x is largest.", Ls, Hs);
                else if(fall) sy("f'(x)<0 for %s<x<%s: f is decreasing, so it is greatest where x is smallest.", Ls, Hs);
                else sy("Compare the ends and where f'(x) = 0: f is greatest at an end, f(%s) = %D and f(%s) = %s", Ls, lev(q[bi].f, S_X, lo), Hs, is_inf(q[bi].hi) ? "0" : gn(lev(q[bi].f, S_X, hi), 4));
                cx end = bk ? q[bi].hi : q[bi].lo;
                fw("Mode = " R0, end);
                val_p("Mode=", end);
            }
        }
        cas_error = 0;
        next_part();
    }
    if(a[10][0] || a[11][0]) {
        cx lo = a[10][0] ? parse(a[10], 10, &ok) : 0, hi = a[11][0] && ok ? parse(a[11], 11, &ok) : 0, u = c_int(1), v = c_int(0);
        if(!ok) return false;
        for(int w = 0; w < 2; w++) {
            cx x = w ? lo : hi, r = 0;
            if(!x) continue;
            double xv = fval(x);
            if(xv <= lev(q[0].lo, -1, 0)) r = c_int(0);
            for(int i = 0; i < n && !r; i++) if(is_inf(q[i].hi) || xv <= lev(q[i].hi, -1, 0) + 1e-12) r = at_x(q[i].F, x);
            if(!r) r = c_int(1);
            if(w) v = r; else u = r;
        }
        head("The probability");
        cx p = sm_ex(c_sub(u, v));
        if(lo && hi) fw("F(" R0 ")-F(" R1 ") = " R2 "-" R3 " = " R4, hi, lo, u, v, p);
        else if(lo) fw("P(X>" R0 ") = 1-F(" R0 ") = 1-" R1 " = " R2, lo, v, p);
        else fw("P(X<" R0 ") = F(" R0 ") = " R1, hi, u);
        if(!p) return fail("Math ERROR", NULL, 10);
        val_p("P=", p);
    }
    cas_error = 0;
    return true;
}

//--- Sentences ------------------------------------------------------------------------------------------------

static bool t_fsay(uint8_t const *ch)
{
    static char const *const T[][7] = {
        { "Why binomial or Poisson?", "A fixed number of trials (n).", "Each trial has two outcomes: ___ or not.", "The trials are independent.", "The probability of ___ is the same each time.", "X is the number of successes: binomial.", "n is large and p is small, so Poisson is a good model too." },
        { "When is it Poisson?", "___ happen at random.", "They are independent: one does not affect the next.", "They happen one at a time (singly).", "The average rate is constant (uniform).", "A sign: the sample's mean and variance are close.", NULL },
        { "Why take a sample?", "Testing the whole population takes too long or costs too much.", "Testing may destroy ___.", "The whole population may not be available, or not be known.", NULL },
        { "A random sample", "Every member of the population has an equal chance of being chosen, each independently of the others.", "Give each ___ a number, get random numbers, ignore repeats, take those ___.", "It avoids bias, and the theory (tests, intervals) needs it.", NULL },
        { "How bias can arise", "The person measuring knows which group ___ is in, so what they expect may affect what they write down.", "The sample may not represent the population: ___ are left out or chosen too often.", "Estimates by eye are not accurate, and may all be out in the same direction.", "People may not answer truthfully, or not answer.", NULL },
        { "Why a test on r (pmcc)?", "The points on the scatter diagram are roughly in an ellipse,", "so the population may have a bivariate Normal distribution, which the test needs.", "Both variables are random.", NULL },
        { "Why not a test on r (pmcc)?", "The points are not roughly in an ellipse (curved, in groups or with an outlier), so the population may not be bivariate Normal.", "Use Spearman's rank test: it needs only the ranks.", "Or: one variable is not random (its values were chosen), so it has no probability distribution.", NULL },
        { "Not a random variable", "Its values were chosen by the experimenter, so it has no probability distribution.", "So the data are not a sample from a bivariate Normal population: no test on r.", "It is the independent (control) variable: put it on the horizontal axis. The one measured is a random variable, the dependent one.", "Regression can still be used: only the line of y on x, where x is the one chosen.", NULL },
        { "Correlation, not cause", "Correlation does not mean that one causes the other.", "Both may depend on something else, such as ___, or it may be chance.", NULL },
        { "Effect size", "With a large sample even a small r is significant.", "Significant means: not likely to be by chance. It does not mean strong.", "Size of r: about 0.1 small, 0.3 medium, 0.5 large. So here the effect is ___.", "Say which way: r>0, more ___ goes with more ___; r<0, more ___ goes with less ___.", NULL },
        { "Why this test of a mean?", "Normal population, " SIG " not known: t test. A straight Normal probability plot and a p-value that is not low fit a Normal distribution.", "Not Normal (curved plot, low p-value): Wilcoxon test, on the median. The population should be symmetrical.", SIG " known, or a large sample: Normal test.", NULL },
        { "Why pairs?", "The two values come from the same ___, so the differences take away what changes from one ___ to another.", "The test is on the differences: they are assumed to be Normal (t test).", "The original values need not be Normal.", "One person, two goes: they may be tired the second time, or better with practice. So leave a gap, or let half do each one first.", "Two different days: conditions, such as the weather, may differ.", NULL },
        { "Why is the interval valid?", "The sample is large, so by the Central Limit Theorem the sample mean is nearly Normal, whatever the population is.", "The sample is random.", "With a small sample the population must be Normal; then use the t distribution. If it is not Normal it could not be found.", NULL },
        { "What the interval says", "The value ___ is inside it: this supports ___, but does not prove it.", "The value ___ is outside it: this suggests ___ is not right.", "95% of the intervals found this way contain the population mean.", "Narrower: a larger sample, a lower level or a smaller SD.", NULL },
        { "What the level means", "5% level: a 5% chance of rejecting H0 when it is true.", "A lower level (1%) makes this mistake less likely, but it is harder to find a real effect.", "Significant at a lower level (1%, not 10%) is the stronger evidence: such a result is less likely to happen by chance when H0 is true.", "Not significant does not prove H0: there is just not enough evidence.", NULL },
        { "Simulation", "It gives an estimate: another run gives other values.", "More rows (repeats) make the estimate more reliable.", "The mean of many values is nearly Normal, by the Central Limit Theorem.", NULL },
        { "Is the model suitable?", "Compare: the sample's mean and variance (from n, " SGMA "x, " SGMA "x" SQ ": Confidence Interval) against the model's; the bar chart's shape against the model's.", "The probability may not stay the same, e.g. ___.", "___ may not be independent, e.g. ___.", NULL },
        { "A point on its own (outlier)", "Compared with the other points, its ___ is lower (higher) than expected for its ___.", "It is far from the pattern (the ellipse or the line) of the rest.", "It changes r and the line a lot. Leave it out only for a reason, e.g. a mistake in recording it.", NULL },
    };
    int k = ch[0] < (int)(sizeof T / sizeof *T) ? ch[0] : 0;
    head(T[k][0]);
    an("Sentences below");
    for(int i = 1; i < 7 && T[k][i]; i++) sy("%s", T[k][i]);
    sy("Write what ___ is, in the question's words.");
    return true;
}

#include "x_aqafm3.h"                /* V200AQAFM */
#include "x_fmstat.h"                /* V200FMOPTS */

static bool t_fstats(int t, A, uint8_t const *ch)
{
    fs_mem = malloc((size_t)M_COUNT * FSN * sizeof *fs_mem);
    if(!fs_mem) return fail("Memory ERROR", NULL, -1);
    bool ok = false;
    switch(t) {
    case XS_FCI: ok = t_fci(a, ch); break;
    case XS_FMEAN: ok = t_fmean(a, ch); break;
    case XS_FCHI: ok = t_fchi(a); break;
    case XS_FGOF: ok = t_fgof(a, ch); break;
    case XS_FREG: ok = t_freg(a, ch); break;
    case XS_FRSS: ok = t_frss(a); break;
    case XS_FEST: ok = t_fest(a); break;
    case XS_FSPEAR: ok = t_fspear(a, ch); break;
    case XS_FLIN: ok = t_flin(a, ch); break;
    case XS_FUNIF: ok = t_funif(a, ch); break;
    case XS_FPDF: ok = t_fpdf(a, ch); break;
    case XS_FPOIS: ok = t_fpois(a); break;
    case XS_FGEO: ok = t_fgeo(a, ch); break;
    case XS_FGROUP: ok = t_fgroup(a, ch); break;
    case XS_FSIM: ok = t_fsim(a); break;
    case XS_FPTEST: ok = t_fptest(a, ch); break;
    case XS_FEXPO: ok = t_fexpo(a); break;
    case XS_SPGF: ok = t_spgf(a, ch); break;
    case XS_SVAR: ok = t_svar(a, ch); break;
    case XS_STWO: ok = t_stwo(a, ch); break;
    case XS_SRANK: ok = t_srank(a, ch); break;
    case XS_SESTM: ok = t_sestm(a, ch); break;
    case XS_FSAY: ok = t_fsay(ch); break;
    }
    free(fs_mem);
    fs_mem = NULL;
    return ok;
}
/* the CAS made ready, in radians (a pdf with sin x) */
static bool t_fstats_ready(int t, A, uint8_t const *ch)
{
    int ang = ev_angle;
    ev_angle = ANGLE_RAD;
    bool ok = cas_ready() && t_fstats(t, a, ch);
    ev_angle = ang;
    if(ok) cas_error = 0;
    return ok;
}
