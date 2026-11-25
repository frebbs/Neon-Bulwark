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

enum { ITEM_RESUME, ITEM_SETTINGS, ITEM_QUIT, ITEM_COUNT };

static const Color HEADING = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color FRAME   = { 0.3f, 0.85f, 1.0f, 0.8f };

static void pause_enter(App *app)
{
    menu_init(&app->pause_menu, ITEM_COUNT, ITEM_RESUME);
    app_ui_sound(app, SFX_MENU_SELECT);
}

static void pause_update(App *app, float dt)
{
    Menu *m = &app->pause_menu;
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

    const float top = 270.0f, bottom = 700.0f, half_w = 420.0f;
    const Color panel = { 0.02f, 0.01f, 0.06f, 0.95f };
    renderer_rect(r, vec2(cx, (top + bottom) * 0.5f), half_w * 2.0f, bottom - top, panel);
    const Vec2 frame[4] = {
        { -half_w, top - 540.0f }, { half_w, top - 540.0f },
        { half_w, bottom - 540.0f }, { -half_w, bottom - 540.0f },
    };
    neon_poly(r, frame, 4, vec2(cx, 540.0f), 3.0f, FRAME);

    font_draw_text(r, "PAUSED", vec2(cx, 310.0f), 90.0f, FONT_ALIGN_CENTER, HEADING);
    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_RESUME]   = { .label = "RESUME" },
        [ITEM_SETTINGS] = { .label = "SETTINGS" },
        [ITEM_QUIT]     = { .label = "QUIT TO TITLE" },
    };
    menu_draw(&app->pause_menu, r, items, 470.0f, 0.0f, app->ui_time);
}

const StateDef STATE_DEF_PAUSE = {
    .name    = "pause",
    .overlay = true,
    .enter   = pause_enter,
    .update  = pause_update,
    .draw    = pause_draw,
};
