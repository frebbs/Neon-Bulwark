/* =============================================================================
 * render/neon.h: "neon tube" drawing helpers built on the renderer
 *
 * A neon line is a single line drawn in an over-bright (HDR) version of its
 * colour. The real glow comes from the bloom pass in postfx.c, which spreads
 * light from bright pixels into their surroundings.
 * ============================================================================= */
#pragma once

#include "render/renderer.h"

/* How much brighter than its nominal colour a neon tube is drawn. Values
 * above 1.0 bloom strongly and turn slightly white-hot after tone mapping. */
#define NEON_INTENSITY 2.0f

/* Returns a copy of 'c' with a different opacity. Color is passed BY VALUE,
 * so changing the copy doesn't affect the caller's variable. */
static inline Color color_with_alpha(Color c, float a)
{
    c.a = a;
    return c;
}

void neon_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color);

/* Draws a CLOSED outline through 'count' points (the last joins the first),
 * shifted by 'offset'.
 *
 * 'const Vec2 *points' is a pointer to the first element of an array. In C
 * a function can't receive a whole array, only a pointer to its start, so
 * the function can't know the array's length. That's why 'count' must be
 * passed separately. */
void neon_poly(Renderer *r, const Vec2 *points, int count, Vec2 offset, float width, Color color);
