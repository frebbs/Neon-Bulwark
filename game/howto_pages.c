/* =============================================================================
 * game/howto_pages.c: the words and pictures of HOW TO PLAY
 *
 * The screen itself is the engine's (states/howto.c); the pages are the
 * game's. Each row is a sprite (the same one the game draws), a name in its
 * own colour and a line about it; a row with ART_COUNT for its sprite is a
 * "key and what it does" row. The words may only use the characters the
 * vector font has (A-Z 0-9 - + . : ! < > / % and space): a test checks that.
 * The numbers in the words (points, seconds) are the ones in data/tuning.cfg
 * when the page was written: a retune means a look at this file.
 * ============================================================================= */

#include "states/howto.h"

#include "game/art.h"

/* The colours used below. A #define of a brace list, so each can sit inside
 * the table's initialisers (a 'static const Color' variable could not: C
 * wants constants there, and a variable is not one). */
#define WHITE   { 1.0f, 1.0f, 1.0f, 1.0f }
#define BRIGHT  { 1.3f, 1.3f, 1.3f, 1.0f }   /* sprites a little brighter than drawn in play, as the page always showed them */
#define CYAN    { 0.3f, 0.9f, 1.0f, 1.0f }
#define PINK    { 1.0f, 0.25f, 0.8f, 1.0f }
#define GOLD    { 1.0f, 0.85f, 0.3f, 1.0f }
#define GREEN   { 0.4f, 1.0f, 0.45f, 1.0f }
#define ORANGE  { 1.0f, 0.6f, 0.15f, 1.0f }
#define VIOLET  { 0.8f, 0.55f, 1.0f, 1.0f }
#define KEY(name, text)            { ART_COUNT, WHITE, GOLD, false, (name), (text) }
#define ROW(art, colour, name, text) { (art), BRIGHT, colour, false, (name), (text) }

/* 'static const': one table, built into the program, never changed. */
static const HowtoPage PAGES[] = {
    { "THE BASICS", "STOP THE INVADERS BEFORE THEY REACH YOU", CYAN, 7, {
        KEY("ARROWS / A D", "MOVE THE SHIP"),
        KEY("SPACE OR Z", "FIRE. ONE SHOT PER PRESS. YOU CAN SHOOT DOWN ENEMY SHOTS TOO"),
        KEY("SHIFT OR X", "USE THE SPECIAL IN THE CHOSEN SLOT"),
        KEY("Q AND E", "CHOOSE A SLOT"),
        KEY("ESC", "PAUSE"),
        KEY("THE WALLS", "HIDE BEHIND THE NEON WALLS. SHOTS WEAR THEM DOWN"),
        KEY("SETTINGS", "CONTROLS CHANGES THE KEYS. A GAMEPAD WORKS TOO"),
    } },
    { "ENEMIES", "WAVE AFTER WAVE", GREEN, 6, {
        ROW(ART_RAY,       GREEN,  "RAY 10  HEX 20  SHARD 30", "THE MARCHING FORMATION. IF IT REACHES YOU A LIFE IS LOST"),
        ROW(ART_DIVER,     CYAN,   "DIVER 25", "PEELS OFF AND SWOOPS AT YOU DROPPING BOMBS. SHOOT THE BOMBS"),
        ROW(ART_SHIELDED,  VIOLET, "SHIELDED 40", "TAKES THREE HITS"),
        ROW(ART_SPLITTER,  PINK,   "SPLITTER 30", "BREAKS INTO TWO SPLITLINGS THAT BLAST THE GROUND"),
        ROW(ART_GUNNER,    GOLD,   "GUNNER 35", "FIRES AIMED SHOTS AND SPREADS"),
        ROW(ART_SPLITLING, ORANGE, "WATCH THE ORANGE MARKS ON THE GROUND", "THEY SHOW EXACTLY WHERE A BOMB OR SPLITLING WILL BLAST"),
    } },
    { "MORE ENEMIES", "FROM THE LATER WAVES", ORANGE, 5, {
        ROW(ART_ESCORT,     CYAN,   "ESCORT 30", "FLIES BESIDE A DIVER AND FIRES ONCE ON THE WAY DOWN"),
        ROW(ART_TELEPORTER, PINK,   "TELEPORTER 40", "BLINKS TO AN EMPTY PLACE. A GHOST RING SHOWS WHERE"),
        ROW(ART_KAMIKAZE,   ORANGE, "KAMIKAZE 35", "SHAKES THEN RAMS THE GROUND. THE ORANGE MARK SHOWS WHERE"),
        { ART_ELITE, BRIGHT, GOLD, true, "ELITE 300", "TEN HITS. AIMED BURSTS WHEN ITS CORE GLOWS. ALWAYS DROPS A CAPSULE" },
        ROW(ART_DIVER,      GREEN,  "DIVERS ESCORTS AND KAMIKAZES SCORE DOUBLE", "WHEN YOU SHOOT THEM IN FLIGHT"),
    } },
    { "WEAPON POWER-UPS", "DESTROYED ENEMIES SOMETIMES DROP A CAPSULE. FLY INTO IT", CYAN, 5, {
        ROW(ART_PU_RAPID,  CYAN,  "RAPID FIRE", "HOLD FIRE TO KEEP SHOOTING"),
        ROW(ART_PU_SPREAD, PINK,  "SPREAD SHOT", "A FAN OF 3 THEN 5 SHOTS"),
        ROW(ART_PU_LASER,  GOLD,  "PIERCING LASER", "GOES THROUGH SEVERAL ENEMIES AND ENEMY SHOTS"),
        KEY("12 SECONDS", "HOW LONG A WEAPON LASTS. LOSING A LIFE LOSES IT"),
        KEY("LEVEL UP", "CATCH THE SAME WEAPON AGAIN TO LEVEL IT UP TO 3"),
    } },
    { "SPECIALS", "THEY GO INTO THE SLOTS AT THE BOTTOM RIGHT. USE ONE WHEN YOU WANT", VIOLET, 6, {
        ROW(ART_PU_SHIELD, CYAN,   "SHIELD", "TAKES ONE HIT FOR YOU"),
        ROW(ART_PU_DRONES, GREEN,  "DRONES", "TWO HELPERS THAT FIRE BESIDE YOU FOR 15 SECONDS"),
        ROW(ART_PU_BOMB,   ORANGE, "SMART BOMB", "CLEARS EVERY ENEMY SHOT AND HITS EVERY ENEMY ONCE"),
        ROW(ART_PU_SLOWMO, VIOLET, "SLOW-MO", "ENEMIES AND THEIR SHOTS SLOW DOWN FOR 6 SECONDS"),
        ROW(ART_PU_REPAIR, GOLD,   "REPAIR", "REBUILDS THE WALLS"),
        KEY("KEPT", "STORED SPECIALS SURVIVE LOSING A LIFE"),
    } },
    { "BONUSES", "MORE POINTS AND MORE LIVES", GOLD, 6, {
        KEY("COMBO", "QUICK KILLS RAISE A MULTIPLIER UP TO X8. A PAUSE BREAKS IT"),
        ROW(ART_PU_MEDAL, GOLD,   "MEDALS", "EACH ONE CAUGHT IN A ROW IS WORTH 100 MORE. MISS ONE AND IT RESETS"),
        ROW(ART_CARRIER,  PINK,   "BONUS CARRIER", "SHOOT IT TWICE FOR 500 POINTS AND A CAPSULE"),
        ROW(ART_PU_ONEUP, GREEN,  "EXTRA LIVES", "AT 20000 POINTS AND EVERY 50000. THE RARE 1 CAPSULE TOO"),
        KEY("FLYING IN", "ENEMIES SHOT ON THEIR WAY INTO FORMATION SCORE DOUBLE"),
        KEY("BONUS STAGE", "AFTER EVERY BOSS. NOTHING SHOOTS BACK. 1000 PER WHOLE FLIGHT"),
    } },
    { "WAVE EVENTS", "FROM WAVE 13 SOMETHING MAY HAPPEN MID-WAVE. A WARNING COMES FIRST", ORANGE, 3, {
        ROW(ART_METEOR_BIG,  ORANGE, "METEOR SHOWER", "ROCKS FALL. SHOOT THEM FOR POINTS OR GET CLEAR. MARKS SHOW WHERE"),
        ROW(ART_ICON_COSMOS, CYAN,   "EMP", "EVERY ENEMY FREEZES AND SHIELDS DROP. BUT YOUR WEAPON GOES TOO"),
        ROW(ART_ICON_COSMOS, GOLD,   "SOLAR FLARE", "BURNS SOME ENEMIES. HIDE UNDER A WALL OR YOUR GUN OVERHEATS"),
    } },
    { "BOSSES AND UPGRADES", "A BOSS EVERY 4TH WAVE", PINK, 4, {
        ROW(ART_BOSS,      PINK,   "THE CORE TAKES THE MOST DAMAGE", "A BOSS GETS ANGRIER AS IT WEAKENS"),
        ROW(ART_PU_RAPID,  CYAN,   "EVERY BOSS DROPS CAPSULES", "WHEN IT GETS ANGRIER AND WHEN IT IS DEFEATED"),
        KEY("UPGRADES", "AFTER EACH BOSS CHOOSE 1 OF 3. THEY LAST FOR THE REST OF THE RUN"),
        KEY("THE MUSIC", "IT BUILDS AS THE DANGER RISES"),
    } },
};

const HowtoPage *game_howto_pages(int *count)
{
    *count = (int)(sizeof PAGES / sizeof PAGES[0]);   /* bytes of the table / bytes of one page */
    return PAGES;   /* the array's name turns into a pointer to its first page */
}
