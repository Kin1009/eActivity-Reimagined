/* CG100+: Discrete, networks (dm.h; 7367 section DB): spanning trees, route inspection, travelling salesperson, shortest paths.
   The working is in the order and the words AQA's mark schemes give marks for. */
#include "dm.h"

cs_sheet_t const dm_arcs = { "Arcs", SH_ARCS, SK_ROWS, 40, 3, "LFrom|LTo|NLength", "arc", "arcs", NULL };
cs_sheet_t const dm_dist = { "Distances", SH_DIST, SK_SYM, 12, 12, "A", "place", "places", NULL };

//--- The network --------------------------------------------------------------------------------------

int dm_node(net_t *g, char const *s, bool add)
{
    for(int i = 0; i < g->n; i++) if(!strcmp(g->name[i], s)) return i;
    if(!add || g->n >= DN || !s[0] || strlen(s) > 5) return -1;
    strcpy(g->name[g->n], s);
    return g->n++;
}
void dm_sort_nodes(net_t *g)
{
    int8_t to[DN];
    for(int i = 0; i < g->n; i++) {
        int k = 0;
        for(int j = 0; j < g->n; j++) k += strcmp(g->name[j], g->name[i]) < 0;
        to[i] = (int8_t)k;
    }
    char nm[DN][6];
    memcpy(nm, g->name, sizeof nm);
    for(int i = 0; i < g->n; i++) strcpy(g->name[to[i]], nm[i]);
    for(int i = 0; i < g->m; i++) { g->arc[i].a = to[g->arc[i].a]; g->arc[i].b = to[g->arc[i].b]; }
}
static bool bad_row(int r, char const *what) { static char t[40]; snprintf(t, sizeof t, "Row %d:", r + 1); return cs_err(t, what); }
bool dm_net(net_t *g, int how)
{
    int nr, nc;
    memset(g, 0, sizeof *g);
    if(how & 1) {
        cs_size(&dm_dist, &nr, &nc);
        if(nr < 2) return cs_err("Fill in the distances", "OK on their row opens the table");
        for(int i = 0; i < nr; i++) { if(dm_node(g, cs_rname(&dm_dist, i), true) != i) return cs_err("Two places have the same name", cs_rname(&dm_dist, i)); }
        for(int i = 0; i < nr; i++) for(int j = i + 1; j < nr; j++) {
            char const *c = cs_cellat(&dm_dist, i, j);
            num_t w;
            if(!c[0] || !strcmp(c, "-")) continue;                /* no arc */
            if(!dm_num(c, &w) || w < 0) { static char t[40]; snprintf(t, sizeof t, "%s to %s: not a length", g->name[i], g->name[j]); return cs_err(t, c); }
            g->arc[g->m++] = (arc_t){ i, j, w };
        }
    }
    else {
        cs_size(&dm_arcs, &nr, &nc);
        for(int r = 0; r < nr; r++) {
            char const *a = cs_cellat(&dm_arcs, r, 0), *b = cs_cellat(&dm_arcs, r, 1), *w = cs_cellat(&dm_arcs, r, 2);
            if(!a[0] && !b[0] && !w[0]) continue;
            if(!a[0] || !b[0]) return bad_row(r, "From and To: a letter each");
            int x = dm_node(g, a, true), y = dm_node(g, b, true);
            if(x < 0 || y < 0) return cs_err("At most 20 nodes", "names of 1 to 5 letters");
            if(x == y) return bad_row(r, "an arc to itself");
            num_t v;
            if(!dm_num(w, &v) || v < 0) return bad_row(r, "Length: a number, not negative");
            g->arc[g->m++] = (arc_t){ x, y, v };
        }
        dm_sort_nodes(g);
    }
    if(!g->m) return cs_err("No arcs typed yet", "OK on their row opens the table");
    for(int i = 0; i < DN; i++) for(int j = 0; j < DN; j++) g->d[i][j] = -1;
    for(int i = 0; i < g->m; i++) {
        arc_t *a = &g->arc[i];
        if(g->d[a->a][a->b] < 0 || a->w < g->d[a->a][a->b]) g->d[a->a][a->b] = a->w;
        if(!(how & 2) && (g->d[a->b][a->a] < 0 || a->w < g->d[a->b][a->a])) g->d[a->b][a->a] = a->w;
    }
    return true;
}
bool dm_joined(net_t const *g)
{
    int stack[DN], n = 1, seen = 1, got = 1;
    stack[0] = 0;
    while(n) {
        int u = stack[--n];
        for(int i = 0; i < g->m; i++) {
            int v = g->arc[i].a == u ? g->arc[i].b : g->arc[i].b == u ? g->arc[i].a : -1;
            if(v >= 0 && !(seen >> v & 1)) { seen |= 1 << v; stack[n++] = v; got++; }
        }
    }
    return got == g->n;
}
static bool not_joined(void) { return cs_err("The network is not connected", "Some nodes can't be reached"); }
void dm_floyd(net_t const *g, num_t d[DN][DN], int8_t via[DN][DN])
{
    int n = g->n;
    for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) { d[i][j] = i == j ? 0 : g->d[i][j]; via[i][j] = (int8_t)(d[i][j] >= 0 ? j : -1); }
    for(int k = 0; k < n; k++) for(int i = 0; i < n; i++) for(int j = 0; j < n; j++)
        if(d[i][k] >= 0 && d[k][j] >= 0 && (d[i][j] < 0 || d[i][k] + d[k][j] < d[i][j])) { d[i][j] = d[i][k] + d[k][j]; via[i][j] = via[i][k]; }
}
char const *dm_sep(net_t const *g)
{
    for(int i = 0; i < g->n; i++) if(g->name[i][1]) return "-";
    return "";
}
void dm_way(net_t const *g, int8_t via[DN][DN], int a, int b, char *out, int size)
{
    int k = snprintf(out, size, "%s", g->name[a]);
    for(int i = a, c = 0; i != b && c < DN; c++) { i = via[i][b]; if(i < 0) break; if(k < size) k += snprintf(out + k, size - k, "%s%s", dm_sep(g), g->name[i]); }
}
int dm_list(net_t *g, char const *s, int *out, int max)
{
    int n = 0;
    while(*s) {
        while(*s == ' ' || *s == ',') s++;
        int k = (int)strcspn(s, " ,");
        if(!k) break;
        char t[24];
        if(k > 23) k = 23;
        memcpy(t, s, k); t[k] = 0;
        s += k;
        int v = dm_node(g, t, false);
        if(v >= 0) { if(n < max) out[n++] = v; continue; }
        for(int i = 0; i < k; i++) {                     /* not a name: a letter for each */
            char one[2] = { t[i], 0 };
            v = dm_node(g, one, false);
            if(v < 0) { static char m[40]; snprintf(m, sizeof m, "No node is called %s", t); cs_err(m, NULL); return -1; }
            if(n < max) out[n++] = v;
        }
    }
    return n;
}
/* "AB, C-D" to arcs of the network, as a mark on each; false: cs_err was called */
static bool arc_marks(net_t *g, char const *s, uint8_t *mark, uint8_t bit)
{
    while(*s) {
        while(*s == ' ' || *s == ',') s++;
        int k = (int)strcspn(s, " ,"), a = -1, b = -1;
        if(!k) break;
        char t[24], *m;
        if(k > 23) k = 23;
        memcpy(t, s, k); t[k] = 0;
        s += k;
        if((m = strchr(t, '-'))) { *m = 0; a = dm_node(g, t, false); b = dm_node(g, m + 1, false); *m = '-'; }
        else for(int i = 1; i < k && (a < 0 || b < 0); i++) {
            char c = t[i];
            t[i] = 0; a = dm_node(g, t, false); t[i] = c;
            b = dm_node(g, t + i, false);
        }
        bool found = false;
        for(int i = 0; i < g->m && a >= 0 && b >= 0; i++)
            if((g->arc[i].a == a && g->arc[i].b == b) || (g->arc[i].a == b && g->arc[i].b == a)) { mark[i] |= bit; found = true; }
        if(!found) { static char e[40]; snprintf(e, sizeof e, "There is no arc %s", t); return cs_err(e, "Type arcs as AB,CD"); }
    }
    return true;
}
static char *arc_name(net_t const *g, arc_t const *a)
{
    static char t[8][16];
    static int k;
    char *o = t[k++ & 7];
    bool turn = strcmp(g->name[a->a], g->name[a->b]) > 0;
    snprintf(o, 16, "%s%s%s", g->name[turn ? a->b : a->a], dm_sep(g), g->name[turn ? a->a : a->b]);
    return o;
}
/* where n nodes stand on a ring, from the top round to the right, in a picture 164 high */
static void ring(int n, int i, int *x, int *y)
{
    static int8_t const c[24] = { 0, 26, 50, 71, 87, 97, 100, 97, 87, 71, 50, 26, 0, -26, -50, -71, -87, -97, -100, -97, -87, -71, -50, -26 };      /* 100 sin of 15 degrees and so on */
    int at = i * 2400 / n, k = at / 100, f = at % 100;
    int s = (c[k % 24] * (100 - f) + c[(k + 1) % 24] * f) / 100, co = (c[(k + 6) % 24] * (100 - f) + c[(k + 7) % 24] * f) / 100;
    *x = 180 + s * 140 / 100;
    *y = 82 - co * 66 / 100;
}
void dm_draw(net_t const *g, uint8_t const *mark, bool weights)
{
    cs_pic(170);
    for(int pass = 0; pass < 2; pass++) for(int i = 0; i < g->m; i++) {
        int x0, y0, x1, y1, on = mark && mark[i];
        if(on != pass) continue;
        ring(g->n, g->arc[i].a, &x0, &y0);
        ring(g->n, g->arc[i].b, &x1, &y1);
        cs_pline(x0, y0, x1, y1, on ? PC_RED : PC_GREY);
        if(on) { bool flat = abs(x1 - x0) > abs(y1 - y0); cs_pline(x0 + !flat, y0 + flat, x1 + !flat, y1 + flat, PC_RED); }
    }
    if(weights) for(int i = 0; i < g->m; i++) if((mark && mark[i]) || (!mark && g->m <= 12)) {
        int x0, y0, x1, y1;
        ring(g->n, g->arc[i].a, &x0, &y0);
        ring(g->n, g->arc[i].b, &x1, &y1);
        char *t = dm_str(g->arc[i].w);
        int w = 10 * (int)strlen(t), x = (2 * x0 + 3 * x1) / 5 - w / 2, y = (2 * y0 + 3 * y1) / 5 - 8;
        cs_prect(x - 1, y + 1, x + w, y + 15, PC_FILL);
        cs_ptext(x, y, PC_BLACK, "%s", t);
    }
    for(int i = 0; i < g->n; i++) {
        int x, y, w = 10 * (int)strlen(g->name[i]);
        ring(g->n, i, &x, &y);
        cs_prect(x - w / 2 - 3, y - 9, x + w / 2 + 2, y + 9, PC_BLUE);
        cs_prect(x - w / 2 - 2, y - 8, x + w / 2 + 1, y + 8, PC_FILL);
        cs_ptext(x - w / 2, y - 8, PC_BLACK, "%s", g->name[i]);
    }
    cs_pic_end();
}

//--- Minimum spanning tree ----------------------------------------------------------------------------

#define NET_ROWS { "Network as:", CF_CHOICE, "List of arcs|Distance table", "0", NULL, 1 }, { "Arcs:", CF_SHEET, NULL, "", &dm_arcs }, { "Table:", CF_SHEET, NULL, "", &dm_dist }
static bool net_row(int i) { return i == 1 ? !cs_opt(0) : i == 2 ? cs_opt(0) : true; }

static cs_field_t const f_mst[] = { NET_ROWS, { "Method", CF_CHOICE, "Kruskal: shortest first|Prim: from a node", "0" }, { "Start=", CF_NODES, NULL, "A" },
    { "Find", CF_CHOICE, "Minimum|Maximum", "0" }, { "Must use:", CF_NODES, NULL, "" }, { "Not allowed:", CF_NODES, NULL, "" } };
static bool s_mst(int i) { return i == 4 ? cs_opt(3) == 1 : net_row(i); }
static bool run_mst(void)
{
    net_t *g = cs_mem((int)sizeof *g);
    if(!g || !dm_net(g, cs_opt(0))) return false;
    int n = g->n, m = g->m, sign = cs_opt(5) ? -1 : 1, *order = cs_mem(m * (int)sizeof *order), grp[DN], took = 0;
    uint8_t *mark = cs_mem(m), *tree = cs_mem(m);
    if(!order || !mark || !tree) return false;
    if(!arc_marks(g, cs_txt(6), mark, 1) || !arc_marks(g, cs_txt(7), mark, 2)) return false;
    if(!dm_joined(g)) return not_joined();
    num_t sum = 0;
    char all[260] = "", add[260] = "";
    int ka = 0, kb = 0;
    for(int i = 0; i < n; i++) grp[i] = i;
    for(int i = 0; i < m; i++) order[i] = i;
    for(int i = 1; i < m; i++) for(int j = i; j; j--) {             /* in order; the ones that must be used first */
        arc_t *a = &g->arc[order[j - 1]], *b = &g->arc[order[j]];
        int ma = mark[order[j - 1]] & 1, mb = mark[order[j]] & 1;
        if(ma > mb || (ma == mb && sign * a->w <= sign * b->w)) break;
        int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
    }
    #define JOIN(i) do { arc_t *q_ = &g->arc[i]; int x_ = grp[q_->a], y_ = grp[q_->b]; for(int z_ = 0; z_ < n; z_++) if(grp[z_] == y_) grp[z_] = x_; \
        tree[i] = 1; took++; sum += q_->w; CS_APP(all, ka, "%s%s", ka ? ", " : "", arc_name(g, q_)); CS_APP(add, kb, "%s%s", kb ? " + " : "", dm_str(q_->w)); } while(0)
    if(!cs_opt(3)) {
        cs_tab(3);
        cs_cell("Arc"); cs_cell("Length"); cs_cell("Use it?");
        for(int k = 0; k < m && took < n - 1; k++) {
            int i = order[k];
            arc_t *a = &g->arc[i];
            bool cycle = grp[a->a] == grp[a->b];
            cs_cell("%s", arc_name(g, a)); cs_cell("%s", dm_str(a->w));
            cs_cell("%s", mark[i] & 2 ? "not allowed" : cycle ? "no: makes a cycle" : mark[i] & 1 ? "yes (must)" : "yes");
            if(!(mark[i] & 2) && !cycle) JOIN(i);
        }
    }
    else {
        int st;
        if(dm_list(g, cs_txt(4), &st, 1) != 1) return cs_txt(4)[0] ? false : cs_err("Start: one of the nodes", NULL);
        cs_tab(3);
        cs_cell("Arc"); cs_cell("Length"); cs_cell("Joined so far");
        int in = 1 << st;
        char got[120];
        int kg = snprintf(got, sizeof got, "%s", g->name[st]);
        while(took < n - 1) {
            int best = -1;
            for(int i = 0; i < m; i++) {
                arc_t *a = &g->arc[i];
                if(mark[i] & 2 || (in >> a->a & 1) == (in >> a->b & 1)) continue;
                if(best < 0 || (mark[i] & 1) > (mark[best] & 1) || ((mark[i] & 1) == (mark[best] & 1) && sign * a->w < sign * g->arc[best].w)) best = i;
            }
            if(best < 0) break;
            arc_t *a = &g->arc[best];
            int nw = in >> a->a & 1 ? a->b : a->a;
            in |= 1 << nw;
            JOIN(best);
            CS_APP(got, kg, " %s", g->name[nw]);
            cs_cell("%s%s%s", g->name[nw == a->a ? a->b : a->a], dm_sep(g), g->name[nw]); cs_cell("%s", dm_str(a->w)); cs_cell("%s", got);
        }
    }
    if(took < n - 1) { cs_tab(0); return cs_err("Without those arcs", "it is not connected"); }
    cs_answer("%s spanning tree: total %s", sign < 0 ? "Maximum" : "Minimum", dm_str(sum));
    cs_answer("Arcs: %s", all);
    cs_working();
    cs_note(cs_opt(3) ? "Prim: each time the %s arc from a joined node to a new one" : "Kruskal: arcs from the %s on, leaving out one that makes a cycle", cs_opt(3) ? (sign < 0 ? "longest" : "shortest") : (sign < 0 ? "longest" : "shortest"));
    cs_tab_end();
    cs_say("%d nodes, so %d arcs join them all", n, n - 1);
    cs_say("(A limitation: there is one way only between two nodes, so if one arc fails some are cut off)");
    cs_say("%s = %s", add, dm_str(sum));
    /* an arc outside it as long as one on its cycle: another tree is as good */
    for(int i = 0; i < m; i++) if(!tree[i] && !(mark[i] & 2)) {
        int same = -1;
        for(int j = 0; j < m && same < 0; j++) if(tree[j] && g->arc[j].w == g->arc[i].w && !(mark[j] & 1)) {
            int r = 1 << g->arc[j].a;                   /* without j, is i what joins the two halves? */
            for(int again = 1; again; ) { again = 0; for(int q = 0; q < m; q++) if(tree[q] && q != j && (r >> g->arc[q].a & 1) != (r >> g->arc[q].b & 1)) { r |= 1 << g->arc[q].a | 1 << g->arc[q].b; again = 1; } }
            if((r >> g->arc[i].a & 1) != (r >> g->arc[i].b & 1)) same = j;
        }
        if(same >= 0) { cs_note("Not the only one: %s instead of %s gives the same total", arc_name(g, &g->arc[i]), arc_name(g, &g->arc[same])); break; }
    }
    dm_draw(g, tree, true);
    return true;
}

//--- Route inspection ---------------------------------------------------------------------------------

typedef struct { net_t *g; num_t (*d)[DN]; int odd[DN], n; int8_t mate[DN], best[DN]; num_t least; int count, loose; bool say; int8_t (*via)[DN]; } pairs_t;
static void pair_up(pairs_t *p, int done, num_t sum)
{
    int i = 0;
    while(i < p->n && p->mate[i] >= 0) i++;
    if(i == p->n) {
        p->count++;
        if(p->say) {
            char t[200] = "", s[120] = "";
            int k = 0, q = 0;
            for(int a = 0; a < p->n; a++) if(p->mate[a] > a) {
                CS_APP(t, k, "(%s%s%s)", p->g->name[p->odd[a]], dm_sep(p->g), p->g->name[p->odd[p->mate[a]]]);
                CS_APP(s, q, "%s%s", q ? " + " : "", dm_str(p->d[p->odd[a]][p->odd[p->mate[a]]]));
            }
            if(k && strchr(s, '+')) cs_say("%s: %s = %s", t, s, dm_str(sum)); else if(k) cs_say("%s: %s", t, s);
        }
        if(p->least < 0 || sum < p->least) { p->least = sum; memcpy(p->best, p->mate, sizeof p->best); }
        return;
    }
    if(p->loose) {                                       /* one that is not paired: an end of the route */
        p->mate[i] = (int8_t)i;
        p->loose--;
        pair_up(p, done + 1, sum);
        p->loose++;
        p->mate[i] = -1;
    }
    for(int j = i + 1; j < p->n; j++) if(p->mate[j] < 0) {
        p->mate[i] = (int8_t)j; p->mate[j] = (int8_t)i;
        pair_up(p, done + 2, sum + p->d[p->odd[i]][p->odd[j]]);
        p->mate[i] = p->mate[j] = -1;
    }
}
static cs_field_t const f_cpp[] = { NET_ROWS, { "Ends:", CF_CHOICE, "At the same place|Anywhere, two places|At two given places", "0" }, { "Start=", CF_NODES, NULL, "A" }, { "Finish=", CF_NODES, NULL, "" } };
static bool s_cpp(int i) { return i >= 4 ? cs_opt(3) == 2 || (i == 4 && cs_opt(3) == 0) : net_row(i); }
static bool run_cpp(void)
{
    net_t *g = cs_mem((int)sizeof *g);
    pairs_t *p = cs_mem((int)sizeof *p);
    num_t (*d)[DN] = cs_mem((int)sizeof(num_t[DN][DN]));
    int8_t (*via)[DN] = cs_mem(DN * DN);
    if(!g || !p || !d || !via || !dm_net(g, cs_opt(0))) return false;
    if(!dm_joined(g)) return not_joined();
    int deg[DN] = { 0 }, st = -1, en = -1, how = cs_opt(3);
    num_t sum = 0;
    for(int i = 0; i < g->m; i++) { deg[g->arc[i].a]++; deg[g->arc[i].b]++; sum += g->arc[i].w; }
    if(how != 1 && cs_txt(4)[0] && dm_list(g, cs_txt(4), &st, 1) < 1) return false;
    if(how == 2) {
        if(st < 0) return cs_err("Start: one of the nodes", NULL);
        if(!cs_txt(5)[0]) return cs_err("Finish: one of the nodes", NULL);
        if(dm_list(g, cs_txt(5), &en, 1) < 1) return false;
        if(st == en) return cs_err("Start and Finish are the same", "Choose: at the same place");
    }
    dm_floyd(g, d, via);
    p->g = g; p->d = d; p->via = via; p->least = -1;
    memset(p->mate, -1, sizeof p->mate);
    int odd = 0;
    char t[200] = "", w[80];
    int k = 0;
    for(int i = 0; i < g->n; i++) {
        bool o = deg[i] & 1;
        if(o) { odd++; CS_APP(t, k, "%s%s", k ? ", " : "", g->name[i]); }
        if(o != (how == 2 && (i == st || i == en))) p->odd[p->n++] = i;
    }
    p->loose = how == 1 && p->n ? 2 : 0;
    if(p->n > 10) return cs_err("Too many odd nodes", "At most 10");
    pairs_t *q = cs_mem((int)sizeof *q);
    if(!q) return false;
    *q = *p;
    pair_up(q, 0, 0);
    num_t least = q->least;
    cs_answer("Shortest route: %s + %s = %s", dm_str(sum), dm_str(least), dm_str(sum + least));
    if(how == 1 && p->n) { int e[2], c = 0; for(int i = 0; i < p->n; i++) if(q->best[i] == i && c < 2) e[c++] = p->odd[i]; cs_answer("Start at %s, finish at %s (or back)", g->name[e[0]], g->name[e[1]]); }
    int rep[DN] = { 0 };
    char again[200] = "";
    int ra = 0;
    for(int i = 0; i < p->n; i++) if(q->best[i] > i) for(int a = p->odd[i], b = p->odd[q->best[i]]; a != b; a = via[a][b]) {
        int c = via[a][b];
        rep[a]++; rep[c]++;
        CS_APP(again, ra, "%s%s%s%s", ra ? ", " : "", g->name[a], dm_sep(g), g->name[c]);
    }
    if(ra) cs_answer("Walk twice: %s", again);
    cs_working();
    cs_note("1. Nodes of odd degree");
    if(odd) cs_say("Odd nodes: %s", t);
    else cs_say("None: every degree is even, the graph is Eulerian");
    if(how == 2) cs_say("The route starts at %s and ends at %s: those two must be odd, all others even", g->name[st], g->name[en]);
    if(how == 1 && p->n) cs_say("Starting and finishing at two odd nodes, only the others are paired");
    if(p->n) {
        cs_note("2. Shortest distances between %s", how == 2 ? "the nodes to mend" : "them");
        for(int i = 0; i < p->n; i++) for(int j = i + 1; j < p->n; j++) {
            dm_way(g, via, p->odd[i], p->odd[j], w, sizeof w);
            cs_say("%s to %s: %s (%s)", g->name[p->odd[i]], g->name[p->odd[j]], dm_str(d[p->odd[i]][p->odd[j]]), w);
        }
        cs_note("3. Pairings");
        if(how != 1 ? p->n <= 6 : p->n <= 4) { p->say = true; pair_up(p, 0, 0); }
        else cs_say("%d ways to pair them, all tried", q->count);
        cs_say("Least to repeat: %s", dm_str(least));
    }
    cs_note("%d. All the arcs once, and the repeats", p->n ? 4 : 2);
    cs_say("All arcs: %s", dm_str(sum));
    cs_say("%s + %s = %s", dm_str(sum), dm_str(least), dm_str(sum + least));
    cs_note("How often the route is at each node");
    cs_tab(3);
    cs_cell("Node"); cs_cell("Degree"); cs_cell("Times there");
    for(int i = 0; i < g->n; i++) {
        int e = deg[i] + rep[i], x = e / 2 + (e & 1);
        cs_cell("%s", g->name[i]);
        if(rep[i]) cs_cell("%d + %d", deg[i], rep[i]); else cs_cell("%d", deg[i]);
        if(how == 0 && i == st) cs_cell("%d, and back at the end", x); else cs_cell("%d", x);
    }
    cs_tab_end();
    cs_note("Times there = (degree with the repeats) / 2: each visit uses two arcs");
    return true;
}

//--- Travelling salesperson ---------------------------------------------------------------------------

static num_t nearest(net_t const *g, num_t d[DN][DN], int st, int8_t *tour)
{
    int seen = 1 << st, u = st;
    num_t s = 0;
    tour[0] = (int8_t)st;
    for(int k = 1; k < g->n; k++) {
        int b = -1;
        for(int j = 0; j < g->n; j++) if(!(seen >> j & 1) && (b < 0 || d[u][j] < d[u][b])) b = j;
        s += d[u][b];
        seen |= 1 << b;
        tour[k] = (int8_t)b;
        u = b;
    }
    return s + d[u][st];
}
/* the bound with node x left out; say: with its working */
static num_t lower(net_t *g, num_t d[DN][DN], int x, bool say)
{
    int n = g->n, in = 1 << (x ? 0 : 1);
    num_t s = 0;
    char t[200] = "", add[160] = "";
    int k = 0, ka = 0;
    for(int c = 1; c < n - 1; c++) {
        int a = -1, b = -1;
        for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(i != x && j != x && (in >> i & 1) && !(in >> j & 1) && (a < 0 || d[i][j] < d[a][b])) { a = i; b = j; }
        in |= 1 << b;
        s += d[a][b];
        arc_t e = { a, b, 0 };
        CS_APP(t, k, "%s%s %s", k ? ", " : "", arc_name(g, &e), dm_str(d[a][b]));
        CS_APP(add, ka, "%s%s", ka ? " + " : "", dm_str(d[a][b]));
    }
    int p = -1, q = -1;
    for(int j = 0; j < n; j++) if(j != x) { if(p < 0 || d[x][j] < d[x][p]) { q = p; p = j; } else if(q < 0 || d[x][j] < d[x][q]) q = j; }
    num_t two = d[x][p] + (q < 0 ? d[x][p] : d[x][q]);
    if(say) {
        cs_say("Without %s, minimum spanning tree: %s", g->name[x], t);
        cs_say("%s = %s", add, dm_str(s));
        if(q >= 0) cs_say("Two shortest arcs from %s: %s%s%s %s, %s%s%s %s", g->name[x], g->name[x], dm_sep(g), g->name[p], dm_str(d[x][p]), g->name[x], dm_sep(g), g->name[q], dm_str(d[x][q]));
        cs_say("%s + %s + %s = %s", dm_str(s), dm_str(d[x][p]), dm_str(q < 0 ? d[x][p] : d[x][q]), dm_str(s + two));
    }
    return s + two;
}
static cs_field_t const f_tsp[] = { NET_ROWS, { "Start=", CF_NODES, NULL, "A" }, { "Delete=", CF_NODES, NULL, "A" }, { "Lower bounds:", CF_WORD, NULL, "" }, { "Upper bounds:", CF_WORD, NULL, "" } };
/* bounds that the question gives: which are the best */
static bool given_bounds(void)
{
    char it[12][20], t[2][20] = { "", "" };
    for(int e = 0; e < 2; e++) {
        int n = cs_list(cs_txt(5 + e), it, 12);
        num_t b = 0, v;
        if(n < 1) return cs_err(e ? "Upper bounds: 48,51" : "Lower bounds: 15,19", "or leave both empty");
        for(int i = 0; i < n; i++) { if(!dm_num(it[i], &v)) return cs_err("Bounds: numbers", it[i]); if(!i || (e ? v < b : v > b)) b = v; }
        snprintf(t[e], sizeof t[e], "%s", dm_str(b));
    }
    cs_answer("Best lower bound: %s", t[0]);
    cs_answer("Best upper bound: %s", t[1]);
    cs_working();
    cs_say("The largest lower bound and the smallest upper bound: the closest to the answer from each side");
    cs_say("%s " CS_LE " T " CS_LE " %s", t[0], t[1]);
    return true;
}
static bool run_tsp(void)
{
    if(cs_txt(5)[0] || cs_txt(6)[0]) return given_bounds();
    net_t *g = cs_mem((int)sizeof *g);
    num_t (*d)[DN] = cs_mem((int)sizeof(num_t[DN][DN]));
    int8_t (*via)[DN] = cs_mem(DN * DN);
    if(!g || !d || !via || !dm_net(g, cs_opt(0))) return false;
    if(!dm_joined(g)) return not_joined();
    int n = g->n, st = 0, del = 0;
    if(n < 3) return cs_err("At least 3 places", NULL);
    if(cs_txt(3)[0] && dm_list(g, cs_txt(3), &st, 1) < 1) return false;
    if(cs_txt(4)[0] && dm_list(g, cs_txt(4), &del, 1) < 1) return false;
    dm_floyd(g, d, via);
    bool gaps = false;
    for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(i != j) { if(g->d[i][j] < 0) gaps = true; else if(cs_opt(0)) { d[i][j] = g->d[i][j]; via[i][j] = (int8_t)j; } }
    int8_t tour[DN + 1], t2[DN + 1];
    num_t up = nearest(g, d, st, tour), low = lower(g, d, del, false), bu = up, bl = low;
    int bi = st, bj = del;
    for(int i = 0; i < n; i++) {
        num_t u = nearest(g, d, i, t2), l = lower(g, d, i, false);
        if(u < bu) { bu = u; bi = i; }
        if(l > bl) { bl = l; bj = i; }
    }
    char t[200] = "", add[200] = "";
    int k = 0, ka = 0;
    tour[n] = (int8_t)st;
    for(int i = 0; i <= n; i++) { CS_APP(t, k, "%s%s", k ? CS_ARROW : "", g->name[tour[i]]); if(i) CS_APP(add, ka, "%s%s", ka ? " + " : "", dm_str(d[tour[i - 1]][tour[i]])); }
    cs_answer("Upper bound: %s", dm_str(up));
    cs_answer("Lower bound: %s", dm_str(low));
    if(low == up) cs_answer("They are equal: %s is the least", dm_str(up));
    cs_working();
    cs_note("Upper bound: nearest neighbour from %s", g->name[st]);
    if(gaps) cs_say("(where there is no arc, the shortest way round)");
    cs_say("%s", t);
    cs_say("%s = %s", add, dm_str(up));
    if(gaps) {
        char way[260] = "";
        int kw = 0;
        CS_APP(way, kw, "%s", g->name[st]);
        for(int i = 1; i <= n; i++) for(int a = tour[i - 1]; a != tour[i]; ) { a = via[a][tour[i]]; CS_APP(way, kw, "%s%s", dm_sep(g), g->name[a]); }
        cs_say("On the network: %s", way);
    }
    cs_note("Lower bound: delete %s", g->name[del]);
    lower(g, d, del, true);
    cs_note("So the shortest tour T: %s " CS_LE " T " CS_LE " %s", dm_str(low), dm_str(up));
    cs_note("From every start, and with every place deleted");
    cs_tab(3);
    cs_cell(" "); cs_cell("Start here: upper"); cs_cell("Delete: lower");
    for(int i = 0; i < n; i++) { num_t u = nearest(g, d, i, t2), l = lower(g, d, i, false); cs_cell("%s", g->name[i]); cs_cell("%s", dm_str(u)); cs_cell("%s", dm_str(l)); }
    cs_tab_end();
    cs_say("Best upper bound: %s (from %s), the smallest", dm_str(bu), g->name[bi]);
    cs_say("Best lower bound: %s (delete %s), the largest", dm_str(bl), g->name[bj]);
    /* every order tried (sets of places against the last one): what a claim can be checked with */
    if(n <= 12) {
        int full = 1 << (n - 1);
        int32_t *f = cs_mem(full * (n - 1) * (int)sizeof *f);
        int8_t *from = f ? cs_mem(full * (n - 1)) : NULL;
        if(!from) return true;
        num_t most = 0;
        for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) if(d[i][j] > most) most = d[i][j];
        if(most > 100000000) return true;
        for(int s = 1; s < full; s++) for(int j = 0; j < n - 1; j++) {
            int32_t b = INT32_MAX;
            int8_t w = -1;
            if(s >> j & 1) {
                int r = s & ~(1 << j);
                if(!r) b = (int32_t)d[0][j + 1];
                else for(int i = 0; i < n - 1; i++) if(r >> i & 1) { int32_t v = f[r * (n - 1) + i] + (int32_t)d[i + 1][j + 1]; if(v < b) { b = v; w = (int8_t)i; } }
            }
            f[s * (n - 1) + j] = b;
            from[s * (n - 1) + j] = w;
        }
        num_t best = -1;
        int e = 0;
        for(int j = 0; j < n - 1; j++) { num_t v = f[(full - 1) * (n - 1) + j] + d[j + 1][0]; if(best < 0 || v < best) { best = v; e = j; } }
        k = 0;
        CS_APP(t, k, "%s", g->name[0]);
        for(int s = full - 1; e >= 0; ) { int w = from[s * (n - 1) + e]; CS_APP(t, k, CS_ARROW "%s", g->name[e + 1]); s &= ~(1 << e); e = w; }
        CS_APP(t, k, CS_ARROW "%s", g->name[0]);
        cs_note("To check a claim: every order tried");
        cs_say("The shortest tour of all is %s: %s", dm_str(best), t);
    }
    return true;
}

//--- Shortest path ------------------------------------------------------------------------------------

static cs_field_t const f_sp[] = { NET_ROWS, { "Do", CF_CHOICE, "Dijkstra: A to B|Floyd: every pair", "0" }, { "Start=", CF_NODES, NULL, "A" }, { "End=", CF_NODES, NULL, "" }, { "Arcs go", CF_CHOICE, "Both ways|From, To only", "0" } };
static bool s_sp(int i) { return i == 4 || i == 5 ? !cs_opt(3) : i == 6 ? !cs_opt(0) : net_row(i); }
static void two_tables(net_t const *g, num_t d[DN][DN], int8_t via[DN][DN])
{
    for(int which = 0; which < 2; which++) {
        cs_tab(g->n + 1);
        cs_cell(which ? "Route" : "Dist");
        for(int i = 0; i < g->n; i++) cs_cell("%s", g->name[i]);
        for(int i = 0; i < g->n; i++) {
            cs_cell("%s", g->name[i]);
            for(int j = 0; j < g->n; j++) if(which) cs_cell("%s", via[i][j] < 0 ? "-" : g->name[via[i][j]]); else if(d[i][j] < 0) cs_cell(CS_INF); else if(i == j) cs_cell("-"); else cs_cell("%s", dm_str(d[i][j]));
        }
        cs_tab_end();
    }
}
static bool run_sp(void)
{
    net_t *g = cs_mem((int)sizeof *g);
    if(!g || !dm_net(g, cs_opt(0) | (!cs_opt(0) && cs_opt(6) ? 2 : 0))) return false;
    int n = g->n, st, en = -1;
    if(cs_opt(3)) {
        num_t (*d)[DN] = cs_mem((int)sizeof(num_t[DN][DN]));
        int8_t (*via)[DN] = cs_mem(DN * DN);
        if(!d || !via) return false;
        dm_floyd(g, d, via);
        cs_answer("Shortest distances between all pairs:");
        two_tables(g, d, via);
        cs_note("Route: the next node on the way from the row's to the column's. Read again from there");
        cs_working();
        if(n > 7) { cs_say("(each step is shown for up to 7 nodes)"); return true; }
        for(int i = 0; i < n; i++) for(int j = 0; j < n; j++) { d[i][j] = i == j ? 0 : g->d[i][j]; via[i][j] = (int8_t)(d[i][j] >= 0 ? j : -1); }
        cs_note("At the start");
        two_tables(g, d, via);
        for(int k = 0; k < n; k++) {
            for(int i = 0; i < n; i++) for(int j = 0; j < n; j++)
                if(d[i][k] >= 0 && d[k][j] >= 0 && (d[i][j] < 0 || d[i][k] + d[k][j] < d[i][j])) { d[i][j] = d[i][k] + d[k][j]; via[i][j] = via[i][k]; }
            cs_note("%d. Through %s", k + 1, g->name[k]);
            two_tables(g, d, via);
        }
        return true;
    }
    if(!cs_txt(4)[0]) return cs_err("Start: one of the nodes", NULL);
    if(dm_list(g, cs_txt(4), &st, 1) < 1 || (cs_txt(5)[0] && dm_list(g, cs_txt(5), &en, 1) < 1)) return false;
    num_t d[DN];
    int8_t via[DN][DN], from[DN], order[DN];
    char (*tried)[64] = cs_mem(DN * 64);
    if(!tried) return false;
    int seen = 0, no = 0;
    for(int i = 0; i < n; i++) { d[i] = -1; from[i] = -1; order[i] = 0; }
    d[st] = 0;
    strcpy(tried[st], "0");
    while(1) {
        int u = -1;
        for(int i = 0; i < n; i++) if(!(seen >> i & 1) && d[i] >= 0 && (u < 0 || d[i] < d[u])) u = i;
        if(u < 0) break;
        seen |= 1 << u;
        order[u] = (int8_t)++no;
        for(int j = 0; j < n; j++) if(!(seen >> j & 1) && g->d[u][j] >= 0 && (d[j] < 0 || d[u] + g->d[u][j] < d[j])) {
            d[j] = d[u] + g->d[u][j];
            from[j] = (int8_t)u;
            int k = (int)strlen(tried[j]);
            snprintf(tried[j] + k, 64 - k, "%s%s", k ? " " : "", dm_str(d[j]));
        }
    }
    memset(via, -1, sizeof via);
    char t[120], add[160];
    if(en >= 0) {
        if(d[en] < 0) cs_answer("There is no way from %s to %s", g->name[st], g->name[en]);
        else {
            for(int i = en; i != st; i = from[i]) via[(int)from[i]][en] = (int8_t)i;
            dm_way(g, via, st, en, t, sizeof t);
            cs_answer("Shortest path: %s, length %s", t, dm_str(d[en]));
        }
    }
    else cs_answer("Shortest distances from %s:", g->name[st]);
    cs_working();
    cs_note("Dijkstra: always the unlabelled node with the smallest working value next");
    cs_tab(4);
    cs_cell("Node"); cs_cell("Order"); cs_cell("Final"); cs_cell("Working values");
    for(int i = 0; i < n; i++) {
        cs_cell("%s", g->name[i]);
        if(d[i] < 0) { cs_cell("-"); cs_cell("-"); cs_cell(" "); continue; }
        cs_cell("%d", order[i]); cs_cell("%s", dm_str(d[i])); cs_cell("%s", tried[i]);
    }
    cs_tab_end();
    if(en >= 0 && d[en] >= 0 && en != st) {
        cs_note("Back from %s: the arcs whose length is the difference of the labels", g->name[en]);
        for(int i = en; i != st; i = from[i]) cs_say("%s: %s - %s = %s (%s%s%s)", g->name[i], dm_str(d[i]), dm_str(d[(int)from[i]]), dm_str(d[i] - d[(int)from[i]]), g->name[(int)from[i]], dm_sep(g), g->name[i]);
        int k = 0;
        add[0] = 0;
        for(int i = st; i != en; i = via[i][en]) CS_APP(add, k, "%s%s", k ? " + " : "", dm_str(g->d[i][(int)via[i][en]]));
        cs_say("%s = %s", add, dm_str(d[en]));
    }
    else if(en < 0) for(int i = 0; i < n; i++) if(i != st && d[i] >= 0) {
        for(int j = i; j != st; j = from[j]) via[(int)from[j]][i] = (int8_t)j;
        dm_way(g, via, st, i, t, sizeof t);
        cs_say("%s: %s (%s)", g->name[i], dm_str(d[i]), t);
    }
    return true;
}

#define EX_NET "0;A:B:7/A:D:5/B:C:8/B:D:9/B:E:7/C:E:5/D:E:15/D:F:6/E:F:8;"
static cs_tool_t const tools[] = {
    { "Minimum Spanning Tree", "Spanning Tree", "kruskal prim minimum connector mst spanning tree cable pipe connect connected connections install all the places least total length time cost maximum network", 8, f_mst, run_mst, s_mst, NULL, EX_NET ";0;A;0;;", .list = "Spanning Tree" },
    { "Route Inspection", "Route Inspection", "chinese postman route inspection every each arc street road roads streets at least once travel drive odd nodes degree shortest walk along", 6, f_cpp, run_cpp, s_cpp, NULL, "0;A:B:7/A:C:9/A:D:6/B:C:5/B:E:8/C:D:4/C:E:10/D:F:11/E:F:6;;0;A;" },
    { "Travelling Salesperson", "Travelling Salesperson", "travelling salesman salesperson tsp upper bound lower bound nearest neighbour algorithm deleting vertex hamiltonian cycle tour deliver visit every place return best bounds", 7, f_tsp, run_tsp, net_row, NULL, "1;;:12:9:15:20/::7:10:14/:::11:16/::::8;A;A", .list = "Salesperson (TSP)" },
    { "Least Distance: Dijkstra", "Dijkstra, Floyd", "dijkstra shortest path route quickest floyd warshall complete table of least distances", 7, f_sp, run_sp, s_sp, NULL, EX_NET ";0;A;F;0", .list = "Dijkstra, Floyd" },
};
cs_topic_t const dm_nets = { "Networks", (int)(sizeof tools / sizeof *tools), tools };
CS_KEEP(dm_nets);
