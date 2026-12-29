/* CG100+: GCSE Maths on HOME (AQA 8300, Edexcel 1MA1, Higher; both boards): the questions that no tool of the
   A-level side does, in GCSE's words and by GCSE's methods. The engine is the sciences' (sci.h). A subject in four files, one
   for each area; a file with no group yet lists nothing. */
#include <stdarg.h>
#include "cas.h"
#include "math2d.h"
enum { AL_X = S_X };         /* (x among the letters; sci.h has S_X for the times sign) */
#include "sci.h"
#include "osfont.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Code that deflates better, for a pack that holds code too: instructions left in their order and registers used again make the
   same bytes return (the code 0.3 % longer, deflated 13 % shorter). no-tree-fre: 0.2 % shorter */
#pragma GCC optimize ("no-schedule-insns2", "no-rename-registers", "no-tree-fre")

/* isnan and fabs stand in hundreds of places here, and each was a call: these look at the sign and the exponent (3.4 KB less) */
typedef union { double d; uint32_t w[2]; } dbl_t;
enum { HIGH = __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ };
static __attribute__((always_inline)) inline bool no_value(double v) { dbl_t u = { v }; return u.w[HIGH] << 1 > 0xffe00000u; }
static __attribute__((always_inline)) inline double size_of(double v) { dbl_t u = { v }; u.w[HIGH] = u.w[HIGH] << 1 >> 1; return u.d; }
#undef isnan
#undef fabs
#define isnan(v) no_value(v)
#define fabs(v) size_of(v)

#include "sci_gcse_num.inc"
#include "sci_gcse_alg.inc"
#include "sci_gcse_geo.inc"
#include "sci_gcse_stat.inc"

static sci_group_t const groups[] = { GCSE_NUM GCSE_ALG GCSE_GEO GCSE_STAT };
sci_subject_t const sci_gcse = { "GCSE Maths", groups, sizeof groups / sizeof *groups };
SCI_KEEP(sci_gcse);
