/* =============================================================================
 * tests/test_stages.c: headless tests of the special parts of a run: bonus stages, wave events (meteors,
 * EMP, flare) and boss fights
 *
 * No window, no GPU: the World is driven by hand-made Input (test_common.h).
 * Run with:  ctest --test-dir build   (or the test target in CLion)
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/demo_bot.h"
#include "core/paths.h"
#include "test_common.h"
#include "game/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* Fires one player shot straight up from below 'target' and runs until it's
 * gone (hit something or flew off). */
static void shoot_up_at(World *w, Input *in, Vec2 target)
{
    Bullet *b = bullet_spawn(&w->player_bullets, vec2(target.x, target.y + 120.0f), vec2(0.0f, -1500.0f));
    for (int t = 0; t < 30 && b != NULL && b->alive; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* Finishes a boss off with one shot at its core and returns the
 * EVT_BOSS_DEFEATED event's "flawless" flag: 1 or 0, or -1 if the event
 * never came. Events only live for one tick, so every tick is checked. */
static int defeat_boss_flawless(World *w, Input *in)
{
    w->boss.hp = 1;
    Vec2 core = boss_core_pos(&w->boss);
    bullet_spawn(&w->player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
    for (int t = 0; t < 30; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
        for (int i = 0; i < w->events.count; i++) {
            if (w->events.items[i].type == EVT_BOSS_DEFEATED) return w->events.items[i].flawless ? 1 : 0;
        }
    }
    return -1;
}

/* Keeps the boss from attacking (for tests about something else). */
static void hold_boss_fire(World *w)
{
    w->boss.fire_timer = w->boss.spawn_timer = w->boss.bomb_timer = 1000.0f;
}

static void test_boss(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);

    /* Which Classic waves have a boss (4, 8, 12, and 16 after the loop). */
    for (int wave = 1; wave <= 20; wave++) {
        CHECK((wave_set_get(&g_classic, wave)->kind == WAVE_BOSS) == (wave % 4 == 0));
    }
    /* Splitters on wave 5, Gunners on wave 6 (in their second row; short
     * rows are centred since M11, so look along the row). */
    bool splitters = false, gunners = false;
    for (int c = 0; c < FORMATION_COLS; c++) {
        splitters = splitters || wave_set_get(&g_classic, 5)->cells[1][c] == ENEMY_SPLITTER;
        gunners   = gunners   || wave_set_get(&g_classic, 6)->cells[1][c] == ENEMY_GUNNER;
    }
    CHECK(splitters && gunners);

    /* Wave 4: no formation, a boss flying in, music cue event. */
    start_game(&w, 21, DIFFICULTY_NORMAL);
    world_cheat_skip_wave(&w);
    world_cheat_skip_wave(&w);
    CHECK(!boss_active(&w.boss));               /* wave 3: none */
    world_cheat_skip_wave(&w);
    CHECK(w.wave == 4);
    CHECK(w.boss.state == BOSS_ENTERING && w.boss.tier == 1);
    CHECK(w.formation.alive_count == 0);
    CHECK(saw_event(&w, EVT_BOSS_APPEARED, 1));
    skip_intro(&w, &in);
    CHECK(w.boss.state == BOSS_FIGHTING);       /* in place by the end of the intro */
    w.player.invuln_timer = 1000.0f;
    hold_boss_fire(&w);
    run_ticks(&w, &in, GAME_TICK_RATE);
    CHECK(w.wave == 4 && w.phase == PHASE_PLAYING);   /* no "wave cleared" while it lives */

    /* A core hit does the most damage; the hull hurts too, less the further
     * out. */
    int hp = w.boss.hp;
    events_clear(&w.events);
    shoot_up_at(&w, &in, boss_core_pos(&w.boss));
    CHECK(w.boss.hp == hp - tune.boss_core_damage);
    hp = w.boss.hp;
    shoot_up_at(&w, &in, vec2(w.boss.pos.x - 60.0f * WORLD_SCALE, w.boss.pos.y));   /* near the core */
    int near = hp - w.boss.hp;
    hp = w.boss.hp;
    shoot_up_at(&w, &in, vec2(w.boss.pos.x - 200.0f * WORLD_SCALE, w.boss.pos.y));  /* out on a wing (not the very
                                                                         tip: the boss drifts while the shot flies) */
    int far = hp - w.boss.hp;
    CHECK(near > far && far >= 1 && near < tune.boss_core_damage);
    hp = w.boss.hp;

    /* A turret can be destroyed, for points. */
    int score = w.score;
    bool turret_gone = false;
    for (int i = 0; i < 40 && w.boss.turret_hp[0] > 0; i++) {
        hold_boss_fire(&w);
        shoot_up_at(&w, &in, boss_turret_pos(&w.boss, 0));
        turret_gone = turret_gone || saw_event(&w, EVT_BOSS_TURRET_DESTROYED, 0);
    }
    CHECK(w.boss.turret_hp[0] == 0);
    CHECK(turret_gone);
    CHECK(w.score == score + tune.boss_turret_score);   /* Normal: x1 */
    CHECK(w.boss.hp == hp);                     /* turret hits don't touch the core */

    /* Phases follow the core's health. */
    w.boss.hp = (int)((float)w.boss.max_hp * 0.55f);
    bool phase2 = false;
    for (int t = 0; t < 3 && !phase2; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        phase2 = saw_event(&w, EVT_BOSS_PHASE, 2);
    }
    CHECK(phase2 && w.boss.phase == 2);

    /* Phase 3: the laser. It slides over the ship, warns, then fires: the
     * ship (under the second wall) is caught and the wall burns through. */
    w.boss.hp = (int)((float)w.boss.max_hp * 0.25f);
    w.player.pos.x = 768.0f;
    w.player.prev_pos = w.player.pos;
    w.player.invuln_timer = 0.0f;
    int lives = w.lives, walls = barriers_alive_count(&w.barriers);
    bool warned = false, fired = false, burned = false, lasered = false;
    for (int t = 0; t < 8 * GAME_TICK_RATE && !lasered; t++) {
        hold_boss_fire(&w);
        /* Stand where the warning line is (M15 review: the exact spot the
         * Warden locks onto depends on its timers, so a fixed x only worked
         * for today's numbers). The line is still over the second wall. */
        if (w.boss.laser == LASER_WARNING) w.player.pos.x = w.player.prev_pos.x = w.boss.laser_x;
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        warned  = warned  || saw_event(&w, EVT_BOSS_LASER_WARNING, 0);
        fired   = fired   || saw_event(&w, EVT_BOSS_LASER_FIRED, 0);
        lasered = saw_event(&w, EVT_PLAYER_HIT, 3);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BARRIER_BROKEN) burned = true;
        }
        if (fired && !warned) break;   /* must never fire without warning first */
    }
    CHECK(w.boss.phase == 3);
    if (!(warned && fired && lasered)) printf("  laser: warned %d fired %d hit %d, boss x %.0f laser x %.0f ship x %.0f\n",
                                             warned, fired, lasered, (double)w.boss.pos.x, (double)w.boss.laser_x, (double)w.player.pos.x);
    CHECK(warned && fired && lasered);
    CHECK(burned && barriers_alive_count(&w.barriers) < walls);
    CHECK(w.lives == lives - 1);

    /* Destroying the core: points, a death sequence, then the wave is
     * cleared and wave 5 brings a normal formation. */
    run_ticks(&w, &in, 3 * GAME_TICK_RATE);    /* respawn */
    w.player.invuln_timer = 1000.0f;
    for (int i = 0; i < FORMATION_CAPACITY; i++) {   /* no Splitlings left over */
        if (w.formation.enemies[i].alive) formation_kill(&w.formation, &w.formation.enemies[i]);
    }
    w.boss.hp = 1;
    score = w.score;
    hold_boss_fire(&w);
    bool defeated = false;
    for (int i = 0; i < 10 && !defeated; i++) {
        hold_boss_fire(&w);
        if (w.boss.laser != LASER_IDLE) { run_ticks(&w, &in, 10); continue; }   /* wait for the laser to finish */
        shoot_up_at(&w, &in, boss_core_pos(&w.boss));
        defeated = w.boss.state == BOSS_DYING || !boss_active(&w.boss);
    }
    CHECK(defeated);
    CHECK(w.score == score + tune.boss_kill_score);   /* x the tier: 1 */
    bool cleared = false, explosions = false;
    for (int t = 0; t < 4 * GAME_TICK_RATE && !cleared; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        explosions = explosions || saw_event(&w, EVT_BOSS_EXPLOSION, 0);
        cleared = saw_event(&w, EVT_WAVE_CLEARED, 0);
    }
    CHECK(explosions && cleared);
    /* M9: after a boss, the upgrade pick comes first; FIRE takes one. */
    CHECK(w.phase == PHASE_UPGRADE && w.offer_count == UPGRADE_OFFER);
    for (int t = 0; t < 2 * GAME_TICK_RATE && w.phase == PHASE_UPGRADE; t++) {
        fake_input(&in, (t % 2) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    /* M11: then the bonus stage; left alone, its flights cross and go, and wave 5 follows. */
    CHECK(w.phase == PHASE_BONUS && w.bonus.number == 1 && !boss_active(&w.boss));
    CHECK(w.formation.alive_count == BONUS_GROUPS * BONUS_GROUP_SIZE);
    for (int t = 0; t < 40 * GAME_TICK_RATE && w.phase != PHASE_WAVE_INTRO; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.wave == 5 && !boss_active(&w.boss));
    CHECK(w.formation.alive_count == wave_enemy_count(&w.wave_def));

    /* EVT_BOSS_DEFEATED says whether a life was lost in the boss wave (for
     * the "UNBROKEN" achievement). */
    go_to_first_boss(&w, &in, DIFFICULTY_NORMAL, 24);
    w.player.invuln_timer = 1000.0f;
    hold_boss_fire(&w);
    CHECK(defeat_boss_flawless(&w, &in) == 1);
    go_to_first_boss(&w, &in, DIFFICULTY_NORMAL, 24);
    w.player.invuln_timer = 1000.0f;
    hold_boss_fire(&w);
    w.wave_life_lost = true;
    CHECK(defeat_boss_flawless(&w, &in) == 0);

    /* Health grows with each boss and with the difficulty. */
    start_game(&w, 22, DIFFICULTY_NORMAL);
    for (int i = 0; i < 7; i++) world_cheat_skip_wave(&w);
    CHECK(w.wave == 8 && w.boss.tier == 2);
    int tier2 = w.boss.max_hp;
    int prev = 0;
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        go_to_first_boss(&w, &in, (Difficulty)d, 23);
        CHECK(w.boss.max_hp > prev);
        prev = w.boss.max_hp;
        if (d == DIFFICULTY_NORMAL) CHECK(tier2 > w.boss.max_hp);
    }

    /* A long fight on Insane with the bot: events must still match what
     * happens (Splitlings in and out), nothing dropped, health in range. */
    go_to_first_boss(&w, &in, DIFFICULTY_INSANE, 24);
    world_cheat_set_infinite_lives(&w, true);
    int lasers = 0, volleys = 0;
    for (Uint64 t = 0; t < (Uint64)GAME_TICK_RATE * 90; t++) {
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
            if (ty == EVT_BOSS_LASER_FIRED) lasers++;
            if (ty == EVT_ENEMY_FIRED && w.events.items[i].value == ENEMY_TYPE_COUNT) volleys++;
        }
        if (!restarted) CHECK(w.formation.alive_count - alive_before == delta);
        CHECK(w.events.dropped == 0);
        CHECK(w.boss.hp >= 0 && w.boss.hp <= w.boss.max_hp);
        /* The FIRST boss never shoots far sideways: within 25 degrees of
         * straight down plus one fan step (tan(0.44 + 0.12) = 0.63). */
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *eb = &w.enemy_bullets.items[i];
            if (eb->alive) CHECK(SDL_fabsf(eb->vel.x) <= 0.64f * eb->vel.y);
        }
        /* The barrels obey the same limit (they show where it can shoot). */
        for (int i = 0; i < BOSS_PARTS; i++) CHECK(SDL_fabsf(w.boss.turret_aim[i]) <= 0.44f + 1e-4f);
        if (w.boss.hp < w.boss.max_hp / 4) w.boss.hp = w.boss.max_hp / 4 + 1;   /* keep it alive in phase 3 */
        if (t == (Uint64)GAME_TICK_RATE * 5) w.boss.hp = w.boss.max_hp / 4 + 1; /* jump to phase 3 */
    }
    CHECK(volleys > 10);
    CHECK(lasers > 0);
    printf("  boss: %d volleys, %d lasers in 90 s on Insane\n", volleys, lasers);

    /* The third Warden (tier 3) keeps the full pattern: with the ship far to
     * the side, it does shoot well sideways (more than 45 degrees). Classic
     * has other bosses on waves 8 and 12 now, so this uses its own list:
     * a Warden on every 4th wave. */
    static WaveSet wardens;
    CHECK(wave_set_parse(&wardens,
        "[wave 1]\nrow = R\n[wave 2]\nrow = R\n[wave 3]\nrow = R\n[wave 4]\nboss = warden\n"
        "[loop]\nfrom = 1\n"));
    GameSetup three = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 25, .classic = &wardens };
    world_start(&w, &three);
    for (int i = 0; i < 11; i++) world_cheat_skip_wave(&w);
    skip_intro(&w, &in);
    CHECK(w.wave == 12 && w.boss.tier == 3);
    w.player.invuln_timer = 1000.0f;
    float widest = 0.0f;
    for (int t = 0; t < 6 * GAME_TICK_RATE; t++) {
        w.player.pos.x = (w.boss.pos.x > 960.0f) ? 100.0f : 1820.0f;   /* stay far to the side */
        w.player.prev_pos = w.player.pos;
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *eb = &w.enemy_bullets.items[i];
            if (eb->alive && eb->vel.y > 0.0f) widest = SDL_max(widest, SDL_fabsf(eb->vel.x) / eb->vel.y);
        }
    }
    CHECK(widest > 1.0f);

    /* The barrels follow the player: ship far left -> both swing left
     * (negative angle) within a second or two; far right -> right. */
    for (int side = -1; side <= 1; side += 2) {
        for (int t = 0; t < 2 * GAME_TICK_RATE; t++) {
            w.player.pos.x = w.boss.pos.x + (float)side * 700.0f;
            w.player.prev_pos = w.player.pos;
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
        }
        for (int i = 0; i < BOSS_PARTS; i++) CHECK((float)side * w.boss.turret_aim[i] > 0.5f);
    }
}

/* M11 stage 5: the bonus stage after a boss. */
static void test_bonus_stage(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);

    /* Left alone: the flights cross and leave, nothing shoots, nothing
     * hurts, no walls in the way; then the score card and the next wave. */
    reach_bonus(&w, &in, 31);
    CHECK(w.phase == PHASE_BONUS && w.bonus.number == 1);
    CHECK(w.slowmo_time == 0.0f);
    CHECK(w.formation.alive_count == BONUS_GROUPS * BONUS_GROUP_SIZE);
    CHECK(barriers_alive_count(&w.barriers) == 0);
    w.player.invuln_timer = 0.0f;
    int  lives = w.lives, escaped = 0, ended = -1, seen_max = 0;
    bool quiet = true, high = true, perfect_flag = true, wave_started = false;
    int  t = 0;
    for (; t < 40 * GAME_TICK_RATE && w.phase != PHASE_WAVE_INTRO; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (bullet_pool_count(&w.enemy_bullets) > 0) quiet = false;
        int on_screen = 0;
        for (int i = 0; i < FORMATION_CAPACITY; i++) {
            const Enemy *e = &w.formation.enemies[i];
            if (!e->alive || formation_enemy_waiting(e)) continue;
            on_screen++;
            if (e->pos.y > 690.0f) high = false;
        }
        seen_max = SDL_max(seen_max, on_screen);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *ev = &w.events.items[i];
            if (ev->type == EVT_ENEMY_ESCAPED) escaped++;
            if (ev->type == EVT_BONUS_ENDED) { ended = ev->value; perfect_flag = ev->perfect; }
            if (ev->type == EVT_WAVE_STARTED) wave_started = true;
        }
    }
    CHECK(quiet && high);
    CHECK(w.lives == lives);
    CHECK(escaped == BONUS_GROUPS * BONUS_GROUP_SIZE);
    CHECK(ended == 0 && !perfect_flag);
    CHECK(seen_max > 0 && seen_max <= 2 * BONUS_GROUP_SIZE);   /* a flight or two at a time, not all at once */
    CHECK(t < 30 * GAME_TICK_RATE);                             /* the whole stage: well under half a minute */
    CHECK(wave_started && w.phase == PHASE_WAVE_INTRO && w.wave == 5);
    CHECK(barriers_alive_count(&w.barriers) > 0);               /* the walls are back */

    /* Every flyer shot down: 100 each, 1000 a flight, 10000 for the lot,
     * no combo and no capsules. */
    reach_bonus(&w, &in, 32);
    int score = w.score, groups = 0;
    bool perfect = false, combo_up = false, dropped = false, killed = false;
    for (t = 0; t < 40 * GAME_TICK_RATE && w.phase == PHASE_BONUS; t++) {
        for (int i = 0; i < FORMATION_CAPACITY; i++) {
            const Enemy *e = &w.formation.enemies[i];
            /* A shot just under each flyer that has come on screen. */
            if (e->alive && !formation_enemy_waiting(e) && e->pos.y > 20.0f && e->pos.x > 20.0f &&
                e->pos.x < (float)GAME_WIDTH - 20.0f && bullet_pool_count(&w.player_bullets) < 40) {
                bullet_spawn(&w.player_bullets, vec2(e->pos.x, e->pos.y + 6.0f), vec2(0.0f, -10.0f));
            }
        }
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BONUS_GROUP) groups++;
            if (w.events.items[i].type == EVT_BONUS_ENDED) perfect = w.events.items[i].perfect;
            if (w.events.items[i].type == EVT_COMBO_CHANGED && w.events.items[i].value > 1) combo_up = true;
            if (w.events.items[i].type == EVT_PICKUP_DROPPED) dropped = true;
            if (w.events.items[i].type == EVT_ENEMY_KILLED) killed = true;
        }
    }
    CHECK(w.phase == PHASE_BONUS_RESULT && w.bonus.perfect && perfect);
    CHECK(w.bonus.hits == BONUS_GROUPS * BONUS_GROUP_SIZE && groups == BONUS_GROUPS);
    CHECK(w.score - score == 40 * tune.bonus_hit_points + 5 * tune.bonus_group_points + tune.bonus_perfect_points);   /* Normal: x1 */
    CHECK(!combo_up && !dropped);
    CHECK(!killed);   /* bonus hits aren't kills (stats, per-type achievements) */

    /* The demo bot plays one: it should hit a fair share. */
    reach_bonus(&w, &in, 33);
    DemoBot bot;
    demo_bot_init(&bot, 33);
    for (t = 0; t < 40 * GAME_TICK_RATE && w.phase == PHASE_BONUS; t++) {
        demo_bot_update(&bot, &w, &in);
        world_update(&w, &in, GAME_TICK_DT);
    }
    printf("  bonus stage: the bot hit %d of %d\n", w.bonus.hits, BONUS_GROUPS * BONUS_GROUP_SIZE);
    CHECK(w.bonus.hits >= 10);

    /* Later bonus stages fly faster. */
    static Formation f;
    Rng rng;
    rng_seed(&rng, 5, 5);
    formation_bonus(&f, 1, &rng);
    float first = f.enemies[0].enter_time;
    formation_bonus(&f, 4, &rng);
    CHECK(f.enemies[0].enter_time < first);
}

/* Runs until the event is ACTIVE (it was set to start at once). */
static void to_event(World *w, Input *in)
{
    for (int t = 0; t < 10 * GAME_TICK_RATE && w->wevent.stage != WEV_ACTIVE; t++) {
        fake_input(in, false, 0.0f);
        world_update(w, in, GAME_TICK_DT);
    }
}

/* M11 stage 6: wave events (meteor showers, EMPs, solar flares). */
static void test_wave_events(void)
{
    static WaveSet set;
    CHECK(wave_set_parse(&set,
        "[wave 1]\nevent = meteors\nrow = RRRR\n"
        "[wave 2]\nevent = quake\nrow = RRRR\n"));
    CHECK(wave_set_get(&set, 1)->event == WEVENT_METEORS);
    CHECK(wave_set_get(&set, 2)->event == WEVENT_NONE);   /* an unknown word is ignored */
    CHECK(wave_event_from_key("FLARE") == WEVENT_FLARE && wave_event_from_key("x") == WEVENT_COUNT);
    CHECK(wave_set_get(&g_classic, 13)->event == WEVENT_METEORS && wave_set_get(&g_classic, 14)->event == WEVENT_EMP &&
          wave_set_get(&g_classic, 15)->event == WEVENT_FLARE);

    /* The timeline: waiting, a warning, the event, done. */
    static WaveEvent ev;
    Rng rng;
    rng_seed(&rng, 3, 3);
    wave_event_reset(&ev, WEVENT_METEORS, 1.0f);
    int warn_tick = -1, active_tick = -1, done_tick = -1, most = 0, spawned = 0;
    for (int t = 0; t < 20 * GAME_TICK_RATE; t++) {
        int before = wave_event_meteor_count(&ev);
        int entered = wave_event_update(&ev, GAME_TICK_DT, 1.0f, WORLD_GROUND_Y, &rng);
        if (wave_event_meteor_count(&ev) > before) spawned += wave_event_meteor_count(&ev) - before;
        if (entered == WEV_WARNING) warn_tick = t;
        if (entered == WEV_ACTIVE) active_tick = t;
        if (entered == WEV_DONE) done_tick = t;
        most = SDL_max(most, wave_event_meteor_count(&ev));
    }
    CHECK(warn_tick >= GAME_TICK_RATE - 1 && warn_tick <= GAME_TICK_RATE + 1);
    CHECK(active_tick - warn_tick >= (int)(tune.wevent_warning_time * (float)GAME_TICK_RATE) - 1);   /* a fair warning */
    CHECK(done_tick > active_tick && spawned >= 12 && most >= 3);
    CHECK(wave_event_meteor_count(&ev) == 0);   /* all landed by the end */
    wave_event_reset(&ev, WEVENT_NONE, 0.0f);
    CHECK(ev.stage == WEV_DONE);

    static World w;
    Input in;
    memset(&in, 0, sizeof in);

    /* Meteors: one above the ship kills it (cause 2); a big one takes two
     * shots and pays; one landing on a wall blows a hole in it. */
    start_game(&w, 71, DIFFICULTY_NORMAL);
    to_playing(&w, &in);
    w.enemy_fire_timer = 1e9f;
    w.dive_timer = 1e9f;
    w.player.invuln_timer = 0.0f;
    Meteor *m = &w.wevent.meteors[0];
    *m = (Meteor){ .alive = true, .pos = vec2(w.player.pos.x, w.player.pos.y - 120.0f), .vel = vec2(0.0f, 300.0f),
                   .radius = 20.0f * WORLD_SCALE, .hp = 1 };
    m->prev_pos = m->pos;
    Meteor *far = &w.wevent.meteors[1];   /* a second one, far off: the death must clear it too */
    *far = (Meteor){ .alive = true, .pos = vec2(200.0f, 100.0f), .vel = vec2(0.0f, 10.0f), .radius = 20.0f * WORLD_SCALE, .hp = 1 };
    far->prev_pos = far->pos;
    int lives = w.lives;
    bool hit = false;
    for (int t = 0; t < GAME_TICK_RATE && !hit; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        hit = saw_event(&w, EVT_PLAYER_HIT, 2);
    }
    CHECK(hit && w.lives == lives - 1);
    CHECK(wave_event_meteor_count(&w.wevent) == 0);   /* a death clears the sky... */
    CHECK(w.wevent.stage == WEV_DONE);                /* ...and ends the event for that life */

    start_game(&w, 72, DIFFICULTY_NORMAL);
    to_playing(&w, &in);
    w.enemy_fire_timer = 1e9f;
    w.dive_timer = 1e9f;
    m = &w.wevent.meteors[0];
    *m = (Meteor){ .alive = true, .pos = vec2(300.0f, 400.0f), .vel = vec2(0.0f, 0.0f), .radius = 30.0f * WORLD_SCALE, .hp = 2 };
    m->prev_pos = m->pos;
    int score = w.score;
    shoot_up_at(&w, &in, m->pos);
    CHECK(m->alive && m->hp == 1);
    shoot_up_at(&w, &in, m->pos);
    CHECK(!m->alive && w.score == score + tune.meteor_big_score);
    int segments = barriers_alive_count(&w.barriers);
    const BarrierSegment *seg = &w.barriers.segments[1][3];
    *m = (Meteor){ .alive = true, .pos = vec2(seg->pos.x, seg->pos.y - 200.0f), .vel = vec2(0.0f, 300.0f),
                   .radius = 30.0f * WORLD_SCALE, .hp = 2 };
    m->prev_pos = m->pos;
    for (int t = 0; t < GAME_TICK_RATE && m->alive; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(!m->alive && barriers_alive_count(&w.barriers) < segments);

    /* EMP: the formation freezes and holds fire, shields drop, and the
     * ship's power-up weapon goes; afterwards everything moves again. */
    start_game(&w, 73, DIFFICULTY_NORMAL);
    while (w.wave < 3) world_cheat_skip_wave(&w);   /* Classic wave 3 has Shielded */
    to_playing(&w, &in);
    w.player.invuln_timer = 1e9f;
    player_give_weapon(&w.player, WEAPON_SPREAD);
    wave_event_reset(&w.wevent, WEVENT_EMP, 0.05f);
    to_event(&w, &in);
    CHECK(wave_event_active(&w.wevent, WEVENT_EMP));
    bool shields_down = true;
    for (int k = 0; k < FORMATION_MAX; k++) {
        const Enemy *e = &w.formation.enemies[k];
        if (e->alive && e->type == ENEMY_SHIELDED && e->hp > 1) shields_down = false;
    }
    CHECK(shields_down);
    /* A diver that set off is frozen in place too, not sent home. */
    Enemy *diver = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);
    Vec2 diver_at = diver != NULL ? diver->pos : vec2(0.0f, 0.0f);
    bullet_pool_clear(&w.enemy_bullets);
    w.enemy_fire_timer = 0.0f;
    w.dive_timer = 0.0f;
    Vec2 origin = w.formation.origin;
    bool frozen = true, silent = true;
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (w.formation.origin.x != origin.x || w.formation.origin.y != origin.y) frozen = false;
        if (bullet_pool_count(&w.enemy_bullets) > 0) silent = false;
    }
    CHECK(frozen && silent);
    CHECK(diver != NULL && diver->state == ENEMY_DIVING && diver->pos.x == diver_at.x && diver->pos.y == diver_at.y);
    CHECK(w.player.weapon == WEAPON_BASIC);
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(!wave_event_active(&w.wevent, WEVENT_EMP));
    CHECK(w.formation.origin.x != origin.x || w.formation.origin.y != origin.y);
    CHECK(!w.formation.frozen);

    /* Solar flare: in a wall's shade the gun is fine; out in the open it
     * jams. Either way the band hurts the formation. */
    for (int open = 0; open < 2; open++) {
        start_game(&w, 74, DIFFICULTY_NORMAL);
        to_playing(&w, &in);
        w.enemy_fire_timer = 1e9f;
        w.dive_timer = 1e9f;
        w.player.invuln_timer = 1e9f;
        /* Under the middle of wall 1, or halfway between walls 1 and 2. */
        float x = open ? (w.barriers.segments[1][3].pos.x + w.barriers.segments[2][3].pos.x) * 0.5f
                       : w.barriers.segments[1][3].pos.x;
        w.player.pos.x = w.player.prev_pos.x = x;
        CHECK(barriers_cover_x(&w.barriers, x) == !open);
        int alive = w.formation.alive_count;
        player_give_weapon(&w.player, WEAPON_RAPID);
        wave_event_reset(&w.wevent, WEVENT_FLARE, 0.05f);
        to_event(&w, &in);
        float weapon_time = w.player.weapon_time;
        bool ended = false;
        bool overheated = false, fired = false;
        for (int t = 0; t < 4 * GAME_TICK_RATE; t++) {
            fake_input(&in, open && (t % 2) == 0, 0.0f);   /* (under a wall it would shoot its own cover away) */
            world_update(&w, &in, GAME_TICK_DT);
            overheated = overheated || saw_event(&w, EVT_SHIP_OVERHEATED, 0);
            ended = ended || saw_event(&w, EVT_WAVE_EVENT_ENDED, WEVENT_FLARE);
            if (overheated && w.overheat > 0.0f && saw_event(&w, EVT_SHOT_FIRED, 0)) fired = true;
        }
        CHECK(overheated == (open == 1));
        CHECK(!fired);                          /* a jammed gun never fires... */
        CHECK(w.player.weapon == WEAPON_BASIC || w.player.weapon_time < weapon_time - 3.0f);   /* ...but its power-up clock runs */
        CHECK(ended);                           /* lived through it */
        CHECK(w.formation.alive_count < alive);            /* the band burned some of them... */
        CHECK(w.formation.alive_count > alive / 2);        /* ...but nowhere near all */
        CHECK(w.wave == 1);
    }
}

/* M14 review: every meteor shower drops all METEOR_COUNT rocks (a run of
 * long random gaps used to outlast the shower). */
static void test_meteor_count(void)
{
    for (Uint64 seed = 1; seed <= 300; seed++) {
        WaveEvent ev;
        Rng rng;
        rng_seed(&rng, seed, 3);
        wave_event_reset(&ev, WEVENT_METEORS, 0.1f);
        int spawned = 0;
        for (int t = 0; t < GAME_TICK_RATE * 40 && ev.stage != WEV_DONE; t++) {
            bool was_alive[METEOR_MAX];
            for (int i = 0; i < METEOR_MAX; i++) was_alive[i] = ev.meteors[i].alive;
            wave_event_update(&ev, GAME_TICK_DT, 400.0f, WORLD_GROUND_Y, &rng);
            for (int i = 0; i < METEOR_MAX; i++) spawned += (ev.meteors[i].alive && !was_alive[i]) ? 1 : 0;
        }
        CHECK(spawned == tune.meteor_count);
    }
}

int main(void)
{
    printf("test_stages\n");
    if (!test_load_classic()) return 1;
    test_bonus_stage();
    test_wave_events();
    test_boss();
    test_meteor_count();
    return test_finish();
}
