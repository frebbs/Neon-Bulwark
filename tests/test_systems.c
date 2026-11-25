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
        x->master_volume != y->master_volume || x->music_volume != y->music_volume) {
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
    in.move_x = 1.0f;
    CHECK(menu_update(&m, &in, dt) == MENU_EVENT_RIGHT);
    CHECK(m.selected == 0);
}

int main(void)
{
    printf("test_systems\n");
    test_save_round_trip();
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
