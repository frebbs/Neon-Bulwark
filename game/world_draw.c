/* =============================================================================
 * game/world_draw.c: drawing the World
 *
 * Everything here takes a 'const World *': drawing can READ the game but
 * never change it (the compiler refuses any write through a const pointer).
 * That keeps rendering and rules apart: world.c changes the World once per
 * tick, this file shows it as often as the screen refreshes, and nothing a
 * frame draws can ever alter what happens in the game.
 * ============================================================================= */

#include "game/world.h"

#include "core/config.h"
#include "game/hud.h"
#include "render/neon.h"
#include "physics/aim2d.h"   /* aim2_x_at_y: where a straight flight reaches the ground */
#include "core/tuning.h"   /* tune.*: the tuned numbers */


/* Shots are HDR (above 1.0): the brightest things on screen. */
static const Color PLAYER_SHOT  = { 1.2f, 2.4f, 2.2f, 1.0f };
static const Color ENEMY_SHOT   = { 2.4f, 1.2f, 0.4f, 1.0f };
static const Color ENEMY_SHOT_CORE = { 2.6f, 2.4f, 2.1f, 1.0f };   /* white-hot (game review G-03) */
static const Color DANGER_MARK  = { 1.0f, 0.55f, 0.15f, 1.0f };



/* The screen-shake offset for this frame (render/shake.h, the LAYERED
 * wobble): the time is the tick counter plus the frame's share of the next
 * tick, so it is smooth between frames and drawing changes no game state. */
static Vec2 world_shake_offset(const World *w, float alpha)
{
    return shake_offset(&w->shake, tune.shake_max_offset, w->shake_strength, ((float)w->tick + alpha) * GAME_TICK_DT);
}


/* One full-screen background image at 'alpha' (1 = opaque). The textures are
 * premultiplied and the shader multiplies the tint by its alpha, so drawing
 * the new image at alpha t over the old one gives old x (1-t) + new x t:
 * a true crossfade. */
static void draw_background(Renderer *r, const Art *art, ArtId id, float alpha, float time)
{
    const Texture *tex = art_get(art, id);
    alpha *= art_fade_in(art, id);   /* M12: a background that just streamed in fades in */
    if (tex == NULL || alpha <= 0.0f) return;
    const Color dim = { tune.space_nebula_brightness, tune.space_nebula_brightness, tune.space_nebula_brightness, alpha };
    /* M12: the nebula is alive: it drifts on a slow loop (two sine waves at
     * unrelated periods, about 7 and 9 minutes) and breathes a little in
     * size. It's drawn 6 % oversize so its edges never come into view. */
    Vec2  drift = vec2(28.0f * SDL_sinf(time * 0.0151f), 18.0f * SDL_cosf(time * 0.0113f));
    float scale = 1.06f + 0.012f * SDL_sinf(time * 0.0089f);
    /* ...and the gas itself is in flux (flow.frag): wisps drift and curl
     * up to ~0.8 % of the image (about 15 units) and patches brighten and
     * dim by +-7 %. The flow's clock runs 4x real time (noticeable,
     * but not fast): each swirl takes 25-50 s, a few pixels a second. */
    renderer_flow_sprite(r, tex, vec2((float)GAME_WIDTH * 0.5f + drift.x, (float)GAME_HEIGHT * 0.5f + drift.y),
                         (float)GAME_WIDTH * scale, (float)GAME_HEIGHT * scale, dim, time * 4.0f, 0.008f, 0.07f);
}

/* Space colour and nebula: the far background, never shaken. 'w' may be
 * NULL (the menus): then it's the first background. In a game it's this
 * wave's background (M10), crossfading from the last wave's during the
 * wave intro. */
static void draw_space(Renderer *r, const Art *art, const World *w, const SpaceView *view, float alpha)
{
    /* Background of the play area (the letterbox bars outside it stay
     * black). It's drawn unshaken, so its edges never show. */
    const Color space = { 0.02f, 0.01f, 0.06f, 1.0f };
    renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f),
                  (float)GAME_WIDTH, (float)GAME_HEIGHT, space);

    /* Generated nebula layer, also unshaken (it's "far away"). It's dimmed
     * so it stays a backdrop and doesn't trigger the bloom. */
    int wave = (w != NULL) ? w->wave : 1;
    ArtId now = art_background(wave);
    float fade = 1.0f;
    if (w != NULL && w->phase == PHASE_WAVE_INTRO && wave > 1) {
        fade = clampf(w->phase_time / tune.space_bg_fade_time, 0.0f, 1.0f);
        fade = smoothstepf(fade);   /* eases in and out */
    }
    if (fade < 1.0f) {
        draw_background(r, art, art_background(wave - 1), 1.0f, view->time);
    }
    draw_background(r, art, now, fade, view->time);
    /* M12: stars, shooting stars, comets, planets and dust (game/space.c). */
    space_draw(view, r, art, alpha);
}

void world_draw_backdrop(Renderer *r, const Art *art, Uint64 tick, float alpha)
{
    /* Calm, from the menus' clock. Built from this tick and the last so the
     * stars glide between ticks like everything else (review: on a fast
     * monitor they stepped at 60 Hz). */
    SpaceView view = space_menu_view((float)tick * GAME_TICK_DT);
    view.prev_travel = space_menu_view((float)(tick > 0 ? tick - 1 : 0) * GAME_TICK_DT).travel;
    draw_space(r, art, NULL, &view, alpha);
}

/* The danger colour for ground marks: the colour-aid yellow, or the usual. */
static Color mark_color(const Renderer *r)
{
    return r->style.colour_aid ? NEON_AID_DANGER : DANGER_MARK;
}

/* A blast's width on the ground: a bar just below the ground line, with
 * an upward tick at each end marking the edge of the blast. */
static void blast_mark(Renderer *r, float x, float radius, Color c)
{
    const float y0 = WORLD_GROUND_Y + 10.0f;
    neon_line(r, vec2(x - radius, y0), vec2(x + radius, y0), 3.0f, c);
    neon_line(r, vec2(x - radius, y0), vec2(x - radius, y0 - 14.0f), 3.0f, c);
    neon_line(r, vec2(x + radius, y0), vec2(x + radius, y0 - 14.0f), 3.0f, c);
}

/* A warning on the ground under every falling bomb and Splitling, as wide
 * as the blast it will make, brightening as it gets closer. What you see
 * is exactly the danger zone, which keeps the blasts fair. */
static void draw_danger_marks(const World *w, Renderer *r)
{
    const float warn_height = 450.0f;   /* start warning this far above the ground */
    const float radius = bulwark_difficulty(w->difficulty)->blast_radius;
    for (int i = 0; i < BOMB_MAX + FORMATION_EXTRA; i++) {
        float x, y;
        if (i < BOMB_MAX) {
            const Bomb *b = &w->hazards.bombs[i];
            if (!b->alive) continue;
            x = b->pos.x;  y = b->pos.y;
        } else {
            const Enemy *e = &w->formation.enemies[FORMATION_MAX + (i - BOMB_MAX)];
            if (!e->alive || e->type != ENEMY_SPLITLING) continue;
            x = e->pos.x;  y = e->pos.y;
        }
        float closeness = 1.0f - (WORLD_GROUND_Y - y) / warn_height;   /* 0 far .. 1 landing */
        if (closeness <= 0.0f) continue;
        Color c = mark_color(r);
        c.a = 0.25f + 0.75f * clampf(closeness, 0.0f, 1.0f);
        blast_mark(r, x, radius, c);
        const float y0 = WORLD_GROUND_Y + 10.0f;
        if (r->style.colour_aid) {
            /* Hazard stripes under the bar: "danger zone" by pattern too. */
            for (int k = 0; x - radius + 6.0f + 16.0f * (float)k < x + radius - 6.0f; k++) {
                float sx = x - radius + 6.0f + 16.0f * (float)k;
                neon_line(r, vec2(sx, y0 + 12.0f), vec2(sx + 8.0f, y0 + 3.0f), 2.0f, c);
            }
        }
    }
}

/* A Kamikaze (M11) that has gone flies in a straight line too: mark where
 * it will hit the ground, as wide as its blast, brightening as it comes. */
static void draw_kamikaze_marks(const World *w, Renderer *r)
{
    const float radius = bulwark_difficulty(w->difficulty)->blast_radius;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &w->formation.enemies[i];
        if (!e->alive || e->type != ENEMY_KAMIKAZE || e->state != ENEMY_DIVING || e->vel.y <= 0.0f) continue;
        float closeness = clampf(1.0f - (WORLD_GROUND_Y - e->pos.y) / 700.0f, 0.0f, 1.0f);
        Color c = mark_color(r);
        c.a = 0.3f + 0.7f * closeness;
        blast_mark(r, aim2_x_at_y(e->pos, e->vel, WORLD_GROUND_Y), radius, c);
    }
}

/* Wave events (M11) on the ground: where each meteor will land (they fly
 * straight), the walls' shade before and during a solar flare (the safe
 * places), and a faint blue veil while an EMP holds. */
static void draw_wave_event_ground(const World *w, Renderer *r)
{
    const WaveEvent *ev = &w->wevent;
    Color mark = mark_color(r);
    for (int i = 0; i < METEOR_MAX; i++) {
        const Meteor *m = &ev->meteors[i];
        if (!m->alive || m->vel.y <= 0.0f) continue;
        float x = aim2_x_at_y(m->pos, m->vel, WORLD_GROUND_Y);
        float closeness = clampf(1.0f - (WORLD_GROUND_Y - m->pos.y) / 800.0f, 0.0f, 1.0f);
        Color c = mark;
        c.a = 0.3f + 0.7f * closeness;
        const float y0 = WORLD_GROUND_Y + 10.0f, half = m->radius + 10.0f;
        neon_line(r, vec2(x - half, y0), vec2(x + half, y0), 3.0f, c);
        neon_line(r, vec2(x, y0), vec2(x, y0 - 12.0f), 3.0f, c);
    }
    bool flare_coming = ev->type == WEVENT_FLARE &&
        (ev->stage == WEV_WARNING || (ev->stage == WEV_ACTIVE && ev->flare_y < w->player.pos.y + 40.0f));
    if (flare_coming) {
        /* Each living segment casts a column of shade down to the ground. */
        const Color shade = { 0.3f, 0.8f, 1.0f, 0.07f };
        for (int b = 0; b < w->barriers.cw.wall_count; b++) {
            for (int s = 0; s < CELLWALL_CELLS; s++) {
                const CellWallCell *seg = &w->barriers.cw.cells[b][s];
                if (seg->hp <= 0) continue;
                float top = seg->pos.y + BARRIER_SEG_H * 0.5f;
                renderer_rect(r, vec2(seg->pos.x, (top + WORLD_GROUND_Y) * 0.5f), BARRIER_SEG_W + BARRIER_GAP,
                              WORLD_GROUND_Y - top, shade);
            }
        }
    }
    if (wave_event_active(ev, WEVENT_EMP)) {
        renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f), (float)GAME_WIDTH + 80.0f,
                      (float)GAME_HEIGHT + 80.0f, (Color){ 0.2f, 0.5f, 1.0f, 0.05f });
    }
}

/* M12: the EMP's look. A shockwave sweeps down the screen in its first
 * 0.7 s, and while it holds, little electric arcs crackle over the frozen
 * enemies (a few at a time, changing every 1/15 s: picked by a hash of the
 * tick, so drawing changes nothing). */
static void draw_emp(const World *w, Renderer *r, const Art *art)
{
    const WaveEvent *ev = &w->wevent;
    if (!wave_event_active(ev, WEVENT_EMP)) return;
    const Color blue = { 0.4f, 0.75f, 1.0f, 1.0f };
    const bool soft = r->style.reduce_flashing;
    const Texture *dot = art_dot(art);
    if (ev->stage_time < 0.7f) {
        float y = ev->stage_time / 0.7f * ((float)GAME_HEIGHT + 200.0f) - 100.0f;
        if (dot != NULL) renderer_sprite(r, dot, vec2((float)GAME_WIDTH * 0.5f, y), (float)GAME_WIDTH * 1.4f, 120.0f, 0.0f, color_with_alpha(blue, soft ? 0.2f : 0.45f));
        neon_line(r, vec2(-40.0f, y), vec2((float)GAME_WIDTH + 40.0f, y), 3.0f, color_with_alpha(blue, soft ? 0.4f : 0.9f));
    }
    Uint32 frame = (Uint32)(w->tick / 4);
    for (int i = 0, drawn = 0; i < FORMATION_MAX && drawn < 6; i++) {
        const Enemy *e = &w->formation.enemies[i];
        if (!e->alive) continue;
        Uint32 h = (Uint32)i * 2654435761u ^ frame * 40503u;
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        if (h % 9 != 0) continue;   /* about one enemy in nine sparks this frame */
        drawn++;
        Vec2 p = formation_enemy_pos(&w->formation, e);
        Vec2 a = vec2(p.x - 24.0f, p.y - 6.0f + (float)(h % 13));
        Vec2 prev = a;
        for (int s = 1; s <= 4; s++) {   /* a jagged little zig-zag across it */
            Vec2 q = vec2(a.x + 12.0f * (float)s, p.y + (float)((int)((h >> (s * 3)) % 17) - 8));
            neon_line(r, prev, q, 1.5f, color_with_alpha(blue, soft ? 0.4f : 0.85f));
            prev = q;
        }
    }
}

/* A committed missile flies straight, so where it will land is known:
 * mark that spot on the ground (projecting its line down to the ground). */
static void draw_missile_marks(const World *w, Renderer *r)
{
    for (int i = 0; i < MISSILE_MAX; i++) {
        const Missile *m = &w->hazards.missiles[i];
        if (!m->alive || !m->committed || m->vel.y <= 0.0f) continue;
        float x = aim2_x_at_y(m->pos, m->vel, WORLD_GROUND_Y);
        const float y0 = WORLD_GROUND_Y + 10.0f, half = 22.0f;
        Color c = mark_color(r);
        c.a = 0.9f;
        neon_line(r, vec2(x - half, y0), vec2(x + half, y0), 3.0f, c);
        if (r->style.colour_aid) {
            /* An X instead of a tick: "it lands HERE", by shape. */
            neon_line(r, vec2(x - 8.0f, y0 - 16.0f), vec2(x + 8.0f, y0 - 2.0f), 3.0f, c);
            neon_line(r, vec2(x + 8.0f, y0 - 16.0f), vec2(x - 8.0f, y0 - 2.0f), 3.0f, c);
        } else {
            neon_line(r, vec2(x, y0), vec2(x, y0 - 14.0f), 3.0f, c);
        }
    }
}

/* Enemy shots (game review G-03): a wide coloured body with a white-hot
 * core, so they stand out from any background (a plain orange tick
 * vanished on orange planets); with the colour aid, arrows pointing the
 * way they fly, so they differ from the player's streaks by shape. */
static void draw_enemy_shots(const World *w, Renderer *r, float alpha)
{
    if (r->style.colour_aid) {
        const Shot2DLook arrow = { .scale = WORLD_SCALE, .color = color_scale(NEON_AID_DANGER, 2.2f) };
        shots2d_draw(&w->enemy_bullets, r, alpha, &arrow, SHOT2D_ARROW);
    } else {
        const Shot2DLook hot = { .scale = WORLD_SCALE, .width = 6.0f, .length = 32.0f, .core_width = 2.0f, .core_length = 22.0f,
                                 .color = ENEMY_SHOT, .core = ENEMY_SHOT_CORE };
        shots2d_draw(&w->enemy_bullets, r, alpha, &hot, SHOT2D_HOT);
    }
}

void world_draw(const World *w, Renderer *r, const Art *art, Uint64 ui_tick, float alpha)
{
    (void)ui_tick;   /* the menus' clock: this game draws from its own (w->space, w->tick) */
    bulwark_note_drawn(true);   /* the game is on screen: its backgrounds and planets are wanted (game/hooks.c) */
    /* During hit-stop nothing moves, so draw exactly at the current
     * positions (interpolating would make frozen objects wobble). */
    if (w->hitstop_ticks > 0) {
        alpha = 1.0f;
    }

    draw_space(r, art, w, &w->space, alpha);   /* far away: never shaken */

    /* Everything in the game world shakes... */
    renderer_set_offset(r, world_shake_offset(w, alpha));

    /* Neon "ground" line under the player. */
    const Color ground = { 1.0f, 0.2f, 0.8f, 1.0f };
    neon_line(r, vec2(0.0f, WORLD_GROUND_Y), vec2((float)GAME_WIDTH, WORLD_GROUND_Y), 3.0f, ground);

    barriers_draw(&w->barriers, r, w->tick, alpha);
    draw_danger_marks(w, r);
    draw_missile_marks(w, r);
    draw_kamikaze_marks(w, r);
    draw_wave_event_ground(w, r);
    carrier_draw(&w->carrier, r, art, alpha);
    formation_draw(&w->formation, r, art, alpha);
    /* Each boss type's hull image, in BossType order. */
    static const ArtId BOSS_ART[BOSS_TYPE_COUNT] = {
        [BOSS_WARDEN] = ART_BOSS, [BOSS_HIVE] = ART_BOSS_HIVE, [BOSS_PRISM] = ART_BOSS_PRISM,
        [BOSS_HELIX] = ART_BOSS_HELIX, [BOSS_STINGER] = ART_BOSS_STINGER, [BOSS_BASTION] = ART_BOSS_BASTION,
    };
    /* The Warden's laser ends on an Aegis wall (laser_floor), the Prism's beam at beam_reach. */
    boss_draw(&w->boss, r, art_get(art, BOSS_ART[w->boss.type]), alpha,
              w->boss.type == BOSS_WARDEN ? w->laser_floor : WORLD_GROUND_Y, w->beam_reach);
    /* M12: the boss's damage glows where it burns (the smoke is particles). */
    const Texture *dot = art_dot(art);
    Vec2 spots[4];
    int  spot_count = boss_damage_spots(&w->boss, spots);
    for (int k = 0; dot != NULL && k < spot_count; k++) {
        float flick = 0.7f + 0.3f * SDL_sinf(w->boss.time * (19.0f + (float)k * 7.0f));
        renderer_sprite(r, dot, spots[k], 70.0f * WORLD_SCALE, 70.0f * WORLD_SCALE, 0.0f, (Color){ 2.0f * flick, 0.8f * flick, 0.2f, 0.75f });
        renderer_sprite(r, dot, spots[k], 22.0f * WORLD_SCALE, 22.0f * WORLD_SCALE, 0.0f, (Color){ 2.6f, 2.0f, 1.2f, 0.9f * flick });
    }
    hazards_draw(&w->hazards, r, alpha, w->tick);
    wave_event_draw(&w->wevent, r, art, alpha, r->style.reduce_flashing);
    draw_emp(w, r, art);
    pickups_draw(&w->pickups, r, art, alpha);

    bullet_pool_draw(&w->player_bullets, r, alpha, PLAYER_SHOT);
    draw_enemy_shots(w, r, alpha);

    /* The ship is hidden while dead; its explosion is made of particles. */
    if (w->phase == PHASE_WAVE_INTRO || w->phase == PHASE_PLAYING || w->phase == PHASE_UPGRADE ||
        w->phase == PHASE_BONUS || w->phase == PHASE_BONUS_RESULT) {
        player_draw(&w->player, r, art, alpha);
    }

    /* Particles on top of everything except the HUD. */
    particles_draw(&w->particles, r, alpha, art_dot(art));

    /* Slow-mo (M9): a faint violet veil over the play area, fading out
     * over its last second, so it's obvious time is slowed. */
    if (w->slowmo_time > 0.0f) {
        float a = 0.06f * clampf(w->slowmo_time, 0.0f, 1.0f);
        renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f),
                      (float)GAME_WIDTH + 80.0f, (float)GAME_HEIGHT + 80.0f, (Color){ 0.45f, 0.2f, 0.9f, a });
    }

    /* ...but the HUD stays still, so the score is always readable. */
    renderer_set_offset(r, vec2(0.0f, 0.0f));
    hud_draw(w, r, art);
}
