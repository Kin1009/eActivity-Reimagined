/* V200SMOOTH: the one line drawer: thin lines with smooth edges, for every graph and drawing (Settings > Graph Lines).

   A curve is one path between ln_begin and ln_end. Its places are fractions of a pixel (a whole number is a pixel's middle).
   How much of each pixel the path covers is worked out for the whole path first, the most any piece of it covers, and
   only ln_end puts it on the page, once a pixel: no darker spots where pieces meet or a curve crosses itself.
       if(!ln_begin(PX0, PY0, PX1, PY1, colour, GT_NORMAL)) ... Casio's way ...;
       ln_move(x, y); ln_to(x, y); ...; ln_end();
   An edge is mixed from the line's colour and what is behind it, both in the theme's own colours (theme_blend). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Graph Lines is Smooth, and the + is on. Casio: every line as OS 02.20 draws it, pixel for pixel */
bool ln_smooth(void);
/* a path in colour c, inside the box (frame coordinates, ends included), in a Line Style (GT_NORMAL ...). False: Casio's
   lines are wanted, or there is no memory: draw them. ln_begin_raw: on a page already in the theme's colours */
bool ln_begin(int x0, int y0, int x1, int y1, uint16_t c, int style);
/* V210NOTES: ... smooth whatever Graph Lines says, for what is CG100+'s own; width: 256ths of a pixel; dash: 0, 1 dashes, 2 dots */
bool ln_begin_own(int x0, int y0, int x1, int y1, uint16_t c, int width, int dash);
bool ln_begin_raw(uint16_t *to, int x0, int y0, int x1, int y1, uint16_t c, int width);      /* width: 256ths of a pixel */
void ln_move(double x, double y);
void ln_to(double x, double y);
/* ... with the place in 256ths of a pixel (ln_256: +-30000 pixels at most), for what is worked out in whole numbers */
int ln_256(double v);
void ln_move8(int x, int y);
void ln_to8(int x, int y);
void ln_lift(void);                     /* the pen up, till the next ln_move, or ln_to, which then only goes there */
void ln_dot(double x, double y);        /* a round dot, of a Dot line's size (else as wide as the line) */
void ln_end(void);
void *ln_end_keep(void);                /* ... and what the path covered, for free() or: */
void ln_from(void const *kept, int dx, int dy);         /* after ln_begin with a box as large: that path, dx to the left and dy up; go on with it */
/* one straight line */
bool ln_line(int const box[4], double x0, double y0, double x1, double y1, uint16_t c, int style);
/* a filled round dot, radius r */
bool ln_disc(int const box[4], double cx, double cy, double r, uint16_t c);
/* in a path: an arc, joined to where the pen is */
void ln_arc_to(double cx, double cy, double r, double a0, double a1);
/* a whole circle or an arc (radians, anticlockwise), radius r */
bool ln_arc(int const box[4], double cx, double cy, double r, double a0, double a1, uint16_t c, int style);
/* what the drawer works with, for 3D Graph's lines too (g3d_draw.c: a line there is hidden by what is in front of it, so it can't be a path).
   t: ln_area's row for the line's slope, by the sine of its angle to the nearer axis, 22nds.
   ln_near: how much of a pixel is on the near side of an edge s away (256ths); ln_band: ... in a line, d from its middle; 0 to 255 */
extern uint8_t const ln_area[16][24];
static inline int ln_near(uint8_t const *t, int s)
{
    if(s >= 0) { s = (s + 4) >> 3; return s > 23 ? 255 : t[s]; }
    s = (4 - s) >> 3;
    return s > 23 ? 0 : 255 - t[s];
}
static inline int ln_band(uint8_t const *t, int half, int d) { return ln_near(t, half - d) + ln_near(t, half + d) - 255; }
enum { LN_OVER = 8, LN_WIDE = 16 };     /* style + LN_WIDE: a selected one's; + LN_OVER: drawn over the same line in another colour, whose edges it covers */
