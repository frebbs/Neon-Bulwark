/* =============================================================================
 * game/bullet.h: bullets, stored in a fixed-size POOL
 *
 * Why a pool? Bullets appear and vanish constantly. Calling malloc/free for
 * each one is slow, fragments memory, and risks leaks and use-after-free bugs.
 * Instead, room for BULLET_POOL_SIZE bullets is reserved once, up front, and
 * each slot is flagged alive or dead. Spawning finds a dead slot and reuses it.
 * Nothing is allocated or freed during gameplay.
 *
 * The pool is the engine's (physics/shots2d.h): a Bullet IS a Shot2D and a
 * BulletPool a Shots2D (the typedefs below only give them this game's
 * names), so clearing, counting, moving and the plain drawing styles are
 * shots2d_clear, shots2d_count, shots2d_count_kind, shots2d_update and
 * shots2d_draw. What a bullet means stays here, in the Shot2D's game fields:
 *   kind      a BulletKind (below)
 *   user      enemies it may still pass through (0: the next hit stops it)
 *   last_hit  the enemy it last went through, -1 none: a bolt overlaps an
 *             enemy for a few ticks and must hit it only once
 *   flags     BULLET_COUNTS_MISS: flying off the top counts as a missed
 *             shot ("perfect" waves)
 *
 * The same pool type is used for the player's bullets and the enemies'
 * bullets. The World simply owns two pools.
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include "core/math.h"
#include "physics/shots2d.h"
#include "render/renderer.h"

/* What kind of bullet (M9: the laser power-up fires a different one). */
typedef enum BulletKind {
    BULLET_SHOT,     /* an ordinary shot: gone after one hit (0: what shots2d_spawn sets) */
    BULLET_LASER,    /* the player's laser bolt: longer, and pierces enemies */
    BULLET_DRONE,    /* a shot from the player's drones (M9): small, and doesn't count
                      * towards the gun's on-screen limit */
} BulletKind;

/* A bit of Shot2D.flags: this shot counts as a miss if it flies off the top. */
enum { BULLET_COUNTS_MISS = 1u << 0 };

typedef Shot2D  Bullet;
typedef Shots2D BulletPool;

enum { BULLET_POOL_SIZE = SHOTS2D_MAX };   /* 128: room for the bosses' spirals and rings */

/* The collision box of 'b' (a thin vertical box; depends on its kind). */
Vec2 bullet_hit_size(const Bullet *b);

/* A new ordinary shot (shots2d_spawn) that counts as a miss: returns a
 * pointer to it (so the caller can tweak it), or NULL if every slot is in
 * use. The pointer points INTO pool->items: it stays valid as long as the
 * pool exists, but the slot may be reused once the bullet dies. Don't hold
 * on to it across ticks. */
Bullet *bullet_spawn(BulletPool *pool, Vec2 pos, Vec2 vel);

/* The player's shots: laser bolts and drone shots in their own looks, the
 * rest as streaks (shot2d_draw_streak). 'color' may be HDR (channels above
 * 1.0) to make the shots glow. */
void bullet_pool_draw(const BulletPool *pool, Renderer *r, float alpha, Color color);
