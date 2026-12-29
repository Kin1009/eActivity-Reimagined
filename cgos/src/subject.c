/* CG100+: the subjects a person takes (subject.h) */
#include "subject.h"
#include "os.h"
#include "osfont.h"
#include "settings.h"
#include "theme.h"
#include "parts.h"
#include "catalog.h"
#include "cs.h"
#include "x_eqx.h"
#include "x_solve.h"
#include "notes.h"
#include "lang.h"
#include "vnsch.h"
#include "sci.h"           /* (last: its letters would be cas.h's names) */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

void calc_save_settings(void);
extern bopti_image_t img_sys_status;

static bool maths_there(void) { return PART_THERE(solve); }
static bool further_there(void) { return PART_THERE(solve) && PART_THERE(furth); }
static bool bio_there(void) { return PART_THERE(bio); }
static bool chem_there(void) { return PART_THERE(chem); }
static bool phys_there(void) { return PART_THERE(phys); }
static bool cs_is_there(void) { return PART_THERE(cs); }
static bool gcse_there(void) { return (vn_mode() && PART_THERE(vn)) || (PART_THERE(gcse) && PART_THERE(cas)); }
static bool maths_run(void) { return xq_solve_from(XS_PFRAC, catalog_behind); }
static bool further_run(void) { return xq_solve_from(XS_FZ, catalog_behind); }
static bool bio_run(void) { return sci_run(&sci_bio); }
static bool chem_run(void) { return sci_run(&sci_chem); }
static bool phys_run(void) { return sci_run(&sci_phys); }
/* Vietnamese: the cell is school maths, with GCSE's screens one row below its grades */
static bool gcse_run(void)
{
    if(!vn_mode() || !PART_READY(vn, NULL)) return sci_run(&sci_gcse);      /* (missing: it says which file) */
    while(1) {
        int const r = vn_open(true, PART_THERE(gcse) && PART_THERE(cas));
        if(r != VN_OLD) return r == VN_HOME;
        if(sci_run(&sci_gcse)) return true;
    }
}

#define B(b) (1 << BD_##b)
/* (Biology, Chemistry, Physics and Computer Science were made from AQA's specifications: no other board has anything of its own there) */
subject_t const subjects[NSJ] = {
    [SJ_MATHS] = { "A-level Maths", "maths", NULL, "maths math mathematics alevel level", ".CGMATHS.CGP", B(AQA) | B(EDEXCEL), false, maths_there, maths_run, "Solve a Question" },
    [SJ_FURTHER] = { "Further Maths", "further", NULL, "further maths mathematics alevel level", ".CGFURTH.CGP", B(AQA) | B(EDEXCEL) | B(OCR) | B(MEI) | B(ALL), false, further_there, further_run, "Solve a Question" },
    [SJ_BIO] = { "Biology", "biology", "Biology", "biology bio", ".CGBIO.CGP", B(AQA), false, bio_there, bio_run, NULL },
    [SJ_CHEM] = { "Chemistry", "chemistry", "Chemistry", "chemistry chem", ".CGCHEM.CGP", B(AQA), false, chem_there, chem_run, NULL },
    [SJ_PHYS] = { "Physics", "physics", "Physics", "physics", ".CGPHYS.CGP", B(AQA), false, phys_there, phys_run, NULL },
    [SJ_CS] = { "Computer Science", "computing", "Comp Science", "computer science computing", ".CGCS.CGP", B(AQA), false, cs_is_there, cs_run, NULL },
    [SJ_GCSE] = { "GCSE Maths", "gcse", "GCSE Maths", "gcse maths mathematics higher", ".CGGCSE.CGP", B(AQA) | B(EDEXCEL), true, gcse_there, gcse_run, NULL },
};
_Static_assert(NSJ <= NSJ_MAX, "SI_SUBJ has no number left");

static char const *const bd_name[NBD] = { "AQA", "Edexcel", "OCR", "OCR MEI", "All boards" };
static char const *const bd_key[NBD] = { "aqa", "edexcel", "ocr", "mei", "all" };
char const *board_name(int b) { return bd_name[b]; }

bool subject_taken(int s) { return os_extras && set_v[SI_SUBJ + s] > SUBJ_NO; }
bool subject_on(int s) { return subject_taken(s) && subjects[s].there(); }
bool subject_shown(int s)
{
    bool sci = s == SJ_BIO || s == SJ_CHEM || s == SJ_PHYS;
    return subject_taken(s) || (vn_mode() && s == SJ_GCSE) || (os_extras && sci && !(subject_taken(SJ_BIO) || subject_taken(SJ_CHEM) || subject_taken(SJ_PHYS)));
}
bool subject_maths(void) { return subject_taken(SJ_MATHS) || subject_taken(SJ_FURTHER); }
static int first_board(int s) { int b = 0; while(!(subjects[s].boards >> b & 1)) b++; return b; }
int subject_board(int s)
{
    int b = set_v[SI_SUBJ + s] - SUBJ_ON(0);
    return subject_taken(s) && b < NBD && subjects[s].boards >> b & 1 ? b : first_board(s);
}
bool subject_choice(int s) { return subjects[s].boards & (subjects[s].boards - 1); }
void subject_set(int s, int board)
{
    uint8_t v = board < 0 ? SUBJ_NO : (uint8_t)SUBJ_ON(subjects[s].boards >> board & 1 ? board : first_board(s));
    if(set_v[SI_SUBJ + s] == v) return;
    set_v[SI_SUBJ + s] = v;
    set_v[SI_BOARD] = subject_old_board();
    subject_moved = true;
    calc_save_settings();
}
bool subject_moved;
bool subject_asked(void) { return set_v[SI_SUBJASKED] == 1; }
void subject_answered(void)
{
    if(subject_asked()) return;
    set_v[SI_SUBJASKED] = 1;
    calc_save_settings();
}

/* V210NOTES (notes.h) */
char const *const notes_file[NSJ] = { [SJ_MATHS] = ".CGNMATHS.CGP", [SJ_FURTHER] = ".CGNFURTH.CGP", [SJ_BIO] = ".CGNBIO.CGP", [SJ_CHEM] = ".CGNCHEM.CGP",
    [SJ_PHYS] = ".CGNPHYS.CGP", [SJ_CS] = ".CGNCS.CGP", [SJ_GCSE] = ".CGNGCSE.CGP" };
bool notes_there(int s) { return os_extras && s >= 0 && s < NSJ && notes_files() >> s & 1 && PART_THERE(nview); }
bool notes_home_can(void)
{
    bool any = false;
    for(int s = 0; s < NSJ; s++) any |= subject_taken(s) && notes_there(s);
    return any;
}
bool notes_lead(bool solve, char const *name, note_hit_t *to) { return notes_home_can() && notes_for(solve, name, to); }

static int8_t using = SJ_MATHS;
int subject_use(int s) { int was = using; using = (int8_t)s; return was; }
int subject_in_use(void) { return using; }

/* one with an icon that opens nothing would only be in the way: its part has to be there */
int subject_cell(int c)
{
    for(int s = 0; s < NSJ; s++) if(subjects[s].cell && subject_on(s) && !c--) return s;
    return -1;
}
int subject_cells(void)
{
    int n = 0;
    while(subject_cell(n) >= 0) n++;
    return n;
}

//--- Settings, and the installer's answers ------------------------------------------------------------------------------------

/* What CG100+ showed before the list: with an exam board all of it, GCSE Maths with that board only. 1.0 had A-level Maths and none of the
   others (they are new, and the tour asks) */
void subject_carry(int board)
{
    for(int s = 0; s < NSJ; s++) set_v[SI_SUBJ + s] = board < 0 ? SUBJ_NO : SUBJ_ON(first_board(s));
    if(board < 0 || board != 2) set_v[SI_SUBJ + SJ_GCSE] = SUBJ_NO;
    set_v[SI_SUBJ + SJ_MATHS] = board == 2 ? SUBJ_NO : SUBJ_ON(board == 1 ? BD_EDEXCEL : BD_AQA);
    if(board >= 0) set_v[SI_SUBJ + SJ_FURTHER] = board == 2 ? SUBJ_NO : SUBJ_ON(BD_ALL);
}
/* (an older CG100+ that reads this file, after going back a version, knows AQA, Edexcel, GCSE) */
uint8_t subject_old_board(void)
{
    bool a = set_v[SI_SUBJ + SJ_MATHS] > SUBJ_NO || set_v[SI_SUBJ + SJ_FURTHER] > SUBJ_NO;
    return !a && set_v[SI_SUBJ + SJ_GCSE] > SUBJ_NO ? 2 : set_v[SI_SUBJ + SJ_MATHS] == SUBJ_ON(BD_EDEXCEL);
}

#define ANSWERS "CGSUBJ.TXT"
bool subject_took;
static int word_in(char const **p, char const *const *words, int n, int step)      /* the word at *p (small or capital letters); -1: none of them */
{
    char w[16];
    int k = 0;
    while(**p == ' ' || **p == '\t') (*p)++;
    while(isalpha((uint8_t)**p)) { if(k < 15) w[k++] = (char)(**p | 32); (*p)++; }
    while(**p == ' ' || **p == '\t') (*p)++;
    w[k] = 0;
    for(int i = 0; i < n; i++) if(!strcmp(w, *(char const *const *)((char const *)words + i * step))) return i;
    return -1;
}
/* "CG100+ subjects 1", then a line for each: "physics", "maths=edexcel". Lines it doesn't know are passed over: a newer installer's.
   With none that it knows nothing changes; the first line alone: none is taken */
bool subject_take_text(char const *t)
{
    static char const head[] = "CG100+ subjects ";
    if(strncmp(t, head, sizeof head - 1)) return false;
    int8_t b[NSJ];
    int n = 0;
    bool none = strchr(t, '\n') != NULL;
    memset(b, -1, sizeof b);
    while(*t) {
        t += strcspn(t, "\n");
        if(*t) t++;
        char const *p = t;
        int s = word_in(&p, &subjects[0].key, NSJ, sizeof *subjects);
        if(s < 0) { t += strspn(t, " \t\r"); if(*t && *t != '\n') none = false; continue; }
        int bd = *p == '=' ? (p++, word_in(&p, bd_key, NBD, sizeof *bd_key)) : -1;
        b[s] = (int8_t)(bd >= 0 && subjects[s].boards >> bd & 1 ? bd : first_board(s));
        n++;
    }
    for(int s = 0; (n || none) && s < NSJ; s++) subject_set(s, b[s]);
    return n || none;
}
bool subject_take(void)
{
    char t[402];
    if(!os_extras) return false;                    /* (it waits: with the + off this is Casio's) */
    int n = file_read(ANSWERS, t, 400);
    if(n <= 0) return false;
    t[n > 400 ? 400 : n] = 0;
    subject_took = true;                                    /* (one that can't be read goes too; the tour asks then) */
    calc_save_settings();
    if(!subject_take_text(t)) return false;
    subject_answered();
    return true;
}
void subject_take_done(void)
{
    if(subject_took) file_delete(ANSWERS);
    subject_took = false;
}

//--- The page -----------------------------------------------------------------------------------------------------------------

#define ROW_H 20
#define HOW_TO_ADD "Add it with the installer: Your subjects"       /* (its button's name) */
int subject_lit;
bool subject_next;
static void draw_row(int s, int y)
{
    bool on = subject_taken(s), hl = s == subject_lit, there = subjects[s].there();
    uint16_t fg = hl ? OS_WHITE : OS_BLACK, dim = hl ? OS_WHITE : 0x7bef;
    if(hl) {
        drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + ROW_H - 1, OS_BLACK);
        theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + ROW_H - 1);
    }
    /* the box, 13 x 13, 2 px lines; ticked: Casio's tick in it */
    int x0 = FR_X + 9, y0 = FR_Y + y + 3;
    drect(x0, y0, x0 + 13, y0 + 13, fg);
    drect(x0 + 2, y0 + 2, x0 + 11, y0 + 11, hl ? OS_BLACK : OS_WHITE);
    if(hl) theme_sel_rect(x0 + 2, y0 + 2, x0 + 11, y0 + 11);
    for(int i = 0; on && i < 8; i++) {
        int c = i < 3 ? 6 + i : 8 - (i - 2);
        drect(x0 + 3 + i, y0 + c - 1, x0 + 3 + i, y0 + c + 1, fg);
    }
    os_text(FR_X + 31, FR_Y + y + 1, OSF_MENU, fg, subjects[s].name);
    /* right: its board, with an arrow where there is a choice */
    bool pick = there && subject_choice(s);
    char const *v = !there ? "Not installed" : pick ? (on ? board_name(subject_board(s)) : "") : "Made for AQA";
    int right = at_right(pick ? 354 : 370);
    os_text(FR_X + right - os_text_width(OSF_MENU, v), FR_Y + y + 1, OSF_MENU, pick ? fg : dim, v);
    if(pick) for(int r = 0; r < 6; r++) {
        drect(FR_X + at_right(362) + r, FR_Y + y + 4 + r, FR_X + at_right(363) + r, FR_Y + y + 4 + r, fg);
        drect(FR_X + at_right(362) + r, FR_Y + y + 15 - r, FR_X + at_right(363) + r, FR_Y + y + 15 - r, fg);
    }
}
void subject_rows(int y0) { for(int s = 0; s < NSJ; s++) draw_row(s, y0 + ROW_H * s); }

bool subject_key(int k, void (*behind)(void))
{
    if(k == K_UP || k == K_DOWN) { subject_lit = list_step(k, subject_lit, NSJ + subject_next); return true; }
    int const lit = subject_lit;
    if(k != K_OK || lit == NSJ) return false;
    subject_t const *j = &subjects[lit];
    bool on = subject_taken(lit), there = j->there();
    if(!there || !subject_choice(lit)) subject_set(lit, on ? -1 : first_board(lit));
    else {
        char const *names[NBD + 1];
        int8_t val[NBD + 1];
        int n = 0, cur = 0;
        for(int b = 0; b < NBD; b++) if(j->boards >> b & 1) { if(on && b == subject_board(lit)) cur = n; val[n] = (int8_t)b; names[n++] = bd_name[b]; }
        if(on) { val[n] = -1; names[n++] = "Not taken"; }
        char t[32];
        snprintf(t, sizeof t, "%s:", TR(j->name));
        int p = popup_choose_at(t, names, n, on ? cur : -1, behind);
        if(p < 0) return true;
        subject_set(lit, val[p]);
    }
    /* ticked, and its file isn't there: how to get it, once, here */
    if(!there && !on) {
        char t[40];
        snprintf(t, sizeof t, "Your subjects (%s)", j->file);
        popup_tip = true;
        popup_message3("This subject isn't installed", "Add it with the installer:", t, behind);
    }
    return true;
}

static void draw(void)
{
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "My Subjects");
    subject_rows(50);
    os_text(FR_X + 8, FR_Y + 50 + ROW_H * NSJ + 6, OSF_MENU, 0x001f,
        !subject_taken(subject_lit) ? "OK: I study this" : !subjects[subject_lit].there() ? HOW_TO_ADD : subjects[subject_lit].cell ? "It has an icon on HOME" : "Its questions are in Solve a Question");
}
bool subject_page(void) { return subject_page_at(0); }
bool subject_page_at(int s)
{
    key_wait_release();
    subject_lit = s;
    subject_next = subject_moved = false;
    while(1) {
        draw();
        dupdate();
        int k = key_wait();
        if(k == K_HOME) return true;
        if(k == K_BACK || k == K_LEFT || k == K_AC) return false;
        if(k == K_RIGHT || k == K_EXE) k = K_OK;
        subject_key(k, draw);
        if(subject_moved) subject_answered();
    }
}
