# Architecture (as built)

This document describes the code **as it currently exists**. For plans and future features see [DESIGN.md](DESIGN.md).
Last updated: milestone 3 complete (bloom, MSAA, particles, shake, hit-stop, sound, CRT).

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
  audio/
    sfx.h/.c                SfxId list + retro synthesiser: generates every sound at start-up from a data table
    audio.h/.c              software mixer: 24 voices, stereo panning, soft clip, SDL audio stream callback
  input/
    input.h/.c              keyboard + gamepad -> Actions (down / pressed / move_x)
  render/
    shader.h/.c             shader_load: SPIR-V file -> SDL_GPUShader (shared by renderer + postfx)
    renderer.h/.c           SDL_GPU shape pipeline, batched triangles/rects/lines, letterboxing, frame passes
    postfx.h/.c             HDR scene texture, bloom mip chain, ACES tone mapping, composite to window
    neon.h/.c               neon_line / neon_poly: lines drawn over-bright (HDR) so bloom makes them glow
    font.h/.c               vector stroke font (A-Z, 0-9, - . : !), 4x6 grid strokes
  game/
    world.h/.c              game rules: phase state machine, collisions, score, waves
    player.h/.c             ship movement, auto-fire, invulnerability blink, life icon
    bullet.h/.c             fixed-size bullet pool (used for player AND enemy bullets)
    particle.h/.c           particle pool (1024): sparks, dots, spinning shards, rings + effect recipes
    formation.h/.c          enemy grid: movement, shooter selection, enemy drawing
    hud.h/.c                score / hi-score / wave / lives, phase banners
tests/
  test_world.c              headless rule tests (bot plays 10 simulated minutes, determinism, pool)
assets/
  shaders/                  GLSL -> SPIR-V at build time (into <build>/shaders/)
    shape.vert|frag           batched coloured shapes
    fullscreen.vert           one screen-covering triangle (no vertex buffer)
    bloom_down|up.frag        bloom downsample (13 taps, threshold + Karis on pass 1) / upsample (3x3 tent)
    composite.frag            scene + bloom * strength -> ACES tone map (+ optional CRT: aberration, scanlines, vignette)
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
- **Effects (particles):** `world.c` spawns them where things happen: enemy killed -> `particles_explosion` (enemy colour); player killed or invasion -> `particles_player_explosion`; player shot (`player_update` returns true) -> `particles_muzzle_flash`; enemy shot -> small downward sparks; bullet vs bullet -> sparks; enemy bullet hits the ground -> upward sparks; every live bullet leaves a trail segment each tick. `particles_update` runs first in every phase, so effects play out during death and game over. Particles use their **own RNG** (stream 2), so tuning effects never changes gameplay randomness.
- **Screen shake:** hits add *trauma* (0..1: enemy kill 0.25, shot clash 0.12, wave clear 0.4, player death 0.85, invasion 1.0), which decays at 1.6/s. `world_draw` offsets the world by trauma² x 18 units x `shake_strength` (an accessibility setting, 1 by default) using sine waves of the tick counter, via `renderer_set_offset`; the background and HUD are drawn unshaken.
- **Hit-stop:** `hitstop_ticks` > 0 freezes `world_update` completely (only trauma keeps decaying): 8 ticks on player death, 6 on wave clear. `world_draw` uses alpha = 1 while frozen. Ordinary kills don't hit-stop, so fire presses are never swallowed.
- **Sound cues:** the rules record `SoundCue`s (id, pan from x, volume) in `World.cues[]` (max 16, cleared at the start of each `world_update`). `app_update` hands them to `audio_play` after each tick. The World includes only `audio/sfx.h` (the id enum), never the mixer.
- Passing `NULL` as the bullet pool to `player_update` means "can't fire" (used in the wave intro).

## Memory & ownership

| Object | Lives in | Owner | Created / destroyed by |
|---|---|---|---|
| `App` | stack of `main()` | main | `app_init` / `app_shutdown` |
| `SDL_Window`, `SDL_GPUDevice` | SDL (heap) | App | `app_init` / `app_shutdown` |
| `Renderer`, `Input`, `World`, `Audio` | embedded in App | App | `*_init` / `*_shutdown` |
| `SDL_AudioStream` (+ its audio thread) | SDL | Audio | `audio_init` / `audio_shutdown` (destroyed BEFORE the sounds are freed) |
| Sound sample buffers (one per SfxId) | heap (`SDL_calloc`, start-up only) | Audio | `sfx_generate` / `audio_shutdown` (`SDL_free`) |
| Shape pipeline, vertex buffer, transfer buffer | GPU | Renderer | `renderer_init` / `renderer_shutdown` |
| `PostFx` | embedded in Renderer | Renderer | `postfx_init` (first in `renderer_init`: it picks the MSAA sample count the shape pipeline must match) / `postfx_shutdown` (last in `renderer_shutdown`) |
| Post pipelines (down, up, composite), sampler | GPU | PostFx | `postfx_init` / `postfx_shutdown` |
| Scene texture, 4x MSAA scene texture, up to 6 bloom textures | GPU | PostFx | `postfx_resize` (recreated when the game area's pixel size changes) / `postfx_shutdown` |
| `SDL_Gamepad *` (up to 4) | SDL | Input | opened on GAMEPAD_ADDED, closed on REMOVED / shutdown |
| Player, 2 BulletPools, Formation, Rng, ParticleSystem (~90 KB, with its own Rng) | embedded in World | World | `world_init` (no heap memory) |
| Keyboard state array | SDL | SDL (borrowed, read-only) | |
| Glyph table, enemy shapes, binding tables | static read-only data | the module | compile time |

Rules:
- **No heap allocation during gameplay.** Pools are fixed arrays with `alive` flags.
- Pointers returned into pools (`bullet_spawn`, `formation_pick_shooter`) are only valid for the current tick.
- Shutdown order is the reverse of init. `app_shutdown` calls `SDL_WaitForGPUIdle` before releasing GPU resources.
- Every `*_shutdown` is safe to call on a partly initialised object (NULL checks).

## Rendering (`render/`)

Shapes are batched into one draw call, drawn into an **HDR off-screen texture**, then post-processed:
1. `renderer_begin_frame` acquires a command buffer and **maps** the transfer buffer (with cycling), giving a `Vertex *` straight into GPU-visible memory.
2. `renderer_triangle` / `renderer_rect` / `renderer_line` append vertices (position + RGBA). There's a 65,536-vertex cap per frame. Lines are quads with square end caps. Colours are **HDR**: r/g/b may exceed 1.0 (`color_scale`).
3. `renderer_end_frame`:
   - unmaps and runs a copy pass (transfer -> vertex buffer), acquires the swapchain;
   - computes the **letterboxed viewport** (16:9, centred) and calls `postfx_resize` so the scene texture has exactly the viewport's pixel size (sharp at any window size);
   - **scene pass:** clear to black, push the projection matrix (logical units -> clip space, y flipped), draw all shapes with alpha blending into the **4x MSAA** RGBA16F texture, which is **resolved** (samples averaged) into the scene texture as the pass ends (`postfx_scene_target`). If the GPU lacks 4x MSAA for RGBA16F, shapes go straight into the scene texture;
   - `postfx_apply`: the bloom and composite passes below. Then submit.

**Post-processing (`postfx.c`)**, all full-screen-triangle passes:
~~~
scene --down(threshold+Karis)--> bloom[0] --down--> bloom[1] ... bloom[N-1]   (each half size, N <= 6, min 8 px)
bloom[N-1] --up(tent, additive blend)--> bloom[N-2] ... --> bloom[0]
composite: aces((scene + bloom[0] * strength) * exposure) -> swapchain, letterbox viewport, bars cleared black
~~~
Defaults: threshold 0.6 (soft knee), strength 0.8, exposure 1.0. **F2** toggles bloom, **F3** the CRT look (developer switches in `app_handle_events`). CRT (in `composite.frag`): chromatic aberration growing towards the edges, scanlines every 3 output pixels (count passed as a uniform), vignette.
- `renderer_set_offset` adds an offset to every vertex pushed afterwards (screen shake); `renderer_begin_frame` resets it.
- `neon_line` draws one line at `NEON_INTENSITY` (2.0) x its colour; bloom provides the glow. `neon_poly` draws closed outlines from a point array + count.
- `font_draw_text` draws strings from stroke data (`"x1y1x2y2"` digit strings per glyph), aligned left, centre or right.

Draw order in `world_draw`: background, starfield, ground line, formation, bullets, player (hidden while dead), particles, HUD.
Shader resource conventions for SDL_GPU + SPIR-V: vertex uniforms are `set = 1`, fragment samplers `set = 2`, fragment uniforms `set = 3`. Uniform blocks are padded to 16 bytes (std140) and mirrored by C structs in `postfx.c`.

## Audio (`audio/`)

- **Synth (`sfx.c`):** each sound is 1-2 layers from the `SFX_DEFS` table: oscillator (square/saw/triangle/sine/sample-and-hold noise) with an exponential pitch slide or stepped arpeggio -> one-pole low-pass (sweepable) -> attack + `(1-t)^power` decay. Generated once in `audio_init` (heap buffers, 48 kHz mono float); deterministic.
- **Mixer (`audio.c`):** `SDL_OpenAudioDeviceStream` (F32 stereo 48 kHz) with a get-callback on SDL's audio thread. The callback mixes active voices into `mix_buffer` (inside `Audio`, no malloc) in 1024-frame chunks, applies master volume (0.6) and a cubic soft clip, and pushes it with `SDL_PutAudioStreamData`. SDL holds the stream lock during the callback; `audio_play` takes the same lock (`SDL_LockAudioStream`) while claiming a voice, stealing the longest-playing one if all 24 are busy. Panning is equal-power, limited to 60%.
- No audio device -> `audio_init` logs and returns false; `audio_play` does nothing on a NULL stream.

## Input (`input/input.c`)

- Actions: `MOVE_LEFT`, `MOVE_RIGHT`, `FIRE`, `MENU`. Bindings are static tables (2 keys + 2 pad buttons per action).
- `input_handle_event` **latches** non-repeat KEY_DOWN and GAMEPAD_BUTTON_DOWN events into `latched[]`, so a tap shorter than one tick is never lost.
- `input_update` runs once per tick: `down[]` (polled or latched), `was_down[]`, `pressed[]` (newly down or latched), then clears latches. `move_x` is -1..1 (the strongest of keys, d-pad and left stick, with a 20% deadzone).
- Gamepads are opened on `SDL_EVENT_GAMEPAD_ADDED` (SDL also sends this for pads connected at start-up). The gamepad path is **untested on hardware**.

## Testing

- Particle pool test: overfilling fails safely (NULL), `alive_count` matches a recount every tick, everything expires within 3 s, slots are reused. The session test checks particle counts stay in range and that effects appear.
- `tests/test_audio.c` (ctest `audio`): every sound generates, has a sane length, is finite, within -1..1, audible; buffers are freed (ASan).
- Juice test: hit-stop freezes the tick counter for exactly its ticks; trauma decays to 0; wave 1 cues `SFX_WAVE_START`. The session test checks trauma and cue counts stay in range and that sounds were cued.
- `tests/test_world.c` drives `world_update` with a scripted bot (tapping fire): invariants every tick, all phases reached, restart resets correctly, hi-score kept, same seed = same result, pool exhaustion and recycling, and fire rules (holding = 1 shot, max 3 in flight).
- Run: `ctest --test-dir build --output-on-failure`. Runs under ASan/UBSan in Debug.

## Build

- CMake, C17, `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes` on all targets.
- Debug: `-fsanitize=address,undefined` (option `NEON_SANITIZE`). Release: `-O2`.
- `glslc` compiles shaders via `add_custom_command`, so editing a shader rebuilds it.
- `compile_commands.json` is exported (symlinked at the repo root for clangd, and git-ignored).
