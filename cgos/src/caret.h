/* V200CARET: the typing cursor's looks (caret.c): System > Display Settings > Cursor */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* the saved numbers: only append */
enum { CARET_OFF, CARET_SLOW, CARET_MEDIUM, CARET_FAST, CARET_SPEEDS };                     /* SI_CARET: Smooth Cursor */
enum { BLINK_CASIO, BLINK_FADE, BLINK_PULSE, BLINK_SOLID, BLINK_COUNT };                    /* SI_CARETBLINK */
enum { SHAPE_CASIO, SHAPE_THIN, SHAPE_BLOCK, SHAPE_OUTLINE, SHAPE_UNDERLINE, SHAPE_COUNT }; /* SI_CARETSHAPE */

/* (the tests' harnesses link math2d.c and keywait.c without caret.c) */
#ifdef M2_HOST
#define CARET_FN __attribute__((weak))
#define CARET(f) if(f) f
#define CARET_GET(f, none) (f ? f() : (none))
#else
#define CARET_FN
#define CARET(f) f
#define CARET_GET(f, none) f()
#endif

int caret_shape(void) CARET_FN;         /* the shape a text cursor has now */
bool caret_smooth(void) CARET_FN;       /* it glides */
int caret_blink_style(void) CARET_FN;

/* The way to the display (theme.c, the simulator's in sim.c). The frame f, finished and in the panel's colours, is about to go
   out: if the cursor glides, f has it where it was until caret_restore(). NULL: not a frame a glide can start from */
void caret_frame(uint16_t *f) CARET_FN;
void caret_frame_part(uint16_t *f, int y0, int y1, int x0, int x1) CARET_FN;     /* ... when only these rows and columns go out */
void caret_restore(void) CARET_FN;      /* f (and VRAM) as they were drawn */
bool caret_away(void) CARET_FN;         /* a key ended a glide: the panel has the cursor on its way still */

/* The key waits (keywait.c, sim.c) */
void caret_wait(void) CARET_FN;         /* one begins */
int caret_next(void) CARET_FN;          /* ms to the glide's next step, -1: no glide */
void caret_step(void) CARET_FN;
void caret_pause(void) CARET_FN;        /* the wait ends without a key: what is drawn now is drawn on the finished frame */
void caret_key(void) CARET_FN;          /* a key: the cursor is where it belongs, whole */
int caret_blink_left(int ms) CARET_FN;  /* ms since it was drawn or last typed at: how long until it looks different (a day: never) */
void caret_blink(int ms) CARET_FN;      /* ... and as it looks then, on the panel */
extern bool caret_demo;                 /* the Cursor page: it blinks in key_wait_timeout too */

void panel_done(void);                  /* theme.c, sim.c: the frame on its way to the panel is there */
int theme_cursor_side(void);            /* theme.c: columns a theme draws beside the cursor (Femboy's heart), its place looked at again */
#ifdef M2_HOST
void caret_shown(int x, int y, int w, int h, int level) __attribute__((weak));   /* sim.c: a step is on the panel */
#endif
