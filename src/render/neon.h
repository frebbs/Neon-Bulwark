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

/* Colour aid (M10 accessibility): with it on, every danger warning (enemy
 * shots, bombs, ground marks, beam warnings) uses this one bright yellow.
 * Yellow on dark blue stays clear for every common kind of colour
 * blindness, and it's far from the player's cyan in BRIGHTNESS too. The
 * shapes change as well (dashes, arrowheads, stripes), so nothing relies
 * on colour alone. */
#define NEON_AID_DANGER ((Color){ 1.0f, 0.9f, 0.15f, 1.0f })

/* A neon line broken into 'dash'-long pieces with 'gap' between them. */
void neon_dashed_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color, float dash, float gap);

/* A warning line ("something will hit here"): solid normally, dashed when
 * the renderer's colour aid is on, so it reads differently from shots. */
void neon_warning_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color);

/* Draws a CLOSED outline through 'count' points (the last joins the first),
 * shifted by 'offset'.
 *
 * 'const Vec2 *points' is a pointer to the first element of an array. In C
 * a function can't receive a whole array, only a pointer to its start, so
 * the function can't know the array's length. That's why 'count' must be
 * passed separately. */
void neon_poly(Renderer *r, const Vec2 *points, int count, Vec2 offset, float width, Color color);

/* M12: a UI panel: a dark glass rectangle ('fill_alpha' opaque) centred on
 * 'center', 'size' wide and tall, with a thin neon frame in 'color' and
 * brighter L-shaped accents on the corners. Used behind menus. */
void neon_panel(Renderer *r, Vec2 center, Vec2 size, Color color, float fill_alpha);
