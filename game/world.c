/* =============================================================================
 * game/world.c: the World's lifecycle, phases and main update
 *
 * The World is the whole game state of one run. This file starts games and
 * waves, runs the phase machine (intro, playing, death, upgrade, bonus,
 * game over), keeps score, and calls the other world_*.c files in order
 * from world_update. M14 split the rest out:
 *   world_enemies.c  enemy fire, dives, bombs, escorts, Elites, landings
 *   world_hazards.c  mines, missiles, bombs on the ground, wave events
 *   world_boss.c     the boss fight seen from the World
 *   world_collide.c  shots against everything, walls and their debris
 *   world_powerups.c drops, specials, combo, upgrades
 * ============================================================================= */

#include "game/world.h"
#include <string.h>
#include "core/config.h"
#include "game/wavegen.h"
#include "game/world_internal.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

/* Screen shake and hit-stop. */
/* Effect colours (particles). The shot colours are in world_draw.c. */
static const Color PLAYER_TRAIL = { 0.4f, 1.1f, 1.0f, 0.8f };
static const Color ENEMY_TRAIL  = { 1.1f, 0.45f, 0.12f, 0.8f };
/* How long each trail segment lasts, which sets the trail's length. The
 * player's shots are faster, so their trail is kept shorter. */
static void reset_walls(World *w);   /* defined below; declared here so restart_wave can call it */

static const Color SPARK_CYAN   = { 0.3f, 1.0f, 0.95f, 1.0f };

/* ---------------------------------------------------------------------------
 * Phase and game flow helpers
 * --------------------------------------------------------------------------- */

/* Shake: "trauma" adds up from hits and fades away. The visible shake is
 * trauma SQUARED, so small bumps stay subtle while big hits really kick. */
void world_add_trauma(World *w, float amount)
{
    shake_add(&w->shake, amount, tune.shake_trauma_max);
}

/* Fills in an event with a snapshot of the game right now. A "compound
 * literal" with designated initialisers: fields not named are zero. */
GameEvent world_make_event(const World *w, EventType type, int value, float x)
{
    return (GameEvent){
        .type       = type,
        .value      = value,
        .x          = x,
        .wave       = w->wave,
        .lives      = w->lives,
        .score      = w->score,
        .difficulty = (int)w->difficulty,
        .mode       = (int)w->mode,
        .cheated    = w->cheated || w->demo,   /* a demo's events never count either */
    };
}

/* Reports that something happened. Who reacts (sounds, achievements) is
 * none of the rules' business. If the queue is full the event is dropped
 * and counted in events.dropped (the tests check that stays 0). */
void world_emit(World *w, EventType type, int value, float x)
{
    GameEvent e = world_make_event(w, type, value, x);
    events_push(&w->events, &e);
}

static void set_phase(World *w, WorldPhase phase)
{
    w->phase      = phase;
    w->phase_time = 0.0f;
    if (phase == PHASE_GAME_OVER) {
        /* Shots and hazards aren't updated on the game-over screen, so a
         * bullet, a falling bomb or a growing blast would hang there frozen
         * behind the banner: remove them. (Particles keep playing out.) */
        hazards_clear(&w->hazards);
        shots2d_clear(&w->player_bullets);
        shots2d_clear(&w->enemy_bullets);
        pickups_clear(&w->pickups);
        w->carrier.active = false;
    }
}

/* The difficulty profile for this session (a pointer into a static table). */
const BulwarkDifficulty *world_profile(const World *w)
{
    return bulwark_difficulty(w->difficulty);
}

/* Puts the current wave's formation at the top of the screen, scaled for
 * the difficulty. Used by start_wave, and by the infinite-lives cheat to
 * restart a wave whose invaders landed. */
static void spawn_formation(World *w)
{
    shots2d_clear(&w->enemy_bullets);
    hazards_clear(&w->hazards);
    formation_spawn(&w->formation, &w->wave_def, wave_pressure(w->wave, w->difficulty));
    w->formation.base_speed *= world_profile(w)->enemy_speed;
    w->formation.dive_scale  = world_profile(w)->enemy_speed;
    unsigned mods = w->wave_def.modifiers;
    if (mods & WAVE_MOD_FAST) {
        w->formation.base_speed *= tune.wave_mod_fast_speed;
        w->formation.dive_scale *= tune.wave_mod_fast_dive;
    }
    if (mods & WAVE_MOD_LOW) {
        w->formation.origin.y += 2.0f * tune.wave_low_orbit_row_drop;   /* two rows' worth of the later-wave start drop */
        w->formation.prev_origin = w->formation.origin;
    }
    /* M11: the enemies fly in (after the LOW ORBIT shift: they aim for
     * their real slots). Firing and dives wait until they're all in. */
    formation_begin_entry(&w->formation, w->wave_def.entry);
    w->enemy_fire_timer = tune.wave_first_fire_delay;
    w->dive_timer       = tune.wave_first_dive_delay;   /* a moment's peace before the first dive */
}

static void restart_wave(World *w)
{
    spawn_formation(w);
    world_setup_wave_event(w);   /* M11: the wave's event comes again too */
    reset_walls(w);
    powerups_wave_restarted(w);   /* carrier and START SHIELDED, like a wave start (review P4-01) */
    world_emit(w, EVT_WAVE_STARTED, 1, CENTER_X);
}

/* Fills w->wave_def with the current wave: from the Classic list in Classic
 * mode, otherwise (or if there is no Classic list) from the generator. */
static void load_wave_def(World *w)
{
    const WaveDef *def = NULL;
    if (w->mode == MODE_CLASSIC && w->classic != NULL) {
        def = wave_set_get(w->classic, w->wave);   /* NULL if the set is empty */
    }
    if (def != NULL) {
        w->wave_def = *def;   /* copy the whole struct out of the set */
    } else {
        wavegen_build(&w->wave_def, w->wave_seed, w->wave, w->difficulty);
    }
}

/* Walls/feature: this wave's wall tier: the one the wave asks for, or
 * the automatic one for its number (better walls as the waves go on). */
WallTier world_wall_tier(const World *w)
{
    return (w->wave_def.walls != WALL_AUTO) ? w->wave_def.walls : wall_tier_for_wave(w->wave);
}

/* Walls stage 2: builds this wave's walls: its tier, layout and whether
 * they slide (SHIFTING COVER). Shared with the REPAIR special. */
void world_build_walls(World *w)
{
    barriers_build(&w->barriers, WORLD_BARRIER_Y, powerups_wall_hp(w), world_wall_tier(w),   /* + TOUGHER WALLS */
                   w->wave_def.layout, (w->wave_def.modifiers & WAVE_MOD_SHIFT) != 0);
}

/* Fresh walls for the current wave (none on a NO COVER wave). */
static void reset_walls(World *w)
{
    world_build_walls(w);
    if (w->wave_def.modifiers & WAVE_MOD_NO_COVER) {
        memset(&w->barriers, 0, sizeof w->barriers);   /* all-zero Barriers = no walls at all */
    }
}

static void start_wave(World *w)
{
    w->wave++;
    w->wave_life_lost    = false;
    w->wave_shots_missed = 0;
    shots2d_clear(&w->player_bullets);
    memset(&w->boss, 0, sizeof w->boss);   /* BOSS_NONE */
    load_wave_def(w);
    if (w->wave_def.kind == WAVE_BOSS) {
        world_start_boss(w);
    } else {
        spawn_formation(w);
    }
    reset_walls(w);   /* fresh walls every wave */
    /* A better tier than any before in this game: say so (banner + sound).
     * Not for the first walls of a game, and not on a NO COVER wave (no
     * walls to show); the tier is then announced on the next wave. */
    w->walls_upgraded   = WALL_AUTO;
    w->walls_new_layout = false;
    if (w->barriers.cw.wall_count > 0) {
        if (w->wall_tier_best != WALL_AUTO && w->barriers.tier > w->wall_tier_best) {
            w->walls_upgraded = w->barriers.tier;
            world_emit(w, EVT_WALLS_UPGRADED, (int)w->barriers.tier, CENTER_X);
        }
        /* Stage 2: a new layout is named too (not the first walls). */
        w->walls_new_layout = (w->wall_tier_best != WALL_AUTO && w->barriers.layout != w->wall_layout_last);
        w->wall_layout_last = w->barriers.layout;
        if (w->barriers.tier > w->wall_tier_best) w->wall_tier_best = w->barriers.tier;
    }
    world_setup_wave_event(w);
    powerups_wave_started(w);
    world_emit(w, EVT_WAVE_STARTED, 0, CENTER_X);
    set_phase(w, PHASE_WAVE_INTRO);
}

/* The bonus stage after a boss (M11 stage 5): flights of enemies cross the
 * screen; nothing shoots back and nothing can hurt the ship. The walls go
 * (they would only block the shots; the next wave rebuilds them), and so
 * do any enemy shots and bombs still in the air. */
static void start_bonus(World *w)
{
    int number = w->bonus.number + 1;
    memset(&w->bonus, 0, sizeof w->bonus);
    w->bonus.number = number;
    memset(&w->boss, 0, sizeof w->boss);   /* BOSS_NONE: the beaten boss is gone */
    formation_bonus(&w->formation, number, &w->rng);
    shots2d_clear(&w->enemy_bullets);
    shots2d_clear(&w->player_bullets);
    hazards_clear_bombs(&w->hazards);
    cellwall_erase_box(&w->barriers.cw, vec2(CENTER_X, (float)GAME_HEIGHT * 0.5f), vec2(4000.0f, 4000.0f));
    w->carrier.active = false;
    wave_event_reset(&w->wevent, WEVENT_NONE, 0.0f);   /* no meteors in a bonus stage */
    w->overheat = 0.0f;
    if (w->slowmo_time > 0.0f) {   /* no slow-mo either: it would make the flights easy (and its clock only runs in PLAYING) */
        w->slowmo_time = 0.0f;
        world_emit(w, EVT_POWERUP_EXPIRED, PICKUP_SLOWMO, w->player.pos.x);
    }
    world_emit(w, EVT_BONUS_STARTED, number, CENTER_X);
    set_phase(w, PHASE_BONUS);
}

/* Every flyer is shot down or gone: tally up, then show the score card. */
static void end_bonus(World *w)
{
    BonusStage *b = &w->bonus;
    b->perfect = (b->hits == BONUS_GROUPS * BONUS_GROUP_SIZE);
    if (b->perfect) {
        b->points += tune.bonus_perfect_points;
        world_add_score(w, tune.bonus_perfect_points);
        world_add_trauma(w, tune.shake_bonus_perfect);
    }
    GameEvent ended = world_make_event(w, EVT_BONUS_ENDED, b->hits, CENTER_X);
    ended.perfect = b->perfect;
    events_push(&w->events, &ended);
    set_phase(w, PHASE_BONUS_RESULT);
}

int world_start_lives(const World *w)
{
    return SDL_max(world_profile(w)->lives + ship_def(w->ship)->lives_delta, 1);   /* M11: the Strider has one fewer */
}

static void start_new_game(World *w)
{
    w->score = 0;
    memset(&w->bonus, 0, sizeof w->bonus);   /* no bonus stages yet this game */
    w->lives = world_start_lives(w);
    /* Walls: a new game announces every tier again (M14 review: "play
     * again" kept the last game's best tier, so no WALLS UPGRADED banner). */
    w->wall_tier_best   = WALL_AUTO;
    w->wall_layout_last = WALL_LAYOUT_STANDARD;
    w->wave  = 0;            /* start_wave() bumps this to 1 */
    w->bosses_met = 0;
    if (w->mode == MODE_DAILY) {
        /* Every Daily attempt is the same run: same waves AND the same
         * random choices (as long as the player does the same things). */
        rng_seed(&w->rng, w->run_seed, 1);
        w->wave_seed = w->run_seed;
    } else {
        /* A fresh generator seed for every game, taken from the gameplay
         * RNG (itself seeded by world_start, so tests stay repeatable).
         * Two 32-bit draws glued into 64 bits: the first is shifted up
         * into the top half, then OR-ed with the second. Two separate
         * statements on purpose: in 'f() << 32 | f()' C doesn't say which
         * call runs first, so two compilers could build different seeds. */
        Uint64 high = rng_u32(&w->rng);
        Uint64 low  = rng_u32(&w->rng);
        w->wave_seed = (high << 32) | low;
    }
    /* The drop stream follows the game's seed (stream 2, so it never
     * matches the gameplay stream): a Daily run drops the same capsules
     * for the same kills every attempt. */
    rng_seed(&w->drop_rng, w->wave_seed, 2);
    w->kills_since_drop = 0;
    w->drops_since_bomb = 0;
    powerups_new_game(w);
    /* A new game is clean, unless infinite lives is still switched on. */
    w->cheated = w->cheat_infinite_lives || w->cheat_ship;
    w->assisted = w->speed_percent < 100;   /* "play again" at a slow speed is assisted from the start */
    player_init(&w->player, w->ship);
    powerups_apply_upgrades(w);   /* none yet in a new game: sets the plain values */
    world_emit(w, EVT_GAME_STARTED, 0, CENTER_X);
    start_wave(w);
}

/* Adds points, scaled by the difficulty (Easy halves them, Insane doubles).
 * '+ 0.5f' before the int cast rounds to the nearest whole point. */
void world_add_score(World *w, int points)
{
    int scaled = run_points(points, world_profile(w)->score_multiplier);
    w->score += scaled;
    if (w->score > w->hi_score && world_hiscore_counts(w)) {   /* cheated or slowed scores never become the hi-score */
        w->hi_score = w->score;
    }
    world_emit(w, EVT_SCORE_CHANGED, scaled, CENTER_X);
    powerups_check_extra_life(w);   /* after SCORE_CHANGED, so the events read in order */
}

static void bonus_flyer_destroyed(World *w, const Enemy *e, Vec2 pos)
{
    particles_explosion(&w->particles, pos, enemy_color(e->type));
    /* Its own event, not ENEMY_KILLED: the flyers only LOOK like enemy
     * types, so they mustn't count towards kill stats and achievements. */
    world_emit(w, EVT_BONUS_HIT, (int)e->type, pos.x);
    world_add_trauma(w, tune.shake_bonus_hit);
    BonusStage *b = &w->bonus;
    b->hits++;
    b->points += tune.bonus_hit_points;
    world_add_score(w, tune.bonus_hit_points);
    if (e->group >= 0 && e->group < BONUS_GROUPS && ++b->group_hits[e->group] == BONUS_GROUP_SIZE) {
        /* The whole flight: a bonus, and a shower of gold sparks. */
        b->points += tune.bonus_group_points;
        world_add_score(w, tune.bonus_group_points);
        particles_sparks(&w->particles, pos, pickup_color(PICKUP_MEDAL), tune.fx_sparks_bonus_group, 0.0f);
        world_emit(w, EVT_BONUS_GROUP, e->group, pos.x);
    }
}

void world_enemy_destroyed(World *w, Enemy *e, Vec2 pos, EnemyState state, bool can_drop)
{
    if (state == ENEMY_FLYBY) {
        bonus_flyer_destroyed(w, e, pos);
        return;
    }
    particles_explosion(&w->particles, pos, enemy_color(e->type));
    world_emit(w, EVT_ENEMY_KILLED, (int)e->type, pos.x);
    world_add_trauma(w, tune.shake_enemy_killed);
    /* The combo multiplies kill points (only kill points). */
    world_add_score(w, enemy_score(e->type, state) * powerups_register_kill(w));
    if (e->type == ENEMY_ELITE) {
        powerups_drop(w, pos);   /* M11: an Elite always drops a capsule, however it died */
    } else if (can_drop) {
        powerups_maybe_drop(w, pos, e->type);
    }
    if (e->type == ENEMY_SPLITTER) {
        Enemy *parts[2];
        int made = formation_split(&w->formation, pos, parts);
        for (int p = 0; p < made; p++) {
            world_emit(w, EVT_ENEMY_SPAWNED, (int)parts[p]->type, parts[p]->pos.x);
        }
    }
}

void world_start(World *w, const GameSetup *setup)
{
    /* A COPY first: 'setup' may point at w->setup itself (the engine's Debug
     * scenes start the World again from its own setup), and the next line
     * wipes the whole World. From here on only the copy is read. */
    const GameSetup copy = *setup;
    setup = &copy;
    memset(w, 0, sizeof *w);
    w->setup = copy;
    /* Store valid values even if the setup's were out of range. */
    Difficulty difficulty = setup->difficulty;
    w->difficulty = (difficulty >= 0 && difficulty < DIFFICULTY_COUNT) ? difficulty : DIFFICULTY_NORMAL;
    w->mode       = (setup->mode >= 0 && setup->mode < MODE_COUNT) ? setup->mode : MODE_CLASSIC;
    w->run_seed   = setup->seed;
    /* The engine starts games without knowing about wave files: NULL means
     * the game's own Classic waves (loaded once, on first use). */
    w->classic    = setup->classic != NULL ? setup->classic : wave_classic_default();
    w->shake_strength = 1.0f;
    w->shake.wobble     = SHAKE_WOBBLE_LAYERED;   /* the shake's style: two waves per axis, trauma kept at 0 or more */
    w->shake.floor_zero = true;
    space_init(&w->space);   /* M12: the view behind the game (visual only) */
    rng_seed(&w->rng, setup->seed, 1);
    particles_init(&w->particles, setup->seed);
    /* The cheat switch must be set BEFORE start_new_game: that's where the
     * "game started" and "wave 1" events are emitted, and each event copies
     * w->cheated at that moment. Set afterwards, they'd say "not cheated". */
    w->cheat_infinite_lives = setup->infinite_lives;
    w->speed_percent = (setup->speed_percent > 0) ? setup->speed_percent : 100;
    w->demo          = setup->demo;
    w->cheat_ship    = setup->cheat_ship;
    w->ship          = (setup->ship >= 0 && setup->ship < SHIP_COUNT) ? setup->ship : SHIP_VANGUARD;
    start_new_game(w);
}

void world_set_speed(World *w, int percent)
{
    w->speed_percent = SDL_clamp(percent, 1, 100);
    if (w->speed_percent < 100) {
        w->assisted = true;   /* sticky until the next new game */
    }
}

bool world_hiscore_counts(const World *w)
{
    return !w->cheated && !w->assisted && !w->demo;
}

void world_apply_autofire(const World *w, Input *input)
{
    if (w->phase != PHASE_PLAYING && w->phase != PHASE_BONUS) return;
    input_autofire(input, ACTION_FIRE, true);   /* pressed every tick: the basic gun fires per PRESS, one every tick it's ready */
}

/* Brings the ship back after a death, where it died, blinking (invulnerable)
 * for a moment. */
static void respawn_player(World *w)
{
    float x = w->player.pos.x;
    player_init(&w->player, w->ship);
    powerups_apply_upgrades(w);          /* upgrades survive deaths */
    w->player.pos.x = x;                 /* respawn where you died */
    w->player.prev_pos = w->player.pos;
    w->player.invuln_timer = world_profile(w)->respawn_invuln;
}

/* 'cause' goes out as the EVT_PLAYER_HIT value: 0 = shot or rammed,
 * 1 = the invaders landed, 2 = a bomb, blast or missile, 3 = a boss beam. */
static void kill_player(World *w, int cause)
{
    if (!w->cheat_infinite_lives) {
        w->lives--;
    }
    w->wave_life_lost = true;
    w->death_pos = w->player.pos;
    particles_player_explosion(&w->particles, w->death_pos);
    world_emit(w, EVT_PLAYER_HIT, cause, w->death_pos.x);
    world_add_trauma(w, tune.shake_player_death);
    w->hitstop_ticks = tune.hitstop_player_death;
    shots2d_clear(&w->enemy_bullets);   /* give the player a clean slate */
    hazards_clear_bombs(&w->hazards);
    /* M11: the wave event is over for this life (meteors gone too): nothing
     * carries on through the death or freezes behind a game-over banner. */
    wave_event_reset(&w->wevent, WEVENT_NONE, 0.0f);
    w->overheat = 0.0f;
    w->formation.frozen = false;   /* an EMP ends with the life: divers can fly home */
    powerups_on_death(w);
    set_phase(w, PHASE_PLAYER_DEAD);
}

/* The ship was hit by a shot, a rammer, a hazard or a beam: the shield
 * (M9) takes it if it's up, otherwise the ship is destroyed. (Invaders
 * landing go straight to kill_player: a shield can't stop that.) */
static void player_hit(World *w, int cause)
{
    if (!powerups_absorb_hit(w)) {
        kill_player(w, cause);
    }
}

/* ---------------------------------------------------------------------------
 * Developer cheats
 * --------------------------------------------------------------------------- */

void world_cheat_set_infinite_lives(World *w, bool on)
{
    run_cheat_switch(&w->cheat_infinite_lives, &w->cheated, on);   /* cheated stays set until the next new game */
}

void world_cheat_set_immortal(World *w, bool on)
{
    w->cheat_immortal = on;
    world_cheat_set_infinite_lives(w, on);
}

void world_cheat_clear_wave(World *w)
{
    const bool plain = w->phase == PHASE_PLAYING && w->wave_def.kind != WAVE_BOSS && !boss_active(&w->boss);
    if (!plain) {
        world_cheat_skip_wave(w);   /* a boss, a bonus stage, an intro: on to the next wave */
        return;
    }
    w->cheated = true;
    for (int i = 0; i < FORMATION_CAPACITY; i++) w->formation.enemies[i].alive = false;
    w->formation.alive_count = 0;   /* the next tick finds the wave empty and ends it the usual way */
}

void world_cheat_skip_wave(World *w)
{
    if (w->phase == PHASE_GAME_OVER) {
        return;
    }
    w->cheated = true;
    bool was_dead = (w->phase == PHASE_PLAYER_DEAD);
    if (was_dead) {
        /* Skipping while the wreck is still burning: bring the ship back
         * (with at least one life, or the next death would end the game
         * instantly) instead of waiting for the respawn. */
        w->lives = SDL_max(w->lives, 1);
        respawn_player(w);
    }
    /* No score and no EVT_WAVE_CLEARED: the wave wasn't really cleared.
     * start_wave clears the bullets, builds the next formation and emits
     * EVT_WAVE_STARTED, exactly as after a real clear. */
    start_wave(w);
    if (was_dead) {
        powerups_on_respawn(w);   /* the phase is WAVE_INTRO now: deferred extra life, if any */
    }
}

/* ---------------------------------------------------------------------------
 * Adaptive music (M10)
 * --------------------------------------------------------------------------- */

float world_music_intensity(const World *w)
{
    switch (w->phase) {
    case PHASE_GAME_OVER:   return tune.music_game_over;    /* the calm layer under the banner */
    case PHASE_UPGRADE:     return tune.music_upgrade;   /* a breather while choosing */
    case PHASE_BONUS:       return tune.music_bonus;    /* M11: lively, but nothing is dangerous */
    case PHASE_BONUS_RESULT: return tune.music_bonus_result;
    case PHASE_WAVE_INTRO:  return tune.music_wave_intro;
    case PHASE_PLAYER_DEAD: return tune.music_player_dead;
    case PHASE_PLAYING:     break;
    }
    /* A boss: from 0.6 in phase 1 to full in phase 3. */
    if (boss_active(&w->boss)) {
        return SDL_min(tune.music_boss_base + tune.music_boss_per_phase * (float)w->boss.phase, 1.0f);
    }
    /* A formation: the strongest of three dangers... */
    float low = 0.0f;   /* how far down the invaders are: 0 at the top third, 1 at the ship */
    if (w->formation.alive_count > 0) {
        float lowest = formation_lowest_y(&w->formation);
        low = clampf((lowest - tune.music_low_top_y) / (w->player.pos.y - tune.music_low_top_y), 0.0f, 1.0f);
    }
    float shots = clampf((float)shots2d_count(&w->enemy_bullets) / tune.music_shots_full, 0.0f, 1.0f);
    float left  = 0.0f;   /* the last few enemies of the grid speed up: so does the music */
    if (w->formation.grid_count > 0) {
        left = 1.0f - clampf((float)w->formation.alive_count / ((float)w->formation.grid_count * tune.music_grid_left_frac), 0.0f, 1.0f);
    }
    float danger = SDL_max(low, SDL_max(shots, left));
    /* ...on top of a base, plus a push on the last life. */
    float level = tune.music_base + tune.music_danger_weight * danger + (w->lives == 1 ? tune.music_last_life : 0.0f);
    return clampf(level, 0.0f, 1.0f);
}

/* ---------------------------------------------------------------------------
 * Update
 * --------------------------------------------------------------------------- */

/* M12: how fast the fleet flies past the stars, and the mood. Between waves
 * it warps (the intro); a bonus stage is a steady warp; a boss fight slows
 * everything to an ominous crawl; game over drifts to a halt. */
static void update_space(World *w, float dt)
{
    SpaceMood mood   = SPACE_PLAY;
    float     target = 1.0f;
    switch (w->phase) {
    case PHASE_WAVE_INTRO:   target = space_warp_curve(w->phase_time); break;
    case PHASE_BONUS:        target = tune.space_bonus_speed; mood = SPACE_BONUS; break;
    case PHASE_BONUS_RESULT: target = tune.space_bonus_result_speed; mood = SPACE_BONUS; break;
    case PHASE_PLAYER_DEAD:  target = tune.space_dead_speed; break;
    case PHASE_GAME_OVER:    target = tune.space_game_over_speed; break;
    case PHASE_UPGRADE:      target = tune.space_upgrade_speed; break;
    case PHASE_PLAYING:      break;
    }
    if (boss_active(&w->boss) && w->phase != PHASE_WAVE_INTRO) {
        mood   = SPACE_BOSS;
        target = SDL_min(target, tune.space_boss_speed);
    }
    space_update(&w->space, dt, target, w->player.pos.x, mood);
    space_set_sector(&w->space, SDL_max(w->wave - 1, 0) / tune.space_waves_per_planet);   /* a new planet every two waves */
    w->player.thrust = w->space.speed;   /* the ship's exhaust follows the warp (visual only) */
    /* M12: a hurt boss burns: smoke and embers from its damage spots,
     * about 11 puffs a second each (the effects' own random numbers). */
    Vec2 spots[4];
    int  n = boss_damage_spots(&w->boss, spots);
    for (int k = 0; k < n; k++) {
        if (rng_float01(&w->particles.rng) < dt * tune.boss_smoke_rate) particles_damage_puff(&w->particles, spots[k]);
    }
}

/* The ship flies and fires (with this tick's input), with the muzzle flash
 * and shot event, and the events for timed power-ups that just ran out
 * (their timers live in the Player). Shared by PLAYING and BONUS. */
static void update_ship(World *w, const Input *input, float dt)
{
    WeaponType weapon_before = w->player.weapon;
    bool       drones_before = w->player.drone_time > 0.0f;
    if (player_update(&w->player, input, &w->player_bullets, dt)) {
        Vec2 muzzle = vec2(w->player.pos.x, w->player.pos.y + tune.player_muzzle_y);
        particles_muzzle_flash(&w->particles, muzzle, SPARK_CYAN);
        world_emit(w, EVT_SHOT_FIRED, (int)w->player.weapon, muzzle.x);
    }
    if (weapon_before != WEAPON_BASIC && w->player.weapon == WEAPON_BASIC) {
        world_emit(w, EVT_POWERUP_EXPIRED, (int)pickup_for_weapon(weapon_before), w->player.pos.x);
    }
    if (drones_before && w->player.drone_time <= 0.0f) {
        world_emit(w, EVT_POWERUP_EXPIRED, PICKUP_DRONES, w->player.pos.x);
    }
}

static void update_wave_intro(World *w, const Input *input, float dt)
{
    player_update(&w->player, input, NULL, dt);   /* NULL: can move, can't fire */
    powerups_update(w, input, dt, true, false);    /* capsules can still be caught; no USE yet */
    formation_update(&w->formation, dt, false);
    world_update_boss(w, dt, false);                     /* flies in */
    if (w->phase_time >= tune.wave_intro_time) {
        set_phase(w, PHASE_PLAYING);
    }
}

/* Everything on the enemy side, on the enemy time step 'edt' (slower
 * during slow-mo, M9): the wave event, the formation, dives and bombs, the
 * boss, the carrier, hazards and enemy fire. */
static void update_enemy_side(World *w, float edt)
{
    world_update_wave_event(w, edt);
    /* M11: during an EMP every enemy is frozen: no marching, firing or diving. */
    bool emp = wave_event_active(&w->wevent, WEVENT_EMP);
    w->formation.frozen = emp;   /* every enemy stays exactly where it is (not sent home) */
    formation_update(&w->formation, edt, true);
    world_show_teleports(w);
    if (!emp) {
        world_update_dives(w, edt);
        world_update_diver_bombs(w, edt);
        world_update_escort_shots(w, edt);
        world_update_elite_fire(w, edt);
    }
    world_update_boss(w, edt, true);
    powerups_update_carrier(w, edt);
    world_update_hazards(w, edt);
    if (!emp) world_update_enemy_fire(w, edt);
}

/* The wave is empty: bonus points, then an upgrade pick and the bonus
 * stage after a boss (M9, M11), or straight to the next wave. */
static void clear_wave(World *w)
{
    GameEvent cleared = world_make_event(w, EVT_WAVE_CLEARED, 0, CENTER_X);
    cleared.flawless  = !w->wave_life_lost;
    cleared.perfect   = (w->wave_shots_missed == 0);
    events_push(&w->events, &cleared);
    /* Each modifier makes the wave harder, so it pays more. */
    float bonus = 1.0f + tune.wave_mod_bonus * (float)wave_mod_count(w->wave_def.modifiers);
    world_add_score(w, (int)((float)(tune.wave_clear_bonus * w->wave) * bonus + 0.5f));
    world_add_trauma(w, tune.shake_wave_clear);
    w->hitstop_ticks = tune.hitstop_wave_clear;
    if (w->wave_def.kind == WAVE_BOSS && powerups_offer_upgrades(w)) {
        set_phase(w, PHASE_UPGRADE);
    } else if (w->wave_def.kind == WAVE_BOSS) {
        start_bonus(w);
    } else {
        start_wave(w);
    }
}

static void update_playing(World *w, const Input *input, float dt)
{
    /* M11: a gun overheated by the solar flare can't fire for a while. */
    w->overheat = SDL_max(w->overheat - dt, 0.0f);
    /* A COPY of the input with the trigger let go: the ship still moves
     * and its power-up timer still runs, only the gun is silent. */
    Input jammed = *input;
    if (w->overheat > 0.0f) {
        jammed.down[ACTION_FIRE]    = false;
        jammed.pressed[ACTION_FIRE] = false;
    }
    update_ship(w, &jammed, dt);
    powerups_update(w, input, dt, true, true);

    /* Everything on the enemy side runs on 'edt': slower during slow-mo
     * (M9). The player, their shots and the effects keep real time. */
    float edt = powerups_enemy_dt(w, dt);
    update_enemy_side(w, edt);
    world_update_player_bullets(w, dt);
    shots2d_update(&w->enemy_bullets, edt, vec2((float)GAME_WIDTH, (float)GAME_HEIGHT), tune.bullet_offscreen_margin);
    world_emit_trails(w, &w->player_bullets, PLAYER_TRAIL, tune.player_trail_life);
    world_emit_trails(w, &w->enemy_bullets, ENEMY_TRAIL, tune.enemy_trail_life);

    world_collide_player_bullets(w);
    world_erase_barriers_under_enemies(w);

    if (w->formation.alive_count == 0 && !boss_active(&w->boss)) {
        clear_wave(w);
    } else if (formation_lowest_y(&w->formation) >= w->player.pos.y - tune.player_hit_h * 0.5f) {
        /* The invaders reached the player's row: it costs a life.
         * With lives left, the same wave starts again from the top of
         * the screen, with fresh walls; on the last life it's game over
         * (via the usual death, PHASE_PLAYER_DEAD). With the dev cheat
         * the life is free. */
        kill_player(w, 1);   /* 1 = the invaders landed */
        if (w->lives > 0) restart_wave(w);
    } else if (world_collide_enemy_bullets(w) || world_collide_enemy_bodies(w)) {
        player_hit(w, 0);
    } else if (world_collide_hazards(w)) {
        player_hit(w, 2);
    } else if (world_collide_boss_laser(w)) {
        player_hit(w, 3);
    } else {
        world_ground_free_enemies(w);
    }
}

static void update_player_dead(World *w, const Input *input, float dt)
{
    formation_update(&w->formation, dt, false);
    world_update_player_bullets(w, dt);
    world_emit_trails(w, &w->player_bullets, PLAYER_TRAIL, tune.player_trail_life);
    world_collide_player_bullets(w);   /* shots already in flight still count */
    world_update_boss(w, dt, false);   /* keeps moving (or finishes blowing up), holds fire */
    world_update_hazards(w, dt);       /* blasts finish their animation */
    powerups_update(w, input, dt, false, false); /* capsules keep falling; a wreck can't catch them */
    world_ground_free_enemies(w);
    if (w->phase_time >= tune.player_dead_time) {
        if (w->lives > 0) {
            respawn_player(w);
            set_phase(w, PHASE_PLAYING);
            powerups_on_respawn(w);   /* AFTER the phase change: owed wave shield, deferred extra life */
        } else {
            set_phase(w, PHASE_GAME_OVER);
            world_emit(w, EVT_GAME_OVER, 0, CENTER_X);
        }
    }
}

/* The ship flies and fires as usual; the specials stay in their slots (a
 * smart bomb would be no sport). */
static void update_bonus(World *w, const Input *input, float dt)
{
    update_ship(w, input, dt);
    powerups_update(w, input, dt, true, false);
    formation_update(&w->formation, powerups_enemy_dt(w, dt), true);
    for (int g = 0; g < BONUS_GROUPS; g++) {   /* the ones that got away */
        for (int k = 0; k < w->formation.flew_off[g]; k++) world_emit(w, EVT_ENEMY_ESCAPED, ENEMY_TYPE_COUNT, CENTER_X);
    }
    world_update_hazards(w, dt);       /* anything still fading out */
    world_update_player_bullets(w, dt);
    world_emit_trails(w, &w->player_bullets, PLAYER_TRAIL, tune.player_trail_life);
    world_collide_player_bullets(w);
    if (w->formation.alive_count == 0) end_bonus(w);
}

void world_update(World *w, const Input *input, float dt)
{
    events_clear(&w->events);   /* last tick's events have been dispatched by now */
    shake_decay(&w->shake, tune.trauma_decay, dt);

    /* Hit-stop: freeze EVERYTHING for a few ticks so a big hit "lands".
     * Only the shake keeps fading (above), which makes the freeze feel
     * like an impact rather than a stutter. */
    if (w->hitstop_ticks > 0) {
        w->hitstop_ticks--;
        return;
    }

    w->tick++;
    w->phase_time += dt;
    update_space(w, dt);   /* M12: the stars fly by (visual only: nothing below reads it) */

    /* Effects keep moving in every phase (an explosion plays out even
     * during game over). Updating them first means particles spawned
     * below start moving on the NEXT tick, from exactly where they spawned. */
    particles_update(&w->particles, dt);
    barriers_update(&w->barriers, dt);
    world_wall_debris(w);   /* cells broken last tick (or by a reset/bonus) break up */
    w->formation.drone_target_x = w->player.pos.x;   /* drones home in on the ship */

    switch (w->phase) {
    case PHASE_WAVE_INTRO:  update_wave_intro(w, input, dt);  break;
    case PHASE_PLAYING:     update_playing(w, input, dt);     break;
    case PHASE_PLAYER_DEAD: update_player_dead(w, input, dt); break;
    case PHASE_UPGRADE:
        /* Everything waits (capsules too) while the player chooses. */
        if (powerups_update_upgrade_pick(w, input)) {
            start_bonus(w);   /* upgrades only come after a boss: the bonus stage is next */
        }
        break;
    case PHASE_BONUS:       update_bonus(w, input, dt);       break;
    case PHASE_BONUS_RESULT:
        player_update(&w->player, input, NULL, dt);   /* can move, can't fire */
        powerups_update(w, input, dt, true, false);
        world_update_player_bullets(w, dt);
        if (w->phase_time >= tune.bonus_result_time) start_wave(w);
        break;
    case PHASE_GAME_OVER:
        formation_update(&w->formation, dt, false);
        world_update_boss(w, dt, false);   /* hovers on, holding fire */
        if (w->phase_time >= tune.game_over_input_delay && input_pressed(input, ACTION_FIRE)) {
            start_new_game(w);
        }
        break;
    }
}
