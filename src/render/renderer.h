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
 *
 * SPRITES (images) go through the same batch. Every vertex carries texture
 * coordinates (u, v), and flat shapes simply sample a 1x1 WHITE texture, so
 * "texture colour x vertex colour" gives the plain vertex colour. Because a
 * draw call can only use one texture, the batch is split into DRAW RUNS: a
 * new run starts whenever the texture changes. Shapes and sprites therefore
 * stay in exactly the order they were submitted.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>
#include "core/math.h"
#include "render/postfx.h"
#include "render/texture.h"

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

/* One vertex as the GPU sees it: a position, a texture coordinate and a
 * colour. The layout must match the inputs declared in
 * assets/shaders/shape.vert, and the pipeline description in renderer.c
 * tells the GPU where each field sits. (u, v) run from (0, 0) at the
 * image's top-left corner to (1, 1) at its bottom-right. */
typedef struct Vertex {
    float x, y;
    float u, v;
    float r, g, b, a;
} Vertex;

/* Maximum vertices per frame: 3 per triangle, so about 21,000 triangles.
 * The GPU buffers are this size: 65536 * 32 bytes = 2 MiB. */
enum { RENDERER_MAX_VERTICES = 65536 };

/* Maximum texture changes per frame (see "draw runs" above). */
enum { RENDERER_MAX_RUNS = 1024 };   /* M12: up from 256 (glows and soft particles add texture switches); 16 KB */

/* A stretch of the vertex batch that uses one texture: one draw call. */
typedef struct DrawRun {
    SDL_GPUTexture *texture;   /* BORROWED: owned by whoever loaded it */
    Uint32          first;     /* index of its first vertex */
    bool            flow;      /* M12: drawn with the flow shader (the nebula), not the shape one */
    float           params[4]; /* M12: its uniforms (time, drift, breathe, unused) */
} DrawRun;

/* Drawing options for accessibility. All false = the normal look, which is
 * also what a zeroed Renderer gets. */
typedef struct RenderStyle {
    bool reduce_flashing;   /* no strobing blinks, softer white-hot hit flashes and explosion glows */
    bool colour_aid;        /* danger told apart by SHAPE and brightness, not by hue alone */
    bool hud_large;         /* the in-game HUD drawn 25% bigger */
} RenderStyle;

typedef struct Renderer {
    /* BORROWED pointers: the App owns the device and window. The renderer
     * uses them but must never destroy them. */
    SDL_GPUDevice *gpu;
    SDL_Window    *window;

    /* OWNED GPU objects: the renderer creates these and must release them. */
    SDL_GPUGraphicsPipeline *pipeline;        /* shaders + how to draw       */
    SDL_GPUGraphicsPipeline *flow_pipeline;   /* M12: the same, with flow.frag (the nebula in flux); NULL = fall back to 'pipeline' */
    SDL_GPUBuffer           *vertex_buffer;   /* GPU memory the draw reads   */
    SDL_GPUTransferBuffer   *transfer_buffer; /* CPU-writable staging memory */
    SDL_GPUSampler          *sampler;         /* how textures are filtered    */
    Texture                  white;           /* 1x1 white pixel, for shapes  */

    /* OWNED and EMBEDDED (not a pointer): the struct itself lives inside
     * Renderer, so there's nothing to malloc or free for it, only the GPU
     * objects it creates (released by postfx_shutdown). */
    PostFx postfx;

    /* Per-frame state, only valid between begin_frame and end_frame. */
    SDL_GPUCommandBuffer *cmd;
    Vertex               *vertices;      /* points INTO the mapped transfer buffer */
    Uint32                vertex_count;
    bool                  overflow_warned;
    DrawRun               runs[RENDERER_MAX_RUNS];
    Uint32                run_count;
    bool                  runs_warned;
    Vec2                  offset;        /* added to every vertex (screen shake); reset each frame */
    Vec2                  scale_center;  /* renderer_set_scale: shapes shrink/grow around this point... */
    float                 scale;         /* ...by this factor (1 = as drawn); reset each frame */

    /* Accessibility (M10 stage 5): options that change HOW things are drawn.
     * The App copies them in from the settings (app_apply_settings); the
     * drawing code reads them, so the game rules never know about them. */
    RenderStyle           style;

    /* M11 render setting: true = draw the scene at most 1920x1080 and let
     * the final pass scale it up to the window (cheaper on big screens);
     * false = draw at the window's full resolution (sharpest, up to 4K). */
    bool                  cap_1080;
    Uint32                scene_width;   /* M12: pixels across the last frame's scene (> 1920: 4K art pays off) */

    /* Frame capture (core/capture.c, NEON_CAPTURE): a second copy of every
     * finished frame, at exactly 1920x1080 whatever the window size, read
     * back from the GPU. All NULL unless renderer_capture_enable was called.
     * OWNED: released by renderer_shutdown. */
    SDL_GPUTextureFormat   output_format;     /* the window's pixel format (the capture texture's too) */
    SDL_GPUTexture        *capture_texture;   /* the composite pass draws the frame here too */
    SDL_GPUTransferBuffer *capture_buffer;    /* DOWNLOAD buffer the GPU copies that texture into */
    SDL_GPUFence          *capture_fence;     /* the last frame's "download finished" signal */
} Renderer;

bool renderer_init(Renderer *r, SDL_GPUDevice *gpu, SDL_Window *window);
void renderer_shutdown(Renderer *r);

/* Returns false if the frame can't be started; then skip drawing and
 * don't call end_frame. */
bool renderer_begin_frame(Renderer *r);
void renderer_end_frame(Renderer *r);

/* Frame capture (core/capture.c). After renderer_capture_enable, every
 * end_frame also draws the frame into a 1920x1080 texture (the scene is drawn
 * at 1920x1080 then, whatever the window) and asks the GPU to copy it back.
 * renderer_capture_map waits for that copy and returns the pixels: 1920 *
 * 1080 * 4 bytes in the window's format (see renderer_capture_format), or
 * NULL if there is no frame. The pointer is BORROWED and only valid until
 * renderer_capture_unmap, which must follow every non-NULL map. */
bool        renderer_capture_enable(Renderer *r);
const void *renderer_capture_map(Renderer *r);
void        renderer_capture_unmap(Renderer *r);
/* The byte order of the captured pixels as ffmpeg names it ("bgra" or
 * "rgba"), or NULL if the window's format has no 8-bit-per-channel layout. */
const char *renderer_capture_format(const Renderer *r);

/* Shifts everything drawn AFTER this call by 'offset' logical units, until
 * changed again or the frame ends. Used for screen shake: the game world is
 * drawn shaken, then the offset is set back to zero for the HUD. */
void renderer_set_offset(Renderer *r, Vec2 offset);

/* Draws everything AFTER this call scaled by 'scale' around 'center', until
 * renderer_reset_scale (or the frame ends). Used to draw an object at
 * WORLD_SCALE around its own position: its outline, line widths and sprite
 * all shrink together, so the drawing code can keep its design-size numbers.
 * (A "transform": every vertex v becomes center + (v - center) * scale.) */
void renderer_set_scale(Renderer *r, Vec2 center, float scale);
void renderer_reset_scale(Renderer *r);

void renderer_triangle(Renderer *r, Vec2 a, Vec2 b, Vec2 c, Color color);
/* A soft round glow: bright 'color' in the centre fading to fully
 * transparent at 'radius'. Made of a "fan" of thin triangles around the
 * centre; the GPU blends the colour smoothly from each vertex to the next. */
void renderer_glow(Renderer *r, Vec2 center, float radius, Color color);
/* Axis-aligned rectangle given by its CENTRE and full width and height. */
void renderer_rect(Renderer *r, Vec2 center, float w, float h, Color color);
/* A straight line from a to b, 'thickness' units wide, with square ends
 * that extend half the thickness past each end, so corners join up neatly. */
void renderer_line(Renderer *r, Vec2 a, Vec2 b, float thickness, Color color);

/* Draws a whole texture as a rectangle: centred on 'center', 'w' x 'h'
 * logical units, rotated by 'angle' radians (clockwise on screen, since +y
 * is down). Each texel is multiplied by 'tint', which may be HDR (> 1) to
 * make a sprite glow, or have a < 1 to fade it out. Does nothing if 'tex'
 * isn't loaded, so callers should check and draw a fallback. */
/* M12: like renderer_sprite (no rotation), but drawn through the flow
 * shader: the image's content drifts and curls by up to 'drift' texture
 * units and its patches brighten/dim by 'breathe', evolving with 'time'
 * (seconds). Used for the nebula. Each call is its own draw run. */
void renderer_flow_sprite(Renderer *r, const Texture *tex, Vec2 center, float w, float h,
                          Color tint, float time, float drift, float breathe);

void renderer_sprite(Renderer *r, const Texture *tex, Vec2 center, float w, float h,
                     float angle, Color tint);
