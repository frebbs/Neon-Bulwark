/* =============================================================================
 * game/barrier.c: neon barriers (see barrier.h)
 * ============================================================================= */

#include "game/barrier.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"

#define FLASH_TIME 0.12f

/* The wall's outline: '#' = segment, '.' = empty. The gap in the middle of
 * the bottom row is only the look of an arch: the full row above it still
 * blocks shots, so there's no firing port through the wall.
 * Each string is one row, top first; static const, so it lives in read-only
 * memory and costs nothing per wall. */
static const char *const SHAPE[BARRIER_ROWS] = {
    ".#####.",
    "#######",
    "##...##",
};

void barriers_reset(Barriers *b, float y, int hp)
{
    memset(b, 0, sizeof *b);
    b->max_hp = hp;
    const float step_x = BARRIER_SEG_W + BARRIER_GAP;
    const float step_y = BARRIER_SEG_H + BARRIER_GAP;
    const float half_height = (float)(BARRIER_ROWS - 1) * 0.5f * step_y + BARRIER_SEG_H * 0.5f;
    b->top    = y - half_height;
    b->bottom = y + half_height;
    for (int w = 0; w < BARRIER_COUNT; w++) {
        /* Walls evenly spaced: at 1/5, 2/5, 3/5, 4/5 of the screen width. */
        float cx = (float)GAME_WIDTH * (float)(w + 1) / (float)(BARRIER_COUNT + 1);
        for (int row = 0; row < BARRIER_ROWS; row++) {
            for (int col = 0; col < BARRIER_COLS; col++) {
                BarrierSegment *s = &b->segments[w][row * BARRIER_COLS + col];
                s->pos = vec2(cx + ((float)col - (float)(BARRIER_COLS - 1) * 0.5f) * step_x,
                              y  + ((float)row - (float)(BARRIER_ROWS - 1) * 0.5f) * step_y);
                s->hp  = (SHAPE[row][col] == '#') ? hp : 0;
            }
        }
    }
}

/* Quick test first: most things on screen are nowhere near the walls'
 * height, and this saves checking them against all 84 segments. */
static bool outside_band(const Barriers *b, Vec2 center, float height)
{
    return center.y + height * 0.5f < b->top || center.y - height * 0.5f > b->bottom;
}

BarrierSegment *barriers_hit_box(Barriers *b, Vec2 center, Vec2 size, int damage)
{
    if (outside_band(b, center, size.y)) return NULL;
    const Vec2 seg_size = vec2(BARRIER_SEG_W, BARRIER_SEG_H);
    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int i = 0; i < BARRIER_SEGMENTS; i++) {
            BarrierSegment *s = &b->segments[w][i];
            if (s->hp > 0 && aabb_overlap(center, size, s->pos, seg_size)) {
                s->hp    = SDL_max(s->hp - damage, 0);
                s->flash = FLASH_TIME;
                return s;
            }
        }
    }
    return NULL;
}

int barriers_erase_box(Barriers *b, Vec2 center, Vec2 size)
{
    if (outside_band(b, center, size.y)) return 0;
    const Vec2 seg_size = vec2(BARRIER_SEG_W, BARRIER_SEG_H);
    int removed = 0;
    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int i = 0; i < BARRIER_SEGMENTS; i++) {
            BarrierSegment *s = &b->segments[w][i];
            if (s->hp > 0 && aabb_overlap(center, size, s->pos, seg_size)) {
                s->hp = 0;
                removed++;
            }
        }
    }
    return removed;
}

int barriers_erase_circle(Barriers *b, Vec2 center, float radius)
{
    if (outside_band(b, center, radius * 2.0f)) return 0;
    int removed = 0;
    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int i = 0; i < BARRIER_SEGMENTS; i++) {
            BarrierSegment *s = &b->segments[w][i];
            if (s->hp > 0 && vec2_length(vec2_sub(s->pos, center)) <= radius) {
                s->hp = 0;
                removed++;
            }
        }
    }
    return removed;
}

bool barriers_cover_x(const Barriers *b, float x)
{
    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int s = 0; s < BARRIER_SEGMENTS; s++) {
            const BarrierSegment *seg = &b->segments[w][s];
            if (seg->hp > 0 && SDL_fabsf(seg->pos.x - x) <= BARRIER_SEG_W * 0.5f + BARRIER_GAP) return true;
        }
    }
    return false;
}

int barriers_alive_count(const Barriers *b)
{
    int n = 0;
    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int i = 0; i < BARRIER_SEGMENTS; i++) {
            n += (b->segments[w][i].hp > 0) ? 1 : 0;
        }
    }
    return n;
}

void barriers_update(Barriers *b, float dt)
{
    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int i = 0; i < BARRIER_SEGMENTS; i++) {
            BarrierSegment *s = &b->segments[w][i];
            s->flash = SDL_max(s->flash - dt, 0.0f);
        }
    }
}

void barriers_draw(const Barriers *b, Renderer *r, Uint64 tick)
{
    /* Healthy segments glow green-cyan; as they lose hit points they dim
     * and shift towards a sickly magenta, so damage is easy to read. */
    const Color healthy = { 0.2f, 1.0f, 0.65f, 1.0f };
    const Color hurt    = { 1.0f, 0.25f, 0.6f, 1.0f };
    const float hw = BARRIER_SEG_W * 0.5f, hh = BARRIER_SEG_H * 0.5f;
    const Vec2 outline[4] = { {-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh} };

    for (int w = 0; w < BARRIER_COUNT; w++) {
        for (int i = 0; i < BARRIER_SEGMENTS; i++) {
            const BarrierSegment *s = &b->segments[w][i];
            if (s->hp <= 0) continue;
            float health = (float)s->hp / (float)SDL_max(b->max_hp, 1);   /* 1 = fresh */
            Color c = {
                lerpf(hurt.r, healthy.r, health),
                lerpf(hurt.g, healthy.g, health),
                lerpf(hurt.b, healthy.b, health),
                0.45f + 0.55f * health,
            };
            /* A slow shimmer running along each wall, like an energy field. */
            float shimmer = 0.85f + 0.15f * SDL_sinf((float)tick * 0.08f + s->pos.x * 0.03f);
            c = color_scale(c, shimmer);
            if (s->flash > 0.0f) {
                /* Hit: a white blink (a softer one with reduce flashing). */
                c = r->style.reduce_flashing ? color_scale(c, 1.3f) : (Color){ 2.0f, 2.0f, 2.0f, 1.0f };
            }
            neon_poly(r, outline, 4, s->pos, 2.0f, c);
            Color fill = c;
            fill.a *= 0.18f;   /* faint inside, so the segment reads as solid */
            renderer_rect(r, s->pos, BARRIER_SEG_W, BARRIER_SEG_H, fill);
        }
    }
}
