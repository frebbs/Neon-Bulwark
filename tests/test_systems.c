/* =============================================================================
 * tests/test_systems.c: save file format and menu navigation (no window)
 *
 * The save code is tested on strings in memory (save_parse / save_format),
 * plus one real write + read in a temporary file next to the test binary,
 * so the tests never touch the player's own save file.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "systems/save.h"
#include "ui/menu.h"
#include "core/paths.h"
#include "render/texture.h"   /* texture_decode (M12: no GPU needed) */
#include "game/art.h"

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                  \
        }                                                                  \
    } while (0)

/* Two SaveData are equal if every field is. (memcmp would also compare
 * padding bytes between fields, which may hold anything.) */
static bool saves_equal(const SaveData *a, const SaveData *b)
{
    const Settings *x = &a->settings, *y = &b->settings;
    if (x->difficulty != y->difficulty || x->mode != y->mode || x->sprites != y->sprites ||
        x->background != y->background || x->bloom != y->bloom || x->crt != y->crt ||
        x->fullscreen != y->fullscreen || x->shake != y->shake ||
        x->master_volume != y->master_volume || x->music_volume != y->music_volume ||
        x->reduce_flashing != y->reduce_flashing || x->colour_aid != y->colour_aid ||
        x->game_speed != y->game_speed || x->autofire != y->autofire || x->hud_large != y->hud_large ||
        x->render_native != y->render_native) {
        return false;
    }
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            if (a->hi_scores[m][d] != b->hi_scores[m][d]) return false;
        }
    }
    return true;
}

static void test_save_round_trip(void)
{
    SaveData a, b;
    save_defaults(&a);
    a.settings.difficulty    = DIFFICULTY_INSANE;
    a.settings.sprites       = false;
    a.settings.crt           = true;
    a.settings.shake         = 1;
    a.settings.music_volume  = 0;
    a.settings.mode          = MODE_ENDLESS;
    a.settings.reduce_flashing = true;   /* M10 accessibility */
    a.settings.colour_aid    = true;
    a.settings.game_speed    = 2;
    a.settings.autofire      = true;
    a.settings.hud_large     = true;
    a.settings.render_native = true;   /* M11 */
    a.hi_scores[MODE_CLASSIC][DIFFICULTY_HARD] = 123456;
    a.hi_scores[MODE_ENDLESS][DIFFICULTY_HARD] = 654321;
    a.hi_scores[MODE_DAILY][DIFFICULTY_EASY]   = 42;

    char text[2048];
    size_t len = save_format(&a, text, sizeof text);
    CHECK(len > 0 && len == strlen(text));

    save_defaults(&b);
    save_parse(&b, text);
    CHECK(saves_equal(&a, &b));

    /* A buffer that's too small fails cleanly instead of overflowing. */
    char tiny[16];
    CHECK(save_format(&a, tiny, sizeof tiny) == 0);
}

static void test_save_tolerant(void)
{
    SaveData d, defaults;
    save_defaults(&defaults);
    save_defaults(&d);

    /* Garbage, unknown keys, junk values, missing '=', Windows line ends:
     * none of it may change anything or crash. */
    save_parse(&d, "rubbish\n=\n = 5\nunknown_key = 3\nbloom = maybe\nmusic_volume = 7x\n"
                   "# music_volume = 1\n\n\r\n");
    CHECK(saves_equal(&d, &defaults));

    /* Out-of-range values are clamped; spaces and CRLF are fine. */
    save_parse(&d, "  master_volume   =   99  \r\nshake=-3\ndifficulty = 42\n"
                   "hiscore_easy = -50\nhiscore_normal = 77\nsprites = 5\n"
                   "mode = 9\nhiscore_endless_hard = 31\n");
    CHECK(d.settings.master_volume == SAVE_VOLUME_STEPS);
    CHECK(d.settings.shake == 0);
    CHECK(d.settings.difficulty == DIFFICULTY_COUNT - 1);
    CHECK(d.hi_scores[MODE_CLASSIC][DIFFICULTY_EASY] == 0);
    CHECK(d.hi_scores[MODE_CLASSIC][DIFFICULTY_NORMAL] == 77);   /* old key names = Classic */
    CHECK(d.hi_scores[MODE_ENDLESS][DIFFICULTY_HARD] == 31);
    CHECK(d.hi_scores[MODE_ENDLESS][DIFFICULTY_NORMAL] == 0);
    CHECK(d.settings.mode == MODE_COUNT - 1);
    CHECK(d.settings.sprites == true);
    /* A last line without '\n' is still read. */
    save_parse(&d, "crt = 1");
    CHECK(d.settings.crt == true);

    /* Accessibility (M10): off by default, the speed step clamped. */
    CHECK(!defaults.settings.reduce_flashing && !defaults.settings.colour_aid && !defaults.settings.autofire &&
          !defaults.settings.hud_large && defaults.settings.game_speed == 0);
    save_parse(&d, "game_speed = 9\nautofire = 1\n");
    CHECK(d.settings.game_speed == SAVE_SPEED_STEPS - 1);
    CHECK(d.settings.autofire);
    save_parse(&d, "game_speed = -1\n");
    CHECK(d.settings.game_speed == 0);
    CHECK(save_speed_percent(0) == 100 && save_speed_percent(1) == 85 && save_speed_percent(2) == 70);
    CHECK(save_speed_percent(99) == 70 && save_speed_percent(-5) == 100);   /* clamped, never out of the table */
}

static void test_save_file(void)
{
    char path[1024];
    if (!asset_path(path, sizeof path, "test_save.cfg")) {   /* no usable path: stop this test cleanly */
        CHECK(false);
        return;
    }
    SDL_RemovePath(path);   /* left over from an earlier run? */

    SaveData loaded;
    CHECK(!save_read_file(&loaded, path));   /* missing file = defaults, returns false */
    SaveData defaults;
    save_defaults(&defaults);
    CHECK(saves_equal(&loaded, &defaults));

    SaveData a;
    save_defaults(&a);
    a.settings.fullscreen = true;
    a.hi_scores[MODE_CLASSIC][DIFFICULTY_INSANE] = 4242;
    CHECK(save_write_file(&a, path));
    CHECK(save_read_file(&loaded, path));
    CHECK(saves_equal(&a, &loaded));

    SDL_RemovePath(path);
}

/* Fakes one tick of menu input. */
static void menu_input(Input *in, float move_y, Action press)
{
    memset(in, 0, sizeof *in);
    in->move_y = move_y;
    if (press != ACTION_COUNT) {
        in->pressed[press] = true;
        in->down[press]    = true;
    }
}

static void test_menu(void)
{
    const float dt = 1.0f / 60.0f;
    Menu m;
    Input in;
    menu_init(&m, 3, 0);

    /* Up from the first item wraps to the last. */
    menu_input(&in, -1.0f, ACTION_COUNT);
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_MOVED);
    CHECK(m.selected == 2);

    /* Holding: no repeat before the delay (0.35 s), then repeats. */
    int moves = 0;
    for (int t = 0; t < 18; t++) {   /* 0.3 s */
        if (menu_update(&m, &in, dt) == MENU_EVENT_MOVED) moves++;
    }
    CHECK(moves == 0);
    for (int t = 0; t < 30; t++) {   /* another 0.5 s: ~5 repeats at 0.09 s */
        if (menu_update(&m, &in, dt) == MENU_EVENT_MOVED) moves++;
    }
    CHECK(moves >= 4 && moves <= 7);

    /* Release, then down: wraps forward too. */
    menu_init(&m, 3, 2);
    menu_input(&in, 0.0f, ACTION_COUNT);
    menu_update(&m, &in, dt);
    menu_input(&in, 1.0f, ACTION_COUNT);
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_MOVED);
    CHECK(m.selected == 0);

    /* Confirm (FIRE or Enter) and back (Esc / Start). */
    menu_input(&in, 0.0f, ACTION_FIRE);
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_CONFIRM);
    menu_input(&in, 0.0f, ACTION_CONFIRM);
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_CONFIRM);
    menu_input(&in, 0.0f, ACTION_MENU);
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_BACK);

    /* Left / right report events without moving the selection. */
    menu_input(&in, 0.0f, ACTION_COUNT);
    menu_update(&m, &in, dt);
    in.menu_x = 1.0f;   /* menus read the fixed menu keys (M10), not the rebindable move keys */
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_RIGHT);
    CHECK(m.selected == 0);
}

/* M10 key rebinding: the rules, the save round trip, and a real key event. */
static void test_key_bindings(void)
{
    Input in;
    input_init(&in);
    CHECK(in.keys[ACTION_FIRE][0] == SDL_SCANCODE_SPACE && in.keys[ACTION_USE][1] == SDL_SCANCODE_X);

    /* X moves from USE to FIRE: a key does one thing. */
    CHECK(input_bind_key(&in, ACTION_FIRE, 1, SDL_SCANCODE_X));
    CHECK(in.keys[ACTION_FIRE][1] == SDL_SCANCODE_X && in.keys[ACTION_USE][1] == SDL_SCANCODE_UNKNOWN);
    /* Menu keys can't be bound, and menu actions can't be rebound. */
    CHECK(!input_bind_key(&in, ACTION_FIRE, 0, SDL_SCANCODE_ESCAPE));
    CHECK(!input_bind_key(&in, ACTION_FIRE, 0, SDL_SCANCODE_RETURN));
    CHECK(!input_bind_key(&in, ACTION_UP, 0, SDL_SCANCODE_J));
    CHECK(!input_bind_key(&in, ACTION_FIRE, 2, SDL_SCANCODE_J));   /* no third slot */
    CHECK(in.keys[ACTION_FIRE][0] == SDL_SCANCODE_SPACE);
    /* Rebinding move never touches the menu keys (arrows stay menu left/right). */
    CHECK(input_bind_key(&in, ACTION_MOVE_LEFT, 0, SDL_SCANCODE_J));
    CHECK(in.keys[ACTION_MENU_LEFT][0] == SDL_SCANCODE_LEFT);
    /* 0 empties a slot. */
    CHECK(input_bind_key(&in, ACTION_MOVE_LEFT, 1, SDL_SCANCODE_UNKNOWN) && in.keys[ACTION_MOVE_LEFT][1] == 0);

    /* A real key-down event: J now means MOVE LEFT, the old Left arrow doesn't. */
    SDL_Event ev;
    SDL_zero(ev);
    ev.type = SDL_EVENT_KEY_DOWN;
    ev.key.scancode = SDL_SCANCODE_J;
    input_handle_event(&in, &ev);
    CHECK(in.latched[ACTION_MOVE_LEFT] && in.last_key == SDL_SCANCODE_J);
    CHECK(input_take_key(&in) == SDL_SCANCODE_J && input_take_key(&in) == SDL_SCANCODE_UNKNOWN);
    SDL_zero(in.latched);
    ev.key.scancode = SDL_SCANCODE_LEFT;
    input_handle_event(&in, &ev);
    CHECK(!in.latched[ACTION_MOVE_LEFT] && in.latched[ACTION_MENU_LEFT]);

    input_reset_keys(&in);
    CHECK(in.keys[ACTION_MOVE_LEFT][0] == SDL_SCANCODE_LEFT && in.keys[ACTION_USE][1] == SDL_SCANCODE_X);

    /* Saved and loaded: defaults, a change, an empty slot, a bad value. */
    SaveData a, b;
    save_defaults(&a);
    CHECK(a.settings.keys[ACTION_FIRE][0] == SDL_SCANCODE_SPACE);
    a.settings.keys[ACTION_FIRE][0] = SDL_SCANCODE_J;
    a.settings.keys[ACTION_USE][1]  = 0;
    char text[4096];
    CHECK(save_format(&a, text, sizeof text) > 0);
    CHECK(SDL_strstr(text, "key_fire_1 = 13") != NULL);   /* SDL_SCANCODE_J is 13 */
    save_defaults(&b);
    save_parse(&b, text);
    CHECK(b.settings.keys[ACTION_FIRE][0] == SDL_SCANCODE_J && b.settings.keys[ACTION_USE][1] == 0);
    CHECK(b.settings.keys[ACTION_MOVE_RIGHT][0] == SDL_SCANCODE_RIGHT);
    save_defaults(&b);
    save_parse(&b, "key_fire_1 = 41\nkey_fire_2 = 99999\nkey_up_1 = 13\n");   /* Esc, nonsense, not rebindable */
    CHECK(b.settings.keys[ACTION_FIRE][0] == SDL_SCANCODE_SPACE && b.settings.keys[ACTION_FIRE][1] == SDL_SCANCODE_Z);
    CHECK(b.settings.keys[ACTION_UP][0] == SDL_SCANCODE_UP);
}

/* M10 gamepad rebinding: the rules, the triggers as buttons, the file. */
static void test_pad_bindings(void)
{
    Input in;
    input_init(&in);
    CHECK(in.pads[ACTION_FIRE][0] == SDL_GAMEPAD_BUTTON_SOUTH && in.pads[ACTION_FIRE][1] == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    /* RT for fire; RB moves from fire's slot 2 to USE when bound there. */
    CHECK(input_bind_button(&in, ACTION_FIRE, 1, INPUT_PAD_RT) && in.pads[ACTION_FIRE][1] == INPUT_PAD_RT);
    CHECK(input_bind_button(&in, ACTION_USE, 0, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
    CHECK(input_bind_button(&in, ACTION_USE, 1, SDL_GAMEPAD_BUTTON_SOUTH));
    CHECK(in.pads[ACTION_FIRE][0] == INPUT_PAD_NONE);   /* A was fire's: taken away */
    /* B, Start and Guide stay with the menus; menu actions can't be rebound. */
    CHECK(!input_bind_button(&in, ACTION_FIRE, 0, SDL_GAMEPAD_BUTTON_EAST));
    CHECK(!input_bind_button(&in, ACTION_FIRE, 0, SDL_GAMEPAD_BUTTON_START));
    CHECK(!input_bind_button(&in, ACTION_FIRE, 0, SDL_GAMEPAD_BUTTON_GUIDE));
    CHECK(!input_bind_button(&in, ACTION_CONFIRM, 0, SDL_GAMEPAD_BUTTON_NORTH));
    CHECK(SDL_strcmp(input_button_name(INPUT_PAD_RT), "RT") == 0 && SDL_strcmp(input_button_name(INPUT_PAD_NONE), "-") == 0);

    /* A trigger pulled past half way is one fresh press; held, no more. */
    SDL_Event ev;
    SDL_zero(ev);
    ev.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    ev.gaxis.axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    ev.gaxis.value = 30000;
    input_handle_event(&in, &ev);
    CHECK(in.latched[ACTION_FIRE] && input_take_button(&in) == INPUT_PAD_RT);
    SDL_zero(in.latched);
    ev.gaxis.value = 31000;                      /* still held */
    input_handle_event(&in, &ev);
    CHECK(!in.latched[ACTION_FIRE] && input_take_button(&in) == INPUT_PAD_NONE);
    ev.gaxis.value = 0;                          /* released... */
    input_handle_event(&in, &ev);
    ev.gaxis.value = 30000;                      /* ...and pulled again */
    input_handle_event(&in, &ev);
    CHECK(in.latched[ACTION_FIRE]);
    /* A plain button event. */
    SDL_zero(in.latched);
    SDL_zero(ev);
    ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    ev.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    input_handle_event(&in, &ev);
    CHECK(in.latched[ACTION_USE] && !in.latched[ACTION_FIRE] && in.latched[ACTION_CONFIRM]);   /* A still confirms in menus */

    input_reset_buttons(&in);
    CHECK(in.pads[ACTION_FIRE][0] == SDL_GAMEPAD_BUTTON_SOUTH);

    /* Saved and loaded, -1 = empty, reserved buttons refused. */
    SaveData a, b;
    save_defaults(&a);
    a.settings.pads[ACTION_FIRE][1] = INPUT_PAD_RT;
    a.settings.pads[ACTION_USE][1]  = INPUT_PAD_NONE;
    char text[4096];
    CHECK(save_format(&a, text, sizeof text) > 0);
    save_defaults(&b);
    save_parse(&b, text);
    CHECK(b.settings.pads[ACTION_FIRE][1] == INPUT_PAD_RT && b.settings.pads[ACTION_USE][1] == INPUT_PAD_NONE);
    save_defaults(&b);
    char bad[64];
    SDL_snprintf(bad, sizeof bad, "pad_fire_1 = %d\npad_fire_2 = 999\n", (int)SDL_GAMEPAD_BUTTON_START);
    save_parse(&b, bad);
    CHECK(b.settings.pads[ACTION_FIRE][0] == SDL_GAMEPAD_BUTTON_SOUTH && b.settings.pads[ACTION_FIRE][1] == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
}

/* M12: every streamed background has a 1080p PNG and a 4K JPEG that
 * decode (on any thread, no GPU needed) to the right sizes, premultiplied
 * (opaque here: alpha 255 everywhere we look). */
static void test_background_files(void)
{
    static const char *const NAMES[] = { "nebula", "bg_01", "bg_02", "bg_03", "bg_04", "bg_05",
                                         "bg_06", "bg_07", "bg_08", "bg_09", "bg_10" };
    CHECK((int)(sizeof NAMES / sizeof NAMES[0]) == ART_BACKGROUND_COUNT);
    for (int i = 0; i < (int)(sizeof NAMES / sizeof NAMES[0]); i++) {
        char path[128];
        TexturePixels px;
        SDL_snprintf(path, sizeof path, "assets/backgrounds/%s.png", NAMES[i]);
        CHECK(texture_decode(&px, path) && px.width == 1920 && px.height == 1080);
        texture_pixels_free(&px);
        SDL_snprintf(path, sizeof path, "assets/backgrounds/4k/%s.jpg", NAMES[i]);
        CHECK(texture_decode(&px, path) && px.width == 3840 && px.height == 2160);
        if (px.pixels != NULL) CHECK(px.pixels[3] == 255 && px.pixels[(size_t)(3840 * 1000 + 2000) * 4 + 3] == 255);
        texture_pixels_free(&px);
        CHECK(px.pixels == NULL);
    }
    for (int id = 0; id < ART_COUNT; id++) {
        CHECK(art_is_background((ArtId)id) == (id >= ART_NEBULA && id <= ART_BG_10));
    }
    /* M12 planets: square RGBA cut-outs, 768 for 1080p and 1536 for 4K,
     * transparent in the corners (the cut-out worked). */
    static const char *const PLANETS[] = { "gas", "ice", "moon", "ocean", "red", "ringed", "violet" };
    CHECK((int)(sizeof PLANETS / sizeof PLANETS[0]) == ART_PLANET_COUNT);
    for (int i = 0; i < ART_PLANET_COUNT; i++) {
        char path[128];
        TexturePixels px;
        SDL_snprintf(path, sizeof path, "assets/space/%s.png", PLANETS[i]);
        CHECK(texture_decode(&px, path) && px.width == 768 && px.height == 768);
        if (px.pixels != NULL) CHECK(px.pixels[3] == 0 && px.pixels[(size_t)(768 * 384 + 384) * 4 + 3] > 200);   /* corner clear, centre solid */
        texture_pixels_free(&px);
        SDL_snprintf(path, sizeof path, "assets/space/4k/%s.png", PLANETS[i]);
        CHECK(texture_decode(&px, path) && px.width == 1536 && px.height == 1536);
        texture_pixels_free(&px);
        CHECK(art_is_streamed((ArtId)(ART_PLANET_GAS + i)) && !art_is_background((ArtId)(ART_PLANET_GAS + i)));
    }
}

int main(void)
{
    printf("test_systems\n");
    test_save_round_trip();
    test_background_files();
    test_key_bindings();
    test_pad_bindings();
    test_save_tolerant();
    test_save_file();
    test_menu();

    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
