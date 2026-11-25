/* =============================================================================
 * audio/wav.h: loading a .wav sound effect into mono float samples
 *
 * Generated sound effects are stored as WAV files. SDL reads WAV itself
 * (SDL_LoadWAV) and can convert any sample format, channel count and rate
 * into the one our mixer uses (SDL_ConvertAudioSamples), so no extra
 * library is needed.
 * ============================================================================= */
#pragma once

#include <stdbool.h>

/* Loads 'path' (relative to the executable's folder) as mono 32-bit float
 * samples at 'sample_rate', multiplied by 'gain'. Same ownership contract as
 * sfx_generate(): on success '*out_samples' is a NEW heap buffer the CALLER
 * owns (SDL_free). On failure it logs and returns false, setting nothing. */
bool wav_load(const char *path, int sample_rate, float gain, float **out_samples, int *out_count);
