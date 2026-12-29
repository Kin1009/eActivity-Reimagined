/* CG100+: what a Main Memory entry holds (memory.c: OK on it), read only. */
#pragma once
#include <stdbool.h>

enum { MV_ALPHA, MV_SETUP, MV_LFILE, MV_LIST, MV_MAT, MV_VCT, MV_SYSTEM, MV_FUNCS, MV_APP, MV_GFILE };
/* a: the list file (MV_LIST, MV_LFILE), the matrix (MV_MAT, MV_VCT), the app record (MV_APP) or the drawing
   (MV_GFILE); b: the list. status: the status bar's words. false: HOME was pressed */
bool memview_run(char const *title, char const *status, int kind, int a, int b);
