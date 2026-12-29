/* CGOS: System > Country (V200COUNTRY).

   On OS 02.20 the Country changes the order of HOME's apps (and the badge in HOME's status bar), the Catalog's
   categories and some of their lists, the Exam Modes offered (not CG100+'s), and a number in the Get Started page's
   QR code. Nothing else reads it: the OS's one function that gives it has no other callers. */
#ifndef COUNTRY_H
#define COUNTRY_H

#include <stdbool.h>
#include <stdint.h>

enum { CTRY_INT, CTRY_PT, CTRY_UK, CTRY_US, CTRY_COUNT };       /* System > Country's order */
extern uint8_t country_cur;

/* The country chosen in System > Country: kept in the OS too, when its RAM is as known */
void country_choose(int c);
void country_start(bool fresh);         /* after the settings are read (fresh: a new CG100+) */
bool country_os200(void);                /* V200KINFIX: OS 02.00: its HOME has no E-CON5 (home.c) */
#define ECON5 20                        /* its number in app_names */
bool home_has(int app);                 /* the app is on this OS's HOME */
int country_os_word(void);              /* the OS's own number: 0 International, 2, 4, 7; -1 unknown */

#endif
