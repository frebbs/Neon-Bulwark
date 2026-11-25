# Tech debt

Shortcuts we've knowingly taken. Add an entry when taking one; mark it resolved (don't delete it) when it's paid off.

| ID | Status | Where | Debt | Why we took it | Planned fix |
|---|---|---|---|---|---|
| TD-001 | ✅ Resolved (M2) | `input/input.c` | Input is sampled once per tick from polled key state, so a tap shorter than one tick (~16 ms) between two ticks can be missed. | Simple and deterministic. Rarely matters at 60 Hz. | Done: `input_handle_event` latches KEY_DOWN / GAMEPAD_BUTTON_DOWN into `latched[]`, and `input_update` consumes it. |
| TD-002 | Open | `input/input.c` | Key and button bindings are hard-coded static tables. | No settings/save system yet. | M5: runtime binding table, rebinding UI, saved to the pref path. |
| TD-003 | Open | `core/app.c` `app_update`, `game/world.c` | The MENU action (Esc / Start) quits the game immediately. There's no title screen: the game starts straight into wave 1, and game over restarts in place. | There's no state stack yet. | M5: state stack (title, pause, game over, settings). MENU opens pause. |
| TD-004 | ✅ Resolved (M3) | `render/neon.c`, `game/player.c`, `game/bullet.c` | "Glow" is faked with translucent oversized copies of shapes. | Bloom post-processing isn't built yet. | Done: RGBA16F scene + bloom mip chain (`render/postfx.c`); fake glow shapes removed, neon lines drawn HDR-bright instead. |
| TD-005 | Open | `render/shader.c` `shader_load` | Shaders are loaded from `shaders/` next to the executable (`SDL_GetBasePath`). | Works for build-tree runs and CLion. | Revisit at packaging (assets dir / embedding SPIR-V in the binary). |
| TD-006 | Open | `render/renderer.c` | One fixed 65,536-vertex buffer per frame. Extra shapes are dropped (logged once). | Plenty for now. | Grow the buffer or flush in multiple draws if particles need more. |
| TD-007 | Open | `core/sanitizer_suppressions.c` | LeakSanitizer ignores every leak under `pthread_once`. | The Mesa Vulkan driver leaks 512 bytes once and its stack is unsymbolised. | Narrow it if a better-symbolised driver build allows it. Re-check if we ever use `pthread_once` ourselves. |
| TD-008 | Open | `game/player.c`, `game/world.c`, `game/formation.c` | Tuning constants (speeds, fire rates, timings, scores, wave scaling) are `#define`s and inline formulas in code. | No data files or difficulty profiles yet. | M5/M8: move into `DifficultyProfile` and data files (`data/`). |
| TD-009 | Open | `game/world.c` | The hi-score lives only in memory and is lost on exit. | No save system yet. | M5: save to `SDL_GetPrefPath`. |
| TD-010 | Open | `game/world.c` | Collisions are brute force (each bullet against every enemy). | At most 64 x 50 checks per tick: trivial. | Only if counts grow a lot (spatial grid). |
| TD-011 | Partly resolved (M3) | `game/formation.c`, `game/world.c` | Destruction effects are placeholders (expanding octagon, radiating lines). No sound. | Particles and audio are M3. | Particles done (`game/particle.c`), placeholders removed. Still to do: screen shake, SFX. |
| TD-012 | Open | `game/world.c` | The game logic calls scoring directly. There's no event bus yet, so achievements and audio have nothing to hook into. | M6 introduces the bus. | M6: emit `EVT_ENEMY_KILLED` etc. and move side effects (particles, score popups, audio) to listeners. Particle effects are also spawned directly from `world.c` for now. |
| TD-013 | ✅ Resolved (M3) | `render/renderer.c` | No anti-aliasing: thin lines show stair-steps, especially in small windows. Bloom hides it partly. | Keeps the scene pass simple (one single-sample texture). | Done: 4x MSAA scene texture resolved into the HDR scene (`render/postfx.c`). Falls back to no AA if unsupported. |
| TD-014 | Open | `render/postfx.c`, `core/app.c` | Bloom settings (threshold, strength, exposure) are hard-coded defaults; F2 is a dev-only toggle. | No settings system yet. | M5: settings menu (bloom on/off and intensity), saved with the other settings. |
