/* V200SNAP: the last screen, kept in RAM over a long off (keepscr.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void keep_screen(uint16_t const *frame, int place);     /* just before the OS's PowerOff: the panel's frame, 396 x 224;
                                               HOME's place (home.c) goes with it */
void *keep_spare(int size);                  /* that RAM, for a moment while CG100+ runs (stall.c); NULL: there is none */
void keep_forget(void);                     /* back at ON: the screen is still here */
bool keep_show(int *place);                 /* a start at power-on: puts it on the panel; false: there is none */

/* the packing itself (tests/v200snap_c): returns the words used, 0: no room; unpacking: false if it does not fit */
int keep_pack(uint16_t const *px, int w, int h, uint16_t *out, int max, uint32_t *sum);
bool keep_unpack(uint16_t const *in, int n, uint16_t *px, int w, int h);
