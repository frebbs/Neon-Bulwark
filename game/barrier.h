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
 * Everything is a fixed array inside the struct: no allocation. The cells are
 * the engine's CellWall; this module owns the shapes, the tiers and layouts,
 * the sliding and the look; the World decides WHAT hits them. An all-zero
 * Barriers (memset 0) means "no walls at all".
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "physics/cellwall.h"
#include "render/renderer.h"

enum {
    BARRIER_MAX_WALLS = 6,    /* stage 2: the OUTPOSTS layout has six (CELLWALL_MAX_WALLS is 8) */
    BARRIER_ROWS      = 6,    /* every wall's height in cells (the shapes are up to 26 wide; CELLWALL_MAX_COLS is 32) */
};

#define BARRIER_SEG_W  (13.0f * WORLD_SCALE)   /* one cell's size, in game units */
#define BARRIER_SEG_H   (8.0f * WORLD_SCALE)
#define BARRIER_GAP     (2.0f * WORLD_SCALE)   /* space between cells */
#define BARRIER_STEP_X (BARRIER_SEG_W + BARRIER_GAP)   /* centre to centre */
#define BARRIER_STEP_Y (BARRIER_SEG_H + BARRIER_GAP)

/* Sliding walls (stage 2): the row drifts side to side on a sine curve, so
 * it slows down and turns smoothly at each end. Peak speed is about
 * 2 pi x amp / period = ~100 units a second (the ship does 900). */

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

/* The walls themselves are the engine's CellWall (physics/cellwall.h): the
 * cells, their hit points and flashes, the grid, what grows back and the
 * list of cells broken since the World last looked (cw.broken, which it
 * turns into debris and then sets cw.broken_count back to 0). A shot is
 * cellwall_hit_box(&b->cw, ...), something passing through
 * cellwall_erase_box, the walls' top over x cellwall_top_at, the solar
 * flare's shade cellwall_covers_x, the cells left cellwall_alive_count;
 * cell (row, col) of wall w is cw.cells[w][row * CELLWALL_MAX_COLS + col].
 * What is this game's is around it: the tier and layout, the blast scale,
 * the sliding and the shimmer clock. */
typedef struct Barriers {
    CellWall cw;
    WallTier tier;       /* never WALL_AUTO once built                        */
    WallLayout layout;   /* stage 2 */
    float blast_scale;   /* the tier's x the layout's (barriers_erase_circle) */
    /* Stage 2: sliding walls. 'shift' is how far the row is from where it
     * was built (+ = right), 'shift_prev' where it was a tick earlier (for
     * smooth drawing between ticks), 'shift_amp' the furthest it goes. */
    bool  moving;
    float move_time;
    float shift, shift_prev, shift_amp;
    float time;          /* seconds since the walls were built (shimmer)     */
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

/* Removes every living cell whose centre is within 'radius' x the tier's
 * blast_scale (a bomb, mine, missile or meteor). Returns how many. */
int barriers_erase_circle(Barriers *b, Vec2 center, float radius);

/* Runs the shimmer clock, fades the hit flashes and grows cells back on a
 * regrowing layout (cellwall_update), and slides moving walls. */
void barriers_update(Barriers *b, float dt);
/* 'alpha' (0..1): how far between the last tick and the next this frame
 * is, so sliding walls glide instead of stepping at 60 Hz. */
void barriers_draw(const Barriers *b, Renderer *r, Uint64 tick, float alpha);
