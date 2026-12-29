/* CG100+ (V110G3D): 3D Graph (HOME badge 9), what its files share: g3d.c the app (the Function tab, the
   templates' forms, the View Window, the record), g3d_graph.c the Graph tab (Trace, Zoom, Rotate, Graph
   Solve, Sketch), g3d_draw.c the picture, g3d_art.c the pictures cut from OS 02.20. */
#ifndef CG_G3D_H
#define CG_G3D_H
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include "gt.h"
#include "g3d_art.h"

#define G3_N 3                          /* (measured: three graphs) */
enum { G3_NONE, G3_Z, G3_PARAM, G3_XROT, G3_YROT, G3_LINE, G3_PLANE, G3_SPHERE, G3_CYL, G3_CONE };
/* sub: the form a line's (4), a plane's (3) or a sphere's (2) values v were typed in */
typedef struct { uint8_t type, sub, on, line, area; expr_t *e[3]; double v[9]; } g3fn_t;
extern g3fn_t g3_fn[G3_N];
/* the View Window, in its popup's order; the angles in degrees */
enum { VX0, VX1, VXG, VY0, VY1, VYG, VZ0, VZ1, VS0, VS1, VSG, VT0, VT1, VTG, VTH, VPH, G3_VWN };
extern double g3_vw[G3_VWN];

/* the canonical shape of a template: a line's point and direction, a plane's a, b, c, d (ax+by+cz+d=0), a sphere's
   centre and radius, a cylinder's or cone's radius, zmin, zmax, x, y. false: not one ("Invalid Setting") */
bool g3_shape(g3fn_t const *f, double q[6]);
static inline bool g3_is_on(int i) { return g3_fn[i].type != G3_NONE && g3_fn[i].on; }
int g3_part_count(int type);            /* how many expressions a row has (0: a template) */
/* a formula's value (g3d_draw.c); false: none there. x, y: a Z='s X and Y, a Parametric's S and T */
bool g3_at(int i, double u, double v, double out[3]);

//--- g3d_points.c -------------------------------------------------------------------------
/* the rows worked out on their grids, a row of points at a time. g3_points_open() reads the rows (0, or an EV_ error), each
   g3_points_step() does a little of the stage it is at (0, an EV_ error, or EV_STOP) until G3_DONE. What there is can be drawn
   once a stage is over: after G3_ROUGH only quickly */
enum { G3_NONE_YET, G3_ROUGH, G3_POINTS, G3_EDGES, G3_DONE };
int g3_points_open(void);
int g3_points_step(void);
int g3_points_stage(void);              /* the stage under way */
int g3_points_left(int last);           /* about how many ms to the end of stage last */
bool g3_points_slow(void);              /* an expression that only the evaluator can work out: G3_ROUGH is worth showing */
void g3_free(void);
bool g3_anything(void);                 /* some of it is inside the window */

//--- g3d_draw.c ---------------------------------------------------------------------------
extern double g3_theta, g3_phi;         /* the picture's angles, degrees */
extern double g3_ct, g3_st, g3_cp, g3_sp;                       /* their cosines and sines, once g3_render() has worked them out */
extern int g3_zoom;                     /* 18: Zoom Original; the picture's scale is 1024 / g3_zoom (measured) */
extern bool g3_axes, g3_box, g3_label;
extern int g3_cross;                    /* 0-2: Draw Cross Section's X, Y, Z; -1: none */
extern double g3_cross_at;
extern uint16_t g3_page, g3_ink;        /* the page's colour and black's: the theme's own */
/* the picture into to, a page as gint_vram, whose plot is clean. quick: while it is turned (to: memory that can be read fast);
   else in full, or quickly if there is no memory for that. step(work done, of) is asked every now and then: false stops a full one,
   and g3_render is false. So it is when there is no memory for any picture (g3_no_room): then nothing is drawn, not the box either */
bool g3_render(uint16_t *to, bool quick, bool (*step)(int done, int of));
extern bool g3_no_room;
int g3_render_ms(void);                 /* about how long a full picture will take */
extern bool g3_frame_only;
void g3_draw_free(void);
/* a point of the space on the frame (false: outside the box) */
bool g3_project(double const p[3], int *x, int *y);
/* a thick line through the box, for Intersection (NULL: none) */
extern double const *g3_mark_line;
int g3_grid_steps(int i, bool second);  /* Trace's steps along the first or the second way */
void g3_grid_at(int i, int a, int b, double *u, double *v);

//--- g3d_graph.c --------------------------------------------------------------------------
bool g3_graph_tab(void);                /* until it is left; false: there is no memory for the picture */
bool g3_view_window(void (*under)(void), bool with_draw, bool angles_now);
void g3_status(void);
void g3_tabs(int lit);
extern bool g3_go_home;
void g3_settings(void (*under)(void));
void g3_new_graph(void);                /* Zoom Original, no section, no sketch, the tab bar shown */
void g3_new_window(void);               /* no section, no sketch */
void g3_show_tabs(void);                /* (measured) the tab key shows the tab bar, over the graph as it was left too */
bool g3_in_steps(void);                 /* the picture gets finer while no key comes (not in the simulator) */
bool g3_plot(bool quick, bool (*step)(int done, int of));      /* the plot drawn, not yet shown; false: stopped */
/* the rows worked out in this window, as far as the first picture; if that takes long, "One Moment Please" over under. false: an
   error was shown, or AC stopped it */
enum { G3_NEW_GRAPH, G3_NEW_WINDOW, G3_AS_IT_WAS };
bool g3_make(void (*under)(void), int what);
bool g3_is_live(void);                  /* the picture is of the rows, the window and the settings as they are */
bool g3_drawn(int i);                   /* row i is on and has something in it */
void g3_row_name(int i, char *out, int size, int line);         /* "1:Z=X^2", Trace's name, up to three lines */
#endif
