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
#include "render/texture.h"   /* Texture, TexturePixels */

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
    /* M12 stage 5: meteors (wave events) and the achievement icons (one per
     * AchIcon, IN AchIcon ORDER: the screen finds one as ART_ICON_KILL + icon). */
    ART_METEOR_BIG,
    ART_METEOR_SMALL,
    ART_ICON_KILL, ART_ICON_WAVE, ART_ICON_SKILL, ART_ICON_SCORE, ART_ICON_HARD,
    ART_ICON_BOSS, ART_ICON_POWER, ART_ICON_BONUS, ART_ICON_COSMOS, ART_ICON_SHIP,
    ART_NEBULA,      /* full-screen background layer under the starfield: the menus' and wave 1's */
    /* M10: the other wave backgrounds, in their cycle order (art_background). */
    ART_BG_1, ART_BG_2, ART_BG_3, ART_BG_4, ART_BG_5,
    ART_BG_6, ART_BG_7, ART_BG_8, ART_BG_9, ART_BG_10,
    /* M12 living space: planets and moons drifting far behind the action
     * (streamed like the backgrounds, with 4K versions). */
    ART_PLANET_GAS, ART_PLANET_ICE, ART_PLANET_MOON, ART_PLANET_OCEAN,
    ART_PLANET_RED, ART_PLANET_RINGED, ART_PLANET_VIOLET,
    /* M12: a soft round dot made in code at start-up (stars, dust, comets);
     * not a file, and drawn even with GRAPHICS = VECTOR. */
    ART_DOT,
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

/* M12: the backgrounds are STREAMED. Sprites are small and all loaded at
 * start-up; a background is big (4K: 33 MB on the GPU), so only the ones
 * needed right now are kept. A WORKER THREAD decodes one file at a time
 * (that's the slow part: ~0.1-0.3 s for a 4K image) and the main thread
 * uploads it to the GPU between frames (art_stream). While a background
 * isn't there yet, art_get returns NULL and the game draws plain space.
 *
 * The thread and the main thread share 'job' and 'done' below; every
 * access to them happens with 'lock' held (a MUTEX: only one thread at a
 * time can hold it), and the thread sleeps on 'wake' (a CONDITION
 * variable) until there's work, so it uses no CPU while idle. */
typedef struct ArtStream {
    SDL_Thread    *thread;      /* OWNED: joined in art_release */
    SDL_Mutex     *lock;        /* OWNED */
    SDL_Condition *wake;        /* OWNED */
    bool           quit;        /* main -> thread: stop (under lock) */
    int            job;         /* main -> thread: the ArtId to decode, or -1 */
    bool           job_hires;   /*   ...from the 4K folder? */
    bool           busy;        /* the thread is decoding 'job' right now */
    int            done;        /* thread -> main: the ArtId decoded, or -1 */
    bool           done_hires;  /*   ...which file it came from (a 4K request may fall back to 1080p) */
    bool           done_requested;  /*   ...and whether 4K had been asked for */
    bool           done_ok;     /*   ...false: neither file could be decoded */
    bool           job_hires_taken; /* the thread's copy of job_hires while it works */
    TexturePixels  done_pixels; /* OWNED until uploaded or dropped */
} ArtStream;

typedef struct Art {
    Texture   textures[ART_COUNT];   /* OWNED GPU textures; empty if not loaded */
    bool      sprites_enabled;       /* false: draw ship/enemies as vectors (dev key F4) */
    bool      background_enabled;    /* false: no nebula layer (dev key F5)               */
    bool      hires;                 /* M12: backgrounds come from assets/backgrounds/4k */
    bool      loaded_hires[ART_COUNT];   /* which folder each loaded background came from */
    Uint64    loaded_at[ART_COUNT];      /* when each background arrived (SDL_GetTicksNS): it fades in */
    bool      failed[ART_COUNT];         /* streamed files that couldn't be decoded: not asked for again */
    ArtStream stream;
} Art;

/* Loads every sprite it can (missing files are logged and skipped) and
 * starts the background thread. Backgrounds arrive through art_stream. */
void art_load(Art *art, SDL_GPUDevice *gpu);

/* Call once per frame on the main thread (M12). 'want' lists the
 * backgrounds needed now or soon (count entries; others are released);
 * 'hires' picks the 4K files (the scene is drawn bigger than 1080p).
 * Uploads a finished background, asks the thread for the next missing one. */
void art_stream(Art *art, SDL_GPUDevice *gpu, const ArtId *want, int count, bool hires);

/* How far a streamed background has faded in since it arrived, 0..1 (1 for
 * everything that isn't streamed). Drawing multiplies its alpha by this, so
 * a late background appears softly instead of popping in. */
float art_fade_in(const Art *art, ArtId id);

/* True for the streamed (background) ids. */
bool art_is_background(ArtId id);

/* M12: true for every streamed id (backgrounds and planets). */
bool art_is_streamed(ArtId id);

enum { ART_PLANET_COUNT = ART_PLANET_VIOLET - ART_PLANET_GAS + 1 };

/* M12: the soft dot texture (never NULL once art_load has run, whatever the
 * graphics setting), or NULL for a NULL art. */
const Texture *art_dot(const Art *art);

/* Releases all textures. Safe on a partly loaded or zeroed Art. */
void art_release(Art *art, SDL_GPUDevice *gpu);

/* The texture to draw for 'id', or NULL when the caller should draw its
 * fallback instead: 'art' is NULL, that layer is switched off, or the
 * image didn't load. */
const Texture *art_get(const Art *art, ArtId id);
