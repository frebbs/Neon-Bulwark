/* =============================================================================
 * game/hud.h: heads-up display: score, hi-score, wave, lives and banners
 * ============================================================================= */
#pragma once

#include "render/renderer.h"
#include "game/art.h"
#define HUD_BOTTOM_MID  1054.0f   /* middle of the strip under the ground line */   /* M14: in the header so other modules use it, not a copy */

/* A FORWARD DECLARATION: it tells the compiler "a struct called World exists"
 * without including world.h. That's enough to use POINTERS to it, because
 * every pointer is the same size whatever it points to. This avoids a
 * circular include (world.c includes hud.h; hud.c includes world.h). */
struct World;

/* 'art' (may be NULL) picks sprite or vector icons for the lives. */
void hud_draw(const struct World *w, Renderer *r, const Art *art);
