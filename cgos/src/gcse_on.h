/* CG100+: true when the student is a GCSE one (My Subjects: GCSE Maths, no A-level Maths): a word or a row that only GCSE wants in a tool that
   A-level uses too asks here. By the CAS's pointer (cas.h, set in settings.c), so the CAS files can ask it on their own;
   the other files may as well ask board_gcse() (board.h). */
#ifndef GCSE_ON_H
#define GCSE_ON_H
#include "cas.h"
static inline bool gcse_on(void) { return cas_gcse && cas_gcse(); }
#endif
