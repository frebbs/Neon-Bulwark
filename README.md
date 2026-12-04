> [!NOTE]
> **Deprecated and archived.** Neon Bulwark was built on Neon Kit, which now continues as the
> [PerDia Arcade Engine](https://github.com/frebbs/PerDia-Arcade-Engine) (and the lit 3D
> [PerDia Engine](https://github.com/frebbs/PerDia-Engine)). This game is no longer developed; the code and any
> releases stay here for reference.

<h1 align="center">N E O N &nbsp; B U L W A R K</h1>

<p align="center"><b>Hold the line.</b> An 80s-style neon-vector space shooter: a formation flies in and marches down, and your ship holds the line from behind neon walls.</p>

<p align="center">
  <img src="docs/media/bulwark-gameplay.webp" alt="Wave 1: the formation flies in and the ship fights back from behind neon walls" width="800"><br>
  <sub>Classic, wave 1: the formation marches over the walls while quick kills raise the combo beside the score.</sub>
</p>

<p align="center"><sub>C17 &middot; SDL3 &middot; SDL_GPU on Vulkan &middot; Linux &middot; built on <a href="https://github.com/frebbs/Neon-Kit">Neon Kit</a></sub></p>

---

An 80s-style neon-vector space shooter: a formation flies in along curves and marches down on you, and your ship holds
the line from behind neon walls that break under fire. Twenty-four hand-made waves meet six bosses, each with its own
attacks and phases; after every boss you pick an upgrade and fly a bonus stage. Power-ups, three special slots, combos
and medal chains, three ships, Classic, Endless and Daily modes, four difficulties and forty-eight achievements.
Generated neon sprites, or pure vector shapes drawn by the game itself (Settings > Graphics).

Written from scratch in C with HDR bloom, and drawn at 1080p or the screen's own resolution up to 4K. The sister game
to [Neon Thicket](https://github.com/frebbs/Neon-Thicket): both are built on the same engine, and made the same way.

## ▸ Download and play

Ready-to-run Linux builds are on the [Releases page](../../releases): download
`neon-bulwark-<version>-linux-x86_64.tar.gz`, unpack it (`tar -xzf ...`) and start `./neon-bulwark` in the folder it
makes. Nothing is installed and nothing needs building. It needs a 64-bit (x86_64) Linux PC, a graphics card with a
**Vulkan** driver, and a distribution from 2022 or newer (glibc 2.35: Ubuntu 22.04, Debian 12, Fedora 36 and later).
`./neon-bulwark --check` tests the computer without playing (exit code 0: it runs here); the README in the folder
says what each distribution needs to install if it does not. The releases are **alphas** (0.x) until 1.0.

## ▸ Controls

**Controls:** ← → or A / D move, Space or Z fires, Left Shift or X uses the selected special, Q / E choose a special
slot, Esc pauses. A gamepad works too (the left stick or the d-pad moves, A fires, X uses a special); keys and buttons
can be changed in Settings > Controls. Leave it at the title and it plays a demo by itself.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Move | ← → or A / D | D-pad or left stick |
| Fire (one shot per press, at most 3 on screen; rapid fire and level-3 weapons: hold) | Space or Z | A (bottom face button) or right shoulder |
| Use the selected special | Left Shift or X | X (left face button) |
| Previous / next special slot | Q / E | Left shoulder / Y |
| Pause (in game) | Esc | Start |
| Menus: choose / change a value | ↑ ↓ / ← → (or W S / A D) | D-pad or left stick |
| Menus: confirm | Enter, Space or Z | A |
| Menus: back | Esc or Backspace | B or Start |
| After game over | Space: play again, Esc: title | A / Start |
| New high score: initials | type letters and digits, or ↑ ↓ to change a letter, ← → to move, Enter: next / OK, Backspace: back | D-pad, A, B |

Moving, firing, the special slots and pause can be rebound in **Settings > Controls** (DEVICE switches between
keyboard and gamepad; two keys or buttons per action; one used elsewhere moves over; Backspace or the pad's Back
empties a slot; the triggers LT / RT can be bound too). The menu keys (arrows, Enter, Esc) and the pad's B, Start and
Guide always work. HOW TO PLAY on the title screen explains the rest in the game.

The game opens on the title screen (play, how to play, high scores, achievements, settings, quit). PLAY opens the
launch screen, where left / right choose the mode, difficulty and ship, then START. Leave the title alone for 25 seconds
and the game plays a **demo** by itself; press any key or button to get back. Losing window focus pauses the game.

## ▸ The game

### Waves and walls
Each wave flies in along curves before it starts marching; nobody shoots or dives until all are in place, and an enemy
shot on its way in scores double. Besides the Rays, Hexes, Shards, Divers, Shielded, Splitters and Gunners, later waves
bring **Escorts** (wingmen that dive beside a Diver and fire once), **Teleporters** (blink into empty places in the
formation; a ghost ring shows where), **Kamikazes** (shake, then ram the ground where you were; an orange mark shows
where) and **Elites** (mini-bosses: ten hits, aimed bursts when their core glows, always drop a capsule). If the
invaders reach the bottom you lose a life and the wave starts again, with fresh walls.

The **walls** are made of small cells that shots from both sides chip away, and bombs, missiles, mines and meteors blow
holes in. They get better as the waves go on (Grid, Reinforced, Phase: your shots pass up through it, Aegis: it also
stops the Warden's laser), come in different layouts (Outposts, Bulwark, Citadel, whose cells grow back), and on later
waves the whole row slides from side to side.

**Wave events:** from wave 13 a wave may be interrupted, always with a warning first: a **meteor shower** (shoot the
rocks for points or get clear; marks show where they land), an **EMP** (every enemy freezes and shields drop, but your
power-up weapon goes too) or a **solar flare** (it burns some enemies; hide in a wall's shade or your gun overheats for
3 seconds).

### Bosses
<p align="center">
  <img src="docs/media/bulwark-boss-helix.webp" alt="The Helix Dreadnought sprays spirals of shots over the walls" width="800"><br>
  <sub>The Helix Dreadnought, Classic wave 16 on Hard: spirals of shots, and a bar that changes colour with each phase.</sub>
</p>

Every fourth Classic wave is a boss with its own attacks and phases; each one drops a capsule as it gets angrier and
always one when it falls. Endless brings them back as variants.

<table>
  <tr>
    <td width="33%"><img src="docs/media/bulwark-boss-warden.jpg" alt="The Core Warden over four green walls"><br><sub><b>Core Warden:</b> wave 4; its laser burns through the walls.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-boss-hive.jpg" alt="The Hive Carrier over magenta walls"><br><sub><b>Hive Carrier:</b> wave 8.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-boss-prism.jpg" alt="The Prism Lance firing a fan of shots"><br><sub><b>Prism Lance:</b> wave 12.</sub></td>
  </tr>
  <tr>
    <td width="33%"><img src="docs/media/bulwark-boss-helix.jpg" alt="The Helix Dreadnought and its spiral of shots"><br><sub><b>Helix Dreadnought:</b> wave 16.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-boss-stinger.jpg" alt="The Stinger Frigate over gold Aegis walls"><br><sub><b>Stinger Frigate:</b> wave 20.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-boss-bastion.jpg" alt="The Bastion over gold walls"><br><sub><b>Bastion:</b> wave 24, behind a ring of shields.</sub></td>
  </tr>
</table>

### Upgrades and bonus stages
<p align="center">
  <img src="docs/media/bulwark-bonus-stage.webp" alt="A bonus stage: flights of enemies cross the screen and nothing shoots back" width="800"><br>
  <sub>A bonus stage after the first boss: flights of eight cross on curves, and nothing shoots back.</sub>
</p>

After every boss you choose 1 of 3 **upgrades** (left / right, then fire) that last the rest of the run: faster ship,
quicker shots, one more shot, longer power-ups, magnet, tougher walls, bigger storage (a 4th slot), lucky (more
capsules), start shielded, medal value. Most can be taken 2 or 3 times; the tags at the top right show what you have.

Then comes the **bonus stage**: five flights of eight cross the screen and nothing shoots back. 100 points each, 1,000
more for a whole flight, 10,000 for all 40 (PERFECT). No combo and no capsules there; the walls come back with the next
wave.

### Power-ups, specials and bonuses
- **Weapons:** destroyed enemies sometimes drop a capsule; fly into it to catch it. **R** rapid fire (hold fire), **S**
  spread shot, **L** piercing laser. Each lasts 12 seconds (the bar at the bottom left); catching the same one again
  raises its level (up to 3) and refills the time. Losing a life loses the weapon.
- **Specials** go into the 3 slots at the bottom right and are used when you choose (Shift / X): **O** shield (takes
  one hit for you), **D** drones (two helpers that fire for 15 s), **B** smart bomb (clears every enemy shot and hits
  every enemy once), **T** slow-mo (enemies at 40% speed for 6 s), **W** repair (rebuilds the walls). Stored specials
  survive losing a life; active ones don't. With all slots full, a caught special is worth 250 points.
- Quick kills build a **combo** (up to x8, shown beside the score; it breaks after 2 seconds without a kill or when you
  lose a life). Gold **medals** fall from kills: each one caught in a row is worth 100 more (up to 2,000); letting one
  hit the ground breaks the chain. A gold **carrier** sometimes crosses the top of the screen: two hits bring it down
  for 500 points and a capsule. **Extra lives** at 20,000 points and every 50,000 after (up to 2 more than you start
  with), and the rare **1** capsule is a 1-UP.

### Modes and high scores
- **Classic** plays the 24 hand-made waves in [data/waves/classic.txt](data/waves/classic.txt), meeting each of the six
  bosses once. Edit the file and rebuild to change them (a row ending in `<` or `>` slides on its own, `<<` / `>>`
  faster, `~` weaves up and down; `spread = 1.2` spaces a wave out; `entry = sides` (or `top`, `loop`, `cross`,
  `none`) sets how the enemies fly in; short rows are centred; enemy letters `R H S D O X G`, and `W T K E` for the
  later four; `event = meteors` (or `emp`, `flare`), `walls =` and `layout =` name a wave event, a wall tier and a
  layout).
- **Endless** plays generated waves, different every game, with occasional modifiers (FAST MARCH, BARRAGE, NO COVER,
  DIVE STORM, LOW ORBIT, SHIFTING COVER; each raises the wave bonus) and boss variants.
- **Daily** plays today's generated waves: the same run for everyone all day.

<p align="center">
  <img src="docs/media/bulwark-endless.jpg" alt="An Endless wave on Hard with the LOW ORBIT modifier" width="800"><br>
  <sub>Endless on Hard, wave 14: a generated formation with the LOW ORBIT modifier, a combo and a medal chain running.</sub>
</p>

Every mode and difficulty (Easy, Normal, Hard, Insane) has a top-10 table (HIGH SCORES on the title; left / right:
mode, up / down: difficulty); the Daily tables only hold today's runs. A finished game that makes a table asks for three
initials. Cheated, slowed (game speed) and demo games never count.

### Ships
Choose one on the launch screen. **Vanguard**: balanced. **Strider** (unlocked by defeating a boss): 30% faster, a
quicker gun, one life fewer. **Juggernaut** (unlocked by clearing wave 15): 20% slower, every weapon fires twin shots
side by side (power-ups too), and it gets a shield at the start of every wave and with every new ship after a lost life.
A locked ship shows how to unlock it.

### Sprites, vectors and the picture
<p align="center">
  <img src="docs/media/bulwark-sprites-vs-vectors.webp" alt="The same boss fight in sprites (left) and vectors (right)" width="800"><br>
  <sub>The same fight, same seed, frame for frame: generated neon sprites on the left, the game's own vector shapes on the right.</sub>
</p>

**Settings > Graphics** switches between generated neon sprites and pure vector shapes drawn by the game itself.
**Settings > Render:** 1080P (default: the game is drawn at 1920x1080 and scaled up to the screen, lighter on big
screens) or NATIVE (drawn at the screen's own resolution, up to 4K: sharpest). An optional CRT effect, glow and
backgrounds can be turned on and off.

<table>
  <tr>
    <td width="50%"><img src="docs/media/bulwark-colour-aid.jpg" alt="The Helix fight with colour aid: enemy shots as yellow arrows"><br><sub><b>Colour aid:</b> enemy shots become yellow arrows and the boss bar names its phase, so nothing depends on colour alone.</sub></td>
    <td width="50%"><img src="docs/media/bulwark-crt.jpg" alt="Wave 6 with the CRT effect"><br><sub><b>CRT:</b> the optional CRT effect, wave 6.</sub></td>
  </tr>
</table>

## ▸ Features

| | |
|---|---|
| **Play** | 24 hand-made waves, six bosses with phases, upgrades and a bonus stage after every boss, wave events, walls that break and get better |
| **Modes** | Classic, Endless (generated waves, modifiers, boss variants) and Daily; four difficulties; three ships |
| **Scores** | top-10 tables per mode and difficulty, combos, medal chains, extra lives, 48 achievements and lifetime stats |
| **Graphics** | HDR bloom; generated neon sprites or pure vector shapes; 1080p or native up to 4K; optional CRT effect; a living space backdrop of stars, planets and nebulae |
| **Sound** | generated music that calms and rises with the game; synthesised sound effects |
| **Accessibility** | REDUCE FLASHING (softer hit flashes and explosions, no fast blinking), COLOUR AID (shots, bombs, danger marks and beam warnings by shape, not hue), GAME SPEED (100 / 85 / 70 %; a slowed game's score is not a hi-score, achievements still count), AUTO-FIRE, HUD SIZE (normal / large) and SCREEN SHAKE (Settings > Accessibility) |
| **Settings** | rebindable keys and gamepad buttons; graphics, glow, background, CRT, fullscreen, volume and music; saved as readable text files in `~/.local/share/neonbulwark/neon-bulwark/` (delete them to reset) |

## ▸ Screens

<table>
  <tr>
    <td width="33%"><img src="docs/media/bulwark-title.jpg" alt="The title screen: NEON BULWARK, HOLD THE LINE, and the menu"><br><sub><b>Title:</b> the menu, with the best score of the last table played.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-launch.jpg" alt="The launch screen with mode, difficulty and ship"><br><sub><b>Launch:</b> mode, difficulty and ship.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-how-to-play.jpg" alt="The first HOW TO PLAY page: the keys and the walls"><br><sub><b>How to play:</b> eight pages on the keys, enemies, power-ups and bosses.</sub></td>
  </tr>
  <tr>
    <td width="33%"><img src="docs/media/bulwark-achievements.jpg" alt="The achievements list with 24 of 48 unlocked"><br><sub><b>Achievements:</b> 48 of them, and a second page of lifetime stats.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-high-scores.jpg" alt="The Classic Normal top-10 table"><br><sub><b>High scores:</b> a top-10 table per mode and difficulty.</sub></td>
    <td width="33%"><img src="docs/media/bulwark-settings.jpg" alt="The settings screen: graphics, background, glow, CRT, volume, music, fullscreen, render"><br><sub><b>Settings:</b> the picture and sound, with ACCESSIBILITY and CONTROLS below.</sub></td>
  </tr>
</table>

## ▸ What's new

**0.2.0** (2026-11-29): built on Neon Kit 0.24. The game plays exactly as before; code that grew in it (the walls'
cells, the bullet pools, the starfield, the combo and shake, the HUD helpers) now comes from the engine, the README's
pictures are made by the engine's media tool, and this README follows the engine's standard.

**0.1.0** (2026-11-29): the first alpha, a Linux release tarball: 24 Classic waves and six bosses, Endless and Daily,
three ships, four difficulties and 48 achievements.

All changes: [CHANGELOG.md](CHANGELOG.md).

## ▸ Build from source

**This game needs the [Neon Kit](https://github.com/frebbs/Neon-Kit) engine, 0.24 or later,** in a folder named
`neon-kit` beside this one (or anywhere, named with `-DNEON_KIT_DIR=`). The engine is not copied into this repository
and no version is pinned: take its `main`. This repository's `CMakeLists.txt` builds the engine with this game in it.

Requirements: Linux, CMake 3.25+, a C17 compiler (GCC or Clang), SDL3, Python 3, `glslc` or `glslangValidator` for
the shaders (Arch package `shaderc`), and Ninja.

```sh
git clone https://github.com/frebbs/Neon-Kit.git neon-kit      # the engine, beside the game
git clone https://github.com/frebbs/Neon-Bulwark.git
cd Neon-Bulwark
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release        # or -DNEON_KIT_DIR=/path/to/neon-kit for an engine elsewhere
cmake --build build
./build/kit/bulwark/neon_bulwark
```

The program lands in `build/kit/bulwark/`, with its data and assets beside it. Debug builds
(`-DCMAKE_BUILD_TYPE=Debug`) include AddressSanitizer and UBSan, which report memory errors with the file and line;
`-DNEON_SANITIZE=OFF` turns them off. **CLion:** open the folder; the `neon_bulwark` run configuration appears by
itself.

## ▸ For developers

### Tests

```sh
ctest --test-dir build --output-on-failure
cmake --build build --target tidy                  # clang-tidy with the project's .clang-tidy
cmake --build build --target neon_bulwark_replay   # a fingerprint of the rules, for refactoring
cd build/kit/bulwark && ./neon_bulwark_replay      # (see tools/replay.c)
```

The game's ten headless test programs share `tests/common.c`: `world` (sessions, determinism, input, accessibility,
the demo bot, balance, difficulty, progression), `enemies` (formations, fly-ins, every enemy type), `walls` (walls,
tiers, layouts, hazards), `stages` (bonus stages, wave events, boss fights), `powerups` (weapons, capsules, drops,
specials), `bonuses` (combo, medals, extra lives, carrier, upgrades), `wavegen` (wave file, generator, modes,
modifiers), `bosses`, `audio`, and `bulwark` (this game's save folder, bindings, sounds, achievements and files).
The engine adds its own tests run with this game's lists, a check that every tuned name and value is valid, a check of
`docs/media/shots.cfg`, and `sizes`, which fails if a file or function grows past the limits in [CLAUDE.md](CLAUDE.md).
The replay tool plays seven fixed games and prints a hash of everything that happened: a refactor must not change it.

### Tuning and achievements
Every gameplay number (speeds, timers, chances, sizes, scores, effects, layout) is in [data/tuning.cfg](data/tuning.cfg),
with what it means. Change a value and rebuild: every build, Release too, plays the file's numbers (the build stops with
a message if a name or value is wrong). In a Debug build, **F7** re-reads the file while playing. Achievements are
defined in [data/achievements.txt](data/achievements.txt) (name, description, which game event counts, how many, and
optional filters such as minimum wave or difficulty).

### Debug cheats
For testing later waves; Release builds don't contain them (CMake option `NEON_DEV_CHEATS`, on by default, only
affects Debug builds).

| Cheat | Key |
|---|---|
| The list of cheat keys | F1 |
| Game speed 1x, 2x, 4x, 1/2x | F4 |
| Clear the wave (on a boss wave: skip it) | F6 |
| Re-read `data/tuning.cfg` | F7 |
| All ships unlocked for this session (on the launch screen; a game in an unearned ship counts as cheated) | F8 |
| Infinite lives on / off (dying costs nothing; if the invaders land, the wave restarts) | F9 |
| Skip to the next wave | F10 |

A cheated game shows an orange "DEV" line under the hi-score. Its hi-score is never saved, not even points scored
before the cheat was switched on. Nothing that happens after the cheat is switched on counts towards achievements;
achievements earned before it are kept.

### Scenes and snapshots
A Debug build (or a media build, below) can start straight into a scene and save frames. Such a run reads no keyboard
or gamepad and writes no player files.

| Variable | What it does |
|---|---|
| `NEON_SCENE=bot` | the attract-mode demo: the bot plays (also `play`, `launch`, `howto`, `achievements`, `scores`, `controls`, `settings`) |
| `NEON_WAVE=N`, `NEON_MODE=endless` | jump to a wave; choose the mode |
| `NEON_VECTORS=1`, `NEON_CRT=1`, `NEON_COLOUR_AID=1` | vector graphics, the CRT effect, the colour aid |
| `NEON_NO_DEMO_LABEL=1` | hide the DEMO line |
| `NEON_SNAP=<file> NEON_SNAP_AT=3,8` | save single frames at those seconds of game time (`NEON_SNAP_REC=<start>,<seconds>`: a recording) |
| `NEON_CAPTURE=<scene>` (this game's, with `NEON_SCENE=bot`) | one of the README's fixed games: `wave1`, `wave6`, `endless`, `warden`, `hive`, `prism`, `helix`, `stinger`, `bastion`, `bonus` |

**Choosing the monitor:** set `NEON_DISPLAY` to a monitor number (the game logs the list at start-up) or part of its
name, e.g. `NEON_DISPLAY=2 ./build/kit/bulwark/neon_bulwark`. Fullscreen then also goes to that monitor.

**Benchmark:** `NEON_BENCH=1 ./build/kit/bulwark/neon_bulwark` runs about 2.5 minutes fullscreen with vsync off,
playing 10 scenes by itself, prints a frame-time report (lines starting with `BENCH`) and quits. It reads no input and
saves nothing. Use a Release build for real numbers (`NEON_BENCH_SECONDS=2` shortens it; `NEON_BENCH_WINDOW=1` keeps
it in a window).

### The README's media
Every picture and clip here is listed in [docs/media/shots.cfg](docs/media/shots.cfg) and made by the engine's media
tool, on a throwaway profile started from `docs/media/profile/` (made-up scores and achievements); the same file gives
the same footage every time:

```sh
cmake -S . -B build-media -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEON_MEDIA=ON && cmake --build build-media
../neon-kit/tools/capture_media.py docs/media/shots.cfg build-media/kit/bulwark/neon_bulwark   # --only gameplay,title for some
```

### Documents

| Document | What it holds |
|---|---|
| [DESIGN.md](DESIGN.md) | the plan: goals, features, milestones |
| [ARCHITECTURE.md](ARCHITECTURE.md) | as built: modules, data flow, memory ownership, the engine pieces the game uses |
| [TECH_DEBT.md](TECH_DEBT.md) | known shortcuts and compromises, with planned fixes |
| [CLAUDE.md](CLAUDE.md) | the working rules: zero warnings, sanitizers, tests for every rule, size limits, every number in `data/tuning.cfg` |
| [CHANGELOG.md](CHANGELOG.md) | what each version changed |

The code is commented for someone learning C: every file explains its job, and the comments explain the *why*,
especially pointers, ownership, lifetimes and memory.

## ▸ How it is made

The game was built by a human director and an AI coding agent working together, in the open. The code was written by
[Claude Code](https://claude.com/claude-code) under the director's guidance: the director set the goals, made the design
calls, played every build and approved each milestone; the agent wrote the code, tests and docs. Every commit it worked
on carries a `Co-Authored-By: Claude` line, so the history shows how the game grew, milestone by milestone.
[CLAUDE.md](CLAUDE.md) holds the working rules the agent followed.

The sprites, backgrounds, planets and music were generated with AI models on a local ComfyUI (Z-Image-Turbo, ACE-Step
1.5) and then selected, processed and edited by hand; the calm music layers were split from the loops with Demucs
(`htdemucs`); the sound effects are synthesised in code. How every asset was made (prompt, seed, model, processing) is
in [assets/SOURCES.md](assets/SOURCES.md). Helper scripts: `tools/process_sprite.py` (neon-on-black image to a trimmed
RGBA sprite, alpha from brightness), `tools/gen_music.py` and `tools/make_loop.py` (an ACE-Step track to a seamless Ogg
loop), `tools/make_stems.py` (the calm layer of a loop), `tools/cutout.py` (the planets), `tools/gen_sfx.py` (Stable
Audio Open candidates; not used, the synth won). If an asset is missing, the game logs it and falls back (vector shapes,
no music).

## ▸ Licence and credits

- **Code** (source, tests, tools, data files): [MIT](LICENSE).
- **Art and music** (`assets/sprites`, `assets/backgrounds`, `assets/music`):
  [CC BY-NC 4.0](assets/LICENSE): free to share and adapt for non-commercial use, with credit. Prompts, seeds and models
  are in [assets/SOURCES.md](assets/SOURCES.md); the models' licences in [assets/licenses/](assets/licenses/).
- **Third-party code** (SDL3, stb): [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Built on [Neon Kit](https://github.com/frebbs/Neon-Kit).
