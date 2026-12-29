/* CG100+ (V110CONIC): Conic Graphs, what its files share: conic.c the app (the Type,
   Equation and Setup tabs, Tools, Settings, storage), conic_graph.c the Graph tab (the
   curve drawn in Graph&Table's graph window, Trace, Graph Solve, Modify), conic_art.c
   the pictures cut from OS 02.20 (tools/cutconic.py, tools/mkconic.py). */
#ifndef CG_CONIC_H
#define CG_CONIC_H
#include <stdint.h>
#include <stdbool.h>
#include "conic_art.h"
#include "math2d.h"
#include "eval.h"

/* conic_art.c: one zlib blob (the list pictures as palette indices, then the 1-bit masks
   row by row, each row padded to a byte), inflated while the app is open */
typedef struct { int16_t x, y, w, h; int32_t off; } conic_mask_t;
extern uint8_t const conic_z[];
extern int const conic_zlen, conic_rawlen;
extern uint16_t const conic_pal[];
extern conic_mask_t const conic_masks[];
extern uint8_t const conic_text_of[30], conic_label_of[30], conic_hicon_of[30], conic_hint_of[30][4];
extern uint8_t const conic_icon_of[33][2];
#define CA_CELL_W 72
#define CA_CELL_H 48

/* The 30 forms: Cartesian 0-8, Polar 9-23, Parametric 24-29 (the Equation lists' order) */
#define CN_FORMS 30
enum { CN_CART, CN_POLAR, CN_PARAM };
enum { CK_PARABOLA, CK_CIRCLE, CK_ELLIPSE, CK_HYPERBOLA };     /* Graph Solve's four lists */
typedef struct { uint8_t type, kind, n; char co[5]; } conic_form_t;
extern conic_form_t const conic_forms[CN_FORMS];
extern double conic_co[CN_FORMS][4];        /* each form's coefficients, in its rows' order */
extern int conic_form;                       /* the form Execute drew (and the Setup tab shows) */
extern uint8_t conic_colour;                 /* Tools > Line Color: an index of popup_colours */
static inline int conic_type_first(int t) { return t == CN_CART ? 0 : t == CN_POLAR ? 9 : 24; }

/* conic.c */
void conic_mask(int m, int dx, int dy, uint16_t c);        /* a mask at its place moved by (dx, dy) */
void conic_mask_shadow(int m, int dx, int dy);              /* its white shadow, one right and down */
bool conic_open(void);                                       /* the pictures inflated (Dyna Graph has them too) */
void conic_close(void);
void conic_tabs2(int lit, char const *a, char const *b);     /* two tabs: these names, or the bar as it is */
void conic_pill(int x, int y, int w, char const *t, bool lit);
void conic_value_draw(double v, int x, int y, uint16_t fg);
void conic_cell_show(value_t v, bool edit, expr_t *e);
extern expr_t const *conic_value_of;
void conic_value_edit(expr_t *e, double v);     /* V110KEYS: v written out, to be edited */
/* a cell with + off: v as a decimal, not 1⌟3 (needs eval.h) */
#define cell_decimal(v) (!os_extras && ((v).dec || !(v).exact || (v).n != 1 || (v).t[0].s != 1 || (v).t[0].pi))
static inline bool conic_value_sci(double v) { return v != 0 && !(v <= -0.01 && v > -1e10) && !(v >= 0.01 && v < 1e10); }     /* shown with ×10 */
bool conic_edit(double *val, int first, void (*draw)(void));
void conic_value_expr(expr_t *e, double val);
void conic_edit_draw(int x, int y);                          /* what is being typed, for draw */
void conic_tabs(int lit);                                    /* the tab bar: 0 Type .. 3 Graph */
void conic_store(int f, int i, double v);                    /* row i's letter, in every form */
bool conic_valid(int f);                                     /* the values are good (else Invalid Setting) */
extern bool conic_go_home;
extern void (*conic_updown)(int k);                          /* conic_edit: what UP and DOWN do, or NULL (nothing) */
expr_t const *conic_edit_line(cursor_t const **c);           /* what is being typed */
extern bool conic_dead;                                      /* conic_edit: CATALOG, VARIABLE, FORMAT and SETTINGS do nothing (Financial) */
extern char const *(*conic_check)(double v);                 /* conic_edit: what is wrong with v (the message), or NULL: Financial */
extern void (*conic_updown)(int k);                          /* conic_edit: what UP and DOWN do, or NULL (nothing): Financial with the + on */
expr_t const *conic_edit_line(cursor_t const **c);           /* what is being typed */
void conic_settings(void (*behind)(void));
void conic_status(void);

/* conic_graph.c */
void conic_graph_enter(void);       /* between these two Graph&Table's window is the app's */
void conic_graph_leave(void);
void conic_graph_tab(void);         /* the Graph tab's key loop (returns when it is left) */
void conic_graph_reset(void);       /* a new graph: marks and kept lines go */
bool conic_view_window(void (*under)(void), bool with_draw);
void conic_window_for(int f);
void conic_window(double *w, bool set);        /* the app's View Window (9 values) for its record */
extern int conic_next_tab;          /* where the Graph tab went: 2 Setup (Not Found, BACK) */
#endif
