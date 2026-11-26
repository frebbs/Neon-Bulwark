/* =============================================================================
 * states/achievements.c: the list of achievements (from the title screen)

 * Shows every achievement with its description and either UNLOCKED, a
 * progress bar (for counts above 1) or LOCKED. The list is longer than the
 * screen, so it SCROLLS: only VISIBLE_ROWS rows are drawn, starting at
 * app->screens.achievements.scroll, and moving the selection past the edge moves
 * that window along.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>   /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"

enum { VISIBLE_ROWS = 8 };

#define LIST_TOP    250.0f
#define ROW_HEIGHT  92.0f
#define ROW_WIDTH   1300.0f
#define BAR_WIDTH   260.0f

static const Color HEADING     = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color SUB_COLOR   = { 0.3f, 0.85f, 1.0f, 0.8f };
static const Color HINT_COLOR  = { 0.3f, 0.6f, 0.8f, 0.7f };
static const Color NAME_ON     = { 1.0f, 0.3f, 0.85f, 1.0f };
static const Color DESC_ON     = { 0.35f, 0.75f, 0.9f, 1.0f };
/* Locked rows are kept dim: neon text is drawn doubled in brightness and
 * blooms, so even a grey-blue reads as "lit" if it's too bright. */
static const Color LOCKED      = { 0.16f, 0.2f, 0.28f, 1.0f };
static const Color DONE_COLOR  = { 0.3f, 1.0f, 0.6f, 1.0f };
static const Color BAR_OFF     = { 0.12f, 0.18f, 0.25f, 1.0f };
static const Color BAR_ON      = { 0.3f, 0.9f, 1.0f, 1.0f };
static const Color SELECT      = { 1.0f, 0.3f, 0.85f, 1.0f };

static void achievements_enter(App *app)
{
    menu_init(&app->screens.achievements.menu, app->achievements.count, 0);
    app->screens.achievements.scroll = 0;
    app->screens.achievements.show_stats = false;
}

/* Keeps the selected row inside the visible window. */
static void follow_selection(App *app)
{
    int sel = app->screens.achievements.menu.selected;
    if (sel < app->screens.achievements.scroll) {
        app->screens.achievements.scroll = sel;
    } else if (sel >= app->screens.achievements.scroll + VISIBLE_ROWS) {
        app->screens.achievements.scroll = sel - VISIBLE_ROWS + 1;
    }
}

static void achievements_update(App *app, float dt)
{
    switch (menu_update(&app->screens.achievements.menu, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        follow_selection(app);
        break;
    case MENU_EVENT_BACK:
    case MENU_EVENT_CONFIRM:
        app_ui_sound(app, SFX_MENU_SELECT);
        state_pop(app);
        return;
    case MENU_EVENT_LEFT:
    case MENU_EVENT_RIGHT:
        /* M10: left / right switch between ACHIEVEMENTS and STATS. */
        app->screens.achievements.show_stats = !app->screens.achievements.show_stats;
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_NONE:
        break;
    }
}

/* The STATS page (M10): every lifetime stat, in two columns. */
static void draw_stats(App *app)
{
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;
    font_draw_text(r, "STATS", vec2(cx, 70.0f), 70.0f, FONT_ALIGN_CENTER, HEADING);
    font_draw_text(r, "< ACHIEVEMENTS", vec2(cx, 168.0f), 28.0f, FONT_ALIGN_CENTER, SUB_COLOR);
    const int per_column = (STAT_COUNT + 1) / 2;
    char value[32];
    for (int i = 0; i < STAT_COUNT; i++) {
        int   col = i / per_column, row = i % per_column;
        float left = (col == 0) ? 170.0f : 1010.0f, right = left + 740.0f;
        float y = 250.0f + (float)row * 70.0f;
        stats_value_text(&app->stats, (StatId)i, value, sizeof value);
        font_draw_text(r, stats_label((StatId)i), vec2(left, y), 26.0f, FONT_ALIGN_LEFT, DESC_ON);
        font_draw_text(r, value, vec2(right, y), 26.0f, FONT_ALIGN_RIGHT, NAME_ON);
    }
    font_draw_text(r, "LEFT / RIGHT: ACHIEVEMENTS   ESC: BACK", vec2(cx, 1030.0f), 22.0f,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

/* A small neon triangle pointing up (dir = -1) or down (dir = +1), shown
 * when there are more rows above or below. */
static void draw_arrow(Renderer *r, float cx, float y, float dir)
{
    const Vec2 tri[3] = { { -18.0f, 0.0f }, { 18.0f, 0.0f }, { 0.0f, 16.0f * dir } };
    neon_poly(r, tri, 3, vec2(cx, y), 2.5f, SUB_COLOR);
}

/* One row: name and description on the left, status on the right. */
static void draw_row(App *app, int i, float y, bool selected)
{
    Renderer *r = &app->renderer;
    const Achievements *a = &app->achievements;
    const AchievementDef *d = &a->defs[i];
    const float cx = (float)GAME_WIDTH * 0.5f;
    const float left = cx - ROW_WIDTH * 0.5f, right = cx + ROW_WIDTH * 0.5f;
    bool done = a->unlocked[i];

    if (selected) {
        const float hw = ROW_WIDTH * 0.5f + 24.0f, hh = ROW_HEIGHT * 0.5f - 4.0f;
        const Vec2 box[4] = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
        float pulse = 0.8f + 0.2f * SDL_sinf(app->ui_time * 6.0f);
        neon_poly(r, box, 4, vec2(cx, y + ROW_HEIGHT * 0.5f - 6.0f), 2.0f,
                  color_scale(SELECT, pulse));
    }

    /* M12: its icon, left of the name: bright once unlocked, a faint
     * outline while locked. */
    const Texture *icon = (d->icon >= 0 && d->icon < ACH_ICON_COUNT) ? art_get(&app->art, (ArtId)(ART_ICON_KILL + d->icon)) : NULL;
    if (icon != NULL) {
        float k = done ? 1.4f : 0.3f;
        renderer_sprite(r, icon, vec2(left - 58.0f, y + ROW_HEIGHT * 0.5f - 8.0f), 64.0f, 64.0f, 0.0f, (Color){ k, k, k, 1.0f });
    }
    font_draw_text(r, d->name, vec2(left, y + 4.0f), 32.0f, FONT_ALIGN_LEFT,
                   done ? NAME_ON : LOCKED);
    font_draw_text(r, d->desc, vec2(left, y + 46.0f), 20.0f, FONT_ALIGN_LEFT,
                   done ? DESC_ON : LOCKED);

    if (done) {
        font_draw_text(r, "UNLOCKED", vec2(right, y + 20.0f), 28.0f, FONT_ALIGN_RIGHT, DONE_COLOR);
    } else if (d->count > 1) {
        /* Progress bar with "57/100" above it. Per-game achievements show
         * no saved progress (it restarts every game). */
        int p = (d->scope == ACH_SCOPE_LIFETIME) ? a->progress[i] : 0;
        char text[32];
        snprintf(text, sizeof text, "%d/%d", p, d->count);
        font_draw_text(r, text, vec2(right, y + 4.0f), 22.0f, FONT_ALIGN_RIGHT, DESC_ON);

        float frac = (float)p / (float)d->count;
        float bar_y = y + 50.0f;
        renderer_rect(r, vec2(right - BAR_WIDTH * 0.5f, bar_y), BAR_WIDTH, 14.0f, BAR_OFF);
        if (frac > 0.0f) {
            float w = BAR_WIDTH * frac;
            renderer_rect(r, vec2(right - BAR_WIDTH + w * 0.5f, bar_y), w, 14.0f,
                          color_scale(BAR_ON, 1.4f));
        }
    } else {
        font_draw_text(r, "LOCKED", vec2(right, y + 20.0f), 28.0f, FONT_ALIGN_RIGHT, LOCKED);
    }
}

static void achievements_draw(App *app, float alpha)
{
    (void)alpha;
    Renderer *r = &app->renderer;
    const Achievements *a = &app->achievements;
    const float cx = (float)GAME_WIDTH * 0.5f;

    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);
    if (app->screens.achievements.show_stats) {
        draw_stats(app);
        return;
    }

    font_draw_text(r, "ACHIEVEMENTS", vec2(cx, 70.0f), 70.0f, FONT_ALIGN_CENTER, HEADING);
    char text[48];
    snprintf(text, sizeof text, "%d / %d UNLOCKED   STATS >", achievements_unlocked_count(a), a->count);
    font_draw_text(r, text, vec2(cx, 168.0f), 28.0f, FONT_ALIGN_CENTER, SUB_COLOR);

    if (a->count == 0) {
        font_draw_text(r, "NO ACHIEVEMENTS LOADED", vec2(cx, 500.0f), 34.0f, FONT_ALIGN_CENTER, LOCKED);
    }

    int first = app->screens.achievements.scroll;
    int last  = SDL_min(first + VISIBLE_ROWS, a->count);   /* one past the last drawn */
    for (int i = first; i < last; i++) {
        float y = LIST_TOP + (float)(i - first) * ROW_HEIGHT;
        draw_row(app, i, y, i == app->screens.achievements.menu.selected);
    }
    if (first > 0) {
        draw_arrow(r, cx, LIST_TOP - 26.0f, -1.0f);
    }
    if (last < a->count) {
        draw_arrow(r, cx, LIST_TOP + (float)VISIBLE_ROWS * ROW_HEIGHT + 4.0f, 1.0f);
    }

    font_draw_text(r, "UP / DOWN: SCROLL   LEFT / RIGHT: STATS   ESC: BACK", vec2(cx, 1030.0f), 22.0f,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_ACHIEVEMENTS = {
    .name    = "achievements",
    .overlay = false,
    .enter   = achievements_enter,
    .update  = achievements_update,
    .draw    = achievements_draw,
};
