/* =============================================================================
 * game/formation.c: enemy grid movement, firing selection and drawing
 * ============================================================================= */

#include "game/formation.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"

#define CELL_W            110.0f   /* horizontal spacing between enemies     */
#define CELL_H             80.0f   /* vertical spacing between rows          */
#define SCREEN_MARGIN      40.0f   /* how close to the screen edge they come */
#define DROP_DISTANCE      36.0f   /* how far they descend at each edge      */
#define DROP_SPEED        260.0f   /* units per second while descending      */
#define DEATH_EFFECT_TIME   0.30f

/* Row layout from top to bottom. A table like this ("data, not code") makes
 * it easy to change the layout without touching any logic. */
static const EnemyType ROW_TYPES[FORMATION_ROWS] = {
    ENEMY_SHARD, ENEMY_HEX, ENEMY_HEX, ENEMY_RAY, ENEMY_RAY,
};

static const Color ENEMY_COLORS[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]   = { 0.35f, 1.0f, 0.45f, 1.0f },   /* neon green   */
    [ENEMY_HEX]   = { 1.0f, 0.75f, 0.15f, 1.0f },   /* neon amber   */
    [ENEMY_SHARD] = { 1.0f, 0.25f, 0.8f, 1.0f },    /* neon magenta */
};

void formation_spawn(Formation *f, int wave)
{
    memset(f, 0, sizeof *f);

    for (int row = 0; row < FORMATION_ROWS; row++) {
        for (int col = 0; col < FORMATION_COLS; col++) {
            /* 2D grid stored in a 1D array: row-major index. */
            Enemy *e = &f->enemies[row * FORMATION_COLS + col];
            e->local = vec2((float)col * CELL_W, (float)row * CELL_H);
            e->type  = ROW_TYPES[row];
            e->alive = true;
        }
    }
    f->alive_count = FORMATION_MAX;

    /* Centre the grid horizontally. Later waves start a little lower (up to
     * 4 rows of extra descent), which adds pressure. */
    float grid_w = (float)(FORMATION_COLS - 1) * CELL_W;
    int extra_rows = SDL_min(wave - 1, 4);
    f->origin      = vec2(((float)GAME_WIDTH - grid_w) * 0.5f, 170.0f + (float)extra_rows * 30.0f);
    f->prev_origin = f->origin;
    f->direction   = 1.0f;
    f->base_speed  = SDL_min(70.0f + 15.0f * (float)(wave - 1), 260.0f);
}

/* Finds the left-most and right-most local x of living enemies. Results come
 * back through the two pointer parameters, the C way of returning two values. */
static void living_extent(const Formation *f, float *min_x, float *max_x)
{
    *min_x =  1e9f;   /* '*min_x = ...' writes to the caller's variable */
    *max_x = -1e9f;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive) continue;
        if (e->local.x < *min_x) *min_x = e->local.x;
        if (e->local.x > *max_x) *max_x = e->local.x;
    }
}

void formation_update(Formation *f, float dt, bool moving)
{
    f->prev_origin = f->origin;
    f->anim_time  += dt;

    for (int i = 0; i < FORMATION_MAX; i++) {
        if (f->enemies[i].death_timer > 0.0f) {
            f->enemies[i].death_timer -= dt;
        }
    }

    if (!moving || f->alive_count == 0) {
        return;
    }

    if (f->drop_remaining > 0.0f) {
        /* Descending smoothly instead of jumping. */
        float step = SDL_min(f->drop_remaining, DROP_SPEED * dt);
        f->origin.y       += step;
        f->drop_remaining -= step;
        return;
    }

    /* Fewer enemies = faster. With 1 left it moves at 3.5x base speed. */
    float killed_fraction = 1.0f - (float)f->alive_count / (float)FORMATION_MAX;
    float speed = f->base_speed * (1.0f + 2.5f * killed_fraction);
    f->origin.x += f->direction * speed * dt;

    float min_x, max_x;
    living_extent(f, &min_x, &max_x);   /* pass ADDRESSES so the function can fill them */
    float half_w = ENEMY_HIT_W * 0.5f;
    float left   = f->origin.x + min_x - half_w;
    float right  = f->origin.x + max_x + half_w;

    if (f->direction > 0.0f && right > (float)GAME_WIDTH - SCREEN_MARGIN) {
        f->origin.x      -= right - ((float)GAME_WIDTH - SCREEN_MARGIN);  /* don't overshoot */
        f->direction      = -1.0f;
        f->drop_remaining = DROP_DISTANCE;
    } else if (f->direction < 0.0f && left < SCREEN_MARGIN) {
        f->origin.x      += SCREEN_MARGIN - left;
        f->direction      = 1.0f;
        f->drop_remaining = DROP_DISTANCE;
    }
}

Vec2 formation_enemy_pos(const Formation *f, const Enemy *e)
{
    return vec2_add(f->origin, e->local);
}

void formation_kill(Formation *f, Enemy *e)
{
    if (!e->alive) return;
    e->alive       = false;
    e->death_timer = DEATH_EFFECT_TIME;
    f->alive_count--;
}

const Enemy *formation_pick_shooter(const Formation *f, Rng *rng)
{
    if (f->alive_count == 0) return NULL;

    int start_col = rng_range(rng, 0, FORMATION_COLS);
    /* Try every column once, starting from a random one. */
    for (int k = 0; k < FORMATION_COLS; k++) {
        int col = (start_col + k) % FORMATION_COLS;
        for (int row = FORMATION_ROWS - 1; row >= 0; row--) {   /* bottom row up */
            const Enemy *e = &f->enemies[row * FORMATION_COLS + col];
            if (e->alive) return e;
        }
    }
    return NULL;
}

float formation_lowest_y(const Formation *f)
{
    float lowest = -1e9f;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        if (e->alive && e->local.y > lowest) lowest = e->local.y;
    }
    return f->origin.y + lowest + ENEMY_HIT_H * 0.5f;
}

int enemy_score(EnemyType type)
{
    /* A switch over an enum: with -Wall the compiler warns if we forget a case. */
    switch (type) {
    case ENEMY_RAY:   return 10;
    case ENEMY_HEX:   return 20;
    case ENEMY_SHARD: return 30;
    case ENEMY_TYPE_COUNT: break;
    }
    return 0;
}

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

/* An expanding, fading octagon, the "pop" when an enemy is destroyed. */
static void draw_pop(Renderer *r, Vec2 p, float progress, Color c)
{
    enum { SIDES = 8 };
    Vec2 pts[SIDES];
    float radius = 14.0f + 50.0f * progress;
    for (int i = 0; i < SIDES; i++) {
        float angle = (float)i * (SDL_PI_F * 2.0f / (float)SIDES);
        pts[i] = vec2(SDL_cosf(angle) * radius, SDL_sinf(angle) * radius);
    }
    neon_poly(r, pts, SIDES, p, 3.0f, color_with_alpha(c, 1.0f - progress));
}

void formation_draw(const Formation *f, Renderer *r, float alpha)
{
    Vec2 origin = vec2_lerp(f->prev_origin, f->origin, alpha);

    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        Vec2  p = vec2_add(origin, e->local);
        Color c = ENEMY_COLORS[e->type];

        if (!e->alive) {
            if (e->death_timer > 0.0f) {
                draw_pop(r, p, 1.0f - e->death_timer / DEATH_EFFECT_TIME, c);
            }
            continue;
        }

        /* Each enemy gets its own animation phase (from its index), so they
         * don't all move in perfect unison. */
        float t = f->anim_time + (float)i * 0.37f;
        p.y += 3.0f * SDL_sinf(t * 2.0f);   /* gentle bob */

        switch (e->type) {
        case ENEMY_RAY:   draw_ray(r, p, t, c);   break;
        case ENEMY_HEX:   draw_hex(r, p, t, c);   break;
        case ENEMY_SHARD: draw_shard(r, p, t, c); break;
        case ENEMY_TYPE_COUNT: break;
        }
    }
}
