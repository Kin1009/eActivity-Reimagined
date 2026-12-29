/* CG100+: Discrete, graphs (dm.h; 7367 section DA): what a graph is (Eulerian, Hamiltonian, planar, bipartite...), isomorphism, Euler's formula. */
#include "dm.h"

static cs_sheet_t const s_edges = { "Arcs", SH_ARCS, SK_ROWS, 40, 2, "LFrom|LTo", "arc", "arcs", NULL };       /* the networks' arcs, the lengths not shown */
static cs_sheet_t const s_arcs2 = { "Arcs of graph 2", SH_ARCS2, SK_ROWS, 40, 2, "LFrom|LTo", "arc", "arcs", NULL };
static cs_sheet_t const s_adj = { "Adjacency matrix", SH_ADJ, SK_SYM, 12, 12, "A", "node", "nodes", NULL };

typedef struct { int n, e, loops; bool simple; net_t g; uint8_t a[DN][DN]; uint32_t adj[DN]; int deg[DN]; } gr_t;     /* a: how many arcs between two; adj: the neighbours as bits */
static int bits(unsigned v) { return __builtin_popcount(v); }

static bool read_graph(gr_t *q, cs_sheet_t const *s)
{
    int nr, nc;
    memset(q, 0, sizeof *q);
    net_t *g = &q->g;
    cs_size(s, &nr, &nc);
    if(!nr) return cs_err("No arcs typed yet", "OK on their row opens the table");
    if(s->kind == SK_SYM) {
        for(int i = 0; i < nr; i++) if(dm_node(g, cs_rname(s, i), true) != i) return cs_err("Two nodes have the same name", cs_rname(s, i));
        for(int i = 0; i < nr; i++) for(int j = i; j < nr; j++) {
            num_t v = 0;
            char const *c = cs_cellat(s, i, j);
            if(c[0] && strcmp(c, "-") && (!dm_num(c, &v) || v < 0 || v % 1000 || v > 9000 || (i == j && v % 2000))) return cs_err("Matrix: whole numbers of arcs", i == j ? "a loop counts 2" : "0 or 1, 2 for two arcs");
            q->a[i][j] = q->a[j][i] = (uint8_t)(v / (i == j ? 2000 : 1000));
        }
    }
    else {
        for(int pass = 0; pass < 2; pass++) for(int r = 0; r < nr; r++) {
            char const *a = cs_cellat(s, r, 0), *b = cs_cellat(s, r, 1);
            static char t[24];
            if(!a[0] && !b[0]) continue;
            snprintf(t, sizeof t, "Row %d:", r + 1);
            if(!a[0]) return cs_err(t, "From: a letter");
            int x = dm_node(g, a, true), y = b[0] ? dm_node(g, b, true) : -2;     /* (From alone: a node without arcs) */
            if(x < 0 || y == -1) return cs_err("At most 20 nodes", "names of 1 to 5 letters");
            if(!pass) { if(r == nr - 1) dm_sort_nodes(g); continue; }
            if(y < 0) continue;
            q->a[x][y]++;
            if(x != y) q->a[y][x]++;
        }
        if(!g->n) return cs_err("No arcs typed yet", NULL);
    }
    q->n = g->n;
    q->simple = true;
    for(int i = 0; i < q->n; i++) for(int j = i; j < q->n; j++) {
        int k = q->a[i][j];
        q->e += k;
        if(i == j) { q->deg[i] += 2 * k; q->loops += k; }
        else { q->deg[i] += k; q->deg[j] += k; if(k) { q->adj[i] |= 1 << j; q->adj[j] |= 1 << i; } }
        if(i == j ? k > 0 : k > 1) q->simple = false;
        for(int c = 0; c < k; c++) if(g->m < DARCS) g->arc[g->m++] = (arc_t){ i, j, 1000 };
    }
    return true;
}
static unsigned reach(uint32_t const *adj, unsigned from, unsigned in)
{
    unsigned seen = from & in, old = 0;
    while(seen != old) { old = seen; for(int i = 0; i < DN; i++) if(old >> i & 1) seen |= adj[i] & in; }
    return seen;
}
static char *names(gr_t const *q, unsigned set)
{
    static char t[4][90];
    static int k;
    char *o = t[k++ & 3];
    int n = 0;
    o[0] = 0;
    for(int i = 0; i < q->n; i++) if(set >> i & 1) { snprintf(o + n, 90 - n, "%s%s", n ? ", " : "", q->g.name[i]); n = (int)strlen(o); }
    return o;
}

//--- Planar? (Demoucron, Malgrange and Pertuiset: one block at a time, path by path into a face) ------

typedef struct { int n; int8_t v[40]; } face_t;
static bool block_planar(uint32_t const *full, unsigned in, face_t *f)          /* in: a block of 3 nodes or more */
{
    uint32_t left[DN], adj[DN];
    int nf = 0;
    memset(left, 0, sizeof left);
    for(int i = 0; i < DN; i++) adj[i] = in >> i & 1 ? full[i] & in : 0;
    /* a cycle to begin with: from an arc a-b, the way back without it */
    int a = __builtin_ctz(in), b = __builtin_ctz(adj[a]), prev[DN], q[DN], h = 0, t = 0;
    unsigned seen = 1u << a;
    q[t++] = a;
    while(h < t) { int u = q[h++]; for(int v = 0; v < DN; v++) if(adj[u] >> v & 1 && !(seen >> v & 1) && !(u == a && v == b)) { seen |= 1u << v; prev[v] = u; q[t++] = v; } }
    if(!(seen >> b & 1)) return true;
    f[0].n = 0;
    for(int v = b; ; v = prev[v]) { f[0].v[f[0].n++] = (int8_t)v; if(v == a) break; }
    f[1] = f[0];
    nf = 2;
    unsigned done = 0;                                  /* nodes drawn; left: arcs drawn */
    for(int i = 0; i < f[0].n; i++) { int u = f[0].v[i], v = f[0].v[(i + 1) % f[0].n]; done |= 1u << u; left[u] |= 1u << v; left[v] |= 1u << u; }
    while(1) {
        int best = 99, bf = -1, s0 = -1, s1 = -1;
        unsigned inside = 0;
        #define TRY(att, ins) do { unsigned at_ = (att); int c_ = 0, w_ = -1; \
            for(int z_ = 0; z_ < nf; z_++) { unsigned m_ = 0; for(int y_ = 0; y_ < f[z_].n; y_++) m_ |= 1u << f[z_].v[y_]; if((at_ & ~m_) == 0) { c_++; w_ = z_; } } \
            if(!c_) return false; \
            if(c_ < best) { best = c_; bf = w_; s0 = __builtin_ctz(at_); s1 = __builtin_ctz(at_ & (at_ - 1)); inside = (ins); } } while(0)
        for(int u = 0; u < DN; u++) for(int v = u + 1; v < DN; v++) if(done >> u & 1 && done >> v & 1 && adj[u] >> v & 1 && !(left[u] >> v & 1)) TRY(1u << u | 1u << v, 0);
        for(unsigned rest = in & ~done; rest; ) {
            unsigned c = reach(adj, rest & -rest, in & ~done), att = 0;
            rest &= ~c;
            for(int i = 0; i < DN; i++) if(c >> i & 1) att |= adj[i] & done;
            TRY(att, c);
        }
        if(best == 99) return true;
        /* the path from s0 to s1 through its inside */
        int path[DN + 2], np = 0;
        if(!inside) { path[np++] = s0; path[np++] = s1; }
        else {
            h = t = 0;
            q[t++] = s1; seen = 1u << s1;
            while(h < t && !(seen >> s0 & 1)) { int u = q[h++]; for(int v = 0; v < DN; v++) if(adj[u] >> v & 1 && !(seen >> v & 1) && (inside >> v & 1 || (v == s0 && u != s1))) { seen |= 1u << v; prev[v] = u; q[t++] = v; } }
            for(int v = s0; ; v = prev[v]) { path[np++] = v; if(v == s1) break; }
        }
        for(int i = 0; i + 1 < np; i++) { left[path[i]] |= 1u << path[i + 1]; left[path[i + 1]] |= 1u << path[i]; done |= 1u << path[i] | 1u << path[i + 1]; }
        face_t o = f[bf], *x = &f[bf], *y = &f[nf++];
        int i0 = 0, i1 = 0;
        for(int i = 0; i < o.n; i++) { if(o.v[i] == s0) i0 = i; if(o.v[i] == s1) i1 = i; }
        x->n = y->n = 0;
        for(int i = i0; ; i = (i + 1) % o.n) { x->v[x->n++] = o.v[i]; if(i == i1) break; }
        for(int i = np - 2; i > 0; i--) x->v[x->n++] = (int8_t)path[i];
        for(int i = i1; ; i = (i + 1) % o.n) { y->v[y->n++] = o.v[i]; if(i == i0) break; }
        for(int i = 1; i < np - 1; i++) y->v[y->n++] = (int8_t)path[i];
    }
}
/* every block: two arcs at a node are in the same one when their ends still meet without it */
static bool planar(uint32_t const *adj, int n, face_t *f)
{
    uint32_t did[DN] = { 0 };
    for(int u = 0; u < n; u++) for(int v = 0; v < n; v++) if(adj[u] >> v & 1 && !(did[u] >> v & 1)) {
        /* the block of the arc u-v: grown by nodes on a cycle with it */
        unsigned block = 1u << u | 1u << v;
        for(bool more = true; more; ) {
            more = false;
            for(int w = 0; w < n; w++) if(!(block >> w & 1)) {
                /* w is in it if two ways from w reach two different nodes of it without meeting: no single node cuts w off */
                bool in = true;
                unsigned all = (1u << n) - 1;
                unsigned r = reach(adj, 1u << w, all);
                if(!(r & block)) continue;
                for(int c = 0; c < n && in; c++) if(c != w) { unsigned rr = reach(adj, 1u << w, all & ~(1u << c)); if(!(rr & block & ~(1u << c))) in = false; }
                if(in) { block |= 1u << w; more = true; }
            }
        }
        for(int i = 0; i < n; i++) if(block >> i & 1) did[i] |= adj[i] & block;
        if(bits(block) > 2 && !block_planar(adj, block, f)) return false;
    }
    return true;
}
/* Kuratowski: arcs taken out as long as it stays non-planar: what is left is a subdivision of K5 or K3,3 */
static void say_kuratowski(gr_t const *q, face_t *f)
{
    uint32_t a[DN];
    memcpy(a, q->adj, sizeof a);
    for(int u = 0; u < q->n; u++) for(int v = u + 1; v < q->n; v++) if(a[u] >> v & 1) {
        a[u] &= ~(1 << v); a[v] &= ~(1 << u);
        if(planar(a, q->n, f)) { a[u] |= 1 << v; a[v] |= 1 << u; }
    }
    unsigned main = 0, mid = 0;
    int most = 0;
    for(int i = 0; i < q->n; i++) { int d = bits(a[i]); if(d > most) most = d; if(d > 2) main |= 1u << i; if(d == 2) mid |= 1u << i; }
    char t[300] = "";
    int k = 0;
    for(int u = 0; u < q->n; u++) if(main >> u & 1) for(int v = 0; v < q->n; v++) if(a[u] >> v & 1) {
        int p = u, c = v;
        char w[60];
        int kw = snprintf(w, sizeof w, "%s%s%s", q->g.name[u], dm_sep(&q->g), q->g.name[v]);
        while(!(main >> c & 1)) { int nx = __builtin_ctz(a[c] & ~(1u << p)); p = c; c = nx; CS_APP(w, kw, "%s%s", dm_sep(&q->g), q->g.name[c]); }
        if(u < c) CS_APP(t, k, "%s%s", k ? ", " : "", w);
    }
    cs_say("It has a subgraph that is %s %s: %s", mid ? "a subdivision of" : "isomorphic to", most > 3 ? "K5" : "K3,3", t);
    if(most > 3) cs_say("The 5 nodes, each joined to all others: %s", names(q, main));
    else {
        int x = __builtin_ctz(main);
        unsigned one = 1u << x, two = 0;
        for(int v = 0; v < q->n; v++) if(a[x] >> v & 1) { int p = x, c = v; while(!(main >> c & 1)) { int nx = __builtin_ctz(a[c] & ~(1u << p)); p = c; c = nx; } two |= 1u << c; }
        one = main & ~two;
        cs_say("The two sets of 3, each joined to all of the other: {%s} and {%s}", names(q, one), names(q, two));
    }
    cs_say("So by Kuratowski's theorem it is not planar");
}

//--- What a graph is ----------------------------------------------------------------------------------

/* a cycle through every node: which last nodes are possible for each set that begins with node 0 */
static long ham_steps;
static int ham_from(uint32_t const *adj, int n, int k, unsigned seen, int8_t *way)      /* 1 yes, 0 no, -1 not settled */
{
    int u = way[k - 1];
    unsigned all = (1u << n) - 1, rest = all & ~seen;
    if(!rest) return adj[u] & 1;
    if(++ham_steps > 150000) return -1;
    for(int i = 0; i < n; i++) if(rest >> i & 1 && bits(adj[i] & (rest | 1u << u | 1)) < 2) return 0;     /* a node with one way only: no cycle through it */
    if((reach(adj, rest & -rest, rest) & rest) != rest) return 0;
    for(int v = 1; v < n; v++) if(rest & adj[u] & 1u << v) { way[k] = (int8_t)v; int r = ham_from(adj, n, k + 1, seen | 1u << v, way); if(r) return r; }
    return 0;
}
static int hamilton(gr_t const *q, int8_t *way)
{
    int n = q->n;
    if(n < 3) return false;
    if(n > 14) { way[0] = 0; ham_steps = 0; return ham_from(q->adj, n, 1, 1, way); }
    uint16_t *end = cs_mem((1 << (n - 1)) * (int)sizeof *end);
    if(!end) return false;
    for(int i = 1; i < n; i++) if(q->adj[0] >> i & 1) end[1 << (i - 1)] = (uint16_t)(1 << i);
    int full = (1 << (n - 1)) - 1;
    for(int s = 1; s <= full; s++) for(int v = 1; v < n; v++) if(end[s] >> v & 1)
        for(int w = 1; w < n; w++) if(!(s >> (w - 1) & 1) && q->adj[v] >> w & 1) end[s | 1 << (w - 1)] |= (uint16_t)(1 << w);
    unsigned last = end[full] & q->adj[0];
    if(!last) return false;
    int s = full, v = __builtin_ctz(last);
    for(int k = n - 1; k > 0; k--) { way[k] = (int8_t)v; s &= ~(1 << (v - 1)); if(s) v = __builtin_ctz(end[s] & q->adj[v]); }
    way[0] = 0;
    return true;
}
/* a trail along every arc, from st */
static void euler(gr_t const *q, int st, char *out, int size)
{
    uint8_t a[DN][DN];
    int stack[DARCS * 2 + 2], n = 0, k = 0;
    memcpy(a, q->a, sizeof a);
    out[0] = 0;
    stack[n++] = st;
    while(n) {
        int u = stack[n - 1], v = 0;
        while(v < q->n && !a[u][v]) v++;
        if(v == q->n) { n--; if(k < size) k += snprintf(out + k, size - k, "%s%s", k ? dm_sep(&q->g) : "", q->g.name[u]); continue; }
        a[u][v]--;
        if(u != v) a[v][u]--;
        stack[n++] = v;
    }
}
static cs_field_t const f_props[] = { { "Graph as:", CF_CHOICE, "Arcs (A to B)|Adjacency matrix", "0" }, { "Arcs:", CF_SHEET, NULL, "", &s_edges }, { "Matrix:", CF_SHEET, NULL, "", &s_adj } };
static bool s_props(int i) { return i == 1 ? !cs_opt(0) : i == 2 ? cs_opt(0) : true; }
static bool run_props(void)
{
    gr_t *q = cs_mem((int)sizeof *q);
    face_t *f = cs_mem(64 * (int)sizeof *f);
    if(!q || !f || !read_graph(q, cs_opt(0) ? &s_adj : &s_edges)) return false;
    int n = q->n, odd = 0, half = n * (n - 1) / 2, on = 0, first = 0;
    unsigned oddset = 0, all = (1u << n) - 1;
    bool con = reach(q->adj, 1, all) == all, pl = planar(q->adj, n, f);
    for(int i = 0; i < n; i++) if(q->deg[i] & 1) { odd++; oddset |= 1u << i; }
    for(int i = n - 1; i >= 0; i--) if(oddset >> i & 1) first = i;
    int8_t way[DN];
    int ham = con ? hamilton(q, way) : 0;
    int faces = 2 - n + q->e;
    cs_answer("%s, %s", !con ? "Not connected" : !odd ? "Eulerian" : odd == 2 ? "Semi-Eulerian" : "Not Eulerian (nor semi-)", ham > 0 ? "Hamiltonian" : ham ? "Hamiltonian: not settled" : "not Hamiltonian");
    if(pl && con) cs_answer("Planar, %d face%s", faces, faces == 1 ? "" : "s"); else cs_answer(pl ? "Planar" : "Not planar");
    cs_answer("%d vertices, %d edges, %s", n, q->e, !q->simple ? "not simple" : con && q->e == n - 1 ? "a tree" : "simple");
    cs_working();
    cs_note("Degrees");
    cs_tab(n + 1);
    cs_cell("Vertex");
    for(int i = 0; i < n; i++) cs_cell("%s", q->g.name[i]);
    cs_cell("Degree");
    for(int i = 0; i < n; i++) { cs_cell("%d", q->deg[i]); on += q->deg[i]; }
    cs_tab_end();
    cs_say("They add up to %d = 2 x %d edges", on, q->e);
    cs_say("A graph with the same degrees may be isomorphic to this one, but need not be");
    cs_note("Eulerian: a closed trail along every edge once");
    if(!con) cs_say("Not connected: %s can't be reached from %s", names(q, all & ~reach(q->adj, 1, all)), q->g.name[0]);
    else {
        char *t = cs_mem(400);
        if(!t) return false;
        if(!odd) cs_say("Connected and every vertex has even degree, so it is Eulerian");
        else if(odd == 2) cs_say("Connected with exactly two vertices of odd degree (%s), so it is semi-Eulerian", names(q, oddset));
        else cs_say("%d vertices have odd degree (%s): Eulerian needs 0, semi-Eulerian exactly 2", odd, names(q, oddset));
        if(odd <= 2) { euler(q, odd ? first : 0, t, 400); cs_say("A trail: %s", t); }
    }
    cs_note("Hamiltonian: a cycle through every vertex once");
    if(ham > 0) {
        char t[120] = "";
        int k = 0;
        for(int i = 0; i <= n; i++) CS_APP(t, k, "%s%s", k ? dm_sep(&q->g) : "", q->g.name[way[i % n]]);
        cs_say("A Hamiltonian cycle: %s", t);
    }
    else cs_say(ham ? "Too many ways to try them all" : "There is none (all ways tried)");
    if(q->simple && n >= 3) {
        int bad = 0, pairs = 0;
        for(int i = 0; i < n; i++) for(int j = i + 1; j < n; j++) if(!(q->adj[i] >> j & 1)) { pairs++; if(q->deg[i] + q->deg[j] < n) bad++; }
        if(!bad) {
            cs_say("Ore's theorem: every two vertices not adjacent have degrees adding to n = %d or more:", n);
            if(!pairs) cs_say("(all are adjacent)");
            for(int i = 0; i < n; i++) for(int j = i + 1; j < n; j++) if(!(q->adj[i] >> j & 1)) cs_say("%s and %s: %d + %d = %d", q->g.name[i], q->g.name[j], q->deg[i], q->deg[j], q->deg[i] + q->deg[j]);
            cs_say("So it is Hamiltonian");
        }
        else if(ham > 0) cs_say("(Ore's theorem doesn't show it: two that are not adjacent have degrees adding to less than %d)", n);
    }
    cs_note("Planar: can be drawn without edges crossing");
    if(pl) {
        if(con) { cs_say("Euler's formula, connected and planar: v - e + f = 2"); cs_say("%d - %d + f = 2, so f = %d", n, q->e, faces); }
        else cs_say("Each part can be drawn so");
    }
    else {
        if(q->simple && n >= 3 && q->e > 3 * n - 6) cs_say("A simple planar graph has e " CS_LE " 3v - 6 = %d, this has %d", 3 * n - 6, q->e);
        say_kuratowski(q, f);
    }
    /* two sets */
    int side[DN];
    memset(side, -1, sizeof side);
    bool two = !q->loops;
    for(int s = 0; s < n; s++) if(side[s] < 0) {
        int st[DN], k = 0;
        side[s] = 0; st[k++] = s;
        while(k) { int u = st[--k]; for(int v = 0; v < n; v++) if(q->adj[u] >> v & 1) { if(side[v] < 0) { side[v] = !side[u]; st[k++] = v; } else if(side[v] == side[u]) two = false; } }
    }
    cs_note("Other properties");
    if(!q->simple) cs_say("Not simple: it has %s", q->loops ? "a loop" : "more than one edge between two vertices");
    else cs_say("Simple: no loops, no two edges between the same vertices");
    if(con) cs_say("Connected%s", q->e == n - 1 ? ", with v - 1 edges: a tree" : "");
    if(two) {
        unsigned l = 0;
        for(int i = 0; i < n; i++) if(!side[i]) l |= 1u << i;
        int p = bits(l), r = n - p;
        cs_say("Bipartite: {%s} and {%s}", names(q, l), names(q, all & ~l));
        if(con && q->simple && q->e == p * r) cs_say("Every pair across is joined: complete bipartite, K%d,%d", p < r ? p : r, p < r ? r : p);
    }
    else cs_say("Not bipartite: it has a cycle of odd length");
    if(q->simple) {
        if(q->e == half) cs_say("Every two are adjacent: the complete graph K%d", n);
        else {
            char t[300] = "";
            int k = 0;
            for(int i = 0; i < n; i++) for(int j = i + 1; j < n; j++) if(!(q->adj[i] >> j & 1)) CS_APP(t, k, "%s%s%s%s", k ? ", " : "", q->g.name[i], dm_sep(&q->g), q->g.name[j]);
            cs_say("Complement: %d - %d = %d edges: %s", half, q->e, half - q->e, t);
        }
    }
    cs_note("Adjacency matrix%s", q->loops ? " (a loop counts 2)" : "");
    cs_tab(n + 1);
    cs_cell(" ");
    for(int i = 0; i < n; i++) cs_cell("%s", q->g.name[i]);
    for(int i = 0; i < n; i++) { cs_cell("%s", q->g.name[i]); for(int j = 0; j < n; j++) cs_cell("%d", q->a[i][j] * (i == j ? 2 : 1)); }
    cs_tab_end();
    dm_draw(&q->g, NULL, false);
    return true;
}

//--- Isomorphic? --------------------------------------------------------------------------------------

static cs_field_t const f_iso[] = { { "Graph 1:", CF_SHEET, NULL, "", &s_edges }, { "Graph 2:", CF_SHEET, NULL, "", &s_arcs2 } };
static bool match(gr_t const *p, gr_t const *q, int8_t *to, int at, unsigned used)
{
    if(at == p->n) return true;
    for(int v = 0; v < q->n; v++) if(!(used >> v & 1) && p->deg[at] == q->deg[v] && p->a[at][at] == q->a[v][v]) {
        bool ok = true;
        for(int i = 0; i < at && ok; i++) ok = p->a[at][i] == q->a[v][(int)to[i]];
        if(!ok) continue;
        to[at] = (int8_t)v;
        if(match(p, q, to, at + 1, used | 1u << v)) return true;
    }
    return false;
}
static void degrees(gr_t const *q, char *t, int size)
{
    int k = 0;
    t[0] = 0;
    for(int d = 0; d < 99; d++) for(int i = 0; i < q->n; i++) if(q->deg[i] == d && k < size) k += snprintf(t + k, size - k, "%s%d", k ? ", " : "", d);
}
static int short_cycles(gr_t const *q, int len)
{
    int c = 0;
    for(int i = 0; i < q->n; i++) for(int j = i + 1; j < q->n; j++) {
        int k = bits(q->adj[i] & q->adj[j]);
        if(len == 3) { if(q->adj[i] >> j & 1) c += k; } else c += k * (k - 1) / 2;
    }
    return len == 3 ? c / 3 : c / 2;
}
static bool run_iso(void)
{
    gr_t *p = cs_mem((int)sizeof *p), *q = cs_mem((int)sizeof *q);
    if(!p || !q || !read_graph(p, &s_edges)) return false;
    if(!read_graph(q, &s_arcs2)) return false;
    char a[90], b[90];
    int8_t to[DN];
    degrees(p, a, sizeof a);
    degrees(q, b, sizeof b);
    bool same = p->n == q->n && p->e == q->e && !strcmp(a, b);
    bool iso = same && match(p, q, to, 0, 0);
    cs_answer(iso ? "Isomorphic" : "Not isomorphic");
    cs_working();
    cs_tab(3);
    cs_cell(" "); cs_cell("Graph 1"); cs_cell("Graph 2");
    cs_cell("Vertices"); cs_cell("%d", p->n); cs_cell("%d", q->n);
    cs_cell("Edges"); cs_cell("%d", p->e); cs_cell("%d", q->e);
    cs_cell("Degrees"); cs_cell("%s", a); cs_cell("%s", b);
    if(same && !iso) for(int l = 3; l < 5; l++) { cs_cell("Cycles of %d", l); cs_cell("%d", short_cycles(p, l)); cs_cell("%d", short_cycles(q, l)); }
    cs_tab_end();
    if(iso) {
        cs_note("Match the vertices so:");
        cs_tab(p->n + 1);
        cs_cell("Graph 1");
        for(int i = 0; i < p->n; i++) cs_cell("%s", p->g.name[i]);
        cs_cell("Graph 2");
        for(int i = 0; i < p->n; i++) cs_cell("%s", q->g.name[(int)to[i]]);
        cs_tab_end();
        cs_note("Each edge of graph 1 is then an edge of graph 2:");
        char t[400] = "";
        int k = 0;
        for(int i = 0; i < p->g.m; i++) CS_APP(t, k, "%s%s%s%s=%s%s%s", k ? ", " : "", p->g.name[p->g.arc[i].a], dm_sep(&p->g), p->g.name[p->g.arc[i].b],
            q->g.name[(int)to[p->g.arc[i].a]], dm_sep(&q->g), q->g.name[(int)to[p->g.arc[i].b]]);
        cs_say("%s", t);
        cs_note("Adjacent vertices stay adjacent, one to one: that is an isomorphism");
    }
    else if(!same) cs_say("Isomorphic graphs have the same number of vertices and edges and the same degrees: these don't");
    else cs_say("The degrees agree, but no way of matching the vertices keeps every edge (all tried)");
    return true;
}

//--- Euler's formula with letters ---------------------------------------------------------------------

static char const *pt;
static bool pbad;
static long long px, py;
static long long p_sum(void);
static long long p_atom(void)
{
    while(*pt == ' ') pt++;
    if(*pt == '(') { pt++; long long v = p_sum(); if(*pt == ')') pt++; else pbad = true; return v; }
    if(*pt == 'X') { pt++; return px; }
    if(*pt == 'Y') { pt++; return py; }
    if(*pt >= '0' && *pt <= '9') { long long v = 0; while(*pt >= '0' && *pt <= '9') { v = v * 10 + *pt++ - '0'; if(v > 1000000) pbad = true; } return v; }
    pbad = true;
    return 0;
}
static long long p_pow(void)
{
    long long v = p_atom();
    if(*pt == '^') { pt++; long long e = p_atom(), r = 1; if(e < 0 || e > 4) { pbad = true; return 0; } while(e--) r *= v; return r; }
    return v;
}
static long long p_mul(void)
{
    long long v = p_pow();
    while(!pbad) { while(*pt == ' ') pt++; if(*pt == '*') { pt++; v *= p_pow(); } else if(*pt == '(' || *pt == 'X' || *pt == 'Y') v *= p_pow(); else break; }
    return v;
}
static long long p_sum(void)
{
    bool neg = *pt == '-';
    if(neg) pt++;
    long long v = neg ? -p_mul() : p_mul();
    while(!pbad && (*pt == '+' || *pt == '-')) { bool m = *pt++ == '-'; long long w = p_mul(); v += m ? -w : w; }
    return v;
}
static long long value(char const *s, long long x, long long y) { pt = s; px = x; py = y; long long v = p_sum(); while(*pt == ' ') pt++; if(*pt) pbad = true; return v; }
static cs_field_t const f_euler[] = { { "Vertices v=", CF_WORD, NULL, "" }, { "Edges e=", CF_WORD, NULL, "" }, { "Faces f=", CF_WORD, NULL, "" } };
static void term(char *t, int *k, int size, long long c, char const *s)
{
    if(!c) return;
    long long a = c < 0 ? -c : c;
    if(*k < size) *k += snprintf(t + *k, size - *k, "%s", *k ? c < 0 ? " - " : " + " : c < 0 ? "-" : "");
    if(*k < size) *k += a == 1 && s[0] ? snprintf(t + *k, size - *k, "%s", s) : snprintf(t + *k, size - *k, "%lld%s", a, s);
}
static bool run_euler(void)
{
    char const *s[3] = { cs_txt(0), cs_txt(1), cs_txt(2) };
    int gone = -1, blank = 0;
    bool lx = false, ly = false;
    pbad = false;
    for(int i = 0; i < 3; i++) {
        if(!s[i][0]) { gone = i; blank++; continue; }
        value(s[i], 1, 1);
        if(pbad) { static char const *const w[3] = { "Vertices: a number, or with x, y", "Edges: a number, or with x, y", "Faces: a number, or with x, y" }; return cs_err(w[i], "e.g. 2x+3"); }
        if(strchr(s[i], 'X')) lx = true;
        if(strchr(s[i], 'Y')) ly = true;
    }
    if(blank > 1) return cs_err("Fill in two of the three", "the empty one is found");
    if(gone >= 0) {
        if(lx || ly) return cs_err("With letters all three are needed", NULL);
        long long v = gone == 0 ? 0 : value(s[0], 0, 0), e = gone == 1 ? 0 : value(s[1], 0, 0), f = gone == 2 ? 0 : value(s[2], 0, 0);
        long long r = gone == 0 ? 2 + e - f : gone == 1 ? v + f - 2 : 2 + e - v;
        if(r < 1 && gone != 1) return cs_err("No connected planar graph", "has these numbers");
        cs_answer("%s = %lld", gone == 0 ? "v" : gone == 1 ? "e" : "f", r);
        cs_working();
        cs_say("Euler's formula for a connected planar graph: v - e + f = 2");
        if(gone == 0) cs_say("v - %lld + %lld = 2", e, f); else if(gone == 1) cs_say("%lld - e + %lld = 2", v, f); else cs_say("%lld - %lld + f = 2", v, e);
        cs_say("%s = %lld", gone == 0 ? "v" : gone == 1 ? "e" : "f", r);
        return true;
    }
    #define G(x, y) (value(s[0], x, y) - value(s[1], x, y) + value(s[2], x, y) - 2)
    if(!lx && !ly) {
        long long d = G(0, 0) + 2;
        cs_answer(d == 2 ? "v - e + f = 2: it fits" : "v - e + f = %lld, not 2", d);
        cs_note(d == 2 ? "A connected planar graph can have these" : "So it isn't a connected planar graph");
        return true;
    }
    long long c0 = G(0, 0), a = (G(1, 0) + G(-1, 0) - 2 * c0) / 2, d = G(1, 0) - c0 - a, c = (G(0, 1) + G(0, -1) - 2 * c0) / 2, e = G(0, 1) - c0 - c, b = G(1, 1) - a - c - d - e - c0;
    #define Q(x, y) (a * (x) * (x) + b * (x) * (y) + c * (y) * (y) + d * (x) + e * (y) + c0)
    bool quad = Q(3, 5) == G(3, 5) && Q(7, 2) == G(7, 2) && Q(-4, 3) == G(-4, 3);
    int found = 0;
    #define EACH(what) for(long long x = lx ? 1 : 0; x <= (lx ? ly ? 60 : 500 : 0); x++) for(long long y = ly ? 1 : 0; y <= (ly ? 60 : 0); y++) if(!G(x, y)) { \
        long long v = value(s[0], x, y), ed = value(s[1], x, y), f = value(s[2], x, y); if(v < 1 || f < 1 || ed < v - 1) continue; char w[40] = ""; int k = 0; \
        if(lx) { CS_APP(w, k, "x = %lld", x); } if(ly) { CS_APP(w, k, "%sy = %lld", k ? ", " : "", y); } what }
    EACH( if(found++ < 8) cs_answer("%s: v = %lld, e = %lld, f = %lld", w, v, ed, f); )
    if(!found) cs_answer("No positive whole numbers fit");
    cs_working();
    cs_say("Euler's formula for a connected planar graph: v - e + f = 2");
    char low[3][CS_VLEN];
    for(int i = 0; i < 3; i++) { int k = 0; for(; s[i][k]; k++) low[i][k] = s[i][k] >= 'A' && s[i][k] <= 'Z' ? (char)(s[i][k] + 32) : s[i][k]; low[i][k] = 0; }
    cs_say("(%s) - (%s) + (%s) = 2", low[0], low[1], low[2]);
    if(quad) {
        char t[120] = "";
        int k = 0;
        bool turn = a < 0 || (!a && c < 0);
        long long z = turn ? -1 : 1;
        term(t, &k, sizeof t, z * a, "x^2"); term(t, &k, sizeof t, z * b, "xy"); term(t, &k, sizeof t, z * c, "y^2"); term(t, &k, sizeof t, z * d, "x"); term(t, &k, sizeof t, z * e, "y"); term(t, &k, sizeof t, z * c0, "");
        cs_say("%s = 0", k ? t : "0");
        long long A = lx ? a : c, B = lx ? d : e, D = B * B - 4 * A * c0;
        if(!(lx && ly) && A && D >= 0) {
            long long r = 0;
            while((r + 1) * (r + 1) <= D) r++;
            char const *l = lx ? "x" : "y";
            if(r * r == D) cs_say("%s = %s or %s = %s", l, rat_str(rat(-B - r, 2 * A)), l, rat_str(rat(-B + r, 2 * A)));
        }
    }
    int say = 0;
    EACH( if(say++ < 12) cs_say("%s: %lld - %lld + %lld = 2", w, v, ed, f); if(v >= 3 && ed > 3 * v - 6) cs_note("(with e over 3v - 6 = %lld it can't be simple)", 3 * v - 6); )
    cs_note(found > 1 ? "Whole numbers over 0 only. Use what else the question says: in an Eulerian graph every degree is even" : "Whole numbers over 0 only");
    return true;
}

//--- Degrees; complete graphs -------------------------------------------------------------------------

static cs_field_t const f_deg[] = { { "Graph", CF_CHOICE, "Degrees are given|Complete graph Kn|Complete bipartite Km,n|Tree with n vertices|Simple, v and e", "0" }, { "Degrees:", CF_WORD, NULL, "" }, { "n=", CF_NUM, NULL, "" }, { "m=", CF_NUM, NULL, "" }, { "Edges e=", CF_NUM, NULL, "" } };
static bool s_deg(int i) { int o = cs_opt(0); return i == 1 ? !o : i == 2 ? o > 0 : i == 3 ? o == 2 : i == 4 ? o == 4 : true; }
static bool run_deg(void)
{
    int o = cs_opt(0);
    if(!o) {
        char it[DN][20];
        int n = cs_list(cs_txt(1), it, DN), odd = 0;
        long d[DN], sum = 0;
        if(n < 1) return cs_err("Degrees: 2,3,3,4", n < 0 ? "at most 20" : "a comma between them");
        for(int i = 0; i < n; i++) { if(!cs_int(it[i], &d[i]) || d[i] < 0 || d[i] > 60) return cs_err("Degrees: whole numbers", it[i]); sum += d[i]; odd += d[i] & 1; }
        if(sum & 1) { cs_answer("No graph has these degrees"); cs_working(); cs_say("They add up to %ld, an odd number. The sum of the degrees is 2 x edges, so it is even", sum); return true; }
        cs_answer("%ld edges", sum / 2);
        cs_answer(!odd ? "Eulerian (if connected)" : odd == 2 ? "Semi-Eulerian (if connected)" : "Not Eulerian, not semi-Eulerian");
        /* a simple graph with them: the largest degree joined to the next largest, over and over */
        net_t *g = cs_mem((int)sizeof *g);
        if(!g) return false;
        long r[DN];
        memcpy(r, d, sizeof r);
        g->n = n;
        for(int i = 0; i < n; i++) { g->name[i][0] = (char)('A' + i); }
        bool ok = true;
        while(ok) {
            int b = 0;
            for(int i = 1; i < n; i++) if(r[i] > r[b]) b = i;
            if(!r[b]) break;
            unsigned did = 1u << b;
            long k = r[b];
            r[b] = 0;
            while(k-- && ok) { int c = -1; for(int i = 0; i < n; i++) if(!(did >> i & 1) && (c < 0 || r[i] > r[c])) c = i; if(c < 0 || !r[c]) { ok = false; break; } r[c]--; did |= 1u << c; g->arc[g->m++] = (arc_t){ b < c ? b : c, b < c ? c : b, 1000 }; }
        }
        cs_working();
        cs_say("Sum of the degrees = %ld = 2e, so e = %ld", sum, sum / 2);
        cs_say("%d of odd degree%s", odd, !odd ? ": Eulerian" : odd == 2 ? ": semi-Eulerian" : " (0: Eulerian, 2: semi-Eulerian)");
        if(sum / 2 < n - 1) cs_say("A connected graph with %d vertices has %d edges or more: it isn't connected", n, n - 1);
        else if(sum / 2 == n - 1) cs_say("e = v - 1: if it is connected, it is a tree");
        if(ok) { cs_note("A simple graph with these degrees (there may be others, connected or not):"); dm_draw(g, NULL, false); }
        else cs_say("No simple graph has these degrees: it needs loops or double edges");
        return true;
    }
    long n, m = 0, e = 0;
    if(!cs_int(cs_txt(2), &n) || n < 1 || n > 1000) return cs_err("n: a whole number from 1", NULL);
    if(o == 1) {
        cs_answer("K%ld: %ld edges, each degree %ld", n, n * (n - 1) / 2, n - 1);
        cs_answer("%s, %s", n < 3 ? "No cycle" : n & 1 ? "Eulerian" : "Not Eulerian", n < 5 ? "planar" : "not planar");
        cs_working();
        cs_say("Edges: n(n - 1)/2 = %ld x %ld/2 = %ld", n, n - 1, n * (n - 1) / 2);
        if(n > 2) cs_say(n & 1 ? "Every degree is %ld, even: Eulerian" : n == 4 ? "All 4 vertices have degree %ld, odd: not Eulerian" : "Every degree is %ld, odd: not Eulerian", n - 1);
        if(n >= 3) {
            cs_say("Hamiltonian: every two vertices are adjacent");
            long long h = 1;
            for(long i = 2; i < n && n <= 20; i++) h *= i;
            if(n <= 20) cs_say("Hamiltonian cycles: (n - 1)!/2 = %lld", n == 3 ? 1 : h / 2);
        }
        if(n == 5) cs_say("Not planar: a simple planar graph has e " CS_LE " 3v - 6 = 9, K5 has 10");
        if(n > 5) { cs_say("Not planar: K5 is a subgraph of K%ld (any 5 of its vertices), so by Kuratowski's theorem", n); cs_say("(or e " CS_LE " 3v - 6 = %ld fails: e = %ld)", 3 * n - 6, n * (n - 1) / 2); }
        cs_say("A spanning tree has n - 1 = %ld edges", n - 1);
        return true;
    }
    if(o == 2) {
        if(!cs_int(cs_txt(3), &m) || m < 1 || m > 1000) return cs_err("m: a whole number from 1", NULL);
        bool eul = !(m & 1) && !(n & 1), pl = m < 3 || n < 3;
        cs_answer("K%ld,%ld: %ld vertices, %ld edges", m, n, m + n, m * n);
        cs_answer("%s, %s, %s", eul ? "Eulerian" : "Not Eulerian", m == n && m > 1 ? "Hamiltonian" : "not Hamiltonian", pl ? "planar" : "not planar");
        cs_working();
        cs_say("Edges: m x n = %ld", m * n);
        cs_say("Degrees: %ld vertices of degree %ld, %ld of degree %ld", m, n, n, m);
        cs_say("Eulerian when m and n are both even; Hamiltonian when m = n (from 2): a cycle changes sides at every step");
        cs_say(pl ? "Planar: a side with 1 or 2 vertices" : "Not planar: it has K3,3 as a subgraph (Kuratowski's theorem)");
        if(!eul && ((m == 2 && (n & 1)) || (n == 2 && (m & 1)) || (m == 1 && n == 1))) cs_say("Exactly two vertices of odd degree: semi-Eulerian");
        return true;
    }
    if(o == 3) {
        cs_answer("%ld edges", n - 1);
        cs_working();
        cs_say("A tree is connected and has no cycles");
        cs_say("With %ld vertices: v - 1 = %ld edges. One fewer and it is not connected, one more makes a cycle", n, n - 1);
        cs_say("It is planar with 1 face: %ld - %ld + 1 = 2", n, n - 1);
        return true;
    }
    if(!cs_int(cs_txt(4), &e) || e < 0) return cs_err("Edges: a whole number", NULL);
    long most = n * (n - 1) / 2;
    if(e > most) cs_answer("No simple graph has so many edges");
    else if(e < n - 1) cs_answer("It is not connected");
    else cs_answer(e > (n - 1) * (n - 2) / 2 ? "It must be connected" : "It may be connected");
    if(e <= most) cs_answer("Complement: %ld edges", most - e);
    cs_working();
    cs_say("Most edges, simple: v(v - 1)/2 = %ld (the complete graph)", most);
    cs_say("Fewest edges, connected: v - 1 = %ld (a tree)", n - 1);
    cs_say("The sum of the degrees is 2e = %ld", 2 * e);
    if(n >= 3) cs_say(e > 3 * n - 6 ? "Planar needs e " CS_LE " 3v - 6 = %ld: it isn't planar" : "Planar needs e " CS_LE " 3v - 6 = %ld: it may be", 3 * n - 6);
    return true;
}

static cs_tool_t const tools[] = {
    { "Properties of a Graph", "Properties of a Graph", "eulerian semi-eulerian hamiltonian planar graph simple-connected kuratowski ore theorem bipartite complement adjacency matrix degree vertex vertices edges faces simple connected tree k5 k3,3 subdivision", 3, f_props, run_props, s_props, NULL, "0;A:B/A:C/A:E/B:C/B:E/C:D/C:E/D:E;", .list = "Graph Properties" },
    { "Isomorphic Graphs", "Isomorphic Graphs", "isomorphism isomorphic graphs same graph correspondence", 2, f_iso, run_iso, NULL, NULL, "A:B/B:C/C:D/D:A/A:C;P:Q/Q:R/R:S/S:P/Q:S" },
    { "Euler's Formula, v-e+f=2", "Euler's Formula", "euler formula connected planar graph faces vertices edges x y", 3, f_euler, run_euler, NULL, NULL, "2X+1;X^2+X-1;2X", NULL, "X", NULL, "v-e+f=2", .list = "Euler's Formula" },
    { "Kn, Trees, Degrees", "Kn, Trees, Degrees", "handshaking lemma complete graph kn km,n k6 bipartite tree degree sequence number of edges hamiltonian cycles", 5, f_deg, run_deg, s_deg, NULL, "0;1,2,2,3,4;;;" },
};
cs_topic_t const dm_graphs = { "Graphs", (int)(sizeof tools / sizeof *tools), tools };
CS_KEEP(dm_graphs);
