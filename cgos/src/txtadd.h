/* V200CRASH: text added to the end of a line, never past it. "k += snprintf(t + k, sizeof t - k, ...)" counts what did not fit
   too: the next one then starts behind the line and has a size below 0, which is no limit at all. Returns the new length,
   at most size - 1. */
#pragma once
#include <stdarg.h>
#include <stdio.h>
__attribute__((format(printf, 4, 5))) static int txt_add(char *t, int size, int k, char const *f, ...)
{
    if(k >= size - 1) return size - 1;
    va_list a;
    va_start(a, f);
    int n = vsnprintf(t + k, size - k, f, a);
    va_end(a);
    return n < size - k ? k + n : size - 1;
}
