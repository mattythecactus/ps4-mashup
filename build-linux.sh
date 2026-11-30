#!/usr/bin/env bash
# Host build: run from repo root so assets/ and local_data/ resolve.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"
mkdir -p build-linux
mkdir -p local_data/BANGERSnMASHED/{Instrumentals,Acapellas,Drums,BangersMashedUp}

VEND_SDL="$ROOT/deps/sdl2-install"
if pkg-config --exists sdl2 2>/dev/null; then
  SDL_CFLAGS=($(pkg-config --cflags sdl2))
  SDL_LIBS=($(pkg-config --libs sdl2))
elif [ -x "$VEND_SDL/bin/sdl2-config" ]; then
  SDL_CFLAGS=(-I"$VEND_SDL/include/SDL2" -I"$VEND_SDL/include" $($VEND_SDL/bin/sdl2-config --cflags))
  SDL_LIBS=($("$VEND_SDL/bin/sdl2-config" --libs) -lSDL2 -lm -ldl -lpthread -lasound)
  export LD_LIBRARY_PATH="$VEND_SDL/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
else
  echo "Need SDL2: install libsdl2-dev or run deps/SDL2 build (see deps/SDL2-2.30.10)." >&2
  exit 1
fi

CFLAGS=(-O2 -g -DBNM_LINUX -DM_PI=3.14159265358979323846 -I"$ROOT/Mashup" -Wall "${SDL_CFLAGS[@]}")
LIBS=("${SDL_LIBS[@]}" -lm -pthread -Wl,-rpath,'$ORIGIN/lib')

CC=${CC:-gcc}
"$CC" "${CFLAGS[@]}" -o build-linux/bangersnmashed \
  "$ROOT/Mashup/main.c" "$ROOT/Mashup/linux_stubs.c" \
  "${LIBS[@]}"

echo "OK: $ROOT/build-linux/bangersnmashed"
echo "Drop tracks in local_data/BANGERSnMASHED/{Instrumentals,Acapellas,Drums}/"