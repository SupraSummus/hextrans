#!/bin/bash
# Session-start hook for Claude Code on the web.
# Installs what building and testing need:
# the libraries the CMake options look for, clang and compiler-rt for the
# sanitizer builds, AFL++ for the fuzz harnesses (tools/fuzz.sh), ccache,
# and moreutils for the `ts` that tools/run-automated-tests.sh pipes
# through. Then configures build/.
#
# Run only inside the Claude Code remote container. On a developer's local
# machine this is a no-op so we don't surprise anyone with apt installs.

set -euo pipefail

if [ "${CLAUDE_CODE_REMOTE:-}" != "true" ]; then
    echo "session-start.sh: not running in Claude Code remote env, skipping."
    exit 0
fi

echo "session-start.sh: installing Simutrans build dependencies..."

# apt: idempotent install. -y for non-interactive, -qq to keep logs short.
# Some prebaked PPAs (deadsnakes, ondrej) may be unsigned in the remote
# image and make `apt-get update` non-zero; that's fine, the main archive
# we need is still refreshed, so don't let a third-party PPA fail the hook.
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq || true
apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ccache \
    pkg-config \
    autoconf \
    zlib1g-dev \
    libbz2-dev \
    libpng-dev \
    libfreetype-dev \
    libfontconfig-dev \
    libsdl2-dev \
    libzstd-dev \
    libminiupnpc-dev \
    libfluidsynth-dev \
    libcurl4-openssl-dev \
    moreutils \
    clang-18 \
    libclang-rt-18-dev \
    afl++ \
    libclang-rt-17-dev

echo "session-start.sh: configuring CMake build dir (build/)..."
# Headless and with clang, as CI builds the engine,
# so builds and tests see what CI sees:
# clang refuses code gcc only warns about,
# and every image has id 1 (simgraph0_register_image).
# tools/a11y.py runs an SDL engine from build-sdl/.
CC=clang-18 CXX=clang++-18 cmake -S "$CLAUDE_PROJECT_DIR" -B "$CLAUDE_PROJECT_DIR/build" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DSIMUTRANS_BACKEND=none \
    >/dev/null

echo "session-start.sh: done."
