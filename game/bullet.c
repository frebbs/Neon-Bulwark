/* =============================================================================
 * game/bullet.c: what this game's bullets are (see bullet.h; the pool itself
 * is the engine's physics/shots2d.c)
 * ============================================================================= */

#include "game/bullet.h"

#include "core/config.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

Bullet *bullet_spawn(BulletPool *pool, Vec2 pos, Vec2 vel)
{
    /* shots2d_spawn takes the FIRST free slot and sets kind BULLET_SHOT (0),
     * no pierce (user 0), last_hit -1. The caller changes these for special
     * bullets (weapon.c does for the laser). */
    Bullet *b = shots2d_spawn(pool, pos, vel);
    if (b != NULL) b->flags |= BULLET_COUNTS_MISS;
    return b;   /* NULL: pool full, the shot simply doesn't happen */
}

Vec2 bullet_hit_size(const Bullet *b)
{
    return b->kind == BULLET_LASER ? vec2(tune.laser_hit_w, tune.laser_hit_h) : vec2(tune.bullet_hit_w, tune.bullet_hit_h);
}

void bullet_pool_draw(const BulletPool *pool, Renderer *r, float alpha, Color color)
{
    /* A plain shot: a 4 x 28 streak, along its flight if it flies at an
     * angle (a Gunner's); bloom adds the glow around it. */
    const Shot2DLook streak = { .scale = WORLD_SCALE, .width = 4.0f, .length = 28.0f, .color = color };
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        /* 'const Bullet *': the pool was passed as const, so we may only read. */
        const Bullet *b = &pool->items[i];
        if (!b->alive) continue;
        if (b->kind != BULLET_LASER && b->kind != BULLET_DRONE) {
            shot2d_draw_streak(r, b, alpha, &streak);
            continue;
        }
        Vec2 p = shot2d_at(b, alpha);
        renderer_set_scale(r, p, WORLD_SCALE);   /* design sizes below, drawn at WORLD_SCALE */
        if (b->kind == BULLET_LASER) {
            /* A laser bolt: a long magenta streak with a white-hot core.
             * Twice as bright as a shot (HDR), so the bloom flares it. */
            const Color outer = { 2.6f, 0.5f, 2.2f, 1.0f };
            const Color core  = { 2.5f, 2.2f, 2.6f, 1.0f };
            renderer_rect(r, p, 8.0f, tune.laser_hit_h / WORLD_SCALE, outer);
            renderer_rect(r, p, 3.0f, tune.laser_hit_h / WORLD_SCALE - 8.0f, core);
        } else {
            renderer_rect(r, p, 3.0f, 18.0f, color_scale(color, tune.bullet_drone_brightness));   /* a drone's: thinner, a little dimmer */
        }
        renderer_reset_scale(r);
    }
}
