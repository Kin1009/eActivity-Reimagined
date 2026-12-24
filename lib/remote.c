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
     type "batlog": answers with a message of application "cg", type "batlog":
                  the add-in's battery log (cg_remote_batlog(); CG100+:
                  cgos/src/batlog.c has the layout), or the text "batlog none"
     type "sandbox": from now on files are not written (cg_files_sandbox), so
                  replayed keys can't change the student's files. Only a
                  restart ends it (everything is read again from storage);
                  the add-in restarts by itself if the rig goes quiet for 2
                  minutes or the link goes away
     V110FIXES: "shot" sends what the panel shows (a theme's colours too), and "fs" / "fsr"
     list, read and remove files (remotefs.c). When the link may be open: linkplan.h.
   keys.c merges the remote keys into every keyboard reading. */
#include "cg.h"

#include <gint/usb.h>
#include <gint/usb-ff-bulk.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <gint/defs/timeout.h>
#include <gint/clock.h>
#include <gint/mpu/usb.h>
#include <gint/gint.h>
#include <gint/display.h>
#include "backlight.h"
#include "putrecv.h"
#include "linkplan.h"
#include "remotefs.h"
#include "usbflash.h"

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

static bool g_open;             /* the USB module is powered: the link open, with or without a host */
/* BAT1: the link was asked for (cg_remote_start): open while a cable is in, looked for while none is */
static bool g_want;
static uint32_t g_check;        /* cg_ms() of the next look (cg_remote_idle) */
static uint32_t g_since;        /* when it was opened */
/* V110FIXES (linkplan.h) */
static int g_hold;              /* cg_remote_hold calls not released: the link stays closed */
static bool g_was;              /* ... and it was open before the first */
static bool g_heard;            /* a message came since the cable went in, the last at g_heard_at */
static uint32_t g_heard_at;
static int g_closes;            /* times it was closed with nobody talking, since then */
static bool g_out;              /* no cable at the last look */
static bool g_back;             /* closed for an OS call only: to open again (cg_remote_kept) */
#define REMOTE_PROBE_MS  10000  /* the module would not open: try again after this long */
#define REMOTE_LOOK_MS   1000   /* open: is the cable still in, has a host come */
#define REMOTE_IO_MS     2000   /* a host that stops reading: give the message up */
/* USB1: no cable: look again after this long (cg_usb_probe_ms), and never less often than that while open */
static int g_probe_ms = REMOTE_LOOK_MS;
static int look_ms(void) { return g_probe_ms < REMOTE_LOOK_MS ? g_probe_ms : REMOTE_LOOK_MS; }
/* USB1: what the last look at the cable found, and a cable that came since cg_usb_plugged() */
static bool g_cable, g_cable_known, g_plug;
static bool cable_seen(bool in)
{
    if(in && !g_cable && g_cable_known) g_plug = true;     /* (not one already in at the start) */
    if(!in) { g_plug = false; g_out = true; g_back = false; }
    g_cable = in;
    g_cable_known = true;
    return in;
}
static char g_putlast[64] = "putstat none";
static bool g_putlast_read;
uint8_t cg_remote_rows[12];   /* same layout as the matrix rows in keys.c */

static bool link_open(void);
static bool vbus(void);

bool cg_remote_start(void)
{
    g_want = true;
    g_check = cg_ms() + look_ms();
    /* no cable by the port the OS reads: nothing to open (it was opened every 10 s to look) */
    if(!cable_seen(vbus())) return false;
    return link_open();
}

extern void usb_pipe_init_transfers(void);  /* gint */
static void link_close(void)
{
    if(g_open) {
        cg_mark(CG_MARK_LINK);
        /* usb_close() waits, for ever, for every transfer to end: one cut off by the host going away
           never does. Everything here is sent and waited for in place, so none is ours any more */
        usb_pipe_init_transfers();
        usb_close();
        cg_mark(0);
    }
    g_open = false;
    memset(cg_remote_rows, 0, sizeof cg_remote_rows);
}

/* The OS is about to run (a file, the battery, PowerOff): the USB module must be off, whether a host
   has configured it yet or not. Every cg_remote_hold is followed by one cg_remote_release; they nest */
void cg_remote_hold(void)
{
    if(g_hold++) return;
    g_was = g_open;
    link_close();
}

void cg_remote_release(void)
{
    if(g_hold <= 0 || --g_hold || !g_was) return;
    g_back = true;
    uint32_t now = cg_ms();
    if(cg_link_recent(g_heard, g_heard_at, now, CG_LINK_USED_MS)) { g_check = now; return; }    /* (at the next key wait) */
    g_check = now + cg_link_wait(g_closes++);
}

/* The cable: the port the OS itself reads for it (usbflash.c), 0xA4050162 bit 1: external power, the pin its
   BatteryCheck reads too (cgos/src/batt.c). It reads with the USB module off, on an OS whose code is not
   known as well: it is the calculator's, not the OS's. (The module's own INTSTS0.VBSTS does not show the
   cable on the CG100.) */
static bool vbus(void)
{
    int c = cg_usb_cable();
    return c < 0 ? (*(volatile uint8_t const *)0xA4050162u & 2u) != 0 : c;
}

/* BAT1: from cg_idle(), so only while the add-in waits for keys */
void cg_remote_idle(void)
{
    if(!g_want || g_hold)
        return;
    uint32_t now = cg_ms();
    if((int32_t)(now - g_check) < 0) {
        /* waiting to open an unused link again: a cable pulled out and put back starts afresh */
        static uint32_t look;
        if(g_open || (int32_t)(now - look) < look_ms()) return;
        look = now;
        if(!cable_seen(vbus()) || !g_out) return;
    }
    bool cable = cable_seen(vbus());
    if(g_open) {
        g_check = now + look_ms();
        if(!cable) {                        /* no cable (or it was pulled out) */
            link_close();
            g_check = now + g_probe_ms;
        }
        else if(!usb_is_open() && (int32_t)(now - g_since) >= CG_LINK_HOST_MS) {
            link_close();                   /* a charger, or a host that never came */
            g_check = now + cg_link_wait(g_closes++);
        }
        return;
    }
    if(!cable) { g_check = now + g_probe_ms; return; }
    if(g_out) { g_out = false; g_heard = false; g_closes = 0; }
    else if(g_closes && (int32_t)(now - key_last_at) < CG_LINK_KEYS_MS) { g_check = now + REMOTE_LOOK_MS; return; }
    /* V200SNAP: opening it takes a while: not in the second after a key (or after ON), unless it is in use */
    if(key_last_at && !cg_link_recent(g_heard, g_heard_at, now, CG_LINK_USED_MS) && (int32_t)(now - key_last_at) < 1000) {
        g_check = now + REMOTE_LOOK_MS;     /* (a look that stays due keeps the waits from sleeping) */
        return;
    }
    if(!link_open()) {
        g_check = now + REMOTE_PROBE_MS;
        return;
    }
    g_check = cg_ms() + look_ms();
}

/* sys.c: the key wait looks at the link every tick (else it sleeps as with no cable: a message's
   interrupt wakes it) */
bool cg_remote_busy(void)
{
    uint32_t now = cg_ms();
    return g_open && (cg_link_recent(g_heard, g_heard_at, now, CG_LINK_BUSY_MS)
        || (int32_t)(now - g_since) < CG_LINK_ENUM_MS || cg_files_sandbox);
}

static bool link_open(void)
{
    if(g_open)
        return true;
    if(g_hold)
        return false;
    if(!g_putlast_read) {
        g_putlast_read = true;
        char t[64];
        int n = file_read("PUTLAST.TXT", t, sizeof t - 1);
        if(n > 0) { t[n] = 0; memcpy(g_putlast, t, n + 1); }
        put_state(g_putlast);
    }
    cg_clock_os();          /* CLK1: the USB link only ever runs at the OS's clock */
    usb_interface_t const *interfaces[] = { &usb_ff_bulk, NULL };
    /* Does not wait for a host: with no cable this returns at once */
    cg_mark(CG_MARK_LINK);
    g_open = (usb_open(interfaces, GINT_CALL_NULL) == 0);
    if(g_open) g_back = false;
    cg_mark(0);
    g_since = cg_ms();
    return g_open;
}

void cg_remote_stop(void)
{
    g_want = g_back = false;
    link_close();
}

/* CLK1: the USB module is powered (the link is open, with or without a host) */
bool cg_remote_open(void)
{
    return g_open;
}

bool cg_remote_kept(void)
{
    return g_open || g_back;
}

bool cg_remote_connected(void)
{
    return g_open && usb_is_open();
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
    link_close();                   /* (its transfers dropped) */
    g_heard = false;
    g_check = cg_ms() + cg_link_wait(g_closes++);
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

//--- USB1: the cable, and the OS's Select Connection Mode ----------------------

void cg_usb_probe_ms(int ms)
{
    g_probe_ms = ms > 0 ? ms : REMOTE_LOOK_MS;
    if(g_want && !g_open && (int32_t)(g_check - (cg_ms() + g_probe_ms)) > 0)
        g_check = cg_ms() + g_probe_ms;
}

int cg_usb_next(void)
{
    if(!g_want) return -1;
    int32_t d = (int32_t)(g_check - cg_ms());
    /* (an unused link waiting to open again: the cable is still looked at) */
    if(!g_open && d > g_probe_ms) d = g_probe_ms;
    return d > 0 ? d : 0;
}

bool cg_usb_in(void)
{
    return vbus();
}

bool cg_usb_plugged(void)
{
    bool p = g_plug;
    g_plug = false;
    return p;
}

void cg_usb_look_now(void)
{
    if(g_want && !g_open) g_check = cg_ms();
}

/* The OS's USBConnectPopup (Select Connection Mode), as Casio Unlocked's loader calls it
   (cu-loader src/calc/os_calc.c, F_USBPOPUP). Checked here: the version, and FNV-1a 32 of the
   function's first 64 bytes in the stock image (02.20: the OS image with its 12-byte header
   gap, as the simulator uses it; 02.00: cg100_2.00_aligned.bin, its PowerOff checked as power.c's) */
static struct { char version[11]; uint32_t addr, fnv; } const usb_popup_known[] = {
    { "02.20.0000", 0x800E9310u, 0xB81C8FAFu },
    { "02.00.0000", 0x800E7988u, 0x48E2F646u },
};

static uint32_t fnv64(uint8_t const *p)
{
    uint32_t h = 0x811C9DC5u;
    for(int i = 0; i < 64; i++) h = (h ^ p[i]) * 0x01000193u;
    return h;
}

uint32_t cg_usb_popup_addr(void)
{
    char const *v = cg_os_version();
    for(unsigned i = 0; v && i < sizeof usb_popup_known / sizeof *usb_popup_known; i++) {
        if(memcmp(v, usb_popup_known[i].version, 10)) continue;
        uint32_t a = usb_popup_known[i].addr;
        return fnv64((uint8_t const *)a) == usb_popup_known[i].fnv ? a : 0;
    }
    return 0;
}

bool cg_usb_popup(void)
{
    if(cg_files_sandbox) return false;
    uint32_t a = cg_usb_popup_addr();
    if(!a) return false;
    /* the box goes over the OS's screen buffer: make it this add-in's screen (as power.c) */
    uint16_t const *src = gint_vram + DWIDTH * ((DHEIGHT - 216) / 2) + (DWIDTH - 384) / 2;
    for(int y = 0; y < 216; y++)
        memcpy((uint16_t *)0xAC000000 + 384 * y, src + DWIDTH * y, 384 * 2);
    cg_clock_os();
    cg_os_keys_drop();                  /* (a key of an earlier OS call would close the box: usbflash.c) */
    cg_remote_hold();                   /* the OS takes the USB module */
    gint_world_switch(GINT_CALL((void *)a));
    cg_remote_release();
    return true;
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
int put_io_read(void *dst, uint32_t size)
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
    if(cg_files_sandbox && (!g_open || !usb_is_open()
            || (int32_t)(cg_ms() - g_sandbox_heard) > SANDBOX_QUIET_MS))
        exit(3);
    if(!g_open || !usb_is_open())
        return;

    usb_fxlink_header_t h;
    while(g_open && usb_fxlink_handle_messages(&h)) {
        bool ours = !strncmp(h.application, "cg", 16);
        if(cg_files_sandbox)
            g_sandbox_heard = cg_ms();
        g_heard = true;
        g_heard_at = cg_ms();
        g_closes = 0;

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
            exit(3);                 /* gint returns 3 to MPM, which starts us again */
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
        else if(h.size > 0)
            usb_fxlink_drop_transaction();
    }
}

/* USB1: USB Flash or OS Update at once, without the box. Found in the OS's own box (02.20 0x800E9310,
   02.00 0x800E7988): after the menu, row 1 (USB Flash) runs inline: the clock call, a check that the
   USB is ready, the "connected" screen, then the OS's USB loop (02.20 0x802A76C2) with mode byte
   0xFD8017B7 = 0 (or 3); its end messages. Row 2 (OS Update) is one function of its own,
   f(4) (02.20 0x800E9674, 02.00 0x800E7CA0). This runs those same calls in the same order. The two
   OSes' functions were matched call for call; the USB loop and the clock call are byte for byte the
   same in both (their first 64 bytes: FNV-1a 0xA09B751C, 0x4C48C337). Exam Mode's own paths are left
   out: in Exam Mode this does nothing. */
typedef struct {
    char version[11];
    uint32_t clk, exam, begin, end1, end2, busy, ready, flash3, scr1, scr7, draw, putdisp, prep, run,
             msg_done, msg_end, getkey, other, fail, osupd, osupd_fnv;
} usb_mode_os_t;
static usb_mode_os_t const usb_mode_known[] = {
    { "02.20.0000", 0x8029C902, 0x801B686A, 0x802B568E, 0x802B5604, 0x802B5688, 0x802B55E6, 0x8029434C,
      0x80293CAA, 0x8016F4EC, 0x8007BB1A, 0x802A2404, 0x8007B4DE, 0x8007E28A, 0x802A76C2, 0x801B50EC,
      0x80304546, 0x8022D6A2, 0x801B4FD6, 0x802A2C56, 0x800E9674, 0xAFAF4010 },
    { "02.00.0000", 0x80238C3E, 0x8015D282, 0x802519CA, 0x80251940, 0x802519C4, 0x80251922, 0x80230690,
      0x8022FFFA, 0x80115D50, 0x8007A7FE, 0x8023E740, 0x8007A2D4, 0x8007CDEA, 0x802439FE, 0x8015BB04,
      0x8029FDA6, 0x801D2BBA, 0x8015B9EE, 0x8023EF92, 0x800E7CA0, 0xF07C3A80 },
};
#define F0(a) ((int (*)(void))(a))
#define F1(a) ((int (*)(int))(a))
#define F3(a) ((int (*)(int, int, int))(a))
#define OSB(a) (*(volatile uint8_t *)(a))

static usb_mode_os_t const *g_mode_os;

/* in the OS's world (gint_world_switch) */
static int usb_mode_run(int mode)
{
    usb_mode_os_t const *o = g_mode_os;
    int r = -1;
    *(volatile uint32_t *)0xFD801C8C = 1;       /* as while the box is up */
    F0(o->begin)();
    F1(o->clk)(0);
    F0(o->end1)();
    F0(o->end2)();
    if(mode == 2) {
        F1(o->clk)(0);
        F1(o->osupd)(4);
        r = 0;
    }
    else {
        F1(o->clk)(0);
        OSB(0xFD8017B4) = 0;
        OSB(0xFD8017B7) = 0;
        if(F0(o->busy)() == 1 || F0(o->ready)() != 1) {
            F1(o->fail)(0);                     /* the OS's own "can't connect" */
            F0(o->end1)();
        }
        else {
            if(F0(o->flash3)() == 1) OSB(0xFD8017B7) = 3;
            F1(o->scr1)(1);
            F1(o->scr7)(7);
            F0(o->draw)();
            F0(o->putdisp)();
            F0(o->prep)();
            r = F0(o->run)();
            if(r == 0) F3(o->msg_done)(0x8C4, 0x8C5, 0x8C6);
            else if(r == 1) { int k; F3(o->msg_end)(0x8C7, 0x8C8, 0x8C9); ((int (*)(int *))o->getkey)(&k); }
            else if(r >= 0) F0(o->other)();
        }
    }
    F1(o->clk)(0);
    *(volatile uint32_t *)0xFD801C8C = 0;
    F0(o->end2)();
    F0(o->putdisp)();
    return r;
}

bool cg_usb_mode_known(void)
{
    if(!cg_usb_popup_addr()) return false;      /* (the box's check: the same OS image) */
    char const *v = cg_os_version();
    for(unsigned i = 0; i < sizeof usb_mode_known / sizeof *usb_mode_known; i++)
        if(!memcmp(v, usb_mode_known[i].version, 10)
           && fnv64((uint8_t const *)usb_mode_known[i].osupd) == usb_mode_known[i].osupd_fnv) {
            g_mode_os = &usb_mode_known[i];
            return true;
        }
    return false;
}

bool cg_usb_mode(int mode)
{
    if(cg_files_sandbox || (mode != 1 && mode != 2) || !cg_usb_mode_known()) return false;
    if(F0(g_mode_os->exam)() == 1) return false;
    uint16_t const *src = gint_vram + DWIDTH * ((DHEIGHT - 216) / 2) + (DWIDTH - 384) / 2;
    for(int y = 0; y < 216; y++)
        memcpy((uint16_t *)0xAC000000 + 384 * y, src + DWIDTH * y, 384 * 2);
    cg_clock_os();
    cg_os_keys_drop();
    cg_remote_hold();
    gint_world_switch(GINT_CALL(usb_mode_run, mode));
    cg_remote_release();
    return true;
}
