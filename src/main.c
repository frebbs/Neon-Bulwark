/* =============================================================================
 * main.c: program entry point for Neon Invaders
 *
 * main() is deliberately tiny. It creates the App, runs it and shuts it
 * down. All the real work lives in modules under src/.
 * ============================================================================= */

#include "core/app.h"

/* SDL_main.h lets SDL adapt the entry point to each platform. On Linux it
 * changes almost nothing, but SDL3 expects it to be included in the file that
 * defines main(). */
#include <SDL3/SDL_main.h>

int main(int argc, char *argv[])
{
    (void)argc;   /* "(void)x" tells the compiler "unused on purpose", */
    (void)argv;   /* which silences the unused-parameter warning.      */

    /* 'app' is a LOCAL variable, so it lives on the stack. Its memory is
     * reserved when main() starts and released automatically when main()
     * returns. We give the other functions its ADDRESS (&app) so they all work
     * on this one App rather than on copies of it. */
    App app;

    if (!app_init(&app, "Neon Invaders")) {
        return 1;   /* a non-zero exit code tells the shell something went wrong */
    }

    app_run(&app);
    app_shutdown(&app);
    return 0;
}
