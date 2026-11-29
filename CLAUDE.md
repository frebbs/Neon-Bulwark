# CLAUDE.md: Neon Bulwark

Guidance for Claude (and anyone else) working in this repository.
**Read HANDOVER.md (private, not in this repo) first** in every new session. It says where we left off.

## The engine
This repository holds the GAME only: `game/` (its code, its `.def` lists and hooks), `data/`, `assets/`, `tests/` and
`tools/`. The engine is **Neon Kit**, its own repository, expected beside this folder as `../neon-kit` (or named with
`-DNEON_KIT_DIR=`); `CMakeLists.txt` here is a few lines that build the engine with this game in it.
- `../neon-kit/docs/MAKING_A_GAME.md`: the guide, with a recipe for every engine feature.
- `../neon-kit/ARCHITECTURE.md`: the contract (what the engine calls in a game) and the optional lists and hooks.
- `../neon-kit/CHANGELOG.md`: what each engine version changed for a game. `game.cmake` names the oldest version this
  game builds with (`NEON_GAME_NEEDS_KIT`, now 0.24); nothing pins a newer one, so the game builds against whatever
  `../neon-kit` has checked out: keep that on its `main`.
- **The engine is not edited from here.** Something Bulwark needs that another game could use is added in `../neon-kit`,
  on a branch there and under that repository's rules; the rest stays in `game/`.
- **The port did not change the rules:** the replay fingerprint (`neon_bulwark_replay`) is the one the game had before. The engine
  checks it too: a change there is not done until this game still builds, passes and gives the same fingerprint.

## Project
(Renamed from "Neon Invaders" on 2026-11-26. The artkit projects `~/projects/neon_invaders*` and the GitLab path keep the old name on purpose.)
An original 80s-style neon-vector space shooter for Linux in **C17 + SDL3** (SDL_GPU on Vulkan), built with CMake on the Neon Kit engine (since 2026-11-28; before that it carried its own copy of that code under `src/`).
The developer uses **CLion** and has **basic C experience**. This project doubles as a way to learn C memory and pointers.

| Document | Purpose |
|---|---|
| [DESIGN.md](DESIGN.md) | The plan: goals, features, milestones (what we intend to build) |
| [ARCHITECTURE.md](ARCHITECTURE.md) | As built: modules, data flow, memory ownership, main loop, rendering |
| HANDOVER.md (private, not in this repo) | Session handover: current state, branch, next steps, open questions |
| [TECH_DEBT.md](TECH_DEBT.md) | Known shortcuts and compromises, with planned fixes |
| [README.md](README.md) | The game's page, laid out by the engine's `docs/README_STANDARD.md`: download, controls, the game, build |
| [CHANGELOG.md](CHANGELOG.md) | What each version changed (the README's "What's new" reads it) |

## Build & run
~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug   # builds the engine (../neon-kit) with this game in it
cmake --build build
./build/kit/bulwark/neon_bulwark          # Esc quits
ctest --test-dir build --output-on-failure   # the game's headless rule tests, the engine's tests built with this game, the size check
cmake --build build --target tidy            # static analysis (.clang-tidy), should print no warnings
cmake --build build --target neon_bulwark_replay && ./build/kit/bulwark/neon_bulwark_replay   # rule fingerprint (see below)
~~~
- Debug builds use **ASan + UBSan**. LeakSanitizer suppresses the GPU driver's one-time `pthread_once` allocations (the engine's `src/core/sanitizer_suppressions.c`). Any other leak report is real and must be fixed.
- Shaders are the engine's: its build compiles them to SPIR-V with `glslc`.
- A change is **done** only when: it builds with **zero warnings** (GCC, and Clang if touched code is non-trivial), **tests pass**, `cmake --build build --target tidy` is clean (it fails on any warning; a deliberate exception gets a NOLINT with its reason), the game runs and exits cleanly under ASan, and the docs are updated (see below). Before a commit, build and test once in a **fresh** build folder: an incremental build once hid a broken file.
- Tests compare against `tune.<name>`, never a copy of a tuned number, so a retune only breaks tests that are about that number. Balance guards (the bot campaign, the demo bot's aim) use averages and some headroom, so random-stream changes don't trip them.
- The game's code is `game/` (the files listed in `game.cmake`, `NEON_GAME_SOURCES`); the engine builds it with its own code into one library shared by the game and `tests/`. Add gameplay-rule tests to the test program for that topic (`tests/test_world.c`, `test_enemies.c`, `test_walls.c`, `test_stages.c`, `test_powerups.c`, `test_bonuses.c`...); the game's shared helpers live in `tests/common.c/.h` (`NEON_GAME_TEST_SOURCES`), `CHECK` in the engine's `tests/test_common.h`; what is the game's own in the systems and achievements is in `tests/test_bulwark.c`. A new test program goes in `NEON_GAME_TESTS` in `game.cmake`. Game logic must stay runnable without a window (no SDL video calls in `world_update`).
- **Pure refactors** (moving code, splitting functions) must not change the game: run `./build/kit/bulwark/neon_bulwark_replay` before and after and `diff` the output (it must be identical). A real rule change is allowed to change it.
- Screenshots for verification: `spectacle -b -n -a -o <file>` (active window only). The author has several monitors, so don't capture full screen.

## Code conventions
- **Comment for a learner.** Every file starts with a block explaining its job. Explain *why*, especially for pointers, ownership, lifetimes, `const`, `sizeof`, arrays vs pointers. Keep this level of commenting in new code.
- **Modules:** `game/<module>.h/.c` (the engine's are `src/<area>/<module>` in Neon Kit). Public functions are `module_verb()` (`bullet_spawn`, `renderer_rect`). Helpers are `static`.
- **Ownership:** every struct that holds pointers documents which are *owned* (must be released) and which are *borrowed*. Release in reverse order of creation. Shutdown functions must be safe on half-initialised state (NULL checks).
- **Size limits (M14, enforced by the `sizes` test):** a `game/` file at most **800 lines**, a test file at most **1200**, a function at most **80 lines**. Over the limit: split by job (see `world_*.c`, `formation_*.c`, `boss_attack.c`) or into helper functions, don't raise the number. A module split over several files shares its private helpers through a `<module>_internal.h` that only its own files include (`world_internal.h`, `formation_internal.h`, `boss_internal.h`).
- **Numbers live in `data/tuning.cfg` (M15, M16)**, not in the code: a new speed, timer, chance, count, size, score, feel number (shake, music, effects) or HUD/menu layout value is a line in one of the parts of `game/tuning_list.h` (`game/tuning_list_<part>.h`: name, range, meaning; the engine's own numbers are in its `core/tuning_kit_list.h`) plus a `name = value` line in `data/tuning.cfg`, read as `tune.name`. A number per type (difficulty, ship, boss, phase, tier...) is ONE line with a value per column: `TFA/TIA(name, count, ...)` in the list, `difficulty_lives = 5 3 3 2` in the file, `tune.name[i]` in code (a table's `<TABLE>_row(i)` fills its numbers from `tune`). The build bakes the file into every build and stops on a typo. Stay in code: structural numbers (array sizes, enum counts, screen geometry) as `#define`s/enums, and art/sound design (colours, shape coordinates, boss sprite fitting, flight-path points, synth sounds; TD-038). Debug builds: F7 re-reads the file while playing.
- **No copies:** a value or formula used in two places becomes one constant or helper in a header (M14 moved `PLAYER_SPEED`, `HUD_BOTTOM_MID`, `GAME_OVER_INPUT_DELAY` and the medal value out of their .c files for this).
- **No malloc in the game loop.** Use fixed pools (see `game/bullet.h`: the engine's Shot2D pool). Later: arenas for per-level and per-frame memory.
- **Fixed timestep:** gameplay updates at `GAME_TICK_RATE` (60 Hz) with `GAME_TICK_DT`. Entities keep `prev_pos` for render interpolation. Input is sampled once per tick.
- **Coordinates:** logical 1920x1080 (`core/config.h`), origin top-left, +y down. The renderer letterboxes.
- **Data-driven over hard-coded** where practical (waves, enemies, achievements will be data files).
- **Modules talk through events** (the engine's event bus; the game's events are `game/events.def`), e.g. achievements listen and never get called from gameplay.
- New `.c` files must be added to `NEON_GAME_SOURCES` in `game.cmake`. What the game supplies to the engine is in lists (`game/*.def`: events, stats, sounds, music, art, actions, modes) and hooks (`game/game_info.h`, `game/hooks.c`, `game/dev.c`).

## Documentation rules (keep docs current)
Update docs **as part of the change**, not afterwards:
- **ARCHITECTURE.md:** when a module, data flow, ownership rule or render step is added or changed.
- **TECH_DEBT.md:** when taking a shortcut (add an entry) or paying one off (mark it resolved).
- **HANDOVER.md:** at the end of every session or milestone: state, branch, what's next, open questions.
- **DESIGN.md:** when a plan or decision changes. Tick off milestones.
- **README.md:** when build steps or controls change; it follows the engine's `docs/README_STANDARD.md`, and its pictures are made from `docs/media/shots.cfg` by the engine's `tools/capture_media.py` (refresh them at every milestone).
- **CHANGELOG.md:** a new entry for every version (the top-level `project(... VERSION ...)`).

## Git workflow
- **Never work on `main` directly.** Each feature or milestone gets its own branch (`feature/m1-skeleton`, ...).
- When a feature is finished **and the maintainer approves it**, commit the branch. Merging to main needs the maintainer's go-ahead.
- After a branch is merged into main, **delete it** (`git branch -d`). Merged branches are never kept.
- **Remote: `origin`, a private GitLab, is the source of truth.** GitHub only gets a **filtered copy** of the history, made in a separate clone by the publish script (outside this repo; see HANDOVER.md): never add a GitHub remote here, never push this repo to GitHub, no `gh`. Don't push anywhere unless asked.
- Commit messages end with the Co-Authored-By attribution line.

## Assets
- Graphics and audio are generated with the local ComfyUI (`~/ai/ComfyUI`; the `tools/` scripts read `COMFYUI_DIR`): Z-Image Turbo and Qwen-Image-Edit for sprites, BiRefNet for cut-outs, RealESRGAN for upscaling, ACE-Step 1.5 for music, and Stable Audio Open (to download) for SFX.
- Record the prompt, seed and model for every asset in `assets/SOURCES.md` so it can be regenerated.
- The game must stay original: no copying another game's characters, art or levels.
