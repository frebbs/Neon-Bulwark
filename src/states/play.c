/* =============================================================================
 * states/play.c: playing the game

 * Runs the World one tick at a time, then dispatches the events it emitted
 * (sounds and achievements react to them, see app_dispatch_events).
 * Esc / Start pauses; on the game-over screen it returns to the title.
 * ============================================================================= */

#include "states/state.h"

#include "core/app.h"

static void play_enter(App *app)
{
    app_play_music(app, MUSIC_GAME);
}

static void play_update(App *app, float dt)
{
    bool menu = input_pressed(&app->input, ACTION_MENU) || input_pressed(&app->input, ACTION_BACK);

    if (app->world.phase == PHASE_GAME_OVER) {
        app_record_progress(app);   /* cheap: only saves when something changed */
        if (menu) {
            app_ui_sound(app, SFX_MENU_SELECT);
            state_reset(app, STATE_TITLE);
            return;
        }
    } else if (menu) {
        state_push(app, STATE_PAUSE);
        return;
    }

    world_update(&app->world, &app->input, dt);
    app_dispatch_events(app);
}

static void play_draw(App *app, float alpha)
{
    world_draw(&app->world, &app->renderer, &app->art, alpha);
}

const StateDef STATE_DEF_PLAY = {
    .name    = "play",
    .overlay = false,
    .enter   = play_enter,
    .update  = play_update,
    .draw    = play_draw,
};
