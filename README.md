# Neon Bulwark

**Hold the line.** An 80s-style neon-vector space shooter for Linux, written from scratch in C17
with SDL3 (SDL_GPU on Vulkan): HDR bloom, six bosses, bonus stages, power-ups, upgrades, an
Endless mode, a Daily challenge, and a choice of generated sprites or pure vector graphics.

<p align="center">
  <img src="docs/media/gameplay.webp" alt="Wave 1: the formation flies in and the ship fights back behind neon walls" width="720">
</p>

The game was built by a human director and an AI coding agent working together: see
[How it was made](#how-it-was-made).

> **Built on Neon Kit.** Since 2026-11-28 this repository holds the GAME only: its code (`game/`), data, art, tests and tools.
> The engine (window, renderer, sound, menus, save files, the test runner) is Neon Kit, a separate repository, expected beside
> this folder as `../neon-kit` (or named with `-DNEON_KIT_DIR=`); it needs engine 0.20.3. `CMakeLists.txt` here builds the engine
> with this game in it; programs land in `build/kit/bulwark/`. The rules did not change in the move: the replay fingerprint
> (`neon_bulwark_replay`, 7 games) is the same. Where a document below describes an engine module (`src/core`, `src/render`,
> `src/audio`, `src/states`...), that code now lives in Neon Kit; `src/game/x` is `game/x` here.


## Screenshots

| | |
|---|---|
| ![Title screen](docs/media/title.jpg) | ![Launch screen: mode, difficulty and ship](docs/media/launch.jpg) |
| **Title** | **Launch:** mode, difficulty and ship |
| ![How to play](docs/media/how-to-play.jpg) | ![Achievements](docs/media/achievements.jpg) |
| **How to play**: eight pages on enemies, power-ups and bosses | **48 achievements** and lifetime stats |

### Bosses

Every fourth Classic wave is a boss with its own attacks and phases.

<p align="center">
  <img src="docs/media/boss-helix.webp" alt="The Helix Dreadnought boss" width="720">
</p>

| | | |
|---|---|---|
| ![Core Warden](docs/media/boss-warden.jpg) | ![Hive Carrier](docs/media/boss-hive.jpg) | ![Prism Lance](docs/media/boss-prism.jpg) |
| Core Warden | Hive Carrier | Prism Lance |
| ![Helix Dreadnought](docs/media/boss-helix.jpg) | ![Stinger Frigate](docs/media/boss-stinger.jpg) | ![Bastion](docs/media/boss-bastion.jpg) |
| Helix Dreadnought | Stinger Frigate | Bastion |

### Sprites or vectors

**Settings > Graphics** switches between generated neon sprites and pure vector shapes drawn by
the game itself. Same game, same seed, frame for frame: sprites on the left, vectors on the right.

<p align="center">
  <img src="docs/media/sprites-vs-vectors.webp" alt="The same boss fight in sprites (left) and vectors (right)" width="830">
</p>

| Sprites | Vectors |
|---|---|
| ![Wave 6 with sprites](docs/media/wave-sprites.jpg) | ![Wave 6 with vectors](docs/media/wave-vectors.jpg) |

### Bonus stages and Endless

<p align="center">
  <img src="docs/media/bonus-stage.webp" alt="A bonus stage: flights of enemies cross the screen and nothing shoots back" width="410">
  <img src="docs/media/endless.webp" alt="A generated Endless wave on Hard with a modifier" width="410">
</p>

After every boss comes a **bonus stage** (left): five flights cross the screen and nothing shoots
back. **Endless** (right) generates new waves every game, with modifiers and boss variants.

| | | |
|---|---|---|
| ![High-score tables](docs/media/high-scores.jpg) | ![Colour aid](docs/media/colour-aid.jpg) | ![CRT effect](docs/media/crt.jpg) |
| Top-10 tables per mode and difficulty | **Colour aid:** shots and danger by shape, not hue | Optional **CRT** effect |

## Download and play

Ready-to-run Linux builds are on the [Releases page](../../releases) (the first ones are alpha builds): download
`neon-bulwark-<version>-linux-x86_64.tar.gz`, unpack it and start `./neon-bulwark` in the folder. Nothing is
installed. It needs a 64-bit (x86_64) Linux PC with a Vulkan driver and a distribution from 2022 or newer (glibc 2.35:
Ubuntu 22.04, Debian 12, Fedora 36 and later). `./neon-bulwark --check` tests the computer without playing; the
README in the folder says what each distribution needs to install if it does not start.

## Building

**This game needs the [Neon Kit](https://github.com/frebbs/Neon-Kit) engine**, 0.20.3 or later (built and tested with 0.20.3),
in a folder named `neon-kit` beside this one. The engine is not copied into this repository and no version is pinned:
take its `main`. This repository's `CMakeLists.txt` builds the engine with this game in it.

Requirements: Linux, CMake 3.25+, a C17 compiler (GCC or Clang), SDL3, and `glslc` to compile the
shaders (Arch package `shaderc`). Ninja is optional.

```sh
git clone https://github.com/frebbs/Neon-Kit.git neon-kit      # the engine, beside the game
git clone https://github.com/frebbs/Neon-Bulwark.git
cd Neon-Bulwark
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release        # or -DNEON_KIT_DIR=/path/to/neon-kit for an engine elsewhere
cmake --build build
./build/kit/bulwark/neon_bulwark
```

Debug builds (`-DCMAKE_BUILD_TYPE=Debug`) include AddressSanitizer and UBSan, which report memory
errors with the file and line. To turn them off, pass `-DNEON_SANITIZE=OFF`.

**CLion:** open the project folder. CLion detects `CMakeLists.txt`, and the `neon_bulwark`
run configuration appears automatically.

## Controls

| Action | Keyboard | Gamepad |
|---|---|---|
| Move | ← → or A D | D-pad / left stick |
| Fire (one shot per press, max 3 on screen; rapid fire and level-3 weapons: hold) | Space or Z | A (bottom face button) / right shoulder |
| Use the selected stored special | Left Shift or X | X (left face button) |
| Choose a special slot (left / right) | Q / E | Left shoulder / Y |
| Pause (in game) | Esc | Start |
| Menus: choose / change a value | ↑ ↓ / ← → (or W S / A D) | D-pad / left stick |
| Menus: confirm | Enter, Space or Z | A |
| Menus: back | Esc or Backspace | B / Start |
| After game over | Space: play again, Esc: title | A / Start |
| New high score: initials | Type letters / digits, or ↑ ↓ to change a letter, ← → to move, Enter: next / OK, Backspace: back | D-pad, A, B |

Keys and gamepad buttons for moving, firing, the special slots and pause can be changed in
**Settings > Controls** (DEVICE switches between keyboard and gamepad; two per action; one used
elsewhere moves over; Backspace / the pad's Back empties a slot; the triggers LT / RT can be bound
too). The menu keys (arrows, Enter, Esc) and the pad's B, Start and Guide always work.

The game opens on the title screen (play, high scores, how to play, achievements, settings, quit).
PLAY opens the launch screen, where you choose the mode, difficulty and ship (left/right changes
each) and START. Leave the title alone for 25 seconds and the game plays a **demo** by itself;
press any key or button to get back. Losing window focus pauses the game.

## The game

### Modes and high scores
- **Classic** plays the hand-made waves in [data/waves/classic.txt](data/waves/classic.txt):
  24 waves meeting each of the six bosses once. Edit the file and rebuild to change them (a row
  ending in `<` or `>` slides on its own, `<<`/`>>` faster, `~` weaves up and down;
  `spread = 1.2` spaces a wave out; `entry = sides` (or `top`, `loop`, `cross`, `none`) sets
  how the enemies fly in; short rows are centred).
- **Endless** plays generated waves, different every game, with occasional modifiers (FAST MARCH,
  BARRAGE, NO COVER, DIVE STORM, LOW ORBIT; each raises the wave bonus) and boss variants.
- **Daily** plays today's generated waves: the same run for everyone all day.

Every mode and difficulty has a top-10 table (HIGH SCORES on the title; left / right: mode,
up / down: difficulty); the Daily tables only hold today's runs. A finished game that makes a table
asks for three initials. Cheated, slowed (game speed) and demo games never count.

If the invaders reach the bottom you lose a life and the wave starts again (with fresh walls).

### Enemies
Each wave flies in along curves before it starts marching; nobody shoots or dives until all are in
place, and an enemy shot on its way in scores double. Besides the Rays, Hexes, Shards, Divers,
Shielded, Splitters and Gunners, later waves bring **Escorts** (wingmen that dive beside a Diver
and fire once), **Teleporters** (blink into empty places in the formation; a ghost ring shows
where), **Kamikazes** (shake, then ram the ground where you were; an orange mark shows where) and
**Elites** (mini-bosses: ten hits, aimed bursts when their core glows, always drop a capsule).
Wave file letters: `R H S D O X G`, and `W T K E` for these four. HOW TO PLAY has a page on them.

**Wave events:** from wave 13 a wave may be interrupted (always with a warning first): a **meteor
shower** (shoot the rocks for points or get clear; marks show where they land), an **EMP** (every
enemy freezes and shields drop, but your power-up weapon goes too) or a **solar flare** (it burns
some enemies; hide in a wall's shade or your gun overheats for 3 seconds). Wave files:
`event = meteors` (or `emp`, `flare`).

### Power-ups, specials and upgrades
- **Weapons:** destroyed enemies sometimes drop a capsule; fly into it to catch it. **R** rapid
  fire (hold fire), **S** spread shot, **L** piercing laser. Each lasts 12 seconds (the bar at the
  bottom left); catching the same one again raises its level (up to 3) and refills the time.
  Bosses drop one each time they get angrier. Losing a life loses the weapon.
- **Specials** go into the 3 slots at the bottom right and are used when you choose (Shift / X):
  **O** shield (takes one hit for you), **D** drones (two helpers that fire for 15 s), **B** smart
  bomb (clears every enemy shot and hits every enemy once), **T** slow-mo (enemies at 40% speed for
  6 s), **W** repair (rebuilds the walls). Stored specials survive losing a life; active ones
  don't. With all slots full, a caught special is worth 250 points.
- **Upgrades:** after every boss you choose 1 of 3 upgrades (left / right, then fire) that last the
  rest of the run: faster ship, quicker shots, one more shot, longer power-ups, magnet, tougher
  walls, bigger storage (a 4th slot), lucky (more capsules), start shielded, medal value. Most can
  be taken 2 or 3 times; the tags at the top right show what you have.

### Bonuses
Quick kills build a **combo** (up to x8, shown beside the score; it breaks after 2 seconds without
a kill or when you lose a life). Gold **medals** fall from kills: each one caught in a row is worth
100 more (up to 2,000); letting one hit the ground breaks the chain. A gold **carrier** sometimes
crosses the top of the screen: two hits bring it down for 500 points and a capsule. **Extra lives**
at 20,000 points and every 50,000 after (up to 2 more than you start with), and the rare **1**
capsule is a 1-UP. Defeating a boss always drops a capsule.

**Bonus stage:** after every boss (and its upgrade pick), five flights of eight cross the screen on
curves and nothing shoots back. 100 points each, 1,000 more for a whole flight, 10,000 for all 40
(PERFECT). No combo and no capsules there; the walls come back with the next wave.

### Ships
Choose one on the launch screen. **Vanguard**: balanced. **Strider** (unlocked by defeating a
boss): 30% faster, a quicker gun, one life fewer. **Juggernaut** (unlocked by clearing wave 15):
20% slower, every weapon fires twin shots side by side (power-ups too), and it gets a shield at the
start of every wave and with every new ship after a lost life. A locked ship shows how to unlock it.

### Settings
**Settings > Accessibility:** REDUCE FLASHING (softer hit flashes and explosions, no fast
blinking), COLOUR AID (enemy shots become yellow arrows, bombs and danger marks get stripes and
crosses, beam warnings are dashed, so nothing depends on colour alone), GAME SPEED (100 / 85 /
70 %; a slowed game shows "NO HI SCORE" and its score isn't saved as a hi-score, achievements still
count), AUTO-FIRE (fire is held for you while playing), HUD SIZE (normal / large) and SCREEN SHAKE.

**Settings > Render:** 1080P (default: the game is drawn at 1920x1080 and scaled up to the screen,
lighter on big screens) or NATIVE (drawn at the screen's own resolution, up to 4K: sharpest).

Settings, achievement progress, stats and score tables are saved as readable text files in
`~/.local/share/neonbulwark/neon-bulwark/` (delete them to reset). The achievements screen has a
second page with lifetime statistics.

## For developers

**Developer cheats (Debug builds only)**, for testing later waves. Release builds don't contain
them (CMake option `NEON_DEV_CHEATS`, on by default, only affects Debug builds):

| Cheat | Key |
|---|---|
| The list of cheat keys | F1 |
| Game speed 1x, 2x, 4x, 1/2x | F4 |
| Clear the wave (on a boss wave: skip it) | F6 |
| Re-read `data/tuning.cfg` | F7 |
| Infinite lives on / off (dying costs nothing; if the invaders land, the wave restarts) | F9 |
| Skip to the next wave | F10 |
| All ships unlocked for this session (on the launch screen; a game in an unearned ship counts as cheated) | F8 |

A cheated game shows an orange "DEV" line under the hi-score. Its hi-score is never saved, not
even points scored before the cheat was switched on. Nothing that happens after the cheat is
switched on counts towards achievements; achievements earned before it are kept.

**Choosing the monitor:** on a multi-monitor desktop the game opens where the desktop puts it. To
pick one, set `NEON_DISPLAY` to a monitor number (the game logs the list at start-up) or part of
its name, e.g. `NEON_DISPLAY=2 ./build/kit/bulwark/neon_bulwark`. Fullscreen then also goes to that monitor.

**Benchmark:** `NEON_BENCH=1 ./build/kit/bulwark/neon_bulwark` runs about 2.5 minutes fullscreen with
vsync off, playing 10 scenes by itself, prints a frame-time report (lines starting with `BENCH`) and
quits. It reads no input and saves nothing. Use a Release build for real numbers.
(`NEON_BENCH_SECONDS=2` shortens it; `NEON_BENCH_WINDOW=1` keeps it in a window.)

**Frame capture (a Debug build):** `NEON_SCENE=bot NEON_CAPTURE=<scene> NEON_SNAP=<file> NEON_SNAP_REC=<start>,<seconds>`
plays one of the game's scenes by itself (`wave1`, `wave6`, `endless`, the six bosses, `bonus`) and
writes its frames as raw video, at a fixed 30 frames per second of game time; `NEON_SNAP_AT=3` saves
single frames instead. [tools/capture_media.sh](tools/capture_media.sh) records every animation and
screenshot in this README and encodes them with ffmpeg; the same seeds give the same footage every
time. Such a run reads no input and writes no player files.

**Tuning:** every gameplay number (speeds, timers, chances, sizes, scores, effects, layout) is in
[data/tuning.cfg](data/tuning.cfg), with what it means. Change a value and rebuild: every build,
Release too, plays the file's numbers (the build stops with a message if a name or value is wrong).
In a Debug build, **F7** re-reads the file while playing.

**Achievements** are defined in [data/achievements.txt](data/achievements.txt) (name,
description, which game event counts, how many, and optional filters such as minimum wave or
difficulty).

### Tests

```sh
ctest --test-dir build --output-on-failure
cmake --build build --target tidy          # clang-tidy with the project's .clang-tidy
cmake --build build --target neon_bulwark_replay   # a fingerprint of the rules, for refactoring
./build/kit/bulwark/neon_bulwark_replay            # (see tools/replay.c)
```

Eleven headless test programs (they share `tests/test_common.c`): `world` (sessions,
determinism, input, accessibility, the demo bot, balance, difficulty, progression), `enemies`
(formations, fly-ins, every enemy type), `walls` (walls, tiers, layouts, hazards), `stages`
(bonus stages, wave events, boss fights), `powerups` (weapons, capsules, drops, specials),
`bonuses` (combo, medals, extra lives, carrier, upgrades), `audio`, `systems` (save file,
menus, bindings, score tables), `achievements`, `wavegen` (wave file, generator, modes,
modifiers) and `bosses`. A twelfth, `sizes`, fails if a file or function grows past the size
limits in [CLAUDE.md](CLAUDE.md) (`tools/check_sizes.py`).

The code is commented for someone learning C: every file explains its job, and the comments
explain the *why*, especially pointers, ownership, lifetimes and memory. [ARCHITECTURE.md](ARCHITECTURE.md)
describes the modules, data flow and render passes; [DESIGN.md](DESIGN.md) the plan and milestones.

## Assets

Sprites, backgrounds and music are generated with a local ComfyUI and committed to `assets/`; the
build copies them next to the executable. How every asset was made (prompt, seed, model,
processing) is in [assets/SOURCES.md](assets/SOURCES.md). Helper scripts:

- `tools/process_sprite.py`: neon-on-black image -> trimmed RGBA sprite (alpha from brightness)
- `tools/gen_music.py` / `tools/make_loop.py`: ACE-Step 1.5 track -> seamless Ogg loop
- `tools/gen_sfx.py`: Stable Audio Open sound-effect candidates (not used: the synth won)
- `tools/make_stems.py`: the calm layer of a music loop (the loop without drums, bass at half),
  split with Demucs, for the adaptive music

If an asset is missing, the game logs it and falls back (vector shapes, no music).

## How it was made

**This game was built with AI, in the open.** The code was written by
[Claude Code](https://claude.com/claude-code) (Anthropic's coding agent) under the author's
direction: the author set the goals, made the design calls, played every build and approved each
milestone; the agent wrote the code, tests and docs. Every commit it worked on carries a
`Co-Authored-By: Claude` line, so the history shows exactly how the game grew, milestone by
milestone. [CLAUDE.md](CLAUDE.md) holds the working rules the agent followed (zero warnings,
sanitizers, tests for every rule, size limits, every number in `data/tuning.cfg`).

The sprites, backgrounds and music were generated with AI models (Z-Image-Turbo, ACE-Step 1.5)
and then selected, processed and edited by hand; the calm music layers were split from the loops
with Demucs (`htdemucs`); the sound effects are synthesised in code. Details:
[assets/SOURCES.md](assets/SOURCES.md), [assets/licenses/](assets/licenses/).

## Licence
- **Code** (source, tests, tools, shaders, data files): [MIT](LICENSE).
- **Art and music** (`assets/sprites`, `assets/backgrounds`, `assets/music`):
  [CC BY-NC 4.0](assets/LICENSE): free to share and adapt for non-commercial use, with credit.
- **Third-party code** (SDL3, stb): see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
