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

void player_init(Player *p)
{
    memset(p, 0, sizeof *p);
    p->pos      = vec2((float)GAME_WIDTH * 0.5f, PLAYER_Y);
    p->prev_pos = p->pos;
    p->weapon       = WEAPON_BASIC;   /* already 0 from memset; said out loud for the reader */
    p->weapon_level = 1;
}

void player_give_weapon(Player *p, WeaponType weapon)
{
    if (weapon <= WEAPON_BASIC || weapon >= WEAPON_COUNT) {
        return;   /* not a power-up weapon: nothing to give */
    }
    if (p->weapon == weapon) {
        p->weapon_level = SDL_min(p->weapon_level + 1, WEAPON_MAX_LEVEL);
    } else {
        p->weapon       = weapon;
        p->weapon_level = 1;
    }
    p->weapon_time = WEAPON_TIME;
}

bool player_update(Player *p, const Input *input, BulletPool *bullets, float dt)
{
    p->prev_pos   = p->pos;
    p->anim_time += dt;
    if (p->invuln_timer > 0.0f) {
        p->invuln_timer -= dt;
    }

    /* Movement: analog-friendly, since move_x can be anywhere from -1 to +1. */
    p->pos.x += input->move_x * PLAYER_SPEED * dt;
    p->pos.x  = clampf(p->pos.x, PLAYER_HALF_WIDTH, (float)GAME_WIDTH - PLAYER_HALF_WIDTH);

    /* A power-up weapon runs down only while firing is allowed
     * ('bullets' not NULL), then it's back to the basic gun. */
    if (bullets != NULL && p->weapon != WEAPON_BASIC) {
        p->weapon_time -= dt;
        if (p->weapon_time <= 0.0f) {
            p->weapon       = WEAPON_BASIC;
            p->weapon_level = 1;
            p->weapon_time  = 0.0f;
        }
    }

    /* Firing. The basic gun fires once per button PRESS (holding does
     * nothing extra), with a short cooldown and a cap on shots in flight,
     * so every shot counts. Auto-fire weapons (rapid fire) keep firing
     * while the button is HELD. The numbers come from the weapon table. */
    if (p->fire_cooldown > 0.0f) {
        p->fire_cooldown -= dt;
    }
    const WeaponLevel *lv = weapon_level(p->weapon, p->weapon_level);
    bool trigger = lv->auto_fire ? input_down(input, ACTION_FIRE) : input_pressed(input, ACTION_FIRE);
    if (bullets != NULL && trigger && p->fire_cooldown <= 0.0f) {
        Vec2 muzzle = vec2(p->pos.x, p->pos.y + PLAYER_MUZZLE_Y);
        if (weapon_fire(p->weapon, p->weapon_level, bullets, muzzle) > 0) {
            p->fire_cooldown = lv->cooldown;
            return true;
        }
    }
    return false;
}

/* Helper: a triangle given as offsets from a centre point. */
static void tri_at(Renderer *r, Vec2 o, float ax, float ay, float bx, float by,
                   float cx, float cy, Color c)
{
    renderer_triangle(r, vec2(o.x + ax, o.y + ay), vec2(o.x + bx, o.y + by),
                      vec2(o.x + cx, o.y + cy), c);
}

/* On-screen size of the ship sprite in logical units, and its HDR
 * brightness (see ENEMY_SPRITE_GLOW in formation.c). The image is taller
 * than it is wide (228x256), so its height is squashed a little to keep
 * the ship low and close to the vector ship's footprint (88 x 68). */
#define PLAYER_SPRITE_WIDTH   90.0f
#define PLAYER_SPRITE_SQUASH  0.82f   /* height = width x aspect x this */
#define PLAYER_SPRITE_GLOW    1.4f

/* Width and height of the ship sprite at 'scale' (1 = in play). */
static Vec2 ship_sprite_size(const Texture *tex, float scale)
{
    float w = PLAYER_SPRITE_WIDTH * scale;
    float h = w * (float)tex->height / (float)tex->width * PLAYER_SPRITE_SQUASH;
    return vec2(w, h);
}

void player_draw(const Player *p, Renderer *r, const Art *art, float alpha)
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

    const Color hull      = { 0.1f, 0.95f, 1.0f, 1.0f };   /* neon cyan    */
    const Color cutout    = { 0.02f, 0.01f, 0.06f, 1.0f }; /* background   */
    const Color accent    = { 1.0f, 0.2f, 0.8f, 1.0f };    /* neon magenta */

    /* Engine flame: its length flickers with a sine wave. */
    float flicker = 14.0f + 6.0f * SDL_sinf(p->anim_time * 40.0f);
    const Color flame = { 1.0f, 0.45f, 0.1f, 0.9f };
    tri_at(r, o, -10.0f, 26.0f, 10.0f, 26.0f, 0.0f, 26.0f + flicker, flame);

    /* The generated sprite, if loaded, replaces the vector hull. The
     * flame above stays procedural: it must never be still. */
    const Texture *tex = art_get(art, ART_SHIP);
    if (tex != NULL) {
        Vec2 size = ship_sprite_size(tex, 1.0f);
        Color tint = { PLAYER_SPRITE_GLOW, PLAYER_SPRITE_GLOW, PLAYER_SPRITE_GLOW, 1.0f };
        renderer_sprite(r, tex, o, size.x, size.y, 0.0f, tint);
        return;
    }

    /* Hull: a big arrowhead with a darker arrowhead cut out of it, which
     * leaves a chevron, a classic vector-graphics look. */
    tri_at(r, o, 0.0f, -40.0f, -44.0f, 28.0f, 44.0f, 28.0f, hull);
    tri_at(r, o, 0.0f, -10.0f, -24.0f, 28.0f, 24.0f, 28.0f, cutout);

    /* Wing-tip lights. */
    renderer_rect(r, vec2(o.x - 40.0f, o.y + 24.0f), 6.0f, 10.0f, accent);
    renderer_rect(r, vec2(o.x + 40.0f, o.y + 24.0f), 6.0f, 10.0f, accent);
}

void player_draw_icon(Renderer *r, const Art *art, Vec2 center, float scale)
{
    const Texture *tex = art_get(art, ART_SHIP);
    if (tex != NULL) {
        Vec2 size = ship_sprite_size(tex, scale * 1.1f);   /* the sprite's lines are thinner */
        const Color tint = { 1.1f, 1.1f, 1.1f, 0.9f };
        renderer_sprite(r, tex, center, size.x, size.y, 0.0f, tint);
        return;
    }

    const Color hull   = { 0.1f, 0.95f, 1.0f, 0.9f };
    const Color cutout = { 0.02f, 0.01f, 0.06f, 1.0f };
    renderer_triangle(r, vec2(center.x, center.y - 40.0f * scale),
                      vec2(center.x - 44.0f * scale, center.y + 28.0f * scale),
                      vec2(center.x + 44.0f * scale, center.y + 28.0f * scale), hull);
    renderer_triangle(r, vec2(center.x, center.y - 10.0f * scale),
                      vec2(center.x - 24.0f * scale, center.y + 28.0f * scale),
                      vec2(center.x + 24.0f * scale, center.y + 28.0f * scale), cutout);
}
