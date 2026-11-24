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

Controls (so far): **Esc** quits.
