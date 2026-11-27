/* =============================================================================
 * input/input.c: keyboard and gamepad sampling, mapped to actions
 * ============================================================================= */

#include "input/input.h"

#include <string.h>   /* memset */
#include "core/math.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

enum { BINDINGS_PER_ACTION = INPUT_KEYS_PER_ACTION };

/* Binding tables: which keys or buttons trigger each action.
 *
 * These are 2D arrays: [ACTION_COUNT] rows, each holding BINDINGS_PER_ACTION
 * entries. The "[ACTION_FIRE] = {...}" syntax ("designated initialisers")
 * fills rows by name, so the table can't silently get out of order if the
 * enum changes. Entries we don't mention are zero. SDL_SCANCODE_UNKNOWN is 0,
 * which conveniently means "unused".
 *
 * 'static const' = private to this file AND read-only. The compiler can
 * store the table in read-only memory, and writing to it would be an error.
 *
 * Scancodes are PHYSICAL key positions, so WASD stays in the same place on
 * AZERTY or Dvorak keyboards. */
static const SDL_Scancode DEFAULT_KEYS[ACTION_COUNT][BINDINGS_PER_ACTION] = {
    [ACTION_MOVE_LEFT]  = { SDL_SCANCODE_LEFT,   SDL_SCANCODE_A },
    [ACTION_MOVE_RIGHT] = { SDL_SCANCODE_RIGHT,  SDL_SCANCODE_D },
    [ACTION_FIRE]       = { SDL_SCANCODE_SPACE,  SDL_SCANCODE_Z },
    [ACTION_MENU]       = { SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UNKNOWN },
    [ACTION_UP]         = { SDL_SCANCODE_UP,     SDL_SCANCODE_W },
    [ACTION_DOWN]       = { SDL_SCANCODE_DOWN,   SDL_SCANCODE_S },
    [ACTION_CONFIRM]    = { SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER },
    [ACTION_BACK]       = { SDL_SCANCODE_ESCAPE, SDL_SCANCODE_BACKSPACE },
    [ACTION_USE]        = { SDL_SCANCODE_LSHIFT, SDL_SCANCODE_X },
    [ACTION_SLOT_PREV]  = { SDL_SCANCODE_Q,      SDL_SCANCODE_UNKNOWN },
    [ACTION_SLOT_NEXT]  = { SDL_SCANCODE_E,      SDL_SCANCODE_UNKNOWN },
    [ACTION_MENU_LEFT]  = { SDL_SCANCODE_LEFT,   SDL_SCANCODE_UNKNOWN },
    [ACTION_MENU_RIGHT] = { SDL_SCANCODE_RIGHT,  SDL_SCANCODE_UNKNOWN },
#ifdef NEON_DEV_CHEATS
    /* Only in Debug builds: the preprocessor removes these lines from
     * Release builds before the compiler even sees them. */
    [ACTION_DEV_LIVES]  = { SDL_SCANCODE_F9,     SDL_SCANCODE_UNKNOWN },
    [ACTION_DEV_SKIP]   = { SDL_SCANCODE_F10,    SDL_SCANCODE_UNKNOWN },
    [ACTION_DEV_UNLOCK] = { SDL_SCANCODE_F8,     SDL_SCANCODE_UNKNOWN },
    [ACTION_DEV_TUNING] = { SDL_SCANCODE_F7,     SDL_SCANCODE_UNKNOWN },
#endif
};

/* Gamepad buttons, using SDL's position-based names: SOUTH is the bottom face
 * button (A on Xbox, Cross on PlayStation). INVALID (-1) means "unused", so
 * every entry is filled in explicitly. */
static const SDL_GamepadButton DEFAULT_PADS[ACTION_COUNT][BINDINGS_PER_ACTION] = {
    [ACTION_MOVE_LEFT]  = { SDL_GAMEPAD_BUTTON_DPAD_LEFT,  SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_MOVE_RIGHT] = { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_FIRE]       = { SDL_GAMEPAD_BUTTON_SOUTH,      SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER },
    [ACTION_MENU]       = { SDL_GAMEPAD_BUTTON_START,      SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_UP]         = { SDL_GAMEPAD_BUTTON_DPAD_UP,    SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_DOWN]       = { SDL_GAMEPAD_BUTTON_DPAD_DOWN,  SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_CONFIRM]    = { SDL_GAMEPAD_BUTTON_SOUTH,      SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_BACK]       = { SDL_GAMEPAD_BUTTON_EAST,       SDL_GAMEPAD_BUTTON_INVALID },
    /* Not B (east): B is BACK, which pauses the game. */
    [ACTION_USE]        = { SDL_GAMEPAD_BUTTON_WEST,       SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_SLOT_PREV]  = { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_SLOT_NEXT]  = { SDL_GAMEPAD_BUTTON_NORTH,      SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_MENU_LEFT]  = { SDL_GAMEPAD_BUTTON_DPAD_LEFT,  SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_MENU_RIGHT] = { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_INVALID },
    /* No pad buttons for the dev cheats. These MUST be listed: a missing entry
     * would be zero, and zero is SDL_GAMEPAD_BUTTON_SOUTH (the A button). */
    [ACTION_DEV_LIVES]  = { SDL_GAMEPAD_BUTTON_INVALID,    SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_DEV_SKIP]   = { SDL_GAMEPAD_BUTTON_INVALID,    SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_DEV_UNLOCK] = { SDL_GAMEPAD_BUTTON_INVALID,    SDL_GAMEPAD_BUTTON_INVALID },
    [ACTION_DEV_TUNING] = { SDL_GAMEPAD_BUTTON_INVALID,    SDL_GAMEPAD_BUTTON_INVALID },
};

/* Analog sticks rest slightly off-centre. Readings below this fraction of full
 * travel count as zero, so the ship doesn't drift. */

void input_init(Input *input)
{
    memset(input, 0, sizeof *input);
    input_reset_keys(input);
    input_reset_buttons(input);
    input->last_button = INPUT_PAD_NONE;
    /* We don't need to open gamepads here. SDL sends an
     * SDL_EVENT_GAMEPAD_ADDED event for every pad that's already plugged
     * in at start-up, and input_handle_event opens them. */
}

void input_shutdown(Input *input)
{
    for (int i = 0; i < INPUT_MAX_GAMEPADS; i++) {
        if (input->gamepads[i] != NULL) {
            SDL_CloseGamepad(input->gamepads[i]);
            input->gamepads[i] = NULL;
        }
    }
}

/* Marks every action bound to this key (or button) as latched. */
static void latch_pad(Input *input, int button);   /* below */
static void latch_key(Input *input, SDL_Scancode key)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
            if (input->keys[a][b] == key && key != SDL_SCANCODE_UNKNOWN) {
                input->latched[a] = true;
            }
        }
    }
}

static void latch_pad(Input *input, int button)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
            if (input->pads[a][b] == button && button != INPUT_PAD_NONE) {
                input->latched[a] = true;
            }
        }
    }
    input->last_button = button;   /* for the controls screen */
}

/* How far a trigger must be pulled to count as pressed (of 32767). */
#define TRIGGER_PRESS 16000

void input_handle_event(Input *input, const SDL_Event *event)
{
    /* Key auto-repeat sends extra KEY_DOWN events while a key is held; we
     * ignore those (event->key.repeat), so holding a key isn't a stream of presses. */
    if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat) {
        latch_key(input, event->key.scancode);
        input->last_key = event->key.scancode;   /* for the controls screen */
        return;
    }
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        latch_pad(input, (int)event->gbutton.button);
        return;
    }
    /* The triggers are axes: a pull past half way is a fresh "press". */
    if (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
        (event->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || event->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
        int  t    = (event->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) ? 1 : 0;
        bool down = event->gaxis.value > TRIGGER_PRESS;
        if (down && !input->trigger_down[t]) {
            latch_pad(input, t == 0 ? INPUT_PAD_LT : INPUT_PAD_RT);
        }
        input->trigger_down[t] = down;
        return;
    }

    /* 'event' is a pointer, so we reach its fields with '->'.
     * 'event->type' is shorthand for '(*event).type': follow the pointer,
     * then take the field. */
    if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        for (int i = 0; i < INPUT_MAX_GAMEPADS; i++) {
            if (input->gamepads[i] == NULL) {           /* first free slot */
                input->gamepads[i] = SDL_OpenGamepad(event->gdevice.which);
                if (input->gamepads[i] != NULL) {
                    SDL_Log("Gamepad connected: %s", SDL_GetGamepadName(input->gamepads[i]));
                }
                return;
            }
        }
        SDL_Log("Gamepad ignored: all %d slots in use", INPUT_MAX_GAMEPADS);
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (int i = 0; i < INPUT_MAX_GAMEPADS; i++) {
            SDL_Gamepad *pad = input->gamepads[i];
            if (pad != NULL && SDL_GetGamepadID(pad) == event->gdevice.which) {
                SDL_Log("Gamepad disconnected: %s", SDL_GetGamepadName(pad));
                SDL_CloseGamepad(pad);
                input->gamepads[i] = NULL;   /* the pointer is now invalid, so forget it */
                return;
            }
        }
    }
}

/* Reads a stick axis as -1..+1, with the deadzone removed and the remaining
 * range stretched back to 0..1, so movement still starts smoothly at the
 * edge of the deadzone. */
static float read_stick(SDL_Gamepad *pad, SDL_GamepadAxis axis)
{
    /* Axes are 16-bit signed integers: -32768..32767. The (float) cast
     * converts before dividing, giving a fractional result. */
    float v = (float)SDL_GetGamepadAxis(pad, axis) / 32767.0f;
    float magnitude = v < 0.0f ? -v : v;
    if (magnitude < tune.input_stick_deadzone) {
        return 0.0f;
    }
    float sign = v < 0.0f ? -1.0f : 1.0f;
    return sign * clampf((magnitude - tune.input_stick_deadzone) / (1.0f - tune.input_stick_deadzone), 0.0f, 1.0f);
}

void input_update(Input *input)
{
    /* SDL_GetKeyboardState returns a POINTER to SDL's own array of key
     * states, one bool per scancode. We don't own that memory: we only read
     * it, and we must not free it. 'const bool *' means we can't write to it. */
    const bool *keys = SDL_GetKeyboardState(NULL);

    for (int a = 0; a < ACTION_COUNT; a++) {
        input->was_down[a] = input->down[a];   /* remember last tick */

        bool down = false;
        for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
            SDL_Scancode key = input->keys[a][b];   /* the player's binding (M10) */
            if (key != SDL_SCANCODE_UNKNOWN && keys[key]) {   /* keys[key]: index the array */
                down = true;
            }
            int button = input->pads[a][b];   /* the player's binding (M10) */
            if (button == INPUT_PAD_NONE) {
                continue;
            }
            for (int p = 0; p < INPUT_MAX_GAMEPADS; p++) {
                SDL_Gamepad *pad = input->gamepads[p];
                if (pad == NULL) continue;
                if (button == INPUT_PAD_LT || button == INPUT_PAD_RT) {
                    SDL_GamepadAxis axis = (button == INPUT_PAD_LT) ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
                    if (SDL_GetGamepadAxis(pad, axis) > TRIGGER_PRESS) down = true;
                } else if (SDL_GetGamepadButton(pad, (SDL_GamepadButton)button)) {
                    down = true;
                }
            }
        }
        /* A latched tap counts as both "down" and "pressed" for this one tick,
         * even if the key has already been released. Then the latch is cleared. */
        input->down[a]    = down || input->latched[a];
        input->pressed[a] = input->latched[a] || (input->down[a] && !input->was_down[a]);
        input->latched[a] = false;
    }

    /* Horizontal movement: digital (keys or d-pad) gives exactly -1, 0 or +1.
     * The analog stick gives anything in between. Use whichever is pushed
     * furthest. */
    float move = 0.0f;
    if (input->down[ACTION_MOVE_LEFT])  move -= 1.0f;
    if (input->down[ACTION_MOVE_RIGHT]) move += 1.0f;
    for (int p = 0; p < INPUT_MAX_GAMEPADS; p++) {
        if (input->gamepads[p] == NULL) continue;
        float stick = read_stick(input->gamepads[p], SDL_GAMEPAD_AXIS_LEFTX);
        if (SDL_fabsf(stick) > SDL_fabsf(move)) {
            move = stick;
        }
    }
    input->move_x = clampf(move, -1.0f, 1.0f);

    /* The same for up/down, used by menus (the ship only moves sideways). */
    float move_v = 0.0f;
    if (input->down[ACTION_UP])   move_v -= 1.0f;
    if (input->down[ACTION_DOWN]) move_v += 1.0f;
    for (int p = 0; p < INPUT_MAX_GAMEPADS; p++) {
        if (input->gamepads[p] == NULL) continue;
        float stick = read_stick(input->gamepads[p], SDL_GAMEPAD_AXIS_LEFTY);
        if (SDL_fabsf(stick) > SDL_fabsf(move_v)) {
            move_v = stick;
        }
    }
    input->move_y = clampf(move_v, -1.0f, 1.0f);

    /* Menu left/right: the FIXED menu keys (arrows, d-pad), or the stick. */
    float menu = 0.0f;
    if (input->down[ACTION_MENU_LEFT])  menu -= 1.0f;
    if (input->down[ACTION_MENU_RIGHT]) menu += 1.0f;
    for (int p = 0; p < INPUT_MAX_GAMEPADS; p++) {
        if (input->gamepads[p] == NULL) continue;
        float stick = read_stick(input->gamepads[p], SDL_GAMEPAD_AXIS_LEFTX);
        if (SDL_fabsf(stick) > SDL_fabsf(menu)) {
            menu = stick;
        }
    }
    input->menu_x = clampf(menu, -1.0f, 1.0f);
}

bool input_down(const Input *input, Action action)
{
    return input->down[action];
}

bool input_pressed(const Input *input, Action action)
{
    /* Computed in input_update: newly down this tick, or tapped since the last one. */
    return input->pressed[action];
}

bool input_any_activity(const Input *input)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        if (input->down[a] || input->pressed[a]) return true;
    }
    return input->move_x != 0.0f || input->move_y != 0.0f || input->menu_x != 0.0f;
}

/* ---------------------------------------------------------------------------
 * Key rebinding (M10)
 * --------------------------------------------------------------------------- */

SDL_Scancode input_default_key(Action action, int slot)
{
    if (action < 0 || action >= ACTION_COUNT || slot < 0 || slot >= BINDINGS_PER_ACTION) {
        return SDL_SCANCODE_UNKNOWN;
    }
    return DEFAULT_KEYS[action][slot];
}

void input_reset_keys(Input *input)
{
    /* The whole 2D array is one block: copy it in one go. sizeof on the
     * array (not a pointer) gives its full size in bytes. */
    memcpy(input->keys, DEFAULT_KEYS, sizeof input->keys);
}

bool input_action_rebindable(Action action)
{
    switch (action) {
    case ACTION_MOVE_LEFT: case ACTION_MOVE_RIGHT: case ACTION_FIRE:
    case ACTION_USE: case ACTION_SLOT_PREV: case ACTION_SLOT_NEXT: case ACTION_MENU:
        return true;
    default:
        return false;
    }
}

bool input_key_bindable(SDL_Scancode key)
{
    switch (key) {
    case SDL_SCANCODE_UNKNOWN:
    case SDL_SCANCODE_ESCAPE:      /* always "back" / pause */
    case SDL_SCANCODE_RETURN:      /* always "confirm" */
    case SDL_SCANCODE_KP_ENTER:
    case SDL_SCANCODE_BACKSPACE:   /* clears a binding on the controls screen */
    case SDL_SCANCODE_F7:          /* dev: reload tuning (M15) */
    case SDL_SCANCODE_F8:          /* dev cheats */
    case SDL_SCANCODE_F9:
    case SDL_SCANCODE_F10:
        return false;
    default:
        return key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT;
    }
}

/* Moving may share keys and buttons with the fixed menu actions (the arrows
 * move the ship AND the menu cursor), but nothing else may: FIRE on the Up
 * arrow would confirm in every menu instead of moving (M14 review). */
static bool shares_menu_key(Action action)
{
    return action != ACTION_MOVE_LEFT && action != ACTION_MOVE_RIGHT;
}

/* The menu's direction actions: their keys and buttons must keep moving
 * the cursor. (FIRE sharing CONFIRM's button is fine and on purpose.) */
static const Action MENU_DIRECTIONS[] = { ACTION_UP, ACTION_DOWN, ACTION_MENU_LEFT, ACTION_MENU_RIGHT };
enum { MENU_DIRECTION_COUNT = sizeof MENU_DIRECTIONS / sizeof MENU_DIRECTIONS[0] };

/* True if a menu direction uses this key / pad button. */
static bool fixed_key(const Input *input, SDL_Scancode key)
{
    for (int i = 0; i < MENU_DIRECTION_COUNT; i++) {
        for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
            if (input->keys[MENU_DIRECTIONS[i]][b] == key) return true;
        }
    }
    return false;
}

static bool fixed_button(const Input *input, int button)
{
    for (int i = 0; i < MENU_DIRECTION_COUNT; i++) {
        for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
            if (input->pads[MENU_DIRECTIONS[i]][b] == button) return true;
        }
    }
    return false;
}

bool input_bind_key(Input *input, Action action, int slot, SDL_Scancode key)
{
    if (!input_action_rebindable(action) || slot < 0 || slot >= BINDINGS_PER_ACTION) {
        return false;
    }
    if (key != SDL_SCANCODE_UNKNOWN && (!input_key_bindable(key) || (shares_menu_key(action) && fixed_key(input, key)))) {
        return false;
    }
    /* A key does one thing: take it away from every other rebindable slot. */
    if (key != SDL_SCANCODE_UNKNOWN) {
        for (int a = 0; a < ACTION_COUNT; a++) {
            if (!input_action_rebindable((Action)a)) continue;
            for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
                if (input->keys[a][b] == key) input->keys[a][b] = SDL_SCANCODE_UNKNOWN;
            }
        }
    }
    input->keys[action][slot] = key;
    return true;
}

const char *input_action_label(Action action)
{
    switch (action) {
    case ACTION_MOVE_LEFT:  return "MOVE LEFT";
    case ACTION_MOVE_RIGHT: return "MOVE RIGHT";
    case ACTION_FIRE:       return "FIRE";
    case ACTION_USE:        return "USE SPECIAL";
    case ACTION_SLOT_PREV:  return "SLOT LEFT";
    case ACTION_SLOT_NEXT:  return "SLOT RIGHT";
    case ACTION_MENU:       return "PAUSE";
    default:                return "";
    }
}

SDL_Scancode input_take_key(Input *input)
{
    SDL_Scancode key = input->last_key;
    input->last_key = SDL_SCANCODE_UNKNOWN;
    return key;
}

/* ---------------------------------------------------------------------------
 * Gamepad rebinding (M10)
 * --------------------------------------------------------------------------- */

int input_default_button(Action action, int slot)
{
    if (action < 0 || action >= ACTION_COUNT || slot < 0 || slot >= BINDINGS_PER_ACTION) {
        return INPUT_PAD_NONE;
    }
    return (int)DEFAULT_PADS[action][slot];   /* SDL_GAMEPAD_BUTTON_INVALID is -1 = INPUT_PAD_NONE */
}

void input_reset_buttons(Input *input)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
            input->pads[a][b] = input_default_button((Action)a, b);
        }
    }
}

bool input_button_bindable(int button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_EAST:    /* B: always "back" (and pauses in game) */
    case SDL_GAMEPAD_BUTTON_START:   /* always pause */
    case SDL_GAMEPAD_BUTTON_GUIDE:   /* belongs to the system */
        return false;
    default:
        return button >= 0 && button < INPUT_PAD_COUNT;
    }
}

bool input_bind_button(Input *input, Action action, int slot, int button)
{
    if (!input_action_rebindable(action) || slot < 0 || slot >= BINDINGS_PER_ACTION) {
        return false;
    }
    if (button != INPUT_PAD_NONE && (!input_button_bindable(button) || (shares_menu_key(action) && fixed_button(input, button)))) {
        return false;
    }
    if (button != INPUT_PAD_NONE) {
        for (int a = 0; a < ACTION_COUNT; a++) {
            if (!input_action_rebindable((Action)a)) continue;
            for (int b = 0; b < BINDINGS_PER_ACTION; b++) {
                if (input->pads[a][b] == button) input->pads[a][b] = INPUT_PAD_NONE;
            }
        }
    }
    input->pads[action][slot] = button;
    return true;
}

const char *input_button_name(int button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH:          return "A";
    case SDL_GAMEPAD_BUTTON_EAST:           return "B";
    case SDL_GAMEPAD_BUTTON_WEST:           return "X";
    case SDL_GAMEPAD_BUTTON_NORTH:          return "Y";
    case SDL_GAMEPAD_BUTTON_BACK:           return "BACK";
    case SDL_GAMEPAD_BUTTON_GUIDE:          return "GUIDE";
    case SDL_GAMEPAD_BUTTON_START:          return "START";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:     return "LS";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:    return "RS";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
    case SDL_GAMEPAD_BUTTON_DPAD_UP:        return "D-PAD UP";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:      return "D-PAD DOWN";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:      return "D-PAD LEFT";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:     return "D-PAD RIGHT";
    case INPUT_PAD_LT:                      return "LT";
    case INPUT_PAD_RT:                      return "RT";
    case INPUT_PAD_NONE:                    return "-";
    default:                                return "PAD";   /* paddles, touchpad, misc */
    }
}

int input_take_button(Input *input)
{
    int b = input->last_button;
    input->last_button = INPUT_PAD_NONE;
    return b;
}
