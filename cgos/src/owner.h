/* V110FIXES: the calculator's User Name in CG100+: the OS's own (lib/osuser.c), in System > User Name and
   on the power-off picture, where Casio's power-off message has it */
#pragma once
#include <stdbool.h>
#include "boot.h"

#define OWNER_MAX 20
void owner_changed(void);
void owner_read(char name[OWNER_MAX], char org[OWNER_MAX]);
/* false: neither the OS nor CG100P.USR has them now */
bool owner_write(char const *name, char const *org);
/* the two lines as boot.c draws them (malloc'd; NULL: no name set). keep: the frame is left as it was */
boot_owner_t *owner_picture(bool keep);
