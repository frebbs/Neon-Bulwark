/* =============================================================================
 * game/upgrade.h: permanent UPGRADES picked after each boss (M9 stage 4)
 *
 * When a boss is defeated the game pauses on a pick screen: three different
 * upgrades are offered, and the player takes one. Each upgrade has RANKS
 * (taking it again raises its rank, up to max_rank); an upgrade already at
 * its max rank is never offered. Upgrades last the whole run, through
 * deaths, until the game ends.
 *
 * This module is only the DATA (a table) and the offer. What each upgrade
 * DOES is read by the rules where it matters (world_powerups.c applies them
 * to the Player, the storage, drops...), always through upgrade_rank().
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/math.h"
#include "core/rng.h"
#include "render/renderer.h"

typedef enum UpgradeId {
    UPG_SPEED,          /* +10% ship speed per rank                        */
    UPG_COOLDOWN,       /* -10% time between shots per rank (every weapon)  */
    UPG_EXTRA_SHOT,     /* +1 basic-gun shot on screen per rank             */
    UPG_DURATION,       /* +25% weapon, drone and slow-mo time per rank     */
    UPG_MAGNET,         /* capsules and medals drift towards the ship       */
    UPG_WALLS,          /* +1 hit point per wall segment per rank           */
    UPG_STORAGE,        /* a 4th special slot                               */
    UPG_LUCKY,          /* +25% capsule drop chance per rank                */
    UPG_SHIELD_START,   /* a free shield at the start of every wave         */
    UPG_MEDALS,         /* +50% medal points per rank                       */
    UPGRADE_COUNT
} UpgradeId;

enum { UPGRADE_OFFER = 3 };   /* upgrades offered per pick */

typedef struct UpgradeInfo {
    const char *name;       /* "FASTER SHIP"                          */
    const char *line1;      /* two short description lines (the font  */
    const char *line2;      /*  has A-Z 0-9 and - + . : ! < > / %)    */
    const char *tag;        /* 3-4 letters for the HUD: "SPD"         */
    int         max_rank;
    Color       color;
} UpgradeInfo;

/* The ranks the player owns this run, one per UpgradeId (0 = not taken). */
typedef struct Upgrades {
    int rank[UPGRADE_COUNT];
} Upgrades;

/* The row for 'id' (out-of-range ids read row 0). Points into a static
 * read-only table: never free it. */
const UpgradeInfo *upgrade_info(UpgradeId id);

/* The rank owned (0 if out of range). */
int  upgrade_rank(const Upgrades *u, UpgradeId id);
bool upgrade_maxed(const Upgrades *u, UpgradeId id);

/* Raises 'id' by one rank (never past max_rank). */
void upgrade_take(Upgrades *u, UpgradeId id);

/* Picks up to UPGRADE_OFFER DIFFERENT upgrades that aren't maxed, at random
 * (from 'rng'), into 'out'. Returns how many (fewer only when almost
 * everything is maxed; 0 = nothing left to offer). */
int upgrade_offer(const Upgrades *u, Rng *rng, UpgradeId out[UPGRADE_OFFER]);
