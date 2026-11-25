/* =============================================================================
 * states/controls.c: the controls screen: rebind the keyboard (M10)
 *
 * One row per rebindable action (move, fire, use special, slots, pause),
 * each with two key slots. Up/down choose the action, left/right the slot,
 * Enter starts listening: the next key pressed is bound there (and taken
 * away from any other action that had it). While listening, Esc cancels and
 * Backspace empties the slot. RESET DEFAULTS puts every key back.
 *
 * The menu keys themselves (arrows, Enter, Esc, Backspace) can't be bound,
 * so the menus always work, whatever the player does here. Gamepad buttons
 * aren't rebindable (no pad to test with yet: TD-002).
 *
 * Changes go straight into app->input (so they work at once) and are copied
 * into the settings and saved when leaving the screen.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>    /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"

/* The rows: the rebindable actions in screen order, then two buttons. */
static const Action ROWS[] = {
    ACTION_MOVE_LEFT, ACTION_MOVE_RIGHT, ACTION_FIRE, ACTION_USE,
    ACTION_SLOT_PREV, ACTION_SLOT_NEXT, ACTION_MENU,
};
enum {
    ACTION_ROWS = sizeof ROWS / sizeof ROWS[0],
    ITEM_RESET  = ACTION_ROWS,
    ITEM_BACK,
    ITEM_COUNT
};

static const Color HEADING    = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color HINT_COLOR = { 0.3f, 0.6f, 0.8f, 0.7f };
static const Color LISTEN     = { 1.0f, 0.55f, 0.1f, 1.0f };

static void controls_enter(App *app)
{
    menu_init(&app->controls_menu, ITEM_COUNT, 0);
    app->controls_slot      = 0;
    app->controls_listening = false;
}

/* Copies the bindings into the settings and writes the save file. */
static void leave(App *app)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            app->save.settings.keys[a][b] = (int)app->input.keys[a][b];
        }
    }
    app_save(app);
    app_ui_sound(app, SFX_MENU_SELECT);
    state_pop(app);
}

/* Listening for a key: the next fresh key press decides. */
static void update_listening(App *app)
{
    SDL_Scancode key = input_take_key(&app->input);
    if (key == SDL_SCANCODE_UNKNOWN) return;
    Action action = ROWS[app->controls_menu.selected];
    if (key == SDL_SCANCODE_ESCAPE) {                       /* cancel */
        app->controls_listening = false;
        app_ui_sound(app, SFX_MENU_MOVE);
    } else if (key == SDL_SCANCODE_BACKSPACE) {             /* empty this slot */
        input_bind_key(&app->input, action, app->controls_slot, SDL_SCANCODE_UNKNOWN);
        app->controls_listening = false;
        app_ui_sound(app, SFX_MENU_SELECT);
    } else if (input_bind_key(&app->input, action, app->controls_slot, key)) {
        app->controls_listening = false;
        app_ui_sound(app, SFX_MENU_SELECT);
    } else {
        app_ui_sound(app, SFX_DENIED);                      /* Enter, F9...: can't be bound */
    }
}

static void controls_update(App *app, float dt)
{
    if (app->controls_listening) {
        update_listening(app);
        return;   /* no menu navigation while listening: arrows could be the new key */
    }
    Menu *m = &app->controls_menu;
    switch (menu_update(m, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_LEFT:
    case MENU_EVENT_RIGHT:
        if (m->selected < ACTION_ROWS) {
            app->controls_slot = 1 - app->controls_slot;   /* two slots: left/right toggles */
            app_ui_sound(app, SFX_MENU_MOVE);
        }
        break;
    case MENU_EVENT_CONFIRM:
        if (m->selected < ACTION_ROWS) {
            app->controls_listening = true;
            input_take_key(&app->input);   /* forget the Enter that started this */
            app_ui_sound(app, SFX_MENU_SELECT);
        } else if (m->selected == ITEM_RESET) {
            input_reset_keys(&app->input);
            app_ui_sound(app, SFX_MENU_SELECT);
        } else {
            leave(app);
        }
        break;
    case MENU_EVENT_BACK:
        leave(app);
        break;
    case MENU_EVENT_NONE:
        break;
    }
}

/* "SPACE" or "-" for an empty slot. SDL knows each key's name. */
static const char *key_name(SDL_Scancode key)
{
    if (key == SDL_SCANCODE_UNKNOWN) return "-";
    const char *name = SDL_GetScancodeName(key);
    return (name != NULL && name[0] != '\0') ? name : "?";
}

static void controls_draw(App *app, float alpha)
{
    (void)alpha;
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;
    world_draw_backdrop(r, &app->art, app->ui_ticks);
    font_draw_text(r, "CONTROLS", vec2(cx, 130.0f), 70.0f, FONT_ALIGN_CENTER, HEADING);

    /* Each action row: its label, and both keys as the value, the selected
     * slot of the selected row in < >, or "PRESS A KEY" while listening. */
    static char values[ACTION_ROWS][80];   /* static: the views point at these strings; 2 x 32 + separator */
    MenuItemView items[ITEM_COUNT];
    for (int i = 0; i < ACTION_ROWS; i++) {
        const char *k[2] = { key_name(app->input.keys[ROWS[i]][0]), key_name(app->input.keys[ROWS[i]][1]) };
        char slot[2][32];
        for (int b = 0; b < 2; b++) {
            bool here = (i == app->controls_menu.selected && b == app->controls_slot);
            if (here && app->controls_listening) snprintf(slot[b], sizeof slot[b], "< PRESS A KEY >");
            else if (here)                       snprintf(slot[b], sizeof slot[b], "< %s >", k[b]);
            else                                 snprintf(slot[b], sizeof slot[b], "%s", k[b]);
        }
        snprintf(values[i], sizeof values[i], "%s   /   %s", slot[0], slot[1]);
        items[i] = (MenuItemView){ .label = input_action_label(ROWS[i]), .value = values[i] };
    }
    items[ITEM_RESET] = (MenuItemView){ .label = "RESET DEFAULTS" };
    items[ITEM_BACK]  = (MenuItemView){ .label = "BACK" };
    menu_draw(&app->controls_menu, r, items, 250.0f, 1100.0f, app->ui_time);

    const char *hint = app->controls_listening
        ? "PRESS THE NEW KEY   ESC: CANCEL   BACKSPACE: EMPTY"
        : "UP / DOWN: ACTION   LEFT / RIGHT: KEY SLOT   ENTER: CHANGE   ESC: BACK";
    font_draw_text(r, hint, vec2(cx, 1010.0f), 22.0f, FONT_ALIGN_CENTER, app->controls_listening ? LISTEN : HINT_COLOR);
    font_draw_text(r, "MENU KEYS (ARROWS ENTER ESC) ALWAYS WORK   GAMEPAD BUTTONS ARE FIXED", vec2(cx, 960.0f), 18.0f,
                   FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_CONTROLS = {
    .name    = "controls",
    .overlay = false,
    .enter   = controls_enter,
    .update  = controls_update,
    .draw    = controls_draw,
};
