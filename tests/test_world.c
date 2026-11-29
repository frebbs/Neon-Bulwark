/* =============================================================================
 * tests/test_world.c: headless tests of the core game rules: whole sessions, determinism, pools, input,
 * accessibility, the demo bot, balance, difficulty, cheats, progression,
 * phase rules, music, backgrounds, ships and the space view
 *
 * No window, no GPU: the World is driven by hand-made Input (test_common.h).
 * Run with:  ctest --test-dir build   (or the test target in CLion)
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/demo_bot.h"
#include "game/pickup.h"
#include "game/world_internal.h"   /* world_enemy_destroyed (M11 Elite drop test) */
#include "core/paths.h"
#include "core/tuning.h"   /* tune.bullet_offscreen_margin */
#include "core/app.h"   /* app_music_for_world (M12) */
#include "common.h"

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
        CHECK(w.shake.trauma >= 0.0f && w.shake.trauma <= 1.0f);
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
    shots2d_clear(&pool);
    CHECK(shots2d_count(&pool) == 0);

    /* Fill every slot; the next spawn must fail with NULL. */
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        CHECK(bullet_spawn(&pool, vec2(100.0f, 500.0f), vec2(0.0f, -100.0f)) != NULL);
    }
    CHECK(bullet_spawn(&pool, vec2(0.0f, 0.0f), vec2(0.0f, 0.0f)) == NULL);
    CHECK(shots2d_count(&pool) == BULLET_POOL_SIZE);

    /* Fly them off the top of the screen; all slots become free again. */
    for (int t = 0; t < 600; t++) {
        shots2d_update(&pool, GAME_TICK_DT, vec2((float)GAME_WIDTH, (float)GAME_HEIGHT), tune.bullet_offscreen_margin);
    }
    CHECK(shots2d_count(&pool) == 0);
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
    CHECK(shots2d_count(&w.player_bullets) <= 1);

    /* Mashing fire every other tick: never more than 3 shots in flight. */
    for (int t = 0; t < GAME_TICK_RATE * 2; t++) {
        fake_input(&in, (t % 2) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        CHECK(shots2d_count(&w.player_bullets) <= 3);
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
        CHECK(shots2d_count(&w.player_bullets) <= 3);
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

#define CAMPAIGN_RUNS 5   /* games per wave (M11 stage 4: 5, up from 3, to steady the average) */

static void test_campaign_balance(void)
{
    /* The bot is random, and one game can be lucky or unlucky: each wave is
     * played CAMPAIGN_RUNS times with different bot seeds, and the rules look at
     * the average (stage 3 found a single seed hid a wave that could not
     * be cleared). */
    int total_hits = 0, total_bombs = 0, total_drops = 0, slowest = 0, worst = 0, waves = 0;
    float worst_wave = 0.0f;   /* the highest average hits of one wave */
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
        worst_wave = SDL_max(worst_wave, (float)hits / CAMPAIGN_RUNS);
        slowest = SDL_max(slowest, secs / CAMPAIGN_RUNS);
    }
    printf("  campaign: %d waves, average %.1f hits (worst run %d, worst wave %.1f), slowest %d s, %.1f drops, %.1f smart bombs\n",
           waves, (double)total_hits / CAMPAIGN_RUNS, worst, (double)worst_wave, slowest, (double)total_drops / CAMPAIGN_RUNS, (double)total_bombs / CAMPAIGN_RUNS);
    /* Guard rails, from the M11 stage 3 tuning (about 20-27 hits a
     * campaign, about 17 bombs): a change that makes the campaign much
     * harder, or starves the smart bombs, shows up here. The worst wave is
     * judged by its AVERAGE over the runs (M15 review): the single worst
     * run swung from 6 to 11 hits on any change to the random draws, even
     * a medal chance, which is noise, not difficulty. */
    CHECK(total_hits <= 35 * CAMPAIGN_RUNS && worst_wave <= 5.0f);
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
    /* It aims: few shots fly off the top unhit (it leads moving targets;
     * about 12% today, the limit 20% so a retune of the enemies' speeds
     * doesn't trip it: M15 review), and it never fires into its own walls. */
    CHECK(total_shots > 0 && total_miss * 100 <= total_shots * 20);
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
        const CellWallCell *seg = &v.barriers.cw.cells[0][2 * CELLWALL_MAX_COLS + 7];   /* row 2 (solid), middle */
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
    w.shake.trauma = 1.0f;
    for (int i = 0; i < GAME_TICK_RATE; i++) {
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.shake.trauma == 0.0f);
}

/* Difficulty profiles: harder levels are harder in every respect, and a
 * session on each level runs without breaking any invariant. */
static void test_difficulty(void)
{
    for (int d = 1; d < DIFFICULTY_COUNT; d++) {
        const BulwarkDifficulty *easier = bulwark_difficulty((Difficulty)(d - 1));
        const BulwarkDifficulty *harder = bulwark_difficulty((Difficulty)d);
        CHECK(harder->enemy_speed        > easier->enemy_speed);
        CHECK(harder->enemy_fire_rate    > easier->enemy_fire_rate);
        CHECK(harder->enemy_bullet_speed > easier->enemy_bullet_speed);
        CHECK(harder->lives             <= easier->lives);
        CHECK(harder->score_multiplier   > easier->score_multiplier);
    }
    /* Out-of-range values fall back to Normal instead of reading past the table. */
    CHECK(bulwark_difficulty((Difficulty)99) == bulwark_difficulty(DIFFICULTY_NORMAL));

    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        const BulwarkDifficulty *p = bulwark_difficulty((Difficulty)d);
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
            const BulwarkDifficulty *pr = bulwark_difficulty((Difficulty)d);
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
    shots2d_clear(&w.enemy_bullets);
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
            shots2d_count(&w.enemy_bullets) > 0) bad_shots++;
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
        shots2d_clear(&w.player_bullets);
        fake_input(&in, true, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        shots[s] = shots2d_count(&w.player_bullets);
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
    shots2d_clear(&w.player_bullets);
    w.player.fire_cooldown = 0.0f;
    fake_input(&in, true, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(shots2d_count(&w.player_bullets) == 2 * weapon_level(WEAPON_RAPID, 1)->shots);
    player_give_weapon(&w.player, WEAPON_SPREAD);   /* replaces rapid fire: a spread at level 1 */
    shots2d_clear(&w.player_bullets);
    w.player.fire_cooldown = 0.0f;
    fake_input(&in, false, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    fake_input(&in, true, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(shots2d_count(&w.player_bullets) == 2 * weapon_level(WEAPON_SPREAD, 1)->shots);
    int may_miss = 0;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) may_miss += (w.player_bullets.items[i].alive && (w.player_bullets.items[i].flags & BULLET_COUNTS_MISS)) ? 1 : 0;
    CHECK(may_miss == 1);   /* one press, one possible miss */
    player_init(&w.player, SHIP_JUGGERNAUT);
    powerups_apply_upgrades(&w);
    w.player.invuln_timer = 1e9f;
    /* Twin shots fill up to twice the basic gun's limit, never more. */
    shots2d_clear(&w.player_bullets);
    w.player.invuln_timer = 1e9f;
    int most = 0;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        w.player.fire_cooldown = 0.0f;   /* so only the on-screen limit holds it back */
        fake_input(&in, (t % 2) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        most = SDL_max(most, shots2d_count(&w.player_bullets));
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

int main(void)
{
    printf("test_world\n");
    if (!test_load_classic()) return 1;
    test_bullet_pool();
    test_particle_pool();
    test_full_session();
    test_determinism();
    test_fire_needs_presses();
    test_accessibility();
    test_demo_bot();
    test_phase_rules();
    test_ships();
    test_space();
    test_campaign_balance();
    test_juice();
    test_difficulty();
    test_cheats();
    test_progression();
    test_backgrounds();
    test_music_intensity();
    return test_finish();
}
