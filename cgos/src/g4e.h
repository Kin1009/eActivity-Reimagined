/* EACT1: .g4e, CG100+'s eActivity page file (docs/g4e.md): the page in memory, reading, writing.
   g4e.c has no drawing in it, and every length in a file is checked (sim --g4e-fuzz runs it on broken
   files under ASan). eact.c is the app. */
#ifndef G4E_H
#define G4E_H
#include "math2d.h"
#include <stdbool.h>
#include <stdint.h>

#define G4E_DIR       "EACT"
#define G4E_VERSION   1
#define G4E_HEAD      32
#define G4E_MAX       (1 << 20)        /* bytes of a file */
#define G4E_LINES     500
#define G4E_ITEMS     600              /* characters and templates of a line */
#define G4E_TITLE     32               /* characters of a page's title */
#define G4E_STITLE    24               /* ... of a strip's */
#define G4E_MEMO      120              /* ... of a memo */
#define G4E_PATH      48               /* a page's file with its folders */
#define G4E_NAME      8                /* a file name's letters, without .G4E */

/* the chunks (the type byte); a chunk of another type is kept as it is, and written back */
enum { G4_TITLE = 1, G4_TEXT, G4_CALC, G4_STOP, G4_PICTURE, G4_STRIP, G4_MEMO, G4_RICH };
/* G4_RICH (EACT4): a line of a note, a table, a drawing, code or an empty line, as its text (docs/g4e.md, "Notes"): in data. An eActivity
   from before keeps it as a chunk it doesn't know */
/* G4_TEXT: how the line looks */
enum { G4S_NORMAL, G4S_HEADING, G4S_BULLET, G4S_COUNT };

struct calc_ans;
struct cudb_piece;
typedef struct {
    uint8_t kind;                       /* G4_..., or the unknown chunk's type */
    uint8_t flags;                      /* the chunk's own flags (0; kept) */
    uint8_t style, colour;              /* text: G4S_..., 0 black or a popup_colours index + 1 */
    uint8_t app, size;                  /* strip: the app (eact.c); picture: its size in 16ths */
    expr_t *e;                          /* text, calculation */
    expr_t *res;                        /* calculation: the answer shown (NULL: not worked out) */
    char note[64];                      /* ... and the line under it (Casio text) */
    char title[2 * G4E_STITLE + 1];     /* strip */
    char *memo;                         /* NULL, or Casio text */
    uint8_t *data;                      /* strip: its records; picture: a page of a .CUI; unknown: all of it */
    uint32_t len;
    /* the app's */
    struct calc_ans *ans;
    struct cudb_piece *piece;           /* rich: laid out (NULL: not yet) */
    int16_t h;                          /* its height on the screen, 0: not measured */
} g4line_t;

typedef struct {
    char name[G4E_NAME + 1];            /* the file ("" none yet) */
    char title[2 * G4E_TITLE + 1];
    g4line_t **ln;
    int n, cap;
    int cur;                            /* the line the cursor was on */
    uint32_t saves;                     /* goes up with every save */
    bool dirty;
} g4page_t;

enum { G4E_OK, G4E_MISSING, G4E_NOT, G4E_NEWER, G4E_DAMAGED, G4E_MEMORY, G4E_FULL };

g4line_t *g4_line(int kind);                            /* a new one (NULL: no memory) */
void g4_line_free(g4line_t *l);
g4line_t *g4_line_copy(g4line_t const *l);
g4line_t *g4_rich(char const *s, int n);                 /* a G4_RICH of this text */
bool g4_insert(g4page_t *p, int at, g4line_t *l);       /* takes l; false: full (l is freed) */
g4line_t *g4_take(g4page_t *p, int at);                 /* out of the page, not freed */
void g4_page_free(g4page_t *p);

/* A file's bytes -> p (empty before). G4E_DAMAGED: p has the lines that could be read. */
int g4_parse(uint8_t const *b, uint32_t n, g4page_t *p);
/* p -> a file's bytes (malloc'd), NULL: no memory or over G4E_MAX */
uint8_t *g4_build(g4page_t const *p, uint32_t *n);

/* The folder the pages are read from and saved in: G4E_DIR, or one in it (EACT\VN\L9LY). Its name on the screen is in its TITLE.TXT */
extern char g4_dir[G4E_PATH - 13];
void g4_path(char *out, char const *name, char const *ext);      /* out: G4E_PATH */
int g4_load(char const *name, g4page_t *p);
/* Written as NAME.G4T, read back, then put in NAME.G4E's place: a save cut off anywhere leaves the page as
   it was before or as it is now. G4E_OK, G4E_FULL (the old file is as it was) or G4E_MEMORY. */
int g4_save(g4page_t *p);
/* After a save cut off: a whole NAME.G4T with no NAME.G4E takes its name, any other goes */
void g4_recover(void);
bool g4_name_new(char const *title, char *name);        /* an unused file name made from a title */
/* the title in a file's first bytes, no line read; false: not a page */
bool g4_peek(char const *name, char *title, int size);

/* text: UTF-8 in the file, Casio's characters in memory. A character the table lacks is
   U+100000 + its Casio code, so nothing typed is lost. */
int g4_utf8(uint16_t code, char *out);
int g4_put_text(expr_t *e, char const *s, int n);       /* UTF-8 at e's end; characters added */
#endif
