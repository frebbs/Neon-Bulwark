# Neon Bulwark: Design & Plan

(Called "Neon Invaders" until 2026-11-26: renamed because a paid game of that name has been on Steam
since 2022; see the decision below.)

A fixed-screen space shooter in the spirit of 80s arcade games, with an HD neon-vector
look, modern effects and modern systems. Native Linux, written in C on SDL3.

This is a living document. Update it as decisions change. It describes the PLAN.
For how the code is actually structured today, see [ARCHITECTURE.md](ARCHITECTURE.md).

---

## 1. Goals

- **HD 80s look:** glowing neon on black, bloom, optional CRT/scanlines, sharp at any resolution.
- **Modern feel:** screen shake, hit-stop, particles, smooth motion, responsive controls.
- **A learning project:** the code is heavily commented and explains *why*, especially
  for memory, pointers and data layout. The developer's C level is basic.
- **Extensible:** new enemies, power-ups, achievements and modes should be added
  through data and small modules, without rewriting the core.
- **Iterative:** no fixed end date. We build in milestones and keep it playable at every step.

## 2. Tech stack

| Area | Choice | Notes |
|---|---|---|
| Language | C17 | Strict warnings (`-Wall -Wextra -Wpedantic`) and AddressSanitizer in Debug builds to catch memory errors early. |
| Platform | SDL3 (3.4, system package) | Window, input, gamepads and rumble, audio, timers, file paths. Native Wayland and X11. |
| Rendering | SDL3 GPU API (Vulkan backend) | Sprite batching plus a post-processing chain: bloom, CRT, chromatic aberration. |
| Shaders | GLSL compiled to SPIR-V at build time | Uses `glslc`/`glslangValidator`; to be checked when we reach the renderer. |
| Images | stb_image (vendored) | Loads PNG sprites. |
| Fonts | stb_truetype or SDL3_ttf | For the HUD and menus. |
| Audio | SDL3 audio stream plus a small mixer of our own | Decided in M3 (SDL3_mixer isn't installed, and our own mixer is ~150 lines and a good lesson). |
| Build | CMake | CLion opens it natively. Uses `.idea/` and `cmake-build-*/`, both ignored by git. |
| Target refresh | Fixed 60 Hz simulation, render at display rate (vsync) | 60 Hz on the dev machine. Higher refresh works through interpolation. |

## 3. Art & audio direction

- **Hybrid visuals:**
  - **Sprites** (player, enemies, bosses, power-ups) are generated with ComfyUI
    (Z-Image / Qwen-Image-Edit), cut out with background removal and painted in a
    limited neon palette. Each sprite is drawn white or neutral so the game can tint it
    and add glow at runtime.
  - **Backgrounds** (nebulae, grids, starfields) are generated with ComfyUI plus a
    procedural parallax starfield.
  - **Bullets, particles, trails and UI lines** are procedural vector shapes drawn by the
    engine, so they are always crisp and glow nicely.
- **Bloom** carries the neon look. Bright pixels bleed light.
- **Music** is generated with ACE-Step 1.5 (installed in ComfyUI): dark, tense chiptune
  melody over modern synthwave production, played as seamless Ogg loops at background level.
  An "intensity" layer for adaptive music comes later.
- **Sound effects:** the built-in retro synth (sfxr-style). Stable Audio Open candidates were
  generated and compared in game in M4; the synth won for every sound.
- Generated assets live in `assets/`. The prompts and seeds used go in `assets/SOURCES.md`
  so any asset can be regenerated.

## 4. Gameplay

**Core loop:** enemy formations advance and attack. The player moves along the bottom and
shoots. Clearing a wave moves you to the next one. Some waves are bosses.

- **Enemy behaviours:** marching formation, divers that break off and swoop, shielded
  enemies, splitters, shooters with aimed or patterned fire, kamikazes, minibosses and bosses.
- **Destructible cover:** pixel-mask bunkers that erode where they are hit.
- **Scoring:** combo multiplier that decays over time, graze bonus for near-misses,
  wave-clear speed bonus.
- **Power-ups (later):** rapid fire (hold to auto-fire; the base game is one shot per press), spread shot, laser, shield, drones, slow-mo, bomb. Each power-up
  is a module that hooks into the player.
- **Roguelite upgrades (later):** choose 1 of 3 upgrades between sectors.
- ~~**Local co-op:** 2 players, keyboard and/or gamepads.~~ **Scrapped**.

### Difficulty levels
Difficulty is a single data struct (`DifficultyProfile`) applied everywhere, not `if`
statements scattered through the code:
- enemy speed, fire rate and bullet speed multipliers
- player lives, continue count, invulnerability time
- score multiplier (harder difficulty scores more)
- proportion of advanced enemy types in generated waves

Planned levels: **Easy / Normal / Hard / Insane**. Possibly a dynamic "adaptive" mode later.

### Level generation
- **Hand-authored waves** are text data files in `data/waves/`.
- **Procedural mode:** a seeded generator builds waves from a budget. Difficulty and wave
  number buy enemy types, formation shapes and modifiers. The same seed always gives the
  same run, so we can add a **daily challenge** that uses today's date as the seed.
- Both modes produce the same `WaveDef` structure, so the game code doesn't care
  where a wave came from.

### Achievements
- Driven by an **event bus**. Gameplay code only emits events
  (`EVT_ENEMY_KILLED`, `EVT_WAVE_CLEARED`, `EVT_PLAYER_HIT`, ...). The achievement system
  listens for them and tracks progress. Gameplay never needs to know achievements exist.
- Definitions are data (id, name, description, condition, target count).
- Saved locally under SDL's pref path (`~/.local/share/<org>/<game>/`).
- Shown in-game with a neon toast popup and listed on an achievements screen.
- Steam achievements could be wired to the same events later.

## 5. Systems

- Gamepad support (hot-plug, rumble), keyboard, rebindable actions.
- Settings: resolution, fullscreen, vsync, render scale, bloom, CRT and shake
  intensity (accessibility), and volume levels.
- Local high-score table per difficulty and mode.
- Pause, resume, and a graceful window-focus-lost pause.

## 6. Architecture

```
CMakeLists.txt
src/
  main.c              entry point: init SDL, run the loop, shut down
  core/
    app.c/.h          owns the window, GPU device and main loop (fixed 60 Hz update)
    arena.c/.h        simple memory arenas: one per level and one per frame (a memory lesson)
    events.c/.h       event bus: emit and subscribe
    rng.c/.h          seeded random numbers (PCG), so runs can be replayed
    log.c/.h
  states/             state stack: boot, menu, play, pause, game over, settings, achievements
  game/
    world.c/.h        all entities for one play session
    player.c, enemy.c, bullet.c, particle.c, cover.c
    wave.c            runs a WaveDef
    wavegen.c         procedural WaveDef generator
    difficulty.c
    powerup.c         (later)
  render/
    gpu.c             SDL_GPU setup
    batch.c           sprite and line batcher
    postfx.c          bloom, CRT, aberration
    camera.c          screen shake
  audio/
    audio.c, mixer.c, sfx_synth.c
  input/
    input.c           maps keys and pads to actions (MOVE, FIRE, PAUSE...)
  systems/
    achievements.c
    save.c            settings, high scores, achievement progress
    highscore.c
assets/  sprites/ backgrounds/ music/ sfx/ fonts/ shaders/
data/    waves/ achievements.txt enemies.txt
tools/   asset helper scripts (ComfyUI pipelines)
```

**Key design rules (and the C lessons in them):**
1. **No `malloc` in the game loop.** Entities live in fixed-size pools (arrays) with an
   "alive" flag. This is fast, has no leaks, and teaches arrays, structs and indices.
2. **Arenas for lifetimes.** Level data comes from a level arena that is freed all at once.
   Temporary data comes from a frame arena that is reset every frame. This teaches
   pointers, alignment and ownership.
3. **Data-driven content.** Enemies, waves and achievements live in text files, so adding
   content rarely needs new code.
4. **Modules talk through events,** not direct calls (achievements, audio cues, rumble, stats).
5. **Fixed timestep.** Logic runs at exactly 60 updates per second, which makes
   gameplay deterministic and seeds replayable.
6. **Every file starts with a comment block** explaining its job. Tricky pointer and
   memory code gets line-by-line explanations.

## 7. Milestones

| # | Milestone | Outcome |
|---|---|---|
| 0 ✅ | **Project setup** | git, CMake, CLion config, warnings and ASan, a window opens. |
| 1 ✅ | **Skeleton** | Fixed-timestep loop, input actions, a ship that moves and fires (simple shapes). |
| 2 ✅ | **Core loop** | Formation, collisions, lives, score, waves, game over, restart. |
| 3 ✅ | **Renderer and juice** | SDL_GPU batcher, bloom, particles, shake, hit-stop, first SFX. |
| 4 ✅ | **Assets pass 1** | First ComfyUI sprites, background and music loop in game. |
| 5 ✅ | **Structure** | State stack, menus, difficulty select, settings, save files. |
| 6 ✅ | **Achievements** | Event bus, achievement data, toasts, achievements screen. |
| 7 ✅ | **Variety** | More enemy types, destructible cover, first boss. |
| 8 ✅ | **Procedural waves and bosses** | Wave data files, seeded generator (Endless), wave modifiers, six bosses with their own looks and weapons, boss variants, difficulty rebalance. (Daily and the top-10 tables moved to M11.) |
| 9 ✅ | **Power-ups and upgrades** | Weapons (rapid, spread, laser; timed, 3 levels), specials in 3 storage slots (shield, drones, smart bomb, slow-mo, repair), drops from enemies / bosses / a bonus carrier, combo, medals, extra lives, 10 upgrades picked after each boss, generated icons and carrier sprite. |
| 10 ✅ | **Adaptive music and polish** | Done and merged 2026-11-26 (co-op moved later). Stages: (1) wave backgrounds + screen fades, (2) adaptive music (intensity layers), (3) key rebinding + how to play, (4) new achievements + stats screen, (5) accessibility + attract mode (done), (6) performance pass (done: measured, nothing needed; startup and music memory deferred to release prep). |
| 11 ✅ | **Scale and life** | Done and merged 2026-11-26, with an art round for the new ships and enemies. Stages: (1) everything at 70% (`WORLD_SCALE`) + RENDER 1080P / NATIVE setting, (2) living formations (rows in opposite directions, sine rows, mixed rows, bigger grids), (3) fly-in entrances (built), (4) new enemy types (escort, teleporter, kamikaze, elite mini-boss; built), (5) bonus stages (built), (6) wave events (meteor shower, EMP, solar flare; built), (7) ships and unlocks (+ achievements for the new content) (built). |
| 12 | **Living space and polish** ✅ DONE (merged 2026-11-26; the title split into title + launch screen, the nebula in flux and a planet every two waves after playtest) | Goal: the background should feel alive, like you're really in space ... a well polished game, with art made for 4K as well as 1080p. Stages, playtest after each: (1) 4K art pipeline (upscaler tool, 1080p + 4K variants chosen by the render size, backgrounds streamed per wave on a worker thread instead of all loaded at start), (2) living space (layered parallax: deep star layers drifting past, moving nebula layers, planets and moons, dust, comets and shooting stars; boss, bonus and title backdrops; event tints), (3) ship and enemy animation (banking, engine trails, frames, capsule spin), (4) bosses' damage states and animated explosions, (5) new art (meteors, EMP and flare effects, title logo, achievement icons, UI frames), (6) audio (bonus-stage and boss music, new sounds), (7) a 4K pass over every sprite. |
| W ✅ | **Walls rework** DONE (merged 2026-11-26) | Goal: walls that get better as the levels get harder, in looks and behaviour; finer damage, visual damage and wall variety as a start. Stage 1 (merged): finer cells, visual damage, four tiers with their own shapes and rules, the "WALLS UPGRADED" banner. |
| W2 ✅ | **Walls stage 2** DONE (approved, merged and pushed 2026-11-27) | Wall variety per Endless sector and moving walls in late waves. Choices: layouts **plus a small rule twist each**; SHIFTING COVER as a **modifier from wave 12 and always from wave 24**; the row **slides together**; Classic gets the **keys and a few waves**. Details in the decisions below. |
| 13 ✅ | **Daily challenge and high-score tables** DONE (playtested and approved, merged 2026-11-27) | Moved after M12. Daily mode on the title (seeded by the date, any difficulty, best of the day per difficulty), top-10 tables with initials per mode and difficulty, a hi-score screen. Moved here from M8. The Daily seed and replay are already built and tested; only the title entry and scoring are missing. |
| 14 ✅ | **Code health** DONE (approved, merged and pushed 2026-11-27) | Goal: code quality, maintainability, reusability and bugs ... make sure files do not become god files. Choices: limits ~800 lines a file / ~80 a function (tests 1200), a deep bug hunt (6 review agents, every finding verified), delivered all at once. Done: world.c, formation.c, boss.c and the two biggest test files split by job; every long function split; repeated code made into shared helpers; 22 confirmed bugs fixed (with tests where headless); guardrails: the `sizes` test, `.clang-tidy` + `tidy` target, `neon_replay`. Details in ARCHITECTURE.md "Code health (M14)". |
| 15 ✅ | **Tuning** DONE (merged 2026-11-27, with the review round that followed) | Goal: magic numbers ... a configManager ... the single place to tweak numbers, and the file must feed the release build. Built: data/tuning.cfg with 445 gameplay numbers (name, range, meaning), baked into every build by tools/bake_tuning.py (typos stop the build), F7 live reload in Debug. Details in ARCHITECTURE.md "Tuning (M15)". |
| 16 | **All the other numbers** (next) | Goal: all magic numbers should move, next milestone: the per-type tables (difficulty, bosses and variants, walls, ships, weapons, upgrades), feel numbers, HUD/menu layout, the 10 left over (TD-037). |
| - | Shipping | AppImage/Flatpak/Steam Deck. Discussed later ("we are not there yet", 2026-11-27). |

## 8. Decisions made
- Play area: logical 1920x1080, scaled with letterboxing (M1).
- Text: our own neon vector stroke font, with no font library (M2).
- Enemy roster v1: Ray (10 pts), Hex (20 pts), Shard (30 pts), all original neon outline designs (M2).
- Audio: own mixer on an SDL audio stream; first SFX synthesised in code, sfxr-style (M3).
- Juice: trauma-based screen shake (with a strength setting for accessibility) and hit-stop on big events only (M3).
- CRT look is optional (off by default, F3 for now) (M3).
- Graphics: generated neon sprites (ship, enemies) and a nebula background are the default look; the hand-made vector shapes stay as a selectable "vector" graphics option (M5 settings). Sprites are generated neon-on-black, so alpha comes from brightness (no cut-out model) (M4).
- Music: ACE-Step 1.5 loops, "retro with a modern twist" (chiptune lead/arpeggios over synthwave production) but **dark and tense**, not happy; background volume. Gameplay track: `dark_128` (128 bpm, E minor); `dark_120` / `dark_136` kept for later. Ogg Vorbis decoded with stb_vorbis (M4).
- Sound effects: the retro synth, chosen over generated Stable Audio Open samples (M4). The mixer keeps sound sets + a WAV loader so a sample set can be tried again later.
- Screens (M5): a state stack with title, play, pause and settings (M6 adds ACHIEVEMENTS to the title). The title has START / DIFFICULTY / SETTINGS / QUIT; Esc / Start pauses; losing window focus pauses; after game over FIRE plays again and Esc returns to the title. Menu music is `dark_120`, game music `dark_128`.
- Difficulty (M5): Easy / Normal / Hard / Insane as a `DifficultyProfile` table (enemy speed, fire rate, bullet speed, extra bullets, lives 5/3/3/2, respawn invulnerability, score x0.5/1/1.5/2). Chosen on the launch screen (title before M12). No continues yet.
- Difficulty curve (M8 balancing): every per-wave increase follows one levelling-off curve (`wave_pressure`); harder levels start further along it with small multipliers, so all four levels stay a fair step apart at any wave. Invaders reaching the bottom cost one life and restart the wave with fresh walls (game over only on the last life). Bosses can be hit anywhere on the hull, the core doing the most damage.
- Save (M5): one "key = value" text file in the SDL pref path with the settings and a hi-score per difficulty; tolerant parsing (unknown keys ignored, values clamped), written via a temp file + rename.
- Achievements (M6): 15 achievements (the starter 12 + Sharpshooter, Last Stand, Marathon), defined in `data/achievements.txt`. Toast at the top centre with a synth jingle. No secret achievements; all unlock on any difficulty except those that name one. Progress saved in its own file, `achievements.cfg`, next to `save.cfg`. M7 adds 4 boss achievements (Warden Down, Unbroken, Warden Hunter, Iron Nerve; 19 total). The 15 were a starting set: more are added as the game grows. M10 adds 14 for power-ups, bonuses, upgrades and bosses (33), plus a lifetime stats page.
- Event bus (M6): gameplay emits events into a per-tick queue in the World; the App dispatches them to listeners (sounds, achievements). Every event carries a snapshot of wave, lives, score and difficulty.
- Variety (M7): four new enemy types (Diver, Shielded, Splitter, Gunner), segmented neon barriers as cover, a boss every 4th wave (4, 8, 12...), generated sprites for the new enemies and the boss (vector shapes as fallbacks). Built in stages: enemies -> barriers -> boss -> sprites, with a playtest after each.
- Sprites (M7 stage 4): one generated neon sprite per new enemy and a hull for the boss (picked from the candidates). Turrets, core and the Shielded's shield ring stay drawn in code because they show state. The Diver was recoloured blue so it isn't mistaken for the player's cyan ship.
- Ground danger (added after the stage-1 playtest): Splitlings explode where they land and diving Divers drop bombs; the blast size and bombs per dive are set per difficulty, and a warning bar on the ground shows each blast's reach so it stays fair.
- Walls stage 2 (2026-11-27): **four layouts** that every tier can be built in, each tier drawing its own shape in the sizes asked for (Grid post / arch / long arch, Reinforced pillbox / bunker / bunker line, Phase mini / dome / wide dome, Aegis tower / fortress / great fortress): STANDARD (the tier's own set-up), **OUTPOSTS** (six small posts, +1 hit point a cell), **BULWARK** (two great walls, blast holes x0.75), **CITADEL** (medium, large, medium; each wall grows one lost cell back every 2.5 s, only where the shape had one and next to a living cell). Every layout holds 0.75x-1.5x the cells of the tier's standard walls. Endless and Daily: one layout per **sector** (two waves, with the planets), STANDARD on waves 1-2, never the same twice in a row, from the run's seed (the Daily is the same for everyone). A new layout is named in the wave intro ("COVER: BULWARK" + its twist). **SHIFTING COVER**: a sixth wave modifier (+50% wave-clear bonus like the others); the whole row slides side to side on a sine swing (up to 140 units either side, 9 s a swing, never within 40 of the screen edge), the gaps keep their size. Generated waves can roll it from wave 12, and every formation wave from 24 has it (counting as one of the two modifiers); never with NO COVER; boss waves keep still walls (bosses have their own twists). Classic: `layout =` and `modifiers = shifting` keys; waves 9 (outposts), 14 (bulwark), 17 (citadel), 19 / 21 / 23 (outposts / bulwark / citadel, all shifting). The REPAIR special rebuilds sliding walls where they were in the swing.
- Not doing: **G-05** from REVIEW.md (formation / boss lower) is not needed; the **G-06 combo change** feels fine, the score achievements stay as they are.
- Barriers (M7 stage 2): four segmented neon walls, rebuilt every wave, toughness set per difficulty; both sides' shots wear them down, bombs blow chunks out, invaders erase them.
- Daily and high scores (M13): **DAILY** on the launch screen (third mode): today's local date seeds the generator, every attempt plays the same run, any difficulty; its tables hold **today's runs only** and empty at the next local day. **Top-10 tables** per mode and difficulty (12 tables), each entry: score, three initials (A-Z, 0-9, '.'), wave reached, ship. Only finished games count (game over; quitting from pause doesn't), and never cheated, slowed or demo runs. A qualifying game over opens **name entry** after 1 s (arcade style: up/down letters, left/right move, typing works, last initials pre-filled, no cancel: the score is always kept), then the table with the new row lit; back returns to the game-over screen (FIRE plays again). **HIGH SCORES** on the title (left/right mode, up/down difficulty). Title and launch show the table's best with its initials. Stored in `scores.cfg`; the old single hi-scores in save.cfg move into empty tables once (as "...", no wave). Ties go below the earlier score. **Confirmed:** the Daily rules as above (local date, unlimited attempts, today's table only), and quitting from pause never enters a table. **Daily achievements:** DAY ONE (finish a Daily), CREATURE OF HABIT (finish 7 Dailies), DAILY HERO (clear wave 10 in a Daily), through a new `mode =` achievement filter.
- Walls rework (2026-11-26: the harder the levels get the better the walls are, in looks and behaviour): walls are small cells (13 x 8 design units, 6 rows) so shots carve notches and blasts round holes; the outline glows along every carved edge; cells dim, crack and flicker as they weaken and break into falling chips. **Four tiers by wave number** (a Classic wave can choose with `walls =`): GRID waves 1-5 (4 cyan arches, as before), REINFORCED 6-11 (magenta chevrons and slit bunkers, +1 hit point a cell, blast holes x0.75), PHASE 12-17 (5 violet domes with rolling light bands, +1, x0.75, **one-way: the player's shots pass up through**), AEGIS 18+ (3 gold fortresses with a honeycomb glow, +2, x0.6, one-way, **stops the Warden's laser**, marching invaders erase a smaller box). A better tier is announced in the wave intro ("WALLS UPGRADED: PHASE", power-up sound). The difficulty's cell hit points became 3 / 2 / 2 / 1 (cells are a quarter the size). Code-drawn, no sprites (chosen). Decisions: the tier waves, shapes, colours and numbers above; the Prism's beam was already stopped by every wall; the first walls of a game aren't announced.
- Boss (M7 stage 3): the Core Warden on every 4th wave: armoured hull, two destructible turrets, a core weak spot, three phases (fans; + bombs and Splitlings; + a telegraphed laser), health bar, its own music (dark_136). The formation layouts skip boss waves.
- Dev cheats (M7): infinite lives (F9) and wave skip (F10) in Debug builds only; M11: F8 on the title unlocks every ship for the session (never saved; a game in an unearned ship counts as cheated), so later waves and the boss can be playtested. Cheated games never count for the hi-score or achievements.
- Procedural waves (M8): three modes, **Classic** (the hand-made waves, now data in `data/waves/classic.txt`), **Endless** (generated, a new seed every game) and **Daily** (generated, seeded by the date, same run for everyone that day, any difficulty with a daily best per difficulty). The generator varies the **enemy mix** (a budget that grows with the wave and difficulty buys enemy types), **formation shapes**, **wave modifiers** and **boss variations**. Hi-scores become a **top-10 table with initials** per mode and difficulty, with a hi-score screen. Built in stages: (1) WaveDef + Classic data file + generator (mix and shapes) + Endless on the title; (2) wave modifiers and boss variations, then the boss roster. Daily and the top-10 tables moved to M11.
- Boss roster (M8): six bosses, each with its own look (generated sprite + vector hull) and weapons: Core Warden (fans, bombs, tracking laser), Hive Carrier (drones, mines, drone swarm), Prism Lance (gap rings, sweeping beam that walls block), Helix Dreadnought (spirals, rings, counter-spiral), Stinger Frigate (homing missiles, mines, salvo), Bastion (turning shield ring, rings, drones, missiles). Variants (Fortified, Brood, Lancer, Gunship) can apply to any of them. Classic meets each once (waves 4-24); Endless introduces them in a shuffled order, then mixes them with variants.
- Power-ups (M9): **all four groups**: weapons (rapid fire, spread shot, piercing laser), defence (shield, drones), specials (smart bomb, slow-mo) and barrier repair. They come from **random enemy drops**, a **bonus carrier** ship (shoot it for a guaranteed drop) and **bosses** (always drop one); no wave-clear rewards. **Storage is split:** weapons apply on pickup; specials go into **3 slots**, cycled and used with new keys. A death **loses the active power-ups but keeps the stored ones**. Weapons are **timed** (~12 s) and **level up** when the same one is caught again (max 3); a different weapon replaces it. Bonuses: **extra lives**, **score medals**, a **combo multiplier** and **roguelite upgrade picks** (1 of 3 after a boss). Pickups and the carrier get **generated sprites** (vector fallback). Built in stages with a playtest after each.
- Accessibility and attract mode (M10 stage 5): all four option groups (reduce flashing, colour-blind aid, game speed, auto-fire + HUD size) on their own ACCESSIBILITY screen (screen shake moved there too), and a bot-played demo after ~25 s idle on the title. Slowed games (85 / 70 %) don't set a hi-score but still count for achievements and stats; the demo counts for nothing.
- Formation polish (M11 stage 2, playtest): short rows are centred (they looked like enemies were missing); later waves spread out (wider spacing, up to 1.35x) with more enemies; new shapes for later waves (hourglass, X, ring, zigzag, blocks), holed shapes only once waves are spread; smart bombs drop more on later waves and never more than 15 capsules apart. "Challenge, not impossible": measured with the bot campaign (19 hits over 18 Classic waves, worst wave 5).
- Fly-in entrances (M11 stage 3): every formation wave flies in along curves (SIDES: rows swoop in from alternate sides, dipping low; TOP: columns drop in from above, middle first; LOOP: two streams loop across from the top corners; CROSS: each half comes in from the opposite side, crossing in the middle). The grid waits, and nobody fires or dives, until all are in; an enemy shot on its way in scores double. Classic sets one per wave (`entry =`), Endless picks one at random (TOP on wave 1). The paths stay above the walls: a show, not an attack. Classic wave 23 was lightened (its tough version landed before the bot could clear it, found when the balance test moved to 3 bot runs a wave).
- Ships (M11 stage 7, decided 2026-11-26): three ships with the same power-ups, chosen on the title (SHIP, saved): **Vanguard** (the original, balanced), **Strider** (speed x1.3, gun cooldown x0.8, one life fewer, never below 1; unlocked by the BOSS BREAKER achievement: defeat any boss), **Juggernaut** (speed x0.8, every weapon fires twin volleys side by side with twice the on-screen limit (power-ups were single), a one-hit shield at the start of every wave and on every respawn; unlocked by THE LONG HAUL: clear wave 15). Ship numbers multiply under the upgrades. Locked ships can be browsed (preview, LOCKED, how to unlock) but START refuses them. Hi-scores stay per mode and difficulty, not per ship. The Strider and Juggernaut are vector hulls (sprites in a later asset round, TD-023); the demo flies the Vanguard. Two achievements were added as the unlocks (45 total).
- Achievements for the M11 content (stage 7, first part): 10 more (43): GIANT SLAYER (an Elite), ELITE HUNTER (25 Elites), WING CLIPPER / BLINK AND MISS / NOT TODAY (25 Escorts / Teleporters / Kamikazes), BONUS ROUND (finish a bonus stage), SHARP EYE (30 hits in one), PERFECT! (all 40), ROCK BREAKER (25 meteors), STORM CHASER (live through 10 wave events: a death ends the event without counting it). Data only (the existing filters cover them); `ACH_MAX` 48 -> 64. Ships and unlocks (the rest of stage 7) wait for design choices.
- Wave events (M11 stage 6): a formation wave can have one event (`event = meteors|emp|flare` in Classic: waves 13 meteors, 14 EMP, 15 flare, 18 meteors, 21 flare, 22 EMP; generated waves from wave 13 with a 25% -> 50% chance). It starts 8-14 s into the wave with a 2.5 s warning banner that says what to do. **Meteor shower:** 14 rocks over 7 s, falling at an angle (big ones take 2 shots, 50 points; small 25), landing marks on the ground; they kill the ship like a bomb and blow holes in walls. **EMP:** 4.5 s in which every enemy is frozen in place (no march, fire or dives; divers hang in mid-air), Shielded lose their shields, and the ship loses its power-up weapon. **Solar flare:** a band of fire sweeps down in 2.2 s; it burns 25% of the enemies it passes (one hit; points, no capsules); the ship is safe in a wall's shade (or with its shield up), otherwise its gun overheats for 3 s. A death clears the meteors; a landing restart replays the event. Balance: the bot campaign went to about 26 hits (the EMP and flare help as much as they hurt).
- Bonus stages (M11 stage 5): after every boss (after the upgrade pick), in every mode, a BONUS STAGE (bonus hits are not kills: they don't count for kill stats or kill achievements; slow-mo is switched off for it): 5 flights of 8 enemies (one-hit looks from the roster) fly Bezier curves across the screen (swoop, dip, S, arch, Z; shuffled, randomly mirrored, all above y 680) and leave; nothing shoots, nothing can hurt the ship, the walls are cleared for it (the next wave rebuilds them) and specials can't be used. Scoring: 100 a hit, +1000 for a whole flight, +10000 for all 40 (PERFECT), times the difficulty multiplier; no combo, no capsules. A score card (hits, bonus, PERFECT) for 3.5 s, then the next wave. Later bonus stages fly faster (3.6 s a curve, -0.2 s each, down to 2.4). The wave number doesn't change (the bonus belongs to the boss wave).
- New enemy types (M11 stage 4): **Escort** 30 (teal wingman: up to two join a Diver's dive, flying beside it, and each fires one aimed shot on the way down; if the leader is shot they dive on alone; they lead a dive themselves only when no Diver or Kamikaze is left), **Teleporter** 40 (every 3-6 s it shimmers, a ghost ring appears at an empty slot inside the formation, and 0.7 s later it jumps there), **Kamikaze** 35 (shakes in its slot for 0.75 s, then flies straight at where the ship was, speeding up; an orange mark shows where it will hit; it blows up on the ground like a Splitling, or on a wall or the ship; x2 points in flight), **Elite** 300 (a mini-boss in the formation, 1.7x size, 10 hits with a health bar once hurt, fires a 3-shot aimed fan every ~3 s after a visible core glow, always drops a capsule). Vector shapes for now (sprites later). Classic introduces them on waves 7 (Escort), 9 (Teleporter), 10 (Kamikaze) and 11 (Elite) and mixes them into later waves; Endless unlocks them on the same waves and places 1-2 Elites in the top row of some waves from wave 11. Balance: the bot campaign went from about 30 to 33 hits over 18 waves (5 runs a wave now, average 30.4).
- Living formations (M11 stage 2): rows can SLIDE on their own (bouncing, either direction, normal or fast) or WEAVE, rows can mix types, the grid grows to 14 x 7. Classic introduces slides on wave 5 and weaves on wave 6; generated waves from wave 3, more often later. Wave files mark a row with `<`, `>`, `<<`, `>>` or `~`.
- Scale (M11): everything in the play area at **70%** of its design size (one constant, `WORLD_SCALE`), so formations can grow and rows can move on their own, like other games in the genre; the HUD and menus keep their size. Render setting: **RENDER 1080P (default) / NATIVE** (up to 4K); the play area stays 1920x1080 logical either way.
- Name (2026-11-26): **Neon Bulwark**, replacing the working title "Neon Invaders" (a same-genre paid game with that name has been on Steam since 2022, and "Invaders" points at Taito's SPACE INVADERS mark). Checked clear on Steam, itch.io, GitHub and app stores; official trademark registers still to be searched by hand. The save folder moved with it (`~/.local/share/neonbulwark/neon-bulwark/`); the artkit projects keep their old names so the asset seeds don't change.
- Glow: RGBA16F HDR scene at the letterbox's pixel size, mip-chain bloom (13-tap down / tent up), ACES tone map. Neon lines are drawn over-bright rather than with extra glow geometry (M3).

## 9. Open questions
- Final game name.
