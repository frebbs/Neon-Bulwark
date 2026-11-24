# Tech debt

Shortcuts we've knowingly taken. Add an entry when taking one; mark it resolved (don't delete it) when it's paid off.

| ID | Status | Where | Debt | Why we took it | Planned fix |
|---|---|---|---|---|---|
| TD-001 | Open | `input/input.c` | Input is sampled once per tick from polled key state, so a tap shorter than one tick (~16 ms) between two ticks can be missed. | Simple and deterministic. Rarely matters at 60 Hz. | Latch key-down events between ticks (set a "pressed since last tick" flag in `input_handle_event`). |
| TD-002 | Open | `input/input.c` | Key and button bindings are hard-coded static tables. | No settings/save system yet. | M5: runtime binding table, rebinding UI, saved to the pref path. |
| TD-003 | Open | `core/app.c` `app_update` | The MENU action (Esc / Start) quits the game immediately. | There's no pause menu or state stack yet. | M5: state stack. MENU opens pause. |
| TD-004 | Open | `game/player.c`, `game/bullet.c`, `game/world.c` | "Glow" is faked with translucent oversized copies of shapes. | Bloom post-processing isn't built yet. | M3: HDR render target + bloom, then remove the fake glow shapes. |
| TD-005 | Open | `render/renderer.c` `load_shader` | Shaders are loaded from `shaders/` next to the executable (`SDL_GetBasePath`). | Works for build-tree runs and CLion. | Revisit at packaging (assets dir / embedding SPIR-V in the binary). |
| TD-006 | Open | `render/renderer.c` | One fixed 65,536-vertex buffer per frame. Extra shapes are dropped (logged once). | Plenty for now. | Grow the buffer or flush in multiple draws if particles need more. |
| TD-007 | Open | `core/sanitizer_suppressions.c` | LeakSanitizer ignores every leak under `pthread_once`. | The Mesa Vulkan driver leaks 512 bytes once and its stack is unsymbolised. | Narrow it if a better-symbolised driver build allows it. Re-check if we ever use `pthread_once` ourselves. |
| TD-008 | Open | `game/player.c` | Tuning constants (speed, fire rate) are `#define`s in code. | No data files or difficulty profiles yet. | M5/M8: move into `DifficultyProfile` and data files. |
