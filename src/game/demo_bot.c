/* =============================================================================
 * game/demo_bot.c: the attract-mode bot (see demo_bot.h)
 * ============================================================================= */

#include "game/demo_bot.h"

#include <string.h>   /* memset */
#include "core/config.h"

#define LOOK_AHEAD    1.0f     /* seconds of danger it considers */
#define SHIP_HALF     (PLAYER_HIT_W * 0.5f + 14.0f)   /* its own half width, plus a safety margin */
#define STEP          30.0f    /* spacing of the spots it compares */
#define STEPS         20       /* spots each side of the ship (+-600 units) */
#define SHIP_SPEED    900.0f   /* the ship's top speed (player.c's PLAYER_SPEED) */
#define PANIC         2.5f     /* danger where it stands that makes it re-think at once */

void demo_bot_init(DemoBot *bot, Uint64 seed)
{
    memset(bot, 0, sizeof *bot);
    rng_seed(&bot->rng, seed, 7);   /* stream 7: different from the World's streams */
    bot->goal_x    = (float)GAME_WIDTH * 0.5f;
    bot->eagerness = rng_float_range(&bot->rng, 0.7f, 1.3f);
}

/* ---------------------------------------------------------------------------
 * Walls
 * --------------------------------------------------------------------------- */

/* Is a living wall segment across column 'x' between heights y_top and
 * y_bottom (y grows downwards)? 'half' is how wide the thing passing is. */
static bool wall_between(const World *w, float x, float y_top, float y_bottom, float half)
{
    const Barriers *b = &w->barriers;
    if (y_bottom < b->top || y_top > b->bottom) return false;   /* doesn't cross the walls' band */
    for (int i = 0; i < b->wall_count; i++) {
        for (int s = 0; s < BARRIER_CELLS; s++) {
            const BarrierSegment *seg = &b->segments[i][s];
            if (seg->hp <= 0) continue;
            if (SDL_fabsf(seg->pos.x - x) < BARRIER_SEG_W * 0.5f + half &&
                seg->pos.y > y_top && seg->pos.y < y_bottom) {
                return true;
            }
        }
    }
    return false;
}

/* Is the lane of ONE shot leaving x at 'radians' off vertical blocked? It
 * crosses the walls' band at a slant, so test where it is at the band's
 * top and bottom. A shot is 4 units wide; 3 units of margin so it doesn't
 * clip a corner. */
static bool shot_blocked(const World *w, float x, float radians)
{
    if (barriers_info(&w->barriers)->one_way) return false;   /* shots pass up through Phase / Aegis walls */
    const float muzzle_y = w->player.pos.y + PLAYER_MUZZLE_Y;
    float slope = SDL_tanf(radians);   /* sideways units per unit climbed */
    for (int edge = 0; edge < 2; edge++) {
        float y  = edge ? w->barriers.bottom : w->barriers.top;
        float sx = x + slope * (muzzle_y - y);
        if (wall_between(w, sx, 0.0f, w->player.pos.y, 8.0f)) return true;   /* shot half width 3, +5 margin */
    }
    return false;
}

bool demo_bot_lane_blocked(const World *w, float x)
{
    /* The gun may fire a fan (spread shot): every shot of it must be clear,
     * or the outer ones chip the walls. */
    const WeaponLevel *lv = weapon_level(w->player.weapon, w->player.weapon_level);
    for (int i = 0; i < lv->shots; i++) {
        float offset = (float)i - (float)(lv->shots - 1) * 0.5f;
        if (shot_blocked(w, x, offset * lv->fan_degrees * SDL_PI_F / 180.0f)) return true;
    }
    return false;
}

/* ---------------------------------------------------------------------------
 * Danger
 * --------------------------------------------------------------------------- */

/* One threat: something that will be at 'hit_x' (give or take 'half')
 * at the ship's height in 't' seconds. Sooner threats count for more. A
 * threat arriving before the ship could even get to 'x' counts double. */
static float threat(float x, float ship_x, float hit_x, float half, float t)
{
    if (t < -0.05f || t > LOOK_AHEAD) return 0.0f;
    if (SDL_fabsf(hit_x - x) >= half + SHIP_HALF) return 0.0f;
    float danger = 1.0f / (SDL_max(t, 0.0f) + 0.15f);
    float travel = SDL_fabsf(x - ship_x) / SHIP_SPEED;   /* seconds to get to x */
    return (travel > t) ? danger * 2.0f : danger;
}

/* A falling thing with velocity 'v' at 'p': when (and where) does it reach
 * height 'y'? Returns false if it never will (moving up, or already below). */
static bool arrival(Vec2 p, Vec2 v, float y, float *t, float *x)
{
    if (v.y <= 1.0f || p.y > y + 20.0f) return false;
    *t = (y - p.y) / v.y;
    *x = p.x + v.x * *t;
    return true;
}

/* A shot or missile on its way down: a threat at x, unless a wall will
 * stop it first (walls are cover: that's what they're for). */
static float falling_shot(const World *w, float x, Vec2 p, Vec2 v, float half)
{
    float t, hx;
    const float ship_x = w->player.pos.x, ship_y = w->player.pos.y;
    if (!arrival(p, v, ship_y, &t, &hx)) return 0.0f;
    float danger = threat(x, ship_x, hx, half, t);
    if (danger > 0.0f) {
        /* Where it crosses the walls' height: is a segment there? */
        float tw, wx;
        if (arrival(p, v, WORLD_BARRIER_Y, &tw, &wx) && wall_between(w, wx, p.y, ship_y, half)) {
            return 0.0f;
        }
    }
    return danger;
}

float demo_bot_danger(const World *w, float x)
{
    const float ship_x = w->player.pos.x, ship_y = w->player.pos.y;
    const float blast  = difficulty_profile(w->difficulty)->blast_radius;
    float danger = 0.0f, t, hx;

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {           /* enemy shots */
        const Bullet *b = &w->enemy_bullets.items[i];
        if (b->alive) danger += falling_shot(w, x, b->pos, b->vel, 6.0f);
    }
    for (int i = 0; i < BOMB_MAX; i++) {                   /* bombs: a hit, or a blast on the ground */
        const Bomb *b = &w->hazards.bombs[i];
        if (!b->alive) continue;
        danger += falling_shot(w, x, b->pos, b->vel, 12.0f);
        if (arrival(b->pos, b->vel, WORLD_GROUND_Y, &t, &hx)) danger += threat(x, ship_x, hx, blast, t);
    }
    for (int i = 0; i < MISSILE_MAX; i++) {
        const Missile *m = &w->hazards.missiles[i];
        if (m->alive) danger += falling_shot(w, x, m->pos, m->vel, 14.0f);
    }
    for (int i = 0; i < MINE_MAX; i++) {
        const Mine *m = &w->hazards.mines[i];
        if (!m->alive) continue;
        if (m->lit) danger += threat(x, ship_x, m->pos.x, 110.0f, m->fuse);   /* about to go off */
        else if (arrival(m->pos, vec2(0.0f, m->fall), ship_y, &t, &hx)) danger += threat(x, ship_x, hx, 24.0f, t);
    }
    for (int i = 0; i < BLAST_MAX; i++) {                  /* blasts still growing */
        const Blast *b = &w->hazards.blasts[i];
        if (b->alive && b->age < BLAST_GROW_TIME) danger += threat(x, ship_x, b->pos.x, b->radius, 0.0f);
    }
    for (int i = 0; i < FORMATION_CAPACITY; i++) {         /* divers, Splitlings and drones in flight */
        const Enemy *e = &w->formation.enemies[i];
        /* (Enemies flying in at the wave start stay high up: no threat.) */
        /* (Bonus-stage flyers stay high up too, and nothing they do can hurt.) */
        if (!e->alive || e->state == ENEMY_IN_FORMATION || e->state == ENEMY_ENTERING || e->state == ENEMY_FLYBY) continue;
        if (arrival(e->pos, e->vel, ship_y, &t, &hx)) danger += threat(x, ship_x, hx, 30.0f, t);
        if ((e->type == ENEMY_SPLITLING || e->type == ENEMY_KAMIKAZE) && arrival(e->pos, e->vel, WORLD_GROUND_Y, &t, &hx)) {
            danger += threat(x, ship_x, hx, blast, t);
        }
    }
    for (int i = 0; i < METEOR_MAX; i++) {                /* M11: meteors, like bombs */
        const Meteor *m = &w->wevent.meteors[i];
        if (m->alive && arrival(m->pos, m->vel, ship_y, &t, &hx)) danger += threat(x, ship_x, hx, m->radius + 10.0f, t);
    }
    /* M11: a solar flare coming: the open sky is dangerous, the shade of a wall isn't. */
    const WaveEvent *ev = &w->wevent;
    if (ev->type == WEVENT_FLARE && (ev->stage == WEV_WARNING || (ev->stage == WEV_ACTIVE && ev->flare_y < ship_y)) &&
        !barriers_cover_x(&w->barriers, x)) {
        danger += 1.5f;
    }
    const Boss *boss = &w->boss;                           /* beams */
    if (boss->state == BOSS_FIGHTING && (boss->laser == LASER_WARNING || boss->laser == LASER_FIRING)) {
        if (boss->type == BOSS_WARDEN) {
            danger += threat(x, ship_x, boss->laser_x, BOSS_LASER_WIDTH * 0.5f, 0.2f);
        } else if (boss->type == BOSS_PRISM && boss->laser == LASER_FIRING) {
            /* Where the sweeping beam meets the ship's height. */
            float hit = boss->pos.x + SDL_tanf(boss->beam_angle) * (ship_y - boss->pos.y);
            danger += threat(x, ship_x, hit, 70.0f, 0.2f);
        }
    }
    return danger;
}

/* ---------------------------------------------------------------------------
 * Aiming
 * --------------------------------------------------------------------------- */

/* Leads a target: a shot from (x, muzzle_y) going up at 'speed' reaches
 * height 'p.y' after 'dt' seconds, by when the target has moved by vel x dt.
 * Is the target then over x (give or take its half width)? */
static bool would_hit(float x, float muzzle_y, float speed, Vec2 p, Vec2 vel, float half_w)
{
    float dt = (muzzle_y - p.y) / speed;
    if (dt <= 0.0f) return false;
    float future_x = p.x + vel.x * dt;
    return SDL_fabsf(future_x - x) < half_w - 6.0f;   /* 6 units in from the edge: a clean hit */
}

float demo_bot_shot_value(const World *w, float x)
{
    if (demo_bot_lane_blocked(w, x)) return 0.0f;   /* would hit our own wall */
    const float muzzle_y = w->player.pos.y + PLAYER_MUZZLE_Y;
    const float speed    = weapon_def(w->player.weapon)->shot_speed;
    float best = 0.0f;

    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        const Enemy *e = &w->formation.enemies[i];
        if (!e->alive || formation_enemy_waiting(e)) continue;   /* not on screen yet */
        bool in_grid = e->state == ENEMY_IN_FORMATION;
        /* Each enemy's own velocity from its last step: rows can move
         * differently now (M11: sliding and weaving rows). */
        Vec2 p   = formation_enemy_pos(&w->formation, e);
        Vec2 vel = in_grid ? vec2_scale(vec2_sub(p, formation_enemy_prev_pos(&w->formation, e)), 1.0f / GAME_TICK_DT)
                           : e->vel;
        if (p.y > muzzle_y) continue;
        if (!would_hit(x, muzzle_y, speed, p, vel, enemy_hit_size(e->type).x * 0.5f)) continue;
        /* Lower enemies are more urgent (they land sooner); flyers are worth chasing. */
        float value = 1.0f + p.y / (float)GAME_HEIGHT + (in_grid ? 0.0f : 0.5f);
        best = SDL_max(best, value);
    }
    for (int i = 0; i < METEOR_MAX; i++) {               /* M11: meteors are worth shooting */
        const Meteor *m = &w->wevent.meteors[i];
        if (m->alive && m->pos.y < muzzle_y && would_hit(x, muzzle_y, speed, m->pos, m->vel, m->radius + 6.0f)) {
            best = SDL_max(best, 1.6f);
        }
    }
    if (w->carrier.active) {
        Vec2 vel = vec2_scale(vec2_sub(w->carrier.pos, w->carrier.prev_pos), 1.0f / GAME_TICK_DT);
        if (would_hit(x, muzzle_y, speed, w->carrier.pos, vel, 70.0f)) best = SDL_max(best, 2.0f);
    }
    if (boss_active(&w->boss) && w->boss.state == BOSS_FIGHTING) {
        const BossTypeInfo *info = boss_type_info(w->boss.type);
        Vec2 vel = vec2_scale(vec2_sub(w->boss.pos, w->boss.prev_pos), 1.0f / GAME_TICK_DT);
        Vec2 core = vec2_add(w->boss.pos, info->core_offset);
        if (would_hit(x, muzzle_y, speed, core, vel, 50.0f))                   best = SDL_max(best, 2.5f);
        else if (would_hit(x, muzzle_y, speed, w->boss.pos, vel, info->sprite_width * 0.4f)) best = SDL_max(best, 1.2f);
    }
    return best;
}

/* ---------------------------------------------------------------------------
 * Deciding
 * --------------------------------------------------------------------------- */

/* A falling capsule it could catch (or -1): within reach, not yet landed. */
static float capsule_x(const World *w)
{
    for (int i = 0; i < PICKUP_MAX; i++) {
        const Pickup *p = &w->pickups.items[i];
        if (p->alive && p->pos.y > 450.0f && SDL_fabsf(p->pos.x - w->player.pos.x) < 500.0f) return p->pos.x;
    }
    return -1.0f;
}

/* Picks the next spot to head for: safe first, then a good shot, then
 * close by. A little random noise on every score means it doesn't always
 * make the "perfect" choice, like a person. */
static void plan(DemoBot *bot, const World *w)
{
    const float ship_x = w->player.pos.x;
    const float capsule = capsule_x(w);
    float best_x = ship_x, best_cost = 1e9f;
    for (int k = -STEPS; k <= STEPS; k++) {
        float x = ship_x + (float)k * STEP;
        if (x < PLAYER_HIT_W || x > (float)GAME_WIDTH - PLAYER_HIT_W) continue;
        float cost = demo_bot_danger(w, x) * 400.0f
                   - demo_bot_shot_value(w, x) * 120.0f * bot->eagerness
                   + SDL_fabsf(x - ship_x) * 0.12f
                   + rng_float_range(&bot->rng, 0.0f, 25.0f);   /* "gut feeling" */
        if (capsule >= 0.0f) cost += SDL_fabsf(x - capsule) * 0.15f;   /* drift towards a capsule */
        if (w->player.drone_time > 0.0f) {
            /* Drones fly 78 units either side and fire by themselves: keep
             * their lanes off the walls too. */
            cost += 30.0f * (float)(wall_between(w, x - 78.0f, 0.0f, w->player.pos.y, 8.0f) +
                                    wall_between(w, x + 78.0f, 0.0f, w->player.pos.y, 8.0f));
        }
        if (cost < best_cost) {
            best_cost = cost;
            best_x = x;
        }
    }
    /* Nothing to shoot anywhere and nothing to fear? Sometimes wander a bit. */
    if (best_cost > -1.0f && rng_float01(&bot->rng) < 0.15f) {
        best_x = SDL_clamp(ship_x + rng_float_range(&bot->rng, -250.0f, 250.0f),
                           PLAYER_HIT_W, (float)GAME_WIDTH - PLAYER_HIT_W);
    }
    bot->goal_x      = best_x;
    bot->aim_wobble  = rng_float_range(&bot->rng, -5.0f, 5.0f);
    bot->think_timer = rng_range(&bot->rng, 6, 16);   /* 0.1 - 0.27 s until it re-thinks */
}

/* Sets one action's flags for this tick, as input_update would. */
static void set_action(Input *in, Action a, bool down)
{
    in->was_down[a] = in->down[a];
    in->down[a]     = down;
    in->pressed[a]  = down && !in->was_down[a];
}

void demo_bot_update(DemoBot *bot, const World *w, Input *in)
{
    bot->ticks++;
    if (bot->use_cooldown > 0) bot->use_cooldown--;

    float move = 0.0f;
    bool  fire = false, use = false, right = false;

    if (w->phase == PHASE_UPGRADE) {
        /* "Read" the cards, maybe look at another one or two, then take it. */
        if (w->phase_time < 0.1f) {
            bot->pick_wait  = rng_float_range(&bot->rng, 1.0f, 2.5f);
            bot->pick_moves = rng_range(&bot->rng, 0, 3);
        }
        if (w->phase_time > bot->pick_wait * 0.5f && bot->pick_moves > 0 && bot->ticks % 20 == 0) {
            right = true;
            bot->pick_moves--;
        }
        fire = w->phase_time > bot->pick_wait && bot->ticks % 2 == 0;
    } else if (w->phase == PHASE_PLAYING || w->phase == PHASE_WAVE_INTRO || w->phase == PHASE_BONUS) {
        const float ship_x = w->player.pos.x;
        /* Re-think when the timer runs out, or straight away if it's
         * getting hot where it stands (after a short "startle" delay). */
        if (--bot->think_timer <= 0 ||
            (demo_bot_danger(w, ship_x) > PANIC && bot->think_timer > 3)) {
            if (bot->think_timer <= 0) plan(bot, w);
            else bot->think_timer = rng_range(&bot->rng, 1, 4);   /* reacts in 1-3 ticks */
        }
        float dx = bot->goal_x + bot->aim_wobble - ship_x;
        move = (SDL_fabsf(dx) < 5.0f) ? 0.0f : SDL_clamp(dx / 70.0f, -1.0f, 1.0f);

        /* Fire only when this shot would hit something, and not into a
         * wall. Every other tick (a fresh press each time), and now and then
         * it misses the moment, like anyone would. */
        /* The ship moves BEFORE it fires within a tick (player_update), so
         * judge the shot from where the ship will be after this tick's move. */
        float fire_x = SDL_clamp(ship_x + move * SHIP_SPEED * w->player.mods.speed * GAME_TICK_DT,
                                 PLAYER_HIT_W * 0.5f, (float)GAME_WIDTH - PLAYER_HIT_W * 0.5f);
        bool can_fire = w->phase == PHASE_PLAYING || w->phase == PHASE_BONUS;
        if (can_fire && bot->ticks % 2 == 0 && demo_bot_shot_value(w, fire_x) > 0.0f) {
            fire = rng_float01(&bot->rng) > 0.12f;
        }
        /* In a tight spot with something stored: use it (shield, smart bomb...).
         * With every slot full it also uses one now and then, for the show. */
        bool full = w->storage.count > 0 && w->storage.count == w->storage.capacity;
        if (w->storage.count > 0 && bot->use_cooldown == 0 && w->phase == PHASE_PLAYING &&
            (demo_bot_danger(w, ship_x) > 4.0f || (full && rng_float01(&bot->rng) < 0.005f))) {
            use = true;
            bot->use_cooldown = GAME_TICK_RATE * 4;
        }
    }

    set_action(in, ACTION_FIRE, fire);
    set_action(in, ACTION_USE, use);
    set_action(in, ACTION_MOVE_RIGHT, right);   /* only the upgrade screen reads this as a press */
    set_action(in, ACTION_MOVE_LEFT, false);
    set_action(in, ACTION_CONFIRM, false);
    in->move_x = move;
}
