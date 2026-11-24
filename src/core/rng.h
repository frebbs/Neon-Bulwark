/* =============================================================================
 * core/rng.h: a small, fast, SEEDED random number generator (PCG32)
 *
 * Why not the C library's rand()? rand() hides its state in a global
 * variable, its quality varies between systems, and we can't run two
 * independent streams. Here the state lives in a struct WE own. Seed it
 * with the same number and you get exactly the same sequence every time,
 * which is what will make replays and the "daily challenge" possible.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL_stdinc.h>   /* Uint32, Uint64 */

typedef struct Rng {
    Uint64 state;   /* changes on every call             */
    Uint64 inc;     /* selects the stream; must be odd   */
} Rng;

void   rng_seed(Rng *rng, Uint64 seed, Uint64 stream);
Uint32 rng_u32(Rng *rng);                          /* 0 .. 4294967295        */
int    rng_range(Rng *rng, int lo, int hi);        /* lo .. hi-1 (hi excluded) */
float  rng_float01(Rng *rng);                      /* 0.0 .. just under 1.0  */
float  rng_float_range(Rng *rng, float lo, float hi);
