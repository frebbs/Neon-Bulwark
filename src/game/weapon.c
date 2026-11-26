/* =============================================================================
 * game/weapon.c: weapon table and firing (see weapon.h)
 * ============================================================================= */

#include "game/weapon.h"

#include <SDL3/SDL.h>

/* The table. Designated initialisers ([WEAPON_RAPID] = ...) tie each row to
 * its enum value, so rows can't get out of order. Inside a row, 'levels'
 * is an array of 3 WeaponLevel structs, written as three { } blocks.
 *
 *                          cooldown max fan  fan-angle pierce auto */
static const WeaponDef WEAPON_DEFS[WEAPON_COUNT] = {
    [WEAPON_BASIC] = { "BASIC", 1500.0f, BULLET_SHOT, {
        { 0.18f,  3, 1,  0.0f, 0, false },
        { 0.18f,  3, 1,  0.0f, 0, false },
        { 0.18f,  3, 1,  0.0f, 0, false } } },
    /* Rapid fire: hold the button. Level 3 is a stream. */
    [WEAPON_RAPID] = { "RAPID", 1600.0f, BULLET_SHOT, {
        { 0.13f,  6, 1,  0.0f, 0, true },
        { 0.10f,  8, 1,  0.0f, 0, true },
        { 0.08f, 10, 1,  0.0f, 0, true } } },
    /* Spread: a fan per press. Level 3 adds hold-to-fire. Room for 3 fans. */
    [WEAPON_SPREAD] = { "SPREAD", 1500.0f, BULLET_SHOT, {
        { 0.20f,  9, 3, 11.0f, 0, false },
        { 0.20f, 15, 5,  9.0f, 0, false },
        { 0.17f, 15, 5,  9.0f, 0, true } } },
    /* Laser: a long, fast bolt that goes through 'pierce' enemies and keeps going. */
    [WEAPON_LASER] = { "LASER", 2400.0f, BULLET_LASER, {
        { 0.24f,  2, 1,  0.0f, 3, false },
        { 0.21f,  3, 1,  0.0f, 5, false },
        { 0.18f,  3, 1,  0.0f, 8, true } } },
};

const WeaponDef *weapon_def(WeaponType type)
{
    if (type < 0 || type >= WEAPON_COUNT) type = WEAPON_BASIC;
    return &WEAPON_DEFS[type];   /* the ADDRESS of a row of the table */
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
    int room = limit - (bullet_pool_count(bullets) - bullet_pool_count_kind(bullets, BULLET_DRONE));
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
        b->pierce      = lv->pierce;
        /* Only the middle shot can count as a miss: the outer shots of a fan
         * are a bonus, and missing with them shouldn't spoil a "perfect" wave. */
        b->counts_miss = may_miss && (offset == 0.0f);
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
