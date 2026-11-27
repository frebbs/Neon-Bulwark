/* =============================================================================
 * game/world.c: game rules: phases, collisions, scoring, waves
 *
 * Drawing the World lives in world_draw.c: this file only changes it.
 * The rules change the World and EMIT events (core/events.h) for whatever
 * happened. They never play sounds or touch achievements: the App hands the
 * events to its listeners after each tick.
 * ============================================================================= */

#include "game/world.h"

#include <string.h>
#include "core/config.h"
#include "game/wavegen.h"
#include "game/world_internal.h"   /* helpers shared with world_powerups.c */

#define WAVE_INTRO_TIME     1.8f
#define PLAYER_DEAD_TIME    1.6f
#define GAME_OVER_INPUT_DELAY 1.2f   /* ignore FIRE briefly so a held button doesn't skip the screen */
#define WAVE_CLEAR_BONUS    100      /* x wave number */

/* Screen shake and hit-stop. */
#define TRAUMA_DECAY         1.6f    /* trauma lost per second */
#define HITSTOP_PLAYER_DEATH 8       /* ticks frozen (8/60 s = 0.13 s) */
#define HITSTOP_WAVE_CLEAR   6

#define BOMB_BARRIER_RADIUS (34.0f * WORLD_SCALE)                 /* a bomb hitting a barrier blows out a chunk this big */
#define MISSILE_BARRIER_RADIUS (26.0f * WORLD_SCALE)
#define MINE_BARRIER_RADIUS    (40.0f * WORLD_SCALE)
#define MINE_BLAST_RADIUS     (105.0f * WORLD_SCALE)   /* a mine's air blast */
#define MINE_TRIGGER_RANGE    (150.0f * WORLD_SCALE)   /* the ship this close lights a mine */
#define MISSILE_SPEED         330.0f   /* x the difficulty's bullet speed */
#define DRONE_MAX               8      /* drones alive at once */
#define MISSILE_SCORE          25
#define MINE_SCORE             20

/* The boss (see start_boss and update_boss). */
#define BOSS_CORE_HP        150.0f   /* first boss on Normal, in damage points: a core hit does
                                        BOSS_CORE_DAMAGE (4), a hull hit 3..1 (boss.c), so about 38
                                        core hits (was 45 core-only hits before the hull counted) */
#define BOSS_TURRET_HP       10.0f   /* hits per turret, first boss, Normal */
#define BOSS_KILL_SCORE      1500    /* x tier */
#define BOSS_TURRET_SCORE    250
#define BOSS_SHOT_SPEED      430.0f  /* x the difficulty's bullet speed */

/* Effect colours (particles). The shot colours are in world_draw.c. */
static const Color PLAYER_TRAIL = { 0.4f, 1.1f, 1.0f, 0.8f };
static const Color ENEMY_TRAIL  = { 1.1f, 0.45f, 0.12f, 0.8f };
static const Color SPARK_ORANGE = { 1.0f, 0.6f, 0.2f, 1.0f };
static const Color SPARK_CYAN   = { 0.3f, 1.0f, 0.95f, 1.0f };
static const Color SPARK_PINK   = { 1.0f, 0.3f, 0.8f, 1.0f };
/* Blast rings: HDR (above 1.0) so they glow hard. Splitlings burst red-orange,
 * bombs hot pink (the bomb's own colour). */
static const Color BLAST_SPLIT  = { 2.2f, 0.7f, 0.25f, 1.0f };
static const Color BLAST_BOMB   = { 2.0f, 0.4f, 1.5f, 1.0f };
static const Color BLAST_MINE   = { 2.2f, 0.9f, 0.3f, 1.0f };
static const Color SPARK_GREEN  = { 0.3f, 1.0f, 0.6f, 1.0f };

/* How long each trail segment lasts, which sets the trail's length. The
 * player's shots are faster, so their trail is kept shorter. */
#define PLAYER_TRAIL_LIFE 0.072f
#define ENEMY_TRAIL_LIFE  0.12f

/* ---------------------------------------------------------------------------
 * Phase and game flow helpers
 * --------------------------------------------------------------------------- */

/* Shake: "trauma" adds up from hits and fades away. The visible shake is
 * trauma SQUARED, so small bumps stay subtle while big hits really kick. */
static void add_trauma(World *w, float amount)
{
    w->trauma = clampf(w->trauma + amount, 0.0f, 1.0f);
}

/* Fills in an event with a snapshot of the game right now. A "compound
 * literal" with designated initialisers: fields not named are zero. */
static GameEvent make_event(const World *w, EventType type, int value, float x)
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
static void emit(World *w, EventType type, int value, float x)
{
    GameEvent e = make_event(w, type, value, x);
    events_push(&w->events, &e);
}

#define CENTER_X ((float)GAME_WIDTH * 0.5f)

static void set_phase(World *w, WorldPhase phase)
{
    w->phase      = phase;
    w->phase_time = 0.0f;
    if (phase == PHASE_GAME_OVER) {
        /* Shots and hazards aren't updated on the game-over screen, so a
         * bullet, a falling bomb or a growing blast would hang there frozen
         * behind the banner: remove them. (Particles keep playing out.) */
        hazards_clear(&w->hazards);
        bullet_pool_clear(&w->player_bullets);
        bullet_pool_clear(&w->enemy_bullets);
        pickups_clear(&w->pickups);
        w->carrier.active = false;
    }
}

/* The difficulty profile for this session (a pointer into a static table). */
static const DifficultyProfile *profile(const World *w)
{
    return difficulty_profile(w->difficulty);
}

/* Puts the current wave's formation at the top of the screen, scaled for
 * the difficulty. Used by start_wave, and by the infinite-lives cheat to
 * restart a wave whose invaders landed. */
static void spawn_formation(World *w)
{
    bullet_pool_clear(&w->enemy_bullets);
    hazards_clear(&w->hazards);
    formation_spawn(&w->formation, &w->wave_def, wave_pressure(w->wave, w->difficulty));
    w->formation.base_speed *= profile(w)->enemy_speed;
    w->formation.dive_scale  = profile(w)->enemy_speed;
    unsigned mods = w->wave_def.modifiers;
    if (mods & WAVE_MOD_FAST) {
        w->formation.base_speed *= 1.35f;
        w->formation.dive_scale *= 1.15f;
    }
    if (mods & WAVE_MOD_LOW) {
        w->formation.origin.y += 2.0f * 30.0f;   /* two rows' worth of the later-wave start drop */
        w->formation.prev_origin = w->formation.origin;
    }
    /* M11: the enemies fly in (after the LOW ORBIT shift: they aim for
     * their real slots). Firing and dives wait until they're all in. */
    formation_begin_entry(&w->formation, w->wave_def.entry);
    w->enemy_fire_timer = 1.0f;
    w->dive_timer       = 3.0f;   /* a moment's peace before the first dive */
}

/* A boss wave: no formation, the Core Warden instead. Its tier counts the
 * bosses met this game (1, 2, 3...). Its health grows by 60% of the first
 * boss's for every boss after it, times the difficulty. */
static void start_boss(World *w)
{
    bullet_pool_clear(&w->enemy_bullets);
    hazards_clear(&w->hazards);
    formation_clear(&w->formation);
    w->formation.dive_scale = profile(w)->enemy_speed;   /* the Splitlings it releases */
    int   tier  = ++w->bosses_met;   /* add one, then use the new value */
    float scale = (1.0f + 0.6f * (float)(tier - 1)) * profile(w)->boss_hp;
    /* The variant changes the core's health differently for bosses without
     * parts (FORTIFIED has no parts to make tougher, so the core is). */
    const BossVariantInfo *v = boss_variant_info(w->wave_def.boss_variant);
    bool has_parts = boss_type_info(w->wave_def.boss_type)->part_count > 0;
    float core_scale = has_parts ? v->core_hp_scale : v->core_hp_scale_solo;
    int   core_hp   = (int)(BOSS_CORE_HP * scale * core_scale + 0.5f);
    int   turret_hp = (int)(BOSS_TURRET_HP * (1.0f + 0.25f * (float)(tier - 1)) * profile(w)->boss_hp
                            * v->part_hp_scale + 0.5f);
    boss_spawn(&w->boss, w->wave_def.boss_type, tier, w->wave_def.boss_variant, core_hp, turret_hp);
    emit(w, EVT_BOSS_APPEARED, tier, CENTER_X);
}

static void reset_walls(World *w);   /* defined below; declared here so restart_wave can call it */

/* The invaders landed and the player has lives left: the same wave again
 * from the top, with fresh walls. EVT_WAVE_STARTED (value 1 = a restart)
 * tells listeners the enemies were all replaced. */
static void setup_wave_event(World *w);   /* below: the wave's meteor shower / EMP / flare (M11) */

static void restart_wave(World *w)
{
    spawn_formation(w);
    setup_wave_event(w);   /* M11: the wave's event comes again too */
    reset_walls(w);
    powerups_wave_restarted(w);   /* carrier and START SHIELDED, like a wave start (review P4-01) */
    emit(w, EVT_WAVE_STARTED, 1, CENTER_X);
}

/* M11: this wave's event (if it has one) starts 8-14 s into the wave.
 * The random draw only happens for waves WITH an event, so waves without
 * one play out exactly as before. */
static void setup_wave_event(World *w)
{
    WaveEventType type = (w->wave_def.kind == WAVE_FORMATION) ? w->wave_def.event : WEVENT_NONE;
    float delay = (type != WEVENT_NONE) ? rng_float_range(&w->rng, 8.0f, 14.0f) : 0.0f;
    wave_event_reset(&w->wevent, type, delay);
    w->overheat = 0.0f;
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
    bullet_pool_clear(&w->player_bullets);
    memset(&w->boss, 0, sizeof w->boss);   /* BOSS_NONE */
    load_wave_def(w);
    if (w->wave_def.kind == WAVE_BOSS) {
        start_boss(w);
    } else {
        spawn_formation(w);
    }
    reset_walls(w);   /* fresh walls every wave */
    /* A better tier than any before in this game: say so (banner + sound).
     * Not for the first walls of a game, and not on a NO COVER wave (no
     * walls to show); the tier is then announced on the next wave. */
    w->walls_upgraded   = WALL_AUTO;
    w->walls_new_layout = false;
    if (w->barriers.wall_count > 0) {
        if (w->wall_tier_best != WALL_AUTO && w->barriers.tier > w->wall_tier_best) {
            w->walls_upgraded = w->barriers.tier;
            emit(w, EVT_WALLS_UPGRADED, (int)w->barriers.tier, CENTER_X);
        }
        /* Stage 2: a new layout is named too (not the first walls). */
        w->walls_new_layout = (w->wall_tier_best != WALL_AUTO && w->barriers.layout != w->wall_layout_last);
        w->wall_layout_last = w->barriers.layout;
        if (w->barriers.tier > w->wall_tier_best) w->wall_tier_best = w->barriers.tier;
    }
    setup_wave_event(w);
    powerups_wave_started(w);
    emit(w, EVT_WAVE_STARTED, 0, CENTER_X);
    set_phase(w, PHASE_WAVE_INTRO);
}

/* Bonus stage scoring (M11): a flat BONUS_HIT_POINTS a flyer (no combo,
 * no capsules), BONUS_GROUP_POINTS more for a whole flight, and
 * BONUS_PERFECT_POINTS for every one of them (given at the end). */
#define FLARE_BURN_CHANCE     0.25f   /* M11: the share of enemies the solar flare burns */
#define METEOR_SCORE          25      /* M11: a small meteor shot down... */
#define METEOR_BIG_SCORE      50      /* ...and a big one */
static const Color METEOR_SPARKS = { 1.6f, 0.8f, 0.35f, 1.0f };

#define BONUS_HIT_POINTS      100
#define BONUS_GROUP_POINTS    1000
#define BONUS_PERFECT_POINTS  10000
#define BONUS_RESULT_TIME     3.5f    /* seconds the score card shows */

static void add_score(World *w, int points);   /* defined below; declared here for end_bonus */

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
    bullet_pool_clear(&w->enemy_bullets);
    bullet_pool_clear(&w->player_bullets);
    hazards_clear_bombs(&w->hazards);
    barriers_erase_box(&w->barriers, vec2(CENTER_X, (float)GAME_HEIGHT * 0.5f), vec2(4000.0f, 4000.0f));
    w->carrier.active = false;
    wave_event_reset(&w->wevent, WEVENT_NONE, 0.0f);   /* no meteors in a bonus stage */
    w->overheat = 0.0f;
    if (w->slowmo_time > 0.0f) {   /* no slow-mo either: it would make the flights easy (and its clock only runs in PLAYING) */
        w->slowmo_time = 0.0f;
        emit(w, EVT_POWERUP_EXPIRED, PICKUP_SLOWMO, w->player.pos.x);
    }
    emit(w, EVT_BONUS_STARTED, number, CENTER_X);
    set_phase(w, PHASE_BONUS);
}

/* Every flyer is shot down or gone: tally up, then show the score card. */
static void end_bonus(World *w)
{
    BonusStage *b = &w->bonus;
    b->perfect = (b->hits == BONUS_GROUPS * BONUS_GROUP_SIZE);
    if (b->perfect) {
        b->points += BONUS_PERFECT_POINTS;
        add_score(w, BONUS_PERFECT_POINTS);
        add_trauma(w, 0.4f);
    }
    GameEvent ended = make_event(w, EVT_BONUS_ENDED, b->hits, CENTER_X);
    ended.perfect = b->perfect;
    events_push(&w->events, &ended);
    set_phase(w, PHASE_BONUS_RESULT);
}

static void start_new_game(World *w)
{
    w->score = 0;
    memset(&w->bonus, 0, sizeof w->bonus);   /* no bonus stages yet this game */
    w->lives = SDL_max(profile(w)->lives + ship_def(w->ship)->lives_delta, 1);   /* M11: the Strider has one fewer */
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
    emit(w, EVT_GAME_STARTED, 0, CENTER_X);
    start_wave(w);
}

/* Adds points, scaled by the difficulty (Easy halves them, Insane doubles).
 * '+ 0.5f' before the int cast rounds to the nearest whole point. */
static void add_score(World *w, int points)
{
    int scaled = (int)((float)points * profile(w)->score_multiplier + 0.5f);
    w->score += scaled;
    if (w->score > w->hi_score && world_hiscore_counts(w)) {   /* cheated or slowed scores never become the hi-score */
        w->hi_score = w->score;
    }
    emit(w, EVT_SCORE_CHANGED, scaled, CENTER_X);
    powerups_check_extra_life(w);   /* after SCORE_CHANGED, so the events read in order */
}

/* ---------------------------------------------------------------------------
 * Helpers shared with world_powerups.c (declared in world_internal.h). Thin
 * wrappers: inside this file the short static names stay in use.
 * --------------------------------------------------------------------------- */

void world_emit(World *w, EventType type, int value, float x) { emit(w, type, value, x); }
void world_add_score(World *w, int points)                    { add_score(w, points); }
void world_add_trauma(World *w, float amount)                 { add_trauma(w, amount); }
const DifficultyProfile *world_profile(const World *w)       { return profile(w); }

static void bonus_flyer_destroyed(World *w, const Enemy *e, Vec2 pos)
{
    particles_explosion(&w->particles, pos, enemy_color(e->type));
    /* Its own event, not ENEMY_KILLED: the flyers only LOOK like enemy
     * types, so they mustn't count towards kill stats and achievements. */
    emit(w, EVT_BONUS_HIT, (int)e->type, pos.x);
    add_trauma(w, 0.15f);
    BonusStage *b = &w->bonus;
    b->hits++;
    b->points += BONUS_HIT_POINTS;
    add_score(w, BONUS_HIT_POINTS);
    if (e->group >= 0 && e->group < BONUS_GROUPS && ++b->group_hits[e->group] == BONUS_GROUP_SIZE) {
        /* The whole flight: a bonus, and a shower of gold sparks. */
        b->points += BONUS_GROUP_POINTS;
        add_score(w, BONUS_GROUP_POINTS);
        particles_sparks(&w->particles, pos, pickup_color(PICKUP_MEDAL), 30, 0.0f);
        emit(w, EVT_BONUS_GROUP, e->group, pos.x);
    }
}

void world_enemy_destroyed(World *w, Enemy *e, Vec2 pos, EnemyState state, bool can_drop)
{
    if (state == ENEMY_FLYBY) {
        bonus_flyer_destroyed(w, e, pos);
        return;
    }
    particles_explosion(&w->particles, pos, enemy_color(e->type));
    emit(w, EVT_ENEMY_KILLED, (int)e->type, pos.x);
    add_trauma(w, 0.25f);
    /* The combo multiplies kill points (only kill points). */
    add_score(w, enemy_score(e->type, state) * powerups_register_kill(w));
    if (e->type == ENEMY_ELITE) {
        powerups_drop(w, pos);   /* M11: an Elite always drops a capsule, however it died */
    } else if (can_drop) {
        powerups_maybe_drop(w, pos, e->type);
    }
    if (e->type == ENEMY_SPLITTER) {
        Enemy *parts[2];
        int made = formation_split(&w->formation, pos, parts);
        for (int p = 0; p < made; p++) {
            emit(w, EVT_ENEMY_SPAWNED, (int)parts[p]->type, parts[p]->pos.x);
        }
    }
}

void world_start(World *w, const GameSetup *setup)
{
    memset(w, 0, sizeof *w);
    /* Store valid values even if the setup's were out of range. */
    Difficulty difficulty = setup->difficulty;
    w->difficulty = (difficulty >= 0 && difficulty < DIFFICULTY_COUNT) ? difficulty : DIFFICULTY_NORMAL;
    w->mode       = (setup->mode >= 0 && setup->mode < MODE_COUNT) ? setup->mode : MODE_CLASSIC;
    w->run_seed   = setup->seed;
    w->classic    = setup->classic;
    w->shake_strength = 1.0f;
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
    input->down[ACTION_FIRE]    = true;
    input->pressed[ACTION_FIRE] = true;   /* the basic gun fires per PRESS: one every tick it's ready */
}

/* ---------------------------------------------------------------------------
 * Enemy fire
 * --------------------------------------------------------------------------- */

static void update_enemy_fire(World *w, float dt)
{
    if (w->formation.entering > 0) return;   /* M11: nobody fires while the wave flies in */
    w->enemy_fire_timer -= dt;
    if (w->enemy_fire_timer > 0.0f) {
        return;
    }

    /* Later waves (and harder difficulties) fire more often and allow more
     * bullets on screen. */
    const DifficultyProfile *d = profile(w);
    bool  barrage     = (w->wave_def.modifiers & WAVE_MOD_BARRAGE) != 0;
    /* Later waves fire up to twice as often, with up to 7 shots on screen
     * (both levelling off: see wave_pressure). */
    float pressure    = wave_pressure(w->wave, w->difficulty);
    float wave_factor = (1.0f + pressure) * d->enemy_fire_rate * (barrage ? 1.5f : 1.0f);
    w->enemy_fire_timer = rng_float_range(&w->rng, 0.35f, 1.3f) / wave_factor;

    int max_bullets = SDL_max(2 + (int)SDL_roundf(5.0f * pressure) + d->extra_enemy_bullets + (barrage ? 2 : 0), 1);
    if (bullet_pool_count(&w->enemy_bullets) >= max_bullets) {
        return;
    }

    const Enemy *shooter = formation_pick_shooter(&w->formation, &w->rng);
    if (shooter == NULL) {
        return;
    }
    Vec2  from  = formation_enemy_pos(&w->formation, shooter);
    float speed = (520.0f + 200.0f * pressure) * d->enemy_bullet_speed;
    Vec2 muzzle = vec2(from.x, from.y + 24.0f);

    /* Up to 3 shots. Normal enemies fire one straight down; a Gunner fires
     * either one AIMED shot (at the player) or a 3-shot spread, at random. */
    Vec2 vels[3];
    int  count = 1;
    vels[0] = vec2(0.0f, speed);
    if (shooter->type == ENEMY_GUNNER) {
        if (rng_float01(&w->rng) < 0.5f) {
            /* Aimed: the direction to the player, scaled to 'speed'. Aimed
             * shots are a bit slower so they stay dodgeable. */
            Vec2  to  = vec2_sub(w->player.pos, muzzle);
            float len = vec2_length(to);
            if (len > 1.0f && to.y > 0.0f) {
                vels[0] = vec2_scale(to, speed * 0.85f / len);
            }
        } else {
            vels[0] = vec2(-0.28f * speed, speed * 0.96f);
            vels[1] = vec2(0.0f, speed);
            vels[2] = vec2(0.28f * speed, speed * 0.96f);
            count   = 3;
        }
    }

    bool fired = false;
    for (int i = 0; i < count; i++) {
        fired |= (bullet_spawn(&w->enemy_bullets, muzzle, vels[i]) != NULL);
    }
    if (fired) {
        particles_sparks(&w->particles, muzzle, SPARK_ORANGE, 4, 1.0f);   /* small downward puff */
        emit(w, EVT_ENEMY_FIRED, shooter->type, muzzle.x);
    }
}

/* Every few seconds a Diver peels off and swoops at the player. Later waves
 * dive more often, and more Divers may be out at once. */
static void update_dives(World *w, float dt)
{
    if (w->formation.entering > 0) return;   /* M11: no dives while the wave flies in */
    w->dive_timer -= dt;
    if (w->dive_timer > 0.0f) {
        return;
    }
    bool  storm       = (w->wave_def.modifiers & WAVE_MOD_DIVE_STORM) != 0;
    float pressure    = wave_pressure(w->wave, w->difficulty);
    float wave_factor = (1.0f + 0.8f * pressure) * profile(w)->enemy_fire_rate * (storm ? 2.0f : 1.0f);
    w->dive_timer = rng_float_range(&w->rng, 1.6f, 3.8f) / wave_factor;

    int max_divers = 1 + (int)SDL_roundf(2.0f * pressure) + (storm ? 2 : 0);
    if (formation_diving_count(&w->formation) >= max_divers) {
        return;
    }
    Enemy *diver = formation_launch_diver(&w->formation, &w->rng, w->player.pos.x);
    if (diver != NULL) {
        /* The difficulty decides how many bombs a Diver carries; the
         * formation code doesn't know about difficulty, so the World arms
         * it here. (Escorts carry one shot instead; Kamikazes ARE the bomb.) */
        if (diver->type == ENEMY_DIVER) {
            diver->bombs      = profile(w)->diver_bombs;
            diver->bomb_timer = 0.0f;
        }
        emit(w, EVT_ENEMY_DIVE, diver->type, diver->pos.x);
    }
}

/* A diving Diver lets a bomb go when it's roughly above the player and
 * still high enough for the player to see it coming (and dodge or shoot it). */
#define BOMB_DROP_RANGE_X   160.0f   /* how far to the side of the player it may drop  */
#define BOMB_MIN_HEIGHT     260.0f   /* minimum height above the player when dropped   */
#define BOMB_GAP            0.3f     /* seconds between two bombs from the same Diver  */
#define BOMB_MAX_FALL       520.0f   /* terminal speed, x the difficulty's bullet speed */

static void update_diver_bombs(World *w, float dt)
{
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_DIVER || e->state != ENEMY_DIVING || e->bombs <= 0) continue;
        e->bomb_timer -= dt;
        bool above  = SDL_fabsf(e->pos.x - w->player.pos.x) < BOMB_DROP_RANGE_X;
        bool high   = e->pos.y > 150.0f && e->pos.y < w->player.pos.y - BOMB_MIN_HEIGHT;
        if (e->bomb_timer > 0.0f || !above || !high) continue;

        /* The bomb starts with part of the Diver's speed, then gravity takes over. */
        Vec2 vel = vec2(e->vel.x * 0.4f, SDL_max(e->vel.y * 0.4f, 120.0f));
        Vec2 pos = vec2(e->pos.x, e->pos.y + 24.0f);
        if (hazards_drop_bomb(&w->hazards, pos, vel, BOMB_MAX_FALL * profile(w)->enemy_bullet_speed) != NULL) {
            e->bombs--;
            e->bomb_timer = BOMB_GAP;
            emit(w, EVT_BOMB_DROPPED, 0, pos.x);
        }
    }
}

/* An Escort (M11) fires its one shot on the way down, straight at the
 * ship, from the same kind of spot a Diver bombs from: roughly above it
 * and still high enough to dodge. */
static void update_escort_shots(World *w, float dt)
{
    const DifficultyProfile *d = profile(w);
    float speed = (520.0f + 200.0f * wave_pressure(w->wave, w->difficulty)) * d->enemy_bullet_speed * 0.85f;
    for (int k = 0; k < FORMATION_MAX; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_ESCORT || e->state != ENEMY_DIVING || e->bombs <= 0) continue;
        e->bomb_timer -= dt;
        bool above = SDL_fabsf(e->pos.x - w->player.pos.x) < 2.0f * BOMB_DROP_RANGE_X;
        bool high  = e->pos.y > 200.0f && e->pos.y < w->player.pos.y - BOMB_MIN_HEIGHT;
        if (e->bomb_timer > 0.0f || !above || !high) continue;
        Vec2  muzzle = vec2(e->pos.x, e->pos.y + 18.0f);
        Vec2  to     = vec2_sub(w->player.pos, muzzle);
        float len    = SDL_max(vec2_length(to), 1.0f);
        if (bullet_spawn(&w->enemy_bullets, muzzle, vec2_scale(to, speed / len)) != NULL) {
            e->bombs--;
            particles_sparks(&w->particles, muzzle, SPARK_ORANGE, 4, 1.0f);
            emit(w, EVT_ENEMY_FIRED, e->type, muzzle.x);
        }
    }
}

/* Elites (M11) fire on their own clock, whoever is below them: a fan of
 * three aimed shots after their core has glowed for a moment (the glow is
 * drawn from the same timer, so it's an honest warning). */
#define ELITE_BURST_MIN 2.6f
#define ELITE_BURST_MAX 3.8f
static void update_elite_fire(World *w, float dt)
{
    if (w->formation.entering > 0) return;
    const DifficultyProfile *d = profile(w);
    float pressure = wave_pressure(w->wave, w->difficulty);
    float speed    = (520.0f + 200.0f * pressure) * d->enemy_bullet_speed * 0.8f;
    for (int k = 0; k < FORMATION_MAX; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_ELITE || e->state != ENEMY_IN_FORMATION) continue;
        e->timer -= dt;
        if (e->timer > 0.0f) continue;
        e->timer = rng_float_range(&w->rng, ELITE_BURST_MIN, ELITE_BURST_MAX) / ((1.0f + 0.5f * pressure) * d->enemy_fire_rate);

        Vec2  from   = formation_enemy_pos(&w->formation, e);
        Vec2  muzzle = vec2(from.x, from.y + 30.0f * WORLD_SCALE);
        Vec2  to     = vec2_sub(w->player.pos, muzzle);
        float len    = SDL_max(vec2_length(to), 1.0f);
        Vec2  dir    = vec2_scale(to, 1.0f / len);
        bool  fired  = false;
        for (int s = -1; s <= 1; s++) {
            /* Turn the aim by -0.16, 0, +0.16 radians (about 9 degrees). */
            float a = 0.16f * (float)s, c = SDL_cosf(a), sn = SDL_sinf(a);
            Vec2  v = vec2((dir.x * c - dir.y * sn) * speed, (dir.x * sn + dir.y * c) * speed);
            fired |= (bullet_spawn(&w->enemy_bullets, muzzle, v) != NULL);
        }
        if (fired) {
            particles_sparks(&w->particles, muzzle, SPARK_PINK, 8, 1.0f);
            emit(w, EVT_ENEMY_FIRED, e->type, muzzle.x);
        }
    }
}

/* Teleporter jumps (M11) made in the last formation update: a burst of
 * sparks where it left and where it arrived, and a sound. */
static void show_teleports(World *w)
{
    for (int j = 0; j < w->formation.jumps; j++) {
        Color c = enemy_color(ENEMY_TELEPORTER);
        particles_sparks(&w->particles, w->formation.jump_from[j], c, 10, 0.0f);
        particles_sparks(&w->particles, w->formation.jump_to[j], c, 14, 0.0f);
        emit(w, EVT_ENEMY_TELEPORTED, ENEMY_TELEPORTER, w->formation.jump_to[j].x);
    }
}

/* Something hit the ground: start a blast there (the World owns the radius,
 * which depends on the difficulty). If the blast pool is full there is no
 * dangerous dome, so there's no flash, sound or shake either: what you see
 * and hear is always exactly what can hurt you. Returns whether it went off. */
static bool ground_blast(World *w, float x, Color color, int what)
{
    Vec2 at = vec2(x, WORLD_GROUND_Y);
    if (hazards_add_blast(&w->hazards, at, profile(w)->blast_radius, color) == NULL) {
        return false;   /* pool full (very rare): this one fizzles silently */
    }
    particles_sparks(&w->particles, at, color, 16, -1.0f);
    emit(w, EVT_BLAST, what, x);
    add_trauma(w, 0.3f);
    return true;
}

/* Moves bombs and blasts; bombs that reach the ground go off. */
/* A mine goes off: an air blast round it (and a chunk out of any wall it touches). */
static void explode_mine(World *w, Mine *m)
{
    m->alive = false;
    barriers_erase_circle(&w->barriers, m->pos, MINE_BARRIER_RADIUS);
    if (hazards_add_air_blast(&w->hazards, m->pos, MINE_BLAST_RADIUS, BLAST_MINE) != NULL) {
        particles_sparks(&w->particles, m->pos, BLAST_MINE, 18, 0.0f);
        emit(w, EVT_BLAST, 2, m->pos.x);
        add_trauma(w, 0.3f);
    }
}

static void update_mines_and_missiles(World *w)
{
    const Vec2 mine_size = vec2(MINE_HIT_SIZE, MINE_HIT_SIZE);
    for (int i = 0; i < MINE_MAX; i++) {
        Mine *m = &w->hazards.mines[i];
        if (!m->alive) continue;
        /* Lit by the ship coming near; goes off when its fuse runs out, or
         * at once on a wall or the ground. */
        if (!m->lit && vec2_length(vec2_sub(m->pos, w->player.pos)) < MINE_TRIGGER_RANGE) {
            m->lit  = true;
            m->fuse = MINE_FUSE;
        }
        bool on_wall   = barriers_hit_box(&w->barriers, m->pos, mine_size, 0, false) != NULL;
        bool on_ground = m->pos.y >= WORLD_GROUND_Y - 10.0f;
        if (on_wall || on_ground || (m->lit && m->fuse <= 0.0f)) {
            explode_mine(w, m);
        }
    }
    const Vec2 missile_size = vec2(MISSILE_HIT_SIZE, MISSILE_HIT_SIZE);
    for (int i = 0; i < MISSILE_MAX; i++) {
        Missile *m = &w->hazards.missiles[i];
        if (!m->alive) continue;
        if (barriers_hit_box(&w->barriers, m->pos, missile_size, 0, false) != NULL) {
            int removed = barriers_erase_circle(&w->barriers, m->pos, MISSILE_BARRIER_RADIUS);
            particles_sparks(&w->particles, m->pos, SPARK_PINK, 12, 0.0f);
            emit(w, EVT_BARRIER_BROKEN, removed, m->pos.x);
            m->alive = false;
        } else if (m->pos.y >= WORLD_GROUND_Y || m->age > MISSILE_LIFE ||
                   m->pos.x < -60.0f || m->pos.x > (float)GAME_WIDTH + 60.0f) {
            particles_sparks(&w->particles, m->pos, SPARK_ORANGE, 8, -1.0f);
            emit(w, EVT_BULLET_FIZZLE, 1, m->pos.x);
            m->alive = false;
        }
    }
}

static void update_hazards(World *w, float dt)
{
    hazards_update(&w->hazards, dt, w->player.pos);
    update_mines_and_missiles(w);
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &w->hazards.bombs[i];
        /* A bomb that hits a barrier blows a chunk out of it and is gone:
         * the wall took the hit, so no ground blast. damage 0 = just test. */
        if (b->alive && barriers_hit_box(&w->barriers, b->pos, vec2(BOMB_HIT_SIZE, BOMB_HIT_SIZE), 0, false) != NULL) {
            int removed = barriers_erase_circle(&w->barriers, b->pos, BOMB_BARRIER_RADIUS);
            particles_sparks(&w->particles, b->pos, SPARK_PINK, 14, 0.0f);
            particles_sparks(&w->particles, b->pos, SPARK_GREEN, 10, 0.0f);
            emit(w, EVT_BARRIER_BROKEN, removed, b->pos.x);
            add_trauma(w, 0.2f);
            b->alive = false;
            continue;
        }
        if (b->alive && b->pos.y >= WORLD_GROUND_Y - 6.0f) {
            b->alive = false;
            ground_blast(w, b->pos.x, BLAST_BOMB, 1);
        }
    }
}

/* Returns true if a bomb or a blast caught the player. */
static bool collide_hazards(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    const Vec2 player_size = vec2(PLAYER_HIT_W, PLAYER_HIT_H);
    const Vec2 bomb_size   = vec2(BOMB_HIT_SIZE, BOMB_HIT_SIZE);
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &w->hazards.bombs[i];
        if (b->alive && aabb_overlap(b->pos, bomb_size, w->player.pos, player_size)) {
            b->alive = false;
            return true;
        }
    }
    /* A missile hits the ship; a mine touching the ship goes off at once. */
    const Vec2 missile_size = vec2(MISSILE_HIT_SIZE, MISSILE_HIT_SIZE);
    for (int i = 0; i < MISSILE_MAX; i++) {
        Missile *m = &w->hazards.missiles[i];
        if (m->alive && aabb_overlap(m->pos, missile_size, w->player.pos, player_size)) {
            m->alive = false;
            return true;
        }
    }
    const Vec2 mine_size = vec2(MINE_HIT_SIZE, MINE_HIT_SIZE);
    for (int i = 0; i < MINE_MAX; i++) {
        Mine *m = &w->hazards.mines[i];
        if (m->alive && aabb_overlap(m->pos, mine_size, w->player.pos, player_size)) {
            explode_mine(w, m);
            return true;
        }
    }
    /* M11: a meteor hits the ship like a bomb (and is gone). */
    for (int i = 0; i < METEOR_MAX; i++) {
        Meteor *m = &w->wevent.meteors[i];
        if (m->alive && aabb_overlap(m->pos, vec2(m->radius * 1.6f, m->radius * 1.6f), w->player.pos, player_size)) {
            m->alive = false;
            particles_explosion(&w->particles, m->pos, METEOR_SPARKS);
            return true;
        }
    }
    /* Circle (the blast) against box (the ship): find the point of the box
     * nearest the circle's centre, and check its distance. clampf pins the
     * centre's coordinates inside the box's edges. */
    for (int i = 0; i < BLAST_MAX; i++) {
        const Blast *b = &w->hazards.blasts[i];
        float reach = blast_lethal_radius(b);
        if (reach <= 0.0f) continue;
        Vec2 nearest = vec2(clampf(b->pos.x, w->player.pos.x - PLAYER_HIT_W * 0.5f, w->player.pos.x + PLAYER_HIT_W * 0.5f),
                            clampf(b->pos.y, w->player.pos.y - PLAYER_HIT_H * 0.5f, w->player.pos.y + PLAYER_HIT_H * 0.5f));
        if (vec2_length(vec2_sub(nearest, b->pos)) < reach) {
            return true;
        }
    }
    return false;
}

/* Leaves a fading dot behind every live bullet in 'pool'. */
static void emit_trails(World *w, const BulletPool *pool, Color color, float life)
{
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        const Bullet *b = &pool->items[i];
        if (b->alive) {
            particles_trail(&w->particles, b->pos, b->vel, color, life);
        }
    }
}

/* Moves the player's shots. bullet_pool_update removes shots that left the
 * screen, and nothing else removes player shots at this point (collisions
 * come later), so "alive before minus alive after" is the number of shots
 * that missed. */
/* Only bullets that still "count as a miss" (counts_miss) are counted: the
 * outer shots of a spread and a laser bolt that already hit something
 * don't spoil a perfect wave. */
static int count_missable(const BulletPool *pool)
{
    int n = 0;
    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        if (pool->items[i].alive && pool->items[i].counts_miss) n++;
    }
    return n;
}

static void update_player_bullets(World *w, float dt)
{
    int before = count_missable(&w->player_bullets);
    bullet_pool_update(&w->player_bullets, dt);
    int missed = before - count_missable(&w->player_bullets);
    for (int i = 0; i < missed; i++) {
        w->wave_shots_missed++;
        emit(w, EVT_SHOT_MISSED, 0, CENTER_X);
    }
}

/* ---------------------------------------------------------------------------
 * Collisions
 * --------------------------------------------------------------------------- */

/* ---------------------------------------------------------------------------
 * The boss
 * --------------------------------------------------------------------------- */

static const Color BOSS_SPARK  = { 0.8f, 0.4f, 1.0f, 1.0f };   /* violet, like the hull */
static const Color BOSS_FIRE   = { 1.0f, 0.6f, 0.15f, 1.0f };  /* amber, like the turrets */

/* How far the Prism's sweeping beam reaches from its tip: to the first
 * wall segment in its way, or the ground. Found by stepping along the beam
 * 8 units at a time (a "ray march"): simple, and cheap enough for one beam. */
static float beam_reach(World *w)   /* not const: barriers_hit_box takes a non-const Barriers */
{
    Vec2 o = boss_beam_origin(&w->boss), d = boss_beam_dir(&w->boss);
    float max_len = (WORLD_GROUND_Y - o.y) / SDL_max(d.y, 0.2f);
    for (float t = 0.0f; t < max_len; t += 8.0f) {
        Vec2 p = vec2_add(o, vec2_scale(d, t));
        if (p.x < 0.0f || p.x > (float)GAME_WIDTH) return t;
        if (barriers_hit_box(&w->barriers, p, vec2(8.0f, 8.0f), 0, false) != NULL) return t;
    }
    return max_len;
}

/* Runs the boss for one tick and carries out its "to do" list: the boss
 * module decides WHAT to do, the World owns the bullets, hazards, enemies
 * and events, so it does it. 'attack' is false outside PHASE_PLAYING. */
static void update_boss(World *w, float dt, bool attack)
{
    if (!boss_active(&w->boss)) return;
    BossActions a;   /* filled in by boss_update; lives on the stack for this call only */
    boss_update(&w->boss, dt, w->player.pos, attack, profile(w)->enemy_fire_rate, &w->rng, &a);

    float speed = BOSS_SHOT_SPEED * profile(w)->enemy_bullet_speed;
    /* Sound and sparks only for shots that really exist: with the bullet
     * pool full, bullet_spawn returns NULL and the shot doesn't happen
     * (review P4-03: a volley used to be heard with no bullets). */
    int fired = 0;
    for (int i = 0; i < a.shot_count; i++) {
        if (bullet_spawn(&w->enemy_bullets, a.shot_pos[i], vec2_scale(a.shot_dir[i], speed * a.shot_speed[i])) == NULL) {
            continue;
        }
        if (fired % 4 == 0) particles_sparks(&w->particles, a.shot_pos[i], BOSS_FIRE, 3, 1.0f);
        fired++;
    }
    if (fired > 0 && a.volley_sound) {
        emit(w, EVT_ENEMY_FIRED, ENEMY_TYPE_COUNT, w->boss.pos.x);   /* one sound per volley */
    }
    for (int i = 0; i < a.drone_count; i++) {
        if (formation_drone_count(&w->formation) >= DRONE_MAX) break;
        Enemy *d = formation_add_drone(&w->formation, a.drone_pos[i]);
        if (d != NULL) emit(w, EVT_ENEMY_SPAWNED, (int)d->type, d->pos.x);
    }
    for (int i = 0; i < a.mine_count; i++) {
        if (hazards_drop_mine(&w->hazards, a.mine_pos[i]) != NULL) emit(w, EVT_MINE_DROPPED, 0, a.mine_pos[i].x);
    }
    for (int i = 0; i < a.missile_count; i++) {
        if (hazards_launch_missile(&w->hazards, a.missile_pos[i], a.missile_dir[i],
                                   MISSILE_SPEED * profile(w)->enemy_bullet_speed) != NULL) {
            particles_sparks(&w->particles, a.missile_pos[i], SPARK_PINK, 6, 1.0f);
            emit(w, EVT_MISSILE_LAUNCHED, 0, a.missile_pos[i].x);
        }
    }
    if (a.spawn_splitlings) {
        Enemy *parts[2];
        Vec2 at = vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 70.0f * WORLD_SCALE));
        int made = formation_split(&w->formation, at, parts);
        for (int p = 0; p < made; p++) {
            emit(w, EVT_ENEMY_SPAWNED, (int)parts[p]->type, parts[p]->pos.x);
        }
    }
    if (a.drop_bomb) {
        Vec2 at = vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 70.0f * WORLD_SCALE));
        if (hazards_drop_bomb(&w->hazards, at, vec2(0.0f, 150.0f), BOMB_MAX_FALL * profile(w)->enemy_bullet_speed) != NULL) {
            emit(w, EVT_BOMB_DROPPED, 0, at.x);
        }
    }
    if (a.new_phase > 0) {
        particles_sparks(&w->particles, boss_core_pos(&w->boss), BOSS_SPARK, 30, 0.0f);
        emit(w, EVT_BOSS_PHASE, a.new_phase, w->boss.pos.x);
        add_trauma(w, 0.3f);
        /* Every phase change shakes a capsule loose (after the M9
         * stage-1 playtest): always, and not limited by PICKUP_MAX_FALLING,
         * a reward for getting the boss this far. */
        powerups_drop(w, vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 60.0f * WORLD_SCALE)));
    }
    float beam_x = (w->boss.type == BOSS_PRISM) ? w->boss.pos.x : w->boss.laser_x;
    if (a.laser_warning) emit(w, EVT_BOSS_LASER_WARNING, 0, beam_x);
    if (a.laser_fired) {
        emit(w, EVT_BOSS_LASER_FIRED, 0, beam_x);
        add_trauma(w, 0.35f);
    }
    if (a.explosion) {
        particles_explosion(&w->particles, a.explosion_pos, BOSS_SPARK);
        emit(w, EVT_BOSS_EXPLOSION, 0, a.explosion_pos.x);
        add_trauma(w, 0.25f);
    }
    if (a.finished) {
        particles_player_explosion(&w->particles, w->boss.pos);   /* the final, biggest blast */
        add_trauma(w, 0.8f);
    }

    w->beam_reach = boss_beam_deadly(&w->boss) ? beam_reach(w) : 0.0f;

    /* The Warden's beam burns straight through the barriers in its column,
     * unless they are Aegis walls (walls/feature): those stop it, and the
     * beam ends on the highest living cell under it. */
    w->laser_floor = WORLD_GROUND_Y;
    if (barriers_info(&w->barriers)->blocks_lasers && (w->boss.laser == LASER_WARNING || w->boss.laser == LASER_FIRING)) {
        w->laser_floor = barriers_top_at(&w->barriers, w->boss.laser_x, BOSS_LASER_WIDTH * 0.25f, WORLD_GROUND_Y);
        if (boss_laser_deadly(&w->boss) && w->laser_floor < WORLD_GROUND_Y && (w->tick % 4u) == 0u) {
            particles_sparks(&w->particles, vec2(w->boss.laser_x, w->laser_floor), SPARK_ORANGE, 3, -1.0f);
        }
    } else if (boss_laser_deadly(&w->boss)) {
        int removed = barriers_erase_box(&w->barriers, vec2(w->boss.laser_x, WORLD_BARRIER_Y),
                                         vec2(BOSS_LASER_WIDTH, 200.0f));
        if (removed > 0) {
            particles_sparks(&w->particles, vec2(w->boss.laser_x, WORLD_BARRIER_Y), SPARK_GREEN, 4 * removed, 0.0f);
            emit(w, EVT_BARRIER_BROKEN, removed, w->boss.laser_x);
        }
    }
}

/* Returns true if a beam caught the (vulnerable) ship: the Warden's
 * vertical laser, or the Prism's sweeping beam (which stops at the first
 * wall in its way: w->beam_reach). */
static bool collide_boss_laser(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    if (boss_laser_deadly(&w->boss)) {
        /* Below an Aegis wall that stops the beam (laser_floor), the ship is safe. */
        return SDL_fabsf(w->player.pos.x - w->boss.laser_x) < (BOSS_LASER_WIDTH + PLAYER_HIT_W) * 0.5f &&
               w->player.pos.y - PLAYER_HIT_H * 0.5f < w->laser_floor;
    }
    if (boss_beam_deadly(&w->boss)) {
        /* Project the ship onto the beam's line: 'along' is how far down the
         * beam the closest point is (the dot product with the unit
         * direction), 'off' how far the ship is from the line. */
        Vec2  o = boss_beam_origin(&w->boss), d = boss_beam_dir(&w->boss);
        Vec2  to = vec2_sub(w->player.pos, o);
        float along = to.x * d.x + to.y * d.y;
        float off   = SDL_fabsf(to.x * d.y - to.y * d.x);
        return along > 0.0f && along < w->beam_reach && off < (BOSS_BEAM_WIDTH + PLAYER_HIT_W * 0.7f) * 0.5f;
    }
    return false;
}

/* A player shot 'b' against the boss. Returns true if the boss took it
 * (the shot is then gone). */
/* The boss's health ran out (from a core or a hull hit). */
void world_boss_defeated(World *w)
{
    /* Clear the danger so the victory isn't spoiled by a stray shot. */
    bullet_pool_clear(&w->enemy_bullets);
    hazards_clear_bombs(&w->hazards);
    /* Built by hand instead of emit() so it can also say whether the player
     * got through the boss wave without losing a life (the "UNBROKEN"
     * achievement filters on it). */
    GameEvent won = make_event(w, EVT_BOSS_DEFEATED, w->boss.tier, w->boss.pos.x);
    won.flawless = !w->wave_life_lost;
    events_push(&w->events, &won);
    add_score(w, BOSS_KILL_SCORE * w->boss.tier);
    powerups_drop(w, vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 60.0f * WORLD_SCALE)));   /* the prize: always a capsule */
    add_trauma(w, 1.0f);
    w->hitstop_ticks = HITSTOP_PLAYER_DEATH;
}

static bool shoot_boss(World *w, Bullet *b, Vec2 bullet_size)
{
    bool destroyed = false;
    int  damage = 0;
    BossPart part = boss_hit(&w->boss, b->pos, bullet_size, &destroyed, &damage);
    switch (part) {
    case BOSS_PART_NONE:
        return false;
    case BOSS_PART_SHIELD:   /* the Bastion's shield: armour that moves */
        particles_sparks(&w->particles, b->pos, BOSS_SPARK, 5, 1.0f);
        emit(w, EVT_BOSS_ARMOR_HIT, 1, b->pos.x);
        break;
    case BOSS_PART_HULL:     /* the hull: less damage the further from the core */
        particles_sparks(&w->particles, b->pos, BOSS_SPARK, 2 + 2 * damage, 1.0f);
        emit(w, EVT_BOSS_DAMAGED, 2, b->pos.x);
        if (destroyed) world_boss_defeated(w);
        break;
    case BOSS_PART_TURRET:
        particles_sparks(&w->particles, b->pos, BOSS_FIRE, 8, 1.0f);
        emit(w, EVT_BOSS_DAMAGED, 1, b->pos.x);
        if (destroyed) {
            particles_explosion(&w->particles, b->pos, BOSS_FIRE);
            emit(w, EVT_BOSS_TURRET_DESTROYED, 0, b->pos.x);
            add_score(w, BOSS_TURRET_SCORE);
            add_trauma(w, 0.4f);
        }
        break;
    case BOSS_PART_CORE:
        particles_sparks(&w->particles, b->pos, SPARK_CYAN, 10, 1.0f);
        emit(w, EVT_BOSS_DAMAGED, 0, b->pos.x);
        add_trauma(w, 0.05f);
        if (destroyed) world_boss_defeated(w);
        break;
    }
    b->alive = false;
    return true;
}

/* Sparks and events for a shot hitting barrier segment 'seg'. 'who' is the
 * EVT_BARRIER_HIT value: 0 = player shot, 1 = enemy shot. */
static void barrier_hit_effects(World *w, const BarrierSegment *seg, int who)
{
    particles_sparks(&w->particles, seg->pos, SPARK_GREEN, seg->hp > 0 ? 5 : 12, who == 0 ? 1.0f : -1.0f);
    emit(w, EVT_BARRIER_HIT, who, seg->pos.x);
    if (seg->hp == 0) {
        emit(w, EVT_BARRIER_BROKEN, 1, seg->pos.x);
    }
}

/* A flying enemy crashed (into a wall or the ship). It's NOT a kill: no
 * points, and EVT_ENEMY_CRASHED instead of EVT_ENEMY_KILLED so kill
 * achievements don't count it. A Diver isn't destroyed either: it blows
 * up visually, then reappears above the screen and flies back to its slot,
 * so crashing can never be used to clear a wave. A Splitling has no slot;
 * it's simply gone, like when it reaches the ground (EVT_ENEMY_ESCAPED). */
static void crash_enemy(World *w, Enemy *e, Vec2 pos)
{
    particles_explosion(&w->particles, pos, enemy_color(e->type));
    emit(w, EVT_ENEMY_CRASHED, (int)e->type, pos.x);
    add_trauma(w, 0.2f);
    if (e->type == ENEMY_KAMIKAZE) {   /* M11: it goes off on impact: gone for good */
        emit(w, EVT_ENEMY_ESCAPED, (int)e->type, pos.x);
        formation_kill(&w->formation, e);
    } else if (e->state == ENEMY_FREE) {   /* Splitlings and drones have no slot to go back to */
        emit(w, EVT_ENEMY_ESCAPED, (int)e->type, pos.x);
        formation_kill(&w->formation, e);
    } else {
        formation_send_home(&w->formation, e);
    }
}

/* Walls/feature: every wall cell destroyed since the last tick breaks up
 * into falling glowing chips in the tier's colour. The Barriers only keep
 * a list of where (broken[]); turning that into particles is the World's
 * job, because the particle system lives here. Two chips a cell, fewer
 * when a lot broke at once (a march or a big blast) to spare the pool. */
static void wall_debris(World *w)
{
    Barriers *b = &w->barriers;
    const Color color = barriers_info(b)->color;
    int chips = (b->broken_count > 40) ? 1 : 2;
    for (int i = 0; i < b->broken_count; i++) {
        particles_debris(&w->particles, b->broken[i], color, chips);
    }
    b->broken_count = 0;
}

/* Invaders erase the barrier segments they touch. The formation marching
 * down (and a Diver flying back to its slot) simply wipes them out and
 * carries on. A DIVING Diver or a Splitling crashes into the wall instead
 * (crash_enemy), so the walls really do protect the player. */
static void erase_barriers_under_enemies(World *w)
{
    const float march_scale = barriers_info(&w->barriers)->march_scale;   /* Aegis walls hold up better */
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive) continue;
        Vec2 pos = formation_enemy_pos(&w->formation, e);
        bool flying = (e->state == ENEMY_DIVING || e->state == ENEMY_FREE);
        Vec2 box = enemy_hit_size(e->type);
        if (!flying) box = vec2_scale(box, march_scale);
        int removed = barriers_erase_box(&w->barriers, pos, box);
        if (removed == 0) continue;
        particles_sparks(&w->particles, pos, SPARK_GREEN, 4 * removed, 0.0f);
        emit(w, EVT_BARRIER_BROKEN, removed, pos.x);
        if (e->state == ENEMY_DIVING || e->state == ENEMY_FREE) {
            crash_enemy(w, e, pos);
        }
    }
}

static void collide_player_bullets(World *w)
{
    const Vec2 shot_size = vec2(BULLET_HIT_W, BULLET_HIT_H);   /* enemy shots are always this size */

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->player_bullets.items[i];
        if (!b->alive) continue;
        const Vec2 bullet_size = bullet_hit_size(b);
        /* A laser bolt (M9) goes THROUGH shots, bombs, missiles and mines,
         * destroying them, and pierces enemies; walls and the boss stop it. */
        const bool laser = (b->kind == BULLET_LASER);

        /* Player bullets can shoot down enemy bullets. */
        for (int j = 0; j < BULLET_POOL_SIZE; j++) {
            Bullet *eb = &w->enemy_bullets.items[j];
            if (eb->alive && aabb_overlap(b->pos, bullet_size, eb->pos, shot_size)) {
                /* Sparks where the two shots met (halfway between them). */
                Vec2 mid = vec2_lerp(b->pos, eb->pos, 0.5f);
                particles_sparks(&w->particles, mid, SPARK_ORANGE, 8, 0.0f);
                particles_sparks(&w->particles, mid, SPARK_CYAN, 6, 0.0f);
                emit(w, EVT_SHOT_CLASH, 0, mid.x);
                add_trauma(w, 0.12f);
                b->alive  = laser;   /* a laser keeps going */
                b->counts_miss = false;
                eb->alive = false;
                add_score(w, 5);
                break;
            }
        }
        if (!b->alive) continue;

        /* Barriers stop the player's shots too (one shot, one cell hit),
         * except one-way walls (Phase and Aegis tiers): shots pass up
         * through those, so cover becomes somewhere to fight from. */
        const BarrierSegment *seg = barriers_info(&w->barriers)->one_way ? NULL
                                  : barriers_hit_box(&w->barriers, b->pos, bullet_size, 1, true);
        if (seg != NULL) {
            barrier_hit_effects(w, seg, 0);
            b->alive = false;
            continue;
        }

        /* ...and bombs, which then burst harmlessly in the air. */
        const Vec2 bomb_size = vec2(BOMB_HIT_SIZE, BOMB_HIT_SIZE);
        for (int j = 0; j < BOMB_MAX; j++) {
            Bomb *bomb = &w->hazards.bombs[j];
            if (bomb->alive && aabb_overlap(b->pos, bullet_size, bomb->pos, bomb_size)) {
                particles_sparks(&w->particles, bomb->pos, SPARK_PINK, 12, 0.0f);
                emit(w, EVT_BOMB_SHOT, 0, bomb->pos.x);   /* its own event: "Bullet Ballet" counts enemy SHOTS only */
                add_trauma(w, 0.12f);
                b->alive    = laser;
                b->counts_miss = false;
                bomb->alive = false;
                add_score(w, 10);
                break;
            }
        }
        if (!b->alive) continue;

        /* ...and missiles and mines. A shot mine still goes off (in the air,
         * where it is: shoot them while they're far away). */
        const Vec2 missile_size = vec2(MISSILE_HIT_SIZE, MISSILE_HIT_SIZE);
        for (int j = 0; j < MISSILE_MAX && b->alive; j++) {
            Missile *m = &w->hazards.missiles[j];
            if (m->alive && aabb_overlap(b->pos, bullet_size, m->pos, missile_size)) {
                particles_sparks(&w->particles, m->pos, SPARK_PINK, 12, 0.0f);
                emit(w, EVT_BOMB_SHOT, 1, m->pos.x);
                add_trauma(w, 0.12f);
                b->alive = laser;
                b->counts_miss = false;
                m->alive = false;
                add_score(w, MISSILE_SCORE);
            }
        }
        const Vec2 mine_size = vec2(MINE_HIT_SIZE, MINE_HIT_SIZE);
        for (int j = 0; j < MINE_MAX && b->alive; j++) {
            Mine *m = &w->hazards.mines[j];
            if (m->alive && aabb_overlap(b->pos, bullet_size, m->pos, mine_size)) {
                emit(w, EVT_BOMB_SHOT, 2, m->pos.x);
                b->alive = laser;
                b->counts_miss = false;
                add_score(w, MINE_SCORE);
                explode_mine(w, m);
            }
        }
        if (!b->alive) continue;

        /* ...and meteors (M11): big ones take two shots. */
        for (int j = 0; j < METEOR_MAX && b->alive; j++) {
            Meteor *m = &w->wevent.meteors[j];
            if (!m->alive || !aabb_overlap(b->pos, bullet_size, m->pos, vec2(m->radius * 2.0f, m->radius * 2.0f))) continue;
            b->alive = laser;
            b->counts_miss = false;
            if (--m->hp > 0) {
                particles_sparks(&w->particles, m->pos, METEOR_SPARKS, 8, 0.0f);
                continue;
            }
            bool big = m->radius > 25.0f * WORLD_SCALE;
            m->alive = false;
            particles_explosion(&w->particles, m->pos, METEOR_SPARKS);
            emit(w, EVT_METEOR_DESTROYED, big ? 1 : 0, m->pos.x);
            add_score(w, big ? METEOR_BIG_SCORE : METEOR_SCORE);
        }
        if (!b->alive) continue;

        if (powerups_shoot_carrier(w, b, bullet_size)) continue;
        if (shoot_boss(w, b, bullet_size)) continue;

        for (int k = 0; k < FORMATION_CAPACITY; k++) {
            Enemy *e = &w->formation.enemies[k];
            if (!e->alive) continue;
            Vec2 enemy_pos = formation_enemy_pos(&w->formation, e);
            if (!aabb_overlap(b->pos, bullet_size, enemy_pos, enemy_hit_size(e->type))) continue;
            if (k == b->last_hit) continue;   /* a laser still passing through this one */

            /* One bullet, one hit, unless it can pierce: then it goes on
             * through, remembering this enemy so the next ticks (while it
             * still overlaps) don't hit it again. */
            b->counts_miss = false;
            if (b->pierce > 0) {
                b->pierce--;
                b->last_hit = k;
            } else {
                b->alive = false;
            }
            EnemyState state = e->state;   /* read before the hit: formation_hit may kill it */
            if (!formation_hit(&w->formation, e)) {
                /* Only the shield took it. */
                particles_sparks(&w->particles, vec2(enemy_pos.x, enemy_pos.y + 20.0f), SPARK_CYAN, 8, 1.0f);
                emit(w, EVT_ENEMY_DAMAGED, (int)e->type, enemy_pos.x);
                add_trauma(w, 0.08f);
                break;
            }
            world_enemy_destroyed(w, e, enemy_pos, state, true);
            break;
        }
    }
}

/* Returns true if the player was hit this tick. */
static bool collide_enemy_bullets(World *w)
{
    /* The walls and the ground stop enemy shots even while the ship is
     * blinking (invulnerable); only the hit on the ship is skipped then.
     * (Walls/feature: before, the early return here let shots fly through
     * the walls for the 2 s after every respawn.) */
    const bool vulnerable = w->player.invuln_timer <= 0.0f;
    const Vec2 bullet_size = vec2(BULLET_HIT_W, BULLET_HIT_H);
    const Vec2 player_size = vec2(PLAYER_HIT_W, PLAYER_HIT_H);

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->enemy_bullets.items[i];
        if (!b->alive) continue;
        const BarrierSegment *seg = barriers_hit_box(&w->barriers, b->pos, bullet_size, 1, false);
        if (seg != NULL) {                  /* the barrier took it */
            barrier_hit_effects(w, seg, 1);
            b->alive = false;
            continue;
        }
        if (b->pos.y > WORLD_GROUND_Y) {          /* bullets fizzle at the ground line */
            particles_sparks(&w->particles, vec2(b->pos.x, WORLD_GROUND_Y), SPARK_ORANGE, 6, -1.0f);
            emit(w, EVT_BULLET_FIZZLE, 0, b->pos.x);
            b->alive = false;
            continue;
        }
        if (vulnerable && aabb_overlap(b->pos, bullet_size, w->player.pos, player_size)) {
            b->alive = false;
            return true;
        }
    }
    return false;
}

/* Splitlings that reach the ground line explode (no points): the blast
 * can catch the player if they're close. So do Kamikazes (M11). */
static void ground_free_enemies(World *w)
{
    for (int k = 0; k < FORMATION_MAX; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (e->alive && e->type == ENEMY_KAMIKAZE && e->state == ENEMY_DIVING && e->pos.y > WORLD_GROUND_Y - 10.0f) {
            emit(w, EVT_ENEMY_ESCAPED, (int)e->type, e->pos.x);
            formation_kill(&w->formation, e);
            particles_explosion(&w->particles, vec2(e->pos.x, WORLD_GROUND_Y), enemy_color(e->type));
            ground_blast(w, e->pos.x, BLAST_SPLIT, 3);
        }
    }
    for (int k = FORMATION_MAX; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (e->alive && e->pos.y > WORLD_GROUND_Y - 10.0f) {
            emit(w, EVT_ENEMY_ESCAPED, (int)e->type, e->pos.x);
            formation_kill(&w->formation, e);
            if (e->type == ENEMY_SPLITLING) {
                ground_blast(w, e->pos.x, BLAST_SPLIT, 0);
            } else {   /* a drone just fizzles out */
                particles_sparks(&w->particles, vec2(e->pos.x, WORLD_GROUND_Y), enemy_color(e->type), 8, -1.0f);
            }
        }
    }
}

/* Returns true if a flying enemy (Diver, Splitling) rammed the player. The
 * enemy crashes (crash_enemy): no points, and a Diver flies back home. */
static bool collide_enemy_bodies(World *w)
{
    if (w->player.invuln_timer > 0.0f) {
        return false;
    }
    const Vec2 player_size = vec2(PLAYER_HIT_W, PLAYER_HIT_H);
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->state == ENEMY_IN_FORMATION) continue;
        Vec2 pos = formation_enemy_pos(&w->formation, e);
        if (aabb_overlap(pos, enemy_hit_size(e->type), w->player.pos, player_size)) {
            crash_enemy(w, e, pos);   /* not a kill: a Diver flies back to its slot */
            return true;
        }
    }
    return false;
}

/* ---------------------------------------------------------------------------
 * Wave events (M11 stage 6)
 * --------------------------------------------------------------------------- */

/* The EMP pulse arrives: Shielded enemies lose their shields, and the
 * ship's power-up weapon is knocked out (it runs out on the next tick, so
 * the usual "expired" event and sound follow). */
static void emp_strike(World *w)
{
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || e->type != ENEMY_SHIELDED || e->hp <= 1) continue;
        e->hp = 1;
        e->hit_flash = 0.2f;
        Vec2 p = formation_enemy_pos(&w->formation, e);
        particles_sparks(&w->particles, p, SPARK_CYAN, 10, 0.0f);
        emit(w, EVT_ENEMY_DAMAGED, (int)e->type, p.x);
    }
    if (w->player.weapon != WEAPON_BASIC) w->player.weapon_time = 0.0001f;
    add_trauma(w, 0.35f);
}

/* The flare's front moved from prev_flare_y to flare_y this tick: each
 * enemy it passed is burned (one hit) with a FLARE_BURN_CHANCE chance (all
 * of them would wipe out a whole wave of one-hit enemies); the ship, if it passed it, is either in a
 * wall's shade (or shielded) or its gun overheats. */
static void flare_sweep(World *w)
{
    const WaveEvent *ev = &w->wevent;
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive || formation_enemy_waiting(e)) continue;
        Vec2 p = formation_enemy_pos(&w->formation, e);
        if (p.y <= ev->prev_flare_y || p.y > ev->flare_y) continue;
        if (rng_float01(&w->rng) >= FLARE_BURN_CHANCE) continue;
        EnemyState state = e->state;
        if (formation_hit(&w->formation, e)) {
            world_enemy_destroyed(w, e, p, state, false);   /* points, but no capsules: the sun did it */
        } else {
            emit(w, EVT_ENEMY_DAMAGED, (int)e->type, p.x);
        }
    }
    float ship_y = w->player.pos.y;
    if (ship_y > ev->prev_flare_y && ship_y <= ev->flare_y && w->phase == PHASE_PLAYING) {
        bool shaded = barriers_cover_x(&w->barriers, w->player.pos.x);
        if (!shaded && !w->player.shield) {
            w->overheat = FLARE_OVERHEAT;
            particles_sparks(&w->particles, w->player.pos, SPARK_ORANGE, 16, 0.0f);
            emit(w, EVT_SHIP_OVERHEATED, 0, w->player.pos.x);
        }
    }
}

/* Runs this wave's event on the enemy clock 'edt'. */
static void update_wave_event(World *w, float edt)
{
    WaveEvent *ev = &w->wevent;
    int entered = wave_event_update(ev, edt, profile(w)->enemy_bullet_speed, WORLD_GROUND_Y + 40.0f, &w->rng);
    if (entered == WEV_WARNING) emit(w, EVT_WAVE_EVENT_WARNING, (int)ev->type, CENTER_X);
    if (entered == WEV_ACTIVE) {
        emit(w, EVT_WAVE_EVENT_STARTED, (int)ev->type, CENTER_X);
        if (ev->type == WEVENT_EMP) emp_strike(w);
    }
    /* The flare also sweeps on the tick it ends (its front moved one last step). */
    if (wave_event_active(ev, WEVENT_FLARE) || (entered == WEV_DONE && ev->type == WEVENT_FLARE)) flare_sweep(w);
    if (entered == WEV_DONE) emit(w, EVT_WAVE_EVENT_ENDED, (int)ev->type, CENTER_X);   /* lived through it (a death resets it first) */

    /* Meteors against the walls and the ground. */
    for (int i = 0; i < METEOR_MAX; i++) {
        Meteor *m = &ev->meteors[i];
        if (!m->alive) continue;
        if (m->pos.y > WORLD_GROUND_Y - 6.0f) {
            m->alive = false;
            particles_sparks(&w->particles, vec2(m->pos.x, WORLD_GROUND_Y), METEOR_SPARKS, 12, -1.0f);
            add_trauma(w, 0.15f);
            continue;
        }
        if (m->pos.y + m->radius < w->barriers.top || m->pos.y - m->radius > w->barriers.bottom) continue;
        int removed = barriers_erase_circle(&w->barriers, m->pos, m->radius * 1.3f);
        if (removed > 0) {
            m->alive = false;
            particles_explosion(&w->particles, m->pos, METEOR_SPARKS);
            emit(w, EVT_BARRIER_BROKEN, removed, m->pos.x);
        }
    }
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
    w->player.invuln_timer = profile(w)->respawn_invuln;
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
    emit(w, EVT_PLAYER_HIT, cause, w->death_pos.x);
    add_trauma(w, 0.85f);
    w->hitstop_ticks = HITSTOP_PLAYER_DEATH;
    bullet_pool_clear(&w->enemy_bullets);   /* give the player a clean slate */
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
    w->cheat_infinite_lives = on;
    if (on) {
        w->cheated = true;   /* stays set until the next new game, even if switched off */
    }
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
    case PHASE_GAME_OVER:   return 0.0f;    /* the calm layer under the banner */
    case PHASE_UPGRADE:     return 0.15f;   /* a breather while choosing */
    case PHASE_BONUS:       return 0.5f;    /* M11: lively, but nothing is dangerous */
    case PHASE_BONUS_RESULT: return 0.2f;
    case PHASE_WAVE_INTRO:  return 0.3f;
    case PHASE_PLAYER_DEAD: return 0.3f;
    case PHASE_PLAYING:     break;
    }
    /* A boss: from 0.6 in phase 1 to full in phase 3. */
    if (boss_active(&w->boss)) {
        return SDL_min(0.4f + 0.2f * (float)w->boss.phase, 1.0f);
    }
    /* A formation: the strongest of three dangers... */
    float low = 0.0f;   /* how far down the invaders are: 0 at the top third, 1 at the ship */
    if (w->formation.alive_count > 0) {
        float lowest = formation_lowest_y(&w->formation);
        low = clampf((lowest - 420.0f) / (w->player.pos.y - 420.0f), 0.0f, 1.0f);
    }
    float shots = clampf((float)bullet_pool_count(&w->enemy_bullets) / 10.0f, 0.0f, 1.0f);
    float left  = 0.0f;   /* the last few enemies of the grid speed up: so does the music */
    if (w->formation.grid_count > 0) {
        left = 1.0f - clampf((float)w->formation.alive_count / ((float)w->formation.grid_count * 0.3f), 0.0f, 1.0f);
    }
    float danger = SDL_max(low, SDL_max(shots, left));
    /* ...on top of a base, plus a push on the last life. */
    float level = 0.35f + 0.65f * danger + (w->lives == 1 ? 0.2f : 0.0f);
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
    case PHASE_BONUS:        target = 7.0f; mood = SPACE_BONUS; break;
    case PHASE_BONUS_RESULT: target = 3.0f; mood = SPACE_BONUS; break;
    case PHASE_PLAYER_DEAD:  target = 0.6f; break;
    case PHASE_GAME_OVER:    target = 0.3f; break;
    case PHASE_UPGRADE:      target = 0.5f; break;
    case PHASE_PLAYING:      break;
    }
    if (boss_active(&w->boss) && w->phase != PHASE_WAVE_INTRO) {
        mood   = SPACE_BOSS;
        target = SDL_min(target, 0.55f);
    }
    space_update(&w->space, dt, target, w->player.pos.x, mood);
    space_set_sector(&w->space, SDL_max(w->wave - 1, 0) / 2);   /* a new planet every two waves */
    w->player.thrust = w->space.speed;   /* the ship's exhaust follows the warp (visual only) */
    /* M12: a hurt boss burns: smoke and embers from its damage spots,
     * about 11 puffs a second each (the effects' own random numbers). */
    Vec2 spots[4];
    int  n = boss_damage_spots(&w->boss, spots);
    for (int k = 0; k < n; k++) {
        if (rng_float01(&w->particles.rng) < dt * 11.0f) particles_damage_puff(&w->particles, spots[k]);
    }
}

void world_update(World *w, const Input *input, float dt)
{
    events_clear(&w->events);   /* last tick's events have been dispatched by now */
    w->trauma    = SDL_max(w->trauma - TRAUMA_DECAY * dt, 0.0f);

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
    wall_debris(w);   /* cells broken last tick (or by a reset/bonus) break up */
    w->formation.drone_target_x = w->player.pos.x;   /* drones home in on the ship */

    switch (w->phase) {
    case PHASE_WAVE_INTRO:
        player_update(&w->player, input, NULL, dt);   /* NULL: can move, can't fire */
        powerups_update(w, input, dt, true, false);    /* capsules can still be caught; no USE yet */
        formation_update(&w->formation, dt, false);
        update_boss(w, dt, false);                     /* flies in */
        if (w->phase_time >= WAVE_INTRO_TIME) {
            set_phase(w, PHASE_PLAYING);
        }
        break;

    case PHASE_PLAYING: {
        WeaponType weapon_before = w->player.weapon;
        bool       drones_before = w->player.drone_time > 0.0f;
        /* M11: a gun overheated by the solar flare can't fire for a while. */
        w->overheat = SDL_max(w->overheat - dt, 0.0f);
        /* A COPY of the input with the trigger let go: the ship still moves
         * and its power-up timer still runs, only the gun is silent. */
        Input jammed = *input;
        if (w->overheat > 0.0f) {
            jammed.down[ACTION_FIRE]    = false;
            jammed.pressed[ACTION_FIRE] = false;
        }
        if (player_update(&w->player, &jammed, &w->player_bullets, dt)) {
            Vec2 muzzle = vec2(w->player.pos.x, w->player.pos.y + PLAYER_MUZZLE_Y);
            particles_muzzle_flash(&w->particles, muzzle, SPARK_CYAN);
            emit(w, EVT_SHOT_FIRED, (int)w->player.weapon, muzzle.x);
        }
        /* Timed power-ups that just ran out (their timers live in the Player). */
        if (weapon_before != WEAPON_BASIC && w->player.weapon == WEAPON_BASIC) {
            emit(w, EVT_POWERUP_EXPIRED, (int)pickup_for_weapon(weapon_before), w->player.pos.x);
        }
        if (drones_before && w->player.drone_time <= 0.0f) {
            emit(w, EVT_POWERUP_EXPIRED, PICKUP_DRONES, w->player.pos.x);
        }
        powerups_update(w, input, dt, true, true);

        /* Everything on the enemy side runs on 'edt': slower during slow-mo
         * (M9). The player, their shots and the effects keep real time. */
        float edt = powerups_enemy_dt(w, dt);
        update_wave_event(w, edt);
        /* M11: during an EMP every enemy is frozen: no marching, firing or diving. */
        bool emp = wave_event_active(&w->wevent, WEVENT_EMP);
        w->formation.frozen = emp;   /* every enemy stays exactly where it is (not sent home) */
        formation_update(&w->formation, edt, true);
        show_teleports(w);
        if (!emp) {
            update_dives(w, edt);
            update_diver_bombs(w, edt);
            update_escort_shots(w, edt);
            update_elite_fire(w, edt);
        }
        update_boss(w, edt, true);
        powerups_update_carrier(w, edt);
        update_hazards(w, edt);
        if (!emp) update_enemy_fire(w, edt);
        update_player_bullets(w, dt);
        bullet_pool_update(&w->enemy_bullets, edt);
        emit_trails(w, &w->player_bullets, PLAYER_TRAIL, PLAYER_TRAIL_LIFE);
        emit_trails(w, &w->enemy_bullets, ENEMY_TRAIL, ENEMY_TRAIL_LIFE);

        collide_player_bullets(w);
        erase_barriers_under_enemies(w);

        if (w->formation.alive_count == 0 && !boss_active(&w->boss)) {
            GameEvent cleared = make_event(w, EVT_WAVE_CLEARED, 0, CENTER_X);
            cleared.flawless  = !w->wave_life_lost;
            cleared.perfect   = (w->wave_shots_missed == 0);
            events_push(&w->events, &cleared);
            /* Each modifier makes the wave harder, so it pays more. */
            float bonus = 1.0f + WAVE_MOD_BONUS * (float)wave_mod_count(w->wave_def.modifiers);
            add_score(w, (int)((float)(WAVE_CLEAR_BONUS * w->wave) * bonus + 0.5f));
            add_trauma(w, 0.4f);
            w->hitstop_ticks = HITSTOP_WAVE_CLEAR;
            /* After a boss: pick an upgrade first (M9), then the bonus
             * stage (M11), then the next wave. */
            if (w->wave_def.kind == WAVE_BOSS && powerups_offer_upgrades(w)) {
                set_phase(w, PHASE_UPGRADE);
            } else if (w->wave_def.kind == WAVE_BOSS) {
                start_bonus(w);
            } else {
                start_wave(w);
            }
        } else if (formation_lowest_y(&w->formation) >= w->player.pos.y - PLAYER_HIT_H * 0.5f) {
            /* The invaders reached the player's row: it costs a life.
             * With lives left, the same wave starts again from the top of
             * the screen, with fresh walls; on the last life it's game over
             * (via the usual death, PHASE_PLAYER_DEAD). With the dev cheat
             * the life is free. */
            kill_player(w, 1);   /* 1 = the invaders landed */
            if (w->lives > 0) restart_wave(w);
        } else if (collide_enemy_bullets(w) || collide_enemy_bodies(w)) {
            player_hit(w, 0);
        } else if (collide_hazards(w)) {
            player_hit(w, 2);
        } else if (collide_boss_laser(w)) {
            player_hit(w, 3);
        } else {
            ground_free_enemies(w);
        }
        break;
    }

    case PHASE_PLAYER_DEAD:
        formation_update(&w->formation, dt, false);
        update_player_bullets(w, dt);
        emit_trails(w, &w->player_bullets, PLAYER_TRAIL, PLAYER_TRAIL_LIFE);
        collide_player_bullets(w);   /* shots already in flight still count */
        update_boss(w, dt, false);   /* keeps moving (or finishes blowing up), holds fire */
        update_hazards(w, dt);       /* blasts finish their animation */
        powerups_update(w, input, dt, false, false); /* capsules keep falling; a wreck can't catch them */
        ground_free_enemies(w);
        if (w->phase_time >= PLAYER_DEAD_TIME) {
            if (w->lives > 0) {
                respawn_player(w);
                set_phase(w, PHASE_PLAYING);
                powerups_on_respawn(w);   /* AFTER the phase change: owed wave shield, deferred extra life */
            } else {
                set_phase(w, PHASE_GAME_OVER);
                emit(w, EVT_GAME_OVER, 0, CENTER_X);
            }
        }
        break;

    case PHASE_UPGRADE:
        /* Everything waits (capsules too) while the player chooses. */
        if (powerups_update_upgrade_pick(w, input)) {
            start_bonus(w);   /* upgrades only come after a boss: the bonus stage is next */
        }
        break;

    case PHASE_BONUS: {
        /* The ship flies and fires as usual; the specials stay in their
         * slots (a smart bomb would be no sport). */
        WeaponType weapon_before = w->player.weapon;
        bool       drones_before = w->player.drone_time > 0.0f;
        if (player_update(&w->player, input, &w->player_bullets, dt)) {
            Vec2 muzzle = vec2(w->player.pos.x, w->player.pos.y + PLAYER_MUZZLE_Y);
            particles_muzzle_flash(&w->particles, muzzle, SPARK_CYAN);
            emit(w, EVT_SHOT_FIRED, (int)w->player.weapon, muzzle.x);
        }
        if (weapon_before != WEAPON_BASIC && w->player.weapon == WEAPON_BASIC) {
            emit(w, EVT_POWERUP_EXPIRED, (int)pickup_for_weapon(weapon_before), w->player.pos.x);
        }
        if (drones_before && w->player.drone_time <= 0.0f) {
            emit(w, EVT_POWERUP_EXPIRED, PICKUP_DRONES, w->player.pos.x);
        }
        powerups_update(w, input, dt, true, false);
        float edt = powerups_enemy_dt(w, dt);
        formation_update(&w->formation, edt, true);
        for (int g = 0; g < BONUS_GROUPS; g++) {   /* the ones that got away */
            for (int k = 0; k < w->formation.flew_off[g]; k++) emit(w, EVT_ENEMY_ESCAPED, ENEMY_TYPE_COUNT, CENTER_X);
        }
        update_hazards(w, dt);       /* anything still fading out */
        update_player_bullets(w, dt);
        emit_trails(w, &w->player_bullets, PLAYER_TRAIL, PLAYER_TRAIL_LIFE);
        collide_player_bullets(w);
        if (w->formation.alive_count == 0) end_bonus(w);
        break;
    }

    case PHASE_BONUS_RESULT:
        player_update(&w->player, input, NULL, dt);   /* can move, can't fire */
        powerups_update(w, input, dt, true, false);
        update_player_bullets(w, dt);
        if (w->phase_time >= BONUS_RESULT_TIME) start_wave(w);
        break;

    case PHASE_GAME_OVER:
        formation_update(&w->formation, dt, false);
        update_boss(w, dt, false);   /* hovers on, holding fire */
        if (w->phase_time >= GAME_OVER_INPUT_DELAY && input_pressed(input, ACTION_FIRE)) {
            start_new_game(w);
        }
        break;
    }
}
