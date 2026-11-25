# Neon Invaders

An 80s-style neon space shooter for Linux, written in C with SDL3.
See [DESIGN.md](DESIGN.md) for the full plan and milestones.

## Building

Requirements: CMake 3.25+, a C17 compiler (GCC or Clang), and SDL3.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/neon_invaders
```

**CLion:** open the project folder. CLion detects `CMakeLists.txt`, and the `neon_invaders`
run configuration appears automatically.

Debug builds include AddressSanitizer and UBSan, which report memory errors with the
file and line. To turn them off, pass `-DNEON_SANITIZE=OFF`.

## Controls (so far)

| Action | Keyboard | Gamepad |
|---|---|---|
| Move | ← → or A D | D-pad / left stick |
| Fire (one shot per press, max 3 on screen) | Space or Z | A (bottom face button) / right shoulder |
| Restart (after game over) | Space or Z | A |
| Quit | Esc | Start |
| Toggle bloom (developer) | F2 | |
| Toggle CRT effect (developer) | F3 | |
| Sprites / vector graphics (developer) | F4 | |
| Toggle nebula background (developer) | F5 | |
| Next music loop (developer) | F6 | |
| Next sound-effect set (developer) | F7 | |
| Play sound effect 1-8 (developer) | 1-8 | |

## Tests

```sh
ctest --test-dir build --output-on-failure
```

Also requires `glslc` (Arch package `shaderc`) to compile shaders.

## Assets

Sprites, background and music are generated with the local ComfyUI and committed to
`assets/`; the build copies them next to the executable. How every asset was made (prompt,
seed, model, processing) is in [assets/SOURCES.md](assets/SOURCES.md). Helper scripts:

- `tools/process_sprite.py`: neon-on-black image -> trimmed RGBA sprite (alpha from brightness)
- `tools/gen_music.py` / `tools/make_loop.py`: ACE-Step 1.5 track -> seamless Ogg loop
- `tools/gen_sfx.py`: Stable Audio Open sound-effect candidates (not used: the synth won)

If an asset is missing, the game logs it and falls back (vector shapes, no music).

Project docs: [CLAUDE.md](CLAUDE.md) · [ARCHITECTURE.md](ARCHITECTURE.md) · HANDOVER.md (private, not in this repo) · [TECH_DEBT.md](TECH_DEBT.md)
