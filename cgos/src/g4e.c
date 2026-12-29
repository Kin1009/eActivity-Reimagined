/* EACT1: .g4e files (g4e.h; the format is docs/g4e.md). Numbers in them are big-endian. */
#include "g4e.h"
#include "calcpage.h"
#include "cg.h"
#include "cudb.h"
#include "latex.h"
#ifdef M2_HOST
#define cg_files_sandbox false
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t be32(uint8_t const *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t be16(uint8_t const *p) { return (uint32_t)p[0] << 8 | p[1]; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static uint32_t crc32(uint8_t const *p, uint32_t n)
{
    static uint32_t t[16];
    if(!t[1]) for(int i = 0; i < 16; i++) {
        uint32_t c = i;
        for(int k = 0; k < 4; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1;
        t[i] = c;
    }
    uint32_t c = ~0u;
    while(n--) { c ^= *p++; c = c >> 4 ^ t[c & 15]; c = c >> 4 ^ t[c & 15]; }
    return ~c;
}

//--- Characters -------------------------------------------------------------------------

/* Casio's characters that Unicode has too, in runs: the first Casio code, its code point, how many */
static struct { uint16_t c, u; uint8_t n; } const runs[] = {
    { ' ', ' ', 95 },
    { 0xE501, 0xC0, 23 }, { 0xE518, 0xD8, 7 }, { 0xE601, 0xE0, 23 }, { 0xE618, 0xF8, 7 },          /* accents */
    { 0xE540, 0x391, 17 }, { 0xE551, 0x3A3, 1 }, { 0xE553, 0x3A4, 6 },                              /* Greek */
    { 0xE640, 0x3B1, 17 }, { 0xE651, 0x3C3, 1 }, { 0xE652, 0x3C2, 1 }, { 0xE653, 0x3C4, 6 },
    { 0x8C, 0xB0, 1 }, { 0xA9, 0xD7, 1 }, { 0xB9, 0xF7, 1 }, { 0x10, 0x2264, 1 }, { 0x11, 0x2260, 1 }, { 0x12, 0x2265, 1 },
    { 0x13, 0x21D2, 1 }, { 0x86, 0x221A, 1 }, { 0x87, 0x2212, 1 }, { 0xE5BE, 0xB1, 1 }, { 0xE5BF, 0x2213, 1 },
    { 0xE5C0, 0x2070, 1 }, { 0xE5C1, 0xB9, 1 }, { 0xE5C2, 0xB2, 2 }, { 0xE5C4, 0x2074, 6 }, { 0xE5D0, 0x2080, 10 },
    { 0xE690, 0x2190, 1 }, { 0xE691, 0x2192, 1 }, { 0xE692, 0x2191, 1 }, { 0xE693, 0x2193, 7 },
    { 0xE69A, 0x25C0, 1 }, { 0xE69B, 0x25B6, 1 }, { 0xE69C, 0x25B2, 1 }, { 0xE69D, 0x25BC, 1 },
    { 0xE6A3, 0x25CB, 1 }, { 0xE6A4, 0x25CF, 1 }, { 0xE6A5, 0x25A1, 1 }, { 0xE6A6, 0x25A0, 1 }, { 0xE6A7, 0x25C7, 1 },
    { 0xE6A8, 0x25C6, 1 }, { 0xE6A9, 0x2611, 1 }, { 0xE6AC, 0x25B3, 1 }, { 0xE6AD, 0x25BD, 1 }, { 0xE6A0, 0x203B, 1 },
    { 0xE5AD, 0x2606, 1 }, { 0xE5E0, 0x2660, 1 }, { 0xE5E1, 0x2663, 1 }, { 0xE5E2, 0x2665, 2 },
    { 0xE6C3, 0x222A, 1 }, { 0xE6C4, 0x2229, 1 }, { 0xE6D5, 0x22A5, 1 }, { 0xE6D6, 0x21D4, 1 }, { 0xE6D7, 0x2225, 1 },
    { 0xE6DB, 0x2234, 2 }, { 0x7F54, 0x2220, 1 }, { 0x7F53, 0x221E, 1 }, { 0x7F50, 0x2148, 1 },
};

int g4_utf8(uint16_t code, char *out)
{
    uint32_t u = code == 0x90 ? 'x' : 0x100000u + code;         /* (the x key's own x) */
    for(unsigned i = 0; i < sizeof runs / sizeof *runs; i++)
        if(code >= runs[i].c && code < runs[i].c + runs[i].n) u = runs[i].u + (code - runs[i].c);
    if(u < 0x80) { out[0] = (char)u; return 1; }
    /* EACT4: a sign of our own that Unicode has: as that, or a page read back would have a ? for it */
    if(code >> 8 == 0xE8) { char const *s = latex_utf8(code); if(s) { int const k = (int)strlen(s); memcpy(out, s, (size_t)k); return k; } }
    int n = u < 0x800 ? 2 : u < 0x10000 ? 3 : 4;
    for(int i = n - 1; i > 0; i--) { out[i] = (char)(0x80 | (u & 63)); u >>= 6; }
    out[0] = (char)((0xF00 >> n & 0xFF) | u);
    return n;
}

static void add_code(expr_t *e, int code)
{
    cursor_t c = { e, e->n };
    m2_insert_char(&c, (uint16_t)code);
}

/* one character of s (n > 0 bytes left): its bytes; *u: its code point, or -1 */
static int utf8(uint8_t const *s, int n, int32_t *u)
{
    int k = s[0] < 0x80 ? 1 : (s[0] & 0xE0) == 0xC0 ? 2 : (s[0] & 0xF0) == 0xE0 ? 3 : (s[0] & 0xF8) == 0xF0 ? 4 : 0;
    *u = -1;
    if(!k || k > n) return 1;
    int32_t v = k == 1 ? s[0] : s[0] & (0x7F >> k);
    for(int i = 1; i < k; i++) { if((s[i] & 0xC0) != 0x80) return 1; v = v << 6 | (s[i] & 63); }
    *u = v;
    return k;
}

int g4_put_text(expr_t *e, char const *s, int n)
{
    int was = e->n;
    for(int i = 0; i < n && e->n < G4E_ITEMS; ) {
        int32_t u;
        int k = utf8((uint8_t const *)s + i, n - i, &u), code = 0;
        if(u >= 0x100001 && u <= 0x10EFFF) code = u - 0x100000;     /* (never one of our tokens, 0xF000 up) */
        else for(unsigned c = 0; c < sizeof runs / sizeof *runs; c++) if(u >= runs[c].u && u < runs[c].u + runs[c].n) code = runs[c].c + (u - runs[c].u);
        /* (a lone lead byte would swallow the next character when it is drawn; 0xE8 and 0xE9: our own signs and letters) */
        if(code == 0x7F || (code >= 0xE5 && code <= 0xE7) || (code > 0xFF && code >> 8 != 0x7F && (code >> 8 < 0xE5 || code >> 8 > 0xE9))
           || (code > 0xFF && !(code & 0xFF))) code = '?';
        if(code) add_code(e, code);
        else {
            /* what the PC wrote: the Database notes' reader has the quotes, dashes and accents */
            char t[8];
            cudb_text(s + i, k, t, sizeof t);
            for(char *p = t; *p; p += cudb_char_len(p)) add_code(e, cudb_char_len(p) == 2 ? (uint8_t)p[0] << 8 | (uint8_t)p[1] : (uint8_t)p[0]);
        }
        i += k;
    }
    return e->n - was;
}

/* ... and as plain Casio text (titles, memos): at most max characters */
static void text_in(uint8_t const *b, uint32_t n, char *out, int max)
{
    expr_t *e = m2_new(NULL, 0, false);
    int o = 0;
    if(e) {
        g4_put_text(e, (char const *)b, n > 4096 ? 4096 : (int)n);
        for(int i = 0; i < e->n && i < max; i++) {
            int c = e->it[i].code;
            if(c > 0xFF) out[o++] = (char)(c >> 8);
            out[o++] = (char)c;
        }
        m2_free(e);
    }
    out[o] = 0;
}

//--- The page in memory -----------------------------------------------------------------

g4line_t *g4_line(int kind)
{
    g4line_t *l = calloc(1, sizeof *l);
    if(!l) return NULL;
    l->kind = (uint8_t)kind;
    if(kind == G4_TEXT || kind == G4_CALC) {
        l->e = m2_new(NULL, 0, false);
        if(!l->e) { free(l); return NULL; }
    }
    return l;
}

void g4_line_free(g4line_t *l)
{
    if(!l) return;
    if(l->e) m2_free(l->e);
    if(l->res) m2_free(l->res);
    if(l->ans) calc_page_free((calc_ans_t *)l->ans);
    cudb_piece_close(l->piece);
    free(l->memo);
    free(l->data);
    free(l);
}

g4line_t *g4_line_copy(g4line_t const *l)
{
    g4line_t *c = malloc(sizeof *c);
    if(!c) return NULL;
    *c = *l;
    c->ans = NULL;
    c->piece = NULL;
    c->e = l->e ? m2_copy(l->e, NULL, 0) : NULL;
    c->res = l->res ? m2_copy(l->res, NULL, 0) : NULL;
    c->memo = l->memo ? strdup(l->memo) : NULL;
    c->data = l->len ? malloc(l->len) : NULL;
    if(c->data) memcpy(c->data, l->data, l->len);
    if((l->e && !c->e) || (l->len && !c->data)) { g4_line_free(c); return NULL; }
    return c;
}

g4line_t *g4_rich(char const *s, int n)
{
    g4line_t *l = g4_line(G4_RICH);
    if(!l || !n) return l;
    l->data = malloc((size_t)n);
    if(!l->data) { g4_line_free(l); return NULL; }
    memcpy(l->data, s, (size_t)n);
    l->len = (uint32_t)n;
    return l;
}

bool g4_insert(g4page_t *p, int at, g4line_t *l)
{
    if(!l) return false;
    if(p->n >= G4E_LINES) { g4_line_free(l); return false; }
    if(p->n >= p->cap) {
        int cap = p->cap ? p->cap * 2 : 32;
        g4line_t **q = realloc(p->ln, cap * sizeof *q);
        if(!q) { g4_line_free(l); return false; }
        p->ln = q;
        p->cap = cap;
    }
    memmove(p->ln + at + 1, p->ln + at, (p->n - at) * sizeof *p->ln);
    p->ln[at] = l;
    p->n++;
    p->dirty = true;
    return true;
}

g4line_t *g4_take(g4page_t *p, int at)
{
    g4line_t *l = p->ln[at];
    p->n--;
    memmove(p->ln + at, p->ln + at + 1, (p->n - at) * sizeof *p->ln);
    p->dirty = true;
    return l;
}

void g4_page_free(g4page_t *p)
{
    for(int i = 0; i < p->n; i++) g4_line_free(p->ln[i]);
    free(p->ln);
    memset(p, 0, sizeof *p);
}

//--- Expressions ------------------------------------------------------------------------
/* u16 items (bit 15: small), then each item: u8 kind | parts present << 4, u16 code, then its parts'
   expressions, as CG100P.VAR has them. A Catalog token is u8 0x0F, u8 1 value or 0 function, u8 length,
   its name: the Catalog's order may change between versions, its names stay. */
#define IS_CAT(c) ((c) >= 0xF100 || ((c) >= 0xD000 && (c) < 0xE000))
char const *cat_token_name(uint16_t code, bool *value);         /* catalog.c */
uint16_t cat_token_find(char const *name, bool value);

/* What is read is drawn and worked out like a typed line, so it must be one that could be typed: every
   template with its own parts, a grid with its cells, no code outside the tokens. */
static expr_t *expr_get(uint8_t const *b, uint32_t n, uint32_t *at, expr_t *parent, int pi, int depth, bool cells)
{
    static uint8_t const parts[] = { 0, 2, 1, 1, 3, 2, 2, 2, 1, 3, 2, 4, 1, 1 };     /* by itemkind_t */
    if(depth > 30 || n - *at < 2) return NULL;
    uint32_t k = be16(b + *at), items = k & 0x7FFF;
    *at += 2;
    if(items > (n - *at) / 3) return NULL;
    expr_t *e = m2_new(parent, pi, k >> 15);
    if(!e) return NULL;
    if(items && !(e->it = calloc(items, sizeof *e->it))) { m2_free(e); return NULL; }
    e->cap = (int)items;
    for(uint32_t i = 0; i < items; i++) {
        if(n - *at < 3) goto bad;
        uint8_t const *q = b + *at;
        item_t *it = &e->it[i];
        *at += 3;
        if(q[0] == 0x0F && !cells) {
            char name[64];
            if(q[2] > n - *at || q[2] >= sizeof name) goto bad;
            memcpy(name, q + 3, q[2]);
            name[q[2]] = 0;
            *at += q[2];
            it->code = cat_token_find(name, q[1]);
            if(!it->code) it->code = '?';
            e->n++;
            continue;
        }
        int kind = q[0] & 15, code = (int)be16(q + 1);
        if(kind > IT_CELL || (kind == IT_CELL) != cells || q[0] >> 4 != (1 << parts[kind]) - 1) goto bad;
        if(kind == IT_CHAR && (!code || code >= TOK_COUNT_ || IS_CAT(code))) goto bad;
        it->kind = (uint8_t)kind;
        it->code = (uint16_t)code;
        e->n++;
        expr_t **sl[4] = { &it->a, &it->b, &it->c, &it->d };
        for(int s = 0; s < parts[kind]; s++)
            if(!(*sl[s] = expr_get(b, n, at, e, (int)i, depth + 1, kind == IT_GRID))) goto bad;
        if(kind == IT_GRID && (!code || it->a->n != (code >> 8) * (code & 255))) goto bad;
    }
    return e;
bad:
    /* (a template cut short must not be walked by m2_free: its missing parts are NULL, which it skips) */
    m2_free(e);
    return NULL;
}
static expr_t *expr_in(uint8_t const *b, uint32_t n) { uint32_t at = 0; return expr_get(b, n, &at, NULL, 0, 0, false); }

//--- Reading ----------------------------------------------------------------------------

static bool text_runs_in(expr_t *e, uint8_t const *b, uint32_t n)
{
    uint32_t at = 0;
    while(at < n) {
        if(n - at < 3) return false;
        uint32_t len = be16(b + at + 1);
        int type = b[at];
        at += 3;
        if(len > n - at) return false;
        if(type == 0) g4_put_text(e, (char const *)b + at, (int)len);
        else if(type == 1) {
            expr_t *x = expr_in(b + at, len);
            if(!x) return false;
            cursor_t c = { e, e->n };
            if(e->n + x->n <= G4E_ITEMS) m2_insert_expr(&c, x);
            m2_free(x);
        }
        else return false;
        at += len;
    }
    return true;
}

/* one chunk -> a line, or NULL (*bad: it was broken; else no memory, or a title or memo) */
static g4line_t *chunk_in(g4page_t *p, int type, int flags, uint8_t const *b, uint32_t n, bool *bad)
{
    *bad = false;
    if(type == G4_TITLE) { text_in(b, n, p->title, G4E_TITLE); return NULL; }
    if(type == G4_MEMO) {
        char m[2 * G4E_MEMO + 1];
        text_in(b, n, m, G4E_MEMO);
        if(p->n && m[0]) { free(p->ln[p->n - 1]->memo); p->ln[p->n - 1]->memo = strdup(m); }
        return NULL;
    }
    g4line_t *l = g4_line(type);
    if(!l) return NULL;
    l->flags = (uint8_t)flags;
    bool ok = true;
    switch(type) {
    case G4_TEXT:
        ok = n >= 2;
        if(!ok) break;
        l->style = b[0] < G4S_COUNT ? b[0] : 0;
        l->colour = b[1] <= 7 ? b[1] : 0;
        ok = text_runs_in(l->e, b + 2, n - 2);
        break;
    case G4_CALC: {
        /* the calculation, the answer, the note: u16 length, then the bytes, each */
        uint32_t at = 0;
        for(int part = 0; part < 3 && ok; part++) {
            ok = n - at >= 2;
            uint32_t len = ok ? be16(b + at) : 0;
            ok = ok && len <= n - at - 2;
            if(!ok) break;
            uint8_t const *q = b + at + 2;
            at += 2 + len;
            if(part == 2) { text_in(q, len, l->note, 31); break; }
            if(!len) continue;
            expr_t *x = expr_in(q, len);
            if(!x) { ok = false; break; }
            if(part == 0) { m2_free(l->e); l->e = x; }
            else l->res = x;
        }
        break;
    }
    case G4_STOP: break;
    case G4_PICTURE: {
        /* size, then one page as in a .CUI (docs/cudb.md): its 8-byte head, the row table, the rows */
        cudb_page_t pg;
        char err[8];
        ok = n >= 9 && b[0] >= 1 && b[0] <= 64 && cudb_page_head(b + 1, n - 1, &pg, err, sizeof err)
            && 8u + 4u * pg.h + pg.len == n - 1;
        if(!ok) break;
        pg.data = (uint8_t *)b + 9;
        ok = cudb_page_check(&pg, err, sizeof err);
        l->size = b[0];
        b++;
        n--;
        goto raw;
    }
    case G4_STRIP: {
        /* the app, its title, the sum of its records (the app trusts them), the records */
        ok = n >= 2 && 6u + b[1] <= n;
        if(!ok) break;
        l->app = b[0];
        text_in(b + 2, b[1], l->title, G4E_STITLE);
        uint32_t sum = be32(b + 2 + b[1]);
        n -= 6u + b[1];
        b += 6u + b[1];
        ok = crc32(b, n) == sum;
        goto raw;
    }
    default:
raw:
        if(!ok || !n) break;
        l->data = malloc(n);
        if(!l->data) { g4_line_free(l); return NULL; }
        memcpy(l->data, b, n);
        l->len = n;
    }
    if(!ok) { g4_line_free(l); *bad = true; return NULL; }
    return l;
}

int g4_parse(uint8_t const *b, uint32_t n, g4page_t *p)
{
    if(n < G4E_HEAD || memcmp(b, "G4EA", 4)) return G4E_NOT;
    if(b[5] > G4E_VERSION) return G4E_NEWER;            /* the oldest reader that can read it */
    uint32_t head = be16(b + 6), size = be32(b + 8);
    if(head < G4E_HEAD || head > n) return G4E_DAMAGED;
    p->saves = be32(b + 16);
    int cur = (int)be16(b + 20), r = G4E_OK;
    if(size > n - head) { size = n - head; r = G4E_DAMAGED; }
    b += head;
    if(r == G4E_OK && crc32(b, size) != be32(b - head + 12)) r = G4E_DAMAGED;
    for(uint32_t at = 0; at < size; ) {
        if(size - at < 8) { r = G4E_DAMAGED; break; }
        uint32_t len = be32(b + at + 4);
        if(len > size - at - 8) { r = G4E_DAMAGED; break; }
        bool bad;
        g4line_t *l = chunk_in(p, b[at], b[at + 1], b + at + 8, len, &bad);
        if(bad) r = G4E_DAMAGED;
        else if(l) { if(!g4_insert(p, p->n, l)) { r = p->n >= G4E_LINES ? G4E_DAMAGED : G4E_MEMORY; break; } }
        else if(b[at] != G4_TITLE && b[at] != G4_MEMO) { r = G4E_MEMORY; break; }
        at += 8 + (len + 3) / 4 * 4;
    }
    p->cur = cur < p->n ? cur : p->n ? p->n - 1 : 0;
    p->dirty = false;
    return r;
}

static uint8_t *file_in(char const *path, uint32_t *n, int *why)
{
    int size = file_size(path);
    *why = size < 0 ? G4E_MISSING : size > G4E_MAX ? G4E_NOT : G4E_MEMORY;
    if(size < 0 || size > G4E_MAX) return NULL;
    uint8_t *b = malloc(size + 1);
    if(!b) return NULL;
    int at = 0;
    while(at < size) {
        int want = size - at > 32768 ? 32768 : size - at;
        int got = file_read_part(path, at, b + at, want);
        if(got <= 0) break;
        at += got;
    }
    *n = (uint32_t)at;
    return b;
}

char g4_dir[G4E_PATH - 13] = G4E_DIR;
void g4_path(char *out, char const *name, char const *ext) { sprintf(out, "%s\\%.8s.%s", g4_dir, name, ext); }

int g4_load(char const *name, g4page_t *p)
{
    char path[G4E_PATH];
    uint32_t n = 0;
    int r;
    memset(p, 0, sizeof *p);
    g4_path(path, name, "G4E");
    uint8_t *b = file_in(path, &n, &r);
    if(!b) return r;
    r = g4_parse(b, n, p);
    free(b);
    snprintf(p->name, sizeof p->name, "%s", name);
    return r;
}

bool g4_peek(char const *name, char *title, int size)
{
    uint8_t b[G4E_HEAD + 8 + 4 * G4E_TITLE];
    char path[G4E_PATH], t[2 * G4E_TITLE + 1];
    g4_path(path, name, "G4E");
    int n = file_read_part(path, 0, b, sizeof b);
    snprintf(title, size, "%s", name);
    if(n < G4E_HEAD || memcmp(b, "G4EA", 4)) return false;
    int at = (int)be16(b + 6);
    if(at + 8 > n || b[at] != G4_TITLE) return true;
    uint32_t len = be32(b + at + 4);
    if(len > (uint32_t)(n - at - 8)) len = n - at - 8;
    text_in(b + at + 8, len, t, G4E_TITLE);
    if(t[0]) snprintf(title, size, "%s", t);
    return true;
}

//--- Writing ----------------------------------------------------------------------------

typedef struct { uint8_t *p; uint32_t n, cap; bool fail; } out_t;
static uint8_t *room(out_t *o, uint32_t n)
{
    if(o->fail) return NULL;
    if(o->n + n > o->cap) {
        uint32_t cap = (o->n + n) * 3 / 2 + 256;
        uint8_t *q = o->n + n > G4E_MAX ? NULL : realloc(o->p, cap);
        if(!q) { o->fail = true; return NULL; }
        o->p = q;
        o->cap = cap;
    }
    o->n += n;
    return o->p + o->n - n;
}
static void bytes(out_t *o, void const *d, uint32_t n) { uint8_t *p = n ? room(o, n) : NULL; if(p) memcpy(p, d, n); }
static void byte(out_t *o, int v) { uint8_t b = (uint8_t)v; bytes(o, &b, 1); }
static void text_out(out_t *o, char const *s)
{
    char u[4];
    for(; *s; s += cudb_char_len(s))
        bytes(o, u, g4_utf8(cudb_char_len(s) == 2 ? (uint8_t)s[0] << 8 | (uint8_t)s[1] : (uint8_t)s[0], u));
}
/* a length of 2 bytes at at: what follows it up to here */
static void len16(out_t *o, uint32_t at)
{
    uint32_t n = o->n - at - 2;
    if(n > 0xFFFF) o->fail = true;
    if(!o->fail) { o->p[at] = (uint8_t)(n >> 8); o->p[at + 1] = (uint8_t)n; }
}
static void expr_out(out_t *o, expr_t const *e)
{
    int n = e ? e->n : 0;
    byte(o, n >> 8 | (e && e->small ? 0x80 : 0));
    byte(o, n);
    for(int i = 0; i < n; i++) {
        item_t const *it = &e->it[i];
        if(it->kind == IT_CHAR && IS_CAT(it->code)) {
            bool value;
            char const *s = cat_token_name(it->code, &value);
            if(!s) s = "";
            byte(o, 0x0F); byte(o, value); byte(o, (int)strlen(s));
            bytes(o, s, (uint32_t)strlen(s));
            continue;
        }
        expr_t const *const sl[4] = { it->a, it->b, it->c, it->d };
        int mask = 0;
        for(int k = 0; k < 4; k++) if(sl[k]) mask |= 1 << k;
        byte(o, it->kind | mask << 4); byte(o, it->code >> 8); byte(o, it->code);
        for(int k = 0; k < 4; k++) if(sl[k]) expr_out(o, sl[k]);
    }
}

static void text_runs_out(out_t *o, expr_t const *e)
{
    for(int i = 0; i < e->n; ) {
        bool text = e->it[i].kind == IT_CHAR;
        int k = i;
        while(k < e->n && (e->it[k].kind == IT_CHAR) == text) k++;
        byte(o, text ? 0 : 1);
        uint32_t at = o->n;
        bytes(o, "\0", 2);
        if(text) for(; i < k; i++) { char u[4]; bytes(o, u, g4_utf8(e->it[i].code, u)); }
        else {
            expr_t *x = m2_copy_range(e, i, k);
            if(!x) o->fail = true;
            expr_out(o, x);
            if(x) m2_free(x);
        }
        len16(o, at);
        i = k;
    }
}

static uint32_t open_chunk(out_t *o, int type, int flags)
{
    byte(o, type); byte(o, flags); byte(o, 0); byte(o, 0);
    bytes(o, "\0\0\0", 4);
    return o->n;
}
static void close_chunk(out_t *o, uint32_t at)
{
    if(!o->fail) put32(o->p + at - 4, o->n - at);
    while((o->n - at) & 3 && !o->fail) byte(o, 0);
}

uint8_t *g4_build(g4page_t const *p, uint32_t *n)
{
    out_t o = { 0 };
    uint8_t h[G4E_HEAD] = { 'G', '4', 'E', 'A', G4E_VERSION, 1, 0, G4E_HEAD };
    bytes(&o, h, sizeof h);
    uint32_t c = open_chunk(&o, G4_TITLE, 0);
    text_out(&o, p->title);
    close_chunk(&o, c);
    for(int i = 0; i < p->n; i++) {
        g4line_t const *l = p->ln[i];
        c = open_chunk(&o, l->kind, l->flags);
        switch(l->kind) {
        case G4_TEXT:
            byte(&o, l->style);
            byte(&o, l->colour);
            text_runs_out(&o, l->e);
            break;
        case G4_CALC:
            for(int part = 0; part < 3; part++) {
                uint32_t at = o.n;
                bytes(&o, "\0", 2);
                if(part == 2) text_out(&o, l->note);
                else if(part == 0 || l->res) expr_out(&o, part ? l->res : l->e);
                len16(&o, at);
            }
            break;
        case G4_PICTURE:
            byte(&o, l->size);
            break;
        case G4_STRIP: {
            byte(&o, l->app);
            uint32_t at = o.n;
            byte(&o, 0);
            text_out(&o, l->title);                     /* (at most 96 bytes) */
            if(!o.fail) o.p[at] = (uint8_t)(o.n - at - 1);
            uint8_t sum[4];
            put32(sum, crc32(l->data, l->len));
            bytes(&o, sum, 4);
            break;
        }
        }
        bytes(&o, l->data, l->len);
        close_chunk(&o, c);
        if(l->memo) { c = open_chunk(&o, G4_MEMO, 0); text_out(&o, l->memo); close_chunk(&o, c); }
    }
    if(o.fail) { free(o.p); return NULL; }
    put32(o.p + 8, o.n - G4E_HEAD);
    put32(o.p + 12, crc32(o.p + G4E_HEAD, o.n - G4E_HEAD));
    put32(o.p + 16, p->saves);
    put32(o.p + 20, (uint32_t)p->cur << 16 | p->n);
    *n = o.n;
    return o.p;
}

/* the file at path is b (read back in parts) */
static bool same(char const *path, uint8_t const *b, uint32_t n)
{
    uint8_t *t = malloc(4096);
    bool ok = t && file_size(path) == (int)n;
    for(uint32_t at = 0; ok && at < n; at += 4096) {
        int k = n - at > 4096 ? 4096 : (int)(n - at);
        ok = file_read_part(path, (int)at, t, k) == k && !memcmp(t, b + at, k);
    }
    free(t);
    return ok;
}

int g4_save(g4page_t *p)
{
    char tmp[G4E_PATH], path[G4E_PATH];
    uint32_t n;
    p->saves++;
    uint8_t *b = g4_build(p, &n);
    if(!b) return G4E_MEMORY;
    if(!strcmp(g4_dir, G4E_DIR)) file_mkdir(G4E_DIR);
    g4_path(tmp, p->name, "G4T");
    g4_path(path, p->name, "G4E");
    int r = 0;
    for(uint32_t at = 0; at < n && r >= 0; at += 32768)
        r = file_write_part_exact(tmp, (int)at, b + at, n - at > 32768 ? 32768 : (int)(n - at), (int)n);
    bool ok = r >= 0 && (cg_files_sandbox || same(tmp, b, n));
    free(b);
    if(!ok) { file_delete(tmp); return G4E_FULL; }
    file_delete(path);
    if(file_rename(tmp, path) < 0 && !cg_files_sandbox) return G4E_FULL;       /* (NAME.G4T is whole: g4_recover) */
    p->dirty = false;
    return G4E_OK;
}

void g4_recover(void)
{
    file_find_t *f = malloc(8 * sizeof *f);
    char all[G4E_PATH];
    snprintf(all, sizeof all, "%s\\*.G4T", g4_dir);
    int n = f ? file_find(all, f, 8) : 0;
    for(int i = 0; i < n; i++) {
        char *dot = strchr(f[i].name, '.'), tmp[G4E_PATH], path[G4E_PATH];
        if(!dot || dot - f[i].name > G4E_NAME || f[i].folder) continue;
        *dot = 0;
        g4_path(tmp, f[i].name, "G4T");
        g4_path(path, f[i].name, "G4E");
        /* the old page is still there: the new one may be cut short. Not there: the new one was whole */
        if(file_size(path) >= 0) file_delete(tmp);
        else file_rename(tmp, path);
    }
    free(f);
}

bool g4_name_new(char const *title, char *name)
{
    char base[G4E_NAME + 1], path[G4E_PATH];
    int k = 0;
    for(char const *s = title; *s && k < G4E_NAME; s += cudb_char_len(s)) {
        char c = *s;
        if(c >= 'a' && c <= 'z') c -= 32;
        if((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) base[k++] = c;
    }
    if(!k) { strcpy(base, "PAGE"); k = 4; }
    base[k] = 0;
    for(int i = 1; i < 1000; i++) {
        char num[8] = "";
        if(i > 1) sprintf(num, "%d", i);
        int keep = G4E_NAME - (int)strlen(num);
        base[k < keep ? k : keep] = 0;
        sprintf(name, "%s%s", base, num);
        g4_path(path, name, "G4E");
        if(file_size(path) < 0) return true;
    }
    return false;
}
