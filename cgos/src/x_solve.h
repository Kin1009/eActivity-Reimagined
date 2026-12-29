/* CG100+ (V1SOLVE): Solve a Question. A question type picked by the question's own words (Calculate >
   TOOLS > Solve a Question, or the search), its givens typed in a setup form (x_eqx.c, sforms[]), and
   the whole worked solution: part by part, (a), (b), (c) in mark-scheme order, each part able to use
   the one before it. No new maths: each part is one of CG100+'s own tools (cas_line's commands, the
   Formula Solver's engine, distmath), and so giac behind them in a giac build. */
#ifndef X_SOLVE_H
#define X_SOLVE_H

#include "math2d.h"
#include "cas.h"
#include <stdbool.h>
#include <stdint.h>

/* the question types, in the order of the list (catalog.c's SC_SOLVE rows and x_eqx.c's sforms[]) */
/* V1SOLVE2: the new types after each group's first ones (pure, statistics, mechanics) */
enum { XS_STAT, XS_TANGENT, XS_AREA, XS_TRIG, XS_PFRAC, XS_BINOM, XS_COEF, XS_PARTS, XS_SUBST, XS_ROOT, XS_VECT,
       XS_IMPLICIT, XS_PARAM, XS_RFORM, XS_TRIANGLE, XS_SECTOR, XS_DE, XS_RATES, XS_MODEL,
       XS_OPT, XS_CIRCLE, XS_CHORD, XS_PERR, XS_SEQ,         /* V110MATHS1 */
       XS_BTEST, XS_NTEST, XS_COND, XS_NORMAL, XS_BDIST, XS_CORR,
       XS_SUVAT, XS_SLOPE, XS_MOMENTS, XS_PROJ, XS_VARACC, XS_FMA, XS_CONNECT,
       XS_VTGRAPH, XS_FUNC, XS_DISC, XS_PROOF, XS_INTGIVEN, XS_ASSUME, XS_FACTOR, XS_VMOVE, XS_STRINGS, XS_LOGS, XS_SHAPE, XS_TRANS,     /* V110MATHS2 */
       XS_P3TABLE, XS_P3PICK, XS_P3VENN, XS_P3DATA, XS_P3MODEL, XS_P3LDS,    /* V110MATHS3 (x_paper3.h) */
       /* V110FMPURE: Further Maths, after every A-level type (x_further.h, x_further2.h) */
       XS_FZ, XS_FZEQ, XS_FPGON, XS_FLOCI, XS_FMAT, XS_FPLANES, XS_FVEC, XS_FCROSS, XS_FPOLAR, XS_FINDDIV, XS_FINDSUM, XS_FINDMAT, XS_FINDSEQ, XS_FINDDER,
       XS_FSUM, XS_FCIS, XS_FMAC, XS_FROOTS, XS_FDE, XS_FSYS, XS_FINT, XS_FDM, XS_FHYP,
       /* V200AQAFM: what AQA's 7367 has and MEI hasn't (x_aqafm.h, x_aqafm2.h) */
       XS_FEIG, XS_FDET, XS_FTRM, XS_FLIM, XS_FINEQ, XS_FRAT, XS_FCON, XS_FARC, XS_FRED, XS_FSIMP, XS_FEUL, XS_FOSC, XS_FHFN,
       /* V200FMOPTS: the Further Maths options of every board (x_fmopts.h) */
       XS_FREC, XS_FSURF, XS_FGRP, XS_FBIN, XS_FHCF, XS_FMOD, XS_FPOW, XS_FBASE, XS_FDIV, XS_FCNT, XS_FTAY, XS_FDSR, XS_FLBN, XS_FTAN, XS_FDSB, XS_FCH, XS_FWPL, XS_FDIR, XS_FCNB,
       XS_NITR, XS_NSEQ, XS_NQUA, XS_NDIF, XS_NPOL, XS_NERR,       /* Numerical Methods (x_fnum.h) */
       /* V110FMSTATS: Further Maths statistics (x_fstats.h) */
       XS_FCI, XS_FMEAN, XS_FCHI, XS_FGOF, XS_FREG, XS_FRSS, XS_FEST, XS_FSPEAR, XS_FLIN, XS_FUNIF, XS_FPDF, XS_FDRV, XS_FPOIS, XS_FGEO, XS_FGROUP, XS_FSIM, XS_FPTEST, XS_FEXPO, XS_SPGF, XS_SVAR, XS_STWO, XS_SRANK, XS_SESTM, XS_FSAY,
       /* V110FMMECH: Further Maths mechanics (x_fmech.h, x_fmech2.h) */
       XS_MDIM, XS_MCOL, XS_MOBL, XS_MWALL, XS_MSUC, XS_MIMP, XS_MPOW, XS_MWE, XS_MBLK, XS_MHC, XS_MVC, XS_MCOMP, XS_MCOMC, XS_MTOP, XS_MPT, XS_MCPL, XS_MROD, XS_MIPL, XS_MTRJ,
       XS_MSPR, XS_MSHM, XS_MVEC, XS_MVF, XS_MPEG, XS_MAIR, XS_MSAY,
       XS_DISCR,        /* V200DISC: not a form: Discrete's own topics (dm_run) */
       /* V110EDEXCEL: only Edexcel's specification asks these: listed and found with that board only (xs_shown) */
       XS_NAPPROX, XS_LADDER, XS_STAGES, XS_VLINE,
       /* its statistics (x_solve_stats.h, x_eqx_stats.h) */
       XS_VENN, XS_TABLE, XS_BOTH, XS_PROFIT, XS_JOINT, XS_HIST, XS_HCURVE,
       /* EDXALG: x_alg.c's, in its own order (XA_IMAGE first); E: V110MATHS2 has its own XS_FUNC, XS_LOGS, XS_PROOF */
       XS_IMAGE, XS_EFUNC, XS_FIT, XS_CROSS, XS_TERMS, XS_RECUR, XS_ELOGS, XS_EPROOF,
       /* EDXCALC: x_ecalc.inc */
       XS_WAVE, XS_N };
#define XS_FURTHER(t) ((t) >= XS_FZ && (t) <= XS_DISCR)
int xs_subject(int t);  /* SJ_MATHS or SJ_FURTHER (subject.h) */
bool xs_taken(int t);   /* somebody studies it: its subject is taken, and its board asks it. The others are found as other subjects' */
int xs_shown(void);     /* how many of them the exam board has */
int xs_kept(int t);     /* the type that does t's job with this exam board: t itself, or Edexcel's own */
bool xs_hidden(int t);  /* one below xs_shown() that it has not */
struct board const *xs_board(int t);    /* the board of type t's subject */

/* where a solution goes (x_eqx.c's Result tab) */
typedef struct {
    void (*value)(char const *lab, cx v);           /* an answer row: its label and value (exact, and its decimal) */
    void (*shown)(char const *lab, expr_t *e);     /* lab NULL: e is a text row (no decimal) */      /* an answer row as shown (e is taken; NULL: lab alone, a line of text) */
    void (*line)(expr_t *e, bool blue);             /* a Working row (taken); blue: a part's heading */
} xs_sink_t;

/* type t from its fields: a[i] field i as the commands read it ("" when empty), ch[i] a choice's option.
   true: the solution went to s. false: *why says why (a Casio error title in *title), *field the field
   to light (-1: none) */
extern uint32_t xs_read;                 /* bit i: field i's value went into the answers (a mechanics form names the others above them) */
bool xs_solve(int t, char const (*a)[200], uint8_t const *ch, xs_sink_t const *s,
              char const **title, char const **why, int *field);

/* V1SOLVE2: the form's Accuracy: row (0: all digits, 1-3: 3-5 significant figures, 4-8: 1-5 decimal places,
   9: 2 significant figures),
   set by the caller before xs_solve */
extern int xs_acc;
void xsi_fmt_acc(double v, char *out, int size);            /* fmt_acc: to the form's Accuracy: */

/* V1SOLVE2: parts that are another type. After a solution, what the next type may take: the givens and the
   answers by what they are ("a=" an acceleration, "curve" the curve's equation, "line" a tangent found), as
   shown. xs_carry_key: the key field i of type t takes (NULL: none); xs_carry_find: its value (NULL: none) */
char const *xs_carry_key(int t, char const *name);
struct expr const *xs_carry_find(char const *key);
void xs_carry_given(char const *key, struct expr const *e);     /* a given, unless an answer has that key */
void xs_carry_clear(void);
bool xs_carry_curve(void);

/* V1SOLVE2: a differential equation's Rate: options (x_solve.c's de_dep[], de_ind[] in this order) */
#define XS_DE_RATES "dy/dx|dy/dt|dx/dt|dh/dt|dP/dt|dV/dt|dN/dt|dA/dt|dm/dt|dr/dt|dt/dx|d\xe6\x47/dt"

/* EDXCALC: this type is worked in radians whatever the setting (Edexcel's calculus); xs_was_deg: the setting was not */
bool xs_radians(int t);
extern bool xs_was_deg;

/* V1SOLVE2: field i's name where it depends on a choice (a differential equation's letters); NULL: its own */
char const *xs_field_name(int t, int i, uint8_t const *ch);
char const *xs_field_tag(int t, int i, uint8_t const *ch);      /* V110MATHS2: the same for its empty box */

#endif
