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

## Tests

```sh
ctest --test-dir build --output-on-failure
```

Also requires `glslc` (Arch package `shaderc`) to compile shaders.

Project docs: [CLAUDE.md](CLAUDE.md) · [ARCHITECTURE.md](ARCHITECTURE.md) · HANDOVER.md (private, not in this repo) · [TECH_DEBT.md](TECH_DEBT.md)
