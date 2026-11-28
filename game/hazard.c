/* =============================================================================
 * game/hazard.c: bombs and ground blasts (see hazard.h)
 * ============================================================================= */

#include "game/hazard.h"

#include <string.h>
#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */


void hazards_clear(Hazards *h)
{
    memset(h, 0, sizeof *h);   /* every 'alive' becomes false */
}

void hazards_clear_bombs(Hazards *h)
{
    /* Only the bombs array: 'sizeof h->bombs' is the size of the whole
     * array (BOMB_MAX bombs), because it's a real array, not a pointer. */
    memset(h->bombs, 0, sizeof h->bombs);
    memset(h->mines, 0, sizeof h->mines);
    memset(h->missiles, 0, sizeof h->missiles);
}

Bomb *hazards_drop_bomb(Hazards *h, Vec2 pos, Vec2 vel, float max_fall)
{
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &h->bombs[i];
        if (!b->alive) {
            *b = (Bomb){ .pos = pos, .prev_pos = pos, .vel = vel, .max_fall = max_fall, .alive = true };
            return b;
        }
    }
    return NULL;
}

Blast *hazards_add_blast(Hazards *h, Vec2 pos, float radius, Color color)
{
    for (int i = 0; i < BLAST_MAX; i++) {
        Blast *b = &h->blasts[i];
        if (!b->alive) {
            *b = (Blast){ .pos = pos, .radius = radius, .age = 0.0f, .color = color, .alive = true };
            return b;
        }
    }
    return NULL;
}

Blast *hazards_add_air_blast(Hazards *h, Vec2 pos, float radius, Color color)
{
    Blast *b = hazards_add_blast(h, pos, radius, color);
    if (b != NULL) b->air = true;
    return b;
}

Mine *hazards_drop_mine(Hazards *h, Vec2 pos)
{
    for (int i = 0; i < MINE_MAX; i++) {
        Mine *m = &h->mines[i];
        if (!m->alive) {
            *m = (Mine){ .pos = pos, .prev_pos = pos, .fall = 220.0f, .alive = true };
            return m;
        }
    }
    return NULL;
}

Missile *hazards_launch_missile(Hazards *h, Vec2 pos, Vec2 dir, float speed)
{
    float len = vec2_length(dir);
    if (len <= 0.0f) {   /* no direction given: straight down */
        dir = vec2(0.0f, 1.0f);
        len = 1.0f;
    }
    for (int i = 0; i < MISSILE_MAX; i++) {
        Missile *m = &h->missiles[i];
        if (!m->alive) {
            *m = (Missile){ .pos = pos, .prev_pos = pos, .vel = vec2_scale(dir, speed / len), .alive = true };
            return m;
        }
    }
    return NULL;
}

/* Turns a missile's velocity towards 'target' by at most MISSILE_TURN x dt
 * radians, keeping its speed. The cross product's sign says which way
 * round is shorter (left or right); the dot product gives the angle. */
static void steer_missile(Missile *m, Vec2 target, float dt)
{
    float speed = vec2_length(m->vel);
    Vec2 to = vec2_sub(target, m->pos);
    float to_len = vec2_length(to);
    if (speed <= 0.0f || to_len <= 1.0f) return;
    float cross = m->vel.x * to.y - m->vel.y * to.x;
    float dot   = m->vel.x * to.x + m->vel.y * to.y;
    float angle = SDL_atan2f(cross, dot);   /* signed angle from vel to 'to' */
    float turn  = SDL_clamp(angle, -tune.missile_turn * dt, tune.missile_turn * dt);
    float c = SDL_cosf(turn), s = SDL_sinf(turn);
    m->vel = vec2(m->vel.x * c - m->vel.y * s, m->vel.x * s + m->vel.y * c);
}

/* Keeps a missile heading DOWNWARDS, at most 35 degrees off vertical,
 * keeping its speed. A missile flying nearly flat (low, under the walls)
 * could chase the ship along the ground faster than it can run; this way it
 * always falls, and its sideways speed stays well below the ship's. */
static void limit_slant(Missile *m)
{
    float speed = vec2_length(m->vel);
    if (speed <= 0.0f) return;
    float down = SDL_max(m->vel.y, 0.0f);
    if (SDL_fabsf(m->vel.x) <= tune.missile_max_slant * down) return;   /* steep enough already */
    /* Rebuild the velocity at exactly the limit, on the same side, at the
     * same speed: the direction (+-0.70, 1) made one unit long, times speed. */
    float side = (m->vel.x < 0.0f) ? -1.0f : 1.0f;
    float len  = SDL_sqrtf(tune.missile_max_slant * tune.missile_max_slant + 1.0f);
    m->vel = vec2(side * tune.missile_max_slant * speed / len, speed / len);
}

void hazards_update(Hazards *h, float dt, Vec2 target)
{
    for (int i = 0; i < MINE_MAX; i++) {
        Mine *m = &h->mines[i];
        if (!m->alive) continue;
        m->prev_pos = m->pos;
        m->fall = SDL_max(m->fall - tune.mine_fall_slowdown * dt, tune.mine_drift);   /* slows to a drift */
        m->pos.y += m->fall * dt;
        if (m->lit) m->fuse -= dt;   /* the World sets it off when the fuse runs out */
    }
    for (int i = 0; i < MISSILE_MAX; i++) {
        Missile *m = &h->missiles[i];
        if (!m->alive) continue;
        m->prev_pos = m->pos;
        m->age += dt;
        if (m->pos.y < target.y - tune.missile_commit) {
            steer_missile(m, target, dt);
        } else {
            m->committed = true;   /* from here on a straight line (shown on the ground) */
        }
        limit_slant(m);
        m->pos = vec2_add(m->pos, vec2_scale(m->vel, dt));
    }
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &h->bombs[i];
        if (!b->alive) continue;
        b->prev_pos = b->pos;
        b->vel.y = SDL_min(b->vel.y + tune.bomb_gravity * dt, b->max_fall);
        b->vel.x *= 1.0f - tune.bomb_side_drag * dt;   /* sideways drift dies away: bombs fall nearly straight */
        b->pos = vec2_add(b->pos, vec2_scale(b->vel, dt));
    }
    for (int i = 0; i < BLAST_MAX; i++) {
        Blast *b = &h->blasts[i];
        if (!b->alive) continue;
        b->age += dt;
        if (b->age >= tune.blast_grow_time + tune.blast_fade_time) {
            b->alive = false;
        }
    }
}

float blast_lethal_radius(const Blast *b)
{
    if (!b->alive || b->age >= tune.blast_grow_time) {
        return 0.0f;
    }
    /* Ease-out (1 - (1-t)^2): fast at first, slowing at the edge, like a
     * shock wave. The SAME curve is used for drawing, so what you see is
     * exactly what can hit you. */
    float t = b->age / tune.blast_grow_time;
    return b->radius * (1.0f - (1.0f - t) * (1.0f - t));
}

int hazards_bomb_count(const Hazards *h)
{
    int n = 0;
    for (int i = 0; i < BOMB_MAX; i++) n += h->bombs[i].alive ? 1 : 0;
    return n;
}

int hazards_mine_count(const Hazards *h)
{
    int n = 0;
    for (int i = 0; i < MINE_MAX; i++) n += h->mines[i].alive ? 1 : 0;
    return n;
}

int hazards_missile_count(const Hazards *h)
{
    int n = 0;
    for (int i = 0; i < MISSILE_MAX; i++) n += h->missiles[i].alive ? 1 : 0;
    return n;
}

int hazards_blast_count(const Hazards *h)
{
    int n = 0;
    for (int i = 0; i < BLAST_MAX; i++) n += h->blasts[i].alive ? 1 : 0;
    return n;
}

/* A neon ring: straight segments around a circle. On the ground only the
 * upper half is drawn, as a dome; in the air ('full') the whole circle. */
static void draw_ring(Renderer *r, Vec2 c, float radius, float width, Color color, bool full)
{
    enum { SEGMENTS = 20 };
    int steps = full ? 2 * SEGMENTS : SEGMENTS;
    Vec2 prev = vec2(c.x - radius, c.y);
    for (int i = 1; i <= steps; i++) {
        float a = SDL_PI_F * (float)i / (float)SEGMENTS;   /* 0..pi: left -> top -> right (-> bottom -> left) */
        Vec2 p = vec2(c.x - radius * SDL_cosf(a), c.y - radius * SDL_sinf(a));
        neon_line(r, prev, p, width, color);
        prev = p;
    }
}

/* Bombs: a small diamond that blinks hot white / pink, so they read
 * as "danger" and not as an enemy shot. */
static void draw_bombs(const Hazards *h, Renderer *r, float alpha, Uint64 tick)
{
    bool blink = (tick / tune.hazard_bomb_blink_ticks) % 2 == 0;
    Color bomb = blink ? (Color){ 1.6f, 1.4f, 1.6f, 1.0f } : (Color){ 1.6f, 0.3f, 1.1f, 1.0f };
    if (r->style.reduce_flashing) {
        bomb = (Color){ 1.6f, 0.6f, 1.3f, 1.0f };    /* steady: no 5-per-second blink */
    }
    if (r->style.colour_aid) {
        bomb = color_scale(NEON_AID_DANGER, tune.hazard_bomb_aid_brightness);  /* the danger yellow; the X below marks it too */
    }
    for (int i = 0; i < BOMB_MAX; i++) {
        const Bomb *b = &h->bombs[i];
        if (!b->alive) continue;
        Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);
        renderer_set_scale(r, p, WORLD_SCALE);
        const Vec2 diamond[4] = { {0.0f, -13.0f}, {10.0f, 0.0f}, {0.0f, 13.0f}, {-10.0f, 0.0f} };
        neon_poly(r, diamond, 4, p, 3.0f, bomb);
        renderer_rect(r, p, 6.0f, 6.0f, bomb);
        if (r->style.colour_aid) {
            /* Colour aid: a cross inside the diamond, a shape no shot has. */
            renderer_line(r, vec2(p.x - 5.0f, p.y - 6.0f), vec2(p.x + 5.0f, p.y + 6.0f), 2.0f, bomb);
            renderer_line(r, vec2(p.x + 5.0f, p.y - 6.0f), vec2(p.x - 5.0f, p.y + 6.0f), 2.0f, bomb);
        }
        renderer_reset_scale(r);
    }
}

/* Mines: a spiky ring that blinks slowly, and fast once lit. */
static void draw_mines(const Hazards *h, Renderer *r, float alpha, Uint64 tick)
{
    for (int i = 0; i < MINE_MAX; i++) {
        const Mine *m = &h->mines[i];
        if (!m->alive) continue;
        Vec2 p = vec2_lerp(m->prev_pos, m->pos, alpha);
        /* Reduce flashing: a lit mine just stays bright instead of strobing. */
        bool on = m->lit ? (r->style.reduce_flashing || (tick / tune.hazard_mine_lit_blink_ticks) % 2 == 0) : (tick / tune.hazard_mine_idle_blink_ticks) % 2 == 0;
        Color c = on ? (Color){ 2.0f, 0.5f, 0.3f, 1.0f } : (Color){ 1.2f, 0.6f, 0.2f, 1.0f };
        if (r->style.colour_aid) c = color_scale(NEON_AID_DANGER, on ? tune.hazard_mine_aid_brightness_on : tune.hazard_mine_aid_brightness_off);
        enum { SPIKES = 8 };
        Vec2 star[SPIKES * 2];
        for (int k = 0; k < SPIKES * 2; k++) {
            float a = (float)k * SDL_PI_F / (float)SPIKES + (float)tick * tune.hazard_mine_spin;
            float rad = (k % 2 == 0) ? 17.0f : 10.0f;   /* spike tips and the dips between them */
            star[k] = vec2(rad * SDL_cosf(a), rad * SDL_sinf(a));
        }
        renderer_set_scale(r, p, WORLD_SCALE);
        neon_poly(r, star, SPIKES * 2, p, 2.5f, c);
        renderer_rect(r, p, 6.0f, 6.0f, c);
        renderer_reset_scale(r);
    }
}

/* Missiles: a small dart along its direction, with a flickering flame. */
static void draw_missiles(const Hazards *h, Renderer *r, float alpha, Uint64 tick)
{
    for (int i = 0; i < MISSILE_MAX; i++) {
        const Missile *m = &h->missiles[i];
        if (!m->alive) continue;
        Vec2 p = vec2_lerp(m->prev_pos, m->pos, alpha);
        float len = vec2_length(m->vel);
        if (len <= 0.0f) continue;
        Vec2 d = vec2_scale(m->vel, 1.0f / len);   /* unit vector along the flight */
        Vec2 side = vec2(-d.y, d.x);              /* at right angles to it */
        renderer_set_scale(r, p, WORLD_SCALE);
        Color body = { 2.0f, 0.4f, 0.7f, 1.0f };
        if (r->style.colour_aid) body = color_scale(NEON_AID_DANGER, tune.hazard_missile_aid_brightness);
        Vec2 nose = vec2_add(p, vec2_scale(d, 14.0f));
        Vec2 l = vec2_add(vec2_sub(p, vec2_scale(d, 10.0f)), vec2_scale(side, 7.0f));
        Vec2 rr = vec2_sub(vec2_sub(p, vec2_scale(d, 10.0f)), vec2_scale(side, 7.0f));
        neon_line(r, nose, l, 2.5f, body);
        neon_line(r, l, rr, 2.5f, body);
        neon_line(r, rr, nose, 2.5f, body);
        float flame = 10.0f + 6.0f * (float)((tick + (Uint64)i) % 3);
        renderer_line(r, vec2_sub(p, vec2_scale(d, 10.0f)), vec2_sub(p, vec2_scale(d, 10.0f + flame)), 4.0f,
                      (Color){ 2.0f, 1.2f, 0.3f, 0.9f });
        renderer_reset_scale(r);
    }
}

/* Blasts: a growing dome with a bright flash at the start, then the
 * ring fades out where it stopped. */
static void draw_blasts(const Hazards *h, Renderer *r)
{
    for (int i = 0; i < BLAST_MAX; i++) {
        const Blast *b = &h->blasts[i];
        if (!b->alive) continue;
        float radius, fade;
        if (b->age < tune.blast_grow_time) {
            radius = blast_lethal_radius(b);
            fade   = 1.0f;
        } else {
            radius = b->radius;
            fade   = 1.0f - (b->age - tune.blast_grow_time) / tune.blast_fade_time;
        }
        Color ring = b->color;
        ring.a *= fade;
        draw_ring(r, b->pos, radius, 4.0f, ring, b->air);
        /* A second, thinner ring just inside for a "shock wave" look. */
        Color inner = ring;
        inner.a *= 0.5f;
        draw_ring(r, b->pos, radius * 0.7f, 2.0f, inner, b->air);
        /* Reduce flashing: the first instant's flash at a third of its strength. */
        float flash_a = tune.hazard_blast_flash * (1.0f - b->age / tune.hazard_blast_flash_time) * (r->style.reduce_flashing ? tune.hazard_blast_flash_reduced : 1.0f);
        if (b->age < tune.hazard_blast_flash_time && b->air) {
            renderer_glow(r, b->pos, SDL_max(radius, b->radius * 0.4f), (Color){ 2.0f, 1.7f, 1.4f, flash_a });
        } else if (b->age < tune.hazard_blast_flash_time) {
            /* The first instant: a filled, white-hot half-disc (a "fan" of
             * triangles that all share the centre point) that fades fast. */
            Color flash = { 2.0f, 1.7f, 1.4f, flash_a };
            float fr = SDL_max(radius, b->radius * 0.35f);
            enum { FAN = 12 };
            for (int s = 0; s < FAN; s++) {
                float a0 = SDL_PI_F * (float)s / (float)FAN;
                float a1 = SDL_PI_F * (float)(s + 1) / (float)FAN;
                renderer_triangle(r, b->pos,
                                  vec2(b->pos.x - fr * SDL_cosf(a0), b->pos.y - fr * SDL_sinf(a0)),
                                  vec2(b->pos.x - fr * SDL_cosf(a1), b->pos.y - fr * SDL_sinf(a1)), flash);
            }
        }
    }
}

void hazards_draw(const Hazards *h, Renderer *r, float alpha, Uint64 tick)
{
    draw_bombs(h, r, alpha, tick);
    draw_mines(h, r, alpha, tick);
    draw_missiles(h, r, alpha, tick);
    draw_blasts(h, r);
}
