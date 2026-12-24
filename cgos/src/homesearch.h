/* V110SEARCH: HOME's search (CATALOG on HOME), one list for everything.
   It is Calculate's search (catalog.c: catalog_search, search_fill, the same scores and order) with
   catalog_home set: besides Catalog items, topic screens and settings it lists what only HOME can open:
   every app, Equation / Distribution / Statistics screens, the Formula Solver forms, Solve a Question's
   types, the Periodic Table's elements by name, symbol or number, the physical constants, My files
   by name, Help. OK opens the screen, BACK comes back to the list, HOME goes HOME.

   Other jobs add their screens here: a row in hs_rows[] (homesearch.c) with its label ("Name  Where"),
   the words a student would type for it, and how it opens (a kind below, or a new kind and its case in
   hs_open). Rows are listed in table order among rows that match equally well. */
#ifndef HOMESEARCH_H
#define HOMESEARCH_H
#include <stdbool.h>
#include <stdint.h>

enum { HS_APP,          /* a: the app (apps.h, HOME order) */
       HS_DIST,         /* a: Distribution's type (distmath.h D_*), its Setup */
       HS_XDIST,        /* a: Distribution's CG100+ row (xq_dist) */
       HS_STAT,         /* Statistics: a ST_CALC (list editor, b the calculation) or ST_TEST (its form, b the test) */
       HS_EQN,          /* a: Equation's type 0 Simultaneous, 1 Polynomial, 2 Solver */
       HS_XEQ,          /* a: Equation's CG100+ type (xq_run) */
       HS_FORM,         /* a: the Formula Solver's form (x_formula.h) */
       HS_FMENU,        /* the Formula Solver's menu */
       HS_FREEBODY,     /* the Formula Solver's Free Body */
       HS_G3D,          /* V110G3D: 3D Graph, at a template (a: Line, Plane, Sphere, Cylinder, Cone) */
       HS_CALCF,        /* Calculate's TOOLS form a, row b (xq_calc_form; an answer OK'd goes to Calculate) */
       HS_DB,           /* a: 1 the Physical Constants, 2 eActivity (My files is a row of it) */
       HS_LINK,         /* Link */
       HS_HELP,         /* Calculate's Help page */
       HS_FIN };        /* Financial's calculation a (fin.h FM_*), its Setup */
#define HSF_OVERRIDE 1  /* not listed itself: what catalog.c's topic row of the same label opens from HOME */
#define HSF_AQA 2       /* (documentation only) */

typedef struct { char const *label, *keys; uint8_t kind, flags; int8_t a, b; } hs_row_t;
extern hs_row_t const hs_rows[];
extern int const hs_nrows;
/* the row that a topic screen of catalog.c opens from HOME (HSF_OVERRIDE), or -1 */
int hs_override(char const *label);

/* the generated rows */
int hs_elements(void);                  /* 118, or 0 without the OS's element data */
char const *hs_elem_name(int n);        /* 1..118: "Iron" */
char const *hs_elem_sym(int n);         /* "Fe" */
#define HS_NCONST 39
char const *hs_const_name(int i);       /* 0..38, Database's order */
char const *hs_const_keys(int i);
int hs_files(void);                     /* My files: how many (read once a search) */
char const *hs_file_title(int i);
void hs_files_forget(void);             /* the search is closed: the list is read again next time */

/* AQA's words a student types for a thing the index calls otherwise: the words to search for instead */
char const *hs_synonym(char const *w);

/* Edexcel only: a question's words and the rows that come first for them (homesearch.c: how each is read).
   words: each entry's, each ending in a new line (a \0 inside would keep the text out of the packed strings); its rows:
   a type of Solve a Question, from HS_EDX_LABEL the row hs_edx_label[] names, or HS_EDX_NONE */
enum { HS_EDX_LABEL = 160, HS_EDX_NONE = 255 };
extern char const *const hs_edx_words;
extern uint8_t const hs_edx_rows[][3];
extern char const *const hs_edx_label[];

/* open: 0 back to the list, 1 HOME was pressed, 2 CG100+ is to close (System's exit) */
enum { HS_BACK, HS_HOME, HS_QUIT };
#define HOME_ADDIN_PICK 2000           /* catalog_home_exit: + an add-in of HOME's (home.c turns it into HOME_ADDIN + n) */
extern bool catalog_home;               /* catalog.c: set by calc_search for one search (HOME's) */
extern int catalog_home_exit;           /* catalog.c: -1, or what home_run is to return (HOME_EXIT, HOME_ADDIN_PICK + i) */
int home_addins(void);                  /* home.c: the add-ins on HOME, and their names */
char const *home_addin_name(int i);
int hs_open(int row, void (*behind)(void));
void hs_card_set(char const *l1, char const *l2, char const *l3);
int hs_card_key(void);      /* -1 no card; else the key that closed the card */
int hs_key(void);           /* an app's next key, the card first: -1 a key closed it (draw again), BACK or HOME closed it, or key_wait() */
int hs_open_elem(int n);
int hs_open_const(int i);
int hs_open_file(int i);

/* home.c: app a opened from the search, as main.c's loop opens one (os_from_search set while it runs) */
int home_eact(void) __attribute__((weak));
int home_open_app(int a) __attribute__((weak));     /* (weak: tests link src/ without home.c) */
extern bool os_from_search;     /* an app opened by HOME's search: BACK where it opened leaves it */

/* the apps' own entry points (each sets where the app opens; home_open_app then runs it) */
void dist_preset(int d);
void stat_preset(int st, int which);
void eq_preset(int t);
void fin_preset(int m);                 /* fin.c: Financial opens at calculation m's Setup; BACK there leaves it */
void db_preset(int what, int arg);      /* app 11: what 0 the Periodic Table at element arg, 1 the constants at arg, -1 none */
bool db_elem_open(int n);               /* dbtable.c: the element's page; true: HOME */
bool db_const_open(int i);              /* dbconst.c: the constant lit in its list; true: HOME */
int cudb_search_titles(char ***titles); /* cudb.c: every My files title (Casio text), one malloc'd block; the count */
bool cudb_open_title(char const *title);/* cudb.c: that file opened in its viewer; true: HOME */
#endif
