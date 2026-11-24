/* =============================================================================
 * game/player.c: ship movement, firing and drawing
 * ============================================================================= */

#include "game/player.h"

#include <string.h>
#include "core/config.h"

/* Tuning values. These will move to data files and difficulty profiles later. */
#define PLAYER_SPEED          900.0f   /* units per second                     */
#define PLAYER_HALF_WIDTH      44.0f   /* keeps the ship fully on screen       */
#define PLAYER_Y              ((float)GAME_HEIGHT - 110.0f)
#define PLAYER_FIRE_COOLDOWN    0.18f  /* minimum seconds between shots            */
#define PLAYER_MAX_SHOTS        3      /* player bullets allowed on screen at once */
#define PLAYER_BULLET_SPEED  1500.0f

void player_init(Player *p)
{
    memset(p, 0, sizeof *p);
    p->pos      = vec2((float)GAME_WIDTH * 0.5f, PLAYER_Y);
    p->prev_pos = p->pos;
}

void player_update(Player *p, const Input *input, BulletPool *bullets, float dt)
{
    p->prev_pos   = p->pos;
    p->anim_time += dt;
    if (p->invuln_timer > 0.0f) {
        p->invuln_timer -= dt;
    }

    /* Movement: analog-friendly, since move_x can be anywhere from -1 to +1. */
    p->pos.x += input->move_x * PLAYER_SPEED * dt;
    p->pos.x  = clampf(p->pos.x, PLAYER_HALF_WIDTH, (float)GAME_WIDTH - PLAYER_HALF_WIDTH);

    /* Firing: one shot per button PRESS (holding does nothing extra), with a
     * short cooldown and a cap on shots in flight, so every shot counts.
     * Rapid fire is planned as a power-up. */
    if (p->fire_cooldown > 0.0f) {
        p->fire_cooldown -= dt;
    }
    if (bullets != NULL && input_pressed(input, ACTION_FIRE) && p->fire_cooldown <= 0.0f &&
        bullet_pool_count(bullets) < PLAYER_MAX_SHOTS) {
        Vec2 muzzle = vec2(p->pos.x, p->pos.y - 40.0f);
        /* We don't need the returned pointer here; if the pool is full,
         * bullet_spawn returns NULL and nothing happens. */
        if (bullet_spawn(bullets, muzzle, vec2(0.0f, -PLAYER_BULLET_SPEED)) != NULL) {
            p->fire_cooldown = PLAYER_FIRE_COOLDOWN;
        }
    }
}

/* Helper: a triangle given as offsets from a centre point. */
static void tri_at(Renderer *r, Vec2 o, float ax, float ay, float bx, float by,
                   float cx, float cy, Color c)
{
    renderer_triangle(r, vec2(o.x + ax, o.y + ay), vec2(o.x + bx, o.y + by),
                      vec2(o.x + cx, o.y + cy), c);
}

void player_draw(const Player *p, Renderer *r, float alpha)
{
    /* Draw BETWEEN the last two ticks' positions, so movement looks smooth
     * even when the screen refreshes faster than the 60 Hz simulation. */
    Vec2 o = vec2_lerp(p->prev_pos, p->pos, alpha);

    /* Blink while invulnerable: hide the ship on alternate tenths of a
     * second. Casting float -> int drops the fraction, so this counts
     * tenths of a second; '% 2' checks whether that count is odd. */
    if (p->invuln_timer > 0.0f && ((int)(p->invuln_timer * 10.0f) % 2) == 1) {
        return;
    }

    const Color hull_glow = { 0.1f, 0.9f, 1.0f, 0.18f };
    const Color hull      = { 0.1f, 0.95f, 1.0f, 1.0f };   /* neon cyan    */
    const Color cutout    = { 0.02f, 0.01f, 0.06f, 1.0f }; /* background   */
    const Color accent    = { 1.0f, 0.2f, 0.8f, 1.0f };    /* neon magenta */

    /* Engine flame: its length flickers with a sine wave. */
    float flicker = 14.0f + 6.0f * SDL_sinf(p->anim_time * 40.0f);
    const Color flame = { 1.0f, 0.45f, 0.1f, 0.9f };
    tri_at(r, o, -10.0f, 26.0f, 10.0f, 26.0f, 0.0f, 26.0f + flicker, flame);

    /* A slightly larger, faint copy behind the hull fakes a glow until the
     * bloom shader arrives in milestone 3. */
    tri_at(r, o, 0.0f, -48.0f, -52.0f, 34.0f, 52.0f, 34.0f, hull_glow);

    /* Hull: a big arrowhead with a darker arrowhead cut out of it, which
     * leaves a chevron, a classic vector-graphics look. */
    tri_at(r, o, 0.0f, -40.0f, -44.0f, 28.0f, 44.0f, 28.0f, hull);
    tri_at(r, o, 0.0f, -10.0f, -24.0f, 28.0f, 24.0f, 28.0f, cutout);

    /* Wing-tip lights. */
    renderer_rect(r, vec2(o.x - 40.0f, o.y + 24.0f), 6.0f, 10.0f, accent);
    renderer_rect(r, vec2(o.x + 40.0f, o.y + 24.0f), 6.0f, 10.0f, accent);
}

void player_draw_icon(Renderer *r, Vec2 center, float scale)
{
    const Color hull   = { 0.1f, 0.95f, 1.0f, 0.9f };
    const Color cutout = { 0.02f, 0.01f, 0.06f, 1.0f };
    renderer_triangle(r, vec2(center.x, center.y - 40.0f * scale),
                      vec2(center.x - 44.0f * scale, center.y + 28.0f * scale),
                      vec2(center.x + 44.0f * scale, center.y + 28.0f * scale), hull);
    renderer_triangle(r, vec2(center.x, center.y - 10.0f * scale),
                      vec2(center.x - 24.0f * scale, center.y + 28.0f * scale),
                      vec2(center.x + 24.0f * scale, center.y + 28.0f * scale), cutout);
}
