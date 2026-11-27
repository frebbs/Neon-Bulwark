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
 * Walls stage 2 (2026-11-27): each tier can be built in different LAYOUTS
 * (WallLayout below: how many walls, which sizes, plus a small rule twist),
 * and walls can SLIDE: the whole row drifts side to side together.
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
    BARRIER_MAX_WALLS = 6,    /* stage 2: the OUTPOSTS layout has six */
    BARRIER_MAX_COLS  = 26,   /* stage 2: the LARGE shapes are 22-26 wide */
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

/* Sliding walls (stage 2): the row drifts side to side on a sine curve, so
 * it slows down and turns smoothly at each end. Peak speed is about
 * 2 pi x amp / period = ~100 units a second (the ship does 900). */
#define BARRIER_SHIFT_AMP     140.0f   /* furthest it goes either side (less if the screen edge is nearer) */
#define BARRIER_SHIFT_PERIOD    9.0f   /* seconds for one full swing there and back */
#define BARRIER_SHIFT_MARGIN   40.0f   /* walls keep this far from the screen edges */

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

/* Stage 2: the LAYOUTS. A layout says how many walls stand and how big each
 * one is (each tier draws its own shape in that size), plus one small rule
 * twist. The tier still decides the colour and the main rules. Endless and
 * Daily pick a new layout every sector (two waves); Classic names one with
 * "layout = bulwark". WALL_LAYOUT_STANDARD (0) is each tier's own set-up,
 * so a zeroed WaveDef asks for it. */
typedef enum WallLayout {
    WALL_LAYOUT_STANDARD = 0,   /* the tier's own walls (stage 1)                     */
    WALL_LAYOUT_OUTPOSTS,       /* six small posts; +1 hit point a cell               */
    WALL_LAYOUT_BULWARK,        /* two great walls; blast holes x0.75                 */
    WALL_LAYOUT_CITADEL,        /* medium, large, medium; cells slowly grow back      */
    WALL_LAYOUT_COUNT,
} WallLayout;

typedef enum WallSize { WALL_SMALL, WALL_MEDIUM, WALL_LARGE, WALL_SIZE_COUNT } WallSize;

typedef struct WallLayoutInfo {
    const char *name;     /* "BULWARK": shown in the wave intro            */
    const char *key;      /* "bulwark": the word in data files              */
    const char *twist;    /* one line for the intro, "" for none            */
    int   walls;          /* 0 = the tier's own count and shapes            */
    WallSize sizes[BARRIER_MAX_WALLS];   /* left to right                   */
    int   hp_bonus;       /* added on top of the tier's                     */
    float blast_scale;    /* x the tier's blast_scale                        */
    float regen_time;     /* seconds between regrown cells, per wall (0 = none) */
} WallLayoutInfo;

const WallLayoutInfo *wall_layout_info(WallLayout layout);   /* out of range: STANDARD */
WallLayout wall_layout_from_key(const char *key);            /* WALL_LAYOUT_COUNT if unknown */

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
    int   max_hp;     /* hit points of a fresh cell (difficulty + upgrades + tier + layout) */
    WallTier tier;    /* never WALL_AUTO once built                        */
    WallLayout layout;   /* stage 2 */
    float blast_scale;   /* the tier's x the layout's (barriers_erase_circle) */
    /* Stage 2: which cells belong to the shape at all, so a regrowing wall
     * (CITADEL) only grows back what was there. true = part of the wall. */
    bool  solid[BARRIER_MAX_WALLS][BARRIER_CELLS];
    float regen_time;                      /* 0 = cells never grow back      */
    float regen_clock[BARRIER_MAX_WALLS];  /* seconds towards the next regrown cell */
    unsigned regen_count;                  /* cells regrown so far (spreads the picks) */
    /* Stage 2: sliding walls. 'shift' is how far the row is from where it
     * was built (+ = right), 'shift_prev' where it was a tick earlier (for
     * smooth drawing between ticks), 'shift_amp' the furthest it goes. */
    bool  moving;
    float move_time;
    float shift, shift_prev, shift_amp;
    float top, bottom;   /* y extent of all walls: boxes outside it can't touch any cell */
    float time;       /* seconds since the walls were built (shimmer)     */
    /* Cells destroyed since the World last looked (it turns them into
     * debris and then sets broken_count back to 0). */
    Vec2  broken[BARRIER_BROKEN_MAX];
    int   broken_count;
} Barriers;

/* Builds all walls fresh, centred on 'y'. 'hp' is the base hit points of a
 * cell (difficulty + upgrades); the tier and layout add their bonuses.
 * 'tier' must not be WALL_AUTO (resolve it with wall_tier_for_wave first).
 * 'moving': the row slides side to side (SHIFTING COVER). */
void barriers_build(Barriers *b, float y, int hp, WallTier tier, WallLayout layout, bool moving);

/* The same with the STANDARD layout, standing still (stage 1's call). */
void barriers_reset(Barriers *b, float y, int hp, WallTier tier);

/* Sliding walls: jumps the swing to 't' seconds (the REPAIR special
 * rebuilds the walls and puts them back where they were). */
void barriers_set_move_time(Barriers *b, float t);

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
/* Fades the hit flashes, runs the shimmer clock, slides moving walls and
 * grows cells back on a regrowing layout. */
void barriers_update(Barriers *b, float dt);
/* 'alpha' (0..1): how far between the last tick and the next this frame
 * is, so sliding walls glide instead of stepping at 60 Hz. */
void barriers_draw(const Barriers *b, Renderer *r, Uint64 tick, float alpha);
