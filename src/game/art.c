/* =============================================================================
 * game/art.c: loading and looking up the generated images
 * ============================================================================= */

#include "game/art.h"

#include <string.h>   /* memset */
#include "render/texture.h"   /* texture_decode / _upload (M12 streaming) */

/* File for each ArtId, relative to the executable's folder. A
 * "designated initialiser" ([ART_SHIP] = ...) ties each path to its enum
 * value, so the order of the lines doesn't matter. CMake copies assets/
 * next to the executable at build time. */
static const char *const ART_PATHS[ART_COUNT] = {
    [ART_SHIP]   = "assets/sprites/ship.png",
    [ART_RAY]    = "assets/sprites/ray.png",
    [ART_HEX]    = "assets/sprites/hex.png",
    [ART_SHARD]  = "assets/sprites/shard.png",
    [ART_DIVER]     = "assets/sprites/diver.png",
    [ART_SHIELDED]  = "assets/sprites/shielded.png",
    [ART_SPLITTER]  = "assets/sprites/splitter.png",
    [ART_SPLITLING] = "assets/sprites/splitling.png",
    [ART_GUNNER]    = "assets/sprites/gunner.png",
    [ART_BOSS]      = "assets/sprites/boss.png",
    [ART_BOSS_HIVE]    = "assets/sprites/boss_hive.png",
    [ART_BOSS_PRISM]   = "assets/sprites/boss_prism.png",
    [ART_BOSS_HELIX]   = "assets/sprites/boss_helix.png",
    [ART_BOSS_STINGER] = "assets/sprites/boss_stinger.png",
    [ART_BOSS_BASTION] = "assets/sprites/boss_bastion.png",
    [ART_PU_RAPID]  = "assets/sprites/pu_rapid.png",
    [ART_PU_SPREAD] = "assets/sprites/pu_spread.png",
    [ART_PU_LASER]  = "assets/sprites/pu_laser.png",
    [ART_PU_SHIELD] = "assets/sprites/pu_shield.png",
    [ART_PU_DRONES] = "assets/sprites/pu_drones.png",
    [ART_PU_BOMB]   = "assets/sprites/pu_bomb.png",
    [ART_PU_SLOWMO] = "assets/sprites/pu_slowmo.png",
    [ART_PU_REPAIR] = "assets/sprites/pu_repair.png",
    [ART_PU_ONEUP]  = "assets/sprites/pu_oneup.png",
    [ART_PU_MEDAL]  = "assets/sprites/pu_medal.png",
    [ART_CARRIER]   = "assets/sprites/carrier.png",
    [ART_STRIDER]    = "assets/sprites/strider.png",
    [ART_JUGGERNAUT] = "assets/sprites/juggernaut.png",
    [ART_ESCORT]     = "assets/sprites/escort.png",
    [ART_TELEPORTER] = "assets/sprites/teleporter.png",
    [ART_KAMIKAZE]   = "assets/sprites/kamikaze.png",
    [ART_ELITE]      = "assets/sprites/elite.png",
    [ART_DRONE]      = "assets/sprites/drone.png",
    [ART_METEOR_BIG]   = "assets/sprites/meteor_big.png",
    [ART_METEOR_SMALL] = "assets/sprites/meteor_small.png",
    [ART_ICON_KILL]    = "assets/sprites/icon_kill.png",
    [ART_ICON_WAVE]    = "assets/sprites/icon_wave.png",
    [ART_ICON_SKILL]   = "assets/sprites/icon_skill.png",
    [ART_ICON_SCORE]   = "assets/sprites/icon_score.png",
    [ART_ICON_HARD]    = "assets/sprites/icon_hard.png",
    [ART_ICON_BOSS]    = "assets/sprites/icon_boss.png",
    [ART_ICON_POWER]   = "assets/sprites/icon_power.png",
    [ART_ICON_BONUS]   = "assets/sprites/icon_bonus.png",
    [ART_ICON_COSMOS]  = "assets/sprites/icon_cosmos.png",
    [ART_ICON_SHIP]    = "assets/sprites/icon_ship.png",
    [ART_NEBULA] = "assets/backgrounds/nebula.png",
    [ART_BG_1]  = "assets/backgrounds/bg_01.png",
    [ART_BG_2]  = "assets/backgrounds/bg_02.png",
    [ART_BG_3]  = "assets/backgrounds/bg_03.png",
    [ART_BG_4]  = "assets/backgrounds/bg_04.png",
    [ART_BG_5]  = "assets/backgrounds/bg_05.png",
    [ART_BG_6]  = "assets/backgrounds/bg_06.png",
    [ART_BG_7]  = "assets/backgrounds/bg_07.png",
    [ART_BG_8]  = "assets/backgrounds/bg_08.png",
    [ART_BG_9]  = "assets/backgrounds/bg_09.png",
    [ART_BG_10] = "assets/backgrounds/bg_10.png",
    [ART_PLANET_GAS]    = "assets/space/gas.png",
    [ART_PLANET_ICE]    = "assets/space/ice.png",
    [ART_PLANET_MOON]   = "assets/space/moon.png",
    [ART_PLANET_OCEAN]  = "assets/space/ocean.png",
    [ART_PLANET_RED]    = "assets/space/red.png",
    [ART_PLANET_RINGED] = "assets/space/ringed.png",
    [ART_PLANET_VIOLET] = "assets/space/violet.png",
    [ART_DOT]           = NULL,   /* made in code (make_dot) */
};

#define BG_ARRIVE_FADE_NS 500000000ull   /* half a second */

float art_fade_in(const Art *art, ArtId id)
{
    if (art == NULL || id < 0 || id >= ART_COUNT || !art_is_streamed(id)) return 1.0f;
    Uint64 age = SDL_GetTicksNS() - art->loaded_at[id];
    return age >= BG_ARRIVE_FADE_NS ? 1.0f : (float)age / (float)BG_ARRIVE_FADE_NS;
}

bool art_is_background(ArtId id)
{
    return id >= ART_NEBULA && id < ART_NEBULA + ART_BACKGROUND_COUNT;
}

bool art_is_streamed(ArtId id)
{
    return art_is_background(id) || (id >= ART_PLANET_GAS && id <= ART_PLANET_VIOLET);
}

/* The 4K file for streamed 'id' (M12): the same folder plus "4k/", e.g.
 * assets/backgrounds/4k/bg_01.jpg (opaque backgrounds are JPEG) or
 * assets/space/4k/gas.png (planets need alpha). Written into 'out'. */
static void hires_path(ArtId id, char *out, size_t size)
{
    const char *path = ART_PATHS[id];               /* "assets/backgrounds/bg_01.png" */
    const char *name = SDL_strrchr(path, '/') + 1;  /* "bg_01.png" */
    int dir  = (int)(name - path);                  /* "assets/backgrounds/" */
    int stem = (int)SDL_strlen(name) - 4;           /* without ".png" */
    SDL_snprintf(out, size, "%.*s4k/%.*s%s", dir, path, stem, name, art_is_background(id) ? ".jpg" : ".png");
}

/* The soft dot (M12): a 64x64 white disc whose alpha falls off smoothly
 * from the centre (a Gaussian-like curve), premultiplied. Drawn small it's
 * a round star at any resolution; stretched it's a warp streak. */
static void make_dot(Texture *out, SDL_GPUDevice *gpu)
{
    enum { N = 64 };
    TexturePixels px = { .pixels = SDL_malloc(N * N * 4), .width = N, .height = N };
    if (px.pixels == NULL) return;
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            float dx = ((float)x + 0.5f) / (float)N * 2.0f - 1.0f, dy = ((float)y + 0.5f) / (float)N * 2.0f - 1.0f;
            float d2 = dx * dx + dy * dy;                       /* 0 centre .. 1 edge */
            float a  = d2 >= 1.0f ? 0.0f : SDL_expf(-d2 * 5.0f) * (1.0f - d2);
            Uint8 v  = (Uint8)(a * 255.0f + 0.5f);
            Uint8 *p = &px.pixels[(y * N + x) * 4];
            p[0] = p[1] = p[2] = p[3] = v;                      /* premultiplied white */
        }
    }
    texture_upload(out, gpu, &px);
    texture_pixels_free(&px);   /* SDL_free underneath (stb's allocator is SDL's) */
}

const Texture *art_dot(const Art *art)
{
    if (art == NULL || art->textures[ART_DOT].gpu_texture == NULL) return NULL;
    return &art->textures[ART_DOT];
}

/* Step 1 of art_stream (called with the lock held): the worker finished a
 * decode. Upload it if it's still wanted at the size we want now (asked
 * for 4K but only the 1080p file exists: that's fine; a 4K image after
 * switching down to 1080p is not: too much memory). */
static void take_finished_decode(Art *art, SDL_GPUDevice *gpu, const bool *wanted, bool hires)
{
    ArtStream *s = &art->stream;
    if (s->done < 0) return;
    int id = s->done;
    bool right_size = (s->done_requested == hires) && (s->done_hires == hires || hires);
    if (!s->done_ok) {
        /* Neither file decodes: stop asking for it. (Only if it was
         * asked for at the size we want now: a failure at the old size
         * says nothing about the new one.) */
        if (s->done_requested == hires) art->failed[id] = true;
    } else if (wanted[id] && right_size) {
        /* Upload into a NEW texture first, and only then swap it in: if
         * the upload fails (out of GPU memory, too big for the GPU) the
         * old image stays on screen, and 'failed' stops the worker from
         * decoding it again and again (M14 review). */
        Texture fresh;
        if (texture_upload(&fresh, gpu, &s->done_pixels)) {
            bool had = art->textures[id].gpu_texture != NULL;
            texture_release(&art->textures[id], gpu);   /* the old size, if any (released only now) */
            art->textures[id] = fresh;                 /* a struct copy: the Texture now owns the GPU object */
            art->loaded_hires[id] = hires;   /* counts as "the right size" even if it fell back */
            if (!had) art->loaded_at[id] = SDL_GetTicksNS();   /* a swap in place doesn't fade in again */
            SDL_Log("Background %s streamed in (%dx%d)", ART_PATHS[id], art->textures[id].width, art->textures[id].height);
        } else {
            art->failed[id] = true;
            SDL_Log("Background %s could not be uploaded to the GPU; keeping what's there", ART_PATHS[id]);
        }
    }
    texture_pixels_free(&s->done_pixels);
    s->done = -1;
    SDL_SignalCondition(s->wake);   /* it may be waiting to hand over the next */
}

/* The worker thread. It waits for a job, decodes it WITHOUT the lock held
 * (decoding is the slow part; the main thread must never wait for it), then
 * hands the pixels over. 'data' is the Art (passed through SDL_CreateThread). */
static int SDLCALL stream_thread(void *data)
{
    Art *art = data;
    ArtStream *s = &art->stream;
    SDL_LockMutex(s->lock);
    for (;;) {
        while (!s->quit && (s->job < 0 || s->done >= 0)) {
            SDL_WaitCondition(s->wake, s->lock);   /* unlocks while asleep, relocks on waking */
        }
        if (s->quit) break;
        int  id    = s->job;
        bool hires = s->job_hires;
        s->job_hires_taken = hires;
        s->job  = -1;
        s->busy = true;
        SDL_UnlockMutex(s->lock);

        TexturePixels px;
        bool ok = false;
        if (hires) {
            char path[256];
            hires_path((ArtId)id, path, sizeof path);
            ok = texture_decode(&px, path);
        }
        if (!ok) {
            hires = false;   /* no 4K file: the 1080p one will do */
            ok = texture_decode(&px, ART_PATHS[id]);
        }

        SDL_LockMutex(s->lock);
        s->busy = false;
        /* Hand the result back, success or not: a failure must be recorded
         * too, or the main thread would ask for the same file forever
         * (review: one bad file stalled every image after it). */
        s->done            = id;
        s->done_hires      = hires;
        s->done_requested  = s->job_hires_taken;
        s->done_ok         = ok;
        s->done_pixels     = ok ? px : (TexturePixels){ 0 };   /* ownership passes to the main thread */
    }
    SDL_UnlockMutex(s->lock);
    return 0;
}

void art_load(Art *art, SDL_GPUDevice *gpu)
{
    memset(art, 0, sizeof *art);
    art->sprites_enabled    = true;
    art->background_enabled = true;
    art->stream.job  = -1;
    art->stream.done = -1;

    for (int i = 0; i < ART_COUNT; i++) {
        if (art_is_streamed((ArtId)i) || ART_PATHS[i] == NULL) continue;   /* streamed or made in code (M12) */
        /* texture_load logs its own error and leaves the Texture empty, so
         * a missing file simply means "use the fallback" later. */
        texture_load(&art->textures[i], gpu, ART_PATHS[i]);
    }

    make_dot(&art->textures[ART_DOT], gpu);

    ArtStream *s = &art->stream;
    s->lock = SDL_CreateMutex();
    s->wake = SDL_CreateCondition();
    if (s->lock != NULL && s->wake != NULL) {
        s->thread = SDL_CreateThread(stream_thread, "art stream", art);
    }
    if (s->thread == NULL) {
        SDL_Log("Background streaming thread not started: %s (backgrounds load on the main thread)", SDL_GetError());
    }
}

void art_stream(Art *art, SDL_GPUDevice *gpu, const ArtId *want, int count, bool hires)
{
    if (art == NULL || gpu == NULL) return;
    ArtStream *s = &art->stream;
    bool wanted[ART_COUNT] = { false };
    for (int i = 0; i < count; i++) {
        if (want[i] >= 0 && want[i] < ART_COUNT && art_is_streamed(want[i])) wanted[want[i]] = true;
    }
    /* The resolution changed: each image is swapped for the new size as it
     * arrives (the old one stays on screen until then: no blank sky), and
     * files that failed get another chance. */
    if (hires != art->hires) {
        art->hires = hires;
        SDL_memset(art->failed, 0, sizeof art->failed);
    }
    /* Release the ones nobody needs (the GPU may still be drawing them:
     * SDL_ReleaseGPUTexture waits until it's done, so this is safe). */
    for (int i = 0; i < ART_COUNT; i++) {
        if (art_is_streamed((ArtId)i) && !wanted[i] && art->textures[i].gpu_texture != NULL) {
            texture_release(&art->textures[i], gpu);
        }
    }

    if (s->thread == NULL) {
        /* No thread: load the first missing one right here (a hitch, but it works). */
        for (int i = 0; i < count; i++) {
            ArtId id = want[i];
            if (!art_is_streamed(id) || art->failed[id]) continue;
            if (art->textures[id].gpu_texture != NULL && art->loaded_hires[id] == hires) continue;
            texture_release(&art->textures[id], gpu);
            char path[256];
            hires_path(id, path, sizeof path);
            if (!(hires && texture_load(&art->textures[id], gpu, path))) texture_load(&art->textures[id], gpu, ART_PATHS[id]);
            if (art->textures[id].gpu_texture == NULL) art->failed[id] = true;
            art->loaded_hires[id] = hires;
            art->loaded_at[id] = SDL_GetTicksNS();
            break;
        }
        return;
    }

    SDL_LockMutex(s->lock);
    take_finished_decode(art, gpu, wanted, hires);   /* 1 */
    /* 2. Nothing in progress: ask for the first wanted one that's missing
     * (in the caller's order, so the most urgent comes first). */
    if (s->job < 0 && !s->busy && s->done < 0) {
        for (int i = 0; i < count; i++) {
            ArtId id = want[i];
            bool missing = art->textures[id].gpu_texture == NULL || art->loaded_hires[id] != hires;
            if (art_is_streamed(id) && missing && !art->failed[id]) {
                s->job = (int)id;
                s->job_hires = hires;
                SDL_SignalCondition(s->wake);
                break;
            }
        }
    }
    SDL_UnlockMutex(s->lock);
}

void art_release(Art *art, SDL_GPUDevice *gpu)
{
    ArtStream *s = &art->stream;
    if (s->thread != NULL) {
        SDL_LockMutex(s->lock);
        s->quit = true;
        SDL_SignalCondition(s->wake);
        SDL_UnlockMutex(s->lock);
        SDL_WaitThread(s->thread, NULL);   /* it finishes its current decode, then exits */
        s->thread = NULL;
    }
    texture_pixels_free(&s->done_pixels);   /* a decode nobody collected */
    if (s->wake != NULL) SDL_DestroyCondition(s->wake);
    if (s->lock != NULL) SDL_DestroyMutex(s->lock);
    s->wake = NULL;
    s->lock = NULL;
    for (int i = 0; i < ART_COUNT; i++) {
        texture_release(&art->textures[i], gpu);
    }
}

ArtId art_background(int wave)
{
    int index = (SDL_max(wave, 1) - 1) % ART_BACKGROUND_COUNT;
    return (ArtId)(ART_NEBULA + index);
}

const Texture *art_get(const Art *art, ArtId id)
{
    if (art == NULL || id < 0 || id >= ART_COUNT) {
        return NULL;   /* ART_COUNT is used to mean "no image for this" */
    }
    bool background = art_is_streamed(id);   /* M12: planets follow the BACKGROUND setting too */
    bool enabled = background ? art->background_enabled : art->sprites_enabled;
    const Texture *t = &art->textures[id];   /* address of the array element */
    return (enabled && t->gpu_texture != NULL) ? t : NULL;
}
