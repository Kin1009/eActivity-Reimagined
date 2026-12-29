/* CG100+: what the core knows of Computer Science (cs.h), whose screens and tools are a part of their own, CGCS.CGP: the tools'
   names and key words, for HOME's search and Database. Nothing of it shows while the part isn't installed.
   And of Discrete (dm.h), CGDISC.CGP, which is on the same screens and needs both. */
#include "cs.h"
#include "parts.h"
#include "cs_cpp.h"
#include <string.h>

#define NCS (8 + CPP_CHAPTERS)
#define NTOPICS (NCS + 7)
static part_kept_t const *topic(int i)       /* in the order of cs.c's list */
{
    switch(i) {
        case 0: return PART_KEPT(cs_basen);
        case 1: return PART_KEPT(cs_boolean);
        case 2: return PART_KEPT(cs_trace);
        case 3: return PART_KEPT(cs_algo);
        case 4: return PART_KEPT(cs_data);
        case 5: return PART_KEPT(cs_theory);
        case 6: return PART_KEPT(cs_net);
        case 7: return PART_KEPT(cs_facts);
    }
    if(i >= 8 && i < NCS) return CPP_KEPT(i - 8);        /* (cs_cpp.c's chapters) */
    switch(i - NCS) {
        case 0: return PART_KEPT(dm_nets);      /* (dm.c's list) */
        case 1: return PART_KEPT(dm_flows);
        case 2: return PART_KEPT(dm_paths);
        case 3: return PART_KEPT(dm_lp);
        case 4: return PART_KEPT(dm_games);
        case 5: return PART_KEPT(dm_graphs);
    }
    return PART_KEPT(dm_more);
}
static int tools(int from, int to) { int n = 0; while(from < to) n += topic(from++)->n; return n; }
int cs_facts_first(void) { return tools(0, 7); }
bool dm_there(void) { return PART_THERE(cs) && PART_THERE(disc); }
int cs_count(void)
{
    if(!PART_THERE(cs)) return 0;
    static int n[2];
    if(!n[0]) { n[0] = tools(0, NCS); n[1] = n[0] + tools(NCS, NTOPICS); }
    return n[dm_there()];
}
char const *cs_subject(int i) { return i < tools(0, NCS) ? "Computer Science" : "Discrete"; }
bool cs_is_cpp(int i) { return i >= tools(0, 8) && i < tools(0, NCS); }
bool cs_open_any(int i)
{
    int ours = tools(0, NCS);
    return i < ours ? cs_open_tool(i) : dm_open_tool(i - ours);
}
char const *cs_name(int i, char const **keys)
{
    int t = 0;
    while(t < NTOPICS - 1 && i >= topic(t)->n) i -= topic(t++)->n;
    char const *const *s = topic(t)->text;
    if(keys) *keys = s[2 * i + 1];
    return s[2 * i];
}
bool cs_term(char const *q)
{
    static char const *const terms[] = {
        "floating point", "relative error", "absolute error", "computer science", "bit depth", "colour depth", "sample rate",
        "truth table", "hash table", "trace table", "baud rate", "bit rate", "state machine", "finite state", "state transition",
        "shortest path", "binary search", "linear search", "merge sort", "bubble sort", "run length", "turing", "interrupt", "fetch execute", "de morgan", "half adder", "full adder", "flip flop", "big o", "big data", "time complexity",
        "adjacency", "logic gate", "logic circuit", "regular expression", "regular language", "reverse polish", "subnet", "public key", "private key", "context free", "halting", "boolean",
        /* Discrete */
        "kruskal", "prims", "spanning tree", "minimum spanning", "minimum connector", "chinese postman", "route inspection", "travelling sales", "best lower bound", "best upper bound", "optimal tour", "minimum tour", "nearest neighbour", "dijkstra",
        "network flow", "maximum flow", "max flow", "minimum cut", "augmenting", "flow augment", "supersource", "supersink", "critical path", "critical activit", "activity network", "gantt", "cascade diagram", "resource histogram", "resource level",
        "simplex", "slack variable", "linear programming", "graphical method", "objective line", "play safe", "zero sum", "pay off", "payoff", "mixed strategy", "dominated strateg", "game theory",
        "planar", "kuratowski", "eulerian", "semi eulerian", "hamiltonian", "isomorphic graph", "bipartite", "bin packing", "first fit", "quick sort", "shuttle sort", "hungarian", "transportation", "stepping stone", "dynamic program", "decision tree",
        "tableau", "each road", "every road", "each street", "every street", "graph simple", "simple graph", "simple connected", "stable solution", "upper capacity", "lower capacity", "lower and upper cap", "lower upper cap", "optimal strategy", "expected pay", "expected monetary", "euler formula", "eulers formula", "handshaking", "degree sequence", "complete graph", "minimum flow", "warshall", "floyd",
    };
    if(!PART_THERE(cs)) return false;
    int n = (int)strlen(q);
    while(n && q[n - 1] == ' ') n--;
    int part = 5;                       /* letters that are enough for the start of a word ... */
    for(int i = 0; i < (int)(sizeof terms / sizeof *terms); i++) {
        if(terms[i][0] == 'k') { part = 7; if(!dm_there()) break; }        /* ... from Discrete's first on: TABLE is no tableau, SIMPLE no simplex, TRANS no transportation */
        int w = (int)strcspn(terms[i], " "), l = (int)strlen(terms[i]);
        for(char const *p = q; n > l && (p = strstr(p, terms[i])); p++) if((p == q || p[-1] == ' ') && (!p[l] || p[l] == ' ' || p[l] == 's')) return true;       /* (anywhere in it: INITIAL SIMPLEX TABLEAU) */
        if(l == w ? n >= part && n <= l && !strncmp(q, terms[i], n) : n >= w + 2 && !strncmp(q, terms[i], n < l ? n : l)) return true;   /* (one more letter may follow: gates, circuits) */
    }
    return false;
}
