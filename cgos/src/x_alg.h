/* CG100+ (EDXALG): the algebra questions Edexcel's Paper 1 and 2 ask that no tool did (x_alg.c): Solve a
   Question's types for them. Each works its own lines (cas_work) and hands them over part by part (x_solve_in.h). */
#ifndef X_ALG_H
#define X_ALG_H

#include "cas.h"
#include <stdbool.h>
#include <stdint.h>

enum { XA_IMAGE, XA_FUNC, XA_FIT, XA_CROSS, XA_TERMS, XA_RECUR, XA_LOGS, XA_PROOF, XA_N };

/* its functions (x_solve_in.h says why they are in a table) */
typedef struct {
    /* form t from its fields (a[i]: field i as typed, "" when empty; ch[i]: a choice's option); false: fail() has said why */
    bool (*solve)(char const (*a)[200], uint8_t const *ch, int t);
    /* c[2]v^2+c[1]v+c[0]=0 at the letter's values that make c[2] zero: *r (from b^2-4ac) put right, and what it leaves out in ne */
    int (*lead)(cx const *c, int v, int K, int how, cx *r, cx *ne);
    /* field i's name where it depends on a choice, or NULL */
    char const *(*field_name)(int t, int i, uint8_t const *ch);
    void (*clear)(cx e, int s);                         /* EDXFIX2: the line that multiplies e = 0 by its one bottom */
} xa_calls_t;
extern xa_calls_t const xa_calls;
#endif
