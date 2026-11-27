# CLAUDE.md: Neon Bulwark

Guidance for Claude (and anyone else) working in this repository.
**Read HANDOVER.md (private, not in this repo) first** in every new session. It says where we left off.

## Project
(Renamed from "Neon Invaders" on 2026-11-26. The artkit projects `~/projects/neon_invaders*` and the GitLab path keep the old name on purpose.)
An original 80s-style neon-vector space shooter for Linux in **C17 + SDL3** (SDL_GPU on Vulkan), built with CMake.
The developer uses **CLion** and has **basic C experience**. This project doubles as a way to learn C memory and pointers.

| Document | Purpose |
|---|---|
| [DESIGN.md](DESIGN.md) | The plan: goals, features, milestones (what we intend to build) |
| [ARCHITECTURE.md](ARCHITECTURE.md) | As built: modules, data flow, memory ownership, main loop, rendering |
| HANDOVER.md (private, not in this repo) | Session handover: current state, branch, next steps, open questions |
| [TECH_DEBT.md](TECH_DEBT.md) | Known shortcuts and compromises, with planned fixes |
| [README.md](README.md) | Build and run instructions, controls |

## Build & run
~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/neon_bulwark          # Esc quits
ctest --test-dir build --output-on-failure   # headless game-rule tests (+ the size check)
cmake --build build --target tidy            # static analysis (.clang-tidy), should print no warnings
cmake --build build --target neon_replay && ./build/neon_replay   # rule fingerprint (see below)
~~~
- Debug builds use **ASan + UBSan**. LeakSanitizer suppresses the GPU driver's one-time `pthread_once` allocations (`src/core/sanitizer_suppressions.c`). Any other leak report is real and must be fixed.
- Shaders (`assets/shaders/*.vert|.frag`) are compiled to SPIR-V by `glslc` during the build, into `<build>/shaders/`.
- A change is **done** only when: it builds with **zero warnings** (GCC, and Clang if touched code is non-trivial), **tests pass**, `cmake --build build --target tidy` is clean (it fails on any warning; a deliberate exception gets a NOLINT with its reason), the game runs and exits cleanly under ASan, and the docs are updated (see below). Before a commit, build and test once in a **fresh** build folder: an incremental build once hid a broken file.
- Tests compare against `tune.<name>`, never a copy of a tuned number, so a retune only breaks tests that are about that number. Balance guards (the bot campaign, the demo bot's aim) use averages and some headroom, so random-stream changes don't trip them.
- Code lives in the `neon_core` static library (everything except `main.c`), shared by the game and `tests/`. Add gameplay-rule tests to the test program for that topic (`tests/test_world.c`, `test_enemies.c`, `test_walls.c`, `test_stages.c`, `test_powerups.c`, `test_bonuses.c`...); shared helpers and `CHECK` live in `tests/test_common.c/.h`. A new test program goes in the `foreach` list in `CMakeLists.txt`. Game logic must stay runnable without a window (no SDL video calls in `world_update`).
- **Pure refactors** (moving code, splitting functions) must not change the game: run `./build/neon_replay` before and after and `diff` the output (it must be identical). A real rule change is allowed to change it.
- Screenshots for verification: `spectacle -b -n -a -o <file>` (active window only). The author has several monitors, so don't capture full screen.

## Code conventions
- **Comment for a learner.** Every file starts with a block explaining its job. Explain *why*, especially for pointers, ownership, lifetimes, `const`, `sizeof`, arrays vs pointers. Keep this level of commenting in new code.
- **Modules:** `src/<area>/<module>.h/.c`. Public functions are `module_verb()` (`bullet_spawn`, `renderer_rect`). Helpers are `static`.
- **Ownership:** every struct that holds pointers documents which are *owned* (must be released) and which are *borrowed*. Release in reverse order of creation. Shutdown functions must be safe on half-initialised state (NULL checks).
- **Size limits (M14, enforced by the `sizes` test):** a `src/` file at most **800 lines**, a test file at most **1200**, a function at most **80 lines**. Over the limit: split by job (see `world_*.c`, `formation_*.c`, `boss_attack.c`) or into helper functions, don't raise the number. A module split over several files shares its private helpers through a `<module>_internal.h` that only its own files include (`world_internal.h`, `formation_internal.h`, `boss_internal.h`).
- **Numbers live in `data/tuning.cfg` (M15, M16)**, not in the code: a new speed, timer, chance, count, size, score, feel number (shake, music, effects) or HUD/menu layout value is a line in `src/game/tuning_list.h` (name, range, meaning) plus a `name = value` line in `data/tuning.cfg`, read as `tune.name`. A number per type (difficulty, ship, boss, phase, tier...) is ONE line with a value per column: `TFA/TIA(name, count, ...)` in the list, `difficulty_lives = 5 3 3 2` in the file, `tune.name[i]` in code (a table's `<TABLE>_row(i)` fills its numbers from `tune`). The build bakes the file into every build and stops on a typo. Stay in code: structural numbers (array sizes, enum counts, screen geometry) as `#define`s/enums, and art/sound design (colours, shape coordinates, boss sprite fitting, flight-path points, synth sounds; TD-038). Debug builds: F7 re-reads the file while playing.
- **No copies:** a value or formula used in two places becomes one constant or helper in a header (M14 moved `PLAYER_SPEED`, `HUD_BOTTOM_MID`, `GAME_OVER_INPUT_DELAY` and the medal value out of their .c files for this).
- **No malloc in the game loop.** Use fixed pools (see `game/bullet.c`). Later: arenas for per-level and per-frame memory.
- **Fixed timestep:** gameplay updates at `GAME_TICK_RATE` (60 Hz) with `GAME_TICK_DT`. Entities keep `prev_pos` for render interpolation. Input is sampled once per tick.
- **Coordinates:** logical 1920x1080 (`core/config.h`), origin top-left, +y down. The renderer letterboxes.
- **Data-driven over hard-coded** where practical (waves, enemies, achievements will be data files).
- **Modules talk through events** (event bus, coming in M6), e.g. achievements listen and never get called from gameplay.
- New `.c` files must be added to `add_library(neon_core ...)` in `CMakeLists.txt`. New shaders go in `NEON_SHADERS`.

## Documentation rules (keep docs current)
Update docs **as part of the change**, not afterwards:
- **ARCHITECTURE.md:** when a module, data flow, ownership rule or render step is added or changed.
- **TECH_DEBT.md:** when taking a shortcut (add an entry) or paying one off (mark it resolved).
- **HANDOVER.md:** at the end of every session or milestone: state, branch, what's next, open questions.
- **DESIGN.md:** when a plan or decision changes. Tick off milestones.
- **README.md:** when build steps or controls change.

## Git workflow
- **Never work on `main` directly.** Each feature or milestone gets its own branch (`feature/m1-skeleton`, ...).
- When a feature is finished **and the author approves it**, commit the branch. Merging to main needs the author's go-ahead.
- After a branch is merged into main, **delete it** (`git branch -d`). Merged branches are never kept.
- **Remote: the author's self-hosted GitLab is the source of truth** (`origin`). GitHub only gets a **filtered copy** of the history, made in a separate clone by the publish script (outside this repo; see HANDOVER.md): never add a GitHub remote here, never push this repo to GitHub, no `gh`. Don't push anywhere unless asked.
- Commit messages end with the Co-Authored-By attribution line.

## Assets
- Graphics and audio are generated with the local ComfyUI (`~/ai/ComfyUI`; the `tools/` scripts read `COMFYUI_DIR`): Z-Image Turbo and Qwen-Image-Edit for sprites, BiRefNet for cut-outs, RealESRGAN for upscaling, ACE-Step 1.5 for music, and Stable Audio Open (to download) for SFX.
- Record the prompt, seed and model for every asset in `assets/SOURCES.md` so it can be regenerated.
- The game must stay original: no copying another game's characters, art or levels.
