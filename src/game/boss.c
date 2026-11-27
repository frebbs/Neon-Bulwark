/* =============================================================================
 * game/boss.c: the bosses (see boss.h)

 * One boss per boss wave. This file holds what makes each type and
 * variant different (the tables), spawning, the movement and phase state
 * machine, the Warden's laser and the Prism's beam, and where shots hit
 * it (silhouette, core, parts, the Bastion's shield). The attack scripts
 * are in boss_attack.c (M14), the drawing in boss_draw.c. The boss never
 * touches the World: it fills a BossActions list that world_boss.c acts on.
 * ============================================================================= */

#include "game/boss.h"
#include <string.h>
#include "core/config.h"
#include "game/boss_internal.h"

#define ENTER_SPEED       330.0f   /* flying in: in place before the 1.8 s wave intro ends (the
                                      lowest, the Stinger at 385, takes 1.6 s from y -150) */
#define PATROL_SPEED      150.0f   /* side to side, x1 / x1.3 / x1.6 by phase */
#define TRACK_SPEED       420.0f   /* Warden phase 3: sliding over the player before a laser */
#define TURRET_TURN_SPEED   1.6f   /* radians per second the Warden's barrels can swing */
#define SIDE_MARGIN       230.0f   /* how close the hull's centre comes to the screen edges (at least) */
#define TRACK_TIME_MIN      0.5f   /* tracks at least this long...                */
#define TRACK_TIME_MAX      2.0f   /* ...and at most this long, stopping early once over the ship */
#define WARNING_TIME        0.9f   /* the warning line: long enough to get out of the way */
#define FIRING_TIME         0.6f
#define LASER_COOLDOWN      4.5f
#define BEAM_SWEEP_TIME     2.4f   /* Prism: the sweep itself */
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

const BossTypeInfo    *boss_info(const Boss *b)    { return boss_type_info(b->type); }

const BossVariantInfo *boss_variant(const Boss *b) { return boss_variant_info(b->variant); }

bool  boss_active(const Boss *b)       { return b->state != BOSS_NONE; }

bool  boss_laser_deadly(const Boss *b) { return b->state == BOSS_FIGHTING && b->type == BOSS_WARDEN && b->laser == LASER_FIRING; }

bool  boss_beam_deadly(const Boss *b)  { return b->state == BOSS_FIGHTING && b->type == BOSS_PRISM && b->laser == LASER_FIRING; }

float boss_bottom(const Boss *b)       { return b->pos.y + boss_info(b)->bottom; }

Vec2  boss_core_pos(const Boss *b)     { return vec2_add(b->pos, boss_info(b)->core_offset); }

int   boss_part_count(const Boss *b)   { return boss_info(b)->part_count; }

Vec2  boss_beam_origin(const Boss *b)  { return vec2(b->pos.x, boss_bottom(b)); }

Vec2 boss_turret_pos(const Boss *b, int i)
{
    return vec2_add(b->pos, boss_info(b)->part_offset[SDL_clamp(i, 0, BOSS_PARTS - 1)]);
}

Vec2 boss_beam_dir(const Boss *b)
{
    return boss_aim_dir(b->beam_angle);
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
    for (int i = 0; i < boss_info(b)->part_count; i++) {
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
    return SDL_max(SIDE_MARGIN, boss_info(b)->sprite_width * 0.5f + 10.0f);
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
    float special_cd = boss_variant(b)->special_cooldown;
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
    const BossVariantInfo *v = boss_variant(b);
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
    b->pos.y = boss_info(b)->hover_y + BOSS_BOB * SDL_sinf(b->time * 1.7f);   /* a slow hover bob */

    /* The Bastion's shield turns, faster with its special. */
    if (b->type == BOSS_BASTION) {
        float spin = boss_special_ready(b) ? 1.6f : (b->phase >= 2 ? 1.1f : 0.8f);
        b->shield_angle += spin * dt;
    }

    /* The Warden's barrels turn towards the player, at a limited speed so
     * they swing rather than snap, never past this boss's aim limit. With
     * no player to aim at they swing back to straight down. */
    if (b->type == BOSS_WARDEN) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            float want = attack ? boss_aim_angle(boss_turret_pos(b, i), player, boss_fire_style(b)->max_angle) : 0.0f;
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
    case BOSS_WARDEN:  boss_attack_warden(b, &c, out);  break;
    case BOSS_HIVE:    boss_attack_hive(b, &c, out);    break;
    case BOSS_PRISM:   boss_attack_prism(b, &c, out);   break;
    case BOSS_HELIX:   boss_attack_helix(b, &c, out);   break;
    case BOSS_STINGER: boss_attack_stinger(b, &c, out); break;
    case BOSS_BASTION: boss_attack_bastion(b, &c, out); break;
    case BOSS_TYPE_COUNT: break;
    }

    /* Splitlings: the Warden from phase 2 every 7 s; any boss with the
     * BROOD variant from phase 1, more often. */
    float split = v->splitling_interval;
    if (split <= 0.0f && b->type == BOSS_WARDEN && b->phase >= 2) split = 7.0f;
    if (split > 0.0f && boss_tick_timer(&b->spawn_timer, dt, split)) {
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
        if (b->pos.y >= boss_info(b)->hover_y) {
            b->pos.y = boss_info(b)->hover_y;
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
            Vec2 half = vec2_scale(boss_info(b)->hull_size, 0.35f);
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
    float u = (x - b->pos.x) / boss_info(b)->sprite_width + 0.5f;   /* 0..1 across the sprite */
    if (u < 0.0f || u >= 1.0f) return -1;
    return (int)(u * (float)BOSS_PROFILE_COLUMNS);
}

float boss_hull_bottom_at(const Boss *b, float x)
{
    int col = profile_column(b, x);
    if (col < 0) return -1e9f;
    const BossProfile *p = &BOSS_PROFILES[b->type];
    if (p->top[col] > p->bottom[col]) return -1e9f;   /* an empty column */
    return b->pos.y + p->bottom[col] * boss_info(b)->sprite_width;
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
    float w = boss_info(b)->sprite_width;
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
    float k = boss_info(b)->scale;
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
    float off = SDL_fabsf(x - (b->pos.x + boss_info(b)->core_offset.x)) / (boss_info(b)->hull_size.x * 0.5f);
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
    const BossTypeInfo *t = boss_info(b);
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
