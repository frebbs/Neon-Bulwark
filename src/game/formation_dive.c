/* =============================================================================
 * game/formation_dive.c: enemies out of their slots

 * Divers swooping at the ship (with their Escorts), Kamikazes, enemies
 * flying back to their slots, drones, and Teleporters jumping between
 * empty slots. Split out of formation.c in M14.
 * ============================================================================= */

#include "game/formation.h"
#include "game/formation_internal.h"

/* Diving (all speeds are scaled by Formation.dive_scale). */
#define DIVE_GRAVITY      900.0f   /* downward acceleration, units/s^2        */
#define DIVE_MAX_FALL     560.0f   /* fastest downward speed                  */
#define DIVE_STEER        4.0f     /* how hard it turns towards target_x      */
#define DIVE_MAX_SIDE     360.0f   /* fastest sideways speed                  */
#define RETURN_SPEED      520.0f   /* flying back to the slot                 */
#define DRONE_STEER       2.5f     /* how hard it turns towards its target x */
#define DRONE_MAX_SIDE    240.0f
/* M11 stage 4 types. */
#define ESCORT_CATCH_UP   900.0f   /* how fast an Escort flies to its place beside its leader */
#define ESCORT_SIDE        (70.0f * WORLD_SCALE)   /* how far beside the leader it flies...   */
#define ESCORT_BACK        (26.0f * WORLD_SCALE)   /* ...and how far behind (above) it        */
#define KAMIKAZE_WINDUP    0.75f   /* seconds it shakes in its slot before it goes          */
#define KAMIKAZE_START   300.0f    /* speed as it leaves...                                 */
#define KAMIKAZE_ACCEL  1500.0f    /* ...speeding up by this much per second...             */
#define KAMIKAZE_MAX     900.0f    /* ...up to this                                         */
#define KAMIKAZE_AIM_Y  1000.0f    /* it aims at the ship's x at about the ship's height    */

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
        Vec2 slot = formation_slot_at(f, e, false);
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
void formation_update_mover(Formation *f, Enemy *e, float dt, bool moving)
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
        Vec2  slot = formation_slot_at(f, e, false);   /* where its slot is now */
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
        formation_update_entering(f, e, dt * s);
        break;

    case ENEMY_FLYBY:
        formation_update_flyby(f, e, dt * s);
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
    /* Rows with somebody in them: an emptied SLIDING row stops moving, so
     * its slots are stale. */
    bool row_used[FORMATION_ROWS] = { false };
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (f->enemies[i].alive && i != from) row_used[i / FORMATION_COLS] = true;
    }
    /* M14 review: a slot is only a target if it is ON SCREEN now. Sliding
     * rows have their own x, so an empty slot inside the grid's columns
     * could be far past the edge (a Teleporter jumped out of reach). */
    const float half_w = ENEMY_HIT_W * 0.5f;
    int free_slots[FORMATION_MAX];
    int n = 0;
    for (int row = top; row <= bottom; row++) {
        if (f->rows[row].move == ROW_SLIDE && !row_used[row]) continue;
        for (int col = left; col <= right; col++) {
            int i = row * FORMATION_COLS + col;
            if (i == from || f->enemies[i].alive || wanted[i]) continue;
            float x = formation_slot_xy(f, i, formation_empty_slot_local(f, i), false).x;
            if (x - half_w < SCREEN_MARGIN || x + half_w > (float)GAME_WIDTH - SCREEN_MARGIN) continue;
            free_slots[n++] = i;
        }
    }
    return n > 0 ? 1 + free_slots[rng_range(&f->rng, 0, n)] : 0;
}

/* Teleporters (M11): every few seconds each one picks an empty slot,
 * shimmers there and at home for TELEPORT_WARN seconds, then jumps. The
 * jump MOVES the enemy to another element of the array (its index is its
 * slot), so the struct is copied and the old element marked dead.
 * alive_count doesn't change: it's the same enemy. */
void formation_update_teleporters(Formation *f, float dt)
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
        Vec2  from = formation_slot_at(f, e, false);
        Enemy moved = *e;                      /* a copy of the whole struct */
        moved.local     = formation_empty_slot_local(f, to);
        moved.tele_to   = 0;
        moved.timer     = rng_float_range(&f->rng, TELEPORT_MIN, TELEPORT_MAX);
        moved.hit_flash = 0.0f;
        f->enemies[to] = moved;                /* ...copied into its new slot */
        e->alive   = false;                    /* the old slot is empty now */
        e->tele_to = 0;
        if (f->jumps < 4) {
            f->jump_from[f->jumps] = from;
            f->jump_to[f->jumps]   = formation_slot_at(f, &f->enemies[to], false);
            f->jumps++;
        }
        /* If 'to' is further along than 'i', the loop reaches it again
         * this tick, but its fresh timer stops it jumping twice. */
    }
}

/* Takes grid enemy 'e' out of its slot to fly (it keeps its own position
 * from now on, starting where its slot is). */
static void leave_slot(Formation *f, Enemy *e)
{
    e->pos      = formation_enemy_pos(f, e);   /* still IN_FORMATION here: its slot */
    e->prev_pos = formation_slot_at(f, e, true);         /* where it was drawn last tick */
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
            float d = vec2_length(vec2_sub(formation_slot_at(f, e, false), lead_pos));
            if (d < best_d) { best = e; best_d = d; }
        }
        if (best == NULL) return;
        leave_slot(f, best);
        best->leader = formation_enemy_index(f, lead) + 1;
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
    int want = formation_enemy_index(f, leader) + 1, n = 0;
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
