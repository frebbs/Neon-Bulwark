/* =============================================================================
 * systems/save.c: SaveData <-> "key = value" text, and the file itself
 *
 * The text format and the file handling are shared with the achievements
 * (systems/kvfile.c); this file only knows what the keys MEAN.
 * ============================================================================= */

#include "systems/save.h"

#include <stddef.h>   /* offsetof */
#include <SDL3/SDL.h>
#include "systems/kvfile.h"

/* ---------------------------------------------------------------------------
 * The key table
 *
 * Instead of one if/else per key, a TABLE describes every setting: its name
 * in the file, its range, and WHERE it lives inside Settings. 'offsetof'
 * gives the byte distance of a field from the start of the struct, so
 *     (char *)&settings + offset
 * is the address of that field. Parsing and formatting then become one loop
 * over the table: adding a setting means adding one line here.
 * --------------------------------------------------------------------------- */

typedef enum KeyType { KEY_INT, KEY_BOOL } KeyType;

typedef struct KeyDef {
    const char *name;
    KeyType     type;
    size_t      offset;   /* offsetof(Settings, field) */
    int         min, max; /* allowed range (bools: 0..1) */
} KeyDef;

static const KeyDef KEYS[] = {
    { "difficulty",    KEY_INT,  offsetof(Settings, difficulty),    0, DIFFICULTY_COUNT - 1 },
    { "mode",          KEY_INT,  offsetof(Settings, mode),          0, MODE_COUNT - 1 },
    { "ship",          KEY_INT,  offsetof(Settings, ship),          0, SHIP_COUNT - 1 },
    { "sprites",       KEY_BOOL, offsetof(Settings, sprites),       0, 1 },
    { "background",    KEY_BOOL, offsetof(Settings, background),    0, 1 },
    { "bloom",         KEY_BOOL, offsetof(Settings, bloom),         0, 1 },
    { "crt",           KEY_BOOL, offsetof(Settings, crt),           0, 1 },
    { "fullscreen",    KEY_BOOL, offsetof(Settings, fullscreen),    0, 1 },
    { "render_native", KEY_BOOL, offsetof(Settings, render_native), 0, 1 },
    { "shake",         KEY_INT,  offsetof(Settings, shake),         0, SAVE_SHAKE_STEPS },
    { "master_volume", KEY_INT,  offsetof(Settings, master_volume), 0, SAVE_VOLUME_STEPS },
    { "music_volume",  KEY_INT,  offsetof(Settings, music_volume),  0, SAVE_VOLUME_STEPS },
    { "reduce_flashing", KEY_BOOL, offsetof(Settings, reduce_flashing), 0, 1 },
    { "autofire",      KEY_BOOL, offsetof(Settings, autofire),      0, 1 },
    { "colour_aid",    KEY_BOOL, offsetof(Settings, colour_aid),    0, 1 },
    { "game_speed",    KEY_INT,  offsetof(Settings, game_speed),    0, SAVE_SPEED_STEPS - 1 },
    { "hud_large",     KEY_BOOL, offsetof(Settings, hud_large),     0, 1 },
};
enum { KEY_COUNT = sizeof KEYS / sizeof KEYS[0] };

/* Hi-score keys, one per mode and difficulty. Classic keeps the names it
 * had before modes existed ("hiscore_normal"), so old save files still
 * work; the others add the mode: "hiscore_endless_normal". */
static const char *const DIFFICULTY_KEYS[DIFFICULTY_COUNT] = {
    [DIFFICULTY_EASY]   = "easy",
    [DIFFICULTY_NORMAL] = "normal",
    [DIFFICULTY_HARD]   = "hard",
    [DIFFICULTY_INSANE] = "insane",
};
static const char *const MODE_KEYS[MODE_COUNT] = {
    [MODE_CLASSIC] = "",   /* no mode part */
    [MODE_ENDLESS] = "endless_",
    [MODE_DAILY]   = "daily_",
};

/* Builds a hi-score key into the caller's buffer 'out'. */
static void hiscore_key(int mode, int difficulty, char *out, size_t size)
{
    SDL_snprintf(out, size, "hiscore_%s%s", MODE_KEYS[mode], DIFFICULTY_KEYS[difficulty]);
}

/* Key binding names in the file (M10): "key_<name>_<slot 1 or 2>", e.g.
 * "key_fire_1 = 44". The value is an SDL scancode (a number for a physical
 * key position; 44 = Space); 0 = empty. Only rebindable actions appear. */
static const char *bind_name(Action a)
{
    switch (a) {
    case ACTION_MOVE_LEFT:  return "move_left";
    case ACTION_MOVE_RIGHT: return "move_right";
    case ACTION_FIRE:       return "fire";
    case ACTION_USE:        return "use";
    case ACTION_SLOT_PREV:  return "slot_prev";
    case ACTION_SLOT_NEXT:  return "slot_next";
    case ACTION_MENU:       return "pause";
    default:                return NULL;   /* not rebindable: never saved */
    }
}

static void bind_key_name(Action a, int slot, char *out, size_t size)
{
    SDL_snprintf(out, size, "key_%s_%d", bind_name(a), slot + 1);
}

static void bind_pad_name(Action a, int slot, char *out, size_t size)
{
    SDL_snprintf(out, size, "pad_%s_%d", bind_name(a), slot + 1);
}

int save_speed_percent(int step)
{
    /* A small lookup table: index = setting step. 'static const' keeps it
     * in read-only memory, built once, not on the stack every call. */
    static const int PERCENT[SAVE_SPEED_STEPS] = { 100, 85, 70 };
    return PERCENT[SDL_clamp(step, 0, SAVE_SPEED_STEPS - 1)];
}

/* Hi-scores are capped so a hand-edited file can't overflow an int later. */
#define SAVE_MAX_SCORE 999999999

void save_defaults(SaveData *data)
{
    SDL_memset(data, 0, sizeof *data);
    data->settings = (Settings){
        .difficulty    = DIFFICULTY_NORMAL,
        .mode          = MODE_CLASSIC,
        .ship          = SHIP_VANGUARD,
        .sprites       = true,
        .background    = true,
        .bloom         = true,
        .crt           = false,
        .fullscreen    = false,
        .render_native = false,   /* 1080p by default; NATIVE goes up to 4K */
        .shake         = SAVE_SHAKE_STEPS,   /* full shake */
        .master_volume = 8,
        .music_volume  = 5,
    };
    for (int a = 0; a < ACTION_COUNT; a++) {
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            data->settings.keys[a][b] = (int)input_default_key((Action)a, b);
            data->settings.pads[a][b] = input_default_button((Action)a, b);
        }
    }
}

static void apply_key(SaveData *data, const char *key, long value)
{
    for (int i = 0; i < KEY_COUNT; i++) {
        const KeyDef *k = &KEYS[i];
        if (SDL_strcmp(key, k->name) != 0) continue;

        int v = (int)SDL_clamp(value, (long)k->min, (long)k->max);
        /* The field's address: start of the Settings struct, as a BYTE
         * pointer (char *), plus the field's byte offset. Then we tell C
         * what type lives there by casting to int * or bool *. */
        char *field = (char *)&data->settings + k->offset;
        if (k->type == KEY_INT) {
            *(int *)field = v;
        } else {
            *(bool *)field = (v != 0);
        }
        return;
    }
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            char name[48];
            hiscore_key(m, d, name, sizeof name);
            if (SDL_strcmp(key, name) == 0) {
                data->hi_scores[m][d] = (int)SDL_clamp(value, 0L, (long)SAVE_MAX_SCORE);
                return;
            }
        }
    }
    for (int a = 0; a < ACTION_COUNT; a++) {
        if (bind_name((Action)a) == NULL) continue;
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            char name[48];
            bind_key_name((Action)a, b, name, sizeof name);
            if (SDL_strcmp(key, name) != 0) continue;
            /* A key that can't be bound (Esc, out of range...) keeps the
             * default; 0 means "left empty on purpose". */
            if (value == 0 || input_key_bindable((SDL_Scancode)value)) {
                data->settings.keys[a][b] = (int)value;
            }
            return;
        }
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            char name[48];
            bind_pad_name((Action)a, b, name, sizeof name);
            if (SDL_strcmp(key, name) != 0) continue;
            if (value == INPUT_PAD_NONE || input_button_bindable((int)value)) {
                data->settings.pads[a][b] = (int)value;
            }
            return;
        }
    }
    /* Unknown key: ignored (maybe a newer version wrote it). */
}

/* kv_parse calls this for every "key = value" line. 'ctx' is the SaveData
 * that save_parse passed in, handed back to us as a 'void *': we know what
 * it really is, so we convert it back. */
static void on_entry(void *ctx, const char *section, const char *key, const char *value_text)
{
    (void)section;   /* the save file has no sections */
    SaveData *data = ctx;
    long value;
    if (kv_parse_int(value_text, &value)) {
        apply_key(data, key, value);
    }
}

void save_parse(SaveData *data, const char *text)
{
    kv_parse(text, on_entry, data);
}

size_t save_format(const SaveData *data, char *buffer, size_t size)
{
    size_t used = 0;
    /* SDL_snprintf returns how many chars it WANTED to write. If that
     * doesn't fit in what's left, the buffer is too small. */
#define APPEND(...)                                                          \
    do {                                                                     \
        int n = SDL_snprintf(buffer + used, size - used, __VA_ARGS__);       \
        if (n < 0 || (size_t)n >= size - used) return 0;                     \
        used += (size_t)n;                                                   \
    } while (0)

    APPEND("# Neon Bulwark save file. Safe to edit; bad values are clamped.\n");
    for (int i = 0; i < KEY_COUNT; i++) {
        const KeyDef *k = &KEYS[i];
        const char *field = (const char *)&data->settings + k->offset;
        int value = (k->type == KEY_INT) ? *(const int *)field : (*(const bool *)field ? 1 : 0);
        APPEND("%s = %d\n", k->name, value);
    }
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            char name[48];
            hiscore_key(m, d, name, sizeof name);
            APPEND("%s = %d\n", name, data->hi_scores[m][d]);
        }
    }
    for (int a = 0; a < ACTION_COUNT; a++) {
        if (bind_name((Action)a) == NULL) continue;
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            char name[48];
            bind_key_name((Action)a, b, name, sizeof name);
            APPEND("%s = %d\n", name, data->settings.keys[a][b]);
        }
        for (int b = 0; b < INPUT_KEYS_PER_ACTION; b++) {
            char name[48];
            bind_pad_name((Action)a, b, name, sizeof name);
            APPEND("%s = %d\n", name, data->settings.pads[a][b]);
        }
    }
#undef APPEND
    return used;
}

bool save_default_path(char *out, size_t size)
{
    return kv_pref_path("save.cfg", out, size);
}

bool save_read_file(SaveData *data, const char *path)
{
    save_defaults(data);
    if (!kv_parse_file(path, on_entry, data)) {
        SDL_Log("No save file yet (%s): using defaults", path);
        return false;
    }
    return true;
}

bool save_write_file(const SaveData *data, const char *path)
{
    char text[4096];   /* the whole file fits easily (~1.3 KB with the M10 bindings) */
    size_t len = save_format(data, text, sizeof text);
    if (len == 0) {
        SDL_Log("Save: text buffer too small");
        return false;
    }
    return kv_write_file(path, text, len);
}
