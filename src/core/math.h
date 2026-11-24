/* =============================================================================
 * core/math.h: small maths helpers (2D vectors, interpolation, clamping)
 *
 * These are "static inline" functions defined in the header itself:
 *   - 'inline' suggests the compiler paste the body where it's called
 *     instead of making a real function call (these are tiny, so that's faster).
 *   - 'static' gives each .c file that includes this header its own private
 *     copy, so the linker never sees duplicate definitions.
 * This is the usual way to put small helper functions in a C header.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL_stdinc.h>   /* SDL_sqrtf, SDL_fabsf */

/* A 2D vector or point. Structs this small (8 bytes) are cheap to pass and
 * return BY VALUE, which keeps maths code readable: c = vec2_add(a, b). */
typedef struct Vec2 {
    float x;
    float y;
} Vec2;

static inline Vec2 vec2(float x, float y)
{
    /* A "compound literal": builds a temporary Vec2 in place. */
    return (Vec2){ x, y };
}

static inline Vec2 vec2_add(Vec2 a, Vec2 b)
{
    return (Vec2){ a.x + b.x, a.y + b.y };
}

static inline Vec2 vec2_sub(Vec2 a, Vec2 b)
{
    return (Vec2){ a.x - b.x, a.y - b.y };
}

static inline Vec2 vec2_scale(Vec2 v, float s)
{
    return (Vec2){ v.x * s, v.y * s };
}

static inline float vec2_length(Vec2 v)
{
    return SDL_sqrtf(v.x * v.x + v.y * v.y);
}

/* Linear interpolation: t = 0 gives a, t = 1 gives b, t = 0.5 is halfway.
 * We use this to draw objects smoothly BETWEEN two gameplay ticks. */
static inline float lerpf(float a, float b, float t)
{
    return a + (b - a) * t;
}

static inline Vec2 vec2_lerp(Vec2 a, Vec2 b, float t)
{
    return (Vec2){ lerpf(a.x, b.x, t), lerpf(a.y, b.y, t) };
}

static inline float clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* Axis-aligned bounding box (AABB) overlap test. Each box is given by its
 * CENTRE and full SIZE. Two boxes overlap when the distance between their
 * centres is less than half their combined size, on BOTH axes. */
static inline bool aabb_overlap(Vec2 a_center, Vec2 a_size, Vec2 b_center, Vec2 b_size)
{
    return SDL_fabsf(a_center.x - b_center.x) * 2.0f < a_size.x + b_size.x
        && SDL_fabsf(a_center.y - b_center.y) * 2.0f < a_size.y + b_size.y;
}
