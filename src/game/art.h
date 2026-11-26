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
    /* M11 art round: the two new ships, the four new enemies and the boss drone. */
    ART_STRIDER,
    ART_JUGGERNAUT,
    ART_ESCORT,
    ART_TELEPORTER,
    ART_KAMIKAZE,
    ART_ELITE,
    ART_DRONE,
    ART_NEBULA,      /* full-screen background layer under the starfield: the menus' and wave 1's */
    /* M10: the other wave backgrounds, in their cycle order (art_background). */
    ART_BG_1, ART_BG_2, ART_BG_3, ART_BG_4, ART_BG_5,
    ART_BG_6, ART_BG_7, ART_BG_8, ART_BG_9, ART_BG_10,
    ART_COUNT
} ArtId;

/* How many backgrounds the waves cycle through: ART_NEBULA and ART_BG_1..10.
 * Their colours step round the colour wheel (violet -> blue -> teal -> green
 * -> amber -> red -> plum -> back to violet), so each wave's background is a
 * near neighbour of the last; all are processed to the same brightness
 * (tools/process_background.py). */
enum { ART_BACKGROUND_COUNT = ART_BG_10 - ART_NEBULA + 1 };

/* The background for wave 'wave' (1, 2, ...): wave 1 is the nebula the
 * menus show, then each wave the next one, round and round. */
ArtId art_background(int wave);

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
