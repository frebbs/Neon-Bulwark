/* =============================================================================
 * game/difficulty.c: the difficulty table
 * ============================================================================= */

#include "game/difficulty.h"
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
static const DifficultyProfile PROFILES[DIFFICULTY_COUNT] = {
    [DIFFICULTY_EASY] = {
        .name = "EASY",   .enemy_speed = 0.85f, .enemy_fire_rate = 0.75f,
        .enemy_bullet_speed = 0.9f,  .extra_enemy_bullets = -1,
        .lives = 5, .respawn_invuln = 2.5f, .score_multiplier = 0.5f,
        .blast_radius = 60.0f * WORLD_SCALE,  .diver_bombs = 1, .barrier_hp = 3, .boss_hp = 0.7f,
        .wavegen_budget = 0.85f,
        .pressure_head_start = 0, .pressure_scale = 0.75f, .drop_rate = 1.3f },
    [DIFFICULTY_NORMAL] = {
        .name = "NORMAL", .enemy_speed = 1.0f,  .enemy_fire_rate = 1.0f,
        .enemy_bullet_speed = 1.0f,  .extra_enemy_bullets = 0,
        .lives = 3, .respawn_invuln = 2.0f, .score_multiplier = 1.0f,
        .blast_radius = 85.0f * WORLD_SCALE,  .diver_bombs = 1, .barrier_hp = 2, .boss_hp = 1.0f,
        .wavegen_budget = 1.0f,
        .pressure_head_start = 0, .pressure_scale = 1.0f, .drop_rate = 1.0f },
    [DIFFICULTY_HARD] = {
        .name = "HARD",   .enemy_speed = 1.1f,  .enemy_fire_rate = 1.15f,
        .enemy_bullet_speed = 1.07f, .extra_enemy_bullets = 1,
        .lives = 3, .respawn_invuln = 1.5f, .score_multiplier = 1.5f,
        .blast_radius = 110.0f * WORLD_SCALE, .diver_bombs = 2, .barrier_hp = 2, .boss_hp = 1.25f,
        .wavegen_budget = 1.15f,
        .pressure_head_start = 2, .pressure_scale = 1.0f, .drop_rate = 0.85f },
    [DIFFICULTY_INSANE] = {
        .name = "INSANE", .enemy_speed = 1.2f,  .enemy_fire_rate = 1.3f,
        .enemy_bullet_speed = 1.15f, .extra_enemy_bullets = 2,
        .lives = 2, .respawn_invuln = 1.2f, .score_multiplier = 2.0f,
        .blast_radius = 130.0f * WORLD_SCALE, .diver_bombs = 3, .barrier_hp = 1, .boss_hp = 1.5f,
        .wavegen_budget = 1.3f,
        .pressure_head_start = 4, .pressure_scale = 1.0f, .drop_rate = 0.75f },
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
    return &PROFILES[d];   /* address of an element of the static table */
}
