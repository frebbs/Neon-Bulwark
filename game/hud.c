/* =============================================================================
 * game/hud.c: draws the HUD with the vector font
 * ============================================================================= */

#include "game/hud.h"

#include <stdio.h>    /* snprintf */
#include "core/config.h"
#include "game/world.h"
#include "render/font.h"
#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

static const Color LABEL  = { 0.3f, 0.85f, 1.0f, 0.75f };
/* Kept below 1.0: neon_line doubles it, and near-white text bloomed too much. */
static const Color VALUE  = { 0.35f, 0.75f, 0.9f, 1.0f };
static const Color BANNER = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color CHEAT  = { 1.0f, 0.55f, 0.1f, 0.9f };   /* orange: stands out from the cyan HUD */
static const Color ASSIST = { 0.6f, 0.9f, 0.4f, 0.8f };    /* soft green: a note, not a warning */

static const Color BOSS_RED = { 1.0f, 0.2f, 0.25f, 1.0f };
static const Color MODIFIER = { 1.0f, 0.45f, 0.15f, 1.0f };   /* hot orange: "this wave is different" */

/* HUD size (M10 accessibility): with "HUD SIZE: LARGE" everything in the
 * in-game HUD is drawn HUD_LARGE_SCALE times bigger. Each piece grows AWAY
 * from the screen edge or line it hangs from (the left / right edge, the top,
 * the centre, the strip under the ground line), so nothing slides off the
 * screen or into the play area. The helpers below map a position laid out
 * for scale 1 to where it goes at scale 's'. */

static float hud_scale(const Renderer *r)
{
    return r->style.hud_large ? tune.hud_large_scale : 1.0f;
}
static float from_left(float x, float s)   { return tune.hud_edge + (x - tune.hud_edge) * s; }
static float from_right(float x, float s)
{
    const float edge = (float)GAME_WIDTH - tune.hud_edge;
    return edge - (edge - x) * s;
}
static float from_centre(float x, float s)
{
    const float c = (float)GAME_WIDTH * 0.5f;
    return c + (x - c) * s;
}
static float from_bottom(float y, float s) { return tune.hud_bottom_mid + (y - tune.hud_bottom_mid) * s; }

/* Writes the names of the modifiers in 'mods' into 'out' ('size' bytes),
 * separated by 'sep': "FAST MARCH + BARRAGE". Empty string if none. */
static void modifier_text(unsigned mods, const char *sep, char *out, size_t size)
{
    out[0] = '\0';
    size_t used = 0;
    for (int m = 0; m < WAVE_MOD_COUNT; m++) {
        if (!(mods & (1u << m))) continue;
        /* snprintf into the part of the buffer that's still free. It returns
         * how much it wanted to write; stop if that didn't fit. */
        int n = snprintf(out + used, size - used, "%s%s", used > 0 ? sep : "", wave_mod_name(m));
        if (n < 0 || (size_t)n >= size - used) break;
        used += (size_t)n;
    }
}

/* "HIVE CARRIER" or "HIVE CARRIER: LANCER". */
static void boss_title(const Boss *b, char *out, size_t size)
{
    const char *name    = boss_type_info(b->type)->name;
    const char *variant = boss_variant_info(b->variant)->name;
    if (variant[0] == '\0') snprintf(out, size, "%s", name);
    else                    snprintf(out, size, "%s: %s", name, variant);
}

/* The boss's name and a bar whose filled part is the core's health left. The
 * fill takes the core's colour for the phase: cyan, yellow, then red. */
static void draw_boss_bar(const Boss *b, Renderer *r)
{
    /* Text is drawn downwards from its y, so the label goes BELOW the bar. */
    const float cx = (float)GAME_WIDTH * 0.5f, y = tune.hud_boss_bar_y, width = tune.hud_boss_bar_width, height = tune.hud_boss_bar_height;
    const float s = hud_scale(r);   /* only the label grows: the bar must stay above the boss */
    static const Color FILL[4] = {
        { 0.0f, 0.0f, 0.0f, 0.0f },
        { 0.2f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 0.9f, 0.2f, 1.0f },
        { 1.0f, 0.2f, 0.25f, 1.0f },
    };
    char title[64];
    boss_title(b, title, sizeof title);
    if (r->style.colour_aid) {
        /* Colour aid: the phase in words too (the fill colour shows it otherwise). */
        size_t len = SDL_strlen(title);
        snprintf(title + len, sizeof title - len, "  PHASE %d", SDL_clamp(b->phase, 1, 3));
    }
    font_draw_text(r, title, vec2(cx, y + tune.hud_boss_title_gap * s), tune.hud_boss_title_size * s, FONT_ALIGN_CENTER, BOSS_RED);
    float health = (float)b->hp / (float)SDL_max(b->max_hp, 1);
    Color frame = { 0.8f, 0.4f, 1.0f, 0.8f };
    const Vec2 box[4] = {
        { -width * 0.5f - tune.hud_boss_bar_frame_pad, -height * 0.5f - tune.hud_boss_bar_frame_pad }, { width * 0.5f + tune.hud_boss_bar_frame_pad, -height * 0.5f - tune.hud_boss_bar_frame_pad },
        {  width * 0.5f + tune.hud_boss_bar_frame_pad,  height * 0.5f + tune.hud_boss_bar_frame_pad }, { -width * 0.5f - tune.hud_boss_bar_frame_pad, height * 0.5f + tune.hud_boss_bar_frame_pad },
    };
    neon_poly(r, box, 4, vec2(cx, y), tune.hud_boss_bar_frame_width, frame);
    if (health > 0.0f) {
        float fill_w = width * health;
        /* Left-aligned: the bar empties from the right. */
        renderer_rect(r, vec2(cx - width * 0.5f + fill_w * 0.5f, y), fill_w, height,
                      FILL[SDL_clamp(b->phase, 1, 3)]);
    }
}

/* The power-up weapon (M9), bottom left under the ground line: its name in
 * its capsule colour, one pip per level, and a bar for the time left that
 * blinks in the last 3 seconds. Nothing is shown for the basic gun. */
static void draw_weapon(const Player *p, Renderer *r)
{
    if (p->weapon == WEAPON_BASIC) return;
    /* The weapon's capsule colour: find the pickup that gives this weapon. */
    Color col = VALUE;
    for (int t = 0; t < PICKUP_TYPE_COUNT; t++) {
        if (pickup_weapon((PickupType)t) == p->weapon) col = pickup_color((PickupType)t);
    }
    const float s = hud_scale(r);
    const float y = from_bottom(tune.hud_weapon_y, s), x = tune.hud_edge;
    const char *name = weapon_def(p->weapon)->name;
    font_draw_text(r, name, vec2(x, y), tune.hud_weapon_text_size * s, FONT_ALIGN_LEFT, col);
    float px = x + font_text_width(name, tune.hud_weapon_text_size * s) + tune.hud_weapon_pips_gap * s;
    for (int i = 0; i < WEAPON_MAX_LEVEL; i++) {
        /* A small diamond per level: filled up to the current level, else dim. */
        Color pip = (i < p->weapon_level) ? col : color_with_alpha(col, tune.hud_weapon_pip_off_alpha);
        Vec2 c = vec2(px + (float)i * tune.hud_weapon_pip_step * s, y + tune.hud_weapon_row_dy * s);
        float h = tune.hud_weapon_pip_half_h * s, w = tune.hud_weapon_pip_half_w * s;
        renderer_triangle(r, vec2(c.x, c.y - h), vec2(c.x + w, c.y), vec2(c.x, c.y + h), pip);
        renderer_triangle(r, vec2(c.x, c.y - h), vec2(c.x - w, c.y), vec2(c.x, c.y + h), pip);
    }
    float left = SDL_min(p->weapon_time / (tune.weapon_time * p->mods.duration), 1.0f);   /* 1 = full .. 0 = empty */
    float rate  = r->style.reduce_flashing ? tune.hud_weapon_blink_rate_calm : tune.hud_weapon_blink_rate;   /* slower with reduce flashing */
    bool  blink = p->weapon_time < tune.hud_weapon_blink_time && ((int)(p->weapon_time * rate) % 2) == 1;
    if (!blink) {
        const float bar_x = px + (3.0f * tune.hud_weapon_pip_step + tune.hud_weapon_bar_gap) * s, bar_w = tune.hud_weapon_bar_width * s;
        renderer_rect(r, vec2(bar_x + bar_w * left * 0.5f, y + tune.hud_weapon_row_dy * s), bar_w * left, tune.hud_weapon_bar_height * s, col);
    }
}

/* A small capsule-shaped frame (the slot boxes and the active-special tags). */
static void draw_tag_frame(Renderer *r, Vec2 c, float w, float h, Color col, float width)
{
    const float cut = h * 0.5f;
    const Vec2 pts[6] = {
        { -w * 0.5f, 0.0f }, { -w * 0.5f + cut, -h * 0.5f }, { w * 0.5f - cut, -h * 0.5f },
        {  w * 0.5f, 0.0f }, {  w * 0.5f - cut,  h * 0.5f }, { -w * 0.5f + cut, h * 0.5f },
    };
    neon_poly(r, pts, 6, c, width, col);
}

/* The 3 storage slots (M9), bottom right under the ground line. Filled slots
 * show their special's letter in its colour; the selected one has a bright
 * frame and its name beside it, so the player knows what USE will do. */
static void draw_storage(const Storage *s, Renderer *r, Uint64 tick, const Art *art)
{
    const float k = hud_scale(r);   /* 'k', since 's' is the storage here */
    const float y = from_bottom(tune.hud_bottom_row_y, k), slot_w = tune.hud_storage_slot_w * k, gap = tune.hud_storage_gap * k;
    const float right = (float)GAME_WIDTH - tune.hud_edge;
    for (int i = 0; i < s->capacity; i++) {
        Vec2 c = vec2(right - slot_w * 0.5f - (float)(s->capacity - 1 - i) * (slot_w + gap), y);
        if (i >= s->count) {
            draw_tag_frame(r, c, slot_w, tune.hud_storage_slot_h * k, color_with_alpha(LABEL, tune.hud_storage_empty_alpha), tune.hud_storage_frame_width);   /* empty */
            continue;
        }
        Color col = pickup_color(s->slots[i]);
        bool  sel = (i == s->selected);
        /* The selected frame pulses gently. */
        float pulse = sel ? tune.hud_storage_pulse_base + tune.hud_storage_pulse_amp * SDL_sinf((float)tick * tune.hud_storage_pulse_speed) : tune.hud_storage_unsel_alpha;
        draw_tag_frame(r, c, slot_w, tune.hud_storage_slot_h * k, color_with_alpha(col, pulse), sel ? tune.hud_storage_frame_width_sel : tune.hud_storage_frame_width);
        /* The special's icon (sprite mode), or its letter. */
        if (!pickup_draw_icon(r, art, s->slots[i], c, tune.hud_storage_icon_size * k, sel ? tune.hud_storage_icon_bright_sel : tune.hud_storage_icon_bright)) {
            char letter[2] = { pickup_letter(s->slots[i]), '\0' };
            font_draw_text(r, letter, vec2(c.x, y - tune.hud_storage_text_dy * k), tune.hud_storage_text_size * k, FONT_ALIGN_CENTER, sel ? col : color_with_alpha(col, tune.hud_storage_letter_alpha));
        }
    }
    if (s->count > 0) {
        float left_edge = right - (float)s->capacity * (slot_w + gap) + gap;
        font_draw_text(r, pickup_name(s->slots[s->selected]), vec2(left_edge - tune.hud_storage_name_gap * k, y - tune.hud_storage_text_dy * k), tune.hud_storage_name_size * k,
                       FONT_ALIGN_RIGHT, pickup_color(s->slots[s->selected]));
    }
}

/* Active specials, bottom centre: SHIELD while it's up, DRONES and SLOW-MO
 * with a bar for the time left. */
static void draw_active(const struct World *w, Renderer *r)
{
    const float s = hud_scale(r);
    const float y = from_bottom(tune.hud_bottom_row_y, s);
    float x = from_centre((float)GAME_WIDTH * 0.5f - tune.hud_active_x, s);   /* tags laid out left to right from here */
    struct { bool on; PickupType type; float left; } tags[3] = {
        { w->player.shield,           PICKUP_SHIELD, -1.0f },
        { w->player.drone_time > 0.0f, PICKUP_DRONES, w->player.drone_time / (tune.drone_time * w->player.mods.duration) },
        { w->slowmo_time > 0.0f,       PICKUP_SLOWMO, w->slowmo_time / (tune.slowmo_time * w->player.mods.duration) },
    };
    for (int i = 0; i < 3; i++) {
        if (!tags[i].on) continue;
        Color col = pickup_color(tags[i].type);
        const char *name = pickup_name(tags[i].type);
        font_draw_text(r, name, vec2(x, y - tune.hud_active_text_dy * s), tune.hud_active_text_size * s, FONT_ALIGN_LEFT, col);
        float tx = x + font_text_width(name, tune.hud_active_text_size * s) + tune.hud_active_bar_gap * s;
        if (tags[i].left >= 0.0f) {
            tags[i].left = SDL_min(tags[i].left, 1.0f);   /* never longer than a full bar */
            renderer_rect(r, vec2(tx + tune.hud_active_bar_length * 0.5f * s * tags[i].left, y), tune.hud_active_bar_length * s * tags[i].left, tune.hud_active_bar_height * s, col);
            tx += tune.hud_active_bar_length * s;
        }
        x = tx + tune.hud_active_tag_gap * s;
    }
}

/* The upgrades owned this run (M9 stage 4): small tags like "SPD2", top
 * right under the lives and the modifier line. */
static void draw_owned_upgrades(const Upgrades *u, Renderer *r)
{
    char text[8];
    const float s = hud_scale(r);
    float x = (float)GAME_WIDTH - tune.hud_edge;
    /* Right-aligned, so walk the table backwards, placing each tag left of the last. */
    for (int i = UPGRADE_COUNT - 1; i >= 0; i--) {
        int rank = upgrade_rank(u, (UpgradeId)i);
        if (rank == 0) continue;
        const UpgradeInfo *info = upgrade_info((UpgradeId)i);
        if (info->max_rank > 1) snprintf(text, sizeof text, "%s%d", info->tag, rank);
        else                    snprintf(text, sizeof text, "%s", info->tag);
        font_draw_text(r, text, vec2(x, tune.hud_upgrades_y * s), tune.hud_upgrades_text_size * s, FONT_ALIGN_RIGHT, color_with_alpha(info->color, tune.hud_upgrades_alpha));
        x -= font_text_width(text, tune.hud_upgrades_text_size * s) + tune.hud_upgrades_gap * s;
    }
}

/* The largest size (up to 'size') at which 'text' fits in 'max_w' units. */
static float fit_size(const char *text, float size, float max_w)
{
    float w = font_text_width(text, size);
    return w > max_w ? size * max_w / w : size;
}

/* The pick screen after a boss: the game dimmed, three cards, the selected
 * one framed bright and lifted a little. */
static void draw_upgrade_pick(const struct World *w, Renderer *r)
{
    const float cx = (float)GAME_WIDTH * 0.5f, cy = tune.hud_card_y;
    renderer_rect(r, vec2(cx, (float)GAME_HEIGHT * 0.5f), (float)GAME_WIDTH, (float)GAME_HEIGHT,
                  (Color){ 0.0f, 0.0f, 0.02f, 0.7f });
    font_draw_text(r, "CHOOSE AN UPGRADE", vec2(cx, tune.hud_pick_title_y), tune.hud_pick_title_size, FONT_ALIGN_CENTER, BANNER);

    const float card_w = tune.hud_card_w, card_h = tune.hud_card_h, gap = tune.hud_card_gap;
    float total = (float)w->offer_count * card_w + (float)(w->offer_count - 1) * gap;
    char text[48];
    for (int i = 0; i < w->offer_count; i++) {
        const UpgradeInfo *info = upgrade_info(w->offer[i]);
        bool  sel = (i == w->offer_selected);
        Vec2  c   = vec2(cx - total * 0.5f + card_w * 0.5f + (float)i * (card_w + gap), cy - (sel ? tune.hud_card_lift : 0.0f));
        Color col = sel ? info->color : color_with_alpha(info->color, tune.hud_card_unsel_alpha);
        const Vec2 box[4] = {
            { -card_w * 0.5f, -card_h * 0.5f }, { card_w * 0.5f, -card_h * 0.5f },
            {  card_w * 0.5f,  card_h * 0.5f }, { -card_w * 0.5f, card_h * 0.5f },
        };
        renderer_rect(r, c, card_w, card_h, (Color){ 0.02f, 0.01f, 0.06f, 0.9f });
        /* The box's corners are offsets from 0,0; neon_poly adds 'c' to each. */
        neon_poly(r, box, 4, c, sel ? tune.hud_card_frame_width_sel : tune.hud_card_frame_width, col);
        /* Game review G-02: this is the one screen where the player must read
         * while the game waits, so the description is large (26, was 18; the
         * vector font's strokes thicken with the size). A line too wide for
         * the card shrinks to fit rather than spilling over its frame. */
        font_draw_text(r, info->name, vec2(c.x, c.y - tune.hud_card_name_dy), tune.hud_card_name_size, FONT_ALIGN_CENTER, col);
        float desc = fit_size(info->line1, tune.hud_card_desc_size, card_w - tune.hud_card_desc_margin);
        desc = SDL_min(desc, fit_size(info->line2, tune.hud_card_desc_size, card_w - tune.hud_card_desc_margin));
        font_draw_text(r, info->line1, vec2(c.x, c.y - tune.hud_card_line1_dy), desc, FONT_ALIGN_CENTER, sel ? VALUE : LABEL);
        font_draw_text(r, info->line2, vec2(c.x, c.y + tune.hud_card_line2_dy), desc, FONT_ALIGN_CENTER, sel ? VALUE : LABEL);
        int rank = upgrade_rank(&w->upgrades, w->offer[i]);
        if (info->max_rank > 1) snprintf(text, sizeof text, "RANK %d > %d OF %d", rank, rank + 1, info->max_rank);
        else                    snprintf(text, sizeof text, "ONE TIME ONLY");
        font_draw_text(r, text, vec2(c.x, c.y + tune.hud_card_rank_dy), tune.hud_card_rank_size, FONT_ALIGN_CENTER, col);
    }
    /* The prompt appears once FIRE will be accepted. */
    if (w->phase_time > tune.upgrade_input_delay) {
        /* A dark plate behind the hint: the walls and medals sit just below
         * it and used to run into the letters (game review G-02). */
        const char *hint = "< > CHOOSE   FIRE: TAKE IT";
        const float hint_y = cy + card_h * 0.5f + tune.hud_pick_hint_gap, hint_size = tune.hud_pick_hint_size;
        renderer_rect(r, vec2(cx, hint_y + hint_size * 0.5f), font_text_width(hint, hint_size) + tune.hud_pick_hint_pad_w,
                      hint_size + tune.hud_pick_hint_pad_h, (Color){ 0.0f, 0.0f, 0.03f, 0.92f });
        font_draw_text(r, hint, vec2(cx, hint_y), hint_size, FONT_ALIGN_CENTER, LABEL);
    }
}

/* Wave events (M11 stage 6): a warning banner with what to do, a small
 * countdown while an EMP holds, and OVERHEATED while the flare's jam lasts. */
static void draw_wave_event(const struct World *w, Renderer *r, float s, float center_x)
{
    const WaveEvent *ev = &w->wevent;
    char text[48];
    if (ev->stage == WEV_WARNING) {
        static const char *const HOW[WEVENT_COUNT] = {
            "", "SHOOT THEM OR GET CLEAR. THE MARKS SHOW WHERE THEY LAND",
            "ENEMIES FREEZE. SHIELDS DROP. YOUR POWER-UP WEAPON TOO",
            "TAKE COVER UNDER A WALL OR YOUR GUN OVERHEATS",
        };
        float t = ev->stage_time;
        if ((t - (float)(int)t) < tune.hud_event_blink_on || r->style.reduce_flashing) {   /* blinks, unless reduce flashing */
            font_draw_text(r, wave_event_title(ev->type), vec2(center_x, tune.hud_banner_y), tune.hud_event_title_size * s, FONT_ALIGN_CENTER, MODIFIER);
        }
        if (ev->type > WEVENT_NONE && ev->type < WEVENT_COUNT) {
            font_draw_text(r, HOW[ev->type], vec2(center_x, tune.hud_event_how_y), tune.hud_event_how_size * s, FONT_ALIGN_CENTER, VALUE);
        }
    } else if (wave_event_active(ev, WEVENT_EMP)) {
        snprintf(text, sizeof text, "EMP %.1f", (double)ev->timer);
        font_draw_text(r, text, vec2(center_x, tune.hud_counter_y * s), tune.hud_counter_size * s, FONT_ALIGN_CENTER, LABEL);
    }
    if (w->overheat > 0.0f) {
        snprintf(text, sizeof text, "GUN OVERHEATED %.1f", (double)w->overheat);
        font_draw_text(r, text, vec2(center_x, tune.hud_overheat_y), tune.hud_overheat_size * s, FONT_ALIGN_CENTER, MODIFIER);
    }
}

/* The bonus stage (M11): its banner for the first seconds, a hit counter
 * while the flights cross, and the score card at the end. 's' is the HUD
 * size setting. */
static void draw_bonus(const struct World *w, Renderer *r, float s, float center_x)
{
    char text[64];
    const BonusStage *b = &w->bonus;
    const int total = BONUS_GROUPS * BONUS_GROUP_SIZE;
    const Color GOLD = pickup_color(PICKUP_MEDAL);
    if (w->phase == PHASE_BONUS) {
        if (w->phase_time < tune.hud_bonus_banner_time) {
            font_draw_text(r, "BONUS STAGE", vec2(center_x, tune.hud_banner_y), tune.hud_banner_size * s, FONT_ALIGN_CENTER, GOLD);
            font_draw_text(r, "SHOOT THEM ALL. NOTHING SHOOTS BACK", vec2(center_x, tune.hud_banner_sub_y), tune.hud_bonus_sub_size * s, FONT_ALIGN_CENTER, VALUE);
        }
        snprintf(text, sizeof text, "HITS %d / %d", b->hits, total);
        font_draw_text(r, text, vec2(center_x, tune.hud_counter_y * s), tune.hud_counter_size * s, FONT_ALIGN_CENTER, GOLD);
        return;
    }
    /* The score card. Points are shown as the player got them: times the
     * difficulty's score multiplier, rounded like add_score rounds. */
    float mult = bulwark_difficulty(w->difficulty)->score_multiplier;
    font_draw_text(r, "BONUS STAGE", vec2(center_x, tune.hud_bonus_card_y), tune.hud_bonus_card_size * s, FONT_ALIGN_CENTER, GOLD);
    snprintf(text, sizeof text, "HITS %d OF %d", b->hits, total);
    font_draw_text(r, text, vec2(center_x, tune.hud_bonus_hits_y), tune.hud_bonus_line_size * s, FONT_ALIGN_CENTER, VALUE);
    snprintf(text, sizeof text, "BONUS %d", (int)((float)b->points * mult + 0.5f));
    font_draw_text(r, text, vec2(center_x, tune.hud_bonus_points_y), tune.hud_bonus_line_size * s, FONT_ALIGN_CENTER, VALUE);
    if (b->perfect) {
        /* A gentle pulse, never a hard blink (reduce flashing). */
        float pulse = tune.hud_perfect_pulse_base + tune.hud_perfect_pulse_amp * SDL_sinf(w->phase_time * tune.hud_perfect_pulse_speed);
        font_draw_text(r, "PERFECT", vec2(center_x, tune.hud_perfect_y), tune.hud_perfect_size * s, FONT_ALIGN_CENTER, color_scale(GOLD, pulse * tune.hud_perfect_brightness));
    }
}

/* Walls/feature: "WALLS UPGRADED: PHASE" under the wave banner, in the
 * new tier's colour, on the wave that brings a better tier. Stage 2: a new
 * layout is named below it ("COVER: BULWARK") with its twist in small
 * letters. */
static void draw_walls_upgraded(const struct World *w, Renderer *r, float s, float center_x, float y)
{
    const WallTierInfo *tier = barriers_info(&w->barriers);
    float pulse = tune.hud_walls_pulse_base + tune.hud_walls_pulse_amp * SDL_sinf(w->phase_time * tune.hud_walls_pulse_speed);
    char text[48];
    y += tune.hud_large_shift * (s - 1.0f);
    if (w->walls_upgraded != WALL_AUTO) {
        snprintf(text, sizeof text, "WALLS UPGRADED: %s", wall_tier_info(w->walls_upgraded)->name);
        font_draw_text(r, text, vec2(center_x, y), tune.hud_walls_text_size * s, FONT_ALIGN_CENTER, color_scale(tier->color, tune.hud_walls_text_brightness * pulse));
        y += tune.hud_walls_line_gap * s;
    }
    if (w->walls_new_layout) {
        const WallLayoutInfo *lay = wall_layout_info(w->barriers.layout);
        snprintf(text, sizeof text, "COVER: %s", lay->name);
        font_draw_text(r, text, vec2(center_x, y), tune.hud_walls_layout_size * s, FONT_ALIGN_CENTER, color_scale(tier->color, tune.hud_walls_layout_brightness));
        if (lay->twist[0] != '\0') {
            font_draw_text(r, lay->twist, vec2(center_x, y + tune.hud_walls_twist_gap * s), tune.hud_walls_twist_size * s, FONT_ALIGN_CENTER, color_scale(tier->color, tune.hud_walls_twist_brightness));
        }
    }
}

/* The strip along the top: score, combo and medal chain, hi-score, wave,
 * lives and modifiers, and the DEV / ASSISTED warnings. */
static void draw_top_bar(const struct World *w, Renderer *r, const Art *art, float s)
{
    /* Text buffer on the stack. snprintf formats numbers into it and never
     * writes past 'sizeof text' bytes. */
    char text[96];
    const float center_x = (float)GAME_WIDTH * 0.5f;
    const float right = (float)GAME_WIDTH - tune.hud_edge;
    /* Score (left). "%07d" pads with zeros to 7 digits: 0001230. */
    font_draw_text(r, "SCORE", vec2(tune.hud_edge, tune.hud_top_label_y * s), tune.hud_top_label_size * s, FONT_ALIGN_LEFT, LABEL);
    snprintf(text, sizeof text, "%07d", w->score);
    font_draw_text(r, text, vec2(tune.hud_edge, tune.hud_top_value_y * s), tune.hud_top_value_size * s, FONT_ALIGN_LEFT, VALUE);

    /* Combo and medal chain (M9 stage 3), small, beside the score (above
     * the carrier's flight line). The combo's bar drains over its 2-second
     * window. */
    if (w->combo.level > 1) {
        snprintf(text, sizeof text, "COMBO X%d", w->combo.level);
        float cx = from_left(tune.hud_combo_x, s);
        font_draw_text(r, text, vec2(cx, tune.hud_combo_y * s), tune.hud_combo_size * s, FONT_ALIGN_LEFT, BANNER);
        float left = SDL_min(w->combo.time / tune.combo_window, 1.0f);
        renderer_rect(r, vec2(cx + tune.hud_combo_bar_length * 0.5f * s * left, tune.hud_combo_bar_y * s), tune.hud_combo_bar_length * s * left, tune.hud_combo_bar_height * s, BANNER);
    }
    if (w->medal_chain > 0) {
        snprintf(text, sizeof text, "MEDAL %d", world_next_medal_value(w));   /* the NEXT medal's value */
        font_draw_text(r, text, vec2(from_left(tune.hud_combo_x, s), tune.hud_medal_y * s), tune.hud_combo_size * s, FONT_ALIGN_LEFT, pickup_color(PICKUP_MEDAL));
    }

    /* Hi-score (centre). */
    font_draw_text(r, "HI SCORE", vec2(center_x, tune.hud_top_label_y * s), tune.hud_top_label_size * s, FONT_ALIGN_CENTER, LABEL);
    snprintf(text, sizeof text, "%07d", w->hi_score);
    font_draw_text(r, text, vec2(center_x, tune.hud_top_value_y * s), tune.hud_top_value_size * s, FONT_ALIGN_CENTER, VALUE);

    /* Wave and lives (right). */
    snprintf(text, sizeof text, "WAVE %d", w->wave);
    font_draw_text(r, text, vec2(right, tune.hud_top_label_y * s), tune.hud_top_label_size * s, FONT_ALIGN_RIGHT, LABEL);
    for (int i = 0; i < w->lives; i++) {
        player_draw_icon(r, art, w->ship, vec2(from_right((float)GAME_WIDTH - tune.hud_lives_x - (float)i * tune.hud_lives_step, s), tune.hud_lives_y * s), tune.hud_lives_scale * s);
    }

    /* This wave's modifiers, small, under the lives, for as long as it lasts. */
    char mods[96];
    modifier_text(w->wave_def.modifiers, "  ", mods, sizeof mods);
    if (mods[0] != '\0' && w->wave_def.kind == WAVE_FORMATION) {
        font_draw_text(r, mods, vec2(right, tune.hud_mods_y * s), tune.hud_mods_size * s, FONT_ALIGN_RIGHT, MODIFIER);
    }

    /* Dev cheats: say so, so a cheated run is never mistaken for a real one. */
    if (w->cheated) {
        const char *label = w->cheat_infinite_lives ? "DEV: INFINITE LIVES" : "DEV: CHEATED";
        font_draw_text(r, label, vec2(center_x, tune.hud_warning_y * s), tune.hud_warning_size * s, FONT_ALIGN_CENTER, CHEAT);
    }
    /* A slowed run (accessibility) says so too: it won't set a hi-score. */
    if (w->assisted) {
        if (w->speed_percent < 100) snprintf(text, sizeof text, "SPEED %d%%  NO HI SCORE", w->speed_percent);
        else                        snprintf(text, sizeof text, "ASSISTED  NO HI SCORE");
        font_draw_text(r, text, vec2(center_x, (w->cheated ? tune.hud_warning_y2 : tune.hud_warning_y) * s), tune.hud_warning_size * s, FONT_ALIGN_CENTER, ASSIST);
    }
}

/* Centre-screen banners, depending on the phase: the wave intro (or the
 * boss warning), the upgrade pick, the bonus stage, the wave event's
 * warning and GAME OVER. */
static void draw_banners(const struct World *w, Renderer *r, float s)
{
    char text[96];   /* room for "WAVE 99   CORE WARDEN: FORTIFIED APPROACHING" */
    const float center_x = (float)GAME_WIDTH * 0.5f;
    char mods[96];
    modifier_text(w->wave_def.modifiers, "  ", mods, sizeof mods);
    if (w->phase == PHASE_WAVE_INTRO && boss_active(&w->boss)) {
        /* A boss wave: a blinking warning instead of the wave number. */
        float t = w->phase_time;
        if (r->style.reduce_flashing || (t - (float)(int)t) < tune.hud_boss_warning_blink_on) {   /* reduce flashing: steady */
            font_draw_text(r, "WARNING", vec2(center_x, tune.hud_banner_y), tune.hud_banner_size * s, FONT_ALIGN_CENTER, BOSS_RED);
        }
        char title[48];
        boss_title(&w->boss, title, sizeof title);
        snprintf(text, sizeof text, "WAVE %d   %s APPROACHING", w->wave, title);
        font_draw_text(r, text, vec2(center_x, tune.hud_banner_sub_y), tune.hud_banner_sub_size * s, FONT_ALIGN_CENTER, VALUE);
        draw_walls_upgraded(w, r, s, center_x, tune.hud_walls_y);
    } else if (w->phase == PHASE_WAVE_INTRO) {
        draw_walls_upgraded(w, r, s, center_x, mods[0] != '\0' ? tune.hud_walls_y_mods : tune.hud_walls_y);
        snprintf(text, sizeof text, "WAVE %d", w->wave);
        font_draw_text(r, text, vec2(center_x, tune.hud_banner_y), tune.hud_banner_size * s, FONT_ALIGN_CENTER, BANNER);
        if (mods[0] != '\0') {
            /* A modified wave: name the twists instead of "GET READY". */
            modifier_text(w->wave_def.modifiers, " + ", mods, sizeof mods);
            font_draw_text(r, mods, vec2(center_x, tune.hud_banner_sub_y), tune.hud_mods_banner_size * s, FONT_ALIGN_CENTER, MODIFIER);
            font_draw_text(r, "BONUS UP", vec2(center_x, tune.hud_bonus_up_y + tune.hud_large_shift * (s - 1.0f)), tune.hud_bonus_up_size * s, FONT_ALIGN_CENTER, VALUE);
        } else {
            font_draw_text(r, "GET READY", vec2(center_x, tune.hud_banner_sub_y), tune.hud_banner_sub_size * s, FONT_ALIGN_CENTER, VALUE);
        }
    } else if (w->phase == PHASE_UPGRADE) {
        draw_upgrade_pick(w, r);
    } else if (w->phase == PHASE_BONUS || w->phase == PHASE_BONUS_RESULT) {
        draw_bonus(w, r, s, center_x);
    } else if (w->phase == PHASE_PLAYING) {
        draw_wave_event(w, r, s, center_x);
    } else if (w->phase == PHASE_GAME_OVER) {
        font_draw_text(r, "GAME OVER", vec2(center_x, tune.hud_game_over_y), tune.hud_game_over_size * s, FONT_ALIGN_CENTER, BANNER);
        snprintf(text, sizeof text, "FINAL SCORE %d", w->score);
        font_draw_text(r, text, vec2(center_x, tune.hud_final_score_y), tune.hud_final_score_size * s, FONT_ALIGN_CENTER, VALUE);
        /* Blink the prompt: visible for the first half of each second. */
        float t = w->phase_time;
        if (t > tune.hud_game_over_prompt_delay && (r->style.reduce_flashing || (t - (float)(int)t) < tune.hud_game_over_blink_on)) {
            font_draw_text(r, "FIRE: PLAY AGAIN   ESC: TITLE", vec2(center_x, tune.hud_game_over_prompt_y), tune.hud_game_over_prompt_size * s,
                           FONT_ALIGN_CENTER, LABEL);
        }
    }
}

void hud_draw(const struct World *w, Renderer *r, const Art *art)
{
    const float s = hud_scale(r);   /* 1, or bigger with HUD SIZE: LARGE */
    draw_top_bar(w, r, art, s);
    if (w->phase == PHASE_WAVE_INTRO || w->phase == PHASE_PLAYING || w->phase == PHASE_BONUS) {
        draw_weapon(&w->player, r);
        draw_active(w, r);
    }
    draw_owned_upgrades(&w->upgrades, r);
    if (w->phase != PHASE_GAME_OVER) {
        draw_storage(&w->storage, r, w->tick, art);   /* stored specials survive a death: keep showing them */
    }

    /* The boss's health bar, across the top under the scores. */
    if (boss_active(&w->boss)) {
        draw_boss_bar(&w->boss, r);
    }
    draw_banners(w, r, s);
}
