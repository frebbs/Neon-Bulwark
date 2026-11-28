/* =============================================================================
 * tests/common.h: what the game's test programs share
 *
 * The engine gives every test program its tests/test_common.h: the CHECK
 * macro and its failure counter, test_finish, start_game (a Classic game),
 * fake_input, run_ticks and saw_event. This header adds what only this
 * game's tests need: the real Classic waves, and the small helpers that
 * drive a World by hand (skipping the wave intro, shooting at an enemy,
 * getting to a boss or a bonus stage). Each test program is its own
 * executable (tests/test_*.c) and links common.c (game.cmake:
 * NEON_GAME_TEST_SOURCES), so these are defined ONCE there and only
 * declared here.
 * ============================================================================= */
#pragma once

#include "test_common.h"   /* the engine's: CHECK, g_failures, test_finish, start_game, fake_input, run_ticks, saw_event */
#include "game/world.h"

/* The real Classic waves (data/waves/classic.txt), loaded by
 * test_load_classic. About 13 KB, so a global rather than on the stack. */
extern WaveSet g_classic;

/* Loads data/waves/classic.txt into g_classic; false (and a message) if it can't. */
bool test_load_classic(void);

/* ---------------------------------------------------------------------------
 * Driving a World (the game-rule tests)
 * --------------------------------------------------------------------------- */

/* Starts a Classic game (the mode most tests use) on the real waves, with
 * the infinite-lives cheat on or off. (The engine's start_game is the same
 * without the cheat: a game started with no set named plays these waves.) */
void start_game_cheats(World *w, Uint64 seed, Difficulty d, bool infinite_lives);

/* Replaces the current formation with Classic wave 'wave''s. */
void spawn_classic(World *w, int wave);

/* A simple "bot": sweeps left and right, tapping fire every 12 ticks. */
void bot_input(Input *in, Uint64 tick);

/* Skips the wave intro so the formation is live. */
void skip_intro(World *w, Input *in);

/* Fires one player shot straight up from right under enemy 'e'. */
void shoot_at(World *w, const Enemy *e);

/* Starts a game and jumps to wave 4 (the first boss), past the intro. */
void go_to_first_boss(World *w, Input *in, Difficulty d, Uint64 seed);

/* Plays to the first boss, finishes it, picks an upgrade and stops when the
 * bonus stage begins (Normal). */
void reach_bonus(World *w, Input *in, Uint64 seed);

/* Runs until the wave is in play (intro over) and every enemy is in its slot. */
void to_playing(World *w, Input *in);

/* ---------------------------------------------------------------------------
 * Power-up tests (test_powerups.c, test_bonuses.c)
 * --------------------------------------------------------------------------- */

/* Enemies hold their fire and their dives (so nothing kills the ship). */
void hold_enemies(World *w);

/* One tick with the enemies holding fire, FIRE held or not. */
void tick_held(World *w, Input *in, bool fire);

/* Skips the wave intro, the enemies holding fire. */
void skip_intro_held(World *w, Input *in);

/* How many of this tick's events are 'type' with 'value' (-1: any value). */
int count_events_of(const World *w, EventType type, int value);

/* Moves the whole formation far above the screen: shots fly off the top
 * without hitting anything (but the wave isn't cleared). */
void hide_formation(World *w);

/* One tick with USE (or another action) pressed. */
void press_action(World *w, Input *in, Action action);

/* A game in PLAYING with the formation where it is, enemies holding fire. */
void playing_game(World *w, Input *in, Uint64 seed);
