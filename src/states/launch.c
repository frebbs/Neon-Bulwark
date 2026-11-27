/* =============================================================================
 * states/launch.c: the launch screen (M12): choose how to play, then START
 *
 * Opened by PLAY on the title. Three choices, each changed with left/right:
 *   MODE        Classic, Endless or Daily (M13)
 *   DIFFICULTY  Easy .. Insane
 *   SHIP        any ship; locked ones can be looked at but not flown
 * and START at the bottom. The chosen ship is shown on the right with its
 * numbers (or how to unlock it), and the hi-score for the chosen mode and
 * difficulty underneath. Esc goes back to the title.
 *
 * The choices live in app->save.settings (mode, difficulty, ship), so they
 * are remembered between games and between runs of the game.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>   /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum { ITEM_MODE, ITEM_DIFFICULTY, ITEM_SHIP, ITEM_START, ITEM_COUNT };

/* How many modes are on offer: all three since M13 (Daily, with its own
 * "best of the day" table). */
enum { LAUNCH_MODES = MODE_COUNT };

static const Color HEAD_COLOR = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color SUB_COLOR  = { 0.3f, 0.85f, 1.0f, 0.8f };
static const Color HINT_COLOR = { 0.3f, 0.6f, 0.8f, 0.7f };

static void launch_enter(App *app)
{
    /* Open on START: most of the time the last choices are what you want. */
    menu_init(&app->screens.launch.menu, ITEM_COUNT, ITEM_START);
    app->screens.launch.menu.row_height = tune.launch_row_height;
    if (scores_set_today(&app->scores, app_today())) app_record_progress(app);   /* see title_enter */
}

/* Steps one of the settings by 'delta' (+1 or -1), wrapping round 'count'.
 * 'value' points at the setting inside app->save.settings, so one helper
 * serves all three (a pointer lets a function change the caller's variable). */
static void step(App *app, int *value, int count, int delta)
{
    *value = (*value + delta + count) % count;
    app_ui_sound(app, SFX_MENU_MOVE);
}

static void change(App *app, int item, int delta)
{
    Settings *s = &app->save.settings;
    if (item == ITEM_MODE)       step(app, &s->mode, LAUNCH_MODES, delta);
    if (item == ITEM_DIFFICULTY) step(app, &s->difficulty, DIFFICULTY_COUNT, delta);
    if (item == ITEM_SHIP)       step(app, &s->ship, SHIP_COUNT, delta);
}

static void launch_update(App *app, float dt)
{
    Menu *m = &app->screens.launch.menu;

#ifdef NEON_DEV_CHEATS
    /* F8 (Debug builds only, M11): every ship unlocked for this session,
     * for testing. Nothing is saved, and a game in an unearned ship is
     * marked cheated. */
    if (input_pressed(&app->input, ACTION_DEV_UNLOCK)) {
        app->dev_unlock_all = !app->dev_unlock_all;
        app_ui_sound(app, SFX_MENU_SELECT);
        SDL_Log("Dev cheat: all ships unlocked %s", app->dev_unlock_all ? "ON" : "OFF");
    }
#endif

    switch (menu_update(m, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_LEFT:
        change(app, m->selected, -1);
        break;
    case MENU_EVENT_RIGHT:
        change(app, m->selected, +1);
        break;
    case MENU_EVENT_CONFIRM:
        if (m->selected != ITEM_START) {
            change(app, m->selected, +1);   /* OK on a choice steps it on */
            break;
        }
        if (!app_ship_unlocked(app, (ShipType)app->save.settings.ship)) {
            app_ui_sound(app, SFX_DENIED);   /* that ship is still locked */
            m->selected = ITEM_SHIP;          /* show why */
            break;
        }
        app_ui_sound(app, SFX_MENU_SELECT);
        app_save(app);   /* remember the choices */
        app_start_game(app);
        state_reset(app, STATE_PLAY);
        return;
    case MENU_EVENT_BACK:
        app_ui_sound(app, SFX_MENU_MOVE);
        app_save(app);
        state_pop(app);   /* back to the title */
        return;
    case MENU_EVENT_NONE:
        break;
    }
}

/* The chosen ship on the right: its hull, a line about it and its numbers,
 * or (locked) how to unlock it. */
static void draw_ship_preview(App *app, ShipType ship, bool open)
{
    Renderer *r = &app->renderer;
    const ShipDef *def = ship_def(ship);
    const float x = tune.launch_ship_x, y = tune.launch_ship_y;   /* level with the middle of the choices */
    if (open) {
        player_draw_icon(r, &app->art, ship, vec2(x, y), tune.launch_ship_scale);   /* the sprite, or the vector hull */
    } else {
        ship_draw_hull(r, ship, vec2(x, y), tune.launch_ship_scale, tune.launch_locked_ship_alpha);
    }
    font_draw_text(r, def->name, vec2(x, y + tune.launch_ship_name_dy), tune.launch_ship_name_size, FONT_ALIGN_CENTER, open ? def->color : HINT_COLOR);
    if (!open) {
        font_draw_text(r, "LOCKED", vec2(x, y - tune.launch_locked_dy), tune.launch_locked_size, FONT_ALIGN_CENTER, HINT_COLOR);
        font_draw_text(r, def->unlock_text, vec2(x, y + tune.launch_ship_about_dy), tune.launch_ship_about_size, FONT_ALIGN_CENTER, SUB_COLOR);
        return;
    }
    font_draw_text(r, def->about, vec2(x, y + tune.launch_ship_about_dy), tune.launch_ship_about_size, FONT_ALIGN_CENTER, SUB_COLOR);
    char line[48];
    snprintf(line, sizeof line, "SPEED %d%%   GUN %d%%", (int)(def->speed * 100.0f + 0.5f),
             (int)(100.0f / def->cooldown + 0.5f));
    font_draw_text(r, line, vec2(x, y + tune.launch_ship_stats_dy), tune.launch_ship_stats_size, FONT_ALIGN_CENTER, HINT_COLOR);
}

static void launch_draw(App *app, float alpha)
{
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;
    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);

    font_draw_text(r, "LAUNCH", vec2(cx, tune.launch_heading_y), tune.launch_heading_size, FONT_ALIGN_CENTER, color_scale(HEAD_COLOR, tune.launch_heading_brightness));
    float w = font_text_width("LAUNCH", tune.launch_heading_size) * 0.5f;
    neon_line(r, vec2(cx - w, tune.launch_heading_line_y), vec2(cx + w, tune.launch_heading_line_y), tune.launch_heading_line_width, HEAD_COLOR);

    const Difficulty d = (Difficulty)app->save.settings.difficulty;
    const GameMode mode = (GameMode)app->save.settings.mode;
    const ShipType ship = (ShipType)app->save.settings.ship;
    char mode_text[32], diff_text[32], ship_text[40];
    snprintf(mode_text, sizeof mode_text, "< %s >", game_mode_name(mode));
    snprintf(diff_text, sizeof diff_text, "< %s >", difficulty_profile(d)->name);
    snprintf(ship_text, sizeof ship_text, "< %s >", ship_def(ship)->name);

    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_MODE]       = { .label = "MODE", .value = mode_text },
        [ITEM_DIFFICULTY] = { .label = "DIFFICULTY", .value = diff_text },
        [ITEM_SHIP]       = { .label = "SHIP", .value = ship_text },
        [ITEM_START]      = { .label = "START" },
    };
    /* The menu is drawn centred on the screen; moving it left of centre
     * (renderer offset) leaves the right third for the ship. */
    renderer_set_offset(r, vec2(tune.launch_menu_shift, 0.0f));
    menu_draw(&app->screens.launch.menu, r, items, tune.launch_menu_y, tune.launch_menu_width, app->ui_time);
    renderer_set_offset(r, vec2(0.0f, 0.0f));

    /* A thin divider between the choices and the ship. */
    neon_line(r, vec2(tune.launch_divider_x, tune.launch_divider_top), vec2(tune.launch_divider_x, tune.launch_divider_bottom), tune.launch_divider_width, color_with_alpha(SUB_COLOR, tune.launch_divider_alpha));
    draw_ship_preview(app, ship, app_ship_unlocked(app, ship));

    /* The best of this mode and difficulty (Daily: today's), and whose. */
    const ScoreTable *t = scores_table(&app->scores, mode, d);
    char hi_text[80];
    snprintf(hi_text, sizeof hi_text, "%s  %s %07d", mode == MODE_DAILY ? "BEST TODAY" : "HI SCORE",
             t->count > 0 ? t->entries[0].initials : "...", t->count > 0 ? t->entries[0].score : 0);
    font_draw_text(r, hi_text, vec2(cx, tune.launch_hiscore_y), tune.launch_hiscore_size, FONT_ALIGN_CENTER, SUB_COLOR);
    const char *about[MODE_COUNT] = {
        [MODE_CLASSIC] = "THE HAND-MADE WAVES, THE SAME EVERY GAME",
        [MODE_ENDLESS] = "NEW WAVES EVERY GAME, AS FAR AS YOU CAN GO",
        [MODE_DAILY]   = "ONE RUN A DAY: THE SAME WAVES FOR EVERYONE",
    };
    font_draw_text(r, about[mode], vec2(cx, tune.launch_mode_about_y), tune.launch_mode_about_size, FONT_ALIGN_CENTER, HINT_COLOR);

    font_draw_text(r, "UP / DOWN: CHOOSE   LEFT / RIGHT: CHANGE   ENTER: START   ESC: BACK", vec2(cx, tune.launch_hint_y), tune.launch_hint_size,
                   FONT_ALIGN_CENTER, HINT_COLOR);
    if (app->dev_unlock_all) {
        font_draw_text(r, "DEV: ALL SHIPS UNLOCKED", vec2(cx, tune.launch_dev_note_y), tune.launch_dev_note_size, FONT_ALIGN_CENTER, (Color){ 1.0f, 0.45f, 0.15f, 1.0f });
    }
}

const StateDef STATE_DEF_LAUNCH = {
    .name    = "launch",
    .overlay = false,
    .enter   = launch_enter,
    .update  = launch_update,
    .draw    = launch_draw,
};
