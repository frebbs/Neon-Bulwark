/* =============================================================================
 * systems/kvfile.c: the "key = value" format (see kvfile.h)
 * ============================================================================= */

#include "systems/kvfile.h"

#include <stdarg.h>   /* va_list */

#include <string.h>   /* memchr */
#include <SDL3/SDL.h>

/* Copies the text between 'start' and 'end' into 'out' without the spaces
 * and tabs around it. 'out' has room for 'size' chars including the '\0'. */
static void copy_trimmed(char *out, size_t size, const char *start, const char *end)
{
    while (start < end && (*start == ' ' || *start == '\t')) start++;
    while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
    size_t len = (size_t)(end - start);   /* pointer difference = number of chars */
    if (len >= size) len = size - 1;      /* too long: cut it */
    SDL_memcpy(out, start, len);
    out[len] = '\0';
}

void kv_parse(const char *text, KvCallback fn, void *ctx)
{
    /* Local buffers: the callback gets pointers to these, which is why the
     * strings are only valid during the call. */
    char section[KV_MAX_KEY] = "";
    char key[KV_MAX_KEY], value[KV_MAX_VALUE], line_text[KV_MAX_KEY];

    const char *line = text;
    while (*line != '\0') {
        /* Find the end of this line: the next '\n' or the end of the text. */
        const char *eol = SDL_strchr(line, '\n');
        if (eol == NULL) eol = line + SDL_strlen(line);

        copy_trimmed(line_text, sizeof line_text, line, eol);
        const char *eq = memchr(line, '=', (size_t)(eol - line));

        if (line_text[0] == '#') {
            /* comment: skip */
        } else if (line_text[0] == '[') {
            /* "[name]": everything between the brackets. */
            const char *close = memchr(line, ']', (size_t)(eol - line));
            const char *open  = memchr(line, '[', (size_t)(eol - line));
            if (open != NULL && close != NULL && close > open) {
                copy_trimmed(section, sizeof section, open + 1, close);
            }
        } else if (eq != NULL) {
            copy_trimmed(key, sizeof key, line, eq);
            copy_trimmed(value, sizeof value, eq + 1, eol);
            if (key[0] != '\0') {
                fn(ctx, section, key, value);
            }
        }
        line = (*eol == '\n') ? eol + 1 : eol;   /* next line, or stop at the end */
    }
}

bool kv_parse_int(const char *text, long *out)
{
    char *end = NULL;
    long value = SDL_strtol(text, &end, 10);   /* 'end' is set to where parsing stopped */
    if (end == text || *end != '\0') {
        return false;                          /* empty, or junk after the number */
    }
    *out = value;
    return true;
}

bool kv_parse_file(const char *path, KvCallback fn, void *ctx)
{
    /* SDL_LoadFile adds a '\0' after the data, so it's a valid C string.
     * The buffer is OURS: it must go back with SDL_free. */
    char *text = SDL_LoadFile(path, NULL);
    if (text == NULL) {
        return false;
    }
    kv_parse(text, fn, ctx);
    SDL_free(text);
    return true;
}

bool kv_write_file(const char *path, const char *text, size_t len)
{
    char tmp_path[1100];
    SDL_snprintf(tmp_path, sizeof tmp_path, "%s.tmp", path);
    if (!SDL_SaveFile(tmp_path, text, len)) {
        SDL_Log("Write failed (%s): %s", tmp_path, SDL_GetError());
        return false;
    }
    /* Renaming is "atomic": the old file is replaced in one step, so it's
     * either the old version or the new one, never a mix. */
    if (!SDL_RenamePath(tmp_path, path)) {
        SDL_Log("Write failed (rename to %s): %s", path, SDL_GetError());
        return false;
    }
    return true;
}

bool kv_pref_path(const char *file_name, char *out, size_t size)
{
    /* SDL creates the folder if needed and returns a string WE OWN. */
    char *dir = SDL_GetPrefPath("neonbulwark", "neon-bulwark");
    if (dir == NULL) {
        SDL_Log("No save folder: %s", SDL_GetError());
        return false;
    }
    int n = SDL_snprintf(out, size, "%s%s", dir, file_name);
    SDL_free(dir);
    return n > 0 && (size_t)n < size;
}

bool kv_appendf(char *buffer, size_t size, size_t *used, const char *fmt, ...)
{
    if (*used >= size) return false;
    /* '...' arrives as a va_list: va_start points it at the first extra
     * argument, SDL_vsnprintf reads them, va_end tidies up. SDL_vsnprintf
     * returns how many chars it WANTED to write: if that doesn't fit in
     * what's left, the buffer is too small. */
    va_list args;
    va_start(args, fmt);
    int n = SDL_vsnprintf(buffer + *used, size - *used, fmt, args);
    va_end(args);
    if (n < 0 || (size_t)n >= size - *used) return false;
    *used += (size_t)n;
    return true;
}
