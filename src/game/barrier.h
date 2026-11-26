/* =============================================================================
 * game/barrier.h: neon barriers (cover between the player and the invaders)
 *
 * BARRIER_COUNT energy walls stand above the player. Each wall is a small
 * grid of SEGMENTS; every segment has a few hit points. Shots from BOTH
 * sides chip segments away, so a wall slowly gets holes in it. Bombs blow
 * a chunk out, and invaders flying or marching through simply erase what
 * they touch.
 *
 * Everything is a fixed array inside the struct: no allocation. This module
 * owns the shapes and the damage rules; the World decides WHAT hits them.
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "render/renderer.h"

enum {
    BARRIER_COUNT = 4,
    BARRIER_COLS  = 7,
    BARRIER_ROWS  = 3,
    BARRIER_SEGMENTS = BARRIER_COLS * BARRIER_ROWS,
};

#define BARRIER_SEG_W  (26.0f * WORLD_SCALE)   /* one segment's size, in game units */
#define BARRIER_SEG_H  (16.0f * WORLD_SCALE)
#define BARRIER_GAP     (4.0f * WORLD_SCALE)   /* space between segments */

typedef struct BarrierSegment {
    Vec2  pos;        /* centre (fixed: barriers don't move) */
    int   hp;         /* 0 = gone */
    float flash;      /* > 0: just hit, drawn bright for a moment */
} BarrierSegment;

typedef struct Barriers {
    /* A 2D array: segments[wall][row * BARRIER_COLS + col]. In memory it's
     * one block of BARRIER_COUNT * BARRIER_SEGMENTS structs, row after row. */
    BarrierSegment segments[BARRIER_COUNT][BARRIER_SEGMENTS];
    int max_hp;       /* hit points of a fresh segment (from the difficulty) */
    float top, bottom;   /* y extent of all walls: boxes outside it can't touch any segment */
} Barriers;

/* Builds all walls fresh, centred on 'y', each segment with 'hp' hit points. */
void barriers_reset(Barriers *b, float y, int hp);

/* If a box (centre + full size) touches a living segment, damages the
 * first one found by 'damage' and returns it (a pointer INTO the array, valid
 * until the next reset); otherwise returns NULL. Used for shots: one shot,
 * one segment. */
BarrierSegment *barriers_hit_box(Barriers *b, Vec2 center, Vec2 size, int damage);

/* Removes every living segment the box touches (an invader passing
 * through). Returns how many were removed. */
int barriers_erase_box(Barriers *b, Vec2 center, Vec2 size);

/* Removes every living segment whose centre is within 'radius' (a bomb).
 * Returns how many were removed. */
int barriers_erase_circle(Barriers *b, Vec2 center, float radius);

int  barriers_alive_count(const Barriers *b);   /* living segments in all walls */
/* M11: true if a living segment stands right above x (the solar flare's
 * shade: the ship at x is covered). */
bool barriers_cover_x(const Barriers *b, float x);
void barriers_update(Barriers *b, float dt);    /* fades the hit flashes */
void barriers_draw(const Barriers *b, Renderer *r, Uint64 tick);
