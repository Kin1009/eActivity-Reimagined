/* CG100+ (V101FILES): PNG, baseline JPEG and BMP decoders for My files (cudb_img.h).
   Written for CG100+ (GPL-3.0-or-later like the rest of cgos); no code is taken from
   another decoder. Formats: PNG (ISO/IEC 15948, RFC 1950/1951), JPEG (ITU T.81 baseline
   and extended Huffman, 8 bits), BMP (Windows bitmap, uncompressed and bit fields). */
#include "cudb_img.h"
/* V101FILES: the add-in is built -Os; a 12 MP photo's decoding is all hot loops
   (cgemu: inlining the bit reader saves seconds) */
#ifndef M2_HOST
#pragma GCC optimize("O2")
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RD_CAP 32768                    /* the least read from storage at once (rd_need's most) */
#define RD_BIG 65536                    /* V101FILES: as much when there is room (cgemu: ~28 ms a read) */

//--- The file, read in pieces ---------------------------------------------------------

typedef struct {
    cimg_src_t *src;
    uint8_t *buf;
    uint32_t base;                      /* the file offset of buf[0] */
    int len, pos, cap;
    bool stop;                          /* tick said stop */
} rd_t;

static bool rd_fill(rd_t *r)
{
    uint32_t at = r->base + (uint32_t)r->pos;
    r->base = at;
    r->pos = r->len = 0;
    if(at >= r->src->size) return false;
    uint32_t want = r->src->size - at;
    if(want > (uint32_t)r->cap) want = (uint32_t)r->cap;
    int got = r->src->read(r->src->ctx, at, r->buf, (int)want);
    if(got <= 0) return false;
    r->len = got > (int)want ? (int)want : got;
    return true;
}
static inline int rd_byte(rd_t *r)
{
    if(r->pos >= r->len && !rd_fill(r)) return -1;
    return r->buf[r->pos++];
}
static uint32_t rd_tell(rd_t const *r) { return r->base + (uint32_t)r->pos; }
static void rd_seek(rd_t *r, uint32_t at)
{
    if(at > r->src->size) at = r->src->size;
    if(at >= r->base && at - r->base <= (uint32_t)r->len) { r->pos = (int)(at - r->base); return; }
    r->base = at;
    r->pos = r->len = 0;
}
static void rd_skip(rd_t *r, uint32_t n)
{
    uint32_t at = rd_tell(r);
    rd_seek(r, n > r->src->size - (at < r->src->size ? at : r->src->size) ? r->src->size : at + n);
}
static bool rd_read(rd_t *r, uint8_t *out, int n)
{
    while(n > 0) {
        if(r->pos >= r->len && !rd_fill(r)) return false;
        int k = r->len - r->pos < n ? r->len - r->pos : n;
        memcpy(out, r->buf + r->pos, k);
        r->pos += k;
        out += k;
        n -= k;
    }
    return true;
}
/* n bytes at 'at' (n <= RD_CAP), or NULL past the end */
static uint8_t const *rd_need(rd_t *r, uint32_t at, int n)
{
    if(at >= r->base && at - r->base + (uint32_t)n <= (uint32_t)r->len) return r->buf + (at - r->base);
    r->base = at;
    r->pos = 0;
    if(!rd_fill(r) || r->len < n) return NULL;
    return r->buf;
}
static bool rd_tick(rd_t *r)
{
    if(!r->stop && r->src->tick && r->src->tick(r->src->ctx)) r->stop = true;
    return r->stop;
}
static uint32_t be32(uint8_t const *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
static uint32_t le32(uint8_t const *b) { return (uint32_t)b[3] << 24 | (uint32_t)b[2] << 16 | (uint32_t)b[1] << 8 | b[0]; }
static int le16(uint8_t const *b) { return b[0] | b[1] << 8; }

//--- Scaling down, and the EXIF turn ---------------------------------------------------

/* Rows sw wide come in (in any one direction: BMPs come bottom first); each pixel of
   the dw x dh result is the average of the samples that fall in it. When the picture
   is much bigger, only every step-th row and column is a sample (at least two per
   result pixel each way): it keeps a 12-megapixel photo to a few seconds. */
typedef struct {
    int sw, sh, dw, dh, rot;
    int ystep, m;                       /* every ystep-th row; m samples a row */
    int32_t *xs;                        /* the samples' columns */
    uint16_t *xd;                       /* ... and the result column of each */
    uint16_t *xcnt;                     /* samples per result column */
    uint32_t *acc;                      /* dw * 3 sums */
    uint16_t inv[64];                   /* 65536 / n */
    int cur, rows;
    cimg_t *out;
} sc_t;

static void sc_free(sc_t *s) { free(s->xs); free(s->xd); free(s->xcnt); free(s->acc); s->xs = NULL; s->xd = NULL; s->xcnt = NULL; s->acc = NULL; }

/* the result's size: (W, H) fitted into (maxw, maxh), never bigger */
static void fit(uint32_t W, uint32_t H, int maxw, int maxh, int *dw, int *dh)
{
    if(W <= (uint32_t)maxw && H <= (uint32_t)maxh) { *dw = (int)W; *dh = (int)H; return; }
    if((uint64_t)W * maxh > (uint64_t)H * maxw) { *dw = maxw; *dh = (int)((uint64_t)H * maxw / W); }
    else { *dh = maxh; *dw = (int)((uint64_t)W * maxh / H); }
    if(*dw < 1) *dw = 1;
    if(*dh < 1) *dh = 1;
}

static int sc_init(sc_t *s, int sw, int sh, int dw, int dh, int rot, cimg_t *out)
{
    memset(s, 0, sizeof *s);
    s->sw = sw; s->sh = sh; s->dw = dw; s->dh = dh; s->rot = rot; s->out = out;
    int xstep = sw / dw / 2, ystep = sh / dh / 2;
    s->ystep = ystep < 1 ? 1 : ystep;
    if(xstep < 1) xstep = 1;
    int m = (sw + xstep - 1) / xstep;
    s->xs = malloc(sizeof *s->xs * m);
    s->xd = malloc(sizeof *s->xd * m);
    s->xcnt = calloc(dw, sizeof *s->xcnt);
    s->acc = calloc((size_t)dw * 3, sizeof *s->acc);
    out->px = malloc((size_t)dw * dh * 2);
    if(!s->xs || !s->xd || !s->xcnt || !s->acc || !out->px) { sc_free(s); free(out->px); out->px = NULL; return CI_MEMORY; }
    for(int i = 0; i < dw * dh; i++) out->px[i] = 0xffff;
    s->m = m;
    for(int i = 0; i < m; i++) {
        int x = i * xstep;
        s->xs[i] = x;
        s->xd[i] = (uint16_t)((uint32_t)x * (uint32_t)dw / (uint32_t)sw);
        s->xcnt[s->xd[i]]++;
    }
    for(int n = 1; n < 64; n++) s->inv[n] = (uint16_t)((65536 + n / 2) / n > 65535 ? 65535 : (65536 + n / 2) / n);
    s->inv[0] = 0;
    out->w = rot >= 5 ? dh : dw;
    out->h = rot >= 5 ? dw : dh;
    s->cur = -1;
    return CI_OK;
}

static inline bool sc_wants(sc_t const *s, int sy) { return sy % s->ystep == 0; }

static void sc_flush(sc_t *s)
{
    if(s->cur < 0 || !s->rows) return;
    int y = s->cur, W = s->out->w, H = s->out->h, dw = s->dw, dh = s->dh;
    uint16_t *px = s->out->px;
    for(int x = 0; x < dw; x++) {
        uint32_t n = (uint32_t)s->xcnt[x] * (uint32_t)s->rows;
        if(!n) continue;
        uint32_t r, g, b, *a = s->acc + 3 * x;
        if(n < 64) { uint32_t k = s->inv[n]; r = (a[0] * k + 32768) >> 16; g = (a[1] * k + 32768) >> 16; b = (a[2] * k + 32768) >> 16; }
        else { r = a[0] / n; g = a[1] / n; b = a[2] / n; }
        if(r > 255) r = 255;
        if(g > 255) g = 255;
        if(b > 255) b = 255;
        int X, Y;
        switch(s->rot) {
        case 2: X = dw - 1 - x; Y = y; break;
        case 3: X = dw - 1 - x; Y = dh - 1 - y; break;
        case 4: X = x; Y = dh - 1 - y; break;
        case 5: X = y; Y = x; break;
        case 6: X = dh - 1 - y; Y = x; break;
        case 7: X = dh - 1 - y; Y = dw - 1 - x; break;
        case 8: X = y; Y = dw - 1 - x; break;
        default: X = x; Y = y; break;
        }
        if(X >= 0 && X < W && Y >= 0 && Y < H)
            px[Y * W + X] = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
    }
    memset(s->acc, 0, sizeof *s->acc * 3 * dw);
    s->rows = 0;
}

/* row sy: rgb holds the m samples (3 bytes each) */
static void sc_put(sc_t *s, int sy, uint8_t const *rgb)
{
    if(sy < 0 || sy >= s->sh) return;
    int dy = (int)((uint32_t)sy * (uint32_t)s->dh / (uint32_t)s->sh);
    if(dy != s->cur) { sc_flush(s); s->cur = dy; }
    uint32_t *acc = s->acc;
    uint16_t const *xd = s->xd;
    for(int i = 0; i < s->m; i++, rgb += 3) {
        uint32_t *a = acc + 3 * xd[i];
        a[0] += rgb[0]; a[1] += rgb[1]; a[2] += rgb[2];
    }
    s->rows++;
}

static void sc_done(sc_t *s) { sc_flush(s); sc_free(s); }

//--- PNG: inflate as the data comes ----------------------------------------------------

typedef struct { uint16_t fast[512]; uint16_t count[16]; uint16_t sym[288]; } hz_t;

typedef struct {
    rd_t *rd;
    uint32_t idat_left;
    bool idat_end;
    uint8_t const *ip, *ie;
    uint32_t bits;
    int nbits, fake;                    /* fake: zero bytes given after the data ran out */
    bool bad;
    uint8_t *win;                       /* the last 32 KB */
    uint32_t wpos, flushed;
    hz_t lit, dist, cl;
    /* the picture */
    int w, h, depth, ctype, bpp, rowbytes, fbpp;
    int row, at;                        /* the row being filled, bytes of it so far (filter byte first) */
    uint8_t *cur, *prev, *rgb;
    uint8_t plte[256 * 3], trns[256];
    int nplte, ntrns;
    uint16_t tkey[3];
    bool has_tkey, done;
    sc_t *sc;
    char *why;
    int wsize;
} png_t;

static bool z_refill(png_t *p)
{
    rd_t *r = p->rd;
    while(p->idat_left == 0) {
        if(p->idat_end) return false;
        uint8_t h[12];
        if(!rd_read(r, h, 12)) { p->idat_end = true; return false; }     /* CRC, then the next chunk's length and type */
        if(memcmp(h + 8, "IDAT", 4)) { p->idat_end = true; return false; }
        p->idat_left = be32(h + 4);
    }
    if(r->pos >= r->len && !rd_fill(r)) { p->idat_end = true; return false; }
    uint32_t avail = (uint32_t)(r->len - r->pos);
    if(avail > p->idat_left) avail = p->idat_left;
    p->ip = r->buf + r->pos;
    p->ie = p->ip + avail;
    r->pos += (int)avail;
    p->idat_left -= avail;
    return true;
}

static inline void z_need(png_t *p, int n)
{
    while(p->nbits < n) {
        uint32_t c;
        if(p->ip < p->ie || z_refill(p)) c = *p->ip++;
        else { c = 0; if(++p->fake > 8) p->bad = true; }
        p->bits |= c << p->nbits;
        p->nbits += 8;
    }
}
static inline uint32_t z_bits(png_t *p, int n)
{
    if(!n) return 0;
    z_need(p, n);
    uint32_t v = p->bits & ((1u << n) - 1);
    p->bits >>= n;
    p->nbits -= n;
    return v;
}

static bool hz_build(hz_t *h, uint8_t const *len, int n)
{
    uint16_t offs[16], next[16];
    memset(h->count, 0, sizeof h->count);
    for(int i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    int left = 1;
    for(int l = 1; l < 16; l++) { left <<= 1; left -= h->count[l]; if(left < 0) return false; }
    offs[1] = 0;
    for(int l = 1; l < 15; l++) offs[l + 1] = (uint16_t)(offs[l] + h->count[l]);
    for(int i = 0; i < n; i++) if(len[i]) h->sym[offs[len[i]]++] = (uint16_t)i;
    uint32_t code = 0;
    next[0] = 0;
    for(int l = 1; l < 16; l++) { code = (code + h->count[l - 1]) << 1; next[l] = (uint16_t)code; }
    memset(h->fast, 0, sizeof h->fast);
    for(int i = 0; i < n; i++) {
        int l = len[i];
        if(!l || l > 9) continue;
        uint32_t c = next[l]++, rev = 0;
        for(int b = 0; b < l; b++) rev |= ((c >> b) & 1) << (l - 1 - b);
        for(uint32_t f = rev; f < 512; f += 1u << l) h->fast[f] = (uint16_t)(l << 9 | i);
    }
    return true;
}

static int hz_decode(png_t *p, hz_t const *h)
{
    z_need(p, 15);
    uint32_t e = h->fast[p->bits & 511];
    if(e) { int l = (int)(e >> 9); p->bits >>= l; p->nbits -= l; return (int)(e & 511); }
    int code = 0, first = 0, index = 0;
    uint32_t b = p->bits;
    for(int l = 1; l < 16; l++) {
        code |= (int)(b & 1);
        b >>= 1;
        int count = h->count[l];
        if(code - count < first) { p->bits >>= l; p->nbits -= l; return h->sym[index + (code - first)]; }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static void png_row(png_t *p);

/* the window's new bytes to the rows */
static void z_flush(png_t *p)
{
    while(p->flushed != p->wpos && !p->done && !p->bad) {
        uint32_t at = p->flushed & 32767, n = p->wpos - p->flushed;
        if(n > 32768 - at) n = 32768 - at;
        uint8_t const *s = p->win + at;
        p->flushed += n;
        while(n && !p->done && !p->bad) {
            if(p->at == 0) { p->cur[-1] = *s++; n--; p->at = 1; continue; }
            int need = p->rowbytes + 1 - p->at;
            int k = (int)n < need ? (int)n : need;
            memcpy(p->cur + p->at - 1, s, k);
            p->at += k;
            s += k;
            n -= k;
            if(p->at == p->rowbytes + 1) { png_row(p); p->at = 0; }
        }
    }
}

static int z_inflate(png_t *p)
{
    static uint8_t const lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static uint16_t const lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static uint8_t const dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    static uint16_t const dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static uint8_t const clorder[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    uint32_t cmf = z_bits(p, 8), flg = z_bits(p, 8);
    if((cmf & 15) != 8 || (cmf >> 4) > 7 || ((cmf << 8) | flg) % 31 || (flg & 32)) { snprintf(p->why, p->wsize, "bad zlib header"); return CI_DAMAGED; }
    uint8_t len[320];
    int final, ticks = 0;
    do {
        final = (int)z_bits(p, 1);
        int type = (int)z_bits(p, 2);
        if(type == 0) {
            z_bits(p, p->nbits & 7);
            uint32_t n = z_bits(p, 16), nn = z_bits(p, 16);
            if(n != (~nn & 0xffff)) { snprintf(p->why, p->wsize, "bad stored block"); return CI_DAMAGED; }
            while(n-- && !p->bad) {
                p->win[p->wpos++ & 32767] = (uint8_t)z_bits(p, 8);
                if(p->wpos - p->flushed >= 16384) z_flush(p);
            }
        }
        else if(type == 1 || type == 2) {
            int nlen, ndist;
            if(type == 1) {
                int i = 0;
                for(; i < 144; i++) len[i] = 8;
                for(; i < 256; i++) len[i] = 9;
                for(; i < 280; i++) len[i] = 7;
                for(; i < 288; i++) len[i] = 8;
                for(; i < 320; i++) len[i] = 5;
                nlen = 288;
                ndist = 30;
            }
            else {
                nlen = (int)z_bits(p, 5) + 257;
                ndist = (int)z_bits(p, 5) + 1;
                int ncl = (int)z_bits(p, 4) + 4;
                if(nlen > 286 || ndist > 30) { snprintf(p->why, p->wsize, "bad block"); return CI_DAMAGED; }
                uint8_t cl[19] = { 0 };
                for(int i = 0; i < ncl; i++) cl[clorder[i]] = (uint8_t)z_bits(p, 3);
                if(!hz_build(&p->cl, cl, 19)) { snprintf(p->why, p->wsize, "bad code lengths"); return CI_DAMAGED; }
                int i = 0;
                while(i < nlen + ndist) {
                    int s = hz_decode(p, &p->cl);
                    if(s < 0 || p->bad) { snprintf(p->why, p->wsize, "bad code lengths"); return CI_DAMAGED; }
                    if(s < 16) { len[i++] = (uint8_t)s; continue; }
                    int rep, v = 0;
                    if(s == 16) { if(!i) { snprintf(p->why, p->wsize, "bad code lengths"); return CI_DAMAGED; } v = len[i - 1]; rep = 3 + (int)z_bits(p, 2); }
                    else if(s == 17) rep = 3 + (int)z_bits(p, 3);
                    else rep = 11 + (int)z_bits(p, 7);
                    if(i + rep > nlen + ndist) { snprintf(p->why, p->wsize, "bad code lengths"); return CI_DAMAGED; }
                    while(rep--) len[i++] = (uint8_t)v;
                }
                if(!len[256]) { snprintf(p->why, p->wsize, "no end code"); return CI_DAMAGED; }
            }
            if(!hz_build(&p->lit, len, nlen) || !hz_build(&p->dist, len + nlen, ndist)) {
                snprintf(p->why, p->wsize, "bad codes");
                return CI_DAMAGED;
            }
            while(1) {
                int s = hz_decode(p, &p->lit);
                if(s < 0 || p->bad) { snprintf(p->why, p->wsize, "data cut short"); return CI_DAMAGED; }
                if(s < 256) p->win[p->wpos++ & 32767] = (uint8_t)s;
                else if(s == 256) break;
                else {
                    s -= 257;
                    if(s >= 29) { snprintf(p->why, p->wsize, "bad length"); return CI_DAMAGED; }
                    int n = lbase[s] + (int)z_bits(p, lext[s]);
                    int d = hz_decode(p, &p->dist);
                    if(d < 0 || d >= 30) { snprintf(p->why, p->wsize, "bad distance"); return CI_DAMAGED; }
                    uint32_t dd = dbase[d] + z_bits(p, dext[d]);
                    if(dd > p->wpos) { snprintf(p->why, p->wsize, "bad distance"); return CI_DAMAGED; }
                    uint8_t *w = p->win;
                    uint32_t at = p->wpos;
                    while(n--) { w[at & 32767] = w[(at - dd) & 32767]; at++; }
                    p->wpos = at;
                }
                if(p->wpos - p->flushed >= 16384) {
                    z_flush(p);
                    if(p->done) return CI_OK;
                    if(++ticks >= 4) { ticks = 0; if(rd_tick(p->rd)) return CI_STOPPED; }
                }
            }
        }
        else { snprintf(p->why, p->wsize, "bad block type"); return CI_DAMAGED; }
        if(p->bad) { snprintf(p->why, p->wsize, "data cut short"); return CI_DAMAGED; }
    } while(!final && !p->done);
    z_flush(p);
    return CI_OK;
}

static inline int paeth(int a, int b, int c)
{
    int pp = a + b - c, pa = pp > a ? pp - a : a - pp, pb = pp > b ? pp - b : b - pp, pc = pp > c ? pp - c : c - pp;
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

static inline uint8_t over_white(int c, int a)
{
    int t = c * a + 255 * (255 - a) + 128;
    return (uint8_t)((t + (t >> 8)) >> 8);
}

/* a whole row is in p->cur (its filter byte at cur[-1]) */
static void png_row(png_t *p)
{
    uint8_t *c = p->cur, *q = p->prev;
    int n = p->rowbytes, b = p->fbpp, f = c[-1];
    switch(f) {
    case 0: break;
    case 1: for(int i = b; i < n; i++) c[i] = (uint8_t)(c[i] + c[i - b]); break;
    case 2: for(int i = 0; i < n; i++) c[i] = (uint8_t)(c[i] + q[i]); break;
    case 3:
        for(int i = 0; i < b; i++) c[i] = (uint8_t)(c[i] + (q[i] >> 1));
        for(int i = b; i < n; i++) c[i] = (uint8_t)(c[i] + ((c[i - b] + q[i]) >> 1));
        break;
    case 4:
        for(int i = 0; i < b; i++) c[i] = (uint8_t)(c[i] + q[i]);
        for(int i = b; i < n; i++) c[i] = (uint8_t)(c[i] + paeth(c[i - b], q[i], q[i - b]));
        break;
    default:
        snprintf(p->why, p->wsize, "row %d: bad filter", p->row + 1);
        p->bad = true;
        return;
    }
    sc_t *s = p->sc;
    if(sc_wants(s, p->row)) {
        uint8_t *o = p->rgb;
        int d = p->depth, ct = p->ctype;
        for(int k = 0; k < s->m; k++, o += 3) {
            int x = s->xs[k], r, g, bl, a = 255;
            if(d < 8) {
                int bit = x * d, v = (c[bit >> 3] >> (8 - d - (bit & 7))) & ((1 << d) - 1);
                if(ct == 3) {
                    if(v < p->nplte) { r = p->plte[3 * v]; g = p->plte[3 * v + 1]; bl = p->plte[3 * v + 2]; }
                    else r = g = bl = 0;
                    if(v < p->ntrns) a = p->trns[v];
                }
                else {
                    r = g = bl = v * 255 / ((1 << d) - 1);
                    if(p->has_tkey && v == p->tkey[0]) a = 0;
                }
            }
            else {
                int sh = d == 16;               /* 16 bits: the high byte */
                uint8_t const *px = c + (x * p->bpp >> 3);
                switch(ct) {
                case 0:
                    r = g = bl = px[0];
                    if(p->has_tkey && (sh ? (px[0] << 8 | px[1]) : px[0]) == p->tkey[0]) a = 0;
                    break;
                case 2:
                    r = px[0]; g = px[1 << sh]; bl = px[2 << sh];
                    if(p->has_tkey) {
                        int vr = sh ? px[0] << 8 | px[1] : px[0], vg = sh ? px[2] << 8 | px[3] : px[1], vb = sh ? px[4] << 8 | px[5] : px[2];
                        if(vr == p->tkey[0] && vg == p->tkey[1] && vb == p->tkey[2]) a = 0;
                    }
                    break;
                case 3:
                    if(px[0] < p->nplte) { r = p->plte[3 * px[0]]; g = p->plte[3 * px[0] + 1]; bl = p->plte[3 * px[0] + 2]; }
                    else r = g = bl = 0;
                    if(px[0] < p->ntrns) a = p->trns[px[0]];
                    break;
                case 4: r = g = bl = px[0]; a = px[1 << sh]; break;
                default: r = px[0]; g = px[1 << sh]; bl = px[2 << sh]; a = px[3 << sh]; break;
                }
            }
            if(a != 255) { r = over_white(r, a); g = over_white(g, a); bl = over_white(bl, a); }
            o[0] = (uint8_t)r; o[1] = (uint8_t)g; o[2] = (uint8_t)bl;
        }
        sc_put(s, p->row, p->rgb);
    }
    p->cur = q;
    p->prev = c;
    if(++p->row >= p->h) p->done = true;
}

static int png_decode(rd_t *r, int maxw, int maxh, cimg_t *out, char *why, int wsize)
{
    uint8_t h[33];
    rd_seek(r, 0);
    if(!rd_read(r, h, 33) || be32(h + 8) != 13 || memcmp(h + 12, "IHDR", 4)) { snprintf(why, wsize, "no header"); return CI_DAMAGED; }
    uint32_t w = be32(h + 16), hh = be32(h + 20);
    int depth = h[24], ct = h[25];
    if(!w || !hh || w > CIMG_MAX_SIDE || hh > CIMG_MAX_SIDE || (uint64_t)w * hh > CIMG_MAX_PIXELS) { snprintf(why, wsize, "size %ux%u", (unsigned)w, (unsigned)hh); return w && hh ? CI_UNSUPPORTED : CI_DAMAGED; }
    int ch = ct == 0 ? 1 : ct == 2 ? 3 : ct == 3 ? 1 : ct == 4 ? 2 : ct == 6 ? 4 : 0;
    bool okd = ct == 0 ? (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16)
             : ct == 3 ? (depth == 1 || depth == 2 || depth == 4 || depth == 8) : (depth == 8 || depth == 16);
    if(!ch || !okd || h[26] || h[27]) { snprintf(why, wsize, "bad header"); return CI_DAMAGED; }
    if(h[28]) { snprintf(why, wsize, "interlaced PNG"); return CI_UNSUPPORTED; }
    png_t *p = calloc(1, sizeof *p);
    if(!p) return CI_MEMORY;
    sc_t sc;
    memset(&sc, 0, sizeof sc);
    int rc = CI_OK;
    p->rd = r; p->why = why; p->wsize = wsize;
    p->w = (int)w; p->h = (int)hh; p->depth = depth; p->ctype = ct;
    p->bpp = ch * depth;
    p->fbpp = p->bpp < 8 ? 1 : p->bpp / 8;
    p->rowbytes = (int)(((uint64_t)w * p->bpp + 7) / 8);
    /* the chunks before the data */
    bool idat = false;
    while(!idat) {
        uint8_t c[8];
        if(!rd_read(r, c, 8)) { snprintf(why, wsize, "no picture data"); rc = CI_DAMAGED; goto out; }
        uint32_t len = be32(c);
        if(len > 0x7fffffff) { snprintf(why, wsize, "bad chunk"); rc = CI_DAMAGED; goto out; }
        if(!memcmp(c + 4, "IDAT", 4)) { p->idat_left = len; idat = true; }
        else if(!memcmp(c + 4, "PLTE", 4) && len <= 768 && len % 3 == 0) { if(!rd_read(r, p->plte, (int)len)) { snprintf(why, wsize, "cut short"); rc = CI_DAMAGED; goto out; } p->nplte = (int)len / 3; }
        else if(!memcmp(c + 4, "tRNS", 4) && ct == 3 && len <= 256) { if(!rd_read(r, p->trns, (int)len)) { snprintf(why, wsize, "cut short"); rc = CI_DAMAGED; goto out; } p->ntrns = (int)len; }
        else if(!memcmp(c + 4, "tRNS", 4) && ((ct == 0 && len == 2) || (ct == 2 && len == 6))) {
            uint8_t t[6];
            if(!rd_read(r, t, (int)len)) { snprintf(why, wsize, "cut short"); rc = CI_DAMAGED; goto out; }
            for(int i = 0; i < (int)len / 2; i++) p->tkey[i] = (uint16_t)(t[2 * i] << 8 | t[2 * i + 1]);
            p->has_tkey = true;
        }
        else if(!memcmp(c + 4, "IEND", 4)) { snprintf(why, wsize, "no picture data"); rc = CI_DAMAGED; goto out; }
        else rd_skip(r, len);
        if(!idat) rd_skip(r, 4);                /* its CRC */
    }
    if(ct == 3 && !p->nplte) { snprintf(why, wsize, "no palette"); rc = CI_DAMAGED; goto out; }
    int dw, dh;
    fit(w, hh, maxw, maxh, &dw, &dh);
    out->fw = (int)w; out->fh = (int)hh;
    if((rc = sc_init(&sc, (int)w, (int)hh, dw, dh, 1, out)) != CI_OK) goto out;
    p->sc = &sc;
    /* two rows (with a byte before each for the filter type) and the samples */
    p->win = malloc(32768);
    uint8_t *b1 = calloc((size_t)p->rowbytes + 8, 1), *b2 = calloc((size_t)p->rowbytes + 8, 1);
    p->rgb = malloc((size_t)sc.m * 3 + 3);
    if(!p->win || !b1 || !b2 || !p->rgb) { free(b1); free(b2); rc = CI_MEMORY; goto out; }
    p->cur = b1 + 1;
    p->prev = b2 + 1;
    rc = z_inflate(p);
    if(rc == CI_OK && p->bad) { snprintf(why, wsize, "bad data"); rc = CI_DAMAGED; }
    if(rc == CI_OK && !p->done) { snprintf(why, wsize, "rows missing"); rc = CI_DAMAGED; }
    free(b1);
    free(b2);
out:
    if(p->sc) sc_done(&sc);
    else sc_free(&sc);
    free(p->win);
    free(p->rgb);
    free(p);
    return rc;
}

//--- JPEG (baseline and extended Huffman, 8 bits) -------------------------------------

typedef struct {
    uint16_t fast[512];                 /* the first 9 bits: length << 8 | value (0: longer) */
    uint8_t vals[256];
    int32_t maxcode[18], valptr[17], mincode[17];
    bool ok;
} hj_t;

typedef struct {
    int id, h, v, tq, td, ta;
    int bw;                             /* plane width (pixels) */
    uint8_t *plane;                     /* one MCU row of this component, at the scale */
    int pred;
    int32_t *cx;                        /* the samples' columns in this component */
} jc_t;

typedef struct {
    rd_t *rd;
    uint32_t bb;
    int bn, fake, marker;               /* marker: the marker the data ran into (0: none) */
    uint16_t q[4][64];
    bool qok[4];
    hj_t dc[4], ac[4];
    int32_t fac[4][512], fdc[4][512];   /* hj_fac: the tables' quick way */
    jc_t c[3];
    int nc, w, h, hmax, vmax, rst, orient;
    bool rgb;                           /* Adobe: the three components are R, G, B */
    bool sof;
    char *why;
    int wsize;
} jpg_t;

static uint8_t const zz[64] = { 0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63 };

/* the inverse DCT at N x N (N = 8, 4, 2): C(u) cos((2i+1)u pi / 2N) x 2048 */
static int16_t const m8[64] = { 1448,2009,1892,1703,1448,1138,784,400, 1448,1703,784,-400,-1448,-2009,-1892,-1138,
    1448,1138,-784,-2009,-1448,400,1892,1703, 1448,400,-1892,-1138,1448,1703,-784,-2009,
    1448,-400,-1892,1138,1448,-1703,-784,2009, 1448,-1138,-784,2009,-1448,-400,1892,-1703,
    1448,-1703,784,400,-1448,2009,-1892,1138, 1448,-2009,1892,-1703,1448,-1138,784,-400 };
static int16_t const m4[16] = { 1448,1892,1448,784, 1448,784,-1448,-1892, 1448,-784,-1448,1892, 1448,-1892,1448,-784 };
static int16_t const m2[4] = { 1448,1448, 1448,-1448 };

static inline int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* F: the coefficients (natural order, only u, v < N used) -> N x N pixels */
static void idct(int32_t const *F, int N, uint8_t *out, int stride)
{
    if(N == 1) {
        out[0] = (uint8_t)clamp8(((F[0] + 32768 + 4) >> 3) - 4096 + 128);
        return;
    }
    if(N == 2) {
        /* V101FILES: the general code below at N = 2 (m2: 1448 x [1 1; 1 -1]),
           unrolled: the same numbers, a phone photo's usual scale */
        int32_t t[2][2];
        for(int v = 0; v < 2; v++) {
            int32_t a = F[8 * v], b = F[8 * v + 1];
            int32_t s0 = (1448 * (a + b)) >> 9, s1 = (1448 * (a - b)) >> 9;
            t[v][0] = s0 > 131071 ? 131071 : s0 < -131071 ? -131071 : s0;
            t[v][1] = s1 > 131071 ? 131071 : s1 < -131071 ? -131071 : s1;
        }
        for(int x = 0; x < 2; x++) {
            out[x] = (uint8_t)clamp8((1448 * (t[0][x] + t[1][x]) + (1 << 14) + (128 << 15)) >> 15);
            out[stride + x] = (uint8_t)clamp8((1448 * (t[0][x] - t[1][x]) + (1 << 14) + (128 << 15)) >> 15);
        }
        return;
    }
    int16_t const *M = N == 8 ? m8 : N == 4 ? m4 : m2;
    int32_t t[64];
    for(int v = 0; v < N; v++) {
        int32_t const *f = F + 8 * v;
        bool zero = true;
        for(int u = 0; u < N; u++) if(f[u]) { zero = false; break; }
        for(int x = 0; x < N; x++) {
            int32_t s = 0;
            if(!zero) for(int u = 0; u < N; u++) s += M[x * N + u] * f[u];
            s >>= 9;
            t[8 * v + x] = s > 131071 ? 131071 : s < -131071 ? -131071 : s;
        }
    }
    for(int y = 0; y < N; y++) for(int x = 0; x < N; x++) {
        int32_t s = 0;
        for(int v = 0; v < N; v++) s += M[y * N + v] * t[8 * v + x];
        out[y * stride + x] = (uint8_t)clamp8((int)(((int64_t)s + (1 << 14) + (128 << 15)) >> 15));
    }
}

static bool hj_build(hj_t *h, uint8_t const *bits, uint8_t const *vals, int n)
{
    int32_t code = 0, k = 0;
    memset(h->fast, 0, sizeof h->fast);
    memcpy(h->vals, vals, n);
    for(int l = 1; l <= 16; l++) {
        h->valptr[l] = k;
        h->mincode[l] = code;
        code += bits[l - 1];
        k += bits[l - 1];
        h->maxcode[l] = bits[l - 1] ? code - 1 : -1;
        if(code > (1 << l)) return false;
        if(l <= 9) for(int32_t c = h->mincode[l]; c < code; c++) {
            uint8_t v = vals[h->valptr[l] + c - h->mincode[l]];
            for(int j = 0; j < 1 << (9 - l); j++) h->fast[(c << (9 - l)) + j] = (uint16_t)(l << 8 | v);
        }
        code <<= 1;
    }
    h->maxcode[17] = 0x7fffffff;
    h->ok = true;
    return true;
}

/* V101FILES: a byte of entropy-coded data that the quick way in JFILL cannot
   take: the end of the buffer, a stuffed 0xFF, a marker (then zeros, counted
   in fake, as when the data runs out) */
static int jbyte_slow(jpg_t *j)
{
    if(j->marker) { j->fake++; return 0; }
    int c = rd_byte(j->rd);
    if(c < 0) { j->marker = 0xd9; j->fake++; return 0; }
    if(c != 0xff) return c;
    int c2 = rd_byte(j->rd);
    while(c2 == 0xff) c2 = rd_byte(j->rd);
    if(c2 == 0) return 0xff;
    j->marker = c2 < 0 ? 0xd9 : c2;
    j->fake++;
    return 0;
}
/* at least 25 bits in (bb, bn): locals, so that the hot loop keeps them in
   registers (cgemu: a 12 MP photo was 17 s of this with them in memory) */
#define JFILL(j, r, bb, bn) do { \
    while(bn <= 24) { \
        int c_; \
        if(!(j)->marker && (r)->pos < (r)->len && (c_ = (r)->buf[(r)->pos]) != 0xff) (r)->pos++; \
        else c_ = jbyte_slow(j); \
        bb |= (uint32_t)c_ << (24 - bn); \
        bn += 8; \
    } \
} while(0)
static inline void jfill(jpg_t *j)
{
    uint32_t bb = j->bb;
    int bn = j->bn;
    JFILL(j, j->rd, bb, bn);
    j->bb = bb;
    j->bn = bn;
}
static inline int jbits(jpg_t *j, int n)
{
    if(n <= 0) return 0;
    jfill(j);
    int v = (int)(j->bb >> (32 - n));
    j->bb <<= n;
    j->bn -= n;
    return v;
}
static inline int jextend(int v, int s) { return s && v < (1 << (s - 1)) ? v - (1 << s) + 1 : v; }
static int jdecode(jpg_t *j, hj_t const *h)
{
    jfill(j);
    uint32_t e = h->fast[j->bb >> 23];
    if(e) { int l = (int)(e >> 8); j->bb <<= l; j->bn -= l; return (int)(e & 255); }
    for(int l = 10; l <= 16; l++) {
        int32_t code = (int32_t)(j->bb >> (32 - l));
        if(code <= h->maxcode[l]) {
            j->bb <<= l;
            j->bn -= l;
            int32_t i = h->valptr[l] + code - h->mincode[l];
            return i >= 0 && i < 256 ? h->vals[i] : 0;
        }
    }
    j->bb <<= 16;                       /* no such code: damaged data, go on */
    j->bn -= 16;
    return 0;
}

/* V101FILES: a table's first 9 bits decoded whole, as stb_image does: value
   << 16 | run << 8 | bits used, for a code and its magnitude that fit in 9
   bits together (most of a photo's coefficients); FAC_EOB | bits for the end
   of a block; 0: the long way. ac: an AC table (run, size), else DC (size). */
#define FAC_EOB 0x1000
static void hj_fac(int32_t *fac, hj_t const *h, bool ac)
{
    for(int i = 0; i < 512; i++) {
        fac[i] = 0;
        int e = h->fast[i];
        if(!e) continue;
        int l = e >> 8, r = ac ? (e >> 4) & 15 : 0, s = ac ? e & 15 : e & 255;
        if(ac && !s) { fac[i] = r == 15 ? 15 << 8 | l : r == 0 ? FAC_EOB | l : 0; continue; }
        if(s > 15 || l + s > 9) continue;
        int v = jextend((i >> (9 - l - s)) & ((1 << s) - 1), s);
        fac[i] = (int32_t)((uint32_t)v << 16) | r << 8 | (l + s);
    }
}

static inline int32_t jclamp(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

/* one 8 x 8 block of component c into its plane at (x, y), N x N pixels;
   inN[k]: zig-zag coefficient k is inside the N x N kept */
static void jblock(jpg_t *j, jc_t *c, int N, uint8_t const *inN, uint8_t *out)
{
    int32_t F[64];
    uint16_t const *q = j->q[c->tq];
    hj_t const *ac = &j->ac[c->ta];
    int32_t const *fac = j->fac[c->ta];
    rd_t *r = j->rd;
    uint32_t bb = j->bb;
    int bn = j->bn, s, diff;
    JFILL(j, r, bb, bn);
    int32_t fd = j->fdc[c->td][bb >> 23];
    if(fd) {
        int l = fd & 255;
        bb <<= l;
        bn -= l;
        diff = fd >> 16;
    }
    else {
        j->bb = bb;
        j->bn = bn;
        s = jdecode(j, &j->dc[c->td]);
        if(s > 16) s = 16;
        diff = s ? jextend(jbits(j, s), s) : 0;
        bb = j->bb;
        bn = j->bn;
    }
    c->pred += diff;
    if(c->pred > 32767) c->pred = 32767;
    if(c->pred < -32767) c->pred = -32767;
    for(int v = 0; v < N; v++) for(int u = 0; u < N; u++) F[8 * v + u] = 0;
    F[0] = jclamp(c->pred * (int32_t)q[0]);
    for(int k = 1; k < 64; k++) {
        JFILL(j, r, bb, bn);
        int32_t fe = fac[bb >> 23], v;
        if(fe) {
            int l = fe & 255;
            bb <<= l;
            bn -= l;
            if(fe & FAC_EOB) break;
            k += (fe >> 8) & 15;
            v = fe >> 16;
        }
        else {
            j->bb = bb;
            j->bn = bn;
            int rs = jdecode(j, ac), rr = rs >> 4;
            s = rs & 15;
            if(!s) {
                bb = j->bb;
                bn = j->bn;
                if(rr != 15) break;
                k += 15;
                continue;
            }
            k += rr;
            v = jextend(jbits(j, s), s);
            bb = j->bb;
            bn = j->bn;
        }
        if(k > 63) break;
        if(inN[k]) F[zz[k]] = jclamp(v * (int32_t)q[k]);
    }
    j->bb = bb;
    j->bn = bn;
    idct(F, N, out, c->bw);
}

/* the segment's length (after its 2 bytes), or -1 */
static int jlen(rd_t *r)
{
    int a = rd_byte(r), b = rd_byte(r);
    if(a < 0 || b < 0 || (a << 8 | b) < 2) return -1;
    return (a << 8 | b) - 2;
}

/* EXIF: the orientation tag (1-8; 1 when there is none) */
static int exif_orientation(uint8_t const *b, int n)
{
    if(n < 14 || memcmp(b, "Exif\0\0", 6)) return 1;
    b += 6; n -= 6;
    bool le = b[0] == 'I' && b[1] == 'I';
    if(!le && !(b[0] == 'M' && b[1] == 'M')) return 1;
    #define G16(p) (le ? (p)[0] | (p)[1] << 8 : (p)[0] << 8 | (p)[1])
    #define G32(p) (le ? le32(p) : be32(p))
    uint32_t ifd = G32(b + 4);
    if(ifd > (uint32_t)n - 2 || ifd < 8) return 1;
    int cnt = G16(b + ifd);
    for(int i = 0; i < cnt; i++) {
        uint32_t e = ifd + 2 + 12 * (uint32_t)i;
        if(e + 12 > (uint32_t)n) break;
        if(G16(b + e) == 0x0112) {
            int v = G16(b + e + 8);
            return v >= 1 && v <= 8 ? v : 1;
        }
    }
    #undef G16
    #undef G32
    return 1;
}

static int jpg_headers(jpg_t *j)
{
    rd_t *r = j->rd;
    rd_seek(r, 2);
    while(1) {
        int c = rd_byte(r);
        if(c < 0) { snprintf(j->why, j->wsize, "no picture data"); return CI_DAMAGED; }
        if(c != 0xff) continue;
        int m = rd_byte(r);
        while(m == 0xff) m = rd_byte(r);
        if(m < 0) { snprintf(j->why, j->wsize, "no picture data"); return CI_DAMAGED; }
        if(m == 0 || m == 1 || (m >= 0xd0 && m <= 0xd8)) continue;
        if(m == 0xd9) { snprintf(j->why, j->wsize, "no picture data"); return CI_DAMAGED; }
        int len = jlen(r);
        if(len < 0) { snprintf(j->why, j->wsize, "bad segment"); return CI_DAMAGED; }
        uint32_t end = rd_tell(r) + (uint32_t)len;
        if(m == 0xc0 || m == 0xc1) {
            uint8_t b[6 + 3 * 4];
            if(len < 6 || !rd_read(r, b, 6)) { snprintf(j->why, j->wsize, "bad frame"); return CI_DAMAGED; }
            if(b[0] != 8) { snprintf(j->why, j->wsize, "%d-bit JPEG", b[0]); return CI_UNSUPPORTED; }
            j->h = b[1] << 8 | b[2];
            j->w = b[3] << 8 | b[4];
            j->nc = b[5];
            if(j->nc == 4) { snprintf(j->why, j->wsize, "CMYK JPEG"); return CI_UNSUPPORTED; }
            if((j->nc != 1 && j->nc != 3) || len < 6 + 3 * j->nc || !rd_read(r, b + 6, 3 * j->nc)) { snprintf(j->why, j->wsize, "bad frame"); return CI_DAMAGED; }
            if(!j->w || !j->h) { snprintf(j->why, j->wsize, "no size"); return CI_UNSUPPORTED; }
            j->hmax = j->vmax = 1;
            for(int i = 0; i < j->nc; i++) {
                jc_t *cc = &j->c[i];
                cc->id = b[6 + 3 * i];
                cc->h = b[7 + 3 * i] >> 4;
                cc->v = b[7 + 3 * i] & 15;
                cc->tq = b[8 + 3 * i];
                if(cc->h < 1 || cc->h > 4 || cc->v < 1 || cc->v > 4 || cc->tq > 3) { snprintf(j->why, j->wsize, "bad frame"); return CI_DAMAGED; }
                if(cc->h > j->hmax) j->hmax = cc->h;
                if(cc->v > j->vmax) j->vmax = cc->v;
            }
            if(j->nc == 1) j->c[0].h = j->c[0].v = j->hmax = j->vmax = 1;
            for(int i = 0; i < j->nc; i++)
                if(j->hmax % j->c[i].h || j->vmax % j->c[i].v) { snprintf(j->why, j->wsize, "odd sampling"); return CI_UNSUPPORTED; }
            j->sof = true;
        }
        else if(m == 0xc2 || m == 0xc6 || m == 0xca || m == 0xce) { snprintf(j->why, j->wsize, "progressive JPEG"); return CI_UNSUPPORTED; }
        else if((m >= 0xc3 && m <= 0xcf) && m != 0xc4 && m != 0xc8 && m != 0xcc) { snprintf(j->why, j->wsize, "lossless or arithmetic JPEG"); return CI_UNSUPPORTED; }
        else if(m == 0xc4) {
            while(rd_tell(r) < end) {
                uint8_t t[17], v[256];
                if(!rd_read(r, t, 17)) { snprintf(j->why, j->wsize, "bad table"); return CI_DAMAGED; }
                int n = 0;
                for(int i = 1; i < 17; i++) n += t[i];
                int tc = t[0] >> 4, th = t[0] & 15;
                if(n > 256 || tc > 1 || th > 3 || !rd_read(r, v, n)) { snprintf(j->why, j->wsize, "bad table"); return CI_DAMAGED; }
                if(!hj_build(tc ? &j->ac[th] : &j->dc[th], t + 1, v, n)) { snprintf(j->why, j->wsize, "bad table"); return CI_DAMAGED; }
                hj_fac(tc ? j->fac[th] : j->fdc[th], tc ? &j->ac[th] : &j->dc[th], tc);
            }
        }
        else if(m == 0xdb) {
            while(rd_tell(r) < end) {
                int pq = rd_byte(r);
                if(pq < 0 || (pq >> 4) > 1 || (pq & 15) > 3) { snprintf(j->why, j->wsize, "bad table"); return CI_DAMAGED; }
                for(int i = 0; i < 64; i++) {
                    int a = rd_byte(r), v = a;
                    if(pq >> 4) { int b2 = rd_byte(r); if(b2 < 0) a = -1; else if(a >= 0) v = a << 8 | b2; }
                    if(a < 0) { snprintf(j->why, j->wsize, "bad table"); return CI_DAMAGED; }
                    j->q[pq & 15][i] = (uint16_t)v;
                }
                j->qok[pq & 15] = true;
            }
        }
        else if(m == 0xdd) {
            uint8_t b[2];
            if(len < 2 || !rd_read(r, b, 2)) { snprintf(j->why, j->wsize, "bad restart"); return CI_DAMAGED; }
            j->rst = b[0] << 8 | b[1];
        }
        else if(m == 0xe1 && len >= 14) {
            int n = len < 4096 ? len : 4096;
            uint8_t *b = malloc(n);
            if(b && rd_read(r, b, n)) { int o = exif_orientation(b, n); if(o != 1 || j->orient == 0) j->orient = o; }
            free(b);
        }
        else if(m == 0xee && len >= 12) {
            uint8_t b[12];
            if(rd_read(r, b, 12) && !memcmp(b, "Adobe", 5)) j->rgb = b[11] == 0;
        }
        else if(m == 0xda) {
            if(!j->sof) { snprintf(j->why, j->wsize, "no frame"); return CI_DAMAGED; }
            int ns = rd_byte(r);
            if(ns != j->nc) {
                snprintf(j->why, j->wsize, ns > 0 && ns < j->nc ? "non-interleaved JPEG" : "bad scan");
                return ns > 0 && ns < j->nc ? CI_UNSUPPORTED : CI_DAMAGED;
            }
            for(int i = 0; i < ns; i++) {
                int id = rd_byte(r), t = rd_byte(r), k = 0;
                while(k < j->nc && j->c[k].id != id) k++;
                if(k == j->nc || t < 0 || (t >> 4) > 3 || (t & 15) > 3) { snprintf(j->why, j->wsize, "bad scan"); return CI_DAMAGED; }
                j->c[k].td = t >> 4;
                j->c[k].ta = t & 15;
                if(!j->dc[t >> 4].ok || !j->ac[t & 15].ok || !j->qok[j->c[k].tq]) { snprintf(j->why, j->wsize, "a table is missing"); return CI_DAMAGED; }
            }
            int ss = rd_byte(r), se = rd_byte(r), a = rd_byte(r);
            if(ss != 0 || se != 63 || a != 0) { snprintf(j->why, j->wsize, "progressive JPEG"); return CI_UNSUPPORTED; }
            return CI_OK;
        }
        rd_seek(r, end);
    }
}

static int jpg_decode(rd_t *r, int maxw, int maxh, cimg_t *out, char *why, int wsize)
{
    jpg_t *j = calloc(1, sizeof *j);
    if(!j) return CI_MEMORY;
    j->rd = r; j->why = why; j->wsize = wsize;
    int rc = jpg_headers(j);
    sc_t sc;
    memset(&sc, 0, sizeof sc);
    bool scaling = false;
    uint8_t *rgb = NULL;
    if(rc != CI_OK) goto out;
    if((uint64_t)j->w * j->h > CIMG_MAX_PIXELS) { snprintf(why, wsize, "size %dx%d", j->w, j->h); rc = CI_UNSUPPORTED; goto out; }
    int rot = j->orient ? j->orient : 1;
    uint32_t W = (uint32_t)(rot >= 5 ? j->h : j->w), H = (uint32_t)(rot >= 5 ? j->w : j->h);
    int DW, DH;
    fit(W, H, maxw, maxh, &DW, &DH);
    int tw = rot >= 5 ? DH : DW, th = rot >= 5 ? DW : DH;
    /* the smallest DCT scale that still gives at least the result's size */
    int N = 1;
    while(N < 8 && ((j->w * N + 7) / 8 < tw || (j->h * N + 7) / 8 < th)) N *= 2;
    int sw = (j->w * N + 7) / 8, sh = (j->h * N + 7) / 8;
    out->fw = (int)W; out->fh = (int)H;
    int mw = 8 * j->hmax, mh = 8 * j->vmax;
    int mcux = (j->w + mw - 1) / mw, mcuy = (j->h + mh - 1) / mh;
    if((rc = sc_init(&sc, sw, sh, tw, th, rot, out)) != CI_OK) goto out;
    scaling = true;
    rgb = malloc((size_t)sc.m * 3 + 3);
    if(!rgb) { rc = CI_MEMORY; goto out; }
    for(int i = 0; i < j->nc; i++) {
        jc_t *c = &j->c[i];
        c->bw = mcux * c->h * N;
        c->plane = malloc((size_t)c->bw * c->v * N);
        c->cx = malloc(sizeof *c->cx * sc.m);
        if(!c->plane || !c->cx) { rc = CI_MEMORY; goto out; }
        for(int k = 0; k < sc.m; k++) c->cx[k] = (int32_t)((int64_t)sc.xs[k] * c->h / j->hmax);
    }
    uint8_t inN[64];
    for(int k = 0; k < 64; k++) inN[k] = (zz[k] >> 3) < N && (zz[k] & 7) < N && k > 0;
    int mcuh = mh * N / 8, left = j->rst, nextrst = 0;
    for(int my = 0; my < mcuy; my++) {
        for(int mx = 0; mx < mcux; mx++) {
            if(j->rst && !left) {
                /* a restart: the marker, then fresh bits and predictions */
                if(j->marker < 0xd0 || j->marker > 0xd7) {
                    if(!j->marker) {
                        int c;
                        while((c = rd_byte(r)) >= 0) {
                            if(c != 0xff) continue;
                            int m = rd_byte(r);
                            while(m == 0xff) m = rd_byte(r);
                            if(m >= 0xd0 && m <= 0xd7) { j->marker = m; break; }
                            if(m > 0) { j->marker = m; break; }
                        }
                    }
                }
                if(j->marker >= 0xd0 && j->marker <= 0xd7) { j->marker = 0; j->fake = 0; }
                j->bb = 0;
                j->bn = 0;
                for(int i = 0; i < j->nc; i++) j->c[i].pred = 0;
                left = j->rst;
                nextrst = (nextrst + 1) & 7;
            }
            for(int i = 0; i < j->nc; i++) {
                jc_t *c = &j->c[i];
                for(int by = 0; by < c->v; by++) for(int bx = 0; bx < c->h; bx++)
                    jblock(j, c, N, inN, c->plane + (size_t)by * N * c->bw + (size_t)(mx * c->h + bx) * N);
            }
            if(j->rst) left--;
        }
        /* this MCU row's samples to the scaler */
        for(int ry = 0; ry < mcuh; ry++) {
            int sy = my * mcuh + ry;
            if(sy >= sh) break;
            if(!sc_wants(&sc, sy)) continue;
            uint8_t *o = rgb;
            jc_t *c0 = &j->c[0];
            uint8_t const *Y = c0->plane + (size_t)(ry * c0->v / j->vmax) * c0->bw;
            if(j->nc == 1) {
                for(int k = 0; k < sc.m; k++, o += 3) o[0] = o[1] = o[2] = Y[c0->cx[k]];
            }
            else {
                jc_t *c1 = &j->c[1], *c2 = &j->c[2];
                uint8_t const *Cb = c1->plane + (size_t)(ry * c1->v / j->vmax) * c1->bw;
                uint8_t const *Cr = c2->plane + (size_t)(ry * c2->v / j->vmax) * c2->bw;
                for(int k = 0; k < sc.m; k++, o += 3) {
                    int y = Y[c0->cx[k]], cb = Cb[c1->cx[k]], cr = Cr[c2->cx[k]];
                    if(j->rgb) { o[0] = (uint8_t)y; o[1] = (uint8_t)cb; o[2] = (uint8_t)cr; continue; }
                    cb -= 128;
                    cr -= 128;
                    int yy = y << 16;
                    o[0] = (uint8_t)clamp8((yy + 91881 * cr + 32768) >> 16);
                    o[1] = (uint8_t)clamp8((yy - 22554 * cb - 46802 * cr + 32768) >> 16);
                    o[2] = (uint8_t)clamp8((yy + 116130 * cb + 32768) >> 16);
                }
            }
            sc_put(&sc, sy, rgb);
        }
        if(rd_tick(r)) { rc = CI_STOPPED; goto out; }
        if(j->fake > 4096 && (j->marker < 0xd0 || j->marker > 0xd7)) break;   /* the data ran out: the rest stays white */
    }
out:
    if(scaling) sc_done(&sc);
    free(rgb);
    for(int i = 0; i < 3; i++) { free(j->c[i].plane); free(j->c[i].cx); }
    free(j);
    return rc;
}

//--- BMP ------------------------------------------------------------------------------

static int mask_shift(uint32_t m, int *bits)
{
    int s = 0;
    if(!m) { *bits = 0; return 0; }
    while(!(m & 1)) { m >>= 1; s++; }
    int b = 0;
    while(m & 1) { m >>= 1; b++; }
    *bits = b;
    return s;
}
static inline int mask_get(uint32_t v, uint32_t m, int s, int b)
{
    if(!b) return 0;
    uint32_t x = (v & m) >> s;
    return b >= 8 ? (int)(x >> (b - 8)) : (int)(x * 255 / ((1u << b) - 1));
}

static int bmp_decode(rd_t *r, int maxw, int maxh, cimg_t *out, char *why, int wsize)
{
    uint8_t h[70];
    memset(h, 0, sizeof h);
    rd_seek(r, 0);
    if(!rd_read(r, h, 18)) { snprintf(why, wsize, "no header"); return CI_DAMAGED; }
    uint32_t data = le32(h + 10), dib = le32(h + 14);
    int32_t w, hh;
    int bpp, comp = 0, ncol = 0;
    if(dib == 12) {
        if(!rd_read(r, h + 18, 8)) { snprintf(why, wsize, "no header"); return CI_DAMAGED; }
        w = le16(h + 18); hh = le16(h + 20); bpp = le16(h + 24);
    }
    else if(dib >= 40 && dib <= 256) {
        if(!rd_read(r, h + 18, 52)) memset(h + 58, 0, 12);
        w = (int32_t)le32(h + 18); hh = (int32_t)le32(h + 22); bpp = le16(h + 28);
        comp = (int)le32(h + 30); ncol = (int)le32(h + 46);
    }
    else { snprintf(why, wsize, "bad header"); return CI_DAMAGED; }
    bool topdown = hh < 0;
    if(hh == INT32_MIN) { snprintf(why, wsize, "bad size"); return CI_DAMAGED; }
    if(topdown) hh = -hh;
    if(w <= 0 || hh <= 0) { snprintf(why, wsize, "bad size"); return CI_DAMAGED; }
    if(w > CIMG_MAX_SIDE || hh > CIMG_MAX_SIDE) { snprintf(why, wsize, "size %dx%d", (int)w, (int)hh); return CI_UNSUPPORTED; }
    if(comp == 1 || comp == 2) { snprintf(why, wsize, "compressed BMP"); return CI_UNSUPPORTED; }
    if((comp != 0 && comp != 3 && comp != 6) || (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32)) {
        snprintf(why, wsize, comp == 4 || comp == 5 ? "compressed BMP" : "bad format");
        return comp == 4 || comp == 5 ? CI_UNSUPPORTED : CI_DAMAGED;
    }
    uint32_t mr, mg, mb;
    if(comp == 3 || comp == 6) {
        if(bpp != 16 && bpp != 32) { snprintf(why, wsize, "bad format"); return CI_DAMAGED; }
        mr = le32(h + 54); mg = le32(h + 58); mb = le32(h + 62);
        if(dib == 40) {                 /* the masks follow the 40-byte header */
            uint8_t m[12];
            rd_seek(r, 54);
            if(!rd_read(r, m, 12)) { snprintf(why, wsize, "no masks"); return CI_DAMAGED; }
            mr = le32(m); mg = le32(m + 4); mb = le32(m + 8);
        }
    }
    else if(bpp == 16) { mr = 0x7c00; mg = 0x3e0; mb = 0x1f; }
    else { mr = 0xff0000; mg = 0xff00; mb = 0xff; }
    int sr, sg, sb, br, bg, bb;
    sr = mask_shift(mr, &br); sg = mask_shift(mg, &bg); sb = mask_shift(mb, &bb);
    uint8_t pal[256 * 3];
    memset(pal, 0, sizeof pal);
    if(bpp <= 8) {
        int n = ncol > 0 && ncol <= (1 << bpp) ? ncol : 1 << bpp, es = dib == 12 ? 3 : 4;
        rd_seek(r, 14 + dib);
        for(int i = 0; i < n; i++) {
            uint8_t e[4];
            if(!rd_read(r, e, es)) { snprintf(why, wsize, "no palette"); return CI_DAMAGED; }
            pal[3 * i] = e[2]; pal[3 * i + 1] = e[1]; pal[3 * i + 2] = e[0];
        }
    }
    uint32_t stride = (((uint32_t)w * (uint32_t)bpp + 31) / 32) * 4;
    if(stride > RD_CAP) { snprintf(why, wsize, "too wide"); return CI_UNSUPPORTED; }
    if(data >= r->src->size) { snprintf(why, wsize, "no picture data"); return CI_DAMAGED; }
    int dw, dh;
    fit((uint32_t)w, (uint32_t)hh, maxw, maxh, &dw, &dh);
    out->fw = (int)w; out->fh = (int)hh;
    sc_t sc;
    int rc = sc_init(&sc, (int)w, (int)hh, dw, dh, 1, out);
    if(rc != CI_OK) return rc;
    uint8_t *rgb = malloc((size_t)sc.m * 3 + 3);
    if(!rgb) { sc_done(&sc); return CI_MEMORY; }
    for(int32_t k = 0; k < hh; k++) {
        int sy = topdown ? (int)k : (int)(hh - 1 - k);
        if(!sc_wants(&sc, sy)) continue;
        uint8_t const *row = rd_need(r, data + (uint32_t)k * stride, (int)stride);
        if(!row) { snprintf(why, wsize, "cut short"); break; }        /* the rest stays white */
        uint8_t *o = rgb;
        for(int i = 0; i < sc.m; i++, o += 3) {
            int x = sc.xs[i];
            if(bpp <= 8) {
                int bit = x * bpp, v = (row[bit >> 3] >> (8 - bpp - (bit & 7))) & ((1 << bpp) - 1);
                o[0] = pal[3 * v]; o[1] = pal[3 * v + 1]; o[2] = pal[3 * v + 2];
            }
            else if(bpp == 24) { o[0] = row[3 * x + 2]; o[1] = row[3 * x + 1]; o[2] = row[3 * x]; }
            else {
                uint32_t v = bpp == 16 ? (uint32_t)le16(row + 2 * x) : le32(row + 4 * x);
                o[0] = (uint8_t)mask_get(v, mr, sr, br); o[1] = (uint8_t)mask_get(v, mg, sg, bg); o[2] = (uint8_t)mask_get(v, mb, sb, bb);
            }
        }
        sc_put(&sc, sy, rgb);
        if((k & 31) == 31 && rd_tick(r)) { rc = CI_STOPPED; break; }
    }
    free(rgb);
    sc_done(&sc);
    return rc;
}

//--- Which kind, and the way in --------------------------------------------------------

int cimg_sniff(uint8_t const *b, int n)
{
    if(n >= 8 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) return CK_PNG;
    if(n >= 3 && b[0] == 0xff && b[1] == 0xd8 && b[2] == 0xff) return CK_JPEG;
    if(n >= 14 && b[0] == 'B' && b[1] == 'M') return CK_BMP;
    if(n >= 4 && !memcmp(b, "GIF8", 4)) return CK_GIF;
    if(n >= 12 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WEBP", 4)) return CK_WEBP;
    if(n >= 12 && !memcmp(b + 4, "ftyp", 4)) return CK_HEIC;
    if(n >= 4 && (!memcmp(b, "II*\0", 4) || !memcmp(b, "MM\0*", 4))) return CK_TIFF;
    if(n >= 4 && !memcmp(b, "%PDF", 4)) return CK_PDF;
    if(n >= 4 && !memcmp(b, "CUIM", 4)) return CK_CUI;
    return CK_NONE;
}

int cimg_decode(cimg_src_t *src, int maxw, int maxh, cimg_t *out, char *why, int wsize)
{
    memset(out, 0, sizeof *out);
    why[0] = 0;
    if(maxw < 1 || maxh < 1) return CI_MEMORY;
    uint8_t head[16];
    int n = src->size < 16 ? (int)src->size : 16;
    if(n <= 0 || src->read(src->ctx, 0, head, n) != n) { snprintf(why, wsize, "empty file"); return CI_DAMAGED; }
    int kind = cimg_sniff(head, n);
    static char const *const names[] = { "", "", "", "", "GIF picture", "WebP picture", "HEIC photo", "TIFF picture", "", "" };
    if(kind != CK_PNG && kind != CK_JPEG && kind != CK_BMP) {
        snprintf(why, wsize, "%s", kind ? names[kind] : "not a picture");
        return kind ? CI_UNSUPPORTED : CI_DAMAGED;
    }
    rd_t r;
    memset(&r, 0, sizeof r);
    r.src = src;
    r.cap = RD_BIG;
    r.buf = malloc(RD_BIG);
    if(!r.buf) { r.cap = RD_CAP; r.buf = malloc(RD_CAP); }
    if(!r.buf) return CI_MEMORY;
    int rc = kind == CK_PNG ? png_decode(&r, maxw, maxh, out, why, wsize)
           : kind == CK_JPEG ? jpg_decode(&r, maxw, maxh, out, why, wsize)
           : bmp_decode(&r, maxw, maxh, out, why, wsize);
    free(r.buf);
    if(rc != CI_OK && rc != CI_DAMAGED) { free(out->px); out->px = NULL; }
    if(rc == CI_DAMAGED && out->px) {
        /* a picture cut short shows what was there; with nothing, it says so */
        if(!strcmp(why, "rows missing") || !strcmp(why, "cut short") || !strcmp(why, "data cut short")) return CI_OK;
        free(out->px);
        out->px = NULL;
    }
    if(rc == CI_MEMORY) snprintf(why, wsize, "not enough memory");
    /* the viewer shows the reason: never none (sim --cudb-fuzz checks) */
    if(rc != CI_OK && rc != CI_STOPPED && !why[0]) snprintf(why, wsize, "bad data");
    return rc;
}
