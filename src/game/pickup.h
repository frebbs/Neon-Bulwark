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
 *   PICKUP_RAPID / SPREAD / LASER   a weapon (game/weapon.h), for WEAPON_TIME s,
 *                                   applied the moment it's caught
 *   PICKUP_SHIELD ... PICKUP_REPAIR SPECIALS: caught into a storage slot
 *                                   (game/storage.h) and used later with the USE key:
 *     SHIELD  a bubble that absorbs the next hit
 *     DRONES  two little drones beside the ship that fire on their own
 *     BOMB    smart bomb: clears every enemy shot and hazard, hits every enemy once
 *     SLOWMO  enemies, their shots and hazards move at 40% speed for a while
 *     REPAIR  rebuilds the walls
 *   PICKUP_ONE_UP                   an extra life, at once
 *   PICKUP_MEDAL                    points: 100 x the medal chain (stage 3)
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "game/formation.h"   /* EnemyType, for the drop chances */
#include "game/weapon.h"
#include "game/art.h"

typedef enum PickupType {
    PICKUP_RAPID,
    PICKUP_SPREAD,
    PICKUP_LASER,
    /* Specials (M9 stage 2): stored, used later. */
    PICKUP_SHIELD,
    PICKUP_DRONES,
    PICKUP_BOMB,
    PICKUP_SLOWMO,
    PICKUP_REPAIR,
    /* Bonuses (M9 stage 3): act at once, like weapons. */
    PICKUP_ONE_UP,   /* a rare extra life */
    PICKUP_MEDAL,    /* a score medal: worth more for every one caught in a row (never
                      * chosen by pickup_choose: medals have their own drop roll) */
    PICKUP_TYPE_COUNT
} PickupType;

enum { PICKUP_MAX = 10 };   /* capsules and medals in play at once (the World keeps fewer falling) */

#define PICKUP_SIZE        (44.0f * WORLD_SCALE)   /* drawn size, and the catch box (generous on purpose) */
#define PICKUP_FALL_SPEED 170.0f   /* units per second                                    */
#define PICKUP_GROUND_TIME  3.0f   /* seconds it lies on the ground before fading         */
#define SLOWMO_TIME         6.0f   /* seconds slow-mo lasts (the drones' time is DRONE_TIME, player.h) */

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
 * PICKUP_GROUND_TIME seconds. A MEDAL that reaches the ground is gone at
 * once (it was missed). Returns how many medals were missed this call. */
int  pickups_update(Pickups *p, float dt, float ground_y);

int  pickups_count(const Pickups *p);
int  pickups_count_type(const Pickups *p, PickupType type);

/* The weapon a pickup gives, or WEAPON_BASIC if it isn't a weapon. */
WeaponType pickup_weapon(PickupType type);
/* The other way round: the pickup that gives 'weapon' (PICKUP_TYPE_COUNT for the basic gun). */
PickupType pickup_for_weapon(WeaponType weapon);
/* True for the specials, which go into storage instead of acting at once. */
bool       pickup_is_special(PickupType type);

/* "RAPID", the letter on the capsule ('R') and its neon colour. */
const char *pickup_name(PickupType type);
char        pickup_letter(PickupType type);
Color       pickup_color(PickupType type);

/* The chance (0..1) that destroying an enemy of 'type' drops a capsule,
 * before the difficulty's drop_rate. Tougher enemies drop more often. */
float pickup_drop_chance(EnemyType type);

/* Chooses which pickup drops, by the weights in pickup.c (weapons are the
 * most common, the smart bomb and repair the rarest). Uses 'rng' (the
 * World's drop stream). */
PickupType pickup_choose(Rng *rng);

/* The same, with the smart bomb's weight given (M11: it grows with the
 * waves, see powerups_drop). */
PickupType pickup_choose_bomb_weight(Rng *rng, int bomb_weight);
int        pickup_weight(PickupType type);

/* The icon sprite for 'type', or NULL (no art, vector mode, not loaded). */
const Texture *pickup_icon(const Art *art, PickupType type);

/* Draws 'type''s icon fitted inside a 'size' x 'size' box at 'center'
 * (keeping its shape), with 'brightness' (HDR above 1). Returns false if
 * there's no icon (the caller then draws its vector fallback). Used by the
 * capsules and by the HUD's storage slots. */
bool pickup_draw_icon(Renderer *r, const Art *art, PickupType type, Vec2 center, float size, float brightness);

/* 'art' may be NULL: then the capsules are drawn as vectors. */
void pickups_draw(const Pickups *p, Renderer *r, const Art *art, float alpha);
