/* =============================================================================
 * game/world.c: updates and draws everything in the play session
 * ============================================================================= */

#include "game/world.h"

#include <string.h>
#include "core/config.h"

void world_init(World *w)
{
    memset(w, 0, sizeof *w);
    player_init(&w->player);          /* '&w->player': address of the player INSIDE the world */
    bullet_pool_clear(&w->player_bullets);
}

void world_update(World *w, const Input *input, float dt)
{
    player_update(&w->player, input, &w->player_bullets, dt);
    bullet_pool_update(&w->player_bullets, dt);
    w->tick++;
}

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

void world_draw(const World *w, Renderer *r, float alpha)
{
    /* Background of the play area (the letterbox bars outside it stay black). */
    const Color space = { 0.02f, 0.01f, 0.06f, 1.0f };
    renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f),
                  (float)GAME_WIDTH, (float)GAME_HEIGHT, space);

    draw_starfield(r, w->tick);

    /* Neon "ground" line under the player. */
    const Color ground_glow = { 1.0f, 0.2f, 0.8f, 0.2f };
    const Color ground      = { 1.0f, 0.2f, 0.8f, 1.0f };
    renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT - 50.0f), (float)GAME_WIDTH, 10.0f, ground_glow);
    renderer_rect(r, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT - 50.0f), (float)GAME_WIDTH, 3.0f, ground);

    bullet_pool_draw(&w->player_bullets, r, alpha);
    player_draw(&w->player, r, alpha);
}
