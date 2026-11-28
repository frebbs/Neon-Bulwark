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
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* One row per boss tier (the first boss of a game is tier 1; tier 3 and
 * later share the last row). The numbers are in data/tuning.cfg (M16):
 * boss_fire_fan_tierN (shots per fan by phase), boss_fire_spread,
 * boss_fire_max_angle, boss_fire_interval_scale (one column per tier). */
static FireStyle FIRE_STYLES[3];
enum { FIRE_STYLE_COUNT = sizeof FIRE_STYLES / sizeof FIRE_STYLES[0] };
/* Sprays (rings and spirals) only ever fire into this ARC: +-70 degrees
 * either side of straight down. (They used to fill a full circle: half the
 * shots flew off the top and sides, and the boss flew through its own
 * bullets when it moved.) */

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
    const int t = SDL_clamp(b->tier - 1, 0, FIRE_STYLE_COUNT - 1);
    FireStyle *s = &FIRE_STYLES[t];
    const int *fan[3] = { tune.boss_fire_fan_tier1, tune.boss_fire_fan_tier2, tune.boss_fire_fan_tier3 };
    s->fan[0] = 0;   /* phase 0 never attacks */
    for (int p = 1; p < 4; p++) s->fan[p] = fan[t][p - 1];
    s->spread         = tune.boss_fire_spread[t];
    s->max_angle      = tune.boss_fire_max_angle[t];
    s->interval_scale = tune.boss_fire_interval_scale[t];
    return s;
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
    float step = 2.0f * tune.boss_spray_half_arc / (float)(count - 1);
    /* The shot nearest the gap's angle, then skip exactly 'gap' shots
     * around it. (M14 review: "abs(i - centre) <= gap / 2" skipped 3 for a
     * gap of 2, so the Prism and Helix fired one shot fewer than tuned.) */
    int centre = (int)SDL_roundf((gap_angle + tune.boss_spray_half_arc) / step);
    int first  = centre - gap / 2;
    for (int i = 0; i < count; i++) {
        if (i >= first && i < first + gap) continue;
        add_shot(out, from, boss_aim_dir(-tune.boss_spray_half_arc + (float)i * step), speed);
    }
    out->volley_sound = true;
}

/* Where to leave the gap in an arc burst: beside the ship (20-50 degrees
 * off where it is, seen from the boss), so the player has to MOVE to it,
 * and always inside the arc. */
static float arc_gap_angle(Rng *rng, Vec2 from, Vec2 player)
{
    float at_player = boss_aim_angle(from, player, tune.boss_spray_half_arc);
    float offset = rng_float_range(rng, tune.boss_arc_gap_min, tune.boss_arc_gap_max) * (rng_float01(rng) < 0.5f ? -1.0f : 1.0f);
    if (SDL_fabsf(at_player + offset) > tune.boss_spray_half_arc - tune.boss_arc_gap_edge) offset = -offset;   /* bounce back inside */
    return SDL_clamp(at_player + offset, -tune.boss_spray_half_arc + tune.boss_arc_gap_edge, tune.boss_spray_half_arc - tune.boss_arc_gap_edge);
}

/* Where sprays leave the boss: just below the middle of its lower edge, so
 * a shot never starts inside the hull. */
static Vec2 spray_muzzle(const Boss *b)
{
    return vec2(b->pos.x + boss_info(b)->core_offset.x, boss_bottom(b) - tune.boss_spray_muzzle_up);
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
        const FireStyle *style = boss_fire_style(b);
        if (boss_tick_timer(&b->fire_timer, c->dt, tune.boss_warden_interval[b->phase - 1] * style->interval_scale * c->rate)) {
            int fan = style->fan[b->phase] + c->extra;
            for (int i = 0; i < BOSS_PARTS; i++) {
                if (!part_alive(b, i)) continue;
                /* From the barrel's tip: turret centre + barrel length along its aim. */
                Vec2 muzzle = vec2_add(boss_turret_pos(b, i), vec2_scale(boss_aim_dir(b->turret_aim[i]), tune.boss_turret_barrel * boss_info(b)->scale));
                add_fan(b, out, muzzle, c->player, fan, style->spread);
            }
            if (parts_alive(b) == 0) {   /* both turrets gone: the core shoots instead */
                add_fan(b, out, vec2_add(boss_core_pos(b), vec2(0.0f, tune.boss_warden_core_muzzle_y * WORLD_SCALE)), c->player, SDL_min(fan, tune.boss_warden_core_fan_max), style->spread);
            }
        }
    }
    if (b->phase >= 2 && boss_tick_timer(&b->bomb_timer, c->dt, tune.boss_warden_bomb_interval)) {
        if (SDL_fabsf(c->player.x - b->pos.x) < tune.boss_warden_bomb_range && b->laser == LASER_IDLE) out->drop_bomb = true;
        else b->bomb_timer = tune.boss_warden_bomb_retry;   /* not over the ship: look again soon */
    }
    /* The special: the tracking laser (started here, run by update_beams). */
    if (boss_special_ready(b) && b->laser == LASER_IDLE && boss_tick_timer(&b->laser_cooldown, c->dt, 1000.0f)) {
        b->laser = LASER_TRACKING;
        b->laser_timer = 0.0f;
    }
}

void boss_attack_hive(Boss *b, const AttackCtx *c, BossActions *out)
{
    Vec2 core = boss_core_pos(b);
    if (boss_tick_timer(&b->fire_timer, c->dt, tune.boss_hive_shot_interval[b->phase - 1] * c->rate)) {
        add_fan(b, out, spray_muzzle(b), c->player, tune.boss_hive_fan_count + c->extra, tune.boss_hive_fan_spread);
    }
    /* Each bay still standing launches a drone. */
    if (boss_tick_timer(&b->alt_timer, c->dt, tune.boss_hive_drone_interval[b->phase - 1] * c->rate)) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (part_alive(b, i)) add_drone(out, vec2_add(boss_turret_pos(b, i), vec2(0.0f, tune.boss_hive_bay_drop_y * WORLD_SCALE)));
        }
    }
    if (b->phase >= 2 && boss_tick_timer(&b->bomb_timer, c->dt, tune.boss_hive_mine_interval * c->rate)) {
        add_mine(out, vec2_add(core, vec2(rng_float_range(c->rng, -tune.boss_hive_mine_spread, tune.boss_hive_mine_spread), tune.boss_hive_mine_drop_y)));
    }
    /* The special: a swarm of four drones from the core. */
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, tune.boss_special_cooldown * boss_variant(b)->special_cooldown * c->rate)) {
        for (int k = 0; k < tune.boss_hive_swarm_drones; k++) add_drone(out, vec2_add(core, vec2(-tune.boss_hive_swarm_left + tune.boss_hive_swarm_step * (float)k, tune.boss_hive_swarm_drop_y)));
    }
}

void boss_attack_prism(Boss *b, const AttackCtx *c, BossActions *out)
{
    if (b->laser != LASER_IDLE) return;   /* the sweep is the only threat while it runs */
    if (boss_tick_timer(&b->fire_timer, c->dt, tune.boss_prism_ring_interval[b->phase - 1] * c->rate)) {
        Vec2 tip = spray_muzzle(b);
        boss_add_arc(out, tip, tune.boss_prism_ring_shots + 2 * c->extra, tune.boss_prism_ring_gap, arc_gap_angle(c->rng, tip, c->player), tune.boss_prism_ring_speed);
    }
    if (b->phase >= 2 && boss_tick_timer(&b->alt_timer, c->dt, tune.boss_prism_fan_interval * c->rate)) {
        add_fan(b, out, vec2(b->pos.x, boss_bottom(b)), c->player, tune.boss_prism_fan_count + c->extra, tune.boss_prism_fan_spread);
    }
    /* The special: the sweeping beam. It starts on the far side from the
     * player and sweeps across, so it always has to be dodged or hidden from. */
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, tune.boss_beam_cooldown * boss_variant(b)->special_cooldown * c->rate)) {
        float side = (c->player.x < b->pos.x) ? 1.0f : -1.0f;
        b->beam_from  = side * tune.boss_beam_sweep_angle;
        b->beam_to    = -side * tune.boss_beam_sweep_angle;
        b->beam_angle = b->beam_from;
        b->laser = LASER_WARNING;
        b->laser_timer = tune.boss_beam_warning_time;
        out->laser_warning = true;
    }
}

void boss_attack_helix(Boss *b, const AttackCtx *c, BossActions *out)
{
    /* The spiral runs in bursts: 2.6 s on, 1.2 s off (fire_timer counts the
     * cycle). Arms: 2 in phase 1, 3 later, one fewer per destroyed pod. */
    b->fire_timer -= c->dt;
    if (b->fire_timer <= -tune.boss_helix_pause) b->fire_timer = tune.boss_helix_burst;
    bool spiral_on = b->fire_timer > 0.0f;
    /* A SPRINKLER: each arm's angle swings back and forth across the
     * downward arc (a sine of the turning phase), the arms spread out in
     * phase, so the stream sweeps like a lawn sprinkler instead of spinning
     * round (which sent half the shots upwards). */
    Vec2 muzzle = spray_muzzle(b);
    float turn = (b->phase == 1) ? tune.boss_helix_turn : tune.boss_helix_turn_late;
    b->spiral_angle += turn * c->dt;
    if (spiral_on && boss_tick_timer(&b->spiral_timer, c->dt, tune.boss_helix_shot_interval * c->rate)) {
        int arms = SDL_max((b->phase == 1 ? tune.boss_helix_arms : tune.boss_helix_arms_late) - (boss_info(b)->part_count - parts_alive(b)), 1) + c->extra / 2;
        for (int k = 0; k < arms; k++) {
            float phase = b->spiral_angle + (float)k * 2.0f * SDL_PI_F / (float)arms;
            add_shot(out, muzzle, boss_aim_dir(tune.boss_spray_half_arc * SDL_sinf(phase)), tune.boss_helix_shot_speed);
        }
        /* The special: a second sprinkler sweeping the other way. */
        if (boss_special_ready(b)) {
            add_shot(out, muzzle, boss_aim_dir(-tune.boss_spray_half_arc * SDL_sinf(b->spiral_angle * tune.boss_helix_counter_rate)), tune.boss_helix_counter_speed);
        }
        if (((int)(b->time * 7.0f)) % 3 == 0) out->volley_sound = true;   /* not a sound per shot */
    }
    /* Phase 2+: each pod still standing fires a ring. */
    if (b->phase >= 2 && boss_tick_timer(&b->alt_timer, c->dt, tune.boss_helix_ring_interval * c->rate)) {
        for (int i = 0; i < BOSS_PARTS; i++) {
            if (!part_alive(b, i)) continue;
            Vec2 pod = vec2_add(boss_turret_pos(b, i), vec2(0.0f, boss_info(b)->part_size.y * 0.5f));
            boss_add_arc(out, pod, tune.boss_helix_ring_shots + 2 * c->extra, tune.boss_helix_ring_gap, arc_gap_angle(c->rng, pod, c->player), tune.boss_helix_ring_speed);
        }
    }
}

void boss_attack_stinger(Boss *b, const AttackCtx *c, BossActions *out)
{
    Vec2 nose = vec2(b->pos.x, boss_bottom(b) - tune.boss_stinger_nose_up);
    if (boss_tick_timer(&b->fire_timer, c->dt, tune.boss_stinger_fan_interval[b->phase - 1] * c->rate)) {
        add_fan(b, out, nose, c->player, tune.boss_stinger_fan[b->phase - 1] + c->extra, tune.boss_stinger_fan_spread);
    }
    /* Missiles from the pods still standing: in phase 1 one pod at a time
     * (taking turns), from phase 2 both. */
    if (boss_tick_timer(&b->alt_timer, c->dt, tune.boss_stinger_missile_interval[b->phase - 1] * c->rate)) {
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
    if (b->phase >= 2 && boss_tick_timer(&b->bomb_timer, c->dt, tune.boss_stinger_mine_interval * c->rate)) {
        add_mine(out, vec2(b->pos.x + rng_float_range(c->rng, -tune.boss_stinger_mine_spread, tune.boss_stinger_mine_spread), boss_bottom(b)));
    }
    /* The special: a salvo of three missiles, fanned out. */
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, tune.boss_special_cooldown * boss_variant(b)->special_cooldown * c->rate)) {
        for (int k = 0; k < tune.boss_stinger_salvo; k++) {
            float a = -tune.boss_stinger_salvo_angle + tune.boss_stinger_salvo_angle * (float)k;
            add_missile(out, nose, boss_aim_dir(a));
        }
    }
}

void boss_attack_bastion(Boss *b, const AttackCtx *c, BossActions *out)
{
    if (boss_tick_timer(&b->fire_timer, c->dt, tune.boss_bastion_ring_interval[b->phase - 1] * c->rate)) {
        Vec2 wall = spray_muzzle(b);
        boss_add_arc(out, wall, tune.boss_bastion_ring_shots + 2 * c->extra, tune.boss_bastion_ring_gap, arc_gap_angle(c->rng, wall, c->player), tune.boss_bastion_ring_speed);
    }
    if (b->phase >= 2 && boss_tick_timer(&b->alt_timer, c->dt, tune.boss_bastion_drone_interval * c->rate)) {
        add_drone(out, vec2(b->pos.x - tune.boss_bastion_drone_x * WORLD_SCALE, b->pos.y + tune.boss_bastion_drone_dy * WORLD_SCALE));
        add_drone(out, vec2(b->pos.x + tune.boss_bastion_drone_x * WORLD_SCALE, b->pos.y + tune.boss_bastion_drone_dy * WORLD_SCALE));
    }
    if (boss_special_ready(b) && boss_tick_timer(&b->laser_cooldown, c->dt, tune.boss_bastion_special_cooldown * boss_variant(b)->special_cooldown * c->rate)) {
        add_missile(out, vec2(b->pos.x - tune.boss_bastion_missile_x * WORLD_SCALE, boss_bottom(b)), vec2(-0.5f, 0.85f));
        add_missile(out, vec2(b->pos.x + tune.boss_bastion_missile_x * WORLD_SCALE, boss_bottom(b)), vec2(0.5f, 0.85f));
    }
}
