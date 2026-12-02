#!/usr/bin/env sh
# CI only: download the library sources the console builds compile (the same pinned releases CMakeLists.txt fetches)
# into <dir>/<name>-src, the layout tools/build_3ds.py, build_wiiu.py and build_wii.py look for (build/_deps).
# No game data: code only.   Usage: sh tools/ci/fetch_deps.sh build/_deps
set -eu
dir=${1:-build/_deps}
mkdir -p "$dir"
get() {  # name url
    [ -d "$dir/$1-src" ] && return 0
    tmp=$(mktemp -d)
    curl -fsSL --retry 3 -o "$tmp/a" "$2"
    case "$2" in
        *.zip) mkdir "$tmp/x" && unzip -q "$tmp/a" -d "$tmp/x" ;;
        *) mkdir "$tmp/x" && tar -xf "$tmp/a" -C "$tmp/x" ;;
    esac
    # one top folder (SDL2-2.30.9/, json/, ...) -> <name>-src; a flat zip (miniz) is used as is
    n=$(ls "$tmp/x" | wc -l)
    if [ "$n" -eq 1 ] && [ -d "$tmp/x/$(ls "$tmp/x")" ]; then mv "$tmp/x/$(ls "$tmp/x")" "$dir/$1-src"; else mv "$tmp/x" "$dir/$1-src"; fi
    rm -rf "$tmp"
    echo "fetched $1"
}
get sdl2 https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz
get sdl2_image https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.2/SDL2_image-2.8.2.tar.gz
get sdl2_mixer https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.0/SDL2_mixer-2.8.0.tar.gz
get json https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
get miniz https://github.com/richgel999/miniz/releases/download/3.0.2/miniz-3.0.2.zip
# Wii https (engine/net/HttpWii.cpp): mbedTLS 2.28 LTS, Apache-2.0
get mbedtls https://github.com/Mbed-TLS/mbedtls/archive/refs/tags/v2.28.9.tar.gz
