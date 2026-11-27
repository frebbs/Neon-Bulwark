/* =============================================================================
 * game/world_internal.h: helpers SHARED by the World's own .c files
 *
 * The World's rules are split over several files (world.c: phases and the
 * main update; world_enemies.c, world_hazards.c, world_boss.c,
 * world_collide.c; world_powerups.c: drops, catching, storage, specials). They
 * need a few of each other's helpers (emit an event, add points...). This
 * header declares those, and ONLY the World's files include it: it is not
 * part of the World's public interface (world.h), so the rest of the game
 * can't call them.
 *
 * A C function is visible to the whole program unless it is 'static'. These
 * aren't static (other .c files must call them), so the 'world_' and
 * 'powerups_' prefixes keep their names from clashing with anything else.
 * ============================================================================= */
#pragma once

#include "game/world.h"

/* --- in world.c --- */
void world_emit(World *w, EventType type, int value, float x);
void world_add_score(World *w, int points);     /* x the difficulty's score multiplier */
void world_add_trauma(World *w, float amount);  /* screen shake */
const DifficultyProfile *world_profile(const World *w);
/* An enemy was destroyed (by a shot or the smart bomb): explosion, event,
 * points, a Splitter's split, and (if 'can_drop') maybe a power-up drop.
 * 'state' is the enemy's state BEFORE the hit (a diving Diver pays double). */
void world_enemy_destroyed(World *w, Enemy *e, Vec2 pos, EnemyState state, bool can_drop);
/* Lives at the start of a game: the difficulty's, + the ship's own
 * adjustment (the Strider has one fewer), at least 1. */
int world_start_lives(const World *w);
void world_boss_defeated(World *w);


/* ---------------------------------------------------------------------------
 * M14: the World split over several files. Shared constants and the
 * functions each file offers the others.
 * --------------------------------------------------------------------------- */

#define HITSTOP_PLAYER_DEATH 8       /* ticks frozen (8/60 s = 0.13 s) */
#define CENTER_X ((float)GAME_WIDTH * 0.5f)
#define BOMB_MAX_FALL       520.0f   /* terminal speed, x the difficulty's bullet speed */

/* --- in game/world.c --- */
/* Fills in an event with a snapshot of the game right now. A "compound
 * literal" with designated initialisers: fields not named are zero. */
GameEvent world_make_event(const World *w, EventType type, int value, float x);
/* Reports that something happened. Who reacts (sounds, achievements) is
 * none of the rules' business. If the queue is full the event is dropped
 * and counted in events.dropped (the tests check that stays 0). */
void world_emit(World *w, EventType type, int value, float x);
/* The difficulty profile for this session (a pointer into a static table). */
const DifficultyProfile *world_profile(const World *w);
/* Adds points, scaled by the difficulty (Easy halves them, Insane doubles).
 * '+ 0.5f' before the int cast rounds to the nearest whole point. */
void world_add_score(World *w, int points);

/* --- in game/world_boss.c --- */
/* A boss wave: no formation, the Core Warden instead. Its tier counts the
 * bosses met this game (1, 2, 3...). Its health grows by 60% of the first
 * boss's for every boss after it, times the difficulty. */
void world_start_boss(World *w);
/* Runs the boss for one tick and carries out its "to do" list: the boss
 * module decides WHAT to do, the World owns the bullets, hazards, enemies
 * and events, so it does it. 'attack' is false outside PHASE_PLAYING. */
void world_update_boss(World *w, float dt, bool attack);
/* Returns true if a beam caught the (vulnerable) ship: the Warden's
 * vertical laser, or the Prism's sweeping beam (which stops at the first
 * wall in its way: w->beam_reach). */
bool world_collide_boss_laser(World *w);
bool world_shoot_boss(World *w, Bullet *b, Vec2 bullet_size);

/* --- in game/world_hazards.c --- */
/* M11: this wave's event (if it has one) starts 8-14 s into the wave.
 * The random draw only happens for waves WITH an event, so waves without
 * one play out exactly as before. */
void world_setup_wave_event(World *w);
/* Something hit the ground: start a blast there (the World owns the radius,
 * which depends on the difficulty). If the blast pool is full there is no
 * dangerous dome, so there's no flash, sound or shake either: what you see
 * and hear is always exactly what can hurt you. Returns whether it went off. */
bool world_ground_blast(World *w, float x, Color color, int what);
/* Moves bombs and blasts; bombs that reach the ground go off. */
/* A mine goes off: an air blast round it (and a chunk out of any wall it touches). */
void world_explode_mine(World *w, Mine *m);
void world_update_hazards(World *w, float dt);
/* Returns true if a bomb or a blast caught the player. */
bool world_collide_hazards(World *w);
/* Runs this wave's event on the enemy clock 'edt'. */
void world_update_wave_event(World *w, float edt);

/* --- in game/world_enemies.c --- */
/* ---------------------------------------------------------------------------
 * Enemy fire
 * --------------------------------------------------------------------------- */
void world_update_enemy_fire(World *w, float dt);
/* Every few seconds a Diver peels off and swoops at the player. Later waves
 * dive more often, and more Divers may be out at once. */
void world_update_dives(World *w, float dt);
void world_update_diver_bombs(World *w, float dt);
/* An Escort (M11) fires its one shot on the way down, straight at the
 * ship, from the same kind of spot a Diver bombs from: roughly above it
 * and still high enough to dodge. */
void world_update_escort_shots(World *w, float dt);
void world_update_elite_fire(World *w, float dt);
/* Teleporter jumps (M11) made in the last formation update: a burst of
 * sparks where it left and where it arrived, and a sound. */
void world_show_teleports(World *w);
/* Invaders erase the barrier segments they touch. The formation marching
 * down (and a Diver flying back to its slot) simply wipes them out and
 * carries on. A DIVING Diver or a Splitling crashes into the wall instead
 * (crash_enemy), so the walls really do protect the player. */
void world_erase_barriers_under_enemies(World *w);
/* Splitlings that reach the ground line explode (no points): the blast
 * can catch the player if they're close. So do Kamikazes (M11). */
void world_ground_free_enemies(World *w);
/* Returns true if a flying enemy (Diver, Splitling) rammed the player. The
 * enemy crashes (crash_enemy): no points, and a Diver flies back home. */
bool world_collide_enemy_bodies(World *w);

/* --- in game/world_collide.c --- */
/* Leaves a fading dot behind every live bullet in 'pool'. */
void world_emit_trails(World *w, const BulletPool *pool, Color color, float life);
void world_update_player_bullets(World *w, float dt);
/* Walls/feature: every wall cell destroyed since the last tick breaks up
 * into falling glowing chips in the tier's colour. The Barriers only keep
 * a list of where (broken[]); turning that into particles is the World's
 * job, because the particle system lives here. Two chips a cell, fewer
 * when a lot broke at once (a march or a big blast) to spare the pool. */
void world_wall_debris(World *w);
void world_collide_player_bullets(World *w);
/* Returns true if the player was hit this tick. */
bool world_collide_enemy_bullets(World *w);

/* --- in world_powerups.c --- */
bool powerups_drop(World *w, Vec2 pos);                       /* a random capsule at pos */
void powerups_maybe_drop(World *w, Vec2 pos, EnemyType type); /* the per-kill drop roll */
/* Moves capsules (catching them if 'can_collect'), handles the slot keys
 * and USE (if 'can_use'), and runs down the timed specials. */
void powerups_update(World *w, const Input *input, float dt, bool can_collect, bool can_use);
/* The ship was hit: if its shield is up, the shield pops instead and this
 * returns true (the ship survives). */
bool powerups_absorb_hit(World *w);
/* The time step for everything on the ENEMY side (slow-mo slows it). */
float powerups_enemy_dt(const World *w, float dt);
/* The ship was destroyed: the active specials go with it (not the stored). */
void powerups_on_death(World *w);

/* Stage 3: bonuses. */
void powerups_new_game(World *w);    /* combo, medals, extra-life threshold, storage, carrier */
void powerups_wave_started(World *w); /* START SHIELDED, and maybe schedules this wave's carrier */
/* The invaders landed and the wave starts again: the carrier is redone like a
 * normal start, and START SHIELDED is owed until the ship respawns. */
void powerups_wave_restarted(World *w);
/* The ship came back after a death (after player_init): pays an owed wave
 * shield and any extra life deferred while it was a wreck. */
void powerups_on_respawn(World *w);
/* A kill was made: advances the combo and returns the multiplier for its points. */
int  powerups_register_kill(World *w);
/* Called after every score change: gives an extra life at each threshold. */
void powerups_check_extra_life(World *w);
/* A player bullet against the carrier. Returns true if the carrier took it. */
bool powerups_shoot_carrier(World *w, Bullet *b, Vec2 bullet_size);
/* Moves the carrier (on the enemy time step) and launches it when it's due. */
void powerups_update_carrier(World *w, float enemy_dt);

/* Stage 4: upgrades. */
/* Copies the run's upgrades into the Player (call after every player_init)
 * and the storage. */
void powerups_apply_upgrades(World *w);
/* Hit points of a fresh wall segment: the difficulty's, + TOUGHER WALLS. */
int  powerups_wall_hp(const World *w);
WallTier world_wall_tier(const World *w);   /* walls/feature: this wave's wall tier (world.c) */
void world_build_walls(World *w);           /* walls stage 2: this wave's walls, fresh (world.c) */
/* After a boss: fills w->offer. False if there's nothing left to offer. */
bool powerups_offer_upgrades(World *w);
/* PHASE_UPGRADE: left/right choose, FIRE takes it. True once taken. */
bool powerups_update_upgrade_pick(World *w, const Input *input);
