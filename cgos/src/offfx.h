/* V200SNAP: the power-off's picture: ready before it is asked for, and played at an even rate (offfx.c).

   A new effect is one off_effect_t: fill it in, and name it in off_chosen() (V200ANIM: offstyle.c). Nothing else knows what an effect
   draws. Its first picture and its tables are made ahead by prep(), while nobody presses a key. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    char const *name;
    int hold;           /* ms the first picture stays at least (its next frames are drawn meanwhile) */
    int ms;             /* all of it, hold included; the frame at ms is black, every pixel */
    bool live;          /* V200ANIM: the first picture is the screen as it is: nothing is sent for it */
    /* Step 0, 1, 2 ... a few ms each, until it says false: the first picture into first (396 x 224, black before
       step 0) and what else can be made ahead. It may stop after any step for a long time, or for good */
    bool (*prep)(uint16_t *first, int step);
    /* it starts now (prep is done). False: it can't (no memory): the first picture, then black */
    bool (*begin)(uint16_t const *first);
    /* the moment ms (hold <= ms <= its end, rising): into out only the rows that change from the frame before,
       rows[0] to rows[1] - 1 (both multiples of 4). 0: nothing changes */
    int (*frame)(int ms, uint16_t *out, int rows[2]);
    void (*end)(void);  /* prep's memory given back */
} off_effect_t;

extern off_effect_t const off_crt;      /* boot.c: CG100+'s mark, then an old TV's switch-off */

uint16_t *off_first_frame(void);        /* V200ANIM: the first picture's buffer, for the start's; the off makes its own again. NULL: no room */
/* The chosen effect from the settings page: as at an off, any key ends it. The caller draws its screen again */
void off_preview(void);
void start_preview(uint16_t const *f);

/* Something is left to make ahead; one step of it (a few ms). Dropped: the User Name changed */
bool off_prep_due(void);
void off_prep_step(void);
void off_prep_drop(void);

/* The first picture (or black, Power-off Effect Off) to the panel now: from the tick interrupt too. True: it is on
   its way, and nothing else reaches the panel until off_done() */
bool off_show_first(void);
bool off_showing(void);
uint32_t off_shown_at(void);            /* cg_ms() when it went out */
/* The rest of it, to black (shows the first picture if that has not been done). -1: played. Else a key ended it: -2
   ON, or with any (Auto Power Off) that key; the caller calls off_done() and draws its screen */
int off_play(bool any);
void off_black(void);                   /* black at once (a calculation that goes on and on) */
void off_done(void);                    /* the panel is the screen's again */

/* theme.c: around everything it sends to the panel. False: the off has the panel, send nothing */
bool off_panel_take(void);
void off_panel_give(void);
bool off_panel_busy(void);              /* V200POWER: a frame is on its way */
