/* =============================================================================
 * game/boss.h: the bosses of the boss waves (4, 8, 12...)
 *
 * Six boss TYPES share one Boss struct and one set of rules; what differs
 * is DATA (a BossTypeInfo row: size, parts, colours, sprite) and each
 * type's ATTACK SCRIPT (which weapons it uses in which phase, in boss.c):
 *
 *   CORE WARDEN       2 turrets: aimed fans -> + bombs, Splitlings -> + tracking laser
 *   HIVE CARRIER      2 hangar bays: drones -> + drifting mines -> + drone swarm
 *   PRISM LANCE       no parts: arc bursts -> + aimed triples -> + sweeping beam
 *   HELIX DREADNOUGHT 2 emitter pods: sprinkler -> + arcs, 3 arms -> + counter-sprinkler
 *   STINGER FRIGATE   2 missile pods: fans + homing missiles -> + mines -> + missile salvo
 *   BASTION           a rotating shield ring: arc bursts -> + drones -> + missiles, faster shield
 *
 * Common to all:
 *  - the HULL can be hit too: less damage the further from the core;
 *  - up to two destructible PARTS (turrets, bays, pods). Destroying one
 *    silences the weapon it carries;
 *  - the CORE is the weak spot (most damage); its hit points are the boss's health;
 *  - three PHASES by core health (above 60%, above 30%, the rest). The
 *    last phase adds the type's SPECIAL weapon.
 * A VARIANT (FORTIFIED, BROOD, LANCER, GUNSHIP) can be rolled on top of any type.
 *
 * Like hazard.c and barrier.c, this module owns the boss's own data, movement
 * and drawing (boss_draw.c). It never touches the World: boss_update fills in
 * a BossActions "to do" list (shots, drones, mines, missiles...) and the World
 * carries it out, because the World owns the pools, the hazards and the events.
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include <SDL3/SDL.h>      /* Uint64 */
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "render/texture.h"   /* Texture, for the hull sprite */

typedef enum BossType {
    BOSS_WARDEN,
    BOSS_HIVE,
    BOSS_PRISM,
    BOSS_HELIX,
    BOSS_STINGER,
    BOSS_BASTION,
    BOSS_TYPE_COUNT
} BossType;

/* What a boss's destructible parts are (drawn differently, same rules). */
typedef enum BossPartKind {
    PART_TURRET,    /* Warden: a gun that aims and fires fans */
    PART_BAY,       /* Hive: a hangar that launches drones   */
    PART_POD,       /* Helix: a spiral emitter; Stinger: a missile pod */
} BossPartKind;

enum { BOSS_PARTS = 2, BOSS_MAX_SHOTS = 48, BOSS_MAX_SPAWNS = 4 };

/* One row per boss type: everything about it that is just a number.
 * Offsets are from the hull's centre (Boss.pos), in game units. They were
 * measured on each hull sprite (the parts sit in its sockets) at full size;
 * boss_type_info hands out a copy with every size and offset already
 * multiplied by the type's 'scale', so the rest of the code never has to. */
typedef struct BossTypeInfo {
    const char  *name;          /* "CORE WARDEN" */
    const char  *key;           /* "warden": its name in data files */
    Vec2         hull_size;     /* armour hit box */
    Vec2         core_offset;   /* where the core is drawn */
    Vec2         core_hit_offset, core_hit_size;
    bool         core_channel;  /* shots can fly up a channel in the hull to the core (Warden) */
    float        core_radius;   /* drawn size of the core orb */
    int          part_count;    /* 0..BOSS_PARTS */
    BossPartKind part_kind;
    Vec2         part_offset[BOSS_PARTS];
    Vec2         part_size;     /* hit box of each part */
    float        hover_y;       /* where it settles */
    float        sprite_width;  /* drawn width of its hull sprite, game units */
    Color        hull_color;    /* vector outline colour */
    Color        part_color;
    float        bottom;        /* y of the hull's lower edge, from its centre (beams start here) */
    float        art_top;       /* how far its art reaches ABOVE its centre */
    float        scale;         /* drawn and hit size (1 = as measured). Shrunk so the art stays
                                 * below the HUD's boss bar */
} BossTypeInfo;

/* The lowest point of the HUD's boss health bar and name: no boss art may
 * reach above this, even at the top of its hover bob (checked by a test). */
#define BOSS_UI_BOTTOM   190.0f
#define BOSS_BOB           10.0f   /* the hover bob: +- this many units */

const BossTypeInfo *boss_type_info(BossType t);   /* WARDEN if out of range */
BossType boss_type_from_key(const char *key);     /* BOSS_TYPE_COUNT if unknown */

/* Boss VARIANTS (M8): a twist on any type, rolled per boss wave by the
 * generator (or named in a wave file). The numbers live in one table in
 * boss.c (boss_variant_info). */
typedef enum BossVariant {
    BOSS_VARIANT_STANDARD,
    BOSS_VARIANT_FORTIFIED,  /* parts twice as tough, a little less core (no parts: more core) */
    BOSS_VARIANT_BROOD,      /* releases Splitlings from phase 1, often */
    BOSS_VARIANT_LANCER,     /* its special weapon one phase earlier, and more often */
    BOSS_VARIANT_GUNSHIP,    /* more shots in every pattern, faster, less core */
    BOSS_VARIANT_COUNT
} BossVariant;

typedef struct BossVariantInfo {
    const char *name;           /* "" for the standard one; shown after the boss's name */
    float core_hp_scale;        /* x the core's health (bosses with parts)    */
    float core_hp_scale_solo;   /* x the core's health (bosses with no parts) */
    float part_hp_scale;        /* x each part's health     */
    float attack_scale;         /* x the time between attacks (smaller = more often) */
    int   extra_shots;          /* more shots per fan (rings: x3, spirals: +1 arm, missiles: +1) */
    float splitling_interval;   /* seconds between Splitling releases (0 = only the Warden's own) */
    int   special_phase;        /* first phase with the type's special weapon */
    float special_cooldown;     /* x the special weapon's cooldown */
} BossVariantInfo;

const BossVariantInfo *boss_variant_info(BossVariant v);   /* STANDARD if out of range */

typedef enum BossState {
    BOSS_NONE,       /* no boss (every normal wave) */
    BOSS_ENTERING,   /* flying down into place during the wave intro */
    BOSS_FIGHTING,
    BOSS_DYING,      /* core destroyed: chain of explosions, then gone */
} BossState;

/* Each hull's SILHOUETTE, measured on its sprite (tools/boss_profiles.py
 * writes game/boss_shapes.c). For each of BOSS_PROFILE_COLUMNS columns across
 * the sprite: the top and bottom of the drawing, from the sprite's centre,
 * in units of the sprite's drawn width (top > bottom: an empty column).
 * Shots hit the hull exactly where its outline is drawn (on round
 * bosses they vanished well below the outline when the hull was a box). */
enum { BOSS_PROFILE_COLUMNS = 48 };
typedef struct BossProfile {
    float top[BOSS_PROFILE_COLUMNS];
    float bottom[BOSS_PROFILE_COLUMNS];
} BossProfile;
extern const BossProfile BOSS_PROFILES[];   /* BOSS_TYPE_COUNT entries, in boss_shapes.c */

/* The beam weapons: the Warden's tracking laser (straight down) and the
 * Prism's sweeping beam (an angle that swings across the screen). */
typedef enum BossLaser {
    LASER_IDLE,
    LASER_TRACKING,  /* Warden: sliding over the player */
    LASER_WARNING,   /* a warning line shows where it will fire */
    LASER_FIRING,    /* the beam is on: deadly */
} BossLaser;

/* What a shot hit (boss_hit). */
typedef enum BossPart {
    BOSS_PART_NONE,
    BOSS_PART_HULL,     /* the hull: some damage, less towards the edges */
    BOSS_PART_SHIELD,   /* the Bastion's shield ring: no damage */
    BOSS_PART_CORE,
    BOSS_PART_TURRET,   /* either part (turret, bay or pod) */
} BossPart;

#define BOSS_LASER_WIDTH   (60.0f * WORLD_SCALE)   /* the Warden's beam: its width (and what it can hit) */
#define BOSS_BEAM_WIDTH    (34.0f * WORLD_SCALE)   /* the Prism's sweeping beam */
#define BOSS_SHIELD_SEGMENTS 12    /* the Bastion's ring: segments, of which some are gaps */

typedef struct Boss {
    BossState   state;
    BossType    type;
    BossVariant variant;
    int   tier;                    /* 1 for the first boss of a game, 2 for the second...: gets tougher */
    Vec2  pos, prev_pos;           /* centre of the hull */
    float dir;                     /* -1 / +1: moving left / right */
    int   hp, max_hp;              /* the core */
    int   turret_hp[BOSS_PARTS];   /* each part (only part_count of them are used) */
    int   turret_max_hp;
    int   phase;                   /* 1..3 */
    float fire_timer;              /* seconds until the main attack (fan, ring...) */
    float alt_timer;               /* seconds until the second weapon (drones, mines, missiles...) */
    float spawn_timer;             /* seconds until Splitlings */
    float bomb_timer;              /* Warden phase 2+: seconds until it may bomb */
    float spiral_angle;            /* Helix: where the spiral arms point now (radians) */
    float spiral_timer;            /* Helix: seconds until the next spiral shot */
    float shield_angle;            /* Bastion: how far the shield ring has turned */
    int   pod_turn;                /* Stinger phase 1: which pod fires next (0 / 1) */
    BossLaser laser;
    float laser_timer;             /* tracking: time spent so far; warning/firing: time left */
    float laser_cooldown;          /* seconds until the next special */
    float laser_x;                 /* Warden: where the beam is / will be */
    float beam_angle;              /* Prism: the beam's angle from straight down (radians) */
    float beam_from, beam_to;      /* Prism: the sweep runs from this angle to that one */
    float flash;                   /* core hit flash */
    float turret_flash[BOSS_PARTS];
    float turret_aim[BOSS_PARTS];  /* Warden: barrel angle, radians from straight down (+ = towards +x) */
    float time;                    /* seconds alive, for animation */
    float death_timer;             /* seconds into the death sequence */
    float next_explosion;          /* death sequence: time of the next blast */
} Boss;

/* The boss's "to do" list for one tick, filled in by boss_update. */
typedef struct BossActions {
    int   shot_count;
    Vec2  shot_pos[BOSS_MAX_SHOTS];
    Vec2  shot_dir[BOSS_MAX_SHOTS];   /* unit vectors */
    float shot_speed[BOSS_MAX_SHOTS]; /* x the World's boss shot speed (spirals and rings are slower) */
    bool  volley_sound;               /* play one "fire" sound for these shots */
    int   drone_count;                /* launch drones at... */
    Vec2  drone_pos[BOSS_MAX_SPAWNS];
    int   mine_count;                 /* drop mines at... */
    Vec2  mine_pos[BOSS_MAX_SPAWNS];
    int   missile_count;              /* fire homing missiles from..., heading... */
    Vec2  missile_pos[BOSS_MAX_SPAWNS];
    Vec2  missile_dir[BOSS_MAX_SPAWNS];
    bool  spawn_splitlings;
    bool  drop_bomb;
    bool  laser_warning;              /* a warning line just appeared */
    bool  laser_fired;                /* a beam just switched on */
    int   new_phase;                  /* 0, or the phase it just entered */
    bool  explosion;                  /* death sequence: one more blast, at... */
    Vec2  explosion_pos;
    bool  finished;                   /* death sequence over: the boss is gone */
} BossActions;

/* Starts a boss above the screen; it flies down into place by itself. */
void boss_spawn(Boss *b, BossType type, int tier, BossVariant variant, int core_hp, int turret_hp);

/* One tick. 'player' is where the ship is (shots are aimed at it).
 * 'attack' is false while the player is dead: it keeps moving but holds
 * fire. 'fire_rate' scales how often it shoots (difficulty). */
void boss_update(Boss *b, float dt, Vec2 player, bool attack, float fire_rate,
                 Rng *rng, BossActions *out);

/* A shot (box: centre + size) against the boss. Returns what it hit.
 * Parts lose 1 hp. The core loses BOSS_CORE_DAMAGE for a hit on the core,
 * and 3..1 for a hit anywhere on the hull (more near the core, less towards
 * the edges); the shield (Bastion) does nothing. '*damage' says how much
 * the core lost; '*destroyed' is true if the hit destroyed the part, or
 * the core (the boss then starts dying). */
#define BOSS_CORE_DAMAGE 4
BossPart boss_hit(Boss *b, Vec2 center, Vec2 size, bool *destroyed, int *damage);

/* Direct damage to the core, not from a shot (the smart bomb, M9). Only
 * while it's fighting. Returns true if that destroyed it (it starts dying). */
bool boss_damage(Boss *b, int damage);

bool  boss_active(const Boss *b);            /* there is a boss on screen (any state but NONE) */
/* The lowest point of the hull's drawing at screen x, or -1e9 if the hull
 * doesn't reach that x (from its silhouette, BOSS_PROFILES). */
float boss_hull_bottom_at(const Boss *b, float x);
bool  boss_laser_deadly(const Boss *b);      /* the Warden's beam is on right now */
bool  boss_beam_deadly(const Boss *b);       /* the Prism's sweeping beam is on right now */
Vec2  boss_beam_origin(const Boss *b);       /* where the sweeping beam starts */
Vec2  boss_beam_dir(const Boss *b);          /* unit vector along the sweeping beam */
Vec2  boss_turret_pos(const Boss *b, int i); /* centre of part i (0 = left) */
float boss_bottom(const Boss *b);            /* y of the hull's lower edge (where beams start) */
Vec2  boss_core_pos(const Boss *b);

/* M12: where the boss is burning: none while it's healthy, one below 85 %
 * of its core health, two in phase 2, four in phase 3. Fixed spots on its
 * hull (hashed from the type), so they move with it. Writes up to 4
 * positions to 'out' and returns how many. Visual only. */
int   boss_damage_spots(const Boss *b, Vec2 out[4]);
int   boss_part_count(const Boss *b);

/* The Bastion's shield: is segment i (0..BOSS_SHIELD_SEGMENTS-1) solid?
 * (Some are always gaps; the ring turns, so the gaps move.) */
bool  boss_shield_solid(int i);
#define BOSS_SHIELD_RX 70.0f   /* the ring is an ellipse (the sprite is seen at an angle) */
#define BOSS_SHIELD_RY 40.0f

/* 'beam_stop' is how far the sweeping beam reaches (it stops at the first
 * wall in its way; the World works that out). 'hull_sprite' (borrowed, may
 * be NULL) is the type's hull image; NULL draws the vector hull. The parts,
 * core, shield and beams are always drawn in code. (boss_draw.c) */
void boss_draw(const Boss *b, Renderer *r, const Texture *hull_sprite, float alpha,
               float ground_y, float beam_stop);
