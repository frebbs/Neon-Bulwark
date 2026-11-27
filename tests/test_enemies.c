/* =============================================================================
 * tests/test_enemies.c: headless tests of formations and enemies: fly-in entrances, living formations,
 * every enemy type, late waves
 *
 * No window, no GPU: the World is driven by hand-made Input (test_common.h).
 * Run with:  ctest --test-dir build   (or the test target in CLion)
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/pickup.h"
#include "game/world_internal.h"   /* world_enemy_destroyed (M11 Elite drop test) */
#include "core/paths.h"
#include "test_common.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* M11 living formations: row markers in the wave file, sliding rows that
 * go their own way and bounce, weaving rows, and a wave of only sliding
 * rows still coming down. */
/* M11 stage 3: fly-in entrances. Every style brings every enemy to its slot
 * in good time, along a smooth curve that stays clear of the walls, while
 * the grid waits; and nobody shoots or dives until they're all in. */
static void test_fly_in(void)
{
    static WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\n"
        "entry = loop\n"
        "row = SSSSSSSSSSSSSS\n"
        "row = HHHHHHHHHHHHHH ~\n"
        "row = HHHHHHHHHHHHHH <\n"
        "row = DDDDDDDDDDDDDD\n"
        "row = RRRRRRRRRRRRRR\n"
        "row = RRRRRRRRRRRRRR\n"
        "row = RRRRRRRRRRRRRR\n"
        "spread = 1.3\n"
        "[wave 2]\n"
        "entry = wiggle\n"
        "row = RRRR\n"));
    CHECK(wave_set_get(&set, 1)->entry == ENTRY_LOOP);
    CHECK(wave_set_get(&set, 2)->entry == ENTRY_NONE);   /* an unknown word is ignored */
    CHECK(wave_entry_from_key("CROSS") == ENTRY_CROSS && wave_entry_from_key("x") == ENTRY_STYLE_COUNT);

    WaveDef def = *wave_set_get(&set, 1);
    static Formation f;   /* static: about 12 KB */
    for (int style = ENTRY_SIDES; style < ENTRY_STYLE_COUNT; style++) {
        formation_spawn(&f, &def, 0.5f);
        int count = f.alive_count;
        formation_begin_entry(&f, (EntryStyle)style);
        CHECK(f.entering == count);
        Vec2 origin = f.origin;
        Vec2 last[FORMATION_MAX];
        bool flying[FORMATION_MAX] = { false };
        bool held = true, low = false, jump = false, parked = true, landed = true;
        int  ticks = 0;
        for (; ticks < GAME_TICK_RATE * 8 && f.entering > 0; ticks++) {
            formation_update(&f, GAME_TICK_DT, true);
            if (f.entering > 0 && (f.origin.x != origin.x || f.origin.y != origin.y)) held = false;
            for (int i = 0; i < FORMATION_MAX; i++) {
                const Enemy *e = &f.enemies[i];
                if (!e->alive) continue;
                Vec2 p = formation_enemy_pos(&f, e);
                if (formation_enemy_waiting(e)) {
                    if (p.y > -500.0f) parked = false;      /* out of reach until its turn */
                } else if (e->state == ENEMY_ENTERING) {
                    if (p.y > 700.0f) low = true;           /* never near the walls (820) or the ship */
                    if (flying[i] && vec2_length(vec2_sub(p, last[i])) > 60.0f) jump = true;   /* smooth: no teleporting */
                    flying[i] = true;
                } else if (flying[i]) {
                    /* Just arrived: its slot is where the curve ended. */
                    if (vec2_length(vec2_sub(p, last[i])) > 30.0f) landed = false;
                    flying[i] = false;
                }
                last[i] = p;
            }
        }
        CHECK(f.entering == 0);
        CHECK(ticks < GAME_TICK_RATE * 6);   /* the biggest wave is in within 6 seconds */
        CHECK(held);
        CHECK(!low);
        CHECK(!jump);
        CHECK(parked);
        CHECK(landed);
        CHECK(f.alive_count == count);
        for (int i = 0; i < FORMATION_MAX; i++) {
            if (f.enemies[i].alive) CHECK(f.enemies[i].state == ENEMY_IN_FORMATION);
        }
        /* Once they're in, the grid marches again. */
        for (int t = 0; t < 10; t++) formation_update(&f, GAME_TICK_DT, true);
        CHECK(f.origin.x != origin.x || f.origin.y != origin.y);
    }
    /* ENTRY_NONE: in place at once; finish_entry skips the show. */
    formation_spawn(&f, &def, 0.5f);
    formation_begin_entry(&f, ENTRY_NONE);
    CHECK(f.entering == 0 && f.enemies[0].state == ENEMY_IN_FORMATION);
    formation_begin_entry(&f, ENTRY_TOP);
    formation_finish_entry(&f);
    CHECK(f.entering == 0 && f.enemies[0].state == ENEMY_IN_FORMATION);

    /* Shooting one on its way in pays double. */
    CHECK(enemy_score(ENEMY_RAY, ENEMY_ENTERING) == 2 * enemy_score(ENEMY_RAY, ENEMY_IN_FORMATION));

    /* In a game: no enemy shots and no dives until the wave is in, then both. */
    World w;
    start_game(&w, 99, DIFFICULTY_NORMAL);
    CHECK(w.wave_def.entry == ENTRY_TOP && w.formation.entering > 0);   /* Classic wave 1 */
    while (w.wave < 23) world_cheat_skip_wave(&w);   /* the biggest entrance: 84 enemies looping in */
    CHECK(w.wave_def.entry == ENTRY_LOOP && w.formation.entering == w.formation.alive_count);
    w.enemy_fire_timer = 0.0f;   /* ready to fire and dive at once: only the entrance holds them back */
    w.dive_timer       = 0.0f;
    Input idle = { 0 };
    bool quiet = true, fired_after = false;
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        /* Read AFTER the update: the tick the last one lands, the others may already fire. */
        bool entering = w.formation.entering > 0;
        if (entering && (bullet_pool_count(&w.enemy_bullets) > 0 || formation_diving_count(&w.formation) > 0)) quiet = false;
        if (!entering && bullet_pool_count(&w.enemy_bullets) > 0) fired_after = true;
        if (w.phase != PHASE_WAVE_INTRO && w.phase != PHASE_PLAYING) break;
    }
    CHECK(quiet);
    CHECK(fired_after);
}

/* M11 stage 4: Escorts, Teleporters, Kamikazes and Elites. */
static Enemy *first_alive(Formation *f, EnemyType type)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (f->enemies[i].alive && f->enemies[i].type == type) return &f->enemies[i];
    }
    return NULL;
}

static void kill_all_of(Formation *f, EnemyType type)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        if (f->enemies[i].alive && f->enemies[i].type == type) formation_kill(f, &f->enemies[i]);
    }
}

static void test_m11_enemies(void)
{
    static WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\n"
        "row = ..E..\n"
        "row = WDW\n"
        "row = T.T.T\n"
        "row = KKKKK\n"));
    const WaveDef *d = wave_set_get(&set, 1);
    CHECK(d->cells[0][2] == ENEMY_ELITE);                               /* already centred: stays */
    CHECK(d->cells[1][1] == ENEMY_ESCORT && d->cells[1][3] == ENEMY_ESCORT);   /* "WDW" centred under the 5 */
    CHECK(d->cells[2][0] == ENEMY_TELEPORTER && d->cells[2][1] == WAVE_EMPTY && d->cells[3][4] == ENEMY_KAMIKAZE);
    CHECK(enemy_max_hp(ENEMY_ELITE) == 10);
    /* A row that is already centred, gaps and all, stays where it was
     * written (Classic 17's diamond: "....GGGGGG...." keeps columns 4-9). */
    const WaveDef *diamond = wave_set_get(&g_classic, 17);
    CHECK(diamond->cells[1][3] == WAVE_EMPTY && diamond->cells[1][4] == ENEMY_GUNNER &&
          diamond->cells[1][9] == ENEMY_GUNNER && diamond->cells[1][10] == WAVE_EMPTY);
    CHECK(enemy_hit_size(ENEMY_ELITE).x > tune.enemy_hit_w);
    CHECK(enemy_score(ENEMY_KAMIKAZE, ENEMY_DIVING) == 2 * enemy_score(ENEMY_KAMIKAZE, ENEMY_IN_FORMATION));
    CHECK(enemy_score(ENEMY_ESCORT, ENEMY_DIVING) == 2 * enemy_score(ENEMY_ESCORT, ENEMY_IN_FORMATION));
    CHECK(enemy_dives(ENEMY_ESCORT) && enemy_dives(ENEMY_KAMIKAZE) && !enemy_dives(ENEMY_ELITE));

    static Formation f;   /* static: about 15 KB */
    Rng rng;
    rng_seed(&rng, 1, 1);

    /* Escorts: a Diver takes the two next to it along as wingmen. They
     * catch up with their places beside it, and fly on alone if it's shot. */
    formation_spawn(&f, d, 0.3f);
    kill_all_of(&f, ENEMY_KAMIKAZE);   /* so the Diver is the only one who can lead */
    f.drone_target_x = 960.0f;
    Enemy *lead = formation_launch_diver(&f, &rng, 960.0f);
    CHECK(lead != NULL && lead->type == ENEMY_DIVER);
    CHECK(formation_escort_count(&f, lead) == 2);
    CHECK(formation_diving_count(&f) == 1);   /* wingmen don't use up a dive */
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) formation_update(&f, GAME_TICK_DT, true);
    int beside = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f.enemies[i];
        if (!e->alive || e->type != ENEMY_ESCORT || e->state != ENEMY_DIVING) continue;
        CHECK(e->bombs == 1);   /* still holding its shot (only the World fires it) */
        if (vec2_length(vec2_sub(e->pos, vec2_add(lead->pos, e->offset))) < 20.0f) beside++;
    }
    CHECK(beside == 2);
    formation_kill(&f, lead);
    formation_update(&f, GAME_TICK_DT, true);
    int alone = 0;
    for (int i = 0; i < FORMATION_MAX; i++) {
        const Enemy *e = &f.enemies[i];
        if (e->alive && e->type == ENEMY_ESCORT && e->state == ENEMY_DIVING && e->leader == 0) alone++;
    }
    CHECK(alone == 2);
    bool home = false;
    for (int t = 0; t < GAME_TICK_RATE * 15 && !home; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        home = formation_diving_count(&f) == 0;
    }
    CHECK(home);   /* both came back round to their slots */

    /* Kamikazes: one shakes in its slot first, then flies in a straight
     * line at where the ship was, faster and faster. No wingmen. */
    formation_spawn(&f, d, 0.3f);
    kill_all_of(&f, ENEMY_DIVER);
    f.drone_target_x = 300.0f;
    Enemy *k = formation_launch_diver(&f, &rng, 300.0f);
    CHECK(k != NULL && k->type == ENEMY_KAMIKAZE && k->timer > 0.0f);
    CHECK(formation_escort_count(&f, k) == 0);
    float start_x = k->pos.x;
    bool  stayed = true;
    int   guard = 0;
    while (k->timer > 0.0f && guard++ < GAME_TICK_RATE * 2) {
        formation_update(&f, GAME_TICK_DT, true);
        if (k->timer <= 0.0f) break;   /* it just went */
        Vec2 slot = vec2_add(f.origin, k->local);   /* a grid row: its slot moves with the march */
        if (vec2_length(vec2_sub(k->pos, slot)) > 6.0f) stayed = false;   /* only the little shake */
    }
    CHECK(stayed);
    CHECK(guard > GAME_TICK_RATE / 2);   /* the warning lasts long enough to see */
    Vec2  dir0 = k->vel;
    float speed0 = vec2_length(dir0);
    bool  straight = true;
    for (int t = 0; t < 20; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        float cross = dir0.x * k->vel.y - dir0.y * k->vel.x;   /* 0 when the two point the same way */
        if (SDL_fabsf(cross) > 0.01f * speed0 * vec2_length(k->vel)) straight = false;
    }
    CHECK(straight);
    CHECK(vec2_length(k->vel) > speed0);
    CHECK((300.0f - start_x) * k->vel.x >= 0.0f && k->vel.y > 0.0f);   /* towards the target, downwards */

    /* Teleporters: they jump into EMPTY slots inside the formation, never
     * onto someone, never during the entrance; nobody is lost or added. */
    formation_spawn(&f, d, 0.3f);
    int count = f.alive_count, jumps = 0;
    bool inside = true, counted = true;
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        jumps += f.jumps;
        if (f.alive_count != count) counted = false;
        int teleporters = 0;
        for (int i = 0; i < FORMATION_MAX; i++) {
            const Enemy *e = &f.enemies[i];
            if (!e->alive || e->type != ENEMY_TELEPORTER) continue;
            teleporters++;
            if (i / FORMATION_COLS > 3 || i % FORMATION_COLS > 4) inside = false;
            /* Its slot's position matches where its index says it is. */
            float want_x = (float)(i % FORMATION_COLS) * f.cell_w;
            if (SDL_fabsf(e->local.x - want_x) > 0.01f) inside = false;
        }
        if (teleporters != 3) counted = false;
    }
    CHECK(jumps >= 6);
    CHECK(inside && counted);
    formation_spawn(&f, d, 0.3f);
    formation_begin_entry(&f, ENTRY_SIDES);
    bool still = true;
    for (int t = 0; t < GAME_TICK_RATE * 6 && f.entering > 0; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        if (f.jumps > 0) still = false;
    }
    CHECK(still);

    /* In a game. The ship can't be hurt and the walls are gone, so the
     * Kamikaze must reach the ground; normal fire and dives are held off. */
    static World w;
    Input idle = { 0 };
    start_game_cheats(&w, 4242, DIFFICULTY_NORMAL, true);
    while (w.phase != PHASE_PLAYING) world_update(&w, &idle, GAME_TICK_DT);
    formation_spawn(&w.formation, d, 0.3f);
    barriers_erase_box(&w.barriers, vec2(960.0f, 540.0f), vec2(4000.0f, 4000.0f));
    w.enemy_fire_timer = 1e9f;
    w.dive_timer       = 1e9f;
    w.player.invuln_timer = 1e9f;

    /* The Elite fires 3-shot bursts by itself. */
    int bursts = 0, shots_max = 0;
    for (int t = 0; t < GAME_TICK_RATE * 8; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_ENEMY_FIRED && w.events.items[i].value == ENEMY_ELITE) bursts++;
        }
        shots_max = SDL_max(shots_max, bullet_pool_count(&w.enemy_bullets));
    }
    CHECK(bursts >= 2);
    CHECK(shots_max >= 3);

    /* An Elite always drops a capsule, even from a kill that normally
     * can't drop (the smart bomb's). */
    Enemy *elite = first_alive(&w.formation, ENEMY_ELITE);
    CHECK(elite != NULL);
    if (elite != NULL) {
        int hits = 0;
        Vec2 at = formation_enemy_pos(&w.formation, elite);
        while (!formation_hit(&w.formation, elite)) hits++;
        CHECK(hits == 9);
        int before = pickups_count(&w.pickups);
        world_enemy_destroyed(&w, elite, at, ENEMY_IN_FORMATION, false);
        CHECK(pickups_count(&w.pickups) == before + 1);
    }

    /* The Kamikaze: shakes, goes, blasts the ground and is gone (no points). */
    kill_all_of(&w.formation, ENEMY_DIVER);
    Enemy *kk = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);
    CHECK(kk != NULL && kk->type == ENEMY_KAMIKAZE);
    int  alive_before = w.formation.alive_count, score_before = w.score;
    bool blast = false;
    for (int t = 0; t < GAME_TICK_RATE * 5 && kk != NULL && kk->alive; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BLAST && w.events.items[i].value == 3) blast = true;
        }
    }
    CHECK(blast);
    CHECK(kk != NULL && !kk->alive && w.formation.alive_count == alive_before - 1);
    CHECK(w.score == score_before);

    /* Escorts fire their shot on the way down. */
    kill_all_of(&w.formation, ENEMY_KAMIKAZE);
    Enemy *esc = first_alive(&w.formation, ENEMY_ESCORT);
    CHECK(esc != NULL);
    Enemy *led = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);   /* no Divers or Kamikazes left: an Escort leads */
    CHECK(led != NULL && led->type == ENEMY_ESCORT);
    bool escort_fired = false;
    for (int t = 0; t < GAME_TICK_RATE * 4 && !escort_fired; t++) {
        world_update(&w, &idle, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_ENEMY_FIRED && w.events.items[i].value == ENEMY_ESCORT) escort_fired = true;
        }
    }
    CHECK(escort_fired);
    CHECK(w.events.dropped == 0);
}

static void test_living_formations(void)
{
    static WaveSet set;   /* static: ~40 KB, too big for the stack */
    CHECK(wave_set_parse(&set,
        "[wave 1]\n"
        "row = RRRRRR <\n"
        "row = RRRRRR >>\n"
        "row = HHHHHHHHHHHH ~\n"
        "row = SSSSSSSSSSSSSS\n"
        "[wave 2]\n"
        "row = RRRR <\n"
        "row = RRRR >\n"
        "[wave 3]\n"
        "row = RRRR\n"
        "row = RRRR ~\n"));
    const WaveDef *d = wave_set_get(&set, 1);
    CHECK(d->row_move[0] == ROW_SLIDE && d->row_speed[0] == -1.0f);
    CHECK(d->row_move[1] == ROW_SLIDE && d->row_speed[1] == 1.5f);
    CHECK(d->row_move[2] == ROW_WEAVE && d->row_move[3] == ROW_GRID);
    CHECK(d->cells[3][13] == ENEMY_SHARD);   /* 14 columns */
    CHECK(wave_enemy_count(d) == 6 + 6 + 12 + 14);

    Formation f;
    formation_spawn(&f, d, 0.0f);
    const Enemy *top = &f.enemies[0], *second = &f.enemies[FORMATION_COLS];
    const Enemy *weaver = &f.enemies[2 * FORMATION_COLS + 3];
    float top_x = formation_enemy_pos(&f, top).x, second_x = formation_enemy_pos(&f, second).x;
    float weave_lo = 1e9f, weave_hi = -1e9f, line_y = 0.0f;
    bool  top_turned = false, on_screen = true;
    float last_top = top_x;
    for (int t = 0; t < GAME_TICK_RATE * 30; t++) {
        formation_update(&f, GAME_TICK_DT, true);
        Vec2 p = formation_enemy_pos(&f, top);
        if (t == 0) {   /* first step: the two rows go opposite ways */
            CHECK(p.x < top_x);
            CHECK(formation_enemy_pos(&f, second).x > second_x);
        }
        if (p.x > last_top) top_turned = true;   /* it bounced off the left edge */
        last_top = p.x;
        for (int i = 0; i < FORMATION_MAX; i++) {
            const Enemy *e = &f.enemies[i];
            if (!e->alive) continue;
            float x = formation_enemy_pos(&f, e).x;
            if (x < 0.0f || x > (float)GAME_WIDTH) on_screen = false;
        }
        Vec2 wp = formation_enemy_pos(&f, weaver);
        line_y = f.origin.y + weaver->local.y;
        weave_lo = SDL_min(weave_lo, wp.y - line_y);
        weave_hi = SDL_max(weave_hi, wp.y - line_y);
    }
    CHECK(top_turned && on_screen);
    CHECK(weave_hi > 5.0f && weave_lo < -5.0f);           /* it really ripples... */
    CHECK(weave_hi <= 80.0f * WORLD_SCALE * 0.4f + 0.01f);  /* ...within its amplitude */
    /* Drawn positions in between ticks come from last tick's slot. */
    Vec2 now = formation_enemy_pos(&f, top), before = formation_enemy_prev_pos(&f, top);
    CHECK(SDL_fabsf(now.x - before.x) < 10.0f && now.x != before.x);

    /* Only sliding rows: the wave still descends (the invisible grid marches). */
    formation_spawn(&f, wave_set_get(&set, 2), 0.0f);
    float y0 = f.origin.y;
    for (int t = 0; t < GAME_TICK_RATE * 30; t++) formation_update(&f, GAME_TICK_DT, true);
    CHECK(f.origin.y > y0 + 1.0f);

    /* A weaving BOTTOM row: "how low are the invaders" follows its dips
     * (the landing rule and the music read it). */
    formation_spawn(&f, wave_set_get(&set, 3), 0.0f);
    bool dipped = false;
    for (int t = 0; t < GAME_TICK_RATE * 3; t++) {
        formation_update(&f, GAME_TICK_DT, false);   /* standing still: only the weave moves */
        float bottom = formation_enemy_pos(&f, &f.enemies[FORMATION_COLS]).y + tune.enemy_hit_h * 0.5f;
        CHECK(formation_lowest_y(&f) >= bottom - 0.01f);
        if (bottom > f.origin.y + f.enemies[FORMATION_COLS].local.y + tune.enemy_hit_h * 0.5f + 5.0f) dipped = true;
    }
    CHECK(dipped);
}

/* Balance check (M11): the demo bot plays every Classic formation wave on
 * Normal (infinite lives, so it sees every wave) and we count, per wave,
 * how long it took, how often it was hit and what dropped. A yardstick for
 * "challenging but not impossible": the bot is decent, not great. */

/* Finds the first living enemy of 'type' in the grid, or NULL. */
static Enemy *find_enemy(World *w, EnemyType type)
{
    for (int i = 0; i < FORMATION_MAX; i++) {
        Enemy *e = &w->formation.enemies[i];
        if (e->alive && e->type == type) return e;
    }
    return NULL;
}

static void test_new_enemies(void)
{
    static World w;   /* static: the World is big */
    Input in;
    memset(&in, 0, sizeof in);

    /* The Classic waves introduce one new type each. */
    CHECK(wave_set_get(&g_classic, 2)->cells[1][0] == ENEMY_DIVER);
    const WaveDef *far = wave_set_get(&g_classic, 100);   /* far past the list: still a real wave */
    CHECK(far != NULL && (far->kind == WAVE_BOSS || wave_enemy_count(far) > 0));

    /* Shielded: survives two hits (reported as damage), dies on the third. */
    start_game(&w, 5, DIFFICULTY_NORMAL);
    spawn_classic(&w, 3);   /* wave 3's layout: a Shielded row on top */
    skip_intro(&w, &in);
    w.dive_timer = 1000.0f;             /* keep the Divers home for this test */
    w.enemy_fire_timer = 1000.0f;
    Enemy *s = find_enemy(&w, ENEMY_SHIELDED);
    CHECK(s != NULL && s->hp == 3);
    if (s != NULL) {
        int alive = w.formation.alive_count;
        for (int hit = 1; hit <= 3; hit++) {
            shoot_at(&w, s);
            bool damaged = false, killed = false;
            for (int t = 0; t < 10 && !damaged && !killed; t++) {
                fake_input(&in, false, 0.0f);
                world_update(&w, &in, GAME_TICK_DT);
                for (int i = 0; i < w.events.count; i++) {
                    if (w.events.items[i].type == EVT_ENEMY_DAMAGED) damaged = true;
                    if (w.events.items[i].type == EVT_ENEMY_KILLED)  killed = true;
                }
            }
            CHECK(hit < 3 ? (damaged && s->alive) : (killed && !s->alive));
        }
        CHECK(w.formation.alive_count == alive - 1);
    }

    /* Splitter: dies into two Splitlings, which fall and fizzle at the ground. */
    start_game(&w, 6, DIFFICULTY_NORMAL);
    spawn_classic(&w, 5);     /* wave 5: Splitters (wave 4 is the first boss) */
    w.formation.base_speed = 0.0f;       /* hold still so the test is simple */
    skip_intro(&w, &in);
    w.dive_timer = 1000.0f;
    w.enemy_fire_timer = 1000.0f;
    w.player.invuln_timer = 1000.0f;     /* don't let a Splitling hit the player */
    Enemy *sp = find_enemy(&w, ENEMY_SPLITTER);
    CHECK(sp != NULL);
    if (sp != NULL) {
        int alive = w.formation.alive_count;
        shoot_at(&w, sp);
        int spawned = 0;
        for (int t = 0; t < 10 && spawned == 0; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            for (int i = 0; i < w.events.count; i++) {
                if (w.events.items[i].type == EVT_ENEMY_SPAWNED) spawned++;
            }
        }
        CHECK(spawned == 2);
        CHECK(w.formation.alive_count == alive + 1);   /* -1 Splitter, +2 Splitlings */
        run_ticks(&w, &in, GAME_TICK_RATE * 6);        /* they drift to the ground */
        CHECK(w.formation.alive_count == alive - 1);
    }

    /* Diver: leaves the formation, and comes back to its slot. */
    start_game(&w, 7, DIFFICULTY_NORMAL);
    spawn_classic(&w, 2);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.player.invuln_timer = 1000.0f;     /* the dive mustn't end in a collision */
    /* ...nor in a barrier (a Diver crashing into a wall is tested in
     * test_barriers). All-zero Barriers = no walls at all. */
    memset(&w.barriers, 0, sizeof w.barriers);
    Enemy *d = formation_launch_diver(&w.formation, &w.rng, 960.0f);
    CHECK(d != NULL && d->state == ENEMY_DIVING);
    w.dive_timer = 1000.0f;
    if (d != NULL) {
        CHECK(formation_diving_count(&w.formation) == 1);
        bool went_low = false;
        for (int t = 0; t < GAME_TICK_RATE * 10 && d->state != ENEMY_IN_FORMATION; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            if (d->pos.y > 900.0f) went_low = true;
        }
        CHECK(went_low);
        CHECK(d->alive && d->state == ENEMY_IN_FORMATION);   /* back home */
    }

    /* Gunner: fires spread / aimed shots (some with sideways speed). */
    start_game(&w, 8, DIFFICULTY_NORMAL);
    spawn_classic(&w, 7);     /* wave 7: Gunners in the top row */
    for (int i = FORMATION_COLS; i < FORMATION_MAX; i++) {
        formation_kill(&w.formation, &w.formation.enemies[i]);   /* only the Gunners left */
    }
    skip_intro(&w, &in);
    w.dive_timer = 1000.0f;
    w.player.invuln_timer = 1000.0f;
    bool angled = false;
    for (int t = 0; t < GAME_TICK_RATE * 10 && !angled; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *b = &w.enemy_bullets.items[i];
            if (b->alive && b->vel.x != 0.0f) angled = true;
        }
    }
    CHECK(angled);
}

/* The bot rarely gets past wave 2, so start sessions directly on later
 * layouts (every enemy type) and check the invariants and that every change
 * in the enemy count was reported by an event. */
static int g_bombs_dropped, g_blasts;   /* counted by test_late_waves */

static void test_late_waves(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    for (int wave = 2; wave <= 9; wave++) {
        start_game(&w, (Uint64)wave * 31, DIFFICULTY_HARD);
        w.wave = wave;
        spawn_classic(&w, wave);
        int divers_seen = 0;
        for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 60; t++) {
            int alive_before = w.formation.alive_count;
            bot_input(&in, t);
            world_update(&w, &in, GAME_TICK_DT);
            int delta = 0;
            bool restarted = false;
            for (int i = 0; i < w.events.count; i++) {
                EventType ty = w.events.items[i].type;
                if (ty == EVT_ENEMY_SPAWNED) delta++;
                if (ty == EVT_ENEMY_KILLED || ty == EVT_ENEMY_ESCAPED) delta--;
                if (ty == EVT_WAVE_STARTED) restarted = true;
                if (ty == EVT_ENEMY_DIVE) divers_seen++;
                if (ty == EVT_BOMB_DROPPED) g_bombs_dropped++;
                if (ty == EVT_BLAST) g_blasts++;
            }
            if (!restarted) CHECK(w.formation.alive_count - alive_before == delta);
            CHECK(w.formation.alive_count >= 0 && w.formation.alive_count <= FORMATION_CAPACITY);
            CHECK(w.events.dropped == 0);
            CHECK(w.lives >= 0);
        }
        if (wave <= 7) CHECK(divers_seen > 0);   /* every layout up to 7 has Divers */
    }
    /* Over 8 minutes of Hard, Divers must have bombed and things exploded. */
    CHECK(g_bombs_dropped > 0);
    CHECK(g_blasts > 0);
    printf("  late waves: %d bombs dropped, %d ground blasts\n", g_bombs_dropped, g_blasts);
}

/* M14 review: a Teleporter only jumps to a slot that is ON SCREEN. A
 * sliding row under a wider grid used to send it up to 900 units off. */
static void test_teleport_on_screen(void)
{
    static World w;
    static WaveSet set;
    CHECK(wave_set_parse(&set, "[wave 1]\nrow = HHHHHHHHHHHHHH\nrow = ..TTTTTTTTTT >>\nrow = HHHHHHHHHHHHHH\n"
                               "[wave 2]\nrow = R\n"));
    int worst_out = 0, jumps = 0;
    for (Uint64 seed = 1; seed <= 12; seed++) {
        GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = seed, .classic = &set };
        world_start(&w, &setup);
        Input in;
        memset(&in, 0, sizeof in);
        skip_intro(&w, &in);
        formation_finish_entry(&w.formation);
        /* Clear the right half of the grid rows so empty slots open up. */
        for (int i = 0; i < FORMATION_MAX; i++) {
            Enemy *e = &w.formation.enemies[i];
            if (e->alive && e->type == ENEMY_HEX && i % FORMATION_COLS >= 7) formation_kill(&w.formation, e);
        }
        for (int t = 0; t < GAME_TICK_RATE * 40; t++) {
            w.enemy_fire_timer = 1000.0f;
            w.dive_timer = 1000.0f;
            w.player.invuln_timer = 1000.0f;
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            jumps += w.formation.jumps;
            for (int i = 0; i < FORMATION_MAX; i++) {
                const Enemy *e = &w.formation.enemies[i];
                if (!e->alive || e->type != ENEMY_TELEPORTER || e->state != ENEMY_IN_FORMATION) continue;
                float x = formation_enemy_pos(&w.formation, e).x;
                if (x < 0.0f || x > (float)GAME_WIDTH) worst_out++;
            }
            if (w.phase != PHASE_PLAYING) break;
        }
    }
    printf("  teleports: %d jumps, %d ticks off screen\n", jumps, worst_out);
    CHECK(jumps > 10 && worst_out == 0);
}

int main(void)
{
    printf("test_enemies\n");
    if (!test_load_classic()) return 1;
    test_living_formations();
    test_fly_in();
    test_m11_enemies();
    test_new_enemies();
    test_late_waves();
    test_teleport_on_screen();
    return test_finish();
}
