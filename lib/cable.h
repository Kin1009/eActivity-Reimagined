/* cg: who has the USB cable (V200CABLE; docs/ARCHITECTURE.md, "The USB cable: one owner").

   One owner at a time: nobody (the module off: a computer sees nothing), CG100+'s own link (remote.c's messages), Screen
   Receiver (scrproto.h, scrusb.c), or one of Casio's sessions (usbflash.c). Everything that enters Casio's OS goes through cg_os_run(). */
#ifndef CG_CABLE_H
#define CG_CABLE_H

#include <stdbool.h>
#include <stdint.h>
#include <gint/defs/call.h>

typedef enum {
    CG_CABLE_OUT,       /* no cable */
    CG_CABLE_IN,        /* plugged in, nobody has it */
    CG_CABLE_ASKING,    /* our link is open, no computer has answered yet */
    CG_CABLE_LINKED,    /* ... and one has */
    CG_CABLE_CASIO,     /* a session of Casio's */
    CG_CABLE_SCREEN,    /* Screen Receiver: on, no computer has set it up yet */
    CG_CABLE_SHOWN,     /* ... and one gets the pictures */
} cg_cable_t;
cg_cable_t cg_cable_state(void);

/* The one door to Casio's OS: a call in one world switch, the link closed before it, the USB module left off after it */
int cg_os_run(gint_call_t call);

/* Is our own link wanted now? Weak: yes. CG100+: only with Link > When plugged in > Remote (usblink.c) */
bool cg_link_wanted(void);
/* sys.c's waits call it: opens and closes the link as that says, sends what Screen Receiver has to */
void cg_remote_idle(void);

/* remote.c's: the keys a computer holds down (keys.c), and what it reads before the link opens */
extern uint8_t cg_remote_rows[12];
void cg_remote_opening(void);
/* ... and it says: a message came; the computer stopped reading in the middle of one; CG100+ is about to leave */
void cg_cable_heard(void);
void cg_cable_lost(void);
/* A message remote.c doesn't know: the app's, if it wants it. Weak: no. True: all of it was read. On the add-in's own time, in a key
   wait's look at the keys: no picture of ours may be drawn under it. Its ends: read all of size bytes (0; -1: the computer is gone),
   and an answer, waited for */
struct usb_fxlink_header;
bool cg_remote_other(struct usb_fxlink_header const *h);
int cg_remote_read(void *dst, uint32_t size);
void cg_remote_send(char const *type, void const *data, int size);
/* usbflash.c: a session begins (after a moment without any device) and ends */
void cg_cable_casio(bool on);
bool cg_screen_start(bool ours);

/* V200CASIOLINK: Screen Receiver: what is on the calculator's screen goes to the computer, whatever app is used, until the cable goes out,
   cg_screen_stop(), one of Casio's sessions, or the calculator goes off. Started by cg_usb_session(CG_USB_RECEIVER), or (CG_USB_VIEWER) for our own program.
   It goes on over a call of the OS (a file saved): the module is left alone there and a computer only waits. */
bool cg_screen_on(void);
void cg_screen_stop(char const *why);           /* why: for the notes; a constant text */
/* The add-in: something of the picture went to the panel (theme.c: every way there but the cursor's blinking). Cheap; no picture is made
   here unless the add-in has not waited for a key for half a second */
void cg_screen_drawn(void);

/* What happened to the cable, with the time: the last CG_CABLE_NOTES, in RAM (cg100-remote log). what: a constant text */
#define CG_CABLE_NOTES 64
void cg_cable_note(char const *what);
int cg_cable_text(char *out, int size);         /* its length */

#endif
