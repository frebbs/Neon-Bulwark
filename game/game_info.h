/* =============================================================================
 * game/game_info.h: the game's name, where its files live, and its hooks
 *
 * The one place the engine (Neon Kit) asks the game "what are you called"
 * (the title screen, the window title, the folder the saves go in), and
 * where the game names the optional functions of its own that the engine
 * should call (ARCHITECTURE.md of the engine lists every hook).
 *
 * THE SAVE NAMES ARE THE ONES THE GAME SHIPPED WITH. Changing them would
 * hide every player's settings, scores and progress (the files would stay
 * on disk, under the old folder, unread).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL_stdinc.h>   /* Uint64 */
#include "audio/sfx.h"         /* SfxId */
#include "core/events.h"       /* GameEvent */

#define GAME_NAME         "NEON BULWARK"   /* the logo on the title screen */
#define GAME_TAGLINE      "HOLD THE LINE"  /* the line under it */
#define GAME_WINDOW_NAME  "Neon Bulwark"   /* the window's title */
#define GAME_SAVE_ORG     "neonbulwark"    /* SDL pref path: ~/.local/share/neonbulwark/ ... */
#define GAME_SAVE_APP     "neon-bulwark"   /* ... neon-bulwark/ */

/* The engine's word for what the player chooses on the launch screen. */
#define GAME_WORD_WAVE   "WAVE"
#define GAME_WORD_WAVES  "WAVES"
#define GAME_WORD_CRAFT  "SHIP"

/* ---- hooks: functions of the game's that the engine calls if they are named here ---- */

/* The Daily run's seed for a date yyyymmdd (game/hooks.c): the game's own
 * (wavegen_daily_seed), so the daily run is the one it has always been. */
Uint64 bulwark_daily_seed(int date);
#define GAME_DAILY_SEED bulwark_daily_seed

/* The sound of an event that depends on its VALUE (which weapon fired,
 * which special, which wave event), or silence (game/hooks.c). */
bool bulwark_sound_for_event(const GameEvent *e, SfxId *id, float *volume);
#define GAME_SOUND_FOR_EVENT bulwark_sound_for_event

/* Which music plays and which tracks to have ready, and which streamed
 * images (backgrounds, planets) are wanted now (game/hooks.c; declared in
 * game/world.h, which knows the types they use). */
#define GAME_MUSIC_WANTED bulwark_music_wanted
#define GAME_ART_WANTED   bulwark_art_wanted

/* The attract-mode demo plays CLASSIC (the hand-made waves), as it always did. */
#define GAME_DEMO_MODE MODE_CLASSIC

/* The default icon of an achievement that counts one of the game's events
 * (game/hooks.c): an AchIcon number, or -1 to leave it to the engine. */
int bulwark_achievement_icon(int event);
#define GAME_ACHIEVEMENT_ICON bulwark_achievement_icon

/* A ship is opened by an ACHIEVEMENT (game/ship.c: the Strider by
 * "first_boss", the Juggernaut by "wave_15"), as the game shipped: so a
 * player who earned one before keeps it. The id, or NULL for none. */
const char *bulwark_ship_achievement(int ship);
#define GAME_SHIP_ACHIEVEMENT bulwark_ship_achievement

/* The line of numbers under a ship on the launch screen (game/ship.c;
 * declared in game/ship.h). */
#define GAME_SHIP_STATS bulwark_ship_stats

/* The benchmark (NEON_BENCH=1, the engine's core/bench.h): the game's own
 * scenes and what it does to a scene every frame (game/dev.c; declared in
 * game/world.h). */
#define GAME_BENCH_SCENES bulwark_bench_scenes
#define GAME_BENCH_FRAME  bulwark_bench_frame

/* Debug builds: the game's own NEON_ scene variables (game/dev.c; declared
 * in game/world.h). The four spare cheat keys are not used. */
#define GAME_DEV_SCENE  bulwark_dev_scene
