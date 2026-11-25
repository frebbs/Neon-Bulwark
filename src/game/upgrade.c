/* =============================================================================
 * game/upgrade.c: the upgrade table and offers (see upgrade.h)
 * ============================================================================= */

#include "game/upgrade.h"

static const UpgradeInfo UPGRADE_INFO[UPGRADE_COUNT] = {
    [UPG_SPEED]        = { "FASTER SHIP",    "SHIP SPEED",        "+10% PER RANK",      "SPD",  3, { 0.3f, 0.95f, 1.0f, 1.0f } },
    [UPG_COOLDOWN]     = { "QUICKER SHOTS",  "TIME BETWEEN SHOTS", "-10% PER RANK",     "ROF",  3, { 1.0f, 0.85f, 0.15f, 1.0f } },
    [UPG_EXTRA_SHOT]   = { "ONE MORE SHOT",  "BASIC GUN: +1 SHOT", "ON SCREEN PER RANK", "+1",  2, { 0.3f, 1.0f, 0.35f, 1.0f } },
    [UPG_DURATION]     = { "LONGER POWER",   "WEAPONS DRONES AND", "SLOW-MO LAST +25%",  "DUR",  3, { 0.7f, 0.4f, 1.0f, 1.0f } },
    [UPG_MAGNET]       = { "MAGNET",         "CAPSULES AND MEDALS", "DRIFT TO YOU",      "MAG",  3, { 1.0f, 0.3f, 0.95f, 1.0f } },
    [UPG_WALLS]        = { "TOUGHER WALLS",  "WALL SEGMENTS TAKE", "+1 HIT PER RANK",    "WAL",  2, { 0.3f, 1.0f, 0.6f, 1.0f } },
    [UPG_STORAGE]      = { "BIGGER STORAGE", "A 4TH SLOT FOR",     "SPECIALS",           "SLOT", 1, { 0.9f, 0.95f, 0.9f, 1.0f } },
    [UPG_LUCKY]        = { "LUCKY",          "CAPSULES DROP",      "+25% MORE OFTEN",    "LUCK", 3, { 0.3f, 0.9f, 0.5f, 1.0f } },
    [UPG_SHIELD_START] = { "START SHIELDED", "A FREE SHIELD AT",   "EVERY WAVE START",   "SHLD", 1, { 0.35f, 0.55f, 1.0f, 1.0f } },
    [UPG_MEDALS]       = { "MEDAL VALUE",    "MEDALS ARE WORTH",   "+50% PER RANK",      "MDL",  2, { 1.0f, 0.85f, 0.35f, 1.0f } },
};

const UpgradeInfo *upgrade_info(UpgradeId id)
{
    return &UPGRADE_INFO[(id >= 0 && id < UPGRADE_COUNT) ? id : 0];
}

int upgrade_rank(const Upgrades *u, UpgradeId id)
{
    return (id >= 0 && id < UPGRADE_COUNT) ? u->rank[id] : 0;
}

bool upgrade_maxed(const Upgrades *u, UpgradeId id)
{
    return upgrade_rank(u, id) >= upgrade_info(id)->max_rank;
}

void upgrade_take(Upgrades *u, UpgradeId id)
{
    if (id < 0 || id >= UPGRADE_COUNT || upgrade_maxed(u, id)) return;
    u->rank[id]++;
}

int upgrade_offer(const Upgrades *u, Rng *rng, UpgradeId out[UPGRADE_OFFER])
{
    /* List every upgrade that can still be taken, then draw from that list
     * WITHOUT putting back: each draw swaps the chosen one to the end of
     * the part still in play (a partial Fisher-Yates shuffle), so the
     * same upgrade can't come up twice. */
    UpgradeId open[UPGRADE_COUNT];
    int n = 0;
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        if (!upgrade_maxed(u, (UpgradeId)i)) open[n++] = (UpgradeId)i;
    }
    int count = SDL_min(n, UPGRADE_OFFER);
    for (int k = 0; k < count; k++) {
        int pick = rng_range(rng, 0, n - k);       /* among the first n-k */
        out[k] = open[pick];
        open[pick] = open[n - k - 1];              /* the last one in play fills the hole */
    }
    return count;
}
