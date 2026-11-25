/* =============================================================================
 * tests/test_audio.c: checks the sound synthesiser (no sound device needed)
 *
 * Every sound must generate, have a sensible length, contain no NaN or
 * infinite values (which would make the speakers pop), stay within -1..1,
 * and not be silent.
 * ============================================================================= */

#include <stdio.h>
#include <SDL3/SDL.h>
#include "audio/sfx.h"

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

    if (g_failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d check(s) FAILED.\n", g_failures);
    return 1;
}
