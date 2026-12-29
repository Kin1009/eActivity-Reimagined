/* CGOS: CG100+'s own words in the other languages (V200LANGTEXT). lang.c asks here for what the OS has no words for.

   A language is a file of its own beside CGOS.g3a (CGLANGFR.CGP ...), made from lang/fr.tsv by tools/langpack.py, which says
   how it is laid out. It is read whole when its language is chosen, packed as it is, and needs nothing in English:

   - a text is found by its hash (32 bits); its translation lies in a block of 4 KB, unpacked when it is first wanted;
   - a text with numbers or names in it is a pattern: %d takes a number, %s anything, matched against what is drawn. The
     translation has them in the same order, or by number (%1, %2). A name put in is translated itself if it is a text of
     ours; %r in the translation: never (a file's name);
   - ":", "=", "." and the like at the end, and a list's mark at the start, need no entry of their own.

   No file: these texts stay in English, and choosing the language says so (sysapp.c). */
#include "lang.h"
#include "unlz.h"
#include "os.h"
#include "subject.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { AT = 128, HEAD = 64, BLOCK = 4096, KEPT = 8, LONGEST = 40, OUT = 640, HOLES = 8 };
static uint8_t *pack;                   /* the file */
static uint32_t const *xhash, *xloc, *phash, *ploc, *pmask, *blk;
static int nx, np, nmid, nblk;
static uint32_t lens[4];                /* which lengths the patterns' beginnings have, and their ends */
static struct { uint8_t *t; int no; uint32_t used; } kept[KEPT];
static uint32_t turn;

static uint32_t be(void const *p) { uint8_t const *b = p; return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }

#ifdef M2_HOST
static uint8_t *load(char const *name, int *n)
{
    char path[512], *dir = getenv("SIM_LANGDIR");
    extern char const *sim_own_dir(void);
    snprintf(path, sizeof path, "%s/%s", dir ? dir : sim_own_dir(), name);
    FILE *f = fopen(path, "rb");
    if(!f) return NULL;
    fseek(f, 0, SEEK_END);
    *n = (int)ftell(f);
    rewind(f);
    uint8_t *b = malloc((size_t)*n + 8);
    if(b && fread(b, 1, (size_t)*n, f) != (size_t)*n) *n = 0;
    fclose(f);
    return b;
}
#else
#include "cg.h"
#include "parts.h"
static uint8_t *load(char const *name, int *n)
{
    uint8_t h[12] __attribute__((aligned(4)));
    name = part_path(name, "CGLANG_1");
    if(file_read_part(name, 0, h, sizeof h) != (int)sizeof h || memcmp(h, "CGPARTS\1", 8)) return NULL;
    *n = (int)be(h + 8);
    if(*n < AT + HEAD || *n > 1 << 20) return NULL;
    uint8_t *b = malloc((size_t)*n + 8);
    if(b && file_read_part(name, 0, b, *n) != *n) *n = 0;
    return b;
}
#endif

static uint32_t sum(uint8_t const *p, int n)
{
    uint32_t s = 0x43472B;
    for(; n >= 4; n -= 4, p += 4) s = (s << 1 | s >> 31) + be(p);
    return s;
}

static void drop(void)
{
    free(pack);
    pack = NULL;
    for(int i = 0; i < KEPT; i++) { free(kept[i].t); kept[i].t = NULL; }
}

static char const *const names[LANG_COUNT] = { NULL, ".CGLANGFR.CGP", ".CGLANGES.CGP", ".CGLANGPT.CGP", ".CGLANGIT.CGP", ".CGLANGNL.CGP",
    ".CGLANGVI.CGP" };
bool lang_own_load(int l)
{
    int n = 0;
    drop();
    if(l <= LANG_EN || l >= LANG_COUNT) return true;
    uint8_t *b = load(names[l], &n);
    if(!b) return false;
    uint8_t const *d = b + AT;          /* (the part file's own header and its table's one row before it: docs/PARTS-FORMAT.md) */
    if(n < AT + HEAD || memcmp(b, "CGPARTS\1", 8) || memcmp(b + 16, "CGLANG_1", 8) || (int)be(b + 8) != n || (int)be(d + 4) != l
       || sum(d + 4, n - AT - 4) != be(d)) { free(b); return false; }
    pack = b;
    nx = (int)be(d + 8); np = (int)be(d + 12); nmid = (int)be(d + 16); nblk = (int)be(d + 20);
    for(int i = 0; i < 4; i++) lens[i] = be(d + 24 + 4 * i);
    xhash = (uint32_t const *)(void const *)(d + HEAD);
    xloc = xhash + nx; phash = xloc + nx; ploc = phash + np; pmask = ploc + np; blk = pmask + 2 * np;
    return true;
}
bool lang_own_there(void) { return pack != NULL; }

/* the text at a place: (block, byte in it) */
static char const *text_at(uint32_t loc)
{
    int no = (int)(loc >> 13), best = 0;
    for(int i = 0; i < KEPT; i++) {
        if(kept[i].t && kept[i].no == no) { kept[i].used = ++turn; return (char const *)kept[i].t + (loc & 8191); }
        if(kept[best].t && (!kept[i].t || kept[i].used < kept[best].used)) best = i;
    }
    if(!kept[best].t && !(kept[best].t = malloc(BLOCK + 16))) return NULL;
    uint32_t a = be(blk + no), z = be(blk + no + 1);
    unlz(kept[best].t, pack + a, (int)(z - a));
    kept[best].no = no;
    kept[best].used = ++turn;
    return (char const *)kept[best].t + (loc & 8191);
}

static uint32_t step(uint32_t h, char c) { return (h ^ (uint8_t)c) * 16777619u; }
#define SEED 2166136261u

/* the first of h among n hashes in order, -1: none */
static int find(uint32_t const *t, int n, uint32_t h)
{
    int lo = 0, hi = n;
    while(lo < hi) { int m = (lo + hi) / 2; if(be(t + m) < h) lo = m + 1; else hi = m; }
    return lo < n && be(t + lo) == h ? lo : -1;
}

static char *out(void)
{
    static char *o;
    static int at;
    if(!o && !(o = malloc(16 * OUT))) return NULL;
    return o + OUT * (at = (at + 1) & 15);
}

/* s, n bytes, as it is or without the signs at its end; into o. The length, -1: no such text */
static int whole(char const *s, int n, char *o, int size)
{
    uint32_t h = SEED, end[7];
    int tail = 0;
    /* (its last six lengths in one go) */
    while(tail < 6 && n - tail > 2 && strchr(" :.,=", s[n - tail - 1])) tail++;
    for(int i = 0; i < n; i++) {
        if(n - i <= tail) end[n - i] = h;
        h = step(h, s[i]);
    }
    end[0] = h;
    for(int t = 0; t <= tail; t++) {
        int i = find(xhash, nx, end[t]);
        char const *r = i < 0 ? NULL : text_at(be(xloc + i));
        if(!r) continue;
        int k = 0;
        for(; *r && k < size - 8; r++) o[k++] = *r;
        if(t && s[n - t] == ':' && lang_cur == LANG_FR) o[k++] = ' ';
        for(int j = n - t + (t && k && o[k - 1] == '.' && s[n - t] == '.'); j < n; j++) o[k++] = s[j];       /* (an abbreviation's full stop is the sentence's too) */
        o[k] = 0;
        return k;
    }
    return -1;
}

/* lang/words.tsv, a text for each first letter: "derivada=derivative differentiate|...". The word itself, or else one it begins,
   its plural (two letters more) or its other gender */
int lang_search(char const *w, char (*to)[32], int most)
{
    int n = (int)strlen(w), got = 0;
    if(!pack || n < 3) return 0;
    int at = find(xhash, nx, step(step(SEED, '\x1e'), w[0]));
    char const *t = at < 0 ? NULL : text_at(be(xloc + at));
    for(int pass = 0; t && pass < 2 && !got; pass++) for(char const *p = t; *p; ) {
        char const *eq = strchr(p, '='), *end = eq ? eq : p + strlen(p);
        while(*end && *end != '|') end++;
        int m = eq ? (int)(eq - p) : 0, k = 0;
        while(k < m && k < n && p[k] == w[k]) k++;
        bool hit = !pass ? k == m && k == n : (k == n && n >= 4) || (k == m && m >= 4 && n - m <= 2) || (m == n && n >= 5 && k == n - 1);
        for(char const *e = eq + 1; hit && e < end && got < most; ) {
            int l = 0;
            while(e + l < end && e[l] != ' ') l++;
            char one[32];
            if(l > 31) break;
            memcpy(one, e, (size_t)l); one[l] = 0;
            bool had = !strcmp(one, w);
            for(int i = 0; i < got; i++) had |= !strcmp(one, to[i]);
            if(!had) strcpy(to[got++], one);
            e += l + (e + l < end);
        }
        p = *end ? end + 1 : end;
    }
    return got;
}

/* s against pattern p; the pieces' places in at. true: it matches */
static bool match(char const *p, char const *s, char const *end, char const **at, int *len, int n)
{
    while(*p) {
        if(p[0] == '%' && (p[1] == 'd' || p[1] == 's')) {
            bool num = p[1] == 'd';
            p += 2;
            if(n == HOLES) return false;
            at[n] = s;
            if(num) {
                int l = *s == '-';
                while(s[l] >= '0' && s[l] <= '9') l++;
                if(l == (*s == '-')) return false;
                len[n++] = l;
                s += l;
                continue;
            }
            /* (never over a line's end: "The values don't agree\nHarmonic would be 1.33" is two texts, not one with a long name) */
            if(!*p) { len[n] = (int)(end - s); return end > s && !memchr(s, '\n', (size_t)(end - s)); }
            for(char const *e = s; e < end && *e != '\n'; e++) {         /* (the shortest first, on whole characters) */
                if((*e == '\xe5' || *e == '\xe6' || *e == '\xe7' || *e == '\xe9' || *e == '\x7f') && e + 1 < end) e++;
                len[n] = (int)(e + 1 - s);
                if((e[1] == *p || *p == '%') && match(p, e + 1, end, at, len, n + 1)) return true;
            }
            return false;
        }
        if(*p++ != *s++) return false;
    }
    return s == end;
}

/* a pattern that is nearly all holes ("%s and %s") says little: it may not leave a name of words in English */
static bool thin(char const *p)
{
    int k = 0;
    for(; *p; p++) {
        if(p[0] == '%' && (p[1] == 'd' || p[1] == 's')) { p++; continue; }
        if((*p | 32) >= 'a' && (*p | 32) <= 'z') k++;
    }
    return k < 7;
}

static bool wordy(char const *s, int n)
{
    int k = 0;
    for(int i = 0; i < n; i++) if((s[i] | 32) >= 'a' && (s[i] | 32) <= 'z') { if(++k == 3) return true; } else k = 0;
    return false;
}

/* more than a name: four small letters in a row */
static bool small(char const *s)
{
    int k = 0;
    for(; *s; s++) if(*s >= 'a' && *s <= 'z') { if(++k == 4) return true; } else k = 0;
    return false;
}

static bool inner;              /* in a hole: its own holes go in as they are */
static char const *pattern(char const *s, int n), *joined(char const *s, int lang);
/* Two letters that stand side by side are one of 64 bits: a pattern with a pair that s has not is not unpacked. Without it
   each text that is in no table cost a hundred blocks, a tenth of a second and more on the calculator */
static uint32_t pairs[2];
static void pairs_of(char const *s, int n)
{
    pairs[0] = pairs[1] = 0;
    for(int i = 0; i + 1 < n; i++) {
        int b = ((uint8_t)s[i] * 31 + (uint8_t)s[i + 1]) & 63;
        pairs[b >> 5] |= 1u << (b & 31);
    }
}
static bool may(int i) { return !(be(pmask + 2 * i) & ~pairs[0]) && !(be(pmask + 2 * i + 1) & ~pairs[1]); }
static char const *fill(int i, char const *s, int n)
{
    char const *p = text_at(be(ploc + i)), *at[HOLES + 1];
    int len[HOLES + 1] = { 0 };
    if(!p || !match(p, s, s + n, at, len, 0)) return NULL;
    char *o = out();
    if(!o) return NULL;
    int k = 0, next = 0;
    bool strict = thin(p);
    for(char const *t = p + strlen(p) + 1; *t && k < OUT - 2; t++) {
        bool hole = *t == '%' && (t[1] == 'd' || t[1] == 's' || t[1] == 'r' || (t[1] >= '1' && t[1] <= '8'));
        if(!hole) { o[k++] = *t; continue; }
        int h = t[1] >= '1' && t[1] <= '8' ? t[1] - '1' : next++;
        bool raw = *++t == 'r';
        if(!raw && wordy(at[h], len[h]) && len[h] < 90) {
            char w[96];
            memcpy(w, at[h], (size_t)len[h]);
            w[len[h]] = 0;
            char const *os = lang_os_word(w);
            int m = os ? (int)strlen(os) : -1;
            if(os && m < OUT - 2 - k) { memcpy(o + k, os, (size_t)m); k += m; continue; }
            /* (whole() asks for other blocks: t's own may go) */
            uint32_t back = (uint32_t)(t - p);
            char big[OUT];
            m = whole(w, len[h], big, OUT);
            if(m < 0 && !inner) {       /* ("the median ___ is less than 5" in "... to suggest that %s") */
                inner = true;
                char const *in = pattern(w, len[h]);
                if(!in) in = joined(w, lang_cur);
                inner = false;
                if(in) { snprintf(big, OUT, "%s", in); m = (int)strlen(big); }
            }
            if(!(p = text_at(be(ploc + i)))) return NULL;
            t = p + back;
            if(m >= 0) { for(int j = 0; j < m && k < OUT - 2; j++) o[k++] = big[j]; continue; }
            if(strict && small(w)) return NULL;
        }
        for(int j = 0; j < len[h] && k < OUT - 2; j++) o[k++] = at[h][j];
    }
    o[k] = 0;
    return o;
}

/* the patterns: first those whose beginning s has, the longest beginning first; then those known by their end */
static char const *pattern(char const *s, int n)
{
    uint32_t h[LONGEST + 1];
    int m = n < LONGEST ? n : LONGEST;
    pairs_of(s, n);
    for(int back = 0; back < 2; back++) {
        h[0] = back ? 0x9E3779B9u : SEED;
        for(int i = 0; i < m; i++) h[i + 1] = step(h[i], back ? s[n - 1 - i] : s[i]);
        for(int l = m; l >= 3; l--) {
            if(!(lens[2 * back + (l >> 5)] >> (l & 31) & 1)) continue;
            for(int i = find(phash, np - nmid, h[l]); i >= 0 && i < np - nmid && be(phash + i) == h[l]; i++) {
                char const *t = may(i) ? fill(i, s, n) : NULL;
                if(t) return t;
                pairs_of(s, n);         /* (fill() asks for a hole's words, which have their own) */
            }
        }
    }
    for(int i = np - nmid; i < np; i++) if(may(i)) { char const *t = fill(i, s, n); if(t) return t; pairs_of(s, n); }
    return NULL;
}

/* A screen asks for the same texts at every drawing: what was found is kept (NULL: nothing was), a text a hash */
enum { ASKED = 256 };
static struct { uint32_t h, n; char *t; } *asked;       /* n: its length (and a hash alone can look like a pointer to tests/latetest.py) */
static char const *keep(uint32_t h, int n, char const *t)
{
    if(!asked) return t;
    free(asked[h & (ASKED - 1)].t);
    char *c = t ? malloc(strlen(t) + 1) : NULL;
    asked[h & (ASKED - 1)].h = t && !c ? 0 : h;
    asked[h & (ASKED - 1)].n = (uint32_t)n;
    if(c) strcpy(c, t);
    asked[h & (ASKED - 1)].t = c;
    return t;
}

/* What stands before a text of ours and is not part of it: "(a) ", "2. ", "1: ", a list's mark */
static int before(char const *s)
{
    int i = 0;
    while(s[i] == ' ' || s[i] == '#' || s[i] == '!' || s[i] == '-') i++;
    if(i) return i;
    if(s[0] == '(' && s[1] >= 'a' && s[1] <= 'z' && s[2] == ')' && s[3] == ' ') return 4;
    while(s[i] >= '0' && s[i] <= '9') i++;
    if(i && i < 3 && (s[i] == '.' || s[i] == ':')) return s[i + 1] == ' ' ? i + 2 : s[i] == ':' ? i + 1 : 0;
    return 0;
}

/* "Speed=4.2 m/s", "Greatest value at x = ...: ...": the name before the first "=" or ":" is a text of ours, what follows is
   one too or stays as it is */
static char const *labelled(char const *en, int n, int lang)
{
    for(int i = 0; i < 2; i++) {
        char const *e = strchr(en, i ? ':' : '=');
        int l = e ? (int)(e - en) : 0;
        if(l < 3 || l > 90 || e[1] == 0 || (i && e[1] != ' ')) continue;
        char w[96];
        memcpy(w, en, (size_t)l);
        w[l] = 0;
        int k = l;
        while(k && w[k - 1] == ' ') w[--k] = 0;
        if(!wordy(w, k)) continue;
        char const *t = lang_os_word(w), *r = e + 1;
        if(!t) t = lang_own(w, lang);
        if(!t && lang_joins(r)) t = w;          /* ("Solutions" is French as well; the "or" after it is not) */
        if(!t) continue;
        char *o = out();
        if(!o) return NULL;
        snprintf(o, OUT, "%s", t);
        int at = (int)strlen(o);
        if(at + n - k + 2 >= OUT) return NULL;
        if(i && lang_cur == LANG_FR && l == k) o[at++] = ' ';
        while(k <= l) o[at++] = en[k++];
        while(*r == ' ') o[at++] = *r++;
        char const *s = *r && small(r) ? lang_os_word(r) : NULL;
        if(!s && *r && (small(r) || lang_joins(r))) s = lang_own(r, lang);
        if(!s) {                /* the rest is a sentence that has no translation: not half of the text then */
            int words = 0, w4 = 0;
            for(char const *p = r; ; p++) {
                if(*p >= 'a' && *p <= 'z') { w4++; continue; }
                words += w4 >= 4;
                w4 = 0;
                if(!*p) break;
            }
            if(words >= (lang == LANG_VI ? 1 : 3)) return NULL;
        }
        snprintf(o + at, (size_t)(OUT - at), "%s", s ? s : r);
        return o;
    }
    return NULL;
}

/* Maths with small words between its parts ("x = 2 or x = 5", "At t=0: x = 4", ", so B = -1"): there are as many of these
   as there are answers, so the words are translated one by one, when there is no other word in the text */
static char const *const joins[][LANG_COUNT] = {        /* (accents and the like as Casio codes them) */
    { "or", "ou", "o", "ou", "o", "of", "ho\xe9\x8e" "c" }, { "and", "et", "y", "e", "e", "en", "v\xe6\x01" },
    { "so", "donc", "as\xe6\x0e que", "logo", "quindi", "dus", "n\xe6\x0bn" }, { "So", "Donc", "As\xe6\x0e que", "Logo", "Quindi", "Dus", "N\xe6\x0bn" },
    { "at", "en", "en", "em", "in", "bij", "t\xe9\x82i" }, { "At", "En", "En", "Em", "In", "Bij", "T\xe9\x82i" },
    { "as", "quand", "cuando", "quando", "quando", "als", "khi" }, { "As", "Quand", "Cuando", "Quando", "Quando", "Als", "Khi" },
    { "to", "\xe6\x01", "a", "a", "a", "tot", "\xe9\xe6\xe9\xa2n" }, { "To", "\xe5\x01", "Hasta", "At\xe6\x0a", "A", "Tot", "\xe5\x11\xe9\xa2n" },
    { "in", "dans", "en", "em", "in", "in", "trong" }, { "is", "est", "es", "\xe6\x0a", "\xe6\x09", "is", "l\xe6\x01" },
    { "if", "si", "si", "se", "se", "als", "n\xe9\xa2u" }, { "for", "pour", "para", "para", "per", "voor", "v\xe9\xc2i" }, { "For", "Pour", "Para", "Para", "Per", "Voor", "V\xe9\xc2i" },
    { "On", "Pour", "Para", "Para", "Per", "Voor", "Tr\xe6\x0bn" }, { "of", "de", "de", "de", "di", "van", "c\xe9\xca" "a" },
    { "by", "par", "por", "por", "per", "door", "b\xe9\xc4i" }, { "By", "Par", "Por", "Por", "Per", "Door", "B\xe9\xc4i" },
    { "from", "de", "de", "de", "da", "van", "t\xe9\xd2" }, { "with", "avec", "con", "com", "con", "met", "v\xe9\xc2i" }, { "but", "mais", "pero", "mas", "ma", "maar", "nh\xe9\xd0ng" },
    { "then", "alors", "entonces", "ent\xe6\x04o", "allora", "dan", "th\xe6\x0d" }, { "e.g.", "par ex.", "p. ej.", "p. ex.", "es.", "bijv.", "VD" },
};
static bool letter(char c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
/* the join that s begins with (after prev), -1: none; *l: the letters there */
static int join_at(char const *s, char prev, int *l)
{
    int n = 0;
    while(letter(s[n])) n++;
    if(!strncmp(s, "e.g.", 4)) n = 4;
    *l = n;
    if(n < 2 || n > 4 || (prev && !strchr(" ,:;(", prev)) || (s[n] && (uint8_t)s[n] < 0x80 && !strchr(" ,:;)=", s[n]))) return -1;
    for(int i = 0; i < (int)(sizeof joins / sizeof *joins); i++) if((int)strlen(joins[i][0]) == n && !memcmp(joins[i][0], s, (size_t)n)) return i;
    return -1;
}
static bool maths_name(char const *s, int n)
{
    static char const known[] = " sin cos tan sec cot csc cosec log exp sinh cosh tanh sech coth cosech arcsin arccos arctan arsinh arcosh artanh var cov geo max min det mod cis lim deg rad ";
    char w[10] = " ";
    if(n > 6) return false;
    for(int i = 0; i < n; i++) w[i + 1] = (char)(s[i] | 32);
    w[n + 1] = ' '; w[n + 2] = 0;
    return strstr(known, w) != NULL;
}
bool lang_joins(char const *s)
{
    int any = 0, l;
    for(int i = 0; s[i]; i += l ? l : 1) {
        char c = s[i];
        if((c == '\xe5' || c == '\xe6' || c == '\xe7' || c == '\xe8' || c == '\xe9' || c == '\x7f') && s[i + 1]) { l = 2; continue; }
        if(join_at(s + i, i ? s[i - 1] : 0, &l) >= 0) { any += i > 0 || s[l]; continue; }
        if(l > 2 && !maths_name(s + i, l)) return false;
        if(l == 2) for(char const *w = "it no do be an up my we "; *w; w += 3) if((s[i] | 32) == w[0] && (s[i + 1] | 32) == w[1]) return false;
    }
    return any > 0;
}
/* V200VI: Vietnamese letters: a text that is translated already ("... như toàn" has English's "to" in it) */
static bool in_viet(char const *s)
{
    for(; *s; s++) {
        uint8_t c = (uint8_t)*s, d = (uint8_t)s[1];
        if(c == 0xE9 || ((c == 0xE5 || c == 0xE6) && d >= 1 && d <= 0x20)) return true;
        if(((c >= 0xE5 && c <= 0xE8) || c == 0x7F) && d) s++;
    }
    return false;
}
static char const *joined(char const *s, int lang)
{
    if(!lang_joins(s) || (lang == LANG_VI && in_viet(s))) return NULL;
    char *o = out();
    int k = 0, l;
    if(!o) return NULL;
    for(int i = 0; s[i] && k < OUT - 16; i += l) {
        char c = s[i];
        int j = -1;
        if((c == '\xe5' || c == '\xe6' || c == '\xe7' || c == '\xe8' || c == '\xe9' || c == '\x7f') && s[i + 1]) l = 2;
        else if((j = join_at(s + i, i ? s[i - 1] : 0, &l)) < 0 && !l) l = 1;
        char const *t = j < 0 ? s + i : joins[j][lang];
        int n = j < 0 ? l : (int)strlen(t);
        if(k + n > OUT - 2) break;
        memcpy(o + k, t, (size_t)n);
        k += n;
    }
    o[k] = 0;
    return o;
}

/* V200VI: one English word, two in Vietnamese ("Degree" of an angle, of a polynomial): a line "Degree (@equation)" in lang/vi.tsv is what it
   is in that app, "(@set)" in the settings, "(@cat)" in the Catalog, "(@home)" on HOME, "(@physics)" in that subject. (Casio's languages have this from the OS's table) */
static char const *sense(char const *en, int n)
{
    static char const *const app[] = { "calc", "equation", "dist", "stat", "gt", "numineq", "recur", "conic", "g3d", "dyna", "sheet", "db", "python",
        "basen", "fin", "geom", "probsim", "memory", "system" };
    static char const *const subject[NSJ] = { "maths", "further", "biology", "chemistry", "physics", "computing", "gcse" };
    int end = n, a = os_cur_app, sj = os_cur_subject;
    while(end > 2 && strchr(" :.,=", en[end - 1])) end--;
    if(end > 26 || (*en >= '0' && *en <= '9')) return NULL;
    char const *at = lang_page == LANG_SETTINGS ? "set" : lang_page != LANG_APP ? "cat" : sj >= 0 && sj < NSJ ? subject[sj] : a < 0 ? "home" : a < (int)(sizeof app / sizeof *app) ? app[a] : NULL;
    char key[48], *o;
    if(!at || !(o = out())) return NULL;
    snprintf(key, sizeof key, "%.26s", en);
    snprintf(key + end, sizeof key - (size_t)end, " (@%s)", at);
    int k = whole(key, (int)strlen(key), o, OUT);
    if(k < 0) return NULL;
    snprintf(o + k, (size_t)(OUT - k), "%s", en + end);
    return o;
}

char const *lang_sense(char const *en) { return pack && lang_cur == LANG_VI ? sense(en, (int)strlen(en)) : NULL; }

char const *lang_own(char const *en, int lang)
{
    if(!pack) return NULL;
    int n = (int)strlen(en);
    if(n < 2) return NULL;
    char const *other = lang == LANG_VI ? sense(en, n) : NULL;
    if(other) return other;
    uint32_t h = SEED;
    for(int i = 0; i < n; i++) h = step(h, en[i]);
    if(!asked) asked = calloc(ASKED, sizeof *asked);
    char *o = out();
    if(!o) return NULL;
    if(asked && asked[h & (ASKED - 1)].h == h && asked[h & (ASKED - 1)].n == (uint32_t)n) {
        char const *t = asked[h & (ASKED - 1)].t;
        if(!t) return NULL;
        strcpy(o, t);           /* (its own place: the kept one may go while the caller still draws it) */
        return o;
    }
    if(whole(en, n, o, OUT) >= 0) return keep(h, n, o);
    char const *t;
    int k = before(en);
    if(k && en[k] && ((t = lang_os_word(en + k)) || (t = lang_own(en + k, lang)))) {
        o = out();
        snprintf(o, OUT, "%s", en);
        snprintf(o + k, (size_t)(OUT - k), "%s", t);
        return keep(h, n, o);
    }
    if((t = pattern(en, n)) || (t = labelled(en, n, lang)) || (t = joined(en, lang))) return keep(h, n, t);
    return keep(h, n, NULL);
}
char const *lang_short(char const *en)
{
    char key[64], *o;
    int n = snprintf(key, sizeof key, "%s (list)", en);
    return pack && lang_cur != LANG_EN && n < (int)sizeof key && (o = out()) && whole(key, n, o, OUT) >= 0 ? o : NULL;
}
void lang_own_forget(void)
{
    for(int i = 0; asked && i < ASKED; i++) free(asked[i].t);
    free(asked);
    asked = NULL;
}
