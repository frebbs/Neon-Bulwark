/* =============================================================================
 * states/pause.c: the pause menu (an overlay on top of play)

 * While it's on top of the stack, play doesn't update, so the game is
 * frozen underneath and continues unchanged when this state is popped.
 * ============================================================================= */

#include "states/state.h"

#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum { ITEM_RESUME, ITEM_SETTINGS, ITEM_QUIT, ITEM_COUNT };

static const Color HEADING = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color FRAME   = { 0.3f, 0.85f, 1.0f, 0.8f };

static void pause_enter(App *app)
{
    menu_init(&app->screens.pause.menu, ITEM_COUNT, ITEM_RESUME);
    app_ui_sound(app, SFX_MENU_SELECT);
}

static void pause_update(App *app, float dt)
{
    Menu *m = &app->screens.pause.menu;
    switch (menu_update(m, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_BACK:
        app_ui_sound(app, SFX_MENU_SELECT);
        state_pop(app);   /* resume */
        return;
    case MENU_EVENT_CONFIRM:
        app_ui_sound(app, SFX_MENU_SELECT);
        if (m->selected == ITEM_RESUME) {
            state_pop(app);
        } else if (m->selected == ITEM_SETTINGS) {
            state_push(app, STATE_SETTINGS);
        } else {
            app_record_progress(app);   /* a quit game's score still counts */
            state_reset(app, STATE_TITLE);
        }
        return;
    case MENU_EVENT_LEFT:
    case MENU_EVENT_RIGHT:
    case MENU_EVENT_NONE:
        break;
    }
}

static void pause_draw(App *app, float alpha)
{
    (void)alpha;
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;

    /* Darken the frozen game a little, then put the menu on a dark panel
     * with a neon frame, so it reads clearly over the bright formation. */
    const Color dim = { 0.0f, 0.0f, 0.0f, 0.5f };
    renderer_rect(r, vec2(cx, (float)GAME_HEIGHT * 0.5f), (float)GAME_WIDTH, (float)GAME_HEIGHT, dim);

    const float top = tune.pause_panel_top, bottom = tune.pause_panel_bottom, half_w = tune.pause_panel_half_width;
    neon_panel(r, vec2(cx, (top + bottom) * 0.5f), vec2(half_w * 2.0f, bottom - top), FRAME, tune.pause_panel_fill_alpha);   /* M12: the shared panel */

    font_draw_text(r, "PAUSED", vec2(cx, tune.pause_heading_y), tune.pause_heading_size, FONT_ALIGN_CENTER, HEADING);
    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_RESUME]   = { .label = "RESUME" },
        [ITEM_SETTINGS] = { .label = "SETTINGS" },
        [ITEM_QUIT]     = { .label = "QUIT TO TITLE" },
    };
    menu_draw(&app->screens.pause.menu, r, items, tune.pause_menu_y, 0.0f, app->ui_time);
}

const StateDef STATE_DEF_PAUSE = {
    .name    = "pause",
    .overlay = true,
    .enter   = pause_enter,
    .update  = pause_update,
    .draw    = pause_draw,
};
