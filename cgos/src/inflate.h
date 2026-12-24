/* V101PHOTO: zlib streams (RFC 1950 around RFC 1951 deflate), decoded into a buffer the
   caller owns. Used for the Periodic Table's element photos, which the OS 02.20 keeps
   as zlib streams (dbtable.c). The decoder's tables are on the heap while it runs
   (about 1.3 KB), nothing static. */
#pragma once
#include <stdint.h>

/* Inflates the zlib stream in[0..inlen) into out[0..outmax). Returns the number of
   bytes written, or -1 if the stream is broken, does not fit, or its Adler-32 is wrong
   (or there is no memory for the tables). */
int zinflate(uint8_t *out, int outmax, uint8_t const *in, int inlen);

/* V110MERGE: the same for CG100+'s own packed images (packed_assets.c, checked when they were made):
   the stream's Adler-32 is not checked */
int zinflate_packed(uint8_t *out, int outmax, uint8_t const *in, int inlen);

/* ... with the tables in static RAM (9 KB): it can't run out of memory (coldstr.h). And the only one that also takes Deflate64
   (distances up to 64 KB), as tools/deflate.py's pack64 marks it */
int zinflate_late(uint8_t *out, int outmax, uint8_t const *in, int inlen);
