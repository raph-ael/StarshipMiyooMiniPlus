# Third-party software

The licence texts are part of every release (folder `licenses`).

## Contained in this repository

| Part | Origin | Licence |
|---|---|---|
| Starship (everything not listed below) | [HarbourMasters/Starship](https://github.com/HarbourMasters/Starship) `cb19785b` | CC0 1.0, see `LICENSE.md` |
| `libultraship/` (changed) | [Kenix3/libultraship](https://github.com/Kenix3/libultraship) `45c4f8d6` | MIT, `libultraship/LICENSE` |
| `libultraship/src/graphic/Fast3D/` (changed) | Emill, MaikelChan | MIT, `LICENSE.txt` in that folder |
| `tools/Torch/` (changed) | [HarbourMasters/Torch](https://github.com/HarbourMasters/Torch) `f75facb` | MIT, `tools/Torch/LICENSE` |
| `tools/Torch/lib/hj/sha1.h` | Mike Tzou (Chocobo1) | **GPL-3.0-or-later** |
| `tools/Torch/lib/CLI11.hpp` | University of Cincinnati, Henry Schreiner | BSD-3-Clause |
| other files in `tools/Torch/lib/` | see the head of each file | MIT, zlib, public domain |

The work done for this port (software renderer, language support, `miyoo/`) is released like the part it changes; the files in `miyoo/` under CC0 1.0.

Because of `sha1.h`, the finished program `mkassets` is distributed under the GPL, version 3 or later. Its complete source is `tools/Torch/` in this repository, built with `miyoo/setup.sh` and `miyoo/build.sh`. The game itself (`Starship`) does not contain that file.

## Downloaded while building and linked into the programs

| Library | Licence | Used by |
|---|---|---|
| SDL 2.32.10 | zlib | game |
| Dear ImGui | MIT | game |
| libzip | BSD-3-Clause | game |
| zlib | zlib | both |
| libogg, libvorbis | BSD-3-Clause | game |
| nlohmann/json | MIT | game |
| spdlog with fmt | MIT | both |
| tinyxml2 | zlib | both |
| thread-pool | MIT | game |
| prism-processor | MIT | game |
| dr_libs, stb_image | public domain / MIT-0 | game |
| sse2neon | MIT | game |
| yaml-cpp | MIT | mkassets |
| libgfxd | MIT | mkassets |
| libc++, libc++abi, libunwind, compiler-rt (from Zig) | Apache-2.0 with LLVM exceptions | both |
