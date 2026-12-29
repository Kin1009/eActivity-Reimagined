/* V200REAL: a freeze ends in a record and a way out (stall.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void stall_start(void);
void stall_back(void);              /* a key wait begins: the message goes if the program went on by itself */
#ifndef M2_HOST
extern uint32_t volatile stall_alive;   /* counted up by work that says on the screen that it works (a byte came round to the same
                                           value in the 2 s between two looks: a crash's screen counts 128 a second) */
#define STALL_ALIVE() ((void)stall_alive++)
#else
#define STALL_ALIVE() ((void)0)
#endif
