/* =============================================================================
 * core/app.c: creates the window and GPU device, runs the main loop, and
 * cleans everything up again.
 *
 * THE MAIN LOOP uses a "fixed timestep":
 *
 *   every rendered frame:
 *     1. measure how much real time passed and add it to an "accumulator"
 *     2. while the accumulator holds at least one tick (1/60 s):
 *          sample input, update the game by exactly one tick, subtract it
 *     3. draw, interpolating by however much of a tick is left over
 *
 * The game logic therefore always sees the same step size, whatever the
 * frame rate. It behaves identically on a 60 Hz and a 144 Hz monitor, and
 * replays with the same seed and inputs play out exactly the same.
 * ============================================================================= */

#include "core/app.h"
#include "game/wavegen.h"   /* wavegen_daily_seed */

#include <stdio.h>   /* snprintf */
#include <string.h>  /* memset   */
#include "core/config.h"
#include "audio/sound_events.h"
#include "systems/kvfile.h"
#include "core/paths.h"

/* 'static' on a function means it's PRIVATE to this .c file. Other files
 * can't call it, and the name can't clash with a function elsewhere. Make
 * every helper static unless it's meant to be part of the module's API. */
static void app_handle_events(App *app);
static void app_update(App *app, float dt);
static void app_render(App *app, float alpha, double *draw_ms, double *submit_ms);
static void app_update_fps(App *app, Uint64 now_ns);

/* Music loops, loaded into the mixer's music slots (slot = MusicId).
 * dark_136.ogg plays on boss waves (states/play.c picks the track). */
/* Each track's calm layer (M10: the same loop without drums, made with
 * tools/make_stems.py). A missing one just means that track never calms. */
static const char *const APP_MUSIC_CALM_PATHS[MUSIC_COUNT] = {
    [MUSIC_MENU] = "assets/music/dark_120_calm.ogg",
    [MUSIC_GAME] = "assets/music/dark_128_calm.ogg",
    [MUSIC_BOSS] = "assets/music/dark_136_calm.ogg",
    [MUSIC_BONUS] = "assets/music/bonus_144_calm.ogg",
};

static const char *const APP_MUSIC_PATHS[MUSIC_COUNT] = {
    [MUSIC_MENU] = "assets/music/dark_120.ogg",
    [MUSIC_GAME] = "assets/music/dark_128.ogg",
    [MUSIC_BOSS] = "assets/music/dark_136.ogg",
    [MUSIC_BONUS] = "assets/music/bonus_144.ogg",
};

/* Which monitor to open on. Normally 0 ("let the desktop decide", which on
 * KDE means the monitor under the mouse). Setting the environment variable
 * NEON_DISPLAY picks one instead, either by number (1 = the first monitor
 * SDL lists) or by part of its name (on Wayland that's the monitor's model
 * and serial number, e.g. "ABC1234567"). Useful for test runs that
 * shouldn't pop up on the screen you're working on. All monitors are logged
 * so you can see the names and numbers. */
static SDL_DisplayID pick_display(void)
{
    int count = 0;
    /* SDL_GetDisplays returns a NEW array that WE own: free it with SDL_free. */
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    if (displays == NULL) {
        return 0;
    }
    const char *want = SDL_getenv("NEON_DISPLAY");   /* borrowed: owned by the environment */
    SDL_DisplayID chosen = 0;
    for (int i = 0; i < count; i++) {
        const char *name = SDL_GetDisplayName(displays[i]);
        SDL_Rect bounds = {0};
        SDL_GetDisplayBounds(displays[i], &bounds);
        SDL_Log("Display %d: %s (%dx%d at %d,%d)", i + 1, name ? name : "?", bounds.w, bounds.h, bounds.x, bounds.y);
        if (want != NULL && chosen == 0) {
            bool by_number = SDL_atoi(want) == i + 1;
            bool by_name   = name != NULL && SDL_strstr(name, want) != NULL;
            if (by_number || by_name) {
                chosen = displays[i];
            }
        }
    }
    SDL_free(displays);
    if (want != NULL) {
        SDL_Log(chosen ? "NEON_DISPLAY=%s: using it" : "NEON_DISPLAY=%s: no such display, ignored", want);
    }
    return chosen;
}

/* Opens the window (on the chosen monitor) and the GPU device, and joins
 * them. False (logged) if any step fails; the caller then shuts down,
 * which is safe on whatever was created so far. */
static bool open_window_and_gpu(App *app, const char *title)
{
    /* Open a window at half the logical size, so it fits on any desktop.
     * HIGH_PIXEL_DENSITY asks for full-resolution pixels on HiDPI screens.
     * The window is created from a property set (SDL's "named arguments") so
     * it can be placed on a chosen monitor: see pick_display(). */
    app->display = pick_display();
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, GAME_WIDTH / 2);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, GAME_HEIGHT / 2);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
    /* A frame capture runs unattended: its window must not take the keyboard
     * from whatever else is being typed into (and their keys would end it). */
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FOCUSABLE_BOOLEAN, !capture_requested());
    if (app->display != 0) {
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(app->display));
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(app->display));
    }
    app->window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);   /* the window copied what it needed */
    if (app->window == NULL) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }

    /* Create the GPU device. We say we'll provide shaders as SPIR-V (the
     * format Vulkan uses). Passing 'true' turns on the GPU debug layer, which
     * reports GPU misuse. We only want that in Debug builds; CMake defines
     * NDEBUG for Release builds. */
#ifdef NDEBUG
    const bool gpu_debug = false;
#else
    const bool gpu_debug = true;
#endif
    app->gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, gpu_debug, NULL);
    if (app->gpu == NULL) {
        SDL_Log("SDL_CreateGPUDevice failed: %s", SDL_GetError());
        return false;
    }
    SDL_Log("GPU driver: %s", SDL_GetGPUDeviceDriver(app->gpu));

    /* Connect the window to the GPU device, so we can draw into the window. */
    if (!SDL_ClaimWindowForGPUDevice(app->gpu, app->window)) {
        SDL_Log("SDL_ClaimWindowForGPUDevice failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

/* The player's files: settings (save.cfg), achievements and stats, and the
 * top-10 tables. Every one is optional: a missing or damaged file just
 * means defaults. */
static void load_progress(App *app)
{
    kv_migrate_old_saves();   /* review N-01: saves from before the rename (first start only) */
    /* Settings and hi-scores. A missing or damaged file just means defaults. */
    if (save_default_path(app->save_path, sizeof app->save_path)) {
        save_read_file(&app->save, app->save_path);
    } else {
        app->save_path[0] = '\0';
        save_defaults(&app->save);
    }

    /* Achievements: definitions from data/ next to the executable (like the
     * assets), progress from the pref folder. Both are optional: without
     * the data file there are simply no achievements. */
    {
        char defs_path[1024];
        if (asset_path(defs_path, sizeof defs_path, "data/achievements.txt")) {
            achievements_load_defs(&app->achievements, defs_path);
        }
        stats_init(&app->stats);
        if (kv_pref_path("stats.cfg", app->stats_path, sizeof app->stats_path)) {
            stats_read_file(&app->stats, app->stats_path);   /* missing on the first run: all zero */
        } else {
            app->stats_path[0] = '\0';
        }
        if (kv_pref_path("achievements.cfg", app->achievements_path, sizeof app->achievements_path)) {
            achievements_read_progress(&app->achievements, app->achievements_path);
        } else {
            app->achievements_path[0] = '\0';
        }
    }
    toast_init(&app->toast);

    /* M13: the top-10 tables (scores.cfg). Hi-scores from before M13 (one
     * number per mode and difficulty, read from save.cfg) move into their
     * table once, as "..." with no wave, if that table is still empty. */
    if (kv_pref_path("scores.cfg", app->scores_path, sizeof app->scores_path)) {
        scores_read_file(&app->scores, app->scores_path);   /* missing on the first run: empty tables */
    } else {
        app->scores_path[0] = '\0';
        scores_clear(&app->scores);
    }
    for (int m = 0; m < MODE_COUNT; m++) {
        /* Not the Daily: an old Daily best was set on an older day's run,
         * and today's Daily table must only hold today's (M14 review). */
        if (m == MODE_DAILY) continue;
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            int old = app->save.legacy_hi_scores[m][d];
            if (old > 0 && scores_table(&app->scores, (GameMode)m, (Difficulty)d)->count == 0) {
                ScoreEntry e = { .score = old, .wave = 0, .ship = 0, .initials = "..." };
                scores_insert(&app->scores, (GameMode)m, (Difficulty)d, &e);
            }
        }
    }
    scores_set_today(&app->scores, app_today());
}

/* Sound is optional: without a device the game just stays silent. */
static void load_audio(App *app)
{
    if (audio_init(&app->audio)) {
        /* Any music that fails to load is skipped (silence instead). */
        for (int i = 0; i < MUSIC_COUNT; i++) {
            audio_load_music(&app->audio, i, APP_MUSIC_PATHS[i]);
            audio_load_music_calm(&app->audio, i, APP_MUSIC_CALM_PATHS[i]);
        }

        /* Sound effects use the retro synth (set 0, the default): the
         * generated Stable Audio candidates were compared in M4 and the
         * synth won. To try generated sounds again, put WAVs in
         * assets/sfx/<dir>/ and call audio_load_sfx_set(&app->audio, 1, "<dir>")
         * here and call audio_set_sfx_set(&app->audio, 1). */
    }
}

bool app_init(App *app, const char *title)
{
    /* Start from a known state. 'memset' writes zero into every byte of the
     * struct: pointers become NULL, bools become false, numbers become 0.
     *
     * 'sizeof *app' is the size of the thing 'app' POINTS TO (the App
     * struct), not the size of the pointer itself. This is a classic place to
     * slip up: 'sizeof app' would be just 8 (the size of a pointer). */
    memset(app, 0, sizeof *app);
    const Uint64 init_start = SDL_GetTicksNS();   /* for the "started in" log line */

    /* Bring up only the SDL subsystems we need. SDL functions return true on
     * success and false on failure, with details in SDL_GetError(). */
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    /* '&app->renderer' is the ADDRESS of the renderer that lives inside app.
     * renderer_init fills it in place. On any failure, app_shutdown is safe:
     * it checks each pointer for NULL. */
    if (!open_window_and_gpu(app, title) || !renderer_init(&app->renderer, app->gpu, app->window)) {
        app_shutdown(app);
        return false;
    }

    load_progress(app);

    /* Who hears about game events. The 'ctx' pointers are the addresses of
     * structs INSIDE app, so they stay valid until app_shutdown. Order
     * matters a little: sounds first, then achievements. */
    event_bus_init(&app->bus);
    event_bus_subscribe(&app->bus, sound_events_listener, &app->audio);
    event_bus_subscribe(&app->bus, achievements_listener, &app->achievements);
    event_bus_subscribe(&app->bus, stats_listener, &app->stats);

    /* Images are optional too: any that fail to load are drawn as vectors. */
    art_load(&app->art, app->gpu);
    load_audio(app);
    /* The Classic waves are data. If the file is missing or broken, the
     * set stays empty and Classic plays generated waves instead (logged). */
    char waves_path[1024];
    if (asset_path(waves_path, sizeof waves_path, "data/waves/classic.txt")) {
        wave_set_load(&app->classic_waves, waves_path);
    }

    input_init(&app->input);
    /* A world exists from the start (so nothing ever reads an
     * uninitialised one); app_start_game makes a fresh one per game. */
    GameSetup setup = {
        .mode       = MODE_CLASSIC,
        .difficulty = (Difficulty)app->save.settings.difficulty,
        .seed       = SDL_GetTicksNS(),
        .classic    = &app->classic_waves,
    };
    world_start(&app->world, &setup);

    app_apply_settings(app);
    app->running = true;
    SDL_Log("Started in %.0f ms", (double)(SDL_GetTicksNS() - init_start) / 1e6);
    state_reset(app, STATE_TITLE);   /* the game opens on the title screen */
    if (bench_requested()) {
        bench_start(app);   /* NEON_BENCH=1: measure, report, quit (core/bench.c) */
    } else if (capture_requested()) {
        capture_start(app); /* NEON_CAPTURE=<scene>: record, quit (core/capture.c) */
    }
    return true;
}

void app_run(App *app)
{
    /* Time is measured in nanoseconds as a 64-bit unsigned integer. That
     * holds about 584 years, so it won't overflow mid-game. */
    const double tick_seconds = 1.0 / (double)GAME_TICK_RATE;
    Uint64 previous_ns = SDL_GetTicksNS();
    double accumulator = 0.0;
    app->fps_timer_ns  = previous_ns;

    Uint64 last_frame_ns = previous_ns;
    while (app->running) {
        Uint64 now_ns = SDL_GetTicksNS();
        double frame_seconds = (double)(now_ns - previous_ns) / 1e9;
        previous_ns = now_ns;

        /* If the game stalls (e.g. the window was dragged), don't try to
         * catch up on hundreds of ticks at once: that can stall even longer,
         * a feedback loop known as the "spiral of death". Cap it. */
        if (frame_seconds > 0.25) {
            frame_seconds = 0.25;
        }
        /* Frame capture: game time moves on a fixed step per frame. */
        if (app->capture.active) {
            frame_seconds = 1.0 / (double)CAPTURE_FPS;
        }
        /* Game speed (accessibility, M10): during play, real time is fed in
         * slower (85% or 70%), so fewer ticks run per second. Every tick is
         * still the same fixed GAME_TICK_DT, so the rules behave exactly as
         * at full speed; there are just fewer of them each second. Menus and
         * the pause screen always run at full speed. */
        if (state_top(&app->states) == STATE_PLAY) {
            frame_seconds *= (double)save_speed_percent(app->save.settings.game_speed) / 100.0;
        }
        accumulator += frame_seconds;

        app_handle_events(app);

        Uint64 update_start = SDL_GetTicksNS();
        int ticks = 0;
        while (accumulator >= tick_seconds && app->running) {
            input_update(&app->input);   /* sample input once PER TICK */
            app_update(app, GAME_TICK_DT);
            accumulator -= tick_seconds;
            ticks++;
        }
        double update_ms = (double)(SDL_GetTicksNS() - update_start) / 1e6;

        /* How far we are into the next tick, from 0.0 to just under 1.0. */
        float alpha = (float)(accumulator / tick_seconds);
        double draw_ms = 0.0, submit_ms = 0.0;
        app_render(app, alpha, &draw_ms, &submit_ms);
        app_update_fps(app, now_ns);

        /* Benchmark mode (NEON_BENCH): what this whole frame cost. The frame
         * time runs from this frame's start to the previous one's start. */
        if (app->bench.active) {
            BenchFrame f = {
                .frame_ms  = (double)(now_ns - last_frame_ns) / 1e6,
                .update_ms = update_ms, .draw_ms = draw_ms, .submit_ms = submit_ms, .ticks = ticks,
            };
            bench_frame(app, &f);
        }
        capture_frame(app);   /* does nothing unless capturing */
        last_frame_ns = now_ns;
    }
}

void app_shutdown(App *app)
{
    /* Release things in the REVERSE order of creation. Every 'create'
     * needs a matching 'destroy'. Forgetting one is a leak, and ASan will
     * tell you about it when the program exits. */
    /* Keep settings and any new hi-score. (A failed init has no save path
     * yet, so nothing is written then.) */
    /* A benchmark or capture run saves nothing: they switch settings
     * (fullscreen, NATIVE, graphics) for themselves, and those must not
     * become the player's settings (game review §4). */
    if ((app->running || app->states.count > 0) && !bench_requested() && !capture_requested()) {
        app_record_progress(app);
        app_save(app);
    }
    capture_shutdown(&app->capture);
    input_shutdown(&app->input);
    audio_shutdown(&app->audio);   /* stops the audio thread before SDL_Quit */

    if (app->gpu != NULL) {
        /* Make sure the GPU has finished all submitted work before we
         * release resources it might still be using. */
        SDL_WaitForGPUIdle(app->gpu);
        art_release(&app->art, app->gpu);   /* loaded after the renderer, released before it */
        renderer_shutdown(&app->renderer);
        if (app->window != NULL) {
            SDL_ReleaseWindowFromGPUDevice(app->gpu, app->window);
        }
        SDL_DestroyGPUDevice(app->gpu);
        app->gpu = NULL;   /* clear the pointer so it can't be used again by mistake */
    }
    if (app->window != NULL) {
        SDL_DestroyWindow(app->window);
        app->window = NULL;
    }
    SDL_Quit();
}

/* ---------------------------------------------------------------------------
 * Private helpers
 * --------------------------------------------------------------------------- */

static void app_handle_events(App *app)
{
    /* SDL collects OS events (key presses, window close...) in a queue.
     * SDL_PollEvent copies the next one into 'event' and returns true, or
     * returns false when the queue is empty.
     *
     * We pass '&event' (the ADDRESS of our local variable) so SDL can write
     * into it. This is how C functions "return" more than one value. */
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {   /* window closed, or Ctrl+C in a terminal */
            /* Logged so an unexpected exit can be told apart from the
             * game's own (app_quit): SDL also sends this event for SIGINT
             * and SIGTERM, e.g. from a 'timeout' wrapper (game review §4). */
            SDL_Log("Quit requested from outside (window closed or a signal)");
            app->running = false;
        }
        /* Switching to another window mid-game pauses it. */
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST && state_top(&app->states) == STATE_PLAY) {
            state_push(app, STATE_PAUSE);
        }
        if (!app->capture.active) {   /* a capture plays by itself: no input */
            input_handle_event(&app->input, &event);
        }
    }
}

static void app_update(App *app, float dt)
{
    app->ui_time += dt;
    app->ui_ticks++;
    state_update(app, dt);   /* the top screen: title, play, pause or settings */

    /* The toast runs on top of every screen. The jingle plays when a
     * toast appears (not when it was queued), so sound and picture match. */
    if (toast_update(&app->toast, dt)) {
        app_ui_sound(app, SFX_ACHIEVEMENT);
    }
}

/* Draws one frame. 'draw_ms' gets the time spent building the vertex batch,
 * 'submit_ms' the time in renderer_end_frame (upload, waiting for a
 * swapchain image, recording the GPU passes): the benchmark reports both. */
/* M12: tells the background streamer what this frame needs. In a game (the
 * play or demo state at the bottom of the stack: pause and settings sit on
 * top of it) that's this wave's background, then the NEXT wave's (loaded
 * early, so it's ready when the wave changes), the last one (still fading
 * out during the intro) and the menus' nebula; otherwise just the nebula.
 * 4K files are used once the scene is drawn bigger than 1920 pixels. */
static void stream_backgrounds(App *app)
{
    ArtId want[12];   /* 3 backgrounds + nebula + up to 3 game planets + up to 3 menu planets */
    int   count = 0;
    StateId bottom = app->states.count > 0 ? app->states.items[0] : STATE_COUNT;
    bool in_game = (bottom == STATE_PLAY || bottom == STATE_DEMO);
    if (in_game) {
        int wave = SDL_max(app->world.wave, 1);
        want[count++] = art_background(wave);
        want[count++] = art_background(wave + 1);
        if (wave > 1) want[count++] = art_background(wave - 1);
    }
    want[count++] = ART_NEBULA;   /* the menus' backdrop: kept so leaving a game never shows a blank sky */
    /* M12: the planet drifting past now, and the next one. */
    SpaceView menu = space_menu_view((float)app->ui_ticks * GAME_TICK_DT);
    if (in_game) count += space_planets_wanted(&app->world.space, &want[count]);
    /* The menus' planets: on the title, and also over a game when a menu
     * with the backdrop is on top (settings opened from the pause menu). */
    StateId top = state_top(&app->states);
    if (!in_game || (top != STATE_PLAY && top != STATE_PAUSE && top != STATE_DEMO)) {
        count += space_planets_wanted(&menu, &want[count]);
    }
    bool hires = app->renderer.scene_width > (Uint32)GAME_WIDTH;
    art_stream(&app->art, app->gpu, want, count, hires);
}

static void app_render(App *app, float alpha, double *draw_ms, double *submit_ms)
{
    stream_backgrounds(app);
    Uint64 t0 = SDL_GetTicksNS();
    if (!renderer_begin_frame(&app->renderer)) {
        return;
    }
    state_draw(app, alpha);
    toast_draw(&app->toast, &app->renderer, app->ui_time);   /* above every screen */
    Uint64 t1 = SDL_GetTicksNS();
    renderer_end_frame(&app->renderer);
    Uint64 t2 = SDL_GetTicksNS();
    *draw_ms   = (double)(t1 - t0) / 1e6;
    *submit_ms = (double)(t2 - t1) / 1e6;
}

/* ---------------------------------------------------------------------------
 * Services for the states
 * --------------------------------------------------------------------------- */

void app_apply_settings(App *app)
{
    const Settings *s = &app->save.settings;

    /* Key bindings (M10): the rebindable actions take the saved keys. */
    for (int a = 0; a < ACTION_COUNT; a++) {
        if (!input_action_rebindable((Action)a)) continue;
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            app->input.keys[a][b] = (SDL_Scancode)s->keys[a][b];
            app->input.pads[a][b] = s->pads[a][b];
        }
    }

    app->art.sprites_enabled               = s->sprites;
    app->art.background_enabled            = s->background;
    app->renderer.postfx.bloom_enabled     = s->bloom;
    app->renderer.postfx.crt_enabled       = s->crt;
    app->renderer.cap_1080                 = !s->render_native;
    app->world.shake_strength = (float)s->shake / (float)SAVE_SHAKE_STEPS;
    app->renderer.style = (RenderStyle){
        .reduce_flashing = s->reduce_flashing,
        .colour_aid      = s->colour_aid,
        .hud_large       = s->hud_large,
    };

    /* Volume steps -> mixer gains. The maximum master gain (0.75) and music
     * gain (0.6) keep the defaults (8 and 5) at the levels tuned in M3/M4. */
    float master = (float)s->master_volume / (float)SAVE_VOLUME_STEPS * 0.75f;
    float music  = (float)s->music_volume  / (float)SAVE_VOLUME_STEPS * 0.6f;
    audio_set_volumes(&app->audio, master, music);

    /* Only touch the window when the setting actually changed. */
    if (s->fullscreen != app->fullscreen_applied) {
        if (s->fullscreen && app->display != 0) {
            /* Make sure fullscreen happens on the chosen monitor: move the
             * window there first (a no-op if it's already there). */
            SDL_SetWindowPosition(app->window, SDL_WINDOWPOS_CENTERED_DISPLAY(app->display),
                                  SDL_WINDOWPOS_CENTERED_DISPLAY(app->display));
        }
        if (SDL_SetWindowFullscreen(app->window, s->fullscreen)) {
            app->fullscreen_applied = s->fullscreen;
        } else {
            SDL_Log("SDL_SetWindowFullscreen failed: %s", SDL_GetError());
        }
    }
}

void app_save(App *app)
{
    if (app->save_path[0] != '\0') {
        save_write_file(&app->save, app->save_path);
    }
}

/* Today's LOCAL date (so "today" changes at the player's midnight) into
 * the caller's variables. Falls back to a fixed day if the clock can't be
 * read. */
static void local_date(int *year, int *month, int *day)
{
    SDL_Time now;
    SDL_DateTime dt;
    if (!SDL_GetCurrentTime(&now) || !SDL_TimeToDateTime(now, &dt, true)) {
        SDL_Log("Daily: can't read the date (%s)", SDL_GetError());
        *year = 2026; *month = 1; *day = 1;
        return;
    }
    *year = dt.year; *month = dt.month; *day = dt.day;
}

int app_today(void)
{
    int y, m, d;
    local_date(&y, &m, &d);
    return scores_date(y, m, d);
}

/* Today's Daily seed: the same for everyone all day. */
static Uint64 daily_seed(void)
{
    int y, m, d;
    local_date(&y, &m, &d);
    return wavegen_daily_seed(y, m, d);
}

MusicId app_music_for_world(const World *w)
{
    if (w->phase == PHASE_BONUS || w->phase == PHASE_BONUS_RESULT) return MUSIC_BONUS;
    return boss_active(&w->boss) ? MUSIC_BOSS : MUSIC_GAME;
}

bool app_ship_unlocked(const App *app, ShipType ship)
{
    return app->dev_unlock_all || app_ship_earned(app, ship);
}

bool app_ship_earned(const App *app, ShipType ship)
{
    const char *id = ship_def(ship)->unlock_id;
    if (id == NULL) return true;   /* always open */
    int index = achievements_find(&app->achievements, id);
    return index >= 0 && app->achievements.unlocked[index];
}

void app_start_game(App *app)
{
    Difficulty d    = (Difficulty)app->save.settings.difficulty;
    GameMode   mode = (GameMode)app->save.settings.mode;
    ShipType   ship = (ShipType)app->save.settings.ship;
    if (!app_ship_unlocked(app, ship)) ship = SHIP_VANGUARD;   /* the title never starts a locked ship; belt and braces */
    GameSetup setup = {
        .mode       = mode,
        .difficulty = d,
        .ship       = ship,
        /* A ship flown only thanks to the F8 cheat: the game counts as cheated. */
        .cheat_ship = !app_ship_earned(app, ship),
        /* A new seed every game, from the clock (Daily: from the date). A
         * fixed seed would replay the same game (the tests rely on that). */
        .seed       = (mode == MODE_DAILY) ? daily_seed()
                                           : SDL_GetTicksNS() ^ (Uint64)SDL_GetPerformanceCounter(),
        .classic    = &app->classic_waves,   /* borrowed: App outlives the World */
        /* With the F9 dev cheat on, the World is created already cheated, so
         * the "game started" events dispatched below are marked cheated too. */
        .infinite_lives = app->dev_infinite_lives,
        .speed_percent  = save_speed_percent(app->save.settings.game_speed),
    };
    if (mode == MODE_DAILY) scores_set_today(&app->scores, app_today());   /* a new day: a fresh Daily table */
    world_start(&app->world, &setup);
    app->world.hi_score = scores_best(&app->scores, app->world.mode, d);
    app_apply_settings(app);   /* world_init reset shake_strength */
    app_dispatch_events(app);  /* world_init emitted "game started" and "wave 1" */
}

void app_start_demo(App *app)
{
    /* A few fixed seeds, taken in turn, so each demo plays out differently
     * (but the same every time it comes round: handy when tuning the bot). */
    static const Uint64 DEMO_SEEDS[] = { 2027, 41, 777, 1984, 31337 };
    enum { DEMO_SEED_COUNT = sizeof DEMO_SEEDS / sizeof DEMO_SEEDS[0] };
    GameSetup setup = {
        .mode       = MODE_CLASSIC,
        .difficulty = DIFFICULTY_NORMAL,
        .seed       = DEMO_SEEDS[app->screens.demo.count % DEMO_SEED_COUNT],
        .classic    = &app->classic_waves,
        .demo       = true,
    };
    app->screens.demo.count++;
    /* The bot's own seed changes every demo (from the clock), so even the
     * same game seed plays out differently each time it comes round. */
    app_start_demo_with(app, &setup, SDL_GetTicksNS());
}

void app_start_demo_with(App *app, const GameSetup *setup, Uint64 bot_seed)
{
    world_start(&app->world, setup);
    app->world.hi_score = scores_best(&app->scores, app->world.mode, app->world.difficulty);   /* shown, never raised */
    app_apply_settings(app);   /* shake strength etc. (world_start reset them) */
    app_dispatch_events(app);  /* marked as cheated: only the sounds react */
    demo_bot_init(&app->screens.demo.bot, bot_seed);
    /* A zeroed Input: nothing held. Its gamepad pointers are all NULL, so
     * it owns nothing and never needs input_shutdown. */
    SDL_memset(&app->screens.demo.input, 0, sizeof app->screens.demo.input);
    app->screens.demo.time = 0.0f;
}

static void save_achievements(App *app)
{
    if (app->achievements_path[0] != '\0') {
        achievements_write_progress(&app->achievements, app->achievements_path);
    }
}

int app_score_rank(const App *app)
{
    /* A run that used a dev cheat at ANY point never makes the tables, even
     * with points scored before the cheat was switched on: the whole run is
     * void. The same goes for a run slowed by the game speed setting (M10)
     * and the demo (world_hiscore_counts covers all three). */
    const World *w = &app->world;
    if (!world_hiscore_counts(w)) return -1;
    return scores_rank(&app->scores, w->mode, w->difficulty, w->score);
}

int app_submit_score(App *app, const char *initials)
{
    const World *w = &app->world;
    if (!world_hiscore_counts(w)) return -1;
    ScoreEntry e = { .score = w->score, .wave = w->wave, .ship = (int)w->ship };
    /* snprintf copies at most sizeof - 1 chars and always ends with '\0'. */
    SDL_snprintf(e.initials, sizeof e.initials, "%s", initials);
    int rank = scores_insert(&app->scores, w->mode, w->difficulty, &e);
    SDL_snprintf(app->scores.last_initials, sizeof app->scores.last_initials, "%s", e.initials);
    scores_clean_initials(app->scores.last_initials);
    app->scores.dirty = true;
    app_record_progress(app);   /* writes scores.cfg now: a crash later can't lose it */
    return rank;
}

void app_record_progress(App *app)
{
    /* M14 review: a failed write (read-only folder, full disk) leaves the
     * data dirty, and the game-over screen calls this every tick: retry at
     * most every few seconds instead of 60 times a second. */
    const Uint64 now = SDL_GetTicksNS();
    if (now < app->progress_retry_ns) return;
    if (app->scores.dirty && app->scores_path[0] != '\0') {
        scores_write_file(&app->scores, app->scores_path);
    }
    if (app->achievements.dirty) {
        save_achievements(app);
    }
    if (app->stats.dirty && app->stats_path[0] != '\0') {
        stats_write_file(&app->stats, app->stats_path);
    }
    bool still_dirty = (app->scores.dirty && app->scores_path[0] != '\0') || (app->achievements.dirty && app->achievements_path[0] != '\0') ||
                       (app->stats.dirty && app->stats_path[0] != '\0');
    if (still_dirty) app->progress_retry_ns = now + 5000000000ull;   /* 5 s */
}

void app_dispatch_events(App *app)
{
    event_bus_dispatch(&app->bus, &app->world.events);

    /* Anything unlock? Toast each one, and save right away: an unlock is
     * rare, and the player shouldn't lose it if the game crashes. */
    bool unlocked = false;
    int i;
    while ((i = achievements_pop_unlocked(&app->achievements)) >= 0) {
        SDL_Log("Achievement unlocked: %s", app->achievements.defs[i].name);
        toast_push(&app->toast, app->achievements.defs[i].name);
        unlocked = true;
    }
    if (unlocked) {
        save_achievements(app);
    }
}

void app_ui_sound(App *app, SfxId id)
{
    audio_play(&app->audio, id, 1.0f, 0.0f);
}

void app_play_music(App *app, MusicId id)
{
    if (app->audio.music_current != (int)id) {
        audio_play_music(&app->audio, (int)id);
    }
    /* The menus always play their track in full; in a game, states/play.c
     * sets the intensity from the World every tick. */
    if (id == MUSIC_MENU) {
        audio_set_music_intensity(&app->audio, 1.0f);
    }
}

void app_quit(App *app)
{
    SDL_Log("Quitting (the game's own exit)");
    app->running = false;
}

/* Once a second, put the measured frame rate in the window title. */
static void app_update_fps(App *app, Uint64 now_ns)
{
    app->fps_frames++;
    Uint64 elapsed = now_ns - app->fps_timer_ns;
    if (elapsed >= SDL_NS_PER_SECOND) {
        char title[64];
        double fps = (double)app->fps_frames * 1e9 / (double)elapsed;
        snprintf(title, sizeof title, "Neon Bulwark  |  %.0f fps", fps);
        SDL_SetWindowTitle(app->window, title);
        app->fps_frames   = 0;
        app->fps_timer_ns = now_ns;
    }
}
