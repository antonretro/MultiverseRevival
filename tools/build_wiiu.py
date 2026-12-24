"""Build Multiverse Revival (Mario Multiverse C++ Port) for Wii U:
Compiles all engine, game, and runtime dependencies with powerpc-eabi-g++ + wut + SDL2,
then links and packages an Aroma .wuhb.
"""
import argparse
import concurrent.futures
import glob
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DKP = os.environ.get("DEVKITPRO_WIN", r"C:\devkitPro")
os.environ["DEVKITPRO"] = DKP.replace("\\", "/")

GXX = os.path.join(DKP, "devkitPPC", "bin", "powerpc-eabi-g++.exe")
GCC = os.path.join(DKP, "devkitPPC", "bin", "powerpc-eabi-gcc.exe")
WUT = os.path.join(DKP, "wut")
PORTLIBS = os.path.join(DKP, "portlibs", "wiiu")
TOOLS = os.path.join(DKP, "tools", "bin")
OUT = os.path.join(ROOT, "build", "wiiu")

def drop_conditional_traps(elf):
    """GCC 15's shared_ptr stops the program with one conditional trap (tweq) should a count ever reach 2^31. Cemu does not know
    that instruction and freezes on it at start-up, so each one becomes a nop."""
    with open(elf, "rb") as fh:
        d = bytearray(fh.read())
    shoff, = struct.unpack_from(">I", d, 32)
    size, count = struct.unpack_from(">HH", d, 46)
    n = 0
    for i in range(count):
        _, kind, flags, _, off, length = struct.unpack_from(">6I", d, shoff + i * size)
        if kind != 1 or not flags & 4:  # program code only
            continue
        for p in range(off, off + length - 3, 4):
            if struct.unpack_from(">I", d, p)[0] & 0xFFE007FF == 0x7C800008:  # tweq rA,rB
                d[p:p + 4] = b"\x60\x00\x00\x00"
                n += 1
    with open(elf, "wb") as fh:
        fh.write(d)
    return n


# Library sources: the checkout's own build/_deps (FetchContent), else the shared offline copies in C:\mvr\deps (or
# MVR_DEPS) that tools/new_worktree.ps1 points worktrees at.
def dep(name):
    for base in (os.path.join(ROOT, "build", "_deps"), os.environ.get("MVR_DEPS", ""), r"C:\mvr\deps"):
        if base and os.path.isdir(os.path.join(base, name + "-src")):
            return os.path.join(base, name + "-src")
    return os.path.join(ROOT, "build", "_deps", name + "-src")


ARCH = ["-DESPRESSO", "-mcpu=750", "-meabi", "-mhard-float", "-D__WIIU__", "-D__WUT__"]
INCLUDES = [
    "-I" + ROOT,
    "-I" + os.path.join(dep("json"), "include"),
    "-I" + os.path.join(dep("miniz")),
    "-I" + os.path.join(dep("sdl2_image"), "include"),
    "-I" + os.path.join(dep("sdl2_image"), "src"),
    "-I" + os.path.join(dep("sdl2_mixer"), "include"),
    "-I" + os.path.join(dep("sdl2_mixer"), "src"),
    "-I" + os.path.join(dep("sdl2_mixer"), "src", "codecs"),
    "-I" + os.path.join(WUT, "include"),
    "-I" + os.path.join(PORTLIBS, "include"),
    "-I" + os.path.join(PORTLIBS, "include", "SDL2"),
]
DEFINES = [
    "-DUSE_STBIMAGE=1", "-DLOAD_PNG=1", "-DLOAD_BMP=1",
    "-DMUSIC_WAV", "-DMUSIC_OGG", "-DMUSIC_MP3_MINIMP3", "-DOGG_USE_STB"
]
COMMON_FLAGS = ARCH + ["-O2", "-w", "-ffunction-sections", "-fdata-sections"] + DEFINES + INCLUDES


def up_to_date(obj, dep_file):
    """True when no file listed in the gcc -MMD file is newer than the object (headers too)."""
    t = os.path.getmtime(obj)
    with open(dep_file, encoding="utf-8", errors="replace") as stream:
        text = stream.read().replace("\\\n", " ")
    rest = text.split(": ", 1)[1] if ": " in text else ""
    if not rest.strip():
        return False
    for f in re.split(r"(?<!\\)\s+", rest):
        f = f.replace("\\ ", " ").strip()
        if f and (not os.path.isfile(f) or os.path.getmtime(f) > t):
            return False
    return True


def compile_one(src):
    is_cpp = src.endswith(".cpp")
    ext = ".cpp" if is_cpp else ".c"
    # Use relative path for unique obj name
    rel = os.path.relpath(src, ROOT).replace("\\", "_").replace("/", "_")
    obj = os.path.join(OUT, "obj", os.path.splitext(rel)[0] + ".o")
    dep_file = obj[:-2] + ".d"
    if os.path.exists(obj) and os.path.exists(dep_file) and up_to_date(obj, dep_file):
        return obj, None

    compiler = GXX if is_cpp else GCC
    cmd = [compiler, "-c", "-MMD", "-MF", dep_file]
    if is_cpp:
        cmd.append("-std=gnu++20")
    cmd += COMMON_FLAGS + [src, "-o", obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return obj, (r.stderr if r.returncode else None)


def main():
    global OUT
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=OUT)
    ap.add_argument("-j", type=int, default=1)
    a = ap.parse_args()
    OUT = os.path.abspath(a.out)
    if not os.path.exists(GXX):
        sys.exit("devkitPPC missing: check devkitPro installation")

    os.makedirs(os.path.join(OUT, "obj"), exist_ok=True)

    srcs = []
    # Engine sources
    srcs += glob.glob(os.path.join(ROOT, "engine", "**", "*.cpp"), recursive=True)
    # Game sources
    srcs += glob.glob(os.path.join(ROOT, "game", "**", "*.cpp"), recursive=True)
    # App main
    srcs.append(os.path.join(ROOT, "app", "main.cpp"))

    # Vendor dependencies
    srcs.append(os.path.join(dep("miniz"), "miniz.c"))
    # SDL2_image
    img_dir = os.path.join(dep("sdl2_image"), "src")
    for f in os.listdir(img_dir):
        if f.startswith("IMG") and f.endswith(".c") and f not in ("IMG_WIC.c", "IMG_ImageIO.m", "IMG_xxx.c"):
            srcs.append(os.path.join(img_dir, f))
    # SDL2_mixer
    mix_dir = os.path.join(dep("sdl2_mixer"), "src")
    srcs += [os.path.join(mix_dir, f) for f in ("mixer.c", "music.c", "utils.c", "effects_internal.c", "effect_position.c")]
    mix_codecs = os.path.join(mix_dir, "codecs")
    srcs += [os.path.join(mix_codecs, f) for f in ("music_wav.c", "load_aiff.c", "load_voc.c", "mp3utils.c", "music_minimp3.c", "music_ogg_stb.c")]

    srcs = sorted(list(set(srcs)))
    print(f"Compiling {len(srcs)} sources for Wii U (PowerPC C++20)...")
    objs, failed = [], False
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as pool:
        for obj, err in pool.map(compile_one, srcs):
            objs.append(obj)
            if err:
                failed = True
                print("Error in", obj, ":\n", err[:4000])
    if failed:
        sys.exit("compile failed")

    elf = os.path.join(OUT, "MultiverseRevival.elf")
    rpx = os.path.join(OUT, "MultiverseRevival.rpx")
    wuhb = os.path.join(OUT, "MultiverseRevival.wuhb")

    print(f"Linking {len(objs)} objects -> MultiverseRevival.elf...")
    # The object list goes in a response file: 292 objects under a long worktree path passed Windows' 32 K command-line
    # limit (WinError 206 in the Beta 7 release build).
    rsp = os.path.join(OUT, "objs.rsp")
    with open(rsp, "w", encoding="utf-8") as fh:
        fh.write("\n".join('"' + o.replace("\\", "/") + '"' for o in objs) + "\n")
    link_cmd = [
        GXX,
        f"-specs={os.path.join(WUT, 'share', 'wut.specs')}",
        "-Wl,--gc-sections"
    ] + ARCH + ["@" + rsp] + [
        "-L" + os.path.join(PORTLIBS, "lib"),
        "-L" + os.path.join(WUT, "lib"),
        "-lSDL2", "-lwut", "-lm",
        "-o", elf
    ]
    subprocess.run(link_cmd, check=True)
    print("Overflow traps taken out:", drop_conditional_traps(elf))
    print("Converting to RPX...")
    subprocess.run([os.path.join(TOOLS, "elf2rpl.exe"), elf, rpx], check=True)

    print("Packaging WUHB...")
    wuhb_cmd = [
        os.path.join(TOOLS, "wuhbtool.exe"),
        rpx, wuhb,
        "--name", "Mario Multiverse",
        "--short-name", "Multiverse",
        "--author", "neoarc / Revival Project"
    ]
    # Discord-logo art from tools/make_icons.py (local, git-ignored); skipped when missing.
    brand = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "recovery", "data", "branding", "wiiu")
    for flag, name in (("--icon", "icon.png"), ("--tv-image", "tv.png"), ("--drc-image", "drc.png")):
        if os.path.exists(os.path.join(brand, name)):
            wuhb_cmd += [flag, os.path.join(brand, name)]
    subprocess.run(wuhb_cmd, check=True)

    print(f"\nBuilt successfully: {wuhb} ({os.path.getsize(wuhb) // 1024} KB)")


if __name__ == "__main__":
    main()
