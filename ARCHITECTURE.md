# Architecture (as built)

This document describes the code **as it currently exists**. For plans and future features see [DESIGN.md](DESIGN.md).
Last updated: milestone 2 (core loop).

## Module map

~~~
src/
  main.c                    entry point: App on the stack -> init, run, shutdown
  core/
    config.h                GAME_WIDTH/HEIGHT (1920x1080 logical), GAME_TICK_RATE (60)
    math.h                  Vec2 ops, lerp, clamp, aabb_overlap (static inline)
    rng.h/.c                PCG32 seeded RNG (state owned by the caller)
    app.h/.c                window, GPU device, main loop (fixed timestep), FPS in title
    sanitizer_suppressions.c  LeakSanitizer rules (GPU driver noise), ASan builds only
  input/
    input.h/.c              keyboard + gamepad -> Actions (down / pressed / move_x)
  render/
    renderer.h/.c           SDL_GPU pipeline, batched triangles/rects/lines, letterboxing
    neon.h/.c               neon_line / neon_poly: glow + core lines (fake glow, TD-004)
    font.h/.c               vector stroke font (A-Z, 0-9, - . : !), 4x6 grid strokes
  game/
    world.h/.c              game rules: phase state machine, collisions, score, waves
    player.h/.c             ship movement, auto-fire, invulnerability blink, life icon
    bullet.h/.c             fixed-size bullet pool (used for player AND enemy bullets)
    formation.h/.c          enemy grid: movement, shooter selection, enemy drawing
    hud.h/.c                score / hi-score / wave / lives, phase banners
tests/
  test_world.c              headless rule tests (bot plays 10 simulated minutes, determinism, pool)
assets/
  shaders/shape.vert|frag   GLSL -> SPIR-V at build time (into <build>/shaders/)
~~~

**Build targets:** `neon_core` (static library: everything except `main.c` and `sanitizer_suppressions.c`, which is linked into each executable directly), `neon_invaders` (game), `test_world` (tests, run by `ctest`).

**Dependency direction** (a module only includes things below it):

~~~
main -> core/app -> game/world -> game/hud, game/player, game/formation, game/bullet
                                    -> render/font -> render/neon -> render/renderer
                 -> input/input                             -> core/math, core/rng, core/config
~~~
Game code depends on `render` and `input` but never on `core/app`. The renderer knows nothing about gameplay.
`hud.h` uses a **forward declaration** (`struct World;`) to avoid a circular include with `world.h`.

## Main loop (`core/app.c`)

~~~
while running:
    measure frame time (capped at 0.25 s to avoid the "spiral of death")
    accumulator += frame time
    poll SDL events  -> quit, gamepad connect/disconnect
    while accumulator >= 1/60 s:
        input_update()          sample keys/pads once per tick
        app_update(dt)          Menu action quits (for now) / world_update()
        accumulator -= 1/60 s
    alpha = accumulator / tick  (0..1)
    render(alpha)               world_draw() interpolates prev_pos -> pos
~~~
Present mode is vsync, so `SDL_WaitAndAcquireGPUSwapchainTexture` paces the loop to the display.
The World is seeded from the clock in `app_init`. The same seed + the same inputs give an identical game (tested).

## Game rules (`game/world.c`)

Phase state machine (`WorldPhase`):

~~~
WAVE_INTRO (1.8 s, move only) -> PLAYING
PLAYING: player hit -> PLAYER_DEAD (1.6 s) -> PLAYING (2 s invulnerable) or GAME_OVER (no lives)
PLAYING: formation reaches the player's row -> GAME_OVER
PLAYING: all enemies dead -> +100 x wave bonus -> WAVE_INTRO (next wave)
GAME_OVER: after 1.2 s, FIRE pressed -> new game (hi-score kept)
~~~

Per PLAYING tick: player -> formation -> enemy fire -> bullets move -> player bullets vs enemy bullets & enemies -> wave-clear / invasion / enemy bullets vs player.

- **Formation:** 10x5 grid (Shard top 30 pts, Hex x2 20 pts, Ray x2 10 pts). Enemies store a *local* offset from one *origin*. It glides sideways; at the edge it drops 36 units (smoothly) and reverses. Speed = base(wave) x (1 + 2.5 x fraction killed).
- **Enemy fire:** random interval (0.35-1.3 s, divided by the wave factor), bullet cap `min(2 + wave, 8)`. The shooter is the lowest living enemy in a random column.
- **Collisions:** AABB (`aabb_overlap`), brute force (64 bullets x 50 enemies max).
- Player bullets can shoot down enemy bullets (+5). Enemy bullets vanish at the ground line.
- **Player fire:** one shot per FIRE *press* (holding does nothing), 0.18 s cooldown, at most 3 player shots on screen. Rapid fire is planned as a power-up.
- Passing `NULL` as the bullet pool to `player_update` means "can't fire" (used in the wave intro).

## Memory & ownership

| Object | Lives in | Owner | Created / destroyed by |
|---|---|---|---|
| `App` | stack of `main()` | main | `app_init` / `app_shutdown` |
| `SDL_Window`, `SDL_GPUDevice` | SDL (heap) | App | `app_init` / `app_shutdown` |
| `Renderer`, `Input`, `World` | embedded in App | App | `*_init` / `*_shutdown` |
| Pipeline, vertex buffer, transfer buffer | GPU | Renderer | `renderer_init` / `renderer_shutdown` |
| `SDL_Gamepad *` (up to 4) | SDL | Input | opened on GAMEPAD_ADDED, closed on REMOVED / shutdown |
| Player, 2 BulletPools, Formation, Rng | embedded in World | World | `world_init` (no heap memory) |
| Keyboard state array | SDL | SDL (borrowed, read-only) | |
| Glyph table, enemy shapes, binding tables | static read-only data | the module | compile time |

Rules:
- **No heap allocation during gameplay.** Pools are fixed arrays with `alive` flags.
- Pointers returned into pools (`bullet_spawn`, `formation_pick_shooter`) are only valid for the current tick.
- Shutdown order is the reverse of init. `app_shutdown` calls `SDL_WaitForGPUIdle` before releasing GPU resources.
- Every `*_shutdown` is safe to call on a partly initialised object (NULL checks).

## Rendering (`render/`)

One pipeline, one draw call per frame:
1. `renderer_begin_frame` acquires a command buffer and **maps** the transfer buffer (with cycling), giving a `Vertex *` straight into GPU-visible memory.
2. `renderer_triangle` / `renderer_rect` / `renderer_line` append vertices (position + RGBA). There's a 65,536-vertex cap per frame. Lines are quads with square end caps.
3. `renderer_end_frame` unmaps, runs a copy pass (transfer -> vertex buffer), acquires the swapchain, clears to black, sets a **letterboxed viewport** (16:9, centred), pushes the projection matrix (logical units -> clip space, y flipped) as a vertex uniform, and draws.

On top of that:
- `neon_line` draws each line twice (a 3.5x-wide translucent glow, then the core). `neon_poly` draws closed outlines from a point array + count.
- `font_draw_text` draws strings from stroke data (`"x1y1x2y2"` digit strings per glyph), aligned left, centre or right.

Draw order in `world_draw`: background, starfield, ground line, formation, bullets, player / explosion, HUD.
Shader resource conventions for SDL_GPU + SPIR-V: vertex uniforms are `set = 1`, fragment uniforms are `set = 3`.

## Input (`input/input.c`)

- Actions: `MOVE_LEFT`, `MOVE_RIGHT`, `FIRE`, `MENU`. Bindings are static tables (2 keys + 2 pad buttons per action).
- `input_handle_event` **latches** non-repeat KEY_DOWN and GAMEPAD_BUTTON_DOWN events into `latched[]`, so a tap shorter than one tick is never lost.
- `input_update` runs once per tick: `down[]` (polled or latched), `was_down[]`, `pressed[]` (newly down or latched), then clears latches. `move_x` is -1..1 (the strongest of keys, d-pad and left stick, with a 20% deadzone).
- Gamepads are opened on `SDL_EVENT_GAMEPAD_ADDED` (SDL also sends this for pads connected at start-up). The gamepad path is **untested on hardware**.

## Testing

- `tests/test_world.c` drives `world_update` with a scripted bot (tapping fire): invariants every tick, all phases reached, restart resets correctly, hi-score kept, same seed = same result, pool exhaustion and recycling, and fire rules (holding = 1 shot, max 3 in flight).
- Run: `ctest --test-dir build --output-on-failure`. Runs under ASan/UBSan in Debug.

## Build

- CMake, C17, `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes` on all targets.
- Debug: `-fsanitize=address,undefined` (option `NEON_SANITIZE`). Release: `-O2`.
- `glslc` compiles shaders via `add_custom_command`, so editing a shader rebuilds it.
- `compile_commands.json` is exported (symlinked at the repo root for clangd, and git-ignored).
