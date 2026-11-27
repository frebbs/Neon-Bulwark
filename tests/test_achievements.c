/* =============================================================================
 * tests/test_achievements.c: event bus, sound mapping and achievements
 *
 * Everything here runs without a window or sound card: events are plain
 * structs, so a test can make them up by hand and feed them to a listener,
 * or run a real headless World and dispatch what it emits.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "audio/sound_events.h"
#include "core/config.h"
#include "core/events.h"
#include "game/pickup.h"   /* PickupType numbers, used by value filters in the data file */
#include "game/world.h"
#include "systems/achievements.h"
#include "systems/stats.h"
#include "core/paths.h"
#include "test_common.h"



/* A made-up event with a game snapshot (Normal, wave 1, 3 lives). */
static GameEvent ev(EventType type)
{
    return (GameEvent){ .type = type, .wave = 1, .lives = 3, .score = 0,
                        .difficulty = DIFFICULTY_NORMAL, .x = 960.0f };
}

/* ---------------------------------------------------------------------------
 * Event bus
 * --------------------------------------------------------------------------- */

/* A listener for the test: counts the events it's given. 'ctx' points at
 * the counter array in the test function. */
static void count_listener(void *ctx, const GameEvent *e)
{
    int *counts = ctx;
    counts[e->type]++;
}

static void test_bus(void)
{
    EventQueue q;
    events_clear(&q);
    q.dropped = 0;

    /* The queue fills up and then refuses, counting the drops. */
    GameEvent e = ev(EVT_SHOT_FIRED);
    for (int i = 0; i < EVENT_QUEUE_MAX; i++) {
        CHECK(events_push(&q, &e));
    }
    CHECK(!events_push(&q, &e));
    CHECK(q.dropped == 1);

    /* Two listeners with their own context both see every event. */
    int a[EVT_COUNT] = { 0 }, b[EVT_COUNT] = { 0 };
    EventBus bus;
    event_bus_init(&bus);
    CHECK(event_bus_subscribe(&bus, count_listener, a));
    CHECK(event_bus_subscribe(&bus, count_listener, b));
    CHECK(!event_bus_subscribe(&bus, NULL, a));
    event_bus_dispatch(&bus, &q);
    CHECK(a[EVT_SHOT_FIRED] == EVENT_QUEUE_MAX && b[EVT_SHOT_FIRED] == EVENT_QUEUE_MAX);

    /* Names round-trip, and unknown names are rejected. */
    for (int t = 0; t < EVT_COUNT; t++) {
        CHECK(event_type_name((EventType)t) != NULL);
        CHECK(event_type_from_name(event_type_name((EventType)t)) == (EventType)t);
    }
    CHECK(event_type_from_name("no_such_event") == EVT_COUNT);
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

/* ---------------------------------------------------------------------------
 * Achievements
 * --------------------------------------------------------------------------- */

static const char *TEST_DEFS =
    "# test definitions\n"
    "[kills3]\nname = THREE\ndesc = KILL 3\nevent = enemy_killed\ncount = 3\n"
    "[clash2]\nname = CLASH\nevent = shot_clash\ncount = 2\nscope = game\n"
    "[hard3]\nname = HARD\nevent = wave_cleared\nmin_wave = 3\nmin_difficulty = Hard\n"
    "[flawless]\nname = CLEAN\nevent = wave_cleared\nflawless = 1\n"
    "[last]\nname = LAST\nevent = wave_cleared\nmax_lives = 1\n"
    "[rich]\nname = RICH\nevent = score_changed\nmin_score = 500\n"
    "[broken]\nname = BROKEN\nevent = not_an_event\n"   /* skipped */
    "[nameless]\nevent = game_over\n"                     /* skipped */
    "stray = 1\n";

static void test_parse_defs(void)
{
    Achievements a;
    CHECK(achievements_parse_defs(&a, TEST_DEFS) == 6);
    int k = achievements_find(&a, "kills3");
    CHECK(k == 0);
    CHECK(SDL_strcmp(a.defs[k].name, "THREE") == 0);
    CHECK(a.defs[k].count == 3 && a.defs[k].event == EVT_ENEMY_KILLED);
    CHECK(a.defs[achievements_find(&a, "clash2")].scope == ACH_SCOPE_GAME);
    CHECK(a.defs[achievements_find(&a, "hard3")].min_difficulty == DIFFICULTY_HARD);
    CHECK(a.defs[achievements_find(&a, "last")].max_lives == 1);
    CHECK(a.defs[k].max_lives == -1);   /* default: any */
    CHECK(achievements_find(&a, "broken") == -1);
    CHECK(achievements_find(&a, "nameless") == -1);
    CHECK(achievements_unlocked_count(&a) == 0);
}

static void test_unlocking(void)
{
    Achievements a;
    achievements_parse_defs(&a, TEST_DEFS);
    int kills = achievements_find(&a, "kills3");
    int clash = achievements_find(&a, "clash2");

    /* Lifetime count: unlocks on the 3rd kill, exactly once. */
    GameEvent kill = ev(EVT_ENEMY_KILLED);
    achievements_on_event(&a, &kill);
    achievements_on_event(&a, &kill);
    CHECK(!a.unlocked[kills] && a.progress[kills] == 2);
    CHECK(achievements_pop_unlocked(&a) == -1);
    achievements_on_event(&a, &kill);
    CHECK(a.unlocked[kills]);
    CHECK(achievements_pop_unlocked(&a) == kills);
    CHECK(achievements_pop_unlocked(&a) == -1);
    achievements_on_event(&a, &kill);
    CHECK(a.progress[kills] == 3);                  /* capped */
    CHECK(achievements_pop_unlocked(&a) == -1);     /* not again */

    /* Per-game count: a new game wipes progress. */
    GameEvent clash_ev = ev(EVT_SHOT_CLASH), start = ev(EVT_GAME_STARTED);
    achievements_on_event(&a, &clash_ev);
    achievements_on_event(&a, &start);
    achievements_on_event(&a, &clash_ev);
    CHECK(!a.unlocked[clash]);
    achievements_on_event(&a, &clash_ev);
    CHECK(a.unlocked[clash]);

    /* Filters: wave + difficulty. */
    int hard = achievements_find(&a, "hard3");
    GameEvent cleared = ev(EVT_WAVE_CLEARED);
    cleared.wave = 3;
    achievements_on_event(&a, &cleared);            /* Normal: no */
    CHECK(!a.unlocked[hard]);
    cleared.difficulty = DIFFICULTY_INSANE;
    cleared.wave = 2;
    achievements_on_event(&a, &cleared);            /* wave 2: no */
    CHECK(!a.unlocked[hard]);
    cleared.wave = 4;
    achievements_on_event(&a, &cleared);            /* Insane wave 4: yes (hard or above) */
    CHECK(a.unlocked[hard]);

    /* Flawless and lives filters. */
    int flawless = achievements_find(&a, "flawless"), last = achievements_find(&a, "last");
    GameEvent c2 = ev(EVT_WAVE_CLEARED);
    achievements_on_event(&a, &c2);
    CHECK(!a.unlocked[flawless] && !a.unlocked[last]);
    c2.flawless = true;
    c2.lives = 1;
    achievements_on_event(&a, &c2);
    CHECK(a.unlocked[flawless] && a.unlocked[last]);

    /* Score threshold uses the snapshot, not the event's value. */
    int rich = achievements_find(&a, "rich");
    GameEvent sc = ev(EVT_SCORE_CHANGED);
    sc.value = 1000;
    sc.score = 400;
    achievements_on_event(&a, &sc);
    CHECK(!a.unlocked[rich]);
    sc.score = 500;
    achievements_on_event(&a, &sc);
    CHECK(a.unlocked[rich]);
}

static void test_progress_round_trip(void)
{
    Achievements a, b;
    achievements_parse_defs(&a, TEST_DEFS);
    GameEvent kill = ev(EVT_ENEMY_KILLED), clash_ev = ev(EVT_SHOT_CLASH), sc = ev(EVT_SCORE_CHANGED);
    achievements_on_event(&a, &kill);
    achievements_on_event(&a, &kill);
    achievements_on_event(&a, &clash_ev);     /* per-game progress: not saved */
    sc.score = 9999;
    achievements_on_event(&a, &sc);           /* unlocks "rich" */
    CHECK(a.dirty);

    char text[4096];
    size_t len = achievements_format_progress(&a, text, sizeof text);
    CHECK(len > 0 && len == strlen(text));

    achievements_parse_defs(&b, TEST_DEFS);
    achievements_parse_progress(&b, text);
    CHECK(b.progress[achievements_find(&b, "kills3")] == 2);
    CHECK(b.progress[achievements_find(&b, "clash2")] == 0);
    CHECK(b.unlocked[achievements_find(&b, "rich")]);
    CHECK(achievements_unlocked_count(&b) == 1);

    /* Junk, unknown ids and too-large counts are handled. */
    achievements_parse_progress(&b, "[progress]\nkills3 = 999\nghost = 5\nlast = x\n[unlocked]\nnope = 1\n");
    CHECK(b.progress[achievements_find(&b, "kills3")] == 3);   /* clamped to the target */
    CHECK(achievements_unlocked_count(&b) == 1);

    char tiny[8];
    CHECK(achievements_format_progress(&a, tiny, sizeof tiny) == 0);

    /* Real file write + read, next to the test binary. */
    char path[1024];
    if (!asset_path(path, sizeof path, "test_achievements.cfg")) {   /* no usable path: stop this test cleanly */
        CHECK(false);
        return;
    }
    CHECK(achievements_write_progress(&a, path));
    CHECK(!a.dirty);
    Achievements c;
    achievements_parse_defs(&c, TEST_DEFS);
    CHECK(achievements_read_progress(&c, path));
    CHECK(c.progress[achievements_find(&c, "kills3")] == 2);
    CHECK(c.unlocked[achievements_find(&c, "rich")]);
    SDL_RemovePath(path);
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

/* M14 review: an id too long for AchievementDef.id is refused as a whole.
 * It used to be cut short, never match its own section again, and use up
 * one of the ACH_MAX slots for every line. */
static void test_long_id(void)
{
    static Achievements a;
    achievements_init(&a);
    /* More lines under the long id than there are slots: before the fix
     * they filled the table and the valid one after them was lost. */
    static char text[8192];
    SDL_strlcpy(text, "[this_is_a_rather_long_achievement_id_x]\n", sizeof text);
    for (int k = 0; k < ACH_MAX + 4; k++) SDL_strlcat(text, "name = LONG\n", sizeof text);
    SDL_strlcat(text, "[short_one]\nname = SHORT\nevent = enemy_killed\ncount = 1\n", sizeof text);
    int n = achievements_parse_defs(&a, text);
    CHECK(n == 1 && a.count == 1 && SDL_strcmp(a.defs[0].id, "short_one") == 0);
}

/* M14: every event type has a name, and the name leads back to it (the
 * names table is kept in step with the enum by hand). */
static void test_event_names(void)
{
    for (int t = 0; t < EVT_COUNT; t++) {
        const char *name = event_type_name((EventType)t);
        CHECK(name != NULL && event_type_from_name(name) == (EventType)t);
    }
}

int main(void)
{
    printf("test_achievements\n");
    test_bus();
    test_sound_mapping();
    test_parse_defs();
    test_unlocking();
    test_progress_round_trip();
    test_real_data_file();
    test_bot_session();
    test_stats();
    test_long_id();
    test_event_names();
    return test_finish();
}
