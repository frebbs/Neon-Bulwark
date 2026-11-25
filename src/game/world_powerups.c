/* =============================================================================
 * game/world_powerups.c: the World's power-up RULES (M9)
 *
 * Capsules dropping and being caught, the storage slots, and what each
 * special does when used. Split out of world.c, which was getting long; the
 * helpers both files need are in world_internal.h.
 *
 *   kill -> powerups_maybe_drop -> capsule falls -> caught -> weapon (now)
 *                                                          -> special -> Storage
 *   USE  -> the selected special: shield / drones / smart bomb / slow-mo / repair
 * ============================================================================= */

#include "game/world_internal.h"

/* Power-up drops. The chance per kill is pickup_drop_chance (by enemy type)
 * x the difficulty's drop_rate, plus PICKUP_PITY for every kill since the
 * last drop, so a long dry spell can't last for ever. */
#define PICKUP_MAX_FALLING      2      /* never more capsules than this in play */
#define PICKUP_PITY         0.003f
#define STORAGE_FULL_SCORE    250      /* a special caught with every slot full */

/* Specials. */
#define SLOWMO_FACTOR        0.4f      /* the enemy side runs at this speed */
#define SHIELD_POP_INVULN    1.2f      /* seconds of safety after the shield pops */
#define SMART_BOMB_BOSS      0.12f     /* the smart bomb takes this share of a boss's health */

static const Color SPARK_WHITE = { 1.0f, 1.0f, 1.0f, 1.0f };

bool powerups_drop(World *w, Vec2 pos)
{
    PickupType what = pickup_choose(&w->drop_rng);
    if (pickups_spawn(&w->pickups, pos, what) == NULL) {
        return false;
    }
    world_emit(w, EVT_PICKUP_DROPPED, (int)what, pos.x);
    return true;
}

void powerups_maybe_drop(World *w, Vec2 pos, EnemyType type)
{
    if (pickups_count(&w->pickups) >= PICKUP_MAX_FALLING) {
        return;   /* enough on screen already; this kill doesn't count towards the pity */
    }
    float chance = pickup_drop_chance(type) * world_profile(w)->drop_rate
                 + PICKUP_PITY * (float)w->kills_since_drop;
    if (rng_float01(&w->drop_rng) >= chance) {
        w->kills_since_drop++;
        return;
    }
    if (powerups_drop(w, pos)) {
        w->kills_since_drop = 0;
    }
}

/* The ship caught capsule 'c'. */
static void catch_pickup(World *w, Pickup *c)
{
    c->alive = false;
    particles_sparks(&w->particles, c->pos, pickup_color(c->type), 16, 0.0f);
    world_emit(w, EVT_POWERUP_COLLECTED, (int)c->type, c->pos.x);
    if (!pickup_is_special(c->type)) {
        player_give_weapon(&w->player, pickup_weapon(c->type));
    } else if (storage_add(&w->storage, c->type)) {
        world_emit(w, EVT_SPECIAL_STORED, (int)c->type, c->pos.x);
    } else {
        /* Every slot is full: it turns into points instead of being lost. */
        world_emit(w, EVT_STORAGE_FULL, (int)c->type, c->pos.x);
        world_add_score(w, STORAGE_FULL_SCORE);
    }
}

/* The smart bomb: every enemy shot and hazard in the air is gone, every
 * enemy takes one hit (most die: no drops from these kills, or one bomb
 * would rain capsules), and a boss loses SMART_BOMB_BOSS of its health. */
static void smart_bomb(World *w)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->enemy_bullets.items[i];
        if (b->alive && i % 3 == 0) particles_sparks(&w->particles, b->pos, SPARK_WHITE, 2, 0.0f);
        b->alive = false;
    }
    hazards_clear_bombs(&w->hazards);   /* bombs, mines, missiles (blasts already going off keep fading) */

    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive) continue;
        Vec2 pos = formation_enemy_pos(&w->formation, e);
        if (pos.y < -40.0f) continue;   /* off the top of the screen: out of reach */
        EnemyState state = e->state;
        if (formation_hit(&w->formation, e)) {
            world_enemy_destroyed(w, e, pos, state, false);
        } else {
            world_emit(w, EVT_ENEMY_DAMAGED, (int)e->type, pos.x);
        }
    }
    if (w->boss.state == BOSS_FIGHTING) {
        int damage = SDL_max((int)((float)w->boss.max_hp * SMART_BOMB_BOSS), 1);
        world_emit(w, EVT_BOSS_DAMAGED, 0, w->boss.pos.x);
        if (boss_damage(&w->boss, damage)) {
            world_boss_defeated(w);
        }
    }
    /* A white flash ring out from the ship, and a big shake. */
    particles_explosion(&w->particles, w->player.pos, SPARK_WHITE);
    particles_sparks(&w->particles, w->player.pos, SPARK_WHITE, 40, 0.0f);
    world_add_trauma(w, 0.8f);
}

/* Whether special 'type' can be used right now. If not, it stays in its slot. */
static bool can_use_special(const World *w, PickupType type)
{
    if (!pickup_is_special(type)) return false;           /* weapons never sit in storage */
    if (type == PICKUP_SHIELD && w->player.shield) return false;   /* one bubble at a time */
    return true;
}

/* Uses special 'type' (can_use_special said yes). */
static void use_special(World *w, PickupType type)
{
    switch (type) {
    case PICKUP_SHIELD:
        w->player.shield = true;
        break;
    case PICKUP_DRONES:
        player_launch_drones(&w->player);     /* already out: their time is refilled */
        break;
    case PICKUP_BOMB:
        smart_bomb(w);
        break;
    case PICKUP_SLOWMO:
        w->slowmo_time = SLOWMO_TIME;
        break;
    case PICKUP_REPAIR:
        /* Fresh walls, even on a NO COVER wave: the player paid for them. */
        barriers_reset(&w->barriers, WORLD_BARRIER_Y, world_profile(w)->barrier_hp);
        for (int i = 0; i < 4; i++) {
            particles_sparks(&w->particles, vec2((float)GAME_WIDTH * (float)(i + 1) / 5.0f, WORLD_BARRIER_Y),
                             pickup_color(PICKUP_REPAIR), 14, 0.0f);
        }
        break;
    default:
        break;   /* weapons: never stored (can_use_special refuses them) */
    }
}

void powerups_update(World *w, const Input *input, float dt, bool can_collect, bool can_use)
{
    pickups_update(&w->pickups, dt, WORLD_GROUND_Y);

    if (can_collect) {
        const Vec2 catch_size  = vec2(PICKUP_SIZE * 1.25f, PICKUP_SIZE);
        const Vec2 player_size = vec2(PLAYER_HIT_W, PLAYER_HIT_H);
        for (int i = 0; i < PICKUP_MAX; i++) {
            Pickup *c = &w->pickups.items[i];
            if (c->alive && aabb_overlap(c->pos, catch_size, w->player.pos, player_size)) {
                catch_pickup(w, c);
            }
        }
    }

    if (!can_use) return;

    /* Choosing a slot. */
    int dir = (input_pressed(input, ACTION_SLOT_NEXT) ? 1 : 0) - (input_pressed(input, ACTION_SLOT_PREV) ? 1 : 0);
    if (dir != 0 && storage_cycle(&w->storage, dir)) {
        world_emit(w, EVT_SLOT_SELECTED, w->storage.selected, w->player.pos.x);
    }

    /* Using the selected special. */
    if (input_pressed(input, ACTION_USE)) {
        PickupType type;
        if (storage_selected(&w->storage, &type) && can_use_special(w, type)) {
            /* Reported BEFORE it acts, so the "used" sound always comes
             * first (a smart bomb's kills follow it in the queue). */
            world_emit(w, EVT_SPECIAL_USED, (int)type, w->player.pos.x);
            storage_remove_selected(&w->storage);
            use_special(w, type);
        } else {
            world_emit(w, EVT_SPECIAL_DENIED, 0, w->player.pos.x);
        }
    }

    /* Slow-mo runs down. (The drones count down in player.c; world.c
     * reports when they're gone.) */
    if (w->slowmo_time > 0.0f) {
        w->slowmo_time -= dt;
        if (w->slowmo_time <= 0.0f) {
            w->slowmo_time = 0.0f;
            world_emit(w, EVT_POWERUP_EXPIRED, PICKUP_SLOWMO, w->player.pos.x);
        }
    }
}

bool powerups_absorb_hit(World *w)
{
    if (!w->player.shield) {
        return false;
    }
    w->player.shield = false;
    w->player.invuln_timer = SHIELD_POP_INVULN;   /* a moment to get clear */
    particles_sparks(&w->particles, w->player.pos, pickup_color(PICKUP_SHIELD), 24, 0.0f);
    world_emit(w, EVT_SHIELD_BROKEN, 0, w->player.pos.x);
    world_add_trauma(w, 0.4f);
    return true;
}

float powerups_enemy_dt(const World *w, float dt)
{
    return w->slowmo_time > 0.0f ? dt * SLOWMO_FACTOR : dt;
}

void powerups_on_death(World *w)
{
    w->slowmo_time = 0.0f;   /* the shield, drones and weapon go with the Player (player_init on respawn) */
}
