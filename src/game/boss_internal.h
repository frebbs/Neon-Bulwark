/* =============================================================================
 * game/boss_internal.h: helpers SHARED by boss.c and boss_attack.c (M14)
 *
 * Only the boss's own .c files include this; the rest of the game uses
 * boss.h.
 * ============================================================================= */
#pragma once

#include "game/boss.h"
#include "core/rng.h"

#define BEAM_COOLDOWN       6.0f

/* How each boss aims its fans, by tier: the first boss of a game is an
 * introduction, later ones bring the full pattern. max_angle limits how far
 * from straight down a fan may aim: a narrow limit means a ship can hide
 * behind a wall, a wide one lets the boss shoot sideways round it. */
typedef struct FireStyle {
    int   fan[4];           /* shots per volley, by phase (index 0 unused) */
    float spread;           /* radians between the shots of a fan */
    float max_angle;        /* radians: the aim is clamped to +/- this from straight down */
    float interval_scale;   /* x the volley interval (bigger = slower) */
} FireStyle;

/* ---------------------------------------------------------------------------
 * 3. Attack scripts, one per type. 'rate' turns a base interval into this
 * boss's: x the variant's attack scale, / the difficulty's fire rate.
 * --------------------------------------------------------------------------- */

typedef struct AttackCtx {
    float dt;
    Vec2  player;
    float rate;      /* multiply base intervals by this */
    int   extra;     /* the variant's extra shots */
    Rng  *rng;
} AttackCtx;

/* --- in game/boss.c --- */
/* ---------------------------------------------------------------------------
 * Small helpers
 * --------------------------------------------------------------------------- */
const BossTypeInfo    *boss_info(const Boss *b);
const BossVariantInfo *boss_variant(const Boss *b);

/* --- in game/boss_attack.c --- */
/* An arc of 'count' shots across the spray arc, minus a gap of exactly
 * 'gap' shots around 'gap_angle' (the gap is placed beside the ship). */
void boss_add_arc(BossActions *out, Vec2 from, int count, int gap, float gap_angle, float speed);
/* The unit vector for an angle measured from straight down (+y), positive
 * towards +x: (sin a, cos a). */
Vec2 boss_aim_dir(float angle_from_down);
/* The angle from 'from' to 'target', measured from straight down, clamped
 * to +/- max_angle. atan2(x, y) (note: x first) gives exactly that. Shared
 * by the shots and the Warden's barrels, so a barrel always points where
 * its shots can go. */
float boss_aim_angle(Vec2 from, Vec2 target, float max_angle);
const FireStyle *boss_fire_style(const Boss *b);
/* Counts a timer down; true (and the timer restarts at 'interval') when it
 * runs out. 'interval' is already scaled for difficulty and variant. */
bool boss_tick_timer(float *timer, float dt, float interval);
/* The special weapon is unlocked in this phase (variant LANCER: one earlier). */
bool boss_special_ready(const Boss *b);
void boss_attack_warden(Boss *b, const AttackCtx *c, BossActions *out);
void boss_attack_hive(Boss *b, const AttackCtx *c, BossActions *out);
void boss_attack_prism(Boss *b, const AttackCtx *c, BossActions *out);
void boss_attack_helix(Boss *b, const AttackCtx *c, BossActions *out);
void boss_attack_stinger(Boss *b, const AttackCtx *c, BossActions *out);
void boss_attack_bastion(Boss *b, const AttackCtx *c, BossActions *out);
