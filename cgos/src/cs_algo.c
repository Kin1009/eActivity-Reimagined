/* CG100+: Computer Science > Algorithms (cs.h): AQA's standard algorithms (7517, 4.3) step by step on the student's own data.
   The graph (nodes, edges, neighbours in alphabetical order) is read by graph_read and kept in one struct, for anything else
   that walks a network. */
#include "cs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_(x) (int)(sizeof x / sizeof *x)

typedef char item_t[20];
static bool all_num;
static bool numeric(item_t *v, int n) { long x; for(int i = 0; i < n; i++) if(!cs_int(v[i], &x)) return false; return true; }
static int cmp(char const *a, char const *b)
{
    if(all_num) { long x, y; cs_int(a, &x); cs_int(b, &y); return x < y ? -1 : x > y; }
    int c = strcmp(a, b);
    return c < 0 ? -1 : c > 0;
}
static char *join(item_t *v, int n, char *out, int size)
{
    int k = 0;
    out[0] = 0;
    for(int i = 0; i < n; i++) { int m = snprintf(out + k, size - k, "%s%s", i ? ", " : "", v[i]); k += m; if(k >= size) break; }
    return out;
}
#define NITEM 24
static item_t *items(int i, int *n, int least)
{
    item_t *v = cs_mem(NITEM * (int)sizeof *v);
    if(!v) return NULL;
    *n = cs_list(cs_txt(i), v, NITEM);
    if(*n < least) { cs_err(*n < 0 ? "At most 24 items" : "Type the list,", *n < 0 ? "19 letters or digits each" : "with commas: 7,3,9,1"); return NULL; }
    for(int k = 0; k < *n; k++) if(!v[k][0]) { cs_err("An item is empty:", "two commas together"); return NULL; }
    all_num = numeric(v, *n);
    return v;
}

//--- Sorting ------------------------------------------------------------------------------------------

static cs_field_t const f_sort[] = { { "List:", CF_WORD, NULL, "" }, { "Sort", CF_CHOICE, "Bubble Sort|Merge Sort", "0" }, { "Show", CF_CHOICE, "After Each Pass|Every Comparison", "0" } };
static bool s_sort(int i) { return i != 2 || cs_opt(1) == 0; }
static void merge_level(item_t *v, int from, int n, int *cut, int depth)     /* cut[d]: a bit for each place a list starts at depth d */
{
    if(depth > 5) return;
    cut[depth] |= 1 << from;
    if(n < 2) { for(int d = depth + 1; d < 6; d++) cut[d] |= 1 << from; return; }
    merge_level(v, from, n / 2, cut, depth + 1);
    merge_level(v, from + n / 2, n - n / 2, cut, depth + 1);
}
static void lists_line(item_t *v, int n, int cut)
{
    static char t[420];
    int k = 0;
    for(int i = 0; i < n; i++) CS_APP(t, k, "%s%s", cut >> i & 1 ? (i ? "] [" : "[") : ", ", v[i]);
    CS_APP(t, k, "]");
    cs_say("%s", t);
}
static bool run_sort(void)
{
    int n;
    item_t *v = items(0, &n, 1);
    static char t[420];
    if(!v) return false;
    if(cs_opt(1)) {
        int cut[6] = { 0 }, d = 0;
        merge_level(v, 0, n, cut, 0);
        while(d < 5 && cut[d] != (1 << n) - 1) d++;
        item_t *o = cs_mem(NITEM * (int)sizeof *o), *w = o ? cs_mem(NITEM * (int)sizeof *w) : NULL;
        if(!w) return false;
        memcpy(o, v, n * sizeof *v);
        cs_working();
        cs_note("Split in half until each list has one item:");
        for(int i = 0; i <= d; i++) lists_line(v, n, cut[i]);
        cs_note("Merge pairs: take the smaller front item each time:");
        int total = 0;
        for(int l = d - 1; l >= 0; l--) {
            for(int a = 0; a < n; ) {                                      /* the list from a to e at this level: its two halves are in order */
                int e = a + 1;
                while(e < n && !(cut[l] >> e & 1)) e++;
                int m = a + 1;
                while(m < e && !(cut[l + 1] >> m & 1)) m++;
                int i = a, j = m, k = a;
                while(i < m && j < e) { total++; if(cmp(o[j], o[i]) < 0) strcpy(w[k++], o[j++]); else strcpy(w[k++], o[i++]); }
                while(i < m) strcpy(w[k++], o[i++]);
                while(j < e) strcpy(w[k++], o[j++]);
                a = e;
            }
            memcpy(o, w, n * sizeof *o);
            lists_line(o, n, cut[l]);
        }
        cs_answer("%s", join(o, n, t, sizeof t));
        cs_note("%d comparisons. Merge sort: O(n log n), needs extra memory for the lists", total);
        return true;
    }
    bool each = cs_opt(2);
    int swaps = 0, comps = 0;
    cs_tab(n + (each ? 2 : 3));
    cs_cell("Pass");
    if(each) cs_cell("Compare");
    for(int i = 0; i < n; i++) cs_cell("[%d]", i);
    if(!each) { cs_cell("Compared"); cs_cell("Swaps"); }
    cs_cell("0");
    if(each) cs_cell(" ");
    for(int i = 0; i < n; i++) cs_cell("%s", v[i]);
    if(!each) { cs_cell(" "); cs_cell(" "); }
    int pass = 0;
    bool swapped = true;
    for(int last = n - 1; swapped && last > 0; last--) {
        swapped = false;
        pass++;
        int s = 0;
        for(int i = 0; i < last; i++) {
            comps++;
            bool sw = cmp(v[i], v[i + 1]) > 0;
            if(each) snprintf(t, sizeof t, "%s,%s%s", v[i], v[i + 1], sw ? " swap" : "");
            if(sw) { item_t x; strcpy(x, v[i]); strcpy(v[i], v[i + 1]); strcpy(v[i + 1], x); s++; swapped = true; }
            if(each) { cs_cell("%d", pass); cs_cell("%s", t); for(int j = 0; j < n; j++) cs_cell("%s", v[j]); }
        }
        swaps += s;
        if(!each) { cs_cell("%d", pass); for(int j = 0; j < n; j++) cs_cell("%s", v[j]); cs_cell("%d", last); cs_cell("%d", s); }
    }
    cs_answer("%s", join(v, n, t, sizeof t));
    cs_tab_end();
    cs_say("%d passes, %d comparisons, %d swaps", pass, comps, swaps);
    cs_note("Each pass compares neighbours and swaps them if they are the wrong way round; the largest left goes to the end, so the next pass is one shorter");
    cs_note("It stops after a pass with no swaps. Bubble sort: O(n%s)", "\xe5\xc2");
    return true;
}

//--- Searching ----------------------------------------------------------------------------------------

static cs_field_t const f_search[] = { { "List:", CF_WORD, NULL, "" }, { "Find=", CF_WORD, NULL, "" }, { "Search", CF_CHOICE, "Binary Search|Linear Search", "0" },
    { "First Position", CF_CHOICE, "0|1", "0" } };
static bool run_search(void)
{
    int n, base = cs_opt(3);
    item_t *v = items(0, &n, 1);
    if(!v) return false;
    item_t f[2];
    if(cs_list(cs_txt(1), f, 2) != 1) return cs_err("Find: one item", NULL);
    long x;
    if(all_num && !cs_int(f[0], &x)) all_num = false;
    int at = -1, comps = 0;
    if(cs_opt(2)) {
        for(int i = 0; i < n && at < 0; i++) { comps++; if(!cmp(v[i], f[0])) at = i; }
        cs_answer(at >= 0 ? "Found at position %d" : "Not in the list", at + base);
        cs_tab(3);
        cs_cell("Position"); cs_cell("Item"); cs_cell("= %s?", f[0]);
        for(int i = 0; i < comps; i++) { cs_cell("%d", i + base); cs_cell("%s", v[i]); cs_cell(i == at ? "yes: stop" : "no"); }
        cs_tab_end();
        cs_say("%d compared", comps);
        cs_note("Linear search: O(n), at most %d here. The list can be in any order", n);
        return true;
    }
    for(int i = 1; i < n; i++) if(cmp(v[i - 1], v[i]) > 0) {
        static char m[60];
        snprintf(m, sizeof m, "%s comes before %s: sort it first", v[i - 1], v[i]);
        return cs_err("Binary search: a list in order", m);
    }
    int lo = 0, hi = n - 1;
    cs_tab(5);
    cs_cell("Low"); cs_cell("High"); cs_cell("Mid"); cs_cell("Item"); cs_cell("%s is", f[0]);
    while(lo <= hi && at < 0) {
        int mid = (lo + hi + 2 * base) / 2 - base, c = cmp(f[0], v[mid]);
        comps++;
        cs_cell("%d", lo + base); cs_cell("%d", hi + base); cs_cell("%d", mid + base); cs_cell("%s", v[mid]);
        cs_cell(!c ? "found" : c < 0 ? "lower: High=Mid-1" : "higher: Low=Mid+1");
        if(!c) at = mid; else if(c < 0) hi = mid - 1; else lo = mid + 1;
    }
    cs_answer(at >= 0 ? "Found at position %d" : "Not in the list", at + base);
    cs_tab_end();
    if(at < 0) cs_say("Low is past High: it is not there");
    int most = 0;
    while((1 << most) <= n) most++;
    cs_say("%d item%s looked at", comps, comps == 1 ? "" : "s");
    cs_note("Mid = (Low + High) DIV 2. Each step halves what is left: O(log n), at most %d for %d items", most, n);
    return true;
}

//--- Graphs -------------------------------------------------------------------------------------------

#define NODE 16
typedef struct { int n; char name[NODE][6]; int32_t w[NODE][NODE]; bool weighted, directed; } graph_t;      /* w: -1 no edge */
static int node(graph_t *g, char const *s, int n)
{
    if(n < 1 || n > 5) return -1;
    for(int i = 0; i < g->n; i++) if((int)strlen(g->name[i]) == n && !strncmp(g->name[i], s, n)) return i;
    if(g->n == NODE) return -1;
    memcpy(g->name[g->n], s, n);
    g->name[g->n][n] = 0;
    return g->n++;
}
/* "AB4,AC2,BC" (nodes of one letter) or "S1-S2=4" */
static bool graph_read(graph_t *g, char const *s, bool directed)
{
    memset(g, 0, sizeof *g);
    g->directed = directed;
    int32_t (*w)[NODE] = g->w;
    for(int i = 0; i < NODE; i++) for(int j = 0; j < NODE; j++) w[i][j] = -1;
    int k = 0, plain = 0;
    while(1) {
        while(*s == ' ') s++;
        if(!*s) break;
        char e[24];
        int n = (int)strcspn(s, ",");
        if(n > 23) return cs_err("Edges: AB4,AC2,BD", "two letters, then the distance");
        memcpy(e, s, n); e[n] = 0;
        while(n && e[n - 1] == ' ') e[--n] = 0;
        s += strcspn(s, ",");
        if(*s) s++;
        if(!n) continue;
        k++;
        char const *d = strchr(e, '-'), *tail;
        int a, b;
        if(d) { int m = (int)strcspn(d + 1, "= "); a = node(g, e, (int)(d - e)); b = node(g, d + 1, m); tail = d + 1 + m; }
        else { a = e[0] >= 'A' && n > 1 && e[1] >= 'A' ? node(g, e, 1) : -1; b = a < 0 ? -1 : node(g, e + 1, 1); tail = e + 2; }
        if(a < 0 || b < 0 || a == b) {
            static char m[60];
            if(g->n == NODE) snprintf(m, sizeof m, "At most %d nodes", NODE);
            else snprintf(m, sizeof m, "%s", e);
            return cs_err(g->n == NODE ? "Too many" : "Two letters, then the distance:", m);
        }
        while(*tail == ' ' || *tail == '=' || *tail == ',') tail++;
        long v = 1;
        if(*tail) { if(!cs_int(tail, &v) || v < 0 || v > 1000000) return cs_err("Distance: a whole number", e); }
        else plain++;
        g->w[a][b] = (int32_t)v;
        if(!directed) g->w[b][a] = (int32_t)v;
    }
    if(!k) return cs_err("Edges: AB4,AC2,BD", "two letters, then the distance");
    if(plain && plain < k) return cs_err("Some edges have a distance", "and some have none");
    g->weighted = !plain;
    /* the names in order: neighbours are visited alphabetically */
    for(int i = 0; i < g->n; i++) for(int j = i + 1; j < g->n; j++) if(strcmp(g->name[i], g->name[j]) > 0) {
        char t[6]; strcpy(t, g->name[i]); strcpy(g->name[i], g->name[j]); strcpy(g->name[j], t);
        for(int q = 0; q < NODE; q++) { int32_t x = g->w[i][q]; g->w[i][q] = g->w[j][q]; g->w[j][q] = x; }
        for(int q = 0; q < NODE; q++) { int32_t x = g->w[q][i]; g->w[q][i] = g->w[q][j]; g->w[q][j] = x; }
    }
    return true;
}
static cs_field_t const f_graph[] = { { "Edges:", CF_WORD, NULL, "" }, { "More:", CF_WORD, NULL, "" }, { "Graph", CF_CHOICE, "Undirected|Directed (arrows)", "0" },
    { "Do", CF_CHOICE, "Dijkstra, Shortest Path|Breadth-First|Depth-First|Adjacency Matrix, List", "0" }, { "Start=", CF_WORD, NULL, "A" }, { "End=", CF_WORD, NULL, "" } };
static bool s_graph(int i) { return i == 4 ? cs_opt(3) != 3 : i == 5 ? cs_opt(3) != 3 : true; }

static void path_text(graph_t const *g, int const *from, int to, char *out, int size)
{
    int p[NODE], n = 0, k = 0;
    for(int i = to; i >= 0 && n < NODE; i = from[i]) p[n++] = i;
    out[0] = 0;
    while(n--) k += snprintf(out + k, k < size ? size - k : 0, "%s%s", k ? " " CS_ARROW " " : "", g->name[p[n]]);
}
static void dfs(graph_t const *g, int at, int *seen, int *order, int *n, int *from, int *stack, int depth)
{
    seen[at] = 1;
    stack[depth] = at;
    order[(*n)++] = at;
    char t[120] = "", v[120] = "";
    int k = 0, m = 0;
    for(int i = 0; i <= depth; i++) CS_APP(t, k, "%s%s", k ? " " : "", g->name[stack[i]]);
    for(int i = 0; i < *n; i++) CS_APP(v, m, "%s%s", m ? " " : "", g->name[order[i]]);
    cs_cell("%s", g->name[at]); cs_cell("%s", t); cs_cell("%s", v);
    for(int j = 0; j < g->n; j++) if(g->w[at][j] >= 0 && !seen[j]) { from[j] = at; dfs(g, j, seen, order, n, from, stack, depth + 1); }
}
static bool run_graph(void)
{
    graph_t *g = cs_mem((int)sizeof *g);
    if(!g) return false;
    static char all[2 * CS_VLEN + 2], t[200];
    snprintf(all, sizeof all, "%s,%s", cs_txt(0), cs_txt(1));
    if(!graph_read(g, all, cs_opt(2))) return false;
    int todo = cs_opt(3), n = g->n, from[NODE], order[NODE], no = 0, seen[NODE] = { 0 };
    if(todo == 3) {
        cs_note("Adjacency matrix%s", g->directed ? " (from the row to the column)" : "");
        cs_tab(n + 1);
        cs_cell(" ");
        for(int i = 0; i < n; i++) cs_cell("%s", g->name[i]);
        for(int i = 0; i < n; i++) {
            cs_cell("%s", g->name[i]);
            for(int j = 0; j < n; j++) if(g->w[i][j] >= 0) cs_cell("%ld", (long)g->w[i][j]); else cs_cell("%s", g->weighted ? "-" : "0");
        }
        cs_tab_end();
        cs_note("Adjacency list");
        cs_tab(2);
        cs_cell("Node"); cs_cell(g->weighted ? "Neighbours, distance" : "Neighbours");
        for(int i = 0; i < n; i++) {
            int k = 0;
            t[0] = 0;
            for(int j = 0; j < n; j++) if(g->w[i][j] >= 0) { if(g->weighted) CS_APP(t, k, "%s%s,%ld", k ? "; " : "", g->name[j], (long)g->w[i][j]); else CS_APP(t, k, "%s%s", k ? ", " : "", g->name[j]); }
            cs_cell("%s", g->name[i]); cs_cell("%s", t);
        }
        cs_tab_end();
        cs_note("Matrix: quick to see if an edge is there, but room for every pair. List: only the edges there are, better for a sparse graph (few edges)");
        return true;
    }
    int st = -1, en = -1;
    for(int i = 0; i < n; i++) { if(!strcmp(g->name[i], cs_txt(4))) st = i; if(!strcmp(g->name[i], cs_txt(5))) en = i; }
    if(st < 0) return cs_err("Start: one of the nodes", NULL);
    if(en < 0 && cs_txt(5)[0]) return cs_err("End: one of the nodes", "(empty: all of them)");
    for(int i = 0; i < n; i++) from[i] = -1;
    if(todo == 0) {
        if(!g->weighted) return cs_err("Dijkstra needs distances", "e.g. AB4,AC2,BD5");
        long d[NODE];
        for(int i = 0; i < n; i++) d[i] = -1;
        d[st] = 0;
        cs_tab(n + 1);
        cs_cell("Visit");
        for(int i = 0; i < n; i++) cs_cell("%s", g->name[i]);
        cs_cell(" ");
        for(int i = 0; i < n; i++) cs_cell("%s", i == st ? "0" : CS_INF);
        while(1) {
            int u = -1;
            for(int i = 0; i < n; i++) if(!seen[i] && d[i] >= 0 && (u < 0 || d[i] < d[u])) u = i;
            if(u < 0) break;
            seen[u] = 1;
            order[no++] = u;
            bool ch[NODE] = { false };
            for(int j = 0; j < n; j++) if(g->w[u][j] >= 0 && !seen[j] && (d[j] < 0 || d[u] + g->w[u][j] < d[j])) { d[j] = d[u] + g->w[u][j]; from[j] = u; ch[j] = true; }
            cs_cell("%s", g->name[u]);
            for(int j = 0; j < n; j++) {
                if(ch[j]) cs_cell("%ld(%s)", d[j], g->name[u]);
                else if(j == u) cs_cell("[%ld]", d[j]);
                else cs_cell(" ");
            }
        }
        if(en >= 0) {
            if(d[en] < 0) cs_answer("No way from %s to %s", g->name[st], g->name[en]);
            else { path_text(g, from, en, t, sizeof t); cs_answer("%s: %ld", t, d[en]); }
        }
        cs_tab_end();
        cs_note("[ ]: visited, its distance is final. 8(B): 8, coming from B. Next is always the unvisited node with the smallest distance");
        if(en >= 0 && d[en] >= 0) {
            int p[NODE], m = 0, k = 0;
            for(int i = en; i >= 0; i = from[i]) p[m++] = i;
            t[0] = 0;
            for(int i = m - 1; i > 0; i--) CS_APP(t, k, "%s%ld", k ? " + " : "", (long)g->w[p[i]][p[i - 1]]);
            if(m > 1) cs_say("%s = %ld", t, d[en]);
        }
        cs_note("Shortest from %s:", g->name[st]);
        for(int i = 0; i < n; i++) {
            if(i == st) continue;
            if(d[i] < 0) cs_say("%s: no way there", g->name[i]);
            else { path_text(g, from, i, t, sizeof t); cs_say("%s: %ld  (%s)", g->name[i], d[i], t); }
        }
        return true;
    }
    cs_tab(3);
    cs_cell("Visit"); cs_cell(todo == 1 ? "Queue" : "Stack"); cs_cell("Visited");
    if(todo == 2) { int stack[NODE]; dfs(g, st, seen, order, &no, from, stack, 0); }
    else {
        int q[NODE], a = 0, b = 0;
        q[b++] = st;
        seen[st] = 1;
        while(a < b) {
            int u = q[a++];
            order[no++] = u;
            for(int j = 0; j < n; j++) if(g->w[u][j] >= 0 && !seen[j]) { seen[j] = 1; from[j] = u; q[b++] = j; }
            char qs[120] = "", v[120] = "";
            int k = 0, m = 0;
            for(int i = a; i < b; i++) CS_APP(qs, k, "%s%s", k ? " " : "", g->name[q[i]]);
            for(int i = 0; i < no; i++) CS_APP(v, m, "%s%s", m ? " " : "", g->name[order[i]]);
            cs_cell("%s", g->name[u]); cs_cell("%s", qs); cs_cell("%s", v);
        }
    }
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < no; i++) CS_APP(t, k, "%s%s", i ? ", " : "", g->name[order[i]]);
    cs_answer("Order: %s", t);
    cs_tab_end();
    if(en >= 0) { if(!seen[en]) cs_say("%s is not reached", g->name[en]); else { path_text(g, from, en, t, sizeof t); cs_say("Path to %s: %s", g->name[en], t); } }
    cs_note("Neighbours are taken in alphabetical order (another order is as right, if the question gives none)");
    cs_note(todo == 1 ? "Breadth-first: every neighbour first, with a queue. Use: the shortest path in an unweighted graph" : "Depth-first: as far as it goes, then back, with a stack. Use: getting through a maze");
    return true;
}

//--- Trees --------------------------------------------------------------------------------------------

static item_t *tv;
static int8_t *tl, *tr;
static char *tout;
static int tk, tsize;
static void walk(int i, int how)
{
    if(i < 0) return;
    for(int step = 0; step < 3; step++) {
        if(step == how) tk += snprintf(tout + tk, tk < tsize ? tsize - tk : 0, "%s%s", tk ? ", " : "", tv[i]);
        if(step == 0) walk(tl[i], how);
        if(step == 1) walk(tr[i], how);
    }
}
static cs_field_t const f_tree[] = { { "Tree", CF_CHOICE, "Items Added in Order|Rows, - for a Gap", "0" }, { "Items:", CF_WORD, NULL, "" }, { "Find=", CF_WORD, NULL, "" } };
static bool s_tree(int i) { return i != 2 || !cs_opt(0); }
static bool run_tree(void)
{
    int n;
    tv = items(1, &n, 1);
    tl = tv ? cs_mem(NITEM) : NULL;
    tr = tl ? cs_mem(NITEM) : NULL;
    if(!tr) return false;
    memset(tl, -1, NITEM);
    memset(tr, -1, NITEM);
    static char t[420];
    char path[160] = "";
    int pk = 0, found = 0;
    if(cs_opt(0)) {
        /* row by row: the children of the nodes that are there, in order; a - has none */
        int next = 1;
        if(!strcmp(tv[0], "-")) return cs_err("The first item is the root", NULL);
        for(int i = 0; i < n && next < n; i++) {
            if(!strcmp(tv[i], "-")) continue;
            for(int s = 0; s < 2 && next < n; s++, next++) if(strcmp(tv[next], "-")) *(s ? &tr[i] : &tl[i]) = (int8_t)next;
        }
        int in = 1;
        for(int i = 0; i < n; i++) in += (tl[i] >= 0) + (tr[i] >= 0);
        int real = 0;
        for(int i = 0; i < n; i++) real += strcmp(tv[i], "-") != 0;
        if(in != real) return cs_err("Too many items:", "the ones above have two each");
    }
    else {
        for(int i = 1; i < n; i++) for(int at = 0; ; ) {
            int c = cmp(tv[i], tv[at]);
            int8_t *to = c < 0 ? &tl[at] : &tr[at];
            if(*to < 0) { *to = (int8_t)i; break; }
            at = *to;
        }
        if(cs_txt(2)[0]) {
            for(int at = 0; at >= 0; ) {
                CS_APP(path, pk, "%s%s", pk ? " " CS_ARROW " " : "", tv[at]);
                int c = cmp(cs_txt(2), tv[at]);
                if(!c) { found = 1; break; }
                at = c < 0 ? tl[at] : tr[at];
            }
        }
    }
    static char const *const nm[3] = { "Pre-order", "In-order", "Post-order" };
    tout = t; tsize = sizeof t;
    for(int h = 0; h < 3; h++) { tk = 0; walk(0, h); cs_answer("%s: %s", nm[h], t); }
    cs_working();
    if(path[0]) { cs_say("Find %s: %s: %s", cs_txt(2), path, found ? "found" : "not there"); cs_note("At each node: smaller goes left, larger goes right"); }
    cs_tab(3);
    cs_cell("Node"); cs_cell("Left"); cs_cell("Right");
    for(int i = 0; i < n; i++) if(strcmp(tv[i], "-")) { cs_cell("%s", tv[i]); cs_cell("%s", tl[i] < 0 ? "-" : tv[tl[i]]); cs_cell("%s", tr[i] < 0 ? "-" : tv[tr[i]]); }
    cs_tab_end();
    if(!cs_opt(0)) cs_note("Added to a binary search tree: from the root, left if smaller, right if not, until there is a gap");
    cs_note("Pre-order: node, left, right (copying a tree). In-order: left, node, right (a search tree's items in order). Post-order: left, right, node (RPN from an expression, emptying a tree)");
    return true;
}

//--- Reverse Polish -----------------------------------------------------------------------------------

typedef char tok_t[20];
#define NTOK 48
static bool is_op(char const *t) { return t[0] && !t[1] && strchr("+-*/^", t[0]); }
static int toks(char const *s, tok_t *o)                /* -1: not an expression's sign, too long */
{
    int n = 0;
    while(*s) {
        if(*s == ' ' || *s == ',') { s++; continue; }
        if(n == NTOK) return -1;
        int k = 0;
        if((*s >= '0' && *s <= '9') || *s == '.') while((*s >= '0' && *s <= '9') || *s == '.') { if(k > 9) return -1; o[n][k++] = *s++; }
        else if((*s >= 'A' && *s <= 'Z') || strchr("+-*/^()", *s)) o[n][k++] = *s++;
        else return -1;
        o[n++][k] = 0;
    }
    return n;
}
static int prec(char c) { return c == '^' ? 3 : c == '*' || c == '/' ? 2 : c == '(' ? 0 : 1; }
static char const *stack_text(tok_t *s, int n)
{
    static char t[200];
    int k = 0;
    t[0] = 0;
    for(int i = 0; i < n; i++) CS_APP(t, k, "%s%s", i ? " " : "", s[i]);
    return t;
}
static void dtext(double v, char *t) { if(v == floor(v) && fabs(v) < 1e9) snprintf(t, 20, "%ld", (long)v); else cs_num(t, 20, v); }
/* the value of n tokens with the stack after each; false: an error said */
static bool rpn_value(tok_t *k, int n)
{
    double s[NTOK];
    tok_t txt[NTOK];
    int m = 0;
    cs_tab(3);
    cs_cell("Token"); cs_cell("Do"); cs_cell("Stack");
    for(int i = 0; i < n; i++) {
        char d[60];
        if(!is_op(k[i])) {
            if(k[i][0] >= 'A') return cs_err("A value needs numbers,", "not letters");
            s[m] = strtod(k[i], NULL);
            strcpy(txt[m++], k[i]);
            snprintf(d, sizeof d, "push %s", k[i]);
        }
        else {
            if(m < 2) return cs_err("Not RPN: an operator", "without two numbers before it");
            double b = s[--m], a = s[--m];
            if(k[i][0] == '/' && b == 0) return cs_err("Divided by 0", NULL);
            s[m] = k[i][0] == '+' ? a + b : k[i][0] == '-' ? a - b : k[i][0] == '*' ? a * b : k[i][0] == '/' ? a / b : pow(a, b);
            tok_t r;
            dtext(s[m], r);
            snprintf(d, sizeof d, "%s%s%s=%s", txt[m], k[i][0] == '*' ? "\xa9" : k[i][0] == '/' ? "\xb9" : k[i], txt[m + 1], r);
            strcpy(txt[m++], r);
        }
        cs_cell("%s", k[i]); cs_cell("%s", d); cs_cell("%s", stack_text(txt, m));
    }
    if(m != 1) return cs_err("Not RPN: more than one", "number is left on the stack");
    cs_answer("Value %s", txt[0]);
    cs_tab_end();
    cs_note("A number is pushed; an operator pops two (the second popped goes first) and pushes the result");
    return true;
}
/* back to infix, brackets where they are needed */
typedef struct { char t[90]; int p; } inf_t;
static cs_field_t const f_rpn[] = { { "Do", CF_CHOICE, "Infix to RPN|Value of an RPN|RPN to Infix", "0" }, { "", CF_WORD, NULL, "" } };
static char const *l_rpn(int i) { return i != 1 ? NULL : cs_opt(0) ? "RPN:" : "Infix:"; }
static bool run_rpn(void)
{
    tok_t *k = cs_mem(NTOK * (int)sizeof *k), *out = k ? cs_mem(NTOK * (int)sizeof *out) : NULL, *st = out ? cs_mem(NTOK * (int)sizeof *st) : NULL;
    if(!st) return false;
    int n = toks(cs_txt(1), k), no = 0, ns = 0;
    if(!n) return cs_err("Type the expression", cs_opt(0) ? "a comma between numbers: 3,4,+" : "e.g. (3+4)*2");
    if(n < 0) return cs_err("Letters, numbers, brackets", "and + - \xa9 \xb9 ^ only");
    if(cs_opt(0) == 1) return rpn_value(k, n);
    if(cs_opt(0) == 2) {
        inf_t *s = cs_mem(NTOK * (int)sizeof *s);
        if(!s) return false;
        for(int i = 0; i < n; i++) {
            if(k[i][0] == '(' || k[i][0] == ')') return cs_err("RPN has no brackets", NULL);
            if(!is_op(k[i])) { strcpy(s[ns].t, k[i]); s[ns++].p = 9; continue; }
            if(ns < 2) return cs_err("Not RPN: an operator", "without two numbers before it");
            int p = prec(k[i][0]);
            inf_t *b = &s[--ns], *a = &s[ns - 1];
            bool pa = a->p < p || (p == 3 && a->p == 3), pb = b->p < p || (b->p == p && k[i][0] != '+' && k[i][0] != '*');
            char t[90];
            if(snprintf(t, sizeof t, "%s%s%s%s%s%s%s", pa ? "(" : "", a->t, pa ? ")" : "", k[i][0] == '*' ? "\xa9" : k[i][0] == '/' ? "\xb9" : k[i], pb ? "(" : "", b->t, pb ? ")" : "") >= (int)sizeof t)
                return cs_err("The expression is too long", NULL);
            strcpy(a->t, t);
            a->p = p;
            cs_say("%s: %s", k[i], t);
        }
        if(ns != 1) return cs_err("Not RPN: more than one", "part is left");
        cs_answer("%s", s[0].t);
        return true;
    }
    cs_tab(3);
    cs_cell("Token"); cs_cell("Operators"); cs_cell("Output");
    bool operand = true, letters = false;
    for(int i = 0; i < n; i++) {
        char c = k[i][0];
        if(is_op(k[i])) {
            if(operand) return cs_err("Two operators together,", "or one at the start");
            while(ns && st[ns - 1][0] != '(' && (prec(st[ns - 1][0]) > prec(c) || (prec(st[ns - 1][0]) == prec(c) && c != '^'))) strcpy(out[no++], st[--ns]);
            strcpy(st[ns++], k[i]);
            operand = true;
        }
        else if(c == '(') { if(!operand) return cs_err("Type \xa9 before a bracket", NULL); strcpy(st[ns++], k[i]); }
        else if(c == ')') {
            if(operand) return cs_err("Something is missing", "before a )");
            while(ns && st[ns - 1][0] != '(') strcpy(out[no++], st[--ns]);
            if(!ns) return cs_err("There is a ) too many", NULL);
            ns--;
        }
        else { if(!operand) return cs_err("An operator is missing", "between two values"); letters |= c >= 'A'; strcpy(out[no++], k[i]); operand = false; }
        cs_cell("%s", k[i]); cs_cell("%s", stack_text(st, ns)); cs_cell("%s", stack_text(out, no));
    }
    if(operand) return cs_err("Something is missing", "at the end");
    while(ns) { if(st[ns - 1][0] == '(') return cs_err("A bracket is not closed", NULL); strcpy(out[no++], st[--ns]); }
    cs_cell("end"); cs_cell(" "); cs_cell("%s", stack_text(out, no));
    cs_answer("%s", stack_text(out, no));
    cs_tab_end();
    cs_note("A value goes to the output. An operator waits on the stack until one that does not bind more tightly comes; ) empties the stack back to its (");
    cs_note("By hand: put a bracket round every operation, then move each operator to its closing bracket");
    if(!letters) { cs_note("Its value:"); return rpn_value(out, no); }
    return true;
}

//--- Big-O --------------------------------------------------------------------------------------------

static cs_field_t const f_bigo[] = { { "n=", CF_NUM, NULL, "10" }, { "Compare with n=", CF_NUM, NULL, "20" } };
static void big(double v, char *t)
{
    if(v < 1e7) { if(v == floor(v)) snprintf(t, 24, "%ld", (long)v); else snprintf(t, 24, "%.4g", v); return; }
    int e = (int)floor(log10(v));
    double m = v / pow(10, e);
    if(!isfinite(v)) { strcpy(t, "huge"); return; }
    snprintf(t, 24, "%.1f\xa9" "10^%d", m, e);
}
static double grow(int k, double n)
{
    double f = 1;
    switch(k) {
    case 0: return 1;
    case 1: return log2(n);
    case 2: return n;
    case 3: return n * log2(n);
    case 4: return n * n;
    case 5: return n * n * n;
    case 6: return pow(2, n);
    }
    for(int i = 2; i <= n && isfinite(f); i++) f *= i;
    return f;
}
static bool run_bigo(void)
{
    long a, b;
    if(!cs_int(cs_txt(0), &a) || !cs_int(cs_txt(1), &b) || a < 1 || b < 1 || a > 1000000 || b > 1000000) return cs_err("n: 1 to 1000000", NULL);
    static char const *const o[8] = { "O(1)", "O(log n)", "O(n)", "O(n log n)", "O(n\xe5\xc2)", "O(n\xe5\xc3)", "O(2^n)", "O(n!)" };
    static char const *const w[8] = { "constant", "logarithmic", "linear", "linearithmic", "polynomial", "polynomial", "exponential", "factorial" };
    static char const *const x[8] = { "array item, hash table", "binary search, tree search", "linear search, tree traversal", "merge sort", "bubble sort, 2 nested loops", "3 nested loops", "intractable", "travelling salesman, brute force" };
    char s[24], t[24];
    cs_tab(3);
    cs_cell("Order"); cs_cell("n=%ld", a); cs_cell("n=%ld", b);
    for(int i = 0; i < 8; i++) { big(grow(i, (double)a), s); big(grow(i, (double)b), t); cs_cell("%s", o[i]); cs_cell("%s", s); cs_cell("%s", t); }
    cs_tab_end();
    for(int i = 0; i < 8; i++) cs_say("%s %s: %s", o[i], w[i], x[i]);
    cs_note("Tractable: polynomial time or better. Intractable: no polynomial time solution is known, so use a heuristic");
    cs_note("From steps to order: keep the fastest growing term, drop its multiplier. 3n\xe5\xc2+5n+2 is O(n\xe5\xc2)");
    cs_note("The Halting problem (will this program stop for this input?) is non-computable: no algorithm can answer it for every program");
    return true;
}

static cs_tool_t const tools[] = {
    { "Sort a List", "Sort a List", "bubble sort merge sort sorting algorithm pass swap", N_(f_sort), f_sort, run_sort, s_sort, NULL, "7,3,9,1,5;0;0" },
    { "Search a List", "Search a List", "binary search linear search algorithm low high midpoint", N_(f_search), f_search, run_search, NULL, NULL, "3,8,12,17,25,31,40;25;0;0" },
    { "Graphs, Dijkstra", "Graphs", "dijkstra shortest path graph traversal breadth first depth first adjacency matrix list bfs dfs queue stack nodes edges", N_(f_graph), f_graph, run_graph, s_graph, NULL, "AB4,AC2,BC1,BD5,CD8,CE10,DE2;;0;0;A;E" },
    { "Trees", "Trees", "binary tree traversal pre-order in-order post-order preorder inorder postorder search tree", N_(f_tree), f_tree, run_tree, s_tree, NULL, "0;M,D,T,B,G,R;G", "-" },
    { "Reverse Polish (RPN)", "Reverse Polish", "rpn infix postfix reverse polish notation stack evaluate expression", N_(f_rpn), f_rpn, run_rpn, NULL, l_rpn, "0;(3+4)*2-5" , "+|-|*|/|^|(|)|,", NULL, "/", .list = "Reverse Polish" },
    { "Big-O, Complexity", "Big-O", "big o time complexity order polynomial exponential logarithmic tractable intractable halting", N_(f_bigo), f_bigo, run_bigo },
};
cs_topic_t const cs_algo = { "Algorithms", N_(tools), tools };
CS_KEEP(cs_algo);
