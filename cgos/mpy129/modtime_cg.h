/* PY129: time.time() and time.localtime(): the calculator's own clock (System > Date and Time) */
#include "shared/timeutils/timeutils.h"
uint32_t mpy_app_clock(void);           /* seconds since 1 Jan 2000 */
#define SINCE_1970 946684800            /* ... and from 1970 to there */
static void mp_time_localtime_get(timeutils_struct_time_t *tm)
{
    timeutils_seconds_since_epoch_to_struct_time((mp_timestamp_t)mpy_app_clock() + SINCE_1970, tm);
}
/* (with its milliseconds, so that two times a script takes can be told apart) */
uint64_t mpy129_time_ms(void);
static mp_obj_t mp_time_time_get(void) { return mp_obj_new_float((mp_float_t)mpy129_time_ms() / 1000); }
