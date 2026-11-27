/* =============================================================================
 * core/events.h: the EVENT BUS (gameplay says what happened, others react)
 *
 * The game rules (game/world.c) don't play sounds or unlock achievements.
 * They only EMIT events: "an enemy was killed at x = 812", "wave 3 was
 * cleared without losing a life". Each event is a small struct, written into
 * a fixed-size queue inside the World during one tick.
 *
 * After the tick, the App DISPATCHES the queue: every event is handed to
 * every LISTENER that subscribed (the sound player, the achievement system).
 * The rules never know who's listening, so new listeners (a stats screen,
 * Steam achievements...) can be added without touching gameplay code.
 *
 *     world_update --emit--> EventQueue --dispatch--> EventBus --> listeners
 *
 * A listener is a FUNCTION POINTER plus a 'void *ctx': an untyped pointer to
 * whatever data that listener needs (the Audio mixer, the Achievements
 * struct). The bus just stores the pointer and passes it back; only the
 * listener knows what it really points to. This "callback + user data" pair
 * is how C does what other languages do with closures or objects.
 *
 * No malloc anywhere: the queue and the listener list are fixed arrays.
 * ============================================================================= */
#pragma once

#include <stdbool.h>

/* Everything gameplay can report. Names (for data files) come from
 * event_type_name / event_type_from_name, in the same order. */
typedef enum EventType {
    EVT_GAME_STARTED,    /* a new game began (also after "play again") */
    EVT_WAVE_STARTED,    /* wave 'wave' is about to start (value 1: it starts again after the invaders landed) */
    EVT_WAVE_CLEARED,    /* every enemy of wave 'wave' destroyed; see flawless/perfect */
    EVT_SHOT_FIRED,      /* the player fired; value = the WeaponType (0 = basic gun) */
    EVT_SHOT_MISSED,     /* a player shot left the top of the screen */
    EVT_ENEMY_FIRED,     /* an enemy fired; value = its EnemyType, or ENEMY_TYPE_COUNT for the boss */
    EVT_ENEMY_KILLED,    /* value = the EnemyType */
    EVT_ENEMY_DAMAGED,   /* a hit that didn't destroy it (a Shielded lost shield); value = EnemyType */
    EVT_ENEMY_DIVE,      /* a Diver left the formation */
    EVT_ENEMY_SPAWNED,   /* a new enemy appeared mid-wave (a Splitling); value = EnemyType */
    EVT_ENEMY_ESCAPED,   /* an enemy left play without being shot (a Splitling hit the ground or crashed) */
    EVT_ENEMY_CRASHED,   /* a flying enemy crashed into a barrier or the ship; value = EnemyType. NOT a kill:
                          * no points, no kill achievements. A Diver survives and flies back to its slot;
                          * a Splitling is gone (EVT_ENEMY_ESCAPED is sent for it too). */
    EVT_SHOT_CLASH,      /* a player shot destroyed an enemy shot */
    EVT_BOMB_SHOT,       /* a player shot destroyed a bomb (value 0), missile (1) or mine (2) in the air (NOT a shot clash) */
    EVT_BULLET_FIZZLE,   /* an enemy shot hit the ground line */
    EVT_PLAYER_HIT,      /* the player lost a life; value = 0 shot/rammed, 1 invaders landed, 2 bomb, blast or missile, 3 boss laser or beam */
    EVT_BOMB_DROPPED,    /* a diving Diver dropped a bomb */
    EVT_BLAST,           /* something exploded; value = 0 Splitling, 1 bomb, 2 mine, 3 Kamikaze (M11) */
    EVT_BARRIER_HIT,     /* a shot hit a barrier segment; value = 0 player shot, 1 enemy shot */
    EVT_BARRIER_BROKEN,  /* barrier segments destroyed; value = how many */
    /* The boss (game/boss.h). */
    EVT_BOSS_APPEARED,   /* a boss wave began; value = tier (1 on wave 4, 2 on wave 8...) */
    EVT_BOSS_ARMOR_HIT,  /* a player shot bounced off the Bastion's shield (value 1) */
    EVT_BOSS_DAMAGED,    /* a player shot hurt it; value = 0 core, 1 a part, 2 the hull (less damage) */
    EVT_BOSS_TURRET_DESTROYED,
    EVT_BOSS_PHASE,      /* it got angrier; value = the new phase (2 or 3) */
    EVT_BOSS_LASER_WARNING, /* the warning line appeared at x */
    EVT_BOSS_LASER_FIRED,   /* the beam switched on at x */
    EVT_BOSS_EXPLOSION,  /* one blast of its death sequence */
    EVT_BOSS_DEFEATED,   /* its core was destroyed; value = tier */
    EVT_MISSILE_LAUNCHED, /* a boss fired a homing missile */
    EVT_MINE_DROPPED,    /* a boss dropped a mine */
    /* Power-ups (M9, game/pickup.h, game/weapon.h). */
    EVT_PICKUP_DROPPED,  /* a capsule dropped from a destroyed enemy; value = its PickupType */
    EVT_POWERUP_COLLECTED, /* the ship caught a capsule; value = its PickupType */
    EVT_POWERUP_EXPIRED, /* a timed power-up ran out; value = its PickupType (a weapon, or DRONES / SLOWMO) */
    EVT_SPECIAL_STORED,  /* a caught special went into a storage slot; value = its PickupType */
    EVT_STORAGE_FULL,    /* a special was caught with every slot full: points instead; value = PickupType */
    EVT_SLOT_SELECTED,   /* the player chose another slot; value = the slot index */
    EVT_SPECIAL_USED,    /* the player used a stored special; value = its PickupType */
    EVT_SPECIAL_DENIED,  /* USE pressed but it can't be used now (empty, or shield already up) */
    EVT_SHIELD_BROKEN,   /* the shield took a hit and popped (the ship survived) */
    /* Bonuses (M9 stage 3). */
    EVT_COMBO_CHANGED,   /* the kill multiplier changed; value = the new one (1 = the chain broke) */
    EVT_EXTRA_LIFE,      /* a life was gained; value 0 = score threshold, 1 = a 1-UP capsule */
    EVT_MEDAL_COLLECTED, /* a medal was caught; value = the points it gave (before difficulty) */
    EVT_MEDAL_LOST,      /* a medal hit the ground and broke the medal chain */
    EVT_CARRIER_APPEARED, /* the bonus carrier entered the screen */
    EVT_CARRIER_DAMAGED, /* a shot hit the carrier without bringing it down */
    EVT_CARRIER_DESTROYED, /* the carrier was shot down (points and a capsule) */
    EVT_CARRIER_ESCAPED, /* the carrier got across */
    /* Upgrades (M9 stage 4). */
    EVT_UPGRADE_OFFERED, /* the pick screen opened after a boss; value = cards offered */
    EVT_UPGRADE_SELECTED, /* the player moved to another card; value = its index */
    EVT_UPGRADE_CHOSEN,  /* an upgrade was taken; value = its UpgradeId */
    EVT_SCORE_CHANGED,   /* value = points just added ('score' is the new total) */
    EVT_GAME_OVER,       /* 'score' and 'wave' are the final ones */
    /* M11 stage 4. */
    EVT_ENEMY_TELEPORTED, /* a Teleporter jumped to another slot; x = where it arrived */
    EVT_BONUS_STARTED,   /* a bonus stage began (after a boss); value = which one this game (1, 2...) */
    EVT_BONUS_GROUP,     /* a whole bonus flight was shot down; value = the flight's index */
    EVT_BONUS_ENDED,     /* a bonus stage is over; value = how many were hit; 'perfect' = all of them */
    EVT_WAVE_EVENT_WARNING, /* a wave event is about to happen; value = its WaveEventType */
    EVT_WAVE_EVENT_STARTED, /* ...and now it does; value = its WaveEventType */
    EVT_METEOR_DESTROYED,   /* the player shot a meteor down; value = 1 big, 0 small */
    EVT_SHIP_OVERHEATED,    /* the solar flare caught the ship in the open: its gun is jammed for a while */
    EVT_WAVE_EVENT_ENDED,   /* a wave event is over and the ship lived through it; value = its WaveEventType */
    EVT_BONUS_HIT,          /* a bonus-stage flyer was shot down; value = the type it looks like (not a kill) */
    EVT_WALLS_UPGRADED,     /* walls/feature: this wave's walls are a better tier; value = the WallTier */
    EVT_COUNT
} EventType;

/* One event. Besides the type-specific 'value', every event carries a
 * SNAPSHOT of the game at that moment (wave, lives, score, difficulty), so
 * a listener never has to reach back into the World to make sense of it. */
typedef struct GameEvent {
    EventType type;
    int   value;        /* meaning depends on 'type' (see above) */
    float x;            /* where it happened, in game units (for stereo panning) */
    int   wave;
    int   lives;        /* lives left AFTER the event */
    int   score;
    int   difficulty;   /* a Difficulty value */
    int   mode;         /* M13: a GameMode value (an int, like difficulty: core/ doesn't include game/) */
    bool  flawless;     /* EVT_WAVE_CLEARED, EVT_BOSS_DEFEATED: no life lost during the wave */
    bool  perfect;      /* EVT_WAVE_CLEARED: no shot missed during the wave */
    bool  cheated;      /* a dev cheat was used this game: achievements ignore the event */
} GameEvent;

/* --------------------------------------------------------------------------
 * The queue: events of ONE tick
 * -------------------------------------------------------------------------- */

/* Far more than one tick normally produces. The smart bomb (M9) is the
 * worst case: a full wave destroyed at once. Each kill is 2-5 events
 * (killed, points, combo, a drop, an extra life) and a Splitter adds its
 * two children (spawned, then killed by the same bomb). M14 review: a full
 * 14 x 7 grid of Splitters needed ~280 and overflowed the old 256 (losing
 * the "wave cleared" event). 1024 leaves room for that four times over;
 * test_powerups checks the worst grid drops nothing. */
enum { EVENT_QUEUE_MAX = 1024 };

typedef struct EventQueue {
    GameEvent items[EVENT_QUEUE_MAX];
    int       count;
    int       dropped;   /* events lost because the queue was full (should stay 0) */
} EventQueue;

void events_clear(EventQueue *q);

/* Copies '*e' into the queue. Returns false (and counts a drop) if full.
 * 'const GameEvent *': we only read the caller's event, never change it. */
bool events_push(EventQueue *q, const GameEvent *e);

/* --------------------------------------------------------------------------
 * The bus: who listens
 * -------------------------------------------------------------------------- */

/* The type of a listener function. Read it as: "EventListener is a POINTER
 * to a function that takes (void *, const GameEvent *) and returns nothing". */
typedef void (*EventListener)(void *ctx, const GameEvent *e);

enum { EVENT_BUS_MAX_LISTENERS = 8 };

typedef struct EventBus {
    struct {
        EventListener fn;
        void         *ctx;   /* BORROWED: the bus never frees it */
    } listeners[EVENT_BUS_MAX_LISTENERS];
    int count;
} EventBus;

void event_bus_init(EventBus *bus);

/* Adds a listener. 'ctx' must stay valid as long as the bus is used (in the
 * game it points into App, which outlives everything). Returns false if
 * the list is full. */
bool event_bus_subscribe(EventBus *bus, EventListener fn, void *ctx);

/* Sends every event in 'q', oldest first, to every listener in the order
 * they subscribed. The queue is not changed. */
void event_bus_dispatch(const EventBus *bus, const EventQueue *q);

/* "enemy_killed" etc., for data files and logs. NULL / EVT_COUNT if unknown. */
const char *event_type_name(EventType type);
EventType   event_type_from_name(const char *name);
