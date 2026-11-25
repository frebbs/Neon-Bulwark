/* =============================================================================
 * audio/sound_events.h: turns game events into sounds (an event-bus LISTENER)
 *
 * Before M6, the game rules recorded "play this sound" requests themselves.
 * Now they only emit events, and this module decides what each event
 * SOUNDS like. Changing a sound, or making an event silent, never touches
 * gameplay code.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include "core/events.h"
#include "audio/sfx.h"

/* The sound for event 'e', if it has one: writes the sound, its volume
 * (0..1) and its stereo pan (-1 left .. +1 right) and returns true.
 * Pure (no audio device needed), so the tests can check it. */
bool sound_for_event(const GameEvent *e, SfxId *id, float *volume, float *pan);

/* The listener to subscribe to the event bus. 'ctx' must be an Audio *. */
void sound_events_listener(void *ctx, const GameEvent *e);
