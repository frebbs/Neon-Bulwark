/* =============================================================================
 * game/formation.c: the invader formation (see formation.h)
 *
 * The grid of enemies: spawning a wave into it, where each slot is on
 * screen, the march (side to side, drop at the edges, rows that slide or
 * weave on their own), hits and kills, Splitter children and drones, and
 * the queries the World asks (who shoots, how low is the lowest).
 * M14 split the rest out:
 *   formation_entry.c  fly-in entrances and the bonus stage's flights
 *   formation_dive.c   enemies out of their slots: dives, escorts,
 *                      Kamikazes, teleports
 *   formation_draw.c   vector shapes, sprites and glows
 *   enemy.c            per-type data: size, hit points, score, colour, art
 * ============================================================================= */

#include "game/formation.h"
#include "game/wave.h"   /* the full WaveDef */
#include <string.h>
#include "game/formation_internal.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

#define WEAVE_AMPLITUDE    (tune.formation_cell_h * 0.4f)  /* how far a weaving row ripples up and down (of the standard spacing) */
/* Splitlings. */
#define HIT_FLASH_TIME    0.18f

void formation_clear(Formation *f)
{
    memset(f, 0, sizeof *f);   /* every slot dead, alive_count 0 */
    f->dive_scale = 1.0f;
    f->direction  = 1.0f;
    f->origin     = vec2(((float)GAME_WIDTH - (float)(FORMATION_COLS - 1) * tune.formation_cell_w) * 0.5f, tune.formation_top_y);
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
        float room = (float)GAME_WIDTH - 2.0f * tune.formation_screen_margin - tune.enemy_hit_w - tune.formation_fit_slack;
        if (widest > 1) spread = SDL_min(spread, room / ((float)(widest - 1) * tune.formation_cell_w));
        spread = SDL_max(spread, 1.0f);
    }
    const float cell_w = tune.formation_cell_w * spread, cell_h = tune.formation_cell_h * (1.0f + (spread - 1.0f) * 0.5f);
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
            if (type == ENEMY_TELEPORTER) e->timer = rng_float_range(&f->rng, tune.teleport_min, tune.teleport_max);
            if (type == ENEMY_ELITE)      e->timer = tune.elite_first_burst + tune.elite_first_burst_step * (float)col;   /* the first burst comes a moment after the wave starts */
            f->alive_count++;
        }
    }
    f->grid_count = f->alive_count;

    /* Centre the columns the wave uses (rows are written left-aligned in
     * the data, so a 10-wide wave sits in columns 0-9 of the 14). Later
     * waves start a little lower (up to 2 rows of extra descent). */
    if (max_col < 0) { min_col = 0; max_col = FORMATION_COLS - 1; }   /* an empty wave: any centre will do */
    float used_left = (float)min_col * cell_w, used_w = (float)(max_col - min_col) * cell_w;
    int extra_rows = (int)SDL_roundf(tune.formation_extra_rows_max * pressure);   /* 0, 1 or 2 rows lower */
    f->origin      = vec2(((float)GAME_WIDTH - used_w) * 0.5f - used_left, tune.formation_top_y + (float)extra_rows * tune.formation_extra_row_drop);
    f->prev_origin = f->origin;
    f->direction   = 1.0f;
    f->base_speed  = tune.formation_base_speed + tune.formation_pressure_speed * pressure;   /* 70 on wave 1, ~152 on wave 18, never above 170 */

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
int formation_enemy_index(const Formation *f, const Enemy *e)
{
    return (int)(e - f->enemies);
}

/* Where grid slot 'index', with offset 'local' from the origin, is this
 * tick (prev = false) or last tick (true). */
Vec2 formation_slot_xy(const Formation *f, int index, Vec2 local, bool prev)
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
        y += WEAVE_AMPLITUDE * SDL_sinf(t * tune.formation_weave_speed + (float)col * tune.formation_weave_step);
    }
    return vec2(x + local.x, y + local.y);
}

/* The slot of grid enemy 'e' this tick (prev = false) or last tick (true). */
Vec2 formation_slot_at(const Formation *f, const Enemy *e, bool prev)
{
    return formation_slot_xy(f, formation_enemy_index(f, e), e->local, prev);
}

/* The offset from the origin of the EMPTY grid slot 'index' (a dead enemy's
 * 'local' can't be trusted: the slot may never have been used). */
Vec2 formation_empty_slot_local(const Formation *f, int index)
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

bool formation_enemy_waiting(const Enemy *e)
{
    return (e->state == ENEMY_ENTERING || e->state == ENEMY_FLYBY) && e->enter_delay > 0.0f;
}

/* Sliding rows (M11) go their own way all the time, even while the grid
 * drops, each bouncing off the screen edges by itself. */
static void update_slide_rows(Formation *f, float speed, float dt)
{
    const float half_w = tune.enemy_hit_w * 0.5f;
    float min_x, max_x;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        RowMotion *m = &f->rows[r];
        if (m->move != ROW_SLIDE) continue;
        living_extent(f, &min_x, &max_x, r, false);
        if (min_x > max_x) continue;   /* nobody left in this row */
        m->x += m->dir * speed * m->speed * dt;
        float left = m->x + min_x - half_w, right = m->x + max_x + half_w;
        if (m->dir > 0.0f && right > (float)GAME_WIDTH - tune.formation_screen_margin) {
            m->x  -= right - ((float)GAME_WIDTH - tune.formation_screen_margin);
            m->dir = -1.0f;
        } else if (m->dir < 0.0f && left < tune.formation_screen_margin) {
            m->x  += tune.formation_screen_margin - left;
            m->dir = 1.0f;
        }
    }
}

/* The grid's own march: across, then down (smoothly) at each edge. */
static void march_grid(Formation *f, float speed, float dt)
{
    const float half_w = tune.enemy_hit_w * 0.5f;
    float min_x, max_x;
    if (f->drop_remaining > 0.0f) {
        /* Descending smoothly instead of jumping. */
        float step = SDL_min(f->drop_remaining, tune.formation_drop_speed * dt);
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

    if (f->direction > 0.0f && right > (float)GAME_WIDTH - tune.formation_screen_margin) {
        f->origin.x      -= right - ((float)GAME_WIDTH - tune.formation_screen_margin);  /* don't overshoot */
        f->direction      = -1.0f;
        f->drop_remaining = tune.formation_drop_distance;
    } else if (f->direction < 0.0f && left < tune.formation_screen_margin) {
        f->origin.x      += tune.formation_screen_margin - left;
        f->direction      = 1.0f;
        f->drop_remaining = tune.formation_drop_distance;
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
            formation_update_mover(f, e, dt, moving);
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
    formation_update_teleporters(f, dt);

    /* Fewer enemies = faster. With 1 left it moves at 2.8x base speed.
     * Measured against the wave's own starting count, so a small shape
     * starts at the normal speed too. */
    float killed_fraction = 1.0f - (float)grid_alive / (float)SDL_max(f->grid_count, 1);
    float speed = f->base_speed * (1.0f + tune.formation_speedup * killed_fraction);
    update_slide_rows(f, speed, dt);
    march_grid(f, speed, dt);
}

Vec2 formation_enemy_pos(const Formation *f, const Enemy *e)
{
    if (e->state != ENEMY_IN_FORMATION) {
        return e->pos;
    }
    return formation_slot_at(f, e, false);
}

Vec2 formation_enemy_prev_pos(const Formation *f, const Enemy *e)
{
    if (e->state != ENEMY_IN_FORMATION) {
        return e->prev_pos;
    }
    return formation_slot_at(f, e, true);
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
            .pos      = vec2(pos.x + side * tune.splitling_spawn_offset * WORLD_SCALE, pos.y),
            .vel      = vec2(side * tune.splitling_speed_x, tune.splitling_speed_y),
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
            .vel   = vec2(0.0f, tune.enemy_drone_fall * f->dive_scale),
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
        lowest = SDL_max(lowest, formation_slot_at(f, e, false).y);
    }
    return lowest + tune.enemy_hit_h * 0.5f;
}
