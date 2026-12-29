/* CG100+: the symbolic core (exact algebra with letters). Native C, no
   Python. Everything the A-level extras need rests on this: Simplify, Expand,
   Factorize, Solve Exact, derivatives, integrals, exact ln/e results.

   An expression is a tree of nodes in one arena; a node is named by a cx
   (16-bit index, 0 = none). Trees are always in canonical form: the
   constructors (c_add, c_mul, c_pow, c_fn) simplify as they build, so two
   equal expressions built in different ways are the same tree:
   - sums and products are flat, sorted, with like terms / like bases merged;
   - numbers are exact fractions (64-bit; a float only after an overflow or a
     typed decimal that asked for it);
   - roots of numbers are products of prime powers with exponents in (0,1):
     sqrt(12) = 2 * 3^(1/2), 1/sqrt(2) = (1/2) * 2^(1/2), so surds collect;
   - ln of a number is a sum of ln(prime); log_b(x) is ln(x)/ln(b);
   - sec, cosec, cot are powers of cos, sin and cos/sin; e^x is e to a power.
   The arena is emptied by cas_reset(); nothing is freed one by one. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef uint16_t cx;

enum { C_NUM, C_FLT, C_SYM, C_FN, C_POW, C_MUL, C_ADD, C_REL, C_LIST };
enum { F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH,
       F_ASINH, F_ACOSH, F_ATANH, F_LN, F_ABS,
       F_FACT /* UX8: n! of a letter (a whole number gives its value) */, F_COUNT };
/* Symbols: 0-25 are A-Z, then: */
enum { S_X = 26, S_THETA, S_R, S_PI, S_E, S_I, S_INF, S_C, S_K1, S_K2, S_K3, S_N,
       S_F0, S_COUNT = S_F0 + 15 };   /* S_F0..: the Formula Solver's fields (never typed) */
extern char const *cas_slot_name[15];  /* how cas_show writes S_F0.. (Casio codes) */
/* Relations (C_REL's kind) */
enum { R_EQ, R_LT, R_GT, R_LE, R_GE, R_NE };
enum { CAS_OK, CAS_MEMORY, CAS_MATH, CAS_SYNTAX };

extern int cas_error;
extern char const *cas_why;           /* UX3: the cause of the first CAS_MATH when it is known, else NULL */                 /* set by any failure since cas_reset() */

bool cas_init(int nodes, int kids, int nums);   /* allocate the arena (0s: defaults) */
void cas_free(void);                            /* ... and give it back (HOME) */
void cas_reset(void);
typedef struct { int n, k, q; } cas_mark_t;             /* V110FMMECH: forget what was built since the mark, but v[0..n-1] */
cas_mark_t cas_mark(void);
void cas_keep(cas_mark_t m, cx *v, int n);
extern int cas_mem_hit;
extern int cas_gen;                   /* PERF2: cas_reset() count */               /* PERF2: CAS_MEMORY happened since the caller cleared it */

/* Building (always canonical) */
cx c_int(int64_t n);
cx c_rat(int64_t p, int64_t q);
cx c_flt(double d);
double c_sf(double v, int sf);          /* EDXFIX9: to sf significant figures, halves up */
#define HALF_UP (1 + 1e-13)             /* a value times this, before it is rounded for a reader: halves go up */
cx c_sym(int s);
cx c_add(cx a, cx b);
cx c_sub(cx a, cx b);
cx c_neg(cx a);
cx c_mul(cx a, cx b);
cx c_div(cx a, cx b);
cx c_pow(cx a, cx b);
cx c_powi(cx a, int n);
cx c_sqrt(cx a);
cx c_fn(int f, cx a);
cx c_sum(cx const *v, int n);
cx c_prod(cx const *v, int n);
cx c_rel(int kind, cx a, cx b);
cx c_list(cx const *v, int n);
cx c_fn_raw(int f, cx a);
cx c_raw(int type, cx const *v, int n);   /* C_MUL or C_POW exactly as given (a factorised result) */

/* Looking */
/* V200CORE: in line, for speed: link-time optimisation doesn't reach the files that are a part */
typedef struct { uint8_t type, sub; uint16_t n; uint32_t a; } cas_node_t;
extern cas_node_t *cas_nodes;
extern uint16_t *cas_kids;
typedef struct { int64_t p, q; } cas_num_t;
extern cas_num_t *cas_nums;
#define CAS_IN_LINE static inline __attribute__((always_inline))
CAS_IN_LINE int c_type(cx a) { return cas_nodes[a].type; }
CAS_IN_LINE int c_kind(cx a) { return cas_nodes[a].sub; }                     /* symbol, function or relation number */
CAS_IN_LINE int c_n(cx a) { return cas_nodes[a].type <= C_SYM ? 0 : cas_nodes[a].n; }           /* number of operands */
CAS_IN_LINE cx c_arg(cx a, int i) { return cas_kids[cas_nodes[a].a + i]; }
bool c_rational(cx a, int64_t *p, int64_t *q);
bool c_integer(cx a, int64_t *n);
double c_float(cx a);                 /* value of a C_NUM or C_FLT */
int c_cmp(cx a, cx b);                /* total order; 0 = the same expression */
bool c_is(cx a, int64_t n);           /* a is the whole number n */
bool c_free_of(cx a, int sym);
bool c_has_float(cx a);

/* Text: parse the calculator's ASCII line form (m2_to_ascii); write a tree
   as plain text in Python/SymPy syntax (tests, and the base for display) */
cx cas_parse(char const *ascii);
cx cas_parse_arg(char const **s);     /* one argument: stops at its ',' or ')' */
int cas_text(cx a, char *out, int size);

/* Numbers */
double cas_eval(cx a, double const *sym_values);    /* NAN where not real */

/* Algebra */
cx cas_expand(cx a);
cx cas_subst(cx a, int sym, cx with);
cx cas_diff(cx a, int sym);
/* a as a polynomial in sym: coefficients c[0..deg] (free of sym), or -1 */
int cas_poly(cx a, int sym, cx *c, int max_deg);

/* Part 2 (cas_alg.c) */
int cas_main_symbol(cx a);            /* the letter to work in: x, theta, T, X, Y, Z, then the first present; -1 none */
cx cas_together(cx a);                /* one fraction, common factors cancelled */
cx cas_simplify(cx a);                /* together + sin^2 + cos^2 = 1 */
cx cas_factor(cx a);                  /* over the rationals; the result stays factorised */
cx cas_factor_letters(cx a);          /* GCSE: several letters: common factors, grouping, squares; 0: can't */
cx cas_exact_div(cx a, cx b);         /* polynomials: a/b, or 0 */
int cas_factor_list(cx a, int sym, cx *content, cx *fac, int *mult, int max);
cx cas_solve(cx eq, int sym);         /* list of solutions (0 on failure) */
bool cas_solve_approx(void);          /* the last solve gave decimals found numerically */

/* Part 3 (cas_int.c) */
void cas_square_rows(cx b, cx p, cx X, cx K, bool root);    /* V110FMPURE: b = pX^2+K, its lines in the Working */
cx cas_integrate(cx f, int sym);      /* an antiderivative (no +C), checked by differentiating; 0 if none found */
char const *cas_int_method(void);     /* the first method it used, or NULL */
cx cas_partfrac(cx f, int sym);       /* partial fractions (checked), or 0 */
/* CQ1: f from lo to hi (S_INF for an infinite end; |..| split at its zeros). *status 0 value, 1 diverges, 2 none found, 3 undefined between */
cx cas_defint(cx f, int sym, cx lo, cx hi, int *status);
/* f is infinite somewhere from a to b, at a bottom's 0 or a tan's: its integral there has no value (1/sqrt(x) from 0 has) */
bool cas_pole(cx f, int s, double a, double b, double *at);
/* PFIX3: the area between y = f and the x-axis from lo to hi when f crosses it (Working lines; F: f's integral
   or 0). cas_area_n: the crossings (0: none), at cas_area_x[]; cas_area_val: the area. Reset by cas_line. */
#define CAS_AREA_MAX 8
void cas_area_check(cx f, int sym, cx F, cx lo, cx hi);
extern int cas_area_n;
extern bool cas_area_wanted;
/* NOV3FIX3: Equation > Area: the region between y=f and a line from lo to hi (mode 0 the x-axis, 1 y=g,
   2 the horizontal line through the curve at lo and hi), with its Working; 0 and cas_area_why when it can't */
cx cas_area_region(cx f, int s, cx lo, cx hi, int mode, cx g);
extern char const *cas_area_why;    /* NOV1FIX3: the student asked for an area (the "area" search): else no area lines */
extern cx cas_area_x[CAS_AREA_MAX], cas_area_val;
extern char cas_area_note[48], cas_area_note_dec[48];   /* PFIX3: set by cas_line: "Area (crosses at pi/2) = 4pi" (a line under cas_note) and with decimals (FORMAT), or "" */
cx cas_limit_inf(cx e, int sym, int sign, int *status);   /* as sym -> +-infinity: 0 found, 1 grows, 2 not found */
cx cas_limit_num(cx e, int sym, cx a);                    /* a two-sided limit by values (0, p/q), or 0 */

/* Part 4 (cas_trig.c): every root of a trig equation in lo..hi (half = the
   angle unit's half turn: pi, 180 or 200), exact where it can be; a list */
cx cas_trigsolve(cx eq, int sym, cx lo, cx hi, cx half);
/* NOV0FIX1: sin, cos or tan of something not linear in sym (sin x²), else 0; a relation below the top */
cx cas_trig_nonlinear(cx a, int sym);
bool cas_inner_rel(cx a, bool top);
bool cas_undefined_at(cx f, int sym, cx x);
cx cas_csolve(cx eq, int sym, bool any);
int cas_complex_count(cx eq, int sym);                  /* UX3: non-real roots of a real polynomial (degree 2-12), -1: not one */
extern char cas_note[48];                               /* UX3: set by cas_line: one line under the result ("+2 complex roots ..."), or "" */                          /* UX3: complex roots: z^n = w (de Moivre), complex polynomials up to degree 4 */
cx cas_drop_never0(cx a, int sym);                      /* UX3: a's factors that can be 0 (e^u, numbers, 1/x^n dropped) */             /* UX3: f (or eq) undefined at sym = x (exact test); the reason goes in the Working */
/* a sin u + b cos u as R sin(u+-alpha) / R cos(u+-alpha); form 1..4 = sin+, sin-, cos+, cos-, 0 = best */
cx cas_rform(cx f, int sym, int form, cx half);
extern char const *cas_rform_why;      /* WA1: set when the picked R form has no acute alpha (UX7: with an answer: the line naming the form that fits) */
extern char const *cas_pcart_why;      /* UX7: pcart: the eliminations tried when none works */
extern int cas_rform_used;             /* UX7: the form answered, 1..4 (best fit: the one picked), and -R in front */
extern bool cas_rform_neg;
/* CQ1: the angle unit the engines work in; solve( on a trig equation = every root in one turn from 0 (0: not one) */
bool cas_has_letter(cx a);
cx cas_ln_both(cx eq, int s);          /* AS2: ln of both sides (a^f = b^g), or 0 */
bool cas_exp_working(cx f, int s);     /* AS2: Working for a hidden quadratic in a^x */             /* AS2: a letter anywhere (not pi, e) */
cx cas_trig_exact_values(cx a);        /* AS2: in Degree, cos(60) as 1/2 (numbers only) */
extern int cas_angle_unit;            /* 0 radians, 1 degrees, 2 gradians */
cx cas_trig_half(void);
bool cas_has_trig(cx a, int sym);
int cas_pi_in_trig(cx a);               /* NOV4FIX2: the first sin/cos/tan with pi in its bracket (F_SIN..), or -1 */
extern char cas_ineq_note[48];          /* NOV4FIX2: "Each lasts 108.55945" after a periodic inequality, or "" */
cx cas_trig_radians(cx f);
cx cas_top_common(cx r, int s);
cx cas_quot_tidy(cx r, int s);                /* V1SOLVE2: e^u (the rest simplified), for d²y/dx² of a quotient */           /* WA1: e^u or x^n out of a quotient's top */
extern char const *cas_solve_note;     /* WA1: set by a solve that needs a line under its answer */
extern cx cas_turn_hi;                 /* WA1: one turn of x for cas_solve_trig when set (statpts in Degree) */
cx cas_solve_trig(cx eq, int sym);
cx cas_solve_turn(cx eq, int sym);      /* cas_solve; a trig equation: every root in one turn */
cx cas_solve_between(cx eq, int sym, double lo, double hi);      /* the same, for lo to hi only */
cx cas_solve_numeric(cx eq, int sym);   /* every real root by sign changes, exact where p/q or a root fits; 0: another letter */
cx cas_snap_root(cx f, int s, double x);  /* a root found as a decimal: exact where p/q or a root fits, else the decimal */
cx cas_tidy(cx a);                      /* |number|, ln of roots and fractions, sqrt(u^2) = |u| */
cx cas_simplify_more(cx a);             /* simplify( as typed: + rational bottoms, trig identities when shorter */
cx cas_one_fraction(cx r);              /* a sum of fractions over one factorised bottom */

/* Part 5 (cas_ineq.c): an inequality as a list of pieces ({x<-2, x>3},
   {-2<x<3}); *all = every real number. 0 if it cannot be solved. */
cx cas_solve_ineq(cx rel, int sym, bool *all);
cx cas_solve_scaled(cx rel, int sym, bool *all);      /* one more letter, a positive constant; 0: not of that kind */

/* Part 6 (cas_sim.c): 2 or 3 simultaneous equations; {x=..,y=..} or a list
   of those. *status 1 = infinitely many, 2 = none (empty list). 0 = cannot. */
cx cas_simult(cx const *eqs, int n, int *status);

/* Part 10 (cas_any.c): n equations of any kind in at most n letters; every point that fits them all, *np of them
   in out[], nearest 0 first. cas_any_sym: the letters, cas_any_n of them (x, Y, Z, then by the alphabet).
   cas_any_more: ANY_MORE there are more, out[] has the first ANY_SHOWN; ANY_MAYBE there may be (they were looked for
   by numbers). ANY_NOTEQ: *bad is the equation. ANY_LETTER: more letters than equations. ANY_MEMORY: again after
   cas_reset() with numbers set (Newton's method only). cas_any_stop: asked now and then, true gives ANY_STOPPED. */
#define ANY_MAX 6
#define ANY_POINTS 32
#define ANY_SHOWN 10
enum { ANY_FOUND, ANY_NONE, ANY_INFINITE, ANY_NOTFOUND, ANY_NOTEQ, ANY_LETTER, ANY_MEMORY, ANY_STOPPED };
enum { ANY_ALL, ANY_MAYBE, ANY_MORE };
extern int cas_any_sym[ANY_MAX], cas_any_n, cas_any_more;
extern bool (*cas_any_stop)(void);
int cas_any(cx const *eqs, int n, cx out[][ANY_MAX], int *np, bool numbers, int *bad);

/* Part 7 (cas_series.c): Maclaurin terms up to sym^n; binomial expansion of
   c(a+b sym)^p up to sym^n (all terms for a whole p), *valid = |x|<.. or 0 */
cx cas_series(cx f, int sym, int n);
cx cas_binomial(cx f, int sym, int n, cx *valid);
extern cx cas_binom_first;              /* V200BINOM: the terms asked for, when a whole power has more of them (else 0) */
extern cx cas_binom_t[13];              /* ... one by one by rising power (some 0), cas_binom_n of them (0: not one bracket to a power) */
extern int cas_binom_n;
extern bool cas_binom_more;             /* ... and there are more after them */
void cas_binom_factor(cx a, cx v, cx p, cx u);          /* ... (a+v)^p = a^p(1+u)^p, and a^p's value */
cx cas_bincoef(cx f, int sym, cx w, cx val);            /* the term in x^w of a bracket (or none) times (a+bx)^n; val: the letter that makes its coefficient val */
extern char const *cas_coef_why;
void cas_binom_general(cx p, cx u, int terms);          /* the Working line (1+u)^p = 1+pu+p(p-1)/2!u^2+..., the numbers put in */
/* PFIX1: small angles: sin u ~ u, tan u ~ u, cos u ~ 1-u^2/2 (u = k sym), the mark scheme's lines in the Working;
   a polynomial after cancelling, else its series to first order (0: cas_small_why says why) */
cx cas_smallangle(cx f, int sym);
extern char const *cas_small_why;
extern bool cas_show_ascending;       /* cas_show: sums in rising powers (series) */
extern bool cas_rows_posfirst;
extern bool cas_show_posfirst;        /* PFIX1: sums lead with a positive term (Show That's Working) */
extern bool cas_show_work;            /* PFIX1: a Working row: fractions' bottoms lead with a positive term */
extern bool cas_show_asis;            /* NOV0FIX3: as substituted: 9^(5/2) kept (not a root), numbers not put over one denominator */
void cas_work_mark_asis(void);        /* NOV0FIX3: the last Working row is shown with cas_show_asis */
bool cas_work_asis(int i);

/* Part 8 (cas_ode.c): dY/dx = f(x, Y) (separable, linear); x0/y0 0 = general.
   a Y'' + b Y' + c Y = f; y0/dy0 0 = general. Results are Y = ... relations. */
cx cas_dsolve(cx f, int xs, int Ys, cx x0, cx y0);
cx cas_dsolve2(cx a, cx b, cx c, cx f, int xs, int Ys, cx y0, cx dy0);

/* Part 9 (cas_tools.c): small tools; each returns 0 when it does not apply */
cx cas_compsq(cx f, int sym);                         /* a(x+p)^2+q */
cx cas_polydiv(cx p, cx d, int sym);                  /* {quotient, remainder} */
cx cas_sumseries(cx f, int sym, cx lo, cx hi);        /* sum for sym = lo..hi, factorised */
cx cas_newton(cx f, int sym, cx x0, int n, int first);     /* first: the start is x0 (0) or x1 (1) */
extern int cas_iter_first;      /* PFIX3: newton( / fixedpt( name the start x0 (0) or x1 (1, typed); the Equation forms set it */           /* the iterates */
cx cas_trap(cx f, int sym, cx a, cx b, int n);        /* trapezium rule, n strips */
cx cas_trap_list(cx ys, cx a, cx b);                  /* NOV0FIX2: on a table's y values {y0, ..., yn} */
cx cas_implicit(cx F, int xs, int ys);                /* dy/dx from F(x,y)=0 */
cx cas_paramdiff(cx x, cx y, int ts);                 /* dy/dx from x(t), y(t) */
cx cas_implicit_at(cx F, cx d, cx at, int xs, int ys, char const **why);   /* NOV3FIX2: dy/dx at a point, x=.., y=0 */
cx cas_paramdiff_at(cx x, cx y, cx at, int ts, char const **why);           /* NOV3FIX2: at T=.., y=0, a point */
int cas_always(cx l, cx r, int sym);        /* l = r for: 0 not every sym, 1 every one, 2 every one tried (no proof), 3 a whole range of them, not all */
int cas_verify(cx l, cx r, int sym, double *where);   /* 1 identity, 2 equal where tried, 0 not */
cx cas_limit(cx f, int sym, cx a);                    /* limit at a finite a (substitution, L'Hopital) */
cx cas_inverse_on(cx f, int sym, cx a, cx b, int open);     /* EDXALG: on f's domain a..b */
cx cas_inverse(cx f, int sym);                        /* the inverse function, in sym (PFIX2: with its domain; many-to-one: restricted) */
cx cas_compose(cx g, cx f, int sym);                  /* PFIX2: g(f(x)), its domain and range in the Working */
extern char const *cas_range_why;                     /* PFIX2: why fnrange found no range */
extern int cas_range_first;                           /* PFIX2: the first Working line of the range's summary, or -1 */
extern cx cas_draw_fn, cas_draw_lo, cas_draw_hi;      /* PFIX2: inverse / compose: the function to graph and its domain (0: no end) */
cx cas_trigexpand(cx f);
cx cas_vtri(cx a, cx b, cx c);                          /* triangle from position vectors: area, sides, verdict */
cx cas_linmodel(int kind, cx p, cx q);
cx cas_linmodel_mc(int kind, cx m, cx c);              /* WK1: from the log line's gradient and intercept */
/* WK1 (cas_wk1.c): cosrule, cosangle, triarea, trigexact, quadtp, gradpt, vmag, vratio, vpar, vpgram, cexample,
   nproof by number; their mark-scheme lines in the Working. word: a result in words (nproof), else "" */
cx cas_wk1(int which, cx a, cx const *e, int ne, char *word, int size);
extern char const *const cas_wk1_usage[12];
/* cas_linmodel: 1: y=ax^n, 2: y=ab^x through two points */
cx cas_leastn(cx p, cx t);                              /* least n: P(at least one in n) > t */
cx cas_rth(cx r, cx n, cx p);                           /* P(r-th success on trial n) */
cx cas_circle(cx eq);                                   /* circle in X, Y: {centre, radius} */
cx cas_circle3(cx p, cx q, cx r);                      /* circle through 3 points: equation in X, Y */
/* EDXALG: g = A f(bx+c) + D with f named (F(x) typed: acosh( here, a function nothing simplifies): its moves, and
   (p, q)'s image; which k give g(x) = k two (0), one (1), no (2), some (3) roots; the next range's open ends */
int cas_transf_name(cx g, int sym, cx p, cx q, cx *image);
cx cas_crossings(cx g, int sym, cx a, cx b, int how, int K);
cx cas_subst_expr(cx a, cx from, cx to);
extern bool cas_chain;                                  /* the parser takes 0<=x<4 (a domain field) */
extern int cas_range_open;
extern bool (*cas_gcse)(void);                          /* ... GCSE */
extern bool (*cas_edx)(void);                           /* settings.c: the board is Edexcel (NULL: AQA) */
int cas_transf(cx f, cx g, int sym);                    /* names the transformation f -> g (Working has the details) */
cx cas_fixedpt(cx g, int sym, cx x0, int n, int first);           /* x(n+1)=g(x(n)): values; convergence in the Working */
cx cas_zsolve(cx eq);                                   /* equation in Z (z) and W (z*): z = x + iy */
cx cas_pcart(cx x, cx y, int t);                       /* parametric to cartesian in X, Y */
extern cx cas_pcart_lo, cas_pcart_hi;
extern cx cas_pcart_u, cas_pcart_w;                    /* PFIX4: the root taken, u = w (4T+1 = sqrt(X)/2), or 0 */
extern int cas_pcart_sign;                             /* PFIX4: 1 positive for the range, -1 negative, 0 both, 2 no range */                  /* PFIX4: the T range for cas_pcart (0: none): it decides a square root's sign */
cx cas_parea(cx x, cx y, int t, cx t1, cx t2);         /* area: integral of y dx/dt */
cx cas_vangle(cx u, cx v);                              /* angle between vectors (degrees), cos in the Working */
extern double cas_vangle_other;                         /* EDXFIX2: 180 minus it, for the note; 0: none */
extern bool cas_vangle_corner;                          /* EDXFIX2: u and v leave the same corner (AB, AC): the angle asked, no other one to tell of */
cx cas_vmeet(cx a1, cx d1, cx a2, cx d2, int *kind);   /* lines: point (kind 0), parallel 1, skew 2 */
cx cas_vplane(cx p, cx q, cx r);                       /* plane through 3 points: n.r = d */
cx cas_vdist(cx p, cx a, cx d);                        /* point to line a + t d */
cx cas_mdet(cx m);                                      /* det of {{..},{..}} with letters; singular values in the Working */
cx cas_minv(cx m);                                      /* inverse with letters (2x2, 3x3) */
extern bool cas_dt_outside;                             /* ... gave no answer: a probability outside 0 to 1 */
cx cas_dtable(cx xs, cx ps);                            /* discrete table (one letter): k, E(X), Var(X); two: the equations */
extern double cas_dt_from, cas_dt_to;   /* G7: and P(From<=X<=To) after k (NAN: no end that way); the Discrete (Table) form sets them */
extern int cas_dt_strict;              /* ... bit 0: From<X, bit 1: X<To */
extern int cas_dt_step, cas_dt_sum;    /* ... its Working lines the Result shows: X<5 as X<=4, the probabilities added (-1: none) */
cx cas_cpdf(cx f, int sym, cx a, cx b);                /* continuous pdf on [a,b]: k, E, Var, median */
bool cas_many_to_one(cx f, int sym, cx a, cx b);        /* EDXFIX9: it has no inverse on [a, b] */
cx cas_fnrange(cx f, int sym, cx a, cx b);             /* least <= f(x) <= greatest on [a, b]; 0 if not continuous */
cx cas_firstp(cx f, int sym);
/* NOV2FIX3: Equation > Lines and Points (cas_lines.c). p: Point A, B ((x,y) lists or 0); l: Line 1, 2 (equations in x
   and Y, or 0). The answers in out (lab and v; v 0: lab is a line of words; work >= 0: the Working line to show
   as the value), the method lines in the Working. -1: cas_lines_why says why, *bad the field (0-3) */
typedef struct { char lab[48]; cx v; int work; } cas_ans_t;
int cas_lines(cx const *p, cx const *l, cas_ans_t *out, int max, int *bad);
extern char const *cas_lines_why;                           /* first principles, h as H */
int cas_factorthm(cx p, int sym, cx a, cx *rem);         /* 1 factor, 0 not (*rem = p(a)); EDXALG: 2 f(a)=0 solved for a letter (*rem) */
int cas_induct(cx term, int r, cx formula, int n);      /* sum to n by induction: 1, 0 step fails, -1 base fails */
cx cas_solve_more(cx eq, int sym);                      /* cas_solve + logs/roots routes, roots checked (Working) */
/* V101WORK (cas_eqw.c): logs, exponentials, hidden quadratics, modulus, fractions, nCr as the mark scheme works
   them (Working lines, each root checked, rejected roots named); 0 (no lines left) when it is none of these.
   typed: the line as typed (its log bases), or 0 */
cx cas_eqwork(cx eq, int sym, char const *typed);
extern bool cas_eqw_logs, cas_eqw_noreal;                                /* its lines show logs (as log_b) */
cx cas_log_tidy(cx e, int sym);                        /* a + b ln(u), a and b cancelled down (V110FMPURE) */
cx cas_statpts(cx f, int sym);                          /* stationary points {x, y}, nature + intervals in the Working */
extern bool (*cas_float_text)(double v, char *out, int size);
struct expr;
void cas_big_x(struct expr *e);
cx cas_exp_collect(cx r);
cx cas_inflect(cx f, int sym, bool said);                          /* points of inflection {x, y}, convex and concave in the Working (said: d2y/dx2 is there already); 0 nothing to say */
cx cas_statpts_implicit(cx eq, int xs, int ys);         /* PFIX4: F(x, Y) = G(x, Y): dy/dx = 0, put into the curve, the points; nature by d2y/dx2 */
cx cas_subst_raw(cx a, int sym, cx with);               /* PFIX4: sym replaced, nothing simplified (the line before tidying) */
cx cas_poly_line(cx P, int sym);                        /* PFIX4: P = 0 as written: x^4 = 64 (two terms), else a positive lead */
int64_t cas_surd_whole(cx v);                           /* PFIX4: v = k sqrt(m), |k| > 1: k^2 m (2 sqrt 2: 8), else 0 */
cx cas_top(cx a);
int cas_tangent_lines(cx m, cx px, cx py, cx *out);     /* PFIX4: tangent, normal at (px, py), gradient m (0: upright): out[0..3], the count */                                       /* PFIX4: the top of a as one fraction, expanded */
extern char cas_shown_if[24];                          /* ... 3: shown when a letter has a sign: "Shown if x<0" */
cx cas_target_letters(cx f, cx target, int sym);         /* EDXALG: the target's own constants found: {A=4, B=-7}, or 0 */
int cas_showthat(cx l, cx r, int sym, double *where);   /* lines from l to r: 1 shown, 2 only numerically, 0 not equal, -1 cannot */                              /* compound and multiple angles written out */
int cas_prove_ineq(cx l, cx cond, char const **why);     /* V110MATHS1: by contradiction; 1: shown */
cx cas_rationalise(cx f);
extern char cas_statpts_kind[8];
extern bool cas_statpts_flat;           /* CRITCALCFIX: y = a number: a horizontal line */
cx cas_unit_value(cx a);                /* a number with sin, cos, tan or an inverse in it as a decimal when the setting isn't Radian (calculus is) */
extern bool cas_work_radians;           /* the Working's values that way too */
/* CRITCALCFIX: Calculate's Working writes a letter as the line shows it (Lowercase Letters: y). cas_work_lower: asked for;
   cas_row_lower: a row is being written; cas_letter: the letter for a line's text */
extern bool cas_work_lower, cas_row_lower;
extern bool cas_work_consts;            /* A and B are a differential equation's constants: capital (acos x is not A cos x) */
char cas_letter(int s);
extern bool cas_simult_steps;           /* simult(): the elimination line by line */
extern bool cas_show_logb;            /* PFIX4: ln a / ln b (b whole) shown as log_b a (logcombine / simplify on typed logs) */
extern int cas_log_groups;
extern bool cas_show_lower;           /* UX4: letters A-Z (not X, R) shown lowercase (the Formula Solver's results) */      /* UX4: cas_statpts' points: 'M' max, 'm' min, 'i' inflection, '?' */
cx cas_tidy_surd(cx v);                               /* UX4: 15(1+sqrt(2))/32, not -30sqrt(2)/(-128+64sqrt(2)) */                             /* a surd bottom made rational */
extern bool cas_log_one;                /* logcombine(: ln(49/36) as it is, not 2ln(7/6) */
cx cas_logcombine(cx f);                              /* one logarithm */
int cas_signchange(cx f, int sym, cx a, cx b, double *fa, double *fb, bool *jump);
int cas_signchange_in(cx f, int sym, cx *a, cx *b, double *fa, double *fb, bool *jump);   /* V110MATHS1: an end where f has no value moved in */
cx cas_cis(cx term, int k, cx lo, cx hi, int binom);    /* C+iS: sum of w cos/sin(k theta), k = lo..hi (S_INF: to infinity); binom: with C(n,k) */
cx cas_rootmap(cx p, int sym, int kind, cx k);         /* HOMES2: the equation in w for p's roots made k.a (1), a+k (2), 1/a (3), a^2 (4) */
extern bool cas_show_paren;                            /* HOMES2: cas_show writes a list as (1, 2, 3) */
cx cas_rootpat(cx p, int sym, cx pat, cx cond);         /* roots in a pattern {A,1/A,B}: Vieta, the roots and the letters; cond (A>0) or 0 */
cx cas_seriesx(cx f, int sym, int n, cx at);            /* series from known results + validity; at: a value of x, or a surd to estimate (0: none) */
cx cas_pf_letters(cx eq, int sym);                      /* NOV1FIX2: A, B (C) of a partial-fraction identity: a list A=.., B=.., or 0 */
cx cas_binterm(cx f, int sym, cx w);                    /* the term in x^w of (ax^m+bx^k)^n */
/* a Y'' + b Y' + c Y = f with letters in a, b, c; conditions L=.. (limit as x grows; bare L: finite), Y=.., D=.. (Y(0), Y'(0)) */
cx cas_dsolvex(cx a, cx b, cx c, cx f, int xs, int Ys, cx const *cond, int nc);
cx cas_dsolvesys(cx p, cx q, cx r, cx s, cx x0, cx y0); /* x' = px + qy, y' = rx + sy in T: {x = .., y = ..}; x0, y0 (or 0): x(0), y(0) */
/* K2 (PG14, PG10): intsub, intparts, intform, meanval, rmsval, deprop, detank, deforce, derates by number; e: the arguments;
   *indefinite: the result wants + C. cas_k2_usage: the argument list of each */
cx cas_k2(int which, cx const *e, int n, bool *indefinite);
extern char const *const cas_k2_usage[9];
extern char const *cas_k2_why;       /* what was wrong, in words, or 0: the argument list */
cx cas_de_take(cx a, int *dep, int *ind);               /* dsolve(Ans) after a formed equation: f(x, Y), or 0 */
cx cas_de_back(cx r, int dep, int ind);                 /* its solution in the equation's own letters */

/* Working (K3): method lines the engines log as they go, a Casio-coded label
   and an expression (or 0). cas_line turns them into rows for the viewer. */
#define CAS_WORK_MAX 48
#define CAS_WORK_REFS 12
#define CAS_CONT "\x07"                 /* V200BINOM: as a label: the text goes on in the row before */
/* UX4: a Working line written as taught. txt is Casio text with marks: \x01 a fraction (numerator next),
   \x02 to its denominator, \x03 out of a fraction, power or root, \x04 a power (its exponent next),
   \x05 a square root, \x06 k the value ref[k] (bracketed where it must be) */
void cas_work_text(char const *label, char const *txt, cx const *ref, int nref);
void cas_work_limits(cx F, int s, cx lo, cx hi);    /* NOV0FIX3: F(b)-F(a)=(F at b)-(F at a), the limits put in */
char const *cas_work_txt(int i);
void cas_work_row_text(int i, char *out, int size);        /* the line as one row of Casio text (tests) */
cx cas_work_ref(int i, int k);
extern int cas_nwork;
static inline void cas_work_reset(void) { cas_nwork = 0; }
void cas_work(char const *label, cx a);
int cas_work_n(void);
void cas_work_trim(int n);              /* forget the lines after the first n */
void cas_work_drop(int at, int n);
int cas_ratio_tan(cx a, cx *u, double *bad, int max);      /* EDXFIX2: (1-cos 2u+sin 2u)/(1+cos 2u+sin 2u) is tan u */
cx cas_root_cancel(cx r, int s);               /* EDXFIX2: a bracket in root x cancelled top and bottom */
char const *cas_work_label(int i);
cx cas_work_expr(int i);
extern struct expr **cas_work_rows;    /* set by cas_line on success: the rows (caller frees) */
extern int cas_work_nrows;
void cas_render_work(void);           /* the logged lines into cas_work_rows (cas_cmd.c) */

/* Display: the tree as Casio's natural display (cas_show.c) */
struct expr;
void cas_show(cx a, struct expr *out);
void cas_work_row_expr(int i, struct expr *out);   /* NOV0FIX3: a taught row (cas_work_text) as maths, no label */

/* A Calculate line that is a symbolic command (expand(, diff(, ...): run it
   and write the result. Returns false if the line is not one (then the
   evaluator takes it). *code is EV_OK or the evaluator's error code. */
bool cas_line(char const *ascii, struct expr *out, int *code);
#define CAS_REL_POWER "= can't be inside a power"
bool cas_is_command(char const *ascii);      /* NOV1FIX3 */
bool cas_line_run(char const *ascii, struct expr *out, int *code);       /* (cas_line's, in the part) */
/* V200CORE: outside a part, before any other call of this file's (cas_core.c): opens the symbolic maths, then cas_init. false: not
   installed or no memory, and nothing said */
bool cas_here(void);
/* V101INDEX: Answer Form Index: letters under a fraction bar shown as negative indices (x⁻², (x+1)(x-1)⁻²);
   cas_show_index forces it for one call, cas_index_on (set by settings.c) says whether the setting is on */
extern bool cas_show_index;
extern bool (*cas_index_on)(void);
extern bool cas_show_recip;                  /* V1TRIG: sin, cos powers shown as sec, cosec, tan, cot (1/cos²x is sec(x)²) */
extern bool cas_show_kfirst;                 /* NOV1FIX3: the next sum shown has its constant first */
bool cas_expr_decimal(struct expr const *in, struct expr *out);   /* UX4: FORMAT: any symbolic answer's numbers as decimals */
bool cas_line_decimal(struct expr *out);
/* TPL1: the last cas_line answer as a tree (0: a word such as No Solution; valid until cas_reset);
   cas_keep_ans: cas_line leaves Ans as it is (the Equation app's extra types) */
extern cx cas_last;
extern bool cas_keep_ans;
cx cas_to_decimal(cx a);                 /* its numbers as decimals (FORMAT) */        /* UX3: the last symbolic answer with its numbers as decimals (SHIFT EXE) */
/* set by cas_line: ev_reason says what a command's arguments must be, and is shown whatever Settings > Error Reasons says */
extern bool cas_reason_show;

/* Ans: a symbolic answer is kept (as bytes) until the next answer.
   cas_set_ans(0) = Ans is the evaluator's number again, which the parser gets
   from cas_number_ans (set by cas_cmd.c). */
void cas_set_ans(cx a);
bool cas_stopped(void);         /* V200STOP: AC: give up now (cas.c) */
void cas_ans_keep(void);        /* (cas_core.c, as Ans itself: a plain sum asks them) */
void cas_ans_back(void);
extern uint8_t cas_ans_buf[4096];
extern int cas_ans_len;
static inline void cas_ans_number(void) { cas_ans_len = -1; }           /* cas_set_ans(0) without the part */
static inline bool cas_ans_symbolic(void) { return cas_ans_len != -1; }
extern cx (*cas_number_ans)(void);
