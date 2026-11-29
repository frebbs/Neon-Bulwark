/* =============================================================================
 * tests/test_bonuses.c: combo, medals, extra lives, the carrier and upgrades (M9)
 *
 * Headless tests of the score-side power-up rules: the combo chain, medal
 * chains, extra lives, the bonus carrier, the upgrade offers and pick after
 * a boss and what each upgrade does, plus landing restarts, kills made
 * after the ship died, and the sounds the events trigger.
 * ============================================================================= */

#include <stdio.h>
#include <string.h>
#include "core/config.h"
#include "game/world.h"
#include "game/world_internal.h"   /* white-box: the combo test calls powerups_register_kill directly */
#include "audio/sound_events.h"
#include "common.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* ---------------------------------------------------------------------------
 * Stage 3: bonuses
 * --------------------------------------------------------------------------- */

/* Destroys grid enemy 'k' with a shot from right below it, in one tick. */
static void kill_enemy(World *w, Input *in, int k)
{
    Enemy *e = &w->formation.enemies[k];
    Vec2 p = formation_enemy_pos(&w->formation, e);
    bullet_spawn(&w->player_bullets, vec2(p.x, p.y + 20.0f), vec2(0.0f, -1500.0f));
    tick_held(w, in, false);
}

static void test_combo(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 71);
    CHECK(w.combo.level == 1);
    /* Rays in the bottom row (wave 1): 10 points each, x the combo. */
    int k0 = 4 * FORMATION_COLS;
    int points[9];
    for (int i = 0; i < 9; i++) {
        int before = w.score;
        kill_enemy(&w, &in, k0 + i);
        points[i] = w.score - before;
    }
    /* Kills 1-3 at x1, the 4th starts x2, the 8th is still x2, the 9th x3
     * (each step needs one kill more than the last, game review G-06). */
    CHECK(points[0] == points[2] && points[3] == 2 * points[0] && points[7] == 2 * points[0] &&
          points[8] == 3 * points[0]);
    CHECK(w.combo.level == 3);
    /* Waiting too long breaks the chain. */
    int changed = 0;
    for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
        tick_held(&w, &in, false);
        changed += count_events_of(&w, EVT_COMBO_CHANGED, 1);
    }
    CHECK(w.combo.level == 1 && changed == 1);
    /* A death breaks it too. */
    for (int i = 0; i < 4; i++) kill_enemy(&w, &in, 3 * FORMATION_COLS + i);
    CHECK(w.combo.level == 2);
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.combo.level == 1);
    /* The combo never passes 8 (in play: a wreck's kills start no chain, review P4-02). */
    while (w.phase == PHASE_PLAYER_DEAD) tick_held(&w, &in, false);
    for (int i = 0; i < 47; i++) powerups_register_kill(&w);
    CHECK(w.combo.level == 7);   /* 48 kills: one short of x8 */
    for (int i = 0; i < 100; i++) powerups_register_kill(&w);
    CHECK(w.combo.level == 8);
    /* Sound only when it rises. */
    SfxId id; float v, pan;
    GameEvent up = { .type = EVT_COMBO_CHANGED, .value = 3 }, down = { .type = EVT_COMBO_CHANGED, .value = 1 };
    CHECK(sound_for_event(&up, &id, &v, &pan) && id == SFX_COMBO_UP && !sound_for_event(&down, &id, &v, &pan));
}

static void test_extra_lives(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 73);
    int start = w.lives;
    w.score = 19995;
    kill_enemy(&w, &in, 4 * FORMATION_COLS);   /* +10: passes 20,000 */
    CHECK(w.lives == start + 1 && count_events_of(&w, EVT_EXTRA_LIFE, 0) == 1 && w.next_life_score == 70000);
    w.score = 69995;
    kill_enemy(&w, &in, 4 * FORMATION_COLS + 1);
    CHECK(w.lives == start + 2 && w.next_life_score == 120000);
    w.score = 119995;                           /* at the cap: no more lives, the threshold still moves */
    kill_enemy(&w, &in, 4 * FORMATION_COLS + 2);
    CHECK(w.lives == start + 2 && w.next_life_score == 170000 && count_events_of(&w, EVT_EXTRA_LIFE, -1) == 0);

    /* A 1-UP capsule: a life, or 1,000 points at the cap. */
    int score = w.score;
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_ONE_UP);
    tick_held(&w, &in, false);
    CHECK(w.lives == start + 2 && w.score == score + tune.one_up_at_cap_score);
    w.lives = start;
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_ONE_UP);
    tick_held(&w, &in, false);
    CHECK(w.lives == start + 1 && count_events_of(&w, EVT_EXTRA_LIFE, 1) == 1);
}

static void test_medals(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 79);
    int values[4] = { 0 };
    for (int i = 0; i < 3; i++) {
        pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
        tick_held(&w, &in, false);
        for (int k = 0; k < w.events.count; k++) {
            if (w.events.items[k].type == EVT_MEDAL_COLLECTED) values[i] = w.events.items[k].value;
        }
    }
    CHECK(values[0] == 100 && values[1] == 200 && values[2] == 300 && w.medal_chain == 3);
    /* One that falls far away is missed: the chain breaks. */
    pickups_spawn(&w.pickups, vec2(w.player.pos.x > 960.0f ? 200.0f : 1700.0f, 700.0f), PICKUP_MEDAL);
    int lost = 0;
    for (int t = 0; t < 4 * GAME_TICK_RATE; t++) {
        tick_held(&w, &in, false);
        lost += count_events_of(&w, EVT_MEDAL_LOST, -1);
    }
    CHECK(lost == 1 && w.medal_chain == 0 && pickups_count(&w.pickups) == 0);   /* gone at once, no lying around */
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick_held(&w, &in, false);
    CHECK(w.medal_chain == 1);
    /* The value stops growing at 2,000. */
    w.medal_chain = 40;
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick_held(&w, &in, false);
    for (int k = 0; k < w.events.count; k++) {
        if (w.events.items[k].type == EVT_MEDAL_COLLECTED) CHECK(w.events.items[k].value == 2000);
    }
}

static void test_carrier(void)
{
    World w;
    Input in;
    playing_game(&w, &in, 83);
    /* Make it come now. */
    w.carrier_timer = 0.01f;
    tick_held(&w, &in, false);
    CHECK(w.carrier.active && count_events_of(&w, EVT_CARRIER_APPEARED, -1) == 1);
    for (int t = 0; t < GAME_TICK_RATE; t++) tick_held(&w, &in, false);   /* well on screen */
    int score = w.score;
    bool destroyed = false, dropped = false;
    for (int shot = 0; shot < CARRIER_HP && w.carrier.active; shot++) {
        bullet_spawn(&w.player_bullets, vec2(w.carrier.pos.x, w.carrier.pos.y + 40.0f), vec2(0.0f, -1500.0f));
        for (int t = 0; t < 5; t++) {
            tick_held(&w, &in, false);
            destroyed |= count_events_of(&w, EVT_CARRIER_DESTROYED, -1) > 0;
            dropped   |= destroyed && count_events_of(&w, EVT_PICKUP_DROPPED, -1) > 0;
        }
    }
    CHECK(destroyed && dropped && !w.carrier.active && w.score == score + tune.carrier_score);

    /* One left alone gets across. */
    w.carrier_timer = 0.01f;
    int escaped = 0;
    for (int t = 0; t < 15 * GAME_TICK_RATE; t++) {
        tick_held(&w, &in, false);
        hide_formation(&w);   /* nobody shoots it by accident */
        escaped += count_events_of(&w, EVT_CARRIER_ESCAPED, -1);
    }
    CHECK(escaped == 1 && !w.carrier.active);

    /* How often: about 2 formation waves in 3, never on a boss wave. */
    start_game_cheats(&w, 89, DIFFICULTY_NORMAL, true);
    int formation_waves = 0, with_carrier = 0;
    for (int i = 0; i < 60; i++) {
        bool boss = (w.wave_def.kind == WAVE_BOSS);
        if (boss) CHECK(w.carrier_timer < 0.0f);
        else { formation_waves++; with_carrier += (w.carrier_timer > 0.0f) ? 1 : 0; }
        world_cheat_skip_wave(&w);
    }
    float share = (float)with_carrier / (float)formation_waves;
    printf("  carrier on %d of %d formation waves (%.0f%%)\n", with_carrier, formation_waves, (double)(share * 100.0f));
    CHECK(share > 0.45f && share < 0.85f);
}

/* ---------------------------------------------------------------------------
 * Stage 4: upgrades
 * --------------------------------------------------------------------------- */

static void test_upgrade_offers(void)
{
    Upgrades u = {0};
    Rng rng;
    rng_seed(&rng, 5, 1);
    UpgradeId out[UPGRADE_OFFER];
    int seen[UPGRADE_COUNT] = {0};
    for (int k = 0; k < 500; k++) {
        CHECK(upgrade_offer(&u, &rng, out) == UPGRADE_OFFER);
        CHECK(out[0] != out[1] && out[1] != out[2] && out[0] != out[2]);   /* three DIFFERENT ones */
        for (int i = 0; i < UPGRADE_OFFER; i++) seen[out[i]]++;
    }
    for (int i = 0; i < UPGRADE_COUNT; i++) CHECK(seen[i] > 80);   /* every one comes up, fairly often */
    /* Ranks stop at the max, and maxed ones are never offered. */
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        for (int k = 0; k < 5; k++) upgrade_take(&u, (UpgradeId)i);
        CHECK(upgrade_rank(&u, (UpgradeId)i) == upgrade_info((UpgradeId)i)->max_rank);
    }
    CHECK(upgrade_offer(&u, &rng, out) == 0);
    u.rank[UPG_MAGNET] = 0;
    u.rank[UPG_LUCKY]  = 1;
    CHECK(upgrade_offer(&u, &rng, out) == 2);
    CHECK((out[0] == UPG_MAGNET && out[1] == UPG_LUCKY) || (out[0] == UPG_LUCKY && out[1] == UPG_MAGNET));
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        const UpgradeInfo *info = upgrade_info((UpgradeId)i);
        CHECK(info->max_rank >= 1 && info->name && info->line1 && info->line2 && info->tag);
    }
}

/* Plays to the first boss and destroys it; returns with the pick on screen. */
static void beat_first_boss(World *w, Input *in, Uint64 seed)
{
    playing_game(w, in, seed);
    for (int i = 0; i < 3; i++) world_cheat_skip_wave(w);
    skip_intro_held(w, in);
    w->boss.hp = 1;
    for (int t = 0; t < 10 * GAME_TICK_RATE && w->phase != PHASE_UPGRADE; t++) {
        w->player.invuln_timer = 1000.0f;
        if (boss_active(&w->boss) && w->boss.state == BOSS_FIGHTING && bullet_pool_count(&w->player_bullets) == 0) {
            Vec2 core = boss_core_pos(&w->boss);
            bullet_spawn(&w->player_bullets, vec2(core.x, core.y + 120.0f), vec2(0.0f, -1500.0f));
        }
        for (int k = 0; k < FORMATION_CAPACITY; k++) {   /* no Splitlings or drones to clear up */
            if (w->formation.enemies[k].alive) formation_kill(&w->formation, &w->formation.enemies[k]);
        }
        tick_held(w, in, false);
    }
}

static void test_upgrade_pick(void)
{
    World w;
    Input in;
    beat_first_boss(&w, &in, 97);
    CHECK(w.phase == PHASE_UPGRADE && w.offer_count == 3 && w.offer_selected == 1);
    while (w.hitstop_ticks > 0) tick_held(&w, &in, false);   /* the wave-clear freeze swallows input */
    int wave = w.wave;
    /* FIRE straight away is ignored (you were just shooting the boss). */
    tick_held(&w, &in, true);
    tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_UPGRADE);
    /* Right: the next card. */
    press_action(&w, &in, ACTION_MOVE_RIGHT);
    CHECK(w.offer_selected == 2 && count_events_of(&w, EVT_UPGRADE_SELECTED, 2) == 1);
    press_action(&w, &in, ACTION_MOVE_RIGHT);
    CHECK(w.offer_selected == 0);   /* wraps */
    /* Review F-01: the fixed menu keys work too (a player may have emptied
     * both MOVE slots), and one key that is both (the arrows) moves once. */
    press_action(&w, &in, ACTION_MENU_LEFT);
    CHECK(w.offer_selected == 2);
    hold_enemies(&w);
    fake_input(&in, false, 0.0f);
    in.down[ACTION_MENU_RIGHT] = in.pressed[ACTION_MENU_RIGHT] = true;
    in.down[ACTION_MOVE_RIGHT] = in.pressed[ACTION_MOVE_RIGHT] = true;
    world_update(&w, &in, GAME_TICK_DT);
    in.down[ACTION_MENU_RIGHT] = in.down[ACTION_MOVE_RIGHT] = false;
    CHECK(w.offer_selected == 0);   /* one step, not two */
    UpgradeId chosen = w.offer[0];
    for (int t = 0; t < GAME_TICK_RATE; t++) tick_held(&w, &in, false);
    tick_held(&w, &in, true);
    CHECK(count_events_of(&w, EVT_UPGRADE_CHOSEN, (int)chosen) == 1);
    CHECK(upgrade_rank(&w.upgrades, chosen) == 1);
    CHECK(w.phase == PHASE_BONUS && w.wave == wave);   /* M11: the bonus stage comes first... */
    for (int t = 0; t < 40 * GAME_TICK_RATE && w.phase != PHASE_WAVE_INTRO; t++) tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_WAVE_INTRO && w.wave == wave + 1);   /* ...then the next wave */

    /* Upgrades survive a death; a new game starts without them. */
    w.upgrades.rank[UPG_SPEED] = 2;
    powerups_apply_upgrades(&w);
    skip_intro_held(&w, &in);
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick_held(&w, &in, false);
    while (w.phase == PHASE_PLAYER_DEAD) tick_held(&w, &in, false);
    CHECK(SDL_fabsf(w.player.mods.speed - 1.2f) < 1e-4f);
    start_game_cheats(&w, 97, DIFFICULTY_NORMAL, false);
    CHECK(w.upgrades.rank[UPG_SPEED] == 0 && w.player.mods.speed == 1.0f);
}

/* A game in play with upgrade 'id' at 'rank'. */
static void game_with_upgrade(World *w, Input *in, UpgradeId id, int rank)
{
    playing_game(w, in, 101);
    w->upgrades.rank[id] = rank;
    powerups_apply_upgrades(w);
}

static void test_upgrade_effects(void)
{
    World w;
    Input in;

    /* FASTER SHIP 3: 30% further per tick. */
    game_with_upgrade(&w, &in, UPG_SPEED, 3);
    w.player.pos.x = 500.0f;
    hold_enemies(&w);
    fake_input(&in, false, 1.0f);
    world_update(&w, &in, GAME_TICK_DT);
    CHECK(SDL_fabsf((w.player.pos.x - 500.0f) - tune.player_speed * 1.3f * GAME_TICK_DT) < 0.01f);

    /* QUICKER SHOTS 2: the basic gun's cooldown x0.8. */
    game_with_upgrade(&w, &in, UPG_COOLDOWN, 2);
    tick_held(&w, &in, true);
    CHECK(SDL_fabsf(w.player.fire_cooldown - 0.18f * 0.8f) < 1e-4f);

    /* ONE MORE SHOT 2: 5 basic shots on screen. */
    game_with_upgrade(&w, &in, UPG_EXTRA_SHOT, 2);
    hide_formation(&w);
    w.barriers = (Barriers){0};
    int most = 0;
    for (int t = 0; t < 40; t++) {
        w.player.fire_cooldown = 0.0f;   /* only the on-screen limit may stop it */
        tick_held(&w, &in, (t % 2) == 0);
        most = SDL_max(most, bullet_pool_count(&w.player_bullets));
    }
    CHECK(most == 5);

    /* LONGER POWER 2: weapons, drones and slow-mo x1.5. */
    game_with_upgrade(&w, &in, UPG_DURATION, 2);
    player_give_weapon(&w.player, WEAPON_RAPID);
    player_launch_drones(&w.player);
    CHECK(w.player.weapon_time == tune.weapon_time * 1.5f && w.player.drone_time == tune.drone_time * 1.5f);
    inventory_add(&w.storage, (int)PICKUP_SLOWMO);
    press_action(&w, &in, ACTION_USE);
    CHECK(SDL_fabsf(w.slowmo_time - tune.slowmo_time * 1.5f) < 0.05f);

    /* MAGNET: a capsule falling 150 to the side is pulled in and caught;
     * without the magnet it falls past. */
    for (int rank = 0; rank <= 1; rank++) {
        game_with_upgrade(&w, &in, UPG_MAGNET, rank);
        pickups_spawn(&w.pickups, vec2(w.player.pos.x + 150.0f, w.player.pos.y - 250.0f), PICKUP_RAPID);
        int caught = 0;
        for (int t = 0; t < 3 * GAME_TICK_RATE; t++) {
            tick_held(&w, &in, false);
            caught += count_events_of(&w, EVT_POWERUP_COLLECTED, -1);
        }
        CHECK(caught == rank);
    }

    /* TOUGHER WALLS 2: the next wave's walls take 2 more hits. */
    game_with_upgrade(&w, &in, UPG_WALLS, 2);
    world_cheat_skip_wave(&w);
    CHECK(w.barriers.max_hp == bulwark_difficulty(DIFFICULTY_NORMAL)->barrier_hp + 2);

    /* BIGGER STORAGE: 4 slots. */
    game_with_upgrade(&w, &in, UPG_STORAGE, 1);
    for (int i = 0; i < 4; i++) CHECK(inventory_add(&w.storage, (int)PICKUP_BOMB));
    CHECK(!inventory_add(&w.storage, (int)PICKUP_BOMB));

    /* START SHIELDED: a shield at the start of every wave. */
    game_with_upgrade(&w, &in, UPG_SHIELD_START, 1);
    CHECK(!w.player.shield);
    world_cheat_skip_wave(&w);
    CHECK(w.player.shield);

    /* MEDAL VALUE 1: the first medal is worth 150. */
    game_with_upgrade(&w, &in, UPG_MEDALS, 1);
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick_held(&w, &in, false);
    CHECK(count_events_of(&w, EVT_MEDAL_COLLECTED, 150) == 1);

    /* LUCKY 3: capsules drop 75% more often (many rolls, no pity). */
    int drops[2] = { 0, 0 };
    for (int lucky = 0; lucky <= 1; lucky++) {
        game_with_upgrade(&w, &in, UPG_LUCKY, lucky * 3);
        for (int k = 0; k < 20000; k++) {
            pickups_clear(&w.pickups);
            w.kills_since_drop = 0;
            events_clear(&w.events);
            powerups_maybe_drop(&w, vec2(500.0f, 300.0f), ENEMY_HEX);
            drops[lucky] += pickups_count(&w.pickups) - pickups_count_type(&w.pickups, PICKUP_MEDAL);
        }
    }
    float ratio = (float)drops[1] / (float)drops[0];
    printf("  lucky 3: %d drops vs %d (x%.2f)\n", drops[1], drops[0], (double)ratio);
    CHECK(ratio > 1.6f && ratio < 1.9f);
}

/* ---------------------------------------------------------------------------
 * Review pass 4: phase seams
 * --------------------------------------------------------------------------- */

/* P4-01: a landing restart redoes the carrier like a wave start, and START
 * SHIELDED reaches the respawned ship. */
static void test_landing_restart(void)
{
    World w;
    Input in;
    game_with_upgrade(&w, &in, UPG_SHIELD_START, 1);
    w.player.shield = false;
    w.carrier_timer = 0.01f;
    tick_held(&w, &in, false);
    CHECK(w.carrier.active);
    int lives = w.lives;
    for (int k = 0; k < 200 && formation_lowest_y(&w.formation) < w.player.pos.y; k++) w.formation.origin.y += 10.0f;
    w.formation.prev_origin = w.formation.origin;
    w.player.invuln_timer = 0.0f;
    bool restarted = false;
    for (int t = 0; t < 3 && !restarted; t++) {
        tick_held(&w, &in, false);
        restarted = count_events_of(&w, EVT_WAVE_STARTED, 1) > 0;
    }
    CHECK(restarted && w.lives == lives - 1 && w.phase == PHASE_PLAYER_DEAD);
    CHECK(!w.carrier.active);                                                    /* the old carrier is gone */
    CHECK(w.carrier_timer < 0.0f || (w.carrier_timer >= 10.0f && w.carrier_timer <= 25.0f));   /* rescheduled */
    while (w.phase == PHASE_PLAYER_DEAD) tick_held(&w, &in, false);
    CHECK(w.phase == PHASE_PLAYING && w.player.shield);                           /* the owed shield */
    /* An ordinary death (not a landing) owes nothing. */
    w.player.shield = false;
    w.player.invuln_timer = 0.0f;
    bullet_spawn(&w.enemy_bullets, w.player.pos, vec2(0.0f, 10.0f));
    tick_held(&w, &in, false);
    while (w.phase == PHASE_PLAYER_DEAD) tick_held(&w, &in, false);
    CHECK(!w.player.shield);
}

/* Kills a ship with an enemy shot while one of its own shots is about to
 * hit a Ray: the kill lands while the ship is a wreck. */
static void posthumous_kill(World *w, Input *in)
{
    /* Five shots under five Rays of the bottom row: enough kills to start a
     * combo chain (4 kills) if anything let one start. */
    for (int i = 0; i < 5; i++) {
        Enemy *e = &w->formation.enemies[4 * FORMATION_COLS + 2 + i];
        Vec2 p = formation_enemy_pos(&w->formation, e);
        bullet_spawn(&w->player_bullets, vec2(p.x, p.y + 60.0f), vec2(0.0f, -1500.0f));   /* hits in ~2 ticks */
    }
    w->player.invuln_timer = 0.0f;
    w->player.shield = false;
    bullet_spawn(&w->enemy_bullets, w->player.pos, vec2(0.0f, 10.0f));             /* hits now */
    tick_held(w, in, false);
}

/* P4-02: shots in flight after the killing hit still score, but can't give
 * a life, start a combo or drop random capsules / medals. */
static void test_posthumous_kills(void)
{
    World w;
    Input in;
    /* Last life, 5 points short of the first extra life. */
    playing_game(&w, &in, 109);
    w.lives = 1;
    w.score = 19995;
    w.kills_since_drop = 100000;   /* without the gate, this kill would surely drop a capsule */
    posthumous_kill(&w, &in);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.lives == 0);
    int kills = 0, drops = 0, lives_gained = 0, combos = 0;
    for (int t = 0; t < 3 * GAME_TICK_RATE && w.phase != PHASE_GAME_OVER; t++) {
        tick_held(&w, &in, false);
        kills        += count_events_of(&w, EVT_ENEMY_KILLED, -1);
        drops        += count_events_of(&w, EVT_PICKUP_DROPPED, -1);
        lives_gained += count_events_of(&w, EVT_EXTRA_LIFE, -1);
        combos       += count_events_of(&w, EVT_COMBO_CHANGED, -1);
        CHECK(w.lives == 0 && w.combo.level == 1);
    }
    CHECK(kills == 5 && w.score >= 20005);          /* the kills still score (plainly, x1)... */
    CHECK(drops == 0 && lives_gained == 0 && combos == 0 && pickups_count(&w.pickups) == 0);
    CHECK(w.phase == PHASE_GAME_OVER);              /* ...and the game still ends */

    /* With lives left, the life isn't lost: it's paid when the ship returns. */
    playing_game(&w, &in, 109);
    w.lives = 2;
    w.score = 19995;
    posthumous_kill(&w, &in);
    CHECK(w.phase == PHASE_PLAYER_DEAD && w.lives == 1);
    lives_gained = 0;
    while (w.phase == PHASE_PLAYER_DEAD) {
        tick_held(&w, &in, false);
        lives_gained += count_events_of(&w, EVT_EXTRA_LIFE, -1);
    }
    CHECK(w.phase == PHASE_PLAYING && w.lives == 2 && lives_gained == 1 && w.next_life_score == 70000);
}

/* The new events have names and the right sounds. */
static void test_sounds(void)
{
    SfxId id;
    float volume, pan;
    GameEvent e = { .type = EVT_SHOT_FIRED, .value = WEAPON_LASER, .x = 960.0f };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_PLAYER_LASER);
    e.value = WEAPON_BASIC;
    float basic_volume = 0.0f;
    CHECK(sound_for_event(&e, &id, &basic_volume, &pan) && id == SFX_PLAYER_SHOT);
    e.value = WEAPON_RAPID;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_PLAYER_SHOT && volume < basic_volume);
    e = (GameEvent){ .type = EVT_POWERUP_COLLECTED };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_POWERUP);
    e.type = EVT_POWERUP_EXPIRED;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_POWER_DOWN);
    e.type = EVT_PICKUP_DROPPED;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_PICKUP_DROP);
    CHECK(event_type_from_name("powerup_collected") == EVT_POWERUP_COLLECTED);
    CHECK(event_type_from_name("pickup_dropped") == EVT_PICKUP_DROPPED);
    CHECK(event_type_from_name("powerup_expired") == EVT_POWERUP_EXPIRED);
    e = (GameEvent){ .type = EVT_SPECIAL_USED, .value = PICKUP_BOMB };
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SMART_BOMB);
    e.value = PICKUP_SLOWMO;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SLOWMO);
    e.value = PICKUP_SHIELD;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SPECIAL_USE);
    e.type = EVT_SHIELD_BROKEN;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_SHIELD_BREAK);
    e.type = EVT_SPECIAL_DENIED;
    CHECK(sound_for_event(&e, &id, &volume, &pan) && id == SFX_DENIED);
    for (int t = 0; t < EVT_COUNT; t++) CHECK(event_type_name((EventType)t) != NULL);   /* every event is named */
}

/* M14 review: the extra-life cap is the ship's own starting lives + 2, so
 * a ship that starts with one fewer (the Strider) can't earn it back. */
static void test_lives_cap_per_ship(void)
{
    for (int s = 0; s < SHIP_COUNT; s++) {
        static World w;
        GameSetup setup = { .mode = MODE_CLASSIC, .difficulty = DIFFICULTY_NORMAL, .seed = 31, .classic = &g_classic,
                            .ship = (ShipType)s };
        world_start(&w, &setup);
        const int start = w.lives;
        Input in;
        memset(&in, 0, sizeof in);
        for (int k = 0; k < 6; k++) {
            pickups_spawn(&w.pickups, w.player.pos, PICKUP_ONE_UP);
            tick_held(&w, &in, false);
        }
        CHECK(w.lives == start + 2);
    }
}

/* M14 review: the HUD's "MEDAL n" shows what the next medal really pays,
 * MEDALS upgrade included (it used to ignore the upgrade). */
static void test_next_medal_value(void)
{
    static World w;
    Input in;
    game_with_upgrade(&w, &in, UPG_MEDALS, 1);
    w.medal_chain = 2;
    int shown = world_next_medal_value(&w);
    pickups_spawn(&w.pickups, w.player.pos, PICKUP_MEDAL);
    tick_held(&w, &in, false);
    CHECK(shown == 450 && count_events_of(&w, EVT_MEDAL_COLLECTED, shown) == 1);
}

int main(void)
{
    printf("test_bonuses\n");
    if (!test_load_classic()) return 1;
    test_combo();
    test_extra_lives();
    test_medals();
    test_carrier();
    test_upgrade_offers();
    test_upgrade_pick();
    test_upgrade_effects();
    test_landing_restart();
    test_posthumous_kills();
    test_sounds();
    test_lives_cap_per_ship();
    test_next_medal_value();
    return test_finish();
}
