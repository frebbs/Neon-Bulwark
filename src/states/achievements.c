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
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum { VISIBLE_ROWS = 8 };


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
    font_draw_text(r, "STATS", vec2(cx, tune.achievements_heading_y), tune.achievements_heading_size, FONT_ALIGN_CENTER, HEADING);
    font_draw_text(r, "< ACHIEVEMENTS", vec2(cx, tune.achievements_sub_y), tune.achievements_sub_size, FONT_ALIGN_CENTER, SUB_COLOR);
    const int per_column = (STAT_COUNT + 1) / 2;
    char value[32];
    for (int i = 0; i < STAT_COUNT; i++) {
        int   col = i / per_column, row = i % per_column;
        float left = (col == 0) ? tune.achievements_stats_left_x : tune.achievements_stats_right_x, right = left + tune.achievements_stats_col_width;
        float y = tune.achievements_stats_top + (float)row * tune.achievements_stats_step;
        stats_value_text(&app->stats, (StatId)i, value, sizeof value);
        font_draw_text(r, stats_label((StatId)i), vec2(left, y), tune.achievements_stats_size, FONT_ALIGN_LEFT, DESC_ON);
        font_draw_text(r, value, vec2(right, y), tune.achievements_stats_size, FONT_ALIGN_RIGHT, NAME_ON);
    }
    font_draw_text(r, "LEFT / RIGHT: ACHIEVEMENTS   ESC: BACK", vec2(cx, tune.achievements_hint_y), tune.achievements_hint_size,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

/* A small neon triangle pointing up (dir = -1) or down (dir = +1), shown
 * when there are more rows above or below. */
static void draw_arrow(Renderer *r, float cx, float y, float dir)
{
    const Vec2 tri[3] = { { -tune.achievements_arrow_half_width, 0.0f }, { tune.achievements_arrow_half_width, 0.0f }, { 0.0f, tune.achievements_arrow_height * dir } };
    neon_poly(r, tri, 3, vec2(cx, y), tune.achievements_arrow_width, SUB_COLOR);
}

/* One row: name and description on the left, status on the right. */
static void draw_row(App *app, int i, float y, bool selected)
{
    Renderer *r = &app->renderer;
    const Achievements *a = &app->achievements;
    const AchievementDef *d = &a->defs[i];
    const float cx = (float)GAME_WIDTH * 0.5f;
    const float left = cx - tune.achievements_row_width * 0.5f, right = cx + tune.achievements_row_width * 0.5f;
    bool done = a->unlocked[i];

    if (selected) {
        const float hw = tune.achievements_row_width * 0.5f + tune.achievements_select_pad, hh = tune.achievements_row_height * 0.5f - tune.achievements_select_inset;
        const Vec2 box[4] = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
        float pulse = tune.achievements_select_pulse_base + tune.achievements_select_pulse_amp * SDL_sinf(app->ui_time * tune.achievements_select_pulse_speed);
        neon_poly(r, box, 4, vec2(cx, y + tune.achievements_row_height * 0.5f - tune.achievements_select_dy), tune.achievements_select_width,
                  color_scale(SELECT, pulse));
    }

    /* M12: its icon, left of the name: bright once unlocked, a faint
     * outline while locked. */
    const Texture *icon = (d->icon >= 0 && d->icon < ACH_ICON_COUNT) ? art_get(&app->art, (ArtId)(ART_ICON_KILL + d->icon)) : NULL;
    if (icon != NULL) {
        float k = done ? tune.achievements_icon_bright_on : tune.achievements_icon_bright_off;
        renderer_sprite(r, icon, vec2(left - tune.achievements_icon_dx, y + tune.achievements_row_height * 0.5f - tune.achievements_icon_dy), tune.achievements_icon_size, tune.achievements_icon_size, 0.0f, (Color){ k, k, k, 1.0f });
    }
    font_draw_text(r, d->name, vec2(left, y + tune.achievements_name_dy), tune.achievements_name_size, FONT_ALIGN_LEFT,
                   done ? NAME_ON : LOCKED);
    font_draw_text(r, d->desc, vec2(left, y + tune.achievements_desc_dy), tune.achievements_desc_size, FONT_ALIGN_LEFT,
                   done ? DESC_ON : LOCKED);

    if (done) {
        font_draw_text(r, "UNLOCKED", vec2(right, y + tune.achievements_status_dy), tune.achievements_status_size, FONT_ALIGN_RIGHT, DONE_COLOR);
    } else if (d->count > 1) {
        /* Progress bar with "57/100" above it. Per-game achievements show
         * no saved progress (it restarts every game). */
        int p = (d->scope == ACH_SCOPE_LIFETIME) ? a->progress[i] : 0;
        char text[32];
        snprintf(text, sizeof text, "%d/%d", p, d->count);
        font_draw_text(r, text, vec2(right, y + tune.achievements_progress_dy), tune.achievements_progress_size, FONT_ALIGN_RIGHT, DESC_ON);

        float frac = (float)p / (float)d->count;
        float bar_y = y + tune.achievements_bar_dy;
        renderer_rect(r, vec2(right - tune.achievements_bar_width * 0.5f, bar_y), tune.achievements_bar_width, tune.achievements_bar_height, BAR_OFF);
        if (frac > 0.0f) {
            float w = tune.achievements_bar_width * frac;
            renderer_rect(r, vec2(right - tune.achievements_bar_width + w * 0.5f, bar_y), w, tune.achievements_bar_height,
                          color_scale(BAR_ON, tune.achievements_bar_brightness));
        }
    } else {
        font_draw_text(r, "LOCKED", vec2(right, y + tune.achievements_status_dy), tune.achievements_status_size, FONT_ALIGN_RIGHT, LOCKED);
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

    font_draw_text(r, "ACHIEVEMENTS", vec2(cx, tune.achievements_heading_y), tune.achievements_heading_size, FONT_ALIGN_CENTER, HEADING);
    char text[48];
    snprintf(text, sizeof text, "%d / %d UNLOCKED   STATS >", achievements_unlocked_count(a), a->count);
    font_draw_text(r, text, vec2(cx, tune.achievements_sub_y), tune.achievements_sub_size, FONT_ALIGN_CENTER, SUB_COLOR);

    if (a->count == 0) {
        font_draw_text(r, "NO ACHIEVEMENTS LOADED", vec2(cx, tune.achievements_empty_y), tune.achievements_empty_size, FONT_ALIGN_CENTER, LOCKED);
    }

    int first = app->screens.achievements.scroll;
    int last  = SDL_min(first + VISIBLE_ROWS, a->count);   /* one past the last drawn */
    for (int i = first; i < last; i++) {
        float y = tune.achievements_list_top + (float)(i - first) * tune.achievements_row_height;
        draw_row(app, i, y, i == app->screens.achievements.menu.selected);
    }
    if (first > 0) {
        draw_arrow(r, cx, tune.achievements_list_top - tune.achievements_arrow_up_gap, -1.0f);
    }
    if (last < a->count) {
        draw_arrow(r, cx, tune.achievements_list_top + (float)VISIBLE_ROWS * tune.achievements_row_height + tune.achievements_arrow_down_gap, 1.0f);
    }

    font_draw_text(r, "UP / DOWN: SCROLL   LEFT / RIGHT: STATS   ESC: BACK", vec2(cx, tune.achievements_hint_y), tune.achievements_hint_size,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_ACHIEVEMENTS = {
    .name    = "achievements",
    .overlay = false,
    .enter   = achievements_enter,
    .update  = achievements_update,
    .draw    = achievements_draw,
};
