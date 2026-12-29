/* V210DOC: live documents: notes of My files (.md) with lines that are worked out. docs/documents.md is the format.

   doc_text.c  a formula as text and back, nothing lost on the way
   doc_calc.c  the lines: what each one is, what it needs, in which order they are worked out
   doc.c       the page: drawing, keys, menus, saving
   All of it is a part (CGDOCS.CGP). A document is an ordinary note: without the part My files shows it as text. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "os.h"
#include "math2d.h"
#include "eval.h"
#include "cudb_img.h"
#include "settings.h"
#include "parts.h"

/* they are shown at all: a part of the experimental CAS, Off by default (settings.h, SI_CASHOME) */
#define DOCS_ON (PART_THERE(docs) && set_v[SI_CASHOME] == 1)

#define DOC_MAX     65536               /* bytes of a document */
#define DOC_LINE    1000                /* ... of a line that is worked out */

//--- doc.c, for the rest of CG100+ -------------------------------------------------------------
/* The note at path (.md) as a page that can be worked on, from byte at on. False: BACK, true: HOME */
bool doc_open(char const *path, int at);
/* My files > TOOLS > New document: asked for, written, opened. 0: nothing was made, 1: it was, 2: ... and left with HOME */
int doc_new(void (*behind)(void));
/* a new CAS page: the same answers (the CAS icon of HOME, with what it needs checked) */
int doc_new_cas(void (*behind)(void));
/* Calculate > TOOLS > Copy to Document */
void doc_add(expr_t const *e, void (*behind)(void));

//--- docfile.c, in the core ---------------------------------------------------------------------
int df_size(char const *path);
int df_read(char const *path, char *b, int n);
int df_save(char const *path, char const *b, int n);    /* explorer.h, fx_save */
int df_find(char const *pattern, file_find_t *f, int max);
void df_mkdir(char const *path);
int df_picture(char const *path, int w, int h, cimg_t *img);     /* CI_OK ..., -1: there is none */

//--- doc_text.c --------------------------------------------------------------------------------
expr_t *dt_parse(char const *s, int n);                 /* NULL: it can't be read (or no memory) */
int dt_text(expr_t const *e, char *out, int size);      /* its length, or -1: no room */
uint16_t dt_cat_code(char const *name);                 /* the Catalog's item of that name, "factor("; 0: it has none */
bool dt_same(expr_t const *a, expr_t const *b);

//--- doc_calc.c --------------------------------------------------------------------------------
enum { DL_TEXT, DL_SUM, DL_DEF, DL_FN, DL_SOLVE, DL_GRAPH, DL_TABLE, DL_IF, DL_ANGLE, DL_BAD, DL_PIC, DL_CAS, DL_ASSUME };
enum { AS_AUTO, AS_DEC, AS_SF, AS_DP };
#define DOC_FNS  4                      /* functions of a graph or table */
#define DOC_ROOTS 8
#define DOC_ROWS 101
#define DOC_PTS  123                    /* a graph's places along x, 3 pixels apart */

typedef struct {
    uint8_t kind, as, asn;
    bool dec;                           /* a decimal was typed, here or in what it needs: the answer is one too */
    bool yes, relation, rel;            /* a comparison: true. rel: the line has a sign of one (solved on a CAS page, then relation is false) */
    expr_t *e;                          /* the formula as typed: v=u+at, f(x)=x^2 */
    expr_t *r[3];                       /* from, to, step */
    char *t[2];                         /* DL_IF's two texts; DL_BAD: [0] why */
    int16_t name, param;                /* the name it gives a value to; a function's, graph's or table's letter; -1: none */
    int16_t want;                       /* solve ... for: the letter written, or -1 */
    int rhs;                            /* the first item after name= */
    int16_t *dep;                       /* the names it needs, and the line each is from (-1: none) */
    int32_t *from;
    int ndep;
    int nfn;
    /* the answer */
    bool ok;
    char why[72];                       /* no answer: why, in plain words */
    value_t v;
    expr_t *res[DOC_ROOTS];             /* as it is shown */
    int nres;
    bool more;                          /* ... and there are more answers than are kept */
    bool sym;                           /* it has letters in it, or is no number: v isn't set */
    expr_t *val;                        /* a CAS page: the answer itself, to go on with (res may be rounded) */
    char note[72];                      /* a line under it, or "" */
    double lo, hi, step, y0, y1;
    double *tab;                        /* graph: DOC_PTS for each function; table: x, f, g ... row by row */
    int rows;
    uint32_t in, out;                   /* what it was worked out from; changes when its answer does */
} live_t;

typedef struct {
    char *s;                            /* the line as it stands in the file, no line end */
    live_t *l;                          /* NULL: text */
    int h;                              /* its height on the page, 0: not measured */
} dline_t;

typedef struct {
    dline_t *ln;
    int n, cap;
    bool cas;                           /* a CAS page (= letters): exact, a letter without a value stays a letter (doc_cas.h) */
    bool rad;                           /* the document's own angle unit: degrees unless a line says = radians */
} doc_t;

/* A line read (s is taken, malloc'd); false: no memory */
bool dc_read(dline_t *d, char *s);
void dc_free_line(dline_t *d);
/* Everything that depends on something new is worked out again; the count, or -1: stopped with AC */
int dc_update(doc_t *d);
/* f number k of graph or table line i at x; the names have to be set: dc_begin(d, i) ... dc_end() */
bool dc_begin(doc_t *d, int i);
double dc_at(int k, double x);
expr_t *dc_fn(int k);                                   /* ... as a formula in x and the letters lent (the caller's) */
void dc_end(void);
bool dc_working(doc_t *d, int i);                       /* a CAS page: CG100+'s own lines for line i, in cas_work_rows (cas.h) */
/* a name as text: V1, x, theta's sign */
void dc_name_text(int name, char *out);
int dc_name_at(expr_t const *e, int i, int *len);       /* the name at item i, or -1 */
/* v to n significant figures or decimal places, zeros kept: 0.0250 */
void dc_rounded(double v, int as, int n, char *out, int size);
