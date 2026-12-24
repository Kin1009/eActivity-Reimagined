/* LOCK: the password's file and its hashes. The password and the recovery code
   are never stored. Each has its own salt and goes through PBKDF2 (HMAC-SHA256,
   about half a second's worth); from that, one hash to check it against and one
   to unwrap the lock's key. The key (random, the same for both) seals the names:
   without it an edited name shows at the next unlock.

   The file (256 bytes, big-endian; the same in both copies but written one after
   the other, so a power cut leaves one good):
     0   "CGLOCK1", 0        8  kind (4, 6, 8 digits, 0 letters and digits), 0, 0, 0
     12  rounds              16 the password's slot, 96 the code's: salt 16, check 32, key 32
     176 names 2 x 20        216 the names' seal 32 (HMAC with the key over 8..11 and 176..215)
     248 count of writes     252 wrong tries, 0      254 the sum, 16 bits of SHA-256 */
#include "lock.h"
#include "cg.h"
#include <stdlib.h>
#include <string.h>

#define SIZE   256
#define KIND   8
#define ROUNDS 12
#define SLOT_PW 16
#define SLOT_RC 96
#define S_SALT 0
#define S_CHECK 16
#define S_WRAP 48
#define NAMES  176
#define SEAL   216
#define SEQ    248
#define FAILS  252
#define SUM    254

uint32_t os_rtc_s(void);
void website_id(char id[9]);

//--- SHA-256, HMAC, PBKDF2 (FIPS 180-4, RFC 2104, RFC 8018) ------------------

static uint32_t const K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
typedef struct { uint32_t h[8]; uint32_t n; uint8_t b[64]; } sha_t;
static uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }
static uint32_t rd32(uint8_t const *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static void sha_block(uint32_t h[8], uint8_t const *p)
{
    uint32_t w[64], s[8];
    for(int i = 0; i < 16; i++) w[i] = rd32(p + 4 * i);
    for(int i = 16; i < 64; i++) {
        uint32_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (ror(a, 7) ^ ror(a, 18) ^ a >> 3) + w[i - 7] + (ror(b, 17) ^ ror(b, 19) ^ b >> 10);
    }
    memcpy(s, h, sizeof s);
    for(int i = 0; i < 64; i++) {
        uint32_t a = s[0], e = s[4];
        uint32_t t = s[7] + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + ((e & s[5]) ^ (~e & s[6])) + K[i] + w[i];
        uint32_t u = (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & s[1]) ^ (a & s[2]) ^ (s[1] & s[2]));
        s[7] = s[6]; s[6] = s[5]; s[5] = e; s[4] = s[3] + t;
        s[3] = s[2]; s[2] = s[1]; s[1] = a; s[0] = t + u;
    }
    for(int i = 0; i < 8; i++) h[i] += s[i];
}
static void sha_init(sha_t *c)
{
    static uint32_t const h0[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    memcpy(c->h, h0, sizeof h0);
    c->n = 0;
}
static void sha_add(sha_t *c, void const *d, uint32_t n)
{
    uint8_t const *p = d;
    while(n--) {
        c->b[c->n++ & 63] = *p++;
        if(!(c->n & 63)) sha_block(c->h, c->b);
    }
}
static void sha_end(sha_t *c, uint8_t out[32])
{
    uint32_t bits = c->n * 8;
    uint8_t z = 0x80, len[8] = { 0 };
    sha_add(c, &z, 1);
    z = 0;
    while((c->n & 63) != 56) sha_add(c, &z, 1);
    wr32(len + 4, bits);
    sha_add(c, len, 8);
    for(int i = 0; i < 8; i++) wr32(out + 4 * i, c->h[i]);
}
void lock_sha256(uint8_t const *d, uint32_t n, uint8_t out[32])
{
    sha_t c;
    sha_init(&c);
    sha_add(&c, d, n);
    sha_end(&c, out);
}

typedef struct { sha_t in, out; } hmac_t;       /* the key's two blocks, done once */
static void hmac_key(hmac_t *m, uint8_t const *key, int n)     /* n <= 64 */
{
    uint8_t b[64];
    for(int o = 0; o < 2; o++) {
        memset(b, o ? 0x5c : 0x36, 64);
        for(int i = 0; i < n; i++) b[i] ^= key[i];
        sha_init(o ? &m->out : &m->in);
        sha_add(o ? &m->out : &m->in, b, 64);
    }
    lock_wipe(b, sizeof b);
}
static void hmac_end(hmac_t const *m, sha_t *in, uint8_t out[32])
{
    sha_t o = m->out;
    sha_end(in, out);
    sha_add(&o, out, 32);
    sha_end(&o, out);
}
/* one 32-byte block; len <= 64 */
void lock_pbkdf2(char const *pw, int len, uint8_t const *salt, int sl, uint32_t iter, uint8_t out[32])
{
    hmac_t m;
    uint8_t u[32], one[4] = { 0, 0, 0, 1 };
    hmac_key(&m, (uint8_t const *)pw, len);
    sha_t c = m.in;
    sha_add(&c, salt, sl);
    sha_add(&c, one, 4);
    hmac_end(&m, &c, u);
    memcpy(out, u, 32);
    for(uint32_t i = 1; i < iter; i++) {
        c = m.in;
        sha_add(&c, u, 32);
        hmac_end(&m, &c, u);
        for(int k = 0; k < 32; k++) out[k] ^= u[k];
    }
    lock_wipe(&m, sizeof m);
    lock_wipe(&c, sizeof c);
    lock_wipe(u, sizeof u);
}

void lock_wipe(void *p, int n)
{
    volatile uint8_t *v = p;
    while(n--) *v++ = 0;
}
static bool same(uint8_t const *a, uint8_t const *b, int n)     /* (the time says nothing about where they differ) */
{
    uint8_t d = 0;
    for(int i = 0; i < n; i++) d |= a[i] ^ b[i];
    return !d;
}

//--- Random: there is no generator in the calculator, so a pool stirred with the
//    moment of each key on the lock's pages, the clock and the calculator's ID ---

static uint8_t pool[32];
void lock_stir(uint32_t v)
{
    uint8_t b[44];
    memcpy(b, pool, 32);
    wr32(b + 32, v);
    wr32(b + 36, cg_ms());
    wr32(b + 40, os_rtc_s());
    lock_sha256(b, sizeof b, pool);
}
static void random_bytes(uint8_t *out, int n)
{
    static uint32_t count;
    char id[9];
    website_id(id);
    for(int i = 0; i < 8; i += 4) lock_stir(rd32((uint8_t const *)id + i));
    for(int i = 0; i < n; i += 32) {
        uint8_t b[36], h[32];
        lock_stir(++count);
        memcpy(b, pool, 32);
        memcpy(b + 32, "out", 4);
        lock_sha256(b, sizeof b, h);
        memcpy(out + i, h, n - i < 32 ? n - i : 32);
        lock_wipe(h, sizeof h);
    }
    lock_stir(count);           /* what gave these bytes is gone */
}

//--- The file -----------------------------------------------------------------

static uint8_t rec[SIZE];
static bool loaded, have, damaged;

static uint32_t sum_of(uint8_t const *r)
{
    uint8_t h[32];
    lock_sha256(r, SUM, h);
    return h[0] << 8 | h[1];
}
static bool good(uint8_t const *r)
{
    int k = r[KIND];
    uint32_t it = rd32(r + ROUNDS);
    return !memcmp(r, "CGLOCK1", 8) && (k == 0 || k == 4 || k == 6 || k == 8) && it >= 1 && it <= 1000000
        && !r[NAMES + LOCK_NAME] && !r[NAMES + 20 + LOCK_NAME] && sum_of(r) == ((uint32_t)r[SUM] << 8 | r[SUM + 1]);
}

static void load(void)
{
    if(loaded) return;
    loaded = true;
    uint8_t a[SIZE + 1], b[SIZE + 1];
    cg_remote_hold();
    int na = file_read(LOCK_FILE, a, sizeof a), nb = file_read(LOCK_FILE2, b, sizeof b);
    cg_remote_release();
    bool ga = na == SIZE && good(a), gb = nb == SIZE && good(b);
    if(ga && gb && rd32(b + SEQ) > rd32(a + SEQ)) ga = false;
    if(ga || gb) { memcpy(rec, ga ? a : b, SIZE); have = true; }
    else damaged = na >= 0 || nb >= 0;
}

static bool save(void)
{
    uint8_t back[SIZE];
    wr32(rec + SEQ, rd32(rec + SEQ) + 1);
    uint32_t s = sum_of(rec);
    rec[SUM] = s >> 8;
    rec[SUM + 1] = s;
    cg_remote_hold();
    file_write(LOCK_FILE, rec, SIZE);
    bool ok = file_read(LOCK_FILE, back, SIZE) == SIZE && !memcmp(back, rec, SIZE);
    if(ok) file_write(LOCK_FILE2, rec, SIZE);
    cg_remote_release();
    return ok;
}
/* the new record on storage, or the old one kept */
static bool commit(uint8_t const old[SIZE])
{
    if(save()) return true;
    memcpy(rec, old, SIZE);
    cg_remote_hold();
    if(have) file_write(LOCK_FILE, rec, SIZE);
    else file_delete(LOCK_FILE);
    cg_remote_release();
    return false;
}

bool lock_exists(void) { load(); return have; }
int lock_kind(void) { load(); return rec[KIND]; }
char const *lock_name(int i) { load(); return (char const *)rec + NAMES + 20 * i; }
bool lock_was_damaged(void)
{
    load();
    bool d = damaged;
    if(d) { lock_remove(); damaged = false; }
    return d;
}
static bool same_name(char const *a, char const *b)     /* (the storage takes any case) */
{
    while(*b && (*a >= 'a' && *a <= 'z' ? *a - 32 : *a) == *b) { a++; b++; }
    return !*a && !*b;
}
bool lock_is_file(char const *name)
{
    return same_name(name, LOCK_FILE) || same_name(name, LOCK_FILE2)
        || same_name(name, "CUSTART.BIN") || same_name(name, "CUHOOKS.BIN");   /* (they start CG100+) */
}

//--- Opening it ----------------------------------------------------------------

static void derive(char const *s, uint8_t const *salt, uint8_t check[32], uint8_t wrap[32])
{
    uint8_t d[36];
    lock_pbkdf2(s, (int)strlen(s), salt, 16, rd32(rec + ROUNDS), d);
    memcpy(d + 32, "chk", 4);
    lock_sha256(d, sizeof d, check);
    memcpy(d + 32, "key", 4);
    lock_sha256(d, sizeof d, wrap);
    lock_wipe(d, sizeof d);
}
static void seal(uint8_t const key[LOCK_KEY], uint8_t out[32])
{
    hmac_t m;
    hmac_key(&m, key, LOCK_KEY);
    sha_t c = m.in;
    sha_add(&c, rec + KIND, 4);
    sha_add(&c, rec + NAMES, 40);
    hmac_end(&m, &c, out);
    lock_wipe(&m, sizeof m);
}
static void slot_set(int at, char const *s, uint8_t const key[LOCK_KEY])
{
    uint8_t *p = rec + at, wrap[32];
    random_bytes(p + S_SALT, 16);
    derive(s, p + S_SALT, p + S_CHECK, wrap);
    for(int i = 0; i < 32; i++) p[S_WRAP + i] = key[i] ^ wrap[i];
    lock_wipe(wrap, sizeof wrap);
}

int lock_fails(void) { return rec[FAILS]; }
int lock_wait_ms(void)
{
    static int const s[4] = { 30, 60, 300, 900 };
    int n = rec[FAILS] - LOCK_TRIES;
    return n < 0 ? 0 : s[n > 3 ? 3 : n] * 1000;
}

lock_res_t lock_try(char const *s, bool code, uint8_t key[LOCK_KEY])
{
    uint8_t check[32], wrap[32], m[32];
    uint8_t const *p = rec + (code ? SLOT_RC : SLOT_PW);
    if(!lock_exists()) return LOCK_BAD;
    derive(s, p + S_SALT, check, wrap);
    if(!same(check, p + S_CHECK, 32)) {
        lock_wipe(wrap, sizeof wrap);
        if(rec[FAILS] < 200) rec[FAILS]++;
        save();
        return LOCK_BAD;
    }
    for(int i = 0; i < 32; i++) key[i] = p[S_WRAP + i] ^ wrap[i];
    lock_wipe(wrap, sizeof wrap);
    seal(key, m);
    bool edited = !same(m, rec + SEAL, 32);
    if(edited) memcpy(rec + SEAL, m, 32);       /* said once */
    if(edited || rec[FAILS]) { rec[FAILS] = 0; save(); }
    return edited ? LOCK_EDITED : LOCK_OK;
}

//--- Making and changing it ----------------------------------------------------

/* rounds for about half a second on this calculator, at the clock it runs at */
static uint32_t rounds(void)
{
    uint8_t salt[16] = { 0 }, out[32];
    uint32_t t = cg_ms();
    lock_pbkdf2("speed", 5, salt, 16, 200, out);
    t = cg_ms() - t;
    uint32_t n = t ? 200 * 500 / t : 4000;
    return n < 1000 ? 1000 : n > 50000 ? 50000 : n;
}
static void code_make(char code[13])
{
    uint8_t r[1];
    for(int i = 0; i < 12; ) {
        random_bytes(r, 1);
        if(r[0] < 250) code[i++] = '0' + r[0] % 10;
    }
    code[12] = 0;
}
static void names_set(char const name[2][LOCK_NAME + 1])
{
    memset(rec + NAMES, 0, 40);
    for(int i = 0; i < 2; i++) strncpy((char *)rec + NAMES + 20 * i, name[i], LOCK_NAME);
}

bool lock_create(char const *pw, int kind, char const name[2][LOCK_NAME + 1], char code[13])
{
    uint8_t old[SIZE], key[LOCK_KEY];
    load();
    memcpy(old, rec, SIZE);
    memset(rec, 0, SIZE);
    memcpy(rec, "CGLOCK1", 8);
    rec[KIND] = (uint8_t)kind;
    wr32(rec + ROUNDS, rounds());
    random_bytes(key, sizeof key);
    code_make(code);
    slot_set(SLOT_PW, pw, key);
    slot_set(SLOT_RC, code, key);
    names_set(name);
    seal(key, rec + SEAL);
    lock_wipe(key, sizeof key);
    if(!commit(old)) return false;
    have = true;
    return true;
}
bool lock_set_password(uint8_t const key[LOCK_KEY], char const *pw, int kind)
{
    uint8_t old[SIZE];
    memcpy(old, rec, SIZE);
    rec[KIND] = (uint8_t)kind;
    slot_set(SLOT_PW, pw, key);
    seal(key, rec + SEAL);
    return commit(old);
}
bool lock_new_code(uint8_t const key[LOCK_KEY], char code[13])
{
    uint8_t old[SIZE];
    memcpy(old, rec, SIZE);
    code_make(code);
    slot_set(SLOT_RC, code, key);
    return commit(old);
}
bool lock_set_names(uint8_t const key[LOCK_KEY], char const name[2][LOCK_NAME + 1])
{
    uint8_t old[SIZE];
    memcpy(old, rec, SIZE);
    names_set(name);
    seal(key, rec + SEAL);
    return commit(old);
}
bool lock_remove(void)
{
    uint8_t b[4];
    cg_remote_hold();
    file_delete(LOCK_FILE);
    file_delete(LOCK_FILE2);
    bool gone = file_read(LOCK_FILE, b, 4) < 0 && file_read(LOCK_FILE2, b, 4) < 0;
    cg_remote_release();
    if(gone) { have = false; lock_wipe(rec, SIZE); }
    return gone;
}

//--- From CG100+ to eActivity and back ----------------------------------------

/* In the loader's return record (mpm.bin, osapp.c RETURN_REC), past the cache. The loader erases it each time it
   is started itself, at a power-on, a RESTART or from Casio's TOOLS, before it runs an add-in; between two add-ins
   of one run it leaves it alone. So a pass never outlives a restart. Its own records start with "CURT". (Not
   cg_power_on_start(): its tag stays set for every add-in until the loader ends.) */
#ifdef M2_HOST
uint32_t lock_mark[3];
#else
#define lock_mark ((uint32_t volatile *)0xAC7FFFE0)
#endif
#define MARK0 0x43474C4Bu       /* "CGLK" */
#define MARK1 0x50415353u       /* "PASS" */
void lock_pass(void)
{
    lock_mark[0] = MARK0;
    lock_mark[1] = MARK1;
    lock_mark[2] = ~(MARK0 ^ MARK1);
}
bool lock_passed(void)
{
    bool ok = lock_mark[0] == MARK0 && lock_mark[1] == MARK1 && lock_mark[2] == ~(MARK0 ^ MARK1);
    for(int i = 0; i < 3; i++) lock_mark[i] = 0;
    return ok;
}
