/* =============================================================================
 * render/neon.h: "neon tube" drawing helpers built on the renderer
 *
 * A neon line is drawn twice: a wide, faint line (the glow) and a thin,
 * bright line (the tube). It's a cheap glow until real bloom arrives in M3
 * (see TECH_DEBT.md TD-004).
 * ============================================================================= */
#pragma once

#include "render/renderer.h"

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
