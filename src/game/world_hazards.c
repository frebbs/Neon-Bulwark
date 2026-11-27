/* =============================================================================
 * game/world_hazards.c: dangers that aren't bullets

 * Bombs, mines and homing missiles (moving, exploding, hitting the ship),
 * blasts on the ground, and the mid-wave events: meteor showers, the EMP
 * and the solar flare. Split out of world.c in M14.
 * ============================================================================= */

#include "game/world.h"
#include "core/config.h"
#include "game/world_internal.h"

#define BOMB_BARRIER_RADIUS (34.0f * WORLD_SCALE)                 /* a bomb hitting a barrier blows out a chunk this big */
#define MISSILE_BARRIER_RADIUS (26.0f * WORLD_SCALE)
#define MINE_BARRIER_RADIUS    (40.0f * WORLD_SCALE)
#define MINE_BLAST_RADIUS     (105.0f * WORLD_SCALE)   /* a mine's air blast */
#define MINE_TRIGGER_RANGE    (150.0f * WORLD_SCALE)   /* the ship this close lights a mine */
static const Color BLAST_BOMB   = { 2.0f, 0.4f, 1.5f, 1.0f };
static const Color BLAST_MINE   = { 2.2f, 0.9f, 0.3f, 1.0f };
/* Bonus stage scoring (M11): a flat BONUS_HIT_POINTS a flyer (no combo,
 * no capsules), BONUS_GROUP_POINTS more for a whole flight, and
 * BONUS_PERFECT_POINTS for every one of them (given at the end). */
#define FLARE_BURN_CHANCE     0.25f   /* M11: the share of enemies the solar flare burns */

static const Color SPARK_ORANGE = { 1.0f, 0.6f, 0.2f, 1.0f };
static const Color SPARK_CYAN   = { 0.3f, 1.0f, 0.95f, 1.0f };
static const Color SPARK_PINK   = { 1.0f, 0.3f, 0.8f, 1.0f };
static const Color SPARK_GREEN  = { 0.3f, 1.0f, 0.6f, 1.0f };
static const Color METEOR_SPARKS = { 1.6f, 0.8f, 0.35f, 1.0f };

/* M11: this wave's event (if it has one) starts 8-14 s into the wave.
 * The random draw only happens for waves WITH an event, so waves without
 * one play out exactly as before. */
void world_setup_wave_event(World *w)
{
    WaveEventType type = (w->wave_def.kind == WAVE_FORMATION) ? w->wave_def.event : WEVENT_NONE;
    float delay = (type != WEVENT_NONE) ? rng_float_range(&w->rng, 8.0f, 14.0f) : 0.0f;
    wave_event_reset(&w->wevent, type, delay);
    w->overheat = 0.0f;
}

/* Something hit the ground: start a blast there (the World owns the radius,
 * which depends on the difficulty). If the blast pool is full there is no
 * dangerous dome, so there's no flash, sound or shake either: what you see
 * and hear is always exactly what can hurt you. Returns whether it went off. */
bool world_ground_blast(World *w, float x, Color color, int what)
{
    Vec2 at = vec2(x, WORLD_GROUND_Y);
    if (hazards_add_blast(&w->hazards, at, world_profile(w)->blast_radius, color) == NULL) {
        return false;   /* pool full (very rare): this one fizzles silently */
    }
    particles_sparks(&w->particles, at, color, 16, -1.0f);
    world_emit(w, EVT_BLAST, what, x);
    world_add_trauma(w, 0.3f);
    return true;
}

/* Moves bombs and blasts; bombs that reach the ground go off. */
/* A mine goes off: an air blast round it (and a chunk out of any wall it touches). */
void world_explode_mine(World *w, Mine *m)
{
    m->alive = false;
    barriers_erase_circle(&w->barriers, m->pos, MINE_BARRIER_RADIUS);
    if (hazards_add_air_blast(&w->hazards, m->pos, MINE_BLAST_RADIUS, BLAST_MINE) != NULL) {
        particles_sparks(&w->particles, m->pos, BLAST_MINE, 18, 0.0f);
        world_emit(w, EVT_BLAST, 2, m->pos.x);
        world_add_trauma(w, 0.3f);
    }
}

static void update_mines_and_missiles(World *w)
{
    const Vec2 mine_size = vec2(MINE_HIT_SIZE, MINE_HIT_SIZE);
    for (int i = 0; i < MINE_MAX; i++) {
        Mine *m = &w->hazards.mines[i];
        if (!m->alive) continue;
        /* Lit by the ship coming near; goes off when its fuse runs out, or
         * at once on a wall or the ground. */
        if (!m->lit && vec2_length(vec2_sub(m->pos, w->player.pos)) < MINE_TRIGGER_RANGE) {
            m->lit  = true;
            m->fuse = MINE_FUSE;
        }
        bool on_wall   = barriers_hit_box(&w->barriers, m->pos, mine_size, 0, false) != NULL;
        bool on_ground = m->pos.y >= WORLD_GROUND_Y - 10.0f;
        if (on_wall || on_ground || (m->lit && m->fuse <= 0.0f)) {
            world_explode_mine(w, m);
        }
    }
    const Vec2 missile_size = vec2(MISSILE_HIT_SIZE, MISSILE_HIT_SIZE);
    for (int i = 0; i < MISSILE_MAX; i++) {
        Missile *m = &w->hazards.missiles[i];
        if (!m->alive) continue;
        if (barriers_hit_box(&w->barriers, m->pos, missile_size, 0, false) != NULL) {
            int removed = barriers_erase_circle(&w->barriers, m->pos, MISSILE_BARRIER_RADIUS);
            particles_sparks(&w->particles, m->pos, SPARK_PINK, 12, 0.0f);
            world_emit(w, EVT_BARRIER_BROKEN, removed, m->pos.x);
            m->alive = false;
        } else if (m->pos.y >= WORLD_GROUND_Y || m->age > MISSILE_LIFE ||
                   m->pos.x < -60.0f || m->pos.x > (float)GAME_WIDTH + 60.0f) {
            particles_sparks(&w->particles, m->pos, SPARK_ORANGE, 8, -1.0f);
            world_emit(w, EVT_BULLET_FIZZLE, 1, m->pos.x);
            m->alive = false;
        }
    }
}

void world_update_hazards(World *w, float dt)
{
    hazards_update(&w->hazards, dt, w->player.pos);
    update_mines_and_missiles(w);
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &w->hazards.bombs[i];
        /* A bomb that hits a barrier blows a chunk out of it and is gone:
         * the wall took the hit, so no ground blast. damage 0 = just test. */
        if (b->alive && barriers_hit_box(&w->barriers, b->pos, vec2(BOMB_HIT_SIZE, BOMB_HIT_SIZE), 0, false) != NULL) {
            int removed = barriers_erase_circle(&w->barriers, b->pos, BOMB_BARRIER_RADIUS);
            particles_sparks(&w->particles, b->pos, SPARK_PINK, 14, 0.0f);
            particles_sparks(&w->particles, b->pos, SPARK_GREEN, 10, 0.0f);
            world_emit(w, EVT_BARRIER_BROKEN, removed, b->pos.x);
            world_add_trauma(w, 0.2f);
            b->alive = false;
            continue;
        }
        if (b->alive && b->pos.y >= WORLD_GROUND_Y - 6.0f) {
            b->alive = false;
            world_ground_blast(w, b->pos.x, BLAST_BOMB, 1);
        }
    }
}

/* Returns true if a bomb or a blast caught the player. */
bool world_collide_hazards(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    const Vec2 player_size = vec2(PLAYER_HIT_W, PLAYER_HIT_H);
    const Vec2 bomb_size   = vec2(BOMB_HIT_SIZE, BOMB_HIT_SIZE);
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &w->hazards.bombs[i];
        if (b->alive && aabb_overlap(b->pos, bomb_size, w->player.pos, player_size)) {
            b->alive = false;
            return true;
        }
    }
    /* A missile hits the ship; a mine touching the ship goes off at once. */
    const Vec2 missile_size = vec2(MISSILE_HIT_SIZE, MISSILE_HIT_SIZE);
    for (int i = 0; i < MISSILE_MAX; i++) {
        Missile *m = &w->hazards.missiles[i];
        if (m->alive && aabb_overlap(m->pos, missile_size, w->player.pos, player_size)) {
            m->alive = false;
            return true;
        }
    }
    const Vec2 mine_size = vec2(MINE_HIT_SIZE, MINE_HIT_SIZE);
    for (int i = 0; i < MINE_MAX; i++) {
        Mine *m = &w->hazards.mines[i];
        if (m->alive && aabb_overlap(m->pos, mine_size, w->player.pos, player_size)) {
            world_explode_mine(w, m);
            return true;
        }
    }
    /* M11: a meteor hits the ship like a bomb (and is gone). */
    for (int i = 0; i < METEOR_MAX; i++) {
        Meteor *m = &w->wevent.meteors[i];
        if (m->alive && aabb_overlap(m->pos, vec2(m->radius * 1.6f, m->radius * 1.6f), w->player.pos, player_size)) {
            m->alive = false;
            particles_explosion(&w->particles, m->pos, METEOR_SPARKS);
            return true;
        }
    }
    /* Circle (the blast) against box (the ship): find the point of the box
     * nearest the circle's centre, and check its distance. clampf pins the
     * centre's coordinates inside the box's edges. */
    for (int i = 0; i < BLAST_MAX; i++) {
        const Blast *b = &w->hazards.blasts[i];
        float reach = blast_lethal_radius(b);
        if (reach <= 0.0f) continue;
        Vec2 nearest = vec2(clampf(b->pos.x, w->player.pos.x - PLAYER_HIT_W * 0.5f, w->player.pos.x + PLAYER_HIT_W * 0.5f),
                            clampf(b->pos.y, w->player.pos.y - PLAYER_HIT_H * 0.5f, w->player.pos.y + PLAYER_HIT_H * 0.5f));
        if (vec2_length(vec2_sub(nearest, b->pos)) < reach) {
            return true;
        }
    }
    return false;
}

/* ---------------------------------------------------------------------------
 * Wave events (M11 stage 6)
 * --------------------------------------------------------------------------- */

/* The EMP pulse arrives: Shielded enemies lose their shields, and the
 * ship's power-up weapon is knocked out (it runs out on the next tick, so
 * the usual "expired" event and sound follow). */
static void emp_strike(World *w)
{
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_SHIELDED || e->hp <= 1) continue;
        e->hp = 1;
        e->hit_flash = 0.2f;
        Vec2 p = formation_enemy_pos(&w->formation, e);
        particles_sparks(&w->particles, p, SPARK_CYAN, 10, 0.0f);
        world_emit(w, EVT_ENEMY_DAMAGED, (int)e->type, p.x);
    }
    if (w->player.weapon != WEAPON_BASIC) w->player.weapon_time = 0.0001f;
    world_add_trauma(w, 0.35f);
}

/* The flare's front moved from prev_flare_y to flare_y this tick: each
 * enemy it passed is burned (one hit) with a FLARE_BURN_CHANCE chance (all
 * of them would wipe out a whole wave of one-hit enemies); the ship, if it passed it, is either in a
 * wall's shade (or shielded) or its gun overheats. */
static void flare_sweep(World *w)
{
    const WaveEvent *ev = &w->wevent;
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || formation_enemy_waiting(e)) continue;
        Vec2 p = formation_enemy_pos(&w->formation, e);
        if (p.y <= ev->prev_flare_y || p.y > ev->flare_y) continue;
        if (rng_float01(&w->rng) >= FLARE_BURN_CHANCE) continue;
        EnemyState state = e->state;
        if (formation_hit(&w->formation, e)) {
            world_enemy_destroyed(w, e, p, state, false);   /* points, but no capsules: the sun did it */
        } else {
            world_emit(w, EVT_ENEMY_DAMAGED, (int)e->type, p.x);
        }
    }
    float ship_y = w->player.pos.y;
    if (ship_y > ev->prev_flare_y && ship_y <= ev->flare_y && w->phase == PHASE_PLAYING) {
        bool shaded = barriers_cover_x(&w->barriers, w->player.pos.x);
        if (!shaded && !w->player.shield) {
            w->overheat = FLARE_OVERHEAT;
            particles_sparks(&w->particles, w->player.pos, SPARK_ORANGE, 16, 0.0f);
            world_emit(w, EVT_SHIP_OVERHEATED, 0, w->player.pos.x);
        }
    }
}

/* Runs this wave's event on the enemy clock 'edt'. */
void world_update_wave_event(World *w, float edt)
{
    WaveEvent *ev = &w->wevent;
    int entered = wave_event_update(ev, edt, world_profile(w)->enemy_bullet_speed, WORLD_GROUND_Y + 40.0f, &w->rng);
    if (entered == WEV_WARNING) world_emit(w, EVT_WAVE_EVENT_WARNING, (int)ev->type, CENTER_X);
    if (entered == WEV_ACTIVE) {
        world_emit(w, EVT_WAVE_EVENT_STARTED, (int)ev->type, CENTER_X);
        if (ev->type == WEVENT_EMP) emp_strike(w);
    }
    /* The flare also sweeps on the tick it ends (its front moved one last step). */
    if (wave_event_active(ev, WEVENT_FLARE) || (entered == WEV_DONE && ev->type == WEVENT_FLARE)) flare_sweep(w);
    if (entered == WEV_DONE) world_emit(w, EVT_WAVE_EVENT_ENDED, (int)ev->type, CENTER_X);   /* lived through it (a death resets it first) */

    /* Meteors against the walls and the ground. */
    for (int i = 0; i < METEOR_MAX; i++) {
        Meteor *m = &ev->meteors[i];
        if (!m->alive) continue;
        if (m->pos.y > WORLD_GROUND_Y - 6.0f) {
            m->alive = false;
            particles_sparks(&w->particles, vec2(m->pos.x, WORLD_GROUND_Y), METEOR_SPARKS, 12, -1.0f);
            world_add_trauma(w, 0.15f);
            continue;
        }
        if (m->pos.y + m->radius < w->barriers.top || m->pos.y - m->radius > w->barriers.bottom) continue;
        int removed = barriers_erase_circle(&w->barriers, m->pos, m->radius * 1.3f);
        if (removed > 0) {
            m->alive = false;
            particles_explosion(&w->particles, m->pos, METEOR_SPARKS);
            world_emit(w, EVT_BARRIER_BROKEN, removed, m->pos.x);
        }
    }
}
