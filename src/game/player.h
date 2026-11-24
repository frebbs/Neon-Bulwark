/* =============================================================================
 * game/player.h: the player's ship
 * ============================================================================= */
#pragma once

#include "core/math.h"
#include "input/input.h"
#include "render/renderer.h"
#include "game/bullet.h"

typedef struct Player {
    Vec2  pos;            /* centre of the ship, in game units */
    Vec2  prev_pos;
    float fire_cooldown;  /* seconds until the next shot is allowed */
    float anim_time;      /* running clock for small animations (engine flicker) */
} Player;

void player_init(Player *p);

/* The player needs to READ input (const) and WRITE to the bullet pool (it
 * spawns bullets), and the parameter types say exactly that. */
void player_update(Player *p, const Input *input, BulletPool *bullets, float dt);
void player_draw(const Player *p, Renderer *r, float alpha);
