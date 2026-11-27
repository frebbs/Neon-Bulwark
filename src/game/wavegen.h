/* =============================================================================
 * game/wavegen.h: the procedural wave generator (Endless and Daily modes)
 *
 * wavegen_build turns (seed, wave number, difficulty) into a WaveDef. It is
 * a PURE function of those three numbers: it has its own random number
 * generator, seeded from them, and touches nothing else. So the same seed
 * always gives the same waves, on any machine. That's what makes the Daily
 * challenge possible: everyone who plays on the same day gets the same seed
 * (the date), and so the same waves.
 *
 * How a formation wave is built:
 *  1. Pick a SHAPE: which of the 10 x 5 cells are used (full grid, V,
 *     diamond, checkerboard...).
 *  2. Work out a BUDGET: it grows with every wave and with the difficulty.
 *     Every enemy type has a cost (a Ray is cheap, a Gunner is dear).
 *  3. Start with every row as Rays, then "buy" upgrades for random rows
 *     with the budget. Only types the player has met by this wave can be
 *     bought; on the wave a type first appears it is always in.
 *  4. Sort the rows so the toughest types sit on top, like Classic.
 * Every 4th wave is a boss, as in Classic.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL_stdinc.h>   /* Uint64 */
#include "game/wave.h"
#include "game/difficulty.h"

/* Every BOSS_WAVE_EVERY-th generated wave (4, 8, 12...) is a boss fight. */
enum { BOSS_WAVE_EVERY = 4 };

/* Fills '*out' with wave number 'wave' (1, 2, 3...) of the run 'seed'. */
void wavegen_build(WaveDef *out, Uint64 seed, int wave, Difficulty difficulty);

/* Which boss (type and variant) is boss number 'number' (1, 2, 3...) of
 * the run 'seed': the Core Warden first, then the five others once each in
 * a shuffled order (plain), then any of them, usually with a variant. */
void wavegen_pick_boss(Uint64 seed, int number, BossType *type, BossVariant *variant);

/* The first wave on which the generator may use 'type' (Classic introduces
 * them on the same waves). */
int wavegen_unlock_wave(EnemyType type);

/* M11: generated waves can have a wave event (meteors, EMP, flare) from
 * this wave on (Classic introduces them on waves 13-15). */
#define WAVEGEN_EVENT_FROM 13

/* Walls stage 2: SHIFTING COVER can be rolled as a modifier from this wave,
 * and every formation wave from WAVEGEN_SHIFT_ALWAYS has it. */
#define WAVEGEN_SHIFT_FROM   12
#define WAVEGEN_SHIFT_ALWAYS 24

/* Walls stage 2: the wall layout for a wave. One per sector (two waves,
 * the same as the planets): sector 0 (waves 1-2) is STANDARD, after that
 * each sector draws a layout different from the one before. Its own
 * random stream per sector, so it never changes anything else. */
WallLayout wavegen_wall_layout(Uint64 seed, int wave);

/* What an enemy type costs from the wave budget. */
int wavegen_cost(EnemyType type);

/* The seed of a day's Daily challenge, e.g. wavegen_daily_seed(2026, 11, 25).
 * The same date always gives the same seed. */
Uint64 wavegen_daily_seed(int year, int month, int day);
