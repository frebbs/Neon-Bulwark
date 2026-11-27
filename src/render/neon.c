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
    for (int k = 0; (float)k * (dash + gap) < len; k++) {
        float s = (float)k * (dash + gap);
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

void neon_panel(Renderer *r, Vec2 center, Vec2 size, Color color, float fill_alpha)
{
    const float hw = size.x * 0.5f, hh = size.y * 0.5f;
    renderer_rect(r, center, size.x, size.y, (Color){ 0.02f, 0.01f, 0.06f, fill_alpha });
    const Vec2 frame[4] = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
    neon_poly(r, frame, 4, center, 1.5f, color_with_alpha(color, color.a * 0.45f));
    /* Corner accents: two short strokes from each corner, brighter. */
    const float len = SDL_min(hw, hh) * 0.18f;
    for (int k = 0; k < 4; k++) {
        float sx = (k == 0 || k == 3) ? -1.0f : 1.0f, sy = (k < 2) ? -1.0f : 1.0f;
        Vec2  c  = vec2(center.x + sx * hw, center.y + sy * hh);
        neon_line(r, c, vec2(c.x - sx * len, c.y), 3.0f, color);
        neon_line(r, c, vec2(c.x, c.y - sy * len), 3.0f, color);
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
