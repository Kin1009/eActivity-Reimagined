/* cg: Screen Receiver, what is said over the cable: scrproto.h. Written from how OS 02.20 behaves; none of its code or tables. */
#include "scrproto.h"
#include <string.h>

enum { SCR_SENSE_NOMEDIUM, SCR_SENSE_UNKNOWN };

static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void le32(uint8_t *p, uint32_t v) { p[3] = v >> 24; p[2] = v >> 16; p[1] = v >> 8; p[0] = v; }
static uint32_t rd_be32(uint8_t const *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t rd_le32(uint8_t const *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static void hex(uint8_t *p, uint32_t v, int digits)
{
    while(digits-- > 0) { p[digits] = (uint8_t)"0123456789ABCDEF"[v & 15]; v >>= 4; }
}

//--- The stream ------------------------------------------------------------------------

/* "who is there": its type, five characters, and the check sum: two digits of minus the sum of all after the first byte */
static uint8_t const check_packet[8] = { 0x16, 'C', 'A', 'L', '0', '0', 'D', '0' };

void scr_init(scr_t *s, uint8_t *room)
{
    memset(s, 0, sizeof *s);
    s->packet = room + 2;                               /* (its pixels on 4: they are compared and copied by words) */
    s->slot[0] = room + 2 + SCR_PACKET + 2;             /* (26 + 2: on 4 again; 30 before a rectangle's: 2 more) */
    s->slot[1] = s->slot[0] + SCR_SLOT;
    memset(s->packet, 0, SCR_PACKET);
}

void scr_gone(scr_t *s)
{
    s->state = SCR_OFF;
    s->out = s->next = NULL;
    s->out_n = s->next_n = 0;
    s->pic = s->frozen = s->missed = s->known = false;
    s->in_n = 0;
    s->era++;
}

void scr_configured(scr_t *s, uint32_t now)
{
    scr_gone(s);
    s->out = check_packet;
    s->out_n = sizeof check_packet;
    s->heard = now;
    s->whole = true;
    s->state = SCR_CHECK;
}

void scr_taken(scr_t *s, uint32_t n, uint32_t now)
{
    if(n > s->out_n) n = s->out_n;
    s->out += n;
    s->out_n -= n;
    s->heard = now;
    if(!n || s->out_n) return;
    if(!s->pic) { s->asked = now; return; }
    s->pics++;
    s->out = s->next;
    s->out_n = s->next_n;
    s->next_n = 0;
    if(!s->out_n) s->pic = s->frozen = false;           /* (nothing is ever put after the whole picture) */
}

/* Its answer: 0x06, five characters (its version), the check sum. What else it sends means nothing to us */
void scr_given(scr_t *s, uint8_t const *p, uint32_t n, uint32_t now)
{
    s->heard = now;
    while(n--) {
        uint8_t b = *p++;
        if(!s->in_n && b != 0x06) continue;
        s->in[s->in_n++] = b;
        if(s->in_n < 8) continue;
        s->in_n = 0;
        uint8_t sum = 0, want[2];
        for(int i = 1; i < 6; i++) sum += s->in[i];
        hex(want, (uint8_t)-sum, 2);
        if(!memcmp(want, s->in + 6, 2) && s->state == SCR_CHECK && !s->out_n) { s->state = SCR_READY; s->known = true; }
    }
}

void scr_tick(scr_t *s, uint32_t now)
{
    if(s->state == SCR_CHECK && !s->out_n && s->known && (int32_t)(now - s->asked) >= SCR_KNOWN_MS) s->state = SCR_READY;
    if(s->state == SCR_CHECK && !s->out_n && !s->missed && (int32_t)(now - s->asked) >= SCR_ASK_MS) {
        s->out = check_packet;
        s->out_n = sizeof check_packet;
    }
    if(s->state != SCR_OFF && !s->missed && (int32_t)(now - s->heard) >= SCR_QUIET_MS) {
        /* the program was closed, in the middle of a picture perhaps: the rest is of no use to the next one */
        s->missed = true;
        if(s->pic) { s->pic = s->frozen = false; s->out_n = s->next_n = 0; }
        s->whole = true;
        s->era++;
    }
}

//--- What has changed ------------------------------------------------------------------

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define BE(w) (w)
#else
#define BE(w) __builtin_bswap32(w)
#endif
typedef uint32_t __attribute__((may_alias)) word_t;

bool scr_room(scr_t const *s)
{
    return s->state == SCR_READY && !s->missed && !s->frozen && !s->next_n && s->out_n <= SCR_SOON;
}

void scr_row(scr_t *s, int y, uint16_t const *px)
{
    word_t *d = (word_t *)(void *)(s->packet + SCR_HEAD + y * SCR_W * 2);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    word_t const *src = (word_t const *)(void const *)px;
#else
    word_t row[SCR_W / 2], *src = row;
    for(int x = 0; x < SCR_W / 2; x++) row[x] = BE((uint32_t)px[2 * x] << 16 | px[2 * x + 1]);
#endif
    uint32_t new = 0;
    for(int t = 0; t < SCR_W / SCR_TW; t++, d += SCR_TW / 2, src += SCR_TW / 2) {
        uint32_t diff = 0;
        for(int i = 0; i < SCR_TW / 2; i++) diff |= d[i] ^ src[i];
        if(!diff) continue;
        new |= 1u << t;
        for(int i = 0; i < SCR_TW / 2; i++) d[i] = src[i];
    }
    s->seen[y / SCR_TH] |= new;
}

static int bits(uint32_t v)
{
    int n = 0;
    for(; v; v &= v - 1) n++;
    return n;
}

void scr_seen(scr_t *s, uint32_t now)
{
    int n = 0;
    for(int r = 0; r < SCR_TROWS; r++) {
        n += bits(s->seen[r]);
        s->dirty[r] |= s->seen[r];
        s->seen[r] = 0;
    }
    if(n <= (s->eight ? SCR_BIG8 : SCR_BIG)) return;
    if(s->big && now - s->big < SCR_MOVING_MS) s->moving = true;
    s->big = now | 1;                                   /* (0: never) */
}

static bool is_dirty(scr_t const *s)
{
    for(int r = 0; r < SCR_TROWS; r++) if(s->dirty[r]) return true;
    return false;
}

static bool is_still(scr_t const *s, uint32_t now) { return (int32_t)(now - s->big) >= SCR_STILL_MS; }

bool scr_due(scr_t const *s, uint32_t now) { return s->whole || is_dirty(s) || (s->eight && is_still(s, now)); }
bool scr_wants(scr_t const *s) { return s->whole || s->pic || s->eight || is_dirty(s); }

/* What Casio's program needs for a rectangle, in its rounds of 6 ms */
static int rounds(int w, int h, bool eight)
{
    uint32_t n = (uint32_t)(w * h) * SCR_TW * SCR_TH;
    n = eight ? n / 2 : n * 2;
    return 2 + (int)((n + SCR_PHEAD + 2 + 4095) / 4096);
}

/* The next rectangle, in tiles: a row of them and those below it, as long as one packet is not slower than two */
static bool pick(scr_t *s, int *px, int *py, int *pw, int *ph)
{
    int r = s->from;
    for(int i = 0; i < SCR_TROWS && !s->dirty[r]; i++) r = r + 1 < SCR_TROWS ? r + 1 : 0;
    if(!s->dirty[r]) return false;
    int most = SCR_PIECE / (s->eight ? 1 : 4) / (SCR_TW * SCR_TH / 2);
    int top = r, end = r + 1;
    uint32_t all = s->dirty[r];
#define LEFT(m) __builtin_ctz(m)
#define WIDE(m) (32 - __builtin_clz(m) - __builtin_ctz(m))
    for(int k = end; k < SCR_TROWS; k++) {
        uint32_t m = s->dirty[k];
        if(!m) continue;
        uint32_t both = all | m;
        if(WIDE(both) * (k + 1 - top) > most) break;
        if(rounds(WIDE(both), k + 1 - top, s->eight) > rounds(WIDE(all), end - top, s->eight) + rounds(WIDE(m), 1, s->eight)) break;
        all = both;
        end = k + 1;
    }
    /* Two things far apart beside each other: one now and one later, if that is quicker */
    int gap = 0, at = 0;
    for(int x = LEFT(all), run = 0; x < LEFT(all) + WIDE(all); x++) {
        run = all >> x & 1 ? 0 : run + 1;
        if(run > gap) { gap = run; at = x + 1; }
    }
    if(gap) {
        uint32_t left = all & ((1u << at) - 1), right = all & ~((1u << at) - 1);
        if(rounds(WIDE(left), end - top, s->eight) + rounds(WIDE(right), end - top, s->eight) < rounds(WIDE(all), end - top, s->eight)) {
            all = s->side ? right : left;
            s->side = !s->side;
        }
    }
    *px = LEFT(all); *pw = WIDE(all); *py = top; *ph = end - top;
    uint32_t mask = ((1u << *pw) - 1) << *px;
    bool rest = false;
    for(int k = top; k < end; k++) rest |= (s->dirty[k] &= ~mask) != 0;
    s->from = (uint8_t)(rest ? top : end < SCR_TROWS ? end : 0);        /* (all get their turn, also below something that never stops) */
    return true;
}

/* The sum of n words' bytes: only its last 8 bits count */
static uint32_t add_up(word_t const *p, int n)
{
    uint32_t sum = 0;
    while(n > 0) {
        uint32_t two = 0;                               /* (two sums of 16 bits: room for 128 words) */
        int k = n < 128 ? n : 128;
        for(n -= k; k; k--) { uint32_t w = *p++; two += (w & 0x00FF00FF) + (w >> 8 & 0x00FF00FF); }
        sum += two + (two >> 16);
    }
    return sum;
}

static int finish(uint8_t *p, int head, int n, uint32_t sum)
{
    for(int i = 1; i < head; i++) sum += p[i];
    hex(p + head + n, (uint8_t)-sum, 2);
    return head + n + 2;
}

static int whole_head(uint8_t *p, uint32_t n, char const *colours)
{
    memcpy(p, "\x0BTYPZ2", 6);
    hex(p + 6, n, 8);
    hex(p + 14, SCR_H, 4);
    hex(p + 18, SCR_W, 4);
    memcpy(p + 22, colours, 4);
    return SCR_HEAD;
}

/* A rectangle's pixels: as they are, or four bits each, red 8, green 4, blue 2, whichever half they are in. Gives the sum */
static uint32_t copy(scr_t const *s, uint8_t *to, int x, int y, int w, int h, bool eight)
{
    word_t *d = (word_t *)(void *)to;
    int n = eight ? w / 8 : w / 2;
    for(int j = y; j < y + h; j++) {
        word_t const *p = (word_t const *)(void const *)(s->packet + SCR_HEAD + (j * SCR_W + x) * 2);
        if(!eight) for(int i = 0; i < n; i++) *d++ = *p++;
        else for(int i = 0; i < n; i++) {
            uint32_t v = 0;
            for(int k = 0; k < 4; k++) {
                uint32_t two = BE(*p); p++;
                v = v << 8 | (two >> 24 & 0x80) | (two >> 20 & 0x40) | (two >> 15 & 0x20) | (two >> 12 & 8) | (two >> 8 & 4) | (two >> 3 & 2);
            }
            *d++ = BE(v);
        }
    }
    return add_up((word_t const *)(void const *)to, n * h);
}

bool scr_make(scr_t *s, uint32_t now)
{
    s->made_n = 0;
    s->made_era = s->era;
    if(s->moving && is_still(s, now)) s->moving = false;
    if(s->whole || (s->eight && is_still(s, now))) {
        int head = whole_head(s->packet, SCR_PIXELS, "1RC2");           /* RGB565, the high byte first */
        s->made = s->packet;
        s->made_n = (uint32_t)finish(s->packet, head, SCR_PIXELS, add_up((word_t const *)(void const *)(s->packet + head), SCR_PIXELS / 4));
        memset(s->dirty, 0, sizeof s->dirty);
        s->eight = s->moving = false;
        return true;
    }
    int x, y, w, h;
    if(s->moving && !s->eight) {
        uint8_t *p = s->slot[s->turn] + 2;              /* the colours change only with a whole picture */
        int head = whole_head(p, SCR_PIECE, "1RC3");
        s->eight = true;
        memset(s->dirty, 0, sizeof s->dirty);
        s->made = p;
        s->made_n = (uint32_t)finish(p, head, SCR_PIECE, copy(s, p + head, 0, 0, SCR_W, SCR_H, true));
        return true;
    }
    if(!pick(s, &x, &y, &w, &h)) return false;
    x *= SCR_TW; w *= SCR_TW; y *= SCR_TH; h *= SCR_TH;
    int n = s->eight ? w * h / 2 : w * h * 2;
    uint8_t *p = s->slot[s->turn] + 2;
    memcpy(p, "\x0BTYPB1", 6);
    hex(p + 6, (uint32_t)n, 8);
    hex(p + 14, (uint32_t)x, 4);
    hex(p + 18, (uint32_t)y, 4);
    hex(p + 22, (uint32_t)w, 4);
    hex(p + 26, (uint32_t)h, 4);
    s->made = p;
    s->made_n = (uint32_t)finish(p, SCR_PHEAD, n, copy(s, p + SCR_PHEAD, x, y, w, h, s->eight));
    return true;
}

void scr_go(scr_t *s)
{
    /* (it started from the beginning meanwhile: the whole picture is asked for already) */
    if(!s->made_n || s->made_era != s->era || s->state != SCR_READY || s->missed) return;
    if(s->made == s->packet) { s->whole = false; s->frozen = true; }
    else s->turn ^= 1;
    if(s->out_n) { s->next = s->made; s->next_n = s->made_n; }
    else { s->out = s->made; s->out_n = s->made_n; }
    s->pic = true;
    s->made_n = 0;
}

//--- The drive's commands --------------------------------------------------------------

bool scr_command(scr_t *s, uint8_t const *b, int n, uint32_t now, scr_cmd_t *c)
{
    memset(c, 0, sizeof *c);
    if(n != 31 || memcmp(b, "USBC", 4) || b[13] || b[14] < 1 || b[14] > 16) return false;
    uint8_t const *cdb = b + 15;
    c->tag = rd_le32(b + 4);
    c->len = rd_le32(b + 8);
    c->in = (b[12] & 0x80) != 0;
    c->data = c->small;
    bool bad = false;
    uint32_t room = 0;                                  /* the answer, never more than what is asked for */
    switch(cdb[0]) {
    case 0x00:                                          /* ready? never: no medium */
        bad = true;
        break;
    case 0x03:                                          /* what was wrong */
        c->small[0] = 0x70;
        c->small[2] = s->sense == SCR_SENSE_UNKNOWN ? 5 : 2;
        c->small[7] = 10;
        c->small[12] = s->sense == SCR_SENSE_UNKNOWN ? 0x20 : 0x3A;
        s->sense = SCR_SENSE_NOMEDIUM;
        c->n = 18;
        break;
    case 0x12:                                          /* who are you: the drive Casio's program looks for */
        c->small[1] = 0x80;
        c->small[3] = 1;
        c->small[4] = 0x75;
        memcpy(c->small + 8, "CASIO", 5);
        memcpy(c->small + 16, "ColorGraph", 10);
        memcpy(c->small + 32, "1.00", 4);
        c->n = 36;
        break;
    case 0x1A:                                          /* mode pages: none */
        c->small[0] = 3;
        c->n = 4;
        break;
    case 0x5A:
        c->small[1] = 6;
        c->n = 8;
        break;
    case 0x1B: case 0x1E:                               /* eject, lock */
        break;
    case 0x23:                                          /* which sizes: no medium in it */
        c->small[3] = 8;
        c->small[8] = 3;
        c->small[10] = 2;
        c->n = 12;
        break;
    case 0x25: case 0x28: case 0x2A: case 0x2E: case 0x2F:      /* its size, its blocks */
        bad = true;
        break;
    case 0xC0:                                          /* how much waits, how much may come */
        if(s->missed) {                                 /* back after a silence: another program perhaps, from the beginning */
            bool known = s->known;
            scr_configured(s, now);
            s->known = known;
        }
        s->heard = now;
        c->small[0] = 0xD0;
        be32(c->small + 4, s->out_n > SCR_WAITING ? SCR_WAITING : s->out_n);
        be32(c->small + 8, SCR_WAITING);
        c->n = 16;
        break;
    case 0xC1:
        room = rd_be32(cdb + 4);
        c->vendor = true;
        c->data = s->out;
        c->n = s->out_n > SCR_WAITING ? SCR_WAITING : s->out_n;
        if(c->n > room) c->n = room;
        s->heard = now;
        break;
    case 0xC2:
        c->vendor = true;
        c->n = c->len;
        s->heard = now;
        break;
    default:
        s->sense = SCR_SENSE_UNKNOWN;
        c->status = 1;
    }
    if(bad) { s->sense = SCR_SENSE_NOMEDIUM; c->status = 1; }
    if(c->status) c->n = 0;
    if(cdb[0] == 0xC1 && !c->in) { c->n = 0; c->vendor = false; c->status = 1; }
    if(cdb[0] == 0xC2 && c->in) { c->n = 0; c->vendor = false; c->status = 1; }
    if(c->in) {
        /* A failed one has zeros for the whole of what was asked for: no pipe has to be stopped and started again */
        if(c->status) { c->n = c->len; c->data = NULL; }
        if(c->n > c->len) c->n = c->len;
    }
    else c->n = c->len;                                 /* all it brings is taken, wanted or not */
    return true;
}

void scr_status(scr_cmd_t const *c, uint32_t done, uint8_t out[13])
{
    memcpy(out, "USBS", 4);
    le32(out + 4, c->tag);
    le32(out + 8, c->status ? c->len : c->len - (done > c->len ? c->len : done));
    out[12] = c->status;
}

//--- Who is on the cable ---------------------------------------------------------------

/* As Casio's: vendor and product, one interface, the drive's class, end points 0x01 and 0x82 */
int scr_descriptor(int type, int num, bool fast, uint8_t out[64])
{
    static uint8_t const device[18] = { 18, 1, 0x00, 0x02, 0, 0, 0, 64, 0xCF, 0x07, 0x02, 0x61, 0x00, 0x01, 1, 2, 0, 1 };
    static uint8_t const other[10] = { 10, 6, 0x00, 0x02, 0, 0, 0, 64, 1, 0 };
    static uint8_t const config[32] = { 9, 2, 32, 0, 1, 1, 0, 0xC0, 50,  9, 4, 0, 0, 2, 8, 6, 0x50, 0,
        7, 5, 0x01, 2, 64, 0, 0,  7, 5, 0x82, 2, 64, 0, 0 };
    static char const *const text[] = { "CASIO", "fx-CG100 Screen Receiver" };
    if(type == 1 && !num) { memcpy(out, device, sizeof device); return sizeof device; }
    if(type == 6 && !num) { memcpy(out, other, sizeof other); return sizeof other; }
    if((type == 2 || type == 7) && !num) {
        memcpy(out, config, sizeof config);
        out[1] = (uint8_t)type;
        if(fast == (type == 2)) { out[22] = out[29] = 0; out[23] = out[30] = 2; }       /* 512 */
        return sizeof config;
    }
    if(type == 3 && !num) { memcpy(out, "\x04\x03\x09\x04", 4); return 4; }
    if(type == 3 && num <= 2) {
        char const *t = text[num - 1];
        int n = 2;
        for(; *t; t++) { out[n++] = (uint8_t)*t; out[n++] = 0; }
        out[0] = (uint8_t)n;
        out[1] = 3;
        return n;
    }
    return 0;
}
