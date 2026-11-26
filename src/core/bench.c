/* =============================================================================
 * core/bench.c: the benchmark mode (see bench.h)
 * ============================================================================= */

#include "core/bench.h"

#include <string.h>   /* memset */
#include "core/app.h"
#include "core/config.h"

#define WARMUP_SECONDS   3.0    /* not measured: the scene settles, caches warm up */
#define MEASURE_SECONDS 12.0
#define BIN_MS          0.02

/* One scene: how to set it up. */
typedef enum SceneKind { SCENE_TITLE, SCENE_GAME } SceneKind;
typedef struct Scene {
    const char *name;
    SceneKind   kind;
    GameMode    mode;
    Difficulty  difficulty;
    int         wave;        /* skip to this wave (1 = the start) */
    bool        storm;       /* keep the particle pool full of explosions */
    bool        no_bloom, crt, vectors;
    bool        render_1080;   /* the RENDER 1080P setting (the others run NATIVE) */
} Scene;

/* Wave 16 of Classic is the Helix Dreadnought: the boss with the most shots
 * in the air (its sprinkler fills ~80 of the 128-shot pool on Hard). */
static const Scene SCENES[] = {
    { "title screen",                SCENE_TITLE, MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  false, false, false, false, false },
    { "wave 1 (Classic Normal)",     SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  false, false, false, false, false },
    { "wave 18 (Endless Insane)",    SCENE_GAME,  MODE_ENDLESS, DIFFICULTY_INSANE, 18, false, false, false, false, false },
    { "Helix boss (Classic Hard 16)", SCENE_GAME, MODE_CLASSIC, DIFFICULTY_HARD,   16, false, false, false, false, false },
    { "Hive boss (Classic Hard 8)",  SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_HARD,   8,  false, false, false, false, false },
    { "particle storm (wave 1)",     SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  true,  false, false, false, false },
    { "Helix boss, glow off",        SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_HARD,   16, false, true,  false, false, false },
    { "Helix boss, CRT on",          SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_HARD,   16, false, false, true,  false, false },
    { "Helix boss, vector graphics", SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_HARD,   16, false, false, false, true , false },
    { "Helix boss, RENDER 1080P",    SCENE_GAME,  MODE_CLASSIC, DIFFICULTY_HARD,   16, false, false, false, false, true },
};
enum { SCENE_COUNT = sizeof SCENES / sizeof SCENES[0] };

bool bench_requested(void)
{
    const char *v = SDL_getenv("NEON_BENCH");
    return v != NULL && v[0] != '\0' && v[0] != '0';
}

/* Turns vsync off if the window can (IMMEDIATE: no waiting at all; MAILBOX:
 * no waiting, the newest image wins). Without either, vsync stays and the
 * numbers top out at the display's refresh rate. */
static void uncap_frame_rate(App *app)
{
    SDL_GPUPresentMode modes[2] = { SDL_GPU_PRESENTMODE_IMMEDIATE, SDL_GPU_PRESENTMODE_MAILBOX };
    for (int i = 0; i < 2; i++) {
        if (SDL_WindowSupportsGPUPresentMode(app->gpu, app->window, modes[i]) &&
            SDL_SetGPUSwapchainParameters(app->gpu, app->window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, modes[i])) {
            SDL_Log("BENCH: vsync off (%s)", i == 0 ? "immediate" : "mailbox");
            return;
        }
    }
    SDL_Log("BENCH: can't turn vsync off; frame times are capped by the display");
}

static void setup_scene(App *app)
{
    const Scene *s = &SCENES[app->bench.scene];
    Bench *b = &app->bench;
    /* Clear this scene's numbers, keep the rest. */
    bool active = b->active;
    int  scene  = b->scene;
    memset(b, 0, sizeof *b);
    b->active = active;
    b->scene  = scene;

    if (s->kind == SCENE_TITLE) {
        state_reset(app, STATE_TITLE);
        return;
    }
    GameSetup setup = {
        .mode = s->mode, .difficulty = s->difficulty, .seed = 2027,
        .classic = &app->classic_waves, .demo = true,
    };
    app_start_demo_with(app, &setup, 99);
    /* Infinite lives (it's a demo: nothing is saved), then skip ahead. */
    world_cheat_set_infinite_lives(&app->world, true);
    while (app->world.wave < s->wave) {
        world_cheat_skip_wave(&app->world);
    }
    state_reset(app, STATE_DEMO);

    /* Graphics options for this scene, over the saved settings. AFTER
     * starting the demo: that applies the saved settings again. */
    if (s->no_bloom) app->renderer.postfx.bloom_enabled = false;
    if (s->crt)      app->renderer.postfx.crt_enabled   = true;
    if (s->vectors)  app->art.sprites_enabled           = false;
    app->renderer.cap_1080 = s->render_1080;
}

void bench_start(App *app)
{
    app->bench.active = true;
    app->bench.scene  = 0;
    app->save.settings.fullscreen    = true;   /* the real thing: native resolution */
    app->save.settings.render_native = true;   /* scenes measure NATIVE unless they say otherwise */
    app_apply_settings(app);
    uncap_frame_rate(app);
    setup_scene(app);
}

/* The time below which 'pct' percent of the frames fell, from the histogram. */
static double percentile(const Bench *b, double pct)
{
    Uint64 want = (Uint64)((double)b->frames * pct / 100.0), seen = 0;
    for (int i = 0; i < BENCH_BINS; i++) {
        seen += b->hist[i];
        if (seen > want) return ((double)i + 0.5) * BIN_MS;
    }
    return (double)BENCH_BINS * BIN_MS;
}

static void report(const App *app)
{
    const Bench *b = &app->bench;
    if (b->frames == 0) return;
    double n = (double)b->frames, avg = b->frame_sum / n;
    SDL_Log("BENCH | %-30s | %6.0f fps | frame avg %.2f  p50 %.2f  p95 %.2f  p99 %.2f  max %.2f ms",
            SCENES[b->scene].name, 1000.0 / avg, avg, percentile(b, 50), percentile(b, 95), percentile(b, 99), b->frame_max);
    SDL_Log("BENCH |   update %.3f ms per tick (worst frame %.2f) | draw avg %.3f max %.2f | submit avg %.3f max %.2f ms | %ux%u",
            b->ticks ? b->update_sum / (double)b->ticks : 0.0, b->update_max, b->draw_sum / n, b->draw_max,
            b->submit_sum / n, b->submit_max, app->renderer.postfx.width, app->renderer.postfx.height);
    SDL_Log("BENCH |   peaks: vertices %u / %d, draw runs %u / %d, particles %d / %d, enemy shots %d / %d",
            b->max_vertices, RENDERER_MAX_VERTICES, b->max_runs, RENDERER_MAX_RUNS,
            b->max_particles, PARTICLE_MAX, b->max_enemy_shots, BULLET_POOL_SIZE);
}

static int count_particles(const ParticleSystem *ps)
{
    int n = 0;
    for (int i = 0; i < PARTICLE_MAX; i++) n += ps->items[i].alive;
    return n;
}

void bench_frame(App *app, const BenchFrame *f)
{
    Bench *b = &app->bench;
    if (!b->active) return;
    b->scene_time += f->frame_ms / 1000.0;

    /* Bosses: straight to the last phase (its fiercest attacks), by taking
     * the core down to a quarter of its health once the fight starts. */
    Boss *boss = &app->world.boss;
    if (boss->state == BOSS_FIGHTING && boss->hp > boss->max_hp / 4) {
        boss->hp = boss->max_hp / 4;
    }

    /* Particle storm: six explosions every quarter second, all over the screen. */
    if (SCENES[b->scene].storm) {
        b->storm_timer -= f->frame_ms / 1000.0;
        if (b->storm_timer <= 0.0) {
            b->storm_timer = 0.25;
            for (int i = 0; i < 6; i++) {
                Vec2 p = vec2((float)SDL_rand(GAME_WIDTH), (float)(100 + SDL_rand(800)));
                particles_explosion(&app->world.particles, p, (Color){ 1.0f, 0.4f, 0.9f, 1.0f });
            }
        }
    }

    if (b->scene_time > WARMUP_SECONDS) {
        int bin = SDL_clamp((int)(f->frame_ms / BIN_MS), 0, BENCH_BINS - 1);
        b->hist[bin]++;
        b->frames++;
        b->frame_sum  += f->frame_ms;
        b->frame_max   = SDL_max(b->frame_max, f->frame_ms);
        b->update_sum += f->update_ms;  b->update_max = SDL_max(b->update_max, f->update_ms);
        b->ticks      += (Uint64)f->ticks;
        b->draw_sum   += f->draw_ms;    b->draw_max   = SDL_max(b->draw_max, f->draw_ms);
        b->submit_sum += f->submit_ms;  b->submit_max = SDL_max(b->submit_max, f->submit_ms);
        b->max_vertices    = SDL_max(b->max_vertices, app->renderer.vertex_count);
        b->max_runs        = SDL_max(b->max_runs, app->renderer.run_count);
        b->max_particles   = SDL_max(b->max_particles, count_particles(&app->world.particles));
        b->max_enemy_shots = SDL_max(b->max_enemy_shots, bullet_pool_count(&app->world.enemy_bullets));
    }

    if (b->scene_time >= WARMUP_SECONDS + MEASURE_SECONDS) {
        report(app);
        b->scene++;
        if (b->scene >= SCENE_COUNT) {
            SDL_Log("BENCH: done");
            b->active = false;
            app_quit(app);
            return;
        }
        setup_scene(app);
    }
}
