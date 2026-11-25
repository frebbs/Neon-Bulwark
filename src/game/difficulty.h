/* =============================================================================
 * game/difficulty.h: difficulty levels as DATA
 *
 * A DifficultyProfile is a bundle of multipliers and numbers. The game rules
 * read them wherever difficulty matters, instead of scattering
 * "if (difficulty == HARD)" checks through the code. Adding a level, or
 * retuning one, means editing the table in difficulty.c, nothing else.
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
    int   barrier_hp;          /* hits a fresh barrier segment can take            */
    float boss_hp;             /* boss health multiplier (core and turrets)        */
    float wavegen_budget;      /* generated waves: how much the budget buys (more = tougher enemy mix) */
} DifficultyProfile;

/* The profile for 'd'. An out-of-range value gets NORMAL, so a corrupted
 * save file can never crash the game. The returned pointer points into a
 * static read-only table: never free it. */
const DifficultyProfile *difficulty_profile(Difficulty d);
