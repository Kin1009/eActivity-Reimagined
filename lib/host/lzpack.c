/* V200SIZE: packs a part (lib/coldlink.py), the smallest its format can say: every way to cut the bytes into literals and matches is
   weighed. cgos/src/unlz.S unpacks it on the calculator, lib/host/unlz.py on the PC. A program for the PC: lzpack IN OUT

   The format is LZ4's idea with three things that suit parts (up to 1.5 MB of code, 65 KB back is not far): a match may lie 256 KB
   back, a near one takes one byte less, and one as far back as the last takes no distance at all. In bytes, so as quick as LZ4:
     a token: 2 bits literals (3: and more), 3 bits match (7: and more), 3 bits distance
     more literals: bytes that are added, up to and with the first that isn't 255; then the literals. The last token ends here
     distance: 0 the one before; 1 to 3 a byte, + 0, 256, 512; 4 to 7 two bytes (low one first), + 0, 65536, 131072, 196608; 1 more each
     more match, as for literals. A match is 2 bytes longer than it says, with a two-byte distance 3 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

enum { FAR = 262144, NEAR = 768, DEEP = 4000, LONG = 5000, NONE = 1 << 30 };
typedef struct { int off, len; } match;
typedef struct { int cost, lit, off, len; } step;       /* the cheapest way to a place that ends in a match: literals before it, the match */

static int more(int v, int max) { return v < max ? 0 : (v - max) / 255 + 1; }
static uint8_t *o;
static void put_more(int v, int max) { if(v >= max) { for(v -= max; v >= 255; v -= 255) *o++ = 255; *o++ = (uint8_t)v; } }
static int same(uint8_t const *a, uint8_t const *b, int max) { int l = 0; while(l < max && a[l] == b[l]) l++; return l; }

int main(int argc, char **argv)
{
    FILE *f = argc == 3 ? fopen(argv[1], "rb") : NULL;
    if(!f) return 2;
    fseek(f, 0, SEEK_END);
    int n = (int)ftell(f);
    rewind(f);
    uint8_t *d = calloc(1, n + 8), *z = malloc(n + n / 100 + 64);
    if(fread(d, 1, n, f) != (size_t)n) return 2;
    int *head2 = malloc(sizeof(int) << 16), *prev2 = malloc(sizeof(int) * (n + 1)), *head3 = malloc(sizeof(int) << 18), *prev3 = malloc(sizeof(int) * (n + 1));
    for(int i = 0; i < 65536; i++) head2[i] = -1;
    for(int i = 0; i < 1 << 18; i++) head3[i] = -1;
    static match m[LONG + 2];
    step *at = malloc(sizeof(step) * (n + 1));
    for(int i = 0; i <= n; i++) at[i].cost = NONE;
    at[0] = (step){ 0, 0, 0, 0 };
    /* the cheapest ways here that end in one literal, in two, in three or more (those cost length bytes): how many, the distance before them */
    struct { int cost, lit, last; } run[4] = { [1 ... 3] = { NONE, 0, 0 } };
    for(int i = 0; i < n; i++) {
        int max = n - i < LONG ? n - i : LONG, ms = 0, best = 1;
        /* the matches that begin here, each longer than all that are nearer */
        if(max >= 2) {
            int h = d[i] | d[i + 1] << 8;
            for(int c = head2[h], k = 0; c >= 0 && i - c <= NEAR && k < 256; c = prev2[c], k++) {
                int l = same(d + c, d + i, max);
                if(l > best) m[ms++] = (match){ i - c, best = l };
            }
            prev2[i] = head2[h];
            head2[h] = i;
        }
        if(max >= 3) {
            int h = (int)(((uint32_t)(d[i] | d[i + 1] << 8 | d[i + 2] << 16) * 2654435761u) >> 14);
            for(int c = head3[h], k = 0; c >= 0 && i - c <= FAR && k < DEEP && best < max; c = prev3[c], k++) {
                if(d[c + best] != d[i + best]) continue;
                int l = same(d + c, d + i, max);
                if(l > best && l >= 3) m[ms++] = (match){ i - c, best = l };
            }
            prev3[i] = head3[h];
            head3[h] = i;
        }
        for(int s = 0; s < 4; s++) {
            int l0 = s ? run[s].lit : 0, off0 = s ? run[s].last : at[i].off, c0 = s ? run[s].cost : at[i].cost;
            if(c0 >= NONE) continue;
            c0++;
            #define TRY(l, c, d_) do { int c_ = (c); if(c_ < at[i + (l)].cost) at[i + (l)] = (step){ c_, l0, (d_), (l) }; } while(0)
            if(off0) {
                int l = same(d + i - off0, d + i, max);
                for(int k = 2; k <= l; k++) { if(k > 300 && k < l) k = l; TRY(k, c0 + more(k - 2, 7), off0); }
            }
            for(int j = 0, k = 2; j < ms; j++) {
                int two = m[j].off > NEAR, least = 2 + two;
                for(k = k < least ? least : k; k <= m[j].len; k++) { if(k > 300 && k < m[j].len) k = m[j].len; TRY(k, c0 + 1 + two + more(k - least, 7), m[j].off); }
            }
        }
        if(run[3].cost < NONE) { run[3].cost += 1 + more(run[3].lit + 1, 3) - more(run[3].lit, 3); run[3].lit++; }
        if(run[2].cost < NONE && run[2].cost + 2 <= run[3].cost) { run[3] = run[2]; run[3].cost += 2; run[3].lit = 3; }
        run[2] = run[1];
        if(run[2].cost < NONE) { run[2].cost++; run[2].lit = 2; }
        run[1].cost = at[i].cost < NONE ? at[i].cost + 1 : NONE;
        run[1].lit = 1;
        run[1].last = at[i].off;
    }
    /* the way there, from its end */
    int steps = 0, tail = 0, least = at[n].cost;
    for(int s = 1; s < 4; s++) if(run[s].cost < least) { least = run[s].cost; tail = run[s].lit; }
    step *way = malloc(sizeof(step) * (n + 1));
    for(int i = n - tail; i > 0; i -= at[i].len + at[i].lit) way[steps++] = at[i];
    o = z;
    uint8_t const *from = d;
    for(int before = 0; steps--; ) {
        step s = way[steps];
        int far = s.off - 1, two = s.off > NEAR, cls = s.off == before ? 0 : two ? 4 + (far >> 16) : 1 + (far >> 8), l = s.len - (cls >= 4 ? 3 : 2);
        *o++ = (uint8_t)((s.lit < 3 ? s.lit : 3) << 6 | (l < 7 ? l : 7) << 3 | cls);
        put_more(s.lit, 3);
        memcpy(o, from, s.lit);
        o += s.lit;
        if(cls) *o++ = (uint8_t)far;
        if(cls >= 4) *o++ = (uint8_t)(far >> 8);
        put_more(l, 7);
        from += s.lit + s.len;
        before = s.off;
    }
    *o++ = (uint8_t)((tail < 3 ? tail : 3) << 6);
    put_more(tail, 3);
    memcpy(o, from, tail);
    o += tail;
    FILE *g = fopen(argv[2], "wb");
    return !g || fwrite(z, 1, o - z, g) != (size_t)(o - z) || fclose(g);
}
