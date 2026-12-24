/* V101PHOTO: a small zlib / deflate decoder (RFC 1950, RFC 1951), written for CG100+.
   Canonical Huffman codes are decoded a bit at a time from per-length counts; the
   whole output buffer is the window, so no 32 KB window of its own is needed.
   V110MERGE: codes of up to FASTB bits (nearly all of them) come from one table look-up
   of the next FASTB bits instead; longer ones still a bit at a time. The packed images
   inflated at every start (v110implicit's tabs, v110daily's HOME cells) made the start
   in CG100+ slower than v103power's limits. */
#include "inflate.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define FASTB 10
#define LITERAL 0x80       /* (the kind: a literal, or a code length's symbol) */
#define ODD 0x40           /* the end of the block, or a symbol there is not: decode() takes it */

typedef struct {
    uint16_t count[16];        /* codes of each length (1..15) */
    uint16_t sym[288];         /* symbols in code order */
    uint32_t fast[1 << FASTB]; /* the next FASTB bits (first bit lowest): what << 16 | kind or extra bits << 8 | minus the
                                  length (as SH's shld wants it), 0: a longer code. V110G3D: a length or distance is its
                                  base and extra bits already (codes()) */
} huff_t;

typedef struct {
    uint8_t const *in, *in_end;
    uint32_t bitbuf;
    int bitcnt;
    bool bad, wide;            /* wide: Deflate64 (distances up to 64 KB), only in our own packs */
    uint8_t *out, *op, *out_end;
    huff_t lit, dist;
    uint8_t lens[288 + 32];
} zs_t;

static inline void fill(zs_t *s, int n)
{
    while(s->bitcnt < n) {
        uint32_t b = 0;
        if(s->in < s->in_end) b = *s->in++;
        else s->bad = true;
        s->bitbuf |= b << s->bitcnt;
        s->bitcnt += 8;
    }
}

static inline unsigned getbits(zs_t *s, int n)
{
    if(!n) return 0;
    fill(s, n);
    unsigned v = s->bitbuf & ((1u << n) - 1);
    s->bitbuf >>= n;
    s->bitcnt -= n;
    return v;
}

static uint16_t const len_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static uint8_t const len_extra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static uint16_t const dist_base[32] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577, 32769, 49153 };
static uint8_t const dist_extra[32] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14 };

/* one symbol as codes() wants it, but for its code's length */
static uint32_t entry(int sym, bool dist, bool wide)
{
    if(dist) return sym < (wide ? 32 : 30) ? (uint32_t)dist_base[sym] << 16 | dist_extra[sym] << 8 : (uint32_t)sym << 16 | ODD << 8;
    if(sym < 256) return (uint32_t)sym << 16 | LITERAL << 8;
    if(sym == 256 || sym > 285 || (wide && sym == 285)) return (uint32_t)sym << 16 | ODD << 8;
    return (uint32_t)len_base[sym - 257] << 16 | len_extra[sym - 257] << 8;
}

/* the code from lengths len[0..n); false if it is over-subscribed */
__attribute__((optimize("O2")))
static bool build(huff_t *h, uint8_t const *len, int n, bool dist, bool wide)
{
    uint16_t next[16];
    memset(h->count, 0, sizeof h->count);
    for(int i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    int left = 1;
    for(int l = 1; l < 16; l++) {
        left = 2 * left - h->count[l];
        if(left < 0) return false;
    }
    next[1] = 0;
    for(int l = 1; l < 15; l++) next[l + 1] = next[l] + h->count[l];
    for(int i = 0; i < n; i++) if(len[i]) h->sym[next[len[i]]++] = (uint16_t)i;
    /* the look-up table: each code bit-reversed (deflate sends a code's first bit first,
       the bit buffer has it lowest), every FASTB-bit pattern that starts with it */
    memset(h->fast, 0, sizeof h->fast);
    unsigned r = 0;                  /* the code, reversed: a longer one starts the same, so it stays from length to length */
    for(int l = 1, k = 0; l <= FASTB; l++)
        for(int j = 0; j < h->count[l]; j++, k++) {
            uint32_t e = entry(h->sym[k], dist, wide) | (uint8_t)-l;
            for(unsigned x = r; x < (1u << FASTB); x += 1u << l) h->fast[x] = e;
            unsigned m = 1u << (l - 1);
            while(r & m) { r ^= m; m >>= 1; }
            r |= m;
        }
    return true;
}

/* one symbol: the code lengths and, a bit at a time, codes longer than FASTB bits and a block's last symbols */
__attribute__((optimize("O2")))
static int decode(zs_t *s, huff_t const *h)
{
    /* whole bytes into the buffer while there is room, without running past the end
       (fill() marks that as bad; a short last code needs no more bytes than it has) */
    while(s->bitcnt <= 24 && s->in < s->in_end) {
        s->bitbuf |= (uint32_t)*s->in++ << s->bitcnt;
        s->bitcnt += 8;
    }
    uint32_t e = h->fast[s->bitbuf & ((1u << FASTB) - 1)];
    if((uint8_t)(e >> 8) == LITERAL && -(int8_t)e <= s->bitcnt) {
        s->bitbuf >>= -(int8_t)e;
        s->bitcnt += (int8_t)e;
        return (int)(e >> 16);
    }
    int code = 0, first = 0, index = 0;
    for(int l = 1; l < 16; l++) {
        if(!s->bitcnt) fill(s, 1);
        code |= s->bitbuf & 1;
        s->bitbuf >>= 1;
        s->bitcnt--;
        int c = h->count[l];
        if(code - first < c) return h->sym[index + code - first];
        index += c;
        first = (first + c) << 1;
        code <<= 1;
    }
    s->bad = true;
    return -1;
}

/* the symbols of one Huffman block, up to its end code. V110G3D: while there is input and room for any symbol, with the
   state in locals and no check inside (the text of every file is inflated at every start, coldstr.c); what that leaves,
   a code longer than FASTB bits and the block's last symbols, one at a time below */
__attribute__((optimize("O2")))
static bool codes(zs_t *s)
{
    uint32_t const *lit = s->lit.fast, *dst = s->dist.fast;
    while(1) {
        uint8_t const *in = s->in, *in_last = s->in_end - 12;
        uint8_t *op = s->op, *op_last = s->out_end - 264, *out = s->out;
        uint32_t buf = s->bitbuf;
        int cnt = s->bitcnt;
        while(in < in_last && op < op_last) {
            if(cnt < 15) { buf |= (uint32_t)(in[0] | in[1] << 8) << cnt; in += 2; cnt += 16; }
            uint32_t e = lit[buf & ((1u << FASTB) - 1)];
            int n = (int8_t)e, x = (uint8_t)(e >> 8);         /* n: minus the code's length */
            if(x == LITERAL) { buf >>= -n; cnt += n; *op++ = (uint8_t)(e >> 16); continue; }
            if(!e || x == ODD) break;
            /* a length and its distance: all of it, or nothing taken */
            uint32_t b2 = buf >> -n;
            int c2 = cnt + n, len = (int)(e >> 16);
            if(x) { len += (int)(b2 & ((1u << x) - 1)); b2 >>= x; c2 -= x; }        /* (15 bits: 10 + 5 at most) */
            uint8_t const *in2 = in;
            if(c2 <= 16) { b2 |= (uint32_t)(in2[0] | in2[1] << 8) << c2; in2 += 2; c2 += 16; }
            if(c2 < 24) { b2 |= (uint32_t)*in2++ << c2; c2 += 8; }
            e = dst[b2 & ((1u << FASTB) - 1)];
            n = (int8_t)e; x = (uint8_t)(e >> 8);
            if(!e || x == ODD) break;
            b2 >>= -n; c2 += n;                                                       /* (24 bits: 10 + 14 at most) */
            int dist = (int)(e >> 16) + (int)(b2 & ((1u << x) - 1));
            if(dist > op - out) return false;
            buf = b2 >> x; cnt = c2 - x; in = in2;
            uint8_t const *from = op - dist;
            if(len >= 24 && dist == 1) { memset(op, *from, len); op += len; }         /* a run of one byte */
            else if(len >= 24 && dist >= len) { memcpy(op, from, len); op += len; }   /* no overlap */
            else {
                if(len & 1) *op++ = *from++;
                len >>= 1;
                do { op[0] = *from++; op[1] = *from++; op += 2; } while(--len);
            }
        }
        s->in = in; s->op = op; s->bitbuf = buf; s->bitcnt = cnt;

        int sym = decode(s, &s->lit);
        if(s->bad || sym < 0) return false;
        if(sym < 256) {
            if(s->op >= s->out_end) return false;
            *s->op++ = (uint8_t)sym;
            continue;
        }
        if(sym == 256) return true;
        sym -= 257;
        if(sym >= 29) return false;
        int len = s->wide && sym == 28 ? 3 + (int)getbits(s, 16) : len_base[sym] + (int)getbits(s, len_extra[sym]);
        int d = decode(s, &s->dist);
        if(s->bad || d < 0 || d >= (s->wide ? 32 : 30)) return false;
        int dist = dist_base[d] + (int)getbits(s, dist_extra[d]);
        if(s->bad || dist > s->op - s->out || len > s->out_end - s->op) return false;
        uint8_t *from = s->op - dist;
        if(dist == 1) { memset(s->op, *from, len); s->op += len; }      /* a run of one byte */
        else if(dist >= len) { memcpy(s->op, from, len); s->op += len; } /* no overlap */
        else while(len--) *s->op++ = *from++;
    }
}

static bool fixed(zs_t *s)
{
    int i = 0;
    for(; i < 144; i++) s->lens[i] = 8;
    for(; i < 256; i++) s->lens[i] = 9;
    for(; i < 280; i++) s->lens[i] = 7;
    for(; i < 288; i++) s->lens[i] = 8;
    build(&s->lit, s->lens, 288, false, s->wide);
    int nd = s->wide ? 32 : 30;
    for(i = 0; i < nd; i++) s->lens[i] = 5;
    build(&s->dist, s->lens, nd, true, s->wide);
    return codes(s);
}

static bool dynamic(zs_t *s)
{
    static uint8_t const order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    int nlen = (int)getbits(s, 5) + 257, ndist = (int)getbits(s, 5) + 1, ncode = (int)getbits(s, 4) + 4;
    if(nlen > 286 || ndist > (s->wide ? 32 : 30)) return false;
    memset(s->lens, 0, 19);
    for(int i = 0; i < ncode; i++) s->lens[order[i]] = (uint8_t)getbits(s, 3);
    if(s->bad || !build(&s->lit, s->lens, 19, false, false)) return false;
    int i = 0;
    while(i < nlen + ndist) {
        int sym = decode(s, &s->lit);
        if(s->bad || sym < 0) return false;
        if(sym < 16) { s->lens[i++] = (uint8_t)sym; continue; }
        int rep, val = 0;
        if(sym == 16) {
            if(!i) return false;
            val = s->lens[i - 1];
            rep = 3 + (int)getbits(s, 2);
        }
        else if(sym == 17) rep = 3 + (int)getbits(s, 3);
        else rep = 11 + (int)getbits(s, 7);
        if(i + rep > nlen + ndist) return false;
        while(rep--) s->lens[i++] = (uint8_t)val;
    }
    if(s->bad || !s->lens[256]) return false;
    if(!build(&s->lit, s->lens, nlen, false, s->wide) || !build(&s->dist, s->lens + nlen, ndist, true, s->wide)) return false;
    return codes(s);
}

static bool stored(zs_t *s)
{
    s->bitbuf >>= s->bitcnt & 7;           /* to the next byte */
    s->bitcnt &= ~7;
    unsigned len = getbits(s, 16), nlen = getbits(s, 16);
    if(s->bad || (len ^ 0xFFFFu) != nlen || (long)len > s->out_end - s->op) return false;
    while(len && s->bitcnt) { *s->op++ = (uint8_t)getbits(s, 8); len--; }
    if((long)len > s->in_end - s->in) return false;
    memcpy(s->op, s->in, len);
    s->op += len;
    s->in += len;
    return true;
}

/* own: the stream may be Deflate64 (tools/deflate.py pack64: 9 in the header's first byte, not 8) */
static int inflate_with(zs_t *s, uint8_t *out, int outmax, uint8_t const *in, int inlen, bool check, bool own)
{
    bool wide = own && inlen > 0 && (in[0] & 0x0F) == 9;
    if(inlen < 6 || (in[0] & 0x0F) != 8 + wide || (in[0] >> 4) > 7 || (in[1] & 0x20) || ((in[0] << 8) | in[1]) % 31)
        return -1;
    memset(s, 0, sizeof *s);
    s->wide = wide;
    s->in = in + 2;
    s->in_end = in + inlen - 4;            /* the Adler-32 at the end */
    s->out = s->op = out;
    s->out_end = out + outmax;
    bool ok = true, last = false;
    while(ok && !last) {
        last = getbits(s, 1);
        int type = (int)getbits(s, 2);
        if(s->bad) ok = false;
        else if(type == 0) ok = stored(s);
        else if(type == 1) ok = fixed(s);
        else if(type == 2) ok = dynamic(s);
        else ok = false;
    }
    int n = (int)(s->op - out);
    ok = ok && !s->bad;
    if(!ok) return -1;
    if(!check) return n;
    uint32_t a = 1, b = 0;
    for(int i = 0; i < n; ) {
        int end = i + 5552 < n ? i + 5552 : n;
        for(; i < end; i++) { a += out[i]; b += a; }
        a %= 65521;
        b %= 65521;
    }
    uint8_t const *t = in + inlen - 4;
    uint32_t want = (uint32_t)t[0] << 24 | (uint32_t)t[1] << 16 | (uint32_t)t[2] << 8 | t[3];
    return (b << 16 | a) == want ? n : -1;
}

static int inflate_z(uint8_t *out, int outmax, uint8_t const *in, int inlen, bool check)
{
    zs_t *s = malloc(sizeof *s);
    if(!s) return -1;
    int n = inflate_with(s, out, outmax, in, inlen, check, false);
    free(s);
    return n;
}

#ifdef CG_COLD
int zinflate_late(uint8_t *out, int outmax, uint8_t const *in, int inlen)
{
    static zs_t s;
    return inflate_with(&s, out, outmax, in, inlen, false, true);
}
#endif

int zinflate(uint8_t *out, int outmax, uint8_t const *in, int inlen)
{
    return inflate_z(out, outmax, in, inlen, true);
}

/* V110MERGE: CG100+'s own packed images (packed_assets.c), checked when tools/mkpacked.py made them:
   no Adler-32 pass over the output (17 ms of HOME's 129,536-byte lit cells at every start, cgemu) */
int zinflate_packed(uint8_t *out, int outmax, uint8_t const *in, int inlen)
{
    return inflate_z(out, outmax, in, inlen, false);
}
