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

/* The game's logical resolution. We design everything as if the screen were
 * 1920x1080, then scale that to whatever window size the player actually has.
 * 'enum' constants are a tidy way to name integers. */
enum {
    APP_LOGICAL_WIDTH  = 1920,
    APP_LOGICAL_HEIGHT = 1080,
};

/* A 'struct' groups related variables into one type.
 *
 * Notice that 'window' and 'gpu' are POINTERS (the '*'). SDL creates those
 * objects internally and only hands us their address. We never see inside
 * them. We just pass the pointer back to SDL functions. This is called an
 * "opaque handle", and it's a very common C pattern. */
typedef struct App {
    SDL_Window    *window;   /* the OS window; owned by SDL, we must destroy it */
    SDL_GPUDevice *gpu;      /* the GPU device (Vulkan underneath)              */
    bool           running;  /* the main loop keeps going while this is true    */
    Uint64         frame_count;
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
