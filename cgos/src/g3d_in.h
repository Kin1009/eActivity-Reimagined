/* CG100+ (V200G3D): 3D Graph's points, what g3d_points.c gives and g3d_draw.c draws. Only these two files use it; the app's
   side is g3d.h.

   From a row to the picture, one way for every kind of graph:
     1. g3d_points.c   the row -> a patch: points on a grid, in whole numbers, the box -ONE..ONE on each axis. A template from
                       its own formula, an expression through ev_grid (eval.h). In stages, each a finer picture:
                       G3_ROUGH the corners of the mesh, G3_POINTS every point, G3_EDGES the rim where an expression stops
     2. g3d_draw.c     the points -> places on the screen, in sixteenths of a pixel, cut at the box
     3.                cells, lines -> pixels, one of two ways through the same functions:
                       quick  the cells from the farthest to the nearest, each painted over the last (while it is turned)
                       full   a band of rows at a time, every pixel's pieces sorted by depth
     4. g3d_graph.c    the picture -> the screen: the numbers and letters, the tool's words, and while no key comes: the
                       stages that are left, then the full picture */
#ifndef CG_G3D_IN_H
#define CG_G3D_IN_H
#include "g3d.h"

#define ONE 65536                       /* the box is -ONE..ONE on each axis */
#define BAD 64                          /* no value there (or not yet) */
typedef struct { int32_t c[3]; } p3_t;
typedef struct { int16_t x, y, w; uint16_t code; } s3_t;        /* a sixteenth of a pixel; depth: nearer is more */

enum { P_FLAT = 1, P_WRAP = 2, P_CURVE = 4, P_THICK = 8, P_ALONG_T = 16, P_TWICE = 32 };        /* TWICE: X from minus to plus turned about the y axis covers its surface twice */
typedef struct {
    uint8_t flags, obj, end_;           /* end_: a cylinder's end, 1 or 2 */
    int16_t nu, nv, su, sv;             /* points each way, and how many steps a cell of the mesh has */
    int16_t ru, rv;                     /* ... a cell of the rough stage */
    bool placed;                        /* s and J are every point's in this view: the full picture after a quick one of them all */
    uint16_t line, edge, *fill;         /* edge: Draw Cross Section's line */
    p3_t *p;
    s3_t *s;
    int32_t *J;                         /* which side of the surface is seen: its outline is where this is 0 */
    uint8_t *brk;                       /* cells a pole goes through: left open */
    uint8_t *top, *end;                 /* the rows each cell is on in this frame, from PY0 (none: top after end) */
} patch_t;
#define G3_MAXP 9
extern patch_t *g3_pa;                  /* G3_MAXP of them, while there is a graph */
extern int g3_npa;
/* the surface between the last points of a grid and the edge of the formula's domain */
#define LU 3
#define LV 5
typedef struct { uint8_t p, cell, mesh; p3_t g[LU][LV]; } loose_t;
extern loose_t *g3_loose;
extern int g3_nloose;

static inline double g3_lo(int a) { return g3_vw[a == 2 ? VZ0 : a * 3]; }
static inline double g3_hi(int a) { return g3_vw[a == 2 ? VZ1 : a * 3 + 1]; }
int32_t g3_norm(int a, double v);       /* a coordinate in the box's units */
#endif
