/* CG100+ (V101FILES): pictures as a computer or a phone saves them, read on the
   calculator: PNG, baseline JPEG, BMP (docs/cudb.md "My files").

   Everything is decoded as it is read, in pieces, and scaled down on the way to
   at most maxw x maxh (the picture's shape kept), so a 12-megapixel photo needs
   only the small picture's memory and a few row buffers. JPEGs are scaled in the
   DCT (1/2, 1/4, 1/8: an 8 x 8 block gives 4 x 4, 2 x 2 or 1 pixel), the rest by
   averaging. A JPEG's EXIF orientation is applied (phones save portraits turned).

   Every buffer is on the heap while a picture is decoded (the giac build has
   almost no static RAM: REPORT-v1db.md section 7); nothing here trusts a file:
   every length and index is checked, and a broken file gives CI_DAMAGED or
   CI_UNSUPPORTED with a reason, never a crash (sim --cudb-fuzz). */
#ifndef CUDB_IMG_H
#define CUDB_IMG_H
#include <stdbool.h>
#include <stdint.h>

/* the kind of a file from its first bytes (16 are enough) */
enum { CK_NONE, CK_PNG, CK_JPEG, CK_BMP, CK_GIF, CK_WEBP, CK_HEIC, CK_TIFF, CK_PDF, CK_CUI };
int cimg_sniff(uint8_t const *b, int n);

typedef struct {
    /* bytes of the file from at: how many were read (fewer at the end), < 0 an error */
    int (*read)(void *ctx, uint32_t at, uint8_t *buf, int n);
    /* called now and then while decoding: true stops it (CI_STOPPED) */
    bool (*tick)(void *ctx);
    void *ctx;
    uint32_t size;
} cimg_src_t;

typedef struct {
    int w, h;                   /* the pixels in px (after the EXIF turn) */
    int fw, fh;                 /* the picture's own size, as shown */
    uint16_t *px;               /* RGB565, w * h, malloc'd: free() it */
} cimg_t;

enum { CI_OK, CI_UNSUPPORTED, CI_DAMAGED, CI_MEMORY, CI_STOPPED };
/* decodes src into out, fitted into maxw x maxh (never bigger than the picture);
   why: a short reason when it is not CI_OK ("progressive JPEG", "row 3: bad filter") */
int cimg_decode(cimg_src_t *src, int maxw, int maxh, cimg_t *out, char *why, int wsize);

/* the decoders' largest pictures */
#define CIMG_MAX_SIDE   65535
#define CIMG_MAX_PIXELS 120000000u  /* 120 megapixels */

#endif
