/* =============================================================================
 * game/ship.c: the ship table and the ships' vector hulls (see ship.h)
 * ============================================================================= */

#include "game/ship.h"

#include <SDL3/SDL_stdinc.h>   /* SDL_snprintf */
#include "core/tuning.h"   /* tune.*: the gameplay numbers */

static ShipDef SHIPS[SHIP_COUNT] = {
    [SHIP_VANGUARD] = {
        .name = "VANGUARD", .about = "BALANCED ALL-ROUNDER",
        .unlock_id = NULL, .unlock_text = "",
        .color = { 0.1f, 0.95f, 1.0f, 1.0f },
    },
    [SHIP_STRIDER] = {
        .name = "STRIDER", .about = "FAST. QUICK GUN. ONE LIFE LESS",
        .unlock_id = "first_boss", .unlock_text = "DEFEAT A BOSS TO UNLOCK",
        .color = { 0.4f, 1.0f, 0.45f, 1.0f },
    },
    [SHIP_JUGGERNAUT] = {
        .name = "JUGGERNAUT", .about = "SLOW. TWIN SHOTS. WAVE SHIELD", .twin_shot = true, .wave_shield = true,
        .unlock_id = "wave_15", .unlock_text = "CLEAR WAVE 15 TO UNLOCK",
        .color = { 1.0f, 0.6f, 0.15f, 1.0f },
    },
};

/* M16: a row of SHIPS with its numbers filled in from the tuning file
 * (data/tuning.cfg), so the code never reads a stale copy. Every use of the
 * table goes through here. */
static const ShipDef *SHIPS_row(int i)
{
    ShipDef *p = &SHIPS[i];
    const int k = i;   /* its column in the tuning file */
    p->speed = tune.ship_speed[k];
    p->cooldown = tune.ship_cooldown[k];
    p->lives_delta = tune.ship_lives_delta[k];
    return p;
}


const ShipDef *ship_def(ShipType type)
{
    return SHIPS_row((type >= 0 && type < SHIP_COUNT) ? type : SHIP_VANGUARD);
}

bool ship_unlocked_by(ShipType type, const GameEvent *e)
{
    (void)type;
    (void)e;
    return false;   /* achievements open the ships: see bulwark_ship_achievement */
}

const char *bulwark_ship_achievement(int ship)
{
    return (ship >= 0 && ship < SHIP_COUNT) ? SHIPS[ship].unlock_id : NULL;
}

void bulwark_ship_stats(const ShipDef *def, char *text, size_t size)
{
    /* '+ 0.5f' before the int cast rounds to the nearest whole percent. */
    SDL_snprintf(text, size, "SPEED %d%%   GUN %d%%", (int)(def->speed * 100.0f + 0.5f), (int)(100.0f / def->cooldown + 0.5f));
}

/* A triangle given as offsets from 'o', times 's'. */
static void tri(Renderer *r, Vec2 o, float s, float ax, float ay, float bx, float by, float cx, float cy, Color c)
{
    renderer_triangle(r, vec2(o.x + ax * s, o.y + ay * s), vec2(o.x + bx * s, o.y + by * s),
                      vec2(o.x + cx * s, o.y + cy * s), c);
}

void ship_draw_hull(Renderer *r, ShipType type, Vec2 o, float s, float a)
{
    const Color cutout = { 0.02f, 0.01f, 0.06f, 1.0f };   /* the background colour: "holes" */
    Color hull = ship_def(type)->color;
    hull.a = a;
    const Color accent = { 1.0f, 0.2f, 0.8f, a };
    switch (type) {
    case SHIP_STRIDER:
        /* A long, thin dart with swept-back fins. */
        tri(r, o, s, 0.0f, -46.0f, -16.0f, 28.0f, 16.0f, 28.0f, hull);
        tri(r, o, s, -12.0f, 6.0f, -38.0f, 30.0f, -10.0f, 26.0f, hull);
        tri(r, o, s, 12.0f, 6.0f, 38.0f, 30.0f, 10.0f, 26.0f, hull);
        tri(r, o, s, 0.0f, -18.0f, -6.0f, 22.0f, 6.0f, 22.0f, cutout);
        renderer_rect(r, vec2(o.x - 34.0f * s, o.y + 28.0f * s), 5.0f * s, 6.0f * s, accent);
        renderer_rect(r, vec2(o.x + 34.0f * s, o.y + 28.0f * s), 5.0f * s, 6.0f * s, accent);
        break;
    case SHIP_JUGGERNAUT:
        /* A broad, blunt wedge with two gun pods. */
        tri(r, o, s, -20.0f, -30.0f, -50.0f, 28.0f, 50.0f, 28.0f, hull);
        tri(r, o, s, 20.0f, -30.0f, -20.0f, -30.0f, 50.0f, 28.0f, hull);
        tri(r, o, s, 0.0f, -6.0f, -28.0f, 28.0f, 28.0f, 28.0f, cutout);
        renderer_rect(r, vec2(o.x - 14.0f * s, o.y - 34.0f * s), 7.0f * s, 14.0f * s, hull);
        renderer_rect(r, vec2(o.x + 14.0f * s, o.y - 34.0f * s), 7.0f * s, 14.0f * s, hull);
        renderer_rect(r, vec2(o.x - 46.0f * s, o.y + 24.0f * s), 6.0f * s, 10.0f * s, accent);
        renderer_rect(r, vec2(o.x + 46.0f * s, o.y + 24.0f * s), 6.0f * s, 10.0f * s, accent);
        break;
    case SHIP_VANGUARD:
    case SHIP_COUNT:
    default:
        /* The original: a big arrowhead with a darker one cut out of it. */
        tri(r, o, s, 0.0f, -40.0f, -44.0f, 28.0f, 44.0f, 28.0f, hull);
        tri(r, o, s, 0.0f, -10.0f, -24.0f, 28.0f, 24.0f, 28.0f, cutout);
        renderer_rect(r, vec2(o.x - 40.0f * s, o.y + 24.0f * s), 6.0f * s, 10.0f * s, accent);
        renderer_rect(r, vec2(o.x + 40.0f * s, o.y + 24.0f * s), 6.0f * s, 10.0f * s, accent);
        break;
    }
}
