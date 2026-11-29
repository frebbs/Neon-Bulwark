/* =============================================================================
 * game/dev.c: the game's scenes for checking, recording and measuring
 *
 * Two things the engine lets a game add to its own tools:
 *
 * 1. Debug builds, with the engine's NEON_SCENE (core/app_dev.c) and NEON_SNAP
 *    (core/snap.h): NEON_CAPTURE=<scene> turns the game or demo that was
 *    just started into one of the README's scenes, e.g.
 *
 *      NEON_SCENE=bot NEON_CAPTURE=helix NEON_NO_DEMO_LABEL=1 \
 *      NEON_SNAP=/tmp/helix NEON_SNAP_REC=6,10 ./neon_bulwark
 *
 *    records ten seconds of the Helix fight from its sixth second
 *    (docs/media/shots.cfg lists the README's set, made by the engine's
 *    tools/capture_media.py). The scenes: wave1, wave6,
 *    endless, warden, hive, prism, helix, stinger, bastion, bonus. Each is a
 *    fixed game (seed 2027) with infinite lives, skipped ahead to its wave;
 *    "bonus" is played on by the bot, unseen, until the bonus stage begins.
 *
 * 2. The benchmark (NEON_BENCH=1, any build; the engine's core/bench.h): the
 *    game's list of scenes, and what it does to the running scene each frame
 *    (bosses go straight to their last phase; the "storm" scene keeps the
 *    particle pool full).
 *
 * Everything here is a cheat or a demo, so such a run never counts.
 * ============================================================================= */

#include <SDL3/SDL.h>
#include "core/config.h"
#include "game/demo_bot.h"
#include "game/world.h"

/* ---------------------------------------------------------------------------
 * NEON_CAPTURE scenes
 * --------------------------------------------------------------------------- */

typedef struct CaptureScene {
    const char *name;
    GameMode    mode;
    Difficulty  difficulty;
    int         wave;         /* skipped ahead to this wave (1 = the start) */
    bool        wait_bonus;   /* played on until a bonus stage begins */
} CaptureScene;

/* Classic's bosses: Warden on wave 4, Hive Carrier 8, Prism Lance 12, Helix
 * 16, Stinger 20, Bastion 24 (data/waves/classic.txt). Each boss is followed
 * by an upgrade pick and a bonus stage, so "bonus" starts at a boss and lets
 * the bot win through to the bonus stage. */
static const CaptureScene CAPTURE_SCENES[] = {
    { "wave1",   MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  false },
    { "wave6",   MODE_CLASSIC, DIFFICULTY_NORMAL, 6,  false },
    { "endless", MODE_ENDLESS, DIFFICULTY_HARD,   14, false },
    { "warden",  MODE_CLASSIC, DIFFICULTY_NORMAL, 4,  false },
    { "hive",    MODE_CLASSIC, DIFFICULTY_NORMAL, 8,  false },
    { "prism",   MODE_CLASSIC, DIFFICULTY_NORMAL, 12, false },
    { "helix",   MODE_CLASSIC, DIFFICULTY_HARD,   16, false },
    { "stinger", MODE_CLASSIC, DIFFICULTY_NORMAL, 20, false },
    { "bastion", MODE_CLASSIC, DIFFICULTY_NORMAL, 24, false },
    { "bonus",   MODE_CLASSIC, DIFFICULTY_EASY,   4,  true },
};

/* A scene that waits for the bonus stage gives up after this much game time. */
#define CAPTURE_WAIT_LIMIT_SECONDS 300

/* Starts the World again as a fixed game in 'mode' on 'difficulty' with
 * infinite lives, and skips ahead to 'wave'. What the engine set from the
 * settings (the hi-score shown, the shake strength) is kept. */
static void start_fixed_game(World *w, GameMode mode, Difficulty difficulty, int wave)
{
    GameSetup setup = w->setup;   /* a copy: world_start wipes the World it is in */
    setup.mode = mode;
    setup.difficulty = difficulty;
    setup.seed = 2027;
    setup.infinite_lives = true;
    const int   hi_score = w->hi_score;
    const float shake = w->shake_strength;
    world_start(w, &setup);
    w->hi_score = hi_score;
    w->shake_strength = shake;
    while (w->wave < wave) world_cheat_skip_wave(w);
}

void bulwark_dev_scene(World *w, int stage)
{
    const char *name = SDL_getenv("NEON_CAPTURE");   /* borrowed: owned by the environment */
    if (name == NULL || stage != 0) return;
    const CaptureScene *scene = NULL;
    for (int i = 0; i < (int)SDL_arraysize(CAPTURE_SCENES); i++) {
        if (SDL_strcmp(CAPTURE_SCENES[i].name, name) == 0) scene = &CAPTURE_SCENES[i];
    }
    if (scene == NULL) {
        SDL_Log("NEON_CAPTURE=%s: not a scene. The scenes:", name);
        for (int i = 0; i < (int)SDL_arraysize(CAPTURE_SCENES); i++) SDL_Log("  %s", CAPTURE_SCENES[i].name);
        return;
    }
    start_fixed_game(w, scene->mode, scene->difficulty, scene->wave);
    if (scene->wait_bonus) {
        /* The bot beats the boss and picks an upgrade, unseen: plain
         * world_update calls, as the tests make them. */
        DemoBot bot;
        Input   in;                       /* nothing pressed (and no gamepads: it owns nothing) */
        demo_bot_init(&bot, 99);
        SDL_memset(&in, 0, sizeof in);
        for (int t = 0; t < CAPTURE_WAIT_LIMIT_SECONDS * GAME_TICK_RATE && w->phase != PHASE_BONUS; t++) {
            demo_bot_update(&bot, w, &in);
            world_update(w, &in, GAME_TICK_DT);
        }
        if (w->phase != PHASE_BONUS) SDL_Log("NEON_CAPTURE=bonus: no bonus stage after %d s", CAPTURE_WAIT_LIMIT_SECONDS);
    }
    /* The cheats above set 'cheated', whose only visible effect is the HUD's
     * "DEV" line. Such a run never counts anyway (a snapshot run saves
     * nothing; a demo's events are marked by w->demo), so clear it: the
     * README footage shows the real HUD. */
    if (w->demo) w->cheated = false;
}

/* ---------------------------------------------------------------------------
 * The benchmark's scenes
 * --------------------------------------------------------------------------- */

/* Wave 16 of Classic is the Helix Dreadnought: the boss with the most shots
 * in the air (its sprinkler fills ~80 of the 128-shot pool on Hard). */
enum { BENCH_STORM_SCENE = 5 };   /* the row below that keeps the particle pool full */
static const BenchScene BENCH_SCENES[] = {
    { .name = "title screen",                .title = true },
    { .name = "wave 1 (Classic Normal)",      .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .wave = 1 },
    { .name = "wave 18 (Endless Insane)",     .mode = MODE_ENDLESS, .difficulty = DIFFICULTY_INSANE, .wave = 18 },
    { .name = "Helix boss (Classic Hard 16)", .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_HARD,   .wave = 16 },
    { .name = "Hive boss (Classic Hard 8)",   .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_HARD,   .wave = 8 },
    { .name = "particle storm (wave 1)",      .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .wave = 1 },
    { .name = "Helix boss, glow off",         .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_HARD,   .wave = 16, .no_bloom = true },
    { .name = "Helix boss, CRT on",           .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_HARD,   .wave = 16, .crt = true },
    { .name = "Helix boss, vector graphics",  .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_HARD,   .wave = 16, .vectors = true },
    { .name = "Helix boss, RENDER 1080P",     .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_HARD,   .wave = 16, .render_1080 = true },
};

const BenchScene *bulwark_bench_scenes(int *count)
{
    *count = (int)SDL_arraysize(BENCH_SCENES);
    return BENCH_SCENES;
}

void bulwark_bench_frame(World *w, int scene, double seconds)
{
    /* Bosses: straight to the last phase (its fiercest attacks), by taking
     * the core down to a quarter of its health once the fight starts. */
    Boss *boss = &w->boss;
    if (boss->state == BOSS_FIGHTING && boss->hp > boss->max_hp / 4) {
        boss->hp = boss->max_hp / 4;
    }
    /* Particle storm: six explosions every quarter second, all over the
     * screen. (SDL_rand, not the World's generator: this is a load for the
     * renderer, not part of any game.) */
    static double storm_timer;   /* seconds until the next burst; kept between calls */
    if (scene != BENCH_STORM_SCENE) return;
    storm_timer -= seconds;
    if (storm_timer > 0.0) return;
    storm_timer = 0.25;
    for (int i = 0; i < 6; i++) {
        const Vec2 p = vec2((float)SDL_rand(GAME_WIDTH), (float)(100 + SDL_rand(800)));
        particles_explosion(&w->particles, p, (Color){ 1.0f, 0.4f, 0.9f, 1.0f });
    }
}
