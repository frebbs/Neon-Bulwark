# Architecture (as built)

This document describes the code **as it currently exists**. For plans and future features see [DESIGN.md](DESIGN.md).
Last updated: after M9 (power-ups and upgrades) and review pass 4 fixes. M0-M9 merged.

## Module map

~~~
src/
  main.c                    entry point: App on the stack -> init, run, shutdown
  core/
    config.h                GAME_WIDTH/HEIGHT (1920x1080 logical), GAME_TICK_RATE (60)
    math.h                  Vec2 ops, lerp, clamp, aabb_overlap (static inline)
    rng.h/.c                PCG32 seeded RNG (state owned by the caller)
    app.h/.c                window, GPU device, main loop (fixed timestep), FPS in title; services for the
                            states (apply/save settings, start a game, record progress, dispatch events, music,
                            UI sounds); owns the event bus and its listener subscriptions
    events.h/.c             event bus: GameEvent (type + value + x + game snapshot), per-tick EventQueue (256),
                            EventBus (up to 8 listeners = function pointer + void *ctx), event names
    paths.h/.c              asset_path: "<executable folder>/<relative>" for every loader (NULL-safe, no truncation)
    sanitizer_suppressions.c  LeakSanitizer rules (GPU driver noise), ASan builds only
  audio/
    sfx.h/.c                SfxId list + retro synthesiser: generates every sound at start-up from a data table
    audio.h/.c              software mixer: 24 voices, stereo panning, sound sets, looping music voice, soft clip
    music.h/.c              Ogg Vorbis -> 16-bit stereo in memory (stb_vorbis), loaded at start-up
    wav.h/.c                WAV -> mono float samples (SDL_LoadWAV + SDL_ConvertAudioSamples), for sample sound sets
    sound_events.h/.c       event-bus listener: event type -> SfxId + volume, pan from the event's x
  input/
    input.h/.c              keyboard + gamepad -> Actions (down / pressed / move_x / move_y)
  states/
    state.h/.c              state stack: StateDef = name + overlay flag + enter/update/draw function pointers
    title.c                 title screen: START / MODE / DIFFICULTY / SETTINGS / ACHIEVEMENTS (unlocked/total, live count) / QUIT, hi-score
    play.c                  runs the World, dispatches its events; Esc -> pause (or title after game over)
    pause.c                 overlay: RESUME / SETTINGS / QUIT TO TITLE on a framed panel
    settings.c              settings screen; changes apply live, saved on leaving
    achievements.c          achievements list: 8 rows visible, scrolls with the selection; unlocked / progress bar / locked
    controls.c              M10: keyboard rebinding (two slots per action, listen for a key, reset defaults), from Settings
    help.c                  M10: HOW TO PLAY, 6 pages (basics with the current keys, enemies, weapons, specials, bonuses, bosses)
  ui/
    menu.h/.c               list menu widget: selection, key repeat, events (moved/confirm/left/right/back), drawing
    toast.h/.c              "ACHIEVEMENT UNLOCKED" popup: queue of 8, slides down at the top centre, 3.9 s each
  systems/
    kvfile.h/.c             shared "key = value" format: kv_parse (callback per entry, [section] support),
                            kv_parse_int, atomic write (tmp + rename), pref-folder paths
    save.h/.c               SaveData (Settings + hi-score per difficulty + key / pad bindings) <-> save.cfg
    stats.h/.c              M10: lifetime statistics (event-bus listener) <-> stats.cfg
    achievements.h/.c       definitions (from data/achievements.txt), progress, unlocking; an event-bus listener
  render/
    shader.h/.c             shader_load: SPIR-V file -> SDL_GPUShader (shared by renderer + postfx)
    renderer.h/.c           SDL_GPU pipeline, one batch of shapes AND sprites (draw runs per texture), letterboxing
    texture.h/.c            PNG -> GPU texture (stb_image), premultiplied alpha, mipmaps
    postfx.h/.c             HDR scene texture, bloom mip chain, ACES tone mapping, composite to window
    neon.h/.c               neon_line / neon_poly: lines drawn over-bright (HDR) so bloom makes them glow
    font.h/.c               vector stroke font (A-Z, 0-9, - + . : ! < > / %), 4x6 grid strokes
  game/
    world.h/.c              game rules: phase state machine, collisions, score, waves, cheats (changes the World)
    world_powerups.c        M9: the World's power-up rules: drops, catching, storage keys, using specials (shield,
                            drones, smart bomb, slow-mo, repair), the shield taking a hit, slow-mo's enemy time step
    world_internal.h        helpers shared by world.c and world_powerups.c only (world_emit, world_add_score...)
    upgrade.h/.c            M9: UpgradeInfo table (10 upgrades, max ranks, card text, HUD tag), Upgrades (ranks owned),
                            upgrade_offer (3 different non-maxed ones, partial Fisher-Yates)
    carrier.h/.c            M9: the bonus Carrier (one struct): launch from a side, fly across at y 128, 2 hits, vector drawing
    storage.h/.c            M9: Storage, the 3 special slots (add, cycle, selected, remove; fills from the left)
    world_draw.c            drawing the World (const World *: reads, never changes): backdrop, shake, danger marks, draw order
    player.h/.c             ship movement, firing through its weapon (weapon.c), weapon timer / levels, shield bubble, the two
                            drones (follow, fire, timer), invulnerability blink, life icon
    weapon.h/.c             M9: WeaponDef table (basic / rapid / spread / laser x 3 levels: cooldown, on-screen cap, fan, pierce,
                            auto-fire) and weapon_fire (spawns a volley into the player's bullet pool)
    pickup.h/.c             M9: power-up capsules in a fixed pool (6): fall, land, fade; type table (name, letter, colour,
                            weapon), drop chance per enemy type, vector capsule drawing
    bullet.h/.c             fixed-size bullet pool (used for player AND enemy bullets); kind (shot / laser), pierce, counts_miss
    particle.h/.c           particle pool (1024): sparks, dots, spinning shards, rings, round flash glows (renderer_glow) + effect recipes
    formation.h/.c          enemy grid + 24 spare slots: movement, enemy states (formation / diving / returning /
                            free), dives, splitting, shield hits, spawning from a WaveDef, vector drawing of 8 types
    mode.h                  GameMode: Classic / Endless / Daily (own header so save.h can use it cheaply)
    wave.h/.c               WaveDef (formation cells or boss) and WaveSet: the Classic wave file reader
    wavegen.h/.c            procedural WaveDef generator (shapes + enemy-mix budget), Daily seed from the date
    hud.h/.c                score / hi-score / wave / lives, phase banners
    difficulty.h/.c         DifficultyProfile table (Easy / Normal / Hard / Insane)
    hazard.h/.c             Hazards: bombs (16), blasts (16, ground domes or air rings), mines (12), homing missiles (12)
                            in fixed pools; move + draw only
    barrier.h/.c            Barriers: 4 neon walls x 7x3 segments (fixed array), damage / erase helpers, drawing
    boss.h/.c               six boss types (type + variant tables, one attack script per type), movement, phases,
                            beams, shield, hit tests; boss_update returns a BossActions "to do" list world.c carries out
    boss_shapes.c           GENERATED (tools/boss_profiles.py): each hull sprite's silhouette, 48 columns, for hit tests
    boss_draw.c             boss drawing: six vector hulls (or the type's sprite), parts, shield, core, both beams
    art.h/.c                asset table: one Texture per ArtId (ship, 8 enemies, 6 boss hulls, 10 power-up icons in PickupType
                            order, the carrier, nebula); sprites/background toggles
  third_party/
    stb_image.h             PNG decoder (public domain, vendored; compiled once in texture.c)
    stb_vorbis.c            Ogg Vorbis decoder (public domain, vendored; compiled once in music.c)
tools/                      asset scripts: process_sprite.py, gen_music.py, make_loop.py, gen_sfx.py, boss_profiles.py
tests/
  test_world.c              headless rule tests (bot plays 10 simulated minutes, events match changes, determinism, pools)
  test_audio.c              synth sounds and music loading
  test_systems.c            save format and file, menu navigation
  test_achievements.c       event bus, event -> sound mapping, achievement parsing / unlocking / progress, data file
  test_bosses.c             shots stop at each boss's drawn outline (every silhouette column), each boss type's weapon set, defeating each, the Bastion shield, missiles, mines, the
                            Prism beam vs walls, drones, Classic's boss order
  test_wavegen.c            Classic wave file parsing, generator rules / determinism / budget, game modes, Endless bot runs
  test_powerups.c           M9 (stage 4: offers, the pick flow after a boss, every upgrade's effect, upgrades through death / new game; stage 3: combo, extra lives + 1-UP, medal chain, carrier hits / escape / frequency, boss drop; stage 2: storage, catching specials, shield, drones, smart bomb, slow-mo, repair): weapon levels / timer / rapid fire / spread fan / laser pierce (once per enemy), misses per volley,
                            capsules (fall, catch, fade, not by a wreck, cleared at game over), drops (deterministic, capped), sounds
data/
  achievements.txt          achievement definitions ([id] sections), copied to <build>/data/
  waves/classic.txt         the Classic waves ([wave N] sections, letter grids, [loop]), copied to <build>/data/waves/
assets/
  sprites/  backgrounds/  music/   generated assets (see assets/SOURCES.md), copied to <build>/assets/
  shaders/                  GLSL -> SPIR-V at build time (into <build>/shaders/)
    shape.vert|frag           batched shapes and sprites: texture x vertex colour, premultiplied output
    fullscreen.vert           one screen-covering triangle (no vertex buffer)
    bloom_down|up.frag        bloom downsample (13 taps, threshold + Karis on pass 1) / upsample (3x3 tent)
    composite.frag            scene + bloom * strength -> ACES tone map (+ optional CRT: aberration, scanlines, vignette)
~~~

**Build targets:** `neon_assets` (copies `assets/sprites|backgrounds|music` and `data/` next to the executable on every build), `neon_core` (static library: everything except `main.c` and `sanitizer_suppressions.c`, which is linked into each executable directly), `neon_invaders` (game), `test_world`, `test_audio`, `test_systems`, `test_achievements`, `test_wavegen`, `test_bosses`, `test_powerups` (run by `ctest`).

**Dependency direction** (a module only includes things below it):

~~~
main -> core/app -> states/* -> ui/menu, ui/toast, systems/save, systems/achievements -> systems/kvfile
                 -> audio/sound_events -> audio/audio, audio/sfx
                 -> game/world -> game/hud, game/player, game/formation, game/bullet, game/hazard, game/barrier,
                                  game/pickup, game/particle, game/difficulty, game/art
                                  (game/player and game/pickup -> game/weapon -> game/bullet)
                                    -> render/font -> render/neon -> render/renderer
                 -> input/input                             -> core/math, core/rng, core/config, core/events, core/paths
~~~
`game/world` and `systems/achievements` both include `core/events.h` but never each other: the App connects them through the bus.
Game code depends on `render` and `input` but never on `core/app`. The renderer knows nothing about gameplay.
`hud.h` uses a **forward declaration** (`struct World;`) to avoid a circular include with `world.h`.

## Main loop (`core/app.c`)

~~~
while running:
    measure frame time (capped at 0.25 s to avoid the "spiral of death")
    accumulator += frame time
    poll SDL events  -> quit, focus lost (pauses play), gamepad connect/disconnect
    while accumulator >= 1/60 s:
        input_update()          sample keys/pads once per tick
        app_update(dt)          state_update(): the TOP state's update (title / play / pause / settings / achievements)
                                  play: world_update, then app_dispatch_events (see "Event bus")
                                toast_update(): plays SFX_ACHIEVEMENT when a toast appears
        accumulator -= 1/60 s
    alpha = accumulator / tick  (0..1)
    render(alpha)               state_draw(): visible states bottom-up (play's world_draw interpolates), then toast_draw on top
~~~

## Event bus (`core/events.c`)

~~~
world_update / world_start --emit()--> World.events (EventQueue, 256, cleared at the start of each world_update)
app_dispatch_events: event_bus_dispatch(bus, &world.events)
    -> sound_events_listener(ctx = &app->audio)          event -> audio_play(id, volume, pan)
    -> achievements_listener(ctx = &app->achievements)   count / unlock -> pending queue
   then: achievements_pop_unlocked -> toast_push(name) -> save achievements.cfg if anything unlocked
~~~
- Events emitted by the rules: `GAME_STARTED`, `WAVE_STARTED`, `WAVE_CLEARED` (`flawless` = no life lost in the wave, `perfect` = no shot missed), `SHOT_FIRED` (value = WeaponType; the laser has its own sound `SFX_PLAYER_LASER`, rapid fire is quieter), `SHOT_MISSED` (player shot left the top: alive `counts_miss` bullets before - after `bullet_pool_update`), `ENEMY_FIRED` (value = shooter type), `ENEMY_KILLED` (value = EnemyType), `ENEMY_DAMAGED` (shield hit, sound `SFX_SHIELD_HIT`), `ENEMY_DIVE` (sound `SFX_DIVE`), `ENEMY_SPAWNED` (Splitling, silent), `ENEMY_ESCAPED` (Splitling grounded or crashed, silent), `ENEMY_CRASHED` (a flying enemy hit a wall or the ship; not a kill), `SHOT_CLASH` (an enemy shot destroyed), `BOMB_SHOT` (a bomb shot down; its own event so Bullet Ballet only counts enemy shots), `BULLET_FIZZLE`, `PLAYER_HIT` (value 0 = shot / rammed, 1 = invasion, 2 = bomb or blast), `BOMB_DROPPED` (`SFX_BOMB_DROP`), `BLAST` (value 0 = Splitling, 1 = bomb; `SFX_BLAST`), `BARRIER_HIT` (value 0 = player shot, 1 = enemy shot; `SFX_BARRIER_HIT`), `BARRIER_BROKEN` (value = segments lost; `SFX_BARRIER_BREAK`), boss events: `BOSS_APPEARED` (value = tier; `SFX_BOSS_ALARM`), `BOSS_ARMOR_HIT` (`SFX_SHIELD_HIT` soft), `BOSS_DAMAGED` (value 0 core, 1 turret; `SFX_BOSS_HIT`), `BOSS_TURRET_DESTROYED`, `BOSS_PHASE` (value = 2 or 3; alarm), `BOSS_LASER_WARNING` (`SFX_LASER_CHARGE`), `BOSS_LASER_FIRED` (`SFX_LASER_FIRE`), `BOSS_EXPLOSION`, `BOSS_DEFEATED` (value = tier, `flawless` = no life lost in the boss wave; big explosion sound). `ENEMY_FIRED` value `ENEMY_TYPE_COUNT` = a boss volley. `PLAYER_HIT` value 3 = the boss laser. `SCORE_CHANGED` (value = scaled points), `GAME_OVER` (once per game over). M9: `PICKUP_DROPPED` (value = PickupType; `SFX_PICKUP_DROP`), `POWERUP_COLLECTED` (value = PickupType; `SFX_POWERUP`), `POWERUP_EXPIRED` (value = the PickupType that ran out: a weapon, DRONES or SLOWMO; `SFX_POWER_DOWN`), `SPECIAL_STORED` / `STORAGE_FULL` (silent), `SLOT_SELECTED` (menu blip), `SPECIAL_USED` (value = PickupType; `SFX_SPECIAL_USE`, the bomb `SFX_SMART_BOMB`, slow-mo `SFX_SLOWMO`), `SPECIAL_DENIED` (`SFX_DENIED`), `SHIELD_BROKEN` (`SFX_SHIELD_BREAK`). Stage 3: `COMBO_CHANGED` (`SFX_COMBO_UP` when rising), `EXTRA_LIFE` (`SFX_EXTRA_LIFE`), `MEDAL_COLLECTED` (`SFX_MEDAL`), `MEDAL_LOST` (fizzle), `CARRIER_APPEARED` (`SFX_CARRIER`), `CARRIER_DAMAGED` (shield clink), `CARRIER_DESTROYED` (explosion), `CARRIER_ESCAPED` (silent). Stage 4: `UPGRADE_OFFERED` (achievement jingle), `UPGRADE_SELECTED` (menu blip), `UPGRADE_CHOSEN` (value = UpgradeId; power-up sparkle).
- Every event carries a snapshot (`wave`, `lives` after the event, `score`, `difficulty`, `cheated`), filled in by `emit()` / `make_event()` in `world.c`, so listeners never read the World. `achievements_listener` ignores events with `cheated` set.
- `app_start_game` dispatches right after `world_start` (game started + wave 1). The World created in `app_init` is never dispatched (it's not a real game). During hit-stop `world_update` emits nothing.
- Listeners are called in subscription order (sounds, then achievements). The bus stores BORROWED `ctx` pointers into `App`.
- Particles, shake and hit-stop are still done directly by the rules: they are World state, drawn by `world_draw`.

## Screens: the state stack (`states/`)

~~~
start-up -> [TITLE]
TITLE  --START-->  reset to [PLAY]            (app_start_game: new World on the chosen difficulty)
TITLE  --SETTINGS--> push [TITLE, SETTINGS]   (back: pop)
TITLE  --ACHIEVEMENTS--> push [TITLE, ACHIEVEMENTS]   (back or confirm: pop)
PLAY   --Esc/Start or focus lost--> push [PLAY, PAUSE]   (back / RESUME: pop; play continues unchanged)
PAUSE  --SETTINGS--> push [PLAY, PAUSE, SETTINGS]
PAUSE  --QUIT TO TITLE--> reset to [TITLE]    (hi-score recorded first)
PLAY (game over) --FIRE--> new game in place (World rule) / --Esc--> reset to [TITLE]
~~~
- A `StateDef` holds function pointers (`enter`, `update`, `draw`) and an `overlay` flag. `DEFS[StateId]` maps ids to definitions; the stack stores ids (max 8).
- Only the top state updates, so states below are frozen. Drawing starts at the lowest state that is visible (walking down through overlays) and goes up. Only PAUSE is an overlay; SETTINGS draws its own backdrop, because neon underneath shines through any dimming.
- `state_push` / `state_reset` call the new state's `enter` (menu setup, music); `state_pop` does not re-enter the state below. A state calls these from its update and returns straight away.
- Menus (`ui/menu.c`) know only a count and a selection; each state turns `MenuEvent`s into actions and passes `MenuItemView`s (label, value text or a bar) to `menu_draw`. Holding a direction repeats after 0.35 s every 0.09 s. UI sounds: `SFX_MENU_MOVE`, `SFX_MENU_SELECT` (synth).
- Music: TITLE/SETTINGS keep `MUSIC_MENU` (dark_120), PLAY plays `MUSIC_GAME` (dark_128), or `MUSIC_BOSS` (dark_136) while a boss is active (`play_music_for_world`, checked every tick; `app_play_music` ignores the track already playing); pause keeps the current music.

## Settings and save file (`systems/save.c`)
- `SaveData` = `Settings` (difficulty, mode, sprites, background, bloom, crt, fullscreen, shake 0-4, master/music volume 0-10) + `hi_scores[MODE_COUNT][DIFFICULTY_COUNT]`. Classic hi-score keys keep their pre-M8 names (`hiscore_normal`); the others add the mode (`hiscore_endless_normal`).
- File: `SDL_GetPrefPath("neoninvaders", "neon-invaders")` + `save.cfg`, "key = value" lines. Parsing uses a key table with `offsetof` into `Settings`; unknown keys and bad values are ignored, numbers clamped. Writing goes to `save.cfg.tmp`, then `SDL_RenamePath` (atomic replace).
- **Asset paths (`core/paths.c`):** every loader (shaders, textures, music, WAV, achievement definitions) builds "<executable folder>/<relative>" through `asset_path`, which falls back to "./" if `SDL_GetBasePath` fails and rejects paths that don't fit the buffer.
- Loaded in `app_init`; written when leaving settings, when starting a game (difficulty), on a new hi-score, and in `app_shutdown`.
- The text format itself lives in `systems/kvfile.c` (shared with the achievements); `save.c` only maps keys to fields.

## Achievements (`systems/achievements.c`, `data/achievements.txt`)
- **Definitions** are data: one `[id]` section each with `name`, `desc`, `event` (an event name), `count` (default 1), `scope` (`lifetime` default, or `game`: progress resets on `GAME_STARTED`), and optional filters checked against the event snapshot: `min_wave`, `min_score`, `min_difficulty` (name or number), `max_lives`, `flawless`, `perfect`. Loaded from `<base path>/data/achievements.txt` in `app_init`; broken entries are logged and skipped. Max 32 (`ACH_MAX`); strings are copied into fixed char arrays.
- **Counting:** for each locked achievement whose event and filters match, `progress++`; at `count` it unlocks once and its index goes to the `pending` queue. Lifetime progress sets `dirty`.
- **Progress file:** pref path + `achievements.cfg`, sections `[unlocked]` (`id = 1`) and `[progress]` (lifetime counts only). Written right after an unlock, and by `app_record_progress` when `dirty` (game over, quit to title, shutdown). Unknown ids are ignored on load.
- **15 achievements (M6):** first blood, 100 / 1000 kills, clear wave 1 / 5 / 10, untouchable (flawless wave), sharpshooter (perfect wave), last stand (clear a wave on 1 life), bullet ballet (10 clashes in one game), 10k / 50k score, hardened (wave 3 on Hard+), insanity (wave 3 on Insane), marathon (25 game overs). **M7 boss achievements (19 total):** warden down (beat a Core Warden), unbroken (beat one without losing a life in its wave), warden hunter (3 in one game), iron nerve (beat one on Insane). The list will keep growing with the game. No secret achievements; all can unlock on any difficulty unless their filter names one.
- **Toast** (`ui/toast.c`): queue of 8 names; the front one slides down from the top centre (0.35 s ease-out, 3.2 s hold, 0.35 s out), with a frame flash on arrival. Updated and drawn by the App above every state; `toast_update` returns true on a toast's first tick, which plays `SFX_ACHIEVEMENT` (synth arpeggio).
- `app_apply_settings` pushes settings into the systems: `art.sprites_enabled / background_enabled`, `postfx.bloom_enabled / crt_enabled`, `world.shake_strength = shake/4`, `audio_set_volumes(master/10 x 0.75, music/10 x 0.6)` (under the stream lock), `SDL_SetWindowFullscreen` only when it changed.
Present mode is vsync, so `SDL_WaitAndAcquireGPUSwapchainTexture` paces the loop to the display.
Each game's World is seeded from the clock in `app_start_game`. The same seed + the same inputs give an identical game (tested).

## Game rules (`game/world.c`)

Phase state machine (`WorldPhase`):

~~~
WAVE_INTRO (1.8 s, move only) -> PLAYING
PLAYING: player hit -> PLAYER_DEAD (1.6 s) -> PLAYING (2 s invulnerable) or GAME_OVER (no lives)
PLAYING: formation reaches the player's row -> a life lost (`kill_player` cause 1); with lives left `restart_wave`: the same wave again from the top, fresh walls, `WAVE_STARTED` value 1; on the last life the usual PLAYER_DEAD -> GAME_OVER
PLAYING: all enemies dead -> +100 x wave bonus -> WAVE_INTRO (next wave)
GAME_OVER: after 1.2 s, FIRE pressed -> new game (hi-score kept); Esc is handled by the play state (back to the title)

Dev cheats (`world_cheat_*`, always compiled so the tests can use them; only Debug builds have keys for them,
handled in `states/play.c`):
- `world_cheat_set_infinite_lives`: `kill_player` no longer takes a life; invaders landing count as a free
  death and `spawn_formation` restarts the same wave. The App keeps the switch (`dev_infinite_lives`) so it
  survives new games and re-applies it to the World every tick.
- `world_cheat_skip_wave`: `start_wave` straight away (no score, no EVT_WAVE_CLEARED); from PLAYER_DEAD the
  ship respawns first (lives at least 1). Does nothing on GAME_OVER.
- Either sets `World.cheated` until the next new game: `add_score` stops raising `hi_score`, every event
  carries `cheated`, and the HUD shows an orange "DEV" line. `app_record_progress` never saves the hi-score of a
  cheated run, not even points scored before the cheat (the whole run is void). Achievements work per EVENT:
  cheat-marked events are ignored, but unlocks/progress earned before the cheat are kept (deliberate, see HANDOVER
  "Review pass 2").
- GAME_OVER (`set_phase`) also clears both bullet pools (nothing is updated on that screen, so shots would freeze).
- `app_start_game` passes `GameSetup.infinite_lives = app->dev_infinite_lives` to `world_start`, which sets the switch BEFORE
  `start_new_game` emits "game started" / "wave 1", so those first events are already marked cheated.
- Entering GAME_OVER (`set_phase`) clears all bombs and blasts: they aren't updated on that screen.
~~~

Per PLAYING tick: player -> formation -> enemy fire -> bullets move -> player bullets vs enemy bullets & enemies -> wave-clear / invasion / enemy bullets vs player.

- **Difficulty:** `World.difficulty` picks a `DifficultyProfile`: formation speed x `enemy_speed`, fire interval / `enemy_fire_rate`, bullet cap + `extra_enemy_bullets` (min 1), enemy bullet speed x `enemy_bullet_speed`, starting `lives`, `respawn_invuln`, and every score (kills, clashes, wave bonus) x `score_multiplier` (rounded). `hi_score` is per mode and difficulty: the App sets it from the save after `world_start`.
- **Formation:** 10x5 grid filled from the current `WaveDef` (`World.wave_def`, see Waves below); empty cells stay dead, so a shape is a grid with holes. `Formation.grid_count` = enemies the wave started with. Grid enemies store a *local* offset from one *origin*. It glides sideways; at the edge it drops 36 units (smoothly) and reverses. Speed = base(wave) x (1 + 1.8 x fraction of the wave's grid enemies killed). Per-wave growth (M8 balancing: wave 18 on Normal far too fast) all goes through `wave_pressure(wave, difficulty)` = pressure_scale x (1 - e^(-(wave-1+pressure_head_start)/10)) (difficulty.c; Normal: 0, 0.33 on wave 5, 0.82 on wave 18, levels off below 1; Hard/Insane start 2/4 waves along it, Easy climbs to 0.75 at most): base speed 70 + 100p, start 0-2 rows (30 each) lower, enemy fire x(1 + p), shots on screen 2 + 5p (rounded), enemy shot speed 520 + 200p, dives x(1 + 0.8p), divers out 1 + 2p. (Before: +15 speed, +15% fire, +25 shot speed per wave, up to 4 rows lower.) The edge test uses the slots of all living grid enemies (diving ones too); the invasion test (`formation_lowest_y`) only enemies in formation.
- **Enemy states (M7):** `IN_FORMATION` (position = origin + local) / `DIVING` / `RETURNING` / `FREE`. Out of formation an enemy has its own `pos`, `prev_pos`, `vel`. `Formation.enemies` has `FORMATION_CAPACITY` = 50 grid slots + 24 spare slots (Splitlings). `alive_count` counts all of them; 0 = wave cleared.
- **Power-ups (M9 stage 1: `game/weapon.c`, `game/pickup.c`, rules in `world.c`):** the ship always has one weapon (`Player.weapon`, `weapon_level` 1-3, `weapon_time`). `player_update` reads the level's row of `WEAPON_DEFS`: auto-fire weapons fire while FIRE is held, the others once per press; `weapon_fire` spawns the volley only if it fits under the level's on-screen cap. Basic = the original rule (one shot per press, 3 on screen); RAPID (hold, 0.13/0.10/0.08 s, 6/8/10 on screen); SPREAD (fan of 3/5/5 at 11/9/9 degrees, level 3 auto); LASER (`BULLET_LASER`, 2400 u/s, 8x64 box, pierces 3/5/8 enemies, level 3 auto). The timer (`WEAPON_TIME` 12 s) runs only while firing is allowed (not in the intro); at 0 the ship is back to basic and `world_update` emits `POWERUP_EXPIRED`. A death takes the weapon (`respawn_player` -> `player_init`). In `collide_player_bullets` a laser bolt destroys enemy shots, bombs, missiles and mines and keeps going; walls and the boss stop it; it hits an enemy once (`Bullet.last_hit`) and loses one `pierce` per enemy. Misses: only bullets with `counts_miss` are counted (`count_missable`): the outer shots of a fan never, and any bullet that hit something stops counting, so one volley is at most one miss. **Drops:** each kill calls `maybe_drop_pickup`: chance = `pickup_drop_chance(type)` (Ray 3% ... Shielded 8%) x `drop_rate` (difficulty 1.3/1/0.85/0.75) + 0.3% per kill since the last drop (pity), at most 2 capsules in play; it uses `World.drop_rng`, its own stream seeded from the game's seed (stream 2), so drops never change the gameplay stream and a Daily run drops the same way every attempt. Capsules fall at 170 u/s with a small sway, lie on the ground line for 3 s (blinking in the last second), and are caught by touching the ship in WAVE_INTRO / PLAYING (not while dead) -> `player_give_weapon` (same weapon: level up; other: level 1; timer refilled), `POWERUP_COLLECTED`. A boss drops one at each phase change (`update_boss`, always, ignoring the 2-capsule limit; added after the stage-1 playtest). GAME_OVER and a new game clear them. HUD: weapon name, level pips and a draining time bar under the ground line, bottom left.
- **Specials and storage (M9 stage 2: `game/storage.c`, `game/world_powerups.c`):** capsules SHIELD (O), DRONES (D), BOMB (B), SLOWMO (T), REPAIR (W) are `pickup_is_special`: caught into `World.storage` (first free slot, `SPECIAL_STORED`; all 3 full -> 250 points, `STORAGE_FULL`). Drop weights (`pickup_choose`): rapid 16, spread 16, laser 14, shield 12, drones 10, slow-mo 10, repair 8, bomb 7. In PLAYING only: `ACTION_SLOT_PREV/NEXT` cycle the selection (`SLOT_SELECTED`), `ACTION_USE` uses the selected one (`SPECIAL_USED` is emitted first, then the effect) or emits `SPECIAL_DENIED` (empty storage, or a shield while one is up). Effects: SHIELD sets `Player.shield`; `player_hit` (shots, rammers, hazards, beams; NOT invaders landing) asks `powerups_absorb_hit` first: the bubble pops (`SHIELD_BROKEN`, 1.2 s invulnerable) instead of a death. DRONES: `player_launch_drones`, 15 s (`DRONE_TIME`, counts only while firing is allowed), two drones follow the ship +-78 with exponential smoothing and fire `BULLET_DRONE` shots every 0.55 s (max 6 on screen; they don't count towards the gun's cap or as misses); the World emits `POWERUP_EXPIRED` (DRONES) when they go. BOMB (`smart_bomb`): every enemy shot, bomb, mine and missile gone; every enemy on screen takes one `formation_hit` (kills via `world_enemy_destroyed` with no drops); a fighting boss loses 12% of max health (`boss_damage`). SLOWMO: `World.slowmo_time` 6 s; `powerups_enemy_dt` gives formation, dives, bombs, boss, hazards, enemy fire and enemy shots 40% of dt (the player, their shots and effects keep real time); faint violet veil; `POWERUP_EXPIRED` (SLOWMO). REPAIR: `barriers_reset` (even on NO COVER waves). A death (`kill_player` -> `powerups_on_death`, then `player_init` on respawn) ends shield, drones, slow-mo and the weapon; the storage survives; a new game clears it. HUD: active specials bottom centre, slots bottom right (selected one framed brighter, its name beside it), shown through deaths.
- **Bonuses (M9 stage 3, `world_powerups.c`, `game/carrier.c`):** **combo:** every kill goes through `powerups_register_kill` (in `world_enemy_destroyed`): a kill within 2 s of the last continues the chain, multiplier = 1 + kills/4 (max x8), and multiplies that kill's points only; the timer running out or a death resets it to x1 (`COMBO_CHANGED`, chime only when it rises). **Extra lives:** `add_score` calls `powerups_check_extra_life`: at 20,000, then every 50,000 (`next_life_score`), up to starting lives + 2 (`EXTRA_LIFE` value 0); a 1-UP capsule (weight 1 in `pickup_choose`, about 1%) gives one too (value 1), or 1,000 points at the cap. **Medals:** each kill also rolls 10% (drop stream, max 3 in play, not counted in the 2-capsule limit) for a medal gem; catching one gives 100 x `medal_chain` (capped at 2,000; `MEDAL_COLLECTED` value = points); a medal reaching the ground vanishes and resets the chain (`pickups_update` returns the misses; `MEDAL_LOST`). **Carrier:** `powerups_wave_started` (from `start_wave`) gives a formation wave a 65% chance of a carrier 10-25 s of play in (drop stream; never on boss waves); `powerups_update_carrier` (enemy time step, PLAYING only) launches it from a random side and moves it; `powerups_shoot_carrier` (before the boss in `collide_player_bullets`; even a laser stops there) takes 2 hits -> 500 points and a guaranteed capsule (`CARRIER_DESTROYED`); the smart bomb hits it too; getting across = `CARRIER_ESCAPED`; a new wave or game over removes it. **Boss defeat** always drops a capsule (`world_boss_defeated`). HUD: COMBO xN with a draining bar and MEDAL <next value> beside the score.
- **Achievements, stats, pad rebinding (M10 stage 4):** 14 new achievements (33) in the data file; new filters `value` (exact) and `min_value` on the event's own value (e.g. `special_used value = 5` = smart bomb, guarded by a test that checks the PickupType numbers; `combo_changed min_value = 8`); `ACH_MAX` 48. `systems/stats.c`: `Stats` (20 lifetime numbers, 64-bit), a bus listener (cheated events ignored), table-driven (key, label, add / keep best), play time from `states/play.c` while PLAYING; saved to `stats.cfg` by `app_record_progress` and at exit; shown on the achievements screen's second page. Gamepad: `Input.pads[action][2]` (SDL buttons, or `INPUT_PAD_LT/RT`: triggers past half way, latched on the axis event as fresh presses), `input_bind_button` (B, Start, Guide reserved), saved as `pad_<name>_<1|2>` (-1 empty); the Controls screen's DEVICE row switches pages.
- **Key rebinding and help (M10 stage 3):** `Input.keys[action][2]` is the live keyboard table (defaults `DEFAULT_KEYS`); `input_bind_key` only rebinds MOVE_LEFT/RIGHT, FIRE, USE, SLOT_PREV/NEXT and MENU (pause), refuses Esc, Enter, Backspace and F9/F10, and takes the key away from any other rebindable slot. Menus read FIXED actions (UP/DOWN, new MENU_LEFT/RIGHT on the arrows and d-pad, `Input.menu_x`), so rebinding can't break them. `input_handle_event` records `last_key` for "press a key". The table is saved as `key_<name>_<1|2> = <scancode>` (save.c; invalid or reserved values keep the default) and copied into the Input by `app_apply_settings`. `states/controls.c` (from Settings) edits it; `states/help.c` (title, HOW TO PLAY) shows 6 pages, the first built from the current keys. Gamepad buttons stay fixed (TD-002, pad untested).
- **Adaptive music (M10 stage 2):** each music slot can have a calm layer (`Audio.music_calm`, the same loop without drums, `tools/make_stems.py`). `audio_mix` plays both at the same position and blends LINEARLY (calm x 1.33 + (full - calm x 1.33) x intensity; linear because the calm layer is part of the full track). The game sets a target (`audio_set_music_intensity`, under the stream lock); the audio thread moves `music_intensity` towards it every frame (calm -> full in 1.5 s, back in 4 s). `world_music_intensity` (pure, tested) reads the World: game over 0, upgrade pick 0.15, intro / dead 0.3; a boss 0.6 / 0.8 / 1.0 by phase; otherwise 0.35 + 0.65 x the strongest of (invaders' height, enemy shots in the air / 10, the last 30 % of the grid) + 0.2 on the last life. `states/play.c` sets it every tick; menus play the full track.
- **Backgrounds (M10 stage 1):** `art_background(wave)` picks one of 11 (`ART_NEBULA`, `ART_BG_1..10`), cycling; `draw_space` crossfades from the last wave's during the first 1.5 s of WAVE_INTRO (smoothstep; the new image is drawn at alpha t over the old, which the premultiplied shader turns into a true crossfade). Menus use `ART_NEBULA`, so wave 1 matches the title. **Screen fades:** `StateStack.fade` is set to 1 when a full (non-overlay) screen is pushed, reset to or uncovered by a pop; it falls to 0 over 0.35 s in `state_update` and `state_draw` paints black at fade squared on top (the switch itself is instant).
- **Phase seams (review pass 4):** while the ship is a wreck (`PLAYER_DEAD`) or the game is over, shots still in flight score, but `run_paused` (world_powerups.c) stops them changing the run: no extra life (deferred: the threshold isn't consumed, and `powerups_on_respawn`, called after the phase switches back to PLAYING, pays it), no combo, no random capsules or medals. A boss's or carrier's guaranteed capsule still drops. A landing restart calls `powerups_wave_restarted`: the carrier is cleared and rescheduled like a wave start, and START SHIELDED is owed (`wave_shield_owed`) and paid on respawn (`player_init` would wipe it before). `update_boss` only makes volley sound and sparks for shots `bullet_spawn` actually created.
- **Upgrades (M9 stage 4, `game/upgrade.c`, `world_powerups.c`):** when a BOSS wave is cleared, `powerups_offer_upgrades` draws 3 different non-maxed upgrades (drop stream) and the World enters `PHASE_UPGRADE` (nothing moves; if everything is maxed it goes straight to the next wave). `powerups_update_upgrade_pick`: MOVE_LEFT / RIGHT pressed change the card (`UPGRADE_SELECTED`), FIRE or CONFIRM takes it after 0.8 s (`UPGRADE_CHOSEN`), then `start_wave`. Ranks live in `World.upgrades` for the whole run (deaths too; `powerups_new_game` clears them). Effects: `powerups_apply_upgrades` (called after EVERY `player_init`: new game and respawn) fills `Player.mods` (speed x1+0.1r, every weapon's cooldown x1-0.1r, basic-gun on-screen cap +r via `weapon_fire`'s `extra_shots`, weapon / drone / slow-mo time x1+0.25r) and `Storage.capacity` (3, or 4); `powerups_wall_hp` = difficulty hp + TOUGHER WALLS rank (`reset_walls` and REPAIR); MAGNET pulls capsules and medals within 180+100r sideways towards the ship at 160+100r u/s; LUCKY x1+0.25r on the capsule drop chance; START SHIELDED sets the shield in `powerups_wave_started`; MEDAL VALUE x1+0.5r medal points. Sprites (stage 5): `pickup_draw_icon` draws a type's generated icon (`ART_PU_RAPID + type`, order checked by a `_Static_assert`) inside a pulsing ring of its colour; medals spin the gem sprite; the storage slots show the icons; the carrier uses `ART_CARRIER` (160 units, flashes white when hit). Vector mode and missing files fall back to the capsule / letter / vector hull. HUD: the pick screen (dim veil, 3 cards, selected one raised and bright, prompt after 0.8 s) and owned-upgrade tags (SPD2, LUCK1...) top right.
- **Bombs and blasts (`game/hazard.c`, rules in `world.c`):** a diving Diver carries `diver_bombs` bombs (difficulty) and drops one when it is within 160 units sideways of the player and at least 260 above them (0.3 s apart). Bombs fall under gravity (700, terminal 520 x bullet speed) and can be shot (+10, `BOMB_SHOT`). A bomb or Splitling reaching the ground starts a **blast** (if the 16-blast pool is full, `ground_blast` does nothing at all: no event, sound, sparks or shake): a dome that grows to `blast_radius` (difficulty: 60 / 85 / 110 / 130) over 0.3 s with an ease-out curve, then fades 0.35 s harmlessly. `collide_hazards` tests the ship's box against the growing circle (nearest point of the box) and against bombs; respawn invulnerability protects. `draw_danger_marks` draws a bar under every falling bomb / Splitling, exactly as wide as its blast, brightening as it gets lower. Bombs are cleared on a death; everything on a new wave.
- **Barriers (`game/barrier.c`, rules in `world.c`):** 4 walls centred at 1/5..4/5 of the width, y = 820 (150 above the ship), each a 7x3 grid of 26x16 segments shaped by a string table (`.#####.` / `#######` / `##...##`, 16 segments; the bottom gap is only the look of an arch, the full middle row still blocks shots). Segments have `barrier_hp` hit points (difficulty: 4 / 3 / 3 / 2) and are rebuilt at every `start_wave`. Player and enemy shots each take 1 hp from the first segment they touch and die (`barrier_hit_effects`); a bomb touching a wall erases every segment within 34 units and is gone (no ground blast); every enemy erases the segments its hitbox touches (`erase_barriers_under_enemies`, PLAYING only): the formation (and a Diver flying home) marches on through, but a DIVING Diver or a Splitling **crashes** (`crash_enemy`), so walls really protect.
- **Crashes** (`crash_enemy`, into a wall or into the ship): never a kill. Explosion + `ENEMY_CRASHED` (value = type, enemy-explosion sound), no points, no `ENEMY_KILLED` (so kill achievements don't count it). A Diver is not destroyed: `formation_send_home` puts it just above the screen, RETURNING to its slot, so crashing can't thin out a wave. A Splitling is removed (`ENEMY_ESCAPED`, as at the ground). All lookups first reject boxes outside the walls' y band (`top`/`bottom`), which kept the tests' run time flat. Drawn as outlined segments with a faint fill, green-cyan when fresh fading to dim magenta, white blink on a hit, slow shimmer.
- **Boss waves (`game/boss.c`, rules in `world.c`):** when the WaveDef is `WAVE_BOSS` (Classic: `boss = warden` on waves 4, 8, 12; generated: every `BOSS_WAVE_EVERY` = 4th wave) `start_wave` calls `start_boss` instead of spawning a formation (`formation_clear`: empty grid, spare slots free). Tier = `++World.bosses_met` (1, 2, 3... per game). Core hp = 45 x (1 + 0.6 x (tier-1)) x `boss_hp` (difficulty 0.7 / 1 / 1.25 / 1.5); turrets 10 x (1 + 0.25 x (tier-1)) x `boss_hp`. The boss flies in during the intro (260 u/s from y -150 to 250), then patrols (150 u/s x 1/1.3/1.6 by phase) and bobs. Fire style by tier (`FIRE_STYLES` in boss.c; wide fans are kept for the later bosses): tier 1 = 1 / 3 / 3 shots per volley by phase, 0.12 rad apart, aim clamped to 25 degrees from straight down (walls give cover), volleys x1.3 slower; tier 2 = 3 / 5 / 5, 0.18 rad, 43 degrees, x1.1; tier 3+ = 3 / 5 / 5, 0.22 rad, 69 degrees (sideways). Phases by core health (>60%, >30%, rest): 1 = each living turret fires an aimed fan (every 1.5 s x style / fire rate); 2 = wider fans every 1.2 s, Splitlings every 7 s (`formation_split` under the core) and a bomb every 2.5 s when over the ship; 3 = fans every 1.0 s plus the LASER: track the ship (420 u/s, 0.5-2 s, stops early once lined up), WARNING line 0.9 s, beam 0.6 s (60 wide, kills the ship in its column, erases barrier segments in it), 4.5 s cooldown; no volleys during warning/firing. Both turrets gone: the core fires 3-shot fans. Hits (`boss_hit`, FIGHTING only): turrets first, then the core (hit box reaches the hull's bottom, and the hull has a channel up the middle so shots can reach it), then the hull (armour: sparks, no damage). Turret destroyed = 250, core destroyed = 1500 x tier (x difficulty score multiplier); enemy shots and bombs are cleared, hit-stop, then a 2.2 s DYING sequence of explosions every 0.12 s. The wave clears when `alive_count == 0` AND no boss is active. DAMAGE (M8 balancing): core health is in damage points (`BOSS_CORE_HP` 150 for the first Normal boss); a core hit does `BOSS_CORE_DAMAGE` (4), a hull hit 1 + round(2 x (1 - off)^2) where off = distance from the core / half the hull width (3 beside the core, 1 at the edges; `BOSS_DAMAGED` value 2); parts lose 1 hp per hit; the Bastion's shield blocks. HIT SHAPES (shots vanished below the Helix's round outline): the hull is hit-tested against its SILHOUETTE, `BOSS_PROFILES` in the generated `game/boss_shapes.c` (`tools/boss_profiles.py` measures each hull sprite: for 48 columns, the top and bottom of the drawing, alpha > 90, in sprite widths from its centre). A part or the core is reached when a shot in its columns gets to its box OR to the hull's outline there, whichever is lower (`reaches`), so a shot under a turret hits the turret where the drawing begins; the Bastion's core counts only inside its own box (behind the shield). `hull_size` is now only used for the death explosions' spread. While the player is dead (or on GAME_OVER) the boss keeps moving but holds fire and drops any laser.
- **Enemy types:** Ray 10, Hex 20, Shard 30, **Diver** 25 (50 while diving), **Shielded** 40 (3 hp: shield ring shows the hits left; a non-lethal hit emits `ENEMY_DAMAGED`, flashes white, cyan sparks), **Splitter** 30 (dies into two **Splitlings**, 15 pts, 34x28 hitbox, drifting down at (±170, 190) and bouncing off the sides; at the ground they explode: `ENEMY_ESCAPED` + a ground blast, no points), **Gunner** 35 (when picked to fire: 50% one aimed shot at 0.85x speed, 50% a 3-shot spread at ±0.28 sideways). Points are x the difficulty's score multiplier.
- **Dives:** `World.dive_timer` (first after 3 s, then 1.6-3.8 s / (1 + 0.1 x (wave-1)) / fire-rate multiplier) launches a random Diver in formation, if fewer than min(1 + wave/4, 3) are out. A dive hops up and outwards, then falls (gravity 900, max 560) while steering towards the player's x at launch; off the bottom it reappears above the screen and flies back to its slot (520 u/s). Speeds x `dive_scale` (= difficulty enemy speed). When the grid stops (player died) divers return.
- **Enemy bodies:** a diving/returning/free enemy touching the (vulnerable) player kills the player and **crashes** (`crash_enemy`, see Crashes): `ENEMY_CRASHED`, not a kill, no points; a Diver flies back to its slot, a Splitling is removed.
- **Enemy fire:** random interval (0.35-1.3 s, divided by the wave factor), bullet cap `min(2 + wave, 8)`. The shooter is the lowest living enemy in a random column.
- **Collisions:** AABB (`aabb_overlap`), brute force (64 bullets x 50 enemies max).
- Player bullets can shoot down enemy bullets (+5). Enemy bullets vanish at the ground line.
- **Player fire:** one shot per FIRE *press* (holding does nothing), 0.18 s cooldown, at most 3 player shots on screen (the basic gun; power-up weapons and the ONE MORE SHOT upgrade change this, see Power-ups below).
- **Effects (particles):** `world.c` spawns them where things happen: enemy killed -> `particles_explosion` (enemy colour); player killed or invasion -> `particles_player_explosion`; player shot (`player_update` returns true) -> `particles_muzzle_flash`; enemy shot -> small downward sparks; bullet vs bullet -> sparks; enemy bullet hits the ground -> upward sparks; every live bullet leaves a trail segment each tick. `particles_update` runs first in every phase, so effects play out during death and game over. Particles use their **own RNG** (stream 2), so tuning effects never changes gameplay randomness.
- **Screen shake:** hits add *trauma* (0..1: enemy kill 0.25, shot clash 0.12, wave clear 0.4, player death 0.85, invasion 1.0), which decays at 1.6/s. `world_draw` offsets the world by trauma² x 18 units x `shake_strength` (an accessibility setting, 1 by default) using sine waves of the tick counter, via `renderer_set_offset`; the background and HUD are drawn unshaken.
- **Hit-stop:** `hitstop_ticks` > 0 freezes `world_update` completely (only trauma keeps decaying): 8 ticks on player death, 6 on wave clear. `world_draw` uses alpha = 1 while frozen. Ordinary kills don't hit-stop, so fire presses are never swallowed.
- **Events, not sounds:** the rules only emit events into `World.events` (see "Event bus"); `audio/sound_events.c` maps them to sounds with the same volumes the old `SoundCue` list used. The World no longer includes anything from `audio/`.
- Passing `NULL` as the bullet pool to `player_update` means "can't fire" (used in the wave intro).

## Waves and modes (M8: `game/wave.c`, `game/wavegen.c`)
~~~
data/waves/classic.txt --wave_set_load (app_init)--> App.classic_waves (WaveSet, 64 WaveDefs)
                                                          | borrowed via GameSetup.classic
start_wave -> load_wave_def:  Classic + set loaded:  *wave_set_get(set, wave)   (a COPY into World.wave_def)
                              otherwise:             wavegen_build(&wave_def, World.wave_seed, wave, difficulty)
           -> WAVE_BOSS ? start_boss : spawn_formation (formation_spawn(&formation, &wave_def, wave))
~~~
- **WaveDef:** `kind` (FORMATION / BOSS) + `cells[5][10]` (an EnemyType, or `WAVE_EMPTY` = `ENEMY_TYPE_COUNT`). Note: a zeroed WaveDef is NOT empty (0 = `ENEMY_RAY`), so builders fill cells with `WAVE_EMPTY` first.
- **Classic file:** kvfile format, `[wave N]` sections numbered 1.. with no gaps, `row = ` lines (letters R H S D O X G, `.` empty; short rows padded with empty cells; max 5), `boss = warden`, `[loop] from = N` (default 1). Rejected as a whole (logged, set left empty) if: no waves, a gap, a formation wave with no enemies, or the loop point outside the list. Past the last wave, `loop_from..count` repeat. The shipped file reproduces the pre-M8 table exactly (12 waves, loop from 9).
- **Generator:** a pure function of (seed, wave, difficulty) with its own `Rng` on stream = wave number, so each wave is independent of the others. Wave % 4 == 0 is a boss. Otherwise: a shape from 9 string masks (wave 1 always `full`), budget = average cost per enemy min(1.3 + 0.3 x formation index, 3.8) x `wavegen_budget` (difficulty 0.85 / 1 / 1.15 / 1.3) + 0.8 x (1 - cells/50), times the cell count. Costs: Ray 1, Hex 2, Shard 3, Diver 3, Splitter 4, Gunner 5, Shielded 5. All rows start as Rays; a type on its unlock wave (Diver 2, Shielded 3, Splitter 5, Gunner 6) is forced into a random row, which is then locked; 60 random upgrade attempts buy what fits; rows are sorted by cost, toughest on top (the shape stays put). One type per row.
- **Modifiers (M8 stage 2):** `WaveDef.modifiers` bit flags (`WAVE_MOD_*`, names/keys in one table in wave.c). FAST MARCH: base speed x1.35, dive speed x1.15. BARRAGE: enemy fire interval / 1.5, bullet cap +2. NO COVER: barriers zeroed after `barriers_reset`. DIVE STORM: dive interval / 2, +2 Divers out at once (only picked for waves with Divers). LOW ORBIT: formation origin +60 units. Wave-clear bonus x (1 + 0.5 per modifier). Generator: none before wave 3; one with chance min(0.3 + 0.04 x (formation index - 2), 0.6) x `wavegen_budget`, a second from formation index 6 with 0.3 x `wavegen_budget`. Classic file: `modifiers = fast, barrage` (keys fast / barrage / nocover / divestorm / low; none used in the shipped file). HUD: names under the lives while the wave lasts; at the wave intro they replace "GET READY" ("A + B", "BONUS UP").
- **Boss roster (M8):** six `BossType`s share one `Boss` struct. Data per type in `TYPES` (boss.c): name, data-file key, hull/core/part boxes and offsets (measured on each sprite), part count (0-2) and kind (turret / bay / pod), hover height, sprite width, colours. Behaviour per type in one ATTACK SCRIPT each (`attack_warden` ... `attack_bastion`), using shared weapon helpers that fill `BossActions`: `add_fan` (aimed, clamped by the tier's `FireStyle`), `add_arc` (an ARC BURST: shots spread evenly over the downward arc, +-70 degrees from straight down, `SPRAY_HALF_ARC`, with a gap placed 20-50 degrees beside the ship so the player must move), sprinkler shots, all sprays leaving from `spray_muzzle` (the middle of the hull's lower edge, or under a pod) so no boss shot starts inside the hull or flies upwards (full-circle rings flew off the top and the boss moved through its own shots), drones, mines, missiles. `BossActions` carries up to 48 shots (each with a speed scale) plus 4 drones / mines / missiles; `volley_sound` decides whether a fire sound plays (spirals don't sound every shot). Scripts (phase 1 -> 2 -> special):
  - WARDEN (2 turrets): aimed fans -> + bombs, Splitlings -> tracking laser (as in M7).
  - HIVE (2 bays): 2-shot fans + each living bay launches a drone every 4.5/3.8/3.2 s -> + mines every 3.5 s -> swarm of 4 drones every 9 s.
  - PRISM (no parts): 11-shot arc bursts (gap 2) from its tip every 2.4/2.0/1.8 s -> + aimed triples -> SWEEPING BEAM: 1.1 s warning line at the start angle, then 2.4 s sweep from +-55 degrees to the other side (starting on the far side from the ship); the beam stops at the first wall segment on its line (`beam_reach`, a ray march in world.c, 8-unit steps), doesn't damage walls; volleys hold while it runs.
  - HELIX (2 pods): SPRINKLER bursts (2.6 s on / 1.2 s off, a shot per arm every 0.24 s; each arm's angle = 70 degrees x sin(phase), arms spread in phase; 2 arms -> 3; one fewer per destroyed pod) -> + a 7-shot arc from under each living pod every 3 s -> + a second sprinkler sweeping the other way.
  - STINGER (2 missile pods): aimed fans (3/3/5) + homing missiles from the pods (one pod in phase 1, taking turns) -> + mines every 4 s -> salvo of 3 missiles every 9 s.
  - BASTION (no parts): a 12-segment SHIELD ring (ellipse 70 x 40, gaps at segments 0/4/8) turning round the core at 0.8/1.1/1.6 rad/s; shots whose nose hits a solid segment are absorbed (`BOSS_PART_SHIELD`, `BOSS_ARMOR_HIT` value 1); the core's hit box is only the core, so shots must pass a gap. 13-shot arc bursts (gap 3) from its lower wall -> + 2 drones every 5 s -> 2 homing missiles every 4.5 s, faster shield.
  Patrol speed per type (Bastion 0.5x ... Stinger 1.3x). SIZE: `TYPES` holds sizes as measured on the sprites plus a `scale` (0.82-0.9); `boss_type_info` returns a copy with every size/offset already scaled (built once, on first use), and the vector hulls/parts/shield are drawn through `P(dx, dy)` / `outline(..., k, ...)` with the same scale. Hover heights (330-385) keep the art's top (`art_top`) below `BOSS_UI_BOTTOM` (190, the HUD boss bar and name) at the top of the +-10 bob; bosses enter at 330 u/s (in place before the 1.8 s intro ends); the patrol turns at max(230, half the art's width + 10) from each edge. The Warden's turret aiming and laser tracking are unchanged.
- **Boss variants:** `boss_variant_info` table, on top of any type: FORTIFIED (parts x2 hp, core x0.85; part-less bosses core x1.3), BROOD (Splitlings from phase 1 every 4.5 s, core x0.9, attacks x1.1 slower), LANCER (special one phase earlier, special cooldown x0.75, attacks x1.15 slower), GUNSHIP (+2 shots per fan, arcs +4 shots, sprinklers +1 arm, +1 missile, attacks x0.8, core x0.85). The tier's `FireStyle` (fan aim limit and size) still applies.
- **Which boss:** `WaveDef.boss_type` + `boss_variant`. Classic file: `boss = <key>` (warden / hive / prism / helix / stinger / bastion; unknown = warden, logged) and optional `variant = <name>`; Classic now has 24 waves with each boss once (4 Warden, 8 Hive, 12 Prism, 16 Helix, 20 Stinger, 24 Bastion), loop from 5. Generator (`wavegen_pick_boss`): boss 1 is the Warden, bosses 2-6 the other five once each in a per-run shuffle (Fisher-Yates on its own RNG stream 0xB055), all plain; from boss 7 a random type with a variant 75% of the time. Shown as "HIVE CARRIER: LANCER" on the health bar and in the intro.
- **New hazards and enemy (M8):** MINES (`hazards_drop_mine`): fall at 220 slowing to a 55 u/s drift; lit when the ship is within 150 (0.6 s fuse, fast blink), or go off at once on a wall (erasing a 40-unit circle), the ground or touching the ship; an AIR blast (full ring, radius 105, `EVT_BLAST` value 2). Shooting one gives 20 and sets it off where it is. MISSILES (`hazards_launch_missile`, 330 u/s x bullet speed): turn towards the ship at up to 1.9 rad/s until within 260 in height of it (above the walls), then fly straight (`committed`; the World marks the landing spot on the ground, `draw_missile_marks`); always heading downwards at most 35 degrees off vertical (`limit_slant`: sideways speed <= 0.70 x falling speed), so one can always be outrun (unfair under the walls); a wall stops them (26-unit chunk), the ground or 7 s ends them (`BULLET_FIZZLE` value 1); hit = a life (cause 2); shot down = 25 (`BOMB_SHOT` value 1). DRONES: `ENEMY_DRONE` (20 points, vector only) in the formation's spare slots via `formation_add_drone`, FREE state, steering at `Formation.drone_target_x` (the World sets it to the ship's x every tick) while falling at 125; max 8 alive; crash like Splitlings; at the ground they fizzle (no blast). `BULLET_POOL_SIZE` is 128 (the Helix peaks around 90 enemy shots on Hard). New events `MISSILE_LAUNCHED`, `MINE_DROPPED` (with sounds); player deaths, wave starts and boss starts clear bombs, mines and missiles (`hazards_clear_bombs`).
- **Modes (`GameSetup.mode`):** Classic (the file; falls back to the generator if it couldn't be read), Endless (`wave_seed` = 64 bits drawn from the gameplay RNG at every new game, so "play again" gives new waves), Daily (`run_seed` = `wavegen_daily_seed(local date)`; every new game reseeds the gameplay RNG and uses the same `wave_seed`, so each attempt is the same run). The title offers Classic and Endless (`TITLE_MODES = 2`) until Daily's scoring lands (M8 stage 3).

## Memory & ownership

| Object | Lives in | Owner | Created / destroyed by |
|---|---|---|---|
| `App` | stack of `main()` | main | `app_init` / `app_shutdown` |
| `SDL_Window`, `SDL_GPUDevice` | SDL (heap) | App | `app_init` / `app_shutdown` (window created from a property set; `NEON_DISPLAY` env var picks the monitor via `pick_display`, whose `SDL_GetDisplays` array is freed right away) |
| `SaveData`, `StateStack`, the four `Menu`s | embedded in App | App | `app_init` (save loaded) / written in `app_shutdown` |
| `EventBus` (listener list with BORROWED ctx pointers to `app->audio`, `app->achievements`) | embedded in App | App | `app_init` (subscribed) / nothing to free |
| `Achievements` (defs, progress, pending; ~6 KB, strings copied in), `Toast` | embedded in App | App | `app_init` (data file + progress read; the file buffer from `SDL_LoadFile` is freed right after parsing) / progress written in `app_shutdown` |
| `EventQueue` (256 events; a smart bomb can emit ~150 in one tick) | embedded in World | World | cleared by `world_update`; read by `app_dispatch_events` |
| `Renderer`, `Input`, `World`, `Audio`, `Art` | embedded in App | App | `*_init` / `*_shutdown` (`art_load` / `art_release`) |
| Art textures (ship, 8 enemy types, 6 boss hulls, 10 power-up icons, the carrier, nebula: one per ArtId) | GPU | Art | `art_load` (after `renderer_init`) / `art_release` (before `renderer_shutdown`). A failed load leaves that slot empty -> vector fallback |
| Sampler, 1x1 white texture | GPU | Renderer | `renderer_init` / `renderer_shutdown` |
| Music tracks (`Music`, 16-bit stereo, ~5.5 MiB per loop) and their calm layers (same size, M10) | heap (`SDL_malloc`, start-up only) | Audio (`music[]`, `music_calm[]`) | `audio_load_music` / `audio_shutdown` (after the stream is destroyed) |
| Sample sound sets (`sound_sets[1..]`) | heap (`SDL_ConvertAudioSamples`) | Audio | `audio_load_sfx_set` / `audio_shutdown`. None loaded at the moment |
| `SDL_AudioStream` (+ its audio thread) | SDL | Audio | `audio_init` / `audio_shutdown` (destroyed BEFORE the sounds are freed) |
| Synth sound buffers (`sound_sets[0]`, one per SfxId) | heap (`SDL_calloc`, start-up only) | Audio | `sfx_generate` / `audio_shutdown` (`SDL_free`) |
| Shape pipeline, vertex buffer, transfer buffer | GPU | Renderer | `renderer_init` / `renderer_shutdown` |
| `PostFx` | embedded in Renderer | Renderer | `postfx_init` (first in `renderer_init`: it picks the MSAA sample count the shape pipeline must match) / `postfx_shutdown` (last in `renderer_shutdown`) |
| Post pipelines (down, up, composite), sampler | GPU | PostFx | `postfx_init` / `postfx_shutdown` |
| Scene texture, 4x MSAA scene texture, up to 6 bloom textures | GPU | PostFx | `postfx_resize` (recreated when the game area's pixel size changes) / `postfx_shutdown` |
| `SDL_Gamepad *` (up to 4) | SDL | Input | opened on GAMEPAD_ADDED, closed on REMOVED / shutdown |
| Player, 2 BulletPools, Formation, Rng, ParticleSystem (~90 KB, with its own Rng), Hazards (16 bombs + 16 blasts), Barriers (4 x 21 segments), Boss, Pickups (10: capsules + medals), drop Rng, Storage (3 slots, 4 with the upgrade), Carrier, Upgrades + the current offer | embedded in World | World | `world_start` (no heap memory; Barriers rebuilt by `start_wave`) |
| Keyboard state array | SDL | SDL (borrowed, read-only) | |
| Glyph table, enemy shapes, binding tables | static read-only data | the module | compile time |

Rules:
- **No heap allocation during gameplay.** Pools are fixed arrays with `alive` flags.
- Pointers returned into pools (`bullet_spawn`, `formation_pick_shooter`) are only valid for the current tick.
- Shutdown order is the reverse of init. `app_shutdown` calls `SDL_WaitForGPUIdle` before releasing GPU resources.
- Every `*_shutdown` is safe to call on a partly initialised object (NULL checks).

## Rendering (`render/`)

Shapes **and sprites** are batched together, drawn into an **HDR off-screen texture**, then post-processed:
1. `renderer_begin_frame` acquires a command buffer and **maps** the transfer buffer (with cycling), giving a `Vertex *` straight into GPU-visible memory.
2. `renderer_triangle` / `renderer_rect` / `renderer_line` / `renderer_sprite` append vertices (position + UV + RGBA, 32 bytes). There's a 65,536-vertex cap per frame. Lines are quads with square end caps. Colours are **HDR**: r/g/b may exceed 1.0 (`color_scale`).
   - **Textures in the batch:** flat shapes sample a 1x1 white texture at UV (0.5, 0.5). Whenever the texture changes, a new **draw run** starts (`DrawRun`: texture + first vertex, max 256 per frame). Submission order = draw order, so sprites and shapes interleave correctly.
   - `renderer_sprite` draws a whole texture as a (rotatable) quad, multiplied by an HDR tint, so sprites bloom like neon lines.
   - **Premultiplied alpha:** `texture_load` multiplies rgb by alpha; `shape.frag` outputs `texel * (rgb * a, a)`; blending is `ONE, ONE_MINUS_SRC_ALPHA`. Same result as before for flat shapes, no dark fringes on sprite edges.
   - Textures are `R8G8B8A8_UNORM` with a full mip chain (`SDL_GenerateMipmapsForGPUTexture`), sampled linear/linear-mip/clamp.
3. `renderer_end_frame`:
   - unmaps and runs a copy pass (transfer -> vertex buffer), acquires the swapchain;
   - computes the **letterboxed viewport** (16:9, centred) and calls `postfx_resize` so the scene texture has exactly the viewport's pixel size (sharp at any window size);
   - **scene pass:** clear to black, push the projection matrix (logical units -> clip space, y flipped), one draw call per draw run (binding its texture), into the **4x MSAA** RGBA16F texture, which is **resolved** (samples averaged) into the scene texture as the pass ends (`postfx_scene_target`). If the GPU lacks 4x MSAA for RGBA16F, shapes go straight into the scene texture;
   - `postfx_apply`: the bloom and composite passes below. Then submit.

**Post-processing (`postfx.c`)**, all full-screen-triangle passes:
~~~
scene --down(threshold+Karis)--> bloom[0] --down--> bloom[1] ... bloom[N-1]   (each half size, N <= 6, min 8 px)
bloom[N-1] --up(tent, additive blend)--> bloom[N-2] ... --> bloom[0]
composite: aces((scene + bloom[0] * strength) * exposure) -> swapchain, letterbox viewport, bars cleared black
~~~
Defaults: threshold 0.6 (soft knee), strength 0.8, exposure 1.0. Bloom ("glow") and the CRT look are switched in the settings screen. CRT (in `composite.frag`): chromatic aberration growing towards the edges up to 2 output pixels (measured in pixels via the `texel` uniform, so 4K gets the same thin fringe as 1080p; a fraction of the image made it twice as wide at 4K and looked blurry), scanlines every 3 output pixels (count passed as a uniform), vignette.
- `renderer_set_offset` adds an offset to every vertex pushed afterwards (screen shake); `renderer_begin_frame` resets it.
- `neon_line` draws one line at `NEON_INTENSITY` (2.0) x its colour; bloom provides the glow. `neon_poly` draws closed outlines from a point array + count.
- `font_draw_text` draws strings from stroke data (`"x1y1x2y2"` digit strings per glyph), aligned left, centre or right.

Draw order in `world_draw`: background colour, nebula (if loaded/enabled, 0.65 brightness, unshaken), starfield, ground line, barriers, danger marks, formation, boss (its type's hull sprite from `BOSS_ART`), hazards (bombs, mines, missiles, blasts), bullets, player (hidden while dead), particles, HUD.

**Sprites (`game/art.c`):** `art_get(art, id)` returns the texture, or NULL when `art` is NULL (headless tests), the layer is switched off (settings: GRAPHICS = VECTOR, BACKGROUND = OFF) or the file didn't load; callers then draw the vector shape. Enemies keep their vector-era motion in code: Rays squash/stretch (flap), Hexes pulse in brightness, Shards rock ±7°. M7 types: Divers turn to their heading, Splitters strain apart (width ±6%), Splitlings spin, Gunners recoil (±2 y), and the Shielded sprite is only the body: its shield ring (segments = hits left) is still drawn in code on top (`draw_shield_ring`, shared with the vector shape). A just-hit sprite is drawn at double glow (white-hot). Sprite widths: Ray 88, Hex 74, Shard 78, Diver 64, Shielded 50, Splitter 64, Splitling 22, Gunner 44, ship 90 (height from the image aspect; the ship's is squashed to 82%). Glow tint 1.3 (enemies) / 1.4 (ship). Hitboxes are unchanged. Sprite PNGs are neon on black: `tools/process_sprite.py` takes alpha from brightness.

**Boss sprite:** `boss_draw` takes the hull texture (borrowed, NULL = vector hull) from `world_draw` (`art_get(art, ART_BOSS)`), so `boss.c` doesn't know about `Art`. The hull image is drawn 600 wide (`BOSS_SPRITE_WIDTH`); the turrets, core and laser are always drawn in code on top, because they change (flash, destroyed, phase colour). The part positions were measured on the image so the turrets sit in its sockets and the core in its hexagon: turrets at (±121, 70), core at (0, 6), hull box 500x150, beam from y + 105 (drawn 624 wide). The image is padded so its symmetry axis (through the sockets and the hexagon) is its exact centre: its horns are not symmetrical, so trimming had centred it 21 px off. The turrets and core are round (circle polygons) to suit the curved hull. **Turret aim:** `Boss.turret_aim[i]` (radians from straight down) swings towards the player at 1.6 rad/s (`TURRET_TURN_SPEED`), clamped to the tier's `max_angle` by the same `aim_angle()` the shots use, so a barrel shows where its shots can go; it returns to straight down when there's no player. Volleys start at the barrel tip (`TURRET_BARREL` 34). `BOSS_HOVER_Y` is 300 so the image's horns clear the HUD health bar.
Shader resource conventions for SDL_GPU + SPIR-V: vertex uniforms are `set = 1`, fragment samplers `set = 2`, fragment uniforms `set = 3`. Uniform blocks are padded to 16 bytes (std140) and mirrored by C structs in `postfx.c`.

## Audio (`audio/`)

- **Synth (`sfx.c`):** each sound is 1-2 layers from the `SFX_DEFS` table: oscillator (square/saw/triangle/sine/sample-and-hold noise) with an exponential pitch slide or stepped arpeggio -> one-pole low-pass (sweepable) -> attack + `(1-t)^power` decay. Generated once in `audio_init` (heap buffers, 48 kHz mono float); deterministic.
- **Mixer (`audio.c`):** `SDL_OpenAudioDeviceStream` (F32 stereo 48 kHz) with a get-callback on SDL's audio thread. The callback mixes active voices into `mix_buffer` (inside `Audio`, no malloc) in 1024-frame chunks, applies master volume (0.6) and a cubic soft clip, and pushes it with `SDL_PutAudioStreamData`. SDL holds the stream lock during the callback; `audio_play` takes the same lock (`SDL_LockAudioStream`) while claiming a voice, stealing the one that STARTED earliest (`Voice.started` from `Audio.voice_counter`) if all 24 are busy. Panning is equal-power, limited to 60%.
- **Sound sets:** `sound_sets[set][SfxId]`; set 0 is the synth (default), sets 1-3 can hold WAV samples (`audio_load_sfx_set`, `assets/sfx/<dir>/<sfx_name>.wav`, x0.5 gain). `audio_play` uses `sfx_set` and falls back to set 0 for sounds a set lacks. No dev key switches sets any more (M5); `audio_set_sfx_set` does.
- **Music:** `audio_load_music` decodes an .ogg (must be 48 kHz) into a `Music` slot at start-up; `audio_play_music` sets `music_current`/`music_pos` under the stream lock. The callback adds the current track (`music_volume`, from the MUSIC setting: 5/10 -> 0.3 by default) before master volume and soft clip, wrapping to frame 0 at the end. The loops are cut on bar lines with a 1-beat crossfade (`tools/make_loop.py`), so the wrap is seamless. Three loops are loaded: `dark_120` (menus), `dark_128` (game) and `dark_136` (boss).
- No audio device -> `audio_init` logs and returns false; `audio_play` / music calls do nothing on a NULL stream (and no music memory is spent).

## Input (`input/input.c`)

- Actions: `MOVE_LEFT`, `MOVE_RIGHT`, `FIRE`, `MENU` (Esc / Start), and for menus `UP`, `DOWN` (arrows, W/S, d-pad), `CONFIRM` (Enter, pad A), `BACK` (Esc, Backspace, pad B). Esc is bound to both MENU and BACK. `move_y` mirrors `move_x` (keys, d-pad, left stick Y). Bindings are static tables (2 keys + 2 pad buttons per action).
- `input_handle_event` **latches** non-repeat KEY_DOWN and GAMEPAD_BUTTON_DOWN events into `latched[]`, so a tap shorter than one tick is never lost.
- `input_update` runs once per tick: `down[]` (polled or latched), `was_down[]`, `pressed[]` (newly down or latched), then clears latches. `move_x` is -1..1 (the strongest of keys, d-pad and left stick, with a 20% deadzone).
- Gamepads are opened on `SDL_EVENT_GAMEPAD_ADDED` (SDL also sends this for pads connected at start-up). The gamepad path is **untested on hardware**.

## Testing

- Particle pool test: overfilling fails safely (NULL), `alive_count` matches a recount every tick, everything expires within 3 s, slots are reused. The session test checks particle counts stay in range and that effects appear.
- `tests/test_audio.c` (ctest `audio`): every sound generates, has a sane length, is finite, within -1..1, audible; buffers are freed (ASan). A missing .ogg / .wav fails cleanly (nothing allocated); every shipped music loop decodes to 10 s - 2 min of audible, unclipped 48 kHz audio.
- Asset fallback (manual check): with `build/assets` moved away, every image logs "not loaded" and the game draws vectors.
- Juice test: hit-stop freezes the tick counter for exactly its ticks; trauma decays to 0; `world_start` emits `GAME_STARTED` then `WAVE_STARTED` (wave 1).
- New enemies (`test_new_enemies`): Shielded takes 2 damaging hits then dies; a Splitter makes exactly 2 Splitlings that later explode at the ground; a launched Diver dives low and returns to its slot; Gunners fire angled shots. `test_late_waves` starts sessions on waves 2-9 (Hard) and checks the enemy count against events every tick. `test_hazards`: with the blast pool full a landing Splitling makes no blast event; an invasion game over leaves no bomb or blast behind; a shot bomb sends `BOMB_SHOT`, never `SHOT_CLASH`; a blast beside the ship kills it (cause 2) and one 400 away doesn't; a far bomb lands and blasts harmlessly; a bomb above the ship is shot down (clash, no blast); a landing Splitling blasts in the same tick; blast radius grows and bombs per dive never shrink with difficulty. `test_late_waves` also requires bombs and blasts to happen. `test_barriers`: 64 fresh segments; an enemy shot aimed at the ship is stopped by the wall (ship unhurt, shot gone); a player shot above the walls still hits an invader; a Diver ramming the ship crashes (one life, not killed, flies home); the marching formation erases segments without losing or crashing anyone; a real wave clear rebuilds the walls; shooting from under a wall breaks one segment after exactly `max_hp` hits; an enemy shot hits a wall; a bomb blows out 2+ segments without a ground blast; Splitlings crash into a wall (segments lost, gone as ESCAPED, no KILLED, no points); a diving Diver crashes, is not killed, reappears above the screen and gets back to its slot (alive count unchanged); a new wave rebuilds the walls; easier levels have tougher walls. `test_boss`: Classic boss waves are 4/8/12/16 (after the loop) and Splitters/Gunners are on waves 5/6; wave 4 has no formation and a boss flying in (`BOSS_APPEARED`), no wave clear while it lives; a core hit does 4 damage, a hull hit near the core more than one out on a wing (at least 1); a turret is destroyed for 250; phases follow health; the phase-3 laser always warns first; the first boss's shots stay within 25 degrees of straight down (checked on every bullet for 90 s), the third boss's reach past 45 degrees; then catches a ship under a wall and burns the wall; destroying the core gives 1500, explodes, clears the wave and wave 5 has a full formation; health grows with tier and difficulty; a 90 s Insane bot fight keeps events consistent (`test_boss` is the boss function inside `test_world.c`; the separate `test_bosses` binary covers all six bosses). `test_progression`: `wave_pressure` rises and stays below 1 on every level; the four levels form a ladder on every wave 1-40 (march, fire, shot speed, shots on screen never lower on a harder level) under fixed ceilings; base speed never above 170 (x1.35 FAST) and the start never more than 2 rows lower up to wave 40. `test_walls_on_restart`: an ordinary death leaves damaged walls as they are; a landing costs one life, restarts the full wave at the top with fresh walls (`WAVE_STARTED` value 1); on the last life a landing ends the game. `test_cheats`: 3 minutes of standing still with infinite lives (several deaths and a landing) keep the lives and never reach game over; wave skips give no score and no WAVE_CLEARED; a cheated game never raises the hi-score; a new game is clean.
- Events (in the `test_world` session): every tick, the change in living enemies equals spawned - killed - escaped events, the `SCORE_CHANGED` values add up to the score change, `WAVE_CLEARED` reports the wave just cleared, exactly one `GAME_OVER` per game over, and no event is ever dropped.
- `tests/test_achievements.c` (ctest `achievements`): queue overflow, two listeners with their own ctx, event names round trip; event -> sound mapping (and silent events); definition parsing (defaults, filters, broken entries skipped); unlocking (lifetime count, cap, unlock once, per-game reset, wave / difficulty / flawless / lives / score filters); progress text round trip, junk tolerance, clamping, real file write + read; the shipped `data/achievements.txt` loads all 19 and the boss ones unlock as intended (flawless, per-game count, Insane); a 5-minute headless bot game through a real bus unlocks first blood and wave 1, reports each unlock once, and not Insane-only ones.
- `tests/test_wavegen.c` (ctest `wavegen`): the generator over 200 seeds x 4 difficulties x 24 waves (boss every 4th with an empty grid, 20-50 enemies, wave 1 full, only unlocked grid types, a type always present on its unlock wave, shapes vary); same seed = byte-identical waves, other seeds differ; Daily seeds per date; average enemy cost grows with the wave and the difficulty; the Classic file reader (letters, `.`, short rows, boss, loop mapping, clamping; rejects empty / gapped / enemy-less / bad-loop files); World modes (Endless formation = its WaveDef, boss tiers 1-3 on 4/8/12, play again = new Endless seed, Daily replays the same run, Classic without a file falls back to the generator); a bot plays 14 Endless waves on each difficulty with events matching the enemy count. Stage 2: modifier rules over 300 seeds (none on waves 1-2 or boss waves, at most 2, no unknown bits, DIVE STORM only with Divers, 20-75% of waves modified, some doubles), boss variants (first boss standard, later never, every variant turns up); `modifiers =` and boss variant names in the wave file; in the World (via a test-made wave list): NO COVER has no walls, FAST is faster, LOW starts 60 lower, BARRAGE fires 25%+ more and DIVE STORM dives 50%+ more over 30 s, two modifiers double the clear bonus (exactly 200 on wave 1); variant hp (FORTIFIED turrets x2, less core), BROOD spawns in phase 1 (standard doesn't), LANCER lasers in phase 2 (standard doesn't), GUNSHIP puts more shots on screen.
- Seven ctest binaries: `world`, `audio`, `systems`, `achievements`, `wavegen`, `bosses`, `powerups`. Review pass 4 added phase-seam tests: a landing restart (carrier redone, START SHIELDED paid on respawn), posthumous kills (score counts; no life, combo or random drop; a deferred extra life is paid on respawn), and boss volleys with a full bullet pool (no sound for shots that didn't spawn).
- `tests/test_world.c` drives `world_update` with a scripted bot (tapping fire): invariants every tick, all phases reached, restart resets correctly, hi-score kept, same seed = same result, pool exhaustion and recycling, and fire rules (holding = 1 shot, max 3 in flight).
- `tests/test_systems.c` (ctest `systems`): save format round trip, tolerance (garbage, unknown keys, CRLF, clamping, missing final newline), buffer too small, a real write + read of a temp file next to the binary; menu wrap-around, key-repeat timing, confirm/back/left/right events.
- Difficulty (in `test_world`): every level is harder than the one before in every multiplier; out-of-range ids fall back to Normal; 2 simulated minutes on each level keep the invariants.
- Manual check of a clean exit: start the game in the background and stop it with **SIGTERM** (`pkill -TERM`), not SIGINT: a background job started from a script ignores SIGINT, so SDL never installs its Ctrl+C handler.
- Run: `ctest --test-dir build --output-on-failure`. Runs under ASan/UBSan in Debug.

## Build

- CMake, C17, `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes` on all targets.
- Debug: `-fsanitize=address,undefined` (option `NEON_SANITIZE`). Release: `-O2`.
- Debug: `NEON_DEV_CHEATS=1` (option `NEON_DEV_CHEATS`, default ON) binds F9 / F10 to `ACTION_DEV_LIVES` / `ACTION_DEV_SKIP`. Release builds have no bindings and no handling code.
- `neon_core` links `m` (libm) for stb_vorbis. Third-party code is compiled inside our .c files with its warnings silenced by `#pragma GCC diagnostic`, so our strict flags still apply to our own code.
- `glslc` compiles shaders via `add_custom_command`, so editing a shader rebuilds it.
- `compile_commands.json` is exported (symlinked at the repo root for clangd, and git-ignored).
