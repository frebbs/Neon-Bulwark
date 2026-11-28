/* =============================================================================
 * game/wave.c: WaveDef helpers and the Classic wave file reader
 * ============================================================================= */

#include "game/wave.h"

#include <string.h>
#include <SDL3/SDL.h>
#include "core/paths.h"       /* asset_path: files next to the executable */
#include "systems/kvfile.h"
#include "core/tuning.h"   /* tune.*: the tuned numbers */

const WaveSet *wave_classic_default(void)
{
    /* 'static': one set for the whole program, zeroed (empty) at start and
     * kept between calls. Loaded on the first call only; if the file is
     * missing or broken the set stays empty (wave_set_load logs why) and
     * Classic plays generated waves. Called from world_start, never from
     * world_update: the rules read no file while a game runs. */
    static WaveSet set;
    static bool    tried;
    if (!tried) {
        tried = true;
        char path[1024];
        if (asset_path(path, sizeof path, "data/waves/classic.txt")) wave_set_load(&set, path);
    }
    return &set;
}

/* One table for the modifiers, in bit order (index n = flag 1 << n). */
static const struct { const char *name, *key; } MODS[WAVE_MOD_COUNT] = {
    { "FAST MARCH", "fast" },
    { "BARRAGE",    "barrage" },
    { "NO COVER",   "nocover" },
    { "DIVE STORM", "divestorm" },
    { "LOW ORBIT",  "low" },
    { "SHIFTING COVER", "shifting" },   /* walls stage 2 */
};

const char *wave_mod_name(int index) { return (index >= 0 && index < WAVE_MOD_COUNT) ? MODS[index].name : "?"; }
const char *wave_mod_key(int index)  { return (index >= 0 && index < WAVE_MOD_COUNT) ? MODS[index].key : "?"; }

/* Indexed by EntryStyle, in enum order. */
static const char *const ENTRY_KEYS[ENTRY_STYLE_COUNT] = { "none", "sides", "top", "loop", "cross" };

const char *wave_entry_key(EntryStyle style)
{
    return (style >= 0 && style < ENTRY_STYLE_COUNT) ? ENTRY_KEYS[style] : "?";
}

EntryStyle wave_entry_from_key(const char *key)
{
    for (int s = 0; s < ENTRY_STYLE_COUNT; s++) {
        if (SDL_strcasecmp(key, ENTRY_KEYS[s]) == 0) return (EntryStyle)s;
    }
    return ENTRY_STYLE_COUNT;
}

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

void wave_center_rows(WaveDef *def)
{
    /* Each row's width: from its first to its last enemy. The widest row
     * sets the wave's width; every narrower row moves right by half the
     * difference, so it sits centred under the others instead of hanging
     * off to the left (short rows read as "enemies missing"). */
    int first[FORMATION_ROWS], last[FORMATION_ROWS], target = -1, widest = -1;
    for (int r = 0; r < FORMATION_ROWS; r++) {
        first[r] = FORMATION_COLS;
        last[r]  = -1;
        for (int c = 0; c < FORMATION_COLS; c++) {
            if (def->cells[r][c] == WAVE_EMPTY) continue;
            if (c < first[r]) first[r] = c;
            last[r] = c;
        }
        if (last[r] >= 0 && last[r] - first[r] > widest) {
            widest = last[r] - first[r];
            target = first[r] + last[r];   /* twice the widest row's middle */
        }
    }
    for (int r = 0; r < FORMATION_ROWS; r++) {
        if (last[r] < 0) continue;
        /* Move the row's middle, (first + last) / 2, to the widest row's
         * middle (M14: it was measured from column 0, so a widest row that
         * starts with dots left the short rows a cell off-centre). Both
         * halves are kept doubled so the division comes last. A row that is already centred, gaps
         * and all (".DDD......DDD."), stays put (M11 fix: those used to be
         * pushed right as if they started at column 0). */
        int shift = (target - (first[r] + last[r])) / 2;
        if (shift <= 0) continue;
        for (int c = FORMATION_COLS - 1; c >= 0; c--) {   /* right to left, so nothing is overwritten */
            def->cells[r][c] = (c - shift >= 0) ? def->cells[r][c - shift] : WAVE_EMPTY;
        }
    }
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
    case 'W': return ENEMY_ESCORT;       /* M11 stage 4: W for wingman */
    case 'T': return ENEMY_TELEPORTER;
    case 'K': return ENEMY_KAMIKAZE;
    case 'E': return ENEMY_ELITE;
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
/* A section line was seen ('section' differs from the last one): a
 * "[wave N]" section starts the next wave of the set. kv_parse doesn't
 * report section lines themselves, so on_entry notices the name changing. */
static void begin_section(ParseState *ps, const char *section)
{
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

/* One "row = RRRR..RRRR <" line: the next row of the current wave. */
static void parse_row(ParseState *ps, const char *section, const char *value)
{
    if (ps->rows_read >= FORMATION_ROWS) {
        SDL_Log("waves: [%s] has more than %d rows; extra rows ignored", section, FORMATION_ROWS);
        return;
    }
    bool bad = false;
    int  row = ps->rows_read;
    /* The letters run up to the first space; after it an optional
     * movement marker (M11): '<' or '>' = the row slides on its own,
     * starting left or right ('<<' / '>>' = fast), '~' = it weaves.
     * strcspn counts the characters before the first space or tab. */
    size_t len = strcspn(value, " \t");
    for (int c = 0; c < FORMATION_COLS && (size_t)c < len; c++) {
        ps->current->cells[row][c] = cell_from_letter(value[c], &bad);
    }
    if (len > FORMATION_COLS) SDL_Log("waves: [%s] row %d is longer than %d; the rest is ignored", section, row + 1, FORMATION_COLS);
    if (bad) SDL_Log("waves: [%s] row %d has an unknown letter (used '.')", section, row + 1);
    const char *mark = value + len;
    while (*mark == ' ' || *mark == '\t') mark++;   /* skip the spaces: a pointer walking along the string */
    if (*mark == '<' || *mark == '>') {
        bool fast = mark[1] == mark[0];
        ps->current->row_move[row]  = ROW_SLIDE;
        ps->current->row_speed[row] = (fast ? 1.5f : 1.0f) * (*mark == '<' ? -1.0f : 1.0f);
    } else if (*mark == '~') {
        ps->current->row_move[row] = ROW_WEAVE;
    } else if (*mark != '\0') {
        SDL_Log("waves: [%s] row %d: unknown marker '%s' (use < > << >> ~)", section, row + 1, mark);
    }
    ps->rows_read++;
}

static void on_entry(void *ctx, const char *section, const char *key, const char *value)
{
    ParseState *ps = ctx;   /* void * converts to any object pointer without a cast */
    if (strcmp(section, ps->section) != 0) begin_section(ps, section);

    if (strcmp(section, "loop") == 0 && strcmp(key, "from") == 0) {
        long from;
        /* Range-checked before the cast (M14: "4294967297" became 1). */
        if (kv_parse_int(value, &from) && from >= 1 && from <= WAVE_SET_MAX) ps->set->loop_from = (int)from;
        else SDL_Log("waves: [loop] from = %s is not a wave number", value);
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
    } else if (strcmp(key, "spread") == 0) {
        /* A decimal number: SDL_atof reads "1.25" (0 if it isn't one). */
        float s = (float)SDL_atof(value);
        if (!(s >= 1.0f)) s = 1.0f;   /* M14: also catches "nan" (every comparison with NaN is false), which clamp lets through */
        ps->current->spread = SDL_clamp(s, 1.0f, tune.wave_spread_max);
    } else if (strcmp(key, "event") == 0) {
        WaveEventType type = wave_event_from_key(value);
        if (type == WEVENT_COUNT) {
            SDL_Log("Waves: unknown event '%s' (meteors, emp, flare or none)", value);
        } else {
            ps->current->event = type;
        }
    } else if (strcmp(key, "entry") == 0) {
        EntryStyle style = wave_entry_from_key(value);
        if (style == ENTRY_STYLE_COUNT) {
            SDL_Log("Waves: unknown entry '%s' (sides, top, loop, cross or none)", value);
        } else {
            ps->current->entry = style;
        }
    } else if (strcmp(key, "walls") == 0) {
        WallTier tier = wall_tier_from_key(value);
        if (tier == WALL_TIER_COUNT) {
            SDL_Log("Waves: unknown walls '%s' (grid, reinforced, phase or aegis)", value);
        } else {
            ps->current->walls = tier;
        }
    } else if (strcmp(key, "layout") == 0) {   /* walls stage 2 */
        WallLayout layout = wall_layout_from_key(value);
        if (layout == WALL_LAYOUT_COUNT) {
            SDL_Log("Waves: unknown layout '%s' (standard, outposts, bulwark or citadel)", value);
        } else {
            ps->current->layout = layout;
        }
    } else if (strcmp(key, "modifiers") == 0) {
        /* A comma-separated list: "fast, barrage". strstr finds a key
         * anywhere in the text: simple, and fine for a handful of words
         * that don't contain each other. */
        for (int m = 0; m < WAVE_MOD_COUNT; m++) {
            if (strstr(value, MODS[m].key) != NULL) ps->current->modifiers |= 1u << m;
        }
    } else if (strcmp(key, "row") == 0) {
        parse_row(ps, section, value);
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
    for (int i = 0; i < set->count; i++) {
        wave_center_rows(&set->waves[i]);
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
