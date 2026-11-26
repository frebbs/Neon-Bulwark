/* =============================================================================
 * states/demo.c: attract mode (M10 stage 5)
 *
 * When the title screen has sat untouched for a while, the game plays
 * itself: a bot (game/demo_bot.c) runs a real game in app->world. Any key,
 * button or stick movement goes straight back to the title, and so does
 * the end of the demo (DEMO_SECONDS, or the bot's game over).
 *
 * Nothing a demo does counts: the World is started with 'demo' set, so no
 * hi-score is kept and its events are marked cheated, which the
 * achievements and stats already ignore. The sounds still play.
 * ============================================================================= */

#include "states/state.h"

#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"   /* color_with_alpha */

#define DEMO_SECONDS     60.0f   /* longest a demo runs before going back to the title */
#define DEMO_GAME_OVER   3.0f    /* seconds of "GAME OVER" shown before leaving */

static const Color DEMO_COLOR = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color HINT_COLOR = { 0.3f, 0.85f, 1.0f, 0.85f };

static void demo_enter(App *app)
{
    app_play_music(app, MUSIC_GAME);
}

/* True if the player touched anything: an action, a stick, or ANY key or
 * button (even ones bound to nothing), the "press any key" promise. */
static bool player_woke_up(App *app)
{
    bool key    = input_take_key(&app->input) != SDL_SCANCODE_UNKNOWN;
    bool button = input_take_button(&app->input) != INPUT_PAD_NONE;
    return input_any_activity(&app->input) || key || button;
}

static void demo_update(App *app, float dt)
{
    World *w = &app->world;
    app->demo_time += dt;
    bool over = w->phase == PHASE_GAME_OVER && w->phase_time > DEMO_GAME_OVER;
    if (player_woke_up(app) || over || app->demo_time > DEMO_SECONDS) {
        state_reset(app, STATE_TITLE);
        return;
    }

    demo_bot_update(&app->demo_bot, w, &app->demo_input);
    world_update(w, &app->demo_input, dt);
    app_dispatch_events(app);
    app_play_music(app, app_music_for_world(w));
    audio_set_music_intensity(&app->audio, world_music_intensity(w));
}

static void demo_draw(App *app, float alpha)
{
    Renderer *r = &app->renderer;
    world_draw(&app->world, r, &app->art, alpha);

    /* "DEMO" and the way out, low in the play area just above the walls,
     * like an arcade cabinet's attract mode. (Under the HUD there's no room
     * with the large HUD: it covered the top row. Mid-screen, y 520, it sat
     * on top of the wave banner "WAVE 1 / GET READY" and the game-over text,
     * which use y 400 - 680 (M11 fix).) Nobody is playing, so text over the
     * play area hides nothing that matters. The hint pulses gently: no hard
     * blink, so it's fine with reduce flashing too. */
    const float cx = (float)GAME_WIDTH * 0.5f;
    /* The upgrade pick and the bonus score card have their own text in
     * this space (M12 fix: DEMO sat on the pick's "CHOOSE" hint). */
    if (app->world.phase == PHASE_UPGRADE || app->world.phase == PHASE_BONUS_RESULT) return;
    font_draw_text(r, "DEMO", vec2(cx, 690.0f), 52.0f, FONT_ALIGN_CENTER, color_with_alpha(DEMO_COLOR, 0.85f));
    float pulse = 0.55f + 0.45f * SDL_sinf(app->ui_time * 3.0f);
    font_draw_text(r, "PRESS ANY KEY", vec2(cx, 752.0f), 26.0f, FONT_ALIGN_CENTER,
                   color_with_alpha(HINT_COLOR, HINT_COLOR.a * pulse));
}

const StateDef STATE_DEF_DEMO = {
    .name    = "demo",
    .overlay = false,
    .enter   = demo_enter,
    .update  = demo_update,
    .draw    = demo_draw,
};
