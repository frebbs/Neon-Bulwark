/* =============================================================================
 * game/player.h: the player's ship
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include "core/math.h"
#include "input/input.h"
#include "render/renderer.h"
#include "game/bullet.h"
#include "game/art.h"
#include "game/weapon.h"
#include "game/ship.h"
#define PLAYER_SPEED          900.0f   /* units per second                     */   /* M14: in the header so other modules use it, not a copy */

/* Collision box of the ship, a little smaller than it looks. Generous
 * hitboxes on the player's side make a game feel fair. */
#define PLAYER_HIT_W (64.0f * WORLD_SCALE)
#define PLAYER_HIT_H (40.0f * WORLD_SCALE)

/* Where shots leave the ship, relative to its centre. */
#define PLAYER_MUZZLE_Y (-40.0f * WORLD_SCALE)

enum { PLAYER_DRONES = 2 };   /* drones out at once (one each side) */
#define DRONE_TIME 15.0f      /* seconds the drones stay out */

/* What the run's upgrades (game/upgrade.h) change about the ship. The World
 * fills this in after every player_init (powerups_apply_upgrades), since
 * player_init sets it back to the plain values. */
typedef struct PlayerMods {
    float speed;        /* x PLAYER_SPEED                         */
    float cooldown;     /* x every weapon's cooldown              */
    int   extra_shots;  /* + the basic gun's shots on screen      */
    float duration;     /* x weapon and drone time                */
} PlayerMods;

typedef struct Player {
    Vec2  pos;            /* centre of the ship, in game units */
    Vec2  prev_pos;
    float fire_cooldown;  /* seconds until the next shot is allowed */
    float anim_time;      /* running clock for small animations (engine flicker) */
    float invuln_timer;   /* > 0: can't be hit (after respawning); the ship blinks */

    /* The gun (M9). WEAPON_BASIC, level 1 after player_init. A power-up
     * weapon runs out after weapon_time seconds (counted only while the
     * player may fire, so a wave intro doesn't eat it). */
    WeaponType weapon;
    int        weapon_level;   /* 1..WEAPON_MAX_LEVEL */
    float      weapon_time;    /* seconds left; unused for the basic gun */

    /* Active specials (M9 stage 2). Like the weapon, a death (player_init)
     * takes them away. */
    bool       shield;         /* a bubble: the next hit pops it instead of killing */
    float      drone_time;     /* > 0: the two drones are out, seconds left */
    Vec2       drone_pos[PLAYER_DRONES], drone_prev[PLAYER_DRONES];
    float      drone_cooldown; /* seconds until the drones fire again */

    PlayerMods mods;           /* upgrades (M9 stage 4) */
    ShipType   ship;           /* M11: which ship this is (its look, twin shot) */

    /* M12 animation (visual only: the rules never read these). */
    float      bank, prev_bank;   /* -1 banking left .. +1 right, eased from the stick */
    float      thrust;            /* how hard the engine burns: the space speed (1 cruise, ~24 warp); set by the World */
} Player;

/* A fresh ship of type 'ship' in the middle, with the basic gun. Also used
 * on respawn: that's how a death takes the power-up weapon away. (The
 * ship's speed and gun rate are applied with the upgrades, in PlayerMods.) */
void player_init(Player *p, ShipType ship);

/* Gives the ship a weapon power-up. The same weapon again goes up a level
 * (to WEAPON_MAX_LEVEL); a different one replaces it at level 1. Either
 * way the timer is refilled. */
void player_give_weapon(Player *p, WeaponType weapon);

/* Sends the drones out (or refills their time if they're already out). */
void player_launch_drones(Player *p);

/* The player READS input (const) and WRITES to the bullet pool (it spawns
 * bullets).
 *
 * 'bullets' may be NULL, which means "firing not allowed right now" (e.g.
 * during the wave intro). Using NULL to mean "nothing" is common in C, but
 * the function MUST check before using the pointer: following a NULL
 * pointer crashes the program. */
/* Returns true if the player fired a shot this tick (the World uses that to
 * add a muzzle flash; the player module knows nothing about particles).
 * When a power-up weapon's time runs out the ship goes back to the basic
 * gun here; the World notices the change and reports it. */
bool player_update(Player *p, const Input *input, BulletPool *bullets, float dt);
/* 'art' may be NULL: then the ship is drawn as its vector shape. */
void player_draw(const Player *p, Renderer *r, const Art *art, float alpha);

/* Draws a small ship icon (used for the lives display in the HUD): the
 * sprite if 'art' has one enabled, else the vector shape. */
void player_draw_icon(Renderer *r, const Art *art, ShipType ship, Vec2 center, float scale);
