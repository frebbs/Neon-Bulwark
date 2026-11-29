/* =============================================================================
 * game/world_collide.c: shots against everything
 *
 * The player's shots (moving, trails, misses) against enemies, the boss,
 * hazards, the carrier and the walls; enemy shots against the walls and
 * the ship; the hit effects and the debris of broken wall cells. Split
 * out of world.c in M14.
 * ============================================================================= */

#include "game/world.h"
#include "core/config.h"
#include "game/world_internal.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */


static const Color SPARK_ORANGE = { 1.0f, 0.6f, 0.2f, 1.0f };
static const Color SPARK_CYAN   = { 0.3f, 1.0f, 0.95f, 1.0f };
static const Color SPARK_PINK   = { 1.0f, 0.3f, 0.8f, 1.0f };
static const Color SPARK_GREEN  = { 0.3f, 1.0f, 0.6f, 1.0f };
static const Color METEOR_SPARKS = { 1.6f, 0.8f, 0.35f, 1.0f };

/* Leaves a fading dot behind every live bullet in 'pool'. */
void world_emit_trails(World *w, const BulletPool *pool, Color color, float life)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *b = &pool->items[i];
        if (b->alive) {
            particles_trail(&w->particles, b->pos, b->vel, color, life);
        }
    }
}

/* Moves the player's shots. shots2d_update removes shots that left the
 * screen, and nothing else removes player shots at this point (collisions
 * come later), so "alive before minus alive after" is the number of shots
 * that missed. */
/* Only bullets that still "count as a miss" (BULLET_COUNTS_MISS) are counted: the
 * outer shots of a spread and a laser bolt that already hit something
 * don't spoil a perfect wave. */
static int count_missable(const BulletPool *pool)
{
    int n = 0;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        if (pool->items[i].alive && (pool->items[i].flags & BULLET_COUNTS_MISS)) n++;
    }
    return n;
}

void world_update_player_bullets(World *w, float dt)
{
    int before = count_missable(&w->player_bullets);
    shots2d_update(&w->player_bullets, dt, vec2((float)GAME_WIDTH, (float)GAME_HEIGHT), tune.bullet_offscreen_margin);
    int missed = before - count_missable(&w->player_bullets);
    for (int i = 0; i < missed; i++) {
        w->wave_shots_missed++;
        world_emit(w, EVT_SHOT_MISSED, 0, CENTER_X);
    }
}

/* Sparks and events for a shot hitting barrier segment 'seg'. 'who' is the
 * EVT_BARRIER_HIT value: 0 = player shot, 1 = enemy shot. */
static void barrier_hit_effects(World *w, const CellWallCell *seg, int who)
{
    particles_sparks(&w->particles, seg->pos, SPARK_GREEN, seg->hp > 0 ? tune.fx_sparks_wall_hit : tune.fx_sparks_wall_break, who == 0 ? 1.0f : -1.0f);
    world_emit(w, EVT_BARRIER_HIT, who, seg->pos.x);
    if (seg->hp == 0) {
        world_emit(w, EVT_BARRIER_BROKEN, 1, seg->pos.x);
    }
}

/* Walls/feature: every wall cell destroyed since the last tick breaks up
 * into falling glowing chips in the tier's colour. The Barriers only keep
 * a list of where (broken[]); turning that into particles is the World's
 * job, because the particle system lives here. Two chips a cell, fewer
 * when a lot broke at once (a march or a big blast) to spare the pool. */
void world_wall_debris(World *w)
{
    CellWall *b = &w->barriers.cw;
    const Color color = barriers_info(&w->barriers)->color;
    int chips = (b->broken_count > tune.fx_wall_chip_busy) ? 1 : 2;
    for (int i = 0; i < b->broken_count; i++) {
        particles_debris(&w->particles, b->broken[i], color, chips);
    }
    b->broken_count = 0;
}

/* A player shot hit something: it's used up, unless it's a laser bolt (M9),
 * which keeps going. Either way it can no longer count as a miss. */
static void use_shot(Bullet *b, bool laser)
{
    b->alive       = laser;
    b->flags &= ~BULLET_COUNTS_MISS;
}

/* Player shots can shoot down enemy shots (sparks where the two met). */
static void hit_enemy_shots(World *w, Bullet *b, Vec2 bullet_size, bool laser)
{
    const Vec2 shot_size = vec2(tune.bullet_hit_w, tune.bullet_hit_h);   /* enemy shots are always this size */
    for (int j = 0; j < BULLET_POOL_SIZE; j++) {
        Bullet *eb = &w->enemy_bullets.items[j];
        if (eb->alive && aabb_overlap(b->pos, bullet_size, eb->pos, shot_size)) {
            /* Sparks where the two shots met (halfway between them). */
            Vec2 mid = vec2_lerp(b->pos, eb->pos, 0.5f);
            particles_sparks(&w->particles, mid, SPARK_ORANGE, tune.fx_sparks_clash_orange, 0.0f);
            particles_sparks(&w->particles, mid, SPARK_CYAN, tune.fx_sparks_clash_cyan, 0.0f);
            world_emit(w, EVT_SHOT_CLASH, 0, mid.x);
            world_add_trauma(w, tune.shake_shot_down);
            use_shot(b, laser);
            eb->alive = false;
            world_add_score(w, tune.shot_clash_score);
            return;
        }
    }
}

/* Bombs, which then burst harmlessly in the air; missiles; and mines. A
 * shot mine still goes off (in the air, where it is: shoot them while
 * they're far away). */
static void hit_hazards(World *w, Bullet *b, Vec2 bullet_size, bool laser)
{
    const Vec2 bomb_size = vec2((tune.bomb_hit_size * WORLD_SCALE), (tune.bomb_hit_size * WORLD_SCALE));
    for (int j = 0; j < BOMB_MAX; j++) {
        Bomb *bomb = &w->hazards.bombs[j];
        if (bomb->alive && aabb_overlap(b->pos, bullet_size, bomb->pos, bomb_size)) {
            particles_sparks(&w->particles, bomb->pos, SPARK_PINK, tune.fx_sparks_bomb_shot, 0.0f);
            world_emit(w, EVT_BOMB_SHOT, 0, bomb->pos.x);   /* its own event: "Bullet Ballet" counts enemy SHOTS only */
            world_add_trauma(w, tune.shake_shot_down);
            use_shot(b, laser);
            bomb->alive = false;
            world_add_score(w, tune.bomb_shot_score);
            break;
        }
    }
    if (!b->alive) return;

    const Vec2 missile_size = vec2((tune.missile_hit_size * WORLD_SCALE), (tune.missile_hit_size * WORLD_SCALE));
    for (int j = 0; j < MISSILE_MAX && b->alive; j++) {
        Missile *m = &w->hazards.missiles[j];
        if (m->alive && aabb_overlap(b->pos, bullet_size, m->pos, missile_size)) {
            particles_sparks(&w->particles, m->pos, SPARK_PINK, tune.fx_sparks_missile_shot, 0.0f);
            world_emit(w, EVT_BOMB_SHOT, 1, m->pos.x);
            world_add_trauma(w, tune.shake_shot_down);
            use_shot(b, laser);
            m->alive = false;
            world_add_score(w, tune.missile_score);
        }
    }
    const Vec2 mine_size = vec2((tune.mine_hit_size * WORLD_SCALE), (tune.mine_hit_size * WORLD_SCALE));
    for (int j = 0; j < MINE_MAX && b->alive; j++) {
        Mine *m = &w->hazards.mines[j];
        if (m->alive && aabb_overlap(b->pos, bullet_size, m->pos, mine_size)) {
            world_emit(w, EVT_BOMB_SHOT, 2, m->pos.x);
            use_shot(b, laser);
            world_add_score(w, tune.mine_score);
            world_explode_mine(w, m);
        }
    }
}

/* Meteors (M11): big ones take two shots. */
static void hit_meteors(World *w, Bullet *b, Vec2 bullet_size, bool laser)
{
    for (int j = 0; j < METEOR_MAX && b->alive; j++) {
        Meteor *m = &w->wevent.meteors[j];
        if (!m->alive || !aabb_overlap(b->pos, bullet_size, m->pos, vec2(m->radius * 2.0f, m->radius * 2.0f))) continue;
        use_shot(b, laser);
        if (--m->hp > 0) {
            particles_sparks(&w->particles, m->pos, METEOR_SPARKS, tune.fx_sparks_meteor_hit, 0.0f);
            continue;
        }
        bool big = m->radius > 25.0f * WORLD_SCALE;
        m->alive = false;
        particles_explosion(&w->particles, m->pos, METEOR_SPARKS);
        world_emit(w, EVT_METEOR_DESTROYED, big ? 1 : 0, m->pos.x);
        world_add_score(w, big ? tune.meteor_big_score : tune.meteor_score);
    }
}

/* The first enemy the shot touches. One bullet, one hit, unless it can
 * pierce: then it goes on through, remembering this enemy so the next
 * ticks (while it still overlaps) don't hit it again. */
static void hit_enemies(World *w, Bullet *b, Vec2 bullet_size)
{
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive) continue;
        Vec2 enemy_pos = formation_enemy_pos(&w->formation, e);
        if (!aabb_overlap(b->pos, bullet_size, enemy_pos, enemy_hit_size(e->type))) continue;
        if (k == b->last_hit) continue;   /* a laser still passing through this one */

        b->flags &= ~BULLET_COUNTS_MISS;
        if (b->user > 0) {
            b->user--;
            b->last_hit = k;
        } else {
            b->alive = false;
        }
        EnemyState state = e->state;   /* read before the hit: formation_hit may kill it */
        if (!formation_hit(&w->formation, e)) {
            /* Only the shield took it. */
            particles_sparks(&w->particles, vec2(enemy_pos.x, enemy_pos.y + tune.fx_shield_hit_y), SPARK_CYAN, tune.fx_sparks_shield_hit, 1.0f);
            world_emit(w, EVT_ENEMY_DAMAGED, (int)e->type, enemy_pos.x);
            world_add_trauma(w, tune.shake_shield_hit);
            return;
        }
        world_enemy_destroyed(w, e, enemy_pos, state, true);
        return;
    }
}

void world_collide_player_bullets(World *w)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->player_bullets.items[i];
        if (!b->alive) continue;
        const Vec2 bullet_size = bullet_hit_size(b);
        /* A laser bolt (M9) goes THROUGH shots, bombs, missiles and mines,
         * destroying them, and pierces enemies; walls and the boss stop it.
         * Each step below may use the shot up, so check before the next. */
        const bool laser = (b->kind == BULLET_LASER);

        hit_enemy_shots(w, b, bullet_size, laser);
        if (!b->alive) continue;

        /* Barriers stop the player's shots too (one shot, one cell hit),
         * except one-way walls (Phase and Aegis tiers): shots pass up
         * through those, so cover becomes somewhere to fight from. */
        const CellWallCell *seg = barriers_info(&w->barriers)->one_way ? NULL
                                  : cellwall_hit_box(&w->barriers.cw, b->pos, bullet_size, 1, true);
        if (seg != NULL) {
            barrier_hit_effects(w, seg, 0);
            b->alive = false;
            continue;
        }

        hit_hazards(w, b, bullet_size, laser);
        if (!b->alive) continue;
        hit_meteors(w, b, bullet_size, laser);
        if (!b->alive) continue;

        if (powerups_shoot_carrier(w, b, bullet_size)) continue;
        if (world_shoot_boss(w, b, bullet_size)) continue;
        hit_enemies(w, b, bullet_size);
    }
}

/* Returns true if the player was hit this tick. */
bool world_collide_enemy_bullets(World *w)
{
    /* The walls and the ground stop enemy shots even while the ship is
     * blinking (invulnerable); only the hit on the ship is skipped then.
     * (Walls/feature: before, the early return here let shots fly through
     * the walls for the 2 s after every respawn.) */
    const bool vulnerable = w->player.invuln_timer <= 0.0f;
    const Vec2 bullet_size = vec2(tune.bullet_hit_w, tune.bullet_hit_h);
    const Vec2 player_size = vec2(tune.player_hit_w, tune.player_hit_h);

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->enemy_bullets.items[i];
        if (!b->alive) continue;
        const CellWallCell *seg = cellwall_hit_box(&w->barriers.cw, b->pos, bullet_size, 1, false);
        if (seg != NULL) {                  /* the barrier took it */
            barrier_hit_effects(w, seg, 1);
            b->alive = false;
            continue;
        }
        if (b->pos.y > WORLD_GROUND_Y) {          /* bullets fizzle at the ground line */
            particles_sparks(&w->particles, vec2(b->pos.x, WORLD_GROUND_Y), SPARK_ORANGE, tune.fx_sparks_bullet_fizzle, -1.0f);
            world_emit(w, EVT_BULLET_FIZZLE, 0, b->pos.x);
            b->alive = false;
            continue;
        }
        if (vulnerable && aabb_overlap(b->pos, bullet_size, w->player.pos, player_size)) {
            b->alive = false;
            return true;
        }
    }
    return false;
}
