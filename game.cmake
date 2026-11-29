# =============================================================================
# game.cmake: what NEON BULWARK adds to the engine's build
#
# Neon Bulwark is built ON Neon Kit (the engine, its own repository): the
# engine's CMakeLists.txt includes this file when this folder is named in
# NEON_GAMES. CMakeLists.txt here does that; or, from the engine's folder:
#
#     cmake -S . -B build-bulwark -G Ninja -DNEON_GAMES=/path/to/this/folder
#     cmake --build build-bulwark
#     ./build-bulwark/bulwark/neon_bulwark
#
# This file says what the game is called and which source files it has; the
# engine does the rest (its own code, the tuning bake, the tests, copying
# data and assets beside the program).
# =============================================================================

set(NEON_GAME_ID bulwark)          # the folder in the build tree, and the prefix of the test names
set(NEON_GAME_EXE neon_bulwark)
set(NEON_GAME_NEEDS_KIT 0.20.3)    # the oldest engine version this builds with (0.20.3: release files keep their paths)

# The game's own code. New .c files go in this list.
set(NEON_GAME_SOURCES
        game/backdrop.c
        game/barrier.c
        game/boss.c
        game/boss_attack.c
        game/boss_draw.c
        game/boss_shapes.c
        game/bullet.c
        game/carrier.c
        game/demo_bot.c
        game/dev.c
        game/difficulty.c
        game/enemy.c
        game/formation.c
        game/formation_dive.c
        game/formation_draw.c
        game/formation_entry.c
        game/hazard.c
        game/hooks.c
        game/howto_pages.c
        game/hud.c
        game/pickup.c
        game/player.c
        game/ship.c
        game/space.c
        game/storage.c
        game/upgrade.c
        game/wave.c
        game/wave_event.c
        game/wavegen.c
        game/weapon.c
        game/world.c
        game/world_boss.c
        game/world_collide.c
        game/world_draw.c
        game/world_enemies.c
        game/world_hazards.c
        game/world_powerups.c
)

# The game's own tests (tests/test_<name>.c), and the helpers every one of
# them links (tests/common.c: the real Classic waves, driving a World by hand).
set(NEON_GAME_TESTS world enemies walls stages powerups bonuses wavegen bosses audio bulwark)
set(NEON_GAME_TEST_SOURCES tests/common.c)

# The game's own tools (tools/<name>.c), built on request:
#     cmake --build <build> --target neon_bulwark_replay     a fingerprint of the rules (see tools/replay.c)
set(NEON_GAME_TOOLS replay)

# More folders of assets/ to copy beside the program (the engine copies
# sprites, backgrounds, music and sfx by itself): the planets.
set(NEON_GAME_ASSET_FOLDERS space)

# The Linux release (the engine's tools/release/package.sh, docs/MAKING_A_GAME.md
# section 11; what the game is and its controls: ABOUT.md). The licences that
# travel with the program and its art; each keeps its path from this folder in
# the release folder (a folder is copied whole): the code's licence (MIT) and
# the third-party notices at the top, and under assets/ the art and music's
# licence (CC BY-NC 4.0), how every asset was made, and the licences of the
# tools that made them.
set(NEON_GAME_RELEASE_FILES LICENSE THIRD-PARTY-NOTICES.md assets/LICENSE assets/SOURCES.md assets/licenses)
