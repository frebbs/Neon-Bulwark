/* =============================================================================
 * audio/audio.h: a small software mixer on top of an SDL audio stream
 *
 * The sound card asks for audio continuously, from its OWN THREAD (a second
 * line of execution running at the same time as the game loop). SDL calls
 * our callback whenever it needs more samples; the callback MIXES (adds up)
 * every sound that's currently playing into a buffer and hands it over.
 *
 * Because two threads touch the same Voice array (the game starts sounds,
 * the audio thread advances them), every change from the game side happens
 * while holding the stream's LOCK. A lock (mutex) lets only one thread in at
 * a time, so the audio thread never sees a half-written Voice.
 *
 * If no audio device is available, audio_init returns false and the game
 * simply stays silent: audio_play does nothing on a NULL stream.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>
#include "audio/sfx.h"

enum {
    AUDIO_SAMPLE_RATE = 48000,
    AUDIO_CHANNELS    = 2,      /* stereo: samples are stored L, R, L, R... */
    AUDIO_MAX_VOICES  = 24,     /* sounds that can play at once */
    AUDIO_MIX_FRAMES  = 1024,   /* frames mixed per chunk (1 frame = L + R) */
};

/* A generated sound: mono samples, -1..1. */
typedef struct Sound {
    float *samples;   /* OWNED heap buffer (from sfx_generate), freed in audio_shutdown */
    int    count;
} Sound;

/* One playing sound. */
typedef struct Voice {
    const Sound *sound;   /* BORROWED: points into Audio.sounds[] */
    int          pos;     /* next sample to play */
    float        gain_l, gain_r;
    bool         active;
} Voice;

typedef struct Audio {
    SDL_AudioStream *stream;              /* OWNED; NULL when audio is unavailable */
    Sound            sounds[SFX_COUNT];   /* indexed by SfxId */
    Voice            voices[AUDIO_MAX_VOICES];
    float            master_volume;
    /* Scratch space for the audio thread. It lives in the struct, so the
     * callback never needs malloc (which can be slow and is best avoided
     * on the audio thread). */
    float            mix_buffer[AUDIO_MIX_FRAMES * AUDIO_CHANNELS];
} Audio;

/* Generates all sounds and opens the default playback device. Returns false
 * if there's no audio (not fatal). Call after SDL_Init(SDL_INIT_AUDIO). */
bool audio_init(Audio *a);
void audio_shutdown(Audio *a);

/* Starts a sound. 'volume' 0..1, 'pan' -1 (left) .. +1 (right). If all
 * voices are busy, the one that has played longest is replaced. */
void audio_play(Audio *a, SfxId id, float volume, float pan);
