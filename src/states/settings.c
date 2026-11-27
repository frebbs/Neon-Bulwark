/* =============================================================================
 * states/settings.c: the settings screen (from the title or the pause menu)

 * Every change is applied straight away (app_apply_settings), so the
 * player sees and hears it; the file is written when leaving the screen.
 * ============================================================================= */

#include "states/state.h"

#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum {
    ITEM_GRAPHICS, ITEM_BACKGROUND, ITEM_BLOOM, ITEM_CRT,
    ITEM_MASTER_VOLUME, ITEM_MUSIC_VOLUME, ITEM_FULLSCREEN, ITEM_RENDER, ITEM_ACCESS, ITEM_CONTROLS, ITEM_BACK, ITEM_COUNT
};

static const Color HEADING    = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color HINT_COLOR = { 0.3f, 0.6f, 0.8f, 0.7f };

static void settings_enter(App *app)
{
    menu_init(&app->screens.settings.menu, ITEM_COUNT, 0);
    app->screens.settings.menu.row_height = tune.settings_row_height;   /* 11 rows: a little tighter than the standard 74 */
}

/* Adds 'delta' to a stepped value and keeps it in 0..max. */
static void step(int *value, int delta, int max)
{
    *value = SDL_clamp(*value + delta, 0, max);
}

/* Changes the selected setting. 'delta' is -1 (left), +1 (right), or 0
 * (confirm: toggle a switch / go up one step, wrapping to 0 at the top). */
static void change(App *app, int item, int delta)
{
    Settings *s = &app->save.settings;
    switch (item) {
    case ITEM_GRAPHICS:   s->sprites    = !s->sprites;    break;
    case ITEM_BACKGROUND: s->background = !s->background; break;
    case ITEM_BLOOM:      s->bloom      = !s->bloom;      break;
    case ITEM_CRT:        s->crt        = !s->crt;        break;
    case ITEM_FULLSCREEN: s->fullscreen = !s->fullscreen; break;
    case ITEM_RENDER:     s->render_native = !s->render_native; break;
    case ITEM_MASTER_VOLUME:
        if (delta == 0) s->master_volume = (s->master_volume + 1) % (SAVE_VOLUME_STEPS + 1);
        else            step(&s->master_volume, delta, SAVE_VOLUME_STEPS);
        break;
    case ITEM_MUSIC_VOLUME:
        if (delta == 0) s->music_volume = (s->music_volume + 1) % (SAVE_VOLUME_STEPS + 1);
        else            step(&s->music_volume, delta, SAVE_VOLUME_STEPS);
        break;
    default:
        return;
    }
    app_apply_settings(app);
    app_ui_sound(app, SFX_MENU_MOVE);   /* after the volume change, so it's heard at the new level */
}

static void leave(App *app)
{
    app_ui_sound(app, SFX_MENU_SELECT);
    app_save(app);
    state_pop(app);
}

static void settings_update(App *app, float dt)
{
    Menu *m = &app->screens.settings.menu;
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
        if (m->selected == ITEM_ACCESS) {
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_ACCESS);
            return;
        }
        if (m->selected == ITEM_CONTROLS) {
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_CONTROLS);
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

static void settings_draw(App *app, float alpha)
{
    (void)alpha;
    Renderer *r = &app->renderer;
    const Settings *s = &app->save.settings;
    const float cx = (float)GAME_WIDTH * 0.5f;

    /* A full screen of its own (not an overlay): the bright neon of the
     * title or game would shine through any dimming. */
    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);

    font_draw_text(r, "SETTINGS", vec2(cx, tune.settings_heading_y), tune.settings_heading_size, FONT_ALIGN_CENTER, HEADING);
    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_GRAPHICS]      = { "GRAPHICS",      s->sprites ? "SPRITES" : "VECTOR", 0, 0 },
        [ITEM_BACKGROUND]    = { "BACKGROUND",    on_off(s->background), 0, 0 },
        [ITEM_BLOOM]         = { "GLOW",          on_off(s->bloom), 0, 0 },
        [ITEM_CRT]           = { "CRT EFFECT",    on_off(s->crt), 0, 0 },
        [ITEM_MASTER_VOLUME] = { "VOLUME",        NULL, s->master_volume, SAVE_VOLUME_STEPS },
        [ITEM_MUSIC_VOLUME]  = { "MUSIC",         NULL, s->music_volume, SAVE_VOLUME_STEPS },
        [ITEM_FULLSCREEN]    = { "FULLSCREEN",    on_off(s->fullscreen), 0, 0 },
        [ITEM_RENDER]        = { "RENDER",        s->render_native ? "NATIVE" : "1080P", 0, 0 },
        [ITEM_ACCESS]        = { "ACCESSIBILITY", NULL, 0, 0 },
        [ITEM_CONTROLS]      = { "CONTROLS",      NULL, 0, 0 },
        [ITEM_BACK]          = { "BACK",          NULL, 0, 0 },
    };
    /* 11 rows of 64 units (M11 added RENDER): from 250 the last row ends
     * near 924, clear of the hint line at 1010. */
    menu_draw(&app->screens.settings.menu, r, items, tune.settings_menu_y, tune.settings_menu_width, app->ui_time);

    font_draw_text(r, "LEFT / RIGHT: CHANGE   ESC: BACK", vec2(cx, tune.settings_hint_y), tune.settings_hint_size,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_SETTINGS = {
    .name    = "settings",
    .overlay = false,
    .enter   = settings_enter,
    .update  = settings_update,
    .draw    = settings_draw,
};
