/* cg: remote link. With the calculator on USB, the laptop's `cg100-remote`
   can take screenshots and press keys in any add-in built on this base.

   gint's fxlink bulk interface carries the messages. Screenshots are gint's
   standard "fxlink/image" message. Keys are our own message, application "cg":
     type "keys": payload = the codes of the keys held down (0 to 8 bytes);
                  replaces the previous set, so an empty payload releases all
     type "shot": no payload; answer with a screenshot of what is on screen
     type "osshot": no payload; answer with the OS's screen buffer instead
                  (the MPM menu as it was when the add-in was launched)
     types "putb", "putc", "pute", "putv": a file upload in chunks, in parts
                  when it's big (putrecv.c)
     type "restart": leave the add-in with code 3; MPM then starts it again
                  (from storage, so a file sent with "put" takes effect)
     RIG1 (the TR's `rig`, cgos/tools/rig.py):
     type "ver": answers "ver 1 <add-in> <build>" (the build id is also in the
                  file as "CGBUILD:<build>", so the rig can tell what runs)
     type "cfg": text payload, passed to the add-in's cg_remote_cfg() (CG100+:
                  rigcfg.c, the settings a replayed test needs); answers its text
     BATLOG1:
     type "tlog":   answers with a text: how long switching off, on and
                  saving took (cg_remote_tlog(); CG100+: cgos/src/tlog.c),
                  or "tlog none"
     type "usblog": answers with a text: who had the cable, when (cable.c)
     type "batlog": answers with a message of application "cg", type "batlog":
                  the add-in's battery log (cg_remote_batlog(); CG100+:
                  cgos/src/batlog.c has the layout), or the text "batlog none"
     type "sandbox": from now on files are not written (cg_files_sandbox), so
                  replayed keys can't change the student's files. Only a
                  restart ends it (everything is read again from storage);
                  the add-in restarts by itself if the rig goes quiet for 2
                  minutes or the link goes away
     V110FIXES: "shot" sends what the panel shows (a theme's colours too), and "fs" / "fsr"
     list, read and remove files (remotefs.c). When the link may be open: cable.c, linkplan.h.
   keys.c merges the remote keys into every keyboard reading. */
#include "cg.h"

#include <gint/usb.h>
#include <gint/usb-ff-bulk.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <gint/defs/timeout.h>
#include <gint/clock.h>
#include "backlight.h"
#include "putrecv.h"
#include "cable.h"
#include "remotefs.h"

/* RIG1: the build id, from build.sh (build-cg/cg_build.h) */
#if __has_include("cg_build.h")
#include "cg_build.h"
#endif
#ifndef CG_BUILD
#define CG_BUILD __DATE__ "-" __TIME__
#endif
char const cg_build_id[] = "CGBUILD:" CG_BUILD;
/* The add-in's name and its settings for the rig: CG100+ has its own (rigcfg.c) */
__attribute__((weak)) char const cg_app_id[] = "addin";
/* V1GIAC: the add-in's own file in storage, as the loader and the rig name it ("CGOS.g3a" for
   CG100+, rigcfg.c); empty: not known */
__attribute__((weak)) char const cg_app_file[] = "";
__attribute__((weak)) int cg_remote_cfg(char const *in, char *out, int max)
{
    (void)in;
    return snprintf(out, max, "cfg none");
}
/* BATLOG1: the battery log's bytes for "batlog" (CG100+: batlog.c); 0: none */
/* and its timing record as text for "tlog" (CG100+: tlog.c); 0: none */
__attribute__((weak)) int cg_remote_tlog(char const **text) { *text = NULL; return 0; }
__attribute__((weak)) int cg_remote_batlog(uint8_t const **data)
{
    *data = NULL;
    return 0;
}
static uint32_t g_sandbox_heard;    /* cg_ms() of the last message while in the sandbox */
#define SANDBOX_QUIET_MS 120000

/* (the link itself, open or closed: cable.c) */
#define REMOTE_IO_MS     2000   /* a host that stops reading: give the message up */
static char g_putlast[64] = "putstat none";
static bool g_putlast_read;
uint8_t cg_remote_rows[12];   /* same layout as the matrix rows in keys.c */

/* cable.c, before the link opens */
void cg_remote_opening(void)
{
    if(g_putlast_read) return;
    g_putlast_read = true;
    char t[64];
    int n = file_read("PUTLAST.TXT", t, sizeof t - 1);
    if(n > 0) { t[n] = 0; memcpy(g_putlast, t, n + 1); }
    put_state(g_putlast);
}

/* Out to the loader, which starts the add-in again: off the bus first, so that the computer sees it go */
static void leave(void)
{
    cg_remote_stop();
    exit(3);
}

/* A message to the host, in one or more pieces, given up when the host stops reading (gint's own
   senders wait for ever: a cable pulled out in the middle of a screenshot hung the calculator) */
static bool g_bad;
static void out(void const *p, int n)
{
    timeout_t tm = timeout_make_ms(REMOTE_IO_MS);
    if(!g_bad && n > 0 && usb_write_sync_timeout(usb_ff_bulk_output(), p, n, false, &tm) != 0) g_bad = true;
}
static void out_begin(char const *app, char const *type, int size)
{
    usb_fxlink_header_t h;
    usb_fxlink_fill_header(&h, app, type, size);
    g_bad = false;
    out(&h, sizeof h);
}
static void out_end(void)
{
    timeout_t tm = timeout_make_ms(REMOTE_IO_MS);
    if(!g_bad && usb_commit_sync_timeout(usb_ff_bulk_output(), &tm) != 0) g_bad = true;
    if(!g_bad) return;
    cg_cable_lost();                /* (its transfers dropped) */
}
static void say(char const *t)
{
    int n = (int)strlen(t);
    out_begin("fxlink", "text", n);
    out(t, n);
    out_end();
}
static void image_begin(int w, int h)
{
    usb_fxlink_image_t sub;
    out_begin("fxlink", "image", w * h * 2 + (int)sizeof sub);
    sub.width = __builtin_bswap32(w);
    sub.height = __builtin_bswap32(h);
    sub.pixel_format = __builtin_bswap32(USB_FXLINK_IMAGE_RGB565);
    out(&sub, sizeof sub);
}

/* V110FIXES: a row of the panel as it is now: VRAM, unless the add-in changes the colours on the way
   (CG100+'s themes: theme.c) */
__attribute__((weak)) void cg_remote_row(uint16_t *dst, int y)
{
    memcpy(dst, gint_vram + DWIDTH * y, DWIDTH * 2);
}
static void screenshot(void)
{
    static uint16_t row[DWIDTH];
    image_begin(DWIDTH, DHEIGHT);
    for(int y = 0; y < DHEIGHT; y++) {
        cg_remote_row(row, y);
        out(row, sizeof row);
    }
    out_end();
}

/* The OS's own screen buffer (384 x 216 at 0xAC000000 on OS 02.00 and 02.20).
   Nothing touches it while an add-in runs, so it still holds the last screen
   the OS world drew: the MPM menu the add-in was launched from. */
static void os_screenshot(void)
{
    image_begin(384, 216);
    out((void const *)0xac000000, 384 * 216 * 2);
    out_end();
}

/* File upload: putrecv.c has the protocol; these are its ends on the link */
int cg_remote_read(void *dst, uint32_t size)
{
    uint32_t got = 0;
    while(got < size) {
        timeout_t tm = timeout_make_ms(2000);
        int n = usb_read_sync_timeout(usb_ff_bulk_input(), (uint8_t *)dst + got, size - got, false, &tm);
        if(n <= 0)
            return -1;
        got += n;
    }
    return 0;
}

int put_io_read(void *dst, uint32_t size) { return cg_remote_read(dst, size); }

/* The app's own messages (cable.h) */
void cg_remote_send(char const *type, void const *data, int size)
{
    out_begin("cg", type, size);
    if(size > 0) out(data, size);
    out_end();
}
__attribute__((weak)) bool cg_remote_other(usb_fxlink_header_t const *h)
{
    (void)h;
    return false;
}

void put_io_reply(char const *text)
{
    say(text);
}

bool put_io_running(char const *name)
{
    if(!cg_flash_mode() || !cg_app_file[0])
        return false;
    for(int i = 0; ; i++) {             /* storage names: case does not count */
        char a = name[i], b = cg_app_file[i];
        if(a >= 'a' && a <= 'z') a -= 32;
        if(b >= 'a' && b <= 'z') b -= 32;
        if(a != b) return false;
        if(!a) return true;
    }
}

/* Saving a big add-in takes the OS a long while; reopening the USB link
   afterwards in the same run proved unreliable (the calculator never came
   back). So: close the link, save, note the result in PUTLAST.TXT and leave
   with code 3; MPM starts the (new) add-in, which opens a fresh link, and
   the laptop asks "putstat" for the result (or sends the next part). */
static void put_end(void)
{
    char t[80];
    cg_remote_hold();               /* (never released: this run ends) */
    cg_files_sandbox = false;       /* an upload is always saved */
    put_save(t, sizeof t);
    exit(3);
}

/* The result of the last put, read once before the link opens: a file call
   while a message is being handled closes the link under the reply and the
   reply then waits forever (the calculator froze after every put). */

static void put_stat(void)
{
    say(g_putlast);
}

void cg_remote_poll(void)
{
    /* RIG1: a sandbox nobody looks after any more (the rig stopped, or the
       cable came out): restart, so what was typed in it is dropped and the
       student's files are read again */
    if(cg_files_sandbox && (!cg_remote_connected()
            || (int32_t)(cg_ms() - g_sandbox_heard) > SANDBOX_QUIET_MS))
        leave();
    if(!cg_remote_connected())
        return;

    usb_fxlink_header_t h;
    while(cg_remote_open() && usb_fxlink_handle_messages(&h)) {
        bool ours = !strncmp(h.application, "cg", 16);
        if(cg_files_sandbox)
            g_sandbox_heard = cg_ms();
        cg_cable_heard();

        if(ours && !strncmp(h.type, "keys", 16) && h.size <= 8) {
            uint8_t codes[8];
            if(h.size > 0)
                put_io_read(codes, h.size);
            memset(cg_remote_rows, 0, sizeof cg_remote_rows);
            for(uint32_t i = 0; i < h.size; i++) {
                int row = codes[i] >> 4, col = 7 - (codes[i] & 15);
                if(row < 12 && col >= 0)
                    cg_remote_rows[row] |= 1 << col;
            }
        }
        else if(ours && !strncmp(h.type, "shot", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            screenshot();
        }
        else if(ours && !strncmp(h.type, "putb", 16)) put_begin(h.size);
        else if(ours && !strncmp(h.type, "putc", 16)) put_chunk(h.size);
        else if(ours && !strncmp(h.type, "pute", 16)) {
            if(h.size > 0) usb_fxlink_drop_transaction();
            put_end();
        }
        else if(ours && !strncmp(h.type, "mem", 16)) {
            /* where memory comes from: the biggest block malloc gives (and
               its address), next to the stack, VRAM and our own code */
            char t[160];
            uint32_t best = 0; void *at = NULL;
            for(uint32_t s = 4u << 20; s >= 16u << 10; s -= 16u << 10) {
                void *q = malloc(s);
                if(q) { best = s; at = q; free(q); break; }
            }
            int local;
            snprintf(t, sizeof t, "mem max %u at %p..%p stack %p vram %p code %p",
                (unsigned)best, at, (char *)at + best, (void *)&local, (void *)gint_vram, (void *)&put_begin);
            say(t);
        }
        else if(ours && !strncmp(h.type, "bl", 16)) {
            /* backlight from the laptop (dim or off while testing): 0..34, 255 = OS setting */
            uint8_t v = 255;
            if(h.size >= 1) put_io_read(&v, 1);
            if(h.size > 1) usb_fxlink_drop_transaction();
            static bool init;
            if(!init) init = backlight_init();
            char t[32];
            if(!init) snprintf(t, sizeof t, "bl unavailable");
            else {
                if(v == 255) backlight_restore(); else backlight_set(v);
                snprintf(t, sizeof t, "bl %d", backlight_get());
            }
            say(t);
        }
        else if(ours && !strncmp(h.type, "putv", 16)) {
            if(h.size > 0) usb_fxlink_drop_transaction();
            put_version();
        }
        else if(ours && !strncmp(h.type, "putstat", 16)) {
            put_stat();
        }
        else if(ours && !strncmp(h.type, "restart", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            say("restarting");
            leave();                 /* gint returns 3 to MPM, which starts us again */
        }
        else if(ours && !strncmp(h.type, "ver", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            char t[96];
            snprintf(t, sizeof t, "ver 1 %s %s", cg_app_id, cg_build_id + 8);
            say(t);
        }
        else if(ours && !strncmp(h.type, "cfg", 16)) {
            char in[64], t[96];
            in[0] = 0;
            if(h.size > 0 && h.size < sizeof in) {
                in[put_io_read(in, h.size) == 0 ? h.size : 0] = 0;
            }
            else if(h.size > 0)
                usb_fxlink_drop_transaction();
            cg_remote_cfg(in, t, sizeof t);
            say(t);
        }
        else if(ours && !strncmp(h.type, "sandbox", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            cg_files_sandbox = true;
            g_sandbox_heard = cg_ms();
            say("sandbox 1");
        }
        else if(ours && !strncmp(h.type, "batlog", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            uint8_t const *d;
            int n = cg_remote_batlog(&d);
            if(n <= 0 || !d)
                say("batlog none");
            else {
                out_begin("cg", "batlog", n);
                out(d, n);
                out_end();
            }
        }
        else if(ours && !strncmp(h.type, "tlog", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            char const *t;
            say(cg_remote_tlog(&t) > 0 && t ? t : "tlog none");
        }
        else if(ours && !strncmp(h.type, "usblog", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            char *t = malloc(CG_CABLE_NOTES * 72);
            say(t && cg_cable_text(t, CG_CABLE_NOTES * 72) > 0 ? t : "usblog none");
            free(t);
        }
        else if(ours && !strncmp(h.type, "fs", 16)) {
            char in[128];
            in[0] = 0;
            if(h.size > 0 && h.size < sizeof in && put_io_read(in, h.size) == 0) in[h.size] = 0;
            else if(h.size >= sizeof in) usb_fxlink_drop_transaction();
            bool ok = fs_ask(in);
            say(ok ? "fs" : "fs ?");
            if(ok) {
                cg_remote_hold();       /* the calls inside hold it too: one close for all of them */
                fs_run();
                cg_remote_release();
                return;
            }
        }
        else if(ours && !strncmp(h.type, "fsr", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            uint8_t const *d;
            uint32_t n;
            char const *t = fs_answer(&d, &n);
            out_begin("cg", "fsr", (int)(strlen(t) + 1 + n));
            out(t, (int)strlen(t));
            out("\n", 1);
            out(d, (int)n);
            out_end();
        }
        else if(ours && !strncmp(h.type, "osshot", 16)) {
            if(h.size > 0)
                usb_fxlink_drop_transaction();
            os_screenshot();
        }
        else if(cg_remote_other(&h))
            return;                     /* one at a time: the keys are looked at in between */
        else if(h.size > 0)
            usb_fxlink_drop_transaction();
    }
}
