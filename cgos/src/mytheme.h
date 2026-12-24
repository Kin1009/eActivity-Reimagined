/* V110MYTHEME: custom themes: CG100P.THM and the editor (mytheme.c; theme.h has the themes themselves) */
#pragma once
#include <stdbool.h>
int mytheme_load(void);
/* what the last reading skipped, said once, over behind */
void mytheme_note(void (*behind)(void));
/* theme from edited (copy: a new one that starts as it). The theme saved, or -1; *home: left with HOME.
   The theme in use is the edited one after it: the caller sets the one wanted */
int mytheme_edit(int from, bool copy, bool *home, void (*behind)(void));
void mytheme_files(void);       /* the page that says what the file is */
bool mytheme_delete(int t, void (*behind)(void));
/* real screens for its Preview (home.c, sysapp.c) */
void home_preview(void) __attribute__((weak));       /* (tests/recurvalues.py links without home.c) */
void sys_preview(void);
