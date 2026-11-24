/* =============================================================================
 * core/app.c: creates the window and GPU device, runs the main loop, and
 * cleans everything up again.
 *
 * Milestone 0 only clears the screen to a dark colour every frame. Later
 * milestones add the fixed-timestep update, input and rendering here.
 * ============================================================================= */

#include "core/app.h"

#include <string.h>  /* memset */

/* 'static' on a function means it's PRIVATE to this .c file. Other files
 * can't call it, and the name can't clash with a function elsewhere. Make
 * every helper static unless it's meant to be part of the module's API. */
static void app_handle_events(App *app);
static void app_render(App *app);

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
    app->window = SDL_CreateWindow(title,
                                   APP_LOGICAL_WIDTH / 2, APP_LOGICAL_HEIGHT / 2,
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

    /* VSYNC is the default present mode: one frame per monitor refresh. */
    app->running = true;
    return true;
}

void app_run(App *app)
{
    /* The main loop: handle input, then draw, repeated until we quit.
     * Swapchain acquisition (inside app_render) waits for vsync, so this
     * loop naturally runs at the monitor's refresh rate (60 Hz for you). */
    while (app->running) {
        app_handle_events(app);
        app_render(app);
        app->frame_count++;
    }
}

void app_shutdown(App *app)
{
    /* Release things in the REVERSE order of creation. The window was
     * claimed by the GPU device, so we unclaim it before destroying either.
     *
     * Every 'create' needs a matching 'destroy'. Forgetting one is a leak,
     * and ASan will tell you about it when the program exits. */
    if (app->gpu != NULL) {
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
        switch (event.type) {
        case SDL_EVENT_QUIT:            /* window closed, or Ctrl+C in a terminal */
            app->running = false;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (event.key.key == SDLK_ESCAPE) {
                app->running = false;
            }
            break;
        default:
            break;
        }
    }
}

static void app_render(App *app)
{
    /* GPU work is recorded into a "command buffer" and then submitted in one
     * go. The GPU runs it later, in parallel with our CPU code. */
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(app->gpu);
    if (cmd == NULL) {
        SDL_Log("SDL_AcquireGPUCommandBuffer failed: %s", SDL_GetError());
        return;
    }

    /* The swapchain texture is the image that will appear in the window this
     * frame. It can be NULL (e.g. when the window is minimised); then we
     * draw nothing and just submit the empty command buffer. */
    SDL_GPUTexture *swapchain = NULL;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, app->window, &swapchain, NULL, NULL)) {
        SDL_Log("SDL_WaitAndAcquireGPUSwapchainTexture failed: %s", SDL_GetError());
    }

    if (swapchain != NULL) {
        /* '= {0}' zero-initialises every field of the struct; we then set
         * the ones we care about. LOADOP_CLEAR = "start by filling with
         * clear_color". STOREOP_STORE = "keep the result". */
        SDL_GPUColorTargetInfo target = {0};
        target.texture     = swapchain;
        target.clear_color = (SDL_FColor){ 0.02f, 0.01f, 0.06f, 1.0f }; /* deep space purple */
        target.load_op     = SDL_GPU_LOADOP_CLEAR;
        target.store_op    = SDL_GPU_STOREOP_STORE;

        /* An empty render pass: just the clear. Drawing goes in here later. */
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &target, 1, NULL);
        SDL_EndGPURenderPass(pass);
    }

    SDL_SubmitGPUCommandBuffer(cmd);
}
