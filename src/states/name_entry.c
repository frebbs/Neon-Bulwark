/* =============================================================================
 * states/name_entry.c: type your initials for a new high score (M13)
 *
 * Pushed by the play state on top of the game-over screen when the game that
 * just ended makes its top-10 table. Three letters, arcade style:
 *
 *   UP / DOWN     change the letter (hold to run through them)
 *   LEFT / RIGHT  move between the letters and OK
 *   CONFIRM       next letter; on OK (or after the third letter) save it
 *   BACK          the previous letter
 *   or just TYPE: a letter or digit key sets the letter and moves on.
 *
 * The score is always kept: there is no "cancel" (BACK only moves back),
 * and last time's initials are filled in, so a returning player just
 * presses confirm. Afterwards the table is shown with the new row lit.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>    /* snprintf */
#include <string.h>
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"

#define REPEAT_DELAY 0.35f   /* hold UP/DOWN this long before letters start running */
#define REPEAT_STEP  0.08f   /* then one letter every this many seconds */

/* Cursor positions: the letters 0..SCORES_INITIALS-1, then OK. */
enum { CURSOR_OK = SCORES_INITIALS };

static const Color HEAD_COLOR   = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color GOLD         = { 1.0f, 0.82f, 0.3f, 1.0f };
static const Color LETTER_COLOR = { 0.3f, 0.95f, 1.0f, 1.0f };
static const Color HINT_COLOR   = { 0.3f, 0.6f, 0.8f, 0.8f };

static void name_entry_enter(App *app)
{
    NameEntryScreen *n = &app->screens.name_entry;
    scores_clean_initials(n->initials);
    n->cursor = 0;
    n->time   = 0.0f;
    n->hold   = 0.0f;
    /* Forget any key pressed during the game (Z to fire, A/D to move...):
     * otherwise it would be typed as the first letter (M14 review). */
    input_take_key(&app->input);
    app_ui_sound(app, SFX_ACHIEVEMENT);   /* the jingle: you made the table */
}

/* Moves the letter under the cursor 'delta' places through the alphabet. */
static void cycle_letter(App *app, NameEntryScreen *n, int delta)
{
    if (n->cursor < 0 || n->cursor >= SCORES_INITIALS) return;   /* the cursor is always on a letter */
    const int count = (int)strlen(SCORES_ALPHABET);
    const char *at = strchr(SCORES_ALPHABET, n->initials[n->cursor]);
    int index = (at != NULL) ? (int)(at - SCORES_ALPHABET) : 0;   /* pointer minus pointer = how far apart */
    index = (index + delta + count) % count;
    n->initials[n->cursor] = SCORES_ALPHABET[index];
    app_ui_sound(app, SFX_MENU_MOVE);
}

/* A typed key as a name letter ('A'..'Z', '0'..'9'), or 0 for any other key. */
static char key_letter(SDL_Scancode key)
{
    if (key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z) return (char)('A' + (key - SDL_SCANCODE_A));
    if (key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_9) return (char)('1' + (key - SDL_SCANCODE_1));
    if (key == SDL_SCANCODE_0) return '0';
    return 0;
}

/* Saves the entry and swaps this screen for the table, with the new row lit. */
static void finish(App *app)
{
    NameEntryScreen *n = &app->screens.name_entry;
    int rank = app_submit_score(app, n->initials);
    ScoresScreen *s = &app->screens.scores;
    s->mode       = app->world.mode;
    s->difficulty = app->world.difficulty;
    s->highlight  = rank;
    s->after_game = true;
    app_ui_sound(app, SFX_MENU_SELECT);
    state_pop(app);                    /* off the game-over screen... */
    state_push(app, STATE_HISCORES);   /* ...and the table on top of it */
}

static void name_entry_update(App *app, float dt)
{
    NameEntryScreen *n = &app->screens.name_entry;
    Input *in = &app->input;
    n->time += dt;

    /* Typing first. A typed letter is used and NOTHING else this tick: some
     * letters are also action keys (Z confirms, X uses a special), and one
     * key press shouldn't do two things. */
    char typed = key_letter(input_take_key(in));
    if (typed != 0) {
        if (n->cursor == CURSOR_OK) n->cursor = SCORES_INITIALS - 1;   /* typing on OK changes the last letter */
        n->initials[n->cursor] = typed;
        n->cursor++;
        app_ui_sound(app, SFX_MENU_MOVE);
        return;
    }

    if (input_pressed(in, ACTION_CONFIRM) || input_pressed(in, ACTION_FIRE)) {
        if (n->cursor >= CURSOR_OK) {
            finish(app);
            return;
        }
        n->cursor++;   /* the third letter moves on to OK */
        app_ui_sound(app, SFX_MENU_MOVE);
        return;
    }
    if (input_pressed(in, ACTION_BACK) && n->cursor > 0) {
        n->cursor--;
        app_ui_sound(app, SFX_MENU_MOVE);
        return;
    }
    if (input_pressed(in, ACTION_MENU_LEFT) && n->cursor > 0) {
        n->cursor--;
        app_ui_sound(app, SFX_MENU_MOVE);
    }
    if (input_pressed(in, ACTION_MENU_RIGHT) && n->cursor < CURSOR_OK) {
        n->cursor++;
        app_ui_sound(app, SFX_MENU_MOVE);
    }

    /* UP / DOWN change the letter: once on the press, then repeating
     * while held (after a short delay), like holding a key in a text box. */
    int dir = input_down(in, ACTION_UP) ? -1 : input_down(in, ACTION_DOWN) ? 1 : 0;
    if (dir == 0 || n->cursor == CURSOR_OK) {
        n->hold = 0.0f;
        return;
    }
    if (input_pressed(in, ACTION_UP) || input_pressed(in, ACTION_DOWN)) {
        n->hold = 0.0f;
        cycle_letter(app, n, dir);
        return;
    }
    float before = n->hold;
    n->hold += dt;
    if (n->hold >= REPEAT_DELAY) {
        /* How many repeat steps have passed by now, and by last tick: one
         * letter for each new step (so the speed doesn't depend on dt). */
        int steps_now  = (int)((n->hold - REPEAT_DELAY) / REPEAT_STEP);
        int steps_then = before < REPEAT_DELAY ? -1 : (int)((before - REPEAT_DELAY) / REPEAT_STEP);
        if (steps_now > steps_then) cycle_letter(app, n, dir);
    }
}

static void name_entry_draw(App *app, float alpha)
{
    Renderer *r = &app->renderer;
    const NameEntryScreen *n = &app->screens.name_entry;
    const World *w = &app->world;
    const float cx = (float)GAME_WIDTH * 0.5f;

    /* Its own screen over the calm space backdrop: the game-over text is
     * HDR-bright and glowed through even a 90 % dark veil. */
    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);

    float pulse = 1.0f + 0.2f * SDL_sinf(n->time * 5.0f);
    font_draw_text(r, "NEW HIGH SCORE", vec2(cx, 210.0f), 84.0f, FONT_ALIGN_CENTER, color_scale(GOLD, 1.2f * pulse));
    char line[96];
    snprintf(line, sizeof line, "NUMBER %d IN %s %s", n->rank + 1, game_mode_name(w->mode),
             difficulty_profile(w->difficulty)->name);
    font_draw_text(r, line, vec2(cx, 320.0f), 32.0f, FONT_ALIGN_CENTER, HEAD_COLOR);
    snprintf(line, sizeof line, "%07d   WAVE %d", w->score, w->wave);
    font_draw_text(r, line, vec2(cx, 380.0f), 40.0f, FONT_ALIGN_CENTER, LETTER_COLOR);
    font_draw_text(r, "ENTER YOUR INITIALS", vec2(cx, 455.0f), 28.0f, FONT_ALIGN_CENTER, HINT_COLOR);

    /* The three letters, big, with the chosen one lit and marked by small
     * chevrons above and below ("up / down changes this one"). Text is
     * placed by its TOP edge (font_draw_text), so 'top' is the letters' top. */
    const float size = 120.0f, gap = 140.0f, top = 570.0f;
    const float under = top + size + 18.0f;   /* the underline */
    for (int i = 0; i < SCORES_INITIALS; i++) {
        float x = cx + ((float)i - 1.0f) * gap - 70.0f;
        char letter[2] = { n->initials[i], '\0' };   /* a one-letter string */
        bool on = (i == n->cursor);
        Color c = on ? color_scale(LETTER_COLOR, 1.4f * pulse) : color_with_alpha(LETTER_COLOR, 0.6f);
        font_draw_text(r, letter, vec2(x, top), size, FONT_ALIGN_CENTER, c);
        neon_line(r, vec2(x - 45.0f, under), vec2(x + 45.0f, under), on ? 4.0f : 2.0f, c);
        if (on) {
            Color a = color_with_alpha(HINT_COLOR, 0.9f);
            neon_line(r, vec2(x - 22.0f, top - 18.0f), vec2(x, top - 38.0f), 3.0f, a);
            neon_line(r, vec2(x, top - 38.0f), vec2(x + 22.0f, top - 18.0f), 3.0f, a);
            neon_line(r, vec2(x - 22.0f, under + 18.0f), vec2(x, under + 38.0f), 3.0f, a);
            neon_line(r, vec2(x, under + 38.0f), vec2(x + 22.0f, under + 18.0f), 3.0f, a);
        }
    }
    bool ok_on = (n->cursor == CURSOR_OK);
    float ok_x = cx + 2.0f * gap - 30.0f;
    Color ok = ok_on ? color_scale(GOLD, 1.4f * pulse) : color_with_alpha(GOLD, 0.55f);
    font_draw_text(r, "OK", vec2(ok_x, top + (size - 64.0f) * 0.5f), 64.0f, FONT_ALIGN_CENTER, ok);
    if (ok_on) neon_line(r, vec2(ok_x - 50.0f, under), vec2(ok_x + 50.0f, under), 4.0f, ok);

    font_draw_text(r, "TYPE OR UP / DOWN: LETTER   LEFT / RIGHT: MOVE   ENTER: NEXT / OK   BACKSPACE: BACK",
                   vec2(cx, 1010.0f), 22.0f, FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_NAME_ENTRY = {
    .name    = "name entry",
    .overlay = false,  /* a full screen (the game-over screen waits underneath) */
    .enter   = name_entry_enter,
    .update  = name_entry_update,
    .draw    = name_entry_draw,
};
