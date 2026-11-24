/* =============================================================================
 * game/world.c: game rules: phases, collisions, scoring, waves
 * ============================================================================= */

#include "game/world.h"

#include <string.h>
#include "core/config.h"
#include "game/hud.h"
#include "render/neon.h"

#define WAVE_INTRO_TIME     1.8f
#define PLAYER_DEAD_TIME    1.6f
#define RESPAWN_INVULN_TIME 2.0f
#define GAME_OVER_INPUT_DELAY 1.2f   /* ignore FIRE briefly so a held button doesn't skip the screen */
#define WAVE_CLEAR_BONUS    100      /* x wave number */

#define GROUND_Y ((float)GAME_HEIGHT - 50.0f)

/* ---------------------------------------------------------------------------
 * Phase and game flow helpers
 * --------------------------------------------------------------------------- */

static void set_phase(World *w, WorldPhase phase)
{
    w->phase      = phase;
    w->phase_time = 0.0f;
}

static void start_wave(World *w)
{
    w->wave++;
    bullet_pool_clear(&w->player_bullets);
    bullet_pool_clear(&w->enemy_bullets);
    formation_spawn(&w->formation, w->wave);
    w->enemy_fire_timer = 1.0f;
    set_phase(w, PHASE_WAVE_INTRO);
}

static void start_new_game(World *w)
{
    w->score = 0;
    w->lives = PLAYER_START_LIVES;
    w->wave  = 0;            /* start_wave() bumps this to 1 */
    player_init(&w->player);
    start_wave(w);
}

static void add_score(World *w, int points)
{
    w->score += points;
    if (w->score > w->hi_score) {
        w->hi_score = w->score;
    }
}

void world_init(World *w, Uint64 seed)
{
    memset(w, 0, sizeof *w);
    rng_seed(&w->rng, seed, 1);
    start_new_game(w);
}

/* ---------------------------------------------------------------------------
 * Enemy fire
 * --------------------------------------------------------------------------- */

static void update_enemy_fire(World *w, float dt)
{
    w->enemy_fire_timer -= dt;
    if (w->enemy_fire_timer > 0.0f) {
        return;
    }

    /* Later waves fire more often and allow more bullets on screen. */
    float wave_factor = 1.0f + 0.15f * (float)(w->wave - 1);
    w->enemy_fire_timer = rng_float_range(&w->rng, 0.35f, 1.3f) / wave_factor;

    int max_bullets = SDL_min(2 + w->wave, 8);
    if (bullet_pool_count(&w->enemy_bullets) >= max_bullets) {
        return;
    }

    const Enemy *shooter = formation_pick_shooter(&w->formation, &w->rng);
    if (shooter == NULL) {
        return;
    }
    Vec2  from  = formation_enemy_pos(&w->formation, shooter);
    float speed = SDL_min(520.0f + 25.0f * (float)(w->wave - 1), 800.0f);
    bullet_spawn(&w->enemy_bullets, vec2(from.x, from.y + 24.0f), vec2(0.0f, speed));
}

/* ---------------------------------------------------------------------------
 * Collisions
 * --------------------------------------------------------------------------- */

static void collide_player_bullets(World *w)
{
    const Vec2 bullet_size = vec2(BULLET_HIT_W, BULLET_HIT_H);
    const Vec2 enemy_size  = vec2(ENEMY_HIT_W, ENEMY_HIT_H);

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->player_bullets.items[i];
        if (!b->alive) continue;

        /* Player bullets can shoot down enemy bullets. */
        for (int j = 0; j < BULLET_POOL_SIZE; j++) {
            Bullet *eb = &w->enemy_bullets.items[j];
            if (eb->alive && aabb_overlap(b->pos, bullet_size, eb->pos, bullet_size)) {
                b->alive  = false;
                eb->alive = false;
                add_score(w, 5);
                break;
            }
        }
        if (!b->alive) continue;

        for (int k = 0; k < FORMATION_MAX; k++) {
            Enemy *e = &w->formation.enemies[k];
            if (!e->alive) continue;
            Vec2 enemy_pos = formation_enemy_pos(&w->formation, e);
            if (aabb_overlap(b->pos, bullet_size, enemy_pos, enemy_size)) {
                b->alive = false;           /* one bullet, one kill */
                formation_kill(&w->formation, e);
                add_score(w, enemy_score(e->type));
                break;
            }
        }
    }
}

/* Returns true if the player was hit this tick. */
static bool collide_enemy_bullets(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    const Vec2 bullet_size = vec2(BULLET_HIT_W, BULLET_HIT_H);
    const Vec2 player_size = vec2(PLAYER_HIT_W, PLAYER_HIT_H);

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->enemy_bullets.items[i];
        if (!b->alive) continue;
        if (b->pos.y > GROUND_Y) {          /* bullets fizzle at the ground line */
            b->alive = false;
            continue;
        }
        if (aabb_overlap(b->pos, bullet_size, w->player.pos, player_size)) {
            b->alive = false;
            return true;
        }
    }
    return false;
}

static void kill_player(World *w)
{
    w->lives--;
    w->death_pos = w->player.pos;
    bullet_pool_clear(&w->enemy_bullets);   /* give the player a clean slate */
    set_phase(w, PHASE_PLAYER_DEAD);
}

/* ---------------------------------------------------------------------------
 * Update
 * --------------------------------------------------------------------------- */

void world_update(World *w, const Input *input, float dt)
{
    w->tick++;
    w->phase_time += dt;

    switch (w->phase) {
    case PHASE_WAVE_INTRO:
        player_update(&w->player, input, NULL, dt);   /* NULL: can move, can't fire */
        formation_update(&w->formation, dt, false);
        if (w->phase_time >= WAVE_INTRO_TIME) {
            set_phase(w, PHASE_PLAYING);
        }
        break;

    case PHASE_PLAYING:
        player_update(&w->player, input, &w->player_bullets, dt);
        formation_update(&w->formation, dt, true);
        update_enemy_fire(w, dt);
        bullet_pool_update(&w->player_bullets, dt);
        bullet_pool_update(&w->enemy_bullets, dt);

        collide_player_bullets(w);

        if (w->formation.alive_count == 0) {
            add_score(w, WAVE_CLEAR_BONUS * w->wave);
            start_wave(w);
        } else if (formation_lowest_y(&w->formation) >= w->player.pos.y - PLAYER_HIT_H * 0.5f) {
            /* The invaders reached the player's row: instant game over. */
            w->lives     = 0;
            w->death_pos = w->player.pos;
            set_phase(w, PHASE_GAME_OVER);
        } else if (collide_enemy_bullets(w)) {
            kill_player(w);
        }
        break;

    case PHASE_PLAYER_DEAD:
        formation_update(&w->formation, dt, false);
        bullet_pool_update(&w->player_bullets, dt);
        collide_player_bullets(w);   /* shots already in flight still count */
        if (w->phase_time >= PLAYER_DEAD_TIME) {
            if (w->lives > 0) {
                float x = w->player.pos.x;
                player_init(&w->player);
                w->player.pos.x = x;                 /* respawn where you died */
                w->player.prev_pos = w->player.pos;
                w->player.invuln_timer = RESPAWN_INVULN_TIME;
                set_phase(w, PHASE_PLAYING);
            } else {
                set_phase(w, PHASE_GAME_OVER);
            }
        }
        break;

    case PHASE_GAME_OVER:
        formation_update(&w->formation, dt, false);
        if (w->phase_time >= GAME_OVER_INPUT_DELAY && input_pressed(input, ACTION_FIRE)) {
            start_new_game(w);
        }
        break;
    }
}

/* ---------------------------------------------------------------------------
 * Drawing
 * --------------------------------------------------------------------------- */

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

/* Lines bursting outwards from where the player was destroyed. */
static void draw_player_explosion(Renderer *r, Vec2 p, float t)
{
    enum { RAYS = 14 };
    const Color c = { 0.1f, 0.95f, 1.0f, 1.0f };
    float fade = clampf(1.0f - t / PLAYER_DEAD_TIME, 0.0f, 1.0f);
    for (int i = 0; i < RAYS; i++) {
        float angle = (float)i * (SDL_PI_F * 2.0f / (float)RAYS) + 0.3f;
        Vec2  dir   = vec2(SDL_cosf(angle), SDL_sinf(angle));
        float inner = 20.0f + 260.0f * t;
        float outer = inner + 30.0f;
        neon_line(r, vec2_add(p, vec2_scale(dir, inner)), vec2_add(p, vec2_scale(dir, outer)),
                  3.0f, color_with_alpha(c, fade));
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
    const Color ground = { 1.0f, 0.2f, 0.8f, 1.0f };
    neon_line(r, vec2(0.0f, GROUND_Y), vec2((float)GAME_WIDTH, GROUND_Y), 3.0f, ground);

    formation_draw(&w->formation, r, alpha);

    const Color player_shot_core = { 0.85f, 1.0f, 1.0f, 1.0f };
    const Color player_shot_glow = { 0.2f, 1.0f, 0.9f, 0.25f };
    const Color enemy_shot_core  = { 1.0f, 0.85f, 0.5f, 1.0f };
    const Color enemy_shot_glow  = { 1.0f, 0.35f, 0.1f, 0.3f };
    bullet_pool_draw(&w->player_bullets, r, alpha, player_shot_core, player_shot_glow);
    bullet_pool_draw(&w->enemy_bullets, r, alpha, enemy_shot_core, enemy_shot_glow);

    bool player_visible = w->phase == PHASE_WAVE_INTRO || w->phase == PHASE_PLAYING;
    if (player_visible) {
        player_draw(&w->player, r, alpha);
    } else if (w->phase == PHASE_PLAYER_DEAD ||
               (w->phase == PHASE_GAME_OVER && w->phase_time < PLAYER_DEAD_TIME)) {
        draw_player_explosion(r, w->death_pos, w->phase_time);
    }

    hud_draw(w, r);
}
