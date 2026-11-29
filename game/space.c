/* =============================================================================
 * game/space.c: stars, warp, shooting stars, comets, planets, dust (see space.h)
 *
 * The stars, shooting stars, comets and dust are the engine's starfield
 * (render/starfield.h, which grew from this file); the planets, the moods
 * and the warp curve are this game's.
 * ============================================================================= */

#include "game/space.h"

#include "core/config.h"
#include "core/hash.h"     /* hash_mix_u32, hash_mix01: 0, 1, 2... in, well-scrambled numbers out */
#include "core/tuning.h"   /* tune.*: the tuned numbers */
#include "render/starfield.h"   /* the stars, shooting stars, comets and dust */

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
    float k = ease_share(tune.space_speed_ease, dt);
    s->speed += (target - s->speed) * k;
    s->travel += s->speed * tune.space_base_speed * dt;
    float want_sway = ship_x - (float)GAME_WIDTH * 0.5f;
    s->sway += (want_sway - s->sway) * ease_share(tune.space_sway_ease, dt);
    s->time += dt;
    s->mood  = mood;
}

float space_warp_curve(float t)
{
    /* Up over 0.5 s, hold, down by 1.6 s (the intro is 1.8 s): a smooth hump. */
    const float peak = tune.space_warp_peak;
    if (t <= 0.0f || t >= tune.space_warp_end) return 1.0f;
    float u = t < tune.space_warp_rise ? t / tune.space_warp_rise : (t < tune.space_warp_hold_end ? 1.0f : 1.0f - (t - tune.space_warp_hold_end) / tune.space_warp_fall);
    u = smoothstepf(u);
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

/* Planet k of the endless sequence: which image, how big, where across. */
static void planet_params(int k, ArtId *id, float *size, float *x)
{
    Uint32 h = hash_mix_u32((Uint32)k * 2246822519u + 3u);
    *id   = (ArtId)(ART_PLANET_GAS + (int)((Uint32)k * 3u % (Uint32)ART_PLANET_COUNT));   /* every planet before a repeat */
    *size = 280.0f + hash_mix01(h) * 360.0f;
    if (*id == ART_PLANET_MOON) *size *= 0.6f;                  /* moons are smaller */
    /* Off to one side, never dead centre; sides alternate, so a planet
     * arriving while the last one is still leaving never overlaps it. */
    *x    = (k % 2 == 0) ? 120.0f + hash_mix01(h ^ 2u) * 420.0f
                         : (float)GAME_WIDTH - 120.0f - hash_mix01(h ^ 2u) * 420.0f;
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

/* The sky's look (render/starfield.h): the engine's default, which is this
 * game's, with the tuned numbers from data/tuning.cfg. */
static void space_style(StarfieldStyle *st)
{
    starfield_style_default(st, vec2((float)GAME_WIDTH, (float)GAME_HEIGHT));
    st->margin       = tune.space_star_margin;
    st->twinkle_base = tune.space_twinkle_base;
    st->twinkle_amp  = tune.space_twinkle_amp;
    st->shoot_slot   = tune.space_shooting_star_slot;
    st->shoot_life   = tune.space_shooting_star_life;
    st->comet_slot   = tune.space_comet_slot;
    st->comet_life   = tune.space_comet_life;
    st->comet_chance = tune.space_comet_skip;
}

void space_draw(const SpaceView *s, Renderer *r, const Art *art, float alpha)
{
    float travel = s->prev_travel + (s->travel - s->prev_travel) * alpha;
    float sway   = s->prev_sway + (s->sway - s->prev_sway) * alpha;
    const Texture *dot = art_dot(art);
    StarfieldStyle style;
    space_style(&style);
    /* A boss fight gives the stars a red cast. */
    const StarfieldView view = {
        .travel = travel, .sway = sway, .speed = s->speed, .time = s->time,
        .tint = (s->mood == SPACE_BOSS) ? (Color){ 1.0f, 0.75f, 0.7f, 1.0f } : (Color){ 1.0f, 1.0f, 1.0f, 1.0f },
    };
    starfield_draw_stars(r, &style, &view, dot);
    starfield_draw_shooting_stars(r, &style, &view);
    starfield_draw_comets(r, &style, &view, dot);
    draw_planet(s, r, art, travel);
    starfield_draw_dust(r, &style, &view, dot);
}
