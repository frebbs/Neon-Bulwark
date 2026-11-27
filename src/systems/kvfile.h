/* =============================================================================
 * systems/kvfile.h: reading and writing small "key = value" text files
 *
 * The save file, the achievement progress file and the achievement
 * definitions (data/achievements.txt) all use the same simple format:
 *
 *     # a comment
 *     [section]          <- optional: starts a named group of keys
 *     key = value
 *
 * kv_parse walks the text line by line and calls a CALLBACK for every
 * "key = value" line, with the spaces around key and value removed. What
 * the keys mean is up to the caller: this module only knows the format.
 * Bad lines (no '=', empty key) are skipped, so a damaged file never stops
 * the game.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <SDL3/SDL_stdinc.h>   /* SDL_PRINTF_FORMAT_STRING / SDL_PRINTF_VARARG_FUNC */

enum {
    KV_MAX_KEY   = 64,    /* longer keys/sections are cut to fit */
    KV_MAX_VALUE = 160,   /* longer values are cut to fit */
};

/* Called once per "key = value" line. 'section' is the name inside the
 * last [brackets] seen, or "" before any. The three strings are only valid
 * during the call (they live in kv_parse's local buffers): copy what you keep. */
typedef void (*KvCallback)(void *ctx, const char *section, const char *key, const char *value);

/* Parses 'text' (0-terminated), calling 'fn(ctx, ...)' for every entry. */
void kv_parse(const char *text, KvCallback fn, void *ctx);

/* Parses a whole number. Returns false unless ALL of 'text' was a number. */
bool kv_parse_int(const char *text, long *out);

/* Loads the file at 'path' and parses it. Returns false if it can't be read. */
bool kv_parse_file(const char *path, KvCallback fn, void *ctx);

/* Writes 'len' bytes of 'text' to 'path' SAFELY: to "<path>.tmp" first,
 * then renames it over the old file, so a crash mid-write can't leave a
 * half-written file. */
bool kv_write_file(const char *path, const char *text, size_t len);

/* Builds the full path of 'file_name' in the game's pref folder
 * (~/.local/share/neonbulwark/neon-bulwark/). False if SDL has none. */
bool kv_pref_path(const char *file_name, char *out, size_t size);

/* Review N-01: the first start after the rename to Neon Bulwark copies the
 * save files (settings, achievements, stats, scores) over from the old
 * Neon Invaders folder, but only if the new folder has none of them yet
 * (so it never overwrites anything). */
void kv_migrate_old_saves(void);

/* The copy itself, for any two folders (both ending in a separator): copies
 * every save file 'old_dir' has into 'new_dir', unless 'new_dir' already
 * has one. Returns how many were copied. (The test uses scratch folders.) */
int  kv_migrate_folder(const char *old_dir, const char *new_dir);

/* M14: builds a file in a buffer, one printf-style piece at a time. Writes
 * at buffer + *used and moves *used on; false if it doesn't fit (the
 * caller gives up: a cut-off file must never be written). Used by every
 * *_format function (save, scores, stats, achievements), which each had
 * their own copy of these lines. The VARARG_FUNC note lets the compiler
 * check the format string against the arguments, as it does for printf. */
bool kv_appendf(char *buffer, size_t size, size_t *used, SDL_PRINTF_FORMAT_STRING const char *fmt, ...)
    SDL_PRINTF_VARARG_FUNC(4);
