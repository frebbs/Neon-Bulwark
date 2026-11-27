# Neon Bulwark

An 80s-style neon space shooter for Linux, written in C with SDL3.
See [DESIGN.md](DESIGN.md) for the full plan and milestones.

## Building

Requirements: CMake 3.25+, a C17 compiler (GCC or Clang), and SDL3.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/neon_bulwark
```

**CLion:** open the project folder. CLion detects `CMakeLists.txt`, and the `neon_bulwark`
run configuration appears automatically.

Debug builds include AddressSanitizer and UBSan, which report memory errors with the
file and line. To turn them off, pass `-DNEON_SANITIZE=OFF`.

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
**Modes and high scores (M13):** the launch screen offers CLASSIC (the hand-made waves), ENDLESS
(new waves every game) and DAILY (today's waves, the same run for everyone all day). Every mode and
difficulty has a top-10 table (HIGH SCORES on the title; left / right: mode, up / down: difficulty);
the Daily tables only hold today's runs. A finished game that makes a table asks for three initials.
Cheated, slowed (game speed) and demo games never count. Tables are kept in `scores.cfg` next to the save file.
**Stats:** the achievements screen has a second page (left / right) with lifetime statistics. **How to play** on the
title screen explains enemies, power-ups, specials, bonuses and bosses.

**Developer cheats (Debug builds only)**, for testing later waves. Release builds don't contain
them (CMake option `NEON_DEV_CHEATS`, on by default, only affects Debug builds):

| Cheat | Key |
|---|---|
| Infinite lives on / off (dying costs nothing; if the invaders land, the wave restarts) | F9 |
| Skip to the next wave | F10 |
| All ships unlocked for this session (on the launch screen; a game in an unearned ship counts as cheated) | F8 |

A cheated game shows an orange "DEV" line under the hi-score. Its hi-score is never saved, not
even points scored before the cheat was switched on. Nothing that happens after the cheat is
switched on counts towards achievements; achievements earned before it are kept.

The game opens on the title screen (play, how to play, achievements, settings, quit). PLAY opens the launch
screen, where you choose the mode, difficulty and ship (left/right changes each) and START.
Leave the title alone for 25 seconds and the game plays a **demo** by itself; press any key or
button to get back.

**Settings > Accessibility:** REDUCE FLASHING (softer hit flashes and explosions, no fast
blinking), COLOUR AID (enemy shots become yellow arrows, bombs and danger marks get stripes and
crosses, beam warnings are dashed, so nothing depends on colour alone), GAME SPEED (100 / 85 /
70 %; a slowed game shows "NO HI SCORE" and its score isn't saved as a hi-score, achievements still
count), AUTO-FIRE (fire is held for you while playing), HUD SIZE (normal / large) and SCREEN SHAKE.

**Settings > Render:** 1080P (default: the game is drawn at 1920x1080 and scaled up to the screen,
lighter on big screens) or NATIVE (drawn at the screen's own resolution, up to 4K: sharpest).
Modes: **Classic** plays the hand-made waves in [data/waves/classic.txt](data/waves/classic.txt)
(24 waves meeting each of the six bosses once; edit the file and rebuild to change them; a row
ending in `<` or `>` slides on its own, `<<`/`>>` faster, `~` weaves up and down; `spread = 1.2` spaces a
wave out; `entry = sides` (or `top`, `loop`, `cross`, `none`) sets how the enemies fly in; short rows are centred); **Endless** plays generated waves, different every game, with occasional modifiers (FAST MARCH,
BARRAGE, NO COVER, DIVE STORM, LOW ORBIT; each raises the wave bonus) and boss variants.
**Power-ups:** destroyed enemies sometimes drop a capsule; fly into it to catch it. **R** rapid fire
(hold fire), **S** spread shot, **L** piercing laser. Each lasts 12 seconds (the bar at the bottom
left); catching the same one again raises its level (up to 3) and refills the time. Bosses drop one each time they get angrier. Losing a life loses the weapon.
**Entrances:** each wave flies in along curves before it starts marching; nobody shoots or dives
until all are in place, and an enemy shot on its way in scores double.
**Enemies (M11):** besides the Rays, Hexes, Shards, Divers, Shielded, Splitters and Gunners, later
waves bring **Escorts** (wingmen that dive beside a Diver and fire once), **Teleporters** (blink into
empty places in the formation; a ghost ring shows where), **Kamikazes** (shake, then ram the ground
where you were; an orange mark shows where) and **Elites** (mini-bosses: ten hits, aimed bursts
when their core glows, always drop a capsule). Wave file letters: `R H S D O X G`, and `W T K E` for
these four. HOW TO PLAY has a page on them.
**Bonus stage:** after every boss (and its upgrade pick) comes a bonus stage: five flights of eight
cross the screen on curves and nothing shoots back. 100 points each, 1,000 more for a whole flight,
10,000 for all 40 (PERFECT). No combo and no capsules there; the walls come back with the next wave.
**Ships:** choose one on the launch screen (SHIP). **Vanguard**: balanced. **Strider** (unlocked by
defeating a boss): 30% faster, a quicker gun, one life fewer. **Juggernaut** (unlocked by clearing
wave 15): 20% slower, every weapon fires twin shots side by side (power-ups too), and it gets a shield at
the start of every wave and with every new ship after a lost life. A
locked ship shows how to unlock it. The hi-score tables are shared by all ships.
**Wave events:** from wave 13 a wave may be interrupted (always with a warning first): a **meteor
shower** (shoot the rocks for points or get clear; marks show where they land), an **EMP** (every
enemy freezes and shields drop, but your power-up weapon goes too) or a **solar flare** (it burns
some enemies; hide in a wall's shade or your gun overheats for 3 seconds). Wave files: `event = meteors`
(or `emp`, `flare`).
**Bonuses:** quick kills build a **combo** (up to x8, shown beside the score; it breaks after 2
seconds without a kill or when you lose a life). Gold **medals** fall from kills: each one caught in
a row is worth 100 more (up to 2,000); letting one hit the ground breaks the chain. A gold
**carrier** sometimes crosses the top of the screen: two hits bring it down for 500 points and a
capsule. **Extra lives** at 20,000 points and every 50,000 after (up to 2 more than you start
with), and the rare **1** capsule is a 1-UP. Defeating a boss always drops a capsule.
**Upgrades:** after every boss you choose 1 of 3 upgrades (left / right, then fire) that last the
rest of the run: faster ship, quicker shots, one more shot, longer power-ups, magnet, tougher walls,
bigger storage (a 4th slot), lucky (more capsules), start shielded, medal value. Most can be taken
up to 2 or 3 times; the tags at the top right show what you have.
**Specials** go into the 3 slots at the bottom right and are used when you choose (Shift / X):
**O** shield (takes one hit for you), **D** drones (two helpers that fire for 15 s), **B** smart bomb
(clears every enemy shot and hits every enemy once), **T** slow-mo (enemies at 40% speed for 6 s),
**W** repair (rebuilds the walls). Stored specials survive losing a life; active ones don't. With
all slots full, a caught special is worth 250 points.
If the invaders reach the bottom you lose a life and the wave starts again (with fresh walls).
Losing window focus pauses the game. Settings and the hi-score per mode and difficulty are saved to
`~/.local/share/neonbulwark/neon-bulwark/save.cfg`, and achievement progress to
`achievements.cfg` in the same folder (readable text files; delete them to reset).

### Choosing the monitor

On a multi-monitor desktop the game opens where the desktop puts it (on KDE, the monitor under
the mouse). To pick one, set `NEON_DISPLAY` to a monitor number (the game logs the list at
start-up) or part of its name, e.g. `NEON_DISPLAY=2 ./build/neon_bulwark` or `NEON_DISPLAY=ABC1234567` (a serial number). Fullscreen then
also goes to that monitor.

### Benchmark
`NEON_BENCH=1 ./build/neon_bulwark` runs about 2.5 minutes fullscreen with vsync off, playing 10
scenes by itself, prints a frame-time report (lines starting with `BENCH`) and quits. It saves nothing, so it
doesn't change your settings. Use a Release
build for real numbers (`-DCMAKE_BUILD_TYPE=Release`); Debug adds the sanitizers' overhead.

## Achievements

Achievements are defined in [data/achievements.txt](data/achievements.txt) (name, description,
which game event counts, how many, and optional filters such as minimum wave or difficulty).
The build copies `data/` next to the executable; edit the file and rebuild to change them.

## Tests

```sh
ctest --test-dir build --output-on-failure
```

Eleven headless test programs (M14 split the big ones by topic; they share `tests/test_common.c`):
`world` (sessions, determinism, input, accessibility, the demo bot, balance, difficulty, progression),
`enemies` (formations, fly-ins, every enemy type), `walls` (walls, tiers, layouts, hazards),
`stages` (bonus stages, wave events, boss fights), `powerups` (weapons, capsules, drops, specials),
`bonuses` (combo, medals, extra lives, carrier, upgrades), `audio`, `systems` (save file, menus,
bindings, score tables), `achievements`, `wavegen` (wave file, generator, modes, modifiers) and
`bosses`. A twelfth, `sizes`, fails if a file or function grows past the limits in CLAUDE.md
(`tools/check_sizes.py`).

**Tuning the game (M15):** every gameplay number (speeds, timers, chances, sizes, scores) is in
[data/tuning.cfg](data/tuning.cfg), with what it means. Change a value and rebuild: every build,
Release too, plays the file's numbers (the build stops with a message if a name or value is wrong).
In a Debug build, **F7** re-reads the file while playing, to try a number before rebuilding.

Two more tools (not part of the normal build):

```sh
cmake --build build --target tidy          # clang-tidy with the project's .clang-tidy
cmake --build build --target neon_replay   # a fingerprint of the rules, for refactoring
./build/neon_replay                        # (see tools/replay.c)
```

Also requires `glslc` (Arch package `shaderc`) to compile shaders.

## Assets

Sprites, background and music are generated with the local ComfyUI and committed to
`assets/`; the build copies them next to the executable. How every asset was made (prompt,
seed, model, processing) is in [assets/SOURCES.md](assets/SOURCES.md). Helper scripts:

- `tools/process_sprite.py`: neon-on-black image -> trimmed RGBA sprite (alpha from brightness)
- `tools/gen_music.py` / `tools/make_loop.py`: ACE-Step 1.5 track -> seamless Ogg loop
- `tools/gen_sfx.py`: Stable Audio Open sound-effect candidates (not used: the synth won)
- `tools/make_stems.py`: the calm layer of a music loop (the loop without drums, bass at half),
  split with Demucs, for the adaptive music

If an asset is missing, the game logs it and falls back (vector shapes, no music).

### How it was made
The sprites, backgrounds and music were generated with AI models (Z-Image-Turbo, ACE-Step 1.5) and
then selected, processed and edited by hand; the calm music layers were split from the loops with
Demucs (`htdemucs`); the sound effects are synthesised in code. The code was
written with an AI coding assistant under the author's direction and review. Details:
[assets/SOURCES.md](assets/SOURCES.md), [assets/licenses/](assets/licenses/).

## Licence
- **Code** (source, tests, tools, shaders, data files): [MIT](LICENSE).
- **Art and music** (`assets/sprites`, `assets/backgrounds`, `assets/music`):
  [CC BY-NC 4.0](assets/LICENSE): free to share and adapt for non-commercial use, with credit.
- **Third-party code** (SDL3, stb): see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Project docs: [CLAUDE.md](CLAUDE.md) · [ARCHITECTURE.md](ARCHITECTURE.md) · HANDOVER.md (private, not in this repo) · [TECH_DEBT.md](TECH_DEBT.md)
