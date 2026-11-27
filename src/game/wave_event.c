/* =============================================================================
 * game/wave_event.c: the wave events' timelines, meteors and drawing
 * ============================================================================= */

#include "game/wave_event.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"

static const char *const KEYS[WEVENT_COUNT]   = { "none", "meteors", "emp", "flare" };
static const char *const TITLES[WEVENT_COUNT] = { "", "METEOR SHOWER", "EMP INCOMING", "SOLAR FLARE" };

static const Color METEOR_COLOR = { 1.0f, 0.6f, 0.3f, 1.0f };
static const Color FLARE_COLOR  = { 2.0f, 1.2f, 0.4f, 1.0f };


const char *wave_event_key(WaveEventType type)
{
    return (type >= 0 && type < WEVENT_COUNT) ? KEYS[type] : "?";
}

WaveEventType wave_event_from_key(const char *key)
{
    for (int t = 0; t < WEVENT_COUNT; t++) {
        if (SDL_strcasecmp(key, KEYS[t]) == 0) return (WaveEventType)t;
    }
    return WEVENT_COUNT;
}

const char *wave_event_title(WaveEventType type)
{
    return (type >= 0 && type < WEVENT_COUNT) ? TITLES[type] : "";
}

void wave_event_reset(WaveEvent *ev, WaveEventType type, float delay)
{
    memset(ev, 0, sizeof *ev);   /* every meteor dead, stage WAITING */
    ev->type  = type;
    ev->stage = (type == WEVENT_NONE) ? WEV_DONE : WEV_WAITING;
    ev->timer = delay;
}

bool wave_event_active(const WaveEvent *ev, WaveEventType type)
{
    return ev->type == type && ev->stage == WEV_ACTIVE;
}

int wave_event_meteor_count(const WaveEvent *ev)
{
    int n = 0;
    for (int i = 0; i < METEOR_MAX; i++) n += ev->meteors[i].alive ? 1 : 0;
    return n;
}

/* A new meteor just above the top of the screen, falling at an angle. */
static void spawn_meteor(WaveEvent *ev, float fall_speed, Rng *rng)
{
    for (int i = 0; i < METEOR_MAX; i++) {
        Meteor *m = &ev->meteors[i];
        if (m->alive) continue;
        bool big = rng_float01(rng) < 0.35f;
        float x  = rng_float_range(rng, 120.0f, (float)GAME_WIDTH - 120.0f);
        *m = (Meteor){
            .alive  = true,
            .pos    = vec2(x, -60.0f),
            /* Leaning towards the middle, so none leaves by the side. */
            .vel    = vec2((x < (float)GAME_WIDTH * 0.5f ? 1.0f : -1.0f) * rng_float_range(rng, 20.0f, 140.0f),
                           rng_float_range(rng, 250.0f, 360.0f) * fall_speed),
            .radius = (big ? 30.0f : 20.0f) * WORLD_SCALE,
            .hp     = big ? 2 : 1,
            .spin   = rng_float_range(rng, 0.0f, 6.28f),
        };
        m->prev_pos = m->pos;
        return;
    }
}

int wave_event_update(WaveEvent *ev, float dt, float fall_speed, float ground_y, Rng *rng)
{
    int entered = -1;
    ev->stage_time += dt;

    /* Meteors keep falling even after the shower ends, until they're gone. */
    for (int i = 0; i < METEOR_MAX; i++) {
        Meteor *m = &ev->meteors[i];
        if (!m->alive) continue;
        m->prev_pos = m->pos;
        m->pos  = vec2_add(m->pos, vec2_scale(m->vel, dt));
        m->spin += dt * 2.0f;
        if (m->pos.y > ground_y) m->alive = false;   /* fizzles at the ground (the World adds the sparks first) */
    }
    if (ev->type == WEVENT_FLARE && ev->stage == WEV_ACTIVE) {
        ev->prev_flare_y = ev->flare_y;
        ev->flare_y += (ground_y + FLARE_BAND) / FLARE_SWEEP_TIME * dt;
    }
    if (ev->type == WEVENT_METEORS && ev->stage == WEV_ACTIVE && ev->to_spawn > 0) {
        ev->spawn_timer -= dt;
        if (ev->spawn_timer <= 0.0f) {
            spawn_meteor(ev, fall_speed, rng);
            ev->to_spawn--;
            ev->spawn_timer = METEOR_SHOWER_TIME / (float)METEOR_COUNT * rng_float_range(rng, 0.5f, 1.5f);
            /* ...but never so long that the rest can't come before the
             * shower ends (M14 review: a run of long gaps lost up to 3 of
             * the 14 rocks). */
            /* (timer - dt: the shower's clock still ticks once more this tick.) */
            if (ev->to_spawn > 0) ev->spawn_timer = SDL_min(ev->spawn_timer, SDL_max(ev->timer - dt, 0.0f) / (float)ev->to_spawn);
        }
    }

    if (ev->stage == WEV_DONE) return -1;
    ev->timer -= dt;
    if (ev->timer > 0.0f) return -1;

    switch (ev->stage) {
    case WEV_WAITING:
        ev->stage = WEV_WARNING;
        ev->timer = WEVENT_WARNING_TIME;
        break;
    case WEV_WARNING:
        ev->stage = WEV_ACTIVE;
        if (ev->type == WEVENT_METEORS) {
            ev->timer       = METEOR_SHOWER_TIME;
            ev->to_spawn    = METEOR_COUNT;
            ev->spawn_timer = 0.0f;
        } else if (ev->type == WEVENT_EMP) {
            ev->timer = EMP_TIME;
        } else {
            ev->timer   = FLARE_SWEEP_TIME;
            ev->flare_y = ev->prev_flare_y = -FLARE_BAND;
        }
        break;
    case WEV_ACTIVE:
        ev->stage = WEV_DONE;
        break;
    case WEV_DONE:
        break;
    }
    ev->stage_time = 0.0f;
    entered = (int)ev->stage;
    return entered;
}

void wave_event_draw(const WaveEvent *ev, Renderer *r, const Art *art, float alpha, bool soft)
{
    const Texture *dot = art_dot(art);
    /* Meteors: a jagged rock outline, turning, with a short glowing tail. */
    for (int i = 0; i < METEOR_MAX; i++) {
        const Meteor *m = &ev->meteors[i];
        if (!m->alive) continue;
        Vec2 p = vec2_lerp(m->prev_pos, m->pos, alpha);
        Vec2 tail = vec2_sub(p, vec2_scale(m->vel, 0.12f));
        bool big = m->radius > 25.0f * WORLD_SCALE;
        const Texture *tex = art_get(art, big ? ART_METEOR_BIG : ART_METEOR_SMALL);
        if (tex != NULL) {
            /* M12: the generated rock, turning, with a glowing tail of soft
             * dots behind it (brighter near the rock). */
            for (int k = 1; k <= 6 && dot != NULL; k++) {
                float f = (float)k / 6.0f;
                Vec2  q = vec2_lerp(p, tail, f);
                float s = m->radius * 2.0f * (1.0f - 0.7f * f);
                renderer_sprite(r, dot, q, s, s, 0.0f, (Color){ 1.4f, 0.6f, 0.2f, 0.35f * (1.0f - f) });
            }
            float size = m->radius * 2.7f;
            renderer_sprite(r, tex, p, size, size, m->spin, (Color){ 1.3f, 1.3f, 1.3f, 1.0f });
            continue;
        }
        enum { N = 7 };
        static const float BUMPS[N] = { 1.0f, 0.8f, 1.05f, 0.85f, 1.0f, 0.75f, 0.95f };
        Vec2 pts[N];
        for (int k = 0; k < N; k++) {
            float a = m->spin + (float)k * 6.2832f / (float)N;
            pts[k] = vec2(m->radius * BUMPS[k] * SDL_cosf(a), m->radius * BUMPS[k] * SDL_sinf(a));
        }
        neon_poly(r, pts, N, p, 2.5f, METEOR_COLOR);
        neon_line(r, p, tail, 3.0f, color_with_alpha(METEOR_COLOR, 0.5f));
    }
    /* The flare: a wide band of light sweeping down. */
    if (ev->type == WEVENT_FLARE && ev->stage == WEV_ACTIVE) {
        float y = ev->prev_flare_y + (ev->flare_y - ev->prev_flare_y) * alpha;
        Color c = FLARE_COLOR;
        c.a = soft ? 0.18f : 0.35f;
        if (dot != NULL) {
            /* M12: a soft-edged band (the dot stretched across the screen,
             * in overlapping pieces so the ends stay soft too), a hot core
             * line, and heat shimmer: thin wavy lines rising off its front. */
            for (int k = 0; k < 5; k++) {
                float x = (float)GAME_WIDTH * ((float)k + 0.5f) / 5.0f;
                renderer_sprite(r, dot, vec2(x, y - FLARE_BAND * 0.4f), (float)GAME_WIDTH * 0.45f, FLARE_BAND * 2.2f, 0.0f, c);
            }
            for (int k = 0; k < 9; k++) {
                float x0 = 100.0f + (float)k * 215.0f, sway = 14.0f * SDL_sinf(ev->stage_time * 9.0f + (float)k * 1.7f);
                neon_line(r, vec2(x0 + sway, y - 30.0f), vec2(x0 - sway, y - 90.0f), 1.5f,
                          color_with_alpha(FLARE_COLOR, soft ? 0.12f : 0.25f));
            }
        } else {
            renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, y - FLARE_BAND * 0.5f), (float)GAME_WIDTH + 80.0f, FLARE_BAND, c);
        }
        neon_line(r, vec2(-40.0f, y), vec2((float)GAME_WIDTH + 40.0f, y), 4.0f, color_with_alpha(FLARE_COLOR, soft ? 0.5f : 0.9f));
    }
}
