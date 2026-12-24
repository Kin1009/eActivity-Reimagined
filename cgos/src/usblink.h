/* CG100+ (USB1): the USB cable. Link, HOME's cell after Question: the OS's Select Connection Mode as
   a screen. On the other screens a cable put in opens nothing (usblink.c). */
#pragma once
#include <stdbool.h>

/* Link (HOME cell N); returns at HOME or BACK */
void link_run(void);
/* keywait.c's idle: ms to the next look at the cable (-1: none) */
int usb_idle_next(void);
/* main.c: how often the cable is looked at */
void usb_start(void);
