/* =============================================================================
 * game/difficulty.c: the game's own difficulty table (see difficulty.h)
 * ============================================================================= */

#include "game/difficulty.h"
#include "core/tuning.h"   /* the numbers per level */

/* NORMAL is the baseline the game was tuned at (all multipliers 1). The
 * speed / fire / shot-speed multipliers of Hard and Insane are kept small:
 * they multiply the whole wave curve, and bigger ones made late waves
 * snowball. Hard and Insane start 2 / 4 waves along the curve instead
 * (pressure_head_start; the curve itself is the engine's wave_pressure). */
static BulwarkDifficulty PROFILES[DIFFICULTY_COUNT];

const BulwarkDifficulty *bulwark_difficulty(Difficulty d)
{
    if (d < 0 || d >= DIFFICULTY_COUNT) {
        d = DIFFICULTY_NORMAL;
    }
    /* The numbers come from the tuning file (one column per level), copied
     * in on every call so an F7 reload in a Debug build applies at once.
     * The name and the five numbers every game has are the engine's. */
    const DifficultyProfile *kit = difficulty_profile(d);
    BulwarkDifficulty *p = &PROFILES[d];
    const int i = (int)d;
    p->name = kit->name;
    p->enemy_speed = tune.difficulty_enemy_speed[i];
    p->enemy_fire_rate = tune.difficulty_enemy_fire_rate[i];
    p->enemy_bullet_speed = tune.difficulty_enemy_bullet_speed[i];
    p->extra_enemy_bullets = tune.difficulty_extra_enemy_bullets[i];
    p->lives = kit->lives;
    p->respawn_invuln = kit->respawn_invuln;
    p->score_multiplier = kit->score_multiplier;
    p->blast_radius = tune.difficulty_blast_radius[i];
    p->diver_bombs = tune.difficulty_diver_bombs[i];
    p->barrier_hp = tune.difficulty_barrier_hp[i];
    p->boss_hp = tune.difficulty_boss_hp[i];
    p->wavegen_budget = tune.difficulty_wavegen_budget[i];
    p->pressure_head_start = kit->pressure_head_start;
    p->pressure_scale = kit->pressure_scale;
    p->drop_rate = tune.difficulty_drop_rate[i];
    return p;   /* address of an element of the static table */
}
