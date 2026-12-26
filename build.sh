#!/usr/bin/env bash
# Builds the Windows release from your own ROM. Run on Linux (or WSL).
#   ./build.sh /path/to/your-rom.gba
set -euo pipefail

GBARECOMP_COMMIT=378a1d2c067f93a62671a1d46986b8bf6b6b80bb
SDL_VERSION=2.30.9
ROM_SHA1=a2f940ae658d2527f78a901a2ef5a66929397579
BIOS_SHA1=756f7e25a6204d224b3cd5212f4db60c85d05889

[ $# -eq 1 ] || { echo "usage: $0 <rom.gba>" >&2; exit 1; }
ROM=$(realpath "$1")
ROOT=$(cd "$(dirname "$0")" && pwd)
WORK="$ROOT/work"
JOBS=${JOBS:-2}

echo "$ROM_SHA1  $ROM" | sha1sum -c --quiet - || { echo "That is not the supported ROM (USA/Europe)." >&2; exit 1; }
for tool in git cmake ninja g++ python3 curl zip x86_64-w64-mingw32-g++-posix; do
    command -v "$tool" >/dev/null || { echo "Missing tool: $tool" >&2; exit 1; }
done
[ -f /usr/x86_64-w64-mingw32/lib/libz.a ] || { echo "Missing package: libz-mingw-w64-dev" >&2; exit 1; }
mkdir -p "$WORK"

# Recompiler and runtime, pinned and patched.
if [ ! -d "$WORK/gbarecomp" ]; then
    git clone --recurse-submodules https://github.com/mstan/gbarecomp "$WORK/gbarecomp"
    git -C "$WORK/gbarecomp" checkout --recurse-submodules "$GBARECOMP_COMMIT"
    git -C "$WORK/gbarecomp" apply "$ROOT/patches/gbarecomp.patch"
fi
cmake -S "$WORK/gbarecomp" -B "$WORK/host" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$WORK/host" --target gba_recompile --parallel "$JOBS"

# Free replacement BIOS (MIT).
[ -d "$WORK/bios-src" ] || git clone --depth 1 https://github.com/Cult-of-GBA/BIOS "$WORK/bios-src"
echo "$BIOS_SHA1  $WORK/bios-src/bios.bin" | sha1sum -c --quiet -

# Translate the BIOS and your ROM to C++.
rm -rf "$WORK/generated"
"$WORK/host/gba_recompile" --bios "$WORK/bios-src/bios.bin" --config "$ROOT/config/bios.toml" --out "$WORK/generated/bios"
GBARECOMP_CORE="$WORK/host/gba_recompile" python3 "$WORK/gbarecomp/tools/cli.py" build \
    --rom "$ROM" --output "$WORK/generated/cart" --config "$ROOT/config/game.toml"

# SDL2 for Windows.
export SDL2_PREFIX="$WORK/SDL2-$SDL_VERSION/x86_64-w64-mingw32"
if [ ! -d "$SDL2_PREFIX" ]; then
    curl -fL "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL2-devel-$SDL_VERSION-mingw.tar.gz" | tar xz -C "$WORK"
fi

cmake -S "$ROOT" -B "$WORK/win" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DGBARECOMP_ROOT="$WORK/gbarecomp" -DPE_GENERATED="$WORK/generated" \
    -DGBARECOMP_BUILD_PROFILE=release -DGBARECOMP_PICTURE_BACKEND=software \
    -DGBARECOMP_SELFHEAL_RECOMPILE_DEFAULT=OFF \
    -DSDL2_INCLUDE_DIR="$SDL2_PREFIX/include/SDL2" \
    -DSDL2_LIBRARY="$SDL2_PREFIX/lib/libSDL2.dll.a" \
    -DSDL2_MAIN_LIBRARY="$SDL2_PREFIX/lib/libSDL2main.a" \
    -DZLIB_LIBRARY=/usr/x86_64-w64-mingw32/lib/libz.a \
    -DZLIB_INCLUDE_DIR=/usr/x86_64-w64-mingw32/include
cmake --build "$WORK/win" --target PolarExpress --parallel "$JOBS"

# Assemble a playable folder for your own use. Do not share it.
OUT="$ROOT/dist/PolarExpressWide"
mkdir -p "$OUT"
cp "$WORK/win/PolarExpress.exe" "$SDL2_PREFIX/bin/SDL2.dll" "$WORK/bios-src/bios.bin" "$ROOT/joystick.ini" "$OUT/"
x86_64-w64-mingw32-strip "$OUT/PolarExpress.exe"
cp "$ROM" "$OUT/PolarExpress.gba"
printf '@echo off\r\ncd /d "%%~dp0"\r\nPolarExpress.exe --fullscreen\r\n' > "$OUT/Play fullscreen.bat"
echo "Done: $OUT"
