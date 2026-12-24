/* LOCK: is the calculator in CASIO's Exam Mode? The OS (02.00 and 02.20 alike)
   logs it in flash: 0x800 slots of 64 bytes from 0xA0B20000, filled in order;
   a slot of 0xFF is free. A slot counts once its first u16 is 0x0FFF; the last
   such slot's second u16 is the state: 0x95FF in, 0x9505 out, 0x0000 a kind
   was picked but never entered. (cu-loader NOTES.md, "Exam Mode", has where
   the OS reads and writes it.) Anything else counts as in Exam Mode: the lock
   and the restart at ON must then keep out of its way.
   Shared with hook/offhook.c, so no library calls. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define EXAM_LOG    0xA0B20000u
#define EXAM_SLOTS  0x800
#define EXAM_SLOT   64

static inline bool exam_log_on(uint8_t const *log)
{
    int state = -1, i;
    if(!log) return false;
    for(i = 0; i < EXAM_SLOTS; i++, log += EXAM_SLOT) {
        int k = 0;
        while(k < EXAM_SLOT && log[k] == 0xff) k++;
        if(k == EXAM_SLOT) break;
        if((log[0] << 8 | log[1]) == 0x0fff) state = log[2] << 8 | log[3];
    }
    if(i == EXAM_SLOTS) return true;            /* no free slot: the OS never leaves it so */
    return !(state == -1 || state == 0x9505 || state == 0);
}
