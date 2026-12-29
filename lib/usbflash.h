/* V101FILES: USB Flash from inside an add-in (lib/usbflash.c). */
#ifndef CG_USBFLASH_H
#define CG_USBFLASH_H

#include <stdbool.h>
#include <stdint.h>

/* 1: the USB cable is in, 0: it is not, -1: unknown on this OS (02.20.0000 and
   02.00.0000 with the stock bytes are known). Reads the port the OS itself reads for it
   (02.20 0x8029434C: 0xA4050162 bit 1); no OS call, so it can be polled. */
int cg_usb_cable(void);

/* V200CABLE: one of the OS's own sessions, inside one call of the OS (cable.h has who owns the cable):
     CG_USB_FLASH   the calculator as a drive: what 02.20 0x800E9310, "Select Connection Mode", does once USB Flash is chosen
                    ("Preparing USB", the session, "Updating Main Memory"), without that pop-up: ask before, in the add-in's own way
     CG_USB_UPDATE  0x800E9674, what System > OS Update runs: its screens, its wait for the computer
     CG_USB_RECEIVER  Screen Receiver: not Casio's code, which can only show Casio's own screens (docs/ARCHITECTURE.md), but ours that
                    speaks the same to the computer. Returns at once, and goes on until cg_screen_stop() or the cable goes (cable.h)
     CG_USB_VIEWER  the same for our own program on the computer (tools/screenview_pc.py): faster, all 396 x 224 (scrfast.h)
   Before it, draw what its screens go over (the middle 384 x 216 of the screen, an empty page in Casio's colours) without
   showing it: it is put on the panel exactly where the OS draws. Returns when the session has ended or was left; the add-in
   then draws again and rereads its files. False at once, nothing done: another OS, or the rig replays keys (cg_files_sandbox).
   An add-in that runs from flash comes back only if its file is as it was (usbguard.S); else the calculator restarts: save
   what is unsaved before calling. */
typedef enum { CG_USB_FLASH, CG_USB_UPDATE, CG_USB_RECEIVER, CG_USB_VIEWER } cg_usb_kind_t;
bool cg_usb_session(cg_usb_kind_t kind);
/* V210USBSCREENS: the add-in's own pages in a session instead of Casio's (USB Flash and OS Update). Weak: none, NULL. Draws the page and
   returns the whole frame as the panel would show it (396 x 224, after a theme's colours); all of a session's pages must be the same in
   the 6 columns at each side and the last 8 rows: a later page is put up by the OS, whose screen is what lies between
     CG_PAGE_START   shown by the add-in itself before it returns: USB Flash getting ready (about 2 s); OS Update: its only page
     CG_PAGE_ON      USB Flash: the computer has the drive. Not shown, only drawn
     CG_PAGE_SAVING  USB Flash: the cable is out or the drive ejected, the main memory is brought up to date. Not shown
     CG_PAGE_CASIO   it will be Casio's pages after all: draw what they go over (above); returns nothing of use
   Once a computer begins to write a new OS, the page is Casio's own. */
typedef enum { CG_PAGE_START, CG_PAGE_ON, CG_PAGE_SAVING, CG_PAGE_CASIO } cg_usb_page_t;
uint16_t const *cg_usb_page(cg_usb_kind_t kind, cg_usb_page_t page);
/* ... and what Casio would have said in a box at the end of the last session with them, for the add-in to say: 0 nothing (or it was
   Casio's pages), 1 "Complete!", 2 "Terminated!", 0x100 + n Casio's error n (4 Memory ERROR, 13 Memory Full, 58 USB Connect ERROR ...),
   0x200 "Data conversion failed." */
int cg_usb_said(void);
/* Weak: dupdate(). An add-in that changes the colours on the way to the panel shows gint's screen as it is here */
void cg_panel_plain(void);

/* V101GEOM3: forget a key the OS recorded during an earlier OS call (nothing on an unknown OS): call it with every key
   up, after the last file call, before the OS's own screens (or the loader's list) read keys again. */
void cg_os_keys_drop(void);

#endif
