/* CG100+ (V210NOTES): notes.h: a subject's file of notes: its topics, its search, its texts. A part, with nfig.c: CGNOTES.CGP.
   tools/notes.py makes the files (docs/NOTES.md, "The files"): an index, read whole and kept while a list or a search is open, and the texts,
   24 KB of them at a time. Everything in them is checked against its sum before it is unpacked, and big-endian at any address */
#include "notes.h"
#include "subject.h"
#include "catalog.h"
#include "cudb.h"
#include "coldstr.h"
#include "os.h"
#include "osfont.h"
#include "parts.h"
#include "database.h"
#include "unlz.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { AT = 128, HEAD = 24, MOST = 1 << 20 };       /* the head: a sum, the index packed and not, its sum, the texts, how many blocks they are */
enum { P_TOPICS, P_SECTIONS, P_LISTS, P_LETTERS = P_LISTS + 5, P_WORDS, P_LINKS, P_BLOCKS, P_STRINGS, NPART };
enum { TOPIC = 14, SECTION = 10, LISTED = 12, LINK = 8, BLOCKS = 12 };       /* bytes of one */

typedef struct {
    uint8_t *b;                             /* the index */
    uint8_t const *p[NPART];
    int len[NPART];
    int nt, ns, nlink, nblk, boards;
    int texts;                              /* where they lie in the file */
    uint32_t *sums;                         /* of each block */
} nindex_t;
static nindex_t ix[NSJ];
static uint8_t bad;                         /* a bit for a subject whose file can't be read: not tried again until notes_close */

static inline uint32_t be16(uint8_t const *b) { return (uint32_t)b[0] << 8 | b[1]; }
static inline uint32_t be32(uint8_t const *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
static uint32_t sum(uint8_t const *p, int n)
{
    uint32_t s = 0x43472B;
    for(; n >= 4; n -= 4, p += 4) s = (s << 1 | s >> 31) + be32(p);
    return s;
}

//--- The file -----------------------------------------------------------------------------------------------------------

#ifdef M2_HOST
static int piece(int s, int at, void *to, int n)            /* SIM_NOTES: the folder they are in (none: there are no notes) */
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", getenv("SIM_NOTES"), notes_file[s]);
    FILE *f = fopen(path, "rb");
    if(!f) return -1;
    int const got = fseek(f, at, SEEK_SET) ? -1 : (int)fread(to, 1, (size_t)n, f);
    fclose(f);
    return got;
}
#else
#include "cg.h"
#include "parts.h"
static int piece(int s, int at, void *to, int n)
{
    static char const *path[NSJ];       /* (the name it has here: looked for when its head is read) */
    if(!at || !path[s]) path[s] = part_path(notes_file[s], "CGNOTE_1");
    return file_read_part(path[s], at, to, n);
}
#endif

static void drop(int s) { free(ix[s].b); free(ix[s].sums); memset(&ix[s], 0, sizeof ix[s]); }
static bool load(int s)
{
    nindex_t *x = &ix[s];
    uint8_t h[AT + HEAD] __attribute__((aligned(4)));
    if(piece(s, 0, h, sizeof h) != (int)sizeof h || memcmp(h, "CGPARTS\1", 8) || memcmp(h + 16, "CGNOTE_1", 8)) return false;
    int const zn = (int)be32(h + AT + 4), n = (int)be32(h + AT + 8);
    int const nb = (int)be32(h + AT + 20);
    if(zn <= 0 || zn > MOST || n < 200 || n > MOST || nb <= 0 || nb > 255) return false;
    /* (behind the head a sum for each block, then the index) */
    int const zr = (zn + 3) & ~3;           /* (as it lies in the file) */
    uint8_t *z = part_malloc((size_t)(4 * nb + zr)), *b = part_malloc((size_t)n + 4);
    x->b = b;
    if(!z || !b || piece(s, AT + HEAD, z, 4 * nb + zr) != 4 * nb + zr || sum(z + 4 * nb, zr) != be32(h + AT + 12)) goto no;
    if(!(x->sums = malloc((size_t)nb * 4))) goto no;
    for(int i = 0; i < nb; i++) x->sums[i] = be32(z + 4 * i);
    if(unlz(b, z + nb * 4, zn) != n) goto no;
    x->nt = (int)be16(b); x->ns = (int)be16(b + 2); x->nlink = (int)be16(b + 4); x->nblk = b[6]; x->boards = b[7];
    if(x->nblk != nb) goto no;
    for(int i = 0; i < NPART; i++) {
        uint32_t const at = be32(b + 8 + 8 * i), len = be32(b + 12 + 8 * i);
        if(at > (uint32_t)n || len > (uint32_t)n - at) goto no;
        x->p[i] = b + at;
        x->len[i] = (int)len;
    }
    if(x->len[P_BLOCKS] < BLOCKS * nb) goto no;
    x->texts = AT + HEAD + 4 * nb + zr;
    free(z);
    return true;
no:
    free(z);
    drop(s);
    return false;
}
bool notes_loaded(int s) { return ix[s].b || bad >> s & 1; }
bool notes_load(int s)
{
    if(ix[s].b) return true;
    if(bad >> s & 1 || !notes_there(s)) return false;
    if(!load(s)) bad |= (uint8_t)(1 << s);
    return ix[s].b != NULL;
}
void notes_close(void) { for(int s = 0; s < NSJ; s++) if(ix[s].b) drop(s); bad = 0; }

static char const *str(nindex_t const *x, uint8_t const *at) { uint32_t const o = be32(at); return o < (uint32_t)x->len[P_STRINGS] ? (char const *)x->p[P_STRINGS] + o : ""; }
static uint8_t const *topic(nindex_t const *x, int i) { return x->p[P_TOPICS] + TOPIC * i; }
static uint8_t const *section(nindex_t const *x, int i) { return x->p[P_SECTIONS] + SECTION * i; }
#define T_BLOCK(t) (int)be16((t) + 4)
#define T_AT(t) (int)be16((t) + 6)
#define T_LEN(t) (int)be16((t) + 8)
#define T_FIRST(t) (int)be16((t) + 10)
#define T_SECTS(t) (t)[12]
#define T_BOARDS(t) (t)[13]
static uint32_t my_boards(int s) { int const b = subject_board(s); return b >= BD_ALL ? 15 : 1u << b; }
/* the list of a board: the file has one for each of the subject's boards (in the order of BD_*) and one for all together */
static uint8_t const *list_of(int s, int *n)
{
    nindex_t const *x = &ix[s];
    int const b = subject_board(s);
    int k = 0;
    for(int i = 0; i < b && i < BD_ALL; i++) k += subjects[s].boards >> i & 1;
    if(k >= 5) k = 4;
    if(b == BD_ALL) k = x->boards > 1 ? x->boards : 0;
    *n = x->len[P_LISTS + k] / LISTED;
    return x->p[P_LISTS + k];
}
static uint8_t const *listed(int s, int t)
{
    int n;
    uint8_t const *l = list_of(s, &n);
    for(; n--; l += LISTED) if((int)be16(l) == t) return l;
    return NULL;
}
static void casio(char const *s, char *out, int size) { cudb_text(s, (int)strlen(s), out, size); }
char const *notes_title(int s, int t, bool ref)
{
    static char r[2][96];
    static int k;
    char *o = r[k ^= 1];
    *o = 0;
    if(!notes_load(s) || t < 0 || t >= ix[s].nt) return o;
    uint8_t const *l = ref ? listed(s, t) : NULL;
    char const *no = l ? str(&ix[s], l + 4) : "";
    char u[120];
    snprintf(u, sizeof u, *no && *no != '0' ? "%s %s" : "%s%s", *no != '0' ? no : "", str(&ix[s], topic(&ix[s], t)));
    casio(u, o, sizeof r[0]);
    return o;
}

/* Topic t's text for the board: the lines of others left out (a line that begins with 1 says whose the next are: '0' + a bit for each), a link
   to a subject whose notes aren't here too. *at: a byte of the file's text, becomes that place here */
static char *text_of(int s, int t, int *n, int *at)
{
    nindex_t const *x = &ix[s];
    uint8_t const *const T = topic(x, t);
    if(T_BLOCK(T) >= x->nblk) return NULL;
    uint8_t const *const B = x->p[P_BLOCKS] + BLOCKS * T_BLOCK(T);
    int const from = (int)be32(B), zn = (int)be32(B + 4), len = (int)be32(B + 8), zr = (zn + 3) & ~3;
    if(len <= 0 || len > MOST || zn <= 0 || zn > MOST || T_AT(T) + T_LEN(T) > len) return NULL;
    uint8_t *z = part_malloc((size_t)zr), *b = part_malloc((size_t)len + 8);
    char *o = NULL;
    if(z && b && piece(s, x->texts + from, z, zr) == zr && sum(z, zr) == x->sums[T_BLOCK(T)] && unlz(b, z, zn) == len) {
        char const *p = (char const *)b + T_AT(T), *const p0 = p, *const e = p + T_LEN(T);
        char *q = o = malloc((size_t)T_LEN(T) + 1);
        uint32_t const mine = my_boards(s);
        bool on = true;
        int to = 0;
        while(o && p < e) {
            char const *nl = memchr(p, '\n', (size_t)(e - p));
            nl = nl ? nl + 1 : e;
            if(p - p0 <= *at) to = (int)(q - o);
            bool keep = on;
            if(*p == 1) { on = p[1] & mine; keep = false; }
            else if(keep && *p == '[') {
                char const *k = memchr(p, ']', (size_t)(nl - p));
                if(k && !strncmp(k, "](note:", 7)) for(int j = 0; j < NSJ; j++) {
                    int const l = (int)strlen(subjects[j].key);
                    if(!strncmp(k + 7, subjects[j].key, (size_t)l) && k[7 + l] == '/' && !notes_there(j)) keep = false;
                }
            }
            if(keep) { memcpy(q, p, (size_t)(nl - p)); q += nl - p; }
            p = nl;
        }
        if(o) { *q = 0; *n = (int)(q - o); *at = to; }
    }
    free(z);
    free(b);
    return o;
}

//--- The search -----------------------------------------------------------------------------------------------------------

enum { NW = 8 };
/* the words a question begins with, and others that name nothing: only looked for when there is nothing else (sorted by nothing: few) */
bool notes_asks(char const *w)
{
    static char const words[] = " what why how does do when where which who explain describe suggest state give name calculate work out evaluate discuss compare "
        "define outline deduce determine use using complete draw sketch prove write sum are was be this it its as at from or not if then there these those they "
        "happens happen called mean means meant reason reasons between difference two one some could would should can has have had did will "
        "a an the of to and for in on by with find show that fully justify hence your answer been no so than their them he she his her you we our into out up down per each "
        "also very more most only same other such any all both ";
    char t[36];
    if(w[0] && !w[1]) return true;          /* (a letter: P value, a point C) */
    snprintf(t, sizeof t, " %s ", w);
    return strstr(words, t) != NULL;
}
/* one letter changed, missing, extra, or two swapped; the first one right */
static bool one_out(char const *a, int n, char const *q, int m)
{
    if(m < 5 || n - m > 1 || m - n > 1) return false;
    int i = 0;
    while(i < n && i < m && a[i] == q[i]) i++;
    if(n == m) return (i < n && !memcmp(a + i + 1, q + i + 1, (size_t)(n - i - 1))) || (i + 1 < n && a[i] == q[i + 1] && a[i + 1] == q[i] && !memcmp(a + i + 2, q + i + 2, (size_t)(n - i - 2)));
    return n > m ? !memcmp(a + i + 1, q + i, (size_t)(m - i)) : !memcmp(a + i, q + i + 1, (size_t)(n - i));
}
static int digit_or_letter(int c) { return c >= 'a' && c <= 'z' ? c - 'a' : c >= '0' && c <= '9' ? 26 + c - '0' : -1; }
static uint32_t varint(uint8_t const **p, uint8_t const *e)
{
    uint32_t v = 0;
    for(int s = 0; *p < e; s += 7) { uint8_t const c = *(*p)++; v |= (uint32_t)(c & 127) << s; if(c < 128) break; }
    return v;
}
/* how good the word a of the notes is for w: 0 not at all, 8 the word itself, 7 another form of it, 6 its start; 1: a slip of the pen */
static int like(char const *a, int n, char const *w, int l, int stem)
{
    if(n >= l && !memcmp(a, w, (size_t)l)) return n == l || (n == l + 1 && a[l] == 's') ? 8 : n - l < 3 && l > 3 ? 7 : l > 2 ? 6 : 0;
    if(l == n + 1 && w[n] == 's' && !memcmp(a, w, (size_t)n)) return 8;
    if(stem < l && stem > 3 && n >= stem && n <= l + 4 && !memcmp(a, w, (size_t)stem)) return 7;
    return one_out(a, n, w, l) ? 1 : 0;
}
enum { W_HEAD = 4, W_TOP, W_TITLE };
static uint8_t const worth[8] = { 0, 2, 4, 6, 7, 8, 9, 9 };       /* by the place: body, bold, find:, heading, the note's find:, its title */
/* For each word how good every section is, 0 to 72 (a byte each, out): its best word there. How many sections have it */
static int word_in(nindex_t const *x, char const *w, int l, int stem, uint8_t *out)
{
    int const c = digit_or_letter(*w);
    if(c < 0) return 0;
    uint8_t const *const L = x->p[P_LETTERS] + 4 * c, *const V = x->p[P_WORDS];
    uint32_t const a = be32(L), b = be32(L + 4);
    if(b > (uint32_t)x->len[P_WORDS] || a > b) return 0;
    int have = 0;
    for(int slips = 0; slips < 1 + (stem > 0) && !have; slips++) {           /* (a slip only when no word is right; stem 0: never) */
        uint8_t const *p = V + a, *const e = V + b;
        char t[34];
        while(p + 2 < e) {
            int const k = p[0] & 31, m = p[1] & 31, n = k + m < 33 ? k + m : 32;
            memcpy(t + k, p + 2, (size_t)(n - k));
            p += 2 + m;
            varint(&p, e);
            int const len = (int)varint(&p, e);
            uint8_t const *const pe = len > e - p ? e : p + len;
            int g = like(t, n, w, l, stem);
            if(slips ? g == 1 : g > 1) {
                if(g == 1) g = 5;
                for(uint32_t s = 0; p < pe; ) {
                    uint32_t const v = varint(&p, pe);
                    s += v >> 3;
                    if(s >= (uint32_t)x->ns) break;
                    int const y = g * worth[v & 7];
                    have += !out[s];
                    if(y > out[s]) out[s] = (uint8_t)y;
                }
            }
            p = pe;
        }
    }
    return have;
}
static void put(note_hit_t *out, int *n, int max, note_hit_t h, int score, int *scores)
{
    int at = *n;
    while(at > 0 && scores[at - 1] < score) at--;
    if(at >= max) return;
    if(*n < max) ++*n;
    memmove(out + at + 1, out + at, (size_t)(*n - 1 - at) * sizeof *out);
    memmove(scores + at + 1, scores + at, (size_t)(*n - 1 - at) * sizeof *scores);
    out[at] = h;
    scores[at] = score;
}
static note_hit_t hit(int s, int t, int sect, int score)
{
    char const *h = str(&ix[s], section(&ix[s], sect) + 4);
    return (note_hit_t){ .id = (int16_t)t, .line = (int16_t)(sect - T_FIRST(topic(&ix[s], t))), .src = (uint8_t)(NS_TOPIC + s), .page = true, .score = (uint8_t)(score > 255 ? 255 : score), .len = (uint16_t)strlen(h), .s = h };
}
int notes_had;
int notes_search(int s, char const *q, char const (*w)[32], int8_t const *stem, int nw, bool loose, note_hit_t *out, int max)
{
    LATE(nview);
    enum { MAX = 40 };
    int scores[MAX], n = 0, nl;
    if(!notes_load(s)) return 0;
    if(max > MAX) max = MAX;
    nindex_t const *x = &ix[s];
    uint8_t const *const list = list_of(s, &nl);
    while(*q == ' ') q++;
    if(!*q) {                               /* nothing typed: the topics in their order */
        for(int i = 0; i < nl && i < max; i++) { int const t = (int)be16(list + LISTED * i); out[n++] = hit(s, t, T_FIRST(topic(x, t)), 1); }
        return n;
    }
    /* a number of the specification, "7.3" or "3.6.1.3": the topics that have it or begin with it */
    if((*q >= '0' && *q <= '9') || (nw < 2 && q[0] && q[1] >= '0' && q[1] <= '9')) {
        int const l = (int)strlen(q);
        for(int i = 0; i < nl; i++) {
            char const *r = str(x, list + LISTED * i + 4);
            int k = 0;
            while(k < l && (r[k] | 32) == (q[k] | 32) && r[k]) k++;
            if(k < l || (r[k] >= '0' && r[k] <= '9' && q[k - 1] != '.')) continue;
            int const t = (int)be16(list + LISTED * i);
            put(out, &n, max, hit(s, t, T_FIRST(topic(x, t)), 255), 100000 - i - (r[k] != 0) * 1000, scores);
        }
        if(n) return n;
    }
    /* (a question's little words come last: they count for a topic that has them, COMPLETE the square, but none needs them) */
    int use[NW], nu = 0, must = 0;
    if(nw > NW) nw = NW;
    uint8_t *v = nw ? part_malloc((size_t)(nw * x->ns)) : NULL;
    if(!v) return 0;
    memset(v, 0, (size_t)x->ns);
    bool little[NW];
    char pair[32];                          /* P VALUE: the index has PVALUE for it, too (tools/notes.py, tokens) */
    int first = -1;
    for(int j = 0; j < nw; j++) {
        little[j] = notes_asks(w[j]);
        if(first >= 0 || w[j][1] || *w[j] == 'a' || j + 1 >= nw || strlen(w[j + 1]) > 30) continue;
        pair[0] = *w[j];
        strcpy(pair + 1, w[j + 1]);
        int const l = (int)strlen(pair);
        if(l > 3 && word_in(x, pair, l, 0, v)) { first = j; little[j] = false; }
    }
    for(int pass = 0; pass < 2; pass++) { for(int j = 0; j < nw; j++) if(little[j] == pass) use[nu++] = j; if(!pass) must = nu; }
    if(!must) must = nu;
    memset(v, 0, (size_t)(nu * x->ns));
    int idf[NW], all = 0;
    for(int j = 0; j < nu; j++) {
        char const *const wj = use[j] == first ? pair : w[use[j]];
        int const l = (int)strlen(wj), have = word_in(x, wj, l, wj == pair ? 0 : stem[use[j]], v + j * x->ns);
        idf[j] = 2;                         /* a word that is in few sections says more */
        for(int k = x->ns; j < must && k > (have ? have : 1); k >>= 1) idf[j]++;
        if(!have && notes_asks(wj)) idf[j] = 0;          /* (SHOW THAT: no index has THAT, tools/notes.py STOP) */
        if(j < must) all += idf[j];
    }
    uint32_t const mine = my_boards(s);
    for(int i = 0; i < nl; i++) {
        int const t = (int)be16(list + LISTED * i), a = T_FIRST(topic(x, t)), ns = T_SECTS(topic(x, t));
        int best[NW] = { 0 }, has = 0, top = -1, at = a, words = 0;
        int named = 0;                      /* words of its title: STACK AND QUEUE are two topics */
        if(a + ns > x->ns) continue;
        for(int j = 0; j < nu; j++) {
            uint8_t const *const y = v + j * x->ns + a;
            for(int k = 0; k < ns; k++) if(y[k] > best[j] && section(x, a + k)[8] & mine) best[j] = y[k];
            if(!best[j] || j >= must) continue;
            has += idf[j];
            words++;
            named += best[j] >= 7 * worth[W_TITLE];
        }
        if(has < all && (loose ? has * 5 < all * 3 : !named || has * 5 < all * 2)) continue;
        /* its rank in the list (top), and apart from that the section it opens at: the one whose heading, find: line or words have most of what
           was typed. What the note has in its title or its own find: is in every section alike, so it says nothing about which: SHM PERIOD opens at
           The period, SHM at the top. Only a find: of the note is a little weaker than a section's own heading or find: */
        for(int k = 0, most = -1; k < ns; k++) if(section(x, a + k)[8] & mine || !k) {
            int y = 0, z = 0;
            for(int j = 0; j < nu; j++) {
                int const u = v[j * x->ns + a + k], t0 = v[j * x->ns + a];
                bool const title = t0 >= 5 * worth[W_TITLE] && t0 % worth[W_TITLE] == 0, find = t0 >= 5 * worth[W_TOP] && t0 % worth[W_TOP] == 0;
                int const whole = title ? t0 : find ? t0 * 3 / 4 - 1 : 0, own = (!k && whole) || (j >= must && u < 5 * worth[W_HEAD]) ? 0 : u;
                y += idf[j] * (u ? 2 * u : best[j]);
                z += idf[j] * (own > whole ? own : whole);
            }
            if(y > top) top = y;
            if(z > most) { most = z; at = a + k; }
        }
        if(words > notes_had) notes_had = words;
        if(named == must) {                 /* its title has them all; STACKS before STACK FRAMES, for "stack" */
            int w0 = 1;
            for(char const *p = str(x, topic(x, t)); *p; p++) w0 += *p == ' ';
            top += words >= w0 ? 320 : 256;
        }
        put(out, &n, max, hit(s, t, at, (top + has * 40) / 64), top + has * 40, scores);
    }
    free(v);
    return n;
}
bool notes_for(bool solve, char const *name, note_hit_t *to)
{
    LATE(nview);
    for(int s = 0; s < NSJ; s++) {
        if(!subject_taken(s) || !notes_load(s)) continue;
        nindex_t const *x = &ix[s];
        for(int i = 0; i < x->nlink; i++) {
            uint8_t const *l = x->p[P_LINKS] + LINK * i;
            if(be16(l + 6) != solve || strcmp(str(x, l), name)) continue;
            int const k = (int)be16(l + 4);
            if(k >= x->ns) continue;
            int const t = (int)be16(section(x, k));
            if(!listed(s, t)) continue;
            *to = (note_hit_t){ .id = (int16_t)t, .line = 0, .src = (uint8_t)(NS_TOPIC + s), .page = true };
            notes_close();
            return true;
        }
    }
    notes_close();
    return false;
}

//--- Its screens ----------------------------------------------------------------------------------------------------------

/* where a note was left, while CG100+ runs */
static struct { int8_t s; int16_t t; cudb_place_t p; } left_[8];
static int left_at, deep;
static cudb_place_t *place_of(int s, int t)
{
    for(int i = 0; i < 8; i++) if(left_[i].s == s + 1 && left_[i].t == t) return &left_[i].p;
    left_at = (left_at + 1) & 7;
    left_[left_at].s = (int8_t)(s + 1);
    left_[left_at].t = (int16_t)t;
    left_[left_at].p = (cudb_place_t){ 0, -1, false };
    return &left_[left_at].p;
}
static int find_s;
static bool find(void)
{
    find_t *f = calloc(1, sizeof *f);
    if(!f) return false;
    int const s = find_s;
    f->subject = FIND_NOTES + s;
    f->name = subjects[s].name;
    bool const home = find_in_subject(f);
    free(f);
    find_s = s;
    return home;
}
/* "physics/3.6.1.3#The equations" */
static bool follow_note(int s, char const *to)
{
    for(int j = 0; j < NSJ; j++) {
        int const l = (int)strlen(subjects[j].key);
        if(!strncmp(to, subjects[j].key, (size_t)l) && to[l] == '/') { s = j; to += l + 1; break; }
    }
    char const *h = strchr(to, '#');
    int const rl = h ? (int)(h - to) : (int)strlen(to);
    if(!notes_load(s)) return false;
    nindex_t const *x = &ix[s];
    int t = -1;
    /* (its number with the board in use first, then with any: the lists behind each other) */
    for(int k = -1; k < 5 && t < 0; k++) {
        int n = k < 0 ? 0 : x->len[P_LISTS + k] / LISTED;
        uint8_t const *l = k < 0 ? list_of(s, &n) : x->p[P_LISTS + k];
        for(; n-- && t < 0; l += LISTED) { char const *r = str(x, l + 4); if(!strncmp(r, to, (size_t)rl) && !r[rl]) t = (int)be16(l); }
    }
    if(t < 0) return false;
    int sect = 0;
    if(h) for(int k = 0; k < T_SECTS(topic(x, t)); k++) if(!strcmp(str(x, section(x, T_FIRST(topic(x, t)) + k) + 4), h + 1)) sect = k;
    return notes_open(s, t, h ? sect : -1);
}
bool notes_open(int s, int t, int sect)
{
    LATE(nview);
    if(!notes_load(s) || t < 0 || t >= ix[s].nt) return false;
    if(deep == 6) return false;             /* (a link in a note that a link opened, and so on: BACK goes through them) */
    deep++;
    bool home = false;
    cudb_place_t p = sect < 0 ? *place_of(s, t) : (cudb_place_t){ 0, -1, false };
    int at = sect > 0 && sect < T_SECTS(topic(&ix[s], t)) ? (int)be16(section(&ix[s], T_FIRST(topic(&ix[s], t)) + sect) + 2) : 0;
    bool from = sect > 0;
    while(1) {
        int n = 0, to = at;
        char *text = notes_load(s) ? text_of(s, t, &n, &to) : NULL;
        if(!text) { popup_tip = true; popup_message3("Can't open this note", "Its file is damaged, or there is", "not enough memory", os_clear); break; }
        char title[96];
        snprintf(title, sizeof title, "%s", notes_title(s, t, true));
        notes_close();                      /* (what the page and what it leads to may want the memory) */
        char const *go = cudb_view_text(text, n, title, from ? to : -1, &p);
        from = false;
        *place_of(s, t) = p;
        if(!go) break;
        if(!strcmp(go, "HOME")) { home = true; break; }
        char link[160];
        snprintf(link, sizeof link, "%s", go);
        if(!strcmp(link, "find")) { find_s = s; home = find(); }
        else if(!strncmp(link, "note:", 5)) home = follow_note(s, link + 5);
        else home = catalog_open_link(link);
        if(home) break;
    }
    deep--;
    return home;
}

/* The lists: the groups of the board's specification, then a group's topics. Both ask for their names while they are drawn */
static int run_s, run_g;
static int ngroups(void)
{
    int n, g = 0;
    uint8_t const *l = list_of(run_s, &n);
    for(int i = 0; i < n; i++, l += LISTED) g += !i || be32(l + 8) != be32(l + 8 - LISTED);
    return g;
}
/* group g's first row in the list; *n how many */
static int group_at(int g, int *n)
{
    int all, first = 0;
    uint8_t const *l = list_of(run_s, &all);
    for(int i = 0, k = -1; i <= all; i++) {
        if(i < all && i && be32(l + LISTED * i + 8) == be32(l + LISTED * (i - 1) + 8)) continue;
        if(k == g) { *n = i - first; return first; }
        k++;
        first = i;
    }
    *n = 0;
    return 0;
}
static char const *group_name(int g, bool list)
{
    static char t[2][96];
    int n;
    (void)list;
    *t[0] = 0;
    if(!notes_load(run_s)) return t[0];
    int const i = group_at(g, &n);
    casio(str(&ix[run_s], list_of(run_s, &(int){ 0 }) + LISTED * i + 8), t[0], sizeof t[0]);
    return t[0];
}
static char const *topic_name(int i, bool list)
{
    static char t[120];
    int n;
    (void)list;
    if(!notes_load(run_s)) return "";
    int const a = group_at(run_g, &n);
    if(i >= n) return "";
    uint8_t const *const l = list_of(run_s, &(int){ 0 }) + LISTED * (a + i);
    char const *const no = str(&ix[run_s], l + 4);
    snprintf(t, sizeof t, "%s\t%s", *no == '0' ? "" : no, notes_title(run_s, (int)be16(l), false));
    return t;
}
bool notes_run(int s)
{
    LATE(nview);
    if(!notes_load(s)) { popup_message3("Can't open the notes", "Their file is damaged, or there is", "not enough memory", os_clear); return false; }
    static int8_t was = -1;                 /* (the list as it was left, while it is this subject's) */
    static int g, gt, at, top, was_g = -1;
    if(was != s) g = gt = at = top = 0, was_g = -1;
    was = (int8_t)s;
    char title[48];
    snprintf(title, sizeof title, "%s: Notes", subjects[s].name);
    bool home = false;
    while(!home) {
        run_s = find_s = s;
        if(!notes_load(s)) break;
        int const ng = ngroups();
        if(ng > 1) {
            menu_find = find;
            menu_small = true;
            if(g >= ng) g = 0;
            int const p = menu_list(title, group_name, ng, &g, &gt);
            if(p < 0) { home = p == -2; break; }
        }
        if(was_g != g) at = top = 0;
        was_g = g;
        while(!home) {
            int n;
            run_s = find_s = s; run_g = g;
            if(!notes_load(s)) break;
            group_at(g, &n);
            char head[96];
            snprintf(head, sizeof head, "%s", ng > 1 ? group_name(g, false) : title);
            menu_find = find;
            menu_small = true;
            int const p = menu_list(head, topic_name, n, &at, &top);
            if(p < 0) { home = p == -2; break; }
            int const t = (int)be16(list_of(s, &n) + LISTED * (group_at(g, &n) + at));
            home = notes_open(s, t, -1);
        }
        if(ng < 2) break;
    }
    notes_close();
    return home;
}

/* HOME's icon: the subjects */
static uint8_t home_s[NSJ];
static char const *home_name(int i, bool list) { (void)list; return subjects[home_s[i]].name; }
bool notes_home(void)
{
    LATE(nview);
    static int at, top;
    int n = 0;
    for(int s = 0; s < NSJ; s++) if(subject_taken(s) && notes_there(s)) home_s[n++] = (uint8_t)s;
    if(n < 2) return n && notes_run(*home_s);
    if(at >= n) at = top = 0;
    while(1) {
        int const p = menu_list("Notes", home_name, n, &at, &top);
        if(p < 0) return p == -2;
        if(notes_run(home_s[at])) return true;
    }
}
