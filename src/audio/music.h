/* =============================================================================
 * audio/music.h: music tracks decoded from Ogg Vorbis files
 *
 * A music track is decoded ONCE at start-up into memory: 16-bit stereo
 * samples, L R L R ... (a "frame" is one L + R pair). 30 s at 48 kHz is
 * 30 * 48000 * 2 channels * 2 bytes = about 5.5 MiB, so whole-track
 * decoding is simple and cheap enough. The mixer (audio.c) then plays it
 * in a loop.
 *
 * 16-bit integers instead of floats halve the memory. The mixer converts
 * each sample to a float (-1..1) as it plays: sample / 32768.
 *
 * Ownership: whoever calls music_load() OWNS the sample buffer and must
 * call music_free(). The Audio module owns its tracks and frees them only
 * after the audio thread has stopped.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>

typedef struct Music {
    Sint16 *frames;        /* OWNED: frame_count * 2 samples (interleaved stereo) */
    int     frame_count;
} Music;

/* Loads and decodes an .ogg file, 'path' relative to the executable's
 * folder. It must be 48 kHz; mono files are turned into stereo. On failure
 * it logs, leaves 'out' empty and returns false (the game plays silently). */
bool music_load(Music *out, const char *path);

/* Frees the samples. Safe on an empty Music. */
void music_free(Music *m);
