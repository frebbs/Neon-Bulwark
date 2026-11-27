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
#define BOMB_PITY_DROPS      15        /* M11: never more capsules than this in a row without a smart bomb */
#define STORAGE_FULL_SCORE    250      /* a special caught with every slot full */

/* Specials. */
#define SLOWMO_FACTOR        0.4f      /* the enemy side runs at this speed */
#define SHIELD_POP_INVULN    1.2f      /* seconds of safety after the shield pops */
#define SMART_BOMB_BOSS      0.12f     /* the smart bomb takes this share of a boss's health */

/* Bonuses (stage 3, numbers agreed). */
#define COMBO_WINDOW         2.0f      /* seconds allowed between two kills of a chain */
#define COMBO_MAX            8
/* Kills in a chain needed for each multiplier: x2 after 4, x3 after 9 ...
 * x8 after 49. Each step takes one kill more than the last, so x8 needs
 * nearly a whole wave without a 2-second gap: a feat, not the resting state
 * (game review G-06: with a flat 4 kills per step, x8 came at 28 kills and
 * the attract-mode bot sat on it from wave 1). Index = multiplier. */
static const int COMBO_KILLS_FOR[COMBO_MAX + 1] = { 0, 0, 4, 9, 15, 22, 30, 39, 49 };
#define FIRST_LIFE_SCORE     20000
#define LIFE_SCORE_STEP      50000     /* then every 50,000 */
#define EXTRA_LIVES_MAX      2         /* lives can go up to the starting number (world_start_lives, ship included) + this */
#define ONE_UP_AT_CAP_SCORE  1000      /* a 1-UP caught with lives already at the cap */
#define MEDAL_CHANCE         0.10f     /* per kill */
#define MEDAL_MAX_FALLING    3
#define MEDAL_VALUE          100       /* x the chain: 100, 200, 300... */
#define MEDAL_CHAIN_CAP      20        /* ...up to 2,000 a medal */

/* What a medal is worth as the 'chain'-th in a row: 100 x the chain (up to
 * MEDAL_CHAIN_CAP), + 50% per MEDALS upgrade rank. */
static int medal_value(const World *w, int chain)
{
    float bonus = 1.0f + 0.5f * (float)upgrade_rank(&w->upgrades, UPG_MEDALS);
    return (int)((float)(MEDAL_VALUE * SDL_min(chain, MEDAL_CHAIN_CAP)) * bonus + 0.5f);
}

int world_next_medal_value(const World *w)
{
    return medal_value(w, w->medal_chain + 1);
}
#define CARRIER_CHANCE       0.65f     /* a formation wave has a carrier: about 2 waves in 3 */
#define CARRIER_SCORE        500

/* Upgrades (stage 4). */
#define UPGRADE_INPUT_DELAY  0.8f      /* the pick screen ignores FIRE this long (you were just firing) */
#define MAGNET_RANGE         180.0f    /* + 100 per rank: how close a capsule must be to drift */
#define MAGNET_PULL          160.0f    /* + 100 per rank: sideways drift, units per second */

static const Color SPARK_WHITE = { 1.0f, 1.0f, 1.0f, 1.0f };

static void hit_carrier(World *w, Vec2 where);   /* below, with the other bonuses */

/* True while the ship is destroyed or the game is over: shots still in
 * flight may still score, but must not change the run (review P4-02: a
 * posthumous kill crossing 20,000 used to give a life and undo the game over). */
static bool run_paused(const World *w)
{
    return w->phase == PHASE_PLAYER_DEAD || w->phase == PHASE_GAME_OVER;
}

bool powerups_drop(World *w, Vec2 pos)
{
    /* M11: the smart bomb (the capsule that clears most of a wave) gets
     * more likely as the waves get bigger and harder: its weight grows from
     * 5 to 16 of ~100 with the wave's pressure. And it's never TOO rare:
     * after BOMB_PITY_DROPS capsules without one, the next one is a bomb. */
    PickupType what;
    if (w->drops_since_bomb >= BOMB_PITY_DROPS) {
        what = PICKUP_BOMB;
    } else {
        int weight = pickup_weight(PICKUP_BOMB) + (int)(11.0f * wave_pressure(w->wave, w->difficulty) + 0.5f);
        what = pickup_choose_bomb_weight(&w->drop_rng, weight);
    }
    if (pickups_spawn(&w->pickups, pos, what) == NULL) {
        return false;
    }
    w->drops_since_bomb = (what == PICKUP_BOMB) ? 0 : w->drops_since_bomb + 1;
    world_emit(w, EVT_PICKUP_DROPPED, (int)what, pos.x);
    return true;
}

void powerups_maybe_drop(World *w, Vec2 pos, EnemyType type)
{
    if (run_paused(w)) {
        return;   /* no random capsules or medals from posthumous kills */
    }
    /* Medals have their own roll (and their own limit), before the capsule's. */
    if (pickups_count_type(&w->pickups, PICKUP_MEDAL) < MEDAL_MAX_FALLING &&
        rng_float01(&w->drop_rng) < MEDAL_CHANCE) {
        pickups_spawn(&w->pickups, vec2(pos.x + 18.0f, pos.y), PICKUP_MEDAL);
    }
    int capsules = pickups_count(&w->pickups) - pickups_count_type(&w->pickups, PICKUP_MEDAL);
    if (capsules >= PICKUP_MAX_FALLING) {
        return;   /* enough on screen already; this kill doesn't count towards the pity */
    }
    float lucky  = 1.0f + 0.25f * (float)upgrade_rank(&w->upgrades, UPG_LUCKY);
    float chance = pickup_drop_chance(type) * world_profile(w)->drop_rate * lucky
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
    if (c->type != PICKUP_MEDAL) {   /* medals have their own event and sound */
        world_emit(w, EVT_POWERUP_COLLECTED, (int)c->type, c->pos.x);
    }
    if (c->type == PICKUP_MEDAL) {
        w->medal_chain = SDL_min(w->medal_chain + 1, 999);
        int points = medal_value(w, w->medal_chain);
        world_emit(w, EVT_MEDAL_COLLECTED, points, c->pos.x);
        world_add_score(w, points);
    } else if (c->type == PICKUP_ONE_UP) {
        if (w->lives < world_start_lives(w) + EXTRA_LIVES_MAX) {
            w->lives++;
            world_emit(w, EVT_EXTRA_LIFE, 1, c->pos.x);   /* 1 = from a capsule */
        } else {
            world_add_score(w, ONE_UP_AT_CAP_SCORE);
        }
    } else if (!pickup_is_special(c->type)) {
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
    if (w->carrier.active) {
        hit_carrier(w, w->carrier.pos);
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
        w->slowmo_time = SLOWMO_TIME * w->player.mods.duration;
        break;
    case PICKUP_REPAIR:
        /* Fresh walls, even on a NO COVER wave: the player paid for them. */
        {
            /* Sliding walls come back where they were in their swing. */
            float swing = w->barriers.move_time;
            world_build_walls(w);
            barriers_set_move_time(&w->barriers, swing);
        }
        for (int i = 0; i < w->barriers.wall_count; i++) {
            particles_sparks(&w->particles,
                             vec2((float)GAME_WIDTH * (float)(i + 1) / (float)(w->barriers.wall_count + 1) + w->barriers.shift, WORLD_BARRIER_Y),
                             pickup_color(PICKUP_REPAIR), 14, 0.0f);
        }
        break;
    default:
        break;   /* weapons: never stored (can_use_special refuses them) */
    }
}

/* Capsules near the ship: the MAGNET upgrade's pull, then catching. */
static void collect_pickups(World *w, float dt)
{
    /* MAGNET upgrade: capsules and medals near the ship drift sideways
     * towards it (they still fall at their own speed). */
    int magnet = upgrade_rank(&w->upgrades, UPG_MAGNET);
    if (magnet > 0) {
        float range = MAGNET_RANGE + 100.0f * (float)magnet, pull = MAGNET_PULL + 100.0f * (float)magnet;
        for (int i = 0; i < PICKUP_MAX; i++) {
            Pickup *c = &w->pickups.items[i];
            float dx = w->player.pos.x - c->pos.x;
            if (!c->alive || vec2_length(vec2_sub(w->player.pos, c->pos)) > range) continue;
            float step = SDL_min(SDL_fabsf(dx), pull * dt);   /* never overshoot the ship */
            c->pos.x += dx < 0.0f ? -step : step;
        }
    }

    const Vec2 catch_size  = vec2(PICKUP_SIZE * 1.25f, PICKUP_SIZE);
    /* The ship's catch area: its own box, stretched DOWN to the ground
     * line, so a capsule lying on the ground under the ship is always
     * caught. (Its box alone stopped reaching the ground in M11, when
     * WORLD_SCALE shrank both the ship and the capsules.) */
    const float catch_top    = w->player.pos.y - PLAYER_HIT_H * 0.5f;
    const Vec2  catch_centre = vec2(w->player.pos.x, (catch_top + WORLD_GROUND_Y) * 0.5f);
    const Vec2  player_size  = vec2(PLAYER_HIT_W, WORLD_GROUND_Y - catch_top);
    for (int i = 0; i < PICKUP_MAX; i++) {
        Pickup *c = &w->pickups.items[i];
        if (c->alive && aabb_overlap(c->pos, catch_size, catch_centre, player_size)) {
            catch_pickup(w, c);
        }
    }
}

/* The slot keys and USE: choose a stored special, fire it off. */
static void use_storage(World *w, const Input *input)
{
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
}

/* The combo window and slow-mo run down. */
static void run_timers(World *w, float dt)
{
    /* The combo chain breaks if no kill comes in time. */
    if (w->combo_timer > 0.0f) {
        w->combo_timer -= dt;
        if (w->combo_timer <= 0.0f) {
            w->combo_timer = 0.0f;
            w->combo_kills = 0;
            if (w->combo > 1) {
                w->combo = 1;
                world_emit(w, EVT_COMBO_CHANGED, 1, w->player.pos.x);
            }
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

void powerups_update(World *w, const Input *input, float dt, bool can_collect, bool can_use)
{
    int missed = pickups_update(&w->pickups, dt, WORLD_GROUND_Y);
    if (missed > 0 && w->medal_chain > 0) {
        w->medal_chain = 0;   /* a medal hit the ground: the chain is broken */
        world_emit(w, EVT_MEDAL_LOST, 0, w->player.pos.x);
    }
    if (can_collect) collect_pickups(w, dt);
    if (!can_use) return;
    use_storage(w, input);
    run_timers(w, dt);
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
    /* A death breaks the combo chain too. */
    w->combo_kills = 0;
    w->combo_timer = 0.0f;
    if (w->combo > 1) {
        w->combo = 1;
        world_emit(w, EVT_COMBO_CHANGED, 1, w->player.pos.x);
    }
}

/* ---------------------------------------------------------------------------
 * Stage 3: bonuses
 * --------------------------------------------------------------------------- */

void powerups_new_game(World *w)
{
    pickups_clear(&w->pickups);
    storage_clear(&w->storage);   /* only a NEW GAME empties the slots (not a death) */
    w->slowmo_time     = 0.0f;
    w->combo           = 1;
    w->combo_kills     = 0;
    w->combo_timer     = 0.0f;
    w->medal_chain     = 0;
    w->next_life_score = FIRST_LIFE_SCORE;
    w->carrier         = (Carrier){0};
    w->carrier_timer   = -1.0f;
    w->upgrades        = (Upgrades){0};
    w->wave_shield_owed = false;
    w->offer_count     = 0;
}

/* This wave's carrier: the old one (if any) is gone, and maybe a new one
 * is scheduled. Shared by a normal wave start and a landing restart
 * (review P4-01), so both use the drop stream the same way. */
static void schedule_carrier(World *w)
{
    w->carrier.active = false;   /* last wave's carrier (if any) is gone */
    w->carrier_timer  = -1.0f;
    if (w->wave_def.kind != WAVE_FORMATION) {
        return;   /* no carrier on boss waves */
    }
    /* Both draws always happen (whatever the first gives), so the drop
     * stream stays in step from wave to wave. */
    bool  comes = rng_float01(&w->drop_rng) < CARRIER_CHANCE;
    float when  = rng_float_range(&w->drop_rng, 10.0f, 25.0f);
    if (comes) {
        w->carrier_timer = when;
    }
}

void powerups_wave_started(World *w)
{
    if (upgrade_rank(&w->upgrades, UPG_SHIELD_START) > 0 || ship_def(w->ship)->wave_shield) {
        w->player.shield = true;   /* START SHIELDED (or the Juggernaut, M11): a fresh bubble every wave */
    }
    schedule_carrier(w);
}

void powerups_wave_restarted(World *w)
{
    /* The ship is a wreck right now (the landing cost a life) and
     * player_init on respawn would wipe a shield given now, so START
     * SHIELDED is OWED and paid in powerups_on_respawn. */
    w->wave_shield_owed = upgrade_rank(&w->upgrades, UPG_SHIELD_START) > 0 || ship_def(w->ship)->wave_shield;
    schedule_carrier(w);
}

void powerups_on_respawn(World *w)
{
    /* M11: the Juggernaut's shield comes with every new ship, not just
     * every wave (player_init on respawn took the old one away). */
    if (ship_def(w->ship)->wave_shield) w->player.shield = true;
    if (w->wave_shield_owed) {
        w->player.shield   = true;
        w->wave_shield_owed = false;
    }
    /* An extra-life threshold crossed while the ship was a wreck was
     * deferred (review P4-02): pay it now that the ship is back. */
    powerups_check_extra_life(w);
}

int powerups_register_kill(World *w)
{
    if (run_paused(w)) {
        return 1;   /* a posthumous kill scores plainly and starts no chain */
    }
    /* Within the window: the chain goes on. Otherwise this kill starts a new one. */
    w->combo_kills = (w->combo_timer > 0.0f) ? w->combo_kills + 1 : 1;
    w->combo_timer = COMBO_WINDOW;
    int level = 1;
    while (level < COMBO_MAX && w->combo_kills >= COMBO_KILLS_FOR[level + 1]) level++;
    if (level != w->combo) {
        w->combo = level;
        world_emit(w, EVT_COMBO_CHANGED, level, w->player.pos.x);
    }
    return w->combo;
}

void powerups_check_extra_life(World *w)
{
    if (run_paused(w)) {
        return;   /* deferred: the threshold isn't used up; powerups_on_respawn checks again */
    }
    /* 'while', not 'if': one big score jump could pass two thresholds. */
    while (w->score >= w->next_life_score) {
        w->next_life_score += LIFE_SCORE_STEP;
        if (w->lives < world_start_lives(w) + EXTRA_LIVES_MAX) {
            w->lives++;
            world_emit(w, EVT_EXTRA_LIFE, 0, w->player.pos.x);   /* 0 = from the score */
        }
    }
}

/* The carrier went down: points, a guaranteed capsule, a show. */
static void carrier_destroyed(World *w)
{
    Vec2 at = w->carrier.pos;
    particles_explosion(&w->particles, at, (Color){ 1.0f, 0.78f, 0.3f, 1.0f });
    particles_sparks(&w->particles, at, SPARK_WHITE, 20, 0.0f);
    world_emit(w, EVT_CARRIER_DESTROYED, 0, at.x);
    world_add_trauma(w, 0.35f);
    world_add_score(w, CARRIER_SCORE);
    /* The cargo: always dropped, even past the usual 2-capsule limit. */
    powerups_drop(w, vec2(at.x, at.y + 30.0f));
}

/* One hit on the carrier from anything (a shot or the smart bomb). */
static void hit_carrier(World *w, Vec2 where)
{
    if (carrier_hit(&w->carrier)) {
        carrier_destroyed(w);
    } else {
        particles_sparks(&w->particles, where, SPARK_WHITE, 8, 1.0f);
        world_emit(w, EVT_CARRIER_DAMAGED, 0, where.x);
    }
}

bool powerups_shoot_carrier(World *w, Bullet *b, Vec2 bullet_size)
{
    if (!w->carrier.active ||
        !aabb_overlap(b->pos, bullet_size, w->carrier.pos, vec2(CARRIER_HIT_W, CARRIER_HIT_H))) {
        return false;
    }
    b->alive = false;   /* even a laser stops here: it's a big armoured hull */
    b->counts_miss = false;
    hit_carrier(w, b->pos);
    return true;
}

void powerups_update_carrier(World *w, float enemy_dt)
{
    if (w->carrier_timer > 0.0f) {
        w->carrier_timer -= enemy_dt;
        if (w->carrier_timer <= 0.0f) {
            w->carrier_timer = -1.0f;
            float dir = rng_float01(&w->drop_rng) < 0.5f ? 1.0f : -1.0f;
            carrier_launch(&w->carrier, dir);
            world_emit(w, EVT_CARRIER_APPEARED, 0, w->carrier.pos.x);
        }
    }
    if (carrier_update(&w->carrier, enemy_dt)) {
        world_emit(w, EVT_CARRIER_ESCAPED, 0, w->carrier.pos.x);
    }
}

/* ---------------------------------------------------------------------------
 * Stage 4: upgrades
 * --------------------------------------------------------------------------- */

void powerups_apply_upgrades(World *w)
{
    const Upgrades *u = &w->upgrades;
    const ShipDef *ship = ship_def(w->ship);   /* M11: the ship's own speed and gun rate, under the upgrades */
    w->player.mods = (PlayerMods){
        .speed       = ship->speed * (1.0f + 0.10f * (float)upgrade_rank(u, UPG_SPEED)),
        .cooldown    = ship->cooldown * (1.0f - 0.10f * (float)upgrade_rank(u, UPG_COOLDOWN)),
        .extra_shots = upgrade_rank(u, UPG_EXTRA_SHOT),
        .duration    = 1.0f + 0.25f * (float)upgrade_rank(u, UPG_DURATION),
    };
    w->storage.capacity = STORAGE_SLOTS + upgrade_rank(u, UPG_STORAGE);
}

int powerups_wall_hp(const World *w)
{
    return world_profile(w)->barrier_hp + upgrade_rank(&w->upgrades, UPG_WALLS);
}

bool powerups_offer_upgrades(World *w)
{
    w->offer_count    = upgrade_offer(&w->upgrades, &w->drop_rng, w->offer);
    w->offer_selected = w->offer_count / 2;   /* start on the middle card */
    if (w->offer_count == 0) {
        return false;   /* everything is maxed: no pick screen */
    }
    world_emit(w, EVT_UPGRADE_OFFERED, w->offer_count, (float)GAME_WIDTH * 0.5f);
    return true;
}

bool powerups_update_upgrade_pick(World *w, const Input *input)
{
    int dir = (input_pressed(input, ACTION_MOVE_RIGHT) ? 1 : 0) - (input_pressed(input, ACTION_MOVE_LEFT) ? 1 : 0);
    if (dir != 0 && w->offer_count > 1) {
        w->offer_selected = (w->offer_selected + dir + w->offer_count) % w->offer_count;
        world_emit(w, EVT_UPGRADE_SELECTED, w->offer_selected, (float)GAME_WIDTH * 0.5f);
    }
    bool take = input_pressed(input, ACTION_FIRE) || input_pressed(input, ACTION_CONFIRM);
    if (!take || w->phase_time < UPGRADE_INPUT_DELAY || w->offer_count == 0) {
        return false;
    }
    UpgradeId id = w->offer[w->offer_selected];
    upgrade_take(&w->upgrades, id);
    powerups_apply_upgrades(w);
    world_emit(w, EVT_UPGRADE_CHOSEN, (int)id, (float)GAME_WIDTH * 0.5f);
    w->offer_count = 0;
    return true;
}
