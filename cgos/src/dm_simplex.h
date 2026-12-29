/* CG100+: Discrete, the simplex tableau in exact fractions (dm_simplex.c), for linear programming and for games. */
#ifndef DM_SIMPLEX_H
#define DM_SIMPLEX_H
#include "dm.h"
#define TR_ 12                          /* rows: the objective is row 0 */
#define TC_ 26                          /* columns, the value the last one */
typedef struct {
    int m, n;                           /* rows with the objective's; columns with the value's */
    rat_t a[TR_][TC_];
    rat_t big[TC_];                     /* the artificial variables' part of the objective row: times M (big-M), or a row of its own (two-stage) */
    int basis[TR_];
    char cn[TC_][6];
    bool art[TC_];                      /* an artificial variable's column */
    bool phase1, bigm;
    char const *p;                      /* the objective's letter */
    int step;
} tab_t;
void sx_show(tab_t const *t, int pr, int pc);       /* pr, pc: the pivot (-1: none) with the ratios */
bool sx_pivot(tab_t const *t, int *pr, int *pc, bool bland);      /* false: no negative left (pc -1) or no positive in the column (pr -1) */
void sx_turn(tab_t *t, int pr, int pc, bool say);
int sx_run(tab_t *t, bool say);                     /* 0 optimal, 1 unbounded, 2 no feasible solution, 3 too long */
rat_t sx_var(tab_t const *t, int c);                /* the value of a column's variable */
#endif
