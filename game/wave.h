/* =============================================================================
 * game/wave.h: what a wave IS (WaveDef), and the hand-made Classic waves
 *
 * A WaveDef describes one wave completely: either a FORMATION (which enemy
 * sits in each cell of the 14 x 7 grid (M11; was 10 x 5), and how each row moves; a cell can be empty, so formations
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
 *     row = SSSSSSSSSS         <- up to 7 rows, top row first, up to 14 letters
 *     row = HHHH..HHHH         <- '.' = empty cell; rows are left-aligned, the
 *                                 formation centres the columns it uses
 *     row = RRRRRRRRRR <       <- M11: '<' / '>' this row slides on its own
 *                                 (starting left / right; '<<' '>>' fast),
 *                                 '~' it weaves up and down
 *     modifiers = fast, barrage  <- optional twists (see WAVE_MOD_*)
 *     spread = 1.2             <- M11, optional: wider spacing (1 .. 1.35)
 *     event = meteors          <- M11, optional: meteors, emp or flare during the wave
 *     entry = sides            <- M11, optional: how the enemies fly in:
 *                                 sides, top, loop, cross (none = already there)
 *     layout = bulwark         <- optional (walls stage 2): standard, outposts,
 *                                 bulwark or citadel
 *     walls = phase            <- optional: the wall tier (grid, reinforced,
 *                                 phase, aegis); without it, by wave number
 *   (a row shorter than the wave's widest is centred under it)
 *     [wave 4]
 *     boss = warden            <- a boss wave instead of a formation: warden,
 *                                 hive, prism, helix, stinger or bastion
 *     variant = brood          <- optional: fortified, brood, lancer, gunship
 *     [loop]
 *     from = 9                 <- after the last wave, carry on from wave 9
 *
 * Letters: R Ray, H Hex, S Shard, D Diver, O Shielded, X Splitter, G Gunner,
 * and (M11 stage 4) W Escort, T Teleporter, K Kamikaze, E Elite.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "game/formation.h"   /* EnemyType, FORMATION_ROWS / _COLS */
#include "core/game_mode.h"        /* GameMode: which modes use which waves */
#include "game/boss.h"        /* BossVariant */
#include "game/wave_event.h"  /* WaveEventType (M11) */
#include "game/barrier.h"     /* WallTier (walls/feature) */

typedef enum WaveKind {
    WAVE_FORMATION,
    WAVE_BOSS,
} WaveKind;

/* An empty grid cell. ENEMY_TYPE_COUNT is one past the last real type, so
 * it can never be mistaken for an enemy. */
#define WAVE_EMPTY ENEMY_TYPE_COUNT

/* Wave MODIFIERS: twists on a formation wave. They are BIT FLAGS: each one
 * is a different power of two (1 << n sets bit n), so several fit in one
 * unsigned number and combine with '|':
 *     mods = WAVE_MOD_FAST | WAVE_MOD_BARRAGE;      sets two bits
 *     if (mods & WAVE_MOD_FAST) ...                 tests one bit
 * Each modifier also adds WAVE_MOD_BONUS to the wave-clear bonus. */
enum {
    WAVE_MOD_FAST       = 1u << 0,   /* FAST MARCH: the formation moves (and dives) faster */
    WAVE_MOD_BARRAGE    = 1u << 1,   /* BARRAGE: enemies fire more often, more shots on screen */
    WAVE_MOD_NO_COVER   = 1u << 2,   /* NO COVER: no barriers this wave */
    WAVE_MOD_DIVE_STORM = 1u << 3,   /* DIVE STORM: Divers peel off twice as often, more at once */
    WAVE_MOD_LOW        = 1u << 4,   /* LOW ORBIT: the formation starts two rows lower */
    WAVE_MOD_SHIFT      = 1u << 5,   /* SHIFTING COVER (walls stage 2): the walls slide side to side */
    WAVE_MOD_COUNT      = 6,         /* how many there are (not a flag) */
};

/* Name of modifier number 'index' (0 .. WAVE_MOD_COUNT-1), e.g. "FAST MARCH",
 * and its short name in data files, e.g. "fast". */
const char *wave_mod_name(int index);
const char *wave_mod_key(int index);

/* The data-file word for an entry style ("sides"...), and the style for a
 * word (ENTRY_STYLE_COUNT if it isn't one). */
const char *wave_entry_key(EntryStyle style);
EntryStyle  wave_entry_from_key(const char *key);

/* How many bits are set in 'mods'. */
int wave_mod_count(unsigned mods);

typedef struct WaveDef {
    WaveKind  kind;
    /* WAVE_FORMATION: the grid, top row first. A 2D array: cells[row][col].
     * In memory it's one block of ROWS x COLS values, row after row. */
    EnemyType cells[FORMATION_ROWS][FORMATION_COLS];
    unsigned  modifiers;      /* WAVE_MOD_* flags (formation waves) */
    /* M11: how each row moves. row_speed (SLIDE rows): +-1 or +-1.5, the
     * sign is the starting direction (+ right). All zero = the classic march. */
    RowMove   row_move[FORMATION_ROWS];
    float     row_speed[FORMATION_ROWS];
    /* M11: spacing between enemies, x the standard (0 = 1). Later waves
     * spread out (up to WAVE_SPREAD_MAX) to use more of the screen. */
    float     spread;
    EntryStyle entry;         /* M11: how the enemies fly in (ENTRY_NONE = already in place) */
    WaveEventType event;      /* M11: a meteor shower, EMP or solar flare during the wave (WEVENT_NONE: none) */
    WallTier  walls;          /* the wall tier; WALL_AUTO (0) = by wave number (wall_tier_for_wave) */
    WallLayout layout;        /* walls stage 2: how the walls stand (0 = the tier's STANDARD set-up) */
    BossType    boss_type;    /* WAVE_BOSS: which boss */
    BossVariant boss_variant; /* WAVE_BOSS: and which twist on it */
} WaveDef;

/* Centres every row that is narrower than the wave's widest row (rows are
 * written left-aligned). Called for every wave loaded from a file. */
void wave_center_rows(WaveDef *def);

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

/* The game's own Classic waves, data/waves/classic.txt next to the
 * executable, read the first time this is called (an empty set if the file
 * can't be used). The pointer is to a static set: never free it. A game
 * started without a set of its own (GameSetup.classic NULL: every game the
 * engine starts) plays these. */
const WaveSet *wave_classic_default(void);

/* The same, from text already in memory (the tests use this). */
bool wave_set_parse(WaveSet *set, const char *text);

/* Wave number 'wave' (1, 2, 3...). Past the end of the list the waves from
 * loop_from onwards repeat forever, so any wave number works. Returns a
 * pointer INTO the set (borrowed: valid as long as the set is). */
const WaveDef *wave_set_get(const WaveSet *set, int wave);
