/* =============================================================================
 * game/world_boss.c: the boss fight, seen from the World

 * boss.c knows how a boss moves and attacks; this file turns its requests
 * into World things (shots, drones, mines, missiles, the laser and beam
 * against the ship and the walls), applies the player's hits to it and
 * pays out when it dies. Split out of world.c in M14.
 * ============================================================================= */

#include "game/world.h"
#include "core/config.h"
#include "game/world_internal.h"

#define MISSILE_SPEED         330.0f   /* x the difficulty's bullet speed */
#define DRONE_MAX               8      /* drones alive at once */
/* The boss (see start_boss and update_boss). */
#define BOSS_CORE_HP        150.0f   /* first boss on Normal, in damage points: a core hit does
                                        BOSS_CORE_DAMAGE (4), a hull hit 3..1 (boss.c), so about 38
                                        core hits (was 45 core-only hits before the hull counted) */
#define BOSS_TURRET_HP       10.0f   /* hits per turret, first boss, Normal */
#define BOSS_KILL_SCORE      1500    /* x tier */
#define BOSS_TURRET_SCORE    250
#define BOSS_SHOT_SPEED      430.0f  /* x the difficulty's bullet speed */
/* ---------------------------------------------------------------------------
 * Collisions
 * --------------------------------------------------------------------------- */

/* ---------------------------------------------------------------------------
 * The boss
 * --------------------------------------------------------------------------- */

static const Color BOSS_SPARK  = { 0.8f, 0.4f, 1.0f, 1.0f };   /* violet, like the hull */
static const Color BOSS_FIRE   = { 1.0f, 0.6f, 0.15f, 1.0f };  /* amber, like the turrets */

static const Color SPARK_ORANGE = { 1.0f, 0.6f, 0.2f, 1.0f };
static const Color SPARK_CYAN   = { 0.3f, 1.0f, 0.95f, 1.0f };
static const Color SPARK_PINK   = { 1.0f, 0.3f, 0.8f, 1.0f };
static const Color SPARK_GREEN  = { 0.3f, 1.0f, 0.6f, 1.0f };

/* A boss wave: no formation, the Core Warden instead. Its tier counts the
 * bosses met this game (1, 2, 3...). Its health grows by 60% of the first
 * boss's for every boss after it, times the difficulty. */
void world_start_boss(World *w)
{
    bullet_pool_clear(&w->enemy_bullets);
    hazards_clear(&w->hazards);
    formation_clear(&w->formation);
    w->formation.dive_scale = world_profile(w)->enemy_speed;   /* the Splitlings it releases */
    int   tier  = ++w->bosses_met;   /* add one, then use the new value */
    float scale = (1.0f + 0.6f * (float)(tier - 1)) * world_profile(w)->boss_hp;
    /* The variant changes the core's health differently for bosses without
     * parts (FORTIFIED has no parts to make tougher, so the core is). */
    const BossVariantInfo *v = boss_variant_info(w->wave_def.boss_variant);
    bool has_parts = boss_type_info(w->wave_def.boss_type)->part_count > 0;
    float core_scale = has_parts ? v->core_hp_scale : v->core_hp_scale_solo;
    int   core_hp   = (int)(BOSS_CORE_HP * scale * core_scale + 0.5f);
    int   turret_hp = (int)(BOSS_TURRET_HP * (1.0f + 0.25f * (float)(tier - 1)) * world_profile(w)->boss_hp
                            * v->part_hp_scale + 0.5f);
    boss_spawn(&w->boss, w->wave_def.boss_type, tier, w->wave_def.boss_variant, core_hp, turret_hp);
    world_emit(w, EVT_BOSS_APPEARED, tier, CENTER_X);
}

/* How far the Prism's sweeping beam reaches from its tip: to the first
 * wall segment in its way, or the ground. Found by stepping along the beam
 * 8 units at a time (a "ray march"): simple, and cheap enough for one beam. */
static float beam_reach(World *w)   /* not const: barriers_hit_box takes a non-const Barriers */
{
    Vec2 o = boss_beam_origin(&w->boss), d = boss_beam_dir(&w->boss);
    float max_len = (WORLD_GROUND_Y - o.y) / SDL_max(d.y, 0.2f);
    /* Steps of 8 units. A whole-number step counter: a float counter that
     * keeps adding can drift (clang-tidy's float-loop-counter). */
    for (int k = 0; (float)k * 8.0f < max_len; k++) {
        float t = (float)k * 8.0f;
        Vec2 p = vec2_add(o, vec2_scale(d, t));
        if (p.x < 0.0f || p.x > (float)GAME_WIDTH) return t;
        if (barriers_hit_box(&w->barriers, p, vec2(8.0f, 8.0f), 0, false) != NULL) return t;
    }
    return max_len;
}

/* Runs the boss for one tick and carries out its "to do" list: the boss
 * module decides WHAT to do, the World owns the bullets, hazards, enemies
 * and events, so it does it. 'attack' is false outside PHASE_PLAYING. */
/* Where the boss drops things from its core (Splitlings, bombs). */
static Vec2 boss_drop_point(const World *w)
{
    return vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 70.0f * WORLD_SCALE));
}

/* Turns what the boss asked for this tick into World things: shots,
 * drones, mines, missiles, Splitlings and bombs. Each only if its pool has
 * room, and only then with its sound and sparks. */
static void spawn_boss_actions(World *w, const BossActions *a)
{
    float speed = BOSS_SHOT_SPEED * world_profile(w)->enemy_bullet_speed;
    /* Sound and sparks only for shots that really exist: with the bullet
     * pool full, bullet_spawn returns NULL and the shot doesn't happen
     * (review P4-03: a volley used to be heard with no bullets). */
    int fired = 0;
    for (int i = 0; i < a->shot_count; i++) {
        if (bullet_spawn(&w->enemy_bullets, a->shot_pos[i], vec2_scale(a->shot_dir[i], speed * a->shot_speed[i])) == NULL) {
            continue;
        }
        if (fired % 4 == 0) particles_sparks(&w->particles, a->shot_pos[i], BOSS_FIRE, 3, 1.0f);
        fired++;
    }
    if (fired > 0 && a->volley_sound) {
        world_emit(w, EVT_ENEMY_FIRED, ENEMY_TYPE_COUNT, w->boss.pos.x);   /* one sound per volley */
    }
    for (int i = 0; i < a->drone_count; i++) {
        if (formation_drone_count(&w->formation) >= DRONE_MAX) break;
        Enemy *d = formation_add_drone(&w->formation, a->drone_pos[i]);
        if (d != NULL) world_emit(w, EVT_ENEMY_SPAWNED, (int)d->type, d->pos.x);
    }
    for (int i = 0; i < a->mine_count; i++) {
        if (hazards_drop_mine(&w->hazards, a->mine_pos[i]) != NULL) world_emit(w, EVT_MINE_DROPPED, 0, a->mine_pos[i].x);
    }
    for (int i = 0; i < a->missile_count; i++) {
        if (hazards_launch_missile(&w->hazards, a->missile_pos[i], a->missile_dir[i],
                                   MISSILE_SPEED * world_profile(w)->enemy_bullet_speed) != NULL) {
            particles_sparks(&w->particles, a->missile_pos[i], SPARK_PINK, 6, 1.0f);
            world_emit(w, EVT_MISSILE_LAUNCHED, 0, a->missile_pos[i].x);
        }
    }
    if (a->spawn_splitlings) {
        Enemy *parts[2];
        Vec2 at = boss_drop_point(w);
        int made = formation_split(&w->formation, at, parts);
        for (int p = 0; p < made; p++) {
            world_emit(w, EVT_ENEMY_SPAWNED, (int)parts[p]->type, parts[p]->pos.x);
        }
    }
    if (a->drop_bomb) {
        Vec2 at = boss_drop_point(w);
        if (hazards_drop_bomb(&w->hazards, at, vec2(0.0f, 150.0f), BOMB_MAX_FALL * world_profile(w)->enemy_bullet_speed) != NULL) {
            world_emit(w, EVT_BOMB_DROPPED, 0, at.x);
        }
    }
}

/* The Warden's beam burns straight through the barriers in its column,
 * unless they are Aegis walls (walls/feature): those stop it, and the beam
 * ends on the highest living cell under it. */
static void laser_against_walls(World *w)
{
    w->laser_floor = WORLD_GROUND_Y;
    if (barriers_info(&w->barriers)->blocks_lasers && (w->boss.laser == LASER_WARNING || w->boss.laser == LASER_FIRING)) {
        w->laser_floor = barriers_top_at(&w->barriers, w->boss.laser_x, BOSS_LASER_WIDTH * 0.25f, WORLD_GROUND_Y);
        if (boss_laser_deadly(&w->boss) && w->laser_floor < WORLD_GROUND_Y && (w->tick % 4u) == 0u) {
            particles_sparks(&w->particles, vec2(w->boss.laser_x, w->laser_floor), SPARK_ORANGE, 3, -1.0f);
        }
    } else if (boss_laser_deadly(&w->boss)) {
        int removed = barriers_erase_box(&w->barriers, vec2(w->boss.laser_x, WORLD_BARRIER_Y),
                                         vec2(BOSS_LASER_WIDTH, 200.0f));
        if (removed > 0) {
            particles_sparks(&w->particles, vec2(w->boss.laser_x, WORLD_BARRIER_Y), SPARK_GREEN, 4 * removed, 0.0f);
            world_emit(w, EVT_BARRIER_BROKEN, removed, w->boss.laser_x);
        }
    }
}

void world_update_boss(World *w, float dt, bool attack)
{
    if (!boss_active(&w->boss)) return;
    BossActions a;   /* filled in by boss_update; lives on the stack for this call only */
    boss_update(&w->boss, dt, w->player.pos, attack, world_profile(w)->enemy_fire_rate, &w->rng, &a);
    spawn_boss_actions(w, &a);
    if (a.new_phase > 0) {
        particles_sparks(&w->particles, boss_core_pos(&w->boss), BOSS_SPARK, 30, 0.0f);
        world_emit(w, EVT_BOSS_PHASE, a.new_phase, w->boss.pos.x);
        world_add_trauma(w, 0.3f);
        /* Every phase change shakes a capsule loose (after the M9
         * stage-1 playtest): always, and not limited by PICKUP_MAX_FALLING,
         * a reward for getting the boss this far. */
        powerups_drop(w, vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 60.0f * WORLD_SCALE)));
    }
    float beam_x = (w->boss.type == BOSS_PRISM) ? w->boss.pos.x : w->boss.laser_x;
    if (a.laser_warning) world_emit(w, EVT_BOSS_LASER_WARNING, 0, beam_x);
    if (a.laser_fired) {
        world_emit(w, EVT_BOSS_LASER_FIRED, 0, beam_x);
        world_add_trauma(w, 0.35f);
    }
    if (a.explosion) {
        particles_explosion(&w->particles, a.explosion_pos, BOSS_SPARK);
        world_emit(w, EVT_BOSS_EXPLOSION, 0, a.explosion_pos.x);
        world_add_trauma(w, 0.25f);
    }
    if (a.finished) {
        particles_player_explosion(&w->particles, w->boss.pos);   /* the final, biggest blast */
        world_add_trauma(w, 0.8f);
    }

    w->beam_reach = boss_beam_deadly(&w->boss) ? beam_reach(w) : 0.0f;
    laser_against_walls(w);
}

/* Returns true if a beam caught the (vulnerable) ship: the Warden's
 * vertical laser, or the Prism's sweeping beam (which stops at the first
 * wall in its way: w->beam_reach). */
bool world_collide_boss_laser(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    if (boss_laser_deadly(&w->boss)) {
        /* Below an Aegis wall that stops the beam (laser_floor), the ship is safe. */
        return SDL_fabsf(w->player.pos.x - w->boss.laser_x) < (BOSS_LASER_WIDTH + PLAYER_HIT_W) * 0.5f &&
               w->player.pos.y - PLAYER_HIT_H * 0.5f < w->laser_floor;
    }
    if (boss_beam_deadly(&w->boss)) {
        /* Project the ship onto the beam's line: 'along' is how far down the
         * beam the closest point is (the dot product with the unit
         * direction), 'off' how far the ship is from the line. */
        Vec2  o = boss_beam_origin(&w->boss), d = boss_beam_dir(&w->boss);
        Vec2  to = vec2_sub(w->player.pos, o);
        float along = to.x * d.x + to.y * d.y;
        float off   = SDL_fabsf(to.x * d.y - to.y * d.x);
        return along > 0.0f && along < w->beam_reach && off < (BOSS_BEAM_WIDTH + PLAYER_HIT_W * 0.7f) * 0.5f;
    }
    return false;
}

/* A player shot 'b' against the boss. Returns true if the boss took it
 * (the shot is then gone). */
/* The boss's health ran out (from a core or a hull hit). */
void world_boss_defeated(World *w)
{
    /* Clear the danger so the victory isn't spoiled by a stray shot. */
    bullet_pool_clear(&w->enemy_bullets);
    hazards_clear_bombs(&w->hazards);
    /* Built by hand instead of world_emit() so it can also say whether the player
     * got through the boss wave without losing a life (the "UNBROKEN"
     * achievement filters on it). */
    GameEvent won = world_make_event(w, EVT_BOSS_DEFEATED, w->boss.tier, w->boss.pos.x);
    won.flawless = !w->wave_life_lost;
    events_push(&w->events, &won);
    world_add_score(w, BOSS_KILL_SCORE * w->boss.tier);
    powerups_drop(w, vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 60.0f * WORLD_SCALE)));   /* the prize: always a capsule */
    world_add_trauma(w, 1.0f);
    w->hitstop_ticks = HITSTOP_PLAYER_DEATH;
}

bool world_shoot_boss(World *w, Bullet *b, Vec2 bullet_size)
{
    bool destroyed = false;
    int  damage = 0;
    BossPart part = boss_hit(&w->boss, b->pos, bullet_size, &destroyed, &damage);
    switch (part) {
    case BOSS_PART_NONE:
        return false;
    case BOSS_PART_SHIELD:   /* the Bastion's shield: armour that moves */
        particles_sparks(&w->particles, b->pos, BOSS_SPARK, 5, 1.0f);
        world_emit(w, EVT_BOSS_ARMOR_HIT, 1, b->pos.x);
        break;
    case BOSS_PART_HULL:     /* the hull: less damage the further from the core */
        particles_sparks(&w->particles, b->pos, BOSS_SPARK, 2 + 2 * damage, 1.0f);
        world_emit(w, EVT_BOSS_DAMAGED, 2, b->pos.x);
        if (destroyed) world_boss_defeated(w);
        break;
    case BOSS_PART_TURRET:
        particles_sparks(&w->particles, b->pos, BOSS_FIRE, 8, 1.0f);
        world_emit(w, EVT_BOSS_DAMAGED, 1, b->pos.x);
        if (destroyed) {
            particles_explosion(&w->particles, b->pos, BOSS_FIRE);
            world_emit(w, EVT_BOSS_TURRET_DESTROYED, 0, b->pos.x);
            world_add_score(w, BOSS_TURRET_SCORE);
            world_add_trauma(w, 0.4f);
        }
        break;
    case BOSS_PART_CORE:
        particles_sparks(&w->particles, b->pos, SPARK_CYAN, 10, 1.0f);
        world_emit(w, EVT_BOSS_DAMAGED, 0, b->pos.x);
        world_add_trauma(w, 0.05f);
        if (destroyed) world_boss_defeated(w);
        break;
    }
    b->alive = false;
    return true;
}
