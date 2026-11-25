/* =============================================================================
 * audio/audio.c: sound generation at start-up and the mixing callback
 * ============================================================================= */

#include "audio/audio.h"

#include <string.h>   /* memset */

/* ---------------------------------------------------------------------------
 * Audio thread
 * --------------------------------------------------------------------------- */

/* Adds every active voice into 'out' ('frames' stereo frames). Runs on the
 * audio thread, with the stream locked by SDL. */
static void mix(Audio *a, float *out, int frames)
{
    memset(out, 0, (size_t)frames * AUDIO_CHANNELS * sizeof *out);

    for (int v = 0; v < AUDIO_MAX_VOICES; v++) {
        Voice *voice = &a->voices[v];
        if (!voice->active) continue;

        const Sound *s = voice->sound;
        /* How many samples this voice can give: the rest of the buffer,
         * or what's left of the sound, whichever is smaller. */
        int n = SDL_min(frames, s->count - voice->pos);
        const float *src = s->samples + voice->pos;   /* pointer arithmetic: skip 'pos' floats */
        for (int i = 0; i < n; i++) {
            out[i * 2 + 0] += src[i] * voice->gain_l;
            out[i * 2 + 1] += src[i] * voice->gain_r;
        }
        voice->pos += n;
        if (voice->pos >= s->count) {
            voice->active = false;   /* finished: the slot is free again */
        }
    }

    /* Master volume, then a gentle "soft clip" so many loud sounds at once
     * get squashed smoothly instead of crackling. */
    for (int i = 0; i < frames * AUDIO_CHANNELS; i++) {
        float x = SDL_clamp(out[i] * a->master_volume, -1.0f, 1.0f);
        out[i] = x * (1.5f - 0.5f * x * x);
    }
}

/* SDL calls this from the audio thread when the stream needs more data.
 * 'additional_amount' is how many BYTES it wants right now. 'SDLCALL' makes
 * sure the function uses the calling convention SDL expects. */
static void SDLCALL audio_callback(void *userdata, SDL_AudioStream *stream,
                                   int additional_amount, int total_amount)
{
    (void)total_amount;   /* unused; the cast to void silences the warning */

    /* 'userdata' is the Audio pointer we gave SDL when opening the stream.
     * SDL stores it as 'void *' and hands it back; we cast it back. */
    Audio *a = userdata;

    const int frame_bytes = (int)(AUDIO_CHANNELS * sizeof(float));
    int frames_needed = additional_amount / frame_bytes;
    while (frames_needed > 0) {
        int frames = SDL_min(frames_needed, AUDIO_MIX_FRAMES);
        mix(a, a->mix_buffer, frames);
        SDL_PutAudioStreamData(stream, a->mix_buffer, frames * frame_bytes);
        frames_needed -= frames;
    }
}

/* ---------------------------------------------------------------------------
 * Game thread
 * --------------------------------------------------------------------------- */

bool audio_init(Audio *a)
{
    memset(a, 0, sizeof *a);
    a->master_volume = 0.6f;

    /* 1. Generate every sound (heap memory, start-up only). */
    for (int i = 0; i < SFX_COUNT; i++) {
        if (!sfx_generate((SfxId)i, AUDIO_SAMPLE_RATE, &a->sounds[i].samples, &a->sounds[i].count)) {
            SDL_Log("Generating sound %d failed", i);
            audio_shutdown(a);
            return false;
        }
    }

    /* 2. Open the default output device with our format. SDL converts to
     *    whatever the hardware really uses. The device starts PAUSED. */
    SDL_AudioSpec spec = {
        .format   = SDL_AUDIO_F32,
        .channels = AUDIO_CHANNELS,
        .freq     = AUDIO_SAMPLE_RATE,
    };
    a->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audio_callback, a);
    if (a->stream == NULL) {
        SDL_Log("No audio (game continues silently): %s", SDL_GetError());
        audio_shutdown(a);
        return false;
    }
    SDL_ResumeAudioStreamDevice(a->stream);
    return true;
}

void audio_shutdown(Audio *a)
{
    /* Close the stream FIRST: that stops the audio thread calling us, so
     * it can't be reading a sound while we free it below. */
    if (a->stream != NULL) {
        SDL_DestroyAudioStream(a->stream);
        a->stream = NULL;
    }
    for (int i = 0; i < SFX_COUNT; i++) {
        SDL_free(a->sounds[i].samples);   /* SDL_free(NULL) is allowed and does nothing */
        a->sounds[i].samples = NULL;
        a->sounds[i].count   = 0;
    }
}

void audio_play(Audio *a, SfxId id, float volume, float pan)
{
    if (a->stream == NULL || id < 0 || id >= SFX_COUNT) {
        return;
    }

    /* Equal-power panning: as the sound moves right, the left gain follows
     * a cosine and the right a sine, so it sounds equally loud everywhere.
     * Pan is scaled by 0.6 so nothing is ever completely in one ear. */
    float p     = SDL_clamp(pan, -1.0f, 1.0f) * 0.6f;
    float angle = (p + 1.0f) * (SDL_PI_F * 0.25f);   /* 0 .. pi/2 */
    float gain_l = SDL_cosf(angle) * volume;
    float gain_r = SDL_sinf(angle) * volume;

    /* Lock: from here until the unlock, the audio thread can't run the
     * callback, so it can never see a Voice we're half-way through writing. */
    SDL_LockAudioStream(a->stream);

    /* Find a free voice, remembering the one that has played the longest
     * in case all are busy ("voice stealing"). */
    Voice *chosen = NULL;
    Voice *oldest = &a->voices[0];
    for (int v = 0; v < AUDIO_MAX_VOICES; v++) {
        Voice *voice = &a->voices[v];
        if (!voice->active) {
            chosen = voice;
            break;
        }
        if (voice->pos > oldest->pos) {
            oldest = voice;
        }
    }
    if (chosen == NULL) {
        chosen = oldest;
    }
    chosen->sound  = &a->sounds[id];
    chosen->pos    = 0;
    chosen->gain_l = gain_l;
    chosen->gain_r = gain_r;
    chosen->active = true;

    SDL_UnlockAudioStream(a->stream);
}
