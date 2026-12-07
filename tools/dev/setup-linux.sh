#!/usr/bin/env bash
# ReImagined: one-step setup for a fresh Linux (Debian/Ubuntu) container or CI runner.
#
#   tools/dev/setup-linux.sh [--build] [--no-sudo]
#
# Installs everything needed to build the game and run every smoke-test mode
# under Xvfb (compiler, CMake, Ninja, ccache, SDL2, SDL2_mixer, FreeType, FTGL,
# libtiff, libmikmod, GL/GLU headers, Mesa software rendering, xvfb, ImageMagick).
# Safe to re-run. With --build it also configures and builds the "linux" preset.
# Then run the smoke tests with:  tools/ci/smoke-linux.sh build/linux/bin build/smoke menu
set -euo pipefail
cd "$(dirname "$0")/../.."

BUILD=0; SUDO=sudo
for a in "$@"; do
    case "$a" in
        --build) BUILD=1 ;;
        --no-sudo) SUDO= ;;
        *) echo "unknown option: $a" >&2; exit 2 ;;
    esac
done
[ "$(id -u)" -eq 0 ] && SUDO=
command -v apt-get >/dev/null || { echo "setup-linux.sh needs apt-get (Debian/Ubuntu)" >&2; exit 1; }

PKGS=(build-essential cmake ninja-build ccache pkg-config git clang
      xvfb xauth imagemagick
      libsdl2-dev libsdl2-mixer-dev libfreetype-dev libftgl-dev libtiff-dev
      libmikmod-dev libgl-dev libglu1-mesa-dev libgl1-mesa-dri)

missing=()
for p in "${PKGS[@]}"; do dpkg -s "$p" >/dev/null 2>&1 || missing+=("$p"); done
if [ ${#missing[@]} -gt 0 ]; then
    echo "Installing: ${missing[*]}"
    export DEBIAN_FRONTEND=noninteractive
    $SUDO apt-get update -q || echo "apt-get update had errors; continuing"
    $SUDO apt-get install -y -q --no-install-recommends "${missing[@]}"
else
    echo "All packages already installed."
fi

# Use ccache for repeated builds (same settings CI uses).
export CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache

if [ "$BUILD" -eq 1 ]; then
    cmake --preset linux
    cmake --build --preset linux
    echo "Built: build/linux/bin/uplink"
fi
echo "Setup done. Build: cmake --preset linux && cmake --build --preset linux"
echo "Smoke:  tools/ci/smoke-linux.sh build/linux/bin build/smoke menu saveload"
