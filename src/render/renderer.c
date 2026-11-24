/* =============================================================================
 * render/renderer.c: SDL_GPU setup and the shape batcher
 * ============================================================================= */

#include "render/renderer.h"

#include <stddef.h>   /* offsetof */
#include <stdio.h>    /* snprintf */
#include <string.h>   /* memset   */
#include "core/config.h"

/* ---------------------------------------------------------------------------
 * Shader loading
 * --------------------------------------------------------------------------- */

/* Loads a compiled SPIR-V shader from the "shaders" folder next to the
 * executable. CMake compiles the GLSL sources in assets/shaders/ into
 * that folder at build time. */
static SDL_GPUShader *load_shader(SDL_GPUDevice *gpu, const char *filename,
                                  SDL_GPUShaderStage stage, Uint32 num_uniform_buffers)
{
    /* SDL_GetBasePath() returns the executable's folder, ending in '/'. SDL
     * owns that string, so we must NOT free it. */
    const char *base = SDL_GetBasePath();
    if (base == NULL) {
        base = "./";
    }

    /* Build the full path into a fixed-size buffer on the stack.
     * snprintf never writes more than 'sizeof path' bytes (including the
     * terminating '\0'), so it can't overflow the buffer. It returns the
     * length it WANTED to write. If that's >= the buffer size, the path was
     * cut short, and we treat that as an error. */
    char path[1024];
    int len = snprintf(path, sizeof path, "%sshaders/%s", base, filename);
    if (len < 0 || (size_t)len >= sizeof path) {
        SDL_Log("Shader path too long: %s", filename);
        return NULL;
    }

    /* SDL_LoadFile reads the whole file into memory that SDL allocates on
     * the HEAP. Unlike stack memory, heap memory isn't freed automatically,
     * so WE must call SDL_free(code) once we're done with it, or it leaks. */
    size_t size = 0;
    void *code = SDL_LoadFile(path, &size);
    if (code == NULL) {
        SDL_Log("Failed to load shader '%s': %s", path, SDL_GetError());
        return NULL;
    }

    SDL_GPUShaderCreateInfo info = {
        .code                = code,
        .code_size           = size,
        .entrypoint          = "main",
        .format              = SDL_GPU_SHADERFORMAT_SPIRV,
        .stage               = stage,
        .num_uniform_buffers = num_uniform_buffers,
    };
    SDL_GPUShader *shader = SDL_CreateGPUShader(gpu, &info);

    /* The GPU driver has copied what it needs, so our copy can go. Freeing
     * here (whether or not creation succeeded) means there's only one exit
     * path to get right. */
    SDL_free(code);

    if (shader == NULL) {
        SDL_Log("SDL_CreateGPUShader('%s') failed: %s", filename, SDL_GetError());
    }
    return shader;
}

/* ---------------------------------------------------------------------------
 * Init / shutdown
 * --------------------------------------------------------------------------- */

bool renderer_init(Renderer *r, SDL_GPUDevice *gpu, SDL_Window *window)
{
    memset(r, 0, sizeof *r);
    r->gpu    = gpu;
    r->window = window;

    /* 1. Shaders: small programs that run on the GPU. The vertex shader
     *    positions each vertex; the fragment shader colours each pixel. */
    SDL_GPUShader *vs = load_shader(gpu, "shape.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 1);
    SDL_GPUShader *fs = load_shader(gpu, "shape.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 0);
    if (vs == NULL || fs == NULL) {
        if (vs) SDL_ReleaseGPUShader(gpu, vs);
        if (fs) SDL_ReleaseGPUShader(gpu, fs);
        return false;
    }

    /* 2. The pipeline: shaders plus every fixed setting needed to draw:
     *    vertex layout, blending, and the format of the image we draw into. */

    /* Tell the GPU how a Vertex is laid out in memory. 'offsetof(Vertex, r)'
     * is the byte distance from the start of the struct to field 'r'
     * (8 here, after the two 4-byte floats x and y). */
    SDL_GPUVertexBufferDescription vb_desc = {
        .slot       = 0,
        .pitch      = sizeof(Vertex),   /* bytes from one vertex to the next */
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    SDL_GPUVertexAttribute attributes[2] = {
        { .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
          .offset = offsetof(Vertex, x) },
        { .location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
          .offset = offsetof(Vertex, r) },
    };

    /* Standard alpha blending: result = src * src.a + dst * (1 - src.a).
     * This is what makes semi-transparent shapes (our fake glow) work. */
    SDL_GPUColorTargetDescription color_target = {
        .format = SDL_GetGPUSwapchainTextureFormat(gpu, window),
        .blend_state = {
            .enable_blend          = true,
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op        = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .alpha_blend_op        = SDL_GPU_BLENDOP_ADD,
        },
    };

    SDL_GPUGraphicsPipelineCreateInfo pipeline_info = {
        .vertex_shader   = vs,
        .fragment_shader = fs,
        .vertex_input_state = {
            .vertex_buffer_descriptions = &vb_desc,
            .num_vertex_buffers         = 1,
            .vertex_attributes          = attributes,   /* an array "decays" to a pointer to its first element */
            .num_vertex_attributes      = 2,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .target_info = {
            .color_target_descriptions = &color_target,
            .num_color_targets         = 1,
        },
    };
    r->pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pipeline_info);

    /* The pipeline keeps what it needs from the shaders, so we release ours
     * straight away, whether or not the pipeline was created. */
    SDL_ReleaseGPUShader(gpu, vs);
    SDL_ReleaseGPUShader(gpu, fs);

    if (r->pipeline == NULL) {
        SDL_Log("SDL_CreateGPUGraphicsPipeline failed: %s", SDL_GetError());
        renderer_shutdown(r);
        return false;
    }

    /* 3. Buffers. The GPU can't read our normal memory directly, so each
     *    frame we:
     *      write vertices into a TRANSFER buffer (memory both sides can see),
     *      then copy it into the VERTEX buffer (fast GPU-only memory). */
    const Uint32 buffer_bytes = (Uint32)(sizeof(Vertex) * RENDERER_MAX_VERTICES);

    SDL_GPUBufferCreateInfo vb_info = {
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size  = buffer_bytes,
    };
    r->vertex_buffer = SDL_CreateGPUBuffer(gpu, &vb_info);

    SDL_GPUTransferBufferCreateInfo tb_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size  = buffer_bytes,
    };
    r->transfer_buffer = SDL_CreateGPUTransferBuffer(gpu, &tb_info);

    if (r->vertex_buffer == NULL || r->transfer_buffer == NULL) {
        SDL_Log("Creating GPU buffers failed: %s", SDL_GetError());
        renderer_shutdown(r);
        return false;
    }
    return true;
}

void renderer_shutdown(Renderer *r)
{
    /* Each release is guarded by a NULL check, so this is safe to call on a
     * half-initialised renderer (see the error paths in renderer_init). */
    if (r->gpu == NULL) {
        return;
    }
    if (r->transfer_buffer) SDL_ReleaseGPUTransferBuffer(r->gpu, r->transfer_buffer);
    if (r->vertex_buffer)   SDL_ReleaseGPUBuffer(r->gpu, r->vertex_buffer);
    if (r->pipeline)        SDL_ReleaseGPUGraphicsPipeline(r->gpu, r->pipeline);
    r->transfer_buffer = NULL;
    r->vertex_buffer   = NULL;
    r->pipeline        = NULL;
}

/* ---------------------------------------------------------------------------
 * Per frame
 * --------------------------------------------------------------------------- */

bool renderer_begin_frame(Renderer *r)
{
    r->cmd = SDL_AcquireGPUCommandBuffer(r->gpu);
    if (r->cmd == NULL) {
        SDL_Log("SDL_AcquireGPUCommandBuffer failed: %s", SDL_GetError());
        return false;
    }

    /* "Mapping" gives us a CPU pointer straight into the transfer buffer's
     * memory. Whatever we write through r->vertices lands in memory the GPU
     * can copy from. 'cycle = true' asks SDL for a fresh buffer if the GPU
     * is still busy reading last frame's data, so we never overwrite data
     * that's in use.
     *
     * SDL returns 'void *' (a pointer to "anything"). Assigning it to a
     * 'Vertex *' tells C to treat that memory as an array of Vertex. */
    r->vertices = SDL_MapGPUTransferBuffer(r->gpu, r->transfer_buffer, true);
    if (r->vertices == NULL) {
        SDL_Log("SDL_MapGPUTransferBuffer failed: %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(r->cmd);
        r->cmd = NULL;
        return false;
    }
    r->vertex_count = 0;
    return true;
}

/* Builds a matrix that converts logical game coordinates (0..1920 across,
 * 0..1080 down) into the GPU's "clip space", which runs -1..+1 on both axes
 * with +y pointing UP. 'out' must point to 16 floats. GLSL expects matrices
 * column by column, so element [12] is column 3, row 0 (the x offset). */
static void make_projection(float out[16])
{
    memset(out, 0, 16 * sizeof(float));
    out[0]  =  2.0f / (float)GAME_WIDTH;    /* scale x: 0..W  ->  0..2   */
    out[5]  = -2.0f / (float)GAME_HEIGHT;   /* scale y and flip it        */
    out[10] =  1.0f;
    out[12] = -1.0f;                        /* shift x:  0..2  -> -1..+1 */
    out[13] =  1.0f;                        /* shift y:  0..-2 -> +1..-1 */
    out[15] =  1.0f;
}

void renderer_end_frame(Renderer *r)
{
    /* We're done writing vertices. Unmap, and forget the pointer: it's no
     * longer valid, and using it now would be a bug ("dangling pointer"). */
    SDL_UnmapGPUTransferBuffer(r->gpu, r->transfer_buffer);
    r->vertices = NULL;

    /* Copy pass: transfer buffer -> vertex buffer (only the bytes we used). */
    if (r->vertex_count > 0) {
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(r->cmd);
        SDL_GPUTransferBufferLocation src = { .transfer_buffer = r->transfer_buffer, .offset = 0 };
        SDL_GPUBufferRegion dst = {
            .buffer = r->vertex_buffer,
            .offset = 0,
            .size   = (Uint32)(r->vertex_count * sizeof(Vertex)),
        };
        SDL_UploadToGPUBuffer(copy, &src, &dst, true);
        SDL_EndGPUCopyPass(copy);
    }

    /* Wait for the window's next image. This is where vsync paces us. */
    SDL_GPUTexture *swapchain = NULL;
    Uint32 sw = 0, sh = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(r->cmd, r->window, &swapchain, &sw, &sh)) {
        SDL_Log("SDL_WaitAndAcquireGPUSwapchainTexture failed: %s", SDL_GetError());
    }

    if (swapchain != NULL) {   /* NULL when minimised: nothing to draw into */
        SDL_GPUColorTargetInfo target = {
            .texture     = swapchain,
            .clear_color = { 0.0f, 0.0f, 0.0f, 1.0f },   /* black letterbox bars */
            .load_op     = SDL_GPU_LOADOP_CLEAR,
            .store_op    = SDL_GPU_STOREOP_STORE,
        };
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(r->cmd, &target, 1, NULL);

        /* Letterboxing: scale the 16:9 game area as large as fits, keeping its
         * shape, and centre it. The viewport is the window area we draw into. */
        float scale = SDL_min((float)sw / (float)GAME_WIDTH, (float)sh / (float)GAME_HEIGHT);
        SDL_GPUViewport viewport = {
            .w = (float)GAME_WIDTH * scale,
            .h = (float)GAME_HEIGHT * scale,
            .min_depth = 0.0f,
            .max_depth = 1.0f,
        };
        viewport.x = ((float)sw - viewport.w) * 0.5f;
        viewport.y = ((float)sh - viewport.h) * 0.5f;
        SDL_SetGPUViewport(pass, &viewport);

        if (r->vertex_count > 0) {
            float projection[16];
            make_projection(projection);   /* the array decays to a pointer; the function fills it in */

            SDL_BindGPUGraphicsPipeline(pass, r->pipeline);
            SDL_GPUBufferBinding binding = { .buffer = r->vertex_buffer, .offset = 0 };
            SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
            SDL_PushGPUVertexUniformData(r->cmd, 0, projection, sizeof projection);
            SDL_DrawGPUPrimitives(pass, r->vertex_count, 1, 0, 0);
        }
        SDL_EndGPURenderPass(pass);
    }

    SDL_SubmitGPUCommandBuffer(r->cmd);
    r->cmd = NULL;
}

/* ---------------------------------------------------------------------------
 * Shapes
 * --------------------------------------------------------------------------- */

/* Returns true if 'count' more vertices fit this frame. */
static bool has_room(Renderer *r, Uint32 count)
{
    if (r->vertices == NULL) {
        return false;   /* called outside begin/end frame */
    }
    if (r->vertex_count + count > RENDERER_MAX_VERTICES) {
        if (!r->overflow_warned) {
            SDL_Log("Renderer: vertex buffer full (%d); extra shapes are dropped",
                    RENDERER_MAX_VERTICES);
            r->overflow_warned = true;
        }
        return false;
    }
    return true;
}

static void push_vertex(Renderer *r, Vec2 p, Color c)
{
    /* '&r->vertices[i]' is the ADDRESS of element i in the mapped array.
     * Writing through 'v' writes straight into GPU-visible memory.
     * 'r->vertex_count++' uses the current value, THEN adds one. */
    Vertex *v = &r->vertices[r->vertex_count++];
    v->x = p.x;  v->y = p.y;
    v->r = c.r;  v->g = c.g;  v->b = c.b;  v->a = c.a;
}

void renderer_triangle(Renderer *r, Vec2 a, Vec2 b, Vec2 c, Color color)
{
    if (!has_room(r, 3)) return;
    push_vertex(r, a, color);
    push_vertex(r, b, color);
    push_vertex(r, c, color);
}

void renderer_rect(Renderer *r, Vec2 center, float w, float h, Color color)
{
    if (!has_room(r, 6)) return;
    float hw = w * 0.5f, hh = h * 0.5f;
    Vec2 tl = { center.x - hw, center.y - hh };
    Vec2 tr = { center.x + hw, center.y - hh };
    Vec2 bl = { center.x - hw, center.y + hh };
    Vec2 br = { center.x + hw, center.y + hh };
    /* A rectangle is two triangles sharing a diagonal. */
    push_vertex(r, tl, color); push_vertex(r, tr, color); push_vertex(r, br, color);
    push_vertex(r, tl, color); push_vertex(r, br, color); push_vertex(r, bl, color);
}

void renderer_line(Renderer *r, Vec2 a, Vec2 b, float thickness, Color color)
{
    Vec2 d = vec2_sub(b, a);
    float len = vec2_length(d);
    if (len < 0.0001f) {
        return;   /* zero-length line: avoid dividing by zero below */
    }
    if (!has_room(r, 6)) return;

    /* 'dir' is the unit-length direction from a to b. Rotating it 90 degrees,
     * (x, y) -> (-y, x), gives the sideways 'normal'. Offsetting both ends by
     * +/- half the thickness along the normal gives the 4 corners of a thin
     * rectangle along the line. */
    Vec2 dir    = vec2_scale(d, 1.0f / len);
    float half  = thickness * 0.5f;
    Vec2 normal = vec2(-dir.y * half, dir.x * half);
    Vec2 a2 = vec2_sub(a, vec2_scale(dir, half));   /* square end caps */
    Vec2 b2 = vec2_add(b, vec2_scale(dir, half));

    Vec2 p0 = vec2_add(a2, normal), p1 = vec2_add(b2, normal);
    Vec2 p2 = vec2_sub(b2, normal), p3 = vec2_sub(a2, normal);
    push_vertex(r, p0, color); push_vertex(r, p1, color); push_vertex(r, p2, color);
    push_vertex(r, p0, color); push_vertex(r, p2, color); push_vertex(r, p3, color);
}
