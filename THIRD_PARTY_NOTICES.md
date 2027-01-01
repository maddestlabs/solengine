# Third-Party Notices & Attributions

SolEngine incorporates or builds upon the following open-source libraries, toolchains, and fonts. We are deeply grateful to their authors and maintainers.

---

## Summary

| Component | Purpose in SolEngine | License | Link |
| :--- | :--- | :--- | :--- |
| **GLFW 3.4** | Desktop windowing, input, and surface creation | zlib/libpng | https://www.glfw.org/ |
| **wgpu-native** | Native desktop WebGPU graphics backend | MIT / Apache-2.0 | https://github.com/gfx-rs/wgpu-native |
| **Emscripten / emdawnwebgpu** | WebAssembly toolchain & Dawn WebGPU port for Web builds | MIT / NCSA & BSD-3-Clause | https://emscripten.org/ |
| **miniaudio (v0.11.25)** | Cross-platform audio playback & device I/O | Public Domain / MIT-0 | https://miniaud.io/ |
| **libxmp-lite (4.7.4)** | Tracker music playback (`.mod`, `.xm`, `.it`, `.s3m`) | MIT | https://github.com/libxmp/libxmp |
| **Kanti TTS (Kanti Tiny 1.0.4)** | Offline C99 text-to-speech (~254 KB) for opt-in Show Me & Help narration | Apache-2.0 (+ CMUdict BSD-2-Clause) | https://github.com/kantiai/kanti-tts |
| **stb_image (v2.10)** | Image decoding (PNG/JPG/BMP/TGA) & zlib/deflate inflate | Public Domain / MIT | https://github.com/nothings/stb |
| **Terminus Font (4.49.3)** | Pre-baked 4-bit AA monospace UI font atlases (8×18 & 6×12) | SIL OFL 1.1 | https://terminus-font.sourceforge.net/ |
| **Public Domain Complete Playing Card Deck (SVG)** | Revamped baseline vector playing card deck powering core card art & Gemini deck generation | Public Domain | https://commons.wikimedia.org/wiki/File:Public_domain_complete_playing_card_deck.svg |
| **PySol / PySolFC Classic Tracker Soundtrack** | Bundled classic tracker background music (5 tracks by Carl Larsson / Nightbeat) | GNU GPL | https://pysolfc.sourceforge.io/ |

---

## 1. GLFW (v3.4)

- **Website:** https://www.glfw.org/
- **Repository:** https://github.com/glfw/glfw
- **Bundled at:** `third_party/glfw/`
- **License:** zlib/libpng License

```text
Copyright (c) 2002-2006 Marcus Geelnard
Copyright (c) 2006-2019 Camilla Löwy

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would
   be appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not
   be misrepresented as being the original software.

3. This notice may not be removed or altered from any source
   distribution.
```

---

## 2. wgpu-native

- **Repository:** https://github.com/gfx-rs/wgpu-native
- **Upstream WebGPU implementation:** https://wgpu.rs/
- **Bundled at:** `third_party/wgpu/`
- **License:** Dual-licensed under MIT License or Apache License, Version 2.0

```text
Copyright (c) The wgpu-rs & wgpu-native Developers

Licensed under either of:
  * Apache License, Version 2.0 (https://www.apache.org/licenses/LICENSE-2.0)
  * MIT License (https://opensource.org/licenses/MIT)
at your option.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

---

## 3. Emscripten & emdawnwebgpu (Dawn)

- **Emscripten:** https://emscripten.org/ (https://github.com/emscripten-core/emscripten) — Dual-licensed under the MIT License and the University of Illinois/NCSA Open Source License.
- **Dawn / emdawnwebgpu:** https://dawn.googlesource.com/dawn — BSD 3-Clause License (used as the WebGPU C/C++ port in WebAssembly builds).

---

## 4. miniaudio (v0.11.25)

- **Author:** David Reid (`mackron@gmail.com`)
- **Website:** https://miniaud.io/
- **Repository:** https://github.com/mackron/miniaudio
- **Bundled at:** `third_party/miniaudio/miniaudio.h`
- **License:** Dual-licensed under Public Domain (Unlicense) or MIT-0 (MIT No Attribution)

```text
MIT No Attribution

Copyright 2026 David Reid

Permission is hereby granted, free of charge, to any person obtaining a copy of this
software and associated documentation files (the "Software"), to deal in the Software
without restriction, including without limitation the rights to use, copy, modify,
merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

---

## 5. libxmp-lite (v4.7.4)

- **Website:** https://xmp.sourceforge.net/
- **Repository:** https://github.com/libxmp/libxmp
- **Bundled at:** `third_party/libxmp-lite/`
- **License:** MIT License

```text
Extended Module Player Lite
Copyright (C) 1996-2026 Claudio Matsuoka and Hipolito Carraro Jr

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

---

## 6. stb_image (v2.10)

- **Author:** Sean Barrett and contributors
- **Repository:** https://github.com/nothings/stb
- **Bundled at:** `third_party/stb/stb_image.h`
- **License:** Dual-licensed under Public Domain (Unlicense) or MIT License

```text
Copyright (c) 2017 Sean Barrett

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## 7. Terminus Font (v4.49.3)

- **Original Bitmap Font:** Dimitar Toshkov Zhekov — https://terminus-font.sourceforge.net/
- **Terminus TTF Distribution:** Tilman Blumenbach — https://files.ax86.net/terminus-ttf/
- **Embedded at:** `include/eatsbits/ui/glyph/terminus_aa_font.hpp` (pre-baked 4-bit anti-aliased 8×18 and 6×12 bitmap atlases derived from `TerminusTTFWindows-4.49.3.ttf`)
- **License:** SIL Open Font License, Version 1.1

```text
Copyright (C) 2020 Dimitar Toshkov Zhekov <dimitar.zhekov@gmail.com>
Terminus TTF conversion Copyright (C) Tilman Blumenbach

This Font Software is licensed under the SIL Open Font License, Version 1.1.
This license is copied below, and is also available with a FAQ at:
https://openfontlicense.org

-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded,
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the Copyright
Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to endorse or promote products derived from
the Font Software without specific prior written permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, SPECIAL, OR
CONSEQUENTIAL DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE USE OR
INABILITY TO USE THE FONT SOFTWARE OR FROM OTHER DEALINGS IN THE FONT
SOFTWARE.
```

---

## 8. Public Domain Complete Playing Card Deck (SVG)

- **Source:** https://commons.wikimedia.org/wiki/File:Public_domain_complete_playing_card_deck.svg
- **License:** Public Domain
- **Usage:** Revamped and adapted as the baseline vector playing card deck powering SolEngine's initial card artwork and used as the reference foundation when generating additional decks with Google Gemini.

---

## 9. PySol / PySolFC Classic Tracker Soundtrack

- **Composer:** Carl Larsson (aka **Nightbeat**)
- **Origin:** Distributed via [PySolFC](https://pysolfc.sourceforge.io/) (`PySol-Music`) — see also [Nightbeat on The Mod Archive](https://modarchive.org/index.php?request=search&query=Nightbeat&submit=Find&search_type=artist)
- **Bundled at:** `music/pysol/` (`Astral_Dreams.it`, `Bye_For_Now.s3m`, `Past_and_Future.it`, `Ranger_Song.s3m`, `Subsequential.mod`, alongside their `.COPYRIGHT` notices and `COPYING`)
- **License:** GNU General Public License (GPL) — distributed under the GNU GPL by permission of the author

```text
Astral_Dreams.it   — Copyright (C) 1998 Carl Larsson (aka Nightbeat)
Bye_For_Now.s3m    — Copyright (C) 1996 Carl Larsson (aka Nightbeat)
Past_and_Future.it — Copyright (C) 2000 Carl Larsson (aka Nightbeat)
Ranger_Song.s3m    — Copyright (C) 1996 Carl Larsson (aka Nightbeat)
Subsequential.mod  — Copyright (C) 1997 Carl Larsson (aka Nightbeat)

Distributed under the GNU GPL by permission of the author.
```

---

## 10. Kanti TTS (Kanti Tiny 1.0.4)

- **Website:** https://kantiai.com
- **Repository:** https://github.com/kantiai/kanti-tts
- **Bundled at:** `third_party/kanti-tts/` (with `LICENSE`, `NOTICE`, and `CMUDICT-LICENSE`)
- **License:** Apache License, Version 2.0 (with CMU Pronouncing Dictionary lexicon under BSD-2-Clause)

```text
Kanti Tiny
Copyright 2026 Kanti AI (https://kantiai.com)

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at http://www.apache.org/licenses/LICENSE-2.0

The pronunciation dictionary in engine/g2p_words_data.h is derived from the
CMU Pronouncing Dictionary, Copyright (C) 1993-2015 Carnegie Mellon University
(see third_party/kanti-tts/CMUDICT-LICENSE).
```
