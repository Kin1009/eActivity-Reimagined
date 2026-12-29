/* CG100+ (STW1): statistics sentences (see x_statnotes.h). One table of
   sentence templates (%1 ... %6 are slots, %% a percent sign; a leading # is a
   heading, + a row without a number, set in, ~ one that is not set in); each
   screen's function fills the slots with its own numbers and shows the list in
   the Working viewer. Wording
   follows the AQA 7357 and OCR H645 mark schemes, including what they refuse:
   never "the data are Normal" (always the population), never "reduces bias" alone. */
#include "lang.h"
#include "os.h"
#include "coldstr.h"
#include "letters.h"
#include "math2d.h"
#include "eval.h"
#include "statmath.h"
#include "statdist.h"
#include "stattests.h"
#include "distmath.h"
#include "fn_stat.h"
#include "vars.h"
#include "x_statnotes.h"
#include "working.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "txtadd.h"

void working_view(expr_t const *q, expr_t *const *work, int nwork);     /* calc.c */
extern char working_title[48];                                          /* calc.c */
bool gt_ask_number(char const *label, double *v, int first, void (*under)(void));   /* gt_graph.c */

#define MU "\xe6\x4b"
#define SG "\xe6\x51"
#define XB "\xc2"
#define SQ "\xe5\xc2"
#define LE "\x10"
#define GE "\x12"
#define NE "\x11"
#define H0 "H\xe5\xd0"
#define H1 "H\xe5\xd1"
#define RHO "\xe6\x50"
#define TM "\xa9"
#define DV "\xb9"
#define RT "\x86"

//--- The sentences ------------------------------------------------------------------

#define NOTES(X) \
    X(HD_ASSUME, "#Assume (say it in context):") \
    X(HD_DATA,   "#Statistics' last data:") \
    X(HD_LEVEL,  "#Significance level:") \
    X(HD_CLEVEL, "#Confidence level:") \
    /* V200BINOM: Distribution > TOOLS > Mean and Variance (~ a plain row), When to Use It, Approximations */ \
    X(B_MEAN,    "~Mean = np = %1" TM "%2 = %3") \
    X(B_VAR,     "~Variance = np(1-p) = %1" TM "%2" TM "%3 = %4") \
    X(M_SD,      "~Standard deviation = " RT "variance = " RT "%1 = %2") \
    X(HD_BACK,   "#Mean and variance given, find n and p:") \
    X(B_BACK,    "~1-p = variance" DV "mean, so p = 1-variance" DV "mean") \
    X(B_BACKN,   "~n = mean" DV "p") \
    X(P_MEAN,    "~Mean = \xe6\x4a = %1") \
    X(P_VAR,     "~Variance = \xe6\x4a = %1, the same as the mean") \
    X(N_MEAN,    "~Mean = " MU " = %1") \
    X(N_VAR,     "~Variance = " SG SQ " = %1" SQ " = %2") \
    X(N_SD,      "~Standard deviation = " SG " = %1") \
    X(HD_CURVE,  "#On the curve:") \
    X(N_SYM,     "~Symmetrical about " MU " = %1: mean = median") \
    X(N_INFL,    "~Points of inflection: %1 and %2, at " MU "-" SG " and " MU "+" SG " (the steepest points)") \
    X(N_2S,      "~About 95% within 2" SG " of " MU ": %1 to %2") \
    X(N_3S,      "~Nearly all within 3" SG " of " MU ": %1 to %2") \
    X(N_EQ,      "~P(X=a) = 0 and P(X" NE "a) = 1, so P(X<a) = P(X" LE "a)") \
    X(G_MEAN,    "~Mean = 1" DV "p = 1" DV "%1 = %2") \
    X(G_VAR,     "~Variance = (1-p)" DV "p" SQ " = %1" DV "%2" SQ " = %3") \
    X(G_MODE,    "~Most likely value: X = 1, since P(X=1) = p is the largest") \
    X(HD_USE,    "#Use it when all of these are true:") \
    X(HD_SAY,    "#Say it about the question. Example:") \
    X(HD_FAILS,  "#Why it might not be true:") \
    X(B_FIXED,   "The number of trials is fixed at %1") \
    X(B_TWO,     "Each trial has two outcomes: success or failure") \
    X(B_INDEP,   "The trials are independent: one does not affect another") \
    X(B_CONST,   "The probability of success is the same every time: p = %1") \
    X(B_EX,      "~Seeds are planted, and X is how many grow") \
    X(B_EX1,     "+The number of seeds planted is fixed") \
    X(B_EX2,     "+Each seed grows or does not grow") \
    X(B_EX3,     "+Whether one seed grows does not affect the others") \
    X(B_EX4,     "+The probability of growing is the same for every seed") \
    X(B_FAIL1,   "~Seeds close together may affect each other") \
    X(B_FAIL2,   "~Old seeds may be less likely to grow, so p is not the same") \
    X(B_POIS,    "~n is large and p is small, so use Po(np) = Po(%1)") \
    X(B_NORM,    "~np = %1 and n(1-p) = %2, both more than 5") \
    X(B_NORMU,   "~So use N(np, np(1-p)) = N(%1, %3)") \
    X(B_CC,      "~Continuity correction: P(X" LE "a) becomes P(Y<a+0.5), and P(X" GE "a) becomes P(Y>a-0.5)") \
    X(B_DM,      "~np = %1, " XB " = %2: %3") \
    X(B_DV,      "~np(1-p) = %1, s" SQ " = %2: %3") \
    X(B_DFITY,   "~Both close, so B(%1, %2) may be suitable") \
    X(B_DFITN,   "~Not both close, so B(%1, %2) may not be suitable") \
    X(P_COUNT,   "X counts how many times something happens in a fixed time or space") \
    X(P_ONE,     "It happens one at a time, at random") \
    X(P_INDEP,   "They are independent: one does not affect another") \
    X(P_RATE,    "The average rate stays the same at %1 (for t times as long, use %1t)") \
    X(P_EX,      "~X is the number of calls to an office in an hour") \
    X(P_EX1,     "+Calls come one at a time, at random") \
    X(P_EX2,     "+One call does not make another more or less likely") \
    X(P_EX3,     "+The average number of calls an hour stays the same") \
    X(P_FAIL,    "~Some hours are busier, so the average rate changes") \
    X(P_DMV,     "~" XB " = %1, s" SQ " = %2: %3") \
    X(P_FITY,    "~Mean close to variance, so Poisson may be suitable") \
    X(P_FITN,    "~Mean not close to variance, so Poisson may not be suitable") \
    X(N_CONT,    "X is measured, so it can take any value (continuous)") \
    X(N_BELL,    "It is symmetrical, with most values near the mean") \
    X(N_IN3,     "Nearly all values are within 3" SG " of the mean: %1 to %2") \
    X(N_EX,      "~X is the height of a plant") \
    X(N_EX1,     "+Height is continuous") \
    X(N_EX2,     "+A histogram of the heights is roughly a symmetrical bell shape") \
    X(N_FAIL,    "~A few very tall plants would make it skewed, not symmetrical") \
    X(N_NEG,     "~Here " MU "-3" SG "<0 and P(X<0) = %1: not suitable if X cannot be negative") \
    X(HD_RANGE,  "#The values typed, %1 to %2:") \
    X(N_LO,      "~Lower %1 is %2" SG " below " MU) \
    X(N_HI,      "~Upper %1 is %2" SG " above " MU) \
    X(N_RANGE,   "~P(%1<X<%2) = %3") \
    X(N_R95,     "~About 2" SG " each side, about 95% inside, so Normal may be suitable") \
    X(N_R3,      "~Beyond 3" SG ", so Normal may not be suitable") \
    X(N_DS,      "~" XB " = %1, s = %2, min = %3, max = %4") \
    X(N_DZ,      "~min is %1s below " XB ", max is %2s above") \
    X(N_D2,      "~" XB "-2s to " XB "+2s: %1 to %2") \
    X(N_D3,      "~" XB "-3s to " XB "+3s: %1 to %2") \
    X(N_DNEG,    "~" XB "-%1s<0 but no value is negative: a Normal model gives impossible negative values") \
    X(N_DFITY,   "~min and max within " XB "-3s to " XB "+3s, so Normal may be suitable") \
    X(N_DFITN,   "~%1 is outside " XB "-3s to " XB "+3s, so Normal may not be suitable") \
    X(N_DMED,    "~Mean %1, median %2: %3") \
    X(G_UNTIL,   "Trials are repeated until the first success, and X is how many it takes") \
    X(G_EX,      "~X is the number of rolls of a dice until the first 6") \
    X(G_EX1,     "+Each roll is a 6 or not a 6") \
    X(G_EX2,     "+One roll does not affect the next") \
    X(G_EX3,     "+The probability of a 6 is the same every roll") \
    X(G_FAIL,    "~Someone throwing at a target gets better with practice, so p changes") \
    /* PG08 tests and intervals */ \
    X(T_RAND,    "A random sample of ___") \
    X(T_RAND2,   "Two independent random samples of ___") \
    X(T_RANDG,   "An independent random sample from each group") \
    X(T_PAIRS,   "A random sample of pairs") \
    X(T_SIGK,    SG " known: " SG "=%1") \
    X(T_POPN,    "The population of ___ is Normal") \
    X(T_POPN2,   "Both populations are Normal") \
    X(T_CLT,     "Or n large, so " XB " is approximately Normal (Central Limit Theorem)") \
    X(T_TSMALL,  SG " unknown and n small: s is used, so t, not z") \
    X(T_WILC,    "Not Normal? Use a Wilcoxon test (median)") \
    X(T_EQV,     "Pooled: the two population variances are equal") \
    X(T_ADD,     "Independent, so the variances add") \
    X(T_PIND,    "Each ___ independent, with the same P(___)") \
    X(T_NP,      "np=%1, n(1-p)=%2") \
    X(T_NPY,     "Both >5: the Normal approximation is fine") \
    X(T_NPN,     "Not both >5: use a binomial test instead") \
    X(T_BIV,     "Population bivariate Normal: scatter roughly elliptical") \
    X(T_SPEAR,   "Not elliptical: use Spearman's rank (association)") \
    X(T_CAUSE,   "Correlation does not show causation") \
    X(T_EXP5,    "Every expected frequency " GE "5; pool cells if not") \
    X(T_DFG,     "df = cells - 1 - parameters estimated") \
    X(T_DFT,     "df = (rows - 1)(columns - 1)") \
    X(T_OBSI,    "Observations independent") \
    X(T_ANOVA,   "Each population Normal, with equal variances") \
    X(T_POP,     "Write 'population', not 'data'") \
    X(T_LEVEL,   "%1%: a %1% chance of rejecting " H0 " when it is true (in error)") \
    X(T_INTV,    "%1% of intervals made this way contain the true value") \
    X(HD_OTHER,  "#If a different sample were used:") \
    X(T_OTHER,   "Its " XB " (sample mean) would likely be different, so the result could be different: a claim of the same result is not valid") \
    /* PG17 comments */ \
    X(HD_CENT,   "#Centre, spread and shape:") \
    X(C_CENT,    "Mean %1, median %2") \
    X(C_SPREAD,  "s=%1, IQR=Q3-Q1=%3-%4=%2") \
    /* "find the variance": sigma^2 first, AQA divides by n (Jun24 Q14(b) MS); both are Results' sigmax and sx squared */ \
    X(C_VARI,    "Variance: " SG SQ "=%1 (" DV "n), s" SQ "=%2 (" DV "(n-1))") \
    X(C_SKP,     "Q3-Med=%1 > Med-Q1=%2: positive skew") \
    X(C_SKN,     "Q3-Med=%1 < Med-Q1=%2: negative skew") \
    X(C_SKS,     "Q3-Med=%1, Med-Q1=%2: roughly symmetrical") \
    X(C_ROBUST,  "With outliers or skew, use the median and IQR") \
    X(HD_OUT1,   "#Outliers, 1.5" TM "IQR from the quartiles:") \
    X(C_F1,      "Q1-1.5" TM "IQR=%1, Q3+1.5" TM "IQR=%2") \
    X(HD_OUT2,   "#Outliers, 2 standard deviations:") \
    X(C_F2,      XB "-2s=%1, " XB "+2s=%2") \
    X(C_OUT,     "%1 is an outlier (%2)") \
    /* "192 is the only outlier", with both limits on the line before (Nov21 Q13(a)(ii) R1F) */ \
    X(C_OUT1,    "%1 is the only outlier (%2)") \
    X(C_NOOUT,   "No outliers") \
    X(C_ACT,     "Check an outlier: remove it if an error, keep it if a real value") \
    X(C_WITHOUT, "Without %1: " XB " %2 to %3, s %4 to %5") \
    X(C_BEFORE,  "+Before: n=%1, " XB "=%2, s=%3") \
    X(C_AFTER,   "+After: n=%1, " XB "=%2, s=%3") \
    X(C_MEDCH,   "+Median %1 to %2, IQR %3 to %4") \
    X(C_MEANCH,  "The mean %1: %2 was %3 the mean") \
    X(C_SDCH,    "s %1: %2 was %3 from the mean than s") \
    X(C_AVG,     "On average ___ (%1) are higher than ___ (%2): mean %3 > %4") \
    X(C_SAME,    "About the same on average: mean %1 and %2") \
    X(C_VAR,     "___ (%1) are more varied: s %2 > %3") \
    X(C_CONS,    "___ (%1) are more consistent") \
    X(C_SSAME,   "About the same spread: s %1 and %2") \
    X(C_NOTR,    "Compare s, not the range") \
    X(C_STR,     "%1 correlation") \
    X(C_TREND,   "As x increases, y tends to %1") \
    X(C_CAUSE,   "Correlation does not show causation: it may be due to another factor") \
    X(C_SMALL,   "Only a small sample of %1: hard to reach a conclusion") \
    X(C_RLIM,    "r is between -1 and 1; |r|>1 is impossible") \
    X(C_INTERP,  "Predict only for x from %1 to %2; outside is extrapolation, unreliable") \
    X(C_YONX,    "y on x line: predict y from x, not x from y") \
    /* PG11 sampling and design */ \
    X(HD_METHOD, "#Method:") \
    X(HD_RLIST,  "#Random, no repeats (RanInt#):") \
    X(HD_DEF,    "#Definitions:") \
    X(HD_DESIGN, "#Design:") \
    X(HD_FLAW,   "#Flaws to look for:") \
    X(S_NUM,     "Number the ___ from 1 to %1") \
    X(S_RAN,     "Generate random integers from 1 to %1 on a calculator") \
    X(S_REP,     "Ignore repeats; go on until %1 different numbers") \
    X(S_SEL,     "Select the ___ with those numbers") \
    X(S_ADV,     "Advantage: %1") \
    X(S_DIS,     "Disadvantage: %1") \
    X(S_K,       "k = %1/%2 = %3") \
    X(S_KR,      "k = %1/%2 = %3, so use %4") \
    X(S_START,   "Random start from 1 to %1: %2") \
    X(S_EVERY,   "Then every %1th ___: %2") \
    X(S_STRATA,  "+Strata (List): %1 (N=%2)") \
    X(S_SIZE,    "+%1" TM "%2/%3=%4, take %5") \
    X(S_ADD,     "Rounded so they add to %1") \
    X(S_EACH,    "A simple random sample of that size from each stratum") \
    X(S_DSRS,    "Simple random: every sample of size n is equally likely") \
    X(S_DSYS,    "Systematic: every kth from a list, random start") \
    X(S_DSTR,    "Stratified: each group sampled in proportion to its size") \
    X(S_DQUO,    "Quota: an interviewer picks ___ until each group's quota is filled") \
    X(S_DOPP,    "Opportunity: the ___ available at the time") \
    X(S_DCLU,    "Cluster: some groups chosen at random, the ___ in them used") \
    X(S_CENS1,   "Not a census: testing destroys the ___, none left to sell") \
    X(S_CENS2,   "Not a census: it would take too long and cost too much") \
    X(S_WHYR,    "Random: avoids unsuspected sources of bias, allows valid inference about the population") \
    X(S_NOTRB,   "Say why: 'reduces bias' alone is not enough") \
    X(S_GOOD,    "The sample should be random, unbiased and representative of the population") \
    X(S_FIRST,   "The first n on a list: not random, may not be representative") \
    X(S_SMALL,   "Too small: results vary a lot; a larger sample gives better estimates") \
    X(S_PAIR,    "Paired: each ___ measured twice, so differences between ___ cancel out") \
    X(S_FL1,     "No indication the sample is random") \
    X(S_FL2,     "___ from one place may not represent all ___") \
    X(S_FL3,     "Results may not be independent (e.g. the same teaching)") \
    X(S_FL4,     "The sample size is too small") \
    X(S_OUTL,    "Outlier: check it; remove it if an error, keep it if real") \
    /* PG13 which test: AQA 7357's three (O1-O3) */ \
    X(W_BIN,     "On this form: Tools > Binomial Test") \
    X(W_Z,       "On this form: 2nd row > Z Test > 1-Sample Z Test") \
    X(W_ZVAR,    "Data: Variable; " SG " = standard deviation = " RT "variance") \
    X(W_R,       "Compare the r given with the critical value given: nothing to calculate") \
    /* the comparison as the mark scheme writes it (-0.45 < -0.2787), the sign per H1; no plus-minus glyph is drawn \
       anywhere, so "either"; a comma between the comparisons, where the viewer wraps first */ \
    X(W_RDEC,    "r < -(critical value) for " H1 ": " RHO "<0, r > critical value for " RHO ">0, either for " RHO NE "0, or p < level: reject " H0 ": " RHO "=0") \
    /* the tail beside each H1, the words of AQA's table rows (a 5% under 1-tailed and under 2-tailed, Jun19 Q15); \
       each after a comma, as the viewer wraps before a "-" sooner than at a space ("(2" / "-tailed)") */ \
    X(W_RH1,     H1 ": " RHO "<0 if it says negative (1-tailed), " RHO ">0 positive (1-tailed), " RHO NE "0 any correlation (2-tailed)") \
    /* binomtest.c test_conclusion(TC_CORR)'s words and stattests.c's Reject lines, so both routes \
       say the same: keep them in step (copied, so this file needs nothing of binomtest.c) */ \
    X(W_RYES,    "Reject " H0 ": Sufficient evidence at the __%% level to suggest a negative (positive) correlation between ___ and ___") \
    X(W_RNO,     "Do not reject " H0 ": Insufficient evidence at the __%% level to suggest a negative (positive) correlation between ___ and ___")

#define X_ID(id, s) id,
enum { NOTES(X_ID) N_NOTES };
#define X_STR(id, s) s,
static char const *const tpl[N_NOTES] = { NOTES(X_STR) };

//--- The list being built ----------------------------------------------------------

#define MAXL 96
static char *lines[MAXL];
static int nl, numbered;
static char slot[6][64];

static void reset(void)
{
    for(int i = 0; i < nl; i++) free(lines[i]);
    nl = numbered = 0;
}

static bool worded;             /* a slot has English words */
static void sets(int i, char const *s)
{
    int k = 0;
    for(char const *p = s; *p && k < 4; p++) k = *p >= 'a' && *p <= 'z' ? k + 1 : 0;
    worded |= k > 3;
    snprintf(slot[i - 1], sizeof slot[0], "%s", s);
}

/* a number as the screens show it (sig significant figures, the OS's minus) */
static void setn(int i, double v, int sig)
{
    if(fabs(v) < 1e-12) v = 0;
    ev_num_text(v, sig, '\x87', slot[i - 1], sizeof slot[0]);
}

static void add_raw(char const *s)
{
    if(nl >= MAXL) return;
    size_t n = strlen(s) + 1;
    char *c = malloc(n);
    if(!c) return;
    memcpy(c, s, n);
    lines[nl++] = c;
}

/* t with the slots put in, from o on (words: each in the language too) */
static void put_slots(char *out, int size, int o, char const *t, bool words)
{
    for(; *t && o < size - 1; t++) {
        if(*t == '%' && t[1] >= '1' && t[1] <= '6') {
            char const *s = slot[t[1] - '1'];
            if(words) s = TR(s);
            while(*s && o < size - 1) out[o++] = *s++;
            t++;
        }
        else if(*t == '%' && t[1] == '%') { out[o++] = '%'; t++; }
        else out[o++] = *t;
    }
    out[o] = 0;
}

/* template id with the slots put in: "1. ..." numbered, # a heading, + and ~ plain rows */
static void say(int id)
{
    char out[300];
    int o = 0;
    char const *t = tpl[id], *w = NULL;
    if(*t == '#' || *t == '~') t++;
    else if(*t == '+') { t++; o = snprintf(out, sizeof out, "   "); }
    else o = snprintf(out, sizeof out, "%d. ", ++numbered);
    if(lang_cur && worded) {            /* V200LANGTEXT: a sentence with a word put in has a translation as a whole ("y tends to increase") */
        put_slots(out, sizeof out, o, t, false);
        w = lang_own(out + o, lang_cur);
        if(w) snprintf(out + o, sizeof out - (size_t)o, "%s", w);
    }
    if(!w) put_slots(out, sizeof out, o, TR(t), lang_cur && worded);
    worded = false;
    add_raw(out);
}

static void show(char const *title, char const *top)
{
    expr_t *q = m2_new(NULL, 0, false);
    expr_t **w = malloc((nl + 1) * sizeof *w);
    int n = 0;
    if(q && w) {
        cursor_t c = { q, 0 };
        m2_insert_string(&c, top);
        for(int i = 0; i < nl; i++) {
            expr_t *e = m2_new(NULL, 0, false);
            if(!e) continue;
            cursor_t d = { e, 0 };
            m2_insert_string(&d, lines[i]);
            w[n++] = e;
        }
        snprintf(working_title, sizeof working_title, "%s", title);
        bool lw = m2_lower;
        m2_lower = false;                   /* CRITCALCFIX: N is the population, n the sample */
        working_notes = true;               /* V200FONT */
        working_view(q, w, n);
        m2_lower = lw;
    }
    for(int i = 0; i < n; i++) m2_free(w[i]);
    free(w);
    if(q) m2_free(q);
    reset();
}

/* "close": means within 15%, variances (which vary more from sample to sample) within 25% */
static bool close_tol(double a, double b, double t) { return fabs(a - b) <= t * fmax(fabs(a), fabs(b)); }
static bool close_to(double a, double b) { return close_tol(a, b, 0.15); }

static double phi(double z) { return st_pvalue(SD_Z, 0, 0, z, ST_LT); }

/* Statistics' last data (fn_stat.c reads CG100P.VAR the first time a variable is asked for) */
static bool have_data(void)
{
    double v;
    char const *a = stat_token_ascii("n (Statistics)");
    if(a) ev_value(a, &v);
    return stat_vars[SV_N] > 0;
}

//--- V200BINOM: Distribution > TOOLS > Mean and Variance, When to Use It, Approximations ----

static void say_sd(double v) { setn(1, v, 6); setn(2, sqrt(v), 6); say(M_SD); }

static void mean_variance(int d, double const *p)
{
    if(d == D_BINOMIAL) {
        double n = p[0], pr = p[1], v = n * pr * (1 - pr);
        /* "show that" questions give the value: the numbers put in are the mark */
        setn(1, n, 10); setn(2, pr, 10); setn(3, n * pr, 6); say(B_MEAN);
        setn(3, 1 - pr, 10); setn(4, v, 6); say(B_VAR);
        if(v >= 0) say_sd(v);
        /* questions give the mean and variance and ask for p: variance / mean is 1-p, not p */
        say(HD_BACK);
        say(B_BACK);
        say(B_BACKN);
    }
    else if(d == D_POISSON) {
        setn(1, p[0], 10); say(P_MEAN); say(P_VAR);
        if(p[0] >= 0) say_sd(p[0]);
    }
    else if(d == D_NORMAL) {
        double m = p[0], s = p[1];
        setn(1, m, 10); say(N_MEAN);
        setn(1, s, 10); setn(2, s * s, 10); say(N_VAR);
        say(N_SD);
        say(HD_CURVE);
        setn(1, m, 10); say(N_SYM);
        /* questions ask to label mu+sigma on a drawn curve: the mark schemes place it at the point of inflection */
        setn(1, m - s, 6); setn(2, m + s, 6); say(N_INFL);
        setn(1, m - 2 * s, 6); setn(2, m + 2 * s, 6); say(N_2S);
        setn(1, m - 3 * s, 6); setn(2, m + 3 * s, 6); say(N_3S);
        say(N_EQ);
    }
    else if(d == D_GEOMETRIC && p[0] > 0) {
        double pr = p[0], v = (1 - pr) / (pr * pr);
        setn(1, pr, 10); setn(2, 1 / pr, 6); say(G_MEAN);
        setn(1, 1 - pr, 10); setn(2, pr, 10); setn(3, v, 6); say(G_VAR);
        say_sd(v);
        say(G_MODE);
    }
}

static void when_to_use(int d, double const *p, double lo, double hi, bool range)
{
    double xm = 0, sx = 0;
    bool data = have_data();
    if(data) { xm = stat_vars[SV_XM]; sx = stat_vars[SV_SX]; }
    say(HD_USE);
    if(d == D_BINOMIAL) {
        double n = p[0], pr = p[1], m = n * pr, v = n * pr * (1 - pr);
        setn(1, n, 10); say(B_FIXED); say(B_TWO); say(B_INDEP);
        setn(1, pr, 10); say(B_CONST);
        say(HD_SAY); say(B_EX); say(B_EX1); say(B_EX2); say(B_EX3); say(B_EX4);
        say(HD_FAILS); say(B_FAIL1); say(B_FAIL2);
        if(data) {
            say(HD_DATA);
            bool a = close_to(m, xm), b = close_tol(v, sx * sx, 0.25);
            setn(1, m, 6); setn(2, xm, 6); sets(3, a ? "close" : "not close"); say(B_DM);
            setn(1, v, 6); setn(2, sx * sx, 6); sets(3, b ? "close" : "not close"); say(B_DV);
            setn(1, n, 10); setn(2, pr, 10);
            say(a && b ? B_DFITY : B_DFITN);
        }
    }
    else if(d == D_POISSON) {
        say(P_COUNT); say(P_ONE); say(P_INDEP);
        setn(1, p[0], 10); say(P_RATE);
        say(HD_SAY); say(P_EX); say(P_EX1); say(P_EX2); say(P_EX3);
        say(HD_FAILS); say(P_FAIL);
        if(data) {
            bool a = close_tol(xm, sx * sx, 0.25);
            say(HD_DATA);
            setn(1, xm, 6); setn(2, sx * sx, 6); sets(3, a ? "close" : "not close"); say(P_DMV);
            say(a ? P_FITY : P_FITN);
        }
    }
    else if(d == D_NORMAL) {
        double m = p[0], s = p[1];
        say(N_CONT); say(N_BELL);
        setn(1, m - 3 * s, 6); setn(2, m + 3 * s, 6); say(N_IN3);
        say(HD_SAY); say(N_EX); say(N_EX1); say(N_EX2);
        say(HD_FAILS); say(N_FAIL);
        if(s > 0 && m - 3 * s < 0) { setn(1, phi(-m / s), 4); say(N_NEG); }
        if(range && s > 0) {
            double zl = (m - lo) / s, zh = (hi - m) / s;
            setn(1, lo, 10); setn(2, hi, 10); say(HD_RANGE);
            setn(1, lo, 10); setn(2, zl, 3); say(N_LO);
            setn(1, hi, 10); setn(2, zh, 3); say(N_HI);
            setn(1, lo, 10); setn(2, hi, 10); setn(3, phi((hi - m) / s) - phi((lo - m) / s), 4);
            say(N_RANGE);
            if(zl > 1.6 && zl < 2.4 && zh > 1.6 && zh < 2.4) say(N_R95);
            else if(zl > 3.5 || zh > 3.5) say(N_R3);
        }
        if(data) {
            double mn = stat_vars[SV_MINX], mx = stat_vars[SV_MAXX], md = stat_vars[SV_MED];
            say(HD_DATA);
            setn(1, xm, 6); setn(2, sx, 6); setn(3, mn, 6); setn(4, mx, 6); say(N_DS);
            if(sx > 0) {
                setn(1, xm - 2 * sx, 6); setn(2, xm + 2 * sx, 6); say(N_D2);
                setn(1, xm - 3 * sx, 6); setn(2, xm + 3 * sx, 6); say(N_D3);
                bool neg = mn >= 0 && xm - 3 * sx < 0;
                if(neg) { sets(1, xm - 2 * sx < 0 ? "2" : "3"); say(N_DNEG); }
                setn(1, (xm - mn) / sx, 3); setn(2, (mx - xm) / sx, 3); say(N_DZ);
                bool lo3 = mn < xm - 3 * sx, hi3 = mx > xm + 3 * sx;
                if(!lo3 && !hi3) { if(!neg) say(N_DFITY); }
                else {
                    char v[24];
                    ev_num_text(hi3 ? mx : mn, 6, '\x87', v, sizeof v);
                    if(lo3 && hi3) sets(1, "min and max");
                    else snprintf(slot[0], sizeof slot[0], "%s=%s", hi3 ? "max" : "min", v);
                    say(N_DFITN);
                }
            }
            setn(1, xm, 6); setn(2, md, 6);
            sets(3, close_to(xm - mn, mx - xm) && fabs(xm - md) <= 0.1 * (sx > 0 ? sx : 1)
                    ? "roughly symmetrical" : "may be skewed");
            say(N_DMED);
        }
    }
    else {
        say(G_UNTIL); say(B_TWO); say(B_INDEP);
        setn(1, p[0], 10); say(B_CONST);
        say(HD_SAY); say(G_EX); say(G_EX1); say(G_EX2); say(G_EX3);
        say(HD_FAILS); say(G_FAIL);
    }
}

/* the binomial by a Poisson (n large, p small) or a Normal (np, n(1-p) > 5) */
static bool by_poisson(double n, double p) { return n >= 50 && p <= 0.1 && p > 0; }
static bool by_normal(double n, double p) { return n * p > 5 && n * (1 - p) > 5; }
static bool has_approx(int d, double const *p) { return d == D_BINOMIAL && (by_poisson(p[0], p[1]) || by_normal(p[0], p[1])); }

int sn_dist_rows(int d, double const *p, popitem_t *it)
{
    LATE(notes);
    if(!os_extras || d > D_GEOMETRIC) return 0;
    it[0] = (popitem_t){ "Mean and Variance", NULL, 0 };
    it[1] = (popitem_t){ "When to Use It", NULL, 0 };
    if(!has_approx(d, p)) return 2;
    it[2] = (popitem_t){ "Approximations", NULL, 0 };
    return 3;
}

void sn_dist_page(int page, int d, double const *p, double lo, double hi, bool range)
{
    LATE(notes);
    static char const *const name[4] = { [D_BINOMIAL] = "Binomial", [D_NORMAL] = "Normal", [D_POISSON] = "Poisson", [D_GEOMETRIC] = "Geometric" };
    static char const *const what[3] = { "Mean and Variance", "When to Use", "Approximations" };
    char top[64], title[48];
    if(d > D_GEOMETRIC) return;
    reset();
    setn(1, p[0], 10); setn(2, p[1], 10);
    if(d == D_BINOMIAL) snprintf(top, sizeof top, "X~B(%s, %s)", slot[0], slot[1]);
    else if(d == D_NORMAL) snprintf(top, sizeof top, "X~N(%s, %s" SQ ")", slot[0], slot[1]);
    else snprintf(top, sizeof top, d == D_POISSON ? "X~Po(%s)" : "X~Geo(%s)", slot[0]);
    if(page == 0) mean_variance(d, p);
    else if(page == 1) when_to_use(d, p, lo, hi, range);
    else {
        double m = p[0] * p[1];
        if(by_poisson(p[0], p[1])) { setn(1, m, 6); say(B_POIS); }
        if(by_normal(p[0], p[1])) { setn(1, m, 6); setn(2, p[0] - m, 6); setn(3, m * (1 - p[1]), 6); say(B_NORM); say(B_NORMU); say(B_CC); }
    }
    snprintf(title, sizeof title, "%s: %s", what[page], name[d]);
    show(title, top);
}

//--- PG08: a test or interval's Results > Tools > Assumptions ---------------------------

static void binom_np(double n, double p)
{
    setn(1, n * p, 6); setn(2, n * (1 - p), 6);
    say(T_NP);
    say(n * p > 5 && n * (1 - p) > 5 ? T_NPY : T_NPN);
}

void sn_test_assumptions(sn_test_t const *t)
{
    LATE(notes);
    int k = t->kind;
    bool iv = k >= SK_IZ1;
    reset();
    say(HD_ASSUME);
    switch(k) {
    case SK_Z1: case SK_IZ1:
        say(T_RAND);
        setn(1, t->sigma, 10); say(T_SIGK);
        say(T_POPN); say(T_CLT); say(T_POP);
        break;
    case SK_T1: case SK_IT1:
        say(T_RAND); say(T_POPN); say(T_TSMALL); say(T_POP); say(T_WILC);
        break;
    case SK_Z2: case SK_IZ2:
        say(T_RAND2); say(T_POPN2); say(T_CLT); say(T_ADD); say(T_POP);
        break;
    case SK_T2: case SK_IT2:
        say(T_RAND2); say(T_POPN2);
        if(t->pooled) say(T_EQV);
        say(T_ADD); say(T_POP);
        break;
    case SK_BINOM:
        say(T_RAND); say(T_PIND);
        break;
    case SK_P1: case SK_IP1:
        say(T_RAND); say(T_PIND);
        if(t->n1 > 0) binom_np(t->n1, k == SK_P1 ? t->p0 : t->x1 / t->n1);
        break;
    case SK_P2: case SK_IP2:
        say(T_RAND2); say(T_PIND);
        if(t->n1 > 0 && t->n2 > 0) {
            double pp = (t->x1 + t->x2) / (t->n1 + t->n2);
            binom_np(t->n1, pp);
            binom_np(t->n2, pp);
        }
        break;
    case SK_LR:
        say(T_PAIRS); say(T_BIV); say(T_SPEAR); say(T_CAUSE);
        break;
    case SK_GOF: case SK_MODEL:
        say(T_RAND); say(T_OBSI); say(T_EXP5); say(T_DFG);
        break;
    case SK_TW:
        say(T_RAND); say(T_OBSI); say(T_EXP5); say(T_DFT);
        break;
    case SK_F:
        say(T_RAND2); say(T_POPN2); say(T_POP);
        break;
    case SK_ANOVA:
        say(T_RANDG); say(T_ANOVA); say(T_OBSI);
        break;
    default:
        reset();
        return;
    }
    double lv = iv ? t->clevel : t->level;
    if(lv > 0 && lv < 1) {
        say(iv ? HD_CLEVEL : HD_LEVEL);
        setn(1, lv * 100, 6);
        say(iv ? T_INTV : T_LEVEL);
    }
    /* "would another sample give the same result?" (AQA Jun23 Q14(c)): the E1s want the sample mean named */
    if(k == SK_Z1 || k == SK_T1) { say(HD_OTHER); say(T_OTHER); }
    show("Assumptions", st_name(iv));
}

//--- PG17: Statistics' calculation Results > Tools > Comment --------------------------

typedef struct { double *x, *y, *f; int n; } data_t;

static bool load(data_t *d, int xl, int yl, int fl)
{
    double *x, *y, *f;
    char const *why = NULL;
    int n = stat_gather(xl, yl, fl, &x, &y, &f, &why);
    d->n = 0;
    if(n <= 0) return false;
    d->x = malloc(3 * n * sizeof(double));
    if(!d->x) return false;
    d->y = d->x + n;
    d->f = d->y + n;
    memcpy(d->x, x, n * sizeof(double));
    if(yl >= 0) memcpy(d->y, y, n * sizeof(double));
    else memset(d->y, 0, n * sizeof(double));
    memcpy(d->f, f, n * sizeof(double));
    d->n = n;
    return true;
}

static bool one(double const *x, double const *f, int n, sm_one_t *o) { return n > 0 && sm_one(x, f, n, o); }

/* outliers by the two rules, with the effect of leaving each out */
static void describe(data_t *d, sm_one_t *o, sm_one_t *o2)
{
    double iqr = o->q3 - o->q1;
    char top[64];
    setn(1, o->count, 10); setn(2, o->mean, 6); setn(3, o->ssd, 6);
    snprintf(top, sizeof top, "n=%s, " XB "=%s, s=%s", slot[0], slot[1], slot[2]);
    say(HD_CENT);
    setn(1, o->mean, 6); setn(2, o->med, 6); say(C_CENT);
    /* the IQR's definition with this data's quartiles: a question giving its own quartiles needs it
       (a negative Q1 in brackets, as a student writes it) */
    char q1t[24];
    ev_num_text(fabs(o->q1) < 1e-12 ? 0 : o->q1, 6, '\x87', q1t, sizeof q1t);
    bool neg = q1t[0] == '\x87';
    setn(1, o->ssd, 6); setn(2, iqr, 6); setn(3, o->q3, 6);
    snprintf(slot[3], sizeof slot[3], "%s%s%s", neg ? "(" : "", q1t, neg ? ")" : "");
    say(C_SPREAD);
    setn(1, o->sd * o->sd, 6); setn(2, o->ssd * o->ssd, 6); say(C_VARI);
    double up = o->q3 - o->med, dn = o->med - o->q1;
    setn(1, up, 6); setn(2, dn, 6);
    say(close_to(up, dn) ? C_SKS : up > dn ? C_SKP : C_SKN);
    double lim[2][2] = { { o->q1 - 1.5 * iqr, o->q3 + 1.5 * iqr },
                         { o->mean - 2 * o->ssd, o->mean + 2 * o->ssd } };
    double outv[8];
    int nout = 0;
    for(int r = 0; r < 2; r++) {
        say(r ? HD_OUT2 : HD_OUT1);
        setn(1, lim[r][0], 6); setn(2, lim[r][1], 6);
        say(r ? C_F2 : C_F1);
        /* "only" when one observation is outside, counted over every row (not just the 4 listed):
           a value in two rows, or with a frequency of 2, is two outliers */
        double cnt = 0;
        int at = -1;
        bool other = false;
        for(int i = 0; i < d->n; i++) {
            if(d->f[i] <= 0 || (d->x[i] >= lim[r][0] && d->x[i] <= lim[r][1])) continue;
            cnt += d->f[i];
            if(at >= 0 && d->x[i] != d->x[at]) other = true;
            if(at < 0) at = i;
        }
        bool only = !other && cnt == 1;
        int found = 0;
        for(int i = 0; i < d->n && found < 4; i++) {
            double v = d->x[i];
            if(d->f[i] <= 0 || (v >= lim[r][0] && v <= lim[r][1])) continue;
            bool seen = false;
            for(int j = 0; j < i; j++) if(d->x[j] == v && d->f[j] > 0) seen = true;
            if(seen) continue;
            char a[24], b[24], c[48];
            ev_num_text(v, 6, '\x87', a, sizeof a);
            ev_num_text(v > lim[r][1] ? lim[r][1] : lim[r][0], 6, '\x87', b, sizeof b);
            snprintf(c, sizeof c, "%s%c%s", a, v > lim[r][1] ? '>' : '<', b);
            sets(1, a); sets(2, c); say(only ? C_OUT1 : C_OUT);
            found++;
            bool have = false;
            for(int j = 0; j < nout; j++) if(outv[j] == v) have = true;
            if(!have && nout < 8) outv[nout++] = v;
        }
        if(!found) say(C_NOOUT);
    }
    if(nout) {
        say(C_ACT);
        for(int k = 0; k < nout && k < 3; k++) {
            for(int i = 0; i < d->n; i++) if(d->x[i] == outv[k] && d->f[i] > 0) { d->f[i] -= 1; break; }
            if(one(d->x, d->f, d->n, o2)) {
                setn(1, outv[k], 6); setn(2, o->mean, 6); setn(3, o2->mean, 6);
                setn(4, o->ssd, 6); setn(5, o2->ssd, 6);
                say(C_WITHOUT);
            }
            for(int i = 0; i < d->n; i++) if(d->x[i] == outv[k]) { d->f[i] += 1; break; }
        }
    }
    say(C_ROBUST);
    show("Comment: 1-Variable", top);
}

/* a number popup of these pages: a letter is refused, or its stored value used (letters.h) */
static bool ask(char const *label, double *v, int first, void (*behind)(void))
{
    lt_ask = true;
    bool ok = gt_ask_number(label, v, first, behind);
    lt_ask = false;
    return ok;
}

static void remove_value(data_t *d, sm_one_t *o, sm_one_t *o2, void (*behind)(void))
{
    double v;
    if(!ask("Remove:", &v, 0, behind)) return;
    int at = -1;
    for(int i = 0; i < d->n; i++) if(d->x[i] == v && d->f[i] > 0) { at = i; break; }
    if(at < 0) { popup_message("Not in the list", NULL, behind); return; }
    d->f[at] -= 1;
    if(!one(d->x, d->f, d->n, o2)) { popup_message("Too few values", NULL, behind); return; }
    char top[48], a[24];
    ev_num_text(v, 6, '\x87', a, sizeof a);
    snprintf(top, sizeof top, "Remove %s", a);
    setn(1, o->count, 10); setn(2, o->mean, 6); setn(3, o->ssd, 6); say(C_BEFORE);
    setn(1, o2->count, 10); setn(2, o2->mean, 6); setn(3, o2->ssd, 6); say(C_AFTER);
    setn(1, o->med, 6); setn(2, o2->med, 6); setn(3, o->q3 - o->q1, 6); setn(4, o2->q3 - o2->q1, 6);
    say(C_MEDCH);
    sets(1, o2->mean < o->mean ? "falls" : o2->mean > o->mean ? "rises" : "stays the same");
    sets(2, a);
    sets(3, v > o->mean ? "above" : v < o->mean ? "below" : "at");
    say(C_MEANCH);
    double dev = fabs(v - o->mean);
    sets(1, o2->ssd < o->ssd ? "falls" : "rises");
    sets(2, a);
    sets(3, dev > o->ssd ? "further" : "closer");
    say(C_SDCH);
    show("Comment: Remove a Value", top);
}

static void compare(data_t *d, int xl, int yl, sm_one_t *o, sm_one_t *o2)
{
    char nx[16], ny[16], top[64];
    stat_list_name(xl, nx, sizeof nx);
    stat_list_name(yl, ny, sizeof ny);
    if(!one(d->y, d->f, d->n, o2)) return;
    setn(1, o->mean, 6); setn(2, o2->mean, 6);
    snprintf(top, sizeof top, "%s: " XB "=%s; %s: " XB "=%s", nx, slot[0], ny, slot[1]);
    say(HD_CENT);
    bool yhi = o2->mean > o->mean;
    if(fabs(o2->mean - o->mean) <= 0.02 * fmax(fabs(o->mean), fabs(o2->mean))) {
        setn(1, o->mean, 6); setn(2, o2->mean, 6); say(C_SAME);
    }
    else {
        sets(1, yhi ? ny : nx); sets(2, yhi ? nx : ny);
        setn(3, yhi ? o2->mean : o->mean, 6); setn(4, yhi ? o->mean : o2->mean, 6);
        say(C_AVG);
    }
    bool yvar = o2->ssd > o->ssd;
    if(fabs(o2->ssd - o->ssd) <= 0.02 * fmax(o->ssd, o2->ssd)) {
        setn(1, o->ssd, 6); setn(2, o2->ssd, 6); say(C_SSAME);
    }
    else {
        sets(1, yvar ? ny : nx);
        setn(2, yvar ? o2->ssd : o->ssd, 6); setn(3, yvar ? o->ssd : o2->ssd, 6);
        say(C_VAR);
        sets(1, yvar ? nx : ny);
        say(C_CONS);
    }
    say(C_NOTR);
    show("Comment: Compare", top);
}

static void correlation(data_t *d, int type, bool reg)
{
    sm_reg_t g;
    if(!sm_regress(REG_AXB, d->n, d->x, d->y, d->f, &g)) return;
    double r = g.r, a = fabs(r), cnt = 0, mn = INFINITY, mx = -INFINITY;
    for(int i = 0; i < d->n; i++) if(d->f[i] > 0) {
        cnt += d->f[i];
        if(d->x[i] < mn) mn = d->x[i];
        if(d->x[i] > mx) mx = d->x[i];
    }
    char top[48], s[40];
    setn(1, r, 4); setn(2, cnt, 10);
    snprintf(top, sizeof top, "r=%s, n=%s", slot[0], slot[1]);
    snprintf(s, sizeof s, "%s%s", a >= 0.7 ? "Strong" : a >= 0.4 ? "Moderate" : a >= 0.1 ? "Weak" : "Little or no",
             a < 0.1 ? "" : r > 0 ? " positive" : " negative");
    sets(1, s); say(C_STR);
    if(a >= 0.1) { sets(1, r > 0 ? "increase" : "decrease"); say(C_TREND); }
    say(C_CAUSE);
    if(cnt <= 30) { setn(1, cnt, 10); say(C_SMALL); }
    say(C_RLIM);
    setn(1, mn, 6); setn(2, mx, 6); say(C_INTERP);
    if(reg) say(C_YONX);
    (void)type;
    show("Comment: Correlation", top);
}

void sn_comment(int ctype, int xl, int yl, int fl, void (*behind)(void))
{
    LATE(notes);
    data_t d;
    sm_one_t *o = malloc(2 * sizeof *o);
    if(!o) return;
    reset();
    if(!load(&d, xl, ctype == 0 ? -1 : yl, fl) || !one(d.x, d.f, d.n, o)) {
        free(o);
        if(d.n) free(d.x);
        return;
    }
    if(ctype == 0) {
        popitem_t const it[2] = { { "Describe", NULL, 0 }, { "Remove a Value", NULL, 0 } };
        int r = popup_list("Tools > Comment", it, 2, 0, behind);
        if(r == 0) describe(&d, o, o + 1);
        if(r == 1) remove_value(&d, o, o + 1, behind);
    }
    else if(ctype == 1) {
        popitem_t const it[2] = { { "Compare x and y", NULL, 0 }, { "Correlation", NULL, 0 } };
        int r = popup_list("Tools > Comment", it, 2, 0, behind);
        if(r == 0) compare(&d, xl, yl, o, o + 1);
        if(r == 1) correlation(&d, -1, false);
    }
    else correlation(&d, ctype - 2, true);
    reset();
    free(d.x);
    free(o);
}

//--- PG11: List Editor > Tools > Sampling ---------------------------------------------

/* the prompts say which number is the list and which the sample (same words on every screen) */
#define ASK_LIST "N (how many on the list):"
#define ASK_SAMPLE "n (sample size):"

static bool ask_int(char const *label, double *v, double lo, double hi, void (*behind)(void))
{
    if(!ask(label, v, 0, behind)) return false;
    if(*v != floor(*v) || *v < lo || *v > hi) {
        popup_message("Out of Domain", NULL, behind);
        return false;
    }
    return true;
}

static double ran_int(double a, double b)
{
    char t[64], x[24], y[24];
    double v = a;
    ev_num_text(a, 10, '-', x, sizeof x);
    ev_num_text(b, 10, '-', y, sizeof y);
    snprintf(t, sizeof t, "RanInt#(%s,%s)", x, y);
    if(!ev_value(t, &v)) v = a;
    return v;
}

/* numbers as rows of six, "   12, 7, 30, ..." */
static void number_rows(double const *v, int n)
{
    char row[96];
    int o = snprintf(row, sizeof row, "   ");
    for(int i = 0; i < n; i++) {
        char a[16];
        ev_num_text(v[i], 10, '-', a, sizeof a);
        o = txt_add(row, sizeof row, o, "%s%s", a, i + 1 < n ? ", " : "");
        if((i + 1) % 6 == 0 || i + 1 == n) {
            add_raw(row);
            o = snprintf(row, sizeof row, "   ");
        }
    }
}

static void simple_random(void (*behind)(void))
{
    double N, n;
    if(!ask_int(ASK_LIST, &N, 2, 1e6, behind) || !ask_int(ASK_SAMPLE, &n, 1, N, behind)) return;
    char top[48];
    setn(1, N, 10); setn(2, n, 10);
    snprintf(top, sizeof top, "N=%s, n=%s", slot[0], slot[1]);
    say(HD_METHOD);
    setn(1, N, 10); say(S_NUM);
    say(S_RAN);
    setn(1, n, 10); say(S_REP);
    say(S_SEL);
    if(n <= 80) {
        double *v = malloc(n * sizeof *v);
        int got = 0;
        for(int tries = 0; v && got < n && tries < 200 * n; tries++) {
            double r = ran_int(1, N);
            bool rep = false;
            for(int i = 0; i < got; i++) if(v[i] == r) rep = true;
            if(!rep) v[got++] = r;
        }
        if(v && got) { say(HD_RLIST); number_rows(v, got); }
        free(v);
    }
    say(HD_DEF);
    say(S_DSRS);
    sets(1, "free from bias; allows valid inference about the population"); say(S_ADV);
    sets(1, "needs a list of all N (sampling frame)"); say(S_DIS);
    show("Sampling: Simple Random", top);
}

static void systematic(void (*behind)(void))
{
    double N, n;
    if(!ask_int(ASK_LIST, &N, 2, 1e6, behind) || !ask_int(ASK_SAMPLE, &n, 1, N, behind)) return;
    double k = N / n, kk = floor(k);
    char top[48];
    setn(1, N, 10); setn(2, n, 10);
    snprintf(top, sizeof top, "N=%s, n=%s", slot[0], slot[1]);
    say(HD_METHOD);
    setn(1, N, 10); say(S_NUM);
    setn(1, N, 10); setn(2, n, 10); setn(3, k, 6);
    if(k == kk) say(S_K);
    else { setn(4, kk, 10); say(S_KR); }
    double s = ran_int(1, kk);
    setn(1, kk, 10); setn(2, s, 10); say(S_START);
    char row[80], a[16];
    int o = 0;
    for(int i = 0; i < 4 && s + i * kk <= N; i++) {
        ev_num_text(s + i * kk, 10, '-', a, sizeof a);
        o = txt_add(row, sizeof row, o, "%s, ", a);
    }
    snprintf(row + o, sizeof row - o, "...");
    setn(1, kk, 10); sets(2, row); say(S_EVERY);
    say(HD_DEF);
    say(S_DSYS);
    sets(1, "simple; spread evenly over the list"); say(S_ADV);
    sets(1, "biased if the list has a pattern"); say(S_DIS);
    show("Sampling: Systematic", top);
}

static void stratified(int col, void (*behind)(void))
{
    int m = vars_list_len(col);
    double const *s = vars_list_data(col);
    double N = 0;
    for(int i = 0; i < m; i++) {
        if(s[i] <= 0 || s[i] != floor(s[i])) m = 0;
        else N += s[i];
    }
    if(m < 2 || m > 12) {
        popup_message("Type the stratum sizes", "in this list first", behind);
        return;
    }
    double n;
    if(!ask_int(ASK_SAMPLE, &n, 1, N, behind)) return;
    /* n x Ni / N, rounded by the largest remainders so that they add to n */
    int take[12], left = (int)n;
    double ex[12];
    for(int i = 0; i < m; i++) {
        ex[i] = n * s[i] / N;
        take[i] = (int)floor(ex[i]);
        left -= take[i];
    }
    while(left > 0) {
        int b = 0;
        for(int i = 1; i < m; i++) if(ex[i] - take[i] > ex[b] - take[b]) b = i;
        take[b]++;
        left--;
    }
    char top[48], row[120];
    int o = 0;
    for(int i = 0; i < m; i++) {
        char a[16];
        ev_num_text(s[i], 10, '-', a, sizeof a);
        o = txt_add(row, sizeof row, o, "%s%s", a, i + 1 < m ? ", " : "");
    }
    setn(1, N, 10); setn(2, n, 10);
    snprintf(top, sizeof top, "N=%s, n=%s", slot[0], slot[1]);
    say(HD_METHOD);
    setn(2, N, 10); sets(1, row); say(S_STRATA);
    for(int i = 0; i < m; i++) {
        setn(1, n, 10); setn(2, s[i], 10); setn(3, N, 10); setn(4, ex[i], 4); setn(5, take[i], 10);
        say(S_SIZE);
    }
    setn(1, n, 10); say(S_ADD);
    say(S_EACH);
    say(HD_DEF);
    say(S_DSTR);
    sets(1, "each group represented in proportion"); say(S_ADV);
    sets(1, "needs the groups and a list of each"); say(S_DIS);
    show("Sampling: Stratified", top);
}

static void other_methods(void)
{
    say(S_DQUO);
    sets(1, "no list needed; quick"); say(S_ADV);
    sets(1, "not random; the interviewer may bring bias"); say(S_DIS);
    say(S_DOPP);
    sets(1, "quick and easy"); say(S_ADV);
    sets(1, "unlikely to be representative"); say(S_DIS);
    say(S_DCLU);
    sets(1, "cheaper when the population is spread out"); say(S_ADV);
    sets(1, "clusters may differ: less representative"); say(S_DIS);
    say(S_DSRS);
    say(S_DSYS);
    say(S_DSTR);
    show("Sampling: Methods", "Quota, opportunity, cluster");
}

static void design(void)
{
    say(S_CENS1);
    say(S_CENS2);
    say(S_WHYR);
    say(S_NOTRB);
    say(S_GOOD);
    say(S_FIRST);
    say(S_SMALL);
    say(S_PAIR);
    say(S_OUTL);
    say(HD_FLAW);
    say(S_FL1);
    say(S_FL2);
    say(S_FL3);
    say(S_FL4);
    show("Sampling: Design", "Why, and what can go wrong");
}

void sn_sampling(int col, void (*behind)(void))
{
    LATE(notes);
    popitem_t const it[5] = { { "Simple Random", NULL, 0 }, { "Systematic", NULL, 0 },
        { "Stratified", NULL, 0 }, { "Other Methods", NULL, 0 }, { "Design", NULL, 0 } };
    reset();
    int r = popup_list("Tools > Sampling", it, 5, 0, behind);
    if(r == 0) simple_random(behind);
    if(r == 1) systematic(behind);
    if(r == 2) stratified(col, behind);
    if(r == 3) other_methods();
    if(r == 4) design();
    reset();
}

//--- PG13: Hypothesis Test form > Tools > Which Test? ------------------------------------

/* AQA A-level's tests only, picked by what the question is about: the proportion in a
   binomial (O2), the mean of a Normal with sigma known (O3), correlation (O1: r and its
   critical value or p are given, calculating r is excluded, so there is nothing to run) */
void sn_which_test(void (*behind)(void))
{
    LATE(notes);
    popitem_t const it[3] = { { "Proportion or probability", NULL, 0 }, { "Mean (Normal)", NULL, 0 },
        { "Correlation (pmcc)", NULL, 0 } };
    reset();
    static char const *const top[3] = { "Binomial Test", "1-Sample Z Test", "Correlation (pmcc)" };
    int r = popup_list("Tools > Which Test?", it, 3, 0, behind);
    if(r == 0) say(W_BIN);
    if(r == 1) { say(W_Z); say(W_ZVAR); }
    if(r == 2) { say(W_R); say(W_RDEC); say(W_RH1); say(W_RYES); say(W_RNO); }
    if(r >= 0 && r < 3) {
        /* what the level means, as Assumptions says it, here too: a question may ask it with no numbers to run a test
           on (AQA Jun19 Q16(c)). A blank, not the form's Level: that is always set (0.05 by default, kept between
           runs), and (b)'s 5% test would leave "5%" on screen under (c)'s 10% */
        say(HD_LEVEL);
        sets(1, "__");
        say(T_LEVEL);
        show("Which Test?", top[r]);
    }
    reset();
}
