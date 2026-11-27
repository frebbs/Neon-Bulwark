/* =============================================================================
 * tests/test_audio.c: checks the sound synthesiser (no sound device needed)
 *
 * Every sound must generate, have a sensible length, contain no NaN or
 * infinite values (which would make the speakers pop), stay within -1..1,
 * and not be silent.
 *
 * Music: a missing file must fail cleanly (empty Music, no leak), and the
 * shipped loops must decode to a sensible length of valid 48 kHz audio.
 * ============================================================================= */

#include <stdio.h>
#include <SDL3/SDL.h>
#include "audio/sfx.h"
#include "audio/music.h"
#include "audio/wav.h"
#include "audio/audio.h"
#include "test_common.h"
#include "game/tuning.h"   /* tune.*: the tuned numbers */

/* M14 review: a smart bomb starts dozens of explosions in one tick. At most
 * AUDIO_SAME_START copies of one sound may start together, and an
 * IMPORTANT sound (the bomb's boom) is never the one stolen. No device is
 * needed: a plain SDL audio stream stands in for it. */
static void test_mixer_priority(void)
{
    static Audio a;   /* big (every sound set): static, not on the stack */
    SDL_memset(&a, 0, sizeof a);
    const SDL_AudioSpec spec = { SDL_AUDIO_F32, 2, AUDIO_SAMPLE_RATE };
    a.stream = SDL_CreateAudioStream(&spec, &spec);
    CHECK(a.stream != NULL);
    if (a.stream == NULL) return;
    for (int id = 0; id < SFX_COUNT; id++) {
        Sound *s = &a.sound_sets[AUDIO_SFX_SET_RETRO][id];
        CHECK(sfx_generate((SfxId)id, AUDIO_SAMPLE_RATE, &s->samples, &s->count));
    }
    const Sound *bomb    = &a.sound_sets[AUDIO_SFX_SET_RETRO][SFX_SMART_BOMB];
    const Sound *explode = &a.sound_sets[AUDIO_SFX_SET_RETRO][SFX_ENEMY_EXPLODE];

    audio_play(&a, SFX_SMART_BOMB, 1.0f, 0.0f);
    for (int k = 0; k < 60; k++) audio_play(&a, SFX_ENEMY_EXPLODE, 1.0f, 0.0f);
    int explosions = 0, bombs = 0;
    for (int v = 0; v < AUDIO_MAX_VOICES; v++) {
        if (!a.voices[v].active) continue;
        explosions += a.voices[v].sound == explode;
        bombs      += a.voices[v].sound == bomb;
    }
    CHECK(explosions == AUDIO_SAME_START && bombs == 1);

    /* A full mixer of ordinary sounds steals from them, never the bomb. */
    for (int k = 0; k < AUDIO_MAX_VOICES * 3; k++) {
        SfxId id = (SfxId)(k % SFX_COUNT);
        if (!sfx_important(id)) audio_play(&a, id, 1.0f, 0.0f);
    }
    bombs = 0;
    for (int v = 0; v < AUDIO_MAX_VOICES; v++) bombs += a.voices[v].active && a.voices[v].sound == bomb;
    CHECK(bombs == 1);

    SDL_DestroyAudioStream(a.stream);
    for (int id = 0; id < SFX_COUNT; id++) SDL_free(a.sound_sets[AUDIO_SFX_SET_RETRO][id].samples);
}

int main(void)
{
    printf("test_audio\n");
    const int rate = 48000;

    for (int id = 0; id < SFX_COUNT; id++) {
        float *samples = NULL;
        int    count   = 0;
        bool ok = sfx_generate((SfxId)id, rate, &samples, &count);
        CHECK(ok);
        if (!ok) continue;

        CHECK(count > rate / 100);    /* longer than 10 ms */
        CHECK(count <= rate * 3);     /* shorter than 3 s  */

        float peak = 0.0f;
        bool  finite = true;
        for (int i = 0; i < count; i++) {
            /* NaN is the only value not equal to itself. */
            if (samples[i] != samples[i] || SDL_fabsf(samples[i]) > 1.0f) {
                finite = false;
            }
            peak = SDL_max(peak, SDL_fabsf(samples[i]));
        }
        CHECK(finite);
        CHECK(peak > 0.02f);          /* audible */
        printf("  sound %d: %5d samples, peak %.2f\n", id, count, (double)peak);

        SDL_free(samples);            /* we own the buffer: free it, or ASan reports a leak */
    }

    /* Music: missing file -> false, and the Music stays empty. */
    Music missing;
    CHECK(!music_load(&missing, "assets/music/does_not_exist.ogg"));
    CHECK(missing.frames == NULL && missing.frame_count == 0);
    music_free(&missing);   /* must be safe on an empty Music */

    /* Music: the real loops (copied next to the test by the build). */
    static const char *const LOOPS[] = {
        "assets/music/dark_120.ogg", "assets/music/dark_128.ogg", "assets/music/dark_136.ogg",
    };
    for (size_t i = 0; i < sizeof LOOPS / sizeof LOOPS[0]; i++) {
        Music m;
        bool ok = music_load(&m, LOOPS[i]);
        CHECK(ok);
        if (!ok) continue;
        CHECK(m.frame_count > rate * 10);   /* longer than 10 s */
        CHECK(m.frame_count < rate * 120);  /* shorter than 2 min */
        int peak = 0;
        for (int s = 0; s < m.frame_count * 2; s++) {
            peak = SDL_max(peak, SDL_abs(m.frames[s]));
        }
        CHECK(peak > 3000);                 /* not silent */
        printf("  %s: %d frames, peak %d\n", LOOPS[i], m.frame_count, peak);
        music_free(&m);
    }

    /* M10 adaptive music. The shipped calm layers are the same length as
     * their full tracks (so both wrap on the same frame). */
    static const char *const CALM[] = {
        "assets/music/dark_120_calm.ogg", "assets/music/dark_128_calm.ogg", "assets/music/dark_136_calm.ogg",
    };
    for (size_t i = 0; i < sizeof CALM / sizeof CALM[0]; i++) {
        Music full, calm;
        bool ok = music_load(&full, LOOPS[i]) && music_load(&calm, CALM[i]);
        CHECK(ok);
        if (ok) {
            CHECK(SDL_abs(full.frame_count - calm.frame_count) <= 1);
            printf("  %s: %d frames (full %d)\n", CALM[i], calm.frame_count, full.frame_count);
        }
        music_free(&full);
        music_free(&calm);
    }

    /* The layer blend, on a hand-built Audio (no device): full track = a
     * constant 300, calm layer = a constant 60 (quiet, so the soft clip stays linear-ish). At intensity 0 the mix is
     * the calm layer (x AUDIO_CALM_GAIN); asked for 1, it glides there in
     * AUDIO_INTENSITY_RISE seconds, steadily, never jumping; back down takes
     * AUDIO_INTENSITY_FALL. */
    {
        static Audio a;   /* static: the struct holds big buffers */
        SDL_memset(&a, 0, sizeof a);
        const int n = 4800;
        a.music[0].frames = SDL_calloc((size_t)n * 2, sizeof(Sint16));
        a.music_calm[0].frames = SDL_calloc((size_t)n * 2, sizeof(Sint16));
        CHECK(a.music[0].frames != NULL && a.music_calm[0].frames != NULL);
        if (a.music[0].frames != NULL && a.music_calm[0].frames != NULL) {
            a.music[0].frame_count = a.music_calm[0].frame_count = n;
            for (int k = 0; k < n * 2; k++) { a.music[0].frames[k] = 300; a.music_calm[0].frames[k] = 60; }
            a.music_current = 0;
            a.music_volume = 32.768f;   /* x 1/32768: the mix is in plain sample units / 1000 */
            a.master_volume = 1.0f;
            a.music_intensity = 0.0f;
            a.music_target = 0.0f;
            float out[2 * 480];
            audio_mix(&a, out, 480);
            /* Soft clip is ~linear this low: out ~= value / 1000 x 1.5 x ... keep it relative. */
            float calm_level = out[0];
            a.music_target = 1.0f;
            float prev = calm_level, biggest_step = 0.0f;
            int frames_to_full = 0;
            for (int c = 0; c < 400 && a.music_intensity < 1.0f; c++) {
                audio_mix(&a, out, 480);
                for (int f = 0; f < 480; f++) {
                    biggest_step = SDL_max(biggest_step, SDL_fabsf(out[f * 2] - prev));
                    prev = out[f * 2];
                }
                frames_to_full += 480;
            }
            float full_level = out[0];
            CHECK(full_level > calm_level * 3.0f);                 /* 300 vs 60 x 1.33 */
            CHECK(SDL_fabsf((float)frames_to_full / (float)AUDIO_SAMPLE_RATE - tune.music_intensity_rise) < 0.02f);
            CHECK(biggest_step < (full_level - calm_level) / 1000.0f);   /* a smooth ramp, no jump */
            a.music_target = 0.0f;
            int frames_to_calm = 0;
            for (int c = 0; c < 1000 && a.music_intensity > 0.0f; c++) {
                audio_mix(&a, out, 480);
                frames_to_calm += 480;
            }
            CHECK(SDL_fabsf((float)frames_to_calm / (float)AUDIO_SAMPLE_RATE - tune.music_intensity_fall) < 0.02f);
            CHECK(SDL_fabsf(out[2 * 479] - calm_level) < 1e-4f);   /* the LAST frame: the glide ended mid-chunk */
            /* The calm layer's gain against the full track, before the soft clip. */
            printf("  music layers: calm %.4f -> full %.4f in %.2f s, back in %.2f s\n", (double)calm_level,
                   (double)full_level, (double)frames_to_full / (double)AUDIO_SAMPLE_RATE, (double)frames_to_calm / (double)AUDIO_SAMPLE_RATE);
        }
        SDL_free(a.music[0].frames);
        SDL_free(a.music_calm[0].frames);
    }

    /* Sample sound effects: a missing WAV fails cleanly (no generated set
     * ships right now: the retro synth won the M4 comparison). */
    {
        float *samples = NULL;
        int    count   = 0;
        CHECK(!wav_load("assets/sfx/a/does_not_exist.wav", rate, 1.0f, &samples, &count));
        CHECK(samples == NULL && count == 0);   /* nothing was set */
    }
    test_mixer_priority();
    return test_finish();
}
