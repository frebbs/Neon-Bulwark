/* =============================================================================
 * core/capture.c: frame capture (see capture.h)
 *
 * The scene table works like the benchmark's (core/bench.c): each row says
 * which screen or which game to show, how long to let it settle before
 * recording (the warm-up, e.g. a boss flying in) and how long to record.
 * ============================================================================= */

#include "core/capture.h"

#include <string.h>   /* strcmp */
#include "core/app.h"
#include "core/config.h"

/* What a scene shows: a menu screen, or a game the demo bot plays. */
typedef enum CaptureKind { CAPTURE_MENU, CAPTURE_GAME } CaptureKind;

typedef struct CaptureScene {
    const char *name;
    CaptureKind kind;
    StateId     state;        /* CAPTURE_MENU: the screen to show */
    GameMode    mode;         /* CAPTURE_GAME: the game to start... */
    Difficulty  difficulty;
    int         wave;         /* ...skipped ahead to this wave (1 = the start) */
    float       warmup;       /* seconds of game time before recording */
    float       seconds;      /* seconds recorded */
    bool        wait_bonus;   /* the warm-up also lasts until a bonus stage begins */
} CaptureScene;

/* A scene that waits (wait_bonus) gives up after this much game time. */
#define CAPTURE_WAIT_LIMIT_SECONDS 300

/* Classic's bosses: Warden on wave 4, Hive Carrier 8, Prism Lance 12, Helix
 * 16, Stinger 20, Bastion 24 (data/waves/classic.txt). Each boss is followed
 * by an upgrade pick and a bonus stage, so "bonus" starts at a boss and lets
 * the bot win through to the bonus stage. */
static const CaptureScene SCENES[] = {
    { "title",        CAPTURE_MENU, STATE_TITLE,        MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  1.0f,  8.0f, false },
    { "launch",       CAPTURE_MENU, STATE_LAUNCH,       MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  1.0f,  4.0f, false },
    { "hiscores",     CAPTURE_MENU, STATE_HISCORES,     MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  1.0f,  3.0f, false },
    { "help",         CAPTURE_MENU, STATE_HELP,         MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  1.0f,  3.0f, false },
    { "achievements", CAPTURE_MENU, STATE_ACHIEVEMENTS, MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  1.0f,  3.0f, false },
    { "wave1",        CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 1,  1.0f, 12.0f, false },
    { "wave6",        CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 6,  4.0f, 10.0f, false },
    { "endless",      CAPTURE_GAME, STATE_DEMO, MODE_ENDLESS, DIFFICULTY_HARD,   14, 4.0f, 10.0f, false },
    { "warden",       CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 4,  6.0f, 10.0f, false },
    { "hive",         CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 8,  6.0f, 10.0f, false },
    { "prism",        CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 12, 6.0f, 10.0f, false },
    { "helix",        CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_HARD,   16, 6.0f, 10.0f, false },
    { "stinger",      CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 20, 6.0f, 10.0f, false },
    { "bastion",      CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_NORMAL, 24, 6.0f, 10.0f, false },
    { "bonus",        CAPTURE_GAME, STATE_DEMO, MODE_CLASSIC, DIFFICULTY_EASY,   4,  1.5f, 10.0f, true },
};
enum { SCENE_COUNT = sizeof SCENES / sizeof SCENES[0] };

bool capture_requested(void)
{
    const char *v = SDL_getenv("NEON_CAPTURE");
    return v != NULL && v[0] != '\0';
}

/* True if the environment variable 'name' is set to anything but "0". */
static bool env_flag(const char *name)
{
    const char *v = SDL_getenv(name);   /* borrowed: owned by the environment */
    return v != NULL && v[0] != '\0' && v[0] != '0';
}

static int find_scene(const char *name)
{
    for (int i = 0; i < SCENE_COUNT; i++) {
        if (strcmp(SCENES[i].name, name) == 0) return i;
    }
    return -1;
}

/* Graphics options for the recording, over the saved settings. They are
 * never saved: app_shutdown doesn't save during a capture. */
static void apply_options(App *app)
{
    Settings *s = &app->save.settings;
    s->sprites    = !env_flag("NEON_CAPTURE_VECTORS");
    s->colour_aid = env_flag("NEON_CAPTURE_AID");
    s->crt        = env_flag("NEON_CAPTURE_CRT");
    s->game_speed = 0;   /* full speed */
    app_apply_settings(app);
}

static void setup_scene(App *app, const CaptureScene *s)
{
    if (s->kind == CAPTURE_MENU) {
        state_reset(app, s->state);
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
    /* The cheats above set 'cheated', whose only visible effect is the HUD's
     * "DEV" line. A demo never counts anyway (its events are marked by
     * w->demo), so clear it: the README footage shows the real HUD. */
    app->world.cheated = false;
    state_reset(app, STATE_DEMO);
}

/* Logs every scene name, for NEON_CAPTURE=list. */
static void list_scenes(void)
{
    for (int i = 0; i < SCENE_COUNT; i++) {
        SDL_Log("CAPTURE scene: %-13s %4.1f s", SCENES[i].name, (double)SCENES[i].seconds);
    }
}

void capture_start(App *app)
{
    const char *name = SDL_getenv("NEON_CAPTURE");
    int scene = find_scene(name);
    if (scene < 0) {
        if (strcmp(name, "list") != 0) SDL_Log("CAPTURE: no scene called '%s'", name);
        list_scenes();
        app_quit(app);
        return;
    }

    /* The output path: NEON_CAPTURE_OUT, or capture_<scene>.raw here. */
    char default_path[256];
    SDL_snprintf(default_path, sizeof default_path, "capture_%s.raw", SCENES[scene].name);
    const char *path = SDL_getenv("NEON_CAPTURE_OUT");
    if (path == NULL || path[0] == '\0') path = default_path;

    Capture *c = &app->capture;
    c->out = SDL_IOFromFile(path, "wb");
    if (c->out == NULL || !renderer_capture_enable(&app->renderer)) {
        SDL_Log("CAPTURE: can't start (%s): %s", path, SDL_GetError());
        app_quit(app);
        return;
    }
    c->active = true;
    c->scene  = scene;
    apply_options(app);
    setup_scene(app, &SCENES[scene]);
    /* AFTER starting the demo: that applies the saved settings again, and
     * they must be ours. */
    apply_options(app);
    SDL_Log("CAPTURE: recording '%s' to %s", SCENES[scene].name, path);
}

void capture_frame(App *app)
{
    Capture *c = &app->capture;
    if (!c->active) return;
    const CaptureScene *s = &SCENES[c->scene];
    int warmup_frames = (int)(s->warmup * (float)CAPTURE_FPS);
    int total_frames  = warmup_frames + (int)(s->seconds * (float)CAPTURE_FPS);

    /* Read the frame back even during the warm-up: that waits for the GPU,
     * so the next frame can't overwrite the download buffer mid-read. */
    /* A demo normally ends after tune.demo_seconds; a capture decides itself. */
    app->screens.demo.time = 0.0f;

    /* wait_bonus: hold the clock at the end of the warm-up until the bonus
     * stage begins (the bot has to beat the boss and pick an upgrade first). */
    bool waiting = s->wait_bonus && c->frame == warmup_frames && app->world.phase != PHASE_BONUS;
    if (waiting && ++c->waited > CAPTURE_WAIT_LIMIT_SECONDS * CAPTURE_FPS) {
        SDL_Log("CAPTURE: no bonus stage after %d s, giving up", CAPTURE_WAIT_LIMIT_SECONDS);
        c->frame = total_frames;
        waiting  = false;
    }

    const void *pixels = renderer_capture_map(&app->renderer);
    if (pixels != NULL) {
        if (c->frame >= warmup_frames && !waiting) {
            size_t bytes = (size_t)GAME_WIDTH * (size_t)GAME_HEIGHT * 4u;
            if (SDL_WriteIO(c->out, pixels, bytes) != bytes) {
                SDL_Log("CAPTURE: write failed: %s", SDL_GetError());
                c->frame = total_frames;   /* stop now */
            } else {
                c->written++;
            }
        }
        renderer_capture_unmap(&app->renderer);
    }
    if (!waiting) c->frame++;

    if (c->frame >= total_frames) {
        SDL_Log("CAPTURE: done, %d frames. ffmpeg input: -f rawvideo -pixel_format %s -video_size %dx%d -framerate %d",
                c->written, renderer_capture_format(&app->renderer), GAME_WIDTH, GAME_HEIGHT, CAPTURE_FPS);
        c->active = false;
        app_quit(app);
    }
}

void capture_shutdown(Capture *c)
{
    if (c->out != NULL) {
        SDL_CloseIO(c->out);
        c->out = NULL;
    }
}
