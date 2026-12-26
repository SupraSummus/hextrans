#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

old_sha=""
if [ -f simupak128-nightly.zip ]; then
	old_sha="$(sha256sum simupak128-nightly.zip)"
fi

curl -L --fail -z simupak128-nightly.zip -o simupak128-nightly.zip \
	https://github.com/SupraSummus/hextrans-pak128/releases/download/Nightly/simupak128-nightly.zip

new_sha="$(sha256sum simupak128-nightly.zip)"
if [ "$old_sha" != "$new_sha" ] || [ ! -d simutrans/pak128 ]; then
	bsdtar -xf simupak128-nightly.zip
fi

# build/ may be headless, and build-sdl/ is a11y.py's.
cmake -S . -B build-sdl3 -DSIMUTRANS_BACKEND=sdl3
cmake --build build-sdl3 -j "$(nproc)"

# Without fifo-v1 in the compositor SDL3 takes XWayland, to spare GPU-bound games.
# This one draws on the CPU.
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-wayland,x11}"

exec build-sdl3/simutrans/simutrans \
	-set_basedir simutrans \
	-set_pakdir pak128 \
	"$@"
