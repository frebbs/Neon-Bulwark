/* =============================================================================
 * game/weapon.c: weapon table and firing (see weapon.h)
 * ============================================================================= */

#include "game/weapon.h"

#include <SDL3/SDL.h>
#include "core/tuning.h"   /* tune.*: the gameplay numbers */

/* The table. Designated initialisers ([WEAPON_RAPID] = ...) tie each row to
 * its enum value, so rows can't get out of order. Inside a row, 'levels'
 * is an array of 3 WeaponLevel structs, written as three { } blocks.
 *
 *                          cooldown max fan  fan-angle pierce auto */
/* The names, bullet kinds and which levels fire while the button is held.
 * Every number (shot speed, and per level the cooldown, shots on screen,
 * shots per trigger, fan angle, pierce) is in data/tuning.cfg (M16):
 * weapon_shot_speed, weapon_<name>_<field> (one column per level). */
static WeaponDef WEAPON_DEFS[WEAPON_COUNT] = {
    [WEAPON_BASIC] = { .name = "BASIC", .kind = BULLET_SHOT, .levels = {
        { .auto_fire = false },
        { .auto_fire = false },
        { .auto_fire = false } } },
    [WEAPON_RAPID] = { .name = "RAPID", .kind = BULLET_SHOT, .levels = {
        { .auto_fire = true },
        { .auto_fire = true },
        { .auto_fire = true } } },
    [WEAPON_SPREAD] = { .name = "SPREAD", .kind = BULLET_SHOT, .levels = {
        { .auto_fire = false },
        { .auto_fire = false },
        { .auto_fire = true } } },
    [WEAPON_LASER] = { .name = "LASER", .kind = BULLET_LASER, .levels = {
        { .auto_fire = false },
        { .auto_fire = false },
        { .auto_fire = true } } },
};
/* M16: the per-level numbers of each weapon, from the tuning file. A table
 * of POINTERS to the rows of tune (one per weapon), so the fill below can
 * use the same code for every weapon. */
static void fill_levels(WeaponDef *p, int w)
{
    const float *cooldown[WEAPON_COUNT] = { tune.weapon_basic_cooldown, tune.weapon_rapid_cooldown, tune.weapon_spread_cooldown, tune.weapon_laser_cooldown };
    const int *max_shots[WEAPON_COUNT] = { tune.weapon_basic_max_shots, tune.weapon_rapid_max_shots, tune.weapon_spread_max_shots, tune.weapon_laser_max_shots };
    const int *shots[WEAPON_COUNT] = { tune.weapon_basic_shots, tune.weapon_rapid_shots, tune.weapon_spread_shots, tune.weapon_laser_shots };
    const float *fan_degrees[WEAPON_COUNT] = { tune.weapon_basic_fan_degrees, tune.weapon_rapid_fan_degrees, tune.weapon_spread_fan_degrees, tune.weapon_laser_fan_degrees };
    const int *pierce[WEAPON_COUNT] = { tune.weapon_basic_pierce, tune.weapon_rapid_pierce, tune.weapon_spread_pierce, tune.weapon_laser_pierce };
    for (int l = 0; l < WEAPON_MAX_LEVEL; l++) {
        p->levels[l].cooldown = cooldown[w][l];
        p->levels[l].max_shots = max_shots[w][l];
        p->levels[l].shots = shots[w][l];
        p->levels[l].fan_degrees = fan_degrees[w][l];
        p->levels[l].pierce = pierce[w][l];
    }
}

/* M16: a row of WEAPON_DEFS with its numbers filled in from the tuning file
 * (data/tuning.cfg), so the code never reads a stale copy. Every use of the
 * table goes through here. */
static const WeaponDef *WEAPON_DEFS_row(int i)
{
    WeaponDef *p = &WEAPON_DEFS[i];
    const int k = i;   /* its column in the tuning file */
    p->shot_speed = tune.weapon_shot_speed[k];
    fill_levels(p, i);
    return p;
}



const WeaponDef *weapon_def(WeaponType type)
{
    if (type < 0 || type >= WEAPON_COUNT) type = WEAPON_BASIC;
    return WEAPON_DEFS_row(type);   /* the ADDRESS of a row of the table */
}

const WeaponLevel *weapon_level(WeaponType type, int level)
{
    /* Levels count from 1 for people, but arrays count from 0. */
    int index = SDL_clamp(level, 1, WEAPON_MAX_LEVEL) - 1;
    return &weapon_def(type)->levels[index];
}

/* One volley from 'muzzle' under an on-screen limit of 'limit' gun shots.
 * 'may_miss' false: none of its shots can count as a miss. */
static int fire_volley(WeaponType type, int level, BulletPool *bullets, Vec2 muzzle, int limit, bool may_miss)
{
    const WeaponDef   *def = weapon_def(type);
    const WeaponLevel *lv  = weapon_level(type, level);

    /* Room left under this weapon's on-screen limit. A fan that doesn't
     * fully fit isn't fired at all: half a fan would look like a bug. */
    /* Drone shots (M9) are the drones' own business: they don't use up the gun's limit. */
    int room = limit - (shots2d_count(bullets) - shots2d_count_kind(bullets, BULLET_DRONE));
    if (room < lv->shots) {
        return 0;
    }

    int spawned = 0;
    for (int i = 0; i < lv->shots; i++) {
        /* Shot i's angle off vertical: the fan is centred, so for 5 shots
         * the offsets are -2, -1, 0, +1, +2 times the fan angle. */
        float offset  = (float)i - (float)(lv->shots - 1) * 0.5f;
        float radians = offset * lv->fan_degrees * SDL_PI_F / 180.0f;
        Vec2  vel     = vec2(SDL_sinf(radians) * def->shot_speed, -SDL_cosf(radians) * def->shot_speed);
        Bullet *b = bullet_spawn(bullets, muzzle, vel);
        if (b == NULL) break;   /* the pool itself is full */
        b->kind        = def->kind;
        b->user      = lv->pierce;   /* the enemies it may still pass through */
        /* Only the middle shot can count as a miss: the outer shots of a fan
         * are a bonus, and missing with them shouldn't spoil a "perfect" wave. */
        b->flags = (may_miss && offset == 0.0f) ? BULLET_COUNTS_MISS : 0u;
        spawned++;
    }
    return spawned;
}

int weapon_fire(WeaponType type, int level, BulletPool *bullets, Vec2 muzzle, int extra_shots)
{
    return fire_volley(type, level, bullets, muzzle, weapon_level(type, level)->max_shots + extra_shots, true);
}

int weapon_fire_twin(WeaponType type, int level, BulletPool *bullets, Vec2 muzzle, int extra_shots, float gap)
{
    /* Twice the room, and only the left volley's middle shot can be a miss
     * (so a twin ship isn't punished twice for one missed press). */
    int limit = 2 * (weapon_level(type, level)->max_shots + extra_shots);
    int left  = fire_volley(type, level, bullets, vec2(muzzle.x - gap, muzzle.y), limit, true);
    int right = fire_volley(type, level, bullets, vec2(muzzle.x + gap, muzzle.y), limit, false);
    return left + right;
}
