/* EACT1: Calculate's engine for an eActivity page's calculation lines (calc.c): the same answers, notes
   and Working as a line of Calculate's history, with no history and no popups. */
#ifndef CALCPAGE_H
#define CALCPAGE_H
#include "math2d.h"

typedef struct calc_ans calc_ans_t;
/* e worked out (e itself is not changed); NULL and *err (EV_..., ev_message) when it cannot be */
calc_ans_t *calc_page_eval(expr_t const *e, int *err);
void calc_page_free(calc_ans_t *a);
expr_t *calc_page_res(calc_ans_t *a);           /* the answer as shown (still a's) */
char const *calc_page_note(calc_ans_t *a);      /* the line under it, or "" */
int calc_page_nwork(calc_ans_t *a);             /* rows of Working (0: none) */
void calc_page_working(calc_ans_t *a);          /* the Working's own screen */
void calc_page_format(calc_ans_t *a);           /* FORMAT: exact <-> decimal */
/* an answer drawn as the history draws it, right-aligned, wrapped when it is long: its height, and at
   row y with only rows y0..y1 drawn (frame) */
int calc_page_height(expr_t const *res);
void calc_page_draw(expr_t *res, int y, int y0, int y1);

void keypad_mod_lock(bool on);                  /* A-LOCK on, or no mode */
/* a line's Undo (SHIFT BACK) before an edit made without keypad_type: run 1 typing (one step while it goes on), 3 a step
   of its own; off: keypad_type makes no steps until it is on again */
void calc_undo_note(cursor_t const *c, int run);
void calc_undo_off(bool off);
/* a Calculate strip: begin, then vars_strip_begin, then load ... end after vars_strip_end */
bool calc_strip_begin(void);
void calc_strip_load(void);
void calc_strip_end(void);
#endif
