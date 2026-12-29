/* CG100+: Discrete, what the other boards ask beyond AQA (dm.h): Edexcel Decision 1 and 2, OCR A Discrete (Y544), OCR MEI Modelling with Algorithms (Y433):
   bin packing, sorting, allocation, transportation, dynamic programming, decision trees. */
#include "dm.h"

/* "7,3,12" in the first rows of a form; -1: cs_err was called */
static int numbers(int rows, num_t *v, int max)
{
    int n = 0;
    for(int f = 0; f < rows; f++) {
        char const *s = cs_txt(f);
        while(*s) {
            while(*s == ' ' || *s == ',') s++;
            int k = (int)strcspn(s, " ,");
            if(!k) break;
            char t[20];
            if(k > 19) k = 19;
            memcpy(t, s, k); t[k] = 0;
            s += k;
            if(n >= max) { cs_err("The list is too long", NULL); return -1; }
            if(!dm_num(t, &v[n++])) { static char e[20]; strcpy(e, t); cs_err("Not a number:", e); return -1; }
        }
    }
    if(!n) { cs_err("Numbers: 7,3,12", "a comma between them"); return -1; }
    return n;
}

//--- Bin packing --------------------------------------------------------------------------------------

#define BIN 40
static cs_field_t const f_bin[] = { { "Sizes:", CF_WORD, NULL, "" }, { "More:", CF_WORD, NULL, "" }, { "Bin holds=", CF_NUM, NULL, "" } };
static int first_fit(num_t const *v, int n, num_t size, int *in)
{
    num_t left[BIN];
    int b = 0;
    for(int i = 0; i < n; i++) { int k = 0; while(k < b && left[k] < v[i]) k++; if(k == b) left[b++] = size; left[k] -= v[i]; in[i] = k; }
    return b;
}
static void show_bins(num_t const *v, int n, num_t size, int const *in, int b)
{
    cs_tab(3);
    cs_cell("Bin"); cs_cell("Holds"); cs_cell("Left");
    for(int k = 0; k < b; k++) {
        char t[160] = "";
        int z = 0;
        num_t s = size;
        for(int i = 0; i < n; i++) if(in[i] == k) { CS_APP(t, z, "%s%s", z ? "  " : "", dm_str(v[i])); s -= v[i]; }
        cs_cell("%d", k + 1); cs_cell("%s", t); cs_cell("%s", dm_str(s));
    }
    cs_tab_end();
}
static bool run_bin(void)
{
    num_t v[BIN], s[BIN], size, sum = 0;
    int in[BIN], id[BIN], n = numbers(2, v, BIN);
    if(n < 0) return false;
    if(!dm_num(cs_txt(2), &size) || size <= 0) return cs_err("Bin holds: a number", NULL);
    for(int i = 0; i < n; i++) { if(v[i] <= 0) return cs_err("Sizes: over 0", dm_str(v[i])); if(v[i] > size) return cs_err("Too large for a bin:", dm_str(v[i])); sum += v[i]; }
    int low = (int)((sum + size - 1) / size), a = first_fit(v, n, size, in);
    memcpy(s, v, sizeof s);
    for(int i = 1; i < n; i++) for(int j = i; j && s[j - 1] < s[j]; j--) { num_t t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; }
    int b = first_fit(s, n, size, id), ib[BIN], c = 0, left = n;
    /* full bins: the largest left, with the others that fill it best (sizes tried from the largest) */
    for(int i = 0; i < n; i++) ib[i] = -1;
    while(left) {
        int take[BIN], best[BIN], nt = 0, nb = 0, i0 = 0, tries = 0;
        num_t got = 0, top = -1;
        while(ib[i0] >= 0) i0++;
        got = s[i0]; take[nt++] = i0;
        for(int i = i0 + 1; tries < 200000; tries++) {
            if(got > top) { top = got; nb = nt; memcpy(best, take, sizeof best); if(top == size) break; }
            while(i < n && (ib[i] >= 0 || got + s[i] > size)) i++;
            if(i < n) { take[nt++] = i; got += s[i++]; continue; }
            if(nt == 1) break;
            i = take[--nt];
            got -= s[i++];
        }
        for(int k = 0; k < nb; k++) ib[best[k]] = c;
        left -= nb;
        c++;
    }
    cs_answer("First-fit: %d bins", a);
    cs_answer("First-fit decreasing: %d bins", b);
    cs_answer("Full-bin: %d bins. Lower bound: %d", c, low);
    cs_working();
    cs_note("Lower bound");
    cs_say("%s / %s = %s, so %d bins at least", dm_str(sum), dm_str(size), dm_str((sum * 1000 + size / 2) / size), low);
    cs_note("First-fit: each in the first bin with room");
    show_bins(v, n, size, in, a);
    cs_note("First-fit decreasing: the largest first");
    show_bins(s, n, size, id, b);
    cs_note("Full-bin: combinations that fill a bin first");
    show_bins(s, n, size, ib, c);
    if(a == low || b == low || c == low) cs_say("%d is the lower bound, so it can't be done with fewer", low);
    return true;
}

//--- Sorting ------------------------------------------------------------------------------------------

#define SRT 24
static cs_field_t const f_sort[] = { { "List:", CF_WORD, NULL, "" }, { "Sort", CF_CHOICE, "Bubble sort|Shuttle sort|Quick sort (middle pivot)|Quick sort (first pivot)", "0" }, { "Order", CF_CHOICE, "Ascending|Descending", "0" } };
static char *row(num_t const *v, int n, uint32_t mark, uint32_t done)
{
    static char t[300];
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < n; i++) CS_APP(t, k, "%s%s%s%s", k ? " " : "", mark >> i & 1 ? "[" : done >> i & 1 ? "(" : "", dm_str(v[i]), mark >> i & 1 ? "]" : done >> i & 1 ? ")" : "");
    return t;
}
static bool run_sort(void)
{
    num_t v[SRT];
    int n = numbers(1, v, SRT), how = cs_opt(1), sign = cs_opt(2) ? -1 : 1, comps = 0, swaps = 0, pass = 0;
    if(n < 0) return false;
    #define AFTER(a, b) (sign * (a) > sign * (b))
    cs_note("Given: %s", row(v, n, 0, 0));
    if(how == 0) {
        cs_tab(4);
        cs_cell("Pass"); cs_cell("List after it"); cs_cell("Comparisons"); cs_cell("Swaps");
        for(int end = n - 1, any = 1; end > 0 && any; end--) {
            int c = 0, s = 0;
            any = 0;
            for(int i = 0; i < end; i++) { c++; if(AFTER(v[i], v[i + 1])) { num_t t = v[i]; v[i] = v[i + 1]; v[i + 1] = t; s++; any = 1; } }
            cs_cell("%d", ++pass); cs_cell("%s", row(v, n, 0, 0)); cs_cell("%d", c); cs_cell("%d", s);
            comps += c; swaps += s;
        }
    }
    else if(how == 1) {
        cs_tab(4);
        cs_cell("Pass"); cs_cell("List after it"); cs_cell("Comparisons"); cs_cell("Swaps");
        for(int i = 1; i < n; i++) {
            int c = 0, s = 0;
            for(int j = i; j > 0; j--) { c++; if(!AFTER(v[j - 1], v[j])) break; num_t t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; s++; }
            cs_cell("%d", ++pass); cs_cell("%s", row(v, n, 0, 0)); cs_cell("%d", c); cs_cell("%d", s);
            comps += c; swaps += s;
        }
    }
    else {
        uint32_t done = 0;
        cs_tab(2);
        cs_cell("Pass"); cs_cell("[pivots], (in place)");
        while(1) {                              /* each part between numbers in place: its pivot, then the smaller before, the others after */
            num_t w[SRT];
            uint32_t mark = 0, will = done;
            int parts = 0;
            memcpy(w, v, sizeof w);
            for(int a = 0; a < n; ) {
                if(done >> a & 1) { a++; continue; }
                int b = a;
                while(b < n && !(done >> b & 1)) b++;
                if(b - a == 1) { will |= 1u << a; a = b; continue; }
                int p = how == 2 ? (a + b) / 2 : a, k = a;
                parts++;
                mark |= 1u << p;
                comps += b - a - 1;
                for(int i = a; i < b; i++) if(i != p && !AFTER(v[i], v[p]) && (v[i] != v[p] || i < p)) w[k++] = v[i];
                will |= 1u << k;
                w[k++] = v[p];
                for(int i = a; i < b; i++) if(i != p && (AFTER(v[i], v[p]) || (v[i] == v[p] && i > p))) w[k++] = v[i];
                a = b;
            }
            if(!parts) break;
            cs_cell("%d", ++pass); cs_cell("%s", row(v, n, mark, done));
            memcpy(v, w, sizeof w);
            done = will;
        }
        cs_cell(" "); cs_cell("%s", row(v, n, 0, 0));
    }
    cs_tab_end();
    cs_answer("Sorted: %s", row(v, n, 0, 0));
    if(how < 2) cs_answer("%d comparisons, %d swaps, %d passes", comps, swaps, pass); else cs_answer("%d passes, %d comparisons", pass, comps);
    if(how == 0) cs_note("Bubble: next to each other compared and swapped; it stops after a pass without swaps. At most n(n - 1)/2 = %d comparisons", n * (n - 1) / 2);
    if(how == 1) cs_note("Shuttle: the next number moves back until it is in place. At most n(n - 1)/2 = %d comparisons", n * (n - 1) / 2);
    if(how >= 2) cs_note("Quick: numbers before the pivot to its left, the others to its right, in the order they were in");
    return true;
}

//--- Allocation, transportation -----------------------------------------------------------------------

static cs_sheet_t const s_cost = { "Costs", SH_COST, SK_GRID, 7, 7, "A|1", "row", "rows", NULL };
#define CN 8
#define NEVER 1000000000000LL
typedef struct { int r, c; num_t a[CN][CN]; char rn[CN][6], cn[CN][6]; } cost_t;
static bool read_cost(cost_t *q, bool gaps)
{
    cs_size(&s_cost, &q->r, &q->c);
    if(!q->r || !q->c) return cs_err("Fill in the costs", "OK on their row opens the table");
    for(int i = 0; i < q->r; i++) snprintf(q->rn[i], 6, "%s", cs_rname(&s_cost, i));
    for(int j = 0; j < q->c; j++) snprintf(q->cn[j], 6, "%s", cs_cname(&s_cost, j));
    for(int i = 0; i < q->r; i++) for(int j = 0; j < q->c; j++) {
        char const *s = cs_cellat(&s_cost, i, j);
        static char t[40];
        if((!s[0] || !strcmp(s, "-")) && gaps) { q->a[i][j] = NEVER; continue; }
        if(!dm_num(s, &q->a[i][j])) { snprintf(t, sizeof t, "Row %s, column %s:", q->rn[i], q->cn[j]); return cs_err(t, "a number"); }
    }
    return true;
}
static void show_cost(cost_t const *q, int n, uint8_t const *rl, uint8_t const *cl)
{
    cs_tab(n + 1);
    cs_cell(" ");
    for(int j = 0; j < n; j++) cs_cell(cl && cl[j] ? "%s|" : "%s", q->cn[j]);
    for(int i = 0; i < n; i++) { cs_cell(rl && rl[i] ? "%s-" : "%s", q->rn[i]); for(int j = 0; j < n; j++) if(q->a[i][j] > NEVER / 2) cs_cell("-"); else cs_cell("%s", dm_str(q->a[i][j])); }
    cs_tab_end();
}
static bool give(cost_t const *q, int n, int i, int8_t *row, uint8_t *seen)
{
    for(int j = 0; j < n; j++) if(!q->a[i][j] && !seen[j]) { seen[j] = 1; if(row[j] < 0 || give(q, n, row[j], row, seen)) { row[j] = (int8_t)i; return true; } }
    return false;
}
static cs_field_t const f_alloc[] = { { "Costs:", CF_SHEET, NULL, "", &s_cost }, { "Find", CF_CHOICE, "Least total (minimise)|Greatest total (maximise)", "0" } };
static bool run_alloc(void)
{
    cost_t *q = cs_mem((int)sizeof *q), *o = cs_mem((int)sizeof *o);
    if(!q || !o || !read_cost(q, true)) return false;
    int n = q->r > q->c ? q->r : q->c, real_r = q->r, real_c = q->c;
    for(int i = q->r; i < n; i++) { strcpy(q->rn[i], "dummy"); for(int j = 0; j < n; j++) q->a[i][j] = 0; }
    for(int j = q->c; j < n; j++) { strcpy(q->cn[j], "dummy"); for(int i = 0; i < n; i++) q->a[i][j] = 0; }
    *o = *q;
    int8_t row[CN];
    for(int say = 0; say < 2; say++) {                  /* the answer first, then the same with its working */
        *q = *o;
        if(say) {
            cs_working();
            if(real_r != real_c) cs_note("Not square: a dummy %s with zeros", real_r < real_c ? "row" : "column");
        }
        if(cs_opt(1)) {
            num_t top = 0;
            for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(q->a[i][j] < NEVER / 2 && q->a[i][j] > top) top = q->a[i][j];
            for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(q->a[i][j] < NEVER / 2) q->a[i][j] = top - q->a[i][j];
            if(say) { cs_note("To maximise: every number taken from the largest, %s", dm_str(top)); show_cost(q, n, NULL, NULL); }
        }
        for(int side = 0; side < 2; side++) {
            char t[160] = "";
            int k = 0;
            for(int i = 0; i < n; i++) {
                num_t m = NEVER * 2;
                for(int j = 0; j < n; j++) { num_t x = side ? q->a[j][i] : q->a[i][j]; if(x < m) m = x; }
                if(m > NEVER / 2) return cs_err(side ? "Nobody can do" : "Nothing to do for", side ? q->cn[i] : q->rn[i]);
                CS_APP(t, k, "%s%s: %s", k ? ", " : "", side ? q->cn[i] : q->rn[i], dm_str(m));
                for(int j = 0; j < n; j++) { num_t *x = side ? &q->a[j][i] : &q->a[i][j]; if(*x < NEVER / 2) *x -= m; }
            }
            if(say) { cs_note(side ? "Take the least of each column off it" : "Take the least of each row off it"); cs_say("%s", t); show_cost(q, n, NULL, NULL); }
        }
        for(int turn = 0; turn < 60; turn++) {
            int got = 0;
            memset(row, -1, sizeof row);
            for(int i = 0; i < n; i++) { uint8_t seen[CN] = { 0 }; got += give(q, n, i, row, seen); }
            if(got == n) { if(say) cs_say("%d lines are needed to cover every 0: optimal", n); break; }
            /* the fewest lines over all the zeros: rows not reached and columns reached from a row without a zero of its own */
            uint8_t rm[CN] = { 0 }, cm[CN] = { 0 }, rl[CN], own[CN] = { 0 };
            for(int j = 0; j < n; j++) if(row[j] >= 0) own[(int)row[j]] = 1;
            for(int i = 0; i < n; i++) rm[i] = !own[i];
            for(bool more = true; more; ) { more = false; for(int i = 0; i < n; i++) if(rm[i]) for(int j = 0; j < n; j++) if(!q->a[i][j] && !cm[j]) { cm[j] = 1; more = true; if(row[j] >= 0) rm[(int)row[j]] = 1; } }
            num_t m = NEVER * 2;
            for(int i = 0; i < n; i++) { rl[i] = !rm[i]; for(int j = 0; j < n; j++) if(rm[i] && !cm[j] && q->a[i][j] < m) m = q->a[i][j]; }
            if(m > NEVER / 2) return cs_err("It can't be done", "Too many places are not allowed");
            if(say) { cs_say("Only %d lines cover every 0 (rows with -, columns with |), %d are needed:", got, n); show_cost(q, n, rl, cm); cs_say("Least number not covered: %s. Off those not covered, onto those covered twice", dm_str(m)); }
            for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(q->a[i][j] < NEVER / 2) q->a[i][j] += rl[i] && cm[j] ? m : !rl[i] && !cm[j] ? -m : 0;
            if(say) show_cost(q, n, NULL, NULL);
        }
        num_t sum = 0;
        char t[200] = "", s[160] = "";
        int k = 0, z = 0;
        for(int i = 0; i < real_r; i++) for(int j = 0; j < n; j++) if(row[j] == i) {
            CS_APP(t, k, "%s%s: %s", k ? ", " : "", q->rn[i], j < real_c ? q->cn[j] : "none");
            if(j < real_c) { sum += o->a[i][j]; CS_APP(s, z, "%s%s", z ? " + " : "", dm_str(o->a[i][j])); }
        }
        if(say) { cs_say("A 0 for each: %s", t); cs_say("%s = %s", s, dm_str(sum)); }
        else { cs_answer("%s total: %s", cs_opt(1) ? "Greatest" : "Least", dm_str(sum)); cs_answer("%s", t); }
    }
    return true;
}

static cs_field_t const f_trans[] = { { "Costs:", CF_SHEET, NULL, "", &s_cost }, { "Supply (rows):", CF_WORD, NULL, "" }, { "Demand:", CF_WORD, NULL, "" } };
static void show_units(cost_t const *q, num_t x[CN][CN], uint8_t in[CN][CN], num_t const *s, num_t const *d)
{
    cs_tab(q->c + 2);
    cs_cell(" ");
    for(int j = 0; j < q->c; j++) cs_cell("%s", q->cn[j]);
    cs_cell("Supply");
    for(int i = 0; i < q->r; i++) { cs_cell("%s", q->rn[i]); for(int j = 0; j < q->c; j++) cs_cell("%s", in[i][j] ? dm_str(x[i][j]) : " "); cs_cell("%s", dm_str(s[i])); }
    cs_cell("Demand");
    for(int j = 0; j < q->c; j++) cs_cell("%s", dm_str(d[j]));
    cs_cell(" ");
    cs_tab_end();
}
static num_t total(cost_t const *q, num_t x[CN][CN]) { num_t t = 0; for(int i = 0; i < q->r; i++) for(int j = 0; j < q->c; j++) t += q->a[i][j] * x[i][j] / 1000; return t; }
static bool run_trans(void)
{
    cost_t *q = cs_mem((int)sizeof *q);
    num_t (*x)[CN] = cs_mem((int)sizeof(num_t[CN][CN]));
    uint8_t (*in)[CN] = cs_mem(CN * CN);
    num_t s[CN], d[CN], ss = 0, dd = 0;
    char it[CN][20];
    if(!q || !x || !in || !read_cost(q, false)) return false;
    for(int e = 0; e < 2; e++) {
        int want = e ? q->c : q->r, k = cs_list(cs_txt(1 + e), it, CN);
        if(k != want) return cs_err(e ? "Demand: one number a column" : "Supply: one number a row", "e.g. 20,15,30");
        for(int i = 0; i < k; i++) if(!dm_num(it[i], e ? &d[i] : &s[i]) || (e ? d[i] : s[i]) < 0) return cs_err("Not a number:", it[i]); else if(e) dd += d[i]; else ss += s[i];
    }
    if(ss != dd) {
        if(ss > dd) { strcpy(q->cn[q->c], "dummy"); d[q->c] = ss - dd; for(int i = 0; i < q->r; i++) q->a[i][q->c] = 0; q->c++; }
        else { strcpy(q->rn[q->r], "dummy"); s[q->r] = dd - ss; for(int j = 0; j < q->c; j++) q->a[q->r][j] = 0; q->r++; }
    }
    int r = q->r, c = q->c;
    for(int say = 0; say < 2; say++) {
        num_t a[CN], b[CN];
        memcpy(a, s, sizeof a); memcpy(b, d, sizeof b);
        memset(x, 0, sizeof(num_t[CN][CN])); memset(in, 0, CN * CN);
        if(say) {
            cs_working();
            if(ss != dd) cs_note("Supply %s, demand %s: a dummy %s takes the difference, at cost 0", dm_str(ss), dm_str(dd), ss > dd ? "column" : "row");
        }
        for(int i = 0, j = 0; i < r && j < c; ) {           /* from the north-west corner */
            num_t m = a[i] < b[j] ? a[i] : b[j];
            x[i][j] = m; in[i][j] = 1;
            a[i] -= m; b[j] -= m;
            if(i == r - 1 && j == c - 1) break;
            if((!a[i] && i < r - 1 && (b[j] || j == c - 1)) || (!a[i] && !b[j] && i < r - 1)) i++; else j++;
        }
        if(say) { cs_note("North-west corner method"); show_units(q, x, in, s, d); cs_say("Cost: %s. %d cells are used: %d rows + %d columns - 1", dm_str(total(q, x)), r + c - 1, r, c); }
        for(int turn = 0; turn < 40; turn++) {
            num_t R[CN], K[CN];
            uint8_t hr[CN] = { 1 }, hk[CN] = { 0 };
            R[0] = 0;
            for(bool more = true; more; ) { more = false; for(int i = 0; i < r; i++) for(int j = 0; j < c; j++) if(in[i][j] && hr[i] != hk[j]) { if(hr[i]) { K[j] = q->a[i][j] - R[i]; hk[j] = 1; } else { R[i] = q->a[i][j] - K[j]; hr[i] = 1; } more = true; } }
            int ei = -1, ej = -1;
            num_t worst = 0;
            for(int i = 0; i < r; i++) for(int j = 0; j < c; j++) if(!in[i][j]) { num_t v = q->a[i][j] - R[i] - K[j]; if(turn < 25 ? v < worst : v < 0 && ei < 0) { worst = v; ei = i; ej = j; } }
            if(say) {
                cs_note("Shadow costs (R + K = cost in the cells used), then improvement indices cost - R - K");
                cs_tab(c + 2);
                cs_cell(" ");
                for(int j = 0; j < c; j++) cs_cell("%s", q->cn[j]);
                cs_cell("R");
                for(int i = 0; i < r; i++) { cs_cell("%s", q->rn[i]); for(int j = 0; j < c; j++) if(in[i][j]) cs_cell("x"); else cs_cell(i == ei && j == ej ? "[%s]" : "%s", dm_str(q->a[i][j] - R[i] - K[j])); cs_cell("%s", dm_str(R[i])); }
                cs_cell("K");
                for(int j = 0; j < c; j++) cs_cell("%s", dm_str(K[j]));
                cs_cell(" ");
                cs_tab_end();
            }
            if(ei < 0) { if(say) cs_say("No negative index: optimal"); break; }
            /* the way round: from the entering cell along its row and columns by cells in use (the tree has one way) */
            int8_t pr[2 * CN], q_[2 * CN];
            int h = 0, t = 0;
            memset(pr, -1, sizeof pr);
            q_[t++] = (int8_t)ei; pr[ei] = (int8_t)ei;
            while(h < t && pr[CN + ej] < 0) {
                int u = q_[h++];
                for(int v = 0; v < (u < CN ? c : r); v++) { int w = u < CN ? CN + v : v; if((u < CN ? in[u][v] : in[v][u - CN]) && pr[w] < 0) { pr[w] = (int8_t)u; q_[t++] = (int8_t)w; } }
            }
            int path[2 * CN], np = 0;
            for(int u = CN + ej; ; u = pr[u]) { path[np++] = u; if(u == ei) break; }
            /* path: the column, then row, column ... to the row: cells between neighbours, the first one loses */
            num_t th = NEVER;
            int oi = -1, oj = -1;
            char w[200] = "";
            int kw = 0;
            CS_APP(w, kw, "%s%s +", q->rn[ei], q->cn[ej]);
            for(int z = 0; z + 1 < np; z++) { int i = path[z] < CN ? path[z] : path[z + 1], j = (path[z] < CN ? path[z + 1] : path[z]) - CN; CS_APP(w, kw, ", %s%s %s", q->rn[i], q->cn[j], z & 1 ? "+" : "-"); if(!(z & 1) && x[i][j] < th) { th = x[i][j]; oi = i; oj = j; } }
            for(int z = 0; z + 1 < np; z++) { int i = path[z] < CN ? path[z] : path[z + 1], j = (path[z] < CN ? path[z + 1] : path[z]) - CN; x[i][j] += z & 1 ? th : -th; }
            x[ei][ej] = th; in[ei][ej] = 1; in[oi][oj] = 0;
            if(say) {
                cs_say("Entering cell %s%s, the most negative. Stepping-stone route: %s", q->rn[ei], q->cn[ej], w);
                cs_say("Move %s; %s%s leaves", dm_str(th), q->rn[oi], q->cn[oj]);
                show_units(q, x, in, s, d);
                cs_say("Cost: %s", dm_str(total(q, x)));
            }
        }
        if(!say) {
            cs_answer("Least cost: %s", dm_str(total(q, x)));
            char w[260] = "";
            int k = 0;
            for(int i = 0; i < r; i++) for(int j = 0; j < c; j++) if(x[i][j] && strcmp(q->rn[i], "dummy") && strcmp(q->cn[j], "dummy")) CS_APP(w, k, "%s%s to %s: %s", k ? ", " : "", q->rn[i], q->cn[j], dm_str(x[i][j]));
            cs_answer("%s", w);
        }
    }
    return true;
}

//--- Dynamic programming ------------------------------------------------------------------------------

static cs_field_t const f_dp[] = { { "Arcs:", CF_SHEET, NULL, "", &dm_arcs }, { "Route", CF_CHOICE, "Shortest|Longest|Minimax: least worst|Maximin: best weakest", "0" }, { "Start=", CF_NODES, NULL, "" }, { "End=", CF_NODES, NULL, "" } };
/* the best routes, by the best actions: count, and the text of those after the first */
static void dp_ways(net_t const *g, int8_t const best[DN][DN], int i, int en, char *way, int len, int *count, char *out, int size)
{
    int z = (int)strlen(g->name[i]) + 2;
    if(len + z >= 100) return;
    len += snprintf(way + len, 100 - len, "%s%s", len ? dm_sep(g) : "", g->name[i]);
    if(i == en) {
        int k = (int)strlen(out);
        if((*count)++ && *count <= 4) snprintf(out + k, size - k, "%s%s", k ? ", " : "", way);
        return;
    }
    for(int j = 0; j < g->n && *count < 20; j++) if(best[i][j]) { dp_ways(g, best, j, en, way, len, count, out, size); way[len] = 0; }
}
static bool run_dp(void)
{
    net_t *g = cs_mem((int)sizeof *g);
    if(!g || !dm_net(g, 2)) return false;
    int how = cs_opt(1), n = g->n, st = -1, en = -1, stage[DN], to[DN];
    num_t f[DN];
    int8_t (*best)[DN] = cs_mem(DN * DN);
    if(!best) return false;
    for(int e = 0; e < 2; e++) {
        int *v = e ? &en : &st;
        if(cs_txt(2 + e)[0]) { if(dm_list(g, cs_txt(2 + e), v, 1) < 1) return false; continue; }
        for(int i = 0; i < n; i++) { bool any = false; for(int j = 0; j < g->m; j++) any |= (e ? g->arc[j].a : g->arc[j].b) == i; if(!any) { if(*v >= 0) return cs_err(e ? "More than one end" : "More than one start", "Type which"); *v = i; } }
        if(*v < 0) return cs_err(e ? "Type the end" : "Type the start", NULL);
    }
    /* stage: the most arcs to the end */
    for(int i = 0; i < n; i++) stage[i] = i == en ? 0 : -1;
    for(int k = 0; k <= n; k++) { bool more = false; for(int j = 0; j < g->m; j++) { arc_t *a = &g->arc[j]; if(a->a != en && stage[a->b] >= 0 && stage[a->a] < stage[a->b] + 1) { stage[a->a] = stage[a->b] + 1; more = true; } } if(!more) break; if(k == n) return cs_err("The arcs go round in a circle", "They must go from stage to stage"); }
    if(stage[st] < 1) return cs_err("There is no way from start to end", NULL);
    f[en] = how == 2 ? 0 : how == 3 ? NEVER : 0;
    cs_tab(5);
    cs_cell("Stage"); cs_cell("State"); cs_cell("Action"); cs_cell(how == 2 ? "Route max" : how == 3 ? "Route min" : "Value"); cs_cell(" ");
    for(int s = 1; s <= stage[st]; s++) for(int i = 0; i < n; i++) if(stage[i] == s && (s < stage[st] || i == st)) {
        for(int pass = 0; pass < 2; pass++) for(int j = 0, first = 1; j < g->m; j++) {
            arc_t *a = &g->arc[j];
            if(a->a != i || stage[a->b] < 0) continue;
            num_t v = how < 2 ? a->w + f[a->b] : how == 2 ? (a->w > f[a->b] ? a->w : f[a->b]) : a->w < f[a->b] ? a->w : f[a->b];
            if(!pass) { if(first || (how == 0 || how == 2 ? v < f[i] : v > f[i])) { f[i] = v; to[i] = a->b; } first = 0; continue; }
            if(first) { cs_cell("%d", s); cs_cell("%s", g->name[i]); } else { cs_cell(" "); cs_cell(" "); }
            first = 0;
            cs_cell("%s%s%s", g->name[i], dm_sep(g), g->name[a->b]);
            if(a->b == en) cs_cell("%s", dm_str(v)); else if(how < 2) cs_cell("%s + %s = %s", dm_str(a->w), dm_str(f[a->b]), dm_str(v)); else cs_cell("%s(%s, %s) = %s", how == 2 ? "max" : "min", dm_str(a->w), dm_str(f[a->b]), dm_str(v));
            cs_cell(v == f[i] ? "*" : " ");
            if(v == f[i]) best[i][a->b] = 1;
        }
    }
    char t[120] = "";
    int k = 0;
    for(int i = st; ; i = to[i]) { CS_APP(t, k, "%s%s", k ? dm_sep(g) : "", g->name[i]); if(i == en) break; }
    cs_answer("%s route: %s, %s", how == 0 ? "Shortest" : how == 1 ? "Longest" : how == 2 ? "Minimax" : "Maximin", t, dm_str(f[st]));
    char way[100] = "", more[200] = "";
    int ways = 0;
    dp_ways(g, (int8_t const (*)[DN])best, st, en, way, 0, &ways, more, sizeof more);
    if(ways > 1) cs_answer("%s: %s%s", ways > 2 ? "As good" : "Just as good", more, ways > 4 ? ", ..." : "");
    cs_working();
    cs_note("From the end back: * the best action in each state");
    cs_tab_end();
    cs_note("Stage: arcs still to go. Bellman: a part of the best route is itself the best");
    return true;
}

//--- Decision trees -----------------------------------------------------------------------------------

static cs_sheet_t const s_tree = { "Branches", SH_TREE, SK_ROWS, 40, 4, "LFrom|LTo|NChance|NPay-off", "branch", "branches", NULL };
static cs_field_t const f_tree[] = { { "Branches:", CF_SHEET, NULL, "", &s_tree }, { "Best is the", CF_CHOICE, "greatest|least (costs)", "0" } };
typedef struct { int n, m; char name[40][6]; struct { int a, b; rat_t p, v; bool chance; } br[40]; rat_t val[40]; int best[40]; bool done[40]; } tree_t;
static int t_node(tree_t *t, char const *s) { for(int i = 0; i < t->n; i++) if(!strcmp(t->name[i], s)) return i; if(t->n >= 40) return -1; snprintf(t->name[t->n], 6, "%s", s); return t->n++; }
/* money and chances: as a decimal where it ends within 6 places */
static char *rat_dec(rat_t v)
{
    static char t[16][44];
    static int k;
    long long ten = 1;
    int p = 0;
    while(p < 6 && ten % v.d) { ten *= 10; p++; }
    if(!p || ten % v.d || v.n > 1000000000000LL || v.n < -1000000000000LL) return rat_str(v);
    char *o = t[k++ & 15];
    long long n = (v.n < 0 ? -v.n : v.n) * (ten / v.d);
    int z = snprintf(o, 44, "%s%lld.", v.n < 0 ? "-" : "", n / ten);
    for(n %= ten; p; p--) { ten /= 10; o[z++] = (char)('0' + n / ten); n %= ten; }
    o[z] = 0;
    return o;
}
static bool run_tree(void)
{
    tree_t *t = cs_mem((int)sizeof *t);
    int nr, nc;
    rat_lost = false;
    if(!t) return false;
    cs_size(&s_tree, &nr, &nc);
    for(int r = 0; r < nr; r++) {
        char const *a = cs_cellat(&s_tree, r, 0), *b = cs_cellat(&s_tree, r, 1), *p = cs_cellat(&s_tree, r, 2), *v = cs_cellat(&s_tree, r, 3);
        static char e[24];
        snprintf(e, sizeof e, "Row %d:", r + 1);
        if(!a[0] && !b[0]) continue;
        if(!a[0] || !b[0]) return cs_err(e, "From and To: a letter each");
        int k = t->m++;
        t->br[k].a = t_node(t, a); t->br[k].b = t_node(t, b);
        t->br[k].chance = p[0] != 0;
        if(t->br[k].a < 0 || t->br[k].b < 0) return cs_err("Too many nodes", NULL);
        if(!rat_read(p, &t->br[k].p) || t->br[k].p.n < 0) return cs_err(e, "Chance: a probability");
        if(!rat_read(v, &t->br[k].v)) return cs_err(e, "Pay-off: a number");
    }
    if(!t->m) return cs_err("No branches typed yet", "A chance: a branch with a probability");
    for(int i = 0; i < t->n; i++) {
        int c = 0, k = 0, into = 0;
        rat_t s = { 0, 1 };
        for(int j = 0; j < t->m; j++) { if(t->br[j].a == i) { k++; c += t->br[j].chance; s = rat_add(s, t->br[j].p); } if(t->br[j].b == i) into++; }
        if(into > 1) return cs_err("Two branches end at one node:", t->name[i]);
        if(c && c < k) return cs_err("Some of its branches have a chance:", t->name[i]);
        if(c && rat_cmp(s, (rat_t){ 1, 1 })) { static char m[60]; snprintf(m, sizeof m, "%s: they add up to %s", t->name[i], rat_dec(s)); return cs_err("Chances must add up to 1", m); }
        t->val[i] = (rat_t){ 0, 1 };
        t->best[i] = -1;
        t->done[i] = !k;
    }
    cs_tab(4);
    cs_cell("Node"); cs_cell("Kind"); cs_cell("Working"); cs_cell("Value");
    int root = -1;
    for(int left = t->n; left; ) {
        int was = left;
        left = 0;
        for(int i = 0; i < t->n; i++) if(!t->done[i]) {
            bool ok = true, chance = false, first = true;
            char w[200] = "";
            int k = 0;
            for(int j = 0; j < t->m; j++) if(t->br[j].a == i && !t->done[t->br[j].b]) ok = false;
            if(!ok) { left++; continue; }
            for(int j = 0; j < t->m; j++) if(t->br[j].a == i) {
                rat_t v = rat_add(t->br[j].v, t->val[t->br[j].b]);
                chance = t->br[j].chance;
                if(chance) { t->val[i] = rat_add(t->val[i], rat_mul(t->br[j].p, v)); CS_APP(w, k, "%s%s x %s", k ? " + " : "", rat_dec(t->br[j].p), rat_dec(v)); }
                else { int c = first ? 1 : rat_cmp(v, t->val[i]) * (cs_opt(1) ? -1 : 1); if(c > 0) { t->val[i] = v; t->best[i] = t->br[j].b; } CS_APP(w, k, "%s%s: %s", k ? ", " : "", t->name[t->br[j].b], rat_dec(v)); }
                first = false;
            }
            t->done[i] = true;
            root = i;
            cs_cell("%s", t->name[i]); cs_cell(chance ? "chance" : "decision"); cs_cell("%s", w);
            if(chance) cs_cell("%s", rat_dec(t->val[i])); else cs_cell("%s, choose %s", rat_dec(t->val[i]), t->name[t->best[i]]);
        }
        if(left == was) return cs_err("The branches go round in a circle", NULL);
    }
    cs_answer("Expected monetary value: %s", rat_dec(t->val[root]));
    char w[160] = "";
    int k = 0;
    for(int i = 0; i < t->n; i++) if(t->best[i] >= 0) CS_APP(w, k, "%sat %s choose %s", k ? ", " : "", t->name[i], t->name[t->best[i]]);
    if(k) cs_answer("%s", w);
    cs_working();
    cs_note("From the ends back: at a chance node the expected value, at a decision node the best");
    cs_tab_end();
    return !rat_lost || cs_err("The numbers are too long", NULL);
}

#define EX_COST "=A:B:C|1:2:3/8:6:7/5:9:4/6:7:8"
static cs_tool_t const tools[] = {
    { "Bin Packing", "Bin Packing", "bin packing first fit decreasing full bin lower bound number of bins lengths cut", 3, f_bin, run_bin, NULL, NULL, "8,7,14,9,6,9,5,15,6,7,8;;20" },
    { "Quick Sort, Shuttle Sort", "Sorting", "quick sort quicksort shuttle sort bubble sort pivot pass comparisons swaps descending ascending order", 3, f_sort, run_sort, NULL, NULL, "9,4,12,7,3,10,6;2;0", .list = "Sorting" },
    { "Allocation, Hungarian", "Allocation", "allocation hungarian algorithm assignment workers tasks reduce rows columns opportunity cost", 2, f_alloc, run_alloc, NULL, NULL, EX_COST ";0", .list = "Allocation" },
    { "Transportation", "Transportation", "transportation problem north west corner stepping stone shadow costs improvement indices supply demand", 3, f_trans, run_trans, NULL, NULL, EX_COST ";20,30,25;25,30,20" },
    { "Dynamic Programming", "Dynamic Programming", "dynamic programming stage state action minimax maximin bellman longest shortest route", 4, f_dp, run_dp, NULL, NULL, "S:A:4/S:B:3/A:C:5/A:D:2/B:C:6/B:D:7/C:T:3/D:T:8;0;;", .list = "Dynamic Prog." },
    { "Decision Tree, EMV", "Decision Tree", "decision tree expected monetary value emv utility chance node decision node", 2, f_tree, run_tree, NULL, NULL, "A:B/A:C/B:D:0.6:50/B:E:0.4:-20/C:F:0.3:90/C:G:0.7:-5;0" },
};
cs_topic_t const dm_more = { "Other Boards: Decision", (int)(sizeof tools / sizeof *tools), tools, .list = "Other Boards" };
CS_KEEP(dm_more);
