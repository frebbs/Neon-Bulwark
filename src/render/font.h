/* =============================================================================
 * render/font.h: a neon VECTOR font drawn from straight line strokes
 *
 * Each character is a handful of line segments on a small 4x6 grid, like old
 * vector arcade displays. It needs no font files or libraries and stays sharp
 * at any size.
 * ============================================================================= */
#pragma once

#include "render/renderer.h"

typedef enum FontAlign {
    FONT_ALIGN_LEFT,
    FONT_ALIGN_CENTER,
    FONT_ALIGN_RIGHT,
} FontAlign;

/* Draws 'text' with its TOP edge at pos.y. 'size' is the letter height in game
 * units. pos.x is the left edge, centre or right edge, depending on 'align'.
 * Lower-case letters are drawn as capitals. Unknown characters become spaces. */
void font_draw_text(Renderer *r, const char *text, Vec2 pos, float size,
                    FontAlign align, Color color);

/* Width in game units that 'text' would take up at 'size'. */
float font_text_width(const char *text, float size);
