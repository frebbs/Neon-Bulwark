/* =============================================================================
 * game/art.h: the game's images (the list is game/art.def)
 *
 * The engine loads and hands out the images (render/art.h: art_get returns
 * NULL when a file is missing or GRAPHICS is VECTOR, so everything has a
 * vector shape). This header adds what only this game knows about its list:
 * which background belongs to which wave, and how many planets there are.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL_stdinc.h>   /* SDL_max */
#include "render/art.h"

/* How many backgrounds the waves cycle through: ART_NEBULA and ART_BG_1..10.
 * Their colours step round the colour wheel (violet -> blue -> teal -> green
 * -> amber -> red -> plum -> back to violet), so each wave's background is a
 * near neighbour of the last; all are processed to the same brightness
 * (tools/process_background.py). */
enum { ART_BACKGROUND_COUNT = ART_BG_10 - ART_NEBULA + 1 };

/* The planets (streamed like the backgrounds, with 4K versions). */
enum { ART_PLANET_COUNT = ART_PLANET_VIOLET - ART_PLANET_GAS + 1 };

/* The background for wave 'wave' (1, 2, ...): wave 1 is the nebula the
 * menus show, then each wave the next one, round and round. 'static
 * inline': a function small enough to live in the header; every file that
 * includes it gets its own private copy, so nothing is defined twice. */
static inline ArtId art_background(int wave)
{
    const int index = (SDL_max(wave, 1) - 1) % ART_BACKGROUND_COUNT;
    return (ArtId)(ART_NEBULA + index);
}
