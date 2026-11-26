/* =============================================================================
 * systems/save.h: settings and hi-scores, kept in a small text file
 *
 * Everything the game remembers between runs lives in one SaveData struct,
 * stored in SDL's "pref path" (on Linux ~/.local/share/neonbulwark/
 * neon-bulwark/save.cfg) as plain "key = value" lines:
 *
 *     difficulty = 1
 *     sprites = 1
 *     music_volume = 5
 *     hiscore_normal = 12340   (before M13: still read, see legacy_hi_scores)
 *     key_fire_1 = 44          (M10: a key binding, as an SDL scancode)
 *
 * A text format is easy to read and fix by hand, and tolerant: unknown keys
 * are ignored, missing keys keep their default, and out-of-range numbers are
 * clamped. A damaged file therefore never stops the game from starting.
 *
 * Parsing and formatting work on strings in memory (save_parse,
 * save_format), so the tests can check them without touching the disk.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>   /* size_t */
#include "game/difficulty.h"
#include "game/mode.h"
#include "game/ship.h"      /* SHIP_COUNT (M11) */
#include "input/input.h"   /* Action, INPUT_KEYS_PER_ACTION: for the key bindings */

/* Player-adjustable settings. Plain ints and bools: the App turns them
 * into renderer/audio/world values (see app_apply_settings). */
typedef struct Settings {
    int  difficulty;      /* a Difficulty value */
    int  mode;            /* a GameMode value: the mode START plays (launch screen) */
    int  ship;            /* M11: a ShipType value: the ship START flies (if it's unlocked) */
    bool sprites;         /* true: generated sprites, false: vector graphics */
    bool background;      /* nebula background on/off */
    bool bloom;
    bool crt;
    bool fullscreen;
    bool render_native;   /* M11: render at the screen's own resolution (up to 4K); false = 1080p, scaled up */
    int  shake;           /* screen shake, 0..SAVE_SHAKE_STEPS (0 = off)  */
    int  master_volume;   /* 0..SAVE_VOLUME_STEPS */
    int  music_volume;    /* 0..SAVE_VOLUME_STEPS */
    /* Accessibility (M10 stage 5). */
    bool reduce_flashing; /* softer flashes, no fast blinking */
    bool colour_aid;      /* enemy shots and danger marks by shape, not hue */
    int  game_speed;      /* 0..SAVE_SPEED_STEPS-1: 100 / 85 / 70 % (see save_speed_percent) */
    bool autofire;        /* FIRE is held for you while playing */
    bool hud_large;       /* bigger in-game HUD text */
    /* Keyboard bindings (M10): SDL scancodes, keys[action][slot], 0 = empty.
     * Only the rebindable actions (input_action_rebindable) are saved. */
    int  keys[ACTION_COUNT][INPUT_KEYS_PER_ACTION];
    /* Gamepad bindings (M10): an SDL gamepad button, INPUT_PAD_LT / _RT, or
     * INPUT_PAD_NONE (-1). Saved as "pad_<name>_<slot> = N". */
    int  pads[ACTION_COUNT][INPUT_KEYS_PER_ACTION];
} Settings;

enum {
    SAVE_SHAKE_STEPS  = 4,    /* shake in quarters: 0, 25, 50, 75, 100 % */
    SAVE_VOLUME_STEPS = 10,
    SAVE_SPEED_STEPS  = 3,    /* game speed: 100, 85, 70 % */
};

/* The game speed setting 'step' (0..SAVE_SPEED_STEPS-1) as a percentage:
 * 100, 85 or 70. Out-of-range steps are clamped. */
int save_speed_percent(int step);

typedef struct SaveData {
    Settings settings;
    /* Before M13 the best score per mode and difficulty lived here:
     * legacy_hi_scores[mode][difficulty]. Now the top-10 tables do
     * (systems/scores.h). Old files are still READ into this array, and the
     * App moves each score into its empty table once; it is never written
     * back. A 2D array: MODE_COUNT rows of DIFFICULTY_COUNT ints, one block. */
    int      legacy_hi_scores[MODE_COUNT][DIFFICULTY_COUNT];
} SaveData;

/* Fills 'data' with the default settings and zero hi-scores. */
void save_defaults(SaveData *data);

/* Reads "key = value" lines from 'text' (a normal 0-terminated string) into
 * 'data'. Keys not in the text keep the value 'data' already had, so call
 * save_defaults first. */
void save_parse(SaveData *data, const char *text);

/* Writes 'data' as "key = value" lines into 'buffer' ('size' bytes).
 * Returns the text length, or 0 if the buffer was too small. */
size_t save_format(const SaveData *data, char *buffer, size_t size);

/* The save file's full path, written into 'out' ('size' bytes).
 * Returns false if SDL can't provide a pref path. */
bool save_default_path(char *out, size_t size);

/* Loads 'path' into 'data' (defaults first). A missing file is not an
 * error (first run): it returns false and 'data' holds the defaults. */
bool save_read_file(SaveData *data, const char *path);

/* Writes 'data' to 'path' SAFELY: to "<path>.tmp" first, then renames it
 * over the old file, so a crash mid-write can't leave a half-written save. */
bool save_write_file(const SaveData *data, const char *path);
