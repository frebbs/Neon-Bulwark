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

static int g_failures = 0;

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
    world_init(&w, 12345, DIFFICULTY_NORMAL);

    CHECK(w.phase == PHASE_WAVE_INTRO);
    CHECK(w.lives == NORMAL_LIVES);
    CHECK(w.formation.alive_count == FORMATION_MAX);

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
        int tick_kills = 0, tick_points = 0;
        bool wave_started = false, game_started = false;
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_ENEMY_KILLED)  tick_kills++;
            if (e->type == EVT_SCORE_CHANGED) tick_points += e->value;
            if (e->type == EVT_WAVE_STARTED)  wave_started = true;
            if (e->type == EVT_GAME_STARTED)  game_started = true;
            if (e->type == EVT_GAME_OVER)     game_overs++;
            if (e->type == EVT_WAVE_CLEARED) {
                waves_cleared++;
                CHECK(e->wave == w.wave - 1);   /* reported before the next wave began */
            }
        }
        kills += tick_kills;
        if (!wave_started) {
            CHECK(alive_before - w.formation.alive_count == tick_kills);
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
        CHECK(w.lives >= 0 && w.lives <= NORMAL_LIVES);
        CHECK(w.formation.alive_count >= 0 && w.formation.alive_count <= FORMATION_MAX);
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
    world_init(&a, 777, DIFFICULTY_NORMAL);
    world_init(&b, 777, DIFFICULTY_NORMAL);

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
    world_init(&w, 1, DIFFICULTY_NORMAL);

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

static void test_juice(void)
{
    World w;
    Input in;
    memset(&in, 0, sizeof in);
    world_init(&w, 99, DIFFICULTY_NORMAL);
    /* world_init reports the new game and wave 1. */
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
        world_init(&w, 4242, (Difficulty)d);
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

int main(void)
{
    printf("test_world\n");
    test_bullet_pool();
    test_particle_pool();
    test_full_session();
    test_determinism();
    test_fire_needs_presses();
    test_juice();
    test_difficulty();
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
