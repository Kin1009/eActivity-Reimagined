/* CG100+ (V110EDEXCEL): the exam boards (board.h) */
#include "board.h"
#include "os.h"
#include "settings.h"

#define OPENS ", a unit circle and the exact values. OK on a row with an arrow opens the screen that works it out. Exam Board in Calculate's SETTINGS changes the board."
board_t const boards[NBOARDS] = {
    [BOARD_AQA] = { "AQA", "Formulae", { 0 }, { SH_AQA_BOOK, SH_KNOW, SH_GCSE }, false, false,
        "Formulae: AQA's formulae booklet, what you must learn by heart, the GCSE sheet" OPENS },
    /* (what must be known and the GCSE sheet have the same content in both boards' documents: one text) */
    [BOARD_EDEXCEL] = { "Edexcel", "Formulae: Edexcel", { "Edexcel: Booklet", "Edexcel: Must Know", "Edexcel: GCSE" },
        { SH_EDX_BOOK, SH_KNOW, SH_GCSE }, true, true,
        "Formulae: Edexcel's formulae booklet and its statistical tables, what you must learn by heart, the GCSE sheet" OPENS },
};

board_t const *board(void) { return &boards[os_extras && set_v[SI_BOARD] < NBOARDS ? set_v[SI_BOARD] : 0]; }
