# Asset sources

Every generated asset, with what's needed to regenerate it. Images are made with
`artkit` (`~/ai/artkit.py`) on the local ComfyUI. The seed is derived from
`<project seed>:<key>`, so re-running the same `artkit gen <project> <key> --prompt ...`
reproduces the image. Full prompt + ComfyUI graph: `~/projects/<project>/out/<key>_<seed>.json`.

## Sprites (`assets/sprites/`)

artkit project `neon_invaders` (model **Z-Image-Turbo** `z_image_turbo_bf16`, 8 steps, cfg 1,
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

**Processing:** `~/ai/ComfyUI/.venv/bin/python -I tools/process_sprite.py <generated.png> assets/sprites/<name>.png`
(alpha from brightness with a 0.035 noise floor, trim with a 4 % margin, longest side 256 px).
No BiRefNet needed: neon on black separates by brightness.

## Backgrounds (`assets/backgrounds/`)

artkit project `neon_invaders_bg` (Z-Image-Turbo, project seed 81, 1280x720), style prefix
"astrophotography style deep space image, dark, subtle,". A separate project because the
sprite style prefix turned "nebula" into neon arcade cabinets.

| File | Key | Seed | Prompt |
|---|---|---|---|
| `nebula.png` | `nebula_c` | 2921167390873397411 | wide view of deep space, faint wispy nebula clouds in dark violet, deep blue and teal, scattered tiny dim stars, mostly black, very dark, low contrast, nothing else, no planets, no objects, no text |

**Processing:** `magick <generated.png> -depth 8 -resize 1920x1080 assets/backgrounds/nebula.png`
(plain Lanczos upscale; it's soft and dim, so RealESRGAN wasn't needed). Drawn at 0.65 brightness.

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
