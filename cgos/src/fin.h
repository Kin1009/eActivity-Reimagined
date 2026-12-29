/* CG100+ (V110FIN): Financial, what its files share: finmath.c the formulas (Casio's fx-CG100 manual,
   checked against OS 02.20's answers), fin.c the app, fin_art.c the Bond memorandum's picture. */
#ifndef CG_FIN_H
#define CG_FIN_H
#include <stdint.h>
#include <stdbool.h>

/* the nine modes, in the OS's order */
enum { FM_SI, FM_CMPD, FM_CASH, FM_AMT, FM_CNVT, FM_COST, FM_DAYS, FM_DEPR, FM_BOND, FM_MODES };

/* one memory for each letter, shared by the modes (measured) */
enum { FV_n, FV_I, FV_PV, FV_PMT, FV_FV, FV_PY, FV_CY, FV_SI, FV_NPV, FV_IRR, FV_PBP, FV_NFV, FV_PM1, FV_PM2, FV_BAL, FV_INT, FV_PRN,
       FV_SINT, FV_SPRN, FV_EFF, FV_APR, FV_CST, FV_SEL, FV_MRG, FV_D, FV_DD, FV_J, FV_Y1, FV_FP, FV_SYD, FV_DB, FV_SL1, FV_SLJ, FV_SLK,
       FV_RDV, FV_CPN, FV_PRC, FV_YLD, FV_BINT, FV_BCST, FV_COUNT };
extern double fin_v[FV_COUNT];

typedef struct { int16_t y; uint8_t m, d; } fdate_t;
enum { FD_D1, FD_D2, FD_AFTER, FD_BEFORE, FD_B1, FD_B2, FD_COUNT };      /* Days' two and its answers, Bond's two */
extern fdate_t fin_d[FD_COUNT];

/* Settings: Payment Point, Number of Days/Year, Interest Paid */
extern bool fin_begin, fin_360, fin_semi;

/* also refuse what only the OS's method can't do (without CG100+'s extras) */
extern bool fin_strict;

/* Cash Flow's amounts */
extern double const *fin_cf;
extern int fin_ncf;

enum { FE_OK, FE_SETTING, FE_DOMAIN, FE_INTEGER, FE_NODATA, FE_MATHS, FE_ITER, FE_ORDER };
int fin_solve(int mode, int item);      /* works out Solve for's item of mode; FE_ */

/* Amortization: after payment k, and payment k's two parts */
double fin_balance(int k);
void fin_payment(int k, double *in, double *pr);

/* Depreciation: rows of the table (0: none), year j's charge and what remains (kind 0 SL, 1 FP, 2 SYD, 3 DB) */
int fin_dep_rows(void);
bool fin_dep(int kind, int j, double *charge, double *rdv);

/* fin_work.c: TOOLS > Show Working: is there any for what was worked out just now; show it, what being the question */
bool fin_can_work(int mode, int item);
void fin_work(char const *title, char const *what, int mode, int item);

/* dates */
double fin_round(double v, int places);  /* halves away from 0, as money is rounded by hand */
int32_t fin_day(fdate_t d);             /* days from 1 March 0000 */
fdate_t fin_date(int32_t day);
bool fin_date_ok(int y, int m, int d);

/* Bond: the memorandum's five numbers; FE_ */
typedef struct { int32_t prd, a, b, d; int n; } fbond_t;
int fin_bond(fbond_t *o);
fdate_t fin_coupon(int k);              /* the k-th payment day back from d2 (0: d2) */
#endif
