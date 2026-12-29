/* V103PERF: blit.h. The simulator's pictures are not packed, so tests/v103perftest.py compiles this file by itself and
   compares it with a loop that takes each pixel */
#include "blit.h"
#ifndef M2_HOST
#include "os.h"
#else
#define DWIDTH 396
#endif

typedef uint32_t __attribute__((may_alias)) two_t;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define TWO(a, b) ((uint32_t)(a) << 16 | (b))
#else
#define TWO(a, b) ((uint32_t)(b) << 16 | (a))
#endif

__attribute__((optimize("O2")))
void blit_p4(uint16_t *dst, uint8_t const *src, int stride, uint16_t const *pal, int w, int h)
{
    uint32_t same = 0, two = TWO(pal[0], pal[0]);       /* eight pixels of one colour, and what is stored for them */
    int byte = 0;
    uint32_t btwo = two;                                /* the last byte that was not in such a word, and its two pixels */
    for(; h > 0; h--, dst += DWIDTH, src += stride) {
        two_t *d = (two_t *)dst;
        uint8_t const *s = src;
        int n = w >> 1;
        while(n > 0) {
            if(!((uintptr_t)s & 3))
                while(n >= 4) {
                    uint32_t q = *(two_t const *)s;
                    if(q != same) {
                        if(q != (q & 15) * 0x11111111u) break;
                        same = q;
                        two = TWO(pal[q & 15], pal[q & 15]);
                    }
                    d[0] = two; d[1] = two; d[2] = two; d[3] = two;
                    d += 4; s += 4; n -= 4;
                }
            /* to the next word */
            for(int k = 4 - ((uintptr_t)s & 3); k > 0 && n > 0; k--, n--) {
                int b = *s++;
                if(b != byte) { byte = b; btwo = TWO(pal[b >> 4], pal[b & 15]); }
                *d++ = btwo;
            }
        }
        if(w & 1) *(uint16_t *)d = pal[*s >> 4];
    }
}

__attribute__((optimize("O2")))
void blit_p8(uint16_t *dst, uint8_t const *src, int stride, uint16_t const *pal, int w, int h)
{
    for(; h > 0; h--, dst += DWIDTH, src += stride) {
        uint16_t *p = dst;
        int8_t const *s = (int8_t const *)src;
        uint16_t const *c = pal + 128;
        int n = w;
        if(((uintptr_t)p & 2) && n) { *p++ = c[*s++]; n--; }
        two_t *d = (two_t *)p;
        for(; n >= 4; n -= 4, s += 4) {
            uint32_t v = c[s[0]], u = c[s[2]];
            *d++ = TWO(v, c[s[1]]);
            *d++ = TWO(u, c[s[3]]);
        }
        p = (uint16_t *)d;
        while(n-- > 0) *p++ = c[*s++];
    }
}

#ifndef M2_HOST
bool pic_quick(int x, int y, bopti_image_t const *img, int left, int top, int w, int h, int flags)
{
    if(flags != DIMAGE_NONE || w < 8 || x < 0 || y < 0 || left < 0 || top < 0 || h <= 0 || x + w > DWIDTH || y + h > DHEIGHT
       || left + w > img->width || top + h > img->height) return false;
    uint16_t *dst = gint_vram + DWIDTH * y + x;
    uint8_t const *src = (uint8_t const *)img->data + img->stride * top;
    if(img->format == IMAGE_P4_RGB565 && !((x | left) & 1)) blit_p4(dst, src + (left >> 1), img->stride, img->palette, w, h);
    else if(img->format == IMAGE_P8_RGB565) blit_p8(dst, src + left, img->stride, img->palette, w, h);
    else return false;
    return true;
}
#endif
