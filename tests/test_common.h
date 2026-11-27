/* =============================================================================
 * tests/test_common.h: what every test program shares (M14)
 *
 * The CHECK macro and its failure counter, the real Classic waves, and the
 * small helpers the game-rule tests use to drive a World by hand: fake
 * input, skipping the wave intro, starting a game, waiting for an event.
 * Each test program is its own executable (tests/test_*.c) and links
 * test_common.c, so these are defined ONCE there and only declared here.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"

/* How many CHECKs failed (test_common.c). 'extern' says "this variable
 * exists, defined in another .c file": every test file shares one counter. */
extern int g_failures;

/* The real Classic waves (data/waves/classic.txt), loaded by
 * test_load_classic. About 13 KB, so a global rather than on the stack. */
extern WaveSet g_classic;

/* Starting lives on Normal, the difficulty most tests use. */
#define NORMAL_LIVES (difficulty_profile(DIFFICULTY_NORMAL)->lives)

/* A macro rather than a function, so it can print the condition's source
 * text (#cond turns the expression into a string) and the line it's on. */
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                  \
        }                                                                  \
    } while (0)

/* Loads data/waves/classic.txt into g_classic; false (and a message) if it can't. */
bool test_load_classic(void);

/* Prints "All tests passed." or the failure count; returns main's exit code. */
int test_finish(void);

/* ---------------------------------------------------------------------------
 * Driving a World (the game-rule tests)
 * --------------------------------------------------------------------------- */

/* Starts a Classic game (the mode most tests use). */
void start_game_cheats(World *w, Uint64 seed, Difficulty d, bool infinite_lives);

/* The same without cheats. */
void start_game(World *w, Uint64 seed, Difficulty d);

/* Replaces the current formation with Classic wave 'wave''s. */
void spawn_classic(World *w, int wave);

/* Fakes one tick of input: sets the flags directly, as input_update would. */
void fake_input(Input *in, bool fire, float move_x);

/* A simple "bot": sweeps left and right, tapping fire every 12 ticks. */
void bot_input(Input *in, Uint64 tick);

/* Skips the wave intro so the formation is live. */
void skip_intro(World *w, Input *in);

/* Fires one player shot straight up from right under enemy 'e'. */
void shoot_at(World *w, const Enemy *e);

/* Runs ticks with no input until 'done' or 'max' ticks passed. */
void run_ticks(World *w, Input *in, int max);

/* True if this tick's events include one of 'type' with 'value'. */
bool saw_event(const World *w, EventType type, int value);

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
