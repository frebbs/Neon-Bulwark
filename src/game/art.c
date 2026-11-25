/* =============================================================================
 * game/art.c: loading and looking up the generated images
 * ============================================================================= */

#include "game/art.h"

#include <string.h>   /* memset */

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
    [ART_NEBULA] = "assets/backgrounds/nebula.png",
};

void art_load(Art *art, SDL_GPUDevice *gpu)
{
    memset(art, 0, sizeof *art);
    art->sprites_enabled    = true;
    art->background_enabled = true;

    for (int i = 0; i < ART_COUNT; i++) {
        /* texture_load logs its own error and leaves the Texture empty, so
         * a missing file simply means "use the fallback" later. */
        texture_load(&art->textures[i], gpu, ART_PATHS[i]);
    }
}

void art_release(Art *art, SDL_GPUDevice *gpu)
{
    for (int i = 0; i < ART_COUNT; i++) {
        texture_release(&art->textures[i], gpu);
    }
}

const Texture *art_get(const Art *art, ArtId id)
{
    if (art == NULL || id < 0 || id >= ART_COUNT) {
        return NULL;   /* ART_COUNT is used to mean "no image for this" */
    }
    bool enabled = (id == ART_NEBULA) ? art->background_enabled : art->sprites_enabled;
    const Texture *t = &art->textures[id];   /* address of the array element */
    return (enabled && t->gpu_texture != NULL) ? t : NULL;
}
