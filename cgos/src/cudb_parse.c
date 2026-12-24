/* CG100+ (V1DB): the readers of docs/cudb.md, with no drawing (cudb.h).
   Every read is checked against its buffer's length: the files come from
   anyone's PC, and sim --cudb-fuzz runs these on broken ones under ASan. */
#include "cudb.h"
#include <stdlib.h>
#include <string.h>

//--- Text ------------------------------------------------------------------------

int cudb_char_len(char const *s)
{
    uint8_t c = (uint8_t)s[0];
    return (c == 0x7f || (c >= 0xe5 && c <= 0xe7)) && s[1] ? 2 : 1;
}

/* a code point -> Casio's character (1 to 3 bytes in out), 0 if the fonts lack it */
static int casio_of(uint32_t u, char *out)
{
    static struct { uint16_t u; uint16_t c; } const map[] = {
        { 0xb0, 0x8c },  { 0xd7, 0xa9 },  { 0xf7, 0xb9 },          /* ° × ÷ */
        { 0x3c0, 0xe64f }, { 0x3b8, 0xe647 },                       /* π θ */
        { 0xb2, 0xe5c2 }, { 0xb3, 0xe5c3 },                         /* ² ³ */
        { 0x2264, 0x10 }, { 0x2265, 0x12 }, { 0x2260, 0x11 }, { 0x2248, 0xe6b1 },   /* ≤ ≥ ≠ ≈ */
        /* V110AUDITUI: what maths notes have (a page on roots showed "?3") */
        { 0x221a, 0x86 }, { 0x222b, 0xe6bb }, { 0x2192, 0xe691 }, { 0x3a3, 0xe551 }, { 0x2211, 0xe551 },   /* √ ∫ → Σ ∑ */
        { 0x394, 0xe543 }, { 0x2206, 0xe543 }, { 0x221e, 0x7f53 },  /* Δ ∆ ∞ */
        { 0x3b1, 0xe640 }, { 0x3b2, 0xe641 }, { 0x3b3, 0xe642 }, { 0x3b4, 0xe643 }, { 0x3b5, 0xe644 }, { 0x3bb, 0xe64a },   /* α β γ δ ε λ */
        { 0x3bc, 0xe64b }, { 0xb5, 0xe64b }, { 0x3c1, 0xe650 }, { 0x3c3, 0xe651 }, { 0x3c6, 0xe655 }, { 0x3c9, 0xe658 },   /* μ µ ρ σ φ ω */
    };
    if(u >= 32 && u < 127) { out[0] = (char)u; return 1; }
    /* V1INST: what Word and Notepad put in ordinary text, as the nearest ASCII (the fonts have none of it) */
    static struct { uint16_t u; char s[4]; } const plain[] = {
        { 0xa0, " " }, { 0x2009, " " }, { 0x202f, " " },                                  /* no-break and thin spaces */
        { 0x2010, "-" }, { 0x2011, "-" }, { 0x2012, "-" }, { 0x2013, "-" }, { 0x2014, "-" }, { 0x2015, "-" },
        { 0x2212, "-" },                                                                  /* dashes, the minus sign */
        { 0x2018, "'" }, { 0x2019, "'" }, { 0x201a, "'" }, { 0x201b, "'" }, { 0x2032, "'" }, /* single quotes, prime */
        { 0x201c, "\"" }, { 0x201d, "\"" }, { 0x201e, "\"" }, { 0x201f, "\"" }, { 0x2033, "\"" },
        { 0xab, "\"" }, { 0xbb, "\"" },                                                    /* double quotes */
        { 0x2026, "..." }, { 0x2022, "*" }, { 0xb7, "*" },                                 /* ellipsis, bullets */
    };
    for(unsigned i = 0; i < sizeof plain / sizeof *plain; i++) if(plain[i].u == u) {
        int k = (int)strlen(plain[i].s);
        memcpy(out, plain[i].s, k);
        return k;
    }
    for(unsigned i = 0; i < sizeof map / sizeof *map; i++) if(map[i].u == u) {
        if(map[i].c > 0xff) { out[0] = (char)(map[i].c >> 8); out[1] = (char)map[i].c; return 2; }
        out[0] = (char)map[i].c;
        return 1;
    }
    /* Latin letters with accents: the letter */
    static char const lat[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    if(u >= 0xc0 && u <= 0xff && lat[u - 0xc0] != '*' && lat[u - 0xc0] != '/') { out[0] = lat[u - 0xc0]; return 1; }
    return 0;
}

/* one UTF-8 character at s (n bytes left): its code point, *len its bytes; -1 if broken (len 1) */
static int32_t utf8(uint8_t const *s, int n, int *len)
{
    *len = 1;
    uint8_t c = s[0];
    if(c < 0x80) return c;
    int k = c >= 0xf0 && c < 0xf5 ? 4 : c >= 0xe0 ? 3 : c >= 0xc2 && c < 0xe0 ? 2 : 0;
    if(c >= 0xf5) k = 0;
    if(!k || k > n) return -1;
    uint32_t u = c & (0x7f >> k);
    for(int i = 1; i < k; i++) {
        if((s[i] & 0xc0) != 0x80) return -1;
        u = u << 6 | (s[i] & 0x3f);
    }
    if((k == 3 && u < 0x800) || (k == 4 && (u < 0x10000 || u > 0x10ffff)) || (u >= 0xd800 && u < 0xe000)) return -1;
    *len = k;
    return (int32_t)u;
}

int cudb_text(char const *s, int n, char *out, int size)
{
    int i = 0, o = 0;
    if(size <= 0) return 0;
    if(n >= 3 && !memcmp(s, "\xef\xbb\xbf", 3)) i = 3;
    while(i < n) {
        int len;
        int32_t u = utf8((uint8_t const *)s + i, n - i, &len);
        char c[4];
        int k;
        if(u == '\t') { if(o + 4 >= size) break; memcpy(out + o, "    ", 4); o += 4; i += len; continue; }
        k = u < 0 ? 0 : casio_of((uint32_t)u, c);
        if(!k) { c[0] = '?'; k = 1; }
        if(o + k >= size) break;
        memcpy(out + o, c, k);
        o += k;
        i += len;
    }
    out[o] = 0;
    return i;
}

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

bool cudb_match(char const *title, char const *what)
{
    if(!what[0]) return true;
    for(char const *t = title; *t; t += cudb_char_len(t)) {
        char const *a = t, *b = what;
        while(*a && *b && low((uint8_t)*a) == low((uint8_t)*b)) a++, b++;
        if(!*b) return true;
    }
    return false;
}

//--- The index ---------------------------------------------------------------------

/* line i of b: [*s, *e) without its line end; returns the start of the next, or n */
static int line_at(char const *b, int n, int at, int *s, int *e)
{
    int i = at;
    while(i < n && b[i] != '\n' && b[i] != '\r') i++;
    *s = at; *e = i;
    if(i < n && b[i] == '\r') i++;
    if(i < n && b[i] == '\n' && (i == *e || b[i - 1] == '\r')) i++;
    return i;
}

static bool name_ok(char const *s, int n, int type)
{
    int dot = -1;
    for(int i = 0; i < n; i++) if(s[i] == '.') { if(dot >= 0) return false; dot = i; }
    if(dot < 1 || dot > 8 || n - dot - 1 < 1 || n - dot - 1 > 3) return false;
    for(int i = 0; i < dot; i++) {
        char c = s[i];
        if(!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    char ext[4] = { 0 };
    for(int i = dot + 1, k = 0; i < n; i++, k++) {
        char c = s[i];
        if(!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
        ext[k] = c;
    }
    switch(type) {
    case CT_NOTE:   return !strcmp(ext, "TXT") || !strcmp(ext, "MD");
    case CT_SHEET:  return !strcmp(ext, "MD");
    case CT_TABLE:  return !strcmp(ext, "CSV");
    case CT_IMAGE:
    case CT_PDF:    return !strcmp(ext, "CUI");
    default:        return true;
    }
}

int cudb_index_parse(char const *b, int n, cudb_entry_t *out, int max)
{
    int s, e, at = 0, count = 0, line = 0;
    if(n > CUDB_INDEX_MAX) n = CUDB_INDEX_MAX;
    if(n >= 3 && !memcmp(b, "\xef\xbb\xbf", 3)) at = 3;
    at = line_at(b, n, at, &s, &e);
    /* "CUDB 1" (spaces after it allowed) */
    if(e - s < 6 || memcmp(b + s, "CUDB ", 5)) return CUDB_NOT_INDEX;
    long v = 0;
    int i = s + 5;
    if(i >= e || b[i] < '0' || b[i] > '9') return CUDB_NOT_INDEX;
    while(i < e && b[i] >= '0' && b[i] <= '9' && v < 100000) v = v * 10 + (b[i++] - '0');
    while(i < e && b[i] == ' ') i++;
    if(i != e) return CUDB_NOT_INDEX;
    if(v > CUDB_VERSION) return CUDB_NEWER;
    if(v < 1) return CUDB_NOT_INDEX;
    while(at < n && count < max && count < CUDB_MAX) {
        line++;
        at = line_at(b, n, at, &s, &e);
        if(e == s || b[s] == '#') continue;
        int t1 = -1, t2 = -1;
        for(int k = s; k < e; k++) if(b[k] == '\t') { if(t1 < 0) t1 = k; else if(t2 < 0) t2 = k; }
        if(t1 < 0 || t2 < 0) continue;
        static char const *const types[5] = { "note", "sheet", "table", "image", "pdf" };
        int type = CT_UNKNOWN;
        for(int k = 0; k < 5; k++)
            if((int)strlen(types[k]) == t1 - s && !memcmp(b + s, types[k], t1 - s)) type = k;
        if(t1 == s) continue;
        int fn = t2 - t1 - 1;
        if(fn < 3 || fn > 12 || !name_ok(b + t1 + 1, fn, type)) continue;
        /* the title: up to the line end (a third TAB is part of it), 1-40 characters */
        int ts = t2 + 1, te = e;
        while(te > ts && (b[te - 1] == ' ' || b[te - 1] == '\t')) te--;
        if(te == ts) continue;
        cudb_entry_t *x = &out[count];
        memset(x, 0, sizeof *x);
        x->type = (uint8_t)type;
        memcpy(x->file, b + t1 + 1, fn);
        /* at most 40 characters, each made as cudb_text makes it */
        int used = 0, chars = 0, tn = te - ts, o = 0;
        if(tn >= 3 && !memcmp(b + ts, "\xef\xbb\xbf", 3)) used = 3;
        while(used < tn && chars < CUDB_TITLE) {
            int len;
            char one[8];
            utf8((uint8_t const *)b + ts + used, tn - used, &len);
            cudb_text(b + ts + used, len, one, sizeof one);
            int k = (int)strlen(one);
            if(o + k >= (int)sizeof x->title) break;
            memcpy(x->title + o, one, k);
            o += k;
            used += len;
            chars++;
        }
        x->title[o] = 0;
        if(!o) continue;
        x->line = line;
        count++;
    }
    return count;
}

int cudb_index_drop(char const *b, int n, int line, char *out)
{
    int at = 0, o = 0, k = 0;
    while(at < n) {
        int s, e, next = line_at(b, n, at, &s, &e);
        if(k != line) { memcpy(out + o, b + at, next - at); o += next - at; }
        k++;
        at = next;
    }
    return o;
}

//--- note / sheet ------------------------------------------------------------------

bool cudb_lines(char const *b, int n, int32_t *start, int max, int *count)
{
    int at = 0, k = 0;
    while(at < n) {
        if(k >= max) { *count = k; return false; }
        start[k++] = at;
        int s, e;
        at = line_at(b, n, at, &s, &e);
    }
    *count = k;
    return true;
}

int cudb_md_kind(char const *s, int n, bool sheet, int *body)
{
    *body = 0;
    int i = 0;
    while(i < n && (s[i] == ' ' || s[i] == '\t')) i++;
    if(i == n) return ML_GAP;
    if(n - i >= 2 && s[i] == '#') {
        int h = 0;
        while(i + h < n && s[i + h] == '#') h++;
        if(h <= 3 && i + h < n && s[i + h] == ' ') { *body = i + h + 1; return h == 1 ? ML_H1 : ML_H2; }
    }
    if(n - i >= 2 && (s[i] == '-' || s[i] == '*' || s[i] == '+') && s[i + 1] == ' ') { *body = i + 2; return ML_BULLET; }
    if(n - i >= 3 && s[i] == '-' && s[i + 1] == '-' && s[i + 2] == '-') {
        int k = i;
        while(k < n && (s[k] == '-' || s[k] == ' ')) k++;
        if(k == n) return ML_RULE;
    }
    if(s[i] >= '0' && s[i] <= '9') {
        int k = i;
        while(k < n && k - i < 4 && s[k] >= '0' && s[k] <= '9') k++;
        if(k + 1 < n && s[k] == '.' && s[k + 1] == ' ') { *body = i; return ML_NUMBER; }
    }
    if(s[i] == '>') { *body = i + 1 < n && s[i + 1] == ' ' ? i + 2 : i + 1; return ML_QUOTE; }
    if(sheet && n - i >= 4 && s[i] == '$' && s[i + 1] == '$') {
        int e = n;
        while(e > i && (s[e - 1] == ' ' || s[e - 1] == '\t')) e--;
        if(e - i >= 4 && s[e - 1] == '$' && s[e - 2] == '$') { *body = i + 2; return ML_MATH; }
    }
    *body = i;
    return ML_TEXT;
}

int cudb_runs(char const *s, int n, bool sheet, cudb_run_t *out, int max)
{
    int k = 0, i = 0, start = 0;
    bool bold = false;
    if(max <= 0) return 0;
#define FLUSH(kind_, a_, b_) do { if((b_) > (a_) && k < max) { out[k].kind = (kind_); out[k].at = (int16_t)(a_); \
        out[k].len = (int16_t)((b_) - (a_)); k++; } } while(0)
    if(n > 32000) n = 32000;
    while(i < n) {
        if(s[i] == '\\' && i + 1 < n && (s[i + 1] == '$' || s[i + 1] == '*')) {
            FLUSH(bold ? RUN_BOLD : RUN_TEXT, start, i);
            start = i + 1;          /* the escaped character starts the next run */
            i += 2;
            continue;
        }
        if(s[i] == '*' && i + 1 < n && s[i + 1] == '*') {
            FLUSH(bold ? RUN_BOLD : RUN_TEXT, start, i);
            bold = !bold;
            i += 2;
            start = i;
            continue;
        }
        if(sheet && s[i] == '$') {
            int j = i + 1;
            while(j < n && s[j] != '$') j++;
            if(j < n && j > i + 1) {
                FLUSH(bold ? RUN_BOLD : RUN_TEXT, start, i);
                FLUSH(RUN_MATH, i + 1, j);
                i = j + 1;
                start = i;
                continue;
            }
        }
        i++;
    }
    FLUSH(bold ? RUN_BOLD : RUN_TEXT, start, n);
#undef FLUSH
    return k;
}

//--- table -------------------------------------------------------------------------

/* the end of the field starting at i (the separator, line end or n); quoted fields
   end at their closing quote (a line end inside quotes ends the field there) */
static int field_end(char const *b, int n, int i, char sep, bool *quoted)
{
    *quoted = i < n && b[i] == '"';
    if(*quoted) {
        i++;
        while(i < n && b[i] != '\n' && b[i] != '\r') {
            if(b[i] == '"') {
                if(i + 1 < n && b[i + 1] == '"') { i += 2; continue; }
                i++;
                break;
            }
            i++;
        }
    }
    while(i < n && b[i] != sep && b[i] != '\n' && b[i] != '\r') i++;
    return i;
}

bool cudb_csv_scan(char const *b, int n, cudb_csv_t *t)
{
    memset(t, 0, sizeof *t);
    if(n > CUDB_CSV_MAX) { n = CUDB_CSV_MAX; t->cut = true; }
    int at = 0;
    if(n >= 3 && !memcmp(b, "\xef\xbb\xbf", 3)) at = 3;
    /* the separator: ',' unless the first line has ';' and no ',' (V110FILES: or only commas
       between digits, a decimal comma: Casio's CSV Format Semi-Colon with Decimal Separator Comma
       writes "1;2,5") */
    int s, e;
    line_at(b, n, at, &s, &e);
    bool comma = false, semi = memchr(b + s, ';', e - s) != NULL;
    for(int i = s; i < e; i++)
        if(b[i] == ',' && !(i > s && i + 1 < e && b[i - 1] >= '0' && b[i - 1] <= '9' && b[i + 1] >= '0' && b[i + 1] <= '9'))
            comma = true;
    t->sep = !comma && semi ? ';' : ',';
    t->dcomma = t->sep == ';';
    t->row = malloc(sizeof *t->row * (CUDB_ROWS + 1));
    if(!t->row) return false;
    while(at < n) {
        int next = line_at(b, n, at, &s, &e);
        if(e == s) { at = next; continue; }               /* blank lines: none */
        if(t->rows > CUDB_ROWS) { t->cut = true; break; }
        if(t->rows == 0) {                                  /* the headings set the columns */
            int c = 0, i = s;
            bool q;
            while(1) {
                i = field_end(b, e, i, t->sep, &q);
                c++;
                if(i >= e) break;
                i++;
            }
            if(c > CUDB_COLS) { c = CUDB_COLS; t->cut = true; }
            t->cols = c;
        }
        t->row[t->rows++] = s;
        at = next;
    }
    if(!t->rows) { cudb_csv_free(t); return false; }
    /* V110FILES: headings unless every cell of the first row is a number (a file Casio's Save As
       wrote has none: its first row is data) */
    t->head = true;
    if(t->rows > 1 || t->cols) {
        bool nums = false;
        for(int c = 0; c < t->cols; c++) {
            char cell[48];
            double v;
            cudb_csv_cell(b, n, t, 0, c, cell, sizeof cell);
            if(!cell[0]) continue;
            if(!cudb_cell_number(t, cell, &v)) { nums = false; break; }
            nums = true;
        }
        if(nums) t->head = false;
    }
    return true;
}

void cudb_csv_free(cudb_csv_t *t)
{
    free(t->row);
    t->row = NULL;
}

int cudb_csv_cell(char const *b, int n, cudb_csv_t const *t, int r, int c, char *out, int size)
{
    out[0] = 0;
    if(size <= 1 || r < 0 || r >= t->rows || c < 0 || c >= t->cols) return 0;
    if(n > CUDB_CSV_MAX) n = CUDB_CSV_MAX;
    int i = t->row[r], s, e;
    line_at(b, n, i, &s, &e);
    bool q;
    for(int k = 0; k < c; k++) {
        i = field_end(b, e, i, t->sep, &q);
        if(i >= e) return 0;                /* a short row: empty */
        i++;
    }
    int end = field_end(b, e, i, t->sep, &q), o = 0;
    if(q) {
        i++;
        while(i < end && o < size - 1) {
            if(b[i] == '"') {
                if(i + 1 < end && b[i + 1] == '"') { out[o++] = '"'; i += 2; continue; }
                break;
            }
            out[o++] = b[i++];
        }
    }
    else while(i < end && o < size - 1) out[o++] = b[i++];
    /* spaces round a field are not part of it */
    while(o > 0 && out[o - 1] == ' ') o--;
    int lead = 0;
    while(lead < o && out[lead] == ' ') lead++;
    if(lead) { memmove(out, out + lead, o - lead); o -= lead; }
    out[o] = 0;
    return o;
}

bool cudb_number(char const *s, double *v)
{
    /* [-+] digits [. digits] [e [-+] digits], at least one digit */
    int i = 0, d = 0;
    double x = 0, f = 0.1;
    bool neg = false;
    if(s[i] == '-' || s[i] == '+') neg = s[i++] == '-';
    while(s[i] >= '0' && s[i] <= '9') { x = x * 10 + (s[i++] - '0'); d++; }
    if(s[i] == '.') {
        i++;
        while(s[i] >= '0' && s[i] <= '9') { x += (s[i++] - '0') * f; f /= 10; d++; }
    }
    if(!d) return false;
    if(s[i] == 'e' || s[i] == 'E') {
        i++;
        bool en = false;
        int ex = 0, ed = 0;
        if(s[i] == '-' || s[i] == '+') en = s[i++] == '-';
        while(s[i] >= '0' && s[i] <= '9') { if(ex < 400) ex = ex * 10 + (s[i] - '0'); i++; ed++; }
        if(!ed || ex > 99) return false;
        while(ex--) x = en ? x / 10 : x * 10;
    }
    if(s[i]) return false;
    *v = neg ? -x : x;
    return true;
}

bool cudb_cell_number(cudb_csv_t const *t, char const *s, double *v)
{
    if(!t->dcomma || !strchr(s, ',')) return cudb_number(s, v);
    char tmp[64];
    int i = 0;
    for(; s[i] && i < 63; i++) tmp[i] = s[i] == ',' ? '.' : s[i];
    tmp[i] = 0;
    return cudb_number(tmp, v);
}

//--- pictures ----------------------------------------------------------------------

static uint32_t be32(uint8_t const *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int be16(uint8_t const *p) { return p[0] << 8 | p[1]; }

static void say(char *err, int esize, char const *s)
{
    if(esize <= 0) return;
    int n = (int)strlen(s);
    if(n > esize - 1) n = esize - 1;
    memcpy(err, s, n);
    err[n] = 0;
}

int cudb_cui_pages(uint8_t const *h, int n, uint32_t filesize, char *err, int esize)
{
    if(n < 8 || memcmp(h, "CUIM", 4)) { say(err, esize, "not a picture file"); return -1; }
    if(h[4] != 1) { say(err, esize, h[4] > 1 ? "needs a newer CG100+" : "bad version"); return -1; }
    if(filesize > CUDB_FILE_MAX) { say(err, esize, "file over 16 MB"); return -1; }
    int pages = be16(h + 6);
    if(pages < 1 || pages > CUDB_PAGES) { say(err, esize, "bad page count"); return -1; }
    if(8 + 4u * pages > filesize) { say(err, esize, "page table cut short"); return -1; }
    return pages;
}

bool cudb_page_head(uint8_t const *b, uint32_t room, cudb_page_t *p, char *err, int esize)
{
    memset(p, 0, sizeof *p);
    if(room < 8) { say(err, esize, "page outside the file"); return false; }
    p->w = be16(b);
    p->h = be16(b + 2);
    p->len = be32(b + 4);
    if(p->w < 1 || p->w > CUDB_PAGE_W || p->h < 1 || p->h > CUDB_PAGE_H) { say(err, esize, "bad page size"); return false; }
    if(p->len > CUDB_PAGE_MAX) { say(err, esize, "page over 1 MB"); return false; }
    if((uint64_t)8 + 4u * (uint32_t)p->h + p->len > room) { say(err, esize, "page cut short"); return false; }
    return true;
}

bool cudb_page_check(cudb_page_t const *p, char *err, int esize)
{
    for(int y = 0; y < p->h; y++) {
        if(be32(p->data + 4 * y) >= p->len && p->len) {
            char m[48] = "row ", *q = m + 4;
            int v = y, d = 1;
            while(v / d >= 10) d *= 10;
            for(; d; d /= 10) *q++ = (char)('0' + v / d % 10);
            memcpy(q, " outside the data", 18);
            say(err, esize, m);
            return false;
        }
    }
    return true;
}

void cudb_row(cudb_page_t const *p, int y, int x0, int w, uint16_t *out)
{
    int i;
    for(i = 0; i < w; i++) out[i] = 0xffff;
    if(p->raw) {                        /* V101FILES: a decoded picture file */
        if(y < 0 || y >= p->h || x0 < 0) return;
        for(i = 0; i < w && x0 + i < p->w; i++) out[i] = p->raw[(uint32_t)y * p->w + x0 + i];
        return;
    }
    if(y < 0 || y >= p->h || !p->len) return;
    uint8_t const *d = p->data + 4 * (uint32_t)p->h;
    uint32_t at = be32(p->data + 4 * y), n = p->len;
    int x = 0, xe = x0 + w;
    if(xe > p->w) xe = p->w;
    while(at < n && x < xe) {
        int h = d[at++];
        if(h < 128) {
            int k = h + 1;
            for(int j = 0; j < k && x < xe; j++, x++) {
                if(at + 2 > n) return;
                if(x >= x0) out[x - x0] = (uint16_t)be16(d + at);
                at += 2;
            }
        }
        else {
            if(at + 2 > n) return;
            uint16_t c = (uint16_t)be16(d + at);
            at += 2;
            int k = h - 127;
            if(x + k <= x0) { x += k; continue; }
            for(int j = 0; j < k && x < xe; j++, x++) if(x >= x0) out[x - x0] = c;
        }
    }
}

//--- V101FILES: files found in a folder --------------------------------------------

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* the extension (after the last dot, not the first character), lower case, in e */
static void ext_of(char const *name, char *e, int size)
{
    char const *dot = NULL;
    for(char const *s = name + 1; *s; s++) if(*s == '.') dot = s;
    int k = 0;
    if(dot) for(char const *s = dot + 1; *s && k < size - 1; s++) e[k++] = (char)lower((uint8_t)*s);
    e[k] = 0;
}

static bool same(char const *a, char const *b)
{
    while(*a && *b && lower((uint8_t)*a) == lower((uint8_t)*b)) a++, b++;
    return !*a && !*b;
}

int cudb_kind_of(char const *name, bool myfiles, int *raw)
{
    *raw = RAW_NONE;
    if(!name[0] || name[0] == '.' || same(name, "Thumbs.db") || same(name, "desktop.ini")) return -1;
    static struct { char const *ext; uint8_t type, raw; } const kinds[] = {
        { "txt", CT_NOTE, RAW_NONE }, { "md", CT_SHEET, RAW_NONE }, { "csv", CT_TABLE, RAW_NONE },
        { "cui", CT_IMAGE, RAW_NONE }, { "png", CT_IMAGE, RAW_PIC }, { "jpg", CT_IMAGE, RAW_PIC },
        { "jpeg", CT_IMAGE, RAW_PIC }, { "jpe", CT_IMAGE, RAW_PIC }, { "bmp", CT_IMAGE, RAW_PIC },
        { "pdf", CT_PDF, RAW_PDF },
        /* pictures it cannot read: listed, and opening says to convert them */
        { "heic", CT_IMAGE, RAW_PIC }, { "heif", CT_IMAGE, RAW_PIC }, { "webp", CT_IMAGE, RAW_PIC },
        { "gif", CT_IMAGE, RAW_PIC }, { "tif", CT_IMAGE, RAW_PIC }, { "tiff", CT_IMAGE, RAW_PIC },
    };
    char e[8];
    ext_of(name, e, sizeof e);
    for(unsigned i = 0; i < sizeof kinds / sizeof *kinds; i++)
        if(!strcmp(e, kinds[i].ext)) { *raw = kinds[i].raw; return kinds[i].type; }
    if(!myfiles) return -1;
    *raw = RAW_OTHER;
    return CT_FILE;
}

void cudb_title_of(char const *name, char *out, int size)
{
    /* Latin-1 -> UTF-8, without the extension, then as cudb_text draws UTF-8 */
    char u[2 * CUDB_NAME + 2];
    int n = (int)strlen(name), k = 0;
    char const *dot = NULL;
    for(char const *s = name + 1; *s; s++) if(*s == '.') dot = s;
    if(dot) n = (int)(dot - name);
    for(int i = 0; i < n && k < (int)sizeof u - 3; i++) {
        uint8_t c = (uint8_t)name[i];
        if(c < 0x80) u[k++] = (char)c;
        else { u[k++] = (char)(0xc0 | c >> 6); u[k++] = (char)(0x80 | (c & 0x3f)); }
    }
    u[k] = 0;
    char t[2 * CUDB_NAME + 2];
    cudb_text(u, k, t, sizeof t);
    /* at most CUDB_TITLE characters */
    int i = 0, chars = 0;
    while(t[i] && chars < CUDB_TITLE && i + cudb_char_len(t + i) < size) { i += cudb_char_len(t + i); chars++; }
    memcpy(out, t, i);
    out[i] = 0;
}

int cudb_natcmp(char const *a, char const *b)
{
    while(*a && *b) {
        uint8_t ca = (uint8_t)*a, cb = (uint8_t)*b;
        if(ca >= '0' && ca <= '9' && cb >= '0' && cb <= '9') {
            while(*a == '0') a++;
            while(*b == '0') b++;
            int la = 0, lb = 0;
            while(a[la] >= '0' && a[la] <= '9') la++;
            while(b[lb] >= '0' && b[lb] <= '9') lb++;
            if(la != lb) return la - lb;
            int c = strncmp(a, b, la);
            if(c) return c;
            a += la;
            b += lb;
            continue;
        }
        int d = lower(ca) - lower(cb);
        if(d) return d;
        a++;
        b++;
    }
    return (uint8_t)*a - (uint8_t)*b;
}
