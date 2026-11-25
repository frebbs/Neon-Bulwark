/* =============================================================================
 * game/formation.h: the enemy formation (a grid of enemies moving as one)
 *
 * Every enemy stores its position RELATIVE to the formation's origin (its
 * "local" offset). Moving the whole formation means moving just one point,
 * the origin, and every enemy follows. An enemy's world position is
 * origin + local.
 *
 * Behaviour: the formation glides sideways. When its outermost living enemy
 * reaches the edge of the screen, it drops down a row and reverses. It speeds
 * up as enemies die and with each wave.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "game/art.h"

typedef enum EnemyType {
    ENEMY_RAY,     /* bottom rows, 10 points: green wing that flaps        */
    ENEMY_HEX,     /* middle rows, 20 points: amber hexagon with antennae  */
    ENEMY_SHARD,   /* top row,     30 points: magenta diamond              */
    ENEMY_TYPE_COUNT
} EnemyType;

typedef struct Enemy {
    Vec2      local;        /* offset from the formation origin */
    EnemyType type;
    bool      alive;
} Enemy;

enum {
    FORMATION_COLS = 10,
    FORMATION_ROWS = 5,
    FORMATION_MAX  = FORMATION_COLS * FORMATION_ROWS,
};

/* Collision size of one enemy. */
#define ENEMY_HIT_W 60.0f
#define ENEMY_HIT_H 44.0f

typedef struct Formation {
    Enemy enemies[FORMATION_MAX];   /* index = row * FORMATION_COLS + col */
    int   alive_count;
    Vec2  origin;
    Vec2  prev_origin;
    float direction;        /* +1 moving right, -1 moving left */
    float drop_remaining;   /* units still to descend before moving sideways again */
    float base_speed;       /* sideways speed for this wave, before the "fewer enemies" boost */
    float anim_time;
} Formation;

/* Fills the formation with a fresh grid for wave number 'wave' (1, 2, 3...). */
void formation_spawn(Formation *f, int wave);

/* 'moving' false = the formation stays put (intro, player death) but still animates. */
void formation_update(Formation *f, float dt, bool moving);

/* World position of an enemy this tick. Takes a pointer to an enemy INSIDE f. */
Vec2 formation_enemy_pos(const Formation *f, const Enemy *e);

/* Marks an enemy destroyed. (The explosion is a particle effect, spawned by the World.) */
void formation_kill(Formation *f, Enemy *e);

/* Picks an enemy to shoot: the lowest living enemy in a random column, so
 * enemies never shoot through their friends. Returns NULL if none are alive. */
const Enemy *formation_pick_shooter(const Formation *f, Rng *rng);

/* The y coordinate of the bottom edge of the lowest living enemy. */
float formation_lowest_y(const Formation *f);

int   enemy_score(EnemyType type);
Color enemy_color(EnemyType type);   /* base neon colour, also used for its explosion */
/* 'art' may be NULL: then every enemy is drawn as its vector outline. */
void formation_draw(const Formation *f, Renderer *r, const Art *art, float alpha);
