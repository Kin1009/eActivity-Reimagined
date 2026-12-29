/* LOCK: the power-on password's screens (lock.h): the lock screen at every start
   and after ON, and System > Password & Username. Every page is drawn from the
   state in L, so any of them can lie behind a popup, and the lock screen can come
   up over any of them (OFF, then ON): it puts L back when it is open. */
#include "lock.h"
#include "osfont.h"
#include "theme.h"
#include "settings.h"
#include "math2d.h"
#include "website.h"
#include "exam.h"
#include "vars.h"
#include "owner.h"
#include "oshook.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLUE 0x001f
#define RED  0xf800
extern bopti_image_t img_sys_status;

char sys_alpha_char(int k);         /* sysapp.c: the letter and the digit of a key */
char sys_digit_char(int k);
bool sys_start_no(void (*behind)(void));    /* sysapp.c: CG100+ cannot start by itself here (it said why) */
void sys_names_draw(char const name[2][LOCK_NAME + 1], int cur, bool open, int abc);

#ifdef M2_HOST
void sim_frame_shown(char const *what);
static bool exam_on(void) { return getenv("SIM_INEXAM") != NULL; }
#else
static bool exam_on(void) { return exam_log_on((uint8_t const *)EXAM_LOG); }
#endif

//--- The state and the pages --------------------------------------------------

enum { P_LOCK, P_ASK, P_CODE, P_TYPE, P_SHOW, P_ON, P_NAMES };
enum { M_ASK, M_WRONG, M_BUSY };
enum { ABC_LOW, ABC_UP, ABC_NUM };
static struct {
    int page;
    char const *title, *line, *foot;
    char s[LOCK_PW + 1];
    int n, kind, msg, abc;
    char const *code;               /* P_SHOW */
} L;
static bool showing;                /* the lock screen is up */
bool lock_link;
static uint32_t wait_from;          /* the wait after wrong tries: when it began... */
static int wait_ms;                 /* ... and its length, 0: none */

static int wait_left(void)
{
    int left = wait_ms - (int)(cg_ms() - wait_from);
    if(!wait_ms) return 0;
    if(left <= 0 || left > wait_ms) wait_ms = left = 0;
    return left;
}
static void wait_start(void) { wait_ms = lock_wait_ms(); wait_from = cg_ms(); }

static void ctext(int y, osfont_t f, uint16_t c, char const *s)
{
    os_text(FR_X + (FR_W - os_text_width(f, s)) / 2, FR_Y + y, f, c, s);
}
static void rtext(int y, uint16_t c, char const *s)
{
    os_text(FR_X + at_right(366) - os_text_width(OSF_MENU, s), FR_Y + y, OSF_MENU, c, s);
}
static void bar(int y)
{
    drect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23, OS_BLACK);
    theme_sel_rect(FR_X, FR_Y + y, FR_X + list_end(false), FR_Y + y + 23);
}
/* the padlock (tools/mklock.py): where each picture starts, after the 256 colours */
extern uint8_t const *lock_pics;        /* rawpack.c */
enum { LOCK_BIG = 512, LOCK_ROW = LOCK_BIG + 42 * 52, LOCK_ROW_LIT = LOCK_ROW + 16 * 20 };
static void picture(int x, int y, int at, int w, int h)
{
    if(!lock_pics) return;
    uint8_t const *p = lock_pics + at;
    for(int r = 0; r < h; r++)
        for(int c = 0; c < w; c++) {
            int k = *p++;
            gint_vram[DWIDTH * (FR_Y + y + r) + FR_X + x + c] = (uint16_t)(lock_pics[2 * k] << 8 | lock_pics[2 * k + 1]);
        }
}
static void page_top(char const *t)
{
    os_clear();
    os_status(&img_sys_status);
    if(t) os_text(FR_X, FR_Y + 24, OSF_MATH, BLUE, t);
}
static void id_line(void)
{
    char id[16] = "ID: ";
    website_id(id + 4);
    os_text(FR_X + 18, FR_Y + at_bottom(189), OSF_MENU, OS_BLACK, id);
}
static char const *abc_name(void)
{
    static char const *const t[3] = { "ALPHA: abc", "ALPHA: ABC", "ALPHA: 123" };
    return t[L.abc];
}

/* n boxes with a dot in those typed, the next one blue */
static void boxes(int y)
{
    int n = L.kind, w = n > 6 ? 30 : 34, gap = n > 6 ? 8 : 12, x = (FR_W - n * w - (n - 1) * gap) / 2;
    for(int i = 0; i < n; i++, x += w + gap) {
        int t = i == L.n ? 2 : 1, X = FR_X + x, Y = FR_Y + y;
        drect(X, Y, X + w - 1, Y + 31, i == L.n ? BLUE : OS_BLACK);
        drect(X + t, Y + t, X + w - 1 - t, Y + 31 - t, OS_WHITE);
        for(int r = -5; i < L.n && r <= 5; r++)
            for(int c = -5; c <= 5; c++)
                if(r * r + c * c <= 27) gint_vram[DWIDTH * (Y + 16 + r) + X + w / 2 + c] = OS_BLACK;
    }
}
/* the recovery code's 12 boxes, its digits shown */
static void code_boxes(int y)
{
    for(int i = 0, x = at_mid_x(18); i < 12; i++, x += i % 4 ? 27 : 41) {
        int t = i == L.n ? 2 : 1, X = FR_X + x, Y = FR_Y + y;
        drect(X, Y, X + 23, Y + 29, i == L.n ? BLUE : OS_BLACK);
        drect(X + t, Y + t, X + 23 - t, Y + 29 - t, OS_WHITE);
        char c[2] = { i < L.n ? L.s[i] : 0, 0 };
        os_text_raw(X + 3, Y + 3, OSF_MATH, OS_BLACK, c);
    }
}
/* a custom password's line: stars, or the letters while it is being made */
static void line(int y, bool stars)
{
    char t[LOCK_PW + 1];
    for(int i = 0; i <= L.n; i++) t[i] = i == L.n ? 0 : stars ? '*' : L.s[i];
    int x = at_mid_x(44), w = os_text_raw_width(OSF_MATH, t);
    os_text_raw(FR_X + x, FR_Y + y, OSF_MATH, OS_BLACK, t);
    drect(FR_X + x + w + 1, FR_Y + y, FR_X + x + w + 3, FR_Y + y + 23, OS_BLACK);
    drect(FR_X + at_mid_x(40), FR_Y + y + 27, FR_X + at_mid_x(343), FR_Y + y + 28, OS_BLACK);
}
static void draw_typed(int y, bool stars)
{
    if(L.kind) boxes(y);
    else line(y, stars);
}

/* what is asked, or what was wrong with it; false: a wait instead of the entry */
static bool asking(int y, char const *what)
{
    char t[48];
    int left = wait_left();
    if(left) {
        ctext(y + 4, OSF_MENU, OS_BLACK, "Too many wrong passwords");
        left = (left + 999) / 1000;
        snprintf(t, sizeof t, "Wait %d:%02d", left / 60, left % 60);
        ctext(y + 32, OSF_MATH, OS_BLACK, t);
        return false;
    }
    int tries = LOCK_TRIES - lock_fails();
    /* (whole sentences: each has its own translation) */
    bool code = L.page == P_CODE;
    if(L.msg == M_WRONG && tries == 1) snprintf(t, sizeof t, code ? "Wrong code. %d try left." : "Wrong password. %d try left.", tries);
    else if(L.msg == M_WRONG && tries > 0) snprintf(t, sizeof t, code ? "Wrong code. %d tries left." : "Wrong password. %d tries left.", tries);
    else if(L.msg == M_WRONG) snprintf(t, sizeof t, "%s", code ? "Wrong code" : "Wrong password");
    ctext(y, OSF_MENU, L.msg == M_WRONG ? RED : OS_BLACK, L.msg == M_WRONG ? t : L.msg == M_BUSY ? "Checking..." : what);
    return true;
}

static void draw_lock(void)
{
    page_top(NULL);
    m2_blink_drop();                /* (the app's cursor must not blink over this) */
    picture(24, 32, LOCK_BIG, 42, 52);
    os_text(FR_X + 84, FR_Y + 30, OSF_MATH, OS_BLACK, "Locked");
    os_text_raw(FR_X + 84, FR_Y + 56, OSF_MENU, OS_BLACK, lock_name(0));
    os_text_raw(FR_X + 84, FR_Y + 75, OSF_MENU, OS_BLACK, lock_name(1));
    drect(FR_X + 16, FR_Y + 100, FR_X + at_right(367), FR_Y + 100, OS_BLACK);
    if(asking(110, "Enter password")) draw_typed(136, true);
    if(L.kind) id_line();
    else os_text(FR_X + 18, FR_Y + at_bottom(189), OSF_MENU, OS_BLACK, abc_name());
    rtext(at_bottom(189), OS_BLACK, "TOOLS: Forgot?");
}

/* the names page: rows 0 the password, 1 the username, 2 the organization */
static char name[2][LOCK_NAME + 1];
static int row;
static bool open_names;             /* no lock, or its password was given on this page */
static int names_abc;               /* 0 ABC, 1 abc, 2 123: as the page shows them */
static void draw_names(void)
{
    sys_names_draw((char const (*)[LOCK_NAME + 1])name, row, open_names, open_names && row ? names_abc : -1);
    for(int i = 1; i < 3 && !open_names; i++) picture(at_right(360), 50 + 24 * i, i == row ? LOCK_ROW_LIT : LOCK_ROW, 16, 20);
}

static void draw(void)
{
    switch(L.page) {
    case P_LOCK: draw_lock(); break;
    case P_NAMES: draw_names(); break;
    case P_ASK:
        page_top("Password");
        if(asking(64, "Enter password")) draw_typed(96, true);
        if(!L.kind) rtext(at_bottom(189), OS_BLACK, abc_name());
        break;
    case P_CODE:
        page_top("Recovery Code");
        if(asking(60, "Type the 12 digits from your paper")) code_boxes(92);
        if(showing && !wait_left()) ctext(142, OSF_MENU, OS_BLACK, "Then you choose a new password.");
        break;
    case P_TYPE:
        page_top(L.title);
        ctext(64, OSF_MENU, L.msg == M_WRONG ? RED : OS_BLACK, L.msg == M_BUSY ? "Saving..." : L.line);
        draw_typed(96, false);
        if(L.foot) ctext(150, OSF_MENU, OS_BLACK, L.foot);
        if(!L.kind) rtext(at_bottom(189), OS_BLACK, abc_name());
        break;
    case P_SHOW: {
        char t[16];
        snprintf(t, sizeof t, "%.4s-%.4s-%.4s", L.code, L.code + 4, L.code + 8);
        page_top("Recovery Code");
        os_text(FR_X + 18, FR_Y + 56, OSF_MENU, OS_BLACK, "Write this on paper. It opens the lock");
        os_text(FR_X + 18, FR_Y + 75, OSF_MENU, OS_BLACK, "if you forget. It is shown only once.");
        drect(FR_X + at_mid_x(52), FR_Y + 104, FR_X + at_mid_x(331), FR_Y + 143, OS_BLACK);
        drect(FR_X + at_mid_x(54), FR_Y + 106, FR_X + at_mid_x(329), FR_Y + 141, OS_WHITE);
        ctext(112, OSF_MATH, OS_BLACK, t);
        lock_wipe(t, sizeof t);
        bar(162);
        ctext(162, OSF_MATH, OS_WHITE, "I wrote it down");
        break; }
    case P_ON:
        page_top("Password On");
        os_text(FR_X + 18, FR_Y + 60, OSF_MENU, OS_BLACK, "From now on, the calculator asks for it");
        os_text(FR_X + 18, FR_Y + 79, OSF_MENU, OS_BLACK, "every time you turn it on.");
        os_text(FR_X + 18, FR_Y + 108, OSF_MENU, OS_BLACK, "Start in CG100+ is now on and stays on");
        os_text(FR_X + 18, FR_Y + 127, OSF_MENU, OS_BLACK, "while there is a password.");
        bar(162);
        ctext(162, OSF_MATH, OS_WHITE, "OK");
        break;
    }
}
static void show(void) { draw(); dupdate(); }

//--- Typing -------------------------------------------------------------------

/* a key, or -1 after ms (0: no limit); CLIP's tag off, and into the random pool */
static int get_key(int ms)
{
    int k = ms ? key_wait_timeout(ms) : key_wait();
    if(k < 0) return -1;
    lock_stir((uint32_t)k);
    return k & 0xff;
}
static char typed(int k, bool space)
{
    char c = L.abc == ABC_NUM ? sys_digit_char(k) : sys_alpha_char(k);
    if((c == ' ' || c == '.') && !space) return 0;
    return L.abc == ABC_LOW && c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}
/* (letters from abc again, so the same keys type the same password) */
static void clear_entry(void) { lock_wipe(L.s, sizeof L.s); L.n = 0; L.abc = ABC_LOW; }

/* A key of the entry: true once it is whole (all its digits, or EXE on letters) */
static bool entry_key(int k)
{
    int max = L.page == P_CODE ? 12 : L.kind ? L.kind : LOCK_PW;
    bool text = !L.kind && L.page != P_CODE;
    if(k == K_AC) clear_entry();
    if(k == K_DEL && L.n) L.s[--L.n] = 0;
    if(text && k == K_ALPHA) L.abc = (L.abc + 1) % 3;
    if(text && (k == K_EXE || k == K_OK)) return L.n > 0;
    char c = text ? typed(k, false) : sys_digit_char(k);
    if(!c || c == '.' || L.n >= max) return false;
    L.msg = M_ASK;
    L.s[L.n++] = c;
    L.s[L.n] = 0;
    return !text && L.n == max;
}

/* One try at the lock with what was typed; the wait begins if it was one too many */
static lock_res_t try(uint8_t key[LOCK_KEY])
{
    L.msg = M_BUSY;
    show();
    lock_res_t r = lock_try(L.s, L.page == P_CODE, key);
    clear_entry();
    L.msg = r == LOCK_BAD ? M_WRONG : M_ASK;
    wait_ms = 0;
    if(r == LOCK_BAD) wait_start();
    return r;
}

static void behind(void) { draw(); }

/* Asks on the page L.page (P_ASK, P_CODE) until it is right: 1; BACK 0, HOME -1 */
static int ask(int page, uint8_t key[LOCK_KEY])
{
    L.page = page;
    L.kind = lock_kind();
    L.msg = M_ASK;
    L.abc = ABC_LOW;
    clear_entry();
    if(!wait_left() && lock_wait_ms() && !showing) wait_start();
    while(1) {
        show();
        int k = get_key(wait_left() ? 1000 : 0);
        if(k == K_BACK || k == K_HOME) { clear_entry(); return k == K_BACK ? 0 : -1; }
        if(k < 0 || wait_left() || !entry_key(k)) continue;
        lock_res_t r = try(key);
        if(r == LOCK_BAD) continue;
        if(r == LOCK_EDITED) popup_message("The username was changed", "outside CG100+.", behind);
        return 1;
    }
}

//--- Making one ---------------------------------------------------------------

/* A new password typed twice into pw; its kind, or -1 BACK, -2 HOME */
static int choose(char const *t, char pw[LOCK_PW + 1])
{
    static popitem_t const kinds[4] = { { "4 digits", 0, 0 }, { "6 digits", 0, 0 }, { "8 digits", 0, 0 },
        { "Custom (letters and digits)", 0, 0 } };
    static char const *const ask1[4] = { "Type 4 digits", "Type 6 digits", "Type 8 digits", "Type 4 to 16 letters or digits" };
    int p = popup_list(t, kinds, 4, 1, behind);
    if(p < 0) return popup_exit_key == K_HOME ? -2 : -1;
    L.page = P_TYPE;
    L.title = t;
    L.kind = p < 3 ? 4 + 2 * p : 0;
    L.abc = ABC_LOW;
    pw[0] = 0;
    bool again = false;
    L.msg = M_ASK;
    clear_entry();
    while(1) {
        if(L.msg == M_ASK) L.line = again ? "Type it once more" : ask1[p];
        L.foot = again ? NULL : L.kind ? "Next, you type it once more." : "EXE when done";
        show();
        int k = get_key(0);
        if(k == K_BACK || k == K_HOME) { clear_entry(); lock_wipe(pw, LOCK_PW + 1); return k == K_BACK ? -1 : -2; }
        if(!entry_key(k)) continue;
        if(L.n < 4) { L.msg = M_WRONG; L.line = "At least 4 letters or digits"; continue; }
        if(!again) {
            memcpy(pw, L.s, LOCK_PW + 1);
            again = true;
            clear_entry();
            continue;
        }
        bool same = !strcmp(pw, L.s);
        clear_entry();
        if(same) { L.msg = M_BUSY; L.foot = NULL; show(); return L.kind; }
        again = false;
        lock_wipe(pw, LOCK_PW + 1);
        L.msg = M_WRONG;
        L.line = "They were not the same. Try again.";
    }
}
/* a page with one bar at its foot, until OK */
static void ok_page(int page)
{
    L.page = page;
    key_wait_release();
    int k;
    do { show(); k = get_key(0); } while(k != K_OK && k != K_EXE);
}
static void show_code(char code[13])
{
    L.code = code;
    ok_page(P_SHOW);
    L.code = NULL;
    lock_wipe(code, 13);
}
static void not_saved(void) { popup_message("It could not be saved.", "Nothing was changed.", behind); }

/* key: a new password for the lock it opened; NULL: the first one. -2: HOME */
static int new_password(char const *t, uint8_t const *key)
{
    char pw[LOCK_PW + 1], code[13];
    /* a calculator that starts in Casio's HOME would never ask for it */
    if(!key && sys_start_no(behind)) return 0;
    int kind = choose(t, pw);
    if(kind < 0) return kind;
    bool ok = key ? lock_set_password(key, pw, kind) : lock_create(pw, kind, (char const (*)[LOCK_NAME + 1])name, code);
    lock_wipe(pw, sizeof pw);
    if(!ok) { not_saved(); return 0; }
    if(key) { popup_complete("Password changed", behind); return 0; }
    /* the calculator must start in CG100+ to ask (settings.c, oshook.c) */
    set_v[SI_BOOTSTART] = 1;
    settings_files_later();
    settings_flush();
    show_code(code);
    ok_page(P_ON);
    return 0;
}

//--- The lock screen ----------------------------------------------------------

#define LOCK_OFF_MS 60000           /* with no key it turns off again */

static bool forgot(void)            /* TOOLS: true: the code opened it */
{
    uint8_t key[LOCK_KEY];
    L.page = P_LOCK;
    if(ask(P_CODE, key) != 1) return false;
    new_password("New Password", key);      /* (BACK: the old one stays) */
    lock_wipe(key, sizeof key);
    return true;
}

/* start: at CG100+'s start, not after ON: only then can a test build leave for Casio's HOME */
static lock_start_t lock_screen(bool start)
{
    if(showing) return LOCK_IN;     /* turned off and on at the lock screen: it is still there */
    bool own = os_mod_own;
    typeof(L) was = L;
    clip_offer_drop();              /* (SHIFT 0 would list what the app had, over this screen) */
    showing = os_mod_own = true;
    cg_kill_chord(false);
    if(lock_wait_ms()) wait_start();        /* RESTART or OFF does not shorten it */
    lock_start_t r = LOCK_IN;
    (void)start;
    uint32_t since = cg_ms();
    memset(&L, 0, sizeof L);
    L.kind = lock_kind();
    key_wait_release();
    while(1) {
        uint8_t key[LOCK_KEY];
        L.page = P_LOCK;
        show();
        int left = wait_left();
        if(left) since = cg_ms();
        int k = get_key(left ? 1000 : LOCK_OFF_MS);
        if(k < 0) {
            if(!left && (int)(cg_ms() - since) >= LOCK_OFF_MS) {
                clear_entry();
                L.msg = M_ASK;
                os_power_off();
                since = cg_ms();
            }
            continue;
        }
        since = cg_ms();
        if(k == K_TOOLS) {
#if LOCK_TEST_BUILD
            L.msg = M_ASK;
            static popitem_t const t[2] = { { "Use Recovery Code", 0, 0 }, { "Casio HOME (test build)", 0, 0 } };
            int p = popup_list("Forgot the Password?", t, start ? 2 : 1, 0, behind);
            if(p == 1) { r = LOCK_LEAVE; break; }
            if(p) continue;
#endif
            if(forgot()) break;
            memset(&L, 0, sizeof L);
            L.kind = lock_kind();
            continue;
        }
        if(left || !entry_key(k)) continue;
        lock_res_t t = try(key);
        lock_wipe(key, sizeof key);
        if(t == LOCK_BAD) continue;
        if(t == LOCK_EDITED) popup_message("The username was changed", "outside CG100+.", behind);
        break;
    }
    clear_entry();
    L = was;
    os_mod_own = own;
    showing = false;
    os_home_clear();                /* (a HOME pressed here is not the app's) */
    cg_kill_chord(true);
    key_wait_release();
    return r;
}

static void damaged(void) { page_top(NULL); }
lock_start_t lock_start(void)
{
    bool passed = lock_passed();
    if(!lock_exists()) {
        if(lock_was_damaged()) popup_message3("The password's files were", "damaged, so the lock is", "off. Set it again.", damaged);
        return LOCK_IN;
    }
    if(exam_on()) return cg_power_on_start() ? LOCK_ASIDE : LOCK_IN;
    if(passed) return LOCK_IN;      /* from CG100+ into eActivity, or back: asked already */
    return lock_screen(true);
}

bool lock_showing(void) { return showing; }
bool lock_draws(void) { return lock_exists() && !exam_on(); }
bool lock_before_off(void)
{
    if(!lock_draws()) return false;
    cg_remote_stop();
    return true;
}
void lock_draw_wake(void)
{
    typeof(L) was = L;
    if(!showing) {
        memset(&L, 0, sizeof L);
        L.kind = lock_kind();
    }
    else clear_entry();
    if(!showing || L.page == P_LOCK) draw_lock();
    else draw();
#ifdef M2_HOST
    sim_frame_shown("cg-wake");
#else
    dupdate();
#endif
    if(!showing) L = was;
}
void lock_after_on(void)
{
    if(!lock_draws()) return;
    lock_screen(false);
    if(lock_link && !showing) cg_remote_start();
}

//--- System > Password & Username ----------------------------------------------

bool lock_ask(uint8_t key[LOCK_KEY])
{
    typeof(L) was = L;
    int r = ask(P_ASK, key);
    L = was;
    return r == 1;
}

static void names_read(void)
{
    memset(name, 0, sizeof name);
    if(!lock_exists()) owner_read(name[0], name[1]);
    else for(int i = 0; i < 2; i++) strncpy(name[i], lock_name(i), LOCK_NAME);
}
/* the names where they belong: the OS's own record (owner.c), and sealed in the lock too when there is one */
static bool names_write(uint8_t const *key)
{
    bool ok = true;
    if(lock_exists() && (strcmp(name[0], lock_name(0)) || strcmp(name[1], lock_name(1))))
        ok = key && lock_set_names(key, (char const (*)[LOCK_NAME + 1])name);
    if(ok) ok = owner_write(name[0], name[1]);
    owner_changed();
    oshook_sync();                  /* (the power-off picture has the name) */
    return ok;
}

os_next_t lock_page(void)
{
    static popitem_t const manage[3] = { { "Change Password", 0, 0 }, { "New Recovery Code", 0, 0 }, { "Delete Password", 0, 0 } };
    static char const *const yn[2] = { "Delete", "Cancel" };
    uint8_t key[LOCK_KEY];
    bool have_key = false, changed = false;
    os_next_t next = GO_QUIT;
    names_read();
    row = names_abc = 0;
    open_names = !lock_exists();
    memset(&L, 0, sizeof L);
    bool own = os_mod_own;
    os_mod_own = true;              /* ALPHA's letters are named on the page */
    key_wait_release();
    while(1) {
        L.page = P_NAMES;
        show();
        int k = get_key(0);
        if(k == K_HOME) { next = GO_HOME; break; }
        if(k == K_BACK) break;
        if(k == K_UP) { row = (row + 2) % 3; continue; }
        if(k == K_DOWN) { row = (row + 1) % 3; continue; }
        bool ok = k == K_OK || k == K_EXE;
        L.abc = (uint8_t[3]){ ABC_UP, ABC_LOW, ABC_NUM }[names_abc];
        if(!row) {
            if(!ok && k != K_RIGHT) continue;
            int p = 0;
            if(lock_exists()) {
                p = popup_list("Password", manage, 3, 0, behind);
                if(p < 0) { if(popup_exit_key == K_HOME) { next = GO_HOME; break; } continue; }
                if(!have_key) {
                    int r = ask(P_ASK, key);
                    if(r < 0) { next = GO_HOME; break; }
                    if(!r) continue;
                    have_key = open_names = true;
                }
                L.page = P_NAMES;
            }
            else if(changed) { names_write(NULL); changed = false; }
            if(p == 0) {
                bool first = !lock_exists();
                if(new_password(first ? "Create Password" : "Change Password", first ? NULL : key) == -2) { next = GO_HOME; break; }
                if(first && lock_exists()) open_names = false;
            }
            else if(p == 1) {
                char code[13];
                L.page = P_NAMES;
                if(lock_new_code(key, code)) show_code(code);
                else not_saved();
            }
            else if(popup_ask("Delete the password?\nThen anyone can turn on\nand use the calculator.", yn, 2, behind) == 0) {
                if(!lock_remove()) not_saved();
                else {
                    settings_files_later();         /* (the start and off files as the settings have them) */
                    lock_wipe(key, sizeof key);
                    have_key = false;
                    names_write(NULL);
                    changed = false;
                    popup_complete("Password deleted", behind);
                }
            }
            continue;
        }
        if(!open_names) {           /* any key that would edit asks first */
            if(!ok && k != K_DEL && k != K_AC && !typed(k, true)) continue;
            int r = ask(P_ASK, key);
            if(r < 0) { next = GO_HOME; break; }
            if(r) { have_key = open_names = true; }
            continue;
        }
        char *s = name[row - 1];
        int n = (int)strlen(s);
        char c = typed(k, true);
        if(k == K_ALPHA) names_abc = (names_abc + 1) % 3;
        else if(k == K_DEL && n) { s[n - 1] = 0; changed = true; }
        else if(k == K_AC) { memset(s, 0, LOCK_NAME + 1); changed = true; }
        else if(ok) row = row == 1 ? 2 : 1;
        else if(c && n < LOCK_NAME) { s[n] = c; s[n + 1] = 0; changed = true; }
    }
    if(changed && !names_write(have_key ? key : NULL)) { L.page = P_NAMES; not_saved(); }
    lock_wipe(key, sizeof key);
    os_mod_own = own;
    return next;
}
