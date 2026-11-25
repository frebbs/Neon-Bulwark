/* =============================================================================
 * tests/test_wavegen.c: the wave data (Classic file reader) and the
 * procedural generator (Endless / Daily), headless
 *
 * The generator is a pure function of (seed, wave, difficulty), so most of
 * these tests just build lots of waves and check rules that must hold for
 * every one of them: same seed = same waves, only unlocked enemy types, a
 * boss every 4th wave, budgets that grow, shapes that vary.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/wave.h"
#include "game/wavegen.h"

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                  \
        }                                                                  \
    } while (0)

/* Average budget cost per enemy of a formation wave. */
static float average_cost(const WaveDef *def)
{
    int total = 0, n = 0;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        for (int c = 0; c < FORMATION_COLS; c++) {
            if (def->cells[r][c] == WAVE_EMPTY) continue;
            total += wavegen_cost(def->cells[r][c]);
            n++;
        }
    }
    return n > 0 ? (float)total / (float)n : 0.0f;
}

static bool wave_has(const WaveDef *def, EnemyType type)
{
    for (int r = 0; r < FORMATION_ROWS; r++) {
        for (int c = 0; c < FORMATION_COLS; c++) {
            if (def->cells[r][c] == type) return true;
        }
    }
    return false;
}

static void test_generator_rules(void)
{
    int smaller_shapes = 0;
    for (Uint64 seed = 1; seed <= 200; seed++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            for (int wave = 1; wave <= 24; wave++) {
                WaveDef def;
                wavegen_build(&def, seed * 7919u, wave, (Difficulty)d);

                /* Every 4th wave is a boss; boss waves have an empty grid. */
                CHECK((def.kind == WAVE_BOSS) == (wave % BOSS_WAVE_EVERY == 0));
                if (def.kind == WAVE_BOSS) {
                    CHECK(wave_enemy_count(&def) == 0);
                    continue;
                }
                int n = wave_enemy_count(&def);
                CHECK(n >= 20 && n <= FORMATION_MAX);   /* no shape is tiny */
                if (n < FORMATION_MAX) smaller_shapes++;
                if (wave == 1) CHECK(n == FORMATION_MAX);   /* an easy, full first wave */

                /* Only real grid types, and only ones unlocked by this wave. */
                for (int r = 0; r < FORMATION_ROWS; r++) {
                    for (int c = 0; c < FORMATION_COLS; c++) {
                        EnemyType t = def.cells[r][c];
                        if (t == WAVE_EMPTY) continue;
                        CHECK(t >= 0 && t < ENEMY_TYPE_COUNT && t != ENEMY_SPLITLING);
                        CHECK(wavegen_unlock_wave(t) <= wave);
                    }
                }
                /* A type is always in on the wave it unlocks. */
                const EnemyType news[] = { ENEMY_DIVER, ENEMY_SHIELDED, ENEMY_SPLITTER, ENEMY_GUNNER };
                for (int i = 0; i < 4; i++) {
                    if (wavegen_unlock_wave(news[i]) == wave) CHECK(wave_has(&def, news[i]));
                }
            }
        }
    }
    CHECK(smaller_shapes > 1000);   /* shapes really do vary */
    printf("  %d generated formation waves used a shape smaller than the full grid\n", smaller_shapes);
}

static void test_generator_determinism(void)
{
    /* Same inputs, same wave: byte for byte. memcmp compares raw memory;
     * safe here because both structs were fully written by wavegen_build. */
    int differ = 0;
    for (int wave = 1; wave <= 30; wave++) {
        WaveDef a, b, c;
        wavegen_build(&a, 123456789u, wave, DIFFICULTY_HARD);
        wavegen_build(&b, 123456789u, wave, DIFFICULTY_HARD);
        wavegen_build(&c, 987654321u, wave, DIFFICULTY_HARD);
        CHECK(memcmp(&a, &b, sizeof a) == 0);
        if (memcmp(&a, &c, sizeof a) != 0) differ++;
    }
    CHECK(differ >= 15);   /* another seed gives (mostly) other waves */

    /* Daily seeds: the same date, the same seed; other dates, other seeds. */
    CHECK(wavegen_daily_seed(2026, 11, 25) == wavegen_daily_seed(2026, 11, 25));
    CHECK(wavegen_daily_seed(2026, 11, 25) != wavegen_daily_seed(2026, 11, 26));
    CHECK(wavegen_daily_seed(2026, 11, 25) != wavegen_daily_seed(2027, 11, 25));
}

static void test_generator_budget(void)
{
    /* Later waves and harder difficulties buy tougher enemies on average. */
    float early = 0.0f, late = 0.0f, by_difficulty[DIFFICULTY_COUNT] = { 0 };
    int samples = 0;
    for (Uint64 seed = 1; seed <= 300; seed++) {
        WaveDef def;
        wavegen_build(&def, seed, 2, DIFFICULTY_NORMAL);
        early += average_cost(&def);
        wavegen_build(&def, seed, 15, DIFFICULTY_NORMAL);
        late += average_cost(&def);
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            wavegen_build(&def, seed, 7, (Difficulty)d);
            by_difficulty[d] += average_cost(&def);
        }
        samples++;
    }
    printf("  average enemy cost: wave 2 %.2f, wave 15 %.2f; wave 7 by difficulty %.2f %.2f %.2f %.2f\n",
           (double)(early / (float)samples), (double)(late / (float)samples),
           (double)(by_difficulty[0] / (float)samples), (double)(by_difficulty[1] / (float)samples),
           (double)(by_difficulty[2] / (float)samples), (double)(by_difficulty[3] / (float)samples));
    CHECK(late > early * 1.5f);
    for (int d = 1; d < DIFFICULTY_COUNT; d++) CHECK(by_difficulty[d] > by_difficulty[d - 1]);
}

static void test_wave_file(void)
{
    WaveSet set;

    /* A small valid file: rows, '.' cells, a short row, a boss, a loop. */
    CHECK(wave_set_parse(&set,
        "# comment\n"
        "[wave 1]\nrow = RHSDOXG...\nrow = RR\n"
        "[wave 2]\nboss = warden\n"
        "[wave 3]\nrow = ..........\nrow = GGGGGGGGGG\n"
        "[loop]\nfrom = 2\n"));
    CHECK(set.count == 3 && set.loop_from == 2);
    const WaveDef *w1 = wave_set_get(&set, 1);
    CHECK(w1->kind == WAVE_FORMATION);
    CHECK(w1->cells[0][0] == ENEMY_RAY && w1->cells[0][1] == ENEMY_HEX && w1->cells[0][2] == ENEMY_SHARD);
    CHECK(w1->cells[0][3] == ENEMY_DIVER && w1->cells[0][4] == ENEMY_SHIELDED);
    CHECK(w1->cells[0][5] == ENEMY_SPLITTER && w1->cells[0][6] == ENEMY_GUNNER);
    CHECK(w1->cells[0][7] == WAVE_EMPTY && w1->cells[1][2] == WAVE_EMPTY);   /* '.' and a short row */
    CHECK(w1->cells[4][9] == WAVE_EMPTY);                                     /* rows never given */
    CHECK(wave_enemy_count(w1) == 9);
    CHECK(wave_set_get(&set, 2)->kind == WAVE_BOSS);
    CHECK(wave_enemy_count(wave_set_get(&set, 3)) == 10);
    /* Past the end, waves 2..3 repeat: 4 -> 2, 5 -> 3, 6 -> 2. */
    CHECK(wave_set_get(&set, 4) == wave_set_get(&set, 2));
    CHECK(wave_set_get(&set, 5) == wave_set_get(&set, 3));
    CHECK(wave_set_get(&set, 6) == wave_set_get(&set, 2));
    CHECK(wave_set_get(&set, 0) == wave_set_get(&set, 1));   /* nonsense numbers are clamped */

    /* Broken files are rejected and leave the set empty. */
    CHECK(!wave_set_parse(&set, ""));                                       /* no waves */
    CHECK(set.count == 0 && wave_set_get(&set, 1) == NULL);
    CHECK(!wave_set_parse(&set, "[wave 1]\nrow = R\n[wave 3]\nrow = R\n")); /* gap in the numbers */
    CHECK(!wave_set_parse(&set, "[wave 1]\nrow = ....\n"));                  /* no enemies */
    CHECK(!wave_set_parse(&set, "[wave 1]\nrow = R\n[loop]\nfrom = 5\n"));  /* loop outside */
    /* No [loop]: the whole list repeats. */
    CHECK(wave_set_parse(&set, "[wave 1]\nrow = R\n[wave 2]\nrow = H\n"));
    CHECK(wave_set_get(&set, 3) == wave_set_get(&set, 1));
}

/* Fakes one tick of input (as in test_world.c). */
static void fake_input(Input *in, bool fire, float move_x)
{
    for (int a = 0; a < ACTION_COUNT; a++) in->was_down[a] = in->down[a];
    in->down[ACTION_FIRE] = fire;
    for (int a = 0; a < ACTION_COUNT; a++) in->pressed[a] = in->down[a] && !in->was_down[a];
    in->move_x = move_x;
}

static void test_world_modes(void)
{
    static World w;   /* static: the World is big */
    Input in;
    memset(&in, 0, sizeof in);

    /* Endless: the formation is exactly the generated wave, and two games
     * with different seeds get different waves. */
    GameSetup setup = { .mode = MODE_ENDLESS, .difficulty = DIFFICULTY_NORMAL, .seed = 1 };
    world_start(&w, &setup);
    CHECK(w.mode == MODE_ENDLESS);
    CHECK(w.formation.alive_count == wave_enemy_count(&w.wave_def));
    Uint64 first_seed = w.wave_seed;

    /* Skip through 12 waves: every wave's formation matches its WaveDef,
     * and waves 4, 8, 12 are bosses with tiers 1, 2, 3. */
    for (int k = 0; k < 11; k++) {
        world_cheat_skip_wave(&w);
        if (w.wave % 4 == 0) {
            CHECK(boss_active(&w.boss) && w.boss.tier == w.wave / 4);
            CHECK(w.formation.alive_count == 0);
        } else {
            CHECK(w.formation.alive_count == wave_enemy_count(&w.wave_def));
            CHECK(w.formation.grid_count == w.formation.alive_count);
        }
    }

    /* "Play again" after a game over: Endless picks a new generator seed... */
    w.phase = PHASE_GAME_OVER;
    w.phase_time = 10.0f;
    fake_input(&in, true, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.wave == 1 && w.phase == PHASE_WAVE_INTRO);
    CHECK(w.wave_seed != first_seed);

    /* ...Daily replays the same run (same seed, same first wave). */
    setup.mode = MODE_DAILY;
    setup.seed = wavegen_daily_seed(2026, 11, 25);
    world_start(&w, &setup);
    Uint64 daily = w.wave_seed;
    WaveDef wave1 = w.wave_def;
    world_cheat_skip_wave(&w);
    w.phase = PHASE_GAME_OVER;
    w.phase_time = 10.0f;
    fake_input(&in, false, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    fake_input(&in, true, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.wave == 1 && w.wave_seed == daily);
    CHECK(memcmp(&w.wave_def, &wave1, sizeof wave1) == 0);

    /* Classic with no wave list (file missing) still works: it falls back
     * to generated waves instead of crashing. */
    setup = (GameSetup){ .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_EASY, .seed = 5, .classic = NULL };
    world_start(&w, &setup);
    CHECK(w.formation.alive_count == FORMATION_MAX);   /* generated wave 1 is a full grid */
    WaveSet empty;
    memset(&empty, 0, sizeof empty);
    setup.classic = &empty;
    world_start(&w, &setup);
    CHECK(w.formation.alive_count == FORMATION_MAX);
}

/* A bot plays Endless on every difficulty, skipping ahead through the
 * waves: enemy counts must always match the events, nothing dropped. */
static void test_endless_sessions(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    int waves_seen = 0;
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        GameSetup setup = { .mode = MODE_ENDLESS, .difficulty = (Difficulty)d,
                            .seed = 1000u + (Uint64)d, .infinite_lives = true };
        world_start(&w, &setup);
        for (int wave = 1; wave <= 14; wave++) {
            for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 15; t++) {
                int alive_before = w.formation.alive_count;
                bool fire = (t % 12) < 2;
                float move = ((t / 150) % 2 == 0) ? 1.0f : -1.0f;
                fake_input(&in, fire, move);
                world_update(&w, &in, GAME_TICK_DT);
                int delta = 0;
                bool restarted = false;
                for (int i = 0; i < w.events.count; i++) {
                    EventType ty = w.events.items[i].type;
                    if (ty == EVT_ENEMY_SPAWNED) delta++;
                    if (ty == EVT_ENEMY_KILLED || ty == EVT_ENEMY_ESCAPED) delta--;
                    if (ty == EVT_WAVE_STARTED) restarted = true;
                }
                if (!restarted) CHECK(w.formation.alive_count - alive_before == delta);
                CHECK(w.events.dropped == 0);
                CHECK(w.phase != PHASE_GAME_OVER);   /* infinite lives */
            }
            waves_seen++;
            world_cheat_skip_wave(&w);
        }
    }
    printf("  bot played %d Endless waves\n", waves_seen);
}

int main(void)
{
    printf("test_wavegen\n");
    test_generator_rules();
    test_generator_determinism();
    test_generator_budget();
    test_wave_file();
    test_world_modes();
    test_endless_sessions();
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
