/* =============================================================================
 * game/hud.c: draws the HUD with the vector font
 * ============================================================================= */

#include "game/hud.h"

#include <stdio.h>    /* snprintf */
#include "core/config.h"
#include "game/world.h"
#include "render/font.h"
#include "render/neon.h"

static const Color LABEL  = { 0.3f, 0.85f, 1.0f, 0.75f };
/* Kept below 1.0: neon_line doubles it, and near-white text bloomed too much. */
static const Color VALUE  = { 0.35f, 0.75f, 0.9f, 1.0f };
static const Color BANNER = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color CHEAT  = { 1.0f, 0.55f, 0.1f, 0.9f };   /* orange: stands out from the cyan HUD */

static const Color BOSS_RED = { 1.0f, 0.2f, 0.25f, 1.0f };

/* "CORE WARDEN" and a bar whose filled part is the core's health left. The
 * fill takes the core's colour for the phase: cyan, yellow, then red. */
static void draw_boss_bar(const Boss *b, Renderer *r)
{
    /* Text is drawn downwards from its y, so the label goes BELOW the bar. */
    const float cx = (float)GAME_WIDTH * 0.5f, y = 140.0f, width = 720.0f, height = 12.0f;
    static const Color FILL[4] = {
        { 0.0f, 0.0f, 0.0f, 0.0f },
        { 0.2f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 0.9f, 0.2f, 1.0f },
        { 1.0f, 0.2f, 0.25f, 1.0f },
    };
    font_draw_text(r, "CORE WARDEN", vec2(cx, y + 14.0f), 18.0f, FONT_ALIGN_CENTER, BOSS_RED);
    float health = (float)b->hp / (float)SDL_max(b->max_hp, 1);
    Color frame = { 0.8f, 0.4f, 1.0f, 0.8f };
    const Vec2 box[4] = {
        { -width * 0.5f - 4.0f, -height * 0.5f - 4.0f }, { width * 0.5f + 4.0f, -height * 0.5f - 4.0f },
        {  width * 0.5f + 4.0f,  height * 0.5f + 4.0f }, { -width * 0.5f - 4.0f, height * 0.5f + 4.0f },
    };
    neon_poly(r, box, 4, vec2(cx, y), 2.0f, frame);
    if (health > 0.0f) {
        float fill_w = width * health;
        /* Left-aligned: the bar empties from the right. */
        renderer_rect(r, vec2(cx - width * 0.5f + fill_w * 0.5f, y), fill_w, height,
                      FILL[SDL_clamp(b->phase, 1, 3)]);
    }
}

void hud_draw(const struct World *w, Renderer *r, const Art *art)
{
    /* Text buffer on the stack. snprintf formats numbers into it and never
     * writes past 'sizeof text' bytes. */
    char text[64];
    const float center_x = (float)GAME_WIDTH * 0.5f;

    /* Score (left). "%07d" pads with zeros to 7 digits: 0001230. */
    font_draw_text(r, "SCORE", vec2(40.0f, 24.0f), 20.0f, FONT_ALIGN_LEFT, LABEL);
    snprintf(text, sizeof text, "%07d", w->score);
    font_draw_text(r, text, vec2(40.0f, 54.0f), 34.0f, FONT_ALIGN_LEFT, VALUE);

    /* Hi-score (centre). */
    font_draw_text(r, "HI SCORE", vec2(center_x, 24.0f), 20.0f, FONT_ALIGN_CENTER, LABEL);
    snprintf(text, sizeof text, "%07d", w->hi_score);
    font_draw_text(r, text, vec2(center_x, 54.0f), 34.0f, FONT_ALIGN_CENTER, VALUE);

    /* Wave and lives (right). */
    snprintf(text, sizeof text, "WAVE %d", w->wave);
    font_draw_text(r, text, vec2((float)GAME_WIDTH - 40.0f, 24.0f), 20.0f, FONT_ALIGN_RIGHT, LABEL);
    for (int i = 0; i < w->lives; i++) {
        player_draw_icon(r, art, vec2((float)GAME_WIDTH - 60.0f - (float)i * 56.0f, 76.0f), 0.42f);
    }

    /* Dev cheats: say so, so a cheated run is never mistaken for a real one. */
    if (w->cheated) {
        const char *label = w->cheat_infinite_lives ? "DEV: INFINITE LIVES" : "DEV: CHEATED";
        font_draw_text(r, label, vec2(center_x, 100.0f), 18.0f, FONT_ALIGN_CENTER, CHEAT);
    }

    /* The boss's health bar, across the top under the scores. */
    if (boss_active(&w->boss)) {
        draw_boss_bar(&w->boss, r);
    }

    /* Centre-screen banners, depending on the phase. */
    if (w->phase == PHASE_WAVE_INTRO && boss_active(&w->boss)) {
        /* A boss wave: a blinking warning instead of the wave number. */
        float t = w->phase_time;
        if ((t - (float)(int)t) < 0.7f) {
            font_draw_text(r, "WARNING", vec2(center_x, 420.0f), 90.0f, FONT_ALIGN_CENTER, BOSS_RED);
        }
        snprintf(text, sizeof text, "WAVE %d   CORE WARDEN APPROACHING", w->wave);
        font_draw_text(r, text, vec2(center_x, 540.0f), 32.0f, FONT_ALIGN_CENTER, VALUE);
    } else if (w->phase == PHASE_WAVE_INTRO) {
        snprintf(text, sizeof text, "WAVE %d", w->wave);
        font_draw_text(r, text, vec2(center_x, 420.0f), 90.0f, FONT_ALIGN_CENTER, BANNER);
        font_draw_text(r, "GET READY", vec2(center_x, 540.0f), 32.0f, FONT_ALIGN_CENTER, VALUE);
    } else if (w->phase == PHASE_GAME_OVER) {
        font_draw_text(r, "GAME OVER", vec2(center_x, 400.0f), 110.0f, FONT_ALIGN_CENTER, BANNER);
        snprintf(text, sizeof text, "FINAL SCORE %d", w->score);
        font_draw_text(r, text, vec2(center_x, 550.0f), 34.0f, FONT_ALIGN_CENTER, VALUE);
        /* Blink the prompt: visible for the first half of each second. */
        float t = w->phase_time;
        if (t > 1.2f && (t - (float)(int)t) < 0.6f) {
            font_draw_text(r, "FIRE: PLAY AGAIN   ESC: TITLE", vec2(center_x, 640.0f), 28.0f,
                           FONT_ALIGN_CENTER, LABEL);
        }
    }
}
