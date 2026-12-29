/* CG100+: GCSE Maths, probability and statistics (inside sci_gcse.c; sci.h says how to add a form): GCSE words and GCSE methods only.
   Its fields, equations and calcs, then its groups of forms, listed in GCSE_STAT. Its cases: tests/sci_gcse_stat_cases.py
   Probabilities are worked in whole numbers where they can be, so the fraction beside each decimal is exact. */

//--- Numbers and fractions as these forms write them --------------------------------------------

static char const *st_n(double v) { return g_num(v, true); }
static char const *st_b(double v) { return g_brk(v, st_n(v)); }
static bool st_whole(double v) { return fabs(v - round(v)) < 1e-9 * (fabs(v) + 1); }
static int64_t st_gcd(int64_t a, int64_t b) { while(b) { int64_t t = a % b; a = b; b = t; } return a < 0 ? -a : a; }
static bool st_ratio(double v, double *p, double *q) { return g_frac(v, 1e-12, 1e-3, 1e6, p, q); }
/* a probability in a line: a short decimal as it is, else its fraction */
static char const *st_p(double v)
{
    static char t[8][48];
    static int k;
    double p, q;
    k = (k + 1) & 7;
    if(st_whole(v * 1e4) || !st_ratio(v, &p, &q) || q > 9999) snprintf(t[k], sizeof t[0], "%s", st_n(v));
    else snprintf(t[k], sizeof t[0], SFRAC("%s", "%s"), st_n(p), st_n(q));
    return t[k];
}
/* an answer: exact while 6 figures hold it, else 3 (1 decimal place from 100 up) with more beside */
static void st_ans(char const *name, double v, char const *unit)
{
    int e = v ? (int)floor(log10(fabs(v)) + 1e-12) + 1 : 1, n = 1;
    if(e < 1) e = 1;
    for(; n < 7; n++) {
        double s = v ? pow(10, n - 1 - floor(log10(fabs(v)) + 1e-12)) : 1;
        if(fabs(round(v * s) / s - v) <= 1e-10 * fabs(v)) break;
    }
    if(n < 7 || st_whole(v)) sci_ans(name, v, unit, n > e ? n : e);
    else sci_ans(name, v, unit, e >= 3 ? e + 1 : 3);
}
static void st_ans0(char const *name, double v) { st_ans(name, v, ""); }
static void st_a(char const *name, char const *e) { st_ans0(name, g_e(e)); }
static void st_prob(char const *name, double v)     /* the decimal and the exact fraction */
{
    char u[28] = "";
    double p, q;
    if(st_ratio(v, &p, &q) && q > 1 && q <= 1e5) snprintf(u, sizeof u, "or %s/%s", st_n(p), st_n(q));
    st_ans(name, fabs(v) < 1e-13 ? 0 : v, u);
}
static bool st_bad_p(double v) { return v < 0 || v > 1; }
static bool st_p_fail(char const *name) { return sci_fail(name, "A probability is from 0 to 1 (30 % is 0.3)"); }
/* "a+b+c": terms added to a line, st_l; st_s starts it */
static char st_l[220];
static void st_s(char const *s) { snprintf(st_l, sizeof st_l, "%s", s); }
static void st_add(char const *s) { size_t n = strlen(st_l); if(n + strlen(s) < sizeof st_l) strcpy(st_l + n, s); }

//--- Picking counters ------------------------------------------------------------------------------

/* whole-number polynomials in x, for a bag with x counters of a colour */
typedef struct { double c[6]; } spv_t;
typedef spv_t const *spoly_t;               /* (the results stay for 32 calls: one held longer is copied, sp_put) */
static void sp_put(spv_t *to, spoly_t a) { *to = *a; }
static spv_t *sp_k(spoly_t a, double k) { static spv_t t[32]; static int n; spv_t *r = &t[n = (n + 1) & 31]; for(int i = 0; i < 6; i++) r->c[i] = a->c[i] * k; return r; }
static spv_t *sp_lin(double n, double x) { spv_t *r = sp_k(&(spv_t){ { 0 } }, 0); r->c[0] = n; r->c[1] = x; return r; }
static spv_t *sp_mul(spoly_t a, spoly_t b) { spv_t *r = sp_lin(0, 0); for(int i = 0; i < 6; i++) for(int j = 0; i + j < 6; j++) r->c[i + j] += a->c[i] * b->c[j]; return r; }
static spv_t *sp_sum(spoly_t a, spoly_t b, double k) { spv_t *r = sp_k(b, k); for(int i = 0; i < 6; i++) r->c[i] += a->c[i]; return r; }
static double sp_at(spoly_t a, double x) { double r = 0; for(int i = 5; i >= 0; i--) r = r * x + a->c[i]; return r; }
static int64_t sp_gcd(spoly_t a, int64_t g) { for(int i = 0; i < 6; i++) g = st_gcd(g, (int64_t)a->c[i]); return g; }
static char const *sp_text(spoly_t a)       /* "5x2-23x+50" */
{
    static char t[8][72];
    static int k;
    int o = 0;
    k = (k + 1) & 7;
    t[k][0] = 0;
    for(int i = 5; i >= 0 && o < 52; i--) {
        double c = a->c[i];
        if(!c) continue;
        o += snprintf(t[k] + o, sizeof t[0] - o, "%s%s", c < 0 ? "-" : o ? "+" : "", i && fabs(c) == 1 ? "" : st_n(fabs(c)));
        if(i) { t[k][o++] = 'x'; if(i > 1) { t[k][o++] = '\xe5'; t[k][o++] = (char)(0xc0 + i); } t[k][o] = 0; }
    }
    if(!o) strcpy(t[k], "0");
    return t[k];
}

static char const *const bag_n[] = { "Type A", "Type B", "Type C", "Type D", "Type E" };
static sci_grid_t const bag_g = { 5, 3, { "How many", "+ x lots", "Wanted" }, "xxx", .names = bag_n };
static sci_field_t const bag_f[] = {
    { 'M', "The table is", NULL, NULL, 0, .opts = "Numbers|A ratio" },
    { 'T', "Total in the bag", NULL, NULL, SF_GE0, .ph = "(the table's)" },
    { 'U', "+ x lots in total", NULL, NULL, SF_GE0, .ph = "(none)" },
    { 'K', "How many are picked", NULL, NULL, 0, .opts = "2|3|4|n times" },
    { 'R', "Put back each time", NULL, NULL, 0, .opts = "No|Yes", .when = 'K', .on = 7 },
    { 'F', "Find", NULL, NULL, 0, .opts = "All the same type|All of type A|All different types|At least one A|The Wanted column|At least one of each|Fewer A than B left|Even total (B is odd)" },
    { 'P', "Probability, if given", NULL, NULL, SF_GE0, .ph = "(no)" },
};
enum { BAG_SAME, BAG_A, BAG_DIFF, BAG_ONE, BAG_WANT, BAG_EACH, BAG_FEWER, BAG_EVEN };
static struct { spv_t c[6], t; int want[6], n; bool back, x; } bag;

static bool bag_picks(int const *m, int k, int f)       /* does this pick (m[i] of type i) count? */
{
    int kinds = 0, most = 0;
    for(int i = 0; i < bag.n; i++) { kinds += m[i] > 0; if(m[i] > most) most = m[i]; }
    if(f == BAG_SAME) return most == k;
    if(f == BAG_A) return m[0] == k;
    if(f == BAG_DIFF) return most == 1;
    if(f == BAG_WANT) { for(int i = 0; i < bag.n; i++) if(m[i] != bag.want[i]) return false; return true; }
    if(f == BAG_EACH) return kinds == bag.n;
    if(f == BAG_FEWER) return bag.c[0].c[0] - m[0] < bag.c[1].c[0] - m[1];
    return m[1] % 2 == 0;
}
static char const *bag_frac(spoly_t a, spoly_t b)
{
    static char t[4][160];
    static int k;
    k = (k + 1) & 3;
    snprintf(t[k], sizeof t[0], SFRAC("%s", "%s"), sp_text(a), sp_text(b));
    return t[k];
}
/* "4/8x3/7x1/6" for m[i] of each type in turn; its numerator */
static spoly_t bag_product(int const *m, int n, spv_t const *c)
{
    spoly_t p = sp_lin(1, 0);
    int j = 0;
    for(int i = 0; i < n; i++) for(int u = 0; u < m[i]; u++, j++) {
        spv_t *a = sp_k(&c[i], 1), *b = sp_k(&bag.t, 1);
        if(!bag.back) { a->c[0] -= u; b->c[0] -= j; }
        if(j) st_add(S_X);
        st_add(bag_frac(a, b));
        p = sp_mul(p, a);
    }
    return p;
}
static void bag_letters(int const *m, char *t) { for(int i = 0; i < bag.n; i++) for(int u = 0; u < m[i]; u++) *t++ = (char)('A' + i); *t = 0; }

static bool bag_n_times(int f)              /* put back, n picks: a rule with n in it */
{
    char t[40], a[24], b[24];
    double T = bag.t.c[0], p = bag.c[0].c[0], g;
    if(bag.x) return g_fail("n times\0" "Type the numbers or the ratio, without x");
    if(f == BAG_ONE) {
        g = (double)st_gcd((int64_t)(T - p), (int64_t)T);
        snprintf(a, sizeof a, "%s/%s", st_n((T - p) / g), st_n(T / g));
        g_ln("P(not A)=" SFRAC("%S", "%S"), (T - p) / g, T / g);
        g_ln("P(none of A in n picks)=(" SFRAC("%S", "%S") SPOW(")", "n"), (T - p) / g, T / g);
        sci_line("P(at least one A)=1-P(none of A)");
        snprintf(t, sizeof t, "1-(%s)^n", a);
    }
    else if((f == BAG_EACH || f == BAG_SAME) && bag.n == 2) {
        double q = bag.c[1].c[0];
        g = (double)st_gcd((int64_t)p, (int64_t)T);
        snprintf(a, sizeof a, "%s/%s", st_n(p / g), st_n(T / g));
        snprintf(b, sizeof b, "%s/%s", st_n(q / g), st_n(T / g));
        g_ln("P(A)=" SFRAC("%S", "%S") "   P(B)=" SFRAC("%S", "%S"), p / g, T / g, q / g, T / g);
        g_ln("P(all A)=(" SFRAC("%S", "%S") SPOW(")", "n") "   P(all B)=(" SFRAC("%S", "%S") SPOW(")", "n"), p / g, T / g, q / g, T / g);
        if(f == BAG_EACH) sci_line("P(at least one of each)=1-P(all A)-P(all B)");
        snprintf(t, sizeof t, f == BAG_EACH ? "1-(%s)^n-(%s)^n" : "(%s)^n+(%s)^n", a, b);
    }
    else return g_fail("n times\0" "Only: at least one A, or two types and all the same or at least one of each");
    sci_check("n picks, put back each time: the same chances every time");
    sci_ans_text("Probability", t);
    return true;
}
/* N(x)/D(x) = the probability given: x */
static bool bag_find_x(spoly_t N, spoly_t D, double P, int k)
{
    double p, q, ok[4], T;
    int n = 0;
    if(st_bad_p(P)) return st_p_fail("Probability");
    if(!st_ratio(P, &p, &q)) return g_fail("Probability\0" "Type it as a fraction");
    spv_t *E = sp_sum(sp_k(N, q), D, -p);
    g_ln("%s=" SFRAC("%S", "%S"), bag_frac(N, D), p, q);
    sci_line("Cross-multiply: %s=%s", sp_text(sp_k(N, q)), sp_text(sp_k(D, p)));
    int top = 5, low = 0;
    while(top && !E->c[top]) top--;
    if(!top && !E->c[0]) return g_fail("Any x fits\0" "Check the probability");
    int64_t g = sp_gcd(E, 0);
    E = sp_k(E, (E->c[top] < 0 ? -1.0 : 1.0) / (double)g);
    sci_line("%s=0", sp_text(E));
    while(!E->c[low]) low++;
    if(low) {
        for(int i = 0; i < 6; i++) E->c[i] = i + low < 6 ? E->c[i + low] : 0;
        top -= low;
        sci_line("x is not 0, so divide by x: %s=0", sp_text(E));
    }
    if(top == 2) {
        double d = E->c[1] * E->c[1] - 4 * E->c[2] * E->c[0];
        if(d >= 0) {
            double r = sqrt(d), u = (-E->c[1] + r) / (2 * E->c[2]), v = (-E->c[1] - r) / (2 * E->c[2]);
            g_ln("x=" SFRAC("%S\xa7" "\3%S\2", "2" S_X "%S"), -E->c[1], d, E->c[2]);
            g_ln("x=%S or x=%S", u, v);
        }
    }
    for(int x = 1; x <= 5000 && n < 4; x++) {
        bool in = fabs(sp_at(E, x)) < 0.5 && sp_at(&bag.t, x) >= k;
        for(int i = 0; i < bag.n; i++) in &= sp_at(&bag.c[i], x) >= 0;
        if(in) ok[n++] = x;
    }
    if(!n) return g_fail("No whole number x fits\0" "Check the table and the probability");
    sci_line("x counts things: a whole number more than 0 that leaves no type below 0");
    for(int i = 0; i < n; i++) {
        char nm[32];
        st_ans0("x", ok[i]);
        T = sp_at(&bag.t, ok[i]);
        for(int j = 0; j < bag.n; j++) if(bag.c[j].c[1]) { snprintf(nm, sizeof nm, "Number of type %c", 'A' + j); st_ans0(nm, sp_at(&bag.c[j], ok[i])); }
        st_ans0("Total in the bag", T);
    }
    return true;
}
static bool counters(void)
{
    int f = sci_opt('F'), k = sci_opt('K') + 2, wanted = 0;
    bool ratio = sci_opt('M') == 1, rest = false;
    double S = 0, X = 0;
    memset(&bag, 0, sizeof bag);
    bag.back = k == 5 || sci_opt('R') == 1;
    for(int r = 0; r < 5; r++) {
        double a = sci_num(r, 0), b = sci_num(r, 1), w = sci_num(r, 2);
        if(!isnan(w)) { if(w < 0 || !st_whole(w)) return g_fail("Wanted\0" "must be 0, 1, 2 ..."); bag.want[r] = (int)w; wanted += (int)w; }
        if(isnan(a) && isnan(b)) { if(!isnan(w) && w > 0) bag.n = r + 1; continue; }
        if(isnan(a)) a = 0;
        if(isnan(b)) b = 0;
        if(!st_whole(a) || !st_whole(b)) return g_fail("How many\0" "must be whole numbers");
        if(b == 0 && a < 0) return g_fail("How many\0" "can't be negative");
        if(ratio && b) return g_fail("The table is\0" "Choose Numbers for rows with x");
        sp_put(&bag.c[r], sp_lin(a, b));
        bag.n = r + 1;
        S += a; X += b;
        bag.x |= b != 0;
    }
    if(!bag.n || (S == 0 && X == 0)) return g_fail("Not enough values\0" "Fill in how many of each type");
    bool ht = sci_has('T') || sci_has('U');
    double T = sci_has('T') ? sci_v('T') : 0, U = sci_has('U') ? sci_v('U') : 0;
    if(!st_whole(T) || !st_whole(U)) return g_fail("Total in the bag\0" "must be a whole number");
    if(ratio) {
        double g = 0;
        for(int i = 0; i < bag.n; i++) g = (double)st_gcd((int64_t)g, (int64_t)bag.c[i].c[0]);
        if(ht && U) return g_fail("Total in the bag\0" "With a ratio type the total without x");
        if(ht) {
            double part = T / S;
            for(int i = 0; i < bag.n; i++) if(!st_whole(part * bag.c[i].c[0])) return g_fail("This total does not fit\0" "the ratio in whole numbers");
            g_ln("%S parts, so 1 part=" SFRAC("%S", "%S") "=%S", S, T, S, part);
            for(int i = 0; i < bag.n; i++) { g_ln("Type %c: %S" S_X "%S=%S", 'A' + i, bag.c[i].c[0], part, part * bag.c[i].c[0]); bag.c[i].c[0] *= part; }
            S = T;
        }
        else if(!bag.back) {                /* the numbers are not known: x lots of the ratio */
            for(int i = 0; i < bag.n; i++) sp_put(&bag.c[i], sp_lin(0, bag.c[i].c[0] / g));
            X = S / g; S = 0; bag.x = true;
            sci_check("The ratio gives %s, ... of each type; type the total if you know it", sp_text(&bag.c[0]));
        }
        
    }
    else if(ht && (T != S || U != X)) {     /* what the table leaves out is one more type */
        spoly_t left = sp_lin(T - S, U - X);
        if(U == X && T < S) return g_fail("Total in the bag\0" "is less than the table adds up to");
        sp_put(&bag.c[bag.n], left);
        bag.n++;
        bag.x |= left->c[1] != 0;
        rest = true;
        S = T; X = U;
        sci_line("The rest, type %c: %s", 'A' + bag.n - 1, sp_text(left));
    }
    sp_put(&bag.t, sp_lin(S, X));
    if(bag.x) sci_check("x is the letter in your question");
    if(rest) sci_check("The rest (%s) counted as one type, %c", sp_text(&bag.c[bag.n - 1]), 'A' + bag.n - 1);
    if(k == 5) return bag_n_times(f);
    if(!bag.x && !bag.back && S < k) return g_fail("Total in the bag\0" "is less than the number picked");
    if(f == BAG_WANT && wanted != k) return g_fail("Wanted\0" "must add up to the number picked");
    if((f == BAG_FEWER || f == BAG_EVEN) && (bag.x || bag.n < 2)) return g_fail("Find\0" "This one needs types A and B in numbers");
    if(f == BAG_EVEN && bag.n > 2) return g_fail("Total even\0" "Type A: the even numbers, type B: the odd ones");
    if(f == BAG_FEWER && bag.back) return g_fail("Put back each time\0" "With them put back nothing changes");
    if(f == BAG_EACH && bag.n > k) return g_fail("At least one of each\0" "There are more types than picks");
    if(bag.n < 2 && f != BAG_ONE && f != BAG_A) return g_fail("Only one type\0" "Fill in the others, or the total");
    sci_check(bag.back ? "Put back: the same chances each time" : "Not put back: one fewer each time");
    spoly_t d = sp_lin(1, 0);
    for(int j = 0; j < k; j++) { spv_t *b = sp_k(&bag.t, 1); if(!bag.back) b->c[0] -= j; d = sp_mul(d, b); }
    static spv_t D0, N0;
    spoly_t const D = &D0, N = &N0;
    sp_put(&D0, d);
    sp_put(&N0, sp_lin(0, 0));
    if(f == BAG_ONE) {
        int m[1] = { k };
        spoly_t o = sp_sum(&bag.t, &bag.c[0], -1);
        if(!bag.x && !bag.back && o->c[0] < k) { g_ln("There are only %S that are not A, so one A is certain", o->c[0]); st_prob("P(at least one A)", 1); return true; }
        sci_line("At least one A is everything but no A:");
        st_s("P(no A)=");
        spoly_t p = bag_product(m, 1, o);
        st_add("="); st_add(bag_frac(p, D));
        sci_line("%s", st_l);
        sp_put(&N0, sp_sum(D, p, -1));
        sci_line("P(at least one A)=1-%s=%s", bag_frac(p, D), bag_frac(N, D));
    }
    else {
        int m[6] = { 0 }, terms = 0;
        static int const fact[] = { 1, 1, 2, 6, 24 };
        char sum[200] = "";
        for(m[0] = k; ; ) {                 /* every way to share k picks between the types */
            int used = 0;
            for(int i = 0; i < bag.n - 1; i++) used += m[i];
            m[bag.n - 1] = k - used;
            bool can = true;
            if(!bag.x && !bag.back) for(int i = 0; i < bag.n; i++) can &= m[i] <= bag.c[i].c[0];
            for(int i = 0; i < bag.n; i++) if(m[i] && !bag.c[i].c[0] && !bag.c[i].c[1]) can = false;
            if(can && bag_picks(m, k, f)) {
                char l[6];
                int ways = fact[k];
                for(int i = 0; i < bag.n; i++) ways /= fact[m[i]];
                bag_letters(m, l);
                st_s("P("); st_add(l); st_add(")=");
                spoly_t p = bag_product(m, bag.n, bag.c);
                if(terms < 16) {
                    st_add("="); st_add(bag_frac(p, D));
                    sci_line("%s", st_l);
                    if(ways > 1) sci_line("%s in any order: %d orders, %d" S_X "%s=%s", l, ways, ways, bag_frac(p, D), bag_frac(sp_k(p, ways), D));
                }
                p = sp_k(p, ways);
                if(strlen(sum) < 90) snprintf(sum + strlen(sum), sizeof sum - strlen(sum), "%s%s", terms ? "+" : "", bag_frac(p, D));
                else if(strlen(sum) < 160) strcat(sum, "+...");
                terms++;
                sp_put(&N0, sp_sum(N, p, 1));
            }
            int i = bag.n - 2;              /* the next one: a pick moves on to a later type */
            while(i >= 0 && !m[i]) i--;
            if(i < 0) break;
            m[i]--;
            int left = k;
            for(int j = 0; j <= i; j++) left -= m[j];
            for(int j = i + 1; j < bag.n; j++) m[j] = 0;
            if(i + 1 < bag.n - 1) m[i + 1] = left;
        }
        if(!terms) { sci_line("There are not enough of a type for this"); sci_ans_text("Probability", "0 (it can't happen)"); return true; }
        if(terms > 1) sci_line("Add them: P=%s=%s", sum, bag_frac(N, D));
    }
    if(bag.x) {
        double g = (double)sp_gcd(D, sp_gcd(N, 0));
        if(sci_has('P')) return bag_find_x(N, D, sci_v('P'), k);
        spoly_t a = sp_k(N, 1 / g), b = sp_k(D, 1 / g);
        if(g > 1) g_ln("Divide top and bottom by %S: %s", g, bag_frac(a, b));
        char t[160];
        snprintf(t, sizeof t, "(%s)/(%s)", sp_text(a), sp_text(b));
        if(strlen(t) < 34) sci_ans_text("Probability", t);
        else { sci_ans_text("Probability: top", sp_text(a)); sci_ans_text("bottom", sp_text(b)); }
        return true;
    }
    st_prob("Probability", N->c[0] / D->c[0]);
    return true;
}

//--- Two events on a tree ---------------------------------------------------------------------------

static sci_field_t const tree_f[] = {
    { 'S', "The tree has", NULL, NULL, 0, .opts = "Two stages|Three, all the same" },
    { 'A', "P(first happens)", NULL, NULL, SF_GE0 },
    { 'B', "P(second) if it did", NULL, NULL, SF_GE0, .when = 'S', .on = 1 },
    { 'C', "P(second) if not", NULL, NULL, SF_GE0, .ph = "(the same)", .when = 'S', .on = 1 },
    { 'D', "P(both happen)", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'S', .on = 1 },
    { 'E', "P(second) altogether", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'S', .on = 1 },
};
static bool tree(void)
{
    static char const *const nm[] = { "P(first happens)", "P(second) if it did", "P(second) if not", "P(both happen)", "P(second) altogether" };
    double v[5];
    for(int i = 0; i < 5; i++) { v[i] = sci_v((char)('A' + i)); if(!isnan(v[i]) && st_bad_p(v[i])) return st_p_fail(nm[i]); }
    double p = v[0], b = v[1], c = v[2], d = v[3], e = v[4];
    if(sci_opt('S') == 1) {
        if(isnan(p)) return g_fail("Not enough values\0" "Fill in P(first happens)");
        double q = 1 - p;
        sci_check("Three stages with the same chance each time");
        sci_line("P(not)=1-%s=%s", st_p(p), st_p(q));
        sci_line("P(all three)=%s" S_X "%s" S_X "%s=%s", st_p(p), st_p(p), st_p(p), st_p(p * p * p));
        sci_line("P(exactly two)=3" S_X "%s" S_X "%s" S_X "%s=%s (3 orders)", st_p(p), st_p(p), st_p(q), st_p(3 * p * p * q));
        sci_line("P(exactly one)=3" S_X "%s" S_X "%s" S_X "%s=%s (3 orders)", st_p(p), st_p(q), st_p(q), st_p(3 * p * q * q));
        sci_line("P(none)=%s" S_X "%s" S_X "%s=%s", st_p(q), st_p(q), st_p(q), st_p(q * q * q));
        sci_line("P(at least one)=1-P(none)=1-%s=%s", st_p(q * q * q), st_p(1 - q * q * q));
        st_prob("At least one", 1 - q * q * q);
        st_prob("All three", p * p * p);
        st_prob("Exactly two", 3 * p * p * q);
        st_prob("Exactly one", 3 * p * q * q);
        st_prob("None", q * q * q);
        return true;
    }
    bool ind = false;
    for(int go = 0; go < 4; go++) {
        if(isnan(b) && !isnan(d) && p > 0) { b = d / p; g_ln("P(second) if it did=P(both)" "\xb9" "P(first)=" SFRAC("%S", "%S") "=%s", d, p, st_p(b)); st_prob(nm[1], b); }
        if(isnan(p) && !isnan(d) && b > 0) { p = d / b; g_ln("P(first)=P(both)" "\xb9" "P(second if it did)=" SFRAC("%S", "%S") "=%s", d, b, st_p(p)); st_prob(nm[0], p); }
        if(isnan(c) && isnan(e) && !isnan(p) && !isnan(b)) { c = b; ind = true; }
        if(isnan(c) && !isnan(e) && !isnan(p) && !isnan(b) && p < 1) {
            c = (e - p * b) / (1 - p);
            sci_line("P(not first, then second)=%s-%s" S_X "%s=%s", st_p(e), st_p(p), st_p(b), st_p(e - p * b));
            g_ln("P(second) if not=" SFRAC("%S", "%S") "=%s", e - p * b, 1 - p, st_p(c));
            st_prob(nm[2], c);
        }
        if(isnan(b) && !isnan(e) && !isnan(p) && !isnan(c) && p > 0) {
            b = (e - (1 - p) * c) / p;
            sci_line("P(first, then second)=%s-%s" S_X "%s=%s", st_p(e), st_p(1 - p), st_p(c), st_p(e - (1 - p) * c));
            g_ln("P(second) if it did=" SFRAC("%S", "%S") "=%s", e - (1 - p) * c, p, st_p(b));
            st_prob(nm[1], b);
        }
        if(isnan(p) && !isnan(e) && !isnan(b) && !isnan(c) && b != c) {
            p = (e - c) / (b - c);
            sci_line("With P(first)=p: %s" S_X "p+%s" S_X "(1-p)=%s, so p=%s", st_p(b), st_p(c), st_p(e), st_p(p));
            st_prob(nm[0], p);
        }
    }
    if(isnan(p) || isnan(b) || isnan(c)) return g_fail("Not enough values\0" "Fill in the first and the second");
    if(st_bad_p(p) || b < -1e-12 || b > 1 + 1e-12 || c < -1e-12 || c > 1 + 1e-12) return g_fail("These don't go together\0" "A branch would be below 0 or above 1");
    if(!isnan(d) && fabs(p * b - d) > 1e-9) return g_fail("P(both happen)\0" "is not first x second: clear one value");
    if(!isnan(e) && fabs(p * b + (1 - p) * c - e) > 1e-9) return g_fail("P(second) altogether\0" "does not fit the others: clear one value");
    if(ind) sci_check("The second has the same chance both times: independent");
    double q = 1 - p, s[4] = { p * b, p * (1 - b), q * c, q * (1 - c) };
    sci_line("Branches: each pair adds to 1");
    sci_line("First: %s and 1-%s=%s", st_p(p), st_p(p), st_p(q));
    sci_line("Second, if it did: %s and %s; if not: %s and %s", st_p(b), st_p(1 - b), st_p(c), st_p(1 - c));
    sci_line("Along the branches multiply:");
    sci_line("P(both)=%s" S_X "%s=%s", st_p(p), st_p(b), st_p(s[0]));
    sci_line("P(first only)=%s" S_X "%s=%s", st_p(p), st_p(1 - b), st_p(s[1]));
    sci_line("P(second only)=%s" S_X "%s=%s", st_p(q), st_p(c), st_p(s[2]));
    sci_line("P(neither)=%s" S_X "%s=%s", st_p(q), st_p(1 - c), st_p(s[3]));
    sci_line("P(at least one)=1-P(neither)=1-%s=%s", st_p(s[3]), st_p(1 - s[3]));
    sci_line("P(exactly one)=%s+%s=%s", st_p(s[1]), st_p(s[2]), st_p(s[1] + s[2]));
    double w = s[0] + s[2];
    if(!ind) sci_line("P(second)=%s+%s=%s", st_p(s[0]), st_p(s[2]), st_p(w));
    st_prob("Both", s[0]);
    st_prob("At least one", 1 - s[3]);
    st_prob("Exactly one", s[1] + s[2]);
    st_prob("First only", s[1]);
    st_prob("Second only", s[2]);
    st_prob("Neither", s[3]);
    if(!ind) {
        if(isnan(e)) st_prob("Second altogether", w);
        if(w > 0) {
            g_ln("P(first, given second)=" SFRAC("P(both)", "P(second)") "=" SFRAC("%S", "%S") "=%s", s[0], w, st_p(s[0] / w));
            st_prob("First, given second", s[0] / w);
        }
    }
    return true;
}

//--- Probabilities that add up to 1 --------------------------------------------------------------------

static sci_grid_t const one_g = { 8, 2, { "Probability", "+ x lots" }, "nn" };
static sci_field_t const one_f[] = {
    { 'N', "Number of times", NULL, NULL, SF_POS, .ph = "(not asked)" },
    { 'K', "How many in row 1", NULL, NULL, SF_POS, .ph = "(not given)" },
};
static bool sum_one(void)
{
    double a[9], b[9], S = 0, X = 0, x = 0;
    int n = 0;
    st_s("");
    for(int r = 0; r < 8; r++) {
        double p = sci_num(r, 0), q = sci_num(r, 1);
        if(isnan(p) && isnan(q)) continue;
        a[n] = isnan(p) ? 0 : p;
        b[n] = isnan(q) ? 0 : q;
        if(!b[n] && st_bad_p(a[n])) return st_p_fail("Probability");
        if(n && (b[n] ? b[n] > 0 : a[n] >= 0)) st_add("+");         /* (the sign of what is written first) */
        if(b[n]) { if(b[n] != 1) st_add(b[n] == -1 ? "-" : st_p(b[n])); st_add("x"); if(a[n]) { if(a[n] > 0) st_add("+"); st_add(st_p(a[n])); } }
        else st_add(st_p(a[n]));
        S += a[n]; X += b[n];
        n++;
    }
    if(!n) return g_fail("Not enough values\0" "Fill in the table's probabilities");
    char nm[40];
    if(X == 0) {
        g_ln("%s=%S", st_l, S);
        if(S > 1 + 1e-9) {
            sci_ans_text("They add up to", st_n(S));
            sci_check("There is a mistake: probabilities must add up to 1, these add up to %s", st_n(S));
            return true;
        }
        if(S > 1 - 1e-9) { if(!sci_has('N') && !sci_has('K')) sci_ans_text("They add up to", "1"); }
        else {
            g_ln("The one left=1-%S=%S", S, 1 - S);
            sci_check("The table is short of 1: the rest is one more outcome");
            a[n] = 1 - S; b[n] = 0; n++;
        }
    }
    else {
        x = (1 - S) / X;
        sci_line("All of them add up to 1: %s=1", st_l);
        char const *xs = X == 1 ? "" : X == -1 ? "-" : st_n(X);
        if(S) g_ln("%sx%s%S=1", xs, S < 0 ? "" : "+", S); else sci_line("%sx=1", xs);
        if(X == 1) g_ln("x=1%s%S=%s", S < 0 ? "+" : "-", fabs(S), st_p(x)); else g_ln("x=" SFRAC("%S", "%S") "=%s", 1 - S, X, st_p(x));
        for(int i = 0; i < n; i++) if(a[i] + b[i] * x < -1e-9 || a[i] + b[i] * x > 1 + 1e-9) return g_fail("x does not fit\0" "A probability would be below 0 or above 1");
        st_prob("x", x);
    }
    double N = NAN;
    if(sci_has('K')) {
        double p1 = a[0] + b[0] * x, K = sci_v('K');
        if(p1 <= 0) return g_fail("How many in row 1\0" "Row 1 has the probability 0");
        N = K / p1;
        g_ln("Total=" SFRAC("%S", "%s") "=%S", K, st_p(p1), N);
        if(sci_has('N') && fabs(N - sci_v('N')) > 1e-6 * N) return g_fail("Number of times\0" "does not fit the number in row 1");
        st_ans0("Total", N);
    }
    else if(sci_has('N')) N = sci_v('N');
    for(int i = 0; i < n; i++) {
        double p = a[i] + b[i] * x;
        if(b[i]) sci_line("Row %d: %s", i + 1, st_p(p));
        bool left = !X && S < 1 - 1e-9 && i == n - 1;
        if(b[i] || left) { snprintf(nm, sizeof nm, left ? "P(the one left)" : "P(row %d)", i + 1); st_prob(nm, p); }
        if(!isnan(N)) {
            g_ln("%s: %s" S_X "%S=%S", left ? "The one left" : "Number expected", st_p(p), N, p * N);
            snprintf(nm, sizeof nm, left ? "Number, the one left" : "Number, row %d", i + 1);
            if(!sci_has('K') || i) st_ans0(nm, p * N);
        }
    }
    return true;
}

//--- Relative frequency --------------------------------------------------------------------------------

static sci_field_t const rel_f[] = {
    { 'F', "Times it happened", NULL, NULL, SF_GE0 },
    { 'T', "Out of (trials)", NULL, NULL, SF_POS },
    { 'R', "Or its probability", NULL, NULL, SF_GE0, .ph = "(rel. frequency)" },
    { 'N', "Next time: trials", NULL, NULL, SF_POS, .ph = "(not asked)" },
    { 'P', "Of these, before: times", NULL, NULL, SF_GE0 | SF_WHOLE, .ph = "(not asked)" },
    { 'Q', "Before: trials", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not asked)" },
    { 'C', "Times in a row", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not asked)" },
    { 'S', "If fair: 1 out of", NULL, NULL, SF_POS, .ph = "(a dice: 6)" },
};
static bool rel_freq(void)
{
    g_get("FTRN");
    bool f = !isnan(gv['F']), t = !isnan(gv['T']), r = !isnan(gv['R']);
    if(r && st_bad_p(gv['R'])) return st_p_fail("Probability");
    if(f && t && r) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    if(f && t) {
        if(gv['F'] > gv['T']) return g_fail("Times it happened\0" "is more than the number of trials");
        g_let("R=F/T");
        g_ln("Relative frequency=" SFRAC("times it happened", "trials") "=" SFRAC("%[F]", "%[T]") "=%[R]");
        st_prob("Relative frequency", gv['R']);
    }
    else if(f && r) {
        if(!gv['R']) return g_fail("Probability\0" "must be more than 0");
        g_let("T=F/R");
        g_ln("Trials=" SFRAC("%[F]", "%<R>") "=%[T]");
        st_a("Number of trials", "T");
    }
    else if(t && r) {
        g_let("F=R*T");
        g_ln("Times it happened=%<R>" S_X "%[T]=%[F]");
        g_ln("Times it did not=%[T]-%[F]=%[T-F]   or   (1-%<R>)" S_X "%[T]");
        st_a("Times it happens", "F");
        st_a("Times it does not", "T-F");
        if(!st_whole(gv['F'])) sci_check("%s is not a whole number: as a count from %s trials it is impossible", st_n(gv['F']), st_n(gv['T']));
    }
    else if(!r) return g_fail("Not enough values\0" "Fill in two of the first three");
    double F_ = gv['F'], T = gv['T'], R = gv['R'];
    if(t && st_whole(F_) && st_whole(T)) n_ratio_ans("Happened : did not", (double[]){ F_, T - F_ }, 2);
    if(sci_has('P') || sci_has('Q')) {      /* 300 spins in all, the first 250 are known: the others */
        gv['o'] = sci_v('P');
        gv['q'] = sci_v('Q');
        g_let("a=F-o;b=T-q-a");
        double a = gv['a'], b = gv['b'];
        if(g_un("oq")) return g_fail("Not enough values\0" "Before: the times and the trials");
        if(!t) return g_fail("Not enough values\0" "Fill in the number of trials in all");
        if(a < -1e-9 || b < -1e-9 || gv['o'] > gv['q']) return g_fail("Check the values:\0" "Before is more than the whole");
        g_ln("After that: %[F]-%[o]=%[a] times in %[T]-%[q]=%[T-q] trials");
        g_ln("It did not: %[T-q]-%[a]=%[b] times");
        st_a("Times after that", "a");
        if(st_whole(a) && st_whole(b)) n_ratio_ans("After that, ratio", (double[]){ a, b }, 2);
    }
    if(!isnan(gv['N'])) {
        g_ln("Expected=probability" S_X "trials=%<R>" S_X "%[N]=%[R*N]");
        st_a("Expected next time", "R*N");
        st_a("Expected not to", "N-R*N");
    }
    else if(!t && !sci_has('C') && !sci_has('S')) return g_fail("Not enough values\0" "Fill in the number of trials");
    if(sci_has('C')) {
        int c = (int)sci_v('C');
        if(c > 50) return g_fail("Times in a row\0" "must be 50 or less");
        sci_line("%d in a row: " SPOW("(%s)", "%d") "=%s", c, st_p(R), c, st_p(pow(R, c)));
        st_prob("P(every time)", pow(R, c));
    }
    if(sci_has('S')) {
        gv['S'] = sci_v('S');
        g_let("q=1/S");
        double q = gv['q'];
        if(gv['S'] < 1) return g_fail("If fair: 1 out of\0" "must be 1 or more");
        g_ln("If it is fair the probability is " SFRAC("1", "%[S]") "=%[q]");
        char const *w = fabs(R - q) < 1e-12 ? "is the same as" : R > q ? "is greater than" : "is less than";
        g_ln("%[R] %s %[q]", w);
        if(t) g_ln("Expected if fair: %[T]" S_X SFRAC("1", "%[S]") "=%[T/S], it was %[F]");
        st_prob("Theoretical, if fair", q);
        sci_check("The relative frequency %s the theoretical probability", w);
    }
    if(f && t) sci_line("More trials give a better, more reliable estimate: use the results with the most trials.");
    return true;
}

//--- Groups inside groups: a solver that writes each step ------------------------------------------------------

/* up to 16 unknown parts; each rule: some of them (bits of set) add up to v */
#define PT_RULES 24
static struct { uint32_t set; double v; char name[30]; } pt_r[PT_RULES];
static int pt_nr, pt_n;
static double pt_v[16];
static char const *(*pt_name)(int);
static void pt_start(int n, char const *(*name)(int)) { pt_n = n; pt_nr = 0; pt_name = name; for(int i = 0; i < 16; i++) pt_v[i] = NAN; }
static void pt_rule(uint32_t set, double v, char const *name)
{
    if(isnan(v) || pt_nr == PT_RULES) return;
    pt_r[pt_nr].set = set;
    pt_r[pt_nr].v = v;
    snprintf(pt_r[pt_nr++].name, sizeof pt_r[0].name, "%s", name);
}
static int pt_open(uint32_t set) { int n = 0; for(int i = 0; i < pt_n; i++) n += (set >> i & 1) && isnan(pt_v[i]); return n; }
/* the one unknown of set is v less the known ones; w: taken off first (NAN none) */
static void pt_find(uint32_t set, double v, double w)
{
    int at = 0, terms = 0;
    double s = v;
    char t[24];
    for(int i = 0; i < pt_n; i++) if((set >> i & 1) && isnan(pt_v[i])) at = i;
    st_s(pt_name(at)); st_add(": "); st_add(st_n(v));
    if(!isnan(w)) { snprintf(t, sizeof t, "-%s", st_n(w)); st_add(t); s -= w; terms++; }
    for(int i = 0; i < pt_n; i++) if((set >> i & 1) && !isnan(pt_v[i])) { if(pt_v[i]) { snprintf(t, sizeof t, "-%s", st_n(pt_v[i])); st_add(t); terms++; } s -= pt_v[i]; }
    if(fabs(s) < 1e-9) s = 0;
    if(terms) { st_add("="); st_add(st_n(s)); }
    sci_line("%s", st_l);
    pt_v[at] = s;
}
static bool pt_step(void)
{
    for(int i = 0; i < pt_nr; i++) if(pt_open(pt_r[i].set) == 1) { pt_find(pt_r[i].set, pt_r[i].v, NAN); return true; }
    for(int i = 0; i < pt_nr; i++) for(int j = 0; j < pt_nr; j++)
        if(i != j && !(pt_r[j].set & ~pt_r[i].set) && pt_open(pt_r[i].set & ~pt_r[j].set) == 1) { pt_find(pt_r[i].set & ~pt_r[j].set, pt_r[i].v, pt_r[j].v); return true; }
    return false;
}
/* what no single step finds: all the rules at once */
static bool pt_all(void)
{
    static double m[PT_RULES][17];
    int row = 0, piv[16];
    bool any = false;
    for(int r = 0; r < pt_nr; r++) {
        for(int c = 0; c < 17; c++) m[r][c] = 0;
        m[r][16] = pt_r[r].v;
        for(int c = 0; c < pt_n; c++) if(pt_r[r].set >> c & 1) { if(isnan(pt_v[c])) m[r][c] = 1; else m[r][16] -= pt_v[c]; }
    }
    for(int c = 0; c < pt_n; c++) {
        piv[c] = -1;
        int b = row;
        for(int r = row; r < pt_nr; r++) if(fabs(m[r][c]) > fabs(m[b][c])) b = r;
        if(row == pt_nr || fabs(m[b][c]) < 1e-9) continue;
        for(int k = 0; k < 17; k++) { double t = m[b][k]; m[b][k] = m[row][k]; m[row][k] = t; }
        for(int r = 0; r < pt_nr; r++) if(r != row && m[r][c]) { double q = m[r][c] / m[row][c]; for(int k = 0; k < 17; k++) m[r][k] -= q * m[row][k]; }
        piv[c] = row++;
    }
    for(int c = 0; c < pt_n; c++) {
        if(piv[c] < 0 || !isnan(pt_v[c])) continue;
        bool alone = true;
        for(int k = 0; k < pt_n; k++) if(k != c && fabs(m[piv[c]][k]) > 1e-9) alone = false;
        if(!alone) continue;
        double v = m[piv[c]][16] / m[piv[c]][c];
        if(!any) sci_line("Call one part x, write the others with it and add them all up:");
        any = true;
        pt_v[c] = fabs(v) < 1e-9 ? 0 : v;
        g_ln("%s=%S", pt_name(c), pt_v[c]);
        break;                              /* (the rest again in single steps) */
    }
    return any;
}
/* false: they don't go together (sci_fail said so) */
static bool pt_solve(void)
{
    while(pt_step() || pt_all()) { }
    for(int i = 0; i < pt_nr; i++) {
        double s = 0;
        if(pt_open(pt_r[i].set)) continue;
        for(int c = 0; c < pt_n; c++) if(pt_r[i].set >> c & 1) s += pt_v[c];
        if(fabs(s - pt_r[i].v) > 1e-7 * (fabs(s) + 1)) return sci_fail("These don't go together", pt_r[i].name);
    }
    for(int c = 0; c < pt_n; c++) if(pt_v[c] < 0) return g_fail("These don't go together\0" "A part would be less than 0");
    return true;
}

//--- Venn diagram -------------------------------------------------------------------------------------------

/* the parts: bit 0 in A, bit 1 in B, bit 2 in C; the events as sets of parts */
#define VA 0xaa
#define VB 0xcc
#define VC 0xf0
static sci_field_t const venn_f[] = {
    { 'Z', "Circles", NULL, NULL, 0, .opts = "Two (A, B)|Three (A, B, C)" },
    { 'T', "Everyone (total)", NULL, NULL, SF_POS, .ph = "(not given)" },
    { 'N', "In no circle", NULL, NULL, SF_GE0, .ph = "(not given)" },
    { 'A', "In A (whole circle)", NULL, NULL, SF_GE0, .ph = "(not given)" },
    { 'B', "In B (whole circle)", NULL, NULL, SF_GE0, .ph = "(not given)" },
    { 'C', "In C (whole circle)", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'D', "In both A and B", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 1 },
    { 'G', "In all three", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'd', "A and B, not C", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'e', "A and C, not B", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'f', "B and C, not A", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'H', "A and B (C or not)", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'E', "A and C (B or not)", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'F', "B and C (A or not)", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'a', "Only A", NULL, NULL, SF_GE0, .ph = "(not given)" },
    { 'b', "Only B", NULL, NULL, SF_GE0, .ph = "(not given)" },
    { 'c', "Only C", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 2 },
    { 'U', "In A or B or both", NULL, NULL, SF_GE0, .ph = "(not given)", .when = 'Z', .on = 1 },
    { 'P', "Probability of", NULL, NULL, 0, .opts = "(not asked)|A|B|A and B|A or B|Not A|Not B|Only A|Only B|Exactly one|Neither", .when = 'Z', .on = 1 },
    { 'Q', "given that", NULL, NULL, 0, .opts = "(anyone)|In A|In B|In A or B|Not in A|Not in B|In exactly one", .when = 'Z', .on = 1 },
    { 'p', "Probability of", NULL, NULL, 0, .opts = "(not asked)|A|B|C|A and B|A and C|B and C|All three|A or B|A or C|B or C|A or B or C|Not A|Not B|Not C|Exactly one|Exactly two|At least two|None", .when = 'Z', .on = 2 },
    { 'q', "given that", NULL, NULL, 0, .opts = "(anyone)|In A|In B|In C|In A or B|In A or C|In B or C|In at least one|In at least two|Not in A|Not in B|Not in C", .when = 'Z', .on = 2 },
};
static bool venn3;
static char const *venn_name(int i)
{
    static char const *const two[] = { "Neither", "Only A", "Only B", "Both A and B" };
    static char const *const three[] = { "None", "Only A", "Only B", "A and B, not C", "Only C", "A and C, not B", "B and C, not A", "All three" };
    return venn3 ? three[i] : two[i];
}
static bool venn(void)
{
    static uint8_t const p2[] = { 0, VA, VB, VA & VB, VA | VB, 0xff & ~VA, 0xff & ~VB, 2, 4, 6, 1 };
    static uint8_t const g2[] = { 15, VA, VB, VA | VB, 0xff & ~VA, 0xff & ~VB, 6 };
    static uint8_t const p3[] = { 0, VA, VB, VC, VA & VB, VA & VC, VB & VC, 0x80, VA | VB, VA | VC, VB | VC, 0xfe, 0xff & ~VA, 0xff & ~VB, 0xff & ~VC, 0x16, 0x68, 0xe8, 1 };
    static uint8_t const g3[] = { 0xff, VA, VB, VC, VA | VB, VA | VC, VB | VC, 0xfe, 0xe8, 0xff & ~VA, 0xff & ~VB, 0xff & ~VC };
    venn3 = sci_opt('Z') == 1;
    int n = venn3 ? 8 : 4;
    uint32_t all = venn3 ? 0xff : 15;
    pt_start(n, venn_name);
    pt_rule(1, sci_v('N'), "In no circle");
    pt_rule(2, sci_v('a'), "Only A");
    pt_rule(4, sci_v('b'), "Only B");
    if(venn3) {
        pt_rule(16, sci_v('c'), "Only C");
        pt_rule(128, sci_v('G'), "In all three");
        pt_rule(8, sci_v('d'), "A and B, not C");
        pt_rule(32, sci_v('e'), "A and C, not B");
        pt_rule(64, sci_v('f'), "B and C, not A");
        pt_rule(VA & VB, sci_v('H'), "A and B (C or not)");
        pt_rule(VA & VC, sci_v('E'), "A and C (B or not)");
        pt_rule(VB & VC, sci_v('F'), "B and C (A or not)");
        pt_rule(VC, sci_v('C'), "In C");
    }
    else { pt_rule(8, sci_v('D'), "In both A and B"); pt_rule(14, sci_v('U'), "In A or B or both"); }
    pt_rule(VA & all, sci_v('A'), "In A");
    pt_rule(VB & all, sci_v('B'), "In B");
    pt_rule(all, sci_v('T'), "Everyone");
    if(!pt_nr) return g_fail("Not enough values\0" "Fill in what the question gives");
    double in = sci_v('T') - sci_v('N'), one = sci_v('A') + sci_v('B') + sci_v('C'), two = sci_v('H') + sci_v('E') + sci_v('F');
    if(venn3 && !isnan(in + one + two) && isnan(sci_v('G'))) {        /* the middle, when only whole overlaps are given */
        g_ln("In the circles: %S-%S=%S", sci_v('T'), sci_v('N'), in);
        g_ln("A+B+C counts the overlaps twice, so take them off: %S-%S=%S", one, two, one - two);
        g_ln("That leaves out the middle: all three=%S-%S=%S", in, one - two, in - one + two);
        pt_rule(128, in - one + two, "In all three");
    }
    if(!pt_solve()) return false;
    int open = pt_open(all & ~1u);
    if(open) {
        char t[64] = "Still open: ";
        for(int i = 1; i < n; i++) if(isnan(pt_v[i]) && strlen(t) + strlen(venn_name(i)) < 58) { if(t[12]) strcat(t, ", "); strcat(t, venn_name(i)); }
        return sci_fail(t, "Fill in one more number (0 counts too)");
    }
    double T = 0;
    if(isnan(pt_v[0])) { pt_v[0] = 0; sci_check("Nobody outside the circles: type it if there are some"); }
    for(int i = 0; i < n; i++) T += pt_v[i];
    int e = sci_opt(venn3 ? 'p' : 'P'), g = sci_opt(venn3 ? 'q' : 'Q');
    if(e) {
        static char const *const ev2[] = { "", "A", "B", "A and B", "A or B", "not A", "not B", "only A", "only B", "exactly one", "neither" };
        static char const *const gv2[] = { "", "A", "B", "A or B", "not A", "not B", "exactly one" };
        static char const *const ev3[] = { "", "A", "B", "C", "A and B", "A and C", "B and C", "all three", "A or B", "A or C", "B or C", "A or B or C", "not A", "not B", "not C", "exactly one", "exactly two", "at least two", "none" };
        static char const *const gv3[] = { "", "A", "B", "C", "A or B", "A or C", "B or C", "at least one", "at least two", "not A", "not B", "not C" };
        uint8_t E = venn3 ? p3[e] : p2[e], G = venn3 ? g3[g] : g2[g];
        double num = 0, den = 0;
        for(int i = 0; i < n; i++) if(G >> i & 1) { den += pt_v[i]; if(E >> i & 1) num += pt_v[i]; }
        char nm[44];
        if(!den) return g_fail("given that\0" "There is nobody in that group");
        st_s("Those that count: ");
        bool first = true;
        int terms = 0;
        for(int i = 0; i < n; i++) terms += (E & G) >> i & 1;
        for(int i = 0; i < n; i++) if((E & G) >> i & 1) { if(!first) st_add("+"); st_add(st_n(pt_v[i])); first = false; }
        if(first) st_add("none");
        if(terms > 1) { st_add("="); st_add(st_n(num)); }
        if(g) g_ln("Given that: only the %S in %s count, so divide by %S", den, venn3 ? gv3[g] : gv2[g], den);
        sci_line("%s", st_l);
        if(g) snprintf(nm, sizeof nm, "P(%s, given %s)", venn3 ? ev3[e] : ev2[e], venn3 ? gv3[g] : gv2[g]);
        else snprintf(nm, sizeof nm, "P(%s)", venn3 ? ev3[e] : ev2[e]);
        g_ln("%s=" SFRAC("%S", "%S"), nm, num, den);
        st_prob(nm, num / den);
    }
    for(int i = n - 1; i >= 0; i--) st_ans0(venn_name(i), pt_v[i]);
    if(!sci_has('T')) st_ans0("Everyone", T);
    if(!venn3 && T > 0) {
        double a = pt_v[1] + pt_v[3], b = pt_v[2] + pt_v[3];
        bool ind = fabs(a * b - pt_v[3] * T) < 1e-9 * (a * b + 1e-9);
        g_ln("Independent? P(A)" S_X "P(B)=" SFRAC("%S", "%S") S_X SFRAC("%S", "%S") "=%S, P(A and B)=" SFRAC("%S", "%S") "=%S: %s", a, T, b, T, a * b / T / T, pt_v[3], T, pt_v[3] / T, ind ? "equal, so A and B are independent" : "not equal, so they are not independent");
    }
    return true;
}
static void st_oval(double x, double y, double a, double b)
{
    double px = x + a, py = y;
    for(int i = 1; i <= 48; i++) { double t = i * 0.1308996939, qx = x + a * cos(t), qy = y + b * sin(t); sci_plot(px, py, qx, qy, 0x001f); px = qx; py = qy; }
}
static void venn_graph(void)
{
    static float const at2[4][2] = { { -14, 10 }, { 28, 45 }, { 68, 45 }, { 48, 45 } };
    static float const at3[8][2] = { { -14, 10 }, { 24, 68 }, { 70, 68 }, { 47, 73 }, { 47, 18 }, { 32, 41 }, { 62, 41 }, { 47, 52 } };
    sci_axes(0, 100, 0, 100, NULL, NULL);
    sci_plot(-18, 0, 100, 0, 0); sci_plot(-18, 100, 100, 100, 0); sci_plot(-18, 0, -18, 100, 0); sci_plot(100, 0, 100, 100, 0);
    if(venn3) {
        st_oval(38, 63, 19, 34); st_oval(62, 63, 19, 34); st_oval(50, 35, 19, 34);
        sci_note_at(12, 88, "A"); sci_note_at(82, 88, "B"); sci_note_at(70, 14, "C");
    }
    else {
        st_oval(38, 47, 23, 41); st_oval(62, 47, 23, 41);
        sci_note_at(12, 88, "A"); sci_note_at(82, 88, "B");
    }
    for(int i = 0; i < pt_n; i++) sci_note_at(venn3 ? at3[i][0] : at2[i][0], venn3 ? at3[i][1] : at2[i][1], st_n(pt_v[i]));
}

//--- Two-way table ---------------------------------------------------------------------------------------------

static char const *const two_n[] = { "Row 1", "Row 2", "Row 3", "Total" };
static sci_grid_t const two_g = { 4, 4, { "Col. 1", "Col. 2", "Col. 3", "Total" }, "xxxx", .names = two_n };
static sci_field_t const two_f[] = {
    { 'R', "Rows", NULL, NULL, 0, .opts = "2 and a total|3 and a total" },
    { 'C', "Columns", NULL, NULL, 0, .opts = "2 and a total|3 and a total" },
    { 'P', "Probability of", NULL, NULL, 0, .opts = "(not asked)|Column 1|Column 2|Column 3|Row 1|Row 2|Row 3" },
    { 'Q', "given that", NULL, NULL, 0, .opts = "(anyone)|Column 1|Column 2|Column 3|Row 1|Row 2|Row 3" },
};
static char const *two_name(int i)
{
    static char t[2][32];
    static int k;
    int r = i / 4, c = i % 4;
    k ^= 1;
    if(r == 3 && c == 3) return "Total of all";
    if(r == 3) snprintf(t[k], sizeof t[0], "Column %d total", c + 1);
    else if(c == 3) snprintf(t[k], sizeof t[0], "Row %d total", r + 1);
    else snprintf(t[k], sizeof t[0], "Row %d, column %d", r + 1, c + 1);
    return t[k];
}
static bool two_way(void)
{
    bool r3 = sci_opt('R') == 1, c3 = sci_opt('C') == 1, blank[16];
    int n = 0;
    uint32_t use = 0;
    double v[16];
    for(int i = 0; i < 16; i++) {
        bool in = (i / 4 != 2 || r3) && (i % 4 != 2 || c3);
        v[i] = sci_num(i / 4, i % 4);
        if(!in && !isnan(v[i])) return sci_fail(i / 4 == 2 && !r3 ? "Row 3 is filled in" : "Column 3 is filled in", "Say 3 below, or clear it");
        if(in) use |= 1u << i;
        if(!isnan(v[i])) { n++; if(v[i] < 0) return sci_fail(two_name(i), "can't be negative"); }
        blank[i] = in && isnan(v[i]);
    }
    if(!n) return g_fail("Not enough values\0" "Fill in what the table gives");
    /* the parts are the inside cells; a total is a rule */
    pt_start(16, two_name);
    uint32_t in = use & 0x0777;
    for(int i = 0; i < 16; i++) {
        uint32_t row = i / 4 == 3 ? 0x0777 : 7u << i / 4 * 4, cl = i % 4 == 3 ? 0x0777 : 0x0111u << i % 4;
        if(!isnan(v[i])) pt_rule(row & cl & in, v[i], two_name(i));
    }
    if(!pt_solve()) return false;
    double t[16];
    for(int i = 0; i < 16; i++) {
        uint32_t set = (i / 4 == 3 ? 0x0777 : 7u << i / 4 * 4) & (i % 4 == 3 ? 0x0777 : 0x0111u << i % 4) & in;
        t[i] = 0;
        for(int c = 0; c < 16; c++) if(set >> c & 1) t[i] += pt_v[c];
    }
    int e = sci_opt('P'), g = sci_opt('Q');
    uint32_t const set[] = { in, 0x0111 & in, 0x0222 & in, 0x0444 & in, 0x0007 & in, 0x0070 & in, 0x0700 & in };
    static char const *const nm[] = { "", "column 1", "column 2", "column 3", "row 1", "row 2", "row 3" };
    if(e) {
        double num = 0, den = 0;
        char s[44];
        for(int c = 0; c < 16; c++) { if(set[g] >> c & 1) den += pt_v[c]; if((set[g] & set[e]) >> c & 1) num += pt_v[c]; }
        if(isnan(num) || isnan(den)) return g_fail("Not enough values\0" "The numbers for this are still open");
        if(!den || !set[e]) return g_fail("Probability of\0" "That row or column is empty");
        if(g) { g_ln("Given that: only %s counts, so divide by its total %S", nm[g], den); snprintf(s, sizeof s, "P(%s, given %s)", nm[e], nm[g]); }
        else snprintf(s, sizeof s, "P(%s)", nm[e]);
        g_ln("%s=" SFRAC("%S", "%S"), s, num, den);
        st_prob(s, num / den);
    }
    n = 0;
    for(int i = 0; i < 16; i++) if(blank[i] && !isnan(t[i])) { st_ans0(two_name(i), t[i]); n++; }
    int left = 0;
    for(int i = 0; i < 16; i++) left += blank[i] && isnan(t[i]);
    if(left) { if(!n && !e) return g_fail("Not enough values\0" "Fill in one more number"); sci_check("%d cells are still open: one more number is needed", left); }
    else if(!n && !e) return g_fail("The table is full\0" "Choose the probability asked for");
    return true;
}

//--- All the pairs: two sets of cards, dice, a spinner ------------------------------------------------------------

static sci_grid_t const pair_g = { 9, 2, { "Set 1", "Set 2" }, "xx", .down = 1 };
static sci_field_t const pair_f[] = {
    { 'H', "Pick", NULL, NULL, 0, .opts = "One from each set|Two from set 1|Two, put back|Any number, set 1" },
    { 'O', "Then", NULL, NULL, 0, .opts = "Add|Multiply|Bigger minus smaller|Just the pair" },
    { 'C', "Result is", NULL, NULL, 0, .opts = "Exactly|More than|At least|Less than|At most|Even|Odd|The same|Different" },
    { 'V', "Number", NULL, NULL, 0, .when = 'C', .on = 31 },
    { 'N', "Games played", NULL, NULL, SF_POS, .ph = "(not asked)" },
};
static bool pairs(void)
{
    double a[2][9];
    int n[2] = { 0, 0 }, how = sci_opt('H'), op = sci_opt('O'), c = sci_opt('C'), win = 0, all = 0, shown_ = 0;
    static char const *const is[] = { "exactly", "more than", "at least", "less than", "at most", "even", "odd", "the same", "different" };
    for(int s = 0; s < 2; s++) for(int r = 0; r < 9; r++) if(!isnan(sci_num(r, s))) a[s][n[s]++] = sci_num(r, s);
    if(!n[0]) return g_fail("Not enough values\0" "Fill in the numbers of set 1");
    if(!how && !n[1]) return g_fail("Set 2 is empty\0" "Fill it in, or pick two from set 1");
    if(how && n[1]) return g_fail("Set 2 is filled in\0" "Clear it to pick two from set 1");
    if(how == 1 && n[0] < 2) return g_fail("Set 1\0" "needs two numbers or more");
    double V = sci_v('V');
    if(c < 5 && isnan(V)) return g_fail("Not enough values\0" "Fill in the number");
    if(op == 3 && c < 7) return g_fail("Just the pair\0" "goes with The same or Different");
    if(how == 3) {                          /* one by one until they make V: a total is passed once only */
        double P = 0;
        if(op || c) return g_fail("Any number\0" "goes with Add and Exactly");
        for(int k = 1; k <= n[0]; k++) {
            int in = 0, of = 0;
            for(int m = 1; m < 1 << n[0]; m++) if(__builtin_popcount(m) == k) {
                double s = 0;
                for(int i = 0; i < n[0]; i++) { if(a[0][i] <= 0) return g_fail("Set 1\0" "must be more than 0"); if(m >> i & 1) s += a[0][i]; }
                of++;
                in += fabs(s - V) < 1e-9;
            }
            if(in) { g_ln("%d picked, not put back: " SFRAC("%d", "%d") " make %S", k, in, of, V); P += (double)in / of; }
        }
        sci_line("Add them");
        st_prob("Probability", P);
        if(sci_has('N')) st_ans0("Expected number", P * sci_v('N'));
        return true;
    }
    if(how == 1 && !op && !c && n[0] > 2) sci_check("!Two are picked. If more may be, choose Any number");
    double const *u = a[0], *w = how ? a[0] : a[1];
    int nu = n[0], nw = how ? n[0] : n[1];
    char l[150] = "", t[32];
    static int const max = 24;
    for(int i = 0; i < nu; i++) for(int j = how == 1 ? i + 1 : 0; j < nw; j++) {
        double r = op == 0 ? u[i] + w[j] : op == 1 ? u[i] * w[j] : fabs(u[i] - w[j]);
        bool eq = fabs(r - V) < 1e-9, par = st_whole(r);
        if((c == 5 || c == 6) && !par) return g_fail("Even or odd\0" "Only whole numbers are even or odd");
        bool ok = c == 0 ? eq : c == 1 ? r > V && !eq : c == 2 ? r > V || eq : c == 3 ? r < V && !eq : c == 4 ? r < V || eq
            : c == 5 ? fmod(fabs(round(r)), 2) == 0 : c == 6 ? fmod(fabs(round(r)), 2) == 1 : c == 7 ? u[i] == w[j] : u[i] != w[j];
        all++;
        if(!ok) continue;
        win++;
        if(shown_++ >= max) continue;
        snprintf(t, sizeof t, "(%s, %s) ", st_n(u[i]), st_n(w[j]));
        if(strlen(l) + strlen(t) > 60) { sci_line("%s", l); l[0] = 0; }
        strcat(l, t);
    }
    if(how == 1) sci_check("The first card is not put back; each pair counted once");
    if(how == 2) sci_check("The first is put back; (1, 2) and (2, 1) are two outcomes");
    if(how == 1) sci_line("Pairs from %d: " SFRAC("%d" S_X "%d", "2") "=%d", nu, nu, nu - 1, all);
    else sci_line("Outcomes: %d" S_X "%d=%d", nu, nw, all);
    if(l[0]) sci_line("%s", l);
    if(shown_ > max) sci_line("and %d more", shown_ - max);
    if(c < 5) g_ln("The result is %s %S: %d of them", is[c], V, win); else sci_line("The result is %s: %d of them", is[c], win);
    sci_line("Probability=" SFRAC("%d", "%d"), win, all);
    double p = (double)win / all;
    st_prob("Probability", p);
    st_ans0("Ways that count", win);
    st_ans0("Ways in all", all);
    if(sci_has('N')) {
        double N = sci_v('N');
        g_ln("Expected: " SFRAC("%d", "%d") S_X "%S=%S", win, all, N, p * N);
        st_ans0("Expected number", p * N);
    }
    return true;
}

//--- Averages and the range ----------------------------------------------------------------------------------------

static sci_grid_t const avg_g = { SCI_ROWS, 2, { "Value", "Frequency" }, "ny", .down = 1 };
static sci_field_t const avg_f[] = {
    { 'M', "Mean, if given", NULL, NULL, 0, .ph = "(find it)" },
    { 'N', "Values missing", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(1)", .say = "Values missing: %s, all the same" },
};
static bool averages(void)
{
    double v[SCI_ROWS], f[SCI_ROWS], S = 0, n = 0;
    int k = 0, freq = 0, nov = -1, nof = -1;
    for(int r = 0; r < SCI_ROWS; r++) {
        double a = sci_num(r, 0), b = sci_num(r, 1);
        if(isnan(a) && isnan(b)) continue;
        if(!isnan(b) && (b < 0 || !st_whole(b))) return g_fail("Frequency\0" "must be a whole number");
        v[k] = a; f[k] = b;
        freq += !isnan(b);
        if(isnan(a)) { if(nov >= 0) return g_fail("Value\0" "Only one can be missing"); nov = k; }
        k++;
    }
    if(!k) return g_fail("Not enough values\0" "Fill in the values");
    for(int i = 0; i < k; i++) if(isnan(f[i])) { if(!freq) f[i] = 1; else if(nof >= 0) return g_fail("Frequency\0" "Fill in the frequencies, or none of them"); else nof = i; }
    if(freq && sci_has('N')) return g_fail("Values missing\0" "Leave it empty with frequencies");
    st_s("");
    for(int i = 0; i < k; i++) {
        if(i == nov || i == nof) continue;
        if(k > 12 && i > 5 && i < k - 2) { if(i == 6) st_add("+..."); }      /* (a long list: its ends) */
        else {
            if(S || n) st_add("+");
            st_add(S || n ? st_b(v[i]) : st_n(v[i]));
            if(freq) { st_add(S_X); st_add(st_n(f[i])); }
        }
        S += v[i] * f[i]; n += f[i];
    }
    gv['S'] = S;
    gv['n'] = n;
    if(sci_has('M')) {
        double M = gv['M'] = sci_v('M');
        if(nov >= 0 && nof >= 0) return g_fail("Two things are missing\0" "Fill in one of them");
        if(nof >= 0) {
            if(fabs(M - v[nof]) < 1e-12) return g_fail("The mean\0" "is that value: any frequency fits");
            gv['v'] = v[nof];
            g_let("q=(S-M*n)/(M-v)");
            double q = gv['q'];
            if(q < -1e-9 || !st_whole(q)) return g_fail("No whole frequency fits\0" "Check the mean and the table");
            sci_line("Call the missing frequency x");
            g_ln("Sum=%s=%[S], and %[v]x", st_l);
            char const *p1 = v[nof] < 0 ? "" : "+", *p2 = M < 0 ? "" : "+";
            g_ln(SFRAC("%[S]%s%[v]x", "%[n]+x") "=%[M]", p1);
            g_ln("%[S]%s%[v]x=%[M*n]%s%[M]x", p1, p2);
            g_ln("%[M-v]x=%[S-M*n], x=%[q]");
            st_ans0("Missing frequency", fabs(q));
            return true;
        }
        double m = gv['m'] = nov >= 0 ? f[nov] : sci_has('N') ? sci_v('N') : 1;
        g_let("a=n+m;l=M*a-S");
        if(!m) return g_fail("Frequency\0" "of the missing value is 0");
        g_ln("%[a] values, so the total must be %s" S_X "%[a]=%[M*a]", st_b(M));
        g_ln("The ones given: %s=%[S]", st_l);
        g_ln("Missing: %[M*a]-%s=%[l]", st_b(S));
        if(m > 1) { g_ln(SFRAC("%[l]", "%[m]") "=%[l/m] each"); st_a("Missing, together", "l"); st_a("Each, if equal", "l/m"); }
        else st_a("Missing value", "l");
        if(nov < 0 && !sci_has('N')) sci_check("One value is missing, so the mean is of %s values", st_n(gv['a']));
        return true;
    }
    if(nov >= 0 || nof >= 0) return g_fail("Something is missing\0" "Fill in the mean, and it is found");
    if(sci_has('N')) return g_fail("Values missing\0" "Fill in the mean too");
    if(!n) return g_fail("Frequency\0" "They are all 0");
    /* in order */
    for(int i = 1; i < k; i++) for(int j = i; j && v[j] < v[j - 1]; j--) { double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; t = f[j]; f[j] = f[j - 1]; f[j - 1] = t; }
    double at[2] = { floor((n + 1) / 2), ceil((n + 1) / 2) }, md[2] = { 0, 0 }, best = 0, cum = 0, lo = NAN, hi = NAN;
    for(int i = 0; i < k; i++) {
        double same = f[i];
        for(int j = 0; j < i; j++) if(v[j] == v[i]) same += f[j];
        for(int h = 0; h < 2; h++) if(cum < at[h] && cum + f[i] >= at[h]) md[h] = v[i];
        cum += f[i];
        if(same > best) best = same;
        if(f[i]) { if(isnan(lo)) lo = v[i]; hi = v[i]; }
    }
    gv['l'] = lo;
    gv['h'] = hi;
    gv['d'] = md[0];
    gv['e'] = md[1];
    g_ln("Mean=" SFRAC("total", "how many") ": total=%s=%[S]", st_l);
    g_ln("Mean=" SFRAC("%[S]", "%[n]") "=%[S/n]");
    g_ln("Median: the middle one in order, number " SFRAC("%[n]+1", "2") "=%[(n+1)/2]");
    if(md[0] != md[1]) g_ln("between %[d] and %[e]: %[(d+e)/2]");
    g_ln("Range=%[h]-%s=%[h-l]", st_b(lo));
    st_a("Mean", "S/n");
    st_a("Median", "(d+e)/2");
    char mode[34] = "";
    int modes = 0, kinds = 0;
    for(int i = 0; i < k; i++) {
        double same = 0;
        bool last = true;
        for(int j = 0; j < k; j++) { if(v[j] == v[i]) same += f[j]; if(j > i && v[j] == v[i]) last = false; }
        if(!last || !same) continue;
        kinds++;
        if(same == best) { modes++; if(strlen(mode) < 24) { if(mode[0]) strcat(mode, ", "); strcat(mode, st_n(v[i])); } }
    }
    sci_ans_text("Mode", modes == kinds && kinds > 1 ? "none" : mode);
    st_a("Range", "h-l");
    st_a("How many values", "n");
    if(n >= 7 && fmod(n + 1, 4) == 0) {     /* the quartiles, where there is no doubt which values they are */
        double q[2] = { 0, 0 }, c = 0, at4 = (n + 1) / 4;
        for(int i = 0; i < k; c += f[i++]) for(int h = 0; h < 2; h++) { double p = h ? 3 * at4 : at4; if(c < p && c + f[i] >= p) q[h] = v[i]; }
        gv['w'] = at4;
        gv['x'] = q[0];
        gv['y'] = q[1];
        g_ln("Lower quartile: number " SFRAC("%[n]+1", "4") "=%[w] in order: %[x]");
        g_ln("Upper quartile: number 3" S_X "%[w]=%[3*w]: %[y]");
        g_ln("Interquartile range=%[y]-%s=%[y-x]", st_b(q[0]));
        st_a("Lower quartile", "x");
        st_a("Upper quartile", "y");
        st_a("Interquartile range", "y-x");
    }
    if(!freq) sci_check("Each value counted once");
    return true;
}

/* the mean of groups put together: number x mean = total, across and down */
static char const *const comb_n[] = { "Group 1", "Group 2", "Group 3", "Together" };
static sci_grid_t const sta_comb_g = { 4, 3, { "How many", "Mean", "Total" }, "xnn", .names = comb_n };
static bool combined(void)
{
    double g[4][3];
    bool typed_[4][3];
    int used = 0;
    for(int r = 0; r < 4; r++) for(int c = 0; c < 3; c++) { g[r][c] = sci_num(r, c); typed_[r][c] = !isnan(g[r][c]); if(!c && g[r][c] < 0) return g_fail("How many\0" "can't be negative"); }
    for(int r = 0; r < 3; r++) if(typed_[r][0] || typed_[r][1] || typed_[r][2]) used = r + 1;
    if(used < 2) {                          /* a new value joins, one leaves: the other group is what is found */
        if(!used) return g_fail("Not enough values\0" "Fill in each group's number and mean");
        used = 2;
    }
    static char const *const nm[] = { "Group 1", "Group 2", "Group 3", "Together" };
    for(bool go = true; go; ) {
        go = false;
        for(int r = 0; r < 4; r++) {
            if(r < 3 && r >= used) continue;
            for(int c = 0; c < 3; c++) gv[(int)"nms"[c]] = g[r][c];
            go |= g_rule("s=n*m\0%s: total=%[n]" S_X "%s=%[s]", nm[r], st_b(gv['m']));
            go |= g_rule("m=s/n\0%s: mean=" SFRAC("%[s]", "%[n]") "=%[m]", nm[r], NULL);
            go |= g_rule("n=s/m\0%s: how many=" SFRAC("%[s]", "%[m]") "=%[n]", nm[r], NULL);
            for(int c = 0; c < 3; c++) g[r][c] = gv[(int)"nms"[c]];
        }
        for(int c = 0; c < 3; c += 2) {
            int open = 0, at = 0;
            double s = 0;
            for(int r = 0; r < used; r++) if(isnan(g[r][c])) { open++; at = r; } else s += g[r][c];
            char const *what = c ? "total" : "how many";
            if(!open && isnan(g[3][c])) {
                g[3][c] = s; go = true;
                st_s("");
                for(int r = 0; r < used; r++) { if(r) st_add("+"); st_add(r ? st_b(g[r][c]) : st_n(g[r][c])); }
                g_ln("Together: %s=%s=%S", what, st_l, s);
            }
            else if(open == 1 && !isnan(g[3][c])) { g[at][c] = g[3][c] - s; go = true; g_ln("%s: %s=%S-%s=%S", nm[at], what, g[3][c], st_b(s), g[at][c]); }
        }
    }
    /* one number of people unknown, every mean known: how many x mean is an equation */
    int open = -1, more = 0;
    for(int r = 0; r < used; r++) if(isnan(g[r][0])) { open = r; more++; }
    if(more == 1 && !isnan(g[3][1]) && !isnan(g[open][1]) && isnan(g[3][0])) {
        double n = 0, s = 0;
        bool ok = true;
        for(int r = 0; r < used; r++) if(r != open) { ok &= !isnan(g[r][0]) && !isnan(g[r][2]); n += g[r][0]; s += g[r][2]; }
        if(ok && g[3][1] != g[open][1]) {
            gv['s'] = s; gv['n'] = n; gv['m'] = g[3][1]; gv['o'] = g[open][1];
            g_let("t=s-m*n;u=m-o;x=t/u");
            double x = gv['x'];
            g_ln("%s has x: %[s]%s%[o]x=%[m](%[n]+x)", nm[open], g[open][1] < 0 ? "" : "+");
            g_ln("x=" SFRAC("%[t]", "%[u]") "=%[x]");
            g[open][0] = x; g[3][0] = n + x; g[open][2] = x * g[open][1]; g[3][2] = s + g[open][2];
        }
    }
    static char const *const what[] = { "number", "mean", "total" };
    int found = 0;
    for(int r = 0; r < 4; r++) for(int c = 0; c < 3; c++) {
        if((r < 3 && r >= used) || typed_[r][c] || isnan(g[r][c])) continue;
        if(!c && (g[r][c] < 0 || !st_whole(g[r][c]))) return g_fail("These don't go together\0" "A group would not have a whole number");
    }
    for(int r = 0; r < used; r++) for(int c = 0; c < 3; c += 2) if(g[3][c] < g[r][c] - 1e-9 && !c) return g_fail("Together\0" "has fewer than one of the groups");
    double s0 = 0, s2 = 0;
    for(int r = 0; r < used; r++) { s0 += g[r][0]; s2 += g[r][2]; }
    for(int r = 0; r < 4; r++) if((r == 3 || r < used) && fabs(g[r][0] * g[r][1] - g[r][2]) > 0.05 * g[r][0] + 1e-6) {        /* (a mean may be rounded) */
        char t[60];
        snprintf(t, sizeof t, "%s: how many" S_X "mean is not the total", nm[r]);
        return sci_fail("These don't go together", t);
    }
    if(fabs(s0 - g[3][0]) > 1e-6 || fabs(s2 - g[3][2]) > 1e-6 * (fabs(s2) + 1)) return g_fail("These don't go together\0" "Together is not the groups added");
    static uint8_t const order[] = { 1, 2, 0 };         /* the means first: what is asked for */
    for(int k = 0; k < 3; k++) for(int i = 0; i < 4; i++) {
        int r = i ? i - 1 : 3, c = order[k];
        char t[40];
        if((r < 3 && r >= used) || typed_[r][c] || isnan(g[r][c])) continue;
        snprintf(t, sizeof t, "%s: %s", nm[r], what[c]);
        st_ans0(t, g[r][c]);
        found++;
    }
    for(int r = 0; r < 4; r++) for(int c = 0; c < 3; c++) if((r == 3 || r < used) && isnan(g[r][c])) return g_fail("Not enough values\0" "Fill in one more number");
    if(!found) return g_fail("Nothing to find\0" "Clear the one you want");
    sci_line("(Don't take the mean of the means: the groups can have different sizes.)");
    return true;
}

//--- Grouped data: one table for the mean, cumulative frequency and a histogram --------------------------------------

typedef struct { double lo, hi, f, h; } cls_t;
static cls_t cl[9];
static int ncl;
static double cl_n;
static char const *cl_name(int i)
{
    static char t[4][40];
    static int k;
    k = (k + 1) & 3;
    snprintf(t[k], sizeof t[0], "%s to %s", st_n(cl[i].lo), st_n(cl[i].hi));
    return t[k];
}
/* the classes: From left empty is where the last one ended */
static bool classes(bool joined, bool cum)
{
    ncl = 0;
    for(int r = 0; r < 9; r++) {
        double a = sci_num(r, 0), b = sci_num(r, 1);
        bool any = false;
        for(int c = 0; c < SCI_COLS; c++) any |= !isnan(sci_num(r, c));
        if(!any) continue;
        if(isnan(b)) return g_fail("To\0" "Fill in where each class ends");
        if(cum && ncl && a == cl[0].lo) a = NAN;                    /* a cumulative table: every row starts at the first From */
        if(isnan(a)) { if(!ncl) return g_fail("From\0" "Fill in where the first class starts"); a = cl[ncl - 1].hi; }
        if(b <= a) return g_fail("To\0" "must be more than From");
        if(ncl && a < cl[ncl - 1].hi - 1e-9) return g_fail("The classes overlap\0" "Put them in order, each From after the last To");
        if(joined && ncl && a > cl[ncl - 1].hi + 1e-9) return g_fail("There is a gap between classes\0" "Write 0-9, 10-19 as 0-9.5, 9.5-19.5");
        cl[ncl++] = (cls_t){ a, b, NAN, NAN };
    }
    return ncl ? true : g_fail("Not enough values\0" "Fill in the table's classes");
}
static double cl_below(double x)            /* how many are below x, the values of a class spread evenly */
{
    double s = 0;
    for(int i = 0; i < ncl; i++) s += x >= cl[i].hi ? cl[i].f : x > cl[i].lo ? cl[i].f * (x - cl[i].lo) / (cl[i].hi - cl[i].lo) : 0;
    return s;
}
static double cl_at(double q, char const *name)         /* the value with q below it, with its line */
{
    double c = 0;
    for(int i = 0; i < ncl; c += cl[i++].f) {
        if(!cl[i].f || c + cl[i].f < q - 1e-9) continue;
        double w = cl[i].hi - cl[i].lo, x = cl[i].lo + (q - c) / cl[i].f * w;
        if(name) g_ln("%s: at %S, in %s: %S+" SFRAC("%S-%S", "%S") S_X "%S=%S", name, q, cl_name(i), cl[i].lo, q, c, cl[i].f, w, x);
        return x;
    }
    return NAN;
}
static void cl_part(double x, bool below)               /* the class x cuts, and the count on that side */
{
    double s = 0;
    st_s("");
    for(int i = 0; i < ncl; i++) {
        double part = below ? (x >= cl[i].hi ? 1 : x > cl[i].lo ? (x - cl[i].lo) / (cl[i].hi - cl[i].lo) : 0) : (x <= cl[i].lo ? 1 : x < cl[i].hi ? (cl[i].hi - x) / (cl[i].hi - cl[i].lo) : 0);
        if(!part || !cl[i].f) continue;
        if(st_l[0]) st_add("+");
        s += part * cl[i].f;
        if(part == 1) { st_add(st_n(cl[i].f)); continue; }
        double d = below ? x - cl[i].lo : cl[i].hi - x;
        g_ln("Of the %S in %s, %s %S: " SFRAC("%S", "%S") S_X "%S=%S", cl[i].f, cl_name(i), below ? "below" : "above", x, d, cl[i].hi - cl[i].lo, cl[i].f, part * cl[i].f);
        sci_check("Only an estimate: all %s in %s could be on one side of %s", st_n(cl[i].f), cl_name(i), st_n(x));
        st_add(st_n(part * cl[i].f));
    }
    if(!st_l[0]) st_add("0");
    g_ln("%s %S: %s=%S", below ? "Below" : "Above", x, st_l, s);
    g_ln("As a percentage: " SFRAC("%S", "%S") S_X "100=%S %%", s, cl_n, 100 * s / cl_n);
}
static void cl_above(double x)
{
    char nm[40];
    double b = cl_below(x);
    cl_part(x, false);
    snprintf(nm, sizeof nm, "More than %s", st_n(x));
    st_ans0(nm, cl_n - b);
    st_ans("  as a percentage", 100 * (cl_n - b) / cl_n, "%");
    snprintf(nm, sizeof nm, "Less than %s", st_n(x));
    st_ans0(nm, b);
}
static bool x_inside(double x) { return x >= cl[0].lo && x <= cl[ncl - 1].hi; }

static sci_grid_t const gm_g = { 9, 3, { "From", "To", "Frequency" }, "nnx" };
static sci_field_t const gm_f[] = { { 'V', "How many more than", NULL, NULL, 0, .ph = "(not asked)" } };
static bool grouped_mean(void)
{
    double fx = 0, best = -1, c = 0;
    int nb = 0;
    if(!classes(false, false)) return false;
    cl_n = 0;
    for(int r = 0, i = 0; r < 9 && i < ncl; r++) {
        if(isnan(sci_num(r, 1))) continue;
        double f = sci_num(r, 2);
        if(isnan(f)) return g_fail("Frequency\0" "Fill in one for each class (0 counts too)");
        if(f < 0) return g_fail("Frequency\0" "can't be negative");
        cl[i++].f = f;
        cl_n += f;
        if(f > best) best = f;
    }
    if(!cl_n) return g_fail("Frequency\0" "They are all 0");
    sci_line("Midpoint" S_X "frequency for each class:");
    st_s("");
    for(int i = 0; i < ncl; i++) {
        double m = (cl[i].lo + cl[i].hi) / 2;
        g_ln("%s: midpoint %S, %S" S_X "%S=%S", cl_name(i), m, m, cl[i].f, m * cl[i].f);
        if(i) st_add("+");
        st_add(i ? st_b(m * cl[i].f) : st_n(m * cl[i].f));
        fx += m * cl[i].f;
        nb += cl[i].f == best;
    }
    g_ln("Sum: %s=%S", st_l, fx);
    st_s("");
    for(int i = 0; i < ncl; i++) { if(i) st_add("+"); st_add(st_n(cl[i].f)); }
    g_ln("Number: %s=%S", st_l, cl_n);
    g_ln("Mean=" SFRAC("%S", "%S") "=%S", fx, cl_n, fx / cl_n);
    st_ans0("Estimate of the mean", fx / cl_n);
    if(nb == 1) for(int i = 0; i < ncl; i++) if(cl[i].f == best) { sci_ans_text("Modal class", cl_name(i)); g_ln("Modal class: the highest frequency, %S", best); }
    if(nb > 1) sci_ans_text("Modal class", "none: a tie");
    int a = -1, b = -1;
    double m1 = floor((cl_n + 1) / 2), m2 = ceil((cl_n + 1) / 2);
    for(int i = 0; i < ncl; i++) { if(a < 0 && c + cl[i].f >= m1) a = i; if(b < 0 && c + cl[i].f >= m2) b = i; c += cl[i].f; }
    g_ln("Median: number " SFRAC("%S+1", "2") "=%S when in order, counting up the frequencies", cl_n, (cl_n + 1) / 2);
    if(a == b) sci_ans_text("Median is in the class", cl_name(a));
    else sci_ans_text("Median is between", "two classes");
    st_ans0("Total frequency", cl_n);
    if(sci_has('V')) { double x = sci_v('V'); if(!x_inside(x)) return g_fail("How many more than\0" "is outside the classes"); cl_above(x); }
    sci_check("An estimate: the exact values inside each class are not known");
    sci_line("If a few values are very big or small they pull the mean: then the median is the better average.");
    return true;
}
static double nice_step(double span, int n)             /* 1, 2 or 5 times a power of ten: about n marks */
{
    double s = span / n, p = pow(10, floor(log10(s)));
    return s <= p ? p : s <= 2 * p ? 2 * p : s <= 5 * p ? 5 * p : 10 * p;
}
static void st_scale(double x0, double x1, double y1)   /* the numbers between the ends of the axes */
{
    double s = nice_step(x1 - x0, 5), g = (x1 - x0) / 9;
    for(double x = ceil(x0 / s) * s; x < x1; x += s) if(x > x0 + g && x < x1 - g) sci_tick(fabs(x) < s / 1e6 ? 0 : x, NAN);
    if(isnan(y1)) return;
    s = nice_step(y1, 5);
    for(double y = s; y < y1 - y1 / 12; y += s) sci_tick(NAN, y);
}
static double st_top(double m) { double s = nice_step(m, 5), t = ceil(m / s - 1e-9) * s; return t < 1.12 * m ? t + s : t; }     /* room for the caption */
static void st_axes(double m, char const *caption)
{
    sci_axes(cl[0].lo, cl[ncl - 1].hi, 0, m, "", "");
    st_scale(cl[0].lo, cl[ncl - 1].hi, m);
    sci_note_at(cl[0].lo, m, caption);
}
static void polygon_graph(void)
{
    double m = 0, px = 0, py = 0;
    for(int i = 0; i < ncl; i++) if(cl[i].f > m) m = cl[i].f;
    m = st_top(m);
    st_axes(m, "Frequency: points at the midpoints");
    for(int i = 0; i < ncl; i++) {
        double x = (cl[i].lo + cl[i].hi) / 2;
        if(i) sci_plot(px, py, x, cl[i].f, 0x001f);
        sci_dot(x, cl[i].f, 0xf800);
        px = x; py = cl[i].f;
    }
}

static sci_grid_t const cf_g = { 9, 4, { "From", "To", "Frequency", "or Cumul." }, "nnxx" };
static sci_field_t const cf_f[] = { { 'V', "How many more than", NULL, NULL, 0, .ph = "(not asked)" } };
static bool cumulative(void)
{
    double c = 0;
    bool cum = false;
    for(int r = 0; r < 9; r++) cum |= !isnan(sci_num(r, 3));
    if(!classes(true, cum)) return false;
    st_s("");
    for(int r = 0, i = 0; r < 9 && i < ncl; r++) {
        if(isnan(sci_num(r, 1))) continue;
        double f = sci_num(r, 2), k = sci_num(r, 3);
        if(isnan(f) && isnan(k)) return g_fail("Frequency\0" "Fill in the frequency or the cumulative one");
        if(isnan(f)) f = k - c;
        if(f < 0) return g_fail("Cumulative frequency\0" "can't go down");
        if(!isnan(k) && fabs(c + f - k) > 1e-9) return g_fail("Frequency and Cumul.\0" "don't agree: fill in one of them");
        cl[i].f = f;
        char nm[40];
        if(cum) g_ln("Up to %S: %S", cl[i].hi, k);
        else g_ln("Up to %S: %S+%S=%S", cl[i].hi, c, f, c + f);
        c += f;
        snprintf(nm, sizeof nm, "Up to %s", st_n(cl[i].hi));
        if(!cum) st_ans0(nm, c);
        i++;
    }
    cl_n = c;
    if(!c) return g_fail("Frequency\0" "They are all 0");
    st_s("Plot at the top end of each class: (");
    st_add(st_n(cl[0].lo)); st_add(", 0)");
    c = 0;
    for(int i = 0; i < ncl; i++) { char t[40]; c += cl[i].f; snprintf(t, sizeof t, ", (%s, %s)", st_n(cl[i].hi), st_n(c)); st_add(t); }
    sci_line("%s, and join them", st_l);
    double q1 = cl_at(c / 4, "Lower quartile"), m = cl_at(c / 2, "Median"), q3 = cl_at(3 * c / 4, "Upper quartile");
    g_ln("On the graph: read across at %S, %S and %S", c / 4, c / 2, 3 * c / 4);
    g_ln("Interquartile range=%S-%s=%S", q3, st_b(q1), q3 - q1);
    st_ans0("Median, about", m);
    st_ans0("Lower quartile, about", q1);
    st_ans0("Upper quartile, about", q3);
    st_ans0("Interquartile range, about", q3 - q1);
    if(sci_has('V')) { double x = sci_v('V'); if(!x_inside(x)) return g_fail("How many more than\0" "is outside the classes"); cl_above(x); }
    sci_check("!A curve printed in the question? Read your answers off it: these are about right, from straight lines");
    return true;
}
static void cf_graph(void)
{
    double c = 0, m = st_top(cl_n), q = cl_at(cl_n / 2, NULL);
    st_axes(m, "Cumulative frequency");
    for(int i = 0; i < ncl; i++) { sci_plot(cl[i].lo, c, cl[i].hi, c + cl[i].f, 0x001f); c += cl[i].f; sci_dot(cl[i].hi, c, 0xf800); }
    sci_plot(cl[0].lo, cl_n / 2, q, cl_n / 2, 0x7bef);
    sci_plot(q, cl_n / 2, q, 0, 0x7bef);
    sci_note_at(q, m / 12, "median");
}

static sci_grid_t const hs_g = { 9, 4, { "From", "To", "Frequency", "or Height" }, "nnxn" };
static sci_field_t const hs_f[] = {
    { 'A', "How many from", NULL, NULL, 0, .ph = "(not asked)" },
    { 'B', "to", NULL, NULL, 0, .ph = "(not asked)" },
    { 'C', "If that is n: from", NULL, NULL, 0, .ph = "(not asked)" },
    { 'D', "If that is n: to", NULL, NULL, 0, .ph = "(not asked)" },
    { 'G', "All, with others", NULL, NULL, SF_POS, .ph = "(not asked)" },
    { 'S', "Scale up to", NULL, NULL, SF_POS, .ph = "(not asked)" },
};
static bool st_part(double a, double b, double *n)      /* the bars from a to b, with their line */
{
    double s = 0;
    st_s("");
    for(int i = 0; i < ncl; i++) {
        double l = a > cl[i].lo ? a : cl[i].lo, r = b < cl[i].hi ? b : cl[i].hi;
        char t[60];
        if(r <= l) continue;
        snprintf(t, sizeof t, "%s%s" S_X "%s", st_l[0] ? "+" : "", st_n(r - l), st_n(cl[i].h));
        st_add(t);
        s += (r - l) * cl[i].h;
    }
    g_ln("%S to %S: width" S_X "density=%s=%S", a, b, st_l, s);
    *n = s;
    return true;
}
static bool histogram(void)
{
    double k = NAN;                         /* frequency for each 1 x 1 of the drawing: known from a bar with both */
    bool any_h = false;
    int r_of[9], known = 0;
    if(!classes(true, false)) return false;
    for(int r = 0, i = 0; r < 9 && i < ncl; r++) if(!isnan(sci_num(r, 1))) r_of[i++] = r;
    for(int i = 0; i < ncl; i++) {
        double f = sci_num(r_of[i], 2), h = sci_num(r_of[i], 3), w = cl[i].hi - cl[i].lo;
        if(f < 0 || h < 0) return g_fail("Frequency and Height\0" "can't be negative");
        any_h |= !isnan(h);
        if(isnan(f) && isnan(h)) return g_fail("Frequency or Height\0" "Fill in one of them for each class");
        if(isnan(f) || isnan(h) || (!f && !h)) continue;
        if(!f || !h) return g_fail("Frequency and Height\0" "One of them is 0, the other is not");
        double q = f / (w * h);
        if(!isnan(k) && fabs(q - k) > 1e-6 * k) return g_fail("The heights don't fit\0" "Two bars disagree: check them, or clear one");
        k = q;
        known = i;
    }
    bool own = !isnan(k) && fabs(k - 1) > 1e-9;         /* cm or squares, not the density itself */
    if(isnan(k)) k = 1;
    gv['k'] = k;
    sci_line("Frequency density=" SFRAC("frequency", "class width"));
    if(own) {
        gv['w'] = cl[known].hi - cl[known].lo; gv['h'] = sci_num(r_of[known], 3); gv['f'] = sci_num(r_of[known], 2);
        g_ln("The area shows the frequency. %s: area %[w]" S_X "%[h]=%[w*h] is %[f], so 1 of area is " SFRAC("%[f]", "%[w*h]") "=%[k]", cl_name(known));
        sci_check("Heights in your own units: scaled by the bar %s", cl_name(known));
    }
    else if(any_h) sci_check("Heights taken as frequency density");
    cl_n = 0;
    char nm[44];
    for(int i = 0; i < ncl; i++) {
        double f = sci_num(r_of[i], 2), h = sci_num(r_of[i], 3), w = cl[i].hi - cl[i].lo;
        gv['f'] = f; gv['h'] = h; gv['w'] = w;
        if(isnan(f)) {
            g_let("f=w*h*k");
            f = gv['f'];
            g_ln(own ? "%s: %[w]" S_X "%[h]" S_X "%[k]=%[f]" : "%s: frequency=%[w]" S_X "%[h]=%[f]", cl_name(i));
            snprintf(nm, sizeof nm, "%s: frequency", cl_name(i));
            st_ans0(nm, f);
        }
        else if(isnan(h)) {
            g_let("h=f/w/k");
            g_ln("%s: density=" SFRAC("%[f]", "%[w]") "=%[f/w]", cl_name(i));
            if(own) g_ln("height: %[f/w]\xb9%[k]=%[h]");
            snprintf(nm, sizeof nm, own ? "%s: height" : "%s: density", cl_name(i));
            st_a(nm, "h");
        }
        cl[i].f = f;
        cl[i].h = f / w;
        cl_n += f;
    }
    if(!cl_n) return g_fail("Frequency\0" "They are all 0");
    st_s("");
    for(int i = 0; i < ncl; i++) { if(i) st_add("+"); st_add(st_n(cl[i].f)); }
    gv['n'] = cl_n;
    g_ln("Total=%s=%[n]", st_l);
    double part = NAN;
    if(sci_has('C') != sci_has('D')) return g_fail("If that is n\0" "Fill in from and to");
    if(sci_has('A') || sci_has('B')) {
        double a = sci_has('A') ? sci_v('A') : cl[0].lo, b = sci_has('B') ? sci_v('B') : cl[ncl - 1].hi;
        if(b <= a || !x_inside(a) || !x_inside(b)) return g_fail("How many from ... to\0" "must be inside the classes, in order");
        st_part(a, b, &part);
        if(!sci_has('C')) {
            snprintf(nm, sizeof nm, "From %s to %s", st_n(a), st_n(b));
            st_ans0(nm, part);
            gv['r'] = part;
            g_ln("As a percentage: " SFRAC("%[r]", "%[n]") S_X "100=%[100*r/n] %%");
            st_ans("  as a percentage", g_e("100*r/n"), "%");
        }
    }
    if(sci_has('C')) {
        double c = sci_v('C'), d = sci_v('D'), q;
        char t[34];
        if(isnan(part)) return g_fail("If that is n\0" "Fill in the part that is n first");
        if(d <= c || !x_inside(c) || !x_inside(d)) return g_fail("If that is n: from ... to\0" "must be inside the classes, in order");
        if(!part) return g_fail("If that is n\0" "That part is empty");
        st_part(c, d, &q);
        gv['r'] = part; gv['q'] = q;
        g_ln("%[r] is n, so %[q] is " SFRAC("%[q]", "%[r]") "n=%[q/r]n");
        snprintf(t, sizeof t, "%sn", st_n(q / part));
        snprintf(nm, sizeof nm, "From %s to %s", st_n(c), st_n(d));
        sci_ans_text(nm, t);
        sci_check("Only the bars' areas are compared: the total of the class is not needed");
    }
    if(sci_has('S')) {
        if(isnan(part) || sci_has('C')) return g_fail("Scale up to\0" "Fill in the part (How many from, to)");
        gv['r'] = part; gv['s'] = sci_v('S');
        g_ln("Scaled: " SFRAC("%[r]", "%[n]") S_X "%[s]=%[r/n*s]");
        st_a("Scaled up", "r/n*s");
    }
    st_ans0("Total in the histogram", cl_n);
    if(sci_has('G')) {
        gv['g'] = sci_v('G');
        if(g_e("g-n") < -1e-9) return g_fail("All, with others\0" "is less than the histogram's total");
        g_ln("Not in the histogram: %[g]-%[n]=%[g-n]");
        st_a("Not in the histogram", "g-n");
    }
    st_ans0("Median (an estimate)", cl_at(cl_n / 2, "Median"));
    return true;
}
static void hist_graph(void)
{
    double m = 0;
    for(int i = 0; i < ncl; i++) if(cl[i].h > m) m = cl[i].h;
    m = st_top(m);
    st_axes(m, "Frequency density");
    for(int i = 0; i < ncl; i++) {
        sci_plot(cl[i].lo, 0, cl[i].lo, cl[i].h, 0x001f);
        sci_plot(cl[i].lo, cl[i].h, cl[i].hi, cl[i].h, 0x001f);
        sci_plot(cl[i].hi, 0, cl[i].hi, cl[i].h, 0x001f);
    }
}

//--- Box plots from the five values -----------------------------------------------------------------------------------

static char const *const box_n[] = { "Lowest", "Lower quartile", "Median", "Upper quartile", "Highest", "Interquartile range", "Range" };
static sci_grid_t const box_g = { 7, 2, { "First", "Second" }, "nn", .names = box_n, .down = 1 };
static sci_field_t const box_f[] = {
    { 'W', "They are", NULL, NULL, 0, .opts = "values|times|speeds|lengths|heights|distances|masses|scores|amounts|ages|prices|temperatures" },
};
static double bx[2][7];
static bool box_full(int g) { for(int i = 0; i < 5; i++) if(isnan(bx[g][i])) return false; return true; }
static bool box_find(int g, char const *who)
{
    static struct { int8_t a, b, c; } const rule[] = { { 3, 1, 5 }, { 4, 0, 6 } };      /* a - b = c */
    double *v = bx[g];
    char nm[44];
    for(int k = 0; k < 2; k++) {
        int a = rule[k].a, b = rule[k].b, c = rule[k].c, at = -1;
        if(isnan(v[a]) + isnan(v[b]) + isnan(v[c]) != 1) continue;
        if(isnan(v[a])) { at = a; v[a] = v[b] + v[c]; g_ln("%s%s=%S+%s=%S", who, box_n[a], v[b], st_b(v[c]), v[a]); }
        else if(isnan(v[b])) { at = b; v[b] = v[a] - v[c]; g_ln("%s%s=%S-%s=%S", who, box_n[b], v[a], st_b(v[c]), v[b]); }
        else { at = c; v[c] = v[a] - v[b]; g_ln("%s%s=%S-%s=%S", who, box_n[c], v[a], st_b(v[b]), v[c]); }
        snprintf(nm, sizeof nm, "%s%s", who, box_n[at]);
        st_ans0(nm, v[at]);
    }
    for(int k = 0; k < 2; k++) {
        int a = rule[k].a, b = rule[k].b, c = rule[k].c;
        if(!isnan(v[a]) && !isnan(v[b]) && !isnan(v[c]) && fabs(v[a] - v[b] - v[c]) > 1e-9 * (fabs(v[a]) + 1)) return sci_fail(box_n[c], "does not fit the other two");
    }
    double last = NAN;
    for(int i = 0; i < 5; i++) if(!isnan(v[i])) { if(v[i] < last) return sci_fail(box_n[i], "is less than the one before it"); last = v[i]; }
    return true;
}
static bool box_plot(void)
{
    int n[2] = { 0, 0 };
    for(int g = 0; g < 2; g++) for(int i = 0; i < 7; i++) { bx[g][i] = sci_num(i, g); n[g] += !isnan(bx[g][i]); if(i > 4 && bx[g][i] < 0) return sci_fail(box_n[i], "can't be negative"); }
    if(!n[0]) return g_fail("Not enough values\0" "Fill in what the question gives");
    if(n[1]) for(int g = 0; g < 2; g++) if(isnan(bx[g][2])) return g_fail("Median\0" "Fill in both medians to compare");
    if(!box_find(0, n[1] ? "First: " : "")) return false;
    if(n[1] && !box_find(1, "Second: ")) return false;
    for(int g = 0; g < (n[1] ? 2 : 1); g++) {
        char t[90] = "";
        for(int i = 0; i < 5; i++) if(isnan(bx[g][i])) { if(t[0]) strcat(t, ", "); strcat(t, box_n[i]); }
        if(t[0]) sci_check("%s can't be drawn yet: needs %s", n[1] ? g ? "The second" : "The first" : "It", t);
        else {
            g_ln(n[1] ? g ? "Second: draw lines at %S, %S and %S for the box, whiskers to %S and %S" : "First: draw lines at %S, %S and %S for the box, whiskers to %S and %S" : "To draw lines at %S, %S and %S for the box, whiskers to %S and %S", bx[g][1], bx[g][2], bx[g][3], bx[g][0], bx[g][4]);
            if(g || !n[1]) sci_check("TOOLS: Graph draws it");
        }
    }
    if(!n[1]) {
        if(isnan(bx[0][5]) && isnan(bx[0][6]) && !box_full(0)) return g_fail("Not enough values\0" "Fill in the five values, or the range or IQR");
        sci_line("A quarter (25 %%) of the data is in each part: half (50 %%) is in the box, between the quartiles.");
        return true;
    }
    static char const *const what[] = { "values", "times", "speeds", "lengths", "heights", "distances", "masses", "scores", "amounts", "ages", "prices", "temperatures" };
    static char const *const more[] = { "higher", "longer", "faster", "longer", "taller", "longer", "heavier", "higher", "greater", "older", "higher", "higher" };
    static char const *const less[] = { "lower", "shorter", "slower", "shorter", "shorter", "shorter", "lighter", "lower", "smaller", "younger", "lower", "lower" };
    int w = sci_opt('W');
    double a = bx[0][2], b = bx[1][2];
    /* the second line first: sci_check lists them in the order they are added */
    if(a == b) sci_check("Medians: %s in both, so on average the %s are the same", st_n(a), what[w]);
    else sci_check("Median: first %s, second %s. On average the %s in the first are %s", st_n(a), st_n(b), what[w], a > b ? more[w] : less[w]);
    int s = !isnan(bx[0][5]) && !isnan(bx[1][5]) ? 5 : !isnan(bx[0][6]) && !isnan(bx[1][6]) ? 6 : 0;
    if(s) {
        double p = bx[0][s], q = bx[1][s];
        if(p == q) sci_check("%s: %s in both, so the %s are equally spread out", s == 5 ? "Interquartile range" : "Range", st_n(p), what[w]);
        else sci_check("%s: first %s, second %s. The %s in the %s are more consistent (less spread out)", s == 5 ? "Interquartile range" : "Range", st_n(p), st_n(q), what[w], p < q ? "first" : "second");
    }
    else sci_check("To compare the spread fill in both quartiles, or the ranges");
    sci_ans_text("Higher median", a == b ? "the same" : a > b ? "First" : "Second");
    if(s) sci_ans_text("More consistent", bx[0][s] == bx[1][s] ? "the same" : bx[0][s] < bx[1][s] ? "First" : "Second");
    sci_line("Say it with the question's own words: write the names of the two groups for first and second.");
    return true;
}
static void box_graph(void)
{
    double lo = INFINITY, hi = -INFINITY;
    int n = 0;
    for(int g = 0; g < 2; g++) if(box_full(g)) { n++; if(bx[g][0] < lo) lo = bx[g][0]; if(bx[g][4] > hi) hi = bx[g][4]; }
    if(!n || hi <= lo) { sci_axes(0, 10, 0, 10, NULL, NULL); sci_note_at(0, 6, "Needs all five values"); return; }
    double s = nice_step(hi - lo, 6);
    lo = floor(lo / s) * s; hi = ceil(hi / s) * s;
    sci_axes(lo, hi, 0, 10, "", NULL);
    st_scale(lo, hi, NAN);
    int at = 0;
    for(int g = 0; g < 2; g++) {
        if(!box_full(g)) continue;
        double const *v = bx[g];
        double y = n == 1 ? 4 : at++ ? 1.4 : 6;
        uint16_t c = 0x001f;
        sci_plot(v[0], y + 1, v[1], y + 1, c); sci_plot(v[3], y + 1, v[4], y + 1, c);
        sci_plot(v[1], y, v[3], y, c); sci_plot(v[1], y + 2, v[3], y + 2, c);
        sci_plot(v[1], y, v[1], y + 2, c); sci_plot(v[2], y, v[2], y + 2, 0xf800); sci_plot(v[3], y, v[3], y + 2, c);
        sci_plot(v[0], y + .5, v[0], y + 1.5, c); sci_plot(v[4], y + .5, v[4], y + 1.5, c);
        char t[90];
        snprintf(t, sizeof t, "%s%s, %s, %s, %s, %s", n == 1 ? "" : g ? "Second: " : "First: ", st_n(v[0]), st_n(v[1]), st_n(v[2]), st_n(v[3]), st_n(v[4]));
        sci_note_at(lo, y + 3.2, t);
    }
}

//--- Pie chart ---------------------------------------------------------------------------------------------------------

static sci_grid_t const pie_g = { 8, 2, { "Number", "Angle \x9c" }, "xn" };
static sci_field_t const pie_f[] = {
    { 'T', "Total number", NULL, NULL, SF_POS, .ph = "(not given)" },
    { 'D', "Row 1 minus row 2", NULL, NULL, SF_POS, .ph = "(not given)" },
};
static bool pie(void)               /* k people for each degree, s the numbers and a the angles added up, h 360 of them */
{
    double num[9], ang[9], sn = 0, sa = 0;
    int n = 0, on = 0, oa = 0;
    for(int r = 0; r < 8; r++) {
        num[n] = sci_num(r, 0); ang[n] = sci_num(r, 1);
        if(isnan(num[n]) && isnan(ang[n])) continue;
        if(num[n] < 0 || ang[n] < 0 || ang[n] > 360) return sci_fail(num[n] < 0 ? "Number" : "Angle", "is not possible");
        if(isnan(num[n])) on++; else sn += num[n];
        if(isnan(ang[n])) oa++; else sa += ang[n];
        n++;
    }
    if(!n) return g_fail("Not enough values\0" "Fill in the numbers or the angles");
    g_get("TD");
    gv['s'] = sn; gv['a'] = sa;
    if(!g_un("TD")) return g_fail("Too much typed\0" "The total, or row 1 minus row 2");
    bool rest = false;
    if(sa > 360 + 1e-6) return g_fail("Angle\0" "They add up to more than 360 \x9c");
    if(!oa && sa < 360 - 1e-6) {
        rest = true; ang[n] = 360 - sa; num[n] = NAN;
        g_ln("The rest: 360-%[a]=%[360-a] \x9c");
        n++; on++;
    }
    if(!g_un("T")) { g_let("k=T/360"); g_ln("1 \x9c is " SFRAC("%[T]", "360") "=%[k]"); }
    else if(!g_un("D")) {
        if(n < 2 || isnan(ang[0]) || isnan(ang[1]) || ang[0] <= ang[1]) return g_fail("Row 1 minus row 2\0" "Row 1 must have the bigger angle");
        gv['b'] = ang[0]; gv['c'] = ang[1];
        g_let("d=b-c;k=D/d");
        g_ln("%[b]-%[c]=%[d] \x9c is %[D], so 1 \x9c is " SFRAC("%[D]", "%[d]") "=%[k]");
    }
    else if(!on) {
        g_let("k=s/360");
        g_ln("Total=%[s], each angle=" SFRAC("number", "%[s]") S_X "360");
    }
    else {
        for(int i = 0; i < n && g_un("k"); i++) if(!isnan(num[i]) && ang[i] > 0) { gv['b'] = num[i]; gv['c'] = ang[i]; g_let("k=b/c"); g_ln("%[c] \x9c is %[b], so 1 \x9c is " SFRAC("%[b]", "%[c]") "=%[k]"); }
    }
    if(g_un("k")) {
        if(on == n) {                       /* angles alone: their percentages */
            for(int i = 0; i < n; i++) {
                char nm[24];
                gv['c'] = ang[i];
                g_ln(SFRAC("%[c]", "360") S_X "100=%[c/3.6] %%");
                snprintf(nm, sizeof nm, rest && i == n - 1 ? "The rest" : "Row %d", i + 1);
                st_ans(nm, g_e("c/3.6"), "%");
            }
            sci_check("Percentages: for the numbers type the total or one of them");
            return true;
        }
        return g_fail("Not enough values\0" "Type the total, or a row with both");
    }
    if(!gv['k']) return g_fail("Number\0" "They are all 0");
    g_let("h=k*360");
    double all = gv['h'];
    if(!rest && oa && on == 0 && sn < all - 1e-6 && !g_un("T")) { num[n] = all - sn; ang[n] = NAN; rest = true; g_ln("The rest: %[h]-%[s]=%[h-s]"); n++; }
    double round_ = 0, k = gv['k'];
    for(int i = 0; i < n; i++) round_ += isnan(ang[i]) ? num[i] / k : ang[i];
    if(round_ > 361) return sci_fail("These don't go together", g_un("T") ? "The angles add up to more than 360\x9c" : "The rows are more than the total");
    if(round_ < 359) sci_check("The angles add up to %s \x9c, not 360", st_n(round_));
    for(int i = 0; i < n; i++) {
        char nm[24], u[34];
        double a = isnan(ang[i]) ? num[i] / k : ang[i], m = isnan(num[i]) ? ang[i] * k : num[i];
        if(!isnan(ang[i]) && !isnan(num[i]) && fabs(ang[i] * k - num[i]) > 0.02 * k * 360) return g_fail("These don't go together\0" "A number and its angle don't fit the others");
        snprintf(nm, sizeof nm, rest && i == n - 1 ? "The rest" : "Row %d", i + 1);
        gv['a'] = a; gv['m'] = m;
        if(isnan(ang[i])) g_ln("%s: " SFRAC("%[m]", "%[h]") S_X "360=%[a] \x9c", nm);
        else if(isnan(num[i])) g_ln("%s: %[a]" S_X "%[k]=%[m]", nm);
        snprintf(u, sizeof u, "(%s \x9c, %s %%)", sci_n(a, 0), sci_n(a / 3.6, 3));
        st_ans(nm, m, u);
    }
    if(g_un("T")) st_a("Total", "h");
    return true;
}

//--- Samples -------------------------------------------------------------------------------------------------------------

static sci_field_t const cap_f[] = {
    { 'M', "Marked the first time", NULL, NULL, SF_POS },
    { 'C', "Caught 2nd time", NULL, NULL, SF_POS },
    { 'R', "Marked among those", NULL, NULL, SF_POS },
    { 'N', "Total number there", NULL, NULL, SF_POS },
};
static void cap_ans(char const *name, double v)     /* animals are whole */
{
    if(!st_whole(v)) g_ln("To the nearest whole one: %S", round(v));
    st_ans0(name, round(v));
}
static bool capture(void)
{
    g_get("MCRN");
    int open = g_un("MCRN");
    if(open > 1) return g_fail("Not enough values\0" "Fill in three of the four");
    if(!open) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    double M = gv['M'], C = gv['C'], R = gv['R'], N = gv['N'];
    if(R > C || R > M) return g_fail("Marked among those\0" "can't be more than were marked or caught");
    if(C > N || M > N) return g_fail("Total number there\0" "is less than were caught");
    sci_line("The marked fraction is the same in the sample and in all of them:");
    g_ln(isnan(M) ? SFRAC("M", "%[N]") "=" SFRAC("%[R]", "%[C]") : isnan(N) ? SFRAC("%[M]", "N") "=" SFRAC("%[R]", "%[C]")
         : isnan(R) ? SFRAC("%[M]", "%[N]") "=" SFRAC("m", "%[C]") : SFRAC("%[M]", "%[N]") "=" SFRAC("%[R]", "n"));
    if(isnan(N)) { g_ln("N=" SFRAC("%[M]" S_X "%[C]", "%[R]") "=%[M*C/R]"); cap_ans("Total number there", g_e("M*C/R")); }
    else if(isnan(M)) { g_ln("M=" SFRAC("%[R]", "%[C]") S_X "%[N]=%[R*N/C]"); cap_ans("Marked the first time", g_e("R*N/C")); }
    else if(isnan(C)) { g_ln("n=" SFRAC("%[R]" S_X "%[N]", "%[M]") "=%[R*N/M]"); cap_ans("Caught 2nd time", g_e("R*N/M")); }
    else { g_ln("m=" SFRAC("%[M]", "%[N]") S_X "%[C]=%[M*C/N]"); cap_ans("Marked among those", g_e("M*C/N")); }
    sci_check("An estimate. Assumed: none born, died, came or left in between");
    sci_check("Assumed: the marks stay on, and the marked ones have mixed in with the rest");
    return true;
}

static sci_grid_t const str_g = { 8, 2, { "In the group", "In the sample" }, "xx" };
static sci_field_t const str_f[] = {
    { 'T', "All the groups", NULL, NULL, SF_POS, .ph = "(added up)" },
    { 'S', "Sample size", NULL, NULL, SF_POS, .ph = "(not given)" },
};
static bool stratified(void)        /* G the groups added up, T all of them, S the sample, k their fraction */
{
    double g[8], s[8], sum = 0;
    int n = 0, op = 0;
    bool round_ = false, full;
    g_get("TS");
    gv['G'] = 0;
    for(int r = 0; r < 8; r++) {
        gv['g'] = g[n] = sci_num(r, 0); gv['s'] = s[n] = sci_num(r, 1);
        if(g_un("gs") == 2) continue;
        if(g[n] < 0 || s[n] < 0) return g_fail("Number\0" "can't be negative");
        if(g_un("g")) op++; else g_let("G=G+g");
        n++;
    }
    if(!n) return g_fail("Not enough values\0" "Fill in the groups");
    if(g_e("G-T") > 1e-9) return g_fail("All the groups\0" "is less than the groups added up");
    if(g_un("T") && !op) { g_let("T=G"); if(n > 1) g_ln("All the groups: %[T]"); }
    if(!g_un("TS")) { g_let("k=S/T"); if(gv['S'] > gv['T']) return g_fail("Sample size\0" "is more than there are"); g_ln("Fraction sampled=" SFRAC("%[S]", "%[T]")); }
    for(int i = 0; i < n && g_un("k"); i++) if(g[i] > 0) { gv['s'] = s[i]; gv['g'] = g[i]; g_let("k=s/g"); if(!g_un("k")) g_ln("Fraction sampled=" SFRAC("%[s]", "%[g]")); }
    if(g_un("k")) return g_fail("Not enough values\0" "Fill in the sample size, or one group's sample");
    if(!gv['k'] || gv['k'] > 1) return g_fail("In the sample\0" "must be more than 0, and not more than the group");
    full = !op;
    for(int i = 0; i < n; i++) {
        char nm[32];
        gv['g'] = g[i]; gv['s'] = s[i];
        g_let("v=g*k");
        if(!g_un("gs")) { if(fabs(g_e("v-s")) > 0.5) return g_fail("These don't go together\0" "A sample is not the same fraction of its group"); }
        else if(g_un("g")) { snprintf(nm, sizeof nm, "Group %d", i + 1); g_ln("%s: %[s]\xb9%<k>=%[s/k]", nm); st_ans0(nm, g_e("s/k")); }
        else {
            g_ln(g_un("ST") ? "Group %d: %[g]" S_X "%<k>=%[v]" : "Group %d: " SFRAC("%[g]", "%[T]") S_X "%[S]=%[v]", i + 1);
            snprintf(nm, sizeof nm, "Group %d in the sample", i + 1);
            if(!st_whole(gv['v'])) round_ = true;
            st_ans0(nm, gv['s'] = round(gv['v']));
        }
        sum += gv['s'];
    }
    int d = (int)sum - (int)gv['S'];
    if(d && !g_un("S") && full && (int)gv['T'] == (int)gv['G']) sci_check("!They add up to %d: %d must go %s", (int)sum, abs(d), d > 0 ? "down" : "up");
    else if(round_) sci_check("Rounded to whole numbers: they add up to %s", st_n(sum));
    if(g_un("S")) st_ans0("Sample size", g_un("T") || (full && fabs(g_e("T-G")) < 1e-9) ? sum : g_e("T*k"));
    sci_line("Stratified: each group has the same share of the sample as of everyone; inside a group pick at random.");
    return true;
}

static sci_field_t const idx_f[] = {
    { 'B', "Value in base year", NULL, NULL, SF_POS },
    { 'V', "Value now", NULL, NULL, SF_POS },
    { 'I', "Index number now", NULL, NULL, SF_POS },
};
static bool index_no(void)
{
    g_get("BVI");
    int open = g_un("BVI");
    if(open > 1) return g_fail("Not enough values\0" "Fill in two of the three");
    if(!open) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    sci_line("Index number=" SFRAC("value now", "value in the base year") S_X "100");
    if(isnan(gv['I'])) { g_let("I=V/B*100"); g_ln("  =" SFRAC("%[V]", "%[B]") S_X "100=%[I]"); st_a("Index number now", "I"); }
    else if(isnan(gv['V'])) { g_let("V=B*I/100"); g_ln("Value now=" SFRAC("%[I]", "100") S_X "%[B]=%[V]"); st_a("Value now", "V"); }
    else { g_let("B=V/I*100"); g_ln("Value in base year=" SFRAC("%[V]", "%[I]") S_X "100=%[B]"); st_a("Value in base year", "B"); }
    double I = gv['I'];
    if(I == 100) sci_check("100: no change since the base year");
    else sci_check("%s since the base year: %s %s %%", I > 100 ? "Up" : "Down", I > 100 ? "an increase of" : "a decrease of", st_n(fabs(I - 100)));
    return true;
}

//--- Words -----------------------------------------------------------------------------------------------------------------

static char const *const samp_p[] = {
    "#Random",
    "Everyone has the same chance to be",
    "   picked.",
    "Number them all, use random numbers.",
    "#Why a sample may be biased",
    "Some had no chance to be picked: only one",
    "   place, floor, time, day or age.",
    "It is too small.",
    "People chose themselves: only some reply.",
    "One group is a bigger share of the sample",
    "   than of everyone, so it counts too much.",
    "If that group says yes more often, the",
    "   estimate for everyone is too high.",
    "#Which estimate is best?",
    "The one from the most trials: more",
    "   trials, closer to the true probability.",
    "Add all the results together, use them",
    "   all.",
    "For a better estimate n must be greater",
    "   than the number of trials before.",
    "#Impossible relative frequency",
    "Relative frequency x trials is a count:",
    "   it must be a whole number.",
    "#Assumption when you scale up",
    "The sample is typical of everyone.", 0 };
static char const *const scat_p[] = {
    "#Correlation",
    "Positive: as one goes up, so does the",
    "   other.",
    "Negative: as one goes up, the other goes",
    "   down.",
    "None: no pattern in the points.",
    "Strong: the points are close to a line.",
    "Say it with the names on the axes.",
    "#Line of best fit",
    "Straight, through the middle of the",
    "   points, about as many above it as below.",
    "Only if the points lie close to a line.",
    "   Points on a curve: no straight line.",
    "#Outlier",
    "One point far away from the pattern of",
    "   all the others.",
    "#Reading a value from the line",
    "Inside the data: reliable.",
    "Outside the data (extrapolation): not",
    "   reliable, the pattern may not go on.",
    "#Gradient of the line",
    "How much y changes when x goes up by 1.",
    "#Correlation is not a cause",
    "One need not make the other happen.", 0 };
static char const *const chart_p[] = {
    "#Which average?",
    "Mean: uses every value, but a few very",
    "   big or small ones pull it.",
    "Median: better with extreme values.",
    "Mode: the only one for words (colours).",
    "Mean for each day: count the days open",
    "   only. Fewer days, higher mean.",
    "#Compare two sets: two sentences",
    "1 The higher median (or mean): on average",
    "   its ... are higher.",
    "2 The smaller interquartile range (or",
    "   range): its ... are more consistent, less",
    "   spread out.",
    "#Quartiles",
    "A quarter of the data is below the lower",
    "   quartile, a quarter above the upper one.",
    "   Half (50 %) is between them.",
    "#Percentages (stacked bars, pie charts)",
    "A share is the top minus the bottom of",
    "   its part of the bar.",
    "Totals not known: you cannot tell which",
    "   number is bigger, only which share.",
    "#Mistakes in a graph or chart",
    "The scale goes up in unequal steps, or",
    "   does not start at 0.",
    "No title, no labels on the axes.",
    "Bars with different widths or gaps.",
    "Frequency polygon: points not at the",
    "   middle of each class; last point joined",
    "   to the first.",
    "Cumulative frequency: points not at the",
    "   top end of each class.",
    "Histogram: height not frequency / width.",
    "#Grouped tables",
    "The values inside a class are not known:",
    "   the mean is an estimate, and all of a",
    "   class could be on one side of a value.", 0 };

static sci_field_t const st_none[1];         /* (a form with a table only) */
static sci_form_t const prob_forms[] = {
    SCI_FORM("Picking Counters", "probability tree diagram picking counters picks pick balls beads sweets cards pens socks discs marbles colour colours bag box red blue green yellow same colour different colours takes take taken at random without replacement not replaced replaces replaced puts back two three second both at least one once each more than left ratio x n expression in terms of show that quadratic even odd sum students",
        bag_f, NULL, .calc = counters, .grid = &bag_g, .note = "Type A, B, C: one row for each colour. Total in the bag: only if the question gives it.|One red and two blue: write 1 and 2 under Wanted, then Find: The Wanted column.|x red counters: x lots 1. 2x+3: how many 3, x lots 2.|If the probability is given it finds x, with the quadratic.|Cards 1 to 9, total even: A how many are even, B how many are odd."),
    SCI_FORM("Tree Diagram", "probability tree diagram branch branches independent events first second both happen at least one neither exactly one win wins lose late rain given that conditional complete the tree replaces passes fails",
        tree_f, NULL, .calc = tree, .note = "Along the branches multiply, between them add. Each pair of branches adds up to 1.|At least one is 1 - neither.|Leave P(second) if not empty when the first makes no difference (independent).|Counters from a bag: Picking Counters."),
    SCI_FORM("Probability Table", "probabilities sum to 1 add up to 1 total missing probability x spinner biased dice outcomes expected number of times mistake wrong counters discs in the bag work out",
        one_f, NULL, .calc = sum_one, .grid = &one_g, .note = "One row for each outcome. 2x: x lots 2. 2x-0.1: probability -0.1, x lots 2.|Blue twice as likely as green: x lots 2 and 1. A ratio 5:4 of what is left: x lots 5 and 4.|24 yellow with probability 0.16: put yellow in row 1 and 24 in How many in row 1."),
    SCI_FORM("Relative Frequency", "relative frequency probability estimate expected expect how many times trials spins spin rolls roll rolled dice coin flips spinner biased fair theoretical results table out of best estimate reliable experiment wins games land lands both times",
        rel_f, NULL, .calc = rel_freq, .note = "Relative frequency = times it happened / trials.|Expected number = probability x trials.|More trials give a better estimate of the probability.|Fair: every outcome has the same chance, 1/6 for a dice, 1/2 for a coin."),
    SCI_FORM("Venn Diagram", "venn diagram probability circles two three sets both neither only none all three use uses like likes study studies people students customers given that intersection union complement a or b a and b not independent complete the at random",
        venn_f, NULL, .calc = venn, .graph = venn_graph, .note = "The upside-down U sign is and: in both. The U sign is or: in one of them or in both. A' is not A.|8 use A and B but not C: the row A and B, not C.|All 20 who use C also use A or B: Only C is 0.|Given that A: only those in A count, divide by A."),
    SCI_FORM("Two-Way Table", "two way table two-way complete missing total rows columns probability given that at random boys girls students frequency tree",
        two_f, NULL, .calc = two_way, .grid = &two_g, .note = "Every row and every column adds up to its total.|Given that: only that row or column counts, divide by its total."),
    SCI_FORM("Pairs of Numbers", "probability cards card two dice spinner spinners total score sum product add adds multiply exactly difference possible outcomes sample space list pairs wins win game option chance picks at random equally likely double",
        pair_f, NULL, .calc = pairs, .grid = &pair_g, .note = "All the pairs, one by one: the ones that count over all of them.|Two dice: 1 to 6 in both sets.|Two cards from one set without putting back: Two from set 1.|To compare two games work out each probability and compare them as decimals."),
};
static sci_form_t const avg_forms[] = {
    SCI_FORM("Averages and Range", "average averages mean median mode range quartile quartiles interquartile list missing value unknown number frequency table fifth all five attendance work out total find x",
        avg_f, NULL, .calc = averages, .grid = &avg_g, .note = "A value is missing and the mean is given: type the others and the mean.|A frequency is missing: leave it empty and type the mean.|Mean x how many = total."),
    SCI_FORM("Combined Mean", "mean combined two groups boys girls class new value joins leaves average of all together total number overall missing mean",
        st_none, NULL, .calc = combined, .grid = &sta_comb_g, .note = "How many x mean = total. The totals add up, the means don't.|A new person joins: group 1 the old ones, group 2 how many 1.|Someone leaves: Together is everyone, group 1 the ones who stay, group 2 how many 1."),
    SCI_FORM("Mean of Grouped Data", "mean estimate grouped table estimate of the mean midpoint midpoints midpoint fx modal class class interval median in which class frequency polygon average hourly more than percentage employees frequency",
        gm_f, NULL, .calc = grouped_mean, .grid = &gm_g, .graph = polygon_graph, .note = "The middle of each class x its frequency, added up, then divided by the total frequency.|From can stay empty after the first row: it is the last To.|TOOLS, Graph on the result: the frequency polygon.", .list = "Grouped Mean"),
    SCI_FORM("Cumulative Frequency", "cumulative frequency graph curve table complete draw median quartile quartiles interquartile range estimate how many more than greater less than weight grouped",
        cf_f, NULL, .calc = cumulative, .grid = &cf_g, .graph = cf_graph, .note = "Plot at the top end of each class, not the middle.|Median: read across at half of the total. Quartiles: at a quarter and three quarters.|More than: the total minus what you read at that value.", .list = "Cumulative Freq."),
    SCI_FORM("Histogram", "histogram frequency density unequal class width widths area bar bars height draw complete estimate how many between total number median runners less than in terms of n grouped",
        hs_f, NULL, .calc = histogram, .grid = &hs_g, .graph = hist_graph, .note = "Frequency density = frequency / class width. Frequency = width x density: the area of the bar.|No scale on the drawing: type the heights in cm or squares, and the frequency of one bar you know.|A part of a class: its width x the density."),
    SCI_FORM("Box Plot", "box plot box plots lowest least shortest smallest minimum highest greatest longest maximum value lower quartile median upper quartile interquartile range iqr draw compare distributions distribution comparison consistent spread",
        box_f, NULL, .calc = box_plot, .grid = &box_g, .graph = box_graph, .note = "Type what the question gives; the rest is worked out. Upper quartile = lower quartile + interquartile range.|A second box plot: the column Second. Then it compares them.|Half of the data is in the box, a quarter in each whisker."),
    SCI_FORM("Pie Chart", "pie chart angle angles sector sectors degrees draw number of people total represent represents sample crowd estimate more than vote percentage",
        pie_f, NULL, .calc = pie, .grid = &pie_g, .note = "Angle = number / total x 360. Measure the angles if they are not given.|Numbers to draw it: type only the numbers.|132 more in one sector than in another: put those two in rows 1 and 2.|A sample scaled up to a crowd: the angles and the total of the crowd. It assumes the sample is typical."),
};
static sci_form_t const samp_forms[] = {
    SCI_FORM("Capture, Recapture", "capture recapture estimate population number of fish birds animals tagged marked mark lake pond caught catches released assumption assume total",
        cap_f, NULL, .calc = capture, .note = "Marked / all = marked in the sample / sample.|It assumes that none were born, died, came or left, that marks stay on and that they mixed again."),
    SCI_FORM("Stratified Sample", "stratified sample sampling size group groups each year proportion of the sample how many from strata population survey",
        str_f, NULL, .calc = stratified, .grid = &str_g, .note = "Each group: its number / all x the sample size."),
    SCI_FORM("Index Numbers", "index number index numbers base year price now relative change since rpi cpi",
        idx_f, NULL, .calc = index_no, .note = "The base year is 100. 108 is 8 % more than then, 95 is 5 % less."),
    { .name = "Samples and Estimates", .keys = "sample random biased bias unbiased representative reason why not useful survey fair estimate best estimate reliable better trials criticise criticism assumption larger improve claim whole number wrong must be unreliable", .page = samp_p, .list = "Sample Estimates" },
    { .name = "Scatter Graphs", .keys = "scatter graph graphs diagram correlation positive negative none outlier line of best fit best fit extrapolate extrapolation reliable relationship describe reason gradient represent", .page = scat_p },
    { .name = "Charts and Averages", .keys = "cannot tell stacked bar compare average best average why mean median not extreme criticism method per day mistake mistakes wrong graph chart misleading frequency polygon scale quartile half share of the data between quartiles grouped data estimate reason", .page = chart_p, .list = "Chart Averages" },
};
#define GCSE_STAT SCI_GROUP("Probability", prob_forms), SCI_GROUP("Averages and Charts", avg_forms, .list = "Averages, Charts"), SCI_GROUP("Samples, Estimates", samp_forms),
