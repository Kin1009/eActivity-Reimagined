/* V200CORE: the parts of CG100+ that are files of their own beside CGOS.g3a (docs/ARCHITECTURE.md; which files: PARTS in
   CMakeLists.txt). Code outside a part calls its functions by their names, as always: lib/coldlink.py put a small stub there that
   opens the part first. One that can't be opened (not installed, damaged ...) says so in a message, and the stub
   answers 0. What only shows (a list, a search) asks PART_THERE first and leaves out what isn't installed.
   Opening one reads storage, so the OS has the screen meanwhile: only at the start of something, and draw it all after.
   In the simulator the parts are in the program; SIM_NOPART=python,pyplus (names) hides them. */
#pragma once
#include <stdbool.h>
#include <stdlib.h>
#include "coldstr.h"

enum { PART_OK, PART_MISSING, PART_OTHER, PART_DAMAGED, PART_MEMORY };

typedef struct { late_t const *pack; char const *file, *title; int32_t at, len, zlen; uint32_t sum, users; uint8_t *vars, *vars_end; char const *name; } part_t;     /* (made by lib/coldlink.py) */

int part_open_(late_t const *p, char const *name);      /* PART_OK, or why not */
bool part_is_open_(late_t const *p);                    /* now, without a look at storage */
bool part_need(late_t const *p);                        /* what a stub calls, through part_need_at (the pack by its done word) */
bool part_need_at(int32_t *done);
bool part_uses(late_t const *p, int more);              /* LATE() of a part: 1 its tables are in use from here, -1 no longer; false: not an open part */
void part_forget_(late_t const *p);                     /* calls into it that never return: a stopped script's */
/* PART_OPEN with a message when it can't: "Can't open Python", why. A stub does the same. false: it isn't open */
bool part_ready_(late_t const *p, char const *name, void (*behind)(void));
char const *part_why(int why);                          /* the message's second line */
/* A damaged one: "A-level Maths is damaged", and what to do */
#define PART_REPAIR "Repair it with Casio Unlocked"
extern bool part_told;                                  /* it was said, and no key waited for since: what follows from it is not shown (parts.c) */
/* For what is only an extra to something else (an exact form beside a decimal): opened if it can be, and nothing said if not */
bool part_quiet_(late_t const *p, char const *name);
int part_state_(late_t const *p, char const *name);     /* PART_OK, or why it wouldn't open */
/* Is its file there? One look at storage, kept until parts_look_again(): for lists and searches, which leave out what isn't installed */
bool part_there_(late_t const *p, char const *name);
void parts_look_again(void);                            /* files may have come or gone (a cable, the Memory app) */
void parts_files_changed(void);                         /* they have: look for every part again (HOME, after Memory or a computer) */
/* The files are ".CG...CGP", which Memory's Hide Hidden Files hides. A calculator that was set up before has them without the
   dot, and those are used as they are: of the two, the one with this mark (8 bytes at 0x10), else whichever is there */
char const *part_path(char const *file, char const *mark);
bool solve_off(void);                                   /* + on and Question's part (CGMATHS) not in storage: its menu rows are grey */

/* What the core has of a part that is closed or not installed: the texts of one of its tables (names and key words, for the lists and
   searches). In the part's file, next to the table:
       PART_KEEP(forms) = { forms, N, sizeof *forms, .texts = 1, .text = { offsetof(form_t, name) } };
   and in the core PART_KEPT(forms)->text[i]. lib/coldlink.py copies them when it links, so there is no second list to look after */
typedef struct {
    void const *at;                                     /* a table: */
    uint16_t n, size;                                   /* its rows, and the bytes of one */
    struct { uint16_t ptr, cnt, size; } in[2];          /* a row that has a table of its own: where its address is, where its number of rows
                                                           (one byte), and the bytes of one of those; size 0: it has none */
    uint16_t texts, text[2];                            /* the texts to keep of each (inner) row, by where their addresses are */
    uint16_t raw;                                       /* 1: the rows themselves too, their texts the kept ones; 2: PART_TEXTS, below */
} part_keep_t;
typedef struct { int32_t n; char const *const *text; void const *raw; } part_kept_t;     /* n rows, texts for each ("" for none) */

/* Memory wanted for something else: parts that nothing is running in are closed until size bytes are free (or none is left) */
void parts_make_room(uint32_t size);
void *parts_alloc(uint32_t size);                       /* the same, and the block (kfree it); NULL: there is no more */
extern uint32_t parts_turn;                             /* counts openings: who was used last */
void giac_file_again(void);                             /* it may have come: look the next time */
bool giac_file_there(void);                             /* giac's file (giac_run.h) is there: part_there_ of the part that runs in place */
/* V200REAL: for memroom.c (a malloc that would fail does the same by itself) and for the error log */
bool parts_close_one(void);                             /* the one used least recently that nothing runs in; false: there is none */
bool parts_spare_room(uint32_t size);                   /* MEMKEEP: idle parts are closed until there is a block of so many bytes, nothing else is given up */
uint32_t parts_idle(void);                              /* the bytes that would free */
int parts_missed(char *t, int size);                    /* V200SELFTEST: asked for since the start and not there: how many, their titles */
int parts_open_names(char *t, int size);                /* the files' titles of those that are open, and " (in use)" */
/* malloc, and if there is no memory left, parts that are only open go first (V200SMOOTH: with all of them open, the symbolic maths found
   no 300 KB: "Memory ERROR" on a plain question) */
static inline void *part_malloc(size_t size)
{
    void *p = malloc(size);
#ifdef __sh__                                           /* (on a PC there are no parts, and the CAS's test programs are built without parts.c) */
    if(!p) { parts_make_room((uint32_t)size); p = malloc(size); }
#endif
    return p;
}

#if defined CG_COLD || defined CG_LATE_TEST
#define PART_OPEN(name) ({ extern late_t const late_##name; part_open_(&late_##name, #name); })
#define PART_IS_OPEN(name) ({ extern late_t const late_##name; part_is_open_(&late_##name); })
#define PART_FORGET(name) ({ extern late_t const late_##name; part_forget_(&late_##name); })
#define PART_READY(name, behind) ({ extern late_t const late_##name; part_ready_(&late_##name, #name, behind); })
#define PART_THERE(name) ({ extern late_t const late_##name; part_there_(&late_##name, #name); })
#define PART_QUIET(name) ({ extern late_t const late_##name; part_quiet_(&late_##name, #name); })
#define PART_STATE(name) ({ extern late_t const late_##name; part_state_(&late_##name, #name); })
#define PART_WHY(name) part_why(PART_STATE(name))
#else
#define PART_OPEN(name) part_open_(NULL, #name)
#define PART_IS_OPEN(name) (part_open_(NULL, #name) == PART_OK)
#define PART_FORGET(name) part_forget_(NULL)
#define PART_READY(name, behind) part_ready_(NULL, #name, behind)
#define PART_THERE(name) part_there_(NULL, #name)
#define PART_QUIET(name) (part_open_(NULL, #name) == PART_OK)
#define PART_STATE(name) part_open_(NULL, #name)
#define PART_WHY(name) part_why(PART_STATE(name))
#endif
/* V200SUBJSEARCH: long texts of a closed part (its notes), packed in the core until something looks inside them. In the part's file a PART_KEEP
   with .raw = 2: its first text is a text, its second a table of lines that ends with 0. Here they are all of them, a row's behind the row's
   before it, each with its 0 and the lines of one joined by newlines; free it. NULL: no memory */
#if defined CG_COLD
char *part_texts(part_kept_t const *k, int *len);
#define PART_TEXTS(name, len) ({ extern part_kept_t const part_kept_##name; part_texts(&part_kept_##name, len); })
#else
char *part_texts(part_keep_t const *k, int *len);
#define PART_TEXTS(name, len) ({ extern part_keep_t const part_keep_##name; part_texts(&part_keep_##name, len); })
#endif
#define PART_KEEP(name) extern part_keep_t const part_keep_##name; part_keep_t const part_keep_##name
#if defined CG_COLD
#define PART_KEPT(name) ({ extern part_kept_t const part_kept_##name; &part_kept_##name; })
#else
part_kept_t const *part_kept(part_keep_t const *k);               /* (all in the program: read from the table itself) */
#define PART_KEPT(name) ({ extern part_keep_t const part_keep_##name; static part_kept_t const *k_; k_ ? k_ : (k_ = part_kept(&part_keep_##name)); })
#endif
