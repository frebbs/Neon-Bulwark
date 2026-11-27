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
#include "game/hud.h"   /* HUD_BOTTOM_MID */

#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"   /* color_with_alpha */
#include "game/tuning.h"   /* tune.*: the tuned numbers */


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
    app->screens.demo.time += dt;
    bool over = w->phase == PHASE_GAME_OVER && w->phase_time > tune.demo_game_over;
    bool woke = !app->capture.active && player_woke_up(app);   /* a capture ignores input */
    if (woke || over || app->screens.demo.time > tune.demo_seconds) {
        state_reset(app, STATE_TITLE);
        return;
    }

    demo_bot_update(&app->screens.demo.bot, w, &app->screens.demo.input);
    world_update(w, &app->screens.demo.input, dt);
    app_dispatch_events(app);
    app_play_music(app, app_music_for_world(w));
    audio_set_music_intensity(&app->audio, world_music_intensity(w));
}

static void demo_draw(App *app, float alpha)
{
    Renderer *r = &app->renderer;
    world_draw(&app->world, r, &app->art, alpha);
    if (app->capture.active) {
        return;   /* frame capture (core/capture.c): the game alone, no DEMO line */
    }

    /* "DEMO" and the way out, in the middle of the strip UNDER the ground
     * line, like the credit line of an arcade cabinet's attract mode. The
     * HUD only uses that strip's left (power-up bar) and right (special
     * slots) ends, and nothing in the game ever flies there, so the text
     * hides no shot, boss or bonus flight. (Earlier homes all covered
     * something: under the top HUD the large HUD's top row; mid-screen the
     * wave banner and game-over text; just above the walls the boss's shot
     * spiral and the bonus flights; game review G-01.) The hint pulses
     * gently: no hard blink, so it's fine with reduce flashing too. */
    const float cx = (float)GAME_WIDTH * 0.5f, mid = tune.hud_bottom_mid;   /* the strip's middle */
    const float demo_size = tune.demo_label_size, hint_size = tune.demo_hint_size, gap = tune.demo_gap;
    float demo_w = font_text_width("DEMO", demo_size), hint_w = font_text_width("PRESS ANY KEY", hint_size);
    float left = cx - (demo_w + gap + hint_w) * 0.5f;   /* both words centred as one line */
    /* font_draw_text places text by its TOP edge: half the size above the middle. */
    font_draw_text(r, "DEMO", vec2(left, mid - demo_size * 0.5f), demo_size, FONT_ALIGN_LEFT,
                   color_with_alpha(DEMO_COLOR, tune.demo_label_alpha));
    float pulse = tune.demo_hint_pulse_base + tune.demo_hint_pulse_amp * SDL_sinf(app->ui_time * tune.demo_hint_pulse_speed);
    font_draw_text(r, "PRESS ANY KEY", vec2(left + demo_w + gap, mid - hint_size * 0.5f), hint_size, FONT_ALIGN_LEFT,
                   color_with_alpha(HINT_COLOR, HINT_COLOR.a * pulse));
}

const StateDef STATE_DEF_DEMO = {
    .name    = "demo",
    .overlay = false,
    .enter   = demo_enter,
    .update  = demo_update,
    .draw    = demo_draw,
};
