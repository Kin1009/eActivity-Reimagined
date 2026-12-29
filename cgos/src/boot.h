/* BOOT1/BOOT3: the mark at rest, and CG100+'s power-off (boot.c) */
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* the mark at rest (the C, the wordmark, the glow, on black), drawn whole into
   gint_vram, in the brand's colours */
void boot_still(void);

/* V110FIXES: the calculator's User Name on the picture (owner.c), a bit a pixel, white: NULL none.
   Bytes only: the OS hook's payload carries one (offhook.c) */
#define OWNER_X 150
#define OWNER_Y 180
#define OWNER_W 232
#define OWNER_H 36
typedef struct {
    uint8_t x0, x1, pad[2];     /* the columns used: OWNER_X + [x0, x1) */
    uint8_t bits[OWNER_H][OWNER_W / 8];
} boot_owner_t;
extern boot_owner_t const *boot_owner;

/* BOOT3: the power-off (Sayer, 9 Dec: "the still image, and then a crt close,
   like the power off on old tvs, but red"): the screen cuts to the mark at
   rest, it is held, then it squashes to a line, the line shrinks to a dot,
   the dot fades, black. */
#define OFF_FRAME_MS  16        /* a frame a tick (OS_TICK_MS): 62.5 a second */
#define OFF_HOLD_MS   176       /* the still (V200SNAP: was 300, which felt like waiting; the first moving frames are
                                   drawn meanwhile: they take twice as long to draw as they are shown) */
#define OFF_SQUASH_MS 140       /* the picture to a line */
#define OFF_BEAT_MS   0         /* the line (V200SNAP: was 48: a stop between two movements) */
#define OFF_SHRINK_MS 144       /* the line to a dot */
#define OFF_DOT_MS    320       /* the dot lingers and fades */
#define OFF_MS (OFF_HOLD_MS + OFF_SQUASH_MS + OFF_BEAT_MS + OFF_SHRINK_MS + OFF_DOT_MS)

/* off_begin(still): the still (as boot_still drew it) is read from there.
   Then off_frame(ms, out, rows) for ms = 0 .. OFF_MS, rising: draws that
   moment into out (a whole panel, 396 x 224), only the rows that change from
   the frame before; returns 1 and those rows [rows[0], rows[1]) (4 at a
   time), or 0 when nothing changes. The first call is the still, whole (all
   rows: the panel showed the screen); at OFF_MS out is black, every pixel.
   off_begin takes 87 KB for its tables (false: none to be had), off_end
   gives them back. */
bool off_begin(uint16_t const *still);
void off_end(void);
bool boot_still_step(uint16_t *first, int step);     /* V200ANIM: the still, a few rows a step; false: done */
int off_frame(int ms, uint16_t *out, int rows[2]);

/* Played by offfx.c (off_play), from its table of effects. */
