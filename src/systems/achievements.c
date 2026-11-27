/* =============================================================================
 * systems/achievements.c: definitions, progress and unlocking (see the .h)
 * ============================================================================= */

#include "systems/achievements.h"

#include <SDL3/SDL.h>
#include "game/difficulty.h"
#include "game/mode.h"        /* MODE_COUNT, game_mode_name: the 'mode =' filter (M13) */
#include "systems/kvfile.h"

void achievements_init(Achievements *a)
{
    SDL_memset(a, 0, sizeof *a);
}

int achievements_find(const Achievements *a, const char *id)
{
    for (int i = 0; i < a->count; i++) {
        if (SDL_strcmp(a->defs[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

/* ---------------------------------------------------------------------------
 * Definitions
 * --------------------------------------------------------------------------- */

/* "hard" -> DIFFICULTY_HARD (any case), or a plain number. -1 if unknown. */
static int parse_difficulty(const char *text)
{
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        if (SDL_strcasecmp(text, difficulty_profile((Difficulty)d)->name) == 0) {
            return d;
        }
    }
    long n;
    if (kv_parse_int(text, &n) && n >= 0 && n < DIFFICULTY_COUNT) {
        return (int)n;
    }
    return -1;
}

/* Parses a number into '*out', clamped to min..max. Logs and keeps the old
 * value if 'text' isn't a number. */
static void set_int(const char *id, const char *key, const char *text, int *out, int min, int max)
{
    long n;
    if (kv_parse_int(text, &n)) {
        *out = (int)SDL_clamp(n, (long)min, (long)max);
    } else {
        SDL_Log("Achievement '%s': %s = '%s' is not a number", id, key, text);
    }
}

/* kv_parse calls this for every line of the definitions file. 'section' is
 * the achievement id. The definition is created the first time its id is
 * seen, so the keys of one achievement can come in any order. */
/* The definition for section 'section': the one already started, or a
 * fresh one with the defaults. NULL (logged) when the table is full. */
static AchievementDef *def_for_section(Achievements *a, const char *section)
{
    /* An id that doesn't fit would be cut short, never match its own
     * section again, and use up a slot for every line (M14 review). */
    if (SDL_strlen(section) >= sizeof a->defs[0].id) {
        SDL_Log("Achievements: id '%s' is longer than %d characters, ignored", section, (int)sizeof a->defs[0].id - 1);
        return NULL;
    }
    int i = achievements_find(a, section);
    if (i < 0) {
        if (a->count >= ACH_MAX) {
            SDL_Log("Achievements: more than %d defined, '%s' ignored", ACH_MAX, section);
            return NULL;
        }
        i = a->count++;
        AchievementDef *fresh = &a->defs[i];
        SDL_memset(fresh, 0, sizeof *fresh);
        /* SDL_strlcpy copies at most size-1 chars and ALWAYS adds the '\0',
         * unlike the standard strncpy, which can leave it out. */
        SDL_strlcpy(fresh->id, section, sizeof fresh->id);
        fresh->event     = EVT_COUNT;   /* "not set yet": caught by validation */
        fresh->count     = 1;
        fresh->scope     = ACH_SCOPE_LIFETIME;
        fresh->max_lives = -1;
        fresh->mode      = -1;   /* any mode */
        fresh->icon      = -1;   /* M12: picked by default_icon unless the file names one */
    }
    return &a->defs[i];   /* a pointer INTO the array: changes go to the array */
}

/* "icon = boss" -> its ACH_ICON_* number, or -1 (logged) if unknown. */
static int parse_icon(const AchievementDef *d, const char *value)
{
    static const char *const ICON_KEYS[ACH_ICON_COUNT] = {
        "kill", "wave", "skill", "score", "hard", "boss", "power", "bonus", "cosmos", "ship",
    };
    for (int k = 0; k < ACH_ICON_COUNT; k++) {
        if (SDL_strcmp(value, ICON_KEYS[k]) == 0) return k;
    }
    SDL_Log("Achievement '%s': unknown icon '%s'", d->id, value);
    return -1;
}

static void on_def_entry(void *ctx, const char *section, const char *key, const char *value)
{
    Achievements *a = ctx;
    if (section[0] == '\0') {
        SDL_Log("Achievements: '%s' is outside any [id] section, ignored", key);
        return;
    }
    AchievementDef *d = def_for_section(a, section);
    if (d == NULL) return;

    if (SDL_strcmp(key, "name") == 0) {
        SDL_strlcpy(d->name, value, sizeof d->name);
    } else if (SDL_strcmp(key, "desc") == 0) {
        SDL_strlcpy(d->desc, value, sizeof d->desc);
    } else if (SDL_strcmp(key, "event") == 0) {
        d->event = event_type_from_name(value);
        if (d->event == EVT_COUNT) {
            SDL_Log("Achievement '%s': unknown event '%s'", d->id, value);
        }
    } else if (SDL_strcmp(key, "count") == 0) {
        set_int(d->id, key, value, &d->count, 1, 1000000);
    } else if (SDL_strcmp(key, "scope") == 0) {
        if (SDL_strcmp(value, "game") == 0) {
            d->scope = ACH_SCOPE_GAME;
        } else if (SDL_strcmp(value, "lifetime") == 0) {
            d->scope = ACH_SCOPE_LIFETIME;
        } else {
            SDL_Log("Achievement '%s': unknown scope '%s'", d->id, value);
        }
    } else if (SDL_strcmp(key, "min_wave") == 0) {
        set_int(d->id, key, value, &d->min_wave, 0, 1000000);
    } else if (SDL_strcmp(key, "min_score") == 0) {
        set_int(d->id, key, value, &d->min_score, 0, 999999999);
    } else if (SDL_strcmp(key, "max_lives") == 0) {
        set_int(d->id, key, value, &d->max_lives, -1, 1000);
    } else if (SDL_strcmp(key, "min_difficulty") == 0) {
        int diff = parse_difficulty(value);
        if (diff >= 0) {
            d->min_difficulty = diff;
        } else {
            SDL_Log("Achievement '%s': unknown difficulty '%s'", d->id, value);
        }
    } else if (SDL_strcmp(key, "mode") == 0) {
        /* M13: "classic", "endless" or "daily" (the names the menus show). */
        d->mode = -1;
        for (int m = 0; m < MODE_COUNT; m++) {
            if (SDL_strcasecmp(value, game_mode_name((GameMode)m)) == 0) d->mode = m;
        }
        if (d->mode < 0) SDL_Log("Achievement '%s': unknown mode '%s'", d->id, value);
    } else if (SDL_strcmp(key, "value") == 0) {
        set_int(d->id, key, value, &d->value, -1000000, 1000000);
        d->need_value = true;
    } else if (SDL_strcmp(key, "min_value") == 0) {
        set_int(d->id, key, value, &d->min_value, -1000000, 1000000);
        d->need_min_value = true;
    } else if (SDL_strcmp(key, "flawless") == 0) {
        d->need_flawless = (SDL_strcmp(value, "1") == 0);
    } else if (SDL_strcmp(key, "perfect") == 0) {
        d->need_perfect = (SDL_strcmp(value, "1") == 0);
    } else if (SDL_strcmp(key, "icon") == 0) {
        d->icon = parse_icon(d, value);
    } else {
        SDL_Log("Achievement '%s': unknown key '%s'", d->id, key);
    }
}

/* M12: the icon an achievement gets when the file doesn't name one: from
 * what it counts, with the "how" filters (no life lost, no shot missed, a
 * hard difficulty) winning over the plain event. */
static int default_icon(const AchievementDef *d)
{
    if (d->need_flawless || d->need_perfect || d->max_lives >= 0) return ACH_ICON_SKILL;
    if (d->min_difficulty > 1) return ACH_ICON_HARD;
    switch (d->event) {
    case EVT_ENEMY_KILLED: case EVT_SHOT_CLASH: case EVT_BOMB_SHOT:            return ACH_ICON_KILL;
    case EVT_WAVE_CLEARED: case EVT_GAME_OVER: case EVT_GAME_STARTED:          return ACH_ICON_WAVE;
    case EVT_SCORE_CHANGED:                                                    return ACH_ICON_SCORE;
    case EVT_BOSS_DEFEATED:                                                    return ACH_ICON_BOSS;
    case EVT_POWERUP_COLLECTED: case EVT_SPECIAL_USED: case EVT_SHIELD_BROKEN:
    case EVT_UPGRADE_CHOSEN:                                                   return ACH_ICON_POWER;
    case EVT_METEOR_DESTROYED: case EVT_WAVE_EVENT_ENDED:
    case EVT_WAVE_EVENT_STARTED:                                               return ACH_ICON_COSMOS;
    default:                                                                   return ACH_ICON_BONUS;
    }
}

int achievements_parse_defs(Achievements *a, const char *text)
{
    achievements_init(a);
    kv_parse(text, on_def_entry, a);

    /* Drop broken definitions by sliding the good ones down over them
     * ("compacting" the array). 'keep' counts the good ones so far. */
    int keep = 0;
    for (int i = 0; i < a->count; i++) {
        const AchievementDef *d = &a->defs[i];
        if (d->event == EVT_COUNT || d->name[0] == '\0') {
            SDL_Log("Achievement '%s' skipped: it needs a name and a known event", d->id);
            continue;
        }
        if (keep != i) {
            a->defs[keep] = a->defs[i];   /* struct assignment copies every field */
        }
        if (a->defs[keep].icon < 0) a->defs[keep].icon = default_icon(&a->defs[keep]);
        keep++;
    }
    a->count = keep;
    return keep;
}

bool achievements_load_defs(Achievements *a, const char *path)
{
    achievements_init(a);
    char *text = SDL_LoadFile(path, NULL);   /* OWNED: freed below */
    if (text == NULL) {
        SDL_Log("No achievements file (%s): %s", path, SDL_GetError());
        return false;
    }
    int n = achievements_parse_defs(a, text);
    SDL_free(text);   /* safe: the definitions hold copies, not pointers into it */
    SDL_Log("Achievements: %d loaded", n);
    return true;
}

/* ---------------------------------------------------------------------------
 * Progress file
 * --------------------------------------------------------------------------- */

static void on_progress_entry(void *ctx, const char *section, const char *key, const char *value)
{
    Achievements *a = ctx;
    int i = achievements_find(a, key);
    long n;
    if (i < 0 || !kv_parse_int(value, &n)) {
        return;   /* an achievement that no longer exists, or junk */
    }
    if (SDL_strcmp(section, "unlocked") == 0) {
        a->unlocked[i] = (n != 0);
    } else if (SDL_strcmp(section, "progress") == 0 && a->defs[i].scope == ACH_SCOPE_LIFETIME) {
        a->progress[i] = (int)SDL_clamp(n, 0L, (long)a->defs[i].count);
    }
}

void achievements_parse_progress(Achievements *a, const char *text)
{
    kv_parse(text, on_progress_entry, a);
}

size_t achievements_format_progress(const Achievements *a, char *buffer, size_t size)
{
    size_t used = 0;

    if (!kv_appendf(buffer, size, &used, "# Neon Bulwark achievement progress.\n[unlocked]\n")) return 0;
    for (int i = 0; i < a->count; i++) {
        if (a->unlocked[i]) {
            if (!kv_appendf(buffer, size, &used, "%s = 1\n", a->defs[i].id)) return 0;
        }
    }
    if (!kv_appendf(buffer, size, &used, "[progress]\n")) return 0;
    for (int i = 0; i < a->count; i++) {
        if (a->defs[i].scope == ACH_SCOPE_LIFETIME && a->progress[i] > 0) {
            if (!kv_appendf(buffer, size, &used, "%s = %d\n", a->defs[i].id, a->progress[i])) return 0;
        }
    }
    return used;
}

bool achievements_read_progress(Achievements *a, const char *path)
{
    return kv_parse_file(path, on_progress_entry, a);
}

bool achievements_write_progress(Achievements *a, const char *path)
{
    char text[8192];   /* ~60 bytes per achievement: plenty for ACH_MAX (64 x 60 = 3840; doubled for long ids) */
    size_t len = achievements_format_progress(a, text, sizeof text);
    if (len == 0) {
        SDL_Log("Achievements: text buffer too small");
        return false;
    }
    if (!kv_write_file(path, text, len)) {
        return false;
    }
    a->dirty = false;
    return true;
}

/* ---------------------------------------------------------------------------
 * Counting events
 * --------------------------------------------------------------------------- */

/* Does event 'e' count towards 'd'? Every filter must pass. */
static bool matches(const AchievementDef *d, const GameEvent *e)
{
    return e->type == d->event
        && e->wave >= d->min_wave
        && e->score >= d->min_score
        && e->difficulty >= d->min_difficulty
        && (d->mode < 0 || e->mode == d->mode)
        && (d->max_lives < 0 || e->lives <= d->max_lives)
        && (!d->need_flawless || e->flawless)
        && (!d->need_perfect || e->perfect)
        && (!d->need_value || e->value == d->value)
        && (!d->need_min_value || e->value >= d->min_value);
}

void achievements_on_event(Achievements *a, const GameEvent *e)
{
    for (int i = 0; i < a->count; i++) {
        const AchievementDef *d = &a->defs[i];
        if (a->unlocked[i]) {
            continue;   /* done for good */
        }
        /* A new game wipes per-game progress (before counting, so an
         * achievement may itself count game starts). */
        if (e->type == EVT_GAME_STARTED && d->scope == ACH_SCOPE_GAME) {
            a->progress[i] = 0;
        }
        if (!matches(d, e)) {
            continue;
        }
        a->progress[i]++;
        if (d->scope == ACH_SCOPE_LIFETIME) {
            a->dirty = true;
        }
        if (a->progress[i] >= d->count) {
            a->progress[i] = d->count;
            a->unlocked[i] = true;
            a->dirty       = true;
            if (a->pending_count < ACH_MAX) {   /* can't overflow: each unlocks once */
                a->pending[a->pending_count++] = i;
            }
        }
    }
}

void achievements_listener(void *ctx, const GameEvent *e)
{
    if (e->cheated) {
        return;   /* dev cheats were used this game: nothing counts */
    }
    achievements_on_event(ctx, e);   /* 'void *' converts to any object pointer */
}

int achievements_pop_unlocked(Achievements *a)
{
    if (a->pending_count == 0) {
        return -1;
    }
    int first = a->pending[0];
    /* Shift the rest down one place. SDL_memmove (not memcpy) because the
     * source and destination overlap. The queue is tiny, so this is cheap. */
    a->pending_count--;
    SDL_memmove(&a->pending[0], &a->pending[1], (size_t)a->pending_count * sizeof a->pending[0]);
    return first;
}

int achievements_unlocked_count(const Achievements *a)
{
    int n = 0;
    for (int i = 0; i < a->count; i++) {
        if (a->unlocked[i]) n++;
    }
    return n;
}
