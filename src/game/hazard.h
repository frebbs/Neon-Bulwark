/* =============================================================================
 * game/hazard.h: bombs, blasts, mines and missiles, in fixed POOLS
 *
 * Dangers that are neither bullets nor enemies:
 *  - BOMBS: dropped by diving Divers. They fall under gravity and blow up on
 *    the ground (or on the player). The player can shoot them down.
 *  - BLASTS: the explosion when a bomb or a Splitling hits the ground. A
 *    ring grows from the impact point for BLAST_GROW_TIME seconds; anything
 *    inside the growing ring is caught. Then it fades out, harmless. An AIR
 *    blast (a mine) is a full circle instead of a dome on the ground.
 *  - MINES (M8, bosses): drift down slowly. When the ship comes near, a mine
 *    LIGHTS (blinks fast) and goes off a moment later; it also goes off on
 *    the ground, on a wall, or when shot.
 *  - MISSILES (M8, bosses): fly at a steady speed and turn towards a target
 *    (the ship) at a limited rate, always heading downwards (at most 35
 *    degrees off vertical). Above the walls they stop steering and fly
 *    straight, with their landing spot marked, so they can be dodged.
 *    They can be shot down.
 *
 * Like the bullet pool, both live in fixed arrays inside the struct: nothing
 * is allocated during play. This module only moves and draws them; the World
 * decides what they hit (it knows where the player and the ground are).
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "render/renderer.h"

enum { BOMB_MAX = 16, BLAST_MAX = 16, MINE_MAX = 12, MISSILE_MAX = 12 };

#define BOMB_HIT_SIZE    (22.0f * WORLD_SCALE)   /* collision box (square) of a bomb               */
#define BLAST_GROW_TIME  0.30f   /* seconds the ring grows (the dangerous part)   */
#define BLAST_FADE_TIME  0.35f   /* seconds it then fades out (harmless)          */
#define MINE_HIT_SIZE    (30.0f * WORLD_SCALE)   /* collision box of a mine                        */
#define MINE_FUSE        0.6f    /* seconds from lighting to going off             */
#define MISSILE_HIT_SIZE (20.0f * WORLD_SCALE)
#define MISSILE_LIFE     7.0f    /* seconds before a missile burns out             */

typedef struct Bomb {
    Vec2  pos;
    Vec2  prev_pos;    /* last tick, for interpolation */
    Vec2  vel;
    float max_fall;    /* terminal falling speed, units per second */
    bool  alive;
} Bomb;

typedef struct Blast {
    Vec2  pos;         /* centre: on the ground line, or in the air */
    float radius;      /* full size of the ring */
    float age;         /* seconds since it went off */
    Color color;
    bool  air;         /* a full circle (a mine), not a dome on the ground */
    bool  alive;
} Blast;

typedef struct Mine {
    Vec2  pos, prev_pos;
    float fall;        /* downward speed: starts fast, settles to a slow drift */
    float fuse;        /* seconds left once lit */
    bool  lit;         /* the ship came near: it's about to go off */
    bool  alive;
} Mine;

typedef struct Missile {
    Vec2  pos, prev_pos;
    Vec2  vel;
    float age;
    bool  committed;   /* stopped steering: flies straight now (its landing spot is marked) */
    bool  alive;
} Missile;

typedef struct Hazards {
    Bomb    bombs[BOMB_MAX];     /* all the arrays live INSIDE the struct */
    Blast   blasts[BLAST_MAX];
    Mine    mines[MINE_MAX];
    Missile missiles[MISSILE_MAX];
} Hazards;

void hazards_clear(Hazards *h);        /* everything gone */
void hazards_clear_bombs(Hazards *h);  /* bombs, mines and missiles gone; blasts keep fading */

/* Returns the new bomb / blast (a pointer into the pool: don't keep it
 * across ticks), or NULL if the pool is full (then it simply doesn't happen). */
Bomb  *hazards_drop_bomb(Hazards *h, Vec2 pos, Vec2 vel, float max_fall);
Blast *hazards_add_blast(Hazards *h, Vec2 pos, float radius, Color color);
Blast *hazards_add_air_blast(Hazards *h, Vec2 pos, float radius, Color color);
Mine    *hazards_drop_mine(Hazards *h, Vec2 pos);
/* 'dir' needn't be a unit vector; the missile flies at 'speed' along it. */
Missile *hazards_launch_missile(Hazards *h, Vec2 pos, Vec2 dir, float speed);

/* Bombs fall (gravity), mines drift and burn their fuses, missiles steer
 * towards 'target' (the ship), blasts age and die when they've faded. */
void hazards_update(Hazards *h, float dt, Vec2 target);

/* How far a blast reaches right now: grows from 0 to its radius during
 * BLAST_GROW_TIME, and 0 afterwards (the fading ring can't hurt). */
float blast_lethal_radius(const Blast *b);

int hazards_bomb_count(const Hazards *h);
int hazards_blast_count(const Hazards *h);
int hazards_mine_count(const Hazards *h);
int hazards_missile_count(const Hazards *h);

void hazards_draw(const Hazards *h, Renderer *r, float alpha, Uint64 tick);
