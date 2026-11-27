/* =============================================================================
 * systems/achievements.h: achievements, driven by game events
 *
 * WHAT an achievement is comes from a data file (data/achievements.txt):
 *
 *     [exterminator]              <- id (used in the progress file)
 *     name  = EXTERMINATOR
 *     desc  = DESTROY 100 INVADERS
 *     event = enemy_killed        <- which event counts (core/events.h names)
 *     count = 100                 <- how many matching events unlock it
 *     scope = lifetime            <- 'lifetime' (default) or 'game' (resets each game)
 *
 * Optional FILTERS make an event count only in some situations; they are
 * checked against the snapshot every event carries:
 *
 *     min_wave = 5   min_score = 10000   min_difficulty = hard
 *     max_lives = 1  flawless = 1        perfect = 1
 *     value = 5      min_value = 8       (M10: the event's own value, e.g. the
 *                                         special used, or the combo reached)
 *
 * The system is an event-bus LISTENER (achievements_listener). Gameplay
 * never calls it and doesn't know it exists. When something unlocks, its
 * index goes into a small "pending" queue; the App pops them to show toasts.
 *
 * Progress (lifetime counts + unlocked flags) is saved in its own file in
 * the pref folder, achievements.cfg, in the same key = value format.
 *
 * MEMORY: everything is fixed-size arrays inside the struct. Strings from
 * the data file are COPIED into char arrays here, so nothing points into
 * the file buffer after loading (that buffer is freed straight away).
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "core/events.h"

enum {
    ACH_MAX      = 64,   /* at most this many achievements are loaded (M13: 48 in the data file) */
    ACH_ID_LEN   = 32,   /* sizes INCLUDE the terminating '\0' */
    ACH_NAME_LEN = 32,
    ACH_DESC_LEN = 64,
};

typedef enum AchScope {
    ACH_SCOPE_LIFETIME,   /* progress adds up over every game, and is saved */
    ACH_SCOPE_GAME,       /* progress restarts at every EVT_GAME_STARTED */
} AchScope;

/* M12: the icon shown beside an achievement (art ART_ICON_KILL + icon). The
 * data file can name one ("icon = boss"); otherwise it follows from the
 * event and filters (see achievements.c, default_icon). */
typedef enum AchIcon {
    ACH_ICON_KILL, ACH_ICON_WAVE, ACH_ICON_SKILL, ACH_ICON_SCORE, ACH_ICON_HARD,
    ACH_ICON_BOSS, ACH_ICON_POWER, ACH_ICON_BONUS, ACH_ICON_COSMOS, ACH_ICON_SHIP,
    ACH_ICON_COUNT
} AchIcon;

typedef struct AchievementDef {
    char      id[ACH_ID_LEN];
    char      name[ACH_NAME_LEN];
    char      desc[ACH_DESC_LEN];
    EventType event;           /* EVT_COUNT until the data file sets it */
    int       count;           /* matching events needed (>= 1) */
    AchScope  scope;
    /* Filters. The defaults (0, -1, false) let every event through. */
    int       min_wave;
    int       min_score;
    int       min_difficulty;  /* a Difficulty value */
    int       mode;            /* M13: only events from this GameMode count; -1 = any mode */
    int       max_lives;       /* -1 = any */
    bool      need_flawless;
    bool      need_perfect;
    /* M10: filters on the event's own VALUE (what it means depends on the
     * event, see core/events.h): 'value' must equal, or be at least. */
    bool      need_value;      int value;
    bool      need_min_value;  int min_value;
    int       icon;            /* M12: an AchIcon; -1 until set (then the default rule picks one) */
} AchievementDef;

typedef struct Achievements {
    AchievementDef defs[ACH_MAX];
    int            count;               /* defs in use */

    int            progress[ACH_MAX];   /* matching events so far (capped at the def's count) */
    bool           unlocked[ACH_MAX];

    /* Just-unlocked achievements, oldest first, waiting to be shown. */
    int            pending[ACH_MAX];
    int            pending_count;

    bool           dirty;   /* progress changed since the last write */
} Achievements;

/* Empty: no definitions, no progress. */
void achievements_init(Achievements *a);

/* Reads definitions from 'text' (replacing any loaded before). Broken
 * entries (no name, unknown event...) are skipped with a log line.
 * Returns how many valid definitions were loaded. */
int  achievements_parse_defs(Achievements *a, const char *text);

/* The same from a file. Returns false if the file can't be read. */
bool achievements_load_defs(Achievements *a, const char *path);

/* Progress <-> text ("[unlocked]" and "[progress]" sections). Parse AFTER
 * the definitions are loaded: entries are matched by id, unknown ids are
 * ignored. format returns the length, or 0 if 'size' was too small. */
void   achievements_parse_progress(Achievements *a, const char *text);
size_t achievements_format_progress(const Achievements *a, char *buffer, size_t size);

/* Progress file. read: false if missing (first run). write: clears 'dirty'. */
bool achievements_read_progress(Achievements *a, const char *path);
bool achievements_write_progress(Achievements *a, const char *path);

/* The event-bus listener. 'ctx' must be an Achievements *. */
void achievements_listener(void *ctx, const GameEvent *e);

/* The same, typed: counts 'e' towards every achievement it matches. */
void achievements_on_event(Achievements *a, const GameEvent *e);

/* The index of the oldest just-unlocked achievement (and removes it from
 * the queue), or -1 if there is none. */
int  achievements_pop_unlocked(Achievements *a);

int  achievements_unlocked_count(const Achievements *a);

/* The index of the achievement with this id, or -1. */
int  achievements_find(const Achievements *a, const char *id);
