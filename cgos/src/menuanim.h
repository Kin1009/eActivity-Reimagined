/* V110MYTHEME: menu animations (menuanim.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* what the frame being drawn is: told by the screens' own calls */
void anim_clear(void);                              /* os_clear: a new screen */
void anim_popup(void);                              /* popup_dim: the screen behind a popup */
void anim_panel(int x0, int y0, int x1, int y1);    /* theme_popup_rect: the popup's panel */
void anim_tabs(void const *img);                    /* os_tabs: the tab bar's picture */
/* before the frame f (as the panel shows it) goes out whole: the short slide to it, if this frame opens
   something; every other frame returns at once */
void anim_frame(uint16_t const *f);
bool anim_on(void);
/* the display's (theme.c; the simulator's in sim.c): screen x0..x1, y0..y1 from f, moved by dx, dy */
void anim_send(uint16_t const *f, int x0, int y0, int x1, int y1, int dx, int dy);
void anim_step(int dx, int dy);                     /* (simulator: a step is on the panel) */
bool key_fresh_down(void);                          /* lib/keys.c: a key went down since the last key wait */
