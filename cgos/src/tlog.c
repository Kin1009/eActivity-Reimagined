/* V200SNAP: the timing record (tlog.h). Adding an entry is a copy of 16 bytes. */
#include "os.h"
#include "tlog.h"
#include "batlog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static tlog_t *ring[TL_KINDS];          /* (on the heap: static RAM is short) */
static uint8_t head[TL_KINDS], count[TL_KINDS], fresh[TL_KINDS];

static tlog_t *slot(int kind, int i) { return &ring[kind][(head[kind] + i) % TLOG_N]; }

static void push(int kind, tlog_t const *e)
{
    if(!ring[kind] && !(ring[kind] = malloc(TLOG_N * sizeof(tlog_t)))) return;
    if(count[kind] < TLOG_N) *slot(kind, count[kind]++) = *e;
    else { *slot(kind, 0) = *e; head[kind] = (head[kind] + 1) % TLOG_N; }
}

void tlog_add(int kind, tlog_t const *e)
{
    tlog_t x = *e;
    x.t = os_rtc_s();
    push(kind, &x);
    if(fresh[kind] < TLOG_N) fresh[kind]++;
}

int tlog_count(int kind) { return count[kind]; }
tlog_t const *tlog_at(int kind, int i) { return slot(kind, i); }
tlog_t *tlog_last(int kind) { return fresh[kind] && count[kind] ? slot(kind, count[kind] - 1) : NULL; }

/* "CGTL", version, entry size, kinds, 0; per kind its count (2 bytes), then the entries; little-endian */
int tlog_pack(uint8_t *out, int max)
{
    int n = 8, all = 0;
    for(int k = 0; k < TL_KINDS; k++) { n += 2 + count[k] * TLOG_ENTRY; all += count[k]; }
    if(!all) return 0;
    if(n > max) return -1;
    memcpy(out, "CGTL\1", 5);
    out[5] = TLOG_ENTRY; out[6] = TL_KINDS; out[7] = 0;
    uint8_t *p = out + 8;
    for(int k = 0; k < TL_KINDS; k++) {
        *p++ = count[k]; *p++ = 0;
        for(int i = 0; i < count[k]; i++) {
            tlog_t const *e = slot(k, i);
            for(int j = 0; j < 4; j++) *p++ = (uint8_t)(e->t >> 8 * j);
            for(int j = 0; j < 5; j++) { *p++ = (uint8_t)e->v[j]; *p++ = (uint8_t)(e->v[j] >> 8); }
            *p++ = e->a; *p++ = e->b;
        }
    }
    return n;
}

void tlog_unpack(uint8_t const *d, uint32_t n)
{
    if(n < 8 || memcmp(d, "CGTL\1", 5) || d[5] != TLOG_ENTRY) return;
    uint32_t at = 8;
    for(int k = 0; k < d[6] && k < TL_KINDS; k++) {
        if(at + 2 > n) return;
        int c = d[at];
        at += 2;
        if(c > TLOG_N || at + (uint32_t)c * TLOG_ENTRY > n) return;
        int had = count[k];
        tlog_t *mine = had ? malloc(had * sizeof *mine) : NULL;
        if(had && !mine) return;
        for(int i = 0; i < had; i++) mine[i] = *slot(k, i);
        head[k] = count[k] = 0;
        for(int i = 0; i < c; i++, at += TLOG_ENTRY) {
            uint8_t const *p = d + at;
            tlog_t e = { p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24, { 0 }, p[14], p[15] };
            for(int j = 0; j < 5; j++) e.v[j] = p[4 + 2 * j] | p[5 + 2 * j] << 8;
            push(k, &e);
        }
        for(int i = 0; i < had; i++) push(k, &mine[i]);
        free(mine);
    }
}

static char const *doing(int r)
{
    static char const *const name[TR_COUNT] = { "nothing", "the app", "a save", "the battery reading", "an off", "ON" };
    return r < TR_COUNT ? name[r] : "?";
}

/* ", what 12", or ", what -" for a time that did not come */
static char *ms(char *p, char const *what, int v)
{
    return p + (v == 0xFFFF ? sprintf(p, ", %s -", what) : sprintf(p, ", %s %d", what, v));
}

int tlog_text(char *out, int size)
{
    static char const *const title[TL_KINDS] = {
        "SWITCHING OFF, ms from AC going down\n", "SAVES, ms\n", "SWITCHING ON, ms from the OS handing back\n" };
    int o = 0;
    for(int k = 0; k < TL_KINDS; k++) {
        for(int i = -1; i < count[k]; i++) {
            char line[200], *p = line;
            if(i < 0) p += sprintf(p, "%s", title[k]);
            else {
                tlog_t const *e = slot(k, i);
                p += sprintf(p, "%d days %02d:%02d:%02d", (int)(e->t / 86400), (int)(e->t / 3600 % 24),
                    (int)(e->t / 60 % 60), (int)(e->t % 60));
                if(k == TL_OFF) {
                    p = ms(p, "first change", e->v[0]); p = ms(p, "dark", e->v[1]); p = ms(p, "OS off", e->v[2]);
                    p = ms(p, "SHIFT waited", e->v[3]); p += sprintf(p, " (%s)", doing(e->a));
                    p = ms(p, "AC waited", e->v[4]); p += sprintf(p, " (%s)", doing(e->b));
                }
                else if(k == TL_SAVE) {
                    p = ms(p, "in all", e->v[0]); p = ms(p, "longest piece", e->v[1]);
                    p += sprintf(p, ", pieces %d, gave way %d%s", e->v[2], e->v[3], e->a ? ", before an off" : "");
                }
                else {
                    p = ms(p, "screen", e->v[0]); p = ms(p, "first key", e->v[1]); p = ms(p, "answered", e->v[2]);
                    p = ms(p, "idle", e->v[3]);
                    if(e->a) p += sprintf(p, ", started again (%s)", e->b ? "last screen kept" : "black first");
                    else p += sprintf(p, ", off for %d min", e->v[4]);
                }
                *p++ = '\n';
            }
            int n = (int)(p - line);
            if(o + n >= size) break;
            memcpy(out + o, line, n);
            o += n;
        }
    }
    if(size > 0) out[o] = 0;
    return o;
}

/* lib/remote.c: "tlog" */
int cg_remote_tlog(char const **text)
{
    static char *buf;
    int size = 256 + 3 * TLOG_N * 170;
    free(buf);
    buf = malloc(size);
    *text = buf;
    return buf ? tlog_text(buf, size) : 0;
}
