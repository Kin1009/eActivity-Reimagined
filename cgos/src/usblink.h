/* V200KINFIX: Link: the USB cable (usblink.c). The idea and the first screen are Kin1009's (PR #149) */
#ifndef USBLINK_H
#define USBLINK_H

#include <stdbool.h>

enum { LINK_BACK, LINK_HOME, LINK_DONE };

/* Waits for the cable, draw(cable) on the screen (1 in, 0 not, -1 not known on this OS), then runs Casio's USB Flash;
   everything unsaved is saved first. A cable that goes in starts it, one that was in already waits for EXE. LINK_DONE: it
   ran and is over (the storage may have other files now); LINK_BACK, LINK_HOME: left before. Database > My files > Add files */
int link_flash(void (*draw)(int cable));
/* Casio's OS Update, from behind()'s screen: Link's and System > Version > TOOLS's. No question first, and it waits for the
   cable by itself, as in Casio's System; AC there leaves it */
void link_update(void (*behind)(void));
/* The Link screen: true when HOME closed it */
#define LINK_LIT 10             /* + a row: only lit */
bool link_run(int go);          /* go: 0 USB Flash at once (HOME's search), -1 the list */
/* HOME: a cable put in while HOME is showing, or in an app before it. link_watch(true) as CG100+ starts and as HOME appears; link_watch(false) at each look, link_look()
   ms apart: true once, when the box is due (link_box: which of them, over behind()) */
bool link_watch(bool start);
int link_look(void);
void link_box(void (*behind)(void));
bool link_watched(void);        /* the setting is Ask, and an OS that is known */
/* V200CASIOLINK: Full Screen waits while Screen Receiver is on (usblink.c). back: it has ended: on again, if it was (HOME, an app opening);
   toggle: the setting's switch, which shows full_wanted() (settings.h) */
bool cg_screen_on(void);        /* (lib/cable.h) */
void link_full_back(void);
void link_full_toggle(void);

#endif
