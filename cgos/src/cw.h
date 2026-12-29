/* V210CAS: the maths of a CAS page (CGCAS.CGP; casapp.h is what the page asks). What is typed becomes a tree (cw_tree.c); giac_run.h's giac works it out; its answer is read back into a
   tree, checked with numbers by CG100+ itself (cw_run.c), and written in Casio's 2D maths. giac is only ever asked through giac_run().
   Without giac's file the symbolic maths of CG100+ (cas.h) answers what it can. */
#ifndef CW_H
#define CW_H
#include <stdbool.h>
#include <stdint.h>
#include "math2d.h"
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.7182818284590452354
#endif

/*--- the tree: nodes of one arena, first child and next sibling. 0: none ---*/
typedef uint16_t wx;
enum { W_NONE, W_NUM, W_SYM, W_ADD, W_MUL, W_DIV, W_NEG, W_POW, W_CALL, W_LIST, W_SEQ, W_REL, W_AND, W_OR, W_FACT, W_DASH, W_STO, W_WORD };
enum { WR_EQ, WR_LT, WR_GT, WR_LE, WR_GE, WR_NE };
/* Letters: 0-25 A-Z, then: */
enum { WS_X = 26, WS_THETA, WS_R, WS_PI, WS_E, WS_I, WS_INF, WS_OO /* an infinity without a sign */, WS_UNDEF, WS_TRUE, WS_FALSE,
       WS_C0, WS_N0 = WS_C0 + 10, WS_COUNT = WS_N0 + 10 };
#define WS_LETTERS 29           /* those that can be typed as a name */
typedef struct { uint8_t op, sub; wx kid, next; uint16_t val; } wn_t;   /* val: a number's or a name's text */
extern wn_t *wn;
extern bool cw_full;            /* the arena ran out since cw_reset() */
bool cw_open(void);             /* the arena; false: no memory */
void cw_close(void);
void cw_reset(void);
wx w_new(int op, int sub, wx a, wx b);      /* a, b: its children (each has one parent) */
wx w_int(long n);
wx w_num(char const *digits, int n);
wx w_sym(int s);
wx w_call(char const *name, wx args);       /* args: the first of a row of siblings */
wx w_word(char const *t);
void w_add(wx parent, wx kid);
wx w_copy(wx a);
int w_count(wx a);                          /* its children */
wx w_arg(wx a, int i);
char const *w_name(wx a);                   /* a call's, a number's or a word's text */
bool w_is(wx a, char const *call);
bool w_same(wx a, wx b);
int w_size(wx a);
bool w_has(wx a, int sym);
bool w_letters(wx a);                       /* a letter anywhere (not pi, e, i, infinity) */
bool w_has_call(wx a, char const *name);
wx w_put(wx a, int sym, wx with);           /* a copy of a with the letter replaced */
#define W_KIDS(k, a) for(wx k = wn[a].kid; k; k = wn[k].next)

/*--- text ---*/
int w_giac(wx a, char *out, int size);      /* in giac's syntax; -1: it doesn't fit */
int w_cas(wx a, char *out, int size);       /* in Calculate's (cas_line) */
wx w_read(char const *t);                   /* giac's text; 0: it can't be read */
/* a typed line. 0: a Syntax ERROR, *at where */
wx w_line(expr_t const *e, cursor_t *at);
extern char w_unknown[24];                  /* ... because this name before a bracket is no command; "": something else */
void cwd_put(char const *name, char *w, int size);      /* cw_calc.c: what a command chosen by its name types */
extern uint32_t w_funcs;                    /* letters defined as functions: p(3) is no product */
extern wx (*w_ans)(void);                   /* what Ans is */
void w_show(wx a, expr_t *out);             /* 2D, appended to out */
wx w_tidy(wx a);                            /* one fraction for each term, whole numbers multiplied out and cancelled: the same value */

/*--- numbers ---*/
typedef struct { double re, im; } cz;
extern cz cw_env[WS_COUNT];
extern double w_most;                       /* the largest term of a sum in the last w_eval or w_real: what rounding is measured by */
bool w_eval(wx a, cz *out);                 /* false: not a number there */
bool w_real(wx a, double *out);
int w_truth(wx a);                          /* an inequality or some: 1, 0; -1: it can't be said */
double w_term(wx a, double *size);          /* w_real, and the size of its largest part (what rounding is measured by); NAN: none */

/*--- names that can be typed: cw_names.c ---*/
enum { CM_VAR = 1,      /* its second argument names a letter: a value given to that letter isn't put in */
       CM_EQ = 2,       /* the answer equals its first argument */
       CM_FORM = 4,     /* the answer's form is what was asked for: it isn't tidied by simplify */
       CM_OWN = 8 };    /* cw_run.c works it out and checks it itself */
typedef struct { char const *name, *what, *eg; uint8_t flags; } cw_cmd_t;     /* what: its arguments; eg: an example */
extern cw_cmd_t const cw_cmds[];
extern int const cw_ncmds;
typedef struct { uint8_t menu; char const *label, *put; } cw_item_t;          /* a menu's row; put: typed, the cursor at |; "#..": a template (cw_menu.c) */
extern cw_item_t const cw_items[];
extern int const cw_nitems;
enum { MN_ALG, MN_SOLVE, MN_CALC, MN_DE, MN_TRANS, MN_MAT, MN_NUM, MN_ASSUME, MN_COUNT };
extern char const *const cw_menus[MN_COUNT];
int cw_more(char *t, int i);                   /* the names of giac's that have no row in cw_cmds: t: the i'th (32 bytes); NULL: how many */
cw_cmd_t const *cw_cmd(char const *name);
void cw_type(cursor_t *c, char const *t);      /* cw_type.c: a menu's text typed; "|": where the cursor is left */
/* the name (its own spelling) of what is typed as t[0..n-1] before a bracket, or NULL. exact: as spelled only */
char const *cw_known(char const *t, int n, bool exact);

/*--- a sum ---*/
enum { CW_OK, CW_SYNTAX, CW_ABSENT, CW_MEMORY, CW_STOP, CW_LONG, CW_MATH, CW_SLOW };
typedef struct {
    int err;
    char why[72];               /* CW_MATH: why, in plain words */
    char note[72];              /* a line under the answer, or "" */
    wx val, show;               /* the answer, to go on with; as it is written (x=2 for a solution) */
    bool approx;                /* a decimal that is no exact answer */
    bool own;                   /* CG100+'s own symbolic maths answered */
} cw_out_t;
extern bool cw_cplx;                                        /* Complex Mode isn't Real (the CAS app's): a polynomial's equation has all its solutions */
bool cw_ordinary(wx a);                                     /* no command in it, only functions of numbers */
void cw_work(wx line, expr_t const *typed, cw_out_t *r);     /* between work_begin() and work_end() */
wx cw_decimal(wx a);                                        /* 10 figures; 0: none */
/* CG100+'s own Working for a line with that answer, if it does the same sum: cas_work_rows (cas.h) holds it. */
bool cw_working(wx line, wx val);
bool cw_steps(wx line, wx val);             /* cw_steps.c: the same for what Calculate has no Working for: row reduction, det, inverse, laplace */

/*--- what is assumed (the page keeps it, casapp.h) ---*/
enum { AS_NONE, AS_POS, AS_NEG, AS_NONNEG, AS_WHOLE, AS_COUNT };
extern uint8_t cw_assumed[WS_LETTERS];
void cw_forget_all(void);
extern bool cw_told;            /* giac has the assumptions as they are now */
void cw_leave(void);            /* giac forgets them: Calculate asks it too */
#endif
