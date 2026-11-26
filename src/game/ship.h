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
 * achievement that unlocks it ('unlock_id'), and the App checks that
 * against the player's achievements (the game rules never need to know).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "render/renderer.h"

typedef enum ShipType {
    SHIP_VANGUARD,
    SHIP_STRIDER,
    SHIP_JUGGERNAUT,
    SHIP_COUNT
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
