/* =============================================================================
 * game/formation_internal.h: helpers SHARED by the formation's own .c files
 *
 * The formation is split over several files (M14: formation.c,
 * formation_entry.c, formation_dive.c, formation_draw.c, enemy.c). They
 * share some constants and a few helpers; this header declares them, and
 * ONLY those files include it. The rest of the game uses formation.h.
 * ============================================================================= */
#pragma once

#include "game/formation.h"
#include "core/config.h"   /* WORLD_SCALE */

#define CELL_W            (110.0f * WORLD_SCALE)   /* horizontal spacing between enemies */
#define SCREEN_MARGIN      40.0f   /* how close to the screen edge they come */
/* Drones. */
#define DRONE_FALL        125.0f   /* steady downward speed */
#define TELEPORT_WARN      0.7f    /* seconds of shimmer (and a ghost at the new slot) before a jump */
#define TELEPORT_MIN       3.0f    /* seconds between jumps: at least...                    */
#define TELEPORT_MAX       6.0f    /* ...and at most                                        */
#define ELITE_SIZE         1.7f    /* an Elite is this much bigger than a normal enemy      */

/* --- in game/formation.c --- */
/* The row and column of a GRID enemy, from where it sits in the array.
 * 'e - f->enemies' is POINTER ARITHMETIC: subtracting two pointers into the
 * same array gives how many elements apart they are, i.e. e's index. */
int formation_enemy_index(const Formation *f, const Enemy *e);
/* Where grid slot 'index', with offset 'local' from the origin, is this
 * tick (prev = false) or last tick (true). */
Vec2 formation_slot_xy(const Formation *f, int index, Vec2 local, bool prev);
/* The slot of grid enemy 'e' this tick (prev = false) or last tick (true). */
Vec2 formation_slot_at(const Formation *f, const Enemy *e, bool prev);
/* The offset from the origin of the EMPTY grid slot 'index' (a dead enemy's
 * 'local' can't be trusted: the slot may never have been used). */
Vec2 formation_empty_slot_local(const Formation *f, int index);

/* --- in game/formation_entry.c --- */
/* One step along the entry curve. 'dt' is already scaled by the enemy speed. */
void formation_update_entering(Formation *f, Enemy *e, float dt);
/* One step of a bonus flyer: wait, then along its curve at an even pace,
 * then gone. */
void formation_update_flyby(Formation *f, Enemy *e, float dt);

/* --- in game/formation_dive.c --- */
/* Moves one enemy that's out of its slot, by its state. */
void formation_update_mover(Formation *f, Enemy *e, float dt, bool moving);
/* Teleporters (M11): every few seconds each one picks an empty slot,
 * shimmers there and at home for TELEPORT_WARN seconds, then jumps. The
 * jump MOVES the enemy to another element of the array (its index is its
 * slot), so the struct is copied and the old element marked dead.
 * alive_count doesn't change: it's the same enemy. */
void formation_update_teleporters(Formation *f, float dt);

/* --- in game/formation_draw.c --- */
/* The angle a flying enemy faces: 0 = straight down (+y). atan2 gives the
 * angle of the velocity vector; the shape points along +y, hence the
 * swapped arguments and minus sign. */
float formation_heading(const Enemy *e);
