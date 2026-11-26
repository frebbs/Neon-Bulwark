/* =============================================================================
 * game/bullet.h: bullets, stored in a fixed-size POOL
 *
 * Why a pool? Bullets appear and vanish constantly. Calling malloc/free for
 * each one is slow, fragments memory, and risks leaks and use-after-free bugs.
 * Instead, we reserve room for BULLET_POOL_SIZE bullets once, up front, and
 * flag each slot as alive or dead. Spawning finds a dead slot and reuses it.
 * Nothing is allocated or freed during gameplay.
 *
 * The same pool type is used for the player's bullets and the enemies'
 * bullets. The World simply owns two pools.
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include "core/math.h"
#include "render/renderer.h"

/* What kind of bullet (M9: the laser power-up fires a different one). */
typedef enum BulletKind {
    BULLET_SHOT,     /* an ordinary shot: gone after one hit */
    BULLET_LASER,    /* the player's laser bolt: longer, and pierces enemies */
    BULLET_DRONE,    /* a shot from the player's drones (M9): small, and doesn't count
                      * towards the gun's on-screen limit */
} BulletKind;

typedef struct Bullet {
    Vec2 pos;        /* position this tick                           */
    Vec2 prev_pos;   /* position last tick (for smooth interpolation) */
    Vec2 vel;        /* units per second                             */
    bool alive;
    /* Player shots only (enemy shots keep the defaults bullet_spawn sets): */
    BulletKind kind;
    int  pierce;       /* enemies it may still pass through (0: the next hit stops it) */
    int  last_hit;     /* index of the enemy it last went through, -1 none: a bolt
                        * overlaps an enemy for a few ticks and must hit it only once */
    bool counts_miss;  /* flying off the top counts as a missed shot ("perfect" waves) */
} Bullet;

enum { BULLET_POOL_SIZE = 128 };   /* 128: room for the bosses' spirals and rings */

/* Collision size of a bullet (a thin vertical box). */
#define BULLET_HIT_W  (6.0f * WORLD_SCALE)
#define BULLET_HIT_H (26.0f * WORLD_SCALE)
#define LASER_HIT_W   (8.0f * WORLD_SCALE)   /* the laser bolt is longer */
#define LASER_HIT_H  (64.0f * WORLD_SCALE)

/* The collision box of 'b' (depends on its kind). */
Vec2 bullet_hit_size(const Bullet *b);

typedef struct BulletPool {
    Bullet items[BULLET_POOL_SIZE];   /* the whole array lives INSIDE the struct */
} BulletPool;

void bullet_pool_clear(BulletPool *pool);

/* Returns a pointer to the new bullet (so the caller can tweak it), or NULL
 * if every slot is in use. The pointer points INTO pool->items: it stays
 * valid as long as the pool exists, but the slot may be reused once the
 * bullet dies. Don't hold on to it across ticks. */
Bullet *bullet_spawn(BulletPool *pool, Vec2 pos, Vec2 vel);

int  bullet_pool_count(const BulletPool *pool);   /* number of live bullets */
int  bullet_pool_count_kind(const BulletPool *pool, BulletKind kind);   /* live bullets of one kind */
void bullet_pool_update(BulletPool *pool, float dt);

/* 'color' may be HDR (channels above 1.0) to make the shots glow. */
void bullet_pool_draw(const BulletPool *pool, Renderer *r, float alpha, Color color);
/* Enemy shots (game review G-03): wider than bullet_pool_draw's, with a
 * white-hot 'core' down the middle, so they stand out from any background
 * whatever its colour (a plain orange tick vanished on orange planets). */
void bullet_pool_draw_hot(const BulletPool *pool, Renderer *r, float alpha, Color color, Color core);

/* Colour aid (M10 accessibility): draws every bullet as an ARROW pointing
 * the way it flies, so enemy shots differ from the player's plain streaks
 * by shape, not only by colour. */
void bullet_pool_draw_arrows(const BulletPool *pool, Renderer *r, float alpha, Color color);
