"""Build Multiverse Revival for the Nintendo Wii (Homebrew Channel), based on tools/build_wiiu.py.

Compiles engine, game, app, platform/wii and the vendored miniz / SDL2_image / SDL2_mixer sources with devkitPPC for the
Wii (Broadway, -mrvl), links against libogc + the devkitPro Wii SDL2 port (pacman: wii-sdl2, which pulls wii-opengx),
then makes boot.dol and the Homebrew Channel folder:

    build/wii/apps/MultiverseRevival/boot.dol
    build/wii/apps/MultiverseRevival/meta.xml
    build/wii/apps/MultiverseRevival/icon.png       (128x48, from platform/wii/icon.png)

The game data is NOT here: it is one MultiverseRevival.pak next to boot.dol (CLAUDE.md rule 1, made by
tools/make_release.ps1 -Wii). Never loose files on the Wii.

Run it under the shared build lock:
    powershell -ExecutionPolicy Bypass -File tools\\build_lock.ps1 python -I tools\\build_wii.py [-j N]
"""
import argparse
import concurrent.futures
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DKP = os.environ.get("DEVKITPRO_WIN", r"C:\devkitPro")
os.environ["DEVKITPRO"] = DKP.replace("\\", "/")
os.environ["DEVKITPPC"] = DKP.replace("\\", "/") + "/devkitPPC"

GXX = os.path.join(DKP, "devkitPPC", "bin", "powerpc-eabi-g++.exe")
GCC = os.path.join(DKP, "devkitPPC", "bin", "powerpc-eabi-gcc.exe")
LIBOGC = os.path.join(DKP, "libogc")
PORTLIBS = os.path.join(DKP, "portlibs", "wii")
PORTLIBS_PPC = os.path.join(DKP, "portlibs", "ppc")
TOOLS = os.path.join(DKP, "tools", "bin")
OUT = os.path.join(ROOT, "build", "wii")
APP_DIR = os.path.join(OUT, "apps", "MultiverseRevival")


def deps_dir(name):
    """build/_deps/<name> of a configured checkout, else the shared offline copy in C:\\mvr\\deps (tools/new_worktree.ps1)."""
    for base in (os.path.join(ROOT, "build", "_deps"), r"C:\mvr\deps"):
        p = os.path.join(base, name)
        if os.path.isdir(p):
            return p
    sys.exit("missing %s (configure the PC build once, or copy it to C:\\mvr\\deps)" % name)


JSON = deps_dir("json-src")
MINIZ = deps_dir("miniz-src")
IMG = deps_dir("sdl2_image-src")
MIX = deps_dir("sdl2_mixer-src")

# Broadway: a 750CL at 729 MHz, hard float. GEKKO / HW_RVL are what libogc's own Makefiles define for the Wii.
ARCH = ["-mrvl", "-mcpu=750", "-meabi", "-mhard-float", "-DGEKKO", "-DHW_RVL", "-D__WII__"]
INCLUDES = [
    "-I" + ROOT,
    "-I" + os.path.join(JSON, "include"),
    "-I" + MINIZ,
    "-I" + os.path.join(IMG, "include"),
    "-I" + os.path.join(IMG, "src"),
    "-I" + os.path.join(MIX, "include"),
    "-I" + os.path.join(MIX, "src"),
    "-I" + os.path.join(MIX, "src", "codecs"),
    "-I" + os.path.join(PORTLIBS, "include", "SDL2"),
    "-I" + os.path.join(PORTLIBS, "include"),
    "-I" + os.path.join(PORTLIBS_PPC, "include"),
    "-I" + os.path.join(LIBOGC, "include"),
]
DEFINES = [
    "-DUSE_STBIMAGE=1", "-DLOAD_PNG=1", "-DLOAD_BMP=1",
    "-DMUSIC_WAV", "-DMUSIC_OGG", "-DMUSIC_MP3_MINIMP3", "-DOGG_USE_STB",
]
COMMON_FLAGS = ARCH + ["-O2", "-w", "-ffunction-sections", "-fdata-sections"] + DEFINES + INCLUDES
# The SDL2 port's own link line, when its pkg-config file is there; else what wii-sdl2 2.28.5 needs (inferred).
FALLBACK_LIBS = ["-lSDL2", "-lopengx", "-laesnd", "-lwiiuse", "-lbte", "-lfat", "-logc", "-lm"]


def sdl_libs():
    pc = os.path.join(PORTLIBS, "lib", "pkgconfig", "sdl2.pc")
    if not os.path.exists(pc):
        return FALLBACK_LIBS
    text = open(pc, encoding="utf-8", errors="replace").read()
    libs = []
    for key in ("Libs", "Libs.private"):
        m = re.search(r"^%s:\s*(.*)$" % re.escape(key), text, re.M)
        if m:
            libs += [t for t in m.group(1).split() if t.startswith("-l")]
    for need in ("-lSDL2", "-lfat", "-lwiiuse", "-lbte", "-logc", "-lm"):  # what our own code calls (libfat, WPAD, PAD)
        if need not in libs:
            libs.append(need)
    seen, out = set(), []
    for l in libs:
        if l not in seen:
            seen.add(l)
            out.append(l)
    # libogc last: everything above calls into it.
    out = [l for l in out if l not in ("-logc", "-lm")] + ["-logc", "-lm"]
    return out


def compile_one(src):
    is_cpp = src.endswith(".cpp")
    rel = os.path.relpath(src, ROOT).replace("\\", "_").replace("/", "_").replace(":", "_")
    obj = os.path.join(OUT, "obj", os.path.splitext(rel)[0] + ".o")
    dep = obj[:-2] + ".d"
    if os.path.exists(obj) and os.path.exists(dep) and up_to_date(obj, dep):
        return obj, None
    cmd = [GXX if is_cpp else GCC, "-c", "-MMD", "-MF", dep]
    if is_cpp:
        cmd.append("-std=gnu++20")
    cmd += COMMON_FLAGS + [src, "-o", obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return obj, (r.stderr if r.returncode else None)


def up_to_date(obj, dep):
    """Reuse only objects with a readable list of current dependencies."""
    t = os.path.getmtime(obj)
    with open(dep, encoding="utf-8", errors="replace") as stream:
        text = stream.read().replace("\\\n", " ")
    rest = text.split(": ", 1)[1] if ": " in text else ""  # "C:/.../x.o: C:/.../x.cpp ..." (drive letters have no space)
    if not rest.strip():
        return False
    files = re.split(r"(?<!\\)\s+", rest)
    for f in files:
        f = f.replace("\\ ", " ").strip()
        if f and (not os.path.isfile(f) or os.path.getmtime(f) > t):
            return False
    return True


def sources():
    srcs = []
    srcs += glob.glob(os.path.join(ROOT, "engine", "**", "*.cpp"), recursive=True)
    srcs += glob.glob(os.path.join(ROOT, "game", "**", "*.cpp"), recursive=True)
    srcs += glob.glob(os.path.join(ROOT, "platform", "wii", "*.cpp"))
    srcs.append(os.path.join(ROOT, "app", "main.cpp"))
    srcs.append(os.path.join(MINIZ, "miniz.c"))
    img_dir = os.path.join(IMG, "src")
    for f in os.listdir(img_dir):
        if f.startswith("IMG") and f.endswith(".c") and f not in ("IMG_WIC.c", "IMG_ImageIO.m", "IMG_xxx.c"):
            srcs.append(os.path.join(img_dir, f))
    mix_dir = os.path.join(MIX, "src")
    srcs += [os.path.join(mix_dir, f) for f in ("mixer.c", "music.c", "utils.c", "effects_internal.c", "effect_position.c")]
    codecs = os.path.join(mix_dir, "codecs")
    srcs += [os.path.join(codecs, f) for f in ("music_wav.c", "load_aiff.c", "load_voc.c", "mp3utils.c", "music_minimp3.c",
                                               "music_ogg_stb.c")]
    return sorted(set(s for s in srcs if os.path.exists(s)))


def version():
    v = os.path.join(ROOT, "app", "Version.h")
    if os.path.exists(v):
        m = re.search(r'"(\d+\.\d+[^"]*)"', open(v, encoding="utf-8", errors="replace").read())
        if m:
            return m.group(1)
    return "1.0"


META = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<app version="1">
  <name>Multiverse Revival</name>
  <coder>Revival project (after neoarc's Mario Multiverse)</coder>
  <version>{version}</version>
  <release_date>{date}</release_date>
  <short_description>Mario Multiverse, rebuilt</short_description>
  <long_description>Play and build Mario levels in many game styles. Wii Remote sideways to play (2 jump, 1 run, + pause), point at the screen for menus and the editor (A click, B erase). Nunchuk, Classic Controller and GameCube pads work too. Needs MultiverseRevival.pak in this folder.</long_description>
  <ahb_access/>
</app>
"""


def main():
    global OUT, APP_DIR
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=OUT)
    ap.add_argument("-j", type=int, default=2)  # the shared PC: 2 compilers (coordinator rule)
    ap.add_argument("--play-folder", default=os.path.join(os.path.expanduser("~"), "Downloads", "Multiverse Revival"))
    ap.add_argument("--icon-only", action="store_true", help="only make build/wii/apps/MultiverseRevival/icon.png")
    a = ap.parse_args()
    OUT = os.path.abspath(a.out)
    APP_DIR = os.path.join(OUT, "apps", "MultiverseRevival")
    if a.icon_only:
        os.makedirs(APP_DIR, exist_ok=True)
        make_icon(os.path.join(APP_DIR, "icon.png"), a.play_folder)
        print("icon:", os.path.join(APP_DIR, "icon.png"))
        return
    for need, pkg in ((GXX, "devkitPPC"), (os.path.join(LIBOGC, "lib", "wii", "libogc.a"), "libogc"),
                      (os.path.join(PORTLIBS, "lib", "libSDL2.a"), "wii-sdl2")):
        if not os.path.exists(need):
            sys.exit("missing %s (%s): install it with devkitPro pacman (ask Anthony first)" % (need, pkg))

    os.makedirs(os.path.join(OUT, "obj"), exist_ok=True)
    srcs = sources()
    print("Compiling %d sources for Wii (devkitPPC, C++20), -j %d ..." % (len(srcs), a.j))
    objs, failed = [], False
    with concurrent.futures.ThreadPoolExecutor(a.j) as pool:
        for obj, err in pool.map(compile_one, srcs):
            objs.append(obj)
            if err:
                failed = True
                print("Error in", obj, ":\n", err[:4000])
    if failed:
        sys.exit("compile failed")

    elf = os.path.join(OUT, "MultiverseRevival.elf")
    libs = sdl_libs()
    print("Linking %d objects -> MultiverseRevival.elf (%s)" % (len(objs), " ".join(libs)))
    # The object list goes in a response file (Windows' 32 K command line; WinError 206 under a long worktree path).
    rsp = os.path.join(OUT, "objs.rsp")
    with open(rsp, "w", encoding="utf-8") as fh:
        fh.write("\n".join('"' + o.replace("\\", "/") + '"' for o in objs) + "\n")
    link = [GXX] + ARCH + ["-Wl,--gc-sections", "-Wl,-Map," + os.path.join(OUT, "MultiverseRevival.map")] + ["@" + rsp] + [
        "-L" + os.path.join(PORTLIBS, "lib"), "-L" + os.path.join(PORTLIBS_PPC, "lib"),
        "-L" + os.path.join(LIBOGC, "lib", "wii")] + libs + ["-o", elf]
    subprocess.run(link, check=True)

    os.makedirs(APP_DIR, exist_ok=True)
    dol = os.path.join(APP_DIR, "boot.dol")
    print("Converting to boot.dol ...")
    subprocess.run([os.path.join(TOOLS, "elf2dol.exe"), elf, dol], check=True)
    import datetime
    with open(os.path.join(APP_DIR, "meta.xml"), "w", encoding="utf-8", newline="\n") as f:
        f.write(META.format(version=version(), date=datetime.date.today().strftime("%Y%m%d")))
    make_icon(os.path.join(APP_DIR, "icon.png"), a.play_folder)
    print("\nBuilt: %s (%d KB)" % (dol, os.path.getsize(dol) // 1024))


def make_icon(path, play_folder):
    """The Homebrew Channel icon (128x48), like the 3DS banner in tools/build_3ds.py: sky, brick floor, the play folder's
    TitleLogo.png and the local branding icon (recovery/data/branding, not in git). Made at build time, never committed."""
    from PIL import Image, ImageDraw
    brand = os.path.join(ROOT, "recovery", "data", "branding", "wii", "icon.png")
    if os.path.exists(brand):  # Discord-logo icon from tools/make_icons.py (local, git-ignored)
        Image.open(brand).convert("RGBA").save(path)
        return
    sky_top, sky_bot = (92, 148, 252), (168, 208, 255)
    im = Image.new("RGBA", (128, 48))
    d = ImageDraw.Draw(im)
    for y in range(48):
        t = y / 47
        d.line([(0, y), (127, y)], fill=tuple(int(p + (q - p) * t) for p, q in zip(sky_top, sky_bot)) + (255,))
    d.rectangle([0, 42, 127, 47], fill=(200, 76, 12, 255))
    for x in range(0, 128, 8):
        d.line([(x, 42), (x, 47)], fill=(0, 0, 0, 255))
    ico = os.path.join(ROOT, "recovery", "data", "branding", "multiverse-revival.ico")
    left = 2
    if os.path.exists(ico):
        im.alpha_composite(Image.open(ico).convert("RGBA").resize((38, 38), Image.NEAREST), (2, 2))
        left = 42
    logo = os.path.join(play_folder, "TitleLogo.png")
    if os.path.exists(logo):
        lg = Image.open(logo).convert("RGBA")
        s = min((126 - left) / lg.width, 40 / lg.height)
        lg = lg.resize((max(1, int(lg.width * s)), max(1, int(lg.height * s))), Image.LANCZOS)
        im.alpha_composite(lg, (left + (126 - left - lg.width) // 2, (42 - lg.height) // 2))
    else:
        d.text((left + 2, 14), "Multiverse\nRevival", fill=(255, 255, 255, 255))
    im.save(path)


if __name__ == "__main__":
    main()
