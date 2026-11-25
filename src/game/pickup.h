/* =============================================================================
 * game/pickup.h: power-up capsules that fall for the player to catch (M9)
 *
 * A destroyed enemy sometimes DROPS a capsule. It falls slowly; flying into
 * it collects it. A capsule that reaches the ground lies there, blinking,
 * for PICKUP_GROUND_TIME seconds and then fades away, so a late catch is
 * still possible but the floor never fills up.
 *
 * Like bullets and bombs, capsules live in a fixed POOL inside the struct:
 * nothing is allocated during play. This module only moves and draws them;
 * the World decides when one drops and what catching it does.
 *
 * Which pickup does what:
 *   PICKUP_RAPID / SPREAD / LASER   a weapon (game/weapon.h), for WEAPON_TIME s
 * (Stage 2 adds the stored specials: shield, drones, bomb, slow-mo, repair.)
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "game/formation.h"   /* EnemyType, for the drop chances */
#include "game/weapon.h"

typedef enum PickupType {
    PICKUP_RAPID,
    PICKUP_SPREAD,
    PICKUP_LASER,
    PICKUP_TYPE_COUNT
} PickupType;

enum { PICKUP_MAX = 6 };    /* capsules in play at once (the World keeps fewer falling) */

#define PICKUP_SIZE        44.0f   /* drawn size, and the catch box (generous on purpose) */
#define PICKUP_FALL_SPEED 170.0f   /* units per second                                    */
#define PICKUP_GROUND_TIME  3.0f   /* seconds it lies on the ground before fading         */

typedef struct Pickup {
    Vec2       pos, prev_pos;
    PickupType type;
    float      age;        /* seconds since it dropped (drives the sway and pulse) */
    float      ground;     /* seconds spent lying on the ground (0 while falling)  */
    bool       alive;
} Pickup;

typedef struct Pickups {
    Pickup items[PICKUP_MAX];   /* the array lives INSIDE the struct */
} Pickups;

void pickups_clear(Pickups *p);

/* Drops a capsule at 'pos'. Returns it (a pointer into the pool: don't keep
 * it across ticks), or NULL if the pool is full. */
Pickup *pickups_spawn(Pickups *p, Vec2 pos, PickupType type);

/* Falls, lands on 'ground_y', and disappears after lying there for
 * PICKUP_GROUND_TIME seconds. */
void pickups_update(Pickups *p, float dt, float ground_y);

int  pickups_count(const Pickups *p);

/* The weapon a pickup gives, or WEAPON_BASIC if it isn't a weapon. */
WeaponType pickup_weapon(PickupType type);

/* "RAPID", the letter on the capsule ('R') and its neon colour. */
const char *pickup_name(PickupType type);
char        pickup_letter(PickupType type);
Color       pickup_color(PickupType type);

/* The chance (0..1) that destroying an enemy of 'type' drops a capsule,
 * before the difficulty's drop_rate. Tougher enemies drop more often. */
float pickup_drop_chance(EnemyType type);

/* Chooses which pickup drops. Uses 'rng' (the World's drop stream). */
PickupType pickup_choose(Rng *rng);

void pickups_draw(const Pickups *p, Renderer *r, float alpha);
