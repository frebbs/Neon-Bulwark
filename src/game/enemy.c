/* =============================================================================
 * game/enemy.c: what each enemy type is (sizes, hit points, scores, looks)
 *
 * Small per-type lookups the rules and the drawing share: hit box, hit
 * points, points (double while diving), colour and sprite. Declared in
 * formation.h. Split out of formation.c in M14.
 * ============================================================================= */

#include "game/formation.h"
#include "game/formation_internal.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

static const Color ENEMY_COLORS[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]       = { 0.35f, 1.0f, 0.45f, 1.0f },   /* neon green   */
    [ENEMY_HEX]       = { 1.0f, 0.75f, 0.15f, 1.0f },   /* neon amber   */
    [ENEMY_SHARD]     = { 1.0f, 0.25f, 0.8f, 1.0f },    /* neon magenta */
    [ENEMY_DIVER]     = { 0.25f, 0.55f, 1.0f, 1.0f },   /* electric blue */
    [ENEMY_SHIELDED]  = { 0.7f, 0.4f, 1.0f, 1.0f },     /* violet       */
    [ENEMY_SPLITTER]  = { 1.0f, 0.3f, 0.2f, 1.0f },     /* hot red      */
    [ENEMY_SPLITLING] = { 1.0f, 0.45f, 0.3f, 1.0f },    /* lighter red  */
    [ENEMY_GUNNER]    = { 0.95f, 1.0f, 0.3f, 1.0f },    /* acid yellow  */
    [ENEMY_DRONE]     = { 1.0f, 0.75f, 0.35f, 1.0f },   /* pale amber   */
    [ENEMY_ESCORT]     = { 0.2f, 1.0f, 0.8f, 1.0f },    /* teal         */
    [ENEMY_TELEPORTER] = { 1.0f, 0.45f, 1.0f, 1.0f },   /* orchid pink  */
    [ENEMY_KAMIKAZE]   = { 1.0f, 0.55f, 0.1f, 1.0f },   /* hot orange   */
    [ENEMY_ELITE]      = { 1.0f, 0.2f, 0.45f, 1.0f },   /* crimson      */
};
/* ---------------------------------------------------------------------------
 * Drawing with sprites (generated images). The images are still, so a bit
 * of code-driven motion stands in for the vector shapes' animation:
 * Rays flap (squash and stretch), Hexes pulse brighter, Shards rock,
 * Divers turn to face where they fly, Splitters strain apart, Splitlings
 * spin, Gunners recoil, and the Shielded keep their live shield ring.
 * --------------------------------------------------------------------------- */

/* Which image each enemy type uses. ART_COUNT would mean "no sprite"
 * (drawn as its vector shape). */
static const ArtId ENEMY_ART[ENEMY_TYPE_COUNT] = {
    [ENEMY_RAY]       = ART_RAY,
    [ENEMY_HEX]       = ART_HEX,
    [ENEMY_SHARD]     = ART_SHARD,
    [ENEMY_DIVER]     = ART_DIVER,
    [ENEMY_SHIELDED]  = ART_SHIELDED,
    [ENEMY_SPLITTER]  = ART_SPLITTER,
    [ENEMY_SPLITLING] = ART_SPLITLING,
    [ENEMY_GUNNER]    = ART_GUNNER,
    [ENEMY_DRONE]      = ART_DRONE,   /* M11 art round */
    [ENEMY_ESCORT]     = ART_ESCORT,
    [ENEMY_TELEPORTER] = ART_TELEPORTER,
    [ENEMY_KAMIKAZE]   = ART_KAMIKAZE,
    [ENEMY_ELITE]      = ART_ELITE,
};

bool enemy_dives(EnemyType type)
{
    return type == ENEMY_DIVER || type == ENEMY_ESCORT || type == ENEMY_KAMIKAZE;
}

Vec2 enemy_hit_size(EnemyType type)
{
    if (type == ENEMY_SPLITLING) return vec2(tune.splitling_hit_w * WORLD_SCALE, tune.splitling_hit_h * WORLD_SCALE);
    if (type == ENEMY_DRONE)     return vec2(tune.enemy_drone_hit_w * WORLD_SCALE, tune.enemy_drone_hit_h * WORLD_SCALE);
    if (type == ENEMY_ELITE)     return vec2(tune.enemy_hit_w * tune.elite_size, tune.enemy_hit_h * tune.elite_size);
    return vec2(tune.enemy_hit_w, tune.enemy_hit_h);
}

int enemy_max_hp(EnemyType type)
{
    if (type == ENEMY_SHIELDED) return tune.enemy_shielded_hp;
    if (type == ENEMY_ELITE)    return tune.enemy_elite_hp;
    return 1;
}

/* The points for a type, before any bonus. */
static int base_score(EnemyType type)
{
    /* A switch over an enum: with -Wall the compiler warns if we forget a case. */
    switch (type) {
    case ENEMY_RAY:       return tune.enemy_score_ray;
    case ENEMY_HEX:       return tune.enemy_score_hex;
    case ENEMY_SHARD:     return tune.enemy_score_shard;
    case ENEMY_DIVER:     return tune.enemy_score_diver;
    case ENEMY_SHIELDED:  return tune.enemy_score_shielded;
    case ENEMY_SPLITTER:  return tune.enemy_score_splitter;
    case ENEMY_SPLITLING: return tune.enemy_score_splitling;
    case ENEMY_GUNNER:    return tune.enemy_score_gunner;
    case ENEMY_DRONE:     return tune.enemy_score_drone;
    case ENEMY_ESCORT:     return tune.enemy_score_escort;
    case ENEMY_TELEPORTER: return tune.enemy_score_teleporter;
    case ENEMY_KAMIKAZE:   return tune.enemy_score_kamikaze;
    case ENEMY_ELITE:      return tune.enemy_score_elite;
    case ENEMY_TYPE_COUNT: break;
    }
    return 0;
}

int enemy_score(EnemyType type, EnemyState state)
{
    int points = base_score(type);
    /* Double for a Diver, Escort or Kamikaze caught mid-dive, and (M11) for
     * anything shot while it is still flying in: a reward for getting stuck
     * in early. */
    if ((enemy_dives(type) && state == ENEMY_DIVING) || state == ENEMY_ENTERING) points *= 2;
    return points;
}

Color enemy_color(EnemyType type)
{
    return ENEMY_COLORS[type];
}

ArtId enemy_art(EnemyType type)
{
    return (type >= 0 && type < ENEMY_TYPE_COUNT) ? ENEMY_ART[type] : ART_COUNT;
}
