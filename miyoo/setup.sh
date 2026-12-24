#!/bin/bash
# setup.sh arm|host   Downloads compiler, build tools and libraries into miyoo/work (no root needed)
set -e
M=$(cd "$(dirname "$0")" && pwd); W=$M/work; T=${1:-arm}; J=${J:-4}
mkdir -p "$W/bin" "$W/src" "$W/log"
[ -x "$W/venv/bin/python" ] || python3 -m venv --without-pip "$W/venv"

wheel() { # name version: PyPI has ready-made binaries of all three tools
    [ -d "$W/$1" ] && return
    python3 -I - "$1" "$2" "$W/$1" <<'PY'
import hashlib, io, json, os, platform, stat, sys, urllib.request, zipfile
name, version, dest = sys.argv[1:]
info = json.load(urllib.request.urlopen(f'https://pypi.org/pypi/{name}/{version}/json'))
m = platform.machine()
f = next(u for u in info['urls'] if u['filename'].endswith('.whl') and 'linux' in u['filename'] and m in u['filename'] and 'musllinux_1_1' not in u['filename'].split('-')[-1].split('.')[0])
data = urllib.request.urlopen(f['url']).read()
assert hashlib.sha256(data).hexdigest() == f['digests']['sha256'], 'checksum mismatch'
with zipfile.ZipFile(io.BytesIO(data)) as z:
    for i in z.infolist():
        p = z.extract(i, dest + '.tmp')
        if i.external_attr >> 16 & stat.S_IXUSR:
            os.chmod(p, 0o755)
os.rename(dest + '.tmp', dest)
PY
    echo "ok $1 $2"
}
wheel ziglang 0.17.1; wheel cmake 4.5.1; wheel ninja 1.13.2
for t in cmake ninja; do ln -sf "$(find "$W/$t" -type f -name $t -perm -u+x | head -1)" "$W/bin/$t"; done
ZIG="$W/ziglang/ziglang/zig"; F="-target arm-linux-gnueabihf.2.28 -mcpu=cortex_a7+neon+vfp4"
# Do not put the paths of the build machine into the programs
F="$F -ffile-prefix-map=$(dirname "$M")/="
printf '#!/bin/sh\nexec "%s" cc %s "$@"\n' "$ZIG" "$F" > "$W/bin/zcc"
printf '#!/bin/sh\nexec "%s" c++ %s "$@"\n' "$ZIG" "$F" > "$W/bin/zcxx"
printf '#!/bin/sh\nexec "%s" ar "$@"\n' "$ZIG" > "$W/bin/zar"
printf '#!/bin/sh\nexec "%s" ranlib "$@"\n' "$ZIG" > "$W/bin/zranlib"
chmod +x "$W"/bin/z*; export PATH=$W/bin:$PATH

src() { [ -d "$W/src/$1" ] || git clone -q --depth 1 -b "$3" "https://github.com/$2.git" "$W/src/$1" 2> "$W/log/clone-$1.log" || { cat "$W/log/clone-$1.log"; exit 1; }; }
pin() { [ -d "$W/src/$1" ] || { git init -q "$W/src/$1.tmp" && git -C "$W/src/$1.tmp" fetch -q --depth 1 "https://github.com/$2.git" "$3" && git -C "$W/src/$1.tmp" checkout -q FETCH_HEAD && mv "$W/src/$1.tmp" "$W/src/$1"; } || exit 1; }
src zlib madler/zlib v1.3.1 & src libzip nih-at/libzip v1.11.4 & src ogg xiph/ogg v1.3.5 & src vorbis xiph/vorbis v1.3.7 &
src tinyxml2 leethomason/tinyxml2 10.0.0 & src json nlohmann/json v3.11.3 & src spdlog gabime/spdlog v1.15.0 & src SDL2 libsdl-org/SDL release-2.32.10 &
pin yaml-cpp jbeder/yaml-cpp 28f93bdec6387d42332220afa9558060c8016795 & pin libgfxd glankk/libgfxd 96fd3b849f38b3a7c7b7f3ff03c5921d328e6cdf &
wait
# The bundled fmt is too strict for the logging calls of libultraship and Torch when built with Zig's libc++
sed -i 's/^#if !defined(__cpp_lib_is_constant_evaluated)$/#if 1/' "$W/src/spdlog/include/spdlog/fmt/bundled/base.h"

P=$W/deps-$T; X=; [ "$T" = arm ] && X="-DCMAKE_TOOLCHAIN_FILE=$M/miyoo.toolchain.cmake"
b() {
    n=$1; shift; L=$W/log/$T-$n.log
    { cmake -S "$W/src/$n" -B "$W/build-deps-$T/$n" -G Ninja $X -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_PREFIX_PATH="$P" \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON "$@" &&
      cmake --build "$W/build-deps-$T/$n" -j"$J" --target install; } > "$L" 2>&1 && echo "ok $T $n" || { tail -20 "$L"; echo "FAILED: $n, see $L"; exit 1; }
}
OFF=; for o in SHARED TEST X11 WAYLAND KMSDRM OPENGL OPENGLES VULKAN PULSEAUDIO ALSA PIPEWIRE SNDIO JACK ESD LIBUDEV DBUS IBUS HIDAPI; do OFF="$OFF -DSDL_$o=OFF"; done
b zlib -DZLIB_BUILD_EXAMPLES=OFF; rm -f "$P"/lib/libz.so*
b libzip -DENABLE_COMMONCRYPTO=OFF -DENABLE_GNUTLS=OFF -DENABLE_MBEDTLS=OFF -DENABLE_OPENSSL=OFF -DENABLE_BZIP2=OFF -DENABLE_LZMA=OFF -DENABLE_ZSTD=OFF \
  -DBUILD_TOOLS=OFF -DBUILD_REGRESS=OFF -DBUILD_OSSFUZZ=OFF -DBUILD_EXAMPLES=OFF -DBUILD_DOC=OFF -DZLIB_ROOT="$P" -DZLIB_LIBRARY="$P/lib/libz.a" -DZLIB_INCLUDE_DIR="$P/include"
b ogg; b vorbis
b tinyxml2 -Dtinyxml2_BUILD_TESTING=OFF; b json -DJSON_BuildTests=OFF; b spdlog -DSPDLOG_BUILD_EXAMPLE=OFF
b SDL2 -DSDL_STATIC=ON $OFF -DSDL_UNIX_CONSOLE_BUILD=ON
echo "ready: $T"
