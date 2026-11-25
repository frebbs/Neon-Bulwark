/* =============================================================================
 * game/storage.c: the special slots (see storage.h)
 * ============================================================================= */

#include "game/storage.h"

#include <string.h>

void storage_clear(Storage *s)
{
    memset(s, 0, sizeof *s);
    s->capacity = STORAGE_SLOTS;
}

bool storage_add(Storage *s, PickupType type)
{
    if (s->count >= s->capacity) {
        return false;
    }
    s->slots[s->count++] = type;   /* store, THEN count up (post-increment) */
    return true;
}

bool storage_cycle(Storage *s, int dir)
{
    if (s->count < 2) {
        return false;
    }
    /* '+ s->count' before '%' keeps the result positive when going left
     * from slot 0: in C, -1 % 3 is -1, not 2. */
    s->selected = (s->selected + dir + s->count) % s->count;
    return true;
}

bool storage_selected(const Storage *s, PickupType *out)
{
    if (s->count == 0) {
        return false;
    }
    *out = s->slots[s->selected];
    return true;
}

void storage_remove_selected(Storage *s)
{
    if (s->count == 0) {
        return;
    }
    /* Slide everything right of the selection one slot left. memmove (not
     * memcpy) because the source and destination overlap. */
    int after = s->count - s->selected - 1;
    memmove(&s->slots[s->selected], &s->slots[s->selected + 1], (size_t)after * sizeof s->slots[0]);
    s->count--;
    if (s->selected >= s->count) {
        s->selected = s->count > 0 ? s->count - 1 : 0;
    }
}
