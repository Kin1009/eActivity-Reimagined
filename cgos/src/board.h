/* CG100+ (V110EDEXCEL): what follows the exam board of the maths a person takes. Which subjects and which boards those are is subject.h's
   list (V200SUBJ); here is one row for each kind of maths there is: what it lists, its sheets (tools/sheets.c), how it writes answers. AQA, the default, is
   CG100+ as it was. The GCSE rows are GCSE Higher (AQA 8300, Edexcel 1MA1): as AQA, but for what asks board_gcse() or board_fixes(). */
#ifndef BOARD_H
#define BOARD_H
#include <stdbool.h>
#include <stdint.h>

enum { BOARD_AQA, BOARD_EDEXCEL, BOARD_GCSE, BOARD_GCSE_EDX, NBOARDS };

/* tools/sheets.c's texts, in its order */
enum { SH_AQA_BOOK, SH_KNOW, SH_GCSE, SH_EDX_BOOK, /* (3 tables) */ SH_LDS = 7, SH_WORDS, SH_GCSE_KNOW };

typedef struct board {
    char const *name;
    char const *formulae;           /* Database > Formulae's title */
    char const *title[3];           /* its Booklet, Must Know and GCSE pages' titles; NULL: the row's own name */
    uint8_t sheet[3];               /* ... and their texts (SH_*) */
    uint8_t nrow, row[7];           /* Formulae's rows: dblearn.c's items, in this order */
    bool tables;                    /* the booklet has statistical tables */
    bool gcse;
    bool edx;                       /* answers as Pearson's mark schemes want them, and the types only it asks (x_solve.c) */
    char const *help;               /* Help's line about Formulae */
} board_t;

extern board_t const boards[NBOARDS];
board_t const *maths_board(void);   /* A-level Maths' (GCSE's while no A-level maths is taken; AQA with the extras off): lists, searches, Calculate */
board_t const *further_board(void); /* Further Maths' */
board_t const *board(void);         /* that of the question on the screen (subject_use) */
bool board_gcse(void);              /* the maths is GCSE Higher (false with the extras off) */
bool board_fixes(void);             /* Edexcel or GCSE: right where AQA's screens, pinned as they are, mislead */
#endif
