/* =============================================================================
 * game/hazard.c: bombs and ground blasts (see hazard.h)
 * ============================================================================= */

#include "game/hazard.h"

#include <string.h>
#include "render/neon.h"

#define BOMB_GRAVITY 700.0f   /* units per second, per second */

void hazards_clear(Hazards *h)
{
    memset(h, 0, sizeof *h);   /* every 'alive' becomes false */
}

void hazards_clear_bombs(Hazards *h)
{
    /* Only the bombs array: 'sizeof h->bombs' is the size of the whole
     * array (BOMB_MAX bombs), because it's a real array, not a pointer. */
    memset(h->bombs, 0, sizeof h->bombs);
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

void hazards_update(Hazards *h, float dt)
{
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &h->bombs[i];
        if (!b->alive) continue;
        b->prev_pos = b->pos;
        b->vel.y = SDL_min(b->vel.y + BOMB_GRAVITY * dt, b->max_fall);
        b->vel.x *= 1.0f - 1.5f * dt;   /* sideways drift dies away: bombs fall nearly straight */
        b->pos = vec2_add(b->pos, vec2_scale(b->vel, dt));
    }
    for (int i = 0; i < BLAST_MAX; i++) {
        Blast *b = &h->blasts[i];
        if (!b->alive) continue;
        b->age += dt;
        if (b->age >= BLAST_GROW_TIME + BLAST_FADE_TIME) {
            b->alive = false;
        }
    }
}

float blast_lethal_radius(const Blast *b)
{
    if (!b->alive || b->age >= BLAST_GROW_TIME) {
        return 0.0f;
    }
    /* Ease-out (1 - (1-t)^2): fast at first, slowing at the edge, like a
     * shock wave. The SAME curve is used for drawing, so what you see is
     * exactly what can hit you. */
    float t = b->age / BLAST_GROW_TIME;
    return b->radius * (1.0f - (1.0f - t) * (1.0f - t));
}

int hazards_bomb_count(const Hazards *h)
{
    int n = 0;
    for (int i = 0; i < BOMB_MAX; i++) n += h->bombs[i].alive ? 1 : 0;
    return n;
}

int hazards_blast_count(const Hazards *h)
{
    int n = 0;
    for (int i = 0; i < BLAST_MAX; i++) n += h->blasts[i].alive ? 1 : 0;
    return n;
}

/* A neon ring: 'count' straight segments around a circle. Only the upper
 * half is drawn (the blast sits on the ground line), as a dome. */
static void draw_dome(Renderer *r, Vec2 c, float radius, float width, Color color)
{
    enum { SEGMENTS = 20 };
    Vec2 prev = vec2(c.x - radius, c.y);
    for (int i = 1; i <= SEGMENTS; i++) {
        float a = SDL_PI_F * (float)i / (float)SEGMENTS;   /* 0..pi: left -> top -> right */
        Vec2 p = vec2(c.x - radius * SDL_cosf(a), c.y - radius * SDL_sinf(a));
        neon_line(r, prev, p, width, color);
        prev = p;
    }
}

void hazards_draw(const Hazards *h, Renderer *r, float alpha, Uint64 tick)
{
    /* Bombs: a small diamond that blinks hot white / pink, so they read
     * as "danger" and not as an enemy shot. */
    bool blink = (tick / 6) % 2 == 0;
    Color bomb = blink ? (Color){ 1.6f, 1.4f, 1.6f, 1.0f } : (Color){ 1.6f, 0.3f, 1.1f, 1.0f };
    for (int i = 0; i < BOMB_MAX; i++) {
        const Bomb *b = &h->bombs[i];
        if (!b->alive) continue;
        Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);
        const Vec2 diamond[4] = { {0.0f, -13.0f}, {10.0f, 0.0f}, {0.0f, 13.0f}, {-10.0f, 0.0f} };
        neon_poly(r, diamond, 4, p, 3.0f, bomb);
        renderer_rect(r, p, 6.0f, 6.0f, bomb);
    }

    /* Blasts: a growing dome with a bright flash at the start, then the
     * ring fades out where it stopped. */
    for (int i = 0; i < BLAST_MAX; i++) {
        const Blast *b = &h->blasts[i];
        if (!b->alive) continue;
        float radius, fade;
        if (b->age < BLAST_GROW_TIME) {
            radius = blast_lethal_radius(b);
            fade   = 1.0f;
        } else {
            radius = b->radius;
            fade   = 1.0f - (b->age - BLAST_GROW_TIME) / BLAST_FADE_TIME;
        }
        Color ring = b->color;
        ring.a *= fade;
        draw_dome(r, b->pos, radius, 4.0f, ring);
        /* A second, thinner ring just inside for a "shock wave" look. */
        Color inner = ring;
        inner.a *= 0.5f;
        draw_dome(r, b->pos, radius * 0.7f, 2.0f, inner);
        if (b->age < 0.12f) {
            /* The first instant: a filled, white-hot half-disc (a "fan" of
             * triangles that all share the centre point) that fades fast. */
            Color flash = { 2.0f, 1.7f, 1.4f, 0.8f * (1.0f - b->age / 0.12f) };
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
