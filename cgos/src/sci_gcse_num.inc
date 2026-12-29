/* CG100+: GCSE Maths, number, ratio, proportion, percentages, bounds (inside sci_gcse.c; sci.h says how to add a form): GCSE words and GCSE methods only.
   Its fields, equations and calcs, then its groups of forms, listed in GCSE_NUM. Its cases: tests/sci_gcse_num_cases.py
   Answers are exact while they can be (12800, 17.36); one that goes on is shown to 3 s.f. (money: 2 d.p.) with more of it beside. */

//--- Numbers as a GCSE answer writes them -----------------------------------------------------

/* whole numbers in full; others up to 7 figures or, st, as the statistics write them: 5 figures, 2 decimals from 1000 up */
static char const *g_num(double v, bool st)
{
    static char t[40][32];                  /* (the text stays for 40 calls: one held longer is copied) */
    static int k;
    double a = fabs(v);
    char *o = t[k = (k + 1) % 40];
    if(a < 1e13 && fabs(v - round(v)) <= (st ? 1e-10 * (a > 1 ? a : 1) : 1e-11 * a)) snprintf(o, sizeof t[0], "%.0f", round(v) + 0.0);
    else if(st && a >= 1e3) snprintf(o, sizeof t[0], "%.2f", v * (1 + 1e-13));
    else snprintf(o, sizeof t[0], "%s", sci_n(v, st ? 0 : -7));
    return o;
}
static char const *nn(double v) { return g_num(v, false); }
static char const *g_brk(double v, char const *s)       /* after a sign: a negative in brackets */
{
    static char t[8][36];
    static int k;
    if(!(v < 0)) return s;
    k = (k + 1) & 7;
    snprintf(t[k], sizeof t[0], "(%s)", s);
    return t[k];
}
/* sci_fail with both lines in one text: one address less a call */
static bool g_fail(char const *two) { return sci_fail(two, two + strlen(two) + 1); }
static char const *st_n(double v);
/* sci_line with numbers in it: %N a double as nn writes it, %S as st_n does; %s %c %d %ld as they are */
/* %N a number, %S one as the statistics write it; %{a*s(B)} a sum worked out from the values by letter (g_e, sci_gcse_geo.inc),
   %[a*b] one as the statistics write it, %<a> a probability */
static double gv[128], g_e(char const *);
static char const *gp;
static void g_get(char const *), g_let(char const *);
static int g_un(char const *);
static char const *st_p(double);
static void g_ln(char const *f, ...)
{
    char t[240], b[24];
    int n = 0;
    va_list a;
    va_start(a, f);
    for(; *f; f++) {
        char const *s = b;
        b[0] = *f; b[1] = 0;
        if(*f == '%') switch(*++f) {
            case '{': s = nn(g_e(f + 1)); f = gp; break;
            case '[': s = st_n(g_e(f + 1)); f = gp; break;
            case '<': s = st_p(g_e(f + 1)); f = gp; break;
            case 'N': s = nn(va_arg(a, double)); break;
            case 'S': s = st_n(va_arg(a, double)); break;
            case 's': s = va_arg(a, char const *); break;
            case 'c': b[0] = (char)va_arg(a, int); break;
            case 'd': snprintf(b, sizeof b, "%d", va_arg(a, int)); break;
            case 'l': f++; snprintf(b, sizeof b, "%ld", va_arg(a, long)); break;
            default: ;                      /* %% */
        }
        while(*s && n < 239) t[n++] = *s++;
        if(*s) sci_over = true;
    }
    va_end(a);
    t[n] = 0;
    sci_line("%s", t);
}
static char const *nb(double v) { return g_brk(v, nn(v)); }
static char const *n_std(double v)          /* standard form, as a line draws it */
{
    static char t[4][48];
    static int k;
    char b[40];
    k = (k + 1) & 3;
    snprintf(b, sizeof b, "%.9e", v);        /* (10 figures; its own rounding keeps 9.99.. below 10) */
    char *x = strchr(b, 'e');
    int e = atoi(x + 1);
    *x = 0;
    int n = (int)strlen(b);
    while(b[n - 1] == '0') b[--n] = 0;
    if(b[n - 1] == '.') b[--n] = 0;
    snprintf(t[k], sizeof t[0], "%s" S_X SPOW("10", "%d"), b, e);
    return t[k];
}
static double n_sf(double v, int n)         /* v to n significant figures */
{
    if(!v) return 0;
    double p = pow(10, n - 1 - floor(log10(fabs(v)) + 1e-12));
    return round(v * p * (1 + 1e-13)) / p;
}
static void n_answer(char const *name, double v, char const *unit, bool money)
{
    int e = v ? (int)floor(log10(fabs(v)) + 1e-12) + 1 : 1, n = 1;
    while(n < 9 && fabs(n_sf(v, n) - v) > 1e-10 * fabs(v)) n++;
    bool exact = n < 9;
    if(money && fabs(v) >= 0.01 && fabs(v - round(v)) > 1e-9) sci_ans(name, v, unit, -2);
    else if(exact) sci_ans(name, v, unit, n > e ? n : e);
    else if(fabs(v) >= 100) sci_ans(name, v, unit, -2);
    else sci_ans(name, v, unit, 3);
}
static void n_ans(char const *name, double v, char const *unit) { n_answer(name, v, unit, false); }
static void n_ans0(char const *name, double v) { n_ans(name, v, ""); }
static void n_money(char const *name, double v) { n_answer(name, v, "", true); }
static void n_m(char const *name, char const *e) { n_money(name, g_e(e)); }
static void n_a(char const *name, char const *e) { n_ans0(name, g_e(e)); }
static void n_pc(char const *name, char const *e) { n_ans(name, g_e(e), "%"); }

/* a sum typed in a field is a step: "Volume=1000-700=300" */
static void n_sum_k(char sym, char const *name, double k) { char const *t = sci_sum(sym); if(t) g_ln("%s=%s=%N", name, t, sci_v(sym) / k); }   /* (k: its unit) */
static void n_sum(char sym, char const *name) { n_sum_k(sym, name, 1); }

/* 0.05 on a % row is 0.05 %, not 5 %: said by the answer */
static void n_low(char const *name, double p)
{
    if(p > 0 && p < 1) sci_check("%s: %s %% is less than 1 %%. Type %s for %s %%", name, nn(p), nn(p * 100), nn(p * 100));
}

static long n_gcd(long a, long b) { while(b) { long t = a % b; a = b; b = t; } return a < 0 ? -a : a; }
/* v as p/q, q up to 100000; false: none */
/* v as p/q, q up to most and p up to 20,000 times that; false: none */
static bool g_frac(double v, double tol, double off, double most, double *p, double *q)
{
    double a = fabs(v), x = a, h0 = 0, h1 = 1, k0 = 1, k1 = 0;
    for(int i = 0; i < 24 && a <= 1e9; i++) {
        double f = floor(x + 1e-9), h = f * h1 + h0, k = f * k1 + k0;
        if(k > most || h > most * 2e4) return false;
        h0 = h1; h1 = h; k0 = k1; k1 = k;
        if(fabs(h1 / k1 - a) <= tol * (a + off)) { *p = v < 0 ? -h1 : h1; *q = k1; return true; }
        x = 1 / (x - f);
    }
    return false;
}
static bool n_frac(double v, long *p, long *q)
{
    double a, b;
    if(!g_frac(v, 1e-11, 1e-6, 1e5, &a, &b)) return false;
    *p = (long)a; *q = (long)b;
    return true;
}
static char const *n_fr(double v)           /* a fraction, or the decimal when it is none */
{
    static char t[4][40];
    static int k;
    long p, q;
    k = (k + 1) & 3;
    if(!n_frac(v, &p, &q) || q == 1) snprintf(t[k], sizeof t[0], "%s", nn(v));
    else snprintf(t[k], sizeof t[0], "%s" SFRAC("%ld", "%ld"), p < 0 ? "-" : "", p < 0 ? -p : p, q);
    return t[k];
}
/* the parts of a ratio as the smallest whole numbers; false: they are none */
static bool n_whole(double *v, int n)
{
    double least = 0;
    for(int i = 0; i < n; i++) if(v[i] > 0 && (!least || v[i] < least)) least = v[i];
    if(!least) return false;
    for(int m = 1; m <= 20000; m++) {
        bool ok = true;
        for(int i = 0; i < n && ok; i++) { double x = v[i] / least * m; ok = fabs(x - round(x)) < 1e-8 * (x + 1); }
        if(ok) { for(int i = 0; i < n; i++) v[i] = round(v[i] / least * m); return true; }
    }
    return false;
}
static char const *n_ratio(double const *v, int n)
{
    static char t[4][72];
    static int k;
    int o = 0;
    k = (k + 1) & 3;
    t[k][0] = 0;
    for(int i = 0; i < n && o < 50; i++) o += snprintf(t[k] + o, sizeof t[0] - o, "%s%s", i ? " : " : "", nn(v[i]));
    return t[k];
}
static void n_ratio_ans(char const *name, double const *v, int n)
{
    double w[5];
    memcpy(w, v, n * sizeof *w);
    bool ok = n_whole(w, n);
    if(strcmp(n_ratio(v, n), n_ratio(w, n))) sci_line("%s=%s=%s", name, n_ratio(v, n), n_ratio(w, n));
    sci_ans_text(name, n_ratio(ok ? w : v, n));
}

//--- Percentages --------------------------------------------------------------------------------

/* 1/6 typed for a %: the fraction of the whole, 16.67 % */
static double n_part(char const *t, double p)
{
    if(!strchr(t, 0xb9) || (int)p) return p;
    sci_check("!%s taken as %s %%", t, nn(p * 100));
    return p * 100;
}
static sci_field_t const pch_f[] = {
    { 'C', "It is", NULL, NULL, 0, .opts = "An increase|A decrease" },
    { 'S', "Original amount", NULL, NULL, SF_POS },
    { 'P', "Percentage", NULL, SU_PC, SF_GE0 },
    { 'E', "New amount", NULL, NULL, SF_GE0 },
};
static bool percent_change(void)
{
    g_get("SPE");
    int un = g_un("SPE");
    if(un > 1) return g_fail("Not enough values\0" "Fill in two of the three");
    if(!un) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    double P = gv['P'] = n_part(sci_typed('P'), gv['P']);
    bool down = sci_opt('C') == 1, s = !isnan(gv['S']);
    n_sum('S', "Original amount");
    n_sum('E', "New amount");
    if(isnan(P)) {
        g_let("d=E-S;b=a(d)");
        if(gv['d'] == 0) return g_fail("There is no change\0" "The two amounts are the same");
        down = gv['d'] < 0;
        g_ln(down ? "Change=%{S}-%{E}=%{b}" : "Change=%{E}-%{S}=%{b}");
        g_ln("Percentage %s=" SFRAC("change", "original") S_X "100", down ? "decrease" : "increase");
        g_ln("  =" SFRAC("%{b}", "%{S}") S_X "100=%{b/S*100} %%");
        n_pc(down ? "Percentage decrease" : "Percentage increase", "b/S*100");
        n_m(down ? "Amount taken off" : "Amount added", "b");
        if(gv['E'] > 0) {                       /* the way back is another percentage (as is less in the box for the same price) */
            sci_ans("To go back (%)", g_e("b/E*100"), down ? "% more" : "% less", -2);
            g_ln("Back to %{S}: " SFRAC("%{b}", "%{E}") S_X "100=%{b/E*100} %% of the new amount");
        }
        return true;
    }
    n_low("Percentage", P);
    if(down && P >= 100) return g_fail("Percentage\0" "A decrease must be less than 100 %");
    g_let(down ? "m=1-P/100" : "m=1+P/100");
    g_ln("100 %%%s%{P} %%=%{100*m} %%, so multiply by %{m}", down ? "-" : "+");
    if(s) {
        g_let("E=S*m");
        g_ln("New amount=%{S}" S_X "%{m}=%{E}");
        n_m("New amount", "E");
    }
    else {
        g_let("S=E/m");
        g_ln("Original" S_X "%{m}=%{E}");
        g_ln("Original=" SFRAC("%{E}", "%{m}") "=%{S}");
        n_m("Original amount", "S");
    }
    g_let("d=a(E-S)");
    n_m(down ? "Amount taken off" : "Amount added", "d");
    double d = gv['d'], found = gv[s ? 'E' : 'S'];
    if(fabs(round(100 * gv['E']) - round(100 * gv['S'])) != round(100 * d) && fabs(d - round(d)) > 1e-9 && d >= 0.01 && found >= 0.01)
        sci_check("Each rounded on its own: they are %s and %s", nn(found), nn(d));
    sci_check("Counted as %s of %s %%", down ? "a decrease" : "an increase", nn(P));
    if(found >= 1e5) sci_check("In standard form: %s", n_std(found));
    return true;
}

static sci_field_t const pof_f[] = {
    { 'W', "Whole amount (100 %)", NULL, NULL, SF_POS, .ph = "(after \"of\")" },
    { 'P', "Percentage", NULL, SU_PC, SF_GE0 },
    { 'M', "Part", NULL, NULL, SF_GE0, .ph = "(\"is .. % of\")" },
    { 'D', "Another % of the whole", NULL, SU_PC, SF_GE0, .ph = "(none)" },
    { 'Q', "Then % of that part", NULL, SU_PC, SF_POS, .ph = "(none)" },
    { 'K', "Then multiply by", NULL, NULL, SF_POS, .ph = "(nothing)" },
};
static bool percent_of(void)
{
    g_get("WPM");
    int un = g_un("WPM");
    if(un > 1) return g_fail("Not enough values\0" "Fill in two of: whole, percentage, part");
    if(!un) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    n_sum('W', "Whole");
    n_sum('M', "Part");
    gv['P'] = n_part(sci_typed('P'), gv['P']);
    n_low("Percentage", gv['P']);
    if(isnan(gv['M'])) {
        g_let("M=W*P/100");
        g_ln("%{P} %% of %{W}=" SFRAC("%{P}", "100") S_X "%{W}=%{M}");
        n_a("Part", "M");
    }
    else if(isnan(gv['P'])) {
        g_let("P=M/W*100");
        g_ln("Percentage=" SFRAC("part", "whole") S_X "100=" SFRAC("%{M}", "%{W}") S_X "100=%{P} %%");
        n_pc("Percentage", "P");
    }
    else {
        if(!gv['P']) return g_fail("Percentage\0" "must be more than 0");
        g_let("W=M/P*100");
        g_ln("%{P} %% is %{M}, so 1 %% is " SFRAC("%{M}", "%{P}") "=%{M/P}");
        g_ln("100 %% is %{M/P}" S_X "100=%{W}");
        n_a("Whole amount (100 %)", "W");
    }
    g_let("r=M");
    if(sci_has('D')) {
        gv['D'] = sci_v('D');
        g_let("o=W*D/100;d=a(M-o)");
        n_low("Another %", gv['D']);
        g_ln("%{D} %% of %{W}=" SFRAC("%{D}", "100") S_X "%{W}=%{o}");
        g_ln(gv['M'] > gv['o'] ? "Difference: %{M}-%{o}=%{d}" : "Difference: %{o}-%{M}=%{d}");
        n_a("The other part", "o");
        n_a("Difference", "d");
    }
    if(sci_has('Q')) {
        gv['Q'] = sci_v('Q');
        n_low("Then %", gv['Q']);
        g_ln("%{Q} %% of %{r}=" SFRAC("%{Q}", "100") S_X "%{r}=%{r*Q/100}");
        g_ln("As a %% of the whole: %{P/100}" S_X "%{Q/100}=%{P*Q/10000}, that is %{P*Q/100} %%");
        g_let("r=r*(Q/100)");
        n_pc("Percentage of the whole", "P*Q/100");
    }
    if(sci_has('K')) {
        gv['K'] = sci_v('K');
        n_sum('K', "Multiply by");
        g_ln("%{r}" S_X "%{K}=%{r*K}");
        g_let("r=r*K");
    }
    if(gv['r'] != gv['M']) n_a("In the end", "r");
    return true;
}

/* a percentage change again and again: the rows in order, forwards or back */
static sci_grid_t const grow_g = { 6, 4, { "Each year", "by %", "Years", "Then + or -" }, "snnn", .sides = "Increase|Decrease" };
static sci_field_t const grow_f[] = {
    { 'F', "Find", NULL, NULL, 0, .opts = "End value|Start value|Percentage rate|How many years" },
    { 'S', "Start value", NULL, NULL, SF_POS, .when = 'F', .on = 13 },
    { 'E', "End value", NULL, NULL, SF_POS, .when = 'F', .on = 14 },
    { 'G', "And after (years)", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(no)", .when = 'F', .on = 4 },
    { 'U', "A rate like 1.13 is", .opts = "(choose)|a percentage: 1.13 %|the multiplier: x1.13" },
};
typedef struct { double m, r, n, add; bool down; } nrow_t;
static double grow_end(nrow_t const *w, int n, double v, int open, double rate)
{
    for(int i = 0; i < n; i++) {
        double m = i == open ? 1 + rate : w[i].m;
        if(w[i].add) for(int k = 0; k < (int)w[i].n; k++) v = v * m + w[i].add;
        else v *= pow(m, w[i].n);
    }
    return v;
}
static void grow_row(nrow_t const *q) { gv['r'] = q->r; gv['m'] = q->m; gv['n'] = q->n; gv['a'] = q->add; gv['w'] = pow(q->m, q->n); }
static void grow_by(void)               /* "25000x1.06^3=29775.4": v becomes t */
{
    g_let("t=v*w");
    g_ln(gv['n'] == 1 ? "%{v}" S_X "%{m}=%{t}" : "%{v}" S_X SPOW("%{m}", "%{n}") "=%{t}");
}
static bool growth(void)
{
    nrow_t w[6];
    int n = 0, open = -1, find = sci_opt('F');
    bool ones = false, last = false;
    for(int r = 0; r < 6; r++) {
        if(!sci_cell(r, 1)[0] && !sci_cell(r, 2)[0] && !sci_cell(r, 3)[0]) continue;
        nrow_t *q = &w[n];
        q->down = sci_cell(r, 0)[0] == '1';
        q->r = sci_num(r, 1);
        if(sci_opt('U') != 2) q->r = n_part(sci_cell(r, 1), q->r);
        q->n = isnan(sci_num(r, 2)) ? 1 : sci_num(r, 2);
        q->add = isnan(sci_num(r, 3)) ? 0 : sci_num(r, 3);
        last = !isnan(sci_num(r, 2));
        if(!last && find != 3) ones = true;
        if(isnan(q->r)) {
            if(find != 2) return g_fail("by %\0" "Fill in the percentage of each row");
            if(open >= 0) return g_fail("Too many unknowns\0" "Leave one percentage empty");
            open = n;
        }
        if(q->r < 0) { q->r = -q->r; q->down = !q->down; }
        if(q->n < 1 || q->n != floor(q->n) || q->n > 1000) return g_fail("Years\0" "must be 1, 2, 3 ...");
        if(sci_opt('U') == 2 && !isnan(q->r)) {         /* every row's a multiplier */
            if(q->r > 10) return g_fail("by %\0" "You chose multipliers: 1.2 for 20 % more");
            if(q->down && q->r > 1) return g_fail("A decrease\0" "has a multiplier less than 1");
            q->down = q->r < 1;
            q->r = fabs(q->r - 1) * 100;
        }
        if(q->down && q->r >= 100) return g_fail("by %\0" "A decrease must be less than 100 %");
        q->m = q->down ? 1 - q->r / 100 : 1 + q->r / 100;
        if(q->r > .5 && q->r < 2 && q->r != 1) {        /* 1.13: 1.13 %, or 13 % more? */
            if(!sci_opt('U')) return g_fail("Is it a % or a multiplier?\0" "Choose at: A rate like 1.13 is");
        }
        n++;
    }
    if(!n && find == 2) { w[0] = (nrow_t){ .m = NAN, .r = NAN, .n = 1 }; n = 1; open = 0; ones = true; }
    if(!n) return g_fail("Not enough values\0" "Fill in the percentage and the years");
    bool times = find == 3 && !sci_has('S');        /* "how long to double": from 1 to 2 */
    for(int i = 0; i < n; i++) times &= !w[i].add;
    if(find != 1 && !times && !sci_has('S')) return g_fail("Not enough values\0" "Fill in the start value");
    if(find != 0 && !sci_has('E')) return g_fail("Not enough values\0" "Fill in the end value");
    double S = times ? 1 : sci_v('S'), E = sci_v('E');
    gv['S'] = S; gv['E'] = E;
    if(times) sci_check("No start value: it starts as 1, so the end value is how many times as much (2: doubled)");
    if(ones) sci_check("Years left empty count as 1");
    for(int i = 0; i < n; i++) if(w[i].add && w[i].n > 1) { sci_check("%s%s after each year, not only at the end", w[i].add > 0 ? "+" : "", nn(w[i].add)); break; }
    if(find != 2 || open < 0) for(int i = 0; i < n; i++) {
        bool seen = false;
        for(int j = 0; j < i; j++) seen |= w[j].m == w[i].m;
        grow_row(&w[i]);
        if(!seen) g_ln("%s of %{r} %%: multiply by 1%c" SFRAC("%{r}", "100") "=%{m}", w[i].down ? "Decrease" : "Increase", w[i].down ? '-' : '+');
    }
    int l = 0;
    if(find == 0) {
        g_let("v=S");
        for(int i = 0; i < n; i++) {
            grow_row(&w[i]);
            if(!w[i].add) { grow_by(); g_let("v=t"); continue; }
            for(int k = 0; k < (int)w[i].n; k++) {
                g_let("t=v*m+a");
                if(l++ < 12) g_ln("%{v}" S_X "%{m}%s%{a}=%{t}", w[i].add > 0 ? "+" : "");
                g_let("v=t");
            }
        }
        n_m("End value", "v");
        n_m(gv['v'] < S ? "Decrease in total" : "Increase in total", "a(v-S)");
        if(gv['v'] < 0) sci_check("The amount runs out before the end");
        return true;
    }
    if(find == 1) {
        g_let("v=E");
        g_ln("Work back from %{E}:");
        for(int i = n - 1; i >= 0; i--) {
            grow_row(&w[i]);
            if(!w[i].add) {
                g_let("t=v/w");
                g_ln(w[i].n == 1 ? SFRAC("%{v}", "%{m}") "=%{t}" : SFRAC("%{v}", SPOW("%{m}", "%{n}")) "=%{t}");
                g_let("v=t");
                continue;
            }
            for(int k = 0; k < (int)w[i].n; k++) {
                g_let("t=v-a;u=t/m");
                if(l++ < 12) {
                    g_ln("%{v}%c%{a(a)}=%{t}", w[i].add < 0 ? '+' : '-');
                    g_ln(SFRAC("%{t}", "%{m}") "=%{u}");
                }
                g_let("v=u");
            }
        }
        if(!(gv['v'] > 0)) return g_fail("Check the values:\0" "The start value would be 0 or less");
        n_m("Start value", "v");
        return true;
    }
    if(find == 2) {
        if(open < 0) { if(n > 1) return g_fail("Nothing to find\0" "Leave the % you want empty"); open = 0; sci_check("The percentage typed was not used"); }
        double r;
        if(n == 1 && !w[0].add) {
            gv['n'] = w[0].n;
            r = (gv['m'] = pow(E / S, 1 / w[0].n)) - 1;
            if(w[0].n == 1) g_ln("Multiplier=" SFRAC("%{E}", "%{S}") "=%{m}");
            else {
                g_ln("%{S}" S_X SPOW("m", "%{n}") "=%{E}");
                g_ln(SPOW("m", "%{n}") "=" SFRAC("%{E}", "%{S}") "=%{E/S}");
                g_ln("m=" SPOW("%{E/S}", SFRAC("1", "%{n}")) "=%{m}");
            }
        }
        else {
            double lo = -0.999, hi = 10;
            if((grow_end(w, n, S, open, lo) - E) * (grow_end(w, n, S, open, hi) - E) > 0) return g_fail("Check the values:\0" "No percentage gives that end value");
            for(int k = 0; k < 100; k++) { double m = (lo + hi) / 2; if(grow_end(w, n, S, open, m) < E) lo = m; else hi = m; }
            r = (lo + hi) / 2;
            gv['m'] = 1 + r;
            g_ln("Found by trial: with a multiplier of %{m} the end value is %{E}");
        }
        gv['r'] = fabs(r) * 100;
        g_ln("%{m} is %s of %{r} %%", r < 0 ? "a decrease" : "an increase");
        n_pc(r < 0 ? "Decrease each year" : "Increase each year", "r");
        /* (a fall must be smaller to stay above it) */
        double t = (r < 0 ? floor(-r * 1000 + 1e-7) : ceil(r * 1000 - 1e-7)) / 10;
        if(fabs(t - fabs(r) * 100) > 1e-7) g_ln("Only if it must be at least %N: %N %%, to 1 d.p.", E, t);
        if(sci_has('G')) {
            grow_row(&(nrow_t){ .m = gv['m'], .n = sci_v('G') });
            g_let("v=S");
            grow_by();
            char b[32];
            snprintf(b, sizeof b, "After %s years", nn(gv['n']));
            n_m(b, "t");
        }
        return true;
    }
    /* how many years: year by year, the last row goes on */
    double v = S, was = v;
    int year = 0;
    for(int i = 0; i < n - 1; i++) { v = grow_end(&w[i], 1, v, -1, 0); year += (int)w[i].n; }
    nrow_t const *q = &w[n - 1];
    if(last) sci_check("Not used: the years in the last row");
    bool up = E > v;
    if((up && v >= E) || (!up && v <= E)) return g_fail("Check the values:\0" "It is there at the start");
    char text[8][64];
    int kept = 0;
    for(int k = 0; k < 1000; k++) {
        double t = v * q->m + q->add;
        year++;
        snprintf(text[kept++ % 8], sizeof text[0], "Year %d: %s" S_X "%s%s%s=%s", year, sci_n(v, -7), nn(q->m), q->add > 0 ? "+" : "", q->add ? nn(q->add) : "", sci_n(t, -7));
        was = v;
        v = t;
        if(up ? v >= E * (1 - 1e-12) : v <= E * (1 + 1e-12)) {
            if(kept > 8) sci_line("Go on year by year:");
            for(int j = kept > 8 ? kept - 8 : 0; j < kept; j++) sci_line("%s", text[j % 8]);
            g_ln("After %d years it is %s %N, after %d it is not.", year, up ? "at least" : "at most", E, year - 1);
            n_ans0("Years", year);
            if(up && !q->add) sci_line("A bigger multiplier would get there in the same time or sooner, a smaller one in the same time or later.");
            n_money("Value then", v);
            n_money("A year before", was);
            return true;
        }
        if(up ? t <= was : t >= was) break;
    }
    return g_fail("It never gets there\0" "Check the change and the end value");
}

static sci_field_t const simp_f[] = {
    { 'P', "Amount invested", "P", NULL, SF_POS },
    { 'R', "Rate each year", "R", SU_PC, SF_POS },
    { 'T', "Years", "T", NULL, SF_POS },
    { 'I', "Interest", "I", NULL, SF_POS },
    { 'A', "Total at the end", "Total", NULL, SF_POS },
};
static bool simple_interest(void)
{
    static char const l[] = "PRTIA", year[] = "Interest in 1 year=" SFRAC("%{R}", "100") S_X "%{P}=%{P*R/100}", yearly[] = "Interest in 1 year=" SFRAC("%{I}", "%{T}") "=%{I/T}";
    g_get(l);
    bool un[5];                             /* P R T I A: not given */
    for(int i = 0; i < 5; i++) un[i] = isnan(gv[(int)l[i]]);
    if(!g_un(l)) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    if(fabs(g_e("P+I-A")) > 0.01) return g_fail("The values don't agree\0" "Total=amount invested+interest");
    if(!un[4] && !un[0] && un[3]) { g_let("I=A-P"); g_ln("Interest=%{A}-%{P}=%{I}"); if(gv['I'] <= 0) return g_fail("Total at the end\0" "must be more than the amount invested"); }
    if(!un[4] && !un[3] && un[0]) { g_let("P=A-I"); g_ln("Amount invested=%{A}-%{I}=%{P}"); if(gv['P'] <= 0) return g_fail("Total at the end\0" "must be more than the interest"); }
    if(!g_un("PRT")) {
        g_let("i=P*R*T/100");
        if(fabs(g_e("i-I")) > 0.01) return g_fail("The values don't agree\0" "Interest=amount" S_X "rate" S_X "years");
        if(isnan(gv['I'])) {
            g_ln(year);
            g_ln("Interest=%{P*R/100}" S_X "%{T}=%{i}");
            g_let("I=i");
        }
    }
    else if(!g_un("PIT")) { g_let("R=I/P/T*100"); g_ln(yearly); g_ln("Rate=" SFRAC("%{I/T}", "%{P}") S_X "100=%{R} %%"); }
    else if(!g_un("PIR")) { g_let("T=I/(P*R/100)"); g_ln(year); g_ln("Years=" SFRAC("%{I}", "%{P*R/100}") "=%{T}"); }
    else if(!g_un("RTI")) { g_let("P=I/(R*T/100)"); g_ln("Interest is %{R}" S_X "%{T}=%{R*T} %% of the amount"); g_ln("Amount invested=" SFRAC("%{I}", "%{R*T}") S_X "100=%{P}"); }
    else if(!g_un("RTA")) {
        g_let("m=100+R*T;P=A/m*100;I=A-P");
        g_ln("Total is 100+%{R}" S_X "%{T}=%{m} %% of the amount invested");
        g_ln("Amount invested=" SFRAC("%{A}", "%{m}") S_X "100=%{P}");
    }
    else return g_fail("Not enough values\0" "Fill in three (or the total and two)");
    if(isnan(gv['A'])) { g_let("A=P+I"); g_ln("Total=%{P}+%{I}=%{A}"); }
    if(un[3]) n_m("Interest", "I");
    if(un[4]) n_m("Total at the end", "A");
    if(un[0]) n_m("Amount invested", "P");
    if(un[1]) n_pc("Rate each year", "R");
    if(un[2]) n_a("Years", "T");
    sci_check("Simple interest: the same amount each year");
    return true;
}

static sci_field_t const tax_f[] = {
    { 'Y', "Salary (income)", "Salary", NULL, SF_POS },
    { 'A', "Tax: 0 % of the first", "tax-free part", NULL, SF_GE0 },
    { 'P', "Tax: % of the rest", NULL, SU_PC, SF_PCT | SF_POS },
    { 'T', "Tax paid", NULL, NULL, SF_POS },
    { 'B', "2nd: 0 % of the first", NULL, NULL, SF_GE0, .ph = "(none)" },
    { 'Q', "2nd: % of the rest", NULL, SU_PC, SF_PCT | SF_POS, .ph = "(none)" },
    { 'U', "2nd: paid", NULL, NULL, SF_POS, .ph = "(none)" },
};
static bool tax(void)
{
    static char const s[2][4] = { "APT", "BQU" };
    static char const part[] = "Taxed part=" SFRAC("%{t}", "%{r}") S_X "100=%{t/r*100}";
    bool any = false;
    g_get("YAPTBQU");
    for(int k = 0; k < 2 && isnan(gv['Y']); k++) {
        if(g_un(s[k])) continue;
        g_let(k ? "b=B;r=Q;t=U" : "b=A;r=P;t=T");
        g_ln(part);
        g_let("Y=b+t/r*100");
        g_ln("Salary=%{b}+%{t/r*100}=%{Y}");
        n_m("Salary", "Y");
        any = true;
    }
    double Y = gv['Y'];
    if(isnan(Y)) return g_fail("Not enough values\0" "Salary, or all three of one tax");
    g_let("z=0");
    for(int k = 0; k < 2; k++) {
        int un = g_un(s[k]);
        if(k && un == 3) continue;
        g_let(k ? "b=B;r=Q;t=U;e=Y-B" : "b=A;r=P;t=T;e=Y-A");
        double b = gv['b'];
        bool hp = !isnan(gv['r']), ht = !isnan(gv['t']);
        if(un > 1) return sci_fail("Not enough values", k ? "2nd: fill in two of its three rows" : "Tax: fill in two of its three rows");
        if(b > Y) { if(hp && !ht) { g_ln("%{Y} is below %{b}: nothing to pay"); n_money(k ? "2nd: paid" : "Tax paid", 0); any = true; continue; } return g_fail("Check the values:\0" "The salary is below the tax-free part"); }
        if(!un) {
            if(fabs(g_e("e*r/100-t")) > 0.011) return sci_fail("The values don't agree", k ? "Check the 2nd tax" : "Check the tax paid");
        }
        else {
            any = true;
            if(!ht) {
                n_low(k ? "2nd: % of the rest" : "Tax: % of the rest", gv['r']);
                g_let("t=e*r/100");
                g_ln("%{Y}-%{b}=%{e}");
                g_ln("%{r} %% of %{e}=" SFRAC("%{r}", "100") S_X "%{e}=%{t}");
                n_m(k ? "2nd: paid" : "Tax paid", "t");
            }
            else if(!hp) {
                if(Y <= b) return g_fail("Check the values:\0" "Nothing is taxed");
                g_ln(SFRAC("%{t}", "%{Y}-%{b}") S_X "100=%{t/e*100} %%");
                n_pc(k ? "2nd: % of the rest" : "Tax: % of the rest", "t/e*100");
            }
            else {
                g_ln(part);
                g_let("f=Y-t/r*100");
                g_ln("Tax-free part=%{Y}-%{t/r*100}=%{f}");
                if(gv['f'] < -0.01) return g_fail("Check the values:\0" "More is taxed than the salary");
                n_m(k ? "2nd: 0 % of the first" : "Tax: 0 % of the first", "f");
            }
        }
        g_let("z=z+t");
    }
    if(!any) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    g_ln("Left to take home=%{Y}-%{z}=%{Y-z}");
    n_m("Left after this", "Y-z");
    return true;
}

static sci_form_t const percent_forms[] = {
    SCI_FORM("Percentage Change", "percentage percent change increase increased increases decrease decreased decreases reduce reduced reduction reverse original price cost before after sale discount off profit loss vat value new amount rise fall more less",
        pch_f, NULL, .calc = percent_change, .note = "The same money for less in the box: fill in the old and the new price; To go back is how much less.|Original price: leave it empty, fill in the percentage and the new amount.|Profit: original is the cost price, new is the selling price.|A quantity can be typed as a sum: 5+9.|More than one change: Repeated % Change."),
    SCI_FORM("Percentage of Amount", "percentage percent of an amount whole part difference between two percentages total out of people as a percentage score mark assumes assumption needed what percentage",
        pof_f, NULL, .calc = percent_of, .note = "68 % of 800 people, 2 cups each, 10.6 g a cup: whole 800, percentage 68, then multiply by 2" S_X "10.6.|80 % of the 70 % who said yes: whole 100, percentage 70, then 80 %.|To write 12 out of 50 as a percentage: part 12, whole 50.|x is 200 % of y: y is the whole, x the part.", .list = "% of an Amount"),
    SCI_FORM("Repeated % Change", "loses value compound interest percentage increase increases decrease decreases reduce reduced each every per year years annual rate growth grow decay depreciation depreciates value worth population expected number predicted after end invest invested investment investing account savings saves house car bank bonus withdraw withdrew took withdrawal start double doubled multiplier",
        grow_f, NULL, .calc = growth, .grid = &grow_g, .note = "One row for each rate, in the order they happen: 12.5 % for 1 year, then 10 % for 2 years.|A fall: OK on Increase makes it Decrease.|Then + or -: money put in (+) or taken out (-) after each year's change.|How many years: the last row goes on until the end value is reached. To double: no start value, end value 2.|A multiplier may be typed as it is: 1.13 is 13 % more."),
    SCI_FORM("Simple Interest", "simple interest invest invested investment savings account rate per year years total amount",
        simp_f, NULL, .calc = simple_interest),
    SCI_FORM("Income Tax", "tax income salary national insurance annual wage pay paid earn earns earnings allowance rest of first take home",
        tax_f, NULL, .calc = tax, .note = "0 % of the first 12570, 20 % of the rest: tax-free 12570, 20 %.|National Insurance goes in the 2nd rows."),
};

static sci_field_t const no_field[1];         /* a form with a table only */

//--- Ratio ----------------------------------------------------------------------------------------

static char const *const n_th[] = { "1st", "2nd", "3rd", "4th" };
/* the parts in rows A, B, C, D: how many (they must follow on); 0: said why not */
static int n_parts(double *v, char const *syms)
{
    int n = 0;
    for(int i = 0; syms[i]; i++) {
        if(!sci_has(syms[i])) continue;
        if(i != n) { g_fail("The ratio\0" "Fill in its parts from the first on"); return 0; }
        v[n++] = sci_v(syms[i]);
    }
    if(n < 2) { g_fail("Not enough values\0" "Fill in the ratio: at least two parts"); return 0; }
    return n;
}
#define PART(s, n, ...) { s, n, NULL, NULL, SF_POS, __VA_ARGS__ }
#define NO3 .ph = "(none)"

static sci_field_t const share_f[] = {
    PART('A', "Ratio: 1st part"),
    PART('B', "2nd part"),
    PART('C', "3rd part", NO3),
    PART('D', "4th part", NO3),
    { 'G', "The question gives", NULL, NULL, 0, .opts = "The total|The 1st share|The 2nd share|The 3rd share|The 4th share|Difference, 1st and 2nd|Difference, 1st and 3rd|Difference, 2nd and 3rd" },
    { 'V', "That amount", NULL, NULL, SF_POS },
    { 'P', "Only % of it shared", NULL, SU_PC, SF_POS | SF_PCT, .ph = "(all of it)", .when = 'G', .on = 1 },
    { 'N', "Each share split by", NULL, NULL, SF_POS, .ph = "(not split)" },
};
static bool share(void)
{
    double r[4];
    int n = n_parts(r, "ABCD"), g = sci_opt('G');
    if(!n) return false;
    if(!sci_has('V')) return sci_fail("Not enough values", g ? "Fill in the amount the question gives" : "Fill in the total");
    g_get("VN");
    n_sum('V', "Amount");
    char t[80] = "";
    gv['s'] = 0;
    for(int i = 0; i < n; i++) { gv['s'] += r[i]; snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", i ? "+" : "", nn(r[i])); }
    if(!g) {
        if(sci_has('P')) {
            gv['P'] = sci_v('P');
            g_ln("%{P} %% of %{V}=" SFRAC("%{P}", "100") S_X "%{V}=%{V*P/100}");
            g_let("V=V*(P/100)");
            n_a("Amount shared", "V");
            n_low("Only % of it shared", gv['P']);
        }
        g_let("q=s");
        g_ln("Parts in total=%s=%{q}", t);
    }
    else if(g <= 4) {
        if(g > n) return g_fail("The ratio\0" "It has no such part");
        gv['q'] = r[g - 1];
        g_ln("The %s share is %{q} parts", n_th[g - 1]);
    }
    else {
        static uint8_t const d[3][2] = { { 1, 0 }, { 2, 0 }, { 2, 1 } };
        int a = d[g - 5][0], b = d[g - 5][1];
        if(a >= n) return g_fail("The ratio\0" "It has no 3rd part");
        bool up = r[a] > r[b];
        gv['a'] = r[up ? a : b];
        gv['b'] = r[up ? b : a];
        g_let("q=a-b");
        if(!gv['q']) return g_fail("The two parts are equal\0" "Their difference is 0");
        g_ln("Difference=%{a}-%{b}=%{q} parts");
    }
    g_let("o=V/q");
    g_ln("1 part=" SFRAC("%{V}", "%{q}") "=%{o}");
    char b[40];
    for(int i = 0; i < n; i++) {
        gv['r'] = r[i];
        g_ln("%s share=%{r}" S_X "%{o}=%{r*o}", n_th[i]);
        snprintf(b, sizeof b, "%s share", n_th[i]);
        n_m(b, "r*o");
    }
    if(g) { g_ln("Total=%{s}" S_X "%{o}=%{s*o}"); n_m("Total", "s*o"); }
    if(sci_has('N')) for(int i = 0; i < n; i++) {
        gv['r'] = r[i];
        g_ln("%s share split: " SFRAC("%{r*o}", "%{N}") "=%{r*o/N}", n_th[i]);
        snprintf(b, sizeof b, "%s share \xb9 %s", n_th[i], nn(gv['N']));
        n_m(b, "r*o/N");
    }
    return true;
}

static sci_field_t const simr_f[] = {
    PART('A', "1st number"),
    PART('B', "2nd number"),
    PART('C', "3rd number", NO3),
    PART('D', "4th number", NO3),
};
static bool simplify_ratio(void)
{
    double r[4];
    int n = n_parts(r, "ABCD");
    if(!n) return false;
    char b[48];
    gv['s'] = 0;
    for(int i = 0; i < n; i++) { snprintf(b, sizeof b, "%s", n_th[i]); n_sum("ABCD"[i], b); gv['s'] += r[i]; }
    n_ratio_ans("Simplest form", r, n);
    if(n == 2) {
        gv['a'] = r[0];
        gv['b'] = r[1];
        g_ln("1 : n: " SFRAC("%{b}", "%{a}") "=%{b/a}");
        snprintf(b, sizeof b, "1 : %s", nn(g_e("b/a")));
        sci_ans_text("As 1 : n", b);
        g_ln("n : 1: " SFRAC("%{a}", "%{b}") "=%{a/b}");
        snprintf(b, sizeof b, "%s : 1", nn(g_e("a/b")));
        sci_ans_text("As n : 1", b);
        g_ln("1st as a %% of the 2nd=" SFRAC("%{a}", "%{b}") S_X "100=%{a/b*100} %%");
        g_ln("2nd as a %% of the 1st=" SFRAC("%{b}", "%{a}") S_X "100=%{b/a*100} %%");
        n_pc("1st as a % of the 2nd", "a/b*100");
        n_pc("2nd as a % of the 1st", "b/a*100");
    }
    for(int i = 0; i < n; i++) {
        gv['r'] = r[i];
        g_ln("%s out of the total=" SFRAC("%{r}", "%{s}") "=%s=%{r/s*100} %%", n_th[i], n_fr(g_e("r/s")));
        snprintf(b, sizeof b, "%s as a %% of the total", n_th[i]);
        n_pc(b, "r/s*100");
    }
    return true;
}

/* a : b and b : c, any two or three rows of up to four letters */
static sci_field_t const comb_f[] = { { 'T', "1st total=2nd total " S_X, NULL, NULL, SF_POS, .ph = "(no)" } };
static sci_grid_t const comb_g = { 4, 4, { "a", "b", "c", "d" }, "xxxx" };
static bool combine(void)
{
    double v[4] = { 0 };                    /* 0: not known yet */
    bool in[4] = { false }, used[4] = { false };
    int rows = 0, n = 0;
    for(int r = 0; r < 4; r++) {
        int k = 0;
        for(int c = 0; c < 4; c++) if(!isnan(sci_num(r, c))) { if(sci_num(r, c) <= 0) return g_fail("The ratios\0" "must be more than 0"); k++; in[c] = true; }
        if(!k) { used[r] = true; continue; }
        if(k < 2) return g_fail("Not enough values\0" "Each row is a ratio: two numbers or more");
        rows++;
        char l[32] = "", t[80] = "", m[80] = "";
        double w[4];
        int q = 0;
        for(int c = 0; c < 4; c++) if(!isnan(sci_num(r, c))) {
            snprintf(l + strlen(l), sizeof l - strlen(l), "%s%c", q ? " : " : "", 'a' + c);
            snprintf(m + strlen(m), sizeof m - strlen(m), "%s%s", q ? " : " : "", sci_cell(r, c));
            w[q++] = sci_num(r, c);
        }
        n_whole(w, q);
        snprintf(t, sizeof t, "%s", n_ratio(w, q));
        if(strcmp(m, t)) sci_line("%s=%s=%s", l, m, t); else sci_line("%s=%s", l, t);
    }
    if(rows < 2) return g_fail("Not enough values\0" "Type two ratios, one in each row");
    for(int r = 0; r < 4; r++) if(!used[r]) { for(int c = 0; c < 4; c++) if(!isnan(sci_num(r, c))) v[c] = sci_num(r, c); used[r] = true; break; }
    for(bool did = true; did; ) {
        did = false;
        for(int r = 0; r < 4; r++) {
            if(used[r]) continue;
            double k = 0;
            int at = 0;
            for(int c = 0; c < 4 && !k; c++) if(!isnan(sci_num(r, c)) && v[c]) { k = v[c] / sci_num(r, c); at = c; }
            if(!k) continue;
            sci_line("%c is in both: make its number the same", 'a' + at);
            for(int c = 0; c < 4; c++) if(!isnan(sci_num(r, c))) {
                double x = sci_num(r, c) * k;
                if(v[c] && fabs(v[c] - x) > 1e-9 * x) return g_fail("The ratios don't agree\0" "Check the numbers");
                v[c] = x;
            }
            used[r] = did = true;
        }
    }
    int lone = -1;
    for(int r = 0; r < 4; r++) if(!used[r]) { if(rows > 2 || !sci_has('T')) return g_fail("The ratios have no letter in common\0" "Fill in how the two totals compare"); lone = r; }
    if(lone >= 0) {                         /* a : b, c : d and a+b=2(c+d) */
        double s1 = 0, s2 = 0, T = sci_v('T'), k;
        char l1[16] = "", l2[16] = "";
        for(int c = 0; c < 4; c++) {
            if(v[c]) { s1 += v[c]; snprintf(l1 + strlen(l1), sizeof l1 - strlen(l1), "%s%c", l1[0] ? "+" : "", 'a' + c); }
            if(!isnan(sci_num(lone, c))) { s2 += sci_num(lone, c); snprintf(l2 + strlen(l2), sizeof l2 - strlen(l2), "%s%c", l2[0] ? "+" : "", 'a' + c); }
        }
        k = s1 / T / s2;
        g_ln("%s=%N parts, %s=%N parts", l1, s1, l2, s2);
        g_ln("%s=%N" S_X "(%s), so %s must be " SFRAC("%N", "%N") "=%N of the first parts", l1, T, l2, l2, s1, T, s1 / T);
        g_ln("Multiply the second ratio by " SFRAC("%N", "%N") "=%N", s1 / T, s2, k);
        for(int c = 0; c < 4; c++) if(!isnan(sci_num(lone, c))) v[c] = sci_num(lone, c) * k;
    }
    else if(sci_has('T')) return sci_fail("1st total=2nd total " S_X, "Only for ratios with no letter in common");
    char name[24] = "";
    double w[4];
    for(int c = 0; c < 4; c++) if(in[c]) { snprintf(name + strlen(name), sizeof name - strlen(name), "%s%c", n ? " : " : "", 'a' + c); w[n++] = v[c]; }
    n_whole(w, n);
    sci_line("%s=%s", name, n_ratio(w, n));
    sci_ans_text(name, n_ratio(w, n));
    for(int i = 0, a = -1, b = -1; i < 4; i++) if(in[i]) {      /* the first and the last: what is mostly asked */
        if(a < 0) a = i;
        b = i;
        if(n > 2 && b == (in[3] ? 3 : in[2] ? 2 : 1)) { char q[24]; double z[2] = { v[a], v[b] }; n_whole(z, 2); snprintf(q, sizeof q, "%c : %c", 'a' + a, 'a' + b); sci_ans_text(q, n_ratio(z, 2)); }
    }
    if(n == 3 && in[0] && in[1] && in[2]) {
        double z[2] = { w[0] + w[1], w[1] + w[2] };
        n_ratio_ans("a+b : b+c", z, 2);
    }
    return true;
}

static sci_field_t const after_f[] = {
    PART('A', "Before: 1st part"),
    PART('B', "Before: 2nd part"),
    { 'C', "1st changes by", NULL, NULL, 0, .ph = "(+ or -; 0)" },
    { 'D', "2nd changes by", NULL, NULL, 0, .ph = "(+ or -; 0)" },
    PART('E', "After: 1st part"),
    PART('F', "After: 2nd part"),
};
static bool ratio_after(void)
{
    g_get("ABEFCD");
    if(g_un("ABEF")) return g_fail("Not enough values\0" "Fill in both ratios and what changes");
    int un = g_un("CD");
    if(un > 1) return g_fail("Not enough values\0" "Fill in what is added (+) or taken (-)");
    bool hc = !isnan(gv['C']);
    if(un) { gv[hc ? 'D' : 'C'] = 0; sci_check("The %s does not change", hc ? "2nd" : "1st"); }
    g_let("k=A*F-B*E;m=D*E-C*F;x=m/k;c=a(C);d=a(D)");
    char const *sc = gv['C'] < 0 ? "-" : "+", *sd = gv['D'] < 0 ? "-" : "+";
    if(!gv['k']) return g_fail("Can't be worked out\0" "The two ratios are the same");
    g_ln("Before: %{A}x and %{B}x");
    g_ln(SFRAC("%{A}x%s%{c}", "%{B}x%s%{d}") "=" SFRAC("%{E}", "%{F}"), sc, sd);
    g_ln("%{F}(%{A}x%s%{c})=%{E}(%{B}x%s%{d})", sc, sd);
    g_ln("%{A*F}x%s%{a(C*F)}=%{B*E}x%s%{a(D*E)}", sc, sd);
    g_ln("%{A*F}x-%{B*E}x=%{D*E}%s%{a(C*F)}", gv['C'] < 0 ? "+" : "-");
    g_ln(gv['k'] == 1 ? "x=%{x}" : "%{k}x=%{m}, x=%{x}");
    if(!(gv['x'] > 0) || g_e("A*x+C") < 0 || g_e("B*x+D") < 0) return g_fail("Check the values:\0" "An amount would be 0 or less");
    g_ln("1st=%{A}" S_X "%{x}=%{A*x}, 2nd=%{B}" S_X "%{x}=%{B*x}");
    n_m("1st before", "A*x");
    n_m("2nd before", "B*x");
    n_m("1st after", "A*x+C");
    n_m("2nd after", "B*x+D");
    return true;
}

/* shares first taken as fractions of the total, the rest in a ratio */
static sci_field_t const rest_f[] = {
    { 'F', "1st: fraction of total", NULL, NULL, SF_POS, .ph = "(1/4, 0.25)" },
    { 'M', "or its number", NULL, NULL, SF_POS },
    { 'G', "2nd: fraction of total", NULL, NULL, SF_POS, .ph = "(none)" },
    { 'N', "or its number", NULL, NULL, SF_POS, .ph = "(none)" },
    PART('A', "Rest in ratio: 1st", .ph = "(no ratio)"),
    PART('B', "2nd part", .ph = "(no ratio)"),
    PART('C', "3rd part", NO3),
    { 'T', "Total", NULL, NULL, SF_POS },
    { 'X', "1st part's number", NULL, NULL, SF_POS },
    { 'Y', "2nd part's number", NULL, NULL, SF_POS },
    { 'Z', "3rd part's number", NULL, NULL, SF_POS, NO3 },
};
static bool rest(void)
{
    g_get("FMGNT");
    bool f = !isnan(gv['F']), m = !isnan(gv['M']), g = !isnan(gv['G']), h = !isnan(gv['N']);
    if(!f && !m) return g_fail("Not enough values\0" "1st: its fraction of the total or its number");
    if(!f) gv['F'] = 0;
    if(!g) gv['G'] = 0;
    g_let("l=1-F-G;s=0;e=0");
    double r[3] = { 0 }, F = gv['F'], G = gv['G'], left = gv['l'];
    int n = 0;
    if(F >= 1 || G >= 1 || F + G >= 1) return g_fail("The fractions of the total\0" "must be less than 1 together");
    if(sci_has('A') || sci_has('B') || sci_has('C')) { n = n_parts(r, "ABC"); if(!n) return false; }
    for(int i = 0; i < n; i++) gv['s'] += r[i];
    static char const xs[] = "XYZ";
    int gx = -1;
    for(int i = 0; i < 3; i++) if(sci_has(xs[i])) { if(i >= n) return g_fail("The ratio\0" "It has no such part"); if(gx >= 0) return g_fail("Too many values\0" "One part's number is enough"); gx = i; }
    /* the total: from a fraction with its number, else from a part of the ratio */
    if(!f && m) g_let("e=e+M");             /* e: the fixed numbers, of the rest as a fraction of the total */
    if(!g && h) g_let("e=e+N");
    if(isnan(gv['T'])) {
        if((f && m) || (g && h)) {
            bool one = f && m;
            char const *q = n_fr(one ? F : G);
            g_let(one ? "T=M/F" : "T=N/G");
            g_ln(one ? "%s of the total is %{M}: total=%{M}\xb9%s=%{T}" : "%s of the total is %{N}: total=%{N}\xb9%s=%{T}", q, q);
        }
        else if(gx >= 0) {
            gv['x'] = sci_v(xs[gx]);
            gv['q'] = r[gx];
            g_let("c=x/(q/s);d=c+e");
            g_ln("Rest: %N+%N%s%s=%{s} parts", r[0], r[1], n > 2 ? "+" : "", n > 2 ? nn(r[2]) : "");
            g_ln("1 part=" SFRAC("%{x}", "%{q}") "=%{x/q}, rest=%{s}" S_X "%{x/q}=%{c}");
            if(f || g) sci_line("The rest is 1-%s%s%s=%s of the total", n_fr(f ? F : G), f && g ? "-" : "", f && g ? n_fr(G) : "", n_fr(left));
            g_let("T=d/l");
            if(gv['e']) g_ln("%s of the total=%{c}+%{e}=%{d}", n_fr(left));
            g_ln("Total=%{d}\xb9%s=%{T}", n_fr(left));
        }
        else return g_fail("Not enough values\0" "One number is needed: the total or a part's");
        n_a("Total", "T");
    }
    g_let(f ? "a=F*T" : "a=M");
    g_let(g ? "b=G*T" : h ? "b=N" : "b=0");
    if((f && m && g_e("a(a-M)-T/1000000") > 0) || (g && h && g_e("a(b-N)-T/1000000") > 0)) return g_fail("The values don't agree\0" "Check the fractions and numbers");
    if(f && !m) { g_ln("1st=%s" S_X "%{T}=%{a}", n_fr(F)); n_a("1st", "a"); }
    if(!f) n_pc("1st as a % of the total", "a/T*100");
    if(g && !h) { g_ln("2nd=%s" S_X "%{T}=%{b}", n_fr(G)); n_a("2nd", "b"); }
    g_let("R=T-a-b");
    if(gv['R'] < -1e-9 * gv['T']) return g_fail("Check the values:\0" "The parts are more than the total");
    g_ln(gv['b'] ? "Rest=%{T}-%{a}-%{b}=%{R}" : "Rest=%{T}-%{a}=%{R}");
    n_a("The rest", "R");
    if(n) g_ln("1 part=" SFRAC("%{R}", "%{s}") "=%{R/s}");
    for(int i = 0; i < n; i++) {
        char t[24];
        gv['q'] = r[i];
        g_let("x=R*q/s");
        if(i == gx) { if(fabs(gv['x'] - sci_v(xs[i])) > 1e-6 * gv['T']) return g_fail("The values don't agree\0" "Check the ratio's number"); continue; }
        g_ln("%s of the ratio=%{q}" S_X "%{R/s}=%{x}", n_th[i]);
        snprintf(t, sizeof t, "Ratio's %s part", n_th[i]);
        n_a(t, "x");
    }
    return true;
}

/* number, price each and total of up to four kinds: a ratio of the numbers, the totals */
static sci_grid_t const priced_g = { 4, 4, { "In ratio", "How many", "Price each", "Total" }, "xnnn" };
static sci_field_t const priced_f[] = {
    { 'N', "How many altogether", NULL, NULL, SF_POS },
    { 'C', "Price of everything", NULL, NULL, SF_POS },
};
/* "t=q*P" or "q=t/P", its line behind it: when it is only the first that is unknown */
static __attribute__((noinline)) bool g_rule(char const *r, char const *name, char const *b)
{
    char x[] = { r[0], 0 }, k[] = { r[2], r[4], 0 };
    if(!g_un(x) || g_un(k) || (r[3] == '/' && !gv[(int)r[4]])) return false;
    g_let(r);
    g_ln(r + 6, name, b);
    return true;
}
/* the row's four values to their letters, or back */
static __attribute__((noinline)) void priced_row(double *v, bool back)
{
    for(char const *c = "rqPt"; *c; c++, v += 4) if(back) *v = gv[(int)*c]; else gv[(int)*c] = *v;
}
static bool priced(void)
{
    double v[16], *r = v, *q = v + 4, *p = v + 8, *t = v + 12, N = sci_v('N'), C = sci_v('C');
    int n = 0;
    bool blank = false;
    for(int i = 0; i < 4; i++) {
        if(!sci_cell(i, 0)[0] && !sci_cell(i, 1)[0] && !sci_cell(i, 2)[0] && !sci_cell(i, 3)[0]) continue;
        r[n] = sci_num(i, 0); q[n] = sci_num(i, 1); p[n] = sci_num(i, 2); t[n] = sci_num(i, 3);
        if(r[n] <= 0 || q[n] < 0 || p[n] < 0 || t[n] < 0) return g_fail("The table\0" "can't have a 0 or a - here");
        n++;
    }
    if(n < 2) return g_fail("Not enough values\0" "A row for each kind: at least two");
    bool hN = sci_has('N'), hC = sci_has('C');
    bool gq[4], gp[4], gt[4];
    for(int i = 0; i < n; i++) { gq[i] = !isnan(q[i]); gp[i] = !isnan(p[i]); gt[i] = !isnan(t[i]); }
    for(bool did = true; did; ) {
        did = false;
        /* the ratio */
        double sum = 0, one = NAN;
        bool all = true;
        for(int i = 0; i < n; i++) { all &= !isnan(r[i]); sum += isnan(r[i]) ? 0 : r[i]; }
        int from = -1;
        for(int i = 0; i < n; i++) if(!isnan(r[i]) && !isnan(q[i])) { one = q[i] / r[i]; from = i; break; }
        bool need = false;
        for(int i = 0; i < n; i++) need |= !isnan(r[i]) && isnan(q[i]);
        double rp = 0;                          /* the price of one of each part */
        for(int i = 0; i < n; i++) rp += r[i] * p[i];
        if(need && isnan(one) && all && !isnan(N)) { gv['N'] = N; gv['s'] = sum; g_let("o=N/s"); g_ln("1 part=" SFRAC("%{N}", "%{s}") "=%{o}"); one = gv['o']; }
        else if(need && isnan(one) && !isnan(C) && rp > 0) {
            char b[100] = "";
            for(int i = 0; i < n; i++) snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s" S_X "%s", i ? "+" : "", nn(r[i]), nn(p[i]));
            gv['C'] = C; gv['s'] = rp;
            g_let("o=C/s");
            g_ln("One lot of the ratio costs %s=%{s}", b);
            g_ln("How many lots: " SFRAC("%{C}", "%{s}") "=%{o}");
            one = gv['o'];
        }
        else if(need && from >= 0) { priced_row(v + from, false); g_ln("1 part=" SFRAC("%{q}", "%{r}") "=%{q/r}"); }
        gv['o'] = one;
        for(int k = 0; k < 2; k++) for(int i = 0; i < n; i++) {
            priced_row(v + i, false);
            if(!k) did |= g_rule("q=r*o\0%s: %{r}" S_X "%{o}=%{q}", n_th[i], NULL);
            else {
                did |= g_rule("t=q*P\0%s total=%{q}" S_X "%{P}=%{t}", n_th[i], NULL);
                did |= g_rule("P=t/q\0%s price each=" SFRAC("%{t}", "%{q}") "=%{P}", n_th[i], NULL);
                did |= g_rule("q=t/P\0%s how many=" SFRAC("%{t}", "%{P}") "=%{q}", n_th[i], NULL);
            }
            priced_row(v + i, true);
        }
        for(int k = 0; k < 2; k++) {            /* the totals: one that is missing */
            double *a = k ? t : q, *S = k ? &C : &N, s = 0;
            int miss = -1, m = 0;
            char b[100] = "";
            for(int i = 0; i < n; i++) if(isnan(a[i])) { miss = i; m++; } else { s += a[i]; snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s", b[0] ? isnan(*S) ? "+" : "-" : "", nn(a[i])); }
            if(!m && isnan(*S)) { *S = s; g_ln("%s=%s=%N", k ? "Price of everything" : "How many altogether", b, s); did = true; }
            if(m == 1 && !isnan(*S)) {
                a[miss] = *S - s;
                if(a[miss] < 0) return g_fail("Check the values:\0" "The parts are more than the total");
                g_ln("%s %s=%N-%s=%N", n_th[miss], k ? "total" : "how many", *S, b, a[miss]);
                did = true;
            }
        }
    }
    double lot = NAN;                       /* a ratio typed beside every number must be theirs */
    for(int i = 0; i < n; i++) {
        if(isnan(r[i]) || isnan(q[i])) continue;
        if(isnan(lot)) lot = q[i] / r[i];
        else if(fabs(q[i] - r[i] * lot) > 0.005 * q[i]) return g_fail("The values don't agree\0" "The numbers are not in that ratio");
    }
    double sq = 0, st = 0;
    bool aq = true, at = true, any = false;
    for(int i = 0; i < n; i++) {
        char b[32];
        sq += q[i]; st += t[i];
        aq &= !isnan(q[i]); at &= !isnan(t[i]);
        if(!isnan(t[i]) && !isnan(p[i]) && !isnan(q[i]) && fabs(q[i] * p[i] - t[i]) > 0.006 + 1e-9 * t[i]) return g_fail("The values don't agree\0" "How many" S_X "price each=total price");
        if(!gp[i] && !isnan(p[i])) { snprintf(b, sizeof b, "%s: price each", n_th[i]); n_money(b, p[i]); any = true; }
        if(!gq[i] && !isnan(q[i])) { snprintf(b, sizeof b, "%s: how many", n_th[i]); n_ans0(b, q[i]); any = true; }
        if(!gt[i] && !isnan(t[i])) { snprintf(b, sizeof b, "%s: total price", n_th[i]); n_money(b, t[i]); any = true; }
        blank |= isnan(p[i]) || isnan(q[i]) || isnan(t[i]);
    }
    if((aq && fabs(sq - N) > 1e-6 * sq) || (at && fabs(st - C) > 0.011)) return g_fail("The values don't agree\0" "The rows don't add up to the totals");
    if(!hN && !isnan(N)) { n_ans0("How many altogether", N); any = true; }
    if(!hC && !isnan(C)) { n_money("Price of everything", C); any = true; }
    if(!any) return sci_fail(blank ? "Not enough values" : "Nothing to find", blank ? "Fill in another number, price or total" : "Clear the one you want ([DEL])");
    if(blank) sci_check("Not everything could be found: fill in more");
    for(int i = 0; i < n; i++) if(!gq[i] && !isnan(q[i]) && fabs(q[i] - round(q[i])) > 1e-6) { sci_check("How many is not a whole number: check the values if it counts things"); break; }
    if(aq) n_ratio_ans("Ratio of how many", q, n);
    if(at) {
        n_ratio_ans("Ratio of total prices", t, n);
        for(int i = 0; n > 2 && i < n; i++) for(int j = i + 1; j < n; j++) {
            double z[2] = { t[i], t[j] };
            if(t[i] && t[j] && n_whole(z, 2)) sci_line("Total prices, %s : %s=%s", n_th[i], n_th[j], n_ratio(z, 2));
        }
    }
    return true;
}

/* shares in a ratio, then one gives part of theirs to another */
static sci_field_t const give_f[] = {
    PART('A', "Ratio: 1st part"),
    PART('B', "2nd part"),
    PART('C', "3rd part", NO3),
    PART('T', "Total", .ph = "(not given)"),
    { 'G', "Who gives", NULL, NULL, 0, .opts = "1st|2nd|3rd", .def = 0 },
    { 'P', "What part of theirs", NULL, NULL, SF_POS, .ph = "(1/4, 0.25)" },
    { 'H', "To", NULL, NULL, 0, .opts = "1st|2nd|3rd", .def = 1 },
    { 'Q', "Then part of the rest", NULL, NULL, SF_POS, .ph = "(none)" },
    { 'I', "To", NULL, NULL, 0, .opts = "1st|2nd|3rd", .def = 1 },
};
static bool gives(void)
{
    double r[3];
    int n = n_parts(r, "ABC"), g = sci_opt('G');
    if(!n) return false;
    if(!sci_has('P')) return g_fail("Not enough values\0" "Fill in what part is given away");
    double k = 1;
    if(sci_has('T')) {
        double s = 0;
        for(int i = 0; i < n; i++) s += r[i];
        k = sci_v('T') / s;
        g_ln("1 part=" SFRAC("%N", "%N") "=%N", sci_v('T'), s, k);
        for(int i = 0; i < n; i++) { g_ln("%s=%N" S_X "%N=%N", n_th[i], r[i], k, r[i] * k); r[i] *= k; }
    }
    else sci_line("In parts: %s", n_ratio(r, n));
    for(int s = 0; s < 2; s++) {
        char f = "PQ"[s];
        int to = sci_opt("HI"[s]);
        if(!sci_has(f)) continue;
        double p = sci_v(f);
        if(p > 1) return g_fail("The part given\0" "must be a fraction: 1/4, or 0.125 for 12.5 %");
        if(to == g) return g_fail("Who gives\0" "can't give to themselves: change To");
        if(to >= n || g >= n) return g_fail("The ratio\0" "It has no 3rd part");
        double x = r[g] * p;
        g_ln("%s gives %s" S_X "%N=%N to the %s", n_th[g], n_fr(p), r[g], x, n_th[to]);
        g_ln("%s: %N-%N=%N, %s: %N+%N=%N", n_th[g], r[g], x, r[g] - x, n_th[to], r[to], x, r[to] + x);
        r[g] -= x;
        r[to] += x;
    }
    bool same = true;
    for(int i = 1; i < n; i++) same &= fabs(r[i] - r[0]) < 1e-9 * (r[0] + 1);
    n_ratio_ans("Ratio at the end", r, n);
    for(int i = 0; i < n; i++) { char b[24]; snprintf(b, sizeof b, "%s has %s", n_th[i], sci_has('T') ? "" : "(parts)"); n_ans0(b, r[i]); }
    sci_check(same ? "They all have the same now" : "They do not have the same");
    return true;
}

static sci_unit_t const nu_map[] = { { "cm", 1, 0 }, { "mm", 0.1, 0 }, { "m", 100, 0 }, { 0 } };
static sci_unit_t const nu_real[] = { { "cm", 1, 0 }, { "m", 100, 0 }, { "km", 1e5, 0 }, { 0 } };
static sci_field_t const map_f[] = {
    { 'G', "The scale is given as", NULL, NULL, 0, .opts = "1 : n|1 cm is" },
    { 'N', "Scale 1 : n, n is", "n", NULL, SF_POS, .when = 'G', .on = 1 },
    { 'K', "1 cm is", NULL, nu_real, SF_POS, .unit = 2, .when = 'G', .on = 2 },
    { 'M', "On the map (drawing)", NULL, nu_map, SF_POS },
    { 'R', "Real length", NULL, nu_real, SF_POS, .unit = 1 },
};
static char const *n_len(double cm)         /* both ways round: "300000 cm=3000 m=3 km" */
{
    static char t[2][96];
    static int k;
    k ^= 1;
    if(cm >= 1e4) snprintf(t[k], sizeof t[0], "%s cm=%s m=%s km", nn(cm), nn(cm / 100), nn(cm / 1e5));
    else snprintf(t[k], sizeof t[0], "%s cm=%s m", nn(cm), nn(cm / 100));
    return t[k];
}
static bool map_scale(void)
{
    g_get("MR");
    gv['N'] = sci_v(sci_opt('G') == 1 ? 'K' : 'N');
    int un = g_un("NMR");
    if(!un) return g_fail("Nothing to find\0" "Clear the one you want ([DEL])");
    if(un > 1) return g_fail("Not enough values\0" "Fill in two of: scale, map, real length");
    char const *um = sci_unit('M'), *ur = sci_unit('R');
    gv['m'] = !strcmp(um, "mm") ? 0.1 : !strcmp(um, "m") ? 100 : 1;
    gv['r'] = !strcmp(ur, "km") ? 1e5 : !strcmp(ur, "m") ? 100 : 1;
    if(!isnan(gv['M']) && gv['m'] != 1) g_ln("Map: %{M/m} %s=%{M} cm", um);
    if(!isnan(gv['R']) && gv['r'] != 1) g_ln("Real: %{R/r} %s=%{R} cm", ur);
    if(!isnan(gv['N'])) sci_line("1 cm on the map is %s", n_len(gv['N']));
    if(isnan(gv['R'])) {
        g_let("R=M*N");
        g_ln("Real=%{M}" S_X "%{N}=%s", n_len(gv['R']));
        n_ans("Real length", g_e("R/r"), ur);
    }
    else if(isnan(gv['M'])) {
        g_let("M=R/N");
        g_ln("Map=" SFRAC("%{R}", "%{N}") "=%{M} cm");
        n_ans("On the map", g_e("M/m"), um);
    }
    else {
        g_let("N=R/M");
        g_ln("1 cm on the map is " SFRAC("%{R}", "%{M}") "=%s", n_len(gv['N']));
        char b[32];
        snprintf(b, sizeof b, "1 : %s", nn(gv['N']));
        sci_ans_text("Scale", b);
    }
    sci_check("!Lengths only. An area: Scale Drawing, Map");
    return true;
}

static sci_form_t const ratio_forms[] = {
    SCI_FORM("Share in a Ratio", "ratio share shares shared sharing divide divided split money sweets in the ratio total parts difference more than how much each get gets receives given gives rest saved capacity counters beads bag paint mix mixture ingredients recycled weight",
        share_f, NULL, .calc = share, .note = "The question gives: the total, one person's share, or how much more one gets than another.|57 % of 800 kg shared: total 800, only 57 % of it shared.|Four brothers share the 2nd part equally: each share split by 4."),
    SCI_FORM("Simplify a Ratio", "ratio simplify simplest form 1:n n:1 1 n unitary fraction percentage of write as proportion equivalent statement correct",
        simr_f, NULL, .calc = simplify_ratio, .note = "Both in the same unit first: 2 m : 40 cm is 200 : 40.|4y=5x: y : x is 5 : 4, so y is 125 % of x."),
    SCI_FORM("Combine Two Ratios", "combine combined two ratios ratio a:b b:c a b c find given that show letters",
        comb_f, NULL, .calc = combine, .grid = &comb_g, .note = "One ratio in each row, each number under its letter: a : b=2 : 3 is 2 under a and 3 under b.|2a : 5c=6 : 25 means a : c=6/2 : 25/5: type 6\xb9" "2 under a and 25\xb9" "5 under c.|No letter in both: a+b is twice c+d: 1st total=2nd total " S_X "2."),
    SCI_FORM("Ratio after a Change", "ratio after before change changes changed increase added removed leaves join spends hourly pay both get now new ratio age years ago time",
        after_f, NULL, .calc = ratio_after, .note = "Each gets 1.50 more: 1.50 in both rows.|6 are taken from the 2nd: -6.|Ages in 5 years: 5 in both rows.", .list = "Ratio Changes"),
    SCI_FORM("Fractions, then Ratio", "fraction fractions of the total rest remaining remainder ratio probability people stand counters discs bag number how many percentage quarter third angles quadrilateral triangle",
        rest_f, NULL, .calc = rest, .note = "A probability is a fraction of the total: P(yellow)=0.16 is 0.16.|One number is enough: the total, a fraction's number or a part's.|Angles: total 360 (quadrilateral) or 180 (triangle), the known ones as numbers, the rest in the ratio.", .list = "Fraction to Ratio"),
    SCI_FORM("Ratio, Price, Total", "ratio price prices cost total coins coin 2p 5p 10p 20p 50p value money tickets adult child sold sells sandwiches how many each pence pounds",
        priced_f, NULL, .calc = priced, .grid = &priced_g, .note = "One row for each kind; leave empty what you don't know.|Coins: price each is the coin, 0.02 for 2p.|In ratio is the ratio of how many there are.", .list = "Ratio and Price"),
    SCI_FORM("Ratio, then One Gives", "ratio gives give gave share sweets some of same number correct to rest fraction percentage then",
        give_f, NULL, .calc = gives, .note = "Tina (3rd) gives 3/7 of hers to Andy (1st), then 12.5 % of the rest to Luke (2nd): 3/7 to the 1st, then 0.125 to the 2nd.", .list = "Ratio: One Gives"),
    SCI_FORM("Map Scale", "map scale drawing model plan 1:n represents real actual distance length cm km kilometres metres apart",
        map_f, NULL, .calc = map_scale, .note = "1 : 20000 means 1 cm on the map is 20000 cm really.|100 cm=1 m, 1000 m=1 km."),
};

//--- Proportion -------------------------------------------------------------------------------------

static sci_field_t const prop_f[] = {
    { 'D', "y is", NULL, NULL, 0, .opts = "directly prop.|inversely prop." },
    { 'W', "to", NULL, NULL, 0, .opts = "x|x" S2 " (x squared)|x" S3 " (x cubed)|\x86" "x (square root)|cube root of x" },
    { 'X', "x", NULL, NULL, SF_POS },
    { 'Y', "y for that x", NULL, NULL, SF_POS },
    { 'K', "Constant k", NULL, NULL, SF_POS, .ph = "(found)" },
    { 'U', "New x", NULL, NULL, SF_POS },
    { 'V', "or new y", NULL, NULL, SF_POS },
    { 'Z', "or x changes by %", NULL, SU_PC, 0, .ph = "(+20, -20)" },
};
static int pw;                              /* the power of x: its row's option */
static double n_f(double x) { return pw == 0 ? x : pw == 1 ? x * x : pw == 2 ? x * x * x : pw == 3 ? sqrt(x) : cbrt(x); }
static double n_inv(double y) { return pw == 0 ? y : pw == 1 ? sqrt(y) : pw == 2 ? cbrt(y) : pw == 3 ? y * y : y * y * y; }
static char const *n_pw(char const *x)      /* the text of that power of x */
{
    static char t[4][48];
    static int k;
    static char const *const f[] = { "%s", "%s\4" "2\2", "%s\4" "3\2", "\3%s\2", "cube root of %s" };
    k = (k + 1) & 3;
    snprintf(t[k], sizeof t[0], f[pw], x);
    return t[k];
}
static char const *n_rule(char const *k, char const *x, bool inv)      /* kx^2, or k/x^2 */
{
    static char t[2][120];
    static int i;
    i ^= 1;
    if(inv) snprintf(t[i], sizeof t[0], SFRAC("%s", "%s"), k, n_pw(x));
    else snprintf(t[i], sizeof t[0], "%s%s%s", k, *x == 'x' && pw < 4 ? "" : S_X, n_pw(x));
    return t[i];
}
static char const *n_undo(void) { return pw == 1 ? "square root" : pw == 2 ? "cube root" : pw == 3 ? "square both sides" : "cube both sides"; }
static double find_x(double y, double k, bool inv)
{
    double q = inv ? k / y : y / k;
    g_ln("%N=%s", y, n_rule(nn(k), "x", inv));
    g_ln("%s=" SFRAC("%N", "%N") "=%N", n_pw("x"), inv ? k : y, inv ? y : k, q);
    if(pw) g_ln("%s: x=%N", n_undo(), n_inv(q));
    return n_inv(q);
}
static bool proportion(void)
{
    bool inv = sci_opt('D') == 1, x = sci_has('X'), y = sci_has('Y'), hk = sci_has('K');
    pw = sci_opt('W');
    double X = sci_v('X'), Y = sci_v('Y'), k = sci_v('K');
    if(sci_has('Z') && !sci_has('U') && !sci_has('V')) {
        double z = sci_v('Z'), m = 1 + z / 100, f = m > 0 ? inv ? 1 / n_f(m) : n_f(m) : 0;
        if(m <= 0) return g_fail("x changes by %\0" "must be more than -100 %");
        g_ln("x is multiplied by %N", m);
        g_ln("so y is multiplied by %s=%N", inv ? n_rule("1", nn(m), true) : n_pw(nn(m)), f);
        n_ans0("y is multiplied by", f);
        n_ans(f < 1 ? "y decreases by" : "y increases by", fabs(f - 1) * 100, "%");
        if(!x && !y && !hk) return true;
    }
    if(x + y + hk < 2) return sci_fail("Not enough values", hk ? "Fill in x or y" : "Fill in x and its y");
    sci_line("y=%s", n_rule("k", "x", inv));
    if(!hk) {
        k = inv ? Y * n_f(X) : Y / n_f(X);
        g_ln("%N=%s", Y, n_rule("k", nn(X), inv));
        if(inv) g_ln("k=%N" S_X "%s=%N", Y, n_pw(nn(X)), k); else g_ln("k=" SFRAC("%N", "%s") "=%N", Y, n_pw(nn(X)), k);
        n_ans0("k", k);
    }
    else if(x && y) {
        double t = inv ? k / n_f(X) : k * n_f(X);
        bool ok = fabs(t - Y) < 1e-6 * Y;
        g_ln("%s=%N", n_rule(nn(k), nn(X), inv), t);
        g_ln(ok ? "y is %N: the equation is right for this point" : "y is %N: the equation is not right for this point", Y);
        sci_ans_text("Right for this point", ok ? "yes" : "no");
        if(!ok) return true;
    }
    else if(x) { Y = inv ? k / n_f(X) : k * n_f(X); g_ln("y=%s=%N", n_rule(nn(k), nn(X), inv), Y); n_ans0("y", Y); }
    else { X = find_x(Y, k, inv); n_ans0("x", X); }
    char b[120];
    static char const *const sh[] = { "x", "x" S2, "x" S3, "\x86" "x", "(cube root of x)" };
    snprintf(b, sizeof b, inv ? "y=%s/%s" : "y=%s%s", nn(k), k == 1 && !inv ? sh[pw] : sh[pw]);
    if(strlen(b) < 30) sci_ans_text("Equation", b);
    sci_line("y=%s", n_rule(nn(k), "x", inv));
    bool u = sci_has('U'), v = sci_has('V');
    if(u && v) return g_fail("Nothing to find\0" "Clear the new x or the new y ([DEL])");
    if(!u && !v) return true;
    double U = sci_v('U'), V = sci_v('V');
    if(u) { V = inv ? k / n_f(U) : k * n_f(U); g_ln("y=%s=%N", n_rule(nn(k), nn(U), inv), V); n_ans0("New y", V); }
    else { U = find_x(V, k, inv); n_ans0("New x", U); }
    g_ln("Difference in y=%N-%s=%N", V > Y ? V : Y, nb(V > Y ? Y : V), fabs(V - Y));
    n_ans0("Difference in y", fabs(V - Y));
    double z[2] = { V, U };
    if(n_whole(z, 2) && z[0] < 1000 && z[1] < 1000) sci_ans_text("New y : new x", n_ratio(z, 2));
    return true;
}

static sci_unit_t const nu_time[] = { { "days", 1, 0 }, { "hours", 1, 0 }, { "weeks", 1, 0 }, { "minutes", 1, 0 }, { 0 } };
static sci_field_t const work_f[] = {
    { 'A', "People (or machines)", NULL, NULL, SF_POS },
    { 'T', "Time they take", NULL, nu_time, SF_POS },
    { 'H', "Hours each day", NULL, NULL, SF_POS, .ph = "(not given)" },
    { 'J', "Amount they do", NULL, NULL, SF_POS, .ph = "(1 job)" },
    { 'B', "New number of people", NULL, NULL, SF_POS },
    { 'U', "or new time", NULL, NULL, SF_POS },
    { 'G', "New hours each day", NULL, NULL, SF_POS, .ph = "(the same)" },
    { 'M', "New amount", NULL, NULL, SF_POS, .ph = "(the same)" },
};
static bool workers(void)
{
    g_get("ATBU");
    if(g_un("AT")) return g_fail("Not enough values\0" "Fill in the people and the time they take");
    int un = g_un("BU");
    if(un != 1) return sci_fail(un ? "Not enough values" : "Nothing to find", un ? "Fill in the new number of people, or time" : "Clear the new people or time ([DEL])");
    bool b = isnan(gv['U']), g = sci_has('G'), m = sci_has('M');
    if(g && !sci_has('H')) return g_fail("Not enough values\0" "Fill in the hours each day at first");
    if(m && !sci_has('J')) return g_fail("Not enough values\0" "Fill in the amount they do at first");
    g_let("H=1;G=1");
    if(g) { gv['H'] = sci_v('H'); gv['G'] = sci_v('G'); }
    char const *ut = sci_unit('T');
    n_sum('A', "People");
    n_sum('T', "Time");
    g_let(b ? "w=A*T*H;d=B" : "w=A*T*H;d=U");
    if(g) g_ln("Work=%{A}" S_X "%{T}" S_X "%{H}=%{w}");
    else g_ln("Work=%{A}" S_X "%{T}=%{w}: 1 alone takes %{w} %s", ut);
    if(m) { gv['M'] = sci_v('M'); gv['J'] = sci_v('J'); g_ln("New work=" SFRAC("%{w}", "%{J}") S_X "%{M}=%{w*M/J}"); g_let("w=w*(M/J)"); }
    if(g) g_ln("%{d}" S_X "%{G}=%{d*G}");
    g_let("r=w/(d*G)");
    double r = gv['r'];
    g_ln(b ? "Time=" SFRAC("%{w}", "%{d*G}") "=%{r} %s" : "People=" SFRAC("%{w}", "%{d*G}") "=%{r}", ut);
    if(b) {
        n_ans("New time", r, ut);
        n_ans(r > gv['T'] ? "Longer by" : "Shorter by", g_e("a(r-T)"), ut);
        if(!strcmp(ut, "hours") && r != floor(r)) { long m = lround(r * 60); sci_check("New time=%ld h %ld min", m / 60, m % 60); }
        sci_line("More people take less time, fewer take more.");
    }
    else {
        double c = ceil(r - 1e-9);
        n_ans0("People needed", c);
        if(c - r > 1e-9) g_ln("%N is not enough people for that time, so round up: %N", floor(r), c);
    }
    sci_check("Everyone is taken to work at the same rate");
    return true;
}

static sci_grid_t const buy_g = { 5, 4, { "Price", "How many", "% off", "1 of it = " }, "nxxx" };
static sci_field_t const buy_f[] = { { 'N', "How many are needed", NULL, NULL, SF_POS, .ph = "(any)" } };
static __attribute__((noinline)) bool buy_ok(int k, int q) { return k < q && (k >= q - 1000 || (k % 1000 == 0 && 2 * k >= q)); }
/* 3 for 2 (2x2 or 2+2 for 3), 2nd half price (2x1.5 or 2+1 for 2): the rest one by one, gv['c'] for them all. 0: a pack; -1: 2x2.5 for 3,
   is the price 2 or 2.5? (counted in 1000ths: whole numbers are small code) */
static int buy_offer(int at, char const *t)
{
    char *e;
    gv['a'] = strtod(t, &e);
    if(!*e) return 0;
    g_let("k=1000*P/a");
    int q = lround(gv['q'] * 1000), k = lround(gv['k']), a = lround(gv['a'] * 1000), n = (int)ceil(gv['N']) * 1000, m = n % q;
    if(q % 1000) return 0;
    bool ok = buy_ok(k, q);
    if(*e == '\xa9' && !strchr(e, '+') && a != k && buy_ok(a, q)) {
        if(ok || k == 1000) return m ? g_fail("Which number is the price?\0" "Price first, then +0: 2.5" S_X "2+0 for 3") - 1 : 0;
        g_let("a=P/a");
        k = a;
    }
    else if(!ok) return 0;
    n /= q;
    if(m > k) { n++; m = 0; }
    gv['f'] = n; gv['m'] = m / 1000;
    g_let("o=a*y/P;c=f*y+m*o");
    g_ln("%c: %{f}" S_X "%{y}+%{m}" S_X "%{o}=%{c}", at);
    sci_check("!%c: an offer, 1 alone is %s", at, nn(gv['o']));
    return 1;
}
static bool best_buy(void)          /* P price, q for how many, d % off, x 1 of it, y to pay, u the first one's price for 1 */
{
    double each[5], need[5];
    char at[5], b[40];
    int n = 0;
    bool all = sci_has('N');
    gv['u'] = 0; gv['N'] = sci_v('N');
    for(int r = 0; r < 5; r++) {
        for(int c = 0; c < 4; c++) gv[(int)"Pqdx"[c]] = sci_num(r, c);
        if(g_un("Pqdx") == 4) continue;
        if(gv['P'] <= 0 || gv['q'] <= 0 || gv['x'] <= 0) return g_fail("The table\0" "must be more than 0");
        if(gv['d'] < 0 || gv['d'] >= 100) return g_fail("% off\0" "must be from 0 to 99");
        int l = at[n] = (char)('A' + r), o = 0;
        if(gv['d'] > 0 && gv['d'] < 1) { g_let("d=100*d"); g_ln("%c: %% off taken as %{d} %%", l); }     /* 1/6, 0.25 */
        g_let("y=P");
        bool p = !g_un("P"), q = !g_un("q"), dx = g_un("dx") < 2;
        if(p && !g_un("d")) { g_let("y=P*(1-d/100)"); g_ln("%c: %{d} %% off %{P}: %{P}" S_X "%{1-d/100}=%{y}", l); }
        if(p && !g_un("x")) { g_ln("%c: %{y}" S_X "%{x}=%{y*x}", l); g_let("y=y*x"); }
        if(!p && !gv['u'] && !dx && all) { g_let("P=0;y=0"); p = true; }     /* only how many packs */
        if(!p || !q) {                          /* what makes it the same value as the first */
            if(!n || p == q) return g_fail("Not enough values\0" "Each row: a price and for how many");
            if(dx) return g_fail("Not enough values\0" "Fill in the price and for how many");
            g_let(p ? "q=y/u" : "y=q*u");
            g_ln(p ? "%c: the same for each as %c: " SFRAC("%{y}", "%{u}") "=%{q}" : "%c: the same for each as %c: %{q}" S_X "%{u}=%{y}", l, at[0]);
            snprintf(b, sizeof b, p ? "%c: for how many" : "%c: price", l);
            if(p) n_a(b, "q"); else n_m(b, "y");
            g_let("z=u");
        }
        else {
            g_let("z=y/q");
            if(!n) g_let("u=z");
            if(gv['y']) g_ln("%c: 1 is " SFRAC("%{y}", "%{q}") "=%{z}", l);
        }
        if(all) {
            gv['w'] = ceil(g_e("N/q") - 1e-9);
            if((o = buy_offer(l, sci_cell(r, 0))) < 0) return false;
            if(o) g_let("z=c;w=0");
            else {
                g_ln("%c: %{N}\xb9%{q}=%{N/q}, so %{w} packs", l);
                g_let("z=w*y");
                if(gv['y']) g_ln("%{w}" S_X "%{y}=%{z}");
                if(g_e("w*q-N") > 1e-9) sci_check("%c: whole packs, %s in all", l, nn(g_e("w*q")));
            }
            need[n] = gv['w'];
        }
        each[n++] = gv['z'];
    }
    if(n && all && (n == 1 || !gv['u'])) {
        for(int i = 0; i < n; i++) {
            if(each[i] && !each[0]) return g_fail("Not enough values\0" "A price for every row, or for none");
            snprintf(b, sizeof b, n > 1 ? "%c: packs needed" : "Packs needed", at[i]);
            if(need[i]) n_ans0(b, need[i]);
        }
        if(each[0]) n_money("Total cost", each[0]);
        return true;
    }
    if(n < 2 || !each[0]) return g_fail("Not enough values\0" "Fill in at least two rows");
    sci_check("!Offers: 3 for 2 is price" S_X "2 for 3, 2nd half price is price" S_X "1.5 for 2");
    int lo = 0, hi = 0, tie = 0;
    for(int i = 0; i < n; i++) { if(each[i] < each[lo]) lo = i; if(each[i] > each[hi]) hi = i; }
    gv['l'] = each[lo]; gv['h'] = each[hi];
    for(int i = 0; i < n; i++) tie += fabs(each[i] - gv['l']) < 1e-9 * gv['l'];
    if(tie == n) sci_ans_text("Best buy", "all the same");
    else { snprintf(b, sizeof b, "%c", at[lo]); sci_ans_text(all ? "Cheapest" : "Best buy (least for 1)", b); }
    for(int i = 0; i < n; i++) { snprintf(b, sizeof b, all ? "%c costs" : "%c: for 1", at[i]); n_answer(b, each[i], "", all || each[i] >= 100); }
    if(tie != n) {
        g_ln("%{h}-%{l}=%{h-l}");
        n_answer("Difference", g_e("h-l"), "", all);
    }
    return true;
}

static sci_form_t const prop_forms[] = {
    SCI_FORM("Direct and Inverse", "direct directly inverse inversely proportion proportional proportionality square squared cube root constant k equation for in terms of linked times bigger halved doubled",
        prop_f, NULL, .calc = proportion, .note = "y is the first letter of the question, x the second: f is inversely proportional to d" S2 ": y is f, x is d.|Is y=36/x right for a point: constant k 36, and the point's x and y.|Two rules in a chain: find x with the first, then use it in the second.|G : H=3 : 2 when H=16: G is 16" S_X "3/2."),
    SCI_FORM("Workers and Time", "workers people men machines pumps taps builders painters job task days hours take takes long how many inverse proportion fill tank finish complete same rate enough identical",
        work_f, NULL, .calc = workers, .note = "More people, less time: people" S_X "time stays the same."),
    SCI_FORM("Best Buy", "best buy how many needed tins bags packs tanks cover value for money cheaper cheapest cheaply price prices compare shop shops pack packs offer deal rolls litres gallon petrol euros exchange per kg each area per person greater cost cost per unit",
        buy_f, NULL, .calc = best_buy, .grid = &buy_g, .note = "The rows are A, B, C in their order: price, and for how many, how much or how many grams.|Euros: 1 of it=0.85 turns the price into pounds.|Same unit in both: 8 gallons of 4.5 litres is 8" S_X "4.5.|How many tins or bags are needed: one row, and how many are needed (it rounds up).|Area per person: area in the first column, people in the second.|A row with one empty: what makes it the same value as A."),
};

//--- Speed, density, pressure, rates -------------------------------------------------------------------

typedef struct { char const *name; double w, a; char const *wn, *an; } nrate_t;       /* 1 of it is w of the first unit for each a of the second */
typedef struct { char const *w, *a, *r, *all; nrate_t const *u; } nkind_t;
static sci_unit_t const nu_dist[] = { { "km", 1000, 0 }, { "miles", 1600, 0 }, { "m", 1, 0 }, { "cm", 0.01, 0 }, { 0 } };
static sci_unit_t const nu_hour[] = { { "h", 3600, 0 }, { "min", 60, 0 }, { "s", 1, 0 }, { 0 } };
static sci_unit_t const nu_speed[] = { { "km/h", 1, 0 }, { "mph", 1, 0 }, { "m/s", 1, 0 }, { "m/min", 1, 0 }, { 0 } };
static nrate_t const nr_speed[] = { { "km/h", 1000, 3600, "km", "h" }, { "mph", 1600, 3600, "miles", "h" }, { "m/s", 1, 1, "m", "s" }, { "m/min", 1, 60, "m", "min" }, { 0 } };
static sci_unit_t const nu_mass[] = { { "g", 1, 0 }, { "kg", 1000, 0 }, { "tonnes", 1e6, 0 }, { 0 } };
static sci_unit_t const nu_vol[] = { { "cm" S3, 1, 0 }, { "m" S3, 1e6, 0 }, { "litres", 1000, 0 }, { "ml", 1, 0 }, { 0 } };
static sci_unit_t const nu_dens[] = { { "g/cm" S3, 1, 0 }, { "kg/m" S3, 1, 0 }, { "g/ml", 1, 0 }, { 0 } };
static nrate_t const nr_dens[] = { { "g/cm" S3, 1, 1, "g", "cm" S3 }, { "kg/m" S3, 1000, 1e6, "kg", "m" S3 }, { "g/ml", 1, 1, "g", "ml" }, { 0 } };
static sci_unit_t const nu_force[] = { { "N", 1, 0 }, { 0 } };
static sci_unit_t const nu_area[] = { { "m" S2, 1, 0 }, { "cm" S2, 1e-4, 0 }, { "mm" S2, 1e-6, 0 }, { 0 } };
static sci_unit_t const nu_side[] = { { "m", 1, 0 }, { "cm", 0.01, 0 }, { "mm", 0.001, 0 }, { 0 } };
static sci_unit_t const nu_pres[] = { { "N/m" S2, 1, 0 }, { "N/cm" S2, 1, 0 }, { "N/mm" S2, 1, 0 }, { 0 } };
static nrate_t const nr_pres[] = { { "N/m" S2, 1, 1, "N", "m" S2 }, { "N/cm" S2, 1, 1e-4, "N", "cm" S2 }, { "N/mm" S2, 1, 1e-6, "N", "mm" S2 }, { 0 } };
static sci_unit_t const nu_land[] = { { "km" S2, 1, 0 }, { "sq. miles", 2.6, 0 }, { 0 } };
static sci_unit_t const nu_pop[] = { { "per km" S2, 1, 0 }, { "per sq. mile", 1, 0 }, { 0 } };
static nrate_t const nr_pop[] = { { "per km" S2, 1, 1, "", "km" S2 }, { "per sq. mile", 1, 2.6, "", "sq. miles" }, { 0 } };
static sci_unit_t const nu_what[] = { { "", 1, 0 }, { "litres", 1, 0 }, { "ml", .001, 0 }, { "cm" S3, .001, 0 }, { "m" S3, 1000, 0 }, { "g", 1, 0 }, { "kg", 1000, 0 }, { "tonnes", 1e6, 0 }, { 0 } };
static bool n_mass(char const *u) { return !strcmp(u, "g") || !strcmp(u, "kg") || !strcmp(u, "tonnes"); }
static sci_unit_t const nu_long[] = { { "min", 60, 0 }, { "s", 1, 0 }, { "h", 3600, 0 }, { "days", 86400, 0 }, { 0 } };
static sci_unit_t const nu_per[] = { { "per min", 1, 0 }, { "per s", 1, 0 }, { "per h", 1, 0 }, { "per day", 1, 0 }, { 0 } };
static nrate_t const nr_flow[] = { { "per min", 1, 60, "", "min" }, { "per s", 1, 1, "", "s" }, { "per h", 1, 3600, "", "h" }, { "per day", 1, 86400, "", "days" }, { 0 } };
enum { NK_SPEED, NK_DENS, NK_PRES, NK_POP, NK_FLOW };
static nkind_t const nkind[] = {
    { "distance", "time", "speed", "Average speed", nr_speed }, { "mass", "volume", "density", "Density of it all", nr_dens },
    { "force", "area", "pressure", "Pressure of it all", nr_pres }, { "population", "area", "population density", "Density of it all", nr_pop },
    { "amount", "time", "rate", "Rate of it all", nr_flow },
};
/* fields: D/T/S the first, J what comes next, E/U/V the second, L/M/A the two together */
#define TRIPLE(W, wu, A, au, R, ru, wl, al, rl, both, sameR, sameW, sameA) \
    { 'D', W, NULL, wu, SF_POS }, { 'T', A, NULL, au, SF_POS }, { 'S', R, NULL, ru, SF_POS }, \
    { 'J', "And then", NULL, NULL, 0, .opts = "nothing else|" both "|" sameR "|" sameW "|" sameA }, \
    { 'E', "2nd " wl, NULL, wu, SF_POS, .when = 'J', .on = 22 }, { 'U', "2nd " al, NULL, au, SF_POS, .when = 'J', .on = 14 }, \
    { 'V', "2nd " rl, NULL, ru, SF_POS, .when = 'J', .on = 26 }, \
    { 'L', "Total " wl, NULL, wu, SF_POS, .when = 'J', .on = 2 }, { 'M', "Total " al, NULL, au, SF_POS, .when = 'J', .on = 2 }
static sci_field_t const speed_f[] = {
    TRIPLE("Distance", nu_dist, "Time", nu_hour, "Speed", nu_speed, "distance", "time", "speed", "2nd part of the trip", "another, same speed", "another, same distance", "another, same time"),
    { 'A', "Average speed", NULL, nu_speed, SF_POS, .when = 'J', .on = 2 },
    { 'K', "Leaves at (24 h)", NULL, NULL, SF_GE0, .ph = "(9.30 is 9:30)", .when = 'J', .on = 3 },
};
static sci_field_t const dens_f[] = {
    TRIPLE("Mass", nu_mass, "Volume", nu_vol, "Density", nu_dens, "mass", "volume", "density", "mixed with a 2nd", "another, same density", "another, same mass", "another, same volume"),
    { 'A', "Density of the mix", NULL, nu_dens, SF_POS, .when = 'J', .on = 2 },
};
static sci_field_t const press_f[] = {
    TRIPLE("Force", nu_force, "Area", nu_area, "Pressure", nu_pres, "force", "area", "pressure", "a 2nd one added", "another, same pressure", "another, same force", "another, same area"),
    { 'P', "Face: length", NULL, nu_side, SF_POS, .ph = "(rectangle)", .when = 'J', .on = 1 },
    { 'Q', "Face: width", NULL, nu_side, SF_POS, .ph = "(rectangle)", .when = 'J', .on = 1 },
};
static sci_field_t const pop_f[] = {
    TRIPLE("Population", NULL, "Area", nu_land, "Population density", nu_pop, "population", "area", "density", "a 2nd place, together", "another, same density", "another, same population", "the same area, later"),
};
static sci_field_t const flow_f[] = {
    TRIPLE("Amount", nu_what, "Time", nu_long, "Rate", nu_per, "amount", "time", "rate", "a 2nd part", "another, same rate", "another, same amount", "another, same time"),
    { 'C', "Rate is in", .opts = "as the amount|litres|ml|cm" S3 "|m" S3 "|g|kg|tonnes" },      /* (as nu_what) */
};
static double n_k(char sym, bool time_kind, int kind)       /* its row's unit in the first one's */
{
    static sci_unit_t const *const wu[] = { nu_dist, nu_mass, nu_force, NULL, nu_what }, *const au[] = { nu_hour, nu_vol, nu_area, nu_land, nu_long };
    sci_unit_t const *u = time_kind ? au[kind] : wu[kind];
    char const *s = sci_unit(sym);
    for(; u && u->name; u++) if(!strcmp(u->name, s)) return u->k;
    return 1;
}
static char const *n_hm(double s)           /* seconds as "5 h 28 min" */
{
    static char t[2][40];
    static int k;
    k ^= 1;
    long all = lround(s), h = all / 3600, m = all % 3600 / 60, r = all % 60;
    int o = 0;
    if(h) {
        if(r) { all = lround(s / 60); h = all / 60; m = all % 60; }         /* an hour or more: to the minute */
        o = snprintf(t[k], sizeof t[0], "%ld h", h);
        if(m) snprintf(t[k] + o, sizeof t[0] - o, " %ld min", m);
        return t[k];
    }
    if(m) o = snprintf(t[k], sizeof t[0], "%ld min", m);
    if(r || !m) snprintf(t[k] + o, sizeof t[0] - o, "%s%ld s", m ? " " : "", r);
    return t[k];
}
static nkind_t const *nK;
static nrate_t const *nU;
static char const *nF;          /* Rate: the unit of every amount in the working */
static double nFk;
static char const *nF_sp(void) { static char t[12]; snprintf(t, sizeof t, "%s ", nF); return t; }
static char const *n_what(int i) { static char const *const p[] = { "", "2nd ", "Total " }; return p[i]; }
static bool n_step(int i, int mode, double *w, double *a, double *r)       /* one of the three from the other two */
{
    bool hw = !isnan(w[i]), ha = !isnan(a[i]), hr = !isnan(r[i]);
    if(hw + ha + hr != 2) return false;
    char const *an = nU->an, *wn = nU->wn;
    if(nK == &nkind[NK_FLOW]) wn = nF;
    if(!hr) {
        r[i] = w[i] / a[i];
        g_ln("%s%s=" SFRAC("%s", "%s") "=" SFRAC("%N", "%N") "=%N %s%s", i == 2 ? "" : n_what(i), i == 2 ? nK->all : nK->r, nK->w, nK->a, w[i], a[i], r[i], nK == &nkind[NK_FLOW] && *wn ? nF_sp() : "", nU->name);
    }
    else if(!ha) { a[i] = w[i] / r[i]; g_ln("%s%s=" SFRAC("%s", "%s") "=" SFRAC("%N", "%N") "=%N %s", n_what(i), nK->a, nK->w, nK->r, w[i], r[i], a[i], an); }
    else { w[i] = r[i] * a[i]; g_ln("%s%s=%s" S_X "%s=%N" S_X "%N=%N %s", n_what(i), nK->w, nK->r, nK->a, r[i], a[i], w[i], wn); }
    (void)mode;
    return true;
}
static bool n_add(double *v, char const *what, char const *unit)        /* 1st + 2nd = total */
{
    if(isnan(v[0]) + isnan(v[1]) + isnan(v[2]) != 1) return false;
    if(isnan(v[2])) { v[2] = v[0] + v[1]; g_ln("Total %s=%N+%N=%N %s", what, v[0], v[1], v[2], unit); return true; }
    int i = isnan(v[0]) ? 0 : 1;
    v[i] = v[2] - v[1 - i];
    g_ln("%s%s=%N-%N=%N %s", n_what(i), what, v[2], v[1 - i], v[i], unit);
    return true;
}
static bool triple(void)
{
    int kind = sci_arg, mode = sci_opt('J');
    static char const ws[] = "DEL", as[] = "TUM", rs[] = "SVA";
    double w[3], a[3], r[3];
    bool gw[3], ga[3], gr[3], any = false, sq = false, km = false, mi = false;
    nK = &nkind[kind];
    int np = mode == 1 ? 3 : mode ? 2 : 1;
    char const *ur = "";
    for(int i = 0; i < 3; i++) {
        bool on = i < np, hs = on && (i < 2 || kind <= NK_DENS);
        w[i] = on ? sci_v(ws[i]) : NAN; a[i] = on ? sci_v(as[i]) : NAN; r[i] = hs ? sci_v(rs[i]) : NAN;
        if(i == 1 && mode == 2) r[1] = NAN;
        if(i == 1 && mode == 3) w[1] = NAN;
        if(i == 1 && mode == 4) a[1] = NAN;
        gw[i] = !isnan(w[i]); ga[i] = !isnan(a[i]); gr[i] = !isnan(r[i]);
        any |= gw[i] || ga[i] || gr[i];
        if(gr[i] && !*ur) ur = sci_unit(rs[i]);
        if(gw[i]) n_sum_k(ws[i], i ? i == 1 ? "2nd" : "Total" : nK->w, n_k(ws[i], false, kind));
        if(ga[i]) n_sum_k(as[i], i ? i == 1 ? "2nd" : "Total" : nK->a, n_k(as[i], true, kind));
    }
    if(!any) return g_fail("Not enough values\0" "Fill in what the question gives");
    nF = "";
    nFk = 1;
    if(kind == NK_FLOW) {                       /* the first row's unit; the others are turned into it */
        sci_unit_t const *in = &nu_what[sci_opt('C')];
        nF = in->name;
        nFk = in->k;
        for(int i = 0; i < np && !*nF; i++) if(!(mode == 3 && i == 1)) { nF = sci_unit(ws[i]); nFk = n_k(ws[i], false, kind); }
        for(int i = 0; i < np; i++) {
            char const *u = mode == 3 && i == 1 ? "" : sci_unit(ws[i]);
            if(*u && n_mass(u) != n_mass(nF)) return g_fail("Two kinds of unit\0" "Litres and kg can't be mixed: check the rows");
            if(gw[i] && !*u && *nF) sci_check("%s%s: no unit chosen, counted as %s", n_what(i), nK->w, nF);
        }
        if(*nF && (gr[0] || gr[1] || gr[2])) sci_check("!The rate is counted in %s (see: Rate is in)", nF);
    }
    double side[2] = { NAN, NAN };
    if(kind == NK_PRES && !mode) {
        side[0] = sci_v('P'); side[1] = sci_v('Q');
        if(!isnan(side[0]) && !isnan(side[1])) {
            if(ga[0]) return g_fail("Too many values\0" "The area, or the length and width");
            a[0] = side[0] * side[1];
            g_ln("Area=%N" S_X "%N=%N m" S2, side[0], side[1], a[0]);
        }
    }
    /* the unit to work in: a rate's own, else the one that fits the first number typed */
    nU = NULL;
    for(nrate_t const *u = nK->u; u->name && *ur; u++) if(!strcmp(u->name, ur)) nU = u;
    if(!nU) {
        char const *uw = "", *ua = "";
        for(int i = 2; i >= 0; i--) { if(gw[i]) uw = sci_unit(ws[i]); if(ga[i]) ua = sci_unit(as[i]); }
        int best = 0;
        for(nrate_t const *u = nK->u; u->name; u++) {
            int s = 1 + (kind != NK_FLOW && *uw && !strcmp(u->wn, uw)) * 4 + (*ua && !strcmp(u->an, ua)) * 2 + !strcmp(u->name, sci_unit('S'));
            if(kind == NK_FLOW) s = 1 + 2 * !strcmp(u->name, sci_unit('S'));
            if(s > best) { best = s; nU = u; }
        }
    }
    for(int i = 0; i < 3; i++) {                /* everything in it: each change is a line */
        if(gw[i]) {
            char const *u = sci_unit(ws[i]);
            km |= !strcmp(u, "km") || !strcmp(u, "m"); mi |= !strcmp(u, "miles");
            double k = n_k(ws[i], false, kind), v = w[i];
            if(kind != NK_FLOW) w[i] /= nU->w;
            else if(*u) w[i] /= nFk;
            if(kind == NK_FLOW ? *u && strcmp(u, nF) : k != nU->w) g_ln("%s%s=%N %s=%N %s", n_what(i), nK->w, v / k, u, w[i], kind == NK_FLOW ? nF : nU->wn);
        }
        if(ga[i]) {
            double k = n_k(as[i], true, kind), v = a[i], h = fmod(v / 36, 100);
            if(k == 3600 && !sci_sum(as[i]) && h > 1e-6 && h < 59.5 && fabs(h - round(h)) < 1e-6 && lround(h) % 25) sci_check("!%s h is %s. For hours and minutes type 5+20/60", nn(v / k), n_hm(v));
            sq |= !strcmp(sci_unit(as[i]), "sq. miles");
            a[i] /= nU->a;
            if(k != nU->a) g_ln("%s%s=%N %s=%N %s", n_what(i), nK->a, v / k, sci_unit(as[i]), a[i], nU->an);
        }
        else if(!isnan(a[i])) a[i] /= nU->a;            /* (length x width) */
        if(gr[i]) {
            char const *u = sci_unit(rs[i]);
            km |= !strcmp(u, "km/h") || !strcmp(u, "m/s") || !strcmp(u, "m/min"); mi |= !strcmp(u, "mph");
            for(nrate_t const *q = nK->u; q->name; q++) if(!strcmp(q->name, u) && q != nU) {
                double v = r[i];
                r[i] = v * q->w / q->a * nU->a / nU->w;
                g_ln("%s%s=%N %s=%N %s", i == 2 ? "" : n_what(i), i == 2 ? nK->all : nK->r, v, u, r[i], nU->name);
            }
        }
    }
    for(bool did = true; did; ) {
        did = false;
        for(int i = 0; i < np && !did; i++) did = n_step(i, mode, w, a, r);
        if(did) continue;
        if(mode == 1) {
            char const *wn = kind == NK_FLOW ? nF : nU->wn;
            did = n_add(w, nK->w, wn) || n_add(a, nK->a, nU->an);
        }
        else if(mode) {
            double *s = mode == 2 ? r : mode == 3 ? w : a;
            char const *q = mode == 2 ? nK->r : mode == 3 ? nK->w : nK->a, *u = mode == 2 ? nU->name : mode == 3 ? kind == NK_FLOW ? nF : nU->wn : nU->an;
            if(isnan(s[0]) != isnan(s[1])) { int i = isnan(s[0]) ? 0 : 1; s[i] = s[1 - i]; g_ln("Same %s: %N %s", q, s[i], u); did = true; }
        }
    }
    /* what was given must agree, and be possible */
    bool found = false;
    for(int i = 0; i < np; i++) {
        if((w[i] <= 0 || a[i] <= 0 || r[i] <= 0)) return g_fail("Check the values:\0" "The total is less than one part");
        if(!isnan(w[i]) && !isnan(a[i]) && !isnan(r[i]) && fabs(w[i] - r[i] * a[i]) > 0.01 * w[i]) return g_fail("The values don't agree\0" "Clear the one you want ([DEL])");
        found |= (!gw[i] && !isnan(w[i])) || (!ga[i] && !isnan(a[i])) || (!gr[i] && !isnan(r[i]));
    }
    if(mode == 1 && ((!isnan(w[0] + w[1] + w[2]) && fabs(w[0] + w[1] - w[2]) > 0.01 * w[2]) || (!isnan(a[0] + a[1] + a[2]) && fabs(a[0] + a[1] - a[2]) > 0.01 * a[2]))) return g_fail("The values don't agree\0" "The two parts don't add up to the total");
    bool lone = isnan(w[0]) || isnan(a[0]) || isnan(r[0]);
    if(!found || (mode == 0 && lone)) {
        char t[80];
        snprintf(t, sizeof t, "Fill in two of: %s, %s, %s", nK->w, nK->a, nK->r);
        return sci_fail(lone ? "Not enough values" : "Nothing to find", lone ? t : "Clear the one you want ([DEL])");
    }
    char const *W = kind == NK_SPEED ? "Distance" : kind == NK_DENS ? "Mass" : kind == NK_PRES ? "Force" : kind == NK_POP ? "Population" : "Amount";
    char const *A = kind == NK_DENS ? "Volume" : kind == NK_PRES || kind == NK_POP ? "Area" : "Time";
    char const *R = kind == NK_SPEED ? "Speed" : kind == NK_DENS ? "Density" : kind == NK_PRES ? "Pressure" : kind == NK_POP ? "Population density" : "Rate";
    bool miles = !strcmp(nU->name, "mph") && !km;     /* all in miles: a row left at km answers in miles too */
    bool km2 = km, mi2 = mi;                /* the units of a speed and of the answers count too */
    for(int i = 0; i < 3; i++) if(gr[i]) { char const *u = i < 2 ? sci_unit(rs[i]) : ""; mi2 |= !strcmp(u, "mph"); km2 |= *u && strcmp(u, "mph"); }
    for(int k = np - 1; k >= 0; k--) {          /* the last one is what is mostly asked */
        int i = mode == 1 ? k : np - 1 - k;
        char b[44];
        bool same_r = mode == 2 && i == 1;
        if(!gr[i] && !isnan(r[i]) && !same_r) {
            char const *u = i < 2 || kind <= NK_DENS ? sci_unit(rs[i]) : sci_unit('S');
            if(miles && !strcmp(u, "km/h")) u = nU->name;
            double base = r[i] * nU->w / nU->a, v = r[i];
            for(nrate_t const *q = nK->u; q->name; q++) if(!strcmp(q->name, u)) v = base * q->a / q->w;
            if(i == 2) snprintf(b, sizeof b, "%s", nK->all); else snprintf(b, sizeof b, "%s%s", i ? "2nd " : "", i ? nK->r : R);
            char uu[40];
            char const *am = kind == NK_FLOW && *nF ? nF_sp() : "";
            bool two = *ur && strcmp(u, nU->name);      /* first as the rate typed */
            if(two) { snprintf(uu, sizeof uu, "%s%s", am, nU->name); n_ans(b, r[i], uu); }
            snprintf(uu, sizeof uu, "%s%s", am, u);
            n_ans(two ? "that is" : b, v, uu);
            if(!strcmp(u, "mph")) mi2 = true; else km2 = true;
            char o[90];
            int l = snprintf(o, sizeof o, "%s: %s %s", b, nn(v), u);
            int more = 0;
            for(nrate_t const *q = nK->u; q->name; q++) {
                bool imp = !strcmp(q->name, "mph"), useful = kind == NK_SPEED ? (imp ? mi : strcmp(q->name, "m/min") && (km || !mi)) : kind == NK_POP ? sq || !strcmp(nU->name, "per sq. mile") : q == nU;
                if(strcmp(q->name, u) && (useful || q == nU) && l < 60) { l += snprintf(o + l, sizeof o - l, "=%s %s", nn(base * q->a / q->w), q->name); more++; }
            }
            if(more) sci_line("%s", o);
        }
        if(!ga[i] && !isnan(a[i]) && !(mode == 4 && i == 1)) {
            double base = a[i] * nU->a, kk = n_k(as[i], true, kind);
            snprintf(b, sizeof b, "%s%s", i == 2 ? "Total " : i ? "2nd " : "", i ? nK->a : A);
            if((kind == NK_SPEED || kind == NK_FLOW) && kk != nU->a) g_ln("%s=%N %s=%N %s", b, a[i], nU->an, base / kk, sci_unit(as[i]));
            n_ans(b, base / kk, sci_unit(as[i]));
            if((kind == NK_SPEED || kind == NK_FLOW) && base < 360000 && (base >= 60) && fabs(base / kk - round(base / kk)) > 1e-9) { snprintf(b, sizeof b, "%s%s", i == 2 ? "Total: " : i ? "2nd: " : "", "that is"); sci_ans_text(b, n_hm(base)); }
        }
        if(!gw[i] && !isnan(w[i]) && !(mode == 3 && i == 1)) {
            snprintf(b, sizeof b, "%s%s", i == 2 ? "Total " : i ? "2nd " : "", i ? nK->w : W);
            char const *u = sci_unit(ws[i]);
            double wk = n_k(ws[i], false, kind);
            if(kind == NK_FLOW && !*u) { u = nF; wk = nFk; }
            if(miles && !strcmp(u, "km")) { u = "miles"; wk = nU->w; }
            double from = kind == NK_FLOW ? nFk : nU->w, v = w[i] * from / wk;
            if(wk != from) g_ln("%s=%N %s=%N %s", b, w[i], kind == NK_FLOW ? nF : nU->wn, v, u);
            n_ans(b, v, u);
            if(!strcmp(u, "miles")) mi2 = true; else km2 = true;
            if(kind == NK_FLOW) {
                char const *u2 = !strcmp(u, "kg") ? "tonnes" : !strcmp(u, "g") ? "kg" : !strcmp(u, "ml") || !strcmp(u, "cm" S3) ? "litres" : !strcmp(u, "litres") ? "m" S3 : NULL;
                if(u2) { g_ln("%s=" SFRAC("%N", "1000") "=%N %s", b, v, v / 1000, u2); n_ans("that is", v / 1000, u2); }
            }
        }
    }
    if(kind == NK_PRES && !mode && isnan(side[0]) != isnan(side[1])) {
        double k = isnan(side[0]) ? side[1] : side[0], area = a[0] * nU->a;
        char s = isnan(side[0]) ? 'P' : 'Q';
        double q = !strcmp(sci_unit(s), "cm") ? 0.01 : !strcmp(sci_unit(s), "mm") ? 0.001 : 1;
        g_ln("%s=" SFRAC("%N", "%N") "=%N m", s == 'P' ? "Length" : "Width", area, k, area / k);
        n_ans(s == 'P' ? "Face: length" : "Face: width", area / k / q, sci_unit(s));
    }
    if(kind == NK_SPEED && mode < 2 && sci_has('K')) {
        double t = sci_v('K'), h = floor(t + 1e-9), m = round((t - h) * 100), all = mode ? a[2] : a[0];
        if(h > 23 || m > 59 || fabs((t - h) * 100 - m) > 1e-6) return g_fail("Leaves at\0" "Type 9.30 for 9:30, 14.05 for 14:05");
        if(!isnan(all)) {
            long e = lround(h * 60 + m + ceil(all * nU->a / 60 - 1e-6)), d = e / 1440;
            e %= 1440;
            char b[40];
            snprintf(b, sizeof b, "%ld:%02ld%s", e / 60, e % 60, d ? " (next day)" : "");
            sci_line("Leaves %.0f:%02.0f, %s later: %s", h, m, n_hm(all * nU->a), b);
            sci_ans_text("Arrives at", b);
        }
    }
    if(kind == NK_SPEED && km2 && mi2) sci_check("Used 1 mile=1.6 km (5 miles=8 km)");
    if(kind == NK_POP && sq) sci_check("Used 1 square mile=2.6 km" S2);
    return true;
}

/* two objects compared by ratios: the third ratio, and the second one's values */
#define TWO(W, A, R, wu, au, ru) { \
    PART('A', W " ratio: 1st", .ph = "(not given)"), PART('B', W " ratio: 2nd", .ph = "(not given)"), \
    PART('C', A " ratio: 1st", .ph = "(not given)"), PART('D', A " ratio: 2nd", .ph = "(not given)"), \
    PART('E', R " ratio: 1st", .ph = "(not given)"), PART('F', R " ratio: 2nd", .ph = "(not given)"), \
    { 'X', "1st: " W, NULL, wu, SF_POS, .ph = "(not given)" }, { 'Y', "1st: " A, NULL, au, SF_POS, .ph = "(not given)" }, { 'Z', "1st: " R, NULL, ru, SF_POS, .ph = "(not given)" } }
static sci_unit_t const n1_N[] = { { "N", 1, 0 }, { 0 } }, n1_m2[] = { { "m" S2, 1, 0 }, { 0 } }, n1_pr[] = { { "N/m" S2, 1, 0 }, { 0 } };
static sci_unit_t const n1_g[] = { { "g", 1, 0 }, { 0 } }, n1_c3[] = { { "cm" S3, 1, 0 }, { 0 } }, n1_de[] = { { "g/cm" S3, 1, 0 }, { 0 } };
static sci_field_t const twop_f[] = TWO("force", "area", "pressure", n1_N, n1_m2, n1_pr);
static sci_field_t const twod_f[] = TWO("mass", "volume", "density", n1_g, n1_c3, n1_de);
static sci_field_t const twos_f[] = TWO("distance", "time", "speed", NULL, NULL, NULL);
static bool two_objects(void)
{
    nK = &nkind[sci_arg];
    char const *nm[3] = { nK->w, nK->a, nK->r };
    static char const p[] = "ABCDEF", v1[] = "XYZ", ql[] = "uvw";
    g_get("ABCDEFXYZ");
    bool given[3], gx[3];
    int have = 0, nv = 0;
    for(int i = 0; i < 3; i++) {
        char const *q = p + 2 * i;
        bool x = !isnan(gv[(int)q[0]]);
        if(x == isnan(gv[(int)q[1]])) return g_fail("Not enough values\0" "A ratio needs both its numbers");
        given[i] = x;
        gx[i] = !isnan(gv[(int)v1[i]]);
        have += x;
        nv += gx[i];
    }
    if(have < 2) return g_fail("Not enough values\0" "Fill in two of the three ratios");
    if(have == 3) return g_fail("Too many values\0" "Two of the three ratios are enough");
    g_let("u=B/A;v=D/C;w=F/E");
    g_ln("%s=" SFRAC("%s", "%s"), nm[2], nm[0], nm[1]);
    if(!given[2]) {
        g_ln("1st: " SFRAC("%{A}", "%{C}") ", 2nd: " SFRAC("%{B}", "%{D}"));
        g_let("w=(B/D)/(A/C);l=A*D;r=B*C");
        sci_line("%s 1st : 2nd=%s", nm[2], n_ratio((double[]){ gv['l'], gv['r'] }, 2));
    }
    else if(!given[0]) {
        g_ln("%s=%s" S_X "%s: %{E}" S_X "%{C} and %{F}" S_X "%{D}", nm[0], nm[2], nm[1]);
        g_let("l=E*C;r=F*D;u=r/l");
    }
    else {
        g_ln("%s=" SFRAC("%s", "%s") ": " SFRAC("%{A}", "%{E}") " and " SFRAC("%{B}", "%{F}"), nm[1], nm[0], nm[2]);
        g_let("l=A*F;r=B*E;v=r/l");
    }
    n_ratio_ans("Ratio of the third", (double[]){ gv['l'], gv['r'] }, 2);
    sci_check("The third is %s, 1st : 2nd", nm[!given[0] ? 0 : !given[1] ? 1 : 2]);
    if(nv == 3 && fabs(g_e("X-Y*Z")) > 0.01 * gv['X']) return g_fail("The values don't agree\0" "Check the 1st one's values");
    if(nv == 2) {
        if(!gx[2]) { g_let("Z=X/Y"); g_ln("1st: %s=" SFRAC("%{X}", "%{Y}") "=%{Z}", nm[2]); }
        else if(!gx[0]) { g_let("X=Z*Y"); g_ln("1st: %s=%{Z}" S_X "%{Y}=%{X}", nm[0]); }
        else { g_let("Y=X/Z"); g_ln("1st: %s=" SFRAC("%{X}", "%{Z}") "=%{Y}", nm[1]); }
    }
    for(int k = 0; k < 5; k++) {            /* k 3, 4: its line after the two it comes from */
        int i = k % 3;
        char b[40];
        gv['m'] = gv[(int)v1[i]];
        gv['n'] = gv[(int)ql[i]];
        if(k > 2 ? given[i] || nv < 2 : isnan(gv['m'])) continue;
        if(k > 2) g_ln(i ? "2nd: %s=" SFRAC("%{X*u}", "%{Z*w}") "=%{Y*v}" : "2nd: %s=%{Z*w}" S_X "%{Y*v}=%{X*u}", nm[i]);
        else if(given[i]) { gv['l'] = gv[(int)p[2 * i]]; gv['r'] = gv[(int)p[2 * i + 1]]; g_ln("2nd: %s=" SFRAC("%{m}", "%{l}") S_X "%{r}=%{m*n}", nm[i]); }
        else if(nv < 2) g_ln("2nd: %s=%{m}" S_X "%s=%{m*n}", nm[i], n_fr(gv['n']));
        else if(i == 2) g_ln("2nd: %s=" SFRAC("%{X*u}", "%{Y*v}") "=%{Z*w}", nm[2]);
        else continue;
        snprintf(b, sizeof b, "2nd: %s", nm[i]);
        n_ans(b, g_e("m*n"), sci_unit(v1[i]));
    }
    return true;
}

static sci_form_t const rate_forms[] = {
    SCI_FORM("Speed, Distance, Time", "speed distance time average speed mph km/h metres per second kilometres per hour miles hours minutes journey travels travel drive drives driving run runs race swim swims cycle train car constant wins faster slower arrive home leaves total whole",
        speed_f, NULL, .calc = triple, .arg = NK_SPEED, .note = "Two of the three give the third; each row has its own unit (LEFT, RIGHT).|45 minutes is 45 min, or 45/60 h; 2 hours 30 minutes is 2.5 h.|Two-part trip: And then=2nd part of the trip. Its average speed is total distance\xb9total time.|A slower speed over the same distance takes more time.", .list = "Speed, Distance"),
    SCI_FORM("Density, Mass, Volume", "density mass volume g/cm3 kg/m3 metal solid cuboid liquid mixture mixed alloy tin salt block weigh grams kilograms",
        dens_f, NULL, .calc = triple, .arg = NK_DENS, .note = "Two of the three give the third; each row has its own unit (LEFT, RIGHT).|A volume can be typed as a sum: 1000-700, 4" S_X "3" S_X "6.|Two things mixed: And then=mixed with a 2nd. The mix's density is total mass\xb9total volume.|Less mass or more volume: the density is less.", .list = "Density, Mass"),
    SCI_FORM("Pressure, Force, Area", "pressure force area newtons n/m2 box floor exerts exert face width length ground",
        press_f, NULL, .calc = triple, .arg = NK_PRES, .note = "A rectangular face: its length and width instead of the area; leave the one you want empty.", .list = "Pressure, Force"),
    SCI_FORM("Population Density", "population density people per square km kilometre mile miles town city area greater",
        pop_f, NULL, .calc = triple, .arg = NK_POP, .note = "Two towns: compare them in the same unit, per km" S2 ".|If the question gives another size for a square mile, type the area as 7" S_X "2.59 and leave km" S2 "."),
    SCI_FORM("Rate: Flow, Pay, Work", "rate per second minute hour day constant flow flows water tank fill leak poured concrete litres tonnes words types typing pay paid earns wage hourly how long how many days minutes seconds",
        flow_f, NULL, .calc = triple, .arg = NK_FLOW, .note = "416 words in 8 minutes, then 1534 words: And then=another, same rate.|Pay: the amount is the money, the rate is per h.|Hours and minutes: 2 h 15 min is 2+15/60 h.", .list = "Rate: Flow, Pay"),
    SCI_FORM("Two Pressures, Ratios", "pressure force area ratio ratios two objects compare",
        twop_f, NULL, .calc = two_objects, .arg = NK_PRES, .list = "Pressure Ratios"),
    SCI_FORM("Two Densities, Ratios", "density mass volume ratio ratios two objects solids metals compare",
        twod_f, NULL, .calc = two_objects, .arg = NK_DENS, .list = "Density Ratios"),
    SCI_FORM("Two Speeds, Ratios", "speed distance time ratio ratios two cars runners compare",
        twos_f, NULL, .calc = two_objects, .arg = NK_SPEED),
};

//--- Numbers and bounds ---------------------------------------------------------------------------------

/* how a value was rounded: the number typed and its unit */
static sci_unit_t const nu_round[] = { { "(which?)", 1, 0 }, { "s.f.", 1, 0 }, { "d.p.", 1, 0 }, { "(nearest)", 1, 0 }, { "d.p. cut off", 1, 0 }, { "first digits", 1, 0 }, { 0 } };
static char const *n_up(long v)             /* raised digits, for an answer */
{
    static char t[4][32];
    static int k;
    char d[16];
    int o = 0;
    k = (k + 1) & 3;
    snprintf(d, sizeof d, "%ld", v);
    for(char *p = d; *p; p++) { t[k][o++] = '\xe5'; t[k][o++] = (char)(*p == '-' ? 0xcc : 0xc0 + *p - '0'); }
    t[k][o] = 0;
    return t[k];
}
/* v rounded as row acc says lies in *lo .. *hi; false: said why not */
static bool n_bounds(char const *who, double v, char acc, double *lo, double *hi)
{
    if(!sci_has(acc)) { *lo = *hi = v; return true; }
    double n = sci_v(acc), step;
    char const *u = sci_unit(acc);
    bool cut = !strcmp(u, "d.p. cut off") || *u == 'f', sf = *u == 's' || *u == 'f';
    if(!strcmp(u, "(which?)")) return g_fail("Rounded to: which way?\0" "s.f., d.p., nearest, cut off: RIGHT");
    if(!strcmp(u, "(nearest)")) { step = n; if(!(n > 0)) return g_fail("Rounded to\0" "the nearest must be more than 0"); }
    else {
        if(n != floor(n) || n < 0 || n > 9 || (!n && sf)) return g_fail("Rounded to\0" "must be 1, 2, 3 ...");
        step = pow(10, sf ? floor(log10(fabs(v)) + 1e-12) + 1 - n : -n);
        if(!v && sf) return sci_fail(who, "0 has no significant figures");
    }
    double q = v / step;
    if(fabs(q - round(q)) > 1e-6) {
        char b[80];
        snprintf(b, sizeof b, "%s is not rounded to %s %s", nn(v), nn(n), u);
        return sci_fail("Check the rounding:", b);
    }
    *lo = cut && v >= 0 ? v : v - step / 2;
    *hi = cut && v >= 0 ? v + step : cut ? v : v + step / 2;
    bool neg = cut && v < 0;                /* towards 0: the end that is in it is the typed one */
    if(neg) *lo = v - step;
    if(*u == 's' && fabs(pow(10, round(log10(fabs(v)))) - fabs(v)) < 1e-9 * fabs(v)) { if(v > 0) *lo = v - step / 20; else *hi = v + step / 20; }    /* 100 to 1 s.f.: from 95 */
    g_ln(cut ? "%s: cut off, so from %N up to %N+%N" : "%s: half of %N is %N", who, cut ? neg ? *lo : v : step, cut ? neg ? *lo : v : step / 2, step);
    g_ln(neg ? "%N < %s \x10 %N" : "%N \x10 %s < %N", *lo, who, *hi);
    return true;
}
static sci_field_t const errint_f[] = {
    { 'X', "Rounded value", NULL, NULL, 0 },
    { 'R', "Rounded to", NULL, nu_round, SF_ASK },
    { 'K', "The value is", .opts = "the number itself|its square root|its cube root" },
};
static bool error_interval(void)
{
    double lo, hi;
    if(!sci_has('X') || !sci_has('R')) return g_fail("Not enough values\0" "The value, and how it was rounded");
    if(!n_bounds("x", sci_v('X'), 'R', &lo, &hi)) return false;
    char b[64];
    bool neg = hi == sci_v('X');           /* -3.4 cut off */
    snprintf(b, sizeof b, neg ? "%s < x \x10 %s" : "%s \x10 x < %s", nn(lo), nn(hi));
    if(strlen(b) < 33) sci_ans_text("Error interval", b);
    sci_ans_text("Lower bound (least)", nn(lo));
    sci_ans_text("Upper bound", nn(hi));
    double s = pow(10, floor(log10(hi - lo)) - 2);
    if(neg) g_ln("%N is in it, %N is not", hi, lo);
    else g_ln("%N is in it, %N is not: x can be as near to it as you like, %N ...", lo, hi, hi - s);
    if(!neg) g_ln("So x can be more than %N.", hi - s);
    int k = sci_opt('K');
    if(k) {                                 /* the root rounds to 3: from 2.5 cubed to 3.5 cubed */
        if(k == 1 && lo < 0) return g_fail("Rounded value\0" "A square root is not negative");
        double a = pow(lo, k + 1), z = pow(hi, k + 1), i = neg ? floor(a + 1e-9) + 1 : ceil(a - 1e-9), j = neg ? floor(z + 1e-9) : ceil(z - 1e-9) - 1;
        char const *up = k == 1 ? "2" : "3";
        sci_line(k == 1 ? "x is the square root, so square both ends" : "x is the cube root, so cube both ends");
        g_ln(SPOW("%N", "%s") "=%N, " SPOW("%N", "%s") "=%N", lo, up, a, hi, up, z);
        snprintf(b, sizeof b, neg ? "%s < n \x10 %s" : "%s \x10 n < %s", nn(a), nn(z));
        sci_ans_text("Number n", b);
        if(i <= j) { snprintf(b, sizeof b, "%s to %s", nn(i), nn(j)); sci_ans_text("Whole numbers", b); }
    }
    return true;
}
/* what a value was measured in, and the answer: km, hours, kg, newtons to the powers d; k of them are 1 m, s, kg, N */
static struct { char const *u; double k; int8_t d[4]; } const nb_u[] = {
    { "km", 1000, { 1 } }, { "m", 1, { 1 } }, { "cm", 0.01, { 1 } }, { "mm", 0.001, { 1 } }, { "miles", 1609.344, { 1 } },
    { "hours", 3600, { 0, 1 } }, { "min", 60, { 0, 1 } }, { "s", 1, { 0, 1 } }, { "kg", 1, { 0, 0, 1 } }, { "g", 0.001, { 0, 0, 1 } }, { "N", 1, { 0, 0, 0, 1 } },
    { "m" S2, 1, { 2 } }, { "cm" S2, 1e-4, { 2 } }, { "m" S3, 1, { 3 } }, { "cm" S3, 1e-6, { 3 } },
    { "km/h", 1 / 3.6, { 1, -1 } }, { "m/s", 1, { 1, -1 } }, { "mph", 0.44704, { 1, -1 } }, { "g/cm" S3, 1000, { -3, 0, 1 } }, { "kg/m" S3, 1, { -3, 0, 1 } },
    { "N/m" S2, 1, { -2, 0, 0, 1 } }, { "N/cm" S2, 1e4, { -2, 0, 0, 1 } },
};
static sci_unit_t const nu_dim[] = { { "(unit)", 1 }, { "km", 1 }, { "m", 1 }, { "cm", 1 }, { "mm", 1 }, { "miles", 1 }, { "hours", 1 }, { "min", 1 }, { "s", 1 },
    { "kg", 1 }, { "g", 1 }, { "N", 1 }, { "m" S2, 1 }, { "cm" S2, 1 }, { "m" S3, 1 }, { "cm" S3, 1 }, { 0 } };
static int nb_unit(char const *u) { for(int i = 0; i < (int)(sizeof nb_u / sizeof *nb_u); i++) if(u && !strcmp(nb_u[i].u, u)) return i; return -1; }
#define LETTER(n, v, r) { v, "%c", NULL, nu_dim, SF_LETTER, .on = n }, { r, "%c rounded to", NULL, nu_round, SF_LETTER, .on = n, .ph = "(exact)" }
static sci_field_t const bounds_f[] = {
    { 'X', "Formula", NULL, NULL, SF_EXPR | SF_EXACT, .ph = "(ALPHA for letters)" },
    LETTER(0, 'a', 'A'), LETTER(1, 'b', 'B'), LETTER(2, 'c', 'C'), LETTER(3, 'd', 'D'), LETTER(4, 'e', 'E'),
    { 'U', "Answer in", NULL, NULL, 0, .opts = "(as typed)|km|m|cm|m" S2 "|cm" S2 "|m" S3 "|cm" S3 "|km/h|m/s|mph|g/cm" S3 "|kg/m" S3 "|N/m" S2 "|N/cm" S2 },
};
/* the formula with numbers in place of its letters, as a line */
static char const *n_put(char const *cd, char const *l, double const *v)
{
    static char t[2][200];
    static int k;
    int o = 0;
    char const *was = NULL;
    char st[24];                            /* 1: in a fraction's top; where a product can't be going on */
    int d = 0;
    k ^= 1;
    for(char const *p = cd; *p && o < 170; ) {
        uint8_t c = (uint8_t)*p;
        bool two = c == 0xe5 || c == 0xe6 || c == 0xe7 || c == 0x7f, let = !two && (isalpha(c) || c == 0x90);
        if(let) {
            char s = c == 0x90 ? 'x' : *p;
            int i = 0;
            while(l[i] && (l[i] | 32) != (s | 32)) i++;
            if(was && (isalnum((unsigned char)*was) || *was == ')' || *was == 2 || (uint8_t)*was == 0x90)) o += snprintf(t[k] + o, sizeof t[0] - o, S_X);
            o += snprintf(t[k] + o, sizeof t[0] - o, v[i] < 0 ? "(%s)" : "%s", nn(v[i]));
            was = p++;
            continue;
        }
        if(c >= 0x81 && c <= 0x83) { t[k][o++] = *p++; t[k][o] = 0; was = NULL; continue; }       /* (the line draws sin( ) */
        if(c == 1 || c == 3 || c == 4) { if(d < 23) st[d++] = (char)c; }
        if(c == 2 && d) {
            if(st[d - 1] == 1) { st[d - 1] = 0; t[k][o++] = *p++; t[k][o] = 0; was = NULL; continue; }
            d--;
        }
        if(was && isdigit(c) && isalpha((unsigned char)*was)) o += snprintf(t[k] + o, sizeof t[0] - o, S_X);
        was = p;
        t[k][o++] = *p++;
        if(two) t[k][o++] = *p++;
        t[k][o] = 0;
    }
    return t[k];
}
static bool bounds(void)
{
    char l[8];
    int n = sci_letters(l), all = 1;
    static char const vs[] = "abcde", rs[] = "ABCDE";
    int un[5] = { 0 };
    bool units = false;
    double lo[5], hi[5], v[8], at[2][8], best[2] = { 0, 0 };
    sci_v('X');
    if(!sci_has('X') || !n) return g_fail("Not enough values\0" "Type the formula, with its letters");
    bool any = false;
    for(int i = 0; i < n; i++) {
        char who[2] = { l[i], 0 };
        if(!sci_has(vs[i])) { char b[48]; snprintf(b, sizeof b, "Fill in %c and how it was rounded", l[i]); return sci_fail("Not enough values", b); }
        if(!n_bounds(who, sci_v(vs[i]), rs[i], &lo[i], &hi[i])) return false;
        any |= sci_has(rs[i]);
        un[i] = nb_unit(sci_unit(vs[i]));
        units |= un[i] >= 0;
        if(!sci_has(rs[i])) sci_check("%c=%s taken as exact", l[i], nn(lo[i]));
        all *= 5;
    }
    if(!any) return g_fail("Not enough values\0" "Fill in how each value was rounded");
    static uint8_t const an_u[] = { 0, 0, 1, 2, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
    int au = sci_opt('U') ? an_u[sci_opt('U')] : -1;
    if(units && au < 0) return g_fail("Answer in\0" "Choose the unit of the answer");
    if(au >= 0 && !units) return g_fail("Choose each value's unit\0" "On its row: LEFT and RIGHT");
    if(!units) sci_check("!The answer is in the units you typed");
    char const *aunit = au < 0 ? "" : nb_u[au].u;
    if(au >= 0) {                           /* the letters in the answer's own units; the powers of each must fit */
        double y0, y1;
        static char const *const base[][2] = { { "km", "hours" }, { "m", "s" }, { "miles", "hours" }, { "cm", "" }, { "m", "" } };
        int b = au == 15 || !au ? 0 : au == 17 ? 2 : au == 2 || au == 12 || au == 14 || au == 18 || au == 21 ? 3 : 1;
        double ks[4] = { nb_u[nb_unit(base[b][0])].k, b == 0 || b == 2 ? 3600 : 1, au == 18 ? 0.001 : 1, 1 };
        for(int q = 0; q < 4; q++) {
            for(int i = 0; i < n; i++) v[i] = (lo[i] + hi[i]) / 2;
            if(!sci_ex_value(sci_ex(), v, &y0)) return g_fail("Can't be worked out\0" "between these bounds (dividing by 0?)");
            for(int i = 0; i < n; i++) if(un[i] >= 0) v[i] *= pow(2, nb_u[un[i]].d[q]);
            if(!sci_ex_value(sci_ex(), v, &y1) || fabs(y1 - y0 * pow(2, nb_u[au].d[q])) > 1e-9 * fabs(y1)) {
                char t[48];
                snprintf(t, sizeof t, "These units do not give %s", aunit);
                return sci_fail(t, "Check each value's unit");
            }
        }
        for(int i = 0; i < n; i++) {
            if(un[i] < 0) continue;
            double f = nb_u[un[i]].k;
            for(int q = 0; q < 4; q++) f /= pow(ks[q], nb_u[un[i]].d[q]);
            if(fabs(f - 1) < 1e-12) continue;
            char const *to = nb_u[un[i]].d[1] ? base[b][1] : nb_u[un[i]].d[2] ? (au == 18 ? "g" : "kg") : base[b][0];
            int p = nb_u[un[i]].d[0];
            g_ln("%c in %s%s: %N" S_X "%N=%N, %N" S_X "%N=%N", l[i], to, p == 2 ? S2 : p == 3 ? S3 : "", lo[i], f, lo[i] * f, hi[i], f, hi[i] * f);
            lo[i] *= f; hi[i] *= f;
        }
    }
    /* every mix of ends, quarters and middles: the most and the least must be at ends */
    bool ends[2] = { false, false };
    for(int c = 0; c < all; c++) {
        double y;
        bool end = true;
        for(int i = 0, q = c; i < n; i++, q /= 5) { int s = q % 5; v[i] = s == 4 ? hi[i] : lo[i] + (hi[i] - lo[i]) * s / 4; end &= s == 0 || s == 4; }
        if(!sci_ex_value(sci_ex(), v, &y)) return g_fail("Can't be worked out\0" "between these bounds (dividing by 0?)");
        for(int k = 0; k < 2; k++) {
            double d = k ? y - best[k] : best[k] - y;
            if(c && d <= 1e-13 * fabs(y) && !(end && !ends[k] && d >= -1e-13 * fabs(y))) continue;
            best[k] = y;
            ends[k] = end;
            memcpy(at[k], v, sizeof v);
        }
    }
    if(!ends[0] || !ends[1]) return g_fail("Can't do this formula\0" "Its most or least is not at the bounds");
    for(int k = 1; k >= 0; k--) {
        char b[80] = "";
        for(int i = 0; i < n; i++) if(lo[i] != hi[i]) snprintf(b + strlen(b), sizeof b - strlen(b), "%s%c %s", b[0] ? ", " : "", l[i], at[k][i] == lo[i] ? "lower" : "upper");
        sci_line("%s bound of the answer: %s", k ? "Upper" : "Lower", b);
        g_ln("  %s=%N", n_put(sci_ex(), l, at[k]), best[k]);
    }
    n_ans("Upper bound", best[1], aunit);
    n_ans("Lower bound", best[0], aunit);
    g_ln("Error interval: %N \x10 answer < %N", best[0], best[1]);
    for(int s = 6; s >= 0; s--) {
        if(!s) { sci_line("The bounds do not agree even to 1 s.f."); break; }
        double x = n_sf(best[0], s);
        if(x != n_sf(best[1], s)) continue;
        char b[40];
        snprintf(b, sizeof b, "%s %s%s(%d s.f.)", sci_n(x, s), aunit, *aunit ? " " : "", s);
        sci_ans_text("Suitable accuracy", b);
        sci_line("Both bounds are %s to %d s.f., so that is a suitable degree of accuracy.", sci_n(x, s), s);
        break;
    }
    return true;
}

static sci_field_t const est_f[] = {
    { 'X', "Calculation", NULL, NULL, SF_EXPR | SF_EXACT },
    { 'R', "Round each number to", NULL, NULL, 0, .opts = "1 s.f.|2 s.f.|the nearest whole number" },
};
/* the calculation with its numbers rounded (only >= 0: just that one), into out; how many numbers there are */
static int est_put(int only, char *out, int size, char *up, char *down, int room)
{
    int o = 0, depth = 0, pow_at = 0, n = 0;
    bool frac[24] = { false };
    *out = 0;
    for(char const *p = sci_ex(); *p && o < size - 30; ) {
        uint8_t c = (uint8_t)*p;
        if(c == 1 || c == 3 || c == 4) { if(depth < 23) frac[++depth] = c == 1; if(c == 4 && !pow_at) pow_at = depth; }
        if(c == 2) { if(frac[depth]) frac[depth] = false; else { if(pow_at == depth) pow_at = 0; if(depth) depth--; } }
        if(!pow_at && (isdigit(c) || c == '.')) {       /* a number; a power stays as it is */
            char b[24];
            int k = 0;
            while((isdigit((unsigned char)*p) || *p == '.') && k < 22) b[k++] = *p++;
            b[k] = 0;
            double v = strtod(b, NULL), r = sci_opt('R') == 2 ? floor(v + 0.5) : n_sf(v, sci_opt('R') + 1);
            if(only >= 0 && only != n) r = v;
            n++;
            o += snprintf(out + o, size - o, "%s", nn(r));
            if(r != v && up) {
                char *q = r > v ? up : down;
                snprintf(q + strlen(q), room - strlen(q), "%s%s to %s", *q ? ", " : "", b, nn(r));
            }
            continue;
        }
        out[o++] = *p++;
        if((c == 0xe5 || c == 0xe6 || c == 0xe7 || c == 0x7f) && *p) out[o++] = *p++;
        out[o] = 0;
    }
    return n;
}
static bool estimate(void)
{
    char out[160], one[160], up[100] = "", down[100] = "";
    double e, x, y;
    sci_v('X');
    if(!sci_has('X')) return g_fail("Not enough values\0" "Type the calculation as it is printed");
    int n = est_put(-1, out, sizeof out, up, down, sizeof up);
    if(!sci_ex_value(sci_ex(), NULL, &x) || !sci_ex_value(out, NULL, &e)) return g_fail("Can't be worked out\0" "Check the calculation");
    if(*down) sci_line("Rounded down: %s", down);
    if(*up) sci_line("Rounded up: %s", up);
    if(!*up && !*down) sci_line("Nothing to round");
    sci_line("Estimate=%s=%s", out, n_fr(e));
    n_ans0("Estimate", e);
    bool big = e > x, all = true;
    sci_ans_text("The estimate is", fabs(e - x) < 1e-12 * fabs(x) ? "exact" : big ? "too big" : "too small");
    g_ln("Exact value: %N", x);
    /* a reason only where every number's rounding, alone, moves the answer that way */
    for(int i = 0; i < n; i++) { est_put(i, one, sizeof one, NULL, NULL, 0); if(sci_ex_value(one, NULL, &y) && (big ? y < x : y > x) && fabs(y - x) > 1e-12 * fabs(x)) all = false; }
    if(all && !*up != !*down && fabs(e - x) >= 1e-12 * fabs(x)) {
        bool dn = *down;
        sci_line("Why: %s rounded %s%s", strchr(dn ? down : up, ',') ? "the numbers were all" : "the number was", dn ? "down" : "up",
            big != dn ? "" : dn ? ", and dividing by (or taking away) less gives more" : ", and dividing by (or taking away) more gives less");
    }
    return true;
}

static char const *n_plain(double v)        /* an ordinary number: no power of ten; NULL: too long */
{
    static char t[2][48];
    static int k;
    k ^= 1;
    if(!v) return "0";
    int e = (int)floor(log10(fabs(v)) + 1e-12), dp = 9 - e;
    if(e > 24 || e < -20) return NULL;
    char f[8];
    snprintf(f, sizeof f, "%%.%df", dp < 0 ? 0 : dp > 30 ? 30 : dp);
    snprintf(t[k], sizeof t[0], f, dp < 0 ? n_sf(v, 10) : v);
    char *p = strchr(t[k], '.');
    if(p) { int n = (int)strlen(t[k]); while(t[k][n - 1] == '0') t[k][--n] = 0; if(t[k][n - 1] == '.') t[k][--n] = 0; }
    return strlen(t[k]) < 33 ? t[k] : NULL;
}
static sci_field_t const std_f[] = {
    { 'X', "Number or calculation", NULL, NULL, SF_EXPR | SF_EXACT },
    { 'N', "Rounded to (s.f.)", NULL, NULL, SF_POS | SF_WHOLE | SF_EXACT, .ph = "(not rounded)" },
};
static bool standard_form(void)
{
    double x;
    sci_v('X');
    if(!sci_has('X')) return g_fail("Not enough values\0" "Type the number or the calculation");
    if(!sci_ex_value(sci_ex(), NULL, &x)) return g_fail("Can't be worked out\0" "Too big, or dividing by 0");
    double y = x;
    if(sci_has('N')) { double n = sci_v('N'); if(n > 9) return g_fail("Rounded to (s.f.)\0" "must be 1 to 9"); y = n_sf(x, (int)n); }
    if(x) { char const *o = n_plain(x); if(strcmp(sci_ex(), o ? o : n_std(x))) sci_line("%s=%s", sci_ex(), o ? o : n_std(x)); }
    if(y != x) { char const *o = n_plain(x), *w = n_plain(y); g_ln("To %N s.f.: %s becomes %s", sci_v('N'), o ? o : n_std(x), w ? w : n_std(y)); }     /* (never "=": it is not equal) */
    x = y;
    if(!x) { sci_ans_text("Ordinary number", "0"); return true; }
    char const *s = n_std(x), *q = strstr(s, S_X), *pl = n_plain(x);
    char m[24], b[48];
    int e = (int)floor(log10(fabs(x)) + 1e-12);
    memcpy(m, s, q - s);
    m[q - s] = 0;
    if(fabs(strtod(m, NULL)) >= 10 || fabs(strtod(m, NULL)) < 1) return g_fail("Can't be worked out\0" "Check the number");
    e = atoi(strchr(s, 4) + 1);
    snprintf(b, sizeof b, "%s" S_X "10%s", m, n_up(e));
    sci_ans_text("Standard form", b);
    if(pl) sci_ans_text("Ordinary number", pl);
    sci_line("Standard form: one digit from 1 to 9 before the point.");
    if(e) sci_line("The point moves %d place%s to the %s: 10\4%d\2", abs(e), abs(e) == 1 ? "" : "s", e > 0 ? "left" : "right", e);
    return true;
}

static sci_unit_t const nu_pc[] = { { "a number", 1, 0 }, { "%", 0.01, 0 }, { 0 } };
static sci_field_t const fdp_f[] = { { 'X', "Fraction, decimal, %", NULL, nu_pc, 0 } };
static bool fraction_dec(void)
{
    if(!sci_has('X')) return g_fail("Not enough values\0" "Type a fraction, a decimal or a %");
    double x = sci_v('X');
    long p, q;
    char b[48];
    bool pc = !strcmp(sci_unit('X'), "%"), fr = n_frac(x, &p, &q);

    if(pc) g_ln("%N %%=" SFRAC("%N", "100") "=%s", x * 100, x * 100, n_fr(x));
    if(fr) { snprintf(b, sizeof b, q == 1 ? "%ld" : "%ld/%ld", p, q); sci_ans_text("Fraction", b); }
    if(fr && q > 1 && labs(p) > q) { snprintf(b, sizeof b, "%s%ld and %ld/%ld", p < 0 ? "-" : "", labs(p) / q, labs(p) % q, q); sci_ans_text("Mixed number", b); }
    sci_ans_text("Decimal", nn(x));
    snprintf(b, sizeof b, "%s %%", nn(x * 100));
    sci_ans_text("Percentage", b);
    g_ln("Percentage: %N" S_X "100=%N %%", x, x * 100);
    if(x) {
        if(fr && p != 1) { snprintf(b, sizeof b, labs(p) == 1 ? "%s%ld" : "%s%ld/%ld", p < 0 ? "-" : "", q, labs(p)); sci_ans_text("Reciprocal (1 \xb9 it)", b); }
        else sci_ans_text("Reciprocal (1 \xb9 it)", nn(1 / x));
        if(fr) sci_line("Reciprocal: the fraction upside down, %s", n_fr(1 / x));
    }
    return true;
}

static sci_grid_t const order_g = { 8, 2, { "It is a", "Number" }, "sx", .sides = "Number|Percentage" };
static bool in_order(void)
{
    double v[8];
    char t[8][40];
    int ix[8], n = 0;
    for(int r = 0; r < 8; r++) {
        if(isnan(sci_num(r, 1))) continue;
        bool pc = sci_cell(r, 0)[0] == '1';
        char const *s = sci_cell(r, 1);
        v[n] = pc ? sci_num(r, 1) / 100 : sci_num(r, 1);
        snprintf(t[n], sizeof t[0], pc ? "%s %%" : "%s", strspn(s, "0123456789.-") == strlen(s) ? s : n_fr(sci_num(r, 1)));
        g_ln(strcmp(t[n], nn(v[n])) ? "%s=%N" : "%s", t[n], v[n]);
        int j = n;
        while(j && v[ix[j - 1]] > v[n]) { ix[j] = ix[j - 1]; j--; }
        ix[j] = n++;
    }
    if(n < 2) return g_fail("Not enough values\0" "Type at least two numbers");
    char b[220] = "";
    for(int i = 0; i < n; i++) snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s", !i ? "" : v[ix[i]] == v[ix[i - 1]] ? "=" : " < ", t[ix[i]]);
    sci_check("%s", b);
    for(int k = 0; k < 2; k++) {
        int i = ix[k ? n - 1 : 0];
        char s[24];
        snprintf(s, sizeof s, "%s (row %d)", nn(v[i]), i + 1);
        sci_ans_text(k ? "Biggest" : "Smallest", s);
    }
    return true;
}

static sci_field_t const recur_f[] = {
    { 'N', "Digits before the dots", NULL, NULL, SF_GE0, .ph = "(0.1 for 0.12323...)" },
    { 'R', "Digits that recur", NULL, NULL, SF_GE0 | SF_WHOLE, .ph = "(23 for 0.12323...)" },
};
static bool recurring(void)
{
    char const *N = sci_has('N') ? sci_typed('N') : "0", *R = sci_typed('R');
    char all[40], d0[24] = "", b[64], n0[24];
    if(*N == '.') { snprintf(n0, sizeof n0, "0%s", N); N = n0; }     /* .1 typed: 0.1 */
    if(!sci_has('R')) return g_fail("Not enough values\0" "Fill in the digits that recur");
    int L = (int)strlen(R), k = 0;
    if(sci_has('N') && !strchr(N, '.')) {       /* 2 and 7: 2.777... or 0.2777...? */
        if(sci_v('N')) return g_fail("Type it with its point\0" "0.2 for 0.2777..., 2. for 2.777...");
        sci_check("Read as 0.%s%s%s... For 0.0%s... type 0.0", R, R, L < 2 ? R : "", R);
    }
    if(strspn(R, "0123456789") != (size_t)L || strspn(N, "0123456789.") != strlen(N)) return g_fail("Only digits here\0" "0.12323... is 0.1 and 23");
    char const *dot = strchr(N, '.');
    int d = dot ? (int)strlen(dot + 1) : 0;
    if(d + L > 9 || strlen(N) > 10) return g_fail("Too many digits\0" "At most 9 after the point");
    for(char const *p = N; *p; p++) if(*p != '.') { d0[k++] = *p; d0[k] = 0; }
    double T = pow(10, d), U = pow(10, d + L), lo = strtod(d0, NULL), hi = lo * pow(10, L) + strtod(R, NULL);
    if(!strtod(R, NULL)) return g_fail("Digits that recur\0" "can't all be 0");
    /* a number with the recurring part after its point: whole part w, digits from the start of R */
    snprintf(all, sizeof all, "%s%s%s", N, dot ? "" : ".", R);
    while((int)strlen(all) < 9 + d || (int)strlen(all) < (int)strlen(N) + 2 * L) { if(strlen(all) + L > 36) break; strcat(all, R); }
    sci_line("x=%s...", all);
    char tail[24] = "";
    while((int)strlen(tail) < 4 || (int)strlen(tail) < 2 * L) { if(strlen(tail) + L > 20) break; strcat(tail, R); }
    if(d) g_ln("%Nx=%N.%s...", T, lo, tail);
    g_ln("%Nx=%N.%s...", U, hi, tail);
    g_ln("%Nx-%sx=%N-%N: the recurring parts cancel", U, d ? nn(T) : "", hi, lo);
    g_ln("%Nx=%N", U - T, hi - lo);
    long p = (long)(hi - lo), q = (long)(U - T), g = n_gcd(p, q);
    if(g == q) sci_line("x=" SFRAC("%ld", "%ld") "=%ld", p, q, p / g);
    else if(g > 1) sci_line("x=" SFRAC("%ld", "%ld") "=" SFRAC("%ld", "%ld"), p, q, p / g, q / g); else sci_line("x=" SFRAC("%ld", "%ld"), p, q);
    snprintf(b, sizeof b, q == g ? "%ld" : "%ld/%ld", p / g, q / g);
    sci_ans_text("Fraction", b);
    return true;
}

static sci_grid_t const hcf_g = { 6, 4, { "Prime", "1st power", "2nd power", "3rd power" }, "xxxx" };
static sci_field_t const hcf_f[] = {
    { 'A', "or 1st number", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not given)" },
    { 'B', "2nd number", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not given)" },
    { 'C', "3rd number", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not given)" },
    { 'H', "HCF, if given", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not given)" },
    { 'L', "LCM, if given", NULL, NULL, SF_POS | SF_WHOLE, .ph = "(not given)" },
};
typedef struct { double p; int e[3]; } nprime_t;
static char const *n_product(nprime_t const *t, int n, int k)       /* the primes with their powers in number k; */
{
    static char s[2][160];
    static int w;
    int o = 0;
    w ^= 1;
    s[w][0] = 0;
    for(int i = 0; i < n && o < 130; i++) {
        int e = t[i].e[k];
        if(!e) continue;
        o += snprintf(s[w] + o, sizeof s[0] - o, "%s", o ? S_X : "");
        if(isnan(t[i].p)) o += snprintf(s[w] + o, sizeof s[0] - o, e > 1 ? "a\4%d\2" : "a", e);
        else o += snprintf(s[w] + o, sizeof s[0] - o, e > 1 ? "%s\4%d\2" : "%s", nn(t[i].p), e);
    }
    if(!o) snprintf(s[w], sizeof s[0], "1");
    return s[w];
}
static double n_value(nprime_t const *t, int n, int k) { double v = 1; for(int i = 0; i < n; i++) if(!isnan(t[i].p)) v *= pow(t[i].p, t[i].e[k]); return v; }
static bool n_isprime(double v) { if(v < 2 || v != floor(v) || v > 1e9) return false; for(long d = 2; (double)d * d <= v; d++) if(fmod(v, d) == 0) return false; return true; }
static bool hcf_lcm(void)
{
    enum { TOP = 24 };
    nprime_t t[TOP], m[TOP];                    /* m: e[0] the HCF's powers, e[1] the LCM's */
    int n = 0, k = 0, open = -1;
    bool table = false;
    for(int r = 0; r < 6; r++) {
        bool some = false;
        for(int c = 1; c < 4; c++) some |= !isnan(sci_num(r, c));
        if(!some && isnan(sci_num(r, 0))) continue;
        if(!some) return g_fail("Not enough values\0" "Fill in the prime's powers");
        table = true;
        t[n].p = sci_num(r, 0);
        if(isnan(t[n].p)) { if(open >= 0) return g_fail("Too many unknowns\0" "Only one prime can be unknown"); open = n; }
        else if(!n_isprime(t[n].p)) { char b[40]; snprintf(b, sizeof b, "%s is not a prime number", nn(t[n].p)); return sci_fail("The table", b); }
        for(int i = 0; i < n; i++) if(t[i].p == t[n].p) return g_fail("The table\0" "Each prime in one row");
        for(int c = 0; c < 3; c++) {
            double e = isnan(sci_num(r, c + 1)) ? 0 : sci_num(r, c + 1);
            if(e < 0 || e != floor(e) || e > 60) return g_fail("The powers\0" "must be 0, 1, 2 ...");
            t[n].e[c] = (int)e;
            if(e && c + 1 > k) k = c + 1;
        }
        n++;
    }
    if(table && (sci_has('A') || sci_has('B') || sci_has('C'))) return g_fail("Too many values\0" "The table, or the numbers");
    double H = sci_v('H'), L = sci_v('L');
    if(!table) {
        double v[3];
        if(sci_has('A')) v[k++] = sci_v('A');
        if(sci_has('B')) v[k++] = sci_v('B');
        if(sci_has('C')) v[k++] = sci_v('C');
        if(k == 1 && !isnan(H) && !isnan(L)) {
            double o = H * L / v[0];
            sci_line("1st" S_X "2nd=HCF" S_X "LCM");
            g_ln("2nd=" SFRAC("%N" S_X "%N", "%N") "=%N", H, L, v[0], o);
            if(o != floor(o) || fmod(o, H) || fmod(v[0], H) || fmod(L, o)) return g_fail("Check the values:\0" "No number has that HCF and LCM");
            n_ans0("The other number", o);
            return true;
        }
        if(!k) return g_fail("Not enough values\0" "The numbers, or their primes in the table");
        if(k == 1 && (!isnan(H) || !isnan(L))) return g_fail("Not enough values\0" "With one number: the HCF and the LCM");
        for(int c = 0; c < k; c++) {
            double x = v[c];
            if(x > 1e9) return g_fail("The numbers\0" "At most 1 000 000 000");
            for(double d = 2; x > 1; d = d * d > x ? x : d + 1) {
                if(fmod(x, d)) continue;
                int i = 0;
                while(i < n && t[i].p != d) i++;
                if(i == n) { if(n == TOP) return sci_fail("Too many primes", NULL); t[n].p = d; t[n].e[0] = t[n].e[1] = t[n].e[2] = 0; n++; }
                while(!fmod(x, d)) { x /= d; t[i].e[c]++; }
                d--;
                if(d < 1) d = 1;
            }
        }
        for(int i = 1; i < n; i++) for(int j = i; j && t[j].p < t[j - 1].p; j--) { nprime_t x = t[j]; t[j] = t[j - 1]; t[j - 1] = x; }
        for(int c = 0; c < k; c++) {
            char q[200];
            snprintf(q, sizeof q, "%s=%s", nn(v[c]), n_product(t, n, c));
            sci_line("%s", q);
        }
    }
    for(int i = 0; i < n; i++) {
        int lo = 99, hi = 0;
        for(int c = 0; c < k; c++) { if(t[i].e[c] < lo) lo = t[i].e[c]; if(t[i].e[c] > hi) hi = t[i].e[c]; }
        m[i].p = t[i].p; m[i].e[0] = lo; m[i].e[1] = hi; m[i].e[2] = 0;
    }
    if(table) for(int c = 0; c < k; c++) sci_line("%s number=%s", n_th[c], n_product(t, n, c));
    if(k > 1) {
        sci_line("HCF: the lowest power of each prime that is in all: %s", n_product(m, n, 0));
        sci_line("LCM: the highest power of each prime: %s", n_product(m, n, 1));
    }
    if(open >= 0) {
        int which = !isnan(H) && m[open].e[0] ? 0 : !isnan(L) && m[open].e[1] ? 1 : -1;
        if(k < 2 || which < 0) return sci_fail("Not enough values", isnan(H) && isnan(L) ? "Fill in the HCF or the LCM" : "Fill in the LCM: a is not in the HCF");
        double g = which ? L : H, r = g / n_value(m, n, which), a = round(pow(r, 1.0 / m[open].e[which]));
        g_ln("%s=%s=%N", which ? "LCM" : "HCF", n_product(m, n, which), g);
        if(m[open].e[which] > 1) g_ln("a\4%d\2=" SFRAC("%N", "%N") "=%N, a=%N", m[open].e[which], g, g / r, r, a);
        else g_ln("a=" SFRAC("%N", "%N") "=%N", g, g / r, r);
        if(fabs(pow(a, m[open].e[which]) - r) > 1e-6 || !n_isprime(a)) return g_fail("Check the values:\0" "The unknown would not be a prime");
        for(int i = 0; i < n; i++) if(t[i].p == a) return g_fail("Check the values:\0" "The unknown is a prime of the table");
        t[open].p = m[open].p = a;
        n_ans0("The unknown prime a", a);
    }
    else if((k > 1 || table) && ((!isnan(H) && H != n_value(m, n, 0)) || (!isnan(L) && L != n_value(m, n, 1)))) return sci_fail("The values don't agree", table ? "Check the HCF or LCM and the table" : "It is not their HCF or LCM");
    if(k > 1) {
        double h = n_value(m, n, 0), q = n_value(m, n, 1);
        if(isnan(H) || !table) { g_ln("HCF=%s=%N", n_product(m, n, 0), h); n_ans0("HCF", h); }
        if(isnan(L) || !table) { g_ln("LCM=%s=%N", n_product(m, n, 1), q); n_ans0("LCM", q); if(!table) for(int c = 0; c < k; c++) { double x = n_value(t, n, c); g_ln("The same number of each: %N\xb9%N=%N", q, x, q / x); } }
        if(table) for(int c = 0; c < k; c++) { char b[24]; snprintf(b, sizeof b, "%s number", n_th[c]); n_ans0(b, n_value(t, n, c)); }
    }
    else {
        char b[60] = "";
        for(int i = 0; i < n && strlen(b) < 26; i++) snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s%s", i ? S_X : "", nn(t[i].p), t[i].e[0] > 1 ? n_up(t[i].e[0]) : "");
        if(strlen(b) < 33) sci_ans_text("In primes", b);
        if(table) n_ans0("The number", n_value(t, n, 0));
        else if(n == 1 && t[0].e[0] == 1) sci_line("It is a prime number");
    }
    return true;
}

static sci_field_t const count_f[] = {
    { 'K', "Each choice is", NULL, NULL, 0, .opts = "of a different kind|same kind, repeats|same kind, no repeats|a pair, any order" },
    { 'A', "1st: how many", NULL, NULL, SF_POS | SF_WHOLE, .when = 'K', .on = 1 },
    { 'B', "2nd: how many", NULL, NULL, SF_POS | SF_WHOLE, .when = 'K', .on = 1 },
    { 'C', "3rd: how many", NULL, NULL, SF_POS | SF_WHOLE, NO3, .when = 'K', .on = 1 },
    { 'D', "4th: how many", NULL, NULL, SF_POS | SF_WHOLE, NO3, .when = 'K', .on = 1 },
    { 'E', "5th: how many", NULL, NULL, SF_POS | SF_WHOLE, NO3, .when = 'K', .on = 1 },
    { 'N', "How many to choose from", NULL, NULL, SF_POS | SF_WHOLE, .when = 'K', .on = 14 },
    { 'R', "How many are chosen", NULL, NULL, SF_POS | SF_WHOLE, .when = 'K', .on = 6 },
    { 'X', "Not allowed", NULL, NULL, SF_GE0 | SF_WHOLE, .ph = "(taken away)" },
};
static bool product_rule(void)
{
    int k = sci_opt('K');
    double v = 1;
    char t[200] = "";
    if(!k) {
        double r[5];
        int n = n_parts(r, "ABCDE");
        if(!n) return g_fail("Not enough values\0" "Fill in how many of each kind, from the 1st");
        for(int i = 0; i < n; i++) { v *= r[i]; snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", i ? S_X : "", nn(r[i])); }
    }
    else {
        if(!sci_has('N') || (k < 3 && !sci_has('R'))) return g_fail("Not enough values\0" "How many to choose from, how many chosen");
        double n = sci_v('N'), r = k == 3 ? 2 : sci_v('R');
        if(r > 20) return g_fail("How many are chosen\0" "At most 20");
        if(k > 1 && r > n) return g_fail("Check the values:\0" "More are chosen than there are");
        for(int i = 0; i < r; i++) { double q = k == 1 ? n : n - i; v *= q; if(strlen(t) < 180) snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s", i ? S_X : "", nn(q)); }
        if(k == 2) sci_line("One less to choose from each time");
    }
    if(v > 1e12) return g_fail("Too many\0" "Over 1 000 000 000 000");
    g_ln("Multiply: %s=%N", t, v);
    if(k == 3) { g_ln("Each pair is counted twice: " SFRAC("%N", "2") "=%N", v, v / 2); v /= 2; }
    if(sci_has('X')) {
        double x = sci_v('X');
        if(x > v) return g_fail("Not allowed\0" "More than all the ways");
        g_ln("Take away the ones not allowed: %N-%N=%N", v, x, v - x);
        v -= x;
    }
    n_ans0("Number of ways", v);
    sci_line("More than one case (this OR that)? Work out each case, then add them.");
    if(k < 2 && v) g_ln("Chance that two picked at random are the same: " SFRAC("1", "%N"), v);
    if(k) sci_check(k == 1 ? "Repeats allowed" : k == 2 ? "No repeats; the order matters" : "The order does not matter");
    return true;
}

static sci_field_t const powers_f[] = {
    { 'B', "Base", NULL, NULL, SF_POS, .ph = "(10 for 10" S2 ")" },
    { 'P', "Top: power", NULL, NULL, 0 },
    { 'Q', "Top, times: power", NULL, NULL, 0, NO3 },
    { 'R', "Bottom: power", NULL, NULL, 0, NO3 },
    { 'S', "Bottom, times: power", NULL, NULL, 0, NO3 },
    { 'W', "Then all of it", NULL, NULL, 0, .opts = "as it is|square root|cube root|to the power" },
    { 'N', "Power outside", NULL, NULL, 0, .when = 'W', .on = 8 },
};
static bool powers(void)
{
    if(!sci_has('B') || !sci_has('P')) return g_fail("Not enough values\0" "Fill in the base and a power");
    double B = sci_v('B'), p = sci_v('P'), e = p;
    int w = sci_opt('W');
    char b[32];
    snprintf(b, sizeof b, "%s", nn(B));
    if(w == 3 && !sci_has('N')) return g_fail("Not enough values\0" "Fill in the power outside");
    if(sci_has('Q')) { g_ln(SPOW("%s", "%N") S_X SPOW("%s", "%N") "=" SPOW("%s", "%N+%s") "=" SPOW("%s", "%N"), b, p, b, sci_v('Q'), b, p, nb(sci_v('Q')), b, p + sci_v('Q')); e += sci_v('Q'); }
    if(sci_has('S') && !sci_has('R')) return g_fail("Bottom\0" "Fill in its first power");
    if(sci_has('R')) {
        double r = sci_v('R');
        if(sci_has('S')) { g_ln(SPOW("%s", "%N") S_X SPOW("%s", "%N") "=" SPOW("%s", "%N+%s") "=" SPOW("%s", "%N"), b, r, b, sci_v('S'), b, r, nb(sci_v('S')), b, r + sci_v('S')); r += sci_v('S'); }
        g_ln(SFRAC(SPOW("%s", "%N"), SPOW("%s", "%N")) "=" SPOW("%s", "%N-%s") "=" SPOW("%s", "%N"), b, e, b, r, b, e, nb(r), b, e - r);
        e -= r;
    }
    if(w) {
        double k = w == 1 ? 0.5 : w == 2 ? 1.0 / 3 : sci_v('N');
        if(w < 3) g_ln("%s: divide the power by %d: " SPOW("%s", "%N\xb9%d") "=" SPOW("%s", "%s"), w == 1 ? "Square root" : "Cube root", w + 1, b, e, w + 1, b, n_fr(e * k));
        else {
            g_ln("(" SPOW("%s", "%N") ")\4%N\2=" SPOW("%s", "%N" S_X "%s") "=" SPOW("%s", "%s"), b, e, k, b, e, nb(k), b, n_fr(e * k));
            sci_line("A power of a power: multiply the powers (not the power of the power).");
        }
        e *= k;
    }
    char t[60];
    long n, d;
    if(e == floor(e) && fabs(e) < 1e9) snprintf(t, sizeof t, "%s%s", b, n_up((long)e));
    else if(n_frac(e, &n, &d)) snprintf(t, sizeof t, "%s^(%ld/%ld)", b, n, d);
    else snprintf(t, sizeof t, "%s^(%s)", b, nn(e));
    sci_ans_text("As one power", t);
    double v = pow(B, e);
    if(isfinite(v) && v < 1e10 && v > 1e-6) { n_ans0("Its value", v); if(e < 0 && e == floor(e)) g_ln("A minus power is 1 over it: " SFRAC("1", SPOW("%s", "%N")), b, -e); }
    return true;
}

static sci_unit_t const nc_len[] = { { "m", 1, 0 }, { "cm", 0.01, 0 }, { "mm", 0.001, 0 }, { "km", 1000, 0 }, { 0 } };
static sci_unit_t const nc_area[] = { { "m" S2, 1, 0 }, { "cm" S2, 1e-4, 0 }, { "mm" S2, 1e-6, 0 }, { "km" S2, 1e6, 0 }, { 0 } };
static sci_unit_t const nc_vol[] = { { "m" S3, 1, 0 }, { "cm" S3, 1e-6, 0 }, { "mm" S3, 1e-9, 0 }, { "litres", 1e-3, 0 }, { "ml", 1e-6, 0 }, { 0 } };
static sci_unit_t const nc_mass[] = { { "kg", 1, 0 }, { "g", 1e-3, 0 }, { "mg", 1e-6, 0 }, { "tonnes", 1000, 0 }, { 0 } };
static sci_unit_t const nc_time[] = { { "h", 3600, 0 }, { "min", 60, 0 }, { "s", 1, 0 }, { "days", 86400, 0 }, { "weeks", 604800, 0 }, { 0 } };
static sci_unit_t const nc_speed[] = { { "km/h", 1 / 3.6, 0 }, { "m/s", 1, 0 }, { 0 } };
static sci_field_t const conv_f[] = {
    { 'K', "Kind", NULL, NULL, 0, .opts = "Length|Area|Volume|Mass|Time|Speed" },
    { 'L', "Length", NULL, nc_len, SF_GE0, .when = 'K', .on = 1 },
    { 'A', "Area", NULL, nc_area, SF_GE0, .when = 'K', .on = 2 },
    { 'V', "Volume", NULL, nc_vol, SF_GE0, .when = 'K', .on = 4 },
    { 'M', "Mass", NULL, nc_mass, SF_GE0, .when = 'K', .on = 8 },
    { 'T', "Time", NULL, nc_time, SF_GE0, .when = 'K', .on = 16 },
    { 'S', "Speed", NULL, nc_speed, SF_GE0, .when = 'K', .on = 32 },
};
static bool convert(void)
{
    static sci_unit_t const *const u[] = { nc_len, nc_area, nc_vol, nc_mass, nc_time, nc_speed };
    int k = sci_opt('K');
    char s = "LAVMTS"[k];
    if(!sci_has(s)) return g_fail("Not enough values\0" "Type the value; LEFT and RIGHT change its unit");
    double v = sci_v(s), from = 1;
    char const *n = sci_unit(s);
    for(sci_unit_t const *q = u[k]; q->name; q++) if(!strcmp(q->name, n)) from = q->k;
    if(k == 1) sci_line("1 m=100 cm, so 1 m" S2 "=100" S_X "100=10000 cm" S2 ", not 100");
    if(k == 2) sci_line("1 m=100 cm, so 1 m" S3 "=100" S_X "100" S_X "100=1000000 cm" S3 "; 1 litre=1000 cm" S3);
    if(k == 5) sci_line("1 m/s=" SFRAC("60" S_X "60", "1000") " km/h=3.6 km/h");
    for(sci_unit_t const *q = u[k]; q->name; q++) {
        if(!strcmp(q->name, n)) continue;
        double f = from / q->k, x = v / q->k;
        if(x && (x < 1e-4 || x > 1e10)) continue;       /* cm2 in km2: nobody asks */
        char b[32];
        snprintf(b, sizeof b, "in %s", q->name);
        if(f >= 1) g_ln("%N" S_X "%N=%N %s", v / from, f, x, q->name); else g_ln("%N\xb9%N=%N %s", v / from, 1 / f, x, q->name);
        n_ans(b, x, q->name);
    }
    if(k == 4 && v >= 60 && v < 360000) sci_ans_text("that is", n_hm(v));
    return true;
}

static sci_form_t const num_forms[] = {
    SCI_FORM("Error Interval", "error interval bounds upper lower bound least greatest possible value rounded correct to nearest significant figures decimal places truncated truncation number mass length whole metre 1 dp first two digits cut off cube root rounds to",
        errint_f, NULL, .calc = error_interval, .exact = true, .note = "To the nearest 10: type 10 and choose (nearest). To the nearest metre, in metres: 1 (nearest).|Truncated to 1 d.p.: d.p. cut off.|Wrote down only the first two digits: 2 first digits.|A cube root that rounds to 3: value 3, 1 (nearest), its cube root.|A calculation with rounded values: Bounds of a Formula."),
    SCI_FORM("Bounds of a Formula", "upper lower bound bounds calculate work out formula rounded correct to nearest significant figures decimal places suitable degree of accuracy greatest least possible value area at least give reason",
        bounds_f, NULL, .calc = bounds, .note = "Type the formula with the question's letters: ALPHA, then the key with the letter. Each letter gets two rows.|A story with no letters: use your own, a" S_X "b for a rectangle's area.|A bound that decides (must be at least 6.51): compare the lower bound with it.", .list = "Bounds"),
    SCI_FORM("Estimate by Rounding", "estimate estimating estimation approximate round rounds rounding each number to 1 significant figure one more less than exact value reason",
        est_f, NULL, .calc = estimate, .note = "Powers and roots stay as they are.|Dividing by a number that was rounded down gives more.", .list = "Estimate"),
    SCI_FORM("Standard Form", "standard form ordinary number write as in power of 10 scientific notation calculate add numbers",
        std_f, NULL, .calc = standard_form, .exact = true, .note = "Type 5.3" S_X "10 to a power with the " S_X "10 key.|In Calculate: SHIFT FORMAT has Standard Form too."),
    SCI_FORM("Fraction, Decimal, %", "fraction decimal percentage percent convert write as reciprocal equal to mixed number",
        fdp_f, NULL, .calc = fraction_dec, .exact = true, .note = "RIGHT makes the number typed a percentage.", .list = "Fractions and %"),
    SCI_FORM("Put in Order", "order smallest largest biggest greatest least compare fractions decimals percentages numbers ascending descending circle",
        no_field, NULL, .calc = in_order, .exact = true, .grid = &order_g, .note = "4.3 with a dot over the 3 is 4.3333333, or 4+1/3.|OK on Number makes it a percentage."),
    SCI_FORM("Recurring Decimal", "recurring decimal fraction prove algebraically show that as dot dots write convert",
        recur_f, NULL, .calc = recurring, .exact = true, .note = "0.12323...: the 23 recurs. Before the dots 0.1, recurring 23.|0.777...: before the dots 0, recurring 7."),
    SCI_FORM("HCF and LCM, Primes", "hcf lcm highest common factor lowest common multiple product of prime factors prime factor decomposition index form a b power powers buses bells lights together packs boxes same number of each exactly least smallest",
        hcf_f, NULL, .calc = hcf_lcm, .exact = true, .grid = &hcf_g, .note = "Numbers: type them below the table.|In prime form: one row for each prime, with its power in each number.|A prime you don't know (a): leave Prime empty and fill in the HCF or the LCM.", .list = "HCF, LCM, Primes"),
    SCI_FORM("Product Rule Counting", "how many different ways combinations outfits outfit choose chooses choosing codes code digit digits product rule counting menu meals pairs teams plays handshakes characters possible no repeated odd even",
        count_f, NULL, .calc = product_rule, .exact = true, .note = "A 4-digit code of odd digits, none repeated: 5 to choose from, 4 chosen.|A place with fewer choices (first digit not 0): of a different kind, with the choices of each place.|Two teams or people out of a group: a pair, any order.", .list = "Product Rule"),
    SCI_FORM("Powers of One Base", "reciprocal power powers indices index laws as a power of 10 single power of simplify express root wrong square divide multiply",
        powers_f, NULL, .calc = powers, .exact = true, .note = "The reciprocal is the power -1: 8\xe5\xc5 has 8\xe5\xcc\xe5\xc5.|2" S3 S_X "2\xe5\xc5 has base 2 and powers 3 and 5.|Too big for Calculate? The powers are enough here."),
    SCI_FORM("Convert Units", "convert units unit change metric cm2 m2 cm3 m3 litres ml km metres centimetres grams kilograms tonnes hours minutes seconds days same as wrong method",
        conv_f, NULL, .calc = convert, .note = "Speeds, densities and pressures change their unit on their own forms.|An area changes twice, a volume three times: 1 m" S2 "=10000 cm" S2 "."),
};

#define GCSE_NUM SCI_GROUP("Percentages", percent_forms), SCI_GROUP("Ratio", ratio_forms), SCI_GROUP("Proportion, Best Buy", prop_forms, .list = "Proportion"), \
    SCI_GROUP("Speed, Density, Rates", rate_forms, .list = "Speed, Density"), SCI_GROUP("Numbers and Bounds", num_forms),
