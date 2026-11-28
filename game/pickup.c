/* =============================================================================
 * game/pickup.c: falling power-up capsules (see pickup.h)
 * ============================================================================= */

#include "game/pickup.h"

#include <string.h>
#include "render/font.h"
#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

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

static PickupInfo PICKUP_INFO[PICKUP_TYPE_COUNT] = {
    [PICKUP_RAPID] = { .name = "RAPID", .letter = 'R', .color = { 1.0f, 0.85f, 0.15f, 1.0f }, .weapon = WEAPON_RAPID, .special = false },   /* amber   */
    [PICKUP_SPREAD] = { .name = "SPREAD", .letter = 'S', .color = { 0.3f, 1.0f, 0.35f, 1.0f }, .weapon = WEAPON_SPREAD, .special = false },   /* green   */
    [PICKUP_LASER] = { .name = "LASER", .letter = 'L', .color = { 1.0f, 0.3f, 0.95f, 1.0f }, .weapon = WEAPON_LASER, .special = false },   /* magenta */
    [PICKUP_SHIELD] = { .name = "SHIELD", .letter = 'O', .color = { 0.35f, 0.55f, 1.0f, 1.0f }, .weapon = WEAPON_BASIC, .special = true },   /* blue: a bubble */
    [PICKUP_DRONES] = { .name = "DRONES", .letter = 'D', .color = { 0.3f, 0.9f, 1.0f, 1.0f }, .weapon = WEAPON_BASIC, .special = true },   /* sky     */
    [PICKUP_BOMB] = { .name = "BOMB", .letter = 'B', .color = { 1.0f, 0.3f, 0.2f, 1.0f }, .weapon = WEAPON_BASIC, .special = true },   /* red: grows on later waves (M11) */
    [PICKUP_SLOWMO] = { .name = "SLOW-MO", .letter = 'T', .color = { 0.7f, 0.4f, 1.0f, 1.0f }, .weapon = WEAPON_BASIC, .special = true },   /* violet: T for time */
    [PICKUP_REPAIR] = { .name = "REPAIR", .letter = 'W', .color = { 0.9f, 0.95f, 0.9f, 1.0f }, .weapon = WEAPON_BASIC, .special = true },   /* white: W for walls */
    /* Weight 1 of about 95: roughly one capsule in a hundred is a 1-UP. */
    [PICKUP_ONE_UP] = { .name = "1-UP", .letter = '1', .color = { 1.0f, 0.4f, 0.7f, 1.0f }, .weapon = WEAPON_BASIC, .special = false },   /* pink    */
    [PICKUP_MEDAL] = { .name = "MEDAL", .letter = '*', .color = { 1.0f, 0.85f, 0.35f, 1.0f }, .weapon = WEAPON_BASIC, .special = false },   /* gold    */
};

/* M16: a row of PICKUP_INFO with its numbers filled in from the tuning file
 * (data/tuning.cfg), so the code never reads a stale copy. Every use of the
 * table goes through here. */
static const PickupInfo *PICKUP_INFO_row(int i)
{
    PickupInfo *p = &PICKUP_INFO[i];
    const int k = i;   /* its column in the tuning file */
    p->weight = tune.pickup_weight[k];
    return p;
}


/* Out-of-range types (a bug) read row 0 instead of memory past the table. */
static const PickupInfo *info(PickupType type)
{
    return PICKUP_INFO_row((type >= 0 && type < PICKUP_TYPE_COUNT) ? type : 0);
}

const char *pickup_name(PickupType type)   { return info(type)->name; }
char        pickup_letter(PickupType type) { return info(type)->letter; }
Color       pickup_color(PickupType type)  { return info(type)->color; }
WeaponType  pickup_weapon(PickupType type) { return info(type)->weapon; }
bool        pickup_is_special(PickupType type) { return info(type)->special; }

PickupType pickup_for_weapon(WeaponType weapon)
{
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        if (weapon != WEAPON_BASIC && (*PICKUP_INFO_row(t)).weapon == weapon) return (PickupType)t;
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
    const float rest_y = ground_y - tune.pickup_size * 0.5f;   /* lying ON the ground line */
    for (int i = 0; i < PICKUP_MAX; i++) {
        Pickup *c = &p->items[i];
        if (!c->alive) continue;
        c->prev_pos = c->pos;
        c->age     += dt;
        if (c->pos.y < rest_y) {
            /* Falling, with a gentle sideways sway so it catches the eye.
             * The sway is a VELOCITY (cosine), so the capsule drifts no
             * more than about 14 units either side of where it dropped. */
            c->pos.y += tune.pickup_fall_speed * dt;
            c->pos.x += SDL_cosf(c->age * tune.pickup_sway_rate) * tune.pickup_sway_speed * dt;
            if (c->pos.y > rest_y) c->pos.y = rest_y;
        } else if (c->type == PICKUP_MEDAL) {
            c->alive = false;      /* a medal on the ground is a missed medal */
            medals_missed++;
        } else {
            c->ground += dt;
            if (c->ground >= tune.pickup_ground_time) {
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
    /* Indexed by EnemyType (data/tuning.cfg: pickup_drop_chance, M16). Tough
     * enemies (more hits, more danger) pay more; an Elite always drops one. */
    return (type >= 0 && type < ENEMY_TYPE_COUNT) ? tune.pickup_drop_chance[type] : 0.0f;
}

int pickup_weight(PickupType type)
{
    return info(type)->weight;
}

PickupType pickup_choose(Rng *rng)
{
    return pickup_choose_bomb_weight(rng, (*PICKUP_INFO_row(PICKUP_BOMB)).weight);
}

PickupType pickup_choose_bomb_weight(Rng *rng, int bomb_weight)
{
    /* A WEIGHTED choice: add up all the weights, pick a number below the
     * total, then walk the table subtracting weights until the number
     * falls inside one. A type with weight 16 is twice as likely as one
     * with weight 8. */
    int weights[PICKUP_TYPE_COUNT];
    int total = 0;
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        weights[t] = (t == PICKUP_BOMB) ? SDL_max(bomb_weight, 0) : (*PICKUP_INFO_row(t)).weight;
        total += weights[t];
    }
    int roll = rng_range(rng, 0, total);
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        if (roll < weights[t]) return (PickupType)t;
        roll -= weights[t];
    }
    return PICKUP_RAPID;   /* not reached; keeps the compiler sure we return something */
}

/* pickup_icon relies on the ART_PU_* entries being in PickupType order.
 * _Static_assert checks that WHILE COMPILING: if someone reorders one enum
 * but not the other, the build fails with this message instead of the game
 * quietly showing the wrong icons. */
_Static_assert(ART_PU_MEDAL - ART_PU_RAPID == PICKUP_MEDAL - PICKUP_RAPID &&
               ART_PU_SLOWMO - ART_PU_RAPID == PICKUP_SLOWMO - PICKUP_RAPID,
               "ART_PU_* must list the icons in PickupType order");

const Texture *pickup_icon(const Art *art, PickupType type)
{
    if (type < 0 || type >= PICKUP_TYPE_COUNT) return NULL;
    /* The icons are listed in the ArtId enum in PickupType order, so the
     * type is an offset from the first one. */
    return art_get(art, (ArtId)(ART_PU_RAPID + (int)type));
}

bool pickup_draw_icon(Renderer *r, const Art *art, PickupType type, Vec2 center, float size, float brightness)
{
    const Texture *tex = pickup_icon(art, type);
    if (tex == NULL) return false;
    /* Fit the longer side into 'size'; the other keeps the image's aspect. */
    float aspect = (float)tex->width / (float)tex->height;
    float w = aspect >= 1.0f ? size : size * aspect;
    float h = aspect >= 1.0f ? size / aspect : size;
    renderer_sprite(r, tex, center, w, h, 0.0f, (Color){ brightness, brightness, brightness, 1.0f });
    return true;
}

/* A neon ring of 'radius' round 'c' (24 straight pieces). */
static void draw_ring(Renderer *r, Vec2 c, float radius, Color col)
{
    enum { SEGMENTS = 24 };
    for (int i = 0; i < SEGMENTS; i++) {
        float a0 = (float)i / (float)SEGMENTS * 2.0f * SDL_PI_F;
        float a1 = (float)(i + 1) / (float)SEGMENTS * 2.0f * SDL_PI_F;
        neon_line(r, vec2(c.x + SDL_cosf(a0) * radius, c.y + SDL_sinf(a0) * radius),
                     vec2(c.x + SDL_cosf(a1) * radius, c.y + SDL_sinf(a1) * radius), 2.0f, col);
    }
}

/* The capsule's drawn size at design scale (the catch box is PICKUP_SIZE). */

/* Sprite mode (M9 stage 5): the generated icon in a pulsing ring of its
 * colour (the ring keeps every capsule reading as "pick me up", whatever
 * the icon). A medal spins: its width follows a cosine. */
static void draw_pickup_sprite(Renderer *r, const Art *art, const Pickup *c, Vec2 o, Color col, Color line, float pulse)
{
    if (c->type == PICKUP_MEDAL) {
        const Texture *tex = pickup_icon(art, c->type);
        float spin = SDL_fabsf(SDL_cosf(c->age * 5.0f)) * 0.8f + 0.2f;
        float h = 42.0f, w = h * (float)tex->width / (float)tex->height * spin;
        renderer_sprite(r, tex, o, w, h, 0.0f, (Color){ 2.2f * pulse, 2.2f * pulse, 2.2f * pulse, 1.0f });
    } else {
        draw_ring(r, o, tune.pickup_draw_size * 0.74f, color_with_alpha(line, 0.8f));
        pickup_draw_icon(r, art, c->type, o, tune.pickup_draw_size * 1.1f, 2.0f * pulse);
        /* M12: a glint running round the ring, like light catching a
         * turning capsule. */
        const Texture *dot = art_dot(art);
        if (dot != NULL) {
            float a = c->age * 3.2f, rad = tune.pickup_draw_size * 0.74f;
            Vec2  g = vec2(o.x + SDL_cosf(a) * rad, o.y + SDL_sinf(a) * rad);
            renderer_sprite(r, dot, g, 16.0f, 16.0f, 0.0f, (Color){ 2.0f, 2.0f, 2.0f, 0.8f });
            renderer_sprite(r, dot, g, 34.0f, 34.0f, 0.0f, color_with_alpha(col, 0.35f));
        }
    }
}

/* Vector mode medal: a small spinning gem, not a capsule: a diamond whose
 * width follows a cosine, so it looks like it turns. */
static void draw_medal_gem(Renderer *r, const Pickup *c, Vec2 o, Color line, Color fill)
{
    float spin = SDL_fabsf(SDL_cosf(c->age * 5.0f)) * 0.8f + 0.2f;
    const Vec2 gem[4] = { { 0.0f, -16.0f }, { 13.0f * spin, 0.0f }, { 0.0f, 16.0f }, { -13.0f * spin, 0.0f } };
    renderer_triangle(r, vec2_add(o, gem[0]), vec2_add(o, gem[1]), vec2_add(o, gem[3]), fill);
    renderer_triangle(r, vec2_add(o, gem[2]), vec2_add(o, gem[1]), vec2_add(o, gem[3]), fill);
    neon_poly(r, gem, 4, o, 2.5f, line);
}

/* Vector mode capsule: an elongated hexagon (pointy ends left and right),
 * filled dark so the letter stands out, outlined in neon. Six
 * corners, listed clockwise from the left point. */
static void draw_capsule(Renderer *r, const Pickup *c, Vec2 o, Color line, Color fill)
{
    const float hw = tune.pickup_draw_size * 0.62f, hh = tune.pickup_draw_size * 0.42f, cut = tune.pickup_draw_size * 0.28f;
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

void pickups_draw(const Pickups *p, Renderer *r, const Art *art, float alpha)
{
    for (int i = 0; i < PICKUP_MAX; i++) {
        const Pickup *c = &p->items[i];
        if (!c->alive) continue;

        /* In its last second on the ground it blinks, faster and faster
         * ("about to go"): hidden on alternate 1/12ths of a second. */
        float left = tune.pickup_ground_time - c->ground;
        float rate = r->style.reduce_flashing ? 4.0f : 12.0f;   /* slower with reduce flashing */
        if (c->ground > 0.0f && left < 1.0f && ((int)(left * rate) % 2) == 1) {
            continue;
        }

        Vec2  o     = vec2_lerp(c->prev_pos, c->pos, alpha);
        /* M12: a gentle bob while it falls (not once it's on the ground). */
        if (c->ground <= 0.0f) o.x += 4.0f * SDL_sinf(c->age * 2.6f);
        renderer_set_scale(r, o, WORLD_SCALE);
        Color col   = pickup_color(c->type);
        /* A pulse between 0.8x and 1.2x (neon_line then doubles it to HDR):
         * the beat catches the eye, "good thing, grab it". */
        float pulse = 1.0f + 0.2f * SDL_sinf(c->age * 7.0f);
        Color line  = { col.r * pulse, col.g * pulse, col.b * pulse, 1.0f };
        Color fill  = { col.r * 0.18f, col.g * 0.18f, col.b * 0.18f, 0.85f };

        if (pickup_icon(art, c->type) != NULL) {
            draw_pickup_sprite(r, art, c, o, col, line, pulse);
        } else if (c->type == PICKUP_MEDAL) {
            draw_medal_gem(r, c, o, line, fill);
        } else {
            draw_capsule(r, c, o, line, fill);
        }
        renderer_reset_scale(r);
    }
}
