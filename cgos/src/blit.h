/* V103PERF: pictures drawn quickly (blit.c). gint's own loops take each pixel by itself, about 9 instructions of it: a status bar and a tab bar were 4 ms
   of every screen. Most of a bar is one colour: 8 pixels of it are one comparison and four stores here.
   dst: the first pixel in a frame DWIDTH pixels wide; src: the byte of the first pixel of the first row, stride bytes from row to row; pal: the
   palette's colours; w x h pixels, all inside picture and screen */
#ifndef CGOS_BLIT_H
#define CGOS_BLIT_H
#include <stdint.h>
#include <stdbool.h>

/* 4 bits a pixel, high ones first; the first pixel is a byte's first; dst at a multiple of 4 */
void blit_p4(uint16_t *dst, uint8_t const *src, int stride, uint16_t const *pal, int w, int h);
/* 8 bits a pixel, a colour's number less 128 */
void blit_p8(uint16_t *dst, uint8_t const *src, int stride, uint16_t const *pal, int w, int h);

#endif
