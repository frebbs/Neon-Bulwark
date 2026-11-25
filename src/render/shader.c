/* =============================================================================
 * render/shader.c: SPIR-V shader loading (see shader.h)
 * ============================================================================= */

#include "render/shader.h"

#include "core/paths.h"

SDL_GPUShader *shader_load(SDL_GPUDevice *gpu, const char *filename, SDL_GPUShaderStage stage,
                           Uint32 num_samplers, Uint32 num_uniform_buffers)
{
    /* Build "<folder of the executable>/shaders/<filename>" in two steps,
     * each into a fixed-size buffer on the stack (see core/paths.h). */
    char relative[256];
    int len = SDL_snprintf(relative, sizeof relative, "shaders/%s", filename);
    char path[1024];
    if (len < 0 || (size_t)len >= sizeof relative || !asset_path(path, sizeof path, relative)) {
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
