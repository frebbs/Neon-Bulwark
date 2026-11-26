/* =============================================================================
 * game/space.h: the living space behind the game (M12 stage 2)
 *
 * Everything behind the action, back to front:
 *   - the wave's nebula (drawn by world_draw.c, drifting slowly),
 *   - three layers of stars streaming down at different speeds (the fleet
 *     is flying forward), twinkling, shifting a little as the ship moves,
 *   - now and then a shooting star, or a comet crossing slowly,
 *   - a planet or moon drifting past far away: a different one for every
 *     two waves (a "sector"), all seven before any comes round again,
 *   - fine dust rushing past in front.
 * Between waves everything WARPS: the stars stretch into streaks for a
 * moment, as if the fleet jumps to the next sector. Bonus stages fly at a
 * steady warp; boss fights slow down and turn ominous.
 *
 * SpaceView is the only state: how far we've travelled ('travel', in units
 * of the near star layer) and how fast we're going. It's VISUAL ONLY: the
 * rules never read it, and it has no random numbers of its own: every
 * star, shooting star, comet and planet comes from a hash of its index or
 * its time slot, so nothing is stored and the same moment always looks
 * the same.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "render/renderer.h"
#include "game/art.h"

typedef enum SpaceMood {
    SPACE_CALM,     /* the menus */
    SPACE_PLAY,     /* a normal wave */
    SPACE_BOSS,     /* a boss fight: slower, a red cast */
    SPACE_BONUS,    /* a bonus stage: a steady warp */
} SpaceMood;

typedef struct SpaceView {
    float travel, prev_travel;   /* distance flown (near-layer units); drawing interpolates */
    float speed;                 /* x SPACE_BASE_SPEED right now (1 = cruising) */
    float sway, prev_sway;       /* the ship's offset from the centre, smoothed (parallax) */
    float time;                  /* seconds of game time (twinkles, shooting stars, comets) */
    SpaceMood mood;
    /* Planets: each sector (two waves) has its own. 'sector_start' is the
     * planet-layer distance at which the sector began, so its planet is
     * placed from there; the previous one is kept while it drifts off.
     * -1 = none. */
    int   sector, prev_sector;
    float sector_start, prev_sector_start;
} SpaceView;

#define SPACE_BASE_SPEED 42.0f   /* near-layer stars, units per second, cruising */

/* A fresh view (nothing travelled). */
void space_init(SpaceView *s);

/* One tick: eases the speed towards 'target' (x SPACE_BASE_SPEED: 1 cruise,
 * ~25 at the top of a warp jump), moves on, follows the ship's x. */
void space_update(SpaceView *s, float dt, float target, float ship_x, SpaceMood mood);

/* How fast we should be going between waves: a warp pulse over the wave
 * intro ('t' seconds into it): up to full warp and back to cruising. */
float space_warp_curve(float t);

/* Draws the stars, shooting stars, comets, the planet and the dust (not the
 * nebula). 'alpha' interpolates between ticks; 'art' may be NULL (then the
 * stars are squares and there are no planets). */
void space_draw(const SpaceView *s, Renderer *r, const Art *art, float alpha);

/* Moves to planet sector 'sector' (the world calls it with (wave - 1) / 2
 * every tick; nothing happens unless it changed). The new sector's planet
 * enters from the top; the old one keeps drifting off. */
void space_set_sector(SpaceView *s, int sector);

/* The planets the view needs now or soon (for the streamer): the one
 * leaving, the current one and the next. At most 3; returns how many were
 * written to 'out'. */
int space_planets_wanted(const SpaceView *s, ArtId out[3]);

/* A calm view for the menus at 'seconds' since start (no World needed). */
SpaceView space_menu_view(float seconds);
