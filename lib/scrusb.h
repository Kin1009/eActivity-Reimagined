/* cg: Screen Receiver's end of the USB module (scrusb.c). Only cable.c calls it: it has the cable, and says who may use it. */
#ifndef CG_SCRUSB_H
#define CG_SCRUSB_H

#include "scrfast.h"
#include "scrproto.h"

/* On the bus as the drive of scrproto.h; nothing waits for a computer. Everything it asks is answered from the interrupt.
   s: used until scr_usb_close(). f, not NULL: for our own program instead, as scrfast.h says, and s is not used */
void scr_usb_open(scr_t *s, fast_t *f);
void scr_usb_close(void);
/* Round a call of Casio's OS (one world switch): the module stays as it is, and only says "not now" meanwhile */
void scr_usb_hold(bool on);
/* The plug, as the module feels it; true once after it has changed */
bool scr_usb_plug_moved(void);
/* The interrupt kept away, for a moment */
void scr_usb_lock(void);
/* With it away: f has something new to send */
void scr_usb_go(void);
void scr_usb_unlock(void);

#endif
