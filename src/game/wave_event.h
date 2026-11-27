/* =============================================================================
 * game/wave_event.h: wave events (M11 stage 6): meteor showers, EMPs and
 * solar flares
 *
 * Now and then a formation wave is interrupted by something that happens
 * to EVERYONE on the field. Each one is announced first (a warning banner
 * and a sound), then runs for a few seconds:
 *
 *   METEORS  rocks fall at an angle for a few seconds. They hit the ship
 *            (like a bomb) and blow chunks out of walls; shoot them for
 *            points. Where each will land is marked on the ground.
 *   EMP      a pulse sweeps down the screen: every enemy freezes (no
 *            moving, no firing, no dives) and Shielded enemies lose their
 *            shields, but the ship's power-up weapon is knocked out too.
 *   FLARE    a band of solar fire sweeps down the screen. Every enemy it
 *            passes takes a hit; the ship is safe in the shade of a wall
 *            (or behind its shield), out in the open its gun overheats.
 *
 * This module owns the event's timeline and the meteors (a fixed pool,
 * no allocation). The World decides what they hit and what that costs,
 * like it does for the bombs in hazard.c.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"
#include "game/art.h"

typedef enum WaveEventType {
    WEVENT_NONE,
    WEVENT_METEORS,
    WEVENT_EMP,
    WEVENT_FLARE,
    WEVENT_COUNT
} WaveEventType;

typedef enum WaveEventStage {
    WEV_WAITING,   /* the wave has started; the event comes later */
    WEV_WARNING,   /* the banner is up: it's about to happen */
    WEV_ACTIVE,    /* happening now */
    WEV_DONE,      /* over for this wave */
} WaveEventStage;

enum { METEOR_MAX = 24 };
#define METEOR_COUNT 14   /* rocks in one shower (in the header since M14, so the tests can count them) */

typedef struct Meteor {
    bool  alive;
    Vec2  pos, prev_pos;
    Vec2  vel;
    float radius;   /* hit radius in game units (big ones take 2 shots) */
    int   hp;
    float spin;     /* its drawn rotation, radians */
} Meteor;

typedef struct WaveEvent {
    WaveEventType  type;
    WaveEventStage stage;
    float          timer;        /* seconds left in this stage */
    float          stage_time;   /* seconds spent in this stage */
    /* Meteors. */
    Meteor meteors[METEOR_MAX];
    int    to_spawn;             /* meteors still to come this shower */
    float  spawn_timer;          /* seconds until the next one */
    /* The flare: the y of its sweeping front, this tick and last. */
    float  flare_y, prev_flare_y;
} WaveEvent;

/* How long each part lasts, in seconds. */
#define WEVENT_WARNING_TIME  2.5f
#define METEOR_SHOWER_TIME   7.0f
#define EMP_TIME             4.5f
#define FLARE_SWEEP_TIME     2.2f
#define FLARE_BAND           140.0f   /* how tall the band of fire is, in game units */
#define FLARE_OVERHEAT       3.0f     /* seconds the ship's gun stays jammed */

/* The data-file word for an event ("meteors", "emp", "flare", "none") and
 * back (WEVENT_COUNT if it isn't one). */
const char   *wave_event_key(WaveEventType type);
WaveEventType wave_event_from_key(const char *key);
/* The banner text ("METEOR SHOWER"...). */
const char   *wave_event_title(WaveEventType type);

/* Sets up this wave's event: 'type' (WEVENT_NONE for none) will start
 * 'delay' seconds into the wave. Clears any meteors. */
void wave_event_reset(WaveEvent *ev, WaveEventType type, float delay);

/* Advances the timeline by 'dt'. Returns the stage it ENTERED this tick
 * (WEV_WARNING or WEV_ACTIVE or WEV_DONE), or -1 if it didn't change, so the
 * World can react once. 'fall_speed' scales the meteors' speed (the
 * difficulty's shot speed); 'ground_y' is where they fizzle; 'rng' places
 * them. */
int  wave_event_update(WaveEvent *ev, float dt, float fall_speed, float ground_y, Rng *rng);

/* True while the event is happening (ACTIVE). */
bool wave_event_active(const WaveEvent *ev, WaveEventType type);

int  wave_event_meteor_count(const WaveEvent *ev);

/* Draws the meteors and the flare band ('alpha' interpolates). The banner
 * is the HUD's job. 'soft' = reduce flashing: the flare is a gentle glow.
 * 'art' (M12) gives the meteor sprites and the soft dot; NULL: outlines. */
void wave_event_draw(const WaveEvent *ev, Renderer *r, const Art *art, float alpha, bool soft);
