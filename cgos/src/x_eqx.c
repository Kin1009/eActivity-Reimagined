/* CG100+ (TPL1): extra types in the Equation app's Type list (CG100+ extras
   only), below Casio's Simultaneous / Polynomial / Solver:

     Trig Solve               Eq:, From=, To= (in the angle unit)
     Simultaneous (Curves)    Eq1: to Eq6: (equations of any kind, every solution)
     Circle                   Through 3 Points (x1..y3) / From its Equation
     Numerical Methods        Sign Change, Newton-Raphson, Fixed-Point
                              Iteration, Trapezium Rule

   Each is a Setup screen of labelled fields in the Formula Solver's look
   (blue title, black lit row, Execute, Setup / Result tabs), then a Result
   tab of labelled rows. FORMAT turns the results exact or decimal; TOOLS has
   Input Descriptions (Setup, as Distribution's) and Show Working (Result).
   The maths is the Calculate commands' own (cas_line on trigsolve( etc.),
   so the answers, the roots rejected where the equation is undefined and the
   Working are the same as there; Calculate's Ans is not changed.
   HOMES3: Differential Equation (First Order, Second Order, Two Equations,
   TOOLS > Form a DE, Solve It), Distribution's Discrete (Table) and
   Continuous pdf, Binomial / Geometric > TOOLS > Least n, r-th Success. */

#include "gcse_on.h"
#include "os.h"
#include "theme.h"
#include "osfont.h"
#include "math2d.h"
#include "eval.h"
#include "letters.h"
#include "cas.h"
#include "equation.h"
#include "eqapp.h"
#include "undo.h"
#include "settings.h"
#include "board.h"
#include "subject.h"
#include "x_eqx.h"
#include "logos.h"
#include "x_solve.h"
#include "vars.h"
#include "matrix.h"
#include "gt.h"
#include "catalog.h"
#include "printed.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

extern bopti_image_t img_eq_execute;
bool keypad_type(cursor_t *c, int k);
void working_view(expr_t const *q, expr_t *const *work, int nwork);     /* calc.c */
#include "working.h"
#include "homesearch.h"
#include "numfmt.h"
#include "coldstr.h"
#include "cs.h"              /* dm_run */
#include "parts.h"
#include "notes.h"
#include <stddef.h>
#include "txtadd.h"
extern char working_title[48];

#define VALUE_Y 48
#define WINDOW 144                      /* six 24-row lines */
#define DEG "\x9c"
#define PI "\xe6\x4f"
#define THETA "\xe6\x47"
#define SQ "\xe5\xc2"
#define S0 "\xe7" "0"         /* PFIX3 */
#define S1 "\xe5\xd1"
#define S2 "\xe5\xd2"
#define S3 "\xe5\xd3"
#define MAXF 20      /* (18: Edexcel's Forces as Vectors) */
#define MAXR 72                       /* 10 solutions of 6 letters and their titles (NOV2FIX3: Lines and Points: answers and their lines) */
#define AL "\xe6\x40"                  /* alpha, beta, gamma, delta */
#define BE "\xe6\x41"
#define GA "\xe6\x42"
#define DE "\xe6\x43"

enum { F_EQ, F_EXPR, F_TEXPR /* in t: the x,THETA,T key types T, as in Graph&Table's parametric rows */, F_NUM, F_ANGLE, F_WHOLE,
       F_HEAD,                  /* HOMES2: a heading over the rows after it (a point, a vector): not a field */
       F_GIVEN,                 /* HOMES2: what was typed elsewhere (the Polynomial editor's f(x)): shown, not edited */
       F_CHOICE };              /* HOMES3: one of the options in tag ('|' between them), picked from a list */
enum { D_NONE, D_FROM, D_TO, D_STEPS, D_STRIPS, D_TERMS, D_POWER, D_ONE, D_ALLX, D_ORDS, D_G98 /* V1SOLVE: g */ };       /* its value while it is empty */

typedef struct {
    char const *name;           /* Casio codes, as shown */
    uint8_t kind, def, optional;
    char const *desc;           /* Input Descriptions: one or two lines ('\n'); NULL: none */
    char const *tag;            /* F_HEAD: the point's or vector's letter, for the Working's first row */
} field_t;

typedef struct {
    char const *menu, *title;
    uint8_t nf;
    field_t const *f;           /* V110SLIDER: its own size (a field_t f[MAXF] in every form was 25 KB, mostly empty) */
} form_t;

enum { X_TRIG, X_SIMULT, X_CIRCLE3, X_CIRCLE, X_SIGN, X_NEWTON, X_FIXED, X_TRAP,
       /* HOMES2: Calculate > Vector tab > TOOLS > Lines & Planes */
       X_VANGLE, X_VMEET, X_VPLANE, X_VDIST, X_VTRI,
       X_VMAG, X_VAB, X_VDIV, X_VPAR, X_VPGRAM,          /* WK1: the AS vector questions, with their Working */
       /* HOMES2: Equation > Polynomial > TOOLS (the editor's coefficients) */
       X_DIVA, X_DIVL, X_DIVQ, X_FACTOR, X_RPK, X_RPPLUS, X_RPINV, X_RPSQ,
       /* HOMES2: Calculate > Matrix > TOOLS > With Letters (the result only) */
       X_MDET, X_MINV,
       /* HOMES3: Equation > Differential Equation, and TOOLS > Form a DE */
       X_DE1, X_DE2, X_DESYS, X_DE1F, X_FPROP, X_FTANK, X_FFORCE, X_FRATES,
       /* HOMES3: Distribution's extra types, and Binomial / Geometric > TOOLS */
       X_DTABLE, X_CPDF, X_LEASTN, X_RTH,
       /* HOMES4: Calculate > TOOLS: Integration Methods, Expansions, R Form, Show That */
       X_ISUB, X_IPARTS, X_IFORM, X_IMEAN, X_IRMS, X_BINOM, X_BTERM, X_MACL, X_SMALL, X_KNOWN, X_RFORM, X_SHOW, X_VERIFY,
       /* HOMES4: Calculate (a+bi) > TOOLS > Complex Series; Recursion, Statistics and Graph&Table TOOLS */
       X_CIS, X_CISBIN, X_SUMS, X_INDUCT, X_LINMOD, X_TRANSF, X_RANGE, X_PCART, X_PAREA, X_PDIFF,
       /* PFIX2: Graph&Table > Function tab > TOOLS: Inverse, Composite */
       X_INVERSE, X_COMPOSE,
       /* NOV2FIX3: Equation > Lines and Points */
       X_LINES,
       /* NOV3FIX3: Equation > Area */
       X_AREA,
       /* V1SOLVE: Solve a Question (its form is sforms[solve_t]) */
       X_SOLVE,
       X_COUNT };

/* a point or vector: a heading, then x=, y=, z= (z empty: 2D) */
#define VEC(head, tag, d1) { head, F_HEAD, D_NONE, 0, d1, tag }, { "x=", F_NUM, D_NONE, 0, NULL, NULL }, \
    { "y=", F_NUM, D_NONE, 0, NULL, NULL }, { "z=", F_NUM, D_NONE, 1, NULL, NULL }
/* HOMES4: limits for an integral, both or neither */
#define LIMITS { "Limits (empty: none)", F_HEAD, D_NONE, 0, NULL, NULL }, \
    { "From=", F_NUM, D_NONE, 1, "From, To: the limits, in x\n(both empty: no limits, +c)", NULL }, \
    { "To=", F_NUM, D_NONE, 1, NULL, NULL }
#define PXY { "x=", F_TEXPR, D_NONE, 0, "x, y: in T, as on the\nFunction tab", NULL }, \
    { "y=", F_TEXPR, D_NONE, 0, NULL, NULL }
#define FX { "f(x)=", F_GIVEN, D_NONE, 0, "f(x): the polynomial typed in\nthe Polynomial editor", NULL }

#pragma GCC diagnostic push   /* V110SLIDER: rows leave tag out (NULL), as they did in f[MAXF] */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
static form_t const forms[X_COUNT] = {
    /* NOV2FIX3: coordinate geometry, fields as the question names them; any may be empty */
    [X_LINES] = { "Lines and Points", "Lines and Points", 4, (field_t const[]){
        { "Point A=", F_EXPR, D_NONE, 1, "Point A: typed (x,y),\ne.g. (-6,15)" },
        { "Point B=", F_EXPR, D_NONE, 1, "Point B: a second point\n(empty: none)" },
        { "Line 1=", F_EQ, D_NONE, 1, "Line 1: typed as printed,\ne.g. 5x+3y=15 (y: ALPHA -)" },
        { "Line 2=", F_EQ, D_NONE, 1, "Line 2: a second line\n(empty: none)" } } },
    /* NOV3FIX3: the region between a curve and a line (AQA 7357/1 Jun21 Q10b, Jun22 Q14b), rows in the
       question's words; Line y= is a row only when Line: is y= (aform) */
    [X_AREA] = { "Area", "Area", 5, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: as printed, e.g. tan" SQ "x\n(TAN x" SQ ")" },
        { "From=", F_NUM, D_NONE, 0, "From, To: the x values at the\nends of the region" },
        { "To=", F_NUM, D_NONE, 0, NULL },
        { "Line:", F_CHOICE, D_NONE, 0, "Line: the region's other edge;\nThrough curve: the horizontal\nline meeting it at From and To", "x-axis|y=|Through curve at From and To" },
        { "Line y=", F_EXPR, D_NONE, 1, "Line y=: the line typed,\ne.g. 2x+1" } } },
    [X_TRIG] = { "Trig Solve", "Trig Solve", 3, (field_t const[]){
        { "Eq:", F_EQ, D_NONE, 0, "Eq: the equation, in x or " THETA ",\ne.g. sin 2x=cos x" },
        { "From=", F_ANGLE, D_FROM, 0, "From: where the range starts" },
        { "To=", F_ANGLE, D_TO, 0, "To: where the range ends\n(" DEG " in Degree, rad in Radian)" } } },
    [X_SIMULT] = { "Simultaneous (Curves)", "Simultaneous Curves", ANY_MAX, (field_t const[]){
        { "Eq1:", F_EQ, D_NONE, 0, "Eq1: an equation in x and Y,\ne.g. Y=2x+1" },
        { "Eq2:", F_EQ, D_NONE, 0, "Eq2: the other one,\ne.g. x" SQ "+Y" SQ "=25" },
        { "Eq3:", F_EQ, D_NONE, 1, "Eq3 to Eq6: for more letters\n(Z, T, U, V), else leave empty" },
        { "Eq4:", F_EQ, D_NONE, 1, NULL }, { "Eq5:", F_EQ, D_NONE, 1, NULL }, { "Eq6:", F_EQ, D_NONE, 1, NULL } } },
    [X_CIRCLE3] = { "Through 3 Points", "Circle: 3 Points", 6, (field_t const[]){
        { "x" S1 "=", F_NUM, D_NONE, 0, "x" S1 ", y" S1 ": the first point" },
        { "y" S1 "=", F_NUM, D_NONE, 0, NULL },
        { "x" S2 "=", F_NUM, D_NONE, 0, "x" S2 ", y" S2 ": the second point" },
        { "y" S2 "=", F_NUM, D_NONE, 0, NULL },
        { "x" S3 "=", F_NUM, D_NONE, 0, "x" S3 ", y" S3 ": the third point" },
        { "y" S3 "=", F_NUM, D_NONE, 0, NULL } } },
    [X_CIRCLE] = { "From its Equation", "Circle: Equation", 1, (field_t const[]){
        { "Eq:", F_EQ, D_NONE, 0, "Eq: the circle, in x and Y,\ne.g. x" SQ "+Y" SQ "-6x+4Y-12=0" } } },
    [X_SIGN] = { "Sign Change", "Sign Change", 3, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): a root is where f(x)=0,\ne.g. x" "\xe5\xc3" "-2x-5" },
        { "a=", F_NUM, D_NONE, 0, "a: one end of the interval" },
        { "b=", F_NUM, D_NONE, 0, "b: the other end" } } },
    /* PFIX3: Start as x0 or x1, as the question names the first value (AQA 7357/1 Jun25 Q15c starts at x0:
       its x3 is the third new value); the start's row and the Result rows are named from it.
       NOV1FIX2: Start as comes right after f(x), and EXE opens its list, so the start's row is named before the
       value is typed (AQA 7357/1 Jun23 Q13c: x0=0, find x3; the row "x1=" gave x3=0.7504, a wrong answer) */
    [X_NEWTON] = { "Newton-Raphson", "Newton-Raphson", 4, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): solves f(x)=0,\ne.g. x" "\xe5\xc3" "-2x-5" },
        { "Start as:", F_CHOICE, D_NONE, 0, "Start as: what the question\ncalls the first value, x" S0 " or x" S1, "x" S0 "|x" S1 },
        { "x" S0 "=", F_NUM, D_NONE, 0, "The first value (named as\nStart as says)" },
        { "Steps=", F_WHOLE, D_STEPS, 0, "Steps: how many new values\nafter the first, 1 to 20" } } },
    [X_FIXED] = { "Fixed-Point Iteration", "Fixed-Point", 4, (field_t const[]){
        { "g(x)=", F_EXPR, D_NONE, 0, "g(x): the equation as x=g(x),\ne.g. the cube root of (2x+5)" },
        { "Start as:", F_CHOICE, D_NONE, 0, "Start as: what the question\ncalls the first value, x" S0 " or x" S1, "x" S0 "|x" S1 },
        { "x" S0 "=", F_NUM, D_NONE, 0, "The first value (named as\nStart as says)" },
        { "Steps=", F_WHOLE, D_STEPS, 0, "Steps: how many new values\nafter the first, 1 to 20" } } },
    /* NOV0FIX2: or the table's y values in place of f(x) (AQA 7357/1 Jun24 Q16); From, To as the question says */
    /* NOV2FIX1: Ordinates (AQA's word: "with 5 ordinates") and Strips, each kept one more / one fewer than the other */
    [X_TRAP] = { "Trapezium Rule", "Trapezium Rule", 6, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the curve y=f(x)\n(empty: the y values below)" },
        { "y values=", F_EXPR, D_NONE, 1, "y values: a table's y row,\ne.g. -3,-2.943,-2.752,0" },
        { "From=", F_NUM, D_NONE, 0, "From: the first x (lower limit)" },
        { "To=", F_NUM, D_NONE, 0, "To: the last x (upper limit)" },
        { "Ordinates=", F_WHOLE, D_ORDS, 0, "Ordinates: how many x values\n(y values), 2 to 51" },
        { "Strips=", F_WHOLE, D_STRIPS, 0, "Strips: how many strips (n),\none fewer than the ordinates" } } },
    [X_VANGLE] = { "Angle Between Vectors", "Angle Between Vectors", 8, (field_t const[]){
        VEC("Vector a", "a", "a: the first vector, its x, y, z\n(z empty: a 2D vector)"),
        VEC("Vector b", "b", "b: the second vector\nVARIABLE: a vector stored in\nthe Vector tab") } },
    [X_VMEET] = { "Lines Meet?", "Lines Meet?", 16, (field_t const[]){
        VEC("Line 1: point a", "a", "Line 1 is r=a+" "\xe6\x4a" "b:\na: a point on it"),
        VEC("Line 1: direction b", "b", "b: its direction"),
        VEC("Line 2: point c", "c", "Line 2 is r=c+" "\xe6\x4b" "d:\nc: a point on it"),
        VEC("Line 2: direction d", "d", "d: its direction\nVARIABLE: a vector stored in\nthe Vector tab") } },
    [X_VPLANE] = { "Plane Through 3 Points", "Plane: 3 Points", 12, (field_t const[]){
        VEC("Point P", "P", "P, Q, R: three points on the\nplane, each x, y, z\n(z empty: 0)"),
        VEC("Point Q", "Q", NULL),
        VEC("Point R", "R", "VARIABLE: a vector stored in\nthe Vector tab") } },
    [X_VDIST] = { "Point to Line Distance", "Distance to a Line", 12, (field_t const[]){
        VEC("Point P", "P", "P: the point, its x, y, z\n(z empty: in 2D)"),
        VEC("Line: point A", "A", "The line is r=a+" "\xe6\x4a" "d:\nA: a point on it"),
        VEC("Line: direction d", "d", "d: its direction\nVARIABLE: a vector stored in\nthe Vector tab") } },
    [X_VTRI] = { "Triangle From Vectors", "Triangle From Vectors", 12, (field_t const[]){
        VEC("Point A", "A", "A, B, C: the corners, each\nx, y, z (z empty: in 2D)"),
        VEC("Point B", "B", NULL),
        VEC("Point C", "C", "VARIABLE: a vector stored in\nthe Vector tab") } },
    /* WK1 */
    [X_VMAG] = { "Magnitude, Unit Vector", "Magnitude, Unit Vector", 5, (field_t const[]){
        VEC("Vector a", "a", "a: the vector, its x, y, z\n(z empty: a 2D vector)"),
        { "Length=", F_NUM, D_NONE, 1, "Length: empty for |a| and the\nunit vector; a number for the\nvector that long along a", NULL } } },
    [X_VAB] = { "Distance AB", "Distance AB", 8, (field_t const[]){
        VEC("Point A", "A", "A, B: the two points, each\nx, y, z (z empty: in 2D)"),
        VEC("Point B", "B", "VARIABLE: a vector stored in\nthe Vector tab") } },
    [X_VDIV] = { "Divide AB in m:n", "Divide AB in m:n", 10, (field_t const[]){
        VEC("Point A", "A", "A, B: the ends of the line,\neach x, y, z (z empty: in 2D)"),
        VEC("Point B", "B", NULL),
        { "m=", F_NUM, D_NONE, 0, "m, n: P divides AB with\nAP:PB = m:n", NULL },
        { "n=", F_NUM, D_NONE, 0, NULL, NULL } } },
    [X_VPAR] = { "Parallel Vectors: Find k", "Parallel: Find k", 8, (field_t const[]){
        VEC("Vector u (with a letter)", "u", "u: its parts with a letter,\ne.g. x=2, y=K (ALPHA K)"),
        VEC("Vector v", "v", "v: the vector u is parallel to") } },
    [X_VPGRAM] = { "Parallelogram: 4th Corner", "Parallelogram ABCD", 12, (field_t const[]){
        VEC("Point A", "A", "A, B, C: three corners of\nABCD, in order (z empty: 2D)"),
        VEC("Point B", "B", NULL),
        VEC("Point C", "C", "D is found") } },
    [X_DIVA] = { "By x-a", "Divide by (x-a)", 2, (field_t const[]){ FX,
        { "a=", F_NUM, D_NONE, 0, "a: divides by (x-a), e.g. 2\nfor (x-2), -3 for (x+3)", NULL } } },
    [X_DIVL] = { "By px+q", "Divide by (px+q)", 3, (field_t const[]){ FX,
        { "p=", F_NUM, D_NONE, 0, "p, q: divides by (px+q),\ne.g. p=2, q=-1 for (2x-1)", NULL },
        { "q=", F_NUM, D_NONE, 0, NULL, NULL } } },
    [X_DIVQ] = { "By px" SQ "+qx+r", "Divide by (px" SQ "+qx+r)", 4, (field_t const[]){ FX,
        { "p=", F_NUM, D_NONE, 0, "p, q, r: divides by px" SQ "+qx+r,\ne.g. p=1, q=0, r=-1 for x" SQ "-1", NULL },
        { "q=", F_NUM, D_NONE, 0, NULL, NULL },
        { "r=", F_NUM, D_NONE, 0, NULL, NULL } } },
    [X_FACTOR] = { "Factor Theorem", "Factor Theorem", 2, (field_t const[]){ FX,
        { "a=", F_NUM, D_NONE, 0, "a: is (x-a) a factor? e.g. 2\nfor (x-2), 1/2 for (2x-1)", NULL } } },
    [X_RPK] = { "k" AL, "New Roots k" AL, 2, (field_t const[]){ FX,
        { "k=", F_NUM, D_NONE, 0, "k: each new root is k times\nan old one: k" AL ", k" BE ", ...", NULL } } },
    [X_RPPLUS] = { AL "+k", "New Roots " AL "+k", 2, (field_t const[]){ FX,
        { "k=", F_NUM, D_NONE, 0, "k: each new root is an old\none plus k: " AL "+k, " BE "+k, ...", NULL } } },
    [X_RPINV] = { "1/" AL, "New Roots 1/" AL, 1, (field_t const[]){ FX } },
    [X_RPSQ] = { AL SQ, "New Roots " AL SQ, 1, (field_t const[]){ FX } },
    [X_MDET] = { "Determinant", "Determinant", 0, (field_t const[]){ { 0 } } },
    [X_MINV] = { "Inverse", "Inverse", 0, (field_t const[]){ { 0 } } },
    [X_DE1] = { "First Order", "First Order DE", 4, (field_t const[]){
        { "dy/dx=", F_EXPR, D_NONE, 0, "dy/dx: what it equals, in x\nand Y, e.g. xY or x+Y", NULL },
        { "Starts at (empty: general)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "x=", F_NUM, D_NONE, 1, "x, y: a point the curve goes\nthrough, e.g. x=0, y=2", NULL },
        { "y=", F_NUM, D_NONE, 1, "Both empty: the general\nsolution, with a constant", NULL } } },
    [X_DE2] = { "Second Order", "Second Order DE", 8, (field_t const[]){
        { "ay''+by'+cy=f(x)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "a=", F_NUM, D_NONE, 0, "a: the number in front of y''", NULL },
        { "b=", F_NUM, D_NONE, 0, "b: the number in front of y'", NULL },
        { "c=", F_NUM, D_NONE, 0, "c: the number in front of y", NULL },
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the right-hand side,\ne.g. x or sin x; empty: 0", NULL },
        { "When x=0 (empty: general)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "y=", F_NUM, D_NONE, 1, "y, y': their values at x=0,\nboth or neither", NULL },
        { "y'=", F_NUM, D_NONE, 1, "Both empty: the general\nsolution, with A and B", NULL } } },
    [X_DESYS] = { "Two Equations", "Two Equations", 5, (field_t const[]){
        { "dx/dT=", F_EXPR, D_NONE, 0, "dx/dT: in x and Y, e.g. x+2Y\n(T is the time)", NULL },
        { "dy/dT=", F_EXPR, D_NONE, 0, "dy/dT: in x and Y, e.g. 3x+2Y", NULL },
        { "When T=0 (empty: general)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "x=", F_NUM, D_NONE, 1, "x, y: their values at T=0,\nboth or neither", NULL },
        { "y=", F_NUM, D_NONE, 1, "Both empty: the general\nsolution, with A and B", NULL } } },
    [X_FPROP] = { "Proportional", "DE: Proportional", 7, (field_t const[]){
        { "Amount:", F_EXPR, D_NONE, 0, "Amount: the letter for what\nchanges with time T, e.g. N", NULL },
        { "Rate:", F_CHOICE, D_NONE, 0, "Rate: proportional or\ninversely proportional to ...", "Proportional|Inversely proportional" },
        { "To:", F_EXPR, D_NONE, 0, "To: what the rate is\nproportional to, e.g. N", NULL },
        { "Amount is", F_CHOICE, D_NONE, 0, "Amount is: increasing or\ndecreasing with time", "Increasing|Decreasing" },
        { "To find K (empty: leave K)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Amount=", F_NUM, D_NONE, 1, "Amount, Rate: an amount and\nhow fast it changes then", NULL },
        { "Rate=", F_NUM, D_NONE, 1, "(both empty: K stays a letter)", NULL } } },
    [X_FTANK] = { "Tank", "DE: Tank", 4, (field_t const[]){
        { "Volume at start=", F_EXPR, D_NONE, 0, "Volume at start: the liquid\nin the tank when T=0", NULL },
        { "Flow in=", F_EXPR, D_NONE, 0, "Flow in, Flow out: liquid in\nand out per unit of time T", NULL },
        { "Flow out=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Salt in=", F_EXPR, D_NONE, 0, "Salt in: salt in per unit of\ntime (x: the salt in the tank)", NULL } } },
    [X_FFORCE] = { "Forces F=ma", "DE: Forces F=ma", 3, (field_t const[]){
        { "Mass=", F_EXPR, D_NONE, 0, "Mass: in kg, e.g. 2", NULL },
        { "Forces:", F_EXPR, D_NONE, 0, "Forces: along the motion, added\n(against it: minus), e.g. 10-2V\nV: the velocity, x: the distance", NULL },
        { "Write as", F_CHOICE, D_NONE, 0, "Write as: the acceleration as", "dV/dT|V dV/dx|d" SQ "x/dT" SQ "|d(V" SQ ")/dx" } } },
    [X_FRATES] = { "Linked Rates", "DE: Linked Rates", 4, (field_t const[]){
        { "Formula:", F_EQ, D_NONE, 0, "Formula: one quantity from\nanother, e.g. V=" PI "H" SQ " (letters)", NULL },
        { "Rate known for:", F_EXPR, D_NONE, 0, "Rate known for: the letter\nwhose rate is given, e.g. V", NULL },
        { "Its rate=", F_EXPR, D_NONE, 0, "Its rate: how fast it changes\nwith time T, e.g. 5", NULL },
        { "When:", F_EQ, D_NONE, 1, "When: a value, e.g. H=3\n(empty: in general)", NULL } } },
    [X_DTABLE] = { "Discrete (Table)", "Discrete (Table)", 5, (field_t const[]){
        { "x", F_HEAD, D_NONE, 0, "x: each value X can take", NULL },
        { "P", F_HEAD, D_NONE, 0, "P(X=x): its probability (one\nletter such as K is found)\nTOOLS: fill from two Lists", NULL },
        /* G7: under the table: a probability in the question's own shape, P(1<=N<5) */
        { "Find:", F_CHOICE, D_NONE, 0, "Find: the probability, with <\nwhere the question has <", "P(From\x10X\x10To)|P(From\x10X<To)|P(From<X\x10To)|P(From<X<To)" },
        { "From=", F_NUM, D_NONE, 1, "From, To: its ends (empty: no\nend; both empty: none found)", NULL },
        { "To=", F_NUM, D_NONE, 1, NULL, NULL } } },
    [X_CPDF] = { "Continuous pdf", "Continuous pdf", 3, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): the pdf, e.g. Kx" SQ "\n(a letter such as K is found)", NULL },
        { "From=", F_NUM, D_NONE, 0, "From, To: the interval where\nf(x) is not 0", NULL },
        { "To=", F_NUM, D_NONE, 0, NULL, NULL } } },
    [X_LEASTN] = { "Least n", "Least n", 2, (field_t const[]){
        { "p=", F_NUM, D_NONE, 0, "p: the chance of a success\nin one trial", NULL },
        { "Target=", F_NUM, D_NONE, 0, "Target: P(at least one success)\nmust be more than this, e.g. 0.95", NULL } } },
    [X_RTH] = { "r-th Success", "r-th Success", 3, (field_t const[]){
        { "r=", F_WHOLE, D_NONE, 0, "r: which success, e.g. 3 for\nthe 3rd", NULL },
        { "n=", F_WHOLE, D_NONE, 0, "n: the trial it happens on", NULL },
        { "p=", F_NUM, D_NONE, 0, "p: the chance of a success\nin one trial", NULL } } },
    /* HOMES4: Calculate > TOOLS */
    [X_ISUB] = { "By Substitution", "By Substitution", 5, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what to integrate,\ne.g. 2x(x" SQ "+1)" "\xe5\xc3", NULL },
        { "u=", F_EXPR, D_NONE, 0, "u: the substitution, in x,\ne.g. x" SQ "+1", NULL },
        LIMITS } },
    [X_IPARTS] = { "By Parts", "By Parts", 5, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what to integrate,\ne.g. x sin x or x ln x", NULL },
        { "u=", F_EXPR, D_NONE, 1, "u: the part to differentiate\n(empty: chosen for you)", NULL },
        LIMITS } },
    [X_IFORM] = { "Match a Form", "Match a Form", 4, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what to integrate", NULL },
        { "From=", F_NUM, D_NONE, 0, "From, To: the limits", NULL },
        { "To=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Form:", F_EXPR, D_NONE, 1, "Form: the answer's shape, with\nletters, e.g. K ln A or A+B" "\x86" "2\n(empty: the exact value)", NULL } } },
    [X_IMEAN] = { "Mean Value", "Mean Value", 4, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): the function", NULL },
        { "From=", F_NUM, D_NONE, 0, "From, To: the interval", NULL },
        { "To=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Show it is=", F_NUM, D_NONE, 1, "Show it is: the answer the\nquestion gives (empty: none)", NULL } } },
    [X_IRMS] = { "RMS Value", "RMS Value", 4, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): the function", NULL },
        { "From=", F_NUM, D_NONE, 0, "From, To: the interval", NULL },
        { "To=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Show it is=", F_NUM, D_NONE, 1, "Show it is: the answer the\nquestion gives (empty: none)", NULL } } },
    /* NOV1FIX2: the bracket as printed, any order and letters ((2x-3)^7, (2x+3/x)^6: AQA 7357/1 Jun23 Q1 made the
       novice turn (2x-3)^7 into a+bx), and one term with its coefficient (binterm's job, merged) */
    [X_BINOM] = { "Binomial", "Binomial Expansion", 6, (field_t const[]){
        { "Bracket=", F_EXPR, D_NONE, 0, "Bracket: as printed, with its\npower, e.g. (2x-3)" "\xe5\xc7", NULL },
        { "Terms=", F_WHOLE, D_TERMS, 0, "Terms: how many terms, 1 to 12", NULL },
        { "One term (empty: none)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Power of x=", F_NUM, D_NONE, 1, "Power of x: one term and its\ncoefficient, e.g. 7 for the x" "\xe5\xc7" "\nterm (empty: the expansion)", NULL },
        { "Coefficient=", F_EXPR, D_NONE, 1, "Coefficient: the one the question\ngives, to find the letter in a\nbracket (ALPHA K)", "(given: finds k)" },
        { "In front=", F_EXPR, D_NONE, 1, "In front: a bracket multiplying\nit, e.g. 3+kx (empty: none)", "(empty: none)" } } },
    [X_BTERM] = { "One Term", "One Term", 2, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): a bracket to a power,\ne.g. (2x+1/x)" "\xe5\xc3", NULL },
        { "Power of x=", F_NUM, D_NONE, 0, "Power of x: the term wanted,\ne.g. 2 for the x" SQ " term", NULL } } },
    [X_MACL] = { "Maclaurin", "Maclaurin Series", 2, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): the function,\ne.g. sin 3x or ln(1+x)", NULL },
        { "Up to power=", F_WHOLE, D_POWER, 0, "Up to power: the last power\nof x kept, 1 to 12", NULL } } },
    [X_KNOWN] = { "From Known Results", "From Known Results", 3, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): built from known series,\ne.g. ln(1+2x) or 1/(1-2x)", NULL },
        { "Up to power=", F_WHOLE, D_POWER, 0, "Up to power: the last power\nof x kept, 1 to 8", NULL },
        { "Estimate at x=", F_NUM, D_NONE, 1, "Estimate at x: a small x to put\nin, e.g. 0.02 (empty: none)", NULL } } },
    [X_SMALL] = { "Small Angles", "Small Angles", 1, (field_t const[]){          /* PFIX1 */
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): with sin, cos, tan of kx,\ne.g. (4+sin 5x-3cos 2x)/(1+2tan x)\n(x small, in radians)", NULL } } },
    [X_RFORM] = { "R Form", "R Form", 4, (field_t const[]){
        { "a sin x+b cos x", F_HEAD, D_NONE, 0, NULL, NULL },
        { "a=", F_NUM, D_NONE, 0, "a, b: the numbers in\na sin x+b cos x", NULL },
        { "b=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Form:", F_CHOICE, D_NONE, 0, "Form: the one the question\nasks for (Best fit: " AL " acute)", "Best fit|R sin(x+" AL ")|R sin(x-" AL ")|R cos(x+" AL ")|R cos(x-" AL ")" } } },
    [X_SHOW] = { "Show That", "Show That", 2, (field_t const[]){
        { "Start:", F_EXPR, D_NONE, 0, "Start: what to begin with,\ne.g. sin 2x/(1+cos 2x), or an\ninequality to prove", NULL },
        { "Target:", F_EXPR, D_NONE, 1, "Target: what to show it\nequals, e.g. tan x (for an\ninequality: x>0, or empty)", NULL } } },
    [X_VERIFY] = { "Identity Check", "Identity Check", 2, (field_t const[]){
        { "Left side:", F_EXPR, D_NONE, 0, "Left side, Right side: is one\nequal to the other for every x?", NULL },
        { "Right side:", F_EXPR, D_NONE, 0, "e.g. sin" SQ "x+cos" SQ "x and 1", NULL } } },
    [X_CIS] = { "Geometric", "Complex Series", 3, (field_t const[]){
        { "Term=", F_EXPR, D_NONE, 0, "Term: the k-th term of C or S,\nin K and x: a number to the\npower K times cos Kx or sin Kx", NULL },
        { "From k=", F_NUM, D_FROM, 0, "From k: the first k (empty: 0)", NULL },
        { "To k=", F_NUM, D_NONE, 1, "To k: the last k, e.g. N\n(empty: it goes on for ever)", NULL } } },
    [X_CISBIN] = { "With nCr", "Complex Series: nCr", 2, (field_t const[]){
        { "Term=", F_EXPR, D_NONE, 0, "Term: what each nCk multiplies,\nin K and x, e.g. cos Kx", NULL },
        { "n=", F_NUM, D_NONE, 0, "n: k goes from 0 to n,\ne.g. 5 or N", NULL } } },
    [X_SUMS] = { "Series Sum", "Series Sum", 3, (field_t const[]){
        { "Term=", F_EXPR, D_NONE, 0, "Term: the r-th term, in R,\ne.g. R" SQ " or 2R-1", NULL },
        { "From r=", F_NUM, D_ONE, 0, "From r: the first r (empty: 1)", NULL },
        { "To r=", F_NUM, D_NONE, 0, "To r: the last r, e.g. 20 or N", NULL } } },
    [X_INDUCT] = { "Induction", "Proof by Induction", 2, (field_t const[]){
        { "Term=", F_EXPR, D_NONE, 0, "Term: the r-th term, in R,\ne.g. R" SQ, NULL },
        { "Sum to n=", F_EXPR, D_NONE, 0, "Sum to n: the formula to prove,\nin N, e.g. N(N+1)(2N+1)/6", NULL } } },
    [X_LINMOD] = { "Linearise a Model", "Linearise a Model", 5, (field_t const[]){
        { "Model:", F_CHOICE, D_NONE, 0, "Model: power, y=a times x to\nthe n, or exponential, y=a times\nb to the x", "Power, log y on log x|Exponential, log y on x" },
        { "x" S1 "=", F_NUM, D_NONE, 0, "x" S1 ", y" S1 ": one point of the data", NULL },
        { "y" S1 "=", F_NUM, D_NONE, 0, NULL, NULL },
        { "x" S2 "=", F_NUM, D_NONE, 0, "x" S2 ", y" S2 ": another point", NULL },
        { "y" S2 "=", F_NUM, D_NONE, 0, NULL, NULL } } },
    [X_TRANSF] = { "Transformation", "Transformation", 2, (field_t const[]){
        { "From:", F_CHOICE, D_NONE, 0, "From: the first graph, y=f(x)", NULL },
        { "To:", F_CHOICE, D_NONE, 0, "To: the graph it becomes,\ny=g(x)", NULL } } },
    [X_RANGE] = { "Range", "Range", 3, (field_t const[]){
        { "Graph:", F_CHOICE, D_NONE, 0, "Graph: which function", NULL },
        { "From=", F_NUM, D_ALLX, 1, "From, To: the values of x\n(empty: all real x that way)", NULL },
        { "To=", F_NUM, D_ALLX, 1, NULL, NULL } } },
    [X_PCART] = { "Cartesian", "Parametric: Cartesian", 4, (field_t const[]){ PXY,         /* PFIX4: the T range decides a root's sign */
        { "For T from=", F_NUM, D_NONE, 1, "For T from, to: the range of T\nthe question gives (empty: none)", NULL },
        { "to=", F_NUM, D_NONE, 1, NULL, NULL } } },
    [X_PAREA] = { "Area", "Parametric: Area", 4, (field_t const[]){ PXY,
        { "From T=", F_NUM, D_NONE, 0, "From T, To T: the values of T\nat the ends", NULL },
        { "To T=", F_NUM, D_NONE, 0, NULL, NULL } } },
    [X_PDIFF] = { "dy/dx", "Parametric: dy/dx", 3, (field_t const[]){ PXY,
        { "At T=", F_NUM, D_NONE, 1, "At T: a value of T for the\ngradient and the point (empty: none)", NULL } } },
    [X_INVERSE] = { "Inverse", "Inverse Function", 1, (field_t const[]){           /* PFIX2 */
        { "Graph:", F_CHOICE, D_NONE, 0, "Graph: the function f whose\ninverse is wanted", NULL } } },
    [X_COMPOSE] = { "Composite", "Composite Function", 2, (field_t const[]){       /* PFIX2 */
        { "Outer (g):", F_CHOICE, D_NONE, 0, "Outer, g: the one done second.\ngf(x) means g(f(x))", NULL },
        { "Inner (f):", F_CHOICE, D_NONE, 0, "Inner, f: the one done first,\nput in place of x in g", NULL } } },
};
#pragma GCC diagnostic pop

/* V1SOLVE: Solve a Question's forms, one per question type (x_solve.h's XS_ order), fields in the
   question's words. tag: a number's unit, or (when it starts with '(') what an empty field means */
#define VECO(head, tag, d1) { head, F_HEAD, D_NONE, 0, d1, tag }, { "x=", F_NUM, D_NONE, 1, NULL, NULL }, \
    { "y=", F_NUM, D_NONE, 1, NULL, NULL }, { "z=", F_NUM, D_NONE, 1, NULL, NULL }
#define MS2 "m/s" SQ
/* V1SOLVE2: answers to the accuracy asked; letters for the new forms */
#define ACCROW { "Accuracy:", F_CHOICE, D_NONE, 0, "Accuracy: as the question asks,\ne.g. 3 s.f. or 5 d.p.", "All digits|3 s.f.|4 s.f.|5 s.f.|1 d.p.|2 d.p.|3 d.p.|4 d.p.|5 d.p.|2 s.f." }
#define RHO "\xe6\x50"
#define LE "\x10"
#define GE "\x12"
#define MU "\xe6\x4b"
#define DIV "\xb9"
#define S3 "\xe5\xd3"
#define CUBE "\xe5\xc3"
#define INVS "\xe5\xca"
#define ROOTS "\x86"
static form_t const sforms[XS_N] = {
    [XS_STAT] = { "Stationary Points", "Stationary Points", 3, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed,\ne.g. x" "\xe5\xc3" "-3x" SQ "-9x+5", NULL },
        { "Goes through=", F_EXPR, D_NONE, 1, "To find letters in the curve (p,\nq): a point on it, e.g. (-5,37)", "(empty: none)" },
        { "Stationary at x=", F_NUM, D_NONE, 1, "Where dy/dx is 0, if given", "(empty)" } } },
    [XS_TANGENT] = { "Tangent and Normal", "Tangent and Normal", 4, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed,\ne.g. x" SQ "+3x", NULL },
        { "At x=", F_NUM, D_NONE, 1, "At x: the point's x, e.g. 2\n(its y is found)", "?" },
        { "or gradient=", F_EXPR, D_NONE, 1, "Not told x: the tangent's\ngradient, or the line it is\nparallel to, e.g. y=3x+1", "(if no x)" },
        { "or where y=", F_NUM, D_NONE, 1, "Told y and not x: the point\nwhere the curve has this y", "(if no x)" } } },      /* V200AQAMATHS */
    [XS_AREA] = { "Area Between", "Area Between", 5, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed", NULL },
        { "Line:", F_CHOICE, D_NONE, 0, "Line: the region's other edge", "x-axis|y=" },
        { "Line y=", F_EXPR, D_NONE, 1, "Line y=: the line, e.g. 2x+1\n(for Line: y= only)", "(for Line: y=)" },
        { "From=", F_NUM, D_NONE, 1, "From, To: the x values at the\nends (empty: where they meet)", "(empty: where they meet)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: where they meet)" } } },
    [XS_TRIG] = { "Trig Equation", "Trig Equation", 4, (field_t const[]){
        { "Eq:", F_EQ, D_NONE, 0, "Eq: the equation, in x or " THETA ",\ne.g. 2sin" SQ "x-sin x-1=0", NULL },
        { "From=", F_ANGLE, D_FROM, 0, "From, To: the range the\nquestion gives", NULL },
        { "To=", F_ANGLE, D_TO, 0, NULL, NULL },
        { "Show it is:", F_EQ, D_NONE, 1, "Show it is: the equation part\n(a) says it can be written as\n(empty: none)", "(empty: none)" } } },
    [XS_PFRAC] = { "Partial Fractions", "Partial Fractions", 5, (field_t const[]){
        { "Fraction=", F_EXPR, D_NONE, 0, "Fraction: as printed,\ne.g. (5x+1)/((x-1)(x+2))", NULL },
        { "Then:", F_CHOICE, D_NONE, 0, "Then: what part (b) asks", "Nothing more|Integrate|Binomial expansion" },
        { "From=", F_NUM, D_NONE, 1, "From, To: the limits for\nIntegrate (empty: +c)", "(empty: +c)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Terms=", F_WHOLE, D_NONE, 1, "Terms: how many terms for\nBinomial expansion (empty: 3)", "(empty: 3)" } } },
    [XS_BINOM] = { "Binomial Expansion", "Binomial Expansion", 5, (field_t const[]){
        { "Bracket=", F_EXPR, D_NONE, 0, "Bracket: as printed, with its\npower, e.g. (1+3x)" "\xe5\xc3", NULL },
        { "Terms=", F_WHOLE, D_TERMS, 0, "Terms: how many; or x" SQ " typed, for\n\"up to the term in x" SQ "\"", NULL },
        { "Estimate at x=", F_NUM, D_NONE, 1, "Estimate at x: the small x that\nmakes the question's number\n(empty: none)", "(empty: none)" },
        { "Integral from=", F_NUM, D_NONE, 1, "Integral from, to: when the\nexpansion is integrated\n(empty: none)", "(empty: none)" },
        { "Integral to=", F_NUM, D_NONE, 1, NULL, "(empty: none)" } } },
    [XS_COEF] = { "Binomial: One Coefficient, Find k", "Binomial Coefficient", 4, (field_t const[]){       /* V200BINOM */
        { "Bracket=", F_EXPR, D_NONE, 0, "Bracket: the one to a power,\ne.g. (1-5x)" "\xe5\xc7" " (k: ALPHA K)", NULL },
        { "In front=", F_EXPR, D_NONE, 1, "In front: a bracket multiplying\nit, e.g. 3+kx (empty: none)", "(empty: none)" },
        { "Power of x=", F_NUM, D_NONE, 0, "Power of x: 2 for the\ncoefficient of x" SQ, NULL },
        { "Coefficient=", F_EXPR, D_NONE, 1, "Coefficient: the one the question\ngives, to find k or n in a\nbracket (empty: work it out)", "(given: finds k)" } } },
    [XS_PARTS] = { "Integration by Parts", "By Parts", 5, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what to integrate,\ne.g. x sin x or x" SQ "ln x", NULL },
        { "u=", F_EXPR, D_NONE, 1, "u: the part to differentiate\n(empty: chosen for you)", "(empty: chosen for you)" },
        LIMITS } },
    [XS_SUBST] = { "Integration by Substitution", "By Substitution", 5, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what to integrate,\ne.g. 2x(x" SQ "+1)" "\xe5\xc3", NULL },
        { "u=", F_EXPR, D_NONE, 0, "u: the substitution given,\ne.g. x" SQ "+1", NULL },
        LIMITS } },
    [XS_ROOT] = { "Root: Sign Change, Iteration", "Locate a Root", 9, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the root is where f(x)=0,\ne.g. x" "\xe5\xc3" "-2x-5", "(Iteration: g(x) is enough)" },
        { "From=", F_NUM, D_NONE, 1, "From, To: where the root lies\n(empty: no sign change)", "(empty: none)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Method:", F_CHOICE, D_NONE, 0, "Method: the one the question\nnames", "Newton-Raphson|Iteration x=g(x)" },
        { "g(x)=", F_EXPR, D_NONE, 1, "g(x): the iteration's formula,\nx=g(x) (Iteration only)", "(Iteration only)" },
        { "Start as:", F_CHOICE, D_NONE, 0, "Start as: what the question\ncalls the first value", "x" S0 "|x" S1 },
        { "Start=", F_NUM, D_NONE, 1, "Start: the first value\n(empty: no iterations)", "(empty: none)" },
        { "Steps=", F_WHOLE, D_STEPS, 0, "Steps: how many new values,\n1 to 20", NULL },
        ACCROW } },
    [XS_VECT] = { "Vectors: Points A, B, C", "Vectors A, B, C", 12, (field_t const[]){
        VEC("Point A", "A", "A, B: points, each x, y, z\n(z empty: in 2D)"),
        VEC("Point B", "B", NULL),
        VECO("Point C (empty: none)", "C", "C: a third point, for the angle\nat A and the area (empty: none)") } },
    [XS_BTEST] = { "Binomial Hypothesis Test", "Binomial Test", 5, (field_t const[]){
        { "n=", F_WHOLE, D_NONE, 0, "n: how many in the sample", NULL },
        { "p=", F_NUM, D_NONE, 0, "p: the proportion before\n(H0: p=...)", NULL },
        { "H1: p", F_CHOICE, D_NONE, 0, "H1: < decreased, > increased,\n\x11 changed (the question's word)", "<|>|\x11" },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL },
        { "x=", F_WHOLE, D_NONE, 0, "x: how many in the sample\nhave it", NULL } } },
    [XS_NTEST] = { "Normal Hypothesis Test", "Normal Test: Mean", 7, (field_t const[]){
        { "\xe6\x4b=", F_NUM, D_NONE, 0, "\xe6\x4b: the mean before (H0)", NULL },
        { "\xe6\x51=", F_NUM, D_NONE, 0, "\xe6\x51: the standard deviation", NULL },
        { "H1: \xe6\x4b", F_CHOICE, D_NONE, 0, "H1: < decreased, > increased,\n\x11 changed (the question's word)", "<|>|\x11" },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL },
        { "n=", F_WHOLE, D_NONE, 0, "n: the sample size", NULL },
        { "Sample mean=", F_NUM, D_NONE, 1, "Sample mean: the mean found\nin the sample (or its total, below)", "(or the total)" },
        { "Sample total=", F_NUM, D_NONE, 1, "Sample total: when the question\ngives that, not the mean", "(or the mean)" } } },
    [XS_COND] = { "Conditional Probability", "Two Events A, B", 9, (field_t const[]){
        { "P(A)=", F_NUM, D_NONE, 1, "Fill in the probabilities the\nquestion gives; the rest are\nfound", "(empty: found)" },
        { "P(B)=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "P(A" "\xe6\xc4" "B)=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "P(A" "\xe6\xc3" "B)=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "P(A given B)=", F_NUM, D_NONE, 1, "A given B: P(A|B)", "(empty: found)" },
        { "P(B given A)=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "Independent:", F_CHOICE, D_NONE, 0, "Independent: Yes when the\nquestion says A and B are", "Not given|Yes" },
        { "P(A'" "\xe6\xc4" "B')=", F_NUM, D_NONE, 1, "P(A'" "\xe6\xc4" "B'): neither A nor B", "(if given)" },
        { "P(B)" DIV "P(A)=", F_NUM, D_NONE, 1, "P(B)" DIV "P(A): 2 when P(B)=2P(A)", "(if given)" } } },
    [XS_NORMAL] = { "Normal Distribution", "Normal Distribution", 13, (field_t const[]){
        { "Mean \xe6\x4b=", F_NUM, D_NONE, 1, "X~N(\xe6\x4b, \xe6\x51" SQ "): \xe6\x51" SQ " is the variance,\nSD \xe6\x51=\x86(variance) (one empty:\nfound from Known x)", "(empty: found)" },
        { "SD \xe6\x51=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "From=", F_NUM, D_NONE, 1, "From, To: P(From<X<To)\n(one empty: no end that way)", "(empty: no end)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: no end)" },
        { "Find x with:", F_CHOICE, D_NONE, 0, "Find x with: the probability is\nbelow x or above x", "P(X<x)|P(X>x)" },
        { "Probability=", F_NUM, D_NONE, 1, "Probability: of that\n(empty: no x to find)", "(empty: none)" },
        { "Known x=", F_NUM, D_NONE, 1, "Known x, its probability: to\nfind an empty mean or SD", "(empty: none)" },
        { "Known:", F_CHOICE, D_NONE, 0, NULL, "P(X<x)|P(X>x)" },
        { "Its probability=", F_NUM, D_NONE, 1, NULL, "(none)" },
        { "2nd known x=", F_NUM, D_NONE, 1, "2nd known x: when the mean and\nthe SD are both to be found", "(empty: none)" },
        { "Known:", F_CHOICE, D_NONE, 0, NULL, "P(X<x)|P(X>x)" },
        { "Its probability=", F_NUM, D_NONE, 1, NULL, "(none)" },
        ACCROW } },
    [XS_SUVAT] = { "Constant Acceleration", "Constant Acceleration", 6, (field_t const[]){
        { "s=", F_NUM, D_NONE, 1, "Fill in the three given;\nthe others are found\n(letters too: 3u, g)", "m" },
        { "u=", F_NUM, D_NONE, 1, NULL, "m/s" },
        { "v=", F_NUM, D_NONE, 1, NULL, "m/s" },
        { "a=", F_NUM, D_NONE, 1, NULL, MS2 },
        { "t=", F_NUM, D_NONE, 1, NULL, "s" },
        ACCROW } },
    [XS_SLOPE] = { "Forces on a Slope, or Flat", "Forces on a Slope", 12, (field_t const[]){
        { THETA "=", F_NUM, D_NONE, 1, "Fill in what is given; the\nrest are found. " THETA ": the slope\n(empty: flat ground)", DEG },
        { "m=", F_NUM, D_NONE, 1, "m: the mass (or its weight,\nbelow); a letter if not given", "kg" },
        { "g=", F_NUM, D_G98, 1, NULL, MS2 },
        { "\xe6\x4b=", F_NUM, D_NONE, 1, "\xe6\x4b: the coefficient of friction", "" },
        { "P=", F_NUM, D_NONE, 1, "P: a pull along the slope\n(empty: found, or none)", "N" },
        { "a=", F_NUM, D_NONE, 1, "a: up the slope (0: at rest)", MS2 },
        { "R=", F_NUM, D_NONE, 1, "R: the normal reaction", "N" },
        { "F=", F_NUM, D_NONE, 1, "F: the friction", "N" },
        { AL "=", F_NUM, D_NONE, 1, AL ": P's angle above the slope\n(empty: 0)", DEG },
        { "Weight=", F_NUM, D_NONE, 1, "Weight: in newtons, when the\nmass is not given", "N" },
        { "Moving:", F_CHOICE, D_NONE, 0, "Moving: friction acts against it.\nFrom rest: the way it goes is found", "From rest|Up the slope|Down the slope" },
        ACCROW } },
    [XS_MOMENTS] = { "Moments", "Moments", 13, (field_t const[]){
        { "Given as:", F_CHOICE, D_NONE, 0, "Given as: masses in kg, or\nweights in newtons (4g too)", "Masses (kg)|Weights (N)" },
        { "Length=", F_NUM, D_NONE, 1, "Fill in what is given; the\nrest are found", "m" },
        { "Beam's mass=", F_NUM, D_NONE, 1, "The beam, rod or plank: uniform,\nso its weight is at its middle", "(empty: found)" },
        { "Support 1=", F_NUM, D_NONE, 1, "How far each support (pivot,\nstring) is from its end; one\nsupport: leave the other empty", "(m from left)" },
        { "Support 2=", F_NUM, D_NONE, 1, NULL, "(m from right)" },
        { "Load 1 mass=", F_NUM, D_NONE, 1, "Loads: objects on the beam\n(empty: none)", "(empty: none)" },
        { "Load 1 at=", F_NUM, D_NONE, 1, NULL, "(m from left)" },
        { "Load 2 mass=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Load 2 at=", F_NUM, D_NONE, 1, NULL, "(m from left)" },
        { "Reaction 1=", F_NUM, D_NONE, 1, "Reactions (or tensions) in N;\nabout to tilt: 0 at the other\nsupport", "N" },
        { "Reaction 2=", F_NUM, D_NONE, 1, NULL, "N" },
        { "g:", F_CHOICE, D_NONE, 0, "g: as the question says", "9.8|9.81|In terms of g|10" },
        ACCROW } },
    [XS_PROJ] = { "Projectiles", "Projectile", 15, (field_t const[]){
        { "U=", F_NUM, D_NONE, 1, "Fill in what is given; the\nrest are found. U: the speed", "m/s" },
        { THETA "=", F_NUM, D_NONE, 1, THETA ": the angle above the\nhorizontal", DEG },
        { "Across=", F_NUM, D_NONE, 1, "Or the velocity as a column:\nAcross: its top number", "m/s" },
        { "Up=", F_NUM, D_NONE, 1, "Up: the column's bottom number", "m/s" },
        { "h=", F_NUM, D_NONE, 1, "h: the start's height above\nwhere it lands (empty: 0)", "m" },
        { "g=", F_NUM, D_G98, 1, NULL, MS2 },
        { "t=", F_NUM, D_NONE, 1, "t: the time in the air", "s" },
        { "R=", F_NUM, D_NONE, 1, "R: the range (horizontal)", "m" },
        { "H=", F_NUM, D_NONE, 1, "H: the greatest height", "m" },
        { "V=", F_NUM, D_NONE, 1, "V: the landing speed", "m/s" },
        { "Lands at height=", F_NUM, D_NONE, 1, "Caught, or lands, at a height\nabove the ground (h: the\nheight it starts at)", "m" },
        { "At t=", F_NUM, D_NONE, 1, "At t: where it is then, and\nhow fast (empty: none)", "(empty: none)" },
        { "Catcher from t=", F_NUM, D_NONE, 1, "Someone runs from rest to\ncatch it: when they set off", "(empty: none)" },
        { "At height=", F_NUM, D_NONE, 1, "At height: how fast it moves\nthere (empty: none)", "(empty: none)" },
        ACCROW } },

    /* V1SOLVE2: the new types */
    [XS_IMPLICIT] = { "Implicit Curve", "Implicit Curve", 4, (field_t const[]){
        { "Curve:", F_EQ, D_NONE, 0, "Curve: its equation in x and y,\ne.g. x" SQ "+xy+y" SQ "=7 (y: ALPHA Y)", NULL },
        { "At x=", F_NUM, D_NONE, 1, "At x, y: a point, for its\ntangent and normal (one of them\nis enough)", "(empty: none)" },
        { "At y=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Stationary:", F_CHOICE, D_NONE, 0, "Stationary: the points where\ndy/dx=0", "Find them|Not asked" } } },
    [XS_PARAM] = { "Parametric Curve", "Parametric Curve", 4, (field_t const[]){
        { "x=", F_TEXPR, D_NONE, 0, "x, y: in terms of t (x," THETA ",T key),\ne.g. x=t" SQ ", y=2t", NULL },
        { "y=", F_TEXPR, D_NONE, 0, NULL, NULL },
        { "At t=", F_NUM, D_NONE, 1, "At t: the point's t, for its\ntangent and normal (empty: none)", "(empty: none)" },
        { "Stationary:", F_CHOICE, D_NONE, 0, "Stationary: the points where\ndy/dt=0", "Find them|Not asked" } } },
    [XS_RFORM] = { "R sin(x+" AL "), Max and Min", "R Form, Max, Min", 4, (field_t const[]){
        { "Expression=", F_EXPR, D_NONE, 0, "Expression: a sin x+b cos x,\ne.g. 2sin x+5cos x", NULL },
        { "Form:", F_CHOICE, D_NONE, 0, "Form: the one the question asks", "R sin(x+" AL ")|R sin(x-" AL ")|R cos(x+" AL ")|R cos(x-" AL ")" },
        { "Max, min of=", F_EXPR, D_NONE, 1, "Max, min of: made from it,\ne.g. 14.2-(2sin x+5cos x)\n(empty: the expression)", "(empty: same)" },
        ACCROW } },
    [XS_TRIANGLE] = { "Triangle: Sine, Cosine Rule", "Triangle", 8, (field_t const[]){
        { "a=", F_NUM, D_NONE, 1, "Fill in the three given; the\nrest are found. a: the side\nopposite angle A", "" },
        { "b=", F_NUM, D_NONE, 1, NULL, "" },
        { "c=", F_NUM, D_NONE, 1, NULL, "" },
        { "A=", F_NUM, D_NONE, 1, NULL, DEG },
        { "B=", F_NUM, D_NONE, 1, NULL, DEG },
        { "C=", F_NUM, D_NONE, 1, NULL, DEG },
        { "Area=", F_NUM, D_NONE, 1, NULL, "" },
        ACCROW } },
    [XS_SECTOR] = { "Arc and Sector", "Arc and Sector", 8, (field_t const[]){
        { "r=", F_NUM, D_NONE, 1, "Fill in what is given; the\nrest are found. " THETA ": radians", "" },
        { THETA "=", F_NUM, D_NONE, 1, NULL, "rad" },
        { "Arc=", F_NUM, D_NONE, 1, NULL, "" },
        { "Sector=", F_NUM, D_NONE, 1, "Sector: its area", "" },
        { "Segment=", F_NUM, D_NONE, 1, "Segment: its area", "" },
        { "Chord=", F_NUM, D_NONE, 1, NULL, "" },
        { "Perimeter=", F_NUM, D_NONE, 1, "Perimeter: the sector's", "" },
        ACCROW } },
    [XS_DE] = { "Differential Equation", "Differential Equation", 7, (field_t const[]){
        { "Rate:", F_CHOICE, D_NONE, 0, "Rate: the question's d?/d?", XS_DE_RATES },
        { "Times=", F_EXPR, D_NONE, 1, "Times: the number in front of it,\n1200 in 1200dh/dt=24-5h", "(empty: 1)" },
        { "dy/dx=", F_EXPR, D_NONE, 0, "Its other side, in the same\nletters (ALPHA for each)", NULL },
        { "When x=", F_NUM, D_NONE, 1, "The start values given\n(empty: the answer has +c)", "(empty: +c)" },
        { "y=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "y when x=", F_NUM, D_NONE, 1, "Then, if asked: a value from the\nanswer", "(if asked)" },
        { "x when y=", F_NUM, D_NONE, 1, NULL, "(if asked)" } } },
    [XS_RATES] = { "Connected Rates of Change", "Connected Rates", 4, (field_t const[]){
        { "y=", F_EXPR, D_NONE, 0, "y: with its letter, 4" DIV "3" PI "r" CUBE "\nor V=4" DIV "3" PI "r" CUBE ". A tank with a flat\nbase: V=base area\xa9" "h", NULL },
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the rate the question\ngives", "dy/dt|dx/dt" },
        { "Rate=", F_EXPR, D_NONE, 0, "Rate: its value, e.g. 5", NULL },
        { "At x=", F_NUM, D_NONE, 1, "At x: the moment asked\n(empty: in terms of x)", "(empty: in terms of x)" } } },
    [XS_MODEL] = { "Exponential Model", "Exponential Model", 13, (field_t const[]){
        { "Model:", F_CHOICE, D_NONE, 0, "Model: as the question writes\nit (P=Ae^(kt): y is P, x is t)", "y=Ae^(kx)|y=ab^x|y=ax^n|y=c+Ae^(-kx)" },
        { "From:", F_CHOICE, D_NONE, 0, "From: what the question gives", "Two points|Line: gradient, intercept|Half-life|Time to double|Start and % change|Points on the log graph" },
        { "Logs:", F_CHOICE, D_NONE, 0, "Logs: ln, or log (base 10)", "ln|log" },
        { "x" S1 "=", F_NUM, D_NONE, 1, "Two points (x, y) on the model\n(or read off the log graph: say\nso in From)", "(Two points)" },
        { "y" S1 "=", F_NUM, D_NONE, 1, NULL, "(Two points)" },
        { "x" S2 "=", F_NUM, D_NONE, 1, NULL, "(Two points)" },
        { "y" S2 "=", F_NUM, D_NONE, 1, NULL, "(Two points)" },
        { "Gradient=", F_NUM, D_NONE, 1, "Gradient, intercept: of the\nstraight line of the logs", "(Line)" },
        { "Intercept=", F_NUM, D_NONE, 1, NULL, "(Line)" },
        { "Find y at x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Find x for y=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "c=", F_NUM, D_NONE, 1, "c: the number added in the\nquestion's model, e.g. 21 in\n21+Ae^(-kt)", "(for y=c+Ae^(-kx))" },
        ACCROW } },
    /* V110MATHS1 */
    [XS_OPT] = { "Largest or Smallest: Area, Volume", "Largest or Smallest", 4, (field_t const[]){
        { "Shape:", F_CHOICE, D_NONE, 0, "Shape: the one in the question\n(Other: its formulas in x and y)", "Rectangle in a circle|Rectangle in a semicircle|Rectangle, perimeter known|Cylinder, surface area known|Cylinder, volume known|Open cylinder, area known|Open cylinder, volume known|Square box, area known|Square box, volume known|Open box, area known|Open box, volume known|Cylinder in a hemisphere|Cylinder in a sphere|Other: x and y" },
        { "Given=", F_NUM, D_NONE, 1, "What the question gives: a\nnumber, or a letter", "(a value)" },
        { "Quantity=", F_EXPR, D_NONE, 1, "Quantity: to make largest or\nsmallest, in x and y, e.g. xy", "(for Shape: Other)" },
        { "Rule:", F_EQ, D_NONE, 1, "Rule: what joins x and y,\ne.g. 2x+y=100", "(for Shape: Other)" } } },
    [XS_CIRCLE] = { "Circle: Centre, Radius, Points", "Circle", 9, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 1, "Fill in what is given: the\nequation, or the centre and\nradius, or points on it", "(empty: found)" },
        { "Centre=", F_EXPR, D_NONE, 1, "Centre: a point, e.g. (3,-2)", "(empty: found)" },
        { "Radius=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "A=", F_EXPR, D_NONE, 1, "A, B, C: points on the circle,\ne.g. (1,4) (A and B only: the\nends of a diameter)", "(empty: none)" },
        { "B=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" },
        { "C=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" },
        { "Point P=", F_EXPR, D_NONE, 1, "P: inside, on or outside it? The\ntangent there, or the length of\nthe tangent from P", "(empty: none)" },
        { "Cuts:", F_CHOICE, D_NONE, 0, "Cuts: the axis it cuts at A, B:\nthe chord AB, its angle at the\ncentre and its segment", "Not asked|x-axis|y-axis" },
        { "Line:", F_EQ, D_NONE, 1, "Line: does it cut or touch the\ncircle? With a letter in it:\nthe values that make it touch", "(empty: none)" } } },
    [XS_CHORD] = { "Gradient from First Principles", "First Principles", 2, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed,\ne.g. x" SQ "-3x", NULL },
        { "At x=", F_NUM, D_NONE, 1, "At x: A's x; B's is x+h\n(empty: any x, for dy/dx)", "(empty: any x)" } } },
    [XS_PERR] = { "Percentage Error", "Percentage Error", 3, (field_t const[]){
        { "Approximation=", F_NUM, D_NONE, 0, "Approximation: the value found\nby the model or method", NULL },
        { "True value=", F_NUM, D_NONE, 0, "True value: the exact one", NULL },
        ACCROW } },
    [XS_SEQ] = { "Sequence: p and q, Limit, Sum S\xe5\xde", "Sequence", 8, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "Given: how the question gives\nthe sequence", "u\xe5\xde\xe5\xdb" "\xe5\xd1" "=pu\xe5\xde+q|Sum of n terms S\xe5\xde|3 terms: arithmetic|3 terms: geometric" },
        { "p=", F_NUM, D_NONE, 1, "p, q: in the next term\npu\xe5\xde+q (empty: to be found)", "(empty: found)" },
        { "q=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "u\xe5\xd1=", F_NUM, D_NONE, 1, "The terms given", "(empty: not given)" },
        { "u\xe5\xd2=", F_NUM, D_NONE, 1, NULL, "(empty: not given)" },
        { "u\xe7" "3=", F_NUM, D_NONE, 1, NULL, "(empty: not given)" },
        { "u\xe7" "4=", F_NUM, D_NONE, 1, NULL, "(empty: not given)" },
        { "S\xe5\xde=", F_EXPR, D_NONE, 1, "S\xe5\xde: the sum's formula in n,\ne.g. n\xe5\xc2+2n (n: ALPHA 8)", "(Sum of n terms)" } } },
    [XS_BDIST] = { "Binomial Distribution", "Binomial Distribution", 15, (field_t const[]){
        { "n=", F_WHOLE, D_NONE, 1, "X~B(n, p): n trials, p the\nprobability of each (empty: found\nfrom the mean, variance below)", "(empty: found)" },
        { "p=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "Find P(X...) for (empty: none)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "X=", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "X" LE, F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "X<", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "X" GE, F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "X>", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "P(a" LE "X" LE "b) (empty: none)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "a=", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "b=", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "Mean given=", F_NUM, D_NONE, 1, "Mean, variance given: to find n\nor p (SD 1.5: type 1.5" SQ ")", "(none)" },
        { "Variance given=", F_NUM, D_NONE, 1, NULL, "(none)" },
        { "Same on each of=", F_WHOLE, D_NONE, 1, "Same on each of: 5 for \"at least\n3 on each of the 5 days\"", "(days)" },
        ACCROW } },
    [XS_CORR] = { "Correlation Hypothesis Test", "Correlation Test", 5, (field_t const[]){
        { "r=", F_NUM, D_NONE, 0, "r: the sample's correlation\ncoefficient (PMCC)", NULL },
        { "n=", F_WHOLE, D_NONE, 1, "n: the sample size (empty: the\ncritical value is given)", "(empty: none)" },
        { "H1: " RHO, F_CHOICE, D_NONE, 0, "H1: <0 negative, >0 positive,\n\x11" "0 any correlation", "<0|>0|\x11" "0" },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL },
        { "Critical value=", F_NUM, D_NONE, 1, "Critical value: as the question\ngives it (empty: from n)", "(from n)" } } },
    [XS_VARACC] = { "Variable Acceleration", "Variable Acceleration", 13, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "Given: what the question gives\nin terms of t", "s (displacement)|v (velocity)|a (acceleration)" },
        { "s=", F_TEXPR, D_NONE, 0, "In terms of t (x," THETA ",T key); with\ni, j vectors, the i part", NULL },
        { "j part=", F_TEXPR, D_NONE, 1, "j part: with i, j vectors\n(empty: in a straight line)", "(empty: in a line)" },
        { "Start t=", F_NUM, D_NONE, 1, "Start: the values given at a\ntime (empty: t=0)", "(empty: 0)" },
        { "Start v=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Start v, j=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Start s=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Start s, j=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "At t=", F_NUM, D_NONE, 1, "At t: the time asked\n(empty: none)", "(empty: none)" },
        { "Also given:", F_CHOICE, D_NONE, 0, "Also given: a value at a time,\nto find a letter such as k,\nor to find the time", "v is|s is|a is|s: its i part is|s: its j part is" },
        { "this value=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "when t=", F_NUM, D_NONE, 1, "when t: the time of that value\n(empty: found)", "(empty: found)" },
        ACCROW } },
    [XS_FMA] = { "Forces as Vectors: F=ma", "Forces: F=ma", 14, (field_t const[]){
        { "Given as:", F_CHOICE, D_NONE, 0, "Given as: i and j parts (a letter\nif not given), or a size and a\ndirection", "i and j|Size and bearing|Size, angle above i" },
        { "F" S1 ", i=", F_NUM, D_NONE, 1, "F1, F2, F3: each force, N\n(empty: none)", "(empty: 0)" },
        { "F" S1 ", j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "F" S2 ", i=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "F" S2 ", j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "F" S3 ", i=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "F" S3 ", j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "m=", F_NUM, D_NONE, 1, "m: the mass, for a=F" DIV "m\n(empty: none)", "kg" },
        { "a, i=", F_NUM, D_NONE, 1, "a: if given, to find a letter\nor m (constant speed: 0, 0)", "(empty: found)" },
        { "a, j=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "u, i=", F_NUM, D_NONE, 1, "u: the start velocity", "(empty: 0)" },
        { "u, j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "t=", F_NUM, D_NONE, 1, "t: for v=u+at (empty: none)", "(empty: none)" },
        ACCROW } },
    [XS_CONNECT] = { "Connected Particles: Pulley", "Connected Particles", 14, (field_t const[]){
        { "Set-up:", F_CHOICE, D_NONE, 0, "Set-up: as in the diagram", "Pulley: both hang|Pulley: one on a table|Tow bar: in a line|Pulley: one on a slope" },
        { "m" S1 "=", F_EXPR, D_NONE, 0, "m1: falls, is on the table (or\nslope), or is in front; a letter\nif not given", NULL },
        { "m" S2 "=", F_EXPR, D_NONE, 1, NULL, "(0: only m" S1 " hangs)" },
        { "a=", F_NUM, D_NONE, 1, "a, T: empty to find them", "(empty: found)" },
        { "T=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { MU "=", F_NUM, D_NONE, 1, MU ": friction on the table, slope\n(tow bar: under both)", "(empty: smooth)" },
        { "Driving force=", F_NUM, D_NONE, 1, "Tow bar: the driving force or\npull, the resistance on each", "(tow bar only)" },
        { "Resistance m" S1 "=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Resistance m" S2 "=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "g:", F_CHOICE, D_NONE, 0, "g: as the question says", "9.8|9.81|In terms of g|10" },
        { "Pull's angle=", F_NUM, D_NONE, 1, "Pull's angle: above the\nhorizontal (empty: 0)", DEG },
        { "Slope angle=", F_NUM, D_NONE, 1, "Slope angle: the slope, or the\nhill a tow bar set-up goes up", "(slope, or a hill)" },
        { "Breaks at v=", F_NUM, D_NONE, 1, "Breaks: the speed when a\nstring breaks or is let go", "(empty: none)" },
        ACCROW } },
    /* V110MATHS2: AQA 7357/2 (x_paper2.h) */
#define ENONE "(empty: none)"
    [XS_VTGRAPH] = { "Velocity-Time Graph", "Velocity-Time Graph", 6, (field_t const[]){
        { "Times=", F_EXPR, D_NONE, 0, "Each corner of the graph, commas\nbetween: its times, 0,5,12; its\nvelocities, 0,8,8", NULL },
        { "Velocity=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Distance=", F_NUM, D_NONE, 1, "The area, if given: finds a\nletter in the lists above", ENONE },
        { "Displacement=", F_NUM, D_NONE, 1, NULL, ENONE },
        { "At t=", F_NUM, D_NONE, 1, NULL, ENONE },
        ACCROW } },
    [XS_FUNC] = { "Function: Domain, Range, Inverse", "Function f(x)", 6, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f: as printed", NULL },
        { "x from=", F_NUM, D_NONE, 1, "The x given, e.g. x" GE "0: from 0\n(empty: found)", "(empty: found)" },
        { "x to=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "g(x)=", F_EXPR, D_NONE, 1, "g: for gf(x) and fg(x)\n(empty: only f)", "(empty: only f)" },
        { "Range of:", F_CHOICE, D_NONE, 0, "Range of: and its inverse", "f|gf|fg" },
        { "Show inverse=", F_EXPR, D_NONE, 1, "The form the question gives,\nto check (empty: none)", ENONE } } },
    [XS_DISC] = { "Discriminant: How Many Roots", "Discriminant", 2, (field_t const[]){
        { "Quadratic:", F_EQ, D_NONE, 0, "The quadratic in x; a letter\nstays, e.g. x" SQ "-6x+k=0", NULL },
        { "Roots:", F_CHOICE, D_NONE, 0, "Roots: what the question says", "Two different real roots|Equal roots (touches)|No real roots (never meets)|Real roots|Two positive roots" } } },
    [XS_PROOF] = { "Proof, Counter Example", "Proof", 6, (field_t const[]){
        { "Expression=", F_EXPR, D_NONE, 1, "The expression in the statement,\ne.g. n" SQ "+n, or a" DIV "b+b" DIV "a", "(for My own)" },
        { "Is:", F_CHOICE, D_NONE, 0, "Is: what the statement says it\nis", "even|odd|a multiple of|more than|at least|less than|at most|never ending in|difference of two squares|always ending in" },
        { "Number=", F_EXPR, D_NONE, 1, "Number: a multiple of, or more\nthan, what", "(if asked)" },
        { "Letters:", F_CHOICE, D_NONE, 0, "Letters: what the question says\nthey are", "Any whole numbers|Odd|Even|One odd, one even|Consecutive|Prime|Positive|Any real numbers|Consecutive odd|Consecutive even" },
        { "Do:", F_CHOICE, D_NONE, 0, NULL, "Prove it|Counter example|Prove by contradiction" },
        { "Standard:", F_CHOICE, D_NONE, 0, "Standard: a proof to know. For a\nprime, or an interval's ends, use\nExpression and Number", "No|\x86" "2 is irrational|\x86" "3 is irrational|Infinitely many primes|Rational+irrational|Rational\xa9irrational|No largest number|No smallest number|A number is prime|A log is irrational" } } },
    [XS_INTGIVEN] = { "Integral from Given Integrals", "Given Integrals", 11, (field_t const[]){
        { "Given: from=", F_NUM, D_NONE, 1, "The integrals the question gives:\nthe bottom number, the top\nnumber, its value", NULL },
        { "to=", F_NUM, D_NONE, 1, NULL, NULL },
        { "value=", F_NUM, D_NONE, 1, NULL, NULL },
        { "2nd: from=", F_NUM, D_NONE, 1, NULL, ENONE },
        { "to=", F_NUM, D_NONE, 1, NULL, ENONE },
        { "value=", F_NUM, D_NONE, 1, NULL, ENONE },
        { "Find: from=", F_NUM, D_NONE, 1, "The integral to find", NULL },
        { "to=", F_NUM, D_NONE, 1, NULL, NULL },
        { "k=", F_NUM, D_NONE, 1, "k, c: to find the integral of\nkf(x)+c, e.g. 3f(x)+2: k=3, c=2", "(empty: 1)" },
        { "c=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        ACCROW } },
    [XS_VMOVE] = { "Motion with Vectors i, j", "Motion with i and j", 6, (field_t const[]){
        { "Start=", F_EXPR, D_NONE, 1, "Start: its position vector, as\nprinted, e.g. 3i+4j or (3,4)", "(empty: at O)" },
        { "Velocity=", F_EXPR, D_NONE, 1, "Velocity: at the start, or the\nconstant one", "(empty: found)" },
        { "Acceleration=", F_EXPR, D_NONE, 1, "Acceleration: a constant one", "(empty: none)" },
        { "Time=", F_NUM, D_NONE, 1, "Time: how long it moves\n(empty: in terms of t)", "(empty: t)" },
        { "End=", F_EXPR, D_NONE, 1, "End: its position vector after\nthe time", "(empty: found)" },
        { "Later velocity=", F_EXPR, D_NONE, 1, "Later velocity: after the time;\nno time: the angle between the\ntwo directions", "(if given)" } } },
    [XS_STRINGS] = { "Hanging from Two Strings", "Two Strings", 9, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "Given: what the question says of\nthe strings", "Angles to the horizontal|Angles to the vertical|Lengths and depth" },
        { "String 1:", F_NUM, D_NONE, 0, "String 1, 2: the angle or the\nlength of each", NULL },
        { "String 2:", F_NUM, D_NONE, 0, NULL, NULL },
        { "Depth=", F_NUM, D_NONE, 1, "Depth: how far below the ceiling\n(for Lengths)", "(for Lengths)" },
        { "Mass=", F_NUM, D_NONE, 1, "One of these four, if given:\nthe others are found. 2g: type\nit as printed", "kg" },
        { "Weight=", F_NUM, D_NONE, 1, NULL, "N" },
        { "T" S1 "=", F_EXPR, D_NONE, 1, "T" S1 ", T" S2 ": the tensions", "N" },
        { "T" S2 "=", F_EXPR, D_NONE, 1, NULL, "N" },
        ACCROW } },
    [XS_LOGS] = { "Equation with Logs", "Log Equation", 2, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 0, "Equation: as printed, its logs\nall of one base", NULL },
        { "Find=", F_EXPR, D_NONE, 1, "Find: the letter wanted, if there\nare two (empty: x)", "(empty: x)" } } },
    [XS_SHAPE] = { "Points: Parallel, Which Shape?", "Points and Shapes", 5, (field_t const[]){
        { "A=", F_EXPR, D_NONE, 0, "Position vectors as printed:\ni+2j-k, or (1,2,-1)", NULL },
        { "B=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "C=", F_EXPR, D_NONE, 1, "A, B, C: are they in one line?", "(empty: none)" },
        { "D=", F_EXPR, D_NONE, 1, "A, B, C, D: parallelogram,\nrhombus, trapezium?", "(empty: none)" },
        { "AB parallel to=", F_EXPR, D_NONE, 1, "A direction: is AB parallel to\nit? A letter in A or B is found", "(empty)" } } },
    [XS_TRANS] = { "Transformations of a Graph", "Transformations", 6, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the old curve, if printed", "(if given)" },
        { "a=", F_NUM, D_NONE, 1, "The numbers in the new curve,\ny=af(bx+c)+d", "(empty: 1)" },
        { "b=", F_NUM, D_NONE, 1, NULL, "(empty: 1)" },
        { "c=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "d=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "Point=", F_EXPR, D_NONE, 1, "Point: one on the old curve,\ne.g. (2,5): where does it go?", "(if asked)" } } },
    [XS_FACTOR] = { "Factor Theorem", "Factor Theorem", 3, (field_t const[]){
        { "p(x)=", F_EXPR, D_NONE, 0, "p(x): as printed, with its\nletters, e.g. x" CUBE "-7x+k", NULL },
        { "Factor=", F_EXPR, D_NONE, 0, "Factor: the one the question\nnames, e.g. x-3 or 2x+1", NULL },
        { "Also factor=", F_EXPR, D_NONE, 1, "A second factor, if one is\ngiven", "(if given)" } } },
    [XS_ASSUME] = { "Assumptions, Comment on a Model", "Assumptions, Comments", 1, (field_t const[]){
        { "About:", F_CHOICE, D_NONE, 0, "About: what the question asks\nabout. ___: its own thing", "String, rope, cable, wire|Rod, tow bar|Beam, plank, uniform rod|Ball thrown or falling|Pulley, smooth surface|Friction at rest, " MU "|Constant acceleration, speed|A better mechanics model|Predicting outside the data|Growth for a long time|Decay or cooling|Model gives a negative|Savings, interest, prices|Mistake: an expansion|Mistake: small angles|Trapezium rule: over, under|Crate, box, car|Proof from a few cases|Velocity graph: straight lines" } } },
    /* V110MATHS3: AQA 7357/3 (x_paper3.h) */
#define P3NONE "(empty: none)"
    [XS_P3TABLE] = { "Two-Way Table: Probability", "Two-Way Table", 9, (field_t const[]){
        { "Row 1:", F_EXPR, D_NONE, 0, "The table's rows, commas\nbetween: 9,24,23 or 0.21,0.18\n(without the totals)", NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, P3NONE },
        { "Row 4:", F_EXPR, D_NONE, 1, NULL, P3NONE },
        { "Rows' event:", F_EXPR, D_NONE, 1, "Rows' event: a letter for the row\nasked about, e.g. G, and which\nrow it is", "(empty: A)" },
        { "is row", F_EXPR, D_NONE, 1, NULL, "(empty: 1)" },
        { "Columns' event:", F_EXPR, D_NONE, 1, "Columns' event: the same for a\ncolumn; more than one: 2,3", "(empty: B)" },
        { "is column", F_EXPR, D_NONE, 1, NULL, "(empty: 1)" },
        { "Column totals:", F_EXPR, D_NONE, 1, "Column totals: only if one person\ncan be in two rows: the totals the\nquestion gives", "(added up)" } } },
    [XS_P3PICK] = { "Picked at Random: Two or More", "Picked at Random", 4, (field_t const[]){
        { "How many:", F_EXPR, D_NONE, 0, "How many of each kind, commas\nbetween: 6,4 (or probabilities\nor percentages: 20,80)", NULL },
        { "Picked:", F_WHOLE, D_NONE, 1, "Picked: how many are taken", "(empty: 2)" },
        { "Put back:", F_CHOICE, D_NONE, 0, "Put back: Yes also for a large\nnumber, or independent tries", "No|Yes" },
        { "Kind asked:", F_WHOLE, D_NONE, 1, "Kind asked: 1 is the first\nin the list", "(empty: 1st)" } } },
    [XS_P3VENN] = { "Venn Diagram: Three Sets", "Venn Diagram", 11, (field_t const[]){
        { "Letters:", F_EXPR, D_NONE, 1, "Letters: the question's, commas\nbetween, e.g. C,D,T", "(empty: A,B,C)" },
        { "Numbers for:", F_CHOICE, D_NONE, 0, "Numbers for: a whole set, e.g.\neveryone in A (a table or a list),\nor each region of a diagram", "Whole sets|Each region" },
        { "1st (A)=", F_NUM, D_NONE, 1, "1st, 2nd, 3rd: in the order of\nthe letters (two sets only: leave\nthe 3rd empty)", "(0 if none)" },
        { "2nd (B)=", F_NUM, D_NONE, 1, NULL, "(0 if none)" },
        { "3rd (C)=", F_NUM, D_NONE, 1, NULL, "(0 if none)" },
        { "1st and 2nd=", F_NUM, D_NONE, 1, NULL, "(0 if none)" },
        { "1st and 3rd=", F_NUM, D_NONE, 1, NULL, "(0 if none)" },
        { "2nd and 3rd=", F_NUM, D_NONE, 1, NULL, "(0 if none)" },
        { "All three=", F_NUM, D_NONE, 1, NULL, "(0 if none)" },
        { "Outside=", F_NUM, D_NONE, 1, "Outside, Total: one is enough\n(Each region: one region may\nbe left empty, it is found)", "(empty: found)" },
        { "Total=", F_NUM, D_NONE, 1, NULL, "(probability: 1)" } } },
    [XS_P3DATA] = { "Mean, SD, Outliers, Compare", "Mean, SD, Outliers", 14, (field_t const[]){
        { "Data:", F_EXPR, D_NONE, 1, "Data: the values, commas\nbetween; or below, what the\nquestion gives", P3NONE },
        { "Frequency:", F_EXPR, D_NONE, 1, "Frequency: of each value, in\nthe same order", "(once each)" },
        { "n=", F_WHOLE, D_NONE, 1, "n: how many values", P3NONE },
        { "\xe5\x51x=", F_NUM, D_NONE, 1, "\xe5\x51x, \xe5\x51x" SQ ": the sums the question\ngives (or \xe5\x51(x-\xc2)" SQ " below)", P3NONE },
        { "\xe5\x51x" SQ "=", F_NUM, D_NONE, 1, NULL, P3NONE },
        { "\xe5\x51(x-\xc2)" SQ "=", F_NUM, D_NONE, 1, NULL, P3NONE },
        { "Mean=", F_NUM, D_NONE, 1, "Mean, SD: when the question\ngives them", "(empty: found)" },
        { "SD=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "Outlier:", F_CHOICE, D_NONE, 0, "Outlier: the question's own rule\nfor one", "Not asked|over 2 SD from the mean|over 3 SD from the mean|over 1.5 IQR past a quartile|over 1.5 IQR from the median" },
        { "Lower quartile=", F_NUM, D_NONE, 1, "Quartiles, median: when the\nquestion gives them", "(from data)" },
        { "Median=", F_NUM, D_NONE, 1, NULL, "(from data)" },
        { "Upper quartile=", F_NUM, D_NONE, 1, NULL, "(from data)" },
        { "Other mean=", F_NUM, D_NONE, 1, "Other: a second group, to\ncompare the two, in sentences", P3NONE },
        { "Other SD=", F_NUM, D_NONE, 1, NULL, P3NONE } } },
    [XS_P3MODEL] = { "Model: a Formula Given", "Model: Formula Given", 10, (field_t const[]){
        { "Formula:", F_EQ, D_NONE, 0, "Formula: as printed, with its\nconstant's letter, e.g.\n" THETA "=20(11-10e^(-kt))", NULL },
        { "Fact: time=", F_NUM, D_NONE, 1, "Fact: a time and the value then,\nto find the constant (k)", P3NONE },
        { "value then=", F_NUM, D_NONE, 1, NULL, P3NONE },
        { "Fact 2: time=", F_NUM, D_NONE, 1, "Fact 2: only with two letters\nto find (the start is time 0)", "(if given)" },
        { "value then=", F_NUM, D_NONE, 1, NULL, P3NONE },
        { "Value at time=", F_NUM, D_NONE, 1, NULL, P3NONE },
        { "Time for value=", F_NUM, D_NONE, 1, NULL, P3NONE },
        { "Within=", F_NUM, D_NONE, 1, "Within: the time until it is this\nclose to its limit (maximum or\nminimum)", P3NONE },
        { "Rate at time=", F_NUM, D_NONE, 1, NULL, P3NONE },
        ACCROW } },
    [XS_P3LDS] = { "Large Data Set: Cars", "Large Data Set", 1, (field_t const[]){
        { "About:", F_CHOICE, D_NONE, 0, "About: what the question asks", "What is in it|Why a claim may be wrong|Errors, blanks and zeros|Typical values|Sampling its cars" } } },
    /* V110FMPURE: Further Maths (x_further.h, x_further2.h) */
#define LAM "\xe6\x4a"
#define FNONE "(empty: none)"
#define MROWS "Each row, commas between:\n1,2 (empty: no more rows)"
    [XS_FZ] = { "Further: Complex Numbers", "Complex Numbers", 3, (field_t const[]){
        { "z=", F_EXPR, D_NONE, 0, "z: e.g. 2+\x7f\x50 (SHIFT 9), a+b\x7f\x50\nor 3e^(\x7f\x50\xe6\x4f/4)", NULL },
        { "w=", F_EXPR, D_NONE, 1, "w: the question's other number\n(empty: none)", FNONE },
        { "Find:", F_EXPR, D_NONE, 1, "Find: in Z and W (z* is\nConjg(Z)), e.g. Z/W", "(empty: modulus, argument)" } } },
    [XS_FZEQ] = { "Further: Complex Equation", "Complex Equation", 3, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 0, "Equation: in Z (z* as W), e.g.\nZ^6=-64 or 2Z+W=9+\x7f\x50", NULL },
        { "Known root=", F_EXPR, D_NONE, 1, "Known root: one the question\ngives, e.g. 1+2\x7f\x50", FNONE },
        { "2nd equation:", F_EQ, D_NONE, 1, "Two unknowns: Z and W in both\n(z* as U, w* as V): 2Z+V=5", FNONE } } },
    [XS_FPGON] = { "Further: Regular Polygon", "Regular Polygon", 3, (field_t const[]){
        { "Sides:", F_WHOLE, D_NONE, 0, "Sides: pentagon 5, hexagon 6,\noctagon 8", NULL },
        { "One corner=", F_EXPR, D_NONE, 0, "One corner: its complex number,\ne.g. 1 or 2+\x7f\x50 (SHIFT 9)", NULL },
        { "Centre=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" } } },
    [XS_FLOCI] = { "Further: Argand Diagram, Loci", "Argand Diagram, Loci", 2, (field_t const[]){
        { "Locus 1:", F_EQ, D_NONE, 0, "Locus: as printed, in Z, e.g.\nAbs(Z-2)=3 or Arg(Z+\x7f\x50)=\xe6\x4f/4\n(Abs(, Arg(: CATALOG)", NULL },
        { "Locus 2:", F_EQ, D_NONE, 1, "Locus 2: where they meet, or\nthe region that has both", FNONE } } },
    [XS_FMAT] = { "Further: Matrices", "Matrices", 8, (field_t const[]){
        { "Matrix M", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Row 1:", F_EXPR, D_NONE, 0, "Matrix M: " MROWS, NULL },
        { "Row 2:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Matrix N (empty: none)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Row 1:", F_EXPR, D_NONE, 1, "Matrix N: for MN and NM, or\na shape: (0,0),(1,0),(1,1)", FNONE },
        { "Row 2:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FPLANES] = { "Further: Three Planes", "Three Planes", 3, (field_t const[]){
        { "Plane 1:", F_EQ, D_NONE, 0, "Planes: as printed, in x, Y, Z,\nletters too: Kx+Y+2Z=3", NULL },
        { "Plane 2:", F_EQ, D_NONE, 0, NULL, NULL },
        { "Plane 3:", F_EQ, D_NONE, 0, NULL, NULL } } },
    [XS_FVEC] = { "Further: 3D Lines and Planes", "3D Lines and Planes", 9, (field_t const[]){
        { "Point A:", F_EXPR, D_NONE, 1, "Points: with commas,\ne.g. (1,0,-2)", FNONE },
        { "Point B:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Vector:", F_EXPR, D_NONE, 1, "Vector: e.g. (2,-1,3)\nor 2\x7f\x50-J+3K", FNONE },
        { "Line 1:", F_EXPR, D_NONE, 1, "Line: (3,1,2)+T(1,0,4) for " LAM ",\nor (x-1)/2=Y/3=Z as printed", FNONE },
        { "Line 2:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Plane 1:", F_EQ, D_NONE, 1, "Plane: in x, Y, Z, e.g.\n2x-Y+3Z=4", FNONE },
        { "Plane 2:", F_EQ, D_NONE, 1, NULL, FNONE },
        { "Point C:", F_EXPR, D_NONE, 1, "Point C: with A and B, their\nplane, normal and triangle", FNONE },
        { "sin or cos=", F_EXPR, D_NONE, 1, "To find a letter: the angle's\nsine (line and plane) or\ncosine, e.g. cos(60)", FNONE } } },
    [XS_FCROSS] = { "Further: Vector Product u\xa9v", "Vector Product", 4, (field_t const[]){
        { "u=", F_EXPR, D_NONE, 0, "u, v: with commas, letters\ntoo: (-2,1,2) or (A,0,1)", NULL },
        { "v=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "u\xa9v=", F_EXPR, D_NONE, 1, "u\xa9v: when the question gives\nit, to find the letters", FNONE },
        { "w=", F_EXPR, D_NONE, 1, "w: a third vector, for u.(v\xa9w),\nvolumes and u\xa9(v\xa9w)", FNONE } } },
    [XS_FPOLAR] = { "Further: Polar Curve", "Polar Curve", 3, (field_t const[]){
        { "r=", F_EXPR, D_NONE, 0, "r: in " THETA " (SHIFT 2), e.g.\n1+cos " THETA "; or the equation in\nx and Y as printed", NULL },
        { "From " THETA "=", F_NUM, D_NONE, 1, "From, To: the angles, in\nradians (empty: once round)", "(empty: 0)" },
        { "To " THETA "=", F_NUM, D_NONE, 1, NULL, "(empty: 2\xe6\x4f)" } } },
    [XS_FINDDIV] = { "Further: Induction, Divisible", "Proof: Divisible By", 2, (field_t const[]){
        { "Expression:", F_EXPR, D_NONE, 0, "Expression: in N (ALPHA 8),\ne.g. 8^N-3^N", NULL },
        { "Divisible by:", F_WHOLE, D_NONE, 0, NULL, NULL } } },
    [XS_FINDSUM] = { "Further: Induction, Sum", "Proof: Sum to n", 2, (field_t const[]){
        { "Term:", F_EXPR, D_NONE, 0, "Term: what is added up, in R\n(ALPHA 6), e.g. R(R+1)", NULL },
        { "Sum to n=", F_EXPR, D_NONE, 0, "Sum to n: the formula to\nprove, in N (ALPHA 8)", NULL } } },
    [XS_FINDMAT] = { "Further: Induction, Matrix", "Proof: Matrix Power", 8, (field_t const[]){
        { "Matrix M", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Row 1:", F_EXPR, D_NONE, 0, "Matrix M: " MROWS, NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Its nth power, to prove", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Row 1:", F_EXPR, D_NONE, 0, "The nth power: its rows, in N\n(ALPHA 8), e.g. 2^N,0", NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FINDSEQ] = { "Further: Induction, Sequence", "Proof: Sequence", 3, (field_t const[]){
        { "First term u" S1 "=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Next term=", F_EXPR, D_NONE, 0, "Next term: from U, the one\nbefore, e.g. 3U+2", NULL },
        { "nth term=", F_EXPR, D_NONE, 0, "nth term: the formula to\nprove, in N (ALPHA 8)", NULL } } },
    [XS_FINDDER] = { "Further: Induction, Derivative", "Proof: nth Derivative", 2, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "nth derivative=", F_EXPR, D_NONE, 0, "nth derivative: the formula to\nprove, in N (ALPHA 8) and x", NULL } } },
    [XS_FSUM] = { "Further: Sum of a Series", "Sum of a Series", 4, (field_t const[]){
        { "Term:", F_EXPR, D_NONE, 0, "Term: after the \xce\xa3, in R\n(ALPHA 6), e.g. 1/(R(R+2))", NULL },
        { "From r=", F_NUM, D_NONE, 1, "From, To: below and above\nthe \xce\xa3", "(empty: 1)" },
        { "To r=", F_EXPR, D_NONE, 1, NULL, "(empty: n)" },
        { "Sum passes=", F_NUM, D_NONE, 1, "Sum passes: a value, for the\nleast n that goes past it", "(for the least n)" } } },
    [XS_FCIS] = { "Further: Series C+\x7f\x50S", "Series C+\x7f\x50S", 3, (field_t const[]){
        { "Term:", F_EXPR, D_NONE, 0, "Term: of C or S, in R (from 0)\nand " THETA ", e.g. (1/2)^R cos(R" THETA ")", NULL },
        { "From r=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "To r=", F_EXPR, D_NONE, 1, "To r: the last term, e.g. N\n(empty: goes on for ever)", "(empty: infinity)" } } },
    [XS_FMAC] = { "Further: Maclaurin Series", "Maclaurin Series", 4, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Up to power=", F_WHOLE, D_NONE, 1, "Up to power: 2 for x" SQ "\n(empty: the first 3 terms)", "(empty: 3 terms)" },
        { "Estimate at x=", F_NUM, D_NONE, 1, "Estimate at x: its value there\nand the percentage error", FNONE },
        { "To estimate:", F_NUM, D_NONE, 1, "To estimate: \xe6\x7f" "5 or ln(1.1):\nfinds the x to use", FNONE } } },
    [XS_FROOTS] = { "Further: Roots of Polynomials", "Roots of Polynomials", 5, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 0, "Equation: in x or Z, letters\ntoo: x" CUBE "-4x" SQ "+7x+C=0", NULL },
        { "Its roots:", F_EXPR, D_NONE, 1, "Its roots: as the question\nwrites them: A,B,A+B", FNONE },
        { "New root:", F_EXPR, D_NONE, 1, "New root: one of the new\nequation's, e.g. 2A-1", FNONE },
        { "Find:", F_EXPR, D_NONE, 1, "Find: a sum over the roots A,\nB, C, e.g. 1/A+1/B+1/C", FNONE },
        { "Another fact:", F_EQ, D_NONE, 1, "Another fact: about the roots,\ne.g. A+B=4", FNONE } } },
    [XS_FDE] = { "Further: Differential Equation", "Differential Equation", 10, (field_t const[]){
        { "Letters:", F_CHOICE, D_NONE, 0, "Letters: the question's d?/d?", XS_DE_RATES },
        { "d" SQ "y/dx" SQ " \xa9", F_EXPR, D_NONE, 1, "What stands in front of each\nterm (1 for the term alone)", "(empty: not there)" },
        { "dy/dx \xa9", F_EXPR, D_NONE, 1, NULL, "(empty: not there)" },
        { "y \xa9", F_EXPR, D_NONE, 1, NULL, "(empty: not there)" },
        { "Right side=", F_EXPR, D_NONE, 1, "Right side: the terms without\nthem", "(empty: 0)" },
        { "When x=", F_NUM, D_NONE, 1, "The start values given\n(empty: general solution)", FNONE },
        { "y=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "dy/dx=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "For large x:", F_CHOICE, D_NONE, 0, "For large x: if it says what y\ndoes as x tends to infinity", "Not said|y goes to 0|y stays finite" },
        { "Value at x=", F_NUM, D_NONE, 1, "Value at: y there, with the\nstart values filled in", FNONE } } },
    [XS_FSYS] = { "Further: dx/dt and dy/dt", "dx/dt and dy/dt", 5, (field_t const[]){
        { "dx/dt=", F_EXPR, D_NONE, 0, "In x and Y, e.g. 3x-2Y\n(letters too: Kx-AY)", NULL },
        { "dy/dt=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "At t=0, x=", F_NUM, D_NONE, 1, "The start values given\n(empty: general solution)", FNONE },
        { "At t=0, y=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Values at t=", F_NUM, D_NONE, 1, "Values at t: x and y then", FNONE } } },
    [XS_FINT] = { "Further: Integral, Mean, Volume", "Integrals", 5, (field_t const[]){
        { "Find:", F_CHOICE, D_NONE, 0, "Find: what the question asks", "Integral|Mean value|Root mean square|Volume about x-axis|Volume about y-axis" },
        { "Function:", F_EXPR, D_NONE, 0, "Function: y in x (y-axis: or x\nin Y; its From, To: y values)", NULL },
        { "From=", F_NUM, D_NONE, 1, "From, To: the limits (To\nempty: infinity)", "(empty: +c)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: infinity)" },
        { "Its value:", F_NUM, D_NONE, 1, "Its value: when the question\ngives it, to find a letter", FNONE } } },
    [XS_FDM] = { "Further: de Moivre, sin 5" THETA, "de Moivre", 1, (field_t const[]){
        { "Express:", F_EXPR, D_NONE, 0, "Express: sin" CUBE THETA " (in multiple\nangles) or sin 5" THETA " (in powers)", NULL } } },
    [XS_FHYP] = { "Further: Hyperbolic Equation", "Hyperbolic Equation", 1, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 0, "Equation: as printed (cosh:\nCATALOG); an identity is proved", NULL } } },
    /* V200AQAFM: what AQA's 7367 has and MEI hasn't (x_aqafm.h, x_aqafm2.h) */
    [XS_FEIG] = { "Further: Eigenvalues, M=UDU\xe5\xca", "Eigenvalues", 13, (field_t const[]){
        { "Matrix M", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Row 1:", F_EXPR, D_NONE, 0, "Matrix M: " MROWS, NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "In front of M=", F_EXPR, D_NONE, 1, "In front of M: a fraction the\nquestion writes there, 1/5", "(empty: 1)" },
        { "Eigenvectors, if they are given", F_HEAD, D_NONE, 0, NULL, NULL },
        { "v" S1 ":", F_EXPR, D_NONE, 1, "Eigenvectors the question\ngives: 1,0,3 (then their " LAM ")", FNONE },
        { "its " LAM "=", F_EXPR, D_NONE, 1, "Its eigenvalue, when the\nquestion gives it", FNONE },
        { "v" S2 ":", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "its " LAM "=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "v\xe5\xd3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "its " LAM "=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Power n=", F_EXPR, D_NONE, 1, "Power: M to it, 5 or N\n(ALPHA 8)", FNONE } } },
    [XS_FDET] = { "Further: Factorise a Determinant", "Factorise Determinant", 3, (field_t const[]){
        { "Row 1:", F_EXPR, D_NONE, 0, "Its rows, commas between:\n1,A,A" SQ " (letters: ALPHA)", NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 0, NULL, NULL } } },
    [XS_FTRM] = { "Further: Transformation to Matrix", "Transformation Matrix", 7, (field_t const[]){
        { "It is a:", F_CHOICE, D_NONE, 0, "It is a: the transformation\nthe question describes", "Rotation about O|Reflection in y=x tan" THETA "|Reflection in y=mx|Enlargement|Stretch along x|Stretch along y|Shear, x-axis fixed|Shear, y-axis fixed|Rotation about x-axis|Rotation about y-axis|Rotation about z-axis|Reflection in x=0|Reflection in y=0|Reflection in z=0" },
        { "Angle, m, factor=", F_EXPR, D_NONE, 1, "The angle (as printed, " DEG " or\n\xe6\x4f), m, or the scale factor", "(empty: a reflection)" },
        { "Matrix M done before it", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Row 1:", F_EXPR, D_NONE, 1, "M: the matrix of a first\ntransformation, 1,2", FNONE },
        { "Row 2:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Ends at:", F_EXPR, D_NONE, 1, "Ends at: the image, (3,8), to\nfind where the point was", FNONE } } },
    [XS_FLIM] = { "Further: Limit, l'H\xe6\x15pital", "Limit", 3, (field_t const[]){
        { "By:", F_CHOICE, D_NONE, 0, "By: the method the question\nasks for", "l'H\xe6\x15pital's rule|Series (Maclaurin)" },
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what the limit is of,\ne.g. (1-cos x)/x" SQ, NULL },
        { "x tends to", F_EXPR, D_NONE, 1, NULL, "(empty: infinity)" } } },
    [XS_FINEQ] = { "Further: Inequality, |f(x)|", "Inequality", 5, (field_t const[]){
        { "Left side:", F_EXPR, D_NONE, 0, "Left side: a fraction, |x| (Abs)\nor a cubic in x", NULL },
        { "Sign:", F_CHOICE, D_NONE, 0, "Sign: as printed", "<|>|\x10|\x12" },
        { "Right side:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "From x=", F_EXPR, D_NONE, 1, "From, To: when the question\nsays 0\x10x\x10" "2\xe6\x4f", "(empty: every x)" },
        { "To x=", F_EXPR, D_NONE, 1, NULL, "(empty: every x)" } } },
    [XS_FRAT] = { "Further: Rational Function", "Rational Function", 2, (field_t const[]){
        { "y=", F_EXPR, D_NONE, 0, "y: the fraction in x, e.g.\n(x" SQ "+1)/(x-2)", NULL },
        { "Meets line y=", F_EXPR, D_NONE, 1, "Meets line: y=K for the range\n(turning points), or x+1", "(empty: K, the range)" } } },
    [XS_FCON] = { "Further: Conics, Asymptotes", "Conics", 7, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 0, "Equation: in x and Y, e.g.\nx" SQ "/9-Y" SQ "/4=1 or Y" SQ "=8x", NULL },
        { "Line:", F_EQ, D_NONE, 1, "Line: that meets or touches\nit, letters too: Y=Mx+C", FNONE },
        { "Moved by:", F_EXPR, D_NONE, 1, "Moved by: a translation, (2,-3)", FNONE },
        { "Matrix row 1:", F_EXPR, D_NONE, 1, "Matrix: the transformation of\nthe curve, its rows: 2,0", FNONE },
        { "Matrix row 2:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Second curve:", F_EQ, D_NONE, 1, "Second curve: to find what\nmoves the first to it", FNONE },
        { "Point on it:", F_EXPR, D_NONE, 1, "Point: for the tangent and the\nnormal there, (4,3) or\n(5cos T,3sin T)", FNONE } } },
    [XS_FARC] = { "Further: Arc Length, Surface", "Arc Length, Surface", 6, (field_t const[]){
        { "Find:", F_CHOICE, D_NONE, 0, "Find: what the question asks", "Arc length|Surface area about x-axis|Surface area about y-axis" },
        { "x=", F_EXPR, D_NONE, 1, "x: in T, for a parametric\ncurve (empty: y is in x)", "(empty: y=f(x))" },
        { "y=", F_EXPR, D_NONE, 1, "y: in x, or in T", "?" },
        { "From=", F_EXPR, D_NONE, 0, "From, To: of x, of T, or of " THETA, NULL },
        { "To=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "or polar r=", F_EXPR, D_NONE, 1, "r: in " THETA " (SHIFT 2), for a polar\ncurve (leave x and y empty)", FNONE } } },
    [XS_FRED] = { "Further: Reduction Formula I\xe5\xde", "Reduction Formula", 4, (field_t const[]){
        { "I\xe5\xde: \xe6\xbb of", F_EXPR, D_NONE, 0, "The function in x and N\n(ALPHA 8), e.g. x^N e^x", NULL },
        { "From=", F_EXPR, D_NONE, 0, "From, To: the limits", NULL },
        { "To=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Then n=", F_WHOLE, D_NONE, 1, "Then n: the one to work out", FNONE } } },
    [XS_FSIMP] = { "Further: Simpson's Rule", "Simpson, Mid-ordinate", 7, (field_t const[]){
        { "Rule:", F_CHOICE, D_NONE, 0, "Rule: the one the question\nnames", "Simpson's rule|Mid-ordinate rule" },
        { "y=", F_EXPR, D_NONE, 1, "y: the function in x (empty:\ntype its values below)", "(empty: y values)" },
        { "From=", F_EXPR, D_NONE, 0, "From, To: the limits", NULL },
        { "To=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Strips:", F_WHOLE, D_NONE, 1, "Strips, or ordinates (one\nmore than the strips)", FNONE },
        { "or ordinates:", F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "or its y values:", F_EXPR, D_NONE, 1, "The y values of a table, in\norder: 1.2,3.4,5", FNONE } } },
    [XS_FEUL] = { "Further: Euler's Method", "Euler's Method", 8, (field_t const[]){
        { "Method:", F_CHOICE, D_NONE, 0, "Method: the formula printed:\ny+hf(x,y), or that once and\nthen y\xe5\xde\xe5\xdc" S1 "+2hf(x,y)", "Euler|Euler, then mid-point|Second order d" SQ "y/dx" SQ "|Modified Euler, k1 and k2|Runge-Kutta, k1 to k4" },
        { "Equation: =", F_EXPR, D_NONE, 0, "dy/dx, or d" SQ "y/dx" SQ " for second\norder: in x, Y and D (dy/dx),\nwith ALPHA", NULL },
        { "x" S0 "=", F_NUM, D_NONE, 0, "x" S0 ", y" S0 ": the point it starts at", NULL },
        { "y" S0 "=", F_NUM, D_NONE, 0, NULL, NULL },
        { "h=", F_NUM, D_NONE, 0, "h: the step length", NULL },
        { "Find y at x=", F_NUM, D_NONE, 0, NULL, NULL },
        { "dy/dx at x" S0 "=", F_NUM, D_NONE, 1, "Second order: dy/dx at the\nstart, or y one step on", "(second order)" },
        { "or y" S1 "=", F_NUM, D_NONE, 1, NULL, "(second order)" } } },
    [XS_FOSC] = { "Further: Springs and Damping", "Oscillation, Damping", 12, (field_t const[]){
        { "Mass=", F_EXPR, D_NONE, 0, "Mass in kg, or a letter: M", NULL },
        { "Stiffness k=", F_EXPR, D_NONE, 1, "Stiffness: T=k\xa9" "e, or force\ntowards the centre \xf7 x", "(two strings: below)" },
        { "Resistance \xf7 v=", F_EXPR, D_NONE, 1, "Resistance: 4 for 4v newtons", "(empty: none)" },
        { "Other force=", F_EXPR, D_NONE, 1, "Other force: in T, along x\n(empty: none)", FNONE },
        { "At t=0 x=", F_EXPR, D_NONE, 1, "x: from the centre\n(equilibrium)", FNONE },
        { "At t=0 v=", F_EXPR, D_NONE, 1, "v: 0 when it is let go", FNONE },
        { "Two strings, A above C", F_HEAD, D_NONE, 0, NULL, NULL },
        { "Upper T\xf7" "e=", F_EXPR, D_NONE, 1, "Upper string: its tension \xf7\nits extension", FNONE },
        { "its length=", F_EXPR, D_NONE, 1, "Its natural length", FNONE },
        { "Lower T\xf7" "e=", F_EXPR, D_NONE, 1, "Lower string: its tension \xf7\nits extension", FNONE },
        { "its length=", F_EXPR, D_NONE, 1, "Its natural length", FNONE },
        { "A to C=", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FHFN] = { "Further: sinh, cosh, tanh", "Function Facts", 2, (field_t const[]){
        { "Function:", F_CHOICE, D_NONE, 0, "Function: its definition,\ngraph, range, derivative", "sinh|cosh|tanh|sech|cosech|coth|sinh\xe5\xca|cosh\xe5\xca|tanh\xe5\xca|sin\xe5\xca|cos\xe5\xca|tan\xe5\xca" },
        { "Of:", F_EXPR, D_NONE, 1, "Of: a value (ln 2), or x\n(empty: x)", "(empty: x)" } } },
    /* V200FMOPTS: the options of the other boards (x_fmopts.h, x_fmopts2.h) */
    [XS_FREC] = { "Further: Recurrence Relation", "Recurrence Relation", 6, (field_t const[]){
        { "Equation:", F_EQ, D_NONE, 0, "U is u\xe5\xde, V is u\xe5\xde\xe5\xdb" S1 ", W is u\xe5\xde\xe5\xdb" S2 ":\nW=5V-6U+N\n(T is u\xe5\xde\xe5\xdc" S1 ", S is u\xe5\xde\xe5\xdc" S2 ")", NULL },
        { "First n=", F_WHOLE, D_NONE, 1, "First n: of the first term the\nquestion gives", "(empty: 0)" },
        { "First term=", F_EXPR, D_NONE, 1, "First term, next term: the\nvalues given", "(empty: letters)" },
        { "Next term=", F_EXPR, D_NONE, 1, NULL, "(second order)" },
        { "Find u\xe5\xde for n=", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" },
        { "Least n to pass", F_NUM, D_NONE, 1, "Least n: the first term beyond\nthis value", "(empty: none)" } } },
    [XS_FSURF] = { "Further: Surface z=f(x,y)", "Surface z=f(x,y)", 6, (field_t const[]){
        { "Find:", F_CHOICE, D_NONE, 0, "Find: what the question asks", "Stationary points|Tangent plane, normal line|Section or contour|Points with a given normal" },
        { "Surface:", F_EQ, D_NONE, 0, "Surface: in x, Y, Z (ALPHA),\ne.g. Z=x" SQ "Y-3Y or\nx" SQ "+Y" SQ "-Z" SQ "=4", NULL },
        { "Point:", F_EXPR, D_NONE, 1, "Point: on the surface, (1,2,3)\nor its x and y (1,2)", "?" },
        { "Normal:", F_EXPR, D_NONE, 1, "Normal: the direction wanted,\n(2,1,-1); of a plane\n2x+y-z=3 it is (2,1,-1)", "?" },
        { "Section:", F_EQ, D_NONE, 1, "Section x=2 or Y=1;\ncontour Z=3", "?" },
        { "Change in x, y:", F_EXPR, D_NONE, 1, "Small changes: 0.1,-0.2 for\nthe change in z", "(empty: none)" } } },
    [XS_FGRP] = { "Further: Groups, Cayley Table", "Groups", 12, (field_t const[]){
        { "Group:", F_CHOICE, D_NONE, 0, "Group: how the question gives\nit", "Multiply mod n|Add mod n|Own rule a*b|Table typed in|Symmetries of a polygon|Pairs (x,y), add mod each" },
        { "n=", F_EXPR, D_NONE, 1, "n: of mod n, or the polygon's\nsides; for pairs one for each\nplace: 2,4", "(own rule: mod n, if any)" },
        { "Elements:", F_EXPR, D_NONE, 1, "Elements: commas between,\n1,2,4,7,8 (empty: all of\nthem)", "(empty: all)" },
        { "a*b=", F_EXPR, D_NONE, 1, "a*b: the rule, in A and B\n(ALPHA), A+B+2AB", "?" },
        { "Row 1:", F_EXPR, D_NONE, 1, "The table's rows, commas\nbetween, without the headers", "?" },
        { "Row 2:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 4:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 5:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 6:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 7:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 8:", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FBIN] = { "Further: Binary Operation a*b", "Binary Operation", 2, (field_t const[]){
        { "a*b=", F_EXPR, D_NONE, 0, "a*b: the rule for numbers, in\nA and B (ALPHA): A+B-AB", NULL },
        { "Leaves out:", F_EXPR, D_NONE, 1, "The number the set leaves out,\ne.g. 1", "(empty: all of them)" } } },
    [XS_FHCF] = { "Further: Euclid's Algorithm, HCF", "Euclid's Algorithm", 3, (field_t const[]){
        { "a=", F_EXPR, D_NONE, 0, "a, b: the two whole numbers,\nor in N: 7N+4 and 5N+3", NULL },
        { "b=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "ax+by=", F_WHOLE, D_NONE, 1, "ax+by: the other side of an\nequation to solve in whole\nnumbers", "(empty: the HCF)" } } },
    [XS_FMOD] = { "Further: Congruences, mod n", "Congruences, mod n", 6, (field_t const[]){
        { "Solve:", F_EQ, D_NONE, 0, "Solve: 7x=3 for 7x\xe6\xb2" "3 (mod n);\nx" SQ "=4 too", NULL },
        { "mod n=", F_WHOLE, D_NONE, 0, NULL, NULL },
        { "and:", F_EQ, D_NONE, 1, "and: a second one, a third,\ntrue at the same time", FNONE },
        { "mod n=", F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "and:", F_EQ, D_NONE, 1, NULL, FNONE },
        { "mod n=", F_WHOLE, D_NONE, 1, NULL, FNONE } } },
    [XS_FPOW] = { "Further: Remainders, Fermat", "Remainders, Fermat", 3, (field_t const[]){
        { "a=", F_WHOLE, D_NONE, 0, "The remainder when a to a power\nis divided by n", NULL },
        { "Power=", F_WHOLE, D_NONE, 1, NULL, "(empty: a's order only)" },
        { "Divided by n=", F_WHOLE, D_NONE, 0, "The last digit: 10; the last\ntwo digits: 100", NULL } } },
    [XS_FBASE] = { "Further: Number Bases", "Number Bases", 5, (field_t const[]){
        { "Number:", F_EXPR, D_NONE, 0, "Number: its digits (A to F\nare 10 to 15)", NULL },
        { "in base=", F_WHOLE, D_NONE, 1, NULL, "(empty: 10)" },
        { "Change to base=", F_WHOLE, D_NONE, 1, NULL, "(empty: 10)" },
        { "Then:", F_CHOICE, D_NONE, 0, "Then: a second number, in the\nsame base", "nothing|add|take away|multiply" },
        { "Second number:", F_EXPR, D_NONE, 1, NULL, "?" } } },
    [XS_FDIV] = { "Further: Divisibility, Digits", "Divisibility Tests", 2, (field_t const[]){
        { "Number:", F_EXPR, D_NONE, 0, "Number: a letter (ALPHA) for\neach digit not known: 53A7B2", NULL },
        { "Divided by=", F_WHOLE, D_NONE, 0, "Divided by: e.g. 9, 11 or 12", NULL } } },
    [XS_FCNT] = { "Further: Counting, Arrangements", "Counting", 6, (field_t const[]){
        { "Count:", F_CHOICE, D_NONE, 0, "Count: the one that fits the\nquestion", "Arrange in a row|Row, some together|Row, no two together|Round a circle|Choose some|Share into boxes|Divisible by, 1 to n" },
        { "How many:", F_EXPR, D_NONE, 1, "How many things, or a word with\nALPHA letters: LEVEL", "?" },
        { "Chosen/boxes=", F_WHOLE, D_NONE, 1, "How many are chosen, or how many\nboxes", "?" },
        { "The ones:", F_EXPR, D_NONE, 1, "The ones together, or apart:\nhow many, or the letters", "?" },
        { "Groups:", F_EXPR, D_NONE, 1, "Groups: 7,5 for 7 men and 5\nwomen; divisible by: 4,6", "(empty: one group)" },
        { "From each:", F_EXPR, D_NONE, 1, "From each: 2,3 for 2 men and 3\nwomen", "(with Groups)" } } },
    [XS_FTAY] = { "Further: Taylor Series", "Taylor Series", 4, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): the function", NULL },
        { "About x=", F_EXPR, D_NONE, 0, "About: in powers of (x-a), or\nnear x=a", NULL },
        { "Up to power=", F_WHOLE, D_NONE, 1, "Up to: 3 for the term in\n(x-a)" CUBE, "(empty: 3)" },
        { "Estimate at x=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" } } },
    [XS_FDSR] = { "Further: Series Solution of a DE", "Series Solution", 7, (field_t const[]){
        { "d" SQ "y/dx" SQ "=", F_EXPR, D_NONE, 1, "d" SQ "y/dx" SQ ": in x, Y and D\n(ALPHA) for dy/dx: xD-2Y", "(first order: below)" },
        { "or dy/dx=", F_EXPR, D_NONE, 1, "dy/dx: in x and Y", FNONE },
        { "x" S0 "=", F_EXPR, D_NONE, 0, "The values given at the start:\nx, y and dy/dx there", NULL },
        { "y" S0 "=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "dy/dx there=", F_EXPR, D_NONE, 1, NULL, "(for d" SQ "y/dx" SQ ")" },
        { "Up to power=", F_WHOLE, D_NONE, 1, NULL, "(empty: 3)" },
        { "Estimate y at x=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" } } },
    [XS_FLBN] = { "Further: Leibnitz's Theorem", "Leibnitz's Theorem", 3, (field_t const[]){
        { "u=", F_EXPR, D_NONE, 0, "u, v: y is u\xa9v. The power of\nx is best as v:\nu=e^(3x), v=x" SQ, NULL },
        { "v=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Derivative n=", F_WHOLE, D_NONE, 1, "n: which derivative, e.g. 5", "(empty: the nth)" } } },
    [XS_FTAN] = { "Further: t=tan(x/2) Substitution", "t=tan(x/2)", 3, (field_t const[]){
        { "Solve or \xe6\xbb:", F_EXPR, D_NONE, 0, "An equation 3sin x+4cos x=2,\nan identity to prove, or a\nfunction to integrate", NULL },
        { "From=", F_EXPR, D_NONE, 1, "From, To: the interval, or the\nlimits of the integral", "(empty: none)" },
        { "To=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" } } },
    [XS_FDSB] = { "Further: DE by a Substitution", "DE by a Substitution", 11, (field_t const[]){
        { "d" SQ "y/dx" SQ " times", F_EXPR, D_NONE, 1, "What stands in front of\nd" SQ "y/dx" SQ ", dy/dx and y, and the\nother side: all in x", "(empty: 0)" },
        { "dy/dx times", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "y times", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "or dy/dx=", F_EXPR, D_NONE, 1, "or dy/dx: in x and Y (ALPHA -)", FNONE },
        { "Substitution:", F_EQ, D_NONE, 0, "Substitution: x=e^T, Y=xZ,\nZ=1/Y, Z=x+Y ...\n(T, Y, Z: ALPHA)", NULL },
        { "x" S0 "=", F_EXPR, D_NONE, 1, "The values given (empty: the\ngeneral solution)", FNONE },
        { "y" S0 "=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "dy/dx there=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "x" S1 "=", F_EXPR, D_NONE, 1, "Or y at a second x, when dy/dx\nis not given", FNONE },
        { "y" S1 "=", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FCH] = { "Further: Cayley-Hamilton Theorem", "Cayley-Hamilton", 4, (field_t const[]){
        { "Row 1:", F_EXPR, D_NONE, 0, "Matrix M: " MROWS, NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "M to the power", F_WHOLE, D_NONE, 1, "The power wanted, 4 or -2\n(M\xe5\xca is always found)", "(empty: M\xe5\xca)" } } },
    [XS_FWPL] = { "Further: w=f(z), w-Plane", "w=f(z)", 3, (field_t const[]){
        { "w=", F_EXPR, D_NONE, 0, "w: in Z (ALPHA) and \x7f\x50:\n(Z+\x7f\x50)/(Z-1)", NULL },
        { "z is on:", F_EQ, D_NONE, 0, "z is on: Abs(Z)=2, Abs(Z-1)=1,\nx=2 or Y=x", NULL },
        { "Region has z=", F_EXPR, D_NONE, 1, "A point of the region, for the\nregion it goes to: 0 for the\ninside of |z|=2", "(empty: the curve only)" } } },
    [XS_FDIR] = { "Further: Direction Cosines", "Direction Cosines", 4, (field_t const[]){
        { "Vector:", F_EXPR, D_NONE, 1, "Vector: (2,-1,3), for a line its\ndirection", "(or the angles)" },
        { "Angle with x-axis=", F_EXPR, D_NONE, 1, "Or the angles with the axes, in\ndegrees: two of them give the\nthird", FNONE },
        { "Angle with y-axis=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Angle with z-axis=", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FCNB] = { "Further: Conic from its Focus", "Find a Conic", 7, (field_t const[]){
        { "Curve:", F_CHOICE, D_NONE, 0, "Curve: its centre at O, its\nfocus on the x-axis", "Ellipse|Hyperbola|Parabola y" SQ "=4ax" },
        { "a=", F_EXPR, D_NONE, 1, "Two of these rows (a parabola:\none). x" SQ "/a" SQ "+y" SQ "/b" SQ "=1:\na, b go with x, y", FNONE },
        { "b=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Eccentricity e=", F_EXPR, D_NONE, 1, "e: less than 1 for an ellipse,\nmore for a hyperbola", FNONE },
        { "Focus: x=", F_EXPR, D_NONE, 1, "Focus: 4 for (4,0) or\nfoci (\xe5\xbe" "4,0)", FNONE },
        { "Directrix: x=", F_EXPR, D_NONE, 1, "Directrix: 9 for the line x=9", FNONE },
        { "Asymptote: y=x\xa9", F_EXPR, D_NONE, 1, "Asymptote (hyperbola): 3/4 for\ny=\xe5\xbe" "3/4 x", FNONE } } },
    /* Numerical Methods (x_fnum.h) */
    [XS_NITR] = { "Further: Root by Iteration", "Root by Iteration", 7, (field_t const[]){
        { "Method:", F_CHOICE, D_NONE, 0, "Method: the one the question\nnames", "Bisection|False position|Secant|Fixed point x=g(x)|Newton-Raphson|Relaxation of x=g(x)" },
        { "f(x) or g(x)=", F_EXPR, D_NONE, 0, "f(x): from f(x)=0\n(x=g(x): type g(x))", NULL },
        { "x" S0 "=", F_NUM, D_NONE, 0, "x" S0 ", x" S1 ": the values to start with\n(a and b of the interval)", NULL },
        { "x" S1 "=", F_NUM, D_NONE, 1, NULL, "?" },
        { "Steps=", F_WHOLE, D_NONE, 1, "Steps: how many times", "(empty: until it settles)" },
        { LAM "=", F_NUM, D_NONE, 1, LAM ": x" "\xe5\xde\xe5\xdb" S1 "=(1-" LAM ")x\xe5\xde+" LAM "g(x\xe5\xde)", "(empty: the best one)" },
        { "Decimal places=", F_NUM, D_NONE, 1, "Decimal places wanted: 3, or\nthe greatest error: 0.001", "(empty: 5)" } } },
    [XS_NSEQ] = { "Further: Ratio of Differences", "Ratio of Differences", 2, (field_t const[]){
        { "Values:", F_EXPR, D_NONE, 0, "Values: the approximations in\norder, commas between", NULL },
        { "Ratio=", F_NUM, D_NONE, 1, "Ratio: the one to extrapolate\nwith, 1/4 for the trapezium\nrule", "(empty: from the values)" } } },
    [XS_NQUA] = { "Further: Midpoint, Trapezium", "M, T and S Rules", 7, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the function to\nintegrate, or its M and T\nvalues below", "(or M and T below)" },
        { "From=", F_NUM, D_NONE, 1, NULL, "?" },
        { "To=", F_NUM, D_NONE, 1, NULL, "?" },
        { "First n=", F_WHOLE, D_NONE, 1, "First n: how many strips to\nbegin with", "(empty: 1)" },
        { "Times doubled=", F_WHOLE, D_NONE, 1, NULL, "(empty: 3)" },
        { "T given:", F_EXPR, D_NONE, 1, "T, M given: the trapezium and\nmid-point values, commas\nbetween (or only T)", FNONE },
        { "M given:", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_NDIF] = { "Further: dy/dx by Differences", "dy/dx by Differences", 6, (field_t const[]){
        { "Method:", F_CHOICE, D_NONE, 0, NULL, "Forward difference|Central difference" },
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the function, or its\nvalues below", "(or values below)" },
        { "At x=", F_NUM, D_NONE, 0, NULL, NULL },
        { "h=", F_NUM, D_NONE, 0, "h: the step", NULL },
        { "Times halved=", F_WHOLE, D_NONE, 1, NULL, "(empty: 3)" },
        { "Values of f:", F_EXPR, D_NONE, 1, "Values: f(x),f(x+h), or\nf(x-h),f(x+h) for central", FNONE } } },
    [XS_NPOL] = { "Further: Polynomial by Points", "Polynomial by Points", 5, (field_t const[]){
        { "Method:", F_CHOICE, D_NONE, 0, "Newton's: x in equal steps", "Newton (equal steps)|Lagrange (any steps)" },
        { "Values of x:", F_EXPR, D_NONE, 0, "Values: commas between,\n0,1,2,3", NULL },
        { "Values of f:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Estimate at x=", F_EXPR, D_NONE, 1, "x: one value, or some with\ncommas", "(empty: none)" },
        { "Up to degree=", F_WHOLE, D_NONE, 1, "Up to degree: 2 for a quadratic\n(Newton's only)", "(empty: all)" } } },
    [XS_NERR] = { "Further: Relative Error", "Errors", 8, (field_t const[]){
        { "Find:", F_CHOICE, D_NONE, 0, "Find: what the question is\nabout", "Error of a value|Rounding or chopping|Error in f(x)" },
        { "Exact=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "Approximate=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "Decimal places=", F_WHOLE, D_NONE, 1, NULL, "?" },
        { "Numbers added=", F_WHOLE, D_NONE, 1, "How many rounded numbers are\nadded up", "(empty: 1)" },
        { "f(x)=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "x=", F_NUM, D_NONE, 1, "x and the most it can be out by:\n2.5 and 0.05", "?" },
        { "Error in x=", F_NUM, D_NONE, 1, NULL, "?" } } },
    /* V110FMSTATS: Further Maths, statistics (x_fstats.h) */
#define SMPL \
        { "Data:", F_EXPR, D_NONE, 1, "Data: the values, commas\nbetween: 1.2,3.4 (or fill in\nwhat the question gives)", FNONE }, \
        { "Second data:", F_EXPR, D_NONE, 1, "Second data: with pairs, the\nother value of each pair, in\nthe same order", "(no pairs)" }, \
        { "n=", F_WHOLE, D_NONE, 1, "n: how many in the sample", "(empty: from data)" }, \
        { "Mean=", F_NUM, D_NONE, 1, "Mean, SD: of the sample, when\nthe question gives them", "(empty: from data)" }, \
        { "SD=", F_NUM, D_NONE, 1, "SD: the standard deviation\n(a variance v: type \xe6\x7fv)", "(empty: from data)" }, \
        { "\xe5\x51x=", F_NUM, D_NONE, 1, "\xe5\x51x, \xe5\x51x" SQ ": the sums, when the\nquestion gives them", FNONE }, \
        { "\xe5\x51x" SQ "=", F_NUM, D_NONE, 1, NULL, FNONE }
#define H1ROW "<|>|\x11"
#define RELS "at least|exactly|at most|more than|fewer than"
    [XS_FCI] = { "Further: Confidence Interval", "Confidence Interval", 15, (field_t const[]){
        SMPL,
        { "SD is:", F_CHOICE, D_NONE, 0, "SD is: from the sample, or the\nwhole population's (known \xe6\x51)", "of the sample|the population's \xe6\x51" },
        { "Population:", F_CHOICE, D_NONE, 0, "Population: does the question\nsay it is Normal?", "not said|Normal" },
        { "Level %=", F_NUM, D_NONE, 1, NULL, "(empty: 95)" },
        { "\xe5\xbe" "=", F_NUM, D_NONE, 1, "\xe5\xbe" ": the software's interval is\nmean \xe5\xbe" " this (fill in Mean too)", FNONE },
        { "Claimed=", F_NUM, D_NONE, 1, "Claimed: the value; is it in the\ninterval?", FNONE },
        { "Lower end=", F_NUM, D_NONE, 1, "Lower, Upper end: the interval\nwhen it is given, to find the\nmean and SD (or n)", FNONE },
        { "Upper end=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Width at most=", F_NUM, D_NONE, 1, "Width at most: the smallest n\nfor an interval this narrow", FNONE } } },
    [XS_FMEAN] = { "Further: t Test, Wilcoxon Test", "t Test, Wilcoxon Test", 13, (field_t const[]){
        SMPL,
        { "H0: mean, median=", F_NUM, D_NONE, 0, "H0: the value to test (pairs:\n0, no difference)", NULL },
        { "H1:", F_CHOICE, D_NONE, 0, "H1: < less, > exceeds, more,\n\x11 different", H1ROW },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL },
        { "Test:", F_CHOICE, D_NONE, 0, "Test: the question's, or found\nfrom the plot and p-value below\n(neither given: t test)", "which one?|t test|Normal (z) test|Wilcoxon test" },
        { "p-value=", F_NUM, D_NONE, 1, "p-value: of the test for\nNormality (Kolmogorov-Smirnov)", FNONE },
        { "Normal plot:", F_CHOICE, D_NONE, 0, "Normal probability plot: are\nits points nearly in a line?", "not given|nearly straight|not straight" } } },
    [XS_FCHI] = { "Further: Association, \xe6\x56" SQ " Test", "Association: \xe6\x56" SQ " Test", 7, (field_t const[]){
        { "Row 1:", F_EXPR, D_NONE, 0, "The table's rows, commas\nbetween, without the totals:\n12,11", NULL },
        { "Row 2:", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Row 3:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 4:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 5:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Row 6:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL } } },
    [XS_FGOF] = { "Further: Goodness of Fit, \xe6\x56" SQ, "Goodness of Fit: \xe6\x56" SQ, 8, (field_t const[]){
        { "Observed:", F_EXPR, D_NONE, 0, "Observed: how many of each,\ncommas between: 12,30,8", NULL },
        { "Model:", F_CHOICE, D_NONE, 0, "Model: the distribution the\nquestion asks about", "all equally likely|proportions typed|expected typed|binomial|Poisson|geometric" },
        { "Its numbers:", F_EXPR, D_NONE, 1, "Its numbers: the proportions,\nprobabilities or expected\nfrequencies, commas between", "(typed only)" },
        { "First x=", F_WHOLE, D_NONE, 1, "First x: the x of the first\nobserved number", "(empty: 0, geometric 1)" },
        { "n=", F_WHOLE, D_NONE, 1, "n: of B(n, p), the tries in\neach go", "(binomial only)" },
        { "p, or mean=", F_NUM, D_NONE, 1, "p, or mean: when the question\ngives it", "(from data)" },
        { "Last class:", F_CHOICE, D_NONE, 0, "Last class: 5 or more, or 5\nonly", "that value or more|that value only" },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL } } },
    [XS_FREG] = { "Further: r and Regression Line", "r and Regression Line", 13, (field_t const[]){
        { "n=", F_WHOLE, D_NONE, 1, "n: how many pairs", "(empty: from data)" },
        { "\xe5\x51x=", F_NUM, D_NONE, 1, "The sums (summary statistics)\nthe question gives, or the data\nbelow", FNONE },
        { "\xe5\x51y=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "\xe5\x51x" SQ "=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "\xe5\x51y" SQ "=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "\xe5\x51xy=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "x data:", F_EXPR, D_NONE, 1, "x, y data: commas between, y\nin the same order as x", FNONE },
        { "y data:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Estimate y at x=", F_NUM, D_NONE, 1, "Estimate: from the line", "(none)" },
        { "Estimate x at y=", F_NUM, D_NONE, 1, NULL, "(none)" },
        { "Residual at:", F_EXPR, D_NONE, 1, "Residual: a point of the data,\ne.g. 3,7.2", FNONE },
        { "H1: \xe6\x50", F_CHOICE, D_NONE, 0, "H1: <0 negative, >0 positive,\n\x11" "0 any correlation", "<0|>0|\x11" "0" },
        { "Level %=", F_NUM, D_NONE, 1, "Level: of the hypothesis test\nof r, e.g. 5", "(empty: no test)" } } },
    [XS_FRSS] = { "Further: RSS, Line from Sxx", "Sxx, Sxy and RSS", 11, (field_t const[]){
        { "n=", F_WHOLE, D_NONE, 1, "What the question gives; the\nrest empty", FNONE },
        { "Mean of x=", F_NUM, D_NONE, 1, "The means: to find the line", FNONE },
        { "Mean of y=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Sxx=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Syy=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Sxy=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "The line y=", F_EXPR, D_NONE, 1, "If it is given: 3.1+0.7x", FNONE },
        { "RSS=", F_NUM, D_NONE, 1, "RSS: residual sum of squares", FNONE },
        { "r=", F_NUM, D_NONE, 1, "r: the correlation coefficient", FNONE },
        { "Estimate y at x=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Residual at:", F_EXPR, D_NONE, 1, "Residual: a point of the data,\ne.g. 3,7.2", FNONE } } },
    [XS_FEST] = { "Further: Estimate from a Line", "Estimate from a Line", 6, (field_t const[]){
        { "Line:", F_EQ, D_NONE, 0, "Line: the regression line as\nprinted, y=-10.26x+1013", NULL },
        { "r" SQ "=", F_NUM, D_NONE, 1, "r" SQ " or r: as printed", FNONE },
        { "r=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Estimate at:", F_EXPR, D_NONE, 0, "Estimate at: the values given,\ncommas between: 5,-4", NULL },
        { "Data from=", F_NUM, D_NONE, 1, "Data from, to: the first and\nlast point on the diagram\n(is the estimate inside?)", FNONE },
        { "Data to=", F_NUM, D_NONE, 1, NULL, FNONE } } },
    [XS_FSPEAR] = { "Further: Spearman's Rank Test", "Spearman's Rank Test", 6, (field_t const[]){
        { "x data:", F_EXPR, D_NONE, 1, "x, y data: the values or their\nranks, commas between, in the\nsame order", FNONE },
        { "y data:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "rs=", F_NUM, D_NONE, 1, "rs: Spearman's coefficient when\nthe question gives it (and n)", "(empty: from data)" },
        { "n=", F_WHOLE, D_NONE, 1, NULL, "(empty: from data)" },
        { "H1:", F_CHOICE, D_NONE, 0, "H1: < negative, > positive,\n\x11 any association", H1ROW },
        { "Level %=", F_NUM, D_NONE, 1, "Level: of the hypothesis test,\ne.g. 5", "(empty: no test)" } } },
    [XS_FLIN] = { "Further: Total of Normal Values", "Normal Values Added", 16, (field_t const[]){
        { "Each is:", F_CHOICE, D_NONE, 0, "Each is: Normally distributed,\nor not said and n is large\n(Central Limit Theorem)", "Normal|not Normal, n large" },
        { "Find:", F_CHOICE, D_NONE, 0, "Find: what the probability is\nabout", "total A+B+C|A less than B+C|mean of A's sample" },
        { "Mean, SD of A:", F_EXPR, D_NONE, 0, "Mean, SD: with a comma, 3.1,0.03\nor as the question has it:\nN(25,4) B(9,0.3) Po(3) U(0,6)", NULL },
        { "How many A=", F_NUM, D_NONE, 1, "How many: 10 sheets, or the 10\nin 10A (-2 for the 2 in X-2Y)", "(empty: 1)" },
        { "Mean, SD of B:", F_EXPR, D_NONE, 1, "B, C, D: other kinds of item", "(none)" },
        { "How many B=", F_NUM, D_NONE, 1, NULL, "(empty: 1)" },
        { "Mean, SD of C:", F_EXPR, D_NONE, 1, NULL, "(none)" },
        { "How many C=", F_NUM, D_NONE, 1, NULL, "(empty: 1)" },
        { "Mean, SD of D:", F_EXPR, D_NONE, 1, NULL, "(none)" },
        { "How many D=", F_NUM, D_NONE, 1, NULL, "(empty: 1)" },
        { "They are:", F_CHOICE, D_NONE, 0, "They are: 10 different items,\nor one item cut, repeated or\nmultiplied", "separate items|one item, times it" },
        { "From=", F_NUM, D_NONE, 1, "From, To: at least 9.4 is From,\nless than 31 is To", FNONE },
        { "To=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Probability=", F_NUM, D_NONE, 1, "Probability: given, to find the\nvalue with it below (0.5: the\nmedian)", FNONE },
        { "Mean of n=", F_WHOLE, D_NONE, 1, "Mean of n: the mean of this\nmany values of the total", FNONE },
        { "Exactly=", F_NUM, D_NONE, 1, "Exactly: P(total=5), when they\nare all counts: B(6,0.4) Po(3)", FNONE } } },
    [XS_FUNIF] = { "Further: Uniform Distribution", "Uniform Distribution", 15, (field_t const[]){
        { "X is:", F_CHOICE, D_NONE, 0, "X is: any number from a to b,\nor whole numbers only (a die)", "continuous|whole numbers" },
        { "a=", F_EXPR, D_NONE, 0, "a, b: the smallest and largest\nvalue: [a, b]", NULL },
        { "b=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "X from=", F_NUM, D_NONE, 1, "X from, to: for a probability", FNONE },
        { "X to=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Split at=", F_NUM, D_NONE, 1, "Split at: two values of X, one\nless than this, the other\ngreater", FNONE },
        { "Values added=", F_WHOLE, D_NONE, 1, "Values added: T is the sum of\nthis many values", "(empty: 1)" },
        { "Mean of n=", F_WHOLE, D_NONE, 1, "Mean of n: the mean of this\nmany values (of T, or X)", FNONE },
        { "Mean from=", F_NUM, D_NONE, 1, "Mean from, to: P(Y>26) is from\n26", FNONE },
        { "Mean to=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "P: X<", F_EXPR, D_NONE, 1, "P(X<...), P(X>...): with letters\ntoo, e.g. (N+25)/2", FNONE },
        { "P: X>", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Split: values=", F_WHOLE, D_NONE, 1, "Split at, with more values: 3\nrolls, 1 of them below it and\n2 above", "(empty: 2)" },
        { "how many below=", F_WHOLE, D_NONE, 1, NULL, "(empty: 1)" },
        { "SDs from mean=", F_NUM, D_NONE, 1, "SDs from mean: P(X is further\nthan this many SDs from it);\n1/2 for 2(X-" MU ")" DIV "\xe6\x51>1", FNONE } } },
    [XS_FPDF] = { "Further: pdf f(x), cdf F(x)", "pdf f(x), cdf F(x)", 18, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the probability density\nfunction f(x), or the\ncumulative one F(x)", "f(x), the pdf|F(x), the cdf" },
        { "Function=", F_EXPR, D_NONE, 0, "Its part that is not 0 or 1, in\nx, letters too: K(4-x)", NULL },
        { "From x=", F_EXPR, D_NONE, 0, "From, to: where that part\napplies", NULL },
        { "To x=", F_EXPR, D_NONE, 1, NULL, "(empty: no end)" },
        { "Next part=", F_EXPR, D_NONE, 1, "Next part: when it has another\nformula from there on", FNONE },
        { "To x=", F_EXPR, D_NONE, 1, NULL, "(empty: no end)" },
        { "Next part=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "To x=", F_EXPR, D_NONE, 1, NULL, "(empty: no end)" },
        { "E(X) given=", F_EXPR, D_NONE, 1, "E(X): when it is given, to find\ntwo letters", FNONE },
        { "Check median=", F_NUM, D_NONE, 1, "Check: verify that the median\nis this", FNONE },
        { "P: x from=", F_EXPR, D_NONE, 1, "P: a probability, P(1<X<2)", FNONE },
        { "P: x to=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Find E of:", F_EXPR, D_NONE, 1, "Find E of: e.g. 1/x or x" SQ, FNONE },
        { "Letter is=", F_EXPR, D_NONE, 1, "Letter is: its value, when\nthe question gives one later\n(empty: answers with it in)", FNONE },
        { "Given P(X<k): k=", F_EXPR, D_NONE, 1, "When a probability is given to\nfind the letters: P(X<k)=p\n(two of them: 1,2.5)", FNONE },
        { "p=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Exact values x=", F_EXPR, D_NONE, 1, "Part discrete: X can also be\nexactly these, commas between:\n0,10, each with its own P", FNONE },
        { "their P=", F_EXPR, D_NONE, 1, NULL, FNONE } } },
    [XS_FDRV] = { "Further: Discrete X: E, Var", "Discrete X: E, Var", 9, (field_t const[]){
        { "Values of x:", F_EXPR, D_NONE, 0, "Values of x: commas between,\n0,1,2,3", NULL },
        { "P(X=x):", F_EXPR, D_NONE, 0, "P(X=x): one for each x, commas\nbetween, letters too; or the\nformula in x: Kx(5-x)", NULL },
        { "E(X) given=", F_EXPR, D_NONE, 1, "E(X): when it is given, to find\nthe letters", FNONE },
        { "New variable:", F_EXPR, D_NONE, 1, "New variable: in x, e.g. 3x-2", FNONE },
        { "Values added=", F_WHOLE, D_NONE, 1, "Values added: the sum of this\nmany values of X", FNONE },
        { "Letter is=", F_EXPR, D_NONE, 1, "Letter is: its value, when\nthe question gives one later", FNONE },
        { "X from=", F_NUM, D_NONE, 1, "X from, to: for a probability", FNONE },
        { "X to=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Given X>", F_NUM, D_NONE, 1, "Given X>: P(X from..to | X > this)\nE.g. this = E(X)", FNONE } } },
    [XS_FPOIS] = { "Further: Poisson Distribution", "Poisson Distribution", 14, (field_t const[]){
        { "Mean=", F_NUM, D_NONE, 1, "Mean: the average rate (or n\nand p of a binomial)", "(empty: found)" },
        { "SD=", F_NUM, D_NONE, 1, "SD: when it is given and not\nthe mean (variance v: \xe6\x7fv)", FNONE },
        { "n=", F_WHOLE, D_NONE, 1, "n, p: for a binomial with n\nlarge and p small", FNONE },
        { "p=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Times as long=", F_NUM, D_NONE, 1, "Times as long: 5 for 5 days\nwhen the mean is for 1 day", "(empty: 1)" },
        { "Add mean=", F_NUM, D_NONE, 1, "Add mean: another independent\nPoisson variable's", FNONE },
        { "Find P(X...) for (empty: none)", F_HEAD, D_NONE, 0, NULL, NULL },
        { "X=", F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "X" LE, F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "X<", F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "X" GE, F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "X>", F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "From a=", F_WHOLE, D_NONE, 1, "From a to b: both included", FNONE },
        { "to b=", F_WHOLE, D_NONE, 1, NULL, FNONE } } },
    [XS_FGEO] = { "Further: First or rth Success", "First or rth Success", 8, (field_t const[]){
        { "p=", F_NUM, D_NONE, 1, "p: the probability of success\neach time (55%: 0.55)", "(empty: found)" },
        { "Success no.=", F_WHOLE, D_NONE, 1, "Success no.: 1 for the first\ntime, 5 for the fifth time", "(empty: 1)" },
        { "On try no.=", F_WHOLE, D_NONE, 1, "On try no.: it happens on\nexactly this try", FNONE },
        { "Tries >", F_WHOLE, D_NONE, 1, "Tries needed: more than, at\nmost, or at least this many\n(none in the first 3: >3)", FNONE },
        { "Tries " LE, F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "Tries " GE, F_WHOLE, D_NONE, 1, NULL, FNONE },
        { "Probability=", F_NUM, D_NONE, 1, "Probability: of that try, when\nit is given, to find p", FNONE },
        { "p is the:", F_CHOICE, D_NONE, 0, "p is the: two values can fit;\nthe question says which", "not said|smaller one|larger one" } } },
    [XS_FGROUP] = { "Further: Several People, Tries", "Several People, Tries", 8, (field_t const[]){
        { "One of them:", F_CHOICE, D_NONE, 0, "One of them: a person with n\ntries, a Poisson count, or a\nprobability already found", "has n tries|has a mean (Poisson)|has probability p" },
        { "Tries each=", F_WHOLE, D_NONE, 1, "Tries each: n, how many times\neach one tries", "(binomial only)" },
        { "p (or mean)=", F_NUM, D_NONE, 0, "p: the probability for each\ntry", NULL },
        { "Counts if:", F_CHOICE, D_NONE, 0, "Counts if: at least once is at\nleast 1", RELS },
        { "this many=", F_WHOLE, D_NONE, 1, NULL, "(empty: 1)" },
        { "How many people=", F_WHOLE, D_NONE, 0, "How many people, days, boxes...", NULL },
        { "Find P of:", F_CHOICE, D_NONE, 0, "Find P of: no more than 2 of\nthem is at most 2", "at most|exactly|at least|more than|fewer than" },
        { "this many people=", F_WHOLE, D_NONE, 0, NULL, NULL } } },
    [XS_FSIM] = { "Further: Simulation, Estimate P", "Simulation", 2, (field_t const[]){
        { "Number " LE "t:", F_WHOLE, D_NONE, 0, "Number: from the spreadsheet's\ncolumn, beside the value asked", NULL },
        { "Rows in all:", F_WHOLE, D_NONE, 0, "Rows in all: how many times it\nwas simulated, e.g. 100", NULL } } },
    [XS_FPTEST] = { "Further: Test, Type I and II", "Test, Type I and II", 12, (field_t const[]){       /* V200AQAFM */
        { "Test of:", F_CHOICE, D_NONE, 0, "Test of: what H0 is about", "Poisson mean \xe6\x4a|Binomial p|Normal mean \xe6\x4b|\xe6\x56" SQ ": its value given|p, tries until a success" },
        { "H0: value=", F_NUM, D_NONE, 1, "H0: its value if nothing has\nchanged (\xe6\x56" SQ ": leave empty)", "(\xe6\x56" SQ ": none)" },
        { "H1:", F_CHOICE, D_NONE, 0, "H1: < less, > exceeds, more,\n\x11 different", H1ROW },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL },
        { "Observed=", F_NUM, D_NONE, 1, "Observed: the number counted,\nor the sample's mean", FNONE },
        { "n (or times)=", F_NUM, D_NONE, 1, "n: tries, sample; Poisson: times\nas long; \xe6\x56" SQ ": degrees of\nfreedom; or which success", "(Poisson: 1)" },
        { "SD=", F_NUM, D_NONE, 1, "SD: the population's (a\nvariance v: \xe6\x7fv)", "(normal mean only)" },
        { "True value=", F_NUM, D_NONE, 1, "True value: what it really is,\nfor Type II and the power", FNONE },
        { "Region:", F_CHOICE, D_NONE, 0, "Region: when the question gives\nthe critical region", "find it|X" LE "c|X" GE "c|X" LE "c or X" GE "d" },
        { "c=", F_NUM, D_NONE, 1, "c, d: the ends of the region\nthe question gives", FNONE },
        { "d=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "P(Type II)=", F_NUM, D_NONE, 1, "P(Type II): the most it may be,\nto find the sample's size n", "(to find n)" } } },
    [XS_FEXPO] = { "Further: Exponential Distribution", "Exponential", 9, (field_t const[]){
        { "Rate " LAM "=", F_NUM, D_NONE, 1, "Rate: f(x)=" LAM "e^(-" LAM "x)", "(empty: found, or " LAM ")" },
        { "or mean=", F_NUM, D_NONE, 1, "Mean: 1\xf7" LAM, FNONE },
        { "or SD=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Find P(X<) for x=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Find P(X>) for x=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Between a=", F_NUM, D_NONE, 1, "a, b: P(a<X<b)", FNONE },
        { "and b=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "Given X>", F_NUM, D_NONE, 1, "Given: already waited this\nlong (with P(X>) above)", FNONE },
        { "P(X<x)=", F_NUM, D_NONE, 1, "P(X<x): to find x (0.5: the\nmedian)", FNONE } } },
    /* V200FMOPTS (x_fmstat.h) */
    [XS_SPGF] = { "Further: Generating Function", "Generating Function", 8, (field_t const[]){
        { "X:", F_CHOICE, D_NONE, 0, "X: G(t) as printed, or X's\ndistribution to find it", "G(t) typed|Binomial n, p|Poisson, mean " LAM "|Geometric p|Negative binomial r, p|1 to n, equally likely" },
        { "G(t)=", F_EXPR, D_NONE, 1, "G(t): with T (ALPHA \xb9); a\nconstant to find: K", "?" },
        { "n or r=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "p or " LAM "=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "Y has G(t)=", F_EXPR, D_NONE, 1, "Y: another variable, for X+Y", FNONE },
        { "aX+b: a=", F_NUM, D_NONE, 1, "a, b: for the generating\nfunction of aX+b", FNONE },
        { "b=", F_NUM, D_NONE, 1, NULL, FNONE },
        { "P(X=) for", F_EXPR, D_NONE, 1, "Which probabilities: 2 or 0,1,2", "(empty: 0 to 4)" } } },
    [XS_SVAR] = { "Further: Variance, F Test", "Variance, F Test", 11, (field_t const[]){
        { "Test of:", F_CHOICE, D_NONE, 0, "Test of: one variance, or two\nto compare", "one variance (\xe6\x56" SQ ")|two variances (F)" },
        { "Data:", F_EXPR, D_NONE, 1, "Data: the values, commas\nbetween, or n and s" SQ, FNONE },
        { "n=", F_WHOLE, D_NONE, 1, NULL, "(empty: from data)" },
        { "s" SQ "=", F_NUM, D_NONE, 1, "s" SQ ": the unbiased estimate of\nthe variance (an SD s: s" SQ ")", "(empty: from data)" },
        { "H0: \xe6\x51" SQ "=", F_NUM, D_NONE, 1, "H0: the variance to test", "(empty: no test)" },
        { "Data of Y:", F_EXPR, D_NONE, 1, "Y: the second sample", FNONE },
        { "n of Y=", F_WHOLE, D_NONE, 1, NULL, "(empty: from data)" },
        { "s" SQ " of Y=", F_NUM, D_NONE, 1, NULL, "(empty: from data)" },
        { "H1:", F_CHOICE, D_NONE, 0, "H1: < less, > more,\n\x11 different", H1ROW },
        { "Level %=", F_NUM, D_NONE, 1, "Level: the significance level,\ne.g. 5 for 5%", "(empty: no test)" },
        { "Interval %=", F_NUM, D_NONE, 1, "Interval: 95 for a 95%\nconfidence interval", FNONE } } },
    [XS_STWO] = { "Further: Difference of Two Means", "Two Means", 13, (field_t const[]){
        { "Test:", F_CHOICE, D_NONE, 0, "Test: t when the variances are\nnot known but equal; pairs: use\nt Test, Wilcoxon Test", "t, pooled variance|Normal (z): \xe6\x51 known or large" },
        { "X data:", F_EXPR, D_NONE, 1, "X, Y: the two samples, or n,\nmean and variance of each", FNONE },
        { "n of X=", F_WHOLE, D_NONE, 1, NULL, "(empty: from data)" },
        { "Mean of X=", F_NUM, D_NONE, 1, NULL, "(empty: from data)" },
        { "Variance of X=", F_NUM, D_NONE, 1, "Variance: s" SQ ", or \xe6\x51" SQ " if known", "(empty: from data)" },
        { "Y data:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "n of Y=", F_WHOLE, D_NONE, 1, NULL, "(empty: from data)" },
        { "Mean of Y=", F_NUM, D_NONE, 1, NULL, "(empty: from data)" },
        { "Variance of Y=", F_NUM, D_NONE, 1, NULL, "(empty: from data)" },
        { "H0: X-Y mean=", F_NUM, D_NONE, 1, "H0: the difference of the means", "(empty: 0, the same)" },
        { "H1: X's mean", F_CHOICE, D_NONE, 0, "H1: X's mean is < less, > more,\n\x11 different", H1ROW },
        { "Level %=", F_NUM, D_NONE, 1, "Level: the significance level,\ne.g. 5 for 5%", "(empty: no test)" },
        { "Interval %=", F_NUM, D_NONE, 1, "Interval: 95 for a 95%\nconfidence interval", FNONE } } },
    [XS_SRANK] = { "Further: Rank-Sum, Sign Test", "Rank-Sum, Sign Test", 9, (field_t const[]){
        { "Test:", F_CHOICE, D_NONE, 0, "Rank-sum: two separate samples.\nSign: one sample, or pairs", "Wilcoxon rank-sum|Sign test" },
        { "X data:", F_EXPR, D_NONE, 1, "X, Y: the values, commas\nbetween, or the counts below", FNONE },
        { "Y data:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Median in H0=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "W, or number +", F_NUM, D_NONE, 1, "When there is no data: the rank\nsum of the smaller sample; or\nhow many are above", "(empty: from data)" },
        { "m=", F_WHOLE, D_NONE, 1, "m, n: how many in the smaller\nsample, and in the other", "(empty: from data)" },
        { "n=", F_WHOLE, D_NONE, 1, NULL, "(empty: from data)" },
        { "H1: X is", F_CHOICE, D_NONE, 0, "H1: X is < lower, > higher,\n\x11 different", H1ROW },
        { "Level %=", F_NUM, D_NONE, 0, "Level: the significance level,\ne.g. 5 for 5%", NULL } } },
    [XS_SESTM] = { "Further: Estimators, Bias", "Estimators, Bias", 10, (field_t const[]){
        { "Estimator:", F_CHOICE, D_NONE, 0, "Estimator: a sum of the values,\nor the largest of them", "aX" S1 "+bX" S2 "+...|Largest of n values" },
        { "E(X)=", F_EXPR, D_NONE, 1, "E(X), Var(X): with letters, M\nand S" SQ ". Different for each:\ncommas between", "?" },
        { "Var(X)=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "a,b,...=", F_EXPR, D_NONE, 1, "The number in front of each X:\n1/4,1/4,1/2 (a letter to find\ntoo)", "?" },
        { "Second one:", F_EXPR, D_NONE, 1, "A second estimator, to compare", FNONE },
        { "F(x)=", F_EXPR, D_NONE, 1, "F(x): the cumulative function,\nx/A when X is uniform, 0 to A", "?" },
        { "Least x=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "Greatest x=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "n=", F_EXPR, D_NONE, 1, "n: a number, or N", "?" },
        { "How many of each:", F_EXPR, D_NONE, 1, "2,N-2: that many with each\nmultiplier. With a,b= in R: r is\n1 to this", "(empty: 1)" } } },
    [XS_FSAY] = { "Further: Explain, Comment", "Explain, Comment", 1, (field_t const[]){
        { "About:", F_CHOICE, D_NONE, 0, "About: what the question asks\nyou to explain or comment on", "why binomial or Poisson|conditions for Poisson|why take a sample|a random sample|bias|why a test on r|why not a test on r|not a random variable|correlation, not cause|effect size|why a t test or Wilcoxon|why pairs|why the interval is valid|what the interval says|the significance level|simulation|is the model suitable|an outlier on a scatter diagram" } } },
    /* V110FMMECH: Further Maths mechanics (x_fmech.h, x_fmech2.h) */
#define OMEGA "\xe6\x58"
#define ANGH "An angle: 30, or as given:\ntan(" THETA ")=5/12"
#define G98 "(empty: 9.8)"
#define FIND "(empty: to find)"
    [XS_MDIM] = { "Further: Dimensions", "Dimensions", 16, (field_t const[]){
        { "Formula:", F_EQ, D_NONE, 1, "Formula: as printed, e.g.\nT=2" "\xe6\x4f" "\xe6\x7f" "(L/G) or F=KM^A V^B", "(empty: list them)" },
        { "Mass:", F_EXPR, D_NONE, 1, "Which of its letters are masses,\nlengths, ...: commas between", FNONE },
        { "Length:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Time:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Speed:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Acceleration:", F_EXPR, D_NONE, 1, "Acceleration: G too", FNONE },
        { "Force:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Density:", F_EXPR, D_NONE, 1, "Density: mass in a unit volume", FNONE },
        { "Pressure:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Energy:", F_EXPR, D_NONE, 1, "Energy: work and moments too", FNONE },
        { "Power:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Area:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Angular speed:", F_EXPR, D_NONE, 1, "Angular speed or frequency", FNONE },
        { "Stiffness:", F_EXPR, D_NONE, 1, "Of a spring: force for each metre", FNONE },
        { "Mass\xb9" "length:", F_EXPR, D_NONE, 1, "Or another letter with its own\ndimensions in M, L, T: I=ML" SQ, FNONE },
        { "No dimensions:", F_EXPR, D_NONE, 1, "No dimensions: letters that are\nnumbers (one left out is found)", FNONE } } },
    [XS_MCOL] = { "Further: Collision in a Line", "Collision in a Line", 10, (field_t const[]){
        { "Mass of A=", F_EXPR, D_NONE, 1, "Letters too: M, 2M. Not given:\nleave both empty", FIND },
        { "Mass of B=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "A before: u=", F_EXPR, D_NONE, 1, "Speeds: one way is +, the other\nway -", FIND },
        { "B before: u=", F_EXPR, D_NONE, 1, "At rest: 0", FIND },
        { "A after: v=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "B after: v=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "e=", F_EXPR, D_NONE, 1, "e: coefficient of restitution\n(join: 0, perfectly elastic: 1)", FIND },
        { "Energy lost=", F_EXPR, D_NONE, 1, "Kinetic energy lost, in J", FNONE },
        { "Impulse=", F_EXPR, D_NONE, 1, "Impulse: on B, in N s", FNONE },
        ACCROW } },
    [XS_MOBL] = { "Further: Oblique Collision", "Oblique Collision", 12, (field_t const[]){
        { "Mass of A=", F_EXPR, D_NONE, 0, "Two spheres. Line of centres:\nalong \x7f\x50, or choose along j", NULL },
        { "Mass of B=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Given as:", F_CHOICE, D_NONE, 0, "Velocities: how the question\ngives them", "(\x7f\x50, j)|(speed, angle)|(\x7f\x50, j), line along j|(\x7f\x50, j), they join" },
        { "A before:", F_EXPR, D_NONE, 1, "(3,-2) or 3\x7f\x50-2J; or\n(speed, angle to line of centres)", FIND },
        { "B before:", F_EXPR, D_NONE, 1, "At rest: 0. Going the other way\nalong the line: (-3,0)", FIND },
        { "A after:", F_EXPR, D_NONE, 1, NULL, FIND },
        { "B after:", F_EXPR, D_NONE, 1, NULL, FIND },
        { "e=", F_EXPR, D_NONE, 1, "e: coefficient of restitution", FIND },
        { "Energy lost=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "A's angle=", F_EXPR, D_NONE, 1, "After, to the line of centres", FNONE },
        { "B's angle=", F_EXPR, D_NONE, 1, NULL, FNONE },
        ACCROW } },
    [XS_MWALL] = { "Further: Bounce, Wall or Floor", "Bounce", 16, (field_t const[]){
        { "Surface:", F_CHOICE, D_NONE, 0, "Which way the wall or floor\nlies", "Along \x7f\x50 (a floor)|Along j (a wall)|Along another vector" },
        { "Wall along:", F_EXPR, D_NONE, 1, "The wall's direction, e.g.\n2\x7f\x50+J or (2,1)", FIND },
        { "Before: u=", F_EXPR, D_NONE, 1, "A speed, or 3\x7f\x50-4J or (3,-4)", FIND },
        { "Angle, surface=", F_EXPR, D_NONE, 1, "With a speed: the angle between\nits path and the surface", "(empty: at 90" DEG ")" },
        { "After: v=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "e=", F_EXPR, D_NONE, 1, "e: coefficient of restitution", FIND },
        { "Mass=", F_EXPR, D_NONE, 1, "For the impulse and the energy", FNONE },
        { "Impulse=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Energy lost=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Contact time=", F_EXPR, D_NONE, 1, "Contact time: for the average\nforce", FNONE },
        { "Falls from h=", F_EXPR, D_NONE, 1, "Dropped from this height", FNONE },
        { "Rises to h=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Energy kept, %=", F_EXPR, D_NONE, 1, "Its kinetic energy after, as a %\nof before", FNONE },
        { "Stops after=", F_EXPR, D_NONE, 1, "Dropped, bouncing until it\nstops: the whole time", FNONE },
        { "g=", F_EXPR, D_NONE, 1, "Filled in (9.8 too): the times of\nthe bounces until it stops", G98 },
        ACCROW } },
    [XS_MSUC] = { "Further: Another Collision", "Another Collision", 12, (field_t const[]){
        { "B then hits:", F_CHOICE, D_NONE, 0, "A hits B. Then B hits a wall,\nor a third ball C", "a wall|a third ball C" },
        { "Mass of A=", F_EXPR, D_NONE, 1, "Letters too: M, 2M, KM", "?" },
        { "Mass of B=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "A before: u=", F_EXPR, D_NONE, 1, "Speeds: towards the wall or C\nis +. A letter too: U", "?" },
        { "B before: u=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "e, A and B=", F_EXPR, D_NONE, 1, "e: coefficient of restitution.\nEmpty: which e make A and B\nmeet again", FIND },
        { "e, the wall=", F_EXPR, D_NONE, 1, "e: between B and the wall", FIND },
        { "To the wall=", F_EXPR, D_NONE, 1, "To the wall: the distance when A\nhits B, to find where they\nmeet again", FNONE },
        { "Mass of C=", F_EXPR, D_NONE, 1, NULL, "?" },
        { "C before: u=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "e, B and C=", F_EXPR, D_NONE, 1, "e: between B and C", "(empty: the same e)" },
        ACCROW } },
    [XS_MIMP] = { "Further: Impulse and Momentum", "Impulse", 7, (field_t const[]){
        { "Mass=", F_EXPR, D_NONE, 1, "One particle: impulse =\nchange in momentum", FIND },
        { "Before: u=", F_EXPR, D_NONE, 1, "A number (one way +, the other\n-) or 3\x7f\x50-2J+K", FIND },
        { "After: v=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Impulse=", F_EXPR, D_NONE, 1, "With its direction given:\n15,(1,2,-2)", FIND },
        { "Force=", F_EXPR, D_NONE, 1, "Force: constant, or in T\n(ALPHA" " + key), e.g. 3T^2", FIND },
        { "Time=", F_EXPR, D_NONE, 1, NULL, FNONE },
        ACCROW } },
    [XS_MPOW] = { "Further: Power, P=Fv", "Power", 15, (field_t const[]){
        { "Power=", F_EXPR, D_NONE, 1, "Power: in W (18 kW: 18000)", FIND },
        { "Speed=", F_EXPR, D_NONE, 1, "Speed: the greatest speed has\nacceleration 0", FIND },
        { "Resistance=", F_EXPR, D_NONE, 1, "Resistance: in N, or in V: KV,\n120+2V", FIND },
        { "Mass=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Slope's angle=", F_EXPR, D_NONE, 1, "Slope's angle: 5, or as given:\nsin(" THETA ")=1/20", FNONE },
        { "Road:", F_CHOICE, D_NONE, 0, NULL, "Level|Up the slope|Down the slope" },
        { "Acceleration=", F_EXPR, D_NONE, 1, "Constant or greatest speed: 0", FIND },
        { "Driving force=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        { "Distance=", F_EXPR, D_NONE, 1, "For the work done over a time:\nenergy to the end speed", FNONE },
        { "Time=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "End speed=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Work against R=", F_EXPR, D_NONE, 1, "Work done against the resistance\n(when it is not constant), in J", FNONE },
        { "Force's angle=", F_EXPR, D_NONE, 1, "The driving force or pull, to the\nway it moves", "(empty: 0)" },
        ACCROW } },
    [XS_MWE] = { "Further: Work and Energy", "Work and Energy", 13, (field_t const[]){
        { "Mass=", F_EXPR, D_NONE, 1, "Leave empty what to find", FIND },
        { "Start speed=", F_EXPR, D_NONE, 1, "From rest: 0", FIND },
        { "End speed=", F_EXPR, D_NONE, 1, "Comes to rest: 0", FIND },
        { "Distance=", F_EXPR, D_NONE, 1, "Distance: along its path (up or\ndown: the height)", FIND },
        { "Slope's angle=", F_EXPR, D_NONE, 1, ANGH, FNONE },
        { "It moves:", F_CHOICE, D_NONE, 0, NULL, "Level|Up the slope|Down the slope|Straight up|Straight down" },
        { MU "=", F_EXPR, D_NONE, 1, MU ": coefficient of friction\n(smooth: 0)", FNONE },
        { "Resistance=", F_EXPR, D_NONE, 1, "Resistance: a constant force, N", FNONE },
        { "Pull=", F_EXPR, D_NONE, 1, "Pull: a force in the direction\nit moves, or at an angle to it", FNONE },
        { "Pull's angle=", F_EXPR, D_NONE, 1, "Pull's angle: to the way it moves\n(to find it: " THETA ")", "(empty: 0)" },
        { "Other work=", F_EXPR, D_NONE, 1, "Work done on it (against it: -)", FNONE },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        ACCROW } },
    [XS_MBLK] = { "Further: Blocks, String and Pulley", "Blocks and Pulley", 10, (field_t const[]){
        { "Mass of A=", F_EXPR, D_NONE, 0, "A: the block on the ramp or\ntable; B hangs down", NULL },
        { "Ramp's angle=", F_EXPR, D_NONE, 1, ANGH, "(empty: a table)" },
        { MU "=", F_EXPR, D_NONE, 1, MU ": coefficient of friction", "(empty: smooth)" },
        { "Mass of B=", F_EXPR, D_NONE, 0, "B: hangs from the pulley", NULL },
        { "Start speed=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "End speed=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Distance=", F_EXPR, D_NONE, 1, "How far each one moves", FIND },
        { "A moves:", F_CHOICE, D_NONE, 0, NULL, "Up the ramp|Down the ramp" },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        ACCROW } },
    [XS_MHC] = { "Further: Horizontal Circle", "Horizontal Circle", 14, (field_t const[]){
        { "Held by:", F_CHOICE, D_NONE, 0, "Outside a cone: a string from its\ntop. Ring: threaded on a string", "String or strings|Inside a bowl or cone|Banked track or road|Outside a cone|On a smooth table|Ring on a string" },
        { "Mass=", F_EXPR, D_NONE, 1, NULL, "(empty: m)" },
        { "String length=", F_EXPR, D_NONE, 1, "From the fixed point (a bowl: its\nradius). Ring, two parts: 5,3", FIND },
        { "Angle " THETA "=", F_EXPR, D_NONE, 1, "The angle with the vertical:\n30, " THETA " or tan(" THETA ")=3/4", FIND },
        { "Angular speed=", F_EXPR, D_NONE, 1, "In rad/s (turns a second \xa9 2\xe6\x4f)", FIND },
        { "Speed=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Radius=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Tension=", F_EXPR, D_NONE, 1, "Tension, or the bowl's or\ntrack's force", FIND },
        { "2nd angle=", F_EXPR, D_NONE, 1, "A second string: its angle with\nthe vertical (level: 90)", FNONE },
        { "Its tension=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        { "Depth below top=", F_EXPR, D_NONE, 1, "How far the circle is below a\ncone's top (a ring: below A)", FNONE },
        { "Hanging mass=", F_EXPR, D_NONE, 1, "The string goes through a hole\nto this mass, hanging at rest", FNONE },
        ACCROW } },
    [XS_MVC] = { "Further: Vertical Circle", "Vertical Circle", 14, (field_t const[]){
        { "It moves:", F_CHOICE, D_NONE, 0, "Inside: a bowl or track. Outside:\non top of a sphere", "String, or inside|On a rod or a wire|Outside, on top" },
        { "Mass=", F_EXPR, D_NONE, 1, NULL, "(empty: m)" },
        { "Radius=", F_EXPR, D_NONE, 1, "Radius: or the string's length", "(empty: r)" },
        { "Starts:", F_CHOICE, D_NONE, 0, NULL, "At the lowest point|Angle from the lowest|Angle below the centre|Angle above the centre|At the highest point|Height above the lowest|Level with the centre" },
        { "Value=", F_EXPR, D_NONE, 1, ANGH, "(empty: not needed)" },
        { "Start speed=", F_EXPR, D_NONE, 1, "From rest: 0", "(empty: u)" },
        { "At angle=", F_EXPR, D_NONE, 1, "At angle: from the downward\nvertical, where it is asked", "(empty: " THETA ")" },
        { "Force there=", F_EXPR, D_NONE, 1, "Tension or contact force there,\nto find u (leaves it: 0)", FNONE },
        { "Difference=", F_EXPR, D_NONE, 1, "How much more the force at P is\nthan the force where it starts", FNONE },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        { "From the:", F_CHOICE, D_NONE, 0, "Which line At angle= is\nmeasured from", "Downward vertical|Horizontal, below|Horizontal, above|Upward vertical" },
        { "O above floor=", F_EXPR, D_NONE, 1, "The string breaks (at that force\nor angle): the centre's height", FNONE },
        { "Also find:", F_CHOICE, D_NONE, 0, NULL, "Nothing more|Vertical accel." },
        ACCROW } },
#define COMSH "Mass|Polygon, by corners|Rod, by its ends|Semicircle, curve up|Semicircle, curve down|Semicircle, curve right|Semicircle, curve left|Circle|Cylinder|Cone|Hemisphere, solid|Hemisphere, hollow|Hollow cylinder, open|Sphere"
    [XS_MCOMP] = { "Further: Centre of Mass, Parts", "Centre of Mass", 16, (field_t const[]){
        { "Part 1:", F_CHOICE, D_NONE, 0, "Sit solids along the x-axis,\nflat end at Position", COMSH },
        { "Size=", F_EXPR, D_NONE, 0, "A mass; a radius; radius,height;\nor corners (0,0),(4,0),(4,3)", NULL },
        { "Position:", F_EXPR, D_NONE, 1, "(x,y) or (x,y,z) of the mass, or\nof its centre or flat end", "(empty: at 0)" },
        { "Part 2:", F_CHOICE, D_NONE, 0, NULL, COMSH },
        { "Size=", F_EXPR, D_NONE, 1, "To the other side (a cone\npointing left): height -", FNONE },
        { "Position:", F_EXPR, D_NONE, 1, NULL, "(empty: at 0)" },
        { "Part 3:", F_CHOICE, D_NONE, 0, NULL, COMSH },
        { "Size=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Position:", F_EXPR, D_NONE, 1, NULL, "(empty: at 0)" },
        { "Part 4:", F_CHOICE, D_NONE, 0, NULL, COMSH },
        { "Size=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Position:", F_EXPR, D_NONE, 1, NULL, "(empty: at 0)" },
        { "Densities:", F_EXPR, D_NONE, 1, "One for each part: 1,2. A part\ncut away: -1", "(empty: all the same)" },
        { "Hung from:", F_EXPR, D_NONE, 1, "Hung from: that point (x,y)", FNONE },
        { "G is at:", F_EXPR, D_NONE, 1, "Where the question says the\ncentre of mass is: finds a letter", FNONE },
        ACCROW } },
    [XS_MCOMC] = { "Further: Centre of Mass, Curve", "Centre of Mass", 12, (field_t const[]){
        { "Shape:", F_CHOICE, D_NONE, 0, "A flat region (lamina), or a\nsolid of revolution", "Lamina, under a curve|Solid about the x-axis|Solid about the y-axis|Rod, density varies" },
        { "Curve y=", F_EXPR, D_NONE, 1, "In x, e.g. 4-x" SQ ". About the\ny-axis: x= in Y", "?" },
        { "From=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "To=", F_EXPR, D_NONE, 1, "Letters too: K", "(empty: meets the axis)" },
        { "Lower curve y=", F_EXPR, D_NONE, 1, "Between two curves: the lower", "(empty: the x-axis)" },
        { "Then y=", F_EXPR, D_NONE, 1, "A second curve or line, from\nwhere the first one ends", FNONE },
        { "to x=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Cut off:", F_EXPR, D_NONE, 1, "A part taken away: its corners,\n(0,0),(2,0),(2,4)", FNONE },
        { "Can it be at=", F_EXPR, D_NONE, 1, "To check a height asked about,\nor find the letter for it", FNONE },
        { "Hung from:", F_EXPR, D_NONE, 1, "Hung from: that point (x,y)", FNONE },
        { "Density=", F_EXPR, D_NONE, 1, "Density: when it is not uniform,\nas printed, e.g. K(1+x)", "(empty: uniform)" },
        ACCROW } },
    [XS_MTOP] = { "Further: Slide or Topple", "Slide or Topple", 7, (field_t const[]){
        { "Base width=", F_EXPR, D_NONE, 1, "Along the slope (a circle: its\ndiameter)", "(empty: to find)" },
        { "Height=", F_EXPR, D_NONE, 1, NULL, "(empty: G is given)" },
        { MU "=", F_EXPR, D_NONE, 1, MU ": coefficient of friction", FNONE },
        { "G above base=", F_EXPR, D_NONE, 1, "G: the centre of mass", "(empty: half-way)" },
        { "G to edge=", F_EXPR, D_NONE, 1, "Along the base", "(empty: half-way)" },
        { "Slope's angle=", F_EXPR, D_NONE, 1, ANGH, FNONE },
        ACCROW } },
    [XS_MPT] = { "Further: Forces at a Point", "Forces at a Point", 9, (field_t const[]){
        { "Force 1=", F_EXPR, D_NONE, 1, "In N. In equilibrium: leave what\nto find empty (a mass: MG)", FIND },
        { "Direction 1=", F_EXPR, D_NONE, 1, "Degrees from the right: up 90,\ndown 270. Or along (0.8,-0.6)", FIND },
        { "Force 2=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Direction 2=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Force 3=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Direction 3=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Force 4=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Direction 4=", F_EXPR, D_NONE, 1, NULL, FNONE },
        ACCROW } },
    [XS_MCPL] = { "Further: Forces and a Couple", "Forces and a Couple", 14, (field_t const[]){
        { "Shape:", F_CHOICE, D_NONE, 0, "The lamina's corners A, B, C, D\nin order round it", "Points A to D typed|Rhombus or square: AC, BD|Rectangle: AB, BC" },
        { "AC (or AB)=", F_EXPR, D_NONE, 1, "Rhombus: its two diagonals.\nRectangle: its two sides", FNONE },
        { "BD (or BC)=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "A:", F_EXPR, D_NONE, 1, "Points: (x,y)", FNONE },
        { "B:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "C:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "D:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Forces on sides:", F_EXPR, D_NONE, 1, "2AB,4BC: 2 N from A to B and\n4 N from B to C", FNONE },
        { "Force at A:", F_EXPR, D_NONE, 1, "3\x7f\x50-2J or (3,-2)", FNONE },
        { "Force at B:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Force at C:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Force at D:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Extra force F:", F_CHOICE, D_NONE, 0, "Another force, that keeps it in\nequilibrium: where it acts", "None|At A|At B|At C|At D" },
        ACCROW } },
#define ROAT "At the 3rd corner|At the top|Where the load is"
    [XS_MROD] = { "Further: Rod or Prism, Rough Wall", "Rod or Prism", 14, (field_t const[]){
        { "Floor angle=", F_EXPR, D_NONE, 1, THETA ", 30 or tan(" THETA ")=3/4. Given\nwith the wall, 25: type 90-25", "(empty: to find)" },
        { "Floor to wall=", F_EXPR, D_NONE, 0, "Its length from A on the floor to\nwhere it touches the wall", NULL },
        { "2nd side=", F_EXPR, D_NONE, 1, "A triangle, right angle on the\nfloor: its other side there", "(empty: a rod)" },
        { "Weight=", F_EXPR, D_NONE, 1, NULL, "(empty: W)" },
        { "G from A=", F_EXPR, D_NONE, 1, "Not uniform: where its centre\nof mass is", "(empty: uniform)" },
        { MU " at the floor=", F_EXPR, D_NONE, 1, NULL, FIND },
        { MU " at the wall=", F_EXPR, D_NONE, 1, NULL, "(empty: smooth)" },
        { "Load=", F_EXPR, D_NONE, 1, "A person or weight on it, in N", FNONE },
        { "Load from A=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Push or pull=", F_EXPR, D_NONE, 1, "Another force: P to find it", FNONE },
        { "Push acts:", F_CHOICE, D_NONE, 0, NULL, ROAT },
        { "Push is:", F_CHOICE, D_NONE, 0, NULL, "Towards the wall|Away from the wall|Up|Down|At right angles to it" },
        { "About to:", F_CHOICE, D_NONE, 0, "Which way it would move next: with\na push, choose it", "Not said|Slip down|Move up the wall" },
        ACCROW } },
    [XS_MIPL] = { "Further: Projectile on a Slope", "Projectile, Slope", 8, (field_t const[]){
        { "Speed U=", F_EXPR, D_NONE, 1, "Letters too: U", "(empty: U)" },
        { "Angle=", F_EXPR, D_NONE, 1, ANGH, FIND },
        { "From the:", F_CHOICE, D_NONE, 0, NULL, "Slope|Horizontal" },
        { "Slope's angle=", F_EXPR, D_NONE, 1, "Slope's angle: 20, " AL " or\ntan(" AL ")=5/12", FIND },
        { "Projected:", F_CHOICE, D_NONE, 0, NULL, "Up the slope|Down the slope" },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        { "Range=", F_EXPR, D_NONE, 1, "Range: along the slope (the\ngreatest one: Angle empty)", FIND },
        ACCROW } },
    [XS_MTRJ] = { "Further: Projectile, Trajectory", "Trajectory", 7, (field_t const[]){
        { "Speed U=", F_EXPR, D_NONE, 1, "Empty with a point below: the\nleast speed to reach it", "(empty: U)" },
        { "Angle " AL "=", F_EXPR, D_NONE, 1, "Empty: every angle, and which\npoints can be reached", "(empty: " AL ")" },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        { "Point: x=", F_EXPR, D_NONE, 1, "A point to hit or pass over:\nhow far across, how high", FNONE },
        { "Point: y=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Range to check=", F_EXPR, D_NONE, 1, "Can it get this far along level\nground?", FNONE },
        ACCROW } },
    [XS_MSPR] = { "Further: Springs, Elastic Strings", "Springs, Elastic", 20, (field_t const[]){
        { "Modulus " LAM "=", F_EXPR, D_NONE, 1, "Modulus of elasticity, in N\n(letters too: 4MG)", FIND },
        { "Natural length=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Mass=", F_EXPR, D_NONE, 1, "Mass: of what hangs from it", FNONE },
        { "Extension=", F_EXPR, D_NONE, 1, "Extension: length minus natural\nlength", FIND },
        { "Tension=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Elastic energy=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Then:", F_CHOICE, D_NONE, 0, "What happens to the mass", "It stays at rest|Set moving from rest|Its top end is moved|Dropped from the top|Let go when stretched|Pulled along a table" },
        { "Start speed=", F_EXPR, D_NONE, 1, "Downwards, at the start", FNONE },
        { "Resistance \xb9 v=", F_EXPR, D_NONE, 1, "Resistance 3v: 3", FNONE },
        { "Top's accel.=", F_EXPR, D_NONE, 1, "Top end moved: its acceleration\nupwards, in T, e.g. KT", FNONE },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        { "Stiffness k=", F_EXPR, D_NONE, 1, "Stiffness: in N/m, T=kx", FIND },
        { "Slope's angle=", F_EXPR, D_NONE, 1, "It rests on a smooth slope\n(0: a smooth table)", FNONE },
        { "Pulled further=", F_EXPR, D_NONE, 1, "Set moving: let go from this far\nbeyond its rest position", FNONE },
        { "Length then=", F_EXPR, D_NONE, 1, "Its speed when it is this far\nfrom the fixed end", FNONE },
        { "Start length=", F_EXPR, D_NONE, 1, "How far from the fixed end it is\nat the start", FNONE },
        { "Pull=", F_EXPR, D_NONE, 1, "Pulled along a table: the force,\naway from the fixed end", FNONE },
        { "Pull's angle=", F_EXPR, D_NONE, 1, "Above the table", FNONE },
        { MU "=", F_EXPR, D_NONE, 1, "A rough table: the coefficient\nof friction", FNONE },
        ACCROW } },
    [XS_MSHM] = { "Further: Simple Harmonic Motion", "Simple Harmonic", 11, (field_t const[]){
        { "Amplitude a=", F_EXPR, D_NONE, 1, "Fill in what is given; the rest\nis found", FIND },
        { "Period=", F_EXPR, D_NONE, 1, NULL, FIND },
        { OMEGA "=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "x=", F_EXPR, D_NONE, 1, "x: distance from the centre,\nv: speed there", FIND },
        { "v=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Greatest speed=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Greatest a=", F_EXPR, D_NONE, 1, NULL, FIND },
        { "Starts from:", F_CHOICE, D_NONE, 0, "Where it is when t=0", "The centre|One end" },
        { "At t=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Mass on it=", F_EXPR, D_NONE, 1, "A platform moving up and down:\nthe mass of the box on it", FNONE },
        ACCROW } },
    [XS_MVEC] = { "Further: Motion with Vectors", "Motion with Vectors", 14, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "What the question gives, in t", "Position r|Velocity v|Acceleration a|Force F" },
        { "\x7f\x50 part=", F_TEXPR, D_NONE, 0, "In t, e.g. 3t" SQ "-2t", NULL },
        { "j part=", F_TEXPR, D_NONE, 0, NULL, NULL },
        { "Mass=", F_EXPR, D_NONE, 1, "For the force and the energy", FNONE },
        { "Start velocity:", F_EXPR, D_NONE, 1, "The one given: 3\x7f\x50-2J or (3,-2)", FNONE },
        { "Start position:", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "At t=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Parallel to:", F_EXPR, D_NONE, 1, "When it moves parallel to this:\n\x7f\x50+J or (1,1)", FNONE },
        { "When speed=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "When size of a=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Start is at t=", F_EXPR, D_NONE, 1, "When it has the start velocity\nand position", "(empty: 0)" },
        { "At 90" DEG " to:", F_EXPR, D_NONE, 1, "When it moves at right angles\nto this: \x7f\x50+J or (1,1)", FNONE },
        { "k part=", F_TEXPR, D_NONE, 1, "In 3D: vectors are (3,-2,1)", FNONE },
        ACCROW } },
    [XS_MVF] = { "Further: Variable Force", "Variable Force", 12, (field_t const[]){
        { "Mass=", F_EXPR, D_NONE, 1, NULL, "(empty: m)" },
        { "Force=", F_EXPR, D_NONE, 1, "In V (speed), x or T (time). A\nconstant power P: P/V", "(empty: 0)" },
        { "Resistance=", F_EXPR, D_NONE, 1, "Resistance: e.g. 3V or KV^2", FNONE },
        { "Start speed=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "Start x=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "In V, find:", F_CHOICE, D_NONE, 0, "With a force in v", "The time|The distance" },
        { "It moves:", F_CHOICE, D_NONE, 0, "Up or down: its weight is put in\nfor you", "Level|Falling|Straight up" },
        { "Until v=", F_EXPR, D_NONE, 1, "And the work done up to there", FNONE },
        { "Until accel.=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Until x or t=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        ACCROW } },
    [XS_MPEG] = { "Further: Rod, Peg or Hinge", "Rod, Peg or Hinge", 13, (field_t const[]){
        { "End A on:", F_CHOICE, D_NONE, 0, "What the rod's lower or fixed\nend is on", "Rough ground|A smooth hinge" },
        { "Angle, level=", F_EXPR, D_NONE, 0, "The rod's angle with the\nhorizontal: 25 or tan(" THETA ")=3/4", NULL },
        { "Rod's length=", F_EXPR, D_NONE, 1, "Not given: fill in G and where\nthe peg is", "(none)" },
        { "Weight=", F_EXPR, D_NONE, 1, "In N; a mass of 3 kg: 3G", "(empty: W)" },
        { "G from A=", F_EXPR, D_NONE, 1, NULL, "(empty: uniform)" },
        { "Load=", F_EXPR, D_NONE, 1, "A weight hung on it, in N or 2G", FNONE },
        { "Load from A=", F_EXPR, D_NONE, 1, NULL, "(empty: at B)" },
        { "Held up by:", F_CHOICE, D_NONE, 0, NULL, "A smooth peg|Angled string|Level string|Vertical string" },
        { "String to rod=", F_EXPR, D_NONE, 1, "The angle between the string\nand the rod", "(empty: 90" DEG ")" },
        { "Held, from A=", F_EXPR, D_NONE, 1, "How far along the rod the peg\nor string is", "(empty: at B)" },
        { "Peg above A=", F_EXPR, D_NONE, 1, "Or how high the peg is", FNONE },
        { MU "=", F_EXPR, D_NONE, 1, MU ": to check that it is enough", FIND },
        ACCROW } },
    [XS_MAIR] = { "Further: Two Meet in the Air", "Two in the Air", 9, (field_t const[]){
        { "Mass of P=", F_EXPR, D_NONE, 1, "P is the lower one", FNONE },
        { "P's speed up=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Mass of Q=", F_EXPR, D_NONE, 1, NULL, FNONE },
        { "Q above P=", F_EXPR, D_NONE, 0, "How far above P it starts", NULL },
        { "Q's speed up=", F_EXPR, D_NONE, 1, "Down: -", "(empty: 0)" },
        { "P above ground=", F_EXPR, D_NONE, 1, NULL, "(empty: 0)" },
        { "e=", F_EXPR, D_NONE, 1, "e: coefficient of restitution", FNONE },
        { "g=", F_EXPR, D_NONE, 1, NULL, G98 },
        ACCROW } },
    [XS_MSAY] = { "Further: Explain, Mechanics", "Explain, Mechanics", 1, (field_t const[]){
        { "About:", F_CHOICE, D_NONE, 0, "What the question asks you to\nexplain, state or improve", "Improve the model (pulleys)|Smooth: line of centres|Particle|Light string or rod|Inextensible string|Smooth pulley, peg, ring|Constant resistance|Perfectly elastic, e=1|Elastic: a bigger load|Uniform|Rigid, lamina|Triangle of forces|Friction not needed|Energy conserved|Rough, not smooth|Why an inequality" } } },
    [XS_DISCR] = { "Further: Discrete, Decision", "Discrete", 0, NULL },          /* V200DISC: xq_solve_form opens its topics */
    /* V110EDEXCEL: Edexcel's own (xs_shown) */
    [XS_NAPPROX] = { "Normal Approximation", "Normal Approximation", 5, (field_t const[]){
        { "n=", F_WHOLE, D_NONE, 0, "X~B(n, p), taken as Normal", NULL },
        { "p=", F_NUM, D_NONE, 0, NULL, NULL },
        { "Find:", F_CHOICE, D_NONE, 0, "Find: \x10 at most, < fewer than,\n\x12 at least, > more than", "P(X\x10x)|P(X<x)|P(X\x12x)|P(X>x)" },
        { "x=", F_WHOLE, D_NONE, 0, "x: the whole number asked (the\ncorrection of 0.5 is done here)", NULL },
        ACCROW } },
#include "x_eqx_stats.h"
};
/* Edexcel's mechanics and vectors (x_mech.c): its papers leave letters in, ask for reasons and use other set-ups than
   AQA's, so these types have their own rows with that board; AQA's forms above stay as they are */
#define ANGLE_IS THETA " in degrees|sin " THETA "|cos " THETA "|tan " THETA
#define PT(head, tag, d1, e) { head, F_HEAD, D_NONE, 0, d1, tag }, { "x (i)=", F_NUM, D_NONE, 1, NULL, e }, \
    { "y (j)=", F_NUM, D_NONE, 1, NULL, e }, { "z (k)=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" }
#define STAGE(n) { "Stage " n, F_HEAD, D_NONE, 0, NULL, NULL }, { "Time=", F_NUM, D_NONE, 1, NULL, "(empty: found)" }, \
    { "End speed=", F_NUM, D_NONE, 1, NULL, "(empty: found)" }, { "a=", F_NUM, D_NONE, 1, NULL, "(0: constant speed)" }
#define YGIVEN { "Typed is:", F_CHOICE, D_NONE, 0, "Typed is: the curve's y, or its\ndy/dx when only that is given", "y|dy/dx" }
static form_t const eforms[] = {
    [XS_SECTOR] = { "Arc and Sector", "Arc and Sector", 11, (field_t const[]){       /* (r, theta in letters) */
        { "r=", F_EXPR, D_NONE, 1, "Fill in what is given (letters\ntoo); the rest are found", "" },
        { THETA "=", F_EXPR, D_NONE, 1, THETA ": in radians", "rad" },
        { "Arc=", F_EXPR, D_NONE, 1, NULL, "" },
        { "Sector=", F_EXPR, D_NONE, 1, "Sector: its area", "" },
        { "Segment=", F_EXPR, D_NONE, 1, "Segment: its area", "" },
        { "Chord=", F_EXPR, D_NONE, 1, NULL, "" },
        { "Perimeter=", F_EXPR, D_NONE, 1, "Perimeter: the sector's", "" },
        { "Pair beside=", F_EXPR, D_NONE, 1, "Pair beside: two equal sectors\nthat fill the straight line with\nit: their r", "(empty: none)" },
        { "Other circle r=", F_EXPR, D_NONE, 1, "Other circle: two circles that\ncross, for the perimeter of both\ntogether (give r, not " THETA ")", "(empty: none)" },
        { "Centres apart=", F_EXPR, D_NONE, 1, "Centres apart: from one centre to\nthe other", "(empty: none)" },
        ACCROW } },
    [XS_VECT] = { "Vectors: Points A, B, C, D", "Vectors A, B, C, D", 17, (field_t const[]){
        /* EDXFIX2: AB and BC typed as the points B and C gave a false AC (9MA0/01 Oct21 Q6a) */
        { "Given:", F_CHOICE, D_NONE, 0, "Given: points (their position\nvectors), or two sides of the\ntriangle", "Points A, B, C, D|Vectors AB and BC|Vectors AB and AC" },
        PT("Point A (empty: O)", "A", "A, B, C, D: position vectors (a\nletter if not given)", "(empty: 0)"),
        PT("Point B", "B", NULL, "(empty: 0)"),
        PT("Point C (empty: none)", "C", "Straight line, triangle, areas", "(empty: 0)"),
        PT("Point D (empty: none)", "D", "D: for a four-sided shape ABCD", "(empty: 0)") } },
    [XS_SLOPE] = { "Forces on a Slope", "Forces on a Slope", 13, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the slope's angle, as\nthe question has it", ANGLE_IS },
        { "Its value=", F_NUM, D_NONE, 1, "0: level ground (empty: the\nletter " THETA ")", "(0: level)" },
        { "m=", F_NUM, D_NONE, 1, "m: the mass, in kg", "(empty: the letter m)" },
        { "Motion:", F_CHOICE, D_NONE, 0, "Motion: what it does (it says\nwhich way friction acts)", "Choose|At rest (equilibrium)|Let go: does it slide?|Moving down|Moving up|About to slip down|About to slip up" },
        { "Force P:", F_CHOICE, D_NONE, 0, "Force P: another force on it", "None|Up the slope|Down the slope|Horizontal, into the slope|Up, at an angle to the slope" },
        { "P=", F_NUM, D_NONE, 1, "P: its size in N", "(empty: found)" },
        { "P's angle=", F_NUM, D_NONE, 1, "P's angle: above the slope, in\ndegrees", "(only at an angle)" },
        { MU "=", F_NUM, D_NONE, 1, MU ": the coefficient of friction\n(0: smooth)", "(empty: found, or " MU ")" },
        { "a=", F_NUM, D_NONE, 1, "a: the way it moves (negative:\nslowing down)", "(empty: found)" },
        { "R=", F_NUM, D_NONE, 1, "R: the normal reaction\nF: the friction", "(empty: found)" },
        { "F=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "g:", F_CHOICE, D_NONE, 0, "g: a letter too when m is one", "9.8 (g if m is a letter)|9.81|The letter g|10" },
        ACCROW } },
    [XS_PROJ] = { "Projectiles", "Projectile", 15, (field_t const[]){
        { "U=", F_NUM, D_NONE, 1, "Fill in what is given; a letter\nstays one. U: the first speed", "(empty: the letter U)" },
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the angle above the\nhorizontal, as the question has it", ANGLE_IS },
        { "Its value=", F_NUM, D_NONE, 1, NULL, "(empty: the letter " THETA ")" },
        { "Across=", F_NUM, D_NONE, 1, "Or the velocity as a column:\nAcross (i) and Up (j)", "(i, if given)" },
        { "Up=", F_NUM, D_NONE, 1, NULL, "(j, if given)" },
        { "Start height=", F_NUM, D_NONE, 1, "Start height: above where it\nlands", "(empty: 0)" },
        { "g=", F_NUM, D_G98, 1, NULL, MS2 },
        { "Through x=", F_NUM, D_NONE, 1, "Through: a point on its\npath, across and up from the start", "(if given)" },
        { "and y=", F_NUM, D_NONE, 1, NULL, "(if given)" },
        { "Air time=", F_NUM, D_NONE, 1, "Air time: until it lands", "(if given)" },
        { "Where at t=", F_NUM, D_NONE, 1, "Where at t: a time asked about", "(empty: none)" },
        { "Range=", F_NUM, D_NONE, 1, "Range: across, to where it lands", "(if given)" },
        { "Max height=", F_NUM, D_NONE, 1, NULL, "(if given)" },
        { "Landing speed=", F_NUM, D_NONE, 1, NULL, "(if given)" },
        ACCROW } },
    [XS_VARACC] = { "Variable Acceleration", "Variable Acceleration", 14, (field_t const[]){
        { "Given:", F_CHOICE, D_NONE, 0, "Given: what the question gives\n(in terms of t, or constant)", "s (displacement)|v (velocity)|a (acceleration)" },
        { "s=", F_TEXPR, D_NONE, 0, "In terms of t (x," THETA ",T key); with\ni, j vectors, the i part", NULL },
        { "j part=", F_TEXPR, D_NONE, 1, NULL, "(empty: in a line)" },
        { "Start t=", F_NUM, D_NONE, 1, "Start: the values given at a\ntime (a letter if not given)", "(empty: 0)" },
        { "Start v=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Start v, j=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Start s=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Start s, j=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "At t=", F_NUM, D_NONE, 1, "At t: the time asked, or the time\nof what is known below", "(empty: none)" },
        { "Known:", F_CHOICE, D_NONE, 0, "Known: finds t (or a letter, at\nthe time above) from this", "Nothing else|The position s|The velocity v|The acceleration a" },
        { "It is:", F_CHOICE, D_NONE, 0, "It is: i is (1, 0), at rest is\ni part=0", "i part=p|j part=q|parallel to pi+qj|in the direction pi+qj|perpendicular to pi+qj|on a bearing of p" DEG },
        { "p=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "q=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        ACCROW } },
    [XS_FMA] = { "Forces as Vectors: F=ma", "Forces: F=ma", 18, (field_t const[]){
        { "F" S1 " (N)", F_HEAD, D_NONE, 0, "F1, F2, F3: each force's i and\nj parts (a letter if not given)", "F" },
        { "i=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "F" S2 " (N, empty: none)", F_HEAD, D_NONE, 0, NULL, "F" },
        { "i=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "F" S3 " (N, empty: none)", F_HEAD, D_NONE, 0, NULL, "F" },
        { "i=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "It moves:", F_CHOICE, D_NONE, 0, "It moves: the resultant's (or the\nacceleration's) direction, if given", "Not given|in the direction pi+qj|parallel to pi+qj|perpendicular to pi+qj|on a bearing of p" DEG "|In equilibrium (R=0)" },
        { "p=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "q=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "m=", F_NUM, D_NONE, 1, "m: the mass, for a=F" DIV "m", "(kg, empty: none)" },
        { "Start velocity u (empty: 0)", F_HEAD, D_NONE, 0, NULL, "u" },
        { "i=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "j=", F_NUM, D_NONE, 1, NULL, "(empty: 0)" },
        { "t=", F_NUM, D_NONE, 1, "t: for the velocity and the\ndistance then", "(empty: none)" },
        ACCROW } },
    [XS_LADDER] = { "Ladder: Rod on Rough Ground", "Ladder", 11, (field_t const[]){
        { "Held by:", F_CHOICE, D_NONE, 0, "Held by: what stops it falling;\nA is its foot, on the ground", "Smooth wall|String or peg at 90" DEG },
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the angle with the\nground, as the question has it", ANGLE_IS },
        { "Its value=", F_NUM, D_NONE, 1, NULL, "(empty: the letter " THETA ")" },
        { "Rod length=", F_NUM, D_NONE, 0, "Rod length: as printed, e.g. 2a\n(ALPHA A), and so every length", NULL },
        { "Peg from A=", F_NUM, D_NONE, 1, "Peg from A: along the rod. Given\nits height? Use Further: Rod,\nPeg or Hinge", "(along the rod)" },
        { "Rod's weight=", F_NUM, D_NONE, 1, "Rod's weight: in N", "(empty: Mg)" },
        { "Its place=", F_NUM, D_NONE, 1, "Its place: the centre of mass,\nmeasured from A", "(empty: middle)" },
        { "Load=", F_NUM, D_NONE, 1, "Load on the rod: 2 for 2M (in N\nif the rod's weight is)", "(empty: none)" },
        { "Load from A=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { MU "=", F_NUM, D_NONE, 1, MU ": if given (finds how far up a\nload can go, or the angle)", "(empty: found)" },
        ACCROW } },
    [XS_STAGES] = { "Speed-Time Graph: Stages", "Speed-Time Graph", 16, (field_t const[]){
        { "Start speed=", F_NUM, D_NONE, 1, "The motion in straight stages, as\nthe graph has them", "(empty: 0)" },
        STAGE("1"), STAGE("2 (empty: none)"), STAGE("3 (empty: none)"),
        { "Total time=", F_NUM, D_NONE, 1, "Total time, distance: if given\n(a letter, e.g. V, may be used)", "(if given)" },
        { "Total distance=", F_NUM, D_NONE, 1, NULL, "(if given)" },
        ACCROW } },
    [XS_VLINE] = { "Vectors: Point on a Line", "Point on a Line", 16, (field_t const[]){
        PT("D's line goes through (empty: O)", "P", "D is on this line (for OB: O and\nB, extended or not)", "(empty: 0)"),
        PT("and through", "Q", NULL, "(empty: 0)"),
        PT("C", "C", "C: the other end of CD", "(empty: 0)"),
        PT("CD is parallel to", "v", "The vector CD is parallel to", "(empty: 0)") } },
    /* EDXALG: x_alg.c */
    [XS_IMAGE] = { "Image of a Point", "Image of a Point", 2, (field_t const[]){
        { "Point=", F_EXPR, D_NONE, 0, "Point: on y=f(x), as (x,y);\nletters too, e.g. (3k/2,k)", NULL },
        { "New curve y=", F_EXPR, D_NONE, 0, "New curve: with F for f, e.g.\n3F(x-2)+2 or Abs(F(x))", NULL } } },
    [XS_EFUNC] = { "Functions f and g", "Functions f and g", 6, (field_t const[]){
        { "Find:", F_CHOICE, D_NONE, 0, "Find: what this part asks", "f(value)|fg(value)|gf(value)|fg(x)|gf(x)|Range of f|f" INVS "(x)|f" INVS "(value)|Range of f" INVS "|Range of fg|Range of fg" INVS },
        { "f(x)=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "f's domain:", F_EXPR, D_NONE, 1, "Domain: as printed, e.g. x>2\nor 0<x<4", "(empty: all x)" },
        { "g(x)=", F_EXPR, D_NONE, 1, "g: done first in fg, second in gf", "(only with g)" },
        { "g's domain:", F_EXPR, D_NONE, 1, NULL, "(empty: all x)" },
        { "Value=", F_NUM, D_NONE, 1, "Value: put into f, fg, gf or f" INVS, "(only for a value)" } } },
    [XS_FIT] = { "Model: Find Its Constants", "Find the Constants", 10, (field_t const[]){
        { "Model:", F_CHOICE, D_NONE, 0, "Model: as the question gives it,\nor y=ax" SQ "+bx+c, y=ax" CUBE "+bx" SQ "+cx+d", "Its equation|Quadratic|Cubic" },
        { "Equation:", F_EXPR, D_NONE, 1, "Equation: as printed, its letters\nin capitals, e.g. H" SQ "=AT+B", "(for Its equation)" },
        { "Point 1=", F_EXPR, D_NONE, 1, "Points: (2,2.6) or T=2,H=2.6", "(empty: none)" },
        { "Point 2=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" },
        { "Point 3=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" },
        { "Turns at=", F_EXPR, D_NONE, 1, "Turns at: a maximum or minimum,\n(6,0), or its x alone, x=9", "(empty: none)" },
        { "and at=", F_EXPR, D_NONE, 1, NULL, "(empty: none)" },
        { "Then find at=", F_EXPR, D_NONE, 1, "Then find at: x (or T) to use the\nmodel for", "(empty: no)" },
        { "Real value=", F_NUM, D_NONE, 1, "Real value: to judge the model", "(empty: none)" },
        ACCROW } },
    [XS_CROSS] = { "Range of k: Meets, Roots", "Range of k", 5, (field_t const[]){
        { "Equation 1:", F_EXPR, D_NONE, 0, "Equations: of the two curves (or\none equation to have roots),\nthe unknown letter as K", NULL },
        { "Equation 2:", F_EXPR, D_NONE, 1, NULL, "(empty: roots of 1)" },
        { "They meet:", F_CHOICE, D_NONE, 0, "They meet: two points or roots,\none (a tangent), none ...", "Twice|Once|Never|At least once" },
        { "x from=", F_NUM, D_NONE, 1, "x from, to: the curve's ends", "(empty: no end)" },
        { "x to=", F_NUM, D_NONE, 1, NULL, "(empty: no end)" } } },
    [XS_TERMS] = { "Sequence: Terms in k", "Terms in k", 6, (field_t const[]){
        { "Type:", F_CHOICE, D_NONE, 0, "Type: as the question says", "Geometric|Arithmetic" },
        { "1st term=", F_EXPR, D_NONE, 0, "Three terms one after another,\nwith their letter (K, " THETA " or x)", NULL },
        { "2nd term=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "3rd term=", F_EXPR, D_NONE, 0, NULL, NULL },
        { "Letter's value=", F_NUM, D_NONE, 1, "Letter's value: when the question\ngives or picks one", "(empty: every one)" },
        { "Add n terms: n=", F_EXPR, D_NONE, 1, "n: for the sum of n terms", "(empty: no sum)" } } },
    [XS_RECUR] = { "Sequence u(n+1): Find k", "Recurrence", 6, (field_t const[]){
        { "u" S1 "=", F_EXPR, D_NONE, 0, "u1: the first term", NULL },
        { "Next term=", F_EXPR, D_NONE, 0, "Next term: from the term U before\nit (U is ALPHA 1), e.g. KU-5", NULL },
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the term, or the sum from\nu1, that the question tells", "u" S2 "|u" S3 "|u\xe5\xd4|Sum of 2 terms|Sum of 3 terms|Sum of 4 terms" },
        { "Its value=", F_NUM, D_NONE, 1, NULL, "(empty: just the terms)" },
        { "The letter is:", F_CHOICE, D_NONE, 0, "The letter is: if the question\nsays so", "Any number|Positive|Negative|A whole number" },
        { "Equation:", F_EXPR, D_NONE, 1, "Equation: in place of Given, e.g.\nU1+2U2+U3=0 (U is ALPHA 1)", "(empty: Given)" } } },
    [XS_ELOGS] = { "Logs in Terms of a and b", "Logs in a and b", 7, (field_t const[]){
        { "Base=", F_EXPR, D_NONE, 0, "Base: of the logs, 2, 3, 10 or e", NULL },
        { "a=log of", F_EXPR, D_NONE, 0, "a=log of: what is inside the log\ncalled a (or the known integral's)", NULL },
        { "b=log of", F_EXPR, D_NONE, 1, NULL, "(empty: no b)" },
        { "Find log of", F_EXPR, D_NONE, 0, "Find log of: what is inside the\nlog to be written with a and b", NULL },
        { "Integral of a=", F_EXPR, D_NONE, 1, "Integral of a: its given value,\nand its limits", "(empty: not asked)" },
        { "From=", F_NUM, D_NONE, 1, NULL, "(empty: not asked)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: not asked)" } } },
    [XS_EPROOF] = { "Proof: Sums, No Solutions", "Proof: Sums", 4, (field_t const[]){
        { "Prove:", F_CHOICE, D_NONE, 0, "Prove: the statement", "pq even: p or q even|n" SQ " even: n even|Sum of arithmetic terms|Sum of geometric terms|No whole-number solutions|One inequality from another|Two curves meet at x=" },
        { "Bracket 1=", F_EXPR, D_NONE, 1, "(3x+2Y)(2x-5Y)=28: its brackets\nand number. 4P" SQ "-Q" SQ "=25: all of the\nleft side in Bracket 1", "(not for this one)" },
        { "Bracket 2=", F_EXPR, D_NONE, 1, NULL, "(empty: factorise 1)" },
        { "Number=", F_NUM, D_NONE, 1, NULL, "(not for this one)" } } },
    /* EDXCALC: x_ecalc.inc (what the papers give and ask for, in the types both boards have, and one of its own) */
    [XS_STAT] = { "Stationary Points", "Stationary Points", 8, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed, in\nany letter, e.g. 0.8r" SQ "+1680" DIV "r", NULL },
        YGIVEN,
        { "From=", F_NUM, D_NONE, 1, "From, To: where to look (empty:\neverywhere; a sin or cos: one turn)", "(empty: everywhere)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: everywhere)" },
        { "Stationary at=", F_NUM, D_NONE, 1, "Stationary at: the turning point's\nx, to find a letter such as k", "(to find a letter)" },
        { "Show it is at=", F_EXPR, D_NONE, 1, "Show it is at: the x to verify, 1,\nor the formula dy/dx=0 is to be\nwritten as (after x=)", "(empty: none)" },
        { "Small angles:", F_CHOICE, D_NONE, 0, "Small angles: Yes when the question\nsays to use the approximation", "No|Yes" },
        ACCROW } },
    [XS_TANGENT] = { "Tangent and Normal", "Tangent and Normal", 4, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed,\ne.g. x" SQ "+3x", NULL },
        { "At x=", F_NUM, D_NONE, 0, "At x: the point's x, e.g. 2", NULL },
        { "At y=", F_NUM, D_NONE, 1, "At y: the point's y (only when\ndy/dx is typed)", "(empty: found)" },
        YGIVEN } },
    [XS_AREA] = { "Area Between", "Area Between", 6, (field_t const[]){
        { "Curve y=", F_EXPR, D_NONE, 0, "Curve: its equation as printed", NULL },
        { "Line:", F_CHOICE, D_NONE, 0, "Line: the region's other edge", "x-axis|y=" },
        { "Line y=", F_EXPR, D_NONE, 1, "Line y=: the line, e.g. 2x+1\n(for Line: y= only)", "(for Line: y=)" },
        { "Line 2 y=", F_EXPR, D_NONE, 1, "Line 2: when two lines and the\ncurve bound the region", "(empty: one line)" },
        { "From=", F_NUM, D_NONE, 1, "From, To: the x values at the\nends (empty: where they meet)", "(empty: where they meet)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: where they meet)" } } },
    [XS_PFRAC] = { "Partial Fractions", "Partial Fractions", 6, (field_t const[]){
        { "Fraction=", F_EXPR, D_NONE, 0, "Fraction: as printed,\ne.g. (5x+1)/((x-1)(x+2))", NULL },
        { "Then:", F_CHOICE, D_NONE, 0, "Then: what part (b) asks", "Nothing more|Integrate|Binomial expansion" },
        { "From=", F_NUM, D_NONE, 1, "From, To: the limits for\nIntegrate (empty: +c)", "(empty: +c)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Terms=", F_WHOLE, D_NONE, 1, "Terms: how many terms for\nBinomial expansion (empty: 3)", "(empty: 3)" },
        { "Integral=", F_NUM, D_NONE, 1, "Integral: its value, when given to\nfind a letter such as k", "(to find a letter)" } } },
    [XS_PARAM] = { "Parametric Curve", "Parametric Curve", 11, (field_t const[]){
        { "x=", F_TEXPR, D_NONE, 0, "x, y: in terms of t (x," THETA ",T key),\ne.g. x=t" SQ ", y=2t", NULL },
        { "y=", F_TEXPR, D_NONE, 0, "sec" SQ "t: type 1" DIV "cos(t)" SQ, NULL },
        { "At t=", F_NUM, D_NONE, 1, "At t, or At x and At y: the point\nfor a tangent and normal", "(empty: none)" },
        { "At x=", F_NUM, D_NONE, 1, "At x, y: the point as given; its t\nis found", "(empty: none)" },
        { "At y=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "t from=", F_NUM, D_NONE, 1, "t from, t to: the range of t the\nquestion gives", "(empty: any)" },
        { "t to=", F_NUM, D_NONE, 1, NULL, "(empty: any)" },
        { "Area from x=", F_NUM, D_NONE, 1, "Area: under the curve, between\nthese x values", "(empty: none)" },
        { "Area to x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Cartesian:", F_CHOICE, D_NONE, 0, "Cartesian: its equation in x and y", "Not asked|Find it" },
        { "Stationary:", F_CHOICE, D_NONE, 0, "Stationary: the points where\ndy/dt=0", "Find them|Not asked" } } },
    [XS_BINOM] = { "Binomial Expansion", "Binomial Expansion", 6, (field_t const[]){
        { "Bracket=", F_EXPR, D_NONE, 0, "Bracket: as printed, with its\npower, e.g. (1+3x)" "\xe5\xc3", NULL },
        { "Terms=", F_WHOLE, D_TERMS, 0, "Terms: how many terms, 1 to 12", NULL },
        { "Estimate at x=", F_NUM, D_NONE, 1, "Estimate at x: the small x that\nmakes the question's number\n(empty: none)", "(empty: none)" },
        { "Integral from=", F_NUM, D_NONE, 1, "Integral from, to: when the\nexpansion is integrated\n(empty: none)", "(empty: none)" },
        { "Integral to=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Times=", F_EXPR, D_NONE, 1, "Times: what multiplies the bracket\nin the integral, e.g. 6x", "(empty: 1)" } } },
    [XS_SUBST] = { "Integration by Substitution", "By Substitution", 5, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 0, "f(x): what to integrate,\ne.g. 2x(x" SQ "+1)" "\xe5\xc3", NULL },
        { "Given as:", F_CHOICE, D_NONE, 0, "Given as: the substitution, u=x" SQ "+1\nor x=2sin " THETA, "u=...|x=..." },
        { "u=", F_EXPR, D_NONE, 0, "The substitution as printed\n(x typed in x=2sin x is the angle " THETA ")", NULL },
        { "From=", F_NUM, D_NONE, 1, "From, To: the limits, in x\n(both empty: no limits, +c)", "(empty: +c)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" } } },
    [XS_ROOT] = { "Root: Sign Change, Iteration", "Locate a Root", 10, (field_t const[]){
        { "f(x)=", F_EXPR, D_NONE, 1, "f(x): the root is where f(x)=0,\ne.g. x" "\xe5\xc3" "-2x-5", "(Iteration: g(x) is enough)" },
        { "From=", F_NUM, D_NONE, 1, "From, To: where the root lies\n(empty: no sign change)", "(empty: none)" },
        { "To=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Root to show=", F_NUM, D_NONE, 1, "Root to show: as printed, 0.432 (to\n3 d.p.); its interval is found", "(empty: none)" },
        { "Method:", F_CHOICE, D_NONE, 0, "Method: the one the question\nnames", "Newton-Raphson|Iteration x=g(x)" },
        { "g(x)=", F_EXPR, D_NONE, 1, "g(x): the iteration's formula,\nx=g(x) (Iteration only)", "(Iteration only)" },
        { "Start as:", F_CHOICE, D_NONE, 0, "Start as: what the question\ncalls the first value", "x" S0 "|x" S1 },
        { "Start=", F_NUM, D_NONE, 1, "Start: the first value\n(empty: no iterations)", "(empty: none)" },
        { "Steps=", F_WHOLE, D_STEPS, 0, "Steps: how many new values,\n1 to 20", NULL },
        ACCROW } },
    [XS_MODEL] = { "Exponential Model", "Exponential Model", 16, (field_t const[]){
        { "Model:", F_CHOICE, D_NONE, 0, "Model: as the question writes\nit (P=Ae^(kt): y is P, x is t)", "y=Ae^(kx)|y=ab^x|y=ax^n|y=c+Ae^(-kx)" },
        { "From:", F_CHOICE, D_NONE, 0, "From: what the question gives", "Two points|Line: gradient, intercept|Points on the log graph|Start value and rate|Half-life|Time to double|Start and % change" },
        { "Logs:", F_CHOICE, D_NONE, 0, "Logs: ln, or log (base 10)", "ln|log" },
        { "x" S1 "=", F_NUM, D_NONE, 1, "Two points (x, y) on the model", "(Two points)" },
        { "y" S1 "=", F_NUM, D_NONE, 1, NULL, "(Two points)" },
        { "x" S2 "=", F_NUM, D_NONE, 1, NULL, "(Two points)" },
        { "y" S2 "=", F_NUM, D_NONE, 1, NULL, "(Two points)" },
        { "Gradient=", F_NUM, D_NONE, 1, "Gradient, intercept: of the\nstraight line of the logs", "(Line)" },
        { "Intercept=", F_NUM, D_NONE, 1, NULL, "(Line)" },
        { "Find y at x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Find x for y=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "c=", F_NUM, D_NONE, 1, "c: the number added in the\nquestion's model, e.g. 21 in\n21+Ae^(-kt)", "(for y=c+Ae^(-kx))" },
        { "Rate at x=0:", F_NUM, D_NONE, 1, "Rate at x=0: how fast y changes at\nthe start, e.g. cooling at 7.5", "(Start value, rate)" },
        { "2nd model A=", F_NUM, D_NONE, 1, "2nd model: when the two are equal,\ne.g. y=500e^(1.4kx): A is 500 and\nk is 1.4K (K: the first one's k)", "(empty: only one)" },
        { "2nd model k=", F_EXPR, D_NONE, 1, NULL, "(1.4K, or a number)" },
        ACCROW } },
    [XS_DE] = { "Differential Equation", "Differential Equation", 11, (field_t const[]){
        { "Rate:", F_CHOICE, D_NONE, 0, "Rate: the question's d?/d?", XS_DE_RATES },
        { "Times=", F_EXPR, D_NONE, 1, "Times: the number in front of it,\n1200 in 1200dh/dt=24-5h", "(empty: 1)" },
        { "dy/dx=", F_EXPR, D_NONE, 0, "Its other side, in the same letters\n(ALPHA for each); k: to be found", NULL },
        { "When x=", F_NUM, D_NONE, 1, "The start values given\n(empty: the answer has +c)", "(empty: +c)" },
        { "y=", F_NUM, D_NONE, 1, NULL, "(empty: +c)" },
        { "Rate then=", F_NUM, D_NONE, 1, "To find a letter k: the rate at that\nmoment, or a second pair of values", "(empty: not given)" },
        { "and when x=", F_NUM, D_NONE, 1, NULL, "(empty: not given)" },
        { "y=", F_NUM, D_NONE, 1, NULL, "(empty: not given)" },
        { "Find x when y=", F_NUM, D_NONE, 1, "Then: the time it is reached, or\nthe value at a time", "(empty: none)" },
        { "Find y when x=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        ACCROW } },
    [XS_IMPLICIT] = { "Implicit Curve", "Implicit Curve", 7, (field_t const[]){
        { "Curve:", F_EQ, D_NONE, 0, "Curve: its equation in x and y,\ne.g. x" SQ "+xy+y" SQ "=7 (y: ALPHA Y)", NULL },
        { "At x=", F_NUM, D_NONE, 1, "At x, y: a point, for its\ntangent and normal (one of them\nis enough)", "(empty: none)" },
        { "At y=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Stationary:", F_CHOICE, D_NONE, 0, "Stationary: the points where\ndy/dx=0", "Find them|Not asked" },
        { "Meets again:", F_CHOICE, D_NONE, 0, "Meets again: whether the line at the\npoint meets the curve again", "Not asked|The normal|The tangent" },
        { "Its normal:", F_EQ, D_NONE, 1, "Its normal: when its equation is\ngiven, to find the letters p, q\nin the curve", "(empty: none)" },
        { "Its tangent:", F_EQ, D_NONE, 1, "Its tangent: when its equation\nis given, to find the letters", "(empty: none)" } } },
    [XS_RFORM] = { "R sin(x+" AL "), Max and Min", "R Form, Max, Min", 8, (field_t const[]){
        { "Expression=", F_EXPR, D_NONE, 0, "Expression: a sin x+b cos x,\ne.g. 2sin x+5cos x", NULL },
        { "Form:", F_CHOICE, D_NONE, 0, "Form: the one the question asks", "R sin(x+" AL ")|R sin(x-" AL ")|R cos(x+" AL ")|R cos(x-" AL ")" },
        { "Max, min of=", F_EXPR, D_NONE, 1, "Max, min of: made from it,\nthe model as printed, such as\n3+4cos(0.5t)-2sin(0.5t)", "(empty: same)" },
        { "Its greatest is=", F_NUM, D_NONE, 1, "Its greatest is: when it is given,\nto find a letter such as A", "(empty: not given)" },
        { "x stands for=", F_EXPR, D_NONE, 1, "x stands for: the angle in the\nmodel, e.g. 30t (to find when)", "(empty: x)" },
        { "Value at t=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "Time below=", F_NUM, D_NONE, 1, "Time below: a level, 0 for the\nwater: how long it is under it in\neach turn", "(empty: none)" },
        ACCROW } },
    [XS_RATES] = { "Connected Rates of Change", "Rates of Change", 5, (field_t const[]){
        { "y=", F_EXPR, D_NONE, 0, "y: with its letter, 4" DIV "3" PI "r" CUBE "\nor V=4" DIV "3" PI "r" CUBE ". A tank with a flat\nbase: V=base area\xa9" "h", NULL },
        { "Given:", F_CHOICE, D_NONE, 0, "Given: the rate the question gives\n(none: how fast y changes at x)", "dy/dt|dx/dt|No rate: find dy/dx" },
        { "Rate=", F_EXPR, D_NONE, 1, "Rate: its value, e.g. 5, or in the\nletter: in-out, 0.48-0.1h", "(for a rate given)" },
        { "At x=", F_NUM, D_NONE, 1, "At x: the moment asked\n(empty: in terms of x)", "(empty: in terms of x)" },
        ACCROW } },
    [XS_ASSUME] = { "Assumptions, Comment on a Model", "Assumptions, Comments", 1, (field_t const[]){
        { "About:", F_CHOICE, D_NONE, 0, "About: what the question asks\nabout. ___: its own thing", "Refine, improve a model|What a constant means|String, rope, cable, wire|Rod, tow bar|Beam, plank, uniform rod|Ball thrown or falling|Pulley, smooth surface|Friction at rest, " MU "|Constant acceleration, speed|A better mechanics model|Predicting outside the data|Growth for a long time|Decay or cooling|Model gives a negative|Savings, interest, prices|Mistake: an expansion|Mistake: small angles|Trapezium rule: over, under|Crate, box, car|Proof from a few cases|Velocity graph: straight lines" } } },
    [XS_VTGRAPH] = { "Velocity-Time Graph", "Velocity-Time Graph", 6, (field_t const[]){
        { "Times=", F_EXPR, D_NONE, 1, "Each corner of the graph, commas\nbetween: its times, 0,5,12; its\nvelocities, 0,8,8", "(empty: how to sketch)" },
        { "Velocity=", F_EXPR, D_NONE, 1, NULL, "(empty: how to sketch)" },
        { "Distance=", F_NUM, D_NONE, 1, "The area, if given: finds a\nletter in the lists above", "(empty: none)" },
        { "Displacement=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        { "At t=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        ACCROW } },
    [XS_WAVE] = { "Sine or Cosine Model", "Sine, Cosine Model", 12, (field_t const[]){
        { "Model:", F_CHOICE, D_NONE, 0, "Model: as the question writes it;\nits letters are y, a, b, k, " AL " here", "y=a+b sin(kt+" AL ")|y=a+b cos(kt+" AL ")|y=|b sin(kt+" AL ")|" },
        { "a=", F_NUM, D_NONE, 1, "Fill in what is printed or given;\nthe rest is found", "(empty: found)" },
        { "b=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "k=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { AL "=", F_NUM, D_NONE, 1, NULL, "(empty: found)" },
        { "Greatest y=", F_NUM, D_NONE, 1, "What the question gives", "(empty: not given)" },
        { "Least y=", F_NUM, D_NONE, 1, NULL, "(empty: not given)" },
        { "y at t=0:", F_NUM, D_NONE, 1, "y at t=0: the value at the start", "(empty: not given)" },
        { "At t=0:", F_CHOICE, D_NONE, 0, "At t=0: which way it goes first", "Going up|Going down" },
        { "Period=", F_NUM, D_NONE, 1, "Period: the time for one full\nturn or cycle", "(empty: not given)" },
        { "Find y at t=", F_NUM, D_NONE, 1, NULL, "(empty: none)" },
        ACCROW } },
};
/* Edexcel: more rows under a type's own (their numbers stay: x_solve.c reads them by place), or a row that may be empty */
static field_t const more_cond[] = {
    { "P(A given not B)=", F_NUM, D_NONE, 1, "Empty: found.\nnot B: B', everything outside B", "" },
    { "P(B given not A)=", F_NUM, D_NONE, 1, NULL, "" },
    { "Only A=", F_NUM, D_NONE, 1, "Only A: in A and not in B", "(empty: found)" },
    { "Only B=", F_NUM, D_NONE, 1, NULL, "(empty: found)" } };           /* (neither: a row of both boards) */
#define AIM { "Aim %=", F_NUM, D_NONE, 1, "Aim: a percentage to compare\nwith, e.g. 95% to be accepted", "(empty: none)" }
static field_t const more_normal[] = {
    { "Given X from=", F_NUM, D_NONE, 1, "\"Given that\" X is between these:\nof those only, how likely is\nFrom<X<To (or x) above", "(empty: none)" },
    { "Given X to=", F_NUM, D_NONE, 1, NULL, "(empty: none)" }, AIM };
static field_t const more_binom[] = {
    { "Given X from=", F_WHOLE, D_NONE, 1, "\"Given that\" X is one of these,\nboth ends included: given more\nthan 2 is from 3", "(empty: none)" },
    { "Given X to=", F_WHOLE, D_NONE, 1, NULL, "(empty: none)" }, AIM };
/* the two events an independence question names (x_solve_stats.h's ev_of, the same order) */
#define EVENTS(A, B, C) "Whole circles|" A "|" B "|" C "|not " A "|not " B "|not " C "|" A " and " B "|" A " and " C "|" B " and " C \
    "|" A " and not " B "|" A " and not " C "|" B " and not " A "|" B " and not " C "|" C " and not " A "|" C " and not " B \
    "|" A " or " B "|" A " or " C "|" B " or " C "|neither " A " nor " B "|neither " A " nor " C "|neither " B " nor " C
#define EVENT1 "Independent? The two events the\nquestion names: \"B and not A\"\nwith C (or test whole circles)"
static field_t const more_venn[] = {
    { "Test event 1:", F_CHOICE, D_NONE, 0, EVENT1, EVENTS("A", "B", "C") },
    { "Test event 2:", F_CHOICE, D_NONE, 0, NULL, EVENTS("A", "B", "C") } };
static field_t const more_p3venn[] = {
    { "Test event 1:", F_CHOICE, D_NONE, 0, "Independent? The two events the\nquestion names: \"2nd and not 1st\"\nwith 3rd (or test whole circles)", EVENTS("1st", "2nd", "3rd") },
    { "Test event 2:", F_CHOICE, D_NONE, 0, NULL, EVENTS("1st", "2nd", "3rd") } };
static field_t const more_data[] = {
    { "Class ends:", F_EXPR, D_NONE, 1, "Grouped data: 0,5,10 for 0-5 and\n5-10 (0-4, 5-9 rounded: type\n-0.5,4.5,9.5), and Frequency", "(not grouped)" },
    { "Percentile=", F_NUM, D_NONE, 1, "Percentile: 90 for the 90th\n(grouped data)", "(empty: none)" },
    { "Coding:", F_EQ, D_NONE, 1, "Coding: as printed, e.g.\ny=(x-1000)/10. The mean and SD of\nboth are found", "(empty: none)" },
    { "Typed are:", F_CHOICE, D_NONE, 0, "Typed are: the numbers above are\nof y (the coded one) or of x", "The coded (y)|The original (x)" } };
static field_t const more_fdrv[] = {
    { "Letters are:", F_CHOICE, D_NONE, 0, "Letters are: if the question says\nthey are integers, or distinct", "Any numbers|Whole numbers|Whole, different" },
    { "Total of two X=", F_NUM, D_NONE, 1, "Total: X is taken twice,\nindependently: P(their total)", "(empty: none)" } };
static field_t const more_conn[] = {
    { "m" S1 " moves:", F_CHOICE, D_NONE, 0, "One on a slope: which way m" S1 "\ngoes, when the question says", "Found from the masses|Up the slope|Down the slope" },
    { "Slope given as:", F_CHOICE, D_NONE, 0, "Slope: for tan " THETA "=3/4, set tan " THETA "\nand type 3/4 at Slope angle", "Degrees|sin " THETA "|cos " THETA "|tan " THETA } };
/* EDXFIX2: 9MA0/01 Oct21 Q15: every case up to n=4, and "given m^3+5 is odd, prove that m is even" */
static field_t const more_proof[] = {
    { "Letter from=", F_WHOLE, D_NONE, 1, "Letter from, to: when the question\nsays e.g. n\x10" "4 (each case is tried)", "(empty: 1)" },
    { "Letter to=", F_WHOLE, D_NONE, 1, NULL, "(empty: no end)" } };
static field_t const proof_do = { "Do:", F_CHOICE, D_NONE, 0, "Given it: for \"given m" CUBE "+5 is odd,\nshow m is even\" choose Is: odd, then\nDo: Given it, letter even",
    "Prove it|Counter example|Prove by contradiction|Given it, letter even|Given it, letter odd|Given it, letter a multiple" };
static field_t const btest_x = { "x=", F_WHOLE, D_NONE, 1, "x: how many in the sample have\nit (empty: the critical region)", "(empty: critical region)" };
/* GCSE: speed only, no displacement (t_vtgraph) */
static form_t const gcse_vt = { "Speed-Time Graph", "Speed-Time Graph", 4, (field_t const[]){
    { "Times=", F_EXPR, D_NONE, 0, "Each corner of the graph, commas\nbetween: its times, 0,5,12; its\nspeeds, 0,8,8", NULL },
    { "Speeds=", F_EXPR, D_NONE, 0, NULL, NULL },
    { "Distance=", F_NUM, D_NONE, 1, "The distance, if given: finds a\nletter in the lists above", ENONE },
    ACCROW } };
static field_t const more_btest[] = {
    { "Each tail:", F_CHOICE, D_NONE, 0, "Critical region: the rule, or \"as\nclose as possible to\" the level\n(\x11: to half of it in each tail)", "Not over the level|Closest to the level" } };
/* X(type, its rows, 1: AQA has them too, a row in place of the form's row 4) */
#define MORES(X) X(XS_COND, more_cond, 0, NULL) X(XS_NORMAL, more_normal, 0, NULL) X(XS_BDIST, more_binom, 0, NULL) X(XS_VENN, more_venn, 0, NULL) \
    X(XS_P3VENN, more_p3venn, 1, NULL) X(XS_P3DATA, more_data, 0, NULL) X(XS_FDRV, more_fdrv, 0, NULL) X(XS_CONNECT, more_conn, 0, NULL) \
    X(XS_BTEST, more_btest, 0, &btest_x) X(XS_PROOF, more_proof, 0, &proof_do)
#define MORE(t, m, both, r) { t, sizeof m / sizeof *m, both, m, r },
static struct { uint8_t t, n, both; field_t const *f, *r4; } const more[] = { MORES(MORE) };
#define NMORE (int)(sizeof more / sizeof *more)
#define NEFORMS (int)(sizeof eforms / sizeof *eforms)
/* the names stay in the core, for the lists and searches (x_names.c, parts.h) */
PART_KEEP(sforms) = { sforms, XS_N, sizeof *sforms, .texts = 2, .text = { offsetof(form_t, menu), offsetof(form_t, title) } };
PART_KEEP(gform) = { &gcse_vt, 1, sizeof gcse_vt, .texts = 2, .text = { offsetof(form_t, menu), offsetof(form_t, title) } };
PART_KEEP(eforms) = { eforms, NEFORMS, sizeof *eforms, .texts = 2, .text = { offsetof(form_t, menu), offsetof(form_t, title) } };
/* how many rows ef[] has to hold, and whether a type has a form of its own in eforms[] too (its rows here would never show):
   both are known when it is built, and a wrong one stops the build */
#define MORE_ROWS(t, m, both, r) + sforms[t].nf + (int)(sizeof m / sizeof *m)
#define MORE_TWICE(t, m, both, r) || ((t) < NEFORMS && eforms[(t) < NEFORMS ? (t) : 0].f)
extern void more_rows_dont_fit_ef(void) __attribute__((error("ef[] in sform() is too small for the rows of MORES")));
extern void more_type_in_eforms(void) __attribute__((error("a type of MORES has a form in eforms[]: put its rows there")));
static int more_at = -1;            /* where they start: EXE goes past them to Execute, as in the form without them (UP reaches them) */
static int more_of(int t)           /* type t's place in more[]; -1: it keeps its form */
{
    for(int i = 0; i < NMORE; i++) if(more[i].t == t) return more[i].both || xs_board(t)->edx ? i : -1;
    return -1;
}
static form_t const *sform(int t)      /* type t's form, with the exam board (the ladder and the types after it: Edexcel's only) */
{
    static form_t eform[NMORE];         /* (one for each type: a form in use stays while another is asked about) */
    static field_t ef[137];             /* their rows, one type after the other (here, not on the heap: they point into the pack) */
    static int used;
    if((0 MORES(MORE_ROWS)) > (int)(sizeof ef / sizeof *ef)) more_rows_dont_fit_ef();
    if(0 MORES(MORE_TWICE)) more_type_in_eforms();
    if(xs_board(t)->edx && t < (int)(sizeof eforms / sizeof *eforms) && eforms[t].f) return &eforms[t];
    if(t == XS_VTGRAPH && board_gcse()) return &gcse_vt;
    int i = more_of(t), n = sforms[t].nf;
    if(i < 0) return &sforms[t];
    if(!eform[i].f) {
        field_t *f = ef + used;
        used += n + more[i].n;
        memcpy(f, sforms[t].f, n * sizeof *f);
        memcpy(f + n, more[i].f, more[i].n * sizeof *f);
        if(more[i].r4) f[4] = *more[i].r4;
        if(t == XS_NORMAL) f[5].desc = "Probability: of that. Median:\n0.5, quartiles: 0.25 and 0.75\n(empty: no x to find)";       /* 9MA0/31 Oct20 Q5d */
        eform[i] = sforms[t];
        eform[i].f = f;
        eform[i].nf = (uint8_t)(n + more[i].n);
    }
    return &eform[i];
}
static int solve_t;                     /* V1SOLVE: the question type on X_SOLVE */
static note_hit_t topic_due;            /* V210NOTES: TOOLS > Topic Notes: which, and that it was picked */
static bool topic_wanted;
static bool carry_live;                 /* V1SOLVE2: a solution was found: a new type takes what it carries */
static expr_t *carried[MAXF];           /* V1SOLVE2: the fields filled from it (blue while unchanged) */
static form_t aform;                    /* NOV3FIX3: Area, with Line y= only when Line: is y= */
static void area_rows(void);
static form_t tform;                    /* HOMES4: Transformation and Range, with the graphs as the options */
static char transf_rev[620], transf_note[64];     /* UX7: Transformation the other way round */
static bool transf_reversed, transf_trig;
/* UX7: "(60, 4)" -> "(60°, 4)": a degree sign after a vector's first entry */
static void deg_first(expr_t *e)
{
    if(!e) return;
    int depth = 0;
    for(int k = 0; k < e->n; k++) {
        if(e->it[k].kind != IT_CHAR) continue;
        if(e->it[k].code == '(') depth++;
        else if(e->it[k].code == ')') depth--;
        else if(e->it[k].code == ',' && depth == 1) { cursor_t c = { e, k }; m2_insert_string(&c, "\x9c"); return; }
    }
}
static char ttag[720];
static int tmap[20];                    /* option -> Graph&Table row */

//--- State ------------------------------------------------------------------------------

static expr_t *fx[X_COUNT][MAXF];       /* the typed fields (NULL: empty), kept while CG100+ runs */
static form_t const *form;
static expr_t **fv;                     /* its fields */
static int which, line, off;
/* V1SOLVE: what an empty field means, in grey (a solve form's tag that starts with '(') */
static bool solve_ph(field_t const *f) { return which == X_SOLVE && f->tag && f->tag[0] == '(' && f->kind != F_HEAD && f->kind != F_CHOICE; }
static bool must_ph(field_t const *f) { return which == X_SOLVE && f->tag && !strcmp(f->tag, "?"); }
static expr_t *given;                   /* HOMES2: F_GIVEN's f(x), as shown */
static char given_ascii[400];           /* ... and as the commands read it */
static char given_name[2];              /* HOMES2: the matrix's letter (With Letters) */
static expr_t *given_grid;              /* ... and its cells, for the Working's first row */
static char a[MAXF][200];               /* the fields as the commands read them */
static uint8_t ch[X_COUNT][MAXF];       /* HOMES3: F_CHOICE's option (NOV1FIX2: Start as x0 at first; EXE opens its list) */
static void area_rows(void) { aform = forms[X_AREA]; aform.nf = ch[X_AREA][3] == 1 ? 5 : 4; }
/* PFIX3: a field's name; the iterations' start row is named from Start as (x0= or x1=) */
static char const *fname(field_t const *f)
{
    if(which == X_SOLVE) {      /* V1SOLVE2: a differential equation's letters */
        char const *n = xs_field_name(solve_t, (int)(f - form->f), ch[X_SOLVE]);
        if(solve_t == XS_DE && f == &form->f[2] && fx[X_SOLVE][1] && fx[X_SOLVE][1]->n) {     /* "1200dh/dt=" (its number, if it fits) */
            static char b[24];
            expr_t const *e = fx[X_SOLVE][1];
            int k = 0;
            for(int i = 0; i < e->n && k >= 0; i++) k = e->n < 7 && e->it[i].kind == IT_CHAR && (e->it[i].code == '.' || (e->it[i].code >= '0' && e->it[i].code <= '9')) ? (b[k] = (char)e->it[i].code, k + 1) : -1;
            snprintf(b + (k > 0 ? k : 0), sizeof b - (k > 0 ? k : 0), "%s%s", k > 0 ? "" : "\xe5\x94", n);
            return b;
        }
        if(n) return n;
    }
    if((which == X_NEWTON || which == X_FIXED) && form == &forms[which] && f == &form->f[2]) return ch[which][1] ? "x" S1 "=" : "x" S0 "=";
    return f->name;
}
static bool in_dist;                    /* HOMES3: opened from Distribution (its tabs) */
static bool force_lower;                /* HOMES3: one row's letters in lower case (m in the auxiliary equation) */
/* HOMES3: Form a DE's equation for First Order (X_DE1F): its letters, and f in them */
static form_t fform;
static char f_lab[3][16];
static int f_dep, f_ind;
static expr_t *f_rhs;
static bool f_ok, want_solve;
/* HOMES3: Discrete (Table): x and P(X=x) in two columns */
#define TMAX 20
static expr_t *tcell[TMAX][2];
static int tcol;

/* HOMES3: the DE types keep their letters as typed (A, B, K are constants; y is Y) */
static bool caps(void) { return which >= X_DE1 && which <= X_FRATES; }
static bool is_de(void) { return which >= X_DE1 && which <= X_DE1F; }
/* CRITCALCFIX: Lowercase Letters in a differential equation: y small as typed, the constants A, B, C capital on
   every row (A cos x drawn small is acos x) */
static bool de_small(void) { return os_extras && m2_lower && (which == X_DE1 || which == X_DE2 || which == X_DESYS); }
static bool is_formed(void) { return which >= X_FPROP && which <= X_FRATES; }
/* HOMES4: opened from Calculate > TOOLS (OK on the Result puts the answer in the line) */
static bool calcx(void) { return which >= X_ISUB && which <= X_CISBIN; }
static expr_t *paste_x, *paste_d;       /* what OK puts in the Calculate line (NULL: the first row) */
static expr_t *pasted;                  /* set by OK: for xq_calc's caller */
static bool show_asc;                   /* a series: rising powers, 1+3x+3x² (as Calculate) */

/* V110FMMECH: after a long label "(empty: to find)" would run under the pencil: "(to find)" there */
static char const *solve_tag(field_t const *f, int x)
{
    static char const *const s[][2] = { { "(empty: to find)", "(to find)" }, { "(empty: none)", "(none)" }, { "(empty: 0)", "(0)" }, { "(empty: uniform)", "(uniform)" }, { "(empty: smooth)", "(smooth)" },
        { "(empty: a rod)", "(a rod)" }, { "(empty: half-way)", "(half-way)" }, { "(empty: at 90" DEG ")", "(90" DEG ")" }, { "(empty: the x-axis)", "(x-axis)" }, { "(empty: at B)", "(at B)" }, { "(empty: not needed)", "(not needed)" },
        { "(empty: all the same)", "(the same)" }, { "(empty: a table)", "(a table)" }, { "(empty: " THETA ")", "(" THETA ")" }, { "(empty: 90" DEG ")", "(90" DEG ")" },
        { "(empty: from data)", "(from data)" }, { "(empty: all of them)", "(all)" }, { "(empty: the curve only)", "(the curve)" }, { "(empty: the nth)", "(the nth)" } };
    bool fo = (solve_t >= XS_FREC && solve_t <= XS_NERR) || (solve_t >= XS_SPGF && solve_t <= XS_SESTM) || solve_t == XS_FCON || solve_t == XS_FARC;    /* V200FMOPTS */
    if((!fo && (solve_t < XS_MDIM || solve_t > XS_MSAY)) || x + os_text_width(OSF_MENU, f->tag) <= 354) return f->tag;
    for(int i = 0; i < (int)(sizeof s / sizeof *s); i++) if(!strcmp(f->tag, s[i][0])) return s[i][1];
    return f->tag;
}

/* A row's grey hint. V200LANGTEXT: in a language it is often longer: without its "empty: " then, or not at all where that is
   too long as well (TOOLS > Input Descriptions says it): never cut */
static void put_hint(int x, int y, bool lit, char const *g)
{
    uint16_t c = lit ? OS_WHITE : 0x8410;
    int room = at_right(lit ? 360 : 382) - x;
    if(lang_cur && os_text_width(OSF_MENU, g) > room) {
        char const *t = TR(g), *in = *t == '(' ? strstr(t, ": ") : NULL;
        char s[80];
        if(!in || strlen(in) > sizeof s - 2) return;
        snprintf(s, sizeof s, "(%s", in + 2);
        if(os_text_raw_width(OSF_MENU, s) <= room) os_text_raw(x, y, OSF_MENU, c, s);
        return;
    }
    os_text(x, y, OSF_MENU, c, g);
}

/* F_CHOICE: option k of tag */
static void choice_text(field_t const *f, int k, char *out, int size)
{
    char const *s = f->tag;
    while(k-- > 0 && strchr(s, '|')) s = strchr(s, '|') + 1;
    char const *e = strchr(s, '|');
    int n = e ? (int)(e - s) : (int)strlen(s);
    if(n >= size) n = size - 1;
    memcpy(out, s, n);
    out[n] = 0;
}
static int choice_count(field_t const *f)
{
    int n = 1;
    for(char const *s = f->tag; *s; s++) n += *s == '|';
    return n;
}

typedef struct {
    char lab[64];               /* Casio codes */
    expr_t *x, *d;              /* exact, decimal (NULL: the same); both NULL: a line of text */
    bool blue;
    char const *unit;           /* after the value ("" none) */
    bool wrap;                  /* UX9: a headline sentence: wrapped in the Working's font, never scrolled */
} row_t;
static row_t rows[MAXR];
static int nrows, res_first, res_shown;
static int res_head = -1, res_hx;
#define RES_X 18                        /* UX9: the Result tab's left edge and width */
#define RES_W (at_right(374) - RES_X)      /* UX9: the headline's rows (-1: up to the first note), LEFT/RIGHT's offset */
static bool res_dec, any_dec;
static char const *res_unit = "";
static expr_t **work_rows;
static int work_n;
static int letter_said;                 /* 1: the Working's first row is the stored letters' note, on the Result already */
static expr_t *work_q;

static void free_results(void)
{
    letter_said = 0;
    for(int i = 0; i < nrows; i++) { m2_free(rows[i].x); m2_free(rows[i].d); rows[i].wrap = false; }
    nrows = 0;
    res_head = -1;
    res_hx = 0;
    for(int i = 0; i < work_n; i++) m2_free(work_rows[i]);
    free(work_rows);
    work_rows = NULL;
    work_n = 0;
    m2_free(work_q);
    work_q = NULL;
    m2_free(paste_x); m2_free(paste_d);
    paste_x = paste_d = NULL;
}

/* NOV2FIX1: Trapezium: Ordinates typed sets Strips (one fewer), and the other way; emptied: both back to 5 and 4 */
static int trap_strips;                 /* the strips of the last Execute (the result's "Ordinates: 5, Strips: 4") */
static void trap_sync(int i)
{
    int o = i == 4 ? 5 : 4;
    m2_free(fv[o]);
    fv[o] = NULL;
    if(!fv[i]) return;
    char t[24];
    m2_to_ascii(fv[i], t, sizeof t);
    char *end;
    long n = strtol(t, &end, 10);
    if(*end || end == t) return;        /* (not a whole number: Execute says so) */
    n += i == 4 ? -1 : 1;
    fv[o] = m2_new(NULL, 0, false);
    cursor_t c = { fv[o], 0 };
    snprintf(t, sizeof t, "%ld", n);
    m2_insert_string(&c, t);
}

/* NOV3FIX1: Trig Solve with an end typed in π (AQA 7357/1 Jun21 Q8b: 0 < θ < 2π): radians for this solve,
   whatever the angle unit (2π was read as 2π degrees: "No Solution") */
static bool trig_pi(void)
{
    if((which != X_TRIG && !(which == X_SOLVE && solve_t == XS_TRIG)) || !fv || !os_extras) return false;     /* (+ off: the plain OS's way, as before) */
    for(int i = 1; i <= 2; i++) {
        if(!fv[i]) continue;
        char t[80];
        m2_to_ascii(fv[i], t, sizeof t);
        if(strstr(t, "pi")) return true;
    }
    return false;
}

/* an empty field's value, as shown and as given to the command */
static char const *default_shown(field_t const *f)
{
    if(f->def == D_TO && trig_pi()) return "2" PI;
    if(f->def == D_FROM) return "0";
    if(f->def == D_TO) return ev_angle == ANGLE_DEG ? "360" : ev_angle == ANGLE_GRA ? "400" : "2" PI;
    if(f->def == D_STEPS) return "4";
    if(f->def == D_STRIPS) return "4";
    if(f->def == D_ORDS) return "5";
    if(f->def == D_TERMS) return "4";
    if(f->def == D_POWER) return "3";
    if(f->def == D_ONE) return "1";
    if(f->def == D_G98) return "9.8";      /* V1SOLVE */
    return NULL;
}
static char const *default_ascii(field_t const *f)
{
    if(f->def == D_TO && trig_pi()) return "2pi";
    if(f->def == D_TO) return ev_angle == ANGLE_DEG ? "360" : ev_angle == ANGLE_GRA ? "400" : "2pi";
    return default_shown(f);
}
static char const *unit_of(field_t const *f)
{
    if(which == X_SOLVE && f->kind == F_NUM && f->tag && f->tag[0] != '(' && f->tag[0] != '?') return f->tag;      /* V1SOLVE: m/s, N, ... */
    if(f->kind != F_ANGLE) return "";
    if(trig_pi()) return "rad";
    return ev_angle == ANGLE_DEG ? DEG : ev_angle == ANGLE_GRA ? "gra" : "rad";
}

static int put_label(int x, int y, char const *s, uint16_t fg);

//--- Setup ------------------------------------------------------------------------------

static void put_unit(int y, uint16_t fg, char const *u)
{
    if(u[0]) eq_put(at_right(358) - os_text_width(OSF_MENU, u), y + 3, OSF_MENU, fg, u);
}

/* PERF2: the height of a row being typed in: 24, or as tall as a fraction (or another tall
   template) typed in it needs, so that the rows under it move down instead of being drawn over */
static int edit_h(expr_t const *e)
{
    int w, up, down;
    m2_measure(e, &w, &up, &down);
    return up > 6 || down > 24 ? up + (down > 24 ? down : 24) + 2 : 24;     /* (a power's few rows above fit, as before) */
}

/* The line being typed, in its row (top, rh: edit_h) between x and x1: it scrolls sideways
   to keep the cursor in view and draws nothing outside the row (PERF2: it was drawn on a
   white patch over the rows above and below, and ran off the right edge) */
static void draw_typed(expr_t const *e, cursor_t const *c, int x, int top, int rh, int x1)
{
    int w, up, down;
    m2_measure(e, &w, &up, &down);
    field_line(e, c, x, x1, rh > 24 ? top + 1 + up : top, rh > 24 ? top : top - up, top + rh - 1);
}

static void pencil_at(int y)
{
    static uint16_t const pr[15] = { 0x0018, 0x003c, 0x001e, 0x00ce, 0x01e4, 0x03f0, 0x07f0,
        0x0fe0, 0x1fc0, 0x3f80, 0x7f00, 0xfe00, 0xfc00, 0xf800, 0xf000 };
    for(int j = 0; j < 15; j++)
        for(int i = 0; i < 15; i++)
            if((pr[j] >> (15 - i)) & 1) eq_bar(at_right(362 + i), y + 4 + j, at_right(362 + i), y + 4 + j, OS_WHITE);
}

static void scroll_bar(int first, int shown, int total)
{
    int track = at_bottom(192) - VALUE_Y;
    int y0 = VALUE_Y + track * first / total, y1 = VALUE_Y + track * (first + shown) / total - 1;
    eq_bar(LIST_SB_X, y0, LIST_SB_X, y1, OS_BLACK);
    eq_bar(LIST_SB_X - 1, y0 + 1, LIST_SB_X + 1, y1 - 1, OS_BLACK);
}

extern bopti_image_t img_dist_tabs_setup, img_dist_tabs_results;
/* the Equation app's tabs, or Distribution's (HOMES3) */
static void tabs(bool result)
{
    if(in_dist) os_tabs(result ? &img_dist_tabs_results : &img_dist_tabs_setup);
    else eq_tab_bar(result ? TB_SOLVED : TB_SETUP);
}

static void draw_table(expr_t const *edit, cursor_t const *cur);
static bool pick_choice(int fi);
void dist_blank(void);                  /* dist.c: white, with Distribution's status bar */
static void xblank(void) { if(in_dist) dist_blank(); else eq_blank(); }

/* UX9: a row with a fraction in it (n=1/2) is as tall as the fraction in the small font needs,
   so that it no longer runs into the rows above and below; every other row 24 */
static expr_t *small_field(int i)
{
    if(i >= form->nf || !fv[i]) return NULL;
    int w, up, down;
    m2_measure(fv[i], &w, &up, &down);
    if(!(up > 0 || down > 24)) return NULL;
    if(which < X_DE1 && !(up > 6 || down > 24)) return NULL;     /* PERF2: a fraction in every form (a power as before) */
    expr_t *sm = m2_copy(fv[i], NULL, 0);
    if(sm) m2_set_small(sm);
    return sm;
}
static expr_t const *row_edit;      /* PERF2: the line being typed (row_h of the lit line) */
static int row_h(int i)
{
    if(row_edit && i == line) return edit_h(row_edit);
    expr_t *sm = small_field(i);
    if(!sm) return 24;
    int w, up, down;
    m2_small_mid = true;
    m2_measure(sm, &w, &up, &down);
    m2_small_mid = false;
    m2_free(sm);
    return up + down > 24 ? up + down + 2 : 24;      /* x cubed fits its 24 rows as before; 1/2 does not */
}
static int row_y(int i)
{
    int y = 0;
    for(int j = 0; j < i; j++) y += row_h(j);
    return y;
}
/* UX9: a model line with a power, "(a+bx)^n", in the small maths font (blue), as the heading's text */
static void head_maths(char const *s, int x, int y)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return;
    cursor_t c = { e, 0 };
    char t[40];
    char const *p = strchr(s, '^');
    int n = p ? (int)(p - s) : (int)strlen(s);
    if(n >= (int)sizeof t) n = sizeof t - 1;
    memcpy(t, s, n);
    t[n] = 0;
    m2_insert_string(&c, t);
    if(p) { m2_insert_pow(&c, NULL); m2_insert_string(&c, p + 1); }
    m2_set_small(e);
    int w, up, down;
    m2_measure(e, &w, &up, &down);
    m2_draw_color(e, x, y + (24 - up - down) / 2 + up, EQ_BLUE);
    m2_free(e);
}

static void draw_setup_with(expr_t const *edit, cursor_t const *cur)
{
    if(which == X_DTABLE) { draw_table(edit, cur); return; }
    xblank();
    eq_put(0, 24, OSF_MATH, EQ_BLUE, lang_fit(form->title, OSF_MATH, 382));
    row_edit = edit;
    int nf = form->nf, edit_x = 0, edit_y = 0, edit_top = 0, edit_rh = 24;
    if(row_y(line) < off) off = row_y(line);
    int next = row_y(line < nf ? line + 2 : line + 1);
    if(next - off > WINDOW) off = next - WINDOW;
    for(int i = 0; i <= nf; i++, page_row_end()) {
        int y = VALUE_Y + row_y(i) - off, rh = row_h(i);
        if(!page_row(y, rh, VALUE_Y, TO_TABS)) continue;
        y += (rh - 24) / 2;             /* UX9: a row as tall as its fraction: its label in the middle */
        bool lit = i == line && !edit;
        if(i == nf) {
            dsubimage(FR_X + at_right(289), FR_Y + y, &img_eq_execute, 0, lit ? 24 : 0, 90, 24, DIMAGE_NONE);
            if(lit) theme_sel_pill(FR_X + at_right(289), FR_Y + y, FR_X + at_right(289) + 90 - 1, FR_Y + y + 24 - 1);
            continue;
        }
        field_t const *f = &form->f[i];
        if(f->kind == F_HEAD) { if(strchr(f->name, '^')) head_maths(f->name, 6, y); else eq_put(6, y + 3, OSF_MENU, EQ_BLUE, which == X_SOLVE && solve_t == XS_VECT ? fname(f) : f->name); continue; }
        if(f->kind == F_GIVEN) {
            int gx = put_label(18, y, f->name, OS_BLACK);
            if(given) {
                m2_clip_x(gx, at_right(377));
                m2_draw_color(given, gx, y, OS_BLACK);
                m2_clip_x(-1000, 1000);
            }
            continue;
        }
        uint16_t fg = lit ? OS_WHITE : OS_BLACK;
        if(lit) eq_bar(0, y - (rh - 24) / 2, list_end(row_y(nf + 1) > WINDOW), y - (rh - 24) / 2 + rh - 1, OS_BLACK);     /* V101FIX */
        int x = put_label(18, y, fname(f), fg);
        if(f->kind <= F_TEXPR) x += 6;
        if(edit && i == line) { edit_x = x; edit_y = y; edit_top = y - (rh - 24) / 2; edit_rh = rh; continue; }
        if(f->kind == F_CHOICE) {
            char t[40];
            choice_text(f, ch[which][i], t, sizeof t);
            eq_put(x + 6, y + 3, OSF_MENU, fg, t);
            if(lit) pencil_at(y);
            continue;
        }
        if(fv[i]) {
            m2_clip_x(x, at_right(f->kind == F_ANGLE ? 340 : 358));
            int w, up, down;
            m2_measure(fv[i], &w, &up, &down);
            expr_t *sm = (which >= X_DE1 ? up > 0 || down > 24 : up > 6 || down > 24) ? m2_copy(fv[i], NULL, 0) : NULL;
            if(sm) {
                /* HOMES3: a fraction in a field in the small font, so that it fits its row */
                m2_set_small(sm);
                m2_small_mid = true;            /* NOV0FIX1 */
                m2_measure(sm, &w, &up, &down);
                m2_draw_color(sm, x, y + (24 - up - down) / 2 + up, fg);
                m2_small_mid = false;
                m2_free(sm);
            }
            else m2_draw_color(fv[i], x, y, which == X_SOLVE && !lit && fv[i] == carried[i] ? EQ_BLUE : fg);    /* V1SOLVE2 */
            m2_clip_x(-1000, 1000);
        }
        else if(default_shown(f)) eq_put(x, y, OSF_MATH, fg, default_shown(f));
        else if(solve_ph(f)) {                      /* V1SOLVE */
            char const *g = xs_field_tag(solve_t, (int)(f - form->f), ch[X_SOLVE]);     /* V110MATHS2 */
            put_hint(x + 4, y + 4, lit, g ? g : solve_tag(f, x + 4));      /* (clear of the =) */
        }
        else if(must_ph(f)) {                       /* V200FMOPTS: a row that the choice above needs, or makes idle */
            char const *g = xs_field_tag(solve_t, (int)(f - form->f), ch[X_SOLVE]);
            if(g) put_hint(x, y + 4, lit, g); else eq_put(x, y, OSF_MATH, fg, "?");
        }
        else if(f->def == D_ALLX) put_hint(x, y + 4, lit, "(empty: all real x)");      /* PFIX2 */
        else if(which == X_AREA && ch[X_AREA][3] == 1 && (i == 1 || i == 2)) put_hint(x, y + 4, lit, "(empty: where they meet)");     /* NOV4FIX1 */
        else if(!f->optional) eq_put(x, y, OSF_MATH, fg, "?");
        put_unit(y, fg, unit_of(f));
        if(lit) pencil_at(y);
    }
    if(edit && edit_y) draw_typed(edit, cur, edit_x, edit_top, edit_rh, at_right(377));
    if(row_y(nf + 1) > WINDOW) scroll_bar(off, WINDOW, row_y(nf + 1));     /* (in rows of 24 as before when every row is) */
    row_edit = NULL;
    tabs(false);
}

static void draw_setup(void) { draw_setup_with(NULL, NULL); }

/* HOMES2: a row the lit bar can stop on (headings and f(x) are not fields) */
/* V200AQAMATHS: a row the choice above it makes idle ("(not used)", g(x) with Newton-Raphson, Line y= with the x-axis):
   EXE, UP and DOWN go past it while it is empty */
static bool idle_row(int i)
{
    if(which != X_SOLVE || fv[i]) return false;
#ifdef SIM_WRAP_TEXT
    if(getenv("SIM_ALLROWS")) return false;     /* (imp2test, lettertest: they fill every row by its place) */
#endif
    char const *t = xs_field_tag(solve_t, i, ch[which]), *own = form->f[i].tag;
    if(t && !strcmp(t, "(not used)")) return true;
    if(!own) return false;                      /* by the row's own words: the two boards' forms have them at different places */
    if(!strcmp(own, "(Iteration only)") || !strcmp(own, "(for Line: y=)")) return !ch[which][i - 1];
    return (!strcmp(own, "(tow bar only)") && ch[which][0] != 2) || (!strcmp(own, "(slope only)") && ch[which][0] != 3);
}
static bool selectable(int i) { return i >= form->nf || (form->f[i].kind != F_HEAD && form->f[i].kind != F_GIVEN && !idle_row(i)); }
static void move_line(int d)
{
    int lines = form->nf + 1;
    do line = (line + lines + d) % lines; while(!selectable(line));
}
static void next_line(void)         /* EXE: the next row to fill in, past Edexcel's extra ones to Execute */
{
    do line++; while(!selectable(line));
    if(which == X_SOLVE && line == more_at) line = form->nf;
    if(which == X_SIMULT && line > 2 && !fv[line - 1]) line = form->nf;     /* an equation left empty: that was the last */
}
static bool is_vector_form(void) { return which >= X_VANGLE && which <= X_VPGRAM; }

/* HOMES2: VARIABLE on a point's rows: a vector stored in the Vector tab fills its x, y, z */
static void pick_vector(void)
{
    int head = line;
    while(head >= 0 && (head >= form->nf || form->f[head].kind != F_HEAD)) head--;
    if(head < 0) return;
    popitem_t it[26];
    char names[26][6];
    int slot[26], n = 0;
    vars_init();
    for(int i = 0; i < 26; i++) {
        int rw, cl;
        if(!mat_var_dim(MAT_SLOT(true, i), &rw, &cl) || rw * cl < 2 || rw * cl > 3 || (rw != 1 && cl != 1)) continue;
        snprintf(names[n], sizeof names[n], "Vct%c", 'A' + i);
        it[n] = (popitem_t){ names[n], NULL, 0 };
        slot[n++] = i;
    }
    if(!n) { eq_error("No Vector Stored", "Store one in the Vector tab", draw_setup); return; }
    int r = popup_list("Vector", it, n, 0, draw_setup);
    if(r < 0) return;
    int rw, cl;
    mat_var_dim(MAT_SLOT(true, slot[r]), &rw, &cl);
    for(int k = 0; k < 3; k++) {
        expr_t **f = &fv[head + 1 + k];
        m2_free(*f);
        *f = NULL;
        if(k >= rw * cl) continue;
        value_t v = mat_var_get(MAT_SLOT(true, slot[r]), rw == 1 ? 0 : k, rw == 1 ? k : 0);
        *f = m2_new(NULL, 0, false);
        if(*f) ev_show(v, v.exact ? 1 : 2, *f);
    }
}

/* UX8: forms whose number fields only take numbers (no letter n or K in them): a stored
   variable there means its value */
static bool numeric_form(void)
{
    return which == X_TRIG || which == X_CIRCLE3 || (which >= X_SIGN && which <= X_TRAP)
        || (which >= X_VANGLE && which <= X_VPGRAM && which != X_VPAR) || (which >= X_ISUB && which <= X_IRMS) || which == X_LINMOD || which == X_PCART;
}

//--- UX8: one f(x) for a family of screens ---------------------------------------------------
/* Numerical Methods' f(x) screens (Sign Change, Newton-Raphson, Trapezium Rule) share one f(x),
   and Integration Methods' five screens theirs: each starts from the last one typed in any of
   them (shown filled; AC or DEL clears). Fixed-Point's g(x) is another function (x=g(x)), so
   it keeps its own. Saved with the app state (SAVE1's records). */
static expr_t *shared_fx[2];
static bool shared_loaded;
#define XQ_STATE 1
static int family(int w)
{
    if(w == X_SIGN || w == X_NEWTON || w == X_TRAP) return 0;
    if(w >= X_ISUB && w <= X_IRMS) return 1;
    return -1;
}
static void shared_save(void)
{
    vpack_t w;
    vp_begin(&w, XQ_STATE);
    vp_expr(&w, shared_fx[0]);
    vp_expr(&w, shared_fx[1]);
    vp_end(&w, VA_APP_XEQX);
}
static void shared_load(void)
{
    if(shared_loaded) return;
    shared_loaded = true;
    vread_t r;
    if(!vr_begin(&r, VA_APP_XEQX, XQ_STATE)) return;
    expr_t *a = vr_expr(&r), *b = vr_expr(&r);
    if(!vr_done(&r)) { if(a) m2_free(a); if(b) m2_free(b); return; }
    shared_fx[0] = a;
    shared_fx[1] = b;
}
/* field i of the open form was typed or cleared: the family's f(x) follows it */
static void shared_put(int i)
{
    int fam = family(which);
    if(fam < 0 || i != 0 || form != &forms[which]) return;
    m2_free(shared_fx[fam]);
    shared_fx[fam] = fv[0] ? m2_copy(fv[0], NULL, 0) : NULL;
    if(carry_live && xs_carry_find("curve")) {      /* V200AQAMATHS: f(x) cleared or typed again here: not the older curve in the next form */
        xs_carry_clear();
        if(fv[0]) xs_carry_given("curve", fv[0]);
        else carry_live = false;
    }
    shared_save();
}

/* The line being typed, behind the field editor's popups (Catalog, Variable) */
static expr_t const *typing_e;
static cursor_t const *typing_c;
static void draw_typing(void) { draw_setup_with(typing_e, typing_c); }

static void type_in(field_t const *f, cursor_t *c, int k)
{
    if(f && f->kind == F_TEXPR && k == K_XTT && !keypad_mod()) { m2_insert_string(c, "T"); os_typed(); }
    else field_type(c, k, draw_typing);
}

/* Type on the lit line; first: the key pressed, or -1 to edit what is there (UX8: the value
   shown, a default too, with the cursor at the end). An empty line empties the field.
   Keys: field_type (catalog.h), the one field editor. True: HOME */
static bool enter(int first)
{
    field_t const *f = line < form->nf ? &form->f[line] : NULL;
    expr_t *e = fv[line] && first < 0 ? m2_copy(fv[line], NULL, 0) : m2_new(NULL, 0, false);
    if(!e) return false;
    cursor_t c = { e, first < 0 ? e->n : 0 };
    char before[64] = "";
    if(first < 0 && !fv[line] && f && default_shown(f)) {
        m2_insert_string(&c, default_shown(f));
        m2_to_ascii(e, before, sizeof before);
    }
    typing_e = e;
    typing_c = &c;
    field_printed = true;               /* NOV0FIX1: printed notation (printed.c) */
    if(first >= 0) {
        type_in(f, &c, first);
        if(field_popup_key(first) && m2_empty(e)) { m2_free(e); field_printed = false; return false; }   /* nothing picked */
    }
    bool home = false;
    while(1) {
        draw_setup_with(e, &c);
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) {
            pn_close(e);                /* NOV0FIX1: drawn with the brackets it was read with */
            char now[64] = "";
            if(before[0]) m2_to_ascii(e, now, sizeof now);
            m2_free(fv[line]);
            /* a default left as it was stays the default (To= follows the angle unit) */
            fv[line] = m2_empty(e) || (before[0] && !strcmp(now, before)) ? NULL : m2_copy(e, NULL, 0);
            shared_put(line);
            if(which == X_TRAP && (line == 4 || line == 5)) trap_sync(line);
            if(which == X_TRAP && line == 4) line = 5;      /* (Strips follows it: EXE goes on to Execute) */
            if(line < form->nf) next_line();
            break;
        }
        if(k == K_HOME) home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        type_in(f, &c, k);
    }
    field_printed = false;
    m2_free(e);
    return home;
}

//--- Input Descriptions -------------------------------------------------------------------

static char (*desc_text)[80];
static char const *desc_line(int i) { return desc_text[i]; }
/* Distribution's panel (popup_lines) */
static void descriptions(void)
{
    enum { DLINES = 84, DWIDE = 80 };       /* (16 fields: a space, a name and two lines each; a translation: three) */
    char (*text)[DWIDE] = malloc(DLINES * sizeof *text);
    if(!text) return;
    bool fur = which == X_SOLVE && solve_t >= XS_FZ && solve_t <= XS_MSAY;     /* V110FMMECH: each one under its field's name, from the field it is on */
    int n = 0, top = 0;
    for(int i = 0; i < form->nf && n < DLINES - 3; i++) {
        char const *d = form->f[i].desc;
        if(!d) continue;
        d = TR(d);
        if(n) text[n++][0] = 0;
        if(fur) {
            if(i <= line) top = n;
            char const *l = TR(form->f[i].name);
            int k = 0;
            for(; l[k] && k < 46; k++) text[n][k] = l[k];
            while(k && (text[n][k - 1] == '=' || text[n][k - 1] == ':')) k--;
            text[n][k] = 0;
            if(strncmp(d, text[n], k) || d[k] != ':') { strcpy(text[n] + k, ":"); n++; }
        }
        while(*d && n < DLINES) {
            char const *at = d;
            int len = lang_line(at, OSF_MENU, 304, &d);     /* (V200LANGTEXT: a translation is cut where it fits) */
            if(len > DWIDE - 1) len = DWIDE - 1;
            memcpy(text[n], at, (size_t)len);
            text[n++][len] = 0;
        }
    }
    desc_text = text;
    popup_lines(desc_line, n, top, draw_setup);
    free(text);
}

//--- Execute -------------------------------------------------------------------------------

static int show_taught = -1;                     /* NOV0FIX3: show() draws Working row show_taught's taught line */
/* V110MATHS1: Settings > Display > Fix or Sci in a form's answers, as in Casio's own; false: not set, or a x10 form */
static bool fix_text(double v, char *out, int size)
{
    if(!os_extras || set_v[SI_DISPLAY] >= SD_SCI) return false;
    nf_text(v, out, size);
    for(char const *p = out; *p; p++) if((*p < '0' || *p > '9') && *p != '.') return false;
    return true;
}
static expr_t *show(cx a)
{
    expr_t *e = m2_new(NULL, 0, false);
    if(!e) return NULL;
    cas_show_lower = force_lower || (!caps() && which != X_IFORM);
    extern bool cas_show_fsign;
    cas_show_fsign = caps() || which >= X_ISUB;      /* HOMES4 too: 1-0.5x, not 1+-0.5x */
    cas_show_ascending = show_asc || which == X_SMALL;     /* NOV2FIX2: Small Angles in rising powers, A+Bx+Cx² */
    extern bool cas_show_paren;
    bool was_paren = cas_show_paren;
    if(which >= X_ISUB) cas_show_paren = true;     /* HOMES4: (2, 3), not braces */
    cas_show_posfirst = which == X_SHOW || which == X_AREA || (which == X_SOLVE && solve_t >= XS_MDIM && solve_t <= XS_MSAY) || (which == X_SOLVE && solve_t == XS_RATES && board()->edx);     /* NOV3FIX3: Area=π-2 */
    bool was_asis = cas_show_asis;
    if(which == X_AREA) cas_show_asis = true;      /* NOV3FIX3: 32ln 2-33/2, as the Working ends (not over one denominator) */           /* PFIX1: Show That's lines lead with a positive term: 21-θ, 60/(r-r²) */
    cas_show_work = which == X_SHOW || which == X_VERIFY || which == X_INDUCT || which == X_TRANSF;
    extern bool cas_show_tidy;
    cas_show_tidy = true;                          /* UX9 */
    if(de_small()) cas_row_lower = cas_work_lower = cas_work_consts = true;
    if(show_taught >= 0) cas_work_row_expr(show_taught, e);
    else { cas_float_text = fix_text; cas_show(a, e); cas_float_text = NULL; }
    cas_row_lower = cas_work_lower = cas_work_consts = false;
    cas_show_posfirst = cas_show_work = cas_show_tidy = false;
    cas_show_asis = was_asis;
    cas_show_paren = was_paren;
    cas_show_ascending = false;
    cas_show_fsign = false;
    cas_show_lower = false;
    return e;
}

/* a row "lab" with a (exact) and its decimal form when that differs */
static void add_row(char const *lab, cx a)
{
    if(nrows >= MAXR) return;
    row_t *r = &rows[nrows++];
    snprintf(r->lab, sizeof r->lab, "%s", TR(lab));
    r->x = show(a);
    r->d = NULL;
    r->blue = false;
    r->unit = res_unit;
    cx d;
    if(caps()) {
        /* HOMES3: a DE's answer keeps e (its numbers as decimals): e^x, not 2.718^x */
        d = cas_to_decimal(cas_subst(a, S_E, c_sym(S_K3)));
        if(d && !cas_error) d = cas_subst(d, S_K3, c_sym(S_E));
    }
    else if(show_asc && c_type(a) == C_ADD) {
        /* HOMES4: a series term by term: whole coefficients stay (1-x+1.5xåÂ, not 1-1x+1.5xåÂ) */
        d = 0;
        for(int i = 0; i < c_n(a) && !cas_error; i++) {
            cx t = c_arg(a, i), co = cas_simplify(cas_subst(t, S_X, c_int(1)));
            int64_t n;
            cx td = co && !cas_error && c_integer(co, &n) ? t : cas_to_decimal(t);
            d = d ? c_add(d, td) : td;
        }
    }
    else d = cas_to_decimal(a);
    if(d && !cas_error && c_cmp(d, a)) { r->d = show(d); any_dec = true; }
}

static void add_text(char const *t, bool blue)
{
    if(nrows >= MAXR) return;
    row_t *r = &rows[nrows++];
    snprintf(r->lab, sizeof r->lab, "%s", TR(t));
    r->x = r->d = NULL;
    r->blue = blue;
    r->unit = "";
}

/* one Working line as text: its label, then its line or expression */
static void work_line_text(int i, char *out, int size)
{
    char const *l = cas_work_label(i);
    char t[64] = "";
    if(cas_work_txt(i)[0]) cas_work_row_text(i, t, sizeof t);
    else if(cas_work_expr(i)) {
        expr_t *e = show(cas_work_expr(i));
        if(e) { m2_to_linear(e, t, sizeof t); m2_free(e); }
    }
    snprintf(out, size, "%s%s%s", l ? TR(l) : "", l && l[0] && t[0] ? " " : "", t);
}

/* "(a, b)" or "(a, b, c)" */
static cx point_row(char const *lab, cx p)
{
    if(nrows >= MAXR || c_type(p) != C_LIST || c_n(p) < 2 || c_n(p) > 3) return 0;
    row_t *r = &rows[nrows++];
    snprintf(r->lab, sizeof r->lab, "%s", lab);
    r->blue = false;
    r->unit = "";
    r->x = r->d = NULL;
    int n = c_n(p);
    for(int pass = 0; pass < 2; pass++) {
        cx v[3];
        bool same = true;
        for(int i = 0; i < n; i++) {
            v[i] = pass ? cas_to_decimal(c_arg(p, i)) : c_arg(p, i);
            if(c_cmp(v[i], c_arg(p, i))) same = false;
        }
        if(pass) { if(same) break; any_dec = true; }
        expr_t *e = m2_new(NULL, 0, false);
        if(!e) break;
        cursor_t c = { e, 0 };
        m2_insert_char(&c, '(');
        for(int i = 0; i < n; i++) {
            expr_t *ei = show(v[i]);
            if(!ei) continue;
            if(i) m2_insert_string(&c, ", ");
            m2_insert_expr(&c, ei);
            m2_free(ei);
        }
        m2_insert_char(&c, ')');
        if(pass) r->d = e; else r->x = e;
    }
    return p;
}

/* HOMES2: a matrix {{..},{..}} as the 2D template (dec: its numbers as decimals) */
static expr_t *grid_of(cx m, bool dec)
{
    int rws = c_n(m), cls = c_type(c_arg(m, 0)) == C_LIST ? c_n(c_arg(m, 0)) : 0;
    expr_t *e = m2_new(NULL, 0, false);
    if(!e || !rws || !cls) return e;
    cursor_t c = { e, 0 };
    m2_insert_grid(&c, rws, cls);
    for(int i = 0; i < e->n; i++) {
        if(e->it[i].kind != IT_GRID) continue;
        for(int k = 0; k < rws * cls; k++) {
            cx v = c_arg(c_arg(m, k / cls), k % cls);
            if(dec) v = cas_to_decimal(v);
            expr_t *ev = show(v), *cell = m2_grid_cell(&e->it[i], k);
            if(ev && cell) { cursor_t cc = { cell, 0 }; m2_insert_expr(&cc, ev); }
            m2_free(ev);
        }
        break;
    }
    return e;
}

/* HOMES2: the Working's expression on the first row whose label starts with lab, or 0 */
static cx work_find(char const *lab)
{
    for(int i = 0; i < cas_work_n(); i++) {
        char const *l = cas_work_label(i);
        if(l && !strncmp(l, lab, strlen(lab)) && cas_work_expr(i)) return cas_work_expr(i);
    }
    return 0;
}
/* HOMES3: a Working row is labelled with something starting lab */
static bool work_has(char const *lab)
{
    for(int i = 0; i < cas_work_n(); i++) {
        char const *l = cas_work_label(i);
        if(l && !strncmp(l, lab, strlen(lab))) return true;
    }
    return false;
}
/* HOMES3: a row put before the Working's own (lab, then a; lower: its letters in lower case) */
static void work_prepend(char const *lab, cx a, bool lower)
{
    expr_t *e = m2_new(NULL, 0, false), **w = realloc(work_rows, (work_n + 1) * sizeof *w);
    if(!e || !w) { m2_free(e); if(w) work_rows = w; return; }
    work_rows = w;
    cursor_t c = { e, 0 };
    m2_insert_string(&c, lab);
    if(a) {
        force_lower = lower;
        expr_t *x = show(a);
        force_lower = false;
        if(x) { m2_insert_expr(&c, x); m2_free(x); }
    }
    memmove(work_rows + 1, work_rows, work_n * sizeof *work_rows);
    work_rows[0] = e;
    work_n++;
}
/* HOMES3: a tree as the commands read it (letters as typed) */
static bool to_ascii(cx v, char *out, int size)
{
    expr_t *e = show(v);
    if(!e) return false;
    m2_to_ascii(e, out, size);
    m2_free(e);
    return true;
}
static bool has_letter(char const *s)
{
    cas_reset();
    cx p = cas_parse(s);
    bool r = false;
    for(int q = 0; p && !cas_error && q < 26; q++) if(!c_free_of(p, q)) r = true;
    cas_reset();
    return r;
}
static char const *ordinal(int n)
{
    if(n % 100 >= 11 && n % 100 <= 13) return "th";
    return n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th";
}
/* "A, B: any constants" for the constants in s, as a blue line */
static void constants_note(cx s)
{
    static int const k[4] = { 0, 1, 2, 10 };
    char t[48] = "";
    int n = 0;
    for(int i = 0; i < 4; i++) {
        if(c_free_of(s, k[i])) continue;
        size_t l = strlen(t);
        snprintf(t + l, sizeof t - l, "%s%c", n ? ", " : "", 'A' + k[i]);
        n++;
    }
    if(!n) return;
    size_t l = strlen(t);
    snprintf(t + l, sizeof t - l, n > 1 ? ": any constants" : ": any constant");
    add_text(t, true);
}
static int table_rows(void)
{
    int n = 0;
    for(int i = 0; i < TMAX; i++) if(tcell[i][0] || tcell[i][1]) n = i + 1;
    return n;
}
/* G7: the editor's lines: the table's rows and an empty one to add to, then the fields
   Find:, From=, To= (2 to 4), then Execute */
#define DT_NF 3
static int t_lines(void) { int nr = table_rows(); return nr < TMAX ? nr + 1 : nr; }
static int t_field(int i) { int nt = t_lines(); return i >= nt && i < nt + DT_NF ? 2 + i - nt : -1; }

static void work_notes(char const *const *words, int n)
{
    for(int i = 0; i < cas_work_n(); i++) {
        char const *l = cas_work_label(i);
        for(int j = 0; l && j < n; j++) if(strstr(l, words[j])) { add_text(l, true); break; }
    }
}

/* HOMES2: Casio text of a short expression */
static void linear(expr_t const *e, char *out, int size)
{
    out[0] = 0;
    if(e) m2_to_linear(e, out, size);
}

/* "x" with subscript n (the OS's subscript 1 is on another page) */
static void sub_name(char *out, int size, char const *letter, int n)
{
    char d[8];
    snprintf(d, sizeof d, "%d", n);
    int len = snprintf(out, size, "%s", letter);
    for(char const *p = d; *p && len < size - 3; p++)
        len += snprintf(out + len, size - len, *p == '1' ? S1 : "\xe7%c", *p);
    snprintf(out + len, size - len, "=");
}

/* (x-a)^2+(y-b)^2=r^2 from {centre, radius} */
static cx circle_eq(cx cr)
{
    if(c_type(cr) != C_LIST || c_n(cr) != 2) return 0;
    cx p = c_arg(cr, 0), r = c_arg(cr, 1);
    if(c_type(p) != C_LIST || c_n(p) != 2) return 0;
    cx X = c_sym(S_X), Y = c_sym('Y' - 'A');
    cx l = c_add(c_pow(c_sub(X, c_arg(p, 0)), c_int(2)), c_pow(c_sub(Y, c_arg(p, 1)), c_int(2)));
    return c_rel(R_EQ, l, cas_simplify(c_pow(r, c_int(2))));
}

/* x typed with the x key becomes X (the circle tools work in X and Y) */
void x_to_X(char *s)
{
    /* EDXALG: 6kx too (it stayed another letter: a wrong centre); only exp( keeps its x */
    for(char *p = s; *p; p++) if(*p == 'x' && !(p > s && p[-1] == 'e' && p[1] == 'p')) *p = 'X';
}

/* UX9: Transformation's answer as one sentence for the headline: "Stretch parallel to the y-axis, scale
   factor 2√3, then translation by the vector (60°, 4)" (the Working's lines that name a transformation) */
static bool transf_move(char const *l)
{
    return l && (!strncmp(l, "Stretch", 7) || !strncmp(l, "Translation", 11) || !strncmp(l, "then ", 5) || !strncmp(l, "Reflection", 10));
}
static expr_t *show(cx a);
static void transf_headline(row_t *r)
{
    expr_t *h = m2_new(NULL, 0, false);
    if(!h) return;
    cursor_t c = { h, 0 };
    int k = 0;
    for(int i = 0; i < cas_work_n(); i++) {
        char const *l = cas_work_label(i);
        if(!transf_move(l)) continue;
        if(k++) m2_insert_string(&c, ", ");
        m2_insert_string(&c, l);
        cx e = cas_work_expr(i);
        expr_t *s = e ? show(e) : NULL;
        if(s) {
            if(transf_trig && ev_angle == ANGLE_DEG && strstr(l, "vector")) deg_first(s);
            m2_insert_char(&c, ' ');
            m2_insert_expr(&c, s);
            m2_free(s);
        }
    }
    if(!k) { m2_free(h); return; }
    m2_free(r->x);
    r->x = h;
    r->wrap = true;
}
/* UX9: decimals to sf significant figures (an angle in a headline that would not fit: 75.96) */
static cx round_sf(cx a, int sf)
{
    int t = c_type(a), n = c_n(a);
    if(t == C_FLT) return c_flt(c_sf(c_float(a), sf));
    if(t == C_NUM || t == C_SYM || n > 16) return a;
    cx v[16];
    for(int i = 0; i < n; i++) v[i] = round_sf(c_arg(a, i), sf);
    switch(t) {
    case C_FN: return c_fn(c_kind(a), v[0]);
    case C_POW: return c_pow(v[0], v[1]);
    case C_MUL: return c_prod(v, n);
    case C_ADD: return c_sum(v, n);
    case C_REL: return c_rel(c_kind(a), v[0], v[1]);
    case C_LIST: return c_list(v, n);
    }
    return a;
}

static void (*err_behind)(void);        /* HOMES2: the screen under an error (NULL: the Setup) */
static void error(char const *l1, char const *l2) { eq_error(l1, l2, err_behind ? err_behind : draw_setup); }
static bool run_cmd(char const *cmd);

static uint8_t work_blue[16];               /* bit i: Working row i is a part's heading (blue) */
/* letters.h: the stored letters a number field used, above the answer and first in the Working ("K=5 (stored)") */
static void stored_note(void)
{
    char const *t = lt_note();
    letter_said = 0;
    if(!t[0]) return;
    if(nrows < MAXR) {
        add_text(t, true);
        row_t r = rows[nrows - 1];
        memmove(rows + 1, rows, (nrows - 1) * sizeof *rows);
        rows[0] = r;
        if(res_head >= 0) res_head++;
    }
    expr_t *e = m2_new(NULL, 0, false), **w = e ? realloc(work_rows, (work_n + 1) * sizeof *w) : NULL;
    if(!w) { m2_free(e); return; }
    cursor_t c = { e, 0 };
    m2_insert_string(&c, t);
    memmove(w + 1, w, work_n * sizeof *w);
    w[0] = e;
    work_rows = w;
    work_n++;
    letter_said = nrows < MAXR || rows[0].blue;
    for(int i = sizeof work_blue - 1; i >= 0; i--) work_blue[i] = (uint8_t)(work_blue[i] << 1 | (i ? work_blue[i - 1] >> 7 : 0));
}

/* the forms that work with a letter in a number field: their own reason stands when they can't */
static bool carries_letters(void)
{
    /* (Edexcel's mechanics, x_mech.c: m, mu, U, 2a stay letters) */
    if(which == X_SOLVE && board()->edx && (solve_t == XS_SLOPE || solve_t == XS_PROJ || solve_t == XS_FMA || solve_t == XS_LADDER
        || solve_t == XS_STAGES || solve_t == XS_VLINE)) return true;
    if(which == X_SOLVE) return solve_t == XS_PARTS || solve_t == XS_SUBST || (solve_t == XS_PFRAC && board()->edx) || solve_t == XS_VECT
        || solve_t == XS_VARACC || solve_t == XS_CONNECT || solve_t == XS_SUVAT || solve_t == XS_SLOPE || solve_t == XS_MOMENTS || solve_t == XS_PROJ
        || solve_t == XS_FMA || solve_t == XS_VTGRAPH || solve_t == XS_TRANS     /* V110MATHS2: x_mech.h, x_paper2.h */
        || solve_t == XS_VENN || solve_t == XS_JOINT || solve_t == XS_HCURVE
        /* (Further Maths' own: x_further.h, x_further2.h) */
        || solve_t == XS_FINDSEQ || solve_t == XS_FSUM || solve_t == XS_FCIS || solve_t == XS_FDE || solve_t == XS_FSYS || solve_t == XS_FINT;
    return which == X_VPAR || (which >= X_DIVA && which <= X_RPSQ) || which == X_DE1 || which == X_DESYS || which == X_FPROP
        || which == X_CPDF || which == X_DTABLE || which == X_CIS || which == X_CISBIN || which == X_SUMS;
}
/* a calculation that failed with a letter in a number field: the letter is why ("The curve has no point at this x" is
   not true of x=K). True: line is that field */
static bool letter_why(char const *l1)
{
    if(carries_letters() || !strcmp(l1, "Missing Value") || !strcmp(l1, "Too Many Values")) return false;
    for(int i = 0; i < form->nf; i++) {
        int k = form->f[i].kind;
        if((k == F_NUM || k == F_ANGLE || k == F_WHOLE) && fv[i] && (ev_letters(a[i]) & 0x3ffffff)) { line = i; return true; }
    }
    return false;
}

/* the same for "no point at this t" and "undefined at this x" with a letter in the curve itself (x=Kt^2): the letter's
   own message, or NULL. T and Y are the questions' own variables */
static char const *letter_in_curve(char const *w)
{
    static char why[40];
    if(carries_letters() || !w || !(strstr(w, "ndefined") || strstr(w, "point at this") || strstr(w, "not on the curve"))) return NULL;
    for(int i = 0; i < form->nf; i++) {
        int k = form->f[i].kind;
        if(k == F_NUM || k == F_ANGLE || k == F_WHOLE || k == F_CHOICE || !fv[i]) continue;
        for(char const *p = a[i]; *p; p++) {
            if(*p < 'A' || *p > 'Z' || *p == 'T' || *p == 'Y' || (p[1] >= 'a' && p[1] <= 'z') || (p > a[i] && p[-1] >= 'a' && p[-1] <= 'z')) continue;
            snprintf(why, sizeof why, "Type a number, not the letter %c", *p);
            line = i;
            return why;
        }
    }
    return NULL;
}

static bool solve_execute(void);
static bool execute_(void);
/* V200STOP: AC stops it: "Break" over the form, as it was before */
static bool execute(void)
{
    int at = line;
    lt_begin();
    work_begin();
    bool ok = execute_();
    int how = work_end();
    if(how) {
        line = at;
        work_break(how, err_behind ? err_behind : draw_setup);
        return false;
    }
    if(ok) stored_note();
    return ok;
}
static bool execute_(void)
{
    static char cmd[2600];
    free_results();
    cas_area_wanted = false;            /* NOV1FIX3: a form's integral is its value */
    res_first = 0;
    res_dec = any_dec = false;
    res_unit = "";
    char const *head = NULL;
    for(int i = 0; i < form->nf; i++) {
        field_t const *f = &form->f[i];
        if(f->kind == F_HEAD) head = strchr(f->name, '^') ? NULL : f->name;     /* UX9: not "(a+bx)^n" in a message */
        if(f->kind == F_HEAD || f->kind == F_GIVEN) { a[i][0] = 0; continue; }
        if(f->kind == F_CHOICE) { snprintf(a[i], sizeof a[i], "%d", ch[which][i]); continue; }
        if(fv[i]) {
            pn_close(fv[i]);                    /* NOV0FIX1: printed notation, brackets closed */
            m2_to_ascii(fv[i], a[i], sizeof a[i]);
            /* UX8: a number field with a stored variable in it (VARIABLE > Alpha > A): its value, as the CAS
               would take A as a letter (Ans it knows); shown with the answer, and refused if nothing is stored (letters.h) */
            double v;
            if(numeric_form() && (f->kind == F_NUM || f->kind == F_ANGLE || f->kind == F_WHOLE) && (ev_letters(a[i]) & 0x3ffffff)) {
                int r = lt_value(a[i], &v);
                if(r == LT_LETTER) { line = i; error(LT_TITLE, LT_WHY); return false; }
                if(r == LT_OK) snprintf(a[i], sizeof a[i], f->kind == F_WHOLE ? "%.15g" : "(%.15g)", v);     /* (a count is read with atof) */
            }
        }
        else if(default_ascii(f)) snprintf(a[i], sizeof a[i], "%s", default_ascii(f));
        else if(f->optional) a[i][0] = 0;
        else if(which == X_AREA && ch[X_AREA][3] == 1 && (i == 1 || i == 2)) a[i][0] = 0;    /* NOV4FIX1: where the curve meets the line */
        else {
            char t[64];
            if(head) snprintf(t, sizeof t, "Fill in %s (%s)", fname(f), head);
            else snprintf(t, sizeof t, "Fill in %s", fname(f));
            line = i;
            error("Missing Value", t);
            return false;
        }
    }
    if(which == X_SOLVE) return solve_execute();       /* V1SOLVE */
    char const *letter = strstr(a[0], "theta") ? "theta" : "x";
    char const *P = given_ascii;
    switch(which) {
    case X_VANGLE: case X_VMEET: case X_VPLANE: case X_VDIST: case X_VTRI:
    case X_VMAG: case X_VAB: case X_VDIV: case X_VPAR: case X_VPGRAM: {
        /* (x,y,z) for each heading; 2D when every z is empty (a plane: z empty is 0) */
        bool three = which == X_VPLANE;
        for(int i = 0; i < form->nf; i++) if(form->f[i].name[0] == 'z' && a[i][0]) three = true;
        static char const *const name[10] = { "vangle(", "vmeet(", "vplane(", "vdist(", "vtri(",
                                              "vmag(", "vmag(", "vratio(", "vpar(", "vpgram(" };
        int len = snprintf(cmd, sizeof cmd, "%s", name[which - X_VANGLE]);
        for(int i = 0; i < form->nf; i++) {
            if(form->f[i].kind != F_HEAD) {
                /* WK1: a field after the points (Length, m, n): appended when filled */
                bool coord = i >= 1 && (form->f[i - 1].kind == F_HEAD || (i >= 2 && form->f[i - 2].kind == F_HEAD)
                                        || (i >= 3 && form->f[i - 3].kind == F_HEAD));
                if(!coord && a[i][0]) len = txt_add(cmd, sizeof cmd, len, ",%s", a[i]);
                continue;
            }
            len = txt_add(cmd, sizeof cmd, len, "%s(%s,%s", i ? "," : "", a[i + 1], a[i + 2]);
            if(three) len = txt_add(cmd, sizeof cmd, len, ",%s", a[i + 3][0] ? a[i + 3] : "0");
            len = txt_add(cmd, sizeof cmd, len, ")");
        }
        snprintf(cmd + len, sizeof cmd - len, ")");
        break; }
    case X_DIVA: snprintf(cmd, sizeof cmd, "polydiv(%s,x-(%s))", P, a[1]); break;
    case X_DIVL: snprintf(cmd, sizeof cmd, "polydiv(%s,(%s)x+(%s))", P, a[1], a[2]); break;
    case X_DIVQ: snprintf(cmd, sizeof cmd, "polydiv(%s,(%s)x^(2)+(%s)x+(%s))", P, a[1], a[2], a[3]); break;
    case X_FACTOR: snprintf(cmd, sizeof cmd, "factorthm(%s,%s)", P, a[1]); break;
    case X_RPK: case X_RPPLUS: snprintf(cmd, sizeof cmd, "rootmap(%s,%d,%s)", P, which == X_RPK ? 1 : 2, a[1]); break;
    case X_RPINV: case X_RPSQ: snprintf(cmd, sizeof cmd, "rootmap(%s,%d,0)", P, which == X_RPINV ? 3 : 4); break;
    case X_DE1: case X_DE1F: {
        if(!a[2][0] != !a[3][0]) {
            line = a[2][0] ? 3 : 2;
            error("Missing Value", which == X_DE1F ? "Fill in both values, or neither" : "Fill in both x and y, or neither");
            return false;
        }
        char f[400];
        snprintf(f, sizeof f, "%s", a[0]);
        if(which == X_DE1F) {
            /* Form a DE's letters: Y for the amount, x for the time (as dsolve after deprop in Calculate) */
            cas_reset();
            cx e = cas_parse(a[0]);
            bool ok = e && !cas_error;
            if(ok) {
                e = cas_subst(cas_subst(e, f_dep, c_sym(S_K1)), f_ind, c_sym(S_K2));
                ok = to_ascii(cas_subst(cas_subst(e, S_K1, c_sym(24)), S_K2, c_sym(S_X)), f, sizeof f);
            }
            cas_reset();
            if(!ok) { line = 0; error("Syntax ERROR", "Check each field"); return false; }
        }
        if(a[2][0]) snprintf(cmd, sizeof cmd, "dsolve(%s,%s,%s)", f, a[2], a[3]);
        else snprintf(cmd, sizeof cmd, "dsolve(%s)", f);
        break; }
    case X_DE2: {
        if(!a[6][0] != !a[7][0]) { line = a[6][0] ? 7 : 6; error("Missing Value", "Fill in both y and y', or neither"); return false; }
        char const *f = a[4][0] ? a[4] : "0";
        if(!a[6][0]) snprintf(cmd, sizeof cmd, "dsolve2(%s,%s,%s,%s)", a[1], a[2], a[3], f);
        else if(has_letter(a[1]) || has_letter(a[2]) || has_letter(a[3]))
            snprintf(cmd, sizeof cmd, "dsolvec(%s,%s,%s,%s,Y=%s,D=%s)", a[1], a[2], a[3], f, a[6], a[7]);
        else snprintf(cmd, sizeof cmd, "dsolve2(%s,%s,%s,%s,%s,%s)", a[1], a[2], a[3], f, a[6], a[7]);
        break; }
    case X_DESYS: {
        if(!a[3][0] != !a[4][0]) { line = a[3][0] ? 4 : 3; error("Missing Value", "Fill in both x and y, or neither"); return false; }
        /* the numbers in front of x and Y in each */
        char co[4][80];
        cas_reset();
        bool ok = true;
        cx X = c_sym(S_X), Y = c_sym(24);
        for(int i = 0; i < 2 && ok; i++) {
            cx e = cas_parse(a[i]);
            if(!e || cas_error) { ok = false; break; }
            cx p = cas_simplify(cas_diff(e, S_X)), q = cas_simplify(cas_diff(e, 24));
            cx rest = p && q && !cas_error ? cas_simplify(cas_expand(c_sub(e, c_add(c_mul(p, X), c_mul(q, Y))))) : 0;
            ok = rest && !cas_error && c_is(rest, 0) && c_free_of(p, S_X) && c_free_of(p, 24) && c_free_of(q, S_X) && c_free_of(q, 24)
                 && to_ascii(p, co[2 * i], sizeof co[0]) && to_ascii(q, co[2 * i + 1], sizeof co[0]);
        }
        cas_reset();
        if(!ok) { error("Math ERROR", "Each must be like 2x+3Y"); return false; }
        if(a[3][0]) snprintf(cmd, sizeof cmd, "dsolvesys(%s,%s,%s,%s,%s,%s)", co[0], co[1], co[2], co[3], a[3], a[4]);
        else snprintf(cmd, sizeof cmd, "dsolvesys(%s,%s,%s,%s)", co[0], co[1], co[2], co[3]);
        break; }
    case X_FPROP: {
        if(!(a[0][0] >= 'A' && a[0][0] <= 'Z' && !a[0][1])) { line = 0; error("Syntax ERROR", "Amount: one letter, e.g. N"); return false; }
        if(!a[5][0] != !a[6][0]) { line = a[5][0] ? 6 : 5; error("Missing Value", "Fill in both, or neither"); return false; }
        int kind = (ch[which][1] ? 2 : 1) * (ch[which][3] ? -1 : 1);
        if(a[5][0]) snprintf(cmd, sizeof cmd, "deprop(%s,%s,%d,%s=%s,%s)", a[0], a[2], kind, a[0], a[5], a[6]);
        else snprintf(cmd, sizeof cmd, "deprop(%s,%s,%d)", a[0], a[2], kind);
        break; }
    case X_FTANK: snprintf(cmd, sizeof cmd, "detank(%s,%s,%s,%s)", a[0], a[1], a[2], a[3]); break;
    case X_FFORCE: snprintf(cmd, sizeof cmd, "deforce(%s,%s,%d)", a[0], a[1], ch[which][2] + 1); break;
    case X_FRATES:
        if(a[3][0]) snprintf(cmd, sizeof cmd, "derates(%s,%s,%s,%s)", a[0], a[1], a[2], a[3]);
        else snprintf(cmd, sizeof cmd, "derates(%s,%s,%s)", a[0], a[1], a[2]);
        break;
    case X_DTABLE: {
        int nr = table_rows(), len = snprintf(cmd, sizeof cmd, "dtable((");
        if(!nr) { error("Missing Value", "Fill in the table"); return false; }
        for(int c = 0; c < 2; c++) {
            for(int i = 0; i < nr; i++) {
                char t[100], m[32];
                if(!tcell[i][c]) {
                    snprintf(m, sizeof m, "Fill in row %d", i + 1);
                    line = i; tcol = c;
                    error("Missing Value", m);
                    return false;
                }
                m2_to_ascii(tcell[i][c], t, sizeof t);
                len = txt_add(cmd, sizeof cmd, len, "%s%s", i ? "," : "", t);
            }
            len = txt_add(cmd, sizeof cmd, len, c ? "))" : "),(");
        }
        /* G7: Find's ends (empty: none) and which of them are < */
        double end[2] = { NAN, NAN };
        for(int e = 0; e < 2; e++) {
            int r = a[3 + e][0] ? lt_value(a[3 + e], &end[e]) : LT_OK;
            if(r != LT_OK) {
                line = t_lines() + 1 + e;
                if(r == LT_LETTER) error(LT_TITLE, LT_WHY);
                else error("Syntax ERROR", e ? "To: a number" : "From: a number");
                return false;
            }
        }
        cas_dt_from = end[0];
        cas_dt_to = end[1];
        cas_dt_strict = (ch[which][2] & 2 ? 1 : 0) | (ch[which][2] & 1 ? 2 : 0);
        break; }
    case X_CPDF: snprintf(cmd, sizeof cmd, "cpdf(%s,%s,%s)", a[0], a[1], a[2]); break;
    case X_LEASTN: snprintf(cmd, sizeof cmd, "leastn(%s,%s)", a[0], a[1]); break;
    case X_RTH: snprintf(cmd, sizeof cmd, "rth(%s,%s,%s)", a[0], a[1], a[2]); break;
    case X_ISUB: case X_IPARTS: {
        /* HOMES4: f, u, then the limits (both or neither) */
        if(!a[3][0] != !a[4][0]) { line = a[3][0] ? 4 : 3; error("Missing Value", "Fill in both limits, or neither"); return false; }
        char u[300] = "";
        if(a[1][0]) snprintf(u, sizeof u, strchr(a[1], '=') ? ",%s" : which == X_ISUB ? ",U=(%s)" : ",%s", a[1]);
        if(a[3][0]) snprintf(cmd, sizeof cmd, "%s(%s%s,%s,%s)", which == X_ISUB ? "intsub" : "intparts", a[0], u, a[3], a[4]);
        else snprintf(cmd, sizeof cmd, "%s(%s%s)", which == X_ISUB ? "intsub" : "intparts", a[0], u);
        break; }
    case X_IFORM: case X_IMEAN: case X_IRMS: {
        static char const *const nm[3] = { "intform", "meanval", "rmsval" };
        if(a[3][0]) snprintf(cmd, sizeof cmd, "%s(%s,%s,%s,%s)", nm[which - X_IFORM], a[0], a[1], a[2], a[3]);
        else snprintf(cmd, sizeof cmd, "%s(%s,%s,%s)", nm[which - X_IFORM], a[0], a[1], a[2]);
        break; }
    case X_BINOM:       /* NOV1FIX2: Term in x^k: binterm's term */
        if(a[4][0] && !a[3][0]) { line = 3; error("Missing Value", "Fill in Power of x"); return false; }
        {   /* V200BINOM: the bracket in front, the coefficient given */
            char f[420];
            if(a[5][0]) snprintf(f, sizeof f, "(%s)*(%s)", a[5], a[0]); else snprintf(f, sizeof f, "%s", a[0]);
            if(a[4][0]) snprintf(cmd, sizeof cmd, "binterm(%s,%s,%s)", f, a[3], a[4]);
            else if(a[3][0]) snprintf(cmd, sizeof cmd, "binterm(%s,%s)", f, a[3]);
            else snprintf(cmd, sizeof cmd, "binomial(%s,x,%d)", f, atoi(a[1]) - 1);
        }
        break;
    case X_BTERM: snprintf(cmd, sizeof cmd, "binterm(%s,%s)", a[0], a[1]); break;
    case X_MACL: snprintf(cmd, sizeof cmd, "series(%s,x,%s)", a[0], a[1]); break;
    case X_SMALL: snprintf(cmd, sizeof cmd, "smallangle(%s)", a[0]); break;     /* NOV0FIX1: in its own letter (θ) */
    case X_KNOWN:
        if(a[2][0]) snprintf(cmd, sizeof cmd, "seriesx(%s,%s,%s)", a[0], a[1], a[2]);
        else snprintf(cmd, sizeof cmd, "seriesx(%s,%s)", a[0], a[1]);
        break;
    case X_RFORM:           /* UX7: Form 0 is Best fit (the form with alpha acute for these signs) */
        if(!ch[which][3]) snprintf(cmd, sizeof cmd, "rform((%s)sin(x)+(%s)cos(x),x)", a[1], a[2]);
        else snprintf(cmd, sizeof cmd, "rform((%s)sin(x)+(%s)cos(x),x,%d)", a[1], a[2], ch[which][3]);
        break;
    case X_SHOW:
        if(!a[1][0] && !strpbrk(a[0], "<>\x10\x12")) { line = 1; error("Missing Value", "Fill in Target:"); return false; }
        snprintf(cmd, sizeof cmd, a[1][0] ? "showthat(%s,%s)" : "showthat(%s)", a[0], a[1]);
        break;
    case X_CIS:
        if(a[2][0]) snprintf(cmd, sizeof cmd, "cis(%s,K,%s,%s)", a[0], a[1], a[2]);
        else snprintf(cmd, sizeof cmd, "cis(%s,K,%s)", a[0], a[1]);
        break;
    case X_CISBIN: snprintf(cmd, sizeof cmd, "cisbin(%s,K,%s)", a[0], a[1]); break;
    case X_SUMS: {
        /* CRITDATAFIX: the x key is the one at hand: a term in one letter that isn't r (x\xe5\xc2, 3x+1) is summed over that letter,
           never left in the answer. With r and x both, or a letter that is an end too, nobody can tell: say what is wanted */
        uint32_t in = ev_letters(a[0]) & 0x3ffffff, ends = (ev_letters(a[1]) | ev_letters(a[2])) & 0x3ffffff;
        bool x = strchr(a[0], 'x') != NULL, r = in >> 17 & 1;
        cas_reset();
        cx t = cas_parse(a[0]);
        if(t && !cas_error) x = !c_free_of(t, S_X);
        cas_reset();
        if(x && r) { line = 0; error("Syntax ERROR", "Term: in r alone, not r and x"); return false; }
        int one = -1;
        for(int i = 0; i < 26; i++) if(in == 1u << i) one = i;
        if(!r && !x && in && (one < 0 || (ends & in))) { line = 0; error("Syntax ERROR", "Term: the letter summed over is r"); return false; }
        if(x && in) { line = 0; error("Syntax ERROR", "Term: the letter summed over is r"); return false; }
        snprintf(cmd, sizeof cmd, "sumseries(%s,%c,%s,%s)", a[0], r || (!x && one < 0) ? 'R' : x ? 'x' : 'A' + one, a[1], a[2]);
        break; }
    case X_INDUCT: snprintf(cmd, sizeof cmd, "induct(%s,%s)", a[0], a[1]); break;
    case X_LINMOD: snprintf(cmd, sizeof cmd, "linmodel(%d,(%s,%s),(%s,%s))", ch[which][0] + 1, a[1], a[2], a[3], a[4]); break;
    case X_TRANSF: case X_RANGE: case X_INVERSE: case X_COMPOSE: {
        char f[2][300];
        for(int i = 0; i < (which == X_TRANSF || which == X_COMPOSE ? 2 : 1); i++) {
            expr_t const *e = gt_fn[tmap[ch[which][i]]].e;
            if(m2_empty(e)) { line = i; error("Missing Value", "That graph is empty"); return false; }
            m2_to_ascii(e, f[i], sizeof f[i]);
        }
        if(which == X_TRANSF) {
            snprintf(cmd, sizeof cmd, "transf(%s,%s)", f[0], f[1]);
            /* UX7: the other way round, tried when this way is not found */
            snprintf(transf_rev, sizeof transf_rev, "transf(%s,%s)", f[1], f[0]);
            int y0 = tmap[ch[which][0]] + 1, y1 = tmap[ch[which][1]] + 1;
            snprintf(transf_note, sizeof transf_note, "y%d to y%d: Not Found. The other way, y%d to y%d:", y0, y1, y1, y0);
            transf_trig = false;
            for(int i = 0; i < 2; i++) transf_trig |= strstr(f[i], "sin(") || strstr(f[i], "cos(") || strstr(f[i], "tan(");
        }
        else if(which == X_INVERSE) snprintf(cmd, sizeof cmd, "inverse(%s)", f[0]);        /* PFIX2 */
        else if(which == X_COMPOSE) snprintf(cmd, sizeof cmd, "compose(%s,%s)", f[0], f[1]);
        else if(!a[1][0] && !a[2][0]) snprintf(cmd, sizeof cmd, "fnrange(%s)", f[0]);     /* PFIX2: empty: all real x that way */
        else snprintf(cmd, sizeof cmd, "fnrange(%s,%s,%s)", f[0], a[1][0] ? a[1] : "-oo", a[2][0] ? a[2] : "oo");
        break; }
    case X_PCART:
        if(!a[2][0] != !a[3][0]) { line = a[2][0] ? 3 : 2; error("Missing Value", "Fill in both ends of T, or neither"); return false; }
        if(a[2][0]) snprintf(cmd, sizeof cmd, "pcart(%s,%s,%s,%s)", a[0], a[1], a[2], a[3]);      /* PFIX4 */
        else snprintf(cmd, sizeof cmd, "pcart(%s,%s)", a[0], a[1]);
        break;
    case X_PAREA: snprintf(cmd, sizeof cmd, "parea(%s,%s,%s,%s)", a[0], a[1], a[2], a[3]); break;
    case X_PDIFF: snprintf(cmd, sizeof cmd, "paramdiff(%s,%s)", a[0], a[1]); break;
    case X_VERIFY: snprintf(cmd, sizeof cmd, "verify(%s,%s)", a[0], a[1]); break;
    case X_LINES: cmd[0] = 0; break;             /* NOV2FIX3: no typed command (lines_line) */
    case X_AREA: cmd[0] = 0; break;              /* NOV3FIX3: no typed command (area_line) */
    case X_TRIG: snprintf(cmd, sizeof cmd, "trigsolve(%s,%s,%s,%s)", a[0], letter, a[1], a[2]); break;
    case X_SIMULT:
        snprintf(cmd, sizeof cmd, "simult(%s", a[0]);
        for(int i = 1; i < ANY_MAX; i++) if(a[i][0]) snprintf(cmd + strlen(cmd), sizeof cmd - strlen(cmd), ",%s", a[i]);
        snprintf(cmd + strlen(cmd), sizeof cmd - strlen(cmd), ")");
        break;
    case X_CIRCLE3: snprintf(cmd, sizeof cmd, "circle3((%s,%s),(%s,%s),(%s,%s))", a[0], a[1], a[2], a[3], a[4], a[5]); break;
    case X_CIRCLE: x_to_X(a[0]); snprintf(cmd, sizeof cmd, "circle(%s)", a[0]); break;
    case X_SIGN: snprintf(cmd, sizeof cmd, "signchange(%s,%s,%s)", a[0], a[1], a[2]); break;
    case X_NEWTON: snprintf(cmd, sizeof cmd, "newton(%s,%s,%s)", a[0], a[2], a[3]); break;     /* PFIX3: a[1], Start as: cas_iter_first */
    case X_FIXED: snprintf(cmd, sizeof cmd, "fixedpt(%s,%s,%s)", a[0], a[2], a[3]); break;
    case X_TRAP:
        if(a[1][0]) {           /* NOV0FIX2: the strips: one fewer than the y values */
            int n = 0, d = 0;
            for(char const *p = a[1]; *p; p++) { d += (*p == '(' || *p == '{') - (*p == ')' || *p == '}'); n += *p == ',' && d <= (a[1][0] == '{'); }
            snprintf(cmd, sizeof cmd, a[1][0] == '{' ? "trap(%s,%s,%s,%d)" : "trap({%s},%s,%s,%d)", a[1], a[2], a[3], n);
            trap_strips = n;
        }
        else if(!a[0][0]) { line = 0; error("Missing Value", "Fill in f(x) or y values"); return false; }
        else { snprintf(cmd, sizeof cmd, "trap(%s,%s,%s,%s)", a[0], a[2], a[3], a[5]); trap_strips = atoi(a[5]); }
        break;
    }
    if(which == X_NEWTON || which == X_FIXED || (which == X_TRAP && !a[1][0])) {
        double n = atof(a[which == X_TRAP ? 5 : 3]);
        int max = which == X_TRAP ? 50 : 20;
        if(!(n >= 1 && n <= max && n == floor(n))) {
            if(letter_why("")) { error(LT_TITLE, LT_WHY); return false; }
            error("Range ERROR", which == X_TRAP ? "Strips: a whole number 1 to 50" : "Steps: a whole number 1 to 20");
            return false;
        }
    }
    if(which == X_BINOM || which == X_MACL || which == X_KNOWN) {
        /* HOMES4: Terms 1 to 12, Up to power 1 to 12 (1 to 8 from known results) */
        int i = 1, max = which == X_KNOWN ? 8 : 12;
        double n = atof(a[i]);
        if(!(n >= 1 && n <= max && n == floor(n))) {
            if(letter_why("")) { error(LT_TITLE, LT_WHY); return false; }
            line = i;
            error("Range ERROR", which == X_BINOM ? "Terms: a whole number 1 to 12" : max == 8 ? "Up to power: a whole number 1 to 8" : "Up to power: a whole number 1 to 12");
            return false;
        }
    }
    cas_iter_first = which == X_NEWTON || which == X_FIXED ? ch[which][1] : 1;     /* PFIX3 */
    int ang = ev_angle;                 /* NOV3FIX1: an end in π: radians */
    if(trig_pi()) ev_angle = ANGLE_RAD;
    bool ran = run_cmd(cmd);
    ev_angle = ang;
    cas_iter_first = 1;
    cas_dt_from = cas_dt_to = NAN;          /* G7: only for this form */
    return ran;
}

/* The command built from the fields (or the matrix's cells): the Result's rows */
static int expr_width(cx a);
/* HOMES4: "lab" and a value on one row, or the label above when that is too wide */
static int label_w(char const *s);
/* NOV2FIX1: label and value on one headline row when they fit (measured), else the label above */
static void add_fit(char const *lab, cx v)
{
    expr_t *e = show(v);
    int w = 0, up, down;
    if(e) { m2_measure(e, &w, &up, &down); m2_free(e); }
    if(RES_X + label_w(lab) + w > at_right(379)) { add_text(lab, false); lab = ""; }
    add_row(lab, v);
}
static void add_value(char const *lab, cx v)
{
    if(expr_width(v) + 16 * (int)strlen(lab) + 30 > 360) { add_text(lab, false); lab = ""; }
    add_row(lab, v);
}
/* HOMES4: a line of text, wrapped once at a space when it is wider than the screen */
static void add_wrapped(char const *t, bool blue)
{
    t = TR(t);
    size_t n = strlen(t);
    if(n <= 40) { add_text(t, blue); return; }
    int cut = 40;
    while(cut > 10 && t[cut] != ' ') cut--;
    int skip = 1;
    if(cut <= 10) {                     /* NOV2FIX1: no space: before a + or -, never inside a number (2.90|88) */
        for(cut = 40; cut > 10 && t[cut] != '+' && t[cut] != '-' && (uint8_t)t[cut] != 0x87; cut--) {}
        skip = 0;
        if(cut <= 10) cut = 40;
    }
    char a[64];
    memcpy(a, t, cut);
    a[cut] = 0;
    add_text(a, blue);
    add_text(t + cut + skip, blue);
}

/* V1SOLVE: Solve a Question's solution (x_solve.c): the parts' answers as the headline, then every part's
   Working under its blue heading, as the other setup forms show their Working under the answer */
static uint64_t solve_shown;                /* bit i: answer row i came as shown (its decimal is made after) */
static void sv_value(char const *lab, cx v) { add_fit(lab, v); }
static void sv_shown(char const *lab, expr_t *e)
{
    bool text = !e || !lab;                 /* a text answer ("min (3, -22)"): as big as the others, no decimal */
    if(!lab) lab = "";
    if(!e) {
        e = m2_new(NULL, 0, false);
        if(!e) return;
        cursor_t c = { e, 0 };
        m2_insert_string(&c, lab);
        lab = "";
    }
    if(nrows >= MAXR) { m2_free(e); return; }
    row_t *r = &rows[nrows];
    snprintf(r->lab, sizeof r->lab, "%s", lab);
    r->x = e;
    r->d = NULL;
    r->blue = r->wrap = false;
    r->unit = "";
    if(nrows < 64 && !text) solve_shown |= (uint64_t)1 << nrows;
    nrows++;
}
static void sv_line(expr_t *e, bool blue)
{
    expr_t **w = realloc(work_rows, (work_n + 1) * sizeof *w);
    if(!w) { m2_free(e); return; }
    work_rows = w;
    if(blue && work_n < 128) work_blue[work_n >> 3] |= (uint8_t)(1 << (work_n & 7));
    work_rows[work_n++] = e;
}
static bool work_is_blue(int i) { return which == X_SOLVE && i < 128 && (work_blue[i >> 3] >> (i & 7) & 1); }
/* what was typed and the answers don't use is named above them (mechanics), never left out in silence */
static void not_used(void)
{
    if(!((solve_t >= XS_SUVAT && solve_t <= XS_VTGRAPH) || solve_t == XS_VMOVE || solve_t == XS_STRINGS || solve_t == XS_LADDER || solve_t == XS_STAGES)) return;
    for(int i = 0, k = 0, was = -1; i < form->nf && i < 32 && nrows < MAXR; i++) {
        field_t const *q = &form->f[i];
        if(!a[i][0] || q->kind == F_CHOICE || q->kind == F_HEAD || (xs_read >> i & 1) || !strcmp(a[i], "0") || (q->def == D_G98 && !strcmp(a[i], "9.8"))) continue;
        char const *n = fname(q);
        int h = i;
        if(!strcmp(n, "i=") || !strcmp(n, "j=")) { while(h > 0 && form->f[h].kind != F_HEAD) h--; n = form->f[h].name; }
        if(h == was) continue;
        was = h;
        char t[60];
        snprintf(t, sizeof t, "Not used: %s", n);
        t[10 + strcspn(t + 10, "=(")] = 0;
        add_text(t, false);
        row_t r = rows[nrows - 1];
        r.wrap = true;
        memmove(rows + k + 1, rows + k, (nrows - 1 - k) * sizeof *rows);
        rows[k++] = r;
        solve_shown <<= 1;                  /* (these rows are text: their bits are 0) */
    }
}
/* V200AQAMATHS: a point as decimals, (0.27, 0.39): each part on its own (cas_expr_decimal takes one number); 0: none */
static expr_t *point_decimal(expr_t const *x)
{
    int n = x->n, from = 1, any = 0;
    if(n < 5 || x->it[0].kind != IT_CHAR || x->it[0].code != '(' || x->it[n - 1].kind != IT_CHAR || x->it[n - 1].code != ')') return NULL;
    expr_t *o = m2_new(NULL, 0, false);
    if(!o) return NULL;
    cursor_t c = { o, 0 };
    m2_insert_char(&c, '(');
    int dep = 0, parts = 0;
    for(int i = 1; i < n; i++) {
        item_t const *t = &x->it[i];
        if(t->kind == IT_CHAR && t->code == '(') dep++;
        if(t->kind == IT_CHAR && t->code == ')' && i < n - 1) dep--;
        if(!(i == n - 1 || (!dep && t->kind == IT_CHAR && t->code == ','))) continue;
        while(from < i && x->it[from].kind == IT_CHAR && x->it[from].code == ' ') from++;
        expr_t *p = m2_copy_range(x, from, i), *d = m2_new(NULL, 0, false);
        bool ok = p && d && cas_expr_decimal(p, d);
        cas_error = 0;
        if(parts++) m2_insert_string(&c, ", ");
        if(p) m2_insert_expr(&c, ok ? d : p);
        any += ok;
        m2_free(p); m2_free(d);
        from = i + 1;
    }
    m2_insert_char(&c, ')');
    if(!any || parts < 2) { m2_free(o); return NULL; }
    return o;
}
/* CRITCALCFIX: an answer's "(b) ": the letter of the part of the Working it comes from; 0: none */
static int row_letter(row_t const *r)
{
    char const *l = r->lab;
    if(l[0] == '(' && l[1] >= 'a' && l[1] <= 'n' && l[2] == ')' && l[3] == ' ') return l[1];
    expr_t const *e = r->x;
    if(l[0] || !e || e->n < 4) return 0;
    for(int i = 0; i < 4; i++) if(e->it[i].kind != IT_CHAR) return 0;
    return e->it[0].code == '(' && e->it[1].code >= 'a' && e->it[1].code <= 'n' && e->it[2].code == ')' && e->it[3].code == ' ' ? e->it[1].code : 0;
}
/* Letters that don't start at (a), or miss one, look like an answer lost: then none has one */
static void tidy_answers(void)
{
    int last = 'a' - 1;
    bool gap = false;
    for(int i = 0; i < nrows; i++) {
        int k = row_letter(&rows[i]);
        if(!k) continue;
        gap |= k > last + 1 || k < last;
        last = k;
    }
    for(int i = 0; gap && i < nrows; i++) {
        row_t *r = &rows[i];
        /* (a second line lined up under "(a) " goes back with it) */
        if(!row_letter(r) && strncmp(r->lab, "    ", 4)) continue;
        if(r->lab[0]) memmove(r->lab, r->lab + 4, strlen(r->lab + 4) + 1);
        else m2_delete_range(r->x, 0, 4);
    }
}
static bool solve_execute(void)
{
    static xs_sink_t const sink = { sv_value, sv_shown, sv_line };
    memset(work_blue, 0, sizeof work_blue);
    solve_shown = 0;
    char const *title = NULL, *why = NULL;
    int f = -1, ang = ev_angle;
    if(trig_pi()) ev_angle = ANGLE_RAD;     /* (as Trig Solve: a range in pi is radians) */
    xs_acc = 0;                             /* V1SOLVE2: the form's Accuracy: row */
    for(int i = 0; i < form->nf; i++) if(form->f[i].kind == F_CHOICE && !strcmp(form->f[i].name, "Accuracy:")) xs_acc = ch[X_SOLVE][i];
    xs_was_deg = ang != ANGLE_RAD && ev_angle != ANGLE_RAD;
    if(xs_radians(solve_t)) ev_angle = ANGLE_RAD;       /* EDXCALC */
    bool ok = xs_solve(solve_t, (char const (*)[200])a, ch[X_SOLVE], &sink, &title, &why, &f);
    if(!xs_radians(solve_t)) ev_angle = ang;
    if(ok) {                                /* V1SOLVE2: the givens go with the answers to the next part's type */
        for(int i = 0; i < form->nf; i++) if(fv[i] && form->f[i].kind != F_CHOICE && form->f[i].kind != F_HEAD) xs_carry_given(xs_carry_key(solve_t, form->f[i].name), fv[i]);
        carry_live = true;
        not_used();
    }
    if(!ok) {
        ev_angle = ang;
        free_results();
        if(f >= 0 && f < form->nf) line = f;
        if(letter_why(title ? title : "")) { title = LT_TITLE; why = LT_WHY; }
        else if((title = title ? title : "Math ERROR", letter_in_curve(why))) why = letter_in_curve(why);
        error(title ? title : "Math ERROR", why);
        return false;
    }
    for(int i = 0; i < nrows && i < 64; i++) {     /* FORMAT: the shown answers' decimals */
        if(!(solve_shown >> i & 1) || !rows[i].x) continue;
        expr_t *d = point_decimal(rows[i].x);
        char t1[200], t2[200];
        bool pt = d != NULL;
        if(!d) d = m2_new(NULL, 0, false);
        if(d && (pt || cas_expr_decimal(rows[i].x, d))) {
            m2_to_linear(rows[i].x, t1, sizeof t1);
            m2_to_linear(d, t2, sizeof t2);
            if(strcmp(t1, t2)) { rows[i].d = d; any_dec = true; d = NULL; }
        }
        m2_free(d);
    }
    ev_angle = ang;
    tidy_answers();
    res_head = nrows;
    res_first = 0;
    m2_free(work_q);
    work_q = m2_new(NULL, 0, false);
    if(work_q) {                            /* the Working's first row: the question's first given ("Curve y=x³-3x²...") */
        cursor_t c = { work_q, 0 };
        int k = 0;                          /* (the first given that is filled in) */
        while(k < form->nf && !fv[k]) k++;
        if(k < form->nf) { m2_insert_string(&c, board_fixes() ? fname(&form->f[k]) : form->f[k].name); m2_insert_expr(&c, fv[k]); }
        else m2_insert_string(&c, form->title);
    }
    return true;
}

/* HOMES4: what OK puts in the Calculate line (exact, and its decimal for FORMAT) */
static void set_paste(cx a)
{
    m2_free(paste_x); m2_free(paste_d);
    paste_x = show(a);
    cx d = cas_to_decimal(a);
    paste_d = d && !cas_error && c_cmp(d, a) ? show(d) : NULL;
}
/* HOMES4: lhs (as typed) and '=' in front of a row's exact and decimal forms */
static void prefix(row_t *r, expr_t const *lhs, char ch)
{
    for(int k = 0; k < 2; k++) {
        expr_t *e = k ? r->d : r->x;
        if(!e) continue;
        cursor_t c = { e, 0 };
        if(lhs) m2_insert_expr(&c, lhs);
        if(ch) m2_insert_char(&c, ch);
    }
}
static int expr_width(cx a)
{
    expr_t *e = show(a);
    int w = 0, up, down;
    if(e) { m2_measure(e, &w, &up, &down); m2_free(e); }
    return w;
}
/* HOMES4: a series in rising powers: "lhs=series" on one row when it fits, else lhs= over the
   series, a few terms a row (the next row starts with its sign) */
#define SERIES_W 330
/* "+..." after the last row (a series goes on) */
static void dots(void)
{
    if(!nrows) return;
    for(int k = 0; k < 2; k++) {
        expr_t *e = k ? rows[nrows - 1].d : rows[nrows - 1].x;
        if(e) { cursor_t c = { e, e->n }; m2_insert_string(&c, "+..."); }
    }
}
static void eq_rows(expr_t const *lhs, cx s, bool more)
{
    show_asc = true;
    set_paste(s);
    int lw = 0, up, down;
    int room = more ? 30 : 0;                       /* V200BINOM: for "+...", which ran off the edge */
    if(lhs) m2_measure(lhs, &lw, &up, &down);
    if(lw + expr_width(s) + 12 + room <= SERIES_W || c_type(s) != C_ADD) {
        int n0 = nrows;
        add_row("", s);
        if(nrows > n0 && lhs) prefix(&rows[n0], lhs, '=');
        show_asc = false;
        if(more) dots();
        return;
    }
    if(lhs && nrows < MAXR) {
        row_t *r = &rows[nrows++];
        r->lab[0] = 0; r->d = NULL; r->blue = false; r->unit = "";
        r->x = m2_copy(lhs, NULL, 0);
        if(r->x) { cursor_t c = { r->x, r->x->n }; m2_insert_char(&c, '='); }
    }
    /* the terms by rising power */
    int n = c_n(s) < 24 ? c_n(s) : 24, deg[24];
    cx t[24];
    for(int i = 0; i < n; i++) {
        cx co[13];
        t[i] = c_arg(s, i);
        deg[i] = c_free_of(t[i], S_X) ? -1 : cas_poly(t[i], S_X, co, 12);
    }
    for(int i = 1; i < n; i++)
        for(int j = i; j > 0 && deg[j] < deg[j - 1]; j--) { cx q = t[j]; t[j] = t[j - 1]; t[j - 1] = q; int d = deg[j]; deg[j] = deg[j - 1]; deg[j - 1] = d; }
    for(int i = 0; i < n; ) {
        cx acc = t[i];
        int j = i + 1;
        while(j < n && expr_width(c_add(acc, t[j])) + 16 + (j == n - 1 ? room : 0) <= SERIES_W) acc = c_add(acc, t[j++]);
        int n0 = nrows;
        add_row("", acc);
        if(nrows > n0 && i && rows[n0].x) {
            char l[300] = "";          /* NOV1FIX2: the whole row (8 bytes gave "": "+-15120x^3") */
            m2_to_linear(rows[n0].x, l, sizeof l);
            if(l[0] != '-' && (uint8_t)l[0] != 0x87) prefix(&rows[n0], NULL, '+');
        }
        i = j;
    }
    show_asc = false;
    if(more) dots();
}

/* PFIX2: the Working's lines from cas_range_first on, as Result rows: notes in blue */
static void add_row(char const *lab, cx v);
static void add_wrapped(char const *t, bool blue);
static void work_result_lines(void)
{
    static char const *const note[] = { "As x", "Undefined", "No ", "So ", "The ", "Least", "Greatest", "f is " };
    for(int i = cas_range_first; i >= 0 && i < cas_work_n() && nrows < MAXR - 1; i++) {
        char t[64];
        work_line_text(i, t, sizeof t);
        /* (1)/(2) as 1/2 */
        for(char *p = t; (p = strchr(p, '\xb9')); p++) {
            char *l = p - 1, *r = p + 1, *q;
            if(l <= t || *l != ')' || *r != '(') continue;
            char *lo = l - 1;
            while(lo > t && *lo != '(' && *lo != ')' && *lo != ' ') lo--;
            if(*lo != '(' || !(q = strchr(r + 1, ')')) || memchr(r + 1, '(', q - r - 1) || memchr(r + 1, ' ', q - r - 1)) continue;
            /* "(A)" "÷" "(B)" -> "A/B" */
            char tail[64];
            snprintf(tail, sizeof tail, "%s", q + 1);
            size_t la = l - lo - 1, lb = q - r - 1;
            memmove(lo, lo + 1, la);
            lo[la] = '/';
            memmove(lo + la + 1, r + 1, lb);
            snprintf(lo + la + 1 + lb, sizeof t - (lo + la + 1 + lb - t), "%s", tail);
            p = lo;
        }
        bool blue = false;
        for(unsigned k = 0; k < sizeof note / sizeof *note; k++) blue |= !strncmp(t, note[k], strlen(note[k]));
        add_wrapped(t, blue);
    }
}
/* PFIX2: what Draw puts in a y= row: the function and its domain (lo, hi: NAN for none) */
static expr_t *draw_x;
static double draw_lo, draw_hi;
expr_t *xq_draw_e;
static void set_draw(void)
{
    m2_free(draw_x);
    draw_x = cas_draw_fn ? show(cas_draw_fn) : NULL;
    draw_lo = cas_draw_lo ? cas_eval(cas_draw_lo, NULL) : NAN;
    draw_hi = cas_draw_hi ? cas_eval(cas_draw_hi, NULL) : NAN;
}
static void make_draw(void)
{
    if(!draw_x) return;
    xq_draw_e = m2_copy(draw_x, NULL, 0);
    if(isnan(draw_lo) && isnan(draw_hi)) return;
    /* no end that way: far past the View Window */
    double w = fmax(fabs(gt_xmin), fabs(gt_xmax)), big = 10;
    while(big < 100 * w && big < 1e9) big *= 10;
    char t[64], l[24], h[24];
    snprintf(l, sizeof l, "%.10g", isnan(draw_lo) ? -big : draw_lo);
    snprintf(h, sizeof h, "%.10g", isnan(draw_hi) ? big : draw_hi);
    for(char *p = l; *p; p++) if(*p == '-') *p = '\x87';
    for(char *p = h; *p; p++) if(*p == '-') *p = '\x87';
    snprintf(t, sizeof t, ",[%s,%s]", l, h);
    cursor_t c = { xq_draw_e, xq_draw_e->n };
    m2_insert_string(&c, t);
}

/* NOV2FIX3: Lines and Points: the fields straight to cas_lines (no typed command, so no Catalog item) */
static cas_ans_t lines_ans[MAXR];
static int lines_n, lines_bad;
static cx lines_point(char const *s)
{
    /* (x,y): the two parts */
    size_t n = strlen(s);
    char t[200];
    if(n < 5 || s[0] != '(' || s[n - 1] != ')' || n >= sizeof t) return 0;
    memcpy(t, s + 1, n - 2);
    t[n - 2] = 0;
    int d = 0;
    for(char *p = t; *p; p++) {
        d += (*p == '(' || *p == '{') - (*p == ')' || *p == '}');
        if(*p == ',' && !d) {
            *p = 0;
            cx x = cas_parse(t), y = cas_parse(p + 1);
            return x && y && !cas_error ? c_list((cx[]){ x, y }, 2) : 0;
        }
    }
    return 0;
}
/* NOV3FIX3: Area's maths (cas_area_region) on the fields: the Working is its lines */
static int area_bad;
static bool area_line(int *code)
{
    cas_note[0] = 0;
    cas_area_note[0] = cas_area_note_dec[0] = 0;
    cas_last = 0;
    cas_work_reset();
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    area_bad = 0;
    if(!cas_init(0, 0, 0)) { *code = EV_MEMORY; ev_reason = "Not enough memory"; return true; }
    cas_reset();
    int mode = ch[X_AREA][3];
    if(mode == 1 && !a[4][0]) { area_bad = 4; *code = EV_SYNTAX; ev_reason = "Fill in Line y="; return true; }
    cx v[5] = { 0 };
    for(int i = 0; i < 5; i++) {
        if(i == 3 || (i == 4 && mode != 1) || ((i == 1 || i == 2) && !a[i][0])) continue;     /* NOV4FIX1: an empty end (Line y=) */
        v[i] = cas_parse(a[i]);
        int lnn = 0, used = 0;
        if((i == 1 || i == 2) && v[i] && sscanf(a[i], "ln(%d)%n", &lnn, &used) == 1 && !a[i][used] && lnn > 1)
            v[i] = c_fn_raw(F_LN, c_int(lnn));          /* NOV4FIX1: ln 4 kept as typed (not 2ln 2): the answer 6ln 4 - 5 */
        if(!v[i] || cas_error) {
            area_bad = i;
            *code = EV_SYNTAX;
            ev_reason = i == 0 ? "Type the curve as printed" : i == 4 ? "Type the line as printed" : "Check each field";
            return true;
        }
    }
    int s = cas_main_symbol(v[0]) >= 0 ? cas_main_symbol(v[0]) : S_X;
    cx r = cas_area_region(v[0], s, v[1], v[2], mode, v[4]);
    if(!r || cas_error) {
        *code = EV_MATH;
        ev_reason = cas_area_why ? cas_area_why : "No exact integral found";
        area_bad = cas_area_why && cas_area_why[0] == 'F' ? (a[1][0] ? 2 : 1) : cas_area_why && cas_area_why[0] == 'T' && cas_area_why[1] == 'o' ? 2 : 0;
        if(cas_area_why && cas_area_why[0] == 'T' && cas_area_why[1] == 'h') area_bad = a[2][0] ? 1 : 2;      /* NOV4FIX1: They never meet */
        return true;
    }
    cas_render_work();
    cas_last = r;
    *code = EV_OK;
    return true;
}
/* Simultaneous > Any (cas_any). AC stops it: looked at every 50 ms at most */
static bool ac_down(void)
{
#ifdef M2_HOST
    int sim_key_poll(void);
    return sim_key_poll() == K_AC;
#else
    static uint32_t last;
    if(cg_ms() - last < 50) return false;
    last = cg_ms();
    keys_update();
    return key_down(K_AC);
#endif
}
/* Simultaneous (Curves): every point of any equations (cas_any.c), where simult( can't say them all */
static cx any_out[ANY_POINTS][ANY_MAX];
static int any_np = -1;                 /* how many; 0: none, and why; -1: simult( answered */
static char const *any_why[2];          /* the message when there is no point */
static void any_line(int *code)
{
    static char const *const why[][2] = {
        [ANY_NONE] = { "No Solution", NULL }, [ANY_INFINITE] = { "Infinitely Many", "Solutions" },
        [ANY_NOTFOUND] = { "Not Found", "No point found that fits all" }, [ANY_NOTEQ] = { "Syntax ERROR", "Type an equation, with =" },
        [ANY_LETTER] = { "Syntax ERROR", "More letters than equations:\ntype another equation" },
        [ANY_MEMORY] = { "Not enough memory", NULL }, [ANY_STOPPED] = { "Stopped (AC)", NULL } };
    cas_note[0] = 0;
    cas_area_note[0] = cas_area_note_dec[0] = 0;
    cas_last = 0;
    cas_work_reset();
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    any_np = 0;
    *code = EV_MATH;
    int r = ANY_MEMORY, bad = -1, row[ANY_MAX], unit = cas_angle_unit;
    cas_any_stop = ac_down;
    for(int numbers = 0; numbers < 2 && r == ANY_MEMORY && cas_init(0, 0, 0); numbers++) {
        cx e[ANY_MAX];
        int n = 0;
        cas_reset();
        for(int i = 0; i < ANY_MAX && bad < 0; i++) {
            if(!a[i][0]) continue;
            row[n] = i;
            e[n] = cas_parse(a[i]);
            if(!e[n] || cas_error) bad = n;
            n++;
        }
        if(bad >= 0) { any_why[0] = "Syntax ERROR"; any_why[1] = "Type the equation as printed"; line = row[bad]; return; }
        cas_angle_unit = ev_angle == ANGLE_DEG ? 1 : ev_angle == ANGLE_GRA ? 2 : 0;
        r = cas_any(e, n, any_out, &any_np, numbers, &bad);
        cas_angle_unit = unit;
    }
    if(bad >= 0) line = row[bad];
    if(r != ANY_FOUND) { any_np = 0; memcpy(any_why, why[r], sizeof any_why); return; }
    cas_last = c_int(1);
    *code = EV_OK;
}
/* simult( first: its exact answers and their Working. sin, cos, tan: it finds the first angle only */
static bool simult_line(char const *cmd, expr_t *out, int *code)
{
    static char const *const angle[] = { "sin", "cos", "tan", "sec", "cot" };
    bool any = a[3][0] || a[4][0] || a[5][0];
    any_np = -1;
    for(int i = 0; i < 3; i++) for(int k = 0; k < 5; k++) if(strstr(a[i], angle[k])) any = true;
    if(!any) {
        bool ok = cas_line(cmd, out, code);
        if(!ok || *code != EV_MATH) return ok;
    }
    m2_clear(out);
    any_line(code);
    return true;
}
/* any_out as rows: smallest x first, as simult('s (without an end: nearest 0 first) */
static void any_rows(void)
{
    int n = cas_any_n, show_n = any_np, more = cas_any_more;
    if(show_n > (MAXR - 2) / (n + 1)) { show_n = (MAXR - 2) / (n + 1); more = ANY_MORE; }
    if(cas_any_more != ANY_MORE)
        for(int i = 1; i < any_np; i++)
            for(int j = i; j > 0; j--) {
                double d = 0;
                for(int k = 0; k < n && fabs(d) < 1e-9; k++) d = cas_eval(any_out[j][k], NULL) - cas_eval(any_out[j - 1][k], NULL);
                if(!(d < 0)) break;
                for(int k = 0; k < n; k++) { cx c = any_out[j][k]; any_out[j][k] = any_out[j - 1][k]; any_out[j - 1][k] = c; }
            }
    for(int s = 0; s < show_n; s++) {
        char lab[24];
        if(any_np > 1) { snprintf(lab, sizeof lab, "Solution %d", s + 1); add_text(lab, true); }
        for(int i = 0; i < n; i++) {
            cx e = any_out[s][i];
            add_row("", c_rel(R_EQ, c_sym(cas_any_sym[i]), c_has_float(e) ? c_flt(cas_eval(e, NULL)) : cas_tidy(e)));
        }
    }
    if(more) add_text(more == ANY_MORE ? "More solutions" : "There may be more solutions", true);
    res_head = nrows;
}
static bool lines_line(int *code)
{
    cas_note[0] = 0;
    cas_area_note[0] = cas_area_note_dec[0] = 0;
    cas_last = 0;
    cas_work_reset();
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    lines_n = 0;
    if(!cas_init(0, 0, 0)) { *code = EV_MEMORY; ev_reason = "Not enough memory"; lines_bad = 0; return true; }
    cas_reset();
    cx p[2] = { 0, 0 }, l[2] = { 0, 0 };
    for(int i = 0; i < 4; i++) {
        if(!a[i][0]) continue;
        cx v = i < 2 ? lines_point(a[i]) : cas_parse(a[i]);
        if(!v || cas_error) {
            lines_bad = i;
            *code = EV_SYNTAX;
            ev_reason = i < 2 ? "Type the point as (x,y)" : "Type the line as printed";
            return true;
        }
        if(i < 2) p[i] = v; else l[i - 2] = v;
    }
    lines_n = cas_lines(p, l, lines_ans, MAXR / 2, &lines_bad);
    if(lines_n < 0) {
        lines_n = 0;
        *code = EV_MATH;
        ev_reason = cas_lines_why ? cas_lines_why : "Check each field";
        return true;
    }
    cas_render_work();
    cas_last = c_int(1);
    *code = EV_OK;
    return true;
}
/* NOV2FIX3: a Working line (a taught one) as a Result row: lab on its row when it fits, else above it */
static void add_taught(char const *lab, int w)
{
    if(nrows >= MAXR - 1) return;
    show_taught = w;
    expr_t *e = show(0);
    show_taught = -1;
    if(!e) return;
    int ew, up, down;
    m2_measure(e, &ew, &up, &down);
    if(lab[0] && RES_X + os_text_width(OSF_MATH, lab) + 8 + ew > at_right(377)) { add_text(lab, false); lab = ""; }
    row_t *r = &rows[nrows++];
    snprintf(r->lab, sizeof r->lab, "%s", lab);
    r->x = e; r->d = NULL; r->blue = false; r->unit = "";
}

/* NOV3FIX1: a Trig Solve root with the other unit too, as Geometric's (θ=135° (3π/4 rad)): "θ=63.43° (1.11 rad)",
   "θ=1.11 rad (63.43°)"; a decimal root to 2 dp (the Working keeps every digit) */
static char trig_unit[MAXR][40];
static char trig_digits[120];           /* "θ=1.107148718, ...": the roots shown to 2 dp whose exact form has no digits */
/* the unit, and the other unit "(1.11 rad)" in the small font (a row never cut off) */
static int unit_w(char const *u, bool bare)
{
    char const *p = strstr(u, " (");
    if(p && bare) { char m[16]; int n = p - u < 15 ? (int)(p - u) : 15; memcpy(m, u, n); m[n] = 0; return n ? os_text_width(OSF_MATH, m) : 0; }
    if(!p) return os_text_width(OSF_MATH, u);
    char m[16];
    int n = p - u < 15 ? (int)(p - u) : 15;
    memcpy(m, u, n);
    m[n] = 0;
    return (n ? os_text_width(OSF_MATH, m) : 0) + 6 + os_text_width(OSF_MENU, p + 1);
}
static void unit_put(int x, int y, char const *u, bool bare)      /* bare: FORMAT shows an exact root's decimal: no "(30°)" */
{
    char const *p = strstr(u, " (");
    if(!p) { eq_put(x, y, OSF_MATH, OS_BLACK, u); return; }
    char m[16];
    int n = p - u < 15 ? (int)(p - u) : 15;
    memcpy(m, u, n);
    m[n] = 0;
    if(n) x = eq_put(x, y, OSF_MATH, OS_BLACK, m);
    if(!bare) eq_put(x + 6, y + 4, OSF_MENU, OS_BLACK, p + 1);
}
static void pi_text(int64_t p, int64_t q, char *t, int size)
{
    if(!p) { snprintf(t, size, "0"); return; }
    int len = snprintf(t, size, p < 0 ? "\x87" : "");
    int64_t a = p < 0 ? -p : p;
    if(a != 1) len += snprintf(t + len, size - len, "%lld", (long long)a);
    len += snprintf(t + len, size - len, PI);
    if(q != 1) snprintf(t + len, size - len, "/%lld", (long long)q);
}
static void dp2_text(double v, char *t, int size)
{
    v = round(v * (100 * HALF_UP)) / 100;
    if(v == 0) v = 0;
    char b[32];
    snprintf(b, sizeof b, "%.2f", fabs(v));
    int n = (int)strlen(b);
    while(n > 0 && b[n - 1] == '0') b[--n] = 0;     /* 63.40 as 63.4, 90.00 as 90 */
    if(n > 0 && b[n - 1] == '.') b[--n] = 0;
    snprintf(t, size, "%s%s", v < 0 ? "\x87" : "", b);
}
static void trig_row(char const *lab, cx x)
{
    bool deg = ev_angle == ANGLE_DEG;
    double v = cas_eval(x, NULL);
    if(!os_extras || (!deg && ev_angle != ANGLE_RAD) || !isfinite(v) || nrows >= MAXR) { add_row(lab, x); return; }
    bool dec = c_type(x) == C_FLT || c_has_float(x);
    char o[24] = "";
    int64_t p, q;
    cx k = dec ? 0 : cas_simplify(deg ? c_div(x, c_int(180)) : c_div(x, c_sym(S_PI)));
    if(k && !cas_error && !(c_rational(k, &p, &q) && llabs(q) <= 1000)) dec = true;    /* (π-sin⁻¹(4/5))/2: 1.11 */
    if(!dec && k && !cas_error) {
        if(deg) pi_text(p, q, o, sizeof o);
        else if(q == 1 || 180 % q == 0) snprintf(o, sizeof o, "%s%lld", p * 180 / q < 0 ? "\x87" : "", llabs(p * 180 / q));
        else dp2_text(v * 180 / M_PI, o, sizeof o);
    }
    else { cas_error = 0; dp2_text(deg ? v * M_PI / 180 : v * 180 / M_PI, o, sizeof o); }
    if(dec && !(c_type(x) == C_FLT || c_has_float(x))) {
        char t[24];
        size_t len = strlen(trig_digits);
        ev_num_text(v, 10, '\x87', t, sizeof t);
        if(len + strlen(t) + 3 < sizeof trig_digits) snprintf(trig_digits + len, sizeof trig_digits - len, "%s%s", len ? ", " : "", t);
    }
    char *u = trig_unit[nrows];
    snprintf(u, sizeof trig_unit[0], deg ? DEG " (%s rad)" : " rad (%s" DEG ")", o);
    char const *keep = res_unit;
    res_unit = u;
    add_row(lab, dec ? c_flt(round(v * (100 * HALF_UP)) / 100) : x);
    res_unit = keep;
}

/* G7: "lab" and the values of Working line wi added: 37/100+9/125 (FORMAT: 0.37+0.072) */
static void terms_row(char const *lab, int wi)
{
    if(nrows >= MAXR) return;
    row_t *r = &rows[nrows++];
    snprintf(r->lab, sizeof r->lab, "%s", lab);
    r->x = r->d = NULL;
    r->blue = false;
    r->unit = "";
    int n = 0;
    for(char const *t = cas_work_txt(wi); *t; t++) n += *t == '\x06';
    for(int pass = 0; pass < 2; pass++) {
        expr_t *e = m2_new(NULL, 0, false);
        if(!e) return;
        cursor_t c = { e, 0 };
        bool same = true;
        for(int k = 0; k < n; k++) {
            cx v = cas_work_ref(wi, k), d = pass ? cas_to_decimal(v) : v;
            same = same && !c_cmp(d, v);
            expr_t *s = d ? show(d) : NULL;
            if(k) m2_insert_char(&c, '+');
            if(s) { m2_insert_expr(&c, s); m2_free(s); }
        }
        if(pass && same) { m2_free(e); return; }
        if(pass) { r->d = e; any_dec = true; }
        else r->x = e;
    }
}
/* G7: Find's probability as it is written: P(1<=X<5)=P(1<=X<=4), =the values added, =the total */
static void dt_rows(cx el)
{
    bool step = cas_dt_step >= 0 && cas_dt_step < cas_work_n(), sum = cas_dt_sum >= 0 && cas_dt_sum < cas_work_n();
    add_text(step ? cas_work_label(cas_dt_step) : cas_slot_name[3], false);
    if(sum) terms_row("=", cas_dt_sum);
    add_row("=", c_arg(el, 1));
}

static bool run_cmd(char const *cmd)
{

    free_results();
    res_first = 0;
    res_dec = any_dec = false;
    res_unit = "";
    char const *letter = strstr(a[0], "theta") ? "theta" : "x";
    expr_t *out = m2_new(NULL, 0, false);
    if(!out) return false;
    int code = EV_SYNTAX;
    cas_keep_ans = true;
    cas_show_paren = which >= X_VANGLE;     /* HOMES2: (1, 2, 3), not braces, in the Working */
    cas_show_lower = which >= X_DIVA && !caps() && which != X_IFORM;    /* ... and its letters as on the Result (w, k; the lines' L, M stay) */
    cas_work_lower = os_extras && m2_lower && (which == X_SIMULT || de_small());      /* CRITCALCFIX: ... and y small, as it was typed (the others' letters are their own: L, M, dN/dT) */
    int ang = ev_angle;
    if(which == X_VANGLE) ev_angle = ANGLE_DEG;      /* EDXFIX5: its rows and its Working are in degrees (the command follows Angle) */
    bool ok = which == X_SIMULT ? simult_line(cmd, out, &code) : which == X_LINES ? lines_line(&code) : which == X_AREA ? area_line(&code) : cas_line(cmd, out, &code);
    ev_angle = ang;
    transf_reversed = false;
    if(ok && code == EV_OK && which == X_TRANSF) {
        /* UX7: not found this way: try the other way and say so */
        char t[24];
        m2_to_linear(out, t, sizeof t);
        expr_t *o2 = strcmp(t, "Not Found") ? NULL : m2_new(NULL, 0, false);
        int c2 = EV_SYNTAX;
        if(o2 && cas_line(transf_rev, o2, &c2) && c2 == EV_OK && (m2_to_linear(o2, t, sizeof t), strcmp(t, "Not Found"))) {
            m2_free(out);
            out = o2;
            transf_reversed = true;
        }
        else if(o2) { m2_free(o2); m2_clear(out); ok = cas_line(cmd, out, &code); }     /* the first way's Working back */
    }
    cas_show_paren = cas_show_lower = cas_work_lower = false;
    cas_keep_ans = false;
    if(!ok || code != EV_OK) {
        m2_free(out);
        if(which == X_SIMULT && any_np >= 0) { error(any_why[0], any_why[1]); return false; }
        char const *why = ok ? ev_reason : NULL;
        /* a reason that names the typed command's arguments says nothing here */
        if(which == X_LINES) line = lines_bad;          /* NOV2FIX3: its own reasons, on the field */
        else if(which == X_AREA) line = area_bad;       /* NOV3FIX3 */
        else if(why && strncmp(why, "Can't solve: ", 13) && (strchr(why, '(') || strchr(why, ':') || strstr(why, "Check the brackets")))
            why = which >= X_MDET && !calcx() ? "Check each entry" : which == X_BTERM ? "f(x): a bracket to a power" : which == X_BINOM ? "Bracket: a bracket to a power" : "Check each field";
        if(ok && code == EV_MATH && which == X_MINV) why = "det=0: no inverse";
        if(letter_why("")) { error(LT_TITLE, LT_WHY); return false; }
        if(why && !strncmp(why, "Type a number, not", 18)) line = which == X_TRAP && a[1][0] ? 1 : 0;     /* (cas_cmd.c: a letter in f(x), y values) */
        error((which == X_LINES || which == X_AREA) && why && !strncmp(why, "Fill in", 7) ? "Missing Value" : ev_message(ok ? code : EV_SYNTAX), why);
        return false;
    }
    work_rows = cas_work_rows;
    work_n = cas_work_nrows;
    cas_work_rows = NULL;
    cas_work_nrows = 0;
    /* HOMES3: Form a DE's "To solve it: dsolve(Ans)" is Calculate's route; here it is TOOLS > Solve It */
    for(int i = work_n - 1; i >= 0 && is_formed(); i--) {
        char t[200] = "";
        m2_to_linear(work_rows[i], t, sizeof t);
        if(!strstr(t, "dsolve")) continue;
        m2_free(work_rows[i]);
        memmove(work_rows + i, work_rows + i + 1, (work_n - i - 1) * sizeof *work_rows);
        work_n--;
    }
    cx v = cas_last;
    char lab[40];
    if(!v || which == X_VERIFY) {       /* (GCSE: a verify( with letters found: {a=8,b=6}) */
        /* a word for an answer: No Solution, Sign Change ... */
        if(which == X_SIGN) {
            cx f = cas_parse(a[0]), lo = cas_parse(a[1]), hi = cas_parse(a[2]);
            double fa, fb;
            bool jump = false;
            if(f && !cas_error && c_type(f) == C_REL && c_kind(f) == R_EQ) {
                /* NOV0FIX1: the equation as printed (x³=e^(6-2x)): f(x) = left - right, the M1 line */
                f = c_sub(c_arg(f, 0), c_arg(f, 1));
                add_row("f(x)=", f);
                if(nrows) { m2_free(rows[nrows - 1].d); rows[nrows - 1].d = NULL; }
            }
            int sym = f ? cas_main_symbol(f) : -1;
            int k = f && lo && hi && !cas_error ? cas_signchange_in(f, sym >= 0 ? sym : S_X, &lo, &hi, &fa, &fb, &jump) : -1;
            if(k >= 0) {
                char xa[24], xb[24], na[24], nb[24];
                cx lo0 = cas_parse(a[1]), hi0 = cas_parse(a[2]);
                bool mvlo = c_cmp(lo0, lo) && fabs(cas_eval(lo0, NULL) - cas_eval(lo, NULL)) > 0, mvhi = c_cmp(hi0, hi) && fabs(cas_eval(hi0, NULL) - cas_eval(hi, NULL)) > 0;
                ev_num_text(cas_eval(lo, NULL), 10, '-', xa, sizeof xa);
                ev_num_text(cas_eval(hi, NULL), 10, '-', xb, sizeof xb);
                ev_num_text(fa, 10, '\x87', na, sizeof na);
                ev_num_text(fb, 10, '\x87', nb, sizeof nb);
                snprintf(lab, sizeof lab, "f(%s)=%s", xa, na); add_text(lab, false);
                snprintf(lab, sizeof lab, "f(%s)=%s", xb, nb); add_text(lab, false);
                if(mvlo || mvhi) {      /* V110MATHS1 */
                    char xo[24], tx[72];
                    ev_num_text(cas_eval(mvlo ? lo0 : hi0, NULL), 10, '-', xo, sizeof xo);
                    snprintf(tx, sizeof tx, "f(%s) has no value: %s is used", xo, mvlo ? xa : xb); add_text(tx, true);
                }
                bool za = fabs(fa) < 1e-12;
                if(za || fabs(fb) < 1e-12) { snprintf(lab, sizeof lab, "f(%s)=0: it is itself a root", za ? xa : xb); add_text(lab, true); }
                else if(jump) { add_text("f is not continuous between", true); add_text("them: no conclusion", true); }
                else if(k) {
                    /* NOV2FIX1: the ends as typed and f's own letter: "a root lies in π/5 < θ < 2π/5" (AQA 7357/1 Jun22
                       Q10b: R1 needs π/5 and 2π/5 in the conclusion), never cut off */
                    add_text("Sign change and f continuous,", true);
                    /* NOV3FIX1: a decimal end stays a decimal (1.5<x<1.6 as typed, never 3/2<x<8/5) */
                    cx dlo = strchr(a[1], '.') ? c_flt(cas_eval(lo, NULL)) : mvlo ? lo0 : lo;
                    cx dhi = strchr(a[2], '.') ? c_flt(cas_eval(hi, NULL)) : mvhi ? hi0 : hi;
                    cx in = c_rel(R_LT, c_rel(R_LT, dlo, c_sym(sym >= 0 ? sym : S_X)), dhi);
                    add_row("so a root lies in ", in);
                    if(nrows) { m2_free(rows[nrows - 1].d); rows[nrows - 1].d = NULL; }
                }
                else { add_text("Same sign: no root shown", true); add_text("(there may be an even number)", true); }
            }
        }
        if(which == X_VMEET) {
            char t[40];
            linear(out, t, sizeof t);
            add_text(strncmp(t, "Parallel", 8) ? "Skew" : "Parallel", false);
            add_text("The lines do not meet", true);
        }
        if(which == X_FACTOR) {
            /* f(a), then the factor theorem's conclusion in words */
            cx p = cas_parse(given_ascii), at = cas_parse(a[1]);
            if(p && at && !cas_error) {
                cx fa = cas_simplify(cas_subst(p, S_X, at));
                int64_t P, Q;
                cx X1 = c_sym(S_X), fac = c_rational(at, &P, &Q) ? c_sub(c_mul(c_int(Q), X1), c_int(P)) : c_sub(X1, at);
                char av[24], ft[40], lab[64];
                linear(fv[1], av, sizeof av);
                expr_t *fe = show(cas_simplify(fac));
                linear(fe, ft, sizeof ft);
                m2_free(fe);
                snprintf(lab, sizeof lab, "f(%s)=", av);
                if(!cas_error) add_row(lab, fa);
                if(c_is(fa, 0)) snprintf(lab, sizeof lab, "f(%s)=0: (%s) is a factor", av, ft);
                else snprintf(lab, sizeof lab, "Not 0: (%s) is not a factor", ft);
                add_text(lab, true);
                if(!c_is(fa, 0)) add_row("Remainder=", fa);
            }
        }
        if(which == X_SHOW || which == X_VERIFY || which == X_INDUCT || which == X_TRANSF) {
            /* HOMES4: the word, then each step (the Working's own rows: what it says in blue, then the line) */
            /* UX9: the word is the headline, the steps below it in the Working's font */
            res_head = 1;
            row_t *r = &rows[nrows++];
            r->lab[0] = 0; r->x = out; out = NULL; r->d = NULL; r->blue = false; r->unit = "";
            if(which == X_TRANSF) transf_headline(r);
            if(which == X_TRANSF && transf_reversed) add_wrapped(transf_note, true);      /* UX7 */
            for(int i = 0; i < cas_work_n() && nrows < MAXR - 1; i++) {
                char const *l = cas_work_label(i);
                cx e = cas_work_expr(i);
                if(which == X_TRANSF && r->wrap && transf_move(l)) continue;     /* UX9: in the headline */
                /* a short label on the row (n=1: left side=1), a long one above it */
                /* UX7: Transformation of a trig graph in Degree: its shifts and alpha are angles (60°, (60°, 4)) */
                bool ang = which == X_TRANSF && transf_trig && ev_angle == ANGLE_DEG && e && l
                           && (strstr(l, "c=") || !strcmp(l, AL "=") || !strncmp(l, "Max", 3) || !strncmp(l, "Min", 3));
                bool vec = which == X_TRANSF && transf_trig && ev_angle == ANGLE_DEG && e && l && strstr(l, "vector");
                int n0 = nrows;
                if(ang) res_unit = DEG;
                if(e && l && l[0] && strlen(l) <= 18 && expr_width(e) + 16 * (int)strlen(l) + 30 <= 360) add_row(l, e);
                else if(e) { if(l && l[0]) add_wrapped(l, true); add_row("", e); }
                else if(cas_work_txt(i)[0] && (strchr(cas_work_txt(i), 1) || (which == X_SHOW && cas_work_asis(i))) && nrows < MAXR - 1) {
                    /* NOV1FIX3: and Show That's lines with values in them (F(pi/2)-F(0)=(...)-(...)) */
                    /* NOV0FIX3: a taught line (Multiply top and bottom by (1-√2√n)/(1-√2√n)) in maths, as the others */
                    if(l && l[0]) add_wrapped(l, true);
                    row_t *t = &rows[nrows++];
                    t->lab[0] = 0; t->d = NULL; t->blue = false; t->unit = "";
                    show_taught = i;
                    t->x = show(0);
                    show_taught = -1;
                }
                else { char t[64]; work_line_text(i, t, sizeof t); add_wrapped(t, true); }
                res_unit = "";
                if(vec && nrows > n0) { deg_first(rows[nrows - 1].x); deg_first(rows[nrows - 1].d); }
                /* NOV0FIX1: the Start as typed when it has cosec, sec or cot (the CAS reads them as 1/sin ...) */
                if(which == X_SHOW && l && !strcmp(l, "Start:") && nrows > n0 && fv[0] && (strstr(a[0], "sec(") || strstr(a[0], "cot("))) {
                    row_t *st = &rows[nrows - 1];
                    m2_free(st->x); m2_free(st->d);
                    st->x = m2_copy(fv[0], NULL, 0);
                    st->d = NULL;
                }
            }
        }
        if(which == X_VERIFY && nrows == 1 && !cas_work_n() && rows[0].x) {
            char t[24];
            linear(rows[0].x, t, sizeof t);
            if(!strcmp(t, "Identity")) add_text("The two sides agree for every x", true);
        }
        if(!nrows && nrows < MAXR) {
            row_t *r = &rows[nrows++];
            r->lab[0] = 0;
            r->x = out;
            out = NULL;
            r->d = NULL;
            r->blue = false;
            r->unit = "";
        }
        m2_free(out);
        goto done;
    }
    m2_free(out);
    switch(which) {
    case X_DE1: case X_DE1F: case X_DE2: {
        /* y=..., labelled; with letters in a, b, c the list has N=... after it */
        bool many = c_type(v) == C_LIST && c_n(v);
        cx sol = many ? c_arg(v, 0) : v;
        int dep = 24;
        if(which == X_DE1F) { sol = cas_de_back(sol, f_dep, f_ind); dep = f_dep; }
        cx ex = 0;
        if(c_type(sol) == C_REL && c_type(c_arg(sol, 0)) == C_SYM && c_kind(c_arg(sol, 0)) == dep && expr_width(c_arg(sol, 1)) + 40 > RES_W) {
            /* UX9: an answer wider than the screen (y=(e^-x(60sin x+55cos x)+10sin 2x-5cos 2x)/25: 21 RIGHTs) is
               expanded and set out a few terms a row, each row starting with its sign, as a series is */
            ex = cas_expand(c_arg(sol, 1));
            if(!ex || cas_error || c_type(ex) != C_ADD || c_n(ex) > 24) { cas_error = 0; ex = 0; }
        }
        if(ex) {
            char lt[8];
            snprintf(lt, sizeof lt, "%s", which == X_DE1F ? f_lab[2] : "y=");
            lt[strlen(lt) - 1] = 0;                 /* y (eq_rows puts the =) */
            expr_t *lhs = m2_new(NULL, 0, false);
            if(lhs) { cursor_t c = { lhs, 0 }; m2_insert_string(&c, lt); }
            eq_rows(lhs, ex, false);
            m2_free(lhs);
            m2_free(paste_x); m2_free(paste_d);
            paste_x = paste_d = NULL;
        }
        else if(c_type(sol) == C_REL && c_type(c_arg(sol, 0)) == C_SYM && c_kind(c_arg(sol, 0)) == dep)
            add_row(which == X_DE1F ? f_lab[2] : "y=", c_arg(sol, 1));
        else if(c_type(sol) == C_REL) {
            /* an implicit answer: each side on its own row */
            add_row("", c_arg(sol, 0));
            add_row("=", c_arg(sol, 1));
        }
        else add_row("", sol);
        for(int i = 1; many && i < c_n(v); i++) add_row("", c_arg(v, i));
        if(which == X_DE2) {
            /* the auxiliary equation am^2+bm+c=0, as taught (in the Working too) */
            cx co[3];
            bool ok = true;
            for(int i = 0; i < 3 && ok; i++) { co[i] = cas_parse(a[i + 1]); ok = co[i] && !cas_error; }
            if(ok) {
                cx m = c_sym('M' - 'A');
                cx aux = c_rel(R_EQ, cas_expand(c_add(c_add(c_mul(co[0], c_pow(m, c_int(2))), c_mul(co[1], m)), co[2])), c_int(0));
                if(!cas_error) {
                    /* m as taught (M with letters in a, b, c, as the answer's K); no decimals */
                    bool low = true, ad = any_dec;
                    for(int i = 0; i < 3; i++) for(int q = 0; q < 26; q++) if(!c_free_of(co[i], q)) low = false;
                    add_text("Auxiliary equation:", true);
                    force_lower = low;
                    add_row("", aux);
                    force_lower = false;
                    m2_free(rows[nrows - 1].d);
                    rows[nrows - 1].d = NULL;
                    any_dec = ad;
                    work_prepend("Auxiliary equation: ", aux, low);
                }
            }
            cas_error = 0;
            /* UX9: then the complementary function and the particular integral (the Working's rows) */
            for(int i = 0; i < cas_work_n() && nrows < MAXR - 2; i++) {
                char const *l = cas_work_label(i);
                cx e = cas_work_expr(i);
                if(l && e && (!strncmp(l, "CF", 2) || !strncmp(l, "PI", 2))) { add_row(l, e); m2_free(rows[nrows - 1].d); rows[nrows - 1].d = NULL; }
            }
        }
        else if(work_has("Separate")) add_text("Separate the variables", true);
        else if(work_has("Linear")) {
            cx I = work_find("Integrating factor");
            add_text(I ? "Linear: the integrating factor is" : "Linear: use an integrating factor", true);
            if(I) add_row("", I);
        }
        else if(work_has("Integrate")) add_text("Integrate both sides", true);
        if(which == X_DE1F && (f_dep != 24 || f_ind != S_X)) {
            char t[48];
            snprintf(t, sizeof t, "Solve with Y for %c, x for %c", f_dep == S_X ? 'x' : 'A' + f_dep, f_ind == S_X ? 'x' : 'A' + f_ind);
            work_prepend(t, 0, false);
        }
        constants_note(sol);
        break; }
    case X_DESYS:
        if(c_type(v) == C_LIST) for(int i = 0; i < c_n(v); i++) add_row("", c_arg(v, i));
        else add_row("", v);
        constants_note(v);
        break;
    case X_FPROP: case X_FTANK: case X_FFORCE: case X_FRATES: {
        add_row("", v);
        /* the equation as First Order takes it (dN/dT=f; V dV/dx=g: dV/dx=g/V), its letters kept */
        f_ok = false;
        int dep = -1, ind = -1;
        cx t = c_type(v) == C_REL ? cas_de_take(c_rel(R_EQ, c_arg(v, 0), c_int(1)), &dep, &ind) : 0;
        if(!t && which == X_FPROP && c_type(v) == C_REL) {
            /* K still a letter: Calculate's dsolve(Ans) refuses it; the amount and T are known here */
            cas_error = 0;
            dep = a[0][0] - 'A';
            ind = dep == 'T' - 'A' ? S_X : 'T' - 'A';
            t = c_int(1);
        }
        bool letter_ok = (dep == S_X || (dep >= 0 && dep < 26)) && (ind == S_X || (ind >= 0 && ind < 26)) && dep != ind;
        if(t && !cas_error && letter_ok) {
            cx f = cas_simplify(c_mul(c_arg(v, 1), t == c_int(1) || c_is(t, 1) ? c_int(1) : cas_de_back(t, dep, ind)));
            m2_free(f_rhs);
            f_rhs = f && !cas_error ? show(f) : NULL;
            f_dep = dep;
            f_ind = ind;
            f_ok = f_rhs != NULL;
        }
        cas_error = 0;
        if(f_ok) add_text("To solve it: TOOLS, Solve It", true);
        else if(which == X_FFORCE && ch[which][2] == 2) add_text("Second order: use Second Order", true);
        break; }
    case X_ISUB: case X_IPARTS: case X_IFORM: case X_IMEAN: case X_IRMS:
        /* HOMES4: the value (K=1, A=4/3 for a form with letters), then the check against the answer given */
        if(c_type(v) == C_LIST) for(int i = 0; i < c_n(v); i++) add_row("", c_arg(v, i));
        else {
            set_paste(v);
            add_value(which == X_IMEAN ? "Mean value=" : which == X_IRMS ? "RMS value=" : "Integral=", v);
            /* no limits: +c, as written (not pasted) */
            row_t *r = &rows[nrows - 1];
            for(int k = 0; k < 2 && (which == X_ISUB || which == X_IPARTS) && !a[3][0]; k++) {
                expr_t *e = k ? r->d : r->x;
                if(e) { cursor_t c = { e, e->n }; m2_insert_string(&c, "+c"); }
            }
        }
        for(int i = 0; i < cas_work_n(); i++) {
            char const *l = cas_work_label(i);
            if(l && (strstr(l, "printed") || strstr(l, "Not equal"))) {
                /* "the printed form" is the answer the question gives */
                char t[64], u[80], *p;
                work_line_text(i, t, sizeof t);
                if((p = strstr(t, "the printed form"))) { *p = 0; snprintf(u, sizeof u, "%sthe answer given%s", t, p + 16); }
                else snprintf(u, sizeof u, "%s", t);
                add_text(u, true);
            }
        }
        break;
    case X_SMALL: add_row("y" "\xe6\xb1", v); break;        /* PFIX1: y ~ 3x+1 */
    case X_BINOM: case X_MACL: case X_KNOWN: {
        /* (2+3x)^5=32+240x+..., then where it is valid and the estimate */
        bool many = c_type(v) == C_LIST && c_n(v);
        /* the left side as typed: f(x), or (a+bx) to the n */
        if(which == X_BINOM && a[3][0]) {       /* NOV1FIX2: One term: Power of x */
            set_paste(v);
            if(a[4][0]) { if(many) for(int i = 0; i < c_n(v); i++) add_row(i ? "or " : "", c_arg(v, i)); else add_row("", v); break; }
            add_row("Term=", v);
            cx co = cas_simplify(cas_subst(v, S_X, c_int(1)));
            if(co && !cas_error) add_row("Coefficient=", co);
            cas_error = 0;
            break;
        }
        expr_t *lhs = fv[0] ? m2_copy(fv[0], NULL, 0) : NULL;
        cx s = many ? c_arg(v, 0) : v;
        bool more = which != X_BINOM || many;       /* V200BINOM: a power that is not whole: the terms never end */
        if(which == X_BINOM && !many && cas_binom_first) { s = cas_binom_first; more = true; }
        else if(which == X_BINOM && !many && c_type(s) == C_ADD) {
            /* a whole power n: the CAS gives every term; keep the first Terms (rising powers) */
            int keep = atoi(a[1]);
            cx acc = 0, co[13];
            for(int i = 0; i < c_n(s); i++) {
                cx t = c_arg(s, i);
                int d = c_free_of(t, S_X) ? 0 : cas_poly(t, S_X, co, 12);
                if(d < 0 || d >= keep) { more = true; continue; }
                acc = acc ? c_add(acc, t) : t;
            }
            if(acc) s = acc;
        }
        eq_rows(lhs, s, more);
        m2_free(lhs);
        /* where it is valid (|x|<1/2, or x>-1/2 and x<=1/2), then the estimate */
        for(int i = 1, nv = 0; many && i < c_n(v); i++) {
            if(c_type(c_arg(v, i)) == C_REL) add_row(nv++ ? "and " : "Valid for ", c_arg(v, i));
            else add_row("Estimate=", c_arg(v, i));
        }
        break; }
    case X_CIS: case X_CISBIN: case X_SUMS: case X_PAREA: case X_PDIFF:
        if(which <= X_CISBIN) set_paste(v);
        add_value(which == X_PAREA ? "Area=" : which == X_PDIFF ? "dy/dx=" : "Sum=", v);
        if(which == X_PDIFF && a[2][0]) {
            /* UX7: At T=: the gradient there and the point (x, y) */
            cx T = cas_parse(a[2]), xt = cas_parse(a[0]), yt = cas_parse(a[1]);
            int ts = xt && cas_main_symbol(xt) >= 0 ? cas_main_symbol(xt) : 19;
            if(T && xt && yt && !cas_error) {
                char tl[24];
                linear(fv[2], tl, sizeof tl);
                snprintf(lab, sizeof lab, "At T=%s", tl);
                add_text(lab, true);
                cx dv = cas_simplify(cas_subst(v, ts, T));
                bool dv_ok = dv && !cas_error && c_free_of(dv, ts);     /* PFIX4: else dx/dt = 0 there (upright) */
                if(dv && !cas_error) add_row("dy/dx=", dv);
                else add_text("dx/dt=0 there: no gradient", true);
                cas_error = 0;
                cx px = cas_simplify(cas_subst(xt, ts, T)), py = cas_simplify(cas_subst(yt, ts, T));
                if(px && py && !cas_error) point_row("Point ", c_list((cx[]){ px, py }, 2));
                if(px && py && !cas_error) {
                    /* PFIX4: the tangent and normal there, as the mark scheme writes them */
                    cx ln[4];
                    int nl = cas_tangent_lines(dv_ok ? dv : 0, px, py, ln);
                    for(int i = 0; i < nl && !cas_error; i++) {
                        if(i == 0) add_text("Tangent:", true);
                        if(i == (nl == 4 ? 2 : 1)) add_text("Normal:", true);
                        add_row("", ln[i]);
                    }
                }
            }
            cas_error = 0;
        }
        break;
    case X_RANGE:
        /* PFIX2: the range as inequalities (one row each: "or" between), then the summary lines */
        add_text(fv[1] || fv[2] ? "For these x, the range is" : "For all real x, the range is", true);
        if(c_type(v) == C_LIST) for(int i = 0; i < c_n(v); i++) { if(i) add_text("or", true); add_row("", c_arg(v, i)); }
        else add_row("", v);
        work_result_lines();
        break;
    case X_INVERSE: case X_COMPOSE:
        /* PFIX2: the lines from the Working's answer on; Draw graphs the answer with its domain */
        set_draw();
        if(cas_range_first < 0) add_row(which == X_INVERSE ? "f\xe5\xca(x)=" : "gf(x)=", c_type(v) == C_LIST ? c_arg(v, 0) : v);
        if(which == X_COMPOSE && gcse_on()) add_text("fg(x) is g first, then f: swap the two rows", true);
        work_result_lines();
        break;
    case X_LINMOD: case X_PCART:
        add_row("", cas_subst(v, 'X' - 'A', c_sym(S_X)));     /* y=3xåÂ: X as the x key types it */
        if(which == X_PCART && cas_pcart_u) {      /* PFIX4: which root, and why (the T range) */
            add_row("", cas_subst(c_rel(R_EQ, cas_pcart_u, cas_pcart_w), 'X' - 'A', c_sym(S_X)));
            char u[40] = "", lo[24] = "", hi[24] = "", t[120];
            expr_t *e = show(cas_pcart_u);
            if(e) { m2_to_linear(e, u, sizeof u); m2_free(e); }
            if(fv[2]) linear(fv[2], lo, sizeof lo);
            if(fv[3]) linear(fv[3], hi, sizeof hi);
            if(cas_pcart_sign == 2) snprintf(t, sizeof t, "Positive root taken: the range of T decides (For T from, to)");
            else if(cas_pcart_sign) snprintf(t, sizeof t, "%s root, since %s%s0 for %s\x10T\x10%s", cas_pcart_sign > 0 ? "Positive" : "Negative",
                                            u, cas_pcart_sign > 0 ? "\x12" : "\x10", lo, hi);
            else snprintf(t, sizeof t, "Both roots: %s changes sign for %s\x10T\x10%s", u, lo, hi);
            add_wrapped(t, true);
        }
        break;
    case X_BTERM: {
        set_paste(v);
        add_row("Term=", v);
        cx co = cas_simplify(cas_subst(v, S_X, c_int(1)));
        if(co && !cas_error) add_row("Coefficient=", co);
        cas_error = 0;
        break; }
    case X_RFORM: {
        /* 5sin(x+tan-1(4/3)), R=, alpha= (FORMAT: in decimals), where the max and min are */
        set_paste(v);
        {   /* UX9: an angle to 4 s.f. in a headline that would not fit (the full value is the alpha row) */
            cx hv = c_has_float(v) && expr_width(v) > RES_W ? round_sf(v, 4) : v;
            if(!hv || cas_error) { cas_error = 0; hv = v; }
            add_row("", hv);
        }
        {   /* UX7: Best fit names the form; a picked form with no acute alpha says which form fits */
            static char const *const fname[5] = { "", "R sin(x+" AL ")", "R sin(x-" AL ")", "R cos(x+" AL ")", "R cos(x-" AL ")" };
            if(!ch[which][3] && cas_rform_used >= 1 && cas_rform_used <= 4) {
                snprintf(lab, sizeof lab, "Best fit: %s%s", cas_rform_neg ? "-" : "", fname[cas_rform_used]);
                add_text(lab, true);
            }
            if(cas_rform_why) add_text(cas_rform_why, true);
        }
        cx R = work_find("R="), al = work_find(AL "=");
        if(R) add_row("R=", R);
        if(al) { res_unit = ev_angle == ANGLE_DEG ? DEG : ""; add_row(AL "=", al); res_unit = ""; }
        for(int i = 0; i < cas_work_n(); i++) {
            char const *l = cas_work_label(i);
            if(l && (!strncmp(l, "Max", 3) || !strncmp(l, "Min", 3)) && cas_work_expr(i)) {
                snprintf(lab, sizeof lab, "%s at ", l[1] == 'a' ? "Max" : "Min");
                res_unit = ev_angle == ANGLE_DEG ? DEG : "";
                add_row(lab, cas_work_expr(i));
                res_unit = "";
            }
        }
        break; }
    case X_DTABLE: case X_CPDF:
        /* CRITDATAFIX: probabilities that don't add to 1 are said first, not under the answers */
        for(int i = 0; i < cas_work_n(); i++) {
            char const *l = cas_work_label(i);
            if(!l || !cas_work_expr(i) || (strncmp(l, "The prob", 8) && strncmp(l, "The total is not", 16))) continue;
            char t[24];
            ev_num_text(cas_eval(cas_work_expr(i), NULL), 6, (char)0x87, t, sizeof t);
            snprintf(lab, sizeof lab, which == X_DTABLE ? "Not a distribution: P adds to %s" : "Not a pdf: its area is %s, not 1", t);
            add_text(lab, true);
        }
        /* E(X)=, Var(X)=, then SD= (and a letter's value first, the median last; G7: Find's probability after the letter) */
        for(int i = 0; c_type(v) == C_LIST && i < c_n(v); i++) {
            cx el = c_arg(v, i);
            if(which == X_DTABLE && c_type(el) == C_REL && c_type(c_arg(el, 0)) == C_SYM && c_kind(c_arg(el, 0)) == S_F0 + 3) {
                dt_rows(el);
                continue;
            }
            add_row("", el);
            if(c_type(el) == C_REL && c_type(c_arg(el, 0)) == C_SYM && c_kind(c_arg(el, 0)) == S_F0 + 2) {
                cx sd = cas_simplify(c_sqrt(c_arg(el, 1)));
                if(sd && !cas_error) add_row("SD=", sd);
                cas_error = 0;
            }
        }
        break;
    case X_LEASTN: {
        char t[24];
        linear(fv[1], t, sizeof t);
        snprintf(lab, sizeof lab, "P(at least one)>%s when", t);
        add_text(lab, true);
        add_row("n=", v);
        break; }
    case X_RTH: {
        int r = atoi(a[0]), n = atoi(a[1]);
        snprintf(lab, sizeof lab, "%d%s success on trial %d:", r, ordinal(r), n);
        add_text(lab, true);
        add_row("P=", v);
        break; }
    case X_TRIG: {
        res_unit = ev_angle == ANGLE_DEG ? DEG : "";
        snprintf(lab, sizeof lab, "%s=", letter[0] == 't' ? THETA : "x");
        {   /* "Every root in 0<=x<=360:" first, in blue */
            char ends[2][24], head[64];
            for(int e = 0; e < 2; e++) {
                if(fv[e + 1]) m2_to_linear(fv[e + 1], ends[e], sizeof ends[e]);
                else snprintf(ends[e], sizeof ends[e], "%s", default_shown(&form->f[e + 1]));
            }
            snprintf(head, sizeof head, "Every root in %s\x10%s\x10%s%s:", ends[0], letter[0] == 't' ? THETA : "x", ends[1], res_unit);
            add_text(head, true);
        }
        trig_digits[0] = 0;
        if(c_type(v) == C_LIST) for(int i = 0; i < c_n(v); i++) trig_row(lab, c_arg(v, i));
        else trig_row(lab, v);
        if(trig_digits[0] && os_extras) {     /* NOV3FIX1: the Working's last row: every digit of the roots shown to 2 dp */
            expr_t **w = realloc(work_rows, (work_n + 1) * sizeof *w);
            expr_t *e = w ? m2_new(NULL, 0, false) : NULL;
            if(w) work_rows = w;
            if(e) {
                cursor_t c = { e, 0 };
                char t[160];
                snprintf(t, sizeof t, "%s=%s", letter[0] == 't' ? THETA : "x", trig_digits);
                m2_insert_string(&c, t);
                work_rows[work_n++] = e;
            }
        }
        /* the roots left out where the equation is undefined, with the reason (the Working's own rows, small, in blue) */
        for(int i = 0; i < cas_work_n(); i++) {
            char const *l = cas_work_label(i);
            if(!l || strncmp(l, "Rejected", 8)) continue;
            for(int j = i; j <= i + 1 && j < cas_work_n() && nrows < MAXR; j++) {
                char const *lj = cas_work_label(j);
                if(j > i && (!lj || !strstr(lj, "there"))) break;
                char t[64];
                work_line_text(j, t, sizeof t);
                add_text(t, true);
            }
        }
        break; }
    case X_SIMULT: {
        if(any_np > 0) { any_rows(); break; }
        /* one set {x=.., Y=..}, or a list of them */
        bool many = c_type(v) == C_LIST && c_n(v) && c_type(c_arg(v, 0)) == C_LIST;
        int ns = many ? c_n(v) : 1;
        for(int s = 0; s < ns; s++) {
            cx set = many ? c_arg(v, s) : v;
            if(ns > 1) { snprintf(lab, sizeof lab, "Solution %d", s + 1); add_text(lab, true); }
            int n = c_type(set) == C_LIST ? c_n(set) : 1;
            cx el[8];
            for(int i = 0; i < n && i < 8; i++) el[i] = n == 1 && c_type(set) != C_LIST ? set : c_arg(set, i);
            if(n > 8) n = 8;
            /* x before y before z, as written */
            for(int i = 1; i < n; i++)
                for(int j = i; j > 0; j--) {
                    cx p = el[j - 1], q = el[j];
                    int sp = c_type(p) == C_REL && c_type(c_arg(p, 0)) == C_SYM ? c_kind(c_arg(p, 0)) : 99;
                    int sq = c_type(q) == C_REL && c_type(c_arg(q, 0)) == C_SYM ? c_kind(c_arg(q, 0)) : 99;
                    if(sp == S_X) sp = 'X' - 'A';           /* x with X */
                    if(sq == S_X) sq = 'X' - 'A';
                    if(sq < sp) { el[j - 1] = q; el[j] = p; }
                }
            for(int i = 0; i < n; i++) add_row("", el[i]);
        }
        res_head = nrows;           /* UX9: every solution is the answer (Solution 2 in the big font too) */
        {   /* PFIX4: each surd the other way, 2 sqrt 2 = sqrt 8 (a question asking for x = +-sqrt n reads it off) */
            int64_t done[4];
            int nd = 0;
            for(int s = 0; s < ns && nd < 4; s++) {
                cx set = many ? c_arg(v, s) : v;
                for(int i = 0; i < (c_type(set) == C_LIST ? c_n(set) : 0) && nd < 4; i++) {
                    cx e = c_arg(set, i);
                    if(c_type(e) != C_REL) continue;
                    cx val = c_arg(e, 1);
                    int64_t w = cas_surd_whole(val);
                    if(w < 0) { w = -w; val = c_neg(val); }
                    bool seen = !w;
                    for(int k = 0; k < nd; k++) if(done[k] == w) seen = true;
                    if(seen) continue;
                    if(!nd) add_text("Other form:", true);
                    done[nd++] = w;
                    add_row("", c_rel(R_EQ, val, c_raw(C_POW, (cx[]){ c_int(w), c_rat(1, 2) }, 2)));
                    /* exact under FORMAT too: 2.83=2.83 says nothing (V200CRASH: none, not the exact one twice: both are freed) */
                    if(nrows) { m2_free(rows[nrows - 1].d); rows[nrows - 1].d = NULL; }
                }
            }
        }
        break; }
    case X_AREA: add_value("Area=", v); break;    /* NOV3FIX3: the Working under it */
    case X_LINES: {
        /* NOV2FIX3: the answers (a line as its Working line), then every method line under them */
        for(int i = 0; i < lines_n; i++) {
            cas_ans_t const *q = &lines_ans[i];
            if(q->work >= 0) add_taught(q->lab, q->work);
            else if(!q->v) add_text(q->lab, false);
            else if(c_type(q->v) == C_LIST) {
                int n0 = nrows;
                point_row(q->lab, q->v);
                if(nrows > n0 && rows[n0].x) {
                    int w, up, down;
                    m2_measure(rows[n0].x, &w, &up, &down);
                    if(RES_X + os_text_width(OSF_MATH, q->lab) + 8 + w > at_right(377)) {
                        /* the label above the point when both do not fit */
                        row_t t = rows[n0];
                        nrows = n0;
                        add_text(q->lab, false);
                        rows[nrows] = t;
                        rows[nrows].lab[0] = 0;
                        nrows++;
                    }
                }
            }
            else add_value(q->lab, q->v);
        }
        res_head = nrows;
        for(int i = 0; i < cas_work_n() && nrows < MAXR - 2; i++) {
            char const *l = cas_work_label(i);
            if(l && l[0]) add_wrapped(l, true);
            if(cas_work_txt(i)[0]) add_taught("", i);
        }
        break; }
    case X_CIRCLE3: case X_CIRCLE: {
        cx cr = which == X_CIRCLE ? v : cas_circle(v);
        if(cr && !cas_error && c_type(cr) == C_LIST && c_n(cr) == 2) {
            point_row("Centre=", c_arg(cr, 0));
            add_row("Radius=", c_arg(cr, 1));
            cx e = circle_eq(cr);
            if(e && !cas_error) add_row("", e);
        }
        if(which == X_CIRCLE3) add_row("", cas_subst(v, 'X' - 'A', c_sym(S_X)));      /* x as the x key types it */
        break; }
    case X_NEWTON: case X_FIXED: {
        int n = c_type(v) == C_LIST ? c_n(v) : 0;
        if(which == X_NEWTON && work_has("f(x)=")) {          /* NOV0FIX1: the equation as printed: f(x) = left - right first */
            add_row("f(x)=", work_find("f(x)="));
            if(nrows) { m2_free(rows[nrows - 1].d); rows[nrows - 1].d = NULL; }
        }
        for(int i = 0; i < n; i++) { sub_name(lab, sizeof lab, "x", i + ch[which][1]); add_row(lab, c_arg(v, i)); }     /* PFIX3: from x0 or x1 */
        break; }
    case X_TRAP: {
        /* NOV0FIX2: h, the rule with the values put in, the estimate; below the x-axis the area is its size */
        /* NOV2FIX1: the answer first, in the big font, never cut off (the label above a value too wide for one
           row); then the method: the ordinates as the question counts them, h, the rule with the values put in */
        cx h = work_find("h=");
        add_fit("Estimate=", v);
        if(fv[0] && fv[0]->n && fv[1] && fv[1]->n) add_text("From the y values: f(x) is not used", true);
        if((c_type(v) == C_NUM || c_type(v) == C_FLT) && c_float(v) < 0) {
            /* (all of it below, or the curve crosses the axis and |estimate| is no area) */
            cx o = work_find("Ordinates:");
            bool up = false;
            for(int i = 0; o && i < c_n(o); i++) if(cas_eval(c_arg(o, i), NULL) > 1e-9) up = true;
            if(up) add_text("The curve crosses the x-axis: this is not the area", true);
            else {
                add_text("Below the x-axis: Area=|Estimate|", true);
                add_fit("Area=", c_flt(-c_float(v)));
            }
        }
        res_head = nrows;
        if(trap_strips > 0) {
            snprintf(lab, sizeof lab, "Ordinates: %d, Strips: %d", trap_strips + 1, trap_strips);
            add_text(lab, false);
        }
        if(h) add_row("h=", h);
        for(int i = 0; i + 1 < cas_work_n(); i++)
            if(!strncmp(cas_work_label(i), "h/2 (", 5) && !cas_work_expr(i + 1) && cas_work_label(i + 1)[0] != 'C') add_wrapped(cas_work_label(i + 1), false);
        break; }
    case X_VANGLE: {
        cx c = work_find("cos");
        res_unit = DEG;
        add_row("Angle=", v);
        res_unit = "";
        if(c) add_row("cos(Angle)=", c);
        cx o = work_find("Angle ABC=");             /* EDXFIX2 */
        if(o) {
            add_text("If a=AB and b=BC, angle ABC is the other one:", true);
            res_unit = DEG;
            add_row("Angle ABC=", o);
            res_unit = "";
            if((o = work_find("cos ABC"))) add_row("cos ABC=", o);
        }
        static char const *const w[1] = { "perpendicular" };
        work_notes(w, 1);
        break; }
    case X_VMEET:
        point_row("Meet at ", v);
        break;
    case X_VPLANE: {
        cx n = work_find("n=");
        add_row("Plane: ", v);
        if(n) point_row("Normal n=", n);
        break; }
    case X_VDIST:
        add_row("Distance=", v);
        break;
    case X_VMAG:                                    /* WK1 */
        if(c_type(v) == C_LIST) point_row("Vector=", v);
        else add_row("|a|=", v);
        break;
    case X_VAB:
        add_row("|AB|=", v);
        break;
    case X_VDIV:
        point_row("P=", v);
        break;
    case X_VPAR:
        add_row("", v);
        break;
    case X_VPGRAM:
        point_row("D=", v);
        break;
    case X_VTRI: {
        add_row("Area=", v);
        static char const *const side[3] = { "|AB|=", "|AC|=", "|BC|=" };
        for(int i = 0; i < 3; i++) { cx s = work_find(side[i]); if(s) add_row(side[i], s); }
        static char const *const w[3] = { "right angle", "isosceles", "equilateral" };
        work_notes(w, 3);
        break; }
    case X_DIVA: case X_DIVL: case X_DIVQ:
        if(c_type(v) == C_LIST && c_n(v) == 2) {
            add_row("Quotient=", c_arg(v, 0));
            add_row("Remainder=", c_arg(v, 1));
            if(c_is(c_arg(v, 1), 0)) add_text("Remainder 0: it is a factor", true);
        }
        break;
    case X_RPK: case X_RPPLUS: case X_RPINV: case X_RPSQ: {
        /* "New roots: 2a, 2b, 2c" (alpha, beta ...), then the equation */
        static char const *const gr[4] = { AL, BE, GA, DE };
        char k[24] = "", t[64] = "New roots: ";
        linear(fv[1], k, sizeof k);
        int deg = 0;
        cx cf[9];
        cx p = cas_parse(given_ascii);
        if(p && !cas_error) deg = cas_poly(cas_expand(p), S_X, cf, 8);
        for(int i = 0; i < deg && i < 4; i++) {
            size_t l = strlen(t);
            char const *g = gr[i];
            if(which == X_RPK) snprintf(t + l, sizeof t - l, "%s%s%s", i ? ", " : "", k, g);
            else if(which == X_RPPLUS) snprintf(t + l, sizeof t - l, "%s%s%s%s", i ? ", " : "", g, k[0] == '-' || k[0] == '\x87' ? "" : "+", k);
            else if(which == X_RPINV) snprintf(t + l, sizeof t - l, "%s1/%s", i ? ", " : "", g);
            else snprintf(t + l, sizeof t - l, "%s%s" SQ, i ? ", " : "", g);
        }
        if(deg > 4) { size_t l = strlen(t); snprintf(t + l, sizeof t - l, ", ..."); }
        add_text(t, true);
        add_row("", v);
        break; }
    case X_MDET: {
        char lab[16];
        snprintf(lab, sizeof lab, "det %s=", given_name);
        add_row(lab, v);
        cx s = work_find("Singular");
        int u = -1;
        for(int q = 0; q < S_PI && u < 0; q++) if(!c_free_of(v, q)) u = q;
        if(s && u >= 0) {
            /* "No inverse when x=3/2" */
            char nm[16] = "", lab[24];
            expr_t *ne = show(c_sym(u));
            linear(ne, nm, sizeof nm);
            m2_free(ne);
            snprintf(lab, sizeof lab, "%s=", nm);
            add_text("No inverse (singular) when", true);
            if(c_type(s) == C_LIST) for(int i = 0; i < c_n(s); i++) add_row(lab, c_arg(s, i));
            else add_row(lab, s);
        }
        else {
            static char const *const w[2] = { "singular", "has an inverse" };
            work_notes(w, 2);
        }
        break; }
    case X_MINV: {
        /* A^-1 = 1/det x the adjugate, as written */
        cx det = work_find("det=");
        if(!det || c_is(det, 0) || nrows >= MAXR) break;
        int n = c_n(v);
        cx adj[3];
        for(int i = 0; i < n && i < 3; i++) {
            cx rw[3];
            for(int j = 0; j < n && j < 3; j++) rw[j] = cas_simplify(c_mul(c_arg(c_arg(v, i), j), det));
            adj[i] = c_list(rw, n);
        }
        cx am = c_list(adj, n);
        row_t *r = &rows[nrows++];
        r->lab[0] = 0;
        r->blue = false;
        r->unit = "";
        r->x = r->d = NULL;
        for(int pass = 0; pass < 2; pass++) {
            /* FORMAT: the inverse's own entries as decimals */
            if(pass) { cx dv = cas_to_decimal(v); if(!dv || cas_error || !c_cmp(dv, v)) break; any_dec = true; }
            expr_t *e = m2_new(NULL, 0, false), *de = show(det), *ge = grid_of(pass ? v : am, pass);
            if(e && de && ge) {
                cursor_t c = { e, 0 };
                m2_insert_string(&c, given_name);
                m2_insert_pow(&c, "\x87" "1");
                m2_insert_char(&c, '=');
                if(pass) {
                    m2_insert_expr(&c, ge);
                    int ww, up, down;
                    m2_measure(e, &ww, &up, &down);
                    if(ww > 340) {
                        /* too wide for 10-figure decimals */
                        m2_clear(e);
                        c = (cursor_t){ e, 0 };
                        /* (1/det to 3 figures) x the adjugate */
                        double f = 1 / cas_eval(det, NULL);
                        expr_t *ae = grid_of(am, false), *fe = isfinite(f) ? show(c_flt(c_sf(f, 3))) : NULL;
                        m2_insert_string(&c, given_name);
                        m2_insert_pow(&c, "\x87" "1");
                        m2_insert_char(&c, '=');
                        if(fe) { m2_insert_expr(&c, fe); m2_insert_char(&c, 0xa9); }
                        if(ae) m2_insert_expr(&c, ae);
                        m2_free(ae);
                        m2_free(fe);
                    }
                    m2_free(de); m2_free(ge); r->d = e; continue;
                }
                m2_insert_frac(&c);
                m2_insert_char(&c, '1');
                m2_down(&c);
                m2_insert_expr(&c, de);
                m2_right(&c);
                m2_insert_expr(&c, ge);
            }
            m2_free(de);
            m2_free(ge);
            if(pass) r->d = e; else r->x = e;
        }
        break; }
    }
    /* what the Working concludes, under the numbers (trapezium: over- or underestimate; iteration: converges, staircase or cobweb) */
    /* NOV3FIX2: Fixed-Point's interval of width 0.001 first, under the values (AQA 7357/1 Jun21 Q7d) */
    for(int i = 0; i < cas_work_n() && which == X_FIXED; i++) {
        char const *l = cas_work_label(i);
        if(l && strstr(l, ": root in ")) add_text(l, true);
    }
    for(int i = 0; i < cas_work_n() && (which == X_TRAP || which == X_FIXED || which == X_NEWTON); i++) {
        char const *l = cas_work_label(i);
        if(l && (strstr(l, "estimate") || strstr(l, "onverge") || strstr(l, "diagram") || strstr(l, "in radians") || (gcse_on() && (strstr(l, " settle ") || strstr(l, " settle:"))))) add_text(l, true);
    }
    /* NOV0FIX3: no "OK: put it in the Calculate line" (nov0: nobody needs it); Small Angles without
       "Calculus: x in radians" (its approximations are radian ones by nature) */
    if(!strcmp(cas_note, EV_CALC_NOTE) && which != X_SMALL) add_text(EV_CALC_NOTE, true);      /* UX7: radian calculus under Deg / Gra */
    if(cas_area_note[0]) add_text(cas_area_note, false);                  /* PFIX3: the curve crosses the x-axis: the area */
done:
    /* the Working's first row: what was given */
    work_q = m2_new(NULL, 0, false);
    if(work_q) {
        cursor_t c = { work_q, 0 };
        if(which >= X_MDET && given_grid) {
            m2_insert_string(&c, given_name);
            m2_insert_char(&c, '=');
            m2_insert_expr(&c, given_grid);
        }
        if(which == X_DTABLE) {
            /* x=(1, 2, 3), P=(0.2, 0.5, 0.3) */
            int nr = table_rows();
            for(int col = 0; col < 2; col++) {
                m2_insert_string(&c, col ? ", P=(" : "x=(");
                for(int i = 0; i < nr; i++) {
                    if(i) m2_insert_string(&c, ", ");
                    if(tcell[i][col]) m2_insert_expr(&c, tcell[i][col]);
                }
                m2_insert_char(&c, ')');
            }
        }
        for(int i = 0; i < form->nf && which != X_DTABLE; i++) {
            field_t const *f = &form->f[i];
            if(f->kind == F_HEAD && !f->tag) continue;
            if(f->kind == F_CHOICE) {
                char t[40];
                choice_text(f, ch[which][i], t, sizeof t);
                if(c.pos) m2_insert_string(&c, ", ");
                m2_insert_string(&c, f->name);
                m2_insert_char(&c, ' ');
                m2_insert_string(&c, t);
                continue;
            }
            if(f->kind == F_GIVEN && given) {
                m2_insert_string(&c, f->name);
                m2_insert_expr(&c, given);
                continue;
            }
            if(f->kind == F_HEAD) {
                /* a=(1, 2, 3) */
                if(c.pos) m2_insert_string(&c, ", ");
                m2_insert_string(&c, f->tag);
                m2_insert_string(&c, "=(");
                for(int k = 1; k <= 3; k++) {
                    if(k == 3 && !fv[i + 3]) break;
                    if(k > 1) m2_insert_string(&c, ", ");
                    if(fv[i + k]) m2_insert_expr(&c, fv[i + k]);
                }
                m2_insert_char(&c, ')');
                i += 3;
                continue;
            }
            if(!fv[i] && !default_shown(f)) continue;
            if(c.pos) m2_insert_string(&c, ", ");
            m2_insert_string(&c, fname(f));
            if(fv[i]) m2_insert_expr(&c, fv[i]);
            else m2_insert_string(&c, default_shown(f));
            if(f->kind == F_ANGLE && ev_angle == ANGLE_DEG && !trig_pi()) m2_insert_string(&c, DEG);
        }
        if(which == X_BINOM) shown_letters(work_q);     /* V200BINOM: 3+kx, as in the lines below it */
    }
    return true;
}

//--- Result -------------------------------------------------------------------------------

/* a label in the maths font; a subscript digit is 6 px narrower than its cell (as the Formula Solver's names) */
static int put_label(int x, int y, char const *s, uint16_t fg)
{
    char part[40];
    s = lang_fit(s, OSF_MATH, 270);
    while(*s) {
        int n = 0, sub = 0;
        while(s[n]) {
            if((uint8_t)s[n] == 0xe5 && (uint8_t)s[n + 1] >= 0xd1 && (uint8_t)s[n + 1] <= 0xd3) { sub = 2; break; }
            if((uint8_t)s[n] == 0xe7 && s[n + 1] >= '0' && s[n + 1] <= '9') { sub = 2; break; }
            n++;
        }
        n += sub;
        if(n >= (int)sizeof part) n = sizeof part - 1;
        memcpy(part, s, n);
        part[n] = 0;
        x = eq_put(x, y, OSF_MATH, fg, part);
        if(sub) x -= 6;
        s += n;
    }
    return x;
}

/* UX9: the Result tab's layout, one function for every setup form (mech1 and proof1 build on it):
   - the headline first: rows 0 to head-1 (res_head, or any blue caption and then the rows up to the next
     blue note), the answer, in the
     big maths font as before; a row wider than the screen is never cut silently: LEFT/RIGHT scroll it
     24 px at a time with Calculate's blue marks; a sentence (wrap, or text too wide) is wrapped in the
     Working viewer's font instead; a gap under the headline when more follows (HEAD_GAP; Sayer, 26 Dec: no dotted rule)
   - then everything else (explanation, steps, the other values) as the Working viewer draws it: menu
     font text, small maths, wrapped at spaces and before + - =, notes in blue, about twice the lines
   - UP/DOWN move one screen line; the scrollbar counts screen lines */
#define HEAD_GAP 8                              /* between the headline and what follows it */
#define RES_END at_right(359)                   /* a scrolled row is cut here, its mark after it (as Calculate) */
/* V1SOLVE: on the heap (was static: 120 and 48), as many as the form needs: a whole solution 400 and 160 */
static int rl_max, wl_max;
#define RL_MAX rl_max
typedef struct { int row, kind, h, up, w; wvline_t l; uint16_t fg; } rline_t;   /* kind 0 big value, 1 big text, 2 small line, 3 big scrolled */
static rline_t *rl;
static int rl_n, rl_npool, res_hmax;
static expr_t *rl_pool[MAXR];
#define WL_MAX wl_max
static expr_t **wl_pool;                 /* NOV0FIX3: the Working's rows under the answer (small copies) */
static int wl_npool;

static int head_rows(void)
{
    if(res_head >= 0) return res_head < nrows ? res_head : nrows;
    /* a blue caption first (Every root in 0<=x<=2pi:) stays with the headline: the first answers after it */
    int h = 0;
    while(h < nrows && rows[h].blue) h++;
    while(h < nrows && !rows[h].blue) h++;
    return h;
}

static int label_w(char const *s)
{
    int w = 0;
    char part[40];
    s = lang_fit(s, OSF_MATH, 270);
    while(*s) {
        int n = 0, sub = 0;
        while(s[n]) {
            if((uint8_t)s[n] == 0xe5 && (uint8_t)s[n + 1] >= 0xd1 && (uint8_t)s[n + 1] <= 0xd3) { sub = 2; break; }
            if((uint8_t)s[n] == 0xe7 && s[n + 1] >= '0' && s[n + 1] <= '9') { sub = 2; break; }
            n++;
        }
        n += sub;
        if(n >= (int)sizeof part) n = sizeof part - 1;
        memcpy(part, s, n);
        part[n] = 0;
        w += os_text_width(OSF_MATH, part) - (sub ? 6 : 0);
        s += n;
    }
    return w;
}

/* row r (exact or decimal as FORMAT shows it) as one expression: its label, the value, its unit */
static expr_t *row_expr(row_t const *r, expr_t const *e)
{
    expr_t *s = m2_new(NULL, 0, false);
    if(!s) return NULL;
    cursor_t c = { s, 0 };
    if(r->lab[0]) m2_insert_string(&c, r->lab);
    size_t n = strlen(r->lab);
    char z = n ? r->lab[n - 1] : 0;
    if(e && ((z >= 'a' && z <= 'z') || (z >= 'A' && z <= 'Z'))) m2_insert_char(&c, ' ');     /* "when x=150", not "whenx" */
    if(e) m2_insert_expr(&c, e);
    if(e && r->unit[0] && !r->blue) m2_insert_string(&c, r->unit);
    return s;
}

/* NOV0FIX3: a Working row under the answer writes a list as (3, -2), not {3,-2} (no programmer notation on a Result) */
static void round_braces(expr_t *e)
{
    for(int i = 0; e && i < e->n; i++) {
        item_t *t = &e->it[i];
        if(t->kind == IT_CHAR && t->code == '{') t->code = '(';
        if(t->kind == IT_CHAR && t->code == '}') t->code = ')';
        round_braces(t->a); round_braces(t->b); round_braces(t->c); round_braces(t->d);
    }
}

/* V200AQAMATHS: an exact answer's decimal beside it, small ("2+1570ln 7/ln 5  \xe6\xb1 1900.247"): the question says "to 2 decimal
   places", and only FORMAT, which nothing on the screen speaks of, showed it. A number or a point; "=" when the decimal is
   all of it. Returns its width, 0: none */
static int approx_text(row_t const *r, char *t, int size)
{
    if(which != X_SOLVE || res_dec || !r->d || !r->x || r->blue || r->unit[0]) return 0;
    char s[120];
    m2_to_linear(r->d, s, sizeof s);
    bool list = strchr(s, ',') != NULL, exact = true;
    int k = 0;
    if(strlen(s) > 100) return 0;
    for(char const *p = s; *p; ) {
        if((*p >= '0' && *p <= '9') || *p == '.') {
            char *q, b[24];
            double v = strtod(p, &q);
            int dg = 0;
            for(char const *c = p; c < q; c++) dg += *c >= '0' && *c <= '9';
            if(q == p || *q == 'e' || *q == 'E' || v > 1e7) return 0;
            if(dg > (list ? 5 : 7)) exact = false;
            if(xs_acc > 0) xsi_fmt_acc(v, b, sizeof b);     /* (the form's own Accuracy:) */
            else ev_num_text(v, list ? 5 : 7, '\x87', b, sizeof b);
            if(strchr(b, '\xa9') || k + strlen(b) + 2 >= (size_t)size - 3) return 0;
            strcpy(t + 2 + k, b);
            k += (int)strlen(b);
            p = q;
        }
        else if(strchr("(), -\x87", *p)) { if(k > size - 6) return 0; t[2 + k++] = *p++; }
        else return 0;
    }
    if(!k) return 0;
    t[2 + k] = 0;
    if(exact) { memmove(t + 1, t + 2, k + 1); t[0] = '='; }
    else { t[0] = '\xe6'; t[1] = '\xb1'; }
    return os_text_width(OSF_MENU, t);
}
static bool approx_beside(int tw, int aw) { return RES_X + tw + 14 + aw <= at_right(372); }

/* a sentence in an answer (First above 5: n=2, 0.8 (1 d.p.) is secure): a word with a space or a full stop beside it */
static bool has_words(expr_t const *e)
{
    int run = 0;
    for(int i = 0; e && i <= e->n; i++) {
        int c = i < e->n && e->it[i].kind == IT_CHAR ? e->it[i].code : 0;
        if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) { run++; continue; }
        if(((c == ' ' || c == ':') && run >= 3) || (c == '.' && run)) return true;
        run = 0;
    }
    return false;
}

/* CRITCALCFIX: "(b) Displacement=150 m", a line of text too wide for the big letters: in the Working's font too. Cut at the edge it
   said 15 */
static bool says_number(row_t const *r, expr_t const *e)
{
    int at = -1;
    if(r->lab[0]) return false;
    for(int k = 0; k < e->n; k++) {
        if(e->it[k].kind != IT_CHAR) return false;
        if(e->it[k].code == '=' && at < 0) at = k + 1;
    }
    if(at < 0 || at >= e->n) return false;
    int const c = e->it[at].code;
    return (c >= '0' && c <= '9') || c == '-' || c == 0x87 || c == 0x99;
}
static void result_layout(void)
{
    for(int i = 0; i < rl_npool; i++) m2_free(rl_pool[i]);
    for(int i = 0; i < wl_npool; i++) m2_free(wl_pool[i]);
    rl_n = rl_npool = res_hmax = wl_npool = 0;
    int rn = which == X_SOLVE ? 400 : 120, wn = which == X_SOLVE ? 160 : 48;
    if(rl_max < rn) { void *p = realloc(rl, rn * sizeof *rl); if(p) { rl = p; rl_max = rn; } }
    if(wl_max < wn) { void *p = realloc(wl_pool, wn * sizeof *wl_pool); if(p) { wl_pool = p; wl_max = wn; } }
    if(!rl || !wl_pool) { rl_max = wl_max = 0; return; }
    int head = head_rows();
    for(int i = 0; i < nrows && rl_n < RL_MAX; i++) {
        row_t const *r = &rows[i];
        expr_t const *e = res_dec && r->d ? r->d : r->x;
        uint16_t fg = r->blue ? EQ_BLUE : OS_BLACK;
        if(i < head && !r->wrap) {
            if(!e && os_text_width(OSF_MENU, r->lab) <= RES_W) { rl[rl_n++] = (rline_t){ i, 1, 24, 0, 0, { 0 }, fg }; continue; }
            if(e) {
                int w, up, down;
                m2_measure(e, &w, &up, &down);
                if(up < 0) up = 0;
                int h = up + (down > 24 ? down : r->blue ? down + 4 : 24);
                int uw = r->unit[0] && !r->blue ? unit_w(r->unit, res_dec && r->d) : 0, tw = label_w(r->lab) + w + uw;
                if(RES_X + tw <= at_right(r->unit[0] ? 364 : 379)) {      /* (a glyph's last 2 columns are its gap: Integral=18.23333333 fits) */ rl[rl_n++] = (rline_t){ i, 0, h, up, w, { 0 }, fg };
                    char at[48];
                    int aw = approx_text(r, at, sizeof at);
                    if(aw && !approx_beside(tw, aw) && rl_n < RL_MAX) rl[rl_n++] = (rline_t){ i, 4, 20, 0, aw, { 0 }, fg };
                    continue;
                }
                /* wider than the screen: label, value and unit as one row that LEFT/RIGHT scroll */
                expr_t *s = which == X_SOLVE && (has_words(e) || says_number(r, e)) ? NULL :     /* (words: wrapped below, in the Working's font) */
                            rl_npool < MAXR ? row_expr(r, e) : NULL;
                if(s) {
                    rl_pool[rl_npool++] = s;
                    m2_measure(s, &w, &up, &down);
                    if(up < 0) up = 0;
                    int over = RES_X + w - RES_END;
                    over = (over + 23) / 24 * 24;
                    if(over > res_hmax) res_hmax = over;
                    rl[rl_n++] = (rline_t){ i, 3, up + (down > 24 ? down : 24), up, w, { s, 0, 0, 0, 0, 0, false }, fg };
                    char at[48];
                    int aw = approx_text(r, at, sizeof at);
                    if(aw && rl_n < RL_MAX) rl[rl_n++] = (rline_t){ i, 4, 20, 0, aw, { 0 }, fg };
                    continue;
                }
            }
        }
        /* the Working's lines: menu font, small maths, wrapped */
        expr_t *s = rl_npool < MAXR ? row_expr(r, e) : NULL;
        if(!s) continue;
        rl_pool[rl_npool++] = s;
        m2_set_small(s);
        wvline_t L[12];
        int n = wv_wrap(s, L, 0, 12, RES_W);
        for(int k = 0; k < n && rl_n < RL_MAX; k++) rl[rl_n++] = (rline_t){ i, 2, wv_line_h(&L[k]), 0, 0, L[k], i < head ? OS_BLACK : fg };
    }
    /* NOV0FIX3: the Working under the answer, as Show That's lines are (no TOOLS step); a row the
       Result already shows is not shown twice. Show That, Verify, Induction, Transformations show
       their Working as their rows already. */
    bool own = which == X_SHOW || which == X_VERIFY || which == X_INDUCT || which == X_TRANSF || which == X_LINES
               || which == X_SIGN;          /* Sign Change: its rows (f(a), f(b), the conclusion) are its Working */
    for(int i = letter_said; i < work_n && os_extras && !own && wl_npool < WL_MAX && rl_n < RL_MAX; i++) {
        char t[200], u[200];
        m2_to_linear(work_rows[i], t, sizeof t);
        bool dup = false;
        for(int j = 0; j < nrows && !dup && which != X_SOLVE; j++) {     /* (V1SOLVE: every line of a solution stays) */
            expr_t *s = row_expr(&rows[j], res_dec && rows[j].d ? rows[j].d : rows[j].x);
            if(!s) continue;
            m2_to_linear(s, u, sizeof u);
            m2_free(s);
            /* the same row, or the same left side (f(0)=-403.429 under f(0)=-403.4287935) */
            char const *te = strchr(t, '='), *ue = strchr(u, '=');
            dup = !strcmp(t, u) || (te && ue && te - t >= 2 && te - t == ue - u && !strncmp(t, u, te - t));
        }
        if(dup) continue;
        expr_t *s = m2_copy(work_rows[i], NULL, 0);
        if(!s) break;
        wl_pool[wl_npool++] = s;
        round_braces(s);
        m2_set_small(s);
        wvline_t L[12];
        int n = wv_wrap(s, L, 0, 12, RES_W);
        for(int k = 0; k < n && rl_n < RL_MAX; k++) rl[rl_n++] = (rline_t){ nrows, 2, wv_line_h(&L[k]), 0, 0, L[k], work_is_blue(i) ? EQ_BLUE : OS_BLACK };
    }
    for(int i = 0; i + 1 < rl_n; i++) if(rl[i].row < head && rl[i + 1].row >= head) rl[i].h += HEAD_GAP;
    if(res_hx > res_hmax) res_hx = res_hmax;
}

static void draw_result_(void);
/* V1SOLVE: a solution's rows keep their capitals (triangle ABC, the reaction R1): its letters are shown
   lower case where they are the CAS's (cas_show_lower), so Lowercase Letters has nothing to do there */
static void draw_result(void)
{
    bool lw = m2_lower;
    if(which == X_SOLVE || de_small()) m2_lower = false;
    draw_result_();
    m2_lower = lw;
}
static int rl_high(int i) { return rl[i].h; }
static read_page_t res_page(void) { return (read_page_t){ rl_n, VALUE_Y, VALUE_Y + WINDOW + 2, rl_high, false }; }
static void draw_result_(void)
{
    xblank();
    result_layout();
    read_page_t const pg = res_page();
    int const last = read_last(&pg);
    if(res_first > last) res_first = last;
    if(!res_first) eq_put(0, 24, OSF_MATH, EQ_BLUE, lang_fit(form->title, OSF_MATH, 382));
    int const y0 = read_y(&pg, res_first);
    int top = y0, bottom = VALUE_Y + WINDOW;
    res_shown = 0;
    for(int i = read_line(&pg, res_first); i < rl_n; i++) {
        rline_t const *l = &rl[i];
        row_t const *r = &rows[l->row];
        /* V1SOLVE2, V200EDGES: a row that only partly fits is drawn cut at the bottom, as Calculate's history cuts a
           row at its edge, not left as a gap that looks like the end (Conditional Probability's (c)) */
        bool cut = res_shown && top + l->h > bottom;
        if(cut && !page_row(top, l->h, y0, TO_TABS)) break;
        if(l->kind == 1) eq_put(RES_X, top + 3, OSF_MENU, l->fg, r->lab);
        else if(l->kind == 4) { char at[48]; if(approx_text(r, at, sizeof at)) eq_put(at_right(372) - l->w, top, OSF_MENU, OS_BLACK, at); }
        else if(l->kind == 2) wv_draw_at(&l->l, RES_X, top, l->fg, y0, cut ? TABS_END : bottom);
        else if(l->kind == 3) {
            int s = res_hx, L = top + l->up;
            m2_clip_x(RES_X - 2, RES_END);
            m2_whole_chars = true;
            if(r->blue) m2_draw_color(l->l.e, RES_X - s, L, EQ_BLUE);
            else m2_draw(l->l.e, RES_X - s, L, NULL);
            m2_whole_chars = false;
            m2_clip_x(-1000, 1000);
            if(s > 0) wv_scroll_mark(2, L, true);
            if(RES_X + l->w - s > RES_END) wv_scroll_mark(at_right(361), L, false);
        }
        else {
            expr_t const *e = res_dec && r->d ? r->d : r->x;
            int x = put_label(RES_X, top + l->up, r->lab, OS_BLACK);
            m2_clip_x(x, at_right(r->unit[0] ? 362 : 377));
            if(r->blue) m2_draw_color(e, x, top + l->up, EQ_BLUE);
            else m2_draw(e, x, top + l->up, NULL);
            m2_clip_x(-1000, 1000);
            if(r->unit[0] && !r->blue) unit_put(x + l->w, top + l->up, r->unit, res_dec && r->d);      /* x=30 then the degree sign, as written */
            char at[48];
            int aw = i < rl_n && approx_text(r, at, sizeof at) ? os_text_width(OSF_MENU, at) : 0;
            if(aw && approx_beside(x + l->w - RES_X, aw)) eq_put(at_right(372) - aw, top + l->up + 4, OSF_MENU, OS_BLACK, at);
        }
        page_row_end();
        top += l->h;
        res_shown += !cut;
    }
    read_bar(&pg, res_first);
    tabs(true);
}

/* a typed line's capitals as Lowercase Letters draws them, but for the constants' */
static void small_letters(expr_t *e)
{
    for(int i = 0; e && i < e->n; i++) {
        item_t *it = &e->it[i];
        if(it->kind == IT_CHAR && it->code > 'C') it->code = m2_shown_letter(it->code);
        small_letters(it->a);
        small_letters(it->b);
        small_letters(it->c);
        small_letters(it->d);
    }
}
static void show_work(void)
{
    if(!work_n) { eq_error("No Working", NULL, draw_result); return; }
    snprintf(working_title, sizeof working_title, "Working: %s", form->title);
    bool lw = m2_lower;
    if(de_small()) small_letters(work_q);
    if(which == X_SOLVE || caps()) m2_lower = false;          /* V1SOLVE: as draw_result; CRITCALCFIX: N, T as in its rows */
    working_view(work_q, work_rows, work_n);
    m2_lower = lw;
}

//--- HOMES3: Discrete (Table): a small two-column editor --------------------------------

#define COL1 194
static int t_top;

static void draw_table(expr_t const *edit, cursor_t const *cur)
{
    xblank();
    eq_put(0, 24, OSF_MATH, EQ_BLUE, lang_fit(form->title, OSF_MATH, 382));
    eq_put(18, VALUE_Y + 3, OSF_MENU, EQ_BLUE, "x");
    eq_put(COL1 + 12, VALUE_Y + 3, OSF_MENU, EQ_BLUE, "P(X=x)");
    eq_bar(0, VALUE_Y + 23, at_right(378), VALUE_Y + 23, OS_BLACK);
    int nt = t_lines(), nl = nt + DT_NF + 1, vis = WINDOW / 24 - 1;
    bool t_sb = nl > vis;           /* V101FIX: the scrollbar (below) */
    int extra = edit ? edit_h(edit) - 24 : 0;       /* PERF2: the row being typed in grows; the rows under it move down */
    if(line < t_top) t_top = line;
    if(line >= t_top + vis) t_top = line - vis + 1;
    while(extra && t_top < line && 24 * (line - t_top + 1) + extra > 24 * vis) t_top++;
    int ex = 0, ey = 0, ex1 = 0;
    for(int i = t_top; i < nl; i++, page_row_end()) {
        int y = VALUE_Y + 24 + 24 * (i - t_top) + (i > line ? extra : 0), h = i == line ? 24 + extra : 24;
        if(!page_row(y, h, VALUE_Y + 24, TO_TABS)) break;
        if(i == nl - 1) {
            dsubimage(FR_X + at_right(289), FR_Y + y, &img_eq_execute, 0, i == line && !edit ? 24 : 0, 90, 24, DIMAGE_NONE);
            if(i == line && !edit) theme_sel_pill(FR_X + at_right(289), FR_Y + y, FR_X + at_right(289) + 90 - 1, FR_Y + y + 24 - 1);
            continue;
        }
        if(i >= nt) {
            /* G7: Find:, From=, To= across the screen, as the other forms' rows */
            int fi = t_field(i);
            field_t const *f = &form->f[fi];
            bool lit = i == line && !edit;
            uint16_t fg = lit ? OS_WHITE : OS_BLACK;
            if(lit) eq_bar(0, y, list_end(t_sb), y + 23, OS_BLACK);     /* V101FIX */
            int x = put_label(18, y, f->name, fg);
            if(edit && i == line) { ex = x; ey = y; ex1 = at_right(377); continue; }
            if(f->kind == F_CHOICE) {
                char t[40];
                choice_text(f, ch[which][fi], t, sizeof t);
                eq_put(x + 6, y + 3, OSF_MENU, fg, t);
            }
            else if(fv[fi]) {
                m2_clip_x(x, at_right(358));
                m2_draw_color(fv[fi], x, y, fg);
                m2_clip_x(-1000, 1000);
            }
            if(lit) pencil_at(y);
            continue;
        }
        for(int c = 0; c < 2; c++) {
            int x0 = c ? COL1 : 0, x1 = c ? list_end(t_sb) : COL1 - 3;     /* V101FIX */
            bool lit = i == line && c == tcol && !edit;
            uint16_t fg = lit ? OS_WHITE : OS_BLACK;
            if(lit) eq_bar(x0, y, x1, y + 23, OS_BLACK);
            if(edit && i == line && c == tcol) { ex = x0 + 12; ey = y; ex1 = x1 - 2; continue; }
            if(tcell[i][c]) {
                m2_clip_x(x0 + 12, x1 - 2);
                m2_draw_color(tcell[i][c], x0 + 12, y, fg);
                m2_clip_x(-1000, 1000);
            }
        }
    }
    int rows = nt - t_top, room = TABS_END + 1 - VALUE_Y - 24;        /* (the column line stops under the table) */
    if(rows < 0) rows = 0;
    int bot = 24 * rows + (line - t_top < rows ? extra : 0);
    if(bot > room) bot = room;
    eq_bar(COL1 - 2, VALUE_Y, COL1 - 2, VALUE_Y + 24 + bot - 1, OS_BLACK);
    if(edit && ey) draw_typed(edit, cur, ex, ey, 24 + extra, ex1);
    if(nl > vis) scroll_bar(t_top, vis, nl);
    tabs(false);
}

/* type in the lit cell (first: the key, or -1 to edit it); EXE moves on to the next cell. True: HOME */
static bool table_enter(int first)
{
    int fi = t_field(line);
    expr_t **cell = fi >= 0 ? &fv[fi] : &tcell[line][tcol];
    expr_t *e = *cell && first < 0 ? m2_copy(*cell, NULL, 0) : m2_new(NULL, 0, false);
    if(!e) return false;
    cursor_t c = { e, first < 0 ? e->n : 0 };
    typing_e = e;
    typing_c = &c;
    if(first >= 0) {
        field_type(&c, first, draw_typing);
        if(field_popup_key(first) && m2_empty(e)) { m2_free(e); return false; }
    }
    bool home = false;
    while(1) {
        draw_table(e, &c);
        dupdate();
        int k = key_wait();
        if(k == K_EXE || k == K_OK) {
            m2_free(*cell);
            *cell = m2_empty(e) ? NULL : m2_copy(e, NULL, 0);
            if(fi >= 0) line++;
            else if(tcol == 0) tcol = 1;
            else if(line < TMAX - 1) { tcol = 0; line++; }
            break;
        }
        if(k == K_HOME) home = true;
        if(k == K_BACK || k == K_HOME) break;
        if(k == K_AC) { m2_clear(e); c.e = e; c.pos = 0; continue; }
        field_type(&c, k, draw_typing);
    }
    m2_free(e);
    return home;
}

/* a key on the table: 1 Execute, 2 HOME, else 0 */
static int table_key(int k)
{
    int nl = t_lines() + DT_NF + 1, fi = t_field(line);
    if(k == K_UP) line = list_step(k, line, nl);
    else if(k == K_DOWN) line = list_step(k, line, nl);
    else if(k == K_LEFT && fi < 0) tcol = 0;
    else if(k == K_RIGHT && fi < 0) { if(line < nl - 1) tcol = 1; }
    else if(line == nl - 1) return k == K_EXE || k == K_OK;
    else if(fi >= 0) {
        /* G7: Find:, From=, To= take keys as the other forms' fields */
        if(k == K_EXE) line++;
        else if(form->f[fi].kind == F_CHOICE) { if(k == K_OK || k == K_RIGHT) pick_choice(fi); }
        else if(k == K_DEL || k == K_AC) { m2_free(fv[fi]); fv[fi] = NULL; }
        else if(k == K_OK || k == K_RIGHT) return table_enter(-1) ? 2 : 0;
        else if(eq_types_something(k) || field_starts(k)) return table_enter(k) ? 2 : 0;
    }
    else if(k == K_DEL || k == K_AC) {
        m2_free(tcell[line][tcol]);
        tcell[line][tcol] = NULL;
        if(!tcell[line][0] && !tcell[line][1]) {
            /* an empty row goes, the rows under it move up */
            for(int i = line; i < TMAX - 1; i++) { tcell[i][0] = tcell[i + 1][0]; tcell[i][1] = tcell[i + 1][1]; }
            tcell[TMAX - 1][0] = tcell[TMAX - 1][1] = NULL;
        }
    }
    else if(k == K_EXE) {                   /* UX8: EXE moves on, as after typing a cell */
        if(tcol == 0) tcol = 1;
        else { tcol = 0; line++; }
    }
    else if(k == K_OK) return table_enter(-1) ? 2 : 0;
    else if(eq_types_something(k) || field_starts(k)) return table_enter(k) ? 2 : 0;
    return 0;
}

static expr_t *num_expr(double d)
{
    char t[32];
    ev_num_text(d, 10, '\x87', t, sizeof t);
    expr_t *e = m2_new(NULL, 0, false);
    if(e) { cursor_t c = { e, 0 }; m2_insert_string(&c, t); }
    return e;
}

/* TOOLS > Fill From Lists: x from one List, P(X=x) from another */
static void fill_from_lists(void)
{
    popitem_t it[VARS_LISTS];
    char names[VARS_LISTS][10];
    int slot[VARS_LISTS], n = 0;
    vars_init();
    for(int i = 0; i < VARS_LISTS; i++) {
        if(!vars_list_len(i)) continue;
        snprintf(names[n], sizeof names[n], "List %d", i + 1);
        it[n] = (popitem_t){ names[n], NULL, 0 };
        slot[n++] = i;
    }
    if(!n) { eq_error("No List Stored", "Store one in Statistics", draw_setup); return; }
    int rx = popup_list("x values", it, n, 0, draw_setup);
    if(rx < 0) return;
    int rp = popup_list("Probabilities", it, n, rx + 1 < n ? rx + 1 : 0, draw_setup);
    if(rp < 0) return;
    int lx = slot[rx], lp = slot[rp], len = vars_list_len(lx);
    if(vars_list_len(lp) != len) { eq_error("Dimension ERROR", "The Lists are not the same length", draw_setup); return; }
    for(int i = 0; i < TMAX; i++) for(int c = 0; c < 2; c++) { m2_free(tcell[i][c]); tcell[i][c] = NULL; }
    for(int i = 0; i < len && i < TMAX; i++) {
        tcell[i][0] = num_expr(vars_list_get(lx, i));
        tcell[i][1] = num_expr(vars_list_get(lp, i));
    }
    line = tcol = 0;
}

//--- Keys ----------------------------------------------------------------------------------

/* CRITSUBJECTSFIX: an answer that is one line, "HCF=18", "(b) 101101 in base 2": what stands after its last =, or its number; not a sentence */
static bool text_clip_row(int i, popitem_t *it, expr_t *out)
{
    static char (*txt)[48];
    if(!txt && !(txt = malloc(MAXR * sizeof *txt))) return false;
    expr_t const *e = rows[i].x;
    char t[160];
    m2_to_linear(e, t, sizeof t);
    int eq = -1, word = 0;
    for(int k = 0; k < e->n; k++) if(e->it[k].kind == IT_CHAR && e->it[k].code == '=') eq = k;
    for(int k = eq + 1; eq >= 0 && k < e->n && word < 2; k++) word = e->it[k].kind == IT_CHAR && ((e->it[k].code >= 'a' && e->it[k].code <= 'z') || e->it[k].code == ',') ? word + 1 + (e->it[k].code == ',') : 0;
    bool part = eq >= 0 && word < 2 && eq + 1 < e->n;
    if(!part && !clip_value(t, out)) return false;
    snprintf(txt[i], sizeof *txt, "%s", t + (row_letter(&rows[i]) ? 4 : 0));
    *it = (popitem_t){ txt[i], NULL, 0 };
    if(part && out) {
        while(eq + 2 < e->n && e->it[eq + 1].kind == IT_CHAR && e->it[eq + 1].code == ' ') eq++;
        expr_t *v = m2_copy_range(e, eq + 1, e->n);
        cursor_t c = { out, 0 };
        if(v) m2_insert_expr(&c, v);
        m2_free(v);
    }
    return true;
}
/* V110DAILY: the answers (labelled rows) for SHIFT 0's Clipboard list, each as shown (exact or decimal) */
static bool res_clip_row(int i, popitem_t *it, expr_t *out)
{
    static char (*val)[20];                     /* (the heap: static RAM is short in the giac build) */
    if(i < 0 || i >= nrows || !rows[i].x) return false;
    if(!rows[i].lab[0]) return which == X_SOLVE && text_clip_row(i, it, out);
    if(!val && !(val = malloc(MAXR * sizeof *val))) return false;
    expr_t const *e = res_dec && rows[i].d ? rows[i].d : rows[i].x;
    char a[64];
    m2_to_ascii(e, a, sizeof a);
    bool plain = strlen(a) < sizeof val[i];         /* a plain number is shown beside its label */
    for(char const *s = a; plain && *s; s++) plain = (*s >= '0' && *s <= '9') || strchr(".-E", *s);
    strcpy(val[i], plain ? a : "");
    it->label = rows[i].lab;
    it->value = val[i];
    it->flags = 0;
    if(out) { cursor_t c = { out, 0 }; m2_insert_expr(&c, e); }
    return true;
}

/* The Result tab until BACK (false) or HOME (true) */
static bool result_screen(void)
{
    while(1) {
        draw_result();
        dupdate();
        clip_offer_rows(nrows, 0, res_clip_row);
        int k = key_wait();
        if(k == K_HOME) return true;
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(k == K_BACK || k == K_PREVTAB) return false;
        else if(k == K_FORMAT) { if(any_dec) res_dec = !res_dec; }
        else if(k == K_OK && calcx() && paste_x) {
            /* HOMES4: the answer into the Calculate line (as shown: exact or decimal) */
            pasted = m2_copy(res_dec && paste_d ? paste_d : paste_x, NULL, 0);
            return false;
        }
        else if(k == K_TOOLS) {
            /* HOMES3: Form a DE's equation goes on to First Order */
            static popitem_t const it[2] = { { "Show Working", NULL, 0 }, { "Solve It", NULL, 0 } };
            static popitem_t const itd[2] = { { "Show Working", NULL, 0 }, { "Draw", NULL, 0 } };      /* PFIX2 */
            bool drw = (which == X_INVERSE || which == X_COMPOSE) && draw_x;
            int r = popup_list("Tools", drw ? itd : it, drw || (is_formed() && f_ok) ? 2 : 1, 0, draw_result);
            if(r == 0) show_work();
            if(r == 1 && drw) { make_draw(); return false; }
            if(r == 1) { want_solve = true; return false; }
        }
        else if(k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDOWN) { read_page_t const pg = res_page(); res_first = read_key(&pg, k, res_first); }
        else if(k == K_LEFT && res_hx > 0) res_hx -= 24;           /* UX9: a headline wider than the screen */
        else if(k == K_RIGHT && res_hx < res_hmax) res_hx += 24;
    }
}

static void enter_form(int w)
{
    which = w;
    if(w == X_AREA) area_rows();
    form = w == X_SOLVE ? sform(solve_t) : w == X_AREA ? &aform : w == X_DE1F ? &fform : w == X_TRANSF || w == X_RANGE || w == X_INVERSE || w == X_COMPOSE ? &tform : &forms[w];
    more_at = w == X_SOLVE && more_of(solve_t) >= 0 && form->nf > sforms[solve_t].nf ? sforms[solve_t].nf : -1;
    fv = fx[w];
    shared_load();                          /* UX8 */
    int fam = family(w);
    if(fam >= 0) { m2_free(fv[0]); fv[0] = shared_fx[fam] ? m2_copy(shared_fx[fam], NULL, 0) : NULL; }
    if(fam >= 0 && carry_live && xs_carry_find("curve")) { m2_free(fv[0]); fv[0] = m2_copy(xs_carry_find("curve"), NULL, 0); }     /* V200AQAMATHS: the part before's curve */
    line = off = 0;
    err_behind = NULL;
    while(!selectable(line)) line++;
    if(w == X_DTABLE) line = tcol = t_top = 0;
}

/* HOMES3: F_CHOICE: its options in a list */
static bool pick_choice(int fi)
{
    field_t const *f = &form->f[fi];
    popitem_t it[35];                           /* (Venn Diagram's Given and Find) */
    char t[35][40], title[40];
    int n = choice_count(f);
    if(n > 35) n = 35;
    for(int i = 0; i < n; i++) { choice_text(f, i, t[i], sizeof t[i]); it[i] = (popitem_t){ t[i], NULL, 0 }; }
    snprintf(title, sizeof title, "%s", f->name);
    size_t l = strlen(title);
    if(l && title[l - 1] == ':') title[l - 1] = 0;
    int r = popup_list(title, it, n, ch[which][fi], draw_setup);
    if(r >= 0) ch[which][fi] = r;
    if(which == X_AREA) area_rows();            /* NOV3FIX3: Line y= comes and goes with y= */
    return r >= 0;
}

/* HOMES3: First Order with Form a DE's equation in it, in its own letters */
static void open_formed(void)
{
    char d = f_dep == S_X ? 'x' : 'A' + f_dep, i = f_ind == S_X ? 'x' : 'A' + f_ind;
    snprintf(f_lab[0], sizeof f_lab[0], "d%c/d%c=", d, i);
    snprintf(f_lab[1], sizeof f_lab[1], "%c=", i);
    snprintf(f_lab[2], sizeof f_lab[2], "%c=", d);
    static field_t ff[4];
    fform = forms[X_DE1];
    memcpy(ff, fform.f, sizeof ff);
    fform.f = ff;
    ff[0].name = f_lab[0];
    ff[0].desc = "The equation from Form a DE\n(you may change it)";
    ff[2].name = f_lab[1];
    ff[2].desc = "A starting point: the time (or\ndistance) and the amount then";
    ff[3].name = f_lab[2];
    for(int k = 0; k < MAXF; k++) { m2_free(fx[X_DE1F][k]); fx[X_DE1F][k] = NULL; }
    fx[X_DE1F][0] = m2_copy(f_rhs, NULL, 0);
    enter_form(X_DE1F);
}

/* CRITSUBJECTSFIX: SHIFT BACK, SHIFT OK in a form (undo.h): its fields and choices, and Discrete (Table)'s cells */
static void *u_snap(int *size)
{
    vpack_t w;
    memset(&w, 0, sizeof w);
    vp_u8(&w, line); vp_u8(&w, tcol);
    for(int i = 0; i < MAXF; i++) { vp_u8(&w, ch[which][i]); vp_expr(&w, fv[i]); }
    if(which == X_DTABLE) for(int i = 0; i < 2 * TMAX; i++) vp_expr(&w, tcell[i / 2][i % 2]);
    if(w.fail) { free(w.p); return NULL; }
    *size = w.n;
    return w.p;
}
static void u_put(void const *d, int size)
{
    vread_t r = { d, size, 0, false };
    int l = vr_u8(&r), tc = vr_u8(&r);
    for(int i = 0; i < MAXF; i++) { ch[which][i] = (uint8_t)vr_u8(&r); m2_free(fv[i]); fv[i] = vr_expr(&r); }
    if(which == X_DTABLE) for(int i = 0; i < 2 * TMAX; i++) { m2_free(tcell[i / 2][i % 2]); tcell[i / 2][i % 2] = vr_expr(&r); }
    if(which == X_AREA) area_rows();
    line = l; tcol = tc;
    shared_put(0);
}
static undo_grid_t const f_undo = { u_snap, u_put, 2 };

static bool run_form(int w);

/* HOMES3: TOOLS > Form a DE on a Differential Equation's Setup. True: HOME */
static bool form_a_de(void)
{
    static int last;
    static popitem_t const it[4] = { { "Proportional", NULL, 0 }, { "Tank", NULL, 0 },
        { "Forces F=ma", NULL, 0 }, { "Linked Rates", NULL, 0 } };
    int r = popup_list("Form a DE", it, 4, last, draw_setup);
    if(r < 0) return false;
    last = r;
    int w0 = which, l0 = line, o0 = off, d0 = f_dep, i0 = f_ind;
    bool home = run_form(X_FPROP + r);
    enter_form(w0);
    line = l0;
    off = o0;
    if(home) return true;
    if(want_solve) { want_solve = false; open_formed(); }
    else { f_dep = d0; f_ind = i0; }
    return false;
}

/* One form until it is left. True: HOME */
static bool run_form1(int w);
static bool run_form(int w)
{
    undo_grid_drop();
    bool home = run_form1(w);
    undo_grid_drop();
    return home;
}
static bool run_form1(int w)
{
    bool undo_due = false;
    enter_form(w);
    bool result = false;
    key_wait_release();
    while(1) {
        if(result) {
            if(family(w) >= 0 && fv[0]) { xs_carry_clear(); xs_carry_given("curve", fv[0]); carry_live = true; }      /* V200AQAMATHS: and its own goes on to the next part */
            if(result_screen()) return true;
            result = false;
            if(want_solve || pasted || xq_draw_e) return false;
        }
        if(undo_due) { undo_due = false; undo_grid_done(&f_undo); }
        draw_setup();
        dupdate();
        int k = hs_key();           /* V110SEARCH: the search row's facts first (homesearch.c) */
        if(k < 0) continue;
        if(k == K_HOME) return true;
        if(k == K_UNDO || k == K_REDO) { undo_grid(&f_undo, k); continue; }
        if(k == K_SHIFT || k == K_ALPHA) { keypad_type(&(cursor_t){ NULL, 0 }, k); continue; }
        if(k == K_BACK || k == K_PREVTAB) return false;
        if(k == K_SETTINGS) { settings_menu(draw_setup); continue; }
        if(k != K_UP && k != K_DOWN && k != K_NEXTTAB) { undo_grid_save(&f_undo); undo_due = true; }
        if(k == K_TOOLS) {
            popitem_t it[3] = { { "Input Descriptions", NULL, 0 } };
            int n = 1, topic = -1;
            if(is_de()) it[n++] = (popitem_t){ "Form a DE", NULL, 0 };
            if(which == X_DTABLE) it[n++] = (popitem_t){ "Fill From Lists", NULL, 0 };
            if(which == X_TRANSF) it[n++] = (popitem_t){ "Swap From/To", NULL, 0 };    /* UX7 */
            if(which == X_SOLVE && notes_lead(true, xq_solve_name(solve_t), &topic_due)) { topic = n; it[n++] = (popitem_t){ "Topic Notes", NULL, 0 }; }
            int r = popup_list("Tools", it, n, 0, draw_setup);
            if(r > 0 && r == topic) { topic_wanted = true; return false; }      /* (over the types, not over this: xq_solve_form) */
            if(r == 0) descriptions();
            else if(r == 1 && which == X_TRANSF) { uint8_t t = ch[which][0]; ch[which][0] = ch[which][1]; ch[which][1] = t; }
            else if(r == 1 && is_de()) { if(form_a_de()) return true; }
            else if(r == 1) fill_from_lists();
            continue;
        }
        if(which == X_DTABLE && k != K_NEXTTAB) {
            int t = table_key(k);
            if(t == 2) return true;
            if(t == 1) result = execute();
            continue;
        }
        if(k == K_UP) move_line(-1);
        else if(k == K_DOWN) move_line(1);
        else if(k == K_VARIABLE && is_vector_form()) pick_vector();
        else if(k == K_NEXTTAB) result = execute();
        else if(line == form->nf) { if(k == K_EXE || k == K_OK) result = execute(); }
        /* UX8: one EXE flow: EXE confirms what the lit field shows and moves down (the last
           field to Execute, where EXE runs); OK or RIGHT opens the field with its value */
        /* NOV1FIX2: Start as: EXE opens its list (as Casio's selection rows), a pick moves on to the value */
        /* V200UX: Accuracy has an answer already: EXE goes on to Execute, as in the Database's forms; OK opens it */
        else if(k == K_EXE && (which == X_NEWTON || which == X_FIXED || which == X_AREA || which == X_SOLVE) && form->f[line].kind == F_CHOICE && strcmp(form->f[line].name, "Accuracy:")) { if(pick_choice(line)) next_line(); }
        else if(k == K_EXE) { if(which == X_TRAP && line == 4) line = 5; next_line(); }    /* NOV2FIX1: Ordinates, then Execute */
        else if(form->f[line].kind == F_CHOICE) { if(k == K_OK || k == K_RIGHT) pick_choice(line); }
        else if(k == K_DEL || k == K_AC) { m2_free(fv[line]); fv[line] = NULL; shared_put(line); }
        else if(k == K_OK || k == K_RIGHT) { if(enter(-1)) return true; }
        else if(eq_types_something(k) || field_starts(k)) { if(enter(k)) return true; }
    }
}


bool xq_run(int k, void (*behind)(void))
{
    LATE(solve);
    static int last_c, last_n, last_d;
    if(k == 0) return run_form(X_TRIG);
    if(k == 4) return run_form(X_LINES);           /* NOV2FIX3 */
    if(k == 5) return run_form(X_AREA);            /* NOV3FIX3 */
    if(k == 1) return run_form(X_SIMULT);
    if(k == 2) {
        static popitem_t const it[2] = { { "Through 3 Points", NULL, 0 }, { "From its Equation", NULL, 0 } };
        int r = popup_list("Circle", it, 2, last_c, behind);
        if(r < 0) return false;
        last_c = r;
        return run_form(X_CIRCLE3 + r);
    }
    if(k == 6) {
        /* HOMES3 */
        static popitem_t const it[3] = { { "First Order", NULL, 0 }, { "Second Order", NULL, 0 }, { "Two Equations", NULL, 0 } };
        int r = popup_list("Differential Equation", it, 3, last_d, behind);
        if(r < 0) return false;
        last_d = r;
        return run_form(X_DE1 + r);
    }
    static popitem_t const it[4] = { { "Sign Change", NULL, 0 }, { "Newton-Raphson", NULL, 0 },
        { "Fixed-Point Iteration", NULL, 0 }, { "Trapezium Rule", NULL, 0 } };
    int r = popup_list("Numerical Methods", it, 4, last_n, behind);
    if(r < 0) return false;
    last_n = r;
    return run_form(X_SIGN + r);
}

//--- HOMES3: Distribution's extra types and Binomial / Geometric tools ---------------------

bool xq_dist(int k, void (*behind)(void))
{
    LATE(solve);
    (void)behind;
    in_dist = true;
    bool home = run_form(k ? X_CPDF : X_DTABLE);
    in_dist = false;
    return home;
}

bool xq_dist_tool(int k, double p, void (*behind)(void))
{
    LATE(solve);
    (void)behind;
    int w = k ? X_RTH : X_LEASTN, i = k ? 2 : 0;
    if(p >= 1e-4 && p <= 1) { m2_free(fx[w][i]); fx[w][i] = num_expr(p); }      /* the Setup's p */
    in_dist = true;
    bool home = run_form(w);
    in_dist = false;
    return home;
}

//--- HOMES2: Calculate's Vector and Matrix tabs, Equation's Polynomial ---------------------------

bool xq_vectors(void (*behind)(void))
{
    LATE(solve);
    static int last;
    static popitem_t const it[10] = { { "Angle Between Vectors", NULL, 0 }, { "Lines Meet?", NULL, 0 },
        { "Plane Through 3 Points", NULL, 0 }, { "Point to Line Distance", NULL, 0 }, { "Triangle From Vectors", NULL, 0 },
        { "Magnitude, Unit Vector", NULL, 0 }, { "Distance AB", NULL, 0 }, { "Divide AB in m:n", NULL, 0 },    /* WK1 */
        { "Parallel Vectors: Find k", NULL, 0 }, { "Parallelogram: 4th Corner", NULL, 0 } };
    int r = popup_list("Lines & Planes", it, 10, last, behind);
    if(r < 0) return false;
    last = r;
    return run_form(X_VANGLE + r);
}

bool xq_poly(int tool, value_t const *c, int deg, void (*behind)(void))
{
    LATE(solve);
    static int last_d, last_r;
    if(deg < 1 || deg > 8) return false;
    if(c[0].d == 0) { eq_error("Math ERROR", "The first coefficient is 0", behind); return false; }
    /* f(x) from the editor's coefficients, highest power first */
    int len = 0;
    for(int i = 0; i <= deg; i++) {
        expr_t *e = m2_new(NULL, 0, false);
        char t[80] = "0";
        if(e) { ev_show(c[i], c[i].exact ? 1 : 2, e); m2_to_ascii(e, t, sizeof t); m2_free(e); }
        int p = deg - i;
        if(p > 1) len = txt_add(given_ascii, sizeof given_ascii, len, "%s(%s)x^(%d)", i ? "+" : "", t, p);
        else if(p == 1) len = txt_add(given_ascii, sizeof given_ascii, len, "+(%s)x", t);
        else len = txt_add(given_ascii, sizeof given_ascii, len, "+(%s)", t);
    }
    m2_free(given);
    given = NULL;
    cas_reset();
    cx p = cas_parse(given_ascii);
    if(p && !cas_error) given = show(cas_expand(p));
    cas_reset();
    int w;
    if(tool == 0) {
        static popitem_t const it[3] = { { "By x-a", NULL, 0 }, { "By px+q", NULL, 0 }, { "By px" SQ "+qx+r", NULL, 0 } };
        int r = popup_list("Divide", it, 3, last_d, behind);
        if(r < 0) return false;
        w = X_DIVA + (last_d = r);
    }
    else if(tool == 1) w = X_FACTOR;
    else {
        static popitem_t const it[4] = { { "k" AL, NULL, 0 }, { AL "+k", NULL, 0 }, { "1/" AL, NULL, 0 }, { AL SQ, NULL, 0 } };
        int r = popup_list("New Roots", it, 4, last_r, behind);
        if(r < 0) return false;
        w = X_RPK + (last_r = r);
    }
    return run_form(w);
}

bool xq_matrix(bool inverse, char name, char const *cells, expr_t const *grid, void (*behind)(void))
{
    LATE(solve);
    err_behind = behind;
    static char cmd[1200];
    which = inverse ? X_MINV : X_MDET;
    form = &forms[which];
    fv = fx[which];
    given_name[0] = name;
    given_name[1] = 0;
    m2_free(given_grid);
    given_grid = grid ? m2_copy(grid, NULL, 0) : NULL;
    snprintf(cmd, sizeof cmd, "%s(%s)", inverse ? "minv" : "mdet", cells);
    a[0][0] = 0;
    key_wait_release();
    if(!run_cmd(cmd)) return false;
    return result_screen();
}

//--- HOMES4: Calculate > TOOLS: Integration Methods, Expansions, R Form, Show That ---------------

/* PFIX4: one of Calculate's TOOLS forms opened directly (SHIFT CATALOG search by topic): tool as xq_calc, item its row */
bool xq_calc_form(int tool, int item, expr_t **paste)
{
    LATE(solve);
    *paste = NULL;
    int w = tool == 2 ? X_SHOW + item : (tool == 0 ? X_ISUB : X_BINOM) + item;
    pasted = NULL;
    bool home = run_form(w);
    *paste = pasted;
    pasted = NULL;
    return home;
}

/* NOV0FIX2: one of Equation > Numerical Methods' screens opened directly (search by topic): r as in its list */
bool xq_lines_form(void)                /* NOV2FIX3: from search (closest, midpoint, y axis ...) */
{
    LATE(solve);
    pasted = NULL;
    bool home = run_form(X_LINES);
    pasted = NULL;
    return home;
}

bool xq_area_form(void)                 /* NOV3FIX3: from search (area, shaded, region, enclosed) */
{
    LATE(solve);
    pasted = NULL;
    bool home = run_form(X_AREA);
    pasted = NULL;
    return home;
}

bool xq_trig_form(void)                 /* NOV3FIX1: from search (solve, trig, interval, sin ...) */
{
    LATE(solve);
    pasted = NULL;
    bool home = run_form(X_TRIG);
    pasted = NULL;
    return home;
}

/* V1SOLVE: Solve a Question. Its type picked by the question's words (catalog_solve_pick), then its setup;
   BACK from the setup goes back to the types. A new type starts with its fields empty. True: HOME */
#ifdef M2_HOST
/* V200CRASH: how many options field i of type t has (0: it is typed; -1: no such field), for the simulator's --solve */
int xq_solve_options(int t, int i)
{
    if(t < 0 || t >= XS_N || i >= sform(t)->nf || sform(t)->f[i].kind == F_HEAD) return -1;
    int n = 1;
    if(sform(t)->f[i].kind != F_CHOICE) return 0;
    for(char const *p = sform(t)->f[i].tag; p && *p; p++) n += *p == '|';
    return n;
}
#endif
static bool solve_form(int t)
{
    if(t == XS_DISCR) return dm_run();
    if(t != solve_t) {
        for(int k = 0; k < MAXF; k++) { m2_free(fx[X_SOLVE][k]); fx[X_SOLVE][k] = NULL; }
        memset(ch[X_SOLVE], 0, sizeof ch[X_SOLVE]);
        memset(carried, 0, sizeof carried);
        solve_t = t;
        /* V110EDEXCEL: that board's papers want inexact Statistics and Mechanics answers to 3 s.f. */
        for(int k = 0; board()->edx && t >= XS_BTEST && k < sform(t)->nf; k++)
            if(!strcmp(sform(t)->f[k].name, "Accuracy:")) ch[X_SOLVE][k] = 1;
        /* V1SOLVE2: a part that is another type: what the last solution gave, in the fields that are the same
           thing (shown in blue until changed) */
        for(int k = 0; carry_live && k < sform(t)->nf; k++) {
            field_t const *f = &sform(t)->f[k];
            if(f->kind == F_CHOICE || f->kind == F_HEAD) continue;
            char const *key = xs_carry_key(t, f->name);
            expr_t const *v = xs_carry_find(key);
            if(!v) continue;
            fx[X_SOLVE][k] = m2_copy(v, NULL, 0);
            carried[k] = fx[X_SOLVE][k];
            if(t == XS_AREA && !strcmp(key, "line")) ch[X_SOLVE][1] = 1;      /* Line: y= */
        }
    }
    pasted = NULL;
    bool home = run_form(X_SOLVE);
    m2_free(pasted);
    pasted = NULL;
    return home;
}
static bool solve_seen;     /* a type was opened since the start: before that Question is on its first topic */
/* V200SUBJ: the board of its subject answers while it is open (board.h) */
bool xq_solve_form(int t)
{
    if(t < 0 || t >= XS_N) return false;
    solve_seen = true;
    /* (Further Maths is a part of its own: read here, before its form is drawn, not when EXE is pressed) */
    if(XS_FURTHER(t) && t != XS_FDRV && t != XS_DISCR && !PART_READY(furth, NULL)) return false;
    /* V210NOTES: TOOLS > Topic Notes: this form is left with what is typed in it, and opened again after the note, whose links may open others */
    while(1) {
        topic_wanted = false;
        int was = subject_use(xs_subject(t));
        bool home = solve_form(t);
        subject_use(was);
        if(!topic_wanted || home) return home;
        topic_wanted = false;
        if(notes_open(topic_due.src - NS_TOPIC, topic_due.id, topic_due.line)) return true;
    }
}

static int first_lit = -1;
static bool lit_open;       /* ... and the types open at it (its topic's list), not at the topics */
bool xq_solve(void (*behind)(void))
{
    LATE(solve);
    bool home = false, inside = lit_open;
    lit_open = false;
    while(1) {
        /* the types as a full screen, Equation's Type style (question.c); BACK from a setup comes back to it */
        int t = question_pick(first_lit >= 0 ? first_lit : solve_seen ? solve_t : -1, inside);
        first_lit = -1;
        if(t == -2) { home = true; break; }
        if(t == -3) { calc_search(behind); home = true; break; }     /* V110MATHS1: what HOME's search opens */
        if(t < 0) break;
        inside = true;                      /* BACK from its setup: in its topic */
        if(xq_solve_form(t)) { home = true; break; }
    }
    carry_live = xs_carry_curve();          /* V1SOLVE2: what a solution carries ends with the visit (V200AQAMATHS: but the curve) */
    return home;
}

/* V200SUBJ: the topics with t's lit: a subject found by its name (subject.c) */
bool xq_solve_from(int t, void (*behind)(void))
{
    first_lit = t;
    return xq_solve(behind);
}

/* V1SOLVE2: one type, from HOME's search (PULLEY); BACK from its setup goes to the types, as Solve a Question */
bool xq_solve_at(int t, void (*behind)(void))
{
    LATE(solve);
    if(t < 0 || t >= XS_N) return false;
    if(xq_solve_form(t)) { carry_live = xs_carry_curve(); return true; }
    lit_open = true;
    return xq_solve_from(t, behind);
}

/* V110SEARCH: a type's setup alone (HOME's search: BACK is its results, not the types) */
bool xq_solve_only(int t)
{
    LATE(solve);
    if(t < 0 || t >= XS_N) return false;
    if(xq_solve_form(t)) { carry_live = xs_carry_curve(); return true; }
    return false;
}

bool xq_num_form(int r)
{
    LATE(solve);
    pasted = NULL;
    bool home = run_form(X_SIGN + r);
    pasted = NULL;
    return home;
}

bool xq_calc(int tool, expr_t **paste, void (*behind)(void))
{
    LATE(solve);
    static int last[4];
    static popitem_t const im[5] = { { "By Substitution", NULL, 0 }, { "By Parts", NULL, 0 }, { "Match a Form", NULL, 0 },
        { "Mean Value", NULL, 0 }, { "RMS Value", NULL, 0 } };
    /* NOV1FIX2: no One Term: Binomial's Term in x^k does it */
    static popitem_t const ex[4] = { { "Binomial", NULL, 0 }, { "Maclaurin", NULL, 0 },
        { "Small Angles", NULL, 0 }, { "From Known Results", NULL, 0 } };
    static popitem_t const sh[2] = { { "Show That", NULL, 0 }, { "Identity Check", NULL, 0 } };
    *paste = NULL;
    int w = X_RFORM;
    if(tool != 2) {
        popitem_t const *it = tool == 0 ? im : tool == 1 ? ex : sh;
        int r = popup_list(tool == 0 ? "Integration Methods" : tool == 1 ? "Expansions" : "Show That", it,
                           tool == 0 ? 5 : tool == 1 ? 4 : 2, last[tool], behind);
        if(r < 0) return false;
        last[tool] = r;
        w = (tool == 0 ? X_ISUB : tool == 1 ? X_BINOM : X_SHOW) + r + (tool == 1 && r > 0);    /* (One Term's place) */
    }
    pasted = NULL;
    bool home = run_form(w);
    *paste = pasted;
    pasted = NULL;
    return home;
}


//--- HOMES4: Complex Series, Recursion, Statistics, Graph&Table -------------------------------------

bool xq_home;

bool xq_cplx(expr_t **paste, void (*behind)(void))
{
    LATE(solve);
    static int last;
    static popitem_t const it[2] = { { "Geometric", NULL, 0 }, { "With nCr", NULL, 0 } };
    *paste = NULL;
    int r = popup_list("Complex Series", it, 2, last, behind);
    if(r < 0) return false;
    last = r;
    pasted = NULL;
    bool home = run_form(X_CIS + r);
    *paste = pasted;
    pasted = NULL;
    return home;
}

bool xq_recur(int k, void (*behind)(void))
{
    LATE(solve);
    (void)behind;
    return run_form(k ? X_INDUCT : X_SUMS);
}

bool xq_linmodel(void (*behind)(void))
{
    LATE(solve);
    (void)behind;
    return run_form(X_LINMOD);
}

/* the graphs as a choice field's options (y= rows with something typed) */
static int graph_options(int f)
{
    int n = 0, len = 0, at = 0;
    ttag[0] = 0;
    for(int i = 0; i < gt_nfn && n < 20; i++) {
        if(gt_fn[i].type != GT_Y || m2_empty(gt_fn[i].e)) continue;
        char t[40];
        m2_to_linear(gt_fn[i].e, t, sizeof t);
        if(strlen(t) > 28) memcpy(t + 26, "...", 4);
        len = txt_add(ttag, sizeof ttag, len, "%sy%d=%s", n ? "|" : "", i + 1, t);
        if(i == f) at = n;
        tmap[n++] = i;
    }
    return n ? at : -1;
}

bool xq_gt(int tool, int f, void (*behind)(void))
{
    LATE(solve);
    (void)behind;
    int w = X_TRANSF + tool;
    if(tool <= 1 || w == X_INVERSE || w == X_COMPOSE) {
        int at = graph_options(f);
        if(at < 0) { eq_error("No Graph", "Type a y= function first", behind); return false; }
        static field_t tf[MAXF];
        tform = forms[w];
        memcpy(tf, tform.f, sizeof(field_t) * tform.nf);
        tform.f = tf;
        if(lang_cur && w == X_RANGE) tform.title = "Range of f";        /* V200LANGTEXT: the OS's word for "Range" is an interval's */
        for(int i = 0; i < (w == X_TRANSF || w == X_COMPOSE ? 2 : 1); i++) tf[i].tag = ttag;
        int n = choice_count(&tform.f[0]);
        ch[w][0] = at;
        if(w == X_COMPOSE) { ch[w][0] = n > 1 ? 1 : 0; ch[w][1] = 0; }     /* PFIX2: gf = y2 of y1, as "gf" is written */
        if(!tool) {
            /* UX7: From is the first graph that is not the cursor row (y1), To the cursor row (the new graph) */
            ch[w][0] = n > 1 && at == 0 ? 1 : 0;
            ch[w][1] = at;
        }
    }
    else {
        /* x and y from the Param row, each time */
        for(int i = 0; i < 2; i++) {
            expr_t const *e = i ? gt_fn[f].e2 : gt_fn[f].e;
            m2_free(fx[w][i]);
            fx[w][i] = e && !m2_empty(e) ? m2_copy(e, NULL, 0) : NULL;
        }
    }
    return run_form(w);
}


#ifdef SIM_WRAP_TEXT
/* V200LANGTEXT: every form's title, labels and choices that do not fit in the language, whatever a screen test opens
   (tests/v200langtexttest.py; SIM_FITALL=1): "FIT what px|English|as drawn" */
static void fit_say(char const *what, int over, char const *en)
{
    if(over <= 0) return;
    fprintf(stderr, "FIT %s %d|", what, over);
    for(int k = 0; k < 2; k++) {
        for(unsigned char const *p = (unsigned char const *)(k ? TR(en) : en); *p; p++) fprintf(stderr, *p >= 0x20 && *p < 0x7f && *p != '\\' && *p != '|' ? "%c" : "\\x%02x", *p);
        fputc(k ? '\n' : '|', stderr);
    }
}
static int wide(osfont_t f, char const *en, bool tr) { return tr ? os_text_width(f, f == OSF_MATH ? lang_fit(en, f, 270) : en) : os_text_raw_width(f, en); }
void xq_fit_all(void)
{
    for(int w = 0; w < X_COUNT; w++) for(int t = 0; t < (w == X_SOLVE ? XS_N : 1); t++) {
        which = w; solve_t = t;
        form = w == X_SOLVE ? sform(t) : &forms[w];
        if(!form || !form->title || !form->f) continue;
        fit_say("title", wide(OSF_MATH, form->title, true) - 382, form->title);
        for(int i = 0; i < form->nf; i++) {
            field_t const *f = &form->f[i];
            if(!f->name) continue;
            if(f->kind == F_HEAD) { fit_say("head", wide(OSF_MENU, f->name, true) - 372, f->name); continue; }
            char const *n = fname(f);
            int le = wide(OSF_MATH, n, false), lt = wide(OSF_MATH, n, true);
            if(f->kind != F_CHOICE || !f->tag) { fit_say("label", lt > le ? lt - 288 : 0, n); continue; }
            for(int k = 0; k < choice_count(f); k++) {
                char c[60];
                choice_text(f, k, c, sizeof c);
                int e = 24 + le + wide(OSF_MENU, c, false), l = 24 + lt + wide(OSF_MENU, c, true), max = e > 360 ? e : 360;
                if(l > max) { fit_say("choice", l - max, c); fit_say("of", lt, n); }
            }
        }
    }
}
#endif
