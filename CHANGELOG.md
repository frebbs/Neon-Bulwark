# Changelog

What each version of Neon Bulwark changes, newest first. The versions are the game's own (`project(... VERSION ...)`
in `CMakeLists.txt`); each names the Neon Kit engine it needs (`NEON_GAME_NEEDS_KIT` in `game.cmake`). Releases are
Linux tarballs on the Releases page; versions below 1.0 are alphas.

## 0.2.0 (2026-11-29, alpha): built on Neon Kit 0.24
**For a player:** the game plays exactly as before: the same rules, waves, bosses, sounds, keys and save files (the
replay fingerprint of the rules is unchanged). The README is new, with fresh pictures and clips of the game as it is now.

**For a developer:**
- Needs Neon Kit 0.24 or later (`NEON_GAME_NEEDS_KIT`).
- Code that grew in this game now comes from the engine, and the game's own copies are gone: the run's rules
  (`systems/run.h`: the combo, extra lives, points, the cheat switch), the screen shake (`render/shake.h`), auto-fire
  (`input_autofire`), the hash and easing helpers (`core/hash.h`, `core/math.h`), rings and domes (`render/neon.h`),
  the HUD's large-size helpers and the boss bar (`ui/hud.h`), the special slots (`ui/inventory.h`; `game/storage.c`
  is gone), the walls' cells (`physics/cellwall.h`), the bullet pools (`physics/shots2d.h`), the starfield
  (`render/starfield.h`), homing missiles (`vec2_turn_towards`) and the demo bot's and danger marks' aim
  (`physics/aim2d.h`). ARCHITECTURE.md lists what each is used for.
- Media: `tools/capture_media.sh` is gone. The README's pictures and clips are listed in `docs/media/shots.cfg` and made
  by the engine's `tools/capture_media.py` (on a throwaway profile, `docs/media/profile/`); the files are
  `docs/media/bulwark-<shot>.*`.
- The README follows the engine's README standard (`docs/README_STANDARD.md` in Neon Kit).

## 0.1.0 (2026-11-29, alpha): the first Linux release
The first release: a Linux tarball (`neon-bulwark-0.1.0-linux-x86_64.tar.gz`) made by the engine's release tools, with
the game, its art and music, SDL 3 and the licences. Unpack it and start `./neon-bulwark`; `--check` tests the
computer without playing. Built on Neon Kit 0.20.3. Twenty-four Classic waves and six bosses, Endless and Daily modes,
three ships, four difficulties and forty-eight achievements.
