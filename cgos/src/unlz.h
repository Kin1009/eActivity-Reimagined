/* V200SIZE: n packed bytes of a part to out; how many they are there (unlz.S) */
#pragma once
#include <stdint.h>
int unlz(uint8_t *out, uint8_t const *z, int n);
