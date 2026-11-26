/* =============================================================================
 * ui/toast.c: queue, slide animation and drawing of the popup
 * ============================================================================= */

#include "ui/toast.h"

#include <SDL3/SDL.h>
#include "core/config.h"
#include "core/math.h"
#include "render/font.h"
#include "render/neon.h"

#define SLIDE_TIME  0.35f   /* seconds to slide in (and out) */
#define HOLD_TIME   3.2f    /* seconds fully visible */
#define TOTAL_TIME  (SLIDE_TIME + HOLD_TIME + SLIDE_TIME)

#define PANEL_W     760.0f
#define PANEL_H     124.0f
#define PANEL_TOP   18.0f   /* top edge when fully in */

static const Color PANEL_FILL = { 0.02f, 0.01f, 0.06f, 0.95f };
static const Color FRAME      = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color HEADER     = { 0.3f, 0.85f, 1.0f, 0.9f };
static const Color NAME       = { 1.0f, 0.3f, 0.85f, 1.0f };

void toast_init(Toast *t)
{
    SDL_memset(t, 0, sizeof *t);
}

bool toast_push(Toast *t, const char *name)
{
    if (t->count >= TOAST_QUEUE_MAX) {
        return false;
    }
    SDL_strlcpy(t->texts[t->count], name, TOAST_TEXT_LEN);
    t->count++;
    return true;
}

bool toast_update(Toast *t, float dt)
{
    if (t->count == 0) {
        return false;
    }
    bool started = (t->time == 0.0f);   /* first tick of the front toast */
    t->time += dt;
    if (t->time >= TOTAL_TIME) {
        /* Done: drop the front one and move the rest up. Each texts[i] is
         * an array of chars, so the whole block moves with one memmove. */
        t->count--;
        SDL_memmove(t->texts[0], t->texts[1], (size_t)t->count * sizeof t->texts[0]);
        t->time = 0.0f;   /* the next one starts on the next tick */
    }
    return started;
}

/* 0 = hidden above the screen, 1 = fully in. "Ease out" (1 - (1-x)^3) makes
 * it arrive fast and settle softly; leaving uses the same curve backwards. */
static float slide_amount(float time)
{
    float x;
    if (time < SLIDE_TIME) {
        x = time / SLIDE_TIME;
    } else if (time < SLIDE_TIME + HOLD_TIME) {
        x = 1.0f;
    } else {
        x = (TOTAL_TIME - time) / SLIDE_TIME;
    }
    x = clampf(x, 0.0f, 1.0f);
    float inv = 1.0f - x;
    return 1.0f - inv * inv * inv;
}

void toast_draw(const Toast *t, Renderer *r, float ui_time)
{
    if (t->count == 0) {
        return;
    }
    const float cx = (float)GAME_WIDTH * 0.5f;
    /* Slide from fully above the screen (top = -PANEL_H) to PANEL_TOP. */
    float top = lerpf(-PANEL_H - 10.0f, PANEL_TOP, slide_amount(t->time));
    Vec2 center = vec2(cx, top + PANEL_H * 0.5f);

    renderer_rect(r, center, PANEL_W, PANEL_H, PANEL_FILL);

    /* Neon frame: flashes bright when it arrives, then pulses gently. */
    float flash = SDL_max(0.0f, 1.0f - t->time / 0.6f);
    if (r->style.reduce_flashing) flash *= 0.25f;   /* accessibility: a gentle arrival */
    float pulse = 0.85f + 0.15f * SDL_sinf(ui_time * 5.0f);
    Color frame = color_scale(FRAME, pulse + flash * 0.8f);
    const float hw = PANEL_W * 0.5f, hh = PANEL_H * 0.5f;
    const Vec2 corners[4] = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
    neon_poly(r, corners, 4, center, 3.0f, frame);

    font_draw_text(r, "ACHIEVEMENT UNLOCKED", vec2(cx, top + 18.0f), 22.0f,
                   FONT_ALIGN_CENTER, HEADER);
    font_draw_text(r, t->texts[0], vec2(cx, top + 56.0f), 46.0f, FONT_ALIGN_CENTER, NAME);
}
