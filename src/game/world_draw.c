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

#define SHAKE_MAX_OFFSET    18.0f    /* logical units, at full trauma */
#define NEBULA_BRIGHTNESS   0.65f    /* the nebula image is multiplied by this */

/* Shots are HDR (above 1.0): the brightest things on screen. */
static const Color PLAYER_SHOT  = { 1.2f, 2.4f, 2.2f, 1.0f };
static const Color ENEMY_SHOT   = { 2.4f, 1.2f, 0.4f, 1.0f };
static const Color DANGER_MARK  = { 1.0f, 0.55f, 0.15f, 1.0f };

/* A tiny integer hash: turns 0, 1, 2... into well-scrambled numbers. We use it
 * to place background stars "randomly" but identically every frame, with
 * nothing stored. Unsigned maths wraps around on overflow, which is well
 * defined in C (signed overflow is not). */
static Uint32 hash_u32(Uint32 x)
{
    x ^= x >> 16;  x *= 0x7feb352dU;
    x ^= x >> 15;  x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static void draw_starfield(Renderer *r, Uint64 tick)
{
    enum { STAR_COUNT = 160 };
    for (Uint32 i = 0; i < STAR_COUNT; i++) {
        Uint32 h = hash_u32(i + 1);
        float x = (float)(h % GAME_WIDTH);
        float y = (float)((h / GAME_WIDTH) % GAME_HEIGHT);
        float size = 1.5f + (float)(h % 3);
        /* Slow twinkle: each star has its own phase. */
        float twinkle = 0.55f + 0.45f * SDL_sinf((float)tick * 0.03f + (float)(h % 628) * 0.01f);
        Color c = { 0.7f, 0.75f, 1.0f, 0.35f + 0.5f * twinkle };
        renderer_rect(r, vec2(x, y), size, size, c);
    }
}

/* The screen-shake offset for this frame. Two sine waves per axis at
 * unrelated frequencies give a jittery, non-repeating wobble; using the
 * tick counter (not a random number) keeps it smooth between frames and
 * means drawing never changes any game state. */
static Vec2 shake_offset(const World *w, float alpha)
{
    float amount = w->trauma * w->trauma * SHAKE_MAX_OFFSET * w->shake_strength;
    if (amount <= 0.0f) {
        return vec2(0.0f, 0.0f);
    }
    float t = ((float)w->tick + alpha) * GAME_TICK_DT;
    float x = SDL_sinf(t * 47.0f) + 0.5f * SDL_sinf(t * 93.0f + 1.3f);
    float y = SDL_sinf(t * 53.0f + 2.1f) + 0.5f * SDL_sinf(t * 101.0f + 0.7f);
    return vec2(x * amount / 1.5f, y * amount / 1.5f);
}

#define BG_FADE_TIME 1.5f   /* seconds a new wave's background takes to fade in (the intro is 1.8 s) */

/* One full-screen background image at 'alpha' (1 = opaque). The textures are
 * premultiplied and the shader multiplies the tint by its alpha, so drawing
 * the new image at alpha t over the old one gives old x (1-t) + new x t:
 * a true crossfade. */
static void draw_background(Renderer *r, const Art *art, ArtId id, float alpha)
{
    const Texture *tex = art_get(art, id);
    if (tex == NULL || alpha <= 0.0f) return;
    const Color dim = { NEBULA_BRIGHTNESS, NEBULA_BRIGHTNESS, NEBULA_BRIGHTNESS, alpha };
    renderer_sprite(r, tex, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f),
                    (float)GAME_WIDTH, (float)GAME_HEIGHT, 0.0f, dim);
}

/* Space colour and nebula: the far background, never shaken. 'w' may be
 * NULL (the menus): then it's the first background. In a game it's this
 * wave's background (M10), crossfading from the last wave's during the
 * wave intro. */
static void draw_space(Renderer *r, const Art *art, const World *w)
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
        fade = clampf(w->phase_time / BG_FADE_TIME, 0.0f, 1.0f);
        fade = fade * fade * (3.0f - 2.0f * fade);   /* "smoothstep": eases in and out */
    }
    if (fade < 1.0f) {
        draw_background(r, art, art_background(wave - 1), 1.0f);
    }
    draw_background(r, art, now, fade);
}

void world_draw_backdrop(Renderer *r, const Art *art, Uint64 tick)
{
    draw_space(r, art, NULL);
    draw_starfield(r, tick);
}

/* A warning on the ground under every falling bomb and Splitling, as wide
 * as the blast it will make, brightening as it gets closer. What you see
 * is exactly the danger zone, which keeps the blasts fair. */
static void draw_danger_marks(const World *w, Renderer *r)
{
    const float warn_height = 450.0f;   /* start warning this far above the ground */
    const float radius = difficulty_profile(w->difficulty)->blast_radius;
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
        Color c = r->style.colour_aid ? NEON_AID_DANGER : DANGER_MARK;
        c.a = 0.25f + 0.75f * clampf(closeness, 0.0f, 1.0f);
        /* A bar just below the ground line, with an upward tick at each end
         * marking the edge of the blast. */
        const float y0 = WORLD_GROUND_Y + 10.0f;
        neon_line(r, vec2(x - radius, y0), vec2(x + radius, y0), 3.0f, c);
        neon_line(r, vec2(x - radius, y0), vec2(x - radius, y0 - 14.0f), 3.0f, c);
        neon_line(r, vec2(x + radius, y0), vec2(x + radius, y0 - 14.0f), 3.0f, c);
        if (r->style.colour_aid) {
            /* Hazard stripes under the bar: "danger zone" by pattern too. */
            for (float sx = x - radius + 6.0f; sx < x + radius - 6.0f; sx += 16.0f) {
                neon_line(r, vec2(sx, y0 + 12.0f), vec2(sx + 8.0f, y0 + 3.0f), 2.0f, c);
            }
        }
    }
}

/* A Kamikaze (M11) that has gone flies in a straight line too: mark where
 * it will hit the ground, as wide as its blast, brightening as it comes. */
static void draw_kamikaze_marks(const World *w, Renderer *r)
{
    const float radius = difficulty_profile(w->difficulty)->blast_radius;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &w->formation.enemies[i];
        if (!e->alive || e->type != ENEMY_KAMIKAZE || e->state != ENEMY_DIVING || e->vel.y <= 0.0f) continue;
        float x = e->pos.x + e->vel.x * (WORLD_GROUND_Y - e->pos.y) / e->vel.y;   /* its line, carried down to the ground */
        float closeness = clampf(1.0f - (WORLD_GROUND_Y - e->pos.y) / 700.0f, 0.0f, 1.0f);
        Color c = r->style.colour_aid ? NEON_AID_DANGER : DANGER_MARK;
        c.a = 0.3f + 0.7f * closeness;
        const float y0 = WORLD_GROUND_Y + 10.0f;
        neon_line(r, vec2(x - radius, y0), vec2(x + radius, y0), 3.0f, c);
        neon_line(r, vec2(x - radius, y0), vec2(x - radius, y0 - 14.0f), 3.0f, c);
        neon_line(r, vec2(x + radius, y0), vec2(x + radius, y0 - 14.0f), 3.0f, c);
    }
}

/* Wave events (M11) on the ground: where each meteor will land (they fly
 * straight), the walls' shade before and during a solar flare (the safe
 * places), and a faint blue veil while an EMP holds. */
static void draw_wave_event_ground(const World *w, Renderer *r)
{
    const WaveEvent *ev = &w->wevent;
    Color mark = r->style.colour_aid ? NEON_AID_DANGER : DANGER_MARK;
    for (int i = 0; i < METEOR_MAX; i++) {
        const Meteor *m = &ev->meteors[i];
        if (!m->alive || m->vel.y <= 0.0f) continue;
        float x = m->pos.x + m->vel.x * (WORLD_GROUND_Y - m->pos.y) / m->vel.y;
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
        for (int b = 0; b < BARRIER_COUNT; b++) {
            for (int s = 0; s < BARRIER_SEGMENTS; s++) {
                const BarrierSegment *seg = &w->barriers.segments[b][s];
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

/* A committed missile flies straight, so where it will land is known:
 * mark that spot on the ground (projecting its line down to the ground). */
static void draw_missile_marks(const World *w, Renderer *r)
{
    for (int i = 0; i < MISSILE_MAX; i++) {
        const Missile *m = &w->hazards.missiles[i];
        if (!m->alive || !m->committed || m->vel.y <= 0.0f) continue;
        float x = m->pos.x + m->vel.x * (WORLD_GROUND_Y - m->pos.y) / m->vel.y;
        const float y0 = WORLD_GROUND_Y + 10.0f, half = 22.0f;
        Color c = r->style.colour_aid ? NEON_AID_DANGER : DANGER_MARK;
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

void world_draw(const World *w, Renderer *r, const Art *art, float alpha)
{
    /* During hit-stop nothing moves, so draw exactly at the current
     * positions (interpolating would make frozen objects wobble). */
    if (w->hitstop_ticks > 0) {
        alpha = 1.0f;
    }

    draw_space(r, art, w);

    /* Everything in the game world shakes... */
    renderer_set_offset(r, shake_offset(w, alpha));

    draw_starfield(r, w->tick);

    /* Neon "ground" line under the player. */
    const Color ground = { 1.0f, 0.2f, 0.8f, 1.0f };
    neon_line(r, vec2(0.0f, WORLD_GROUND_Y), vec2((float)GAME_WIDTH, WORLD_GROUND_Y), 3.0f, ground);

    barriers_draw(&w->barriers, r, w->tick);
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
    boss_draw(&w->boss, r, art_get(art, BOSS_ART[w->boss.type]), alpha, WORLD_GROUND_Y, w->beam_reach);
    hazards_draw(&w->hazards, r, alpha, w->tick);
    wave_event_draw(&w->wevent, r, alpha, r->style.reduce_flashing);
    pickups_draw(&w->pickups, r, art, alpha);

    bullet_pool_draw(&w->player_bullets, r, alpha, PLAYER_SHOT);
    if (r->style.colour_aid) {
        bullet_pool_draw_arrows(&w->enemy_bullets, r, alpha, color_scale(NEON_AID_DANGER, 2.2f));
    } else {
        bullet_pool_draw(&w->enemy_bullets, r, alpha, ENEMY_SHOT);
    }

    /* The ship is hidden while dead; its explosion is made of particles. */
    if (w->phase == PHASE_WAVE_INTRO || w->phase == PHASE_PLAYING || w->phase == PHASE_UPGRADE ||
        w->phase == PHASE_BONUS || w->phase == PHASE_BONUS_RESULT) {
        player_draw(&w->player, r, art, alpha);
    }

    /* Particles on top of everything except the HUD. */
    particles_draw(&w->particles, r, alpha);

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
