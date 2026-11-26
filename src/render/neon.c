/* =============================================================================
 * render/neon.c: neon line helpers
 * ============================================================================= */

#include "render/neon.h"

void neon_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color)
{
    renderer_line(r, a, b, width, color_scale(color, NEON_INTENSITY));   /* bloom does the glow */
}

void neon_dashed_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color, float dash, float gap)
{
    float len = vec2_length(vec2_sub(b, a));
    if (len <= 0.0f) return;
    Vec2 dir = vec2_scale(vec2_sub(b, a), 1.0f / len);   /* unit vector from a to b */
    /* Walk along the line: a dash, then a gap, until the end. */
    for (float s = 0.0f; s < len; s += dash + gap) {
        float e = SDL_min(s + dash, len);
        neon_line(r, vec2_add(a, vec2_scale(dir, s)), vec2_add(a, vec2_scale(dir, e)), width, color);
    }
}

void neon_warning_line(Renderer *r, Vec2 a, Vec2 b, float width, Color color)
{
    if (r->style.colour_aid) {
        neon_dashed_line(r, a, b, width + 1.0f, color, 18.0f, 12.0f);
    } else {
        neon_line(r, a, b, width, color);
    }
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
