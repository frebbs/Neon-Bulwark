# Architecture (as built)

This document describes the code **as it currently exists**. For plans and future features see [DESIGN.md](DESIGN.md).
Last updated: milestone 1 (skeleton).

## Module map

~~~
src/
  main.c                    entry point: App on the stack -> init, run, shutdown
  core/
    config.h                GAME_WIDTH/HEIGHT (1920x1080 logical), GAME_TICK_RATE (60)
    math.h                  Vec2, lerp, clamp (static inline helpers)
    app.h/.c                window, GPU device, main loop (fixed timestep), FPS in title
    sanitizer_suppressions.c  LeakSanitizer rules (GPU driver noise), ASan builds only
  input/
    input.h/.c              keyboard + gamepad -> Actions (down / pressed / move_x)
  render/
    renderer.h/.c           SDL_GPU pipeline + batched coloured triangles, letterboxing
  game/
    world.h/.c              owns all gameplay state; update(dt) and draw(alpha)
    player.h/.c             ship movement, auto-fire, drawing
    bullet.h/.c             fixed-size bullet pool
assets/
  shaders/shape.vert|frag   GLSL -> SPIR-V at build time (into <build>/shaders/)
~~~

**Dependency direction** (a module only includes things below it):

~~~
main -> core/app -> game/world -> game/player, game/bullet
                 -> render/renderer      -> core/math, core/config
                 -> input/input
~~~
Game code depends on `render` and `input` but never on `core/app`. The renderer knows nothing about gameplay.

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

## Memory & ownership

| Object | Lives in | Owner | Created / destroyed by |
|---|---|---|---|
| `App` | stack of `main()` | main | `app_init` / `app_shutdown` |
| `SDL_Window`, `SDL_GPUDevice` | SDL (heap) | App | `app_init` / `app_shutdown` |
| `Renderer`, `Input`, `World` | embedded in App | App | `*_init` / `*_shutdown` |
| Pipeline, vertex buffer, transfer buffer | GPU | Renderer | `renderer_init` / `renderer_shutdown` |
| `SDL_Gamepad *` (up to 4) | SDL | Input | opened on GAMEPAD_ADDED, closed on REMOVED / shutdown |
| Player, BulletPool | embedded in World | World | `world_init` (no heap memory) |
| Keyboard state array | SDL | SDL (borrowed, read-only) | |

Rules:
- **No heap allocation during gameplay.** Bullets use a fixed pool (64 slots, `alive` flag, linear search for a free slot).
- Shutdown order is the reverse of init. `app_shutdown` calls `SDL_WaitForGPUIdle` before releasing GPU resources.
- Every `*_shutdown` is safe to call on a partly initialised object (NULL checks), which keeps error paths simple.

## Rendering (`render/renderer.c`)

One pipeline, one draw call per frame:
1. `renderer_begin_frame` acquires a command buffer and **maps** the transfer buffer (with cycling), giving a `Vertex *` straight into GPU-visible memory.
2. `renderer_triangle` / `renderer_rect` append vertices (position + RGBA). There's a 65,536-vertex cap per frame.
3. `renderer_end_frame` unmaps, runs a copy pass (transfer -> vertex buffer), acquires the swapchain, clears to black, sets a **letterboxed viewport** (16:9, centred), pushes the projection matrix (logical units -> clip space, y flipped) as a vertex uniform, and draws.

Blending is standard alpha. The "glow" is currently faked with translucent oversized shapes (TD-004). Bloom arrives in M3.

Shader resource conventions for SDL_GPU + SPIR-V: vertex uniforms are `set = 1`, fragment uniforms are `set = 3`.

## Input (`input/input.c`)

- Actions: `MOVE_LEFT`, `MOVE_RIGHT`, `FIRE`, `MENU`. Bindings are static tables (2 keys + 2 pad buttons per action).
- `input_update` runs once per tick: `down[]`, `was_down[]` (so `pressed` = down now and not last tick), and `move_x` in -1..1 (the strongest of keys, d-pad and left stick, with a 20% deadzone).
- Gamepads are opened on `SDL_EVENT_GAMEPAD_ADDED` (SDL also sends this for pads connected at start-up).

## Game (`game/`)

- **World** holds `Player`, `BulletPool player_bullets` and a `tick` counter. `world_update` runs the player, then the bullets. `world_draw` draws background, starfield (hash-based, nothing stored), ground line, bullets, player.
- **Player:** 900 u/s, clamped to the screen, auto-fire every 0.14 s while FIRE is held, bullets at 1500 u/s.
- Entities keep `pos` and `prev_pos`. Drawing uses `vec2_lerp(prev_pos, pos, alpha)`.

## Build

- CMake, C17, `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes`.
- Debug: `-fsanitize=address,undefined` (option `NEON_SANITIZE`). Release: `-O2`.
- `glslc` compiles shaders via `add_custom_command`, so editing a shader rebuilds it.
- `compile_commands.json` is exported (symlinked at the repo root for clangd, and git-ignored).
