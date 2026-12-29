/* CG100+: the subjects a person takes, each with its exam board. The one list everything asks: the tour, HOME's icons, the searches,
   the boards of the maths (board.h).

   HOW TO ADD A SUBJECT, OR A BOARD
   1. A line at the end of the enum, before NSJ (the number is saved: never move one), and its row in subject.c's table: its names, its
      level, the boards that have something of their own in it, its part, what opens it, the words that find it.
   2. Its icon: a drawing in tools/mksubjects.py, in the enum's order (none: .cell stays NULL and HOME has no icon for it).
   3. Its part: docs/ARCHITECTURE.md. A science also has its forms (sci.h).
   A board is offered only where something follows it: a bit in .boards. A subject with one board says "Made for AQA" and asks nothing. */
#ifndef SUBJECT_H
#define SUBJECT_H
#include <stdbool.h>
#include <stdint.h>

enum { SJ_MATHS, SJ_FURTHER, SJ_BIO, SJ_CHEM, SJ_PHYS, SJ_CS, SJ_GCSE, NSJ };      /* (saved: SI_SUBJ + each; settings.h has room for NSJ_MAX) */
enum { BD_AQA, BD_EDEXCEL, BD_OCR, BD_MEI, BD_ALL, NBD };                          /* (saved) BD_ALL: every board's topics */
/* A setting's value: 0 the file has none (carried over at the start), 1 not taken, 2 + board */
#define SUBJ_NO 1
#define SUBJ_ON(b) (2 + (b))

typedef struct {
    char const *name;               /* "A-level Maths" */
    char const *key;                /* in CGSUBJ.TXT, the installer's answers (docs/PARTS-FORMAT.md) */
    char const *cell;               /* under its icon on HOME; NULL: it has none */
    char const *keys;               /* more words that find it */
    char const *file;               /* its part's */
    uint8_t boards;                 /* 1 << BD_*: those it follows. One: nothing to choose */
    bool gcse;                      /* its level; the others are A-levels */
    bool (*there)(void);            /* its part is on the calculator */
    bool (*run)(void);              /* its icon, its name in a search; true: HOME was pressed */
    char const *opens;              /* where run leads, in a search's row; NULL: its own screens */
} subject_t;
extern subject_t const subjects[NSJ];

bool subject_taken(int s);          /* ticked (the + on) */
bool subject_on(int s);             /* ... and on the calculator: what lists and searches show */
bool subject_shown(int s);          /* it has its place on HOME: ticked, or a science while no science is ticked (then all three are there) */
bool subject_maths(void);           /* A-level Maths is somebody's: taken, or Further Maths, which stands on it */
int subject_board(int s);           /* BD_* (AQA while it isn't taken) */
bool subject_choice(int s);         /* there is more than one */
void subject_set(int s, int board); /* taken with that board; -1: not taken */
char const *board_name(int b);

/* Whose question is on the screen: board() answers for it. Set while a Further Maths type is open; gives what it was */
int subject_use(int s);
int subject_in_use(void);

/* HOME's icons: the c'th of them is subject ..., how many */
int subject_cell(int c);
int subject_cells(void);

/* The page: System > CG100+ > My Subjects. true: HOME was pressed */
bool subject_page(void);
bool subject_page_at(int s);        /* ... with row s lit */
/* ... and as a page of the tour: its rows; a key of its own: true when it was one */
void subject_rows(int y0);
bool subject_key(int k, void (*behind)(void));
extern int subject_lit;             /* the lit row; NSJ: the tour's Next, below them */
extern bool subject_next;           /* there is one */

/* Settings: a file from before the list (board: its SI_BOARD, -1 it has none: CG100+ 1.0), the number older versions keep the board as */
void subject_carry(int board);
uint8_t subject_old_board(void);
/* "What do you study?" is asked once, by the installer or by the tour (onboard.c): it is answered now, and was it? */
void subject_answered(void);
bool subject_asked(void);
extern bool subject_moved;          /* a tick or a board was changed (whoever wants to know clears it) */
/* CGSUBJ.TXT, the installer's answers: taken over once; true: there were some. subject_take_done: the settings are saved, so the file goes */
bool subject_take(void);
bool subject_take_text(char const *t);
void subject_take_done(void);
extern bool subject_took;           /* it is due */
/* V210NOTES: its file of notes (notes.h), one name a subject */
extern char const *const notes_file[NSJ];
#endif
