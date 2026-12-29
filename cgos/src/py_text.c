/* CG100+ (V110PYTHON): the Python app's text (python.h). Measured on OS 02.20 in the emulator (tests/v101python_ref).
   Casio's own words, badges and module texts are read from the OS image in flash, as its fonts are: none is in here. */
#include "python.h"
#include "osfont.h"
#include "os.h"
#include "math2d.h"
#include "cudb.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef M2_HOST
extern uint8_t const *m2_os;
#define OS_AT(a) (m2_os + ((a) - 0x80000000u))
#else
#define OS_AT(a) ((uint8_t const *)(a))
#endif

//--- the colours ----------------------------------------------------------------------------

/* (measured: black, 0 0 192, 0 0 248, 0 192 192, 192 0 0, 0 192 0, 192 192 0, 248 0 248) */
uint16_t const py_ink[] = { 0x0000, 0x0018, 0x001f, 0x0618, 0xc000, 0x0600, 0xc600, 0xf81f };

/* the words shown in blue: Python's own and the built-in names (measured name by name; async, await, quit, vars and the
   other built-ins of a computer's Python are not) */
static char const words[] =
    " False None True __debug__ and as assert break class continue def del elif else except finally for from global if"
    " import in is lambda nonlocal not or pass raise return try while with yield"
    " __build_class__ __import__ __name__ abs all any bin bool bytearray bytes callable chr classmethod compile complex"
    " delattr dict dir divmod enumerate eval exec exit filter float format frozenset getattr globals hasattr hash hex id"
    " input int isinstance issubclass iter len list locals map max memoryview min next object oct open ord pow print"
    " property range repr reversed round set setattr slice sorted staticmethod str sum super tuple type zip"
    " Ellipsis NotImplemented BaseException Exception ArithmeticError AssertionError AttributeError EOFError"
    " GeneratorExit ImportError IndentationError IndexError KeyboardInterrupt KeyError LookupError MemoryError NameError"
    " NotImplementedError OSError OverflowError RuntimeError StopIteration SyntaxError SystemExit TypeError ValueError"
    " ZeroDivisionError UnicodeError ";

static bool in_words(char const *s, int n)
{
    if(n > 20) return false;
    for(char const *p = words; (p = strchr(p, ' ')) && p[1]; p++)
        if(!strncmp(p + 1, s, n) && p[n + 1] == ' ') return true;
    return false;
}
static bool id1(char c) { return isalpha((unsigned char)c) || c == '_'; }
static bool idc(char c) { return isalnum((unsigned char)c) || c == '_'; }
static bool digits(char const **p, char const *e, int base)
{
    char const *q = *p;
    while(q < e && (base == 16 ? isxdigit((unsigned char)*q) : *q >= '0' && *q < '0' + base)) q++;
    bool any = q > *p;
    *p = q;
    return any;
}
static bool number(char const *s, int n)
{
    char const *p = s, *e = s + n;
    if(n > 2 && *s == '0' && !isdigit((unsigned char)s[1]) && strchr("xXoObB", s[1])) {
        int b = tolower((unsigned char)s[1]);
        p += 2;
        return digits(&p, e, b == 'x' ? 16 : b == 'o' ? 8 : 2) && p == e;
    }
    bool a = digits(&p, e, 10);
    if(p < e && *p == '.') { p++; a |= digits(&p, e, 10); }
    if(!a) return false;
    if(p < e && (*p == 'e' || *p == 'E')) {
        p++;
        if(p < e && (*p == '+' || *p == '-')) p++;
        if(!digits(&p, e, 10)) return false;
    }
    if(p < e && (*p == 'j' || *p == 'J')) p++;
    return p == e;
}

/* a string's text from i (after its quotes): to its end, or the line's */
static int in_string(char const *s, int n, int i, int *state)
{
    char q = *state & 1 ? '\'' : '"';
    bool three = *state <= 2;
    while(i < n) {
        if(s[i] == '\\') { if(i + 1 >= n) return n; i += 2; continue; }
        if(s[i] == q && (!three || (i + 2 < n && s[i + 1] == q && s[i + 2] == q))) { *state = 0; return i + (three ? 3 : 1); }
        i++;
    }
    if(!three) *state = 0;              /* (a backslash at the end carries it on: returned above) */
    return n;
}

int py_colour(char const *s, int n, int state, uint8_t *col)
{
    int i = 0, named = PC_TEXT;         /* named: the name after def or class */
    memset(col, PC_TEXT, n);
    while(i < n) {
        if(state) {
            int c = state == 2 ? PC_TRIPLE : PC_STRING, j = in_string(s, n, i, &state);
            memset(col + i, c, j - i);
            i = j;
            continue;
        }
        char c = s[i];
        if(c == ' ' || c == '\t') { i++; continue; }
        int j = i;
        if(c == '#') { memset(col + i, PC_COMMENT, n - i); return 0; }
        if(id1(c)) {
            while(j < n && idc(s[j])) j++;
            int w = j - i;
            bool prefix = j < n && (s[j] == '"' || s[j] == '\'') && ((w == 1 && strchr("bBrRuU", c))
                || (w == 2 && ((strchr("bB", c) && strchr("rR", s[i + 1])) || (strchr("rR", c) && strchr("bB", s[i + 1])))));
            if(!prefix) {
                int k = named != PC_TEXT ? named : in_words(s + i, w) ? PC_WORD : PC_TEXT;
                memset(col + i, k, w);
                named = named != PC_TEXT ? PC_TEXT : w == 3 && !strncmp(s + i, "def", 3) ? PC_NUMBER
                    : w == 5 && !strncmp(s + i, "class", 5) ? PC_CLASS : PC_TEXT;
                i = j;
                continue;
            }
            c = s[j];
        }
        named = PC_TEXT;
        if(c == '"' || c == '\'') {
            bool three = j + 2 < n && s[j + 1] == c && s[j + 2] == c;
            state = (three ? 1 : 3) + (c == '"');
            int e = j + (three ? 3 : 1);
            memset(col + i, state == 2 ? PC_TRIPLE : PC_STRING, e - i);
            i = e;
            if(i >= n && !three) state = 0;
            continue;
        }
        if(isdigit((unsigned char)c) || (c == '.' && i + 1 < n && isdigit((unsigned char)s[i + 1]))) {
            bool hex = c == '0' && i + 1 < n && (s[i + 1] | 32) == 'x';
            while(j < n && (idc(s[j]) || s[j] == '.' || ((s[j] == '+' || s[j] == '-') && !hex && (s[j - 1] | 32) == 'e' && j > i))) j++;
            memset(col + i, number(s + i, j - i) ? PC_NUMBER : PC_TEXT, j - i);
            i = j;
            continue;
        }
        col[i++] = strchr("()[]{}:;,.=+-*/<>!%&|^~@`\\", c) ? PC_OP : PC_TEXT;
    }
    return state;
}

//--- the OS's own things --------------------------------------------------------------------

/* The Editor's font: 18 rows of 2 bytes a character, by its code */
void py_char(int x, int y, uint16_t c, unsigned ch)
{
    if(ch <= ' ' || ch > '~') return;
    uint8_t const *g = OS_AT(os_rom(0x804ae804u + 36 * ch));
    int w = FR_W - x < 16 ? FR_W - x : 16;
    if(w <= 0) return;
    for(int r = 0; r < PY_ROW; r++, g += 2) {
        unsigned bits = (g[0] << 8 | g[1]) & 0xffff;
        uint16_t *p = gint_vram + DWIDTH * (FR_Y + y + r) + FR_X + x;
        for(int i = 0; bits && i < w; i++, bits = (bits << 1) & 0xffff) if(bits & 0x8000) p[i] = c;
    }
}

int py_step(char const *s, int n)
{
    char o[4];
    int k;
    return n < 2 || !os_extras || (uint8_t)s[1] < 0x80 ? 1 : cudb_next(s, n, o, &k);
}
/* a character's columns: 1, or the letters it is shown with (0: a mark on nothing) */
static int wide(char const *s, int n, char o[4], int *len)
{
    int k = 1, w = 0;
    *len = 1;
    if(!os_extras || (uint8_t)*s < ' ' || ((uint8_t)*s < 0x7f && (n < 2 || (uint8_t)s[1] < 0x80))) { o[0] = *s; o[1] = 0; return 1; }
    *len = cudb_next(s, n, o, &k);
    o[k] = 0;
    for(int i = 0; i < k; i += cudb_char_len(o + i)) w++;
    return w;
}
int py_columns(char const *s, int n)
{
    int w = 0;
    char o[4];
    for(int i = 0, l; i < n; i += l) w += wide(s + i, n - i, o, &l);
    return w;
}
int py_place(char const *s, int n, int col)
{
    int i = 0, l;
    char o[4];
    while(i < n && col > 0) { col -= wide(s + i, n - i, o, &l); i += l; }
    return i;
}
int py_back(char const *s, int at)
{
    int a = at - 1, n;
    if(!os_extras || at < 2 || (uint8_t)s[a] < 0x80) return 1;
    while(a > 0 && (uint8_t)s[a] >= 0x80) a--;
    while(a + (n = py_step(s + a, at - a)) < at) a += n;
    return at - a;
}
int py_put(int x, int y, uint16_t c, char const *s, int n)
{
    char o[4];
    int len, w = wide(s, n, o, &len), x0;
    if(w == 1 && !o[1] && (uint8_t)*o < 0x7f) { py_char(x, y, c, (uint8_t)*o); return 1; }
    if(!os_extras) return 1;
    for(int i = 0, l; o[i]; i += l, x += PY_COL) {
        l = cudb_char_len(o + i);
        char one[3] = { o[i], l == 2 ? o[i + 1] : 0, 0 };
        uint16_t code = l == 2 ? (uint16_t)((uint8_t)o[i] << 8 | (uint8_t)o[i + 1]) : (uint8_t)o[i];
        if(x + PY_COL > FR_W) break;
        /* (the Editor's font is Calculate's small one; what that has not: the menus') */
        if(m2_small_ink(code, &x0)) m2_small_char(x, y, code, c);
        else os_text_raw(FR_X + x, FR_Y + y, OSF_MENU, c, one);
    }
    return w;
}

#define WORDS     os_rom(0x806f6a44u)   /* OS 02.20's place (02.00 has the same table lower: osfont.c); 293 rows of five words: before, after, where it is listed, label, label in All */
#define WORDS_N   293
static uint32_t rd32(uint32_t a) { uint8_t const *p = OS_AT(a); return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static char const *rd_str(uint32_t a) { return a >= 0x80000000u && a < 0x81ff0000u ? (char const *)OS_AT(a) : ""; }

/* PY129: what the + 's Python has and Casio's list has not: a module, and its words as the list shows them: "name(,)"
   types "name(" before the cursor and ",)" after it. (open() and what an open file does are with os. Those of math and
   random are in Casio's lists of these, and with os's and time's among the suggestions while one types; the others are
   suggested only after a . or from here: "st" stays str.) */
static struct { uint32_t mask; char const *module, *words; } const own[] = {
    { PW_MATH | PW_ALL, NULL, "cbrt() comb(,) degrees() dist(,) factorial() fsum() gcd(,) hypot(,) isclose(,) lcm(,) log10() log2() perm(,) prod() radians() trunc()" },
    { PW_RANDOM | PW_ALL, NULL, "choices() gauss(,) sample(,) shuffle()" },
    { PW_OS | PW_ALL, "os", ".close() chdir() getcwd() listdir() makedirs() mkdir() open(,) path.exists() .read() .readline() .readlines() remove() rename(,) replace(,) rmdir() stat() walk() .write()" },
    { PW_TIME | PW_ALL, "time", "asctime() ctime() localtime() monotonic() perf_counter() sleep() sleep_ms() strftime() ticks_diff(,) ticks_ms() time()" },
    { PW_ARRAY, "array", "array(,)" },
    { PW_BINASCII, "binascii", "a2b_base64() b2a_base64() hexlify() unhexlify()" },
    { PW_CMATH, "cmath", "cos() exp() log() phase() polar() rect(,) sin() sqrt()" },
    { PW_COLLECTIONS, "collections", ".appendleft() deque(,) namedtuple(,) OrderedDict() .popleft()" },
    { PW_DATETIME, "datetime", "date(,,) date.today() datetime(,,) datetime.now() .days .isoformat() .strftime() timedelta() .total_seconds() .weekday()" },
    { PW_ERRNO, "errno", "EEXIST ENOENT ENOSPC errorcode" },
    { PW_FRACTIONS, "fractions", ".denominator Fraction(,) .limit_denominator() .numerator" },
    { PW_FUNCTOOLS, "functools", "cache cmp_to_key() lru_cache() partial(,) reduce(,)" },
    { PW_GC, "gc", "collect() mem_alloc() mem_free()" },
    { PW_HEAPQ, "heapq", "heapify() heappop() heappush(,)" },
    { PW_IO, "io", "BytesIO() .getvalue() .seek() StringIO()" },
    { PW_ITERTOOLS, "itertools", "accumulate() chain(,) combinations(,) count() cycle() groupby() islice(,) pairwise() permutations() product(,) repeat() takewhile(,) zip_longest(,)" },
    { PW_JSON, "json", "dump(,) dumps() JSONDecodeError load() loads()" },
    { PW_RE, "re", "compile() findall(,) .group() .groups() match(,) search(,) split(,) sub(,,)" },
    { PW_STATISTICS, "statistics", ".cdf() correlation(,) .inv_cdf() linear_regression(,) mean() median() mode() multimode() NormalDist(,) .pdf() pstdev() pvariance() quantiles() stdev() variance()" },
    { PW_STRING, "string", "ascii_letters ascii_lowercase ascii_uppercase capwords() digits punctuation" },
    { PW_STRUCT, "struct", "calcsize() pack(,) unpack(,)" },
    { PW_SYS, "sys", "exit() maxsize path stdout version" },
};
static int words_n(void);
static bool rom_word(int i, py_word_t *w);
static py_word_t *mine;                 /* own[]'s words, on the heap from the first look on */
static short *place;                    /* the row of both lists as one: Casio's i, or -1 - mine's */
static int n_mine, cap_mine;
/* by letter; Casio's word first where they are alike */
static int order_of(char const *a, char const *b)
{
    if(*a == '.') a++;
    if(*b == '.') b++;
    for(; ; a++, b++) {
        int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);
        if(x != y || !x) return x - y;
    }
}
static void add_mine(uint32_t mask, char const *all, int n, char const *pre, int np)
{
    char *t = n_mine < cap_mine ? malloc(n + np + 2) : NULL;
    if(!t) return;
    memcpy(t, all, n);
    t[n] = 0;
    memcpy(t + n + 1, pre, np);
    t[n + 1 + np] = 0;
    py_word_t w = { t + n + 1, np < n ? t + np : t + n, *t == '.' ? t + 1 : t, t, mask };
    int k = n_mine++;
    for(; k > 0 && order_of(mine[k - 1].all, t) > 0; k--) mine[k] = mine[k - 1];
    mine[k] = w;
}
static void make_mine(void)
{
    int n = words_n(), r = 0, k = 0;
    cap_mine = 0;                       /* (counted: a number that was too small left out sys, the last) */
    for(unsigned i = 0; i < sizeof own / sizeof *own; i++) {
        cap_mine += 5;                  /* import, from, "sys.", with open:, the first word */
        for(char const *s = own[i].words; *s; s++) cap_mine += *s == ' ';
    }
    mine = malloc(cap_mine * sizeof *mine);
    place = malloc((n + cap_mine) * sizeof *place);
    if(!mine || !place) { free(mine); free(place); mine = NULL; place = NULL; return; }
    for(unsigned i = 0; i < sizeof own / sizeof *own; i++) {
        uint32_t m = own[i].mask;
        char t[40];
        if(own[i].module) {
            uint32_t q = m & ~PW_ALL;
            snprintf(t, sizeof t, "from %s import *", own[i].module);
            add_mine(q, t, strlen(t), t, strlen(t));
            snprintf(t, sizeof t, "import %s", own[i].module);
            add_mine(q, t, strlen(t), t, strlen(t));
            snprintf(t, sizeof t, "%s.", own[i].module);
            add_mine(q, t, strlen(t), t, strlen(t));
            if(m & PW_OS) add_mine(q, "with open:", 10, "with open(", 10);
        }
        for(char const *s = own[i].words; *s; s += *s == ' ') {
            int len = (int)strcspn(s, " "), b = (int)strcspn(s, "( ");
            bool had = false;
            py_word_t w;
            if(m & (PW_MATH | PW_RANDOM)) for(int j = 0; j < n && !had; j++)
                had = rom_word(j, &w) && w.mask & m & ~PW_ALL && !strncmp(w.pre, s, b < len ? b + 1 : len);
            if(!had) add_mine(m, s, len, s, b < len ? b + 1 : len);
            s += len;
        }
    }
    py_word_t w;
    for(int i = 0; i < n + n_mine; i++) {
        /* (Casio's letters end with the row before the signs: +) */
        bool rom = r < n && (k >= n_mine || (rom_word(r, &w) && *w.all && *w.all != '+' && order_of(w.all, mine[k].all) <= 0));
        place[i] = (short)(rom ? r++ : -1 - k++);
    }
}
void py_words_free(void)
{
    while(n_mine) free((char *)mine[--n_mine].all);
    free(mine);
    free(place);
    mine = NULL;
    place = NULL;
}
int py_words(void)
{
    int n = words_n();
    if(n && os_extras && !place) make_mine();
    return n && os_extras && place ? n + n_mine : n;
}
bool py_word(int i, py_word_t *w)
{
    int n = py_words();
    if(i < 0 || i >= n) return false;
    if(!os_extras || !place) return rom_word(i, w);
    if(place[i] >= 0) return rom_word(place[i], w);
    *w = mine[-1 - place[i]];
    if(!strcmp(w->all, "with open:")) w->post = ") as f:\r";
    return true;
}

static int words_n(void)
{
    static int n = -1;
    if(n < 0) {
        n = 0;
        uint8_t const *v = OS_AT(0x80020020u);
        if((!memcmp(v, "02.20.0000", 10) || !memcmp(v, "02.00.0000", 10)) && !strcmp(rd_str(rd32(WORDS)), "abs(")) n = WORDS_N;
    }
    return n;
}
static bool rom_word(int i, py_word_t *w)
{
    if(i < 0 || i >= words_n()) return false;
    uint32_t a = WORDS + 20 * i;
    *w = (py_word_t){ rd_str(rd32(a)), rd_str(rd32(a + 4)), rd_str(rd32(a + 12)), rd_str(rd32(a + 16)), rd32(a + 8) };
    return true;
}

char const *py_rom_file(char const *name, int *n)
{
    uint32_t a = !strcmp(name, "turtle.py") ? 0x80701d8cu : !strcmp(name, "matplotlib\\pyplot.py") || !strcmp(name, "matplotlib/pyplot.py") ? 0x807042a3u : 0;
    if(a) a = os_rom(a);
    if(!a || !py_words() || memcmp(OS_AT(a), "import casioplot", 16)) return NULL;
    *n = (int)strlen((char const *)OS_AT(a));
    return (char const *)OS_AT(a);
}

//--- VARIABLE -------------------------------------------------------------------------------

/* (measured) What starts a line: a def's name with a comma less than its parameters, "x=", "x+=", "x,y=" (the first
   of "x=y=4"); no name that starts with _, no line with a ;, each name once, in the file's order. The caller has seen
   that the file has no syntax error (one: the OS's list is empty) */
static int add(char (*out)[40], int k, int max, char const *s, int n, int commas)
{
    char t[40];
    if(*s == '_' || k >= max || n > 30) return k;
    if(commas >= 0) {
        if(commas > 38 - n - 2) commas = 38 - n - 2;
        memcpy(t, s, n);
        t[n++] = '(';
        while(commas-- > 0) t[n++] = ',';
        t[n++] = ')';
        t[n] = 0;
    }
    else { memcpy(t, s, n); t[n] = 0; }
    int len = (int)strcspn(t, "(");
    for(int i = 0; i < k; i++) if((int)strcspn(out[i], "(") == len && !strncmp(out[i], t, len)) return k;
    strcpy(out[k], t);
    return k + 1;
}

int py_names(char const *s, int n, char (*out)[40], int max)
{
    static uint8_t col[PY_LINE + 1];
    int k = 0, state = 0;
    for(int a = 0; a < n; ) {
        int e = a;
        while(e < n && s[e] != '\n') e++;
        int l = e - a < PY_LINE ? e - a : PY_LINE, was = state;
        char const *p = s + a, *end = p + l;
        state = py_colour(p, l, state, col);
        a = e + 1;
        if(was || !l || !id1(*p)) continue;
        bool semi = false;
        for(int i = 0; i < l; i++) semi |= p[i] == ';' && col[i] == PC_OP;
        if(semi) continue;
        if(l > 4 && !strncmp(p, "def ", 4)) {
            char const *q = p + 4;
            while(q < end && *q == ' ') q++;
            char const *nm = q;
            while(q < end && idc(*q)) q++;
            int nn = (int)(q - nm), depth = 0, commas = 0;
            /* the parameters may run over more lines */
            for(; q < s + n; q++) {
                if(strchr("([{", *q)) depth++;
                else if(strchr(")]}", *q) && !--depth) break;
                else if(*q == ',' && depth == 1) commas++;
                else if(*q == '*' && q[1] == '*') { commas++; q++; }
            }
            if(nn) k = add(out, k, max, nm, nn, commas);
            continue;
        }
        /* names with commas between them, then = or an operator's = */
        char const *q = p;
        bool ok = true;
        while(1) {
            while(q < end && idc(*q)) q++;
            while(q < end && *q == ' ') q++;
            if(q < end && *q == ',') { q++; while(q < end && *q == ' ') q++; if(q < end && id1(*q)) continue; ok = false; }
            break;
        }
        char const *names_end = q;
        for(int i = 0; i < 2 && q < end && strchr("+-*/%&|^<>@", *q); i++) q++;
        if(!ok || q >= end || *q != '=' || (q + 1 < end && q[1] == '=') || (q == names_end + 1 && strchr("<>", q[-1]))) continue;
        for(char const *t = p; t < names_end; ) {
            char const *u = t;
            while(u < names_end && idc(*u)) u++;
            if(u > t) k = add(out, k, max, t, (int)(u - t), -1);
            t = u > t ? u : t + 1;
        }
    }
    return k;
}
