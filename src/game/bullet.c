/* =============================================================================
 * game/bullet.c: bullet pool logic
 * ============================================================================= */

#include "game/bullet.h"

#include <string.h>
#include "core/config.h"

void bullet_pool_clear(BulletPool *pool)
{
    /* Zeroing the whole array sets every 'alive' to false. */
    memset(pool, 0, sizeof *pool);
}

Bullet *bullet_spawn(BulletPool *pool, Vec2 pos, Vec2 vel)
{
    /* Linear search for a free slot. With 64 slots this costs nothing.
     * If pools grow to thousands we could keep a "free list" instead. */
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &pool->items[i];   /* pointer to slot i, NOT a copy of it */
        if (!b->alive) {
            b->alive    = true;
            b->pos      = pos;
            b->prev_pos = pos;   /* same as pos: otherwise the first frame would
                                    interpolate from wherever the old bullet was */
            b->vel      = vel;
            return b;
        }
    }
    return NULL;   /* pool full: the shot simply doesn't happen */
}

int bullet_pool_count(const BulletPool *pool)
{
    int count = 0;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        if (pool->items[i].alive) count++;
    }
    return count;
}

void bullet_pool_update(BulletPool *pool, float dt)
{
    const float margin = 64.0f;   /* let bullets leave the screen fully before removing them */

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &pool->items[i];
        if (!b->alive) continue;

        b->prev_pos = b->pos;
        b->pos = vec2_add(b->pos, vec2_scale(b->vel, dt));

        if (b->pos.y < -margin || b->pos.y > (float)GAME_HEIGHT + margin) {
            b->alive = false;    /* "freeing" a pooled object is just this */
        }
    }
}

void bullet_pool_draw(const BulletPool *pool, Renderer *r, float alpha, Color core, Color glow)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        /* 'const Bullet *': the pool was passed as const, so we may only read. */
        const Bullet *b = &pool->items[i];
        if (!b->alive) continue;

        Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);
        renderer_rect(r, p, 12.0f, 40.0f, glow);   /* soft outer glow (temporary, until bloom) */
        renderer_rect(r, p, 4.0f, 28.0f, core);    /* bright core */
    }
}
