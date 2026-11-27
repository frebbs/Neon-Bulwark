/* =============================================================================
 * game/world_internal.h: helpers SHARED by the World's own .c files
 *
 * The World's rules are split over several files (world.c: phases, enemies,
 * collisions; world_powerups.c: drops, catching, storage, specials). They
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
void world_boss_defeated(World *w);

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
