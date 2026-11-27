/* =============================================================================
 * tests/test_powerups.c: headless tests of the M9 power-ups (no window, no GPU)
 *
 * Weapons (levels, timer, rapid fire, spread, piercing laser), capsules
 * (falling, landing, being caught, fading), random drops (their own random
 * stream, deterministic, capped) and what a death or game over takes away.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "core/paths.h"
#include "game/world.h"
#include "game/world_internal.h"   /* white-box: the combo test calls powerups_register_kill directly */
#include "audio/sound_events.h"

static int g_failures = 0;
static WaveSet g_classic;   /* the real Classic waves, loaded in main */

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                  \
        }                                                                  \
    } while (0)

static void start_game(World *w, Uint64 seed, Difficulty d, bool infinite_lives)
{
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = d, .seed = seed,
                        .classic = &g_classic, .infinite_lives = infinite_lives };
    world_start(w, &setup);
}

/* One tick of input, set by hand (as input_update would). */
static void fake_input(Input *in, bool fire, float move_x)
{
    for (int a = 0; a < ACTION_COUNT; a++) in->was_down[a] = in->down[a];
    in->down[ACTION_FIRE] = fire;
    for (int a = 0; a < ACTION_COUNT; a++) in->pressed[a] = in->down[a] && !in->was_down[a];
    in->move_x = move_x;
}

/* Enemies hold their fire and their dives (so nothing kills the ship). */
static void hold_enemies(World *w)
{
    w->enemy_fire_timer = 1000.0f;
    w->dive_timer       = 1000.0f;
}

static void tick(World *w, Input *in, bool fire)
{
    hold_enemies(w);
    fake_input(in, fire, 0.0f);
    world_update(w, in, GAME_TICK_DT);
}

static void skip_intro(World *w, Input *in)
{
    while (w->phase == PHASE_WAVE_INTRO) tick(w, in, false);
}

static int count_events(const World *w, EventType type, int value)
{
    int n = 0;
    for (int i = 0; i < w->events.count; i++) {
        if (w->events.items[i].type == type && (value < 0 || w->events.items[i].value == value)) n++;
    }
    return n;
}

/* Moves the whole formation far above the screen: shots fly off the top
 * without hitting anything (but the wave isn't cleared). */
static void hide_formation(World *w)
{
    w->formation.origin.y      = -3000.0f;
    w->formation.prev_origin.y = -3000.0f;
}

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
    CHECK(p.weapon == WEAPON_RAPID && p.weapon_level == 1 && p.weapon_time == WEAPON_TIME);
    p.weapon_time = 2.0f;
    player_give_weapon(&p, WEAPON_RAPID);           /* the same again: level up, timer refilled */
    CHECK(p.weapon_level == 2 && p.weapon_time == WEAPON_TIME);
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
    bullet_pool_clear(&pool);
    CHECK(weapon_fire(WEAPON_SPREAD, 1, &pool, vec2(500.0f, 900.0f), 0) == 3);
    int missable = 0;
    float sum_vx = 0.0f;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *b = &pool.items[i];
        if (!b->alive) continue;
        missable += b->counts_miss ? 1 : 0;
        sum_vx   += b->vel.x;
        CHECK(b->vel.y < 0.0f);   /* every shot goes up */
    }
    CHECK(missable == 1);
    CHECK(SDL_fabsf(sum_vx) < 0.01f);   /* symmetric: sideways speeds cancel out */

    bullet_pool_clear(&pool);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 5);
    /* The on-screen limit: 15 at level 2 = 3 fans, the 4th doesn't fit. */
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 5);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 5);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f), 0) == 0);

    /* Laser bolts are their own kind and pierce. */
    bullet_pool_clear(&pool);
    CHECK(weapon_fire(WEAPON_LASER, 1, &pool, vec2(500.0f, 900.0f), 0) == 1);
    CHECK(pool.items[0].kind == BULLET_LASER && pool.items[0].pierce == weapon_level(WEAPON_LASER, 1)->pierce);
    CHECK(bullet_hit_size(&pool.items[0]).y == LASER_HIT_H);
    /* Enemy-style spawns keep the defaults. */
    Bullet *plain = bullet_spawn(&pool, vec2(0.0f, 0.0f), vec2(0.0f, 100.0f));
    CHECK(plain != NULL && plain->kind == BULLET_SHOT && plain->pierce == 0 && plain->last_hit == -1 && plain->counts_miss);
}

/* Counts shots fired while FIRE is held for 'ticks' ticks. */
static int shots_while_holding(World *w, Input *in, int ticks)
{
    int shots = 0;
    for (int t = 0; t < ticks; t++) {
        tick(w, in, true);
        shots += count_events(w, EVT_SHOT_FIRED, -1);
        CHECK(bullet_pool_count(&w->player_bullets) <= weapon_level(w->player.weapon, w->player.weapon_level)->max_shots);
    }
    return shots;
}

static void test_rapid_fire(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 7, DIFFICULTY_NORMAL, false);
    skip_intro(&w, &in);
    hide_formation(&w);

    /* The basic gun: holding fire for a second is ONE shot. */
    CHECK(shots_while_holding(&w, &in, GAME_TICK_RATE) == 1);
    tick(&w, &in, false);   /* let go */

    /* Rapid fire: holding keeps firing (0.13 s apart at level 1: ~7 a second). */
    player_give_weapon(&w.player, WEAPON_RAPID);
    int rapid = shots_while_holding(&w, &in, GAME_TICK_RATE);
    CHECK(rapid >= 6 && rapid <= 8);
    CHECK(count_events(&w, EVT_SHOT_FIRED, WEAPON_RAPID) <= 1);   /* the events say which weapon */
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
    start_game(&w, 11, DIFFICULTY_NORMAL, false);
    skip_intro(&w, &in);
    hide_formation(&w);
    w.barriers = (Barriers){0};   /* no walls in the way either */
    w.player.weapon = weapon;
    w.player.weapon_level = level;
    w.player.weapon_time = WEAPON_TIME;
    tick(&w, &in, true);
    int volley = bullet_pool_count(&w.player_bullets);
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        tick(&w, &in, false);
        hide_formation(&w);
    }
    CHECK(bullet_pool_count(&w.player_bullets) == 0);   /* all flew off the top */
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
    start_game(&w, 3, DIFFICULTY_NORMAL, false);
    CHECK(w.phase == PHASE_WAVE_INTRO);
    player_give_weapon(&w.player, WEAPON_SPREAD);
    skip_intro(&w, &in);
    CHECK(w.player.weapon_time == WEAPON_TIME);   /* the intro didn't use any of it */

    int expired = 0, ticks = 0;
    while (w.player.weapon == WEAPON_SPREAD && ticks < 20 * GAME_TICK_RATE) {
        tick(&w, &in, false);
        expired += count_events(&w, EVT_POWERUP_EXPIRED, PICKUP_SPREAD);
        ticks++;
    }
    CHECK(w.player.weapon == WEAPON_BASIC && w.player.weapon_level == 1);
    CHECK(expired == 1);
    /* 12 s at 60 ticks a second, give or take a tick of rounding. */
    CHECK(SDL_abs(ticks - (int)(WEAPON_TIME * (float)GAME_TICK_RATE)) <= 1);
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
    start_game(&w, 5, DIFFICULTY_NORMAL, false);
    skip_intro(&w, &in);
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
        tick(&w, &in, false);
        kills += count_events(&w, EVT_ENEMY_KILLED, -1);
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
    start_game(&w, 5, DIFFICULTY_NORMAL, false);
    skip_intro(&w, &in);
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
        tick(&w, &in, false);
        damaged += count_events(&w, EVT_ENEMY_DAMAGED, ENEMY_SHIELDED);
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
    CHECK(c->alive && c->pos.y == ground - PICKUP_SIZE * 0.5f);
    CHECK(SDL_fabsf(c->pos.x - 300.0f) < 20.0f);   /* swayed, but stayed close */
    float fall_time = (float)t * GAME_TICK_DT;
    CHECK(SDL_fabsf(fall_time - (ground - PICKUP_SIZE * 0.5f - 200.0f) / PICKUP_FALL_SPEED) < 0.05f);
    for (int k = 0; k < (int)(PICKUP_GROUND_TIME * (float)GAME_TICK_RATE) + 2; k++) pickups_update(&pool, GAME_TICK_DT, ground);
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
    start_game(&w, 9, DIFFICULTY_NORMAL, false);
    skip_intro(&w, &in);
    pickups_spawn(&w.pickups, vec2(w.player.pos.x, w.player.pos.y - 300.0f), PICKUP_SPREAD);
    int caught = 0;
    for (int k = 0; k < 4 * GAME_TICK_RATE; k++) {
        tick(&w, &in, false);
        caught += count_events(&w, EVT_POWERUP_COLLECTED, PICKUP_SPREAD);
    }
    CHECK(caught == 1 && pickups_count(&w.pickups) == 0);
    CHECK(w.player.weapon == WEAPON_SPREAD && w.player.weapon_level == 1);

    /* One that lands far from the ship lies there, then fades: never caught. */
    pickups_spawn(&w.pickups, vec2(w.player.pos.x > 960.0f ? 200.0f : 1700.0f, 600.0f), PICKUP_LASER);
    caught = 0;
    for (int k = 0; k < 8 * GAME_TICK_RATE; k++) {
        tick(&w, &in, false);
        caught += count_events(&w, EVT_POWERUP_COLLECTED, -1);
    }
    CHECK(caught == 0 && pickups_count(&w.pickups) == 0);

    /* M11 regression (capsules lying on
     * the ground could no longer be caught): one that has LANDED is caught when the ship flies over
     * it, whatever WORLD_SCALE makes the ship and the capsule. */
    float far_x = w.player.pos.x > 960.0f ? 300.0f : 1600.0f;
    Pickup *lying = pickups_spawn(&w.pickups, vec2(far_x, 800.0f), PICKUP_RAPID);
    for (int k = 0; k < 3 * GAME_TICK_RATE && lying->ground == 0.0f; k++) tick(&w, &in, false);
    CHECK(lying->alive && lying->ground > 0.0f);   /* on the ground, not caught yet */
    w.player.pos.x = far_x;
    w.player.prev_pos = w.player.pos;
    caught = 0;
    for (int k = 0; k < 3; k++) {
        tick(&w, &in, false);
        caught += count_events(&w, EVT_POWERUP_COLLECTED, PICKUP_RAPID);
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
    start_game(&w, 77, DIFFICULTY_NORMAL, false);
    int since = 0, worst = 0, bombs_early = 0;
    for (int i = 0; i < 2000; i++) {
        pickups_clear(&w.pickups);
        CHECK(powerups_drop(&w, vec2(500.0f, 300.0f)));
        bool bomb = count_events(&w, EVT_PICKUP_DROPPED, PICKUP_BOMB) > 0;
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
        bombs_late += count_events(&w, EVT_PICKUP_DROPPED, PICKUP_BOMB) > 0;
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
    start_game(&w, 13, DIFFICULTY_NORMAL, false);
    skip_intro(&w, &in);
    player_give_weapon(&w.player, WEAPON_LASER);
    player_give_weapon(&w.player, WEAPON_LASER);
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));   /* right on the ship */
    tick(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYER_DEAD);
    /* A capsule falling onto the wreck isn't caught. */
    pickups_spawn(&w.pickups, vec2(w.player.pos.x, w.player.pos.y - 30.0f), PICKUP_RAPID);
    int caught = 0;
    while (w.phase == PHASE_PLAYER_DEAD) {
        tick(&w, &in, false);
        caught += count_events(&w, EVT_POWERUP_COLLECTED, -1);
    }
    CHECK(caught == 0);
    CHECK(w.phase == PHASE_PLAYING);
    CHECK(w.player.weapon == WEAPON_BASIC && w.player.weapon_level == 1);   /* lost with the ship */

    /* Last life: game over clears every capsule. */
    w.lives = 1;
    w.player.invuln_timer = 0.0f;
    pickups_spawn(&w.pickups, vec2(200.0f, 200.0f), PICKUP_RAPID);
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    for (int k = 0; k < 4 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; k++) tick(&w, &in, false);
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
    start_game(&w, seed, d, true);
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
    for (int d = 0; d < DIFFICULTY_COUNT; d++) CHECK(difficulty_profile((Difficulty)d)->drop_rate > 0.0f);
    CHECK(difficulty_profile(DIFFICULTY_EASY)->drop_rate > difficulty_profile(DIFFICULTY_INSANE)->drop_rate);
}

/* Every boss phase change drops a capsule (added after stage 1):
 * shoot the first boss down and check both phase changes did. */
static void test_boss_drops(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 31, DIFFICULTY_NORMAL, false);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(&w);   /* wave 4: the first boss */
    CHECK(boss_active(&w.boss));
    skip_intro(&w, &in);
    int phases = 0, phase_drops = 0;
    for (int t = 0; t < 90 * GAME_TICK_RATE && boss_active(&w.boss) && w.boss.hp > 0; t++) {
        w.player.invuln_timer = 1000.0f;   /* the boss can't stop the test */
        if (bullet_pool_count(&w.player_bullets) < 3) {
            Vec2 core = boss_core_pos(&w.boss);
            bullet_spawn(&w.player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
        }
        tick(&w, &in, false);
        bool phase = count_events(&w, EVT_BOSS_PHASE, -1) > 0;
        phases += phase ? 1 : 0;
        if (phase && count_events(&w, EVT_PICKUP_DROPPED, -1) > 0) phase_drops++;
    }
    CHECK(phases == 2);
    CHECK(phase_drops == 2);
    /* Stage 3: defeating it drops one more, for sure. */
    CHECK(w.boss.hp == 0 && count_events(&w, EVT_BOSS_DEFEATED, -1) == 1);
    CHECK(count_events(&w, EVT_PICKUP_DROPPED, -1) >= 1);
}

/* ---------------------------------------------------------------------------
 * Stage 2: storage and specials
 * --------------------------------------------------------------------------- */

static void test_storage(void)
{
    Storage s;
    storage_clear(&s);
    PickupType t;
    CHECK(!storage_selected(&s, &t));
    CHECK(!storage_cycle(&s, 1));                  /* nothing to choose from */
    CHECK(storage_add(&s, PICKUP_SHIELD));
    CHECK(!storage_cycle(&s, 1));                  /* one item: still nothing to choose */
    CHECK(storage_add(&s, PICKUP_BOMB));
    CHECK(storage_add(&s, PICKUP_REPAIR));
    CHECK(!storage_add(&s, PICKUP_DRONES));        /* full */
    CHECK(s.count == 3 && storage_selected(&s, &t) && t == PICKUP_SHIELD);
    CHECK(storage_cycle(&s, -1) && s.selected == 2);   /* left from 0 wraps to the last */
    CHECK(storage_cycle(&s, 1) && s.selected == 0);    /* right from the last wraps to 0 */
    storage_cycle(&s, 1);                              /* select the bomb (middle) */
    storage_remove_selected(&s);
    /* The repair slid left into the gap; the selection stays on that slot. */
    CHECK(s.count == 2 && s.slots[0] == PICKUP_SHIELD && s.slots[1] == PICKUP_REPAIR && s.selected == 1);
    storage_remove_selected(&s);                       /* the last slot: selection moves back */
    CHECK(s.count == 1 && s.selected == 0 && s.slots[0] == PICKUP_SHIELD);
    storage_remove_selected(&s);
    CHECK(s.count == 0 && s.selected == 0);
    storage_remove_selected(&s);                       /* empty: harmless */
    CHECK(s.count == 0);
}

/* One tick with USE (or another action) pressed. */
static void press(World *w, Input *in, Action action)
{
    hold_enemies(w);
    fake_input(in, false, 0.0f);
    in->down[action] = true;
    in->pressed[action] = true;
    world_update(w, in, GAME_TICK_DT);
    in->down[action] = false;
}

/* A game in PLAYING with the formation where it is, enemies holding fire. */
static void playing_game(World *w, Input *in, Uint64 seed)
{
    memset(in, 0, sizeof *in);
    start_game(w, seed, DIFFICULTY_NORMAL, false);
    skip_intro(w, in);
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
        tick(&w, &in, false);
        stored += count_events(&w, EVT_SPECIAL_STORED, kinds[i]);
        if (count_events(&w, EVT_STORAGE_FULL, kinds[i]) > 0) {
            full++;
            CHECK(w.score == score_before + 250);   /* Normal: x1 */
        }
    }
    CHECK(stored == 3 && full == 1);
    CHECK(w.storage.count == 3 && w.storage.slots[0] == PICKUP_SHIELD && w.storage.slots[2] == PICKUP_BOMB);
    CHECK(w.player.weapon == WEAPON_BASIC);   /* specials don't touch the gun */

    /* Choosing slots. */
    press(&w, &in, ACTION_SLOT_NEXT);
    CHECK(w.storage.selected == 1 && count_events(&w, EVT_SLOT_SELECTED, 1) == 1);
    press(&w, &in, ACTION_SLOT_PREV);
    press(&w, &in, ACTION_SLOT_PREV);
    CHECK(w.storage.selected == 2);

    /* No USE during a wave intro (keys do nothing then). */
    world_cheat_skip_wave(&w);
    CHECK(w.phase == PHASE_WAVE_INTRO);
    press(&w, &in, ACTION_USE);
    CHECK(w.storage.count == 3 && count_events(&w, EVT_SPECIAL_USED, -1) == 0);
    CHECK(count_events(&w, EVT_SPECIAL_DENIED, -1) == 0);
}

static void test_shield(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 43);
    press(&w, &in, ACTION_USE);                         /* empty storage */
    CHECK(count_events(&w, EVT_SPECIAL_DENIED, -1) == 1);

    storage_add(&w.storage, PICKUP_SHIELD);
    storage_add(&w.storage, PICKUP_SHIELD);
    press(&w, &in, ACTION_USE);
    CHECK(w.player.shield && w.storage.count == 1 && count_events(&w, EVT_SPECIAL_USED, PICKUP_SHIELD) == 1);
    press(&w, &in, ACTION_USE);                         /* a second bubble while one is up: kept */
    CHECK(w.storage.count == 1 && count_events(&w, EVT_SPECIAL_DENIED, -1) == 1);

    /* A shot on the ship pops the shield; the ship lives. */
    int lives = w.lives;
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYING && w.lives == lives && !w.player.shield);
    CHECK(count_events(&w, EVT_SHIELD_BROKEN, -1) == 1 && count_events(&w, EVT_PLAYER_HIT, -1) == 0);
    CHECK(w.player.invuln_timer > 1.0f);

    /* A death keeps what's stored (the second shield) but not the active ones. */
    w.player.invuln_timer = 0.0f;
    player_launch_drones(&w.player);
    w.slowmo_time = 3.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.slowmo_time == 0.0f);
    while (w.phase == PHASE_PLAYER_DEAD) tick(&w, &in, false);
    CHECK(w.player.drone_time == 0.0f && !w.player.shield);
    CHECK(w.storage.count == 1 && w.storage.slots[0] == PICKUP_SHIELD);

    /* A new game empties the storage. */
    w.lives = 1;
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    for (int t = 0; t < 4 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) tick(&w, &in, false);
    CHECK(w.phase == PHASE_GAME_OVER);
    for (int t = 0; t < 2 * GAME_TICK_RATE && w.phase == PHASE_GAME_OVER; t++) tick(&w, &in, (t % 2) == 0);
    CHECK(w.phase == PHASE_WAVE_INTRO && w.storage.count == 0);
}

static void test_drones(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 47);
    hide_formation(&w);
    w.barriers = (Barriers){0};
    storage_add(&w.storage, PICKUP_DRONES);
    press(&w, &in, ACTION_USE);
    CHECK(w.player.drone_time > DRONE_TIME - 0.1f);
    for (int t = 0; t < GAME_TICK_RATE; t++) tick(&w, &in, false);
    int drone_shots = bullet_pool_count_kind(&w.player_bullets, BULLET_DRONE);
    CHECK(drone_shots >= 2);   /* they fire on their own */
    /* The drones beside the ship, one each side. */
    CHECK(w.player.drone_pos[0].x < w.player.pos.x && w.player.drone_pos[1].x > w.player.pos.x);
    /* Their shots don't use up the gun's 3: three quick presses = 3 basic shots. */
    int fired = 0;
    for (int t = 0; t < 40; t++) {
        tick(&w, &in, (t % 14) == 0);
        fired += count_events(&w, EVT_SHOT_FIRED, WEAPON_BASIC);
    }
    CHECK(fired == 3);
    CHECK(w.wave_shots_missed <= 3);   /* drone misses are never counted */

    int expired = 0, ticks = 0;
    while (w.player.drone_time > 0.0f && ticks < 20 * GAME_TICK_RATE) {
        tick(&w, &in, false);
        hide_formation(&w);
        expired += count_events(&w, EVT_POWERUP_EXPIRED, PICKUP_DRONES);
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
    storage_add(&w.storage, PICKUP_BOMB);
    press(&w, &in, ACTION_USE);
    CHECK(count_events(&w, EVT_SPECIAL_USED, PICKUP_BOMB) == 1);
    CHECK(bullet_pool_count(&w.enemy_bullets) == 0 && hazards_bomb_count(&w.hazards) == 0);
    CHECK(count_events(&w, EVT_ENEMY_KILLED, -1) == alive - 1);   /* everyone but the Shielded */
    CHECK(tough->alive && tough->hp == enemy_max_hp(ENEMY_SHIELDED) - 1);
    CHECK(count_events(&w, EVT_PICKUP_DROPPED, -1) == 0);         /* no capsule rain */
    CHECK(w.score > score);

    /* On a boss: 12% of its health. */
    playing_game(&w, &in, 59);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(&w);
    skip_intro(&w, &in);
    CHECK(w.boss.state == BOSS_FIGHTING);
    int hp = w.boss.hp, max = w.boss.max_hp;
    storage_add(&w.storage, PICKUP_BOMB);
    press(&w, &in, ACTION_USE);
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
    storage_add(&a.storage, PICKUP_SLOWMO);
    press(&a, &ia, ACTION_USE);
    press(&b, &ib, ACTION_USE);   /* empty storage: denied, so the inputs match */
    CHECK(a.slowmo_time > 0.0f && b.slowmo_time == 0.0f);
    Bullet *sa = bullet_spawn(&a.enemy_bullets, vec2(100.0f, 300.0f), vec2(0.0f, 300.0f));
    Bullet *sb = bullet_spawn(&b.enemy_bullets, vec2(100.0f, 300.0f), vec2(0.0f, 300.0f));
    float ax = a.formation.origin.x, bx = b.formation.origin.x;
    for (int t = 0; t < 30; t++) { tick(&a, &ia, false); tick(&b, &ib, false); }
    float slow = SDL_fabsf(a.formation.origin.x - ax), fast = SDL_fabsf(b.formation.origin.x - bx);
    CHECK(fast > 0.0f && SDL_fabsf(slow / fast - 0.4f) < 0.05f);
    CHECK(SDL_fabsf((sa->pos.y - 300.0f) / (sb->pos.y - 300.0f) - 0.4f) < 0.02f);
    int expired = 0;
    for (int t = 0; t < 8 * GAME_TICK_RATE; t++) {
        tick(&a, &ia, false);
        expired += count_events(&a, EVT_POWERUP_EXPIRED, PICKUP_SLOWMO);
    }
    CHECK(expired == 1 && a.slowmo_time == 0.0f);

    /* Repair: the walls come back whole. */
    int full = barriers_alive_count(&a.barriers);
    barriers_erase_circle(&a.barriers, vec2((float)GAME_WIDTH * 0.2f, WORLD_BARRIER_Y), 80.0f);
    CHECK(barriers_alive_count(&a.barriers) < full);
    storage_add(&a.storage, PICKUP_REPAIR);
    press(&a, &ia, ACTION_USE);
    CHECK(barriers_alive_count(&a.barriers) == full);
}

/* ---------------------------------------------------------------------------
 * Stage 3: bonuses
 * --------------------------------------------------------------------------- */

/* Destroys grid enemy 'k' with a shot from right below it, in one tick. */
static void kill_enemy(World *w, Input *in, int k)
{
    Enemy *e = &w->formation.enemies[k];
    Vec2 p = formation_enemy_pos(&w->formation, e);
    bullet_spawn(&w->player_bullets, vec2(p.x, p.y + 20.0f), vec2(0.0f, -1500.0f));
    tick(w, in, false);
}

static void test_combo(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 71);
    CHECK(w.combo == 1);
    /* Rays in the bottom row (wave 1): 10 points each, x the combo. */
    int k0 = 4 * FORMATION_COLS;
    int points[9];
    for (int i = 0; i < 9; i++) {
        int before = w.score;
        kill_enemy(&w, &in, k0 + i);
        points[i] = w.score - before;
    }
    /* Kills 1-3 at x1, the 4th starts x2, the 8th is still x2, the 9th x3
     * (each step needs one kill more than the last, game review G-06). */
    CHECK(points[0] == points[2] && points[3] == 2 * points[0] && points[7] == 2 * points[0] &&
          points[8] == 3 * points[0]);
    CHECK(w.combo == 3);
    /* Waiting too long breaks the chain. */
    int changed = 0;
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        tick(&w, &in, false);
        changed += count_events(&w, EVT_COMBO_CHANGED, 1);
    }
    CHECK(w.combo == 1 && changed == 1);
    /* A death breaks it too. */
    for (int i = 0; i < 4; i++) kill_enemy(&w, &in, 3 * FORMATION_COLS + i);
    CHECK(w.combo == 2);
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.combo == 1);
    /* The combo never passes 8 (in play: a wreck's kills start no chain, review P4-02). */
    while (w.phase == PHASE_PLAYER_DEAD) tick(&w, &in, false);
    for (int i = 0; i < 47; i++) powerups_register_kill(&w);
    CHECK(w.combo == 7);   /* 48 kills: one short of x8 */
    for (int i = 0; i < 100; i++) powerups_register_kill(&w);
    CHECK(w.combo == 8);
    /* Sound only when it rises. */
    SfxId id; float v, pan;
    GameEvent up = { .type = EVT_COMBO_CHANGED, .value = 3 }, down = { .type = EVT_COMBO_CHANGED, .value = 1 };
    CHECK(sound_for_event(&up, &id, &v, &pan) && id == SFX_COMBO_UP && !sound_for_event(&down, &id, &v, &pan));
}

static void test_extra_lives(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 73);
    int start = w.lives;
    w.score = 19995;
    kill_enemy(&w, &in, 4 * FORMATION_COLS);   /* +10: passes 20,000 */
    CHECK(w.lives == start + 1 && count_events(&w, EVT_EXTRA_LIFE, 0) == 1 && w.next_life_score == 70000);
    w.score = 69995;
    kill_enemy(&w, &in, 4 * FORMATION_COLS + 1);
    CHECK(w.lives == start + 2 && w.next_life_score == 120000);
    w.score = 119995;                           /* at the cap: no more lives, the threshold still moves */
    kill_enemy(&w, &in, 4 * FORMATION_COLS + 2);
    CHECK(w.lives == start + 2 && w.next_life_score == 170000 && count_events(&w, EVT_EXTRA_LIFE, -1) == 0);

    /* A 1-UP capsule: a life, or 1,000 points at the cap. */
    int score = w.score;
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_ONE_UP);
    tick(&w, &in, false);
    CHECK(w.lives == start + 2 && w.score == score + 1000);
    w.lives = start;
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_ONE_UP);
    tick(&w, &in, false);
    CHECK(w.lives == start + 1 && count_events(&w, EVT_EXTRA_LIFE, 1) == 1);
}

static void test_medals(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 79);
    int values[4] = { 0 };
    for (int i = 0; i < 3; i++) {
        pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
        tick(&w, &in, false);
        for (int k = 0; k < w.events.count; k++) {
            if (w.events.items[k].type == EVT_MEDAL_COLLECTED) values[i] = w.events.items[k].value;
        }
    }
    CHECK(values[0] == 100 && values[1] == 200 && values[2] == 300 && w.medal_chain == 3);
    /* One that falls far away is missed: the chain breaks. */
    pickups_spawn(&w.pickups, vec2(w.player.pos.x > 960.0f ? 200.0f : 1700.0f, 700.0f), PICKUP_MEDAL);
    int lost = 0;
    for (int t = 0; t < 4 * GAME_TICK_RATE; t++) {
        tick(&w, &in, false);
        lost += count_events(&w, EVT_MEDAL_LOST, -1);
    }
    CHECK(lost == 1 && w.medal_chain == 0 && pickups_count(&w.pickups) == 0);   /* gone at once, no lying around */
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick(&w, &in, false);
    CHECK(w.medal_chain == 1);
    /* The value stops growing at 2,000. */
    w.medal_chain = 40;
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick(&w, &in, false);
    for (int k = 0; k < w.events.count; k++) {
        if (w.events.items[k].type == EVT_MEDAL_COLLECTED) CHECK(w.events.items[k].value == 2000);
    }
}

static void test_carrier(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 83);
    /* Make it come now. */
    w.carrier_timer = 0.01f;
    tick(&w, &in, false);
    CHECK(w.carrier.active && count_events(&w, EVT_CARRIER_APPEARED, -1) == 1);
    for (int t = 0; t < GAME_TICK_RATE; t++) tick(&w, &in, false);   /* well on screen */
    int score = w.score;
    bool destroyed = false, dropped = false;
    for (int shot = 0; shot < CARRIER_HP && w.carrier.active; shot++) {
        bullet_spawn(&w.player_bullets, vec2(w.carrier.pos.x, w.carrier.pos.y + 40.0f), vec2(0.0f, -1500.0f));
        for (int t = 0; t < 5; t++) {
            tick(&w, &in, false);
            destroyed |= count_events(&w, EVT_CARRIER_DESTROYED, -1) > 0;
            dropped   |= destroyed && count_events(&w, EVT_PICKUP_DROPPED, -1) > 0;
        }
    }
    CHECK(destroyed && dropped && !w.carrier.active && w.score == score + 500);

    /* One left alone gets across. */
    w.carrier_timer = 0.01f;
    int escaped = 0;
    for (int t = 0; t < 15 * GAME_TICK_RATE; t++) {
        tick(&w, &in, false);
        hide_formation(&w);   /* nobody shoots it by accident */
        escaped += count_events(&w, EVT_CARRIER_ESCAPED, -1);
    }
    CHECK(escaped == 1 && !w.carrier.active);

    /* How often: about 2 formation waves in 3, never on a boss wave. */
    start_game(&w, 89, DIFFICULTY_NORMAL, true);
    int formation_waves = 0, with_carrier = 0;
    for (int i = 0; i < 60; i++) {
        bool boss = (w.wave_def.kind == WAVE_BOSS);
        if (boss) CHECK(w.carrier_timer < 0.0f);
        else { formation_waves++; with_carrier += (w.carrier_timer > 0.0f) ? 1 : 0; }
        world_cheat_skip_wave(&w);
    }
    float share = (float)with_carrier / (float)formation_waves;
    printf("  carrier on %d of %d formation waves (%.0f%%)\n", with_carrier, formation_waves, (double)(share * 100.0f));
    CHECK(share > 0.45f && share < 0.85f);
}

/* ---------------------------------------------------------------------------
 * Stage 4: upgrades
 * --------------------------------------------------------------------------- */

static void test_upgrade_offers(void)
{
    Upgrades u = {0};
    Rng rng;
    rng_seed(&rng, 5, 1);
    UpgradeId out[UPGRADE_OFFER];
    int seen[UPGRADE_COUNT] = {0};
    for (int k = 0; k < 500; k++) {
        CHECK(upgrade_offer(&u, &rng, out) == UPGRADE_OFFER);
        CHECK(out[0] != out[1] && out[1] != out[2] && out[0] != out[2]);   /* three DIFFERENT ones */
        for (int i = 0; i < UPGRADE_OFFER; i++) seen[out[i]]++;
    }
    for (int i = 0; i < UPGRADE_COUNT; i++) CHECK(seen[i] > 80);   /* every one comes up, fairly often */
    /* Ranks stop at the max, and maxed ones are never offered. */
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        for (int k = 0; k < 5; k++) upgrade_take(&u, (UpgradeId)i);
        CHECK(upgrade_rank(&u, (UpgradeId)i) == upgrade_info((UpgradeId)i)->max_rank);
    }
    CHECK(upgrade_offer(&u, &rng, out) == 0);
    u.rank[UPG_MAGNET] = 0;
    u.rank[UPG_LUCKY]  = 1;
    CHECK(upgrade_offer(&u, &rng, out) == 2);
    CHECK((out[0] == UPG_MAGNET && out[1] == UPG_LUCKY) || (out[0] == UPG_LUCKY && out[1] == UPG_MAGNET));
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        const UpgradeInfo *info = upgrade_info((UpgradeId)i);
        CHECK(info->max_rank >= 1 && info->name && info->line1 && info->line2 && info->tag);
    }
}

/* Plays to the first boss and destroys it; returns with the pick on screen. */
static void beat_first_boss(World *w, Input *in, Uint64 seed)
{
    playing_game(w, in, seed);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(w);
    skip_intro(w, in);
    w->boss.hp = 1;
    for (int t = 0; t < 10 * GAME_TICK_RATE && w->phase != PHASE_UPGRADE; t++) {
        w->player.invuln_timer = 1000.0f;
        if (boss_active(&w->boss) && w->boss.state == BOSS_FIGHTING && bullet_pool_count(&w->player_bullets) == 0) {
            Vec2 core = boss_core_pos(&w->boss);
            bullet_spawn(&w->player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
        }
        for (int k = 0; k < FORMATION_CAPACITY; k++) {   /* no Splitlings or drones to clear up */
            if (w->formation.enemies[k].alive) formation_kill(&w->formation, &w->formation.enemies[k]);
        }
        tick(w, in, false);
    }
}

static void test_upgrade_pick(void)
{
    World w;
    Input in;
    beat_first_boss(&w, &in, 97);
    CHECK(w.phase == PHASE_UPGRADE && w.offer_count == 3 && w.offer_selected == 1);
    while (w.hitstop_ticks > 0) tick(&w, &in, false);   /* the wave-clear freeze swallows input */
    int wave = w.wave;
    /* FIRE straight away is ignored (you were just shooting the boss). */
    tick(&w, &in, true);
    tick(&w, &in, false);
    CHECK(w.phase == PHASE_UPGRADE);
    /* Right: the next card. */
    press(&w, &in, ACTION_MOVE_RIGHT);
    CHECK(w.offer_selected == 2 && count_events(&w, EVT_UPGRADE_SELECTED, 2) == 1);
    press(&w, &in, ACTION_MOVE_RIGHT);
    CHECK(w.offer_selected == 0);   /* wraps */
    UpgradeId chosen = w.offer[0];
    for (int t = 0; t < GAME_TICK_RATE; t++) tick(&w, &in, false);
    tick(&w, &in, true);
    CHECK(count_events(&w, EVT_UPGRADE_CHOSEN, (int)chosen) == 1);
    CHECK(upgrade_rank(&w.upgrades, chosen) == 1);
    CHECK(w.phase == PHASE_BONUS && w.wave == wave);   /* M11: the bonus stage comes first... */
    for (int t = 0; t < 40 * GAME_TICK_RATE && w.phase != PHASE_WAVE_INTRO; t++) tick(&w, &in, false);
    CHECK(w.phase == PHASE_WAVE_INTRO && w.wave == wave + 1);   /* ...then the next wave */

    /* Upgrades survive a death; a new game starts without them. */
    w.upgrades.rank[UPG_SPEED] = 2;
    powerups_apply_upgrades(&w);
    skip_intro(&w, &in);
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick(&w, &in, false);
    while (w.phase == PHASE_PLAYER_DEAD) tick(&w, &in, false);
    CHECK(SDL_fabsf(w.player.mods.speed - 1.2f) < 1e-4f);
    start_game(&w, 97, DIFFICULTY_NORMAL, false);
    CHECK(w.upgrades.rank[UPG_SPEED] == 0 && w.player.mods.speed == 1.0f);
}

/* A game in play with upgrade 'id' at 'rank'. */
static void game_with_upgrade(World *w, Input *in, UpgradeId id, int rank)
{
    playing_game(w, in, 101);
    w->upgrades.rank[id] = rank;
    powerups_apply_upgrades(w);
}

static void test_upgrade_effects(void)
{
    World w;
    Input in;

    /* FASTER SHIP 3: 30% further per tick. */
    game_with_upgrade(&w, &in, UPG_SPEED, 3);
    w.player.pos.x = 500.0f;
    hold_enemies(&w);
    fake_input(&in, false, 1.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(SDL_fabsf((w.player.pos.x - 500.0f) - 900.0f * 1.3f * GAME_TICK_DT) < 0.01f);

    /* QUICKER SHOTS 2: the basic gun's cooldown x0.8. */
    game_with_upgrade(&w, &in, UPG_COOLDOWN, 2);
    tick(&w, &in, true);
    CHECK(SDL_fabsf(w.player.fire_cooldown - 0.18f * 0.8f) < 1e-4f);

    /* ONE MORE SHOT 2: 5 basic shots on screen. */
    game_with_upgrade(&w, &in, UPG_EXTRA_SHOT, 2);
    hide_formation(&w);
    w.barriers = (Barriers){0};
    int most = 0;
    for (int t = 0; t < 40; t++) {
        w.player.fire_cooldown = 0.0f;   /* only the on-screen limit may stop it */
        tick(&w, &in, (t % 2) == 0);
        most = SDL_max(most, bullet_pool_count(&w.player_bullets));
    }
    CHECK(most == 5);

    /* LONGER POWER 2: weapons, drones and slow-mo x1.5. */
    game_with_upgrade(&w, &in, UPG_DURATION, 2);
    player_give_weapon(&w.player, WEAPON_RAPID);
    player_launch_drones(&w.player);
    CHECK(w.player.weapon_time == WEAPON_TIME * 1.5f && w.player.drone_time == DRONE_TIME * 1.5f);
    storage_add(&w.storage, PICKUP_SLOWMO);
    press(&w, &in, ACTION_USE);
    CHECK(SDL_fabsf(w.slowmo_time - SLOWMO_TIME * 1.5f) < 0.05f);

    /* MAGNET: a capsule falling 150 to the side is pulled in and caught;
     * without the magnet it falls past. */
    for (int rank = 0; rank <= 1; rank++) {
        game_with_upgrade(&w, &in, UPG_MAGNET, rank);
        pickups_spawn(&w.pickups, vec2(w.player.pos.x + 150.0f, w.player.pos.y - 250.0f), PICKUP_RAPID);
        int caught = 0;
        for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
            tick(&w, &in, false);
            caught += count_events(&w, EVT_POWERUP_COLLECTED, -1);
        }
        CHECK(caught == rank);
    }

    /* TOUGHER WALLS 2: the next wave's walls take 2 more hits. */
    game_with_upgrade(&w, &in, UPG_WALLS, 2);
    world_cheat_skip_wave(&w);
    CHECK(w.barriers.max_hp == difficulty_profile(DIFFICULTY_NORMAL)->barrier_hp + 2);

    /* BIGGER STORAGE: 4 slots. */
    game_with_upgrade(&w, &in, UPG_STORAGE, 1);
    for (int i = 0; i < 4; i++) CHECK(storage_add(&w.storage, PICKUP_BOMB));
    CHECK(!storage_add(&w.storage, PICKUP_BOMB));

    /* START SHIELDED: a shield at the start of every wave. */
    game_with_upgrade(&w, &in, UPG_SHIELD_START, 1);
    CHECK(!w.player.shield);
    world_cheat_skip_wave(&w);
    CHECK(w.player.shield);

    /* MEDAL VALUE 1: the first medal is worth 150. */
    game_with_upgrade(&w, &in, UPG_MEDALS, 1);
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick(&w, &in, false);
    CHECK(count_events(&w, EVT_MEDAL_COLLECTED, 150) == 1);

    /* LUCKY 3: capsules drop 75% more often (many rolls, no pity). */
    int drops[2] = { 0, 0 };
    for (int lucky = 0; lucky <= 1; lucky++) {
        game_with_upgrade(&w, &in, UPG_LUCKY, lucky * 3);
        for (int k = 0; k < 20000; k++) {
            pickups_clear(&w.pickups);
            w.kills_since_drop = 0;
            events_clear(&w.events);
            powerups_maybe_drop(&w, vec2(500.0f, 300.0f), ENEMY_HEX);
            drops[lucky] += pickups_count(&w.pickups) - pickups_count_type(&w.pickups, PICKUP_MEDAL);
        }
    }
    float ratio = (float)drops[1] / (float)drops[0];
    printf("  lucky 3: %d drops vs %d (x%.2f)\n", drops[1], drops[0], (double)ratio);
    CHECK(ratio > 1.6f && ratio < 1.9f);
}

/* ---------------------------------------------------------------------------
 * Review pass 4: phase seams
 * --------------------------------------------------------------------------- */

/* P4-01: a landing restart redoes the carrier like a wave start, and START
 * SHIELDED reaches the respawned ship. */
static void test_landing_restart(void)
{
    World w;
    Input in;
    game_with_upgrade(&w, &in, UPG_SHIELD_START, 1);
    w.player.shield = false;
    w.carrier_timer = 0.01f;
    tick(&w, &in, false);
    CHECK(w.carrier.active);
    int lives = w.lives;
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) w.formation.origin.y += 10.0f;
    w.formation.prev_origin = w.formation.origin;
    w.player.invuln_timer = 0.0f;
    bool restarted = false;
    for (int t = 0; t < 3 && !restarted; t++) {
        tick(&w, &in, false);
        restarted = count_events(&w, EVT_WAVE_STARTED, 1) > 0;
    }
    CHECK(restarted && w.lives == lives - 1 && w.phase == PHASE_PLAYER_DEAD);
    CHECK(!w.carrier.active);                                                    /* the old carrier is gone */
    CHECK(w.carrier_timer < 0.0f || (w.carrier_timer >= 10.0f && w.carrier_timer <= 25.0f));   /* rescheduled */
    while (w.phase == PHASE_PLAYER_DEAD) tick(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYING && w.player.shield);                           /* the owed shield */
    /* An ordinary death (not a landing) owes nothing. */
    w.player.shield = false;
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick(&w, &in, false);
    while (w.phase == PHASE_PLAYER_DEAD) tick(&w, &in, false);
    CHECK(!w.player.shield);
}

/* Kills a ship with an enemy shot while one of its own shots is about to
 * hit a Ray: the kill lands while the ship is a wreck. */
static void posthumous_kill(World *w, Input *in)
{
    /* Five shots under five Rays of the bottom row: enough kills to start a
     * combo chain (4 kills) if anything let one start. */
    for (int i = 0; i < 5; i++) {
        Enemy *e = &w->formation.enemies[4 * FORMATION_COLS + 2 + i];
        Vec2 p = formation_enemy_pos(&w->formation, e);
        bullet_spawn(&w->player_bullets, vec2(p.x, p.y + 60.0f), vec2(0.0f, -1500.0f));   /* hits in ~2 ticks */
    }
    w->player.invuln_timer = 0.0f;
    w->player.shield = false;
    bullet_spawn(&w->enemy_bullets, w->player.pos, vec2(0.0f, 10.0f));             /* hits now */
    tick(w, in, false);
}

/* P4-02: shots in flight after the killing hit still score, but can't give
 * a life, start a combo or drop random capsules / medals. */
static void test_posthumous_kills(void)
{
    World w;
    Input in;
    /* Last life, 5 points short of the first extra life. */
    playing_game(&w, &in, 109);
    w.lives = 1;
    w.score = 19995;
    w.kills_since_drop = 100000;   /* without the gate, this kill would surely drop a capsule */
    posthumous_kill(&w, &in);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.lives == 0);
    int kills = 0, drops = 0, lives_gained = 0, combos = 0;
    for (int t = 0; t < 3 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) {
        tick(&w, &in, false);
        kills        += count_events(&w, EVT_ENEMY_KILLED, -1);
        drops        += count_events(&w, EVT_PICKUP_DROPPED, -1);
        lives_gained += count_events(&w, EVT_EXTRA_LIFE, -1);
        combos       += count_events(&w, EVT_COMBO_CHANGED, -1);
        CHECK(w.lives == 0 && w.combo == 1);
    }
    CHECK(kills == 5 && w.score >= 20005);          /* the kills still score (plainly, x1)... */
    CHECK(drops == 0 && lives_gained == 0 && combos == 0 && pickups_count(&w.pickups) == 0);
    CHECK(w.phase == PHASE_GAME_OVER);              /* ...and the game still ends */

    /* With lives left, the life isn't lost: it's paid when the ship returns. */
    playing_game(&w, &in, 109);
    w.lives = 2;
    w.score = 19995;
    posthumous_kill(&w, &in);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.lives == 1);
    lives_gained = 0;
    while (w.phase == PHASE_PLAYER_DEAD) {
        tick(&w, &in, false);
        lives_gained += count_events(&w, EVT_EXTRA_LIFE, -1);
    }
    CHECK(w.phase == PHASE_PLAYING && w.lives == 2 && lives_gained == 1 && w.next_life_score == 70000);
}

/* The new events have names and the right sounds. */
static void test_sounds(void)
{
    SfxId id;
    float volume, pan;
    GameEvent e = { .type = EVT_SHOT_FIRED, .value = WEAPON_LASER, .x = 960.0f };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_PLAYER_LASER);
    e.value = WEAPON_BASIC;
    float basic_volume = 0.0f;
    CHECK(sound_for_event(&e, &id, &basic_volume, &pan) && id == SFX_PLAYER_SHOT);
    e.value = WEAPON_RAPID;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_PLAYER_SHOT && volume < basic_volume);
    e = (GameEvent){ .type = EVT_POWERUP_COLLECTED };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_POWERUP);
    e.type = EVT_POWERUP_EXPIRED;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_POWER_DOWN);
    e.type = EVT_PICKUP_DROPPED;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_PICKUP_DROP);
    CHECK(event_type_from_name("powerup_collected") == EVT_POWERUP_COLLECTED);
    CHECK(event_type_from_name("pickup_dropped") == EVT_PICKUP_DROPPED);
    CHECK(event_type_from_name("powerup_expired") == EVT_POWERUP_EXPIRED);
    e = (GameEvent){ .type = EVT_SPECIAL_USED, .value = PICKUP_BOMB };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SMART_BOMB);
    e.value = PICKUP_SLOWMO;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SLOWMO);
    e.value = PICKUP_SHIELD;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SPECIAL_USE);
    e.type = EVT_SHIELD_BROKEN;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SHIELD_BREAK);
    e.type = EVT_SPECIAL_DENIED;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_DENIED);
    for (int t = 0; t < EVT_COUNT; t++) CHECK(event_type_name((EventType)t) != NULL);   /* every event is named */
}

int main(void)
{
    printf("test_powerups\n");
    char path[1024];
    if (!asset_path(path, sizeof path, "data/waves/classic.txt") || !wave_set_load(&g_classic, path)) {
        printf("can't load the Classic waves\n");
        return 1;
    }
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
    test_combo();
    test_extra_lives();
    test_medals();
    test_carrier();
    test_upgrade_offers();
    test_upgrade_pick();
    test_upgrade_effects();
    test_landing_restart();
    test_posthumous_kills();
    test_sounds();
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
