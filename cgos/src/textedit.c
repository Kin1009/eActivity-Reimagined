/* V200KINFIX: Memory's text editor (Kin1009's, pull request 149; explorer.c opens it): .txt, .md, .csv, .py and any other
   text of up to 64 KB.

   - Lines wrap between words. ALPHA: letters and numbers in turn (letters when a file opens); VARIABLE: Abc (a capital
     at a sentence's start), ABC, abc; CATALOG: the signs. EXE and OK: a new line.
   - SHIFT 0 marks from the cursor on: OK copies, DEL cuts; SHIFT . pastes. SHIFT BACK and SHIFT OK: Undo and Redo.
     SHIFT LEFT, RIGHT: the row's ends. As in Python.
   - A file keeps its way of ending lines (a PC's CR LF) and every byte that was not edited, letters the calculator
     cannot show too (an empty box on the screen).
   - Saved with TOOLS > Save, or when it is left (asked). On a pause and at power-off what is not saved goes to
     CG100P.DFT, not to the file; Memory asks about it the next time (ted_restore). */
#include "os.h"
#include "osfont.h"
#include "math2d.h"
#include "theme.h"
#include "vars.h"
#include "cudb.h"
#include "explorer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bopti_image_t img_mod_shift, img_mod_alpha, img_mod_alock, img_mod_clip;
extern bopti_image_t const img_status_list;

#define DRAFT  "CG100P.DFT"             /* "CGD1", flags, the path and its NUL, the text */
#define TOP    25
#define PITCH  19
#define ROWS   10
#define LEFT   4
#define WIDTH  (FR_W - 14)
#define GREY   0x8410

static char *tb;                        /* the text; lines end with \n */
static int tn, cur;                     /* its bytes; the cursor */
static int32_t *row;                    /* each row's first byte; the last may be empty */
static int nrow, cap_row, top;
static int want_x;                      /* UP and DOWN keep to this place */
static char path[FX_PATH + 1], title[2 * FILE_NAME_MAX + 2];
static bool crlf, bom, dirty, changed;  /* changed: since the draft was kept */
static bool marking;
static int mark;
static bool letters, shift;
static int letter_case;                 /* 0 Abc, 1 ABC, 2 abc */
static char *clip;
static int clip_n;
static char word[24];                   /* Find */
static uint8_t wide_of[128];            /* the widths of ASCII */

//--- characters ----------------------------------------------------------------------------

bool ted_is_text(char const *b, int n)
{
    for(int i = 0; i < n; i++) {
        uint8_t c = (uint8_t)b[i];
        if(c < ' ' && c != '\n' && c != '\r' && c != '\t' && c != '\f') return false;
    }
    return true;
}

/* the bytes of the character at p, as people see it (cudb_next: its accents and all) */
static int len_at(int p)
{
    char o[4];
    int k;
    if(p + 1 >= tn || (uint8_t)tb[p + 1] < 0x80) return 1;
    return cudb_next(tb + p, tn - p, o, &k);
}
/* the character before p. From an ASCII one on, which always starts one (a long stretch without: from 200 bytes back) */
static int before(int p)
{
    if(p <= 1) return 0;
    if((uint8_t)tb[p - 1] < 0x80) return p - 1;
    int a = p - 1;
    while(a > 0 && p - a < 200 && (uint8_t)tb[a] >= 0x80) a--;
    while(a < p - 1 && ((uint8_t)tb[a] & 0xc0) == 0x80) a++;
    for(int n; a + (n = len_at(a)) < p; ) a += n;
    return a;
}
/* ... and what is drawn for it */
static void shown(int p, int n, char *out)
{
    out[0] = 0;
    if((uint8_t)tb[p] == '\r' || tb[p] == '\n') return;
    cudb_text(tb + p, n, out, 8);
}
static int char_w(int p, int n)
{
    uint8_t c = (uint8_t)tb[p];
    char s[8];
    if(c < 0x80 && wide_of[c]) return wide_of[c] - 1;
    shown(p, n, s);
    int w = os_text_raw_width(OSF_MENU, s);
    if(c < 0x80) wide_of[c] = (uint8_t)(w + 1);
    return w;
}

//--- rows ------------------------------------------------------------------------------------

static bool room_for(int n)
{
    if(n <= cap_row) return true;
    int32_t *r = realloc(row, (n + 256) * sizeof *r);
    if(!r) return false;
    row = r;
    cap_row = n + 256;
    return true;
}
/* the row that starts at p: where the next one does (after its \n, or tn) */
static int row_end(int p)
{
    int x = 0, space = -1;
    while(p < tn) {
        if(tb[p] == '\n') return p + 1;
        int n = len_at(p), w = char_w(p, n);
        if(x + w > WIDTH && x) return tb[p] == ' ' ? p + 1 : space > 0 ? space : p;
        x += w;
        p += n;
        if(tb[p - 1] == ' ') space = p;
    }
    return tn;
}
static int row_of(int p)
{
    int a = 0, b = nrow - 1;
    while(a < b) { int m = (a + b + 1) / 2; if(row[m] <= p) a = m; else b = m - 1; }
    return a;
}

/* the bytes [p, p + in) are new, in the place of out others: only their paragraphs' rows are worked out */
static bool rows_again(int p, int out, int in)
{
    int d = in - out, a = 0, b = nrow;
    if(nrow) {
        a = row_of(p);
        while(a > 0 && tb[row[a] - 1] != '\n') a--;
        for(b = a + 1; b < nrow; b++) if(row[b] > p + out && tb[row[b] + d - 1] == '\n') break;
    }
    int at = a < nrow ? row[a] : 0, stop = b < nrow ? row[b] + d : tn, n = 0, cap = 0;
    int32_t *t = NULL;
    while(at < stop || (stop == tn && b >= nrow && at == tn && (!tn || tb[tn - 1] == '\n') && (!n || t[n - 1] != tn))) {
        if(n == cap) {
            int32_t *q = realloc(t, (cap = 2 * cap + 64) * sizeof *t);
            if(!q) { free(t); return false; }
            t = q;
        }
        t[n++] = at;
        if(at == tn) break;
        at = row_end(at);
    }
    int rest = nrow - b;
    if(!room_for(a + n + rest)) { free(t); return false; }
    memmove(row + a + n, row + b, rest * sizeof *row);
    memcpy(row + a, t, n * sizeof *row);
    for(int i = a + n; i < a + n + rest; i++) row[i] += d;
    nrow = a + n + rest;
    free(t);
    return true;
}

static int x_of(int r, int p)
{
    int x = 0;
    for(int i = row[r]; i < p; ) { int n = len_at(i); x += char_w(i, n); i += n; }
    return x;
}
/* the last place in row r: before its \n, or before the character that starts the next row */
static int last_of(int r)
{
    if(r + 1 >= nrow) return tn;
    return tb[row[r + 1] - 1] == '\n' ? row[r + 1] - 1 : before(row[r + 1]);
}
static int place(int r, int x)
{
    int p = row[r], e = last_of(r), at = 0;
    while(p < e) {
        int n = len_at(p), w = char_w(p, n);
        if(at + w / 2 >= x) break;
        at += w;
        p += n;
    }
    return p;
}

//--- changes: Undo and Redo -------------------------------------------------------------------

/* what each change took out and put in, the newest last (as python.c's) */
typedef struct { int32_t at, out, in; } change_t;
#define UNDO_BYTES 32768
static char *undo_buf;
static int undo_n, undo_at;
static int undo_saved;                  /* undo_at when the text was the file's; -1: no Undo leads there */
static void note(int at, char const *out, int nout, char const *in, int nin)
{
    if(!undo_buf && !(undo_buf = malloc(UNDO_BYTES))) { undo_saved = -1; return; }
    if(undo_saved > undo_at) undo_saved = -1;       /* (it was a Redo away) */
    int const head = (int)sizeof(change_t), need = nout + nin + 2 * head;
    undo_n = undo_at;
    change_t l;
    if(os_type_again() && !nout && undo_n >= 2 * head) {         /* V200CATBACK: a key held is one change */
        memcpy(&l, undo_buf + undo_n - head, sizeof l);
        if(!l.out && l.at + l.in == at && undo_n + nin <= UNDO_BYTES) {
            char *p = undo_buf + undo_n - l.in - 2 * head;
            memcpy(p + head + l.in, in, nin);
            l.in += nin;
            if(undo_saved == undo_n) undo_saved = -1;
            memcpy(p, &l, sizeof l);
            memcpy(p + head + l.in, &l, sizeof l);
            undo_at = undo_n += nin;
            return;
        }
    }
    if(need > UNDO_BYTES) { undo_n = undo_at = 0; undo_saved = -1; return; }
    while(undo_n + need > UNDO_BYTES) {             /* the oldest goes */
        change_t c;
        memcpy(&c, undo_buf, sizeof c);
        int l = c.in + c.out + 2 * head;
        memmove(undo_buf, undo_buf + l, undo_n - l);
        undo_n -= l;
        undo_saved = undo_saved >= l ? undo_saved - l : -1;
    }
    change_t c = { at, nout, nin };
    char *p = undo_buf + undo_n;
    memcpy(p, &c, sizeof c);
    if(nout) memcpy(p + head, out, nout);
    if(nin) memcpy(p + head + nout, in, nin);
    memcpy(p + head + nout + nin, &c, sizeof c);
    undo_at = undo_n += need;
}

static void draw(void);
static bool swap_in(int p, int del, char const *s, int n)
{
    memmove(tb + p + n, tb + p + del, tn - p - del);
    if(n) memcpy(tb + p, s, n);
    tn += n - del;
    dirty = changed = true;
    if(!rows_again(p, del, n)) { nrow = 0; if(!rows_again(0, 0, 0)) { nrow = 1; row[0] = 0; } }
    cur = p + n;
    want_x = -1;
    return true;
}
static bool put(int p, int del, char const *s, int n)
{
    if(tn - del + n > TED_MAX) { popup_message("The text is full", "(64 KB at most).", draw); return false; }
    note(p, tb + p, del, s, n);
    return swap_in(p, del, s, n);
}
static void undo(bool redo)
{
    if(!undo_buf || (redo ? undo_at >= undo_n : undo_at <= 0)) return;
    change_t c;
    int const head = (int)sizeof c;
    memcpy(&c, undo_buf + undo_at - (redo ? 0 : head), sizeof c);
    int l = c.in + c.out + 2 * head;
    char const *b = undo_buf + (redo ? undo_at : undo_at - l) + head;
    if(redo) swap_in(c.at, c.out, b + c.out, c.in);
    else swap_in(c.at, c.in, b, c.out);
    undo_at += redo ? l : -l;
    dirty = undo_at != undo_saved;
}

//--- the screen --------------------------------------------------------------------------------

static bool sentence_start(void)
{
    int i = cur - 1, spaces = 0;
    while(i >= 0 && tb[i] == ' ') i--, spaces++;
    return i < 0 || tb[i] == '\n' || (spaces && (tb[i] == '.' || tb[i] == '!' || tb[i] == '?'));
}

static void draw_with(bool cursor)
{
    static char const *const cases[3] = { "Abc", "ABC", "abc" };
    int r = row_of(cur);
    if(r < top) top = r;
    if(r >= top + ROWS) top = r - ROWS + 1;
    if(top > (nrow > ROWS ? nrow - ROWS : 0)) top = nrow > ROWS ? nrow - ROWS : 0;
    os_clear();
    os_status(&img_status_list);
    drect(FR_X + 16, FR_Y, FR_X + FR_W - 1, FR_Y + 22, OS_BLACK);
    bopti_image_t const *img = shift ? &img_mod_shift : marking ? &img_mod_clip : letters ? &img_mod_alock : NULL;
    if(cursor && img) dsubimage(FR_X + 16, FR_Y, img, 0, 0, 23, 23, DIMAGE_NONE);
    if(cursor && img == &img_mod_alock && (letter_case == 2 || (letter_case == 0 && !sentence_start()))) os_mod_small(true);
    char const *m = letters ? cases[letter_case] : "123";
    int mx = at_right(376) - os_text_width(OSF_MENU, m);
    os_text(FR_X + mx, FR_Y + 3, OSF_MENU, OS_WHITE, m);
    if(marking) {
        os_text(FR_X + 43, FR_Y + 3, OSF_MENU, OS_WHITE, "[OK]:Copy  [DEL]:Cut");
    }
    else {
        char t[sizeof title + 2];
        snprintf(t, sizeof t, "%s%s", dirty ? "*" : "", title);
        while(os_text_raw_width(OSF_MENU, t) > mx - 50 && t[1]) cudb_chop(t);
        os_text_raw(FR_X + 43, FR_Y + 3, OSF_MENU, OS_WHITE, t);
    }
    int m0 = !marking ? -1 : mark < cur ? mark : cur, m1 = !marking ? -1 : mark < cur ? cur : mark;
    for(int i = top; i < top + ROWS && i < nrow; i++) {
        int y = TOP + PITCH * (i - top), x = LEFT, e = i + 1 < nrow ? row[i + 1] : tn;
        char run[96];                   /* (drawn a stretch at a time) */
        int k = 0, x0 = x;
        bool lit = false;
        for(int p = row[i]; p <= e; ) {
            bool end = p >= e, on = !end && p >= m0 && p < m1;
            if(end || on != lit || k > 80) {
                run[k] = 0;
                if(lit && x > x0) drect(FR_X + x0, FR_Y + y, FR_X + x - 1, FR_Y + y + PITCH - 1, OS_BLACK);
                if(k) os_text_raw(FR_X + x0, FR_Y + y, OSF_MENU, lit ? OS_WHITE : OS_BLACK, run);
                k = 0;
                x0 = x;
                lit = on;
                if(end) break;
            }
            int n = len_at(p);
            char s[8];
            shown(p, n, s);
            strcpy(run + k, s);
            k += (int)strlen(s);
            x += tb[p] == '\n' && lit ? 6 : char_w(p, n);
            p += n;
        }
    }
    if(!tn) os_text(FR_X + LEFT + 6, FR_Y + TOP, OSF_MENU, GREY, "Empty: type here");
    if(nrow > ROWS) {
        int h = FR_H - TOP - 2, a = TOP + (int)((long)h * top / nrow), b = TOP + (int)((long)h * (top + ROWS) / nrow) - 1, x = FR_X + LIST_SB_X;
        if(b - a < 7) { a = TOP + (int)((long)(h - 8) * top / (nrow - ROWS)); b = a + 7; }
        drect(x, FR_Y + a, x, FR_Y + b, OS_BLACK);
        drect(x - 1, FR_Y + a + 1, x - 1, FR_Y + b - 1, OS_BLACK);
        drect(x + 1, FR_Y + a + 1, x + 1, FR_Y + b - 1, OS_BLACK);
    }
    if(cursor) {
        int x = LEFT + x_of(r, cur), y = TOP + PITCH * (r - top);
        m2_blink_mark(x, y, x + 1, y + 16);
        drect(FR_X + x, FR_Y + y, FR_X + x + 1, FR_Y + y + 16, OS_BLACK);
        m2_blink_drawn();
    }
}
static void draw(void) { draw_with(false); }

//--- the file ------------------------------------------------------------------------------------

static void close_text(void)
{
    vars_app_hook(NULL);
    free(tb); free(row); free(undo_buf);
    tb = NULL; row = NULL; undo_buf = NULL;
    tn = nrow = cap_row = undo_n = undo_at = 0;
}

/* b[0..n), a file's bytes, into the editor. A PC's CR LF is one \n here, if every line ends so */
static bool take(char const *b, int n)
{
    memset(wide_of, 0, sizeof wide_of);
    tb = malloc((n > TED_MAX ? n : TED_MAX) + 1);       /* (a damaged draft may be longer) */
    if(!tb || !room_for(64)) return false;
    bom = n >= 3 && !memcmp(b, "\xef\xbb\xbf", 3);
    if(bom) { b += 3; n -= 3; }
    int lf = 0, both = 0;
    for(int i = 0; i < n; i++) if(b[i] == '\n') { lf++; both += i && b[i - 1] == '\r'; }
    crlf = lf && lf == both;
    tn = 0;
    for(int i = 0; i < n; i++) if(!(crlf && b[i] == '\r' && i + 1 < n && b[i + 1] == '\n')) tb[tn++] = b[i];
    cur = top = undo_n = undo_at = undo_saved = nrow = 0;
    want_x = -1;
    dirty = changed = marking = shift = false;
    letters = true;
    word[0] = 0;
    return rows_again(0, 0, tn);
}
static char *file_bytes(int *n)
{
    int k = bom ? 3 : 0, lf = 0;
    for(int i = 0; crlf && i < tn; i++) lf += tb[i] == '\n';
    char *b = malloc(tn + lf + k + 1);
    if(!b) return NULL;
    if(bom) memcpy(b, "\xef\xbb\xbf", 3);
    for(int i = 0; i < tn; i++) {
        if(crlf && tb[i] == '\n') b[k++] = '\r';
        b[k++] = tb[i];
    }
    *n = k;
    return b;
}

static bool drafted;                    /* CG100P.DFT holds this text */
static void forget_draft(void) { if(drafted) file_delete(DRAFT); drafted = false; }
/* vars.c, on a pause and at power-off */
static void keep_draft(void)
{
    int n = 0;
    if(!dirty && changed) { forget_draft(); changed = false; }       /* (Undo has taken it all back) */
    if(!dirty || !changed) return;
    char *b = file_bytes(&n);
    int h = 5 + (int)strlen(path) + 1;
    char *d = b ? malloc(h + n) : NULL;
    if(d) {
        memcpy(d, "CGD1", 5);
        strcpy(d + 5, path);
        memcpy(d + h, b, n);
        if(file_write_exact(DRAFT, d, h + n) >= 0) { drafted = true; changed = false; }
    }
    free(d);
    free(b);
}

/* V210DOC: ted_part: the text is a document's, and saved by it */
static void (*part_keep)(char const *b, int n);
static void keep_part(void) { if(dirty && changed) { changed = false; part_keep(tb, tn); } }

static bool save(void)
{
    if(part_keep) { changed = true; keep_part(); return true; }
    int n = 0;
    char *b = file_bytes(&n);
    int r = b ? fx_save(path, b, n) : -1;
    free(b);
    if(r < 0) { popup_message3("Not saved", "Storage full, or the", "name is too long.", draw); return false; }
    dirty = changed = false;
    undo_saved = undo_at;
    forget_draft();
    return true;
}

//--- keys --------------------------------------------------------------------------------------------

static char const *const signs[] = {
    ".", ",", "?", "!", "'", "\"", ":", ";", "-", "_", "(", ")", "[", "]",
    "{", "}", "<", ">", "=", "+", "*", "/", "\\", "|", "&", "@", "#", "%",
    "$", "~", "^", "`", "°", "²", "³", "×", "÷", "√", "π", "θ",
    "α", "β", "γ", "δ", "λ", "μ", "σ", "φ", "ω", "Δ", "Σ", "≤", "≥",
    "≠", "≈", "→", "∞", "∫",
};
#define SIGNS ((int)(sizeof signs / sizeof *signs))
#define SIGN_W 14
static char const *sign(void)
{
    static int at;
    int const x0 = 42, y0 = 62, cw = 21, ch = 22;
    bool first = true;
    key_wait_release();
    while(1) {
        popup_under(draw, &first);
        popup_frame(50, 24 + ch * ((SIGNS + SIGN_W - 1) / SIGN_W));
        for(int i = 0; i < SIGNS; i++) {
            char s[8];
            cudb_text(signs[i], (int)strlen(signs[i]), s, sizeof s);
            int x = OS_X + x0 + i % SIGN_W * cw, y = OS_Y + y0 + i / SIGN_W * ch, w = os_text_raw_width(OSF_MENU, s);
            if(i == at) {
                drect(x, y - 1, x + cw - 1, y + ch - 3, OS_BLACK);
                theme_sel_rect(x, y - 1, x + cw - 1, y + ch - 3);
            }
            os_text_raw(x + (cw - w) / 2, y, OSF_MENU, i == at ? OS_WHITE : OS_BLACK, s);
        }
        dupdate();
        int k = key_wait(), was = at;
        if(k == K_UP) at -= SIGN_W;
        if(k == K_DOWN) at += SIGN_W;
        if(at < 0 || at >= SIGNS) at = was;
        if(k == K_LEFT || k == K_RIGHT) at = list_step(k, at, SIGNS);
        if(k == K_OK || k == K_EXE) { key_wait_release(); return signs[at]; }
        if(k == K_BACK || k == K_AC || k == K_CATALOG || k == K_HOME) { key_wait_release(); return NULL; }
    }
}

char ted_letter(int k)
{
    static uint8_t const keys[26] = { K_XTT, K_FRAC, K_SQRT, K_POW, K_SQUARE, K_EXP, K_COMMA, K_SIN, K_COS,
        K_TAN, K_LPAR, K_RPAR, K_7, K_8, K_9, K_4, K_5, K_6, K_MUL, K_DIV, K_1, K_2, K_3, K_PLUS, K_MINUS, K_0 };
    for(int i = 0; i < 26; i++) if(keys[i] == k) return (char)('A' + i);
    return 0;
}
static char const *typed(int k, bool sh)
{
    static struct { uint8_t k; char const *plain, *shifted; } const t[] = {
        { K_0, "0", NULL }, { K_1, "1", NULL }, { K_2, "2", NULL }, { K_3, "3", NULL }, { K_4, "4", "[" }, { K_5, "5", "]" },
        { K_6, "6", NULL }, { K_7, "7", "π" }, { K_8, "8", NULL }, { K_9, "9", NULL }, { K_DOT, ".", NULL }, { K_EXP10, "E", NULL },
        { K_PLUS, "+", NULL }, { K_MINUS, "-", NULL }, { K_MUL, "*", NULL }, { K_DIV, "/", NULL }, { K_LPAR, "(", "=" },
        { K_RPAR, ")", NULL }, { K_COMMA, ",", ":" }, { K_XTT, "x", NULL }, { K_FRAC, "/", NULL }, { K_SQUARE, "²", "log" },
        { K_POW, "^", NULL }, { K_SQRT, "√", NULL }, { K_EXP, "e", "ln" }, { K_SIN, "sin", NULL }, { K_COS, "cos", NULL },
        { K_TAN, "tan", NULL },
    };
    if(sh && os_extras && (k == K_6 || k == K_MUL)) return k == K_6 ? "{" : "}";     /* CG100+ */
    for(unsigned i = 0; i < sizeof t / sizeof *t; i++) if(t[i].k == k) return sh ? t[i].shifted : t[i].plain;
    return NULL;
}
static void type(char const *s) { if(put(cur, 0, s, (int)strlen(s)) && (!s[1] || ((s[0] & 0x80) && !s[2]))) os_typed(); }

ted_more_t const *ted_more;
static void type_back(char const *s, int back) { if(s) { type(s); cur -= back; want_x = -1; } }

static bool is_move(int k) { return k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDOWN; }
static void move(int k, bool sh)
{
    int r = row_of(cur);
    if(k == K_LEFT || k == K_RIGHT) {
        want_x = -1;
        if(sh) cur = k == K_LEFT ? row[r] : last_of(r);
        else if(k == K_LEFT) cur = before(cur);
        else if(cur < tn) cur += len_at(cur);
        return;
    }
    if(want_x < 0) want_x = x_of(r, cur);
    int page = k == K_PGUP || k == K_PGDOWN ? ROWS - 1 : 1;
    int to = sh ? k == K_UP || k == K_PGUP ? 0 : nrow - 1 : k == K_UP || k == K_PGUP ? r - page : r + page;
    if(to < 0) to = 0;
    if(to > nrow - 1) to = nrow - 1;
    if(to != r) cur = place(to, want_x);
    page_on(k, to, nrow);
}

static void take_mark(bool cut)
{
    int a = mark < cur ? mark : cur, n = (mark < cur ? cur : mark) - a;
    marking = false;
    if(!n) return;
    char *c = malloc(n);
    if(!c) { popup_message("Not enough memory", NULL, draw); return; }
    memcpy(c, tb + a, n);
    free(clip);
    clip = c;
    clip_n = n;
    if(cut) put(a, n, "", 0);
}

static void find(bool ask)
{
    if(ask || !word[0]) {
        char w[24] = "";
        if(!popup_filename("Find:", w, 20, draw)) return;
        strcpy(word, w);
    }
    for(int i = 1; i <= tn; i++) {              /* from after the cursor, round to it */
        int p = (cur + i - (ask ? 1 : 0)) % (tn ? tn : 1);
        if(((uint8_t)tb[p] & 0xc0) != 0x80 && cudb_here(tb + p, tn - p, word)) { cur = p; want_x = -1; return; }
    }
    popup_message("Not found", word, draw);
}

static void tools(void)
{
    static popitem_t const it[] = { { LANG_ID(2268, "Save"), NULL, 0 }, { "Undo", NULL, 0 }, { "Redo", NULL, 0 }, { "Select Text", NULL, 0 },
        { "Paste", NULL, 0 }, { "Find", NULL, 0 }, { "Find Next", NULL, 0 }, { "Go to Start", NULL, 0 }, { "Go to End", NULL, 0 } };
    popup_whole_frame = true;
    int r = popup_list("Tools", it, 9, 0, draw);
    popup_whole_frame = false;
    if(r == 0 && save()) popup_complete("Complete!", draw);
    if(r == 1 || r == 2) undo(r == 2);
    if(r == 3) { marking = true; mark = cur; }
    if(r == 4 && clip) put(cur, 0, clip, clip_n);
    if(r == 5 || r == 6) find(r == 5);
    if(r == 7) cur = 0;
    if(r == 8) cur = tn;
    want_x = -1;
}

/* false: stay (Cancel, or it could not be saved) */
static bool leave(void)
{
    static char const *const yn[3] = { "Yes", "No", "Cancel" };
    if(part_keep) return true;
    if(dirty) {
        int r = popup_ask("Save this file?", yn, 3, draw);
        if(r != 0 && r != 1) return false;
        if(r == 0 && !save()) return false;
    }
    dirty = false;
    forget_draft();
    return true;
}

/* the text is in: until it is left; true: HOME */
static bool edit(void)
{
    vars_app_hook(part_keep ? keep_part : keep_draft);
    key_wait_release();
    bool home = false, shift_was = false;
    while(1) {
        draw_with(true);
        dupdate();
        os_mod_own = true;
        int k = key_wait();
        os_mod_own = false;
        if(os_type_again()) shift = shift_was;
        else if(k != K_SHIFT) shift_was = shift;
        if(k == K_HOME) { os_home_clear(); if(leave()) { home = true; break; } continue; }
        if(k == K_UNDO || k == K_REDO) { shift = marking = false; undo(k == K_REDO); continue; }
        if(k == K_SHIFT) { shift = !shift; continue; }
        bool sh = shift;
        shift = false;
        if(is_move(k)) { move(k, sh); continue; }
        if(marking) {
            if(k == K_OK || k == K_EXE) take_mark(false);
            else if(k == K_DEL) take_mark(true);
            else marking = false;
            continue;
        }
        if(k == K_ALPHA) { letters = !letters; continue; }
        if(sh) {
            if(k == K_0) { marking = true; mark = cur; continue; }
            if(k == K_DOT) { if(clip) put(cur, 0, clip, clip_n); continue; }
            int back = 0;
            char const *s = ted_more ? ted_more->key(k, true, tb, tn, cur, &back) : NULL;
            if(!s) s = typed(k, true);
            type_back(s, back);
            continue;
        }
        if(k == K_BACK) { if(leave()) break; continue; }
        if(k == K_TOOLS) { tools(); continue; }
        if(k == K_VARIABLE) { letter_case = (letter_case + 1) % 3; continue; }
        if(k == K_CATALOG) { int back = 0; char const *s = ted_more ? ted_more->pick(draw, tb, tn, cur, &back) : sign(); type_back(s, back); continue; }
        if(k == K_FORMAT && ted_more) { ted_more->show(tb, tn); continue; }
        if(k == K_OK || k == K_EXE) { type("\n"); continue; }
        if(k == K_DEL) { int p = before(cur); if(cur) put(p, cur - p, "", 0); continue; }
        if(letters) {
            char c[2] = { ted_letter(k), 0 };
            if(c[0] && (letter_case == 2 || (letter_case == 0 && !sentence_start()))) c[0] += 32;
            if(k == K_DOT) c[0] = ' ';
            if(k == K_EXP10) c[0] = '"';
            if(c[0]) { type(c); continue; }
        }
        int back = 0;
        char const *s = ted_more ? ted_more->key(k, false, tb, tn, cur, &back) : NULL;
        if(!s) s = typed(k, false);
        type_back(s, back);
    }
    if(!part_keep) close_text();
    key_wait_release();
    return home;
}

bool ted_part(char const *name, char **text, int *n, int at, void (*keep)(char const *b, int n))
{
    drafted = false;
    if(!take(*text, *n)) { close_text(); popup_message("Not enough memory", NULL, NULL); return false; }
    snprintf(title, sizeof title, "%s", name);
    letter_case = ted_more && ted_more->small ? 2 : 0;
    cur = at < 0 ? 0 : at > tn ? tn : at;
    part_keep = keep;
    bool home = edit();
    part_keep = NULL;
    tb[tn] = 0;                             /* (the editor's own block becomes the caller's) */
    char *b = realloc(tb, tn + 1);
    if(!b) b = tb;
    free(*text);
    *text = b;
    *n = tn;
    tb = NULL;
    close_text();
    return home;
}

static void set_path(char const *p)
{
    snprintf(path, sizeof path, "%s", p);
    char const *b = strrchr(p, '\\');
    fx_shown(b ? b + 1 : p, title, sizeof title);
    char const *e = strrchr(p, '.');
    letter_case = e && (!strcmp(e, ".py") || !strcmp(e, ".csv") || !strcmp(e, ".PY") || !strcmp(e, ".CSV")) ? 2 : 0;
}

bool ted_open(char const *p, void (*behind)(void))
{
    int n = file_size(p);
    char *b = n >= 0 && n <= TED_MAX ? malloc(n + 1) : NULL;
    bool read = b && (!n || file_read(p, b, n) == n);
    if(read && !ted_is_text(b, n)) {
        free(b);
        popup_message("Not a text file:", "it can't be edited.", behind);
        return false;
    }
    bool ok = read && take(b, n);
    free(b);
    if(!ok) {
        close_text();
        popup_message(read ? "Not enough memory" : "Can't read this file", NULL, behind);
        return false;
    }
    set_path(p);
    return edit();
}

bool ted_restore(void (*behind)(void))
{
    int n = file_size(DRAFT);
    if(n < 0) return false;
    char *b = n > 6 && n <= 2 * TED_MAX + FX_PATH + 8 ? malloc(n) : NULL;
    char const *end = b && file_read(DRAFT, b, n) == n && !memcmp(b, "CGD1", 5) ? memchr(b + 5, 0, n - 5) : NULL;
    int h = end ? (int)(end - b) + 1 : 0;
    /* (a draft damaged, or of a file that may not be written: dropped) */
    if(!end || h - 6 > FX_PATH || h < 7 || fx_protected(b + 5) || !ted_is_text(b + h, n - h) || n - h > 2 * TED_MAX) {
        bool memory = n > 6 && !b;
        free(b);
        if(!memory) file_delete(DRAFT);
        return false;
    }
    static char const *const what[2] = { "Open it", "Discard" };
    char q[2 * FILE_NAME_MAX + 40], s[2 * FILE_NAME_MAX + 2];
    char const *base = strrchr(b + 5, '\\');
    fx_shown(base ? base + 1 : b + 5, s, sizeof s);
    snprintf(q, sizeof q, "%s\n%s", TR("Text not saved:"), s);
    int r = popup_ask(q, what, 2, behind);
    bool home = false;
    if(r == 1) file_delete(DRAFT);
    if(r == 0 && take(b + h, n - h)) {
        set_path(b + 5);
        dirty = drafted = true;
        undo_saved = -1;
        free(b);
        return edit();
    }
    if(r == 0) { close_text(); popup_message("Not enough memory", NULL, behind); }
    free(b);
    return home;
}