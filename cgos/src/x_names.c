/* V200CORE: what the menus and searches show of Question's solver while its part is closed or not installed (parts.h): the questions' names,
   the names and pictures of the types it adds to Equation and Distribution. Nothing here opens it. */
#include "os.h"
#include "x_eqx.h"
#include "x_solve.h"
#include "board.h"
#include "subject.h"
#include "parts.h"
#include "cs.h"
#include <gint/display.h>
#include <string.h>

/* With no part there are no questions: no list, no search has them */
int xs_shown(void) { return !PART_THERE(solve) ? 0 : maths_board()->edx ? XS_N : XS_NAPPROX; }
/* one tool for each job: where Edexcel's own does more of what 9MA0 asks, AQA's is not in its lists (a domain with <, the
   composite's value and range; two curves that meet, sets of values; AB, BC and AD with their lengths and the perimeter) */
int xs_kept(int t)
{
    return !maths_board()->edx ? t : t == XS_FUNC ? XS_EFUNC : t == XS_DISC ? XS_CROSS : t == XS_SHAPE ? XS_VECT : t;
}
bool xs_hidden(int t)
{
    if(!xs_shown() || xs_kept(t) != t || (t == XS_P3LDS && maths_board()->edx)) return true;     /* (the cars are AQA's large data set: Edexcel's is in Database) */
    return t == XS_DISCR ? !dm_there() : XS_FURTHER(t) && t != XS_FDRV && !PART_THERE(furth);
}

/* V200SUBJ: whose question type t is. The Further options that not every board has, and who asks them (REPORT-v200fmopts.md, section 2;
   AQA's groups and binary operations are in its Discrete option). A type that is not here is everybody's */
/* (a discrete random variable's E(X) and Var(X) with letters: Further Maths' with AQA, in the A-level with Edexcel, 9MA0) */
static bool in_maths(int t) { return !XS_FURTHER(t) || (t == XS_FDRV && subject_taken(SJ_MATHS) && subject_board(SJ_MATHS) == BD_EDEXCEL); }
int xs_subject(int t) { return in_maths(t) ? SJ_MATHS : SJ_FURTHER; }
static struct { uint8_t t, boards; } const options[] = {
#define A_ (1 << BD_AQA)
#define E_ (1 << BD_EDEXCEL)
#define O_ (1 << BD_OCR)
#define M_ (1 << BD_MEI)
    { XS_FREC, E_ | O_ | M_ }, { XS_FSURF, O_ | M_ }, { XS_FGRP, A_ | E_ | O_ | M_ }, { XS_FBIN, A_ | E_ | O_ | M_ }, { XS_FHCF, E_ | O_ | M_ },
    { XS_FMOD, A_ | E_ | O_ | M_ }, { XS_FPOW, E_ | O_ | M_ }, { XS_FBASE, E_ | O_ | M_ }, { XS_FDIV, E_ | O_ | M_ }, { XS_FCNT, E_ }, { XS_FTAY, E_ },
    { XS_FDSR, E_ }, { XS_FLBN, E_ }, { XS_FTAN, E_ }, { XS_FDSB, E_ }, { XS_FCH, E_ | M_ }, { XS_FWPL, E_ }, { XS_FDIR, E_ | O_ }, { XS_FCNB, E_ },
    { XS_NITR, M_ }, { XS_NSEQ, M_ }, { XS_NQUA, M_ }, { XS_NDIF, M_ }, { XS_NPOL, M_ }, { XS_NERR, M_ },
    { XS_SPGF, E_ }, { XS_SVAR, E_ }, { XS_STWO, E_ }, { XS_SRANK, O_ }, { XS_SESTM, E_ | O_ },
};
bool xs_taken(int t)
{
    if(in_maths(t)) return subject_maths() || (t == XS_VTGRAPH && board_gcse());      /* (GCSE's speed-time graphs are that form) */
    if(!subject_taken(SJ_FURTHER)) return false;
    int b = subject_board(SJ_FURTHER);
    for(unsigned i = 0; b != BD_ALL && i < sizeof options / sizeof *options; i++) if(options[i].t == t) return options[i].boards >> b & 1;
    return true;
}
board_t const *xs_board(int t) { return in_maths(t) ? maths_board() : further_board(); }

/* k: 0 the name in the lists, 1 the shorter one over its form. (Edexcel's own, if it has one: as x_eqx.c's sform()) */
static char const *solve_text(int t, int k)
{
    part_kept_t const *e = PART_KEPT(eforms);
    if(t < 0 || t >= XS_N) return "";
    if(t == XS_VTGRAPH && board_gcse()) return PART_KEPT(gform)->text[k];
    return (xs_board(t)->edx && t < e->n && *e->text[2 * t] ? e : PART_KEPT(sforms))->text[2 * t + k];
}
char const *xq_solve_name(int t) { return solve_text(t, 0); }
char const *xq_solve_title(int t) { return solve_text(t, 1); }

static char const *const type_name[XQ_NTYPES] = { "Trig Solve", "Simultaneous (Curves)", "Circle", "Numerical Methods",
    "Lines and Points", "Area", "Differential Equation" };     /* NOV3FIX3: Area */     /* NOV2FIX3: Lines and Points before DE (DE stays last: UP from Simultaneous) */
char const *xq_type_name(int k) { return type_name[k]; }

/* their pictures (tools/mklogos.py) */
#include "logos.h"
void xq_type_icon(int k, int x, int y, bool lit) { logo_draw(LOGO_E + k, FR_X + x, FR_Y + y, lit); }

char const *xq_dist_name(int k) { return k ? "Continuous pdf" : "Discrete (Table)"; }
void xq_dist_icon(int k, int x, int y, bool lit) { logo_draw(LOGO_D + k, FR_X + x, FR_Y + y, lit); }
