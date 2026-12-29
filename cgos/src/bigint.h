/* CG100+ (+ mode, Settings > Unlimited Integers): exact whole numbers up to BI_DIGITS digits. */
#ifndef BIGINT_H
#define BIGINT_H

#include <stdbool.h>

#define BI_DIGITS 2700          /* the longest number (1000! has 2568 digits) */

typedef struct {
    char *num;                  /* a whole answer: Casio-coded text (malloc'd); NULL: it is not whole */
    int digits;                 /* of num */
    double d;                   /* the value (infinity past 10^308) */
} bi_out_t;

/* Work out a line (ASCII form from m2_to_ascii) exactly, with whole numbers and fractions of any length on the way:
   + - x / ^ !, nPr, nCr, Rmdr, Int/, GCD, LCM, MOD, MOD_Exp, Abs, Ans and the memories. Before the evaluator does:
   Ans is still the last answer. False: the line is anything else, or longer than BI_DIGITS (bi_too_long), or AC
   (os.h work_stop) stopped it (bi_stopped). */
bool bi_line(char const *ascii, bi_out_t *o);
void bi_free(bi_out_t *o);
extern bool bi_too_long, bi_stopped;

/* Ans (ev_ans, set just before) is this long number: it counts for as long as ev_ans holds its double. bi_drop: no more */
void bi_set_ans(char const *digits);
void bi_drop(void);

/* a whole number's digits as Casio's ten and a power of ten */
void bi_sci(char const *digits, char *out, int size);

/* the prime factors of a whole number above 1, Casio-coded (malloc'd; powers as superscript digits). *rest: the last one
   may be split further. NULL: not such a number, or AC (bi_stopped) */
char *bi_factors(char const *digits, bool *rest);

#endif
