/* =============================================================================
 * core/config.h: game-wide constants in one place
 *
 * Several modules need these numbers (the renderer, the game world, the main
 * loop). Defining them once here avoids several files quietly disagreeing.
 * ============================================================================= */
#pragma once

/* The game's LOGICAL resolution. All gameplay positions are in these units,
 * whatever the real window size. The renderer scales this area to fit the
 * window, adding black bars ("letterboxing") when the shapes don't match. */
enum {
    GAME_WIDTH  = 1920,
    GAME_HEIGHT = 1080,
};

/* Gameplay updates per second. The simulation ALWAYS advances in steps of
 * exactly 1/GAME_TICK_RATE seconds, however fast the screen refreshes. */
enum { GAME_TICK_RATE = 60 };
#define GAME_TICK_DT (1.0f / (float)GAME_TICK_RATE)   /* seconds per tick */
