/* CG100+ (EACT4): LaTeX maths <-> a 2D expression, for eActivity's note lines (docs/g4e.md, "Notes"). */
#pragma once
#include <stdbool.h>
#include "math2d.h"

#define LATEX_MAX 800                   /* bytes of one formula */
/* n bytes of LaTeX, as between $ signs; NULL: it can't be read, and latex_why says at what ("\foo", or "" for a bracket left open) */
expr_t *latex_expr(char const *s, int n);
extern char latex_why[24];
/* ... and back: at most size - 1 bytes, NUL-ended. false: it did not fit */
bool latex_write(expr_t const *e, char *out, int size);
/* the signs by group, for a page of them to pick from: sign i of group g as Casio text, and its name (NULL: it has none, it's typed as it is); its UTF-8 back; NULL: no more */
enum { LX_GREEK, LX_OPS, LX_SETS, LX_ARROWS, LX_MORE, LX_RAISED, LX_GROUPS };
char const *latex_sign(int g, int i, char casio[4], char const **name);
char const *latex_utf8(uint16_t code);  /* a sign's UTF-8, NULL: not one of these */
int latex_cli(void);                    /* the simulator's: --latex, --latex-write */
