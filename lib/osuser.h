/* cg: the calculator's User Name (System Manager > User Name), the OS's own record (V110FIXES).
   lib/osuser.c. Both texts are 0..19 of the OS's characters and a 0. */
#ifndef CG_OSUSER_H
#define CG_OSUSER_H

#include <stdbool.h>
#include <stdint.h>

#define CG_USER_MAX 20
/* false: this OS is not known, or no name was ever set (both then empty) */
bool cg_user_read(char name[CG_USER_MAX], char org[CG_USER_MAX]);
/* true when the OS has them now (nothing is written when it already had) */
bool cg_user_write(char const *name, char const *org);

/* the newest record in the OS's log (128 KiB at 0xA0BE0000), NULL: none. Pure: cgos/tests/v110ontest.py */
uint8_t const *cg_user_last(uint8_t const *log);

#endif
