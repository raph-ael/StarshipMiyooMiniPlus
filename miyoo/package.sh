#!/bin/bash
# package.sh <version>   Packs miyoo/out/StarFox64-MiyooMiniPlus-<version>.zip, laid out like the SD card
set -e
M=$(cd "$(dirname "$0")" && pwd); W=$M/work; V=${1:?version missing, for example 1.0}
P=$W/package; G=$P/Roms/PORTS/Games/StarFox64; Z=$M/out/StarFox64-MiyooMiniPlus-$V.zip
rm -rf "$P"; mkdir -p "$G/licenses" "$G/assets" "$P/Roms/PORTS/Shortcuts/Platform" "$P/Roms/PORTS/Imgs" "$M/out"
python3 "$M/tools/strip.py" "$W/build-arm/Starship" "$G/Starship"
python3 "$M/tools/strip.py" "$W/build-mkassets-arm/torch" "$G/mkassets"
cp "$W/build-arm/starship.o2r" "$M/onion/start.sh" "$M/onion/settings.txt" "$M/../config.yml" "$G/"
cp -r "$M/../assets/yaml" "$G/assets/"
cp "$M/onion/StarFox64.port" "$P/Roms/PORTS/Shortcuts/Platform/"
cp "$M/onion/StarFox64.png" "$P/Roms/PORTS/Imgs/"
chmod +x "$G/Starship" "$G/mkassets" "$G/start.sh"

L=$G/licenses; D=$W/build-arm/_deps; S=$W/src
cp "$M/../THIRD_PARTY.md" "$L/"; cp "$M/../LICENSE.md" "$L/Starship.txt"
cp "$M/../libultraship/LICENSE" "$L/libultraship.txt"; cp "$M/../libultraship/src/graphic/Fast3D/LICENSE.txt" "$L/Fast3D.txt"
cp "$M/../tools/Torch/LICENSE" "$L/Torch.txt"; sed -n '1,/^#pragma once/p' "$M/../tools/Torch/lib/CLI11.hpp" > "$L/CLI11.txt"
cp "$D/imgui-src/LICENSE.txt" "$L/imgui.txt"; cp "$D/prism-src/LICENSE" "$L/prism.txt"
sed -n "1,/\*\/$/p" "$D/sse2neon/sse2neon.h" > "$L/sse2neon.txt"
cp "$D/dr_libs-src/LICENSE" "$L/dr_libs.txt"; cp "$D/threadpool-src/LICENSE.txt" "$L/thread-pool.txt"
for n in SDL2/LICENSE.txt libzip/LICENSE ogg/COPYING vorbis/COPYING tinyxml2/LICENSE.txt spdlog/LICENSE zlib/LICENSE \
         libgfxd/LICENSE json/LICENSE.MIT yaml-cpp/LICENSE; do cp "$S/$n" "$L/${n%%/*}.txt"; done
cp "$W/ziglang/ziglang/lib/libcxx/LICENSE.TXT" "$L/libcxx.txt"; cp "$M/onion/GPL-3.0.txt" "$L/mkassets-GPL-3.0.txt"

python3 "$M/tools/pack.py" "$P" "$Z"
python3 "$M/check-no-gamedata.py" --zip "$Z" || { rm -f "$Z"; exit 1; }
! grep -aq "$HOME" "$G/Starship" "$G/mkassets" || { echo "the programs contain the path of your home folder"; rm -f "$Z"; exit 1; }
ls -l "$Z"; sha256sum "$Z"
