/* =============================================================================
 * ui/toast.h: the "ACHIEVEMENT UNLOCKED" popup
 *
 * A neon panel slides down from the top centre, stays for a few seconds and
 * slides back up. If several achievements unlock at once they QUEUE: the
 * next one appears when the current one has gone.
 *
 * The toast is drawn above every screen (title, play, pause...), so the
 * App updates and draws it itself, after the state stack.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "render/renderer.h"

enum {
    TOAST_QUEUE_MAX = 8,
    TOAST_TEXT_LEN  = 32,
};

typedef struct Toast {
    /* The queue: texts[0] is the one showing (when count > 0). The names are
     * COPIED in, so the toast never depends on someone else's string. */
    char  texts[TOAST_QUEUE_MAX][TOAST_TEXT_LEN];
    int   count;
    float time;   /* seconds the front toast has been showing */
} Toast;

void toast_init(Toast *t);

/* Queues a toast with 'name' as its big line. False if the queue is full. */
bool toast_push(Toast *t, const char *name);

/* Advances the animation. Returns true on the tick a toast STARTS showing
 * (the moment to play the jingle). */
bool toast_update(Toast *t, float dt);

/* Draws the front toast, if any. 'ui_time' (seconds) drives the glow pulse. */
void toast_draw(const Toast *t, Renderer *r, float ui_time);
