/* x_solve.c's own helpers, for the files that hold some of its question types (x_mech.c). Not for anyone else:
   x_solve.h is Solve a Question's interface. The short names are x_solve.c's; the linker sees them with xsi_ */
#ifndef X_SOLVE_IN_H
#define X_SOLVE_IN_H

#define S xsi_S
#define part xsi_part
#define np_used xsi_np_used
#define text_row xsi_text_row
#define line xsi_line
#define head xsi_head
#define lab xsi_lab
#define answer_text xsi_answer_text
#define take xsi_take
#define num xsi_num
#define cas_ready xsi_cas_ready
#define parse xsi_parse
#define value_of xsi_value_of
#define parse_num xsi_parse_num
#define fmt_acc xsi_fmt_acc
#define fail xsi_fail
#define brg0 xsi_brg0
#define nb xsi_nb
#define plab xsi_plab
#define val_p xsi_val_p
#define val_l xsi_val_l
#define part_head xsi_part_head
#define answer_p xsi_answer_p
#define next_part xsi_next_part
#define ans_num xsi_ans_num
#define acc_line xsi_acc_line
#define carry xsi_carry
#define carry_num xsi_carry_num
#define part_cmd xsi_part_cmd
#define t_mech xsi_t_mech

/* (after the names: a sink's own "line" is renamed with them, the same in both files) */
#include "x_solve.h"

#define A char const (*a)[200]

/* where the solution goes: xs_solve()'s sink, by way of functions of x_solve.c's (S->value(...) is then a plain call) */
void xsi_value(char const *lab, cx v);
void xsi_shown(char const *lab, expr_t *e);
void xsi_row(expr_t *e, bool blue);
static xs_sink_t const xsi_fwd = { xsi_value, xsi_shown, xsi_row };
static xs_sink_t const *const S __attribute__((unused)) = &xsi_fwd;
extern char part;                       /* the part's letter */
extern bool np_used;
bool fail(char const *title, char const *why, int field);
bool solved(void);                      /* the CAS has no error, or fail("Math ERROR") */

expr_t *text_row(char const *t);
void line(char const *t, bool blue);                    /* a Working row */
void head(char const *t);                               /* a part's blue heading */
char const *lab(char const *t);
void val_p(char const *l, cx v);                        /* an answer row; its label as plab, as lab */
void val_l(char const *l, cx v);
void answer_p(char const *t);
void part_head(char const *t);                          /* next_part and head */
char const *plab(char const *t);                        /* "(c) " before a part's first answer only */
void answer_text(char const *t);
void take(void);                                        /* the CAS's logged lines as Working rows */
void num(double v, int sig, char *out, int size);
bool cas_ready(void);
#define NOT_USED(i) (xs_read &= ~(1u << (i)))      /* read, but no answer depends on it */
cx parse(char const *s, int f, bool *ok);
bool value_of(char const *s, double *v, int f, char const *what);
cx parse_num(char const *s, int f, bool *ok);          /* a number field, exact; a letter as value_of() takes it */
char const *brg0(char const *s);
void nb(double v, int sig, char *out);                 /* num into 24 characters or more */
void fmt_acc(double v, char *out, int size);            /* to the form's Accuracy: */
void next_part(void);
void ans_num(char const *name, double v, char const *unit);
void acc_line(char const *name, double v, char const *unit);
void carry(char const *key, cx v);
void carry_num(char const *key, double v);
bool part_cmd(char const *h, char const *c, char const *l, char *ascii, int size, int f);
bool t_mech(A, int form, signed char const *map, int nmap);

/* x_mech.c: Edexcel's mechanics and vectors (its forms: x_eqx.c's eforms[]). Its code and x_alg.c's are in the forms' pack
   (LATE_CODE, coldstr.h), so nothing outside may name a function of theirs: they are called through these tables */
typedef struct {
    bool (*slope)(A, uint8_t const *ch), (*proj)(A, uint8_t const *ch), (*ladder)(A, uint8_t const *ch), (*varacc)(A, uint8_t const *ch),
         (*fma)(A, uint8_t const *ch), (*stages)(A), (*vect)(A, uint8_t const *ch), (*vline)(A);
} em_calls_t;
extern em_calls_t const em_calls;
#endif
