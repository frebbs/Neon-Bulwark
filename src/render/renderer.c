/* =============================================================================
 * render/renderer.c: SDL_GPU setup and the shape batcher
 *
 * Shapes are drawn into an off-screen HDR texture owned by the PostFx
 * module, which then adds bloom and writes the final image to the window.
 * ============================================================================= */

#include "render/renderer.h"

#include <stddef.h>   /* offsetof */
#include <string.h>   /* memset   */
#include "core/config.h"
#include "render/shader.h"

/* ---------------------------------------------------------------------------
 * Init / shutdown
 * --------------------------------------------------------------------------- */

/* Tell the GPU how a Vertex is laid out in memory. 'offsetof(Vertex, r)'
 * is the byte distance from the start of the struct to field 'r' (16 here,
 * after the four 4-byte floats x, y, u and v). File-level 'static const':
 * the values never change, so they're built once, at compile time. */
static const SDL_GPUVertexBufferDescription VERTEX_BUFFER_DESC = {
    .slot       = 0,
    .pitch      = sizeof(Vertex),   /* bytes from one vertex to the next */
    .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
};
static const SDL_GPUVertexAttribute VERTEX_ATTRIBUTES[3] = {
    { .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
      .offset = offsetof(Vertex, x) },
    { .location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
      .offset = offsetof(Vertex, u) },
    { .location = 2, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
      .offset = offsetof(Vertex, r) },
};

/* Steps 1-2 of renderer_init: the shaders and the two pipelines built
 * from them (shapes and sprites; M12's flowing images). False (logged) if
 * the main one can't be made. */
static bool create_pipelines(Renderer *r, SDL_GPUDevice *gpu)
{
    /* 1. Shaders: small programs that run on the GPU. The vertex shader
     *    positions each vertex; the fragment shader colours each pixel. */
    SDL_GPUShader *vs = shader_load(gpu, "shape.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    SDL_GPUShader *fs = shader_load(gpu, "shape.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
    if (vs == NULL || fs == NULL) {
        if (vs) SDL_ReleaseGPUShader(gpu, vs);
        if (fs) SDL_ReleaseGPUShader(gpu, fs);
        return false;
    }

    /* 2. The pipeline: shaders plus every fixed setting needed to draw:
     *    vertex layout, blending, and the format of the image we draw into. */

    /* PREMULTIPLIED alpha blending: result = src + dst * (1 - src.a).
     * The fragment shader outputs colour already multiplied by its opacity
     * (and textures are premultiplied when loaded, see texture.h), so
     * 'src' is added as it is. For a flat shape this is exactly the usual
     * "src * a + dst * (1 - a)". It also lets a sprite pixel be bright but
     * transparent (glow that ADDS light without darkening what's behind).
     * We draw into the HDR scene texture, not the window, so the format is
     * the post-processing one. */
    SDL_GPUColorTargetDescription color_target = {
        .format = POSTFX_HDR_FORMAT,
        .blend_state = {
            .enable_blend          = true,
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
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
            .vertex_buffer_descriptions = &VERTEX_BUFFER_DESC,
            .num_vertex_buffers         = 1,
            .vertex_attributes          = VERTEX_ATTRIBUTES,   /* an array "decays" to a pointer to its first element */
            .num_vertex_attributes      = 3,
        },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        /* Must match the sample count of the texture we draw into. */
        .multisample_state = { .sample_count = r->postfx.sample_count },
        .target_info = {
            .color_target_descriptions = &color_target,
            .num_color_targets         = 1,
        },
    };
    r->pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pipeline_info);

    /* M12: a second pipeline, identical but for its fragment shader:
     * flow.frag (one sampler, one uniform buffer). Optional: if it can't be
     * made, flowing images are simply drawn still. */
    SDL_GPUShader *flow_fs = shader_load(gpu, "flow.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
    if (flow_fs != NULL) {
        pipeline_info.fragment_shader = flow_fs;
        r->flow_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &pipeline_info);
        SDL_ReleaseGPUShader(gpu, flow_fs);
    }
    if (r->flow_pipeline == NULL) SDL_Log("Flow shader unavailable: the nebula is drawn still");

    /* The pipeline keeps what it needs from the shaders, so we release ours
     * straight away, whether or not the pipeline was created. */
    SDL_ReleaseGPUShader(gpu, vs);
    SDL_ReleaseGPUShader(gpu, fs);

    if (r->pipeline == NULL) {
        SDL_Log("SDL_CreateGPUGraphicsPipeline failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

/* Steps 3-5 of renderer_init: the vertex and transfer buffers, the
 * texture sampler and the white texture. False (logged) on failure. */
static bool create_buffers(Renderer *r, SDL_GPUDevice *gpu)
{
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
        return false;
    }

    /* 4. Texture sampling. LINEAR filtering blends neighbouring texels
     *    (smooth when scaled), the LINEAR mipmap mode blends between mip
     *    levels, and CLAMP stops the edges of a sprite from picking up
     *    pixels from the opposite edge. */
    SDL_GPUSamplerCreateInfo sampler_info = {
        .min_filter     = SDL_GPU_FILTER_LINEAR,
        .mag_filter     = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode    = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .max_lod        = 1000.0f,   /* allow every mip level */
    };
    r->sampler = SDL_CreateGPUSampler(gpu, &sampler_info);

    /* 5. The 1x1 white texture that flat shapes "sample". An array of 4
     *    bytes: R, G, B, A, all at full (255). */
    static const Uint8 WHITE_PIXEL[4] = { 255, 255, 255, 255 };
    if (r->sampler == NULL || !texture_create_rgba(&r->white, gpu, 1, 1, WHITE_PIXEL)) {
        SDL_Log("Creating the sampler / white texture failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

bool renderer_init(Renderer *r, SDL_GPUDevice *gpu, SDL_Window *window)
{
    memset(r, 0, sizeof *r);
    r->gpu    = gpu;
    r->window = window;

    /* 0. Post-processing first: it decides the anti-aliasing sample count,
     *    which the shape pipeline below must match. */
    r->output_format = SDL_GetGPUSwapchainTextureFormat(gpu, window);
    if (!postfx_init(&r->postfx, gpu, r->output_format)) {
        return false;
    }
    /* renderer_shutdown is safe on a half-made renderer (it checks each
     * object for NULL), so one cleanup covers every failure below. */
    if (!create_pipelines(r, gpu) || !create_buffers(r, gpu)) {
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
    if (r->capture_fence)   SDL_ReleaseGPUFence(r->gpu, r->capture_fence);
    if (r->capture_buffer)  SDL_ReleaseGPUTransferBuffer(r->gpu, r->capture_buffer);
    if (r->capture_texture) SDL_ReleaseGPUTexture(r->gpu, r->capture_texture);
    r->capture_fence   = NULL;
    r->capture_buffer  = NULL;
    r->capture_texture = NULL;
    texture_release(&r->white, r->gpu);
    if (r->sampler)         SDL_ReleaseGPUSampler(r->gpu, r->sampler);
    r->sampler = NULL;
    if (r->transfer_buffer) SDL_ReleaseGPUTransferBuffer(r->gpu, r->transfer_buffer);
    if (r->vertex_buffer)   SDL_ReleaseGPUBuffer(r->gpu, r->vertex_buffer);
    if (r->pipeline)        SDL_ReleaseGPUGraphicsPipeline(r->gpu, r->pipeline);
    if (r->flow_pipeline)   SDL_ReleaseGPUGraphicsPipeline(r->gpu, r->flow_pipeline);
    r->flow_pipeline = NULL;
    r->transfer_buffer = NULL;
    r->vertex_buffer   = NULL;
    r->pipeline        = NULL;
    postfx_shutdown(&r->postfx);   /* created first, so released last */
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
    r->run_count    = 0;
    r->offset       = vec2(0.0f, 0.0f);
    renderer_reset_scale(r);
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

/* Copy pass: transfer buffer -> vertex buffer (only the bytes we used). */
static void upload_vertices(Renderer *r)
{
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
}

/* Pass 1: draw all batched shapes into the HDR scene texture (through the
 * 4x MSAA texture, resolved at the end of the pass). Without a
 * SDL_SetGPUViewport call, the viewport is the whole texture, which is
 * exactly the game area. One draw call per run of vertices that share a
 * texture (and pipeline). */
static void draw_scene(Renderer *r)
{
    SDL_GPUColorTargetInfo target;
    postfx_scene_target(&r->postfx, &target);   /* fills 'target' in */
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(r->cmd, &target, 1, NULL);
    if (r->vertex_count > 0) {
        float projection[16];
        make_projection(projection);   /* the array decays to a pointer; the function fills it in */

        SDL_BindGPUGraphicsPipeline(pass, r->pipeline);
        SDL_GPUBufferBinding binding = { .buffer = r->vertex_buffer, .offset = 0 };
        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_PushGPUVertexUniformData(r->cmd, 0, projection, sizeof projection);

        /* One draw call per run. A run ends where the next one
         * begins (or at the end of the batch, for the last one). */
        bool flow_bound = false;   /* which pipeline is bound right now */
        for (Uint32 i = 0; i < r->run_count; i++) {
            const DrawRun *run = &r->runs[i];
            Uint32 end = (i + 1 < r->run_count) ? r->runs[i + 1].first : r->vertex_count;
            if (end <= run->first) continue;   /* empty run */
            /* M12: switch pipelines only when a run needs the other one. */
            if (run->flow != flow_bound) {
                SDL_BindGPUGraphicsPipeline(pass, run->flow ? r->flow_pipeline : r->pipeline);
                flow_bound = run->flow;
            }
            if (run->flow) SDL_PushGPUFragmentUniformData(r->cmd, 0, run->params, sizeof run->params);
            SDL_GPUTextureSamplerBinding tex_binding = {
                .texture = run->texture,
                .sampler = r->sampler,
            };
            SDL_BindGPUFragmentSamplers(pass, 0, &tex_binding, 1);
            SDL_DrawGPUPrimitives(pass, end - run->first, 1, run->first, 0);
        }
    }
    SDL_EndGPURenderPass(pass);
}

/* Letterboxing: scale the 16:9 game area as large as fits in a window of
 * sw x sh pixels, keeping its shape, and centre it. The viewport is the
 * window area we draw into. */
static SDL_GPUViewport letterbox(Uint32 sw, Uint32 sh)
{
    float scale = SDL_min((float)sw / (float)GAME_WIDTH, (float)sh / (float)GAME_HEIGHT);
    SDL_GPUViewport viewport = {
        .w = (float)GAME_WIDTH * scale,
        .h = (float)GAME_HEIGHT * scale,
        .min_depth = 0.0f,
        .max_depth = 1.0f,
    };
    viewport.x = ((float)sw - viewport.w) * 0.5f;
    viewport.y = ((float)sh - viewport.h) * 0.5f;
    return viewport;
}

static void record_capture(Renderer *r);   /* below, with the other capture code */

void renderer_end_frame(Renderer *r)
{
    /* We're done writing vertices. Unmap, and forget the pointer: it's no
     * longer valid, and using it now would be a bug ("dangling pointer"). */
    SDL_UnmapGPUTransferBuffer(r->gpu, r->transfer_buffer);
    r->vertices = NULL;
    upload_vertices(r);

    /* Wait for the window's next image. This is where vsync paces us. */
    SDL_GPUTexture *swapchain = NULL;
    Uint32 sw = 0, sh = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(r->cmd, r->window, &swapchain, &sw, &sh)) {
        SDL_Log("SDL_WaitAndAcquireGPUSwapchainTexture failed: %s", SDL_GetError());
    }

    if (swapchain != NULL) {   /* NULL when minimised: nothing to draw into */
        SDL_GPUViewport viewport = letterbox(sw, sh);
        /* The scene texture gets exactly as many pixels as the game area
         * covers on screen, so lines stay sharp at any window size. Adding
         * 0.5 before the cast rounds to the nearest whole pixel instead of
         * always rounding down. */
        Uint32 scene_w = (Uint32)(viewport.w + 0.5f);
        Uint32 scene_h = (Uint32)(viewport.h + 0.5f);
        /* RENDER 1080P: never draw the scene bigger than the game's own
         * 1920x1080; the composite pass samples it with linear filtering, so
         * it's scaled up smoothly to the window. Bloom and MSAA then work on
         * a quarter of the pixels a 4K screen has. Frame capture always draws
         * at 1920x1080 too, so its copy is the same at any window size. */
        if ((r->cap_1080 && scene_w > (Uint32)GAME_WIDTH) || r->capture_texture != NULL) {
            scene_w = (Uint32)GAME_WIDTH;
            scene_h = (Uint32)GAME_HEIGHT;
        }
        r->scene_width = scene_w;
        if (postfx_resize(&r->postfx, scene_w, scene_h)) {
            draw_scene(r);
            /* Passes 2+: bloom, tone mapping, and out to the window. */
            postfx_apply(&r->postfx, r->cmd, swapchain, &viewport);
            if (r->capture_texture != NULL) {
                record_capture(r);
                return;   /* record_capture submitted the command buffer */
            }
        }
    }

    SDL_SubmitGPUCommandBuffer(r->cmd);
    r->cmd = NULL;
}

/* ---------------------------------------------------------------------------
 * Frame capture
 * --------------------------------------------------------------------------- */

bool renderer_capture_enable(Renderer *r)
{
    if (renderer_capture_format(r) == NULL) {
        SDL_Log("Capture: the window's pixel format (%d) isn't 8 bits per channel", (int)r->output_format);
        return false;
    }
    SDL_GPUTextureCreateInfo tex_info = {
        .type                 = SDL_GPU_TEXTURETYPE_2D,
        .format               = r->output_format,   /* the composite pipeline writes this format */
        .usage                = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
        .width                = (Uint32)GAME_WIDTH,
        .height               = (Uint32)GAME_HEIGHT,
        .layer_count_or_depth = 1,
        .num_levels           = 1,
    };
    r->capture_texture = SDL_CreateGPUTexture(r->gpu, &tex_info);
    /* 4 bytes per pixel. The (Uint32) casts happen BEFORE multiplying, so the
     * product is computed in 32 bits (about 8 MB, far below the limit). */
    SDL_GPUTransferBufferCreateInfo buf_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
        .size  = (Uint32)GAME_WIDTH * (Uint32)GAME_HEIGHT * 4u,
    };
    r->capture_buffer = SDL_CreateGPUTransferBuffer(r->gpu, &buf_info);
    if (r->capture_texture == NULL || r->capture_buffer == NULL) {
        SDL_Log("Capture: creating the texture / buffer failed: %s", SDL_GetError());
        return false;   /* renderer_shutdown releases whichever one was made */
    }
    return true;
}

/* The end of a captured frame: composite once more into the 1920x1080
 * texture, copy that into the download buffer, and submit with a FENCE: a
 * GPU-side flag that renderer_capture_map waits on before reading. */
static void record_capture(Renderer *r)
{
    SDL_GPUViewport full = { 0.0f, 0.0f, (float)GAME_WIDTH, (float)GAME_HEIGHT, 0.0f, 1.0f };
    postfx_composite(&r->postfx, r->cmd, r->capture_texture, &full);

    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(r->cmd);
    SDL_GPUTextureRegion from = {
        .texture = r->capture_texture, .w = (Uint32)GAME_WIDTH, .h = (Uint32)GAME_HEIGHT, .d = 1,
    };
    SDL_GPUTextureTransferInfo to = { .transfer_buffer = r->capture_buffer, .offset = 0 };
    SDL_DownloadFromGPUTexture(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);

    if (r->capture_fence != NULL) {   /* a frame nobody read: forget its fence */
        SDL_ReleaseGPUFence(r->gpu, r->capture_fence);
    }
    r->capture_fence = SDL_SubmitGPUCommandBufferAndAcquireFence(r->cmd);
    r->cmd = NULL;
}

const void *renderer_capture_map(Renderer *r)
{
    if (r->capture_fence == NULL) {
        return NULL;   /* no captured frame (e.g. the window is minimised) */
    }
    /* Block until the GPU has finished the copy. The fence is then spent. */
    SDL_WaitForGPUFences(r->gpu, true, &r->capture_fence, 1);
    SDL_ReleaseGPUFence(r->gpu, r->capture_fence);
    r->capture_fence = NULL;
    return SDL_MapGPUTransferBuffer(r->gpu, r->capture_buffer, false);
}

void renderer_capture_unmap(Renderer *r)
{
    SDL_UnmapGPUTransferBuffer(r->gpu, r->capture_buffer);
}

const char *renderer_capture_format(const Renderer *r)
{
    switch (r->output_format) {
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:
        return "bgra";
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:
        return "rgba";
    default:
        return NULL;
    }
}

/* ---------------------------------------------------------------------------
 * Shapes
 * --------------------------------------------------------------------------- */

void renderer_set_offset(Renderer *r, Vec2 offset)
{
    r->offset = offset;
}

void renderer_set_scale(Renderer *r, Vec2 center, float scale)
{
    r->scale_center = center;
    r->scale        = scale;
}

void renderer_reset_scale(Renderer *r)
{
    r->scale_center = vec2(0.0f, 0.0f);
    r->scale        = 1.0f;
}

/* Makes room for 'count' more vertices drawn with 'texture'. Returns false
 * (and the caller draws nothing) if they don't fit this frame. If the
 * texture differs from the current run's, a new run starts here. */
static bool reserve(Renderer *r, SDL_GPUTexture *texture, Uint32 count)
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
    /* Same texture as the run we're in (and not a flow run): just keep appending. */
    if (r->run_count > 0 && r->runs[r->run_count - 1].texture == texture && !r->runs[r->run_count - 1].flow) {
        return true;
    }
    if (r->run_count == RENDERER_MAX_RUNS) {
        if (!r->runs_warned) {
            SDL_Log("Renderer: too many texture changes (%d); extra sprites are dropped",
                    RENDERER_MAX_RUNS);
            r->runs_warned = true;
        }
        return false;
    }
    r->runs[r->run_count] = (DrawRun){ .texture = texture, .first = r->vertex_count };
    r->run_count++;
    return true;
}

/* M12: starts a run of its own for a flow image (it needs its own pipeline
 * and uniforms, so it never shares a run). */
static bool reserve_flow(Renderer *r, SDL_GPUTexture *texture, Uint32 count, const float params[4])
{
    if (r->vertices == NULL || r->vertex_count + count > RENDERER_MAX_VERTICES || r->run_count == RENDERER_MAX_RUNS) {
        return false;
    }
    DrawRun *run = &r->runs[r->run_count++];
    *run = (DrawRun){ .texture = texture, .first = r->vertex_count, .flow = (r->flow_pipeline != NULL) };
    SDL_memcpy(run->params, params, sizeof run->params);
    return true;
}

/* Shapes use the white texture, so their colour comes out unchanged. */
static bool has_room(Renderer *r, Uint32 count)
{
    return reserve(r, r->white.gpu_texture, count);
}

static void push_vertex_uv(Renderer *r, Vec2 p, float u, float v, Color c)
{
    /* '&r->vertices[i]' is the ADDRESS of element i in the mapped array.
     * Writing through 'vx' writes straight into GPU-visible memory.
     * 'r->vertex_count++' uses the current value, THEN adds one. */
    Vertex *vx = &r->vertices[r->vertex_count++];
    /* Scale around the chosen centre first (renderer_set_scale), then shift
     * by the shake offset. With scale 1 the first step changes nothing. */
    float x = r->scale_center.x + (p.x - r->scale_center.x) * r->scale;
    float y = r->scale_center.y + (p.y - r->scale_center.y) * r->scale;
    vx->x = x + r->offset.x;  vx->y = y + r->offset.y;
    vx->u = u;                  vx->v = v;
    vx->r = c.r;  vx->g = c.g;  vx->b = c.b;  vx->a = c.a;
}

/* Flat shapes all sample the white texel at (0.5, 0.5), its centre. */
static void push_vertex(Renderer *r, Vec2 p, Color c)
{
    push_vertex_uv(r, p, 0.5f, 0.5f, c);
}

void renderer_triangle(Renderer *r, Vec2 a, Vec2 b, Vec2 c, Color color)
{
    if (!has_room(r, 3)) return;
    push_vertex(r, a, color);
    push_vertex(r, b, color);
    push_vertex(r, c, color);
}

void renderer_glow(Renderer *r, Vec2 center, float radius, Color color)
{
    enum { SEGMENTS = 24 };
    if (!has_room(r, SEGMENTS * 3)) return;
    /* The rim has the same colour but alpha 0. Colours are interpolated
     * across each triangle, so it fades smoothly from centre to edge. */
    Color rim = color;
    rim.a = 0.0f;
    for (int i = 0; i < SEGMENTS; i++) {
        float a0 = (float)i       * (SDL_PI_F * 2.0f / (float)SEGMENTS);
        float a1 = (float)(i + 1) * (SDL_PI_F * 2.0f / (float)SEGMENTS);
        push_vertex(r, center, color);
        push_vertex(r, vec2(center.x + SDL_cosf(a0) * radius, center.y + SDL_sinf(a0) * radius), rim);
        push_vertex(r, vec2(center.x + SDL_cosf(a1) * radius, center.y + SDL_sinf(a1) * radius), rim);
    }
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

void renderer_flow_sprite(Renderer *r, const Texture *tex, Vec2 center, float w, float h,
                          Color tint, float time, float drift, float breathe)
{
    if (tex == NULL || tex->gpu_texture == NULL) return;
    const float params[4] = { time, drift, breathe, 0.0f };
    if (!reserve_flow(r, tex->gpu_texture, 6, params)) return;
    float hw = w * 0.5f, hh = h * 0.5f;
    Vec2 tl = vec2(center.x - hw, center.y - hh), tr = vec2(center.x + hw, center.y - hh);
    Vec2 br = vec2(center.x + hw, center.y + hh), bl = vec2(center.x - hw, center.y + hh);
    push_vertex_uv(r, tl, 0.0f, 0.0f, tint);
    push_vertex_uv(r, tr, 1.0f, 0.0f, tint);
    push_vertex_uv(r, br, 1.0f, 1.0f, tint);
    push_vertex_uv(r, tl, 0.0f, 0.0f, tint);
    push_vertex_uv(r, br, 1.0f, 1.0f, tint);
    push_vertex_uv(r, bl, 0.0f, 1.0f, tint);
}

void renderer_sprite(Renderer *r, const Texture *tex, Vec2 center, float w, float h,
                     float angle, Color tint)
{
    if (tex == NULL || tex->gpu_texture == NULL) return;
    if (!reserve(r, tex->gpu_texture, 6)) return;

    /* The 4 corners relative to the centre, rotated by 'angle':
     *   x' = x cos - y sin,  y' = x sin + y cos   (the standard 2D rotation). */
    float c = SDL_cosf(angle), s = SDL_sinf(angle);
    float hw = w * 0.5f, hh = h * 0.5f;
    Vec2 ax = vec2(c * hw, s * hw);     /* half the width, rotated  */
    Vec2 ay = vec2(-s * hh, c * hh);    /* half the height, rotated */

    Vec2 tl = vec2_sub(vec2_sub(center, ax), ay);
    Vec2 tr = vec2_sub(vec2_add(center, ax), ay);
    Vec2 br = vec2_add(vec2_add(center, ax), ay);
    Vec2 bl = vec2_add(vec2_sub(center, ax), ay);

    push_vertex_uv(r, tl, 0.0f, 0.0f, tint);
    push_vertex_uv(r, tr, 1.0f, 0.0f, tint);
    push_vertex_uv(r, br, 1.0f, 1.0f, tint);
    push_vertex_uv(r, tl, 0.0f, 0.0f, tint);
    push_vertex_uv(r, br, 1.0f, 1.0f, tint);
    push_vertex_uv(r, bl, 0.0f, 1.0f, tint);
}
