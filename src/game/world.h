/* =============================================================================
 * game/world.h: everything that exists in one play session
 *
 * The World OWNS the player, the bullet pools, the enemy formation, the
 * particle system and the random number generator. They are plain struct members (not pointers), so
 * their memory is part of the World itself: no separate allocations,
 * nothing to free.
 *
 * The World moves through PHASES (a simple "state machine"):
 *
 *   WAVE_INTRO --(1.8 s)--> PLAYING --(player hit)--> PLAYER_DEAD
 *       ^                     |  ^                       |
 *       +---(wave cleared)----+  +---(lives left)--------+
 *                             |                          |
 *                   (enemies reach the ground)     (no lives left)
 *                             v                          v
 *                         GAME_OVER <--------------------+
 *                             |
 *                  (press FIRE) -> new game -> WAVE_INTRO
 * ============================================================================= */
#pragma once

#include <SDL3/SDL.h>
#include "core/rng.h"
#include "input/input.h"
#include "render/renderer.h"
#include "game/player.h"
#include "game/bullet.h"
#include "game/formation.h"
#include "game/particle.h"

typedef enum WorldPhase {
    PHASE_WAVE_INTRO,
    PHASE_PLAYING,
    PHASE_PLAYER_DEAD,
    PHASE_GAME_OVER,
} WorldPhase;

enum { PLAYER_START_LIVES = 3 };

typedef struct World {
    WorldPhase phase;
    float      phase_time;       /* seconds spent in the current phase */

    Player     player;
    BulletPool player_bullets;
    BulletPool enemy_bullets;
    Formation  formation;
    Rng        rng;              /* gameplay randomness */
    ParticleSystem particles;    /* visual effects only, with their own RNG */

    int   score;
    int   hi_score;              /* survives restarts (saved to disk in M5) */
    int   lives;
    int   wave;
    float enemy_fire_timer;      /* seconds until the formation fires again */
    Vec2  death_pos;             /* where the player was destroyed (for the effect) */
    Uint64 tick;                 /* gameplay ticks since start */
} World;

/* 'seed' drives all randomness. The same seed and same inputs give the same game. */
void world_init(World *w, Uint64 seed);

/* Advances the game by exactly one fixed tick of 'dt' seconds. */
void world_update(World *w, const Input *input, float dt);

/* Draws the world. 'alpha' (0..1) is how far we are between the previous
 * tick and the current one, used to interpolate positions. */
void world_draw(const World *w, Renderer *r, float alpha);
