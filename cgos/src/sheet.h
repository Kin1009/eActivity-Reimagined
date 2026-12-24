/* CG100+ (V101SHEET): the Spreadsheet app's cells and formulas (sheet_calc.c), shared with its
   screens (sheet.c). 26 columns (A-Z) x 999 rows, kept sparsely: only cells that hold something
   are in sh_cell[], sorted by place. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "eval.h"
#include "math2d.h"

#define SH_COLS 26
#define SH_ROWS 999
#define SH_AT(c, r) ((c) * 1000 + (r))          /* c 0-25, r 0-998 */
#define SH_COL(at) ((at) / 1000)
#define SH_ROW(at) ((at) % 1000)
#define SH_MAX 4000                              /* cells that hold something */

enum { CK_NUM = 1, CK_FORM, CK_TEXT };
/* err: a formula's value is ERROR (an EV_* code; SH_CIRC a circular reference) */
#define SH_CIRC 100
typedef struct {
    uint16_t at;
    uint8_t kind, err, state;
    uint8_t frac;           /* CK_NUM typed with a fraction: the edit box shows p/q (else a decimal) */
    uint16_t n;             /* bytes of src */
    double v;
    int64_t p, q;           /* the exact value p/q when q > 0 */
    uint8_t *src;           /* CK_FORM: the formula (vars_pack_expr); CK_TEXT: Casio-coded text */
} sh_cell_t;

extern sh_cell_t *sh_cell;
extern int sh_count;

sh_cell_t *sh_find(int c, int r);
void sh_erase(int c, int r);
void sh_erase_all(void);
/* What was typed in cell (c, r): a constant (evaluated now), a formula (=...) or text ("...).
   EV_OK, or the error to show: a constant is then not stored; a formula is (it shows ERROR) */
int sh_enter(int c, int r, expr_t const *e);
void sh_err_cursor(cursor_t *c, expr_t *e);
void sh_ascii(expr_t const *e, char *out, int size);     /* a typed line for the evaluator (m2_to_ascii, 1⌟2 a number) */
/* Every formula worked out again */
void sh_recalc(void);
/* A formula's expression, a text's characters as typed, a constant's value as the edit box shows
   it (Formula: the source; value: the value). New expression, m2_free it. NULL: empty cell */
expr_t *sh_edit_expr(sh_cell_t const *x, bool value);
/* The cell as it is drawn in the grid (at most 6 characters); *left: text (left-aligned) */
void sh_cell_text(sh_cell_t const *x, char *out, int size, bool *left);
/* A copy of cell from (fc, fr) put at (tc, tr), its relative references moved by the same
   amount (out of the sheet: ? and ERROR). False: memory */
bool sh_copy_cell(sh_cell_t const *from, int tc, int tr);
int sh_eval(char const *ascii, value_t *v);             /* EV_OK or an error */
int sh_put_value(int c, int r, value_t const *v);       /* a constant cell (no recalculation) */
/* the cell made empty (kind 0) for a caller to fill; NULL: no room */
sh_cell_t *sh_make(int c, int r);
/* Rows/columns: move every cell at or after (row r / column c) by d (+1 insert, -1 delete) */
bool sh_shift_rows(int r, int d, int n);
bool sh_shift_cols(int c, int d, int n);
/* The value of a cell for sorting and statistics: false when it holds no number */
bool sh_number(int c, int r, double *v);
/* the cells in the app's record of CG100P.VAR (sheet.c packs its own state around them) */
#include "vars.h"
void sh_pack_cells(vpack_t *w);
bool sh_unpack_cells(vread_t *r);
/* V101SHEET2: "A1" or "A1:B3" (either corner first) */
bool sheet_parse_range(expr_t const *e, int *c0, int *r0, int *c1, int *r1);
/* V101SHEET2 (stat.c): the Setup tab, Statistics' forms on cells. stat_sheet_type: the type last
   chosen (0 Calculate, 1 Graph), -1 none yet. stat_sheet_run: until BACK goes back to the grid;
   true: HOME. The forms in the sheet's record: pack; unpack (false: not valid), then take. */
int stat_sheet_type(void);
bool stat_sheet_run(int type, void (*settings)(void (*behind)(void)));
void stat_sheet_pack(vpack_t *w);
bool stat_sheet_unpack(vread_t *r);
void stat_sheet_take(void);
void stat_sheet_reset(void);
void sh_ready(void);        /* the Cell functions registered with the evaluator */
extern bool sh_auto;        /* Settings > Auto Recalculation (settings.c's value) */
