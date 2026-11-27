/* =============================================================================
 * audio/sound_events.c: event -> sound table (see sound_events.h)
 * ============================================================================= */

#include "audio/sound_events.h"

#include "audio/audio.h"
#include "core/config.h"
#include "core/math.h"
#include "game/pickup.h"   /* WeaponType and PickupType, for sounds that depend on the value */
#include "game/formation.h"   /* EnemyType (the Kamikaze's own dive sound) */
#include "game/wave_event.h"  /* WaveEventType (M11: the EMP and flare sounds) */

/* One row per event type that makes a sound. Events not listed (score
 * changes, missed shots...) are silent. The volumes are the ones tuned in
 * M3 when the rules still requested sounds directly. */
typedef struct EventSound {
    bool  has_sound;
    SfxId id;
    float volume;
} EventSound;

/* M16: which sound each event plays, and how loud: the game's mix, kept
 * with the sounds themselves rather than in data/tuning.cfg. */
static const EventSound EVENT_SOUNDS[EVT_COUNT] = {
    [EVT_SHOT_FIRED]    = { true, SFX_PLAYER_SHOT,    0.8f },
    [EVT_ENEMY_FIRED]   = { true, SFX_ENEMY_SHOT,     0.7f },
    [EVT_ENEMY_KILLED]  = { true, SFX_ENEMY_EXPLODE,  1.0f },
    [EVT_ENEMY_DAMAGED] = { true, SFX_SHIELD_HIT,     0.9f },
    [EVT_ENEMY_DIVE]    = { true, SFX_DIVE,           0.8f },
    /* EVT_ENEMY_ESCAPED has no sound of its own: a landing Splitling also
     * sends EVT_BLAST, and that one is heard. */
    [EVT_ENEMY_CRASHED] = { true, SFX_ENEMY_EXPLODE,  0.9f },
    [EVT_BOMB_DROPPED]  = { true, SFX_BOMB_DROP,      0.7f },
    [EVT_BLAST]         = { true, SFX_BLAST,          1.0f },
    [EVT_BARRIER_HIT]   = { true, SFX_BARRIER_HIT,    0.8f },
    [EVT_BOSS_APPEARED]  = { true, SFX_BOSS_ALARM,     1.0f },
    [EVT_BOSS_ARMOR_HIT] = { true, SFX_SHIELD_HIT,     0.5f },
    [EVT_BOSS_DAMAGED]   = { true, SFX_BOSS_HIT,       0.9f },
    [EVT_BOSS_TURRET_DESTROYED] = { true, SFX_ENEMY_EXPLODE, 1.0f },
    [EVT_BOSS_PHASE]     = { true, SFX_BOSS_ALARM,     0.8f },
    [EVT_BOSS_LASER_WARNING] = { true, SFX_LASER_CHARGE, 1.0f },
    [EVT_BOSS_LASER_FIRED]   = { true, SFX_LASER_FIRE,   1.0f },
    [EVT_BOSS_EXPLOSION] = { true, SFX_ENEMY_EXPLODE,  0.7f },
    [EVT_BOSS_DEFEATED]  = { true, SFX_PLAYER_EXPLODE, 1.0f },
    [EVT_MISSILE_LAUNCHED] = { true, SFX_DIVE,         0.7f },   /* a rising whoosh */
    [EVT_MINE_DROPPED]   = { true, SFX_BOMB_DROP,      0.6f },
    [EVT_BARRIER_BROKEN] = { true, SFX_BARRIER_BREAK, 0.9f },
    [EVT_SHOT_CLASH]    = { true, SFX_BULLET_CLASH,   0.9f },
    [EVT_BOMB_SHOT]     = { true, SFX_BULLET_CLASH,   1.0f },
    [EVT_BULLET_FIZZLE] = { true, SFX_GROUND_FIZZLE,  0.6f },
    [EVT_PLAYER_HIT]    = { true, SFX_PLAYER_EXPLODE, 1.0f },
    [EVT_WAVE_STARTED]  = { true, SFX_WAVE_START,     0.8f },
    [EVT_WAVE_CLEARED]  = { true, SFX_WAVE_CLEAR,     0.9f },
    [EVT_PICKUP_DROPPED]    = { true, SFX_PICKUP_DROP, 0.8f },
    [EVT_POWERUP_COLLECTED] = { true, SFX_POWERUP,     1.0f },
    [EVT_POWERUP_EXPIRED]   = { true, SFX_POWER_DOWN,  0.9f },
    /* EVT_SPECIAL_STORED and EVT_STORAGE_FULL are silent: the catch already chimes. */
    [EVT_SLOT_SELECTED]     = { true, SFX_MENU_MOVE,   0.9f },
    [EVT_SPECIAL_USED]      = { true, SFX_SPECIAL_USE, 1.0f },
    [EVT_SPECIAL_DENIED]    = { true, SFX_DENIED,      1.0f },
    [EVT_SHIELD_BROKEN]     = { true, SFX_SHIELD_BREAK, 1.0f },
    [EVT_COMBO_CHANGED]     = { true, SFX_COMBO_UP,    0.8f },   /* silent when it breaks (value 1): see below */
    [EVT_EXTRA_LIFE]        = { true, SFX_EXTRA_LIFE,  1.0f },
    [EVT_MEDAL_COLLECTED]   = { true, SFX_MEDAL,       0.9f },
    [EVT_MEDAL_LOST]        = { true, SFX_GROUND_FIZZLE, 0.6f },
    [EVT_CARRIER_APPEARED]  = { true, SFX_CARRIER,     0.9f },
    [EVT_CARRIER_DAMAGED]   = { true, SFX_SHIELD_HIT,  0.9f },
    [EVT_CARRIER_DESTROYED] = { true, SFX_ENEMY_EXPLODE, 1.0f },
    [EVT_UPGRADE_OFFERED]   = { true, SFX_ACHIEVEMENT, 0.8f },
    [EVT_UPGRADE_SELECTED]  = { true, SFX_MENU_MOVE,   1.0f },
    [EVT_UPGRADE_CHOSEN]    = { true, SFX_POWERUP,     1.0f },
    [EVT_ENEMY_TELEPORTED]  = { true, SFX_TELEPORT,    0.8f },
    [EVT_BONUS_STARTED]     = { true, SFX_WAVE_START,  0.9f },
    [EVT_BONUS_GROUP]       = { true, SFX_MEDAL,       1.0f },
    [EVT_BONUS_ENDED]       = { true, SFX_WAVE_CLEAR,  0.9f },   /* a perfect one: see below */
    [EVT_WAVE_EVENT_WARNING] = { true, SFX_BOSS_ALARM, 0.7f },
    [EVT_WAVE_EVENT_STARTED] = { true, SFX_BLAST,      0.8f },   /* the EMP and the flare: see below */
    [EVT_METEOR_DESTROYED]   = { true, SFX_ENEMY_EXPLODE, 0.8f },
    [EVT_SHIP_OVERHEATED]    = { true, SFX_POWER_DOWN, 1.0f },
    [EVT_BONUS_HIT]          = { true, SFX_ENEMY_EXPLODE, 1.0f },
    [EVT_WALLS_UPGRADED]     = { true, SFX_POWERUP,       0.8f },
};

bool sound_for_event(const GameEvent *e, SfxId *id, float *volume, float *pan)
{
    if (e->type < 0 || e->type >= EVT_COUNT || !EVENT_SOUNDS[e->type].has_sound) {
        return false;
    }
    if (e->type == EVT_COMBO_CHANGED && e->value <= 1) {
        return false;   /* only a RISING combo chimes; a broken chain is silent */
    }
    *id     = EVENT_SOUNDS[e->type].id;
    *volume = EVENT_SOUNDS[e->type].volume;
    /* The one event whose sound depends on its value: the shot sound
     * follows the weapon (M9). Rapid fire is quieter, since it fires
     * many times a second. The smart bomb and slow-mo have their own. */
    if (e->type == EVT_SPECIAL_USED && e->value == PICKUP_BOMB) {
        *id = SFX_SMART_BOMB;            /* these two specials have sounds of their own */
    } else if (e->type == EVT_SPECIAL_USED && e->value == PICKUP_SLOWMO) {
        *id = SFX_SLOWMO;
    } else if (e->type == EVT_WAVE_EVENT_STARTED && e->value == WEVENT_EMP) {
        *id = SFX_SLOWMO;                /* a falling "power down" sweep */
    } else if (e->type == EVT_WAVE_EVENT_STARTED && e->value == WEVENT_FLARE) {
        *id = SFX_LASER_FIRE;            /* a roar of fire */
    } else if (e->type == EVT_BONUS_ENDED && e->perfect) {
        *id = SFX_EXTRA_LIFE;            /* M11: a perfect bonus stage gets the triumphant arpeggio */
    } else if (e->type == EVT_ENEMY_DIVE && e->value == ENEMY_KAMIKAZE) {
        *id = SFX_KAMIKAZE;              /* M11: a Kamikaze screams instead of whistling */
    } else if (e->type == EVT_SHOT_FIRED && e->value == WEAPON_LASER) {
        *id = SFX_PLAYER_LASER;
    } else if (e->type == EVT_SHOT_FIRED && e->value == WEAPON_RAPID) {
        *volume *= 0.6f;
    }
    /* x 0..GAME_WIDTH -> pan -1..+1 */
    *pan    = clampf(e->x / (float)GAME_WIDTH * 2.0f - 1.0f, -1.0f, 1.0f);
    return true;
}

void sound_events_listener(void *ctx, const GameEvent *e)
{
    /* The bus gives us back the pointer we subscribed with. We KNOW it's
     * the App's Audio, so converting 'void *' back to 'Audio *' is safe. */
    Audio *audio = ctx;
    SfxId id;
    float volume, pan;
    if (sound_for_event(e, &id, &volume, &pan)) {
        audio_play(audio, id, volume, pan);
    }
}
