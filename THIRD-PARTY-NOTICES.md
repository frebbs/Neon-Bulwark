# Third-party notices

This game uses the following third-party software and AI models. Their licences are reproduced or
linked below.

## Libraries

### SDL 3 (linked)
Simple DirectMedia Layer, https://libsdl.org

```
Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>
  
This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:
  
1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required. 
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

### stb_image and stb_vorbis (included in `src/third_party/`)
By Sean Barrett and contributors, https://github.com/nothings/stb. Available under the public domain
(Unlicense) or the MIT licence, at your choice; the full text is at the end of each source file.

## Tools used to make the assets (not distributed)

| Assets | Model | Licence |
|---|---|---|
| Sprites and backgrounds | Z-Image-Turbo (Tongyi-MAI) | Apache 2.0 |
| Music | ACE-Step 1.5 | MIT |
| Calm music layers | Demucs (`htdemucs`), Meta AI Research | Code MIT; pretrained weights provided for research purposes |
| 4K upscaling of the art (M12) | 4xNomosWebPhoto_RealPLKSR by Philip Hofmann (github.com/Phhofm/models), RealPLKSR architecture | CC BY 4.0 (attribution: this line) |

Pinned licence texts and provenance: [assets/licenses/](assets/licenses/) and [assets/SOURCES.md](assets/SOURCES.md).

## Build tools (not distributed)
glslc (shaderc, Apache 2.0), CMake, Ninja.
