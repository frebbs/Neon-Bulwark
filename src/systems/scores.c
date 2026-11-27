/* =============================================================================
 * systems/scores.c: the top-10 high-score tables (see scores.h)
 * ============================================================================= */

#include "systems/scores.h"

#include <stdio.h>    /* snprintf, sscanf */
#include <string.h>
#include "systems/kvfile.h"

/* A-Z, then 0-9, then '.' as a blank. A string literal is an array of char
 * with a '\0' at the end, so sizeof SCORES_ALPHABET - 1 is the letter count. */
const char SCORES_ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.";

/* The words used in the file's keys: "classic_normal_3". */
static const char *const MODE_KEYS[MODE_COUNT] = { "classic", "endless", "daily" };
static const char *const DIFF_KEYS[DIFFICULTY_COUNT] = { "easy", "normal", "hard", "insane" };

/* A clamped copy of the indices, so a bad mode or difficulty can never
 * index outside the tables array. */
static int clamp_mode(GameMode m)       { return (m >= 0 && m < MODE_COUNT) ? (int)m : 0; }
static int clamp_diff(Difficulty d)     { return (d >= 0 && d < DIFFICULTY_COUNT) ? (int)d : 0; }

static ScoreTable *table_of(Scores *s, GameMode mode, Difficulty difficulty)
{
    return &s->tables[clamp_mode(mode)][clamp_diff(difficulty)];
}

void scores_clear(Scores *s)
{
    memset(s, 0, sizeof *s);
    memcpy(s->last_initials, "AAA", SCORES_INITIALS + 1);   /* + 1 copies the '\0' too */
}

int scores_date(int year, int month, int day)
{
    return year * 10000 + month * 100 + day;
}

bool scores_set_today(Scores *s, int date)
{
    if (s->daily_date == date) return false;
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
        memset(&s->tables[MODE_DAILY][d], 0, sizeof s->tables[MODE_DAILY][d]);
    }
    s->daily_date = date;
    s->dirty = true;
    return true;
}

const ScoreTable *scores_table(const Scores *s, GameMode mode, Difficulty difficulty)
{
    return &s->tables[clamp_mode(mode)][clamp_diff(difficulty)];
}

int scores_best(const Scores *s, GameMode mode, Difficulty difficulty)
{
    const ScoreTable *t = scores_table(s, mode, difficulty);
    return t->count > 0 ? t->entries[0].score : 0;
}

int scores_rank(const Scores *s, GameMode mode, Difficulty difficulty, int score)
{
    if (score <= 0) return -1;
    const ScoreTable *t = scores_table(s, mode, difficulty);
    for (int i = 0; i < t->count; i++) {
        if (score > t->entries[i].score) return i;   /* '>' not '>=': ties go below */
    }
    return t->count < SCORES_TOP ? t->count : -1;
}

void scores_clean_initials(char *text)
{
    bool ended = false;   /* past the string's end: the rest are blanks */
    for (int i = 0; i < SCORES_INITIALS; i++) {
        if (text[i] == '\0') ended = true;
        char c = ended ? '.' : text[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (strchr(SCORES_ALPHABET, c) == NULL || c == '\0') c = '.';
        text[i] = c;
    }
    text[SCORES_INITIALS] = '\0';
}

int scores_insert(Scores *s, GameMode mode, Difficulty difficulty, const ScoreEntry *entry)
{
    int rank = scores_rank(s, mode, difficulty, entry->score);
    if (rank < 0) return -1;
    ScoreTable *t = table_of(s, mode, difficulty);
    int last = (t->count < SCORES_TOP) ? t->count : SCORES_TOP - 1;   /* the slot that gets used or dropped */
    /* memmove (not memcpy): the source and destination overlap. It shifts
     * entries rank .. last-1 one place down, over the dropped last one. */
    memmove(&t->entries[rank + 1], &t->entries[rank], (size_t)(last - rank) * sizeof t->entries[0]);
    t->entries[rank] = *entry;   /* a struct assignment copies all of it, initials included */
    scores_clean_initials(t->entries[rank].initials);
    if (t->count < SCORES_TOP) t->count++;
    s->dirty = true;
    return rank;
}

/* ---------------------------------------------------------------------------
 * The file
 * --------------------------------------------------------------------------- */

/* Insertion sort, best first: tables have at most 10 entries, and a file
 * written by the game is already sorted, so this is nearly free. */
static void sort_table(ScoreTable *t)
{
    for (int i = 1; i < t->count; i++) {
        ScoreEntry e = t->entries[i];
        int j = i - 1;
        while (j >= 0 && t->entries[j].score < e.score) {
            t->entries[j + 1] = t->entries[j];
            j--;
        }
        t->entries[j + 1] = e;
    }
}

/* "classic_normal_3" -> mode, difficulty (rank is ignored: the table is
 * re-sorted after loading). Returns false if it isn't a table key. */
static bool parse_table_key(const char *key, int *mode, int *diff)
{
    for (int m = 0; m < MODE_COUNT; m++) {
        size_t ml = strlen(MODE_KEYS[m]);
        if (strncmp(key, MODE_KEYS[m], ml) != 0 || key[ml] != '_') continue;
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            size_t dl = strlen(DIFF_KEYS[d]);
            const char *rest = key + ml + 1;
            if (strncmp(rest, DIFF_KEYS[d], dl) == 0 && rest[dl] == '_') {
                *mode = m;
                *diff = d;
                return true;
            }
        }
    }
    return false;
}

static void on_entry(void *ctx, const char *section, const char *key, const char *value)
{
    (void)section;
    Scores *s = ctx;   /* void * converts to any object pointer in C */
    long n;
    if (strcmp(key, "daily_date") == 0) {
        if (kv_parse_int(value, &n) && n >= 0 && n <= 99991231) s->daily_date = (int)n;
        return;
    }
    if (strcmp(key, "initials") == 0) {
        snprintf(s->last_initials, sizeof s->last_initials, "%s", value);
        scores_clean_initials(s->last_initials);
        return;
    }
    int mode, diff;
    if (!parse_table_key(key, &mode, &diff)) return;   /* unknown key: ignored */
    ScoreTable *t = &s->tables[mode][diff];
    if (t->count >= SCORES_TOP) return;
    ScoreEntry e = { 0 };
    char initials[16] = "";
    /* "%15s" reads at most 15 chars, so it can't overflow initials[16]. */
    if (sscanf(value, "%d %d %15s %d", &e.score, &e.wave, initials, &e.ship) < 2 || e.score <= 0) return;
    if (e.wave < 0) e.wave = 0;
    if (e.wave > 9999) e.wave = 9999;
    if (e.ship < 0) e.ship = 0;   /* the App checks the upper end against SHIP_COUNT when drawing */
    memcpy(e.initials, initials, SCORES_INITIALS);
    e.initials[SCORES_INITIALS] = '\0';
    scores_clean_initials(e.initials);
    t->entries[t->count++] = e;
}

void scores_parse(Scores *s, const char *text)
{
    kv_parse(text, on_entry, s);
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) sort_table(&s->tables[m][d]);
    }
}

size_t scores_format(const Scores *s, char *buffer, size_t size)
{
    size_t used = 0;
    int n = snprintf(buffer, size, "# Neon Bulwark high scores: score wave initials ship\ndaily_date = %d\ninitials = %s\n",
                     s->daily_date, s->last_initials);
    if (n < 0 || (size_t)n >= size) return 0;
    used = (size_t)n;
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) {
            const ScoreTable *t = &s->tables[m][d];
            for (int i = 0; i < t->count; i++) {
                const ScoreEntry *e = &t->entries[i];
                n = snprintf(buffer + used, size - used, "%s_%s_%d = %d %d %s %d\n", MODE_KEYS[m], DIFF_KEYS[d],
                             i + 1, e->score, e->wave, e->initials, e->ship);
                if (n < 0 || (size_t)n >= size - used) return 0;   /* didn't fit */
                used += (size_t)n;
            }
        }
    }
    return used;
}

bool scores_read_file(Scores *s, const char *path)
{
    scores_clear(s);
    bool ok = kv_parse_file(path, on_entry, s);
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int d = 0; d < DIFFICULTY_COUNT; d++) sort_table(&s->tables[m][d]);
    }
    return ok;
}

bool scores_write_file(Scores *s, const char *path)
{
    char text[8192];   /* 120 entries of ~35 chars: about 4 KB at most */
    size_t len = scores_format(s, text, sizeof text);
    if (len == 0 || !kv_write_file(path, text, len)) return false;
    s->dirty = false;
    return true;
}
