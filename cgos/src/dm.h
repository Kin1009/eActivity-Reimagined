/* CG100+: Discrete, AQA A-level Further Maths 7367/3D and 7366/2D (job v200disc), on Computer Science's screens (cs.h).

   Solve a Question > Further: Discrete, and HOME's search. Each topic is a file: dm_net.c (networks), dm_graph.c (graphs), dm_flow.c,
   dm_path.c (critical path), dm_lp.c, dm_game.c, dm_more.c (what the other boards ask beyond AQA). A network, a table of distances, the
   activities and a pay-off matrix are typed once (dm_sheet.c): every tool that needs one has the same table.
   Weights are whole numbers of thousandths (num_t), simplex and games are exact fractions (rat_t): nothing is rounded on the way. */
#ifndef DM_H
#define DM_H
#include "cs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CS_LE "\x10"            /* Casio's signs */
#define CS_GE "\x12"

enum { SH_ARCS, SH_DIST, SH_ARCS2, SH_ADJ, SH_PIPES, SH_ACTS, SH_LP, SH_TAB, SH_PAY, SH_COST, SH_STAGE, SH_TREE, SH_N };
extern cs_sheet_t const dm_arcs, dm_dist;
char const *dm_tab_name(int c, int n);  /* dm_lp.c: the names of a tableau's columns */

typedef long long num_t;                /* thousandths */
bool dm_num(char const *s, num_t *v);   /* "2.5", "7/2"; false: not a number */
char *dm_str(num_t v);                  /* its text, in one of eight buffers used in turn */

/* A network */
#define DN 20                           /* nodes (a road network on a paper has 17) */
#define DARCS 60
typedef struct { int a, b; num_t w; } arc_t;
typedef struct {
    int n, m;
    char name[DN][6];
    arc_t arc[DARCS + DN * DN / 2];     /* as typed; two between the same nodes stay two */
    num_t d[DN][DN];                    /* the shortest arc between two, -1: none */
} net_t;
int dm_node(net_t *g, char const *s, bool add);              /* its number; -1: not there (or no room) */
bool dm_net(net_t *g, int table);       /* the network from the arcs (0) or the table of distances (1); false: cs_err was called */
void dm_sort_nodes(net_t *g);
bool dm_joined(net_t const *g);
void dm_floyd(net_t const *g, num_t d[DN][DN], int8_t via[DN][DN]);     /* via: the next node on the way, -1: no way */
void dm_way(net_t const *g, int8_t via[DN][DN], int a, int b, char *out, int size);     /* "ABD" */
char const *dm_sep(net_t const *g);     /* between names in a route: nothing for single letters */
void dm_draw(net_t const *g, uint8_t const *mark, bool weights);        /* the nodes on a ring; marked arcs in red */
int dm_list(net_t *g, char const *s, int *out, int max);     /* "A,B C" or "ABC": nodes; -1: cs_err was called */

/* Fractions */
typedef struct { long long n, d; } rat_t;
extern bool rat_lost;                   /* a number too long: the result can't be trusted */
rat_t rat(long long n, long long d);
rat_t rat_add(rat_t a, rat_t b);
rat_t rat_sub(rat_t a, rat_t b);
rat_t rat_mul(rat_t a, rat_t b);
rat_t rat_div(rat_t a, rat_t b);
int rat_cmp(rat_t a, rat_t b);
#define rat_sign(a) ((a).n < 0 ? -1 : (a).n > 0)
bool rat_read(char const *s, rat_t *v);  /* "", "-3", "2.5", "7/2"; "" is 0 */
char *rat_str(rat_t v);                 /* in one of sixteen buffers */
#endif
