# Asset sources

Every generated asset, with what's needed to regenerate it. Images are made with
`artkit` (a small personal ComfyUI command-line wrapper, not part of this repo) on a local ComfyUI. The seed is derived from
`<project seed>:<key>`, so re-running the same `artkit gen <project> <key> --prompt ...`
reproduces the image. Full prompt + ComfyUI graph: `~/projects/<project>/out/<key>_<seed>.json`.

## Sprites (`assets/sprites/`)

artkit project `neon_invaders` (the game's old working title: the artkit projects keep that name on purpose, because their seeds derive from it; the game itself was renamed Neon Bulwark on 2026-11-26) (model **Z-Image-Turbo** `z_image_turbo_bf16`, 8 steps, cfg 1,
project seed 80, 1024x1024). The project's style prefix is part of every prompt:

> glowing neon vector line art, 1980s arcade vector graphics aesthetic, thin luminous outlines with soft glow, pure black background, crisp clean shapes,

and every sprite prompt ends with:

> , seen from directly above, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text

| File | Key (picked from _a/_b/_c) | Seed | Subject prompt |
|---|---|---|---|
| `ship.png` | `ship_c` | 3609992454336156922 | a sleek arrowhead-shaped starfighter spaceship pointing straight up, swept-back chevron wings, cyan neon outlines with small magenta lights on the wing tips, a glowing orange engine at the back |
| `ray.png` | `ray_c` | 7741107181055105648 | a small alien creature shaped like a manta ray with wide flat angular wings, a single glowing eye in the centre of its body, bright green neon outlines |
| `hex.png` | `hex_b` | 6642166650042742463 | a small alien drone with a hexagon-shaped body, a glowing square core in the centre and two short antennae on top, amber orange neon outlines |
| `shard.png` | `shard_b` | 2659345233711322521 | a crystalline alien shaped like a tall diamond, a smaller diamond nested inside it, two thin spikes pointing out sideways from the left and right corners, magenta pink neon outlines |

**M7 sprites** (same project, prompt shape and suffix; picked from the a/b/c candidates):

| File | Key | Seed | Subject prompt |
|---|---|---|---|
| `diver.png` | `diver_a` | 8433475842880468629 | a small swift alien interceptor shaped like an arrowhead pointing straight down, two swept claw-like wings reaching up at the back, a small glowing engine at the top, electric blue neon outlines |
| `shielded.png` | `shielded_c` | 1391734543913765551 | a small armoured alien drone with an octagon-shaped body and a glowing round core in the centre, thick armour plates, violet purple neon outlines |
| `splitter.png` | `splitter_a` | 3242303324688331623 | a crystalline alien made of two triangles meeting tip to tip like a bow tie, a glowing jagged crack running down the middle between them, hot red neon outlines |
| `splitling.png` | `splitling_a` | 63991396220624376 | a tiny triangular alien shard pointing up with a single small glowing dot in its centre, orange red neon outlines |
| `gunner.png` | `gunner_a` | 5209538042390131658 | a small alien gun turret with a wide trapezoid armoured body, one long cannon barrel pointing straight down, two short horns on the top corners, a glowing square sensor in the middle, acid yellow neon outlines |
| `boss.png` | `boss_e` | 2514745390665090888 | a huge alien battle fortress hull, a very wide flat angular armoured crescent shape like a crown or a crab shell, much wider than tall, layered armour plates, a hollow empty diamond-shaped opening in the very centre, two empty round sockets on the lower left and lower right, not an aircraft, no wings, no engines, violet purple neon outlines (1280x720; keys boss_a-c with an "alien mothership" prompt came out as jet fighters and were rejected) |

Extra processing: `diver.png` hue-shifted from cyan to electric blue so it doesn't look like the player's ship
(`magick diver.png -modulate 100,100,119 diver.png`). `boss.png` was padded first because its horns touch the frame
edge (`magick <generated.png> -depth 8 -background black -gravity center -extent 1400x800 padded.png`), then processed
with `--size 1024`, then padded 42 px on the left (`magick boss.png -background none -gravity east -extent 1066x493 boss.png`) so the
symmetry axis through its sockets and hexagon is the image centre (the horns are uneven, so trimming centred it 21 px off).
The boss's turret and core positions in `game/boss.c` were measured on this image (flood-fill centroids of the socket holes).

**M8 boss roster** (same project, the `boss_e` prompt shape: subject + ", seen from directly above, perfectly
symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the
image, no text", 1280x720; three keys each, picked from the candidates):

| File | Key | Seed | Subject prompt |
|---|---|---|---|
| `boss_hive.png` | `boss_hive_a` | 7178728087216447971 | a huge alien drone carrier mothership hull, a very wide flat hexagonal honeycomb-shaped deck, much wider than tall, rows of small hexagonal hangar cells across its surface, two large empty open hangar bay openings on the lower left and lower right, a hollow empty round opening in the very centre, not an aircraft, no wings, amber orange neon outlines |
| `boss_prism.png` | `boss_prism_a` | 2880183533230531791 | a huge alien crystal warship shaped like a tall faceted prism or a long vertical diamond crystal, taller than wide, sharp angular crystal facets and inner refracting lines, a hollow empty round opening in the very centre, a pointed crystal tip at the bottom, not an aircraft, no wings, icy cyan and white neon outlines |
| `boss_helix.png` | `boss_helix_a` | 6132795621413878300 | a huge round alien dreadnought shaped like a ring or a wheel, a large circular hull with spiral curved blades running around it like a turbine, a hollow empty round opening in the very centre, two empty round pods on the left and right edges, not an aircraft, no wings, toxic green neon outlines |
| `boss_stinger.png` | `boss_stinger_b` | 8678304349311849013 | a huge sleek alien attack frigate hull pointing downwards, an arrowhead or stinger shape, wider than tall, swept back angular armour, two empty round missile pod sockets on the lower left and lower right, a hollow empty round opening in the centre, a sharp stinger point at the bottom centre, hot red and pink neon outlines |
| `boss_bastion.png` | `boss_bastion_b` | 4204206388978647871 | a huge square alien fortress bastion, a blocky heavily armoured citadel with four corner towers and thick walls, wider than tall, a large empty circular opening in the very centre surrounded by an empty circular ring channel, not an aircraft, no wings, golden yellow neon outlines |

Processing for all five: padded to 1400x800 on black, then `tools/process_sprite.py --size 1024` (no re-centring:
the part offsets in the `TYPES` table in `game/boss.c` are measured per part, so they needn't be symmetric).
Core, bay and pod positions were measured as flood-fill centroids of the enclosed holes (alpha < 40) and scaled by
each type's `sprite_width` (Hive 640, Prism 260, Helix 560, Stinger 360, Bastion 520 game units, before the type's `scale`).
Hit silhouettes: `~/ai/ComfyUI/.venv/bin/python -I tools/boss_profiles.py` measures every hull sprite (including `boss.png`) and
writes `src/game/boss_shapes.c`. Rerun it whenever a boss sprite changes.

**Processing:** `~/ai/ComfyUI/.venv/bin/python -I tools/process_sprite.py <generated.png> assets/sprites/<name>.png`
(alpha from brightness with a 0.035 noise floor, trim with a 4 % margin, longest side 256 px).
No BiRefNet needed: neon on black separates by brightness.


**M11 art round** (2026-11-26; same project `neon_invaders`, same style prefix and suffix as the sprites above; three keys
each, `_a/_b/_c`; picked from the candidates):

| File | Key | Seed | Subject prompt |
|---|---|---|---|
| `strider.png` | `ship_strider_a` | 2215447366577796206 | a slim fast interceptor starfighter spaceship pointing straight up, a long thin needle-shaped body with small swept-back fins at the rear, bright lime green neon outlines with small magenta lights on the fin tips, a glowing orange engine at the back |
| `juggernaut.png` | `ship_juggernaut_b` | 3124949098886807671 | a heavy armoured gunship spaceship pointing straight up, a broad blunt wedge-shaped hull much wider than the arrowhead fighters, two twin cannon barrels pointing straight up from the front, thick armour plates, orange amber neon outlines with small magenta lights on the corners, two glowing engines at the back |
| `escort.png` | `escort_c` | 3245165365926646990 | a small alien escort fighter shaped like a swept-back chevron pointing straight down, a small glowing pod on each wing tip, teal turquoise neon outlines |
| `teleporter.png` | `teleporter_a` | 8955185569322802334 | a small alien probe made of three curved arc segments forming a broken ring around a small glowing diamond core, orchid pink neon outlines |
| `kamikaze.png` | `kamikaze_c` | 4257489573812199775 | a small alien suicide missile craft shaped like an arrowhead pointing straight down, two short stubby fins at the back, a glowing hot core, hot orange neon outlines |
| `elite.png` | `elite_c` | 1373887991394295676 | a large alien command ship shaped like a crown with swept wings, wider than tall, layered armour plates, a glowing diamond core in the centre, crimson red neon outlines |
| `drone.png` | `drone_c` | 1898410724872397828 | a tiny alien attack drone shaped like a chevron pointing straight down with a single blinking eye in the middle, pale amber neon outlines |

Processing: `tools/process_sprite.py` as above. `escort.png` and `kamikaze.png` were rotated 180 degrees first
(`magick <generated.png> -rotate 180 <flipped.png>`): all three candidates of each came out pointing up, and enemies
face down (the game turns them by their heading). On-screen widths: Strider 52, Juggernaut 88 (both about the
Vanguard's 82-unit height), Escort 62, Teleporter 58, Kamikaze 34, Elite 100, drone 44 (design units, x WORLD_SCALE).

## Backgrounds (`assets/backgrounds/`)

artkit project `neon_invaders_bg` (Z-Image-Turbo, project seed 81, 1280x720), style prefix
"astrophotography style deep space image, dark, subtle,". A separate project because the
sprite style prefix turned "nebula" into neon arcade cabinets.

| File | Key | Seed | Prompt |
|---|---|---|---|
| `nebula.png` | `nebula_c` | 2921167390873397411 | wide view of deep space, faint wispy nebula clouds in dark violet, deep blue and teal, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |

**Processing:** `magick <generated.png> -depth 8 -resize 1920x1080 assets/backgrounds/nebula.png`
(plain Lanczos upscale; it's soft and dim, so RealESRGAN wasn't needed). Drawn at 0.65 brightness.

## Wave backgrounds (M10 stage 1, `assets/backgrounds/bg_01..bg_10.png`)

One background per wave (`art_background`): wave 1 = `nebula.png` (above), then `bg_01` ... `bg_10`, round and
round. Z-Image-Turbo, artkit project `~/projects/neon_invaders_bg` (style prefix "astrophotography style deep space
image, dark, subtle"), 1280x720, `/usr/bin/python3 ~/ai/artkit.py gen neon_invaders_bg <key> --prompt "<prompt>" --size 1280x720`.
A first round (`<theme>_a/_b`, 22 images) mostly came out as the same diagonal Milky Way band; the second round
(`_s` swirls, `_v` veils, `_r` rings) asked for "no milky way, no galaxy band". Picks step round the colour wheel
(violet -> blue -> teal -> green -> olive -> amber -> ember -> crimson -> plum -> back), so each wave's background is a
neighbour of the last (no dark-to-light jumps). Rings were skipped (a bright galaxy dot behind the invaders).
Candidates were compared in git-ignored `review/m10-bg/`.

**Processing:** `~/ai/ComfyUI/.venv/bin/python -I tools/process_background.py <generated.png> assets/backgrounds/bg_NN.png --ref assets/backgrounds/nebula.png`
(16-bit read via ImageMagick, mean brightness matched to `nebula.png`, highlights soft-kneed at 0.14 towards 0.30,
chroma moved half way to the reference's saturation, float Lanczos resize to 1920x1080, dithered to 8 bits).

| File | Key | Seed | Prompt |
|---|---|---|---|
| `bg_01.png` | `bg_indigo_s` | 2943150730452341779 | wide view of deep space, faint swirling wispy nebula clouds spread across the frame, no milky way, no galaxy band, in deep indigo and dark blue, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_02.png` | `bg_blueteal_v` | 6580314289197002156 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in deep blue and dark teal, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_03.png` | `bg_teal_v` | 6478162877484987764 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in dark teal and muted cyan, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_04.png` | `bg_emerald_v` | 7705628650213931979 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in dark emerald green and teal, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_05.png` | `bg_olive_s` | 199306452116368837 | wide view of deep space, faint swirling wispy nebula clouds spread across the frame, no milky way, no galaxy band, in dark olive green and faint muted gold, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_06.png` | `bg_amber_v` | 8950801083813773308 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in dark amber and dim rust orange, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_07.png` | `bg_ember_v` | 5798739583698611175 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in dark ember red and deep rust, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_08.png` | `bg_crimson_v` | 6584528404886497202 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in dark crimson and deep magenta, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_09.png` | `bg_crimson_s` | 3442936027393412110 | wide view of deep space, faint swirling wispy nebula clouds spread across the frame, no milky way, no galaxy band, in dark crimson and deep magenta, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |
| `bg_10.png` | `bg_plum_v` | 7988909816966141785 | wide view of deep space, faint glowing veils of nebula gas with soft curling filaments, no milky way, no galaxy band, in dark plum purple and deep indigo, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |

**4K versions (M12 stage 1):** each background was rebuilt from its original 1280x720 generation (the keys above;
`nebula.png` from `nebula_c`): `tools/upscale.py <generated.png> <master.png> --model ~/ai/ComfyUI/models/upscale_models/4xNomosWebPhoto_RealPLKSR.pth`
(4x to 5120x2880, 16-bit; RealPLKSR by Philip Hofmann, CC BY 4.0, see THIRD-PARTY-NOTICES.md; Real-ESRGAN x4 was
tried first and left a plastic, painted texture in the dark areas), then `tools/process_background.py <master.png> <out> --ref <the old 1080p nebula.png>`
twice: `--size 3840x2160` -> `assets/backgrounds/4k/<name>.png`, converted to JPEG (`magick <png> -quality 95 -sampling-factor 4:4:4 <name>.jpg`;
~1 MB instead of ~9 MB, no visible difference at game brightness), and `--size 1920x1080` -> `assets/backgrounds/<name>.png`
(the 1080p files were replaced too: from the 4x master they're sharper than the old ones stretched up from 720p;
mean brightness unchanged within 1 %).

## 4K pass (M12 stage 7)

Measured first: at 4K the in-game sprites are drawn at ~120-140 px, smaller than their 256 px files, and a Ray processed
at 512 px looks identical at that size to the 256 px one (shrunk the same way), so the sprites were NOT all redone.
Only sprites drawn bigger than their files were: the three ships (the title preview draws them ~280 px at 4K), now
`tools/process_sprite.py <original> assets/sprites/<ship|strider|juggernaut>.png --size 512` from the same originals
(`ship_c`, `ship_strider_a`, `ship_juggernaut_b`). Bosses (1024 px), planets (1536 px at 4K) and backgrounds (4K) were
already big enough.

## Meteors and achievement icons (M12 stage 5, `assets/sprites/`)

Same project and style prefix as the sprites (`neon_invaders`). Meteors use the sprite suffix (", seen from directly
above, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image,
no text"); icons end with ", a simple bold emblem icon, centred, single object filling the middle of the frame, plain
pure black background, nothing else in the image, no text". Candidates in git-ignored `review/m12-art/`. Processed with `tools/process_sprite.py` as the other sprites.

| File | Key | Seed | Subject |
|---|---|---|---|
| `meteor_big.png` | `meteor_b` | 1597653966515831588 | a jagged lumpy asteroid rock with a glowing molten crack across it, hot orange and amber neon outlines |
| `meteor_small.png` | `meteor_c` | 4391905938099796170 | a jagged lumpy asteroid rock with a glowing molten crack across it, hot orange and amber neon outlines |
| `icon_kill.png` | `icon_kill_b` | 7225678976698763698 | a targeting crosshair reticle with four corner brackets, hot red neon outlines |
| `icon_wave.png` | `icon_wave_a` | 1519457324426129935 | three stacked chevrons pointing upward like rising waves, cyan neon outlines |
| `icon_skill.png` | `icon_skill_a` | 8257954699940868412 | a five pointed star inside a thin circle, bright gold neon outlines |
| `icon_score.png` | `icon_score_a` | 906480491099841318 | a trophy cup with two handles, bright gold and amber neon outlines |
| `icon_hard.png` | `icon_hard_a` | 2357122004176169508 | a lightning bolt inside a heraldic shield, hot orange neon outlines |
| `icon_boss.png` | `icon_boss_a` | 5645682472877659789 | a crowned alien battle fortress seen from above, violet neon outlines |
| `icon_power.png` | `icon_power_a` | 7544574417169656498 | a power capsule pill shape with a lightning bolt on it, lime green neon outlines |
| `icon_bonus.png` | `icon_bonus_a` | 6862559982801465636 | a faceted diamond gem with small sparkles around it, magenta pink neon outlines |
| `icon_cosmos.png` | `icon_cosmos_a` | 7625359667826351822 | a ringed planet with a small comet passing it, sky blue neon outlines |
| `icon_ship.png` | `icon_ship_a` | 6954475700077587238 | a sleek arrowhead starfighter pointing straight up, cyan neon outlines |

## Planets and moons (M12 stage 2, `assets/space/`)

Z-Image-Turbo, artkit project `neon_invaders_bg` (style prefix "astrophotography style deep space image, dark, subtle"),
1024x1024: `/usr/bin/python3 ~/ai/artkit.py gen neon_invaders_bg <key> --prompt "<subject>, a single complete planet fully
visible in the centre of the frame with space around it, lit from the upper left so one side is in shadow, isolated on a
pure black background, no stars, no other objects, nothing else, no text" --size 1024x1024`. Two keys each (`_a/_b`),
compared in git-ignored `review/m12-planets/`.

| File | Key | Subject |
|---|---|---|
| `gas.png` | `planet_gas_b` | a distant banded gas giant planet with soft swirling storm bands in warm amber, cream and rust |
| `ice.png` | `planet_ice_b` | a distant icy moon with a cracked frozen pale blue and white surface |
| `moon.png` | `planet_moon_b` | a small distant grey moon covered in craters |
| `ocean.png` | `planet_ocean_b` | a distant deep blue ocean planet with swirling white cloud bands and a thin blue atmosphere glow |
| `red.png` | `planet_red_a` | a distant rusty red desert planet with faint canyons and a thin glowing atmosphere rim |
| `ringed.png` | `planet_ringed_a` | a distant pale teal ice giant planet with wide thin bright rings, tilted |
| `violet.png` | `planet_violet_b` | a distant exotic violet and magenta storm planet with glowing swirling cloud bands |

(Seeds: `~/projects/neon_invaders_bg/out/<key>_<seed>.png`, derived from the key as always.)
Processing: `tools/upscale.py <gen.png> <x4.png> --model .../4xNomosWebPhoto_RealPLKSR.pth`, then
`tools/cutout.py <gen.png> assets/space/<name>.png assets/space/4k/<name>.png --master <x4.png>` (768 / 1536 px squares).

## Power-up icons and the carrier (M9 stage 5, `assets/sprites/pu_*.png`, `carrier.png`)

Z-Image-Turbo via `/usr/bin/python3 ~/ai/artkit.py gen neon_invaders <key> --prompt "<prompt>"` (artkit project
`~/projects/neon_invaders`, style prefix from its project.json, 16-bit output; the seed comes from the key).
Three candidates per sprite (`_a/_b/_c`) were compared in `review/m9-sprites/`; picks below.
Processed with `~/ai/ComfyUI/.venv/bin/python -I tools/process_sprite.py <out.png> assets/sprites/<name>.png --size N`
(alpha from brightness, trim, resize).

| File | Key | Seed | Size |
|---|---|---|---|
| `pu_rapid.png` | `pu_rapid_c` | 6289779133358058350 | 1024x1024, --size 128 |
| `pu_spread.png` | `pu_spread_b` | 5764552247985072235 | 1024x1024, --size 128 |
| `pu_laser.png` | `pu_laser_b` | 8806085797554377688 | 1024x1024, --size 128 |
| `pu_shield.png` | `pu_shield_b` | 7455241060439938639 | 1024x1024, --size 128 |
| `pu_drones.png` | `pu_drones_c` | 6742128176138335612 | 1024x1024, --size 128 |
| `pu_bomb.png` | `pu_bomb_b` | 5445515905036427474 | 1024x1024, --size 128 |
| `pu_slowmo.png` | `pu_slowmo_c` | 3483091290409388013 | 1024x1024, --size 128 |
| `pu_repair.png` | `pu_repair_b` | 4917013877412871795 | 1024x1024, --size 128 |
| `pu_oneup.png` | `pu_oneup_b` | 1595771742723337505 | 1024x1024, --size 128 |
| `pu_medal.png` | `pu_medal_a` | 7724873001707722091 | 1024x1024, --size 128 |
| `carrier.png` | `carrier_b` | 9119324247512371215 | 1280x720, --size 320 |

Prompts (after the project's style prefix):
- `pu_rapid`: a power-up emblem icon: three stacked upward-pointing chevron arrows like fast bullets, amber yellow neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_spread`: a power-up emblem icon: five thin glowing rays fanning upward from one point at the bottom like an open fan, bright green neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_laser`: a power-up emblem icon: one long straight vertical laser beam with a bright white core and a small diamond flare at its base, magenta pink neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_shield`: a power-up emblem icon: a round energy shield bubble with a faint hexagon pattern inside, royal blue neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_drones`: a power-up emblem icon: two small identical diamond-shaped drone craft side by side, each with a glowing core, sky blue cyan neon outlines, seen from directly above, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_bomb`: a power-up emblem icon: a round bomb with a short fuse and a spiky starburst explosion ring around it, red and orange neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_slowmo`: a power-up emblem icon: an hourglass with glowing sand, violet purple neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_repair`: a power-up emblem icon: a wrench lying diagonally across a small segmented brick wall, white and pale mint neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_oneup`: a power-up emblem icon: a heart shape with a small arrowhead spaceship inside it, hot pink neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `pu_medal`: a faceted diamond gemstone shaped like a tall rhombus with facet lines, gold neon outlines, seen straight on, perfectly symmetrical, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text
- `carrier`: a long flat alien cargo carrier spaceship seen exactly from the side, wide elongated hexagonal hull, a small raised bridge on top, a row of small running lights along the hull, a glowing cargo pod hanging underneath the middle, gold and amber neon outlines, perfectly level, centred, single object filling the middle of the frame, plain pure black background, nothing else in the image, no text

## Music (`assets/music/`)

**ACE-Step 1.5** turbo (`acestep_v1.5_turbo`, text encoders `qwen_0.6b_ace15` + `qwen_4b_ace15`,
VAE `ace_1.5_vae`; 8 steps, euler/simple, cfg 1, LM cfg 2.0, temperature 0.85, top_p 0.9),
via `/usr/bin/python3 tools/gen_music.py NAME --bpm BPM --bars 32 --seed SEED --key KEY --tags TAGS`.
Instrumental (`[Instrumental]` lyrics), 4/4, 32 bars.

The first round (script default tags, 110/128/140 bpm, seeds 11-13, A minor) had the right
style but sounded too happy, so those loops were dropped. Current tags ("dark" round):

> dark and tense retro video game music with a modern twist: chiptune 8-bit square wave lead melody and fast minor-key arpeggios over modern dark synthwave production, ominous and menacing, alien invasion threat, driving punchy electronic drums, deep pulsing sidechained bass, cold eerie analog synth pads, suspenseful, urgent, arcade space shooter soundtrack, instrumental, seamless loop

| File | Name | BPM | Key | Seed | Generated length |
|---|---|---|---|---|---|
| `dark_120.ogg` | d120 | 120 | D minor | 21 | 64.0 s |
| `dark_128.ogg` | d128 | 128 | E minor | 22 | 60.0 s |
| `dark_136.ogg` | d136 | 136 | C minor | 23 | 56.5 s |

**Processing:** `~/ai/ComfyUI/.venv/bin/python -I tools/make_loop.py <flac> assets/music/dark_<bpm>.ogg --bpm <bpm> --start-bar 8 --bars 16`
(bars 8-24, 1-beat equal-power crossfade of the following beat into the loop start,
peak normalised to -3 dBFS, Vorbis q5). Source FLACs: `~/ai/ComfyUI/output/audio/neon_<name>_00001.flac`.

### Bonus-stage music (M12 stage 6): `bonus_144.ogg` (+ `bonus_144_calm.ogg`)

Same model and settings, `tools/gen_music.py bonus144_<seed> --bpm 144 --bars 32 --seed <seed> --key "A minor" --tags "<tags>"`, seeds 31/32/33, tags:

> driving euphoric retro video game music with a modern twist: chiptune 8-bit square wave lead melody and fast minor-key arpeggios over modern dark synthwave production, warp speed bonus round, exhilarating and bright but still mysterious, driving punchy electronic drums, deep pulsing sidechained bass, shimmering analog synth pads, arcade space shooter soundtrack, instrumental, seamless loop

Looped like the others (`make_loop.py ... --bpm 144 --start-bar 8 --bars 16`, 26.7 s); calm layer with
`tools/make_stems.py` (stems within 2.4 % RMS; the vocal stem is at -42.7 dB: instrumental). **Provisional pick: seed 32**
(chosen by measurement, not by ear: the steadiest spectrogram, loudness -13.3 LUFS next to the game
tracks' -13.0/-13.2; seed 31 has a breakdown mid-loop, 33 builds up halfway, which would jar every 27 s). All three loops
are in git-ignored `review/m12-music/` to judge by ear.

### Calm layers (M10 adaptive music): `dark_120_calm.ogg`, `dark_128_calm.ogg`, `dark_136_calm.ogg`

Made from the shipped loops above (not generated: a second ACE-Step run would be a different tune). **Demucs**
`htdemucs` (4 stems: drums / bass / other / vocals), CPU, in its own environment `~/ai/demucs-venv` (torch CPU,
demucs 4.1, soundfile; ComfyUI's environment untouched):
`~/ai/demucs-venv/bin/python -I tools/make_stems.py assets/music/dark_NNN.ogg assets/music/dark_NNN_calm.ogg`.
The loop is tiled 3x, resampled 48 -> 44.1 kHz for the model, separated, resampled back and the middle copy kept
(seamless, exactly the same length). Calm = other + vocals + 0.5 x bass (no drums), peak capped at 0.97, Ogg Vorbis.
Stems add back up to the original within 2.4 % (120), 4.1 % (128), 10.7 % (136) RMS. All three were compared by ear
(calm, and calm fading into full) and approved.

## Sound effects: generated candidates (not shipped)

These were compared with the built-in retro synth in M4 and preferred the synth for every
sound, so no WAVs ship and `assets/sfx/` was removed. Kept here so they can be regenerated.

**Stable Audio Open 1.0** (`stable-audio-open-1.0.safetensors` + `t5_base` text encoder; 100 steps,
cfg 7, dpmpp_3m_sde_gpu / exponential), via `~/ai/ComfyUI/.venv/bin/python -I tools/gen_sfx.py`.
All prompts, lengths and the negative prompt are in the `SOUNDS` table of that script.
Seed = 4000 + sound index x 10 + variant (a = 0, b = 1, c = 2), e.g. `enemy_explode` b = 4021.
Raw output: `~/ai/ComfyUI/output/audio/neon_sfx_<name>_<variant>_00001.flac`.

**Processing (same script):** trim leading silence (-40 dB), cut to the sound's max length, fade the
last quarter out, mono, 44.1 -> 48 kHz, RMS to -18 dBFS with the peak capped at -1 dBFS, 16-bit WAV.
The game multiplies generated samples by 0.5 (`AUDIO_SAMPLE_GAIN`) to sit near the synth sounds.

To try them in game again: run the script (it writes `assets/sfx/<a|b|c>/`), add `sfx` back to
`NEON_ASSET_DIRS` in CMakeLists.txt and call `audio_load_sfx_set` in `app_init` (see the comment there).
