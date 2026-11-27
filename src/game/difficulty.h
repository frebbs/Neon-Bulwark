/* =============================================================================
 * game/difficulty.h: difficulty levels as DATA
 *
 * A DifficultyProfile is a bundle of multipliers and numbers. The game rules
 * read them wherever difficulty matters, instead of scattering
 * "if (difficulty == HARD)" checks through the code. The numbers are in
 * data/tuning.cfg (M16): one line per field, one column per level
 * (difficulty_lives = 5 3 3 2); difficulty.c keeps the names.
 * ============================================================================= */
#pragma once

typedef enum Difficulty {
    DIFFICULTY_EASY,
    DIFFICULTY_NORMAL,
    DIFFICULTY_HARD,
    DIFFICULTY_INSANE,
    DIFFICULTY_COUNT
} Difficulty;

typedef struct DifficultyProfile {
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
    float drop_rate;           /* x the chance that a destroyed enemy drops a power-up (M9) */
} DifficultyProfile;

/* How much later waves press the player, from 0 towards 1: it rises
 * quickly at first, then levels off. On Normal: 0 on wave 1, about 0.33 on
 * wave 5, 0.6 on wave 10, 0.82 on wave 18, 0.95 on wave 31. Every per-wave
 * increase (formation speed, start height, fire rate, shot speed, dives) is
 * scaled by it, so late waves get harder SLOWLY instead of without limit.
 * (Before M8's balancing each of those grew by a fixed step per wave, and
 * wave 18 on Normal was far too fast.)
 *
 * The difficulty shapes the curve: Hard and Insane START further along it
 * (pressure_head_start waves), Easy climbs less high (pressure_scale). The
 * difficulty's own multipliers (enemy_speed...) are kept small on top, so
 * the late waves of every level stay a fair step apart instead of
 * multiplying into something unplayable. */
float wave_pressure(int wave, Difficulty d);

/* The profile for 'd'. An out-of-range value gets NORMAL, so a corrupted
 * save file can never crash the game. The returned pointer points into a
 * static read-only table: never free it. */
const DifficultyProfile *difficulty_profile(Difficulty d);
