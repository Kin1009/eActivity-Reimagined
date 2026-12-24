/* V1APPS: HOME > SETTINGS: OS 02.20's "Get Started" page. Full screen, no status
   bar: "Website" and "ID: <the calculator's ID>" on the left, a QR code of Casio's
   page for this calculator on the right. LEFT / RIGHT step the backlight through
   the OS's five levels (nothing on the page changes: measured), AC, BACK and HOME
   go back to HOME, every other key does nothing (real OS in cgemu, 17 Dec 2026).

   What the OS puts in the code (disassembly of OS 02.20, 0x8032CF16 and callers):
     https://wes.casio.com/calc/cg/?q=I-<model><ver>+U-<id>+N-<nn>+M-099<ck>
   - model: the 3 characters at flash 0x300 ("876"; "000" if blank);
   - ver: "0220" and the build in hex, 0202 on an 876 (875: 2202, 877: 1202);
   - id: the last of four 8-byte slots at flash 0x1FFD0 written in full
     (0x1FFE8 first), "00000000" when none is;
   - nn: 01 on an 875, 05 on an 877, else a word of the OS's RAM (0xFD801428)
     when it is 1, 2, 4, 5, 6 or 7, else 00 (00 on Sayer's 876; 04 in Casio's
     web emulator);
   - 099: HOME's code; ck: a 16-bit check of everything after "q=" (website_check).
   The QR is Psytec's encoder as the OS has it: version 8, level L, the text
   split into byte / alphanumeric / numeric runs by the OS's rules, the mask
   with the lowest penalty as the OS scores it (before the format bits are
   written: see qr_penalty). 180 IDs checked against the real OS (website_ref.txt). */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "settings.h"
#include "website.h"
#include <string.h>
#include <stdlib.h>
#ifndef M2_HOST
#include "backlight.h"
#endif

//--- the address -------------------------------------------------------------

static void raw_model(uint8_t m[4])
{
#ifdef M2_HOST
    char const *e = getenv("SIM_CALC_MODEL");
    memset(m, 0, 4);
    memcpy(m, e && *e ? e : "876", e && *e ? (strlen(e) < 4 ? strlen(e) : 3) : 3);
#else
    memcpy(m, (void const *)0xA0000300, 4);
#endif
}

void website_id(char id[9])
{
    strcpy(id, "00000000");
#ifdef M2_HOST
    char const *e = getenv("SIM_CALC_ID");
    if(e && strlen(e) == 8) memcpy(id, e, 8);
#else
    /* the OS's own search (0x801BB08E): newest slot first */
    for(int s = 3; s >= 0; s--) {
        uint8_t const *p = (uint8_t const *)0xA001FFD0 + 8 * s;
        int n = 0;
        for(int i = 0; i < 8; i++) n += p[i] != 0xff;
        if(n == 8) {
            memcpy(id, p, 8);
            break;
        }
    }
#endif
}

static int n_word(void)
{
#ifdef M2_HOST
    char const *e = getenv("SIM_CALC_N");
    return e ? atoi(e) : 0;
#else
    return (int)*(volatile uint32_t const *)0xFD801428;
#endif
}

static char *cpy(char *d, char const *s) { while(*s) *d++ = *s++; *d = 0; return d; }

static char hexd(int v) { v &= 15; return (char)(v < 10 ? '0' + v : 'A' + v - 10); }

/* the OS's check (0x8032D746): 16-bit words, low byte first, of the text and its 0 */
static uint16_t rot16(uint32_t x, int n) { x &= 0xffff; return (uint16_t)((x >> n) | (x << (16 - n))); }
uint16_t website_check(char const *s)
{
    uint32_t h = 0xffffbeefu;
    int n = (int)strlen(s);
    for(int i = 0; n > 0; i += 2, n -= 2) {
        uint32_t w = (uint8_t)s[i] | ((uint32_t)(uint8_t)(n > 1 ? s[i + 1] : 0) << 8);
        uint32_t a = h ^ w;
        h = (h ^ (uint32_t)(rot16(a, 3) ^ rot16(a, 9))) + a;
    }
    return (uint16_t)h;
}

void website_url(char *out)
{
    uint8_t raw[4];
    raw_model(raw);
    char model[4] = "000";
    static uint8_t const blank[4] = { 0xff, 0xff, 0xff, 0xff };
    if(memcmp(raw, blank, 4)) {
        model[0] = (char)(raw[0] & 0x3f);
        model[1] = (char)raw[1];
        model[2] = (char)raw[2];
    }
    int nn, build = 0x0202;
    if(!memcmp(raw, "875", 4)) nn = 1, build |= 0x2000;
    else if(!memcmp(raw, "877", 4)) nn = 5, build |= 0x1000;
    else {
        nn = n_word();
        if(nn < 1 || nn > 7 || nn == 3) nn = 0;
    }
    char id[9];
    website_id(id);
    char q[48];
    char *p = q;
    p = cpy(p, "I-");
    p = cpy(p, model);
    p = cpy(p, "0220");
    for(int s = 12; s >= 0; s -= 4) *p++ = hexd(build >> s);
    p = cpy(p, "+U-");
    p = cpy(p, id);
    p = cpy(p, "+N-");
    *p++ = '0'; *p++ = (char)('0' + nn);
    p = cpy(p, "+M-099");
    *p = 0;
    uint16_t ck = website_check(q);
    p = cpy(out, "https://wes.casio.com/calc/cg/?q=");
    p = cpy(p, q);
    for(int s = 12; s >= 0; s -= 4) *p++ = hexd(ck >> s);
    *p = 0;
}

//--- the QR code: version 8 (49 x 49), level L ---------------------------------

#define QN       49
#define QDATA    194      /* 2 blocks of 97 data codewords */
#define QBLOCK   97
#define QEC      24       /* error correction codewords per block */

typedef struct { uint8_t b[QDATA]; int bits; } bitbuf_t;

static void put(bitbuf_t *bb, uint32_t v, int n)
{
    for(int i = n - 1; i >= 0; i--) {
        if(bb->bits >= QDATA * 8) return;
        if((v >> i) & 1) bb->b[bb->bits >> 3] |= (uint8_t)(0x80 >> (bb->bits & 7));
        bb->bits++;
    }
}

static int an_value(char c)
{
    static char const al[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    if(!c) return -1;
    char const *p = strchr(al, c);
    return p ? (int)(p - al) : -1;
}
static bool is_num(char c) { return c >= '0' && c <= '9'; }
static bool is_an(char c) { return an_value(c) >= 0; }
static int bits_num(int n) { return n / 3 * 10 + (n % 3 == 1 ? 4 : n % 3 == 2 ? 7 : 0); }
static int bits_an(int n) { return n / 2 * 11 + (n & 1 ? 6 : 0); }

enum { M_NUM = 1, M_AN = 2, M_8 = 4 };
static int mode_at(char const *s) { return !*s ? 0 : is_num(*s) ? M_NUM : is_an(*s) ? M_AN : M_8; }

/* The runs, as the OS splits them (checked on 180 IDs): a byte run ends where an
   alphanumeric run (digits count as alphanumeric there) is worth a mode switch;
   an alphanumeric run never breaks for its digits; a numeric run (from the start
   or after a byte run) joins what follows when that is cheaper. Costs in bits,
   with the 4-bit mode and the length field (8 / 9 / 10 bits at version 8). */
static int eat8(char const *s)
{
    char const *p = s + 1;
    while(*p) {
        int m = mode_at(p);
        if(m == M_NUM || m == M_AN) {
            char const *q = p;
            while(is_an(*q)) q++;
            int sw = mode_at(q) == M_8 ? 4 + 8 : 0;
            int dif = 8 * (int)(p - s) + bits_an((int)(q - p)) + 4 + 9 + sw - 8 * (int)(q - s);
            if(dif < 0) break;
            p = q;
        }
        else p++;
    }
    return (int)(p - s);
}
static int eat_an(char const *s, int *mode)
{
    char const *p = s;
    while(is_an(*p)) p++;
    int run = (int)(p - s);
    if(*p && !is_an(*p) && bits_an(run) + 4 + 9 + 8 - 8 * (run + 1) > 0) {
        *mode = M_8;
        return eat8(s);
    }
    *mode = M_AN;
    return run;
}
static int eat_num(char const *s, int *mode)
{
    char const *p = s;
    while(is_num(*p)) p++;
    int run = (int)(p - s), m = mode_at(p);
    if(m == M_8 && bits_num(run) + 4 + 10 + 8 - 8 * (run + 1) > 0) {
        *mode = M_8;
        return eat8(s);
    }
    if(m == M_AN && bits_num(run) + 4 + 10 + 6 - bits_an(run + 1) > 0)
        return eat_an(s, mode);
    *mode = M_NUM;
    return run;
}

static void encode(bitbuf_t *bb, char const *s)
{
    while(*s) {
        int m = mode_at(s), mode, n;
        if(m == M_NUM) n = eat_num(s, &mode);
        else if(m == M_AN) n = eat_an(s, &mode);
        else { n = eat8(s); mode = M_8; }
        if(n <= 0) break;
        put(bb, (uint32_t)mode, 4);
        if(mode == M_NUM) {
            put(bb, (uint32_t)n, 10);
            int i = 0;
            for(; i + 3 <= n; i += 3) put(bb, (uint32_t)((s[i] - '0') * 100 + (s[i + 1] - '0') * 10 + s[i + 2] - '0'), 10);
            if(n - i == 2) put(bb, (uint32_t)((s[i] - '0') * 10 + s[i + 1] - '0'), 7);
            if(n - i == 1) put(bb, (uint32_t)(s[i] - '0'), 4);
        }
        else if(mode == M_AN) {
            put(bb, (uint32_t)n, 9);
            int i = 0;
            for(; i + 2 <= n; i += 2) put(bb, (uint32_t)(an_value(s[i]) * 45 + an_value(s[i + 1])), 11);
            if(i < n) put(bb, (uint32_t)an_value(s[i]), 6);
        }
        else {
            put(bb, (uint32_t)n, 8);
            for(int i = 0; i < n; i++) put(bb, (uint8_t)s[i], 8);
        }
        s += n;
    }
    int room = QDATA * 8 - bb->bits;
    put(bb, 0, room < 4 ? room : 4);
    if(bb->bits & 7) put(bb, 0, 8 - (bb->bits & 7));
    for(int i = 0; bb->bits < QDATA * 8; i++) put(bb, i & 1 ? 0x11 : 0xec, 8);
}

/* Reed-Solomon over GF(256), x^8 + x^4 + x^3 + x^2 + 1 */
static uint8_t gmul(uint8_t a, uint8_t b)
{
    uint8_t r = 0;
    while(b) {
        if(b & 1) r ^= a;
        a = (uint8_t)((a << 1) ^ (a & 0x80 ? 0x1d : 0));
        b >>= 1;
    }
    return r;
}
static void rs(uint8_t const *data, int n, uint8_t *ec)
{
    uint8_t gen[QEC + 1] = { 1 };
    uint8_t root = 1;
    for(int i = 0; i < QEC; i++) {          /* (x - a^0)(x - a^1)...: highest power first */
        for(int j = i + 1; j > 0; j--) gen[j] = (uint8_t)(gen[j] ^ gmul(gen[j - 1], root));
        root = gmul(root, 2);
    }
    memset(ec, 0, QEC);
    for(int i = 0; i < n; i++) {
        uint8_t f = data[i] ^ ec[0];
        memmove(ec, ec + 1, QEC - 1);
        ec[QEC - 1] = 0;
        for(int j = 0; j < QEC; j++) ec[j] ^= gmul(gen[j + 1], f);
    }
}

/* modules: bit 0 dark; F = a function module (not masked, not data) */
#define F 0x20
static uint8_t (*qm)[QN];      /* V1APPS2: website_qr's own out (no static copy: the giac build's RAM) */

static void finder(int r, int c)
{
    for(int i = -1; i <= 7; i++)
        for(int j = -1; j <= 7; j++) {
            int y = r + i, x = c + j;
            if(y < 0 || x < 0 || y >= QN || x >= QN) continue;
            bool dark = i >= 0 && i <= 6 && j >= 0 && j <= 6
                && (i == 0 || i == 6 || j == 0 || j == 6 || (i >= 2 && i <= 4 && j >= 2 && j <= 4));
            qm[y][x] = F | dark;
        }
}

static bool fmt_cell(int r, int c)
{
    if(r == 8 && c != 6 && (c <= 8 || c >= QN - 8)) return true;
    if(c == 8 && r != 6 && (r <= 8 || r >= QN - 8)) return true;     /* (QN-8, 8): the dark module */
    return false;
}

static void functions(void)
{
    memset(qm, 0, QN * QN);
    finder(0, 0); finder(0, QN - 7); finder(QN - 7, 0);
    for(int i = 8; i < QN - 8; i++) qm[6][i] = qm[i][6] = F | !(i & 1);
    static int const al[3] = { 6, 24, 42 };
    for(int a = 0; a < 3; a++)
        for(int b = 0; b < 3; b++) {
            if((a == 0 && b == 0) || (a == 0 && b == 2) || (a == 2 && b == 0)) continue;
            for(int i = -2; i <= 2; i++)
                for(int j = -2; j <= 2; j++)
                    qm[al[a] + i][al[b] + j] = F | (i == -2 || i == 2 || j == -2 || j == 2 || (i == 0 && j == 0));
        }
    uint32_t ver = 0x085bc;                  /* version 8's 18 bits */
    for(int i = 0; i < 18; i++) {
        uint8_t d = F | ((ver >> i) & 1);
        qm[i / 3][QN - 11 + i % 3] = d;
        qm[QN - 11 + i % 3][i / 3] = d;
    }
    for(int r = 0; r < QN; r++)
        for(int c = 0; c < QN; c++)
            if(fmt_cell(r, c)) qm[r][c] = F;  /* light until the mask is chosen (as the OS) */
}

static void place(uint8_t const *cw, int n)
{
    int bit = 0;
    bool up = true;
    for(int c = QN - 1; c > 0; c -= 2) {
        if(c == 6) c--;
        for(int k = 0; k < QN; k++) {
            int r = up ? QN - 1 - k : k;
            for(int d = 0; d < 2; d++) {
                int x = c - d;
                if(qm[r][x] & F) continue;
                bool v = bit < n * 8 && ((cw[bit >> 3] >> (7 - (bit & 7))) & 1);
                qm[r][x] = (uint8_t)(v ? 2 : 0);    /* bit 1: the data, before the mask */
                bit++;
            }
        }
        up = !up;
    }
}

static bool mask_at(int k, int i, int j)
{
    switch(k) {
    case 0: return (i + j) % 2 == 0;
    case 1: return i % 2 == 0;
    case 2: return j % 3 == 0;
    case 3: return (i + j) % 3 == 0;
    case 4: return (i / 2 + j / 3) % 2 == 0;
    case 5: return (i * j) % 2 + (i * j) % 3 == 0;
    case 6: return ((i * j) % 2 + (i * j) % 3) % 2 == 0;
    default: return ((i * j) % 3 + (i + j) % 2) % 2 == 0;
    }
}

static void apply_mask(int k)
{
    for(int r = 0; r < QN; r++)
        for(int c = 0; c < QN; c++)
            if(!(qm[r][c] & F)) qm[r][c] = (uint8_t)((qm[r][c] & 2) | (((qm[r][c] >> 1) & 1) ^ mask_at(k, r, c)));
}

#define DK(r, c) (qm[r][c] & 1)
/* The OS's score (0x8032E308): a run of 6 or more of one colour adds its length
   less 2 (a run of 5 adds nothing); each 2 x 2 block of one colour 3; each
   dark-light-dark x 3-light-dark row or column with light (or the edge) just
   before and after it 40; 10 for each 5 % the light share is from half */
static int qr_penalty(void)
{
    int pen = 0, light = 0;
    for(int pass = 0; pass < 2; pass++)
        for(int i = 0; i < QN; i++)
            for(int j = 0; j < QN - 4;) {
                int a = pass ? DK(j, i) : DK(i, j), k = j + 1, n = 1;
                while(k < QN && (pass ? DK(k, i) : DK(i, k)) == a) n++, k++;
                if(n > 5) pen += n - 2;
                j = k;
            }
    for(int i = 0; i < QN - 1; i++)
        for(int j = 0; j < QN - 1; j++) {
            int a = DK(i, j);
            if(DK(i + 1, j) == a && DK(i, j + 1) == a && DK(i + 1, j + 1) == a) pen += 3;
        }
    for(int pass = 0; pass < 2; pass++)
        for(int i = 0; i < QN; i++)
            for(int j = 0; j < QN - 6; j++) {
#define AT(o) (pass ? DK(j + (o), i) : DK(i, j + (o)))
                if(j >= 1 && AT(-1)) continue;
                if(AT(0) && !AT(1) && AT(2) && AT(3) && AT(4) && !AT(5) && AT(6) && (j >= QN - 7 || !AT(7)))
                    pen += 40;
#undef AT
            }
    for(int r = 0; r < QN; r++)
        for(int c = 0; c < QN; c++) light += !DK(r, c);
    pen += abs(50 - light * 100 / (QN * QN)) / 5 * 10;
    return pen;
}

static void format_bits(int mask)
{
    int info = 0x08 + mask;                   /* level L */
    int d = info << 10;
    for(int i = 0; i < 5; i++)
        if(d & (1 << (14 - i))) d ^= 0x0537 << (4 - i);
    d = (d + (info << 10)) ^ 0x5412;
#define B(i) (uint8_t)(F | ((d >> (i)) & 1))
    for(int i = 0; i <= 5; i++) qm[i][8] = B(i);      /* column 8 going down: bits 0-5 */
    qm[7][8] = B(6); qm[8][8] = B(7); qm[8][7] = B(8);
    for(int i = 9; i <= 14; i++) qm[8][14 - i] = B(i);
    for(int i = 0; i <= 7; i++) qm[8][QN - 1 - i] = B(i);
    qm[QN - 8][8] = F | 1;
    for(int i = 8; i <= 14; i++) qm[QN - 15 + i][8] = B(i);
#undef B
}

int website_qr(char const *url, uint8_t out[49][49])
{
    bitbuf_t bb;
    memset(&bb, 0, sizeof bb);
    encode(&bb, url);
    uint8_t cw[QDATA + 2 * QEC], ec[2][QEC];
    rs(bb.b, QBLOCK, ec[0]);
    rs(bb.b + QBLOCK, QBLOCK, ec[1]);
    for(int i = 0; i < QBLOCK; i++) cw[2 * i] = bb.b[i], cw[2 * i + 1] = bb.b[QBLOCK + i];
    for(int i = 0; i < QEC; i++) cw[QDATA + 2 * i] = ec[0][i], cw[QDATA + 2 * i + 1] = ec[1][i];
    qm = out;                   /* worked on in place; only bit 0 is left in it at the end */
    functions();
    place(cw, QDATA + 2 * QEC);
    int best = -1, best_pen = 0;
    for(int k = 0; k < 8; k++) {
        apply_mask(k);
        int p = qr_penalty();
        if(best < 0 || p < best_pen) best = k, best_pen = p;
    }
    apply_mask(best);
    format_bits(best);
    for(int r = 0; r < QN; r++)
        for(int c = 0; c < QN; c++) out[r][c] = qm[r][c] & 1;
    return best;
}

//--- the page ----------------------------------------------------------------

#define QX 178      /* the code's left column and top row (4 px modules, real OS) */
#define QY 10

static void draw(void)
{
    static char url[96];
    static uint8_t m[QN][QN];
    website_url(url);
    website_qr(url, m);
    char id[16] = "ID: ";
    website_id(id + 4);
    os_clear();
    int x0 = FR_X + at_right(QX), y0 = FR_Y + QY;
    /* the code keeps Casio's black on white in every theme, with its margin */
    theme_raw_rect(x0 - 10, FR_Y, FR_X + FR_W - 1, FR_Y + FR_H - 1);
    for(int r = 0; r < QN; r++)
        for(int c = 0; c < QN; c++)
            if(m[r][c]) drect(x0 + 4 * c, y0 + 4 * r, x0 + 4 * c + 3, y0 + 4 * r + 3, OS_BLACK);
    os_text(FR_X + 18, FR_Y + 78, OSF_MENU, OS_BLACK, "Website");
    os_text(FR_X + 18, FR_Y + at_bottom(183), OSF_MENU, OS_BLACK, id);
    dupdate();
}

/* LEFT / RIGHT: the next of the OS's five backlight levels (in CG100+'s steps) */
static void step_backlight(int dir)
{
    static int const lv[5] = { 20, 24, 29, 31, 34 };
#ifdef M2_HOST
    int cur = os_backlight > 0 ? os_backlight : 29;
#else
    if(!backlight_init()) return;
    int cur = os_backlight > 0 ? os_backlight : backlight_get();
#endif
    int to = cur;
    if(dir > 0) { for(int i = 0; i < 5; i++) if(lv[i] > cur) { to = lv[i]; break; } }
    else { for(int i = 4; i >= 0; i--) if(lv[i] < cur) { to = lv[i]; break; } }
    if(to == cur) return;
#ifndef M2_HOST
    backlight_set(to);
#endif
    os_backlight = to;
    calc_save_settings();
}

void website_page(void)
{
    key_wait_release();
    draw();
    while(1) {
        int k = key_wait();
        if(k == K_AC || k == K_BACK || k == K_HOME) break;
        if(k == K_LEFT || k == K_RIGHT) step_backlight(k == K_RIGHT ? 1 : -1);
    }
}
