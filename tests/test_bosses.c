/* =============================================================================
 * tests/test_bosses.c: the six boss types and their weapons, headless
 *
 * Each boss is started from a tiny wave list written right here ("boss =
 * hive"), then played for a minute with an invulnerable ship while its
 * health is pushed through the three phases. Then each weapon is checked on
 * its own: missiles home in and can be shot down, mines light near the ship,
 * the Prism's beam is stopped by a wall, drones steer at the ship, and the
 * Bastion's shield blocks shots except through its gaps.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "core/paths.h"
#include "game/world.h"
#include "game/wave.h"
#include "game/boss_internal.h"   /* white-box: boss_add_arc (M14) */
#include "common.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */




static void tick(World *w, Input *in)
{
    fake_input(in, false, 0.0f);
    world_update(w, in, GAME_TICK_DT);
}

static bool saw(const World *w, EventType type, int value)
{
    for (int i = 0; i < w->events.count; i++) {
        if (w->events.items[i].type == type && (value < 0 || w->events.items[i].value == value)) return true;
    }
    return false;
}

/* Starts a game whose wave 1 is the boss 'key' (plus an optional variant),
 * and runs through the intro. 'set' must outlive the World (it's borrowed). */
static void start_boss(World *w, WaveSet *set, const char *key, Difficulty d, Uint64 seed)
{
    char text[128];
    snprintf(text, sizeof text, "[wave 1]\nboss = %s\n[wave 2]\nrow = R\n", key);
    CHECK(wave_set_parse(set, text));
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = d, .seed = seed, .classic = set };
    world_start(w, &setup);
    Input in;
    memset(&in, 0, sizeof in);
    for (int t = 0; t < GAME_TICK_RATE * 3 && w->phase == PHASE_WAVE_INTRO; t++) tick(w, &in);
}

typedef struct Counts {
    int volleys, drones, mines, missiles, beams, splitlings, upward_shots, max_bullets;
} Counts;

/* One minute of a boss fight on Hard: 15 s in each of phases 1 and 2, then
 * 30 s in phase 3. The ship sweeps side to side, invulnerable. Checks the
 * enemy count matches the events every tick. */
static Counts fight(BossType type)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    start_boss(&w, &set, boss_type_info(type)->key, DIFFICULTY_HARD, 77u + (Uint64)type);
    CHECK(boss_active(&w.boss) && w.boss.type == type);
    Counts c = { 0 };
    for (int t = 0; t < GAME_TICK_RATE * 60; t++) {
        float health = (t < GAME_TICK_RATE * 15) ? 0.9f : (t < GAME_TICK_RATE * 30) ? 0.5f : 0.2f;
        w.boss.hp = SDL_max((int)((float)w.boss.max_hp * health), 1);
        w.player.invuln_timer = 1000.0f;
        int alive_before = w.formation.alive_count;
        fake_input(&in, false, ((t / 150) % 2 == 0) ? 1.0f : -1.0f);
        world_update(&w, &in, GAME_TICK_DT);
        int delta = 0;
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            switch (e->type) {
            case EVT_ENEMY_FIRED:       c.volleys++; break;
            case EVT_MINE_DROPPED:      c.mines++; break;
            case EVT_MISSILE_LAUNCHED:  c.missiles++; break;
            case EVT_BOSS_LASER_FIRED:  c.beams++; break;
            case EVT_ENEMY_SPAWNED:
                delta++;
                if (e->value == ENEMY_DRONE) c.drones++;
                if (e->value == ENEMY_SPLITLING) c.splitlings++;
                break;
            case EVT_ENEMY_KILLED: case EVT_ENEMY_ESCAPED: delta--; break;
            default: break;
            }
        }
        CHECK(w.formation.alive_count - alive_before == delta);
        CHECK(w.events.dropped == 0);
        CHECK(w.phase == PHASE_PLAYING);
        /* Every boss shot flies downwards and is never above the core: the
         * sprays fire from the hull's lower edge into a downward arc
         * (shots flew off the top and through the boss itself). */
        int n = 0;
        Vec2 core = boss_core_pos(&w.boss);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *b = &w.enemy_bullets.items[i];
            if (!b->alive) continue;
            n++;
            if (b->vel.y <= 0.0f) c.upward_shots++;
            CHECK(b->pos.y > core.y);
        }
        c.max_bullets = SDL_max(c.max_bullets, n);
    }
    CHECK(w.boss.phase == 3);
    printf("  %-18s volleys %3d drones %2d mines %2d missiles %2d beams %d splitlings %2d bullets<=%d\n",
           boss_type_info(type)->name, c.volleys, c.drones, c.mines, c.missiles, c.beams, c.splitlings, c.max_bullets);
    return c;
}

static void test_weapon_sets(void)
{
    Counts warden = fight(BOSS_WARDEN);
    CHECK(warden.upward_shots == 0);
    CHECK(warden.volleys > 10 && warden.beams > 0 && warden.splitlings > 0);
    CHECK(warden.drones == 0 && warden.missiles == 0 && warden.mines == 0);

    Counts hive = fight(BOSS_HIVE);
    CHECK(hive.upward_shots == 0);
    CHECK(hive.drones >= 8 && hive.mines > 0 && hive.volleys > 0);
    CHECK(hive.beams == 0 && hive.missiles == 0);

    Counts prism = fight(BOSS_PRISM);
    CHECK(prism.volleys > 10 && prism.beams > 0);
    CHECK(prism.upward_shots == 0);   /* arcs only go downwards */
    CHECK(prism.drones == 0 && prism.missiles == 0);

    Counts helix = fight(BOSS_HELIX);
    CHECK(helix.upward_shots == 0);
    CHECK(helix.volleys > 10 && helix.max_bullets > 20);
    CHECK(helix.max_bullets < BULLET_POOL_SIZE);   /* the pool never runs dry */
    CHECK(helix.drones == 0 && helix.missiles == 0);

    Counts stinger = fight(BOSS_STINGER);
    CHECK(stinger.upward_shots == 0);
    CHECK(stinger.missiles > 5 && stinger.mines > 0 && stinger.volleys > 10);
    CHECK(stinger.drones == 0 && stinger.beams == 0);

    Counts bastion = fight(BOSS_BASTION);
    CHECK(bastion.upward_shots == 0);
    CHECK(bastion.volleys > 10 && bastion.drones > 0 && bastion.missiles > 0);
    CHECK(bastion.beams == 0);
}

/* Every boss can be beaten: its core takes the last hit, it blows up, and
 * the wave clears. (The Bastion's shield may block a few shots first.) */
static void test_defeat_each(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    for (int t = 0; t < BOSS_TYPE_COUNT; t++) {
        start_boss(&w, &set, boss_type_info((BossType)t)->key, DIFFICULTY_NORMAL, 5u + (Uint64)t);
        w.player.invuln_timer = 1000.0f;
        w.boss.hp = 1;
        bool defeated = false, cleared = false;
        for (int k = 0; k < 40 && !defeated; k++) {
            Vec2 core = boss_core_pos(&w.boss);
            bullet_spawn(&w.player_bullets, vec2(core.x, core.y + 240.0f), vec2(0.0f, -1500.0f));
            for (int s = 0; s < 20 && !defeated; s++) {
                w.boss.fire_timer = w.boss.alt_timer = w.boss.bomb_timer = 1000.0f;
                tick(&w, &in);
                defeated = saw(&w, EVT_BOSS_DEFEATED, -1);
            }
        }
        CHECK(defeated);
        for (int s = 0; s < GAME_TICK_RATE * 4 && !cleared; s++) {
            for (int i = 0; i < FORMATION_CAPACITY; i++) {   /* drones and Splitlings left over */
                if (w.formation.enemies[i].alive) formation_kill(&w.formation, &w.formation.enemies[i]);
            }
            tick(&w, &in);
            cleared = saw(&w, EVT_WAVE_CLEARED, -1);
        }
        CHECK(cleared);
        if (!(defeated && cleared)) printf("  could not beat the %s\n", boss_type_info((BossType)t)->name);
    }
}

static void test_bastion_shield(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    start_boss(&w, &set, "bastion", DIFFICULTY_NORMAL, 9);
    w.player.invuln_timer = 1000.0f;
    const float step = 2.0f * SDL_PI_F / (float)BOSS_SHIELD_SEGMENTS;

    /* The bottom of the ring is at angle pi/2 (y points down). Turned by 0,
     * the bottom is segment 3: solid. Turned by pi/2 - 4.5 steps, the
     * middle of segment 4 (a gap) is at the bottom. */
    const float angles[2] = { 0.0f, SDL_PI_F * 0.5f - 4.5f * step };
    for (int k = 0; k < 2; k++) {
        int hp = w.boss.hp;
        Vec2 core = boss_core_pos(&w.boss);
        /* From just below the ring, so it arrives in a couple of ticks,
         * before the patrolling boss moves away (M15 review: from further
         * down it could miss, depending on the boss's timers). */
        Bullet *b = bullet_spawn(&w.player_bullets, vec2(core.x, core.y + 70.0f), vec2(0.0f, -1500.0f));
        bool blocked = false;
        for (int s = 0; s < 20 && b->alive; s++) {
            w.boss.shield_angle = angles[k];
            w.boss.fire_timer = w.boss.alt_timer = 1000.0f;
            tick(&w, &in);
            blocked = blocked || saw(&w, EVT_BOSS_ARMOR_HIT, 1);
        }
        if (k == 0) CHECK(blocked && w.boss.hp == hp);       /* a solid segment */
        else        CHECK(!blocked && w.boss.hp == hp - tune.boss_core_damage);  /* through the gap to the core */
    }
}

static void test_missiles_and_mines(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    start_boss(&w, &set, "stinger", DIFFICULTY_NORMAL, 11);
    memset(&w.barriers, 0, sizeof w.barriers);   /* nothing in the way */
    w.boss.fire_timer = w.boss.alt_timer = w.boss.bomb_timer = w.boss.laser_cooldown = 1000.0f;

    /* A missile launched straight down far to the left turns towards the
     * ship on the right. */
    w.player.pos.x = 1400.0f;
    w.player.prev_pos = w.player.pos;
    Missile *m = hazards_launch_missile(&w.hazards, vec2(300.0f, 300.0f), vec2(0.0f, 1.0f), 330.0f);
    CHECK(m != NULL);
    for (int s = 0; s < GAME_TICK_RATE; s++) {
        w.player.invuln_timer = 1000.0f;
        tick(&w, &in);
    }
    CHECK(m->alive && m->pos.x > 360.0f);   /* curving right */


    /* Shot down: EVT_BOMB_SHOT value 1, points. */
    int score = w.score;
    bullet_spawn(&w.player_bullets, vec2(m->pos.x, m->pos.y + 60.0f), vec2(0.0f, -1500.0f));
    bool shot = false;
    for (int s = 0; s < 10 && !shot; s++) {
        tick(&w, &in);
        shot = saw(&w, EVT_BOMB_SHOT, 1);
    }
    CHECK(shot && !m->alive && w.score > score);

    /* A missile that reaches the ship costs a life (cause 2). */
    w.player.invuln_timer = 0.0f;
    int lives = w.lives;
    hazards_launch_missile(&w.hazards, vec2(w.player.pos.x, w.player.pos.y - 150.0f), vec2(0.0f, 1.0f), 330.0f);
    bool hit = false;
    for (int s = 0; s < GAME_TICK_RATE && !hit; s++) {
        tick(&w, &in);
        hit = saw(&w, EVT_PLAYER_HIT, 2);
    }
    CHECK(hit && w.lives == lives - 1);

    /* A mine drifting down near the ship lights, then goes off in the air
     * (EVT_BLAST value 2) and catches the ship. */
    for (int s = 0; s < GAME_TICK_RATE * 3; s++) tick(&w, &in);   /* respawn */
    w.player.invuln_timer = 0.0f;
    lives = w.lives;
    Mine *mine = hazards_drop_mine(&w.hazards, vec2(w.player.pos.x + 40.0f, w.player.pos.y - 160.0f));
    CHECK(mine != NULL);
    bool lit = false, blast = false;
    hit = false;
    for (int s = 0; s < GAME_TICK_RATE * 3 && !hit; s++) {
        w.player.prev_pos = w.player.pos;
        tick(&w, &in);
        lit   = lit || mine->lit;
        blast = blast || saw(&w, EVT_BLAST, 2);
        hit   = saw(&w, EVT_PLAYER_HIT, 2);
    }
    CHECK(lit && blast && hit && w.lives == lives - 1);

    /* A mine shot far away goes off harmlessly: EVT_BOMB_SHOT value 2. */
    for (int s = 0; s < GAME_TICK_RATE * 3; s++) tick(&w, &in);
    w.player.invuln_timer = 0.0f;
    lives = w.lives;
    mine = hazards_drop_mine(&w.hazards, vec2(w.player.pos.x, 420.0f));
    bullet_spawn(&w.player_bullets, vec2(w.player.pos.x, 700.0f), vec2(0.0f, -1500.0f));
    bool mine_shot = false;
    for (int s = 0; s < GAME_TICK_RATE; s++) {
        tick(&w, &in);
        mine_shot = mine_shot || saw(&w, EVT_BOMB_SHOT, 2);
    }
    CHECK(mine_shot && !mine->alive && w.lives == lives);

    /* FAIRNESS.
     * A missile always heads downwards, at most 35 degrees off vertical,
     * and under the walls it flies straight: a ship that runs away from its
     * marked landing spot always gets clear. Tried from many start points. */
    w.cheat_infinite_lives = true;   /* a hit here must not end the game for the checks below */
    for (int k = 0; k < 24; k++) {
        hazards_clear_bombs(&w.hazards);
        w.player.pos.x = 960.0f;
        w.player.prev_pos = w.player.pos;
        float x0 = 100.0f + 75.0f * (float)k;
        Missile *mm = hazards_launch_missile(&w.hazards, vec2(x0, 300.0f), vec2((k % 2) ? 1.0f : -1.0f, 0.3f), 430.0f);
        bool escaped_hit = false;
        for (int s = 0; s < GAME_TICK_RATE * 6 && mm->alive; s++) {
            w.player.invuln_timer = 0.0f;
            int before = w.lives;
            /* The ship stays put until the missile commits, then runs away
             * from its marked landing spot (what a player sees on the ground). */
            float run = 0.0f;
            if (mm->committed && mm->vel.y > 0.0f) {
                float land = mm->pos.x + mm->vel.x * (WORLD_GROUND_Y - mm->pos.y) / mm->vel.y;
                run = (w.player.pos.x < land) ? -1.0f : 1.0f;
            }
            fake_input(&in, false, run);
            world_update(&w, &in, GAME_TICK_DT);
            CHECK(SDL_fabsf(mm->vel.x) <= 0.701f * mm->vel.y);   /* always falling, never flat */
            if (mm->pos.y > WORLD_BARRIER_Y - 30.0f) CHECK(mm->committed);   /* straight under the walls */
            if (w.lives < before) escaped_hit = true;
            if (w.phase == PHASE_PLAYER_DEAD) break;
        }
        CHECK(!escaped_hit);
        for (int s = 0; s < GAME_TICK_RATE * 3 && w.phase != PHASE_PLAYING; s++) tick(&w, &in);
    }
    w.cheat_infinite_lives = false;
}

static void test_prism_beam_and_walls(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    /* Twice: with the walls up (the ship hides under the first wall, x 384,
     * with the boss right above it, so the beam must cross the wall) and
     * with no walls. The beam is aimed straight at the ship and held. */
    for (int walls = 1; walls >= 0; walls--) {
        start_boss(&w, &set, "prism", DIFFICULTY_NORMAL, 13);
        if (!walls) memset(&w.barriers, 0, sizeof w.barriers);
        w.boss.fire_timer = w.boss.alt_timer = 1000.0f;
        w.player.pos.x = 384.0f;
        w.player.prev_pos = w.player.pos;
        w.player.invuln_timer = 0.0f;
        bool hit = false;
        for (int s = 0; s < GAME_TICK_RATE && !hit; s++) {
            w.boss.pos.x = w.boss.prev_pos.x = 400.0f;
            Vec2 o  = boss_beam_origin(&w.boss);
            Vec2 to = vec2_sub(w.player.pos, o);
            float a = SDL_atan2f(to.x, to.y);   /* angle from straight down */
            w.boss.laser = LASER_FIRING;
            w.boss.laser_timer = 2.0f;
            w.boss.beam_from = w.boss.beam_to = w.boss.beam_angle = a;
            tick(&w, &in);
            hit = saw(&w, EVT_PLAYER_HIT, 3);
        }
        if (walls) CHECK(!hit);    /* the wall took it */
        else       CHECK(hit);
        if (walls) CHECK(w.beam_reach > 0.0f && w.beam_reach < 700.0f);
    }
}

/* Walls/feature: the Warden's laser burns through ordinary walls (the
 * ship under a Grid wall is hit) but stops on an Aegis wall (the ship under
 * it is safe, and the wall isn't burned away). */
static void test_warden_laser_and_aegis(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    for (int aegis = 1; aegis >= 0; aegis--) {
        start_boss(&w, &set, "warden", DIFFICULTY_NORMAL, 13);
        barriers_reset(&w.barriers, WORLD_BARRIER_Y, 2, aegis ? WALL_AEGIS : WALL_GRID);
        w.boss.fire_timer = w.boss.alt_timer = w.boss.bomb_timer = 1000.0f;
        /* Under the middle of the first wall: x 480 (3 Aegis walls) or 384 (4 Grid walls). */
        w.player.pos.x = aegis ? 480.0f : 384.0f;
        w.player.prev_pos = w.player.pos;
        w.player.invuln_timer = 0.0f;
        int cells = cellwall_alive_count(&w.barriers.cw);
        bool hit = false;
        for (int s = 0; s < GAME_TICK_RATE && !hit; s++) {
            w.boss.laser = LASER_FIRING;
            w.boss.laser_timer = 2.0f;
            w.boss.laser_x = w.player.pos.x;
            tick(&w, &in);
            hit = saw(&w, EVT_PLAYER_HIT, 3);
        }
        if (aegis) {
            CHECK(!hit);
            CHECK(w.laser_floor < WORLD_BARRIER_Y);               /* the beam ends on the wall... */
            CHECK(cellwall_alive_count(&w.barriers.cw) == cells);    /* ...without burning it */
        } else {
            CHECK(hit);
            CHECK(cellwall_alive_count(&w.barriers.cw) < cells);     /* burned straight through */
        }
    }
}

static void test_drones(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    start_boss(&w, &set, "hive", DIFFICULTY_NORMAL, 15);
    memset(&w.barriers, 0, sizeof w.barriers);
    w.boss.fire_timer = w.boss.alt_timer = w.boss.bomb_timer = w.boss.laser_cooldown = 1000.0f;
    w.player.pos.x = 1500.0f;
    w.player.prev_pos = w.player.pos;
    Enemy *d = formation_add_drone(&w.formation, vec2(300.0f, 300.0f));
    CHECK(d != NULL && d->type == ENEMY_DRONE);
    for (int s = 0; s < GAME_TICK_RATE * 2; s++) {
        w.player.invuln_timer = 1000.0f;
        tick(&w, &in);
    }
    CHECK(d->alive && d->pos.x > 700.0f);   /* steering at the ship */
    int score = w.score;
    bullet_spawn(&w.player_bullets, vec2(d->pos.x, d->pos.y + 80.0f), vec2(0.0f, -1500.0f));
    bool killed = false;
    for (int s = 0; s < 10 && !killed; s++) {
        tick(&w, &in);
        killed = saw(&w, EVT_ENEMY_KILLED, ENEMY_DRONE);
    }
    CHECK(killed && w.score == score + tune.enemy_score_drone);
}

/* Classic: each boss once, in its own boss wave. */
static void test_classic_bosses(void)
{
    char path[1024];
    static WaveSet classic;
    CHECK(asset_path(path, sizeof path, "data/waves/classic.txt") && wave_set_load(&classic, path));
    const BossType expected[6] = { BOSS_WARDEN, BOSS_HIVE, BOSS_PRISM, BOSS_HELIX, BOSS_STINGER, BOSS_BASTION };
    for (int k = 0; k < 6; k++) {
        const WaveDef *def = wave_set_get(&classic, 4 * (k + 1));
        CHECK(def->kind == WAVE_BOSS && def->boss_type == expected[k]);
    }
    CHECK(classic.count == 24);
    for (int wave = 1; wave <= 60; wave++) {
        CHECK((wave_set_get(&classic, wave)->kind == WAVE_BOSS) == (wave % 4 == 0));
    }
}

/* Shots stop where the hull's OUTLINE is drawn (on the Helix, shots
 * at the sides vanished at the same height as in the middle, well below
 * the round outline). For every boss and every column of its silhouette, a
 * shot flies straight up in 25-unit steps (one tick at full speed) until
 * the boss takes it; its nose must stop within one step of the outline's
 * lowest point in that column, never below it. Columns under a part or the
 * core are left out: those stop at the part / core instead. */
static void test_hit_outline(void)
{
    const Vec2 shot = vec2(tune.bullet_hit_w, tune.bullet_hit_h);
    int checked = 0;
    for (int t = 0; t < BOSS_TYPE_COUNT; t++) {
        Boss b;
        boss_spawn(&b, (BossType)t, 1, BOSS_VARIANT_STANDARD, 100000, 100000);
        b.state = BOSS_FIGHTING;
        b.pos = b.prev_pos = vec2(960.0f, 330.0f);
        const BossTypeInfo *info = boss_type_info((BossType)t);
        for (int c = 0; c < BOSS_PROFILE_COLUMNS; c++) {
            float x = b.pos.x + ((float)c + 0.5f) / (float)BOSS_PROFILE_COLUMNS * info->sprite_width - info->sprite_width * 0.5f;
            float outline = boss_hull_bottom_at(&b, x);
            if (outline < 0.0f) continue;                       /* nothing drawn in this column */
            bool special = SDL_fabsf(x - (b.pos.x + info->core_hit_offset.x)) < (info->core_hit_size.x + shot.x) * 0.5f;
            for (int i = 0; i < info->part_count; i++) {
                if (SDL_fabsf(x - boss_turret_pos(&b, i).x) < (info->part_size.x + shot.x) * 0.5f) special = true;
            }
            if (special) continue;
            float nose = -1.0f;
            for (float y = b.pos.y + 600.0f; y > b.pos.y - 600.0f; y -= 25.0f) {
                bool destroyed;
                int damage;
                if (boss_hit(&b, vec2(x, y), shot, &destroyed, &damage) != BOSS_PART_NONE) {
                    nose = y - shot.y * 0.5f;
                    break;
                }
            }
            bool ok = nose >= 0.0f && nose <= outline + 0.5f && nose >= outline - 26.0f;
            if (!ok) printf("  %s column %d (x %+.0f): shot stopped at %.0f, outline at %.0f\n",
                            info->name, c, (double)(x - b.pos.x), (double)nose, (double)outline);
            CHECK(ok);
            checked++;
        }
    }
    printf("  hit outline: %d columns checked\n", checked);
    CHECK(checked > 150);
}

/* No boss's art reaches up into the HUD's boss bar and name, even at the
 * top of its hover bob; and none hangs down into the walls. */
static void test_boss_sizes(void)
{
    for (int t = 0; t < BOSS_TYPE_COUNT; t++) {
        const BossTypeInfo *info = boss_type_info((BossType)t);
        float top = info->hover_y - tune.boss_bob - info->art_top;
        float bottom = info->hover_y + tune.boss_bob + info->bottom;
        if (top < tune.hud_boss_ui_bottom) printf("  %s reaches up to y %.0f\n", info->name, (double)top);
        CHECK(top >= tune.hud_boss_ui_bottom);
        CHECK(bottom < WORLD_BARRIER_Y - 150.0f);
        CHECK(info->scale > 0.5f && info->scale <= 1.0f);
        /* In place (fighting) by the end of the 1.8 s wave intro. */
        static World w;
        static WaveSet set;
        char text[64];
        snprintf(text, sizeof text, "[wave 1]\nboss = %s\n", info->key);
        CHECK(wave_set_parse(&set, text));
        GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 1, .classic = &set };
        world_start(&w, &setup);
        Input in;
        memset(&in, 0, sizeof in);
        while (w.phase == PHASE_WAVE_INTRO) tick(&w, &in);
        CHECK(w.boss.state == BOSS_FIGHTING);
        /* Its art never leaves the screen sideways while it patrols. */
        float half = info->sprite_width * 0.5f;
        for (int t2 = 0; t2 < GAME_TICK_RATE * 20; t2++) {
            w.player.invuln_timer = 1000.0f;
            tick(&w, &in);
            if (!boss_active(&w.boss)) break;
            CHECK(w.boss.pos.x - half >= 0.0f && w.boss.pos.x + half <= (float)GAME_WIDTH);
        }
    }
}

/* Review P4-03: with the enemy bullet pool full, a boss volley can't spawn,
 * so there must be no volley sound (EVT_ENEMY_FIRED, value ENEMY_TYPE_COUNT). */
static void test_full_pool_volleys(void)
{
    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    for (int full = 1; full >= 0; full--) {
        start_boss(&w, &set, "helix", DIFFICULTY_HARD, 131);
        int volleys = 0;
        for (int t = 0; t < GAME_TICK_RATE * 10; t++) {
            w.player.invuln_timer = 1000.0f;
            /* Fill every free slot with a still shot in the top-left corner
             * (no wall, ground or ship there, so nothing removes it). */
            for (int i = 0; full && i < BULLET_POOL_SIZE; i++) {
                if (!w.enemy_bullets.items[i].alive) bullet_spawn(&w.enemy_bullets, vec2(4.0f, 4.0f), vec2(0.0f, 0.0f));
            }
            tick(&w, &in);
            volleys += saw(&w, EVT_ENEMY_FIRED, ENEMY_TYPE_COUNT) ? 1 : 0;
        }
        if (full) CHECK(volleys == 0);
        else      CHECK(volleys > 5);
    }
}

/* M14 review: an arc burst leaves a gap of EXACTLY 'gap' shots (a gap of 2
 * used to remove 3), and the Stinger's pods take turns in phase 1. */
static void test_review_fixes(void)
{
    for (int gap = 1; gap <= 4; gap++) {
        BossActions a;
        memset(&a, 0, sizeof a);
        boss_add_arc(&a, vec2(960.0f, 300.0f), 11, gap, 0.2f, 1.0f);
        CHECK(a.shot_count == 11 - gap);
    }

    static World w;
    static WaveSet set;
    Input in;
    memset(&in, 0, sizeof in);
    start_boss(&w, &set, "stinger", DIFFICULTY_NORMAL, 5);
    int last_side = 0, volleys = 0, repeats = 0;
    for (int t = 0; t < GAME_TICK_RATE * 60 && w.boss.phase == 1; t++) {
        w.player.invuln_timer = 1000.0f;
        w.boss.hp = w.boss.max_hp;   /* stays in phase 1 */
        tick(&w, &in);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type != EVT_MISSILE_LAUNCHED) continue;
            int side = (e->x < w.boss.pos.x) ? -1 : 1;
            if (side == last_side) repeats++;
            last_side = side;
            volleys++;
            break;   /* one per volley is enough: the side it came from */
        }
    }
    CHECK(volleys >= 8 && repeats == 0);
}

int main(void)
{
    printf("test_bosses\n");
    test_boss_sizes();
    test_hit_outline();
    test_weapon_sets();
    test_defeat_each();
    test_bastion_shield();
    test_missiles_and_mines();
    test_prism_beam_and_walls();
    test_warden_laser_and_aegis();
    test_drones();
    test_classic_bosses();
    test_full_pool_volleys();
    test_review_fixes();
    return test_finish();
}
