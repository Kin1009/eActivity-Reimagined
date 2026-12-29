/* CG100+ Help (UX2): what CG100+ adds to each app and how to type its commands, in short plain lines. The command
   list is read from the Catalog's help table (tools/mkcatalog.py HELP), so a new command shows here without a line of its own.
   V200ONB (Sayer, 26 Dec: "sucks"): a list of its parts, OK opens one, BACK is back at the list; and only for who wants it: SI_HELP, Off.

   Reached from Calculate's and HOME's TOOLS, SHIFT TOOLS in Calculate, System > CG100+ and the search.
   In a part: UP / DOWN a row, PGUP / PGDOWN a page, LEFT / RIGHT the part before / after. */
#include "os.h"
#include "lang.h"
#include "osfont.h"
#include "catalog.h"
#include "help.h"
#include "board.h"
#include "eval.h"
#include "readtext.h"
#include "menuanim.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern bopti_image_t img_calc_status, img_calc_status_deg, img_calc_status_gra;

enum { H_BODY, H_HEAD, H_MORE };            /* H_MORE: the rest of a wrapped line (indented) */
typedef struct { char t[84]; uint8_t style; uint16_t from; } hline_t;      /* from: which of the page's lines it is a row of */
static hline_t *rows;
static int nrows, cap, from, top;

#define TOP    27
#define PITCH  (rt_sized() ? rt_high() : 19)
#define LEFT_X 4
#define INDENT 14
#define MAXW   (FR_W - 12)

static void push(char const *t, int style)
{
    if(nrows == cap) {
        int c = cap ? 2 * cap : 128;
        hline_t *p = realloc(rows, c * sizeof *p);
        if(!p) return;
        rows = p;
        cap = c;
    }
    snprintf(rows[nrows].t, sizeof rows[nrows].t, "%s", t);
    rows[nrows].from = (uint16_t)from;
    rows[nrows++].style = (uint8_t)style;
}

/* a line of words, cut where the screen ends; the rest goes on indented rows */
static void add(char const *s, int style)
{
    from++;
    char buf[84] = "";
    int n = 0, first = 1;
    while(*s) {
        int w = 0;
        while(s[w] && s[w] != ' ') w++;
        char try_[84];
        if(n + w + 1 >= (int)sizeof try_) w = sizeof try_ - n - 2;
        memcpy(try_, buf, n);
        if(n) try_[n] = ' ';
        memcpy(try_ + n + (n ? 1 : 0), s, w);
        try_[n + (n ? 1 : 0) + w] = 0;
        int room = MAXW - (style == H_HEAD ? 0 : INDENT) - (first ? 0 : INDENT);
        if(n && rt_width(try_, style == H_HEAD && rt_sized()) > room) {
            push(buf, first ? style : H_MORE);
            first = 0;
            n = 0;
            buf[0] = 0;
            continue;
        }
        memcpy(buf, try_, sizeof buf);
        n = (int)strlen(buf);
        s += w;
        while(*s == ' ') s++;
    }
    if(n) push(buf, first ? style : H_MORE);
}

/* The parts: a line starting with '#' is a part's name, in the list and over it. */
static char const *const help_page[] = {
    "#Typing",
    "= is SHIFT then the ( key. Letters are ALPHA then a key.",
    "A point or a list is typed in brackets: (3,4).",
    "#Solving",
    "Type an equation and press EXE: x^2-5x+6=0 gives {2,3}.",
    "It solves for x, or for the one letter in it.",
    "More control: solve( , trigsolve( and simult( in the Catalog.",
    "#Old Calculations",
    "UP lights an old line. LEFT or RIGHT puts the cursor in it.",
    "Change it, press EXE: that line and every line under it are worked out again.",
    "Before EXE, BACK undoes the change. After it, SHIFT BACK does.",
    "OK or EXE on an old calculation or answer copies it into the new line. SETTINGS, Old Calculations can make it Work Out Again, as Casio does.",
    "#Finding Commands",
    "CATALOG > Algebra and CATALOG > Calculus hold CG100+'s commands.",
    "SHIFT CATALOG searches them all: type part of a name or a word like area.",
    "#Settings",
    "In Calculate, SETTINGS:",
    "Unlimited Integers: whole numbers up to 2700 digits (1000!). SHIFT FORMAT > Prime Factorization works on them too.",
    "Exact ln and e: answers like ln(2) and e^2 stay exact.",
    "Error Reasons: a line under Math ERROR that says why.",
    "Lowercase Letters: ALPHA letters show as a, b, c. They are the same memories A, B, C.",
    "In System > Display Settings:",
    "Large Text: bigger letters in lists and questions, where every row has room. The search, the Catalog and the pages keep theirs.",
    "Text Size: how large the letters of notes, results in lines and this Help are. There + and - change it too.",     /* V200FONT */
    "Colour-blind Safe: graph colours that stay apart for colour-blind eyes.",     /* V110FILES */
    "Theme > New Theme: your own colours. TOOLS there edits or copies a theme, or says how to share one as a file.",     /* V110MYTHEME */
    "#Graph&Table",
    "Graph tab, TOOLS > Graph Solve: Root, Maximum, Minimum, Intersection, x-Cal and y-Cal show the exact value in blue above Casio's decimals. TOOLS on a result: Show Working.",
    "Trace stops on roots, turning points, intercepts, crossings and asymptotes, and names them.",     /* v110trace */
    "Graph Solve > Key Points labels them all at once, for a sketch.",
    "TOOLS > Modify: a slider for each letter in y= (a, b, c). LEFT/RIGHT move it; the words at the top name the transformation.",     /* v110slider */
    "Any relation in x and y can be typed in a row: x\xe5\xc2+y\xe5\xc2=9, xy=4, y\xe5\xc2=x\xe5\xc3-x. With < or > from CATALOG (or TOOLS > Change Symbol) its region is shaded. Trace and Graph Solve go along the curve.",     /* v110implicit */
    "@EQ",
    "#Equation",
    "TOOLS > Formula Solver: Mechanics, Normal Distribution and Pure forms. Fill in what you know, Execute finds the rest.",
    "Type a letter in a field to get a formula instead of a number.",
    "Mechanics > Free Body: forces on a slope or a pulley, with the diagram and the Working.",
    "#Database",       /* V110LEARN */
    "@BD",              /* V110EDEXCEL: the exam board's line (board.c) */
    "#Statistics",
    "A test's result ends with H0, H1 and the conclusion in words.",
    "Distribution > Normal > TOOLS: find x, P, mu or sigma.",
    "#Tables and Files",                                            /* V110FILES */
    "Lists, Matrix, Spreadsheet and the Table: TOOLS > CSV > Save As puts the table in My files. The computer's installer copies it to Documents.",
    "Database > My files opens a CSV; TOOLS > CSV > Load reads one into the app.",
    "#Every App",                                                   /* V110DAILY */
    "SHIFT BACK undoes the last change in an editor. SHIFT OK redoes it.",
    "On a result, SHIFT 0 then Copy. Then (SHIFT .) pastes it into any app.",
    "On HOME, HOME again lists the apps used last.",
    "#Python",                                                      /* PY129 */
    "It is MicroPython 1.29, newer than Casio's. Scripts written for Casio's Python run as they did.",
    "open() reads and writes your own files. The os module lists, renames and deletes them. CG100+'s and Casio's files are protected.",
    "More to import: statistics, fractions, datetime, time, itertools, json, re, cmath and others. CATALOG lists what each one has.",
    "print(f\"{x:.2f}\") shows x to two decimals.",
    "AC stops a script. After an error, Editor opens at the line it is in.",
    "#All Commands",
    "Each is typed as shown. What comes after \"if you like\" can be left out.",
    "@CMD",
    NULL
};
static int part;                        /* the one that is open */
/* the i-th part's name in help_page; past the last one: where the list ends */
static char const *const *part_at(int i)
{
    char const *const *s = help_page;
    for(; *s; s++) if(**s == '#' && i-- == 0) break;
    return s;
}
static char const *part_name(int i, bool list) { return list ? NULL : *part_at(i) + 1; }
#ifdef M2_HOST
/* (SIM_FITALL, tests/v200langtexttest.py: the parts' names, in the language on show) */
void help_fit_all(void)
{
    extern void menu_name_fit(char const *full, char const *list);
    for(int i = 0; *part_at(i); i++) menu_name_fit(*part_at(i) + 1, NULL);
}
#endif

/* body text: one row group per sentence, without its full stop (the menu font's is a wide cell) */
static void body(char const *s)
{
    char part[200], own[640];
    if(lang_cur) { snprintf(own, sizeof own, "%s", TR(s)); s = own; }      /* (whole: its sentences may come in another order) */
    while(*s) {
        int n = 0;
        while(s[n] && !(s[n] == '.' && (s[n + 1] == ' ' || !s[n + 1])) && n < (int)sizeof part - 1) n++;
        memcpy(part, s, n);
        part[n] = 0;
        if(n) add(part, H_BODY);
        s += n;
        if(*s == '.') s++;
        while(*s == ' ') s++;
    }
}

static void build(void)
{
    rt_page();
    nrows = from = 0;
    char const *const *at = part_at(part);
    add(TR(*at + 1), H_HEAD);       /* (add() takes words that are in the language already) */
    while(*++at && **at != '#') {
        char const *s = *at;
        if(!strcmp(s, "@EQ")) {
            if(help_gt_equations)
                body("Function tab, header, Setup > Type > Equation: type any equation in x and Y, like x^2+Y^2=9 or cos(x)=sin(x), and it is drawn. TOOLS > Solve gives its exact solutions.");
            continue;
        }
        if(!strcmp(s, "@BD")) s = board()->help;
        if(!strcmp(s, "@CMD")) {
            char sig[80], line[160];
            char const *name;
            for(int k = 0; cat_help_command(k, sig, sizeof sig, &name); k++) {
                snprintf(line, sizeof line, "%s%s%s", sig, name ? "  " : "", name ? TR(name) : "");
                add(line, H_BODY);
            }
            continue;
        }
        body(s);
    }
}

static int shown(void) { return (FR_H - TOP) / PITCH; }
static void draw(void)
{
    rt_page();
    int const shown_ = shown();
    os_clear();
    os_status(ev_angle == ANGLE_DEG ? &img_calc_status_deg : ev_angle == ANGLE_GRA ? &img_calc_status_gra : &img_calc_status);     /* V110FIXES: it said Rad in Degree */
    for(int k = 0, y = TOP; k < nrows - top && page_row(y, PITCH, TOP, TO_PAGE); k++, y += PITCH, page_row_end()) {
        hline_t const *r = &rows[top + k];
        if(r->style == H_HEAD) {
            rt_text(FR_X + LEFT_X, FR_Y + y - !rt_sized(), 0x001f, r->t, rt_sized());
            if(k > 0)                           /* a dotted rule over a heading */
                for(int x = LEFT_X; x < FR_W - 8; x += 2) gint_vram[DWIDTH * (FR_Y + y - 2) + FR_X + x] = OS_BLACK;
        }
        else rt_text(FR_X + LEFT_X + INDENT + (r->style == H_MORE ? INDENT : 0), FR_Y + y - !rt_sized(), OS_BLACK, r->t, false);
    }
    /* the scrollbar, as Calculate's */
    int y0 = 24, y1 = FR_H - 3, track = y1 - y0 + 1;
    if(nrows > shown_) {
        int len = track * shown_ / nrows, t0 = y0 + track * top / nrows;
        if(t0 + len - 1 > y1) t0 = y1 - len + 1;
        y0 = t0; y1 = t0 + len - 1;
    }
    int x = FR_X + LIST_SB_X;          /* V101FIX: flush on the right edge */
    drect(x, FR_Y + y0, x, FR_Y + y1, OS_BLACK);
    drect(x - 1, FR_Y + y0 + 1, x - 1, FR_Y + y1 - 1, OS_BLACK);
    drect(x + 1, FR_Y + y0 + 1, x + 1, FR_Y + y1 - 1, OS_BLACK);
    rt_sign();
}

bool help_gt_equations = true;

/* one part; LEFT and RIGHT go on to its neighbours. K_BACK: the list again, K_HOME: HOME */
static int read_part(int n)
{
    int k;
    top = 0;
    build();
    key_wait_release();
    while(1) {
        int const page = shown(), max = nrows > page ? nrows - page : 0;
        if(top > max) top = max;
        if(top < 0) top = 0;
        draw();
        dupdate();
        k = key_wait();
        int const line = nrows ? rows[top].from : 0;
        if(rt_tools(k, draw)) {                 /* V200FONT: other letters: the line at the top stays there */
            int const at = rt_hold(top ? line : -1);
            build();
            for(top = 0; top < nrows - 1 && rows[top].from < at; top++) ;
        }
        else if(k == K_UP) top--;
        else if(k == K_DOWN) top++;
        else if(k == K_PGUP || k == K_PGDOWN) { top += k == K_PGUP ? 1 - page : page - 1; page_on(k, top, max + 1); }     /* V200HOLD */
        else if((k == K_RIGHT && part < n - 1) || (k == K_LEFT && part)) { part += k == K_RIGHT ? 1 : -1; top = 0; build(); anim_turn(); }
        else if(k == K_BACK || k == K_AC || k == K_EXE || k == K_HOME) break;
    }
    free(rows);
    rows = NULL;
    nrows = cap = 0;
    key_wait_release();
    return k == K_HOME ? K_HOME : K_BACK;
}

void help_run(void)
{
    int n = 0, first = 0;
    while(*part_at(n)) n++;
    for(part = 0; ; ) {
        int const p = menu_list("CG100+ Help", part_name, n, &part, &first);
        if(p < 0 || read_part(n) == K_HOME) break;
    }
    key_wait_release();
}
