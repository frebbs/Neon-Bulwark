/* =============================================================================
 * states/state.c: the state stack itself
 * ============================================================================= */

#include "states/state.h"

#include "core/app.h"

/* StateId -> its definition. An array of POINTERS to the StateDef structs
 * defined in title.c, play.c, pause.c, settings.c and achievements.c. */
static const StateDef *const DEFS[STATE_COUNT] = {
    [STATE_TITLE]    = &STATE_DEF_TITLE,
    [STATE_PLAY]     = &STATE_DEF_PLAY,
    [STATE_PAUSE]    = &STATE_DEF_PAUSE,
    [STATE_SETTINGS] = &STATE_DEF_SETTINGS,
    [STATE_ACHIEVEMENTS] = &STATE_DEF_ACHIEVEMENTS,
};

StateId state_top(const StateStack *stack)
{
    return stack->count > 0 ? stack->items[stack->count - 1] : STATE_COUNT;
}

void state_push(App *app, StateId id)
{
    StateStack *s = &app->states;
    if (s->count >= STATE_STACK_MAX) {
        SDL_Log("State stack full; can't push %s", DEFS[id]->name);
        return;
    }
    s->items[s->count++] = id;
    DEFS[id]->enter(app);   /* call through the function pointer */
}

void state_pop(App *app)
{
    if (app->states.count > 0) {
        app->states.count--;
    }
}

void state_reset(App *app, StateId id)
{
    app->states.count = 0;
    state_push(app, id);
}

void state_update(App *app, float dt)
{
    StateId top = state_top(&app->states);
    if (top != STATE_COUNT) {
        DEFS[top]->update(app, dt);
    }
}

void state_draw(App *app, float alpha)
{
    /* Walk DOWN from the top while states are overlays, to find the lowest
     * state that's visible; then draw from there back UP, so the top state
     * ends up in front. */
    int first = app->states.count - 1;
    while (first > 0 && DEFS[app->states.items[first]]->overlay) {
        first--;
    }
    for (int i = SDL_max(first, 0); i < app->states.count; i++) {
        DEFS[app->states.items[i]]->draw(app, alpha);
    }
}
