/* =============================================================================
 * game/hooks.c: the game's answers to the engine's optional questions
 *
 * Named in game/game_info.h, called by the engine: the Daily seed, the sound
 * of an event that depends on its value, the music for what is happening,
 * the big images wanted now, and an achievement's default icon. Each is a
 * pure function of what it is given (the image hook also reads two notes the
 * drawing code leaves: see bulwark_art_wanted).
 * ============================================================================= */

#include "game/game_info.h"

#include "audio/music_stream.h"
#include "game/art.h"
#include "game/backdrop.h"     /* bulwark_menu_seconds */
#include "game/formation.h"    /* EnemyType: the Kamikaze's own dive sound */
#include "game/pickup.h"       /* PickupType, WeaponType: sounds that depend on the value */
#include "game/space.h"
#include "game/wave_event.h"   /* WaveEventType: the EMP and flare sounds */
#include "game/wavegen.h"      /* wavegen_daily_seed */
#include "game/world.h"
#include "systems/achievements.h"   /* AchIcon */

Uint64 bulwark_daily_seed(int date)
{
    /* The engine hands the day as one number, yyyymmdd; the game's seed
     * function takes the three parts. */
    return wavegen_daily_seed(date / 10000, (date / 100) % 100, date % 100);
}

bool bulwark_sound_for_event(const GameEvent *e, SfxId *id, float *volume)
{
    switch (e->type) {
    case EVT_SHOT_FIRED:
        /* The engine's row for a shot is its own "pew"; this game's gun has
         * its own sound and loudness, and the shot follows the weapon. Rapid
         * fire is quieter, since it fires many times a second. */
        *id = SFX_PLAYER_SHOT;
        *volume = 0.8f;
        if (e->value == WEAPON_LASER) *id = SFX_PLAYER_LASER;
        else if (e->value == WEAPON_RAPID) *volume *= 0.6f;
        break;
    case EVT_SPECIAL_USED:   /* these two specials have sounds of their own */
        if (e->value == PICKUP_BOMB) *id = SFX_SMART_BOMB;
        else if (e->value == PICKUP_SLOWMO) *id = SFX_SLOWMO;
        break;
    case EVT_WAVE_EVENT_STARTED:
        if (e->value == WEVENT_EMP) *id = SFX_SLOWMO;             /* a falling "power down" sweep */
        else if (e->value == WEVENT_FLARE) *id = SFX_LASER_FIRE;  /* a roar of fire */
        break;
    case EVT_BONUS_ENDED:
        if (e->perfect) *id = SFX_EXTRA_LIFE;   /* a perfect bonus stage gets the triumphant arpeggio */
        break;
    case EVT_ENEMY_DIVE:
        if (e->value == ENEMY_KAMIKAZE) *id = SFX_KAMIKAZE;   /* a Kamikaze screams instead of whistling */
        break;
    default:
        break;
    }
    return true;   /* (no event of this game's is silenced by its value) */
}

int bulwark_music_wanted(const World *w, MusicId want[5])
{
    /* What should be playing: the bonus music during a bonus stage and its
     * score card, the boss music while a boss is on screen (flying in,
     * fighting or blowing up), the game music otherwise. */
    MusicId now = MUSIC_GAME;
    if (w->phase == PHASE_BONUS || w->phase == PHASE_BONUS_RESULT) now = MUSIC_BONUS;
    else if (boss_active(&w->boss)) now = MUSIC_BOSS;
    int n = 0;
    want[n++] = now;
    /* ...and the other two kept ready, so a boss arriving or a bonus stage
     * beginning never waits for a file (three loops: about 35 MB). */
    static const MusicId ALL[] = { MUSIC_GAME, MUSIC_BOSS, MUSIC_BONUS };
    for (int i = 0; i < (int)SDL_arraysize(ALL); i++) {
        if (ALL[i] != now) want[n++] = ALL[i];
    }
    return n;
}

/* Two notes left by the drawing code (game/world_draw.c) each frame: was
 * the game drawn, was the menus' backdrop drawn. The engine asks for the
 * wanted images BEFORE it draws a frame, so these describe the frame
 * before: one frame late, which a streamed image never notices. They touch
 * nothing in the rules (the World is not involved at all). */
static bool s_game_drawn, s_menu_drawn;

void bulwark_note_drawn(bool game)
{
    if (game) s_game_drawn = true;
    else      s_menu_drawn = true;
}

int bulwark_art_wanted(const World *w, bool in_menus, ArtId *want, int max)
{
    (void)in_menus;   /* the two notes say more: a settings screen may sit over a game or over the title */
    int n = 0;
    if (s_game_drawn && max >= 12) {
        /* This wave's background, then the NEXT wave's (loaded early, so it
         * is ready when the wave changes) and the last one's (still fading
         * out during the intro). */
        const int wave = SDL_max(w->wave, 1);
        want[n++] = art_background(wave);
        want[n++] = art_background(wave + 1);
        if (wave > 1) want[n++] = art_background(wave - 1);
    }
    if (n < max) want[n++] = ART_NEBULA;   /* the menus' backdrop: kept, so leaving a game never shows a blank sky */
    /* The planet drifting past now, and the next one: the game's... */
    if (s_game_drawn && n + 3 <= max) n += space_planets_wanted(&w->space, &want[n]);
    /* ...and the menus' (their view is a pure function of the menu clock,
     * which the backdrop remembers). */
    if ((s_menu_drawn || !s_game_drawn) && n + 3 <= max) {
        const SpaceView menu = space_menu_view(bulwark_menu_seconds());
        n += space_planets_wanted(&menu, &want[n]);
    }
    s_game_drawn = false;
    s_menu_drawn = false;
    return n;
}

int bulwark_achievement_icon(int event)
{
    switch (event) {
    case EVT_ENEMY_KILLED: case EVT_SHOT_CLASH: case EVT_BOMB_SHOT:            return ACH_ICON_KILL;
    case EVT_BOSS_DEFEATED:                                                    return ACH_ICON_BOSS;
    case EVT_POWERUP_COLLECTED: case EVT_SPECIAL_USED: case EVT_SHIELD_BROKEN:
    case EVT_UPGRADE_CHOSEN:                                                   return ACH_ICON_POWER;
    case EVT_METEOR_DESTROYED: case EVT_WAVE_EVENT_ENDED:
    case EVT_WAVE_EVENT_STARTED:                                               return ACH_ICON_COSMOS;
    case EVT_SHOT_FIRED:                                                       return ACH_ICON_BONUS;   /* (as the game shipped: firing has no icon of its own) */
    default:                                                                   return -1;               /* the engine's choice */
    }
}
