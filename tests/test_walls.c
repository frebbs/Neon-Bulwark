/* =============================================================================
 * tests/test_walls.c: headless tests of the walls: hits and blasts, restarts, tiers, layouts, sliding,
 * and the hazards that land on them (bombs, mines, missiles)
 *
 * No window, no GPU: the World is driven by hand-made Input (test_common.h).
 * Run with:  ctest --test-dir build   (or the test target in CLion)
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "core/paths.h"
#include "common.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* Bombs and blasts: a blast catches a ship inside its ring (and not one far
 * away), bombs blow up on the ground, a shot bomb bursts harmlessly, a
 * landing Splitling explodes, and the sizes follow the difficulty. */
static void test_hazards(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    const Color white = { 1.0f, 1.0f, 1.0f, 1.0f };

    /* A blast just beside the ship kills it, reported as cause 2. */
    start_game(&w, 5, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.player.invuln_timer = 0.0f;
    int lives = w.lives;
    hazards_add_blast(&w.hazards, vec2(w.player.pos.x + 40.0f, w.player.pos.y + 30.0f), 85.0f, white);
    bool hit = false;
    for (int t = 0; t < 30 && !hit; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        hit = saw_event(&w, EVT_PLAYER_HIT, 2);
    }
    CHECK(hit);
    CHECK(w.lives == lives - 1);

    /* A blast far away never reaches the ship. */
    start_game(&w, 5, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    hazards_add_blast(&w.hazards, vec2(w.player.pos.x + 400.0f, w.player.pos.y + 30.0f), 85.0f, white);
    for (int t = 0; t < 60; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        CHECK(!saw_event(&w, EVT_PLAYER_HIT, 2));
    }
    CHECK(hazards_blast_count(&w.hazards) == 0);   /* it faded away */

    /* A bomb far from the ship lands and goes off (value 1), harmlessly. */
    start_game(&w, 6, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    /* 576 = the gap between the first two barriers (at 384 and 768), and
     * far from the ship, which starts in the middle (960). */
    const float far_x = 576.0f;
    hazards_drop_bomb(&w.hazards, vec2(far_x, 600.0f), vec2(0.0f, 100.0f), 520.0f);
    bool blast = false;
    for (int t = 0; t < 3 * GAME_TICK_RATE && !blast; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        blast = saw_event(&w, EVT_BLAST, 1);
        CHECK(!saw_event(&w, EVT_PLAYER_HIT, 2));
    }
    CHECK(blast);
    CHECK(hazards_bomb_count(&w.hazards) == 0);

    /* A bomb hanging above the ship is shot down: EVT_BOMB_SHOT, no blast.
     * The invaders hold fire, so no enemy shot can cause a real SHOT_CLASH. */
    start_game(&w, 7, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    shots2d_clear(&w.enemy_bullets);
    hazards_drop_bomb(&w.hazards, vec2(w.player.pos.x, 700.0f), vec2(0.0f, 0.0f), 1.0f);
    bool clash = false, bomb_blast = false;
    for (int t = 0; t < GAME_TICK_RATE && !clash; t++) {
        fake_input(&in, t == 0, 0.0f);   /* one press on the first tick */
        world_update(&w, &in, GAME_TICK_DT);
        clash = saw_event(&w, EVT_BOMB_SHOT, 0);
        CHECK(!saw_event(&w, EVT_SHOT_CLASH, 0));   /* a bomb is not an enemy SHOT (Bullet Ballet) */
        bomb_blast = bomb_blast || saw_event(&w, EVT_BLAST, 1);
    }
    CHECK(clash);
    CHECK(!bomb_blast);
    CHECK(hazards_bomb_count(&w.hazards) == 0);

    /* A Splitling that reaches the ground explodes (EVT_BLAST value 0) in the
     * same tick as it escapes. */
    start_game(&w, 8, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    Enemy *parts[2];
    CHECK(formation_split(&w.formation, vec2(far_x, w.player.pos.y - 150.0f), parts) == 2);
    bool landed = false;
    for (int t = 0; t < 3 * GAME_TICK_RATE && !landed; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (saw_event(&w, EVT_ENEMY_ESCAPED, ENEMY_SPLITLING)) {
            landed = true;
            CHECK(saw_event(&w, EVT_BLAST, 0));
            CHECK(hazards_blast_count(&w.hazards) >= 1);
        }
    }
    CHECK(landed);

    /* Blast pool full: a landing Splitling makes no blast at all, so no
     * blast event (no sound, no flash) either. It still leaves play. */
    start_game(&w, 9, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    for (int i = 0; i < BLAST_MAX; i++) {
        CHECK(hazards_add_blast(&w.hazards, vec2(60.0f, w.player.pos.y + 60.0f), 5.0f, white) != NULL);
    }
    CHECK(hazards_add_blast(&w.hazards, vec2(60.0f, 0.0f), 5.0f, white) == NULL);
    CHECK(formation_split(&w.formation, vec2(576.0f, w.player.pos.y + 45.0f), parts) == 2);
    bool escaped = false, phantom = false;
    for (int t = 0; t < 10; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        escaped = escaped || saw_event(&w, EVT_ENEMY_ESCAPED, ENEMY_SPLITLING);
        phantom = phantom || saw_event(&w, EVT_BLAST, 0);
    }
    CHECK(escaped);
    CHECK(!phantom);

    /* Invasion game over: a bomb in the air must not hang frozen behind
     * the GAME OVER banner. */
    start_game(&w, 10, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    hazards_drop_bomb(&w.hazards, vec2(576.0f, 300.0f), vec2(0.0f, 50.0f), 100.0f);
    hazards_add_blast(&w.hazards, vec2(1500.0f, 1030.0f), 50.0f, white);
    /* Bullets in flight too: they must not freeze behind the banner either. */
    bullet_spawn(&w.enemy_bullets, vec2(1500.0f, 400.0f), vec2(0.0f, 300.0f));
    bullet_spawn(&w.player_bullets, vec2(200.0f, 600.0f), vec2(0.0f, -1500.0f));
    /* March them onto the player's row. Bounded: if the formation had no
     * enemies in the grid, formation_lowest_y would never get there. */
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) {
        w.formation.origin.y += 10.0f;
    }
    CHECK(formation_lowest_y(&w.formation) >= w.player.pos.y);
    w.formation.prev_origin = w.formation.origin;
    w.lives = 1;   /* a landing costs a life: on the last one it ends the game */
    for (int t = 0; t < 4 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_GAME_OVER);
    CHECK(shots2d_count(&w.enemy_bullets) == 0);
    CHECK(shots2d_count(&w.player_bullets) == 0);
    CHECK(hazards_bomb_count(&w.hazards) == 0);
    CHECK(hazards_blast_count(&w.hazards) == 0);

    /* Harder levels: bigger blasts, at least as many bombs per dive. */
    for (int d = 1; d < DIFFICULTY_COUNT; d++) {
        CHECK(bulwark_difficulty((Difficulty)d)->blast_radius > bulwark_difficulty((Difficulty)(d - 1))->blast_radius);
        CHECK(bulwark_difficulty((Difficulty)d)->diver_bombs >= bulwark_difficulty((Difficulty)(d - 1))->diver_bombs);
    }
}

/* Barriers: the right shape, shots from both sides chip segments, a
 * segment breaks after max_hp hits, a bomb blows a chunk out (no ground
 * blast), falling Splitlings erase what they touch, and a new wave rebuilds
 * the walls. */
static void test_barriers(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 11, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    const int fresh = 4 * (8 + 12 + 14 + 14 + 8 + 6);   /* the ARCH rows in barrier.c, x 4 walls (Grid tier) */
    CHECK(cellwall_alive_count(&w.barriers.cw) == fresh);
    CHECK(w.barriers.cw.max_hp == bulwark_difficulty(DIFFICULTY_NORMAL)->barrier_hp);

    /* Stand under the first wall (x 384) and keep shooting: each shot hits
     * it, and after max_hp hits a segment breaks. The invaders hold their
     * fire and dives, so the player's shots are the only thing hitting it. */
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    shots2d_clear(&w.enemy_bullets);
    w.player.pos.x = 384.0f;
    w.player.prev_pos = w.player.pos;
    int hits = 0, broken = 0;
    for (int t = 0; t < 4 * GAME_TICK_RATE && broken == 0; t++) {
        fake_input(&in, (t % 15) == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        if (saw_event(&w, EVT_BARRIER_HIT, 0)) hits++;
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_BARRIER_BROKEN) broken += w.events.items[i].value;
        }
        if (w.phase != PHASE_PLAYING) break;   /* shot by an invader: stop here */
    }
    CHECK(broken == 1);
    CHECK(hits == w.barriers.cw.max_hp);
    CHECK(cellwall_alive_count(&w.barriers.cw) == fresh - 1);

    /* An enemy shot from above hits the second wall (x 768). */
    start_game(&w, 12, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    shots2d_clear(&w.enemy_bullets);
    bullet_spawn(&w.enemy_bullets, vec2(768.0f, 700.0f), vec2(0.0f, 600.0f));
    bool enemy_hit = false;
    for (int t = 0; t < GAME_TICK_RATE && !enemy_hit; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        enemy_hit = saw_event(&w, EVT_BARRIER_HIT, 1);
    }
    CHECK(enemy_hit);

    /* A bomb onto the third wall (x 1152) blows out several segments, and
     * no ground blast follows. */
    hazards_drop_bomb(&w.hazards, vec2(1152.0f, 740.0f), vec2(0.0f, 200.0f), 520.0f);
    int before = cellwall_alive_count(&w.barriers.cw);
    bool chunk = false, blast = false;
    for (int t = 0; t < 2 * GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_BARRIER_BROKEN && e->value >= 2) chunk = true;
            if (e->type == EVT_BLAST && e->value == 1) blast = true;
        }
    }
    CHECK(chunk);
    CHECK(!blast);
    CHECK(cellwall_alive_count(&w.barriers.cw) <= before - 2);
    CHECK(hazards_bomb_count(&w.hazards) == 0);

    /* Splitlings falling onto the fourth wall (x 1536) crash: they take
     * segments out but are destroyed, for no points. */
    Enemy *parts[2];
    CHECK(formation_split(&w.formation, vec2(1536.0f, 770.0f), parts) == 2);
    before = cellwall_alive_count(&w.barriers.cw);
    int score = w.score, crashed = 0, escaped = 0, killed = 0;
    for (int t = 0; t < GAME_TICK_RATE / 2; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            const GameEvent *e = &w.events.items[i];
            if (e->type == EVT_ENEMY_CRASHED && e->value == ENEMY_SPLITLING) crashed++;
            if (e->type == EVT_ENEMY_ESCAPED && e->value == ENEMY_SPLITLING) escaped++;
            if (e->type == EVT_ENEMY_KILLED) killed++;
        }
    }
    CHECK(crashed == 2);
    CHECK(escaped == 2);    /* gone from play... */
    CHECK(killed == 0);     /* ...but NOT a kill (achievements never see one) */
    CHECK(!parts[0]->alive && !parts[1]->alive);
    CHECK(cellwall_alive_count(&w.barriers.cw) < before);
    CHECK(w.score == score);

    /* A diving Diver that flies into a wall crashes too, but isn't destroyed:
     * it goes back to its slot, so crashing can't thin out the wave. */
    spawn_classic(&w, 2);    /* wave 2's layout has Divers */
    Enemy *diver = formation_launch_diver(&w.formation, &w.rng, 384.0f);
    if (diver != NULL) {
        /* Put it just above the first wall (x 384), falling. */
        diver->pos = diver->prev_pos = vec2(384.0f, 740.0f);
        diver->vel = vec2(0.0f, 300.0f);
        diver->target_x = 384.0f;
        before = cellwall_alive_count(&w.barriers.cw);
        score = w.score;
        int alive = w.formation.alive_count;
        bool diver_crashed = false, diver_killed = false;
        for (int t = 0; t < GAME_TICK_RATE / 2 && !diver_crashed; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            diver_crashed = saw_event(&w, EVT_ENEMY_CRASHED, ENEMY_DIVER);
            diver_killed  = diver_killed || saw_event(&w, EVT_ENEMY_KILLED, ENEMY_DIVER);
        }
        CHECK(diver_crashed);
        CHECK(!diver_killed);
        CHECK(diver->alive && diver->state == ENEMY_RETURNING);
        CHECK(diver->pos.y < 0.0f);                    /* reappeared above the screen */
        CHECK(w.formation.alive_count == alive);       /* the wave lost nobody */
        /* ...and it really does get home. */
        for (int t = 0; t < 5 * GAME_TICK_RATE && diver->state != ENEMY_IN_FORMATION; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
        }
        CHECK(diver->alive && diver->state == ENEMY_IN_FORMATION);
        CHECK(cellwall_alive_count(&w.barriers.cw) < before);
        CHECK(w.score == score);
    }
    CHECK(diver != NULL);

    /* The next wave brings fresh walls. */
    world_cheat_skip_wave(&w);
    CHECK(cellwall_alive_count(&w.barriers.cw) == fresh);

    /* PROTECTION: an enemy shot falling straight at the ship is stopped by
     * the wall in between. The ship is unhurt and the shot is gone. */
    start_game(&w, 13, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    shots2d_clear(&w.enemy_bullets);
    w.player.pos.x = 768.0f;                  /* under the second wall */
    w.player.prev_pos = w.player.pos;
    w.player.invuln_timer = 0.0f;
    int lives = w.lives;
    bullet_spawn(&w.enemy_bullets, vec2(768.0f, 700.0f), vec2(0.0f, 600.0f));
    bool blocked = false, player_hit = false;
    for (int t = 0; t < GAME_TICK_RATE; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        blocked    = blocked    || saw_event(&w, EVT_BARRIER_HIT, 1);
        player_hit = player_hit || saw_event(&w, EVT_PLAYER_HIT, 0);
    }
    CHECK(blocked);
    CHECK(!player_hit);
    CHECK(w.lives == lives);
    CHECK(shots2d_count(&w.enemy_bullets) == 0);

    /* A player shot already ABOVE the walls still reaches the invaders: the
     * walls only stop what passes through them. Aim at an enemy over a wall. */
    Enemy *target = NULL;
    for (int i = 0; i < FORMATION_MAX && target == NULL; i++) {
        Enemy *e = &w.formation.enemies[i];
        if (e->alive && SDL_fabsf(formation_enemy_pos(&w.formation, e).x - 768.0f) < 80.0f) target = e;
    }
    CHECK(target != NULL);
    if (target != NULL) {
        before = cellwall_alive_count(&w.barriers.cw);
        shoot_at(&w, target);
        bool target_hit = false;
        for (int t = 0; t < 10 && !target_hit; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            target_hit = saw_event(&w, EVT_ENEMY_KILLED, (int)target->type) || saw_event(&w, EVT_ENEMY_DAMAGED, (int)target->type);
        }
        CHECK(target_hit);
        CHECK(cellwall_alive_count(&w.barriers.cw) == before);
    }

    /* A diving Diver that rams the ship crashes: one life lost, but the
     * Diver isn't killed and flies back to its slot. */
    start_game(&w, 14, DIFFICULTY_NORMAL);
    spawn_classic(&w, 2);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    w.player.invuln_timer = 0.0f;
    lives = w.lives;
    diver = formation_launch_diver(&w.formation, &w.rng, w.player.pos.x);
    CHECK(diver != NULL);
    if (diver != NULL) {
        /* x 960: the gap between the second and third walls. */
        w.player.pos.x = 960.0f;
        w.player.prev_pos = w.player.pos;
        diver->pos = diver->prev_pos = vec2(960.0f, w.player.pos.y - 80.0f);
        diver->vel = vec2(0.0f, 300.0f);
        diver->target_x = 960.0f;
        int alive = w.formation.alive_count;
        bool rammed = false, diver_killed = false;
        for (int t = 0; t < GAME_TICK_RATE / 2 && !rammed; t++) {
            fake_input(&in, false, 0.0f);
            world_update(&w, &in, GAME_TICK_DT);
            rammed       = saw_event(&w, EVT_ENEMY_CRASHED, ENEMY_DIVER);
            diver_killed = diver_killed || saw_event(&w, EVT_ENEMY_KILLED, ENEMY_DIVER);
        }
        CHECK(rammed);
        CHECK(saw_event(&w, EVT_PLAYER_HIT, 0));
        CHECK(!diver_killed);
        CHECK(diver->alive && diver->state == ENEMY_RETURNING);
        CHECK(w.lives == lives - 1);
        CHECK(w.formation.alive_count == alive);
    }

    /* The marching formation wipes out the walls it reaches and carries on:
     * segments are lost, but no enemy is lost or crashes. */
    start_game(&w, 15, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    w.formation.base_speed = 0.0f;
    while (formation_lowest_y(&w.formation) < WORLD_BARRIER_Y) {   /* lower it onto the walls */
        w.formation.origin.y += 5.0f;
    }
    w.formation.prev_origin = w.formation.origin;
    before = cellwall_alive_count(&w.barriers.cw);
    int alive_before = w.formation.alive_count;
    bool any_crash = false;
    for (int t = 0; t < 5; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        for (int i = 0; i < w.events.count; i++) {
            if (w.events.items[i].type == EVT_ENEMY_CRASHED) any_crash = true;
        }
    }
    CHECK(cellwall_alive_count(&w.barriers.cw) < before);
    CHECK(w.formation.alive_count == alive_before);
    CHECK(!any_crash);

    /* A REAL wave clear (not the skip cheat) rebuilds damaged walls. */
    start_game(&w, 16, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    barriers_erase_circle(&w.barriers, vec2(384.0f, WORLD_BARRIER_Y), 60.0f);
    CHECK(cellwall_alive_count(&w.barriers.cw) < fresh);
    for (int i = 0; i < FORMATION_CAPACITY; i++) {
        if (w.formation.enemies[i].alive) formation_kill(&w.formation, &w.formation.enemies[i]);
    }
    bool cleared = false;
    for (int t = 0; t < 5 && !cleared; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        cleared = saw_event(&w, EVT_WAVE_CLEARED, 0);
    }
    CHECK(cleared);
    CHECK(cellwall_alive_count(&w.barriers.cw) == fresh);

    /* Easier levels have tougher walls. */
    for (int d = 1; d < DIFFICULTY_COUNT; d++) {
        CHECK(bulwark_difficulty((Difficulty)d)->barrier_hp <= bulwark_difficulty((Difficulty)(d - 1))->barrier_hp);
    }
}

/* ---------------------------------------------------------------------------
 * The boss (Core Warden)
 * --------------------------------------------------------------------------- */

/* Walls: an ordinary death leaves them as they are. When the invaders
 * land, it costs a life and the wave starts again with fresh walls; on the
 * last life it's game over. */
static void test_walls_on_restart(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 31, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    const int fresh = cellwall_alive_count(&w.barriers.cw);
    const int full  = w.formation.alive_count;
    barriers_erase_circle(&w.barriers, vec2(384.0f, WORLD_BARRIER_Y), 60.0f);
    const int damaged = cellwall_alive_count(&w.barriers.cw);
    CHECK(damaged < fresh);

    /* Shot dead: walls unchanged after the respawn. */
    w.player.invuln_timer = 0.0f;
    shots2d_clear(&w.enemy_bullets);
    bullet_spawn(&w.enemy_bullets, vec2(w.player.pos.x, w.player.pos.y - 40.0f), vec2(0.0f, 600.0f));
    for (int t = 0; t < 4 * GAME_TICK_RATE; t++) {
        w.enemy_fire_timer = w.dive_timer = 1000.0f;
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_PLAYING);
    CHECK(cellwall_alive_count(&w.barriers.cw) == damaged);

    /* Kill a few invaders, then let the rest land: a life is lost, and the
     * wave starts again, complete, with fresh walls. */
    for (int i = 0; i < 5; i++) formation_kill(&w.formation, &w.formation.enemies[i]);
    int lives = w.lives;
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) w.formation.origin.y += 10.0f;
    w.formation.prev_origin = w.formation.origin;
    w.player.invuln_timer = 0.0f;
    bool landed = false, restarted = false;
    for (int t = 0; t < 3 && !landed; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        landed    = saw_event(&w, EVT_PLAYER_HIT, 1);
        restarted = saw_event(&w, EVT_WAVE_STARTED, 1);
    }
    CHECK(landed && restarted);
    CHECK(w.lives == lives - 1);
    CHECK(w.formation.alive_count == full);
    CHECK(cellwall_alive_count(&w.barriers.cw) == fresh);
    CHECK(formation_lowest_y(&w.formation) < 600.0f);   /* back at the top */
    for (int t = 0; t < 3 * GAME_TICK_RATE && w.phase != PHASE_PLAYING; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_PLAYING);   /* the ship came back */

    /* On the last life, a landing ends the game. */
    w.lives = 1;
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) w.formation.origin.y += 10.0f;
    w.formation.prev_origin = w.formation.origin;
    w.player.invuln_timer = 0.0f;
    bool over = false;
    for (int t = 0; t < 4 * GAME_TICK_RATE && !over; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        over = saw_event(&w, EVT_GAME_OVER, 0) || w.phase == PHASE_GAME_OVER;
    }
    CHECK(over && w.lives == 0);
}

/* Walls/feature: wall tiers. The tier follows the wave number (or the
 * wave's own choice), each tier builds its walls and rules, and the World
 * uses them: one-way walls let the player's shots through but still stop
 * the invaders', Aegis walls stop the Warden's laser, blast holes shrink,
 * a better tier is announced, and broken cells turn into debris. */
static void test_wall_tiers(void)
{
    /* The automatic tier by wave number. */
    CHECK(wall_tier_for_wave(1) == WALL_GRID && wall_tier_for_wave(5) == WALL_GRID);
    CHECK(wall_tier_for_wave(6) == WALL_REINFORCED && wall_tier_for_wave(11) == WALL_REINFORCED);
    CHECK(wall_tier_for_wave(12) == WALL_PHASE && wall_tier_for_wave(17) == WALL_PHASE);
    CHECK(wall_tier_for_wave(18) == WALL_AEGIS && wall_tier_for_wave(60) == WALL_AEGIS);
    CHECK(wall_tier_from_key("phase") == WALL_PHASE && wall_tier_from_key("bogus") == WALL_TIER_COUNT);

    /* Every tier builds its walls inside the screen, tougher tiers have
     * tougher cells, and no tier is weaker in any rule than the one before. */
    static Barriers b;
    for (int t = WALL_GRID; t < WALL_TIER_COUNT; t++) {
        const WallTierInfo *info = wall_tier_info((WallTier)t);
        barriers_reset(&b, WORLD_BARRIER_Y, 2, (WallTier)t);
        CHECK(b.tier == (WallTier)t && b.cw.wall_count == info->walls && b.cw.wall_count <= BARRIER_MAX_WALLS);
        CHECK(b.cw.max_hp == 2 + info->hp_bonus);
        CHECK(cellwall_alive_count(&b.cw) > 40 * b.cw.wall_count);
        for (int w = 0; w < b.cw.wall_count; w++) {
            float left = b.cw.origin_x[w], right = b.cw.origin_x[w] + (float)(b.cw.cols[w] - 1) * BARRIER_STEP_X;
            CHECK(left > 0.0f && right < (float)GAME_WIDTH);
            if (w > 0) CHECK(left > b.cw.origin_x[w - 1] + (float)(b.cw.cols[w - 1] - 1) * BARRIER_STEP_X + 60.0f);   /* gaps to hide in */
        }
        if (t > WALL_GRID) {
            const WallTierInfo *prev = wall_tier_info((WallTier)(t - 1));
            CHECK(info->hp_bonus >= prev->hp_bonus && info->blast_scale <= prev->blast_scale);
            CHECK(info->march_scale <= prev->march_scale && (info->one_way || !prev->one_way));
        }
    }

    /* A shot from below damages the LOWEST cell it touches, one from above
     * the highest (it reached that one first). Column 7 of the Grid's first
     * wall is solid from row 0 to row 3. */
    barriers_reset(&b, WORLD_BARRIER_Y, 2, WALL_GRID);
    const CellWallCell *top = &b.cw.cells[0][0 * CELLWALL_MAX_COLS + 7];
    const CellWallCell *low = &b.cw.cells[0][3 * CELLWALL_MAX_COLS + 7];
    Vec2 tall = vec2(tune.bullet_hit_w, (b.cw.bottom - b.cw.top) * 2.0f);   /* covers the whole column */
    CHECK(cellwall_hit_box(&b.cw, vec2(top->pos.x, WORLD_BARRIER_Y), tall, 0, true) == low);
    CHECK(cellwall_hit_box(&b.cw, vec2(top->pos.x, WORLD_BARRIER_Y), tall, 0, false) == top);
    CHECK(cellwall_hit_box(&b.cw, vec2(top->pos.x, WORLD_BARRIER_Y), tall, 1, true) == low && low->hp == 1);
    CHECK(cellwall_hit_box(&b.cw, vec2(10.0f, WORLD_BARRIER_Y), tall, 1, true) == NULL);   /* nothing at the screen edge */

    /* Blast holes: the same bomb takes fewer cells out of Aegis than Grid. */
    /* Both centred on row 2, column 6, inside rows 1-3 and columns 2-11,
     * which are solid in both shapes, so only the tier's blast_scale differs. */
    barriers_reset(&b, WORLD_BARRIER_Y, 2, WALL_GRID);
    int grid_hole = barriers_erase_circle(&b, b.cw.cells[0][2 * CELLWALL_MAX_COLS + 6].pos, 14.0f);
    CHECK(b.cw.broken_count == grid_hole);   /* every broken cell is listed for debris */
    barriers_reset(&b, WORLD_BARRIER_Y, 2, WALL_AEGIS);
    int aegis_hole = barriers_erase_circle(&b, b.cw.cells[0][2 * CELLWALL_MAX_COLS + 6].pos, 14.0f);
    CHECK(grid_hole > 0 && aegis_hole > 0 && aegis_hole < grid_hole);

    /* Laser floor: on an Aegis wall it's the wall's top, in a gap the ground. */
    float mid = b.cw.cells[1][2 * CELLWALL_MAX_COLS + 10].pos.x;
    CHECK(cellwall_top_at(&b.cw, mid, 10.0f, WORLD_GROUND_Y) <= b.cw.top + 1.0f);
    CHECK(cellwall_top_at(&b.cw, 5.0f, 10.0f, WORLD_GROUND_Y) == WORLD_GROUND_Y);

    /* One-way walls in play: under a Phase wall, the player's shot passes up
     * through it (no hit, no damage), while an invader's shot is stopped. */
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 21, DIFFICULTY_NORMAL);
    skip_intro(&w, &in);
    barriers_reset(&w.barriers, WORLD_BARRIER_Y, 2, WALL_PHASE);
    w.enemy_fire_timer = 1000.0f;
    w.dive_timer = 1000.0f;
    shots2d_clear(&w.enemy_bullets);
    const CellWallCell *phase_cell = &w.barriers.cw.cells[1][3 * CELLWALL_MAX_COLS + 5];
    CHECK(phase_cell->hp > 0);
    w.player.pos.x = w.player.prev_pos.x = phase_cell->pos.x;
    int cells = cellwall_alive_count(&w.barriers.cw);
    bool own_hit = false, passed = false;
    for (int t = 0; t < GAME_TICK_RATE && !passed; t++) {
        fake_input(&in, t == 0, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        own_hit = own_hit || saw_event(&w, EVT_BARRIER_HIT, 0);
        for (int i = 0; i < BULLET_POOL_SIZE; i++) {
            const Bullet *s = &w.player_bullets.items[i];
            if (s->alive && s->pos.y < w.barriers.cw.top - 20.0f) passed = true;
        }
    }
    CHECK(passed && !own_hit);
    CHECK(cellwall_alive_count(&w.barriers.cw) == cells);
    shots2d_clear(&w.player_bullets);   /* or our own shot, still climbing in the same lane, meets it */
    bullet_spawn(&w.enemy_bullets, vec2(phase_cell->pos.x, w.barriers.cw.top - 60.0f), vec2(0.0f, 600.0f));
    bool blocked = false;
    for (int t = 0; t < GAME_TICK_RATE && !blocked; t++) {
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
        blocked = saw_event(&w, EVT_BARRIER_HIT, 1);
    }
    CHECK(blocked);

    /* Debris: cells broken this tick become particles on the next, and the
     * list empties. */
    int particles = particles_alive(&w.particles);
    int removed = barriers_erase_circle(&w.barriers, phase_cell->pos, 25.0f);
    CHECK(removed > 0 && w.barriers.cw.broken_count == removed);
    fake_input(&in, false, 0.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(w.barriers.cw.broken_count == 0);
    CHECK(particles_alive(&w.particles) > particles);

    /* The tier rises with the waves, and the wave that brings a better one
     * announces it (once). Classic wave 6 is the first Reinforced wave. */
    start_game(&w, 22, DIFFICULTY_NORMAL);
    CHECK(w.barriers.tier == WALL_GRID && w.walls_upgraded == WALL_AUTO);   /* the first walls aren't news */
    bool announced = false;
    while (w.wave < 6) {
        world_cheat_skip_wave(&w);
        if (w.wave < 6) CHECK(w.walls_upgraded == WALL_AUTO);
        announced = announced || saw_event(&w, EVT_WALLS_UPGRADED, WALL_REINFORCED);
    }
    CHECK(w.barriers.tier == WALL_REINFORCED && w.walls_upgraded == WALL_REINFORCED && announced);
    world_cheat_skip_wave(&w);
    CHECK(w.barriers.tier == WALL_REINFORCED && w.walls_upgraded == WALL_AUTO);

    /* A Classic wave can choose its walls. */
    static WaveSet set;
    CHECK(wave_set_parse(&set, "[wave 1]\nrow = RRRR\nwalls = aegis\n[wave 2]\nrow = HHHH\n"));
    CHECK(set.waves[0].walls == WALL_AEGIS && set.waves[1].walls == WALL_AUTO);
}

/* Walls stage 2: layouts (count, size and a twist each), regrowing
 * CITADEL walls, sliding walls (SHIFTING COVER) and the intro naming a new
 * layout. */
static void test_wall_layouts(void)
{
    CHECK(wall_layout_from_key("citadel") == WALL_LAYOUT_CITADEL && wall_layout_from_key("bogus") == WALL_LAYOUT_COUNT);

    /* Every tier x layout: inside the screen with gaps to hide in, and about
     * as much wall as the tier's standard set-up (no layout is a giveaway
     * or a fortress). */
    static Barriers b;
    for (int t = WALL_GRID; t < WALL_TIER_COUNT; t++) {
        barriers_reset(&b, WORLD_BARRIER_Y, 2, (WallTier)t);
        const int standard = cellwall_alive_count(&b.cw);
        for (int l = 0; l < WALL_LAYOUT_COUNT; l++) {
            const WallLayoutInfo *lay = wall_layout_info((WallLayout)l);
            barriers_build(&b, WORLD_BARRIER_Y, 2, (WallTier)t, (WallLayout)l, false);
            CHECK(b.layout == (WallLayout)l && b.tier == (WallTier)t);
            CHECK(b.cw.wall_count == (lay->walls > 0 ? lay->walls : wall_tier_info((WallTier)t)->walls));
            CHECK(b.cw.max_hp == 2 + wall_tier_info((WallTier)t)->hp_bonus + lay->hp_bonus);
            int cells = cellwall_alive_count(&b.cw);
            CHECK(cells * 4 >= standard * 3 && cells * 2 <= standard * 3);   /* 0.75x .. 1.5x */
            for (int w = 0; w < b.cw.wall_count; w++) {
                float left = b.cw.origin_x[w], right = b.cw.origin_x[w] + (float)(b.cw.cols[w] - 1) * BARRIER_STEP_X;
                CHECK(b.cw.cols[w] > 0 && b.cw.cols[w] <= CELLWALL_MAX_COLS);
                CHECK(left > 0.0f && right < (float)GAME_WIDTH);
                if (w > 0) CHECK(left > b.cw.origin_x[w - 1] + (float)(b.cw.cols[w - 1] - 1) * BARRIER_STEP_X + 60.0f);
            }
        }
    }

    /* BULWARK: the same blast takes fewer cells out than the tier's
     * standard wall (row 2, column 6 is solid in both). */
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, false);
    int standard_hole = barriers_erase_circle(&b, b.cw.cells[0][2 * CELLWALL_MAX_COLS + 6].pos, 20.0f);
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_BULWARK, false);
    int bulwark_hole = barriers_erase_circle(&b, b.cw.cells[0][2 * CELLWALL_MAX_COLS + 6].pos, 20.0f);
    CHECK(standard_hole > 0 && bulwark_hole > 0 && bulwark_hole < standard_hole);

    /* CITADEL: a hole grows back one cell per wall every regen_time, only
     * where the shape had a cell, and never on other layouts. */
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_CITADEL, false);
    const int full = cellwall_alive_count(&b.cw);
    int hole = barriers_erase_circle(&b, b.cw.cells[1][2 * CELLWALL_MAX_COLS + 10].pos, 30.0f);
    CHECK(hole > 3);
    for (int t = 0; t < (int)(b.cw.regen_time * (float)GAME_TICK_RATE) + 1; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(cellwall_alive_count(&b.cw) == full - hole + 1);   /* one cell, in the only wall with a hole */
    for (int t = 0; t < GAME_TICK_RATE * 120; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(cellwall_alive_count(&b.cw) == full);              /* healed, and nothing grew outside the shape */
    for (int w = 0; w < b.cw.wall_count; w++) {
        for (int i = 0; i < CELLWALL_CELLS; i++) CHECK((b.cw.cells[w][i].hp > 0) == b.cw.solid[w][i]);
    }
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_OUTPOSTS, false);
    hole = barriers_erase_circle(&b, b.cw.cells[1][2 * CELLWALL_MAX_COLS + 4].pos, 20.0f);
    const int holed = cellwall_alive_count(&b.cw);
    for (int t = 0; t < GAME_TICK_RATE * 20; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(hole > 0 && cellwall_alive_count(&b.cw) == holed);   /* OUTPOSTS never heal */

    /* Sliding walls: the whole row moves together (cells, origins and the
     * hit tests with it), stays on screen through a whole swing, and a
     * standing wall never moves. */
    for (int l = 0; l < WALL_LAYOUT_COUNT; l++) {
        barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_AEGIS, (WallLayout)l, true);
        CHECK(b.moving && b.shift_amp > 50.0f && b.shift_amp <= tune.barrier_shift_amp);
        const Vec2 start = b.cw.cells[0][2 * CELLWALL_MAX_COLS + 4].pos;
        const float gap = b.cw.origin_x[b.cw.wall_count - 1] - b.cw.origin_x[0];
        float lo = 0.0f, hi = 0.0f;
        for (int t = 0; t < (int)(tune.barrier_shift_period * (float)GAME_TICK_RATE); t++) {
            barriers_update(&b, GAME_TICK_DT);
            const int last = b.cw.wall_count - 1;
            CHECK(b.cw.origin_x[0] - BARRIER_SEG_W * 0.5f >= tune.barrier_shift_margin - 0.5f);
            CHECK(b.cw.origin_x[last] + (float)(b.cw.cols[last] - 1) * BARRIER_STEP_X + BARRIER_SEG_W * 0.5f <= (float)GAME_WIDTH - tune.barrier_shift_margin + 0.5f);
            CHECK(SDL_fabsf((b.cw.origin_x[last] - b.cw.origin_x[0]) - gap) < 0.01f);   /* together: the gaps keep their size */
            CHECK(SDL_fabsf(b.shift - b.shift_prev) < 2.0f);                     /* a glide, never a jump */
            lo = SDL_min(lo, b.shift);
            hi = SDL_max(hi, b.shift);
        }
        CHECK(hi > b.shift_amp * 0.98f && lo < -b.shift_amp * 0.98f);
        CHECK(SDL_fabsf(b.cw.cells[0][2 * CELLWALL_MAX_COLS + 4].pos.x - (start.x + b.shift)) < 0.01f);   /* the cells moved too */
    }
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, true);
    for (int t = 0; t < (int)(tune.barrier_shift_period * 0.25f * (float)GAME_TICK_RATE); t++) barriers_update(&b, GAME_TICK_DT);
    const CellWallCell *moved = &b.cw.cells[0][2 * CELLWALL_MAX_COLS + 6];
    CHECK(b.shift > b.shift_amp * 0.95f);
    CHECK(cellwall_hit_box(&b.cw, moved->pos, vec2(4.0f, 4.0f), 0, true) == moved);   /* found where it is now */
    CHECK(cellwall_covers_x(&b.cw, moved->pos.x) && !cellwall_covers_x(&b.cw, moved->pos.x - b.shift - 13.0f * BARRIER_STEP_X));
    /* REPAIR puts rebuilt walls back where they were in the swing. */
    float swing = b.move_time, where = b.cw.origin_x[0];
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, true);
    barriers_set_move_time(&b, swing);
    CHECK(SDL_fabsf(b.cw.origin_x[0] - where) < 0.01f && b.shift == b.shift_prev);
    barriers_build(&b, WORLD_BARRIER_Y, 2, WALL_GRID, WALL_LAYOUT_STANDARD, false);
    where = b.cw.origin_x[0];
    for (int t = 0; t < GAME_TICK_RATE * 3; t++) barriers_update(&b, GAME_TICK_DT);
    CHECK(!b.moving && b.cw.origin_x[0] == where);

    /* In play: Classic's wave keys reach the walls, and the intro names a
     * new layout (not on the first walls of a game). */
    static WaveSet set;
    CHECK(wave_set_parse(&set, "[wave 1]\nrow = RRRR\n[wave 2]\nrow = HHHH\nlayout = citadel\nmodifiers = shifting\n"
                               "[wave 3]\nrow = HHHH\nlayout = citadel\n"));
    CHECK(set.waves[1].layout == WALL_LAYOUT_CITADEL && (set.waves[1].modifiers & WAVE_MOD_SHIFT));
    CHECK(set.waves[0].layout == WALL_LAYOUT_STANDARD && set.waves[0].modifiers == 0);
    static World w;
    GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 5, .classic = &set };
    world_start(&w, &setup);
    CHECK(w.barriers.layout == WALL_LAYOUT_STANDARD && !w.barriers.moving && !w.walls_new_layout);
    world_cheat_skip_wave(&w);
    CHECK(w.wave == 2 && w.barriers.layout == WALL_LAYOUT_CITADEL && w.barriers.moving && w.walls_new_layout);
    world_cheat_skip_wave(&w);
    CHECK(w.wave == 3 && w.barriers.layout == WALL_LAYOUT_CITADEL && !w.barriers.moving && !w.walls_new_layout);

    /* The shipped Classic waves use them on a few late waves. */
    int shifting = 0, layouts = 0;
    for (int i = 0; i < g_classic.count; i++) {
        shifting += (g_classic.waves[i].modifiers & WAVE_MOD_SHIFT) ? 1 : 0;
        layouts  += (g_classic.waves[i].layout != WALL_LAYOUT_STANDARD) ? 1 : 0;
    }
    CHECK(shifting >= 2 && layouts >= 3);
}

/* M14 review: "play again" (FIRE on the game-over screen) starts a game
 * that announces every wall tier again, like a fresh one. */
static void test_play_again_walls(void)
{
    static World w;
    Input in;
    memset(&in, 0, sizeof in);
    start_game(&w, 23, DIFFICULTY_NORMAL);
    while (w.wave < 7) world_cheat_skip_wave(&w);
    CHECK(w.wall_tier_best == WALL_REINFORCED);
    /* Lose every life: shots straight onto the ship until it's game over. */
    for (int t = 0; t < GAME_TICK_RATE * 60 && w.phase != PHASE_GAME_OVER; t++) {
        if (w.phase == PHASE_PLAYING && w.player.invuln_timer <= 0.0f) {
            bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
        }
        fake_input(&in, false, 0.0f);
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.phase == PHASE_GAME_OVER);
    for (int t = 0; t < GAME_TICK_RATE * 3 && w.phase == PHASE_GAME_OVER; t++) {
        fake_input(&in, (t % 2) == 0, 0.0f);   /* FIRE: play again */
        world_update(&w, &in, GAME_TICK_DT);
    }
    CHECK(w.wave == 1 && w.wall_tier_best == WALL_GRID && w.barriers.layout == WALL_LAYOUT_STANDARD);
    bool announced = false;
    while (w.wave < 6) {
        world_cheat_skip_wave(&w);
        announced = announced || saw_event(&w, EVT_WALLS_UPGRADED, WALL_REINFORCED);
    }
    CHECK(announced);
}

int main(void)
{
    printf("test_walls\n");
    if (!test_load_classic()) return 1;
    test_hazards();
    test_barriers();
    test_wall_tiers();
    test_wall_layouts();
    test_walls_on_restart();
    test_play_again_walls();
    return test_finish();
}
