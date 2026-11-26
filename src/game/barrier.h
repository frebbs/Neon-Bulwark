/* =============================================================================
 * game/barrier.h: neon barriers (cover between the player and the invaders)
 *
 * Up to BARRIER_MAX_WALLS energy walls stand above the player. Each wall is
 * a grid of small CELLS (BARRIER_ROWS high, up to BARRIER_MAX_COLS wide);
 * every cell has a few hit points. Shots from both sides chip cells away,
 * so a wall slowly gets notches and holes in it. Bombs, missiles, mines and
 * meteors blow round chunks out, and invaders flying or marching through
 * erase what they touch.
 *
 * Walls/feature (2026-11-26): walls come in TIERS that get better as the
 * waves go on (WallTier below). Each tier has its own colour, wall shapes,
 * number of walls and rules (tougher cells, smaller blast holes, shots of
 * the player passing UP through them, blocking the Warden's laser).
 *
 * Everything is a fixed array inside the struct: no allocation. This module
 * owns the shapes, the tiers and the damage rules; the World decides WHAT
 * hits them. An all-zero Barriers (memset 0) means "no walls at all".
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "render/renderer.h"

enum {
    BARRIER_MAX_WALLS = 5,
    BARRIER_MAX_COLS  = 20,
    BARRIER_ROWS      = 6,
    /* Cells per wall in the array. A narrower wall leaves its extra
     * columns empty (hp 0). */
    BARRIER_CELLS     = BARRIER_MAX_COLS * BARRIER_ROWS,
    BARRIER_BROKEN_MAX = 192,   /* cells destroyed in one tick that get debris (more are just gone) */
};

#define BARRIER_SEG_W  (13.0f * WORLD_SCALE)   /* one cell's size, in game units */
#define BARRIER_SEG_H   (8.0f * WORLD_SCALE)
#define BARRIER_GAP     (2.0f * WORLD_SCALE)   /* space between cells */
#define BARRIER_STEP_X (BARRIER_SEG_W + BARRIER_GAP)   /* centre to centre */
#define BARRIER_STEP_Y (BARRIER_SEG_H + BARRIER_GAP)

/* The wall tiers, weakest first. WALL_AUTO (0) means "pick by wave number"
 * (wall_tier_for_wave); a zeroed WaveDef therefore asks for the automatic
 * tier, and Classic waves can name one with "walls = phase". */
typedef enum WallTier {
    WALL_AUTO = 0,
    WALL_GRID,          /* waves 1-5:  plain cyan arches                        */
    WALL_REINFORCED,    /* waves 6-11: magenta, tougher, smaller blast holes    */
    WALL_PHASE,         /* waves 12-17: violet, the player's shots pass up through */
    WALL_AEGIS,         /* waves 18+:  gold, one-way, blocks the Warden's laser */
    WALL_TIER_COUNT,
} WallTier;

/* Everything that differs between tiers, in one table (barrier.c). */
typedef struct WallTierInfo {
    const char *name;     /* "PHASE": shown in the "WALLS UPGRADED" banner */
    const char *key;      /* "phase": the word in data files               */
    int   first_wave;     /* the automatic tier from this wave on           */
    int   walls;          /* how many walls (<= BARRIER_MAX_WALLS)          */
    int   hp_bonus;       /* added to every cell's hit points               */
    float blast_scale;    /* x the radius of chunks blown out (bombs, meteors...) */
    float march_scale;    /* x the box marching invaders erase (smaller = holds up better) */
    bool  one_way;        /* the player's shots pass up through it          */
    bool  blocks_lasers;  /* the Warden's laser stops on it                 */
    Color color, hurt;    /* fresh cells, and nearly broken ones            */
} WallTierInfo;

const WallTierInfo *wall_tier_info(WallTier tier);   /* WALL_AUTO / out of range: the Grid */
WallTier wall_tier_for_wave(int wave);               /* the automatic tier for a wave number */
WallTier wall_tier_from_key(const char *key);        /* "phase" -> WALL_PHASE; WALL_TIER_COUNT if unknown */

typedef struct BarrierSegment {
    Vec2  pos;        /* centre (fixed: barriers don't move) */
    int   hp;         /* 0 = gone */
    float flash;      /* > 0: just hit, drawn bright for a moment */
} BarrierSegment;

typedef struct Barriers {
    /* A 2D array: segments[wall][row * BARRIER_MAX_COLS + col]. In memory
     * it's one block of BARRIER_MAX_WALLS * BARRIER_CELLS structs. Because
     * the grid is regular, a position can be turned straight into a column
     * and row (cell_range in barrier.c) instead of testing every cell. */
    BarrierSegment segments[BARRIER_MAX_WALLS][BARRIER_CELLS];
    int   wall_count; /* walls in use (0 = no walls)                       */
    int   cols[BARRIER_MAX_WALLS];   /* each wall's width in cells          */
    float origin_x[BARRIER_MAX_WALLS];   /* centre x of each wall's column 0 */
    float origin_y;   /* centre y of row 0 (all walls share their rows)    */
    int   max_hp;     /* hit points of a fresh cell (difficulty + upgrades + tier) */
    WallTier tier;    /* never WALL_AUTO once built                        */
    float top, bottom;   /* y extent of all walls: boxes outside it can't touch any cell */
    float time;       /* seconds since the walls were built (shimmer)     */
    /* Cells destroyed since the World last looked (it turns them into
     * debris and then sets broken_count back to 0). */
    Vec2  broken[BARRIER_BROKEN_MAX];
    int   broken_count;
} Barriers;

/* Builds all walls fresh, centred on 'y'. 'hp' is the base hit points of a
 * cell (difficulty + upgrades); the tier adds its bonus. 'tier' must not be
 * WALL_AUTO (resolve it with wall_tier_for_wave first). */
void barriers_reset(Barriers *b, float y, int hp, WallTier tier);

/* The tier's rules for these walls (the Grid's for an all-zero Barriers). */
const WallTierInfo *barriers_info(const Barriers *b);

/* If a box (centre + full size) touches a living cell, damages one of them
 * by 'damage' and returns it (a pointer INTO the array, valid until the next
 * reset); otherwise returns NULL. 'from_below': the thing is moving UP (a
 * player shot), so the lowest cell it touches is the one it reached first;
 * otherwise the highest. damage 0 = only a test. */
BarrierSegment *barriers_hit_box(Barriers *b, Vec2 center, Vec2 size, int damage, bool from_below);

/* Removes every living cell the box touches (an invader passing through).
 * Returns how many were removed. */
int barriers_erase_box(Barriers *b, Vec2 center, Vec2 size);

/* Removes every living cell whose centre is within 'radius' x the tier's
 * blast_scale (a bomb, mine, missile or meteor). Returns how many. */
int barriers_erase_circle(Barriers *b, Vec2 center, float radius);

int  barriers_alive_count(const Barriers *b);   /* living cells in all walls */
/* M11: true if a living cell stands right above x (the solar flare's
 * shade: the ship at x is covered). */
bool barriers_cover_x(const Barriers *b, float x);
/* The top edge of the highest living cell within 'half' of x, or 'none'
 * if there is no wall there (the Aegis tier stops the Warden's laser here). */
float barriers_top_at(const Barriers *b, float x, float half, float none);
void barriers_update(Barriers *b, float dt);    /* fades the hit flashes, runs the shimmer clock */
void barriers_draw(const Barriers *b, Renderer *r, Uint64 tick);
