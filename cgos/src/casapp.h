/* V210CAS: CAS. The page is a document whose letters stay letters (doc.c, docs/documents.md); what works it out with giac, the menus by
   task and the list of commands are the part CGCAS.CGP (cw_*.c). doc_cas.c asks these; without the part CG100+'s own maths answers */
#ifndef CASAPP_H
#define CASAPP_H
#include <stdbool.h>
#include <stdint.h>
#include "subject.h"
#include "settings.h"
#include "math2d.h"
#include "doc_cas.h"

/* the number it has where the subjects have theirs (os_cur_subject, the app to open again after an off): behind all there can be */
#define CAS_PLACE NSJ_MAX
/* home.c */
bool cas_app_open(void) __attribute__((weak));      /* the app over HOME or its search: true: HOME was pressed (weak: tests link src/ without home.c) */
void cas_app_here(bool on) __attribute__((weak));   /* what asks which app is open is told */

/*--- V210CASUI: the CAS app is Calculate's screen (calc.c), its letters staying letters ---*/
extern bool cas_on;                                 /* it is the CAS's now */
#define CWD_LETTERS 29
typedef struct { uint8_t nargs, arg[4]; expr_t *e; } cas_def_t;     /* a letter's value, or (nargs) a function's rule and its letters; e NULL: just a letter */
extern cas_def_t *cas_defs;                         /* CWD_LETTERS of them (0-25 A-Z, 26 x, 27 theta, 28 r) */
extern uint8_t cas_assumed[CWD_LETTERS];
bool calc_cas(void);                                /* calc.c: the app. true: HOME was pressed */
enum { CL_OK, CL_SYNTAX, CL_MATH, CL_MEMORY, CL_STOP, CL_NONREAL };
typedef struct {
    int err;
    char why[72], note[72];
    cursor_t at;                                    /* CL_SYNTAX: where */
    bool said;                                      /* A=5, not 5->A */
    bool noans;                                     /* no value: "Done", "No solutions" */
    expr_t *show, *ans;                             /* the answer as it is written; what Ans is (NULL: the same) */
    expr_t *filled;                                 /* the line with Ans and the letters' values in it (NULL: it has none), for its Working */
} cas_line_t;
/* cw_calc.c: e worked out after an answer ans (NULL: none), letters given a value in cas_defs, assumptions in cas_assumed. Between work_begin() and work_end() */
bool cwd_line(expr_t const *e, expr_t const *ans, cas_line_t *o);
bool cwd_line_working(expr_t const *e, expr_t const *val);      /* the Working of such a line (filled, or as typed) and its answer, in cas_work_rows; false: there is none */
bool cwd_word(cursor_t *c);                         /* "(" after a command typed letter by letter: the command. false: no command */
bool cas_letters(cursor_t *c, void (*behind)(void));                /* cw_menu.c: VARIABLE: what the letters stand for */

/*--- the part's (cw_doc.c). as: what is assumed of each letter, CWD_LETTERS bytes, kept by who asks: the part may be closed between two calls ---*/
int cas_pages(bool open, void (*behind)(void), bool *home);        /* the pages HOME's icon made before V210CASUI (My files\\CAS.md, CAS 2.md): how many; open: the list of them */
bool cwd_assume(expr_t const *e, uint8_t *as, char *why);
bool cwd_work(expr_t const *e, int letter, uint8_t const *as, dcas_out_t *o);
bool cwd_working(expr_t const *e, int letter, uint8_t const *as);       /* CG100+'s own lines for the same sum, in cas_work_rows; false: it has none */
bool cwd_decimal(expr_t const *e, expr_t *out);     /* false: it is the same */
bool cwd_name(char const *t, int n);                /* a command's name, as it is spelled */
int cwd_call(expr_t const *e, int i, int *letters); /* dcas_call */

/*--- cw_menu.c ---*/
enum { CASM_NONE, CASM_TYPED, CASM_ASSUME };        /* ASSUME: what was typed belongs on a line "assume" */
int cas_menu(cursor_t *c, bool all, void (*behind)(void));          /* the menus by task, or (all) the list of commands; what is chosen is typed at c */
bool cas_hint(cursor_t const *c, int y0);           /* the command c is in, its arguments and an example: CAS_HINT_H rows from y0 of the frame; y0 < 0: is there one? */
#define CAS_HINT_H 42
#endif
