/* =============================================================================
 * core/bench.h: the benchmark mode (M10 stage 6, performance pass)
 *
 * Start the game with the environment variable NEON_BENCH=1 and it measures
 * itself instead of waiting for a player: fullscreen, vsync OFF (so a frame
 * takes as long as it really costs, not 1/60 s), and a fixed list of scenes
 * played by the demo bot (the title, wave 1, a late Insane wave, the busiest
 * boss, a particle storm, and that boss again with glow off, CRT on and
 * vector graphics). Each scene warms up, then is measured; the report goes
 * to the log (stderr) and the game quits by itself.
 *
 * Measured per scene:
 *   frame time   average, percentiles (50/95/99 %) and the worst frame
 *   update       the fixed ticks this frame (game rules, input, events)
 *   draw         building the vertex batch (all the *_draw functions)
 *   submit       renderer_end_frame: upload, wait for a swapchain image,
 *                record the GPU passes. A big "submit" with a small
 *                update + draw means the GPU (or the display) is the limit.
 *   peaks        vertices and draw runs per frame (vs the renderer's fixed
 *                limits), particles and enemy shots alive.
 *
 * No allocation: the frame times go into a fixed histogram (0.02 ms bins).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>

struct App;   /* app.h includes this file, so only a forward declaration here */

enum {
    BENCH_BINS = 2500,   /* 0.02 ms each: 0 .. 50 ms; slower frames go in the last bin */
};

/* What one frame cost, in milliseconds. */
typedef struct BenchFrame {
    double frame_ms;    /* start of this frame to the start of the next */
    double update_ms;
    double draw_ms;
    double submit_ms;
    int    ticks;       /* game ticks run in this frame (often 0 at high frame rates) */
} BenchFrame;

/* (Bench's per-scene numbers are reset by each scene's setup.) */
typedef struct Bench {
    bool   active;          /* NEON_BENCH was set */
    int    scene;           /* index into the scene table */
    double scene_time;      /* real seconds spent in this scene */
    double storm_timer;     /* particle storm: seconds until the next burst */

    /* This scene's numbers (reset at each scene). */
    Uint32 hist[BENCH_BINS];
    Uint64 frames;
    double frame_sum, frame_max;
    double update_sum, draw_sum, submit_sum;
    double update_max, draw_max, submit_max;
    Uint64 ticks;           /* game ticks run while measuring (update_sum is their total) */
    Uint32 max_vertices, max_runs;
    int    max_particles, max_enemy_shots;
} Bench;

/* True if NEON_BENCH is set in the environment. */
bool bench_requested(void);

/* Sets up the first scene (call at the end of app_init). */
void bench_start(struct App *app);

/* Records one finished frame and moves through the scenes; quits the game
 * after the last one. Call once per rendered frame. */
void bench_frame(struct App *app, const BenchFrame *f);
