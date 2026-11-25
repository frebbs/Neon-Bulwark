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
#include "game/art.h"
#include "game/difficulty.h"
#include "audio/sfx.h"   /* only the SfxId names: the World never touches the sound device */

typedef enum WorldPhase {
    PHASE_WAVE_INTRO,
    PHASE_PLAYING,
    PHASE_PLAYER_DEAD,
    PHASE_GAME_OVER,
} WorldPhase;

/* A request to play a sound, recorded by the game rules during one tick.
 * The App reads the list after world_update and passes it to the mixer.
 * This keeps the rules free of audio code (so tests run without a sound
 * card) and is a small first step towards the event bus planned for M6. */
typedef struct SoundCue {
    SfxId id;
    float pan;      /* -1 left .. +1 right, from the x position */
    float volume;   /* 0..1 */
} SoundCue;

enum { WORLD_MAX_CUES = 16 };

typedef struct World {
    WorldPhase phase;
    float      phase_time;       /* seconds spent in the current phase */
    Difficulty difficulty;       /* chosen at world_init; see difficulty.h */

    Player     player;
    BulletPool player_bullets;
    BulletPool enemy_bullets;
    Formation  formation;
    Rng        rng;              /* gameplay randomness */
    ParticleSystem particles;    /* visual effects only, with their own RNG */

    int   score;
    int   hi_score;              /* survives restarts; the App loads/saves it per difficulty */
    int   lives;
    int   wave;
    float enemy_fire_timer;      /* seconds until the formation fires again */
    Vec2  death_pos;             /* where the player was destroyed (for the effect) */
    Uint64 tick;                 /* gameplay ticks since start */

    /* "Juice" */
    float  trauma;               /* 0..1: how hard the screen shakes; decays over time */
    float  shake_strength;       /* setting: 0 = no shake, 1 = full (accessibility) */
    int    hitstop_ticks;        /* > 0: the game is frozen for this many more ticks */

    /* Sounds requested during the LAST world_update (cleared at its start). */
    SoundCue cues[WORLD_MAX_CUES];
    int      cue_count;
} World;

/* 'seed' drives all randomness. The same seed and same inputs give the same
 * game. 'difficulty' picks the DifficultyProfile used for the whole session.
 * hi_score starts at 0: the caller sets it (from the save file) if it has one. */
void world_init(World *w, Uint64 seed, Difficulty difficulty);

/* Advances the game by exactly one fixed tick of 'dt' seconds. */
void world_update(World *w, const Input *input, float dt);

/* Draws the world. 'alpha' (0..1) is how far we are between the previous
 * tick and the current one, used to interpolate positions. 'art' holds the
 * sprites and background (BORROWED); NULL draws everything as vectors. */
void world_draw(const World *w, Renderer *r, const Art *art, float alpha);

/* Draws only the background (space colour, nebula, twinkling stars), with
 * 'tick' driving the twinkle. Used behind the menus. */
void world_draw_backdrop(Renderer *r, const Art *art, Uint64 tick);
