/* =============================================================================
 * game/upgrade.c: the upgrade table and offers (see upgrade.h)
 * ============================================================================= */

#include "game/upgrade.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers */

static UpgradeInfo UPGRADE_INFO[UPGRADE_COUNT] = {
    [UPG_SPEED] = { .name = "FASTER SHIP", .line1 = "SHIP SPEED", .line2 = "+10% PER RANK", .tag = "SPD", .color = { 0.3f, 0.95f, 1.0f, 1.0f } },
    [UPG_COOLDOWN] = { .name = "QUICKER SHOTS", .line1 = "TIME BETWEEN SHOTS", .line2 = "-10% PER RANK", .tag = "ROF", .color = { 1.0f, 0.85f, 0.15f, 1.0f } },
    [UPG_EXTRA_SHOT] = { .name = "ONE MORE SHOT", .line1 = "BASIC GUN: +1 SHOT", .line2 = "ON SCREEN PER RANK", .tag = "+1", .color = { 0.3f, 1.0f, 0.35f, 1.0f } },
    [UPG_DURATION] = { .name = "LONGER POWER", .line1 = "WEAPONS DRONES AND", .line2 = "SLOW-MO LAST +25%", .tag = "DUR", .color = { 0.7f, 0.4f, 1.0f, 1.0f } },
    [UPG_MAGNET] = { .name = "MAGNET", .line1 = "CAPSULES AND MEDALS", .line2 = "DRIFT TO YOU", .tag = "MAG", .color = { 1.0f, 0.3f, 0.95f, 1.0f } },
    [UPG_WALLS] = { .name = "TOUGHER WALLS", .line1 = "WALL SEGMENTS TAKE", .line2 = "+1 HIT PER RANK", .tag = "WAL", .color = { 0.3f, 1.0f, 0.6f, 1.0f } },
    [UPG_STORAGE] = { .name = "BIGGER STORAGE", .line1 = "A 4TH SLOT FOR", .line2 = "SPECIALS", .tag = "SLOT", .color = { 0.9f, 0.95f, 0.9f, 1.0f } },
    [UPG_LUCKY] = { .name = "LUCKY", .line1 = "CAPSULES DROP", .line2 = "+25% MORE OFTEN", .tag = "LUCK", .color = { 0.3f, 0.9f, 0.5f, 1.0f } },
    [UPG_SHIELD_START] = { .name = "START SHIELDED", .line1 = "A FREE SHIELD AT", .line2 = "EVERY WAVE START", .tag = "SHLD", .color = { 0.35f, 0.55f, 1.0f, 1.0f } },
    [UPG_MEDALS] = { .name = "MEDAL VALUE", .line1 = "MEDALS ARE WORTH", .line2 = "+50% PER RANK", .tag = "MDL", .color = { 1.0f, 0.85f, 0.35f, 1.0f } },
};

/* M16: a row of UPGRADE_INFO with its numbers filled in from the tuning file
 * (data/tuning.cfg), so the code never reads a stale copy. Every use of the
 * table goes through here. */
static const UpgradeInfo *UPGRADE_INFO_row(int i)
{
    UpgradeInfo *p = &UPGRADE_INFO[i];
    const int k = i;   /* its column in the tuning file */
    p->max_rank = tune.upgrade_max_rank[k];
    return p;
}


const UpgradeInfo *upgrade_info(UpgradeId id)
{
    return UPGRADE_INFO_row((id >= 0 && id < UPGRADE_COUNT) ? id : 0);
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
