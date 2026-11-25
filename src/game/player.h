/* =============================================================================
 * game/player.h: the player's ship
 * ============================================================================= */
#pragma once

#include "core/math.h"
#include "input/input.h"
#include "render/renderer.h"
#include "game/bullet.h"
#include "game/art.h"

/* Collision box of the ship, a little smaller than it looks. Generous
 * hitboxes on the player's side make a game feel fair. */
#define PLAYER_HIT_W 64.0f
#define PLAYER_HIT_H 40.0f

/* Where shots leave the ship, relative to its centre. */
#define PLAYER_MUZZLE_Y (-40.0f)

typedef struct Player {
    Vec2  pos;            /* centre of the ship, in game units */
    Vec2  prev_pos;
    float fire_cooldown;  /* seconds until the next shot is allowed */
    float anim_time;      /* running clock for small animations (engine flicker) */
    float invuln_timer;   /* > 0: can't be hit (after respawning); the ship blinks */
} Player;

void player_init(Player *p);

/* The player READS input (const) and WRITES to the bullet pool (it spawns
 * bullets).
 *
 * 'bullets' may be NULL, which means "firing not allowed right now" (e.g.
 * during the wave intro). Using NULL to mean "nothing" is common in C, but
 * the function MUST check before using the pointer: following a NULL
 * pointer crashes the program. */
/* Returns true if the player fired a shot this tick (the World uses that to
 * add a muzzle flash; the player module knows nothing about particles). */
bool player_update(Player *p, const Input *input, BulletPool *bullets, float dt);
/* 'art' may be NULL: then the ship is drawn as its vector shape. */
void player_draw(const Player *p, Renderer *r, const Art *art, float alpha);

/* Draws a small ship icon (used for the lives display in the HUD): the
 * sprite if 'art' has one enabled, else the vector shape. */
void player_draw_icon(Renderer *r, const Art *art, Vec2 center, float scale);
