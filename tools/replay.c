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
 * very sharp tool. It reads data/waves/classic.txt next to the executable,
 * like the game. On the engine the target is neon_bulwark_replay:
 *     cmake --build build --target neon_bulwark_replay
 *     ./build/kit/bulwark/neon_bulwark_replay
 *
 * THE NUMBERS ARE THE SAME AS BEFORE THE GAME MOVED TO THE ENGINE. One thing
 * had to be kept by hand for that: the hash mixes each event's TYPE as a
 * number, and the engine numbers its own ten events first and the game's
 * after them, so the numbers changed though no rule did. SHIPPED_EVENT_NUMBER
 * below gives every event the number it had in the game's own list, and
 * that is what is hashed. (Checked the other way too: with both programs
 * hashing each event's NAME instead, old and new agree as well.)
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

/* Each event's number in the game's own list of 64, as shipped (before the
 * engine's ten were split off): see the note at the top. '[EVT_X] = n'
 * puts n in X's slot, whatever X's number is today. */
static const int SHIPPED_EVENT_NUMBER[EVT_COUNT] = {
    [EVT_GAME_STARTED] = 0, [EVT_WAVE_STARTED] = 1, [EVT_WAVE_CLEARED] = 2,
    [EVT_SHOT_FIRED] = 3, [EVT_SHOT_MISSED] = 4, [EVT_ENEMY_FIRED] = 5,
    [EVT_ENEMY_KILLED] = 6, [EVT_ENEMY_DAMAGED] = 7, [EVT_ENEMY_DIVE] = 8,
    [EVT_ENEMY_SPAWNED] = 9, [EVT_ENEMY_ESCAPED] = 10, [EVT_ENEMY_CRASHED] = 11,
    [EVT_SHOT_CLASH] = 12, [EVT_BOMB_SHOT] = 13, [EVT_BULLET_FIZZLE] = 14,
    [EVT_PLAYER_HIT] = 15, [EVT_BOMB_DROPPED] = 16, [EVT_BLAST] = 17,
    [EVT_BARRIER_HIT] = 18, [EVT_BARRIER_BROKEN] = 19, [EVT_BOSS_APPEARED] = 20,
    [EVT_BOSS_ARMOR_HIT] = 21, [EVT_BOSS_DAMAGED] = 22, [EVT_BOSS_TURRET_DESTROYED] = 23,
    [EVT_BOSS_PHASE] = 24, [EVT_BOSS_LASER_WARNING] = 25, [EVT_BOSS_LASER_FIRED] = 26,
    [EVT_BOSS_EXPLOSION] = 27, [EVT_BOSS_DEFEATED] = 28, [EVT_MISSILE_LAUNCHED] = 29,
    [EVT_MINE_DROPPED] = 30, [EVT_PICKUP_DROPPED] = 31, [EVT_POWERUP_COLLECTED] = 32,
    [EVT_POWERUP_EXPIRED] = 33, [EVT_SPECIAL_STORED] = 34, [EVT_STORAGE_FULL] = 35,
    [EVT_SLOT_SELECTED] = 36, [EVT_SPECIAL_USED] = 37, [EVT_SPECIAL_DENIED] = 38,
    [EVT_SHIELD_BROKEN] = 39, [EVT_COMBO_CHANGED] = 40, [EVT_EXTRA_LIFE] = 41,
    [EVT_MEDAL_COLLECTED] = 42, [EVT_MEDAL_LOST] = 43, [EVT_CARRIER_APPEARED] = 44,
    [EVT_CARRIER_DAMAGED] = 45, [EVT_CARRIER_DESTROYED] = 46, [EVT_CARRIER_ESCAPED] = 47,
    [EVT_UPGRADE_OFFERED] = 48, [EVT_UPGRADE_SELECTED] = 49, [EVT_UPGRADE_CHOSEN] = 50,
    [EVT_SCORE_CHANGED] = 51, [EVT_GAME_OVER] = 52, [EVT_ENEMY_TELEPORTED] = 53,
    [EVT_BONUS_STARTED] = 54, [EVT_BONUS_GROUP] = 55, [EVT_BONUS_ENDED] = 56,
    [EVT_WAVE_EVENT_WARNING] = 57, [EVT_WAVE_EVENT_STARTED] = 58, [EVT_METEOR_DESTROYED] = 59,
    [EVT_SHIP_OVERHEATED] = 60, [EVT_WAVE_EVENT_ENDED] = 61, [EVT_BONUS_HIT] = 62,
    [EVT_WALLS_UPGRADED] = 63,
};
_Static_assert(EVT_COUNT == 64, "a new event: add it to SHIPPED_EVENT_NUMBER with the next number");

static void mix_world(const World *w)
{
    for (int i = 0; i < w->events.count; i++) {
        mix_int(SHIPPED_EVENT_NUMBER[w->events.items[i].type]);
        mix_int(w->events.items[i].value);
        mix_float(w->events.items[i].x);
    }
    mix_int(w->score); mix_int(w->wave); mix_int(w->lives); mix_int((int)w->phase);
    mix_float(w->player.pos.x); mix_float(w->player.pos.y);
    mix_int(w->formation.alive_count); mix_int(cellwall_alive_count(&w->barriers.cw)); mix_float(w->barriers.shift);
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
