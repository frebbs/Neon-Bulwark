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

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                  \
        }                                                                  \
    } while (0)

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

    /* Sample sound effects: a missing WAV fails cleanly (no generated set
     * ships right now: the retro synth won the M4 comparison). */
    {
        float *samples = NULL;
        int    count   = 0;
        CHECK(!wav_load("assets/sfx/a/does_not_exist.wav", rate, 1.0f, &samples, &count));
        CHECK(samples == NULL && count == 0);   /* nothing was set */
    }
    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
