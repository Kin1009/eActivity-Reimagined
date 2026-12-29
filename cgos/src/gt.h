/* CG100+: Graph&Table, what its three files share (gt_func.c the Function
   tab and the key loop, gt_graph.c the Graph tab, gt_table.c the Table tab).

   The graph-window helpers are here for the other graphing apps too
   (Recursion, Conic, Dyna Graph, Statistics): the View Window (gt_xmin ..
   gt_yscl, gt_view_window), the mapping (gt_sx/gt_sy, gt_col_x/gt_row_y),
   the curve line (gt_curve_line), Trace, Zoom and Sketch. */
#ifndef CG_GT_H
#define CG_GT_H
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include "eval.h"
#include "gt_art.h"

#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern bopti_image_t img_gt_status_trace, img_gt_status_select, img_gt_tabs_table;
extern bopti_image_t img_gt_buttons_draw, img_gt_buttons_table, img_gt_header_sel;
extern bopti_image_t img_status_list, img_gt_header, img_gt_tabs_func, img_gt_tabs_graph,
    img_gt_buttons, img_gt_style_blue, img_gt_style_red, img_gt_style_green;
bool keypad_type(cursor_t *c, int k);
int keypad_mod(void);
void gt_angle_toggle(void);         /* GT5: SHIFT SETTINGS */              /* SHIFT / ALPHA waiting for a key (0 none) */
void popup_dim(void);

//--- the functions (gt_func.c) ---------------------------------------------------
#define NFUNC 20
/* A function row: its expression, Select (on), Change Symbol (rel: an index
   of gt_rel_text), Line Style (style: 0 Normal, 1 Thick, 2 Broken, 3 Dot,
   4 Thin) and Line Color (colour: an index of popup_colours) */
/* type: GT_Y y=f(x), GT_R r=f(theta), GT_PARAM Xt=e(T), Yt=e2(T), GT_X X=f(Y);
   with rel > 0 a y= or X= row is an inequality (y>, X<= ...) */
enum { GT_Y, GT_R, GT_PARAM, GT_X, GT_EQ };       /* GT_EQ (CG100+): "Equation", lhs = rhs in x and Y, typed whole */
typedef struct { expr_t *e, *e2; bool on; uint8_t rel, style, colour, type; } func_t;
extern char const *const gt_rel_text[5];
/* CRITGRAPHFIX (measured): > and < have a Broken edge, >= and <= a Normal one: set when the symbol is picked, and for > and < when
   the row is typed too. Line Style changes it after that */
static inline bool gt_strict(int rel) { return rel == 1 || rel == 2; }
extern func_t gt_fn[NFUNC];
extern int gt_nfn;                 /* rows in use (defined functions) */
extern int gt_tab;                 /* 0 Function, 1 Graph, 2 Table */
extern int gt_points_mode;         /* Graph tab showing the table: 1 points, 2 joined */
extern bool gt_show_vwin;          /* Settings > Show V-Win Settings */
extern bool gt_derivative;         /* Settings > Derivative */
void gt_draw_functions(cursor_t const *edit, int editing);
/* a y= function that is on: Trace, G-Solve and the table work on these */
static inline bool gt_yfn(int i) { return gt_fn[i].on && gt_fn[i].type == GT_Y && !m2_empty(gt_fn[i].e); }

//--- the table (gt_table.c) --------------------------------------------------------
#define NTABLE 400
extern double gt_tstart, gt_tend, gt_tstep;
extern double gt_tx[NTABLE];
extern int gt_ntx, gt_trow, gt_tcol, gt_ttop, gt_tleft;
extern bool gt_tdirty;             /* the range changed: fill the table again */
void gt_cell_text(double v, char *out, int size);
void gt_num_text(double v, char *out, int size);         /* the readouts': 6.27905195E-4 under 0.01 and from 10^10 */
void gt_x10_text(double v, int max, bool two, char *out, int size);
void gt_readout(int x, int y, uint16_t c, char const *t);
void gt_draw_table(void);
void gt_table_ready(void);
void gt_table_reload(void);        /* entering the app: the lists may have changed */
void gt_table_domain(void (*under)(void));    /* Table Setting: Range or List */
bool gt_table_no_data(void);                 /* x comes from a list with nothing in it */
bool gt_table_invalid(void);       /* GT4: an X= row or a domain / family is on */
char const *gt_table_invalid_why(void);     /* UX6: its Error Reasons line, or NULL */
/* GT4: Settings > Table with Graph: the graph window in the left half of the
   Table tab (axes only until Switch Active Window, then the table's points) */
#define GT_SPLIT_W 186
extern int gt_split_pts;           /* 0 axes only, 1 the table's points drawn */
extern bool gt_split_graph_on;     /* the graph window is the active one */
void gt_split_graph(void);
void gt_split_pointer(double x, double y);
void gt_split_tools(void);         /* gt_table.c: TOOLS while the graph window is active */
/* V1APPS3: the active half window's own tools: between gt_split_enter and gt_split_leave
   draw_graph draws the half window (gt_gw) with the table at its right (gt_split_rhs) */
extern bool gt_split_live;
void gt_split_enter(void);
void gt_split_leave(void);
void gt_split_screen(void);        /* the active half window, the table, the tab bar or not */
void gt_split_rhs(void);           /* gt_table.c */
void gt_split_key(int k);          /* gt_table.c: a key while the graph window is active */
int gt_lin_kind(int i, double *v); /* GT4: a Linear Equation template row (1 ax+by+c=0, 2 y-y1=m(x-x1)), its values */
int gt_table_tools(void);
void gt_table_key(int k);

//--- the graph window (gt_graph.c) ---------------------------------------------------
/* The View Window's columns and rows: the OS's, centred in the frame */
#define GW 378
#define GH 186
#define GX0 at_mid_x(3)
extern int gt_gw;                  /* GT4: the window's columns: GW, or the left half with Table with Graph */
#define GX1 (GX0 + gt_gw)
#define GY0 at_mid_y(27)
#define GY1 (GY0 + GH)

/* What of the plane is drawn: the window, or with Full Screen everything
   from edge to edge below the status bar. The mapping (sx, sy) is the
   window's either way. */
#define PX0 (os_full_screen ? 0 : GX0)
#define PX1 (os_full_screen ? FR_W - 1 : GX1)
#define PY0 (os_full_screen ? 23 : GY0)
#define PY1 (os_full_screen ? FR_H - 1 : GY1)
/* Curves and pointers go in steps of 3 columns from GX0: the first and last
   sample that cover the plot, and the pointer's first and last column */
#define CX0 (os_full_screen ? GX0 - 9 : GX0)
#define CX1 (os_full_screen ? GX1 + 9 : GX1)
#define TX0 (os_full_screen ? GX0 - 9 : GX0)
#define TX1 (os_full_screen ? GX1 + 6 : GX1)
#define TABS_ROW at_bottom(193)         /* the tab bar's first row */

#define NCOL 5                 /* y4 magenta, y5 black, y6 blue again (measured) */
#define GT_CYCLE "\1\2\4\3\0" /* indices of popup_colours */
/* function i's Line Color */
static inline uint16_t gt_fcol(int i) { return popup_colours[gt_fn[i].colour]; }
extern double gt_xmin, gt_xmax, gt_xscl, gt_ymin, gt_ymax, gt_yscl;
extern int gt_shade_fn, gt_shade_fn2;     /* ∫dx: down to the axis, or to graph 2 */
extern double gt_shade_lo, gt_shade_hi;
extern bool gt_guide_on;
extern double gt_guide_x, gt_guide_y;
extern bool gt_no_tabs, gt_bare_axes;
extern bool gt_graph_full;         /* after a tool: the tab bar stays away */
extern int gt_nmark;               /* points kept with OK in Trace and Sketch */
extern int gt_hilite, gt_hilite2, gt_label2;   /* G-Solve graph selection */

int gt_to_px(double v);
int gt_sx(double x);               /* the column of x, the row of y */
int gt_sy(double y);
double gt_col_x(int col);          /* the x of a column and the y of a row */
double gt_row_y(int row);
void gt_status_prompt(char const *text);
void gt_curve_line(int x0, int y0, int x1, int y1, uint16_t c);
/* V200SMOOTH: thin smooth lines on the plot (lines.h). False: Casio's are wanted. gt_ln_begin: a path in the plot's box.
   gt_ln_curve: the row of the curve at each column (upright: the column at each row), fractions of a pixel, false where there
   is none. gt_ln_param: its place at t, from lo to hi; side: the branch t is on, never joined to another (or NULL).
   gt_px, gt_py: where x and y are; gt_frac_x, gt_frac_y: the x of a column, the y of a row */
typedef bool (*ln_fn_t)(double t, double *r);
typedef bool (*ln_pt_t)(double t, double *x, double *y);
bool gt_ln_begin(uint16_t c, int style);
bool gt_ln_curve(ln_fn_t at, bool upright, uint16_t c, int style);
bool gt_ln_param(ln_pt_t at, int (*side)(double t), double lo, double hi, double pitch, uint16_t c, int style);
double gt_px(double x);
double gt_py(double y);
double gt_frac_x(double col);
double gt_frac_y(double row);
double gt_fval(int i, double x, bool *ok);
double gt_eval(expr_t const *e, int var, double v, bool *ok);
double gt_fval_any(int i, double x, bool *ok);          /* ... however large the value (a curve stops at 10^9) */
double gt_eval_any(expr_t const *e, int var, double v, bool *ok);
/* GT4: a row's domain / family (gt_graph.c): the member gt_eval works out
   (0 outside a family's drawing and Trace), how many a row has, its colour */
extern int gt_member;
int gt_members(int i);
bool gt_has_form(int i);
uint16_t gt_member_col(int i, int m);
void gt_fn_label(int i);
void gt_graph_screen(void);
void gt_graph_keep(bool on);       /* keep the graph's picture between keys (Graph tab); false frees it */
void gt_full_marks(void);          /* Recursion */
void gt_stroke_box(int x, int y, int k, bool sel);
int gt_stroke_list(char const *t, uint8_t const *st, char const *const *names, int cur, void (*u)(void));
void gt_behind_graph(void);
void gt_hold_graph(void);
void gt_behind_tool(void);
void gt_behind_func(void);
void gt_behind_modify(void);
bool gt_store_ask(char const *title, int *list, void (*behind)(void));      /* recur.c: "Store in List Memory": the list, 1 to 26 */
void gt_trace(void);
void gt_sketch(int s);
void gt_zoom(int z);
void gt_pan(void);
void gt_range_check(void);
int gt_empty_check(void);       /* CRITGRAPHFIX: nothing of any row in the window: says so, offers what shows it; 1: draw again, 2: and look again */          /* "Out of Drawing Range" */
int gt_range_warning(char const *const *labels, int n, void (*under)(void));     /* V110G3D: its popup; the row picked */
extern void (*gt_form_art)(int i, int y, bool sel);     /* V110G3D: drawn on a value form's rows in place of its button */
extern char const *(*gt_form_check)(double *v);    /* V110G3D: gt_form_edit's values (gt_graph.c) */
extern char const *gt_form_why;
void gt_dots_title(int x);          /* V110G3D: the next popup_list's title starts with "..." at x (0: as ever) */
void gt_full_peek(void);
void gt_graph_key(int k);          /* the keys of the Graph tab itself */
void gt_gsolve(int kind);
extern bool gt_gsolve_none;
extern bool gt_syntax_hit;
/* V1GRAPH: an Equation row's two sides as text, and lhs - rhs at (x, y) (gt_graph.c) */
bool gt_eq_sides(expr_t const *e, char *l, char *r, int size);
int gt_eq_pieces(int i);        /* CRITGRAPHFIX: how many pieces Equation row i's curve has in the window */
int gt_quad_ys(bool (*f)(double y, double *v), double *ys);
/* an Equation row in the Table: every y at x, top first (-1: it has none to give); gt_table.c: its columns there (0: none, or not
   an Equation row) and what column q has at x */
int gt_eq_ys(int i, double x, double *ys, int max);
int gt_eq_cols(int i);
double gt_eq_col(int i, int q, double x, bool *ok);
uint32_t gt_content_key(void);
void gt_eq_forget(void);
double gt_eq_f(char const *l, char const *r, double x, double y, bool *ok);         /* V1GRAPH: a row drawn could not be read (Syntax ERROR, then the Function tab) */        /* V1GRAPH: the last Graph Solve said Not Found (the Function tab comes next) */
double gt_clean(double v, double span);    /* V1GRAPH: v to 12 digits of span (a column's x as the OS's decimals give it) */
/* gt_sketch.c: Sketch and Modify */
void gt_sketch_draw(void);          /* what has been sketched, over the graph */
void gt_sketch_clear(void);
void gt_pointer_move(int k, int *col, int *row);     /* the arrows, and the number keys' nine places */
bool gt_ask_x(char const *label, double *v, int first, void (*under)(void));
uint32_t gt_picture_key(void);      /* V110AUDITGRAPH: what the graph is drawn from (not a ∫dx's shading) */
bool gt_modify_run(void);           /* false: no formula on has a letter */
typedef struct { bool on, prev, fast; int fi; double old[26]; } gt_modify_t;     /* fi: the one graph, or -1; fast: V110SLIDER (gt_graph.c) */
bool gt_slides(int i);                 /* CRITGRAPHFIX: a row Modify can move */
bool gt_moves(int i);                  /* V110SLIDER: a y= graph on with a letter or another graph in it */
bool gt_memo(bool on);                 /* V110SLIDER: gt_eval keeps the formula's text (as a curve does); the old setting back */
extern value_t gt_vars_spare[26];   /* V110SLIDER: scratch copy of ev_vars (gt_graph.c), for one call at a time */
bool gt_has_letters(int i);
void gt_close_brackets(expr_t *e);     /* gt_func.c: an entered row's open brackets closed at its end */
void gt_fn_copy(int from, int to);     /* gt_func.c: into an unused function memory */
extern gt_modify_t gt_modify;
void gt_set_var(int v, double d);
void gt_plot(int x, int y, uint16_t c);
void gt_dot3(int x, int y, uint16_t c);
void gt_step(int s, int x0, int y0, int x1, int y1, uint16_t c, int style);   /* a Line Style */
void gt_pointer(int cx, int cy, uint16_t c);
void gt_draw_bare(void);            /* the graph with no tab bar */
int gt_first_graph(void);           /* the first y= graph that is on, or -1 */
bool gt_t_point(int i, double t, double *x, double *y);     /* PFIX4: a Param row's point at T */
extern bool (*gt_auto_range)(double *lim);
extern double gt_mark_x[], gt_mark_y[];
extern bool gt_mark_left[];            /* V110CONIC: a kept point's label: its side, its row */
extern int8_t gt_mark_dy[];
/* V110CONIC: what Conic Graphs draws with (gt_graph.c): a hook over the curves, its own tab bar,
   the T,θ range set, and the labels, guides and coordinates as this app's */
extern void (*gt_extra_draw)(void);
extern void (*gt_data_under)(void);
extern void (*gt_data_draw)(void);     /* V110KEYS: Statistics' graphs, kept with the picture; gt_data_key changes with them */
extern uint32_t gt_data_key;
extern bool gt_no_y, gt_plain_axes;    /* no "y" at its axis; no grid, x ticks, numbers or letters */
extern void (*gt_tabs_draw)(void);
extern void (*gt_status_draw)(void);
extern void (*gt_split_right)(void);   /* V110KEYS: Recursion's table at the right of the half window */
void gt_t_set(double lo, double hi, double pitch);
void gt_t_follow(double t[3]);      /* CRITGRAPHFIX: a range that is one turn in another angle unit is one in this */
void gt_graph_label(int x, int y, char const *t);
int gt_beside(int cx, int gap, int w);
int gt_fit_x(int x, int w);
void gt_guides(double x, double y);
void gt_point_label(int cx, int cy, char const *t);    /* CRITGRAPHFIX: a pointer's coordinates, clear of the axes' numbers */
void gt_coord_text(double x, double y, char *out, int size);
void gt_t_range(double *lo, double *hi, double *pitch);     /* PFIX4: Tmin, Tmax, pitch */
int gt_step_graph(int fi, bool down);
int gt_pick_plain(int fi, char const *what, int y);     /* "Select graph", the name at row y */
void gt_keep_mark(double x, double y);
bool gt_zoom_menu(void (*under)(void));      /* Tools > Zoom; false: BACK */
bool gt_ask_number(char const *label, double *v, int first, void (*under)(void));

/* The View Window and the other value forms */
typedef struct { char const *title; popitem_t const *it; int n, sel; void (*under)(void); } gt_form_t;
extern gt_form_t gt_form;
void gt_pill_set(int row, bool draw);
int gt_form_run(char const *title, popitem_t const *it, int n, int sel, void (*under)(void));
void gt_value_text(double v, char *out, int size);
extern bool (*gt_value_hook)(double v, char *out, int size);
bool gt_form_edit(char const *label, double *v);
bool gt_view_window(void (*under)(void), bool with_draw);
void gt_eq_solve(int f, void (*under)(void));
/* V110IMPLICIT (gt_func.c): an Equation row's relation item (-1: none), gt_rel_text's index in *rel; set it */
int gt_eq_rel(expr_t const *e, int *rel);
void gt_eq_symbol(expr_t *e, int rel);   /* gt_func.c (CG100+): an Equation row's exact solutions, with the Working */
/* gt_exact.c (CG100+): a Graph Solve point's exact coordinates as text ("" where there is none) */
void gt_exact_point(int kind, int fi, int fb, double x, double y, char *xs, char *ys, int size);
extern void (*gt_exact_slow)(void);   /* PERF2: called (once) just before gt_exact_one starts a slow solve */
void gt_exact_begin(void);     /* PERF2: gt_exact_one for each result of one Graph Solve: the CAS session is kept between them */
void gt_exact_one(int kind, int fi, int fb, double x, double y, char *xs, char *ys, int size);
/* EZ2 (gt_graph.c): a held arrow's quick frame is shown (the exact one follows when it is let
   go: gt_run waits GT_QUIET_MS for the next repeat); held this long, a pan step is 72, then (past
   GT_PAN_MID2_MS, V110DAILY: no doubling at once) 108, then 144 dots */
extern bool gt_pan_quick;
/* V200EQFAST: with the + on a graph that takes over GT_SLOW_MS (gt_slow) is drawn the quick way after each arrow, + or - too: at once
   what was there, moved, and what came in as a coarse curve; then, when no key comes, the exact one. gt_key_stops (gt_run): any key
   ends a drawing, and gt_stopped says that one did */
#define GT_SLOW_MS 90
#define GT_TAP_MS 10
extern bool gt_slow, gt_key_stops, gt_stopped;
#define GT_QUIET_MS 120
#define GT_PAN_MID_MS 1000
#define GT_PAN_MID2_MS 1500
#define GT_PAN_FAST_MS 2000
/* EZ2 (gt_exact.c, CG100+): Graph Solve's TOOLS > Show Working on a result; false: no exact working */
bool gt_point_working(int kind, int fi, int fb, double x, double y);
/* V110TRACE (gt_exact.c, CG100+): a vertical asymptote's exact x (false: none); the horizontal asymptotes' y and text */
int gt_exact_hasym(int fi, double *ys, char txt[][24], int max);
/* V110TRACE (gt_graph.c, CG100+): Graph Solve > Key Points */
void gt_keypoints(void);
extern bool gt_vw_preset;          /* a Pre-set Window was picked in it */


//--- the menus (gt_setup.c) ----------------------------------------------------------
/* SETTINGS' rows that are not kept elsewhere (gt_show_vwin, gt_derivative, ev_angle) */
typedef struct {
    bool with_table, intersect, coord, label, showeq, simul;
    uint8_t grid, axes, plot, sketch, plot_type;     /* the lists' choices */
} gt_setup_t;
extern gt_setup_t gt_set;
enum { GT_NORMAL, GT_THICK, GT_BROKEN, GT_DOT, GT_THIN };     /* Line Style */
enum { GT_GRID_DOTS, GT_GRID_OFF, GT_GRID_LINE };
enum { GT_AXES_ON, GT_AXES_OFF, GT_AXES_SCALE };
void gt_setup_menu(void (*under)(void));
void gt_setup_load(void);      /* gt_set from the shared settings */
int gt_func_tools(int f, void (*under)(void));
void gt_zoom_factors(void (*under)(void));     /* APPS1: Tools > Zoom > Zoom In/Out Factors over under */
extern double gt_zfx, gt_zfy;
extern bool gt_dim_hit;        /* APPS1: set while drawing a row with lists of different lengths */
extern int gt_select_held;      /* APPS1: the row whose Select the open Tools popup may flip, */
extern uint8_t gt_colour_was;   /* V110DYNA: its colour too (measured) */
extern bool gt_select_was;      /* and how the list behind shows it */

/* V110DYNA: Dyna Graph (dyna.c) uses the Function tab as its own (gt_dyna: its header, one Confirm button, its
   Select switches: gt_sel[1], kept apart from Graph&Table's gt_sel[0], a bit a row) */
extern bool gt_dyna;
#define DYNA_LETTERS (~(1u << 19 | 1u << 23 | 1u << 24) & 0x3ffffff)       /* every letter but T, X and Y (measured) */
extern uint32_t gt_sel[2];
extern int gt_dyna_tab;             /* 0 Function, 1 Setup: where the app opens (Graph&Table puts it back to 0: measured) */
bool gt_dyna_can(int i);            /* a row the app can draw: y=, r=, Param (and with the extras an equation) */
void gt_fn_reload(void);            /* V110KEYS: gt_fn from the function memories (Statistics' Draw Function) */
void gt_dyna_load(void);            /* gt_fn and its switches, for the Setup tab */
bool gt_dyna_func(void);            /* the Function tab's keys; true: on to Setup, false: HOME */
void gt_dyna_leave(void);
void gt_fn_pack(void);          /* V110AUDIT: vars_app_hook's: the functions to their memories */
void dyna_load(void);               /* dyna.c: the app's record, read once */
void dyna_touch(void);              /* Graph&Table changed its switches */
void dyna_settings(void (*behind)(void));
/* gt_graph.c: row i's curve with the letters as they are now, over what is drawn; a View Window list as it was left */
void gt_curve_now(int i, int colour, int style);
void gt_behind_form(void);
extern void (*gt_under_draw)(void); /* drawn under the grid and the axes */
void dyna_status(void);
uint32_t gt_letter_set(int i);      /* gt_sketch.c: the letters A-Z in row i */
void gt_letter_swap(expr_t *e, int from, int to);

/* KEYS1 (gt_graph.c): SHIFT . on the Graph tab draws the clipboard's f(x) or y=f(x) over the
   graphs (false: not one); gt_paste_clear when the tab is left */
bool gt_paste_graph(expr_t const *clip);
void gt_paste_clear(void);

#endif
