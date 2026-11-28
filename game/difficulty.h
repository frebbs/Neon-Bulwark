/* =============================================================================
 * game/difficulty.h: what the four difficulty levels change in THIS game
 *
 * The engine owns the four levels and the numbers every game has (lives,
 * respawn time, score multiplier, the wave curve: core/difficulty.h, with
 * wave_pressure). This game has more per-level numbers of its own: enemy
 * speed, fire rate, wall strength, boss health... A BulwarkDifficulty is
 * the whole bundle, so the rules read one struct wherever difficulty
 * matters instead of scattering "if (difficulty == HARD)" through the code.
 * The numbers are in data/tuning.cfg: one line per field, one column per
 * level (difficulty_lives = 5 3 3 2).
 * ============================================================================= */
#pragma once

#include "core/difficulty.h"   /* Difficulty, DIFFICULTY_COUNT, wave_pressure, the engine's own profile */

typedef struct BulwarkDifficulty {
    const char *name;          /* shown in menus, e.g. "NORMAL" */
    float enemy_speed;         /* formation speed multiplier                       */
    float enemy_fire_rate;     /* how often enemies shoot (2 = twice as often)     */
    float enemy_bullet_speed;  /* enemy bullet speed multiplier                    */
    int   extra_enemy_bullets; /* added to the cap on enemy bullets on screen      */
    int   lives;               /* lives at the start of a game                     */
    float respawn_invuln;      /* seconds of invulnerability after respawning      */
    float score_multiplier;    /* harder levels score more (applied to all points) */
    float blast_radius;        /* how far a ground blast (Splitling, bomb) reaches  */
    int   diver_bombs;         /* bombs a Diver may drop on each dive              */
    int   barrier_hp;          /* hits a fresh wall cell can take (before the wall tier's bonus) */
    float boss_hp;             /* boss health multiplier (core and turrets)        */
    float wavegen_budget;      /* generated waves: how much the budget buys (more = tougher enemy mix) */
    int   pressure_head_start; /* harder levels start this many waves further along the wave curve */
    float pressure_scale;      /* x the wave curve (Easy climbs less high) */
    float drop_rate;           /* x the chance that a destroyed enemy drops a power-up */
} BulwarkDifficulty;

/* The bundle for 'd'. An out-of-range value gets NORMAL, so a corrupted
 * save file can never crash the game. The returned pointer points into a
 * static table: never free it, and read it at once (the next call refreshes
 * the numbers from the tuning file). */
const BulwarkDifficulty *bulwark_difficulty(Difficulty d);
