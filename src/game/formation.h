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
 *
 * Since M7 an enemy can also LEAVE its slot. Each enemy has a STATE:
 *
 *   ENTERING --(path done)--> IN_FORMATION    (M11: flying in at the wave start)
 *   IN_FORMATION --launch--> DIVING --(off the bottom)--> RETURNING --> IN_FORMATION
 *   FREE: a Splitter's fragment or a boss's drone, which never had a slot
 *         (it lives in one of the FORMATION_EXTRA spare slots at the end of
 *         the array). Drones steer towards Formation.drone_target_x.
 *
 * Enemies out of formation keep their own world position (pos/prev_pos) and
 * velocity; enemies in formation are still origin + local.
 * ============================================================================= */
#pragma once

#include "core/config.h"   /* WORLD_SCALE */

#include <stdbool.h>
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "game/art.h"

typedef enum EnemyType {
    ENEMY_RAY,        /* 10 points: green wing that flaps                         */
    ENEMY_HEX,        /* 20 points: amber hexagon with antennae                   */
    ENEMY_SHARD,      /* 30 points: magenta diamond                               */
    ENEMY_DIVER,      /* 25 points (x2 while diving): blue dart that swoops down  */
    ENEMY_SHIELDED,   /* 40 points: violet core in a shield ring, takes 3 hits    */
    ENEMY_SPLITTER,   /* 30 points: red bow-tie that breaks into two Splitlings   */
    ENEMY_SPLITLING,  /* 15 points: a Splitter's fast little fragment             */
    ENEMY_GUNNER,     /* 35 points: yellow turret, fires aimed shots or a spread  */
    ENEMY_DRONE,      /* 20 points: a boss's little attack craft that homes in    */
    /* M11 stage 4: */
    ENEMY_ESCORT,     /* 30 points (x2 flying): teal wingman that dives beside a leader and fires once */
    ENEMY_TELEPORTER, /* 40 points: pink ring that blinks into empty slots of the formation        */
    ENEMY_KAMIKAZE,   /* 35 points (x2 flying): orange arrow that shakes, then rams the ground     */
    ENEMY_ELITE,      /* 300 points: a mini-boss in the formation, 10 hits, aimed bursts, always drops */
    ENEMY_TYPE_COUNT
} EnemyType;

typedef enum EnemyState {
    ENEMY_IN_FORMATION,   /* in its slot: position = origin + local */
    ENEMY_DIVING,         /* swooping at the player */
    ENEMY_RETURNING,      /* came back in from the top, flying to its slot */
    ENEMY_FREE,           /* no slot (Splitlings, drones): drifts down until shot or grounded */
    ENEMY_ENTERING,       /* M11: flying in along a curve to its slot at the start of a wave */
    ENEMY_FLYBY,          /* M11 bonus stage: flying a curve across the screen and away (no slot) */
} EnemyState;

/* How a wave's enemies arrive (M11 "fly-in entrances"). */
typedef enum EntryStyle {
    ENTRY_NONE,    /* already in place when the wave starts (the classic look) */
    ENTRY_SIDES,   /* rows swoop in from the left and right in turn, dipping low first */
    ENTRY_TOP,     /* columns drop in from above, from the middle outwards, swaying */
    ENTRY_LOOP,    /* two streams come in from the top corners and loop across the screen */
    ENTRY_CROSS,   /* each half comes in from the OPPOSITE side, the streams crossing in the middle */
    ENTRY_STYLE_COUNT
} EntryStyle;

typedef struct Enemy {
    Vec2       local;       /* offset from the formation origin (its slot) */
    EnemyType  type;
    EnemyState state;
    bool       alive;
    int        hp;          /* hits still needed (1 for most types) */
    float      hit_flash;   /* > 0: just took a hit, drawn white for a moment */

    /* Used when NOT in formation: */
    Vec2       pos;         /* world position this tick */
    Vec2       prev_pos;    /* last tick (for interpolation) */
    Vec2       vel;         /* units per second */
    float      target_x;    /* DIVING: the x it swoops towards */
    int        bombs;       /* DIVING Diver: bombs it may still drop this dive (set by the World) */
    float      bomb_timer;  /* DIVING Diver: seconds until it may drop the next one */

    /* M11 stage 4, by type:
     *   Escort:     'leader' = 1 + the index of the enemy it flies beside
     *               (0 = none: it dives on its own); 'offset' = where beside
     *               it; 'bombs' = shots it may still fire this dive.
     *   Teleporter: 'timer' counts down to the next jump; 'tele_to' = 1 +
     *               the index of the slot it jumps to (0 = no jump chosen).
     *   Kamikaze:   'timer' &gt; 0 while it shakes in its slot before it goes.
     *   Elite:      'timer' counts down to its next burst. */
    int        leader;
    Vec2       offset;
    float      timer;
    int        tele_to;
    /* FLYBY (M11 bonus stage): it flies enter_from -> enter_c1 -> enter_c2
     * -> 'enter_to' (all fixed points) and is gone at the end. 'group' is
     * which flight it belongs to. */
    Vec2       enter_to;
    int        group;

    /* ENTERING (M11): a curve from 'enter_from' through two control points
     * to its slot (the slot is read live, so a weaving row still lines up).
     * It waits 'enter_delay' seconds off screen first, then 'enter_t' goes
     * from 0 to 1 along the curve. */
    Vec2       enter_from, enter_c1, enter_c2;
    float      enter_delay;
    float      enter_t;
    float      enter_time;  /* seconds the whole curve takes (longer curves take longer) */
} Enemy;

enum {
    FORMATION_COLS     = 14,   /* M11: up from 10 x 5; a wave can use any part of it */
    FORMATION_ROWS     = 7,
    FORMATION_MAX      = FORMATION_COLS * FORMATION_ROWS,   /* slots in the grid */
    FORMATION_EXTRA    = 24,                                /* spare slots for Splitlings */
    FORMATION_CAPACITY = FORMATION_MAX + FORMATION_EXTRA,   /* the whole array */
    BONUS_GROUPS       = 5,    /* M11 bonus stage: flights of... */
    BONUS_GROUP_SIZE   = 8,    /* ...this many enemies each */
};

/* Collision size of a normal enemy (Splitlings are smaller: enemy_hit_size). */
#define ENEMY_HIT_W (60.0f * WORLD_SCALE)
#define ENEMY_HIT_H (44.0f * WORLD_SCALE)

/* How a row of the grid moves (M11 "living formations"). */
typedef enum RowMove {
    ROW_GRID,    /* with the whole formation: sideways, dropping at the edges (the classic march) */
    ROW_SLIDE,   /* on its own: bounces between the screen edges at its own speed, never drops by itself */
    ROW_WEAVE,   /* with the formation, rippling up and down in a sine wave along the row */
} RowMove;

typedef struct RowMotion {
    RowMove move;
    float   speed;      /* SLIDE: x the formation's speed (1 normal, 1.5 fast) */
    float   dir;        /* SLIDE: +1 moving right, -1 moving left */
    float   x, prev_x;  /* SLIDE: the row's own horizontal origin (the grid's is origin.x) */
} RowMotion;

typedef struct Formation {
    /* index = row * FORMATION_COLS + col for the grid; FORMATION_MAX and up
     * are the spare slots. */
    Enemy enemies[FORMATION_CAPACITY];
    int   alive_count;      /* ALL living enemies, Splitlings included (0 = wave cleared) */
    Vec2  origin;
    Vec2  prev_origin;
    float direction;        /* +1 moving right, -1 moving left */
    float drop_remaining;   /* units still to descend before moving sideways again */
    float base_speed;       /* sideways speed for this wave, before the "fewer enemies" boost */
    int   grid_count;       /* enemies the grid started the wave with (shapes can have fewer than FORMATION_MAX) */
    float anim_time;
    float prev_anim_time;   /* last tick's anim_time: weaving rows are interpolated with it */
    RowMotion rows[FORMATION_ROWS];   /* how each row moves (from the WaveDef) */
    float dive_scale;       /* dive speed multiplier (the World sets it from the difficulty) */
    float drone_target_x;   /* where drones steer to (the World sets it to the ship's x each tick) */
    int   entering;         /* M11: enemies still flying in (the grid holds still until it is 0) */
    float cell_w, cell_h;   /* this wave's slot spacing (a Teleporter's new slot is worked out from it) */
    Rng   rng;              /* the formation's own random numbers (where Teleporters jump) */
    /* Teleporter jumps made during the LAST formation_update, for the World
     * to show (sparks and a sound): where each one left and arrived. */
    int   jumps;
    Vec2  jump_from[4], jump_to[4];
    /* Bonus-stage flyers that flew off the screen during the LAST update,
     * per group (the World reports them as escaped). */
    int   flew_off[BONUS_GROUPS];
    /* M11 EMP: while true, nothing moves at all (the grid, divers, drones,
     * Splitlings); only enemies still flying in, and bonus flyers, carry
     * on. The World sets it every tick. */
    bool  frozen;
} Formation;

/* A FORWARD DECLARATION: "a struct called WaveDef exists". That is enough
 * to use POINTERS to it here. The full definition is in game/wave.h, which
 * includes this file, so including it back here would go round in a circle. */
struct WaveDef;

/* Fills the formation with a fresh grid from a formation wave's cells
 * (empty cells stay empty, so shapes keep their holes). 'pressure' (0..1,
 * from wave_pressure: how far into the game we are) sets how fast it moves
 * and how low it starts. 'def' is only read. */
void formation_spawn(Formation *f, const struct WaveDef *def, float pressure);

/* M11: sends every grid enemy off screen to fly in to its slot in 'style'
 * (ENTRY_NONE leaves them in place). Call right after formation_spawn. */
void formation_begin_entry(Formation *f, EntryStyle style);

/* Puts every enemy still flying in straight into its slot (the tests use
 * it to skip the entrance). */
void formation_finish_entry(Formation *f);

/* True while an enemy waits off screen for its turn to fly in: it can't be
 * hit and isn't drawn. */
bool formation_enemy_waiting(const Enemy *e);

/* 'moving' false = the grid stays put (intro, player death) but still
 * animates; divers then fly back to their slots. Enemies out of formation
 * always move. */
void formation_update(Formation *f, float dt, bool moving);

/* World position of an enemy this tick. Takes a pointer to an enemy INSIDE f.
 * For an enemy in formation that's its slot, which depends on how its row
 * moves (grid, slide or weave). */
Vec2 formation_enemy_pos(const Formation *f, const Enemy *e);

/* Where it was LAST tick (for drawing between ticks, and for working out
 * how fast it moves: (pos - prev) / dt). */
Vec2 formation_enemy_prev_pos(const Formation *f, const Enemy *e);

/* One hit on 'e'. Returns true if that destroyed it (hp reached 0); false
 * means it only lost shield (and flashes). */
bool formation_hit(Formation *f, Enemy *e);

/* Marks an enemy destroyed. (The explosion is a particle effect, spawned by the World.) */
void formation_kill(Formation *f, Enemy *e);

/* Sends a flying enemy back to its slot: it reappears just above the top of
 * the screen and flies home (RETURNING), exactly as when a dive leaves the
 * bottom of the screen. Used when a Diver crashes, so crashing never thins
 * out the wave. Only for grid enemies (Splitlings have no slot). */
void formation_send_home(Formation *f, Enemy *e);

/* Picks an enemy to shoot: the lowest enemy IN FORMATION in a random column,
 * so enemies never shoot through their friends. NULL if there is none. */
const Enemy *formation_pick_shooter(const Formation *f, Rng *rng);

/* Sends a random Diver or Kamikaze that's in formation on a dive towards
 * 'target_x' (M11: or an Escort, when there's neither). Up to two Escorts
 * near it go along as wingmen. Returns the leader, or NULL if nobody can go. */
Enemy *formation_launch_diver(Formation *f, Rng *rng, float target_x);

/* M11 bonus stage: replaces the formation with BONUS_GROUPS flights of
 * BONUS_GROUP_SIZE enemies that fly curves across the screen (FLYBY) and
 * away. 'number' is which bonus stage of the game this is (1, 2...): later
 * ones fly faster. 'rng' picks the paths, the order and the looks. */
void formation_bonus(Formation *f, int number, Rng *rng);

/* M11 stage 4: the wingmen flying beside 'leader' (an enemy inside f). */
int formation_escort_count(const Formation *f, const Enemy *leader);

/* True for the types that leave the formation to attack (Diver, Escort,
 * Kamikaze). */
bool enemy_dives(EnemyType type);

/* How many enemies are diving or returning right now. */
int  formation_diving_count(const Formation *f);

/* Breaks a destroyed Splitter at 'pos' into two Splitlings, in spare slots.
 * Writes pointers to the new enemies into 'out' (room for 2) and returns
 * how many were made (fewer if the spare slots ran out). */
int  formation_split(Formation *f, Vec2 pos, Enemy *out[2]);

/* Launches a boss's drone at 'pos', in a spare slot. Returns it, or NULL
 * if the spare slots are full. */
Enemy *formation_add_drone(Formation *f, Vec2 pos);

/* How many drones are alive. */
int formation_drone_count(const Formation *f);

/* The y coordinate of the bottom edge of the lowest enemy IN FORMATION
 * (very negative if there is none). Divers don't count: they come back. */
float formation_lowest_y(const Formation *f);

/* An empty formation (a boss wave): no grid enemies, spare slots free for
 * the Splitlings the boss releases. */
void formation_clear(Formation *f);

Vec2  enemy_hit_size(EnemyType type);
int   enemy_max_hp(EnemyType type);
/* Points for destroying an enemy in this state (Divers are worth double
 * while diving). Not yet multiplied by the difficulty. */
int   enemy_score(EnemyType type, EnemyState state);
Color enemy_color(EnemyType type);   /* base neon colour, also used for its explosion */
/* 'art' may be NULL: then every enemy is drawn as its vector outline. */
void formation_draw(const Formation *f, Renderer *r, const Art *art, float alpha);

/* One enemy's vector shape at 'p', 'size' times its design size (for the
 * how-to-play pages). */
void formation_draw_icon(Renderer *r, EnemyType type, Vec2 p, float size, float t);

/* The image an enemy type uses (ART_COUNT: none, it's always a vector shape). */
ArtId enemy_art(EnemyType type);
