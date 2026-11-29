/* =============================================================================
 * tests/test_powerups.c: weapons, capsules, drops and stored specials (M9)
 *
 * Headless tests: weapon levels and timers, spread and laser, misses,
 * capsules falling and being caught, drops, the storage slots and every
 * special (shield, drones, smart bomb, slow-mo, repair).
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/world_internal.h"   /* white-box: the combo test calls powerups_register_kill directly */
#include "audio/sound_events.h"
#include "common.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* ---------------------------------------------------------------------------
 * Weapons
 * --------------------------------------------------------------------------- */

static void test_weapon_levels(void)
{
    Player p;
    player_init(&p, SHIP_VANGUARD);
    CHECK(p.weapon == WEAPON_BASIC && p.weapon_level == 1);

    player_give_weapon(&p, WEAPON_BASIC);           /* not a power-up: nothing changes */
    CHECK(p.weapon == WEAPON_BASIC && p.weapon_time == 0.0f);

    player_give_weapon(&p, WEAPON_RAPID);
    CHECK(p.weapon == WEAPON_RAPID && p.weapon_level == 1 && p.weapon_time == tune.weapon_time);
    p.weapon_time = 2.0f;
    player_give_weapon(&p, WEAPON_RAPID);           /* the same again: level up, timer refilled */
    CHECK(p.weapon_level == 2 && p.weapon_time == tune.weapon_time);
    player_give_weapon(&p, WEAPON_RAPID);
    player_give_weapon(&p, WEAPON_RAPID);           /* already at the top */
    CHECK(p.weapon_level == WEAPON_MAX_LEVEL);
    player_give_weapon(&p, WEAPON_SPREAD);          /* a different one: replaces, level 1 */
    CHECK(p.weapon == WEAPON_SPREAD && p.weapon_level == 1);

    /* Every row of the table makes sense. */
    for (int t = 0; t < WEAPON_COUNT; t++) {
        for (int l = 1; l <= WEAPON_MAX_LEVEL; l++) {
            const WeaponLevel *lv = weapon_level((WeaponType)t, l);
            CHECK(lv->shots >= 1 && lv->shots <= lv->max_shots && lv->cooldown > 0.05f);
            CHECK(lv->max_shots <= BULLET_POOL_SIZE);
        }
        CHECK(weapon_def((WeaponType)t)->name != NULL);
    }
    /* Out of range: the basic gun, never a crash. */
    CHECK(weapon_def((WeaponType)99) == weapon_def(WEAPON_BASIC));
    CHECK(weapon_level(WEAPON_RAPID, 0) == weapon_level(WEAPON_RAPID, 1));
    CHECK(weapon_level(WEAPON_RAPID, 9) == weapon_level(WEAPON_RAPID, WEAPON_MAX_LEVEL));
}

/* The fan: 3 then 5 shots, symmetric, only the middle one can be a miss. */
static void test_spread_fan(void)
{
    BulletPool pool;
    shots2d_clear(&pool);
    CHECK(weapon_fire(WEAPON_SPREAD, 1, &pool, vec2(500.0f, 900.0f), 0) == 3);
    int missable = 0;
    float sum_vx = 0.0f;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *b = &pool.items[i];
        if (!b->alive) continue;
        missable += (b->flags & BULLET_COUNTS_MISS) ? 1 : 0;
        sum_vx   += b->vel.x;
        CHECK(b->vel.y < 0.0f);   /* every shot goes up */
    }
    CHECK(missable == 1);
    CHECK(SDL_fabsf(sum_vx) < 0.01f);   /* symmetric: sideways speeds cancel out */

    shots2d_clear(&pool);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 5);
    /* The on-screen limit: 15 at level 2 = 3 fans, the 4th doesn't fit. */
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 5);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 5);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 0);

    /* Laser bolts are their own kind and pierce. */
    shots2d_clear(&pool);
    CHECK(weapon_fire(WEAPON_LASER, 1, &pool, vec2(500.0f, 900.0f), 0) == 1);
    CHECK(pool.items[0].kind == BULLET_LASER && pool.items[0].user == weapon_level(WEAPON_LASER, 1)->pierce);
    CHECK(bullet_hit_size(&pool.items[0]).y == tune.laser_hit_h);
    /* Enemy-style spawns keep the defaults. */
    Bullet *plain = bullet_spawn(&pool, vec2(0.0f, 0.0f), vec2(0.0f, 100.0f));
    CHECK(plain != NULL && plain->kind == BULLET_SHOT && plain->user == 0 && plain->last_hit == -1 && (plain->flags & BULLET_COUNTS_MISS));
}

/* Counts shots fired while FIRE is held for 'ticks' ticks. */
static int shots_while_holding(World *w, Input *in, int ticks)
{
    int shots = 0;
    for (int t = 0; t < ticks; t++) {
        tick_held(w, in, true);
        shots += count_events_of(w, EVT_SHOT_FIRED, -1);
        CHECK(shots2d_count(&w->player_bullets) <= weapon_level(w->player.weapon, w->player.weapon_level)->max_shots);
    }
    return shots;
}

static void test_rapid_fire(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 7, DIFFICULTY_NORMAL, false);
    skip_intro_held(&w, &in);
    hide_formation(&w);

    /* The basic gun: holding fire for a second is ONE shot. */
    CHECK(shots_while_holding(&w, &in, GAME_TICK_RATE) == 1);
    tick_held(&w, &in, false);   /* let go */

    /* Rapid fire: holding keeps firing (0.13 s apart at level 1: ~7 a second). */
    player_give_weapon(&w.player, WEAPON_RAPID);
    int rapid = shots_while_holding(&w, &in, GAME_TICK_RATE);
    CHECK(rapid >= 6 && rapid <= 8);
    CHECK(count_events_of(&w, EVT_SHOT_FIRED, WEAPON_RAPID) <= 1);   /* the events say which weapon */
    printf("  rapid fire level 1: %d shots in 1 s held\n", rapid);

    player_give_weapon(&w.player, WEAPON_RAPID);
    player_give_weapon(&w.player, WEAPON_RAPID);   /* level 3 */
    int rapid3 = shots_while_holding(&w, &in, GAME_TICK_RATE);
    CHECK(rapid3 > rapid);
    printf("  rapid fire level 3: %d shots in 1 s held\n", rapid3);
}

/* Fires one volley with 'weapon' at 'level' into empty sky and returns how
 * many misses the World counted. */
static int misses_for_one_volley(WeaponType weapon, int level)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 11, DIFFICULTY_NORMAL, false);
    skip_intro_held(&w, &in);
    hide_formation(&w);
    w.barriers = (Barriers){0};   /* no walls in the way either */
    w.player.weapon = weapon;
    w.player.weapon_level = level;
    w.player.weapon_time = tune.weapon_time;
    tick_held(&w, &in, true);
    int volley = shots2d_count(&w.player_bullets);
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        tick_held(&w, &in, false);
        hide_formation(&w);
    }
    CHECK(shots2d_count(&w.player_bullets) == 0);   /* all flew off the top */
    CHECK(volley >= 1);
    return w.wave_shots_missed;
}

static void test_misses(void)
{
    /* One volley = at most one miss, however many bullets it had. */
    CHECK(misses_for_one_volley(WEAPON_BASIC, 1) == 1);
    CHECK(misses_for_one_volley(WEAPON_SPREAD, 1) == 1);
    CHECK(misses_for_one_volley(WEAPON_SPREAD, 3) == 1);
    CHECK(misses_for_one_volley(WEAPON_LASER, 2) == 1);
}

/* The weapon runs out after WEAPON_TIME seconds of PLAY (not intro). */
static void test_weapon_timer(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 3, DIFFICULTY_NORMAL, false);
    CHECK(w.phase == PHASE_WAVE_INTRO);
    player_give_weapon(&w.player, WEAPON_SPREAD);
    skip_intro_held(&w, &in);
    CHECK(w.player.weapon_time == tune.weapon_time);   /* the intro didn't use any of it */

    int expired = 0, ticks = 0;
    while (w.player.weapon == WEAPON_SPREAD && ticks < 20 * GAME_TICK_RATE) {
        tick_held(&w, &in, false);
        expired += count_events_of(&w, EVT_POWERUP_EXPIRED, PICKUP_SPREAD);
        ticks++;
    }
    CHECK(w.player.weapon == WEAPON_BASIC && w.player.weapon_level == 1);
    CHECK(expired == 1);
    /* 12 s at 60 ticks a second, give or take a tick of rounding. */
    CHECK(SDL_abs(ticks - (int)(tune.weapon_time * (float)GAME_TICK_RATE)) <= 1);
}

/* Finds the grid column with the most living enemies; returns its count and
 * writes the x of the column and the y just under its lowest enemy. */
static int fullest_column(World *w, float *x, float *below_y)
{
    int best = 0;
    for (int c = 0; c < FORMATION_COLS; c++) {
        int n = 0;
        float low = -1e9f, cx = 0.0f;
        for (int r = 0; r < FORMATION_ROWS; r++) {
            Enemy *e = &w->formation.enemies[r * FORMATION_COLS + c];
            if (!e->alive) continue;
            Vec2 p = formation_enemy_pos(&w->formation, e);
            n++;
            cx  = p.x;
            low = SDL_max(low, p.y);
        }
        if (n > best) { best = n; *x = cx; *below_y = low + 50.0f; }
    }
    return best;
}

static int kills_from_one_bullet(int level, bool laser)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 5, DIFFICULTY_NORMAL, false);
    skip_intro_held(&w, &in);
    float x = 0.0f, y = 0.0f;
    int column = fullest_column(&w, &x, &y);
    CHECK(column >= 4);   /* Classic wave 1 is a full grid */
    if (laser) {
        weapon_fire(WEAPON_LASER, level, &w.player_bullets, vec2(x, y), 0);
    } else {
        bullet_spawn(&w.player_bullets, vec2(x, y), vec2(0.0f, -1500.0f));
    }
    int kills = 0;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        tick_held(&w, &in, false);
        kills += count_events_of(&w, EVT_ENEMY_KILLED, -1);
    }
    return kills;
}

static void test_laser_pierce(void)
{
    CHECK(kills_from_one_bullet(1, false) == 1);
    /* Level 1 pierces 3 enemies and stops in the 4th: 4 kills in a column
     * of at least 4 one-hit enemies. */
    int k1 = kills_from_one_bullet(1, true);
    CHECK(k1 == 4);
    printf("  laser level 1: %d kills with one bolt\n", k1);

    /* A bolt hits each enemy only ONCE, even though it overlaps it for
     * several ticks: a Shielded (3 hits) loses one hit point, not three. */
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 5, DIFFICULTY_NORMAL, false);
    skip_intro_held(&w, &in);
    Enemy *e = &w.formation.enemies[4 * FORMATION_COLS + 4];   /* bottom row, middle */
    CHECK(e->alive);
    e->type = ENEMY_SHIELDED;
    e->hp   = enemy_max_hp(ENEMY_SHIELDED);
    for (int r = 0; r < 4; r++) w.formation.enemies[r * FORMATION_COLS + 4].alive = false;   /* nothing above it */
    w.formation.alive_count -= 4;
    Vec2 p = formation_enemy_pos(&w.formation, e);
    weapon_fire(WEAPON_LASER, 3, &w.player_bullets, vec2(p.x, p.y + 60.0f), 0);
    int damaged = 0;
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) {
        tick_held(&w, &in, false);
        damaged += count_events_of(&w, EVT_ENEMY_DAMAGED, ENEMY_SHIELDED);
    }
    CHECK(damaged == 1);
    CHECK(e->alive && e->hp == enemy_max_hp(ENEMY_SHIELDED) - 1);
}

/* ---------------------------------------------------------------------------
 * Capsules
 * --------------------------------------------------------------------------- */

static void test_capsules(void)
{
    /* The pool on its own: falls, lands, lies there, fades. */
    Pickups pool;
    pickups_clear(&pool);
    for (int i = 0; i < PICKUP_MAX; i++) CHECK(pickups_spawn(&pool, vec2(100.0f, 100.0f), PICKUP_RAPID) != NULL);
    CHECK(pickups_spawn(&pool, vec2(100.0f, 100.0f), PICKUP_RAPID) == NULL);   /* full */
    pickups_clear(&pool);
    Pickup *c = pickups_spawn(&pool, vec2(300.0f, 200.0f), PICKUP_LASER);
    const float ground = 1000.0f;
    int t = 0;
    while (c->ground == 0.0f && t < 20 * GAME_TICK_RATE) { pickups_update(&pool, GAME_TICK_DT, ground); t++; }
    CHECK(c->alive && c->pos.y == ground - tune.pickup_size * 0.5f);
    CHECK(SDL_fabsf(c->pos.x - 300.0f) < 20.0f);   /* swayed, but stayed close */
    float fall_time = (float)t * GAME_TICK_DT;
    CHECK(SDL_fabsf(fall_time - (ground - tune.pickup_size * 0.5f - 200.0f) / tune.pickup_fall_speed) < 0.05f);
    for (int k = 0; k < (int)(tune.pickup_ground_time * (float)GAME_TICK_RATE) + 2; k++) pickups_update(&pool, GAME_TICK_DT, ground);
    CHECK(!c->alive && pickups_count(&pool) == 0);

    /* Every type has a name and a letter; weapons give a weapon, specials don't. */
    for (int i = 0; i < PICKUP_TYPE_COUNT; i++) {
        CHECK(pickup_name((PickupType)i)[0] != '\0' && pickup_letter((PickupType)i) != '\0');
        bool bonus = (i == PICKUP_ONE_UP || i == PICKUP_MEDAL);
        if (!bonus) CHECK((pickup_weapon((PickupType)i) != WEAPON_BASIC) == !pickup_is_special((PickupType)i));
        else        CHECK(pickup_weapon((PickupType)i) == WEAPON_BASIC && !pickup_is_special((PickupType)i));
    }
    CHECK(pickup_for_weapon(WEAPON_LASER) == PICKUP_LASER && pickup_for_weapon(WEAPON_BASIC) == PICKUP_TYPE_COUNT);

    /* In the World: a capsule dropped above the ship is caught. */
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 9, DIFFICULTY_NORMAL, false);
    skip_intro_held(&w, &in);
    pickups_spawn(&w.pickups, vec2(w.player.pos.x, w.player.pos.y - 300.0f), PICKUP_SPREAD);
    int caught = 0;
    for (int k = 0; k < 4 * GAME_TICK_RATE; k++) {
        tick_held(&w, &in, false);
        caught += count_events_of(&w, EVT_POWERUP_COLLECTED, PICKUP_SPREAD);
    }
    CHECK(caught == 1 && pickups_count(&w.pickups) == 0);
    CHECK(w.player.weapon == WEAPON_SPREAD && w.player.weapon_level == 1);

    /* One that lands far from the ship lies there, then fades: never caught. */
    pickups_spawn(&w.pickups, vec2(w.player.pos.x > 960.0f ? 200.0f : 1700.0f, 600.0f), PICKUP_LASER);
    caught = 0;
    for (int k = 0; k < 8 * GAME_TICK_RATE; k++) {
        tick_held(&w, &in, false);
        caught += count_events_of(&w, EVT_POWERUP_COLLECTED, -1);
    }
    CHECK(caught == 0 && pickups_count(&w.pickups) == 0);

    /* M11 regression (capsules lying on
     * the ground could no longer be caught): one that has LANDED is caught when the ship flies over
     * it, whatever WORLD_SCALE makes the ship and the capsule. */
    float far_x = w.player.pos.x > 960.0f ? 300.0f : 1600.0f;
    Pickup *lying = pickups_spawn(&w.pickups, vec2(far_x, 800.0f), PICKUP_RAPID);
    for (int k = 0; k < 3 * GAME_TICK_RATE && lying->ground == 0.0f; k++) tick_held(&w, &in, false);
    CHECK(lying->alive && lying->ground > 0.0f);   /* on the ground, not caught yet */
    w.player.pos.x = far_x;
    w.player.prev_pos = w.player.pos;
    caught = 0;
    for (int k = 0; k < 3; k++) {
        tick_held(&w, &in, false);
        caught += count_events_of(&w, EVT_POWERUP_COLLECTED, PICKUP_RAPID);
    }
    CHECK(caught == 1 && pickups_count(&w.pickups) == 0);
}

/* M11: the smart bomb is rare but always comes: never more than 15
 * capsules in a row without one, and more often on later waves. */
static void test_bomb_drops(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 77, DIFFICULTY_NORMAL, false);
    int since = 0, worst = 0, bombs_early = 0;
    for (int i = 0; i < 2000; i++) {
        pickups_clear(&w.pickups);
        CHECK(powerups_drop(&w, vec2(500.0f, 300.0f)));
        bool bomb = count_events_of(&w, EVT_PICKUP_DROPPED, PICKUP_BOMB) > 0;
        events_clear(&w.events);
        bombs_early += bomb;
        since = bomb ? 0 : since + 1;
        worst = SDL_max(worst, since);
    }
    CHECK(worst <= 15);
    /* Later waves: the bomb's weight grows with the wave pressure. */
    w.wave = 20;
    int bombs_late = 0;
    for (int i = 0; i < 2000; i++) {
        pickups_clear(&w.pickups);
        powerups_drop(&w, vec2(500.0f, 300.0f));
        bombs_late += count_events_of(&w, EVT_PICKUP_DROPPED, PICKUP_BOMB) > 0;
        events_clear(&w.events);
    }
    printf("  smart bombs in 2000 capsules: %d on wave 1, %d on wave 20 (longest gap %d)\n", bombs_early, bombs_late, worst);
    CHECK(bombs_late > bombs_early + 100);
    CHECK(bombs_early >= 2000 / 16);   /* the guarantee alone gives at least 1 in 16 */
}

/* A death takes the weapon; the wreck can't catch capsules; game over
 * clears them. */
static void test_death(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 13, DIFFICULTY_NORMAL, false);
    skip_intro_held(&w, &in);
    player_give_weapon(&w.player, WEAPON_LASER);
    player_give_weapon(&w.player, WEAPON_LASER);
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));   /* right on the ship */
    tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYER_DEAD);
    /* A capsule falling onto the wreck isn't caught. */
    pickups_spawn(&w.pickups, vec2(w.player.pos.x, w.player.pos.y - 30.0f), PICKUP_RAPID);
    int caught = 0;
    while (w.phase == PHASE_PLAYER_DEAD) {
        tick_held(&w, &in, false);
        caught += count_events_of(&w, EVT_POWERUP_COLLECTED, -1);
    }
    CHECK(caught == 0);
    CHECK(w.phase == PHASE_PLAYING);
    CHECK(w.player.weapon == WEAPON_BASIC && w.player.weapon_level == 1);   /* lost with the ship */

    /* Last life: game over clears every capsule. */
    w.lives = 1;
    w.player.invuln_timer = 0.0f;
    pickups_spawn(&w.pickups, vec2(200.0f, 200.0f), PICKUP_RAPID);
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    for (int k = 0; k < 4 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; k++) tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_GAME_OVER && pickups_count(&w.pickups) == 0);
}

/* ---------------------------------------------------------------------------
 * Drops
 * --------------------------------------------------------------------------- */

typedef struct DropLog {
    int drops, caught, max_in_play;
    int first_ticks[8];   /* the ticks of the first drops, to compare two runs */
} DropLog;

/* A simple bot (sweeps, taps fire) for 'seconds' with infinite lives. */
static DropLog play_and_log_drops(Uint64 seed, Difficulty d, int seconds)
{
    DropLog log;
    memset(&log, 0, sizeof log);
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, seed, d, true);
    for (int t = 0; t < seconds * GAME_TICK_RATE; t++) {
        bool  fire = (t % 12) < 2;
        float move = ((t / 150) % 2 == 0) ? 1.0f : -1.0f;
        fake_input(&in, fire, move);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_PICKUP_DROPPED) {
                CHECK(e->value >= 0 && e->value < PICKUP_TYPE_COUNT);
                if (log.drops < 8) log.first_ticks[log.drops] = t;
                log.drops++;
            }
            if (e->type == EVT_POWERUP_COLLECTED) log.caught++;
        }
        log.max_in_play = SDL_max(log.max_in_play, pickups_count(&w.pickups) - pickups_count_type(&w.pickups, PICKUP_MEDAL));
        CHECK(pickups_count_type(&w.pickups, PICKUP_MEDAL) <= 3);
        CHECK(w.events.dropped == 0);
    }
    return log;
}

static void test_drops(void)
{
    DropLog a = play_and_log_drops(2027, DIFFICULTY_NORMAL, 180);
    DropLog b = play_and_log_drops(2027, DIFFICULTY_NORMAL, 180);
    printf("  3 min bot (Normal): %d drops, %d caught, at most %d in play\n", a.drops, a.caught, a.max_in_play);
    CHECK(a.drops >= 3);                     /* drops happen */
    CHECK(a.max_in_play <= 2);               /* never more than PICKUP_MAX_FALLING */
    CHECK(a.drops == b.drops && a.caught == b.caught);   /* the same seed, the same drops */
    CHECK(memcmp(a.first_ticks, b.first_ticks, sizeof a.first_ticks) == 0);

    DropLog easy = play_and_log_drops(2027, DIFFICULTY_EASY, 180);
    printf("  3 min bot (Easy): %d drops\n", easy.drops);
    CHECK(easy.drops >= 3);

    /* The chance table: every enemy can drop, tougher ones more often.
     * (The Elite, M11, always drops: test_world checks that.) */
    for (int t = 0; t < ENEMY_TYPE_COUNT; t++) {
        if (t == ENEMY_ELITE) continue;
        CHECK(pickup_drop_chance((EnemyType)t) > 0.0f && pickup_drop_chance((EnemyType)t) < 0.2f);
    }
    CHECK(pickup_drop_chance(ENEMY_SHIELDED) > pickup_drop_chance(ENEMY_RAY));
    for (int d = 0; d < DIFFICULTY_COUNT; d++) CHECK(bulwark_difficulty((Difficulty)d)->drop_rate > 0.0f);
    CHECK(bulwark_difficulty(DIFFICULTY_EASY)->drop_rate > bulwark_difficulty(DIFFICULTY_INSANE)->drop_rate);
}

/* Every boss phase change drops a capsule (added after stage 1):
 * shoot the first boss down and check both phase changes did. */
static void test_boss_drops(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game_cheats(&w, 31, DIFFICULTY_NORMAL, false);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(&w);   /* wave 4: the first boss */
    CHECK(boss_active(&w.boss));
    skip_intro_held(&w, &in);
    int phases = 0, phase_drops = 0;
    for (int t = 0; t < 90 * GAME_TICK_RATE && boss_active(&w.boss) && w.boss.hp > 0; t++) {
        w.player.invuln_timer = 1000.0f;   /* the boss can't stop the test */
        if (shots2d_count(&w.player_bullets) < 3) {
            Vec2 core = boss_core_pos(&w.boss);
            bullet_spawn(&w.player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
        }
        tick_held(&w, &in, false);
        bool phase = count_events_of(&w, EVT_BOSS_PHASE, -1) > 0;
        phases += phase ? 1 : 0;
        if (phase && count_events_of(&w, EVT_PICKUP_DROPPED, -1) > 0) phase_drops++;
    }
    CHECK(phases == 2);
    CHECK(phase_drops == 2);
    /* Stage 3: defeating it drops one more, for sure. */
    CHECK(w.boss.hp == 0 && count_events_of(&w, EVT_BOSS_DEFEATED, -1) == 1);
    CHECK(count_events_of(&w, EVT_PICKUP_DROPPED, -1) >= 1);
}

/* ---------------------------------------------------------------------------
 * Stage 2: storage and specials
 * --------------------------------------------------------------------------- */

/* The special slots are the engine's Inventory set up as the game does
 * (powerups_new_game): 3 slots, one always selected while anything is in. */
static void test_storage(void)
{
    Inventory s;
    inventory_setup(&s, STORAGE_SLOTS, true);
    int t = -1;
    CHECK(!inventory_selected_item(&s, &t));
    CHECK(!inventory_cycle(&s, 1));                  /* nothing to choose from */
    CHECK(inventory_add(&s, PICKUP_SHIELD));
    CHECK(!inventory_cycle(&s, 1));                  /* one item: still nothing to choose */
    CHECK(inventory_add(&s, PICKUP_BOMB));
    CHECK(inventory_add(&s, PICKUP_REPAIR));
    CHECK(!inventory_add(&s, PICKUP_DRONES));        /* full */
    CHECK(s.count == 3 && inventory_selected_item(&s, &t) && t == PICKUP_SHIELD);
    CHECK(inventory_cycle(&s, -1) && s.selected == 2);   /* left from 0 wraps to the last */
    CHECK(inventory_cycle(&s, 1) && s.selected == 0);    /* right from the last wraps to 0 */
    inventory_cycle(&s, 1);                              /* select the bomb (middle) */
    inventory_remove_selected(&s);
    /* The repair slid left into the gap; the selection stays on that slot. */
    CHECK(s.count == 2 && s.items[0] == PICKUP_SHIELD && s.items[1] == PICKUP_REPAIR && s.selected == 1);
    inventory_remove_selected(&s);                       /* the last slot: selection moves back */
    CHECK(s.count == 1 && s.selected == 0 && s.items[0] == PICKUP_SHIELD);
    inventory_remove_selected(&s);
    CHECK(s.count == 0 && s.selected == -1);             /* empty: nothing selected */
    CHECK(!inventory_remove_selected(&s));               /* empty: harmless */
    CHECK(s.count == 0);
    inventory_set_capacity(&s, STORAGE_SLOTS + 1);       /* BIGGER STORAGE: a 4th slot */
    for (int i = 0; i < STORAGE_SLOTS + 1; i++) CHECK(inventory_add(&s, PICKUP_BOMB));
    CHECK(!inventory_add(&s, PICKUP_BOMB) && s.selected == 0);
}

static void test_catching_specials(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 41);
    /* Catch four specials: three are stored, the fourth turns into points. */
    PickupType kinds[4] = { PICKUP_SHIELD, PICKUP_SLOWMO, PICKUP_BOMB, PICKUP_DRONES };
    int stored = 0, full = 0;
    for (int i = 0; i < 4; i++) {
        pickups_spawn(&w.pickups, w.player.pos, kinds[i]);
        int score_before = w.score;
        tick_held(&w, &in, false);
        stored += count_events_of(&w, EVT_SPECIAL_STORED, kinds[i]);
        if (count_events_of(&w, EVT_STORAGE_FULL, kinds[i]) > 0) {
            full++;
            CHECK(w.score == score_before + 250);   /* Normal: x1 */
        }
    }
    CHECK(stored == 3 && full == 1);
    CHECK(w.storage.count == 3 && w.storage.items[0] == PICKUP_SHIELD && w.storage.items[2] == PICKUP_BOMB);
    CHECK(w.player.weapon == WEAPON_BASIC);   /* specials don't touch the gun */

    /* Choosing slots. */
    press_action(&w, &in, ACTION_SLOT_NEXT);
    CHECK(w.storage.selected == 1 && count_events_of(&w, EVT_SLOT_SELECTED, 1) == 1);
    press_action(&w, &in, ACTION_SLOT_PREV);
    press_action(&w, &in, ACTION_SLOT_PREV);
    CHECK(w.storage.selected == 2);

    /* No USE during a wave intro (keys do nothing then). */
    world_cheat_skip_wave(&w);
    CHECK(w.phase == PHASE_WAVE_INTRO);
    press_action(&w, &in, ACTION_USE);
    CHECK(w.storage.count == 3 && count_events_of(&w, EVT_SPECIAL_USED, -1) == 0);
    CHECK(count_events_of(&w, EVT_SPECIAL_DENIED, -1) == 0);
}

static void test_shield(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 43);
    press_action(&w, &in, ACTION_USE);                         /* empty storage */
    CHECK(count_events_of(&w, EVT_SPECIAL_DENIED, -1) == 1);

    inventory_add(&w.storage, (int)PICKUP_SHIELD);
    inventory_add(&w.storage, (int)PICKUP_SHIELD);
    press_action(&w, &in, ACTION_USE);
    CHECK(w.player.shield && w.storage.count == 1 && count_events_of(&w, EVT_SPECIAL_USED, PICKUP_SHIELD) == 1);
    press_action(&w, &in, ACTION_USE);                         /* a second bubble while one is up: kept */
    CHECK(w.storage.count == 1 && count_events_of(&w, EVT_SPECIAL_DENIED, -1) == 1);

    /* A shot on the ship pops the shield; the ship lives. */
    int lives = w.lives;
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYING && w.lives == lives && !w.player.shield);
    CHECK(count_events_of(&w, EVT_SHIELD_BROKEN, -1) == 1 && count_events_of(&w, EVT_PLAYER_HIT, -1) == 0);
    CHECK(w.player.invuln_timer > 1.0f);

    /* A death keeps what's stored (the second shield) but not the active ones. */
    w.player.invuln_timer = 0.0f;
    player_launch_drones(&w.player);
    w.slowmo_time = 3.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.slowmo_time == 0.0f);
    while (w.phase == PHASE_PLAYER_DEAD) tick_held(&w, &in, false);
    CHECK(w.player.drone_time == 0.0f && !w.player.shield);
    CHECK(w.storage.count == 1 && w.storage.items[0] == PICKUP_SHIELD);

    /* A new game empties the storage. */
    w.lives = 1;
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    for (int t = 0; t < 4 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_GAME_OVER);
    for (int t = 0; t < 2 * GAME_TICK_RATE && w.phase == PHASE_GAME_OVER; t++) tick_held(&w, &in, (t % 2) == 0);
    CHECK(w.phase == PHASE_WAVE_INTRO && w.storage.count == 0);
}

static void test_drones(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 47);
    hide_formation(&w);
    w.barriers = (Barriers){0};
    inventory_add(&w.storage, (int)PICKUP_DRONES);
    press_action(&w, &in, ACTION_USE);
    CHECK(w.player.drone_time > tune.drone_time - 0.1f);
    for (int t = 0; t < GAME_TICK_RATE; t++) tick_held(&w, &in, false);
    int drone_shots = shots2d_count_kind(&w.player_bullets, BULLET_DRONE);
    CHECK(drone_shots >= 2);   /* they fire on their own */
    /* The drones beside the ship, one each side. */
    CHECK(w.player.drone_pos[0].x < w.player.pos.x && w.player.drone_pos[1].x > w.player.pos.x);
    /* Their shots don't use up the gun's 3: three quick presses = 3 basic shots. */
    int fired = 0;
    for (int t = 0; t < 40; t++) {
        tick_held(&w, &in, (t % 14) == 0);
        fired += count_events_of(&w, EVT_SHOT_FIRED, WEAPON_BASIC);
    }
    CHECK(fired == 3);
    CHECK(w.wave_shots_missed <= 3);   /* drone misses are never counted */

    int expired = 0, ticks = 0;
    while (w.player.drone_time > 0.0f && ticks < 20 * GAME_TICK_RATE) {
        tick_held(&w, &in, false);
        hide_formation(&w);
        expired += count_events_of(&w, EVT_POWERUP_EXPIRED, PICKUP_DRONES);
        ticks++;
    }
    CHECK(expired == 1);
}

static void test_smart_bomb(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 53);
    /* Danger in the air: enemy shots and a bomb. */
    for (int i = 0; i < 5; i++) bullet_spawn(&w.enemy_bullets, vec2(300.0f + 200.0f * (float)i, 600.0f), vec2(0.0f, 400.0f));
    hazards_drop_bomb(&w.hazards, vec2(900.0f, 500.0f), vec2(0.0f, 100.0f), 500.0f);
    /* One Shielded among them: it only loses its shield. */
    Enemy *tough = &w.formation.enemies[0];
    tough->type = ENEMY_SHIELDED;
    tough->hp   = enemy_max_hp(ENEMY_SHIELDED);
    int alive = w.formation.alive_count, score = w.score;
    inventory_add(&w.storage, (int)PICKUP_BOMB);
    press_action(&w, &in, ACTION_USE);
    CHECK(count_events_of(&w, EVT_SPECIAL_USED, PICKUP_BOMB) == 1);
    CHECK(shots2d_count(&w.enemy_bullets) == 0 && hazards_bomb_count(&w.hazards) == 0);
    CHECK(count_events_of(&w, EVT_ENEMY_KILLED, -1) == alive - 1);   /* everyone but the Shielded */
    CHECK(tough->alive && tough->hp == enemy_max_hp(ENEMY_SHIELDED) - 1);
    CHECK(count_events_of(&w, EVT_PICKUP_DROPPED, -1) == 0);         /* no capsule rain */
    CHECK(w.score > score);

    /* On a boss: 12% of its health. */
    playing_game(&w, &in, 59);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(&w);
    skip_intro_held(&w, &in);
    CHECK(w.boss.state == BOSS_FIGHTING);
    int hp = w.boss.hp, max = w.boss.max_hp;
    inventory_add(&w.storage, (int)PICKUP_BOMB);
    press_action(&w, &in, ACTION_USE);
    CHECK(w.boss.hp == hp - (int)((float)max * 0.12f));
}

static void test_slowmo_and_repair(void)
{
    /* Two identical games; one uses slow-mo. The formation and an enemy
     * shot then move at 40% of the other game's speed. */
    World a, b;
    Input ia, ib;
    playing_game(&a, &ia, 61);
    playing_game(&b, &ib, 61);
    inventory_add(&a.storage, (int)PICKUP_SLOWMO);
    press_action(&a, &ia, ACTION_USE);
    press_action(&b, &ib, ACTION_USE);   /* empty storage: denied, so the inputs match */
    CHECK(a.slowmo_time > 0.0f && b.slowmo_time == 0.0f);
    Bullet *sa = bullet_spawn(&a.enemy_bullets, vec2(100.0f, 300.0f), vec2(0.0f, 300.0f));
    Bullet *sb = bullet_spawn(&b.enemy_bullets, vec2(100.0f, 300.0f), vec2(0.0f, 300.0f));
    float ax = a.formation.origin.x, bx = b.formation.origin.x;
    for (int t = 0; t < 30; t++) { tick_held(&a, &ia, false); tick_held(&b, &ib, false); }
    float slow = SDL_fabsf(a.formation.origin.x - ax), fast = SDL_fabsf(b.formation.origin.x - bx);
    CHECK(fast > 0.0f && SDL_fabsf(slow / fast - 0.4f) < 0.05f);
    CHECK(SDL_fabsf((sa->pos.y - 300.0f) / (sb->pos.y - 300.0f) - tune.slowmo_factor) < 0.02f);
    int expired = 0;
    for (int t = 0; t < 8 * GAME_TICK_RATE; t++) {
        tick_held(&a, &ia, false);
        expired += count_events_of(&a, EVT_POWERUP_EXPIRED, PICKUP_SLOWMO);
    }
    CHECK(expired == 1 && a.slowmo_time == 0.0f);

    /* Repair: the walls come back whole. */
    int full = cellwall_alive_count(&a.barriers.cw);
    barriers_erase_circle(&a.barriers, vec2((float)GAME_WIDTH * 0.2f, WORLD_BARRIER_Y), 80.0f);
    CHECK(cellwall_alive_count(&a.barriers.cw) < full);
    inventory_add(&a.storage, (int)PICKUP_REPAIR);
    press_action(&a, &ia, ACTION_USE);
    CHECK(cellwall_alive_count(&a.barriers.cw) == full);
}

/* M14 review: a smart bomb on a full 14 x 7 grid of Splitters (each kill
 * spawns two children, which the bomb kills too) used to overflow the
 * event queue and lose the "wave cleared" event. Nothing may be dropped. */
static void test_bomb_event_flood(void)
{
    static World w;
    static WaveSet set;
    char text[512] = "[wave 1]\n";
    for (int r = 0; r < FORMATION_ROWS; r++) SDL_strlcat(text, "row = XXXXXXXXXXXXXX\n", sizeof text);
    SDL_strlcat(text, "[wave 2]\nrow = R\n", sizeof text);
    CHECK(wave_set_parse(&set, text));
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 9, .classic = &set };
    world_start(&w, &setup);
    Input in;
    memset(&in, 0, sizeof in);
    skip_intro_held(&w, &in);
    formation_finish_entry(&w.formation);
    CHECK(w.formation.alive_count == FORMATION_ROWS * FORMATION_COLS);
    inventory_add(&w.storage, (int)PICKUP_BOMB);
    bool cleared = false;
    int dropped = 0;
    for (int t = 0; t < 30 && !cleared; t++) {
        if (t == 0) press_action(&w, &in, ACTION_USE); else tick_held(&w, &in, false);
        dropped += w.events.dropped;
        cleared = cleared || count_events_of(&w, EVT_WAVE_CLEARED, -1) > 0;
    }
    CHECK(dropped == 0 && cleared);
}

int main(void)
{
    printf("test_powerups\n");
    if (!test_load_classic()) return 1;
    test_weapon_levels();
    test_spread_fan();
    test_rapid_fire();
    test_misses();
    test_weapon_timer();
    test_laser_pierce();
    test_capsules();
    test_bomb_drops();
    test_death();
    test_drops();
    test_boss_drops();
    test_storage();
    test_catching_specials();
    test_shield();
    test_drones();
    test_smart_bomb();
    test_slowmo_and_repair();
    test_bomb_event_flood();
    return test_finish();
}
