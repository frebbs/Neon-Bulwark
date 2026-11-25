/* =============================================================================
 * render/renderer.h: a simple 2D shape batcher on top of SDL_GPU
 *
 * How it works, in short:
 *   1. renderer_begin_frame() gives us a block of memory to write vertices into.
 *   2. Game code calls renderer_triangle() / renderer_rect() many times. Each
 *      call just appends vertices to that memory; nothing is drawn yet.
 *   3. renderer_end_frame() sends ALL the vertices to the GPU and draws them
 *      with ONE draw call.
 * Collecting everything into one big draw is called BATCHING. GPUs are very
 * fast at drawing lots of triangles at once and slow at many small requests.
 *
 * Coordinates are in logical game units (see core/config.h), with (0,0) at
 * the TOP-LEFT and y growing DOWNWARDS, like most 2D games.
 *
 * Shapes go into an HDR texture first and the PostFx module (postfx.h)
 * turns that into the final, bloomed image in the window.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>
#include "core/math.h"
#include "render/postfx.h"

/* An RGBA colour (a = opacity, 0..1). We draw into an HDR texture, so r, g
 * and b MAY go above 1.0: "brighter than white" values glow more strongly
 * in the bloom and fade towards white in the tone mapping. */
typedef struct Color {
    float r, g, b, a;
} Color;

/* Returns 'c' with r, g and b multiplied by 'k' (opacity unchanged).
 * k > 1 makes an HDR "hot" colour for bloom. */
static inline Color color_scale(Color c, float k)
{
    c.r *= k;
    c.g *= k;
    c.b *= k;
    return c;
}

/* One vertex as the GPU sees it: a position and a colour. The layout must
 * match the inputs declared in assets/shaders/shape.vert, and the pipeline
 * description in renderer.c tells the GPU where each field sits. */
typedef struct Vertex {
    float x, y;
    float r, g, b, a;
} Vertex;

/* Maximum vertices per frame: 3 per triangle, so about 21,000 triangles.
 * The GPU buffers are this size: 65536 * 24 bytes = 1.5 MiB. */
enum { RENDERER_MAX_VERTICES = 65536 };

typedef struct Renderer {
    /* BORROWED pointers: the App owns the device and window. The renderer
     * uses them but must never destroy them. */
    SDL_GPUDevice *gpu;
    SDL_Window    *window;

    /* OWNED GPU objects: the renderer creates these and must release them. */
    SDL_GPUGraphicsPipeline *pipeline;        /* shaders + how to draw       */
    SDL_GPUBuffer           *vertex_buffer;   /* GPU memory the draw reads   */
    SDL_GPUTransferBuffer   *transfer_buffer; /* CPU-writable staging memory */

    /* OWNED and EMBEDDED (not a pointer): the struct itself lives inside
     * Renderer, so there's nothing to malloc or free for it, only the GPU
     * objects it creates (released by postfx_shutdown). */
    PostFx postfx;

    /* Per-frame state, only valid between begin_frame and end_frame. */
    SDL_GPUCommandBuffer *cmd;
    Vertex               *vertices;      /* points INTO the mapped transfer buffer */
    Uint32                vertex_count;
    bool                  overflow_warned;
    Vec2                  offset;        /* added to every vertex (screen shake); reset each frame */
} Renderer;

bool renderer_init(Renderer *r, SDL_GPUDevice *gpu, SDL_Window *window);
void renderer_shutdown(Renderer *r);

/* Returns false if the frame can't be started; then skip drawing and
 * don't call end_frame. */
bool renderer_begin_frame(Renderer *r);
void renderer_end_frame(Renderer *r);

/* Shifts everything drawn AFTER this call by 'offset' logical units, until
 * changed again or the frame ends. Used for screen shake: the game world is
 * drawn shaken, then the offset is set back to zero for the HUD. */
void renderer_set_offset(Renderer *r, Vec2 offset);

void renderer_triangle(Renderer *r, Vec2 a, Vec2 b, Vec2 c, Color color);
/* Axis-aligned rectangle given by its CENTRE and full width and height. */
void renderer_rect(Renderer *r, Vec2 center, float w, float h, Color color);
/* A straight line from a to b, 'thickness' units wide, with square ends
 * that extend half the thickness past each end, so corners join up neatly. */
void renderer_line(Renderer *r, Vec2 a, Vec2 b, float thickness, Color color);
