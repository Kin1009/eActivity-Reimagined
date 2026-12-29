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
#define CUDB_FIND       256             /* entries read from one folder: 250 files, and the OS's own "." and ".." (V200NOTEFIND) */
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
    int place;                          /* CRITSUBJECTSFIX: how far down its note was left (My files is open: cudb.c) */
    int place_at;                       /* V200FONT: the byte that was at the top, and the letters' height then: another size since moves the rows */
    uint8_t place_high;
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

/* V200CHARS: the character at s (n bytes left, 1 at least) as people see it: with the accents after it, a joined emoji whole.
   Its Casio characters in out, *k bytes of them (0 to 3; not NUL-ended); an empty box for one there is no picture of. The bytes
   it takes. Whatever goes through a user's text a character at a time (a cursor, DEL, a line's end) uses this */
int cudb_next(char const *s, int n, char out[4], int *k);
/* UTF-8 text (n bytes) -> Casio's characters for os_text, NUL-ended, at most size
   bytes with the NUL. Returns the bytes of s used. */
int cudb_text(char const *s, int n, char *out, int size);
/* the bytes of the Casio character at s (1 or 2) */
int cudb_char_len(char const *s);
/* a Casio text without its last character */
void cudb_chop(char *s);
/* a Casio text with plain letters for what the keys can't type: "eleve", "O2", "theta" (sorting, HOME's search) */
void cudb_plain(char const *s, char *out, int size);
/* a file's text at s starts with word, capitals and accents alike */
bool cudb_here(char const *s, int n, char const *word);

//--- V200NOTEFIND: words in titles and in the files --------------------------------

/* What is looked for: its words, folded: small letters, no accents, a dash a space, an apostrophe nothing, and what the
   keys can't type as they are said (theta, pi, x2 for x squared). Titles, lines and what is typed are folded alike.
   Every word has to be there, in any order; inside a longer word counts */
#define CUDB_WHAT       72              /* what is typed, and its NUL */
typedef struct {
    char s[2 * CUDB_WHAT];              /* the words with one space between */
    int len, n;                         /* its length; the words (32 at most) */
    uint8_t at[32], wlen[32];
} cudb_query_t;
/* false: no word in it */
bool cudb_query(char const *what, cudb_query_t *q);
uint32_t cudb_all(cudb_query_t const *q);   /* a bit for each word */
uint32_t cudb_has(char const *title, cudb_query_t const *q);    /* those that stand in a Casio text */
bool cudb_match(char const *title, char const *what);

/* A Casio text's next match from byte i on: its first byte and *end, or -1 (a line of the list, a cell) */
int cudb_mark(char const *t, int i, cudb_query_t const *q, int *end);

/* The words looked for in a file, read a piece at a time: the memory is the same for every length */
typedef struct {
    int (*read)(void *ctx, int at, char *buf, int n);   /* the bytes read (fewer: the end) */
    bool (*stop)(void);                 /* asked at every piece: true gives up */
    void *ctx;
    char buf[16384];
    char fold[2100];
    uint16_t from[2100];
} cudb_scan_t;
enum { CS_NONE, CS_FOUND, CS_STOPPED };
#define CUDB_LINE 96
/* have: the words its title has. CS_FOUND: every other word is in it; *at: the best line's first match, line: that line,
   from a little before the match, in Casio's characters. As far as the viewers show a file */
int cudb_scan(cudb_scan_t *s, int type, cudb_query_t const *q, uint32_t have, int32_t *at, char line[CUDB_LINE]);

/* Every place in an open file, in order. A note or sheet: the words together as typed, or if they stand together nowhere,
   each of them (all: only when every word is there); at: the first byte. The count, -1: no memory */
typedef struct { int32_t at, len; } cudb_hit_t;
int cudb_hits(char const *b, int n, int type, cudb_query_t const *q, bool all, cudb_hit_t **out);

//--- note / sheet: lines ----------------------------------------------------------

enum { ML_TEXT, ML_H1, ML_H2, ML_BULLET, ML_NUMBER, ML_QUOTE, ML_RULE, ML_GAP, ML_MATH,
       ML_TICK, ML_CROSS, ML_TERM, ML_LINK, ML_BLOCK };         /* V210NOTES: only in a subject's notes (docs/NOTES.md); a drawing (nfig.h) in any note */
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
/* EACT4: what reads it instead of the line form (eActivity's note lines: latex_expr); NULL: the line form */
extern struct expr *(*cudb_math_as)(char const *s, int n);

/* V210NOTES: a subject's note on this page (docs/NOTES.md). text: malloc'd, given back here; its lines for other boards are gone already.
   at: the byte to open at, or -1: where p says it was left. A link's target ("form:Half-Life"), "HOME", "find" (CATALOG: the search over all of them), or NULL: BACK */
typedef struct { int32_t y; int16_t lit; bool cover; } cudb_place_t;
char const *cudb_view_text(char *text, int n, char const *title, int at, cudb_place_t *p);

/* EACT4: one line of such a note, a table, a drawing or lines of code, on a page of eActivity's: the same letters, places and keys, its
   formulas in LaTeX (latex.h). NULL: no memory */
#define CUDB_LINK 160
typedef struct cudb_piece cudb_piece_t;
cudb_piece_t *cudb_piece_open(char const *s, int n);
void cudb_piece_close(cudb_piece_t *p);
int cudb_piece_high(cudb_piece_t *p);
void cudb_piece_draw(cudb_piece_t *p, int y, int last, bool lit);       /* from row y of the frame, none under row last */
enum { CP_NO, CP_TAKEN, CP_LINK };                                      /* (CP_LINK: OK on a link; where it goes is in to) */
int cudb_piece_key(cudb_piece_t *p, int k, char to[CUDB_LINK]);
int cudb_piece_does(cudb_piece_t const *p);                             /* CP_LINK: it is one; CP_TAKEN: keys change it */
void cudb_piece_cover(cudb_piece_t *p, bool on);                        /* "Cover the Answers"; show: the next one comes out, false: none is covered */
bool cudb_piece_show(cudb_piece_t *p);
/* what in it can't be read (at most 39 bytes), for whoever typed it: a formula's command, a drawing's line. false: nothing. It draws on the
   screen: draw that again */
bool cudb_piece_wrong(cudb_piece_t *p, char why[40]);
int cudb_piece_ms(cudb_piece_t *p);                                     /* it moves: the time to its next picture, 0: it stands */
void cudb_piece_tick(cudb_piece_t *p, int ms, int y, int last);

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
/* V200NOTEFIND: the cells that have the words (all in one cell, or if none has, any of them; all: as cudb_hits):
   at is 32 * row + column */
int cudb_csv_hits(char const *b, int n, cudb_csv_t const *t, cudb_query_t const *q, bool all, cudb_hit_t **out);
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
