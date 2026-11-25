/* =============================================================================
 * game/pickup.c: falling power-up capsules (see pickup.h)
 * ============================================================================= */

#include "game/pickup.h"

#include <string.h>
#include "render/font.h"
#include "render/neon.h"

/* One row per pickup type: what it's called, the letter on its capsule and
 * its colour. A table instead of a switch per question: adding a pickup is
 * one new row. */
typedef struct PickupInfo {
    const char *name;
    char        letter;
    Color       color;
    WeaponType  weapon;   /* the weapon it gives (WEAPON_BASIC: not a weapon) */
    int         weight;   /* how likely it is to drop, relative to the others */
    bool        special;  /* stored for later (true) or acts when caught (false) */
} PickupInfo;

static const PickupInfo PICKUP_INFO[PICKUP_TYPE_COUNT] = {
    [PICKUP_RAPID]  = { "RAPID",  'R', { 1.0f, 0.85f, 0.15f, 1.0f }, WEAPON_RAPID,  16, false },   /* amber   */
    [PICKUP_SPREAD] = { "SPREAD", 'S', { 0.3f, 1.0f, 0.35f, 1.0f },  WEAPON_SPREAD, 16, false },   /* green   */
    [PICKUP_LASER]  = { "LASER",  'L', { 1.0f, 0.3f, 0.95f, 1.0f },  WEAPON_LASER,  14, false },   /* magenta */
    [PICKUP_SHIELD] = { "SHIELD", 'O', { 0.35f, 0.55f, 1.0f, 1.0f }, WEAPON_BASIC,  12, true },   /* blue: a bubble */
    [PICKUP_DRONES] = { "DRONES", 'D', { 0.3f, 0.9f, 1.0f, 1.0f },   WEAPON_BASIC,  10, true },   /* sky     */
    [PICKUP_BOMB]   = { "BOMB",   'B', { 1.0f, 0.3f, 0.2f, 1.0f },   WEAPON_BASIC,   7, true },   /* red     */
    [PICKUP_SLOWMO] = { "SLOW-MO", 'T', { 0.7f, 0.4f, 1.0f, 1.0f },  WEAPON_BASIC,  10, true },   /* violet: T for time */
    [PICKUP_REPAIR] = { "REPAIR", 'W', { 0.9f, 0.95f, 0.9f, 1.0f },  WEAPON_BASIC,   8, true },   /* white: W for walls */
    /* Weight 1 of about 95: roughly one capsule in a hundred is a 1-UP. */
    [PICKUP_ONE_UP] = { "1-UP",   '1', { 1.0f, 0.4f, 0.7f, 1.0f },   WEAPON_BASIC,   1, false },   /* pink    */
    [PICKUP_MEDAL]  = { "MEDAL",  '*', { 1.0f, 0.85f, 0.35f, 1.0f }, WEAPON_BASIC,   0, false },   /* gold    */
};

/* Out-of-range types (a bug) read row 0 instead of memory past the table. */
static const PickupInfo *info(PickupType type)
{
    return &PICKUP_INFO[(type >= 0 && type < PICKUP_TYPE_COUNT) ? type : 0];
}

const char *pickup_name(PickupType type)   { return info(type)->name; }
char        pickup_letter(PickupType type) { return info(type)->letter; }
Color       pickup_color(PickupType type)  { return info(type)->color; }
WeaponType  pickup_weapon(PickupType type) { return info(type)->weapon; }
bool        pickup_is_special(PickupType type) { return info(type)->special; }

PickupType pickup_for_weapon(WeaponType weapon)
{
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        if (weapon != WEAPON_BASIC && PICKUP_INFO[t].weapon == weapon) return (PickupType)t;
    }
    return PICKUP_TYPE_COUNT;
}

void pickups_clear(Pickups *p)
{
    memset(p, 0, sizeof *p);   /* every 'alive' becomes false */
}

Pickup *pickups_spawn(Pickups *p, Vec2 pos, PickupType type)
{
    for (int i = 0; i < PICKUP_MAX; i++) {
        Pickup *c = &p->items[i];
        if (c->alive) continue;
        memset(c, 0, sizeof *c);   /* forget everything about the slot's last capsule */
        c->alive    = true;
        c->type     = type;
        c->pos      = pos;
        c->prev_pos = pos;
        return c;
    }
    return NULL;
}

int pickups_update(Pickups *p, float dt, float ground_y)
{
    int medals_missed = 0;
    const float rest_y = ground_y - PICKUP_SIZE * 0.5f;   /* lying ON the ground line */
    for (int i = 0; i < PICKUP_MAX; i++) {
        Pickup *c = &p->items[i];
        if (!c->alive) continue;
        c->prev_pos = c->pos;
        c->age     += dt;
        if (c->pos.y < rest_y) {
            /* Falling, with a gentle sideways sway so it catches the eye.
             * The sway is a VELOCITY (cosine), so the capsule drifts no
             * more than about 14 units either side of where it dropped. */
            c->pos.y += PICKUP_FALL_SPEED * dt;
            c->pos.x += SDL_cosf(c->age * 3.0f) * 42.0f * dt;
            if (c->pos.y > rest_y) c->pos.y = rest_y;
        } else if (c->type == PICKUP_MEDAL) {
            c->alive = false;      /* a medal on the ground is a missed medal */
            medals_missed++;
        } else {
            c->ground += dt;
            if (c->ground >= PICKUP_GROUND_TIME) {
                c->alive = false;
            }
        }
    }
    return medals_missed;
}

int pickups_count_type(const Pickups *p, PickupType type)
{
    int n = 0;
    for (int i = 0; i < PICKUP_MAX; i++) {
        if (p->items[i].alive && p->items[i].type == type) n++;
    }
    return n;
}

int pickups_count(const Pickups *p)
{
    int n = 0;
    for (int i = 0; i < PICKUP_MAX; i++) {
        if (p->items[i].alive) n++;
    }
    return n;
}

float pickup_drop_chance(EnemyType type)
{
    /* Indexed by EnemyType. Tough enemies (more hits, more danger) pay more. */
    static const float CHANCE[ENEMY_TYPE_COUNT] = {
        [ENEMY_RAY]       = 0.030f,
        [ENEMY_HEX]       = 0.035f,
        [ENEMY_SHARD]     = 0.040f,
        [ENEMY_DIVER]     = 0.060f,
        [ENEMY_SHIELDED]  = 0.080f,
        [ENEMY_SPLITTER]  = 0.050f,
        [ENEMY_SPLITLING] = 0.020f,
        [ENEMY_GUNNER]    = 0.070f,
        [ENEMY_DRONE]     = 0.030f,
    };
    return (type >= 0 && type < ENEMY_TYPE_COUNT) ? CHANCE[type] : 0.0f;
}

PickupType pickup_choose(Rng *rng)
{
    /* A WEIGHTED choice: add up all the weights, pick a number below the
     * total, then walk the table subtracting weights until the number
     * falls inside one. A type with weight 16 is twice as likely as one
     * with weight 8. */
    int total = 0;
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) total += PICKUP_INFO[t].weight;
    int roll = rng_range(rng, 0, total);
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        if (roll < PICKUP_INFO[t].weight) return (PickupType)t;
        roll -= PICKUP_INFO[t].weight;
    }
    return PICKUP_RAPID;   /* not reached; keeps the compiler sure we return something */
}

void pickups_draw(const Pickups *p, Renderer *r, float alpha)
{
    for (int i = 0; i < PICKUP_MAX; i++) {
        const Pickup *c = &p->items[i];
        if (!c->alive) continue;

        /* In its last second on the ground it blinks, faster and faster
         * ("about to go"): hidden on alternate 1/12ths of a second. */
        float left = PICKUP_GROUND_TIME - c->ground;
        if (c->ground > 0.0f && left < 1.0f && ((int)(left * 12.0f) % 2) == 1) {
            continue;
        }

        Vec2  o     = vec2_lerp(c->prev_pos, c->pos, alpha);
        Color col   = pickup_color(c->type);
        /* A pulse between 0.8x and 1.2x (neon_line then doubles it to HDR):
         * the beat catches the eye, "good thing, grab it". */
        float pulse = 1.0f + 0.2f * SDL_sinf(c->age * 7.0f);
        Color line  = { col.r * pulse, col.g * pulse, col.b * pulse, 1.0f };
        Color fill  = { col.r * 0.18f, col.g * 0.18f, col.b * 0.18f, 0.85f };

        if (c->type == PICKUP_MEDAL) {
            /* A medal is a small spinning gem, not a capsule: a diamond
             * whose width follows a cosine, so it looks like it turns. */
            float spin = SDL_fabsf(SDL_cosf(c->age * 5.0f)) * 0.8f + 0.2f;
            const Vec2 gem[4] = { { 0.0f, -16.0f }, { 13.0f * spin, 0.0f }, { 0.0f, 16.0f }, { -13.0f * spin, 0.0f } };
            renderer_triangle(r, vec2_add(o, gem[0]), vec2_add(o, gem[1]), vec2_add(o, gem[3]), fill);
            renderer_triangle(r, vec2_add(o, gem[2]), vec2_add(o, gem[1]), vec2_add(o, gem[3]), fill);
            neon_poly(r, gem, 4, o, 2.5f, line);
            continue;
        }

        /* The capsule: an elongated hexagon (pointy ends left and right),
         * filled dark so the letter stands out, outlined in neon. Six
         * corners, listed clockwise from the left point. */
        const float hw = PICKUP_SIZE * 0.62f, hh = PICKUP_SIZE * 0.42f, cut = PICKUP_SIZE * 0.28f;
        Vec2 pts[6] = {
            { o.x - hw,       o.y },
            { o.x - hw + cut, o.y - hh },
            { o.x + hw - cut, o.y - hh },
            { o.x + hw,       o.y },
            { o.x + hw - cut, o.y + hh },
            { o.x - hw + cut, o.y + hh },
        };
        /* Filled as four triangles fanned out from the first corner. */
        for (int k = 1; k < 5; k++) {
            renderer_triangle(r, pts[0], pts[k], pts[k + 1], fill);
        }
        neon_poly(r, pts, 6, vec2(0.0f, 0.0f), 3.0f, line);   /* a closed outline through the 6 corners */

        /* The letter. font_draw_text wants a string, so build a two-char
         * one: the letter and the terminating '\0'. */
        char text[2] = { pickup_letter(c->type), '\0' };
        const Color letter = { 2.0f, 2.0f, 2.0f, 1.0f };
        font_draw_text(r, text, vec2(o.x, o.y - 11.0f), 22.0f, FONT_ALIGN_CENTER, letter);
    }
}
