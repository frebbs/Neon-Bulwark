/* =============================================================================
 * states/title.c: the title screen (start, mode, difficulty, settings,
 * achievements, quit)

 * Shown at start-up and after leaving a game. It plays the menu music and
 * shows the saved hi-score for the selected difficulty.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>   /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "render/neon.h"

enum { ITEM_START, ITEM_MODE, ITEM_DIFFICULTY, ITEM_SHIP, ITEM_HELP, ITEM_SETTINGS, ITEM_ACHIEVEMENTS, ITEM_QUIT, ITEM_COUNT };

/* How many modes the title offers. Daily comes in a later M8 stage (with its
 * own "best of the day" scores); until then only Classic and Endless. */
enum { TITLE_MODES = 2 };

static const Color TITLE_COLOR = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color SUB_COLOR   = { 0.3f, 0.85f, 1.0f, 0.8f };
static const Color HINT_COLOR  = { 0.3f, 0.6f, 0.8f, 0.7f };

/* Attract mode (M10): seconds of no input on the title before the demo. */
#define TITLE_IDLE_SECONDS 25.0f

static void title_enter(App *app)
{
    app->title_idle = 0.0f;
    /* Keep the previous selection (a Menu starts zeroed = START). */
    menu_init(&app->title_menu, ITEM_COUNT, app->title_menu.selected);
    app->title_menu.row_height = 64.0f;   /* M11: 8 rows (SHIP added) in the space 7 had */
    app_play_music(app, MUSIC_MENU);
}

/* Steps the difficulty by 'delta' (+1 or -1), wrapping around. */
static void change_difficulty(App *app, int delta)
{
    int d = app->save.settings.difficulty + delta;
    app->save.settings.difficulty = (d + DIFFICULTY_COUNT) % DIFFICULTY_COUNT;
    app_ui_sound(app, SFX_MENU_MOVE);
}

/* Steps the ship by 'delta' (M11), wrapping round. Locked ships can be
 * looked at (they show how to unlock them), just not flown. */
static void change_ship(App *app, int delta)
{
    int s = app->save.settings.ship + delta;
    app->save.settings.ship = (s + SHIP_COUNT) % SHIP_COUNT;
    app_ui_sound(app, SFX_MENU_MOVE);
}

/* Steps the mode by 'delta', wrapping around the modes on offer. */
static void change_mode(App *app, int delta)
{
    int m = app->save.settings.mode + delta;
    app->save.settings.mode = (m + TITLE_MODES) % TITLE_MODES;
    app_ui_sound(app, SFX_MENU_MOVE);
}

static void title_update(App *app, float dt)
{
    Menu *m = &app->title_menu;

    /* Nobody touching anything? After a while, show the demo. Any input
     * (even a key bound to nothing) restarts the count. */
    bool key = input_take_key(&app->input) != SDL_SCANCODE_UNKNOWN;
    bool button = input_take_button(&app->input) != INPUT_PAD_NONE;
    if (input_any_activity(&app->input) || key || button) {
        app->title_idle = 0.0f;
    } else {
        app->title_idle += dt;
    }
    if (app->title_idle >= TITLE_IDLE_SECONDS) {
        app_start_demo(app);
        state_reset(app, STATE_DEMO);
        return;
    }

#ifdef NEON_DEV_CHEATS
    /* F8 (Debug builds only, M11): every ship unlocked for this session,
     * for testing. Nothing is saved, and a game in an unearned ship is
     * marked cheated. */
    if (input_pressed(&app->input, ACTION_DEV_UNLOCK)) {
        app->dev_unlock_all = !app->dev_unlock_all;
        app_ui_sound(app, SFX_MENU_SELECT);
        SDL_Log("Dev cheat: all ships unlocked %s", app->dev_unlock_all ? "ON" : "OFF");
    }
#endif

    switch (menu_update(m, &app->input, dt)) {
    case MENU_EVENT_MOVED:
        app_ui_sound(app, SFX_MENU_MOVE);
        break;
    case MENU_EVENT_LEFT:
        if (m->selected == ITEM_DIFFICULTY) change_difficulty(app, -1);
        if (m->selected == ITEM_MODE)       change_mode(app, -1);
        if (m->selected == ITEM_SHIP)       change_ship(app, -1);
        break;
    case MENU_EVENT_RIGHT:
        if (m->selected == ITEM_DIFFICULTY) change_difficulty(app, +1);
        if (m->selected == ITEM_MODE)       change_mode(app, +1);
        if (m->selected == ITEM_SHIP)       change_ship(app, +1);
        break;
    case MENU_EVENT_CONFIRM:
        switch (m->selected) {
        case ITEM_START:
            if (!app_ship_unlocked(app, (ShipType)app->save.settings.ship)) {
                app_ui_sound(app, SFX_DENIED);   /* M11: that ship is still locked */
                m->selected = ITEM_SHIP;          /* show why */
                break;
            }
            app_ui_sound(app, SFX_MENU_SELECT);
            app_save(app);   /* remember the chosen mode and difficulty */
            app_start_game(app);
            state_reset(app, STATE_PLAY);
            return;
        case ITEM_MODE:
            change_mode(app, +1);
            break;
        case ITEM_DIFFICULTY:
            change_difficulty(app, +1);
            break;
        case ITEM_SHIP:
            change_ship(app, +1);
            break;
        case ITEM_SETTINGS:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_SETTINGS);
            return;
        case ITEM_HELP:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_HELP);
            break;
        case ITEM_ACHIEVEMENTS:
            app_ui_sound(app, SFX_MENU_SELECT);
            state_push(app, STATE_ACHIEVEMENTS);
            return;
        case ITEM_QUIT:
            app_quit(app);
            return;
        }
        break;
    case MENU_EVENT_BACK:
        /* Back jumps to QUIT; back again (or confirm) quits. */
        if (m->selected == ITEM_QUIT) {
            app_quit(app);
        } else {
            m->selected = ITEM_QUIT;
            app_ui_sound(app, SFX_MENU_MOVE);
        }
        break;
    case MENU_EVENT_NONE:
        break;
    }
}

/* M11: the chosen ship to the right of the menu: its hull, a line about
 * it and its numbers, or (locked) how to unlock it. */
static void draw_ship_preview(App *app, ShipType ship, bool open)
{
    Renderer *r = &app->renderer;
    const ShipDef *def = ship_def(ship);
    const float x = 1660.0f, y = 560.0f;
    if (open && ship == SHIP_VANGUARD && art_get(&app->art, ART_SHIP) != NULL) {
        player_draw_icon(r, &app->art, ship, vec2(x, y), 1.4f);
    } else {
        ship_draw_hull(r, ship, vec2(x, y), 1.4f, open ? 1.0f : 0.3f);
    }
    font_draw_text(r, def->name, vec2(x, y + 70.0f), 30.0f, FONT_ALIGN_CENTER, open ? def->color : HINT_COLOR);
    if (!open) {
        font_draw_text(r, "LOCKED", vec2(x, y - 80.0f), 24.0f, FONT_ALIGN_CENTER, HINT_COLOR);
        font_draw_text(r, def->unlock_text, vec2(x, y + 112.0f), 18.0f, FONT_ALIGN_CENTER, SUB_COLOR);
        return;
    }
    font_draw_text(r, def->about, vec2(x, y + 112.0f), 16.0f, FONT_ALIGN_CENTER, SUB_COLOR);
    char line[48];
    snprintf(line, sizeof line, "SPEED %d%%  GUN %d%%", (int)(def->speed * 100.0f + 0.5f),
             (int)(100.0f / def->cooldown + 0.5f));
    font_draw_text(r, line, vec2(x, y + 142.0f), 18.0f, FONT_ALIGN_CENTER, HINT_COLOR);
}

static void title_draw(App *app, float alpha)
{
    (void)alpha;   /* nothing on the title screen is interpolated */
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;

    world_draw_backdrop(r, &app->art, app->ui_ticks);

    font_draw_text(r, "NEON BULWARK", vec2(cx, 115.0f), 130.0f, FONT_ALIGN_CENTER,
                   color_scale(TITLE_COLOR, 1.3f));
    float w = font_text_width("NEON BULWARK", 130.0f) * 0.5f;
    neon_line(r, vec2(cx - w, 285.0f), vec2(cx + w, 285.0f), 3.0f, TITLE_COLOR);
    font_draw_text(r, "HOLD THE LINE", vec2(cx, 308.0f), 28.0f, FONT_ALIGN_CENTER, SUB_COLOR);

    const Difficulty d = (Difficulty)app->save.settings.difficulty;
    const GameMode mode = (GameMode)app->save.settings.mode;
    char mode_text[32];
    snprintf(mode_text, sizeof mode_text, "< %s >", game_mode_name(mode));
    char diff_text[32];
    snprintf(diff_text, sizeof diff_text, "< %s >", difficulty_profile(d)->name);

    const ShipType ship = (ShipType)app->save.settings.ship;
    const bool ship_open = app_ship_unlocked(app, ship);
    char ship_text[40];
    snprintf(ship_text, sizeof ship_text, "< %s >", ship_def(ship)->name);   /* "LOCKED" is in the preview */

    char ach_text[24];
    snprintf(ach_text, sizeof ach_text, "%d/%d", achievements_unlocked_count(&app->achievements),
             app->achievements.count);

    /* One view per item, in ITEM_ order. NULL value = a plain centred item. */
    const MenuItemView items[ITEM_COUNT] = {
        [ITEM_START]      = { .label = "START GAME" },
        [ITEM_MODE]       = { .label = "MODE", .value = mode_text },
        [ITEM_DIFFICULTY] = { .label = "DIFFICULTY", .value = diff_text },
        [ITEM_SHIP]       = { .label = "SHIP", .value = ship_text },
        [ITEM_HELP]       = { .label = "HOW TO PLAY" },
        [ITEM_SETTINGS]   = { .label = "SETTINGS" },
        [ITEM_ACHIEVEMENTS] = { .label = "ACHIEVEMENTS", .value = ach_text },
        [ITEM_QUIT]       = { .label = "QUIT" },
    };
    /* 7 rows of 74 units (M10 added HOW TO PLAY): the title moved up 35 and
     * the menu starts at 400, so the last row ends near 885, clear of the
     * hi-score line (930), and the first sits clear of the subtitle. */
    menu_draw(&app->title_menu, r, items, 400.0f, 860.0f, app->ui_time);
    draw_ship_preview(app, ship, ship_open);

    char hi_text[64];
    snprintf(hi_text, sizeof hi_text, "HI SCORE %s %s  %07d", game_mode_name(mode),
             difficulty_profile(d)->name, app->save.hi_scores[mode][d]);
    font_draw_text(r, hi_text, vec2(cx, 930.0f), 30.0f, FONT_ALIGN_CENTER, SUB_COLOR);

    font_draw_text(r, "ARROWS: CHOOSE   SPACE / ENTER: OK   ESC: BACK", vec2(cx, 1010.0f), 22.0f,
                   FONT_ALIGN_CENTER, HINT_COLOR);
    if (app->dev_unlock_all) {
        font_draw_text(r, "DEV: ALL SHIPS UNLOCKED", vec2(cx, 1048.0f), 18.0f, FONT_ALIGN_CENTER, (Color){ 1.0f, 0.45f, 0.15f, 1.0f });
    }
}

/* The state's definition: its name, and pointers to its three functions.
 * Writing a function's name without () gives its address. */
const StateDef STATE_DEF_TITLE = {
    .name    = "title",
    .overlay = false,
    .enter   = title_enter,
    .update  = title_update,
    .draw    = title_draw,
};
