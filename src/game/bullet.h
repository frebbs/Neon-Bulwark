/* =============================================================================
 * game/bullet.h: bullets, stored in a fixed-size POOL
 *
 * Why a pool? Bullets appear and vanish constantly. Calling malloc/free for
 * each one is slow, fragments memory, and risks leaks and use-after-free bugs.
 * Instead, we reserve room for BULLET_POOL_SIZE bullets once, up front, and
 * flag each slot as alive or dead. Spawning finds a dead slot and reuses it.
 * Nothing is allocated or freed during gameplay.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "render/renderer.h"

typedef struct Bullet {
    Vec2 pos;        /* position this tick                           */
    Vec2 prev_pos;   /* position last tick (for smooth interpolation) */
    Vec2 vel;        /* units per second                             */
    bool alive;
} Bullet;

enum { BULLET_POOL_SIZE = 64 };

typedef struct BulletPool {
    Bullet items[BULLET_POOL_SIZE];   /* the whole array lives INSIDE the struct */
} BulletPool;

void bullet_pool_clear(BulletPool *pool);

/* Returns a pointer to the new bullet (so the caller can tweak it), or NULL
 * if every slot is in use. The pointer points INTO pool->items: it stays
 * valid as long as the pool exists, but the slot may be reused once the
 * bullet dies. Don't hold on to it across ticks. */
Bullet *bullet_spawn(BulletPool *pool, Vec2 pos, Vec2 vel);

void bullet_pool_update(BulletPool *pool, float dt);
void bullet_pool_draw(const BulletPool *pool, Renderer *r, float alpha);
