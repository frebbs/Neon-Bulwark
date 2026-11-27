/* =============================================================================
 * game/boss_attack.c: the bosses' weapons and attack scripts
 *
 * Small weapon builders (an aimed shot, a fan, an arc with a gap, drones,
 * mines, missiles) and one ATTACK SCRIPT per boss type that decides, each
 * tick, what to fire. Everything is written into a BossActions list; the
 * World turns it into real shots. Split out of boss.c in M14.
 * ============================================================================= */

#include "game/boss.h"
#include <stdlib.h>   /* abs */
#include "core/config.h"
#include "game/boss_internal.h"

#define TURRET_BARREL      34.0f   /* barrel tip, from the turret's centre (x the type's scale) */
#define BEAM_WARNING_TIME   1.1f   /* Prism: warning line before the sweep */
#define BEAM_SWEEP_ANGLE    0.95f  /* Prism: it sweeps from -this to +this radians (about 55 degrees) */
static const FireStyle FIRE_STYLES[] = {
    { { 0, 1, 3, 3 }, 0.12f, 0.44f, 1.3f },   /* tier 1: about 25 degrees */
    { { 0, 3, 5, 5 }, 0.18f, 0.75f, 1.1f },   /* tier 2: about 43 degrees */
    { { 0, 3, 5, 5 }, 0.22f, 1.20f, 1.0f },   /* tier 3+: about 69 degrees */
};
enum { FIRE_STYLE_COUNT = sizeof FIRE_STYLES / sizeof FIRE_STYLES[0] };
/* Sprays (rings and spirals) only ever fire into this ARC: +-70 degrees
 * either side of straight down. (They used to fill a full circle: half the
 * shots flew off the top and sides, and the boss flew through its own
 * bullets when it moved.) */
#define SPRAY_HALF_ARC 1.22f

/* The unit vector for an angle measured from straight down (+y), positive
 * towards +x: (sin a, cos a). */
Vec2 boss_aim_dir(float angle_from_down)
{
    return vec2(SDL_sinf(angle_from_down), SDL_cosf(angle_from_down));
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
float boss_aim_angle(Vec2 from, Vec2 target, float max_angle)
{
    Vec2 to = vec2_sub(target, from);
    float angle_from_down = SDL_atan2f(to.x, SDL_max(to.y, 1.0f));
    return SDL_clamp(angle_from_down, -max_angle, max_angle);
}

const FireStyle *boss_fire_style(const Boss *b)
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
    Vec2 aim = boss_aim_dir(boss_aim_angle(from, target, boss_fire_style(b)->max_angle));
    for (int i = 0; i < count; i++) {
        float angle = ((float)i - (float)(count - 1) * 0.5f) * spread;
        add_shot(out, from, rotate(aim, angle), 1.0f);
    }
    out->volley_sound = true;
}

/* An ARC BURST: 'count' shots spread evenly across the downward arc, except
 * a GAP of 'gap' neighbouring shots around 'gap_angle' (from straight
 * down): the way through. */
void boss_add_arc(BossActions *out, Vec2 from, int count, int gap, float gap_angle, float speed)
{
    float step = 2.0f * SPRAY_HALF_ARC / (float)(count - 1);
    /* The shot nearest the gap's angle, then skip exactly 'gap' shots
     * around it. (M14 review: "abs(i - centre) <= gap / 2" skipped 3 for a
     * gap of 2, so the Prism and Helix fired one shot fewer than tuned.) */
    int centre = (int)SDL_roundf((gap_angle + SPRAY_HALF_ARC) / step);
    int first  = centre - gap / 2;
    for (int i = 0; i < count; i++) {
        if (i >= first && i < first + gap) continue;
        add_shot(out, from, boss_aim_dir(-SPRAY_HALF_ARC + (float)i * step), speed);
    }
    out->volley_sound = true;
}

/* Where to leave the gap in an arc burst: beside the ship (20-50 degrees
 * off where it is, seen from the boss), so the player has to MOVE to it,
 * and always inside the arc. */
static float arc_gap_angle(Rng *rng, Vec2 from, Vec2 player)
{
    float at_player = boss_aim_angle(from, player, SPRAY_HALF_ARC);
    float offset = rng_float_range(rng, 0.35f, 0.9f) * (rng_float01(rng) < 0.5f ? -1.0f : 1.0f);
    if (SDL_fabsf(at_player + offset) > SPRAY_HALF_ARC - 0.15f) offset = -offset;   /* bounce back inside */
    return SDL_clamp(at_player + offset, -SPRAY_HALF_ARC + 0.15f, SPRAY_HALF_ARC - 0.15f);
}

/* Where sprays leave the boss: just below the middle of its lower edge, so
 * a shot never starts inside the hull. */
static Vec2 spray_muzzle(const Boss *b)
{
    return vec2(b->pos.x + boss_info(b)->core_offset.x, boss_bottom(b) - 6.0f);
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

static bool part_alive(const Boss *b, int i)
{
    /* i < BOSS_PARTS too: part_count never exceeds it (the type table), but
     * saying so keeps the array index provably in range. */
    return i >= 0 && i < BOSS_PARTS && i < boss_info(b)->part_count && b->turret_hp[i] > 0;
}

static int parts_alive(const Boss *b)
{
    int n = 0;
    for (int i = 0; i < boss_info(b)->part_count; i++) n += part_alive(b, i) ? 1 : 0;
    return n;
}

/* Counts a timer down; true (and the timer restarts at 'interval') when it
 * runs out. 'interval' is already scaled for difficulty and variant. */
bool boss_tick_timer(float *timer, float dt, float interval)
{
    *timer -= dt;
    if (*timer > 0.0f) return false;
    *timer = interval;
    return true;
}

/* The special weapon is unlocked in this phase (variant LANCER: one earlier). */
bool boss_special_ready(const Boss *b)
{
    return b->phase >= boss_variant(b)->special_phase;
}

void boss_attack_warden(Boss *b, const AttackCtx *c, BossActions *out)
{
    /* Volleys (not while the laser is warming up or firing: one threat at a time). */
    if (b->laser == LASER_IDLE || b->laser == LASER_TRACKING) {
        static const float INTERVAL[4] = { 0.0f, 1.5f, 1.2f, 1.0f };   /* by phase */
        const FireStyle *style = boss_fire_style(b);
        if (boss_tick_timer(&b->fire_timer, c->dt, INTERVAL[b->phase] * style->interval_scale * c->rate)) {
            int fan = style->fan[b->phase] + c->extra;
            for (int i = 0; i < BOSS_PARTS; i++) {
                if (!part_alive(b, i)) continue;
                /* From the barrel's tip: turret centre + barrel length along its aim. */
                Vec2 muzzle = vec2_add(boss_turret_pos(b, i), vec2_scale(boss_aim_dir(b->turret_aim[i]), TURRET_BARREL * boss_info(b)->scale));
                add_fan(b, out, muzzle, c->player, fan, style->spread);
            }
            if (parts_alive(b) == 0) {   /* both turrets gone: the core shoots instead */
                add_fan(b, out, vec2_add(boss_core_pos(b), vec2(0.0f, 40.0f * WORLD_SCALE)), c->player, SDL_min(fan, 3), style->spread);
            }
        }
    }
    if (b->phase >= 2 && boss_tick_timer(&b->bomb_timer, c->dt, 2.5f)) {
        if (SDL_fabsf(c->player.x - b->pos.x) < 140.0f && b->laser == LASER_IDLE) out->drop_bomb = true;
        else b->bomb_timer = 0.2f;   /* not over the ship: look again soon */
    }
    /* The special: the tracking laser (started here, run by update_beams). */
    if (boss_special_ready(b) && b->laser == LASER_IDLE && boss_tick_timer(&b->laser_cooldown, c->dt, 1000.0f)) {
        b->laser = LASER_TRACKING;
        b->laser_timer = 0.0f;
    }
}

void boss_attack_hive(Boss *b, const AttackCtx *c, BossActions *out)
{
    static const float SHOT_INTERVAL[4]  = { 0.0f, 2.0f, 1.7f, 1.4f };
    static const float DRONE_INTERVAL[4] = { 0.0f, 4.5f, 3.8f, 3.2f };
    Vec2 core = boss_core_pos(b);
    if (boss_tick_timer(&b->fire_timer, c->dt, SHOT_INTERVAL[b->phase] * c->rate)) {
        add_fan(b, out, spray_muzzle(b), c->player, 2 + c->extra, 0.2f);
    }
    /* Each bay still standing launches a drone. */
    if (boss_tick_timer(&b->alt_timer, c->dt, DRONE_INTERVAL[b->phase] * c->rate)) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (part_alive(b, i)) add_drone(out, vec2_add(boss_turret_pos(b, i), vec2(0.0f, 30.0f * WORLD_SCALE)));
        }
    }
    if (b->phase >= 2 && boss_tick_timer(&b->bomb_timer, c->dt, 3.5f * c->rate)) {
        add_mine(out, vec2_add(core, vec2(rng_float_range(c->rng, -60.0f, 60.0f), 70.0f)));
    }
    /* The special: a swarm of four drones from the core. */
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, 9.0f * boss_variant(b)->special_cooldown * c->rate)) {
        for (int k = 0; k < 4; k++) add_drone(out, vec2_add(core, vec2(-90.0f + 60.0f * (float)k, 60.0f)));
    }
}

void boss_attack_prism(Boss *b, const AttackCtx *c, BossActions *out)
{
    if (b->laser != LASER_IDLE) return;   /* the sweep is the only threat while it runs */
    static const float RING_INTERVAL[4] = { 0.0f, 2.4f, 2.0f, 1.8f };
    if (boss_tick_timer(&b->fire_timer, c->dt, RING_INTERVAL[b->phase] * c->rate)) {
        Vec2 tip = spray_muzzle(b);
        boss_add_arc(out, tip, 11 + 2 * c->extra, 2, arc_gap_angle(c->rng, tip, c->player), 0.55f);
    }
    if (b->phase >= 2 && boss_tick_timer(&b->alt_timer, c->dt, 1.6f * c->rate)) {
        add_fan(b, out, vec2(b->pos.x, boss_bottom(b)), c->player, 3 + c->extra, 0.15f);
    }
    /* The special: the sweeping beam. It starts on the far side from the
     * player and sweeps across, so it always has to be dodged or hidden from. */
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, BEAM_COOLDOWN * boss_variant(b)->special_cooldown * c->rate)) {
        float side = (c->player.x < b->pos.x) ? 1.0f : -1.0f;
        b->beam_from  = side * BEAM_SWEEP_ANGLE;
        b->beam_to    = -side * BEAM_SWEEP_ANGLE;
        b->beam_angle = b->beam_from;
        b->laser = LASER_WARNING;
        b->laser_timer = BEAM_WARNING_TIME;
        out->laser_warning = true;
    }
}

void boss_attack_helix(Boss *b, const AttackCtx *c, BossActions *out)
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
    if (spiral_on && boss_tick_timer(&b->spiral_timer, c->dt, 0.24f * c->rate)) {
        int arms = SDL_max((b->phase == 1 ? 2 : 3) - (boss_info(b)->part_count - parts_alive(b)), 1) + c->extra / 2;
        for (int k = 0; k < arms; k++) {
            float phase = b->spiral_angle + (float)k * 2.0f * SDL_PI_F / (float)arms;
            add_shot(out, muzzle, boss_aim_dir(SPRAY_HALF_ARC * SDL_sinf(phase)), 0.55f);
        }
        /* The special: a second sprinkler sweeping the other way. */
        if (boss_special_ready(b)) {
            add_shot(out, muzzle, boss_aim_dir(-SPRAY_HALF_ARC * SDL_sinf(b->spiral_angle * 1.3f)), 0.55f);
        }
        if (((int)(b->time * 7.0f)) % 3 == 0) out->volley_sound = true;   /* not a sound per shot */
    }
    /* Phase 2+: each pod still standing fires a ring. */
    if (b->phase >= 2 && boss_tick_timer(&b->alt_timer, c->dt, 3.0f * c->rate)) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (!part_alive(b, i)) continue;
            Vec2 pod = vec2_add(boss_turret_pos(b, i), vec2(0.0f, boss_info(b)->part_size.y * 0.5f));
            boss_add_arc(out, pod, 7 + 2 * c->extra, 2, arc_gap_angle(c->rng, pod, c->player), 0.6f);
        }
    }
}

void boss_attack_stinger(Boss *b, const AttackCtx *c, BossActions *out)
{
    static const float FAN_INTERVAL[4]     = { 0.0f, 1.6f, 1.3f, 1.1f };
    static const float MISSILE_INTERVAL[4] = { 0.0f, 4.5f, 4.0f, 4.0f };
    static const int   FAN[4]              = { 0, 3, 3, 5 };
    Vec2 nose = vec2(b->pos.x, boss_bottom(b) - 20.0f);
    if (boss_tick_timer(&b->fire_timer, c->dt, FAN_INTERVAL[b->phase] * c->rate)) {
        add_fan(b, out, nose, c->player, FAN[b->phase] + c->extra, 0.16f);
    }
    /* Missiles from the pods still standing: in phase 1 one pod at a time
     * (taking turns), from phase 2 both. */
    if (boss_tick_timer(&b->alt_timer, c->dt, MISSILE_INTERVAL[b->phase] * c->rate)) {
        /* M14 review: a toggle, not the clock (the clock drifted against
         * the volley timer, so one pod sometimes fired twice in a row). */
        int turn = b->pod_turn;
        b->pod_turn = 1 - b->pod_turn;
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (!part_alive(b, i) || (b->phase == 1 && i != turn && part_alive(b, turn))) continue;
            float side = (i == 0) ? -1.0f : 1.0f;
            add_missile(out, boss_turret_pos(b, i), vec2(side * 0.6f, 0.8f));
            if (c->extra > 0) add_missile(out, boss_turret_pos(b, i), vec2(side * 0.2f, 1.0f));
        }
    }
    if (b->phase >= 2 && boss_tick_timer(&b->bomb_timer, c->dt, 4.0f * c->rate)) {
        add_mine(out, vec2(b->pos.x + rng_float_range(c->rng, -100.0f, 100.0f), boss_bottom(b)));
    }
    /* The special: a salvo of three missiles, fanned out. */
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, 9.0f * boss_variant(b)->special_cooldown * c->rate)) {
        for (int k = 0; k < 3; k++) {
            float a = -0.8f + 0.8f * (float)k;
            add_missile(out, nose, boss_aim_dir(a));
        }
    }
}

void boss_attack_bastion(Boss *b, const AttackCtx *c, BossActions *out)
{
    static const float RING_INTERVAL[4] = { 0.0f, 2.6f, 2.2f, 1.9f };
    if (boss_tick_timer(&b->fire_timer, c->dt, RING_INTERVAL[b->phase] * c->rate)) {
        Vec2 wall = spray_muzzle(b);
        boss_add_arc(out, wall, 13 + 2 * c->extra, 3, arc_gap_angle(c->rng, wall, c->player), 0.5f);
    }
    if (b->phase >= 2 && boss_tick_timer(&b->alt_timer, c->dt, 5.0f * c->rate)) {
        add_drone(out, vec2(b->pos.x - 200.0f * WORLD_SCALE, b->pos.y + 60.0f * WORLD_SCALE));
        add_drone(out, vec2(b->pos.x + 200.0f * WORLD_SCALE, b->pos.y + 60.0f * WORLD_SCALE));
    }
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, 4.5f * boss_variant(b)->special_cooldown * c->rate)) {
        add_missile(out, vec2(b->pos.x - 150.0f * WORLD_SCALE, boss_bottom(b)), vec2(-0.5f, 0.85f));
        add_missile(out, vec2(b->pos.x + 150.0f * WORLD_SCALE, boss_bottom(b)), vec2(0.5f, 0.85f));
    }
}
