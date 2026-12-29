/* CG100+: the science forms (Biology, Chemistry, Physics on HOME; + on only). One engine (sci.c) and one
   file of data per subject (sci_chem.c, sci_bio.c, sci_phys.c); sci_mr.c reads chemical formulae.
   GCSE Maths (sci_gcse.c) is a subject too, in one .inc file per area.

   HOW TO ADD A FORM
   1. In the subject's file write its fields, one line each: a letter (A-Z, a-z: the letter its equations use),
      the row's name in the QUESTION'S words, how the working writes it, its units, then what differs:

        static sci_field_t const density_f[] = {
            { 'M', "Mass", "m", SU_MASS, SF_POS },
            { 'V', "Volume", "V", SU_VOLCM, SF_POS },
            { 'D', "Density", "\xe6\x50", SU_DENS, SF_POS },
        };
      and its equations, a letter alone on the left, in the order a student works:
        static char const *const density_e[] = { "D=M/V", 0 };
      Any one quantity can be the unknown: the engine turns the equation round, says so in the working and
      follows a chain of equations (mass -> moles -> ratio -> concentration) by itself. A field nobody fills in is
      an answer, unless it is SF_STEP (then it is only a line of working).
   2. Add { "Density", "words a question uses", density_f, 3, density_e, .note = "..." } to a group of the subject.
      SCI_FORM() counts the fields. Menu, search, setup, units, significant figures, working: done.
   3. Add its cases to tests/sci_<subject>_cases.py (tests/scitest.py runs them from HOME).

   Units: a sci_unit_t list; the equations work in the one with k = 1, a = 0 (value = typed * k + a). Lists below;
   a subject's own go in its file. Units are chosen on the row with LEFT and RIGHT, each conversion is a line.
   Equations: + - * / ^ ( ) sqrt( log( ln( exp( abs( pi, sin( cos( tan( of degrees, sinr( cosr( of radians (each with
   its inverse, whatever the angle setting is), numbers, the letters. Nothing is found from inside an abs(): its sign isn't
   known, so a "?F:" equation has to say it. "C1:N=M/R" holds only while choice C is on its option 1 (0 the first). "?F:G=E" is used only if nothing else can go on and F is empty.
   An unknown that is in an equation twice is not solved for: write a second equation, or a calc.
   Choices: .opts = "First|Second" (their number is the value). .when/.on: the row shows while choice .when is on one of the
   options in the bit mask .on; a hidden row counts as its .def.
   A number that the question must give (a ratio) starts empty with SF_ASK; a choice with SF_ASK has "(choose)" first and is asked for.
   A % that may be given as a proportion has the units { "%", 1 }, { "(0 to 1)", 100 }: 1/4 is refused as a %, 0.74 % is questioned.
   A start the student may not notice has a .say; so has an SF_SOFT row whose usual value may be wrong ("One wire takes the whole load"):
   it is said only when the row was left empty and an answer used it.
   A value typed that no answer used is listed ("Not used"); a calc uses one by reading it with sci_v.
   Starting values: SF_DEF with .def (a constant or a usual ratio: SF_EXACT, not counted in the significant figures);
   SF_SOFT with .def and .ph: left empty it counts as .def ("(empty: none)"), used last, never an answer.

   A formula of the question's own (bounds of 2e/f): one SF_EXPR field, then SF_LETTER rows (sci_gcse_num.inc, Bounds).

   A form with more to it than equations has a calc: it reads the values (sci_has, sci_v, sci_opt, sci_num), writes the
   working (sci_line) and the answers (sci_ans) in mark-scheme order, or says in words why not (sci_fail), and may call
   sci_solve_eqs() for its equations. A form can have a table on top (grid); its cells: sci_cell, sci_num. See
   sci_chem.c: Kc, empirical formula.
   A row that takes an Mr or a formula has SF_MR: a whole Mr counts as at least 3 figures.
   In lines and names text is Casio codes; \1 a \2 b \2 draws a fraction, a \4 b \2 a power (SFRAC, SPOW).

   HOW TO ADD A SUBJECT
   Fill the subject's own file (sci_bio.c, sci_phys.c have an empty one ready): groups of forms in a sci_subject_t.
   A subject in a new file: a pack and a part of its own (docs/ARCHITECTURE.md), its row in sci.c's subj[], and its row in the
   list of subjects (subject.h says how): its icon on HOME, My Subjects and the searches follow from that.
   Then: tools/langpack.py --check (a new text needs its line in lang/xx.tsv or lang/same.txt) and scitest's line in tests/baseline.txt.

   A WRONG ANSWER IS THE WORST OUTCOME: give every field its limits (SF_POS, SF_GE0, SF_PCT); the engine refuses a value or
   a result outside them. If something can't be worked out, sci_fail() in plain words. */
#ifndef SCI_H
#define SCI_H
/* (a row of a form names only the fields it needs) */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "parts.h"
#ifndef M_PI
#define M_PI 3.14159265358979323846     /* the add-in's math.h is strict C: it has none */
#endif

#define SCI_MAX 512         /* forms of all the subjects together: what was typed is kept for each, HOME's search has a score for each */
#define SCI_NF 26           /* fields of a form */
#define SCI_ROWS 26         /* rows and columns of a form's table (over 15: it says so when it is full) */
#define SCI_COLS 4
#define SCI_NALG 8          /* SF_ALG fields of a form */
#define SCI_TXT 28          /* a typed value, with its 0 */

/* -3, -1 ... as units write them; the text of a fraction and a power in a line */
#define S_1 "\xe5\xcc\xe5\xc1"
#define S_2 "\xe5\xcc\xe5\xc2"
#define S_3 "\xe5\xcc\xe5\xc3"
#define S2 "\xe5\xc2"
#define S3 "\xe5\xc3"
#define S_X "\xa9"
#define S_DELTA "\xe5\x43"
#define SFRAC(a, b) "\1" a "\2" b "\2"
#define SPOW(a, b) a "\4" b "\2"

typedef struct { char const *name; double k, a; } sci_unit_t;       /* value in the equations = typed * k + a; ends { 0 } */

enum {  SF_POS = 1,         /* more than 0 */
        SF_GE0 = 2,         /* 0 or more */
        SF_PCT = 4,         /* 0 to 100 */
        SF_DEF = 8,         /* starts as .def */
        SF_SOFT = 16,       /* empty: counts as .def, when nothing else can go on */
        SF_EXACT = 32,      /* a count or a constant: not in the significant figures */
        SF_STEP = 64,       /* an answer only when nothing else is one */
        SF_MR = 128,        /* takes a chemical formula too (its Mr) */
        SF_DP2 = 256,       /* answered to 2 decimal places (pH) */
        SF_WHOLE = 512,     /* a whole number */
        SF_HIDE = 1024,     /* never on the form: a step of the working */
        SF_ASK = 16384,     /* a number from the question's equation: no answer until it is filled in, nothing is assumed */
        SF_IN = 2048,       /* only given, never an answer (the volume that a mass was worked out from) */
        SF_CNT = 4096,      /* a number of things: answered as a whole number (up to 7 figures) */
        SF_3 = 8192,        /* a constant of 3 figures: what comes from it has no more (6.63e-34) */
        SF_LOG = 32768,     /* a logarithm (dB): answered with 3 figures or more, 106 not 110 */
        SF_EXPR = 65536,    /* a calculation or formula as the question prints it (one a form): sci_ex, sci_ex_value */
        SF_LETTER = 131072,     /* a row for letter number .on of that formula, shown once it has one; "%c" in its name is the letter */
        SF_ALG = 262144,        /* algebra as printed, with letters, = < > and commas (SCI_NALG a form): sci_alg */
        SF_CAPS = 524288 };     /* with SF_ALG: a diagram's letters, drawn as capitals */

typedef struct {
    char sym;
    char const *name, *sh;          /* the row's name; as the working writes it */
    sci_unit_t const *units;        /* NULL: none */
    uint32_t flags;
    uint8_t unit;                   /* the unit it starts with */
    double def;
    char const *opts;               /* a choice: "One|Two" */
    char const *ph;                 /* grey, while it is empty */
    char when; uint8_t on;
    char const *say;                /* said by the answer when the value was used: "Readings counted: %s" */
    float lo, hi;                   /* what is usual, in the equations' unit: outside it "Check the unit" (both 0: sci.c's usual[] of its units) */
} sci_field_t;

/* a table's column: 'n' a measured number, 'x' an exact number (a count), 'f' a formula, 's' one of two sides (names
   "Reactant|Product") that OK changes, 't' any text, 'v' capital letters (a diagram's: OA) */
typedef struct {
    uint8_t rows, cols;
    char const *head[SCI_COLS];
    char kind[SCI_COLS + 1];
    char const *const *names;       /* fixed rows: their names; NULL: the rows filled and one more */
    char const *sides;
    char down;                      /* EXE goes to the row below, not to the next column */
    char more;                      /* the last column is there only while this choice is not on its first option */
} sci_grid_t;

typedef struct sci_form {
    char const *name;               /* 21 letters at most (the title) */
    char const *keys;               /* the words that find it */
    sci_field_t const *f;
    uint8_t nf;
    char const *const *eq;          /* ends with 0 */
    char const *note;               /* TOOLS > Notes: sentences split by | */
    bool (*calc)(void);             /* instead of the equations; false: sci_fail was called */
    sci_grid_t const *grid;
    void (*graph)(void);            /* TOOLS > Graph, on the result: draws it */
    char const *const *page;        /* no form: a table to read ("a\tb"; "#heading"); ends with 0 */
    int8_t arg;                     /* the calc's own */
    void (*sync)(void);             /* before the form is drawn or worked out: names its units after a choice (sci_bio.c) */
    bool exact;                     /* its answers are not rounded: no row Accuracy */
    bool lets;                      /* a number with one letter, 3a, may be typed: sci_typed has the letter, the calc reads it */
    char const *list;               /* a shorter name for its row in the topic's list, where the name is too long for the big letters: 18 at most */
} sci_form_t;
/* (fld no_f, an array of one empty field: a form with a table only) */
#define SCI_FORM(n, k, fld, e, ...) { .name = n, .keys = k, .f = fld, .nf = sizeof fld / sizeof *fld, .eq = e, __VA_ARGS__ }

typedef struct { char const *name; sci_form_t const *forms; uint8_t n; char const *list; } sci_group_t;       /* (list: as a form's) */
#define SCI_GROUP(n, a, ...) { n, a, sizeof a / sizeof *a, __VA_ARGS__ }
typedef struct {
    char const *name;
    sci_group_t const *groups;
    uint8_t ngroups;                /* 0: not listed yet */
    bool whole3;                    /* a whole number typed (64 beats, 4700 cm3) counts as at least 3 figures */
} sci_subject_t;
extern sci_subject_t const sci_gcse, sci_chem, sci_bio, sci_phys;
/* at the end of a subject's file: its forms' names and key words stay in the core (parts.h), and its notes and tables, packed, for the searches
   (notefind.h) */
#define SCI_KEEP(s) \
    PART_KEEP(s) = { &s, 1, sizeof s, .texts = 1, .text = { offsetof(sci_subject_t, name) }, .raw = 1 }; \
    PART_KEEP(s##_forms) = { &s, 1, sizeof s, .in = { { offsetof(sci_subject_t, groups), offsetof(sci_subject_t, ngroups), sizeof(sci_group_t) }, \
        { offsetof(sci_group_t, forms), offsetof(sci_group_t, n), sizeof(sci_form_t) } }, \
        .texts = 2, .text = { offsetof(sci_form_t, name), offsetof(sci_form_t, keys) } }; \
    PART_KEEP(s##_notes) = { &s, 1, sizeof s, .in = { { offsetof(sci_subject_t, groups), offsetof(sci_subject_t, ngroups), sizeof(sci_group_t) }, \
        { offsetof(sci_group_t, forms), offsetof(sci_group_t, n), sizeof(sci_form_t) } }, \
        .texts = 2, .text = { offsetof(sci_form_t, note), offsetof(sci_form_t, page) }, .raw = 2 }
/* forms that more than one subject lists (they are in sci.c: each subject is a part of its own) */
extern sci_field_t const sci_rf_f[3], sci_unc_f[11];
extern char const *const sci_rf_e[], *const sci_unc_e[];
bool sci_rf(void), sci_uncertain(void);

/* --- for a calc --------------------------------------------------------------------- */
bool sci_has(char sym);                     /* given (typed, or a starting value) */
double sci_v(char sym);                     /* its value in the equations' unit; NAN: not given (nor worked out) */
double sci_peek(char sym);                  /* the same, not counted as used */
void sci_set(char sym, double v);           /* worked out: sci_solve_eqs goes on from it */
int sci_opt(char sym);                      /* a choice */
extern int sci_table_sf;                    /* the figures of the next sci_ans(.., 0) come from: 1 the table alone, 2 its sum */
int sci_sf(char sym);                       /* the significant figures it was typed with (0: empty) */
char const *sci_typed(char sym);            /* the field's text as typed (a formula) */
char const *sci_sum(char sym);              /* what was typed, when it is a calculation (1000-700); else NULL */
char const *sci_ex(void);                   /* the SF_EXPR field, coded as sci_line's text ("" empty) */
int sci_letters(char *l);                   /* its letters in their order (l: 8 bytes, as drawn) */
char const *sci_alg(char sym);              /* an SF_ALG field, coded; "" empty */
bool sci_ascii(char const *coded, char *out, int size);     /* coded text as cas_parse takes it */
char const *sci_flat(char const *coded);    /* on one line, for an answer: (a+b)/c (the text stays for 2 calls) */
bool sci_ex_value(char const *coded, double const *v, double *out);     /* its value with the letters at v (NULL: none); false: none */
char const *sci_unit(char sym);             /* the unit picked on its row */
char const *sci_cell(int r, int c);         /* the table's cell as typed ("" empty); a side: "0" or "1" */
double sci_num(int r, int c);               /* its number, NAN empty */
void sci_line(char const *fmt, ...);        /* a line of working */
void sci_check(char const *fmt, ...);       /* a line between the answers and the working: what was counted or left out; "!..." (in .say too): above the answers */
/* an answer: sf 0: the least significant figures given (2 or more), else that many; -2: 2 decimal places */
#define SCI_PLAIN -99       /* sf: the value as it is, no 0s at its end (unless the row Accuracy says) */
void sci_ans(char const *name, double v, char const *unit, int sf);
void sci_ans_in(char sym, char const *name, double v);  /* v (in the equations' unit) in the unit picked on sym's row; name NULL: the row's */
void sci_doubt(char sym, double lo, double hi);     /* "Check the unit ... Is it in km?" above the answers, when the value is outside */
double sci_z(double v, double of);          /* v, or 0 when it is only the rounding of terms as large as of */
void sci_conv(char const *syms);            /* the lines that convert these rows' values ("uvs") */
void sci_ans_text(char const *name, char const *text);
extern bool sci_over;                      /* a text did not fit its buffer: the result is refused, never shown cut off */
bool sci_fail(char const *l1, char const *l2);      /* returns false */
bool sci_failed(void);                      /* sci_fail was called */
bool sci_solve_eqs(void);                   /* the form's equations, their lines and answers */
extern int sci_arg;                         /* the form's .arg */
/* v to sf significant figures (0: up to 5, no 0s at the end), as working writes it; the text stays for 8 calls */
char const *sci_n(double v, int sf);
char const *sci_unit_pow(char const *u, int p);     /* "mol dm-3" to the power p; "" for 0 */
/* a graph (.graph): the axes with their greatest values and names, then lines and dots in data units (yn NULL: a scale
   only, xn NULL: no axes); sci_tick: a mark with its number on the x-axis, the y-axis (NAN: none) */
void sci_axes(double x0, double x1, double y0, double y1, char const *xn, char const *yn);
void sci_tick(double x, double y);
void sci_plot(double x0, double y0, double x1, double y1, uint16_t c);
void sci_dot(double x, double y, uint16_t c);
void sci_ring(double x, double y, bool full);   /* a circle on a number line, open or filled */
void sci_note_at(double x, double y, char const *s);

/* --- chemical formulae (sci_mr.c) ----------------------------------------------------- */
#define SCI_MAXEL 12
typedef struct { uint8_t z[SCI_MAXEL]; double n[SCI_MAXEL]; int nel, charge; } sci_mol_t;
bool sci_formula(char const *s, sci_mol_t *m);      /* "CuSO4.5H2O", "MnO4^-"; false: not a formula */
double sci_ar(int z);                       /* AQA's periodic table, 1 decimal place */
char const *sci_el(int z);
double sci_mr(sci_mol_t const *m);
void sci_mr_sum(sci_mol_t const *m, char *out, int size);   /* "23.0+16.0+1.0" */
void sci_pretty(char const *s, char *out, int size);        /* with small numbers and charges */
char sci_auto_case(char const *s, int n, char c);           /* the letter c typed after s[0..n) */

/* --- units the subjects share ---------------------------------------------------------- */
extern sci_unit_t const SU_MASS[], SU_KG[], SU_VOL[], SU_VOLCM[], SU_M3[], SU_CONC[], SU_GDM[], SU_PRES[], SU_TEMP[], SU_ENERGY[],
    SU_KJ[], SU_TIME[], SU_LEN[], SU_MOL[], SU_DENS[], SU_PC[], SU_KJMOL[], SU_VOLT[], SU_HZ[], SU_SPEED[];

/* --- the screens ----------------------------------------------------------------------- */
typedef struct { char const *name, *keys; } sci_row_t;      /* a form as HOME's search needs it (sci.c, the index: copies) */
bool sci_run(sci_subject_t const *s);       /* its lists; true: HOME was pressed */
bool sci_note_page(char const *title, char const *note);      /* sentences divided by \037 */
int sci_list_pick(char const *const *names, int n, int *at);      /* HOME's Science cell: the subject's row, at too; -1 BACK, -2 HOME */
int sci_count(void);                        /* every form, for the searches */
int sci_first(sci_subject_t const *s);      /* the number of its first form */
sci_row_t const *sci_form(int i, sci_subject_t const **s);
bool sci_open(int i);                       /* form i of that list; true: HOME */
bool sci_open_at(int i, int line);          /* V200SUBJSEARCH: its notes, or the table it is, from that line on */
#endif
