/* =============================================================================
 * ui/menu.c: menu navigation and drawing
 * ============================================================================= */

#include "ui/menu.h"

#include "core/config.h"
#include "core/math.h"
#include "render/font.h"
#include "render/neon.h"

#define REPEAT_DELAY    0.35f   /* hold this long before repeating...     */
#define REPEAT_INTERVAL 0.09f   /* ...then repeat this often               */
#define STICK_THRESHOLD 0.5f    /* how far the stick must be pushed        */
#define ROW_HEIGHT      74.0f
#define TEXT_SIZE       34.0f

/* Directions as small numbers, so "the same as last tick" is one compare. */
enum { DIR_NONE, DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };

static const Color COLOR_ITEM     = { 0.35f, 0.75f, 0.9f, 1.0f };
static const Color COLOR_SELECTED = { 1.0f, 0.3f, 0.85f, 1.0f };
static const Color COLOR_VALUE    = { 0.3f, 0.9f, 1.0f, 1.0f };
static const Color COLOR_BAR_OFF  = { 0.12f, 0.18f, 0.25f, 1.0f };

void menu_init(Menu *m, int count, int selected)
{
    m->count        = count;
    m->selected     = (selected >= 0 && selected < count) ? selected : 0;
    m->held         = DIR_NONE;
    m->repeat_timer = 0.0f;
}

/* Which direction is pushed this tick (vertical wins over horizontal). */
static int read_direction(const Input *in)
{
    if (in->move_y < -STICK_THRESHOLD) return DIR_UP;
    if (in->move_y >  STICK_THRESHOLD) return DIR_DOWN;
    if (in->menu_x < -STICK_THRESHOLD) return DIR_LEFT;    /* fixed menu keys (M10): never rebound */
    if (in->menu_x >  STICK_THRESHOLD) return DIR_RIGHT;
    return DIR_NONE;
}

MenuEvent menu_update(Menu *m, const Input *input, float dt)
{
    if (input_pressed(input, ACTION_BACK) || input_pressed(input, ACTION_MENU)) {
        return MENU_EVENT_BACK;
    }
    if (input_pressed(input, ACTION_CONFIRM) || input_pressed(input, ACTION_FIRE)) {
        return MENU_EVENT_CONFIRM;
    }

    /* A direction "fires" when first pushed, then again every
     * REPEAT_INTERVAL once it has been held for REPEAT_DELAY. */
    int dir = read_direction(input);
    bool fire = false;
    if (dir != m->held) {
        fire = (dir != DIR_NONE);
        m->repeat_timer = REPEAT_DELAY;
    } else if (dir != DIR_NONE) {
        m->repeat_timer -= dt;
        if (m->repeat_timer <= 0.0f) {
            fire = true;
            m->repeat_timer += REPEAT_INTERVAL;
        }
    }
    m->held = dir;
    if (!fire || m->count <= 0) {
        return MENU_EVENT_NONE;
    }

    switch (dir) {
    case DIR_UP:
        /* '+ count' before '%' keeps the result positive: in C, -1 % 5 is -1. */
        m->selected = (m->selected - 1 + m->count) % m->count;
        return MENU_EVENT_MOVED;
    case DIR_DOWN:
        m->selected = (m->selected + 1) % m->count;
        return MENU_EVENT_MOVED;
    case DIR_LEFT:
        return MENU_EVENT_LEFT;
    case DIR_RIGHT:
        return MENU_EVENT_RIGHT;
    default:
        return MENU_EVENT_NONE;
    }
}

/* A row of 'max' small blocks with the first 'lit' bright: a volume bar. */
static void draw_bar(Renderer *r, float right_x, float y, int lit, int max, Color on)
{
    const float block = 22.0f, gap = 8.0f;
    float x = right_x - (float)max * (block + gap) + gap + block * 0.5f;
    for (int i = 0; i < max; i++) {
        Color c = (i < lit) ? color_scale(on, 1.6f) : COLOR_BAR_OFF;
        renderer_rect(r, vec2(x, y), block, TEXT_SIZE, c);
        x += block + gap;
    }
}

void menu_draw(const Menu *m, Renderer *r, const MenuItemView *items, float top_y,
               float width, float time)
{
    const float cx = (float)GAME_WIDTH * 0.5f;

    for (int i = 0; i < m->count; i++) {
        const MenuItemView *item = &items[i];   /* pointer to element i of the caller's array */
        bool  sel = (i == m->selected);
        float row = (m->row_height > 0.0f) ? m->row_height : ROW_HEIGHT;
        float y   = top_y + (float)i * row;
        Color c   = sel ? COLOR_SELECTED : COLOR_ITEM;

        bool has_value = (item->value != NULL || item->bar_max > 0);
        if (width > 0.0f && has_value) {
            float left = cx - width * 0.5f, right = cx + width * 0.5f;
            font_draw_text(r, item->label, vec2(left, y), TEXT_SIZE, FONT_ALIGN_LEFT, c);
            if (item->bar_max > 0) {
                draw_bar(r, right, y + TEXT_SIZE * 0.5f, item->bar, item->bar_max, COLOR_VALUE);
            } else {
                font_draw_text(r, item->value, vec2(right, y), TEXT_SIZE, FONT_ALIGN_RIGHT,
                               sel ? COLOR_VALUE : COLOR_ITEM);
            }
        } else {
            font_draw_text(r, item->label, vec2(cx, y), TEXT_SIZE, FONT_ALIGN_CENTER, c);
        }

        if (sel) {
            /* Pulsing chevrons either side of the selected row. */
            float half = (width > 0.0f && has_value)
                       ? width * 0.5f
                       : font_text_width(item->label, TEXT_SIZE) * 0.5f;
            float pulse = 10.0f + 6.0f * SDL_sinf(time * 6.0f);
            float ym = y + TEXT_SIZE * 0.5f;
            float lx = cx - half - 30.0f - pulse, rx = cx + half + 30.0f + pulse;
            neon_line(r, vec2(lx - 14.0f, ym - 14.0f), vec2(lx, ym), 3.0f, COLOR_SELECTED);
            neon_line(r, vec2(lx - 14.0f, ym + 14.0f), vec2(lx, ym), 3.0f, COLOR_SELECTED);
            neon_line(r, vec2(rx + 14.0f, ym - 14.0f), vec2(rx, ym), 3.0f, COLOR_SELECTED);
            neon_line(r, vec2(rx + 14.0f, ym + 14.0f), vec2(rx, ym), 3.0f, COLOR_SELECTED);
        }
    }
}
