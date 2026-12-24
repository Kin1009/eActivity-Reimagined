/* V1ONB: the welcome tour (onboard.c): six short pages that say what CG100+ is, the keys that
   matter, what 2.0.0 adds, how to get Casio's own calculator back, and a page of first choices. Shown once, the first time CG100+ starts after it is installed or
   updated to this tour's version (SI_WELCOME in CG100P.CFG); never with the extras off. Opened
   again from the Help page (OK) and from search ("welcome", "tour", "getting started"). */
#pragma once
#include <stdbool.h>

/* the tour's version: SI_WELCOME below it shows the tour at start (1: CG100+ 1.0.0) */
#define ONB_VERSION 1

/* the tour, then the flag set and saved; true when it was left with HOME */
bool onb_run(void);
/* main.c (and the simulator's HOME loop): the tour if this CG100+ has not shown it yet */
void onb_first_start(void);
