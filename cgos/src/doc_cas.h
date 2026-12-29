/* V210DOC: the engine of a page whose letters stay letters (a CAS page; docs/documents.md). The page (doc_calc.c, doc.c) has the lines, their
   names, functions, order, circles, Ans, history and saving. An engine gets one finished formula at a time: every name with a value or a function
   on the page is put in already, what is left are letters without a value. It keeps nothing between two calls but what dcas_assume told it.
   doc_cas.c: giac through CGCAS.CGP (casapp.h), else CG100+'s own symbolic maths (cas.h). */
#pragma once
#include "doc.h"

typedef struct {
    char why[72];                       /* no answer: why, in plain words */
    char note[72];                      /* a line under the answer, or "" */
    expr_t *show[DOC_ROOTS];            /* the answers as they are written (the page frees them), for an equation without x= */
    int n;
    bool more;                          /* there are more than DOC_ROOTS */
} dcas_out_t;

/* before a page is worked out: nothing is assumed. false: there is no engine, why says so (72 bytes) */
bool dcas_begin(char *why);
/* a line "= assume x > 0", in the order of the page; it holds for the lines below. false: it can't be, why says so */
bool dcas_assume(expr_t const *e, char *why);
/* e worked out: exact, simplified. letter (0-25 A-Z, 26 x, 27 theta): e is an equation to solve for it; -1: a sum or a command.
   from, to: only for an equation with the letter inside a sin, cos ...: every root between the two; NULL: those of one turn from 0.
   Between work_begin() and work_end(); AC: work_stop() is asked, false. The angle unit is ev_angle */
bool dcas_work(expr_t const *e, int letter, expr_t const *from, expr_t const *to, dcas_out_t *o);
/* t[0..n-1], a word before a bracket in a file: a command the Catalog hasn't, laplace( */
bool dcas_name(char const *t, int n);
/* the items of a command's name with its bracket, if one starts at item i of e, else 0. *letters: bit k: its argument k (from 0) names a letter,
   or a list of them (diff(f,x), limit(f,x,0), solve([...],[x,y])): they stay letters, though they have a value on the page */
int dcas_call(expr_t const *e, int i, int *letters);
/* CG100+'s own lines for the same sum and the same answer, in cas_work_rows (cas.h; the caller frees them). false: there are none */
bool dcas_working(expr_t const *e, int letter, expr_t const *from, expr_t const *to);
bool dcas_decimal(expr_t const *e, expr_t *out);        /* an answer in decimals; false: it has none */
