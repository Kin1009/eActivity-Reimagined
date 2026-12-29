/* CGOS: System > Language (V200LANG): lang.h says how it is used.

   The OS keeps every text of its own in one table per language, in flash, all with the same numbers (4278 texts
   in 02.20, 4328 in 02.00):

       "LY755" 0 0 0, version, ..., the count (u16 at 12), then at 16 an offset (u32) per text, 0xffffffff for
       "the same as in English", one more word, then the texts, each ending in 0, in Casio's character codes.

   English's is in the OS's code (found with its version); the others are named in the file list at the end of the
   image, "Langdata.l00" to ".l04" (French, Spanish, Portuguese, Italian, Dutch: languages 1 to 5), 0x30 bytes an
   entry with the table's place at 0x20. The OS keeps the language in two words of its RAM: the number, and the
   table's address (its setter 0x803A5A4E, OS 02.20; the same two words in 02.00). Nothing is written to flash
   when it changes there either.

   A language's index (a hash of the English texts) is made once, when it is chosen. */
#include "lang.h"
#include "chars_vi.h"
#include "os.h"
#include "osfont.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef M2_HOST
extern uint8_t const *m2_os;
#define ROM(a) (m2_os ? m2_os + (a) : NULL)
#else
#define ROM(a) ((uint8_t const *)0x80000000 + (a))
#endif

static uint32_t be32(uint8_t const *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

//--- The tables ----------------------------------------------------------------------

typedef struct { uint8_t const *off, *text; int n; } pack_t;
static pack_t en_pack, tr_pack;

#define FILES_LAST 0xB5FFB0u            /* "Langdata.l00" in both versions' images; the next ones lie before it */

static bool pack_at(pack_t *k, uint32_t a)
{
    uint8_t const *p = a < 0xB60000u ? ROM(a) : NULL;
    if(!p || memcmp(p, "LY755", 6)) return false;
    k->n = p[12] << 8 | p[13];
    k->off = p + 16;
    k->text = p + 20 + 4 * k->n;
    return k->n > 1000 && k->n < 8000;
}

static uint32_t en_place(void)
{
    uint8_t const *v = ROM(0x20020);
    if(!v) return 0;
    return !memcmp(v, "02.20.0000", 10) ? 0x19CAF8u : !memcmp(v, "02.00.0000", 10) ? 0x143238u : 0;
}

static uint32_t place_of(int l)
{
    if(l == LANG_EN) return en_place();
    uint8_t const *e = ROM(FILES_LAST - 0x30u * (l - 1));
    static char const name[] = "Langdata.l0";
    if(!e || memcmp(e, name, 11) || e[11] != '0' + l - 1) return 0;
    return be32(e + 0x20);
}

/* text i, NULL: as in English */
static char const *text_of(pack_t const *k, int i)
{
    uint32_t o = be32(k->off + 4 * i);
    return o == 0xffffffffu ? NULL : (char const *)k->text + o;
}

bool lang_known(void)
{
    static int8_t known = -1;
    if(known < 0) {
        pack_t a, b;
        known = en_place() && pack_at(&a, en_place());
        for(int l = 1; known && l < LANG_OS_COUNT; l++) known = place_of(l) && pack_at(&b, place_of(l)) && b.n == a.n;
    }
    return known;
}

//--- The index ------------------------------------------------------------------------

#define SLOTS 8192                      /* 3770 texts */
static uint16_t *slots;                 /* number + 1, 0: free */

/* (the spaces at a text's end, which the OS pads some with, do not count) */
static int trimmed(char const *s)
{
    int n = (int)strlen(s);
    while(n > 0 && s[n - 1] == ' ') n--;
    return n;
}
static uint32_t hash(char const *s, int n)
{
    uint32_t h = 2166136261u;
    for(int i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
    return h ^ h >> 15;
}

static bool lang_load(int l)
{
    lang_own_forget();
    if(l == LANG_EN) { lang_cur = LANG_EN; free(slots); slots = NULL; lang_own_load(l); return true; }
    if(!lang_known()) return false;
    pack_at(&en_pack, en_place());
    if(!slots) {
        slots = calloc(SLOTS, sizeof *slots);
        if(!slots) { lang_cur = LANG_EN; return false; }
        for(int i = 0; i < en_pack.n; i++) {
            char const *s = text_of(&en_pack, i);
            if(!s || !*s) continue;
            unsigned h = hash(s, trimmed(s)) % SLOTS;
            while(slots[h]) h = (h + 1) % SLOTS;
            slots[h] = (uint16_t)(i + 1);
        }
    }
    if(l < LANG_OS_COUNT) pack_at(&tr_pack, place_of(l));
    else tr_pack = en_pack;             /* (V200VI: the OS has no table: in_table finds nothing) */
    lang_cur = (uint8_t)l;
    lang_own_load(l);                   /* (V200LANGTEXT: without its file CG100+'s own texts are in English) */
    return true;
}

/* The OS's numbers app by app (02.20; a hint only: a text found once needs none), in app_names' order */
static struct { uint16_t lo, hi; } const app_ids[APP_COUNT] = {
    { 0, 993 }, { 1856, 1903 }, { 1440, 1590 }, { 994, 1590 }, { 1591, 1805 }, { 2690, 2729 }, { 1796, 1855 },
    { 2430, 2476 }, { 2725, 2805 }, { 1591, 1805 }, { 2280, 2429 }, { 3054, 3598 }, { 1904, 1915 },
    { 1916, 1944 }, { 2477, 2689 }, { 2806, 3060 }, { 3599, 3761 }, { 1945, 1988 }, { 1989, 2279 },
    { 2060, 2279 }, { 3762, 4277 },
};
#ifdef M2_HOST
void sim_lang_miss(char const *s);      /* sim.c: SIM_LANGMISS */
#endif

static int last;                        /* the number of the text looked up last (lang_beside) */
static char const *shown(int i)
{
    last = i;
    char const *t = text_of(&tr_pack, i);
    /* an empty one: a second line whose words the first has ("Fundamental" / "Physical Constants" in French); but
       E-CON5's empty ones, 3762 on, were left undone */
    return t && (*t || i < 3762) ? t : text_of(&en_pack, i);
}

/* Where an app's texts are not in its own numbers (found by drawing every candidate over the OS's frames) */
static struct { int8_t app; uint16_t id; } const prefer[] = {
#include "lang_prefer.inc"
};

/* s, n bytes of it (no spaces at the end), in the OS's table: its translation, NULL: not there. want: the number
   asked for (LANG_ID) */
static char const *in_table(char const *s, int n, int want)
{
    if(lang_cur >= LANG_OS_COUNT) return NULL;
    int best = -1, first = -1, other = -1, app = os_cur_app;
    int lo = 1, hi = 0;
    bool geo = app == 15 && lang_page == LANG_SETTINGS;         /* Geometry has settings of its own: 509 to 525 */
    if(lang_page == LANG_SETTINGS) lo = 288, hi = lang_last ? 484 : 575;     /* (each setting: its list, then the short words) */
    else if(lang_page == LANG_CATALOG) lo = 595, hi = 905;
    else if(lang_page == LANG_CATALOG_DATA) lo = 617, hi = 905;
    else if(app >= 0 && app < APP_COUNT) lo = app_ids[app].lo, hi = app_ids[app].hi;
    for(unsigned h = hash(s, n) % SLOTS; slots[h]; h = (h + 1) % SLOTS) {
        int i = slots[h] - 1;
        char const *e = text_of(&en_pack, i);
        if(strncmp(e, s, n) || trimmed(e) != n ) continue;
        if(text_of(&tr_pack, i) && other < 0) other = i;
        if(first < 0) first = i;
        if(i == want && want) { best = i; break; }
        if(geo && i >= 509 && i <= 525) return shown(i);
        if(lang_page == LANG_APP)
            for(unsigned k = 0; k < sizeof prefer / sizeof *prefer; k++)
                if(prefer[k].id == i && prefer[k].app == app) return shown(i);
        if((best < 0 || lang_last) && i >= lo && i <= hi) best = i;
    }
    if(best < 0) best = first;
    if(best >= 0 && os_extras && other >= 0 && !text_of(&tr_pack, best)) best = other;       /* ("Distance" is there three times, translated once) */
    return best < 0 ? NULL : shown(best);
}

/* The texts made here last until 16 more are */
#define MADE 96
static char *made(void)
{
    static char m[16][MADE];
    static int turn;
    return m[turn = (turn + 1) & 15];
}
static int put(char *o, int at, char const *s, int n)
{
    for(int i = 0; i < n && at < MADE - 1; i++) o[at++] = s[i];
    o[at] = 0;
    return at;
}
/* characters (a two-byte code is one) */
static int chars(char const *s, int n)
{
    int c = 0;
    for(int i = 0; i < n; i++, c++) if((uint8_t)s[i] == 0xE5 || (uint8_t)s[i] == 0xE6 || (uint8_t)s[i] == 0xE7 || (uint8_t)s[i] == 0xE9 || s[i] == 0x7F) i++;
    return c;
}

/* s, n bytes, with its translation's spaces at the end gone; spaces round it kept */
static char const *part(char const *s, int n, int *len)
{
    char const *t = n > 0 ? in_table(s, n, 0) : NULL;
    if(!t && n > 0 && n < MADE) {           /* (V200LANGTEXT: or ours) */
        char w[MADE];
        memcpy(w, s, (size_t)n);
        w[n] = 0;
        t = lang_own(w, lang_cur);
    }
    if(t) *len = trimmed(t);
    return t;
}

/* A text a CASIO screen makes of a label and more: "Decks       :1" (a form's row: the label in its column, a value
   that may be a word), "Language:", ":None", "61440 Bytes Free". The pieces are whole texts of the OS's own; a
   sentence is never taken apart */
static char const *composed(char const *s)
{
    int n = trimmed(s), at = 0, len;
    char const *t, *c = strchr(s, ':');
    if(*s >= '0' && *s <= '9') {
        int d = 0;
        while(s[d] >= '0' && s[d] <= '9') d++;
        if(s[d] != ' ' || !(t = part(s + d + 1, n - d - 1, &len))) return NULL;
        char *o = made();
        put(o, put(o, 0, s, d + 1), t, len);
        return o;
    }
    char const *gap = strstr(s, "  ");
    if(!c && gap && gap > s && gap[2] != ' ') {         /* "Regression  Statistics": a search row and its app */
        int l1, l2;
        char const *a = part(s, (int)(gap - s), &l1), *b = part(gap + 2, n - (int)(gap - s) - 2, &l2);
        if(!a || !b) return NULL;
        char *o = made();
        put(o, put(o, put(o, 0, a, l1), "  ", 2), b, l2);
        return o;
    }
    if(!c) return NULL;
    int col = (int)(c - s), lab = col;
    while(lab > 0 && s[lab - 1] == ' ') lab--;
    /* (a label and nothing after it: the OS's word only. Ours may be known with its colon, so lang_own has it whole) */
    char const *v = c + 1, *tl = !lab ? s : !*v ? in_table(s, lab, 0) : part(s, lab, &len);
    if(lab && !*v && tl) len = trimmed(tl);
    if(!tl) return NULL;
    char const *tv = *v ? in_table(v, trimmed(v), 0) : NULL;
    if(!lab && !tv) return NULL;
    char *o = made();
    if(lab) {
        if(lab == col) len = (int)strlen(tl);           /* (measured: "S\xe6\x0aparateur d\xe6\x0a" "cimal :" keeps its own space) */
        at = put(o, 0, tl, len);
        for(int k = chars(tl, len); k < chars(s, col) && *v && (*v != ' ' || lab < col); k++) at = put(o, at, " ", 1);     /* ("Number of divisions: n=..." is a sentence, no column) */
    }
    at = put(o, at, ":", 1);
    if(!tv) tv = v;
    put(o, at, tv, (int)strlen(tv));
    return o;
}

char const *lang_words(char const *s)
{
    int run = 0, most = 0, words = 0;
    bool command = false;
    for(char const *p = s; *p; p++) {
        uint8_t c = (uint8_t)*p;
        if((c == 0xE5 || c == 0xE6 || c == 0xE7 || c == 0xE8 || c == 0xE9 || c == 0x7F) && p[1]) { p++; run = 0; continue; }
        run = c >= 'a' && c <= 'z' ? run + 1 : 0;
        if(run > most) most = run;
        if(run > 3 && (p[1] == ' ' || p[1] == ':' || p[1] == ',' || !p[1]) && (p - s < run || p[-run] == ' ' || p[-run] == '(')) words++;
        if(c == '(' && p > s && p[-1] >= 'a' && p[-1] <= 'z') command = true;
    }
    if(command && !words) return s;             /* (solve(...); not "mean np = 1.2, variance np(1-p) = 0.72") */
    return (most < 3 || (most == 3 && strlen(s) < 5)) && !(lang_cur && lang_joins(s)) ? s : TR(s);
}

char const *lang_os_word(char const *s) { int n = trimmed(s); return n ? in_table(s, n, 0) : NULL; }

static char const *our_sense(char const *s)
{
    static char const *const words[] = { "Weight", "Period", "Frequency", "Range", "Side", "Perimeter", "Broken", "High", "Order", "Argument", "Equation", "Input" };
    for(unsigned i = 0; i < sizeof words / sizeof *words; i++) if(*s == *words[i] && !strcmp(s, words[i])) {
        char k[24];
        char const *t = lang_sense(s);
        if(t) return t;
        snprintf(k, sizeof k, "%s (ours)", s);
        return lang_own(k, lang_cur);
    }
    return NULL;
}

char const *lang_find(char const *s)
{
    int want = 0;
    if(*s == LANG_MARK && s[1] == LANG_MARK) return s + 2;      /* LANG_RAW */
    if(*s == LANG_MARK && s[1] >= '0' && s[1] <= '9') {
        char const *p = s + 1;
        while(*p >= '0' && *p <= '9') want = 10 * want + *p++ - '0';
        if(*p == LANG_MARK) s = p + 1; else want = 0;
    }
    /* "ERROR" in a table's cell: the OS has words for it, and never draws them (measured in every table) */
    if(s[0] == 'E' && !strcmp(s, "ERROR")) return s;
    /* a digit or a sign on its own, x, y: most of what is drawn */
    if(!lang_cur || !s[0] || (!s[1] && !want)) return s;
    int n = trimmed(s);
    char const *t = lang_ours && lang_page == LANG_APP ? our_sense(s) : NULL;
    if(t || (t = in_table(s, n, want))) return t;
    char const *c = strchr(s, ':');
    if(c && !c[1] && (t = composed(s))) return t;       /* the OS's word before CG100+'s own: "Donn\xe6\x0a" "es:", as it writes it */
    if((t = lang_own(s, lang_cur)) || (t = composed(s))) return t;
#ifdef M2_HOST
    sim_lang_miss(s);
#endif
    return s;
}

/* The OS keeps a message in slots of three lines, a long note in two: a translation can fill a line that is empty in
   English. The line before (-1) or after (1) en's, NULL: none */
char const *lang_beside(char const *en, int step)
{
    if(!lang_cur) return NULL;
    last = -1;
    lang_find(en);
    int i = last + step;
    if(last < 0 || i < 1 || i >= en_pack.n) return NULL;
    char const *e = text_of(&en_pack, i), *t = text_of(&tr_pack, i);
    return e && !*e && t && *t ? t : NULL;
}

char const *lang_after(char const *en, int step)
{
    last = -1;
    if(!lang_cur) return NULL;
    lang_find(en);
    int i = last + step;
    return last < 0 || i < 1 || i >= en_pack.n ? NULL : shown(i);
}

char const *lang_english(void) { return last < 0 ? "" : text_of(&en_pack, last); }

/* FORMAT's first row has its signs and its word in one text of the OS's; drawn as pictures, it needs the word */
char const *lang_decimal(void)
{
    char const *t = TR(LANG_ID(503, "\xe6\xe0\xe6O\x86 \xe6\x94 Decimal")), *w = strrchr(t, ' ');
    static char o[24];
    if(!lang_cur || !w || strlen(w) > sizeof o - 3) return "Decimal";
    strcpy(o, LANG_RAW(""));
    strcat(o, w + 1);
    return o;
}

char const *lang_fit(char const *s, osfont_t font, int w)
{
    if(!lang_cur || os_text_width(font, s) <= w) return s;
    char const *t = lang_own(s, lang_cur);
    return t && os_text_width(font, t) < os_text_width(font, s) ? t : s;
}

/* The end of s's first line, NULL: it has one. (Never strchr: e acute's second byte is a line feed's) */
char const *lang_break(char const *s)
{
    for(; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if(c == '\n') return s;
        if((c == 0xE5 || c == 0xE6 || c == 0xE7 || c == 0xE8 || c == 0xE9 || c == 0x7F) && s[1]) s++;
    }
    return NULL;
}

char *lang_list(char const *s)
{
    if(!lang_cur || !s) return NULL;
    char *out = NULL, *part = malloc(strlen(s) + 1);
    size_t len = 0;
    for(bool last = !part; !last; ) {
        size_t n = strcspn(s, "|");
        memcpy(part, s, n);
        part[n] = 0;
        last = !s[n];
        s += n + !last;
        char const *t = TR(part);
        size_t k = strlen(t);
        char *more = realloc(out, len + k + 2);
        if(!more) { free(out); out = NULL; break; }
        out = more;
        memcpy(out + len, t, k);
        len += k;
        out[len++] = last ? 0 : '|';
    }
    free(part);
    return out;
}

void lang_nth(char *out, int size, char const *words, int n)
{
    char const *s = TR(words);
    while(n-- > 0 && *s) {
        s += strcspn(s, " ");
        s += *s == ' ';
    }
    int l = (int)strcspn(s, " ");
    if(l > size - 1) l = size - 1;
    memcpy(out, s, (size_t)l);
    out[l] = 0;
}

int lang_line(char const *s, osfont_t font, int w, char const **next)
{
    int n = 0, sp = 0;
    char t[200];
    for(; s[n] && s[n] != '\n' && n < (int)sizeof t - 3; ) {
        uint8_t c = (uint8_t)s[n];
        int l = (c == 0xE5 || c == 0xE6 || c == 0xE7 || c == 0xE8 || c == 0xE9 || c == 0x7F) && s[n + 1] ? 2 : 1;
        if(c == ' ') sp = n;
        memcpy(t + n, s + n, (size_t)l);
        t[n + l] = 0;
        if(lang_cur && c != ' ' && sp && os_text_raw_width(font, t) > w) { n = sp; break; }
        n += l;
    }
    *next = s + n + (s[n] == ' ' || s[n] == '\n');
    return n;
}

//--- The setting ------------------------------------------------------------------------

/* SI_LANG: 0 English (a CG100P.CFG from before 2.0.0: nothing changes for its owner), 1 the OS's language, whatever
   it is; 2 + n: language n, when the OS's RAM is not as expected and cannot be read */
#ifdef M2_HOST
int sim_os_lang;                        /* sim.c: the OS's language */
int lang_os(void) { return sim_os_lang; }
static bool os_lang_set(int l) { sim_os_lang = l; return true; }
#else
#define OS_LANG  ((uint32_t volatile *)0xFD801418)
#define OS_TABLE ((uint32_t volatile *)0xFD801414)
/* The two words agree with each other and with the image's list: only then are they what they are taken for */
int lang_os(void)
{
    if(!lang_known()) return -1;
    uint32_t l = *OS_LANG;
    return l < LANG_OS_COUNT && (*OS_TABLE & 0x1fffffff) == place_of(l) ? (int)l : -1;
}
static bool os_lang_set(int l)
{
    if(lang_os() < 0) return false;
    *OS_LANG = l;                       /* as the OS's own setter: English cached, the others not */
    *OS_TABLE = place_of(l) | (l == LANG_EN ? 0x80000000u : 0xA0000000u);
    return true;
}
#endif

void lang_choose(int l)
{
    if(!lang_load(l)) return;
    int before = lang_os();
    /* (a language the OS has not is kept here alone, and the OS's stays as it was) */
    set_v[SI_LANG] = l < LANG_OS_COUNT && os_lang_set(l) ? 1 : 2 + l;
    calc_save_settings();
    if(lang_os() != before) os_save_due();      /* V200COUNTRY */
}

void lang_start(bool fresh)
{
    if(fresh && lang_os() >= 0) set_v[SI_LANG] = 1;
    int l = set_v[SI_LANG] == 1 ? lang_os() : set_v[SI_LANG] >= 2 ? set_v[SI_LANG] - 2 : LANG_EN;
    if(l < 0 || l >= LANG_COUNT || !lang_load(l)) lang_load(LANG_EN);
}

/* Where the words stand on their pictures (measured) */
#define TAB_Y 2
#define BAR_Y 2
#define HEAD_Y 4
#define BUTTON_Y 4

//--- Pictures with words -----------------------------------------------------------------

/* The English words in a picture: gone under the colour round them, then the language's in the same place */
extern bopti_image_t img_calc_tabs, img_tabs_mat, img_tabs_vec, img_dist_tabs_select, img_dist_tabs_setup,
    img_dist_tabs_results, img_eq_tabs, img_gt_tabs_func, img_gt_tabs_graph, img_gt_tabs_table, img_mem_tabs_main,
    img_mem_tabs_smem, img_ps_tabs, img_recur_tabs, img_sheet_tabs, img_stat_tabs;

static struct { bopti_image_t const *img; uint8_t row; char const *l, *r; } const tabs[] = {
    { &img_calc_tabs, 0, "Calculation", "Vector" }, { &img_tabs_vec, 0, "Vector", "Matrix" },
    { &img_tabs_mat, 0, "Vector", "Matrix" },
    { &img_dist_tabs_select, 0, "Select", "Setup" }, { &img_dist_tabs_setup, 0, "Setup", "Results" },
    { &img_dist_tabs_results, 0, "Setup", "Results" },
    { &img_eq_tabs, 0, "Type", "Unknowns" }, { &img_eq_tabs, 1, "Unknowns", "Editor" },
    { &img_eq_tabs, 2, "Editor", "Result" }, { &img_eq_tabs, 3, "Editor", "Result" },
    { &img_eq_tabs, 4, "Degree", "Editor" }, { &img_eq_tabs, 5, "Setup", "Result" }, { &img_eq_tabs, 6, "Setup", "Result" },
    { &img_gt_tabs_func, 0, "Function", "Graph" }, { &img_gt_tabs_graph, 0, "Graph", "Table" },
    { &img_gt_tabs_table, 0, "Graph", "Table" },
    { &img_mem_tabs_main, 0, LANG_ID(1940, "Main Memory"), LANG_ID(1941, "Storage Memory") },
    { &img_mem_tabs_smem, 0, LANG_ID(1940, "Main Memory"), LANG_ID(1941, "Storage Memory") },
    { &img_ps_tabs, 0, "Probability", "Setup" }, { &img_ps_tabs, 1, "Setup", "Result" }, { &img_ps_tabs, 2, "Setup", "Result" },
    { &img_recur_tabs, 0, "Sequence", "Table" }, { &img_recur_tabs, 1, "Sequence", "Table" },
    { &img_sheet_tabs, 0, "Spreadsheet", "Setup" }, { &img_sheet_tabs, 1, "Setup", NULL }, { &img_sheet_tabs, 2, "Setup", "Results" },
    { &img_stat_tabs, 0, LANG_ID(943, "List Editor"), "Setup" }, { &img_stat_tabs, 1, "Setup", "Results" },
    { &img_stat_tabs, 2, "Setup", "Results" }, { &img_stat_tabs, 3, "Setup", "Graph" }, { &img_stat_tabs, 4, "Setup", "Results" },
    { &img_stat_tabs, 5, "Graph", "Results" }, { &img_stat_tabs, 6, "Graph", "Results" }, { &img_stat_tabs, 7, "Setup", "Graph" },
    { &img_stat_tabs, 8, "Results", "Graph" }, { &img_stat_tabs, 9, "Graph", "Results" },
};

static int raw_width(osfont_t f, char const *s) { return os_text_raw_width(f, s); }
static char const *plain(char const *en)        /* without LANG_ID's mark */
{
    if(*en != LANG_MARK) return en;
    return strchr(en + 1, LANG_MARK) + 1;
}

/* The word en at x0 (its text line at y) in a picture just drawn: replaced, centred on cx (cx < 0: from x0 on) */
void lang_word(int x0, int y, int cx, osfont_t f, char const *en, uint16_t bg, uint16_t fg)
{
    char const *t = lang_find(en), *e = plain(en);
    if(!strcmp(t, e)) return;
    int w = raw_width(f, e);
    drect(x0, y + (f == OSF_MENU), x0 + w, y + (f == OSF_MENU ? 17 : 15), bg);
    os_text_raw(cx < 0 ? x0 : cx - raw_width(f, t) / 2, y, f, fg, t);
}

/* A tab's word, centred on x, on a bar's 23 rows from y */
static void tab_word(int x, int y, char const *en)
{
    int x0 = x - raw_width(OSF_MENU, plain(en)) / 2;
    if(y < 0 || y + 22 > DHEIGHT) return;
    uint16_t bg = gint_vram[DWIDTH * (y + 11) + x0 - 4];
    lang_word(x0, y + TAB_Y, x, OSF_MENU, en, bg, bg == OS_BLACK ? OS_WHITE : OS_BLACK);
}

void lang_strip(int y, bopti_image_t const *img, int top, int h)
{
    if(h != 23) return;
    for(unsigned i = 0; i < sizeof tabs / sizeof *tabs; i++)
        if(tabs[i].img == img && tabs[i].row * 23 == top) {
            tab_word(FR_X + 108, FR_Y + y, tabs[i].l);
            if(tabs[i].r) tab_word(FR_X + 274, FR_Y + y, tabs[i].r);
            return;
        }
}

/* A button (a pill, white with a black line or black) with its English word, in the w x h pixels at x, y: as wide as
   the language's word, its right end where it was */
void lang_button(int x, int y, int w, int h, char const *en)
{
    char const *t = lang_find(en);
    en = plain(en);
    if(!strcmp(t, en) || y < 0 || y + h > DHEIGHT || x + w > DWIDTH) return;
    uint16_t *mid = gint_vram + DWIDTH * (y + h / 2);
    int l = x, r = x + w - 1;
    while(l < r && mid[l] == OS_WHITE) l++;
    while(r > l && mid[r] == OS_WHITE) r--;
    int we = raw_width(OSF_MENU, en), wt = raw_width(OSF_MENU, t), pad = (r - l + 1 - we) / 2, nl = l - (wt - we);
    if(pad < 4 || nl < 0) return;
    bool lit = mid[l + 3] == OS_BLACK;
    enum { CAP = 9 };
    for(int j = 0; j < h; j++) {
        uint16_t *p = gint_vram + DWIDTH * (y + j), cap[CAP], line = p[l + CAP];
        memcpy(cap, p + l, sizeof cap);
        if(j > 2 && j < h - 3) line = lit ? OS_BLACK : OS_WHITE;        /* (not a stroke of the word) */
        for(int i = l < nl ? l : nl; i <= r - CAP; i++) p[i] = i < nl ? OS_WHITE : i < nl + CAP ? cap[i - nl] : line;
    }
    os_text_raw(nl + pad, y + BUTTON_Y, OSF_MENU, lit ? OS_WHITE : OS_BLACK, t);
}

extern bopti_image_t img_dist_execute, img_eq_execute, img_recur_execute, img_eq_continue, img_gt_buttons,
    img_gt_buttons_draw, img_gt_buttons_table, img_gt_header, img_gt_header_sel, img_home_sel, img_home_lit, img_home_u0, img_home_u1,
    img_home_u2, img_statusbar_home, img_sys_lang_art, img_calc_status, img_calc_status_deg, img_calc_status_gra,
    img_status_list, img_stat_status, img_sheet_status, img_dist_status_full, img_dist_status_res, img_gt_status_trace,
    img_gt_status_select;

void lang_picture(int x, int y, bopti_image_t const *img, int left, int top, int w, int h)
{
    if(img == &img_recur_tabs && w > 300) { lang_strip(y - FR_Y, img, top, h); return; }
    if(img == &img_dist_execute || img == &img_eq_execute || img == &img_recur_execute) { lang_button(x, y, w, h, "Execute"); return; }
    if(img == &img_eq_continue) { lang_button(x, y, w, h, "Continue"); return; }
    if(img == &img_gt_buttons || img == &img_gt_buttons_draw || img == &img_gt_buttons_table) {
        lang_button(x, y, w, 24, "Draw Graph");
        lang_button(x, y + 24, w, 23, "Display Table");
        return;
    }
    if(img == &img_sys_lang_art) {
        int cx = x + 109;
        lang_word(cx - raw_width(OSF_MENU, "Hello") / 2, y + 17, cx, OSF_MENU, "Hello", gint_vram[DWIDTH * (y + 25) + cx - 30], OS_BLACK);
        return;
    }
    if(h == 64 && (img == &img_home_sel || img == &img_home_lit || img == &img_home_u0 || img == &img_home_u1 || img == &img_home_u2)) {
        int i = left / w + (img == &img_home_u1 ? 8 : img == &img_home_u2 ? 16 : 0);
        char const *t = i < APP_COUNT ? lang_find(app_names[i]) : NULL;
        if(!t || t == app_names[i]) return;
        drect(x, y + 45, x + w - 1, y + 60, OS_WHITE);
        os_text_raw(x + w / 2 - (raw_width(OSF_NARROW, t) + 1) / 2, y + 45, OSF_NARROW, OS_BLACK, t);
        return;
    }
    if(img == &img_statusbar_home) {        /* (Full Screen draws the title's part, 130 on, again in the middle) */
        if(left == (os_full_screen ? 130 : 0)) lang_word(x + 170 - left, y + BAR_Y + 3, x + 192 - left, OSF_MENU, "HOME", OS_BLACK, OS_WHITE);
        return;
    }
    /* what follows has its words by the left edge of the whole picture's first columns */
    if(left) return;
    if(img == &img_gt_header || img == &img_gt_header_sel) {
        if(w < 300 || h != 25) return;
        uint16_t bg = img == &img_gt_header ? OS_WHITE : OS_BLACK, fg = bg ^ 0xffff;
        /* "Type", then its colon and the letter after it, as far from the word as they were */
        int we = raw_width(OSF_MENU, "Type"), less = we - raw_width(OSF_MENU, lang_find("Type"));
        lang_word(x + 6, y + HEAD_Y, -1, OSF_MENU, "Type", bg, fg);
        for(int j = 1; less > 0 && j < h - 1; j++) {
            uint16_t *p = gint_vram + DWIDTH * (y + j) + x + 6 + we;
            memmove(p - less, p, 60 * sizeof *p);
        }
        lang_word(x + 199, y + HEAD_Y, -1, OSF_MENU, "Viewing Setup", bg, fg);
        return;
    }
    if(img == &img_dist_status_full || img == &img_dist_status_res)
        lang_word(x + 39, y + BAR_Y + 1, -1, OSF_MENU, "[TOOLS][OK]: Edit/View Value", OS_BLACK, OS_WHITE);
    else if(img == &img_gt_status_trace) lang_word(x + 40, y + BAR_Y, -1, OSF_MENU, "[OK]: Show coordinates", OS_BLACK, OS_WHITE);
    else if(img == &img_gt_status_select && w > 300)       /* (its first columns alone: another text follows, gt_status_prompt) */
        lang_word(x + 40, y + BAR_Y, -1, OSF_MENU, "[\xe6\x92]/[\xe6\x93]: Select graph", OS_BLACK, OS_WHITE);
    else if(img == &img_sheet_status && top == 46) lang_word(x + 39, y + BAR_Y + 1, -1, OSF_MENU, "[OK]: Paste", OS_BLACK, OS_WHITE);
    else if(lang_cur == LANG_FR && (img == &img_calc_status || img == &img_calc_status_deg || img == &img_calc_status_gra
            || img == &img_status_list || img == &img_stat_status || img == &img_sheet_status)) {
        /* the bar's "Real": the one mode word the OS changes, and only in French */
        x += 208;
        for(int j = 8; j < 19; j++) {       /* the "e" again over the "a", and its accent */
            uint16_t *p = gint_vram + DWIDTH * (y + j) + x;
            memcpy(p + 7, p, 6 * sizeof *p);
        }
        drect(x + 3, y + 5, x + 4, y + 5, OS_WHITE);
        drect(x + 2, y + 6, x + 4, y + 6, OS_WHITE);
        drect(x + 2, y + 7, x + 3, y + 7, OS_WHITE);
    }
}

//--- Search -------------------------------------------------------------------------------

void lang_fold(char *out, int size, char const *s)
{
    static char const plain[] = "?aaaaaaaceeeeiiiiinoooooouuuu";       /* codes 01 to 1C of the pages E5 and E6 */
    int n = 0;
    while(*s && n < size - 1) {
        uint8_t c = (uint8_t)*s++;
        if((c == 0xE5 || c == 0xE6) && *s) {
            uint8_t d = (uint8_t)*s++;
            c = d >= 1 && d <= 0x1C ? (uint8_t)plain[d] : d == 0x1F ? 's' : d == 0x20 ? 'y' : d == 0x25 ? 'o' : ' ';
        } else if(c == VI_LEAD && *s) {
            unsigned d = (uint8_t)*s++ - (unsigned)VI_FIRST;
            c = d < VI_ALL ? (uint8_t)vi_letter[d].base : ' ';
        }
        out[n++] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : (char)c;
    }
    out[n] = 0;
}
