/* =============================================================================
 * tests/test_world.c: headless tests of the game rules (no window, no GPU)
 *
 * Because the World only needs an Input struct (which we can fill in by hand)
 * and a fixed dt, we can simulate minutes of play in milliseconds and check
 * the rules. Run with:  ctest --test-dir build   (or the test target in CLion)
 *
 * Each CHECK prints the failing condition and line, and counts the failure.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/demo_bot.h"
#include "game/pickup.h"
#include "game/world_internal.h"   /* world_enemy_destroyed (M11 Elite drop test) */
#include "core/paths.h"
#include "core/app.h"   /* app_music_for_world (M12) */

static int g_failures = 0;

/* The real Classic waves (data/waves/classic.txt), loaded once in main.
 * 'static' at file level: one copy for the whole program, zeroed at start.
 * It's about 13 KB, too big to want on the stack in every test. */
static WaveSet g_classic;

/* Starting lives on Normal, the difficulty most tests use. */
#define NORMAL_LIVES (difficulty_profile(DIFFICULTY_NORMAL)->lives)

/* A macro rather than a function, so it can print the condition's source
 * text (#cond turns the expression into a string) and the line it's on. */
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                  \
        }                                                                  \
    } while (0)

/* Starts a Classic game (the mode most tests use). */
static void start_game_cheats(World *w, Uint64 seed, Difficulty d, bool infinite_lives)
{
    GameSetup setup = {
        .mode = MODE_CLASSIC, .difficulty = d, .seed = seed,
        .classic = &g_classic, .infinite_lives = infinite_lives,
    };
    world_start(w, &setup);
}

static void start_game(World *w, Uint64 seed, Difficulty d)
{
    start_game_cheats(w, seed, d, false);
}

/* Replaces the current formation with Classic wave 'wave''s. */
static void spawn_classic(World *w, int wave)
{
    const WaveDef *def = wave_set_get(&g_classic, wave);
    if (def != NULL) formation_spawn(&w->formation, def, wave_pressure(wave, w->difficulty));
}

/* Fakes one tick of input: sets the flags directly, as input_update would. */
static void fake_input(Input *in, bool fire, float move_x)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        in->was_down[a] = in->down[a];
    }
    in->down[ACTION_FIRE] = fire;
    for (int a = 0; a < ACTION_COUNT; a++) {
        in->pressed[a] = in->down[a] && !in->was_down[a];
    }
    in->move_x = move_x;
}

/* A simple "bot": sweeps left and right, tapping fire every 12 ticks. */
static void bot_input(Input *in, Uint64 tick)
{
    bool  fire = (tick % 12) < 2;
    float move = ((tick / 150) % 2 == 0) ? 1.0f : -1.0f;
    fake_input(in, fire, move);
}

static void test_full_session(void)
{
    /* World is a few KB, so living on the stack is fine. memset gives us a
     * clean Input. */
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 12345, DIFFICULTY_NORMAL);

    CHECK(w.phase == PHASE_WAVE_INTRO);
    CHECK(w.lives == NORMAL_LIVES);
    CHECK(w.formation.alive_count == wave_enemy_count(&w.wave_def));

    bool saw_playing = false, saw_dead = false, saw_game_over = false, saw_restart = false;
    int  max_wave = 0, max_score = 0, max_particles = 0, total_events = 0;
    int  kills = 0, game_overs = 0, phase_game_overs = 0, waves_cleared = 0;
    WorldPhase prev = w.phase;

    for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 600; t++) {   /* 10 simulated minutes */
        int alive_before = w.formation.alive_count;
        int score_before = w.score;
        bot_input(&in, t);
        world_update(&w, &in, GAME_TICK_DT);

        /* The events must agree with what changed in the World. */
        int tick_kills = 0, tick_points = 0, tick_spawned = 0, tick_escaped = 0;
        bool wave_started = false, game_started = false;
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_ENEMY_KILLED)  tick_kills++;
            if (e->type == EVT_BONUS_HIT)     tick_kills++;   /* M11: a bonus flyer shot down leaves play too */
            if (e->type == EVT_ENEMY_SPAWNED) tick_spawned++;
            if (e->type == EVT_ENEMY_ESCAPED) tick_escaped++;
            if (e->type == EVT_SCORE_CHANGED) tick_points += e->value;
            if (e->type == EVT_WAVE_STARTED)  wave_started = true;
            if (e->type == EVT_BONUS_STARTED) wave_started = true;   /* M11: a bonus stage brings its flights all at once */
            if (e->type == EVT_GAME_STARTED)  game_started = true;
            if (e->type == EVT_GAME_OVER)     game_overs++;
            if (e->type == EVT_WAVE_CLEARED) {
                waves_cleared++;
                CHECK(e->wave == w.wave - 1);   /* reported before the next wave began */
            }
        }
        kills += tick_kills;
        if (!wave_started) {
            /* Every change in the number of enemies was reported. */
            CHECK(w.formation.alive_count - alive_before == tick_spawned - tick_kills - tick_escaped);
        }
        if (!game_started) {
            CHECK(w.score - score_before == tick_points);   /* every point was reported */
        }
        CHECK(w.events.dropped == 0);
        if (prev != PHASE_GAME_OVER && w.phase == PHASE_GAME_OVER) phase_game_overs++;

        if (w.phase == PHASE_PLAYING)     saw_playing = true;
        if (w.phase == PHASE_PLAYER_DEAD) saw_dead = true;
        if (w.phase == PHASE_GAME_OVER)   saw_game_over = true;
        if (prev == PHASE_GAME_OVER && w.phase == PHASE_WAVE_INTRO) {
            saw_restart = true;
            CHECK(w.score == 0);
            CHECK(w.lives == NORMAL_LIVES);
            CHECK(w.wave == 1);
            CHECK(w.hi_score >= max_score);   /* hi-score survives restarts */
        }
        prev = w.phase;

        /* Invariants that must hold on every tick. */
        CHECK(w.lives >= 0 && w.lives <= NORMAL_LIVES + 2);   /* a 1-UP or extra life: up to 2 more than the start */        CHECK(w.formation.alive_count >= 0 && w.formation.alive_count <= FORMATION_CAPACITY);
        CHECK(w.hi_score >= w.score);
        CHECK(w.player.pos.x >= 0.0f && w.player.pos.x <= (float)GAME_WIDTH);
        CHECK(particles_alive(&w.particles) >= 0 && particles_alive(&w.particles) <= PARTICLE_MAX);
        CHECK(w.trauma >= 0.0f && w.trauma <= 1.0f);
        CHECK(w.events.count >= 0 && w.events.count <= EVENT_QUEUE_MAX);
        total_events += w.events.count;
        if (particles_alive(&w.particles) > max_particles) max_particles = particles_alive(&w.particles);

        if (w.wave > max_wave)   max_wave = w.wave;
        if (w.score > max_score) max_score = w.score;
    }

    CHECK(saw_playing);
    CHECK(saw_dead);
    CHECK(saw_game_over);
    CHECK(saw_restart);
    CHECK(max_score > 0);
    CHECK(max_particles > 0);   /* kills and shots produced effects */
    CHECK(total_events > 0);    /* and events */
    CHECK(kills > 0);
    CHECK(waves_cleared > 0);
    CHECK(game_overs == phase_game_overs);   /* exactly one EVT_GAME_OVER per game over */
    printf("  session: best score %d, reached wave %d, peak particles %d, %d kills, %d game overs\n",
           max_score, max_wave, max_particles, kills, game_overs);
}

static void test_determinism(void)
{
    /* Same seed + same inputs must produce exactly the same game. This is
     * what will make replays and the daily challenge work. */
    World a, b;
    Input ia, ib;
    memset(&ia, 0, sizeof ia);
    memset(&ib, 0, sizeof ib);
    start_game(&a, 777, DIFFICULTY_NORMAL);
    start_game(&b, 777, DIFFICULTY_NORMAL);

    for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 120; t++) {
        bot_input(&ia, t);
        bot_input(&ib, t);
        world_update(&a, &ia, GAME_TICK_DT);
        world_update(&b, &ib, GAME_TICK_DT);
    }
    CHECK(a.score == b.score);
    CHECK(a.wave == b.wave);
    CHECK(a.lives == b.lives);
    CHECK(a.formation.alive_count == b.formation.alive_count);
    CHECK(a.player.pos.x == b.player.pos.x);
    CHECK(particles_alive(&a.particles) == particles_alive(&b.particles));
}

static void test_bullet_pool(void)
{
    BulletPool pool;
    bullet_pool_clear(&pool);
    CHECK(bullet_pool_count(&pool) == 0);

    /* Fill every slot; the next spawn must fail with NULL. */
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        CHECK(bullet_spawn(&pool, vec2(100.0f, 500.0f), vec2(0.0f, -100.0f)) != NULL);
    }
    CHECK(bullet_spawn(&pool, vec2(0.0f, 0.0f), vec2(0.0f, 0.0f)) == NULL);
    CHECK(bullet_pool_count(&pool) == BULLET_POOL_SIZE);

    /* Fly them off the top of the screen; all slots become free again. */
    for (int t = 0; t < 600; t++) {
        bullet_pool_update(&pool, GAME_TICK_DT);
    }
    CHECK(bullet_pool_count(&pool) == 0);
}

/* Counts live particles the slow way, to cross-check alive_count. */
static int count_particles(const ParticleSystem *ps)
{
    int n = 0;
    for (int i = 0; i < PARTICLE_MAX; i++) {
        if (ps->items[i].alive) n++;
    }
    return n;
}

static void test_particle_pool(void)
{
    /* ParticleSystem is ~90 KB. 'static' puts it in the program's data
     * area instead of on the stack, which is the usual choice for big
     * objects that a function needs. */
    static ParticleSystem ps;
    particles_init(&ps, 42);
    CHECK(particles_alive(&ps) == 0);

    /* Spawning far more than fits must fill the pool and then fail safely. */
    for (int i = 0; i < PARTICLE_MAX / 20; i++) {
        particles_explosion(&ps, vec2(960.0f, 540.0f), (Color){ 1.0f, 0.5f, 0.2f, 1.0f });
    }
    CHECK(particles_alive(&ps) == PARTICLE_MAX);
    CHECK(particle_spawn(&ps, PARTICLE_DOT, vec2(0.0f, 0.0f)) == NULL);
    CHECK(count_particles(&ps) == particles_alive(&ps));

    /* Every effect is short-lived: after 3 seconds the pool is empty again. */
    for (int t = 0; t < GAME_TICK_RATE * 3; t++) {
        particles_update(&ps, GAME_TICK_DT);
        CHECK(count_particles(&ps) == particles_alive(&ps));
    }
    CHECK(particles_alive(&ps) == 0);
    CHECK(particle_spawn(&ps, PARTICLE_DOT, vec2(0.0f, 0.0f)) != NULL);   /* slots are reusable */
}

static void test_fire_needs_presses(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 1, DIFFICULTY_NORMAL);

    /* Skip the wave intro (firing isn't allowed during it). */
    while (w.phase == PHASE_WAVE_INTRO) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }

    /* Holding fire for a whole second must produce exactly ONE shot. */
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        fake_input(&in, true, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(bullet_pool_count(&w.player_bullets) <= 1);

    /* Mashing fire every other tick: never more than 3 shots in flight. */
    for (int t = 0; t < GAME_TICK_RATE * 2; t++) {
        fake_input(&in, (t % 2) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        CHECK(bullet_pool_count(&w.player_bullets) <= 3);
    }
}

/* Accessibility (M10 stage 5): auto-fire and the game speed's bookkeeping. */
static void test_accessibility(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 7, DIFFICULTY_NORMAL);
    CHECK(w.speed_percent == 100 && !w.assisted && world_hiscore_counts(&w));

    /* During the intro auto-fire leaves FIRE alone (it would do nothing, but
     * the same rule protects the upgrade pick and the game-over screen). */
    Input copy = in;
    world_apply_autofire(&w, &copy);
    CHECK(!copy.down[ACTION_FIRE] && !copy.pressed[ACTION_FIRE]);
    while (w.phase == PHASE_WAVE_INTRO) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }

    /* Playing, hands off: no shots without auto-fire... */
    int shots = 0;
    for (int t = 0; t < GAME_TICK_RATE * 2; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) shots += (w.events.items[i].type == EVT_SHOT_FIRED);
    }
    CHECK(shots == 0);
    /* ...and a steady stream with it, still within the gun's limits. */
    for (int t = 0; t < GAME_TICK_RATE * 2 && w.phase == PHASE_PLAYING; t++) {
        fake_input(&in, false, 0.0f);
        copy = in;
        world_apply_autofire(&w, &copy);
        CHECK(copy.down[ACTION_FIRE] && copy.pressed[ACTION_FIRE]);
        world_update(&w, &copy, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) shots += (w.events.items[i].type == EVT_SHOT_FIRED);
        CHECK(bullet_pool_count(&w.player_bullets) <= 3);
    }
    CHECK(shots >= 5);
    printf("  auto-fire: %d shots in 2 s\n", shots);

    /* The upgrade pick and the game-over screen never get a fake FIRE. */
    WorldPhase saved = w.phase;
    w.phase = PHASE_UPGRADE;
    copy = in;
    world_apply_autofire(&w, &copy);
    CHECK(!copy.pressed[ACTION_FIRE]);
    w.phase = PHASE_GAME_OVER;
    copy = in;
    world_apply_autofire(&w, &copy);
    CHECK(!copy.pressed[ACTION_FIRE]);
    w.phase = saved;

    /* A slowed game is assisted from the start and never raises the hi-score. */
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 7,
                        .classic = &g_classic, .speed_percent = 85 };
    world_start(&w, &setup);
    CHECK(w.speed_percent == 85 && w.assisted && !world_hiscore_counts(&w));
    for (int t = 0; t < GAME_TICK_RATE * 20 && w.score == 0; t++) {
        fake_input(&in, false, 0.0f);
        copy = in;
        world_apply_autofire(&w, &copy);
        world_update(&w, &copy, GAME_TICK_DT);
    }
    CHECK(w.score > 0);
    CHECK(w.hi_score == 0);
    /* Speeding back up doesn't clear the mark for this game... */
    world_set_speed(&w, 100);
    CHECK(w.speed_percent == 100 && w.assisted);
    /* ...a full-speed game starts clean, and slowing it marks it. */
    setup.speed_percent = 0;   /* 0 = not given = 100 */
    world_start(&w, &setup);
    CHECK(w.speed_percent == 100 && !w.assisted);
    world_set_speed(&w, 70);
    CHECK(w.speed_percent == 70 && w.assisted && !world_hiscore_counts(&w));
}

/* M11 living formations: row markers in the wave file, sliding rows that
 * go their own way and bounce, weaving rows, and a wave of only sliding
 * rows still coming down. */
/* M11 stage 3: fly-in entrances. Every style brings every enemy to its slot
 * in good time, along a smooth curve that stays clear of the walls, while
 * the grid waits; and nobody shoots or dives until they're all in. */
static void test_fly_in(void)
{
    static WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\n"
        "entry = loop\n"
        "row = SSSSSSSSSSSSSS\n"
        "row = HHHHHHHHHHHHHH ~\n"
        "row = HHHHHHHHHHHHHH <\n"
        "row = DDDDDDDDDDDDDD\n"
        "row = RRRRRRRRRRRRRR\n"
        "row = RRRRRRRRRRRRRR\n"
        "row = RRRRRRRRRRRRRR\n"
        "spread = 1.3\n"
        "[wave 2]\n"
        "entry = wiggle\n"
        "row = RRRR\n"));
    CHECK(wave_set_get(&set, 1)->entry == ENTRY_LOOP);
    CHECK(wave_set_get(&set, 2)->entry == ENTRY_NONE);   /* an unknown word is ignored */
    CHECK(wave_entry_from_key("CROSS") == ENTRY_CROSS && wave_entry_from_key("x") == ENTRY_STYLE_COUNT);

    WaveDef def = *wave_set_get(&set, 1);
    static Formation f;   /* static: about 12 KB */
    for (int style = ENTRY_SIDES; style < ENTRY_STYLE_COUNT; style++) {
        formation_spawn(&f, &def, 0.5f);
        int count = f.alive_count;
        formation_begin_entry(&f, (EntryStyle)style);
        CHECK(f.entering == count);
        Vec2 origin = f.origin;
        Vec2 last[FORMATION_MAX];
        bool flying[FORMATION_MAX] = { false };
        bool held = true, low = false, jump = false, parked = true, landed = true;
        int  ticks = 0;
        for (; ticks < GAME_TICK_RATE * 8 && f.entering > 0; ticks++) {
            formation_update(&f, GAME_TICK_DT, true);
            if (f.entering > 0 && (f.origin.x != origin.x || f.origin.y != origin.y)) held = false;
            for (int i = 0; i < FORMATION_MAX; i++) {
                const Enemy *e = &f.enemies[i];
                if (!e->alive) continue;
                Vec2 p = formation_enemy_pos(&f, e);
                if (formation_enemy_waiting(e)) {
                    if (p.y > -500.0f) parked = false;      /* out of reach until its turn */
                } else if (e->state == ENEMY_ENTERING) {
                    if (p.y > 700.0f) low = true;           /* never near the walls (820) or the ship */
                    if (flying[i] && vec2_length(vec2_sub(p, last[i])) > 60.0f) jump = true;   /* smooth: no teleporting */
                    flying[i] = true;
                } else if (flying[i]) {
                    /* Just arrived: its slot is where the curve ended. */
                    if (vec2_length(vec2_sub(p, last[i])) > 30.0f) landed = false;
                    flying[i] = false;
                }
                last[i] = p;
            }
        }
        CHECK(f.entering == 0);
        CHECK(ticks < GAME_TICK_RATE * 6);   /* the biggest wave is in within 6 seconds */
        CHECK(held);
        CHECK(!low);
        CHECK(!jump);
        CHECK(parked);
        CHECK(landed);
        CHECK(f.alive_count == count);
        for (int i = 0; i < FORMATION_MAX; i++) {
            if (f.enemies[i].alive) CHECK(f.enemies[i].state == ENEMY_IN_FORMATION);
        }
        /* Once they're in, the grid marches again. */
        for (int t = 0; t < 10; t++) formation_update(&f, GAME_TICK_DT, true);
        CHECK(f.origin.x != origin.x || f.origin.y != origin.y);
    }
    /* ENTRY_NONE: in place at once; finish_entry skips the show. */
    formation_spawn(&f, &def, 0.5f);
    formation_begin_entry(&f, ENTRY_NONE);
    CHECK(f.entering == 0 && f.enemies[0].state == ENEMY_IN_FORMATION);
    formation_begin_entry(&f, ENTRY_TOP);
    formation_finish_entry(&f);
    CHECK(f.entering == 0 && f.enemies[0].state == ENEMY_IN_FORMATION);

    /* Shooting one on its way in pays double. */
    CHECK(enemy_score(ENEMY_RAY, ENEMY_ENTERING) == 2 * enemy_score(ENEMY_RAY, ENEMY_IN_FORMATION));

    /* In a game: no enemy shots and no dives until the wave is in, then both. */
    World w;
    start_game(&w, 99, DIFFICULTY_NORMAL);
    CHECK(w.wave_def.entry == ENTRY_TOP && w.formation.entering > 0);   /* Classic wave 1 */
    while (w.wave < 23) world_cheat_skip_wave(&w);   /* the biggest entrance: 84 enemies looping in */
    CHECK(w.wave_def.entry == ENTRY_LOOP && w.formation.entering == w.formation.alive_count);
    w.enemy_fire_timer = 0.0f;   /* ready to fire and dive at once: only the entrance holds them back */
    w.dive_timer       = 0.0f;
    Input idle = { 0 };
    bool quiet = true, fired_after = false;
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        /* Read AFTER the update: the tick the last one lands, the others may already fire. */
        bool entering = w.formation.entering > 0;
        if (entering && (bullet_pool_count(&w.enemy_bullets) > 0 || formation_diving_count(&w.formation) > 0)) quiet = false;
        if (!entering && bullet_pool_count(&w.enemy_bullets) > 0) fired_after = true;
        if (w.phase != PHASE_WAVE_INTRO && w.phase != PHASE_PLAYING) break;
    }
    CHECK(quiet);
    CHECK(fired_after);
}

/* M11 stage 4: Escorts, Teleporters, Kamikazes and Elites. */
static Enemy *first_alive(Formation *f, EnemyType type)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (f->enemies[i].alive && f->enemies[i].type == type) return &f->enemies[i];
    }
    return NULL;
}

static void kill_all_of(Formation *f, EnemyType type)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (f->enemies[i].alive && f->enemies[i].type == type) formation_kill(f, &f->enemies[i]);
    }
}

static void test_m11_enemies(void)
{
    static WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\n"
        "row = ..E..\n"
        "row = WDW\n"
        "row = T.T.T\n"
        "row = KKKKK\n"));
    const WaveDef *d = wave_set_get(&set, 1);
    CHECK(d->cells[0][2] == ENEMY_ELITE);                               /* already centred: stays */
    CHECK(d->cells[1][1] == ENEMY_ESCORT && d->cells[1][3] == ENEMY_ESCORT);   /* "WDW" centred under the 5 */
    CHECK(d->cells[2][0] == ENEMY_TELEPORTER && d->cells[2][1] == WAVE_EMPTY && d->cells[3][4] == ENEMY_KAMIKAZE);
    CHECK(enemy_max_hp(ENEMY_ELITE) == 10);
    /* A row that is already centred, gaps and all, stays where it was
     * written (Classic 17's diamond: "....GGGGGG...." keeps columns 4-9). */
    const WaveDef *diamond = wave_set_get(&g_classic, 17);
    CHECK(diamond->cells[1][3] == WAVE_EMPTY && diamond->cells[1][4] == ENEMY_GUNNER &&
          diamond->cells[1][9] == ENEMY_GUNNER && diamond->cells[1][10] == WAVE_EMPTY);
    CHECK(enemy_hit_size(ENEMY_ELITE).x > ENEMY_HIT_W);
    CHECK(enemy_score(ENEMY_KAMIKAZE, ENEMY_DIVING) == 2 * enemy_score(ENEMY_KAMIKAZE, ENEMY_IN_FORMATION));
    CHECK(enemy_score(ENEMY_ESCORT, ENEMY_DIVING) == 2 * enemy_score(ENEMY_ESCORT, ENEMY_IN_FORMATION));
    CHECK(enemy_dives(ENEMY_ESCORT) && enemy_dives(ENEMY_KAMIKAZE) && !enemy_dives(ENEMY_ELITE));

    static Formation f;   /* static: about 15 KB */
    Rng rng;
    rng_seed(&rng, 1, 1);

    /* Escorts: a Diver takes the two next to it along as wingmen. They
     * catch up with their places beside it, and fly on alone if it's shot. */
    formation_spawn(&f, d, 0.3f);
    kill_all_of(&f, ENEMY_KAMIKAZE);   /* so the Diver is the only one who can lead */
    f.drone_target_x = 960.0f;
    Enemy *lead = formation_launch_diver(&f, &rng, 960.0f);
    CHECK(lead != NULL && lead->type == ENEMY_DIVER);
    CHECK(formation_escort_count(&f, lead) == 2);
    CHECK(formation_diving_count(&f) == 1);   /* wingmen don't use up a dive */
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) formation_update(&f, GAME_TICK_DT, true);
    int beside = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f.enemies[i];
        if (!e->alive || e->type != ENEMY_ESCORT || e->state != ENEMY_DIVING) continue;
        CHECK(e->bombs == 1);   /* still holding its shot (only the World fires it) */
        if (vec2_length(vec2_sub(e->pos, vec2_add(lead->pos, e->offset))) < 20.0f) beside++;
    }
    CHECK(beside == 2);
    formation_kill(&f, lead);
    formation_update(&f, GAME_TICK_DT, true);
    int alone = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f.enemies[i];
        if (e->alive && e->type == ENEMY_ESCORT && e->state == ENEMY_DIVING && e->leader == 0) alone++;
    }
    CHECK(alone == 2);
    bool home = false;
    for (int t = 0; t < GAME_TICK_RATE * 15 && !home; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        home = formation_diving_count(&f) == 0;
    }
    CHECK(home);   /* both came back round to their slots */

    /* Kamikazes: one shakes in its slot first, then flies in a straight
     * line at where the ship was, faster and faster. No wingmen. */
    formation_spawn(&f, d, 0.3f);
    kill_all_of(&f, ENEMY_DIVER);
    f.drone_target_x = 300.0f;
    Enemy *k = formation_launch_diver(&f, &rng, 300.0f);
    CHECK(k != NULL && k->type == ENEMY_KAMIKAZE && k->timer > 0.0f);
    CHECK(formation_escort_count(&f, k) == 0);
    float start_x = k->pos.x;
    bool  stayed = true;
    int   guard = 0;
    while (k->timer > 0.0f && guard++ < GAME_TICK_RATE * 2) {
        formation_update(&f, GAME_TICK_DT, true);
        if (k->timer <= 0.0f) break;   /* it just went */
        Vec2 slot = vec2_add(f.origin, k->local);   /* a grid row: its slot moves with the march */
        if (vec2_length(vec2_sub(k->pos, slot)) > 6.0f) stayed = false;   /* only the little shake */
    }
    CHECK(stayed);
    CHECK(guard > GAME_TICK_RATE / 2);   /* the warning lasts long enough to see */
    Vec2  dir0 = k->vel;
    float speed0 = vec2_length(dir0);
    bool  straight = true;
    for (int t = 0; t < 20; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        float cross = dir0.x * k->vel.y - dir0.y * k->vel.x;   /* 0 when the two point the same way */
        if (SDL_fabsf(cross) > 0.01f * speed0 * vec2_length(k->vel)) straight = false;
    }
    CHECK(straight);
    CHECK(vec2_length(k->vel) > speed0);
    CHECK((300.0f - start_x) * k->vel.x >= 0.0f && k->vel.y > 0.0f);   /* towards the target, downwards */

    /* Teleporters: they jump into EMPTY slots inside the formation, never
     * onto someone, never during the entrance; nobody is lost or added. */
    formation_spawn(&f, d, 0.3f);
    int count = f.alive_count, jumps = 0;
    bool inside = true, counted = true;
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        jumps += f.jumps;
        if (f.alive_count != count) counted = false;
        int teleporters = 0;
        for (int i = 0; i < FORMATION_MAX; i++) {
            const Enemy *e = &f.enemies[i];
            if (!e->alive || e->type != ENEMY_TELEPORTER) continue;
            teleporters++;
            if (i / FORMATION_COLS > 3 || i % FORMATION_COLS > 4) inside = false;
            /* Its slot's position matches where its index says it is. */
            float want_x = (float)(i % FORMATION_COLS) * f.cell_w;
            if (SDL_fabsf(e->local.x - want_x) > 0.01f) inside = false;
        }
        if (teleporters != 3) counted = false;
    }
    CHECK(jumps >= 6);
    CHECK(inside && counted);
    formation_spawn(&f, d, 0.3f);
    formation_begin_entry(&f, ENTRY_SIDES);
    bool still = true;
    for (int t = 0; t < GAME_TICK_RATE * 6 && f.entering > 0; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        if (f.jumps > 0) still = false;
    }
    CHECK(still);

    /* In a game. The ship can't be hurt and the walls are gone, so the
     * Kamikaze must reach the ground; normal fire and dives are held off. */
    static World w;
    Input idle = { 0 };
    start_game_cheats(&w, 4242, DIFFICULTY_NORMAL, true);
    while (w.phase != PHASE_PLAYING) world_update(&w, &idle, GAME_TICK_DT);
    formation_spawn(&w.formation, d, 0.3f);
    barriers_erase_box(&w.barriers, vec2(960.0f, 540.0f), vec2(4000.0f, 4000.0f));
    w.enemy_fire_timer = 1e9f;
    w.dive_timer       = 1e9f;
    w.player.invuln_timer = 1e9f;

    /* The Elite fires 3-shot bursts by itself. */
    int bursts = 0, shots_max = 0;
    for (int t = 0; t < GAME_TICK_RATE * 8; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_ENEMY_FIRED && w.events.items[i].value == ENEMY_ELITE) bursts++;
        }
        shots_max = SDL_max(shots_max, bullet_pool_count(&w.enemy_bullets));
    }
    CHECK(bursts >= 2);
    CHECK(shots_max >= 3);

    /* An Elite always drops a capsule, even from a kill that normally
     * can't drop (the smart bomb's). */
    Enemy *elite = first_alive(&w.formation, ENEMY_ELITE);
    CHECK(elite != NULL);
    if (elite != NULL) {
        int hits = 0;
        Vec2 at = formation_enemy_pos(&w.formation, elite);
        while (!formation_hit(&w.formation, elite)) hits++;
        CHECK(hits == 9);
        int before = pickups_count(&w.pickups);
        world_enemy_destroyed(&w, elite, at, ENEMY_IN_FORMATION, false);
        CHECK(pickups_count(&w.pickups) == before + 1);
    }

    /* The Kamikaze: shakes, goes, blasts the ground and is gone (no points). */
    kill_all_of(&w.formation, ENEMY_DIVER);
    Enemy *kk = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);
    CHECK(kk != NULL && kk->type == ENEMY_KAMIKAZE);
    int  alive_before = w.formation.alive_count, score_before = w.score;
    bool blast = false;
    for (int t = 0; t < GAME_TICK_RATE * 5 && kk != NULL && kk->alive; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BLAST && w.events.items[i].value == 3) blast = true;
        }
    }
    CHECK(blast);
    CHECK(kk != NULL && !kk->alive && w.formation.alive_count == alive_before - 1);
    CHECK(w.score == score_before);

    /* Escorts fire their shot on the way down. */
    kill_all_of(&w.formation, ENEMY_KAMIKAZE);
    Enemy *esc = first_alive(&w.formation, ENEMY_ESCORT);
    CHECK(esc != NULL);
    Enemy *led = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);   /* no Divers or Kamikazes left: an Escort leads */
    CHECK(led != NULL && led->type == ENEMY_ESCORT);
    bool escort_fired = false;
    for (int t = 0; t < GAME_TICK_RATE * 4 && !escort_fired; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_ENEMY_FIRED && w.events.items[i].value == ENEMY_ESCORT) escort_fired = true;
        }
    }
    CHECK(escort_fired);
    CHECK(w.events.dropped == 0);
}

static void test_living_formations(void)
{
    static WaveSet set;   /* static: ~40 KB, too big for the stack */
    CHECK(wave_set_parse(&set,
        "[wave 1]\n"
        "row = RRRRRR <\n"
        "row = RRRRRR >>\n"
        "row = HHHHHHHHHHHH ~\n"
        "row = SSSSSSSSSSSSSS\n"
        "[wave 2]\n"
        "row = RRRR <\n"
        "row = RRRR >\n"
        "[wave 3]\n"
        "row = RRRR\n"
        "row = RRRR ~\n"));
    const WaveDef *d = wave_set_get(&set, 1);
    CHECK(d->row_move[0] == ROW_SLIDE && d->row_speed[0] == -1.0f);
    CHECK(d->row_move[1] == ROW_SLIDE && d->row_speed[1] == 1.5f);
    CHECK(d->row_move[2] == ROW_WEAVE && d->row_move[3] == ROW_GRID);
    CHECK(d->cells[3][13] == ENEMY_SHARD);   /* 14 columns */
    CHECK(wave_enemy_count(d) == 6 + 6 + 12 + 14);

    Formation f;
    formation_spawn(&f, d, 0.0f);
    const Enemy *top = &f.enemies[0], *second = &f.enemies[FORMATION_COLS];
    const Enemy *weaver = &f.enemies[2 * FORMATION_COLS + 3];
    float top_x = formation_enemy_pos(&f, top).x, second_x = formation_enemy_pos(&f, second).x;
    float weave_lo = 1e9f, weave_hi = -1e9f, line_y = 0.0f;
    bool  top_turned = false, on_screen = true;
    float last_top = top_x;
    for (int t = 0; t < GAME_TICK_RATE * 30; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        Vec2 p = formation_enemy_pos(&f, top);
        if (t == 0) {   /* first step: the two rows go opposite ways */
            CHECK(p.x < top_x);
            CHECK(formation_enemy_pos(&f, second).x > second_x);
        }
        if (p.x > last_top) top_turned = true;   /* it bounced off the left edge */
        last_top = p.x;
        for (int i = 0; i < FORMATION_MAX; i++) {
            const Enemy *e = &f.enemies[i];
            if (!e->alive) continue;
            float x = formation_enemy_pos(&f, e).x;
            if (x < 0.0f || x > (float)GAME_WIDTH) on_screen = false;
        }
        Vec2 wp = formation_enemy_pos(&f, weaver);
        line_y = f.origin.y + weaver->local.y;
        weave_lo = SDL_min(weave_lo, wp.y - line_y);
        weave_hi = SDL_max(weave_hi, wp.y - line_y);
    }
    CHECK(top_turned && on_screen);
    CHECK(weave_hi > 5.0f && weave_lo < -5.0f);           /* it really ripples... */
    CHECK(weave_hi <= 80.0f * WORLD_SCALE * 0.4f + 0.01f);  /* ...within its amplitude */
    /* Drawn positions in between ticks come from last tick's slot. */
    Vec2 now = formation_enemy_pos(&f, top), before = formation_enemy_prev_pos(&f, top);
    CHECK(SDL_fabsf(now.x - before.x) < 10.0f && now.x != before.x);

    /* Only sliding rows: the wave still descends (the invisible grid marches). */
    formation_spawn(&f, wave_set_get(&set, 2), 0.0f);
    float y0 = f.origin.y;
    for (int t = 0; t < GAME_TICK_RATE * 30; t++) formation_update(&f, GAME_TICK_DT, true);
    CHECK(f.origin.y > y0 + 1.0f);

    /* A weaving BOTTOM row: "how low are the invaders" follows its dips
     * (the landing rule and the music read it). */
    formation_spawn(&f, wave_set_get(&set, 3), 0.0f);
    bool dipped = false;
    for (int t = 0; t < GAME_TICK_RATE * 3; t++) {
        formation_update(&f, GAME_TICK_DT, false);   /* standing still: only the weave moves */
        float bottom = formation_enemy_pos(&f, &f.enemies[FORMATION_COLS]).y + ENEMY_HIT_H * 0.5f;
        CHECK(formation_lowest_y(&f) >= bottom - 0.01f);
        if (bottom > f.origin.y + f.enemies[FORMATION_COLS].local.y + ENEMY_HIT_H * 0.5f + 5.0f) dipped = true;
    }
    CHECK(dipped);
}

/* Balance check (M11): the demo bot plays every Classic formation wave on
 * Normal (infinite lives, so it sees every wave) and we count, per wave,
 * how long it took, how often it was hit and what dropped. A yardstick for
 * "challenging but not impossible": the bot is decent, not great. */
#define CAMPAIGN_RUNS 5   /* games per wave (M11 stage 4: 5, up from 3, to steady the average) */

static void test_campaign_balance(void)
{
    /* The bot is random, and one game can be lucky or unlucky: each wave is
     * played CAMPAIGN_RUNS times with different bot seeds, and the rules look at
     * the average (stage 3 found a single seed hid a wave that could not
     * be cleared). */
    int total_hits = 0, total_bombs = 0, total_drops = 0, slowest = 0, worst = 0, waves = 0;
    printf("  campaign (bot, Classic Normal, %d runs a wave): wave enemies seconds hits drops bombs\n", CAMPAIGN_RUNS);
    for (int wave = 1; wave <= 23; wave++) {
        const WaveDef *def = wave_set_get(&g_classic, wave);
        if (def == NULL || def->kind != WAVE_FORMATION) continue;
        int hits = 0, drops = 0, bombs = 0, secs = 0;
        for (int run = 0; run < CAMPAIGN_RUNS; run++) {
            World w;
            GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 4242,
                                .classic = &g_classic, .infinite_lives = true };
            world_start(&w, &setup);
            while (w.wave < wave) world_cheat_skip_wave(&w);
            DemoBot bot;
            demo_bot_init(&bot, (Uint64)wave * 31u + (Uint64)run * 1000u);
            Input in;
            memset(&in, 0, sizeof in);
            int run_hits = 0, ticks = 0;
            bool cleared = false;
            for (; ticks < GAME_TICK_RATE * 240 && !cleared; ticks++) {
                demo_bot_update(&bot, &w, &in);
                world_update(&w, &in, GAME_TICK_DT);
                for (int i = 0; i < w.events.count; i++) {
                    const GameEvent *e = &w.events.items[i];
                    run_hits += e->type == EVT_PLAYER_HIT;
                    drops    += e->type == EVT_PICKUP_DROPPED;
                    bombs    += e->type == EVT_PICKUP_DROPPED && e->value == PICKUP_BOMB;
                    cleared   = cleared || e->type == EVT_WAVE_CLEARED;
                }
            }
            CHECK(cleared);   /* the bot gets through every wave (with infinite lives), every time */
            if (!cleared) printf("    wave %d run %d NOT CLEARED\n", wave, run);
            hits += run_hits;
            secs += ticks / GAME_TICK_RATE;
            worst = SDL_max(worst, run_hits);
        }
        printf("    %2d  %3d  %4d  %4.1f  %4.1f  %3.1f\n", wave, wave_enemy_count(def), secs / CAMPAIGN_RUNS,
               (double)hits / CAMPAIGN_RUNS, (double)drops / CAMPAIGN_RUNS, (double)bombs / CAMPAIGN_RUNS);
        total_hits += hits;  total_drops += drops;  total_bombs += bombs;  waves++;
        slowest = SDL_max(slowest, secs / CAMPAIGN_RUNS);
    }
    printf("  campaign: %d waves, average %.1f hits (worst single wave %d), slowest %d s, %.1f drops, %.1f smart bombs\n",
           waves, (double)total_hits / CAMPAIGN_RUNS, worst, slowest, (double)total_drops / CAMPAIGN_RUNS, (double)total_bombs / CAMPAIGN_RUNS);
    /* Guard rails, from the M11 stage 3 tuning (about 27 hits a campaign,
     * worst single wave 7, about 17 bombs): a change that makes the
     * campaign much harder, or starves the smart bombs, shows up here. */
    CHECK(total_hits <= 35 * CAMPAIGN_RUNS && worst <= 10);
    CHECK(total_bombs >= 8 * CAMPAIGN_RUNS);
}

/* Attract mode (M10 stage 5): the demo bot plays a real game, nothing it
 * does counts, and it plays well enough to be worth watching. */
static void test_demo_bot(void)
{
    static const Uint64 SEEDS[] = { 2027, 41, 777, 1984, 31337 };
    int total_waves = 0, total_score = 0, deaths = 0, total_shots = 0, total_kills = 0, total_wall = 0, total_miss = 0;
    for (int s = 0; s < 5; s++) {
        World w;
        GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = SEEDS[s],
                            .classic = &g_classic, .demo = true };
        world_start(&w, &setup);
        CHECK(w.demo && !world_hiscore_counts(&w));
        for (int i = 0; i < w.events.count; i++) CHECK(w.events.items[i].cheated);   /* "game started" too */

        DemoBot bot;
        demo_bot_init(&bot, SEEDS[s] * 3 + 1);
        Input in;
        memset(&in, 0, sizeof in);
        int lives_lost = 0, waves = 0, shots = 0, kills = 0, own_wall = 0, misses = 0;
        for (int t = 0; t < GAME_TICK_RATE * 60 && w.phase != PHASE_GAME_OVER; t++) {   /* one demo: 60 s */
            int lives = w.lives, missed = w.wave_shots_missed;
            demo_bot_update(&bot, &w, &in);
            world_update(&w, &in, GAME_TICK_DT);
            if (w.wave_shots_missed > missed) misses += w.wave_shots_missed - missed;   /* shots that flew off the top */
            if (w.lives < lives) lives_lost++;
            for (int i = 0; i < w.events.count; i++) {
                CHECK(w.events.items[i].cheated);   /* achievements and stats ignore every one */
                const GameEvent *e = &w.events.items[i];
                if (e->type == EVT_WAVE_CLEARED) waves++;
                if (e->type == EVT_SHOT_FIRED) shots++;
                if (e->type == EVT_ENEMY_KILLED) kills++;
                /* Its own shot hit its own wall. (Drones fire by themselves, wherever
                 * they are: only count while there are none.) */
                if (e->type == EVT_BARRIER_HIT && e->value == 0 && w.player.drone_time <= 0.0f) own_wall++;
            }
        }
        CHECK(w.hi_score == 0);   /* never raised, however well it did */
        printf("  demo seed %llu: %d waves, %d points, %d lives lost, %d shots, %d missed, %d into its walls\n",
               (unsigned long long)SEEDS[s], waves, w.score, lives_lost, shots, misses, own_wall);
        total_miss += misses;
        total_shots += shots;
        total_kills += kills;
        total_wall  += own_wall;
        total_waves += waves;
        total_score += w.score;
        deaths += lives_lost;
    }
    /* Watchable: on average it clears a wave per demo and doesn't die every few seconds. */
    CHECK(total_waves >= 5);
    CHECK(deaths <= 10);
    (void)total_score;
    /* It aims: few shots fly off the top unhit (it leads moving targets),
     * and it never fires into its own walls. */
    CHECK(total_shots > 0 && total_miss * 100 <= total_shots * 15);
    CHECK(total_wall == 0);
    printf("  demo: %d shots, %d%% missed, %d into its own walls, %d kills\n", total_shots,
           total_shots ? total_miss * 100 / total_shots : 0, total_wall, total_kills);

    /* Random, not scripted: the same game with two different bot seeds
     * plays out differently within a few seconds. */
    {
        World a, b;
        GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 2027,
                            .classic = &g_classic, .demo = true };
        world_start(&a, &setup);
        world_start(&b, &setup);
        DemoBot ba, bb;
        demo_bot_init(&ba, 1);
        demo_bot_init(&bb, 2);
        Input ia, ib;
        memset(&ia, 0, sizeof ia);
        memset(&ib, 0, sizeof ib);
        bool differ = false;
        for (int t = 0; t < GAME_TICK_RATE * 8; t++) {
            demo_bot_update(&ba, &a, &ia);
            demo_bot_update(&bb, &b, &ib);
            world_update(&a, &ia, GAME_TICK_DT);
            world_update(&b, &ib, GAME_TICK_DT);
            if (a.player.pos.x != b.player.pos.x) differ = true;
        }
        CHECK(differ);
    }

    /* Its own walls: a lane through a wall is blocked, a lane beside them isn't. */
    {
        World v;
        start_game(&v, 5, DIFFICULTY_NORMAL);
        const BarrierSegment *seg = &v.barriers.segments[0][2 * BARRIER_MAX_COLS + 7];   /* row 2 (solid), middle */
        CHECK(demo_bot_lane_blocked(&v, seg->pos.x));
        CHECK(!demo_bot_lane_blocked(&v, 10.0f));
        CHECK(demo_bot_shot_value(&v, seg->pos.x) == 0.0f);
    }

    /* Its danger sense: a shot falling straight at the ship is dangerous
     * where the ship is, and not far away. */
    World w;
    start_game(&w, 3, DIFFICULTY_NORMAL);
    Vec2 above = vec2(w.player.pos.x, w.player.pos.y - 300.0f);
    bullet_spawn(&w.enemy_bullets, above, vec2(0.0f, 600.0f));
    CHECK(demo_bot_danger(&w, w.player.pos.x) > 0.0f);
    CHECK(demo_bot_danger(&w, w.player.pos.x + 400.0f) == 0.0f);
}

static void test_juice(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 99, DIFFICULTY_NORMAL);
    /* world_start reports the new game and wave 1. */
    CHECK(w.events.count == 2);
    CHECK(w.events.items[0].type == EVT_GAME_STARTED);
    CHECK(w.events.items[1].type == EVT_WAVE_STARTED && w.events.items[1].wave == 1);

    /* Hit-stop freezes the game: the tick counter must not move. */
    w.hitstop_ticks = 5;
    Uint64 tick_before = w.tick;
    for (int i = 0; i < 5; i++) {
        fake_input(&in, false, 1.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.tick == tick_before);
    CHECK(w.hitstop_ticks == 0);
    fake_input(&in, false, 1.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.tick == tick_before + 1);   /* and runs again afterwards */

    /* Trauma always fades back to zero. */
    w.trauma = 1.0f;
    for (int i = 0; i < GAME_TICK_RATE; i++) {
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.trauma == 0.0f);
}

/* Difficulty profiles: harder levels are harder in every respect, and a
 * session on each level runs without breaking any invariant. */
static void test_difficulty(void)
{
    for (int d = 1; d < DIFFICULTY_COUNT; d++) {
        const DifficultyProfile *easier = difficulty_profile((Difficulty)(d - 1));
        const DifficultyProfile *harder = difficulty_profile((Difficulty)d);
        CHECK(harder->enemy_speed        > easier->enemy_speed);
        CHECK(harder->enemy_fire_rate    > easier->enemy_fire_rate);
        CHECK(harder->enemy_bullet_speed > easier->enemy_bullet_speed);
        CHECK(harder->lives             <= easier->lives);
        CHECK(harder->score_multiplier   > easier->score_multiplier);
    }
    /* Out-of-range values fall back to Normal instead of reading past the table. */
    CHECK(difficulty_profile((Difficulty)99) == difficulty_profile(DIFFICULTY_NORMAL));

    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        const DifficultyProfile *p = difficulty_profile((Difficulty)d);
        World w;
        Input in;
        memset(&in, 0, sizeof in);
        start_game(&w, 4242, (Difficulty)d);
        CHECK(w.lives == p->lives);
        CHECK(w.difficulty == (Difficulty)d);
        for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 120; t++) {   /* 2 minutes */
            bot_input(&in, t);
            world_update(&w, &in, GAME_TICK_DT);
            CHECK(w.lives >= 0 && w.lives <= p->lives);
            CHECK(w.hi_score >= w.score);
        }
        printf("  %-6s: wave %d, score %d\n", p->name, w.wave, w.score);
    }
}

/* Skips the wave intro so the formation is live. */
static void skip_intro(World *w, Input *in)
{
    while (w->phase == PHASE_WAVE_INTRO) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* Finds the first living enemy of 'type' in the grid, or NULL. */
static Enemy *find_enemy(World *w, EnemyType type)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        Enemy *e = &w->formation.enemies[i];
        if (e->alive && e->type == type) return e;
    }
    return NULL;
}

/* Fires one player shot straight up from right under enemy 'e'. */
static void shoot_at(World *w, const Enemy *e)
{
    Vec2 p = formation_enemy_pos(&w->formation, e);
    bullet_spawn(&w->player_bullets, vec2(p.x, p.y + 40.0f), vec2(0.0f, -1500.0f));
}

/* Runs ticks with no input until 'done' or 'max' ticks passed. */
static void run_ticks(World *w, Input *in, int max)
{
    for (int t = 0; t < max; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

static void test_new_enemies(void)
{
    static World w;   /* static: the World is big */
    Input in;
    memset(&in, 0, sizeof in);

    /* The Classic waves introduce one new type each. */
    CHECK(wave_set_get(&g_classic, 2)->cells[1][0] == ENEMY_DIVER);
    const WaveDef *far = wave_set_get(&g_classic, 100);   /* far past the list: still a real wave */
    CHECK(far != NULL && (far->kind == WAVE_BOSS || wave_enemy_count(far) > 0));

    /* Shielded: survives two hits (reported as damage), dies on the third. */
    start_game(&w, 5, DIFFICULTY_NORMAL);
    spawn_classic(&w, 3);   /* wave 3's layout: a Shielded row on top */
    skip_intro(&w, &in);
    w.dive_timer = 1000.0f;             /* keep the Divers home for this test */
    w.enemy_fire_timer = 1000.0f;
    Enemy *s = find_enemy(&w, ENEMY_SHIELDED);
    CHECK(s != NULL && s->hp == 3);
    if (s != NULL) {
        int alive = w.formation.alive_count;
        for (int hit = 1; hit <= 3; hit++) {
            shoot_at(&w, s);
            bool damaged = false, killed = false;
            for (int t = 0; t < 10 && !damaged && !killed; t++) {
                fake_input(&in, false, 0.0f);
                world_update(&w, &in, GAME_TICK_DT);
                for (int i = 0; i < w.events.count; i++) {
                    if (w.events.items[i].type == EVT_ENEMY_DAMAGED) damaged = true;
                    if (w.events.items[i].type == EVT_ENEMY_KILLED)  killed = true;
                }
            }
            CHECK(hit < 3 ? (damaged && s->alive) : (killed && !s->alive));
        }
        CHECK(w.formation.alive_count == alive - 1);
    }

    /* Splitter: dies into two Splitlings, which fall and fizzle at the ground. */
    start_game(&w, 6, DIFFICULTY_NORMAL);
    spawn_classic(&w, 5);     /* wave 5: Splitters (wave 4 is the first boss) */
    w.formation.base_speed = 0.0f;       /* hold still so the test is simple */
    skip_intro(&w, &in);
    w.dive_timer = 1000.0f;
    w.enemy_fire_timer = 1000.0f;
    w.player.invuln_timer = 1000.0f;     /* don't let a Splitling hit the player */
    Enemy *sp = find_enemy(&w, ENEMY_SPLITTER);
    CHECK(sp != NULL);
    if (sp != NULL) {
        int alive = w.formation.alive_count;
        shoot_at(&w, sp);
        int spawned = 0;
        for (int t = 0; t < 10 && spawned == 0; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            for (int i = 0; i < w.events.count; i++) {
                if (w.events.items[i].type == EVT_ENEMY_SPAWNED) spawned++;
            }
        }
        CHECK(spawned == 2);
        CHECK(w.formation.alive_count == alive + 1);   /* -1 Splitter, +2 Splitlings */
        run_ticks(&w, &in, GAME_TICK_RATE * 6);        /* they drift to the ground */
        CHECK(w.formation.alive_count == alive - 1);
    }

    /* Diver: leaves the formation, and comes back to its slot. */
    start_game(&w, 7, DIFFICULTY_NORMAL);
    spawn_classic(&w, 2);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.player.invuln_timer = 1000.0f;     /* the dive mustn't end in a collision */
    /* ...nor in a barrier (a Diver crashing into a wall is tested in
     * test_barriers). All-zero Barriers = no walls at all. */
    memset(&w.barriers, 0, sizeof w.barriers);
    Enemy *d = formation_launch_diver(&w.formation, &w.rng, 960.0f);
    CHECK(d != NULL && d->state == ENEMY_DIVING);
    w.dive_timer = 1000.0f;
    if (d != NULL) {
        CHECK(formation_diving_count(&w.formation) == 1);
        bool went_low = false;
        for (int t = 0; t < GAME_TICK_RATE * 10 && d->state != ENEMY_IN_FORMATION; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            if (d->pos.y > 900.0f) went_low = true;
        }
        CHECK(went_low);
        CHECK(d->alive && d->state == ENEMY_IN_FORMATION);   /* back home */
    }

    /* Gunner: fires spread / aimed shots (some with sideways speed). */
    start_game(&w, 8, DIFFICULTY_NORMAL);
    spawn_classic(&w, 7);     /* wave 7: Gunners in the top row */
    for (int i = FORMATION_COLS; i < FORMATION_MAX; i++) {
        formation_kill(&w.formation, &w.formation.enemies[i]);   /* only the Gunners left */
    }
    skip_intro(&w, &in);
    w.dive_timer = 1000.0f;
    w.player.invuln_timer = 1000.0f;
    bool angled = false;
    for (int t = 0; t < GAME_TICK_RATE * 10 && !angled; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *b = &w.enemy_bullets.items[i];
            if (b->alive && b->vel.x != 0.0f) angled = true;
        }
    }
    CHECK(angled);
}

/* The bot rarely gets past wave 2, so start sessions directly on later
 * layouts (every enemy type) and check the invariants and that every change
 * in the enemy count was reported by an event. */
static int g_bombs_dropped, g_blasts;   /* counted by test_late_waves */

static void test_late_waves(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    for (int wave = 2; wave <= 9; wave++) {
        start_game(&w, (Uint64)wave * 31, DIFFICULTY_HARD);
        w.wave = wave;
        spawn_classic(&w, wave);
        int divers_seen = 0;
        for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 60; t++) {
            int alive_before = w.formation.alive_count;
            bot_input(&in, t);
            world_update(&w, &in, GAME_TICK_DT);
            int delta = 0;
            bool restarted = false;
            for (int i = 0; i < w.events.count; i++) {
                EventType ty = w.events.items[i].type;
                if (ty == EVT_ENEMY_SPAWNED) delta++;
                if (ty == EVT_ENEMY_KILLED || ty == EVT_ENEMY_ESCAPED) delta--;
                if (ty == EVT_WAVE_STARTED) restarted = true;
                if (ty == EVT_ENEMY_DIVE) divers_seen++;
                if (ty == EVT_BOMB_DROPPED) g_bombs_dropped++;
                if (ty == EVT_BLAST) g_blasts++;
            }
            if (!restarted) CHECK(w.formation.alive_count - alive_before == delta);
            CHECK(w.formation.alive_count >= 0 && w.formation.alive_count <= FORMATION_CAPACITY);
            CHECK(w.events.dropped == 0);
            CHECK(w.lives >= 0);
        }
        if (wave <= 7) CHECK(divers_seen > 0);   /* every layout up to 7 has Divers */
    }
    /* Over 8 minutes of Hard, Divers must have bombed and things exploded. */
    CHECK(g_bombs_dropped > 0);
    CHECK(g_blasts > 0);
    printf("  late waves: %d bombs dropped, %d ground blasts\n", g_bombs_dropped, g_blasts);
}

/* Bombs and blasts: a blast catches a ship inside its ring (and not one far
 * away), bombs blow up on the ground, a shot bomb bursts harmlessly, a
 * landing Splitling explodes, and the sizes follow the difficulty. */
static bool saw_event(const World *w, EventType type, int value)
{
    for (int i = 0; i < w->events.count; i++) {
        if (w->events.items[i].type == type && w->events.items[i].value == value) return true;
    }
    return false;
}

static void test_hazards(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    const Color white = { 1.0f, 1.0f, 1.0f, 1.0f };

    /* A blast just beside the ship kills it, reported as cause 2. */
    start_game(&w, 5, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.player.invuln_timer = 0.0f;
    int lives = w.lives;
    hazards_add_blast(&w.hazards, vec2(w.player.pos.x + 40.0f, w.player.pos.y + 30.0f), 85.0f, white);
    bool hit = false;
    for (int t = 0; t < 30 && !hit; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        hit = saw_event(&w, EVT_PLAYER_HIT, 2);
    }
    CHECK(hit);
    CHECK(w.lives == lives - 1);

    /* A blast far away never reaches the ship. */
    start_game(&w, 5, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    hazards_add_blast(&w.hazards, vec2(w.player.pos.x + 400.0f, w.player.pos.y + 30.0f), 85.0f, white);
    for (int t = 0; t < 60; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        CHECK(!saw_event(&w, EVT_PLAYER_HIT, 2));
    }
    CHECK(hazards_blast_count(&w.hazards) == 0);   /* it faded away */

    /* A bomb far from the ship lands and goes off (value 1), harmlessly. */
    start_game(&w, 6, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    /* 576 = the gap between the first two barriers (at 384 and 768), and
     * far from the ship, which starts in the middle (960). */
    const float far_x = 576.0f;
    hazards_drop_bomb(&w.hazards, vec2(far_x, 600.0f), vec2(0.0f, 100.0f), 520.0f);
    bool blast = false;
    for (int t = 0; t < 3 * GAME_TICK_RATE && !blast; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        blast = saw_event(&w, EVT_BLAST, 1);
        CHECK(!saw_event(&w, EVT_PLAYER_HIT, 2));
    }
    CHECK(blast);
    CHECK(hazards_bomb_count(&w.hazards) == 0);

    /* A bomb hanging above the ship is shot down: EVT_BOMB_SHOT, no blast.
     * The invaders hold fire, so no enemy shot can cause a real SHOT_CLASH. */
    start_game(&w, 7, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    bullet_pool_clear(&w.enemy_bullets);
    hazards_drop_bomb(&w.hazards, vec2(w.player.pos.x, 700.0f), vec2(0.0f, 0.0f), 1.0f);
    bool clash = false, bomb_blast = false;
    for (int t = 0; t < GAME_TICK_RATE && !clash; t++) {
        fake_input(&in, t == 0, 0.0f);   /* one press on the first tick */
        world_update(&w, &in, GAME_TICK_DT);
        clash = saw_event(&w, EVT_BOMB_SHOT, 0);
        CHECK(!saw_event(&w, EVT_SHOT_CLASH, 0));   /* a bomb is not an enemy SHOT (Bullet Ballet) */
        bomb_blast = bomb_blast || saw_event(&w, EVT_BLAST, 1);
    }
    CHECK(clash);
    CHECK(!bomb_blast);
    CHECK(hazards_bomb_count(&w.hazards) == 0);

    /* A Splitling that reaches the ground explodes (EVT_BLAST value 0) in the
     * same tick as it escapes. */
    start_game(&w, 8, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    Enemy *parts[2];
    CHECK(formation_split(&w.formation, vec2(far_x, w.player.pos.y - 150.0f), parts) == 2);
    bool landed = false;
    for (int t = 0; t < 3 * GAME_TICK_RATE && !landed; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (saw_event(&w, EVT_ENEMY_ESCAPED, ENEMY_SPLITLING)) {
            landed = true;
            CHECK(saw_event(&w, EVT_BLAST, 0));
            CHECK(hazards_blast_count(&w.hazards) >= 1);
        }
    }
    CHECK(landed);

    /* Blast pool full: a landing Splitling makes no blast at all, so no
     * blast event (no sound, no flash) either. It still leaves play. */
    start_game(&w, 9, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    for (int i = 0; i < BLAST_MAX; i++) {
        CHECK(hazards_add_blast(&w.hazards, vec2(60.0f, w.player.pos.y + 60.0f), 5.0f, white) != NULL);
    }
    CHECK(hazards_add_blast(&w.hazards, vec2(60.0f, 0.0f), 5.0f, white) == NULL);
    CHECK(formation_split(&w.formation, vec2(576.0f, w.player.pos.y + 45.0f), parts) == 2);
    bool escaped = false, phantom = false;
    for (int t = 0; t < 10; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        escaped = escaped || saw_event(&w, EVT_ENEMY_ESCAPED, ENEMY_SPLITLING);
        phantom = phantom || saw_event(&w, EVT_BLAST, 0);
    }
    CHECK(escaped);
    CHECK(!phantom);

    /* Invasion game over: a bomb in the air must not hang frozen behind
     * the GAME OVER banner. */
    start_game(&w, 10, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    hazards_drop_bomb(&w.hazards, vec2(576.0f, 300.0f), vec2(0.0f, 50.0f), 100.0f);
    hazards_add_blast(&w.hazards, vec2(1500.0f, 1030.0f), 50.0f, white);
    /* Bullets in flight too: they must not freeze behind the banner either. */
    bullet_spawn(&w.enemy_bullets, vec2(1500.0f, 400.0f), vec2(0.0f, 300.0f));
    bullet_spawn(&w.player_bullets, vec2(200.0f, 600.0f), vec2(0.0f, -1500.0f));
    /* March them onto the player's row. Bounded: if the formation had no
     * enemies in the grid, formation_lowest_y would never get there. */
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) {
        w.formation.origin.y += 10.0f;
    }
    CHECK(formation_lowest_y(&w.formation) >= w.player.pos.y);
    w.formation.prev_origin = w.formation.origin;
    w.lives = 1;   /* a landing costs a life: on the last one it ends the game */
    for (int t = 0; t < 4 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_GAME_OVER);
    CHECK(bullet_pool_count(&w.enemy_bullets) == 0);
    CHECK(bullet_pool_count(&w.player_bullets) == 0);
    CHECK(hazards_bomb_count(&w.hazards) == 0);
    CHECK(hazards_blast_count(&w.hazards) == 0);

    /* Harder levels: bigger blasts, at least as many bombs per dive. */
    for (int d = 1; d < DIFFICULTY_COUNT; d++) {
        CHECK(difficulty_profile((Difficulty)d)->blast_radius > difficulty_profile((Difficulty)(d - 1))->blast_radius);
        CHECK(difficulty_profile((Difficulty)d)->diver_bombs >= difficulty_profile((Difficulty)(d - 1))->diver_bombs);
    }
}

/* Barriers: the right shape, shots from both sides chip segments, a
 * segment breaks after max_hp hits, a bomb blows a chunk out (no ground
 * blast), falling Splitlings erase what they touch, and a new wave rebuilds
 * the walls. */
static void test_barriers(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 11, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    const int fresh = 4 * (8 + 12 + 14 + 14 + 8 + 6);   /* the ARCH rows in barrier.c, x 4 walls (Grid tier) */
    CHECK(barriers_alive_count(&w.barriers) == fresh);
    CHECK(w.barriers.max_hp == difficulty_profile(DIFFICULTY_NORMAL)->barrier_hp);

    /* Stand under the first wall (x 384) and keep shooting: each shot hits
     * it, and after max_hp hits a segment breaks. The invaders hold their
     * fire and dives, so the player's shots are the only thing hitting it. */
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    bullet_pool_clear(&w.enemy_bullets);
    w.player.pos.x = 384.0f;
    w.player.prev_pos = w.player.pos;
    int hits = 0, broken = 0;
    for (int t = 0; t < 4 * GAME_TICK_RATE && broken == 0; t++) {
        fake_input(&in, (t % 15) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (saw_event(&w, EVT_BARRIER_HIT, 0)) hits++;
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BARRIER_BROKEN) broken += w.events.items[i].value;
        }
        if (w.phase != PHASE_PLAYING) break;   /* shot by an invader: stop here */
    }
    CHECK(broken == 1);
    CHECK(hits == w.barriers.max_hp);
    CHECK(barriers_alive_count(&w.barriers) == fresh - 1);

    /* An enemy shot from above hits the second wall (x 768). */
    start_game(&w, 12, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    bullet_pool_clear(&w.enemy_bullets);
    bullet_spawn(&w.enemy_bullets, vec2(768.0f, 700.0f), vec2(0.0f, 600.0f));
    bool enemy_hit = false;
    for (int t = 0; t < GAME_TICK_RATE && !enemy_hit; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        enemy_hit = saw_event(&w, EVT_BARRIER_HIT, 1);
    }
    CHECK(enemy_hit);

    /* A bomb onto the third wall (x 1152) blows out several segments, and
     * no ground blast follows. */
    hazards_drop_bomb(&w.hazards, vec2(1152.0f, 740.0f), vec2(0.0f, 200.0f), 520.0f);
    int before = barriers_alive_count(&w.barriers);
    bool chunk = false, blast = false;
    for (int t = 0; t < 2 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_BARRIER_BROKEN && e->value >= 2) chunk = true;
            if (e->type == EVT_BLAST && e->value == 1) blast = true;
        }
    }
    CHECK(chunk);
    CHECK(!blast);
    CHECK(barriers_alive_count(&w.barriers) <= before - 2);
    CHECK(hazards_bomb_count(&w.hazards) == 0);

    /* Splitlings falling onto the fourth wall (x 1536) crash: they take
     * segments out but are destroyed, for no points. */
    Enemy *parts[2];
    CHECK(formation_split(&w.formation, vec2(1536.0f, 770.0f), parts) == 2);
    before = barriers_alive_count(&w.barriers);
    int score = w.score, crashed = 0, escaped = 0, killed = 0;
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_ENEMY_CRASHED && e->value == ENEMY_SPLITLING) crashed++;
            if (e->type == EVT_ENEMY_ESCAPED && e->value == ENEMY_SPLITLING) escaped++;
            if (e->type == EVT_ENEMY_KILLED) killed++;
        }
    }
    CHECK(crashed == 2);
    CHECK(escaped == 2);    /* gone from play... */
    CHECK(killed == 0);     /* ...but NOT a kill (achievements never see one) */
    CHECK(!parts[0]->alive && !parts[1]->alive);
    CHECK(barriers_alive_count(&w.barriers) < before);
    CHECK(w.score == score);

    /* A diving Diver that flies into a wall crashes too, but isn't destroyed:
     * it goes back to its slot, so crashing can't thin out the wave. */
    spawn_classic(&w, 2);    /* wave 2's layout has Divers */
    Enemy *diver = formation_launch_diver(&w.formation, &w.rng, 384.0f);
    if (diver != NULL) {
        /* Put it just above the first wall (x 384), falling. */
        diver->pos = diver->prev_pos = vec2(384.0f, 740.0f);
        diver->vel = vec2(0.0f, 300.0f);
        diver->target_x = 384.0f;
        before = barriers_alive_count(&w.barriers);
        score = w.score;
        int alive = w.formation.alive_count;
        bool diver_crashed = false, diver_killed = false;
        for (int t = 0; t < GAME_TICK_RATE / 2 && !diver_crashed; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            diver_crashed = saw_event(&w, EVT_ENEMY_CRASHED, ENEMY_DIVER);
            diver_killed  = diver_killed || saw_event(&w, EVT_ENEMY_KILLED, ENEMY_DIVER);
        }
        CHECK(diver_crashed);
        CHECK(!diver_killed);
        CHECK(diver->alive && diver->state == ENEMY_RETURNING);
        CHECK(diver->pos.y < 0.0f);                    /* reappeared above the screen */
        CHECK(w.formation.alive_count == alive);       /* the wave lost nobody */
        /* ...and it really does get home. */
        for (int t = 0; t < 5 * GAME_TICK_RATE && diver->state != ENEMY_IN_FORMATION; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
        }
        CHECK(diver->alive && diver->state == ENEMY_IN_FORMATION);
        CHECK(barriers_alive_count(&w.barriers) < before);
        CHECK(w.score == score);
    }
    CHECK(diver != NULL);

    /* The next wave brings fresh walls. */
    world_cheat_skip_wave(&w);
    CHECK(barriers_alive_count(&w.barriers) == fresh);

    /* PROTECTION: an enemy shot falling straight at the ship is stopped by
     * the wall in between. The ship is unhurt and the shot is gone. */
    start_game(&w, 13, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    bullet_pool_clear(&w.enemy_bullets);
    w.player.pos.x = 768.0f;                  /* under the second wall */
    w.player.prev_pos = w.player.pos;
    w.player.invuln_timer = 0.0f;
    int lives = w.lives;
    bullet_spawn(&w.enemy_bullets, vec2(768.0f, 700.0f), vec2(0.0f, 600.0f));
    bool blocked = false, player_hit = false;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        blocked    = blocked    || saw_event(&w, EVT_BARRIER_HIT, 1);
        player_hit = player_hit || saw_event(&w, EVT_PLAYER_HIT, 0);
    }
    CHECK(blocked);
    CHECK(!player_hit);
    CHECK(w.lives == lives);
    CHECK(bullet_pool_count(&w.enemy_bullets) == 0);

    /* A player shot already ABOVE the walls still reaches the invaders: the
     * walls only stop what passes through them. Aim at an enemy over a wall. */
    Enemy *target = NULL;
    for (int i = 0; i < FORMATION_MAX && target == NULL; i++) {
        Enemy *e = &w.formation.enemies[i];
        if (e->alive && SDL_fabsf(formation_enemy_pos(&w.formation, e).x - 768.0f) < 80.0f) target = e;
    }
    CHECK(target != NULL);
    if (target != NULL) {
        before = barriers_alive_count(&w.barriers);
        shoot_at(&w, target);
        bool target_hit = false;
        for (int t = 0; t < 10 && !target_hit; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            target_hit = saw_event(&w, EVT_ENEMY_KILLED, (int)target->type) || saw_event(&w, EVT_ENEMY_DAMAGED, (int)target->type);
        }
        CHECK(target_hit);
        CHECK(barriers_alive_count(&w.barriers) == before);
    }

    /* A diving Diver that rams the ship crashes: one life lost, but the
     * Diver isn't killed and flies back to its slot. */
    start_game(&w, 14, DIFFICULTY_NORMAL);
    spawn_classic(&w, 2);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    w.player.invuln_timer = 0.0f;
    lives = w.lives;
    diver = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);
    CHECK(diver != NULL);
    if (diver != NULL) {
        /* x 960: the gap between the second and third walls. */
        w.player.pos.x = 960.0f;
        w.player.prev_pos = w.player.pos;
        diver->pos = diver->prev_pos = vec2(960.0f, w.player.pos.y - 80.0f);
        diver->vel = vec2(0.0f, 300.0f);
        diver->target_x = 960.0f;
        int alive = w.formation.alive_count;
        bool rammed = false, diver_killed = false;
        for (int t = 0; t < GAME_TICK_RATE / 2 && !rammed; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            rammed       = saw_event(&w, EVT_ENEMY_CRASHED, ENEMY_DIVER);
            diver_killed = diver_killed || saw_event(&w, EVT_ENEMY_KILLED, ENEMY_DIVER);
        }
        CHECK(rammed);
        CHECK(saw_event(&w, EVT_PLAYER_HIT, 0));
        CHECK(!diver_killed);
        CHECK(diver->alive && diver->state == ENEMY_RETURNING);
        CHECK(w.lives == lives - 1);
        CHECK(w.formation.alive_count == alive);
    }

    /* The marching formation wipes out the walls it reaches and carries on:
     * segments are lost, but no enemy is lost or crashes. */
    start_game(&w, 15, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    w.formation.base_speed = 0.0f;
    while (formation_lowest_y(&w.formation) < WORLD_BARRIER_Y) {   /* lower it onto the walls */
        w.formation.origin.y += 5.0f;
    }
    w.formation.prev_origin = w.formation.origin;
    before = barriers_alive_count(&w.barriers);
    int alive_before = w.formation.alive_count;
    bool any_crash = false;
    for (int t = 0; t < 5; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_ENEMY_CRASHED) any_crash = true;
        }
    }
    CHECK(barriers_alive_count(&w.barriers) < before);
    CHECK(w.formation.alive_count == alive_before);
    CHECK(!any_crash);

    /* A REAL wave clear (not the skip cheat) rebuilds damaged walls. */
    start_game(&w, 16, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    barriers_erase_circle(&w.barriers, vec2(384.0f, WORLD_BARRIER_Y), 60.0f);
    CHECK(barriers_alive_count(&w.barriers) < fresh);
    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        if (w.formation.enemies[i].alive) formation_kill(&w.formation, &w.formation.enemies[i]);
    }
    bool cleared = false;
    for (int t = 0; t < 5 && !cleared; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        cleared = saw_event(&w, EVT_WAVE_CLEARED, 0);
    }
    CHECK(cleared);
    CHECK(barriers_alive_count(&w.barriers) == fresh);

    /* Easier levels have tougher walls. */
    for (int d = 1; d < DIFFICULTY_COUNT; d++) {
        CHECK(difficulty_profile((Difficulty)d)->barrier_hp <= difficulty_profile((Difficulty)(d - 1))->barrier_hp);
    }
}

/* ---------------------------------------------------------------------------
 * The boss (Core Warden)
 * --------------------------------------------------------------------------- */

/* Starts a game and jumps to wave 4 (the first boss), past the intro. */
static void go_to_first_boss(World *w, Input *in, Difficulty d, Uint64 seed)
{
    start_game(w, seed, d);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(w);
    skip_intro(w, in);
}

/* Fires one player shot straight up from below 'target' and runs until it's
 * gone (hit something or flew off). */
static void shoot_up_at(World *w, Input *in, Vec2 target)
{
    Bullet *b = bullet_spawn(&w->player_bullets, vec2(target.x, target.y + 120.0f), vec2(0.0f, -1500.0f));
    for (int t = 0; t < 30 && b != NULL && b->alive; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* Finishes a boss off with one shot at its core and returns the
 * EVT_BOSS_DEFEATED event's "flawless" flag: 1 or 0, or -1 if the event
 * never came. Events only live for one tick, so every tick is checked. */
static int defeat_boss_flawless(World *w, Input *in)
{
    w->boss.hp = 1;
    Vec2 core = boss_core_pos(&w->boss);
    bullet_spawn(&w->player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
    for (int t = 0; t < 30; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
        for (int i = 0; i < w->events.count; i++) {
            if (w->events.items[i].type == EVT_BOSS_DEFEATED) return w->events.items[i].flawless ? 1 : 0;
        }
    }
    return -1;
}

/* Keeps the boss from attacking (for tests about something else). */
static void hold_boss_fire(World *w)
{
    w->boss.fire_timer = w->boss.spawn_timer = w->boss.bomb_timer = 1000.0f;
}

static void test_boss(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);

    /* Which Classic waves have a boss (4, 8, 12, and 16 after the loop). */
    for (int wave = 1; wave <= 20; wave++) {
        CHECK((wave_set_get(&g_classic, wave)->kind == WAVE_BOSS) == (wave % 4 == 0));
    }
    /* Splitters on wave 5, Gunners on wave 6 (in their second row; short
     * rows are centred since M11, so look along the row). */
    bool splitters = false, gunners = false;
    for (int c = 0; c < FORMATION_COLS; c++) {
        splitters = splitters || wave_set_get(&g_classic, 5)->cells[1][c] == ENEMY_SPLITTER;
        gunners   = gunners   || wave_set_get(&g_classic, 6)->cells[1][c] == ENEMY_GUNNER;
    }
    CHECK(splitters && gunners);

    /* Wave 4: no formation, a boss flying in, music cue event. */
    start_game(&w, 21, DIFFICULTY_NORMAL);
    world_cheat_skip_wave(&w);
    world_cheat_skip_wave(&w);
    CHECK(!boss_active(&w.boss));               /* wave 3: none */
    world_cheat_skip_wave(&w);
    CHECK(w.wave == 4);
    CHECK(w.boss.state == BOSS_ENTERING && w.boss.tier == 1);
    CHECK(w.formation.alive_count == 0);
    CHECK(saw_event(&w, EVT_BOSS_APPEARED, 1));
    skip_intro(&w, &in);
    CHECK(w.boss.state == BOSS_FIGHTING);       /* in place by the end of the intro */
    w.player.invuln_timer = 1000.0f;
    hold_boss_fire(&w);
    run_ticks(&w, &in, GAME_TICK_RATE);
    CHECK(w.wave == 4 && w.phase == PHASE_PLAYING);   /* no "wave cleared" while it lives */

    /* A core hit does the most damage; the hull hurts too, less the further
     * out. */
    int hp = w.boss.hp;
    events_clear(&w.events);
    shoot_up_at(&w, &in, boss_core_pos(&w.boss));
    CHECK(w.boss.hp == hp - BOSS_CORE_DAMAGE);
    hp = w.boss.hp;
    shoot_up_at(&w, &in, vec2(w.boss.pos.x - 60.0f * WORLD_SCALE, w.boss.pos.y));   /* near the core */
    int near = hp - w.boss.hp;
    hp = w.boss.hp;
    shoot_up_at(&w, &in, vec2(w.boss.pos.x - 200.0f * WORLD_SCALE, w.boss.pos.y));  /* out on a wing (not the very
                                                                         tip: the boss drifts while the shot flies) */
    int far = hp - w.boss.hp;
    CHECK(near > far && far >= 1 && near < BOSS_CORE_DAMAGE);
    hp = w.boss.hp;

    /* A turret can be destroyed, for points. */
    int score = w.score;
    bool turret_gone = false;
    for (int i = 0; i < 40 && w.boss.turret_hp[0] > 0; i++) {
        hold_boss_fire(&w);
        shoot_up_at(&w, &in, boss_turret_pos(&w.boss, 0));
        turret_gone = turret_gone || saw_event(&w, EVT_BOSS_TURRET_DESTROYED, 0);
    }
    CHECK(w.boss.turret_hp[0] == 0);
    CHECK(turret_gone);
    CHECK(w.score == score + 250);              /* Normal: x1 */
    CHECK(w.boss.hp == hp);                     /* turret hits don't touch the core */

    /* Phases follow the core's health. */
    w.boss.hp = (int)((float)w.boss.max_hp * 0.55f);
    bool phase2 = false;
    for (int t = 0; t < 3 && !phase2; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        phase2 = saw_event(&w, EVT_BOSS_PHASE, 2);
    }
    CHECK(phase2 && w.boss.phase == 2);

    /* Phase 3: the laser. It slides over the ship, warns, then fires: the
     * ship (under the second wall) is caught and the wall burns through. */
    w.boss.hp = (int)((float)w.boss.max_hp * 0.25f);
    w.player.pos.x = 768.0f;
    w.player.prev_pos = w.player.pos;
    w.player.invuln_timer = 0.0f;
    int lives = w.lives, walls = barriers_alive_count(&w.barriers);
    bool warned = false, fired = false, burned = false, lasered = false;
    for (int t = 0; t < 8 * GAME_TICK_RATE && !lasered; t++) {
        hold_boss_fire(&w);
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        warned  = warned  || saw_event(&w, EVT_BOSS_LASER_WARNING, 0);
        fired   = fired   || saw_event(&w, EVT_BOSS_LASER_FIRED, 0);
        lasered = saw_event(&w, EVT_PLAYER_HIT, 3);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BARRIER_BROKEN) burned = true;
        }
        if (fired && !warned) break;   /* must never fire without warning first */
    }
    CHECK(w.boss.phase == 3);
    if (!(warned && fired && lasered)) printf("  laser: warned %d fired %d hit %d, boss x %.0f laser x %.0f ship x %.0f\n",
                                             warned, fired, lasered, (double)w.boss.pos.x, (double)w.boss.laser_x, (double)w.player.pos.x);
    CHECK(warned && fired && lasered);
    CHECK(burned && barriers_alive_count(&w.barriers) < walls);
    CHECK(w.lives == lives - 1);

    /* Destroying the core: points, a death sequence, then the wave is
     * cleared and wave 5 brings a normal formation. */
    run_ticks(&w, &in, 3 * GAME_TICK_RATE);    /* respawn */
    w.player.invuln_timer = 1000.0f;
    for (int i = 0; i < FORMATION_CAPACITY; i++) {   /* no Splitlings left over */
        if (w.formation.enemies[i].alive) formation_kill(&w.formation, &w.formation.enemies[i]);
    }
    w.boss.hp = 1;
    score = w.score;
    hold_boss_fire(&w);
    bool defeated = false;
    for (int i = 0; i < 10 && !defeated; i++) {
        hold_boss_fire(&w);
        if (w.boss.laser != LASER_IDLE) { run_ticks(&w, &in, 10); continue; }   /* wait for the laser to finish */
        shoot_up_at(&w, &in, boss_core_pos(&w.boss));
        defeated = w.boss.state == BOSS_DYING || !boss_active(&w.boss);
    }
    CHECK(defeated);
    CHECK(w.score == score + 1500);
    bool cleared = false, explosions = false;
    for (int t = 0; t < 4 * GAME_TICK_RATE && !cleared; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        explosions = explosions || saw_event(&w, EVT_BOSS_EXPLOSION, 0);
        cleared = saw_event(&w, EVT_WAVE_CLEARED, 0);
    }
    CHECK(explosions && cleared);
    /* M9: after a boss, the upgrade pick comes first; FIRE takes one. */
    CHECK(w.phase == PHASE_UPGRADE && w.offer_count == UPGRADE_OFFER);
    for (int t = 0; t < 2 * GAME_TICK_RATE && w.phase == PHASE_UPGRADE; t++) {
        fake_input(&in, (t % 2) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    /* M11: then the bonus stage; left alone, its flights cross and go, and wave 5 follows. */
    CHECK(w.phase == PHASE_BONUS && w.bonus.number == 1 && !boss_active(&w.boss));
    CHECK(w.formation.alive_count == BONUS_GROUPS * BONUS_GROUP_SIZE);
    for (int t = 0; t < 40 * GAME_TICK_RATE && w.phase != PHASE_WAVE_INTRO; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.wave == 5 && !boss_active(&w.boss));
    CHECK(w.formation.alive_count == wave_enemy_count(&w.wave_def));

    /* EVT_BOSS_DEFEATED says whether a life was lost in the boss wave (for
     * the "UNBROKEN" achievement). */
    go_to_first_boss(&w, &in, DIFFICULTY_NORMAL, 24);
    w.player.invuln_timer = 1000.0f;
    hold_boss_fire(&w);
    CHECK(defeat_boss_flawless(&w, &in) == 1);
    go_to_first_boss(&w, &in, DIFFICULTY_NORMAL, 24);
    w.player.invuln_timer = 1000.0f;
    hold_boss_fire(&w);
    w.wave_life_lost = true;
    CHECK(defeat_boss_flawless(&w, &in) == 0);

    /* Health grows with each boss and with the difficulty. */
    start_game(&w, 22, DIFFICULTY_NORMAL);
    for (int i = 0; i < 7; i++) world_cheat_skip_wave(&w);
    CHECK(w.wave == 8 && w.boss.tier == 2);
    int tier2 = w.boss.max_hp;
    int prev = 0;
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        go_to_first_boss(&w, &in, (Difficulty)d, 23);
        CHECK(w.boss.max_hp > prev);
        prev = w.boss.max_hp;
        if (d == DIFFICULTY_NORMAL) CHECK(tier2 > w.boss.max_hp);
    }

    /* A long fight on Insane with the bot: events must still match what
     * happens (Splitlings in and out), nothing dropped, health in range. */
    go_to_first_boss(&w, &in, DIFFICULTY_INSANE, 24);
    world_cheat_set_infinite_lives(&w, true);
    int lasers = 0, volleys = 0;
    for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 90; t++) {
        int alive_before = w.formation.alive_count;
        bot_input(&in, t);
        world_update(&w, &in, GAME_TICK_DT);
        int delta = 0;
        bool restarted = false;
        for (int i = 0; i < w.events.count; i++) {
            EventType ty = w.events.items[i].type;
            if (ty == EVT_ENEMY_SPAWNED) delta++;
            if (ty == EVT_ENEMY_KILLED || ty == EVT_ENEMY_ESCAPED) delta--;
            if (ty == EVT_WAVE_STARTED) restarted = true;
            if (ty == EVT_BOSS_LASER_FIRED) lasers++;
            if (ty == EVT_ENEMY_FIRED && w.events.items[i].value == ENEMY_TYPE_COUNT) volleys++;
        }
        if (!restarted) CHECK(w.formation.alive_count - alive_before == delta);
        CHECK(w.events.dropped == 0);
        CHECK(w.boss.hp >= 0 && w.boss.hp <= w.boss.max_hp);
        /* The FIRST boss never shoots far sideways: within 25 degrees of
         * straight down plus one fan step (tan(0.44 + 0.12) = 0.63). */
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *eb = &w.enemy_bullets.items[i];
            if (eb->alive) CHECK(SDL_fabsf(eb->vel.x) <= 0.64f * eb->vel.y);
        }
        /* The barrels obey the same limit (they show where it can shoot). */
        for (int i = 0; i < BOSS_PARTS; i++) CHECK(SDL_fabsf(w.boss.turret_aim[i]) <= 0.44f + 1e-4f);
        if (w.boss.hp < w.boss.max_hp / 4) w.boss.hp = w.boss.max_hp / 4 + 1;   /* keep it alive in phase 3 */
        if (t == (Uint64)GAME_TICK_RATE * 5) w.boss.hp = w.boss.max_hp / 4 + 1; /* jump to phase 3 */
    }
    CHECK(volleys > 10);
    CHECK(lasers > 0);
    printf("  boss: %d volleys, %d lasers in 90 s on Insane\n", volleys, lasers);

    /* The third Warden (tier 3) keeps the full pattern: with the ship far to
     * the side, it does shoot well sideways (more than 45 degrees). Classic
     * has other bosses on waves 8 and 12 now, so this uses its own list:
     * a Warden on every 4th wave. */
    static WaveSet wardens;
    CHECK(wave_set_parse(&wardens,
        "[wave 1]\nrow = R\n[wave 2]\nrow = R\n[wave 3]\nrow = R\n[wave 4]\nboss = warden\n"
        "[loop]\nfrom = 1\n"));
    GameSetup three = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 25, .classic = &wardens };
    world_start(&w, &three);
    for (int i = 0; i < 11; i++) world_cheat_skip_wave(&w);
    skip_intro(&w, &in);
    CHECK(w.wave == 12 && w.boss.tier == 3);
    w.player.invuln_timer = 1000.0f;
    float widest = 0.0f;
    for (int t = 0; t < 6 * GAME_TICK_RATE; t++) {
        w.player.pos.x = (w.boss.pos.x > 960.0f) ? 100.0f : 1820.0f;   /* stay far to the side */
        w.player.prev_pos = w.player.pos;
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *eb = &w.enemy_bullets.items[i];
            if (eb->alive && eb->vel.y > 0.0f) widest = SDL_max(widest, SDL_fabsf(eb->vel.x) / eb->vel.y);
        }
    }
    CHECK(widest > 1.0f);

    /* The barrels follow the player: ship far left -> both swing left
     * (negative angle) within a second or two; far right -> right. */
    for (int side = -1; side <= 1; side += 2) {
        for (int t = 0; t < 2 * GAME_TICK_RATE; t++) {
            w.player.pos.x = w.boss.pos.x + (float)side * 700.0f;
            w.player.prev_pos = w.player.pos;
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
        }
        for (int i = 0; i < BOSS_PARTS; i++) CHECK((float)side * w.boss.turret_aim[i] > 0.5f);
    }
}

/* Dev cheats: infinite lives never loses a life or ends the game (even when
 * the invaders land), skipping a wave gives no score, and a cheated game
 * never raises the hi-score and marks every event as cheated. */
static void test_cheats(void)
{
    World w;
    Input in = {0};
    start_game(&w, 99, DIFFICULTY_HARD);
    w.hi_score = 5000;
    CHECK(!w.cheated);

    world_cheat_set_infinite_lives(&w, true);
    CHECK(w.cheated);
    int lives = w.lives;
    skip_intro(&w, &in);

    /* Stand still and never fire for 3 minutes: the player gets shot again
     * and again, and the invaders eventually land. */
    int deaths = 0;
    bool all_cheated = true;
    for (int t = 0; t < 180 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_PLAYER_HIT) deaths++;
            if (!w.events.items[i].cheated) all_cheated = false;
        }
        CHECK(w.phase != PHASE_GAME_OVER);
        if (w.phase == PHASE_GAME_OVER) break;
    }
    CHECK(deaths >= 3);
    CHECK(w.lives == lives);
    CHECK(all_cheated);

    /* Skip a few waves: the wave number goes up, the score doesn't, and no
     * "wave cleared" is reported. Two skips (to wave 3), not three: wave 4 is
     * a boss, and the scoring check below needs a formation to shoot at. */
    for (int k = 0; k < 2; k++) {
        int wave  = w.wave;
        int score = w.score;
        events_clear(&w.events);
        world_cheat_skip_wave(&w);
        CHECK(w.wave == wave + 1);
        CHECK(w.score == score);
        CHECK(w.phase == PHASE_WAVE_INTRO);
        for (int i = 0; i < w.events.count; i++) {
            CHECK(w.events.items[i].type != EVT_WAVE_CLEARED);
        }
    }

    /* Score some points with cheats on: the hi-score must not move. */
    w.hi_score = 0;
    skip_intro(&w, &in);
    for (int t = 0; t < 30 * GAME_TICK_RATE; t++) {
        fake_input(&in, (t % 20) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.score > 0);
    CHECK(w.hi_score == 0);

    /* Switching the cheat off doesn't un-cheat this game... */
    world_cheat_set_infinite_lives(&w, false);
    CHECK(w.cheated);
    /* ...but a fresh game is clean again. */
    start_game(&w, 99, DIFFICULTY_HARD);
    CHECK(!w.cheated);
    CHECK(!w.cheat_infinite_lives);

    /* A game created with the cheat already on is cheated from its very
     * first events ("game started", "wave 1"), which the App dispatches
     * straight after world_start. */
    start_game_cheats(&w, 99, DIFFICULTY_HARD, true);
    CHECK(w.cheated && w.cheat_infinite_lives);
    CHECK(w.events.count >= 2);
    for (int i = 0; i < w.events.count; i++) {
        CHECK(w.events.items[i].cheated);
    }
    start_game_cheats(&w, 99, DIFFICULTY_HARD, false);
    for (int i = 0; i < w.events.count; i++) {
        CHECK(!w.events.items[i].cheated);
    }
}

/* The difficulty curve: every per-wave increase levels off (wave 18 on
 * Normal was far too fast, and reached the bottom too soon). */
static void test_progression(void)
{
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        float prev = -1.0f;
        for (int wave = 1; wave <= 100; wave++) {
            float p = wave_pressure(wave, (Difficulty)d);
            CHECK(p >= 0.0f && p < 1.0f && p >= prev);   /* rises, never reaches 1 */
            prev = p;
        }
    }
    CHECK(wave_pressure(1, DIFFICULTY_NORMAL) == 0.0f);
    CHECK(wave_pressure(18, DIFFICULTY_NORMAL) > 0.75f && wave_pressure(18, DIFFICULTY_NORMAL) < 0.85f);

    /* The levels form a LADDER on every wave (harder is never easier, on
     * any measure), and even Insane's late waves stay within reach: the
     * difficulty's multipliers no longer snowball the whole curve (* "a fairer curve" for every level). The numbers are what the rules
     * use: march = base speed x enemy_speed, fire = how much more often
     * than wave 1 on Normal, shots = the cap on enemy shots on screen. */
    for (int wave = 1; wave <= 40; wave++) {
        float last_march = 0.0f, last_fire = 0.0f, last_speed = 0.0f;
        int   last_shots = 0;
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            const DifficultyProfile *pr = difficulty_profile((Difficulty)d);
            float p     = wave_pressure(wave, (Difficulty)d);
            float march = (70.0f + 100.0f * p) * pr->enemy_speed;
            float fire  = (1.0f + p) * pr->enemy_fire_rate;
            float speed = (520.0f + 200.0f * p) * pr->enemy_bullet_speed;
            int   shots = SDL_max(2 + (int)SDL_roundf(5.0f * p) + pr->extra_enemy_bullets, 1);
            CHECK(march >= last_march && fire >= last_fire && speed >= last_speed && shots >= last_shots);
            CHECK(march <= 205.0f && fire <= 2.7f && speed <= 830.0f && shots <= 9);
            last_march = march; last_fire = fire; last_speed = speed; last_shots = shots;
            if (wave == 30) printf("  wave 30 %-6s: march %3.0f, fire x%.2f, %d shots, shot speed %.0f\n",
                                   pr->name, (double)march, (double)fire, shots, (double)speed);
        }
    }

    /* Formation speed and start height on wave 18 (Classic) against wave 1,
     * and nothing ever faster than 170 or more than 2 rows lower. */
    static World w;
    start_game(&w, 3, DIFFICULTY_NORMAL);
    float speed1 = w.formation.base_speed, top1 = w.formation.origin.y;
    for (int wave = 2; wave <= 40; wave++) {
        world_cheat_skip_wave(&w);
        if (w.wave_def.kind != WAVE_FORMATION) continue;
        float mod = (w.wave_def.modifiers & WAVE_MOD_FAST) ? 1.35f : 1.0f;
        CHECK(w.formation.base_speed <= 170.0f * mod + 0.01f);
        float extra = (w.wave_def.modifiers & WAVE_MOD_LOW) ? 60.0f : 0.0f;
        CHECK(w.formation.origin.y <= top1 + 60.0f + extra + 0.01f);
        if (wave == 18) {
            printf("  wave 18 (Normal): march speed %.0f (wave 1: %.0f)\n", (double)w.formation.base_speed, (double)speed1);
            CHECK(w.formation.base_speed < 2.3f * speed1);
        }
    }
}

/* Walls: an ordinary death leaves them as they are. When the invaders
 * land, it costs a life and the wave starts again with fresh walls; on the
 * last life it's game over. */
static void test_walls_on_restart(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 31, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    const int fresh = barriers_alive_count(&w.barriers);
    const int full  = w.formation.alive_count;
    barriers_erase_circle(&w.barriers, vec2(384.0f, WORLD_BARRIER_Y), 60.0f);
    const int damaged = barriers_alive_count(&w.barriers);
    CHECK(damaged < fresh);

    /* Shot dead: walls unchanged after the respawn. */
    w.player.invuln_timer = 0.0f;
    bullet_pool_clear(&w.enemy_bullets);
    bullet_spawn(&w.enemy_bullets, vec2(w.player.pos.x, w.player.pos.y - 40.0f), vec2(0.0f, 600.0f));
    for (int t = 0; t < 4 * GAME_TICK_RATE; t++) {
        w.enemy_fire_timer = w.dive_timer = 1000.0f;
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_PLAYING);
    CHECK(barriers_alive_count(&w.barriers) == damaged);

    /* Kill a few invaders, then let the rest land: a life is lost, and the
     * wave starts again, complete, with fresh walls. */
    for (int i = 0; i < 5; i++) formation_kill(&w.formation, &w.formation.enemies[i]);
    int lives = w.lives;
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) w.formation.origin.y += 10.0f;
    w.formation.prev_origin = w.formation.origin;
    w.player.invuln_timer = 0.0f;
    bool landed = false, restarted = false;
    for (int t = 0; t < 3 && !landed; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        landed    = saw_event(&w, EVT_PLAYER_HIT, 1);
        restarted = saw_event(&w, EVT_WAVE_STARTED, 1);
    }
    CHECK(landed && restarted);
    CHECK(w.lives == lives - 1);
    CHECK(w.formation.alive_count == full);
    CHECK(barriers_alive_count(&w.barriers) == fresh);
    CHECK(formation_lowest_y(&w.formation) < 600.0f);   /* back at the top */
    for (int t = 0; t < 3 * GAME_TICK_RATE && w.phase != PHASE_PLAYING; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_PLAYING);   /* the ship came back */

    /* On the last life, a landing ends the game. */
    w.lives = 1;
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) w.formation.origin.y += 10.0f;
    w.formation.prev_origin = w.formation.origin;
    w.player.invuln_timer = 0.0f;
    bool over = false;
    for (int t = 0; t < 4 * GAME_TICK_RATE && !over; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        over = saw_event(&w, EVT_GAME_OVER, 0) || w.phase == PHASE_GAME_OVER;
    }
    CHECK(over && w.lives == 0);
}

/* M10 adaptive music: calm when quiet, building with the danger. */
static void test_music_intensity(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 41, DIFFICULTY_NORMAL);
    CHECK(w.phase == PHASE_WAVE_INTRO && world_music_intensity(&w) < 0.5f);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    bullet_pool_clear(&w.enemy_bullets);
    float calm = world_music_intensity(&w);
    CHECK(calm >= 0.3f && calm < 0.5f);                       /* a full grid at the top: calm */
    w.formation.origin.y += 300.0f;                           /* invaders much lower */
    float low = world_music_intensity(&w);
    CHECK(low > calm + 0.2f);
    w.lives = 1;
    CHECK(world_music_intensity(&w) > low);                   /* the last life pushes it up */
    for (int i = 0; i < 20; i++) bullet_spawn(&w.enemy_bullets, vec2(100.0f, 300.0f), vec2(0.0f, 100.0f));
    CHECK(world_music_intensity(&w) == 1.0f);                 /* shots everywhere + last life: full */
    w.phase = PHASE_GAME_OVER;
    CHECK(world_music_intensity(&w) == 0.0f);
    /* Bosses build with their phase. */
    start_game(&w, 41, DIFFICULTY_NORMAL);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(&w);
    skip_intro(&w, &in);
    float prev = 0.0f;
    for (int phase = 1; phase <= 3; phase++) {
        w.boss.phase = phase;
        float v = world_music_intensity(&w);
        CHECK(v > prev && v <= 1.0f);
        prev = v;
    }
    CHECK(prev == 1.0f);
}

/* M10: each wave has its background, wave 1 the menus' nebula, cycling. */
static void test_backgrounds(void)
{
    CHECK(art_background(1) == ART_NEBULA);
    CHECK(art_background(0) == ART_NEBULA && art_background(-5) == ART_NEBULA);   /* never out of range */
    for (int wave = 1; wave <= 60; wave++) {
        ArtId id = art_background(wave);
        CHECK(id >= ART_NEBULA && id < ART_NEBULA + ART_BACKGROUND_COUNT);
        CHECK(art_background(wave + ART_BACKGROUND_COUNT) == id);            /* a cycle */
        if (wave > 1) CHECK(id != art_background(wave - 1));                 /* every wave changes */
    }
}

/* M11 stage 5: the bonus stage after a boss. */
static void reach_bonus(World *w, Input *in, Uint64 seed)
{
    go_to_first_boss(w, in, DIFFICULTY_NORMAL, seed);
    w->player.invuln_timer = 1000.0f;
    w->slowmo_time = 30.0f;   /* slow-mo still on as the boss dies: the bonus stage must switch it off */
    w->boss.hp = 1;   /* one shot at the core finishes it */
    Vec2 core = boss_core_pos(&w->boss);
    bullet_spawn(&w->player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
    for (int t = 0; t < 15 * GAME_TICK_RATE && w->phase != PHASE_BONUS; t++) {
        w->player.invuln_timer = 1000.0f;
        fake_input(in, (t % 2) == 0 && w->phase == PHASE_UPGRADE && w->phase_time > 0.5f, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

static void test_bonus_stage(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);

    /* Left alone: the flights cross and leave, nothing shoots, nothing
     * hurts, no walls in the way; then the score card and the next wave. */
    reach_bonus(&w, &in, 31);
    CHECK(w.phase == PHASE_BONUS && w.bonus.number == 1);
    CHECK(w.slowmo_time == 0.0f);
    CHECK(w.formation.alive_count == BONUS_GROUPS * BONUS_GROUP_SIZE);
    CHECK(barriers_alive_count(&w.barriers) == 0);
    w.player.invuln_timer = 0.0f;
    int  lives = w.lives, escaped = 0, ended = -1, seen_max = 0;
    bool quiet = true, high = true, perfect_flag = true, wave_started = false;
    int  t = 0;
    for (; t < 40 * GAME_TICK_RATE && w.phase != PHASE_WAVE_INTRO; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (bullet_pool_count(&w.enemy_bullets) > 0) quiet = false;
        int on_screen = 0;
        for (int i = 0; i < FORMATION_CAPACITY; i++) {
            const Enemy *e = &w.formation.enemies[i];
            if (!e->alive || formation_enemy_waiting(e)) continue;
            on_screen++;
            if (e->pos.y > 690.0f) high = false;
        }
        seen_max = SDL_max(seen_max, on_screen);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *ev = &w.events.items[i];
            if (ev->type == EVT_ENEMY_ESCAPED) escaped++;
            if (ev->type == EVT_BONUS_ENDED) { ended = ev->value; perfect_flag = ev->perfect; }
            if (ev->type == EVT_WAVE_STARTED) wave_started = true;
        }
    }
    CHECK(quiet && high);
    CHECK(w.lives == lives);
    CHECK(escaped == BONUS_GROUPS * BONUS_GROUP_SIZE);
    CHECK(ended == 0 && !perfect_flag);
    CHECK(seen_max > 0 && seen_max <= 2 * BONUS_GROUP_SIZE);   /* a flight or two at a time, not all at once */
    CHECK(t < 30 * GAME_TICK_RATE);                             /* the whole stage: well under half a minute */
    CHECK(wave_started && w.phase == PHASE_WAVE_INTRO && w.wave == 5);
    CHECK(barriers_alive_count(&w.barriers) > 0);               /* the walls are back */

    /* Every flyer shot down: 100 each, 1000 a flight, 10000 for the lot,
     * no combo and no capsules. */
    reach_bonus(&w, &in, 32);
    int score = w.score, groups = 0;
    bool perfect = false, combo_up = false, dropped = false, killed = false;
    for (t = 0; t < 40 * GAME_TICK_RATE && w.phase == PHASE_BONUS; t++) {
        for (int i = 0; i < FORMATION_CAPACITY; i++) {
            const Enemy *e = &w.formation.enemies[i];
            /* A shot just under each flyer that has come on screen. */
            if (e->alive && !formation_enemy_waiting(e) && e->pos.y > 20.0f && e->pos.x > 20.0f &&
                e->pos.x < (float)GAME_WIDTH - 20.0f && bullet_pool_count(&w.player_bullets) < 40) {
                bullet_spawn(&w.player_bullets, vec2(e->pos.x, e->pos.y + 6.0f), vec2(0.0f, -10.0f));
            }
        }
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BONUS_GROUP) groups++;
            if (w.events.items[i].type == EVT_BONUS_ENDED) perfect = w.events.items[i].perfect;
            if (w.events.items[i].type == EVT_COMBO_CHANGED && w.events.items[i].value > 1) combo_up = true;
            if (w.events.items[i].type == EVT_PICKUP_DROPPED) dropped = true;
            if (w.events.items[i].type == EVT_ENEMY_KILLED) killed = true;
        }
    }
    CHECK(w.phase == PHASE_BONUS_RESULT && w.bonus.perfect && perfect);
    CHECK(w.bonus.hits == BONUS_GROUPS * BONUS_GROUP_SIZE && groups == BONUS_GROUPS);
    CHECK(w.score - score == 40 * 100 + 5 * 1000 + 10000);   /* Normal: x1 */
    CHECK(!combo_up && !dropped);
    CHECK(!killed);   /* bonus hits aren't kills (stats, per-type achievements) */

    /* The demo bot plays one: it should hit a fair share. */
    reach_bonus(&w, &in, 33);
    DemoBot bot;
    demo_bot_init(&bot, 33);
    for (t = 0; t < 40 * GAME_TICK_RATE && w.phase == PHASE_BONUS; t++) {
        demo_bot_update(&bot, &w, &in);
        world_update(&w, &in, GAME_TICK_DT);
    }
    printf("  bonus stage: the bot hit %d of %d\n", w.bonus.hits, BONUS_GROUPS * BONUS_GROUP_SIZE);
    CHECK(w.bonus.hits >= 10);

    /* Later bonus stages fly faster. */
    static Formation f;
    Rng rng;
    rng_seed(&rng, 5, 5);
    formation_bonus(&f, 1, &rng);
    float first = f.enemies[0].enter_time;
    formation_bonus(&f, 4, &rng);
    CHECK(f.enemies[0].enter_time < first);
}


/* M11 stage 6: wave events (meteor showers, EMPs, solar flares). */
static void to_playing(World *w, Input *in)
{
    for (int t = 0; t < 10 * GAME_TICK_RATE && w->phase != PHASE_PLAYING; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
    formation_finish_entry(&w->formation);
}

/* Runs until the event is ACTIVE (it was set to start at once). */
static void to_event(World *w, Input *in)
{
    for (int t = 0; t < 10 * GAME_TICK_RATE && w->wevent.stage != WEV_ACTIVE; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

static void test_wave_events(void)
{
    static WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\nevent = meteors\nrow = RRRR\n"
        "[wave 2]\nevent = quake\nrow = RRRR\n"));
    CHECK(wave_set_get(&set, 1)->event == WEVENT_METEORS);
    CHECK(wave_set_get(&set, 2)->event == WEVENT_NONE);   /* an unknown word is ignored */
    CHECK(wave_event_from_key("FLARE") == WEVENT_FLARE && wave_event_from_key("x") == WEVENT_COUNT);
    CHECK(wave_set_get(&g_classic, 13)->event == WEVENT_METEORS && wave_set_get(&g_classic, 14)->event == WEVENT_EMP &&
          wave_set_get(&g_classic, 15)->event == WEVENT_FLARE);

    /* The timeline: waiting, a warning, the event, done. */
    static WaveEvent ev;
    Rng rng;
    rng_seed(&rng, 3, 3);
    wave_event_reset(&ev, WEVENT_METEORS, 1.0f);
    int warn_tick = -1, active_tick = -1, done_tick = -1, most = 0, spawned = 0;
    for (int t = 0; t < 20 * GAME_TICK_RATE; t++) {
        int before = wave_event_meteor_count(&ev);
        int entered = wave_event_update(&ev, GAME_TICK_DT, 1.0f, WORLD_GROUND_Y, &rng);
        if (wave_event_meteor_count(&ev) > before) spawned += wave_event_meteor_count(&ev) - before;
        if (entered == WEV_WARNING) warn_tick = t;
        if (entered == WEV_ACTIVE) active_tick = t;
        if (entered == WEV_DONE) done_tick = t;
        most = SDL_max(most, wave_event_meteor_count(&ev));
    }
    CHECK(warn_tick >= GAME_TICK_RATE - 1 && warn_tick <= GAME_TICK_RATE + 1);
    CHECK(active_tick - warn_tick >= (int)(WEVENT_WARNING_TIME * (float)GAME_TICK_RATE) - 1);   /* a fair warning */
    CHECK(done_tick > active_tick && spawned >= 12 && most >= 3);
    CHECK(wave_event_meteor_count(&ev) == 0);   /* all landed by the end */
    wave_event_reset(&ev, WEVENT_NONE, 0.0f);
    CHECK(ev.stage == WEV_DONE);

    static World w;
    Input in;
    memset(&in, 0, sizeof in);

    /* Meteors: one above the ship kills it (cause 2); a big one takes two
     * shots and pays; one landing on a wall blows a hole in it. */
    start_game(&w, 71, DIFFICULTY_NORMAL);
    to_playing(&w, &in);
    w.enemy_fire_timer = 1e9f;
    w.dive_timer = 1e9f;
    w.player.invuln_timer = 0.0f;
    Meteor *m = &w.wevent.meteors[0];
    *m = (Meteor){ .alive = true, .pos = vec2(w.player.pos.x, w.player.pos.y - 120.0f), .vel = vec2(0.0f, 300.0f),
                   .radius = 20.0f * WORLD_SCALE, .hp = 1 };
    m->prev_pos = m->pos;
    Meteor *far = &w.wevent.meteors[1];   /* a second one, far off: the death must clear it too */
    *far = (Meteor){ .alive = true, .pos = vec2(200.0f, 100.0f), .vel = vec2(0.0f, 10.0f), .radius = 20.0f * WORLD_SCALE, .hp = 1 };
    far->prev_pos = far->pos;
    int lives = w.lives;
    bool hit = false;
    for (int t = 0; t < GAME_TICK_RATE && !hit; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        hit = saw_event(&w, EVT_PLAYER_HIT, 2);
    }
    CHECK(hit && w.lives == lives - 1);
    CHECK(wave_event_meteor_count(&w.wevent) == 0);   /* a death clears the sky... */
    CHECK(w.wevent.stage == WEV_DONE);                /* ...and ends the event for that life */

    start_game(&w, 72, DIFFICULTY_NORMAL);
    to_playing(&w, &in);
    w.enemy_fire_timer = 1e9f;
    w.dive_timer = 1e9f;
    m = &w.wevent.meteors[0];
    *m = (Meteor){ .alive = true, .pos = vec2(300.0f, 400.0f), .vel = vec2(0.0f, 0.0f), .radius = 30.0f * WORLD_SCALE, .hp = 2 };
    m->prev_pos = m->pos;
    int score = w.score;
    shoot_up_at(&w, &in, m->pos);
    CHECK(m->alive && m->hp == 1);
    shoot_up_at(&w, &in, m->pos);
    CHECK(!m->alive && w.score == score + 50);
    int segments = barriers_alive_count(&w.barriers);
    const BarrierSegment *seg = &w.barriers.segments[1][3];
    *m = (Meteor){ .alive = true, .pos = vec2(seg->pos.x, seg->pos.y - 200.0f), .vel = vec2(0.0f, 300.0f),
                   .radius = 30.0f * WORLD_SCALE, .hp = 2 };
    m->prev_pos = m->pos;
    for (int t = 0; t < GAME_TICK_RATE && m->alive; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(!m->alive && barriers_alive_count(&w.barriers) < segments);

    /* EMP: the formation freezes and holds fire, shields drop, and the
     * ship's power-up weapon goes; afterwards everything moves again. */
    start_game(&w, 73, DIFFICULTY_NORMAL);
    while (w.wave < 3) world_cheat_skip_wave(&w);   /* Classic wave 3 has Shielded */
    to_playing(&w, &in);
    w.player.invuln_timer = 1e9f;
    player_give_weapon(&w.player, WEAPON_SPREAD);
    wave_event_reset(&w.wevent, WEVENT_EMP, 0.05f);
    to_event(&w, &in);
    CHECK(wave_event_active(&w.wevent, WEVENT_EMP));
    bool shields_down = true;
    for (int k = 0; k < FORMATION_MAX; k++) {
        const Enemy *e = &w.formation.enemies[k];
        if (e->alive && e->type == ENEMY_SHIELDED && e->hp > 1) shields_down = false;
    }
    CHECK(shields_down);
    /* A diver that set off is frozen in place too, not sent home. */
    Enemy *diver = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);
    Vec2 diver_at = diver != NULL ? diver->pos : vec2(0.0f, 0.0f);
    bullet_pool_clear(&w.enemy_bullets);
    w.enemy_fire_timer = 0.0f;
    w.dive_timer = 0.0f;
    Vec2 origin = w.formation.origin;
    bool frozen = true, silent = true;
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (w.formation.origin.x != origin.x || w.formation.origin.y != origin.y) frozen = false;
        if (bullet_pool_count(&w.enemy_bullets) > 0) silent = false;
    }
    CHECK(frozen && silent);
    CHECK(diver != NULL && diver->state == ENEMY_DIVING && diver->pos.x == diver_at.x && diver->pos.y == diver_at.y);
    CHECK(w.player.weapon == WEAPON_BASIC);
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(!wave_event_active(&w.wevent, WEVENT_EMP));
    CHECK(w.formation.origin.x != origin.x || w.formation.origin.y != origin.y);
    CHECK(!w.formation.frozen);

    /* Solar flare: in a wall's shade the gun is fine; out in the open it
     * jams. Either way the band hurts the formation. */
    for (int open = 0; open < 2; open++) {
        start_game(&w, 74, DIFFICULTY_NORMAL);
        to_playing(&w, &in);
        w.enemy_fire_timer = 1e9f;
        w.dive_timer = 1e9f;
        w.player.invuln_timer = 1e9f;
        /* Under the middle of wall 1, or halfway between walls 1 and 2. */
        float x = open ? (w.barriers.segments[1][3].pos.x + w.barriers.segments[2][3].pos.x) * 0.5f
                       : w.barriers.segments[1][3].pos.x;
        w.player.pos.x = w.player.prev_pos.x = x;
        CHECK(barriers_cover_x(&w.barriers, x) == !open);
        int alive = w.formation.alive_count;
        player_give_weapon(&w.player, WEAPON_RAPID);
        wave_event_reset(&w.wevent, WEVENT_FLARE, 0.05f);
        to_event(&w, &in);
        float weapon_time = w.player.weapon_time;
        bool ended = false;
        bool overheated = false, fired = false;
        for (int t = 0; t < 4 * GAME_TICK_RATE; t++) {
            fake_input(&in, open && (t % 2) == 0, 0.0f);   /* (under a wall it would shoot its own cover away) */
            world_update(&w, &in, GAME_TICK_DT);
            overheated = overheated || saw_event(&w, EVT_SHIP_OVERHEATED, 0);
            ended = ended || saw_event(&w, EVT_WAVE_EVENT_ENDED, WEVENT_FLARE);
            if (overheated && w.overheat > 0.0f && saw_event(&w, EVT_SHOT_FIRED, 0)) fired = true;
        }
        CHECK(overheated == (open == 1));
        CHECK(!fired);                          /* a jammed gun never fires... */
        CHECK(w.player.weapon == WEAPON_BASIC || w.player.weapon_time < weapon_time - 3.0f);   /* ...but its power-up clock runs */
        CHECK(ended);                           /* lived through it */
        CHECK(w.formation.alive_count < alive);            /* the band burned some of them... */
        CHECK(w.formation.alive_count > alive / 2);        /* ...but nowhere near all */
        CHECK(w.wave == 1);
    }
}

/* TD-026 (partly, M11): one game walked through EVERY phase (intro, playing,
 * a death, the upgrade pick, the bonus stage and its score card, game over),
 * checking on every tick what each phase may and may not change. */
static void test_phase_rules(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    bool seen[PHASE_BONUS_RESULT + 1] = { false };
    int  bad_lives = 0, bad_score = 0, bad_shots = 0, bad_meteors = 0, bad_count = 0;

    reach_bonus(&w, &in, 41);   /* intro, playing and the upgrade pick on the way */
    seen[PHASE_WAVE_INTRO] = seen[PHASE_PLAYING] = seen[PHASE_UPGRADE] = true;
    DemoBot bot;
    demo_bot_init(&bot, 41);
    for (int t = 0; t < 240 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) {
        WorldPhase phase = w.phase;
        int lives = w.lives, score = w.score, alive = w.formation.alive_count;
        demo_bot_update(&bot, &w, &in);
        if (phase == PHASE_PLAYING && t % 3 == 0) w.player.invuln_timer = 0.0f;   /* let it die now and then */
        if (phase == PHASE_PLAYING && w.wave >= 6) {   /* then hurry the end: a shot on the ship every tick */
            w.player.invuln_timer = 0.0f;
            w.player.shield = false;
            bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
        }
        world_update(&w, &in, GAME_TICK_DT);
        seen[w.phase] = true;
        int points = 0, killed = 0, spawned = 0, escaped = 0;
        bool restarted = false;
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_SCORE_CHANGED) points += e->value;
            if (e->type == EVT_ENEMY_KILLED || e->type == EVT_BONUS_HIT) killed++;
            if (e->type == EVT_ENEMY_SPAWNED) spawned++;
            if (e->type == EVT_ENEMY_ESCAPED) escaped++;
            if (e->type == EVT_WAVE_STARTED || e->type == EVT_BONUS_STARTED) restarted = true;
        }
        /* Lives only change while playing or dying (losses, extra lives). */
        if (w.lives != lives && phase != PHASE_PLAYING && phase != PHASE_PLAYER_DEAD &&
            phase != PHASE_BONUS && phase != PHASE_WAVE_INTRO) bad_lives++;
        if (w.score - score != points) bad_score++;            /* every point is reported */
        if (!restarted && w.formation.alive_count - alive != spawned - killed - escaped) bad_count++;
        /* No enemy shots in the safe phases, no meteors outside play. */
        if ((w.phase == PHASE_BONUS || w.phase == PHASE_BONUS_RESULT || w.phase == PHASE_UPGRADE) &&
            bullet_pool_count(&w.enemy_bullets) > 0) bad_shots++;
        if (w.phase != PHASE_PLAYING && w.phase != PHASE_PLAYER_DEAD && wave_event_meteor_count(&w.wevent) > 0) bad_meteors++;
        if (w.phase == PHASE_UPGRADE && phase == PHASE_UPGRADE) {   /* take a card */
            fake_input(&in, (t % 2) == 0, 0.0f);
        }
    }
    for (int p = 0; p <= PHASE_BONUS_RESULT; p++) {
        if (!seen[p]) printf("  phase %d never seen\n", p);
        CHECK(seen[p]);
    }
    CHECK(bad_lives == 0 && bad_score == 0 && bad_count == 0);
    CHECK(bad_shots == 0 && bad_meteors == 0);
    CHECK(w.events.dropped == 0);
}

/* M11 stage 7: the three ships. */
static void start_ship(World *w, ShipType ship, Uint64 seed)
{
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = seed,
                        .classic = &g_classic, .ship = ship };
    world_start(w, &setup);
}

static void test_ships(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    float travelled[SHIP_COUNT];
    int   shots[SHIP_COUNT];
    for (int s = 0; s < SHIP_COUNT; s++) {
        start_ship(&w, (ShipType)s, 90);
        CHECK(w.ship == (ShipType)s && w.player.ship == (ShipType)s);
        CHECK(w.lives == SDL_max(NORMAL_LIVES + ship_def((ShipType)s)->lives_delta, 1));
        to_playing(&w, &in);
        w.enemy_fire_timer = 1e9f;
        w.dive_timer = 1e9f;
        w.player.invuln_timer = 1e9f;
        /* Half a second to the right: how far does it get? */
        float x0 = w.player.pos.x;
        for (int t = 0; t < GAME_TICK_RATE / 2; t++) {
            fake_input(&in, false, 1.0f);
            world_update(&w, &in, GAME_TICK_DT);
        }
        travelled[s] = w.player.pos.x - x0;
        /* One press of FIRE: how many shots leave the basic gun? */
        bullet_pool_clear(&w.player_bullets);
        fake_input(&in, true, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        shots[s] = bullet_pool_count(&w.player_bullets);
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(travelled[SHIP_STRIDER] > travelled[SHIP_VANGUARD] && travelled[SHIP_VANGUARD] > travelled[SHIP_JUGGERNAUT]);
    CHECK(shots[SHIP_VANGUARD] == 1 && shots[SHIP_STRIDER] == 1 && shots[SHIP_JUGGERNAUT] == 2);

    /* F8 (M11): a ship flown without being earned makes the game cheated,
     * and "play again" keeps it so. */
    {
        GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 95,
                            .classic = &g_classic, .ship = SHIP_JUGGERNAUT, .cheat_ship = true };
        world_start(&w, &setup);
        CHECK(w.cheated && !world_hiscore_counts(&w));
        start_ship(&w, SHIP_JUGGERNAUT, 95);
        CHECK(!w.cheated);
    }

    /* The Strider's quicker gun, under the upgrades too. */
    start_ship(&w, SHIP_STRIDER, 91);
    CHECK(w.player.mods.cooldown < 1.0f && w.player.mods.speed > 1.0f);
    w.upgrades.rank[UPG_SPEED] = 1;
    powerups_apply_upgrades(&w);
    CHECK(SDL_fabsf(w.player.mods.speed - ship_def(SHIP_STRIDER)->speed * 1.1f) < 0.001f);

    /* The Juggernaut: a shield every wave, and it stays a Juggernaut after a death. */
    start_ship(&w, SHIP_JUGGERNAUT, 92);
    CHECK(w.player.shield);
    w.player.shield = false;
    world_cheat_skip_wave(&w);
    CHECK(w.player.shield);
    to_playing(&w, &in);
    w.player.shield = false;
    w.player.invuln_timer = 0.0f;
    int lives_before = w.lives;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    for (int t = 0; t < GAME_TICK_RATE && w.phase != PHASE_PLAYER_DEAD; t++) {   /* the hit */
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.lives == lives_before - 1);
    for (int t = 0; t < 4 * GAME_TICK_RATE && w.phase != PHASE_PLAYING; t++) {   /* the respawn */
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.player.ship == SHIP_JUGGERNAUT);
    CHECK(w.phase == PHASE_PLAYING && w.player.shield);   /* playtest: the shield comes back on respawn */
    /* playtest: a power-up weapon fires twin volleys too. */
    player_give_weapon(&w.player, WEAPON_RAPID);
    bullet_pool_clear(&w.player_bullets);
    w.player.fire_cooldown = 0.0f;
    fake_input(&in, true, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(bullet_pool_count(&w.player_bullets) == 2 * weapon_level(WEAPON_RAPID, 1)->shots);
    player_give_weapon(&w.player, WEAPON_SPREAD);   /* replaces rapid fire: a spread at level 1 */
    bullet_pool_clear(&w.player_bullets);
    w.player.fire_cooldown = 0.0f;
    fake_input(&in, false, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    fake_input(&in, true, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(bullet_pool_count(&w.player_bullets) == 2 * weapon_level(WEAPON_SPREAD, 1)->shots);
    int may_miss = 0;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) may_miss += (w.player_bullets.items[i].alive && w.player_bullets.items[i].counts_miss) ? 1 : 0;
    CHECK(may_miss == 1);   /* one press, one possible miss */
    player_init(&w.player, SHIP_JUGGERNAUT);
    powerups_apply_upgrades(&w);
    w.player.invuln_timer = 1e9f;
    /* Twin shots fill up to twice the basic gun's limit, never more. */
    bullet_pool_clear(&w.player_bullets);
    w.player.invuln_timer = 1e9f;
    int most = 0;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        w.player.fire_cooldown = 0.0f;   /* so only the on-screen limit holds it back */
        fake_input(&in, (t % 2) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        most = SDL_max(most, bullet_pool_count(&w.player_bullets));
    }
    CHECK(most >= 2 && most <= 2 * weapon_level(WEAPON_BASIC, 1)->max_shots);
}

/* M12 stage 2: the living space behind the game (visual only). */
static void test_space(void)
{
    /* The warp hump between waves: cruising at the edges, a big peak in the middle. */
    CHECK(space_warp_curve(0.0f) == 1.0f && space_warp_curve(2.0f) == 1.0f);
    CHECK(space_warp_curve(0.7f) > 20.0f);
    CHECK(space_warp_curve(1.3f) < space_warp_curve(0.7f) && space_warp_curve(1.3f) > 1.0f);

    /* A game: the stars fly much faster during the wave intro's warp than
     * in play, slower in a boss fight, and steadily fast in a bonus stage. */
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 61, DIFFICULTY_NORMAL);
    float t0 = w.space.travel;
    for (int t = 0; t < 54; t++) world_update(&w, &in, GAME_TICK_DT);   /* 0.9 s into the intro */
    float warp_dist = w.space.travel - t0;
    to_playing(&w, &in);
    for (int t = 0; t < GAME_TICK_RATE * 2; t++) world_update(&w, &in, GAME_TICK_DT);   /* settle */
    t0 = w.space.travel;
    for (int t = 0; t < 54; t++) world_update(&w, &in, GAME_TICK_DT);
    float cruise_dist = w.space.travel - t0;
    CHECK(warp_dist > 5.0f * cruise_dist && cruise_dist > 0.0f);
    CHECK(SDL_fabsf(w.space.speed - 1.0f) < 0.05f && w.space.mood == SPACE_PLAY);
    while (w.wave < 4) world_cheat_skip_wave(&w);   /* the first boss */
    for (int t = 0; t < GAME_TICK_RATE * 5; t++) world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.space.mood == SPACE_BOSS && w.space.speed < 0.7f);
    CHECK(app_music_for_world(&w) == MUSIC_BOSS);
    reach_bonus(&w, &in, 62);
    for (int t = 0; t < GAME_TICK_RATE * 2; t++) world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.space.mood == SPACE_BONUS && w.space.speed > 5.0f);
    CHECK(app_music_for_world(&w) == MUSIC_BONUS);   /* M12 stage 6: its own music */

    /* Visual only: the same game with and without looking at space plays out
     * the same (space has no random numbers of its own and the rules never
     * read it), so two runs match exactly. */
    static World a, b;
    start_game(&a, 63, DIFFICULTY_NORMAL);
    start_game(&b, 63, DIFFICULTY_NORMAL);
    b.space.travel = 123456.0f;   /* a different view... */
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        bot_input(&in, (Uint64)t);
        world_update(&a, &in, GAME_TICK_DT);
        world_update(&b, &in, GAME_TICK_DT);
    }
    CHECK(a.score == b.score && a.lives == b.lives && a.formation.alive_count == b.formation.alive_count);   /* ...the same game */

    /* M12 stage 3: the ship leans into turns and straightens out again, and
     * its exhaust follows the warp. */
    start_game(&w, 64, DIFFICULTY_NORMAL);
    to_playing(&w, &in);
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) { fake_input(&in, false, 1.0f); world_update(&w, &in, GAME_TICK_DT); }
    CHECK(w.player.bank > 0.8f);
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) { fake_input(&in, false, -1.0f); world_update(&w, &in, GAME_TICK_DT); }
    CHECK(w.player.bank < -0.8f);
    for (int t = 0; t < GAME_TICK_RATE; t++) { fake_input(&in, false, 0.0f); world_update(&w, &in, GAME_TICK_DT); }
    CHECK(SDL_fabsf(w.player.bank) < 0.05f);
    CHECK(w.player.thrust == w.space.speed);

    /* M12 stage 4: a boss burns more as it weakens, on its hull, and the
     * burning spots puff smoke (particles: visual only). */
    start_game(&w, 65, DIFFICULTY_NORMAL);
    while (w.wave < 4) world_cheat_skip_wave(&w);
    for (int t = 0; t < GAME_TICK_RATE * 5 && w.boss.state != BOSS_FIGHTING; t++) world_update(&w, &in, GAME_TICK_DT);
    Vec2 spots[4];
    CHECK(w.boss.state == BOSS_FIGHTING && boss_damage_spots(&w.boss, spots) == 0);   /* healthy: no fire */
    w.boss.hp = w.boss.max_hp * 7 / 10;
    CHECK(boss_damage_spots(&w.boss, spots) == 1);
    w.boss.phase = 3;
    int n = boss_damage_spots(&w.boss, spots);
    CHECK(n == 4);
    Vec2 hull = boss_type_info(w.boss.type)->hull_size;
    for (int k = 0; k < n; k++) {
        CHECK(SDL_fabsf(spots[k].x - w.boss.pos.x) <= hull.x * 0.5f && SDL_fabsf(spots[k].y - w.boss.pos.y) <= hull.y * 0.5f);
    }
    int smoke = 0;
    w.player.invuln_timer = 1e9f;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < PARTICLE_MAX; i++) smoke += (w.particles.items[i].alive && w.particles.items[i].kind == PARTICLE_SMOKE && w.particles.items[i].age < GAME_TICK_DT * 1.5f) ? 1 : 0;
    }
    CHECK(smoke >= 20);   /* ~11 puffs a second from each of 4 spots */

    /* Planets come by sector: every two waves a new one (M12 feedback),
     * set by the world from its wave number. */
    CHECK(w.space.sector == SDL_max(w.wave - 1, 0) / 2);

    /* The streamer is asked for the planet that's on screen, and the next;
     * after a sector change, also the one still leaving. */
    SpaceView v;
    space_init(&v);
    ArtId want[3];
    CHECK(space_planets_wanted(&v, want) == 0);   /* no sector yet: no planet */
    space_set_sector(&v, 0);
    CHECK(space_planets_wanted(&v, want) == 2);
    CHECK(want[0] >= ART_PLANET_GAS && want[0] <= ART_PLANET_VIOLET && want[1] != want[0]);
    ArtId first = want[0];
    v.travel = 500.0f;
    space_set_sector(&v, 0);                       /* same sector: nothing changes */
    CHECK(v.sector_start == 0.0f);
    space_set_sector(&v, 1);
    CHECK(v.prev_sector == 0 && v.sector_start > 0.0f);
    CHECK(space_planets_wanted(&v, want) == 3 && want[0] == first && want[1] != first);
    /* All seven planets turn up before any comes round again. */
    bool seen[ART_PLANET_COUNT] = { false };
    for (int k = 0; k < ART_PLANET_COUNT; k++) {
        space_set_sector(&v, k);
        space_planets_wanted(&v, want);
        int cur = (v.prev_sector >= 0) ? 1 : 0;   /* the current one comes after the leaving one */
        seen[want[cur] - ART_PLANET_GAS] = true;
    }
    for (int k = 0; k < ART_PLANET_COUNT; k++) CHECK(seen[k]);
    SpaceView m1 = space_menu_view(10.0f), m2 = space_menu_view(20.0f);
    CHECK(m2.travel > m1.travel && m1.mood == SPACE_CALM);
}

/* Walls/feature: wall tiers. The tier follows the wave number (or the
 * wave's own choice), each tier builds its walls and rules, and the World
 * uses them: one-way walls let the player's shots through but still stop
 * the invaders', Aegis walls stop the Warden's laser, blast holes shrink,
 * a better tier is announced, and broken cells turn into debris. */
static void test_wall_tiers(void)
{
    /* The automatic tier by wave number. */
    CHECK(wall_tier_for_wave(1) == WALL_GRID && wall_tier_for_wave(5) == WALL_GRID);
    CHECK(wall_tier_for_wave(6) == WALL_REINFORCED && wall_tier_for_wave(11) == WALL_REINFORCED);
    CHECK(wall_tier_for_wave(12) == WALL_PHASE && wall_tier_for_wave(17) == WALL_PHASE);
    CHECK(wall_tier_for_wave(18) == WALL_AEGIS && wall_tier_for_wave(60) == WALL_AEGIS);
    CHECK(wall_tier_from_key("phase") == WALL_PHASE && wall_tier_from_key("bogus") == WALL_TIER_COUNT);

    /* Every tier builds its walls inside the screen, tougher tiers have
     * tougher cells, and no tier is weaker in any rule than the one before. */
    static Barriers b;
    for (int t = WALL_GRID; t < WALL_TIER_COUNT; t++) {
        const WallTierInfo *info = wall_tier_info((WallTier)t);
        barriers_reset(&b, WORLD_BARRIER_Y, 2, (WallTier)t);
        CHECK(b.tier == (WallTier)t && b.wall_count == info->walls && b.wall_count <= BARRIER_MAX_WALLS);
        CHECK(b.max_hp == 2 + info->hp_bonus);
        CHECK(barriers_alive_count(&b) > 40 * b.wall_count);
        for (int w = 0; w < b.wall_count; w++) {
            float left = b.origin_x[w], right = b.origin_x[w] + (float)(b.cols[w] - 1) * BARRIER_STEP_X;
            CHECK(left > 0.0f && right < (float)GAME_WIDTH);
            if (w > 0) CHECK(left > b.origin_x[w - 1] + (float)(b.cols[w - 1] - 1) * BARRIER_STEP_X + 60.0f);   /* gaps to hide in */
        }
        if (t > WALL_GRID) {
            const WallTierInfo *prev = wall_tier_info((WallTier)(t - 1));
            CHECK(info->hp_bonus >= prev->hp_bonus && info->blast_scale <= prev->blast_scale);
            CHECK(info->march_scale <= prev->march_scale && (info->one_way || !prev->one_way));
        }
    }

    /* A shot from below damages the LOWEST cell it touches, one from above
     * the highest (it reached that one first). Column 7 of the Grid's first
     * wall is solid from row 0 to row 3. */
    barriers_reset(&b, WORLD_BARRIER_Y, 2, WALL_GRID);
    const BarrierSegment *top = &b.segments[0][0 * BARRIER_MAX_COLS + 7];
    const BarrierSegment *low = &b.segments[0][3 * BARRIER_MAX_COLS + 7];
    Vec2 tall = vec2(BULLET_HIT_W, (b.bottom - b.top) * 2.0f);   /* covers the whole column */
    CHECK(barriers_hit_box(&b, vec2(top->pos.x, WORLD_BARRIER_Y), tall, 0, true) == low);
    CHECK(barriers_hit_box(&b, vec2(top->pos.x, WORLD_BARRIER_Y), tall, 0, false) == top);
    CHECK(barriers_hit_box(&b, vec2(top->pos.x, WORLD_BARRIER_Y), tall, 1, true) == low && low->hp == 1);
    CHECK(barriers_hit_box(&b, vec2(10.0f, WORLD_BARRIER_Y), tall, 1, true) == NULL);   /* nothing at the screen edge */

    /* Blast holes: the same bomb takes fewer cells out of Aegis than Grid. */
    /* Both centred on row 2, column 6, inside rows 1-3 and columns 2-11,
     * which are solid in both shapes, so only the tier's blast_scale differs. */
    barriers_reset(&b, WORLD_BARRIER_Y, 2, WALL_GRID);
    int grid_hole = barriers_erase_circle(&b, b.segments[0][2 * BARRIER_MAX_COLS + 6].pos, 14.0f);
    CHECK(b.broken_count == grid_hole);   /* every broken cell is listed for debris */
    barriers_reset(&b, WORLD_BARRIER_Y, 2, WALL_AEGIS);
    int aegis_hole = barriers_erase_circle(&b, b.segments[0][2 * BARRIER_MAX_COLS + 6].pos, 14.0f);
    CHECK(grid_hole > 0 && aegis_hole > 0 && aegis_hole < grid_hole);

    /* Laser floor: on an Aegis wall it's the wall's top, in a gap the ground. */
    float mid = b.segments[1][2 * BARRIER_MAX_COLS + 10].pos.x;
    CHECK(barriers_top_at(&b, mid, 10.0f, WORLD_GROUND_Y) <= b.top + 1.0f);
    CHECK(barriers_top_at(&b, 5.0f, 10.0f, WORLD_GROUND_Y) == WORLD_GROUND_Y);

    /* One-way walls in play: under a Phase wall, the player's shot passes up
     * through it (no hit, no damage), while an invader's shot is stopped. */
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 21, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    barriers_reset(&w.barriers, WORLD_BARRIER_Y, 2, WALL_PHASE);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    bullet_pool_clear(&w.enemy_bullets);
    const BarrierSegment *phase_cell = &w.barriers.segments[1][3 * BARRIER_MAX_COLS + 5];
    CHECK(phase_cell->hp > 0);
    w.player.pos.x = w.player.prev_pos.x = phase_cell->pos.x;
    int cells = barriers_alive_count(&w.barriers);
    bool own_hit = false, passed = false;
    for (int t = 0; t < GAME_TICK_RATE && !passed; t++) {
        fake_input(&in, t == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        own_hit = own_hit || saw_event(&w, EVT_BARRIER_HIT, 0);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *s = &w.player_bullets.items[i];
            if (s->alive && s->pos.y < w.barriers.top - 20.0f) passed = true;
        }
    }
    CHECK(passed && !own_hit);
    CHECK(barriers_alive_count(&w.barriers) == cells);
    bullet_pool_clear(&w.player_bullets);   /* or our own shot, still climbing in the same lane, meets it */
    bullet_spawn(&w.enemy_bullets, vec2(phase_cell->pos.x, w.barriers.top - 60.0f), vec2(0.0f, 600.0f));
    bool blocked = false;
    for (int t = 0; t < GAME_TICK_RATE && !blocked; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        blocked = saw_event(&w, EVT_BARRIER_HIT, 1);
    }
    CHECK(blocked);

    /* Debris: cells broken this tick become particles on the next, and the
     * list empties. */
    int particles = particles_alive(&w.particles);
    int removed = barriers_erase_circle(&w.barriers, phase_cell->pos, 25.0f);
    CHECK(removed > 0 && w.barriers.broken_count == removed);
    fake_input(&in, false, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.barriers.broken_count == 0);
    CHECK(particles_alive(&w.particles) > particles);

    /* The tier rises with the waves, and the wave that brings a better one
     * announces it (once). Classic wave 6 is the first Reinforced wave. */
    start_game(&w, 22, DIFFICULTY_NORMAL);
    CHECK(w.barriers.tier == WALL_GRID && w.walls_upgraded == WALL_AUTO);   /* the first walls aren't news */
    bool announced = false;
    while (w.wave < 6) {
        world_cheat_skip_wave(&w);
        if (w.wave < 6) CHECK(w.walls_upgraded == WALL_AUTO);
        announced = announced || saw_event(&w, EVT_WALLS_UPGRADED, WALL_REINFORCED);
    }
    CHECK(w.barriers.tier == WALL_REINFORCED && w.walls_upgraded == WALL_REINFORCED && announced);
    world_cheat_skip_wave(&w);
    CHECK(w.barriers.tier == WALL_REINFORCED && w.walls_upgraded == WALL_AUTO);

    /* A Classic wave can choose its walls. */
    static WaveSet set;
    CHECK(wave_set_parse(&set, "[wave 1]\nrow = RRRR\nwalls = aegis\n[wave 2]\nrow = HHHH\n"));
    CHECK(set.waves[0].walls == WALL_AEGIS && set.waves[1].walls == WALL_AUTO);
}

/* Walls stage 2: layouts (count, size and a twist each), regrowing
 * CITADEL walls, sliding walls (SHIFTING COVER) and the intro naming a new
 * layout. */
static void test_wall_layouts(void)
{
    CHECK(wall_layout_from_key("citadel") == WALL_LAYOUT_CITADEL && wall_layout_from_key("bogus") == WALL_LAYOUT_COUNT);

    /* Every tier x layout: inside the screen with gaps to hide in, and about
     * as much wall as the tier's standard set-up (no layout is a giveaway
     * or a fortress). */
    static Barriers b;
    for (int t = WALL_GRID; t < WALL_TIER_COUNT; t++) {
        barriers_reset(&b, WORLD_BARRIER_Y, 2, (WallTier)t);
        const int standard = barriers_alive_count(&b);
        for (int l = 0; l < WALL_LAYOUT_COUNT; l++) {
            const WallLayoutInfo *lay = wall_layout_info((WallLayout)l);
            barriers_build(&b, WORLD_BARRIER_Y, 2, (WallTier)t, (WallLayout)l, false);
            CHECK(b.layout == (WallLayout)l && b.tier == (WallTier)t);
            CHECK(b.wall_count == (lay->walls > 0 ? lay->walls : wall_tier_info((WallTier)t)->walls));
            CHECK(b.max_hp == 2 + wall_tier_info((WallTier)t)->hp_bonus + lay->hp_bonus);
            int cells = barriers_alive_count(&b);
            CHECK(cells * 4 >= standard * 3 && cells * 2 <= standard * 3);   /* 0.75x .. 1.5x */
            for (int w = 0; w < b.wall_count; w++) {
                float left = b.origin_x[w], right = b.origin_x[w] + (float)(b.cols[w] - 1) * BARRIER_STEP_X;
                CHECK(b.cols[w] > 0 && b.cols[w] <= BARRIER_MAX_COLS);
                CHECK(left > 0.0f && right < (float)GAME_WIDTH);
                if (w > 0) CHECK(left > b.origin_x[w - 1] + (float)(b.cols[w - 1] - 1) * BARRIER_STEP_X + 60.0f);
            }
        }
    }

    /* BULWARK: the same blast takes fewer cells out than the tier's
     * standard wall (row 2, column 6 is solid in both). */
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, false);
    int standard_hole = barriers_erase_circle(&b, b.segments[0][2 * BARRIER_MAX_COLS + 6].pos, 20.0f);
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_BULWARK, false);
    int bulwark_hole = barriers_erase_circle(&b, b.segments[0][2 * BARRIER_MAX_COLS + 6].pos, 20.0f);
    CHECK(standard_hole > 0 && bulwark_hole > 0 && bulwark_hole < standard_hole);

    /* CITADEL: a hole grows back one cell per wall every regen_time, only
     * where the shape had a cell, and never on other layouts. */
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_CITADEL, false);
    const int full = barriers_alive_count(&b);
    int hole = barriers_erase_circle(&b, b.segments[1][2 * BARRIER_MAX_COLS + 10].pos, 30.0f);
    CHECK(hole > 3);
    for (int t = 0; t < (int)(b.regen_time * (float)GAME_TICK_RATE) + 1; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(barriers_alive_count(&b) == full - hole + 1);   /* one cell, in the only wall with a hole */
    for (int t = 0; t < GAME_TICK_RATE * 120; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(barriers_alive_count(&b) == full);              /* healed, and nothing grew outside the shape */
    for (int w = 0; w < b.wall_count; w++) {
        for (int i = 0; i < BARRIER_CELLS; i++) CHECK((b.segments[w][i].hp > 0) == b.solid[w][i]);
    }
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_OUTPOSTS, false);
    hole = barriers_erase_circle(&b, b.segments[1][2 * BARRIER_MAX_COLS + 4].pos, 20.0f);
    const int holed = barriers_alive_count(&b);
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(hole > 0 && barriers_alive_count(&b) == holed);   /* OUTPOSTS never heal */

    /* Sliding walls: the whole row moves together (cells, origins and the
     * hit tests with it), stays on screen through a whole swing, and a
     * standing wall never moves. */
    for (int l = 0; l < WALL_LAYOUT_COUNT; l++) {
        barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_AEGIS, (WallLayout)l, true);
        CHECK(b.moving && b.shift_amp > 50.0f && b.shift_amp <= BARRIER_SHIFT_AMP);
        const Vec2 start = b.segments[0][2 * BARRIER_MAX_COLS + 4].pos;
        const float gap = b.origin_x[b.wall_count - 1] - b.origin_x[0];
        float lo = 0.0f, hi = 0.0f;
        for (int t = 0; t < (int)(BARRIER_SHIFT_PERIOD * (float)GAME_TICK_RATE); t++) {
            barriers_update(&b, GAME_TICK_DT);
            const int last = b.wall_count - 1;
            CHECK(b.origin_x[0] - BARRIER_SEG_W * 0.5f >= BARRIER_SHIFT_MARGIN - 0.5f);
            CHECK(b.origin_x[last] + (float)(b.cols[last] - 1) * BARRIER_STEP_X + BARRIER_SEG_W * 0.5f <= (float)GAME_WIDTH - BARRIER_SHIFT_MARGIN + 0.5f);
            CHECK(SDL_fabsf((b.origin_x[last] - b.origin_x[0]) - gap) < 0.01f);   /* together: the gaps keep their size */
            CHECK(SDL_fabsf(b.shift - b.shift_prev) < 2.0f);                     /* a glide, never a jump */
            lo = SDL_min(lo, b.shift);
            hi = SDL_max(hi, b.shift);
        }
        CHECK(hi > b.shift_amp * 0.98f && lo < -b.shift_amp * 0.98f);
        CHECK(SDL_fabsf(b.segments[0][2 * BARRIER_MAX_COLS + 4].pos.x - (start.x + b.shift)) < 0.01f);   /* the cells moved too */
    }
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, true);
    for (int t = 0; t < (int)(BARRIER_SHIFT_PERIOD * 0.25f * (float)GAME_TICK_RATE); t++) barriers_update(&b, GAME_TICK_DT);
    const BarrierSegment *moved = &b.segments[0][2 * BARRIER_MAX_COLS + 6];
    CHECK(b.shift > b.shift_amp * 0.95f);
    CHECK(barriers_hit_box(&b, moved->pos, vec2(4.0f, 4.0f), 0, true) == moved);   /* found where it is now */
    CHECK(barriers_cover_x(&b, moved->pos.x) && !barriers_cover_x(&b, moved->pos.x - b.shift - 13.0f * BARRIER_STEP_X));
    /* REPAIR puts rebuilt walls back where they were in the swing. */
    float swing = b.move_time, where = b.origin_x[0];
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, true);
    barriers_set_move_time(&b, swing);
    CHECK(SDL_fabsf(b.origin_x[0] - where) < 0.01f && b.shift == b.shift_prev);
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, false);
    where = b.origin_x[0];
    for (int t = 0; t < GAME_TICK_RATE * 3; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(!b.moving && b.origin_x[0] == where);

    /* In play: Classic's wave keys reach the walls, and the intro names a
     * new layout (not on the first walls of a game). */
    static WaveSet set;
    CHECK(wave_set_parse(&set, "[wave 1]\nrow = RRRR\n[wave 2]\nrow = HHHH\nlayout = citadel\nmodifiers = shifting\n"
                               "[wave 3]\nrow = HHHH\nlayout = citadel\n"));
    CHECK(set.waves[1].layout == WALL_LAYOUT_CITADEL && (set.waves[1].modifiers & WAVE_MOD_SHIFT));
    CHECK(set.waves[0].layout == WALL_LAYOUT_STANDARD && set.waves[0].modifiers == 0);
    static World w;
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 5, .classic = &set };
    world_start(&w, &setup);
    CHECK(w.barriers.layout == WALL_LAYOUT_STANDARD && !w.barriers.moving && !w.walls_new_layout);
    world_cheat_skip_wave(&w);
    CHECK(w.wave == 2 && w.barriers.layout == WALL_LAYOUT_CITADEL && w.barriers.moving && w.walls_new_layout);
    world_cheat_skip_wave(&w);
    CHECK(w.wave == 3 && w.barriers.layout == WALL_LAYOUT_CITADEL && !w.barriers.moving && !w.walls_new_layout);

    /* The shipped Classic waves use them on a few late waves. */
    int shifting = 0, layouts = 0;
    for (int i = 0; i < g_classic.count; i++) {
        shifting += (g_classic.waves[i].modifiers & WAVE_MOD_SHIFT) ? 1 : 0;
        layouts  += (g_classic.waves[i].layout != WALL_LAYOUT_STANDARD) ? 1 : 0;
    }
    CHECK(shifting >= 2 && layouts >= 3);
}

int main(void)
{
    printf("test_world\n");
    char path[1024];
    if (!asset_path(path, sizeof path, "data/waves/classic.txt") || !wave_set_load(&g_classic, path)) {
        printf("can't load the Classic waves\n");
        return 1;
    }
    test_bullet_pool();
    test_particle_pool();
    test_full_session();
    test_determinism();
    test_fire_needs_presses();
    test_accessibility();
    test_demo_bot();
    test_living_formations();
    test_fly_in();
    test_m11_enemies();
    test_bonus_stage();
    test_wave_events();
    test_phase_rules();
    test_ships();
    test_space();
    test_campaign_balance();
    test_juice();
    test_difficulty();
    test_new_enemies();
    test_late_waves();
    test_cheats();
    test_hazards();
    test_barriers();
    test_wall_tiers();
    test_wall_layouts();
    test_boss();
    test_progression();
    test_walls_on_restart();
    test_backgrounds();
    test_music_intensity();
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
