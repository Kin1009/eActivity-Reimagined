/* CG100+: Computer Science (AQA A-level 7517): Computer Science on HOME, and Base-N > TOOLS for the number tools.

   A tool is a setup form (rows of what the question gives) and a run function that writes the result: the answer, then the
   working as a mark scheme has it. cs.c has the screens; each topic is a file of its own (x_basen.c, cs_bool.c, cs_prog.c,
   cs_algo.c, cs_theory.c, cs_net.c, cs_facts.c) that ends in a cs_topic_t. To add a tool: a cs_field_t list, a run function
   and a line in its topic; HOME's search finds it by its name and keys. A new topic: also a line in cs.c's list and in compsci.c's.

   Nothing here is needed by any other part of CG100+: the functions under "Called from outside" are the only way in, and what
   a tool works with is on the heap while it is open (static RAM is short). The subject is a part of its own, kept in storage
   (CGCS.CGP, docs/ARCHITECTURE.md); compsci.c is what the core has of it. */
#ifndef CS_H
#define CS_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "parts.h"
/* a tool leaves out what it does not use (no form, no list of words): that is NULL */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#define CS_NF 8                 /* rows of a form, CF_PROG's lines not counted */
#define CS_VLEN 64              /* a typed row */
#define CS_LINES 40             /* CF_PROG: lines, and their length */
#define CS_LLEN 40
#define CS_LW 37                /* characters a line of working holds */

enum {
    CF_TEXT,                    /* digits, A-F on their Base-N keys, - and . */
    CF_NUM,
    CF_CHOICE,                  /* opts: "one|two|three" */
    CF_WORD,                    /* anything: lists, names, expressions */
    CF_BOOL,                    /* a Boolean expression: A-F on their keys, + - x / for OR NOT AND XOR */
    CF_PROG,                    /* the last field: lines, one more as each is filled */
    CF_NODES,                   /* names of nodes: the letters come without ALPHA */
    CF_SHEET,                   /* a table with an editor of its own (dm_sheet.c), the same one in every tool that has it */
};
/* V200DISC: a table typed once and used by several tools: arcs, distances, activities, a pay-off matrix */
enum { SK_ROWS, SK_SYM, SK_GRID };      /* a row for each arc, activity...; the same names both ways, (r,c) = (c,r); rows and columns named apart */
typedef struct {
    char const *name;           /* the editor's title */
    uint8_t id, kind, rows, cols;       /* id: which table (SH_...); the most rows and columns */
    char const *heads;          /* SK_ROWS: "LFrom|LTo|NLength" (L letters, W letters with commas, N number, S sign); SK_GRID: "A|X", the first names */
    char const *one, *many;     /* "arc", "arcs" */
    char const *labels;         /* SK_ROWS: what stands before the rows; NULL: their numbers */
} cs_sheet_t;
typedef struct { char const *label; uint8_t kind; char const *opts; char const *def; cs_sheet_t const *sheet; uint8_t share; } cs_field_t;     /* share: a choice kept for all the tools with this number */
typedef struct {
    char const *name;           /* in the list */
    char const *title;          /* on its screens */
    char const *keys;           /* more words HOME's search finds it by */
    int nf;                     /* 0: a page of facts, no form */
    cs_field_t const *f;
    bool (*run)(void);          /* false: cs_err was called */
    bool (*shown)(int i);       /* NULL: every row */
    char const *(*label)(int i);
    char const *example;        /* TOOLS > Example: the rows' values split by ; (a choice as its number, lines by newlines) */
    char const *words;          /* OK on a typed row: what to pick from, split by | ("shown\ttyped" types another text than it shows; \x1f is a | to type) */
    char const *xtt, *frac;     /* what the x and the fraction key type in CF_WORD and CF_PROG */
    char const *hint;           /* under the title's right end */
    char const *list;           /* a shorter name for its row, where the name is too long for the big letters: 18 at most */
    char const *page;           /* cs_facts.c's: the text run writes */
} cs_tool_t;
typedef struct { char const *name; int n; cs_tool_t const *t; char const *list; } cs_topic_t;

/* What a run function reads: row i as typed, the choice of row i, the lines of the CF_PROG row */
char const *cs_txt(int i);
int cs_opt(int i);
int cs_nlines(void);
char const *cs_page(void);                              /* the tool's .page */
char const *cs_line(int k);
bool cs_int(char const *s, long *v);                    /* a whole number, all of s */
int cs_list(char const *s, char (*out)[20], int max);   /* "7, 3,12" to its items; -1: too many, or one too long */

/* What it writes. In a text: CS_BAR ... CS_END has a bar over it (NOT); the signs below are drawn */
#define CS_BAR "\x01"
#define CS_END "\x02"
#define CS_XOR "\x03"
#define CS_DOT "\x04"
#define CS_SPC "\x05"            /* the blank of a Turing machine's tape */
#define CS_INF "\x07"            /* infinity */
#define CS_ARROW "\xe6\x91"
#define CS_MINUS "\x87"
#define CS_CUP "\xe6\xc3"
#define CS_CAP "\xe6\xc4"
#define CS_IN "\xe6\xbd"
#define CS_AND "\xe6\xcf"
void cs_num(char *t, int size, double v);                /* six figures; 1.2x10^-5, not 1.2e-05 */
void cs_say(char const *fmt, ...) __attribute__((format(printf, 1, 2)));
void cs_note(char const *fmt, ...) __attribute__((format(printf, 1, 2)));      /* blue */
void cs_answer(char const *fmt, ...) __attribute__((format(printf, 1, 2)));
void cs_working(void);
void cs_put(int kind, char const *s);                   /* one line as it is: 0 a letter a cell and not wrapped (code, columns of digits), 1 blue, 2 answer */
void cs_row(char const *lab, char const *bits, int width);
bool cs_err(char const *l1, char const *l2);            /* returns false */
/* A table with its lines drawn: the heads, then every cell from left to right; cs_tab_end sets the widths and writes it */
void cs_tab(int cols);
void cs_cell(char const *fmt, ...) __attribute__((format(printf, 1, 2)));
void cs_tab_end(void);
/* V200DISC: a drawing among the lines, h pixels high (at most 270) and 370 wide; colours: */
enum { PC_BLACK, PC_BLUE, PC_RED, PC_GREEN, PC_GREY, PC_FILL };
void cs_pic(int h);
void cs_pline(int x0, int y0, int x1, int y1, int c);
void cs_prect(int x0, int y0, int x1, int y1, int c);
void cs_ptext(int x, int y, int c, char const *fmt, ...) __attribute__((format(printf, 4, 5)));      /* 10 pixels a letter, 16 high */
void cs_pic_end(void);
/* V200DISC, dm_sheet.c: what a table holds (""; also past its end), how many rows and columns are in use, a row's or column's name */
char const *cs_cellat(cs_sheet_t const *s, int r, int c);
void cs_size(cs_sheet_t const *s, int *r, int *c);
char const *cs_rname(cs_sheet_t const *s, int r);
char const *cs_cname(cs_sheet_t const *s, int c);
void cs_sheet_fill(cs_sheet_t const *s, char const *v, int n);      /* "A:B:5/A:C:7"; a grid may begin with its names: "=A:B:C/" or "=A:B|X:Y/"; n < 0: emptied */
void cs_sheet_text(cs_sheet_t const *s, char *out, int size);
int cs_sheet_bytes(cs_sheet_t const *s);                    /* all of a table as bytes, for Undo */
void cs_sheet_save(cs_sheet_t const *s, uint8_t *to);
void cs_sheet_load(cs_sheet_t const *s, uint8_t const *from);
void cs_lock(bool on);                                      /* letters without ALPHA, or not */
bool cs_sheet_edit(cs_sheet_t const *s);                    /* true: HOME */
char cs_typed_char(int k, int mod, int kind);
void *cs_mem(int size);         /* zeroed, freed when the run is over; NULL: no memory (cs_err was called) */

#define CS_APP(s, k, ...) do { if((k) < (int)sizeof(s) - 1) { (k) += snprintf((s) + (k), sizeof(s) - (k), __VA_ARGS__); \
    if((k) > (int)sizeof(s) - 1) (k) = (int)sizeof(s) - 1; } } while(0)

/* cs_bool.c: a typed expression with its bars, for the form */
void cs_bool_show(char const *typed, char *out, int size);

/* The end of a topic's file: its tools' names and key words stay in the core, for the lists and searches */
#define CS_KEEP(topic) PART_KEEP(topic) = { tools, sizeof tools / sizeof *tools, sizeof *tools, .texts = 2, .text = { offsetof(cs_tool_t, name), offsetof(cs_tool_t, keys) } }
extern cs_topic_t const cs_basen, cs_boolean, cs_trace, cs_algo, cs_data, cs_theory, cs_net, cs_facts;
/* V200DISC: Further Maths, Discrete (AQA 7367/3D, 7366/2D): the second subject of these screens (dm.h) */
extern cs_topic_t const dm_graphs, dm_nets, dm_flows, dm_paths, dm_lp, dm_games, dm_more;

/* V200DISC: a second subject on these screens: its part calls these two with its topics; nothing of it is kept after them */
typedef struct { char const *title; cs_topic_t const *const *topic; int n; } cs_subject_t;
bool cs_run_for(cs_subject_t const *s);                 /* its topics, their tools; true: HOME */
bool cs_open_for(cs_subject_t const *s, int i);         /* the i-th of its tools */
extern cs_subject_t const dm_subject;                   /* dm.c */
bool dm_run(void);                                      /* Solve a Question > Further: Discrete; true: HOME */
bool dm_open_tool(int i);
bool dm_there(void);                                    /* (core) both parts are installed */

/* Called from outside (the next four are in the core, compsci.c: cs_count is 0 while the part isn't installed) */
int cs_count(void);
char const *cs_subject(int i);                          /* "Computer Science" or "Discrete" */
char const *cs_name(int i, char const **keys);
bool cs_is_cpp(int i);                                   /* (core) a C++ page (cs_cpp.c) */
bool cs_term(char const *q);                              /* HOME's search: words that mean nothing in A-level Maths (small letters): the tools go first */
bool cs_run(void);                                      /* its icon on HOME; true: HOME was pressed */
bool cs_open_any(int i);                                /* (core) HOME's search: the i-th of all the tools, Discrete's behind Computer Science's */
bool cs_open_tool(int i);                               /* the i-th of Computer Science's */
bool cs_open_at(int i, int line);                       /* V200SUBJSEARCH: a page of facts, from that line of its text on */
int cs_facts_first(void);                               /* (core) the number of the first of those */
bool cs_numbers(void (*behind)(void));                  /* Base-N > TOOLS: the number tools as a popup */
bool cs_harness(void);                                  /* tests: SIM_CSTOOL="name" or "name;value;value..." */
#endif
