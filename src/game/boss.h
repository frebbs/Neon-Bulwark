/* =============================================================================
 * game/boss.h: the Core Warden, the boss of every BOSS_WAVE_EVERY-th wave
 *
 * A big armoured warship that hovers near the top of the screen:
 *  - the HULL is armour: shots that hit it just spark;
 *  - two TURRETS (left and right) fire fans of shots; each can be destroyed;
 *  - the CORE in the middle is the weak spot: its hit points are the boss's
 *    health. When they run out, the boss blows up in a chain of explosions.
 *
 * It fights in three PHASES, chosen by how much core health is left:
 *  1 (above 60%): aimed fans of shots from the turrets;
 *  2 (above 30%): also drops bombs and releases Splitlings;
 *  3 (the rest):  also a LASER: it tracks the player, stops, shows a warning
 *                 line, then fires a beam straight down.
 *
 * Like hazard.c and barrier.c, this module owns the boss's own data, movement
 * and drawing. It never touches the World: boss_update fills in a BossActions
 * "to do" list (shots to fire, bombs to drop...) and the World carries it out,
 * because the World owns the bullet pools, the hazards and the events.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "render/texture.h"   /* Texture, for the hull sprite */

typedef enum BossState {
    BOSS_NONE,       /* no boss (every normal wave) */
    BOSS_ENTERING,   /* flying down into place during the wave intro */
    BOSS_FIGHTING,
    BOSS_DYING,      /* core destroyed: chain of explosions, then gone */
} BossState;

typedef enum BossLaser {
    LASER_IDLE,
    LASER_TRACKING,  /* phase 3: sliding towards the player */
    LASER_WARNING,   /* stopped; a thin warning line shows where it will fire */
    LASER_FIRING,    /* the beam is on: deadly in its column */
} BossLaser;

/* What a shot hit (boss_hit). */
typedef enum BossPart {
    BOSS_PART_NONE,
    BOSS_PART_HULL,     /* armour: no damage */
    BOSS_PART_CORE,
    BOSS_PART_TURRET,   /* either turret */
} BossPart;

enum { BOSS_TURRETS = 2, BOSS_MAX_SHOTS = 12 };

#define BOSS_HOVER_Y      300.0f   /* where it settles (the top of the sprite clears the HUD health bar) */
#define BOSS_LASER_WIDTH   60.0f   /* the beam's width (and what it can hit) */

typedef struct Boss {
    BossState state;
    int   tier;                    /* 1 on wave 4, 2 on wave 8...: gets tougher */
    Vec2  pos, prev_pos;           /* centre of the hull */
    float dir;                     /* -1 / +1: moving left / right */
    int   hp, max_hp;              /* the core */
    int   turret_hp[BOSS_TURRETS];
    int   turret_max_hp;
    int   phase;                   /* 1..3 */
    float fire_timer;              /* seconds until the next volley */
    float spawn_timer;             /* phase 2+: seconds until Splitlings */
    float bomb_timer;              /* phase 2+: seconds until it may bomb */
    BossLaser laser;
    float laser_timer;             /* tracking: time spent so far; warning/firing: time left */
    float laser_cooldown;          /* phase 3: seconds until the next laser */
    float laser_x;                 /* where the beam is / will be */
    float flash;                   /* core hit flash */
    float turret_flash[BOSS_TURRETS];
    float turret_aim[BOSS_TURRETS]; /* barrel angle, radians from straight down (+ = towards +x) */
    float time;                    /* seconds alive, for animation */
    float death_timer;             /* seconds into the death sequence */
    float next_explosion;          /* death sequence: time of the next blast */
} Boss;

/* The boss's "to do" list for one tick, filled in by boss_update. */
typedef struct BossActions {
    int   shot_count;
    Vec2  shot_pos[BOSS_MAX_SHOTS];
    Vec2  shot_dir[BOSS_MAX_SHOTS];   /* unit vectors: the World picks the speed */
    bool  spawn_splitlings;
    bool  drop_bomb;
    bool  laser_warning;              /* the warning line just appeared */
    bool  laser_fired;                /* the beam just switched on */
    int   new_phase;                  /* 0, or the phase it just entered */
    bool  explosion;                  /* death sequence: one more blast, at... */
    Vec2  explosion_pos;
    bool  finished;                   /* death sequence over: the boss is gone */
} BossActions;

/* Starts a boss above the screen; it flies down into place by itself. */
void boss_spawn(Boss *b, int tier, int core_hp, int turret_hp);

/* One tick. 'player' is where the ship is (shots are aimed at it).
 * 'attack' is false while the player is dead: it keeps moving but holds
 * fire. 'fire_rate' scales how often it shoots (difficulty). */
void boss_update(Boss *b, float dt, Vec2 player, bool attack, float fire_rate,
                 Rng *rng, BossActions *out);

/* A shot (box: centre + size) against the boss. Damages a turret or the
 * core if it hit one. Returns what it hit; '*destroyed' is set to true if
 * that hit destroyed the turret, or the core (the boss then starts dying). */
BossPart boss_hit(Boss *b, Vec2 center, Vec2 size, bool *destroyed);

bool  boss_active(const Boss *b);            /* there is a boss on screen (any state but NONE) */
bool  boss_laser_deadly(const Boss *b);      /* the beam is on right now */
Vec2  boss_turret_pos(const Boss *b, int i);  /* centre of turret i (0 = left) */
float boss_bottom(const Boss *b);            /* y of the hull's lower edge (where the beam starts) */
Vec2  boss_core_pos(const Boss *b);

/* 'hull_sprite' (borrowed, may be NULL) is the hull image; NULL draws the
 * vector hull. The turrets, core and laser are always drawn in code. */
void boss_draw(const Boss *b, Renderer *r, const Texture *hull_sprite, float alpha, float ground_y);
