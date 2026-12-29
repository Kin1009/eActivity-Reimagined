/* CG100+ (V110PYTHON): the Python app (HOME badge D): the Editor, the Shell and their menus, as OS 02.20 has them.
   Everything was measured on OS 02.20 in the emulator (cgos/tests/v101python_ref: the frames and their keys):
   - Editor: 9 rows of 10 px characters after the line numbers, coloured as they are typed; the alpha lock is on when a
     file opens; a word being typed shows the first of Casio's words that starts so (UP, DOWN the next; OK, EXE, RIGHT
     take it); a file has at most 300 lines of 255 characters; EXE and OK start a line with the indent of the one
     before, 2 more after a colon.
   - Shell: Run saves (or not), starts a fresh interpreter and types "from module import *"; the last 200 lines stay;
     UP goes up through them (OK or EXE copies a line to the prompt); AC stops a script.
   - turtle and matplotlib.pyplot are Casio's own files, read from the OS in flash (py_text.c).
   CG100+'s extras: Undo and Redo (SHIFT BACK, SHIFT OK); BACK after an error opens the line that failed. */
#include "apps.h"
#include "python.h"
#include "parts.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_PYTHON 12

extern bopti_image_t img_mod_shift, img_mod_alpha, img_mod_alock, img_mod_clip;
extern bopti_image_t const img_status_list;

#define ED_MAX   (PY_LINES * (PY_LINE + 1) + 4)     /* a file's most bytes */
#define INK_NUM  OS_BLACK
#define GUTTER   0xef7d
#define GHOST    0x8410
#define GREY     0x8c51
#define YELLOW   0xffe0

static bool is_open;                    /* a file is in the Editor */
static bool home;                       /* HOME was pressed */
static bool running;                    /* a script works, or waits at input(): the Shell without its scroll bar */
static enum { T_EDIT, T_SHELL } tab;

//--- SHIFT, ALPHA and what a key types ---------------------------------------------------------

/* (measured) ALPHA: a, A, off; with the lock (on when a file opens, SHIFT ALPHA): a, A, off, each locked */
enum { AL_OFF, AL_LOW, AL_UP, AL_LOCK_LOW, AL_LOCK_UP };
static int alpha;
static bool shift, clip;                /* clip: SHIFT 0, a stretch of the text is being marked */

static char letter(int k)
{
    static uint8_t const keys[28] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS, K_TAN, K_LPAR,
        K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0, K_DOT, K_EXP10 };
    for(int i = 0; i < 28; i++) if(keys[i] == k) return "abcdefghijklmnopqrstuvwxyz \""[i];
    return 0;
}
/* What a key types, the cursor left at the '|' (NULL: nothing) */
static char const *typed(int k, bool sh)
{
    static struct { uint8_t k; char const *plain, *shifted; } const t[] = {
        { K_0, "0", NULL }, { K_1, "1", NULL }, { K_2, "2", NULL }, { K_3, "3", NULL }, { K_4, "4", "[" }, { K_5, "5", "]" },
        { K_6, "6", NULL }, { K_7, "7", "pi" }, { K_8, "8", NULL }, { K_9, "9", "1j" }, { K_DOT, ".", NULL },
        { K_EXP10, "*10**", NULL }, { K_PLUS, "+", NULL }, { K_MINUS, "-", NULL }, { K_MUL, "*", NULL }, { K_DIV, "/", NULL },
        { K_LPAR, "(", "=" }, { K_RPAR, ")", NULL }, { K_COMMA, ",", ":" }, { K_XTT, "x", NULL }, { K_SQUARE, "**2", "log10(|)" },
        { K_POW, "**", NULL }, { K_SQRT, "sqrt(|)", NULL }, { K_EXP, "exp(|)", "log(|)" }, { K_SIN, "sin(|)", "asin(|)" },
        { K_COS, "cos(|)", "acos(|)" }, { K_TAN, "tan(|)", "atan(|)" },
    };
    if(sh && os_extras && (k == K_6 || k == K_MUL)) return k == K_6 ? "{" : "}";     /* CG100+ */
    for(unsigned i = 0; i < sizeof t / sizeof *t; i++) if(t[i].k == k) return sh ? t[i].shifted : t[i].plain;
    return NULL;
}

/* SHIFT and ALPHA: true, the key was one of them */
static bool modifier(int k)
{
    if(k == K_SHIFT) { shift = !shift; if(shift) alpha = AL_OFF; return true; }
    if(k != K_ALPHA) return false;
    static uint8_t const next[] = { AL_LOW, AL_UP, AL_OFF, AL_LOCK_UP, AL_OFF };
    alpha = shift ? AL_LOCK_LOW : next[alpha];
    shift = false;
    return true;
}

/* V200CATBACK: a key held types on with the ALPHA or SHIFT it was pressed with */
static void mod_again(int k)
{
    static bool sh;
    static uint8_t al;
    if(os_type_again()) { shift = sh; alpha = al; }
    else if(k != K_SHIFT && k != K_ALPHA) { sh = shift; al = alpha; }
}

static void mod_icon(void)
{
    bopti_image_t const *img = shift ? &img_mod_shift : clip ? &img_mod_clip : alpha == AL_LOW || alpha == AL_UP ? &img_mod_alpha
        : alpha ? &img_mod_alock : NULL;
    if(!img) return;
    dsubimage(FR_X + 16, FR_Y, img, 0, 0, 23, 23, DIMAGE_NONE);
    if(!shift && !clip && (alpha == AL_LOW || alpha == AL_LOCK_LOW)) os_mod_small(alpha == AL_LOCK_LOW);
}

/* The status bar, black: the battery, and in the Editor the file's name */
static char fname[FILE_NAME_MAX + 1];
void py_status(bool names)
{
    os_status(&img_status_list);
    drect(FR_X + 16, FR_Y, FR_X + FR_W - 1, FR_Y + 22, OS_BLACK);
    if(names) os_text_raw(FR_X + 43, FR_Y + 3, OSF_MENU, OS_WHITE, fname);
}

static void scrollbar(int n, int first)
{
    int h = at_bottom(191) - PY_TOP, y0, y1 = PY_TOP + h - 1, x = FR_X + FR_W - 4;       /* (measured: 167 rows) */
    y0 = PY_TOP + h * first / n;
    int e = PY_TOP + h * (first + PY_ROWS) / n - 1;
    if(e < y1) y1 = e;
    drect(x, FR_Y + y0 + 1, x + 2, FR_Y + y1 - 1, OS_BLACK);
    dpixel(x + 1, FR_Y + y0, OS_BLACK);
    dpixel(x + 1, FR_Y + y1, OS_BLACK);
}

/* what runs over the frame's right edge or under its last row is cut */
static void cut(void)
{
    drect(FR_X + at_right(379), FR_Y + PY_TOP, FR_X + at_right(379), FR_Y + at_bottom(192), OS_WHITE);
    if(!os_full_screen) drect(FR_X + FR_W, FR_Y, DWIDTH - 1, FR_Y + FR_H - 1, OS_BLACK);
}

static void draw_cursor(int x, int y, bool over)
{
    int w = over ? 18 : 2;
    m2_blink_mark(x, y, x + w - 1, y + 15);
    drect(FR_X + x, FR_Y + y, FR_X + x + w - 1, FR_Y + y + 15, OS_BLACK);
    m2_blink_drawn();
    if(!over) m2_blink_char(PY_COL);        /* V200CARET */
}

//--- Character Select ---------------------------------------------------------------------------

static char const chars[4][28] = { " ,()[]:;#'\"\\_=!><%|^&~$*+-.", "/?@`{}0123456789ABCDEFGHIJK",
    "LMNOPQRSTUVWXYZabcdefghijkl", "mnopqrstuvwxyz" };
static bool strip;                      /* it is in the tab bar's place */
static int strip_r, strip_c;

static void tabs(void)
{
    /* two tabs with round corners (measured): the lit one white, a white line at the other's end; |< and >| */
    static uint8_t const round[23] = { [18] = 1, 1, 2, 3, 5 }, tip[5] = { 8, 7, 6, 5, 4 };
    int y0 = FR_Y + at_bottom(193), x0 = FR_X, x1 = FR_X + FR_W - 1;
    bool e = tab == T_EDIT;
    drect(x0, y0, x1, y0 + 22, OS_WHITE);
    for(int r = 0; r < 23; r++) {
        int k = round[r], y = y0 + r, l = x0 + 25 + k, z = x1 - 25 - k;
        drect(x0, y, l, y, OS_BLACK);
        drect(z, y, x1, y, OS_BLACK);
        if(r == 22) break;
        /* the other tab, up to its line (which is 1 wide, or as wide as the corner moves on) */
        int in = round[r + 1] > k ? round[r + 1] : k;
        if(e) drect(x0 + 192, y, x1 - 27 - in, y, OS_BLACK);
        else drect(x0 + 27 + in, y, x0 + 191, y, OS_BLACK);
    }
    for(int r = 0; r < 10; r++) {
        int i = r < 5 ? r : 9 - r, y = y0 + 5 + r;
        drect(x0 + 4, y, x0 + 5, y, OS_WHITE);
        drect(x0 + 4 + tip[i] , y, x0 + (i == 4 ? 17 : 4 + tip[i] + (i ? 2 : 1)), y, OS_WHITE);
        drect(x1 - 5, y, x1 - 4, y, OS_WHITE);
        drect(x1 - (i == 4 ? 17 : 4 + tip[i] + (i ? 2 : 1)), y, x1 - 4 - tip[i], y, OS_WHITE);
    }
    os_text(FR_X + 108 - os_text_width(OSF_MENU, "Editor") / 2, y0 + 2, OSF_MENU, e ? OS_BLACK : OS_WHITE, "Editor");
    os_text(FR_X + 274 - os_text_width(OSF_MENU, "Shell") / 2, y0 + 2, OSF_MENU, e ? OS_WHITE : OS_BLACK, "Shell");
    if(!strip) return;
    static uint8_t const in[5] = { 5, 3, 2, 1, 1 };       /* the bar's round corners */
    drect(FR_X, y0, x1, y0 + 22, OS_BLACK);
    if(e) drect(FR_X, y0 - 1, FR_X + 27, y0 - 1, GUTTER);
    for(int r = 0; r < 5; r++) { drect(FR_X, y0 + r, FR_X + in[r] - 1, y0 + r, e ? GUTTER : OS_WHITE); drect(x1 - in[r] + 1, y0 + r, x1, y0 + r, OS_WHITE); }
    for(int i = 0; chars[strip_r][i]; i++) {
        int x = 10 + 13 * i, y = at_bottom(195);
        bool lit = i == strip_c;
        uint16_t c = lit ? OS_BLACK : OS_WHITE;
        if(lit) { drect(FR_X + x, FR_Y + y, FR_X + x + 9, FR_Y + y + 17, OS_WHITE); drect(FR_X + x, FR_Y + y + 19, FR_X + x + 9, FR_Y + y + 19, OS_WHITE); }
        if(chars[strip_r][i] != ' ') py_char(x, y, c, chars[strip_r][i]);
        else {                          /* the OS's sign for a space */
            drect(FR_X + x + 1, FR_Y + y + 13, FR_X + x + 2, FR_Y + y + 16, c);
            drect(FR_X + x + 7, FR_Y + y + 13, FR_X + x + 8, FR_Y + y + 16, c);
            drect(FR_X + x + 1, FR_Y + y + 15, FR_X + x + 8, FR_Y + y + 16, c);
        }
    }
    uint16_t up = strip_r ? 0xfd03 : 0x8281, down = strip_r < 3 ? 0xfd03 : 0x8281;
    for(int r = 0; r < 6; r++) {
        int w = r < 5 ? r + 1 : 5, x = FR_X + at_right(373);
        drect(x - w, y0 + 3 + r, x + w - 1, y0 + 3 + r, up);
        drect(x - w, y0 + 18 - r, x + w - 1, y0 + 18 - r, down);
    }
}

/* a key while it is open: 1 taken, 0 the Editor's or the Shell's own, 'c' + 256: type that character */
static int strip_key(int k)
{
    int n = (int)strlen(chars[strip_r]);
    switch(k) {
    case K_LEFT: strip_c = (strip_c + n - 1) % n; return 1;
    case K_RIGHT: strip_c = (strip_c + 1) % n; return 1;
    case K_UP: case K_DOWN:
        strip_r = (strip_r + (k == K_UP ? 3 : 1)) % 4;
        n = (int)strlen(chars[strip_r]);
        if(strip_c >= n) strip_c = n - 1;
        return 1;
    case K_PGUP: strip_r = strip_c = 0; return 1;
    case K_PGDOWN: strip_r = 3; strip_c = 13; return 1;
    case K_OK: return 256 + (uint8_t)chars[strip_r][strip_c];
    case K_BACK: strip = false; return 1;
    case K_AC: strip = false; return 1;
    case K_TOOLS: case K_CATALOG: case K_VARIABLE: case K_NEXTTAB: case K_PREVTAB: return 1;
    }
    return 0;
}

//--- the file in the Editor -----------------------------------------------------------------------

static char *ed;                        /* its text; lines end with \n */
static int ed_n, cur;                   /* bytes; the cursor */
static int nlines, *start;              /* the lines' first bytes (the last line may be empty) */
static uint8_t *open_str;               /* the string open at each line's start (py_colour) */
static int top, hs;                     /* the first row and column in view */
static int widest;
static bool dirty, over;                /* over: SHIFT DEL, a character typed takes the next one's place */
static int mark;                        /* where the marked stretch started */
static char *clip_text;                 /* the app's clipboard */
static int cand;                        /* the suggestion shown: its place in the list, or -1 */

static void index_lines(void)
{
    static uint8_t col[PY_LINE + 1];
    int st = 0;
    nlines = widest = 0;
    for(int a = 0; ; ) {
        char const *e = memchr(ed + a, '\n', ed_n - a);
        int b = e ? (int)(e - ed) : ed_n;
        start[nlines] = a;
        open_str[nlines++] = st;
        int w = py_columns(ed + a, b - a);
        if(w > widest) widest = w;
        st = py_colour(ed + a, b - a, st, col);
        if(!e) return;
        a = b + 1;
    }
}
static int line_of(int p)
{
    int a = 0, b = nlines - 1;
    while(a < b) { int m = (a + b + 1) / 2; if(start[m] <= p) a = m; else b = m - 1; }
    return a;
}
static int line_len(int l) { return (l + 1 < nlines ? start[l + 1] - 1 : ed_n) - start[l]; }

/* Undo and Redo: what each change took out and put in, the newest last; one key's changes share a number */
typedef struct { int at, out, in, key; } change_t;
#define UNDO_BYTES 32768
static char *undo_buf;
static int undo_n, undo_at;             /* the bytes held; where the changes undone start */
static int key_no;
static bool replaying;
static void undo_note(int at, char const *out, int nout, char const *in, int nin)
{
    if(!os_extras || replaying) return;
    if(!undo_buf && !(undo_buf = malloc(UNDO_BYTES))) return;
    int need = nout + nin + 2 * (int)sizeof(change_t);
    undo_n = undo_at;
    if(need > UNDO_BYTES) { undo_n = undo_at = 0; return; }
    while(undo_n + need > UNDO_BYTES) {             /* the oldest goes */
        change_t c;
        memcpy(&c, undo_buf, sizeof c);
        int l = c.in + c.out + 2 * (int)sizeof c;
        memmove(undo_buf, undo_buf + l, undo_n - l);
        undo_n -= l;
    }
    change_t c = { at, nout, nin, key_no };         /* before and after its bytes: read from both ends */
    char *p = undo_buf + undo_n;
    memcpy(p, &c, sizeof c); p += sizeof c;
    if(nout) memcpy(p, out, nout);
    if(nin) memcpy(p + nout, in, nin);
    memcpy(p + nout + nin, &c, sizeof c);
    undo_at = undo_n += need;
}
static void undo_forget(void) { undo_n = undo_at = 0; }

/* n characters at p in the place of del; false: more than a file may hold, and nothing is changed */
static bool put(int p, int del, char const *s, int n)
{
    /* the lines there would be */
    int l0 = line_of(p), l1 = line_of(p + del), run = p - start[l0], nl = 0;
    for(int i = 0; i < n; i++) {
        if(s[i] == '\n') { if(run > PY_LINE) return false; run = 0; nl++; }
        else run++;
    }
    if(run + start[l1] + line_len(l1) - (p + del) > PY_LINE) return false;
    if(nl > l1 - l0 && nlines + nl - (l1 - l0) > PY_LINES) return false;
    if(ed_n + n - del > ED_MAX) return false;
    undo_note(p, ed + p, del, s, n);
    memmove(ed + p + n, ed + p + del, ed_n - p - del);
    if(n) memcpy(ed + p, s, n);
    ed_n += n - del;
    dirty = true;
    index_lines();
    return true;
}

static void undo(bool redo)
{
    if(!undo_buf) return;
    int key = -1;
    replaying = true;
    while(redo ? undo_at < undo_n : undo_at > 0) {
        change_t c;
        memcpy(&c, undo_buf + undo_at - (redo ? 0 : sizeof c), sizeof c);
        if(key >= 0 && c.key != key) break;
        key = c.key;
        int l = c.in + c.out + 2 * (int)sizeof c;
        char const *b = undo_buf + (redo ? undo_at : undo_at - l) + sizeof c;
        if(redo) { put(c.at, c.out, b + c.out, c.in); cur = c.at + c.in; undo_at += l; }
        else { put(c.at, c.in, b, c.out); cur = c.at + c.out; undo_at -= l; }
    }
    replaying = false;
}

/* EXE's new line: the indent of this one up to the cursor, 2 more after a colon (measured) */
static bool new_line(void)
{
    char t[PY_LINE + 4] = "\n";
    int s = start[line_of(cur)], n = 0;
    while(s + n < cur && ed[s + n] == ' ') n++;
    if(cur > s && ed[cur - 1] == ':') n += 2;
    if(n > PY_LINE) n = PY_LINE;
    memset(t + 1, ' ', n);
    if(!put(cur, 0, t, n + 1)) return false;
    cur += n + 1;
    return true;
}
static bool type_text(char const *s, int n)
{
    int del = 0;
    if(over) for(int i = 0; i < n && cur + del < ed_n && ed[cur + del] != '\n'; i++) del += py_step(ed + cur + del, ed_n - cur - del);
    if(!put(cur, del, s, n)) return false;
    cur += n;
    return true;
}
/* Casio's words: \r a new line as EXE's, \b\b two of its spaces off; the cursor goes between the two halves. All of
   it or nothing (measured) */
static void type_word(char const *pre, char const *post)
{
    int was = cur, key = key_no, at = -1;
    bool ok = true, d = dirty;
    bool o = over;
    char *keep = malloc(ed_n + 1);
    int keep_n = ed_n;
    if(!keep) return;
    memcpy(keep, ed, ed_n);
    int un = undo_n, ua = undo_at;
    for(int half = 0; half < 2 && ok; half++) {
        for(char const *s = half ? post : pre; *s && ok; s++) {
            if(*s == '\r') ok = new_line();
            else if(*s == '\b') { if(cur > 0) ok = put(cur - 1, 1, "", 0); cur--; }
            else ok = type_text(s, 1);
        }
        if(!half) at = cur;
        over = false;                   /* (what follows the cursor is put in) */
    }
    over = o;
    key_no = key;
    if(ok) cur = at;
    else {
        memcpy(ed, keep, keep_n);
        ed_n = keep_n;
        cur = was;
        dirty = d;
        undo_n = un; undo_at = ua;
        index_lines();
    }
    free(keep);
}

//--- the suggestions --------------------------------------------------------------------------------

/* The word before the cursor and the k-th of Casio's words that starts with it; its label or NULL. n: how many there
   are (measured: the table's order; each once; none in a string or a comment, or before a letter) */
static int word_start(void)
{
    int a = cur;
    while(a > 0 && (ed[a - 1] == '_' || (ed[a - 1] >= '0' && ed[a - 1] <= '9') || (ed[a - 1] | 32) - 'a' + 0u < 26u)) a--;
    return a;
}
static bool idch(char c) { return c == '_' || (c >= '0' && c <= '9') || (unsigned)((c | 32) - 'a') < 26; }
static char const *plain_label(char const *l) { return *l == '.' ? l + 1 : l; }
static int suggestion(int k, py_word_t *out)
{
    int a = word_start(), w = cur - a, n = 0, l = line_of(cur);
    if(!w || (ed[a] >= '0' && ed[a] <= '9') || (cur < ed_n && idch(ed[cur]))) return 0;
    uint8_t col[PY_LINE + 1];
    py_colour(ed + start[l], cur - start[l], open_str[l], col);
    int c = col[cur - start[l] - 1];
    if(c == PC_STRING || c == PC_TRIPLE || c == PC_COMMENT) return 0;
    char const *seen[64];
    for(int i = 0; i < py_words() && n < 64; i++) {
        py_word_t t;
        py_word(i, &t);
        if(!(t.mask & PW_ALL) || (t.mask & PW_HIDDEN)) continue;
        char const *s = plain_label(t.label);
        if(strncmp(s, ed + a, w) || (int)strlen(s) <= w) continue;
        bool dup = false;
        for(int j = 0; j < n; j++) dup |= !strcmp(seen[j], s);
        if(dup) continue;
        if(n == k && out) *out = t;
        seen[n++] = s;
    }
    return n;
}
static void suggest(void) { cand = suggestion(0, NULL) ? 0 : -1; }
static bool take_suggestion(void)
{
    py_word_t t;
    int n = suggestion(cand, &t);
    if(cand < 0 || cand >= n) return false;
    char pre[40];
    snprintf(pre, sizeof pre, "%s", *t.pre == '.' ? t.pre + 1 : t.pre);
    int l = strlen(pre);
    if(l && pre[l - 1] == ' ') pre[l - 1] = 0;          /* V110AUDITMATHS (measured): while, not "while " */
    cand = -1;
    type_word(pre + (cur - word_start()), t.post);
    return true;
}

//--- the Editor's screen ----------------------------------------------------------------------------

static int cols(void) { return (FR_W - 34) / PY_COL; }

static void draw_editor(bool with_cursor)
{
    os_clear();
    py_status(true);
    if(with_cursor) mod_icon();
    int l = line_of(cur), c = cur - start[l], w = cols();
    int cc = py_columns(ed + start[l], c);  /* (V200CHARS: c in bytes, cc and hs in columns) */
    if(l < top) top = l;
    if(l >= top + PY_ROWS) top = l - PY_ROWS + 1;
    if(cc < hs) hs = cc;
    if(cc > hs + w - 1) hs = cc - w + 1;
    /* a line runs on past an edge */
    for(int r = 0; r < 15; r++) {
        int k = r < 7 ? 2 * (r + 1) : r == 7 ? 15 : 2 * (15 - r);
        if(hs) drect(FR_X + at_right(313) - k + 1, FR_Y + 3 + r, FR_X + at_right(313), FR_Y + 3 + r, OS_WHITE);
        if(widest - hs >= w) drect(FR_X + at_right(318), FR_Y + 3 + r, FR_X + at_right(318) + k - 1, FR_Y + 3 + r, OS_WHITE);
    }
    drect(FR_X, FR_Y + PY_TOP, FR_X + 27, FR_Y + at_bottom(191), GUTTER);
    int m0 = clip ? (mark < cur ? mark : cur) : -1, m1 = clip ? (mark < cur ? cur : mark) : -1;
    static uint8_t col[PY_LINE + 1];
    for(int r = 0; r <= PY_ROWS; r++) {
        int i = top + r, y = PY_TOP + PY_ROW * r;
        char t[8];
        snprintf(t, sizeof t, "%d", i + 1);
        os_text(FR_X + (i < 9 ? 14 : i < 99 ? 8 : 2), FR_Y + y + 3, OSF_SMALL, INK_NUM, t);
        if(i >= nlines) continue;
        char const *s = ed + start[i];
        int n = line_len(i), x = 30 - PY_COL * hs;
        py_colour(s, n, open_str[i], col);
        char const *ghost = NULL;
        py_word_t t2;
        if(i == l && cand >= 0 && with_cursor && suggestion(cand, &t2) > cand) ghost = plain_label(t2.label) + (cur - word_start());
        if(ghost) for(int j = word_start() - start[i]; j < c; j++) col[j] = PC_TEXT;       /* (measured) */
        if(m0 < m1 && m0 < start[i] + n + (i + 1 < nlines) && m1 > start[i]) {     /* the marked stretch */
            int a = m0 > start[i] ? m0 - start[i] : 0, b = m1 - start[i];
            int xa = x + PY_COL * py_columns(s, a), xb = b > n ? at_right(378) : x + PY_COL * py_columns(s, b) - 1;
            if(xa < 30) xa = 30;
            if(xb > at_right(378)) xb = at_right(378);
            if(xb >= xa) drect(FR_X + xa, FR_Y + y, FR_X + xb, FR_Y + y + PY_ROW - 1, OS_BLACK);
        }
        for(int j = 0, k = 0; j < n; j += py_step(s + j, n - j)) {
            if(ghost && j == c) x += PY_COL * (int)strlen(ghost);
            if(k < hs) { k += py_columns(s + j, py_step(s + j, n - j)); continue; }
            if(x + PY_COL * k > FR_W - 4 - PY_COL) break;     /* (whole characters only, beside the scroll bar) */
            int at = start[i] + j;
            k += py_put(x + PY_COL * k, y, at >= m0 && at < m1 ? OS_WHITE : py_ink[col[j]], s + j, n - j);
        }
        if(ghost) {
            int gx = 30 + PY_COL * (cc - hs), ge = gx + PY_COL * (int)strlen(ghost) - 1;
            for(int j = 0; ghost[j]; j++) py_char(gx + PY_COL * j, y, GHOST, (uint8_t)ghost[j]);
            if(ge >= FR_W) ge = FR_W - 1;
            drect(FR_X + gx, FR_Y + y + 16, FR_X + ge, FR_Y + y + 17, GHOST);
        }
    }
    drect(FR_X, FR_Y + at_bottom(192), FR_X + FR_W - 1, FR_Y + at_bottom(192), OS_WHITE);
    cut();
    scrollbar(nlines, top);
    tabs();
    if(with_cursor && !clip) draw_cursor(30 + PY_COL * (cc - hs), PY_TOP + PY_ROW * (l - top), over);
}
static void editor_behind(void) { bool s = strip; draw_editor(false); strip = s; }

//--- files ------------------------------------------------------------------------------------------

/* A file's text as the Editor holds it: CR LF as LF. NULL: not there; *n -1: over a file's limits */
static char *load_text(char const *name, int *n)
{
    int size = file_size(name);
    if(size < 0) return NULL;
    char *t = malloc(2 * size + 2);         /* (measured: a tab is two spaces) */
    if(!t) return NULL;
    char *in = t + size;
    int got = size ? file_read(name, in, size) : 0, k = 0, line = 0, nl = 0;
    if(got < 0) { free(t); return NULL; }
    bool big = false;
    for(int i = 0; i < got; i++) {
        char c = in[i];
        if(c == '\r' && (i + 1 >= got || in[i + 1] == '\n')) continue;
        if(!c && i == got - 1) continue;            /* (a pad byte) */
        if(c == '\t') { t[k++] = c = ' '; line++; }
        if(c == '\n') { nl++; line = 0; }
        else if(++line > PY_LINE) big = true;
        t[k++] = c;
    }
    if(nl == PY_LINES && k && t[k - 1] == '\n') k--;     /* (measured: 300 lines and a last end of line: 300) */
    t[k] = 0;
    *n = big || nl > PY_LINES ? -1 : k;
    return t;
}
char *py_file_text(char const *name, int *n)
{
    /* the file in the Editor is the one on the calculator (Run has asked) */
    char *t = load_text(name, n);
    if(t && *n < 0) *n = (int)strlen(t);
    return t;
}

/* V200REAL: with the + on, what really failed; Casio's app has one message for all of it */
static void no_memory(void (*behind)(void)) { popup_message(os_extras ? "Not enough memory" : "Memory ERROR", NULL, behind); }

static bool save(void)
{
    int rc = file_write_exact(fname, ed, ed_n);      /* (-101: no memory for it, lib/files.c) */
    if(rc < 0) {
        if(!os_extras) popup_message("Memory ERROR", NULL, editor_behind);
        else if(rc == -101) popup_message("Not saved", "Not enough memory", editor_behind);
        else popup_message3("Not saved", "Storage full, or the", "name is too long.", editor_behind);
        return false;
    }
    dirty = false;
    return true;
}
static void set_text(char const *name, char const *t, int n)
{
    snprintf(fname, sizeof fname, "%s", name);
    if(n) memcpy(ed, t, n);
    ed_n = n;
    cur = top = hs = 0;
    dirty = over = clip = shift = strip = false;
    cand = -1;
    alpha = AL_LOCK_LOW;
    undo_forget();
    index_lines();
}

/* File Name: with the Editor's letters (measured) */
static int name_type(int k)
{
    mod_again(k);
    if(modifier(k)) return -1;
    bool sh = shift;
    shift = false;
    char c = alpha && !sh ? letter(k) : 0;
    if(c) {
        bool up = alpha == AL_UP || alpha == AL_LOCK_UP;
        if(alpha == AL_LOW || alpha == AL_UP) alpha = AL_OFF;
        return c < 'a' || c > 'z' ? 0 : up ? c - 32 : c;
    }
    char const *s = sh ? NULL : typed(k, false);
    return s && !s[1] && *s >= '0' && *s <= '9' ? *s : 0;
}
static int digit_type(int k)
{
    char const *s = typed(k, false);
    return s && !s[1] && *s >= '0' && *s <= '9' ? *s : -1;
}
static void no_icon(void) { }
static bool dialog(char const *label, char *t, int max, int (*type)(int), int x, void (*behind)(void))
{
    popup_filename_type = type;
    popup_filename_icon = type == digit_type ? no_icon : mod_icon;      /* (measured) */
    popup_filename_x = x;
    bool ok = popup_filename(label, t, max, behind);
    popup_filename_type = NULL;
    popup_filename_icon = NULL;
    popup_filename_x = 0;
    return ok;
}
/* .py is added */
static bool ask_name(char *path, int size, void (*behind)(void))
{
    char nm[9] = "";
    alpha = AL_LOCK_LOW;
    if(!dialog("File Name:", nm, 8, name_type, 0, behind)) return false;
    snprintf(path, size, "%s.py", nm);
    return true;
}
/* PY129: a script has written or deleted files: the one in the Editor may be another now. With changes not saved
   the Editor's text stays; a file that is gone, or too long for the Editor, is asked about as one not saved */
static void file_again(void)
{
    py_files_changed = false;
    if(dirty) return;
    int n = 0;
    char *t = load_text(fname, &n);
    if(!t || n < 0) dirty = true;
    else if(n != ed_n || memcmp(t, ed, n)) {
        memcpy(ed, t, n);
        ed_n = n;
        if(cur > n) cur = n;
        if(top) top = 0;
        clip = false;
        cand = -1;
        undo_forget();
        index_lines();
    }
    free(t);
}
static void editor_named(void) { draw_editor(false); mod_icon(); }     /* (measured: this message keeps the icon) */
static bool open_file(char const *name)
{
    int n = 0;
    char *t = load_text(name, &n);
    if(t && n < 0) {
        /* (measured: over 300 lines, or a line over 255 characters) */
        free(t);
        popup_message("Invalid Data Size", NULL, editor_named);
        return false;
    }
    if(!t) file_write_exact(name, "", 0);
    set_text(name, t ? t : "", t ? n : 0);
    free(t);
    return true;
}
static void new_file(void)
{
    char path[FILE_NAME_MAX + 1];
    if(ask_name(path, sizeof path, editor_behind)) open_file(path);
}

/* popup_ask as this app has it (measured: a title of one row 4 lower) */
static int ask(char const *title, char const *const *it, int n, void (*behind)(void))
{
    popup_ask_title_y = strchr(title, '\n') ? 45 : 49;
    popup_ask_stretched = strchr(title, '[') || strchr(title, 'P');    /* (measured: the whole frame but over a list) */
    popup_bar_end = 346;
    popup_ask_letters = !os_extras && *title == '[';    /* (measured: ALPHA is on there: 1 is a letter) */
    int r = popup_ask(title, it, n, behind);
    popup_ask_letters = false;
    popup_ask_title_y = 45;
    popup_ask_stretched = false;
    return r;
}
/* "Save this file?" before what would lose the changes; false: Cancel */
static bool ask_save(void (*behind)(void), int n)
{
    static char const *const yn[] = { "Yes", "No", "Cancel" };
    if(!dirty) return true;
    int r = ask("Save this file?", yn, n, behind);
    if(r == 0) return save();
    return r == 1;
}

#define FILES 100
static char (*names)[FILE_NAME_MAX + 2], (*shown)[FILE_NAME_MAX + 2];
static popitem_t *items;
static int n_files, file_sel;
static char const *list_title;
static bool list_get(void)
{
    file_find_t *f = malloc(FILES * sizeof *f);
    names = malloc(FILES * sizeof *names);
    shown = malloc(FILES * sizeof *shown);
    items = malloc(FILES * sizeof *items);
    n_files = 0;
    if(!f || !names || !shown || !items) { free(f); return false; }
    /* (MPYLOAD: CG100+'s own too: a script mpy-cross has compiled) */
    for(int t = 0; t <= os_extras; t++) for(int i = 0, n = file_find(t ? "*.mpy" : "*.py", f, FILES); i < n && n_files < FILES; i++) if(!f[i].folder) {
        int j = n_files++;
        while(j > 0 && strcmp(names[j - 1] + 1, f[i].name) > 0) { memcpy(names[j], names[j - 1], sizeof *names); j--; }
        names[j][0] = 5;                            /* (the file's icon, popup.c) */
        snprintf(names[j] + 1, sizeof *names - 1, "%s", f[i].name);
    }
    for(int i = 0; i < n_files; i++) {
        /* (the OS lists a long name as longna~1.py; CG100+ in full) */
        char *dot = strrchr(names[i] + 1, '.');
        snprintf(shown[i], sizeof *shown, "%s", names[i]);
        if(!os_extras && dot - names[i] - 1 > 8) {
            int same = 1;
            for(int j = 0; j < i; j++) same += strrchr(names[j], '.') - names[j] - 1 > 8 && !strncmp(names[i] + 1, names[j] + 1, 6);
            snprintf(shown[i] + 7, sizeof *shown - 7, "~%d%s", same, dot);
        }
        items[i] = (popitem_t){ shown[i], NULL, 0 };
    }
    free(f);
    return true;
}
static void list_put(void) { free(names); free(shown); free(items); names = shown = NULL; items = NULL; }
static void list_behind(void)
{
    popup_title_left = popup_whole_frame = true;
    popup_title_more = "";
    popup_draw(list_title, items, n_files, file_sel, editor_behind);
    popup_title_left = popup_whole_frame = false;
    popup_title_more = NULL;
}
static void list_named(void) { list_behind(); mod_icon(); }      /* (measured: the lock's icon stays) */
static int list_run(char const *title)
{
    list_title = title;
    popup_title_left = popup_whole_frame = true;
    popup_title_more = "";
    int r = popup_list(title, items, n_files, file_sel, editor_behind);
    popup_title_left = popup_whole_frame = false;
    popup_title_more = NULL;
    if(r >= 0) file_sel = r;
    return r;
}
static char const *const ok_cancel[] = { "OK", "Cancel" };

static bool run_script(char const *file, bool asked);
static void open_list(void)
{
    char nm[FILE_NAME_MAX + 2] = "";
    file_sel = 0;
    if(list_get()) {
        int r = list_run("Load");
        if(r >= 0) snprintf(nm, sizeof nm, "%s", names[r] + 1);
    }
    list_put();
    char *dot = strrchr(nm, '.');
    if(!dot) return;
    if(!os_extras || (dot[1] | 32) != 'm') { open_file(nm); return; }
    /* an .mpy has no text to show: it runs. An import takes NAME.py before NAME.mpy */
    char py[FILE_NAME_MAX + 2];
    snprintf(py, sizeof py, "%s", nm);
    strcpy(strrchr(py, '.'), ".py");
    if(file_size(py) >= 0) popup_message("The .py file goes first:", py, editor_behind);
    else run_script(nm, true);
}
static void delete_list(void)
{
    file_sel = 0;
    if(list_get()) {
        int r;
        while((r = list_run("Delete")) >= 0) {
            if(!strcmp(names[r] + 1, fname)) { popup_message("The file is open.", NULL, list_behind); break; }
            if(ask("Delete Python file?", ok_cancel, 2, list_behind) == 0) file_delete(names[r] + 1);
            break;
        }
    }
    list_put();
}
static void save_as(void)
{
    static char q[48];
    popitem_t root = { "ROOT", NULL, 0 };
    names = NULL;
    items = &root;
    n_files = 1;
    file_sel = 0;
    char path[FILE_NAME_MAX + 1];
    if(list_run("Save") >= 0 && ask_name(path, sizeof path, list_behind)) {
        snprintf(q, sizeof q, "[%s]\nAlready Exists\nOverwrite OK?", path);
        if(file_size(path) < 0 || ask(q, ok_cancel, 2, list_named) == 0) {
            char was[FILE_NAME_MAX + 1];
            strcpy(was, fname);
            strcpy(fname, path);
            if(!save()) strcpy(fname, was);
            else cur = top = hs = 0;                    /* (measured) */
        }
        alpha = AL_LOCK_LOW;
    }
    items = NULL;
}

//--- the menus ----------------------------------------------------------------------------------------

static void (*screen_behind)(void);     /* the tab under a popup */

static void jump(void)
{
    char t[4] = "";
    if(!dialog("Line Number:", t, 3, digit_type, 270, editor_behind)) return;
    int l = atoi(t) - 1;
    if(l >= nlines) l = nlines - 1;
    if(l < 0) l = 0;
    cur = start[l];
    top = l;                            /* (measured: the line is the first row) */
}
static void delete_all(void)
{
    if(ask("Delete All?", ok_cancel, 2, editor_behind) != 0) return;
    put(0, ed_n, "", 0);
    cur = top = hs = 0;
}

static bool stay(void) { return popup_exit_key == K_BACK || popup_exit_key == K_LEFT; }     /* up one level */
/* false: back to Tools */
static bool file_menu(void)
{
    static popitem_t const it[] = { { "New", NULL, 0 }, { LANG_ID(2267, "Open"), NULL, 0 }, { LANG_ID(2268, "Save"), NULL, 0 }, { "Save As", NULL, 0 }, { "Delete", NULL, 0 } };
    popup_whole_frame = true;
    int r = popup_list("Tools > File", it, 5, 0, editor_behind);
    popup_whole_frame = false;
    if(r < 0) return !stay();
    if(r == 0 && ask_save(editor_behind, 3)) new_file();
    if(r == 1) {
        bool d = dirty;
        if(ask_save(editor_behind, 3)) {
            if(d) cur = top = hs = 0;   /* (measured: the file saved is read again) */
            open_list();
        }
    }
    if(r == 2) save();
    if(r == 3) save_as();
    if(r == 4) delete_list();
    return true;
}
static void strip_open(void) { strip = true; strip_r = strip_c = 0; }
static void editor_tools(void)
{
    static popitem_t const it[] = { { "Character Select", NULL, 0 }, { "File", NULL, POP_CHEVRON }, { "Jump", NULL, 0 }, { "Run", NULL, 0 },
        { "Shell", NULL, 0 }, { "Delete All", NULL, 0 } };
    int r = 0;
    while(1) {
        popup_whole_frame = true;
        r = popup_list("Tools", it, 6, r, editor_behind);
        popup_whole_frame = false;
        if(r != 1) break;
        if(file_menu()) return;
    }
    if(r == 0) strip_open();
    if(r == 2) jump();
    if(r == 3) run_script(fname, false);
    if(r == 4) run_script(NULL, false);
    if(r == 5) delete_all();
}

/* A list with letters in rings for badges, or numbers (popup_list's), and Casio's words in it */
static py_word_t *found;
static int n_found;
static char const *ring_label(int i) { return found[i].all; }
static int first_letter(char const *l) { l = plain_label(l); return (unsigned)((*l | 32) - 'a') < 26 ? (*l | 32) - 'a' : -1; }
/* (measured: the first word of each letter that has no dot: True, not .to_bytes) */
static bool ringed(int i)
{
    int c = first_letter(ring_label(i));
    if(c < 0 || *ring_label(i) == '.') return false;
    for(int j = i - 1; j >= 0; j--) if(*ring_label(j) != '.') return first_letter(ring_label(j)) != c;
    return true;
}
static void cut_art(int i, int y, bool sel);
static void ring_art(int i, int y, bool sel)
{
    cut_art(i, y, sel);
    /* the badge of All's letters with its disc in the row's colour, a ring round it (20 x 20: where each row starts) */
    if(!ringed(i)) return;
    static uint8_t const a[11] = { 7, 5, 4, 3, 2, 1, 1, 0, 0, 0, 0 };
    uint16_t ink = sel ? OS_WHITE : OS_BLACK, bg = sel ? OS_BLACK : OS_WHITE;
    int x0 = OS_X + 43, y0 = OS_Y + y;
    drect(OS_X + 40, y0 - 1, OS_X + 63, y0 + 20, OS_WHITE);
    int let = first_letter(ring_label(i));
    popup_badge(40, y - 1, 10 + let, !sel);
    for(int r = -1; r <= 20; r++) {
        uint16_t *p = gint_vram + DWIDTH * (y0 + r) + OS_X + 40;
        memmove(p + 1, p, 23 * 2);      /* (one column to the right of the disc's) */
        int k = r < 10 ? r : 19 - r, l = k < 0 ? 10 : k ? a[k] : 7, e = k < 0 ? 0 : k ? a[k - 1] - 1 : 9;
        if(e < l) e = l;
        drect(OS_X + 40, y0 + r, x0 + l - 1, y0 + r, bg);
        drect(x0 + 20 - l, y0 + r, OS_X + 63, y0 + r, bg);
        if(k < 0) continue;
        if(k < 4) drect(x0 + e + 1, y0 + r, x0 + 18 - e, y0 + r, bg);      /* (what is left of the disc) */
        else { drect(x0 + e + 1, y0 + r, x0 + 4, y0 + r, bg); drect(x0 + 15, y0 + r, x0 + 18 - e, y0 + r, bg); }
        drect(x0 + l, y0 + r, x0 + e, y0 + r, ink);
        drect(x0 + 19 - e, y0 + r, x0 + 19 - l, y0 + r, ink);
    }
    /* B and S are not the badges' in two or three rows (measured) */
    if(let == 1) for(int r = 0; r < 12; r++) {
        static uint8_t const b[12] = { 0xfe, 0xff, 0xc3, 0xc3, 0xc3, 0xfe, 0xfe, 0xc3, 0xc3, 0xc3, 0xff, 0xfe };
        for(int c = 0; c < 10; c++) dpixel(x0 + 5 + c, y0 + 4 + r, c && c < 9 && b[r] >> (8 - c) & 1 ? ink : bg);
    }
    if(let == 18) {
        dpixel(x0 + 6, y0 + 9, ink); dpixel(x0 + 12, y0 + 9, ink);
        dpixel(x0 + 7, y0 + 10, ink); dpixel(x0 + 13, y0 + 10, ink);
    }
}
/* a letter key: its first word, or the letter before it that has any (measured: J, K: I) */
static int ring_key(int k)
{
    char c = letter(k);
    if(c < 'a' || c > 'z') return -1;
    int at = -1;
    for(int i = 0; i < n_found; i++) if(ringed(i) && first_letter(ring_label(i)) <= c - 'a') at = i;
    return (at < 0 ? 0 : at) | POP_TOP;
}
static uint8_t all_letter[26];
static int n_letters;
static void letter_art(int i, int y, bool sel) { popup_badge(40, y - 2, 10 + all_letter[i], sel); }
static int letter_key(int k)
{
    char c = letter(k);
    for(int i = 0; i < n_letters; i++) if(c == 'a' + all_letter[i]) return i | POP_PICK;
    return -1;
}

/* (measured: what a module's list has: math., not math; Symbol's e too) */
static bool in_all(py_word_t const *w) { return !(w->mask & PW_HIDDEN) && w->mask & ((PW_ALL - 1) | PW_OWN); }

/* numbers and letters on every row (popup_list has them for 15), and a name too long for the row cut (measured) */
static void number_art(int i, int y, bool sel) { popup_badge(40, y - 2, i, sel); cut_art(i, y, sel); }
static int number_key(int k)
{
    char const *s = typed(k, false);
    int i = s && !s[1] && *s >= '0' && *s <= '9' ? (*s + 9 - '0') % 10 : letter(k) >= 'a' && letter(k) <= 'z' ? letter(k) - 'a' + 10 : -1;
    return i >= 0 && i < n_found ? i | POP_PICK : -1;
}
static char *long_name(char const *s)
{
    char *t = malloc(strlen(s) + 4);
    if(!t) return NULL;
    strcpy(t, s);
    int n = (int)strlen(t);
    while(n && os_text_raw_width(OSF_MENU, t) > 254) t[--n] = 0;
    return t;
}
static char *cut_name;                  /* Casio's one word that long: its row, for the dots after it */
static int cut_row;
static void cut_art(int i, int y, bool sel)
{
    if(cut_name && i == cut_row) for(int k = 0; k < 3; k++) {
        int x = OS_X + 68 + os_text_raw_width(OSF_MENU, cut_name) + 4 * k;
        drect(x, OS_Y + y + 8, x + 1, OS_Y + y + 9, sel ? OS_WHITE : OS_BLACK);
    }
}

static bool catalog(py_word_t *out)
{
    static struct { char const *name; int mask; } const groups[] = { { "Built-in", PW_BUILTIN }, { "math", PW_MATH }, { "random", PW_RANDOM },
        { "matplotlib.pyplot", PW_PYPLOT }, { "turtle", PW_TURTLE }, { "casioplot", PW_CASIOPLOT },
        /* PY129: the + only: what a script needs most, then by letter */
        { "os", PW_OS }, { "time", PW_TIME }, { "statistics", PW_STATISTICS }, { "fractions", PW_FRACTIONS }, { "itertools", PW_ITERTOOLS },
        { "datetime", PW_DATETIME }, { "cmath", PW_CMATH }, { "array", PW_ARRAY }, { "binascii", PW_BINASCII },
        { "collections", PW_COLLECTIONS }, { "errno", PW_ERRNO }, { "functools", PW_FUNCTOOLS }, { "gc", PW_GC }, { "heapq", PW_HEAPQ },
        { "io", PW_IO }, { "json", PW_JSON }, { "re", PW_RE }, { "string", PW_STRING }, { "struct", PW_STRUCT }, { "sys", PW_SYS },
        /* Casio's last two stay at the bottom, under the modules of the + */
        { "Symbol", PW_SYMBOL }, { "All", 0 } };
    enum { GROUPS = sizeof groups / sizeof *groups, G_SYMBOL = GROUPS - 2, G_ALL = GROUPS - 1, G_CASIO = 6 };
    int const n_groups = os_extras ? GROUPS : G_CASIO + 2;      /* (+ off: Casio's six, Symbol and All) */
    int at[GROUPS];                 /* a row's group */
    for(int i = 0; i < n_groups; i++) at[i] = os_extras || i < G_CASIO ? i : G_SYMBOL + i - G_CASIO;
    if(!py_words()) { popup_message("Needs OS 02.20", NULL, screen_behind); return false; }
    popitem_t root[GROUPS], *it = malloc(py_words() * sizeof *it);
    char low[26][2];
    found = malloc(py_words() * sizeof *found);
    bool ok = false, leave = !it || !found;
    int g = 0, lt = 0;
    for(int i = 0; i < n_groups; i++) root[i] = (popitem_t){ groups[at[i]].name, NULL, POP_CHEVRON };
    popup_exit_also = K_CATALOG;
    popup_whole_frame = true;           /* (the titles' chevrons) */
    while(!leave) {
        g = popup_list("Catalog", root, n_groups, g, screen_behind);
        if(g < 0) break;
        lt = 0;
        while(1) {
            char title[48];
            int l = -1;
            if(at[g] == G_ALL) {        /* All: a list of letters first */
                n_letters = 0;
                for(int c = 0; c < 26; c++) {
                    bool has = false;
                    for(int i = 0; i < py_words() && !has; i++) {
                        py_word_t w;
                        py_word(i, &w);
                        has = in_all(&w) && first_letter(w.all) == c;
                    }
                    if(!has) continue;
                    low[n_letters][0] = (char)('a' + c);
                    low[n_letters][1] = 0;
                    it[n_letters] = (popitem_t){ low[n_letters], NULL, POP_CHEVRON };
                    all_letter[n_letters++] = c;
                }
                popup_art = letter_art; popup_key = letter_key;
                lt = popup_list("Catalog > All", it, n_letters, lt, screen_behind);
                popup_art = NULL; popup_key = NULL;
                if(lt < 0) { leave = !stay(); break; }
                l = all_letter[lt];
                snprintf(title, sizeof title, "Catalog > All > %c", 'a' + l);
            }
            else snprintf(title, sizeof title, "Catalog > %s", groups[at[g]].name);
            n_found = 0;
            for(int i = 0; i < py_words(); i++) {
                py_word_t w;
                py_word(i, &w);
                if(w.mask & PW_HIDDEN || !(l >= 0 ? in_all(&w) : w.mask & groups[at[g]].mask) || (l >= 0 && first_letter(w.all) != l)) continue;
                bool twin = false;      /* (sqrt() of math and of cmath: once) */
                for(int j = n_found - 1; l >= 0 && w.mask & PW_OWN && j >= 0 && j >= n_found - 4; j--) twin |= !strcmp(found[j].all, w.all);
                if(twin) continue;
                it[n_found] = (popitem_t){ w.all, NULL, POP_RAW };
                if(os_text_raw_width(OSF_MENU, w.all) > 279 && !cut_name && (cut_name = long_name(w.all))) { it[n_found].label = cut_name; cut_row = n_found; }
                found[n_found++] = w;
            }
            bool rings = l < 0 && at[g] != G_SYMBOL;
            popup_art = rings ? ring_art : number_art;
            popup_key = rings ? ring_key : number_key;
            int r = popup_list(title, it, n_found, 0, screen_behind);
            popup_art = NULL; popup_key = NULL;
            free(cut_name);
            cut_name = NULL;
            if(r >= 0) { *out = found[r]; ok = leave = true; break; }
            leave = !stay();
            if(leave || l < 0) break;
        }
    }
    popup_exit_also = 0;
    popup_whole_frame = false;
    free(it);
    free(found);
    found = NULL;
    return ok;
}

/* VARIABLE: the file's names; what was picked goes into name */
static bool variables(char *name)
{
    enum { MAX = 100 };
    char (*nm)[40] = malloc(MAX * sizeof *nm);
    popitem_t *it = malloc(MAX * sizeof *it);
    int n = 0, r = -1;
    if(nm && it) {
        if(py_syntax_ok(ed, ed_n)) n = py_names(ed, ed_n, nm, MAX);     /* (measured: a syntax error, and the list is empty) */
        for(int i = 0; i < n; i++) it[i] = (popitem_t){ nm[i], NULL, 0 };
        popup_whole_frame = true;
        r = popup_list("Variable", it, n, 0, screen_behind);
        popup_whole_frame = false;
        if(r >= 0) strcpy(name, nm[r]);
    }
    free(nm);
    free(it);
    return r >= 0;
}

//--- the Editor's keys ----------------------------------------------------------------------------------

/* V110AUDITMATHS (+ on): what SHIFT . puts in: Python's own copy, or a number or a plain expression copied
   in another app since (1/3, 2*x**2); one Python can't read (a root, an integral) types nothing */
static unsigned clip_at_gen;
static char const *paste_text(void)
{
    static char out[200];
    struct expr const *e = os_extras ? clip_get() : NULL;
    if(!e || (clip_text && clip_at_gen == clip_gen)) return clip_text;
    char t[160];
    int n = 0;
    m2_to_linear(e, t, sizeof t);
    for(char const *p = t; *p && n < (int)sizeof out - 4; p++) {
        unsigned char c = (unsigned char)*p;
        if((c >= '0' && c <= '9') || c == '.' || c == '(' || c == ')' || c == '+' || c == '-') out[n++] = (char)c;
        else if(c == 0x87 || c == 0x99) out[n++] = '-';
        else if(c == 0x89) out[n++] = '+';
        else if(c == 0xa9) out[n++] = '*';
        else if(c == 0xb9) out[n++] = '/';
        else if(c == 0x0f) out[n++] = 'e';
        else return clip_text;
    }
    out[n] = 0;
    return n ? out : clip_text;
}
static void clip_take(bool take_out)
{
    int a = mark < cur ? mark : cur, b = mark < cur ? cur : mark;
    char *t = malloc(b - a + 1);
    if(!t) return;
    memcpy(t, ed + a, b - a);
    t[b - a] = 0;
    free(clip_text);
    clip_text = t;
    clip_at_gen = clip_gen;
    if(take_out && b > a) { put(a, b - a, "", 0); cur = a; }
}

static void move(int k)
{
    int l = line_of(cur), c = py_columns(ed + start[l], cur - start[l]), to = l;
    switch(k) {
    case K_LEFT: if(cur > 0) cur -= py_back(ed, cur); return;
    case K_RIGHT: if(cur < ed_n) cur += py_step(ed + cur, ed_n - cur); return;
    case K_UP: to = l - 1; break;
    case K_DOWN: to = l + 1; break;
    case K_PGUP: to = l > top ? top : l - PY_ROWS; if(to < top) top = to < 0 ? 0 : to; break;
    case K_PGDOWN: to = l < top + PY_ROWS - 1 ? top + PY_ROWS - 1 : l + PY_ROWS; break;
    }
    if(k == K_UP && l == 0) return;
    if(to >= nlines) to = k == K_DOWN ? l : nlines - 1;
    if(to < 0) to = 0;
    cur = start[to] + py_place(ed + start[to], line_len(to), c);
    page_on(k, to, nlines);     /* V200HOLD */
}
static bool is_move(int k) { return k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDOWN; }

/* a key that types: into the Editor */
static void editor_type(char const *s)
{
    char const *bar = strchr(s, '|');
    if(!bar) { if(type_text(s, (int)strlen(s)) && !s[1]) os_typed(); return; }
    char pre[8];
    int n = (int)(bar - s);
    memcpy(pre, s, n);
    pre[n] = 0;
    type_word(pre, bar + 1);
}
static int wait_key(void)
{
    os_mod_own = true;
    int k = key_wait();
    os_mod_own = false;
    mod_again(k);
    if(k == K_HOME) home = true;
    return k;
}
static void editor(void)
{
    static char const *const copy_cut[] = { "Copy", "Cut" };
    screen_behind = editor_behind;
    draw_editor(true);
    dupdate();
    int k = wait_key();
    if(!os_type_again()) key_no++;      /* (held: one Undo) */
    if(k == K_HOME) return;
    if(k == K_UNDO || k == K_REDO) { cand = -1; shift = clip = false; undo(k == K_REDO); return; }
    if(modifier(k)) return;
    bool sh = shift;
    shift = false;
    if(clip) {                          /* (measured: the arrows mark, OK and EXE ask, any other key ends it) */
        if(is_move(k)) { move(k); return; }
        if(k == K_OK || k == K_EXE) {
            int r = popup_plain("Clipboard", copy_cut, 2, editor_behind);
            if(r >= 0) clip_take(r == 1);
        }
        clip = false;
        return;
    }
    if(strip && !sh) {
        int r = strip_key(k);
        if(r >= 256) { char c = (char)(r - 256); cand = -1; type_text(&c, 1); if(idch(c)) suggest(); return; }
        if(r) return;
    }
    if(cand >= 0 && !sh) {
        int n = suggestion(0, NULL);
        if(k == K_UP) { cand = list_step(k, cand, n); return; }
        if(k == K_DOWN) { cand = list_step(k, cand, n); return; }
        if(k == K_OK || k == K_EXE || k == K_RIGHT) { take_suggestion(); return; }
        if(k == K_BACK) { cand = -1; return; }
    }
    if(sh && !strip) {
        if(k == K_0) { clip = true; mark = cur; cand = -1; return; }
        if(k == K_DOT) { char const *t = paste_text(); if(t) { cand = -1; int n = (int)strlen(t); if(put(cur, 0, t, n)) cur += n; } return; }
        if(k == K_DEL) { over = !over; return; }
    }
    if(is_move(k)) { cand = -1; move(k); return; }
    if(sh) {
        char const *s = typed(k, true);
        cand = -1;
        if(s) editor_type(s);
        return;
    }
    char c = alpha ? letter(k) : 0;
    if(c) {
        if((alpha == AL_UP || alpha == AL_LOCK_UP) && c >= 'a' && c <= 'z') c -= 32;
        if(alpha == AL_LOW || alpha == AL_UP) alpha = AL_OFF;
        cand = -1;
        if(type_text(&c, 1)) os_typed();
        if(idch(c)) suggest();
        return;
    }
    cand = -1;
    py_word_t w;
    char name[40];
    switch(k) {
    case K_EXE: case K_OK: new_line(); return;
    case K_DEL:
        if(cur > 0) { int n = py_back(ed, cur); cur -= n; if(put(cur, n, "", 0)) suggest(); }
        return;
    case K_AC: delete_all(); return;
    case K_TOOLS: editor_tools(); return;
    case K_CATALOG: if(catalog(&w)) type_word(w.pre, w.post); return;
    case K_VARIABLE:
        if(!variables(name)) return;
        if(strchr(name, '(')) { char *p = strchr(name, '(') + 1; char post[40]; strcpy(post, p); *p = 0; type_word(name, post); }
        else type_word(name, "");
        return;
    case K_NEXTTAB: case K_PREVTAB: run_script(fname, false); return;
    case K_FORMAT: if(!os_extras) dirty = true; return;         /* (measured: the OS then asks to save) */
    }
    char const *s = typed(k, false);
    if(s) { editor_type(s); if(k == K_XTT) suggest(); }
}

//--- the Shell -----------------------------------------------------------------------------------------

enum { SK_GREY, SK_IN, SK_OUT, SK_ERROR };
#define SH_LINES 200                    /* (measured: the last 200 lines are kept) */
typedef struct { int n, room; uint8_t kind; char s[]; } row_t;
static row_t *rows[SH_LINES];
static int n_rows;
static bool row_open;                   /* the last row is not ended (print's end="") */
static int row_at;                      /* ... and the next character's place in it (\r) */
static char line[PY_LINE + 1];          /* what is typed at the prompt */
static int line_n, line_c, line_hs;
static int sh_sel = -1, sh_top, sh_hs;  /* the row lit (-1: the prompt), the first in view, its scroll */
static bool sh_over;
static int prompt_n;                    /* input(): its prompt's length, on the open row */

static void row_add(int kind)
{
    if(n_rows == SH_LINES) {
        free(rows[0]);
        memmove(rows, rows + 1, (SH_LINES - 1) * sizeof *rows);
        n_rows--;
    }
    row_t *r = malloc(sizeof *r + 40);
    if(!r) return;
    *r = (row_t){ .n = 0, .room = 40, .kind = kind };
    rows[n_rows++] = r;
    row_at = 0;
}
static void row_put(char c)
{
    if(!n_rows) return;
    row_t *r = rows[n_rows - 1];
    if(row_at >= r->room) {
        r = realloc(r, sizeof *r + 2 * r->room);
        if(!r) return;
        r->room *= 2;
        rows[n_rows - 1] = r;
    }
    /* V200CHARS: a character of several bytes: its first takes the place of the one that is there (after \r), the others follow */
    int was = row_at < r->n && ((uint8_t)c & 0xc0) != 0x80 ? py_step(r->s + row_at, r->n - row_at) : 0;
    if(was != 1) {
        if(r->n + 1 - was > r->room) {
            r = realloc(r, sizeof *r + 2 * r->room);
            if(!r) return;
            r->room *= 2;
            rows[n_rows - 1] = r;
        }
        memmove(r->s + row_at + 1, r->s + row_at + was, r->n - row_at - was);
        r->n += 1 - was;
    }
    r->s[row_at++] = c;
}
void py_shell_out(char const *s, int n, bool error)
{
    for(int i = 0; i < n; i++) {
        if(!row_open) { row_add(error ? SK_ERROR : SK_OUT); row_open = true; }
        if(error && n_rows) rows[n_rows - 1]->kind = SK_ERROR;      /* (measured: the whole row) */
        if(s[i] == '\n') row_open = false;
        else if(s[i] == '\r') row_at = 0;
        else if(s[i] == '\b') { if(row_at > 0 && n_rows) row_at -= py_back(rows[n_rows - 1]->s, row_at); }     /* (measured: the next takes its place) */
        else row_put((s[i] >= ' ' && s[i] <= '~') || (os_extras && (uint8_t)s[i] >= 0x80) ? s[i] : ' ');      /* (measured: a space for any other) */
    }
}
static void row_text(int kind, char const *s)
{
    row_add(kind);
    while(*s) row_put(*s++);
    row_open = false;
}
static void shell_forget(void)
{
    for(int i = 0; i < n_rows; i++) free(rows[i]);
    n_rows = 0;
    row_open = false;
    sh_sel = -1;
    sh_top = sh_hs = 0;
    line_n = line_c = line_hs = 0;
}

/* where the prompt's typing starts, in characters (measured: input()'s words cut to 15 and a ~) */
static int lead(void) { return !py_waiting ? 3 : prompt_n > 16 ? 16 : prompt_n; }

static void draw_shell(bool with_cursor)
{
    static uint16_t const ink[] = { GREY, OS_BLACK, OS_BLACK, 0xf800 };
    os_clear();
    py_status(false);
    if(with_cursor) mod_icon();
    /* the prompt is a row of its own, or the open row of input() */
    int prompt = py_waiting && n_rows ? n_rows - 1 : n_rows, total = prompt + 1, w = (FR_W - 4) / PY_COL;
    int lit = sh_sel < 0 ? prompt : sh_sel;
    if(lit < sh_top) sh_top = lit;
    if(lit >= sh_top + PY_ROWS) sh_top = lit - PY_ROWS + 1;
    for(int i = sh_top, y = PY_TOP; i < total && page_row(y, PY_ROW, PY_TOP, TO_TABS); i++, y += PY_ROW, page_row_end()) {
        if(i == prompt) continue;
        row_t const *p = rows[i];
        int x0 = 0;
        uint16_t c = ink[p->kind];
        if(p->kind == SK_IN) { for(int j = 0; j < 3; j++) py_char(PY_COL * j, y, OS_BLACK, '>'); x0 = 30; }
        int room = w - x0 / PY_COL, off = 0, wide = py_columns(p->s, p->n);
        bool left = false, right = false;
        if(i == sh_sel) {
            int over_by = wide - (room - 1);
            off = wide >= room ? sh_hs : 0;
            left = off > 0;
            right = wide >= room && off < over_by;
            drect(FR_X + x0, FR_Y + y, FR_X + at_right(378), FR_Y + y + PY_ROW - 1, OS_BLACK);
            theme_sel_rect(FR_X + x0, FR_Y + y, FR_X + at_right(378), FR_Y + y + PY_ROW - 1);
            c = OS_WHITE;
        }
        for(int b = py_place(p->s, p->n, off), j = 0; b < p->n && x0 + PY_COL * j <= FR_W - 4 - PY_COL; b += py_step(p->s + b, p->n - b))
            if(i != sh_sel || (j < room - 1 && !(left && !j))) j += py_put(x0 + PY_COL * j, y, c, p->s + b, p->n - b);
            else j++;
        int xr = PY_COL * (room - 1) + x0;
        if(left) drect(FR_X + x0, FR_Y + y, FR_X + x0 + 11, FR_Y + y + PY_ROW - 1, OS_BLACK);
        if(right) drect(FR_X + xr - 1, FR_Y + y, FR_X + at_right(378), FR_Y + y + PY_ROW - 1, OS_BLACK);
        for(int k = 0; k < 10; k++) {
            int n = 2 * (k < 5 ? k + 1 : 10 - k);
            if(left) drect(FR_X + x0 + 11 - n, FR_Y + y + 3 + k, FR_X + x0 + 10, FR_Y + y + 3 + k, YELLOW);
            if(right) drect(FR_X + xr, FR_Y + y + 3 + k, FR_X + xr + n - 1, FR_Y + y + 3 + k, YELLOW);
        }
    }
    if(!py_live() || with_cursor || line_n || sh_sel >= 0 || !running) if(page_row(PY_TOP + PY_ROW * (prompt - sh_top), PY_ROW, PY_TOP, TO_TABS)) {
        int y = PY_TOP + PY_ROW * (prompt - sh_top), l = lead(), room = w - 1 - l;
        if(!py_waiting) for(int j = 0; j < 3; j++) py_char(PY_COL * j, y, OS_BLACK, '>');
        else if(n_rows) {
            row_t const *q = rows[prompt];
            for(int b = 0, j = 0; j < l && b < q->n; b += py_step(q->s + b, q->n - b))
                if(prompt_n > 16 && j == 15) { py_char(PY_COL * j, y, OS_BLACK, '~'); break; }
                else j += py_put(PY_COL * j, y, OS_BLACK, q->s + b, q->n - b);
        }
        int at = py_columns(line, line_c);
        if(at > line_hs + room) line_hs = at - room;
        if(at <= line_hs) line_hs = at ? at - 1 : 0;
        for(int b = py_place(line, line_n, line_hs), j = 0; b < line_n && j <= room; b += py_step(line + b, line_n - b))
            j += py_put(PY_COL * (l + j), y, OS_BLACK, line + b, line_n - b);
        if(with_cursor && sh_sel < 0) draw_cursor(PY_COL * (l + at - line_hs), y, sh_over);
        page_row_end();
    }
    cut();
    if(!running) scrollbar(total, sh_top);
    tabs();
}
static void shell_behind(void) { draw_shell(false); }

/* a line goes to the interpreter; the screen while it works: the Shell without its prompt */
static void after(int r)
{
    running = false;
    if(r == PY_INPUT) {
        running = true;                 /* (measured: no scroll bar while input() waits) */
        prompt_n = row_open && n_rows ? py_columns(rows[n_rows - 1]->s, rows[n_rows - 1]->n) : 0;
        if(!row_open) { row_add(SK_OUT); row_open = true; }
    }
    else row_open = false;
    line_n = line_c = line_hs = 0;
    sh_sel = -1;
    sh_top = 0;
    sh_over = false;
    if(py_files_changed) file_again();
}
static void shell_line(char const *s)
{
    char t[PY_LINE + 1];
    snprintf(t, sizeof t, "%s", s);
    if(!py_live()) {                    /* (py_give: what the lines above had set is gone, and it says so) */
        row_text(SK_OUT, "* SHELL Initialized *");
        if(!py_start()) { no_memory(shell_behind); return; }
    }
    row_text(SK_IN, t);
    line_n = line_c = 0;
    running = true;
    sh_sel = -1;
    draw_shell(false);
    dupdate();
    after(py_run_line(t));
}

/* The Shell from the Editor: Run (import the file), or Tools > Shell (NULL). asked: its changes were asked about */
static bool run_script(char const *file, bool asked)
{
    if(!asked && !ask_save(editor_behind, 3)) return false;
    if(!py_part(editor_behind)) return false;       /* V200CORE: the interpreter is a file of its own (parts.h) */
    tab = T_SHELL;
    strip = false;
    alpha = AL_OFF;
    if(!n_rows) {
        row_text(SK_GREY, os_extras ? "MicroPython v1.29.0" : "MicroPython v1.9.4");
        row_text(SK_GREY, os_extras ? "|CG100+" : "|CASIO COMPUTER CO., LTD.");
    }
    else row_text(SK_OUT, "* SHELL Initialized *");
    if(!py_start()) {
        tab = T_EDIT;
        no_memory(editor_behind);
        return false;
    }
    running = false;
    after(PY_DONE);
    if(file) {
        char t[FILE_NAME_MAX + 20];
        snprintf(t, sizeof t, "from %s", file);
        char *dot = strrchr(t, '.');
        if(dot) *dot = 0;
        strcat(t, " import *");
        shell_line(t);
    }
    return true;
}
/* V110PYTHON (CG100+): a script that ended in an error: the Editor opens at the line that failed. The innermost "line N"
   of the file in the Editor (a function's, not the call's), or none: the newest error only */
static int error_line(void)
{
    char name[FILE_NAME_MAX + 16];
    snprintf(name, sizeof name, "File \"%s\", line ", fname);
    int k = (int)strlen(name);
    for(int i = n_rows - 1; i >= 0 && rows[i]->kind != SK_IN; i--)
        if(rows[i]->kind == SK_ERROR && rows[i]->n > k && !memcmp(rows[i]->s, name, k)) {
            int l = 0;
            for(int j = k; j < rows[i]->n && rows[i]->s[j] >= '0' && rows[i]->s[j] <= '9'; j++) l = 10 * l + rows[i]->s[j] - '0';
            return l;
        }
    return 0;
}
static void to_editor(void)
{
    int l = os_extras ? error_line() : 0;
    if(l > 0 && l <= nlines) {
        cur = start[l - 1];
        while(cur < ed_n && ed[cur] == ' ') cur++;
        if(l - 1 < top || l - 1 >= top + PY_ROWS) top = l > PY_ROWS / 2 ? l - 1 - PY_ROWS / 2 : 0;
    }
    py_stop();
    running = false;
    tab = T_EDIT;
    strip = false;
    alpha = AL_LOCK_LOW;
}

static bool line_put(char const *s, int n)
{
    int del = 0;
    if(sh_over) for(int i = 0; i < n && line_c + del < line_n; i++) del += py_step(line + line_c + del, line_n - line_c - del);
    if(line_n - del + n > PY_LINE) return false;
    memmove(line + line_c + n, line + line_c + del, line_n - line_c - del);
    memcpy(line + line_c, s, n);
    line_n += n - del;
    line_c += n;
    return true;
}
/* one of Casio's words: only its first line (measured) */
static void line_word(char const *pre, char const *post)
{
    int n = (int)strcspn(pre, "\r"), m = pre[n] ? 0 : (int)strcspn(post, "\r");
    if(line_n + n + m > PY_LINE) return;
    line_put(pre, n);
    int at = line_c;
    bool o = sh_over;
    sh_over = false;
    line_put(post, m);
    sh_over = o;
    line_c = at;
}
static void line_type(char const *s)
{
    char const *bar = strchr(s, '|');
    if(!bar) { if(line_put(s, (int)strlen(s)) && !s[1]) os_typed(); return; }
    char pre[8];
    memcpy(pre, s, bar - s);
    pre[bar - s] = 0;
    line_word(pre, bar + 1);
}
static void copy_row(void)
{
    row_t const *r = rows[sh_sel];
    line_n = r->n < PY_LINE ? r->n : PY_LINE;
    memcpy(line, r->s, line_n);
    line_c = line_n;
    line_hs = 0;
    sh_sel = -1;
}
static void shell_enter(void)
{
    line[line_n] = 0;
    if(!py_waiting && !line[strspn(line, " ")]) {       /* (nothing typed: a new prompt) */
        row_text(SK_IN, "");
        line_n = line_c = line_hs = 0;
        sh_sel = -1;
        return;
    }
    if(!py_waiting) { shell_line(line); return; }
    char t[PY_LINE + 1];
    strcpy(t, line);
    if(row_open) for(int i = 0; t[i]; i++) row_put(t[i]);
    row_open = false;
    line_n = line_c = 0;
    py_waiting = false;                 /* (the line, without its cursor, while the script goes on) */
    running = true;
    draw_shell(false);
    dupdate();
    after(py_answer(t));
}
static void shell_delete(void)
{
    if(ask("Delete All?", ok_cancel, 2, shell_behind) == 0) shell_forget();
}
static void shell(void)
{
    screen_behind = shell_behind;
    draw_shell(true);
    dupdate();
    int k = wait_key();
    if(k == K_HOME) return;
    if(k == K_UNDO || k == K_REDO) { shift = false; return; }
    if(modifier(k)) return;
    bool sh = shift;
    shift = false;
    if(strip && !sh) {
        int r = strip_key(k == K_EXE ? K_OK : k);                   /* (measured: here EXE types it too) */
        if(r >= 256) { char c = (char)(r - 256); sh_sel = -1; line_put(&c, 1); return; }
        if(r) return;
    }
    int prompt = n_rows;
    if(is_move(k)) {
        if(py_waiting && k != K_LEFT && k != K_RIGHT) return;       /* (measured: nothing) */
        int was = sh_sel, at = sh_sel < 0 ? prompt : sh_sel;
        if(k == K_LEFT || k == K_RIGHT) {
            if(sh_sel < 0) { if(k == K_LEFT ? line_c > 0 : line_c < line_n) line_c += k == K_LEFT ? -py_back(line, line_c) : py_step(line + line_c, line_n - line_c); return; }
            row_t const *r = rows[sh_sel];
            int room = (FR_W - 4) / PY_COL - (r->kind == SK_IN ? 3 : 0), wide = py_columns(r->s, r->n), max = wide >= room ? wide - (room - 1) : 0;
            sh_hs += k == K_LEFT ? -1 : 1;
            if(sh_hs > max) sh_hs = max;
            if(sh_hs < 0) sh_hs = 0;
            return;
        }
        if(k == K_UP) at--;
        if(k == K_DOWN) at++;
        if(k == K_PGUP) { at = at > sh_top ? sh_top : at - PY_ROWS; if(at < sh_top) sh_top = at < 0 ? 0 : at; }
        if(k == K_PGDOWN) at = at < sh_top + PY_ROWS - 1 ? sh_top + PY_ROWS - 1 : at + PY_ROWS;
        if(at < 0) at = 0;
        sh_sel = at >= prompt ? -1 : at;
        if(sh_sel != was) sh_hs = 0;
        page_on(k, sh_sel < 0 ? prompt : sh_sel, prompt + 1);      /* V200HOLD */
        return;
    }
    if(sh_sel >= 0) {
        if(k == K_OK || k == K_EXE) { copy_row(); return; }
        if(k == K_AC) return;                                       /* (measured: nothing) */
    }
    if(sh) {
        if(k == K_DOT && paste_text()) { char const *t = paste_text(); sh_sel = -1; line_put(t, (int)strcspn(t, "\n")); return; }
        if(k == K_DEL) { sh_over = !sh_over; return; }
        char const *s = typed(k, true);
        if(s) { sh_sel = -1; line_type(s); }
        return;
    }
    char c = alpha ? letter(k) : 0;
    if(c) {
        if((alpha == AL_UP || alpha == AL_LOCK_UP) && c >= 'a' && c <= 'z') c -= 32;
        if(alpha == AL_LOW || alpha == AL_UP) alpha = AL_OFF;
        sh_sel = -1;
        if(line_put(&c, 1)) os_typed();
        return;
    }
    py_word_t w;
    char name[40];
    switch(k) {
    case K_EXE: case K_OK: shell_enter(); return;
    case K_DEL:
        sh_sel = -1;
        if(line_c > 0) { int n = py_back(line, line_c); memmove(line + line_c - n, line + line_c, line_n - line_c); line_c -= n; line_n -= n; }
        return;
    case K_AC:
        if(py_waiting) {                /* (measured: the line first, then the script) */
            if(line_n) { line_n = line_c = line_hs = 0; return; }
            row_open = false;
            after(py_answer(NULL));
            return;
        }
        if(line_n) line_n = line_c = line_hs = 0;
        else shell_delete();
        return;
    }
    if(py_waiting && (k == K_BACK || k == K_PREVTAB || k == K_NEXTTAB || k == K_TOOLS || k == K_CATALOG || k == K_VARIABLE)) return;
    switch(k) {
    case K_BACK: case K_PREVTAB: case K_NEXTTAB: to_editor(); return;
    case K_TOOLS: {
        static popitem_t const it[] = { { "Character Select", NULL, 0 }, { "Delete All", NULL, 0 } };
        popup_whole_frame = true;
        int r = popup_list("Tools", it, 2, 0, shell_behind);
        popup_whole_frame = false;
        if(r == 0) strip_open();
        if(r == 1) shell_delete();
        return; }
    case K_CATALOG: if(catalog(&w)) { sh_sel = -1; line_word(w.pre, w.post); } return;
    case K_VARIABLE:
        if(!variables(name)) return;
        sh_sel = -1;
        if(strchr(name, '(')) { char *p = strchr(name, '(') + 1; char post[40]; strcpy(post, p); *p = 0; line_word(name, post); }
        else line_word(name, "");
        return;
    }
    char const *s = typed(k, false);
    if(s) { sh_sel = -1; line_type(s); }
}

/* The drawing a script left on the screen: BACK or AC, and the Shell is there again (measured) */
static void drawing(void)
{
    py_draw_screen();
    mod_icon();
    dupdate();
    int k = wait_key();
    if(k == K_HOME || modifier(k)) return;
    shift = false;
    if(k == K_BACK || k == K_AC) { py_drawn = false; alpha = AL_OFF; }
}

//--- the app ---------------------------------------------------------------------------------------------

static void close_app(void)
{
    py_stop();
    shell_forget();
    free(ed); free(start); free(open_str); free(undo_buf); free(clip_text);
    py_words_free();
    ed = NULL; start = NULL; open_str = NULL; undo_buf = NULL; clip_text = NULL;
    undo_forget();
    is_open = dirty = running = false;
}

/* Another app opens, or CG100+ ends: "Save this file?" over HOME if it has changes (measured: Yes, No); BACK: the other
   app is not opened. The app's memory is given back: Python starts anew the next time, as on the OS */
bool python_leave(void (*behind)(void))
{
    if(!is_open) return true;
    if(dirty) {
        static char const *const yn[] = { "Yes", "No" };
        int r;
        do r = ask("Save this file?", yn, 2, behind); while(r < 0 && !os_extras);     /* (measured: only the two answers) */
        popup_bar_end = 0;
        if(r < 0 || (r == 0 && !save())) return false;
    }
    close_app();
    return true;
}

static bool open_app(void)
{
    close_app();
    ed = malloc(ED_MAX + 1);
    start = malloc((PY_LINES + 2) * sizeof *start);
    open_str = malloc(PY_LINES + 2);
    if(!ed || !start || !open_str) { close_app(); return false; }
    tab = T_EDIT;
    set_text("module.py", "", 0);
    is_open = true;
    if(open_file("module.py")) return true;
    /* (measured: a module.py over the limits: a new file is asked for) */
    while(1) {
        new_file();
        if(strcmp(fname, "module.py") || ed_n) return true;
        if(os_home_forced() >= 0) { close_app(); return true; }
    }
}

os_next_t python_run(void)
{
    home = false;
    if(!is_open && !open_app()) { no_memory(os_clear); return GO_HOME; }
    popup_bar_end = 346;                /* (measured: every list and question of this app) */
    while(!home && is_open) {
        if(py_drawn) drawing();
        else if(tab == T_EDIT) editor();
        else shell();
    }
    shift = false;
    popup_bar_end = 0;
    return GO_HOME;
}
