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
    int smaller_shapes = 0, moving_waves = 0, mixed_waves = 0, wide_cells = 0;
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
                if (wave == 1) CHECK(n == 50);   /* an easy, full first wave: the classic 10 x 5 (M11) */
                if (wave <= 2) {                  /* the first waves march the classic way (M11) */
                    for (int r = 0; r < FORMATION_ROWS; r++) CHECK(def.row_move[r] == ROW_GRID);
                }
                for (int r = 0; r < FORMATION_ROWS; r++) {   /* sliding rows: a direction and a sane speed */
                    if (def.row_move[r] == ROW_SLIDE) CHECK(SDL_fabsf(def.row_speed[r]) >= 1.0f && SDL_fabsf(def.row_speed[r]) <= 1.5f);
                    if (def.row_move[r] != ROW_SLIDE) CHECK(def.row_speed[r] == 0.0f);
                }
                if (wave >= 10) {   /* the grid grows: later waves use more than 10 columns */
                    for (int r = 0; r < FORMATION_ROWS; r++) {
                        for (int c = 10; c < FORMATION_COLS; c++) wide_cells += def.cells[r][c] != WAVE_EMPTY;
                    }
                }
                bool moving = false, mixed = false;
                for (int r = 0; r < FORMATION_ROWS; r++) {
                    moving = moving || def.row_move[r] != ROW_GRID;
                    EnemyType first = WAVE_EMPTY;
                    for (int c = 0; c < FORMATION_COLS; c++) {
                        EnemyType t = def.cells[r][c];
                        if (t == WAVE_EMPTY) continue;
                        if (first == WAVE_EMPTY) first = t;
                        else if (t != first) mixed = true;
                    }
                }
                moving_waves += moving;
                mixed_waves  += mixed;

                /* Only real grid types, and only ones unlocked by this wave. */
                for (int r = 0; r < FORMATION_ROWS; r++) {
                    for (int c = 0; c < FORMATION_COLS; c++) {
                        EnemyType t = def.cells[r][c];
                        if (t == WAVE_EMPTY) continue;
                        CHECK(t >= 0 && t < ENEMY_TYPE_COUNT && t != ENEMY_SPLITLING && t != ENEMY_DRONE);
                        CHECK(wavegen_unlock_wave(t) <= wave);
                    }
                }
                /* A type is always in on the wave it unlocks. */
                const EnemyType news[] = { ENEMY_DIVER, ENEMY_SHIELDED, ENEMY_SPLITTER, ENEMY_GUNNER,
                                           ENEMY_ESCORT, ENEMY_TELEPORTER, ENEMY_KAMIKAZE, ENEMY_ELITE };
                for (int i = 0; i < (int)(sizeof news / sizeof news[0]); i++) {
                    if (wavegen_unlock_wave(news[i]) == wave) CHECK(wave_has(&def, news[i]));
                }
            }
        }
    }
    CHECK(smaller_shapes > 1000);   /* shapes really do vary */
    CHECK(moving_waves > 2000);     /* M11: sliding / weaving rows are common later on */
    CHECK(mixed_waves > 1000);      /* M11: mixed rows too */
    CHECK(wide_cells > 0);          /* M11: the grid grows past 10 columns */
    printf("  %d generated formation waves used a shape smaller than the full grid; %d had moving rows, %d mixed rows\n",
           smaller_shapes, moving_waves, mixed_waves);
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
    CHECK(w1->cells[0][7] == WAVE_EMPTY);                                     /* '.' */
    /* M11: a short row is centred under the widest (7 wide: "RR" moves 2 right). */
    CHECK(w1->cells[1][0] == WAVE_EMPTY && w1->cells[1][2] == ENEMY_RAY && w1->cells[1][3] == ENEMY_RAY);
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
    /* M13: every event carries the mode (the Daily achievements filter on it). */
    CHECK(w.events.count > 0 && w.events.items[0].mode == MODE_DAILY);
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
    CHECK(w.formation.alive_count == 50);   /* generated wave 1 is a full 10 x 5 grid */
    WaveSet empty;
    memset(&empty, 0, sizeof empty);
    setup.classic = &empty;
    world_start(&w, &setup);
    CHECK(w.formation.alive_count == 50);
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

/* ---------------------------------------------------------------------------
 * Stage 2: modifiers and boss variants
 * --------------------------------------------------------------------------- */

static void test_generator_modifiers(void)
{
    int modified = 0, doubles = 0, formation_waves = 0;
    int variant_seen[BOSS_VARIANT_COUNT] = { 0 };
    for (Uint64 seed = 1; seed <= 300; seed++) {
        for (int wave = 1; wave <= 24; wave++) {
            WaveDef def;
            wavegen_build(&def, seed * 104729u, wave, DIFFICULTY_NORMAL);
            if (def.kind == WAVE_BOSS) {
                CHECK(def.modifiers == 0);
                int number = wave / BOSS_WAVE_EVERY;
                if (number <= BOSS_TYPE_COUNT) CHECK(def.boss_variant == BOSS_VARIANT_STANDARD);   /* debuts are plain */
                if (number == 1) CHECK(def.boss_type == BOSS_WARDEN);
                CHECK(def.boss_variant >= 0 && def.boss_variant < BOSS_VARIANT_COUNT);
                CHECK(def.boss_type >= 0 && def.boss_type < BOSS_TYPE_COUNT);
                variant_seen[def.boss_variant]++;
                continue;
            }
            formation_waves++;
            int n = wave_mod_count(def.modifiers);
            CHECK(n <= 2);
            CHECK(def.modifiers < (1u << WAVE_MOD_COUNT));   /* no unknown bits */
            if (wave < 3) CHECK(n == 0);
            if (n > 0) modified++;
            if (n == 2) doubles++;
            /* DIVE STORM only where something dives (M11: Escorts and Kamikazes too). */
            if (def.modifiers & WAVE_MOD_DIVE_STORM) {
                CHECK(wave_has(&def, ENEMY_DIVER) || wave_has(&def, ENEMY_ESCORT) || wave_has(&def, ENEMY_KAMIKAZE));
            }
        }
    }
    printf("  modifiers: %d of %d formation waves modified (%d with two)\n", modified, formation_waves, doubles);
    CHECK(modified > formation_waves / 5 && modified < formation_waves * 3 / 4);
    CHECK(doubles > 0);
    CHECK(variant_seen[BOSS_VARIANT_STANDARD] > 0);   /* waves 1-24 hold bosses 1-6: all plain debuts */
    for (int v = 1; v < BOSS_VARIANT_COUNT; v++) CHECK(variant_seen[v] == 0);

    /* Bosses 1-6 of any run: the Warden, then each of the five others
     * exactly once. Later bosses: any type, mostly with a variant. */
    int later_variants = 0, later = 0;
    int later_seen[BOSS_VARIANT_COUNT] = { 0 }, later_types[BOSS_TYPE_COUNT] = { 0 };
    for (Uint64 seed = 1; seed <= 200; seed++) {
        bool seen[BOSS_TYPE_COUNT] = { false };
        for (int n = 1; n <= BOSS_TYPE_COUNT; n++) {
            BossType t; BossVariant v;
            wavegen_pick_boss(seed, n, &t, &v);
            CHECK(!seen[t]);
            seen[t] = true;
            CHECK(v == BOSS_VARIANT_STANDARD);
            if (n == 1) CHECK(t == BOSS_WARDEN);
        }
        for (int n = BOSS_TYPE_COUNT + 1; n <= 12; n++) {
            BossType t; BossVariant v;
            wavegen_pick_boss(seed, n, &t, &v);
            later++;
            if (v != BOSS_VARIANT_STANDARD) later_variants++;
            later_seen[v]++;
            later_types[t]++;
        }
    }
    CHECK(later_variants > later / 2 && later_variants < later);
    for (int v = 0; v < BOSS_VARIANT_COUNT; v++) CHECK(later_seen[v] > 50);   /* every variant turns up */
    for (int t = 0; t < BOSS_TYPE_COUNT; t++) CHECK(later_types[t] > 50);     /* and every type */
}

static void test_wave_file_modifiers(void)
{
    WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\nrow = RRRRRRRRRR\nmodifiers = fast, nocover\n"
        "[wave 2]\nboss = prism\nvariant = lancer\n"
        "[wave 3]\nboss = warden\n"
        "[wave 4]\nboss = HELIX\nvariant = GUNSHIP\n"
        "[wave 5]\nboss = nonsense\n"));
    CHECK(set.waves[0].modifiers == (WAVE_MOD_FAST | WAVE_MOD_NO_COVER));
    CHECK(set.waves[1].kind == WAVE_BOSS && set.waves[1].boss_type == BOSS_PRISM);
    CHECK(set.waves[1].boss_variant == BOSS_VARIANT_LANCER);
    CHECK(set.waves[2].boss_type == BOSS_WARDEN && set.waves[2].boss_variant == BOSS_VARIANT_STANDARD);
    CHECK(set.waves[3].boss_type == BOSS_HELIX);                 /* names are not case-sensitive */
    CHECK(set.waves[3].boss_variant == BOSS_VARIANT_GUNSHIP);
    CHECK(set.waves[4].boss_type == BOSS_WARDEN);                /* unknown boss: the Warden */
    CHECK(wave_mod_count(WAVE_MOD_FAST | WAVE_MOD_LOW | WAVE_MOD_BARRAGE) == 3);
}

/* Starts a "Classic" game on a wave list given as text (the test's own
 * waves), so every modifier and variant can be tried on purpose. */
static WaveSet g_custom;
static void start_custom(World *w, const char *waves, Uint64 seed)
{
    CHECK(wave_set_parse(&g_custom, waves));
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = seed, .classic = &g_custom };
    world_start(w, &setup);
}

static void skip_intro(World *w, Input *in)
{
    for (int t = 0; t < GAME_TICK_RATE * 2 && w->phase == PHASE_WAVE_INTRO; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* Counts events of 'type' over 'seconds' of play, the ship invulnerable. */
static int count_events(World *w, Input *in, EventType type, int seconds)
{
    int n = 0;
    for (int t = 0; t < GAME_TICK_RATE * seconds; t++) {
        w->player.invuln_timer = 1000.0f;
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
        for (int i = 0; i < w->events.count; i++) {
            if (w->events.items[i].type == type) n++;
        }
    }
    return n;
}

#define GRID "row = SSSSSSSSSS\nrow = DDDDDDDDDD\nrow = HHHHHHHHHH\nrow = RRRRRRRRRR\nrow = RRRRRRRRRR\n"

static void test_world_modifiers(void)
{
    static World plain, w;
    Input in;
    memset(&in, 0, sizeof in);

    start_custom(&plain, "[wave 1]\n" GRID, 42);
    CHECK(barriers_alive_count(&plain.barriers) > 0);

    /* NO COVER: no walls. FAST: quicker march. LOW: starts lower. */
    start_custom(&w, "[wave 1]\n" GRID "modifiers = nocover\n", 42);
    CHECK(barriers_alive_count(&w.barriers) == 0);
    start_custom(&w, "[wave 1]\n" GRID "modifiers = fast\n", 42);
    CHECK(w.formation.base_speed > plain.formation.base_speed * 1.3f);
    CHECK(w.formation.dive_scale > plain.formation.dive_scale);
    start_custom(&w, "[wave 1]\n" GRID "modifiers = low\n", 42);
    CHECK(w.formation.origin.y >= plain.formation.origin.y + 59.0f);

    /* BARRAGE: more enemy fire; DIVE STORM: more dives (30 s each, same seed). */
    skip_intro(&plain, &in);
    int plain_shots = count_events(&plain, &in, EVT_ENEMY_FIRED, 30);
    start_custom(&w, "[wave 1]\n" GRID "modifiers = barrage\n", 42);
    skip_intro(&w, &in);
    int barrage_shots = count_events(&w, &in, EVT_ENEMY_FIRED, 30);
    printf("  enemy volleys in 30 s: plain %d, barrage %d\n", plain_shots, barrage_shots);
    CHECK(barrage_shots > plain_shots * 5 / 4);

    start_custom(&plain, "[wave 1]\n" GRID, 43);
    skip_intro(&plain, &in);
    int plain_dives = count_events(&plain, &in, EVT_ENEMY_DIVE, 30);
    start_custom(&w, "[wave 1]\n" GRID "modifiers = divestorm\n", 43);
    skip_intro(&w, &in);
    int storm_dives = count_events(&w, &in, EVT_ENEMY_DIVE, 30);
    printf("  dives in 30 s: plain %d, dive storm %d\n", plain_dives, storm_dives);
    CHECK(storm_dives > plain_dives * 3 / 2);

    /* The wave-clear bonus: +50% per modifier. Clear a one-enemy wave with
     * two modifiers and check the WAVE_CLEARED tick's score. */
    start_custom(&w, "[wave 1]\nrow = R\nmodifiers = fast, barrage\n[wave 2]\nrow = R\n", 44);
    skip_intro(&w, &in);
    w.player.invuln_timer = 1000.0f;
    int before = w.score;
    formation_kill(&w.formation, &w.formation.enemies[0]);   /* no kill points: just the bonus */
    fake_input(&in, false, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.score - before == 200);   /* 100 x wave 1 x (1 + 0.5 x 2) */
}

/* Kills both turrets and runs a boss to 'phase' (by core health). */
static void boss_to_phase(World *w, float health)
{
    w->boss.hp = (int)((float)w->boss.max_hp * health);
}

static void test_boss_variants(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    const char *one_boss[BOSS_VARIANT_COUNT] = {
        "[wave 1]\nboss = warden\n", "[wave 1]\nboss = warden\nvariant = fortified\n",
        "[wave 1]\nboss = warden\nvariant = brood\n", "[wave 1]\nboss = warden\nvariant = lancer\n",
        "[wave 1]\nboss = warden\nvariant = gunship\n",
    };
    int core[BOSS_VARIANT_COUNT], turret[BOSS_VARIANT_COUNT];
    for (int v = 0; v < BOSS_VARIANT_COUNT; v++) {
        start_custom(&w, one_boss[v], 50);
        CHECK(boss_active(&w.boss) && w.boss.variant == (BossVariant)v);
        core[v] = w.boss.max_hp;
        turret[v] = w.boss.turret_max_hp;
    }
    CHECK(turret[BOSS_VARIANT_FORTIFIED] >= turret[BOSS_VARIANT_STANDARD] * 2 - 1);
    CHECK(core[BOSS_VARIANT_FORTIFIED] < core[BOSS_VARIANT_STANDARD]);
    CHECK(core[BOSS_VARIANT_GUNSHIP] < core[BOSS_VARIANT_STANDARD]);

    /* BROOD releases Splitlings in phase 1; the standard boss doesn't. */
    for (int v = 0; v <= BOSS_VARIANT_BROOD; v += BOSS_VARIANT_BROOD) {
        start_custom(&w, one_boss[v], 51);
        skip_intro(&w, &in);
        int spawned = 0;
        for (int t = 0; t < GAME_TICK_RATE * 10; t++) {
            w.player.invuln_timer = 1000.0f;
            w.boss.hp = w.boss.max_hp;   /* stay in phase 1 */
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            if (w.events.count > 0) for (int i = 0; i < w.events.count; i++) {
                if (w.events.items[i].type == EVT_ENEMY_SPAWNED) spawned++;
            }
        }
        if (v == BOSS_VARIANT_BROOD) CHECK(spawned > 0);
        else CHECK(spawned == 0);
    }

    /* LANCER fires its laser in phase 2; the standard one doesn't. */
    for (int v = 0; v <= BOSS_VARIANT_LANCER; v += BOSS_VARIANT_LANCER) {
        start_custom(&w, one_boss[v], 52);
        skip_intro(&w, &in);
        int lasers = 0;
        for (int t = 0; t < GAME_TICK_RATE * 10; t++) {
            w.player.invuln_timer = 1000.0f;
            boss_to_phase(&w, 0.5f);   /* phase 2 */
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            for (int i = 0; i < w.events.count; i++) {
                if (w.events.items[i].type == EVT_BOSS_LASER_FIRED) lasers++;
            }
        }
        CHECK(w.boss.phase == 2);
        if (v == BOSS_VARIANT_LANCER) CHECK(lasers > 0);
        else CHECK(lasers == 0);
    }

    /* GUNSHIP: bigger volleys than the standard boss (most bullets alive at once). */
    int most[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) {
        start_custom(&w, one_boss[k == 0 ? BOSS_VARIANT_STANDARD : BOSS_VARIANT_GUNSHIP], 53);
        skip_intro(&w, &in);
        for (int t = 0; t < GAME_TICK_RATE * 8; t++) {
            w.player.invuln_timer = 1000.0f;
            w.boss.hp = w.boss.max_hp;
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            most[k] = SDL_max(most[k], bullet_pool_count(&w.enemy_bullets));
        }
    }
    printf("  boss shots on screen at once: standard %d, gunship %d\n", most[0], most[1]);
    CHECK(most[1] > most[0]);
}

/* M11 stage 3: generated waves fly in: from above on wave 1, every style
 * turns up over a run, and the same seed gives the same choice. */
static void test_generator_entries(void)
{
    WaveDef def, again;
    wavegen_build(&def, 1234, 1, DIFFICULTY_NORMAL);
    CHECK(def.entry == ENTRY_TOP);
    bool seen[ENTRY_STYLE_COUNT] = { false };
    for (int wave = 2; wave <= 60; wave++) {
        wavegen_build(&def, 1234, wave, DIFFICULTY_NORMAL);
        wavegen_build(&again, 1234, wave, DIFFICULTY_NORMAL);
        CHECK(def.entry == again.entry);
        if (def.kind != WAVE_FORMATION) continue;
        CHECK(def.entry > ENTRY_NONE && def.entry < ENTRY_STYLE_COUNT);
        seen[def.entry] = true;
    }
    for (int s = ENTRY_SIDES; s < ENTRY_STYLE_COUNT; s++) CHECK(seen[s]);
}

/* M11 stage 6: wave events only from WAVEGEN_EVENT_FROM, on some waves,
 * all three kinds, never on a boss wave. */
static void test_generator_events(void)
{
    int with = 0, formation = 0;
    bool seen[WEVENT_COUNT] = { false };
    for (Uint64 seed = 1; seed <= 40; seed++) {
        for (int wave = 1; wave <= 40; wave++) {
            WaveDef def;
            wavegen_build(&def, seed, wave, DIFFICULTY_NORMAL);
            if (def.kind != WAVE_FORMATION) {
                CHECK(def.event == WEVENT_NONE);
                continue;
            }
            CHECK(def.event >= WEVENT_NONE && def.event < WEVENT_COUNT);
            if (wave < WAVEGEN_EVENT_FROM) CHECK(def.event == WEVENT_NONE);
            if (wave < WAVEGEN_EVENT_FROM) continue;
            formation++;
            if (def.event != WEVENT_NONE) with++;
            seen[def.event] = true;
        }
    }
    printf("  wave events: %d of %d generated formation waves from wave %d\n", with, formation, WAVEGEN_EVENT_FROM);
    CHECK(with > formation / 5 && with < formation * 3 / 5);
    for (int t = WEVENT_METEORS; t < WEVENT_COUNT; t++) CHECK(seen[t]);
}

/* Walls stage 2: one layout per sector (two waves), STANDARD first, never
 * the same twice in a row, every layout turns up; SHIFTING COVER never
 * before WAVEGEN_SHIFT_FROM, never with NO COVER, always from
 * WAVEGEN_SHIFT_ALWAYS on formation waves; boss waves stay still. */
static void test_wall_layouts_and_shift(void)
{
    int seen[WALL_LAYOUT_COUNT] = { 0 };
    int shifted_early = 0;
    for (Uint64 seed = 1; seed <= 60; seed++) {
        const Uint64 s = seed * 7919u;
        for (int wave = 1; wave <= 60; wave++) {
            WaveDef def;
            wavegen_build(&def, s, wave, DIFFICULTY_NORMAL);
            CHECK(def.layout == wavegen_wall_layout(s, wave));
            CHECK(def.layout >= 0 && def.layout < WALL_LAYOUT_COUNT);
            if (wave <= 2) CHECK(def.layout == WALL_LAYOUT_STANDARD);
            if (wave % 2 == 0) CHECK(def.layout == wavegen_wall_layout(s, wave - 1));   /* a sector = 2 waves */
            if (wave % 2 == 1 && wave > 1) CHECK(def.layout != wavegen_wall_layout(s, wave - 1));
            seen[def.layout]++;
            CHECK(wave_mod_count(def.modifiers) <= 2);
            if (def.kind == WAVE_BOSS) {
                CHECK(def.modifiers == 0);
                continue;
            }
            const bool shift = (def.modifiers & WAVE_MOD_SHIFT) != 0;
            if (wave < WAVEGEN_SHIFT_FROM) CHECK(!shift);
            if (wave >= WAVEGEN_SHIFT_ALWAYS) CHECK(shift);
            if (shift) CHECK(!(def.modifiers & WAVE_MOD_NO_COVER));
            if (shift && wave < WAVEGEN_SHIFT_ALWAYS) shifted_early++;
        }
        /* The same seed always gives the same layouts (the Daily is fair). */
        CHECK(wavegen_wall_layout(s, 37) == wavegen_wall_layout(s, 37));
    }
    for (int l = 0; l < WALL_LAYOUT_COUNT; l++) CHECK(seen[l] > 100);
    CHECK(shifted_early > 0);   /* the modifier does roll before the late waves */
    printf("  wall layouts: %d / %d / %d / %d; early SHIFTING COVER %d\n",
           seen[0], seen[1], seen[2], seen[3], shifted_early);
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
    test_generator_modifiers();
    test_wave_file_modifiers();
    test_world_modifiers();
    test_boss_variants();
    test_generator_entries();
    test_generator_events();
    test_wall_layouts_and_shift();
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
