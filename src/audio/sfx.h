/* =============================================================================
 * audio/sfx.h: sound effect IDs and the built-in retro synthesiser
 *
 * Instead of loading recorded sound files, every effect is GENERATED when the
 * game starts, from a handful of numbers: a waveform, a pitch sweep, a volume
 * envelope and a filter. That's how early-80s arcade sound chips worked, and
 * it's the idea behind tools like "sfxr". It suits the neon-retro look, needs
 * no asset files, and a sound is easy to tweak by changing a number.
 *
 * This file has no SDL audio calls, so the game rules (which only need the
 * SfxId names) and the tests can include it without opening a sound device.
 * ============================================================================= */
#pragma once

#include <stdbool.h>

/* One entry per sound the game can play. */
typedef enum SfxId {
    SFX_PLAYER_SHOT,
    SFX_ENEMY_SHOT,
    SFX_ENEMY_EXPLODE,
    SFX_PLAYER_EXPLODE,
    SFX_BULLET_CLASH,     /* player shot hits an enemy shot */
    SFX_GROUND_FIZZLE,    /* enemy shot hits the ground line */
    SFX_WAVE_START,
    SFX_WAVE_CLEAR,
    SFX_MENU_MOVE,        /* menu selection moved / value changed */
    SFX_MENU_SELECT,      /* menu item confirmed */
    SFX_ACHIEVEMENT,      /* jingle for an unlocked achievement */
    SFX_SHIELD_HIT,       /* a shot bounced off a Shielded enemy's shield */
    SFX_DIVE,             /* a Diver peels off the formation */
    SFX_BOMB_DROP,        /* a Diver lets go of a bomb */
    SFX_BLAST,            /* a bomb or Splitling explodes on the ground */
    SFX_BARRIER_HIT,      /* a shot fizzles on a barrier segment */
    SFX_BARRIER_BREAK,    /* barrier segments shatter */
    SFX_BOSS_ALARM,       /* a boss arrives / gets angrier: a two-tone siren */
    SFX_BOSS_HIT,         /* a shot hurts the boss: a deep metallic thud */
    SFX_LASER_CHARGE,     /* the boss laser warming up: a rising whine */
    SFX_LASER_FIRE,       /* the beam: a harsh buzzing roar */
    /* M9 power-ups */
    SFX_PICKUP_DROP,      /* a capsule dropped: a soft two-note chime */
    SFX_POWERUP,          /* a capsule caught: a fast rising sparkle */
    SFX_POWER_DOWN,       /* a power-up weapon ran out: two falling notes */
    SFX_PLAYER_LASER,     /* the laser weapon's shot: a bright zap */
    SFX_SPECIAL_USE,      /* a special switched on: a rising whoosh with a chime */
    SFX_SMART_BOMB,       /* the smart bomb: a huge deep boom */
    SFX_SLOWMO,           /* slow-mo: a long falling "tape slowing down" sweep */
    SFX_SHIELD_BREAK,     /* the shield popped: a glassy crack */
    SFX_DENIED,           /* can't use that now: a short low buzz */
    /* M9 stage 3: bonuses */
    SFX_COMBO_UP,         /* the combo multiplier went up: a quick bright blip pair */
    SFX_EXTRA_LIFE,       /* an extra life: a longer triumphant arpeggio */
    SFX_MEDAL,            /* a medal caught: a sparkly ping */
    SFX_CARRIER,          /* the carrier arrives: a warbling two-tone hum */
    SFX_TELEPORT,         /* M11: a Teleporter jumps: a quick rising shimmer */
    SFX_KAMIKAZE,         /* M11: a Kamikaze goes: a rising scream */
    SFX_COUNT
} SfxId;

/* Generates sound 'id' as mono float samples (-1..1) at 'sample_rate'.
 *
 * On success, '*out_samples' points to a NEW HEAP BUFFER of '*out_count'
 * floats, and the CALLER OWNS it: it must be released with SDL_free().
 * Returns false (and sets nothing) if memory runs out.
 *
 * 'float **out_samples' is a pointer to the caller's pointer variable. The
 * function needs that extra level so it can make the caller's pointer point
 * at the buffer it allocates. */
bool sfx_generate(SfxId id, int sample_rate, float **out_samples, int *out_count);

/* A short lowercase name for each sound ("player_shot"...), used for file
 * names of the generated sample sets (assets/sfx/<set>/<name>.wav). */
const char *sfx_name(SfxId id);

/* M14: sounds the player must hear even when the mixer is full (the smart
 * bomb, the ship blowing up, an extra life, an achievement): the mixer
 * steals other voices first. */
bool sfx_important(SfxId id);
