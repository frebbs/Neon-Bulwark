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
    player_init(&p);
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
    CHECK(weapon_fire(WEAPON_SPREAD, 1, &pool, vec2(500.0f, 900.0f)) == 3);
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
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f)) == 5);
    /* The on-screen limit: 15 at level 2 = 3 fans, the 4th doesn't fit. */
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f)) == 5);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f)) == 5);
    CHECK(weapon_fire(WEAPON_SPREAD, 2, &pool, vec2(500.0f, 900.0f)) == 0);

    /* Laser bolts are their own kind and pierce. */
    bullet_pool_clear(&pool);
    CHECK(weapon_fire(WEAPON_LASER, 1, &pool, vec2(500.0f, 900.0f)) == 1);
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
        expired += count_events(&w, EVT_POWERUP_EXPIRED, WEAPON_SPREAD);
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
        weapon_fire(WEAPON_LASER, level, &w.player_bullets, vec2(x, y));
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
    weapon_fire(WEAPON_LASER, 3, &w.player_bullets, vec2(p.x, p.y + 60.0f));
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

    /* Every type has a name, a letter and a weapon. */
    for (int i = 0; i < PICKUP_TYPE_COUNT; i++) {
        CHECK(pickup_name((PickupType)i)[0] != '\0' && pickup_letter((PickupType)i) != '\0');
        CHECK(pickup_weapon((PickupType)i) != WEAPON_BASIC);
    }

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
        log.max_in_play = SDL_max(log.max_in_play, pickups_count(&w.pickups));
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

    /* The chance table: every enemy can drop, tougher ones more often. */
    for (int t = 0; t < ENEMY_TYPE_COUNT; t++) {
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
    test_death();
    test_drops();
    test_boss_drops();
    test_sounds();
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
