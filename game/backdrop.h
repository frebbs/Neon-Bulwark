/* =============================================================================
 * game/backdrop.h: what moves behind the menus
 *
 * The engine's menu screens call these two; what they draw is the game's
 * choice. Here it is the same living space the game flies through (deep
 * space colour, the nebula, twinkling stars, a planet drifting by), calm,
 * driven by the menus' clock: game/world_draw.c draws it.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL_stdinc.h>
#include "render/renderer.h"
#include "render/art.h"

/* Draws the backdrop for menu tick 'tick' (60 per second), interpolated by
 * 'alpha' (0..1) towards the next tick. 'strength' and 'lights' are for
 * games whose backdrop can be dimmed or tinted; this one is always the
 * same. 'art' may be NULL (then plain space and stars). */
void backdrop_draw(Renderer *r, const Art *art, Uint64 tick, float alpha, float strength, const Color *lights);

/* A layer of the title screens' own under the backdrop: nothing here (the
 * backdrop is already the whole picture). */
void backdrop_draw_title(Renderer *r, const Art *art, Uint64 tick, float alpha);

/* The menus' clock in seconds, as of the last backdrop drawn (0 before the
 * first). The image streamer (game/hooks.c) asks which planets that view
 * shows. */
float bulwark_menu_seconds(void);
