/* =============================================================================
 * game/world_enemies.c: what the invaders do to the player
 *
 * Enemy fire (aimed shots, Escort and Elite bursts), Divers peeling off
 * and their bombs, Teleporter warnings, enemies that crash or land, and
 * the walls they erase on the way down. Split out of world.c in M14.
 * ============================================================================= */

#include "game/world.h"
#include "core/config.h"
#include "game/world_internal.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* Blast rings: HDR (above 1.0) so they glow hard. Splitlings burst red-orange,
 * bombs hot pink (the bomb's own colour). */
static const Color BLAST_SPLIT  = { 2.2f, 0.7f, 0.25f, 1.0f };
/* A diving Diver lets a bomb go when it's roughly above the player and
 * still high enough for the player to see it coming (and dodge or shoot it). */
/* Elites (M11) fire on their own clock, whoever is below them: a fan of
 * three aimed shots after their core has glowed for a moment (the glow is
 * drawn from the same timer, so it's an honest warning). */

static const Color SPARK_ORANGE = { 1.0f, 0.6f, 0.2f, 1.0f };
static const Color SPARK_PINK   = { 1.0f, 0.3f, 0.8f, 1.0f };
static const Color SPARK_GREEN  = { 0.3f, 1.0f, 0.6f, 1.0f };

/* How fast an aimed enemy shot flies on this wave: faster as the pressure
 * rises, times the difficulty. Escorts and Elites fire a little slower. */
static float enemy_shot_speed(const BulwarkDifficulty *d, float pressure)
{
    return (tune.enemy_shot_speed_base + tune.enemy_shot_speed_pressure * pressure) * d->enemy_bullet_speed;
}

/* ---------------------------------------------------------------------------
 * Enemy fire
 * --------------------------------------------------------------------------- */

void world_update_enemy_fire(World *w, float dt)
{
    if (w->formation.entering > 0) return;   /* M11: nobody fires while the wave flies in */
    w->enemy_fire_timer -= dt;
    if (w->enemy_fire_timer > 0.0f) {
        return;
    }

    /* Later waves (and harder difficulties) fire more often and allow more
     * bullets on screen. */
    const BulwarkDifficulty *d = world_profile(w);
    bool  barrage     = (w->wave_def.modifiers & WAVE_MOD_BARRAGE) != 0;
    /* Later waves fire up to twice as often, with up to 7 shots on screen
     * (both levelling off: see wave_pressure). */
    float pressure    = wave_pressure(w->wave, w->difficulty);
    float wave_factor = (1.0f + pressure) * d->enemy_fire_rate * (barrage ? tune.wave_mod_barrage_fire : 1.0f);
    w->enemy_fire_timer = rng_float_range(&w->rng, tune.enemy_fire_gap_min, tune.enemy_fire_gap_max) / wave_factor;

    int max_bullets = SDL_max(tune.enemy_max_shots_base + (int)SDL_roundf(tune.enemy_max_shots_pressure * pressure) + d->extra_enemy_bullets + (barrage ? tune.wave_mod_barrage_shots : 0), 1);
    if (bullet_pool_count(&w->enemy_bullets) >= max_bullets) {
        return;
    }

    const Enemy *shooter = formation_pick_shooter(&w->formation, &w->rng);
    if (shooter == NULL) {
        return;
    }
    Vec2  from  = formation_enemy_pos(&w->formation, shooter);
    float speed = enemy_shot_speed(d, pressure);
    Vec2 muzzle = vec2(from.x, from.y + tune.enemy_muzzle_y);

    /* Up to 3 shots. Normal enemies fire one straight down; a Gunner fires
     * either one AIMED shot (at the player) or a 3-shot spread, at random. */
    Vec2 vels[3];
    int  count = 1;
    vels[0] = vec2(0.0f, speed);
    if (shooter->type == ENEMY_GUNNER) {
        if (rng_float01(&w->rng) < tune.gunner_aimed_chance) {
            /* Aimed: the direction to the player, scaled to 'speed'. Aimed
             * shots are a bit slower so they stay dodgeable. */
            Vec2  to  = vec2_sub(w->player.pos, muzzle);
            float len = vec2_length(to);
            if (len > 1.0f && to.y > 0.0f) {
                vels[0] = vec2_scale(to, speed * tune.gunner_aimed_speed / len);
            }
        } else {
            vels[0] = vec2(-tune.gunner_spread_side * speed, speed * tune.gunner_spread_down);
            vels[1] = vec2(0.0f, speed);
            vels[2] = vec2(tune.gunner_spread_side * speed, speed * tune.gunner_spread_down);
            count   = 3;
        }
    }

    bool fired = false;
    for (int i = 0; i < count; i++) {
        fired |= (bullet_spawn(&w->enemy_bullets, muzzle, vels[i]) != NULL);
    }
    if (fired) {
        particles_sparks(&w->particles, muzzle, SPARK_ORANGE, tune.fx_sparks_enemy_fire, 1.0f);   /* small downward puff */
        world_emit(w, EVT_ENEMY_FIRED, shooter->type, muzzle.x);
    }
}

/* Every few seconds a Diver peels off and swoops at the player. Later waves
 * dive more often, and more Divers may be out at once. */
void world_update_dives(World *w, float dt)
{
    if (w->formation.entering > 0) return;   /* M11: no dives while the wave flies in */
    w->dive_timer -= dt;
    if (w->dive_timer > 0.0f) {
        return;
    }
    bool  storm       = (w->wave_def.modifiers & WAVE_MOD_DIVE_STORM) != 0;
    float pressure    = wave_pressure(w->wave, w->difficulty);
    float wave_factor = (1.0f + tune.dive_rate_pressure * pressure) * world_profile(w)->enemy_fire_rate * (storm ? tune.wave_mod_dive_storm_rate : 1.0f);
    w->dive_timer = rng_float_range(&w->rng, tune.dive_gap_min, tune.dive_gap_max) / wave_factor;

    int max_divers = tune.dive_max_divers_base + (int)SDL_roundf(tune.dive_max_divers_pressure * pressure) + (storm ? tune.wave_mod_dive_storm_divers : 0);
    if (formation_diving_count(&w->formation) >= max_divers) {
        return;
    }
    Enemy *diver = formation_launch_diver(&w->formation, &w->rng, w->player.pos.x);
    if (diver != NULL) {
        /* The difficulty decides how many bombs a Diver carries; the
         * formation code doesn't know about difficulty, so the World arms
         * it here. (Escorts carry one shot instead; Kamikazes ARE the bomb.) */
        if (diver->type == ENEMY_DIVER) {
            diver->bombs      = world_profile(w)->diver_bombs;
            diver->bomb_timer = 0.0f;
        }
        world_emit(w, EVT_ENEMY_DIVE, diver->type, diver->pos.x);
    }
}

void world_update_diver_bombs(World *w, float dt)
{
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_DIVER || e->state != ENEMY_DIVING || e->bombs <= 0) continue;
        e->bomb_timer -= dt;
        bool above  = SDL_fabsf(e->pos.x - w->player.pos.x) < tune.diver_bomb_range_x;
        bool high   = e->pos.y > tune.diver_bomb_top && e->pos.y < w->player.pos.y - tune.diver_bomb_min_height;
        if (e->bomb_timer > 0.0f || !above || !high) continue;

        /* The bomb starts with part of the Diver's speed, then gravity takes over. */
        Vec2 vel = vec2(e->vel.x * tune.diver_bomb_inherit, SDL_max(e->vel.y * tune.diver_bomb_inherit, tune.diver_bomb_min_fall));
        Vec2 pos = vec2(e->pos.x, e->pos.y + tune.diver_bomb_drop_y);
        if (hazards_drop_bomb(&w->hazards, pos, vel, tune.bomb_max_fall * world_profile(w)->enemy_bullet_speed) != NULL) {
            e->bombs--;
            e->bomb_timer = tune.diver_bomb_gap;
            world_emit(w, EVT_BOMB_DROPPED, 0, pos.x);
        }
    }
}

/* An Escort (M11) fires its one shot on the way down, straight at the
 * ship, from the same kind of spot a Diver bombs from: roughly above it
 * and still high enough to dodge. */
void world_update_escort_shots(World *w, float dt)
{
    const BulwarkDifficulty *d = world_profile(w);
    float speed = enemy_shot_speed(d, wave_pressure(w->wave, w->difficulty)) * tune.escort_shot_speed;
    for (int k = 0; k < FORMATION_MAX; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_ESCORT || e->state != ENEMY_DIVING || e->bombs <= 0) continue;
        e->bomb_timer -= dt;
        bool above = SDL_fabsf(e->pos.x - w->player.pos.x) < 2.0f * tune.diver_bomb_range_x;
        bool high  = e->pos.y > tune.escort_shot_top && e->pos.y < w->player.pos.y - tune.diver_bomb_min_height;
        if (e->bomb_timer > 0.0f || !above || !high) continue;
        Vec2  muzzle = vec2(e->pos.x, e->pos.y + tune.escort_muzzle_y);
        Vec2  to     = vec2_sub(w->player.pos, muzzle);
        float len    = SDL_max(vec2_length(to), 1.0f);
        if (bullet_spawn(&w->enemy_bullets, muzzle, vec2_scale(to, speed / len)) != NULL) {
            e->bombs--;
            particles_sparks(&w->particles, muzzle, SPARK_ORANGE, tune.fx_sparks_enemy_fire, 1.0f);
            world_emit(w, EVT_ENEMY_FIRED, e->type, muzzle.x);
        }
    }
}

void world_update_elite_fire(World *w, float dt)
{
    if (w->formation.entering > 0) return;
    const BulwarkDifficulty *d = world_profile(w);
    float pressure = wave_pressure(w->wave, w->difficulty);
    float speed    = enemy_shot_speed(d, pressure) * tune.elite_shot_speed;
    for (int k = 0; k < FORMATION_MAX; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_ELITE || e->state != ENEMY_IN_FORMATION) continue;
        e->timer -= dt;
        if (e->timer > 0.0f) continue;
        e->timer = rng_float_range(&w->rng, tune.elite_burst_min, tune.elite_burst_max) / ((1.0f + tune.elite_fire_pressure * pressure) * d->enemy_fire_rate);

        Vec2  from   = formation_enemy_pos(&w->formation, e);
        Vec2  muzzle = vec2(from.x, from.y + tune.elite_muzzle_y * WORLD_SCALE);
        Vec2  to     = vec2_sub(w->player.pos, muzzle);
        float len    = SDL_max(vec2_length(to), 1.0f);
        Vec2  dir    = vec2_scale(to, 1.0f / len);
        bool  fired  = false;
        for (int s = -1; s <= 1; s++) {
            /* Turn the aim by -0.16, 0, +0.16 radians (about 9 degrees). */
            float a = tune.elite_spread_angle * (float)s, c = SDL_cosf(a), sn = SDL_sinf(a);
            Vec2  v = vec2((dir.x * c - dir.y * sn) * speed, (dir.x * sn + dir.y * c) * speed);
            fired |= (bullet_spawn(&w->enemy_bullets, muzzle, v) != NULL);
        }
        if (fired) {
            particles_sparks(&w->particles, muzzle, SPARK_PINK, tune.fx_sparks_elite_fire, 1.0f);
            world_emit(w, EVT_ENEMY_FIRED, e->type, muzzle.x);
        }
    }
}

/* Teleporter jumps (M11) made in the last formation update: a burst of
 * sparks where it left and where it arrived, and a sound. */
void world_show_teleports(World *w)
{
    for (int j = 0; j < w->formation.jumps; j++) {
        Color c = enemy_color(ENEMY_TELEPORTER);
        particles_sparks(&w->particles, w->formation.jump_from[j], c, tune.fx_sparks_teleport_from, 0.0f);
        particles_sparks(&w->particles, w->formation.jump_to[j], c, tune.fx_sparks_teleport_to, 0.0f);
        world_emit(w, EVT_ENEMY_TELEPORTED, ENEMY_TELEPORTER, w->formation.jump_to[j].x);
    }
}

/* A flying enemy crashed (into a wall or the ship). It's NOT a kill: no
 * points, and EVT_ENEMY_CRASHED instead of EVT_ENEMY_KILLED so kill
 * achievements don't count it. A Diver isn't destroyed either: it blows
 * up visually, then reappears above the screen and flies back to its slot,
 * so crashing can never be used to clear a wave. A Splitling has no slot;
 * it's simply gone, like when it reaches the ground (EVT_ENEMY_ESCAPED). */
static void crash_enemy(World *w, Enemy *e, Vec2 pos)
{
    particles_explosion(&w->particles, pos, enemy_color(e->type));
    world_emit(w, EVT_ENEMY_CRASHED, (int)e->type, pos.x);
    world_add_trauma(w, tune.shake_enemy_crash);
    if (e->type == ENEMY_KAMIKAZE) {   /* M11: it goes off on impact: gone for good */
        world_emit(w, EVT_ENEMY_ESCAPED, (int)e->type, pos.x);
        formation_kill(&w->formation, e);
    } else if (e->state == ENEMY_FREE) {   /* Splitlings and drones have no slot to go back to */
        world_emit(w, EVT_ENEMY_ESCAPED, (int)e->type, pos.x);
        formation_kill(&w->formation, e);
    } else {
        formation_send_home(&w->formation, e);
    }
}

/* Invaders erase the barrier segments they touch. The formation marching
 * down (and a Diver flying back to its slot) simply wipes them out and
 * carries on. A DIVING Diver or a Splitling crashes into the wall instead
 * (crash_enemy), so the walls really do protect the player. */
void world_erase_barriers_under_enemies(World *w)
{
    const float march_scale = barriers_info(&w->barriers)->march_scale;   /* Aegis walls hold up better */
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive) continue;
        Vec2 pos = formation_enemy_pos(&w->formation, e);
        bool flying = (e->state == ENEMY_DIVING || e->state == ENEMY_FREE);
        Vec2 box = enemy_hit_size(e->type);
        if (!flying) box = vec2_scale(box, march_scale);
        int removed = barriers_erase_box(&w->barriers, pos, box);
        if (removed == 0) continue;
        particles_sparks(&w->particles, pos, SPARK_GREEN, tune.fx_sparks_per_wall_block * removed, 0.0f);
        world_emit(w, EVT_BARRIER_BROKEN, removed, pos.x);
        if (e->state == ENEMY_DIVING || e->state == ENEMY_FREE) {
            crash_enemy(w, e, pos);
        }
    }
}

/* Splitlings that reach the ground line explode (no points): the blast
 * can catch the player if they're close. So do Kamikazes (M11). */
void world_ground_free_enemies(World *w)
{
    for (int k = 0; k < FORMATION_MAX; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (e->alive && e->type == ENEMY_KAMIKAZE && e->state == ENEMY_DIVING && e->pos.y > WORLD_GROUND_Y - tune.enemy_ground_margin) {
            world_emit(w, EVT_ENEMY_ESCAPED, (int)e->type, e->pos.x);
            formation_kill(&w->formation, e);
            particles_explosion(&w->particles, vec2(e->pos.x, WORLD_GROUND_Y), enemy_color(e->type));
            world_ground_blast(w, e->pos.x, BLAST_SPLIT, 3);
        }
    }
    for (int k = FORMATION_MAX; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (e->alive && e->pos.y > WORLD_GROUND_Y - tune.enemy_ground_margin) {
            world_emit(w, EVT_ENEMY_ESCAPED, (int)e->type, e->pos.x);
            formation_kill(&w->formation, e);
            if (e->type == ENEMY_SPLITLING) {
                world_ground_blast(w, e->pos.x, BLAST_SPLIT, 0);
            } else {   /* a drone just fizzles out */
                particles_sparks(&w->particles, vec2(e->pos.x, WORLD_GROUND_Y), enemy_color(e->type), tune.fx_sparks_drone_ground, -1.0f);
            }
        }
    }
}

/* Returns true if a flying enemy (Diver, Splitling) rammed the player. The
 * enemy crashes (crash_enemy): no points, and a Diver flies back home. */
bool world_collide_enemy_bodies(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    const Vec2 player_size = vec2(tune.player_hit_w, tune.player_hit_h);
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->state == ENEMY_IN_FORMATION) continue;
        Vec2 pos = formation_enemy_pos(&w->formation, e);
        if (aabb_overlap(pos, enemy_hit_size(e->type), w->player.pos, player_size)) {
            crash_enemy(w, e, pos);   /* not a kill: a Diver flies back to its slot */
            return true;
        }
    }
    return false;
}
