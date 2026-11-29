/* =============================================================================
 * game/world.h: everything that exists in one play session
 *
 * The World OWNS the player, the bullet pools, the enemy formation, the
 * particle system, the hazards (bombs and blasts), the barriers, the
 * power-up capsules and the random number generators. They are plain struct members (not pointers), so
 * their memory is part of the World itself: no separate allocations,
 * nothing to free.
 *
 * The World moves through PHASES (a simple "state machine"):
 *
 *   WAVE_INTRO --(1.8 s)--> PLAYING --(player hit)--> PLAYER_DEAD
 *       ^                     |  ^                       |
 *       +---(wave cleared)----+  +---(lives left)--------+
 *                             |                          |
 *               (invaders land: a life lost,     (no lives left)
 *                the wave restarts, fresh walls)         v
 *                                                    GAME_OVER
 *                             |
 *                  (press FIRE) -> new game -> WAVE_INTRO
 *
 * After a BOSS wave is cleared (M9): PLAYING -> UPGRADE (pick 1 of 3) -> BONUS
 * (M11: flights to shoot down, nothing shoots back) -> BONUS_RESULT -> WAVE_INTRO
 * ============================================================================= */
#pragma once

#include <SDL3/SDL.h>
#include "core/config.h"   /* GAME_HEIGHT, used by WORLD_GROUND_Y below */
#include "core/rng.h"
#include "input/input.h"
#include "render/shake.h"   /* Shake: the screen shake's trauma and style */
#include "systems/run.h"    /* RunCombo: the kill combo */
#include "render/renderer.h"
#include "game/player.h"
#include "game/bullet.h"
#include "game/formation.h"
#include "render/particle.h"
#include "game/hazard.h"
#include "game/barrier.h"
#include "game/boss.h"
#include "game/pickup.h"
#include "ui/inventory.h"   /* Inventory: the special slots */
#include "game/carrier.h"
#include "game/upgrade.h"
#include "game/art.h"
#include "game/difficulty.h"
#include "core/game_mode.h"
#include "audio/music_stream.h"   /* MusicId (the music hook) */
#include "core/bench.h"            /* BenchScene (the benchmark hooks) */
#include "game/wave.h"
#include "game/wave_event.h"
#include "game/space.h"
#include "core/events.h"

/* The special slots (M9): specials (shield, drones, smart bomb, slow-mo,
 * repair) are not used when caught but stored, first free slot first; the
 * player picks a slot (SLOT_PREV / SLOT_NEXT) and USEs it, and the slots to
 * its right slide left, so there are never gaps. They are the engine's
 * Inventory (ui/inventory.h), holding PickupTypes: 3 slots, a 4th with the
 * BIGGER STORAGE upgrade. They belong to the World, not the Player: a death
 * rebuilds the Player, but what is stored survives; only a new game empties it. */
enum { STORAGE_SLOTS = 3 };

/* Where things are, vertically. Shared by the rules (world.c), the drawing
 * (world_draw.c) and the tests. */
#define WORLD_GROUND_Y  ((float)GAME_HEIGHT - 50.0f)    /* the neon line along the bottom */
#define WORLD_BARRIER_Y ((float)GAME_HEIGHT - 260.0f)   /* centre line of the barriers, 150 above the ship */

typedef enum WorldPhase {
    PHASE_WAVE_INTRO,
    PHASE_PLAYING,
    PHASE_PLAYER_DEAD,
    PHASE_GAME_OVER,
    PHASE_UPGRADE,       /* M9: after a boss, the game waits while the player picks an upgrade */
    PHASE_BONUS,         /* M11: the bonus stage after a boss: shoot the flights, nothing shoots back */
    PHASE_BONUS_RESULT,  /* M11: its score card, then the next wave */
} WorldPhase;

/* The bonus stage's tally (M11 stage 5). */
typedef struct BonusStage {
    int  number;                      /* bonus stages begun this game (the current one's number) */
    int  hits;                        /* flyers shot down in this one */
    int  points;                      /* points it gave, BEFORE the difficulty multiplier */
    int  group_hits[BONUS_GROUPS];    /* shot down per flight */
    bool perfect;                     /* every one of them */
} BonusStage;

/* Everything needed to start a game, in one struct so world_start doesn't
 * need a long list of parameters (and new options don't change every call). */
typedef struct GameSetup {
    GameMode       mode;
    Difficulty     difficulty;
    Uint64         seed;            /* drives all randomness (Daily: the day's seed) */
    const WaveSet *classic;         /* BORROWED: the Classic waves. NULL: the game's own
                                     * (data/waves/classic.txt, wave_classic_default). An
                                     * EMPTY set: Classic falls back to generated waves. */
    bool           infinite_lives;  /* the F9 dev cheat is already on */
    int            speed_percent;   /* M10 accessibility: the game speed setting (0 counts as 100) */
    bool           demo;            /* M10 attract mode: a bot plays; nothing counts (like a cheat) */
    ShipType       ship;            /* M11: the ship to fly (0 = the Vanguard) */
    bool           cheat_ship;      /* M11: that ship isn't earned (the F8 dev cheat): the game is cheated */
} GameSetup;

typedef struct World {
    GameSetup  setup;            /* engine: how this game was started (a Debug scene starts it again in another mode) */
    WorldPhase phase;
    float      phase_time;       /* seconds spent in the current phase */
    Difficulty difficulty;       /* chosen at world_start; see difficulty.h */

    /* Where the waves come from (M8). */
    GameMode   mode;
    Uint64     run_seed;         /* the seed world_start was given */
    Uint64     wave_seed;        /* the generator's seed for THIS game (Endless: new every game) */
    const WaveSet *classic;      /* BORROWED from the App (it outlives the World); may be NULL */
    WaveDef    wave_def;         /* the current wave, a COPY (so it can't change under us) */
    int        bosses_met;       /* boss waves started this game: the next boss's tier - 1 */

    Player     player;
    ShipType   ship;             /* M11: the ship this game is flown in (kept for respawns and "play again") */
    BulletPool player_bullets;
    BulletPool enemy_bullets;
    Formation  formation;
    Hazards    hazards;          /* Diver bombs and ground blasts */
    Barriers   barriers;         /* the neon walls above the player (rebuilt every wave) */
    Boss       boss;             /* the boss on boss waves (state BOSS_NONE otherwise) */
    float      beam_reach;       /* the Prism's sweeping beam: how far it reaches (stops at walls) */
    float      laser_floor;      /* walls/feature: where the Warden's laser ends (an Aegis wall or the ground) */
    WallTier   wall_tier_best;   /* the best wall tier built this game (WALL_AUTO before the first wave) */
    WallTier   walls_upgraded;   /* this wave brought a better tier (the intro banner names it); WALL_AUTO = no */
    WallLayout wall_layout_last; /* walls stage 2: the layout of the last walls built */
    bool       walls_new_layout; /* walls stage 2: this wave's layout differs from the last (the intro names it) */
    Pickups    pickups;          /* falling power-up capsules (M9) */
    Rng        rng;              /* gameplay randomness */
    Rng        drop_rng;         /* power-up drops only: a SEPARATE stream, so drops never
                                  * change which enemy fires or dives (and vice versa) */
    int        kills_since_drop; /* the drop chance grows with every kill that dropped nothing */
    int        drops_since_bomb; /* M11: capsules since the last smart bomb (BOMB_PITY_DROPS forces one) */
    Inventory  storage;          /* specials kept for later (M9), PickupTypes: survives deaths, not new games */
    float      slowmo_time;      /* > 0: slow-mo is on (enemy side at 40% speed), seconds left */

    /* Bonuses (M9 stage 3). */
    Carrier    carrier;          /* the bonus carrier (inactive most of the time) */
    float      carrier_timer;    /* seconds of play until this wave's carrier comes; < 0: none this wave */
    RunCombo   combo;            /* the kill combo (systems/run.h): level = the score multiplier, 1..COMBO_MAX;
                                  * hits = kills in the chain; time = seconds left for the next kill */
    int        medal_chain;      /* medals caught in a row (a missed one resets it) */
    int        next_life_score;  /* the score that earns the next extra life */
    bool       wave_shield_owed; /* START SHIELDED owed after a landing restart, paid on respawn */

    /* Upgrades (M9 stage 4): what this run owns, and the pick on offer. */
    Upgrades   upgrades;
    BonusStage bonus;            /* M11: the bonus stage after each boss */
    WaveEvent  wevent;           /* M11: this wave's meteor shower / EMP / solar flare, if any */
    SpaceView  space;            /* M12: the living space behind it all (visual only: the rules never read it) */
    float      overheat;         /* M11: > 0: the flare jammed the ship's gun, seconds left */
    UpgradeId  offer[UPGRADE_OFFER];
    int        offer_count;      /* 0..UPGRADE_OFFER */
    int        offer_selected;   /* the card the player is on */
    ParticleSystem particles;    /* visual effects only, with their own RNG */

    int   score;
    int   hi_score;              /* survives restarts; the App loads/saves it per difficulty */
    int   lives;
    int   wave;
    float enemy_fire_timer;      /* seconds until the formation fires again */
    float dive_timer;            /* seconds until a Diver may peel off */
    Vec2  death_pos;             /* where the player was destroyed (for the effect) */
    Uint64 tick;                 /* gameplay ticks since start */

    /* "Juice" */
    Shake  shake;                /* the screen shake (render/shake.h): its trauma, 0..1, decays over time */
    float  shake_strength;       /* setting: 0 = no shake, 1 = full (accessibility) */
    int    hitstop_ticks;        /* > 0: the game is frozen for this many more ticks */

    /* Per-wave bookkeeping for the EVT_WAVE_CLEARED flags. */
    bool   wave_life_lost;       /* a life was lost during this wave */
    int    wave_shots_missed;    /* player shots that flew off the top this wave */

    /* Developer cheats (keys only in Debug builds, see states/play.c). */
    bool   cheat_infinite_lives; /* dying never costs a life; landing restarts the wave */
    bool   cheat_immortal;       /* engine: its F9 cheat is on (here that IS infinite lives) */
    bool   cheated;              /* a cheat was used this game: no hi-score, no achievements */
    bool   cheat_ship;           /* M11: flying an unearned ship (F8): every game in it is cheated */

    /* Accessibility (M10 stage 5). The App runs the whole game slower (fewer
     * ticks per second, see app_run); the World only REMEMBERS it, because a
     * slowed run doesn't set a hi-score. The rules themselves never change. */
    int    speed_percent;        /* the speed now: 100, 85 or 70 */
    bool   assisted;             /* ran below 100% at some point this game: no hi-score */
    bool   demo;                 /* the title screen's demo (M10): no hi-score, events marked
                                  * cheated so achievements and stats ignore them */

    /* What happened during the LAST world_update (cleared at its start), or
     * during world_init. The App dispatches these to its listeners (sounds,
     * achievements) after every tick: the rules never call them directly. */
    EventQueue events;
} World;

/* Starts a fresh game as 'setup' says. The same setup and the same inputs
 * always give the same game. hi_score starts at 0: the caller sets it (from
 * the save file) if it has one. With setup->infinite_lives the cheat is on
 * before the first events are emitted, so even they are marked cheated.
 * 'setup' is copied into the World (it may even point at w->setup itself);
 * 'classic' is kept BORROWED. */
void world_start(World *w, const GameSetup *setup);

/* Developer cheats. Both mark the game as cheated (w->cheated), which stops
 * the hi-score from being raised and makes the achievements ignore events.
 * world_cheat_set_infinite_lives: turn infinite lives on or off.
 * world_cheat_skip_wave: end the current wave at once and start the next one
 * (no score, no "wave cleared" event). Does nothing on the game-over screen. */
void world_cheat_set_infinite_lives(World *w, bool on);
void world_cheat_skip_wave(World *w);

/* The engine's two other cheat keys. world_cheat_set_immortal (F9): in this
 * game "immortal" is infinite lives, as the game's own F9 always was.
 * world_cheat_clear_wave (F6): every invader of a plain wave gone, so the
 * wave ends as if it had been cleared (its events are marked cheated); on a
 * boss wave, a bonus stage or anywhere else it skips on like F10. */
void world_cheat_set_immortal(World *w, bool on);
void world_cheat_clear_wave(World *w);

/* Accessibility: tells the World the game speed setting (100, 85, 70). Below
 * 100 the run is marked assisted for the rest of the game (even if the speed
 * goes back up), like a cheat, but achievements still count. */
void world_set_speed(World *w, int percent);

/* Whether this run's score may become the saved hi-score: not when cheated,
 * not when assisted, not in a demo. */
bool world_hiscore_counts(const World *w);

/* What the next medal caught would be worth (the HUD shows it). M14: one
 * function, so the HUD and the rules can't disagree. */
int world_next_medal_value(const World *w);

/* Auto-fire (accessibility): while PLAYING, makes FIRE held and pressed in
 * 'input' (the caller's copy), so every weapon fires as fast as its cooldown
 * and shot limit allow. In every other phase FIRE stays as the player left
 * it, so auto-fire never picks an upgrade or skips the game-over screen. */
void world_apply_autofire(const World *w, Input *input);

/* Advances the game by exactly one fixed tick of 'dt' seconds. */
void world_update(World *w, const Input *input, float dt);

/* How intense the music should be right now (M10 adaptive music), 0 calm
 * .. 1 full. A pure reading of the World: the invaders' height, enemy shots
 * in the air, few enemies left, the last life, the boss and its phase.
 * The App hands it to the mixer, which glides there smoothly. */
float world_music_intensity(const World *w);

/* Draws the world. 'alpha' (0..1) is how far we are between the previous
 * tick and the current one, used to interpolate positions. 'art' holds the
 * sprites and background (BORROWED); NULL draws everything as vectors.
 * 'ui_tick' is the engine's menu clock (the engine hands it to every game;
 * this one draws from its own clock and does not use it). */
void world_draw(const World *w, Renderer *r, const Art *art, Uint64 ui_tick, float alpha);

/* Draws only the background (space colour, nebula, twinkling stars), with
 * 'tick' driving the twinkle. Used behind the menus (game/backdrop.c). */
void world_draw_backdrop(Renderer *r, const Art *art, Uint64 tick, float alpha);

/* ---- the engine's hooks (named in game/game_info.h) ----------------------- */

/* game/hooks.c: which track plays (want[0]) and which to keep ready;
 * returns how many. Which streamed images (backgrounds, planets) are wanted
 * now, most urgent first, at most 'max'; returns how many. */
int bulwark_music_wanted(const World *w, MusicId want[5]);
int bulwark_art_wanted(const World *w, bool in_menus, ArtId *want, int max);

/* The drawing code tells the image hook what was on screen this frame: the
 * game (true) or the menus' backdrop (false). Visual bookkeeping only. */
void bulwark_note_drawn(bool game);

/* game/dev.c. Debug builds: the game's own NEON_ scene variables, called
 * before (stage 0) and after (stage 1) the engine's jump to NEON_WAVE. The
 * benchmark (NEON_BENCH=1): its scenes, and what is done to the running
 * scene every frame ('seconds' is that frame's length). */
void bulwark_dev_scene(World *w, int stage);
const BenchScene *bulwark_bench_scenes(int *count);
void bulwark_bench_frame(World *w, int scene, double seconds);
