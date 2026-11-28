/* =============================================================================
 * tests/test_bulwark.c: the game's side of what the engine tests in general
 *
 * The engine (Neon Kit) tests its save file, menus, score tables, event bus
 * and achievement rules itself, with this game's lists compiled in
 * (bulwark.systems, bulwark.achievements). This file checks what only the
 * game knows: its event sounds, its real data/achievements.txt, its
 * lifetime stats, its background and planet files, and that the things
 * players already have on disk still mean the same after the move to the
 * engine: the save folder, the names of the key bindings, the default keys,
 * and the achievements that open the ships.
 *
 * Everything here runs without a window or sound card.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "audio/sound_events.h"
#include "core/config.h"
#include "core/events.h"
#include "core/paths.h"
#include "game/art.h"
#include "game/game_info.h"
#include "game/pickup.h"   /* PickupType numbers, used by value filters in the data file */
#include "game/wavegen.h"  /* wavegen_daily_seed */
#include "game/world.h"
#include "render/texture.h"   /* texture_decode (no GPU needed) */
#include "states/howto.h"
#include "systems/achievements.h"
#include "systems/save.h"
#include "systems/stats.h"
#include "common.h"

/* A made-up event with a game snapshot (Normal, wave 1, 3 lives). */
static GameEvent ev(EventType type)
{
    return (GameEvent){ .type = type, .wave = 1, .lives = 3, .score = 0,
                        .difficulty = DIFFICULTY_NORMAL, .x = 960.0f };
}

/* The sounds that used to be requested by the rules still play. */
static void test_sound_mapping(void)
{
    SfxId id;
    float vol, pan;
    GameEvent e = ev(EVT_ENEMY_KILLED);
    e.x = 0.0f;
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_ENEMY_EXPLODE && pan == -1.0f);
    e = ev(EVT_SHOT_FIRED);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_PLAYER_SHOT && pan == 0.0f);
    e = ev(EVT_PLAYER_HIT);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_PLAYER_EXPLODE);
    e = ev(EVT_WAVE_STARTED);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_WAVE_START);
    e = ev(EVT_SCORE_CHANGED);
    CHECK(!sound_for_event(&e, &id, &vol, &pan));   /* silent */
    /* M7 events. */
    e = ev(EVT_ENEMY_CRASHED);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_ENEMY_EXPLODE);
    e = ev(EVT_BARRIER_HIT);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_BARRIER_HIT);
    e = ev(EVT_BARRIER_BROKEN);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_BARRIER_BREAK);
    e = ev(EVT_BLAST);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_BLAST);
    e = ev(EVT_BOMB_DROPPED);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_BOMB_DROP);
    e = ev(EVT_BOMB_SHOT);
    CHECK(sound_for_event(&e, &id, &vol, &pan) && id == SFX_BULLET_CLASH);
    e = ev(EVT_ENEMY_ESCAPED);
    CHECK(!sound_for_event(&e, &id, &vol, &pan));   /* silent: its blast or crash is heard */
}

/* The shipped data file must load completely: a typo there would silently
 * drop an achievement. */
static void test_real_data_file(void)
{
    char path[1024];
    if (!asset_path(path, sizeof path, "data/achievements.txt")) {   /* no usable path: stop this test cleanly */
        CHECK(false);
        return;
    }
    Achievements a;
    CHECK(achievements_load_defs(&a, path));
    CHECK(a.count == 48);   /* 19 + 14 for the M8/M9 content (M10) + 12 for M11 + 3 Daily (M13) */
    /* M13: the Daily ones count Daily games only. */
    {
        int first = achievements_find(&a, "daily_first"), hero = achievements_find(&a, "daily_hero");
        CHECK(first >= 0 && hero >= 0);
        if (first >= 0 && hero >= 0) {
            CHECK(a.defs[first].mode == MODE_DAILY && a.defs[achievements_find(&a, "first_blood")].mode == -1);
            GameEvent over = ev(EVT_GAME_OVER);
            over.mode = MODE_ENDLESS;
            achievements_on_event(&a, &over);
            CHECK(!a.unlocked[first]);
            over.mode = MODE_DAILY;
            achievements_on_event(&a, &over);
            CHECK(a.unlocked[first]);
            GameEvent cleared = ev(EVT_WAVE_CLEARED);
            cleared.mode = MODE_DAILY;
            cleared.wave = 9;
            achievements_on_event(&a, &cleared);
            CHECK(!a.unlocked[hero]);
            cleared.wave = 10;
            achievements_on_event(&a, &cleared);
            CHECK(a.unlocked[hero]);
        }
    }
    /* M12: every achievement has an icon; the rule and the overrides. */
    for (int i = 0; i < a.count; i++) CHECK(a.defs[i].icon >= 0 && a.defs[i].icon < ACH_ICON_COUNT);
    CHECK(a.defs[achievements_find(&a, "first_blood")].icon == ACH_ICON_KILL);
    CHECK(a.defs[achievements_find(&a, "untouchable")].icon == ACH_ICON_SKILL);
    CHECK(a.defs[achievements_find(&a, "insanity")].icon == ACH_ICON_HARD);
    CHECK(a.defs[achievements_find(&a, "warden_down")].icon == ACH_ICON_BOSS);
    CHECK(a.defs[achievements_find(&a, "rock_breaker")].icon == ACH_ICON_COSMOS);
    CHECK(a.defs[achievements_find(&a, "first_boss")].icon == ACH_ICON_SHIP);   /* named in the file */
    /* Every ship's unlock names a real achievement (a typo would lock it forever). */
    for (int s = 0; s < SHIP_COUNT; s++) {
        const char *id = ship_def((ShipType)s)->unlock_id;
        if (id != NULL) CHECK(achievements_find(&a, id) >= 0);
    }

    /* M11: the enemy numbers the file uses, and the bonus-stage filters. */
    CHECK(ENEMY_ESCORT == 9 && ENEMY_TELEPORTER == 10 && ENEMY_KAMIKAZE == 11 && ENEMY_ELITE == 12);
    {
        int giant = achievements_find(&a, "giant_slayer"), perfect = achievements_find(&a, "perfect_bonus");
        int sharp = achievements_find(&a, "sharp_eye");
        CHECK(giant >= 0 && perfect >= 0 && sharp >= 0);
        if (giant >= 0 && perfect >= 0 && sharp >= 0) {
            GameEvent kill = ev(EVT_ENEMY_KILLED);
            kill.value = ENEMY_KAMIKAZE;
            achievements_on_event(&a, &kill);
            CHECK(!a.unlocked[giant]);
            kill.value = ENEMY_ELITE;
            achievements_on_event(&a, &kill);
            CHECK(a.unlocked[giant]);
            GameEvent bonus = ev(EVT_BONUS_ENDED);
            bonus.value = 29;
            achievements_on_event(&a, &bonus);
            CHECK(!a.unlocked[sharp] && !a.unlocked[perfect]);
            bonus.value = 40;
            bonus.perfect = true;
            achievements_on_event(&a, &bonus);
            CHECK(a.unlocked[sharp] && a.unlocked[perfect]);
        }
    }
    for (int i = 0; i < a.count; i++) {
        CHECK(a.defs[i].desc[0] != '\0');
    }
    CHECK(achievements_find(&a, "first_blood") == 0);

    /* M10: the value filters. The data file names specials by number, so
     * check the numbers still mean what the file says (pickup.h order). */
    CHECK(PICKUP_BOMB == 5 && PICKUP_SLOWMO == 6);
    int kaboom = achievements_find(&a, "kaboom"), chain = achievements_find(&a, "chain_reaction");
    int gold = achievements_find(&a, "gold_rush");
    CHECK(kaboom >= 0 && chain >= 0 && gold >= 0);
    if (kaboom >= 0 && chain >= 0 && gold >= 0) {
        GameEvent use = ev(EVT_SPECIAL_USED);
        use.value = PICKUP_SHIELD;
        achievements_on_event(&a, &use);
        CHECK(!a.unlocked[kaboom]);                  /* a different special: no */
        use.value = PICKUP_BOMB;
        achievements_on_event(&a, &use);
        CHECK(a.unlocked[kaboom]);
        GameEvent combo = ev(EVT_COMBO_CHANGED);
        combo.value = 7;
        achievements_on_event(&a, &combo);
        CHECK(!a.unlocked[chain]);                   /* x7 isn't x8 */
        combo.value = 8;
        achievements_on_event(&a, &combo);
        CHECK(a.unlocked[chain]);
        GameEvent medal = ev(EVT_MEDAL_COLLECTED);
        medal.value = 1900;
        achievements_on_event(&a, &medal);
        CHECK(!a.unlocked[gold]);
        medal.value = 2000;
        achievements_on_event(&a, &medal);
        CHECK(a.unlocked[gold]);
    }

    /* "Bullet Ballet" is about enemy SHOTS: shooting Diver bombs (their own
     * event, EVT_BOMB_SHOT) must not count, a real shot clash must. */
    int ballet = achievements_find(&a, "bullet_ballet");
    CHECK(ballet >= 0);
    if (ballet >= 0) {
        GameEvent start = ev(EVT_GAME_STARTED), bomb = ev(EVT_BOMB_SHOT), clash = ev(EVT_SHOT_CLASH);
        achievements_on_event(&a, &start);
        for (int i = 0; i < 20; i++) achievements_on_event(&a, &bomb);
        CHECK(a.progress[ballet] == 0 && !a.unlocked[ballet]);
        achievements_on_event(&a, &clash);
        CHECK(a.progress[ballet] == 1);
    }

    /* Boss achievements: any win counts for WARDEN DOWN, UNBROKEN needs the
     * flawless flag, WARDEN HUNTER needs 3 wins in ONE game, IRON NERVE
     * needs Insane. */
    int down = achievements_find(&a, "warden_down"), unbroken = achievements_find(&a, "warden_unbroken");
    int hunter = achievements_find(&a, "warden_hunter"), nerve = achievements_find(&a, "iron_nerve");
    CHECK(down >= 0 && unbroken >= 0 && hunter >= 0 && nerve >= 0);
    if (down >= 0 && unbroken >= 0 && hunter >= 0 && nerve >= 0) {
        GameEvent start = ev(EVT_GAME_STARTED), win = ev(EVT_BOSS_DEFEATED);
        achievements_on_event(&a, &start);
        achievements_on_event(&a, &win);                  /* lost a life, Normal */
        CHECK(a.unlocked[down] && !a.unlocked[unbroken] && !a.unlocked[nerve]);
        achievements_on_event(&a, &win);
        achievements_on_event(&a, &start);                /* new game: hunter restarts */
        achievements_on_event(&a, &win);
        achievements_on_event(&a, &win);
        CHECK(!a.unlocked[hunter]);
        achievements_on_event(&a, &win);
        CHECK(a.unlocked[hunter]);
        win.flawless = true;
        achievements_on_event(&a, &win);
        CHECK(a.unlocked[unbroken] && !a.unlocked[nerve]);
        win.difficulty = DIFFICULTY_INSANE;
        achievements_on_event(&a, &win);
        CHECK(a.unlocked[nerve]);
    }
}

/* A headless bot game with the real definitions, dispatched through a
 * real bus: the easy ones must unlock, and every unlock is reported once. */
static void test_bot_session(void)
{
    char path[1024];
    if (!asset_path(path, sizeof path, "data/achievements.txt")) {   /* no usable path: stop this test cleanly */
        CHECK(false);
        return;
    }
    static Achievements a;   /* static: keep the ~6 KB off the stack */
    achievements_load_defs(&a, path);
    EventBus bus;
    event_bus_init(&bus);
    event_bus_subscribe(&bus, achievements_listener, &a);

    static World w;          /* the World is big (particles): static too */
    Input in;
    memset(&in, 0, sizeof in);
    /* The bot is simple (sweeps and taps fire). The test is about the
     * achievements' wiring, not the bot's skill, so the enemies hold their
     * fire and dives (M15 review: otherwise whether it survives wave 1
     * changed with every retune of the game's numbers). */
    GameSetup setup = { .mode = MODE_ENDLESS, .difficulty = DIFFICULTY_NORMAL, .seed = 2027 };
    world_start(&w, &setup);
    event_bus_dispatch(&bus, &w.events);

    int popped = 0;
    for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 300; t++) {
        for (int act = 0; act < ACTION_COUNT; act++) in.was_down[act] = in.down[act];
        in.down[ACTION_FIRE] = (t % 12) < 2;
        for (int act = 0; act < ACTION_COUNT; act++) in.pressed[act] = in.down[act] && !in.was_down[act];
        in.move_x = ((t / 150) % 2 == 0) ? 1.0f : -1.0f;

        w.enemy_fire_timer = 1000.0f;
        w.dive_timer       = 1000.0f;
        world_update(&w, &in, GAME_TICK_DT);
        event_bus_dispatch(&bus, &w.events);
        while (achievements_pop_unlocked(&a) >= 0) popped++;
    }
    CHECK(a.unlocked[achievements_find(&a, "first_blood")]);
    CHECK(a.unlocked[achievements_find(&a, "wave_1")]);
    CHECK(popped == achievements_unlocked_count(&a));
    CHECK(!a.unlocked[achievements_find(&a, "insanity")]);   /* this was Normal */
    printf("  bot session unlocked %d of %d\n", popped, a.count);
}

/* M10 lifetime stats: counting, bests, cheats ignored, time, text, file. */
static void test_stats(void)
{
    Stats s;
    stats_init(&s);
    GameEvent kill = ev(EVT_ENEMY_KILLED);
    for (int i = 0; i < 5; i++) stats_on_event(&s, &kill);
    GameEvent combo = ev(EVT_COMBO_CHANGED);
    combo.value = 6; stats_on_event(&s, &combo);
    combo.value = 3; stats_on_event(&s, &combo);   /* lower: the best stays */
    GameEvent cheat = ev(EVT_ENEMY_KILLED);
    cheat.cheated = true;
    stats_on_event(&s, &cheat);                    /* a cheated run never counts */
    CHECK(s.value[STAT_KILLS] == 5 && s.value[STAT_BEST_COMBO] == 6 && s.dirty);

    GameEvent shot = ev(EVT_SHOT_FIRED), miss = ev(EVT_SHOT_MISSED);
    for (int i = 0; i < 8; i++) stats_on_event(&s, &shot);
    for (int i = 0; i < 2; i++) stats_on_event(&s, &miss);
    CHECK(stats_accuracy(&s) == 75);

    for (int t = 0; t < 60 * 125; t++) stats_add_play_time(&s, 1.0f / 60.0f);   /* 125 s in ticks */
    CHECK(s.value[STAT_PLAY_SECONDS] >= 124 && s.value[STAT_PLAY_SECONDS] <= 125);
    s.value[STAT_PLAY_SECONDS] = 3725;
    char text[64];
    stats_value_text(&s, STAT_PLAY_SECONDS, text, sizeof text);
    CHECK(SDL_strcmp(text, "1:02:05") == 0);
    stats_value_text(&s, STAT_MISSES, text, sizeof text);
    CHECK(SDL_strcmp(text, "75%") == 0);
    stats_value_text(&s, STAT_BEST_COMBO, text, sizeof text);
    CHECK(SDL_strcmp(text, "X6") == 0);
    for (int i = 0; i < STAT_COUNT; i++) CHECK(stats_label((StatId)i)[0] != '\0');

    /* Text round trip, and junk tolerated. */
    s.value[STAT_TOTAL_SCORE] = 123456789012LL;   /* bigger than 32 bits */
    char file[2048];
    CHECK(stats_format(&s, file, sizeof file) > 0);
    Stats t;
    stats_init(&t);
    stats_parse(&t, file);
    CHECK(SDL_memcmp(t.value, s.value, sizeof s.value) == 0);
    stats_parse(&t, "kills = banana\nbosses = -4\nnot_a_stat = 3\n");
    CHECK(t.value[STAT_KILLS] == 5 && t.value[STAT_BOSSES] == 0);

    /* A headless game: the stats agree with the events that were sent. */
    static World w;
    Stats g;
    stats_init(&g);
    GameSetup setup = { .mode = MODE_ENDLESS, .difficulty = DIFFICULTY_NORMAL, .seed = 77 };
    world_start(&w, &setup);
    for (int i = 0; i < w.events.count; i++) stats_on_event(&g, &w.events.items[i]);
    Input in;
    SDL_memset(&in, 0, sizeof in);
    int kills = 0, score = 0;
    for (int t2 = 0; t2 < 60 * 90; t2++) {
        in.was_down[ACTION_FIRE] = in.down[ACTION_FIRE];
        in.down[ACTION_FIRE] = (t2 % 10) < 2;
        in.pressed[ACTION_FIRE] = in.down[ACTION_FIRE] && !in.was_down[ACTION_FIRE];
        in.move_x = ((t2 / 120) % 2 == 0) ? 1.0f : -1.0f;
        world_update(&w, &in, 1.0f / 60.0f);
        for (int i = 0; i < w.events.count; i++) {
            stats_on_event(&g, &w.events.items[i]);
            if (w.events.items[i].type == EVT_ENEMY_KILLED) kills++;
            if (w.events.items[i].type == EVT_SCORE_CHANGED) score += w.events.items[i].value;
        }
    }
    CHECK(g.value[STAT_GAMES] >= 1 && g.value[STAT_KILLS] == kills && kills > 0);
    CHECK(g.value[STAT_TOTAL_SCORE] == score && g.value[STAT_BEST_SCORE] <= score + 0);
    printf("  stats bot: %lld kills, %lld points, %lld shots, accuracy %d%%\n",
           g.value[STAT_KILLS], g.value[STAT_TOTAL_SCORE], g.value[STAT_SHOTS], stats_accuracy(&g));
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
    for (int id = ART_NEBULA; id <= ART_BG_10; id++) CHECK(art_is_streamed((ArtId)id));   /* the engine streams them */
    CHECK(!art_is_streamed(ART_SHIP) && art_background(1) == ART_NEBULA && art_background(ART_BACKGROUND_COUNT + 1) == ART_NEBULA);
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
        CHECK(art_is_streamed((ArtId)(ART_PLANET_GAS + i)));
    }
}

/* ---------------------------------------------------------------------------
 * What players already have on disk
 * --------------------------------------------------------------------------- */

/* The save folder and the binding names are the ones the game shipped with,
 * so an existing save.cfg is found and its keys are kept. */
static void test_shipped_names(void)
{
    CHECK(strcmp(GAME_SAVE_ORG, "neonbulwark") == 0 && strcmp(GAME_SAVE_APP, "neon-bulwark") == 0);
    static const struct { Action action; const char *name; } NAMES[] = {
        { ACTION_MOVE_LEFT, "move_left" }, { ACTION_MOVE_RIGHT, "move_right" }, { ACTION_FIRE, "fire" },
        { ACTION_USE, "use" }, { ACTION_SLOT_PREV, "slot_prev" }, { ACTION_SLOT_NEXT, "slot_next" }, { ACTION_MENU, "pause" },
    };
    for (int i = 0; i < (int)SDL_arraysize(NAMES); i++) {
        const char *name = input_action_save_name(NAMES[i].action);
        CHECK(name != NULL && strcmp(name, NAMES[i].name) == 0);
    }
    /* A save file as the game wrote it before the move: the player had put
     * FIRE on F (scancode 9) and USE on the pad's right shoulder (10). */
    SaveData data;
    save_defaults(&data);
    save_parse(&data, "difficulty = 2\nmode = 1\nship = 1\nkey_fire_1 = 9\nkey_slot_next_1 = 20\npad_use_1 = 10\n");
    CHECK(data.settings.difficulty == DIFFICULTY_HARD && data.settings.mode == MODE_ENDLESS && data.settings.ship == SHIP_STRIDER);
    CHECK(data.settings.keys[ACTION_FIRE][0] == 9 && data.settings.keys[ACTION_SLOT_NEXT][0] == 20);
    CHECK(data.settings.pads[ACTION_USE][0] == 10);
}

/* The default keys and buttons are the ones the game always had. */
static void test_default_controls(void)
{
    Input in;
    input_init(&in);
    CHECK(in.keys[ACTION_MOVE_LEFT][0] == SDL_SCANCODE_LEFT && in.keys[ACTION_MOVE_LEFT][1] == SDL_SCANCODE_A);
    CHECK(in.keys[ACTION_MOVE_RIGHT][0] == SDL_SCANCODE_RIGHT && in.keys[ACTION_MOVE_RIGHT][1] == SDL_SCANCODE_D);
    CHECK(in.keys[ACTION_FIRE][0] == SDL_SCANCODE_SPACE && in.keys[ACTION_FIRE][1] == SDL_SCANCODE_Z);
    CHECK(in.keys[ACTION_USE][0] == SDL_SCANCODE_LSHIFT && in.keys[ACTION_USE][1] == SDL_SCANCODE_X);
    CHECK(in.keys[ACTION_SLOT_PREV][0] == SDL_SCANCODE_Q && in.keys[ACTION_SLOT_NEXT][0] == SDL_SCANCODE_E);
    CHECK(in.pads[ACTION_FIRE][0] == SDL_GAMEPAD_BUTTON_SOUTH && in.pads[ACTION_FIRE][1] == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    CHECK(in.pads[ACTION_USE][0] == SDL_GAMEPAD_BUTTON_WEST);
    CHECK(in.pads[ACTION_SLOT_PREV][0] == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER && in.pads[ACTION_SLOT_NEXT][0] == SDL_GAMEPAD_BUTTON_NORTH);
    input_shutdown(&in);
}

/* The ships are opened by achievements, as before: the engine asks the
 * game which one (GAME_SHIP_ACHIEVEMENT) and looks it up. */
static void test_ship_unlocks(void)
{
    CHECK(bulwark_ship_achievement(SHIP_VANGUARD) == NULL);
    CHECK(strcmp(bulwark_ship_achievement(SHIP_STRIDER), "first_boss") == 0);
    CHECK(strcmp(bulwark_ship_achievement(SHIP_JUGGERNAUT), "wave_15") == 0);
    CHECK(bulwark_ship_achievement(-1) == NULL && bulwark_ship_achievement(SHIP_COUNT) == NULL);
    CHECK((int)SHIP_BALANCED == (int)SHIP_VANGUARD && (int)SHIP_FAST == (int)SHIP_STRIDER && (int)SHIP_HEAVY == (int)SHIP_JUGGERNAUT);
    char path[1024];
    static Achievements a;   /* static: keep the ~6 KB off the stack */
    if (!asset_path(path, sizeof path, "data/achievements.txt") || !achievements_load_defs(&a, path)) {
        CHECK(false);
        return;
    }
    CHECK(!achievements_is_unlocked(&a, bulwark_ship_achievement(SHIP_STRIDER)));
    GameEvent win = ev(EVT_BOSS_DEFEATED);
    achievements_on_event(&a, &win);
    CHECK(achievements_is_unlocked(&a, bulwark_ship_achievement(SHIP_STRIDER)));
    CHECK(!achievements_is_unlocked(&a, bulwark_ship_achievement(SHIP_JUGGERNAUT)));
    GameEvent any = ev(EVT_BOSS_DEFEATED);
    for (int s = 0; s < SHIP_COUNT; s++) CHECK(!ship_unlocked_by((ShipType)s, &any));   /* never by an event alone */
    char text[64];
    bulwark_ship_stats(ship_def(SHIP_VANGUARD), text, sizeof text);
    CHECK(strcmp(text, "SPEED 100%   GUN 100%") == 0);
}

/* A game the engine starts names no wave file: it plays the game's own
 * Classic waves. An EMPTY set still means "generated waves". */
static void test_classic_default(void)
{
    static World a, b;   /* static: a World is big */
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 5 };
    world_start(&a, &setup);            /* as the engine starts it: no set named */
    setup.classic = &g_classic;
    world_start(&b, &setup);            /* as the tests start it */
    CHECK(wave_classic_default()->count == g_classic.count && g_classic.count > 0);
    CHECK(a.formation.alive_count == b.formation.alive_count && a.formation.alive_count > 0);
    CHECK(memcmp(&a.wave_def, &b.wave_def, sizeof a.wave_def) == 0);
    CHECK(a.setup.mode == MODE_CLASSIC && a.setup.seed == 5);
    world_start(&a, &a.setup);          /* from its own setup, as the engine's Debug scenes do */
    CHECK(a.formation.alive_count == b.formation.alive_count && a.setup.seed == 5);
}

/* The engine's two extra cheat keys. */
static void test_engine_cheats(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 9, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    CHECK(w.phase == PHASE_PLAYING && w.formation.alive_count > 0 && !w.cheated);
    world_cheat_clear_wave(&w);
    CHECK(w.cheated && w.formation.alive_count == 0);
    run_ticks(&w, &in, 30);
    CHECK(w.wave == 2);                                     /* the wave ended the usual way */
    world_cheat_set_immortal(&w, true);
    CHECK(w.cheat_immortal && w.cheat_infinite_lives);
    world_cheat_set_immortal(&w, false);
    CHECK(!w.cheat_immortal && !w.cheat_infinite_lives && w.cheated);
    go_to_first_boss(&w, &in, DIFFICULTY_NORMAL, 9);
    world_cheat_clear_wave(&w);                             /* a boss wave: skips on */
    CHECK(w.wave == 5);
}

/* HOW TO PLAY: only characters the vector font has; the music hook. */
static void test_pages_and_hooks(void)
{
    int count = 0;
    const HowtoPage *pages = game_howto_pages(&count);
    CHECK(count >= 1);
    const char *ok = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+.:!<>/% ";
    for (int p = 0; p < count; p++) {
        CHECK(pages[p].row_count >= 1 && pages[p].row_count <= HOWTO_ROWS_MAX);
        CHECK(strspn(pages[p].title, ok) == strlen(pages[p].title) && strspn(pages[p].subtitle, ok) == strlen(pages[p].subtitle));
        for (int r = 0; r < pages[p].row_count; r++) {
            CHECK(strspn(pages[p].rows[r].name, ok) == strlen(pages[p].rows[r].name));
            CHECK(strspn(pages[p].rows[r].text, ok) == strlen(pages[p].rows[r].text));
        }
    }
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    MusicId want[5];
    start_game(&w, 3, DIFFICULTY_NORMAL);
    CHECK(bulwark_music_wanted(&w, want) == 3 && want[0] == MUSIC_GAME);
    go_to_first_boss(&w, &in, DIFFICULTY_NORMAL, 3);
    CHECK(bulwark_music_wanted(&w, want) == 3 && want[0] == MUSIC_BOSS);
    reach_bonus(&w, &in, 3);
    CHECK(w.phase == PHASE_BONUS && bulwark_music_wanted(&w, want) == 3 && want[0] == MUSIC_BONUS);
    CHECK(strcmp(music_track_path(MUSIC_MENU, false), "assets/music/menu.ogg") == 0);
    CHECK(strcmp(music_track_path(MUSIC_BOSS, true), "assets/music/dark_136_calm.ogg") == 0);
    /* The Daily seed is the game's own. */
    CHECK(bulwark_daily_seed(20261125) == wavegen_daily_seed(2026, 11, 25));
    CHECK(game_mode_daily_seed(20261125) == wavegen_daily_seed(2026, 11, 25));
}

int main(void)
{
    printf("test_bulwark\n");
    if (!test_load_classic()) return 1;
    test_sound_mapping();
    test_real_data_file();
    test_bot_session();
    test_stats();
    test_background_files();
    test_shipped_names();
    test_default_controls();
    test_ship_unlocks();
    test_classic_default();
    test_engine_cheats();
    test_pages_and_hooks();
    return test_finish();
}
