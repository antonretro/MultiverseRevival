#!/usr/bin/env sh
# One-command build for macOS / Linux. Usage: ./build.sh [run]
set -e
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
if [ "$1" = "run" ]; then
  if [ -d build/MultiverseRevival.app ]; then open build/MultiverseRevival.app; else ./build/MultiverseRevival; fi
fi
