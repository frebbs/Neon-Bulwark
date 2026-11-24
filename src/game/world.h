/* =============================================================================
 * game/world.h: everything that exists in one play session
 *
 * The World OWNS the player, the bullet pools and (later) enemies, particles
 * and so on. Because they are plain struct members (not pointers), their
 * memory is part of the World itself: no separate allocations, nothing to
 * free. When the World goes away, they all go with it.
 * ============================================================================= */
#pragma once

#include <SDL3/SDL.h>
#include "input/input.h"
#include "render/renderer.h"
#include "game/player.h"
#include "game/bullet.h"

typedef struct World {
    Player     player;
    BulletPool player_bullets;
    Uint64     tick;           /* number of gameplay ticks simulated so far */
} World;

void world_init(World *w);

/* Advances the game by exactly one fixed tick of 'dt' seconds. */
void world_update(World *w, const Input *input, float dt);

/* Draws the world. 'alpha' (0..1) is how far we are between the previous
 * tick and the current one, used to interpolate positions. */
void world_draw(const World *w, Renderer *r, float alpha);
