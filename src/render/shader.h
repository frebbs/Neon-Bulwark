/* =============================================================================
 * render/shader.h: loads compiled SPIR-V shaders from disk
 *
 * Shared by the shape renderer (renderer.c) and the post-processing chain
 * (postfx.c), so the file-loading code exists only once.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL.h>

/* Loads "<exe dir>/shaders/<filename>" and creates a GPU shader from it.
 *
 * The GPU needs to know up front how many resources a shader uses:
 *   num_samplers         textures the shader reads (fragment: set = 2)
 *   num_uniform_buffers  small blocks of parameters (vertex: set = 1,
 *                        fragment: set = 3)
 * These counts must match the 'layout(set = ...)' declarations in the GLSL.
 *
 * Returns NULL on failure (the reason is logged). The CALLER OWNS the
 * returned shader and must release it with SDL_ReleaseGPUShader. Usually
 * that happens right after building a pipeline from it. */
SDL_GPUShader *shader_load(SDL_GPUDevice *gpu, const char *filename, SDL_GPUShaderStage stage,
                           Uint32 num_samplers, Uint32 num_uniform_buffers);
