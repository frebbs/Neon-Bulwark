/* =============================================================================
 * game/barrier.c: neon barriers and their tiers (see barrier.h)
 *
 * The walls are small cells on a regular grid: the engine's CellWall
 * (physics/cellwall.h), which finds, chips, erases and regrows them. This
 * file has what is this game's: the shapes, the tiers and layouts, the
 * sliding and the look.
 * ============================================================================= */

#include "game/barrier.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */


/* ---------------------------------------------------------------------------
 * Shapes
 *
 * '#' = a cell, '.' = empty. Each row is a string, top row first; all rows
 * of one shape have the same length (its width in cells, <= CELLWALL_MAX_COLS). They are
 * static const, so they live in read-only memory and cost nothing per wall.
 * --------------------------------------------------------------------------- */

typedef enum WallShape {
    SHAPE_ARCH, SHAPE_CHEVRON, SHAPE_BUNKER, SHAPE_DOME, SHAPE_FORTRESS,
    /* Stage 2: a SMALL and a LARGE shape for each tier (the layouts). */
    SHAPE_POST, SHAPE_LONG_ARCH, SHAPE_PILLBOX, SHAPE_BUNKER_LINE,
    SHAPE_MINI_DOME, SHAPE_WIDE_DOME, SHAPE_TOWER, SHAPE_GREAT_FORTRESS,
    SHAPE_COUNT
} WallShape;

/* const char *const: the pointers can't be changed and neither can the
 * characters they point at. */
static const char *const SHAPES[SHAPE_COUNT][BARRIER_ROWS] = {
    [SHAPE_ARCH] = {        /* the classic arch (14 wide) */
        "...########...",
        ".############.",
        "##############",
        "##############",
        "####......####",
        "###........###",
    },
    [SHAPE_CHEVRON] = {     /* a point facing the invaders: shots glance off the slopes (14) */
        "......##......",
        "....######....",
        "..##########..",
        "##############",
        "#####....#####",
        "###........###",
    },
    [SHAPE_BUNKER] = {      /* three pillars with firing slits between them (14) */
        ".###.####.###.",
        "####.####.####",
        "####.####.####",
        "####.####.####",
        "####.####.####",
        "####......####",
    },
    [SHAPE_DOME] = {        /* a small dome, for five walls (10) */
        "...####...",
        ".########.",
        "##########",
        "##########",
        "###....###",
        "##......##",
    },
    [SHAPE_FORTRESS] = {    /* a wide fortress with battlements, for three walls (20) */
        "..####..####..####..",
        "####################",
        "####################",
        "####################",
        "#######......#######",
        "######........######",
    },
    [SHAPE_POST] = {   /* stage 2, Grid SMALL: a little arch (8) */
        "..####..",
        ".######.",
        "########",
        "########",
        "###..###",
        "##....##",
    },
    [SHAPE_LONG_ARCH] = {   /* stage 2, Grid LARGE: a long arch on three legs (24) */
        "...##################...",
        ".######################.",
        "########################",
        "########################",
        "#####....######....#####",
        "####......####......####",
    },
    [SHAPE_PILLBOX] = {   /* stage 2, Reinforced SMALL: a pillbox with firing slits (8) */
        "..####..",
        "########",
        "##.##.##",
        "########",
        "########",
        "###..###",
    },
    [SHAPE_BUNKER_LINE] = {   /* stage 2, Reinforced LARGE: a long bunker with two slits (24) */
        "....################....",
        "..####################..",
        "########.######.########",
        "########.######.########",
        "########################",
        "####......####......####",
    },
    [SHAPE_MINI_DOME] = {   /* stage 2, Phase SMALL: a tiny dome (7) */
        "..###..",
        ".#####.",
        "#######",
        "#######",
        "##...##",
        "#.....#",
    },
    [SHAPE_WIDE_DOME] = {   /* stage 2, Phase LARGE: a wide dome on three feet (22) */
        ".......########.......",
        "....##############....",
        "..##################..",
        "######################",
        "######....##....######",
        "####......##......####",
    },
    [SHAPE_TOWER] = {   /* stage 2, Aegis SMALL: a watchtower with battlements (9) */
        "##.###.##",
        "#########",
        "#########",
        "#########",
        "###...###",
        "##.....##",
    },
    [SHAPE_GREAT_FORTRESS] = {   /* stage 2, Aegis LARGE: a great fortress (26) */
        "..####..####..####..####..",
        "##########################",
        "##########################",
        "##########################",
        "########..........########",
        "#######............#######",
    },
};

/* ---------------------------------------------------------------------------
 * Tiers
 * --------------------------------------------------------------------------- */

/* A designated initialiser per tier ([WALL_GRID] = {...}), so the table
 * can't get out of step with the enum. Index 0 (WALL_AUTO) stays zeroed. */
static WallTierInfo TIERS[WALL_TIER_COUNT] = {
    [WALL_GRID] = {
        .name = "GRID", .key = "grid",
        .color = { 0.2f, 1.0f, 0.65f, 1.0f }, .hurt = { 1.0f, 0.25f, 0.6f, 1.0f },
    },
    [WALL_REINFORCED] = {
        .name = "REINFORCED", .key = "reinforced",
        .color = { 1.0f, 0.3f, 0.85f, 1.0f }, .hurt = { 0.9f, 0.15f, 0.2f, 1.0f },
    },
    [WALL_PHASE] = {
        .name = "PHASE", .key = "phase", .one_way = true,
        .color = { 0.6f, 0.45f, 1.0f, 1.0f }, .hurt = { 0.3f, 0.2f, 0.7f, 1.0f },
    },
    [WALL_AEGIS] = {
        .name = "AEGIS", .key = "aegis", .one_way = true, .blocks_lasers = true,
        .color = { 1.0f, 0.82f, 0.4f, 1.0f }, .hurt = { 1.0f, 0.4f, 0.1f, 1.0f },
    },
};

/* M16: a row of TIERS with its numbers filled in from the tuning file
 * (data/tuning.cfg), so the code never reads a stale copy. Every use of the
 * table goes through here. */
static const WallTierInfo *TIERS_row(int i)
{
    WallTierInfo *p = &TIERS[i];
    const int k = i - WALL_GRID;   /* its column in the tuning file */
    p->first_wave = tune.wall_tier_first_wave[k];
    p->walls = tune.wall_tier_walls[k];
    p->hp_bonus = tune.wall_tier_hp_bonus[k];
    p->blast_scale = tune.wall_tier_blast_scale[k];
    p->march_scale = tune.wall_tier_march_scale[k];
    return p;
}


/* Which shape each wall of a tier gets, left to right. */
static const WallShape TIER_SHAPES[WALL_TIER_COUNT][BARRIER_MAX_WALLS] = {
    [WALL_GRID]       = { SHAPE_ARCH, SHAPE_ARCH, SHAPE_ARCH, SHAPE_ARCH },
    [WALL_REINFORCED] = { SHAPE_CHEVRON, SHAPE_BUNKER, SHAPE_BUNKER, SHAPE_CHEVRON },
    [WALL_PHASE]      = { SHAPE_DOME, SHAPE_DOME, SHAPE_DOME, SHAPE_DOME, SHAPE_DOME },
    [WALL_AEGIS]      = { SHAPE_FORTRESS, SHAPE_FORTRESS, SHAPE_FORTRESS },
};

/* Stage 2: each tier's shape for each wall SIZE (the layouts ask for sizes,
 * so every tier keeps its own look in every layout). */
static const WallShape SIZE_SHAPES[WALL_TIER_COUNT][WALL_SIZE_COUNT] = {
    [WALL_GRID]       = { SHAPE_POST,      SHAPE_ARCH,     SHAPE_LONG_ARCH },
    [WALL_REINFORCED] = { SHAPE_PILLBOX,   SHAPE_BUNKER,   SHAPE_BUNKER_LINE },
    [WALL_PHASE]      = { SHAPE_MINI_DOME, SHAPE_DOME,     SHAPE_WIDE_DOME },
    [WALL_AEGIS]      = { SHAPE_TOWER,     SHAPE_FORTRESS, SHAPE_GREAT_FORTRESS },
};

/* Stage 2: the layouts (chosen: "layout + a small twist each").
 * A blast_scale of 1 and regen_time of 0 mean "no change". */
static WallLayoutInfo LAYOUTS[WALL_LAYOUT_COUNT] = {
    [WALL_LAYOUT_STANDARD] = { .name = "STANDARD", .key = "standard", .twist = "" },
    [WALL_LAYOUT_OUTPOSTS] = {
        .name = "OUTPOSTS", .key = "outposts", .twist = "SIX SMALL POSTS - TOUGHER CELLS",
        .sizes = { WALL_SMALL, WALL_SMALL, WALL_SMALL, WALL_SMALL, WALL_SMALL, WALL_SMALL },
    },
    [WALL_LAYOUT_BULWARK] = {
        .name = "BULWARK", .key = "bulwark", .twist = "TWO GREAT WALLS - SMALLER BLAST HOLES",
        .sizes = { WALL_LARGE, WALL_LARGE },
    },
    [WALL_LAYOUT_CITADEL] = {
        .name = "CITADEL", .key = "citadel", .twist = "THE WALLS REBUILD THEMSELVES",
        .sizes = { WALL_MEDIUM, WALL_LARGE, WALL_MEDIUM },
    },
};

/* M16: a row of LAYOUTS with its numbers filled in from the tuning file
 * (data/tuning.cfg), so the code never reads a stale copy. Every use of the
 * table goes through here. */
static const WallLayoutInfo *LAYOUTS_row(int i)
{
    WallLayoutInfo *p = &LAYOUTS[i];
    const int k = i;   /* its column in the tuning file */
    p->walls = tune.wall_layout_walls[k];
    p->blast_scale = tune.wall_layout_blast_scale[k];
    p->hp_bonus = tune.wall_layout_hp_bonus[k];
    p->regen_time = tune.wall_layout_regen_time[k];
    return p;
}


const WallLayoutInfo *wall_layout_info(WallLayout layout)
{
    if (layout < 0 || layout >= WALL_LAYOUT_COUNT) layout = WALL_LAYOUT_STANDARD;
    return LAYOUTS_row(layout);
}

WallLayout wall_layout_from_key(const char *key)
{
    for (int l = 0; l < WALL_LAYOUT_COUNT; l++) {
        if (SDL_strcasecmp(key, (*LAYOUTS_row(l)).key) == 0) return (WallLayout)l;
    }
    return WALL_LAYOUT_COUNT;
}

const WallTierInfo *wall_tier_info(WallTier tier)
{
    if (tier <= WALL_AUTO || tier >= WALL_TIER_COUNT) tier = WALL_GRID;
    return TIERS_row(tier);
}

WallTier wall_tier_for_wave(int wave)
{
    WallTier best = WALL_GRID;
    for (int t = WALL_GRID; t < WALL_TIER_COUNT; t++) {
        if (wave >= (*TIERS_row(t)).first_wave) best = (WallTier)t;
    }
    return best;
}

WallTier wall_tier_from_key(const char *key)
{
    for (int t = WALL_GRID; t < WALL_TIER_COUNT; t++) {
        if (SDL_strcasecmp(key, (*TIERS_row(t)).key) == 0) return (WallTier)t;
    }
    return WALL_TIER_COUNT;
}

const WallTierInfo *barriers_info(const Barriers *b)
{
    return wall_tier_info(b->tier);
}

/* ---------------------------------------------------------------------------
 * Building, sliding, blasts
 * --------------------------------------------------------------------------- */

/* Moves every wall (and every cell in it) so the row sits 'shift' units
 * from where it was built. Only the change since the last call is added
 * (cellwall_shift), so positions never drift from repeated rounding of a sine. */
static void shift_to(Barriers *b, float shift)
{
    const float dx = shift - b->shift;
    b->shift = shift;
    cellwall_shift(&b->cw, dx);
}

/* Where the swing is 't' seconds after the walls were built. */
static float swing_at(const Barriers *b, float t)
{
    return b->shift_amp * SDL_sinf(t * (2.0f * SDL_PI_F / tune.barrier_shift_period));
}

void barriers_reset(Barriers *b, float y, int hp, WallTier tier)
{
    barriers_build(b, y, hp, tier, WALL_LAYOUT_STANDARD, false);
}

void barriers_build(Barriers *b, float y, int hp, WallTier tier, WallLayout layout, bool moving)
{
    memset(b, 0, sizeof *b);
    const WallTierInfo *info = wall_tier_info(tier);
    const WallLayoutInfo *lay = wall_layout_info(layout);
    b->tier        = (tier > WALL_AUTO && tier < WALL_TIER_COUNT) ? tier : WALL_GRID;
    b->layout      = (layout > WALL_LAYOUT_STANDARD && layout < WALL_LAYOUT_COUNT) ? layout : WALL_LAYOUT_STANDARD;
    b->blast_scale = info->blast_scale * lay->blast_scale;
    /* The rows of cells, centred on y; every fresh cell has the base hit
     * points (at least 1) plus the tier's and the layout's bonuses. */
    CellWall *cw = &b->cw;
    cellwall_begin(cw, y, BARRIER_ROWS, vec2(BARRIER_SEG_W, BARRIER_SEG_H), BARRIER_GAP,
                   SDL_max(hp, 1) + info->hp_bonus + lay->hp_bonus);
    cw->flash_time = tune.wall_flash_time;
    cw->regen_time = lay->regen_time;
    /* STANDARD (walls 0) keeps the tier's own count and shapes. */
    const int walls = (lay->walls > 0) ? lay->walls : info->walls;
    for (int w = 0; w < walls; w++) {
        WallShape id = (lay->walls > 0) ? SIZE_SHAPES[b->tier][lay->sizes[w]] : TIER_SHAPES[b->tier][w];
        /* Walls evenly spaced: at 1/(n+1), 2/(n+1)... of the screen width. */
        cellwall_add(cw, (float)GAME_WIDTH * (float)(w + 1) / (float)(walls + 1), SHAPES[id]);
    }
    /* Sliding: as far as the nearer screen edge allows, up to the full
     * swing. The walls are evenly spread, so both ends are about the same. */
    b->moving = moving && cw->wall_count > 0;
    if (b->moving) {
        const int last = cw->wall_count - 1;
        float left  = cw->origin_x[0] - BARRIER_SEG_W * 0.5f;
        float right = cw->origin_x[last] + (float)(cw->cols[last] - 1) * BARRIER_STEP_X + BARRIER_SEG_W * 0.5f;
        float room  = SDL_min(left, (float)GAME_WIDTH - right) - tune.barrier_shift_margin;
        b->shift_amp = clampf(room, 0.0f, tune.barrier_shift_amp);
    }
}

void barriers_set_move_time(Barriers *b, float t)
{
    if (!b->moving) return;
    b->move_time = t;
    shift_to(b, swing_at(b, t));
    b->shift_prev = b->shift;   /* a jump, not a glide: nothing to blend from */
}

int barriers_erase_circle(Barriers *b, Vec2 center, float radius)
{
    /* tier x layout (0 for "no walls": cellwall_erase_circle then removes nothing) */
    return cellwall_erase_circle(&b->cw, center, radius * b->blast_scale);
}

void barriers_update(Barriers *b, float dt)
{
    b->time += dt;
    b->cw.flash_time = tune.wall_flash_time;   /* read every tick, so a retuned flash (F7) shows at once */
    cellwall_update(&b->cw, dt);
    b->shift_prev = b->shift;
    if (b->moving) {
        b->move_time += dt;
        shift_to(b, swing_at(b, b->move_time));
    }
}

/* ---------------------------------------------------------------------------
 * Drawing
 * --------------------------------------------------------------------------- */

/* A cheap repeatable "random" number for a cell (0 .. 1023): the same cell
 * always gets the same cracks and flicker rhythm. 'index' is row x
 * CRACK_ROW + col: the walls' rows were 26 cells apart in memory before
 * they were the engine's (32 apart), and every cell keeps its old pattern. Multiplying by large odd
 * numbers and mixing the bits with xor scatters neighbouring inputs. */
static unsigned cell_hash(int wall, int index)
{
    unsigned h = (unsigned)wall * 2654435761u ^ (unsigned)index * 40503u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h & 1023u;
}

/* How bright each tier's pattern makes the cell at 'p' (around 1). */
static float tier_pattern(WallTier tier, Vec2 p, int row, float t)
{
    switch (tier) {
    case WALL_REINFORCED:
        /* A bright armoured top edge and a slow, heavy pulse. */
        return (row == 0 ? 1.35f : 0.9f) + 0.08f * SDL_sinf(t * 1.6f);
    case WALL_PHASE: {
        /* Bands of light rolling sideways through the wall. pow sharpens
         * the sine's crest into a narrow band. */
        float wave = 0.5f + 0.5f * SDL_sinf(p.x * 0.02f + p.y * 0.06f - t * 2.6f);
        return 0.65f + 0.75f * wave * wave * wave * wave;
    }
    case WALL_AEGIS: {
        /* A honeycomb: brighter along the edges of hexagons 24 units
         * across. A hex grid is two offset rectangular grids; the nearer
         * centre of the two decides where in its hexagon the cell is. */
        const float sx = 42.0f, sy = 42.0f * 0.866f * 2.0f;
        Vec2 a = vec2(SDL_fmodf(p.x + 4000.0f, sx) - sx * 0.5f, SDL_fmodf(p.y + 4000.0f, sy) - sy * 0.5f);
        Vec2 c = vec2(SDL_fmodf(p.x + 4000.0f + sx * 0.5f, sx) - sx * 0.5f,
                      SDL_fmodf(p.y + 4000.0f + sy * 0.5f, sy) - sy * 0.5f);
        float d = SDL_min(vec2_length(a), vec2_length(c)) / (sx * 0.5f);   /* 0 centre .. ~1 edge */
        return 0.75f + 0.6f * clampf((d - 0.72f) * 4.0f, 0.0f, 1.0f) + 0.06f * SDL_sinf(t * 2.0f);
    }
    default:
        /* The Grid: the original slow shimmer running along the wall. */
        return 0.85f + 0.15f * SDL_sinf(t * 4.8f + p.x * 0.03f);
    }
}

enum { CRACK_ROW = 26 };

void barriers_draw(const Barriers *b, Renderer *r, Uint64 tick, float alpha)
{
    const CellWall *cw = &b->cw;
    if (cw->wall_count == 0) return;
    const WallTierInfo *info = barriers_info(b);
    const float hw = BARRIER_SEG_W * 0.5f, hh = BARRIER_SEG_H * 0.5f;
    /* Outline edges sit halfway into the gap, so neighbouring cells'
     * outlines meet and the wall reads as one shape with a glowing rim
     * that follows every notch and hole. */
    const float ex = hw + BARRIER_GAP * 0.5f, ey = hh + BARRIER_GAP * 0.5f;
    const Color crack = { 0.02f, 0.0f, 0.04f, 0.85f };
    /* Sliding walls: the cells hold this tick's position; draw them where
     * they were part-way since the last tick (0 for walls standing still). */
    const float glide = lerpf(b->shift_prev, b->shift, alpha) - b->shift;

    for (int w = 0; w < cw->wall_count; w++) {
        for (int row = 0; row < BARRIER_ROWS; row++) {
            for (int col = 0; col < cw->cols[w]; col++) {
                const CellWallCell *s = &cw->cells[w][row * CELLWALL_MAX_COLS + col];
                if (s->hp <= 0) continue;
                const unsigned h = cell_hash(w, row * CRACK_ROW + col);
                float health = (float)s->hp / (float)SDL_max(cw->max_hp, 1);   /* 1 = fresh */

                /* Colour: from the tier's colour towards its "hurt" colour,
                 * dimmer as it weakens, times the tier's pattern. */
                Color c = {
                    lerpf(info->hurt.r, info->color.r, health),
                    lerpf(info->hurt.g, info->color.g, health),
                    lerpf(info->hurt.b, info->color.b, health),
                    0.5f + 0.5f * health,
                };
                c = color_scale(c, tier_pattern(b->tier, s->pos, row, b->time));

                /* Nearly gone (last hit point of several): it flickers, on
                 * its own rhythm. Reduce flashing: just dimmer. */
                if (s->hp == 1 && cw->max_hp > 1) {
                    bool off = ((tick / 3u + h) % 7u) == 0u || ((tick / 2u + h * 3u) % 11u) == 0u;
                    c = color_scale(c, r->style.reduce_flashing ? 0.7f : (off ? 0.3f : 0.85f));
                }
                if (s->flash > 0.0f) {
                    /* Hit: a white blink (a softer one with reduce flashing). */
                    c = r->style.reduce_flashing ? color_scale(c, 1.3f) : (Color){ 2.0f, 2.0f, 2.0f, 1.0f };
                }

                /* The fill covers the gaps too (a whole grid step), so a
                 * wall reads as one solid block rather than graph paper;
                 * the cells only show where damage has carved them out. */
                Color fill = c;
                fill.a *= 0.4f;   /* see-through inside, so the rim carries the glow */
                renderer_rect(r, vec2(s->pos.x + glide, s->pos.y), BARRIER_STEP_X, BARRIER_STEP_Y, fill);

                /* Rim: only the edges that face an empty cell or the outside. */
                Color rim = color_scale(c, 1.15f);
                Vec2 p = vec2(s->pos.x + glide, s->pos.y);
                if (!cellwall_alive_at(cw, w, row - 1, col)) neon_line(r, vec2(p.x - ex, p.y - ey), vec2(p.x + ex, p.y - ey), 1.6f, rim);
                if (!cellwall_alive_at(cw, w, row + 1, col)) neon_line(r, vec2(p.x - ex, p.y + ey), vec2(p.x + ex, p.y + ey), 1.6f, rim);
                if (!cellwall_alive_at(cw, w, row, col - 1)) neon_line(r, vec2(p.x - ex, p.y - ey), vec2(p.x - ex, p.y + ey), 1.6f, rim);
                if (!cellwall_alive_at(cw, w, row, col + 1)) neon_line(r, vec2(p.x + ex, p.y - ey), vec2(p.x + ex, p.y + ey), 1.6f, rim);

                /* Cracks: one dark line across a cell that has lost a third
                 * of its hit points, two past two thirds. The hash picks the
                 * direction, so the same cell always cracks the same way. */
                if (health <= 0.67f && cw->max_hp > 1) {
                    float flip = (h & 1u) ? 1.0f : -1.0f;
                    neon_line(r, vec2(p.x - hw * 0.8f, p.y - hh * 0.7f * flip), vec2(p.x + hw * 0.6f, p.y + hh * 0.8f * flip), 1.0f, crack);
                    if (health <= 0.34f) {
                        neon_line(r, vec2(p.x + hw * 0.1f, p.y - hh), vec2(p.x - hw * 0.4f * flip, p.y + hh), 1.0f, crack);
                    }
                }
            }
        }
    }
}
