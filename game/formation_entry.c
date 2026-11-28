/* =============================================================================
 * game/formation_entry.c: fly-in entrances and bonus flights
 *
 * Every formation wave flies in along curves (M11) before the march
 * starts, and bonus stages are flights of enemies on fixed curves that
 * cross the screen and leave. Both are cubic Bezier paths flown at a set
 * pace. Split out of formation.c in M14.
 * ============================================================================= */

#include "game/formation.h"
#include "game/formation_internal.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* Fly-in entrances (M11). */
/* ---------------------------------------------------------------------------
 * Bonus stage flights (M11 stage 5)
 * --------------------------------------------------------------------------- */

#define BONUS_PATHS      5
/* The five flight paths, as Bezier control points (start, two pulls, end),
 * for a flight coming from the left. Every point stays above y 680, like
 * the entrances: the flyers never come near the ship. */
static const Vec2 BONUS_PATH[BONUS_PATHS][4] = {
    { { -80.0f, 160.0f }, { 640.0f, 680.0f },  { 1280.0f, 680.0f }, { 2000.0f, 160.0f } },  /* swoop: down and up again */
    { { 360.0f, -80.0f }, { 240.0f, 680.0f },  { 1680.0f, 680.0f }, { 1560.0f, -80.0f } },  /* dip: in from the top, out at the top */
    { { -80.0f, 560.0f }, { 760.0f, -40.0f },  { 1160.0f, 680.0f }, { 2000.0f, 200.0f } },  /* an S across the screen */
    { { -80.0f, 640.0f }, { 560.0f, -60.0f },  { 1360.0f, -60.0f }, { 2000.0f, 640.0f } },  /* a high arch */
    { { -80.0f, 120.0f }, { 1900.0f, 300.0f }, { 20.0f, 560.0f },   { 2000.0f, 520.0f } },  /* a Z: across, back, across */
};
/* Looks for the flights: types that take one hit. */
static const EnemyType BONUS_LOOKS[] = {
    ENEMY_RAY, ENEMY_HEX, ENEMY_SHARD, ENEMY_DIVER, ENEMY_ESCORT, ENEMY_KAMIKAZE, ENEMY_TELEPORTER,
};

/* ---------------------------------------------------------------------------
 * Fly-in entrances (M11)
 * --------------------------------------------------------------------------- */

/* A point on a CUBIC BEZIER curve: it starts at 'a' heading towards 'b',
 * ends at 'd' arriving from the direction of 'c', and t (0..1) runs along
 * it. The four weights add up to 1 for every t, so the point is a blend of
 * the four, and the curve never leaves the shape they outline. */
static Vec2 bezier3(Vec2 a, Vec2 b, Vec2 c, Vec2 d, float t)
{
    float u  = 1.0f - t;
    float wa = u * u * u, wb = 3.0f * u * u * t, wc = 3.0f * u * t * t, wd = t * t * t;
    return vec2(a.x * wa + b.x * wb + c.x * wc + d.x * wd,
                a.y * wa + b.y * wb + c.y * wc + d.y * wd);
}

/* One step along the entry curve. 'dt' is already scaled by the enemy speed. */
void formation_update_entering(Formation *f, Enemy *e, float dt)
{
    if (e->enter_delay > 0.0f) {
        e->enter_delay -= dt;
        if (e->enter_delay > 0.0f) return;     /* still waiting, parked out of reach */
        e->pos = e->prev_pos = e->enter_from;  /* its turn: appear at the start (no streak from the parking spot) */
        return;
    }
    e->enter_t = SDL_min(e->enter_t + dt / e->enter_time, 1.0f);
    /* "Smoothstep": t x t x (3 - 2t) still runs from 0 to 1, but eases in
     * and out. A curve rushes along its first stretch (it heads for a far
     * control point), so easing in tames that (it starts off screen
     * anyway), and easing out settles it into its slot instead of slamming
     * it in. */
    float eased = e->enter_t * e->enter_t * (3.0f - 2.0f * e->enter_t);
    Vec2  slot  = formation_slot_at(f, e, false);   /* read live: a weaving row moves */
    e->pos = bezier3(e->enter_from, e->enter_c1, e->enter_c2, slot, eased);
    if (dt > 0.0f) e->vel = vec2_scale(vec2_sub(e->pos, e->prev_pos), 1.0f / dt);   /* for its heading */
    if (e->enter_t >= 1.0f) {
        e->state = ENEMY_IN_FORMATION;   /* arrived: from now on its slot moves it */
        e->vel   = vec2(0.0f, 0.0f);
    }
}

void formation_bonus(Formation *f, int number, Rng *rng)
{
    formation_clear(f);
    /* The paths in a random order (a "Fisher-Yates" shuffle: swap each
     * place with a random one at or before it), each maybe mirrored. */
    int order[BONUS_PATHS];
    for (int i = 0; i < BONUS_PATHS; i++) order[i] = i;
    for (int i = BONUS_PATHS - 1; i > 0; i--) {
        int j = rng_range(rng, 0, i + 1);
        int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
    }
    /* Later bonus stages fly faster: 3.6 s a curve, 0.2 s less each time, down to 2.4. */
    float time = clampf(tune.bonus_flight_time - tune.bonus_flight_speedup * (float)(number - 1), tune.bonus_flight_time_min, tune.bonus_flight_time);
    enum { LOOKS = sizeof BONUS_LOOKS / sizeof BONUS_LOOKS[0] };
    int first_look = rng_range(rng, 0, LOOKS);

    for (int g = 0; g < BONUS_GROUPS; g++) {
        const Vec2 *path = BONUS_PATH[order[g % BONUS_PATHS]];
        bool mirror = rng_range(rng, 0, 2) == 1;
        EnemyType look = BONUS_LOOKS[(first_look + g) % LOOKS];
        Vec2 pts[4];
        for (int k = 0; k < 4; k++) {
            pts[k] = mirror ? vec2((float)GAME_WIDTH - path[k].x, path[k].y) : path[k];
        }
        for (int m = 0; m < BONUS_GROUP_SIZE; m++) {
            /* The grid slots are free in a bonus stage; the index is only
             * a place in the array here. */
            Enemy *e = &f->enemies[g * BONUS_GROUP_SIZE + m];
            *e = (Enemy){
                .type  = look,
                .state = ENEMY_FLYBY,
                .alive = true,
                .hp    = tune.bonus_flyer_hp,
                .group = g,
                .enter_from = pts[0], .enter_c1 = pts[1], .enter_c2 = pts[2], .enter_to = pts[3],
                .enter_time = time,
                .enter_delay = tune.bonus_start + (float)g * tune.bonus_group_gap + (float)m * tune.bonus_step,
            };
            e->pos = e->prev_pos = vec2(pts[0].x, tune.entry_wait_y);   /* parked out of reach until its turn */
            f->alive_count++;
        }
    }
}

/* One step of a bonus flyer: wait, then along its curve at an even pace,
 * then gone. */
void formation_update_flyby(Formation *f, Enemy *e, float dt)
{
    if (e->enter_delay > 0.0f) {
        e->enter_delay -= dt;
        if (e->enter_delay <= 0.0f) e->pos = e->prev_pos = e->enter_from;   /* its turn: appear at the start */
        return;
    }
    e->enter_t = SDL_min(e->enter_t + dt / e->enter_time, 1.0f);
    e->pos = bezier3(e->enter_from, e->enter_c1, e->enter_c2, e->enter_to, e->enter_t);
    if (dt > 0.0f) e->vel = vec2_scale(vec2_sub(e->pos, e->prev_pos), 1.0f / dt);   /* for its formation_heading (and the bot's aim) */
    if (e->enter_t >= 1.0f) {
        /* Off the screen: gone, unshot. */
        e->alive = false;
        f->alive_count--;
        if (e->group >= 0 && e->group < BONUS_GROUPS) f->flew_off[e->group]++;
    }
}

/* How many enemies of the same GROUP (same 'group' number) fly in before
 * 'e': those whose slots are farther along from where the group comes in
 * ('from_left' true: farther right). The leader goes to the far end, so
 * nobody has to fly past anybody. */
static int entry_rank(const Formation *f, const int *group, int index, bool from_left)
{
    float x = f->enemies[index].local.x;
    int rank = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (i == index || !f->enemies[i].alive || group[i] != group[index]) continue;
        float other = f->enemies[i].local.x;
        if (from_left ? other > x : other < x) rank++;
    }
    return rank;
}

/* Which group each enemy of the grid flies in with, and from which side,
 * for every slot (entry_rank compares neighbours, so all are worked out
 * first). Also returns the top and bottom rows actually used. */
static void entry_groups(const Formation *f, EntryStyle style, int group[FORMATION_MAX], bool from_left[FORMATION_MAX],
                         int *top_out, int *bottom_out)
{
    const float cx = (float)GAME_WIDTH * 0.5f;
    int  top_row = FORMATION_ROWS, bottom_row = -1;   /* the rows actually used */
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (!f->enemies[i].alive) continue;
        top_row    = SDL_min(top_row, i / FORMATION_COLS);
        bottom_row = SDL_max(bottom_row, i / FORMATION_COLS);
    }
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        group[i] = 0;
        from_left[i] = true;
        if (!e->alive) continue;
        int  row  = i / FORMATION_COLS - top_row;           /* 0 = the top row in use */
        bool left_half = formation_slot_at(f, e, false).x < cx;
        switch (style) {
        case ENTRY_SIDES:   /* rows alternate sides; two rows (one per side) at a time */
            from_left[i] = (row % 2 == 0);
            group[i]     = row;
            break;
        case ENTRY_LOOP:    /* each half from its own top corner, row by row */
            from_left[i] = left_half;
            group[i]     = row * 2 + (left_half ? 0 : 1);
            break;
        case ENTRY_CROSS:   /* each half from the OTHER side, row by row */
            from_left[i] = !left_half;
            group[i]     = row * 2 + (left_half ? 0 : 1);
            break;
        default:            /* ENTRY_TOP: no groups, see below */
            break;
        }
    }
    *top_out    = top_row;
    *bottom_out = bottom_row;
}

/* Sets enemy i's entry curve (start and two control points; it ends at its
 * slot) and returns how long it waits before it sets off. */
static float entry_curve(const Formation *f, Enemy *e, int i, EntryStyle style, const int *group, bool from_left,
                         int top_row, int bottom_row)
{
    const float W = (float)GAME_WIDTH, cx = W * 0.5f;
    int   row  = i / FORMATION_COLS - top_row;
    Vec2  slot = formation_slot_at(f, e, false);
    float side = from_left ? -1.0f : 1.0f;            /* -1 = coming from the left */
    float edge = from_left ? -tune.entry_side_offscreen : W + tune.entry_side_offscreen;      /* just off that side */
    float delay;
    /* Every control point stays above ENTRY_LOWEST, so the curve does
     * too (a Bezier curve never leaves the outline of its points): well
     * clear of the walls (820) and the ship. An entrance is a show, not
     * an attack. */
    switch (style) {
    case ENTRY_SIDES:
    {
        int pair = row / 2;   /* whole-number division on purpose: rows 0-1 are pair 0, 2-3 pair 1... */
        delay = (float)pair * tune.entry_group_gap + (float)entry_rank(f, group, i, from_left) * tune.entry_step;
        e->enter_from = vec2(edge, tune.entry_sides_start_y + tune.entry_sides_pair_step * (float)pair);
        e->enter_c1   = vec2(cx + side * tune.entry_sides_dip_x * W, tune.entry_lowest);   /* a dip low across the screen... */
        e->enter_c2   = vec2(slot.x, SDL_min(slot.y + tune.entry_sides_rise, tune.entry_lowest));   /* ...then up into the slot */
        break;
    }
    case ENTRY_LOOP:
        delay = (float)row * tune.entry_group_gap + (float)entry_rank(f, group, i, from_left) * tune.entry_step;
        e->enter_from = vec2(edge, tune.entry_loop_start_y);
        e->enter_c1   = vec2(cx - side * tune.entry_loop_swing * W, tune.entry_lowest);   /* swings out to the far side... */
        e->enter_c2   = vec2(cx + side * tune.entry_loop_back * W, tune.entry_loop_back_y);    /* ...back to its own side, a loop */
        break;
    case ENTRY_CROSS:
        delay = (float)row * tune.entry_group_gap + (float)entry_rank(f, group, i, from_left) * tune.entry_step;
        e->enter_from = vec2(edge, tune.entry_cross_start_y + tune.entry_cross_row_step * (float)row);
        e->enter_c1   = vec2(cx, tune.entry_cross_mid_y);                       /* both streams through the middle */
        e->enter_c2   = vec2(slot.x, SDL_min(slot.y + tune.entry_cross_rise, tune.entry_lowest));
        break;
    default: {          /* ENTRY_TOP: bottom rows first, from the middle column outwards */
        int   rows_used = bottom_row - top_row + 1;
        float from_mid  = SDL_fabsf(slot.x - cx) / (tune.formation_cell_w * tune.entry_top_col_spacing);   /* about one per column */
        float sway      = ((i % 2) == 0 ? 1.0f : -1.0f) * tune.entry_top_sway;
        delay = (float)(rows_used - 1 - row) * tune.entry_top_row_gap + from_mid * tune.entry_step;
        e->enter_from = vec2(slot.x + sway, tune.entry_top_start_y);
        e->enter_c1   = vec2(slot.x + sway * tune.entry_top_sway_pull, slot.y * 0.5f);
        e->enter_c2   = vec2(slot.x - sway, slot.y - tune.entry_top_drop_in);
        break;
    }
    }
    return delay;
}

void formation_begin_entry(Formation *f, EntryStyle style)
{
    if (style == ENTRY_NONE || style >= ENTRY_STYLE_COUNT) return;
    int  group[FORMATION_MAX];
    bool from_left[FORMATION_MAX];
    int  top_row, bottom_row;
    entry_groups(f, style, group, from_left, &top_row, &bottom_row);

    for (int i = 0; i < FORMATION_MAX; i++) {
        Enemy *e = &f->enemies[i];
        if (!e->alive || e->state != ENEMY_IN_FORMATION) continue;
        float delay = entry_curve(f, e, i, style, group, from_left[i], top_row, bottom_row);
        Vec2  slot  = formation_slot_at(f, e, false);
        /* The curve's length is about the length of the line through its
         * four points (a little less: the curve cuts the corners). */
        float length = vec2_length(vec2_sub(e->enter_c1, e->enter_from)) +
                       vec2_length(vec2_sub(e->enter_c2, e->enter_c1)) +
                       vec2_length(vec2_sub(slot, e->enter_c2));
        e->enter_time  = clampf(tune.entry_length_factor * length / tune.entry_speed, tune.entry_time_min, tune.entry_time_max);
        e->state       = ENEMY_ENTERING;
        e->enter_delay = delay + 0.001f;   /* always a little > 0: it appears at the start on its first tick */
        e->enter_t     = 0.0f;
        e->pos = e->prev_pos = vec2(e->enter_from.x, tune.entry_wait_y);
        e->vel = vec2(0.0f, 0.0f);
        f->entering++;
    }
}

void formation_finish_entry(Formation *f)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        Enemy *e = &f->enemies[i];
        if (e->alive && e->state == ENEMY_ENTERING) {
            e->state = ENEMY_IN_FORMATION;
            e->enter_delay = 0.0f;
            e->enter_t = 1.0f;
            e->vel = vec2(0.0f, 0.0f);
        }
    }
    f->entering = 0;
}
