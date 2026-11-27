/* =============================================================================
 * game/difficulty.c: the difficulty table
 * ============================================================================= */

#include "game/difficulty.h"
#include "game/tuning.h"   /* M16: the numbers per level */
#include "core/config.h"   /* WORLD_SCALE (blast sizes) */

#include <SDL3/SDL_stdinc.h>   /* SDL_expf */

/* NORMAL is the baseline the game was tuned at in M2 (all multipliers 1).
 * M8 balancing (the other difficulty levels
 * follow a fairer curve too): the speed / fire / shot-speed multipliers of Hard and Insane
 * were 1.2-1.8 and multiplied the whole wave curve, so their late waves
 * snowballed (Insane wave 30: fire x3.5, 11 shots on screen). Now they're
 * smaller, and Hard / Insane start 2 / 4 waves along the curve instead.
 * Wave 30: fire x1.94 / x2.25 / x2.55 and 7 / 8 / 9 shots on screen
 * (Normal / Hard / Insane), checked by test_progression. */
static DifficultyProfile PROFILES[DIFFICULTY_COUNT] = {
    [DIFFICULTY_EASY] = { .name = "EASY" },
    [DIFFICULTY_NORMAL] = { .name = "NORMAL" },
    [DIFFICULTY_HARD] = { .name = "HARD" },
    [DIFFICULTY_INSANE] = { .name = "INSANE" },
};

float wave_pressure(int wave, Difficulty d)
{
    const DifficultyProfile *p = difficulty_profile(d);
    int steps = SDL_max(wave, 1) - 1 + p->pressure_head_start;   /* waves along the curve */
    /* 1 - e^(-x): 0 at x = 0, and it approaches 1 but never reaches it.
     * Dividing by 10 sets how fast: after 10 more waves it's 63% there. */
    return p->pressure_scale * (1.0f - SDL_expf(-(float)steps / 10.0f));
}

const DifficultyProfile *difficulty_profile(Difficulty d)
{
    if (d < 0 || d >= DIFFICULTY_COUNT) {
        d = DIFFICULTY_NORMAL;
    }
    /* M16: the numbers come from the tuning file (one column per level:
     * difficulty_lives = 5 3 3 2), copied in on every call so an F7 reload
     * in a Debug build applies at once. The table keeps only the names. */
    DifficultyProfile *p = &PROFILES[d];
    const int i = (int)d;
    p->enemy_speed = tune.difficulty_enemy_speed[i];
    p->enemy_fire_rate = tune.difficulty_enemy_fire_rate[i];
    p->enemy_bullet_speed = tune.difficulty_enemy_bullet_speed[i];
    p->extra_enemy_bullets = tune.difficulty_extra_enemy_bullets[i];
    p->lives = tune.difficulty_lives[i];
    p->respawn_invuln = tune.difficulty_respawn_invuln[i];
    p->score_multiplier = tune.difficulty_score_multiplier[i];
    p->blast_radius = tune.difficulty_blast_radius[i];
    p->diver_bombs = tune.difficulty_diver_bombs[i];
    p->barrier_hp = tune.difficulty_barrier_hp[i];
    p->boss_hp = tune.difficulty_boss_hp[i];
    p->wavegen_budget = tune.difficulty_wavegen_budget[i];
    p->pressure_head_start = tune.difficulty_pressure_head_start[i];
    p->pressure_scale = tune.difficulty_pressure_scale[i];
    p->drop_rate = tune.difficulty_drop_rate[i];
    return p;   /* address of an element of the static table */
}
