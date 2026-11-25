/* =============================================================================
 * game/world.h: everything that exists in one play session
 *
 * The World OWNS the player, the bullet pools, the enemy formation, the
 * particle system, the hazards (bombs and blasts), the barriers and the
 * random number generator. They are plain struct members (not pointers), so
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
#include "core/config.h"   /* GAME_HEIGHT, used by WORLD_GROUND_Y below */
#include "core/rng.h"
#include "input/input.h"
#include "render/renderer.h"
#include "game/player.h"
#include "game/bullet.h"
#include "game/formation.h"
#include "game/particle.h"
#include "game/hazard.h"
#include "game/barrier.h"
#include "game/boss.h"
#include "game/art.h"
#include "game/difficulty.h"
#include "core/events.h"

/* Where things are, vertically. Shared by the rules (world.c), the drawing
 * (world_draw.c) and the tests. */
#define WORLD_GROUND_Y  ((float)GAME_HEIGHT - 50.0f)    /* the neon line along the bottom */
#define WORLD_BARRIER_Y ((float)GAME_HEIGHT - 260.0f)   /* centre line of the barriers, 150 above the ship */

typedef enum WorldPhase {
    PHASE_WAVE_INTRO,
    PHASE_PLAYING,
    PHASE_PLAYER_DEAD,
    PHASE_GAME_OVER,
} WorldPhase;

typedef struct World {
    WorldPhase phase;
    float      phase_time;       /* seconds spent in the current phase */
    Difficulty difficulty;       /* chosen at world_init; see difficulty.h */

    Player     player;
    BulletPool player_bullets;
    BulletPool enemy_bullets;
    Formation  formation;
    Hazards    hazards;          /* Diver bombs and ground blasts */
    Barriers   barriers;         /* the neon walls above the player (rebuilt every wave) */
    Boss       boss;             /* the Core Warden on boss waves (state BOSS_NONE otherwise) */
    Rng        rng;              /* gameplay randomness */
    ParticleSystem particles;    /* visual effects only, with their own RNG */

    int   score;
    int   hi_score;              /* survives restarts; the App loads/saves it per difficulty */
    int   lives;
    int   wave;
    float enemy_fire_timer;      /* seconds until the formation fires again */
    float dive_timer;            /* seconds until a Diver may peel off */
    Vec2  death_pos;             /* where the player was destroyed (for the effect) */
    Uint64 tick;                 /* gameplay ticks since start */

    /* "Juice" */
    float  trauma;               /* 0..1: how hard the screen shakes; decays over time */
    float  shake_strength;       /* setting: 0 = no shake, 1 = full (accessibility) */
    int    hitstop_ticks;        /* > 0: the game is frozen for this many more ticks */

    /* Per-wave bookkeeping for the EVT_WAVE_CLEARED flags. */
    bool   wave_life_lost;       /* a life was lost during this wave */
    int    wave_shots_missed;    /* player shots that flew off the top this wave */

    /* Developer cheats (keys only in Debug builds, see states/play.c). */
    bool   cheat_infinite_lives; /* dying never costs a life; landing restarts the wave */
    bool   cheated;              /* a cheat was used this game: no hi-score, no achievements */

    /* What happened during the LAST world_update (cleared at its start), or
     * during world_init. The App dispatches these to its listeners (sounds,
     * achievements) after every tick: the rules never call them directly. */
    EventQueue events;
} World;

/* 'seed' drives all randomness. The same seed and same inputs give the same
 * game. 'difficulty' picks the DifficultyProfile used for the whole session.
 * hi_score starts at 0: the caller sets it (from the save file) if it has one. */
void world_init(World *w, Uint64 seed, Difficulty difficulty);

/* The same, with the infinite-lives dev cheat already on (or off) for the
 * new game, so even its very first events are marked cheated. */
void world_init_with_cheats(World *w, Uint64 seed, Difficulty difficulty, bool infinite_lives);

/* Developer cheats. Both mark the game as cheated (w->cheated), which stops
 * the hi-score from being raised and makes the achievements ignore events.
 * world_cheat_set_infinite_lives: turn infinite lives on or off.
 * world_cheat_skip_wave: end the current wave at once and start the next one
 * (no score, no "wave cleared" event). Does nothing on the game-over screen. */
void world_cheat_set_infinite_lives(World *w, bool on);
void world_cheat_skip_wave(World *w);

/* Advances the game by exactly one fixed tick of 'dt' seconds. */
void world_update(World *w, const Input *input, float dt);

/* Draws the world. 'alpha' (0..1) is how far we are between the previous
 * tick and the current one, used to interpolate positions. 'art' holds the
 * sprites and background (BORROWED); NULL draws everything as vectors. */
void world_draw(const World *w, Renderer *r, const Art *art, float alpha);

/* Draws only the background (space colour, nebula, twinkling stars), with
 * 'tick' driving the twinkle. Used behind the menus. */
void world_draw_backdrop(Renderer *r, const Art *art, Uint64 tick);
