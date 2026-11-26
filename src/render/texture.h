/* =============================================================================
 * render/texture.h: images on the GPU (sprites, backgrounds)
 *
 * A Texture is a picture that lives in GPU memory, ready for shaders to read.
 * texture_load() reads a PNG (or JPEG) file with stb_image, copies the pixels
 * to the GPU, builds the smaller "mipmap" copies, and frees the CPU copy again.
 *
 * PREMULTIPLIED ALPHA: while loading, every pixel's red, green and blue are
 * multiplied by its alpha (opacity). A half-transparent pure red pixel
 * (1, 0, 0, 0.5) is stored as (0.5, 0, 0, 0.5). This makes blending and the
 * shrinking of images for mipmaps correct at soft edges (no dark fringes),
 * and it lets one blend mode handle both "normal" and glowing pixels. See
 * the blend state in renderer.c.
 *
 * Ownership: whoever calls texture_load() OWNS the GPU texture inside and
 * must call texture_release() before the GPU device is destroyed.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>

typedef struct Texture {
    SDL_GPUTexture *gpu_texture;   /* OWNED; NULL if not loaded */
    int             width, height; /* in pixels */
} Texture;

/* Loads a PNG (or JPG/BMP/TGA) from 'path', which is RELATIVE to the folder
 * of the executable (SDL_GetBasePath), e.g. "assets/sprites/ship.png".
 * On failure it logs why, leaves 'out' zeroed (gpu_texture == NULL) and
 * returns false. Callers treat a missing image as "use the fallback". */
bool texture_load(Texture *out, SDL_GPUDevice *gpu, const char *path);

/* M12: loading split in two, so the slow part can run on another thread.
 * texture_decode reads and decodes the file into CPU memory (premultiplied
 * RGBA8): it touches no GPU state, so ANY thread may call it. Then the
 * MAIN thread calls texture_upload to make the GPU texture (with mipmaps),
 * and texture_pixels_free to free the CPU copy (always, success or not).
 * The pixels are OWNED by the TexturePixels until freed. */
typedef struct TexturePixels {
    Uint8 *pixels;          /* OWNED (stb_image's allocation); NULL if none */
    int    width, height;
} TexturePixels;

bool texture_decode(TexturePixels *out, const char *path);
bool texture_upload(Texture *out, SDL_GPUDevice *gpu, const TexturePixels *px);
void texture_pixels_free(TexturePixels *px);

/* Creates a texture from RGBA8 pixels already in memory (premultiplied),
 * without mipmaps. Used for the renderer's 1x1 white texture. */
bool texture_create_rgba(Texture *out, SDL_GPUDevice *gpu, int width, int height,
                         const Uint8 *pixels);

/* Releases the GPU texture. Safe on an unloaded (zeroed) Texture. */
void texture_release(Texture *t, SDL_GPUDevice *gpu);
