/* =============================================================================
 * game/boss.c: the bosses' rules: movement, phases, weapons, hits (see boss.h)
 *
 * Drawing is in boss_draw.c. This file is split into:
 *  1. the data tables (types and variants),
 *  2. weapon helpers that add shots/drones/mines/missiles to the to-do list
 *     (sprays, arcs and sprinklers, only ever fire DOWNWARDS, from the hull's
 *     lower edge, so no shot starts inside the boss or flies off the top),
 *  3. one ATTACK SCRIPT per boss type (attack_warden, attack_hive...),
 *  4. the shared rules: spawning, movement, phases, the beams, hits, death.
 * ============================================================================= */

#include "game/boss.h"

#include <stdlib.h>   /* abs */
#include <string.h>
#include "core/config.h"

#define ENTER_SPEED       330.0f   /* flying in: in place before the 1.8 s wave intro ends (the
                                      lowest, the Stinger at 385, takes 1.6 s from y -150) */
#define PATROL_SPEED      150.0f   /* side to side, x1 / x1.3 / x1.6 by phase */
#define TRACK_SPEED       420.0f   /* Warden phase 3: sliding over the player before a laser */
#define TURRET_TURN_SPEED   1.6f   /* radians per second the Warden's barrels can swing */
#define TURRET_BARREL      34.0f   /* barrel tip, from the turret's centre (x the type's scale) */
#define SIDE_MARGIN       230.0f   /* how close the hull's centre comes to the screen edges (at least) */
#define TRACK_TIME_MIN      0.5f   /* tracks at least this long...                */
#define TRACK_TIME_MAX      2.0f   /* ...and at most this long, stopping early once over the ship */
#define WARNING_TIME        0.9f   /* the warning line: long enough to get out of the way */
#define FIRING_TIME         0.6f
#define LASER_COOLDOWN      4.5f
#define BEAM_WARNING_TIME   1.1f   /* Prism: warning line before the sweep */
#define BEAM_SWEEP_TIME     2.4f   /* Prism: the sweep itself */
#define BEAM_SWEEP_ANGLE    0.95f  /* Prism: it sweeps from -this to +this radians (about 55 degrees) */
#define BEAM_COOLDOWN       6.0f
#define DEATH_TIME          2.2f
#define DEATH_BLAST_GAP     0.12f

/* ---------------------------------------------------------------------------
 * 1. Data
 * --------------------------------------------------------------------------- */

/* One row per BossType. The positions were measured on each hull sprite
 * (tools: flood-fill centroids of the holes in the image; see
 * assets/SOURCES.md), so the code-drawn core and parts sit in the sprite's
 * sockets. The core's HIT box reaches down towards the hull's bottom edge:
 * shots come from below and must be able to fly up the middle to it. */
static const BossTypeInfo TYPES[BOSS_TYPE_COUNT] = {
    [BOSS_WARDEN] = {
        .name = "CORE WARDEN", .key = "warden",
        .hull_size = { 500.0f, 150.0f }, .core_offset = { 0.0f, 6.0f },
        .core_hit_offset = { 0.0f, 32.0f }, .core_hit_size = { 64.0f, 86.0f }, .core_channel = true,
        .core_radius = 26.0f,
        .part_count = 2, .part_kind = PART_TURRET,
        .part_offset = { { -121.0f, 70.0f }, { 121.0f, 70.0f } }, .part_size = { 64.0f, 50.0f },
        .hover_y = 335.0f, .art_top = 144.0f, .scale = 0.9f, .sprite_width = 624.0f, .bottom = 105.0f,
        .hull_color = { 0.75f, 0.3f, 1.0f, 1.0f }, .part_color = { 1.0f, 0.6f, 0.15f, 1.0f },
    },
    [BOSS_HIVE] = {
        .name = "HIVE CARRIER", .key = "hive",
        .hull_size = { 600.0f, 200.0f }, .core_offset = { 11.0f, 43.0f },
        .core_hit_offset = { 11.0f, 80.0f }, .core_hit_size = { 76.0f, 110.0f }, .core_channel = true,
        .core_radius = 28.0f,
        .part_count = 2, .part_kind = PART_BAY,
        .part_offset = { { -122.0f, 54.0f }, { 142.0f, 52.0f } }, .part_size = { 70.0f, 50.0f },
        .hover_y = 330.0f, .art_top = 138.0f, .scale = 0.9f, .sprite_width = 640.0f, .bottom = 120.0f,
        .hull_color = { 1.0f, 0.55f, 0.12f, 1.0f }, .part_color = { 1.0f, 0.85f, 0.3f, 1.0f },
    },
    [BOSS_PRISM] = {
        .name = "PRISM LANCE", .key = "prism",
        .hull_size = { 150.0f, 360.0f }, .core_offset = { 0.0f, 10.0f },
        .core_hit_offset = { 0.0f, 95.0f }, .core_hit_size = { 50.0f, 190.0f }, .core_channel = true,
        .core_radius = 22.0f,
        .part_count = 0,
        .hover_y = 360.0f, .art_top = 184.0f, .scale = 0.85f, .sprite_width = 260.0f, .bottom = 184.0f,
        .hull_color = { 0.3f, 0.95f, 1.0f, 1.0f }, .part_color = { 0.8f, 1.0f, 1.0f, 1.0f },
    },
    [BOSS_HELIX] = {
        .name = "HELIX DREADNOUGHT", .key = "helix",
        .hull_size = { 420.0f, 330.0f }, .core_offset = { 6.0f, 3.0f },
        .core_hit_offset = { 6.0f, 90.0f }, .core_hit_size = { 70.0f, 180.0f }, .core_channel = true,
        .core_radius = 30.0f,
        .part_count = 2, .part_kind = PART_POD,
        .part_offset = { { -212.0f, 3.0f }, { 214.0f, 4.0f } }, .part_size = { 60.0f, 60.0f },
        .hover_y = 355.0f, .art_top = 177.0f, .scale = 0.85f, .sprite_width = 560.0f, .bottom = 165.0f,
        .hull_color = { 0.3f, 1.0f, 0.45f, 1.0f }, .part_color = { 0.75f, 1.0f, 0.35f, 1.0f },
    },
    [BOSS_STINGER] = {
        .name = "STINGER FRIGATE", .key = "stinger",
        .hull_size = { 330.0f, 300.0f }, .core_offset = { 1.0f, 3.0f },
        .core_hit_offset = { 1.0f, 100.0f }, .core_hit_size = { 56.0f, 200.0f }, .core_channel = true,
        .core_radius = 22.0f,
        .part_count = 2, .part_kind = PART_POD,
        .part_offset = { { -115.0f, 25.0f }, { 117.0f, 25.0f } }, .part_size = { 50.0f, 50.0f },
        .hover_y = 385.0f, .art_top = 219.0f, .scale = 0.82f, .sprite_width = 360.0f, .bottom = 210.0f,
        .hull_color = { 1.0f, 0.2f, 0.35f, 1.0f }, .part_color = { 1.0f, 0.55f, 0.65f, 1.0f },
    },
    [BOSS_BASTION] = {
        /* The core sits inside the shield ring, so its hit box is just the
         * core itself: shots must get through a gap in the ring to reach it. */
        .name = "BASTION", .key = "bastion",
        .hull_size = { 480.0f, 300.0f }, .core_offset = { -1.0f, -4.0f },
        .core_hit_offset = { -1.0f, -4.0f }, .core_hit_size = { 52.0f, 52.0f }, .core_channel = true,
        .core_radius = 24.0f,
        .part_count = 0,
        .hover_y = 365.0f, .art_top = 197.0f, .scale = 0.82f, .sprite_width = 520.0f, .bottom = 170.0f,
        .hull_color = { 1.0f, 0.8f, 0.2f, 1.0f }, .part_color = { 0.3f, 1.0f, 0.9f, 1.0f },
    },
};

/* How fast each type patrols, x PATROL_SPEED (a fortress is slow). */
static const float PATROL_SCALE[BOSS_TYPE_COUNT] = {
    [BOSS_WARDEN] = 1.0f, [BOSS_HIVE] = 0.8f, [BOSS_PRISM] = 1.2f,
    [BOSS_HELIX] = 0.7f, [BOSS_STINGER] = 1.3f, [BOSS_BASTION] = 0.5f,
};

/* Every size and offset of 'in' multiplied by its scale (hover height and
 * colours stay as they are). */
static BossTypeInfo scaled_copy(const BossTypeInfo *in)
{
    BossTypeInfo out = *in;   /* copy the whole struct, then fix the sizes */
    float k = in->scale * WORLD_SCALE;   /* the type's own scale, x the world's (M11) */
    out.scale = k;                       /* so everything that uses info->scale gets both */
    out.hull_size       = vec2_scale(in->hull_size, k);
    out.core_offset     = vec2_scale(in->core_offset, k);
    out.core_hit_offset = vec2_scale(in->core_hit_offset, k);
    out.core_hit_size   = vec2_scale(in->core_hit_size, k);
    out.core_radius     = in->core_radius * k;
    out.part_size       = vec2_scale(in->part_size, k);
    for (int i = 0; i < BOSS_PARTS; i++) out.part_offset[i] = vec2_scale(in->part_offset[i], k);
    out.sprite_width    = in->sprite_width * k;
    out.bottom          = in->bottom * k;
    out.art_top         = in->art_top * k;
    return out;
}

int boss_damage_spots(const Boss *b, Vec2 out[4])
{
    if (b->state != BOSS_FIGHTING || b->max_hp <= 0) return 0;
    int n = b->phase >= 3 ? 4 : b->phase == 2 ? 2 : (b->hp * 100 < b->max_hp * 85 ? 1 : 0);
    Vec2 half = vec2_scale(boss_type_info(b->type)->hull_size, 0.36f);
    for (int k = 0; k < n; k++) {
        /* Two pseudo-random numbers per spot from its index and the type:
         * the same boss always burns in the same places. */
        Uint32 h = (Uint32)(k * 2654435761u) ^ (Uint32)((int)b->type * 40503 + 17);
        h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
        float fx = (float)(h & 0xFFFFu) / 65535.0f * 2.0f - 1.0f;
        float fy = (float)((h >> 16) & 0xFFFFu) / 65535.0f * 2.0f - 1.0f;
        out[k] = vec2(b->pos.x + fx * half.x, b->pos.y + fy * half.y * 0.7f);
    }
    return n;
}

const BossTypeInfo *boss_type_info(BossType t)
{
    /* The scaled table is built once, on first use. 'static' inside a
     * function: these variables live for the whole program (not on the
     * stack), so the pointer we return stays valid. The game logic runs on
     * one thread, so building it lazily is safe. */
    static BossTypeInfo scaled[BOSS_TYPE_COUNT];
    static bool ready = false;
    if (!ready) {
        for (int i = 0; i < BOSS_TYPE_COUNT; i++) scaled[i] = scaled_copy(&TYPES[i]);
        ready = true;
    }
    if (t < 0 || t >= BOSS_TYPE_COUNT) t = BOSS_WARDEN;
    return &scaled[t];
}

BossType boss_type_from_key(const char *key)
{
    for (int t = 0; t < BOSS_TYPE_COUNT; t++) {
        if (SDL_strcasecmp(key, TYPES[t].key) == 0) return (BossType)t;
    }
    return BOSS_TYPE_COUNT;
}

/* One row per BossVariant. Designated initialisers ([BOSS_VARIANT_...] =)
 * keep each row next to its name, so the table can't get out of step with
 * the enum. */
static const BossVariantInfo VARIANTS[BOSS_VARIANT_COUNT] = {
    /*                         name        core  solo  parts attack extra split special cd  */
    [BOSS_VARIANT_STANDARD]  = { "",          1.0f,  1.0f, 1.0f, 1.0f,  0, 0.0f, 3, 1.0f },
    [BOSS_VARIANT_FORTIFIED] = { "FORTIFIED", 0.85f, 1.3f, 2.0f, 1.0f,  0, 0.0f, 3, 1.0f },
    [BOSS_VARIANT_BROOD]     = { "BROOD",     0.9f,  0.9f, 1.0f, 1.1f,  0, 4.5f, 3, 1.0f },
    [BOSS_VARIANT_LANCER]    = { "LANCER",    1.0f,  1.0f, 1.0f, 1.15f, 0, 0.0f, 2, 0.75f },
    [BOSS_VARIANT_GUNSHIP]   = { "GUNSHIP",   0.85f, 0.85f, 1.0f, 0.8f, 2, 0.0f, 3, 1.0f },
};

const BossVariantInfo *boss_variant_info(BossVariant v)
{
    if (v < 0 || v >= BOSS_VARIANT_COUNT) v = BOSS_VARIANT_STANDARD;
    return &VARIANTS[v];
}

/* Which of the Bastion's 12 shield segments are solid: three gaps, spread
 * round the ring. As it turns, a gap comes past the bottom now and then. */
bool boss_shield_solid(int i)
{
    i = ((i % BOSS_SHIELD_SEGMENTS) + BOSS_SHIELD_SEGMENTS) % BOSS_SHIELD_SEGMENTS;
    return i != 0 && i != 4 && i != 8;
}

/* ---------------------------------------------------------------------------
 * Small helpers
 * --------------------------------------------------------------------------- */

static const BossTypeInfo    *info(const Boss *b)    { return boss_type_info(b->type); }
static const BossVariantInfo *variant(const Boss *b) { return boss_variant_info(b->variant); }

bool  boss_active(const Boss *b)       { return b->state != BOSS_NONE; }
bool  boss_laser_deadly(const Boss *b) { return b->state == BOSS_FIGHTING && b->type == BOSS_WARDEN && b->laser == LASER_FIRING; }
bool  boss_beam_deadly(const Boss *b)  { return b->state == BOSS_FIGHTING && b->type == BOSS_PRISM && b->laser == LASER_FIRING; }
float boss_bottom(const Boss *b)       { return b->pos.y + info(b)->bottom; }
Vec2  boss_core_pos(const Boss *b)     { return vec2_add(b->pos, info(b)->core_offset); }
int   boss_part_count(const Boss *b)   { return info(b)->part_count; }
Vec2  boss_beam_origin(const Boss *b)  { return vec2(b->pos.x, boss_bottom(b)); }

Vec2 boss_turret_pos(const Boss *b, int i)
{
    return vec2_add(b->pos, info(b)->part_offset[SDL_clamp(i, 0, BOSS_PARTS - 1)]);
}

/* The unit vector for an angle measured from straight down (+y), positive
 * towards +x: (sin a, cos a). */
static Vec2 aim_dir(float angle_from_down)
{
    return vec2(SDL_sinf(angle_from_down), SDL_cosf(angle_from_down));
}

Vec2 boss_beam_dir(const Boss *b)
{
    return aim_dir(b->beam_angle);
}

/* A unit vector turned by 'angle' radians (the standard 2D rotation). */
static Vec2 rotate(Vec2 v, float angle)
{
    float c = SDL_cosf(angle), s = SDL_sinf(angle);
    return vec2(v.x * c - v.y * s, v.x * s + v.y * c);
}

/* The angle from 'from' to 'target', measured from straight down, clamped
 * to +/- max_angle. atan2(x, y) (note: x first) gives exactly that. Shared
 * by the shots and the Warden's barrels, so a barrel always points where
 * its shots can go. */
static float aim_angle(Vec2 from, Vec2 target, float max_angle)
{
    Vec2 to = vec2_sub(target, from);
    float angle_from_down = SDL_atan2f(to.x, SDL_max(to.y, 1.0f));
    return SDL_clamp(angle_from_down, -max_angle, max_angle);
}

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

static const FireStyle FIRE_STYLES[] = {
    { { 0, 1, 3, 3 }, 0.12f, 0.44f, 1.3f },   /* tier 1: about 25 degrees */
    { { 0, 3, 5, 5 }, 0.18f, 0.75f, 1.1f },   /* tier 2: about 43 degrees */
    { { 0, 3, 5, 5 }, 0.22f, 1.20f, 1.0f },   /* tier 3+: about 69 degrees */
};
enum { FIRE_STYLE_COUNT = sizeof FIRE_STYLES / sizeof FIRE_STYLES[0] };

static const FireStyle *fire_style(const Boss *b)
{
    return &FIRE_STYLES[SDL_clamp(b->tier - 1, 0, FIRE_STYLE_COUNT - 1)];
}

/* ---------------------------------------------------------------------------
 * 2. Weapons: each adds to the to-do list (and stops quietly when it's full)
 * --------------------------------------------------------------------------- */

static void add_shot(BossActions *out, Vec2 from, Vec2 dir, float speed)
{
    if (out->shot_count >= BOSS_MAX_SHOTS) return;
    out->shot_pos[out->shot_count]   = from;
    out->shot_dir[out->shot_count]   = dir;
    out->shot_speed[out->shot_count] = speed;
    out->shot_count++;
}

/* A fan of 'count' shots from 'from', centred on the direction to 'target'
 * (never more than the tier's aim limit from straight down), 'spread'
 * radians apart. */
static void add_fan(const Boss *b, BossActions *out, Vec2 from, Vec2 target, int count, float spread)
{
    Vec2 aim = aim_dir(aim_angle(from, target, fire_style(b)->max_angle));
    for (int i = 0; i < count; i++) {
        float angle = ((float)i - (float)(count - 1) * 0.5f) * spread;
        add_shot(out, from, rotate(aim, angle), 1.0f);
    }
    out->volley_sound = true;
}

/* Sprays (rings and spirals) only ever fire into this ARC: +-70 degrees
 * either side of straight down. (They used to fill a full circle: half the
 * shots flew off the top and sides, and the boss flew through its own
 * bullets when it moved.) */
#define SPRAY_HALF_ARC 1.22f

/* An ARC BURST: 'count' shots spread evenly across the downward arc, except
 * a GAP of 'gap' neighbouring shots around 'gap_angle' (from straight
 * down): the way through. */
static void add_arc(BossActions *out, Vec2 from, int count, int gap, float gap_angle, float speed)
{
    float step = 2.0f * SPRAY_HALF_ARC / (float)(count - 1);
    /* The shot nearest the gap's angle, then skip it and its neighbours. */
    int centre = (int)SDL_roundf((gap_angle + SPRAY_HALF_ARC) / step);
    for (int i = 0; i < count; i++) {
        if (abs(i - centre) <= gap / 2) continue;
        add_shot(out, from, aim_dir(-SPRAY_HALF_ARC + (float)i * step), speed);
    }
    out->volley_sound = true;
}

/* Where to leave the gap in an arc burst: beside the ship (20-50 degrees
 * off where it is, seen from the boss), so the player has to MOVE to it,
 * and always inside the arc. */
static float arc_gap_angle(Rng *rng, Vec2 from, Vec2 player)
{
    float at_player = aim_angle(from, player, SPRAY_HALF_ARC);
    float offset = rng_float_range(rng, 0.35f, 0.9f) * (rng_float01(rng) < 0.5f ? -1.0f : 1.0f);
    if (SDL_fabsf(at_player + offset) > SPRAY_HALF_ARC - 0.15f) offset = -offset;   /* bounce back inside */
    return SDL_clamp(at_player + offset, -SPRAY_HALF_ARC + 0.15f, SPRAY_HALF_ARC - 0.15f);
}

/* Where sprays leave the boss: just below the middle of its lower edge, so
 * a shot never starts inside the hull. */
static Vec2 spray_muzzle(const Boss *b)
{
    return vec2(b->pos.x + info(b)->core_offset.x, boss_bottom(b) - 6.0f);
}

static void add_drone(BossActions *out, Vec2 at)
{
    if (out->drone_count < BOSS_MAX_SPAWNS) out->drone_pos[out->drone_count++] = at;
}

static void add_mine(BossActions *out, Vec2 at)
{
    if (out->mine_count < BOSS_MAX_SPAWNS) out->mine_pos[out->mine_count++] = at;
}

static void add_missile(BossActions *out, Vec2 at, Vec2 dir)
{
    if (out->missile_count < BOSS_MAX_SPAWNS) {
        out->missile_pos[out->missile_count] = at;
        out->missile_dir[out->missile_count] = dir;
        out->missile_count++;
    }
}

static bool part_alive(const Boss *b, int i) { return i < info(b)->part_count && b->turret_hp[i] > 0; }

static int parts_alive(const Boss *b)
{
    int n = 0;
    for (int i = 0; i < info(b)->part_count; i++) n += part_alive(b, i) ? 1 : 0;
    return n;
}

/* Counts a timer down; true (and the timer restarts at 'interval') when it
 * runs out. 'interval' is already scaled for difficulty and variant. */
static bool tick_timer(float *timer, float dt, float interval)
{
    *timer -= dt;
    if (*timer > 0.0f) return false;
    *timer = interval;
    return true;
}

/* The special weapon is unlocked in this phase (variant LANCER: one earlier). */
static bool special_ready(const Boss *b)
{
    return b->phase >= variant(b)->special_phase;
}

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

static void attack_warden(Boss *b, const AttackCtx *c, BossActions *out)
{
    /* Volleys (not while the laser is warming up or firing: one threat at a time). */
    if (b->laser == LASER_IDLE || b->laser == LASER_TRACKING) {
        static const float INTERVAL[4] = { 0.0f, 1.5f, 1.2f, 1.0f };   /* by phase */
        const FireStyle *style = fire_style(b);
        if (tick_timer(&b->fire_timer, c->dt, INTERVAL[b->phase] * style->interval_scale * c->rate)) {
            int fan = style->fan[b->phase] + c->extra;
            for (int i = 0; i < BOSS_PARTS; i++) {
                if (!part_alive(b, i)) continue;
                /* From the barrel's tip: turret centre + barrel length along its aim. */
                Vec2 muzzle = vec2_add(boss_turret_pos(b, i), vec2_scale(aim_dir(b->turret_aim[i]), TURRET_BARREL * info(b)->scale));
                add_fan(b, out, muzzle, c->player, fan, style->spread);
            }
            if (parts_alive(b) == 0) {   /* both turrets gone: the core shoots instead */
                add_fan(b, out, vec2_add(boss_core_pos(b), vec2(0.0f, 40.0f * WORLD_SCALE)), c->player, SDL_min(fan, 3), style->spread);
            }
        }
    }
    if (b->phase >= 2 && tick_timer(&b->bomb_timer, c->dt, 2.5f)) {
        if (SDL_fabsf(c->player.x - b->pos.x) < 140.0f && b->laser == LASER_IDLE) out->drop_bomb = true;
        else b->bomb_timer = 0.2f;   /* not over the ship: look again soon */
    }
    /* The special: the tracking laser (started here, run by update_beams). */
    if (special_ready(b) && b->laser == LASER_IDLE && tick_timer(&b->laser_cooldown, c->dt, 1000.0f)) {
        b->laser = LASER_TRACKING;
        b->laser_timer = 0.0f;
    }
}

static void attack_hive(Boss *b, const AttackCtx *c, BossActions *out)
{
    static const float SHOT_INTERVAL[4]  = { 0.0f, 2.0f, 1.7f, 1.4f };
    static const float DRONE_INTERVAL[4] = { 0.0f, 4.5f, 3.8f, 3.2f };
    Vec2 core = boss_core_pos(b);
    if (tick_timer(&b->fire_timer, c->dt, SHOT_INTERVAL[b->phase] * c->rate)) {
        add_fan(b, out, spray_muzzle(b), c->player, 2 + c->extra, 0.2f);
    }
    /* Each bay still standing launches a drone. */
    if (tick_timer(&b->alt_timer, c->dt, DRONE_INTERVAL[b->phase] * c->rate)) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (part_alive(b, i)) add_drone(out, vec2_add(boss_turret_pos(b, i), vec2(0.0f, 30.0f * WORLD_SCALE)));
        }
    }
    if (b->phase >= 2 && tick_timer(&b->bomb_timer, c->dt, 3.5f * c->rate)) {
        add_mine(out, vec2_add(core, vec2(rng_float_range(c->rng, -60.0f, 60.0f), 70.0f)));
    }
    /* The special: a swarm of four drones from the core. */
    if (special_ready(b) && tick_timer(&b->laser_cooldown, c->dt, 9.0f * variant(b)->special_cooldown * c->rate)) {
        for (int k = 0; k < 4; k++) add_drone(out, vec2_add(core, vec2(-90.0f + 60.0f * (float)k, 60.0f)));
    }
}

static void attack_prism(Boss *b, const AttackCtx *c, BossActions *out)
{
    if (b->laser != LASER_IDLE) return;   /* the sweep is the only threat while it runs */
    static const float RING_INTERVAL[4] = { 0.0f, 2.4f, 2.0f, 1.8f };
    if (tick_timer(&b->fire_timer, c->dt, RING_INTERVAL[b->phase] * c->rate)) {
        Vec2 tip = spray_muzzle(b);
        add_arc(out, tip, 11 + 2 * c->extra, 2, arc_gap_angle(c->rng, tip, c->player), 0.55f);
    }
    if (b->phase >= 2 && tick_timer(&b->alt_timer, c->dt, 1.6f * c->rate)) {
        add_fan(b, out, vec2(b->pos.x, boss_bottom(b)), c->player, 3 + c->extra, 0.15f);
    }
    /* The special: the sweeping beam. It starts on the far side from the
     * player and sweeps across, so it always has to be dodged or hidden from. */
    if (special_ready(b) && tick_timer(&b->laser_cooldown, c->dt, BEAM_COOLDOWN * variant(b)->special_cooldown * c->rate)) {
        float side = (c->player.x < b->pos.x) ? 1.0f : -1.0f;
        b->beam_from  = side * BEAM_SWEEP_ANGLE;
        b->beam_to    = -side * BEAM_SWEEP_ANGLE;
        b->beam_angle = b->beam_from;
        b->laser = LASER_WARNING;
        b->laser_timer = BEAM_WARNING_TIME;
        out->laser_warning = true;
    }
}

static void attack_helix(Boss *b, const AttackCtx *c, BossActions *out)
{
    /* The spiral runs in bursts: 2.6 s on, 1.2 s off (fire_timer counts the
     * cycle). Arms: 2 in phase 1, 3 later, one fewer per destroyed pod. */
    b->fire_timer -= c->dt;
    if (b->fire_timer <= -1.2f) b->fire_timer = 2.6f;
    bool spiral_on = b->fire_timer > 0.0f;
    /* A SPRINKLER: each arm's angle swings back and forth across the
     * downward arc (a sine of the turning phase), the arms spread out in
     * phase, so the stream sweeps like a lawn sprinkler instead of spinning
     * round (which sent half the shots upwards). */
    Vec2 muzzle = spray_muzzle(b);
    float turn = (b->phase == 1) ? 1.5f : 1.9f;
    b->spiral_angle += turn * c->dt;
    if (spiral_on && tick_timer(&b->spiral_timer, c->dt, 0.24f * c->rate)) {
        int arms = SDL_max((b->phase == 1 ? 2 : 3) - (info(b)->part_count - parts_alive(b)), 1) + c->extra / 2;
        for (int k = 0; k < arms; k++) {
            float phase = b->spiral_angle + (float)k * 2.0f * SDL_PI_F / (float)arms;
            add_shot(out, muzzle, aim_dir(SPRAY_HALF_ARC * SDL_sinf(phase)), 0.55f);
        }
        /* The special: a second sprinkler sweeping the other way. */
        if (special_ready(b)) {
            add_shot(out, muzzle, aim_dir(-SPRAY_HALF_ARC * SDL_sinf(b->spiral_angle * 1.3f)), 0.55f);
        }
        if (((int)(b->time * 7.0f)) % 3 == 0) out->volley_sound = true;   /* not a sound per shot */
    }
    /* Phase 2+: each pod still standing fires a ring. */
    if (b->phase >= 2 && tick_timer(&b->alt_timer, c->dt, 3.0f * c->rate)) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (!part_alive(b, i)) continue;
            Vec2 pod = vec2_add(boss_turret_pos(b, i), vec2(0.0f, info(b)->part_size.y * 0.5f));
            add_arc(out, pod, 7 + 2 * c->extra, 2, arc_gap_angle(c->rng, pod, c->player), 0.6f);
        }
    }
}

static void attack_stinger(Boss *b, const AttackCtx *c, BossActions *out)
{
    static const float FAN_INTERVAL[4]     = { 0.0f, 1.6f, 1.3f, 1.1f };
    static const float MISSILE_INTERVAL[4] = { 0.0f, 4.5f, 4.0f, 4.0f };
    static const int   FAN[4]              = { 0, 3, 3, 5 };
    Vec2 nose = vec2(b->pos.x, boss_bottom(b) - 20.0f);
    if (tick_timer(&b->fire_timer, c->dt, FAN_INTERVAL[b->phase] * c->rate)) {
        add_fan(b, out, nose, c->player, FAN[b->phase] + c->extra, 0.16f);
    }
    /* Missiles from the pods still standing: in phase 1 one pod at a time
     * (taking turns), from phase 2 both. */
    if (tick_timer(&b->alt_timer, c->dt, MISSILE_INTERVAL[b->phase] * c->rate)) {
        int turn = ((int)(b->time / 4.0f)) % 2;
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (!part_alive(b, i) || (b->phase == 1 && i != turn && part_alive(b, turn))) continue;
            float side = (i == 0) ? -1.0f : 1.0f;
            add_missile(out, boss_turret_pos(b, i), vec2(side * 0.6f, 0.8f));
            if (c->extra > 0) add_missile(out, boss_turret_pos(b, i), vec2(side * 0.2f, 1.0f));
        }
    }
    if (b->phase >= 2 && tick_timer(&b->bomb_timer, c->dt, 4.0f * c->rate)) {
        add_mine(out, vec2(b->pos.x + rng_float_range(c->rng, -100.0f, 100.0f), boss_bottom(b)));
    }
    /* The special: a salvo of three missiles, fanned out. */
    if (special_ready(b) && tick_timer(&b->laser_cooldown, c->dt, 9.0f * variant(b)->special_cooldown * c->rate)) {
        for (int k = 0; k < 3; k++) {
            float a = -0.8f + 0.8f * (float)k;
            add_missile(out, nose, aim_dir(a));
        }
    }
}

static void attack_bastion(Boss *b, const AttackCtx *c, BossActions *out)
{
    static const float RING_INTERVAL[4] = { 0.0f, 2.6f, 2.2f, 1.9f };
    if (tick_timer(&b->fire_timer, c->dt, RING_INTERVAL[b->phase] * c->rate)) {
        Vec2 wall = spray_muzzle(b);
        add_arc(out, wall, 13 + 2 * c->extra, 3, arc_gap_angle(c->rng, wall, c->player), 0.5f);
    }
    if (b->phase >= 2 && tick_timer(&b->alt_timer, c->dt, 5.0f * c->rate)) {
        add_drone(out, vec2(b->pos.x - 200.0f * WORLD_SCALE, b->pos.y + 60.0f * WORLD_SCALE));
        add_drone(out, vec2(b->pos.x + 200.0f * WORLD_SCALE, b->pos.y + 60.0f * WORLD_SCALE));
    }
    if (special_ready(b) && tick_timer(&b->laser_cooldown, c->dt, 4.5f * variant(b)->special_cooldown * c->rate)) {
        add_missile(out, vec2(b->pos.x - 150.0f * WORLD_SCALE, boss_bottom(b)), vec2(-0.5f, 0.85f));
        add_missile(out, vec2(b->pos.x + 150.0f * WORLD_SCALE, boss_bottom(b)), vec2(0.5f, 0.85f));
    }
}

/* ---------------------------------------------------------------------------
 * 4. Shared rules
 * --------------------------------------------------------------------------- */

void boss_spawn(Boss *b, BossType type, int tier, BossVariant v, int core_hp, int turret_hp)
{
    memset(b, 0, sizeof *b);
    b->state   = BOSS_ENTERING;
    b->type    = (type >= 0 && type < BOSS_TYPE_COUNT) ? type : BOSS_WARDEN;
    b->variant = (v >= 0 && v < BOSS_VARIANT_COUNT) ? v : BOSS_VARIANT_STANDARD;
    b->tier    = tier;
    b->pos     = vec2((float)GAME_WIDTH * 0.5f, -150.0f);
    b->prev_pos = b->pos;
    b->dir     = 1.0f;
    b->hp      = b->max_hp = SDL_max(core_hp, 1);
    b->turret_max_hp = SDL_max(turret_hp, 1);
    for (int i = 0; i < info(b)->part_count; i++) {
        b->turret_hp[i] = b->turret_max_hp;
    }
    b->phase          = 1;
    b->fire_timer     = 1.2f;
    b->alt_timer      = 2.5f;
    b->spawn_timer    = 4.0f;
    b->bomb_timer     = 3.0f;
    b->laser_cooldown = 2.0f;
}

/* How close the hull's centre may come to a screen edge: SIDE_MARGIN, or
 * more for a boss whose art is wider, so its wings never leave the screen. */
static float side_margin(const Boss *b)
{
    return SDL_max(SIDE_MARGIN, info(b)->sprite_width * 0.5f + 10.0f);
}

static int phase_for(const Boss *b)
{
    float health = (float)b->hp / (float)b->max_hp;
    if (health > 0.6f) return 1;
    if (health > 0.3f) return 2;
    return 3;
}

/* Runs the beam state machines (the Warden's tracking laser and the
 * Prism's sweep). Returns true while the boss must stay put. */
static bool update_beams(Boss *b, float dt, Vec2 player, BossActions *out)
{
    float special_cd = variant(b)->special_cooldown;
    switch (b->laser) {
    case LASER_TRACKING: {   /* Warden only */
        float dx = player.x - b->pos.x;
        float step = TRACK_SPEED * dt;
        b->pos.x += SDL_clamp(dx, -step, step);
        b->laser_timer += dt;   /* counts UP: time spent tracking */
        bool lined_up = SDL_fabsf(player.x - b->pos.x) < 8.0f && b->laser_timer >= TRACK_TIME_MIN;
        if (lined_up || b->laser_timer >= TRACK_TIME_MAX) {
            b->laser = LASER_WARNING;
            b->laser_timer = WARNING_TIME;
            b->laser_x = b->pos.x;
            out->laser_warning = true;
        }
        return true;
    }
    case LASER_WARNING:
        b->laser_timer -= dt;
        if (b->laser_timer <= 0.0f) {
            b->laser = LASER_FIRING;
            b->laser_timer = (b->type == BOSS_PRISM) ? BEAM_SWEEP_TIME : FIRING_TIME;
            out->laser_fired = true;
        }
        return true;
    case LASER_FIRING:
        b->laser_timer -= dt;
        if (b->type == BOSS_PRISM) {
            /* Sweep from beam_from to beam_to as the time runs out. */
            float t = 1.0f - SDL_max(b->laser_timer, 0.0f) / BEAM_SWEEP_TIME;
            b->beam_angle = b->beam_from + (b->beam_to - b->beam_from) * t;
        }
        if (b->laser_timer <= 0.0f) {
            b->laser = LASER_IDLE;
            b->laser_cooldown = (b->type == BOSS_PRISM ? BEAM_COOLDOWN : LASER_COOLDOWN) * special_cd;
        }
        return true;
    case LASER_IDLE:
        break;
    }
    return false;
}

static void update_fighting(Boss *b, float dt, Vec2 player, bool attack, float fire_rate, Rng *rng, BossActions *out)
{
    const BossVariantInfo *v = variant(b);
    int phase = phase_for(b);
    if (phase > b->phase) {
        b->phase = phase;
        out->new_phase = phase;
        if (phase == v->special_phase) b->laser_cooldown = 1.5f;   /* the first special comes soon */
    }

    /* A dead player can't be aimed at: drop any beam and hold fire. */
    if (!attack && b->laser != LASER_IDLE) {
        b->laser = LASER_IDLE;
        b->laser_cooldown = 2.0f;
    }

    /* Movement: beams hold it still (the Warden's tracking moves it itself). */
    bool held = update_beams(b, dt, player, out);
    if (!held) {
        float speed = PATROL_SPEED * PATROL_SCALE[b->type] * (1.0f + 0.3f * (float)(b->phase - 1));
        float margin = side_margin(b);
        b->pos.x += b->dir * speed * dt;
        if (b->pos.x > (float)GAME_WIDTH - margin) { b->pos.x = (float)GAME_WIDTH - margin; b->dir = -1.0f; }
        if (b->pos.x < margin)                     { b->pos.x = margin;                     b->dir =  1.0f; }
    }
    b->pos.x = SDL_clamp(b->pos.x, side_margin(b), (float)GAME_WIDTH - side_margin(b));
    b->pos.y = info(b)->hover_y + BOSS_BOB * SDL_sinf(b->time * 1.7f);   /* a slow hover bob */

    /* The Bastion's shield turns, faster with its special. */
    if (b->type == BOSS_BASTION) {
        float spin = special_ready(b) ? 1.6f : (b->phase >= 2 ? 1.1f : 0.8f);
        b->shield_angle += spin * dt;
    }

    /* The Warden's barrels turn towards the player, at a limited speed so
     * they swing rather than snap, never past this boss's aim limit. With
     * no player to aim at they swing back to straight down. */
    if (b->type == BOSS_WARDEN) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            float want = attack ? aim_angle(boss_turret_pos(b, i), player, fire_style(b)->max_angle) : 0.0f;
            float step = TURRET_TURN_SPEED * dt;
            b->turret_aim[i] += SDL_clamp(want - b->turret_aim[i], -step, step);
        }
    }

    if (!attack) return;

    AttackCtx c = {
        .dt = dt, .player = player, .rng = rng, .extra = v->extra_shots,
        .rate = v->attack_scale / SDL_max(fire_rate, 0.1f),
    };
    switch (b->type) {
    case BOSS_WARDEN:  attack_warden(b, &c, out);  break;
    case BOSS_HIVE:    attack_hive(b, &c, out);    break;
    case BOSS_PRISM:   attack_prism(b, &c, out);   break;
    case BOSS_HELIX:   attack_helix(b, &c, out);   break;
    case BOSS_STINGER: attack_stinger(b, &c, out); break;
    case BOSS_BASTION: attack_bastion(b, &c, out); break;
    case BOSS_TYPE_COUNT: break;
    }

    /* Splitlings: the Warden from phase 2 every 7 s; any boss with the
     * BROOD variant from phase 1, more often. */
    float split = v->splitling_interval;
    if (split <= 0.0f && b->type == BOSS_WARDEN && b->phase >= 2) split = 7.0f;
    if (split > 0.0f && tick_timer(&b->spawn_timer, dt, split)) {
        out->spawn_splitlings = true;
    }
}

void boss_update(Boss *b, float dt, Vec2 player, bool attack, float fire_rate,
                 Rng *rng, BossActions *out)
{
    memset(out, 0, sizeof *out);   /* an empty to-do list */
    if (b->state == BOSS_NONE) return;

    b->prev_pos = b->pos;
    b->time += dt;
    b->flash = SDL_max(b->flash - dt, 0.0f);
    for (int i = 0; i < BOSS_PARTS; i++) {
        b->turret_flash[i] = SDL_max(b->turret_flash[i] - dt, 0.0f);
    }

    switch (b->state) {
    case BOSS_ENTERING:
        b->pos.y += ENTER_SPEED * dt;
        if (b->pos.y >= info(b)->hover_y) {
            b->pos.y = info(b)->hover_y;
            b->state = BOSS_FIGHTING;
        }
        break;
    case BOSS_FIGHTING:
        update_fighting(b, dt, player, attack, fire_rate, rng, out);
        break;
    case BOSS_DYING:
        b->death_timer += dt;
        if (b->death_timer >= b->next_explosion) {
            b->next_explosion += DEATH_BLAST_GAP;
            out->explosion = true;
            Vec2 half = vec2_scale(info(b)->hull_size, 0.35f);
            out->explosion_pos = vec2(b->pos.x + rng_float_range(rng, -half.x, half.x),
                                      b->pos.y + rng_float_range(rng, -half.y, half.y));
        }
        if (b->death_timer >= DEATH_TIME) {
            b->state = BOSS_NONE;
            out->finished = true;
        }
        break;
    case BOSS_NONE:
        break;
    }
}

/* Which silhouette column screen x falls in, or -1 outside the sprite. */
static int profile_column(const Boss *b, float x)
{
    float u = (x - b->pos.x) / info(b)->sprite_width + 0.5f;   /* 0..1 across the sprite */
    if (u < 0.0f || u >= 1.0f) return -1;
    return (int)(u * (float)BOSS_PROFILE_COLUMNS);
}

float boss_hull_bottom_at(const Boss *b, float x)
{
    int col = profile_column(b, x);
    if (col < 0) return -1e9f;
    const BossProfile *p = &BOSS_PROFILES[b->type];
    if (p->top[col] > p->bottom[col]) return -1e9f;   /* an empty column */
    return b->pos.y + p->bottom[col] * info(b)->sprite_width;
}

/* Does a shot (box: centre + size) touch the hull's drawing? It looks up the
 * silhouette column under the shot's centre and checks the shot overlaps
 * that column's top..bottom span. */
static bool hits_hull(const Boss *b, Vec2 center, Vec2 size)
{
    int col = profile_column(b, center.x);
    if (col < 0) return false;
    const BossProfile *p = &BOSS_PROFILES[b->type];
    if (p->top[col] > p->bottom[col]) return false;
    float w = info(b)->sprite_width;
    float top = b->pos.y + p->top[col] * w, bottom = b->pos.y + p->bottom[col] * w;
    return center.y - size.y * 0.5f <= bottom && center.y + size.y * 0.5f >= top;
}

/* Does a shot reach a target box (a part or the core)? Its sideways
 * overlap with the box decides WHICH target; how far up the shot has to
 * fly is the box's bottom, or the hull's drawn outline in that column if
 * that is lower. So a shot under a turret hits the turret where the
 * drawing begins, instead of vanishing on the hull below it. */
static bool reaches(const Boss *b, Vec2 c, Vec2 size, Vec2 box_center, Vec2 box_size, bool to_outline)
{
    if (SDL_fabsf(c.x - box_center.x) > (size.x + box_size.x) * 0.5f) return false;
    float limit = box_center.y + box_size.y * 0.5f;
    if (to_outline) limit = SDL_max(limit, boss_hull_bottom_at(b, c.x));
    float box_top = box_center.y - box_size.y * 0.5f;
    return c.y - size.y * 0.5f <= limit && c.y + size.y * 0.5f >= box_top;
}

/* Is the point 'p' on a SOLID segment of the Bastion's turning shield? The
 * ring is an ellipse: dividing by its two radii turns it into a unit circle,
 * where "on the ring" is simply "distance close to 1". */
static bool shield_blocks(const Boss *b, Vec2 p)
{
    Vec2 d = vec2_sub(p, boss_core_pos(b));
    float k = info(b)->scale;
    float nx = d.x / (BOSS_SHIELD_RX * k), ny = d.y / (BOSS_SHIELD_RY * k);
    float dist = SDL_sqrtf(nx * nx + ny * ny);
    if (dist < 0.75f || dist > 1.25f) return false;
    /* Which segment: the angle round the ring, minus how far it has turned. */
    float a = SDL_atan2f(ny, nx) - b->shield_angle;
    float seg = a / (2.0f * SDL_PI_F) * (float)BOSS_SHIELD_SEGMENTS;
    return boss_shield_solid((int)SDL_floorf(seg));
}

/* Takes 'damage' off the core; the boss starts dying when it runs out. */
static void damage_core(Boss *b, int damage, bool *destroyed)
{
    b->hp -= damage;
    b->flash = 0.12f;
    if (b->hp <= 0) {
        b->hp = 0;
        b->state = BOSS_DYING;
        b->laser = LASER_IDLE;
        b->death_timer = 0.0f;
        b->next_explosion = 0.0f;
        *destroyed = true;
    }
}

/* A hull hit's damage: 3 next to the core, falling to 1 at the hull's
 * edges. 'off' is how far from the core, as a fraction of the hull's half
 * width (0 = at the core, 1 = at the edge); squaring (1 - off) makes the
 * damage drop off quickly away from the middle. */
static int hull_damage(const Boss *b, float x)
{
    float off = SDL_fabsf(x - (b->pos.x + info(b)->core_offset.x)) / (info(b)->hull_size.x * 0.5f);
    float near = 1.0f - SDL_clamp(off, 0.0f, 1.0f);
    return 1 + (int)SDL_roundf((float)(BOSS_CORE_DAMAGE - 2) * near * near);
}

bool boss_damage(Boss *b, int damage)
{
    bool destroyed = false;
    if (b->state == BOSS_FIGHTING && damage > 0) {
        damage_core(b, damage, &destroyed);
    }
    return destroyed;
}

BossPart boss_hit(Boss *b, Vec2 center, Vec2 size, bool *destroyed, int *damage)
{
    *destroyed = false;
    *damage = 0;
    if (b->state != BOSS_FIGHTING) {
        return BOSS_PART_NONE;   /* flying in or blowing up: shots pass */
    }
    const BossTypeInfo *t = info(b);
    for (int i = 0; i < t->part_count; i++) {
        if (b->turret_hp[i] > 0 && reaches(b, center, size, boss_turret_pos(b, i), t->part_size, true)) {
            b->turret_hp[i]--;
            b->turret_flash[i] = 0.12f;
            *destroyed = (b->turret_hp[i] == 0);
            return BOSS_PART_TURRET;
        }
    }
    /* Two points of the shot are tested, its nose and its middle: a shot
     * moves ~25 units a tick, more than the ring is thick, so testing only
     * one point could let it hop straight over a solid segment. */
    if (b->type == BOSS_BASTION && (shield_blocks(b, vec2(center.x, center.y - size.y * 0.5f)) ||
                                    shield_blocks(b, center))) {
        return BOSS_PART_SHIELD;   /* it hit a solid segment */
    }
    /* The core, reached from the hull's outline below it, except on the
     * Bastion, whose core sits behind its shield ring: there only the core
     * itself counts, so shots must get through a gap. */
    bool to_outline = (b->type != BOSS_BASTION);
    if (reaches(b, center, size, vec2_add(b->pos, t->core_hit_offset), t->core_hit_size, to_outline)) {
        *damage = BOSS_CORE_DAMAGE;
        damage_core(b, *damage, destroyed);
        return BOSS_PART_CORE;
    }
    /* The hull, except a channel up the middle that leads to the core: it
     * hurts too, less the further from the core (the centre does the
     * most damage, less and less towards the edges). */
    bool in_channel = t->core_channel &&
                      SDL_fabsf(center.x - (b->pos.x + t->core_hit_offset.x)) < t->core_hit_size.x * 0.5f;
    if (!in_channel && hits_hull(b, center, size)) {
        *damage = hull_damage(b, center.x);
        damage_core(b, *damage, destroyed);
        return BOSS_PART_HULL;
    }
    return BOSS_PART_NONE;
}
