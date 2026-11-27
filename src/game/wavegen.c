/* =============================================================================
 * game/wavegen.c: the procedural wave generator (see wavegen.h)
 * ============================================================================= */

#include "game/wavegen.h"

#include "core/rng.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* ---------------------------------------------------------------------------
 * Shapes (M11: formulas, so they fit any grid size from 10 x 5 to 14 x 7).
 * Each says whether cell (r, c) of a W x H grid has an enemy. 'd' is the
 * distance of the column from the centre (half-cells when W is even), 'e'
 * its distance from the nearer edge. They match the hand-drawn 10 x 5
 * shapes of M8 at that size.
 * --------------------------------------------------------------------------- */
typedef bool (*ShapeFn)(int r, int c, int w, int h);   /* a pointer to a function */

static float col_dist(int c, int w)  { return SDL_fabsf((float)c - (float)(w - 1) * 0.5f); }
static int   edge_dist(int c, int w) { return SDL_min(c, w - 1 - c); }

static bool shape_full(int r, int c, int w, int h)    { (void)r; (void)c; (void)w; (void)h; return true; }
static bool shape_chevron(int r, int c, int w, int h) { (void)h; int e = edge_dist(c, w); return e >= SDL_max(0, r - 2) && e <= r; }
static bool shape_diamond(int r, int c, int w, int h)
{
    float cx = (float)(w - 1) * 0.5f, cy = (float)(h - 1) * 0.5f;
    return col_dist(c, w) / (cx + 0.5f) + SDL_fabsf((float)r - cy) / (cy + 0.5f) <= 1.0f;
}
static bool shape_arrow(int r, int c, int w, int h)
{
    float d = col_dist(c, w), half = (float)w * 0.5f;
    if (r < h - 2) return d <= 1.5f + (float)r * (half - 1.5f) / (float)SDL_max(h - 3, 1);   /* the head widens */
    if (r == h - 2) return true;                      /* a full row (M11: no notches, they read as gaps) */
    return d >= half - 1.5f;                          /* the two legs */
}
static bool shape_checker(int r, int c, int w, int h) { (void)w; (void)h; return (r + c) % 2 == 0; }
static bool shape_twin(int r, int c, int w, int h)    { (void)r; (void)h; return col_dist(c, w) > 1.0f; }
static bool shape_pillars(int r, int c, int w, int h) { (void)r; (void)h; return edge_dist(c, w) % 4 < 2; }
static bool shape_frame(int r, int c, int w, int h)   { return r == 0 || r == h - 1 || edge_dist(c, w) < 2; }
static bool shape_wings(int r, int c, int w, int h)
{
    float cy = (float)(h - 1) * 0.5f;
    return col_dist(c, w) >= SDL_fabsf((float)r - cy);   /* a gap that narrows towards the middle row */
}

/* M11 shapes for the later, bigger and wider waves. */
static bool shape_hourglass(int r, int c, int w, int h)
{
    float cy = (float)(h - 1) * 0.5f, half = (float)w * 0.5f - 0.5f;
    return col_dist(c, w) <= half * (0.35f + 0.65f * SDL_fabsf((float)r - cy) / SDL_max(cy, 1.0f));
}
static bool shape_cross(int r, int c, int w, int h)   /* an X: both diagonals, about 3 wide */
{
    float v  = (float)r / (float)SDL_max(h - 1, 1);
    float x1 = v * (float)(w - 1), x2 = (1.0f - v) * (float)(w - 1);
    return SDL_fabsf((float)c - x1) <= 1.2f || SDL_fabsf((float)c - x2) <= 1.2f;
}
static bool shape_ring(int r, int c, int w, int h)    /* an oval band, hollow in the middle */
{
    float cx = (float)(w - 1) * 0.5f, cy = (float)(h - 1) * 0.5f;
    float dx = ((float)c - cx) / (cx + 0.5f), dy = ((float)r - cy) / (cy + 0.5f);
    float q  = SDL_sqrtf(dx * dx + dy * dy);
    return q >= 0.5f && q <= 1.05f;
}
static bool shape_zigzag(int r, int c, int w, int h)  /* a band 3 rows tall, zig-zagging across */
{
    (void)w;
    const int period = 4;
    int   phase  = c % (2 * period);
    float centre = (float)SDL_abs(phase - period) * (float)(h - 1) / (float)period;
    return SDL_fabsf((float)r - centre) <= 1.0f;
}
static bool shape_blocks(int r, int c, int w, int h)  /* 2 x 2 blocks with a gap between */
{
    (void)h;
    return edge_dist(c, w) % 3 < 2 && r % 3 < 2;
}

typedef struct Shape {
    const char *name;    /* for logs and tests */
    ShapeFn     has;     /* the formula */
    int         from;    /* the first formation wave (0 = wave 1) it may appear on */
} Shape;

/* Solid shapes first; the ones with holes come later, when the waves are
 * bigger and spread out, so a gap reads as part of the pattern (M11: in a
 * small, tight grid, holes looked like "enemies missing"). */
static const Shape SHAPES[] = {
    { "full",      shape_full,      0 }, { "twin",    shape_twin,    1 }, { "wings",   shape_wings,   1 },
    { "diamond",   shape_diamond,   1 }, { "chevron", shape_chevron, 2 }, { "arrow",   shape_arrow,   2 },
    { "hourglass", shape_hourglass, 3 }, { "pillars", shape_pillars, 4 }, { "cross",   shape_cross,   5 },
    { "ring",      shape_ring,      5 }, { "zigzag",  shape_zigzag,  5 }, { "blocks",  shape_blocks,  6 },
    { "checker",   shape_checker,   6 }, { "frame",   shape_frame,   7 },
};
/* sizeof the whole array / sizeof one element = the number of elements. */
enum { SHAPE_COUNT = sizeof SHAPES / sizeof SHAPES[0] };

/* The types the generator may buy, cheapest first. (Splitlings only come
 * from Splitters, never from the grid.) */
static const EnemyType BUYABLE[] = {
    ENEMY_RAY, ENEMY_HEX, ENEMY_SHARD, ENEMY_DIVER, ENEMY_SPLITTER, ENEMY_GUNNER, ENEMY_SHIELDED,
    ENEMY_ESCORT, ENEMY_KAMIKAZE, ENEMY_TELEPORTER,   /* M11 stage 4 (Elites are placed on their own: step 7) */
};
enum { BUYABLE_COUNT = sizeof BUYABLE / sizeof BUYABLE[0] };

int wavegen_cost(EnemyType type)
{
    switch (type) {
    case ENEMY_RAY:       return 1;
    case ENEMY_HEX:       return tune.wavegen_cost_hex;
    case ENEMY_SHARD:     return tune.wavegen_cost_shard;
    case ENEMY_DIVER:     return tune.wavegen_cost_diver;
    case ENEMY_SPLITTER:  return tune.wavegen_cost_splitter;
    case ENEMY_GUNNER:    return tune.wavegen_cost_gunner;
    case ENEMY_SHIELDED:  return tune.wavegen_cost_shielded;
    case ENEMY_ESCORT:     return tune.wavegen_cost_escort;
    case ENEMY_KAMIKAZE:   return tune.wavegen_cost_kamikaze;
    case ENEMY_TELEPORTER: return tune.wavegen_cost_teleporter;
    case ENEMY_ELITE:       /* placed by step 7, not bought */
    case ENEMY_SPLITLING:   /* only from Splitters */
    case ENEMY_DRONE:       /* only from bosses */
    case ENEMY_TYPE_COUNT: break;
    }
    return 99;   /* never bought */
}

int wavegen_unlock_wave(EnemyType type)
{
    switch (type) {
    case ENEMY_DIVER:    return tune.wavegen_unlock_diver;
    case ENEMY_SHIELDED: return tune.wavegen_unlock_shielded;
    case ENEMY_SPLITTER: return tune.wavegen_unlock_splitter;   /* wave 4 is the first boss */
    case ENEMY_GUNNER:   return tune.wavegen_unlock_gunner;
    case ENEMY_ESCORT:     return tune.wavegen_unlock_escort;    /* M11 stage 4 */
    case ENEMY_TELEPORTER: return tune.wavegen_unlock_teleporter;    /* wave 8 is a boss */
    case ENEMY_KAMIKAZE:   return tune.wavegen_unlock_kamikaze;
    case ENEMY_ELITE:      return tune.wavegen_unlock_elite;
    default:             return 1;
    }
}

Uint64 wavegen_daily_seed(int year, int month, int day)
{
    /* 20261125 for 25 Nov 2026, then scrambled with a large odd constant so
     * neighbouring days get very different seeds. Unsigned maths wraps
     * around on overflow, which is well defined in C. */
    Uint64 date = (Uint64)year * 10000u + (Uint64)month * 100u + (Uint64)day;
    return date * 0x9E3779B97F4A7C15ULL;
}

void wavegen_pick_boss(Uint64 seed, int number, BossType *type, BossVariant *v)
{
    /* The order the new bosses debut in is a SHUFFLE of the five, fixed for
     * the run: its own generator on a stream no wave uses. Fisher-Yates:
     * walk down the list, swapping each item with a random one at or
     * before it; every order is equally likely. */
    BossType order[BOSS_TYPE_COUNT - 1];
    for (int i = 0; i < BOSS_TYPE_COUNT - 1; i++) order[i] = (BossType)(i + 1);   /* all but the Warden */
    Rng rng;
    rng_seed(&rng, seed, 0xB055u);
    for (int i = BOSS_TYPE_COUNT - 2; i > 0; i--) {
        int j = rng_range(&rng, 0, i + 1);
        BossType tmp = order[i];
        order[i] = order[j];
        order[j] = tmp;
    }
    /* Boss 1 is the Warden; bosses 2-6 each new type once, as they are
     * (so every boss is first met in its plain form); after that any type,
     * with a variant three times in four. */
    if (number <= 1) {
        *type = BOSS_WARDEN;
        *v = BOSS_VARIANT_STANDARD;
    } else if (number <= BOSS_TYPE_COUNT) {
        *type = order[number - 2];
        *v = BOSS_VARIANT_STANDARD;
    } else {
        rng_seed(&rng, seed, 0xB055u + (Uint64)number);
        *type = (BossType)rng_range(&rng, 0, BOSS_TYPE_COUNT);
        *v = (rng_float01(&rng) < tune.wavegen_boss_variant_chance) ? (BossVariant)rng_range(&rng, 1, BOSS_VARIANT_COUNT)
                                         : BOSS_VARIANT_STANDARD;
    }
}

/* How many formation waves came before 'wave' (boss waves don't count):
 * wave 1 -> 0, wave 5 -> 3 (waves 1, 2, 3; wave 4 was a boss). */
static int formation_index(int wave)
{
    return (wave - 1) - (wave - 1) / BOSS_WAVE_EVERY;
}

/* Sorts the row types so the most expensive is on top. Only rows that
 * have enemies take part: sorting a type into a row the shape leaves empty
 * would lose it (M11 fix: it lost a new type that had to appear).
 * Insertion sort: fine for 7 items, and easy to follow. */
static void sort_rows_by_cost(EnemyType types[FORMATION_ROWS], const int row_cells[FORMATION_ROWS])
{
    int rows[FORMATION_ROWS], n = 0;   /* the indices of the rows with enemies, top to bottom */
    for (int r = 0; r < FORMATION_ROWS; r++) {
        if (row_cells[r] > 0) rows[n++] = r;
    }
    for (int i = 1; i < n; i++) {
        EnemyType t = types[rows[i]];
        int j = i - 1;
        while (j >= 0 && wavegen_cost(types[rows[j]]) < wavegen_cost(t)) {
            types[rows[j + 1]] = types[rows[j]];   /* shift the cheaper one down a row */
            j--;
        }
        types[rows[j + 1]] = t;
    }
}

WallLayout wavegen_wall_layout(Uint64 seed, int wave)
{
    const int sector = (SDL_max(wave, 1) - 1) / tune.wavegen_sector_waves;
    /* Walk the sectors from the first: each pick is "anything but the
     * last one" (the last + 1 + 0..COUNT-2, wrapped round), so two sectors
     * in a row never look the same. A few hundred steps at most. */
    WallLayout layout = WALL_LAYOUT_STANDARD;
    for (int s = 1; s <= sector; s++) {
        Rng rng;
        rng_seed(&rng, seed, 0x3A11u + (Uint64)s);
        int step = 1 + rng_range(&rng, 0, WALL_LAYOUT_COUNT - 1);
        layout = (WallLayout)(((int)layout + step) % WALL_LAYOUT_COUNT);
    }
    return layout;
}

/* Everything wavegen_build works out on the way, shared by its steps
 * (M14: one function per step instead of one 220-line function). The
 * steps draw from 'rng' in a fixed order, so the same seed and wave always
 * give the same wave: never reorder the step calls. */
typedef struct GenState {
    WaveDef   *out;
    Rng        rng;
    int        wave, f;            /* wave number, and which formation wave it is */
    Difficulty difficulty;
    int        grid_w, grid_h, cells;
    bool       in_shape[FORMATION_ROWS][FORMATION_COLS];
    int        row_cells[FORMATION_ROWS];   /* enemies in each row */
    EnemyType  types[FORMATION_ROWS];       /* each row's type...          */
    EnemyType  second[FORMATION_ROWS];      /* ...and every other enemy's  */
    bool       locked[FORMATION_ROWS];      /* a new type's row: not repainted */
    int        budget, spent;
    bool       has_divers;
} GenState;

/* 1. The size and the shape (M11). The grid grows with the waves: 10 x 5
 * at first, a column wider every second formation wave and a row taller
 * every fourth, up to the full 14 x 7. Wave 1 is always a full grid (an
 * easy start); later waves pick any shape. */
static void gen_shape(GenState *g)
{
    g->grid_w = SDL_min(tune.wavegen_grid_w_start + g->f / tune.wavegen_grid_w_every, FORMATION_COLS);
    g->grid_h = SDL_min(tune.wavegen_grid_h_start + g->f / tune.wavegen_grid_h_every, FORMATION_ROWS);
    /* The shapes unlocked by now are a prefix of the table (it's in order
     * of 'from'), so pick from the first 'open' entries. */
    int open = 0;
    while (open < SHAPE_COUNT && SHAPES[open].from <= g->f) open++;
    const Shape *shape = &SHAPES[(g->wave == 1) ? 0 : rng_range(&g->rng, 0, open)];
    /* Later waves spread out: from the 5th formation wave the spacing
     * grows by 3.5% a wave, up to 1.3x (M11). */
    g->out->spread = 1.0f + SDL_min(tune.wavegen_spread_max, tune.wavegen_spread_step * (float)SDL_max(0, g->f - tune.wavegen_spread_from));
    for (int r = 0; r < g->grid_h; r++) {
        for (int c = 0; c < g->grid_w; c++) {
            g->in_shape[r][c] = shape->has(r, c, g->grid_w, g->grid_h);   /* call through the function pointer */
            if (g->in_shape[r][c]) g->row_cells[r]++;
        }
        g->cells += g->row_cells[r];
    }
}

/* 2. The budget, as an average cost per enemy: 1.3 on the first wave (a
 * few Hexes and Shards among the Rays), +0.3 per formation wave, up to 3.8
 * (mostly tough types, with some cheap ones left for variety), times the
 * difficulty. Shapes with fewer enemies get a little more per enemy, so
 * they aren't simply easier. */
static void gen_budget(GenState *g)
{
    float avg = SDL_min(tune.wavegen_budget_start + tune.wavegen_budget_step * (float)g->f, tune.wavegen_budget_max);
    avg *= difficulty_profile(g->difficulty)->wavegen_budget;
    avg += tune.wavegen_sparse_bonus * (1.0f - (float)g->cells / (float)(g->grid_w * g->grid_h));
    g->budget = (int)(avg * (float)g->cells + 0.5f);
}

/* 3. Everyone starts as a Ray; then buy upgrades. */
static void gen_buy_types(GenState *g)
{
    for (int r = 0; r < FORMATION_ROWS; r++) {
        g->types[r] = ENEMY_RAY;
        g->spent += g->row_cells[r];
    }
    /* A type that is NEW on this wave always appears, in a random row that
     * is then LOCKED, so a later upgrade can't paint over it. */
    for (int i = 0; i < BUYABLE_COUNT; i++) {
        EnemyType t = BUYABLE[i];
        if (t != ENEMY_RAY && wavegen_unlock_wave(t) == g->wave) {
            int r;
            do { r = rng_range(&g->rng, 0, FORMATION_ROWS); } while (g->row_cells[r] == 0 || g->locked[r]);
            g->spent += (wavegen_cost(t) - wavegen_cost(g->types[r])) * g->row_cells[r];
            g->types[r]  = t;
            g->locked[r] = true;
        }
    }
    /* Random upgrades while the budget lasts. A fixed number of tries
     * (rather than "until the budget is spent") guarantees the loop ends. */
    for (int attempt = 0; attempt < 60; attempt++) {
        int r = rng_range(&g->rng, 0, FORMATION_ROWS);
        EnemyType t = BUYABLE[rng_range(&g->rng, 1, BUYABLE_COUNT)];   /* never "buy" a Ray */
        if (g->row_cells[r] == 0 || g->locked[r] || wavegen_unlock_wave(t) > g->wave) continue;
        int extra = (wavegen_cost(t) - wavegen_cost(g->types[r])) * g->row_cells[r];
        if (extra <= 0 || g->spent + extra > g->budget) continue;   /* only upgrades that fit */
        g->types[r] = t;
        g->spent += extra;
    }
}

/* 4. Toughest rows on top. Rows can hold different numbers of enemies (a
 * diamond's middle row is longest), so sorting moves the types, not the
 * shape: the shape stays as drawn.
 * 4b. Mixed rows (M11), from the 4th formation wave: some rows get a
 * second type in every other enemy of the row, bought from what's left of
 * the budget (a cheaper type is a refund). Then the cells are filled in. */
static void gen_fill_rows(GenState *g)
{
    sort_rows_by_cost(g->types, g->row_cells);
    for (int r = 0; r < FORMATION_ROWS; r++) g->second[r] = g->types[r];
    if (g->f >= tune.wavegen_mixed_from) {
        for (int r = 0; r < g->grid_h; r++) {
            if (g->row_cells[r] < tune.wavegen_mixed_min_cells || rng_float01(&g->rng) >= tune.wavegen_mixed_chance) continue;
            EnemyType t = BUYABLE[rng_range(&g->rng, 0, BUYABLE_COUNT)];
            if (t == g->types[r] || wavegen_unlock_wave(t) > g->wave) continue;
            int extra = (wavegen_cost(t) - wavegen_cost(g->types[r])) * (g->row_cells[r] / 2);
            if (g->spent + extra > g->budget) continue;
            g->second[r] = t;
            g->spent += extra;
        }
    }
    for (int r = 0; r < FORMATION_ROWS; r++) {
        int k = 0;   /* counts the enemies along this row: the 1st, 3rd, 5th... keep the row's own type */
        for (int c = 0; c < FORMATION_COLS; c++) {
            if (!g->in_shape[r][c]) continue;
            EnemyType t = (k++ % 2 == 1) ? g->second[r] : g->types[r];
            g->out->cells[r][c] = t;
            if (enemy_dives(t)) g->has_divers = true;   /* Escorts and Kamikazes dive too */
        }
    }
}

/* 4c. Row movement (M11), from wave 3, more likely as the game goes on:
 *   COUNTER  every row slides, neighbours in opposite directions
 *   SPLIT    the top two rows slide against each other, the rest march
 *   WEAVE    one or two rows ripple up and down
 *   MIXED    one fast sliding row and one weaving row
 * Its own random draws come after the cells, so they never change them. */
static void gen_row_moves(GenState *g)
{
    WaveDef *out = g->out;
    if (g->wave < tune.wavegen_row_move_from || rng_float01(&g->rng) >= SDL_min(tune.wavegen_row_move_chance + tune.wavegen_row_move_chance_step * (float)(g->f - 2), tune.wavegen_row_move_chance_max)) return;
    int pattern = rng_range(&g->rng, 0, 4);
    int first = rng_range(&g->rng, 0, 2) == 0 ? -1 : 1;   /* which way the top row starts */
    for (int r = 0; r < g->grid_h; r++) {
        float dir = (r % 2 == 0) ? (float)first : (float)-first;
        if (pattern == 0 || (pattern == 1 && r < 2)) {
            out->row_move[r]  = ROW_SLIDE;
            out->row_speed[r] = dir;
        }
    }
    if (pattern == 2) {
        int a = rng_range(&g->rng, 0, g->grid_h), b = rng_range(&g->rng, 0, g->grid_h);
        out->row_move[a] = ROW_WEAVE;
        out->row_move[b] = ROW_WEAVE;
    } else if (pattern == 3) {
        int a = rng_range(&g->rng, 0, g->grid_h), b = (a + 1 + rng_range(&g->rng, 0, g->grid_h - 1)) % g->grid_h;
        out->row_move[a]  = ROW_SLIDE;
        out->row_speed[a] = tune.wavegen_fast_row_speed * (float)first;
        out->row_move[b]  = ROW_WEAVE;
    }
}

/* 5. Modifiers, from wave 3: one with a chance that grows from 30% to 60%
 * over the waves (more on harder difficulties), and from the 6th
 * formation wave sometimes a second one. */
static void gen_modifiers(GenState *g)
{
    WaveDef *out = g->out;
    if (g->wave < tune.wavegen_mod_from) return;
    float budget_scale = difficulty_profile(g->difficulty)->wavegen_budget;
    float chance = SDL_min(tune.wavegen_mod_chance + tune.wavegen_mod_chance_step * (float)(g->f - 2), tune.wavegen_mod_chance_max) * budget_scale;
    int wanted = 0;
    if (rng_float01(&g->rng) < chance) wanted++;
    if (wanted > 0 && g->f >= tune.wavegen_second_mod_from && rng_float01(&g->rng) < tune.wavegen_second_mod_chance * budget_scale) wanted++;
    /* Walls stage 2: from WAVEGEN_SHIFT_ALWAYS the walls always slide.
     * It counts as one of the (at most two) modifiers. */
    if (g->wave >= tune.wavegen_shift_always) {
        out->modifiers |= WAVE_MOD_SHIFT;
        wanted = SDL_max(wanted, 1);
    }
    /* Random picks; a pick that's already taken, or DIVE STORM in a wave
     * without Divers, is skipped. Bounded tries, so it always ends. */
    for (int tries = 0; tries < 20 && wave_mod_count(out->modifiers) < wanted; tries++) {
        unsigned flag = 1u << rng_range(&g->rng, 0, WAVE_MOD_COUNT);
        if (flag == WAVE_MOD_DIVE_STORM && !g->has_divers) continue;
        /* Sliding walls need walls: never with NO COVER, either way round. */
        if (flag == WAVE_MOD_SHIFT && (g->wave < tune.wavegen_shift_from || (out->modifiers & WAVE_MOD_NO_COVER))) continue;
        if (flag == WAVE_MOD_NO_COVER && (out->modifiers & WAVE_MOD_SHIFT)) continue;
        out->modifiers |= flag;
    }
}

/* 7. Elites (M11 stage 4): always one on the wave they're introduced,
 * after that one on some waves (more often later) and two on some later
 * ones, in the top row, spaced out along it. */
static void gen_elites(GenState *g)
{
    int elite_from = wavegen_unlock_wave(ENEMY_ELITE);
    if (g->wave < elite_from) return;
    int elites = 0;
    if (g->wave == elite_from || rng_float01(&g->rng) < SDL_min(tune.wavegen_elite_chance + tune.wavegen_elite_chance_step * (float)(g->wave - elite_from), tune.wavegen_elite_chance_max)) elites = 1;
    if (elites == 1 && g->f >= tune.wavegen_two_elites_from && rng_float01(&g->rng) < tune.wavegen_two_elites_chance) elites = 2;
    int top = 0;
    while (top < FORMATION_ROWS && g->row_cells[top] == 0) top++;
    if (top >= FORMATION_ROWS || elites == 0) return;
    /* The columns of the top row, then the 1/2 (one Elite) or the 1/4 and
     * 3/4 (two) points along them. */
    int cols[FORMATION_COLS], n = 0;
    for (int c = 0; c < FORMATION_COLS; c++) {
        if (g->in_shape[top][c]) cols[n++] = c;
    }
    if (elites == 1 || n < 4) {
        g->out->cells[top][cols[n / 2]] = ENEMY_ELITE;
    } else {
        g->out->cells[top][cols[n / 4]] = ENEMY_ELITE;
        g->out->cells[top][cols[n - 1 - n / 4]] = ENEMY_ELITE;
    }
}

void wavegen_build(WaveDef *out, Uint64 seed, int wave, Difficulty difficulty)
{
    if (wave < 1) wave = 1;
    /* Start from a clean struct: a compound literal zeroes every field not
     * named (no modifiers, the standard boss). Without it, fields we never
     * write would keep whatever bytes the caller's memory held. Then every
     * cell empty: zero would mean ENEMY_RAY (the first enum value), so a
     * zeroed WaveDef is NOT an empty grid. */
    *out = (WaveDef){ .kind = WAVE_FORMATION };
    for (int r = 0; r < FORMATION_ROWS; r++) {
        for (int c = 0; c < FORMATION_COLS; c++) out->cells[r][c] = WAVE_EMPTY;
    }
    out->layout = wavegen_wall_layout(seed, wave);   /* boss waves have walls too */

    if (wave % BOSS_WAVE_EVERY == 0) {
        out->kind = WAVE_BOSS;
        wavegen_pick_boss(seed, wave / BOSS_WAVE_EVERY, &out->boss_type, &out->boss_variant);
        return;
    }

    /* Our own generator, on the run's seed with the wave number as the
     * STREAM: every wave gets an independent sequence, so wave 7 is the same
     * whether or not you watched waves 1-6 being built. GenState is about
     * 400 bytes: fine on the stack. The {0} zeroes every field. */
    GenState g = { 0 };
    g.out = out;
    g.wave = wave;
    g.f = formation_index(wave);
    g.difficulty = difficulty;
    rng_seed(&g.rng, seed, (Uint64)wave);

    gen_shape(&g);       /* 1 */
    gen_budget(&g);      /* 2 */
    gen_buy_types(&g);   /* 3 */
    gen_fill_rows(&g);   /* 4, 4b */
    gen_row_moves(&g);   /* 4c */
    gen_modifiers(&g);   /* 5 */
    /* 6. How the wave flies in (M11): always from above on wave 1, any
     * style after that. */
    out->entry = (wave == 1) ? ENTRY_TOP : (EntryStyle)rng_range(&g.rng, ENTRY_SIDES, ENTRY_STYLE_COUNT);
    gen_elites(&g);      /* 7 */
    /* 8. A wave event (M11 stage 6): from WAVEGEN_EVENT_FROM, a chance that
     * grows from 25% to 50% of a meteor shower, an EMP or a solar flare. */
    if (wave >= tune.wavegen_event_from && rng_float01(&g.rng) < SDL_min(tune.wavegen_event_chance + tune.wavegen_event_chance_step * (float)(wave - tune.wavegen_event_from), tune.wavegen_event_chance_max)) {
        out->event = (WaveEventType)rng_range(&g.rng, WEVENT_METEORS, WEVENT_COUNT);
    }
}
