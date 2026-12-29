/* V1ONB: the welcome tour (onboard.c): six short pages that say what CG100+ is, the keys that matter, what 2.0.0 adds, how to get
   Casio's own calculator back, and a page of settings in groups. Shown once, the first time CG100+ starts after it is installed
   (SI_WELCOME in CG100P.CFG); somebody who saw an earlier version's tour gets only what is new, once. Never with the extras off. Opened
   again from HOME's TOOLS, System > CG100+ and search ("welcome", "tour", "getting started"). */
#pragma once
#include <stdbool.h>

/* the tour's version, in SI_WELCOME. Below it something is shown at the start: 0 the tour; 1 (CG100+ 1.0) "What do you study?"
   alone, unless that was answered, which makes it a 2; 2 (or 1, answered) the settings alone, as what is new */
#define ONB_VERSION 3
#define ONB_STUDY 2

/* the tour, then the flag set and saved; true when it was left with HOME */
bool onb_run(void);
/* main.c (and the simulator's HOME loop): what this CG100+ has not shown yet */
void onb_first_start(void);

/* V200ONB: the settings' groups are System's own rows (sysapp.c, cg_all): a group's page (true: left with HOME), its name, what is in it */
#define SYS_TOUR_GROUPS 5
bool sys_tour_page(int g);
char const *sys_tour_name(int g);
void sys_tour_what(int g, char *s, int size);
void onb_group_keys(void);              /* the keys under such a page */
