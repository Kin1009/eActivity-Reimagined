/* Link > Screen Receiver > Receive PC screen: the computer's screen on the calculator, Kin1009's idea and first version.
   The messages are recvproto.c's; the cable stays lib/cable.c's (its link is wanted while this is up: usblink.c) and lib/remote.c
   goes on reading what comes, so the rig works here as anywhere: what it doesn't know it hands over (cg_remote_other).

   Two states. Waiting: a page of ours, with the usual key wait, so the screen dims and Auto Power Off comes. Streaming: from the
   computer's first message on: its pictures go straight to the panel in their own colours, no theme, no status bar. Quiet for QUIET_MS,
   the cable out or the computer's "bye": waiting again. */
#include "os.h"
#include "osfont.h"
#include "theme.h"
#include "menuanim.h"
#include "caret.h"
#include "screenrecv.h"
#include "recvproto.h"
#include "cg.h"
#include <stdlib.h>
#include <string.h>

#ifndef M2_HOST
#include "cable.h"
#include "usbflash.h"
#include <gint/clock.h>
#include <gint/usb.h>
#include <gint/usb-ff-bulk.h>
#endif

#define QUIET_MS 5000           /* (the program says something every second) */

extern bopti_image_t img_sys_status;
void os_awake(void);            /* keywait.c */

static bool g_on;
static int g_state;
bool screen_recv_on(void) { return g_on; }

static void wait_draw(void)
{
    static char const *const what[] = { "Plug in the USB cable", "Waiting for the computer", "Connected: start the program" };
    os_clear();
    os_status(&img_sys_status);
    os_text(FR_X, FR_Y + 24, OSF_MATH, 0x001f, "Receive");
    os_text(FR_X + 18, FR_Y + 60, OSF_MENU, 0x001f, what[g_state]);
    os_text(FR_X + 18, FR_Y + 96, OSF_MENU, OS_BLACK, "Shows the computer's screen here.");
    os_text(FR_X + 18, FR_Y + 120, OSF_MENU, OS_BLACK, "On the computer, run");
    os_text(FR_X + 18, FR_Y + 144, OSF_MENU, OS_BLACK, "screenrecv_pc.py");
    os_text(FR_X + 18, FR_Y + 180, OSF_MENU, OS_BLACK, "BACK ends it, at any time.");
}

#ifndef M2_HOST
static uint8_t *g_buf;
static bool g_streaming, g_call, g_bye, g_got;
static int g_key;               /* one that ends it went down while a picture was read */

static int end_key(uint8_t const rows[12])
{
    return key_in(rows, K_BACK) ? K_BACK : key_in(rows, K_AC) ? K_AC : key_in(rows, K_HOME) ? K_HOME : -1;
}

/* recvproto.h's ends */
int recv_read(void *p, uint32_t bytes) { return cg_remote_read(p, bytes); }
void recv_send(char const *type, void const *p, int bytes) { cg_remote_send(type, p, bytes); }
void recv_show(uint16_t const *pic, int y, int rows) { pan_rows(pic, y, rows); }
void recv_shown(void) { panel_done(); }
uint32_t recv_us(void) { return cg_us(); }
void recv_tick(void)
{
    uint8_t rows[12];
    cg_key_looks++;             /* (a long picture is no hang: stall.c) */
    if(g_key >= 0) return;
    keys_raw(rows);
    g_key = end_key(rows);
}

/* lib/remote.c: a message it doesn't know. While the page still waits, pictures are only read: the key wait is drawing on the screen
   they would go to. It is called again soon (screen_recv_run) */
bool cg_remote_other(usb_fxlink_header_t const *h)
{
    if(!g_on) return false;
    int what = recv_message(h->application, h->type, h->size, g_streaming ? gint_vram : NULL, g_buf);
    if(what == RECV_NOT_OURS) return false;
    if(what == RECV_LOST) { cg_cable_lost(); return true; }
    g_got = true;
    if(what == RECV_BYE) g_bye = true;
    else g_call = true;
    if(what == RECV_HELLO) {
        g_bye = false;
        recv_hello();
    }
    return true;
}

/* Until the computer ends it (-1) or a key does */
static int stream(void)
{
    uint32_t heard = cg_ms();
    g_streaming = true;
    g_bye = false;
    g_key = -1;
    recv_again();
    while(cg_remote_connected() && !g_bye && g_key < 0 && (int32_t)(cg_ms() - heard) < QUIET_MS) {
        uint8_t rows[12];
        g_got = false;
        keys_update();          /* (reads one message of ours: cg_remote_poll) */
        keys_seen(rows);
        if(g_key < 0) g_key = end_key(rows);
        cg_remote_idle();
        if(g_got) heard = cg_ms();
        else sleep();           /* (a message's interrupt ends it, or the tick) */
    }
    g_streaming = false;
    panel_done();
    if(g_key >= 0 && cg_remote_connected()) cg_remote_send("srecv_stop", NULL, 0);
    theme_dirty(0, DHEIGHT - 1);
    anim_forget();              /* (the panel has the computer's picture, no screen of ours) */
    os_awake();                 /* Auto Power Off counts from here */
    return g_key;
}
#endif

static int state_now(void) { return cg_usb_cable() == 0 ? 0 : cg_remote_connected() ? 2 : 1; }

bool screen_recv_run(void)
{
    cg_screen_stop("Screen Receiver ended: Receive");       /* one owner of the cable */
#ifndef M2_HOST
    g_buf = malloc(RECV_CHUNK);
    if(!g_buf) { popup_message("Not enough memory", NULL, NULL); return false; }
    g_call = false;
#endif
    g_on = true;
    key_wait_release();
    int shown = -1, k;
    while(1) {
        g_state = state_now();
        if(g_state != shown) { wait_draw(); dupdate(); shown = g_state; }
        k = os_key_wait_watch(100);
#ifndef M2_HOST
        if(k < 0 && g_call) {
            g_call = false;
            os_awake();
            k = stream();
            g_call = false;
            key_wait_release();
            os_keys_taken();
            shown = -1;
        }
#endif
        if(k == K_BACK || k == K_AC || k == K_HOME) break;
        if(k >= 0) shown = -1;  /* (a key may have put something over it) */
    }
    g_on = false;               /* the cable's next look closes the link, if nothing else wants it */
#ifndef M2_HOST
    free(g_buf);
    g_buf = NULL;
#endif
    return k == K_HOME;
}
