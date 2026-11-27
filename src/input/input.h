/* =============================================================================
 * input/input.h: turns keys and gamepad buttons into game ACTIONS
 *
 * Game code never asks "is the space bar down?". It asks "is FIRE down?".
 * The binding tables in input.c decide which keys and buttons mean FIRE. This
 * gives us keyboard and gamepad support in one place, and lets us add key
 * rebinding later without touching gameplay code.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>

/* Every action the game understands. ACTION_COUNT isn't an action. It's a
 * trick: because enum values count up from 0, the last entry equals the
 * number of entries before it, which is perfect for sizing arrays. */
typedef enum Action {
    ACTION_MOVE_LEFT,
    ACTION_MOVE_RIGHT,
    ACTION_FIRE,
    ACTION_MENU,        /* Esc / Start: pause in game, back in menus */
    /* Menu navigation. FIRE also confirms in menus, so Space works there too. */
    ACTION_UP,
    ACTION_DOWN,
    ACTION_CONFIRM,     /* Enter / Space / Z, pad A (south) */
    ACTION_BACK,        /* Esc / Backspace, pad B (east) */
    /* Power-up storage (M9): use the selected special, choose another slot. */
    ACTION_USE,         /* Left Shift / X, pad X (west) */
    ACTION_SLOT_PREV,   /* Q, pad left shoulder */
    ACTION_SLOT_NEXT,   /* E, pad Y (north) */
    /* Menu left / right (M10): FIXED (arrows, pad d-pad), so rebinding the
     * gameplay MOVE keys can never break menu navigation. */
    ACTION_MENU_LEFT,
    ACTION_MENU_RIGHT,
    /* Developer cheats (F8 / F9 / F10). They only have keys in Debug builds with
     * NEON_DEV_CHEATS defined (see CMakeLists.txt); otherwise nothing is bound
     * to them, so they can never be pressed. */
    ACTION_DEV_LIVES,   /* toggle infinite lives */
    ACTION_DEV_SKIP,    /* jump to the next wave */
    ACTION_DEV_UNLOCK,  /* M11, on the title: every ship unlocked for this session */
    ACTION_DEV_TUNING,  /* M15, in a game: re-read data/tuning.cfg (try a number before rebuilding) */
    ACTION_COUNT
} Action;

enum { INPUT_MAX_GAMEPADS = 4, INPUT_KEYS_PER_ACTION = 2 };

/* Gamepad "buttons" for the bindings: SDL's buttons (0 .. SDL_GAMEPAD_BUTTON_COUNT-1)
 * plus the two triggers as virtual buttons (pressed past half way). */
enum {
    INPUT_PAD_NONE = -1,
    INPUT_PAD_LT   = SDL_GAMEPAD_BUTTON_COUNT,
    INPUT_PAD_RT,
    INPUT_PAD_COUNT
};

typedef struct Input {
    bool  down[ACTION_COUNT];      /* held this tick                         */
    bool  was_down[ACTION_COUNT];  /* held last tick (to detect new presses) */
    bool  pressed[ACTION_COUNT];   /* newly pressed this tick                */

    /* Presses seen in SDL events since the last tick. A very quick tap can go
     * down AND up between two ticks; polling the key state alone would miss
     * it, so the event handler "latches" it here until the next tick uses it. */
    bool  latched[ACTION_COUNT];
    float move_x;                  /* -1 = full left, +1 = full right (gameplay MOVE keys) */
    float move_y;                  /* -1 = full up,   +1 = full down (menus) */
    float menu_x;                  /* -1 / +1: menu left / right (fixed keys, d-pad, stick) */

    /* The KEYBOARD bindings in use (M10 key rebinding): keys[action][slot],
     * SDL_SCANCODE_UNKNOWN (0) = empty slot. Starts as the defaults; the App
     * copies the player's saved bindings in. Gamepad buttons stay fixed. */
    SDL_Scancode keys[ACTION_COUNT][INPUT_KEYS_PER_ACTION];
    /* The last key pressed (a fresh press, not auto-repeat), for the controls
     * screen's "press a key" (cleared with input_take_key). */
    SDL_Scancode last_key;

    /* GAMEPAD bindings in use (M10): pads[action][slot] is an SDL gamepad
     * button, or INPUT_PAD_LT / INPUT_PAD_RT for the triggers (which SDL
     * reports as axes, not buttons), or INPUT_PAD_NONE. */
    int          pads[ACTION_COUNT][INPUT_KEYS_PER_ACTION];
    int          last_button;          /* last fresh pad press (INPUT_PAD_NONE if none) */
    bool         trigger_down[2];      /* LT, RT held last time we looked (for fresh presses) */

    /* Open gamepads. An empty slot is NULL. SDL owns the gamepad objects; we
     * hold pointers to them and must close each one we opened. */
    SDL_Gamepad *gamepads[INPUT_MAX_GAMEPADS];
} Input;

void input_init(Input *input);
void input_shutdown(Input *input);

/* Call for every SDL event: handles gamepads connecting and disconnecting,
 * and latches key/button presses so short taps are never lost. */
void input_handle_event(Input *input, const SDL_Event *event);

/* Call once per GAMEPLAY TICK (not per rendered frame): samples the keyboard
 * and gamepads and updates down/was_down/move_x. */
void input_update(Input *input);

/* 'const Input *' promises these functions only READ the Input. The
 * compiler enforces it, and readers can see it from the signature alone. */
bool input_down(const Input *input, Action action);     /* held right now      */
bool input_pressed(const Input *input, Action action);  /* went down this tick */

/* Whether the player is doing ANYTHING this tick: any action held, or a
 * stick pushed. Used to tell an idle title screen (start the demo) from
 * one someone is using. */
bool input_any_activity(const Input *input);

/* ---- Key rebinding (M10) ---------------------------------------------- */

/* The default key for 'action' in 'slot' (0 if none). */
SDL_Scancode input_default_key(Action action, int slot);

/* Puts every key back to its default. */
void input_reset_keys(Input *input);

/* Whether the player may rebind 'action' (move, fire, use, slots, pause).
 * The menu keys (arrows up/down, Enter, Esc, Backspace) are fixed, so a
 * player can never lock themselves out of the menus. */
bool input_action_rebindable(Action action);

/* Whether 'key' may be bound at all (not Esc, Enter, Backspace, F9/F10). */
bool input_key_bindable(SDL_Scancode key);

/* Binds 'key' to 'action' in 'slot'. A key can only do one thing: if
 * another rebindable action had it, it's taken from there. key 0 clears
 * the slot. Returns false (nothing changed) if the action or key can't be
 * bound. */
bool input_bind_key(Input *input, Action action, int slot, SDL_Scancode key);

/* The player's name for an action ("FIRE"), for the controls screen. */
const char *input_action_label(Action action);

/* Returns the last fresh key press and forgets it (0 if none since the
 * last call). */
SDL_Scancode input_take_key(Input *input);

/* ---- Gamepad rebinding (M10) -------------------------------------------
 * The same rules as the keys: only the rebindable actions, two slots each,
 * a button does one thing. B (back), Start (pause) and Guide can't be
 * bound, so the menus always work with a pad too. */
int         input_default_button(Action action, int slot);
void        input_reset_buttons(Input *input);
bool        input_button_bindable(int button);
bool        input_bind_button(Input *input, Action action, int slot, int button);
const char *input_button_name(int button);   /* Xbox-style: "A", "RB", "LT", "D-PAD UP"; "-" for none */
int         input_take_button(Input *input); /* the last fresh pad press, then forgets it */
