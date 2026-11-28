/* =============================================================================
 * game/storage.h: the 3 slots that hold specials for later (M9 stage 2)
 *
 * Specials (shield, drones, smart bomb, slow-mo, repair: see pickup.h) don't
 * act when caught: they go into the first free slot. The player picks a slot
 * (SLOT_PREV / SLOT_NEXT) and uses it (USE). Using one empties its slot and
 * the ones to its right slide left, so the slots always fill from the left
 * and there are never gaps.
 *
 * The storage belongs to the World, NOT the Player: a death rebuilds the
 * Player (player_init) and takes the active power-ups with it, but what is
 * stored survives. Only a new game empties it.
 *
 * A plain struct with a fixed array, no pointers: copying it copies
 * everything, and memset to zero gives an empty storage.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/pickup.h"

enum { STORAGE_SLOTS = 3, STORAGE_MAX = 4 };   /* 3 slots; a 4th with the BIGGER STORAGE upgrade */

typedef struct Storage {
    PickupType slots[STORAGE_MAX];     /* slots[0 .. count-1] are filled */
    int        count;                  /* how many are filled            */
    int        capacity;               /* how many slots there are (3, or 4 with the upgrade) */
    int        selected;               /* the slot USE would use (0 when empty) */
} Storage;

/* Empty, with STORAGE_SLOTS slots. */
void storage_clear(Storage *s);

/* Puts 'type' into the first free slot. Returns false if all are full. */
bool storage_add(Storage *s, PickupType type);

/* Moves the selection one slot right (+1) or left (-1), wrapping round.
 * Returns false (nothing to choose from) if fewer than 2 are filled. */
bool storage_cycle(Storage *s, int dir);

/* The selected special, written to '*out'. False if the storage is empty
 * ('*out' is then not touched). */
bool storage_selected(const Storage *s, PickupType *out);

/* Empties the selected slot; the slots to its right slide left. */
void storage_remove_selected(Storage *s);
