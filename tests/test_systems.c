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
#include "systems/scores.h"   /* M13 */
#include "ui/menu.h"
#include "core/paths.h"
#include "render/texture.h"   /* texture_decode (M12: no GPU needed) */
#include "game/art.h"
#include "game/tuning.h"
#include "systems/kvfile.h"
#include "test_common.h"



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
            if (a->legacy_hi_scores[m][d] != b->legacy_hi_scores[m][d]) return false;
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

    char text[2048];
    size_t len = save_format(&a, text, sizeof text);
    CHECK(len > 0 && len == strlen(text));

    save_defaults(&b);
    save_parse(&b, text);
    CHECK(saves_equal(&a, &b));
    /* M13: hi-scores are no longer written (scores.cfg has the tables). */
    CHECK(strstr(text, "hiscore") == NULL);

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
    CHECK(d.legacy_hi_scores[MODE_CLASSIC][DIFFICULTY_EASY] == 0);
    CHECK(d.legacy_hi_scores[MODE_CLASSIC][DIFFICULTY_NORMAL] == 77);   /* old key names = Classic */
    CHECK(d.legacy_hi_scores[MODE_ENDLESS][DIFFICULTY_HARD] == 31);
    CHECK(d.legacy_hi_scores[MODE_ENDLESS][DIFFICULTY_NORMAL] == 0);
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

/* M13: the top-10 tables. */
static ScoreEntry entry(int score, int wave, const char *initials)
{
    ScoreEntry e = { .score = score, .wave = wave, .ship = 1 };
    SDL_snprintf(e.initials, sizeof e.initials, "%s", initials);
    return e;
}

static bool tables_equal(const Scores *a, const Scores *b)
{
    if (a->daily_date != b->daily_date || strcmp(a->last_initials, b->last_initials) != 0) return false;
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            const ScoreTable *x = &a->tables[m][d], *y = &b->tables[m][d];
            if (x->count != y->count) return false;
            for (int i = 0; i < x->count; i++) {
                const ScoreEntry *p = &x->entries[i], *q = &y->entries[i];
                if (p->score != q->score || p->wave != q->wave || p->ship != q->ship ||
                    strcmp(p->initials, q->initials) != 0) return false;
            }
        }
    }
    return true;
}

static void test_scores(void)
{
    static Scores s;   /* static: ~2 KB, kept off the stack like the other big test structs */
    scores_clear(&s);
    CHECK(strcmp(s.last_initials, "AAA") == 0);
    CHECK(scores_best(&s, MODE_CLASSIC, DIFFICULTY_NORMAL) == 0);
    CHECK(scores_rank(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, 10) == 0);   /* an empty table takes anything... */
    CHECK(scores_rank(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, 0) == -1);   /* ...but not nothing */

    /* Twelve scores in a jumbled order: the table keeps the best ten, sorted. */
    const int order[12] = { 500, 1200, 300, 900, 50, 2000, 700, 1100, 400, 800, 1500, 100 };
    for (int i = 0; i < 12; i++) {
        ScoreEntry e = entry(order[i], i + 1, "abc");
        scores_insert(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, &e);
    }
    const ScoreTable *t = scores_table(&s, MODE_CLASSIC, DIFFICULTY_NORMAL);
    CHECK(t->count == SCORES_TOP);
    CHECK(t->entries[0].score == 2000 && t->entries[SCORES_TOP - 1].score == 300);
    for (int i = 1; i < t->count; i++) CHECK(t->entries[i - 1].score >= t->entries[i].score);
    CHECK(strcmp(t->entries[0].initials, "ABC") == 0);   /* cleaned to upper case */
    CHECK(t->entries[0].wave == 6 && t->entries[0].ship == 1);
    CHECK(scores_rank(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, 300) == -1);   /* a tie with the last doesn't get in */
    CHECK(scores_rank(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, 301) == 9);
    CHECK(scores_rank(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, 99999) == 0);
    /* A tie goes BELOW the score already there. */
    ScoreEntry tie = entry(1200, 3, "NEW");
    CHECK(scores_insert(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, &tie) == 3);   /* 2000, 1500, 1200 (old), then this */
    CHECK(strcmp(t->entries[2].initials, "ABC") == 0 && strcmp(t->entries[3].initials, "NEW") == 0);
    CHECK(t->entries[SCORES_TOP - 1].score == 400);   /* 300 fell off the end */
    ScoreEntry low = entry(10, 1, "LOW");
    CHECK(scores_insert(&s, MODE_CLASSIC, DIFFICULTY_NORMAL, &low) == -1);
    /* Other tables are untouched. */
    CHECK(scores_table(&s, MODE_CLASSIC, DIFFICULTY_HARD)->count == 0);
    CHECK(scores_table(&s, MODE_ENDLESS, DIFFICULTY_NORMAL)->count == 0);

    /* Initials are always three valid letters. */
    char name[SCORES_INITIALS + 1] = "a";
    scores_clean_initials(name);
    CHECK(strcmp(name, "A..") == 0);
    char bad[SCORES_INITIALS + 1] = { 'x', '$', '7', '\0' };
    scores_clean_initials(bad);
    CHECK(strcmp(bad, "X.7") == 0);

    /* A new day empties only the Daily tables. */
    ScoreEntry daily = entry(4242, 9, "DAY");
    scores_set_today(&s, scores_date(2026, 11, 26));
    scores_insert(&s, MODE_DAILY, DIFFICULTY_HARD, &daily);
    CHECK(!scores_set_today(&s, 20261126));   /* same day: kept */
    CHECK(scores_best(&s, MODE_DAILY, DIFFICULTY_HARD) == 4242);
    CHECK(scores_set_today(&s, 20261127));
    CHECK(scores_table(&s, MODE_DAILY, DIFFICULTY_HARD)->count == 0);
    CHECK(scores_best(&s, MODE_CLASSIC, DIFFICULTY_NORMAL) == 2000);
    scores_insert(&s, MODE_DAILY, DIFFICULTY_HARD, &daily);
    SDL_snprintf(s.last_initials, sizeof s.last_initials, "ZED");

    /* Round trip through text. */
    char text[8192];
    size_t len = scores_format(&s, text, sizeof text);
    CHECK(len > 0 && len == strlen(text));
    static Scores b;
    scores_clear(&b);
    scores_parse(&b, text);
    CHECK(tables_equal(&s, &b));
    char tiny[32];
    CHECK(scores_format(&s, tiny, sizeof tiny) == 0);   /* too small: fails cleanly */

    /* Tolerant: junk is skipped, an unsorted file is sorted, at most ten a
     * table, bad initials cleaned, unknown tables ignored. */
    scores_clear(&b);
    scores_parse(&b, "rubbish\nclassic_easy_1 = 100 2 AAA 0\nclassic_easy_2 = 900 5 b@b 1\n"
                     "classic_easy_3 = -5 1 NEG 0\nclassic_easy_4 = notanumber\nbonus_easy_1 = 5 5 BON 0\n"
                     "endless_insane_1 = 77\ninitials = q\ndaily_date = 20261126\n");
    const ScoreTable *e = scores_table(&b, MODE_CLASSIC, DIFFICULTY_EASY);
    CHECK(e->count == 2 && e->entries[0].score == 900 && strcmp(e->entries[0].initials, "B.B") == 0);
    CHECK(scores_table(&b, MODE_ENDLESS, DIFFICULTY_INSANE)->count == 0);   /* no wave: not a full entry */
    CHECK(strcmp(b.last_initials, "Q..") == 0 && b.daily_date == 20261126);
    scores_clear(&b);
    char many[2048] = "";
    for (int i = 0; i < 15; i++) {
        char line[64];
        SDL_snprintf(line, sizeof line, "endless_hard_%d = %d 3 ABC 0\n", i + 1, 100 + i);
        SDL_strlcat(many, line, sizeof many);
    }
    scores_parse(&b, many);
    CHECK(scores_table(&b, MODE_ENDLESS, DIFFICULTY_HARD)->count == SCORES_TOP);

    /* A real file, next to the test binary (never the player's). */
    char path[1024];
    if (!asset_path(path, sizeof path, "test_scores.cfg")) {
        CHECK(false);
        return;
    }
    SDL_RemovePath(path);
    CHECK(!scores_read_file(&b, path));   /* missing: empty tables */
    CHECK(scores_table(&b, MODE_CLASSIC, DIFFICULTY_NORMAL)->count == 0);
    s.dirty = true;
    CHECK(scores_write_file(&s, path) && !s.dirty);
    CHECK(scores_read_file(&b, path));
    CHECK(tables_equal(&s, &b));
    SDL_RemovePath(path);
}

/* M14 review fixes: (1) FIRE, USE, the slots and PAUSE can't take a key or
 * button the menu's directions use (FIRE on Up would confirm instead of
 * moving); MOVE may share them (the arrows move both). (2) The score file
 * keeps the BEST 10 lines in any order, and out-of-range numbers are safe. */
static void test_review_fixes(void)
{
    Input in;
    input_init(&in);
    CHECK(!input_bind_key(&in, ACTION_FIRE, 1, SDL_SCANCODE_UP));
    CHECK(!input_bind_key(&in, ACTION_MENU, 1, SDL_SCANCODE_S));
    CHECK(!input_bind_button(&in, ACTION_USE, 1, SDL_GAMEPAD_BUTTON_DPAD_UP));
    CHECK(input_bind_key(&in, ACTION_MOVE_LEFT, 1, SDL_SCANCODE_UP));
    CHECK(input_bind_key(&in, ACTION_FIRE, 1, SDL_SCANCODE_K));
    CHECK(input_bind_button(&in, ACTION_USE, 1, SDL_GAMEPAD_BUTTON_SOUTH));   /* sharing CONFIRM's button is fine */
    input_shutdown(&in);

    static Scores s;
    scores_clear(&s);
    char text[2048] = "";
    for (int k = 1; k <= 12; k++) {   /* 12 lines, worst first: only the best 10 survive */
        char line[96];
        SDL_snprintf(line, sizeof line, "classic_normal_%d = %d %d ABC 0\n", k, k * 100, k);
        SDL_strlcat(text, line, sizeof text);
    }
    SDL_strlcat(text, "endless_hard_1 = 99999999999999999999 -5 ZZZZZZ 7\n", sizeof text);
    SDL_strlcat(text, "endless_hard_2 = nonsense\n", sizeof text);
    scores_parse(&s, text);
    const ScoreTable *t = scores_table(&s, MODE_CLASSIC, DIFFICULTY_NORMAL);
    CHECK(t->count == SCORES_TOP && t->entries[0].score == 1200 && t->entries[SCORES_TOP - 1].score == 300);
    const ScoreTable *h = scores_table(&s, MODE_ENDLESS, DIFFICULTY_HARD);
    CHECK(h->count == 1 && h->entries[0].score == 999999999 && h->entries[0].wave == 0);
}

/* M15: the tuning table. Every number has a unique name, a range that
 * holds its baked value, and starts at that value; the file reader sets,
 * clamps and ignores as documented, and tuning_reset puts it all back. */
static void test_tuning(void)
{
    int numbers = 0;
    for (int k = 0; k < tuning_count(); k++) {
        const TuneInfo *i = tuning_info(k);
        CHECK(i != NULL && i->key != NULL);
        if (i->type == TUNE_SECTION) continue;
        numbers++;
        CHECK(i->doc != NULL && i->doc[0] != '\0');   /* every number says what it means */
        CHECK(i->lo <= i->hi);
        CHECK(i->count >= 1 && i->count <= TUNING_MAX_COLS);
        for (int c = 0; c < i->count; c++) {   /* M16: per-type entries have a value per column */
            double v = (i->type == TUNE_FLOAT) ? (double)((const float *)((const char *)&tune + i->offset))[c]
                                               : (double)((const int *)((const char *)&tune + i->offset))[c];
            CHECK(v >= i->lo && v <= i->hi);
        }
        for (int j = k + 1; j < tuning_count(); j++) CHECK(SDL_strcmp(i->key, tuning_info(j)->key) != 0);
    }
    CHECK(numbers > 100 && tuning_is_baked(&tune));

    static Tuning t;
    tuning_reset(&t);
    int set = tuning_parse(&t, "player_speed = 1200\nno_such_number = 5\nboss_core_damage = 999999\nwave_intro_time = fast\n");
    CHECK(set == 2 && t.player_speed == 1200.0f && !tuning_is_baked(&t));
    for (int k = 0; k < tuning_count(); k++) {
        if (SDL_strcmp(tuning_info(k)->key, "boss_core_damage") == 0) CHECK(t.boss_core_damage == (int)tuning_info(k)->hi);   /* clamped to its max */
    }
    CHECK(t.wave_intro_time == tune.wave_intro_time);                                       /* not a number: unchanged */
    tuning_reset(&t);
    CHECK(tuning_is_baked(&t));
}

/* Review N-01: old saves are copied into an EMPTY new folder, and never
 * over anything already there. Scratch folders next to the test. */
static void test_save_migration(void)
{
    const char *old_dir = "migrate_old/", *new_dir = "migrate_new/";
    SDL_CreateDirectory("migrate_old");
    SDL_CreateDirectory("migrate_new");
    SDL_RemovePath("migrate_new/save.cfg");
    SDL_RemovePath("migrate_new/stats.cfg");
    CHECK(SDL_SaveFile("migrate_old/save.cfg", "volume = 3\n", 11));
    CHECK(SDL_SaveFile("migrate_old/stats.cfg", "kills = 9\n", 10));
    CHECK(kv_migrate_folder(old_dir, new_dir) == 2);   /* both copied */
    size_t len = 0;
    char *copy = SDL_LoadFile("migrate_new/save.cfg", &len);
    CHECK(copy != NULL && len == 11 && SDL_memcmp(copy, "volume = 3\n", 11) == 0);
    SDL_free(copy);
    CHECK(SDL_SaveFile("migrate_old/save.cfg", "volume = 7\n", 11));
    CHECK(kv_migrate_folder(old_dir, new_dir) == 0);   /* the new folder has saves now: nothing copied */
    copy = SDL_LoadFile("migrate_new/save.cfg", &len);
    CHECK(copy != NULL && SDL_memcmp(copy, "volume = 3\n", 11) == 0);   /* not overwritten */
    SDL_free(copy);
    const char *files[] = { "migrate_old/save.cfg", "migrate_old/stats.cfg", "migrate_new/save.cfg", "migrate_new/stats.cfg" };
    for (int i = 0; i < 4; i++) SDL_RemovePath(files[i]);
    SDL_RemovePath("migrate_old");
    SDL_RemovePath("migrate_new");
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
    test_scores();

    test_review_fixes();
    test_tuning();
    test_save_migration();
    return test_finish();
}
