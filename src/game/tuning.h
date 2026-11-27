/* =============================================================================
 * game/tuning.h: the gameplay numbers, as one struct (M15)
 *
 * Every number listed in tuning_list.h becomes a field of Tuning, and the
 * game uses ONE Tuning: the global 'tune'. Rules read tune.player_speed
 * where they used to have 900.0f written in the code.
 *
 * Where the values come from: data/tuning.cfg, baked into the game at build
 * time (tools/bake_tuning.py -> <build>/generated/tuning_values.h). 'tune'
 * starts with them already in it (its initial value, built at compile
 * time), so nothing has to be called before using it, and the game, the
 * tests and a Release build all play the same numbers. A Debug build may
 * re-read data/tuning.cfg while running (tuning_load_file, F7) to try a
 * change before rebuilding.
 *
 * Why a global? It's read-only data for the rules, there's exactly one, and
 * passing it to every function would add a parameter everywhere. The
 * World's own state stays in the World; 'tune' is the constants it replaces.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* The struct: one field per line of tuning_list.h. '#define TF(...) float
 * name;' makes each TF line a float field; then the list is included, and
 * the macros are removed again so the next use can define them its own way. */
typedef struct Tuning {
#define TF(name, lo, hi, doc) float name;
#define TI(name, lo, hi, doc) int name;
#define TFA(name, count, lo, hi, doc, cols) float name[count];
#define TIA(name, count, lo, hi, doc, cols) int name[count];
#include "game/tuning_list.h"
#undef TF
#undef TI
#undef TFA
#undef TIA
#undef TSECTION
} Tuning;

/* The numbers in use. Defined in tuning.c; 'extern' here says "it exists,
 * somewhere": every file that includes this sees the same one. */
extern Tuning tune;

/* One row of the table that describes the numbers (for loading and the
 * tests). A TUNE_SECTION row is a heading. */
typedef enum TuneType { TUNE_SECTION, TUNE_FLOAT, TUNE_INT } TuneType;

typedef struct TuneInfo {
    /* Ordered largest-first (pointers, size_t and doubles are 8 bytes, the
     * enum and int 4): the compiler then needs no padding between fields. */
    const char *key;     /* "player_speed" (for a section: its title) */
    size_t      offset;  /* where the field is in a Tuning: offsetof(Tuning, player_speed) */
    double      lo, hi;
    const char *doc;
    const char *cols;    /* M16, per-type entries: what each column is ("easy normal hard insane") */
    TuneType    type;
    int         count;   /* 1 for a single number; M16: the row length of a per-type entry */
} TuneInfo;

enum { TUNING_MAX_COLS = 16 };   /* the longest per-type row (M16) */

int             tuning_count(void);          /* rows in the table, sections included */
const TuneInfo *tuning_info(int index);      /* NULL outside 0..count-1 */

/* Puts every value back to the one baked into the build. */
void tuning_reset(Tuning *t);

/* Reads "name = value" lines over the current values (unknown names and
 * bad numbers are logged and skipped; values are clamped to min..max).
 * Returns how many values were set. */
int  tuning_parse(Tuning *t, const char *text);

/* The same from a file; false if it can't be read (nothing changes). */
bool tuning_load_file(Tuning *t, const char *path);

/* True if every value is the one baked into the build. */
bool tuning_is_baked(const Tuning *t);
