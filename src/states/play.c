/* =============================================================================
 * states/play.c: playing the game

 * Runs the World one tick at a time and hands its sound cues to the mixer.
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
        app_record_hiscore(app);   /* cheap: only saves when there's a new best */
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

    /* Play the sounds the game rules asked for during this tick. */
    for (int i = 0; i < app->world.cue_count; i++) {
        const SoundCue *c = &app->world.cues[i];
        audio_play(&app->audio, c->id, c->volume, c->pan);
    }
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
