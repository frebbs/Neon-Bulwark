/* =============================================================================
 * game/player.c: ship movement, firing and drawing
 * ============================================================================= */

#include "game/player.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* Tuning values. These will move to data files and difficulty profiles later. */

void player_init(Player *p, ShipType ship)
{
    memset(p, 0, sizeof *p);
    p->ship     = ship;
    p->thrust   = 1.0f;
    p->pos      = vec2((float)GAME_WIDTH * 0.5f, tune.player_y);
    p->prev_pos = p->pos;
    p->weapon       = WEAPON_BASIC;   /* already 0 from memset; said out loud for the reader */
    p->weapon_level = 1;
    p->mods = (PlayerMods){ .speed = 1.0f, .cooldown = 1.0f, .extra_shots = 0, .duration = 1.0f };
}

void player_launch_drones(Player *p)
{
    if (p->drone_time <= 0.0f) {
        /* New drones start on the ship and glide out to their places. */
        for (int i = 0; i < PLAYER_DRONES; i++) {
            p->drone_pos[i]  = p->pos;
            p->drone_prev[i] = p->pos;
        }
        p->drone_cooldown = tune.player_drone_first_delay;
    }
    p->drone_time = tune.drone_time * p->mods.duration;
}

/* Where drone 'i' wants to be: beside the ship, a little lower. */
static Vec2 drone_home(const Player *p, int i)
{
    float side = (i == 0) ? -1.0f : 1.0f;
    return vec2(p->pos.x + side * tune.player_drone_offset_x, p->pos.y + tune.player_drone_offset_y);
}

/* Moves the drones after the ship and lets them fire. */
static void update_drones(Player *p, BulletPool *bullets, float dt)
{
    if (p->drone_time <= 0.0f) return;
    /* "Exponential smoothing": move a fixed FRACTION of the way to the
     * target each tick, so they lag behind the ship and catch up smoothly.
     * 1 - e^(-k dt) makes that fraction the same at any tick rate. */
    float follow = 1.0f - SDL_expf(-tune.player_drone_follow * dt);
    for (int i = 0; i < PLAYER_DRONES; i++) {
        p->drone_prev[i] = p->drone_pos[i];
        p->drone_pos[i]  = vec2_lerp(p->drone_pos[i], drone_home(p, i), follow);
    }
    if (bullets == NULL) return;   /* not allowed to fire (wave intro): time stands still too */
    p->drone_time     -= dt;
    p->drone_cooldown -= dt;
    if (p->drone_cooldown <= 0.0f && bullet_pool_count_kind(bullets, BULLET_DRONE) <= tune.player_drone_max_shots - PLAYER_DRONES) {
        p->drone_cooldown = tune.player_drone_fire_interval;
        for (int i = 0; i < PLAYER_DRONES; i++) {
            Bullet *b = bullet_spawn(bullets, vec2(p->drone_pos[i].x, p->drone_pos[i].y - tune.player_drone_muzzle_up),
                                     vec2(0.0f, -tune.player_drone_shot_speed));
            if (b == NULL) break;
            b->kind        = BULLET_DRONE;
            b->counts_miss = false;   /* the drones' misses aren't the player's */
        }
    }
    if (p->drone_time <= 0.0f) p->drone_time = 0.0f;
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
    p->weapon_time = tune.weapon_time * p->mods.duration;
}

bool player_update(Player *p, const Input *input, BulletPool *bullets, float dt)
{
    p->prev_pos   = p->pos;
    p->anim_time += dt;
    /* M12: lean into the turn, easing in and out (exponential smoothing). */
    p->prev_bank = p->bank;
    p->bank += (clampf(input->move_x, -1.0f, 1.0f) - p->bank) * (1.0f - SDL_expf(-tune.player_bank_ease * dt));
    if (p->invuln_timer > 0.0f) {
        p->invuln_timer -= dt;
    }

    /* Movement: analog-friendly, since move_x can be anywhere from -1 to +1. */
    p->pos.x += input->move_x * tune.player_speed * p->mods.speed * dt;
    p->pos.x  = clampf(p->pos.x, tune.player_half_width, (float)GAME_WIDTH - tune.player_half_width);

    update_drones(p, bullets, dt);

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
        Vec2 muzzle = vec2(p->pos.x, p->pos.y + tune.player_muzzle_y);
        int extra = (p->weapon == WEAPON_BASIC) ? p->mods.extra_shots : 0;
        /* M11 Juggernaut: EVERY weapon fires twin volleys side by side
         * (twin rapid fire, two spread fans, two laser bolts). */
        int fired = ship_def(p->ship)->twin_shot
                  ? weapon_fire_twin(p->weapon, p->weapon_level, bullets, muzzle, extra, tune.twin_gap)
                  : weapon_fire(p->weapon, p->weapon_level, bullets, muzzle, extra);
        if (fired > 0) {
            p->fire_cooldown = lv->cooldown * p->mods.cooldown;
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

/* Each ship's image (M11 art round) and its on-screen width, chosen so all
 * three come out about the same height (~82 units) as the Vanguard. */
static const ArtId SHIP_ART[SHIP_COUNT]     = { [SHIP_VANGUARD] = ART_SHIP, [SHIP_STRIDER] = ART_STRIDER, [SHIP_JUGGERNAUT] = ART_JUGGERNAUT };
static const float SHIP_SPRITE_W[SHIP_COUNT] = { [SHIP_VANGUARD] = PLAYER_SPRITE_WIDTH, [SHIP_STRIDER] = 52.0f, [SHIP_JUGGERNAUT] = 88.0f };

/* The sprite for 'ship', or NULL (vector graphics, or the file is missing). */
static const Texture *ship_texture(const Art *art, ShipType ship)
{
    return (ship >= 0 && ship < SHIP_COUNT) ? art_get(art, SHIP_ART[ship]) : NULL;
}

/* Width and height of the ship sprite at 'scale' (1 = in play). */
static Vec2 ship_sprite_size(const Texture *tex, ShipType ship, float scale)
{
    float w = SHIP_SPRITE_W[(ship >= 0 && ship < SHIP_COUNT) ? ship : SHIP_VANGUARD] * scale;
    float h = w * (float)tex->height / (float)tex->width * PLAYER_SPRITE_SQUASH;
    return vec2(w, h);
}

/* The shield bubble round the ship and the two drones (M9 stage 2), drawn
 * as vectors: a shimmering ring of 24 segments and small diamonds. */
static void draw_specials(const Player *p, Renderer *r, Vec2 o, float alpha)
{
    if (p->shield) {
        renderer_set_scale(r, o, WORLD_SCALE);   /* the bubble hugs the (scaled) ship */
        const Color blue = { 0.35f, 0.55f, 1.0f, 0.55f + 0.2f * SDL_sinf(p->anim_time * 6.0f) };
        enum { SEGMENTS = 24 };
        for (int i = 0; i < SEGMENTS; i++) {
            float a0 = (float)i / (float)SEGMENTS * 2.0f * SDL_PI_F, a1 = (float)(i + 1) / (float)SEGMENTS * 2.0f * SDL_PI_F;
            /* An ellipse (wider than tall) hugging the ship. */
            Vec2 p0 = vec2(o.x + SDL_cosf(a0) * 64.0f, o.y - 4.0f + SDL_sinf(a0) * 52.0f);
            Vec2 p1 = vec2(o.x + SDL_cosf(a1) * 64.0f, o.y - 4.0f + SDL_sinf(a1) * 52.0f);
            neon_line(r, p0, p1, 2.5f, blue);
        }
        renderer_reset_scale(r);
    }
    if (p->drone_time > 0.0f) {
        /* In their last 3 seconds they blink, like the weapon bar. */
        float rate = r->style.reduce_flashing ? tune.player_drone_blink_rate_reduced : tune.player_drone_blink_rate;   /* slower with reduce flashing */
        bool hide = p->drone_time < tune.player_drone_blink_time && ((int)(p->drone_time * rate) % 2) == 1;
        const Color sky = { 0.3f, 0.9f, 1.0f, 1.0f };
        for (int i = 0; i < PLAYER_DRONES && !hide; i++) {
            Vec2 d = vec2_lerp(p->drone_prev[i], p->drone_pos[i], alpha);
            d.y += tune.player_drone_bob * SDL_sinf(p->anim_time * tune.player_drone_bob_rate + (float)i * 3.1f);   /* a gentle bob, out of step */
            const Vec2 diamond[4] = { { 0.0f, -14.0f }, { 10.0f, 0.0f }, { 0.0f, 12.0f }, { -10.0f, 0.0f } };
            renderer_set_scale(r, d, WORLD_SCALE);   /* each drone around its own centre */
            neon_poly(r, diamond, 4, d, 2.5f, sky);
            renderer_rect(r, d, 4.0f, 4.0f, (Color){ 2.0f, 2.2f, 2.4f, 1.0f });   /* hot core */
            renderer_reset_scale(r);
        }
    }
}

/* M12: the engine's glow and exhaust plume. A hot core at the nozzle and a
 * soft plume streaming back (down the screen); it flickers, and grows long
 * and bright when the ship warps between waves ('thrust'), so the jump is
 * felt on the ship too. Drawn with the soft dot (nothing without it). */
static void draw_exhaust(const Player *p, Renderer *r, const Art *art, Vec2 o)
{
    const Texture *dot = art_dot(art);
    if (dot == NULL) return;
    float t      = p->anim_time;
    float boost  = SDL_min(SDL_max(p->thrust - 1.0f, 0.0f) / tune.player_exhaust_warp_thrust, 1.0f);   /* 0 cruising .. 1 full warp */
    float length = tune.player_exhaust_length + tune.player_exhaust_flicker * SDL_sinf(t * tune.player_exhaust_flicker_rate) + tune.player_exhaust_warp_length * boost;
    Vec2  nozzle = vec2(o.x, o.y + tune.player_exhaust_y);
    /* The plume: one long stretched dot, centred half its length behind the nozzle. */
    renderer_sprite(r, dot, vec2(nozzle.x, nozzle.y + length * 0.45f), 18.0f + 6.0f * boost, length,
                    0.0f, (Color){ 1.0f, 0.45f + 0.3f * boost, 0.15f + 0.6f * boost, 0.55f });
    /* The hot core, pulsing fast. */
    float core = tune.player_exhaust_core + tune.player_exhaust_core_pulse * SDL_sinf(t * tune.player_exhaust_core_rate);
    renderer_sprite(r, dot, nozzle, core, core, 0.0f, (Color){ 1.8f, 1.2f, 0.6f, 0.9f });
}

void player_draw(const Player *p, Renderer *r, const Art *art, float alpha)
{
    /* Draw BETWEEN the last two ticks' positions, so movement looks smooth
     * even when the screen refreshes faster than the 60 Hz simulation. */
    Vec2 o = vec2_lerp(p->prev_pos, p->pos, alpha);

    /* Blink while invulnerable: hide the ship on alternate tenths of a
     * second. Casting float -> int drops the fraction, so this counts
     * tenths of a second; '% 2' checks whether that count is odd. */
    /* Reduce flashing (accessibility): blink twice a second instead of five
     * times, slow enough not to strobe. */
    float blink_rate = r->style.reduce_flashing ? tune.player_invuln_blink_rate_reduced : tune.player_invuln_blink_rate;
    if (p->invuln_timer > 0.0f && ((int)(p->invuln_timer * blink_rate) % 2) == 1) {
        return;
    }

    draw_specials(p, r, o, alpha);

    /* The ship itself: drawn at design size, shrunk to WORLD_SCALE around
     * its centre (the flame, the sprite and the vector hull alike). Every
     * return below resets the scale first. */
    renderer_set_scale(r, o, WORLD_SCALE);


    /* Game review G-04: the eye should find your own ship first, so it
     * sits on a soft, steady glow (a constant: a pulsing one would read as a
     * power-up) and its flame is HDR-bright, so the bloom flares it. The
     * hitbox doesn't change. */
    renderer_glow(r, vec2(o.x, o.y + 6.0f), 64.0f, (Color){ 0.25f, 0.75f, 1.0f, 0.22f });

    /* Engine flame: its length flickers with a sine wave. */
    float flicker = tune.player_flame_length + tune.player_flame_flicker * SDL_sinf(p->anim_time * tune.player_flame_flicker_rate);
    const Color flame = { 2.0f, 0.9f, 0.25f, 0.95f };
    tri_at(r, o, -10.0f, 26.0f, 10.0f, 26.0f, 0.0f, 26.0f + flicker, flame);
    draw_exhaust(p, r, art, o);
    float bank = p->prev_bank + (p->bank - p->prev_bank) * alpha;

    /* The generated sprite, if loaded, replaces the vector hull. The
     * flame above stays procedural: it must never be still. */
    const Texture *tex = ship_texture(art, p->ship);
    if (tex != NULL) {
        Vec2 size = ship_sprite_size(tex, p->ship, 1.0f);
        Color tint = { PLAYER_SPRITE_GLOW, PLAYER_SPRITE_GLOW, PLAYER_SPRITE_GLOW, 1.0f };
        /* M12: banking. Seen from above a ship rolling into a turn gets
         * narrower (its wings tip up) and yaws a little towards the turn. */
        float roll = 1.0f - tune.player_bank_squash * SDL_fabsf(bank);
        renderer_sprite(r, tex, o, size.x * roll, size.y, bank * tune.player_bank_yaw, tint);
        renderer_reset_scale(r);
        return;
    }

    /* Hull (game/ship.c): the Vanguard's chevron, or the M11 ships' own. */
    ship_draw_hull(r, p->ship, o, 1.0f, 1.0f);
    renderer_reset_scale(r);
}

void ship_draw(Renderer *r, const Art *art, ShipType type, Vec2 pos, float height, float tilt, float lit)
{
    (void)tilt;
    const float scale = height / SHIP_HULL_HEIGHT;
    if (art != NULL) {
        player_draw_icon(r, art, type, pos, scale);   /* the sprite, or the vector hull */
    } else {
        ship_draw_hull(r, type, pos, scale, lit);     /* a locked ship: a dim outline */
    }
}

void player_draw_icon(Renderer *r, const Art *art, ShipType ship, Vec2 center, float scale)
{
    const Texture *tex = ship_texture(art, ship);
    if (tex != NULL) {
        Vec2 size = ship_sprite_size(tex, ship, scale * 1.1f);   /* the sprite's lines are thinner */
        const Color tint = { 1.1f, 1.1f, 1.1f, 0.9f };
        renderer_sprite(r, tex, center, size.x, size.y, 0.0f, tint);
        return;
    }

    ship_draw_hull(r, ship, center, scale, 0.9f);
}
