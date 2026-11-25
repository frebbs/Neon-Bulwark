/* =============================================================================
 * game/hazard.h: bombs and ground blasts, in fixed POOLS
 *
 * Two dangers that are neither bullets nor enemies:
 *  - BOMBS: dropped by diving Divers. They fall under gravity and blow up on
 *    the ground (or on the player). The player can shoot them down.
 *  - BLASTS: the explosion when a bomb or a Splitling hits the ground. A
 *    ring grows from the impact point for BLAST_GROW_TIME seconds; anything
 *    inside the growing ring is caught. Then it fades out, harmless.
 *
 * Like the bullet pool, both live in fixed arrays inside the struct: nothing
 * is allocated during play. This module only moves and draws them; the World
 * decides what they hit (it knows where the player and the ground are).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "render/renderer.h"

enum { BOMB_MAX = 16, BLAST_MAX = 16 };

#define BOMB_HIT_SIZE    22.0f   /* collision box (square) of a bomb               */
#define BLAST_GROW_TIME  0.30f   /* seconds the ring grows (the dangerous part)   */
#define BLAST_FADE_TIME  0.35f   /* seconds it then fades out (harmless)          */

typedef struct Bomb {
    Vec2  pos;
    Vec2  prev_pos;    /* last tick, for interpolation */
    Vec2  vel;
    float max_fall;    /* terminal falling speed, units per second */
    bool  alive;
} Bomb;

typedef struct Blast {
    Vec2  pos;         /* centre, on the ground line */
    float radius;      /* full size of the ring */
    float age;         /* seconds since it went off */
    Color color;
    bool  alive;
} Blast;

typedef struct Hazards {
    Bomb  bombs[BOMB_MAX];     /* both arrays live INSIDE the struct */
    Blast blasts[BLAST_MAX];
} Hazards;

void hazards_clear(Hazards *h);        /* everything gone */
void hazards_clear_bombs(Hazards *h);  /* bombs gone, blasts keep fading */

/* Returns the new bomb / blast (a pointer into the pool: don't keep it
 * across ticks), or NULL if the pool is full (then it simply doesn't happen). */
Bomb  *hazards_drop_bomb(Hazards *h, Vec2 pos, Vec2 vel, float max_fall);
Blast *hazards_add_blast(Hazards *h, Vec2 pos, float radius, Color color);

/* Bombs fall (gravity), blasts age and die when they've faded. */
void hazards_update(Hazards *h, float dt);

/* How far a blast reaches right now: grows from 0 to its radius during
 * BLAST_GROW_TIME, and 0 afterwards (the fading ring can't hurt). */
float blast_lethal_radius(const Blast *b);

int hazards_bomb_count(const Hazards *h);
int hazards_blast_count(const Hazards *h);

void hazards_draw(const Hazards *h, Renderer *r, float alpha, Uint64 tick);
