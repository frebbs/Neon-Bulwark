/* =============================================================================
 * game/wave.h: what a wave IS (WaveDef), and the hand-made Classic waves
 *
 * A WaveDef describes one wave completely: either a FORMATION (which enemy
 * sits in each cell of the 10 x 5 grid; a cell can be empty, so formations
 * can have shapes) or a BOSS fight. The game rules (world.c) only ever see
 * a WaveDef. They don't know or care where it came from:
 *
 *     data/waves/classic.txt --wave_set_load--> WaveSet --wave_set_get--+
 *                                                                       +--> WaveDef --> World
 *     seed + wave number + difficulty --------wavegen_build-------------+
 *
 * The Classic waves are DATA, a text file anyone can edit, in the same
 * "key = value" format as the save file (systems/kvfile.h):
 *
 *     [wave 1]                 <- one section per wave, numbered 1, 2, 3...
 *     row = SSSSSSSSSS         <- 5 rows, top row first, one letter per cell
 *     row = HHHH..HHHH         <- '.' = empty cell
 *     [wave 4]
 *     boss = warden            <- a boss wave instead of a formation
 *     [loop]
 *     from = 9                 <- after the last wave, carry on from wave 9
 *
 * Letters: R Ray, H Hex, S Shard, D Diver, O Shielded, X Splitter, G Gunner.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/formation.h"   /* EnemyType, FORMATION_ROWS / _COLS */
#include "game/mode.h"        /* GameMode: which modes use which waves */

typedef enum WaveKind {
    WAVE_FORMATION,
    WAVE_BOSS,
} WaveKind;

/* An empty grid cell. ENEMY_TYPE_COUNT is one past the last real type, so
 * it can never be mistaken for an enemy. */
#define WAVE_EMPTY ENEMY_TYPE_COUNT

typedef struct WaveDef {
    WaveKind  kind;
    /* WAVE_FORMATION: the grid, top row first. A 2D array: cells[row][col].
     * In memory it's one block of ROWS x COLS values, row after row. */
    EnemyType cells[FORMATION_ROWS][FORMATION_COLS];
} WaveDef;

/* Counts the enemies in a formation wave (0 for a boss wave). */
int wave_enemy_count(const WaveDef *def);

/* ---------------------------------------------------------------------------
 * The Classic wave set
 * --------------------------------------------------------------------------- */

enum { WAVE_SET_MAX = 64 };   /* plenty: Classic has 12 */

/* A list of waves read from a file. Plain arrays, no pointers: a WaveSet
 * owns nothing and can be copied or zeroed freely. About 13 KB, so it
 * lives inside the App (or as a 'static' in the tests), not on the stack. */
typedef struct WaveSet {
    WaveDef waves[WAVE_SET_MAX];   /* waves[0] is wave 1 */
    int     count;
    int     loop_from;             /* 1-based wave the set repeats from after the last one */
} WaveSet;

/* Reads a wave file. Returns false (and logs why) if the file is missing or
 * not usable: no waves, a gap in the numbering, a formation wave with no
 * enemies, or a loop point outside the list. 'set' is then empty. */
bool wave_set_load(WaveSet *set, const char *path);

/* The same, from text already in memory (the tests use this). */
bool wave_set_parse(WaveSet *set, const char *text);

/* Wave number 'wave' (1, 2, 3...). Past the end of the list the waves from
 * loop_from onwards repeat forever, so any wave number works. Returns a
 * pointer INTO the set (borrowed: valid as long as the set is). */
const WaveDef *wave_set_get(const WaveSet *set, int wave);
