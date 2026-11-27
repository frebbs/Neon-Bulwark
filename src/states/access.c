/* =============================================================================
 * states/access.c: the accessibility screen (Settings > ACCESSIBILITY, M10)
 *
 * Five options that make the game easier to see or to play:
 *   REDUCE FLASHING  softer hit flashes and explosion glows, no fast blinking
 *   COLOUR AID       enemy shots, bombs and danger marks told apart by SHAPE
 *   GAME SPEED       100 / 85 / 70 %: the whole game runs slower (no hi-score)
 *   AUTO-FIRE        FIRE is held for you while playing
 *   HUD SIZE         a bigger in-game HUD
 *   SCREEN SHAKE     how hard the screen shakes (moved here from Settings)
 *
 * Like the settings screen, every change is applied at once
 * (app_apply_settings) and the file is written when leaving. A line under
 * the menu explains the selected option, since the names alone are short.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>   /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum { ITEM_FLASHING, ITEM_COLOUR, ITEM_SPEED, ITEM_AUTOFIRE, ITEM_HUD, ITEM_SHAKE, ITEM_BACK, ITEM_COUNT };

static const Color HEADING    = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color HINT_COLOR = { 0.3f, 0.6f, 0.8f, 0.7f };
static const Color INFO_COLOR = { 0.35f, 0.75f, 0.9f, 1.0f };

/* What each option does, shown under the menu for the selected row. */
static const char *const INFO[ITEM_COUNT] = {
    [ITEM_FLASHING] = "SOFTER HIT FLASHES AND EXPLOSIONS - NO FAST BLINKING",
    [ITEM_COLOUR]   = "ENEMY SHOTS AND DANGER MARKS STAND OUT BY SHAPE - NOT ONLY BY COLOUR",
    [ITEM_SPEED]    = "THE WHOLE GAME RUNS SLOWER - SLOWED RUNS DO NOT SET A HI SCORE",
    [ITEM_AUTOFIRE] = "FIRE IS HELD FOR YOU WHILE PLAYING",
    [ITEM_HUD]      = "BIGGER SCORE - LIVES AND POWER-UP TEXT IN GAME",
    [ITEM_SHAKE]    = "HOW HARD THE SCREEN SHAKES ON HITS AND EXPLOSIONS",
    [ITEM_BACK]     = "",
};

static void access_enter(App *app)
{
    menu_init(&app->screens.access.menu, ITEM_COUNT, 0);
}

/* Changes the selected option. 'delta' is -1 (left), +1 (right) or 0
 * (confirm: toggle a switch, or the next speed, wrapping round). */
static void change(App *app, int item, int delta)
{
    Settings *s = &app->save.settings;
    switch (item) {
    case ITEM_FLASHING: s->reduce_flashing = !s->reduce_flashing; break;
    case ITEM_COLOUR:   s->colour_aid      = !s->colour_aid;      break;
    case ITEM_AUTOFIRE: s->autofire        = !s->autofire;        break;
    case ITEM_HUD:      s->hud_large       = !s->hud_large;       break;
    case ITEM_SPEED:
        /* Right = faster, left = slower. The steps go 100, 85,
         * 70 %, so a step UP is a lower speed: hence '- delta'. Confirm wraps round. */
        if (delta == 0) s->game_speed = (s->game_speed + 1) % SAVE_SPEED_STEPS;
        else            s->game_speed = SDL_clamp(s->game_speed - delta, 0, SAVE_SPEED_STEPS - 1);
        break;
    case ITEM_SHAKE:
        if (delta == 0) s->shake = (s->shake + 1) % (SAVE_SHAKE_STEPS + 1);
        else            s->shake = SDL_clamp(s->shake + delta, 0, SAVE_SHAKE_STEPS);
        break;
    default:
        return;
    }
    app_apply_settings(app);
    app_ui_sound(app, SFX_MENU_MOVE);
}

static void leave(App *app)
{
    app_ui_sound(app, SFX_MENU_SELECT);
    app_save(app);
    state_pop(app);
}

static void access_update(App *app, float dt)
{
    Menu *m = &app->screens.access.menu;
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
        if (m->selected == ITEM_BACK) {
            leave(app);
            return;
        }
        change(app, m->selected, 0);
        break;
    case MENU_EVENT_BACK:
        leave(app);
        return;
    case MENU_EVENT_NONE:
        break;
    }
}

static const char *on_off(bool on)
{
    return on ? "ON" : "OFF";
}

static void access_draw(App *app, float alpha)
{
    (void)alpha;
    Renderer *r = &app->renderer;
    const Settings *s = &app->save.settings;
    const float cx = (float)GAME_WIDTH * 0.5f;

    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);
    font_draw_text(r, "ACCESSIBILITY", vec2(cx, tune.access_heading_y), tune.access_heading_size, FONT_ALIGN_CENTER, HEADING);

    char speed[16];
    snprintf(speed, sizeof speed, "< %d%% >", save_speed_percent(s->game_speed));
    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_FLASHING] = { "REDUCE FLASHING", on_off(s->reduce_flashing), 0, 0 },
        [ITEM_COLOUR]   = { "COLOUR AID",      on_off(s->colour_aid), 0, 0 },
        [ITEM_SPEED]    = { "GAME SPEED",      speed, 0, 0 },
        [ITEM_AUTOFIRE] = { "AUTO-FIRE",       on_off(s->autofire), 0, 0 },
        [ITEM_HUD]      = { "HUD SIZE",        s->hud_large ? "LARGE" : "NORMAL", 0, 0 },
        [ITEM_SHAKE]    = { "SCREEN SHAKE",    NULL, s->shake, SAVE_SHAKE_STEPS },
        [ITEM_BACK]     = { "BACK",            NULL, 0, 0 },
    };
    menu_draw(&app->screens.access.menu, r, items, tune.access_menu_y, tune.access_menu_width, app->ui_time);

    font_draw_text(r, INFO[app->screens.access.menu.selected], vec2(cx, tune.access_info_y), tune.access_info_size, FONT_ALIGN_CENTER, INFO_COLOR);
    font_draw_text(r, "LEFT / RIGHT: CHANGE   ESC: BACK", vec2(cx, tune.access_hint_y), tune.access_hint_size,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_ACCESS = {
    .name    = "accessibility",
    .overlay = false,
    .enter   = access_enter,
    .update  = access_update,
    .draw    = access_draw,
};
