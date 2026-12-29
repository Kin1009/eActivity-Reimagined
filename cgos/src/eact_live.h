/* EACT3: what a strip's app shows on its card in an eActivity page (eact.c): its graph, chart or table as it is
   now, without the app being opened. Each app has one function, called between vars_strip_begin and vars_strip_end:
   it reads the strip's own record, draws in VRAM with the app's own drawing (rows y0 .. y0 + h - 1 are the
   picture, eact.c copies them) or fills in a table, and leaves the app to read its own record again. */
#ifndef EACT_LIVE_H
#define EACT_LIVE_H
#include "math2d.h"
#include <stdbool.h>
#include <stdint.h>

enum { LIVE_NONE, LIVE_PICTURE, LIVE_TABLE };
/* what a card is asked for (a strip chunk's flags, docs/g4e.md) */
enum { LV_AUTO, LV_PICTURE, LV_TABLE, LV_SMALL, LV_COUNT };
#define LIVE_H    108           /* a picture's rows */
#define LIVE_PTS  130           /* places LEFT and RIGHT go to on a picture */
#define LIVE_ROWS 60
#define LIVE_COLS 4
typedef struct {
    uint8_t kind, ncol;
    int16_t y0, h;              /* the picture's rows (frame) */
    int16_t n, first;           /* places or rows; the place shown first */
    int16_t more;               /* rows the table has after these */
    uint16_t colour;            /* the formula's */
    char name[24];              /* the formula's left side: "y1=" */
    expr_t *e, *res;            /* the formula (a copy, the card's), or NULL; Calculate: and its answer */
    char text[48];              /* or a line of text under the title */
    char why[48];               /* nothing to show: why, and what to do */
    char xn[12], yn[12];        /* what a place's two numbers are: "x=", "y=" */
    char const *const *label;   /* ... or its name in place of x */
    char unit;                  /* after the second one: '%' or 0 */
    int16_t px[LIVE_PTS], py[LIVE_PTS];     /* a place (frame) */
    double x[LIVE_PTS], y[LIVE_PTS];
    char head[LIVE_COLS][12];
    uint16_t ccol[LIVE_COLS];
    char cell[LIVE_ROWS][LIVE_COLS][12];
} livecard_t;

/* (l all 0 but first: true when there is something to show) */
bool gt_live(livecard_t *l, int view);          /* gt_func.c: the window in gt_xmin .. gt_ymax is the strip's */
void gt_live_fit(void);                     /* ... a window that shows the graphs (a strip that has none yet) */
void gt_live_put(expr_t const *e);           /* ... the first graph's formula (a new y1= when there is none) */
bool stat_live(livecard_t *l, int view);        /* stat.c */
void stat_live_type(int kind);              /* ... the chart picked on the page: an index of stat_live_names, into the record */
int stat_live_now(void);                    /* ... the one it has (-1: another) */
extern char const *const stat_live_names[];
#define STAT_LIVE_KINDS 9
bool dist_live(livecard_t *l, int view);        /* dist.c */
bool recur_live(livecard_t *l, int view);       /* recur.c */
bool calc_live(livecard_t *l, int view);        /* calc.c */
#endif
