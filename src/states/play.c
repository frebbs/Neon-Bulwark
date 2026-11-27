/* =============================================================================
 * states/play.c: playing the game

 * Runs the World one tick at a time, then dispatches the events it emitted
 * (sounds and achievements react to them, see app_dispatch_events).
 * Esc / Start pauses; on the game-over screen it returns to the title.
 * ============================================================================= */

#include "states/state.h"

#include "core/app.h"
#include "game/tuning.h"   /* F7: reload the tuning file (Debug) */

#ifdef NEON_DEV_CHEATS
/* Developer keys (Debug builds only, see CMakeLists.txt): infinite lives,
 * skip a wave, and (M15) F7 re-reads data/tuning.cfg. */
static void update_dev_keys(App *app)
{
    /* Developer cheats (Debug builds only, see CMakeLists.txt). The App keeps
     * the infinite-lives switch so it survives starting a new game; the World
     * is told about it every tick. */
    if (input_pressed(&app->input, ACTION_DEV_LIVES)) {
        app->dev_infinite_lives = !app->dev_infinite_lives;
        SDL_Log("Dev cheat: infinite lives %s", app->dev_infinite_lives ? "ON" : "OFF");
    }
    if (app->world.cheat_infinite_lives != app->dev_infinite_lives) {
        world_cheat_set_infinite_lives(&app->world, app->dev_infinite_lives);
    }
#ifdef NEON_TUNING_FILE
    /* M15: try new numbers without rebuilding. The values apply at once; a
     * rebuild bakes the file into every build anyway. */
    if (input_pressed(&app->input, ACTION_DEV_TUNING)) {
        tuning_load_file(&tune, NEON_TUNING_FILE);
    }
#endif
    if (input_pressed(&app->input, ACTION_DEV_SKIP)) {
        world_cheat_skip_wave(&app->world);
        SDL_Log("Dev cheat: skipped to wave %d", app->world.wave);
    }
}
#endif

/* Boss music while a boss is on screen (flying in, fighting or blowing up),
 * the normal game music otherwise. app_play_music does nothing if that
 * track is already playing, so calling this every tick is cheap. */
static void play_music_for_world(App *app)
{
    app_play_music(app, app_music_for_world(&app->world));   /* M12: bonus stages have their own */
}

static void play_enter(App *app)
{
    play_music_for_world(app);
}

static void play_update(App *app, float dt)
{
    bool menu = input_pressed(&app->input, ACTION_MENU) || input_pressed(&app->input, ACTION_BACK);

    if (app->world.phase != PHASE_GAME_OVER) {
        app->screens.play.score_checked = false;   /* a new game (also FIRE's "play again" inside the World) */
    } else if (!app->screens.play.score_checked && (app->world.phase_time >= tune.game_over_score_delay || menu)) {
        /* M14 review: Esc/Back in that first second used to skip this check
         * and go straight to the title, losing a top-10 score. Now the
         * check comes first; a press that leads to name entry is used up. */
        /* (After GAME_OVER_SCORE_DELAY: "GAME OVER" shows first, and a FIRE still held from
         * the last fight can't type a letter. The World ignores FIRE on this
         * screen for 1.2 s, so a replay can't slip in before this.) */
        /* M13: the game has just ended. A score that makes its top-10
         * table asks for initials first (an overlay on the game-over
         * screen); the name entry then shows the table. */
        app->screens.play.score_checked = true;
        int rank = app_score_rank(app);
        if (rank >= 0) {
            NameEntryScreen *n = &app->screens.name_entry;
            SDL_memcpy(n->initials, app->scores.last_initials, sizeof n->initials);   /* last time's initials, ready to confirm */
            n->rank = rank;
            state_push(app, STATE_NAME_ENTRY);
            return;
        }
    }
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

#ifdef NEON_DEV_CHEATS
    update_dev_keys(app);
#endif

    /* Accessibility (M10 stage 5). The speed setting can change in the pause
     * menu's settings, so the World hears it every tick (to mark the run). */
    world_set_speed(&app->world, save_speed_percent(app->save.settings.game_speed));
    /* Auto-fire works on a COPY of the input, so the real Input (used by the
     * menus) never sees the fake presses. Copying the struct also copies its
     * gamepad pointers; that's fine, the copy only borrows them for this tick
     * and nothing ever closes a gamepad through it. */
    Input input = app->input;
    if (app->save.settings.autofire) {
        world_apply_autofire(&app->world, &input);
    }
    world_update(&app->world, &input, dt);
    app_dispatch_events(app);
    play_music_for_world(app);
    /* Adaptive music (M10): calm when things are quiet, full when the
     * invaders are low, shots fill the air, the last few enemies rush, on
     * the last life, or in a boss's later phases. */
    audio_set_music_intensity(&app->audio, world_music_intensity(&app->world));
    /* Lifetime stats (M10): time actually spent playing (cheated runs don't count). */
    if ((app->world.phase == PHASE_PLAYING || app->world.phase == PHASE_BONUS) && !app->world.cheated) {
        stats_add_play_time(&app->stats, dt);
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
