/* =============================================================================
 * game/ship.h: the ships the player can fly (M11 stage 7)
 *
 * Every ship has the same power-ups; they differ in speed, gun and one
 * special trait, so the game stays readable:
 *
 *   VANGUARD    the original: balanced, nothing to unlock
 *   STRIDER     light and fast, quicker gun, one life fewer
 *   JUGGERNAUT  slow and heavy, its basic gun fires twin shots, and it
 *               starts every wave with a one-hit shield
 *
 * The table is data in code (a ShipDef per ship), read through ship_def().
 * Which ships are unlocked is NOT decided here: a ship names the
 * achievement that unlocks it ('unlock_id'), and the engine checks that
 * against the player's achievements (the hook GAME_SHIP_ACHIEVEMENT in
 * game/game_info.h; the game rules never need to know).
 *
 * The engine uses ShipType with its own three names (SHIP_BALANCED,
 * SHIP_FAST, SHIP_HEAVY: given below as second names of the game's),
 * SHIP_COUNT, ship_def (name, about, unlock_text, color), ship_unlocked_by,
 * ship_draw and the hook that writes the launch screen's line of numbers.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>   /* size_t */
#include "core/events.h"
#include "core/math.h"
#include "render/art.h"
#include "render/renderer.h"

typedef enum ShipType {
    SHIP_VANGUARD,
    SHIP_STRIDER,
    SHIP_JUGGERNAUT,
    SHIP_COUNT,
    /* The engine's names for the three (an enum may give one number two
     * names): the one always open, the light one, the heavy one. */
    SHIP_BALANCED = SHIP_VANGUARD,
    SHIP_FAST     = SHIP_STRIDER,
    SHIP_HEAVY    = SHIP_JUGGERNAUT
} ShipType;

typedef struct ShipDef {
    const char *name;         /* "VANGUARD" */
    const char *about;        /* one line for the launch screen */
    float speed;              /* x the ship's speed */
    float cooldown;           /* x every weapon's cooldown (below 1 fires faster) */
    int   lives_delta;        /* + the difficulty's starting lives (never below 1) */
    bool  twin_shot;          /* the basic gun fires two parallel shots */
    bool  wave_shield;        /* a one-hit shield at the start of every wave */
    const char *unlock_id;    /* the achievement that unlocks it; NULL = always open */
    const char *unlock_text;  /* how to unlock it, for the launch screen */
    Color color;              /* its neon colour (hull and icon) */
} ShipDef;

/* The ship's entry (an out-of-range type gives the Vanguard's). The pointer
 * is into a static table: never free it. */
const ShipDef *ship_def(ShipType type);

/* Draws the ship's vector hull centred on 'o' at design size (the caller
 * sets any scale), 'a' = alpha for icons. The Vanguard has a sprite too;
 * player.c decides which to use. */
void ship_draw_hull(Renderer *r, ShipType type, Vec2 o, float scale, float a);

/* ---- what the engine calls ------------------------------------------------ */

/* How tall a hull is at scale 1, in units: the engine's launch screen gives
 * a height, the hulls are drawn by scale. */
#define SHIP_HULL_HEIGHT 70.0f

/* Draws ship 'type' centred on 'pos', 'height' units tall: its sprite if
 * 'art' has one, else its vector hull at brightness 'lit' (the launch
 * screen draws a locked ship with art NULL and a low 'lit'). 'tilt' is for
 * games whose craft lean; these don't. (game/player.c, which knows the sprites.) */
void ship_draw(Renderer *r, const Art *art, ShipType type, Vec2 pos, float height, float tilt, float lit);

/* Whether event 'e' earns ship 'type'. Never, here: the ships are opened by
 * achievements (bulwark_ship_achievement), which the engine asks about. */
bool ship_unlocked_by(ShipType type, const GameEvent *e);

/* The achievement that opens ship 'ship' (a ShipType as an int, as the
 * engine's hook passes it), or NULL for one that is always open. */
const char *bulwark_ship_achievement(int ship);

/* The launch screen's line of numbers about a ship, into 'text'. */
void bulwark_ship_stats(const ShipDef *def, char *text, size_t size);
