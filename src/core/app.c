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

#include <stdio.h>   /* snprintf */
#include <string.h>  /* memset   */
#include "core/config.h"

/* 'static' on a function means it's PRIVATE to this .c file. Other files
 * can't call it, and the name can't clash with a function elsewhere. Make
 * every helper static unless it's meant to be part of the module's API. */
static void app_handle_events(App *app);
static void app_update(App *app, float dt);
static void app_render(App *app, float alpha);
static void app_update_fps(App *app, Uint64 now_ns);

/* Music loops, loaded into the mixer's music slots 0, 1, 2. */
enum { APP_MUSIC_COUNT = 3 };
static const char *const APP_MUSIC_PATHS[APP_MUSIC_COUNT] = {
    "assets/music/dark_120.ogg",
    "assets/music/dark_128.ogg",
    "assets/music/dark_136.ogg",
};

bool app_init(App *app, const char *title)
{
    /* Start from a known state. 'memset' writes zero into every byte of the
     * struct: pointers become NULL, bools become false, numbers become 0.
     *
     * 'sizeof *app' is the size of the thing 'app' POINTS TO (the App
     * struct), not the size of the pointer itself. This is a classic place to
     * slip up: 'sizeof app' would be just 8 (the size of a pointer). */
    memset(app, 0, sizeof *app);

    /* Bring up only the SDL subsystems we need. SDL functions return true on
     * success and false on failure, with details in SDL_GetError(). */
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    /* Open a window at half the logical size, so it fits on any desktop.
     * HIGH_PIXEL_DENSITY asks for full-resolution pixels on HiDPI screens. */
    app->window = SDL_CreateWindow(title, GAME_WIDTH / 2, GAME_HEIGHT / 2,
                                   SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (app->window == NULL) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        app_shutdown(app);   /* safe: shutdown checks each pointer for NULL */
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
        app_shutdown(app);
        return false;
    }
    SDL_Log("GPU driver: %s", SDL_GetGPUDeviceDriver(app->gpu));

    /* Connect the window to the GPU device, so we can draw into the window. */
    if (!SDL_ClaimWindowForGPUDevice(app->gpu, app->window)) {
        SDL_Log("SDL_ClaimWindowForGPUDevice failed: %s", SDL_GetError());
        app_shutdown(app);
        return false;
    }

    /* '&app->renderer' is the ADDRESS of the renderer that lives inside app.
     * renderer_init fills it in place. */
    if (!renderer_init(&app->renderer, app->gpu, app->window)) {
        app_shutdown(app);
        return false;
    }

    app->music_track = 1;   /* start with dark_128 */

    /* Images are optional too: any that fail to load are drawn as vectors. */
    art_load(&app->art, app->gpu);

    /* Sound is optional: without a device the game just stays silent. */
    if (audio_init(&app->audio)) {
        /* Music candidates (F6 cycles them while we pick one). Any that
         * fail to load are skipped. */
        for (int i = 0; i < APP_MUSIC_COUNT; i++) {
            audio_load_music(&app->audio, i, APP_MUSIC_PATHS[i]);
        }
        audio_play_music(&app->audio, app->music_track);

        /* Sound effects use the retro synth (set 0, the default): the
         * generated Stable Audio candidates were compared in M4 and the
         * synth won. To try generated sounds again, put WAVs in
         * assets/sfx/<dir>/ and call audio_load_sfx_set(&app->audio, 1, "<dir>")
         * here; F7 then switches sets and keys 1-8 audition the sounds. */
    }

    input_init(&app->input);
    /* Seed the game from the clock for now; a fixed seed would replay the same game. */
    world_init(&app->world, SDL_GetTicksNS() ^ (Uint64)SDL_GetPerformanceCounter());

    app->running = true;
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
        accumulator += frame_seconds;

        app_handle_events(app);

        while (accumulator >= tick_seconds && app->running) {
            input_update(&app->input);   /* sample input once PER TICK */
            app_update(app, GAME_TICK_DT);
            accumulator -= tick_seconds;
        }

        /* How far we are into the next tick, from 0.0 to just under 1.0. */
        float alpha = (float)(accumulator / tick_seconds);
        app_render(app, alpha);
        app_update_fps(app, now_ns);
    }
}

void app_shutdown(App *app)
{
    /* Release things in the REVERSE order of creation. Every 'create'
     * needs a matching 'destroy'. Forgetting one is a leak, and ASan will
     * tell you about it when the program exits. */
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
            app->running = false;
        }
        /* F2 toggles bloom: a developer switch for comparing the look.
         * 'repeat' is true for the auto-repeat events a held key sends. */
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_F2) {
            app->renderer.postfx.bloom_enabled = !app->renderer.postfx.bloom_enabled;
            SDL_Log("Bloom %s", app->renderer.postfx.bloom_enabled ? "on" : "off");
        }
        /* F3 toggles the CRT look (scanlines, colour fringing, vignette). */
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_F3) {
            app->renderer.postfx.crt_enabled = !app->renderer.postfx.crt_enabled;
            SDL_Log("CRT %s", app->renderer.postfx.crt_enabled ? "on" : "off");
        }
        /* F7 cycles the sound set: 0 = retro synth, 1.. = loaded sample sets. */
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_F7) {
            int set = (app->audio.sfx_set + 1) % AUDIO_MAX_SFX_SETS;
            audio_set_sfx_set(&app->audio, set);
            SDL_Log("Sound set %d%s (sounds a set doesn't have play from the synth)", set,
                    set == AUDIO_SFX_SET_RETRO ? " (retro synth)" : "");
        }
        /* Keys 1-8 play each sound once (to audition a set without having
         * to make it happen in the game). SDLK_1 .. SDLK_8 are consecutive
         * numbers, so 'key - SDLK_1' is 0 for '1', 1 for '2', ... */
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
            event.key.key >= SDLK_1 && event.key.key < SDLK_1 + SFX_COUNT) {
            SfxId id = (SfxId)(event.key.key - SDLK_1);
            audio_play(&app->audio, id, 1.0f, 0.0f);
            SDL_Log("Sound %d: %s", (int)id + 1, sfx_name(id));
        }
        /* F6 switches to the next music track (comparing candidates). */
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_F6) {
            app->music_track = (app->music_track + 1) % APP_MUSIC_COUNT;
            audio_play_music(&app->audio, app->music_track);
            SDL_Log("Music: %s", APP_MUSIC_PATHS[app->music_track]);
        }
        /* F4 switches between generated sprites and the vector shapes,
         * F5 toggles the nebula background (to compare the looks). */
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_F4) {
            app->art.sprites_enabled = !app->art.sprites_enabled;
            SDL_Log("Sprites %s", app->art.sprites_enabled ? "on" : "off (vectors)");
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_F5) {
            app->art.background_enabled = !app->art.background_enabled;
            SDL_Log("Nebula background %s", app->art.background_enabled ? "on" : "off");
        }
        input_handle_event(&app->input, &event);
    }
}

static void app_update(App *app, float dt)
{
    /* No pause menu yet, so the menu action quits (see TECH_DEBT.md TD-003). */
    if (input_pressed(&app->input, ACTION_MENU)) {
        app->running = false;
        return;
    }
    world_update(&app->world, &app->input, dt);

    /* Play the sounds the game rules asked for during this tick. */
    for (int i = 0; i < app->world.cue_count; i++) {
        const SoundCue *c = &app->world.cues[i];
        audio_play(&app->audio, c->id, c->volume, c->pan);
    }
}

static void app_render(App *app, float alpha)
{
    if (!renderer_begin_frame(&app->renderer)) {
        return;
    }
    world_draw(&app->world, &app->renderer, &app->art, alpha);
    renderer_end_frame(&app->renderer);
}

/* Once a second, put the measured frame rate in the window title. */
static void app_update_fps(App *app, Uint64 now_ns)
{
    app->fps_frames++;
    Uint64 elapsed = now_ns - app->fps_timer_ns;
    if (elapsed >= SDL_NS_PER_SECOND) {
        char title[64];
        double fps = (double)app->fps_frames * 1e9 / (double)elapsed;
        snprintf(title, sizeof title, "Neon Invaders  |  %.0f fps", fps);
        SDL_SetWindowTitle(app->window, title);
        app->fps_frames   = 0;
        app->fps_timer_ns = now_ns;
    }
}
