/* =============================================================================
 * game/backdrop.c: the menus' backdrop (see backdrop.h)
 * ============================================================================= */

#include "game/backdrop.h"

#include "core/config.h"   /* GAME_TICK_DT */
#include "game/world.h"    /* world_draw_backdrop, bulwark_note_drawn */

/* The last tick a backdrop was drawn for. Drawing-side state only: the
 * rules never read it. 'static' at file level: one copy, private to this file. */
static Uint64 s_last_tick;

void backdrop_draw(Renderer *r, const Art *art, Uint64 tick, float alpha, float strength, const Color *lights)
{
    (void)strength;
    (void)lights;
    s_last_tick = tick;
    bulwark_note_drawn(false);   /* a menu is on screen: its planets are wanted (game/hooks.c) */
    world_draw_backdrop(r, art, tick, alpha);
}

void backdrop_draw_title(Renderer *r, const Art *art, Uint64 tick, float alpha)
{
    (void)r; (void)art; (void)tick; (void)alpha;
}

float bulwark_menu_seconds(void)
{
    return (float)s_last_tick * GAME_TICK_DT;
}
