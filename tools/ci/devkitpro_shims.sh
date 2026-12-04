#!/usr/bin/env sh
# CI only (devkitpro/* Linux docker images): lets the Windows-only console build scripts (tools/build_3ds.py,
# build_wiiu.py, build_wii.py) run unchanged. They call "<DEVKITPRO_WIN>/.../tool.exe": this adds "tool.exe" links to
# every devkitPro tool, and for the 3DS CIA puts makerom + bannertool where build_3ds.py looks (tools/ctr_extra).
# Then run the scripts with DEVKITPRO_WIN=$DEVKITPRO.     Usage: sh tools/ci/devkitpro_shims.sh [3ds]
set -eu
: "${DEVKITPRO:=/opt/devkitpro}"
for d in "$DEVKITPRO"/devkitARM/bin "$DEVKITPRO"/devkitPPC/bin "$DEVKITPRO"/tools/bin; do
    [ -d "$d" ] || continue
    for f in "$d"/*; do
        case "$f" in *.exe) continue ;; esac
        [ -f "$f" ] && [ -x "$f" ] && [ ! -e "$f.exe" ] && ln -s "$(basename "$f")" "$f.exe"
    done
done
if [ "${1:-}" = 3ds ]; then
    extra="$DEVKITPRO/tools/ctr_extra"
    mkdir -p "$extra/bt/windows-x86_64"
    tmp=$(mktemp -d)
    curl -fsSL --retry 3 -o "$tmp/makerom.zip" https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.18.4/makerom-v0.18.4-ubuntu_x86_64.zip
    unzip -q -o "$tmp/makerom.zip" -d "$tmp/mr"
    install -m 755 "$(find "$tmp/mr" -type f -name makerom | head -n1)" "$extra/makerom.exe"
    curl -fsSL --retry 3 -o "$tmp/bt.zip" https://github.com/diasurgical/bannertool/releases/download/1.2.0/bannertool.zip
    unzip -q -o "$tmp/bt.zip" -d "$tmp/bt"
    install -m 755 "$(find "$tmp/bt" -type f -path '*linux-x86_64*' -name bannertool | head -n1)" "$extra/bt/windows-x86_64/bannertool.exe"
    rm -rf "$tmp"
fi
echo "devkitPro shims ready in $DEVKITPRO"
