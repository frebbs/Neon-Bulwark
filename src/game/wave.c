/* =============================================================================
 * game/wave.c: WaveDef helpers and the Classic wave file reader
 * ============================================================================= */

#include "game/wave.h"

#include <string.h>
#include <SDL3/SDL.h>
#include "systems/kvfile.h"

const char *game_mode_name(GameMode mode)
{
    static const char *const NAMES[MODE_COUNT] = { "CLASSIC", "ENDLESS", "DAILY" };
    return (mode >= 0 && mode < MODE_COUNT) ? NAMES[mode] : "?";
}

/* One table for the modifiers, in bit order (index n = flag 1 << n). */
static const struct { const char *name, *key; } MODS[WAVE_MOD_COUNT] = {
    { "FAST MARCH", "fast" },
    { "BARRAGE",    "barrage" },
    { "NO COVER",   "nocover" },
    { "DIVE STORM", "divestorm" },
    { "LOW ORBIT",  "low" },
};

const char *wave_mod_name(int index) { return (index >= 0 && index < WAVE_MOD_COUNT) ? MODS[index].name : "?"; }
const char *wave_mod_key(int index)  { return (index >= 0 && index < WAVE_MOD_COUNT) ? MODS[index].key : "?"; }

int wave_mod_count(unsigned mods)
{
    int n = 0;
    while (mods != 0) {
        n += (int)(mods & 1u);   /* the lowest bit */
        mods >>= 1;              /* shift the next bit down */
    }
    return n;
}

int wave_enemy_count(const WaveDef *def)
{
    if (def->kind != WAVE_FORMATION) return 0;
    int n = 0;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        for (int c = 0; c < FORMATION_COLS; c++) {
            if (def->cells[r][c] != WAVE_EMPTY) n++;
        }
    }
    return n;
}

/* One letter of a "row = ..." line. Anything unknown is an empty cell (and
 * '*bad' is set so the loader can warn). */
static EnemyType cell_from_letter(char ch, bool *bad)
{
    switch (ch) {
    case 'R': return ENEMY_RAY;
    case 'H': return ENEMY_HEX;
    case 'S': return ENEMY_SHARD;
    case 'D': return ENEMY_DIVER;
    case 'O': return ENEMY_SHIELDED;
    case 'X': return ENEMY_SPLITTER;
    case 'G': return ENEMY_GUNNER;
    case '.': return WAVE_EMPTY;
    default:
        *bad = true;
        return WAVE_EMPTY;
    }
}

/* What the kv_parse callback needs to remember between lines. kv_parse
 * hands us a 'void *ctx'; we know it really points to one of these. */
typedef struct ParseState {
    WaveSet *set;
    char     section[KV_MAX_KEY];   /* the section of the last line seen */
    WaveDef *current;               /* the wave being filled in, NULL if none */
    int      rows_read;             /* "row" lines seen in the current wave */
    bool     ok;                    /* false once a fatal problem was found */
} ParseState;

/* Called by kv_parse for every "key = value" line. 'section' is the text in
 * the last [brackets]: "wave 3", "loop"... */
static void on_entry(void *ctx, const char *section, const char *key, const char *value)
{
    ParseState *ps = ctx;   /* void * converts to any object pointer without a cast */

    /* A new section starts a new wave. kv_parse doesn't report section
     * lines themselves, so we notice the name changing instead. */
    if (strcmp(section, ps->section) != 0) {
        SDL_strlcpy(ps->section, section, sizeof ps->section);
        ps->current   = NULL;
        ps->rows_read = 0;
        long number;
        if (strncmp(section, "wave ", 5) == 0 && kv_parse_int(section + 5, &number)) {
            if (number != ps->set->count + 1 || ps->set->count >= WAVE_SET_MAX) {
                SDL_Log("waves: [%s] is out of order or too many (expected wave %d)", section, ps->set->count + 1);
                ps->ok = false;
                return;
            }
            ps->current = &ps->set->waves[ps->set->count++];
            ps->current->kind = WAVE_FORMATION;
            /* Start with every cell empty; "row" lines fill them in. */
            for (int r = 0; r < FORMATION_ROWS; r++) {
                for (int c = 0; c < FORMATION_COLS; c++) ps->current->cells[r][c] = WAVE_EMPTY;
            }
        }
    }

    if (strcmp(section, "loop") == 0 && strcmp(key, "from") == 0) {
        long from;
        if (kv_parse_int(value, &from)) ps->set->loop_from = (int)from;
        return;
    }
    if (ps->current == NULL) {
        return;   /* an unknown section, or a line before any [wave]: ignored */
    }
    if (strcmp(key, "boss") == 0) {
        ps->current->kind = WAVE_BOSS;
        BossType type = boss_type_from_key(value);
        if (type == BOSS_TYPE_COUNT) {
            SDL_Log("waves: [%s] unknown boss '%s' (using warden)", section, value);
            type = BOSS_WARDEN;
        }
        ps->current->boss_type = type;
    } else if (strcmp(key, "variant") == 0) {
        for (int v = 1; v < BOSS_VARIANT_COUNT; v++) {
            if (SDL_strcasecmp(value, boss_variant_info((BossVariant)v)->name) == 0) {
                ps->current->boss_variant = (BossVariant)v;
            }
        }
    } else if (strcmp(key, "modifiers") == 0) {
        /* A comma-separated list: "fast, barrage". strstr finds a key
         * anywhere in the text: simple, and fine for a handful of words
         * that don't contain each other. */
        for (int m = 0; m < WAVE_MOD_COUNT; m++) {
            if (strstr(value, MODS[m].key) != NULL) ps->current->modifiers |= 1u << m;
        }
    } else if (strcmp(key, "row") == 0) {
        if (ps->rows_read >= FORMATION_ROWS) {
            SDL_Log("waves: [%s] has more than %d rows; extra rows ignored", section, FORMATION_ROWS);
            return;
        }
        bool bad = false;
        /* A short row leaves the rest of its cells empty; extra letters are
         * ignored. value[c] is the c-th character of the string. */
        size_t len = strlen(value);
        for (int c = 0; c < FORMATION_COLS && (size_t)c < len; c++) {
            ps->current->cells[ps->rows_read][c] = cell_from_letter(value[c], &bad);
        }
        if (bad) SDL_Log("waves: [%s] row %d has an unknown letter (used '.')", section, ps->rows_read + 1);
        ps->rows_read++;
    }
}

bool wave_set_parse(WaveSet *set, const char *text)
{
    memset(set, 0, sizeof *set);
    ParseState ps = { .set = set, .ok = true };   /* the rest of ps starts at zero */
    kv_parse(text, on_entry, &ps);                /* &ps becomes the callback's 'ctx' */

    if (set->count == 0) {
        SDL_Log("waves: no waves found");
        ps.ok = false;
    }
    for (int i = 0; i < set->count && ps.ok; i++) {
        if (set->waves[i].kind == WAVE_FORMATION && wave_enemy_count(&set->waves[i]) == 0) {
            SDL_Log("waves: wave %d has no enemies", i + 1);
            ps.ok = false;
        }
    }
    if (set->loop_from == 0) set->loop_from = 1;   /* no [loop]: start again from wave 1 */
    if (ps.ok && (set->loop_from < 1 || set->loop_from > set->count)) {
        SDL_Log("waves: loop from %d is outside waves 1..%d", set->loop_from, set->count);
        ps.ok = false;
    }
    if (!ps.ok) {
        memset(set, 0, sizeof *set);   /* never leave a half-built set behind */
    }
    return ps.ok;
}

bool wave_set_load(WaveSet *set, const char *path)
{
    /* SDL_LoadFile reads the whole file into memory it allocates, and adds
     * a 0 byte at the end, so the buffer is a proper C string. We OWN that
     * memory and must SDL_free it. */
    size_t size = 0;
    char  *text = SDL_LoadFile(path, &size);
    if (text == NULL) {
        SDL_Log("waves: can't read %s: %s", path, SDL_GetError());
        memset(set, 0, sizeof *set);
        return false;
    }
    bool ok = wave_set_parse(set, text);
    SDL_free(text);   /* the set holds copies, not pointers into the text */
    if (!ok) SDL_Log("waves: %s is not usable", path);
    return ok;
}

const WaveDef *wave_set_get(const WaveSet *set, int wave)
{
    if (set->count == 0) return NULL;
    if (wave < 1) wave = 1;
    if (wave > set->count) {
        /* Waves loop_from..count repeat. Example: 12 waves, loop from 9:
         * period 4, so wave 13 -> 9, 14 -> 10, ... 17 -> 9 again. */
        int period = set->count - set->loop_from + 1;
        wave = set->loop_from + (wave - set->loop_from) % period;
    }
    return &set->waves[wave - 1];
}
