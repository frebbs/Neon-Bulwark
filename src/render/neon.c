/* =============================================================================
 * render/neon.c: neon line helpers
 * ============================================================================= */

#include "render/neon.h"

void neon_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color)
{
    renderer_line(r, a, b, width * 3.5f, color_with_alpha(color, color.a * 0.18f));  /* glow */
    renderer_line(r, a, b, width, color);                                           /* tube */
}

void neon_poly(Renderer *r, const Vec2 *points, int count, Vec2 offset, float width, Color color)
{
    for (int i = 0; i < count; i++) {
        /* (i + 1) % count wraps the last point back round to point 0. */
        Vec2 a = vec2_add(points[i], offset);
        Vec2 b = vec2_add(points[(i + 1) % count], offset);
        neon_line(r, a, b, width, color);
    }
}
