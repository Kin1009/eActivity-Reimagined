/* V110MATHS3: AQA A-level Maths Paper 3 (7357/3: pure and statistics) for Solve a Question, part of x_solve.c, after
   x_fstats.h (its text helpers sy, an, gg, g5, gn, gb). A two-way table, picking at random, a Venn diagram of three
   sets, a list's mean, SD and outliers with the comparison in words, a model given as a formula, and what AQA's large
   data set is. Each writes the lines the mark schemes ask for. */

/* a list typed with commas as exact values (0.21 stays 21/100); its values into o */
static int p3_list(char const *s, int f, cx *o, int max)
{
    char b[64];
    int dep = 0, k = 0, n = 0;
    size_t L = strlen(s);
    if(L > 1 && s[0] == '(' && s[L - 1] == ')' && strchr(s, ',')) { s++; L -= 2; }
    for(size_t i = 0; i <= L; i++) {
        char c = i < L ? s[i] : ',';
        if(c == '(') dep++;
        if(c == ')') dep--;
        if((c == ',' && dep <= 0) || i == L) {
            b[k] = 0; k = 0;
            if(!b[0]) continue;
            bool ok = true;
            if(n >= max) { fail("Range ERROR", "Too many values", f); return -1; }
            o[n] = parse(b, f, &ok);
            if(!ok) return -1;
            double v = cas_eval(o[n], NULL);
            if(!isfinite(v) || v < 0) { fail("Range ERROR", "Values: 0 or more, commas\nbetween", f); return -1; }
            n++;
        }
        else if(k < 62) b[k++] = c;
    }
    if(!n) fail("Missing Value", "Values: commas between them", f);
    return n;
}
static double p3_v(cx e) { return cas_eval(e, NULL); }
/* an answer: with decimals given, one that ends stays a decimal (0.39, as the scheme has it), else exact */
static void p3_ans(char const *l, cx v, bool dec)
{
    double d = cas_eval(v, NULL);
    if(dec && fabs(d * 1e4 - round(d * 1e4)) < 1e-7) an("%s%J", l, d);
    else val_p(l, v);
}
static bool p3_eq(double a, double b) { return fabs(a - b) <= 1e-9 * (1 + fabs(a) + fabs(b)); }
/* "l = top/bot = v" as a fraction with the numbers as the question has them (0.07, not 7/100) */
static void p3_frac(char const *l, char const *top, char const *bot, cx v)
{
    char t[200];
    int64_t p, q;
    if(c_rational(v, &p, &q) && strtod(top, NULL) == (double)p && strtod(bot, NULL) == (double)q)      /* (already in its lowest terms: its decimal) */
        snprintf(t, sizeof t, "%s = \x01%s\x02%s\x03 = %s", l, top, bot, gn((double)p / q, 4));
    else snprintf(t, sizeof t, "%s = \x01%s\x02%s\x03 = \x06" "0", l, top, bot);
    cas_work_text("", t, &v, 1);
}
/* the event letters typed (G,H): up to n names of up to 3 characters; def's when empty */
static void p3_names(char const *s, char (*nm)[8], int n, char const *def)
{
    int i = 0, k = 0;
    for(int j = 0; j < n; j++) { nm[j][0] = def[j]; nm[j][1] = 0; }
    for(; *s && i < n; s++) {
        if(*s == ',') { i++; k = 0; continue; }
        if(isalnum((unsigned char)*s) && k < 3) { nm[i][k++] = *s; nm[i][k] = 0; }
    }
}
#define P3AND "\xe6\xc4"
#define P3OR "\xe6\xc3"

//--- A two-way table: probabilities ------------------------------------------------------------------

/* which rows (columns) an event is: "1" or "2,3" */
static bool p3_which(char const *s, int f, int n, bool *in)
{
    for(int i = 0; i < n; i++) in[i] = false;
    if(!s[0]) { in[0] = true; return true; }
    cx v[8];
    int k = p3_list(s, f, v, 8), c = 0;
    if(k < 0) return false;
    for(int i = 0; i < k; i++) {
        double d = p3_v(v[i]);
        if(d < 1 || d > n || d != floor(d)) return fail("Range ERROR", "Which ones: 1 is the first", f);
        in[(int)d - 1] = true;
    }
    for(int i = 0; i < n; i++) c += in[i];
    return c < n || fail("Range ERROR", "Not all of them: that is\ncertain", f);
}
static void p3_sumtext(cx const *v, bool const *in, int n, char *t, int size)
{
    int k = 0, c = 0;
    t[0] = 0;
    for(int i = 0; i < n && k < size - 16; i++) if(in[i]) k += snprintf(t + k, size - k, "%s%s", c++ ? "+" : "", gg(p3_v(v[i])));
}
/* 0-3 rows, 4 the rows' event, 5 which rows, 6 the columns' event, 7 which columns */
static bool t_p3table(A)
{
    cx m[4][8], r[4] = { 0 }, c[8] = { 0 }, T = c_int(0);
    int nr = 0, nc = 0;
    for(int i = 0; i < 4; i++) {
        if(!a[i][0]) { if(i < 2) return fail("Missing Value", "Two rows or more", i); break; }
        if(i && !a[i - 1][0]) return fail("Missing Value", "No empty row between", i - 1);
        int n = p3_list(a[i], i, m[i], 8);
        if(n < 0) return false;
        if(i && n != nc) return fail("Dimension ERROR", "As many values in each row", i);
        nc = n;
        nr++;
    }
    if(nc < 2) return fail("Dimension ERROR", "Two columns or more", 0);
    /* the totals typed too: left out */
    bool tc = nc > 2, tr = nr > 2;
    for(int i = 0; i < nr; i++) { double s = 0; for(int j = 0; j < nc - 1; j++) s += p3_v(m[i][j]); if(!p3_eq(s, p3_v(m[i][nc - 1]))) tc = false; }
    for(int j = 0; j < nc; j++) { double s = 0; for(int i = 0; i < nr - 1; i++) s += p3_v(m[i][j]); if(!p3_eq(s, p3_v(m[nr - 1][j]))) tr = false; }
    if(tc) nc--;
    if(tr) nr--;
    char nm[2][8], N[2][8];
    p3_names(a[4], nm, 1, "A");
    p3_names(a[6], nm + 1, 1, "B");
    bool ra[4], cb[8];
    if(!p3_which(a[5], 5, nr, ra) || !p3_which(a[7], 7, nc, cb)) return false;
    for(int i = 0; i < nr; i++) for(int j = 0; j < nc; j++) {
        r[i] = r[i] ? c_add(r[i], m[i][j]) : m[i][j];
        c[j] = c[j] ? c_add(c[j], m[i][j]) : m[i][j];
        T = c_add(T, m[i][j]);
    }
    /* the table's own totals: one person can be in two rows (7357/3 Jun19 Q14, health issues) */
    cx G[8];
    bool own = a[8][0] != 0;
    if(own) {
        int n = p3_list(a[8], 8, G, 8);
        if(n < 0) return false;
        if(n != nc) return fail("Dimension ERROR", "A total for each column", 8);
        T = c_int(0);
        for(int j = 0; j < nc; j++) {
            for(int i = 0; i < nr; i++) if(p3_v(m[i][j]) > p3_v(G[j]) + 1e-9) return fail("Range ERROR", "A total is less than a number\nin its column", 8);
            c[j] = G[j]; T = c_add(T, G[j]);
        }
    }
    double tot = p3_v(T);
    if(cas_error || !(tot > 0)) return fail("Range ERROR", "The table adds up to 0", 0);
    bool prob = p3_eq(tot, 1);
    if(!prob && tot < 1.5 && tot != floor(tot)) return fail("Range ERROR", "Probabilities: they must add\nup to 1", 0);
    char t[200], s1[90], s2[60];
    head("Totals");
    if(tc || tr) sy("(the totals typed are left out)");
    for(int k = 0; k < 2; k++) {
        int n = k ? nc : nr, p = snprintf(t, sizeof t, k ? "Columns: " : "Rows: ");
        for(int i = 0; i < n; i++) p += snprintf(t + p, sizeof t - p, "%s%s", i ? ", " : "", gg(p3_v(k ? c[i] : r[i])));
        sy_put(t);
    }
    sy("Total: %J", tot);
    /* A, B and the four cells they make */
    cx X = c_int(0), Y = c_int(0), Z[2][2] = { { X, X }, { X, X } };
    for(int i = 0; i < nr; i++) if(ra[i]) X = c_add(X, r[i]);
    for(int j = 0; j < nc; j++) if(cb[j]) Y = c_add(Y, c[j]);
    for(int i = 0; i < nr; i++) for(int j = 0; j < nc; j++) Z[!ra[i]][!cb[j]] = c_add(Z[!ra[i]][!cb[j]], m[i][j]);
    if(own) {
        int na = 0;
        for(int i = 0; i < nr; i++) na += ra[i];
        if(na != 1) return fail("Range ERROR", "One row, when one person can be\nin two rows", 5);
        for(int j = 0; j < 2; j++) { cx t2 = c_int(0); for(int q = 0; q < nc; q++) if(cb[q] == !j) t2 = c_add(t2, c[q]); Z[1][j] = cas_simplify(c_sub(t2, Z[0][j])); }
    }
    snprintf(N[0], sizeof N[0], "%s", nm[0]); snprintf(N[1], sizeof N[1], "%s", nm[1]);
    cx PX = simp_div(X, T), PY = simp_div(Y, T), PZ = simp_div(Z[0][0], T), ONE = c_int(1);
    for(int k = 0; k < 2; k++) {
        cx P = k ? PY : PX, cn = k ? Y : X;
        if(k) p3_sumtext(c, cb, nc, s1, sizeof s1); else p3_sumtext(r, ra, nr, s1, sizeof s1);
        if(prob) sy(strchr(s1, '+') ? "P(%s) = %s" : "P(%s) = its total = %s", N[k], strchr(s1, '+') ? s1 : gg(p3_v(P)));
        else { snprintf(t, sizeof t, "P(%s)", N[k]); snprintf(s2, sizeof s2, "%s", gg(p3_v(cn))); p3_frac(t, s2, gg(tot), P); take(); }
        snprintf(t, sizeof t, "P(%s)=", N[k]); p3_ans(t, P, prob);
        snprintf(t, sizeof t, "P(%s')=", N[k]); p3_ans(t, cas_simplify(c_sub(ONE, P)), prob);
    }
    next_part();
    snprintf(t, sizeof t, "Both: P(%s" P3AND "%s)", N[0], N[1]); head(t);
    snprintf(t, sizeof t, "P(%s" P3AND "%s)", N[0], N[1]);
    if(prob) sy("%s = %J, from the table", t, p3_v(PZ));
    else { snprintf(s2, sizeof s2, "%s", gg(p3_v(Z[0][0]))); p3_frac(t, s2, gg(tot), PZ); take(); }
    strcat(t, "="); p3_ans(t, PZ, prob);
    cx nb = cas_simplify(c_sub(ONE, PZ)), un = cas_simplify(c_sub(c_add(PX, PY), PZ));
    sy("Not both: P((%s" P3AND "%s)') = 1-%D = %D", N[0], N[1], p3_v(PZ), p3_v(nb));
    snprintf(t, sizeof t, "P((%s" P3AND "%s)')=", N[0], N[1]); p3_ans(t, nb, prob);
    next_part();
    snprintf(t, sizeof t, "Either or both: P(%s" P3OR "%s)", N[0], N[1]); head(t);
    sy("= P(%s)+P(%s)-P(%s" P3AND "%s)", N[0], N[1], N[0], N[1]);
    sy("= %D+%D-%D = %D", p3_v(PX), p3_v(PY), p3_v(PZ), p3_v(un));
    sy("Neither: 1-%D = %D", p3_v(un), 1 - p3_v(un));
    snprintf(t, sizeof t, "P(%s" P3OR "%s)=", N[0], N[1]); p3_ans(t, un, prob);
    p3_ans("Neither=", cas_simplify(c_sub(ONE, un)), prob);
    next_part();
    /* two rows that hold more than their column: some are in both */
    for(int j = 0, said = 0; own && j < nc && !said; j++) for(int i = 0; i < nr && !said; i++) for(int q = i + 1; q < nr && !said; q++) {
        double u = p3_v(m[i][j]), w = p3_v(m[q][j]);
        if(u + w <= p3_v(G[j]) + 1e-9) continue;
        said = 1;
        head("Mutually exclusive?");
        sy("Rows %d and %d, column %d: %J+%J = %J, more than its total %J.", i + 1, q + 1, j + 1, u, w, u + w, p3_v(G[j]));
        sy("So some are in both: not mutually exclusive.");
        an("Rows %d, %d overlap", i + 1, q + 1);
        next_part();
    }
    /* the conditionals: given each of A, A', B, B' */
    for(int g = 0; g < 4; g++) {
        int by = g / 2, no = g & 1;                 /* given A (B), or not */
        cx bot = by ? c_add(Z[0][no], Z[1][no]) : c_add(Z[no][0], Z[no][1]);
        if(!(p3_v(bot) > 0)) continue;
        char G[12], bt[40];
        snprintf(G, sizeof G, "%s%s", N[by], no ? "'" : "");
        snprintf(t, sizeof t, "Given %s: P(%s|%s)=P(%s" P3AND "%s)" DIV "P(%s)", G, N[!by], G, N[!by], G, G); head(t);
        snprintf(bt, sizeof bt, "%s", gg(p3_v(bot)));
        for(int q = 0; q < 2; q++) {
            cx top = by ? Z[q][no] : Z[no][q], v = simp_div(top, bot);
            snprintf(t, sizeof t, "P(%s%s|%s)", N[!by], q ? "'" : "", G);
            snprintf(s2, sizeof s2, "%s", gg(p3_v(top)));
            p3_frac(t, s2, bt, v);
            take();
            strcat(t, "=");
            p3_ans(t, v, prob);
        }
        next_part();
    }
    snprintf(t, sizeof t, "Independent? P(%s)" TM "P(%s)=P(%s" P3AND "%s)?", N[0], N[1], N[0], N[1]); head(t);
    cx pr = cas_simplify(c_mul(PX, PY));
    bool ind = p3_eq(p3_v(pr), p3_v(PZ));
    sy("P(%s)" TM "P(%s) = %D" TM "%D = %D", N[0], N[1], p3_v(PX), p3_v(PY), p3_v(pr));
    sy("P(%s" P3AND "%s) = %D", N[0], N[1], p3_v(PZ));
    sy(ind ? "They are equal, so %s and %s are independent." : "They are not equal, so %s and %s are not independent.", N[0], N[1]);
    an(ind ? "Independent" : "Not independent");
    if(cas_error) return fail("Math ERROR", NULL, -1);
    return true;
}

//--- Picked at random --------------------------------------------------------------------------------

static void p3_choose(double n, int r, char *t, int size) { snprintf(t, size, "%sC%d" TM, gg(n), r); }
/* 0 how many of each, 1 picked, 2 put back, 3 which kind */
static bool t_p3pick(A, uint8_t const *ch)
{
    cx v[10], T = c_int(0);
    int nk = p3_list(a[0], 0, v, 10);
    if(nk < 0) return false;
    if(nk < 2) return fail("Missing Value", "How many of each kind, commas\nbetween: 6,4", 0);
    for(int i = 0; i < nk; i++) T = c_add(T, v[i]);
    double np = 2, kd = 1, tot = p3_v(T);
    if(a[1][0] && !value_of(a[1], &np, 1, "A whole number")) return false;
    if(!(np >= 2 && np <= 8 && np == floor(np))) return fail("Range ERROR", "Picked: 2 to 8", 1);
    if(a[3][0] && !value_of(a[3], &kd, 3, "1: the first in the list")) return false;
    if(!(kd >= 1 && kd <= nk && kd == floor(kd))) return fail("Range ERROR", "1: the first in the list", 3);
    int n = (int)np, w = (int)kd - 1;
    bool back = ch[2] == 1;
    bool whole = true;
    for(int i = 0; i < nk; i++) if(p3_v(v[i]) != floor(p3_v(v[i]))) whole = false;
    if(!back && !whole) return fail("Range ERROR", "Whole numbers of each, or\nPut back: Yes for probabilities", 0);
    if(!back && tot < n) return fail("Range ERROR", "Not that many there", 1);
    char t[300], b1[60];
    sy_put(back ? "Put back: the probabilities stay the same each time" : "Not put back: one fewer each time");
    /* all of one kind: the product written out */
    cx all[10], same = c_int(0), none = c_int(1);
    snprintf(t, sizeof t, "All %d of one kind", n); head(t);
    for(int i = 0; i < nk; i++) {
        double c0 = p3_v(v[i]);
        cx p = c_int(1);
        int k = 0;
        b1[0] = 0;
        k = snprintf(t, sizeof t, "Kind %d: ", i + 1);
        for(int j = 0; j < n; j++) {
            double up = back ? c0 : c0 - j, dn = back ? tot : tot - j;
            if(up < 0) up = 0;
            p = c_mul(p, back ? c_div(v[i], T) : c_rat((int64_t)up, (int64_t)dn));
            if(back && p3_eq(tot, 1)) k += snprintf(t + k, sizeof t - k, "%s%s", j ? TM : "", gg(up));
            else k += snprintf(t + k, sizeof t - k, n > 4 ? "%s%s/%s" : "%s\x01%s\x02%s\x03", j ? TM : "", gg(up), gg(dn));    /* (a Working row holds 99 characters) */
        }
        all[i] = cas_simplify(p);
        same = c_add(same, all[i]);
        snprintf(t + k, sizeof t - k, " = %s", gn(p3_v(all[i]), 4));
        if(n > 4) sy_put(t); else { cas_work_text("", t, NULL, 0); take(); }
        snprintf(b1, sizeof b1, "All kind %d=", i + 1);
        val_p(b1, all[i]);
    }
    same = cas_simplify(same);
    int k = snprintf(t, sizeof t, "Same kind: ");
    for(int i = 0; i < nk; i++) k += snprintf(t + k, sizeof t - k, "%s%s", i ? "+" : "", gn(p3_v(all[i]), 4));
    snprintf(t + k, sizeof t - k, " = %s", gn(p3_v(same), 4)); sy_put(t);
    sy("Not all the same: 1-%D = %D", p3_v(same), 1 - p3_v(same));
    val_p("All the same=", same);
    val_p("Not all the same=", cas_simplify(c_sub(c_int(1), same)));
    next_part();
    /* how many of the kind asked about */
    double c0 = p3_v(v[w]);
    snprintf(t, sizeof t, "How many of kind %d", w + 1); head(t);
    for(int r = 0; r <= n; r++) {
        /* nCr x (its product) x (the others' product) */
        cx p = c_int(1);
        double ways = 1;
        for(int j = 0; j < r; j++) ways = ways * (n - j) / (j + 1);
        bool can = true;
        for(int j = 0; j < n; j++) {
            bool is = j < r;
            double had = is ? c0 - (back ? 0 : j) : tot - c0 - (back ? 0 : j - r), dn = back ? tot : tot - j;
            if(!back && had <= 0) can = false;
            p = c_mul(p, back ? c_div(is ? v[w] : c_sub(T, v[w]), T) : c_rat((int64_t)(had > 0 ? had : 0), (int64_t)dn));
        }
        p = can ? cas_simplify(c_mul(c_int((int64_t)round(ways)), p)) : c_int(0);
        if(r == 0) none = p;
        p3_choose(n, r, b1, sizeof b1);
        if(back) sy("%d of them: %s(%D)^%d" TM "(%D)^%d = %D", r, b1, c0 / tot, r, 1 - c0 / tot, n - r, p3_v(p));
        else sy("%d of them: %D", r, p3_v(p));
        snprintf(b1, sizeof b1, "%s%d=", r ? "" : "None: P(0)", r);
        if(r) snprintf(b1, sizeof b1, "Exactly %d=", r); else snprintf(b1, sizeof b1, "None=");
        val_p(b1, p);
    }
    next_part();
    cx least = cas_simplify(c_sub(c_int(1), none));
    snprintf(t, sizeof t, "At least one of kind %d", w + 1); head(t);
    sy("= 1-P(none) = 1-%D = %D", p3_v(none), p3_v(least));
    val_p("At least one=", least);
    if(p3_v(least) > 0) {
        next_part();
        snprintf(t, sizeof t, "All kind %d, given at least one", w + 1); head(t);
        cx g = simp_div(all[w], least);
        cas_work_text("", "= \x01P(all~of~them)\x02P(at~least~one)\x03", NULL, 0);
        snprintf(b1, sizeof b1, "%s", gn(p3_v(all[w]), 4));
        p3_frac("", b1, gn(p3_v(least), 4), g);
        take();
        val_p("P(all|at least 1)=", g);
    }
    if(cas_error) return fail("Math ERROR", NULL, -1);
    return true;
}

//--- A Venn diagram of three sets ----------------------------------------------------------------------

/* 0 letters, 1 the numbers are, 2 A, 3 B, 4 C, 5 AB, 6 AC, 7 BC, 8 ABC, 9 outside, 10 total. The eight regions by which
   sets they are in: bit 0 A, 1 B, 2 C */
static bool t_p3venn(A, uint8_t const *ch)
{
    static uint8_t const bits[8] = { 1, 2, 4, 3, 5, 6, 7, 0 };     /* fields 2..9 */
    char N[3][8], t[240], u[60];
    p3_names(a[0], N, 3, "ABC");
    cx f[8] = { 0 }, R[8], T = 0;
    int miss = -1, nm = 0;
    bool two = !a[4][0] && !a[6][0] && !a[7][0] && !a[8][0];        /* A and B only */
    for(int i = 0; i < 8; i++) {
        if(a[2 + i][0]) {
            bool ok = true;
            f[i] = parse_num(a[2 + i], 2 + i, &ok);
            if(!ok) return false;
            double v = p3_v(f[i]);
            if(!isfinite(v) || v < 0) return fail("Range ERROR", "0 or more", 2 + i);
        }
        else if(two && (bits[i] & 4)) f[i] = c_int(0);
        else { miss = i; nm++; }
    }
    if(a[10][0]) {
        bool ok = true;
        T = parse_num(a[10], 10, &ok);
        if(!ok) return false;
        if(!(p3_v(T) > 0)) return fail("Range ERROR", "Total: above 0", 10);
    }
    bool only = ch[1] == 1;
    if(!only && !f[7]) { nm--; if(miss == 7) miss = -1; for(int i = 0; i < 7 && nm; i++) if(!f[i]) miss = i; }
    /* everything but one, with the outside given: that one is what is left (7357/3 Jun25 Q19b) */
    if(!only && !f[6]) for(int i = 3; i < 6; i++) if(f[i] && c_is(f[i], 0) && !f[6]) { f[6] = c_int(0); nm--; }
    if(!only && nm == 1 && f[7]) {
        double top = 0;
        cx s = c_int(0);
        for(int i = 0; i < 7; i++) if(!f[i]) miss = i;
        for(int i = 0; i < 8; i++) if(f[i]) top = fmax(top, p3_v(f[i]));
        if(!T && top <= 1) T = c_int(1);
        if(!T) return fail("Missing Value", "Fill in the total", 10);
        for(int i = 0; i < 7; i++) if(f[i]) s = i >= 3 && i < 6 ? c_sub(s, f[i]) : c_add(s, f[i]);
        cx in = cas_simplify(c_sub(T, f[7])), x = cas_simplify(miss >= 3 && miss < 6 ? c_sub(s, in) : c_sub(in, s));
        if(p3_v(x) < -1e-9) return fail("Math ERROR", "These numbers don't fit", 2 + miss);
        static char const *const w[7] = { "1st", "2nd", "3rd", "1st and 2nd", "1st and 3rd", "2nd and 3rd", "all three" };
        head("The missing number");
        sy("Inside the circles: %J-%J = %J", p3_v(T), p3_v(f[7]), p3_v(in));
        sy("The sets added, less the pairs (counted twice): the missing one, %s, is %J", w[miss], p3_v(x));
        f[miss] = x; nm = 0;
        next_part();
    }
    if(nm > (only ? 1 : 0)) return fail("Missing Value", only ? "Fill in every region but one\n(0 for an empty one)" : "Fill in each number (0 if none)", 2 + miss);
    if(only) {
        cx s = c_int(0);
        for(int i = 0; i < 8; i++) if(f[i]) s = c_add(s, f[i]);
        if(!T) { if(nm && !(p3_v(s) < 1)) return fail("Missing Value", "Fill in the total", 10); T = nm || p3_eq(p3_v(s), 1) ? c_int(1) : s; }
        head("The regions");
        for(int i = 0; i < 8; i++) R[bits[i]] = f[i];
        if(nm) {
            cx x = cas_simplify(c_sub(T, s));
            if(p3_v(x) < -1e-9) return fail("Math ERROR", "They add up to more than the\ntotal", 10);
            R[bits[miss]] = x;
            sy("All the regions add up to %J", p3_v(T));
            sy("Missing one: %J-%J = %J", p3_v(T), p3_v(s), p3_v(x));
            val_p("Missing region=", x);
        }
        else if(!p3_eq(p3_v(T), p3_v(s))) return fail("Math ERROR", "They don't add up to the total", 10);
        else an("Total=%J", p3_v(T));
    }
    else {
        head("The regions, from the middle out");
        cx g = f[6];
        R[7] = g;
        R[3] = c_sub(f[3], g); R[5] = c_sub(f[4], g); R[6] = c_sub(f[5], g);
        R[1] = c_sub(c_sub(c_sub(f[0], R[3]), R[5]), g);
        R[2] = c_sub(c_sub(c_sub(f[1], R[3]), R[6]), g);
        R[4] = c_sub(c_sub(c_sub(f[2], R[5]), R[6]), g);
        cx un = c_int(0);
        for(int i = 1; i < 8; i++) { R[i] = cas_simplify(R[i]); un = c_add(un, R[i]); if(p3_v(R[i]) < -1e-9) return fail("Math ERROR", "These numbers don't fit: a\nregion would be below 0", -1); }
        bool dec = false;               /* a part of one: probabilities, so they can't pass 1 */
        for(int i = 0; i < 3; i++) if(p3_v(f[i]) < 1 && p3_v(f[i]) > 0) dec = true;
        if(!T) T = f[7] ? c_add(un, f[7]) : dec || p3_v(un) <= 1 ? c_int(1) : 0;
        if(!T) return fail("Missing Value", "Fill in the total", 10);
        R[0] = cas_simplify(c_sub(T, un));
        if(p3_v(R[0]) < -1e-9) return fail("Math ERROR", "They add up to more than the\ntotal", 10);
        if(!two) sy("All three: %J", p3_v(g));
        for(int k = 0; k < 3 && !two; k++) {
            int i = k == 2, j = k ? 2 : 1, m = 1 << i | 1 << j;
            sy("%s and %s only: %J-%J = %J", N[i], N[j], p3_v(f[3 + k]), p3_v(g), p3_v(R[m]));
            snprintf(u, sizeof u, "%s, %s only=%s", N[i], N[j], gg(p3_v(R[m]))); an("%s", u);
        }
        for(int i = 0; i < (two ? 2 : 3); i++) {
            int k = snprintf(t, sizeof t, "%s only: %s", N[i], gg(p3_v(f[i])));
            for(int m = 1; m < 8; m++) if(m != 1 << i && (m & 1 << i) && !(two && (m & 4))) k += snprintf(t + k, sizeof t - k, "-%s", gg(p3_v(R[m])));
            snprintf(t + k, sizeof t - k, " = %s", gg(p3_v(R[1 << i]))); sy_put(t);
            an("%s only=%J", N[i], p3_v(R[1 << i]));
        }
        sy("Outside: %J-%J = %J", p3_v(T), p3_v(un), p3_v(R[0]));
        an("Outside=%J", p3_v(R[0]));
    }
    if(cas_error) return fail("Math ERROR", NULL, -1);
    char n1[24], n2[24];
    int e1 = ev_of(ch[11], N[0], N[1], N[2], n1, sizeof n1), e2 = ev_of(ch[12], N[0], N[1], N[2], n2, sizeof n2);
    if(!e1 != !e2) return fail("Missing Value", "Name both events to test", e1 ? 12 : 11);
    if(e1 && two && (ev_has_c(ch[11]) || ev_has_c(ch[12]))) return fail("Missing Value", "The 3rd set has no numbers", 4);
    if(e1) {                    /* the two events the question names: those only */
        double r[8];
        for(int i = 0; i < 8; i++) r[i] = R[i] ? p3_v(R[i]) / p3_v(T) : 0;
        next_part();
        ev_test(r, e1, n1, e2, n2);
        return true;
    }
    next_part();
    /* a sum of regions over the total, or over another sum */
    bool prob = p3_eq(p3_v(T), 1);
    #define SUM(cond) ({ cx s_ = c_int(0); for(int m = 0; m < 8; m++) if(cond) s_ = c_add(s_, R[m]); cas_simplify(s_); })
    #define CNT(m) (((m) & 1) + ((m) >> 1 & 1) + ((m) >> 2 & 1))
    #define PUT(name, top, bot) do { cx b_ = (bot), v_; if(!(p3_v(b_) > 0)) break; v_ = simp_div((top), b_); snprintf(u, sizeof u, "%s", gg(p3_v(top))); \
        if(prob && p3_eq(p3_v(b_), 1)) sy("%s = %s", name, u); else { p3_frac(name, u, gg(p3_v(b_)), v_); take(); } \
        snprintf(t, sizeof t, "%s=", name); val_p(t, v_); } while(0)
    int ns = two ? 2 : 3;
    head("One picked at random");
    for(int i = 0; i < ns; i++) { char w[24]; snprintf(w, sizeof w, "P(%s)", N[i]); PUT(w, SUM(m & 1 << i), T); }
    for(int i = 0; i < ns; i++) { char w[24]; snprintf(w, sizeof w, "P(%s only)", N[i]); PUT(w, R[1 << i], T); }
    PUT("P(exactly one)", SUM(CNT(m) == 1), T);
    if(!two) { PUT("P(exactly two)", SUM(CNT(m) == 2), T); PUT("P(at least two)", SUM(CNT(m) >= 2), T); }
    PUT("P(at least one)", SUM(m), T);
    PUT("P(none)", R[0], T);
    part_head("Given: divide by that one's total");
    for(int i = 0; i < ns; i++) for(int j = 0; j < ns; j++) if(i != j) {
        char w[24];
        snprintf(w, sizeof w, "P(%s|%s)", N[i], N[j]);
        PUT(w, SUM((m & 1 << i) && (m & 1 << j)), SUM(m & 1 << j));
    }
    for(int i = 0; i < ns; i++) for(int j = 0; j < ns; j++) if(i != j) {
        char w[24];
        snprintf(w, sizeof w, "P(%s'|%s')", N[i], N[j]);
        PUT(w, SUM(!(m & 1 << i) && !(m & 1 << j)), SUM(!(m & 1 << j)));
    }
    for(int j = 0; j < 3 && !two; j++) {
        int i = j == 0, k = j == 2 ? 1 : 2;
        char w[40];
        snprintf(w, sizeof w, "P(%s" P3OR "%s|%s')", N[i], N[k], N[j]);
        PUT(w, SUM((m & (1 << i | 1 << k)) && !(m & 1 << j)), SUM(!(m & 1 << j)));
    }
    part_head("Independent?");
    sy("Independent means P(first)" TM "P(second) = P(both)");
    for(int i = 0; i < ns; i++) for(int j = i + 1; j < ns; j++) {
        double p = p3_v(SUM(m & 1 << i)) / p3_v(T), q = p3_v(SUM(m & 1 << j)) / p3_v(T), b = p3_v(SUM((m & 1 << i) && (m & 1 << j))) / p3_v(T);
        bool ind = p3_eq(p * q, b);
        sy("P(%s)" TM "P(%s) = %D" TM "%D = %D", N[i], N[j], p, q, p * q);
        sy("P(%s" P3AND "%s) = %D: %s, so %s and %s are %sindependent.", N[i], N[j], b, ind ? "equal" : "not equal", N[i], N[j], ind ? "" : "not ");
        an("%s,%s %s", N[i], N[j], ind ? "independent" : "not independent");
    }
    sy(EV_PART);
    an("A part? Test event 1");
    #undef SUM
    #undef CNT
    #undef PUT
    return !cas_error || fail("Math ERROR", NULL, -1);
}

//--- Mean, SD, outliers, comparing -----------------------------------------------------------------------

static int p3_cmp(void const *x, void const *y) { double d = *(double const *)x - *(double const *)y; return d < 0 ? -1 : d > 0; }
static double p3_at(double (*x)[2], double r)       /* the value in place r (0 first) of values and frequencies in order */
{
    int i = 0;
    while(r >= x[i][1]) r -= x[i++][1];
    return x[i][0];
}
static double p3_med(double (*x)[2], double from, double n)
{
    return (p3_at(x, from + floor((n - 1) / 2)) + p3_at(x, from + floor(n / 2))) / 2;
}
static char const *p3_letter(int s);
/* Edexcel's coding, y=(x-1000)/10 as printed: its two letters and y=k x+c. false: refused */
typedef struct { bool on, ofx; double k, c; char y[8], x[8]; } code_t;
static bool p3_coding(A, uint8_t const *ch, code_t *o)
{
    memset(o, 0, sizeof *o);
    if(!board()->edx || !a[16][0]) return true;
    char l[60] = "y", r[200];
    char const *e = strchr(a[16], '=');
    if(e && (size_t)(e - a[16]) < sizeof l) { memcpy(l, a[16], e - a[16]); l[e - a[16]] = 0; }
    snprintf(r, sizeof r, "%s", e ? e + 1 : a[16]);
    bool ok = true;
    cx f = parse(r, 16, &ok);
    if(!ok) return false;
    cx L = parse(l, 16, &ok);
    if(!ok) return false;
    int s = -1, n = 0;
    for(int i = 0; i < S_F0; i++) if(i != S_PI && i != S_E && !c_free_of(f, i)) { s = i; n++; }
    if(c_type(L) != C_SYM || n != 1 || !c_free_of(L, s)) return fail("Can't Solve", "Coding: one letter in terms of the\nother, y=(x-1000)/10, with numbers\nfor the rest", 16);
    double v[S_COUNT], f0, f1, f2;
    for(int i = 0; i < S_COUNT; i++) v[i] = NAN;
    v[s] = 0; f0 = cas_eval(f, v); v[s] = 1; f1 = cas_eval(f, v); v[s] = 7; f2 = cas_eval(f, v);
    if(!isfinite(f0) || !isfinite(f1) || !p3_eq(f2, f0 + 7 * (f1 - f0)) || f1 == f0) return fail("Can't Solve", "Coding: a straight-line one only,\ny=ax+b or y=(x-a)" DIV "b", 16);
    o->on = true; o->ofx = ch[17] == 1; o->k = f1 - f0; o->c = f0;
    if(fabs(o->k * 1e9 - round(o->k * 1e9)) < 1e-3) o->k = round(o->k * 1e9) / 1e9;
    snprintf(o->y, sizeof o->y, "%s", p3_letter(c_kind(L))); snprintf(o->x, sizeof o->x, "%s", p3_letter(s));
    return true;
}
/* a value of the letter typed as the other one's; dev: a spread (the added part does not count) */
static double p3_other(code_t const *o, double v, bool dev)
{
    double c = dev ? 0 : o->c, r = o->ofx ? o->k * v + c : (v - c) / o->k;
    return dev ? fabs(r) : r;
}
/* k v+c with its numbers: "10\xa97.13+1000" */
static void p3_undo(code_t const *o, char const *v, bool dev, char *t, int size)
{
    double inv = 1 / o->k;
    bool dv = fabs(inv - round(inv)) < 1e-9 && fabs(inv) > 1;           /* y=(x-a)/10: back by x10, not by /0.1 */
    char m[60], k[32];
    snprintf(k, sizeof k, "%s", gb(dev ? fabs(o->k) : o->k));
    char q[32];
    snprintf(q, sizeof q, "%s", gb(dev ? fabs(inv) : inv));
    double cc = o->ofx ? o->c : dv ? -o->c * inv : -o->c;
    if(o->k == 1 || (dev && fabs(o->k) == 1)) snprintf(m, sizeof m, "%s", v);
    else if(o->ofx ? dv : !dv) snprintf(m, sizeof m, "%s" DIV "%s", v, o->ofx ? q : k);
    else if(isalpha((unsigned char)v[0]) || v[0] == THETA[0]) snprintf(m, sizeof m, "%s%s", o->ofx ? k : q, v);     /* 10y */
    else snprintf(m, sizeof m, "%s" TM "%s", o->ofx ? k : q, v);
    if(dev || cc == 0) { snprintf(t, size, "%s", m); return; }
    if(!o->ofx && !dv && o->k != 1) snprintf(t, size, "(%s%s%s)" DIV "%s", v, cc < 0 ? "-" : "+", gg(fabs(cc)), k);
    else snprintf(t, size, "%s%s%s", m, cc < 0 ? "-" : "+", gg(fabs(cc)));
}
/* an answer row: Mean(x)=1017.13 */
static void p3_an(char const *nm, char const *of, double v, int d) { an("%s%s=%s", nm, of, gn(v, d)); }
/* the other letter's mean and SD (NAN: not known) */
static void p3_uncode(code_t const *o, double m, double s)
{
    char const *f = o->ofx ? o->x : o->y, *g = o->ofx ? o->y : o->x;
    char t[160], v[60], n[60], gof[16];
    if(isnan(m) && isnan(s)) return;
    snprintf(gof, sizeof gof, "(%s)", g);
    snprintf(t, sizeof t, "Mean and SD of %s, from %s", g, f);
    head(t);
    if(!isnan(m)) {
        p3_undo(o, gb(m), false, n, sizeof n); p3_undo(o, f, false, v, sizeof v);
        sy("%s = %s, so mean of %s = %s = %J", g, v, g, n, p3_other(o, m, false));
        p3_an("Mean", gof, p3_other(o, m, false), 7);
    }
    if(!isnan(s)) {
        double u = p3_other(o, s, true);
        if(fabs(o->k) == 1) sy("Adding or subtracting a number doesn't change the spread: SD of %s = SD of %s = %E", g, f, s);
        else { p3_undo(o, g5(s), true, n, sizeof n); sy("Only the multiplying changes the spread: SD of %s = %s = %E", g, n, u); }
        p3_an("SD", gof, u, 6);
        p3_an("Var", gof, u * u, 6);
    }
    next_part();
}
/* grouped data (Edexcel): the value with r of the n below it, by linear interpolation in its class */
static double p3_interp(double const *e, double const *f, int k, double r, char const *name, char const *what)
{
    double c = 0;
    int i = 0;
    while(i < k - 1 && c + f[i] < r - 1e-9) c += f[i++];
    double q = e[i] + (r - c) / f[i] * (e[i + 1] - e[i]);
    sy("%s: %s = %J, in the class %J to %J (%J are below it)", name, what, r, e[i], e[i + 1], c);
    sy("= %B+(%J-%J)" DIV "%J" TM "%J = %E", e[i], r, c, f[i], e[i + 1] - e[i], q);
    an("%s=%E", name, q);
    return q;
}

/* 0 data, 1 frequencies, 2 n, 3 sum x, 4 sum x2, 5 sum (x-xbar)2, 6 mean, 7 SD, 8 outlier rule, 9 Q1, 10 median, 11 Q3,
   12 other group's mean, 13 its SD */
static bool t_p3data(A, uint8_t const *ch)
{
    fl_t d = { 0 }, w = { 0 };
    double n = NAN, sx = NAN, sxx = NAN, dev = NAN, m = NAN, s = NAN, v;
    bool h;
    bool edx = board()->edx, grp = edx && a[14][0], data = a[0][0] != 0 || grp;
    code_t co;
    fl_t e = { 0 };
    char of[16] = "";
    char const *lt = "x";
    if(!p3_coding(a, ch, &co)) return false;
    if(co.on) {
        snprintf(of, sizeof of, "(%s)", co.ofx ? co.x : co.y);
        lt = co.ofx ? co.x : co.y;
        if(a[12][0] || a[13][0]) return fail("Too Many Values", "Compare: leave the coding out and\ntype both groups' means and SDs", 12);
    }
    if(edx && a[15][0] && !grp) return fail("Missing Value", "Percentile: fill in Class ends and\nFrequency", 14);
    if(grp) {
        if(!fs_list(a[14], 14, &e, ML(M_D))) return false;
        if(!a[1][0]) return fail("Missing Value", "Frequency: one for each class", 1);
        for(int i = 1; i < e.n; i++) if(!(e.x[i] > e.x[i - 1])) return fail("Range ERROR", "Class ends: going up, 0,5,10", 14);
        if(e.n < 2) return fail("Missing Value", "Class ends: both ends of each\nclass, 0,5,10", 14);
    }
    if(data) {
        if(a[0][0]) { if(!fs_list(a[0], 0, &d, ML(M_A))) return false; }
        else { d.x = ML(M_A); d.n = e.n - 1; for(int i = 0; i < d.n; i++) d.x[i] = (e.x[i] + e.x[i + 1]) / 2; }
        if(grp && d.n != e.n - 1) return fail("Dimension ERROR", "One midpoint for each class", 0);
        if(a[1][0]) {
            if(!fs_list(a[1], 1, &w, ML(M_B))) return false;
            if(w.n != d.n) return fail("Dimension ERROR", grp ? "One frequency for each class:\none fewer than the class ends" : "A frequency for each value", 1);
        }
        n = sx = sxx = 0;
        for(int i = 0; i < d.n; i++) { double k = w.n ? w.x[i] : 1; if(k < 0) return fail("Range ERROR", "Frequency: 0 or more", 1); n += k; sx += k * d.x[i]; sxx += k * d.x[i] * d.x[i]; }
        if(!(n > 0)) return fail("Range ERROR", "Frequencies: more than 0", 1);
    }
    else {
        if(!fs_num(a, 2, &n, &h) || !fs_num(a, 3, &sx, &h) || !fs_num(a, 4, &sxx, &h) || !fs_num(a, 5, &dev, &h) || !fs_num(a, 6, &m, &h) || !fs_num(a, 7, &s, &h)) return false;
        if(!isnan(n) && !(n >= 1 && n == floor(n))) return fail("Range ERROR", "n: a whole number", 2);
        if((!isnan(sx) || !isnan(sxx) || !isnan(dev)) && isnan(n)) return fail("Missing Value", "n: how many values", 2);
        if(isnan(sx) && isnan(m) && (co.on || ch[8] < 3 || !a[9][0] || !a[11][0])) return fail("Missing Value", "The data, or its sums, or its\nmean and SD", 0);
    }
    if(s <= 0) return fail("Range ERROR", "SD: more than 0", 7);
    if(!isnan(sx)) {
        m = sx / n;
        head("Mean");
        if(grp) {
            char t[240] = "Midpoints: ";
            for(int i = 0, k = (int)strlen(t); i < d.n && k < 200; i++) k += snprintf(t + k, sizeof t - k, "%s%s", i ? ", " : "", gg(d.x[i]));
            sy("%s", t);
            sy("n = " SGMA "f = %J, " SGMA "fx = %J, " SGMA "fx" SQ " = %J", n, sx, sxx);
        }
        else if(data) sy("n=%J, " SGMA "x=%J, " SGMA "x" SQ "=%J", n, sx, sxx);
        if(co.on) sy("Mean of %s = " SGMA "%s" DIV "n = %J" DIV "%J = %E", lt, lt, sx, n, m);
        else sy(XBAR " = " SGMA "x" DIV "n = %J" DIV "%J = %J", sx, n, m);
        p3_an("Mean", of, m, 6);
        next_part();
    }
    if(!isnan(dev) || !isnan(sxx)) {
        head("Standard deviation");
        if(!isnan(dev)) {
            if(dev < 0) return fail("Range ERROR", SGMA "(x-" XBAR ")" SQ ": 0 or more", 5);
            v = dev / n;
            sy("Variance = " SGMA "(x-" XBAR ")" SQ DIV "n = %J" DIV "%J = %J", dev, n, v);
        }
        else {
            v = sxx / n - m * m;
            if(v < -1e-9 * fabs(sxx)) return fail("Range ERROR", "Check " SGMA "x and " SGMA "x" SQ, 4);
            if(v < 0) v = 0;
            if(co.on) sy("Variance = " SGMA "%s" SQ DIV "n-(mean of %s)" SQ, lt, lt);
            else sy("Variance = " SGMA "x" SQ DIV "n-" XBAR SQ);
            sy("= %J" DIV "%J-%B" SQ " = %J", sxx, n, m, v);
        }
        s = sqrt(v);
        sy("SD = " ROOT "%J = %E", v, s);
        p3_an("SD", of, s, 6);
        p3_an(co.on ? "Var" : "Variance", of, v, 6);
        if(grp) sy("(an estimate: the values themselves are not known)");
        if(n > 1 && !isnan(v)) { double e = v * n / (n - 1); sy("(an estimate for the whole population from a sample, " DIV "(n-1): s = %E)", sqrt(e)); }
        next_part();
    }
    if(co.on) p3_uncode(&co, m, s);
    /* the data's quartiles, as Statistics' 1-Variable: each half's median */
    double Q[3] = { NAN, NAN, NAN };
    if(grp) {
        char nm[40];
        double pc;
        for(int i = 0; i < w.n; i++) if(w.x[i] == 0 && (i == 0 || i == w.n - 1)) return fail("Range ERROR", "Leave out an empty first or last\nclass", 1);
        if(a[15][0]) {
            if(!fs_num(a, 15, &pc, &h)) return false;
            if(!(pc >= 1 && pc < 100)) return fail("Range ERROR", "Percentile: 1 to 99", 15);
        }
        head("Linear interpolation");
        snprintf(nm, sizeof nm, "Median%s", of); Q[1] = p3_interp(e.x, w.x, w.n, n / 2, nm, "n" DIV "2");
        snprintf(nm, sizeof nm, "Q\xe5\xd1%s", of); Q[0] = p3_interp(e.x, w.x, w.n, n / 4, nm, "n" DIV "4");
        snprintf(nm, sizeof nm, "Q\xe5\xd3%s", of); Q[2] = p3_interp(e.x, w.x, w.n, 3 * n / 4, nm, "3n" DIV "4");
        sy("IQR = %E-%B = %E", Q[2], Q[0], Q[2] - Q[0]);
        p3_an("IQR", of, Q[2] - Q[0], 5);
        if(a[15][0]) {
            char k[40];
            snprintf(nm, sizeof nm, "Percentile %s%s", gg(pc), of); snprintf(k, sizeof k, "%s" DIV "100" TM "n", gg(pc));
            p3_interp(e.x, w.x, w.n, pc * n / 100, nm, k);
        }
        next_part();
    }
    else if(data && n >= 2 && n == floor(n)) {
        double (*x)[2] = (void *)ML(M_C);
        for(int i = 0; i < d.n; i++) { x[i][0] = d.x[i]; x[i][1] = w.n ? w.x[i] : 1; }
        qsort(x, d.n, sizeof *x, p3_cmp);
        double hf = floor(n / 2);
        Q[0] = p3_med(x, 0, hf); Q[1] = p3_med(x, 0, n); Q[2] = p3_med(x, n - hf, hf);
        head("Median and quartiles");
        sy("In order: median=%J, lower quartile=%J, upper quartile=%J", Q[1], Q[0], Q[2]);
        sy("IQR = %J-%B = %J", Q[2], Q[0], Q[2] - Q[0]);
        an("Median%s=%J", of, Q[1]);
        an("IQR%s=%J", of, Q[2] - Q[0]);
        next_part();
    }
    if(co.on && !isnan(Q[1])) {
        char const *g = co.ofx ? co.y : co.x;
        sy("Undo the coding on each: median of %s = %E, IQR of %s = %E", g, p3_other(&co, Q[1], false), g, p3_other(&co, Q[2] - Q[0], true));
        char gof[16];
        snprintf(gof, sizeof gof, "(%s)", g);
        p3_an("Median", gof, p3_other(&co, Q[1], false), 7);
        p3_an("IQR", gof, p3_other(&co, Q[2] - Q[0], true), 5);
        next_part();
    }
    if(ch[8]) {
        double lo, hi, q1, q3, md = NAN;
        int rule = ch[8];                       /* 1, 2: 2, 3 SD from the mean; 3: 1.5 IQR from the quartiles, 4: from the median */
        head("Outliers");
        if(rule <= 2) {
            if(isnan(m) || isnan(s)) return fail("Missing Value", "Fill in the mean and the SD", 7);
            lo = m - (rule + 1) * s; hi = m + (rule + 1) * s;
            for(int i = 0; i < 2; i++) sy(XBAR "%c%d" TM "SD = %E%c%d" TM "%E = %E", "-+"[i], rule + 1, m, "-+"[i], rule + 1, s, i ? hi : lo);
        }
        else {
            if(!fs_num(a, 9, &q1, &h) || !fs_num(a, 10, &md, &h) || !fs_num(a, 11, &q3, &h)) return false;
            if(isnan(q1)) q1 = Q[0];
            if(isnan(md)) md = Q[1];
            if(isnan(q3)) q3 = Q[2];
            if(isnan(q1)) return fail("Missing Value", "Fill in the lower quartile", 9);
            if(isnan(q3)) return fail("Missing Value", "Fill in the upper quartile", 11);
            if(rule == 4 && isnan(md)) return fail("Missing Value", "Fill in the median", 10);
            double iq = q3 - q1;
            if(iq < 0) return fail("Range ERROR", "Q1 is below Q3", 9);
            sy("IQR = %J-%B = %J", q3, q1, iq);
            if(!data) an("IQR=%J", iq);
            if(rule == 4) q1 = q3 = md;                 /* (what they are measured from) */
            lo = q1 - 1.5 * iq; hi = q3 + 1.5 * iq;
            for(int i = 0; i < 2; i++) sy("%J%c1.5" TM "%J = %J", i ? q3 : q1, "-+"[i], iq, i ? hi : lo);
        }
        p3_an(co.on ? "Lower" : "Lower limit", of, lo, 5);
        p3_an(co.on ? "Upper" : "Upper limit", of, hi, 5);
        if(co.on) {
            double u = p3_other(&co, co.k > 0 ? lo : hi, false), v2 = p3_other(&co, co.k > 0 ? hi : lo, false);
            char const *g = co.ofx ? co.y : co.x;
            sy("As %s: %G to %G", g, u, v2);
            an("(%s) %G to %G", g, u, v2);
        }
        if(data && !grp) {
            char t[240];
            int k = 0, c = 0;
            t[0] = 0;
            for(int i = 0; i < d.n; i++) {
                if(w.n && w.x[i] == 0) continue;
                if(d.x[i] >= lo && d.x[i] <= hi) continue;
                if(k < 200) k += snprintf(t + k, sizeof t - k, "%s%s", c ? ", " : "", gg(d.x[i]));
                sy("%J %s %E", d.x[i], d.x[i] < lo ? "<" : ">", d.x[i] < lo ? lo : hi);
                c++;
            }
            if(!c) { sy("Every value is between %E and %E: no outliers.", lo, hi); an("No outliers"); }
            else if(c == 1) { sy("The other values are between %E and %E, so %s is the only outlier.", lo, hi, t); an("Outlier: %s", t); }
            else { sy("Outliers: %s. The other values are between %E and %E.", t, lo, hi); an("Outliers: %s", t); }
        }
        else sy("A value below %E or above %E is an outlier.", lo, hi);
        next_part();
    }
    if(a[12][0] || a[13][0]) {
        double m2, s2;
        bool h2, hs;
        if(!fs_num(a, 12, &m2, &h2) || !fs_num(a, 13, &s2, &hs)) return false;
        if(s2 < 0) return fail("Range ERROR", "SD: 0 or more", 13);
        head("Compare the two groups");
        if(h2 && !isnan(m)) {
            if(p3_eq(m, m2)) sy("On average ___ is the same in both: mean %F.", m);
            else sy("On average, ___ is %s in the first group than in the other: mean %F %s %F.", m < m2 ? "lower" : "higher", m, m < m2 ? "<" : ">", m2);
            an("Mean: 1st %s", p3_eq(m, m2) ? "= other" : m < m2 ? "lower" : "higher");
        }
        if(hs && !isnan(s)) {
            if(p3_eq(s, s2)) sy("___ varies the same amount in both: SD %E.", s);
            else {
                sy("___ varies %s in the first group than in the other: SD %E %s %E.", s < s2 ? "less" : "more", s, s < s2 ? "<" : ">", s2);
                sy("(So the %s is more consistent.)", s < s2 ? "first group" : "other group");
            }
            an("Spread: 1st %s", p3_eq(s, s2) ? "= other" : s < s2 ? "less" : "more");
        }
        sy("Say what ___ and the groups are, in the question's words.");
        next_part();
    }
    if(!isnan(m) && s > 0 && !w.n && !co.on) {
        head("Is a Normal distribution suitable?");
        double a2 = m - 2 * s, b2 = m + 2 * s, a3 = m - 3 * s, b3 = m + 3 * s;
        sy("Mean" PM "2SD: %D to %D, which holds about 95%% of a Normal distribution", a2, b2);
        sy("Mean" PM "3SD: %D to %D, nearly all of it", a3, b3);
        if(a3 < 0 && m > 0) {
            sy("If ___ can't be negative: %D is below 0, so not suitable: it would give negative values.", a3 < 0 && a2 >= 0 ? a3 : a2);
        }
        sy("If the question's 95%% (or nearly all) limits are close to these and ___ is continuous (measured): suitable.");
    }
    return true;
}

//--- A model given as a formula ----------------------------------------------------------------------------

/* the first power with sym in it and a number under it (e^(-kt), 0.98^t); 0: none */
static cx p3_exp(cx e, int sym)
{
    if(c_type(e) == C_POW && c_free_of(c_arg(e, 0), sym) && !c_free_of(c_arg(e, 1), sym)) return e;
    if(c_type(e) == C_SYM || c_type(e) == C_NUM || c_type(e) == C_FLT) return 0;
    for(int i = 0; i < c_n(e); i++) { cx r = p3_exp(c_arg(e, i), sym); if(r) return r; }
    return 0;
}
static cx p3_swap(cx e, cx from, cx to)             /* every from in e as to */
{
    if(!c_cmp(e, from)) return to;
    int t = c_type(e);
    if(t == C_NUM || t == C_FLT || t == C_SYM) return e;
    if(t == C_POW) return c_pow(p3_swap(c_arg(e, 0), from, to), p3_swap(c_arg(e, 1), from, to));
    if(t == C_FN) return c_fn(c_kind(e), p3_swap(c_arg(e, 0), from, to));
    if(t != C_ADD && t != C_MUL) return e;
    cx r = c_int(t == C_MUL);
    for(int i = 0; i < c_n(e); i++) { cx k = p3_swap(c_arg(e, i), from, to); r = t == C_ADD ? c_add(r, k) : c_mul(r, k); }
    return r;
}
static char const *p3_letter(int s)                 /* a symbol's letter as the question's */
{
    static char b[2][8];
    static int k;
    k ^= 1;
    if(s == S_THETA) return THETA;
    b[k][0] = s == S_X ? 'x' : s == S_N ? 'n' : s == S_R ? 'r' : s < 26 ? 'a' + s : '?';
    b[k][1] = 0;
    return b[k];
}
static int p3_ks = -1;                              /* the formula's constant once found, and its value */
static cx p3_kv;
static cx p3_k(cx e) { return p3_ks >= 0 && e ? cas_subst(e, p3_ks, p3_kv) : e; }
static cx p3_log(cx e, int sym)             /* ln(sym) in e; 0: none */
{
    if(c_type(e) == C_FN && c_kind(e) == F_LN && c_type(c_arg(e, 0)) == C_SYM && c_kind(c_arg(e, 0)) == sym) return e;
    for(int i = 0; i < c_n(e); i++) { cx r = p3_log(c_arg(e, i), sym); if(r) return r; }
    return 0;
}
/* solve f = v for sym, its lines written: the power alone, ln of both sides, sym. The roots into out (0: none, -1: failed) */
static int p3_solve(cx f, int sym, cx v, char const *lhs, cx *out, int max)
{
    char t[120];
    char const *L = p3_letter(sym);
    cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ v, f }, 2);
    cx E = p3_exp(f, sym), c[2];
    cx g = E ? p3_swap(f, E, c_sym(S_F0)) : 0;
    if(g && c_free_of(g, sym) && cas_poly(cas_expand(g), S_F0, c, 1) == 1) {
        cx w = simp_div(c_sub(v, c[0]), c[1]), b = c_arg(E, 0), u = c_arg(E, 1), q[2];
        double wv = cas_eval(p3_k(w), NULL);
        cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ E, w }, 2);
        if(isfinite(wv) && wv <= 0) { cas_work("A power is always above 0: no value", 0); take(); return 0; }
        if(isfinite(wv) && cas_poly(cas_expand(u), sym, q, 1) == 1) {
            bool e = c_type(b) == C_SYM && c_kind(b) == S_E;
            cx ln = c_div(c_fn(F_LN, p3_k(w)), e ? c_int(1) : c_fn(F_LN, b));
            double wn = cas_eval(ln, NULL);
            char s1[40], s2[40], b2[40];
            snprintf(s1, sizeof s1, "%s", gn(wv, 6));
            if(e) snprintf(t, sizeof t, "Take ln: \x06" "0 = ln %s = %s", s1, gn(wn, 6));
            else { snprintf(s2, sizeof s2, "%s", gn(cas_eval(b, NULL), 6)); snprintf(t, sizeof t, "Take ln: \x06" "0 = \x01ln %s\x02ln %s\x03 = %s", s1, s2, gn(wn, 6)); }
            cas_work_text("", t, &u, 1);
            cx r = c_div(c_sub(ln, p3_k(q[0])), p3_k(q[1]));
            cx rs = cas_simplify(r);
            if(rs && !cas_error) r = rs;
            cas_error = 0;
            double q1 = cas_eval(p3_k(q[1]), NULL);
            snprintf(b2, sizeof b2, q1 < 0 ? "(%s)" : "%s", gn(q1, 6));
            if(p3_ks >= 0 && c_is(q[0], 0)) snprintf(t, sizeof t, "%s = %s" DIV "%s = %s", L, gn(wn, 6), b2, gn(cas_eval(r, NULL), 6));
            else snprintf(t, sizeof t, "%s = %s", L, gn(cas_eval(r, NULL), 6));
            cas_work(t, 0);
            take();
            (void)lhs;
            out[0] = r;
            return 1;
        }
    }
    /* V200AQAMATHS: a+b log x = v: log x alone, then x = 10 to that */
    cx G = p3_log(f, sym);
    if(G) {
        cx h = p3_swap(f, G, c_sym(S_F0));
        if(!cas_error && c_free_of(h, sym) && cas_poly(cas_expand(h), S_F0, c, 1) == 1) {
            bool ten = strstr(lhs, "logb(10,") || strstr(lhs, "log(");
            double w = cas_eval(p3_k(c_div(c_sub(v, c[0]), c[1])), NULL) / (ten ? log(10) : 1), r = ten ? pow(10, w) : exp(w);
            if(isfinite(w) && isfinite(r)) {
                take();
                sy("%s %s=%s, so %s=%s to the power %s", ten ? "log" : "ln", L, gn(w, 6), L, ten ? "10" : "e", gn(w, 6));
                sy("%s=%s", L, gn(r, 6));
                out[0] = c_flt(r);
                return 1;
            }
        }
        cas_error = 0;
    }
    f = p3_k(f);
    cx rs = cas_solve_more(c_rel(R_EQ, f, v), sym);
    if(!rs || cas_error || c_type(rs) != C_LIST) { cas_error = 0; rs = cas_solve_numeric(c_rel(R_EQ, f, v), sym); }
    if(!rs || cas_error || c_type(rs) != C_LIST) { cas_error = 0; cas_work_reset(); return -1; }
    int n = 0;
    for(int i = 0; i < c_n(rs) && n < max; i++) { cx r = c_type(c_arg(rs, i)) == C_REL ? c_arg(c_arg(rs, i), 1) : c_arg(rs, i); if(isfinite(cas_eval(r, NULL))) out[n++] = r; }
    take();
    return n;
}
/* the value's letter in front: "θ=" */
static void p3_put(char const *y, cx v)
{
    char l[24];
    snprintf(l, sizeof l, "%s=", y);
    if(!xs_acc || !isfinite(cas_eval(v, NULL))) { val_p(l, v); return; }
    ans_num(l, cas_eval(v, NULL), "");
}
/* V200AQAMATHS: two letters that are only added and multiplied (y = a+b log x, y = a+bx): the two facts as two equations, one
   taken from the other. The exact way gave b as a stack of ln 2 and ln 5, or stopped with a divide by zero (3 and 24).
   The formula with both values in it is left in p3_pairf */
static cx p3_pairf;
static bool p3_pair(cx f, int v, int const *s, cx const *T, cx const *V0, char const *typed, char const *Vb, char const *Yb)
{
    cx c[3];
    double C[3][2], V[2], x[2], tv[2];
    c[0] = cas_simplify(cas_diff(f, s[0])); c[1] = cas_simplify(cas_diff(f, s[1]));
    c[2] = cas_simplify(cas_subst(cas_subst(f, s[0], c_int(0)), s[1], c_int(0)));
    if(cas_error) { cas_error = 0; return false; }
    for(int k = 0; k < 3; k++) if(!c_free_of(c[k], s[0]) || !c_free_of(c[k], s[1])) return false;
    for(int i = 0; i < 2; i++) {
        tv[i] = cas_eval(T[i], NULL); V[i] = cas_eval(V0[i], NULL);
        for(int k = 0; k < 3; k++) { C[k][i] = ev_at(c[k], v, tv[i], -1, 0); if(!isfinite(C[k][i])) return false; }
        V[i] -= C[2][i];
    }
    double det = C[0][0] * C[1][1] - C[0][1] * C[1][0];
    if(!isfinite(V[0]) || !isfinite(V[1]) || fabs(det) < 1e-12) return false;
    x[0] = (V[0] * C[1][1] - V[1] * C[1][0]) / det;
    x[1] = (C[0][0] * V[1] - C[0][1] * V[0]) / det;
    /* one letter on its own in both equations (a in a+b log x): subtracting leaves the other */
    int one = fabs(C[0][0] - 1) < 1e-12 && fabs(C[0][1] - 1) < 1e-12 ? 0 : fabs(C[1][0] - 1) < 1e-12 && fabs(C[1][1] - 1) < 1e-12 ? 1 : -1;
    if(one < 0) return false;
    int o = 1 - one, hi = fabs(tv[1]) >= fabs(tv[0]) ? 1 : 0, lo = 1 - hi;
    char A_[8], B_[8], t[160], lg[24] = "";
    snprintf(A_, sizeof A_, "%s", p3_letter(s[one])); snprintf(B_, sizeof B_, "%s", p3_letter(s[o]));
    double base = strstr(typed, "log") ? 10 : exp(1.0);
    bool logs = tv[0] > 0 && tv[1] > 0;
    for(int i = 0; i < 2; i++) logs = logs && fabs(C[o][i] - log(tv[i]) / log(base)) < 1e-9;
    if(logs) snprintf(lg, sizeof lg, "%s", base == 10 ? "log" : "ln");
    head("Two equations, from the two facts");
    for(int i = 0; i < 2; i++) {
        char cf[60];
        if(logs) snprintf(cf, sizeof cf, "%s %s", lg, gg(tv[i])); else snprintf(cf, sizeof cf, MTM "%s", gg(C[o][i]));
        sy("%s=%s, %s=%s: %s=%s+%s%s", Vb, gg(tv[i]), Yb, gg(V[i] + C[2][i]), gg(V[i]), A_, B_, cf);
    }
    head("Subtract: the letter on its own goes");
    double dv = V[hi] - V[lo], dc = C[o][hi] - C[o][lo];
    if(logs) {
        sy("%s-%s=%s(%s %s-%s %s)", gg(V[hi]), gb(V[lo]), B_, lg, gg(tv[hi]), lg, gg(tv[lo]));
        sy("%s=%s %s %s, as %s A-%s B=%s(A" DIV "B)", gg(dv), B_, lg, gg(tv[hi] / tv[lo]), lg, lg, lg);
        sy("%s=%s" DIV "%s %s=%s", B_, gg(dv), lg, gg(tv[hi] / tv[lo]), g5(x[o]));
    }
    else {
        sy("%s-%s=%s(%s-%s)", gg(V[hi]), gb(V[lo]), B_, gg(C[o][hi]), gb(C[o][lo]));
        sy("%s=%s" DIV "%s=%s", B_, gg(dv), gb(dc), g5(x[o]));
    }
    sy("%s=%s-%s" MTM "%s=%s", A_, gg(V[lo]), g5(x[o]), gb(atof(g5(C[o][lo]))), g5(x[one]));
    for(int i = 0; i < 2; i++) { snprintf(t, sizeof t, "%s=", p3_letter(s[i])); ans_num(t, x[i], ""); }
    p3_pairf = cas_subst(cas_subst(f, s[0], nicen(x[0])), s[1], nicen(x[1]));
    if(cas_error) { cas_error = 0; return false; }
    next_part();
    return true;
}
/* 0 model, 1 fact: t, 2 fact: value, 3, 4 the second fact, 5 at t, 6 t when, 7 within, 8 rate at t, 9 accuracy */
static bool t_p3model(A)
{
    bool ok = true;
    cx eq = parse(a[0], 0, &ok), y = 0, f;
    if(!ok) return false;
    if(c_type(eq) == C_REL && c_kind(eq) == R_EQ) { y = c_arg(eq, 0); f = c_arg(eq, 1); if(c_type(y) != C_SYM && c_type(f) == C_SYM) { cx k = y; y = f; f = k; } }
    else f = eq;
    if(y && c_type(y) != C_SYM) return fail("Math ERROR", "Type it as the question has it:\na letter = its formula", 0);
    p3_ks = -1;
    int Y = y ? c_kind(y) : -1, v = -1, k = -1, nk = 0;
    static int const vars[] = { 'T' - 'A', S_X, 'X' - 'A', S_N, 'N' - 'A', 'D' - 'A', 'H' - 'A', 'W' - 'A', 'L' - 'A', 'S' - 'A', 'M' - 'A' };
    for(int i = 0; i < (int)(sizeof vars / sizeof *vars) && v < 0; i++) if(vars[i] != Y && !c_free_of(f, vars[i])) v = vars[i];
    for(int s = 0; s <= S_R; s++) if(s != v && s != Y && !c_free_of(f, s)) { if(v < 0) v = s; else { k = s; nk++; } }
    if(!c_free_of(f, S_N) && v != S_N) { k = S_N; nk++; }
    if(v < 0) return fail("Math ERROR", "No letter in the formula", 0);
    char const *V = v == S_THETA ? THETA : NULL;
    char Vb[8], Yb[8], Kb[8] = "", t[160];
    snprintf(Vb, sizeof Vb, "%s", V ? V : p3_letter(v));
    snprintf(Yb, sizeof Yb, "%s", Y >= 0 ? p3_letter(Y) : "Value");
    if(k >= 0) snprintf(Kb, sizeof Kb, "%s", p3_letter(k));
    double fv, tv, wv;
    char const *fact[2] = { a[1], a[2] };
    int late = -1;                                  /* a second letter, found once k is */
    bool two = false, found = false;
    cx latev = 0, f0 = f;
    /* two letters (7357/3 Jun19 Q8: 75 at the start, 68 after 2 minutes, lambda and k): the fact that leaves one letter first */
    if(nk == 2) {
        int s[2] = { -1, -1 }, c = 0;
        for(int q = 0; q <= S_N; q++) if((q <= S_R || q == S_N) && q != v && q != Y && !c_free_of(f, q) && c < 2) s[c++] = q;
        for(int i = 1; i < 5; i++) if(!a[i][0]) return fail("Missing Value", "Two letters to find: fill in\nboth facts (the start: time 0)", i);
        cx T[2] = { parse_num(a[1], 1, &ok), parse_num(a[3], 3, &ok) }, V0[2] = { parse_num(a[2], 2, &ok), parse_num(a[4], 4, &ok) }, r[6];
        if(!ok) return false;
        int fi = -1, li = 0;
        cx g[2];
        for(int i = 0; i < 2; i++) {
            g[i] = simp_sub(f, v, T[i]);
            for(int q = 0; q < 2 && fi < 0; q++) if(!cas_error && !c_free_of(g[i], s[q]) && c_free_of(g[i], s[1 - q])) { fi = i; li = q; }
        }
        cx val = 0, q2[2];
        if((fi < 0 || strstr(a[0], "log") || strstr(a[0], "ln(")) && p3_pair(f, v, s, T, V0, a[0], Vb, Yb)) {
            f = p3_pairf;
            nk = 0;
            found = true;
        }
        if(found) ;
        else if(fi >= 0) {
            snprintf(Kb, sizeof Kb, "%s", p3_letter(s[li]));
            snprintf(t, sizeof t, "Find %s: %s=%s, %s=%s", Kb, Vb, gg(cas_eval(T[fi], NULL)), Yb, gg(cas_eval(V0[fi], NULL))); head(t);
            if(c_is(T[fi], 0) && p3_exp(f, v)) sy("A power 0 is 1: e\xe5\xc0=1");
            int n = p3_solve(g[fi], s[li], V0[fi], a[0], r, 6);
            if(n < 1) return fail(n ? "Math ERROR" : "No Solution", "No constant gives that value", 2 * fi + 2);
            val = r[0];
            p3_put(Kb, val);
            next_part();
        }
        else for(int q = 0; q < 2 && !val; q++) {       /* one of them out of the first fact, by the other */
            if(cas_poly(cas_expand(g[0]), s[q], q2, 1) != 1 || cas_error) { cas_error = 0; continue; }
            li = q; fi = 0;
            val = simp_div(c_sub(V0[0], q2[0]), q2[1]);
            snprintf(Kb, sizeof Kb, "%s", p3_letter(s[li]));
            snprintf(t, sizeof t, "%s from the first fact: %s=%s, %s=%s", Kb, Vb, gg(cas_eval(T[0], NULL)), Yb, gg(cas_eval(V0[0], NULL))); head(t);
            snprintf(t, sizeof t, "%s = \x06" "0", Kb);
            cas_work_text("", "\x06" "0 = \x06" "1", (cx[]){ V0[0], g[0] }, 2);
            cas_work_text("", t, &val, 1);
            take();
            late = s[li]; latev = val;
        }
        if(!found) {
        if(!val || cas_error) return fail("Math ERROR", "No working found for those\nconstants", 1);
        f0 = f;
        f = cas_subst(f, s[li], val);               /* (not simplified: 5(4+11e^(-kt)) as the question has it) */
        k = s[1 - li]; nk = 1; two = true;
        snprintf(Kb, sizeof Kb, "%s", p3_letter(k));
        fact[0] = a[3 - 2 * fi]; fact[1] = a[4 - 2 * fi];
        if(c_free_of(f, k)) return fail("Math ERROR", "No working found for those\nconstants", 1);
        }
    }
    else if(a[3][0] || a[4][0]) return fail("Math ERROR", "One letter only: leave the 2nd\nfact empty", 3);
    /* the start */
    cx z = two ? 0 : simp_sub(f, v, c_int(0));
    if(!cas_error && z && (isfinite(cas_eval(z, NULL)) || cas_has_letter(z))) {
        snprintf(t, sizeof t, "At the start: %s=0", Vb); head(t);
        if(p3_exp(f, v)) sy("A power 0 is 1: e\xe5\xc0=1");
        snprintf(t, sizeof t, "%s = \x06" "0", Yb);
        cas_work_text("", t, &z, 1);
        take();
        snprintf(t, sizeof t, "Start: %s", Yb); p3_put(t, z);
        next_part();
    }
    cas_error = 0;
    /* the constant from the fact */
    if((a[1][0] != 0) != (a[2][0] != 0)) return fail("Missing Value", "The fact: both numbers", a[1][0] ? 2 : 1);
    if(a[1][0] && !found) {
        if(nk != 1) return fail("Math ERROR", nk ? "One letter to find: put the\nothers in as numbers" : "No other letter to find", 0);
        cx t0 = parse_num(fact[0], 1, &ok), y0 = parse_num(fact[1], 2, &ok), r[6];
        if(!ok) return false;
        snprintf(t, sizeof t, "Find %s: %s=%s, %s=%s", Kb, Vb, gg(cas_eval(t0, NULL)), Yb, gg(cas_eval(y0, NULL))); head(t);
        int n = p3_solve(cas_subst(f, v, t0), k, y0, a[0], r, 6);
        if(n < 0) return fail("Math ERROR", "No working found for that\nconstant", 1);
        if(!n) return fail("No Solution", "No constant gives that value", 2);
        int pick = 0, pos = 0;
        for(int i = 0; i < n; i++) if(cas_eval(r[i], NULL) > 0) { if(!pos++) pick = i; }
        if(n > 1 && pos != 1) { for(int i = 0; i < n; i++) p3_put(Kb, r[i]); return true; }
        p3_put(Kb, r[pick]);
        p3_ks = k;
        p3_kv = r[pick];
        nk = 0;
        if(late >= 0) {
            cx l = p3_k(latev);
            snprintf(t, sizeof t, "%s = %s", p3_letter(late), gg(cas_eval(l, NULL))); cas_work(t, 0); take();
            snprintf(t, sizeof t, "%s=", p3_letter(late)); ans_num(t, cas_eval(l, NULL), "");
            cx l1 = cas_simplify(l);
            if(l1 && !cas_error) l = l1;
            cas_error = 0;
            f = cas_subst(cas_subst(f0, late, l), k, p3_kv);
            p3_ks = -1;
            snprintf(t, sizeof t, "So %s = \x06" "0", Yb); cas_work_text("", t, &f, 1); take();
        }
        next_part();
    }
    /* the long run */
    cx lim = 0;
    if(p3_exp(f, v)) {
        /* e^(-kt) goes to 0: what is left (an unknown constant is taken as positive, as the papers say) */
        int st = 2;
        cx E = p3_exp(f, v), q[2], g1 = f;
        g1 = k >= 0 && nk == 1 ? cas_subst(c_arg(E, 1), k, c_int(1)) : p3_k(c_arg(E, 1));
        double lb = log(fabs(cas_eval(c_arg(E, 0), NULL)));
        if(nk <= 1 && cas_poly(cas_expand(g1), v, q, 1) == 1 && isfinite(cas_eval(q[1], NULL)) && isfinite(lb)) {
            if(cas_eval(q[1], NULL) * lb < 0) { cx l = cas_simplify(p3_swap(f, E, c_int(0))); if(!cas_error && c_free_of(l, v) && (!nk || c_free_of(l, k))) { lim = p3_k(l); st = 0; } }
            else if(!cas_error) {
                cx g = p3_swap(f, E, c_sym(S_F0)), c[2];
                if(c_free_of(g, v) && cas_poly(cas_expand(g), S_F0, c, 1) == 1) st = 1;
            }
        }
        if(cas_error || st) lim = 0;
        cas_error = 0;
        if(lim && !isfinite(cas_eval(lim, NULL))) lim = 0;
        if(lim || st == 1) {
            snprintf(t, sizeof t, "In the long run: %s gets very large", Vb); head(t);
            if(lim) {
                cx E0 = p3_exp(f, v);
                cas_work_text("", "\x06" "0 gets close to 0 (never 0)", &E0, 1);
                snprintf(t, sizeof t, "So %s gets close to \x06" "0, never past it", Yb);
                cas_work_text("", t, &lim, 1);
                take();
                if(Y == S_THETA) sy("(That is the room's temperature: in another place it may be different, so the model would change.)");
                snprintf(t, sizeof t, "Limit: %s", Yb); p3_put(t, lim);
            }
            else { sy("%s gets larger for ever, which is not realistic: the model can't be right in the long run.", Yb); an("No limit: %s keeps growing", Yb); }
            next_part();
        }
    }
    bool more = a[5][0] || a[6][0] || a[7][0] || a[8][0];
    if(more && nk) return fail("Missing Value", "First its constant: the fact the\nquestion gives", 1);
    if(a[5][0]) {
        if(!value_of(a[5], &tv, 5, "A number")) return false;
        snprintf(t, sizeof t, "%s when %s=%s", Yb, Vb, gg(tv)); head(t);
        cx at = cas_subst(f, v, parse_num(a[5], 5, &ok));
        fv = cas_eval(p3_k(at), NULL);
        if(!isfinite(fv)) return fail("Math ERROR", NULL, 5);
        cas_error = 0;
        snprintf(t, sizeof t, "%s = \x06" "0", Yb);
        cas_work_text("", t, &at, 1);
        take();
        if(p3_ks >= 0) sy("= %J, with %s=%F", fv, Kb, cas_eval(p3_kv, NULL)); else sy("= %J", fv);
        snprintf(t, sizeof t, "%s=", Yb); acc_line(t, fv, ""); ans_num(t, fv, "");
        next_part();
    }
    for(int j = 6; j <= 7; j++) {
        if(!a[j][0]) continue;
        cx to = parse_num(a[j], j, &ok), r[6];
        if(!ok || !value_of(a[j], &wv, j, "A number")) return false;
        if(j == 7) {
            if(!lim) return fail("Math ERROR", "It has no limit to be close to", 7);
            if(!(wv > 0)) return fail("Range ERROR", "Within: above 0", 7);
            bool up = ev_at(p3_k(f), v, 0, -1, 0) < cas_eval(lim, NULL);
            cx l0 = lim;
            to = up ? c_sub(lim, to) : c_add(lim, to);
            snprintf(t, sizeof t, "Within %s of %s", gg(wv), gg(cas_eval(l0, NULL))); head(t);
            sy("%s = %J%s%J = %J", Yb, cas_eval(l0, NULL), up ? "-" : "+", wv, cas_eval(to, NULL));
        }
        else { snprintf(t, sizeof t, "%s when %s=%s", Vb, Yb, gg(wv)); head(t); }
        int n = p3_solve(f, v, to, a[0], r, 6), shown = 0;
        if(n < 0) return fail("Math ERROR", "No working found for that value", j);
        for(int i = 0; i < n; i++) {
            double q = cas_eval(r[i], NULL);
            if(q < 0 && n > 1) continue;
            snprintf(t, sizeof t, "%s=", Vb);
            acc_line(t, q, "");
            if(q < 0) sy("(before the start)");
            ans_num(t, q, "");
            shown++;
        }
        if(!shown) { sy("%s never gets there.", Yb); an("Never %s=%J", Yb, cas_eval(to, NULL)); }
        next_part();
    }
    if(a[8][0]) {
        if(!value_of(a[8], &tv, 8, "A number")) return false;
        cx df = cas_simplify(cas_diff(f, v));
        double q = ev_at(p3_k(df), v, tv, -1, 0);
        if(cas_error || !isfinite(q)) return fail("Math ERROR", NULL, 8);
        snprintf(t, sizeof t, "Rate of change when %s=%s", Vb, gg(tv)); head(t);
        snprintf(t, sizeof t, "d%s/d%s = \x06" "0", Yb, Vb);
        cas_work_text("", t, &df, 1);
        take();
        sy("= %J (%s)", q, q < 0 ? "decreasing" : "increasing");
        ans_num("Rate=", q, "");
        next_part();
    }
    if(!np_used && part == 'a') return fail("Math ERROR", "Nothing found from this formula", 0);
    return true;
}

//--- An arc and its sector, exactly ---------------------------------------------------------------------------

/* r and an angle with pi in it: every answer exact ("the area of the segment is k(pi-3)", 7357/3 Jun24 Q5), its decimal in
   the Working. false: Arc and Sector's own way */
static bool p3_sector(A)
{
    if(!a[0][0] || !a[1][0] || xs_acc) return false;
    for(int i = 2; i < 7; i++) if(a[i][0]) return false;
    int ang = ev_angle;
    ev_angle = ANGLE_RAD;
    bool ok = cas_ready();
    cx r = parse(a[0], 0, &ok), th = parse(a[1], 1, &ok);
    ev_angle = ang;
    double rv = ok ? cas_eval(r, NULL) : NAN, tv = ok ? cas_eval(th, NULL) : NAN;
    if(!ok || cas_error || !(rv > 0) || !(tv > 0) || tv > 6.2832 || c_free_of(th, S_PI) || c_has_float(r) || c_has_float(th)) { cas_error = 0; cas_work_reset(); return false; }
    cx half = c_rat(1, 2), r2 = cas_simplify(c_mul(r, r)), arc = cas_simplify(c_mul(r, th)), sec = cas_simplify(c_mul(half, c_mul(r2, th)));
    cx sn = cas_simplify(c_fn(F_SIN, th)), tri = cas_simplify(c_mul(half, c_mul(r2, sn))), seg = cas_simplify(c_sub(sec, tri));
    int64_t s1, t1;
    char sg[48] = "";
    if(c_integer(simp_div(sec, c_sym(S_PI)), &s1) && c_integer(tri, &t1) && s1 > 0 && t1 > 0) {      /* 27pi-81 as 27(pi-3) */
        int64_t g = s1, h = t1;
        while(h) { int64_t k = g % h; g = h; h = k; }
        char k[24] = "";
        if(s1 / g > 1) snprintf(k, sizeof k, "%s", gg((double)(s1 / g)));
        if(g > 1) snprintf(sg, sizeof sg, "%s(%s" PIC "-%s)", gg((double)g), k, gg((double)(t1 / g)));
    }
    cx ch = cas_simplify(c_mul(c_times(2, r), c_fn(F_SIN, c_mul(half, th)))), per = cas_simplify(c_add(c_times(2, r), arc));
    if(cas_error) { cas_error = 0; cas_work_reset(); return false; }
    head("Arc length");
    cas_work_text("", "Arc = r" THETA " = \x06" "0" TM "\x06" "1 = \x06" "2", (cx[]){ r, th, arc }, 3);
    take(); sy("= %J", cas_eval(arc, NULL));
    val_p("Arc=", arc);
    part_head("Sector's area");
    cas_work_text("", "Sector = \x01" "1\x02" "2\x03r" SQ THETA " = \x01" "1\x02" "2\x03" TM "\x06" "0" SQ TM "\x06" "1 = \x06" "2", (cx[]){ r, th, sec }, 3);
    take(); sy("= %J", cas_eval(sec, NULL));
    val_p("Sector=", sec);
    part_head("Segment = sector - triangle");
    cas_work_text("", "Triangle = \x01" "1\x02" "2\x03r" SQ "sin " THETA " = \x01" "1\x02" "2\x03" TM "\x06" "0" SQ TM "\x06" "1 = \x06" "2", (cx[]){ r, sn, tri }, 3);
    if(!sg[0]) cas_work_text("", "Segment = \x06" "0 - \x06" "1 = \x06" "2", (cx[]){ sec, tri, seg }, 3);
    else cas_work_text("", "Segment = \x06" "0 - \x06" "1", (cx[]){ sec, tri }, 2);
    take();
    if(sg[0]) { sy("= %s", sg); an("Segment=%s", sg); }
    else val_p("Segment=", seg);
    sy("= %J", cas_eval(seg, NULL));
    part_head("Chord, and the sector's perimeter");
    cas_work_text("", "Chord = 2r sin \x01" THETA "\x02" "2\x03 = \x06" "0", &ch, 1);
    cas_work_text("", "Perimeter = 2r + arc = \x06" "0", &per, 1);
    take(); sy("Chord %J, perimeter %J", cas_eval(ch, NULL), cas_eval(per, NULL));
    val_p("Chord=", ch);
    val_p("Perimeter=", per);
    answer_text("(of one sector)");
    carry_num("Sector=", cas_eval(sec, NULL));
    return true;
}

//--- AQA's large data set ----------------------------------------------------------------------------------

/* AQA's own file for 7357 (cars): what is in it, counted from it */
static bool t_p3lds(uint8_t const *ch)
{
    if(board()->edx) return fail("No Data", "Your exam board's large data set\nis another one: this is the cars", 0);
    static char const *const T[][9] = {
        { "What is in it", "Cars, first registered in 2002 or in 2016 only: no other year.",
          "5 makes only: BMW, Ford, Toyota, Vauxhall, Volkswagen.",
          "3 regions of England only: London, North West, South West.",
          "Fuel: petrol or diesel; a few are electric or electric/petrol.",
          "Engine size in cm\xe5\xc3, mass in kg (with a 75 kg driver), CO2, CO, NOx, particulates and hydrocarbons in g/km.",
          "It is a sample (3827 cars), not all the cars in the UK.", NULL },
        { "Why a claim may be wrong", "It has only 2002 and 2016, so it can't show what happened every year between.",
          "It is only a sample, so it may not represent all cars.",
          "It has only 5 makes, so it can't speak for every make.",
          "It has only 3 regions, so it can't speak for all of England or the UK.",
          "It has only cars: no vans, buses or lorries, so not all vehicles.",
          "Some values are missing (not recorded), so ___ does not use every car.", "Give the ones that go against the claim.", NULL },
        { "Errors, blanks and zeros", "Mass 0 is an error, or not recorded: a car can't have no mass.",
          "A blank is not always an error: some emissions were not recorded for every car.",
          "Particulates are measured for diesel cars only, so a petrol car's is blank.",
          "CO2 of 0 or engine size 0 is right for an electric car, else an error.",
          "A year other than 2002 or 2016, another make or another region is an error.",
          "Take out a wrong value (clean the data) before finding a mean.", NULL },
        { "Typical values", "CO2: mean 171 g/km in 2002, 120 g/km in 2016: lower.",
          "CO: mean 0.41 g/km in 2002, 0.31 g/km in 2016: lower.",
          "Mass: mean about 1380 kg in 2002, 1420 kg in 2016: a little heavier.",
          "Diesel cars: no CO value is above 0.5 g/km, so a car with more is not diesel.",
          "Diesel: 23% of the 2002 cars, 43% of the 2016 cars.",
          "Petrol is the most common fuel, then diesel.", NULL },
        { "Take a sample of its cars", "Quota: 2 years and 5 makes give 10 groups. For 200 cars: 200" DIV "10=20 from each group.",
          "Take cars of each group until it has its 20; not at random, so it may be biased.",
          "Stratified: the same groups, but each in proportion to its size, and picked at random.",
          "Simple random: number the cars from 1, get random numbers, ignore repeats, take those cars.",
          "Clean the data first: leave out cars with errors or missing values.", NULL },
    };
    int k = ch[0] < (int)(sizeof T / sizeof *T) ? ch[0] : 0;
    head(T[k][0]);
    an("Sentences below");
    for(int i = 1; i < 9 && T[k][i]; i++) sy("%s", T[k][i]);
    return true;
}

static bool p3_yes(void) { return true; }
static bool t_paper3(int t, A, uint8_t const *ch)
{
    bool ok = false;
    int ang = ev_angle;
    bool (*ix)(void) = cas_index_on;
    ev_angle = ANGLE_RAD;
    fs_mem = malloc((size_t)M_COUNT * FSN * sizeof *fs_mem);
    if(!fs_mem) ok = fail("Memory ERROR", NULL, -1);
    else if(cas_ready()) switch(t) {
    case XS_P3TABLE: ok = t_p3table(a); break;
    case XS_P3PICK: ok = t_p3pick(a, ch); break;
    case XS_P3VENN: ok = t_p3venn(a, ch); break;
    case XS_P3DATA: ok = t_p3data(a, ch); break;
    case XS_P3MODEL: cas_index_on = p3_yes; ok = t_p3model(a); cas_index_on = ix; break;     /* (e^(-kt) as the question has it, not 1/e^(kt)) */
    case XS_P3LDS: ok = t_p3lds(ch); break;
    }
    free(fs_mem);
    fs_mem = NULL;
    ev_angle = ang;
    if(ok) cas_error = 0;
    return ok;
}
