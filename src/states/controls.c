/* =============================================================================
 * states/controls.c: the controls screen: rebind the keyboard (M10)
 *
 * A DEVICE row (keyboard / gamepad), then one row per rebindable action
 * (move, fire, use special, slots, pause), each with two slots. Up/down choose the action, left/right the slot,
 * Enter starts listening: the next key pressed is bound there (and taken
 * away from any other action that had it). While listening, Esc cancels and
 * Backspace empties the slot. RESET DEFAULTS puts every key back. On the
 * gamepad page it listens for a pad button instead (the triggers count): B
 * cancels and BACK empties the slot.
 *
 * The menu keys themselves (Enter, Esc, Backspace) can't be bound at all,
 * and the menu's arrows, W, S and the d-pad only to MOVE LEFT / RIGHT, so
 * the menus always work, whatever the player does here; neither can the
 * pad's B, Start or Guide.
 *
 * Changes go straight into app->input (so they work at once) and are copied
 * into the settings and saved when leaving the screen.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>    /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

/* The rows: the rebindable actions in screen order, then two buttons. */
static const Action ROWS[] = {
    ACTION_MOVE_LEFT, ACTION_MOVE_RIGHT, ACTION_FIRE, ACTION_USE,
    ACTION_SLOT_PREV, ACTION_SLOT_NEXT, ACTION_MENU,
};
/* Row 0 picks the device (keyboard or gamepad); the action rows follow. */
enum {
    ACTION_ROWS = sizeof ROWS / sizeof ROWS[0],
    ITEM_DEVICE = 0,
    FIRST_ACTION = 1,
    ITEM_RESET  = FIRST_ACTION + ACTION_ROWS,
    ITEM_BACK,
    ITEM_COUNT
};

/* The action on menu row 'item' (only for FIRST_ACTION .. ITEM_RESET-1). */
static Action row_action(int item)
{
    return ROWS[item - FIRST_ACTION];
}

static bool is_action_row(int item)
{
    return item >= FIRST_ACTION && item < ITEM_RESET;
}

static const Color HEADING    = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color HINT_COLOR = { 0.3f, 0.6f, 0.8f, 0.7f };
static const Color LISTEN     = { 1.0f, 0.55f, 0.1f, 1.0f };

static void controls_enter(App *app)
{
    menu_init(&app->screens.controls.menu, ITEM_COUNT, FIRST_ACTION);
    app->screens.controls.slot      = 0;
    app->screens.controls.listening = false;
    app->screens.controls.pad       = false;
}

/* Copies the bindings into the settings. Done after every change (M14
 * review: a window closed while on this screen used to save the old
 * bindings), and app_save writes them when leaving the screen. */
static void store_bindings(App *app)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            app->save.settings.keys[a][b] = (int)app->input.keys[a][b];
            app->save.settings.pads[a][b] = app->input.pads[a][b];
        }
    }
}

static void leave(App *app)
{
    store_bindings(app);
    app_save(app);
}

/* Listening on the gamepad page: the next fresh pad press decides (the
 * keyboard's Esc / Backspace work too). */
static void update_listening_pad(App *app)
{
    Action action = row_action(app->screens.controls.menu.selected);
    SDL_Scancode key = input_take_key(&app->input);
    int button = input_take_button(&app->input);
    if (key == SDL_SCANCODE_ESCAPE || button == SDL_GAMEPAD_BUTTON_EAST) {          /* cancel */
        app->screens.controls.listening = false;
        app_ui_sound(app, SFX_MENU_MOVE);
    } else if (key == SDL_SCANCODE_BACKSPACE || button == SDL_GAMEPAD_BUTTON_BACK) { /* empty */
        input_bind_button(&app->input, action, app->screens.controls.slot, INPUT_PAD_NONE);
        store_bindings(app);
        app->screens.controls.listening = false;
        app_ui_sound(app, SFX_MENU_SELECT);
    } else if (button == INPUT_PAD_NONE) {
        return;                                                                    /* nothing yet */
    } else if (input_bind_button(&app->input, action, app->screens.controls.slot, button)) {
        store_bindings(app);
        app->screens.controls.listening = false;
        app_ui_sound(app, SFX_MENU_SELECT);
    } else {
        app_ui_sound(app, SFX_DENIED);                                             /* Start, Guide */
    }
}

/* Listening for a key: the next fresh key press decides. */
static void update_listening(App *app)
{
    if (app->screens.controls.pad) {
        update_listening_pad(app);
        return;
    }
    SDL_Scancode key = input_take_key(&app->input);
    if (key == SDL_SCANCODE_UNKNOWN) return;
    Action action = row_action(app->screens.controls.menu.selected);
    if (key == SDL_SCANCODE_ESCAPE) {                       /* cancel */
        app->screens.controls.listening = false;
        app_ui_sound(app, SFX_MENU_MOVE);
    } else if (key == SDL_SCANCODE_BACKSPACE) {             /* empty this slot */
        input_bind_key(&app->input, action, app->screens.controls.slot, SDL_SCANCODE_UNKNOWN);
        store_bindings(app);
        app->screens.controls.listening = false;
        app_ui_sound(app, SFX_MENU_SELECT);
    } else if (input_bind_key(&app->input, action, app->screens.controls.slot, key)) {
        store_bindings(app);
        app->screens.controls.listening = false;
        app_ui_sound(app, SFX_MENU_SELECT);
    } else {
        app_ui_sound(app, SFX_DENIED);                      /* Enter, F9...: can't be bound */
    }
}

static void controls_update(App *app, float dt)
{
    if (app->screens.controls.listening) {
        update_listening(app);
        return;   /* no menu navigation while listening: arrows could be the new key */
    }
    Menu *m = &app->screens.controls.menu;
    switch (menu_update(m, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_LEFT:
    case MENU_EVENT_RIGHT:
        if (m->selected == ITEM_DEVICE) {
            app->screens.controls.pad = !app->screens.controls.pad;          /* keyboard <-> gamepad */
            app_ui_sound(app, SFX_MENU_MOVE);
        } else if (is_action_row(m->selected)) {
            app->screens.controls.slot = 1 - app->screens.controls.slot;   /* two slots: left/right toggles */
            app_ui_sound(app, SFX_MENU_MOVE);
        }
        break;
    case MENU_EVENT_CONFIRM:
        if (m->selected == ITEM_DEVICE) {
            app->screens.controls.pad = !app->screens.controls.pad;
            app_ui_sound(app, SFX_MENU_MOVE);
        } else if (is_action_row(m->selected)) {
            app->screens.controls.listening = true;
            input_take_key(&app->input);      /* forget the Enter / A that started this */
            input_take_button(&app->input);
            app_ui_sound(app, SFX_MENU_SELECT);
        } else if (m->selected == ITEM_RESET) {
            if (app->screens.controls.pad) input_reset_buttons(&app->input);   /* only this page's device */
            else                   input_reset_keys(&app->input);
            store_bindings(app);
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
    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);
    font_draw_text(r, "CONTROLS", vec2(cx, tune.controls_heading_y), tune.controls_heading_size, FONT_ALIGN_CENTER, HEADING);

    /* Each action row: its label, and both keys as the value, the selected
     * slot of the selected row in < >, or "PRESS A KEY" while listening. */
    static char values[ACTION_ROWS][80];   /* static: the views point at these strings; 2 x 32 + separator */
    MenuItemView items[ITEM_COUNT];
    for (int i = 0; i < ACTION_ROWS; i++) {
        Action act = ROWS[i];
        const char *k[2];
        for (int b = 0; b < 2; b++) {
            k[b] = app->screens.controls.pad ? input_button_name(app->input.pads[act][b]) : key_name(app->input.keys[act][b]);
        }
        char slot[2][32];
        for (int b = 0; b < 2; b++) {
            bool here = (FIRST_ACTION + i == app->screens.controls.menu.selected && b == app->screens.controls.slot);
            if (here && app->screens.controls.listening) snprintf(slot[b], sizeof slot[b], app->screens.controls.pad ? "< PRESS A BUTTON >" : "< PRESS A KEY >");
            else if (here)                       snprintf(slot[b], sizeof slot[b], "< %s >", k[b]);
            else                                 snprintf(slot[b], sizeof slot[b], "%s", k[b]);
        }
        snprintf(values[i], sizeof values[i], "%s   /   %s", slot[0], slot[1]);
        items[FIRST_ACTION + i] = (MenuItemView){ .label = input_action_label(act), .value = values[i] };
    }
    items[ITEM_DEVICE] = (MenuItemView){ .label = "DEVICE", .value = app->screens.controls.pad ? "< GAMEPAD >" : "< KEYBOARD >" };
    items[ITEM_RESET] = (MenuItemView){ .label = "RESET DEFAULTS" };
    items[ITEM_BACK]  = (MenuItemView){ .label = "BACK" };
    menu_draw(&app->screens.controls.menu, r, items, tune.controls_menu_y, tune.controls_menu_width, app->ui_time);

    const char *hint;
    if (app->screens.controls.listening && app->screens.controls.pad) hint = "PRESS THE NEW BUTTON   B: CANCEL   BACK: EMPTY";
    else if (app->screens.controls.listening)                 hint = "PRESS THE NEW KEY   ESC: CANCEL   BACKSPACE: EMPTY";
    else                                              hint = "UP / DOWN: ACTION   LEFT / RIGHT: SLOT   ENTER: CHANGE   ESC: BACK";
    font_draw_text(r, hint, vec2(cx, tune.controls_hint_y), tune.controls_hint_size, FONT_ALIGN_CENTER, app->screens.controls.listening ? LISTEN : HINT_COLOR);
    font_draw_text(r, app->screens.controls.pad ? "B START AND GUIDE ALWAYS WORK THE MENUS   THE STICK ALWAYS MOVES"
                                        : "MENU KEYS ARROWS ENTER ESC ALWAYS WORK",
                   vec2(cx, tune.controls_note_y), tune.controls_note_size, FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_CONTROLS = {
    .name    = "controls",
    .overlay = false,
    .enter   = controls_enter,
    .update  = controls_update,
    .draw    = controls_draw,
};
