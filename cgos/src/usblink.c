/* V200KINFIX: Link, the USB cable's app: the cable's state, USB Flash (the calculator's storage as a drive on the
   computer) and OS Update. Both are Casio's own code (lib/usbflash.c). HOME asks by itself which of them when the cable
   goes in (link_watch), as Casio's HOME does.
   V200CABLE: the question is CG100+'s box, over the screen it belongs to; then an empty page goes up where Casio draws,
   and its screens go on from that. A computer sees nothing before the choice. CG100+'s own link (lib/remote.c: cg100-remote,
   the rig) is one of When plugged in's three answers (docs/ARCHITECTURE.md, "The USB cable: one owner").

   V200CASIOLINK: Screen Receiver, the third of Casio's three: the computer shows this screen, whatever app is used, until Stop here, the
   cable goes or the calculator goes off (lib/cable.c). The picture is Casio's size, 384 x 216, the one size their program is known to
   take, so Full Screen waits as long as it is on (set_full_waits): the computer gets all of the screen, not its middle.

   The app was Kin1009's idea (PR #149, "USB1"); the pictures are tools/mklink.py's. */
#include <stdio.h>
#include "os.h"
#include "osfont.h"
#include "lang.h"
#include "theme.h"
#include "settings.h"
#include "usblink.h"
#include "screenrecv.h"
#include "menuanim.h"
#include "cg.h"
#ifndef M2_HOST
#include "usbflash.h"
#include "cable.h"
#endif
#include "elog.h"
#include "parts.h"
#include "giac_run.h"

extern bopti_image_t img_sys_status, img_link_pics;
void os_save_now(void);         /* keywait.c */

/* When plugged in, in SI_OSSAVE's second and third bit (CG100P.CFG's 80 values are all taken) */
enum { PLUG_ASK, PLUG_NOTHING, PLUG_REMOTE };
#define PLUG_BITS 6
static int plug_mode(void) { return set_v[SI_OSSAVE] & 4 ? PLUG_REMOTE : set_v[SI_OSSAVE] & 2 ? PLUG_NOTHING : PLUG_ASK; }

#ifndef M2_HOST
/* lib/cable.c, lib/usbflash.c */
bool cg_link_wanted(void) { return plug_mode() == PLUG_REMOTE || screen_recv_on(); }
void __real_dupdate(void);
void cg_panel_plain(void) { __real_dupdate(); }     /* Casio's colours, not the theme's */
#endif

/* Whose program on the computer: Casio's, or ours, which is faster and shows all of the screen */
static cg_usb_kind_t screen_kind = CG_USB_RECEIVER;

/* Full Screen, while Screen Receiver is on for Casio's program: off, and back when it has ended, before HOME, an app or Link is drawn anew: never under a
   screen that is up */
void link_full_back(void)
{
    if(!set_full_waits || cg_screen_on()) return;
    set_full_waits = false;
    os_full_screen = true;
}
void link_full_toggle(void)
{
    if(set_full_waits) set_full_waits = false;
    else if(!os_full_screen && cg_screen_on() && screen_kind == CG_USB_RECEIVER) set_full_waits = true;
    else os_full_screen = !os_full_screen;
}

/* What was typed is in storage first. The first call of the OS with the calculator on the bus comes at once, while there is nothing to
   lose: on a real calculator that is the step to be sure of (docs/reports/REPORT-v200casiolink.md) */
enum { ASK_OFFICIAL, ASK_OURS, ASK_RECV };
/* n: 3 in Link, which has the way back too (the computer's screen here); 2 in the box of a cable that goes in */
static int screen_ask(int n, void (*behind)(void))
{
    static char const *const whose[] = { "Official software", "Our software (faster)", "Receive PC screen" };
    int m = os_extras ? popup_ask("Screen Receiver", whose, n, behind) : 0;
    if(m == ASK_OFFICIAL || m == ASK_OURS) screen_kind = m ? CG_USB_VIEWER : CG_USB_RECEIVER;
    return m;
}
static bool screen_start(void (*behind)(void))
{
    os_save_now();
    if(!cg_usb_session(screen_kind)) {
        popup_message(cg_usb_cable() < 0 ? "Not on this OS version" : cg_usb_cable() ? "Not enough memory" : "Plug in the USB cable",
                      cg_usb_cable() < 0 ? "(02.00 and 02.20 only)" : NULL, behind);
        return false;
    }
    if(os_full_screen && screen_kind == CG_USB_RECEIVER) { set_full_waits = true; os_full_screen = false; }
    file_size("CG100P.CFG");
    return true;
}

/* The cable, in or out, once it has stayed so: a plug bounces as it goes in or out */
#define STEADY_MS 120
static int8_t steady = -1, moved;
static uint32_t moved_at;
static int8_t known = -1;       /* the cable as HOME, Link or a session last saw it: put in since, in an app, HOME asks (link_watch) */
static int cable_look(bool start)
{
    int c = cg_usb_cable();
    if(start || c < 0) steady = moved = (int8_t)c;
    else if(c != moved) { moved = (int8_t)c; moved_at = cg_ms(); }
    else if(c != steady && cg_ms() - moved_at >= STEADY_MS) steady = moved;
    return known = steady;
}
static bool cable_gone(void) { return cable_look(false) == 0; }

//--- The pages of a session (V210USBSCREENS) ----------------------------------------------

/* What is on the screen while Casio's code runs: these, in Casio's place (lib/usbflash.c). Link's look: its title, its picture, and what to
   do. Every line is short enough for one row in every language. The status bar and the rest are the same on all of them: the OS puts the later
   ones up, the middle 384 x 216 of the screen */
static void usb_page_draw(cg_usb_kind_t kind, int page)
{
    static char const *const flash[][2] = {
        { "Getting the drive ready", "This takes a few seconds" },
        { "It is a drive on the computer now", "Eject it there when you are done" },
        { "Updating the memory", "Keep the calculator on" },
    }, *const update[2] = { "Waiting for the computer", "Start the update there" };
    char const *const *t = kind == CG_USB_FLASH ? flash[page] : update;
    assets_unpack_img(&img_link_pics);
    os_clear();
    os_status(&img_sys_status);
    char const *title = kind == CG_USB_FLASH ? "USB Flash" : "OS Update";       /* (Portuguese: Atualizar sistema operativo) */
    os_text(FR_X, FR_Y + 24, os_text_width(OSF_MATH, title) > OS_W ? OSF_LARGE : OSF_MATH, 0x001f, title);
    dsubimage((DWIDTH - 84) / 2, FR_Y + 66, &img_link_pics, 0, (kind == CG_USB_FLASH ? 0 : 96) + 6, 84, 36, DIMAGE_NONE);
    for(int i = 0; i < 2; i++) os_text((DWIDTH - os_text_width(OSF_MENU, t[i])) / 2, FR_Y + 118 + 22 * i, OSF_MENU, OS_BLACK, t[i]);
    if(kind == CG_USB_FLASH) return;
#ifndef M2_HOST
    char const *v = cg_os_version();
#else
    char const *v = "02.20.0000";
#endif
    char s[24];
    snprintf(s, sizeof s, "OS %.5s", v ? v : "");
    os_text((DWIDTH - os_text_width(OSF_MENU, s)) / 2, FR_Y + 168, OSF_MENU, 0x7bef, s);
    os_text((DWIDTH - os_text_width(OSF_MENU, "AC: cancel")) / 2, FR_Y + 190, OSF_MENU, 0x7bef, "AC: cancel");
}

static void casio_page(void (*behind)(void));
static void state_look(bool start);
static void (*session_behind)(void);
uint16_t const *cg_usb_page(cg_usb_kind_t kind, cg_usb_page_t page)
{
    if(!os_extras) return NULL;
    if(page == CG_PAGE_CASIO) { casio_page(session_behind); return NULL; }
    theme_dirty(0, DHEIGHT - 1);
    usb_page_draw(kind, page);
    if(page == CG_PAGE_START) { dupdate(); return gint_vram; }
    return theme_make_ready() ? theme_ready_frame() : NULL;
}

/* What Casio would have said at the end, in our own box */
static void usb_say(int said)
{
    static struct { uint8_t n; char const *text; } const err[] = { { 4, "Memory ERROR" }, { 10, "Com ERROR" }, { 11, "Transmit ERROR" }, { 12, "Receive ERROR" },
        { 13, "Memory Full" }, { 42, "Storage Memory Full" }, { 43, "Data ERROR" }, { 58, "USB Connect ERROR" } };
    if(!said) return;
    session_behind();           /* (the session's page is still on the panel: the box comes up over our screen) */
    dupdate();
    if(said == 1) { popup_complete("Complete!", session_behind); return; }
    char const *t = said == 2 ? "Terminated!" : said == 0x200 ? "Data conversion failed." : "Com ERROR";
    for(unsigned i = 0; i < sizeof err / sizeof *err; i++) if(said == 0x100 + err[i].n) t = err[i].text;
    popup_message(t, NULL, session_behind);
}

/* Casio's own pages, where ours can't be (an unknown byte, no memory). They are 384 x 216 with its status bar: ours of the screen it opens
   from, and nothing under it. Not shown from here: lib/usbflash.c puts it where Casio's is */
static void casio_page(void (*behind)(void))
{
    bool full = os_full_screen;
    os_full_screen = false;
    behind();
    drect(OS_X, OS_Y + 24, OS_X + OS_W - 1, OS_Y + OS_H - 1, OS_WHITE);
    os_full_screen = full;
}

/* Saved first: the storage is the computer's meanwhile, and an add-in that runs from flash starts again when its own
   file was changed (lib/usbguard.S) */
static void casio_session(cg_usb_kind_t kind, void (*behind)(void))
{
    ELOG(elog_flush);           /* V101CRASH: the error log is in storage before the computer reads it */
    os_save_now();
    session_behind = behind;
    casio_page(behind);
    bool ok = cg_usb_session(kind);
    theme_dirty(0, DHEIGHT - 1);
    anim_forget();              /* (Casio's last page is on the panel, no screen of ours) */
    parts_look_again();         /* (V200CORE: the computer may have brought a part, or taken one) */
    giac_new_files();           /* (V200GIAC: and giac's) */
    /* Casio's last box closes on a key's press: lib's own wait, all keys up, or
       that key (still held) comes back here as a fresh press and EXIT
       would leave My files too (cgemu) */
    (key_wait_release)();
    key_wait_release();
    os_keys_taken();            /* V200CATBACK: the keys were Casio's: none is kept for us */
    state_look(true);           /* the cable still in: no second box by itself */
    if(!ok) popup_message(cg_usb_cable() < 0 ? "Not on this OS version" : "Not enough memory",
                          cg_usb_cable() < 0 ? "(02.00 and 02.20 only)" : NULL, behind);
    else usb_say(cg_usb_said());
}

static void (*flash_draw)(int cable);
static void flash_behind(void) { flash_draw(cable_look(false)); }

int link_flash(void (*draw)(int cable))
{
    key_wait_release();
    int cable = cable_look(true);
    bool again = true;
    while(1) {
        if(again) { draw(cable); dupdate(); }
        int k = os_key_wait_watch(100), was = cable;
        if(k == K_HOME) return LINK_HOME;
        if(k == K_BACK || k == K_AC) return LINK_BACK;
        if((k == K_EXE || k == K_OK) && cable == 1) break;
        cable = cable_look(false);
        if(was == 0 && cable == 1) break;           /* it went in: that is the answer */
        again = k >= 0 || cable != was;             /* (a key may have put something over it) */
    }
    flash_draw = draw;
    casio_session(CG_USB_FLASH, flash_behind);
    return LINK_DONE;
}

//--- HOME ----------------------------------------------------------------------------

bool link_watched(void) { return os_extras && plug_mode() == PLUG_ASK && cg_usb_cable() >= 0; }

/* HOME comes back with a cable in that nobody was asked about: as if it went in now, so the box opens once it has stayed in. One that
   was in when CG100+ started isn't asked about */
bool link_watch(bool start)
{
    if(start && known == 0 && cg_usb_cable() == 1) {
        steady = 0;
        moved = 1;
        moved_at = cg_ms();
        return false;
    }
    int was = steady;
    return cable_look(start) == 1 && !start && was == 0;
}

/* BAT1, V200POWER: once a second; quicker only while the plug is going in */
int link_look(void) { return moved != steady ? 40 : 1000; }

static char const *const modes[] = { "USB Flash", "OS Update", "Screen Receiver" };
void link_box(void (*behind)(void))
{
    popup_ask_off = cable_gone;
    int m = popup_ask("Select Connection Mode", modes, 3, behind);
    bool go = m != 2 || screen_ask(2, behind) >= 0;
    popup_ask_off = NULL;
    if(!go) return;
    if(m == 2) { if(screen_start(behind)) popup_message("Screen Receiver is on", "Stop it in Link", behind); }
    else if(m >= 0) casio_session(m ? CG_USB_UPDATE : CG_USB_FLASH, behind);
}

void link_update(void (*behind)(void))
{
    if(cg_usb_cable() < 0) popup_message("Not on this OS version", "(02.00 and 02.20 only)", behind);
    else casio_session(CG_USB_UPDATE, behind);
}

//--- The screen ----------------------------------------------------------------------

enum { ROW_FLASH, ROW_UPDATE, ROW_SCREEN, ROW_PLUG, NROWS };
static char const *const row_name[NROWS] = { "USB Flash", "OS Update", "Screen Receiver (Beta)", "When plugged in" };
static char const *const row_what[NROWS] = { "Copy files to and from a computer", "Install CASIO's OS from a computer",
    "Share a screen with a computer", "What a cable does on HOME" };
#define ROW_H 36
#define PIC_H 28                /* a row's picture (tools/mklink.py) */
static char const *const plug_name[] = { "Ask", "Nothing", "Remote" };
static int lsel;
static bool waiting;            /* the lit row was picked with no cable: it starts when the cable goes in */

/* What the screen says, once two looks agree (no flicker while a computer asks who this is) */
enum { SAY_OUT, SAY_IN, SAY_WAIT, SAY_LINKED, SAY_SCREEN, SAY_SHOWN };
static int say, say_next;
static void state_look(bool start)
{
    if(say >= SAY_SCREEN && !cg_screen_on()) start = true;          /* (ended: lib/cable.c has looked at the plug) */
    int s = SAY_OUT, cable = cable_look(start), who = cg_cable_state();
    if(who == CG_CABLE_SCREEN || who == CG_CABLE_SHOWN) s = who == CG_CABLE_SHOWN ? SAY_SHOWN : SAY_SCREEN;
    else if(cable == 1) s = plug_mode() != PLUG_REMOTE ? SAY_IN : who == CG_CABLE_LINKED ? SAY_LINKED : SAY_WAIT;
    if(start || s == say_next || s == SAY_OUT || say == SAY_OUT) say = s;
    say_next = s;
}

/* The title and the cable's state, then four rows alike: a number, a name, what it is for, and a picture at the right */
static void link_draw(void)
{
    static char const *const state_name[] = { "Not connected", "Plugged in", "Remote: not connected yet", "Remote: connected",
        "Screen Receiver: waiting", "Screen Receiver: connected" };
    static uint8_t const state_pic[] = { 0, 1, 1, 2, 1, 2 };
    assets_unpack_img(&img_link_pics);
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "Link");
    bool ask = waiting && say == SAY_OUT;
    /* (a cable; "Not connected" alone is a graph's, "Pas connexe") */
    char const *off = say == SAY_OUT && lang_cur ? lang_own("Not connected (cable)", lang_cur) : NULL;
    if(ask) os_text(FR_X + 18, FR_Y + 51, OSF_MENU, 0x001f, "Plug in the USB cable");
    else if(off) os_text_raw(FR_X + 18, FR_Y + 51, OSF_MENU, OS_BLACK, off);
    else os_text(FR_X + 18, FR_Y + 51, OSF_MENU, OS_BLACK, state_name[say]);
    dsubimage(FR_X + at_right(295), FR_Y + 47, &img_link_pics, 0, 2 * PIC_H * ROW_PLUG + 24 * state_pic[say], 84, 24, DIMAGE_NONE);
    for(int r = 0; r < NROWS; r++) {
        int y = FR_Y + 72 + ROW_H * r;
        bool s = r == lsel;
        uint16_t ink = r != ROW_PLUG && cg_usb_cable() < 0 ? OS_OFF_INK(s) : s ? OS_WHITE : OS_BLACK;    /* (grey: not on this OS version) */
        if(s) {
            drect(FR_X, y, FR_X + list_end(false), y + ROW_H - 1, OS_BLACK);
            theme_sel_rect(FR_X, y, FR_X + list_end(false), y + ROW_H - 1);
        }
        int x = FR_X + 42 + popup_num_dx();
        if(!popup_num_dx()) popup_badge(FR_X + 9, y + 4, r, s);
        os_text(x, y + 3, OSF_MENU, ink, r == ROW_SCREEN && say >= SAY_SCREEN ? "Stop Screen Receiver" : row_name[r]);
        os_text(x, y + 22, OSF_SMALL, ink, row_what[r]);
        char const *v = plug_name[plug_mode()];
        if(r == ROW_PLUG) os_text(FR_X + at_right(368) - os_text_width(OSF_MENU, v), y + 9, OSF_MENU, ink, v);
        else dsubimage(FR_X + at_right(295), y + (ROW_H - PIC_H) / 2, &img_link_pics, 0, PIC_H * (2 * r + s), 84, PIC_H, DIMAGE_NONE);
    }
}

static void link_plug(void)
{
    static char const *const what[] = { "Ask", "Nothing", "Remote (cg100-remote)" };
    int m = popup_choose_at("When plugged in", what, 3, plug_mode(), link_draw);
    if(m < 0 || m == plug_mode()) return;
    set_v[SI_OSSAVE] = (set_v[SI_OSSAVE] & ~PLUG_BITS) | (m == PLUG_REMOTE ? 4 : m == PLUG_NOTHING ? 2 : 0);
    calc_save_settings();
}

/* Screen Receiver's row. true: HOME was pressed. Else waiting says if the calculator's own screen goes out as soon as the cable is in */
static bool screen_row(void)
{
    waiting = false;
    if(cg_usb_cable() < 0) { popup_message("Not on this OS version", "(02.00 and 02.20 only)", link_draw); return false; }
    int m = screen_ask(3, link_draw);
    if(m == ASK_RECV) return screen_recv_run();
    waiting = m >= 0;
    return false;
}

bool link_run(int go)
{
    waiting = go >= 0 && go < LINK_LIT;
    if(go >= 0) lsel = go % LINK_LIT;
    key_wait_release();
    int shown = -1;
    state_look(true);
    if(waiting && lsel == ROW_SCREEN) {
        waiting = false;
        if(!cg_screen_on() && screen_row()) return true;
        state_look(true);
    }
    while(1) {
        if(set_full_waits && !cg_screen_on()) { link_full_back(); shown = -1; }
        if(waiting && say != SAY_OUT) {
            waiting = false;
            if(lsel == ROW_SCREEN) screen_start(link_draw);
            else casio_session(CG_USB_FLASH, link_draw);
            state_look(true);
            shown = -1;
            continue;
        }
        if(say != shown) { link_draw(); dupdate(); shown = say; }
        int k = os_key_wait_watch(moved != steady ? 40 : 250);
        state_look(false);
        if(k < 0) continue;
        shown = -1;
        if(waiting && (k == K_BACK || k == K_AC)) { waiting = false; continue; }
        if(k == K_HOME || k == K_BACK) return k == K_HOME;
        int n = k == K_1 ? 0 : k == K_2 ? 1 : k == K_3 ? 2 : k == K_4 ? 3 : -1;
        if(k == K_UP || k == K_DOWN) lsel = list_step(k, lsel, NROWS);
        else if(n >= 0) lsel = n;
        if(k == K_UP || k == K_DOWN) waiting = false;
        if(k != K_OK && k != K_EXE && n < 0) continue;
        waiting = false;
        if(lsel == ROW_PLUG) link_plug();
        else if(lsel == ROW_UPDATE) link_update(link_draw);     /* (it waits for the cable itself) */
        else if(lsel == ROW_SCREEN && cg_screen_on()) cg_screen_stop("Screen Receiver ended: Stop");
        else if(cg_usb_cable() < 0) popup_message("Not on this OS version", "(02.00 and 02.20 only)", link_draw);
        else if(lsel == ROW_SCREEN) { if(screen_row()) return true; }
        else waiting = true;                                    /* (at once with the cable in: above) */
        state_look(true);
    }
}
