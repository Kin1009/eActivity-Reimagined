/* CG100+: Further Maths' question types, a part of its own (CGFURTH.CGP): whoever doesn't take it neither installs it nor waits
   for it when Solve a Question is opened. The forms are with all the others (x_eqx.c), the helpers are x_solve.c's (x_fbase.h).
   What a type leaves behind (the reason it can't be done) is copied by x_solve.c: this part may be closed after. */
#include "lang.h"
#include "x_fbase.h"
#include "x_alg.h"
#include "x_formula.h"
#include "coldstr.h"
#include "board.h"
#include "eval.h"
#include "letters.h"
#include "distmath.h"
#include "binomtest.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shortcall.h"

#include "x_further.h"              /* V110FMPURE */
#include "x_further2.h"
#include "x_fstats.h"               /* V110FMSTATS */
#include "x_fmech.h"                /* V110FMMECH */
#include "x_fmopts4.h"              /* V200FMOPTS */
#include "x_fmech3.h"
#include "x_fmech2.h"

bool xs_further(int t, A, uint8_t const *ch)
{
    LATE(furth);
    return t >= XS_FCI && t <= XS_FSAY ? t_fstats_ready(t, a, ch) : t >= XS_MDIM && t <= XS_MSAY ? t_fmech(t, a, ch) : t_further(t, a, ch);
}
