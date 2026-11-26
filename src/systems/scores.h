/* =============================================================================
 * systems/scores.h: the top-10 high-score tables (M13)
 *
 * One table of SCORES_TOP entries for every mode and difficulty:
 * tables[mode][difficulty]. An entry is the score, the player's initials,
 * the wave reached and the ship flown. Tables are kept sorted, best first.
 *
 * The DAILY tables only hold today's runs ("best of the day"): every Daily
 * run uses the same seed for the whole day, so yesterday's scores were made
 * on a different run. Scores remembers which date its Daily tables belong
 * to (daily_date, as yyyymmdd); scores_set_today clears them when the date
 * has moved on.
 *
 * Stored in scores.cfg next to save.cfg, one line per entry:
 *
 *     daily_date = 20261126
 *     initials = ABC                       (the last initials typed)
 *     classic_normal_1 = 48210 14 ABC 0    (rank 1: score, wave, initials, ship)
 *
 * Like the other files, it is tolerant: bad lines are skipped, numbers are
 * clamped, and a table is re-sorted after loading, so a hand-edited file
 * can't break anything. Pure data: no SDL, so the tests can use it freely.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "game/mode.h"
#include "game/difficulty.h"

enum {
    SCORES_TOP      = 10,   /* entries per table */
    SCORES_INITIALS = 3,    /* letters in a name */
};

typedef struct ScoreEntry {
    int  score;
    int  wave;                           /* the wave the run ended on */
    int  ship;                           /* a ShipType */
    char initials[SCORES_INITIALS + 1];  /* 3 letters and the '\0' that ends the string */
} ScoreEntry;

typedef struct ScoreTable {
    ScoreEntry entries[SCORES_TOP];      /* entries[0] is the best */
    int        count;                    /* how many are filled (0..SCORES_TOP) */
} ScoreTable;

typedef struct Scores {
    ScoreTable tables[MODE_COUNT][DIFFICULTY_COUNT];
    int  daily_date;                     /* yyyymmdd the Daily tables belong to (0 = none yet) */
    char last_initials[SCORES_INITIALS + 1];   /* offered first next time ("AAA" at first) */
    bool dirty;                          /* changed since the last write */
} Scores;

/* Empty tables, "AAA" as the initials. */
void scores_clear(Scores *s);

/* A date as one number, yyyymmdd: 2026-11-26 -> 20261126. */
int scores_date(int year, int month, int day);

/* Makes the Daily tables today's: if 'date' (yyyymmdd) isn't the date they
 * belong to, they are emptied. Returns true if they were. */
bool scores_set_today(Scores *s, int date);

/* The table for a mode and difficulty (out-of-range values are clamped). */
const ScoreTable *scores_table(const Scores *s, GameMode mode, Difficulty difficulty);

/* The best score in that table, 0 if it's empty. */
int scores_best(const Scores *s, GameMode mode, Difficulty difficulty);

/* The place (0 = first) 'score' would take in that table, or -1 if it
 * doesn't make the table (0 points never does). An equal score goes BELOW
 * the ones already there: the first to reach it keeps the higher place. */
int scores_rank(const Scores *s, GameMode mode, Difficulty difficulty, int score);

/* Puts 'entry' into its place (moving the ones below down, dropping the
 * last if the table is full). Returns the place, or -1 if it didn't make
 * the table. Initials are cleaned up (scores_clean_initials). */
int scores_insert(Scores *s, GameMode mode, Difficulty difficulty, const ScoreEntry *entry);

/* Makes 'text' a valid name in place: upper case, A-Z, 0-9 or '.', exactly
 * SCORES_INITIALS letters (missing or bad ones become '.'). 'text' must have
 * room for SCORES_INITIALS + 1 chars. */
void scores_clean_initials(char *text);

/* The letters a name can use, in the order the name entry cycles them. */
extern const char SCORES_ALPHABET[];

/* Text in memory <-> Scores (the tests use these directly). */
void   scores_parse(Scores *s, const char *text);
size_t scores_format(const Scores *s, char *buffer, size_t size);

/* Files. Reading a missing file is not an error (first run): returns false
 * and leaves 's' empty. Writing clears 'dirty' on success. */
bool scores_read_file(Scores *s, const char *path);
bool scores_write_file(Scores *s, const char *path);
