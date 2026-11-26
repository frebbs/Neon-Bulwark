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
ctest --test-dir build --output-on-failure   # headless game-rule tests
~~~
- Debug builds use **ASan + UBSan**. LeakSanitizer suppresses the GPU driver's one-time `pthread_once` allocations (`src/core/sanitizer_suppressions.c`). Any other leak report is real and must be fixed.
- Shaders (`assets/shaders/*.vert|.frag`) are compiled to SPIR-V by `glslc` during the build, into `<build>/shaders/`.
- A change is **done** only when: it builds with **zero warnings** (GCC, and Clang if touched code is non-trivial), **tests pass**, the game runs and exits cleanly under ASan, and the docs are updated (see below).
- Code lives in the `neon_core` static library (everything except `main.c`), shared by the game and `tests/`. Add gameplay-rule tests to `tests/test_world.c` when adding rules. Game logic must stay runnable without a window (no SDL video calls in `world_update`).
- Screenshots for verification: `spectacle -b -n -a -o <file>` (active window only). The author has several monitors, so don't capture full screen.

## Code conventions
- **Comment for a learner.** Every file starts with a block explaining its job. Explain *why*, especially for pointers, ownership, lifetimes, `const`, `sizeof`, arrays vs pointers. Keep this level of commenting in new code.
- **Modules:** `src/<area>/<module>.h/.c`. Public functions are `module_verb()` (`bullet_spawn`, `renderer_rect`). Helpers are `static`.
- **Ownership:** every struct that holds pointers documents which are *owned* (must be released) and which are *borrowed*. Release in reverse order of creation. Shutdown functions must be safe on half-initialised state (NULL checks).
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
- **Remote: the author's self-hosted GitLab only. Never GitHub** (no GitHub remotes, no `gh`). Don't push unless asked.
- Commit messages end with the Co-Authored-By attribution line.

## Assets
- Graphics and audio are generated with the local ComfyUI (`~/ai/ComfyUI`): Z-Image Turbo and Qwen-Image-Edit for sprites, BiRefNet for cut-outs, RealESRGAN for upscaling, ACE-Step 1.5 for music, and Stable Audio Open (to download) for SFX.
- Record the prompt, seed and model for every asset in `assets/SOURCES.md` so it can be regenerated.
- The game must stay original: no copying another game's characters, art or levels.
