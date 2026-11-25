/* =============================================================================
 * game/wavegen.c: the procedural wave generator (see wavegen.h)
 * ============================================================================= */

#include "game/wavegen.h"

#include "core/rng.h"

/* ---------------------------------------------------------------------------
 * Shapes: '#' = a cell with an enemy, '.' = empty. Each is 5 strings of 10
 * characters, top row first. A 'const char *' array: each element points
 * to a string literal, which lives in read-only memory for the whole run.
 * --------------------------------------------------------------------------- */
typedef struct Shape {
    const char *name;               /* for logs and tests */
    const char *rows[FORMATION_ROWS];
} Shape;

static const Shape SHAPES[] = {
    { "full",    { "##########", "##########", "##########", "##########", "##########" } },
    { "chevron", { "#........#", "##......##", "###....###", ".###..###.", "..######.." } },
    { "arrow",   { "...####...", "..######..", ".########.", "###.##.###", "##......##" } },
    { "diamond", { "....##....", "..######..", "##########", "..######..", "....##...." } },
    { "checker", { "#.#.#.#.#.", ".#.#.#.#.#", "#.#.#.#.#.", ".#.#.#.#.#", "#.#.#.#.#." } },
    { "twin",    { "####..####", "####..####", "####..####", "####..####", "####..####" } },
    { "pillars", { "##..##..##", "##..##..##", "##..##..##", "##..##..##", "##..##..##" } },
    { "frame",   { "##########", "##......##", "##......##", "##......##", "##########" } },
    { "wings",   { "###....###", "####..####", "##########", "####..####", "###....###" } },
};
/* sizeof the whole array / sizeof one element = the number of elements. */
enum { SHAPE_COUNT = sizeof SHAPES / sizeof SHAPES[0] };

/* The types the generator may buy, cheapest first. (Splitlings only come
 * from Splitters, never from the grid.) */
static const EnemyType BUYABLE[] = {
    ENEMY_RAY, ENEMY_HEX, ENEMY_SHARD, ENEMY_DIVER, ENEMY_SPLITTER, ENEMY_GUNNER, ENEMY_SHIELDED,
};
enum { BUYABLE_COUNT = sizeof BUYABLE / sizeof BUYABLE[0] };

int wavegen_cost(EnemyType type)
{
    switch (type) {
    case ENEMY_RAY:       return 1;
    case ENEMY_HEX:       return 2;
    case ENEMY_SHARD:     return 3;
    case ENEMY_DIVER:     return 3;
    case ENEMY_SPLITTER:  return 4;
    case ENEMY_GUNNER:    return 5;
    case ENEMY_SHIELDED:  return 5;
    case ENEMY_SPLITLING:   /* only from Splitters */
    case ENEMY_DRONE:       /* only from bosses */
    case ENEMY_TYPE_COUNT: break;
    }
    return 99;   /* never bought */
}

int wavegen_unlock_wave(EnemyType type)
{
    switch (type) {
    case ENEMY_DIVER:    return 2;
    case ENEMY_SHIELDED: return 3;
    case ENEMY_SPLITTER: return 5;   /* wave 4 is the first boss */
    case ENEMY_GUNNER:   return 6;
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
        *v = (rng_float01(&rng) < 0.75f) ? (BossVariant)rng_range(&rng, 1, BOSS_VARIANT_COUNT)
                                         : BOSS_VARIANT_STANDARD;
    }
}

/* How many formation waves came before 'wave' (boss waves don't count):
 * wave 1 -> 0, wave 5 -> 3 (waves 1, 2, 3; wave 4 was a boss). */
static int formation_index(int wave)
{
    return (wave - 1) - (wave - 1) / BOSS_WAVE_EVERY;
}

/* Sorts the 5 row types so the most expensive is on top. Insertion sort:
 * fine for 5 items, and easy to follow. */
static void sort_rows_by_cost(EnemyType types[FORMATION_ROWS])
{
    for (int i = 1; i < FORMATION_ROWS; i++) {
        EnemyType t = types[i];
        int j = i - 1;
        while (j >= 0 && wavegen_cost(types[j]) < wavegen_cost(t)) {
            types[j + 1] = types[j];   /* shift the cheaper one down a row */
            j--;
        }
        types[j + 1] = t;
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
    /* Our own generator, on the run's seed with the wave number as the
     * STREAM: every wave gets an independent sequence, so wave 7 is the same
     * whether or not you watched waves 1-6 being built. */
    Rng rng;
    rng_seed(&rng, seed, (Uint64)wave);

    if (wave % BOSS_WAVE_EVERY == 0) {
        out->kind = WAVE_BOSS;
        wavegen_pick_boss(seed, wave / BOSS_WAVE_EVERY, &out->boss_type, &out->boss_variant);
        return;
    }

    /* 1. The shape. Wave 1 is always the full grid (an easy start); later
     * waves pick any shape. */
    const Shape *shape = &SHAPES[(wave == 1) ? 0 : rng_range(&rng, 0, SHAPE_COUNT)];
    int row_cells[FORMATION_ROWS] = { 0 };   /* enemies in each row */
    int cells = 0;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        for (int c = 0; c < FORMATION_COLS; c++) {
            if (shape->rows[r][c] == '#') row_cells[r]++;
        }
        cells += row_cells[r];
    }

    /* 2. The budget, as an average cost per enemy: 1.3 on the first wave
     * (a few Hexes and Shards among the Rays), +0.3 per formation wave, up
     * to 3.8 (mostly tough types, with some cheap ones left for variety),
     * times the difficulty. Shapes
     * with fewer enemies get a little more per enemy, so they aren't
     * simply easier. */
    int   f   = formation_index(wave);
    float avg = SDL_min(1.3f + 0.3f * (float)f, 3.8f);
    avg *= difficulty_profile(difficulty)->wavegen_budget;
    avg += 0.8f * (1.0f - (float)cells / (float)FORMATION_MAX);
    int budget = (int)(avg * (float)cells + 0.5f);

    /* 3. Everyone starts as a Ray; then buy upgrades. */
    EnemyType types[FORMATION_ROWS];
    int spent = 0;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        types[r] = ENEMY_RAY;
        spent += row_cells[r];
    }

    /* A type that is NEW on this wave always appears, in a random row that
     * is then LOCKED, so a later upgrade can't paint over it. */
    bool locked[FORMATION_ROWS] = { false };
    for (int i = 0; i < BUYABLE_COUNT; i++) {
        EnemyType t = BUYABLE[i];
        if (t != ENEMY_RAY && wavegen_unlock_wave(t) == wave) {
            int r;
            do { r = rng_range(&rng, 0, FORMATION_ROWS); } while (row_cells[r] == 0 || locked[r]);
            spent += (wavegen_cost(t) - wavegen_cost(types[r])) * row_cells[r];
            types[r]  = t;
            locked[r] = true;
        }
    }

    /* Random upgrades while the budget lasts. A fixed number of tries
     * (rather than "until the budget is spent") guarantees the loop ends. */
    for (int attempt = 0; attempt < 60; attempt++) {
        int r = rng_range(&rng, 0, FORMATION_ROWS);
        EnemyType t = BUYABLE[rng_range(&rng, 1, BUYABLE_COUNT)];   /* never "buy" a Ray */
        if (row_cells[r] == 0 || locked[r] || wavegen_unlock_wave(t) > wave) continue;
        int extra = (wavegen_cost(t) - wavegen_cost(types[r])) * row_cells[r];
        if (extra <= 0 || spent + extra > budget) continue;   /* only upgrades that fit */
        types[r] = t;
        spent += extra;
    }

    /* 4. Toughest rows on top. Rows can hold different numbers of enemies
     * (a diamond's middle row is longest), so sorting moves the types, not
     * the shape: the shape stays as drawn. */
    sort_rows_by_cost(types);
    bool has_divers = false;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        if (types[r] == ENEMY_DIVER) has_divers = true;
        for (int c = 0; c < FORMATION_COLS; c++) {
            out->cells[r][c] = (shape->rows[r][c] == '#') ? types[r] : WAVE_EMPTY;
        }
    }

    /* 5. Modifiers, from wave 3: one with a chance that grows from 30% to
     * 60% over the waves (more on harder difficulties), and from the 6th
     * formation wave sometimes a second one. */
    if (wave >= 3) {
        float budget_scale = difficulty_profile(difficulty)->wavegen_budget;
        float chance = SDL_min(0.3f + 0.04f * (float)(f - 2), 0.6f) * budget_scale;
        int wanted = 0;
        if (rng_float01(&rng) < chance) wanted++;
        if (wanted > 0 && f >= 6 && rng_float01(&rng) < 0.3f * budget_scale) wanted++;
        /* Random picks; a pick that's already taken, or DIVE STORM in a wave
         * without Divers, is skipped. Bounded tries, so it always ends. */
        for (int tries = 0; tries < 20 && wave_mod_count(out->modifiers) < wanted; tries++) {
            unsigned flag = 1u << rng_range(&rng, 0, WAVE_MOD_COUNT);
            if (flag == WAVE_MOD_DIVE_STORM && !has_divers) continue;
            out->modifiers |= flag;
        }
    }
}
