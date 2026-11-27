/* =============================================================================
 * states/help.c: HOW TO PLAY, a few pages (M10)
 *
 * Left / right turn the pages; Esc (or Enter on the last page) goes back.
 * Each page is a title and a list of rows; a row may show a picture (a
 * generated sprite or power-up icon) beside its text. The pages are DATA
 * (the PAGES table) apart from the first, which shows the player's CURRENT
 * keys, so it's built when drawn.
 *
 * The vector font has A-Z, 0-9 and - + . : ! < > / %, so the text avoids
 * commas, apostrophes and brackets.
 * ============================================================================= */

#include "states/state.h"

#include <stdio.h>    /* snprintf */
#include "core/app.h"
#include "core/config.h"
#include "render/font.h"
#include "game/pickup.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

/* What picture a row has. */
typedef enum RowPic { PIC_NONE, PIC_ART, PIC_PICKUP, PIC_ENEMY } RowPic;

typedef struct HelpRow {
    RowPic      pic;
    int         id;      /* an ArtId (PIC_ART), a PickupType (PIC_PICKUP) or an EnemyType (PIC_ENEMY, drawn as its vector shape) */
    const char *line1;
    const char *line2;   /* may be NULL */
} HelpRow;

enum { HELP_ROWS_MAX = 7 };

typedef struct HelpPage {
    const char *title;
    HelpRow     rows[HELP_ROWS_MAX];   /* a row with line1 NULL ends the page */
} HelpPage;

/* Page 0 (the basics) is built in help_draw from the current keys. */
static const HelpPage PAGES[] = {
    { "THE BASICS", { { 0 } } },
    { "ENEMIES", {
        { PIC_ART, ART_RAY,      "RAY 10  HEX 20  SHARD 30", "THE MARCHING FORMATION. IF IT REACHES YOU A LIFE IS LOST" },
        { PIC_ART, ART_DIVER,    "DIVER 25", "PEELS OFF AND SWOOPS AT YOU DROPPING BOMBS. SHOOT THE BOMBS" },
        { PIC_ART, ART_SHIELDED, "SHIELDED 40", "TAKES THREE HITS" },
        { PIC_ART, ART_SPLITTER, "SPLITTER 30", "BREAKS INTO TWO SPLITLINGS THAT BLAST THE GROUND" },
        { PIC_ART, ART_GUNNER,   "GUNNER 35", "FIRES AIMED SHOTS AND SPREADS" },
        { PIC_NONE, 0,           "WATCH THE ORANGE MARKS ON THE GROUND", "THEY SHOW EXACTLY WHERE A BOMB OR SPLITLING WILL BLAST" },
    } },
    { "MORE ENEMIES", {
        { PIC_ENEMY, ENEMY_ESCORT,     "ESCORT 30", "FLIES BESIDE A DIVER AND FIRES ONCE ON THE WAY DOWN" },
        { PIC_ENEMY, ENEMY_TELEPORTER, "TELEPORTER 40", "BLINKS TO AN EMPTY PLACE. A GHOST RING SHOWS WHERE" },
        { PIC_ENEMY, ENEMY_KAMIKAZE,   "KAMIKAZE 35", "SHAKES THEN RAMS THE GROUND. THE ORANGE MARK SHOWS WHERE" },
        { PIC_ENEMY, ENEMY_ELITE,      "ELITE 300", "TEN HITS. AIMED BURSTS WHEN ITS CORE GLOWS. ALWAYS DROPS A CAPSULE" },
        { PIC_NONE, 0,                 "DIVERS ESCORTS AND KAMIKAZES SCORE DOUBLE", "WHEN YOU SHOOT THEM IN FLIGHT" },
    } },
    { "WEAPON POWER-UPS", {
        { PIC_NONE, 0,                "DESTROYED ENEMIES SOMETIMES DROP A CAPSULE", "FLY INTO IT TO CATCH IT. WEAPONS LAST 12 SECONDS" },
        { PIC_PICKUP, PICKUP_RAPID,   "RAPID FIRE", "HOLD FIRE TO KEEP SHOOTING" },
        { PIC_PICKUP, PICKUP_SPREAD,  "SPREAD SHOT", "A FAN OF 3 THEN 5 SHOTS" },
        { PIC_PICKUP, PICKUP_LASER,   "PIERCING LASER", "GOES THROUGH SEVERAL ENEMIES AND ENEMY SHOTS" },
        { PIC_NONE, 0,                "CATCH THE SAME WEAPON AGAIN TO LEVEL IT UP TO 3", "LOSING A LIFE LOSES THE WEAPON" },
    } },
    { "SPECIALS", {
        { PIC_NONE, 0,                "SPECIALS GO INTO THE SLOTS AT THE BOTTOM RIGHT", "CHOOSE ONE WITH THE SLOT KEYS AND USE IT WHEN YOU WANT" },
        { PIC_PICKUP, PICKUP_SHIELD,  "SHIELD", "TAKES ONE HIT FOR YOU" },
        { PIC_PICKUP, PICKUP_DRONES,  "DRONES", "TWO HELPERS THAT FIRE BESIDE YOU FOR 15 SECONDS" },
        { PIC_PICKUP, PICKUP_BOMB,    "SMART BOMB", "CLEARS EVERY ENEMY SHOT AND HITS EVERY ENEMY ONCE" },
        { PIC_PICKUP, PICKUP_SLOWMO,  "SLOW-MO", "ENEMIES AND THEIR SHOTS SLOW DOWN FOR 6 SECONDS" },
        { PIC_PICKUP, PICKUP_REPAIR,  "REPAIR", "REBUILDS THE WALLS" },
        { PIC_NONE, 0,                "STORED SPECIALS SURVIVE LOSING A LIFE", NULL },
    } },
    { "BONUSES", {
        { PIC_NONE, 0,                "COMBO", "QUICK KILLS RAISE A MULTIPLIER UP TO X8. A PAUSE BREAKS IT" },
        { PIC_PICKUP, PICKUP_MEDAL,   "MEDALS", "EACH ONE CAUGHT IN A ROW IS WORTH 100 MORE. MISS ONE AND IT RESETS" },
        { PIC_ART, ART_CARRIER,       "BONUS CARRIER", "SHOOT IT TWICE FOR 500 POINTS AND A CAPSULE" },
        { PIC_PICKUP, PICKUP_ONE_UP,  "EXTRA LIVES", "AT 20000 POINTS AND EVERY 50000. THE RARE 1 CAPSULE TOO" },
        { PIC_NONE, 0,                "CATCH THEM FLYING IN", "ENEMIES SHOT ON THEIR WAY INTO FORMATION SCORE DOUBLE" },
        { PIC_NONE, 0,                "BONUS STAGE AFTER EVERY BOSS", "NOTHING SHOOTS BACK. 1000 PER WHOLE FLIGHT. 10000 FOR ALL 40" },
    } },
    { "WAVE EVENTS", {
        { PIC_NONE, 0, "FROM WAVE 13 SOMETHING MAY HAPPEN MID-WAVE", "A WARNING COMES FIRST AND SAYS WHAT TO DO" },
        { PIC_NONE, 0, "METEOR SHOWER", "ROCKS FALL. SHOOT THEM FOR POINTS OR GET CLEAR. MARKS SHOW WHERE THEY LAND" },
        { PIC_NONE, 0, "EMP", "EVERY ENEMY FREEZES AND SHIELDS DROP. BUT YOUR POWER-UP WEAPON GOES TOO" },
        { PIC_NONE, 0, "SOLAR FLARE", "BURNS SOME ENEMIES. HIDE UNDER A WALL OR YOUR GUN OVERHEATS" },
    } },
    { "BOSSES AND UPGRADES", {
        { PIC_ART, ART_BOSS,          "A BOSS EVERY 4TH WAVE", "THE CORE TAKES THE MOST DAMAGE. IT GETS ANGRIER AS IT WEAKENS" },
        { PIC_NONE, 0,                "EVERY BOSS DROPS CAPSULES", "WHEN IT GETS ANGRIER AND WHEN IT IS DEFEATED" },
        { PIC_NONE, 0,                "AFTER EACH BOSS CHOOSE 1 OF 3 UPGRADES", "THEY LAST FOR THE REST OF THE RUN" },
        { PIC_NONE, 0,                "THE MUSIC BUILDS AS THE DANGER RISES", NULL },
    } },
};
enum { HELP_PAGES = sizeof PAGES / sizeof PAGES[0] };

static const Color HEADING    = { 1.0f, 0.25f, 0.8f, 1.0f };
static const Color LINE1      = { 0.35f, 0.75f, 0.9f, 1.0f };
static const Color LINE2      = { 0.3f, 0.6f, 0.8f, 0.75f };
static const Color HINT_COLOR = { 0.3f, 0.6f, 0.8f, 0.7f };

static void help_enter(App *app)
{
    app->screens.help.page = 0;
}

static void help_update(App *app, float dt)
{
    (void)dt;
    const Input *in = &app->input;
    int turn = (input_pressed(in, ACTION_MENU_RIGHT) ? 1 : 0) - (input_pressed(in, ACTION_MENU_LEFT) ? 1 : 0);
    bool confirm = input_pressed(in, ACTION_CONFIRM) || input_pressed(in, ACTION_FIRE);
    if (confirm && app->screens.help.page < HELP_PAGES - 1) turn = 1;   /* Enter / fire: next page... */
    if (turn != 0) {
        int page = SDL_clamp(app->screens.help.page + turn, 0, HELP_PAGES - 1);
        if (page != app->screens.help.page) {
            app->screens.help.page = page;
            app_ui_sound(app, SFX_MENU_MOVE);
        }
        return;
    }
    if (input_pressed(in, ACTION_BACK) || input_pressed(in, ACTION_MENU) || confirm) {   /* ...and back from the last */
        app_ui_sound(app, SFX_MENU_SELECT);
        state_pop(app);
    }
}

/* Both keys of 'a', "SPACE / Z" (or just one). */
static void keys_text(const Input *in, Action a, char *out, size_t size)
{
    const char *k0 = in->keys[a][0] ? SDL_GetScancodeName(in->keys[a][0]) : "";
    const char *k1 = in->keys[a][1] ? SDL_GetScancodeName(in->keys[a][1]) : "";
    if (k0[0] && k1[0]) snprintf(out, size, "%s / %s", k0, k1);
    else                snprintf(out, size, "%s", k0[0] ? k0 : (k1[0] ? k1 : "-"));
}

/* One row: picture on the left (if any), text beside it. */
static void draw_row(App *app, const HelpRow *row, float y)
{
    Renderer *r = &app->renderer;
    const float pic_x = tune.help_pic_x, text_x = tune.help_text_x;
    if (row->pic == PIC_PICKUP) {
        pickup_draw_icon(r, &app->art, (PickupType)row->id, vec2(pic_x, y + tune.help_picture_dy), tune.help_pickup_size, tune.help_pickup_scale);
    } else if (row->pic == PIC_ENEMY) {
        /* Its sprite like the other enemies' rows, or its vector shape (vector graphics). */
        const Texture *tex = art_get(&app->art, enemy_art((EnemyType)row->id));
        if (tex != NULL) {
            float aspect = (float)tex->width / (float)tex->height;
            float w = aspect >= 1.0f ? tune.help_picture_box : tune.help_picture_box * aspect, h = aspect >= 1.0f ? tune.help_picture_box / aspect : tune.help_picture_box;
            renderer_sprite(r, tex, vec2(pic_x, y + tune.help_picture_dy), w, h, 0.0f, (Color){ 1.3f, 1.3f, 1.3f, 1.0f });
        } else {
            formation_draw_icon(r, (EnemyType)row->id, vec2(pic_x, y + tune.help_picture_dy), row->id == ENEMY_ELITE ? tune.help_elite_icon_scale : tune.help_enemy_icon_scale, app->ui_time);
        }
    } else if (row->pic == PIC_ART) {
        const Texture *tex = art_get(&app->art, (ArtId)row->id);
        if (tex != NULL) {
            float aspect = (float)tex->width / (float)tex->height;
            float w = aspect >= 1.0f ? tune.help_picture_box : tune.help_picture_box * aspect, h = aspect >= 1.0f ? tune.help_picture_box / aspect : tune.help_picture_box;
            renderer_sprite(r, tex, vec2(pic_x, y + tune.help_picture_dy), w, h, 0.0f, (Color){ 1.3f, 1.3f, 1.3f, 1.0f });
        }
    }
    font_draw_text(r, row->line1, vec2(text_x, y), tune.help_line1_size, FONT_ALIGN_LEFT, LINE1);
    if (row->line2 != NULL) {
        font_draw_text(r, row->line2, vec2(text_x, y + tune.help_line2_dy), tune.help_line2_size, FONT_ALIGN_LEFT, LINE2);
    }
}

static void help_draw(App *app, float alpha)
{
    (void)alpha;
    Renderer *r = &app->renderer;
    const float cx = (float)GAME_WIDTH * 0.5f;
    world_draw_backdrop(r, &app->art, app->ui_ticks, alpha);
    const HelpPage *page = &PAGES[app->screens.help.page];
    font_draw_text(r, page->title, vec2(cx, tune.help_heading_y), tune.help_heading_size, FONT_ALIGN_CENTER, HEADING);

    const float top = tune.help_rows_top, step = tune.help_row_step;
    if (app->screens.help.page == 0) {
        /* The basics, with the player's real keys (they may have rebound them). */
        static char k[4][64];
        keys_text(&app->input, ACTION_MOVE_LEFT, k[0], sizeof k[0]);
        keys_text(&app->input, ACTION_MOVE_RIGHT, k[1], sizeof k[1]);
        keys_text(&app->input, ACTION_FIRE, k[2], sizeof k[2]);
        keys_text(&app->input, ACTION_USE, k[3], sizeof k[3]);
        char slots[160], move[160];   /* room for two of the longest key names */
        char p[64], n[64];
        keys_text(&app->input, ACTION_SLOT_PREV, p, sizeof p);
        keys_text(&app->input, ACTION_SLOT_NEXT, n, sizeof n);
        snprintf(slots, sizeof slots, "CHOOSE SLOT: %s  AND  %s", p, n);
        snprintf(move, sizeof move, "MOVE: %s  AND  %s", k[0], k[1]);
        char fire[96], use[96], pause_text[96], pk[64];
        keys_text(&app->input, ACTION_MENU, pk, sizeof pk);
        snprintf(pause_text, sizeof pause_text, "PAUSE: %s", pk);
        snprintf(fire, sizeof fire, "FIRE: %s", k[2]);
        snprintf(use, sizeof use, "USE A SPECIAL: %s", k[3]);
        const HelpRow rows[] = {
            { PIC_ART, ART_SHIP, "STOP THE INVADERS BEFORE THEY REACH YOU", "SHOOT THEM DOWN WAVE AFTER WAVE. HIDE BEHIND THE NEON WALLS" },
            { PIC_NONE, 0, move, NULL },
            { PIC_NONE, 0, fire, "ONE SHOT PER PRESS. YOU CAN SHOOT DOWN ENEMY SHOTS TOO" },
            { PIC_NONE, 0, use, slots },
            { PIC_NONE, 0, pause_text, "KEYS CAN BE CHANGED IN SETTINGS > CONTROLS" },
        };
        for (int i = 0; i < (int)(sizeof rows / sizeof rows[0]); i++) draw_row(app, &rows[i], top + step * (float)i);
    } else {
        for (int i = 0; i < HELP_ROWS_MAX && page->rows[i].line1 != NULL; i++) {
            draw_row(app, &page->rows[i], top + step * (float)i);
        }
    }

    char footer[64];
    snprintf(footer, sizeof footer, "<  PAGE %d / %d  >", app->screens.help.page + 1, HELP_PAGES);
    font_draw_text(r, footer, vec2(cx, tune.help_footer_y), tune.help_footer_size, FONT_ALIGN_CENTER, LINE1);
    font_draw_text(r, "LEFT / RIGHT: TURN PAGE   ESC: BACK", vec2(cx, tune.help_hint_y), tune.help_hint_size, FONT_ALIGN_CENTER, HINT_COLOR);
}

const StateDef STATE_DEF_HELP = {
    .name    = "help",
    .overlay = false,
    .enter   = help_enter,
    .update  = help_update,
    .draw    = help_draw,
};
