/* V110MYTHEME, V200ANIM: menu animations (menuanim.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* System > Display Settings > Opening Animations (SI_MENUANIM; it was called Menu Animations), Selector Animation (SI_SELANIM: 1 On) and
   Animation Speed (SI_ANIMSPEED) */
enum { ANIM_OFF, ANIM_SLIDE, ANIM_FADE, ANIM_ZOOM, ANIM_PUSH, ANIM_CRT, ANIM_STYLES };
enum { ANIM_FAST, ANIM_NORMAL, ANIM_RELAXED };

/* what the frame being drawn is: told by the screens' own calls */
void anim_clear(void);                              /* os_clear: a new screen */
void anim_status(void);                             /* os_status: a page's status bar */
void anim_view(void);                               /* a graph's window (gt_graph.c): zoom, pan and trace are no new screen */
void anim_line(void);                               /* a typed line whose cursor stands still (the search) */
void anim_popup(void);                              /* popup_dim: the screen behind a popup */
void anim_panel(int x0, int y0, int x1, int y1);    /* theme_popup_rect: the popup's panel */
void anim_tabs(void const *img);                    /* os_tabs: the tab bar's picture */
void anim_lit(int x0, int y0, int x1, int y1);      /* theme_sel_rect: what is lit */
void anim_home(int x0, int y0, int x1, int y1);     /* HOME's lit tile: an app grows out of it */
void anim_toggle(int x0, int y0, int x1, int y1, bool on);  /* a switch drawn there */
void anim_ring(int x0, int y0, int x1, int y1, int px);     /* the lit cell's frame, px thick (tables) */
void anim_card(int x0, int y0, int x1, int y1);     /* the lit card (cards.c): it glides as HOME's tile does */
void anim_shake(void);                              /* the popup being drawn is an error */
void anim_settle(int y0, int y1);                   /* rows y0-y1 have something new (an answer, search results) */
void anim_tick(void);                   /* what this frame adds is a tick: drawn from left to right */
void anim_back(void);                   /* OK, but it goes back a page: a choice was made */
void anim_turn(void);                   /* the next frame is another page, however little of it differs (two short texts) */
void anim_none(void);                               /* the next frame goes out as it is */

/* before the frame f (as the panel shows it) goes out whole: the short way to it. ANIM_CUT: a key ended a glide of
   the selector on its way: the panel keeps it there and f is not sent (the next frame carries on from there).
   ANIM_DONE (V200GLIDE, a held arrow's): the panel shows f now, and f is kept: nothing is left to send.
   ANIM_LATER: f is sent whole, and kept when the key wait has time for it (anim_wait): a held arrow's next repeat comes first.
   Only rows y0 to y1 can differ from the last frame */
enum { ANIM_SEND, ANIM_CUT, ANIM_DONE, ANIM_LATER };
int anim_frame(uint16_t const *f, int y0, int y1);
/* f is (being) sent: kept, as the frame the next one comes from. x0..y1: only this box of it changed */
void anim_keep(uint16_t const *f);
void anim_keep_box(int x0, int y0, int x1, int y1, uint16_t const *px, int stride);
/* a key wait begins: a glide a key cut short, and no frame came after it: finished */
bool anim_rows_ok(void);                            /* the rows that changed may be sent on their own (os_update_rows) */
void anim_wait(void);
void anim_key(void);                                /* a key came: what is drawn until the next wait is its doing */
bool anim_on(void);                                 /* either of the two */
bool anim_opens(void);                              /* Opening Animations: screens, menus, popups */
bool anim_glides(void);                             /* Selector Animation: the lit row, a list, a switch */
void anim_forget(void);                             /* what the panel shows is not the last frame any more */
void anim_free(void);                               /* the kept frame's memory given back (an off, a big calculation) */
int anim_held(void);                                /* bytes that anim_give would give back */
bool anim_at_home(void);                            /* HOME has been drawn for this frame */
bool anim_give(void);                               /* ... to a part that finds no memory: no steps until HOME. false: nothing given */

/* the display's (theme.c; the simulator's in sim.c). A box of the panel, its rows' pixels in order */
void anim_begin(int x0, int y0, int x1, int y1);
void anim_put(uint16_t const *px, int n);
void anim_end(void);
/* V200TEAR: the boxes from anim_group on are one picture, sent by anim_show() (anim_step and anim_until call it) in step with the panel's
   refresh. was: the frame the panel shows; fresh: no glide was cut short, it shows nothing else */
void anim_group(uint16_t const *was, bool fresh);
void anim_show(void);
void anim_ungroup(bool show);
void anim_stay(int y0, int y1);                     /* a key cut the steps short: rows y0-y1 as the panel has them are kept for the next ones */
void anim_step_free(void);
int anim_step_held(void);                           /* bytes */
void anim_note(int x0, int y, int n, uint16_t const *px);   /* pixels that went to the panel past anim_begin */
/* ... and what animstep.c needs of the panel: the memory for a step's picture (NULL: none), its rows sent (y and rows: whole fours), a box sent
   as it is written */
uint16_t *pan_alloc(void);
void pan_free(uint16_t *step);
void pan_wait(void);
void pan_rows(uint16_t const *step, int y, int rows);
void pan_begin(int x0, int y0, int x1, int y1);
void pan_put(uint16_t const *px, int n);
void pan_end(void);
#ifdef M2_HOST
extern int anim_sent;
#endif
#define ANIM_STEP_MS 16                             /* a refresh: more steps than that are never seen */
uint16_t const *anim_row(uint16_t const *f, int y); /* row y of the frame f, to be read */
void anim_step(char const *what, int dx, int dy);   /* a step is on the panel; small ones: until the next is due */
void anim_until(char const *what, int dx, int dy, uint32_t t);  /* the same, until cg_ms() is t, a key goes down or the held one goes up */
bool key_fresh_down(void);                          /* lib/keys.c: a key went down since the last key wait */
