/* =============================================================================
 * game/particle.h: a pooled particle system for sparks, debris and rings
 *
 * Particles are small, short-lived visual bits: explosion sparks, spinning
 * debris, shock-wave rings, muzzle flashes, bullet trails. Like bullets, they
 * live in a FIXED-SIZE POOL (an array with 'alive' flags), so spawning one
 * never calls malloc, even when hundreds appear in a single frame.
 *
 * Particles are purely visual: gameplay never reads them. They still update
 * at the fixed tick rate (like everything else in the World), which keeps
 * them smooth with interpolation and makes the simulation fully repeatable.
 *
 * The system has its OWN random number generator. If effects shared the
 * gameplay RNG, tweaking an explosion (say, 20 sparks instead of 18) would
 * change which enemy shoots next, and every recorded replay would break.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"

typedef enum ParticleKind {
    PARTICLE_SPARK,   /* a streak drawn along its velocity: fast = long  */
    PARTICLE_DOT,     /* a small square that shrinks                     */
    PARTICLE_SHARD,   /* a spinning line segment (debris)                */
    PARTICLE_RING,    /* an expanding circle outline (shock wave)        */
    PARTICLE_FLASH,   /* a round glow, bright centre, soft edge (blasts) */
    PARTICLE_EMBER,   /* M12: a glowing soft dot that drifts, flickers and shrinks */
    PARTICLE_SMOKE,   /* M12: a dim soft puff that grows and fades (explosions, a burning boss) */
} ParticleKind;

typedef struct Particle {
    Vec2  pos, prev_pos;   /* prev_pos is for render interpolation           */
    Vec2  vel;             /* units per second                               */
    Color color;           /* starting colour, may be HDR (> 1.0) to glow    */
    float age, life;       /* seconds lived / seconds to live                */
    float size;            /* line width (spark, shard, ring) or dot size     */
    float length;          /* shard length                                   */
    float angle, spin;     /* shard rotation (radians) and its speed (rad/s)  */
    float radius_start, radius_end;   /* ring: grows from start to end       */
    float drag;            /* how fast it slows down (1/s); 0 = never        */
    float gravity;         /* downward acceleration (units/s^2)             */
    ParticleKind kind;
    bool  alive;
} Particle;

/* Room for 1024 particles: about 90 KB inside the World. */
enum { PARTICLE_MAX = 1024 };

typedef struct ParticleSystem {
    Particle items[PARTICLE_MAX];
    int      cursor;        /* where the next free-slot search starts */
    int      alive_count;
    Rng      rng;           /* effects-only randomness (see the top of this file) */
} ParticleSystem;

void particles_init(ParticleSystem *ps, Uint64 seed);
void particles_clear(ParticleSystem *ps);

/* Returns a zeroed, alive particle to fill in, or NULL when the pool is full
 * (the effect then just has fewer particles, which nobody will notice). The
 * pointer points INTO ps->items and is only for setting it up right now. */
Particle *particle_spawn(ParticleSystem *ps, ParticleKind kind, Vec2 pos);

void particles_update(ParticleSystem *ps, float dt);
/* 'dot' (M12) is the soft round texture (art_dot) for flashes, embers and
 * smoke; with NULL, flashes are drawn as geometry, embers as squares, and
 * there's no smoke. BORROWED, only read while drawing. */
void particles_draw(const ParticleSystem *ps, Renderer *r, float alpha, const Texture *dot);

/* --- Ready-made effects ---------------------------------------------------
 * 'color' is the effect's base (non-HDR) colour; the effects brighten it. */

/* An enemy blowing up: flash, shock-wave ring, sparks and debris. */
void particles_explosion(ParticleSystem *ps, Vec2 pos, Color color);

/* M12: one puff of a burning wreck: smoke and now and then a few embers
 * (a damaged boss trails these from its burning spots). */
void particles_damage_puff(ParticleSystem *ps, Vec2 pos);

/* The player's ship blowing up: a bigger, longer version. */
void particles_player_explosion(ParticleSystem *ps, Vec2 pos);

/* A quick upward cone of sparks where a shot leaves the gun. */
void particles_muzzle_flash(ParticleSystem *ps, Vec2 pos, Color color);

/* A few sparks: bullets colliding, a shot fizzling on the ground. 'dir_y' is
 * -1 to spray upwards, +1 downwards, 0 in every direction. */
void particles_sparks(ParticleSystem *ps, Vec2 pos, Color color, int count, float dir_y);

/* One fading segment of a bullet's trail, covering the distance the bullet
 * travels in one tick behind 'pos'. Called once per bullet per tick, the
 * segments join up into a continuous streak that fades from the tail.
 * 'life' (seconds each segment lasts) sets the trail's length. */
void particles_trail(ParticleSystem *ps, Vec2 pos, Vec2 vel, Color color, float life);

/* Walls/feature: a destroyed wall cell breaking up: a few short glowing
 * chips that tumble and fall, now and then an ember. */
void particles_debris(ParticleSystem *ps, Vec2 pos, Color color, int count);

int particles_alive(const ParticleSystem *ps);
