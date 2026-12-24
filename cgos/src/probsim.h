/* CG100+ (V101PROBSIM): Prob Sim (HOME badge H): probsim.c, and Casio's generator probsim_rng.c */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PS_RNG_BYTES 16
void ps_rng_seed(int32_t seed);          /* Random Seed entered (1-99999) */
uint64_t ps_rng_next(void);              /* Ran#, in units of 10^-10 */
int ps_rng_int(int n);                   /* Int(Ran# x n): 0 .. n-1 */
int ps_rng_pick(uint16_t const *w, int n);   /* weighted (Bias, marbles left) */
void ps_rng_get(uint8_t out[PS_RNG_BYTES]);
void ps_rng_set(uint8_t const in[PS_RNG_BYTES]);
int32_t ps_rng_seed_now(void);
