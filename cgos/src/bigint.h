/* CG100+ (+ mode): exact whole-number arithmetic with no size limit. */
#ifndef BIGINT_H
#define BIGINT_H

#include <stdbool.h>

#define BI_DIGITS 2700          /* the longest number (1000! has 2568 digits) */

/* What a line worked out exactly comes to: num, or num/den when it is not whole */
typedef struct {
    char *num, *den;            /* Casio-coded text (malloc'd); den NULL: a whole number */
    double d;                   /* the value (1e300 for anything longer) */
    char sci[40];               /* ten digits of it, x10 its power */
    int digits;                 /* of num */
    bool decimal;               /* a decimal was typed */
    int var;                    /* the memory the line stores into (ev_vars' index), -1 none */
} bi_out_t;

/* Work out a line (ASCII form from m2_to_ascii) exactly: whole numbers and fractions of any length,
   + - x / ^ !, nPr, nCr, Rmdr, Int/, GCD, LCM, MOD, MOD_Exp, Abs, Int, Intg, Frac, roots that come out,
   Ans and the memories. False: the line is anything else (*o is untouched), or longer than BI_DIGITS
   (bi_too_long). */
/* bi_before: before the evaluator works a line out; the next bi_line reads Ans and the memories as they were */
void bi_before(void);
bool bi_line(char const *ascii, bi_out_t *o);
extern bool bi_too_long;
void bi_free(bi_out_t *o);
/* The last line's value is Ans now (and in the memory it stores into): ev_ans and ev_vars hold its
   double, and the long value counts for as long as they do. bi_drop: Ans is another line's */
void bi_keep(void);
void bi_drop(void);
/* digits (or "num/den") as Ans: the history read back at the start, a line run again */
void bi_set_ans(char const *digits);

/* the digits of a whole number as Casio's ten and a power of ten */
void bi_sci(char const *digits, char *out, int size);

/* A whole number's prime factors, Casio-coded ("2^3x3x5^2" with superscript digits), malloc'd; NULL:
   not a whole number from 2. *rest: the last factor is not a prime, only what could not be split */
char *bi_factors(char const *digits, bool *rest);

#endif
