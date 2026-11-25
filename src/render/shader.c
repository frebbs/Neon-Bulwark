/* =============================================================================
 * render/shader.c: SPIR-V shader loading (see shader.h)
 * ============================================================================= */

#include "render/shader.h"

#include <stdio.h>   /* snprintf */

SDL_GPUShader *shader_load(SDL_GPUDevice *gpu, const char *filename, SDL_GPUShaderStage stage,
                           Uint32 num_samplers, Uint32 num_uniform_buffers)
{
    /* SDL_GetBasePath() returns the executable's folder, ending in '/'. SDL
     * owns that string, so we must NOT free it. (Loading from next to the
     * executable is TD-005 in TECH_DEBT.md.) */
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
        .num_samplers        = num_samplers,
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
