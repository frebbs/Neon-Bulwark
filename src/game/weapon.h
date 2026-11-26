/* =============================================================================
 * game/weapon.h: the player's guns, as a table of DATA (M9 power-ups)
 *
 * The ship always has exactly one weapon. The BASIC gun is the original
 * rule: one shot per press, at most 3 shots on screen. Power-up pickups swap
 * in a stronger weapon for a while (WEAPON_TIME seconds):
 *
 *   RAPID   hold FIRE to auto-fire; more shots allowed on screen
 *   SPREAD  each press fires a fan of 3 (level 1) or 5 shots (levels 2-3)
 *   LASER   a fast bolt that PIERCES: it goes through several enemies
 *
 * Collecting the SAME weapon again raises its LEVEL (1 -> 2 -> 3) and refills
 * the timer; a different weapon replaces it at level 1. When the timer runs
 * out, or the ship is destroyed, it's back to the basic gun.
 *
 * Every number lives in one table (WEAPON_DEFS in weapon.c), one row per
 * weapon with a column per level, so retuning a weapon never touches the
 * firing code. (A step towards TD-008: tuning as data.)
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "game/bullet.h"

typedef enum WeaponType {
    WEAPON_BASIC,    /* 0, so a zeroed Player has the basic gun */
    WEAPON_RAPID,
    WEAPON_SPREAD,
    WEAPON_LASER,
    WEAPON_COUNT
} WeaponType;

enum { WEAPON_MAX_LEVEL = 3 };

#define WEAPON_TIME 12.0f   /* seconds a weapon power-up lasts (refilled on every pickup) */

/* One weapon at one level. */
typedef struct WeaponLevel {
    float cooldown;     /* minimum seconds between two volleys                  */
    int   max_shots;    /* player bullets allowed on screen at once             */
    int   shots;        /* bullets per volley (SPREAD: the fan)                  */
    float fan_degrees;  /* angle between two neighbouring shots of the fan       */
    int   pierce;       /* LASER: enemies a bolt may pass through before it stops */
    bool  auto_fire;    /* true: HOLDING fire keeps firing; false: one volley per press */
} WeaponLevel;

typedef struct WeaponDef {
    const char *name;             /* for the HUD: "SPREAD"                */
    float       shot_speed;       /* units per second, straight up        */
    BulletKind  kind;             /* how the bullets look and hit         */
    WeaponLevel levels[WEAPON_MAX_LEVEL];   /* [0] = level 1 ... [2] = level 3 */
} WeaponDef;

/* The definition of 'type'. Out-of-range values get the basic gun. The
 * pointer points into a static read-only table: never free it. */
const WeaponDef *weapon_def(WeaponType type);

/* The numbers for 'type' at 'level' (clamped to 1..WEAPON_MAX_LEVEL). */
const WeaponLevel *weapon_level(WeaponType type, int level);

/* Fires one volley from 'muzzle' into 'bullets' (as many shots as fit under
 * the level's max_shots). Returns how many bullets were spawned (0: none,
 * the pool or the on-screen limit was full). Only the middle shot of a fan
 * counts as a "miss" if it flies off the top (see Bullet.counts_miss).
 * 'extra_shots' raises the on-screen limit (the ONE MORE SHOT upgrade). */
int weapon_fire(WeaponType type, int level, BulletPool *bullets, Vec2 muzzle, int extra_shots);

/* M11 (the Juggernaut): the same volley TWICE, side by side, 'gap' either
 * side of 'muzzle', with twice the on-screen limit. Works for every weapon
 * (a twin spread fires two fans). Returns the bullets spawned. */
int weapon_fire_twin(WeaponType type, int level, BulletPool *bullets, Vec2 muzzle, int extra_shots, float gap);
