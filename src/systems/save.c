/* =============================================================================
 * systems/save.c: SaveData <-> "key = value" text, and the file itself
 * ============================================================================= */

#include "systems/save.h"

#include <stddef.h>   /* offsetof */
#include <string.h>   /* memchr */
#include <SDL3/SDL.h>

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
    { "sprites",       KEY_BOOL, offsetof(Settings, sprites),       0, 1 },
    { "background",    KEY_BOOL, offsetof(Settings, background),    0, 1 },
    { "bloom",         KEY_BOOL, offsetof(Settings, bloom),         0, 1 },
    { "crt",           KEY_BOOL, offsetof(Settings, crt),           0, 1 },
    { "fullscreen",    KEY_BOOL, offsetof(Settings, fullscreen),    0, 1 },
    { "shake",         KEY_INT,  offsetof(Settings, shake),         0, SAVE_SHAKE_STEPS },
    { "master_volume", KEY_INT,  offsetof(Settings, master_volume), 0, SAVE_VOLUME_STEPS },
    { "music_volume",  KEY_INT,  offsetof(Settings, music_volume),  0, SAVE_VOLUME_STEPS },
};
enum { KEY_COUNT = sizeof KEYS / sizeof KEYS[0] };

/* Hi-score keys, one per difficulty: "hiscore_easy", "hiscore_normal"... */
static const char *const HISCORE_KEYS[DIFFICULTY_COUNT] = {
    [DIFFICULTY_EASY]   = "hiscore_easy",
    [DIFFICULTY_NORMAL] = "hiscore_normal",
    [DIFFICULTY_HARD]   = "hiscore_hard",
    [DIFFICULTY_INSANE] = "hiscore_insane",
};

/* Hi-scores are capped so a hand-edited file can't overflow an int later. */
#define SAVE_MAX_SCORE 999999999

void save_defaults(SaveData *data)
{
    SDL_memset(data, 0, sizeof *data);
    data->settings = (Settings){
        .difficulty    = DIFFICULTY_NORMAL,
        .sprites       = true,
        .background    = true,
        .bloom         = true,
        .crt           = false,
        .fullscreen    = false,
        .shake         = SAVE_SHAKE_STEPS,   /* full shake */
        .master_volume = 8,
        .music_volume  = 5,
    };
}

/* Copies the text between 'start' and 'end' into 'out' without the spaces
 * and tabs around it. 'out' has room for 'size' chars including the '\0'. */
static void copy_trimmed(char *out, size_t size, const char *start, const char *end)
{
    while (start < end && (*start == ' ' || *start == '\t')) start++;
    while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
    size_t len = (size_t)(end - start);   /* pointer difference = number of chars */
    if (len >= size) len = size - 1;      /* too long: cut it (keys are short)   */
    SDL_memcpy(out, start, len);
    out[len] = '\0';
}

/* Parses an integer; returns false unless the whole text was a number. */
static bool parse_int(const char *text, long *out)
{
    char *end = NULL;
    long value = SDL_strtol(text, &end, 10);   /* 'end' is set to where parsing stopped */
    if (end == text || *end != '\0') {
        return false;                          /* empty, or junk after the number */
    }
    *out = value;
    return true;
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
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        if (SDL_strcmp(key, HISCORE_KEYS[d]) == 0) {
            data->hi_scores[d] = (int)SDL_clamp(value, 0L, (long)SAVE_MAX_SCORE);
            return;
        }
    }
    /* Unknown key: ignored (maybe a newer version wrote it). */
}

void save_parse(SaveData *data, const char *text)
{
    const char *line = text;
    while (*line != '\0') {
        /* Find the end of this line: the next '\n' or the end of the text. */
        const char *eol = SDL_strchr(line, '\n');
        if (eol == NULL) eol = line + SDL_strlen(line);

        const char *eq = memchr(line, '=', (size_t)(eol - line));
        if (eq != NULL && line[0] != '#') {
            char key[64], value_text[64];
            copy_trimmed(key, sizeof key, line, eq);
            copy_trimmed(value_text, sizeof value_text, eq + 1, eol);
            long value;
            if (parse_int(value_text, &value)) {
                apply_key(data, key, value);
            }
        }
        line = (*eol == '\n') ? eol + 1 : eol;   /* next line, or stop at the end */
    }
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

    APPEND("# Neon Invaders save file. Safe to edit; bad values are clamped.\n");
    for (int i = 0; i < KEY_COUNT; i++) {
        const KeyDef *k = &KEYS[i];
        const char *field = (const char *)&data->settings + k->offset;
        int value = (k->type == KEY_INT) ? *(const int *)field : (*(const bool *)field ? 1 : 0);
        APPEND("%s = %d\n", k->name, value);
    }
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        APPEND("%s = %d\n", HISCORE_KEYS[d], data->hi_scores[d]);
    }
#undef APPEND
    return used;
}

bool save_default_path(char *out, size_t size)
{
    /* SDL creates the folder if needed and returns a string WE OWN. */
    char *dir = SDL_GetPrefPath("neoninvaders", "neon-invaders");
    if (dir == NULL) {
        SDL_Log("No save folder: %s", SDL_GetError());
        return false;
    }
    int n = SDL_snprintf(out, size, "%ssave.cfg", dir);
    SDL_free(dir);
    return n > 0 && (size_t)n < size;
}

bool save_read_file(SaveData *data, const char *path)
{
    save_defaults(data);
    /* SDL_LoadFile adds a '\0' after the data, so it's a valid C string. */
    char *text = SDL_LoadFile(path, NULL);
    if (text == NULL) {
        SDL_Log("No save file yet (%s): using defaults", path);
        return false;
    }
    save_parse(data, text);
    SDL_free(text);
    return true;
}

bool save_write_file(const SaveData *data, const char *path)
{
    char text[2048];   /* the whole file fits easily */
    size_t len = save_format(data, text, sizeof text);
    if (len == 0) {
        SDL_Log("Save: text buffer too small");
        return false;
    }
    char tmp_path[1100];
    SDL_snprintf(tmp_path, sizeof tmp_path, "%s.tmp", path);
    if (!SDL_SaveFile(tmp_path, text, len)) {
        SDL_Log("Save failed (%s): %s", tmp_path, SDL_GetError());
        return false;
    }
    /* Renaming is "atomic": the old file is replaced in one step, so the
     * save is either the old version or the new one, never a mix. */
    if (!SDL_RenamePath(tmp_path, path)) {
        SDL_Log("Save failed (rename to %s): %s", path, SDL_GetError());
        return false;
    }
    return true;
}
