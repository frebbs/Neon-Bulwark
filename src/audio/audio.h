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
#include "audio/music.h"

enum {
    AUDIO_SAMPLE_RATE = 48000,
    AUDIO_CHANNELS    = 2,      /* stereo: samples are stored L, R, L, R... */
    AUDIO_MAX_VOICES  = 24,     /* sounds that can play at once */
    AUDIO_SAME_START  = 3,      /* M14: copies of one sound that may start together...   */
    AUDIO_SAME_WINDOW = 2400,   /* ...within this many samples of each other (50 ms)      */
    AUDIO_MIX_FRAMES  = 1024,   /* frames mixed per chunk (1 frame = L + R) */
    AUDIO_MAX_MUSIC   = 4,      /* music tracks that can be loaded */
    AUDIO_MAX_SFX_SETS = 4,     /* sound sets: 0 = retro synth, 1.. = generated samples */
    AUDIO_SFX_SET_RETRO = 0,
};

/* A sound: mono samples, -1..1. */
typedef struct Sound {
    float *samples;   /* OWNED heap buffer (sfx_generate / wav_load), freed in audio_shutdown;
                         NULL = this set has no version of the sound */
    int    count;
} Sound;

/* One playing sound. */
typedef struct Voice {
    const Sound *sound;   /* BORROWED: points into Audio.sound_sets[][] */
    int          pos;     /* next sample to play */
    Uint64       started; /* when it started (Audio.voice_counter): smaller = older */
    float        gain_l, gain_r;
    bool         active;
    bool         important;   /* M14: not stolen for an ordinary sound (sfx_important) */
} Voice;

typedef struct Audio {
    SDL_AudioStream *stream;              /* OWNED; NULL when audio is unavailable */
    /* SOUND SETS: [set][SfxId]. Set 0 is the synthesiser ("retro"), always
     * complete. Other sets hold generated samples loaded from WAV files; a
     * sound missing from a set falls back to the synth version. A 2D array
     * is one block of memory: row 'set', column 'id'. */
    Sound            sound_sets[AUDIO_MAX_SFX_SETS][SFX_COUNT];
    int              sfx_set;             /* the set audio_play uses */
    Voice            voices[AUDIO_MAX_VOICES];
    Uint64           voice_counter;   /* counts sounds started, to know which voice is oldest */
    float            master_volume;

    /* Music: tracks loaded with audio_load_music, one of them looping.
     * The audio thread reads music_current/music_pos, so they're only
     * changed while holding the stream lock. */
    Music            music[AUDIO_MAX_MUSIC];   /* OWNED sample buffers */
    /* M10 adaptive music: each track may have a CALM layer, the same loop
     * without drums (tools/make_stems.py), played at the same position. The
     * mix is calm x (1 - intensity) + full x intensity. The game sets the
     * TARGET; the audio thread glides 'music_intensity' towards it, so a
     * change never clicks or jumps. */
    Music            music_calm[AUDIO_MAX_MUSIC];   /* OWNED; empty = no calm layer (always full) */
    float            music_intensity;          /* 0 calm .. 1 full, what's playing now (audio thread) */
    float            music_target;             /* where it's heading (set by the game, under the lock) */
    int              music_current;            /* index into music[], -1 = none */
    int              music_pos;                /* next frame to play */
    float            music_volume;
    /* Scratch space for the audio thread. It lives in the struct, so the
     * callback never needs malloc (which can be slow and is best avoided
     * on the audio thread). */
    float            mix_buffer[AUDIO_MIX_FRAMES * AUDIO_CHANNELS];
} Audio;

/* The mixer itself: fills 'out' with 'frames' stereo frames of every playing
 * voice and the music. The audio thread calls it (with the stream locked);
 * it's public so the tests can run it on a hand-built Audio with no device. */
void audio_mix(Audio *a, float *out, int frames);

/* Generates all sounds and opens the default playback device. Returns false
 * if there's no audio (not fatal). Call after SDL_Init(SDL_INIT_AUDIO). */
bool audio_init(Audio *a);
void audio_shutdown(Audio *a);

/* Starts a sound. 'volume' 0..1, 'pan' -1 (left) .. +1 (right). If all
 * voices are busy, the one that has played longest is replaced. */
void audio_play(Audio *a, SfxId id, float volume, float pan);

/* Loads assets/sfx/<dir>/<name>.wav for every SfxId into sound set 'set'
 * (1..AUDIO_MAX_SFX_SETS-1). Start-up only. Returns how many loaded. */
int audio_load_sfx_set(Audio *a, int set, const char *dir);

/* Chooses which sound set audio_play uses (0 = retro synth). */
void audio_set_sfx_set(Audio *a, int set);

/* Loads an .ogg into music slot 'slot' (0..AUDIO_MAX_MUSIC-1). Start-up
 * only (it allocates). Returns false if the file is missing or invalid. */
bool audio_load_music(Audio *a, int slot, const char *path);

/* Sets the master and music volumes (0..1 each, already scaled by the
 * caller). Takes the stream lock, because the audio thread reads them. */
void audio_set_volumes(Audio *a, float master, float music);

/* Starts looping the music in 'slot' from the beginning; -1 stops music.
 * Does nothing if the slot has no music loaded. */
void audio_play_music(Audio *a, int slot);

/* Loads the calm layer for music slot 'slot' (start-up only). It must be
 * the same length as the full track (frames past the shorter one are cut);
 * returns false if missing, invalid or a different rate. */
bool audio_load_music_calm(Audio *a, int slot, const char *path);

/* Sets where the music's intensity should go: 0 = calm layer only, 1 = the
 * full track. The mixer glides there (AUDIO_INTENSITY_RISE / FALL). */
void audio_set_music_intensity(Audio *a, float target);

/* Seconds for a full glide from calm to full (rising) and back (falling):
 * danger arrives quickly, calm returns slowly. */
#define AUDIO_INTENSITY_RISE 1.5f
#define AUDIO_INTENSITY_FALL 4.0f
