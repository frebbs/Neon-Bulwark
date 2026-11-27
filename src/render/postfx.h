/* =============================================================================
 * render/postfx.h: HDR render target, bloom and tone mapping
 *
 * Instead of drawing shapes straight into the window, the renderer draws
 * them into an off-screen "scene" texture. Afterwards this module turns that
 * texture into the final image in a few full-screen passes:
 *
 *   scene (HDR) --down--> bloom[0] --down--> bloom[1] ... --down--> bloom[N-1]
 *                                                                     |
 *   bloom[0] <--up+add-- bloom[1] <--up+add-- ...  <-----------------+
 *      |
 *   composite: scene + bloom * strength -> tone map -> window (letterboxed)
 *
 * WHY HDR? The scene texture stores each colour channel as a 16-bit FLOAT,
 * not an 8-bit 0..255 number. Floats can hold values above 1.0, so a neon
 * tube can be "brighter than white". Those bright values are what make the
 * bloom glow strongly, and the tone-mapping step at the end squeezes the
 * whole range back into what a monitor can show (0..1).
 *
 * ANTI-ALIASING (MSAA): without it, a thin diagonal line covers pixels either
 * fully or not at all, giving "stair-step" edges. With 4x multisampling the
 * GPU tests 4 points inside every pixel and stores up to 4 colours per
 * pixel, so a pixel half-covered by a line ends up half-coloured. Shapes
 * are drawn into the multisampled texture 'scene_msaa'; at the end of that
 * pass the GPU "resolves" it (averages each pixel's samples) into 'scene',
 * a normal texture the bloom passes can read.
 *
 * WHY THE MIP CHAIN? Blurring a big area directly needs a huge filter.
 * Halving the image several times and blurring a little at each size, then
 * adding the sizes back together, gives a wide, smooth glow very cheaply.
 * (This is the technique used in many modern games, e.g. "Call of Duty:
 * Advanced Warfare" as presented at SIGGRAPH 2014.)
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>

/* 16-bit float RGBA: 8 bytes per pixel, values above 1.0 allowed. */
#define POSTFX_HDR_FORMAT SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT

/* Samples per pixel for anti-aliasing. 4 is supported by every desktop GPU
 * and gives most of the benefit; 8 costs twice the memory for little gain. */
#define POSTFX_MSAA_SAMPLES SDL_GPU_SAMPLECOUNT_4

/* At most this many half-size bloom levels. 1080p uses all 6:
 * 960x540, 480x270, 240x135, 120x67, 60x33, 30x16. */
enum { POSTFX_MAX_BLOOM_LEVELS = 6 };

typedef struct PostFx {
    /* BORROWED: the App owns the device. */
    SDL_GPUDevice *gpu;

    /* OWNED, created once in postfx_init. */
    SDL_GPUGraphicsPipeline *down_pipeline;      /* scene/bloom[i] -> bloom[i+1] (half size) */
    SDL_GPUGraphicsPipeline *up_pipeline;        /* bloom[i+1] added onto bloom[i]           */
    SDL_GPUGraphicsPipeline *composite_pipeline; /* scene + bloom -> window                   */
    SDL_GPUSampler          *sampler;            /* linear filtering, clamp at the edges     */
    SDL_GPUSampleCount       sample_count;       /* MSAA samples for the scene: 4, or 1 if unsupported */

    /* OWNED, (re)created by postfx_resize whenever the output size changes.
     * The whole group is released together, so either all exist or none. */
    SDL_GPUTexture *scene_msaa;                  /* shapes are drawn here; NULL without MSAA */
    SDL_GPUTexture *scene;                       /* resolved (or directly drawn) scene, read by bloom */
    Uint32          width, height;               /* size of 'scene' in pixels */
    SDL_GPUTexture *bloom[POSTFX_MAX_BLOOM_LEVELS];
    Uint32          bloom_width[POSTFX_MAX_BLOOM_LEVELS];
    Uint32          bloom_height[POSTFX_MAX_BLOOM_LEVELS];
    int             bloom_levels;                /* how many of bloom[] are in use */

    /* Settings (plain values, changeable at any time). */
    bool  bloom_enabled;
    bool  crt_enabled;      /* scanlines + colour fringing + vignette (off by default) */
    float bloom_strength;   /* how much of the blurred image is added back */
    float bloom_threshold;  /* brightness (0..) below which pixels don't bloom */
    float exposure;         /* overall brightness before tone mapping      */
} PostFx;

/* 'output_format' is the window's (swapchain's) pixel format, which the
 * final composite pass writes into. */
bool postfx_init(PostFx *fx, SDL_GPUDevice *gpu, SDL_GPUTextureFormat output_format);
void postfx_shutdown(PostFx *fx);

/* Fills in '*info' (the caller's struct, passed by pointer so we can write
 * into it) to describe where the scene pass should draw: the MSAA texture
 * with a resolve into 'scene', or 'scene' directly when MSAA is off. The
 * pass clears to black first. */
void postfx_scene_target(const PostFx *fx, SDL_GPUColorTargetInfo *info);

/* Makes sure the scene and bloom textures are 'width' x 'height' pixels.
 * Does nothing when they already are, so it's cheap to call every frame.
 * Returns false if the textures couldn't be created. */
bool postfx_resize(PostFx *fx, Uint32 width, Uint32 height);

/* Records the bloom and composite passes into 'cmd'. Reads fx->scene (which
 * the caller has drawn into) and writes the final image into 'output',
 * inside 'viewport' (the letterboxed game area). The rest of 'output' is
 * cleared to black. */
void postfx_apply(PostFx *fx, SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *output,
                  const SDL_GPUViewport *viewport);

/* Only the last pass of postfx_apply: scene + the bloom made by the latest
 * postfx_apply -> tone map -> 'output'. Frame capture (core/capture.c) calls
 * it a second time, into its own 1920x1080 texture, so the bloom is not
 * computed twice. */
void postfx_composite(PostFx *fx, SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *output,
                      const SDL_GPUViewport *viewport);
