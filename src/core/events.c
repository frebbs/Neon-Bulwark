/* =============================================================================
 * core/events.c: event queue and bus (see events.h)
 * ============================================================================= */

#include "core/events.h"

#include <SDL3/SDL.h>

void events_clear(EventQueue *q)
{
    q->count = 0;   /* the old items stay in memory but count says they're gone */
}

bool events_push(EventQueue *q, const GameEvent *e)
{
    if (q->count >= EVENT_QUEUE_MAX) {
        if (q->dropped++ == 0) SDL_Log("Event queue full: events dropped this tick (raise EVENT_QUEUE_MAX)");
        return false;
    }
    /* '*e' is the whole struct the pointer points at, so this line COPIES
     * it into the array. The caller's event can go out of scope afterwards. */
    q->items[q->count++] = *e;
    return true;
}

void event_bus_init(EventBus *bus)
{
    SDL_memset(bus, 0, sizeof *bus);
}

bool event_bus_subscribe(EventBus *bus, EventListener fn, void *ctx)
{
    if (fn == NULL || bus->count >= EVENT_BUS_MAX_LISTENERS) {
        SDL_Log("Event bus: can't add a listener (full or NULL)");
        return false;
    }
    bus->listeners[bus->count].fn  = fn;
    bus->listeners[bus->count].ctx = ctx;
    bus->count++;
    return true;
}

void event_bus_dispatch(const EventBus *bus, const EventQueue *q)
{
    for (int i = 0; i < q->count; i++) {
        for (int l = 0; l < bus->count; l++) {
            /* Calling through a function pointer looks just like a normal
             * call. Each listener gets back the ctx it subscribed with. */
            bus->listeners[l].fn(bus->listeners[l].ctx, &q->items[i]);
        }
    }
}

static const char *const EVENT_NAMES[EVT_COUNT] = {
    [EVT_GAME_STARTED]  = "game_started",
    [EVT_WAVE_STARTED]  = "wave_started",
    [EVT_WAVE_CLEARED]  = "wave_cleared",
    [EVT_SHOT_FIRED]    = "shot_fired",
    [EVT_SHOT_MISSED]   = "shot_missed",
    [EVT_ENEMY_FIRED]   = "enemy_fired",
    [EVT_ENEMY_KILLED]  = "enemy_killed",
    [EVT_ENEMY_DAMAGED] = "enemy_damaged",
    [EVT_ENEMY_DIVE]    = "enemy_dive",
    [EVT_ENEMY_SPAWNED] = "enemy_spawned",
    [EVT_ENEMY_ESCAPED] = "enemy_escaped",
    [EVT_ENEMY_CRASHED] = "enemy_crashed",
    [EVT_SHOT_CLASH]    = "shot_clash",
    [EVT_BOMB_SHOT]     = "bomb_shot",
    [EVT_BULLET_FIZZLE] = "bullet_fizzle",
    [EVT_PLAYER_HIT]    = "player_hit",
    [EVT_BOMB_DROPPED]  = "bomb_dropped",
    [EVT_BLAST]         = "blast",
    [EVT_BARRIER_HIT]   = "barrier_hit",
    [EVT_BARRIER_BROKEN] = "barrier_broken",
    [EVT_BOSS_APPEARED]  = "boss_appeared",
    [EVT_BOSS_ARMOR_HIT] = "boss_armor_hit",
    [EVT_BOSS_DAMAGED]   = "boss_damaged",
    [EVT_BOSS_TURRET_DESTROYED] = "boss_turret_destroyed",
    [EVT_BOSS_PHASE]     = "boss_phase",
    [EVT_BOSS_LASER_WARNING] = "boss_laser_warning",
    [EVT_BOSS_LASER_FIRED]   = "boss_laser_fired",
    [EVT_BOSS_EXPLOSION] = "boss_explosion",
    [EVT_BOSS_DEFEATED]  = "boss_defeated",
    [EVT_MISSILE_LAUNCHED] = "missile_launched",
    [EVT_MINE_DROPPED]   = "mine_dropped",
    [EVT_PICKUP_DROPPED] = "pickup_dropped",
    [EVT_POWERUP_COLLECTED] = "powerup_collected",
    [EVT_POWERUP_EXPIRED] = "powerup_expired",
    [EVT_SPECIAL_STORED] = "special_stored",
    [EVT_STORAGE_FULL]   = "storage_full",
    [EVT_SLOT_SELECTED]  = "slot_selected",
    [EVT_SPECIAL_USED]   = "special_used",
    [EVT_SPECIAL_DENIED] = "special_denied",
    [EVT_SHIELD_BROKEN]  = "shield_broken",
    [EVT_COMBO_CHANGED]  = "combo_changed",
    [EVT_EXTRA_LIFE]     = "extra_life",
    [EVT_MEDAL_COLLECTED] = "medal_collected",
    [EVT_MEDAL_LOST]     = "medal_lost",
    [EVT_CARRIER_APPEARED] = "carrier_appeared",
    [EVT_CARRIER_DAMAGED] = "carrier_damaged",
    [EVT_CARRIER_DESTROYED] = "carrier_destroyed",
    [EVT_CARRIER_ESCAPED] = "carrier_escaped",
    [EVT_UPGRADE_OFFERED] = "upgrade_offered",
    [EVT_UPGRADE_SELECTED] = "upgrade_selected",
    [EVT_UPGRADE_CHOSEN] = "upgrade_chosen",
    [EVT_SCORE_CHANGED] = "score_changed",
    [EVT_GAME_OVER]     = "game_over",
    [EVT_ENEMY_TELEPORTED] = "enemy_teleported",
    [EVT_BONUS_STARTED] = "bonus_started",
    [EVT_BONUS_GROUP]   = "bonus_group",
    [EVT_BONUS_ENDED]   = "bonus_ended",
    [EVT_WAVE_EVENT_WARNING] = "wave_event_warning",
    [EVT_WAVE_EVENT_STARTED] = "wave_event_started",
    [EVT_METEOR_DESTROYED]   = "meteor_destroyed",
    [EVT_SHIP_OVERHEATED]    = "ship_overheated",
    [EVT_WAVE_EVENT_ENDED]   = "wave_event_ended",
    [EVT_BONUS_HIT]          = "bonus_hit",
    [EVT_WALLS_UPGRADED]     = "walls_upgraded",
};

const char *event_type_name(EventType type)
{
    return (type >= 0 && type < EVT_COUNT) ? EVENT_NAMES[type] : NULL;
}

EventType event_type_from_name(const char *name)
{
    for (int i = 0; i < EVT_COUNT; i++) {
        /* An event added to the enum but not to EVENT_NAMES has a NULL name:
         * skip it instead of handing NULL to strcmp (a crash). */
        if (EVENT_NAMES[i] != NULL && SDL_strcmp(name, EVENT_NAMES[i]) == 0) {
            return (EventType)i;
        }
    }
    return EVT_COUNT;
}
