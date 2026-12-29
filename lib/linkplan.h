/* cg: when the USB link may be open (V110FIXES).

   Sayer, 21 Dec: "for some reason my entire calc is frozen", the last picture on a dimmed
   panel, SHIFT AC dead, the USB module not answering its host. The link was the cause twice over:

   - The OS must never run while the USB module is powered (lib/files.c: "the OS call with the
     USB link open freezes the calculator"). Every caller asked usb_is_open(), which is only
     true once a host has CONFIGURED the calculator. From usb_open() until then (the host is
     reading the descriptors), and from every world switch on (gint's hrestore clears it), it is
     false with the module on: the battery reading (every 10 s), a file save, or the power-off
     then went into the OS in the middle of an enumeration. Now everything that enters the OS
     holds the link (cg_remote_hold), which goes by "is the module powered", not "is there a host".
   - Every one of those closed the link and opened it again at once, so a computer that never
     talks to CG100+ saw it unplugged and plugged in every 10 to 60 s, and each time was
     another chance to meet the first one.

   The rules, pure (cgos/tests/v110linktest.py runs lib/remote.c on them with a host that enumerates):
     - a link somebody talks to (a message in the last CG_LINK_USED_MS) opens again at the
       next key wait (one opening for several saves in a row): a rig or cg100-remote run goes on;
     - one nobody talks to stays closed after an OS call, until nobody has pressed a key for a
       while (so it is there when the calculator lies next to the computer), and each time that
       happens the wait gets longer (CG_LINK_WAITS), up to 5 minutes. It then stays up, quietly, until
       the next OS call;
     - a cable going in, or a message, starts the waits again from the shortest: V200CABLE: 2 s, as somebody who has just plugged
       it in and set something is waiting for it. After a session of Casio's, or with nobody at the other end, 20 s. */
#ifndef CG_LINKPLAN_H
#define CG_LINKPLAN_H

#include <stdbool.h>
#include <stdint.h>

#define CG_LINK_USED_MS  120000 /* a message this recently: in use */
#define CG_LINK_BUSY_MS  3000   /* a message this recently: poll at every tick (sys.c) */
#define CG_LINK_ENUM_MS  3000   /* just opened: the host is asking who this is */
#define CG_LINK_HOST_MS  30000  /* a cable but no host by now: a charger, or a computer asleep */
#define CG_LINK_GAP_MS   100    /* V200CABLE: closed at least this long: the computer sees it go */
#define CG_LINK_KEYS_MS  10000  /* no key for this long before an unused link opens again */

static inline int cg_link_wait(int closes)
{
    static int const waits[] = { 2000, 20000, 60000, 180000, 300000 };   /* (V200CABLE: soon back after the first) */
    int n = (int)(sizeof waits / sizeof *waits);
    return waits[closes < 0 ? 0 : closes < n ? closes : n - 1];
}

/* a message came within ms (heard: one ever came since the cable went in) */
static inline bool cg_link_recent(bool heard, uint32_t heard_at, uint32_t now, int ms)
{
    return heard && (int32_t)(now - heard_at) < ms;
}

#endif
