/* =============================================================================
 * game/space.c: stars, warp, shooting stars, comets, planets, dust (see space.h)
 * ============================================================================= */

#include "game/space.h"

#include "core/config.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

/* A tiny integer hash (the same as world_draw.c's): 0, 1, 2... in,
 * well-scrambled numbers out. Unsigned overflow wraps, which C allows. */
static Uint32 hash_u32(Uint32 x)
{
    x ^= x >> 16;  x *= 0x7feb352dU;
    x ^= x >> 15;  x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

/* A hash turned into 0..1. */
static float hash01(Uint32 x)
{
    return (float)(hash_u32(x) & 0xFFFFFFu) / (float)0x1000000;
}

/* The star layers, far to near. */
typedef struct StarLayer {
    int   count;
    float speed;        /* x the travel (near = 1) */
    float size_min, size_max;   /* dot diameter, game units */
    float bright;       /* peak alpha */
    float parallax;     /* how far it shifts against the ship's sway */
} StarLayer;

static const StarLayer LAYERS[3] = {
    { 300, 0.22f, 2.4f, 3.6f, 0.55f, 0.010f },
    { 140, 0.50f, 3.2f, 5.0f, 0.75f, 0.022f },
    {  54, 1.00f, 4.4f, 7.4f, 1.00f, 0.045f },
};

#define DUST_COUNT     36

void space_init(SpaceView *s)
{
    *s = (SpaceView){ .speed = 1.0f, .mood = SPACE_PLAY, .sector = -1, .prev_sector = -1 };
}

void space_update(SpaceView *s, float dt, float target, float ship_x, SpaceMood mood)
{
    s->prev_travel = s->travel;
    s->prev_sway   = s->sway;
    /* Ease towards the target speed: fast enough to feel like a jump, slow
     * enough not to snap ("exponential smoothing", as the drones use). */
    float k = 1.0f - SDL_expf(-tune.space_speed_ease * dt);
    s->speed += (target - s->speed) * k;
    s->travel += s->speed * tune.space_base_speed * dt;
    float want_sway = ship_x - (float)GAME_WIDTH * 0.5f;
    s->sway += (want_sway - s->sway) * (1.0f - SDL_expf(-tune.space_sway_ease * dt));
    s->time += dt;
    s->mood  = mood;
}

float space_warp_curve(float t)
{
    /* Up over 0.5 s, hold, down by 1.6 s (the intro is 1.8 s): a smooth hump. */
    const float peak = tune.space_warp_peak;
    if (t <= 0.0f || t >= tune.space_warp_end) return 1.0f;
    float u = t < tune.space_warp_rise ? t / tune.space_warp_rise : (t < tune.space_warp_hold_end ? 1.0f : 1.0f - (t - tune.space_warp_hold_end) / tune.space_warp_fall);
    u = u * u * (3.0f - 2.0f * u);   /* smoothstep */
    return 1.0f + (peak - 1.0f) * u;
}

SpaceView space_menu_view(float seconds)
{
    SpaceView s;
    space_init(&s);
    s.speed = tune.space_menu_speed;
    s.travel = s.prev_travel = seconds * tune.space_base_speed * tune.space_menu_speed;
    s.time = seconds;
    s.mood = SPACE_CALM;
    /* The menus have no waves: a new planet every MENU_PLANET_PERIOD. */
    float p = s.travel * tune.space_planet_speed;
    int   k = (int)(p / tune.space_menu_planet_period);
    s.sector = k;
    s.sector_start = (float)k * tune.space_menu_planet_period;
    s.prev_sector = k - 1;   /* -1 for the first: none */
    s.prev_sector_start = (float)(k - 1) * tune.space_menu_planet_period;
    return s;
}

/* A star colour: mostly blue-white, some warm, a few reddish (like real
 * stars, by temperature). */
static Color star_colour(Uint32 h)
{
    float pick = hash01(h ^ 0x5bd1e995u);
    if (pick < 0.70f) return (Color){ 0.80f, 0.86f, 1.00f, 1.0f };
    if (pick < 0.90f) return (Color){ 1.00f, 0.92f, 0.75f, 1.0f };
    return (Color){ 1.00f, 0.70f, 0.62f, 1.0f };
}

/* A wrapped coordinate: 'v' folded into 0..range. */
static float wrapf(float v, float range)
{
    float r = SDL_fmodf(v, range);
    return r < 0.0f ? r + range : r;
}

static void draw_stars(const SpaceView *s, Renderer *r, const Texture *dot, float travel, float sway)
{
    const float W = (float)GAME_WIDTH, H = (float)GAME_HEIGHT, margin = tune.space_star_margin;
    /* Warp streaks: the faster we go, the longer each star is drawn. */
    float streak = SDL_max(s->speed - 2.0f, 0.0f);
    Color tint_mood = (s->mood == SPACE_BOSS) ? (Color){ 1.0f, 0.75f, 0.7f, 1.0f } : (Color){ 1.0f, 1.0f, 1.0f, 1.0f };
    for (int l = 0; l < 3; l++) {
        const StarLayer *L = &LAYERS[l];
        for (int i = 0; i < L->count; i++) {
            Uint32 h = hash_u32((Uint32)(l * 1000 + i) + 7u);
            float x = wrapf(hash01(h) * W - sway * L->parallax, W);
            float y = wrapf(hash01(h ^ 0x9e3779b9u) * (H + margin) + travel * L->speed, H + margin) - margin * 0.5f;
            float size = L->size_min + (L->size_max - L->size_min) * hash01(h ^ 0x85ebca6bu);
            float twinkle = tune.space_twinkle_base + tune.space_twinkle_amp * SDL_sinf(s->time * (1.0f + 2.0f * hash01(h ^ 0xc2b2ae35u)) + hash01(h) * 6.28f);
            Color c = star_colour(h);
            c.r *= tint_mood.r; c.g *= tint_mood.g; c.b *= tint_mood.b;
            c.a = L->bright * twinkle;
            if (dot == NULL) {
                renderer_rect(r, vec2(x, y), size * 0.5f, size * 0.5f, c);
                continue;
            }
            float len = size + streak * L->speed * 9.0f;           /* stretched along the flight */
            c.a *= size / SDL_min(len, size * 6.0f) * 0.6f + 0.4f;  /* a long streak is fainter */
            renderer_sprite(r, dot, vec2(x, y), size, len, 0.0f, c);
        }
    }
}

/* Shooting stars: time is cut into 6-second slots; in about half of them
 * one streaks across the upper sky for 0.7 s. All from hashes of the slot. */
static void draw_shooting_stars(const SpaceView *s, Renderer *r)
{
    const float slot_len = tune.space_shooting_star_slot, life = tune.space_shooting_star_life;
    int slot = (int)(s->time / slot_len);
    for (int k = slot - 1; k <= slot; k++) {
        if (k < 0) continue;
        Uint32 h = hash_u32((Uint32)k * 2654435761u + 99u);
        if (hash01(h) > 0.5f) continue;
        float start = (float)k * slot_len + hash01(h ^ 1u) * (slot_len - life);
        float t = (s->time - start) / life;
        if (t < 0.0f || t > 1.0f) continue;
        Vec2  from = vec2(200.0f + hash01(h ^ 2u) * 1500.0f, 60.0f + hash01(h ^ 3u) * 380.0f);
        float dir  = (hash01(h ^ 4u) < 0.5f ? -1.0f : 1.0f);
        Vec2  vel  = vec2(dir * 900.0f, 380.0f);
        Vec2  head = vec2_add(from, vec2_scale(vel, t * life));
        float fade = SDL_sinf(t * SDL_PI_F);   /* in and out */
        for (int seg = 0; seg < 8; seg++) {    /* a tail of fading segments */
            float a0 = (float)seg / 8.0f, a1 = (float)(seg + 1) / 8.0f;
            Vec2 p0 = vec2_sub(head, vec2_scale(vel, a0 * 0.12f)), p1 = vec2_sub(head, vec2_scale(vel, a1 * 0.12f));
            renderer_line(r, p0, p1, 2.0f - 1.5f * a0, (Color){ 0.9f, 0.95f, 1.0f, 0.7f * fade * (1.0f - a0) });
        }
    }
}

/* Comets: 90-second slots; in about half, one drifts across the sky over
 * 30 s with a glowing head and a long soft tail. */
static void draw_comets(const SpaceView *s, Renderer *r, const Texture *dot)
{
    if (dot == NULL) return;
    const float slot_len = tune.space_comet_slot, life = tune.space_comet_life;
    int slot = (int)(s->time / slot_len);
    for (int k = slot - 1; k <= slot; k++) {
        if (k < 0) continue;
        Uint32 h = hash_u32((Uint32)k * 40503u + 7777u);
        if (hash01(h) > tune.space_comet_skip) continue;
        float start = (float)k * slot_len + 5.0f + hash01(h ^ 1u) * (slot_len - life - 10.0f);
        float t = (s->time - start) / life;
        if (t < 0.0f || t > 1.0f) continue;
        bool  ltr  = hash01(h ^ 2u) < 0.5f;
        Vec2  from = vec2(ltr ? -120.0f : (float)GAME_WIDTH + 120.0f, 80.0f + hash01(h ^ 3u) * 300.0f);
        Vec2  to   = vec2(ltr ? (float)GAME_WIDTH + 120.0f : -120.0f, 200.0f + hash01(h ^ 4u) * 400.0f);
        Vec2  head = vec2_lerp(from, to, t);
        Vec2  back = vec2_scale(vec2_sub(from, to), 1.0f / vec2_length(vec2_sub(from, to)));   /* the tail points back */
        Color tint = { 0.7f, 0.9f, 1.0f, 1.0f };
        for (int i = 24; i >= 1; i--) {      /* the tail: dots shrinking and fading away from the head */
            float f = (float)i / 24.0f;
            Vec2  p = vec2_add(head, vec2_scale(back, f * 260.0f));
            Color c = tint; c.a = 0.18f * (1.0f - f);
            float sz = 26.0f * (1.0f - f * 0.6f);
            renderer_sprite(r, dot, p, sz, sz, 0.0f, c);
        }
        renderer_sprite(r, dot, head, 30.0f, 30.0f, 0.0f, (Color){ 0.6f, 0.85f, 1.0f, 0.45f });   /* coma */
        renderer_sprite(r, dot, head, 8.0f, 8.0f, 0.0f, (Color){ 1.6f, 1.7f, 1.8f, 0.9f });       /* nucleus */
    }
}

/* Planet k of the endless sequence: which image, how big, where across. */
static void planet_params(int k, ArtId *id, float *size, float *x)
{
    Uint32 h = hash_u32((Uint32)k * 2246822519u + 3u);
    *id   = (ArtId)(ART_PLANET_GAS + (int)((Uint32)k * 3u % (Uint32)ART_PLANET_COUNT));   /* every planet before a repeat */
    *size = 280.0f + hash01(h) * 360.0f;
    if (*id == ART_PLANET_MOON) *size *= 0.6f;                  /* moons are smaller */
    /* Off to one side, never dead centre; sides alternate, so a planet
     * arriving while the last one is still leaving never overlaps it. */
    *x    = (k % 2 == 0) ? 120.0f + hash01(h ^ 2u) * 420.0f
                         : (float)GAME_WIDTH - 120.0f - hash01(h ^ 2u) * 420.0f;
}

/* Where a planet is (y): it enters just above the screen when its sector
 * starts (planet-layer distance 'start') and drifts down from there. */
static float planet_y(float p, float start, float size)
{
    return (p - start) - size * 0.5f;
}

void space_set_sector(SpaceView *s, int sector)
{
    if (sector == s->sector) return;
    /* The old planet carries on drifting off the bottom; the new one
     * enters at the top from here. */
    s->prev_sector       = s->sector;
    s->prev_sector_start = s->sector_start;
    s->sector            = sector;
    s->sector_start      = s->travel * tune.space_planet_speed;
}

int space_planets_wanted(const SpaceView *s, ArtId out[3])
{
    float size, x;
    int n = 0;
    if (s->prev_sector >= 0) planet_params(s->prev_sector, &out[n++], &size, &x);   /* may still be leaving */
    if (s->sector >= 0) {
        planet_params(s->sector, &out[n++], &size, &x);
        planet_params(s->sector + 1, &out[n++], &size, &x);   /* the next one, streamed in ahead */
    }
    return n;
}

static void draw_planet(const SpaceView *s, Renderer *r, const Art *art, float travel)
{
    if (art == NULL) return;
    float p = travel * tune.space_planet_speed;
    const int   sectors[2] = { s->prev_sector, s->sector };
    const float starts[2]  = { s->prev_sector_start, s->sector_start };
    for (int i = 0; i < 2; i++) {
        int j = sectors[i];
        if (j < 0) continue;
        ArtId id; float size, x;
        planet_params(j, &id, &size, &x);
        float y = planet_y(p, starts[i], size);
        if (y < -size || y > (float)GAME_HEIGHT + size) continue;
        const Texture *tex = art_get(art, id);
        if (tex == NULL) continue;
        float a = art_fade_in(art, id);
        float x_shift = -s->sway * tune.space_planet_parallax;                 /* the farthest thing: barely any parallax */
        float dim = (s->mood == SPACE_BOSS) ? tune.space_planet_dim_boss : tune.space_planet_dim;   /* a backdrop, never brighter than the action */
        renderer_sprite(r, tex, vec2(x + x_shift, y), size, size, 0.0f, (Color){ dim, dim, dim * 1.05f, a });
    }
}

static void draw_dust(const SpaceView *s, Renderer *r, const Texture *dot, float travel, float sway)
{
    if (dot == NULL) return;
    const float W = (float)GAME_WIDTH, H = (float)GAME_HEIGHT;
    float streak = SDL_max(s->speed - 1.5f, 0.0f);
    for (int i = 0; i < DUST_COUNT; i++) {
        Uint32 h = hash_u32((Uint32)i + 50000u);
        float x = wrapf(hash01(h) * W - sway * 0.09f, W);
        float y = wrapf(hash01(h ^ 7u) * H + travel * 2.4f, H + 40.0f) - 20.0f;
        float len = 2.0f + streak * 18.0f;
        renderer_sprite(r, dot, vec2(x, y), 2.0f, len, 0.0f, (Color){ 0.7f, 0.75f, 0.9f, 0.18f });
    }
}

void space_draw(const SpaceView *s, Renderer *r, const Art *art, float alpha)
{
    float travel = s->prev_travel + (s->travel - s->prev_travel) * alpha;
    float sway   = s->prev_sway + (s->sway - s->prev_sway) * alpha;
    const Texture *dot = art_dot(art);
    draw_stars(s, r, dot, travel, sway);
    draw_shooting_stars(s, r);
    draw_comets(s, r, dot);
    draw_planet(s, r, art, travel);
    draw_dust(s, r, dot, travel, sway);
}
