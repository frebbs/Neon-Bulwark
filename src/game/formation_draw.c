/* =============================================================================
 * game/formation_draw.c: drawing the enemies
 *
 * The vector shape of every enemy type, the sprite version with its
 * under-glow and banking, shields, health bars and the Teleporter's
 * ghost ring, and the small icons other screens use. Split out of
 * formation.c in M14.
 *
 * M16 (the tuning file): the corner points and sizes of each enemy's outline are drawing coordinates in design units. These numbers are ART, not tuning, so they
 * stay here rather than in data/tuning.cfg (shapes and
 * synth sounds are designed, not balanced).
 * ============================================================================= */

#include "game/formation.h"
#include <string.h>
#include "render/neon.h"
#include "game/formation_internal.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

static const Color SHIELD_COLOR = { 0.3f, 0.9f, 1.0f, 1.0f };
/* On-screen width of each enemy sprite in logical units (the hitbox is
 * ENEMY_HIT_W x ENEMY_HIT_H and doesn't change). The height follows from
 * the image's proportions. */
static const float ENEMY_SPRITE_WIDTH[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]   = 88.0f,
    [ENEMY_HEX]   = 74.0f,
    [ENEMY_SHARD] = 78.0f,
    [ENEMY_DIVER]     = 64.0f,
    [ENEMY_SHIELDED]  = 50.0f,   /* the body; the ring (60 wide) goes round it */
    [ENEMY_SPLITTER]  = 64.0f,
    [ENEMY_SPLITLING] = 22.0f,   /* a tall diamond: about 39 high */
    [ENEMY_GUNNER]    = 44.0f,   /* the long cannon makes it about 67 high */
    [ENEMY_DRONE]      = 44.0f,  /* M11 art round */
    [ENEMY_ESCORT]     = 62.0f,  /* about 67 high */
    [ENEMY_TELEPORTER] = 58.0f,  /* round */
    [ENEMY_KAMIKAZE]   = 34.0f,  /* tall and thin: about 60 high */
    [ENEMY_ELITE]      = 100.0f, /* about 96 high; its hit box is 102 x 75 */
};
/* Sprites are multiplied by this (HDR) so their bright lines bloom like
 * the vector outlines do. */
#define ENEMY_SPRITE_GLOW 1.3f

/* ---------------------------------------------------------------------------
 * Drawing: each enemy type is a neon outline built from a few points.
 * --------------------------------------------------------------------------- */

static void draw_ray(Renderer *r, Vec2 p, float t, Color c)
{
    /* 'static const' inside a function: ONE shared read-only copy, created
     * once (not rebuilt every call). */
    static const Vec2 SHAPE[] = {
        { -30.0f, -4.0f }, { -12.0f, -14.0f }, { 0.0f, -6.0f }, { 12.0f, -14.0f },
        {  30.0f, -4.0f }, {  16.0f,  12.0f }, { 0.0f,  4.0f }, { -16.0f, 12.0f },
    };
    /* sizeof SHAPE / sizeof SHAPE[0] = total bytes / bytes per element =
     * number of elements. This only works on a real ARRAY, not on a pointer. */
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };

    /* Copy the shape into a local array we're allowed to modify, then flap
     * the wing tips up and down. */
    Vec2 pts[N];
    memcpy(pts, SHAPE, sizeof pts);
    float flap = 6.0f * SDL_sinf(t * 6.0f);
    pts[0].y += flap;
    pts[4].y += flap;

    neon_poly(r, pts, N, p, 3.0f, c);
    renderer_rect(r, vec2(p.x, p.y + 1.0f), 6.0f, 6.0f, c);   /* eye */
}

static void draw_hex(Renderer *r, Vec2 p, float t, Color c)
{
    static const Vec2 SHAPE[] = {
        { 24.0f, 0.0f }, { 12.0f, 20.0f }, { -12.0f, 20.0f },
        { -24.0f, 0.0f }, { -12.0f, -20.0f }, { 12.0f, -20.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    neon_poly(r, SHAPE, N, p, 3.0f, c);   /* the array name is passed as a pointer */

    /* Antennae that wiggle slightly. */
    float wiggle = 3.0f * SDL_sinf(t * 4.0f);
    neon_line(r, vec2(p.x - 8.0f, p.y - 20.0f), vec2(p.x - 15.0f + wiggle, p.y - 32.0f), 2.5f, c);
    neon_line(r, vec2(p.x + 8.0f, p.y - 20.0f), vec2(p.x + 15.0f + wiggle, p.y - 32.0f), 2.5f, c);

    /* Pulsing core. */
    float pulse = 8.0f + 3.0f * SDL_sinf(t * 5.0f);
    renderer_rect(r, p, pulse, pulse, c);
}

static void draw_shard(Renderer *r, Vec2 p, float t, Color c)
{
    static const Vec2 OUTER[] = { { 0.0f, -26.0f }, { 22.0f, 0.0f }, { 0.0f, 26.0f }, { -22.0f, 0.0f } };
    static const Vec2 INNER[] = { { 0.0f, -10.0f }, { 8.0f, 0.0f }, { 0.0f, 10.0f }, { -8.0f, 0.0f } };
    neon_poly(r, OUTER, 4, p, 3.0f, c);
    neon_poly(r, INNER, 4, p, 2.0f, c);

    float spike = 8.0f * SDL_sinf(t * 3.0f);
    neon_line(r, vec2(p.x + 22.0f, p.y), vec2(p.x + 36.0f, p.y - 8.0f + spike), 2.5f, c);
    neon_line(r, vec2(p.x - 22.0f, p.y), vec2(p.x - 36.0f, p.y - 8.0f + spike), 2.5f, c);
}

/* Rotates 'count' points by 'angle' radians around (0, 0), from 'in' into
 * 'out'. Used for enemies that turn while they fly. */
static void rotate_points(const Vec2 *in, Vec2 *out, int count, float angle)
{
    float c = SDL_cosf(angle), s = SDL_sinf(angle);
    for (int i = 0; i < count; i++) {
        out[i] = vec2(in[i].x * c - in[i].y * s, in[i].x * s + in[i].y * c);
    }
}

/* Diver: a dart pointing down (along +y), turned by 'angle' while diving. */
static void draw_diver(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 26.0f }, { 14.0f, -4.0f }, { 28.0f, -18.0f }, { 8.0f, -12.0f },
        { 0.0f, -20.0f }, { -8.0f, -12.0f }, { -28.0f, -18.0f }, { -14.0f, -4.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 3.0f, c);
    /* Engine glow at the back, flickering. */
    Vec2 back[1];
    rotate_points((const Vec2[]){ { 0.0f, -14.0f } }, back, 1, angle);
    float flicker = 5.0f + 2.0f * SDL_sinf(t * 23.0f);
    renderer_rect(r, vec2_add(p, back[0]), flicker, flicker, c);
}

/* The Shielded's ring, whose segments show the hits left: hp 3 = full
 * ring, hp 2 = every other segment, hp 1 = none. Shared by the vector shape
 * and the sprite (the sprite is only the body; the ring must change). */
static void draw_shield_ring(Renderer *r, Vec2 p, float t, int hp)
{
    enum { RING_N = 12 };
    float pulse = 0.75f + 0.25f * SDL_sinf(t * 4.0f);
    Color ring = color_scale(SHIELD_COLOR, pulse);
    for (int i = 0; i < RING_N; i++) {
        bool show = (hp >= 3) || (hp == 2 && (i % 2) == 0);
        if (!show) continue;
        float a0 = (float)i * 2.0f * SDL_PI_F / (float)RING_N - t * 0.5f;
        float a1 = a0 + 2.0f * SDL_PI_F / (float)RING_N * 0.75f;   /* small gap between segments */
        neon_line(r, vec2(p.x + 30.0f * SDL_cosf(a0), p.y + 24.0f * SDL_sinf(a0)),
                     vec2(p.x + 30.0f * SDL_cosf(a1), p.y + 24.0f * SDL_sinf(a1)), 2.5f, ring);
    }
}

/* Shielded: a small octagon core inside its shield ring. */
static void draw_shielded(Renderer *r, Vec2 p, float t, int hp, Color c)
{
    enum { CORE_N = 8 };
    Vec2 core[CORE_N];
    for (int i = 0; i < CORE_N; i++) {
        float a = (float)i * 2.0f * SDL_PI_F / (float)CORE_N + t * 0.8f;
        core[i] = vec2(15.0f * SDL_cosf(a), 15.0f * SDL_sinf(a));
    }
    neon_poly(r, core, CORE_N, p, 3.0f, c);
    renderer_rect(r, p, 6.0f, 6.0f, c);
    draw_shield_ring(r, p, t, hp);
}

/* Splitter: two triangles tip to tip with a crack line between them. */
static void draw_splitter(Renderer *r, Vec2 p, float t, Color c)
{
    float gap = 2.0f + 2.0f * SDL_sinf(t * 7.0f);   /* the halves strain apart */
    const Vec2 left[3]  = { { -gap, 0.0f }, { -28.0f - gap, -18.0f }, { -28.0f - gap, 18.0f } };
    const Vec2 right[3] = { { gap, 0.0f }, { 28.0f + gap, -18.0f }, { 28.0f + gap, 18.0f } };
    neon_poly(r, left, 3, p, 3.0f, c);
    neon_poly(r, right, 3, p, 3.0f, c);
    neon_line(r, vec2(p.x, p.y - 16.0f), vec2(p.x, p.y + 16.0f), 2.0f, color_scale(c, 0.6f));
}

/* Splitling: a small spinning triangle. */
static void draw_splitling(Renderer *r, Vec2 p, float t, Color c)
{
    static const Vec2 SHAPE[3] = { { 0.0f, -14.0f }, { 13.0f, 9.0f }, { -13.0f, 9.0f } };
    Vec2 pts[3];
    rotate_points(SHAPE, pts, 3, t * 6.0f);
    neon_poly(r, pts, 3, p, 2.5f, c);
}

/* Gunner: a turret body with a cannon pointing down that recoils. */
static void draw_gunner(Renderer *r, Vec2 p, float t, Color c)
{
    static const Vec2 BODY[] = {
        { -26.0f, -14.0f }, { 26.0f, -14.0f }, { 18.0f, 8.0f }, { -18.0f, 8.0f },
    };
    neon_poly(r, BODY, 4, p, 3.0f, c);
    float recoil = 3.0f * SDL_sinf(t * 9.0f);
    neon_line(r, vec2(p.x, p.y + 8.0f), vec2(p.x, p.y + 24.0f + recoil), 4.0f, c);
    neon_line(r, vec2(p.x - 26.0f, p.y - 14.0f), vec2(p.x - 32.0f, p.y - 22.0f), 2.5f, c);
    neon_line(r, vec2(p.x + 26.0f, p.y - 14.0f), vec2(p.x + 32.0f, p.y - 22.0f), 2.5f, c);
    renderer_rect(r, vec2(p.x, p.y - 4.0f), 8.0f, 8.0f, c);
}

/* Drone: a small chevron pointing down, turned to where it's flying, with a
 * blinking eye. (Since the M11 art round drones also have a sprite.) */
static void draw_drone(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 16.0f }, { 20.0f, -10.0f }, { 8.0f, -6.0f }, { 0.0f, -14.0f }, { -8.0f, -6.0f }, { -20.0f, -10.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 2.5f, c);
    float blink = ((int)(t * 4.0f) % 2 == 0) ? 6.0f : 3.0f;
    renderer_rect(r, p, blink, blink, color_scale(c, 1.5f));
}

/* Escort (M11): a swept-back chevron with a pod on each wing tip, turned to
 * where it flies. */
static void draw_escort(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 20.0f }, { 26.0f, -8.0f }, { 22.0f, -16.0f }, { 0.0f, -4.0f },
        { -22.0f, -16.0f }, { -26.0f, -8.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 3.0f, c);
    Vec2 pods[2];
    rotate_points((const Vec2[]){ { 28.0f, -14.0f }, { -28.0f, -14.0f } }, pods, 2, angle);
    float blink = 5.0f + 1.5f * SDL_sinf(t * 8.0f);
    renderer_rect(r, vec2_add(p, pods[0]), blink, blink, c);
    renderer_rect(r, vec2_add(p, pods[1]), blink, blink, c);
}

/* Teleporter (M11): three arcs turning round a small diamond. */
static void draw_teleporter(Renderer *r, Vec2 p, float t, Color c)
{
    for (int k = 0; k < 3; k++) {
        float a0 = t * 2.2f + (float)k * 2.0f * SDL_PI_F / 3.0f;
        for (int s = 0; s < 4; s++) {   /* each arc in 4 short straight pieces */
            float u0 = a0 + (float)s * 0.3f, u1 = u0 + 0.3f;
            neon_line(r, vec2(p.x + 26.0f * SDL_cosf(u0), p.y + 22.0f * SDL_sinf(u0)),
                         vec2(p.x + 26.0f * SDL_cosf(u1), p.y + 22.0f * SDL_sinf(u1)), 2.5f, c);
        }
    }
    static const Vec2 CORE[] = { { 0.0f, -10.0f }, { 8.0f, 0.0f }, { 0.0f, 10.0f }, { -8.0f, 0.0f } };
    neon_poly(r, CORE, 4, p, 2.5f, c);
}

/* Kamikaze (M11): an arrowhead pointing down with a flickering flame at the
 * back, turned to where it flies. */
static void draw_kamikaze(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 28.0f }, { 18.0f, -6.0f }, { 8.0f, -2.0f }, { 10.0f, -20.0f },
        { -10.0f, -20.0f }, { -8.0f, -2.0f }, { -18.0f, -6.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 3.0f, c);
    float flame = 10.0f + 6.0f * SDL_sinf(t * 31.0f);
    Vec2 tail[3];
    rotate_points((const Vec2[]){ { -6.0f, -20.0f }, { 0.0f, -20.0f - flame }, { 6.0f, -20.0f } }, tail, 3, angle);
    neon_line(r, vec2_add(p, tail[0]), vec2_add(p, tail[1]), 2.5f, color_scale(c, 1.3f));
    neon_line(r, vec2_add(p, tail[1]), vec2_add(p, tail[2]), 2.5f, color_scale(c, 1.3f));
}

/* Elite (M11): a big crowned hull with swept wings and a core that glows
 * brighter as it charges a burst ('charge' 0..1). Drawn ELITE_SIZE times
 * bigger than the others. */
static void draw_elite(Renderer *r, Vec2 p, float t, float charge, Color c)
{
    static const Vec2 HULL[] = {
        { 0.0f, 30.0f }, { 22.0f, 14.0f }, { 50.0f, 18.0f }, { 40.0f, -6.0f }, { 26.0f, -4.0f },
        { 30.0f, -26.0f }, { 14.0f, -16.0f }, { 0.0f, -32.0f }, { -14.0f, -16.0f }, { -30.0f, -26.0f },
        { -26.0f, -4.0f }, { -40.0f, -6.0f }, { -50.0f, 18.0f }, { -22.0f, 14.0f },
    };
    enum { N = sizeof HULL / sizeof HULL[0] };
    neon_poly(r, HULL, N, p, 3.5f, c);
    static const Vec2 INNER[] = { { 0.0f, -14.0f }, { 12.0f, 2.0f }, { 0.0f, 16.0f }, { -12.0f, 2.0f } };
    neon_poly(r, INNER, 4, p, 2.5f, c);
    float core = 9.0f + 3.0f * SDL_sinf(t * 4.0f) + 10.0f * charge;
    renderer_rect(r, vec2(p.x, p.y + 2.0f), core, core, color_scale(c, 1.0f + 1.5f * charge));
}

/* The vector shape of any enemy type. 'angle' turns the ones that face
 * where they fly; 'hp' shows on the Shielded's ring; 'charge' (0..1) on the
 * Elite's core. */
static void draw_shape(Renderer *r, EnemyType type, Vec2 p, float t, float angle, int hp, float charge, Color c)
{
    switch (type) {
    case ENEMY_RAY:        draw_ray(r, p, t, c);                 break;
    case ENEMY_HEX:        draw_hex(r, p, t, c);                 break;
    case ENEMY_SHARD:      draw_shard(r, p, t, c);               break;
    case ENEMY_DIVER:      draw_diver(r, p, t, angle, c);        break;
    case ENEMY_SHIELDED:   draw_shielded(r, p, t, hp, c);        break;
    case ENEMY_SPLITTER:   draw_splitter(r, p, t, c);            break;
    case ENEMY_SPLITLING:  draw_splitling(r, p, t, c);           break;
    case ENEMY_GUNNER:     draw_gunner(r, p, t, c);              break;
    case ENEMY_DRONE:      draw_drone(r, p, t, angle, c);        break;
    case ENEMY_ESCORT:     draw_escort(r, p, t, angle, c);       break;
    case ENEMY_TELEPORTER: draw_teleporter(r, p, t, c);          break;
    case ENEMY_KAMIKAZE:   draw_kamikaze(r, p, t, angle, c);     break;
    case ENEMY_ELITE:      draw_elite(r, p, t, charge, c);       break;
    case ENEMY_TYPE_COUNT: break;
    }
}

void formation_draw_icon(Renderer *r, EnemyType type, Vec2 p, float size, float t)
{
    if (type < 0 || type >= ENEMY_TYPE_COUNT) return;
    renderer_set_scale(r, p, size);
    draw_shape(r, type, p, t, 0.0f, enemy_max_hp(type), 0.0f, enemy_color(type));
    renderer_reset_scale(r);
}

/* The angle a flying enemy faces: 0 = straight down (+y). atan2 gives the
 * angle of the velocity vector; the shape points along +y, hence the
 * swapped arguments and minus sign. */
float formation_heading(const Enemy *e)
{
    if (e->state != ENEMY_DIVING && e->state != ENEMY_RETURNING && e->state != ENEMY_ENTERING &&
        e->state != ENEMY_FLYBY && e->type != ENEMY_DRONE) return 0.0f;
    if (e->type == ENEMY_KAMIKAZE && e->state == ENEMY_DIVING && e->timer > 0.0f) return 0.0f;   /* still shaking in place */
    if (e->vel.x == 0.0f && e->vel.y == 0.0f) return 0.0f;
    return -SDL_atan2f(e->vel.x, e->vel.y);
}

/* 'e' is borrowed, read-only (const): only its type, hp, heading and hit
 * flash are used. 'p' is where to draw it this frame (interpolated).
 * 'charge' (0..1) brightens an Elite before a burst; 'a' is the opacity (a
 * Teleporter about to jump flickers). */
static void draw_enemy_sprite(Renderer *r, const Texture *tex, const Enemy *e, Vec2 p, float t, float charge, float a)
{
    EnemyType type = e->type;
    float w = ENEMY_SPRITE_WIDTH[type];
    /* Keep the image's own proportions: height = width x (rows / columns). */
    float h = w * (float)tex->height / (float)tex->width;
    float angle = 0.0f;
    float glow  = ENEMY_SPRITE_GLOW;

    switch (type) {
    case ENEMY_RAY: {
        float flap = SDL_sinf(t * 6.0f);
        w *= 1.0f + 0.08f * flap;   /* wings spread...      */
        h *= 1.0f - 0.06f * flap;   /* ...as the body flattens */
        break;
    }
    case ENEMY_HEX:
        glow *= 0.85f + 0.2f * SDL_sinf(t * 5.0f);   /* its core is very bright already */
        break;
    case ENEMY_SHARD:
        angle = 0.12f * SDL_sinf(t * 3.0f);   /* radians: about +/- 7 degrees */
        break;
    case ENEMY_DIVER:
        angle = formation_heading(e);                   /* the image points down, like angle 0 */
        break;
    case ENEMY_SPLITTER:
        w *= 1.0f + 0.06f * SDL_sinf(t * 7.0f);   /* the halves strain apart */
        break;
    case ENEMY_SPLITLING:
        angle = t * 6.0f;                     /* spins as it falls */
        break;
    case ENEMY_GUNNER:
        p.y += 2.0f * SDL_sinf(t * 9.0f);     /* recoil ('p' is our own copy) */
        break;
    case ENEMY_ESCORT:      /* M11: these point down and turn to where they fly */
    case ENEMY_KAMIKAZE:
    case ENEMY_DRONE:
        angle = formation_heading(e);
        break;
    case ENEMY_TELEPORTER:
        angle = t * 1.5f;                     /* its broken ring turns */
        break;
    case ENEMY_ELITE:
        glow *= 1.0f + 1.2f * charge;         /* charging a burst: the honest warning */
        break;
    default:
        break;
    }
    if (e->hit_flash > 0.0f) {
        glow *= r->style.reduce_flashing ? 1.3f : 2.0f;   /* just hit: white-hot (softer with reduce flashing) */
    }
    Color tint = { glow, glow, glow, a };
    renderer_sprite(r, tex, p, w, h, angle, tint);
    if (type == ENEMY_SHIELDED) draw_shield_ring(r, p, t, e->hp);
}

/* M12: the soft glows and flight trails under the enemies, all drawn in
 * ONE pass before any sprite: they all use the soft dot texture, so they
 * batch into a single draw run. (Interleaved with the sprites, every enemy
 * switched texture twice and a big wave could hit the renderer's run limit.) */
static void draw_enemy_glows(const Formation *f, Renderer *r, const Art *art, float alpha)
{
    const Texture *dot = art_dot(art);
    if (dot == NULL) return;
    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive || formation_enemy_waiting(e)) continue;
        float t = f->anim_time + (float)i * 0.37f;
        Vec2  p;
        if (e->state == ENEMY_IN_FORMATION) {
            p = vec2_lerp(formation_slot_at(f, e, true), formation_slot_at(f, e, false), alpha);
            p.y += 3.0f * SDL_sinf(t * 2.0f);
        } else {
            p = vec2_lerp(e->prev_pos, e->pos, alpha);
        }
        Color c = { 1.0f, 1.0f, 1.0f, 1.0f };
        if (e->type == ENEMY_TELEPORTER && e->tele_to > 0) {
            float fast = r->style.reduce_flashing ? 8.0f : 40.0f;
            c.a = 0.35f + 0.65f * SDL_fabsf(SDL_sinf(t * fast));
        }
        renderer_set_scale(r, p, WORLD_SCALE);
        /* M12: a soft neon glow under every enemy in its own colour,
         * breathing slowly; and a short fading trail behind any that are
         * flying (diving, flying in, returning, bonus flyers, Splitlings). */
        {
            Color base = enemy_color(e->type);
            float breathe = 0.10f + 0.04f * SDL_sinf(t * 1.7f);
            float glow_size = (e->type == ENEMY_ELITE ? 190.0f : 110.0f);
            renderer_sprite(r, dot, p, glow_size, glow_size * 0.8f, 0.0f, color_with_alpha(base, breathe * c.a));
            bool flying = e->state != ENEMY_IN_FORMATION;
            float speed = vec2_length(e->vel);
            if (flying && speed > 40.0f) {
                Vec2 back = vec2_scale(e->vel, -1.0f / speed);   /* a unit vector pointing back along the path */
                for (int k = 1; k <= 6; k++) {
                    float frac = (float)k / 6.0f;
                    Vec2  q = vec2_add(p, vec2_scale(back, (12.0f + SDL_min(speed, 900.0f) * 0.045f) * (float)k));
                    float sz = 22.0f * (1.0f - frac * 0.7f);
                    renderer_sprite(r, dot, q, sz, sz, 0.0f, color_with_alpha(base, 0.35f * (1.0f - frac) * c.a));
                }
            }
        }

        renderer_reset_scale(r);
    }
}

void formation_draw(const Formation *f, Renderer *r, const Art *art, float alpha)
{
    draw_enemy_glows(f, r, art, alpha);

    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive || formation_enemy_waiting(e)) continue;   /* waiting for its turn to fly in: not on screen yet */

        /* Each enemy gets its own animation phase (from its index), so they
         * don't all move in perfect unison. */
        float t = f->anim_time + (float)i * 0.37f;
        Vec2  p;
        if (e->state == ENEMY_IN_FORMATION) {
            p = vec2_lerp(formation_slot_at(f, e, true), formation_slot_at(f, e, false), alpha);
            p.y += 3.0f * SDL_sinf(t * 2.0f);   /* gentle bob */
        } else {
            p = vec2_lerp(e->prev_pos, e->pos, alpha);
        }

        /* Just hit: drawn white-hot for a moment. */
        Color c = enemy_color(e->type);
        if (e->hit_flash > 0.0f) {
            /* Reduce flashing: a little brighter in its own colour, not white. */
            c = r->style.reduce_flashing ? color_scale(c, 1.3f) : (Color){ 2.0f, 2.0f, 2.0f, 1.0f };
        }

        /* Drawn at design size, shrunk to WORLD_SCALE around its own centre. */
        renderer_set_scale(r, p, WORLD_SCALE);

        float charge = 0.0f;
        if (e->type == ENEMY_ELITE && e->state == ENEMY_IN_FORMATION) {
            charge = clampf(1.0f - e->timer / tune.elite_charge_glow, 0.0f, 1.0f);   /* 0 until the last ELITE_CHARGE seconds */
        }
        if (e->type == ENEMY_TELEPORTER && e->tele_to > 0) {
            /* About to jump: it flickers (a soft shimmer with reduce flashing). */
            float fast = r->style.reduce_flashing ? 8.0f : 40.0f;
            c = color_with_alpha(c, 0.35f + 0.65f * SDL_fabsf(SDL_sinf(t * fast)));
        }

        /* A sprite if there is one for this type, else the vector shape.
         * Either way the extras below (ghost ring, health bar) are drawn. */
        const Texture *tex = art_get(art, enemy_art(e->type));
        if (tex != NULL) {
            draw_enemy_sprite(r, tex, e, p, t, charge, c.a);
        } else {
            draw_shape(r, e->type, p, t, formation_heading(e), e->hp, charge, c);
        }
        renderer_reset_scale(r);

        if (e->type == ENEMY_TELEPORTER && e->tele_to > 0) {
            /* A ghost ring at the slot it's about to jump to, closing in. */
            int   to    = e->tele_to - 1;
            Vec2  ghost = vec2_lerp(formation_slot_xy(f, to, formation_empty_slot_local(f, to), true),
                                    formation_slot_xy(f, to, formation_empty_slot_local(f, to), false), alpha);
            float close = clampf(e->timer / tune.teleport_warn, 0.0f, 1.0f);   /* 1 just chosen .. 0 jumping */
            float rad   = (18.0f + 26.0f * close) * WORLD_SCALE;
            Color gc    = color_with_alpha(enemy_color(ENEMY_TELEPORTER), 0.3f + 0.5f * (1.0f - close));
            enum { GHOST_N = 10 };
            Vec2 ring[GHOST_N];
            for (int k = 0; k < GHOST_N; k++) {
                float a = (float)k * 2.0f * SDL_PI_F / (float)GHOST_N + t;
                ring[k] = vec2(rad * SDL_cosf(a), rad * 0.85f * SDL_sinf(a));
            }
            neon_poly(r, ring, GHOST_N, ghost, 2.0f, gc);
        }
        if (e->type == ENEMY_ELITE && e->hp < enemy_max_hp(ENEMY_ELITE)) {
            /* Its health bar, just above it, once it's been hurt. */
            float w  = tune.enemy_hit_w * tune.elite_size, y = p.y - tune.enemy_hit_h * tune.elite_size * 0.5f - 10.0f;
            float hp = (float)e->hp / (float)enemy_max_hp(ENEMY_ELITE);
            renderer_rect(r, vec2(p.x, y), w, 5.0f, (Color){ 0.25f, 0.05f, 0.1f, 0.8f });
            renderer_rect(r, vec2(p.x - w * 0.5f * (1.0f - hp), y), w * hp, 5.0f, color_scale(enemy_color(ENEMY_ELITE), 1.4f));
        }
    }
}
