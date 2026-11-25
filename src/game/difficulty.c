/* =============================================================================
 * game/difficulty.c: the difficulty table
 * ============================================================================= */

#include "game/difficulty.h"

/* NORMAL is the baseline the game was tuned at in M2 (all multipliers 1). */
static const DifficultyProfile PROFILES[DIFFICULTY_COUNT] = {
    [DIFFICULTY_EASY] = {
        .name = "EASY",   .enemy_speed = 0.8f,  .enemy_fire_rate = 0.7f,
        .enemy_bullet_speed = 0.85f, .extra_enemy_bullets = -1,
        .lives = 5, .respawn_invuln = 2.5f, .score_multiplier = 0.5f,
        .blast_radius = 60.0f,  .diver_bombs = 1, .barrier_hp = 4, .boss_hp = 0.7f,
        .wavegen_budget = 0.85f },
    [DIFFICULTY_NORMAL] = {
        .name = "NORMAL", .enemy_speed = 1.0f,  .enemy_fire_rate = 1.0f,
        .enemy_bullet_speed = 1.0f,  .extra_enemy_bullets = 0,
        .lives = 3, .respawn_invuln = 2.0f, .score_multiplier = 1.0f,
        .blast_radius = 85.0f,  .diver_bombs = 1, .barrier_hp = 3, .boss_hp = 1.0f,
        .wavegen_budget = 1.0f },
    [DIFFICULTY_HARD] = {
        .name = "HARD",   .enemy_speed = 1.2f,  .enemy_fire_rate = 1.35f,
        .enemy_bullet_speed = 1.15f, .extra_enemy_bullets = 2,
        .lives = 3, .respawn_invuln = 1.5f, .score_multiplier = 1.5f,
        .blast_radius = 110.0f, .diver_bombs = 2, .barrier_hp = 3, .boss_hp = 1.25f,
        .wavegen_budget = 1.15f },
    [DIFFICULTY_INSANE] = {
        .name = "INSANE", .enemy_speed = 1.45f, .enemy_fire_rate = 1.8f,
        .enemy_bullet_speed = 1.3f,  .extra_enemy_bullets = 4,
        .lives = 2, .respawn_invuln = 1.2f, .score_multiplier = 2.0f,
        .blast_radius = 130.0f, .diver_bombs = 3, .barrier_hp = 2, .boss_hp = 1.5f,
        .wavegen_budget = 1.3f },
};

const DifficultyProfile *difficulty_profile(Difficulty d)
{
    if (d < 0 || d >= DIFFICULTY_COUNT) {
        d = DIFFICULTY_NORMAL;
    }
    return &PROFILES[d];   /* address of an element of the static table */
}
