/* EACT4: typing an eActivity page's note lines (eact_note.h). */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "cudb.h"
#include "latex.h"
#include "cards.h"
#include "g4e.h"
#include "eact_note.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void db_status(char const *text);

//--- Signs --------------------------------------------------------------------------------

static uint16_t const more_chars[] = {
    '.', ',', '?', '!', '\'', '"', ':', ';', '-', '_', '(', ')', '[', ']',
    '{', '}', '<', '>', '=', '+', '*', '/', '\\', '|', '&', '@', '#', '%',
    '$', '~', '^', '`', 0x10, 0x12, 0x11, 0xE5BE, 0xA9, 0xB9, 0x86, 0x8C, 0x7F53, 0x7F54, 0xE5C2,
    0xE5C3, 0xE5CA, 0xE5D0, 0xE5D1, 0xE5D2, 0xE5D3, 0xE690, 0xE691, 0xE692, 0xE693, 0xE694, 0x13, 0xE6D6, 0xE6DB,
    0xE640, 0xE641, 0xE642, 0xE643, 0xE644, 0xE645, 0xE646, 0xE647, 0xE64A, 0xE64B, 0xE64D, 0xE64F, 0xE650, 0xE651,
    0xE653, 0xE655, 0xE657, 0xE658, 0xE542, 0xE543, 0xE547, 0xE54A, 0xE54F, 0xE551, 0xE555, 0xE557, 0xE558, 0xE6C3,
    0xE6A3, 0xE6A4, 0xE6A5, 0xE6A6, 0xE6A9, 0xE6AC, 0xE5AD, 0xE5E2, 0xE501, 0xE507, 0xE508, 0xE50A, 0xE512, 0xE517,
    0xE601, 0xE602, 0xE605, 0xE607, 0xE608, 0xE609, 0xE60A, 0xE60B, 0xE612, 0xE614, 0xE617, 0xE61A, 0xE6C4,
};
#define MORE_N ((int)(sizeof more_chars / sizeof *more_chars))
#define MORE_W 14
#define PAGES (1 + LX_GROUPS)

int note_sign(void (*behind)(void), int *page, char const **latex, char const **text)
{
    static uint8_t at[PAGES];
    static char const *const names[PAGES] = { NULL, "Greek", "Maths", "Sets and Logic", "Arrows", "More Symbols", "Raised and Lowered" };
    int const cw = 21, ch = 19, x0 = 42;
    static char own[8];
    int was = -1, got = 0;
    bool first = true;
    if(*page < 0 || *page >= PAGES) *page = 0;
    key_wait_release();
    while(1) {
        char list[60][4];
        char const *name[60], *utf[60];
        int n = 0, sel = at[*page];
        for(; *page && n < 60; n++) if(!(utf[n] = latex_sign(*page - 1, n, list[n], &name[n]))) break;
        if(!*page) n = MORE_N;
        if(was != *page) first = true;
        was = *page;
        popup_under(behind, &first);
        int const top = *page ? 48 : 30, high = *page ? 24 + 22 + 24 + ch * ((n + MORE_W - 1) / MORE_W) : 172, y0 = *page ? 82 : 41;
        popup_frame(top, high);
        if(*page) {
            os_text(OS_X + x0, OS_Y + 58, OSF_MENU, 0x001f, names[*page]);
            /* what the lit one is called in LaTeX */
            char t[32];
            snprintf(t, sizeof t, name[sel] ? "\\%s" : "", name[sel]);
            os_text_raw(OS_X + x0 + 4, OS_Y + y0 + 6 + ch * ((n + MORE_W - 1) / MORE_W), OSF_MENU, 0x8410, t);
        }
        for(int i = 0; i < n; i++) {
            char s[4];
            if(*page) memcpy(s, list[i], 4);
            else { int k = 0; if(more_chars[i] > 0xff) s[k++] = (char)(more_chars[i] >> 8); s[k++] = (char)more_chars[i]; s[k] = 0; }
            int const x = OS_X + x0 + i % MORE_W * cw, y = OS_Y + y0 + i / MORE_W * ch, w = os_text_raw_width(OSF_MENU, s);
            if(i == sel) {
                drect(x, y - 1, x + cw - 1, y + ch - 2, OS_BLACK);
                theme_sel_rect(x, y - 1, x + cw - 1, y + ch - 2);
            }
            os_text_raw(x + (cw - w) / 2, y, OSF_MENU, i == sel ? OS_WHITE : OS_BLACK, s);
        }
        static char const *const keys[] = { "EXE", "OK", "~", "More symbols", "BACK", "Cancel", NULL };
        card_hints(keys);
        dupdate();
        int const k = key_wait();
        if(k == K_UP) sel -= MORE_W;
        if(k == K_DOWN) sel += MORE_W;
        if(sel < 0) { sel += (n + MORE_W - 1) / MORE_W * MORE_W; while(sel >= n) sel -= MORE_W; }
        if(sel >= n) sel %= MORE_W;
        if(k == K_LEFT) sel = (sel + n - 1) % n;
        if(k == K_RIGHT) sel = (sel + 1) % n;
        at[*page] = (uint8_t)sel;
        if(k == K_NEXTTAB) *page = (*page + 1) % PAGES;
        if(k == K_PREVTAB) *page = (*page + PAGES - 1) % PAGES;
        if(k == K_OK || k == K_EXE) {
            *latex = *page ? name[sel] : NULL;
            *text = own;                    /* (as it stands there: an en dash looks like a minus and isn't one) */
            if(*page) *text = utf[sel];
            else if(more_chars[sel] == 0xE5CA) *text = "\xe2\x81\xbb\xc2\xb9";      /* (Unicode has no one sign for a raised -1) */
            else own[g4_utf8(more_chars[sel], own)] = 0;
            got = !*page ? more_chars[sel] : cudb_char_len(list[sel]) == 2 ? (uint8_t)list[sel][0] << 8 | (uint8_t)list[sel][1] : (uint8_t)list[sel][0];
            break;
        }
        if(k == K_BACK || k == K_AC || k == K_CATALOG || k == K_HOME) break;
    }
    key_wait_release();
    return got;
}

//--- The kinds of line ----------------------------------------------------------------------

char const *const note_kinds[NL_KINDS] = { "Text", "Title", "Heading", "Bullet Point", "Numbered", "Tick", "Cross", "Statement", "Formula", "Formula: Given", "Formula: Learn",
    "Definition", "Link to a Page", "Line Across", "Small Gap" };
static char const *const marks[NL_FORMULA] = { "", "# ", "## ", "- ", "1. ", "+ ", "! ", "> " };

static bool starts(char const *b, int n, char const *w) { int const k = (int)strlen(w); return n >= k && !memcmp(b, w, (size_t)k); }
static int number_of(char const *b, int n)          /* "12. ": 4, the bytes of it */
{
    int i = 0;
    while(i < n && b[i] >= '0' && b[i] <= '9') i++;
    return i && i + 1 < n && b[i] == '.' && b[i + 1] == ' ' ? i + 2 : 0;
}
int note_kind(char const *b, int n)
{
    if(starts(b, n, "```") || starts(b, n, "|")) return -1;
    if(!n) return NL_GAP;
    if(starts(b, n, "---")) return NL_RULE;
    if(starts(b, n, "$$") && n > 3) return b[n - 1] == '$' ? NL_FORMULA : !memcmp(b + n - 2, "en", 2) ? NL_GIVEN : NL_LEARN;
    if(*b == '[' && b[n - 1] == ')') return NL_LINK;
    if(number_of(b, n)) return NL_NUMBER;
    for(int i = NL_SAY; i > NL_TEXT; i--) if(starts(b, n, marks[i])) return i;
    for(int i = 1; i + 4 < n; i++) if(!memcmp(b + i, " :: ", 4)) return NL_DEF;
    return NL_TEXT;
}
char *note_as(char const *b, int n, int kind, int number, int *len)
{
    int const was = note_kind(b, n);
    char *o = malloc((size_t)n + 24);
    if(!o) return NULL;
    if(was >= NL_FORMULA && was <= NL_LEARN) {          /* (its words: the formula alone) */
        b += 2; n -= 2;
        while(n > 0 && b[n - 1] != '$') n--;
        n -= n >= 2 ? 2 : n;
    }
    else if(was == NL_NUMBER) { int const k = number_of(b, n); b += k; n -= k; }
    else if(was > NL_TEXT && was < NL_FORMULA) { int const k = (int)strlen(marks[was]); b += k; n -= k; }
    int k = 0;
    bool const formula = kind >= NL_FORMULA && kind <= NL_LEARN, one = n > 2 && *b == '$' && b[n - 1] == '$' && !memchr(b + 1, '$', (size_t)n - 2);
    if(formula && one) { b++; n -= 2; }
    if(formula) { o[k++] = '$'; o[k++] = '$'; }
    else if(kind == NL_NUMBER) k = snprintf(o, 14, "%d. ", number);
    else if(kind < NL_FORMULA) k = (int)strlen(strcpy(o, marks[kind]));
    bool const wrap = !formula && was >= NL_FORMULA && was <= NL_LEARN;
    if(wrap) o[k++] = '$';
    if(n > 0) for(int i = 0; i < n; i++) if(!(formula && b[i] == '$')) o[k++] = b[i];
    if(wrap) o[k++] = '$';
    if(formula) { o[k++] = '$'; o[k++] = '$'; }
    if(kind == NL_GIVEN || kind == NL_LEARN) { memcpy(o + k, kind == NL_GIVEN ? " given" : " learn", 6); k += 6; }
    *len = k;
    return o;
}
char const *note_new(int kind, int *at)
{
    static char const *const t[NL_KINDS] = { "", "# ", "## ", "- ", "1. ", "+ ", "! ", "> ", "$$$$", "$$$$ given", "$$$$ learn", " :: ", "[](page:)", "---", "" };
    *at = kind >= NL_FORMULA && kind <= NL_LEARN ? 2 : kind == NL_DEF ? 0 : kind == NL_LINK ? 1 : (int)strlen(t[kind]);
    return t[kind];
}

char const *const note_figs[] = { "Empty Drawing", "Graph", "Area under a Graph", "Shapes and Names", "Curly Arrows", "Forces", "Circuit", "Network", "Trace Table", "Numbers to Change", "Something Moving", "Step by Step" };
static char const *const figs[] = {
    "```fig 100\n\n```",
    "```fig 130\nview 30 10 340 120 -4 4 -5 5\naxes \"x\" \"y\"\ntick x 2 \"2\"\ntick y 2 \"2\"\nplot x^2-4 blue thick\ndot 2 0 3 red\n```",
    "```fig 130\nview 30 10 340 120 0 4 0 10\naxes \"x\" \"y\"\nplot x^2/2+1 1 3 fill:blue\nplot x^2/2+1 0 4 blue thick\ntick x 1 \"1\"\ntick x 3 \"3\"\ncap The area from 1 to 3.\n```",
    "```fig 110\nell 110 55 70 40 fill:green\ncircle 90 55 16 fill:purple\nlabel 90 55 230 30 \"First name\"\nlabel 150 70 230 80 \"Second name\"\n```",
    "```fig 90\ntext 90 45 \"H\" bold\nline 98 45 150 45\ntext 160 45 \"Br\" bold\ncurly 124 42 158 34 14 red\ntext 60 45 \"Nu:\" r\ncurly 62 40 84 40 12 red\n```",
    "```fig 120\nbox 150 45 60 34 \"m\" fill:grey\nline 60 80 300 80 thick\narrow 180 45 180 12 blue\nlabel 180 20 210 20 \"R\"\narrow 180 79 180 114 red\nlabel 180 108 210 108 \"mg\"\narrow 210 62 270 62 green\ntext 280 62 \"F\"\n```",
    "```fig 110\nline 60 20 300 20 300 90 200 90\nline 160 90 60 90 60 20\nbox 160 78 40 24 \"R\" fill:white\nline 172 10 172 30 full:white\nline 172 8 172 32\nline 180 14 180 26 thick\nbox 173 18 7 5 full:white\ntext 176 42 \"cell\"\n```",
    "```fig 130\nsize 12\nnode A 40 65\nnode B 150 25\nnode C 150 105\nnode D 270 65\nedge A B \"4\"\nedge A C \"3\"\nedge B D \"5\"\nedge C D \"7\"\nedge B C \"2\"\nnodes\n```",
    "```fig 90\ngrid 60 6 19 60 60 60\nrow \"i\" \"total\" \"output\" fill:blue bold\nrow \"1\" \"1\" \"\"\nrow \"2\" \"3\" \"\"\nrow \"3\" \"6\" \"6\"\n```",
    "```fig 130\nslider A 2 1 4 1 \"Height A\"\nslider B 1 1 4 1 \"Waves B\"\nview 30 10 340 120 0 6.3 -4 4\naxes \"x\" \"y\"\nplot A*sin(B*x) blue thick\n```",
    "```fig 100\nclock Z 6.3\nline 80 8 160 8 thick\nspring 120 8 120 45+15*cos(Z*2) 7 9 grey\nbox 106 45+15*cos(Z*2) 28 22 fill:blue\n```",
    "```fig 100\nbox 40 30 60 34 \"First\" fill:blue\nstep 2-\narrow 102 47 148 47\nbox 150 30 60 34 \"Then\" fill:green\nstep 3-\narrow 212 47 258 47\nbox 260 30 70 34 \"At last\" fill:yellow\nstep 1\ncap What there is to begin with.\nstep 2\ncap What happens next.\nstep 3\ncap How it ends.\n```",
};
int note_nfigs(void) { return (int)(sizeof figs / sizeof *figs); }
char const *note_fig(int i) { return figs[i]; }

int note_split(char const *b, int n)
{
    int e = 0;
    #define LINE(i) while(i < n && b[i] != '\n') i++
    LINE(e);
    if(starts(b, n, "```fig") || starts(b, n, "```code")) {
        for(int i = e; i < n; ) {
            i++;
            int const a = i;
            LINE(i);
            if(starts(b + a, n - a, "```")) return i;
        }
        return e;
    }
    if(n && *b == '|') while(e + 1 < n && b[e + 1] == '|') { e++; LINE(e); }
    #undef LINE
    return e;
}

//--- In the editor -------------------------------------------------------------------------

enum { IN_TEXT, IN_MATHS, IN_FIG, IN_CODE };
static int place(char const *b, int n, int at)
{
    int a = at, k = 0, in = IN_TEXT;
    for(int i = 0; i < at; ) {                      /* (between ``` and ```: a drawing or code) */
        if(starts(b + i, n - i, "```")) {
            int e = i;
            while(e < n && b[e] != '\n') e++;
            if(in) in = IN_TEXT;
            else if(e < at) in = starts(b + i, n - i, "```code") ? IN_CODE : IN_FIG;
        }
        while(i < at && b[i] != '\n') i++;
        i++;
    }
    if(in) return in;
    while(a > 0 && b[a - 1] != '\n') a--;
    for(; a < at; a++) k += b[a] == '$' && !(a && b[a - 1] == '\\') && !(a && b[a - 1] == '$');       /* ($$ is one sign) */
    return k & 1 ? IN_MATHS : IN_TEXT;
}
static char line[72];                               /* what is typed */
static char const *maths(char const *t, bool in, int *back)
{
    if(in) return t;
    snprintf(line, sizeof line, "$%s$", t);
    ++*back;
    return line;
}
static char const *key(int k, bool sh, char const *b, int n, int at, int *back)
{
    static struct { uint8_t k; bool sh, alone; int8_t back; char const *s; } const t[] = {      /* alone: it starts a formula */
        { K_FRAC, false, true, 3, "\\frac{}{}" }, { K_SQRT, false, true, 1, "\\sqrt{}" }, { K_SQRT, true, true, 3, "\\sqrt[]{}" }, { K_POW, false, true, 1, "^{}" },
        { K_SQUARE, false, false, 0, "^2" }, { K_SQUARE, true, true, 3, "\\log_{}()" }, { K_EXP, false, false, 1, "e^{}" }, { K_EXP, true, false, 0, "\\ln(" },
        { K_SIN, false, false, 0, "\\sin(" }, { K_COS, false, false, 0, "\\cos(" }, { K_TAN, false, false, 0, "\\tan(" }, { K_SIN, true, false, 0, "\\sin^{-1}(" },
        { K_COS, true, false, 0, "\\cos^{-1}(" }, { K_TAN, true, false, 0, "\\tan^{-1}(" }, { K_MUL, false, false, 0, "\\times " }, { K_DIV, false, false, 0, "\\div " },
        { K_EXP10, false, false, 1, "\\times10^{}" }, { K_7, true, false, 0, "\\pi " },
    };
    int const in = place(b, n, at);
    if(in > IN_MATHS) return NULL;
    for(unsigned i = 0; i < sizeof t / sizeof *t; i++) if(t[i].k == k && t[i].sh == sh && (in == IN_MATHS || t[i].alone)) { *back = t[i].back; return maths(t[i].s, in == IN_MATHS, back); }
    return NULL;
}

typedef struct { char const *name, *text; int8_t back; } give_t;
static give_t const gives[] = {
    { "Fraction", "\\frac{}{}", 3 }, { "Square Root", "\\sqrt{}", 1 }, { "Other Root", "\\sqrt[]{}", 3 }, { "Raised", "^{}", 1 }, { "Lowered", "_{}", 1 },
    { "Integral", "\\int \\,dx", 4 }, { "Integral with Limits", "\\int_{}^{} \\,dx", 9 }, { "dy/dx", "\\frac{dy}{dx}", 0 }, { "Sum", "\\sum_{r=1}^{n}{}", 1 }, { "Product", "\\prod_{r=1}^{n}{}", 1 },
    { "Limit", "\\lim_{x\\to }", 1 }, { "Logarithm", "\\log_{}()", 3 }, { "Absolute Value", "\\lvert \\rvert", 6 }, { "Matrix", "\\begin{bmatrix}&\\\\&\\end{bmatrix}", 17 },
    { "Column Vector", "\\begin{bmatrix}\\\\\\end{bmatrix}", 15 }, { "Determinant", "\\begin{vmatrix}&\\\\&\\end{vmatrix}", 17 }, { "Vector", "\\underline{}", 1 }, { "Bar over It", "\\overline{}", 1 },
    { "Dot over It", "\\dot{}", 1 }, { "Two Dots over It", "\\ddot{}", 1 }, { "Words", "\\text{}", 1 },
};
static give_t const drawn[] = {
    { "line x y x y ...", "line 20 20 100 20 ", 0 }, { "arrow x y x y ...", "arrow 20 20 100 20 ", 0 }, { "both x y x y", "both 20 20 100 20 ", 0 }, { "poly x y x y x y ...", "poly 20 60 60 10 100 60 ", 0 },
    { "curve x y x y x y ...", "curve 20 60 60 20 100 60 ", 0 }, { "shape x y x y x y ...", "shape 20 40 60 10 100 40 60 70 ", 0 }, { "circle x y r", "circle 60 40 20 ", 0 },
    { "ell x y rx ry turn", "ell 60 40 40 20 0 ", 0 }, { "arc x y r from to", "arc 60 40 20 0 90 ", 0 }, { "dot x y r", "dot 60 40 3 ", 0 }, { "box x y wide high \"words\"", "box 40 20 60 30 \"\" ", 2 },
    { "curly x y x y bend", "curly 20 40 100 40 14 red ", 0 }, { "spring x y x y turns half", "spring 40 10 40 60 7 9 ", 0 }, { "text x y \"words\"", "text 60 40 \"\" ", 2 },
    { "label x y tox toy \"words\"", "label 60 40 120 20 \"\" ", 2 }, { "math x y \"formula\"", "math 60 40 \"\" ", 2 }, { "num x y \"T = \" number figures \"s\"", "num 60 40 \"T = \" 2*pi 3 \"s\" ", 0 },
    { "cap words", "cap ", 0 }, { "view left top right bottom x0 x1 y0 y1", "view 30 10 340 100 0 10 0 10", 0 }, { "axes \"x\" \"y\"", "axes \"x\" \"y\"", 0 }, { "tick x 2 \"2\"", "tick x 2 \"2\"", 0 },
    { "plot x^2 from to", "plot x^2 0 3 blue ", 0 }, { "node A x y", "node A 40 40", 0 }, { "edge A B \"4\"", "edge A B \"\"", 1 }, { "to A B \"4\"", "to A B \"\"", 1 }, { "mark A C full:green green", "mark A C full:green green", 0 },
    { "nodes", "nodes", 0 }, { "size r", "size 12", 0 }, { "grid x y high wide wide ...", "grid 40 6 19 60 60 60", 0 }, { "row \"a\" \"b\" ...", "row \"\" \"\" \"\"", 7 }, { "step 2-", "step 2-", 0 },
    { "slider A start low high by \"name\"", "slider A 2 1 4 1 \"\"", 1 }, { "clock Z seconds", "clock Z 10", 0 }, { "let W=2*pi", "let W=2*pi", 0 },
    { "blue red green purple teal yellow grey white", "blue ", 0 }, { "fill:blue", "fill:blue ", 0 }, { "full:blue", "full:blue ", 0 }, { "thick thin dash dot bold", "thick ", 0 },
};
static give_t const lines[] = {
    { "Formula", "$$", 1 }, { "Formula on Its Own Line", "$$$$", 2 }, { "Bold", "****", 2 }, { "Heading", "## ", 0 }, { "Bullet Point", "- ", 0 }, { "Numbered", "1. ", 0 }, { "Tick", "+ ", 0 }, { "Cross", "! ", 0 },
    { "Statement", "> ", 0 }, { "Definition", " :: ", 0 }, { "Link to a Page", "[](page:)", 8 }, { "Link to a Form", "[](form:)", 8 }, { "Table", "|  |  |\n|---|---|\n|  |  |", 21 }, { "Drawing", "```fig 100\n\n```", 4 }, { "Code", "```code\n\n```", 4 },
};
static give_t const *give(char const *title, give_t const *g, int n, uint8_t *at, void (*behind)(void), bool raw)
{
    popitem_t it[40];
    for(int i = 0; i < n; i++) it[i] = (popitem_t){ g[i].name, NULL, raw ? POP_RAW : 0 };
    int const r = popup_list(title, it, n, *at, behind);
    if(r < 0) return NULL;
    *at = (uint8_t)r;
    return &g[r];
}
#define N(a) ((int)(sizeof a / sizeof *a))
static char const *sign_text(bool in, void (*behind)(void))
{
    static int page = 1;
    char const *name, *u;
    if(!note_sign(behind, &page, &name, &u)) return NULL;
    if(in && name) { snprintf(line, sizeof line, "\\%s ", name); return line; }
    return u;
}
static char const *pick(void (*behind)(void), char const *b, int n, int at, int *back)
{
    static uint8_t top, gi, di, li;
    int const in = place(b, n, at);
    give_t const *g = NULL;
    if(in == IN_CODE) return sign_text(false, behind);
    popitem_t it[4] = { { "Symbols", NULL, POP_CHEVRON }, { "LaTeX", NULL, POP_CHEVRON }, { in == IN_FIG ? "Drawing Words" : "Notes", NULL, POP_CHEVRON } };
    int const r = popup_list("Insert", it, in == IN_MATHS ? 2 : 3, top, behind);
    if(r < 0) return NULL;
    top = (uint8_t)r;
    if(!r) return sign_text(in == IN_MATHS, behind);
    if(r == 1) {
        if(!(g = give("LaTeX", gives, N(gives), &gi, behind, false))) return NULL;
        *back = g->back;
        return maths(g->text, in != IN_TEXT, back);
    }
    g = in == IN_FIG ? give("Drawing Words", drawn, N(drawn), &di, behind, true) : give("Notes", lines, N(lines), &li, behind, false);
    if(!g) return NULL;
    *back = g->back;
    return g->text;
}

bool note_look(char const *b, int n, char const *title)
{
    char why[40] = "";
    bool bad = false;
    for(int i = 0; i < n && !bad; ) {               /* (this one draws) */
        int const k = note_split(b + i, n - i);
        cudb_piece_t *p = cudb_piece_open(b + i, k);
        if(p) bad = cudb_piece_wrong(p, why);
        cudb_piece_close(p);
        i += k + 1;
    }
    if(!title && !bad) return true;
    os_clear();
    int y = 23, i = 0;
    while(i < n && y < FR_H) {
        int const k = note_split(b + i, n - i);
        cudb_piece_t *p = cudb_piece_open(b + i, k);
        if(!p) break;
        cudb_piece_draw(p, y, FR_H - 1, false);
        y += cudb_piece_high(p);
        cudb_piece_close(p);
        i += k + 1;
    }
    db_status(title ? title : "Can't be read");
    if(bad) popup_message("This can't be read:", why, NULL);
    else {
        dupdate();
        key_wait();
        key_wait_release();
    }
    return !bad;
}
static void look(char const *b, int n) { note_look(b, n, "Preview"); }

ted_more_t const *note_more(char const *b, int n)
{
    static ted_more_t const words = { pick, key, look, false }, small = { pick, key, look, true };
    return starts(b, n, "```") ? &small : &words;
}
