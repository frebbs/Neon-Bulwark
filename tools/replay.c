/* =============================================================================
 * tools/replay.c: a fingerprint of the game's rules, for safe refactoring (M14)
 *
 * Plays a fixed set of bot games (Classic, Endless and Daily, every
 * difficulty, infinite lives, skipping waves now and then to reach late
 * waves and bosses) and prints one line per game: the wave reached, the
 * score, and a HASH of everything that happened (every event, the score,
 * lives, positions of the ship, enemies and shots, walls, the boss) on
 * every tick.
 *
 * Use it around a change that must NOT change the game (moving code into
 * another file, splitting a function):
 *     cmake --build build --target neon_replay
 *     ./build/neon_replay > before.txt      (before the change)
 *     ./build/neon_replay > after.txt       (after it)
 *     diff before.txt after.txt             (must print nothing)
 * Any difference means the change altered the rules somewhere. It is not
 * a test (a real rule change is allowed to change the numbers), just a
 * very sharp tool. Run it from the build folder's parent (it reads
 * data/waves/classic.txt next to the executable, like the game).
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/paths.h"
#include "game/world.h"
#include "game/wave.h"
#include "game/demo_bot.h"
#include "game/barrier.h"

/* FNV-1a: a simple 64-bit hash. Every byte changes it, in order. */
static Uint64 g_hash;

static void mix(const void *data, size_t size)
{
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++) {
        g_hash ^= bytes[i];
        g_hash *= 1099511628211ull;
    }
}
static void mix_int(int v)     { mix(&v, sizeof v); }
static void mix_float(float v) { mix(&v, sizeof v); }

static WaveSet g_classic;

static void mix_world(const World *w)
{
    for (int i = 0; i < w->events.count; i++) {
        mix_int((int)w->events.items[i].type);
        mix_int(w->events.items[i].value);
        mix_float(w->events.items[i].x);
    }
    mix_int(w->score); mix_int(w->wave); mix_int(w->lives); mix_int((int)w->phase);
    mix_float(w->player.pos.x); mix_float(w->player.pos.y);
    mix_int(w->formation.alive_count); mix_int(barriers_alive_count(&w->barriers)); mix_float(w->barriers.shift);
    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        const Enemy *e = &w->formation.enemies[i];
        if (!e->alive) continue;
        Vec2 p = formation_enemy_pos(&w->formation, e);
        mix_int(i); mix_float(p.x); mix_float(p.y); mix_int(e->hp); mix_int((int)e->state);
    }
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *e = &w->enemy_bullets.items[i], *p = &w->player_bullets.items[i];
        if (e->alive) { mix_float(e->pos.x); mix_float(e->pos.y); }
        if (p->alive) { mix_float(p->pos.x); mix_float(p->pos.y); }
    }
    mix_int(w->boss.hp); mix_float(w->boss.pos.x); mix_int((int)w->boss.state);
}

/* One game: 'minutes' of play, skipping a wave every 'skip_every' seconds. */
static void run(const char *name, GameMode mode, Difficulty d, Uint64 seed, int minutes, int skip_every)
{
    static World w;   /* big: static, not on the stack */
    GameSetup setup = { .mode = mode, .difficulty = d, .seed = seed, .classic = &g_classic, .infinite_lives = true };
    world_start(&w, &setup);
    DemoBot bot;
    demo_bot_init(&bot, seed * 7 + 3);
    Input in;
    memset(&in, 0, sizeof in);
    g_hash = 1469598103934665603ull;
    const int ticks = GAME_TICK_RATE * 60 * minutes, skip = GAME_TICK_RATE * skip_every;
    for (int t = 0; t < ticks; t++) {
        demo_bot_update(&bot, &w, &in);
        world_update(&w, &in, GAME_TICK_DT);
        if (t % skip == skip - 1) world_cheat_skip_wave(&w);
        mix_world(&w);
    }
    printf("%-24s wave %3d score %8d hash %016llx\n", name, w.wave, w.score, (unsigned long long)g_hash);
}

int main(void)
{
    char path[1024];
    if (!asset_path(path, sizeof path, "data/waves/classic.txt") || !wave_set_load(&g_classic, path)) {
        printf("can't load the Classic waves\n");
        return 1;
    }
    run("classic normal 2027", MODE_CLASSIC, DIFFICULTY_NORMAL, 2027, 4, 45);
    run("classic hard 41", MODE_CLASSIC, DIFFICULTY_HARD, 41, 4, 30);
    run("classic easy 777", MODE_CLASSIC, DIFFICULTY_EASY, 777, 3, 25);
    run("endless normal 1984", MODE_ENDLESS, DIFFICULTY_NORMAL, 1984, 6, 20);
    run("endless insane 31337", MODE_ENDLESS, DIFFICULTY_INSANE, 31337, 6, 12);
    run("endless hard 5", MODE_ENDLESS, DIFFICULTY_HARD, 5, 8, 9);
    run("daily normal", MODE_DAILY, DIFFICULTY_NORMAL, 20261127, 4, 20);
    return 0;
}
