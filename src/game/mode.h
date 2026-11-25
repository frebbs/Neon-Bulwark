/* =============================================================================
 * game/mode.h: the ways to play (M8)
 *
 * A tiny header of its own so that the save file (systems/save.h) can store
 * the chosen mode without pulling in all of the wave and formation code.
 * ============================================================================= */
#pragma once

/* Each mode decides where the waves come from (see game/wave.h). */
typedef enum GameMode {
    MODE_CLASSIC,   /* the hand-made waves in data/waves/classic.txt */
    MODE_ENDLESS,   /* generated waves; a new seed every game */
    MODE_DAILY,     /* generated waves; the seed is today's date, so everyone gets the same run */
    MODE_COUNT
} GameMode;

/* "CLASSIC", "ENDLESS", "DAILY" (for menus); "?" if out of range. Defined in wave.c. */
const char *game_mode_name(GameMode mode);
