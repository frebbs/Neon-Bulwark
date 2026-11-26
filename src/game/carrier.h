/* =============================================================================
 * game/carrier.h: the bonus CARRIER (M9 stage 3)
 *
 * Now and then, on a formation wave, a carrier crosses the top of the
 * screen from one side to the other. It never shoots. Shoot it down
 * (CARRIER_HP hits) before it gets across and it pays bonus points and drops
 * a capsule for sure. If it reaches the other side it's gone.
 *
 * Like the boss, there is only ever one, so it's a plain struct (no pool)
 * embedded in the World. This module moves and draws it; the World decides
 * when it comes and what shooting it does.
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include "core/math.h"
#include "render/renderer.h"
#include "game/art.h"

#define CARRIER_Y       128.0f   /* flies between the HUD and the formation   */
#define CARRIER_SPEED   230.0f   /* units per second: about 9 s to cross       */
#define CARRIER_HIT_W   (120.0f * WORLD_SCALE)
#define CARRIER_HIT_H    (44.0f * WORLD_SCALE)
enum { CARRIER_HP = 2 };          /* hits to bring it down */

typedef struct Carrier {
    bool  active;
    Vec2  pos, prev_pos;
    float dir;          /* +1 flying right, -1 flying left */
    int   hp;
    float flash;        /* > 0: just hit, drawn white */
    float anim;         /* running clock for the lights */
} Carrier;

/* Starts a carrier at the left (dir +1) or right (dir -1) edge, off screen. */
void carrier_launch(Carrier *c, float dir);

/* Moves it. Returns true on the tick it leaves the far side (it escaped;
 * it's inactive afterwards). */
bool carrier_update(Carrier *c, float dt);

/* One hit. Returns true if that destroyed it (it's inactive afterwards). */
bool carrier_hit(Carrier *c);

/* 'art' may be NULL (or have no carrier sprite): then it's drawn as vectors. */
void carrier_draw(const Carrier *c, Renderer *r, const Art *art, float alpha);
