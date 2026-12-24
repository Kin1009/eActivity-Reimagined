/* CG100+ (V110EDEXCEL): the exam board (Calculate > SETTINGS > Exam Board, the welcome tour) and what follows it.
   One table, a row per board: a new board is a row in board.c, its name in BOARD_LIST and its sheets in
   tools/sheets.c. AQA, the default, is CG100+ as it was. */
#ifndef BOARD_H
#define BOARD_H
#include <stdbool.h>
#include <stdint.h>

enum { BOARD_AQA, BOARD_EDEXCEL, NBOARDS };
#define BOARD_LIST "AQA\nEdexcel"           /* the names, in that order (settings.c's list) */

/* tools/sheets.c's texts, in its order */
enum { SH_AQA_BOOK, SH_KNOW, SH_GCSE, SH_EDX_BOOK, /* (3 tables) */ SH_LDS = 7, SH_WORDS };

typedef struct {
    char const *name;
    char const *formulae;           /* Database > Formulae's title */
    char const *title[3];           /* its Booklet, Must Know and GCSE pages' titles; NULL: the row's own name */
    uint8_t sheet[3];               /* ... and their texts (SH_*) */
    bool tables;                    /* the booklet has statistical tables */
    bool edx;                       /* answers as Pearson's mark schemes want them, and the types only it asks (x_solve.c) */
    char const *help;               /* Help's line about Formulae */
} board_t;

extern board_t const boards[NBOARDS];
board_t const *board(void);         /* the chosen one (AQA with the extras off) */
#endif
