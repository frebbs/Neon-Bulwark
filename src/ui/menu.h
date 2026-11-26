/* =============================================================================
 * ui/menu.h: a vertical list menu (title, pause and settings screens)
 *
 * The Menu only knows HOW MANY items there are and which one is selected.
 * What the items mean is up to the screen that owns it: each tick it calls
 * menu_update(), which moves the selection and returns an EVENT ("confirm",
 * "left", "right", "back") for the screen to act on. To draw, the screen
 * passes a list of MenuItemView: the text (and optional value) of each item.
 *
 * Keeping meaning out of the widget lets one small module serve every menu.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "input/input.h"
#include "render/renderer.h"

typedef enum MenuEvent {
    MENU_EVENT_NONE,
    MENU_EVENT_MOVED,     /* selection changed (play a blip) */
    MENU_EVENT_CONFIRM,   /* FIRE / Enter on the selected item */
    MENU_EVENT_LEFT,      /* left on the selected item (decrease a value) */
    MENU_EVENT_RIGHT,     /* right on the selected item (increase a value) */
    MENU_EVENT_BACK,      /* Esc / Backspace / pad B / Start */
} MenuEvent;

typedef struct Menu {
    int   count;          /* number of items */
    int   selected;       /* 0 .. count-1 */
    int   held;           /* direction held last tick (for key repeat), 0 = none */
    float repeat_timer;   /* seconds until a held direction repeats */
    float row_height;     /* spacing of the rows when drawn; 0 = the standard 74 */
} Menu;

/* What one item looks like this frame. 'value' may be NULL (a plain item,
 * drawn centred). If 'bar_max' > 0, a bar of 'bar_max' segments with
 * 'bar' of them lit is drawn instead of the value text. */
typedef struct MenuItemView {
    const char *label;
    const char *value;
    int         bar;
    int         bar_max;
} MenuItemView;

void menu_init(Menu *m, int count, int selected);

/* Reads the menu actions for this tick. Holding up/down/left/right repeats
 * after a short delay, like a keyboard does. */
MenuEvent menu_update(Menu *m, const Input *input, float dt);

/* Draws the items as rows starting at 'top_y', centred on the screen.
 * 'width' > 0 puts labels on the left and values on the right of a row that
 * wide; the selected row is highlighted and pulses with 'time' (seconds). */
void menu_draw(const Menu *m, Renderer *r, const MenuItemView *items, float top_y,
               float width, float time);
