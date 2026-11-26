/* =============================================================================
 * game/particle.c: particle pool, simulation, drawing and effect recipes
 * ============================================================================= */

#include "game/particle.h"

#include <string.h>   /* memset */
#include "core/config.h"
#include "render/neon.h"

/* ---------------------------------------------------------------------------
 * Pool
 * --------------------------------------------------------------------------- */

void particles_clear(ParticleSystem *ps)
{
    memset(ps->items, 0, sizeof ps->items);   /* sizeof an ARRAY member = the whole array */
    ps->cursor      = 0;
    ps->alive_count = 0;
}

void particles_init(ParticleSystem *ps, Uint64 seed)
{
    particles_clear(ps);
    /* A different 'stream' (2) from the gameplay RNG, so even with the same
     * seed the two sequences are unrelated. */
    rng_seed(&ps->rng, seed, 2);
}

Particle *particle_spawn(ParticleSystem *ps, ParticleKind kind, Vec2 pos)
{
    /* Search for a dead slot, starting where the last search stopped. The
     * cursor makes this fast: right after a slot is used, the next one is
     * usually free, so we rarely scan far. '% PARTICLE_MAX' wraps the index
     * back to 0 at the end of the array (a "ring buffer" walk). */
    for (int n = 0; n < PARTICLE_MAX; n++) {
        int i = (ps->cursor + n) % PARTICLE_MAX;
        Particle *p = &ps->items[i];
        if (p->alive) continue;

        ps->cursor = (i + 1) % PARTICLE_MAX;
        memset(p, 0, sizeof *p);   /* no leftovers from the slot's previous particle */
        p->kind     = kind;
        p->pos      = pos;
        p->prev_pos = pos;
        p->life     = 0.5f;
        p->size     = 3.0f;
        p->color    = (Color){ 1.0f, 1.0f, 1.0f, 1.0f };
        p->alive    = true;
        ps->alive_count++;
        return p;
    }
    return NULL;   /* pool full */
}

int particles_alive(const ParticleSystem *ps)
{
    return ps->alive_count;
}

/* ---------------------------------------------------------------------------
 * Simulation
 * --------------------------------------------------------------------------- */

void particles_update(ParticleSystem *ps, float dt)
{
    for (int i = 0; i < PARTICLE_MAX; i++) {
        Particle *p = &ps->items[i];
        if (!p->alive) continue;

        p->age += dt;
        if (p->age >= p->life) {
            p->alive = false;
            ps->alive_count--;
            continue;
        }

        p->prev_pos = p->pos;
        /* Drag: lose a fraction of speed each tick. (1 - drag * dt) is a
         * cheap approximation of exponential slow-down; clamping at 0 stops
         * a big drag from flipping the velocity backwards. */
        float keep = clampf(1.0f - p->drag * dt, 0.0f, 1.0f);
        p->vel    = vec2_scale(p->vel, keep);
        p->vel.y += p->gravity * dt;
        p->pos    = vec2_add(p->pos, vec2_scale(p->vel, dt));
        p->angle += p->spin * dt;
    }
}

/* ---------------------------------------------------------------------------
 * Drawing
 * --------------------------------------------------------------------------- */

void particles_draw(const ParticleSystem *ps, Renderer *r, float alpha)
{
    for (int i = 0; i < PARTICLE_MAX; i++) {
        const Particle *p = &ps->items[i];
        if (!p->alive) continue;

        Vec2  pos  = vec2_lerp(p->prev_pos, p->pos, alpha);
        /* Sizes (and ring radii) at WORLD_SCALE; where it flies is unchanged. */
        renderer_set_scale(r, pos, WORLD_SCALE);
        float t    = clampf(p->age / p->life, 0.0f, 1.0f);   /* 0 = just born, 1 = dead */
        float fade = 1.0f - t;
        /* Fade out AND cool down: the colour loses brightness as well as
         * opacity, like a hot spark turning dull before it vanishes. */
        Color c = color_scale(p->color, 0.35f + 0.65f * fade);
        c.a *= fade;

        switch (p->kind) {
        case PARTICLE_SPARK: {
            /* The tail points back along the velocity, 30 ms worth of travel,
             * so the streak shrinks as drag slows the spark down. */
            Vec2 tail = vec2_sub(pos, vec2_scale(p->vel, 0.03f));
            renderer_line(r, tail, pos, p->size, c);
            break;
        }
        case PARTICLE_DOT: {
            float s = p->size * (1.0f - 0.6f * t);
            renderer_rect(r, pos, s, s, c);
            break;
        }
        case PARTICLE_SHARD: {
            Vec2 half = vec2(SDL_cosf(p->angle) * p->length * 0.5f, SDL_sinf(p->angle) * p->length * 0.5f);
            renderer_line(r, vec2_sub(pos, half), vec2_add(pos, half), p->size, c);
            break;
        }
        case PARTICLE_FLASH: {
            /* A round glow that swells a little as it fades. It used to be a
             * square DOT, which showed as a hard white box, worst during the
             * hit-stop freeze when it stayed full size for 8 ticks. */
            float radius = p->size * 0.5f * (1.0f + 0.5f * t);
            if (r->style.reduce_flashing) {
                /* Accessibility: a dimmer, smaller glow instead of a
                 * white-hot burst (the sparks and rings still show the hit). */
                radius *= 0.7f;
                c = color_scale(c, 0.3f);
            }
            renderer_glow(r, pos, radius, c);
            break;
        }
        case PARTICLE_RING: {
            enum { SIDES = 20 };
            Vec2 pts[SIDES];   /* a small array on the stack, gone when this block ends */
            /* "Ease out": 1 - (1-t)^2 grows fast first, then slows, like a
             * real shock wave losing energy. */
            float ease   = 1.0f - fade * fade;
            float radius = lerpf(p->radius_start, p->radius_end, ease);
            for (int k = 0; k < SIDES; k++) {
                float a = (float)k * (SDL_PI_F * 2.0f / (float)SIDES);
                pts[k] = vec2(SDL_cosf(a) * radius, SDL_sinf(a) * radius);
            }
            /* neon_poly brightens again, so undo part of that for rings. */
            neon_poly(r, pts, SIDES, pos, p->size * (0.4f + 0.6f * fade), color_scale(c, 0.6f));
            break;
        }
        }
        renderer_reset_scale(r);
    }
}

/* ---------------------------------------------------------------------------
 * Effect recipes
 * --------------------------------------------------------------------------- */

/* A random unit-length direction. */
static Vec2 random_dir(Rng *rng)
{
    float a = rng_float_range(rng, 0.0f, SDL_PI_F * 2.0f);
    return vec2(SDL_cosf(a), SDL_sinf(a));
}

/* Blends a colour part-way towards white (amount 0..1). */
static Color whiten(Color c, float amount)
{
    c.r = lerpf(c.r, 1.0f, amount);
    c.g = lerpf(c.g, 1.0f, amount);
    c.b = lerpf(c.b, 1.0f, amount);
    return c;
}

/* The building blocks the explosions are made of. Each checks for NULL:
 * a full pool simply means this particle is skipped. */

static void spawn_flash(ParticleSystem *ps, Vec2 pos, Color color, float size, float life)
{
    Particle *p = particle_spawn(ps, PARTICLE_FLASH, pos);
    if (p == NULL) return;
    p->color = color_scale(whiten(color, 0.6f), 3.0f);
    p->size  = size;
    p->life  = life;
}

static void spawn_ring(ParticleSystem *ps, Vec2 pos, Color color, float r0, float r1, float life)
{
    Particle *p = particle_spawn(ps, PARTICLE_RING, pos);
    if (p == NULL) return;
    p->color        = color_scale(color, 1.5f);
    p->radius_start = r0;
    p->radius_end   = r1;
    p->size         = 3.0f;
    p->life         = life;
}

static void spawn_sparks(ParticleSystem *ps, Vec2 pos, Color color, int count,
                         float speed_min, float speed_max, float life_min, float life_max)
{
    for (int i = 0; i < count; i++) {
        Particle *p = particle_spawn(ps, PARTICLE_SPARK, pos);
        if (p == NULL) return;
        float speed = rng_float_range(&ps->rng, speed_min, speed_max);
        p->vel     = vec2_scale(random_dir(&ps->rng), speed);
        /* Every other spark is whiter: a mix of tints looks more alive. */
        p->color   = color_scale(whiten(color, (i % 2) ? 0.5f : 0.0f), 2.5f);
        p->size    = rng_float_range(&ps->rng, 2.0f, 3.5f);
        p->life    = rng_float_range(&ps->rng, life_min, life_max);
        p->drag    = 3.0f;
        p->gravity = 150.0f;
    }
}

static void spawn_shards(ParticleSystem *ps, Vec2 pos, Color color, int count,
                         float speed_max, float len_min, float len_max, float life_max)
{
    for (int i = 0; i < count; i++) {
        Particle *p = particle_spawn(ps, PARTICLE_SHARD, pos);
        if (p == NULL) return;
        p->vel     = vec2_scale(random_dir(&ps->rng), rng_float_range(&ps->rng, 60.0f, speed_max));
        p->color   = color_scale(color, 2.0f);
        p->size    = 3.0f;
        p->length  = rng_float_range(&ps->rng, len_min, len_max);
        p->angle   = rng_float_range(&ps->rng, 0.0f, SDL_PI_F * 2.0f);
        p->spin    = rng_float_range(&ps->rng, -12.0f, 12.0f);
        p->life    = rng_float_range(&ps->rng, life_max * 0.6f, life_max);
        p->drag    = 1.5f;
        p->gravity = 220.0f;
    }
}

void particles_explosion(ParticleSystem *ps, Vec2 pos, Color color)
{
    spawn_flash(ps, pos, color, 44.0f, 0.08f);
    spawn_ring(ps, pos, color, 12.0f, 80.0f, 0.35f);
    spawn_sparks(ps, pos, color, 22, 200.0f, 750.0f, 0.25f, 0.65f);
    spawn_shards(ps, pos, color, 6, 260.0f, 10.0f, 20.0f, 0.9f);
}

void particles_player_explosion(ParticleSystem *ps, Vec2 pos)
{
    const Color cyan    = { 0.1f, 0.95f, 1.0f, 1.0f };
    const Color magenta = { 1.0f, 0.2f, 0.8f, 1.0f };
    spawn_flash(ps, pos, cyan, 120.0f, 0.15f);
    spawn_ring(ps, pos, cyan, 20.0f, 260.0f, 0.7f);
    spawn_ring(ps, pos, magenta, 10.0f, 160.0f, 0.5f);
    spawn_sparks(ps, pos, cyan, 70, 250.0f, 1100.0f, 0.5f, 1.3f);
    spawn_sparks(ps, pos, magenta, 25, 150.0f, 600.0f, 0.4f, 1.0f);
    spawn_shards(ps, pos, cyan, 16, 420.0f, 16.0f, 36.0f, 1.5f);
}

void particles_muzzle_flash(ParticleSystem *ps, Vec2 pos, Color color)
{
    spawn_flash(ps, pos, color, 18.0f, 0.06f);
    for (int i = 0; i < 6; i++) {
        Particle *p = particle_spawn(ps, PARTICLE_SPARK, pos);
        if (p == NULL) return;
        /* A narrow upward cone: mostly -y, a little sideways. */
        float side  = rng_float_range(&ps->rng, -0.45f, 0.45f);
        float speed = rng_float_range(&ps->rng, 300.0f, 700.0f);
        p->vel   = vec2_scale(vec2(side, -1.0f), speed);
        p->color = color_scale(color, 2.0f);
        p->size  = 2.0f;
        p->life  = rng_float_range(&ps->rng, 0.06f, 0.14f);
        p->drag  = 6.0f;
    }
}

void particles_sparks(ParticleSystem *ps, Vec2 pos, Color color, int count, float dir_y)
{
    for (int i = 0; i < count; i++) {
        Particle *p = particle_spawn(ps, PARTICLE_SPARK, pos);
        if (p == NULL) return;
        Vec2 d = random_dir(&ps->rng);
        if (dir_y != 0.0f) {
            /* Force the vertical part to point the requested way. */
            d.y = SDL_fabsf(d.y) * dir_y;
        }
        p->vel     = vec2_scale(d, rng_float_range(&ps->rng, 150.0f, 500.0f));
        p->color   = color_scale(whiten(color, 0.3f), 2.2f);
        p->size    = 2.0f;
        p->life    = rng_float_range(&ps->rng, 0.15f, 0.4f);
        p->drag    = 4.0f;
        p->gravity = 400.0f;
    }
}

void particles_trail(ParticleSystem *ps, Vec2 pos, Vec2 vel, Color color, float life)
{
    /* A motionless SHARD (a line segment) lying along the bullet's path:
     * centred half a tick's travel behind the bullet, one tick's travel long. */
    float speed = vec2_length(vel);
    if (speed < 1.0f) return;
    Vec2 step = vec2_scale(vel, GAME_TICK_DT);
    Particle *p = particle_spawn(ps, PARTICLE_SHARD, vec2_sub(pos, vec2_scale(step, 0.5f)));
    if (p == NULL) return;
    p->angle  = SDL_atan2f(vel.y, vel.x);   /* direction of travel, in radians */
    p->length = speed * GAME_TICK_DT;
    p->color  = color;
    p->size   = 2.5f;
    p->life   = life;
}
