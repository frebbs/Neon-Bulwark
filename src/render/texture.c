/* =============================================================================
 * render/texture.c: PNG -> GPU texture (stb_image + SDL_GPU upload)
 *
 * Uploading to the GPU works like the vertex upload in renderer.c:
 *   1. create a TRANSFER buffer (memory both the CPU and GPU can see),
 *   2. map it, copy the pixels in, unmap,
 *   3. record a COPY PASS that moves the pixels into the texture,
 *   4. generate the mipmaps, submit, done.
 * This only happens at start-up, so it's fine that it allocates memory.
 * ============================================================================= */

#include "render/texture.h"

#include <string.h>   /* memset, memcpy */
#include "core/paths.h"

/* stb_image is a "single-header library": the header contains both the
 * declarations AND the code. Exactly ONE .c file in the program defines
 * STB_IMAGE_IMPLEMENTATION before including it, which turns on the code
 * part. Every other file would include it without the define.
 *
 * We only need PNG (plus a couple of other formats for convenience), and
 * we let stb use SDL's allocator so all memory goes through one place.
 * The #pragma lines silence warnings in code that isn't ours: our strict
 * warning flags are meant for our own code. */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_NO_STDIO          /* we read the file with SDL, not fopen */
#define STBI_NO_HDR            /* no floating-point images: also avoids needing libm */
#define STBI_NO_LINEAR
#define STBI_MALLOC(size)          SDL_malloc(size)
#define STBI_REALLOC(ptr, size)    SDL_realloc(ptr, size)
#define STBI_FREE(ptr)             SDL_free(ptr)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wmissing-prototypes"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#include "third_party/stb_image.h"
#pragma GCC diagnostic pop

/* How many mipmap levels an image of this size has: each level is half the
 * size of the one before, down to 1x1. A 256-pixel image has 9 levels
 * (256, 128, 64, 32, 16, 8, 4, 2, 1). Mipmaps keep a sprite drawn smaller
 * than its file from sparkling and aliasing. */
static Uint32 mip_levels(int width, int height)
{
    int size = SDL_max(width, height);
    Uint32 levels = 1;
    while (size > 1) {
        size /= 2;
        levels++;
    }
    return levels;
}

/* Creates the texture and uploads 'pixels' (RGBA8, premultiplied) into
 * level 0. If 'levels' > 1 it also generates the smaller levels. */
static bool upload(Texture *out, SDL_GPUDevice *gpu, int width, int height,
                   const Uint8 *pixels, Uint32 levels)
{
    SDL_GPUTextureCreateInfo info = {
        .type   = SDL_GPU_TEXTURETYPE_2D,
        .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        /* Generating mipmaps renders into the texture, so it must also be
         * usable as a COLOR_TARGET, not just sampled. */
        .usage  = SDL_GPU_TEXTUREUSAGE_SAMPLER |
                  (levels > 1 ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0),
        .width  = (Uint32)width,
        .height = (Uint32)height,
        .layer_count_or_depth = 1,
        .num_levels = levels,
    };
    SDL_GPUTexture *texture = SDL_CreateGPUTexture(gpu, &info);
    if (texture == NULL) {
        SDL_Log("SDL_CreateGPUTexture failed: %s", SDL_GetError());
        return false;
    }

    /* 4 bytes per pixel (R, G, B, A). Uint32 is plenty for any sprite. */
    Uint32 bytes = (Uint32)width * (Uint32)height * 4u;
    SDL_GPUTransferBufferCreateInfo tb_info = {
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size  = bytes,
    };
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(gpu, &tb_info);
    if (tb == NULL) {
        SDL_Log("SDL_CreateGPUTransferBuffer failed: %s", SDL_GetError());
        SDL_ReleaseGPUTexture(gpu, texture);
        return false;
    }
    void *mapped = SDL_MapGPUTransferBuffer(gpu, tb, false);
    if (mapped == NULL) {
        SDL_Log("SDL_MapGPUTransferBuffer failed: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(gpu, tb);
        SDL_ReleaseGPUTexture(gpu, texture);
        return false;
    }
    memcpy(mapped, pixels, bytes);
    SDL_UnmapGPUTransferBuffer(gpu, tb);

    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu);
    if (cmd == NULL) {
        SDL_Log("SDL_AcquireGPUCommandBuffer failed: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(gpu, tb);
        SDL_ReleaseGPUTexture(gpu, texture);
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src = { .transfer_buffer = tb, .offset = 0 };
    SDL_GPUTextureRegion dst = {
        .texture = texture,
        .w = (Uint32)width, .h = (Uint32)height, .d = 1,
    };
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);
    if (levels > 1) {
        SDL_GenerateMipmapsForGPUTexture(cmd, texture);
    }
    SDL_SubmitGPUCommandBuffer(cmd);

    /* Releasing the transfer buffer right after submitting is allowed: SDL
     * keeps it alive until the GPU has finished the copy. */
    SDL_ReleaseGPUTransferBuffer(gpu, tb);

    out->gpu_texture = texture;
    out->width       = width;
    out->height      = height;
    return true;
}

bool texture_decode(TexturePixels *out, const char *path)
{
    memset(out, 0, sizeof *out);

    /* Build "<folder of the executable>/<path>" (see core/paths.h). */
    char full_path[1024];
    if (!asset_path(full_path, sizeof full_path, path)) {
        return false;
    }

    /* Read the whole file into memory. SDL_LoadFile allocates the buffer;
     * we OWN it and must SDL_free it. */
    size_t file_size = 0;
    void *file_data = SDL_LoadFile(full_path, &file_size);
    if (file_data == NULL) {
        SDL_Log("Image %s not loaded: %s", path, SDL_GetError());
        return false;
    }

    /* Decode. The last argument (4) asks for 4 channels (RGBA) whatever the
     * file has. stb_image allocates the pixel array; we own it until
     * stbi_image_free (texture_pixels_free). */
    int width = 0, height = 0, channels_in_file = 0;
    Uint8 *pixels = stbi_load_from_memory(file_data, (int)file_size,
                                          &width, &height, &channels_in_file, 4);
    SDL_free(file_data);   /* the compressed bytes aren't needed any more */
    if (pixels == NULL) {
        SDL_Log("Image %s could not be decoded: %s", path, stbi_failure_reason());
        return false;
    }

    /* Premultiply (see texture.h). 'pixels' is one flat array: pixel i's
     * red is at [i*4 + 0], green [i*4 + 1], blue [i*4 + 2], alpha [i*4 + 3].
     * '+ 127) / 255' divides with rounding instead of always rounding down. */
    size_t count = (size_t)width * (size_t)height;
    /* The analyzer can't see that stb_image allocated width x height x 4
     * bytes, so it flags the writes below; they stay inside the buffer. */
    /* NOLINTBEGIN(clang-analyzer-security.ArrayBound) */
    for (size_t i = 0; i < count; i++) {
        Uint8 *px = &pixels[i * 4];   /* points at this pixel's 4 bytes */
        unsigned a = px[3];
        px[0] = (Uint8)((px[0] * a + 127) / 255);
        px[1] = (Uint8)((px[1] * a + 127) / 255);
        px[2] = (Uint8)((px[2] * a + 127) / 255);
    }
    /* NOLINTEND(clang-analyzer-security.ArrayBound) */
    out->pixels = pixels;
    out->width  = width;
    out->height = height;
    return true;
}

bool texture_upload(Texture *out, SDL_GPUDevice *gpu, const TexturePixels *px)
{
    memset(out, 0, sizeof *out);
    if (px == NULL || px->pixels == NULL) return false;
    return upload(out, gpu, px->width, px->height, px->pixels, mip_levels(px->width, px->height));
}

void texture_pixels_free(TexturePixels *px)
{
    if (px->pixels != NULL) stbi_image_free(px->pixels);
    px->pixels = NULL;
    px->width = px->height = 0;
}

bool texture_load(Texture *out, SDL_GPUDevice *gpu, const char *path)
{
    TexturePixels px;
    if (!texture_decode(&px, path)) {
        memset(out, 0, sizeof *out);
        return false;
    }
    bool ok = texture_upload(out, gpu, &px);
    texture_pixels_free(&px);   /* the GPU has its own copy now */
    if (ok) {
        SDL_Log("Loaded %s (%dx%d)", path, out->width, out->height);
    }
    return ok;
}

bool texture_create_rgba(Texture *out, SDL_GPUDevice *gpu, int width, int height,
                         const Uint8 *pixels)
{
    memset(out, 0, sizeof *out);
    return upload(out, gpu, width, height, pixels, 1);
}

void texture_release(Texture *t, SDL_GPUDevice *gpu)
{
    if (t->gpu_texture != NULL && gpu != NULL) {
        SDL_ReleaseGPUTexture(gpu, t->gpu_texture);
    }
    memset(t, 0, sizeof *t);
}
