/* CG100+: a letter where CG100+'s own tools want a number.

   A question that leaves a letter (k, a, μ, M ...) is often typed as it stands. Casio's evaluator reads a letter as the
   variable of that name: 0 when nothing was stored, or whatever an earlier question left there. In Calculate that is
   what the student asked for; in a setup form it is a confident wrong answer. So every number field of an extra is
   read with lt_value(), never with ev_value():
     - a letter that holds 0 (never stored) is refused: LT_LETTER, and the caller shows LT_TITLE, LT_WHY on the field;
     - a letter that holds a number is used, and lt_note() says so ("K=5 (stored)"): the caller shows it.
   A tool that carries letters exactly parses its field with cas_parse() and has nothing to do with this. Casio's own
   screens keep ev_value(). A function's own variable (the K of a sum typed in the field) is not such a letter; pi,
   e, i, Ans and list names are not variables at all. */
#ifndef LETTERS_H
#define LETTERS_H

#include <stdbool.h>

#define LT_TITLE "Math ERROR"
extern char const lt_why[];                 /* "Type a number here, not a letter" (in the .c: tools/langlist.py reads those) */
#define LT_WHY lt_why

enum { LT_OK, LT_BAD, LT_LETTER };

void lt_begin(void);                        /* a new calculation: no stored letter used yet */
int lt_value(char const *ascii, double *v); /* LT_BAD: as ev_value()'s false */
/* the stored letters lt_value() used since lt_begin(): "K=5, M=2 (stored)"; "": none */
char const *lt_note(void);
/* the same line for the letters of one text, 0 said too ("A=0 (nothing stored)"): Casio's FMin( and its kind,
   whose answers stay Casio's */
char const *lt_note_of(char const *ascii, unsigned but);

/* set around a Casio number popup (gt_ask_number) opened by an extra: it asks lt_value() too */
extern bool lt_ask;

#endif
