/* =============================================================================
 * states/title.c: the title screen (play, how to play, achievements,
 * settings, quit)
 *
 * Shown at start-up and after leaving a game. It plays the menu music and
 * shows the saved hi-score for the last chosen mode and difficulty.
 * M12 redesign: the title only has the five big choices; PLAY opens the
 * launch screen (states/launch.c), where mode, difficulty and ship are
 * picked. Before, all of that sat in one long boxed list.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>   /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum { ITEM_PLAY, ITEM_SCORES, ITEM_HELP, ITEM_ACHIEVEMENTS, ITEM_SETTINGS, ITEM_QUIT, ITEM_COUNT };

static const Color TITLE_COLOR = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color SUB_COLOR   = { 0.3f, 0.85f, 1.0f, 0.8f };
static const Color HINT_COLOR  = { 0.3f, 0.6f, 0.8f, 0.7f };

/* Attract mode (M10): seconds of no input on the title before the demo. */

/* When the title first appeared (seconds of UI time): the logo's glow-up
 * counts from here. 'static' at file level: one variable that lives for the
 * whole program but is only visible in this file. Negative = not yet. */
static float title_shown_at = -1.0f;

static void title_enter(App *app)
{
    /* Only the first time (start-up): coming back from a game the logo is
     * simply lit (the old flicker on every return was jarring). */
    if (title_shown_at < 0.0f) title_shown_at = app->ui_time;
    app->screens.title.idle = 0.0f;
    /* Keep the previous selection (a Menu starts zeroed = START). */
    menu_init(&app->screens.title.menu, ITEM_COUNT, SDL_min(app->screens.title.menu.selected, ITEM_COUNT - 1));
    app->screens.title.menu.row_height = tune.title_row_height;   /* M13: six rows (M12 had five at 78) */
    /* A new day since the last look: today's Daily table starts empty (M14
     * review: after midnight the menus still showed yesterday's best). */
    if (scores_set_today(&app->scores, app_today())) app_record_progress(app);
    app_play_music(app, MUSIC_MENU);
}

static void title_update(App *app, float dt)
{
    Menu *m = &app->screens.title.menu;

    /* Nobody touching anything? After a while, show the demo. Any input
     * (even a key bound to nothing) restarts the count. */
    bool key = input_take_key(&app->input) != SDL_SCANCODE_UNKNOWN;
    bool button = input_take_button(&app->input) != INPUT_PAD_NONE;
    if (input_any_activity(&app->input) || key || button) {
        app->screens.title.idle = 0.0f;
    } else {
        app->screens.title.idle += dt;
    }
    if (app->screens.title.idle >= tune.title_idle_seconds) {
        app_start_demo(app);
        state_reset(app, STATE_DEMO);
        return;
    }

    switch (menu_update(m, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_LEFT:
    case MENU_EVENT_RIGHT:
        break;   /* nothing on the title has a value to change */
    case MENU_EVENT_CONFIRM:
        switch (m->selected) {
        case ITEM_PLAY:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_LAUNCH);   /* pick mode, difficulty, ship */
            return;
        case ITEM_SETTINGS:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_SETTINGS);
            return;
        case ITEM_SCORES: {
            /* M13: open on the table for the last mode and difficulty played. */
            ScoresScreen *s = &app->screens.scores;
            s->mode       = (GameMode)app->save.settings.mode;
            s->difficulty = (Difficulty)app->save.settings.difficulty;
            s->after_game = false;
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_HISCORES);
            return;
        default:
            break;
        }
        case ITEM_HELP:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_HELP);
            break;
        case ITEM_ACHIEVEMENTS:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_ACHIEVEMENTS);
            return;
        case ITEM_QUIT:
            app_quit(app);
            return;
        }
        break;
    case MENU_EVENT_BACK:
        /* Back jumps to QUIT; back again (or confirm) quits. */
        if (m->selected == ITEM_QUIT) {
            app_quit(app);
        } else {
            m->selected = ITEM_QUIT;
            app_ui_sound(app, SFX_MENU_MOVE);
        }
        break;
    case MENU_EVENT_NONE:
        break;
    }
}

static void title_draw(App *app, float alpha)
{
    (void)alpha;   /* nothing on the title screen is interpolated */
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;

    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);

    /* M12: at start-up the logo glows up smoothly over 1.3 s (no flicker),
     * then glows with a slow pulse, and every 8 s a soft light sweeps
     * across it. */
    float on = app->ui_time - title_shown_at;
    float pulse = tune.title_pulse_base + tune.title_pulse_amp * SDL_sinf(app->ui_time * tune.title_pulse_speed);
    float lit = pulse;
    if (on < tune.title_glow_in_time) {
        float k = on / tune.title_glow_in_time;
        k = k * k * (3.0f - 2.0f * k);   /* "smoothstep": eases in and out, no sudden change */
        lit = pulse * k;
    }
    font_draw_text(r, "NEON BULWARK", vec2(cx, tune.title_logo_y), tune.title_logo_size, FONT_ALIGN_CENTER,
                   color_scale(TITLE_COLOR, lit));
    float w = font_text_width("NEON BULWARK", tune.title_logo_size) * 0.5f;
    neon_line(r, vec2(cx - w, tune.title_logo_line_y), vec2(cx + w, tune.title_logo_line_y), tune.title_logo_line_width, color_scale(TITLE_COLOR, lit / tune.title_logo_line_dim));
    const Texture *dot = art_dot(&app->art);
    float sweep = SDL_fmodf(app->ui_time, tune.title_sweep_period);
    if (dot != NULL && on > tune.title_glow_in_time && sweep < 1.0f) {
        float x = cx - w - tune.title_sweep_margin + (2.0f * w + 2.0f * tune.title_sweep_margin) * sweep;
        renderer_sprite(r, dot, vec2(x, tune.title_sweep_y), tune.title_sweep_width, tune.title_sweep_height, tune.title_sweep_angle, (Color){ 1.0f, 0.9f, 1.0f, 0.22f * SDL_sinf(sweep * SDL_PI_F) });
    }

    font_draw_text(r, "HOLD THE LINE", vec2(cx, tune.title_subtitle_y), tune.title_subtitle_size, FONT_ALIGN_CENTER, SUB_COLOR);

    char ach_text[24];
    snprintf(ach_text, sizeof ach_text, "%d/%d", achievements_unlocked_count(&app->achievements),
             app->achievements.count);

    /* M12: five plain centred rows, no box: the backdrop shows through. */
    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_PLAY]         = { .label = "PLAY" },
        [ITEM_SCORES]       = { .label = "HIGH SCORES" },
        [ITEM_HELP]         = { .label = "HOW TO PLAY" },
        [ITEM_ACHIEVEMENTS] = { .label = "ACHIEVEMENTS", .value = ach_text },
        [ITEM_SETTINGS]     = { .label = "SETTINGS" },
        [ITEM_QUIT]         = { .label = "QUIT" },
    };
    menu_draw(&app->screens.title.menu, r, items, tune.title_menu_y, tune.title_menu_width, app->ui_time);

    /* The best score for the last mode and difficulty played, and whose. */
    const Difficulty d = (Difficulty)app->save.settings.difficulty;
    const GameMode mode = (GameMode)app->save.settings.mode;
    const ScoreTable *t = scores_table(&app->scores, mode, d);
    char hi_text[80];
    snprintf(hi_text, sizeof hi_text, "HI SCORE %s %s  %s %07d", game_mode_name(mode), difficulty_profile(d)->name,
             t->count > 0 ? t->entries[0].initials : "...", t->count > 0 ? t->entries[0].score : 0);
    font_draw_text(r, hi_text, vec2(cx, tune.title_hiscore_y), tune.title_hiscore_size, FONT_ALIGN_CENTER, SUB_COLOR);

    font_draw_text(r, "ARROWS: CHOOSE   SPACE / ENTER: OK   ESC: BACK", vec2(cx, tune.title_hint_y), tune.title_hint_size,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

/* The state's definition: its name, and pointers to its three functions.
 * Writing a function's name without () gives its address. */
const StateDef STATE_DEF_TITLE = {
    .name    = "title",
    .overlay = false,
    .enter   = title_enter,
    .update  = title_update,
    .draw    = title_draw,
};
