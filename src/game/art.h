/* =============================================================================
 * game/art.h: the game's generated images (sprites and background)
 *
 * Art is a small "asset table": one Texture per ArtId, loaded at start-up
 * from assets/ (next to the executable). Any image that fails to load stays
 * empty, and the drawing code falls back to the hand-made vector shapes,
 * so the game always runs, even with no asset files at all.
 *
 * Ownership: the App owns the Art struct (embedded) and therefore every
 * GPU texture in it. art_release() must run before the GPU device is
 * destroyed. The game only ever BORROWS the Art through a const pointer
 * while drawing, and may be given NULL (the headless tests do that).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>
#include "render/texture.h"

typedef enum ArtId {
    ART_SHIP,
    ART_RAY,
    ART_HEX,
    ART_SHARD,
    ART_DIVER,       /* M7 enemies */
    ART_SHIELDED,
    ART_SPLITTER,
    ART_SPLITLING,
    ART_GUNNER,
    ART_BOSS,        /* the Core Warden's hull (turrets and core are drawn on top) */
    ART_BOSS_HIVE,   /* M8: the other bosses' hulls (parts, core, shield drawn on top) */
    ART_BOSS_PRISM,
    ART_BOSS_HELIX,
    ART_BOSS_STINGER,
    ART_BOSS_BASTION,
    /* M9 power-ups: one icon per PickupType, IN PickupType ORDER (pickup.c
     * finds a type's icon as ART_PU_RAPID + type). */
    ART_PU_RAPID,
    ART_PU_SPREAD,
    ART_PU_LASER,
    ART_PU_SHIELD,
    ART_PU_DRONES,
    ART_PU_BOMB,
    ART_PU_SLOWMO,
    ART_PU_REPAIR,
    ART_PU_ONEUP,
    ART_PU_MEDAL,
    ART_CARRIER,     /* the bonus carrier's hull, side view */
    ART_NEBULA,      /* full-screen background layer under the starfield */
    ART_COUNT
} ArtId;

typedef struct Art {
    Texture textures[ART_COUNT];   /* OWNED GPU textures; empty if not loaded */
    bool    sprites_enabled;       /* false: draw ship/enemies as vectors (dev key F4) */
    bool    background_enabled;    /* false: no nebula layer (dev key F5)               */
} Art;

/* Loads every image it can. Missing files are logged and skipped. */
void art_load(Art *art, SDL_GPUDevice *gpu);

/* Releases all textures. Safe on a partly loaded or zeroed Art. */
void art_release(Art *art, SDL_GPUDevice *gpu);

/* The texture to draw for 'id', or NULL when the caller should draw its
 * fallback instead: 'art' is NULL, that layer is switched off, or the
 * image didn't load. */
const Texture *art_get(const Art *art, ArtId id);
