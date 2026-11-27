/* =============================================================================
 * states/state.h: the screen STATE STACK (title, play, pause, settings,
 * achievements)
 *
 * The game is always on some screen: the title menu, playing, paused, the
 * settings. Each screen is a STATE with three functions:
 *
 *   enter   called when it becomes active (set up its menu, start music)
 *   update  called once per tick while it's on TOP of the stack
 *   draw    called every frame
 *
 * The states sit on a STACK. Pausing PUSHES the pause state on top of play;
 * resuming POPS it off again, and play continues exactly where it was,
 * because nothing about it changed. Only the top state updates, so
 * everything underneath is frozen. An "overlay" state (pause, settings) is
 * drawn ON TOP of the state below it, which stays visible behind it.
 *
 * Each state is a StateDef: a struct of FUNCTION POINTERS. A function
 * pointer holds the address of a function, and calling through it calls that
 * function. The stack code can therefore run any state without knowing
 * which one it is: 'def->update(app, dt)' calls title_update, play_update...
 * depending on what's on top.
 * ============================================================================= */
#pragma once

#include <stdbool.h>

/* Forward declaration (see hud.h): the states take an App pointer, and
 * app.h includes this file, so we can't include app.h here. */
struct App;

typedef enum StateId {
    STATE_TITLE,
    STATE_PLAY,
    STATE_PAUSE,
    STATE_SETTINGS,
    STATE_ACHIEVEMENTS,
    STATE_CONTROLS,       /* M10: key rebinding (from settings) */
    STATE_HELP,           /* M10: how to play (from the title) */
    STATE_ACCESS,         /* M10: accessibility options (from settings) */
    STATE_DEMO,           /* M10: attract mode, a bot plays (from an idle title) */
    STATE_LAUNCH,         /* M12: choose mode, difficulty and ship (from PLAY on the title) */
    STATE_NAME_ENTRY,     /* M13: type initials for a new high score (over the game-over screen) */
    STATE_HISCORES,       /* M13: the top-10 tables (from the title, or after the name entry) */
    STATE_COUNT
} StateId;

typedef struct StateDef {
    const char *name;
    bool overlay;                                   /* draw the state below first */
    void (*enter)(struct App *app);                 /* a pointer to a function taking an App * */
    void (*update)(struct App *app, float dt);
    void (*draw)(struct App *app, float alpha);
} StateDef;

enum { STATE_STACK_MAX = 8 };

typedef struct StateStack {
    StateId items[STATE_STACK_MAX];   /* items[0] is the bottom, items[count-1] the top */
    int     count;
    float   fade;   /* M10: 1 = just switched screens (black), falls to 0 = fully shown */
} StateStack;

/* Each state's definition, in its own .c file. 'extern' says "this exists,
 * defined elsewhere": the linker connects it. */
extern const StateDef STATE_DEF_TITLE;
extern const StateDef STATE_DEF_PLAY;
extern const StateDef STATE_DEF_PAUSE;
extern const StateDef STATE_DEF_SETTINGS;
extern const StateDef STATE_DEF_ACHIEVEMENTS;
extern const StateDef STATE_DEF_CONTROLS;
extern const StateDef STATE_DEF_HELP;
extern const StateDef STATE_DEF_ACCESS;
extern const StateDef STATE_DEF_DEMO;
extern const StateDef STATE_DEF_LAUNCH;
extern const StateDef STATE_DEF_NAME_ENTRY;
extern const StateDef STATE_DEF_HISCORES;

/* Stack operations. They call the new top state's 'enter'. Call them from
 * a state's update and return straight after: the stack has changed.
 * A change of FULL screen (not an overlay like pause) fades the new screen
 * in from black (M10 polish): the switch itself is instant, so input never
 * waits on the effect. */
void state_push(struct App *app, StateId id);
void state_pop(struct App *app);            /* the state below is NOT re-entered */
void state_reset(struct App *app, StateId id);  /* clear the stack, then push 'id' */

/* The top state's id, or STATE_COUNT if the stack is empty. */
StateId state_top(const StateStack *stack);

/* Runs the top state's update / draws the visible states (bottom first). */
void state_update(struct App *app, float dt);
void state_draw(struct App *app, float alpha);
