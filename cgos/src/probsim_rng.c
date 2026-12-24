/* CG100+ (V101PROBSIM): Casio's random number generator, as OS 02.20 runs it (Ran#, and Prob Sim's
   draws). Found in the OS (cgemu traces, 20 Dec 2026; REPORT-v101probsim.md):

   - The state is a decimal u in [0, 1] kept with 15 significant digits (the OS's BCD numbers), in RAM
     at 0x8C0B0140 with the seed it was started from at 0x8C0B013C.
   - One step (0x803122A2): x = floor(r15(u x 4294967295)) as a 32-bit integer; x ^= x << 13;
     x ^= x >> 17; x ^= x << 5 (xorshift32); u = r15(x / 4294967295). r15 rounds to 15 significant
     digits (half up), and the product is rounded too before the floor, so a state can come back one
     lower than the x it was made from (the OS does the same: 0x29F25D4C reads back 0x29F25D4B).
   - The number handed out is u cut (not rounded) to 10 decimal places: Ran#.
   - Seeding with s (1-99999, 0x803121E0 when the seed differs from the last one): u = s x 10^-5, then
     two steps. Prob Sim seeds when its Random Seed is entered (0x8031205C), never at Execute: the
     sequence goes on across Execute, activities and Again, as on the OS.
   - RanInt-style draws (0x8031207C): Int(Ran# x n) + low.

   Checked against the OS: Dice Roll, seed 1, 20 rolls (1 3 1 5 3 6 3 1 4 1 5 5 5 3 1 2 5 4 5 1),
   and every activity's results in tests/v101probsim_ref. */
#include "probsim.h"
#include <string.h>

#define M32 4294967295ULL

/* u = m / 10^q, m < 10^15 (0: u = 0) */
static uint64_t st_m;
static int st_q;
static int32_t st_seed;

static uint64_t const p10[20] = { 1ULL, 10ULL, 100ULL, 1000ULL, 10000ULL, 100000ULL, 1000000ULL,
    10000000ULL, 100000000ULL, 1000000000ULL, 10000000000ULL, 100000000000ULL, 1000000000000ULL,
    10000000000000ULL, 100000000000000ULL, 1000000000000000ULL, 10000000000000000ULL,
    100000000000000000ULL, 1000000000000000000ULL, 10000000000000000000ULL };

/* floor(r15(m / 10^q x 4294967295)) */
static uint32_t to_int(uint64_t m, int q)
{
    if(!m) return 0;
    /* m x M in base 10^9 limbs: m = a 10^9 + b, M = 4 10^9 + 294967295 */
    uint64_t const B = 1000000000ULL, c = 4, d = 294967295ULL;
    uint64_t a = m / B, b = m % B;
    uint64_t t0 = b * d, t1 = a * d + b * c, t2 = a * c;
    uint64_t l0 = t0 % B; t1 += t0 / B;
    uint64_t l1 = t1 % B; t2 += t1 / B;
    uint64_t l2 = t2;                      /* < 10^9 */
    char dg[32];
    int n = 0;
    if(l2) {
        char t[12]; int k = 0;
        for(uint64_t v = l2; v; v /= 10) t[k++] = (char)(v % 10);
        while(k) dg[n++] = t[--k];
        for(int i = 8; i >= 0; i--) dg[n++] = (char)(l1 / p10[i] % 10);
    }
    else if(l1) {
        char t[12]; int k = 0;
        for(uint64_t v = l1; v; v /= 10) t[k++] = (char)(v % 10);
        while(k) dg[n++] = t[--k];
    }
    if(l2 || l1) for(int i = 8; i >= 0; i--) dg[n++] = (char)(l0 / p10[i] % 10);
    else {
        char t[12]; int k = 0;
        for(uint64_t v = l0; v; v /= 10) t[k++] = (char)(v % 10);
        while(k) dg[n++] = t[--k];
    }
    /* 15 significant digits, half up */
    uint64_t keep = 0;
    int ex = 0;
    if(n > 15) {
        for(int i = 0; i < 15; i++) keep = keep * 10 + dg[i];
        if(dg[15] >= 5) keep++;
        ex = n - 15;
    }
    else for(int i = 0; i < n; i++) keep = keep * 10 + dg[i];
    /* value = keep 10^ex / 10^q */
    uint64_t r = ex >= q ? keep * p10[ex - q] : keep / p10[q - ex];
    return (uint32_t)r;
}

/* (m, q) = r15(x / 4294967295) */
static void from_int(uint32_t x, uint64_t *m, int *q)
{
    if(!x) { *m = 0; *q = 15; return; }
    if((uint64_t)x == M32) { *m = p10[14]; *q = 14; return; }
    uint64_t rem = x;
    int z = 0, got = 0;
    uint64_t v = 0;
    int d16 = 0;
    while(got < 16) {
        rem *= 10;
        int dgt = (int)(rem / M32);
        rem %= M32;
        if(!got && !dgt) { z++; continue; }
        if(got < 15) v = v * 10 + dgt;
        else d16 = dgt;
        got++;
    }
    if(d16 >= 5) v++;
    int qq = z + 15;
    if(v == p10[15]) { v = p10[14]; qq--; }
    *m = v;
    *q = qq;
}

/* The OS's state at a reset: seeded with 1 (cgemu's calculator: 0x29F25D4C) */
void ps_rng_seed(int32_t seed);
static void boot(void) { if(!st_q) ps_rng_seed(1); }

static void step(void)
{
    uint32_t x = to_int(st_m, st_q);
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    from_int(x, &st_m, &st_q);
}

void ps_rng_seed(int32_t seed)
{
    st_seed = seed;
    st_m = (uint64_t)seed * p10[10];        /* seed 10^-5 = seed 10^10 / 10^15 */
    st_q = 15;
    /* (normalised to 15 digits: the same value) */
    step();
    step();
}

uint64_t ps_rng_next(void)
{
    boot();
    step();
    if(!st_m) return 0;
    return st_q >= 10 ? st_m / p10[st_q - 10] : st_m * p10[10 - st_q];
}

int ps_rng_int(int n)
{
    return (int)(ps_rng_next() * (uint64_t)n / p10[10]);
}

/* Weighted: the first i whose running total passes Ran# x the total */
int ps_rng_pick(uint16_t const *w, int n)
{
    uint64_t total = 0;
    for(int i = 0; i < n; i++) total += w[i];
    uint64_t t = ps_rng_next() * total;           /* Ran# total, in 10^-10 units */
    uint64_t run = 0;
    for(int i = 0; i < n; i++) {
        run += w[i];
        if(t < run * p10[10]) return i;
    }
    return n - 1;
}

void ps_rng_get(uint8_t out[PS_RNG_BYTES])
{
    boot();
    memcpy(out, &st_m, 8);
    memcpy(out + 8, &st_q, 4);
    memcpy(out + 12, &st_seed, 4);
}

void ps_rng_set(uint8_t const in[PS_RNG_BYTES])
{
    memcpy(&st_m, in, 8);
    memcpy(&st_q, in + 8, 4);
    memcpy(&st_seed, in + 12, 4);
}

int32_t ps_rng_seed_now(void) { boot(); return st_seed; }

