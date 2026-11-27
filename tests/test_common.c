/* =============================================================================
 * tests/test_common.c: the shared test helpers (see test_common.h)
 *
 * Because the World only needs an Input struct (which we can fill in by hand)
 * and a fixed dt, the tests simulate minutes of play in milliseconds.
 * ============================================================================= */

#include "test_common.h"

#include "core/paths.h"

int     g_failures = 0;
WaveSet g_classic;   /* file-level: zeroed at start, one copy for the program */

bool test_load_classic(void)
{
    char path[1024];
    if (!asset_path(path, sizeof path, "data/waves/classic.txt") || !wave_set_load(&g_classic, path)) {
        printf("can't load the Classic waves\n");
        return false;
    }
    return true;
}

int test_finish(void)
{
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}

/* Starts a Classic game (the mode most tests use). */
void start_game_cheats(World *w, Uint64 seed, Difficulty d, bool infinite_lives)
{
    GameSetup setup = {
        .mode = MODE_CLASSIC, .difficulty = d, .seed = seed,
        .classic = &g_classic, .infinite_lives = infinite_lives,
    };
    world_start(w, &setup);
}

/* The same without cheats. */
void start_game(World *w, Uint64 seed, Difficulty d)
{
    start_game_cheats(w, seed, d, false);
}

/* Replaces the current formation with Classic wave 'wave''s. */
void spawn_classic(World *w, int wave)
{
    const WaveDef *def = wave_set_get(&g_classic, wave);
    if (def != NULL) formation_spawn(&w->formation, def, wave_pressure(wave, w->difficulty));
}

/* Fakes one tick of input: sets the flags directly, as input_update would. */
void fake_input(Input *in, bool fire, float move_x)
{
    for (int a = 0; a < ACTION_COUNT; a++) {
        in->was_down[a] = in->down[a];
    }
    in->down[ACTION_FIRE] = fire;
    for (int a = 0; a < ACTION_COUNT; a++) {
        in->pressed[a] = in->down[a] && !in->was_down[a];
    }
    in->move_x = move_x;
}

/* A simple "bot": sweeps left and right, tapping fire every 12 ticks. */
void bot_input(Input *in, Uint64 tick)
{
    bool  fire = (tick % 12) < 2;
    float move = ((tick / 150) % 2 == 0) ? 1.0f : -1.0f;
    fake_input(in, fire, move);
}

/* Skips the wave intro so the formation is live. */
void skip_intro(World *w, Input *in)
{
    while (w->phase == PHASE_WAVE_INTRO) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* Fires one player shot straight up from right under enemy 'e'. */
void shoot_at(World *w, const Enemy *e)
{
    Vec2 p = formation_enemy_pos(&w->formation, e);
    bullet_spawn(&w->player_bullets, vec2(p.x, p.y + 40.0f), vec2(0.0f, -1500.0f));
}

/* Runs ticks with no input until 'done' or 'max' ticks passed. */
void run_ticks(World *w, Input *in, int max)
{
    for (int t = 0; t < max; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* True if this tick's events include one of 'type' with 'value'. */
bool saw_event(const World *w, EventType type, int value)
{
    for (int i = 0; i < w->events.count; i++) {
        if (w->events.items[i].type == type && w->events.items[i].value == value) return true;
    }
    return false;
}

/* Starts a game and jumps to wave 4 (the first boss), past the intro. */
void go_to_first_boss(World *w, Input *in, Difficulty d, Uint64 seed)
{
    start_game(w, seed, d);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(w);
    skip_intro(w, in);
}

/* Plays to the first boss, finishes it, picks an upgrade and stops when the
 * bonus stage begins (Normal). */
void reach_bonus(World *w, Input *in, Uint64 seed)
{
    go_to_first_boss(w, in, DIFFICULTY_NORMAL, seed);
    w->player.invuln_timer = 1000.0f;
    w->slowmo_time = 30.0f;   /* slow-mo still on as the boss dies: the bonus stage must switch it off */
    w->boss.hp = 1;   /* one shot at the core finishes it */
    Vec2 core = boss_core_pos(&w->boss);
    bullet_spawn(&w->player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
    for (int t = 0; t < 15 * GAME_TICK_RATE && w->phase != PHASE_BONUS; t++) {
        w->player.invuln_timer = 1000.0f;
        fake_input(in, (t % 2) == 0 && w->phase == PHASE_UPGRADE && w->phase_time > 0.5f, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* Runs until the wave is in play (intro over) and every enemy is in its slot. */
void to_playing(World *w, Input *in)
{
    for (int t = 0; t < 10 * GAME_TICK_RATE && w->phase != PHASE_PLAYING; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
    formation_finish_entry(&w->formation);
}

/* ---------------------------------------------------------------------------
 * Power-up tests (test_powerups.c, test_bonuses.c)
 * --------------------------------------------------------------------------- */

/* Enemies hold their fire and their dives (so nothing kills the ship). */
void hold_enemies(World *w)
{
    w->enemy_fire_timer = 1000.0f;
    w->dive_timer       = 1000.0f;
}

/* One tick with the enemies holding fire, FIRE held or not. */
void tick_held(World *w, Input *in, bool fire)
{
    hold_enemies(w);
    fake_input(in, fire, 0.0f);
    world_update(w, in, GAME_TICK_DT);
}

/* Skips the wave intro, the enemies holding fire. */
void skip_intro_held(World *w, Input *in)
{
    while (w->phase == PHASE_WAVE_INTRO) tick_held(w, in, false);
}

/* How many of this tick's events are 'type' with 'value' (-1: any value). */
int count_events_of(const World *w, EventType type, int value)
{
    int n = 0;
    for (int i = 0; i < w->events.count; i++) {
        if (w->events.items[i].type == type && (value < 0 || w->events.items[i].value == value)) n++;
    }
    return n;
}

/* Moves the whole formation far above the screen: shots fly off the top
 * without hitting anything (but the wave isn't cleared). */
void hide_formation(World *w)
{
    w->formation.origin.y      = -3000.0f;
    w->formation.prev_origin.y = -3000.0f;
}

/* One tick with USE (or another action) pressed. */
void press_action(World *w, Input *in, Action action)
{
    hold_enemies(w);
    fake_input(in, false, 0.0f);
    in->down[action] = true;
    in->pressed[action] = true;
    world_update(w, in, GAME_TICK_DT);
    in->down[action] = false;
}

/* A game in PLAYING with the formation where it is, enemies holding fire. */
void playing_game(World *w, Input *in, Uint64 seed)
{
    memset(in, 0, sizeof *in);
    start_game_cheats(w, seed, DIFFICULTY_NORMAL, false);
    skip_intro_held(w, in);
}
