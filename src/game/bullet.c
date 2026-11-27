/* =============================================================================
 * game/bullet.c: bullet pool logic
 * ============================================================================= */

#include "game/bullet.h"

#include <string.h>
#include "core/config.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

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
            /* Defaults: an ordinary shot. The caller changes these for
             * special bullets (weapon.c does for the laser). */
            b->kind        = BULLET_SHOT;
            b->pierce      = 0;
            b->last_hit    = -1;
            b->counts_miss = true;
            return b;
        }
    }
    return NULL;   /* pool full: the shot simply doesn't happen */
}

Vec2 bullet_hit_size(const Bullet *b)
{
    return b->kind == BULLET_LASER ? vec2(tune.laser_hit_w, tune.laser_hit_h) : vec2(tune.bullet_hit_w, tune.bullet_hit_h);
}

int bullet_pool_count_kind(const BulletPool *pool, BulletKind kind)
{
    int count = 0;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        if (pool->items[i].alive && pool->items[i].kind == kind) count++;
    }
    return count;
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
    const float margin = tune.bullet_offscreen_margin;   /* let bullets leave the screen fully before removing them */

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &pool->items[i];
        if (!b->alive) continue;

        b->prev_pos = b->pos;
        b->pos = vec2_add(b->pos, vec2_scale(b->vel, dt));

        if (b->pos.y < -margin || b->pos.y > (float)GAME_HEIGHT + margin ||
            b->pos.x < -margin || b->pos.x > (float)GAME_WIDTH + margin) {   /* aimed shots can leave sideways */
            b->alive = false;    /* "freeing" a pooled object is just this */
        }
    }
}

void bullet_pool_draw_arrows(const BulletPool *pool, Renderer *r, float alpha, Color color)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *b = &pool->items[i];
        if (!b->alive) continue;
        float speed = vec2_length(b->vel);
        if (speed <= 0.0f) continue;
        Vec2 p    = vec2_lerp(b->prev_pos, b->pos, alpha);
        Vec2 dir  = vec2_scale(b->vel, 1.0f / speed);   /* unit vector along the flight */
        Vec2 side = vec2(-dir.y, dir.x);                /* at right angles to it */
        renderer_set_scale(r, p, WORLD_SCALE);
        Vec2 tip  = vec2_add(p, vec2_scale(dir, 14.0f));
        Vec2 back = vec2_sub(tip, vec2_scale(dir, 12.0f));
        /* The shaft, then two barbs: an arrowhead pointing where it flies. */
        renderer_line(r, vec2_sub(p, vec2_scale(dir, 14.0f)), tip, 4.0f, color);
        renderer_line(r, tip, vec2_add(back, vec2_scale(side, 8.0f)), 3.0f, color);
        renderer_line(r, tip, vec2_sub(back, vec2_scale(side, 8.0f)), 3.0f, color);
        renderer_reset_scale(r);
    }
}

void bullet_pool_draw_hot(const BulletPool *pool, Renderer *r, float alpha, Color color, Color core)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *b = &pool->items[i];
        if (!b->alive) continue;
        Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);
        float speed = vec2_length(b->vel);
        /* Straight down unless it moves (a Gunner's shot flies at an angle). */
        Vec2 dir = speed > 0.0f ? vec2_scale(b->vel, 1.0f / speed) : vec2(0.0f, 1.0f);
        renderer_set_scale(r, p, WORLD_SCALE);
        /* The coloured body (6 wide, 32 long), then the core on top of it:
         * thinner and shorter, so a rim of colour shows all round. */
        renderer_line(r, vec2_sub(p, vec2_scale(dir, 16.0f)), vec2_add(p, vec2_scale(dir, 16.0f)), 6.0f, color);
        renderer_line(r, vec2_sub(p, vec2_scale(dir, 11.0f)), vec2_add(p, vec2_scale(dir, 11.0f)), 2.0f, core);
        renderer_reset_scale(r);
    }
}

void bullet_pool_draw(const BulletPool *pool, Renderer *r, float alpha, Color color)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        /* 'const Bullet *': the pool was passed as const, so we may only read. */
        const Bullet *b = &pool->items[i];
        if (!b->alive) continue;

        Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);
        renderer_set_scale(r, p, WORLD_SCALE);   /* design sizes below, drawn at WORLD_SCALE */
        if (b->kind == BULLET_LASER) {
            /* A laser bolt: a long magenta streak with a white-hot core.
             * Twice as bright as a shot (HDR), so the bloom flares it. */
            const Color outer = { 2.6f, 0.5f, 2.2f, 1.0f };
            const Color core  = { 2.5f, 2.2f, 2.6f, 1.0f };
            renderer_rect(r, p, 8.0f, tune.laser_hit_h / WORLD_SCALE, outer);
            renderer_rect(r, p, 3.0f, tune.laser_hit_h / WORLD_SCALE - 8.0f, core);
        } else if (b->kind == BULLET_DRONE) {
            renderer_rect(r, p, 3.0f, 18.0f, color_scale(color, tune.bullet_drone_brightness));   /* thinner, a little dimmer */
        } else if (b->vel.x == 0.0f) {
            renderer_rect(r, p, 4.0f, 28.0f, color);   /* bloom adds the glow around it */
        } else {
            /* An angled shot (Gunner): a 28-unit streak along its direction.
             * Dividing the velocity by its length gives a "unit vector"
             * (length 1) pointing the same way. */
            Vec2 dir = vec2_scale(b->vel, 14.0f / vec2_length(b->vel));
            renderer_line(r, vec2_sub(p, dir), vec2_add(p, dir), 4.0f, color);
        }
        renderer_reset_scale(r);
    }
}
