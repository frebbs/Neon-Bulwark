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

#define WAVE_INTRO_TIME     1.8f
#define PLAYER_DEAD_TIME    1.6f
#define GAME_OVER_INPUT_DELAY 1.2f   /* ignore FIRE briefly so a held button doesn't skip the screen */
#define WAVE_CLEAR_BONUS    100      /* x wave number */

/* Screen shake and hit-stop. */
#define TRAUMA_DECAY         1.6f    /* trauma lost per second */
#define HITSTOP_PLAYER_DEATH 8       /* ticks frozen (8/60 s = 0.13 s) */
#define HITSTOP_WAVE_CLEAR   6

#define BOMB_BARRIER_RADIUS 34.0f                 /* a bomb hitting a barrier blows out a chunk this big */

/* The boss (see start_boss and update_boss). */
#define BOSS_CORE_HP         45.0f   /* core hits for the first boss on Normal (was 70: too hard) */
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
        .cheated    = w->cheated,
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
    formation_spawn(&w->formation, &w->wave_def, w->wave);
    w->formation.base_speed *= profile(w)->enemy_speed;
    w->formation.dive_scale  = profile(w)->enemy_speed;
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
    int   core_hp   = (int)(BOSS_CORE_HP * scale + 0.5f);
    int   turret_hp = (int)(BOSS_TURRET_HP * (1.0f + 0.25f * (float)(tier - 1)) * profile(w)->boss_hp + 0.5f);
    boss_spawn(&w->boss, tier, core_hp, turret_hp);
    emit(w, EVT_BOSS_APPEARED, tier, CENTER_X);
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
    barriers_reset(&w->barriers, WORLD_BARRIER_Y, profile(w)->barrier_hp);   /* fresh walls every wave */
    emit(w, EVT_WAVE_STARTED, 0, CENTER_X);
    set_phase(w, PHASE_WAVE_INTRO);
}

static void start_new_game(World *w)
{
    w->score = 0;
    w->lives = profile(w)->lives;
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
    /* A new game is clean, unless infinite lives is still switched on. */
    w->cheated = w->cheat_infinite_lives;
    player_init(&w->player);
    emit(w, EVT_GAME_STARTED, 0, CENTER_X);
    start_wave(w);
}

/* Adds points, scaled by the difficulty (Easy halves them, Insane doubles).
 * '+ 0.5f' before the int cast rounds to the nearest whole point. */
static void add_score(World *w, int points)
{
    int scaled = (int)((float)points * profile(w)->score_multiplier + 0.5f);
    w->score += scaled;
    if (w->score > w->hi_score && !w->cheated) {   /* cheated scores never become the hi-score */
        w->hi_score = w->score;
    }
    emit(w, EVT_SCORE_CHANGED, scaled, CENTER_X);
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
    rng_seed(&w->rng, setup->seed, 1);
    particles_init(&w->particles, setup->seed);
    /* The cheat switch must be set BEFORE start_new_game: that's where the
     * "game started" and "wave 1" events are emitted, and each event copies
     * w->cheated at that moment. Set afterwards, they'd say "not cheated". */
    w->cheat_infinite_lives = setup->infinite_lives;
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

    /* Later waves (and harder difficulties) fire more often and allow more
     * bullets on screen. */
    const DifficultyProfile *d = profile(w);
    float wave_factor = (1.0f + 0.15f * (float)(w->wave - 1)) * d->enemy_fire_rate;
    w->enemy_fire_timer = rng_float_range(&w->rng, 0.35f, 1.3f) / wave_factor;

    int max_bullets = SDL_max(SDL_min(2 + w->wave, 8) + d->extra_enemy_bullets, 1);
    if (bullet_pool_count(&w->enemy_bullets) >= max_bullets) {
        return;
    }

    const Enemy *shooter = formation_pick_shooter(&w->formation, &w->rng);
    if (shooter == NULL) {
        return;
    }
    Vec2  from  = formation_enemy_pos(&w->formation, shooter);
    float speed = SDL_min(520.0f + 25.0f * (float)(w->wave - 1), 800.0f) * d->enemy_bullet_speed;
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
    w->dive_timer -= dt;
    if (w->dive_timer > 0.0f) {
        return;
    }
    float wave_factor = (1.0f + 0.1f * (float)(w->wave - 1)) * profile(w)->enemy_fire_rate;
    w->dive_timer = rng_float_range(&w->rng, 1.6f, 3.8f) / wave_factor;

    int max_divers = SDL_min(1 + w->wave / 4, 3);
    if (formation_diving_count(&w->formation) >= max_divers) {
        return;
    }
    Enemy *diver = formation_launch_diver(&w->formation, &w->rng, w->player.pos.x);
    if (diver != NULL) {
        /* The difficulty decides how many bombs it carries; the formation
         * code doesn't know about difficulty, so the World arms it here. */
        diver->bombs      = profile(w)->diver_bombs;
        diver->bomb_timer = 0.0f;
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
static void update_hazards(World *w, float dt)
{
    hazards_update(&w->hazards, dt);
    for (int i = 0; i < BOMB_MAX; i++) {
        Bomb *b = &w->hazards.bombs[i];
        /* A bomb that hits a barrier blows a chunk out of it and is gone:
         * the wall took the hit, so no ground blast. damage 0 = just test. */
        if (b->alive && barriers_hit_box(&w->barriers, b->pos, vec2(BOMB_HIT_SIZE, BOMB_HIT_SIZE), 0) != NULL) {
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
static void update_player_bullets(World *w, float dt)
{
    int before = bullet_pool_count(&w->player_bullets);
    bullet_pool_update(&w->player_bullets, dt);
    int missed = before - bullet_pool_count(&w->player_bullets);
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

/* Runs the boss for one tick and carries out its "to do" list: the boss
 * module decides WHAT to do, the World owns the bullets, hazards, enemies
 * and events, so it does it. 'attack' is false outside PHASE_PLAYING. */
static void update_boss(World *w, float dt, bool attack)
{
    if (!boss_active(&w->boss)) return;
    BossActions a;   /* filled in by boss_update; lives on the stack for this call only */
    boss_update(&w->boss, dt, w->player.pos, attack, profile(w)->enemy_fire_rate, &w->rng, &a);

    float speed = BOSS_SHOT_SPEED * profile(w)->enemy_bullet_speed;
    for (int i = 0; i < a.shot_count; i++) {
        bullet_spawn(&w->enemy_bullets, a.shot_pos[i], vec2_scale(a.shot_dir[i], speed));
        particles_sparks(&w->particles, a.shot_pos[i], BOSS_FIRE, 3, 1.0f);
    }
    if (a.shot_count > 0) {
        emit(w, EVT_ENEMY_FIRED, ENEMY_TYPE_COUNT, w->boss.pos.x);   /* one sound per volley */
    }
    if (a.spawn_splitlings) {
        Enemy *parts[2];
        Vec2 at = vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 70.0f));
        int made = formation_split(&w->formation, at, parts);
        for (int p = 0; p < made; p++) {
            emit(w, EVT_ENEMY_SPAWNED, (int)parts[p]->type, parts[p]->pos.x);
        }
    }
    if (a.drop_bomb) {
        Vec2 at = vec2_add(boss_core_pos(&w->boss), vec2(0.0f, 70.0f));
        if (hazards_drop_bomb(&w->hazards, at, vec2(0.0f, 150.0f), BOMB_MAX_FALL * profile(w)->enemy_bullet_speed) != NULL) {
            emit(w, EVT_BOMB_DROPPED, 0, at.x);
        }
    }
    if (a.new_phase > 0) {
        particles_sparks(&w->particles, boss_core_pos(&w->boss), BOSS_SPARK, 30, 0.0f);
        emit(w, EVT_BOSS_PHASE, a.new_phase, w->boss.pos.x);
        add_trauma(w, 0.3f);
    }
    if (a.laser_warning) emit(w, EVT_BOSS_LASER_WARNING, 0, w->boss.laser_x);
    if (a.laser_fired) {
        emit(w, EVT_BOSS_LASER_FIRED, 0, w->boss.laser_x);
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

    /* The beam burns straight through the barriers in its column. */
    if (boss_laser_deadly(&w->boss)) {
        int removed = barriers_erase_box(&w->barriers, vec2(w->boss.laser_x, WORLD_BARRIER_Y),
                                         vec2(BOSS_LASER_WIDTH, 200.0f));
        if (removed > 0) {
            particles_sparks(&w->particles, vec2(w->boss.laser_x, WORLD_BARRIER_Y), SPARK_GREEN, 4 * removed, 0.0f);
            emit(w, EVT_BARRIER_BROKEN, removed, w->boss.laser_x);
        }
    }
}

/* Returns true if the laser beam caught the (vulnerable) ship. */
static bool collide_boss_laser(World *w)
{
    if (!boss_laser_deadly(&w->boss) || w->player.invuln_timer > 0.0f) {
        return false;
    }
    return SDL_fabsf(w->player.pos.x - w->boss.laser_x) < (BOSS_LASER_WIDTH + PLAYER_HIT_W) * 0.5f;
}

/* A player shot 'b' against the boss. Returns true if the boss took it
 * (the shot is then gone). */
static bool shoot_boss(World *w, Bullet *b, Vec2 bullet_size)
{
    bool destroyed = false;
    BossPart part = boss_hit(&w->boss, b->pos, bullet_size, &destroyed);
    switch (part) {
    case BOSS_PART_NONE:
        return false;
    case BOSS_PART_HULL:
        particles_sparks(&w->particles, b->pos, BOSS_SPARK, 5, 1.0f);
        emit(w, EVT_BOSS_ARMOR_HIT, 0, b->pos.x);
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
        particles_sparks(&w->particles, b->pos, SPARK_CYAN, 8, 1.0f);
        emit(w, EVT_BOSS_DAMAGED, 0, b->pos.x);
        add_trauma(w, 0.05f);
        if (destroyed) {
            /* Clear the danger so the victory isn't spoiled by a stray shot. */
            bullet_pool_clear(&w->enemy_bullets);
            hazards_clear_bombs(&w->hazards);
            /* Built by hand instead of emit() so it can also say whether
             * the player got through the boss wave without losing a life
             * (the "UNBROKEN" achievement filters on it). */
            GameEvent won = make_event(w, EVT_BOSS_DEFEATED, w->boss.tier, w->boss.pos.x);
            won.flawless = !w->wave_life_lost;
            events_push(&w->events, &won);
            add_score(w, BOSS_KILL_SCORE * w->boss.tier);
            add_trauma(w, 1.0f);
            w->hitstop_ticks = HITSTOP_PLAYER_DEATH;
        }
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
    if (e->type == ENEMY_SPLITLING) {
        emit(w, EVT_ENEMY_ESCAPED, (int)e->type, pos.x);
        formation_kill(&w->formation, e);
    } else {
        formation_send_home(&w->formation, e);
    }
}

/* Invaders erase the barrier segments they touch. The formation marching
 * down (and a Diver flying back to its slot) simply wipes them out and
 * carries on. A DIVING Diver or a Splitling crashes into the wall instead
 * (crash_enemy), so the walls really do protect the player. */
static void erase_barriers_under_enemies(World *w)
{
    for (int k = 0; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (!e->alive) continue;
        Vec2 pos = formation_enemy_pos(&w->formation, e);
        int removed = barriers_erase_box(&w->barriers, pos, enemy_hit_size(e->type));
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
    const Vec2 bullet_size = vec2(BULLET_HIT_W, BULLET_HIT_H);

    for (int i = 0; i < BULLET_POOL_SIZE; i++) {
        Bullet *b = &w->player_bullets.items[i];
        if (!b->alive) continue;

        /* Player bullets can shoot down enemy bullets. */
        for (int j = 0; j < BULLET_POOL_SIZE; j++) {
            Bullet *eb = &w->enemy_bullets.items[j];
            if (eb->alive && aabb_overlap(b->pos, bullet_size, eb->pos, bullet_size)) {
                /* Sparks where the two shots met (halfway between them). */
                Vec2 mid = vec2_lerp(b->pos, eb->pos, 0.5f);
                particles_sparks(&w->particles, mid, SPARK_ORANGE, 8, 0.0f);
                particles_sparks(&w->particles, mid, SPARK_CYAN, 6, 0.0f);
                emit(w, EVT_SHOT_CLASH, 0, mid.x);
                add_trauma(w, 0.12f);
                b->alive  = false;
                eb->alive = false;
                add_score(w, 5);
                break;
            }
        }
        if (!b->alive) continue;

        /* Barriers stop the player's shots too (one shot, one segment hit). */
        const BarrierSegment *seg = barriers_hit_box(&w->barriers, b->pos, bullet_size, 1);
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
                b->alive    = false;
                bomb->alive = false;
                add_score(w, 10);
                break;
            }
        }
        if (!b->alive) continue;

        if (shoot_boss(w, b, bullet_size)) continue;

        for (int k = 0; k < FORMATION_CAPACITY; k++) {
            Enemy *e = &w->formation.enemies[k];
            if (!e->alive) continue;
            Vec2 enemy_pos = formation_enemy_pos(&w->formation, e);
            if (!aabb_overlap(b->pos, bullet_size, enemy_pos, enemy_hit_size(e->type))) continue;

            b->alive = false;   /* one bullet, one hit */
            EnemyState state = e->state;   /* read before the hit: formation_hit may kill it */
            if (!formation_hit(&w->formation, e)) {
                /* Only the shield took it. */
                particles_sparks(&w->particles, vec2(enemy_pos.x, enemy_pos.y + 20.0f), SPARK_CYAN, 8, 1.0f);
                emit(w, EVT_ENEMY_DAMAGED, (int)e->type, enemy_pos.x);
                add_trauma(w, 0.08f);
                break;
            }
            particles_explosion(&w->particles, enemy_pos, enemy_color(e->type));
            emit(w, EVT_ENEMY_KILLED, (int)e->type, enemy_pos.x);
            add_trauma(w, 0.25f);
            add_score(w, enemy_score(e->type, state));

            if (e->type == ENEMY_SPLITTER) {
                Enemy *parts[2];
                int made = formation_split(&w->formation, enemy_pos, parts);
                for (int p = 0; p < made; p++) {
                    emit(w, EVT_ENEMY_SPAWNED, (int)parts[p]->type, parts[p]->pos.x);
                }
            }
            break;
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
        const BarrierSegment *seg = barriers_hit_box(&w->barriers, b->pos, bullet_size, 1);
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
        if (aabb_overlap(b->pos, bullet_size, w->player.pos, player_size)) {
            b->alive = false;
            return true;
        }
    }
    return false;
}

/* Splitlings that reach the ground line explode (no points): the blast
 * can catch the player if they're close. */
static void ground_free_enemies(World *w)
{
    for (int k = FORMATION_MAX; k < FORMATION_CAPACITY; k++) {
        Enemy *e = &w->formation.enemies[k];
        if (e->alive && e->pos.y > WORLD_GROUND_Y - 10.0f) {
            emit(w, EVT_ENEMY_ESCAPED, (int)e->type, e->pos.x);
            formation_kill(&w->formation, e);
            ground_blast(w, e->pos.x, BLAST_SPLIT, 0);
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

/* Brings the ship back after a death, where it died, blinking (invulnerable)
 * for a moment. */
static void respawn_player(World *w)
{
    float x = w->player.pos.x;
    player_init(&w->player);
    w->player.pos.x = x;                 /* respawn where you died */
    w->player.prev_pos = w->player.pos;
    w->player.invuln_timer = profile(w)->respawn_invuln;
}

/* 'cause' goes out as the EVT_PLAYER_HIT value: 0 = shot or rammed,
 * 2 = a bomb or a blast, 3 = the boss laser (1, "the invaders landed", is
 * sent elsewhere). */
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
    set_phase(w, PHASE_PLAYER_DEAD);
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
    if (w->phase == PHASE_PLAYER_DEAD) {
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
}

/* ---------------------------------------------------------------------------
 * Update
 * --------------------------------------------------------------------------- */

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

    /* Effects keep moving in every phase (an explosion plays out even
     * during game over). Updating them first means particles spawned
     * below start moving on the NEXT tick, from exactly where they spawned. */
    particles_update(&w->particles, dt);
    barriers_update(&w->barriers, dt);

    switch (w->phase) {
    case PHASE_WAVE_INTRO:
        player_update(&w->player, input, NULL, dt);   /* NULL: can move, can't fire */
        formation_update(&w->formation, dt, false);
        update_boss(w, dt, false);                     /* flies in */
        if (w->phase_time >= WAVE_INTRO_TIME) {
            set_phase(w, PHASE_PLAYING);
        }
        break;

    case PHASE_PLAYING:
        if (player_update(&w->player, input, &w->player_bullets, dt)) {
            Vec2 muzzle = vec2(w->player.pos.x, w->player.pos.y + PLAYER_MUZZLE_Y);
            particles_muzzle_flash(&w->particles, muzzle, SPARK_CYAN);
            emit(w, EVT_SHOT_FIRED, 0, muzzle.x);
        }
        formation_update(&w->formation, dt, true);
        update_dives(w, dt);
        update_diver_bombs(w, dt);
        update_boss(w, dt, true);
        update_hazards(w, dt);
        update_enemy_fire(w, dt);
        update_player_bullets(w, dt);
        bullet_pool_update(&w->enemy_bullets, dt);
        emit_trails(w, &w->player_bullets, PLAYER_TRAIL, PLAYER_TRAIL_LIFE);
        emit_trails(w, &w->enemy_bullets, ENEMY_TRAIL, ENEMY_TRAIL_LIFE);

        collide_player_bullets(w);
        erase_barriers_under_enemies(w);

        if (w->formation.alive_count == 0 && !boss_active(&w->boss)) {
            GameEvent cleared = make_event(w, EVT_WAVE_CLEARED, 0, CENTER_X);
            cleared.flawless  = !w->wave_life_lost;
            cleared.perfect   = (w->wave_shots_missed == 0);
            events_push(&w->events, &cleared);
            add_score(w, WAVE_CLEAR_BONUS * w->wave);
            add_trauma(w, 0.4f);
            w->hitstop_ticks = HITSTOP_WAVE_CLEAR;
            start_wave(w);
        } else if (formation_lowest_y(&w->formation) >= w->player.pos.y - PLAYER_HIT_H * 0.5f
                   && w->cheat_infinite_lives) {
            /* Dev cheat: a landing is just one more (free) death, and the
             * same wave starts again from the top of the screen. */
            kill_player(w, 0);
            spawn_formation(w);
        } else if (formation_lowest_y(&w->formation) >= w->player.pos.y - PLAYER_HIT_H * 0.5f) {
            /* The invaders reached the player's row: instant game over. */
            w->lives     = 0;
            w->wave_life_lost = true;
            w->death_pos = w->player.pos;
            particles_player_explosion(&w->particles, w->death_pos);
            emit(w, EVT_PLAYER_HIT, 1, w->death_pos.x);   /* 1 = the invaders landed */
            emit(w, EVT_GAME_OVER, 0, CENTER_X);
            add_trauma(w, 1.0f);
            w->hitstop_ticks = HITSTOP_PLAYER_DEATH;
            set_phase(w, PHASE_GAME_OVER);
        } else if (collide_enemy_bullets(w) || collide_enemy_bodies(w)) {
            kill_player(w, 0);
        } else if (collide_hazards(w)) {
            kill_player(w, 2);
        } else if (collide_boss_laser(w)) {
            kill_player(w, 3);
        } else {
            ground_free_enemies(w);
        }
        break;

    case PHASE_PLAYER_DEAD:
        formation_update(&w->formation, dt, false);
        update_player_bullets(w, dt);
        emit_trails(w, &w->player_bullets, PLAYER_TRAIL, PLAYER_TRAIL_LIFE);
        collide_player_bullets(w);   /* shots already in flight still count */
        update_boss(w, dt, false);   /* keeps moving (or finishes blowing up), holds fire */
        update_hazards(w, dt);       /* blasts finish their animation */
        ground_free_enemies(w);
        if (w->phase_time >= PLAYER_DEAD_TIME) {
            if (w->lives > 0) {
                respawn_player(w);
                set_phase(w, PHASE_PLAYING);
            } else {
                set_phase(w, PHASE_GAME_OVER);
                emit(w, EVT_GAME_OVER, 0, CENTER_X);
            }
        }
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
