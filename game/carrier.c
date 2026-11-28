/* =============================================================================
 * game/carrier.c: the bonus carrier (see carrier.h)
 * ============================================================================= */

#include "game/carrier.h"

#include <string.h>
#include "core/config.h"
#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */


void carrier_launch(Carrier *c, float dir)
{
    memset(c, 0, sizeof *c);
    c->active   = true;
    c->dir      = dir >= 0.0f ? 1.0f : -1.0f;
    c->hp       = CARRIER_HP;
    c->pos      = vec2(c->dir > 0.0f ? -tune.carrier_margin : (float)GAME_WIDTH + tune.carrier_margin, tune.carrier_y);
    c->prev_pos = c->pos;
}

bool carrier_update(Carrier *c, float dt)
{
    if (!c->active) return false;
    c->prev_pos = c->pos;
    c->anim    += dt;
    c->flash    = SDL_max(c->flash - dt, 0.0f);
    c->pos.x   += c->dir * tune.carrier_speed * dt;
    c->pos.y    = tune.carrier_y + tune.carrier_bob * SDL_sinf(c->anim * tune.carrier_bob_rate);   /* a slow float up and down */
    bool gone = (c->dir > 0.0f) ? c->pos.x > (float)GAME_WIDTH + tune.carrier_margin : c->pos.x < -tune.carrier_margin;
    if (gone) {
        c->active = false;
        return true;
    }
    return false;
}

bool carrier_hit(Carrier *c)
{
    if (!c->active) return false;
    c->hp--;
    c->flash = tune.carrier_flash_time;
    if (c->hp <= 0) {
        c->active = false;
        return true;
    }
    return false;
}

void carrier_draw(const Carrier *c, Renderer *r, const Art *art, float alpha)
{
    if (!c->active) return;
    Vec2 o = vec2_lerp(c->prev_pos, c->pos, alpha);
    renderer_set_scale(r, o, WORLD_SCALE);   /* design sizes below, drawn at WORLD_SCALE */

    /* The generated hull (M9 stage 5), 160 units long, flashing bright white
     * when hit. Its lights are part of the image; the cargo pod pulses. */
    const Texture *tex = art_get(art, ART_CARRIER);
    if (tex != NULL) {
        float w = 160.0f, h = w * (float)tex->height / (float)tex->width;
        float hit  = r->style.reduce_flashing ? tune.carrier_hit_glow_reduced : tune.carrier_hit_glow;   /* softer with reduce flashing */
        float glow = c->flash > 0.0f ? hit : tune.carrier_glow_base + tune.carrier_glow_pulse * SDL_sinf(c->anim * tune.carrier_pulse_speed);
        renderer_sprite(r, tex, o, w, h, 0.0f, (Color){ glow, glow, glow, 1.0f });
        renderer_reset_scale(r);
        return;
    }

    const Color gold  = { 1.0f, 0.78f, 0.3f, 1.0f };
    const Color white = { 1.2f, 1.2f, 1.2f, 1.0f };
    Color hull = (c->flash > 0.0f && !r->style.reduce_flashing) ? white : gold;

    /* An original long hull: a flat hexagon with a raised bridge on top and
     * a glowing cargo bay underneath (where the capsule waits). Points are
     * offsets from the centre, listed round the outline. */
    const Vec2 body[6] = {
        { -60.0f, 0.0f }, { -42.0f, -14.0f }, { 42.0f, -14.0f },
        {  60.0f, 0.0f }, {  42.0f,  14.0f }, { -42.0f, 14.0f },
    };
    const Vec2 bridge[4] = { { -20.0f, -14.0f }, { -12.0f, -26.0f }, { 12.0f, -26.0f }, { 20.0f, -14.0f } };
    neon_poly(r, body, 6, o, 3.0f, hull);
    neon_poly(r, bridge, 4, o, 2.5f, hull);

    /* Running lights along the hull, chasing in its flying direction. */
    for (int i = 0; i < 5; i++) {
        float phase = c->anim * tune.carrier_light_speed - (float)i * c->dir;
        float on = 0.5f + 0.5f * SDL_sinf(phase);
        Color light = { 1.0f * on + 0.2f, 0.35f * on + 0.1f, 0.9f * on + 0.2f, 1.0f };
        renderer_rect(r, vec2(o.x - 36.0f + (float)i * 18.0f, o.y), 6.0f, 4.0f, color_scale(light, tune.carrier_light_brightness));
    }

    /* The cargo bay: a pulsing capsule shape hanging under the hull. */
    float pulse = tune.carrier_bay_pulse_base + tune.carrier_bay_pulse_amp * SDL_sinf(c->anim * tune.carrier_pulse_speed);
    const Vec2 bay[6] = {
        { -16.0f, 22.0f }, { -10.0f, 16.0f }, { 10.0f, 16.0f },
        {  16.0f, 22.0f }, {  10.0f, 28.0f }, { -10.0f, 28.0f },
    };
    neon_poly(r, bay, 6, o, 2.0f, (Color){ 0.9f * pulse, 1.0f * pulse, 1.0f * pulse, 1.0f });
    renderer_reset_scale(r);
}
