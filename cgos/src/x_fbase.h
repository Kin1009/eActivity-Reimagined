/* What the question types of Solve a Question share, over its two parts: A-level Maths (x_solve.c, x_fdrv.c; CGMATHS.CGP) and
   Further Maths (x_furth.c; CGFURTH.CGP). The functions are x_solve.c's and x_fbase.c's, so they are in CGMATHS, which Further Maths
   needs; Further Maths gives back one function, xs_further. Not for anyone else: x_solve.h is Solve a Question's interface.
   Include it before shortcall.h */
#ifndef X_FBASE_H
#define X_FBASE_H
#include "x_solve_in.h"
#include <stdarg.h>
#include "matrix.h"

#ifndef M_PI                                /* (the calculator's math.h has neither) */
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif
#define R0 "\x06" "0"
#define R1 "\x06" "1"
#define R2 "\x06" "2"
#define R3 "\x06" "3"
#define R4 "\x06" "4"
#define R5 "\x06" "5"
#define R6 "\x06" "6"
#define IU "\x7f\x50"
#define PIC "\xe6\x4f"
#define LAM "\xe6\x4a"
#define FRA(a, b) "\x01" a "\x02" b "\x03"
#define SUP(a) "\x04" a "\x03"
#define RT(a) "\x05" a "\x03"
#define SY 24
#define SZ 25
#define PM "\xe5\xbe"
#define SGMA "\xe5\x51"
#define TM "\xa9"
#define FSN 60                              /* the longest list typed (a field holds 199 characters) */

typedef struct { double *x; int n; } fl_t;  /* a list, on the heap for one solution (fs_mem) */
extern double *fs_mem;                      /* 12 lists of FSN */
enum { M_A, M_B, M_C, M_D, M_E1, M_F, M_G, M_H, M_COUNT };
#define ML(k) (fs_mem + (k) * FSN)

/* x_solve.c's */
#define MU "\xe6\x4b"
#define SIG "\xe6\x51"
#define XBAR "\xc2"
#define SQ "\xe5\xc2"
#define NE "\x11"
#define LE "\x10"
#define GE "\x12"
#define DIV "\xb9"
#define ROOT "\x86"
#define THETA "\xe6\x47"      /* V1SOLVE2 */
#define AL "\xe6\x40"
#define DEG "\x9c"
#define S1 "\xe5\xd1"
#define S2 "\xe5\xd2"
/* numbers as text: gg as given (10 figures), g5 found (5 figures), gn any; gb in brackets when it is negative */
char const *gn(double v, int sig), *gg(double v), *g5(double v), *gb(double v);
void sy(char const *f, ...), an(char const *f, ...);    /* a line of Working; an answer row with its part's letter */
void sy_put(char const *t);
/* shorter calls, as shortcall.h's: L=R, x squared, where nearly every one is so */
cx eq2(cx a, cx b), sqr(cx a);
#define c_rel(k, a, b) (SC_IS(k, R_EQ) ? eq2(a, b) : (c_rel)(k, a, b))
#define c_powi(a, n) (SC_IS(n, 2) ? sqr(a) : (c_powi)(a, n))
int n_roots(cx r);
cx root_at(cx r, int i);
int real_roots(cx r, double *x, cx *v, int max);
extern int cmd_n;
extern expr_t *cmd_out;
bool cmd(char const *c, int f);
void cmd_free(void);
void put_rows(int from, int to);
int row_with(char const *s, int from);
double (ev_at)(cx f, int s1, double v1, int s2, double v2);
double ev1(cx f, int v, double x);
#define ev_at(f, s1, v1, s2, v2) (SC_IS(s2, -1) ? ev1(f, s1, v1) : (ev_at)(f, s1, v1, s2, v2))      /* (one letter: a shorter call) */
void tree_row(char const *l, cx v, bool asc, bool head_row);
bool level_of(char const *s, double *lv, int f);
void ctx_hint(char const *eg);
bool agree(A, int f, char const *nm, double v, double c);
cx (integ)(cx f, int s);
char const *de_letter(int k, bool ind);                 /* a differential equation's letters: choice k of its Rate */
int de_sym(char const *l);
extern char const *map_dep, *map_ind;
void map_xy(expr_t *e, char const *dep, char const *ind);
void take_mapped(void);
void value_mapped(char const *l, cx v);

/* x_fbase.c's */
cx (sm)(cx e), sm_div(cx a, cx b), sm_ex(cx e), sm_mul(cx a, cx b), sm_less(cx a, cx b), sm_add(cx a, cx b), sm_neg(cx a), sm_at(cx a, int s, cx v);
cx Ii(void), Pi(void);
void vlog(char const *t, va_list ap);
void fw(char const *t, ...), fa(char const *l, char const *t, ...), fl(char const *t);
char const *dtx(double v);
int64_t gcd64(int64_t a, int64_t b), gcd_(int64_t a, int64_t b);
cx fparse(char const *s, int f, bool *ok, bool complex);
int fletter(cx e, int skip);
cx whole_poly(cx e, int s);
double fval(cx e);
cx fangle(double th);
cx (lin1)(cx e, int s);
bool lin_solve(cx e1, cx e2, int s1, int s2, cx *v1, cx *v2);
char const *sub_n(int k), *itx(int64_t v);
void flf(char const *f, ...);
void fm_sym_name(int s, char *o);
bool fs_list(char const *s, int f, fl_t *o, double *mem);
bool fs_num(A, int i, double *v, bool *has), fs_n(A, int i, double *n);
int fs_cxs(char const *s, int f, cx *o, int max);
bool log_irr(A);

bool xs_fdrv(A, uint8_t const *ch);                     /* x_fdrv.c: XS_FDRV, which Edexcel's A-level asks too */
bool xs_further(int t, A, uint8_t const *ch);           /* x_furth.c: every type XS_FURTHER says yes to */
#endif
