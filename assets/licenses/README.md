# Licences of the tools that made the assets

The licence texts below were retrieved on **2026-11-26** from the sources named at the top of each file,
and pinned here so the assets' provenance doesn't depend on pages that can change. What each model made,
with prompts and seeds, is in [../SOURCES.md](../SOURCES.md).

| Assets | Model / tool | Licence | File |
|---|---|---|---|
| Sprites, backgrounds (`sprites/`, `backgrounds/`) | Z-Image-Turbo (Tongyi-MAI), weights from the ComfyUI repackage `Comfy-Org/Z-Image-Turbo` (tagged apache-2.0), downloaded 2026-11-17 | Apache 2.0 | [z-image-turbo_LICENSE.txt](z-image-turbo_LICENSE.txt) |
| Music loops (`music/dark_*.ogg`) | ACE-Step 1.5 turbo, weights from `Comfy-Org/ACE-Step-1.5` (tagged apache-2.0), downloaded 2026-11-22 | MIT (upstream `ace-step/ACE-Step-1.5`, since 2026-01-16) | [ace-step-1.5_LICENSE.txt](ace-step-1.5_LICENSE.txt) |
| Calm music layers (`music/dark_*_calm.ogg`) | Demucs 4.1, model `htdemucs` | Code: MIT. The pretrained weights are described by the author as provided for research purposes (facebookresearch/demucs issues #267, #327, #508) | [demucs_code_LICENSE.txt](demucs_code_LICENSE.txt) |

Sound effects are synthesised in code (`src/audio/sfx.c`); no third-party audio ships.
