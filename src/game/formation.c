/* =============================================================================
 * game/formation.c: enemy grid movement, firing selection and drawing
 * ============================================================================= */

#include "game/formation.h"
#include "game/wave.h"   /* the full WaveDef */

#include <string.h>
#include "core/config.h"
#include "render/neon.h"

#define CELL_W            (110.0f * WORLD_SCALE)   /* horizontal spacing between enemies */
#define CELL_H             (80.0f * WORLD_SCALE)    /* vertical spacing between rows      */
#define SCREEN_MARGIN      40.0f   /* how close to the screen edge they come */
#define DROP_DISTANCE      (36.0f * WORLD_SCALE)   /* how far they descend at each edge */
#define WEAVE_AMPLITUDE    (CELL_H * 0.4f)  /* how far a weaving row ripples up and down (of the standard spacing) */
#define WEAVE_SPEED         2.4f            /* radians per second                               */
#define WEAVE_STEP          0.7f            /* phase difference between neighbours: the ripple  */
#define DROP_SPEED        260.0f   /* units per second while descending      */

/* Diving (all speeds are scaled by Formation.dive_scale). */
#define DIVE_GRAVITY      900.0f   /* downward acceleration, units/s^2        */
#define DIVE_MAX_FALL     560.0f   /* fastest downward speed                  */
#define DIVE_STEER        4.0f     /* how hard it turns towards target_x      */
#define DIVE_MAX_SIDE     360.0f   /* fastest sideways speed                  */
#define RETURN_SPEED      520.0f   /* flying back to the slot                 */

/* Drones. */
#define DRONE_FALL        125.0f   /* steady downward speed */
#define DRONE_STEER       2.5f     /* how hard it turns towards its target x */
#define DRONE_MAX_SIDE    240.0f

/* Splitlings. */
#define SPLIT_SPEED_X     170.0f
#define SPLIT_SPEED_Y     190.0f

#define HIT_FLASH_TIME    0.18f

/* M11 stage 4 types. */
#define ESCORT_CATCH_UP   900.0f   /* how fast an Escort flies to its place beside its leader */
#define ESCORT_SIDE        (70.0f * WORLD_SCALE)   /* how far beside the leader it flies...   */
#define ESCORT_BACK        (26.0f * WORLD_SCALE)   /* ...and how far behind (above) it        */
#define KAMIKAZE_WINDUP    0.75f   /* seconds it shakes in its slot before it goes          */
#define KAMIKAZE_START   300.0f    /* speed as it leaves...                                 */
#define KAMIKAZE_ACCEL  1500.0f    /* ...speeding up by this much per second...             */
#define KAMIKAZE_MAX     900.0f    /* ...up to this                                         */
#define KAMIKAZE_AIM_Y  1000.0f    /* it aims at the ship's x at about the ship's height    */
#define TELEPORT_WARN      0.7f    /* seconds of shimmer (and a ghost at the new slot) before a jump */
#define TELEPORT_MIN       3.0f    /* seconds between jumps: at least...                    */
#define TELEPORT_MAX       6.0f    /* ...and at most                                        */
#define ELITE_SIZE         1.7f    /* an Elite is this much bigger than a normal enemy      */
#define ELITE_CHARGE       0.5f    /* its core glows for this long before a burst           */

/* Fly-in entrances (M11). */
#define ENTRY_SPEED       1100.0f  /* average speed along the curve, units per second (normal enemy speed) */
#define ENTRY_TIME_MIN    0.9f     /* ...but no curve is quicker than this... */
#define ENTRY_TIME_MAX    2.8f     /* ...or slower than this, in seconds */
#define ENTRY_GROUP_GAP   0.25f    /* between one group (a row, or a pair of rows) setting off and the next */
#define ENTRY_STEP        0.06f    /* between neighbours in the same group: they fly in a line */
#define ENTRY_LOWEST      680.0f   /* the lowest any control point (so any curve) goes */
#define ENTRY_WAIT_Y      (-600.0f) /* where an enemy waits for its turn: high above the screen, out of reach */

static const Color ENEMY_COLORS[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]       = { 0.35f, 1.0f, 0.45f, 1.0f },   /* neon green   */
    [ENEMY_HEX]       = { 1.0f, 0.75f, 0.15f, 1.0f },   /* neon amber   */
    [ENEMY_SHARD]     = { 1.0f, 0.25f, 0.8f, 1.0f },    /* neon magenta */
    [ENEMY_DIVER]     = { 0.25f, 0.55f, 1.0f, 1.0f },   /* electric blue */
    [ENEMY_SHIELDED]  = { 0.7f, 0.4f, 1.0f, 1.0f },     /* violet       */
    [ENEMY_SPLITTER]  = { 1.0f, 0.3f, 0.2f, 1.0f },     /* hot red      */
    [ENEMY_SPLITLING] = { 1.0f, 0.45f, 0.3f, 1.0f },    /* lighter red  */
    [ENEMY_GUNNER]    = { 0.95f, 1.0f, 0.3f, 1.0f },    /* acid yellow  */
    [ENEMY_DRONE]     = { 1.0f, 0.75f, 0.35f, 1.0f },   /* pale amber   */
    [ENEMY_ESCORT]     = { 0.2f, 1.0f, 0.8f, 1.0f },    /* teal         */
    [ENEMY_TELEPORTER] = { 1.0f, 0.45f, 1.0f, 1.0f },   /* orchid pink  */
    [ENEMY_KAMIKAZE]   = { 1.0f, 0.55f, 0.1f, 1.0f },   /* hot orange   */
    [ENEMY_ELITE]      = { 1.0f, 0.2f, 0.45f, 1.0f },   /* crimson      */
};
static const Color SHIELD_COLOR = { 0.3f, 0.9f, 1.0f, 1.0f };

void formation_clear(Formation *f)
{
    memset(f, 0, sizeof *f);   /* every slot dead, alive_count 0 */
    f->dive_scale = 1.0f;
    f->direction  = 1.0f;
    f->origin     = vec2(((float)GAME_WIDTH - (float)(FORMATION_COLS - 1) * CELL_W) * 0.5f, 170.0f);
    f->prev_origin = f->origin;
}

void formation_spawn(Formation *f, const WaveDef *def, float pressure)
{
    memset(f, 0, sizeof *f);   /* also marks every slot dead */
    f->dive_scale = 1.0f;
    int min_col = FORMATION_COLS, max_col = -1;   /* the columns the wave actually uses */
    /* M11 spread: wider spacing for later waves (rows a little more apart
     * too). Never so wide that the widest row can't fit on the screen. */
    float spread = def->spread > 0.0f ? def->spread : 1.0f;
    {
        int widest = 0;
        for (int row = 0; row < FORMATION_ROWS; row++) {
            for (int col = 0; col < FORMATION_COLS; col++) {
                if (def->cells[row][col] != WAVE_EMPTY) widest = SDL_max(widest, col + 1);
            }
        }
        float room = (float)GAME_WIDTH - 2.0f * SCREEN_MARGIN - ENEMY_HIT_W - 40.0f;
        if (widest > 1) spread = SDL_min(spread, room / ((float)(widest - 1) * CELL_W));
        spread = SDL_max(spread, 1.0f);
    }
    const float cell_w = CELL_W * spread, cell_h = CELL_H * (1.0f + (spread - 1.0f) * 0.5f);
    f->cell_w = cell_w;
    f->cell_h = cell_h;
    /* The formation's own random numbers (Teleporter jumps), seeded from
     * the wave itself: the same wave always plays out the same way. */
    rng_seed(&f->rng, (Uint64)(pressure * 1000.0f) * 2654435761u + 17u, 5u);

    for (int row = 0; row < FORMATION_ROWS; row++) {
        for (int col = 0; col < FORMATION_COLS; col++) {
            EnemyType type = def->cells[row][col];
            /* Empty cells (and anything that isn't a grid enemy) stay dead.
             * Every slot keeps its position, so a shape is just a grid
             * with holes in it. */
            if (type < 0 || type >= ENEMY_TYPE_COUNT || type == ENEMY_SPLITLING || type == ENEMY_DRONE) continue;
            /* 2D grid stored in a 1D array: row-major index. */
            Enemy *e = &f->enemies[row * FORMATION_COLS + col];
            e->local = vec2((float)col * cell_w, (float)row * cell_h);
            if (col < min_col) min_col = col;
            if (col > max_col) max_col = col;
            e->type  = type;
            e->state = ENEMY_IN_FORMATION;
            e->hp    = enemy_max_hp(e->type);
            e->alive = true;
            if (type == ENEMY_TELEPORTER) e->timer = rng_float_range(&f->rng, TELEPORT_MIN, TELEPORT_MAX);
            if (type == ENEMY_ELITE)      e->timer = 2.0f + 0.35f * (float)col;   /* the first burst comes a moment after the wave starts */
            f->alive_count++;
        }
    }
    f->grid_count = f->alive_count;

    /* Centre the columns the wave uses (rows are written left-aligned in
     * the data, so a 10-wide wave sits in columns 0-9 of the 14). Later
     * waves start a little lower (up to 2 rows of extra descent). */
    if (max_col < 0) { min_col = 0; max_col = FORMATION_COLS - 1; }   /* an empty wave: any centre will do */
    float used_left = (float)min_col * cell_w, used_w = (float)(max_col - min_col) * cell_w;
    int extra_rows = (int)SDL_roundf(2.0f * pressure);   /* 0, 1 or 2 rows lower */
    f->origin      = vec2(((float)GAME_WIDTH - used_w) * 0.5f - used_left, 170.0f + (float)extra_rows * 30.0f);
    f->prev_origin = f->origin;
    f->direction   = 1.0f;
    f->base_speed  = 70.0f + 100.0f * pressure;   /* 70 on wave 1, ~152 on wave 18, never above 170 */

    /* How each row moves (M11). A sliding row starts where the grid is and
     * goes its own way from there. */
    for (int row = 0; row < FORMATION_ROWS; row++) {
        RowMotion *m = &f->rows[row];
        m->move  = def->row_move[row];
        m->speed = SDL_fabsf(def->row_speed[row]) > 0.0f ? SDL_fabsf(def->row_speed[row]) : 1.0f;
        m->dir   = def->row_speed[row] < 0.0f ? -1.0f : 1.0f;
        m->x     = m->prev_x = f->origin.x;
    }
}

/* The row and column of a GRID enemy, from where it sits in the array.
 * 'e - f->enemies' is POINTER ARITHMETIC: subtracting two pointers into the
 * same array gives how many elements apart they are, i.e. e's index. */
static int enemy_index(const Formation *f, const Enemy *e)
{
    return (int)(e - f->enemies);
}

/* Where grid slot 'index', with offset 'local' from the origin, is this
 * tick (prev = false) or last tick (true). */
static Vec2 slot_xy(const Formation *f, int index, Vec2 local, bool prev)
{
    Vec2 o = prev ? f->prev_origin : f->origin;
    if (index < 0 || index >= FORMATION_MAX) return vec2_add(o, local);   /* spare slots have no row */
    int row = index / FORMATION_COLS, col = index % FORMATION_COLS;
    const RowMotion *m = &f->rows[row];
    float x = o.x, y = o.y;
    if (m->move == ROW_SLIDE) {
        x = prev ? m->prev_x : m->x;
    } else if (m->move == ROW_WEAVE) {
        float t = prev ? f->prev_anim_time : f->anim_time;
        y += WEAVE_AMPLITUDE * SDL_sinf(t * WEAVE_SPEED + (float)col * WEAVE_STEP);
    }
    return vec2(x + local.x, y + local.y);
}

/* The slot of grid enemy 'e' this tick (prev = false) or last tick (true). */
static Vec2 slot_at(const Formation *f, const Enemy *e, bool prev)
{
    return slot_xy(f, enemy_index(f, e), e->local, prev);
}

/* The offset from the origin of the EMPTY grid slot 'index' (a dead enemy's
 * 'local' can't be trusted: the slot may never have been used). */
static Vec2 empty_slot_local(const Formation *f, int index)
{
    int row = index / FORMATION_COLS, col = index % FORMATION_COLS;   /* whole-number division on purpose */
    return vec2((float)col * f->cell_w, (float)row * f->cell_h);
}

/* Finds the left-most and right-most local x of living GRID enemies (their
 * slots count even while they dive, so a returning Diver's slot stays on
 * screen). Results come back through the two pointer parameters, the C way
 * of returning two values. */
/* 'only_row' >= 0 looks at that row alone; 'skip_slides' leaves out the
 * rows that slide on their own (they don't steer the grid). */
static void living_extent(const Formation *f, float *min_x, float *max_x, int only_row, bool skip_slides)
{
    *min_x =  1e9f;   /* '*min_x = ...' writes to the caller's variable */
    *max_x = -1e9f;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        int row = i / FORMATION_COLS;
        if (!e->alive) continue;
        if (only_row >= 0 && row != only_row) continue;
        if (skip_slides && f->rows[row].move == ROW_SLIDE) continue;
        if (e->local.x < *min_x) *min_x = e->local.x;
        if (e->local.x > *max_x) *max_x = e->local.x;
    }
}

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

bool formation_enemy_waiting(const Enemy *e)
{
    return (e->state == ENEMY_ENTERING || e->state == ENEMY_FLYBY) && e->enter_delay > 0.0f;
}

/* One step along the entry curve. 'dt' is already scaled by the enemy speed. */
static void update_entering(Formation *f, Enemy *e, float dt)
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
    Vec2  slot  = slot_at(f, e, false);   /* read live: a weaving row moves */
    e->pos = bezier3(e->enter_from, e->enter_c1, e->enter_c2, slot, eased);
    if (dt > 0.0f) e->vel = vec2_scale(vec2_sub(e->pos, e->prev_pos), 1.0f / dt);   /* for its heading */
    if (e->enter_t >= 1.0f) {
        e->state = ENEMY_IN_FORMATION;   /* arrived: from now on its slot moves it */
        e->vel   = vec2(0.0f, 0.0f);
    }
}

/* ---------------------------------------------------------------------------
 * Bonus stage flights (M11 stage 5)
 * --------------------------------------------------------------------------- */

#define BONUS_START      2.2f    /* seconds before the first flight (the "BONUS STAGE" banner) */
#define BONUS_GROUP_GAP  2.1f    /* between one flight setting off and the next */
#define BONUS_STEP       0.13f   /* between neighbours in a flight */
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
    float time = clampf(3.6f - 0.2f * (float)(number - 1), 2.4f, 3.6f);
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
                .hp    = 1,
                .group = g,
                .enter_from = pts[0], .enter_c1 = pts[1], .enter_c2 = pts[2], .enter_to = pts[3],
                .enter_time = time,
                .enter_delay = BONUS_START + (float)g * BONUS_GROUP_GAP + (float)m * BONUS_STEP,
            };
            e->pos = e->prev_pos = vec2(pts[0].x, ENTRY_WAIT_Y);   /* parked out of reach until its turn */
            f->alive_count++;
        }
    }
}

/* One step of a bonus flyer: wait, then along its curve at an even pace,
 * then gone. */
static void update_flyby(Formation *f, Enemy *e, float dt)
{
    if (e->enter_delay > 0.0f) {
        e->enter_delay -= dt;
        if (e->enter_delay <= 0.0f) e->pos = e->prev_pos = e->enter_from;   /* its turn: appear at the start */
        return;
    }
    e->enter_t = SDL_min(e->enter_t + dt / e->enter_time, 1.0f);
    e->pos = bezier3(e->enter_from, e->enter_c1, e->enter_c2, e->enter_to, e->enter_t);
    if (dt > 0.0f) e->vel = vec2_scale(vec2_sub(e->pos, e->prev_pos), 1.0f / dt);   /* for its heading (and the bot's aim) */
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

void formation_begin_entry(Formation *f, EntryStyle style)
{
    if (style == ENTRY_NONE || style >= ENTRY_STYLE_COUNT) return;
    const float W = (float)GAME_WIDTH, cx = W * 0.5f;

    /* Which group each enemy flies in with, and from which side. Worked
     * out for every slot first, because entry_rank compares neighbours. */
    int  group[FORMATION_MAX];
    bool from_left[FORMATION_MAX];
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
        bool left_half = slot_at(f, e, false).x < cx;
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

    for (int i = 0; i < FORMATION_MAX; i++) {
        Enemy *e = &f->enemies[i];
        if (!e->alive || e->state != ENEMY_IN_FORMATION) continue;
        int   row  = i / FORMATION_COLS - top_row;
        Vec2  slot = slot_at(f, e, false);
        float side = from_left[i] ? -1.0f : 1.0f;            /* -1 = coming from the left */
        float edge = from_left[i] ? -80.0f : W + 80.0f;      /* just off that side */
        float delay;
        /* Every control point stays above ENTRY_LOWEST, so the curve does
         * too (a Bezier curve never leaves the outline of its points): well
         * clear of the walls (820) and the ship. An entrance is a show, not
         * an attack. */
        switch (style) {
        case ENTRY_SIDES:
        {
            int pair = row / 2;   /* whole-number division on purpose: rows 0-1 are pair 0, 2-3 pair 1... */
            delay = (float)pair * ENTRY_GROUP_GAP + (float)entry_rank(f, group, i, from_left[i]) * ENTRY_STEP;
            e->enter_from = vec2(edge, 260.0f + 40.0f * (float)pair);
            e->enter_c1   = vec2(cx + side * 0.25f * W, ENTRY_LOWEST);   /* a dip low across the screen... */
            e->enter_c2   = vec2(slot.x, SDL_min(slot.y + 300.0f, ENTRY_LOWEST));   /* ...then up into the slot */
            break;
        }
        case ENTRY_LOOP:
            delay = (float)row * ENTRY_GROUP_GAP + (float)entry_rank(f, group, i, from_left[i]) * ENTRY_STEP;
            e->enter_from = vec2(edge, 100.0f);
            e->enter_c1   = vec2(cx - side * 0.35f * W, ENTRY_LOWEST);   /* swings out to the far side... */
            e->enter_c2   = vec2(cx + side * 0.40f * W, 640.0f);    /* ...back to its own side, a loop */
            break;
        case ENTRY_CROSS:
            delay = (float)row * ENTRY_GROUP_GAP + (float)entry_rank(f, group, i, from_left[i]) * ENTRY_STEP;
            e->enter_from = vec2(edge, 200.0f + 25.0f * (float)row);
            e->enter_c1   = vec2(cx, 660.0f);                       /* both streams through the middle */
            e->enter_c2   = vec2(slot.x, SDL_min(slot.y + 260.0f, ENTRY_LOWEST));
            break;
        default: {          /* ENTRY_TOP: bottom rows first, from the middle column outwards */
            int   rows_used = bottom_row - top_row + 1;
            float from_mid  = SDL_fabsf(slot.x - cx) / (CELL_W * 1.3f);   /* about one per column */
            float sway      = ((i % 2) == 0 ? 1.0f : -1.0f) * 140.0f;
            delay = (float)(rows_used - 1 - row) * 0.16f + from_mid * ENTRY_STEP;
            e->enter_from = vec2(slot.x + sway, -80.0f);
            e->enter_c1   = vec2(slot.x + sway * 1.5f, slot.y * 0.5f);
            e->enter_c2   = vec2(slot.x - sway, slot.y - 80.0f);
            break;
        }
        }
        /* The curve's length is about the length of the line through its
         * four points (a little less: the curve cuts the corners). */
        float length = vec2_length(vec2_sub(e->enter_c1, e->enter_from)) +
                       vec2_length(vec2_sub(e->enter_c2, e->enter_c1)) +
                       vec2_length(vec2_sub(slot, e->enter_c2));
        e->enter_time  = clampf(0.8f * length / ENTRY_SPEED, ENTRY_TIME_MIN, ENTRY_TIME_MAX);
        e->state       = ENEMY_ENTERING;
        e->enter_delay = delay + 0.001f;   /* always a little > 0: it appears at the start on its first tick */
        e->enter_t     = 0.0f;
        e->pos = e->prev_pos = vec2(e->enter_from.x, ENTRY_WAIT_Y);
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

/* Off the bottom of the screen: reappear above it and fly home. */
static void go_home_if_off_bottom(Enemy *e)
{
    if (e->pos.y > (float)GAME_HEIGHT + 60.0f) {
        e->pos.y    = -60.0f;
        e->prev_pos = e->pos;   /* no interpolation across the jump */
        e->state    = ENEMY_RETURNING;
        e->leader   = 0;
    }
}

/* A Kamikaze (M11): first it shakes in its slot (the warning), then it
 * picks where the ship is and flies at it in a straight line, faster and
 * faster. The World blows it up when it reaches the ground. */
static void update_kamikaze(Formation *f, Enemy *e, float dt)
{
    float s = f->dive_scale;
    if (e->timer > 0.0f) {
        e->timer -= dt;
        Vec2 slot = slot_at(f, e, false);
        float shake = 4.0f * SDL_sinf(f->anim_time * 60.0f);   /* a fast jitter */
        e->pos = vec2(slot.x + shake, slot.y);
        if (e->timer <= 0.0f) {
            /* Lock on: the direction to the ship, as a unit vector. */
            Vec2  to  = vec2_sub(vec2(f->drone_target_x, KAMIKAZE_AIM_Y), e->pos);
            float len = SDL_max(vec2_length(to), 1.0f);
            e->vel = vec2_scale(to, KAMIKAZE_START * s / len);
        }
        return;
    }
    float speed = vec2_length(e->vel);
    if (speed < 1.0f) {   /* never: but a zero vector can't be normalised */
        e->vel = vec2(0.0f, KAMIKAZE_START * s);
        speed  = KAMIKAZE_START * s;
    }
    float faster = SDL_min(speed + KAMIKAZE_ACCEL * s * dt, KAMIKAZE_MAX * s);
    e->vel = vec2_scale(e->vel, faster / speed);   /* same direction, new speed */
    e->pos = vec2_add(e->pos, vec2_scale(e->vel, dt));
    go_home_if_off_bottom(e);   /* only without a World (tests): the World grounds it first */
}

/* An Escort (M11) flying beside its leader: it catches up with its place
 * (the leader's position + its offset) and then sticks to it. Returns false
 * if the leader is gone (shot, or back home): the Escort then dives on by
 * itself, at the ship. */
static bool update_escort(Formation *f, Enemy *e, float dt)
{
    const Enemy *lead = &f->enemies[e->leader - 1];   /* 'leader' is 1 + an index: 0 means none */
    if (!lead->alive || lead->state != ENEMY_DIVING) {
        e->leader   = 0;
        e->target_x = f->drone_target_x;
        return false;
    }
    Vec2  want = vec2_add(lead->pos, e->offset);
    Vec2  to   = vec2_sub(want, e->pos);
    float dist = vec2_length(to);
    float step = ESCORT_CATCH_UP * f->dive_scale * dt;
    e->pos = (dist <= step) ? want : vec2_add(e->pos, vec2_scale(to, step / dist));
    if (dt > 0.0f) e->vel = vec2_scale(vec2_sub(e->pos, e->prev_pos), 1.0f / dt);   /* for its heading */
    return true;
}

/* Moves one enemy that's out of its slot, by its state. */
static void update_mover(Formation *f, Enemy *e, float dt, bool moving)
{
    e->prev_pos = e->pos;
    float s = f->dive_scale;

    switch (e->state) {
    case ENEMY_DIVING:
        if (!moving) {               /* player died / wave over: go home */
            e->state  = ENEMY_RETURNING;
            e->leader = 0;
            e->timer  = 0.0f;
            break;
        }
        if (e->type == ENEMY_KAMIKAZE) {
            update_kamikaze(f, e, dt);
            break;
        }
        if (e->type == ENEMY_ESCORT && e->leader > 0) {
            if (update_escort(f, e, dt)) break;   /* false: its leader is gone, it dives on alone (below) */
        }
        /* A falling arc: gravity pulls it down, steering bends it towards
         * target_x. Velocity changes by acceleration x dt, position by
         * velocity x dt: simple "Euler integration". */
        e->vel.y = SDL_min(e->vel.y + DIVE_GRAVITY * s * dt, DIVE_MAX_FALL * s);
        e->vel.x += clampf((e->target_x - e->pos.x) * DIVE_STEER, -700.0f, 700.0f) * s * dt;
        e->vel.x  = clampf(e->vel.x, -DIVE_MAX_SIDE * s, DIVE_MAX_SIDE * s);
        e->pos    = vec2_add(e->pos, vec2_scale(e->vel, dt));
        go_home_if_off_bottom(e);
        break;

    case ENEMY_RETURNING: {
        Vec2  slot = slot_at(f, e, false);   /* where its slot is now */
        Vec2  to   = vec2_sub(slot, e->pos);
        float dist = vec2_length(to);
        float step = RETURN_SPEED * s * dt;
        if (dist <= step) {
            e->state = ENEMY_IN_FORMATION;   /* back in its slot */
        } else {
            e->vel = vec2_scale(to, RETURN_SPEED * s / dist);   /* towards the slot */
            e->pos = vec2_add(e->pos, vec2_scale(e->vel, dt));
        }
        break;
    }

    case ENEMY_FREE:
        if (e->type == ENEMY_DRONE) {
            /* Home in sideways on the ship, falling steadily, with a little weave. */
            float want = (f->drone_target_x - e->pos.x) * DRONE_STEER + 60.0f * SDL_sinf(f->anim_time * 3.0f + e->pos.y * 0.01f);
            e->vel.x += clampf(want - e->vel.x, -600.0f * dt, 600.0f * dt);
            e->vel.x  = clampf(e->vel.x, -DRONE_MAX_SIDE * s, DRONE_MAX_SIDE * s);
            e->vel.y  = DRONE_FALL * s;
        }
        /* Drift down, bouncing off the sides. (The World removes it when
         * it reaches the ground.) */
        e->pos = vec2_add(e->pos, vec2_scale(e->vel, dt));
        if ((e->pos.x < SCREEN_MARGIN && e->vel.x < 0.0f) ||
            (e->pos.x > (float)GAME_WIDTH - SCREEN_MARGIN && e->vel.x > 0.0f)) {
            e->vel.x = -e->vel.x;
        }
        break;

    case ENEMY_ENTERING:
        update_entering(f, e, dt * s);
        break;

    case ENEMY_FLYBY:
        update_flyby(f, e, dt * s);
        break;

    case ENEMY_IN_FORMATION:
        break;
    }
}

/* Picks an empty slot for Teleporter 'from' to jump to: inside the rows
 * and columns the living grid uses (so it never jumps nearer the ground
 * than the lowest row), not wanted by another Teleporter. Returns 1 + its
 * index, or 0 if there is no free slot. */
static int pick_jump_slot(Formation *f, int from)
{
    int top = FORMATION_ROWS, bottom = -1, left = FORMATION_COLS, right = -1;
    bool wanted[FORMATION_MAX] = { false };
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive) continue;
        top    = SDL_min(top, i / FORMATION_COLS);
        bottom = SDL_max(bottom, i / FORMATION_COLS);
        left   = SDL_min(left, i % FORMATION_COLS);
        right  = SDL_max(right, i % FORMATION_COLS);
        if (e->tele_to > 0) wanted[e->tele_to - 1] = true;
    }
    int free_slots[FORMATION_MAX];
    int n = 0;
    for (int row = top; row <= bottom; row++) {
        for (int col = left; col <= right; col++) {
            int i = row * FORMATION_COLS + col;
            if (i != from && !f->enemies[i].alive && !wanted[i]) free_slots[n++] = i;
        }
    }
    return n > 0 ? 1 + free_slots[rng_range(&f->rng, 0, n)] : 0;
}

/* Teleporters (M11): every few seconds each one picks an empty slot,
 * shimmers there and at home for TELEPORT_WARN seconds, then jumps. The
 * jump MOVES the enemy to another element of the array (its index is its
 * slot), so the struct is copied and the old element marked dead.
 * alive_count doesn't change: it's the same enemy. */
static void update_teleporters(Formation *f, float dt)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        Enemy *e = &f->enemies[i];
        if (!e->alive || e->type != ENEMY_TELEPORTER || e->state != ENEMY_IN_FORMATION) continue;
        e->timer -= dt;
        if (e->tele_to == 0 && e->timer <= TELEPORT_WARN) {
            e->tele_to = pick_jump_slot(f, i);
            if (e->tele_to == 0) e->timer = TELEPORT_WARN + 1.0f;   /* nowhere to go: try again in a second */
            continue;
        }
        if (e->tele_to == 0 || e->timer > 0.0f) continue;

        int   to   = e->tele_to - 1;
        Vec2  from = slot_at(f, e, false);
        Enemy moved = *e;                      /* a copy of the whole struct */
        moved.local     = empty_slot_local(f, to);
        moved.tele_to   = 0;
        moved.timer     = rng_float_range(&f->rng, TELEPORT_MIN, TELEPORT_MAX);
        moved.hit_flash = 0.0f;
        f->enemies[to] = moved;                /* ...copied into its new slot */
        e->alive   = false;                    /* the old slot is empty now */
        e->tele_to = 0;
        if (f->jumps < 4) {
            f->jump_from[f->jumps] = from;
            f->jump_to[f->jumps]   = slot_at(f, &f->enemies[to], false);
            f->jumps++;
        }
        /* If 'to' is further along than 'i', the loop reaches it again
         * this tick, but its fresh timer stops it jumping twice. */
    }
}

void formation_update(Formation *f, float dt, bool moving)
{
    f->prev_origin    = f->origin;
    f->prev_anim_time = f->anim_time;
    f->anim_time     += dt;
    for (int r = 0; r < FORMATION_ROWS; r++) f->rows[r].prev_x = f->rows[r].x;

    int grid_alive = 0;
    f->entering = 0;
    for (int g = 0; g < BONUS_GROUPS; g++) f->flew_off[g] = 0;
    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        Enemy *e = &f->enemies[i];
        if (!e->alive) continue;
        e->hit_flash = SDL_max(e->hit_flash - dt, 0.0f);
        if (f->frozen && e->state != ENEMY_ENTERING && e->state != ENEMY_FLYBY) {
            e->prev_pos = e->pos;   /* frozen: stays put (and isn't smeared between ticks) */
        } else if (e->state != ENEMY_IN_FORMATION) {
            update_mover(f, e, dt, moving);
        }
        if (e->state == ENEMY_ENTERING) f->entering++;   /* counted AFTER its move: it may just have arrived */
        if (i < FORMATION_MAX && e->state != ENEMY_FLYBY) grid_alive++;   /* bonus flyers aren't the grid */
    }

    /* The grid holds still until everyone has flown in, so nobody chases
     * a moving slot. */
    f->jumps = 0;
    if (!moving || f->frozen || grid_alive == 0 || f->entering > 0) {
        return;
    }
    update_teleporters(f, dt);

    /* Fewer enemies = faster. With 1 left it moves at 2.8x base speed.
     * Measured against the wave's own starting count, so a small shape
     * starts at the normal speed too. */
    float killed_fraction = 1.0f - (float)grid_alive / (float)SDL_max(f->grid_count, 1);
    float speed = f->base_speed * (1.0f + 1.8f * killed_fraction);
    float half_w = ENEMY_HIT_W * 0.5f;
    float min_x, max_x;

    /* Sliding rows (M11) go their own way all the time, even while the
     * grid drops, each bouncing off the screen edges by itself. */
    for (int r = 0; r < FORMATION_ROWS; r++) {
        RowMotion *m = &f->rows[r];
        if (m->move != ROW_SLIDE) continue;
        living_extent(f, &min_x, &max_x, r, false);
        if (min_x > max_x) continue;   /* nobody left in this row */
        m->x += m->dir * speed * m->speed * dt;
        float left = m->x + min_x - half_w, right = m->x + max_x + half_w;
        if (m->dir > 0.0f && right > (float)GAME_WIDTH - SCREEN_MARGIN) {
            m->x  -= right - ((float)GAME_WIDTH - SCREEN_MARGIN);
            m->dir = -1.0f;
        } else if (m->dir < 0.0f && left < SCREEN_MARGIN) {
            m->x  += SCREEN_MARGIN - left;
            m->dir = 1.0f;
        }
    }

    if (f->drop_remaining > 0.0f) {
        /* Descending smoothly instead of jumping. */
        float step = SDL_min(f->drop_remaining, DROP_SPEED * dt);
        f->origin.y       += step;
        f->drop_remaining -= step;
        return;
    }

    f->origin.x += f->direction * speed * dt;

    /* The grid turns (and drops) at the edges by the rows that move with
     * it. If EVERY row slides, the grid still marches invisibly with all of
     * them as if they were grid rows, so the wave still comes down. */
    living_extent(f, &min_x, &max_x, -1, true);   /* pass ADDRESSES so the function can fill them */
    if (min_x > max_x) living_extent(f, &min_x, &max_x, -1, false);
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
    if (e->state != ENEMY_IN_FORMATION) {
        return e->pos;
    }
    return slot_at(f, e, false);
}

Vec2 formation_enemy_prev_pos(const Formation *f, const Enemy *e)
{
    if (e->state != ENEMY_IN_FORMATION) {
        return e->prev_pos;
    }
    return slot_at(f, e, true);
}

bool formation_hit(Formation *f, Enemy *e)
{
    if (!e->alive) return false;
    e->hp--;
    if (e->hp <= 0) {
        formation_kill(f, e);
        return true;
    }
    e->hit_flash = HIT_FLASH_TIME;
    return false;
}

void formation_kill(Formation *f, Enemy *e)
{
    if (!e->alive) return;
    e->alive = false;
    f->alive_count--;
}

bool enemy_dives(EnemyType type)
{
    return type == ENEMY_DIVER || type == ENEMY_ESCORT || type == ENEMY_KAMIKAZE;
}

/* Takes grid enemy 'e' out of its slot to fly (it keeps its own position
 * from now on, starting where its slot is). */
static void leave_slot(Formation *f, Enemy *e)
{
    e->pos      = formation_enemy_pos(f, e);   /* still IN_FORMATION here: its slot */
    e->prev_pos = slot_at(f, e, true);         /* where it was drawn last tick */
    e->state    = ENEMY_DIVING;
}

/* Up to two Escorts in formation nearest to 'lead' (they must be close:
 * within three slots) join it as wingmen, one each side. */
static void recruit_escorts(Formation *f, Enemy *lead)
{
    Vec2  lead_pos = formation_enemy_pos(f, lead);
    float sides[2] = { -1.0f, 1.0f };
    for (int k = 0; k < 2; k++) {
        Enemy *best = NULL;
        float  best_d = 3.2f * f->cell_w;
        for (int i = 0; i < FORMATION_MAX; i++) {
            Enemy *e = &f->enemies[i];
            if (!e->alive || e == lead || e->type != ENEMY_ESCORT || e->state != ENEMY_IN_FORMATION) continue;
            float d = vec2_length(vec2_sub(slot_at(f, e, false), lead_pos));
            if (d < best_d) { best = e; best_d = d; }
        }
        if (best == NULL) return;
        leave_slot(f, best);
        best->leader = enemy_index(f, lead) + 1;
        best->offset = vec2(sides[k] * ESCORT_SIDE, -ESCORT_BACK);
        best->bombs  = 1;   /* one shot on the way down */
        best->bomb_timer = 0.4f * (float)k;   /* the two don't fire together */
    }
}

Enemy *formation_launch_diver(Formation *f, Rng *rng, float target_x)
{
    /* Collect the candidates' indices first, then pick one at random: every
     * eligible Diver or Kamikaze gets the same chance. Escorts only lead
     * when there's nobody else. */
    int candidates[FORMATION_MAX];
    int n = 0;
    for (int pass = 0; pass < 2 && n == 0; pass++) {
        for (int i = 0; i < FORMATION_MAX; i++) {
            const Enemy *e = &f->enemies[i];
            if (!e->alive || e->state != ENEMY_IN_FORMATION) continue;
            bool leads = (pass == 0) ? (e->type == ENEMY_DIVER || e->type == ENEMY_KAMIKAZE)
                                     : (e->type == ENEMY_ESCORT);
            if (leads) candidates[n++] = i;
        }
    }
    if (n == 0) return NULL;

    Enemy *e = &f->enemies[candidates[rng_range(rng, 0, n)]];
    leave_slot(f, e);
    e->target_x = target_x;
    e->leader   = 0;
    if (e->type == ENEMY_KAMIKAZE) {
        e->timer = KAMIKAZE_WINDUP;   /* shakes first; picks its line when it goes */
        e->vel   = vec2(0.0f, 0.0f);
        return e;
    }
    if (e->type == ENEMY_ESCORT) e->bombs = 1;   /* an Escort leading: still one shot */
    recruit_escorts(f, e);
    /* Start with a little hop up and outwards, away from the centre, before
     * gravity takes over: the classic "peel off" look. */
    float side  = (e->pos.x < (float)GAME_WIDTH * 0.5f) ? -1.0f : 1.0f;
    e->vel      = vec2(side * 160.0f * f->dive_scale, -260.0f * f->dive_scale);
    return e;
}

int formation_diving_count(const Formation *f)
{
    /* Wingmen don't count: they come with their leader. */
    int n = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        if (e->alive && e->leader == 0 && (e->state == ENEMY_DIVING || e->state == ENEMY_RETURNING)) n++;
    }
    return n;
}

int formation_escort_count(const Formation *f, const Enemy *leader)
{
    int want = enemy_index(f, leader) + 1, n = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        if (e->alive && e->type == ENEMY_ESCORT && e->state == ENEMY_DIVING && e->leader == want) n++;
    }
    return n;
}

void formation_send_home(Formation *f, Enemy *e)
{
    (void)f;   /* not needed today; kept so all formation_* calls look alike */
    e->pos        = vec2(e->pos.x, -60.0f);
    e->prev_pos   = e->pos;   /* no interpolation across the jump */
    e->vel        = vec2(0.0f, 0.0f);
    e->state      = ENEMY_RETURNING;
    e->bombs      = 0;
    e->leader     = 0;
    e->timer      = 0.0f;
    e->hit_flash  = 0.0f;
}

int formation_split(Formation *f, Vec2 pos, Enemy *out[2])
{
    int made = 0;
    for (int i = FORMATION_MAX; i < FORMATION_CAPACITY && made < 2; i++) {
        Enemy *e = &f->enemies[i];
        if (e->alive) continue;
        float side = (made == 0) ? -1.0f : 1.0f;
        /* A compound literal: build a whole Enemy and copy it into the slot.
         * Fields not named become zero. */
        *e = (Enemy){
            .type     = ENEMY_SPLITLING,
            .state    = ENEMY_FREE,
            .alive    = true,
            .hp       = enemy_max_hp(ENEMY_SPLITLING),
            .pos      = vec2(pos.x + side * 14.0f * WORLD_SCALE, pos.y),
            .vel      = vec2(side * SPLIT_SPEED_X, SPLIT_SPEED_Y),
        };
        e->prev_pos = e->pos;
        f->alive_count++;
        out[made++] = e;
    }
    return made;
}

Enemy *formation_add_drone(Formation *f, Vec2 pos)
{
    for (int i = FORMATION_MAX; i < FORMATION_CAPACITY; i++) {
        Enemy *e = &f->enemies[i];
        if (e->alive) continue;
        *e = (Enemy){
            .type  = ENEMY_DRONE,
            .state = ENEMY_FREE,
            .alive = true,
            .hp    = enemy_max_hp(ENEMY_DRONE),
            .pos   = pos,
            .vel   = vec2(0.0f, DRONE_FALL * f->dive_scale),
        };
        e->prev_pos = e->pos;
        f->alive_count++;
        return e;
    }
    return NULL;
}

int formation_drone_count(const Formation *f)
{
    int n = 0;
    for (int i = FORMATION_MAX; i < FORMATION_CAPACITY; i++) {
        n += (f->enemies[i].alive && f->enemies[i].type == ENEMY_DRONE) ? 1 : 0;
    }
    return n;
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
            if (e->alive && e->state == ENEMY_IN_FORMATION) return e;
        }
    }
    return NULL;
}

float formation_lowest_y(const Formation *f)
{
    float lowest = -1e9f;   /* the lowest slot centre (weaving rows dip below their line) */
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive || e->state != ENEMY_IN_FORMATION) continue;
        lowest = SDL_max(lowest, slot_at(f, e, false).y);
    }
    return lowest + ENEMY_HIT_H * 0.5f;
}

Vec2 enemy_hit_size(EnemyType type)
{
    if (type == ENEMY_SPLITLING) return vec2(34.0f * WORLD_SCALE, 28.0f * WORLD_SCALE);
    if (type == ENEMY_DRONE)     return vec2(40.0f * WORLD_SCALE, 30.0f * WORLD_SCALE);
    if (type == ENEMY_ELITE)     return vec2(ENEMY_HIT_W * ELITE_SIZE, ENEMY_HIT_H * ELITE_SIZE);
    return vec2(ENEMY_HIT_W, ENEMY_HIT_H);
}

int enemy_max_hp(EnemyType type)
{
    if (type == ENEMY_SHIELDED) return 3;
    if (type == ENEMY_ELITE)    return 10;
    return 1;
}

/* The points for a type, before any bonus. */
static int base_score(EnemyType type)
{
    /* A switch over an enum: with -Wall the compiler warns if we forget a case. */
    switch (type) {
    case ENEMY_RAY:       return 10;
    case ENEMY_HEX:       return 20;
    case ENEMY_SHARD:     return 30;
    case ENEMY_DIVER:     return 25;
    case ENEMY_SHIELDED:  return 40;
    case ENEMY_SPLITTER:  return 30;
    case ENEMY_SPLITLING: return 15;
    case ENEMY_GUNNER:    return 35;
    case ENEMY_DRONE:     return 20;
    case ENEMY_ESCORT:     return 30;
    case ENEMY_TELEPORTER: return 40;
    case ENEMY_KAMIKAZE:   return 35;
    case ENEMY_ELITE:      return 300;
    case ENEMY_TYPE_COUNT: break;
    }
    return 0;
}

int enemy_score(EnemyType type, EnemyState state)
{
    int points = base_score(type);
    /* Double for a Diver, Escort or Kamikaze caught mid-dive, and (M11) for
     * anything shot while it is still flying in: a reward for getting stuck
     * in early. */
    if ((enemy_dives(type) && state == ENEMY_DIVING) || state == ENEMY_ENTERING) points *= 2;
    return points;
}

Color enemy_color(EnemyType type)
{
    return ENEMY_COLORS[type];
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

/* Rotates 'count' points by 'angle' radians around (0, 0), from 'in' into
 * 'out'. Used for enemies that turn while they fly. */
static void rotate_points(const Vec2 *in, Vec2 *out, int count, float angle)
{
    float c = SDL_cosf(angle), s = SDL_sinf(angle);
    for (int i = 0; i < count; i++) {
        out[i] = vec2(in[i].x * c - in[i].y * s, in[i].x * s + in[i].y * c);
    }
}

/* Diver: a dart pointing down (along +y), turned by 'angle' while diving. */
static void draw_diver(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 26.0f }, { 14.0f, -4.0f }, { 28.0f, -18.0f }, { 8.0f, -12.0f },
        { 0.0f, -20.0f }, { -8.0f, -12.0f }, { -28.0f, -18.0f }, { -14.0f, -4.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 3.0f, c);
    /* Engine glow at the back, flickering. */
    Vec2 back[1];
    rotate_points((const Vec2[]){ { 0.0f, -14.0f } }, back, 1, angle);
    float flicker = 5.0f + 2.0f * SDL_sinf(t * 23.0f);
    renderer_rect(r, vec2_add(p, back[0]), flicker, flicker, c);
}

/* The Shielded's ring, whose segments show the hits left: hp 3 = full
 * ring, hp 2 = every other segment, hp 1 = none. Shared by the vector shape
 * and the sprite (the sprite is only the body; the ring must change). */
static void draw_shield_ring(Renderer *r, Vec2 p, float t, int hp)
{
    enum { RING_N = 12 };
    float pulse = 0.75f + 0.25f * SDL_sinf(t * 4.0f);
    Color ring = color_scale(SHIELD_COLOR, pulse);
    for (int i = 0; i < RING_N; i++) {
        bool show = (hp >= 3) || (hp == 2 && (i % 2) == 0);
        if (!show) continue;
        float a0 = (float)i * 2.0f * SDL_PI_F / (float)RING_N - t * 0.5f;
        float a1 = a0 + 2.0f * SDL_PI_F / (float)RING_N * 0.75f;   /* small gap between segments */
        neon_line(r, vec2(p.x + 30.0f * SDL_cosf(a0), p.y + 24.0f * SDL_sinf(a0)),
                     vec2(p.x + 30.0f * SDL_cosf(a1), p.y + 24.0f * SDL_sinf(a1)), 2.5f, ring);
    }
}

/* Shielded: a small octagon core inside its shield ring. */
static void draw_shielded(Renderer *r, Vec2 p, float t, int hp, Color c)
{
    enum { CORE_N = 8 };
    Vec2 core[CORE_N];
    for (int i = 0; i < CORE_N; i++) {
        float a = (float)i * 2.0f * SDL_PI_F / (float)CORE_N + t * 0.8f;
        core[i] = vec2(15.0f * SDL_cosf(a), 15.0f * SDL_sinf(a));
    }
    neon_poly(r, core, CORE_N, p, 3.0f, c);
    renderer_rect(r, p, 6.0f, 6.0f, c);
    draw_shield_ring(r, p, t, hp);
}

/* Splitter: two triangles tip to tip with a crack line between them. */
static void draw_splitter(Renderer *r, Vec2 p, float t, Color c)
{
    float gap = 2.0f + 2.0f * SDL_sinf(t * 7.0f);   /* the halves strain apart */
    const Vec2 left[3]  = { { -gap, 0.0f }, { -28.0f - gap, -18.0f }, { -28.0f - gap, 18.0f } };
    const Vec2 right[3] = { { gap, 0.0f }, { 28.0f + gap, -18.0f }, { 28.0f + gap, 18.0f } };
    neon_poly(r, left, 3, p, 3.0f, c);
    neon_poly(r, right, 3, p, 3.0f, c);
    neon_line(r, vec2(p.x, p.y - 16.0f), vec2(p.x, p.y + 16.0f), 2.0f, color_scale(c, 0.6f));
}

/* Splitling: a small spinning triangle. */
static void draw_splitling(Renderer *r, Vec2 p, float t, Color c)
{
    static const Vec2 SHAPE[3] = { { 0.0f, -14.0f }, { 13.0f, 9.0f }, { -13.0f, 9.0f } };
    Vec2 pts[3];
    rotate_points(SHAPE, pts, 3, t * 6.0f);
    neon_poly(r, pts, 3, p, 2.5f, c);
}

/* Gunner: a turret body with a cannon pointing down that recoils. */
static void draw_gunner(Renderer *r, Vec2 p, float t, Color c)
{
    static const Vec2 BODY[] = {
        { -26.0f, -14.0f }, { 26.0f, -14.0f }, { 18.0f, 8.0f }, { -18.0f, 8.0f },
    };
    neon_poly(r, BODY, 4, p, 3.0f, c);
    float recoil = 3.0f * SDL_sinf(t * 9.0f);
    neon_line(r, vec2(p.x, p.y + 8.0f), vec2(p.x, p.y + 24.0f + recoil), 4.0f, c);
    neon_line(r, vec2(p.x - 26.0f, p.y - 14.0f), vec2(p.x - 32.0f, p.y - 22.0f), 2.5f, c);
    neon_line(r, vec2(p.x + 26.0f, p.y - 14.0f), vec2(p.x + 32.0f, p.y - 22.0f), 2.5f, c);
    renderer_rect(r, vec2(p.x, p.y - 4.0f), 8.0f, 8.0f, c);
}

/* Drone: a small chevron pointing down, turned to where it's flying, with a
 * blinking eye. (Since the M11 art round drones also have a sprite.) */
static void draw_drone(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 16.0f }, { 20.0f, -10.0f }, { 8.0f, -6.0f }, { 0.0f, -14.0f }, { -8.0f, -6.0f }, { -20.0f, -10.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 2.5f, c);
    float blink = ((int)(t * 4.0f) % 2 == 0) ? 6.0f : 3.0f;
    renderer_rect(r, p, blink, blink, color_scale(c, 1.5f));
}

/* Escort (M11): a swept-back chevron with a pod on each wing tip, turned to
 * where it flies. */
static void draw_escort(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 20.0f }, { 26.0f, -8.0f }, { 22.0f, -16.0f }, { 0.0f, -4.0f },
        { -22.0f, -16.0f }, { -26.0f, -8.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 3.0f, c);
    Vec2 pods[2];
    rotate_points((const Vec2[]){ { 28.0f, -14.0f }, { -28.0f, -14.0f } }, pods, 2, angle);
    float blink = 5.0f + 1.5f * SDL_sinf(t * 8.0f);
    renderer_rect(r, vec2_add(p, pods[0]), blink, blink, c);
    renderer_rect(r, vec2_add(p, pods[1]), blink, blink, c);
}

/* Teleporter (M11): three arcs turning round a small diamond. */
static void draw_teleporter(Renderer *r, Vec2 p, float t, Color c)
{
    for (int k = 0; k < 3; k++) {
        float a0 = t * 2.2f + (float)k * 2.0f * SDL_PI_F / 3.0f;
        for (int s = 0; s < 4; s++) {   /* each arc in 4 short straight pieces */
            float u0 = a0 + (float)s * 0.3f, u1 = u0 + 0.3f;
            neon_line(r, vec2(p.x + 26.0f * SDL_cosf(u0), p.y + 22.0f * SDL_sinf(u0)),
                         vec2(p.x + 26.0f * SDL_cosf(u1), p.y + 22.0f * SDL_sinf(u1)), 2.5f, c);
        }
    }
    static const Vec2 CORE[] = { { 0.0f, -10.0f }, { 8.0f, 0.0f }, { 0.0f, 10.0f }, { -8.0f, 0.0f } };
    neon_poly(r, CORE, 4, p, 2.5f, c);
}

/* Kamikaze (M11): an arrowhead pointing down with a flickering flame at the
 * back, turned to where it flies. */
static void draw_kamikaze(Renderer *r, Vec2 p, float t, float angle, Color c)
{
    static const Vec2 SHAPE[] = {
        { 0.0f, 28.0f }, { 18.0f, -6.0f }, { 8.0f, -2.0f }, { 10.0f, -20.0f },
        { -10.0f, -20.0f }, { -8.0f, -2.0f }, { -18.0f, -6.0f },
    };
    enum { N = sizeof SHAPE / sizeof SHAPE[0] };
    Vec2 pts[N];
    rotate_points(SHAPE, pts, N, angle);
    neon_poly(r, pts, N, p, 3.0f, c);
    float flame = 10.0f + 6.0f * SDL_sinf(t * 31.0f);
    Vec2 tail[3];
    rotate_points((const Vec2[]){ { -6.0f, -20.0f }, { 0.0f, -20.0f - flame }, { 6.0f, -20.0f } }, tail, 3, angle);
    neon_line(r, vec2_add(p, tail[0]), vec2_add(p, tail[1]), 2.5f, color_scale(c, 1.3f));
    neon_line(r, vec2_add(p, tail[1]), vec2_add(p, tail[2]), 2.5f, color_scale(c, 1.3f));
}

/* Elite (M11): a big crowned hull with swept wings and a core that glows
 * brighter as it charges a burst ('charge' 0..1). Drawn ELITE_SIZE times
 * bigger than the others. */
static void draw_elite(Renderer *r, Vec2 p, float t, float charge, Color c)
{
    static const Vec2 HULL[] = {
        { 0.0f, 30.0f }, { 22.0f, 14.0f }, { 50.0f, 18.0f }, { 40.0f, -6.0f }, { 26.0f, -4.0f },
        { 30.0f, -26.0f }, { 14.0f, -16.0f }, { 0.0f, -32.0f }, { -14.0f, -16.0f }, { -30.0f, -26.0f },
        { -26.0f, -4.0f }, { -40.0f, -6.0f }, { -50.0f, 18.0f }, { -22.0f, 14.0f },
    };
    enum { N = sizeof HULL / sizeof HULL[0] };
    neon_poly(r, HULL, N, p, 3.5f, c);
    static const Vec2 INNER[] = { { 0.0f, -14.0f }, { 12.0f, 2.0f }, { 0.0f, 16.0f }, { -12.0f, 2.0f } };
    neon_poly(r, INNER, 4, p, 2.5f, c);
    float core = 9.0f + 3.0f * SDL_sinf(t * 4.0f) + 10.0f * charge;
    renderer_rect(r, vec2(p.x, p.y + 2.0f), core, core, color_scale(c, 1.0f + 1.5f * charge));
}

/* The vector shape of any enemy type. 'angle' turns the ones that face
 * where they fly; 'hp' shows on the Shielded's ring; 'charge' (0..1) on the
 * Elite's core. */
static void draw_shape(Renderer *r, EnemyType type, Vec2 p, float t, float angle, int hp, float charge, Color c)
{
    switch (type) {
    case ENEMY_RAY:        draw_ray(r, p, t, c);                 break;
    case ENEMY_HEX:        draw_hex(r, p, t, c);                 break;
    case ENEMY_SHARD:      draw_shard(r, p, t, c);               break;
    case ENEMY_DIVER:      draw_diver(r, p, t, angle, c);        break;
    case ENEMY_SHIELDED:   draw_shielded(r, p, t, hp, c);        break;
    case ENEMY_SPLITTER:   draw_splitter(r, p, t, c);            break;
    case ENEMY_SPLITLING:  draw_splitling(r, p, t, c);           break;
    case ENEMY_GUNNER:     draw_gunner(r, p, t, c);              break;
    case ENEMY_DRONE:      draw_drone(r, p, t, angle, c);        break;
    case ENEMY_ESCORT:     draw_escort(r, p, t, angle, c);       break;
    case ENEMY_TELEPORTER: draw_teleporter(r, p, t, c);          break;
    case ENEMY_KAMIKAZE:   draw_kamikaze(r, p, t, angle, c);     break;
    case ENEMY_ELITE:      draw_elite(r, p, t, charge, c);       break;
    case ENEMY_TYPE_COUNT: break;
    }
}

void formation_draw_icon(Renderer *r, EnemyType type, Vec2 p, float size, float t)
{
    if (type < 0 || type >= ENEMY_TYPE_COUNT) return;
    renderer_set_scale(r, p, size);
    draw_shape(r, type, p, t, 0.0f, enemy_max_hp(type), 0.0f, ENEMY_COLORS[type]);
    renderer_reset_scale(r);
}

/* ---------------------------------------------------------------------------
 * Drawing with sprites (generated images). The images are still, so a bit
 * of code-driven motion stands in for the vector shapes' animation:
 * Rays flap (squash and stretch), Hexes pulse brighter, Shards rock,
 * Divers turn to face where they fly, Splitters strain apart, Splitlings
 * spin, Gunners recoil, and the Shielded keep their live shield ring.
 * --------------------------------------------------------------------------- */

/* Which image each enemy type uses. ART_COUNT would mean "no sprite"
 * (drawn as its vector shape). */
static const ArtId ENEMY_ART[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]       = ART_RAY,
    [ENEMY_HEX]       = ART_HEX,
    [ENEMY_SHARD]     = ART_SHARD,
    [ENEMY_DIVER]     = ART_DIVER,
    [ENEMY_SHIELDED]  = ART_SHIELDED,
    [ENEMY_SPLITTER]  = ART_SPLITTER,
    [ENEMY_SPLITLING] = ART_SPLITLING,
    [ENEMY_GUNNER]    = ART_GUNNER,
    [ENEMY_DRONE]      = ART_DRONE,   /* M11 art round */
    [ENEMY_ESCORT]     = ART_ESCORT,
    [ENEMY_TELEPORTER] = ART_TELEPORTER,
    [ENEMY_KAMIKAZE]   = ART_KAMIKAZE,
    [ENEMY_ELITE]      = ART_ELITE,
};

ArtId enemy_art(EnemyType type)
{
    return (type >= 0 && type < ENEMY_TYPE_COUNT) ? ENEMY_ART[type] : ART_COUNT;
}

/* On-screen width of each enemy sprite in logical units (the hitbox is
 * ENEMY_HIT_W x ENEMY_HIT_H and doesn't change). The height follows from
 * the image's proportions. */
static const float ENEMY_SPRITE_WIDTH[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]   = 88.0f,
    [ENEMY_HEX]   = 74.0f,
    [ENEMY_SHARD] = 78.0f,
    [ENEMY_DIVER]     = 64.0f,
    [ENEMY_SHIELDED]  = 50.0f,   /* the body; the ring (60 wide) goes round it */
    [ENEMY_SPLITTER]  = 64.0f,
    [ENEMY_SPLITLING] = 22.0f,   /* a tall diamond: about 39 high */
    [ENEMY_GUNNER]    = 44.0f,   /* the long cannon makes it about 67 high */
    [ENEMY_DRONE]      = 44.0f,  /* M11 art round */
    [ENEMY_ESCORT]     = 62.0f,  /* about 67 high */
    [ENEMY_TELEPORTER] = 58.0f,  /* round */
    [ENEMY_KAMIKAZE]   = 34.0f,  /* tall and thin: about 60 high */
    [ENEMY_ELITE]      = 100.0f, /* about 96 high; its hit box is 102 x 75 */
};
/* Sprites are multiplied by this (HDR) so their bright lines bloom like
 * the vector outlines do. */
#define ENEMY_SPRITE_GLOW 1.3f

/* The angle a flying enemy faces: 0 = straight down (+y). atan2 gives the
 * angle of the velocity vector; the shape points along +y, hence the
 * swapped arguments and minus sign. */
static float heading(const Enemy *e)
{
    if (e->state != ENEMY_DIVING && e->state != ENEMY_RETURNING && e->state != ENEMY_ENTERING &&
        e->state != ENEMY_FLYBY && e->type != ENEMY_DRONE) return 0.0f;
    if (e->type == ENEMY_KAMIKAZE && e->state == ENEMY_DIVING && e->timer > 0.0f) return 0.0f;   /* still shaking in place */
    if (e->vel.x == 0.0f && e->vel.y == 0.0f) return 0.0f;
    return -SDL_atan2f(e->vel.x, e->vel.y);
}

/* 'e' is borrowed, read-only (const): only its type, hp, heading and hit
 * flash are used. 'p' is where to draw it this frame (interpolated).
 * 'charge' (0..1) brightens an Elite before a burst; 'a' is the opacity (a
 * Teleporter about to jump flickers). */
static void draw_enemy_sprite(Renderer *r, const Texture *tex, const Enemy *e, Vec2 p, float t, float charge, float a)
{
    EnemyType type = e->type;
    float w = ENEMY_SPRITE_WIDTH[type];
    /* Keep the image's own proportions: height = width x (rows / columns). */
    float h = w * (float)tex->height / (float)tex->width;
    float angle = 0.0f;
    float glow  = ENEMY_SPRITE_GLOW;

    switch (type) {
    case ENEMY_RAY: {
        float flap = SDL_sinf(t * 6.0f);
        w *= 1.0f + 0.08f * flap;   /* wings spread...      */
        h *= 1.0f - 0.06f * flap;   /* ...as the body flattens */
        break;
    }
    case ENEMY_HEX:
        glow *= 0.85f + 0.2f * SDL_sinf(t * 5.0f);   /* its core is very bright already */
        break;
    case ENEMY_SHARD:
        angle = 0.12f * SDL_sinf(t * 3.0f);   /* radians: about +/- 7 degrees */
        break;
    case ENEMY_DIVER:
        angle = heading(e);                   /* the image points down, like angle 0 */
        break;
    case ENEMY_SPLITTER:
        w *= 1.0f + 0.06f * SDL_sinf(t * 7.0f);   /* the halves strain apart */
        break;
    case ENEMY_SPLITLING:
        angle = t * 6.0f;                     /* spins as it falls */
        break;
    case ENEMY_GUNNER:
        p.y += 2.0f * SDL_sinf(t * 9.0f);     /* recoil ('p' is our own copy) */
        break;
    case ENEMY_ESCORT:      /* M11: these point down and turn to where they fly */
    case ENEMY_KAMIKAZE:
    case ENEMY_DRONE:
        angle = heading(e);
        break;
    case ENEMY_TELEPORTER:
        angle = t * 1.5f;                     /* its broken ring turns */
        break;
    case ENEMY_ELITE:
        glow *= 1.0f + 1.2f * charge;         /* charging a burst: the honest warning */
        break;
    default:
        break;
    }
    if (e->hit_flash > 0.0f) {
        glow *= r->style.reduce_flashing ? 1.3f : 2.0f;   /* just hit: white-hot (softer with reduce flashing) */
    }
    Color tint = { glow, glow, glow, a };
    renderer_sprite(r, tex, p, w, h, angle, tint);
    if (type == ENEMY_SHIELDED) draw_shield_ring(r, p, t, e->hp);
}

/* M12: the soft glows and flight trails under the enemies, all drawn in
 * ONE pass before any sprite: they all use the soft dot texture, so they
 * batch into a single draw run. (Interleaved with the sprites, every enemy
 * switched texture twice and a big wave could hit the renderer's run limit.) */
static void draw_enemy_glows(const Formation *f, Renderer *r, const Art *art, float alpha)
{
    const Texture *dot = art_dot(art);
    if (dot == NULL) return;
    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive || formation_enemy_waiting(e)) continue;
        float t = f->anim_time + (float)i * 0.37f;
        Vec2  p;
        if (e->state == ENEMY_IN_FORMATION) {
            p = vec2_lerp(slot_at(f, e, true), slot_at(f, e, false), alpha);
            p.y += 3.0f * SDL_sinf(t * 2.0f);
        } else {
            p = vec2_lerp(e->prev_pos, e->pos, alpha);
        }
        Color c = { 1.0f, 1.0f, 1.0f, 1.0f };
        if (e->type == ENEMY_TELEPORTER && e->tele_to > 0) {
            float fast = r->style.reduce_flashing ? 8.0f : 40.0f;
            c.a = 0.35f + 0.65f * SDL_fabsf(SDL_sinf(t * fast));
        }
        renderer_set_scale(r, p, WORLD_SCALE);
        /* M12: a soft neon glow under every enemy in its own colour,
         * breathing slowly; and a short fading trail behind any that are
         * flying (diving, flying in, returning, bonus flyers, Splitlings). */
        {
            Color base = ENEMY_COLORS[e->type];
            float breathe = 0.10f + 0.04f * SDL_sinf(t * 1.7f);
            float glow_size = (e->type == ENEMY_ELITE ? 190.0f : 110.0f);
            renderer_sprite(r, dot, p, glow_size, glow_size * 0.8f, 0.0f, color_with_alpha(base, breathe * c.a));
            bool flying = e->state != ENEMY_IN_FORMATION;
            float speed = vec2_length(e->vel);
            if (flying && speed > 40.0f) {
                Vec2 back = vec2_scale(e->vel, -1.0f / speed);   /* a unit vector pointing back along the path */
                for (int k = 1; k <= 6; k++) {
                    float frac = (float)k / 6.0f;
                    Vec2  q = vec2_add(p, vec2_scale(back, (12.0f + SDL_min(speed, 900.0f) * 0.045f) * (float)k));
                    float sz = 22.0f * (1.0f - frac * 0.7f);
                    renderer_sprite(r, dot, q, sz, sz, 0.0f, color_with_alpha(base, 0.35f * (1.0f - frac) * c.a));
                }
            }
        }

        renderer_reset_scale(r);
    }
}

void formation_draw(const Formation *f, Renderer *r, const Art *art, float alpha)
{
    draw_enemy_glows(f, r, art, alpha);

    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        const Enemy *e = &f->enemies[i];
        if (!e->alive || formation_enemy_waiting(e)) continue;   /* waiting for its turn to fly in: not on screen yet */

        /* Each enemy gets its own animation phase (from its index), so they
         * don't all move in perfect unison. */
        float t = f->anim_time + (float)i * 0.37f;
        Vec2  p;
        if (e->state == ENEMY_IN_FORMATION) {
            p = vec2_lerp(slot_at(f, e, true), slot_at(f, e, false), alpha);
            p.y += 3.0f * SDL_sinf(t * 2.0f);   /* gentle bob */
        } else {
            p = vec2_lerp(e->prev_pos, e->pos, alpha);
        }

        /* Just hit: drawn white-hot for a moment. */
        Color c = ENEMY_COLORS[e->type];
        if (e->hit_flash > 0.0f) {
            /* Reduce flashing: a little brighter in its own colour, not white. */
            c = r->style.reduce_flashing ? color_scale(c, 1.3f) : (Color){ 2.0f, 2.0f, 2.0f, 1.0f };
        }

        /* Drawn at design size, shrunk to WORLD_SCALE around its own centre. */
        renderer_set_scale(r, p, WORLD_SCALE);

        float charge = 0.0f;
        if (e->type == ENEMY_ELITE && e->state == ENEMY_IN_FORMATION) {
            charge = clampf(1.0f - e->timer / ELITE_CHARGE, 0.0f, 1.0f);   /* 0 until the last ELITE_CHARGE seconds */
        }
        if (e->type == ENEMY_TELEPORTER && e->tele_to > 0) {
            /* About to jump: it flickers (a soft shimmer with reduce flashing). */
            float fast = r->style.reduce_flashing ? 8.0f : 40.0f;
            c = color_with_alpha(c, 0.35f + 0.65f * SDL_fabsf(SDL_sinf(t * fast)));
        }

        /* A sprite if there is one for this type, else the vector shape.
         * Either way the extras below (ghost ring, health bar) are drawn. */
        const Texture *tex = art_get(art, ENEMY_ART[e->type]);
        if (tex != NULL) {
            draw_enemy_sprite(r, tex, e, p, t, charge, c.a);
        } else {
            draw_shape(r, e->type, p, t, heading(e), e->hp, charge, c);
        }
        renderer_reset_scale(r);

        if (e->type == ENEMY_TELEPORTER && e->tele_to > 0) {
            /* A ghost ring at the slot it's about to jump to, closing in. */
            int   to    = e->tele_to - 1;
            Vec2  ghost = vec2_lerp(slot_xy(f, to, empty_slot_local(f, to), true),
                                    slot_xy(f, to, empty_slot_local(f, to), false), alpha);
            float close = clampf(e->timer / TELEPORT_WARN, 0.0f, 1.0f);   /* 1 just chosen .. 0 jumping */
            float rad   = (18.0f + 26.0f * close) * WORLD_SCALE;
            Color gc    = color_with_alpha(ENEMY_COLORS[ENEMY_TELEPORTER], 0.3f + 0.5f * (1.0f - close));
            enum { GHOST_N = 10 };
            Vec2 ring[GHOST_N];
            for (int k = 0; k < GHOST_N; k++) {
                float a = (float)k * 2.0f * SDL_PI_F / (float)GHOST_N + t;
                ring[k] = vec2(rad * SDL_cosf(a), rad * 0.85f * SDL_sinf(a));
            }
            neon_poly(r, ring, GHOST_N, ghost, 2.0f, gc);
        }
        if (e->type == ENEMY_ELITE && e->hp < enemy_max_hp(ENEMY_ELITE)) {
            /* Its health bar, just above it, once it's been hurt. */
            float w  = ENEMY_HIT_W * ELITE_SIZE, y = p.y - ENEMY_HIT_H * ELITE_SIZE * 0.5f - 10.0f;
            float hp = (float)e->hp / (float)enemy_max_hp(ENEMY_ELITE);
            renderer_rect(r, vec2(p.x, y), w, 5.0f, (Color){ 0.25f, 0.05f, 0.1f, 0.8f });
            renderer_rect(r, vec2(p.x - w * 0.5f * (1.0f - hp), y), w * hp, 5.0f, color_scale(ENEMY_COLORS[ENEMY_ELITE], 1.4f));
        }
    }
}
