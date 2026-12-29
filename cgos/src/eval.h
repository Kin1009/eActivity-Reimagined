/* CG100+: Calculate's evaluator. Numbers are kept exact where Casio keeps
   them exact (sums of rational x square root x pi terms), with a double
   alongside; results are written as Casio shows them. */
#ifndef EVAL_H
#define EVAL_H

#include <stdbool.h>
#include <stdint.h>
#include "math2d.h"

#define EV_TERMS 4
typedef struct { int64_t p, q; int32_t s; int8_t pi; } ev_term_t;   /* p/q x sqrt(s) x pi^pi */
typedef struct {
    double d;
    double im;          /* imaginary part (never exact) */
    bool exact;
    uint8_t dec;        /* V110KEYS: a cell typed without the fraction mark (1÷3): with + off it is written as a decimal, as the OS keeps it */
    uint8_t kind;       /* 0: a number. Other kinds (list, matrix, vector, symbolic) put their data in obj */
    int n;
    ev_term_t t[EV_TERMS];
    void *obj;
} value_t;

enum { EV_OK, EV_SYNTAX, EV_MATH, EV_NONREAL, EV_DIM, EV_ARG, EV_MEMORY,
       EV_TYPE, EV_NODATA, EV_NEEDMAT, EV_NEEDMATVEC,
       EV_NEEDLIST,                                       /* LST1: a number where a list must be */
       EV_POLAR,
       EV_STACK,
       EV_STOP };                                         /* V200STOP: AC or SHIFT AC came (os.h work_stop): no message of its own */                                        /* GT4: "Stack ERROR" (function memories nested too deep: fn_fnmem.c) */                                        /* CX1: "Invalid Polar Form" (fn_cplx.c) */   /* a matrix where it cannot go, or none where one must */
enum { ANGLE_RAD, ANGLE_DEG, ANGLE_GRA };

extern int ev_stored;           /* the letter the last ev_line stored in, -1 none (ev_stored_was: its value before) */
extern int ev_angle;
extern int ev_complex;           /* Complex Mode: 0 Real, 1 a+bi, 2 r∠θ */
extern value_t ev_vars[29];        /* A-Z, x, theta, r */
extern value_t ev_ans, ev_stored_was;
extern char const *ev_reason;   /* plain-English cause of the last error, or NULL */
/* UX7: with + on, numeric calculus (∫, d/dx, d²/dx², Σ, Graph Solve ∫dx, dy/dx) works trig of its variable
   in radians whatever the angle setting. ev_calc_rad_begin switches ev_angle to Radian when that applies
   (end NULL: to the end of f) and returns the setting to put back; ev_calc_rad_note(value in radians, value
   in the setting, that worked) sets ev_calc_note when the rule changed the answer (reset by ev_line). */
extern bool ev_calc_note;
bool ev_trig_of_var(char const *f, char const *end, int var);
int ev_calc_rad_begin(char const *f, char const *end, int var);
void ev_calc_rad_note(double rad, double set, bool set_ok);
#define EV_CALC_NOTE "Calculus: x in radians"

/* Evaluate the ASCII form of a line (m2_to_ascii). On EV_OK the result is
   written into out (an empty expression) as Casio displays it, and Ans is
   set. */
int ev_line(char const *ascii, expr_t *out);
/* The error message of a code */
char const *ev_message(int code);
/* HIST1: after ev_line(ascii) failed: the offset in ascii where it stopped (-1: not known) */
bool ev_stopped(void);          /* V200STOP: AC: give up now */
int ev_error_at(char const *ascii, bool *inner);
/* The plain value of a line (for graphs and tables); false on any error */
bool ev_value(char const *ascii, double *out);
/* V110IMPLICIT: the values of a line over a box of x and Y, by interval arithmetic (eval.c); -1: not a line it
   can read (use ev_value), 0: no value in the box */
enum { EV_BOX_OK = 1, EV_BOX_PART = 2, EV_BOX_JUMP = 4 };
int ev_box(char const *ascii, double x0, double x1, double y0, double y1, double *lo, double *hi);
int ev_box_hold(char const *ascii);     /* this text next, many times; NULL: over. The letters in it: 1 x, 2 Y, 3 both (or not known) */
void ev_box_forget(void);       /* gives back what it kept of the last lines (about 30 KB) */
/* V200G3D: a line over a grid of two letters (their numbers in ev_vars; lv -1: only one): read once, and at each point only
   what depends on both is worked out. V: the second letter's nv values. NULL: not a line the line cache takes, or an error
   everywhere (use ev_value). A value as ev_value's, NAN: none */
typedef struct ev_grid ev_grid_t;
ev_grid_t *ev_grid_open(char const *ascii, int lu, int lv, double const *V, int nv);
void ev_grid_row(ev_grid_t *g, double u, double *out);          /* the nv values at u */
double ev_grid_point(ev_grid_t *g, double u, double v);         /* anywhere */
void ev_grid_close(ev_grid_t *g);
/* The variables a line reads from the memory, bits as ev_vars (letters.h). ev_bind(v), ev_unbind(what it gave): around
   a function's own variable, which is none */
uint32_t ev_letters(char const *ascii);
/* ... only the letters it names, nothing worked out (V200BINOM; bits as above) */
uint32_t ev_letters_in(char const *s);
uint32_t ev_bind(int var);
void ev_unbind(uint32_t was);
extern int ev_value_err;     /* V1GRAPH: why the last ev_value was false (EV_SYNTAX: it can't be read, as Graph's Syntax ERROR) */
/* v as text with sig significant digits (hand-made: no float printf here) */
bool fn_pi_trig(char const *s);         /* fn_solve.c: \xe6\x4f inside a sin, cos or tan of s */
void ev_num_text(double v, int sig, char neg, char *out, int size);
/* Write v as Calculate shows it: mode 0 as after EXE, 1 the standard
   (exact) form, 2 the decimal (the FORMAT key toggles 1 and 2), 3 a mixed
   fraction, 4 sexagesimal, 5 ENG, 6 reverse ENG (the Format menu) */
void ev_show(value_t v, int mode, expr_t *out);
void ev_show_top(value_t v, expr_t *out);        /* exact, (-1-√22)/3 with its signs on top */


/* ---- Extensions: other files add functions and operators without editing
   eval.c. A package defines its evx_<name>() (see evext.c), which registers
   what it adds; that runs once, before the first line is evaluated.

   ev_register("nCr(", 2, 2, fn)    a function, named as its ASCII form with
                                    the "(" (m2_to_ascii decides the form);
   ev_register_infix(token, level, fn)   a binary operator at Casio's priority
        level: 9 (nPr, nCr, the polar mark), 11 (like x and /), 13 (relations),
        14 (And), 15 (Or, Xor); same level: left to right;
   ev_register_postfix(token, fn)   comes after its value (level 3: %, the
        engineering symbols, the r and g angle marks). */
typedef value_t (*ev_fn_t)(value_t const *a, int n);
void ev_register(char const *name, int min_args, int max_args, ev_fn_t fn);
void ev_register_infix(char const *token, int level, value_t (*fn)(value_t a, value_t b));
void ev_register_postfix(char const *token, value_t (*fn)(value_t a));
void ev_init(void);                               /* evext.c */

/* For extension code: values and exact arithmetic */
value_t ev_real(double d);                        /* a decimal */
value_t ev_frac(int64_t num, int64_t den);        /* exact num/den */
value_t ev_fail(int code, char const *reason);    /* raise EV_MATH / EV_SYNTAX / EV_NONREAL; returns 0 */
bool ev_whole(value_t v, int64_t *n);             /* is v an exact whole number? */
int ev_error(void);                               /* LST1: the error raised so far on this line (EV_OK: none) */
value_t ev_add(value_t a, value_t b);
value_t ev_sub(value_t a, value_t b);
value_t ev_mul(value_t a, value_t b);
value_t ev_div(value_t a, value_t b);
value_t ev_pow(value_t a, value_t b);
value_t ev_sqrt(value_t a);
/* The result line marks: call when the function's result should be shown as
   a fraction/root/pi form if it is exact (like the root and fraction keys) */
void ev_want_exact(void);

#endif
