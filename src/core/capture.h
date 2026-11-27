/* =============================================================================
 * core/capture.h: frame capture, for the README's screenshots and GIFs
 *
 * Start the game with NEON_CAPTURE=<scene> and, instead of waiting for a
 * player, it sets up that scene (a menu screen, or a game the demo bot plays
 * with infinite lives), records it and quits:
 *
 *   NEON_CAPTURE=list          logs the scene names and quits
 *   NEON_CAPTURE=helix         records the "helix" scene
 *   NEON_CAPTURE_OUT=file.raw  where the frames go (default capture_<scene>.raw)
 *   NEON_CAPTURE_VECTORS=1     vector graphics instead of the sprites
 *   NEON_CAPTURE_AID=1         COLOUR AID on (accessibility)
 *   NEON_CAPTURE_CRT=1         the CRT effect on
 *
 * Time is FIXED while capturing: every rendered frame moves the game on by
 * exactly 1/CAPTURE_FPS of a second, however long the frame took to save.
 * So the recording plays back smoothly, and the same scene gives the same
 * frames every time (fixed seeds, fixed steps).
 *
 * The output is RAW video: frame after frame of 1920 x 1080 pixels, 4 bytes
 * each, no header. That is quick to write and needs no image library;
 * ffmpeg turns it into GIFs and PNGs (the log prints the exact input
 * options, and tools/capture_media.sh does the whole set). About 8 MB per
 * frame: keep the files somewhere temporary.
 *
 * No allocation: the pixels are written straight from the GPU download
 * buffer (renderer_capture_map) to the file.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <SDL3/SDL.h>

struct App;   /* app.h includes this file, so only a forward declaration here */

/* Recorded frames per second of game time. 25, because a GIF stores each
 * frame's delay in hundredths of a second: 1/25 s = 4 exactly (1/30 is not). */
enum { CAPTURE_FPS = 25 };

typedef struct Capture {
    bool          active;     /* NEON_CAPTURE named a scene and it was set up */
    int           scene;      /* index into the scene table */
    int           frame;      /* frames rendered since the scene started */
    int           written;    /* frames saved to 'out' */
    int           waited;     /* frames spent waiting for a bonus stage (wait_bonus) */
    SDL_IOStream *out;        /* OWNED: the raw file; closed by capture_shutdown */
} Capture;

/* True if NEON_CAPTURE is set in the environment. */
bool capture_requested(void);

/* Sets up the scene NEON_CAPTURE names (call at the end of app_init).
 * Quits the game if the name is unknown, "list", or the capture can't start. */
void capture_start(struct App *app);

/* Saves the frame just rendered (after the warm-up) and quits once the scene
 * has been recorded. Call once per rendered frame. */
void capture_frame(struct App *app);

/* Closes the output file. Safe to call when nothing was captured. */
void capture_shutdown(Capture *c);
