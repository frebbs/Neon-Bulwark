/* =============================================================================
 * game/boss.c: the Core Warden (see boss.h)
 * ============================================================================= */

#include "game/boss.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"

#define ENTER_SPEED       260.0f   /* flying in: about the length of the wave intro */
#define PATROL_SPEED      150.0f   /* side to side, x1 / x1.3 / x1.6 by phase */
#define TRACK_SPEED       420.0f   /* phase 3: sliding over the player before a laser */
#define TURRET_TURN_SPEED   1.6f   /* radians per second the barrels can swing */
#define TURRET_BARREL      34.0f   /* barrel tip, from the turret's centre */
#define SIDE_MARGIN       230.0f   /* how close the hull's centre comes to the screen edges */
#define TRACK_TIME_MIN      0.5f   /* tracks at least this long...                */
#define TRACK_TIME_MAX      2.0f   /* ...and at most this long, stopping early once over the ship */
#define WARNING_TIME        0.9f   /* the warning line: long enough to get out of the way */
#define FIRING_TIME         0.6f
#define LASER_COOLDOWN      4.5f
#define DEATH_TIME          2.2f
#define DEATH_BLAST_GAP     0.12f

/* Where the parts are, relative to the hull's centre, and how big they are.
 * They were measured on the hull sprite (assets/sprites/boss.png drawn
 * BOSS_SPRITE_WIDTH wide): the turrets sit in its two round sockets and the
 * core in its hexagonal opening, with a channel below it to shoot up. */
#define BOSS_SPRITE_WIDTH 624.0f
static const Vec2 CORE_OFFSET   = {   0.0f,  6.0f };   /* where the core is drawn */
/* The core's HIT box reaches down to the bottom of the hull: shots come from
 * below, and must be able to fly up the middle to the core. (Earlier the
 * hull's box covered the core from below, so the core could never be hit:
 * the test caught it.) */
static const Vec2 CORE_HIT_OFFSET = { 0.0f, 32.0f };
static const Vec2 CORE_HIT_SIZE   = { 64.0f, 86.0f };
static const Vec2 HULL_SIZE     = { 500.0f, 150.0f };
static const Vec2 TURRET_SIZE   = {  64.0f, 50.0f };
static const Vec2 TURRET_OFFSET[BOSS_TURRETS] = { { -121.0f, 70.0f }, { 121.0f, 70.0f } };

void boss_spawn(Boss *b, int tier, int core_hp, int turret_hp)
{
    memset(b, 0, sizeof *b);
    b->state  = BOSS_ENTERING;
    b->tier   = tier;
    b->pos    = vec2((float)GAME_WIDTH * 0.5f, -150.0f);
    b->prev_pos = b->pos;
    b->dir    = 1.0f;
    b->hp     = b->max_hp = SDL_max(core_hp, 1);
    b->turret_max_hp = SDL_max(turret_hp, 1);
    for (int i = 0; i < BOSS_TURRETS; i++) {
        b->turret_hp[i] = b->turret_max_hp;
    }
    b->phase          = 1;
    b->fire_timer     = 1.2f;
    b->spawn_timer    = 4.0f;
    b->bomb_timer     = 3.0f;
    b->laser_cooldown = 2.0f;
}

bool boss_active(const Boss *b)       { return b->state != BOSS_NONE; }
bool boss_laser_deadly(const Boss *b) { return b->state == BOSS_FIGHTING && b->laser == LASER_FIRING; }
float boss_bottom(const Boss *b)      { return b->pos.y + 105.0f; }
Vec2 boss_core_pos(const Boss *b)     { return vec2_add(b->pos, CORE_OFFSET); }

Vec2 boss_turret_pos(const Boss *b, int i)
{
    return vec2_add(b->pos, TURRET_OFFSET[i]);
}

/* A unit vector turned by 'angle' radians (the standard 2D rotation). */
static Vec2 rotate(Vec2 v, float angle)
{
    float c = SDL_cosf(angle), s = SDL_sinf(angle);
    return vec2(v.x * c - v.y * s, v.x * s + v.y * c);
}

/* Adds a fan of 'count' shots from 'from', centred on the direction to
 * 'target' (but never more than 'max_angle' radians away from straight
 * down), 'spread' radians apart. Stops when the to-do list is full. */
/* The angle from 'from' to 'target', measured from straight down (+y), and
 * clamped to +/- max_angle. atan2(x, y) (note: x first) gives exactly that:
 * 0 = down, positive = towards +x. Shared by the shots and the barrels, so a
 * barrel always points where its shots can go. */
static float aim_angle(Vec2 from, Vec2 target, float max_angle)
{
    Vec2 to = vec2_sub(target, from);
    float angle_from_down = SDL_atan2f(to.x, SDL_max(to.y, 1.0f));
    return SDL_clamp(angle_from_down, -max_angle, max_angle);
}

/* The unit vector for an aim_angle (angle 0 = straight down). */
static Vec2 aim_dir(float angle_from_down)
{
    return vec2(SDL_sinf(angle_from_down), SDL_cosf(angle_from_down));
}

static void add_fan(BossActions *out, Vec2 from, Vec2 target, int count, float spread, float max_angle)
{
    float angle_from_down = aim_angle(from, target, max_angle);
    Vec2 aim = aim_dir(angle_from_down);
    for (int i = 0; i < count && out->shot_count < BOSS_MAX_SHOTS; i++) {
        float angle = ((float)i - (float)(count - 1) * 0.5f) * spread;
        out->shot_pos[out->shot_count] = from;
        out->shot_dir[out->shot_count] = rotate(aim, angle);
        out->shot_count++;
    }
}

/* How each boss fires, by tier: the first one is an introduction, later
 * ones bring the full pattern. max_angle limits how far from straight down
 * its shots may aim: a narrow limit means a ship can hide behind a wall,
 * a wide one lets the boss shoot sideways round it. */
typedef struct FireStyle {
    int   fan[4];           /* shots per volley, by phase (index 0 unused) */
    float spread;           /* radians between the shots of a fan */
    float max_angle;        /* radians: the aim is clamped to +/- this from straight down */
    float interval_scale;   /* x the volley interval (bigger = slower) */
} FireStyle;

static const FireStyle FIRE_STYLES[] = {
    { { 0, 1, 3, 3 }, 0.12f, 0.44f, 1.3f },   /* tier 1 (wave 4): about 25 degrees */
    { { 0, 3, 5, 5 }, 0.18f, 0.75f, 1.1f },   /* tier 2 (wave 8): about 43 degrees */
    { { 0, 3, 5, 5 }, 0.22f, 1.20f, 1.0f },   /* tier 3+ (wave 12...): about 69 degrees */
};
enum { FIRE_STYLE_COUNT = sizeof FIRE_STYLES / sizeof FIRE_STYLES[0] };

static const FireStyle *fire_style(const Boss *b)
{
    int i = SDL_clamp(b->tier - 1, 0, FIRE_STYLE_COUNT - 1);
    return &FIRE_STYLES[i];
}

static int phase_for(const Boss *b)
{
    float health = (float)b->hp / (float)b->max_hp;
    if (health > 0.6f) return 1;
    if (health > 0.3f) return 2;
    return 3;
}

static void update_fighting(Boss *b, float dt, Vec2 player, bool attack, float fire_rate, BossActions *out)
{
    int phase = phase_for(b);
    if (phase > b->phase) {
        b->phase = phase;
        out->new_phase = phase;
        if (phase == 3) b->laser_cooldown = 1.5f;   /* the first laser comes soon */
    }

    /* A dead player can't be aimed at: drop any laser and hold fire. */
    if (!attack && b->laser != LASER_IDLE) {
        b->laser = LASER_IDLE;
        b->laser_cooldown = 2.0f;
    }

    /* Movement. */
    switch (b->laser) {
    case LASER_TRACKING: {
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
        break;
    }
    case LASER_WARNING:
        b->laser_timer -= dt;
        if (b->laser_timer <= 0.0f) {
            b->laser = LASER_FIRING;
            b->laser_timer = FIRING_TIME;
            out->laser_fired = true;
        }
        break;
    case LASER_FIRING:
        b->laser_timer -= dt;
        if (b->laser_timer <= 0.0f) {
            b->laser = LASER_IDLE;
            b->laser_cooldown = LASER_COOLDOWN;
        }
        break;
    case LASER_IDLE: {
        float speed = PATROL_SPEED * (1.0f + 0.3f * (float)(b->phase - 1));
        b->pos.x += b->dir * speed * dt;
        if (b->pos.x > (float)GAME_WIDTH - SIDE_MARGIN) { b->pos.x = (float)GAME_WIDTH - SIDE_MARGIN; b->dir = -1.0f; }
        if (b->pos.x < SIDE_MARGIN)                     { b->pos.x = SIDE_MARGIN;                     b->dir =  1.0f; }
        break;
    }
    }
    b->pos.x = SDL_clamp(b->pos.x, SIDE_MARGIN, (float)GAME_WIDTH - SIDE_MARGIN);
    b->pos.y = BOSS_HOVER_Y + 10.0f * SDL_sinf(b->time * 1.7f);   /* a slow hover bob */

    /* The barrels turn towards the player, at a limited speed so they swing
     * rather than snap, and never past this boss's aim limit (so on the
     * first boss they also show how far it can shoot). With no player to
     * aim at they swing back to straight down. */
    const FireStyle *aim_style = fire_style(b);
    for (int i = 0; i < BOSS_TURRETS; i++) {
        float want = attack ? aim_angle(boss_turret_pos(b, i), player, aim_style->max_angle) : 0.0f;
        float step = TURRET_TURN_SPEED * dt;
        b->turret_aim[i] += SDL_clamp(want - b->turret_aim[i], -step, step);
    }

    if (!attack) return;

    /* Volleys (not while the laser is warming up or firing: one threat at a time). */
    if (b->laser == LASER_IDLE || b->laser == LASER_TRACKING) {
        b->fire_timer -= dt;
        if (b->fire_timer <= 0.0f) {
            static const float INTERVAL[4] = { 0.0f, 1.5f, 1.2f, 1.0f };   /* by phase */
            const FireStyle *style = fire_style(b);
            b->fire_timer = INTERVAL[b->phase] * style->interval_scale / SDL_max(fire_rate, 0.1f);
            int fan = style->fan[b->phase];
            bool any_turret = false;
            for (int i = 0; i < BOSS_TURRETS; i++) {
                if (b->turret_hp[i] <= 0) continue;
                any_turret = true;
                /* From the barrel's tip: turret centre + barrel length along its aim. */
                Vec2 muzzle = vec2_add(boss_turret_pos(b, i), vec2_scale(aim_dir(b->turret_aim[i]), TURRET_BARREL));
                add_fan(out, muzzle, player, fan,
                        style->spread, style->max_angle);
            }
            if (!any_turret) {   /* both turrets gone: the core shoots instead */
                add_fan(out, vec2_add(boss_core_pos(b), vec2(0.0f, 40.0f)), player, SDL_min(fan, 3),
                        style->spread, style->max_angle);
            }
        }
    }

    if (b->phase >= 2) {
        b->spawn_timer -= dt;
        if (b->spawn_timer <= 0.0f) {
            b->spawn_timer = 7.0f;
            out->spawn_splitlings = true;
        }
        b->bomb_timer -= dt;
        if (b->bomb_timer <= 0.0f && SDL_fabsf(player.x - b->pos.x) < 140.0f && b->laser == LASER_IDLE) {
            b->bomb_timer = 2.5f;
            out->drop_bomb = true;
        }
    }

    if (b->phase >= 3 && b->laser == LASER_IDLE) {
        b->laser_cooldown -= dt;
        if (b->laser_cooldown <= 0.0f) {
            b->laser = LASER_TRACKING;
            b->laser_timer = 0.0f;
        }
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
    for (int i = 0; i < BOSS_TURRETS; i++) {
        b->turret_flash[i] = SDL_max(b->turret_flash[i] - dt, 0.0f);
    }

    switch (b->state) {
    case BOSS_ENTERING:
        b->pos.y += ENTER_SPEED * dt;
        if (b->pos.y >= BOSS_HOVER_Y) {
            b->pos.y = BOSS_HOVER_Y;
            b->state = BOSS_FIGHTING;
        }
        break;
    case BOSS_FIGHTING:
        update_fighting(b, dt, player, attack, fire_rate, out);
        break;
    case BOSS_DYING:
        b->death_timer += dt;
        if (b->death_timer >= b->next_explosion) {
            b->next_explosion += DEATH_BLAST_GAP;
            out->explosion = true;
            out->explosion_pos = vec2(b->pos.x + rng_float_range(rng, -170.0f, 170.0f),
                                      b->pos.y + rng_float_range(rng, -45.0f, 60.0f));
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

BossPart boss_hit(Boss *b, Vec2 center, Vec2 size, bool *destroyed)
{
    *destroyed = false;
    if (b->state != BOSS_FIGHTING) {
        return BOSS_PART_NONE;   /* flying in or blowing up: shots pass */
    }
    for (int i = 0; i < BOSS_TURRETS; i++) {
        if (b->turret_hp[i] > 0 && aabb_overlap(center, size, boss_turret_pos(b, i), TURRET_SIZE)) {
            b->turret_hp[i]--;
            b->turret_flash[i] = 0.12f;
            *destroyed = (b->turret_hp[i] == 0);
            return BOSS_PART_TURRET;
        }
    }
    if (aabb_overlap(center, size, vec2_add(b->pos, CORE_HIT_OFFSET), CORE_HIT_SIZE)) {
        b->hp--;
        b->flash = 0.12f;
        if (b->hp <= 0) {
            b->hp = 0;
            b->state = BOSS_DYING;
            b->laser = LASER_IDLE;
            b->death_timer = 0.0f;
            b->next_explosion = 0.0f;
            *destroyed = true;
        }
        return BOSS_PART_CORE;
    }
    /* The hull, except the channel up the middle that leads to the core. */
    bool in_channel = SDL_fabsf(center.x - b->pos.x) < CORE_HIT_SIZE.x * 0.5f;
    if (!in_channel && aabb_overlap(center, size, b->pos, HULL_SIZE)) {
        return BOSS_PART_HULL;
    }
    return BOSS_PART_NONE;
}

/* ---------------------------------------------------------------------------
 * Drawing (vector art; a generated sprite comes in M7 stage 4)
 * --------------------------------------------------------------------------- */

static const Color HULL_COLOR   = { 0.75f, 0.3f, 1.0f, 1.0f };    /* violet */
static const Color TURRET_COLOR = { 1.0f, 0.6f, 0.15f, 1.0f };    /* amber */
static const Color DEAD_COLOR   = { 0.35f, 0.25f, 0.4f, 0.8f };   /* a destroyed turret */
static const Color CORE_COLORS[4] = {
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.2f, 1.0f, 1.0f, 1.0f },   /* phase 1: cyan */
    { 1.0f, 0.9f, 0.2f, 1.0f },   /* phase 2: yellow */
    { 1.0f, 0.2f, 0.25f, 1.0f },  /* phase 3: red */
};
static const Color WHITE = { 2.0f, 2.0f, 2.0f, 1.0f };

static void draw_hull(Renderer *r, Vec2 p, Color c)
{
    /* The outline, clockwise from the top left. */
    static const Vec2 HULL[] = {
        { -190.0f, -30.0f }, { -120.0f, -60.0f }, { 120.0f, -60.0f }, { 190.0f, -30.0f },
        {  200.0f,  10.0f }, {  150.0f,  60.0f }, {  60.0f,  55.0f }, {  30.0f,  75.0f },
        {  -30.0f,  75.0f }, {  -60.0f,  55.0f }, { -150.0f, 60.0f }, { -200.0f, 10.0f },
    };
    enum { N = sizeof HULL / sizeof HULL[0] };   /* number of points: array size / one element */
    neon_poly(r, HULL, N, p, 4.0f, c);
    /* Inner panel lines. */
    Color inner = c;
    inner.a *= 0.55f;
    neon_line(r, vec2(p.x - 120.0f, p.y - 35.0f), vec2(p.x + 120.0f, p.y - 35.0f), 2.0f, inner);
    neon_line(r, vec2(p.x - 120.0f, p.y - 35.0f), vec2(p.x - 60.0f, p.y + 40.0f), 2.0f, inner);
    neon_line(r, vec2(p.x + 120.0f, p.y - 35.0f), vec2(p.x + 60.0f, p.y + 40.0f), 2.0f, inner);
    neon_line(r, vec2(p.x - 190.0f, p.y - 5.0f), vec2(p.x - 120.0f, p.y - 5.0f), 2.0f, inner);
    neon_line(r, vec2(p.x + 120.0f, p.y - 5.0f), vec2(p.x + 190.0f, p.y - 5.0f), 2.0f, inner);
}

/* Fills 'out' with 'count' points on a circle of the given radius around
 * (0, 0), for neon_poly. A circle drawn as a many-sided polygon: with 16+
 * sides the straight edges are too short to see. */
static void circle_points(Vec2 *out, int count, float radius)
{
    for (int i = 0; i < count; i++) {
        float a = (float)i * 2.0f * SDL_PI_F / (float)count;
        out[i] = vec2(radius * SDL_cosf(a), radius * SDL_sinf(a));
    }
}

/* A turret: a round gun pod, so it sits neatly in the hull sprite's round
 * socket (square corners looked wrong against the curved hull), with a
 * short barrel pointing down. */
static void draw_turret(Renderer *r, Vec2 p, float aim, Color c, bool alive)
{
    enum { N = 20 };
    Vec2 ring[N];
    circle_points(ring, N, 18.0f);
    neon_poly(r, ring, N, p, 3.0f, c);
    if (alive) {   /* a glowing centre and the barrel, turned to its aim */
        Vec2 d = aim_dir(aim);
        renderer_rect(r, p, 8.0f, 8.0f, c);
        neon_line(r, vec2_add(p, vec2_scale(d, 18.0f)), vec2_add(p, vec2_scale(d, TURRET_BARREL)), 5.0f, c);
    } else {       /* broken: a crack across it */
        neon_line(r, vec2(p.x - 13.0f, p.y - 13.0f), vec2(p.x + 13.0f, p.y + 13.0f), 2.0f, c);
    }
}

void boss_draw(const Boss *b, Renderer *r, const Texture *hull_sprite, float alpha, float ground_y)
{
    if (b->state == BOSS_NONE) return;
    Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);

    /* Dying: the whole ship flickers as it breaks up. */
    if (b->state == BOSS_DYING && ((int)(b->death_timer * 20.0f) % 2) == 0) {
        return;
    }

    /* The laser first, so the ship is drawn over the top of the beam. */
    if (b->state == BOSS_FIGHTING && (b->laser == LASER_WARNING || b->laser == LASER_FIRING)) {
        float top = boss_bottom(b) - (b->pos.y - p.y);
        if (b->laser == LASER_WARNING) {
            /* A thin flickering line and a mark on the ground: "it fires HERE". */
            bool on = ((int)(b->laser_timer * 16.0f) % 2) == 0;
            Color warn = { 1.0f, 0.15f, 0.2f, on ? 0.9f : 0.4f };
            neon_line(r, vec2(b->laser_x, top), vec2(b->laser_x, ground_y), 2.0f, warn);
            float hw = BOSS_LASER_WIDTH * 0.5f;
            neon_line(r, vec2(b->laser_x - hw, ground_y + 10.0f), vec2(b->laser_x + hw, ground_y + 10.0f), 3.0f, warn);
        } else {
            float hw = BOSS_LASER_WIDTH * 0.5f;
            Color edge = { 2.2f, 0.3f, 0.4f, 1.0f };
            Color fill = { 1.6f, 0.4f, 0.5f, 0.55f };
            Color core = { 2.5f, 2.0f, 2.0f, 1.0f };
            float mid = (top + ground_y) * 0.5f, h = ground_y - top;
            renderer_rect(r, vec2(b->laser_x, mid), BOSS_LASER_WIDTH, h, fill);
            renderer_rect(r, vec2(b->laser_x, mid), BOSS_LASER_WIDTH * 0.3f, h, core);
            neon_line(r, vec2(b->laser_x - hw, top), vec2(b->laser_x - hw, ground_y), 3.0f, edge);
            neon_line(r, vec2(b->laser_x + hw, top), vec2(b->laser_x + hw, ground_y), 3.0f, edge);
        }
    }

    if (hull_sprite != NULL) {
        /* Keep the image's proportions; x1.3 makes its lines bloom like the
         * vector outlines (the same trick as the enemy sprites). */
        float h = BOSS_SPRITE_WIDTH * (float)hull_sprite->height / (float)hull_sprite->width;
        renderer_sprite(r, hull_sprite, p, BOSS_SPRITE_WIDTH, h, 0.0f, (Color){ 1.3f, 1.3f, 1.3f, 1.0f });
    } else {
        draw_hull(r, p, HULL_COLOR);
    }
    for (int i = 0; i < BOSS_TURRETS; i++) {
        bool alive = b->turret_hp[i] > 0;
        Color c = !alive ? DEAD_COLOR : (b->turret_flash[i] > 0.0f ? WHITE : TURRET_COLOR);
        draw_turret(r, vec2_add(p, TURRET_OFFSET[i]), b->turret_aim[i], c, alive);
    }

    /* The core: a pulsing round orb with a glow, coloured by phase (round,
     * like the turrets, to suit the curved hull). */
    Vec2 cp = vec2_add(p, CORE_OFFSET);
    Color cc = (b->flash > 0.0f) ? WHITE : CORE_COLORS[SDL_clamp(b->phase, 1, 3)];
    float pulse = 1.0f + 0.12f * SDL_sinf(b->time * (3.0f + 2.0f * (float)b->phase));
    enum { CORE_N = 24 };
    Vec2 orb[CORE_N], inner[CORE_N];
    circle_points(orb, CORE_N, 26.0f * pulse);
    circle_points(inner, CORE_N, 12.0f * pulse);
    Color glow = cc;
    glow.a = 0.5f;
    renderer_glow(r, cp, 46.0f * pulse, glow);
    neon_poly(r, orb, CORE_N, cp, 4.0f, cc);
    neon_poly(r, inner, CORE_N, cp, 2.5f, color_scale(cc, 1.5f));
}
