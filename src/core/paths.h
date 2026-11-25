/* =============================================================================
 * core/paths.h: building paths to files that ship next to the executable
 *
 * Shaders, sprites, music and data files are loaded from the folder the
 * executable is in (SDL_GetBasePath; see TECH_DEBT TD-005). Every loader
 * used to glue that folder onto its own relative path; this one helper does
 * it safely for all of them:
 *  - SDL_GetBasePath can fail and return NULL. Passing NULL to "%s" is
 *    undefined behaviour, so we fall back to "./" (the current folder).
 *  - The result must fit in the caller's buffer; a path that would be cut
 *    short is an error, not a silently wrong file name.
 * ============================================================================= */
#pragma once

#include <stdbool.h>
#include <stddef.h>   /* size_t */

/* Writes "<folder of the executable>/<relative>" into 'out' (a buffer of
 * 'size' bytes that the CALLER owns, usually a char array on its stack).
 * Returns false (and logs) if it doesn't fit; 'out' is then not usable. */
bool asset_path(char *out, size_t size, const char *relative);
