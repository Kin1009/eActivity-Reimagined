/* Link > Screen Receiver > Receive PC screen: the computer's screen on this one, sent by tools/screenrecv_pc.py (recvproto.h) */
#ifndef SCREENRECV_H
#define SCREENRECV_H

#include <stdbool.h>

/* Waits for the computer and shows what it sends, until BACK, AC or HOME. True: HOME */
bool screen_recv_run(void);
/* It is up: our link is wanted, whatever When plugged in says (usblink.c) */
bool screen_recv_on(void);

#endif
