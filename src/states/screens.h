/* =============================================================================
 * states/screens.h: each screen's own data (M13 stage 0, TD-019)
 *
 * Every screen (state) keeps a little data of its own between ticks: its
 * menu and selection, a scroll position, a page number... Before M13 these
 * were loose fields in App (title_menu, controls_slot, demo_time...). Now
 * each screen has ONE struct here, and App holds them all in one 'Screens'
 * struct (app->screens.title, app->screens.scores...). A screen only
 * touches its own struct, which makes it clear what belongs to whom.
 *
 * Ownership: all of these are plain values embedded in App, so they live
 * exactly as long as App does and need no clean-up. They keep their values
 * when a screen is covered and uncovered (a menu remembers its selection).
 * The one thing that holds pointers, the demo's Input, only BORROWS gamepads
 * and has none (it's zeroed), so it never needs input_shutdown.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "ui/menu.h"
#include "input/input.h"
#include "game/demo_bot.h"
#include "game/mode.h"
#include "game/difficulty.h"
#include "systems/scores.h"   /* SCORES_INITIALS */

typedef struct TitleScreen {
    Menu  menu;
    float idle;               /* seconds with no input (attract mode after TITLE_IDLE_SECONDS) */
} TitleScreen;

typedef struct LaunchScreen     { Menu menu; } LaunchScreen;      /* M12: mode, difficulty, ship, start */
typedef struct PauseScreen      { Menu menu; } PauseScreen;
typedef struct SettingsScreen   { Menu menu; } SettingsScreen;
typedef struct AccessScreen     { Menu menu; } AccessScreen;      /* M10: accessibility options */
typedef struct HelpScreen       { int page; } HelpScreen;         /* M10: the how-to-play page shown */

typedef struct AchievementsScreen {
    Menu menu;
    int  scroll;              /* first row shown */
    bool show_stats;          /* M10: showing the STATS page instead */
} AchievementsScreen;

typedef struct ControlsScreen {   /* M10: key rebinding */
    Menu menu;
    int  slot;                /* which of the two key slots is selected */
    bool listening;           /* waiting for the new key */
    bool pad;                 /* showing the gamepad bindings (else the keyboard) */
} ControlsScreen;

typedef struct DemoScreen {       /* M10: attract mode */
    float   time;             /* seconds the current demo has run */
    int     count;            /* demos shown so far (picks the next one's seed) */
    DemoBot bot;
    Input   input;            /* the bot's "controller" (zeroed: owns nothing) */
} DemoScreen;

typedef struct PlayScreen {       /* M13 */
    bool score_checked;       /* this game over has been looked at for the tables */
} PlayScreen;

typedef struct ScoresScreen {     /* M13: the high-score tables */
    GameMode   mode;          /* the table shown */
    Difficulty difficulty;
    int        highlight;     /* row to light up (a new entry), -1 = none */
    bool       after_game;    /* opened after a game over: back returns to it */
} ScoresScreen;

typedef struct NameEntryScreen {  /* M13: typing initials for a new high score */
    char  initials[SCORES_INITIALS + 1];   /* + 1 for the '\0' that ends a C string */
    int   cursor;             /* which letter is being chosen (0 .. SCORES_INITIALS-1) */
    int   rank;               /* the place the score will take (0 = first) */
    float time;               /* seconds open (blinking cursor) */
    float hold;               /* seconds UP or DOWN has been held (key repeat) */
} NameEntryScreen;

typedef struct Screens {
    TitleScreen        title;
    LaunchScreen       launch;
    PlayScreen         play;
    PauseScreen        pause;
    SettingsScreen     settings;
    AchievementsScreen achievements;
    ControlsScreen     controls;
    HelpScreen         help;
    AccessScreen       access;
    DemoScreen         demo;
    ScoresScreen       scores;
    NameEntryScreen    name_entry;
} Screens;
