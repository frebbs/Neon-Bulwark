/* =============================================================================
 * render/font.c: stroke data and drawing for the vector font
 * ============================================================================= */

#include "render/font.h"

#include <ctype.h>    /* toupper */
#include <string.h>   /* strlen  */
#include "render/neon.h"

/* Glyph grid: x runs 0..4 (left to right), y runs 0..6 (top to bottom).
 *
 * Each glyph is a STRING of strokes. Every stroke is 4 digits, "x1 y1 x2 y2",
 * separated by spaces. For example "0006" is a line from (0,0) down to (0,6).
 * Storing strokes as text keeps the table compact and easy to edit by eye.
 *
 * GLYPHS is an array of 128 POINTERS, one per ASCII code. Each points to a
 * string literal stored in read-only memory. Designated initialisers like
 * ['A'] = "..." work because a character literal is just a small integer
 * ('A' is 65). Characters we don't list are NULL, meaning "draw nothing".
 *
 * 'const char *const' reads right to left: a CONST pointer to CONST chars.
 * Neither the table entries nor the strings they point to can be changed. */
static const char *const GLYPHS[128] = {
    ['<'] = "4103 0345",
    ['>'] = "0143 4305",
    ['/'] = "0640",
    ['%'] = "0640 0001 3536",   /* the slash, plus a short dash top-left and bottom-right */
    ['A'] = "0602 0220 2042 4246 0343",
    ['B'] = "0006 0030 3041 4142 4233 0333 3344 4445 4536 3606",
    ['C'] = "4000 0006 0646",
    ['D'] = "0006 0020 2042 4244 4426 2606",
    ['E'] = "4000 0006 0646 0333",
    ['F'] = "4000 0006 0333",
    ['G'] = "4000 0006 0646 4643 4323",
    ['H'] = "0006 4046 0343",
    ['I'] = "0040 2026 0646",
    ['J'] = "4046 4606 0604",
    ['K'] = "0006 0340 0346",
    ['L'] = "0006 0646",
    ['M'] = "0600 0023 2340 4046",
    ['N'] = "0600 0046 4640",
    ['O'] = "0040 4046 4606 0600",
    ['P'] = "0600 0040 4043 4303",
    ['Q'] = "0040 4046 4606 0600 2446",
    ['R'] = "0600 0040 4043 4303 2346",
    ['S'] = "4000 0003 0343 4346 4606",
    ['T'] = "0040 2026",
    ['U'] = "0006 0646 4640",
    ['V'] = "0026 2640",
    ['W'] = "0006 0623 2346 4640",
    ['X'] = "0046 4006",
    ['Y'] = "0023 4023 2326",
    ['Z'] = "0040 4006 0646",
    ['0'] = "0040 4046 4606 0600 0640",
    ['1'] = "1020 2026 0646",
    ['2'] = "0040 4043 4303 0306 0646",
    ['3'] = "0040 4046 4606 1343",
    ['4'] = "0003 0343 4046",
    ['5'] = "4000 0003 0343 4346 4606",
    ['6'] = "4000 0006 0646 4643 4303",
    ['7'] = "0040 4016",
    ['8'] = "0040 4046 4606 0600 0343",
    ['9'] = "0040 0003 0343 4046 4606",
    ['-'] = "1333",
    ['+'] = "1333 2224",   /* the minus, plus a short upright through its middle */
    ['.'] = "2526",
    [':'] = "2122 2425",
    ['!'] = "2024 2526",
};

#define GLYPH_WIDTH   4.0f
#define GLYPH_HEIGHT  6.0f
#define GLYPH_ADVANCE 6.0f   /* glyph width + 2 units of spacing */

/* Draws one glyph whose top-left grid corner is at (x, y). */
static void draw_glyph(Renderer *r, const char *strokes, float x, float y,
                       float unit, float thickness, Color color)
{
    /* 's' walks along the string one stroke at a time. 's[0]'..'s[3]' are
     * the stroke's 4 digit characters. A string always ends in '\0' (a zero
     * byte), so the loop stops when any of the next 4 chars is the end. */
    const char *s = strokes;
    while (s[0] && s[1] && s[2] && s[3]) {
        /* 'c' - '0' turns a digit CHARACTER into its numeric value ('3' -> 3),
         * because digit characters are consecutive in ASCII. */
        Vec2 a = vec2(x + (float)(s[0] - '0') * unit, y + (float)(s[1] - '0') * unit);
        Vec2 b = vec2(x + (float)(s[2] - '0') * unit, y + (float)(s[3] - '0') * unit);
        neon_line(r, a, b, thickness, color);

        s += 4;              /* pointer arithmetic: move 4 characters along */
        if (*s == ' ') {
            s++;             /* skip the separator */
        }
    }
}

float font_text_width(const char *text, float size)
{
    size_t n = strlen(text);
    if (n == 0) {
        return 0.0f;
    }
    float unit = size / GLYPH_HEIGHT;
    /* n advances, minus the trailing gap after the last character. */
    return ((float)n * GLYPH_ADVANCE - (GLYPH_ADVANCE - GLYPH_WIDTH)) * unit;
}

void font_draw_text(Renderer *r, const char *text, Vec2 pos, float size,
                    FontAlign align, Color color)
{
    float unit      = size / GLYPH_HEIGHT;
    float thickness = SDL_max(2.0f, unit * 0.55f);
    float x         = pos.x;

    if (align == FONT_ALIGN_CENTER) {
        x -= font_text_width(text, size) * 0.5f;
    } else if (align == FONT_ALIGN_RIGHT) {
        x -= font_text_width(text, size);
    }

    /* Walk the string with a pointer until the terminating '\0'.
     * '*p' reads the character 'p' currently points at. */
    for (const char *p = text; *p != '\0'; p++) {
        /* toupper() expects a value that fits in 'unsigned char' (or EOF).
         * A plain 'char' can be negative for non-ASCII bytes, so we cast
         * first. This is a classic C gotcha. */
        int ch = toupper((unsigned char)*p);
        const char *strokes = (ch >= 0 && ch < 128) ? GLYPHS[ch] : NULL;
        if (strokes != NULL) {
            draw_glyph(r, strokes, x, pos.y, unit, thickness, color);
        }
        x += GLYPH_ADVANCE * unit;
    }
}
