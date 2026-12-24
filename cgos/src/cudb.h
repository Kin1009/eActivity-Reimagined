/* CG100+ (V1DB): people's own files in the Database app (Database > My files).
   The format is docs/cudb.md (version 1); the PC writes it (tools/cudb.py, the
   Casio Unlocked installer), the calculator only reads it and deletes entries.

   cudb_parse.c: the readers, with no drawing in them, every length checked (the
   fuzz test, sim --cudb-fuzz, runs them on broken files under ASan).
   cudb.c: the My files list, search, delete and the five viewers. */
#ifndef CUDB_H
#define CUDB_H

#include <stdbool.h>
#include <stdint.h>

#define CUDB_INDEX      "CUDB\\INDEX.TXT"
/* V101FILES: the folder people fill themselves (USB Flash, drag and drop); every file
   in it is listed, no index needed. \CUDB\ (Casio Unlocked 1.0.0) is still read. */
#define CUDB_DIR        "CUDB"
#define MYF_DIR         "My files"
#define CUDB_NAME       41              /* a file name and its NUL (lib FILE_NAME_MAX + 1) */
#define CUDB_LIST       400             /* entries listed: the indexes' and the folders' */
#define CUDB_FIND       250             /* entries read from one folder */
#define CUDB_PIC_W      768             /* a picture file is decoded to at most this */
#define CUDB_PIC_H      432
#define CUDB_VERSION    1
#define CUDB_MAX        200             /* entries read */
#define CUDB_INDEX_MAX  32768           /* bytes of INDEX.TXT */
#define CUDB_TITLE      40              /* characters of a title */
#define CUDB_NOTE_MAX   65536           /* bytes of a note or sheet shown */
#define CUDB_MATH_MAX   200             /* characters of one maths part */
#define CUDB_CSV_MAX    262144          /* bytes of a table */
#define CUDB_COLS       26
#define CUDB_ROWS       999             /* rows after the headings */
#define CUDB_CELL       14              /* characters shown of a cell */
#define CUDB_PAGES      999
#define CUDB_PAGE_W     2048
#define CUDB_PAGE_H     4096
#define CUDB_PAGE_MAX   (1 << 20)       /* bytes of row data of a page */
#define CUDB_FILE_MAX   (16 << 20)

enum { CT_NOTE, CT_SHEET, CT_TABLE, CT_IMAGE, CT_PDF, CT_UNKNOWN, CT_FILE };
/* V101FILES: how a file from a folder (not an index) opens */
enum { RAW_NONE,                        /* as its type: a note, sheet, table, .CUI */
       RAW_PIC,                         /* a picture file: cudb_img.c */
       RAW_PDF,                         /* a PDF: says it needs converting on a PC */
       RAW_OTHER,                       /* a file of another kind: says which kinds open */
       RAW_LONG,                        /* its name is too long to open (file_find_all cut 1) */
       RAW_WIDE };                      /* its name has a letter the calculator lacks (cut 2) */

typedef struct {
    uint8_t type;
    uint8_t where;                      /* V101FILES: 0 \CUDB\, 1 \My files\ */
    uint8_t raw;                        /* V101FILES: RAW_ */
    char file[CUDB_NAME];               /* "TRIG.MD", "Photo 3.jpg" */
    char title[2 * CUDB_TITLE + 1];     /* in Casio's characters (cudb_text) */
    int line;                           /* its line of INDEX.TXT, from 0; -1: none */
} cudb_entry_t;

/* V101FILES: a file found in a folder: its type and RAW_ (myfiles: any file is
   listed; else only the kinds an index can name), or -1 when it is not listed
   (hidden files: ".x", "._x" a Mac leaves, Thumbs.db, desktop.ini) */
int cudb_kind_of(char const *name, bool myfiles, int *raw);
/* its title: the name (Latin-1, as file_find_all gives it) without the extension,
   in Casio's characters, at most CUDB_TITLE characters */
void cudb_title_of(char const *name, char *out, int size);
/* titles in the order people expect: case ignored, numbers by value ("2" before "10") */
int cudb_natcmp(char const *a, char const *b);

/* INDEX.TXT: the entries (at most max), or CUDB_NOT_INDEX / CUDB_NEWER */
#define CUDB_NOT_INDEX  -1
#define CUDB_NEWER      -2
int cudb_index_parse(char const *b, int n, cudb_entry_t *out, int max);
/* INDEX.TXT without line 'line' (from 0) into out (size: n is enough); its length */
int cudb_index_drop(char const *b, int n, int line, char *out);

/* UTF-8 text (n bytes) -> Casio's characters for os_text, NUL-ended, at most size
   bytes with the NUL; a character the fonts lack is '?'. Returns the bytes of s used. */
int cudb_text(char const *s, int n, char *out, int size);
/* the bytes of the Casio character at s (1 or 2) */
int cudb_char_len(char const *s);
/* a title holds what (both Casio text): case ignored */
bool cudb_match(char const *title, char const *what);

//--- note / sheet: lines ----------------------------------------------------------

enum { ML_TEXT, ML_H1, ML_H2, ML_BULLET, ML_NUMBER, ML_QUOTE, ML_RULE, ML_GAP, ML_MATH };
/* one source line (s, n bytes, no line end): its kind and where its text starts
   (*body: bytes into s; for ML_NUMBER the "1." is kept in the text) */
int cudb_md_kind(char const *s, int n, bool sheet, int *body);
/* the lines of a buffer: offsets of each line's start, at most max; *count set.
   Line ends are LF, CR LF or CR. Returns false if there are more lines than max. */
bool cudb_lines(char const *b, int n, int32_t *start, int max, int *count);

/* A line's text cut into runs: plain, bold (**...**), maths ($...$, sheets only) */
enum { RUN_TEXT, RUN_BOLD, RUN_MATH };
typedef struct { uint8_t kind; int16_t at, len; } cudb_run_t;
int cudb_runs(char const *s, int n, bool sheet, cudb_run_t *out, int max);

/* A maths part (CG100+'s line form) -> a 2D expression; NULL if it cannot be read
   (cudb.c then draws the text). Builds with math2d (cudb.c). */
struct expr;
struct expr *cudb_math(char const *s, int n);

//--- table ------------------------------------------------------------------------

typedef struct {
    int rows, cols;                     /* rows: with the headings */
    bool cut;                           /* more rows or columns than shown */
    char sep;
    bool head;                          /* V110FILES: row 0 is the headings (false: a file Casio's CSV
                                           Save As wrote, numbers from its first line: the viewer heads
                                           its columns A, B, C ...) */
    bool dcomma;                        /* V110FILES: ';' between cells, so "2,5" is 2.5 (Casio's CSV
                                           Format: Semi-Colon, Decimal Separator Comma) */
    int32_t *row;                       /* offset of each row's first byte */
} cudb_csv_t;
/* scan b (n bytes): rows and columns; t->row malloc'd (cudb_csv_free) */
bool cudb_csv_scan(char const *b, int n, cudb_csv_t *t);
void cudb_csv_free(cudb_csv_t *t);
/* cell (r, c) unquoted into out (UTF-8 as in the file), at most size - 1 bytes; its length */
int cudb_csv_cell(char const *b, int n, cudb_csv_t const *t, int r, int c, char *out, int size);
/* a cell is a number as Statistics takes it */
bool cudb_number(char const *s, double *v);
/* V110FILES: ... in table t (a decimal comma read as the point when t's cells are split by ';') */
bool cudb_cell_number(cudb_csv_t const *t, char const *s, double *v);

//--- pictures (.CUI) --------------------------------------------------------------

/* the header: pages, or an error text in err */
int cudb_cui_pages(uint8_t const *h, int n, uint32_t filesize, char *err, int esize);
/* page p's offset (from the page table, its 4 bytes at t) */
typedef struct {
    int w, h;
    uint32_t len;                       /* bytes of row data */
    uint8_t *data;                      /* row offsets (4h) then the row data, malloc'd */
    uint16_t const *raw;                /* V101FILES: instead, w x h RGB565 pixels (a picture file) */
} cudb_page_t;
/* the 8 bytes of a page's head: false (and err) if out of the limits */
bool cudb_page_head(uint8_t const *b, uint32_t room, cudb_page_t *p, char *err, int esize);
/* check every row offset (after data is read): false and err if one is outside */
bool cudb_page_check(cudb_page_t const *p, char *err, int esize);
/* row y, pixels x0 .. x0 + w - 1 (RGB565) into out; a short row is white */
void cudb_row(cudb_page_t const *p, int y, int x0, int w, uint16_t *out);

//--- for eActivity's pages (cudb.c, EACT1) ---------------------------------------
bool cudb_run(void);                    /* the My Files list; true: HOME */
bool cudb_open_path(char const *path, char const *name, void (*behind)(void));   /* explorer.c */
void cudb_icon(int type, int x, int y, bool lit);
#define CUDB_PATH 64
int cudb_pictures(char (*title)[2 * CUDB_TITLE + 1], char (*path)[CUDB_PATH], int max);
uint8_t *cudb_picture(char const *path, uint32_t *len, char *why, int wsize);

#endif
