/* cg: Screen Receiver for our own program: scrfast.h */
#include "scrfast.h"
#include "scrproto.h"
#include <string.h>

#define PIECE 0x4000            /* of one piece, at most */
#define MOST (2 * FAST_W + 32)  /* a row in pieces, at most */
#define HEAD 48                 /* the header, number and flags */
enum { PIXELS = 0x0000, SAME = 0x4000, KEEP = 0x8000, NOTHING = 0xC000, MOVE = 0xC001 };

void fast_init(fast_t *f, uint8_t *room)
{
    memset(f, 0, sizeof *f);
    f->now = (uint16_t *)(void *)room;
    f->there = f->now + FAST_W * FAST_H;
    f->slot[0] = room + 2 * FAST_W * FAST_H * 2;
    f->slot[1] = f->slot[0] + FAST_SLOT;
}

//--- The interrupt's -------------------------------------------------------------------

static void le32(uint8_t *p, uint32_t v) { p[3] = v >> 24; p[2] = v >> 16; p[1] = v >> 8; p[0] = v; }

static void head(uint8_t *p, char const *name, uint32_t size)
{
    memset(p, 0, 44);
    le32(p, 0x100);
    le32(p + 4, size);
    memcpy(p + 12, "cg", 2);
    memcpy(p + 28, name, strlen(name));
}

void fast_reset(fast_t *f)
{
    f->watched = f->again = f->info = false;
    f->at = 0;
    f->gone = f->made;
}

void fast_given(fast_t *f, uint8_t const *p, int n)
{
    if(n < 44 || memcmp(p + 12, "cg", 3)) return;
    char const *name = (char const *)p + 28;
    if(!memcmp(name, "cgview", 7)) {
        f->got = f->number;
        f->watched = f->again = f->info = true;
    }
    else if(!memcmp(name, "bye", 4)) f->watched = false;
    else if(!memcmp(name, "got", 4) && n >= 46) {
        uint16_t v = (uint16_t)(p[44] << 8 | p[45]);
        /* (one of before the last "cgview" says nothing) */
        if((int16_t)(v - f->got) > 0 && (int16_t)(f->number - v) >= 0) f->got = v;
    }
}

int fast_next(fast_t *f, int max, uint8_t const **p)
{
    if(!f->at && f->info) {
        f->info = false;
        head(f->say, "info", 8);
        uint8_t const what[8] = { FAST_W & 0xff, FAST_W >> 8, FAST_H, 0, 0, 0, 0, 0 };
        memcpy(f->say + 44, what, 8);
        *p = f->say;
        return 52;
    }
    if(f->gone == f->made) return 0;
    int k = f->gone & 1;
    int n = (int)(f->size[k] - f->at);
    if(n > max) n = max;
    *p = f->slot[k] + f->at;
    f->at += (uint32_t)n;
    /* the bytes are copied before anything else is asked: the key wait can't get in between */
    if(f->at == f->size[k]) { f->at = 0; f->gone++; }
    return n;
}

/* On the bus as gint's own link is, number for number: Windows asks for a driver once for both */
int fast_descriptor(int type, int num, bool fast, uint8_t out[64])
{
    static char const name[] = "fx-CG100 CG100+ Screen";
    int n = scr_descriptor(type, num, fast, out);
    if(!n) return 0;
    if(type == 1) { out[12] = 0x77; out[13] = 0x01; }
    if(type == 2 || type == 7) { out[14] = 0xFF; out[15] = 0x77; out[16] = 0; }
    if(type == 3 && num == 2) {
        n = 2;
        for(char const *t = name; *t; t++) { out[n++] = (uint8_t)*t; out[n++] = 0; }
        out[0] = (uint8_t)n;
    }
    return n;
}

//--- Looking ---------------------------------------------------------------------------

static int flying(fast_t const *f) { return (uint16_t)(f->number - f->got); }
bool fast_ready(fast_t const *f) { return f->watched && flying(f) < 2; }
bool fast_late(fast_t const *f, uint32_t ms) { return flying(f) && ms - f->sent_at > FAST_LATE_MS; }

void fast_look(fast_t *f)
{
    f->looking = true;
    f->row = 0;
}

uint16_t *fast_line(fast_t *f) { return f->now + f->row * FAST_W; }

static bool same(uint16_t const *a, uint16_t const *b)
{
    uint32_t const *p = (uint32_t const *)(void const *)a, *q = (uint32_t const *)(void const *)b;
    for(int i = 0; i < FAST_W / 2; i++) if(p[i] != q[i]) return false;
    return true;
}

/* Without the edges: a list scrolls, its bar doesn't */
static uint32_t hash(uint16_t const *a)
{
    uint32_t const *p = (uint32_t const *)(void const *)a;
    uint32_t h = 0;
    for(int i = 4; i < 180; i++) h = (h ^ p[i]) * 0x01000193u ^ h >> 15;
    return h;
}

/* Rows that are there already, further up or down: the most of them that one move puts in their place */
static void find_move(fast_t *f)
{
    static uint8_t head_of[256], votes[2 * FAST_H];     /* row + 1 */
    memset(head_of, 0, sizeof head_of);
    memset(votes, 0, sizeof votes);
    for(int y = 0; y < FAST_H; y++) {
        uint8_t *h = &head_of[f->was[y] >> 24 ^ (f->was[y] & 0xff)];
        if(!*h) *h = (uint8_t)(y + 1);
        else if(*h != 255 && f->was[*h - 1] == f->was[y]) *h = 255;   /* like another, an empty one: says nothing */
    }
    int best = 0, by = 0;
    for(int y = 0; y < FAST_H; y++) {
        if(!f->differs[y]) continue;
        int h = head_of[f->hash[y] >> 24 ^ (f->hash[y] & 0xff)];
        if(!h || h == 255 || f->was[h - 1] != f->hash[y] || h - 1 == y) continue;
        int v = h - 1 - y + FAST_H;
        if(++votes[v] > best) { best = votes[v]; by = v - FAST_H; }
    }
    if(best < 4) return;
    int sum = 0, from = 0, most = 0, a = 0, b = 0;
    for(int y = by < 0 ? -by : 0; y < FAST_H && y + by < FAST_H; y++) {
        if(sum <= 0) { sum = 0; from = y; }
        if(f->hash[y] == f->was[y + by]) sum += f->differs[y];
        else sum -= !f->differs[y];
        if(sum > most) { most = sum; a = from; b = y + 1; }
    }
    if(most < 8) return;
    f->to = (uint8_t)a;
    f->from = (uint8_t)(a + by);
    f->rows = (uint8_t)(b - a);
}

static void looked(fast_t *f)
{
    f->looking = false;
    f->whole = f->again;
    f->rows = 0;
    bool any = f->whole;
    for(int y = 0; y < FAST_H && !any; y++) any = f->differs[y];
    if(!any) return;
    if(f->whole) f->again = false;
    else find_move(f);
    f->sending = f->first = true;
    f->row = 0;
}

void fast_seen(fast_t *f)
{
    int y = f->row;
    uint16_t const *l = f->now + y * FAST_W;
    f->differs[y] = !same(l, f->there + y * FAST_W);
    f->hash[y] = f->differs[y] || f->again ? hash(l) : f->was[y];
    if(++f->row == FAST_H) looked(f);
}

//--- Sending ---------------------------------------------------------------------------

static uint16_t *keep(uint16_t *o, int *n)
{
    for(; *n > PIECE; *n -= PIECE) *o++ = KEEP | (PIECE - 1);
    if(*n) *o++ = (uint16_t)(KEEP | (*n - 1));
    *n = 0;
    return o;
}

static uint16_t *pixels(uint16_t *o, uint16_t const *p, int n, int *kept)
{
    if(!n) return o;
    o = keep(o, kept);
    *o++ = (uint16_t)(PIXELS | (n - 1));
    memcpy(o, p, (size_t)n * 2);
    return o + n;
}

/* A row; what stays as it is at its end is left in kept, for the next */
static uint16_t *pieces(uint16_t *o, uint16_t const *c, uint16_t const *was, int *kept)
{
    int x = 0, begun = 0;
    while(x < FAST_W) {
        int k = x;
        if(c[x] == was[x]) {
            while(k < FAST_W && c[k] == was[k]) k++;
            if(k - x < 3 && k < FAST_W && x > begun) { x = k; continue; }
            o = pixels(o, c + begun, x - begun, kept);
            *kept += k - x;
        }
        else {
            while(k < FAST_W && c[k] == c[x]) k++;
            if(k - x < 4) { x = k; continue; }
            o = pixels(o, c + begun, x - begun, kept);
            o = keep(o, kept);
            *o++ = (uint16_t)(SAME | (k - x - 1));
            *o++ = c[x];
        }
        x = begun = k;
    }
    return pixels(o, c + begun, x - begun, kept);
}

bool fast_free(fast_t const *f) { return f->made - f->gone < 2; }

void fast_make(fast_t *f, uint32_t ms)
{
    f->sent_at = ms;
    if(f->first) f->number++;
    int k = f->made & 1, flags = f->first && f->whole ? FAST_FIRST : 0;
    uint8_t *b = f->slot[k];
    uint16_t *const begin = (uint16_t *)(void *)(b + HEAD), *const end = (uint16_t *)(void *)(b + FAST_SLOT - MOST);
    uint16_t *o = begin;
    if(f->first && f->rows) {
        uint16_t const m[7] = { MOVE, 0, f->to, FAST_W, f->rows, 0, f->from };
        memcpy(o, m, sizeof m);
        o += 7;
        memmove(f->there + f->to * FAST_W, f->there + f->from * FAST_W, (size_t)f->rows * FAST_W * 2);
        for(int y = f->to; y < f->to + f->rows; y++) f->differs[y] = !same(f->now + y * FAST_W, f->there + y * FAST_W);
    }
    f->first = false;
    int y = f->row, kept = y * FAST_W;
    for(; y < FAST_H && o < end; y++) {
        uint16_t const *c = f->now + y * FAST_W;
        uint16_t *there = f->there + y * FAST_W;
        if(f->whole) for(int x = 0; x < FAST_W; x++) there[x] = (uint16_t)~c[x];     /* nothing is there */
        else if(!f->differs[y]) { kept += FAST_W; continue; }
        o = pieces(o, c, there, &kept);
        memcpy(there, c, FAST_W * 2);
    }
    f->row = (uint8_t)y;
    if(y == FAST_H) {
        flags |= FAST_LAST;
        f->sending = false;
        memcpy(f->was, f->hash, sizeof f->was);
    }
    int n = (int)(o - begin) * 2 + HEAD;
    if(!(n % 512)) { *o++ = NOTHING; n += 2; }
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    for(uint16_t *p = begin; p < o; p++) *p = (uint16_t)(*p << 8 | *p >> 8);
#endif
    head(b, "area", (uint32_t)n - 44);
    b[44] = (uint8_t)(f->number >> 8);
    b[45] = (uint8_t)f->number;
    b[46] = 0;
    b[47] = (uint8_t)flags;
    f->size[k] = (uint32_t)n;
}
