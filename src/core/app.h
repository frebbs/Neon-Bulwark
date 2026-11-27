/* =============================================================================
 * core/app.h: the application object (window, GPU device, main loop)
 *
 * A ".h" header file is the PUBLIC face of a module. It declares what exists
 * (types and function signatures) so other .c files can use them. The actual
 * code lives in app.c. Anything not declared here stays private to app.c.
 * ============================================================================= */

/* An "include guard". If two files both #include "app.h", the compiler would
 * otherwise see these declarations twice and complain. #pragma once tells it
 * to read this file only once per .c file. */
#pragma once

#include <stdbool.h>   /* gives us the 'bool' type with 'true' and 'false' */
#include <SDL3/SDL.h>

#include "input/input.h"
#include "render/renderer.h"
#include "game/world.h"
#include "game/demo_bot.h"
#include "core/bench.h"
#include "core/capture.h"
#include "game/art.h"
#include "systems/save.h"
#include "states/state.h"
#include "ui/menu.h"
#include "audio/audio.h"
#include "core/events.h"
#include "systems/achievements.h"
#include "systems/stats.h"
#include "ui/toast.h"
#include "states/screens.h"
#include "systems/scores.h"

/* A 'struct' groups related variables into one type.
 *
 * Notice that 'window' and 'gpu' are POINTERS (the '*'). SDL creates those
 * objects internally and only hands us their address. We never see inside
 * them. We just pass the pointer back to SDL functions. This is called an
 * "opaque handle", and it's a very common C pattern.
 *
 * 'renderer', 'input' and 'world' are NOT pointers. They are whole structs
 * embedded inside App, so App's memory contains them directly. */
typedef struct App {
    SDL_Window    *window;   /* the OS window; we must destroy it         */
    SDL_GPUDevice *gpu;      /* the GPU device (Vulkan underneath)        */
    Renderer       renderer;
    Input          input;
    World          world;
    WaveSet        classic_waves;   /* data/waves/classic.txt; empty if it couldn't be read
                                     * (Classic then plays generated waves). The World borrows it. */
    Art            art;      /* generated sprites/background (GPU textures) */
    Audio          audio;    /* sound mixer; silent if no audio device */
    bool           running;  /* the main loop keeps going while this is true */

    /* Settings and hi-scores, loaded at start-up and written when they
     * change. save_path is empty if SDL has no pref path (nothing is saved). */
    SaveData       save;
    char           save_path[1024];
    bool           fullscreen_applied;   /* the fullscreen state the window is in */
    SDL_DisplayID  display;              /* monitor chosen with NEON_DISPLAY, 0 = the desktop's choice */
    bool           dev_infinite_lives;   /* F9 dev cheat (Debug builds only); survives new games */
    bool           dev_unlock_all;       /* F8 dev cheat on the title (M11): every ship flyable this session; never saved */

    /* The event bus: after every tick the World's events go to these
     * listeners (sounds, achievements). It holds BORROWED pointers to
     * app->audio and app->achievements, which live as long as App does. */
    EventBus       bus;
    Achievements   achievements;              /* definitions + progress */
    char           achievements_path[1024];   /* progress file; empty = not saved */
    Toast          toast;                     /* "ACHIEVEMENT UNLOCKED" popup */
    Stats          stats;                     /* M10: lifetime statistics (a bus listener too) */
    char           stats_path[1024];          /* stats.cfg; empty = not saved */
    Scores         scores;                    /* M13: the top-10 tables (scores.cfg) */
    char           scores_path[1024];         /* empty = not saved */
    Uint64         progress_retry_ns;         /* M14: after a failed write, don't try again before this (SDL_GetTicksNS) */

    /* Screens. The stack of what's showing, and each screen's own data
     * (states/screens.h, M13: was loose fields here, TD-019). The data lives
     * here, not in the screen, so a screen keeps its selection when it's
     * covered and uncovered again. */
    StateStack     states;
    Screens        screens;
    Bench          bench;                  /* M10 stage 6: NEON_BENCH=1 benchmark mode */
    Capture        capture;                /* NEON_CAPTURE=<scene>: record frames for the README */
    bool           show_stats;             /* M10: the achievements screen shows the STATS page */
    float          ui_time;   /* seconds since start, for menu animations */
    Uint64         ui_ticks;  /* ticks since start, for the menu backdrop  */

    /* Frame-rate counter, shown in the window title. */
    Uint64 fps_timer_ns;
    int    fps_frames;
} App;

/* Function declarations ("prototypes").
 *
 * Every function takes 'App *app': a pointer to an App that the CALLER owns.
 * Passing a pointer (8 bytes) instead of the whole struct means:
 *   1. no copy is made, and
 *   2. the function can MODIFY the caller's App (e.g. set app->running = false).
 * If we passed 'App app' by value, the function would get a private copy and
 * its changes would vanish when it returned. */
bool app_init(App *app, const char *title);
void app_run(App *app);
void app_shutdown(App *app);

/* ---- Services for the screens in states/ ----------------------------- */

typedef enum MusicId {
    MUSIC_MENU,   /* title and menus: dark_120 */
    MUSIC_GAME,   /* gameplay: dark_128 */
    MUSIC_BOSS,   /* boss waves: dark_136 (the spare loop kept for this) */
    MUSIC_BONUS,  /* M12: bonus stages: bonus_144 (provisional pick) */
    MUSIC_COUNT
} MusicId;

/* Pushes app->save.settings into the renderer, art, audio, world and
 * window. Call after changing a setting. */
void app_apply_settings(App *app);

/* Writes app->save to disk (does nothing without a save path). */
void app_save(App *app);

/* Starts a new game in the mode and on the difficulty in the settings,
 * in the chosen ship (the Vanguard if that one is still locked). */
void app_start_game(App *app);

/* M12: the track a game in this state should play: the bonus music during
 * a bonus stage and its score card, the boss music while a boss is on
 * screen, the game music otherwise. */
MusicId app_music_for_world(const World *w);

/* M11: whether 'ship' may be flown: it has no unlock, the player has
 * unlocked its achievement, or the F8 dev cheat is on. */
bool app_ship_unlocked(const App *app, ShipType ship);

/* M11: whether the player has really EARNED 'ship' (the cheat aside). */
bool app_ship_earned(const App *app, ShipType ship);

/* Starts a demo game (attract mode) in app->world, for the bot to play:
 * Classic on Normal, a different seed each time, nothing saved. */
void app_start_demo(App *app);

/* The same with a chosen setup and bot seed (the benchmark uses it). The
 * setup's 'demo' flag should be set, so nothing the run does counts. */
void app_start_demo_with(App *app, const GameSetup *setup, Uint64 bot_seed);

/* Writes the score tables, achievement progress and stats if they changed.
 * Cheap and safe to call every tick: it only writes files when something
 * changed. */
void app_record_progress(App *app);

/* M13: today's local date as yyyymmdd (the Daily's day). */
int app_today(void);

/* M13: the place (0 = first) the game that just ended takes in its top-10
 * table, or -1 if it doesn't make it (or doesn't count: cheats, slowed
 * speed, the demo). */
int app_score_rank(const App *app);

/* M13: puts the game that just ended into its table under 'initials' and
 * saves the tables. Returns its place, or -1. */
int app_submit_score(App *app, const char *initials);

/* Hands the World's events from the last update to every listener on the
 * bus, then shows a toast (and saves) for each newly unlocked achievement.
 * Call after every world_update / world_init. */
void app_dispatch_events(App *app);

/* Plays a user-interface sound in the centre. */
void app_ui_sound(App *app, SfxId id);

/* Switches music (does nothing if that track is already playing). */
void app_play_music(App *app, MusicId id);

void app_quit(App *app);
