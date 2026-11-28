/* =============================================================================
 * game/demo_bot.h: a computer player for the title screen's demo
 * (attract mode, M10 stage 5)
 *
 * Arcade machines play a demo game when nobody is at the controls. Ours is
 * a real game run by this bot: each tick it LOOKS at the World (read-only,
 * through a const pointer) and fills in an Input, exactly as if someone
 * were pressing keys. The World can't tell the difference, so the demo
 * uses the real rules, and the bot can be tested headless like any player.
 *
 * How it plays (a little like a person would):
 *   - It THINKS every few tenths of a second, not every tick (a reaction
 *     time), and picks a spot to move to. Danger close by makes it think
 *     sooner, so it still dodges.
 *   - A spot is good if it's safe (no shot, bomb, beam... will reach it
 *     soon; walls block enemy shots, so cover counts), if a shot fired
 *     from there would HIT something (it leads moving targets: where will
 *     the enemy be when the shot gets there?) and its own walls aren't in
 *     the way, and if it's not too far.
 *   - It only fires when that shot would hit: never into its own walls,
 *     and not "just in case".
 *   - Randomness: its own random numbers (never the game's), so its
 *     reaction time, small aiming wobble, which target it prefers, the odd
 *     missed chance and short wanders all vary. Each demo plays differently
 *     even on the same seed... but the same bot seed replays exactly.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL.h>
#include "core/rng.h"
#include "game/world.h"
#include "input/input.h"

typedef struct DemoBot {
    Rng    rng;            /* the bot's OWN randomness: never touches the World's */
    Uint64 ticks;          /* ticks since it started (for the tap rhythm) */
    int    think_timer;    /* ticks until it next re-plans */
    float  goal_x;         /* where it's heading */
    float  aim_wobble;     /* this plan's small aiming error, units */
    float  eagerness;      /* this demo's "personality": how much it chases shots over safety */
    int    use_cooldown;   /* ticks before it may use another special */
    int    pick_moves;     /* upgrade screen: card moves still to make */
    float  pick_wait;      /* upgrade screen: seconds to "read" the cards first */
} DemoBot;

/* THE ENGINE CALLS THIS (its attract mode, its Debug scene "bot" and its
 * tests): fills 'in' with this tick's presses for World 'w'. It keeps one
 * DemoBot of its own and starts it afresh whenever 'tick' is not the tick
 * after the last call's (a new demo began), seeded from that tick: so two
 * demos differ, and the same run of ticks always plays the same. 'in' must
 * be the same struct every tick. */
void demo_bot_input(const World *w, Input *in, Uint64 tick);

/* 'seed' drives all of the bot's choices (the same seed = the same bot). */
void demo_bot_init(DemoBot *bot, Uint64 seed);

/* Looks at 'w' and writes this tick's actions into 'in', updating the
 * held / pressed flags the way input_update would. Start from a zeroed
 * Input and pass the same one every tick. */
void demo_bot_update(DemoBot *bot, const World *w, Input *in);

/* How dangerous standing at 'x' will be over the next second (0 = safe;
 * bigger = more, and sooner). Public so the tests can check it. */
float demo_bot_danger(const World *w, float x);

/* Whether one of the player's own walls is between the ship's gun at 'x'
 * and the sky (a shot fired there would hit the wall). */
bool demo_bot_lane_blocked(const World *w, float x);

/* How worthwhile a shot fired from 'x' right now would be: 0 if it would
 * miss everything, more for a likely hit on something important. */
float demo_bot_shot_value(const World *w, float x);
