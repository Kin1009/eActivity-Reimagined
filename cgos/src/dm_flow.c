/* CG100+: Discrete, network flows (dm.h; 7367 section DC): cuts, supersource and supersink, flow augmentation, lower capacities, restricted nodes. */
#include "dm.h"

static cs_sheet_t const s_pipes = { "Pipes", SH_PIPES, SK_ROWS, 40, 5, "LFrom|LTo|NLower|NUpper|NFlow", "arc", "arcs", NULL };

#define FN 32
#define FA 110
typedef struct { int8_t a, b; uint8_t kind; num_t lo, up, f; } pipe_t;       /* kind 0: typed, 1: to a supersource or -sink, 2: through a restricted node */
typedef struct { int n, m, s, t; char name[FN][8]; pipe_t p[FA]; bool given, lower; } flow_t;

static int fnode(flow_t *w, char const *s, bool add)
{
    for(int i = 0; i < w->n; i++) if(!strcmp(w->name[i], s)) return i;
    if(!add || w->n >= DN || !s[0]) return -1;
    snprintf(w->name[w->n], 8, "%s", s);
    return w->n++;
}
static bool row_err(int r, char const *what) { static char t[24]; snprintf(t, sizeof t, "Row %d:", r + 1); return cs_err(t, what); }
static bool read_pipes(flow_t *w)
{
    int nr, nc;
    cs_size(&s_pipes, &nr, &nc);
    for(int r = 0; r < nr; r++) {
        char const *a = cs_cellat(&s_pipes, r, 0), *b = cs_cellat(&s_pipes, r, 1), *l = cs_cellat(&s_pipes, r, 2), *u = cs_cellat(&s_pipes, r, 3), *f = cs_cellat(&s_pipes, r, 4);
        if(!a[0] && !b[0] && !l[0] && !u[0]) continue;
        if(!a[0] || !b[0]) return row_err(r, "From and To: a letter each");
        int x = fnode(w, a, true), y = fnode(w, b, true);
        if(x < 0 || y < 0) return cs_err("At most 20 nodes", NULL);
        if(x == y) return row_err(r, "a pipe to itself");
        pipe_t p = { (int8_t)x, (int8_t)y, 0, 0, 0, 0 };
        if(l[0] && (!dm_num(l, &p.lo) || p.lo < 0)) return row_err(r, "Lower capacity: a number");
        if(!u[0] && l[0]) { p.up = p.lo; p.lo = 0; }          /* one number alone: the capacity */
        else if(!dm_num(u, &p.up) || p.up < 0) return row_err(r, "Upper capacity: a number");
        if(p.lo > p.up) return row_err(r, "the lower is over the upper");
        if(f[0]) { if(!dm_num(f, &p.f) || p.f < 0) return row_err(r, "Flow: a number"); w->given = true; }
        if(p.lo) w->lower = true;
        w->p[w->m++] = p;
    }
    if(!w->m) return cs_err("No pipes typed yet", "OK on their row opens the table");
    if(w->given) for(int i = 0; i < w->m; i++) if(w->p[i].f < w->p[i].lo || w->p[i].f > w->p[i].up) {
        static char t[40];
        snprintf(t, sizeof t, "%s to %s: the flow %s", w->name[w->p[i].a], w->name[w->p[i].b], dm_str(w->p[i].f));
        return cs_err(t, w->p[i].f < w->p[i].lo ? "is under the lower capacity" : "is over the upper capacity");
    }
    return true;
}
/* the names typed in a row, or the nodes without an arc in (out) */
static bool ends(flow_t *w, char const *typed, bool out, unsigned *set)
{
    *set = 0;
    if(typed[0]) {
        net_t *g = cs_mem((int)sizeof *g);
        int l[DN];
        if(!g) return false;
        g->n = w->n;
        for(int i = 0; i < w->n; i++) strcpy(g->name[i], w->name[i]);
        int k = dm_list(g, typed, l, DN);
        if(k < 0) return false;
        for(int i = 0; i < k; i++) *set |= 1u << l[i];
        return true;
    }
    for(int i = 0; i < w->n; i++) { bool any = false; for(int j = 0; j < w->m; j++) any |= (out ? w->p[j].a : w->p[j].b) == i; if(!any) *set |= 1u << i; }
    if(!*set) return cs_err(out ? "No node is only an end" : "No node is only a start", out ? "Type the sink" : "Type the source");
    return true;
}
static char *set_text(flow_t const *w, unsigned set)
{
    static char t[2][120];
    static int k;
    char *o = t[k++ & 1];
    int n = 0;
    o[0] = 0;
    for(int i = 0; i < w->n; i++) if(set >> i & 1 && n < 110) n += snprintf(o + n, 120 - n, "%s%s", n ? ", " : "", w->name[i]);
    return o;
}
/* one source, one sink: a supersource and a supersink where there are more */
static bool super(flow_t *w, unsigned src, unsigned snk)
{
    if(src & snk) return cs_err("A node is source and sink", NULL);
    for(int end = 0; end < 2; end++) {
        unsigned set = end ? snk : src;
        int *to = end ? &w->t : &w->s;
        if(!(set & (set - 1))) { *to = __builtin_ctz(set); continue; }
        char const *nm = end ? fnode(w, "T", false) < 0 ? "T" : "T*" : fnode(w, "S", false) < 0 ? "S" : "S*";
        int v = w->n++;
        strcpy(w->name[v], nm);
        *to = v;
        for(int i = 0; i < v; i++) if(set >> i & 1) {
            pipe_t p = { (int8_t)(end ? i : v), (int8_t)(end ? v : i), 1, 0, 0, 0 };
            for(int j = 0; j < w->m; j++) if(!w->p[j].kind) {
                if((end ? w->p[j].b : w->p[j].a) == i) { p.lo += w->p[j].lo; p.up += w->p[j].up; p.f += w->p[j].f; }
                if((end ? w->p[j].a : w->p[j].b) == i) p.f -= w->p[j].f;
            }
            if(p.f < 0) return cs_err("More flows into a source", w->name[i]);
            w->p[w->m++] = p;
        }
    }
    return true;
}
/* "D20,E15": node D passes on 20 at most: D (in) and D' (out), the limit between them */
static bool restrict_nodes(flow_t *w, char const *s)
{
    while(*s) {
        while(*s == ' ' || *s == ',') s++;
        int k = (int)strcspn(s, ",");
        if(!k) break;
        char t[24];
        if(k > 23) k = 23;
        memcpy(t, s, k); t[k] = 0;
        s += k;
        int n = 0;
        while(t[n] >= 'A' && t[n] <= 'Z') n++;
        num_t v;
        char *at = t + n;
        while(*at == ' ' || *at == '=') at++;
        if(!n || !dm_num(at, &v) || v < 0) return cs_err("Node limits: D20,E15", t);
        t[n] = 0;
        int d = fnode(w, t, false);
        if(d < 0) return cs_err("Node limits: no such node", t);
        if(w->n >= FN) return cs_err("Too many limits", NULL);
        int o = w->n++;
        snprintf(w->name[o], 8, "%s'", t);
        pipe_t p = { (int8_t)d, (int8_t)o, 2, 0, v, 0 };
        for(int j = 0; j < w->m; j++) { if(w->p[j].b == d) p.f += w->p[j].f; if(w->p[j].a == d) w->p[j].a = (int8_t)o; }
        if(p.f > v) return cs_err("The flow is over the limit of", t);
        w->p[w->m++] = p;
        if(w->s == d) w->s = d;
        if(w->t == d) w->t = o;
    }
    return true;
}
/* the shortest way with room from the marked nodes to one of the others marked; its arcs in way (~i: against the arc) */
static int find_way(flow_t const *w, uint8_t const *from, uint8_t const *to, int *way, num_t *room, uint8_t *seen)
{
    int q[FN], h = 0, t = 0, by[FN], end = -1;
    memset(seen, 0, FN);
    for(int i = 0; i < w->n; i++) if(from[i]) { seen[i] = 1; by[i] = FA; q[t++] = i; }
    while(h < t && end < 0) {
        int u = q[h++];
        if(to[u] && !from[u]) { end = u; break; }
        for(int j = 0; j < w->m; j++) {
            pipe_t const *p = &w->p[j];
            int v = p->a == u && p->f < p->up ? p->b : p->b == u && p->f > p->lo ? p->a : -1;
            if(v < 0 || seen[v]) continue;
            seen[v] = 1; by[v] = p->a == u ? j : ~j; q[t++] = v;
        }
    }
    if(end < 0) return 0;
    int n = 0;
    *room = -1;
    for(int v = end; by[v] != FA; ) {
        int j = by[v];
        pipe_t const *p = &w->p[j < 0 ? ~j : j];
        num_t r = j < 0 ? p->f - p->lo : p->up - p->f;
        if(*room < 0 || r < *room) *room = r;
        way[n++] = j;
        v = j < 0 ? p->b : p->a;
    }
    for(int i = 0; i < n / 2; i++) { int x = way[i]; way[i] = way[n - 1 - i]; way[n - 1 - i] = x; }
    return n;
}
static void push(flow_t *w, int const *way, int n, num_t v) { for(int i = 0; i < n; i++) if(way[i] < 0) w->p[~way[i]].f -= v; else w->p[way[i]].f += v; }
static num_t value(flow_t const *w) { num_t v = 0; for(int j = 0; j < w->m; j++) { if(w->p[j].a == w->s) v += w->p[j].f; if(w->p[j].b == w->s) v -= w->p[j].f; } return v; }
/* a flow that fits the lower capacities, to begin with; false: there is none */
static bool feasible(flow_t *w)
{
    pipe_t *back = &w->p[w->m];
    *back = (pipe_t){ (int8_t)w->t, (int8_t)w->s, 3, 0, 1000000000000LL, 0 };
    w->m++;
    for(int j = 0; j < w->m; j++) w->p[j].f = w->p[j].lo;
    bool ok = true;
    while(1) {
        num_t ex[FN] = { 0 }, room;
        uint8_t from[FN] = { 0 }, to[FN] = { 0 }, seen[FN];
        int way[FA], any = 0;
        for(int j = 0; j < w->m; j++) { ex[(int)w->p[j].b] += w->p[j].f; ex[(int)w->p[j].a] -= w->p[j].f; }
        for(int i = 0; i < w->n; i++) { from[i] = ex[i] > 0; to[i] = ex[i] < 0; any |= from[i]; }
        if(!any) break;
        int n = find_way(w, from, to, way, &room, seen);
        if(!n) { ok = false; break; }
        int a = way[0] < 0 ? w->p[~way[0]].b : w->p[way[0]].a, l = way[n - 1], b = l < 0 ? w->p[~l].a : w->p[l].b;
        if(ex[a] < room) room = ex[a];
        if(-ex[b] < room) room = -ex[b];
        push(w, way, n, room);
    }
    w->m--;
    return ok;
}

static cs_field_t const f_flow[] = { { "Pipes:", CF_SHEET, NULL, "", &s_pipes }, { "Find", CF_CHOICE, "Maximum flow|Minimum flow", "0" }, { "Source:", CF_NODES, NULL, "" }, { "Sink:", CF_NODES, NULL, "" }, { "Node limits:", CF_WORD, NULL, "" }, { "Pipe shut:", CF_NODES, NULL, "" } };
/* the most (or least) without the pipe typed, against v; its flow at the most: all of it or a part finds another way */
static bool pipe_shut(flow_t *w, char const *s, num_t v, bool least)
{
    int z = -1, way[FA], n;
    for(int j = 0; j < w->m; j++) { char t[20]; snprintf(t, sizeof t, "%s%s", w->name[(int)w->p[j].a], w->name[(int)w->p[j].b]); if(!w->p[j].kind && !strcmp(t, s)) z = j; }
    if(z < 0) return cs_err("Pipe shut: no such arc", "From and To, e.g. AB");
    num_t had = w->p[z].f, room;
    pipe_t *was = cs_mem(w->m * (int)sizeof *was);
    if(!was) return false;
    memcpy(was, w->p, w->m * sizeof *was);
    w->p[z].lo = w->p[z].up = 0;
    for(int j = 0; j < w->m; j++) { if(w->p[j].kind) w->p[j].lo = 0; w->p[j].f = 0; }
    if(w->lower && !feasible(w)) cs_answer("Without %s: no flow is possible (lower capacities)", s);
    else {
        uint8_t from[FN] = { 0 }, to[FN] = { 0 }, seen[FN];
        from[least ? w->t : w->s] = 1;
        to[least ? w->s : w->t] = 1;
        while((n = find_way(w, from, to, way, &room, seen))) push(w, way, n, room);
        num_t x = value(w), less = v - x;
        if(least) cs_answer("Without %s: %s", s, dm_str(x));
        else if(!less) cs_answer("Without %s: still %s", s, dm_str(x));
        else cs_answer("Without %s: %s, %s less", s, dm_str(x), dm_str(less));
        if(!least && less) cs_say(less == had ? "(%s carried %s: none of it can go another way, the other arcs of the minimum cut are full)" : "(%s carried %s: a part of it can go another way)", s, dm_str(had));
        else if(!least) cs_say("(%s carried %s: all of it can go another way)", s, dm_str(had));
    }
    memcpy(w->p, was, w->m * sizeof *was);
    return true;
}
static void say_cut(flow_t const *w, uint8_t const *in, bool least)
{
    char t[260] = "";
    int k = 0;
    num_t v = 0;
    unsigned x = 0, y = 0;
    for(int i = 0; i < w->n; i++) if(in[i]) x |= 1u << i; else y |= 1u << i;
    for(int pass = 0; pass < 2; pass++) for(int j = 0; j < w->m; j++) {
        pipe_t const *p = &w->p[j];
        if(pass ? !in[(int)p->a] && in[(int)p->b] : in[(int)p->a] && !in[(int)p->b]) {
            num_t c = pass ? least ? p->up : p->lo : least ? p->lo : p->up;
            if(pass && !c) continue;
            CS_APP(t, k, "%s%s", !k ? pass ? "- " : "" : pass ? " - " : " + ", dm_str(c));
            v += pass ? -c : c;
        }
    }
    cs_say("{%s} {%s}", set_text(w, x), set_text(w, y));
    cs_say("= %s = %s", k ? t : "0", dm_str(v));
}
static bool run_flow(void)
{
    flow_t *w = cs_mem((int)sizeof *w);
    unsigned src, snk;
    if(!w || !read_pipes(w) || !ends(w, cs_txt(2), false, &src) || !ends(w, cs_txt(3), true, &snk)) return false;
    bool least = cs_opt(1), many = (src & (src - 1)) || (snk & (snk - 1));
    if(!super(w, src, snk) || !restrict_nodes(w, cs_txt(4))) return false;
    if(w->given) for(int i = 0; i < w->n; i++) if(i != w->s && i != w->t) {
        num_t in = 0, out = 0;
        for(int j = 0; j < w->m; j++) { if(w->p[j].b == i) in += w->p[j].f; if(w->p[j].a == i) out += w->p[j].f; }
        if(in != out) { static char a[40], b[60]; snprintf(a, sizeof a, "Flow at %s: check the numbers", w->name[i]); snprintf(b, sizeof b, "in %s, out %s", dm_str(in), dm_str(out)); return cs_err(a, b); }
    }
    bool made = !w->given && w->lower;
    if(made && !feasible(w)) return cs_err("No flow is possible", "The lower capacities can't be met");
    pipe_t *was = cs_mem(w->m * (int)sizeof *was);
    if(!was) return false;
    memcpy(was, w->p, w->m * sizeof *was);
    num_t start = value(w), room;
    uint8_t from[FN] = { 0 }, to[FN] = { 0 }, seen[FN];
    int way[FA], n, paths = 0;
    from[least ? w->t : w->s] = 1;
    to[least ? w->s : w->t] = 1;
    while((n = find_way(w, from, to, way, &room, seen))) { push(w, way, n, room); paths++; }        /* (the answer comes first; the same paths are written below) */
    num_t v = value(w);
    cs_answer("%s flow = %s", least ? "Minimum" : "Maximum", dm_str(v));
    if(cs_txt(5)[0] && !pipe_shut(w, cs_txt(5), v, least)) return false;
    cs_working();
    if(many) {
        cs_note("Supersource and supersink");
        for(int j = 0; j < w->m; j++) if(w->p[j].kind == 1) {
            pipe_t const *p = &w->p[j];
            if(p->lo) cs_say("%s%s%s: %s, %s", w->name[(int)p->a], CS_ARROW, w->name[(int)p->b], dm_str(p->lo), dm_str(p->up)); else cs_say("%s%s%s: %s", w->name[(int)p->a], CS_ARROW, w->name[(int)p->b], dm_str(p->up));
        }
        cs_say("(each carries what its node can send on or take)");
    }
    memcpy(w->p, was, w->m * sizeof *was);
    if(made) cs_note("A flow that fits the lower capacities to begin with: %s", dm_str(start)); else if(w->given) cs_note("The flow given: %s", dm_str(start));
    else cs_note("Beginning with no flow");
    cs_note("How much each arc can go up, and down");
    cs_tab(4);
    cs_cell("Arc"); cs_cell("Flow"); cs_cell("Up by"); cs_cell("Down by");
    for(int j = 0; j < w->m; j++) { pipe_t const *p = &w->p[j]; if(p->kind) continue; cs_cell("%s%s", w->name[(int)p->a], w->name[(int)p->b]); cs_cell("%s", dm_str(p->f)); cs_cell("%s", dm_str(p->up - p->f)); cs_cell("%s", dm_str(p->f - p->lo)); }
    cs_tab_end();
    cs_note(least ? "Taking flow off" : "Flow augmentation");
    if(!paths) cs_say(least ? "No path can lose any: the flow is the least already" : "No path has room for more: the flow is the most already");
    else {
        cs_tab(2);
        cs_cell(least ? "Path, flow taken off" : "Augmenting path"); cs_cell("Flow");
        while((n = find_way(w, from, to, way, &room, seen))) {
            char t[120] = "";
            int k = 0;
            for(int i = 0; i <= n; i++) {               /* (for the minimum the way is found from the sink) */
                int at = least ? n - i : i, j = at < n ? way[at] : way[n - 1];
                pipe_t const *p = &w->p[j < 0 ? ~j : j];
                int u = at < n ? j < 0 ? p->b : p->a : j < 0 ? p->a : p->b;
                if(w->name[u][strlen(w->name[u]) - 1] == '\'') continue;
                CS_APP(t, k, "%s", w->name[u]);
            }
            push(w, way, n, room);
            cs_cell("%s", t); cs_cell("%s", dm_str(room));
        }
        cs_tab_end();
        cs_say("%s flow: %s %s %s = %s", least ? "Minimum" : "Maximum", dm_str(start), least ? "-" : "+", dm_str(least ? start - v : v - start), dm_str(v));
    }
    cs_note("The flow in each arc");
    cs_tab(3);
    cs_cell("Arc"); cs_cell("Flow"); cs_cell(" ");
    for(int j = 0; j < w->m; j++) { pipe_t const *p = &w->p[j]; if(p->kind) continue; cs_cell("%s%s", w->name[(int)p->a], w->name[(int)p->b]); cs_cell("%s", dm_str(p->f)); cs_cell(p->f == p->up ? "full (saturated)" : p->lo && p->f == p->lo ? "at its lower" : " "); }
    cs_tab_end();
    /* seen: where more flow still gets to; the arcs out of it are full */
    if(least) for(int i = 0; i < w->n; i++) seen[i] = !seen[i];
    cs_note(least ? "Why it can't be less: a cut" : "Why it can't be more: a cut");
    say_cut(w, seen, least);
    if(least) cs_say("The flow is at least this (lower capacities out, less upper capacities back), and it is %s: the minimum", dm_str(v));
    else cs_say("The flow equals the value of a cut, so by the maximum flow-minimum cut theorem it is the maximum");
    if(!least) {                                /* which one pipe would help: its ends reach from the source and to the sink */
        char t[160] = "";
        int k = 0;
        uint8_t back[FN] = { 0 };
        back[w->t] = 1;
        for(bool more = true; more; ) { more = false; for(int j = 0; j < w->m; j++) { pipe_t const *p = &w->p[j];
            if(back[(int)p->b] && !back[(int)p->a] && p->f < p->up) { back[(int)p->a] = 1; more = true; }
            if(back[(int)p->a] && !back[(int)p->b] && p->f > p->lo) { back[(int)p->b] = 1; more = true; } } }
        for(int j = 0; j < w->m; j++) if(!w->p[j].kind && seen[(int)w->p[j].a] && back[(int)w->p[j].b]) CS_APP(t, k, "%s%s%s", k ? ", " : "", w->name[(int)w->p[j].a], w->name[(int)w->p[j].b]);
        cs_note("If one pipe could be larger");
        if(k) cs_say("Only %s would let more through", t); else cs_say("No single pipe would let more through");
    }
    return true;
}

static cs_field_t const f_cut[] = { { "Pipes:", CF_SHEET, NULL, "", &s_pipes }, { "Source's side:", CF_NODES, NULL, "" } };
static bool run_cut(void)
{
    flow_t *w = cs_mem((int)sizeof *w);
    net_t *g = cs_mem((int)sizeof *g);
    int l[DN];
    if(!w || !g || !read_pipes(w)) return false;
    if(!cs_txt(1)[0]) return cs_err("Source's side: its nodes", "e.g. S,A,B");
    g->n = w->n;
    for(int i = 0; i < w->n; i++) strcpy(g->name[i], w->name[i]);
    int k = dm_list(g, cs_txt(1), l, DN);
    if(k < 0) return false;
    uint8_t in[FN] = { 0 };
    for(int i = 0; i < k; i++) in[l[i]] = 1;
    num_t v = 0;
    cs_tab(3);
    cs_cell("Arc"); cs_cell("Goes"); cs_cell("Counts");
    for(int pass = 0; pass < 2; pass++) for(int j = 0; j < w->m; j++) {
        pipe_t const *p = &w->p[j];
        if(pass ? in[(int)p->a] || !in[(int)p->b] : !in[(int)p->a] || in[(int)p->b]) continue;
        num_t c = pass ? -p->lo : p->up;
        v += c;
        cs_cell("%s%s", w->name[(int)p->a], w->name[(int)p->b]);
        cs_cell(pass ? "back" : "across");
        if(pass) cs_cell(p->lo ? "-%s (lower)" : "%s", dm_str(p->lo)); else cs_cell("%s", dm_str(c));
    }
    cs_answer("Value of the cut = %s", dm_str(v));
    cs_answer("So the maximum flow " CS_LE " %s", dm_str(v));
    cs_working();
    cs_note("Upper capacities of the arcs across, less the lower capacities of the arcs back");
    cs_tab_end();
    say_cut(w, in, false);
    cs_say("No flow can be more than any cut (maximum flow-minimum cut theorem). It reaches %s only if this is a minimum cut", dm_str(v));
    return true;
}
#define EX_PIPES "S:A::20/S:B::15/A:C::10/A:D::12/B:A::5/B:D::9/C:T::14/D:C::6/D:T::16"
static cs_tool_t const tools[] = {
    { "Maximum Flow", "Maximum Flow", "maximum flow augmentation augmenting path supersource supersink source sink pipes capacity minimum cut saturated lower upper capacities feasible flow minimum flow restricted node network flows initial pipe turned off shut", 6, f_flow, run_flow, NULL, NULL, EX_PIPES ";0;;;" },
    { "Value of a Cut", "Value of a Cut", "cut value of the cut capacity network flow pipes", 2, f_cut, run_cut, NULL, NULL, EX_PIPES ";S,A" },
};
cs_topic_t const dm_flows = { "Network Flows", (int)(sizeof tools / sizeof *tools), tools };
CS_KEEP(dm_flows);
