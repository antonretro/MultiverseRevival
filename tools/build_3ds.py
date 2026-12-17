"""Build Multiverse Revival for the New 3DS (devkitARM + libctru + citro3d), like tools/build_wiiu.py does for the Wii U.

SDL 2.30.9 (the same source the desktop build downloads into build/_deps) is compiled here without CMake: its 3DS port
plus our GPU render driver (platform/3ds/sdl/SDL_render_n3ds.c) patched into a private copy of its source. Then the game,
SDL_image and SDL_mixer. Output: <out>/MultiverseRevival.3dsx and, with --cia, MultiverseRevival.cia (icon, banner and
banner sound made by make_art below).

  python -I tools/build_3ds.py [--out E:\\mvr_3ds] [-j 1] [--cia] [--clean]

Needs the desktop build's build/_deps (run build.bat once). Objects are kept, so a rebuild only compiles changed files.
"""
import argparse
import concurrent.futures
import glob
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DKP = os.environ.get("DEVKITPRO_WIN", r"C:\devkitPro")
ARM = os.path.join(DKP, "devkitARM", "bin")
GCC = os.path.join(ARM, "arm-none-eabi-gcc.exe")
GXX = os.path.join(ARM, "arm-none-eabi-g++.exe")
CTRU = os.path.join(DKP, "libctru")
PORTLIBS = os.path.join(DKP, "portlibs", "3ds")
TOOLS = os.path.join(DKP, "tools", "bin")
CTR_EXTRA = os.path.join(DKP, "tools", "ctr_extra")
def _deps_dir():
    """build/_deps of this checkout, else of the main checkout (a git worktree has no desktop build); MVR_DEPS wins."""
    if os.environ.get("MVR_DEPS"):
        return os.environ["MVR_DEPS"]
    own = os.path.join(ROOT, "build", "_deps")
    if os.path.isdir(own):
        return own
    try:
        common = subprocess.run(["git", "rev-parse", "--git-common-dir"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
        main = os.path.join(os.path.dirname(os.path.abspath(os.path.join(ROOT, common))), "build", "_deps")
        if os.path.isdir(main):
            return main
    except OSError:
        pass
    return own


DEPS = _deps_dir()
PLAT = os.path.join(ROOT, "platform", "3ds")

ARCH = ["-march=armv6k", "-mtune=mpcore", "-mfloat-abi=hard", "-mtp=soft", "-mword-relocations"]
DEFINES = ["-D__3DS__", "-DUSE_STBIMAGE=1", "-DLOAD_PNG=1", "-DLOAD_BMP=1",
           "-DMUSIC_WAV", "-DMUSIC_OGG", "-DMUSIC_MP3_MINIMP3", "-DOGG_USE_STB", "-DNDEBUG"]

APP_TITLE = "Multiverse Revival"
APP_DESC = "Mario Multiverse, rebuilt"
APP_AUTHOR = "Anton Retro / neoarc"

# SDL source folders (relative to src/) the 3DS build needs: SDL's CMake N3DS branch plus the shared parts.
SDL_DIRS = [
    "", "atomic", "audio", "audio/n3ds", "audio/dummy", "cpuinfo", "dynapi", "events", "file", "file/n3ds",
    "filesystem/n3ds", "haptic", "haptic/dummy", "joystick", "joystick/n3ds", "joystick/virtual", "libm",
    "loadso/dummy", "locale", "locale/n3ds", "main/n3ds", "misc", "misc/dummy", "power", "power/n3ds", "render",
    "render/software", "render/n3ds", "sensor", "sensor/n3ds", "stdlib", "thread", "thread/n3ds", "timer",
    "timer/n3ds", "video", "video/n3ds", "video/dummy", "video/yuv2rgb",
]
SDL_EXTRA = ["thread/generic/SDL_systls.c"]


def make_art(out, play_folder):
    """icon.png (48x48), banner.png (256x128) and audio.wav (a short original jingle) for the 3dsx / CIA, made from the
    local branding icon (recovery/data/branding, not in git) and the play folder's TitleLogo.png when present."""
    import math
    import wave
    from PIL import Image, ImageDraw
    ico_src = os.path.join(ROOT, "recovery", "data", "branding", "multiverse-revival.ico")
    logo_src = os.path.join(play_folder, "TitleLogo.png")
    sky_top, sky_bot = (92, 148, 252), (168, 208, 255)
    # Local Discord-logo art (tools/make_icons.py -> recovery/data/branding/3ds, git-ignored) wins when present.
    brand = os.path.join(ROOT, "recovery", "data", "branding", "3ds")
    if os.path.exists(os.path.join(brand, "icon.png")) and os.path.exists(os.path.join(brand, "banner.png")):
        shutil.copy(os.path.join(brand, "icon.png"), os.path.join(out, "icon.png"))
        shutil.copy(os.path.join(brand, "banner.png"), os.path.join(out, "banner.png"))
        branded = True
    else:
        branded = False
    icon = Image.new("RGBA", (48, 48), sky_top + (255,))
    if os.path.exists(ico_src):
        im = Image.open(ico_src).convert("RGBA").resize((44, 44), Image.NEAREST)
        icon.alpha_composite(im, (2, 2))
    if not branded:
        icon.convert("RGB").save(os.path.join(out, "icon.png"))  # the 3DS icon has no transparency
    banner = Image.new("RGBA", (256, 128))
    d = ImageDraw.Draw(banner)
    for y in range(128):
        t = y / 127
        d.line([(0, y), (255, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(sky_top, sky_bot)) + (255,))
    d.rectangle([0, 112, 255, 127], fill=(200, 76, 12, 255))
    for x in range(0, 256, 16):
        d.rectangle([x, 112, x + 15, 113], fill=(252, 188, 176, 255))
        d.line([(x, 112), (x, 127)], fill=(0, 0, 0, 255))
    if os.path.exists(logo_src):
        lg = Image.open(logo_src).convert("RGBA")
        lg = lg.resize((lg.width * 6 // 5, lg.height * 6 // 5), Image.NEAREST)
        banner.alpha_composite(lg, ((256 - lg.width) // 2, max(2, (112 - lg.height) // 2)))
    if not branded:
        banner.save(os.path.join(out, "banner.png"))
    rate, notes = 22050, [(523, .09), (659, .09), (784, .09), (1047, .18), (0, .06), (784, .09), (1047, .4)]
    frames = bytearray()
    for f, dur in notes:
        n = int(rate * dur)
        for i in range(n):
            v = 0 if f == 0 else (1 if math.sin(2 * math.pi * f * i / rate) >= 0 else -1) * 0.22 * (1 - i / n * 0.6)
            frames += struct.pack("<h", int(v * 32767))
    with wave.open(os.path.join(out, "audio.wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(frames))


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode:
        sys.exit("FAILED: " + " ".join(cmd[:3]) + "...\n" + r.stdout[-3000:] + r.stderr[-6000:])
    return r


def prepare_sdl(out):
    """Private SDL copy: include/ with our SDL_config.h, src/ with the render driver patched in."""
    src = os.path.join(DEPS, "sdl2-src")
    if not os.path.isdir(src):
        sys.exit("No build/_deps/sdl2-src: run build.bat once (the desktop build downloads SDL)")
    dst = os.path.join(out, "sdl")
    inc, srcdst = os.path.join(dst, "include"), os.path.join(dst, "src")
    if not os.path.isdir(inc):
        shutil.copytree(os.path.join(src, "include"), inc)
    if not os.path.isdir(srcdst):
        shutil.copytree(os.path.join(src, "src"), srcdst)
    copy_if_changed(os.path.join(PLAT, "sdl", "SDL_config.h"), os.path.join(inc, "SDL_config.h"))
    # devkitARM's int32_t is `long`: SDL's Sint32 / Uint32 as plain int, so event fields mix with int in std::min / clamp
    # like on every other platform (same size, so SDL itself is unchanged).
    patch(os.path.join(inc, "SDL_stdinc.h"), "typedef int32_t Sint32;", "typedef int Sint32;")
    patch(os.path.join(inc, "SDL_stdinc.h"), "typedef uint32_t Uint32;", "typedef unsigned int Uint32;")
    os.makedirs(os.path.join(srcdst, "render", "n3ds"), exist_ok=True)
    copy_if_changed(os.path.join(PLAT, "sdl", "SDL_render_n3ds.c"), os.path.join(srcdst, "render", "n3ds", "SDL_render_n3ds.c"))
    patch(os.path.join(srcdst, "render", "SDL_render.c"), "#if SDL_VIDEO_RENDER_SW\n    &SW_RenderDriver",
          "#if SDL_VIDEO_RENDER_N3DS_C3D\n    &N3DS_C3D_RenderDriver,\n#endif\n#if SDL_VIDEO_RENDER_SW\n    &SW_RenderDriver")
    patch(os.path.join(srcdst, "render", "SDL_sysrender.h"), "extern SDL_RenderDriver PSP_RenderDriver;",
          "extern SDL_RenderDriver PSP_RenderDriver;\nextern SDL_RenderDriver N3DS_C3D_RenderDriver;")
    # The 3DS pad takes a real joystick instance id (SDL's driver uses 0 without asking, so the next joystick, such as the
    # --pad-script virtual pad, got 0 too and its buttons went to the 3DS pad's controller).
    js = os.path.join(srcdst, "joystick", "n3ds", "SDL_sysjoystick.c")
    patch(js, "static int N3DS_JoystickInit(void)\n{\n    hidInit();",
          "static SDL_JoystickID n3ds_instance_id = -1;\n\nstatic int N3DS_JoystickInit(void)\n{\n    hidInit();\n"
          "    n3ds_instance_id = SDL_GetNextJoystickInstanceID();")
    patch(js, "static SDL_JoystickID N3DS_JoystickGetDeviceInstanceID(int device_index)\n{\n    return device_index;",
          "static SDL_JoystickID N3DS_JoystickGetDeviceInstanceID(int device_index)\n{\n    return n3ds_instance_id;")
    patch(js, "    joystick->instance_id = device_index;", "    joystick->instance_id = n3ds_instance_id;")
    # Vertex shader -> embedded header.
    shbin = os.path.join(out, "render.shbin")
    pica = os.path.join(PLAT, "sdl", "render.v.pica")
    hdr = os.path.join(srcdst, "render", "n3ds", "mvr_render_shbin.h")
    if newer(pica, hdr):
        run([os.path.join(TOOLS, "picasso.exe"), "-o", shbin, pica])
        data = open(shbin, "rb").read()
        words = data + b"\0" * (-len(data) % 4)
        vals = struct.unpack("<%dI" % (len(words) // 4), words)
        with open(hdr, "w") as f:
            f.write("/* generated by tools/build_3ds.py from platform/3ds/sdl/render.v.pica */\n")
            f.write("static const unsigned int mvr_render_shbin[] = {\n")
            for i in range(0, len(vals), 8):
                f.write("    " + ", ".join("0x%08x" % v for v in vals[i:i + 8]) + ",\n")
            f.write("};\nstatic const unsigned int mvr_render_shbin_size = %d;\n" % len(data))
    files = []
    for d in SDL_DIRS:
        files += glob.glob(os.path.join(srcdst, d, "*.c"))
    files += [os.path.join(srcdst, f) for f in SDL_EXTRA]
    return inc, srcdst, sorted(set(files))


def patch(path, old, new):
    s = open(path, newline="").read()
    if new in s:
        return
    if old not in s:
        sys.exit("cannot patch " + path)
    open(path, "w", newline="").write(s.replace(old, new, 1))


def copy_if_changed(a, b):
    if not os.path.exists(b) or open(a, "rb").read() != open(b, "rb").read():
        shutil.copyfile(a, b)


def newer(a, b):
    return not os.path.exists(b) or os.path.getmtime(a) > os.path.getmtime(b)


def header_deps(dfile):
    """Headers from gcc's -MMD file (so a changed header rebuilds the objects that include it)."""
    try:
        with open(dfile, encoding="utf-8", errors="replace") as stream:
            text = stream.read()
    except OSError:
        return None
    text = text.replace("\\\n", " ").replace("\n", " ")
    body = text.split(": ", 1)[1] if ": " in text else ""
    out, cur = [], ""
    for tok in body.split(" "):
        if tok.endswith("\\"):  # an escaped space inside a path
            cur += tok[:-1] + " "
            continue
        cur += tok
        if cur:
            out.append(cur)
        cur = ""
    return out if out and not cur else None


def compile_one(job):
    src, obj, flags, deps = job
    dfile = obj[:-2] + ".d"
    if os.path.exists(obj):
        hdrs = header_deps(dfile)
        if hdrs is not None:
            t = os.path.getmtime(obj)
            if all(os.path.exists(d) and os.path.getmtime(d) <= t for d in [src] + deps + hdrs):
                return obj, None
    is_cpp = src.endswith(".cpp")
    cmd = [GXX if is_cpp else GCC, "-c", "-MMD", "-MF", dfile] + (["-std=gnu++20"] if is_cpp else ["-std=gnu11"]) + flags + [src, "-o", obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        try:
            os.remove(obj)
        except OSError:
            pass
    return obj, (r.stderr if r.returncode else None)


def link_objects(out, objs):
    # Windows limits the process command line to 32767 characters.
    rsp = os.path.join(out, "objects.rsp")
    with open(rsp, "w", encoding="utf-8", newline="\n") as stream:
        for obj in objs:
            stream.write('"' + obj.replace("\\", "/") + '"\n')
    return ["@" + rsp]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=r"E:\mvr_3ds")
    ap.add_argument("-j", type=int, default=1)
    ap.add_argument("--cia", action="store_true")
    ap.add_argument("--clean", action="store_true")
    ap.add_argument("--render-test", action="store_true", help="only SDL + platform/3ds/tests/render_test.cpp -> render_test.3dsx")
    ap.add_argument("--play-folder", default=os.path.join(os.path.expanduser("~"), "Downloads", "Multiverse Revival"))
    a = ap.parse_args()
    if not os.path.exists(GXX):
        sys.exit("devkitARM missing (install devkitPro 3ds-dev)")
    out = a.out
    if a.clean and os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(os.path.join(out, "obj"), exist_ok=True)
    os.environ["DEVKITPRO"] = DKP.replace("\\", "/")

    sdl_inc, sdl_src, sdl_files = prepare_sdl(out)
    sys_inc = ["-I" + os.path.join(CTRU, "include"), "-I" + os.path.join(PORTLIBS, "include")]
    sdl_flags = ARCH + ["-O2", "-w", "-Wno-error=incompatible-pointer-types", "-Wno-error=int-conversion", "-ffunction-sections", "-fdata-sections", "-D__3DS__", "-DNDEBUG",
                        "-I" + sdl_inc, "-I" + os.path.join(sdl_src)] + sys_inc
    game_inc = [
        "-I" + ROOT,
        "-I" + sdl_inc,
        "-I" + os.path.join(DEPS, "json-src", "include"),
        "-I" + os.path.join(DEPS, "miniz-src"),
        "-I" + os.path.join(DEPS, "sdl2_image-src", "include"),
        "-I" + os.path.join(DEPS, "sdl2_image-src", "src"),
        "-I" + os.path.join(DEPS, "sdl2_mixer-src", "include"),
        "-I" + os.path.join(DEPS, "sdl2_mixer-src", "src"),
        "-I" + os.path.join(DEPS, "sdl2_mixer-src", "src", "codecs"),
    ] + sys_inc
    game_flags = ARCH + ["-O2", "-ffunction-sections", "-fdata-sections"] + DEFINES + game_inc
    vendor_flags = game_flags + ["-w"]

    jobs = []
    sdl_hdrs = [os.path.join(sdl_inc, "SDL_config.h"), os.path.join(sdl_inc, "SDL_stdinc.h")]
    def add(src, flags, tag, deps=()):
        deps = list(deps) + sdl_hdrs
        base = ROOT if src.startswith(ROOT) else DEPS if src.startswith(DEPS) else out  # a worktree's deps sit elsewhere
        rel = os.path.relpath(src, base).replace("\\", "_").replace("/", "_").replace(":", "")
        jobs.append((src, os.path.join(out, "obj", tag + "_" + os.path.splitext(rel)[0] + ".o"), flags, list(deps)))

    for f in sdl_files:
        add(f, sdl_flags, "sdl")
    if a.render_test:
        add(os.path.join(PLAT, "tests", "render_test.cpp"), game_flags, "tst")
        objs = []
        for obj, err in map(compile_one, jobs):
            objs.append(obj)
            if err:
                sys.exit(err[:5000])
        elf = os.path.join(out, "render_test.elf")
        run([GXX, "-specs=3dsx.specs", "-Wl,--gc-sections"] + ARCH + link_objects(out, objs) +
            ["-L" + os.path.join(CTRU, "lib"), "-lcitro3d", "-lctru", "-lm", "-o", elf])
        run([os.path.join(TOOLS, "3dsxtool.exe"), elf, os.path.join(out, "render_test.3dsx")])
        print("Built", os.path.join(out, "render_test.3dsx"))
        return
    srcs = glob.glob(os.path.join(ROOT, "engine", "**", "*.cpp"), recursive=True)
    srcs += glob.glob(os.path.join(ROOT, "game", "**", "*.cpp"), recursive=True)
    srcs += glob.glob(os.path.join(PLAT, "*.cpp"))
    srcs.append(os.path.join(ROOT, "app", "main.cpp"))
    for f in sorted(set(srcs)):
        add(f, game_flags + ["-Wno-psabi"], "mvr")
    add(os.path.join(DEPS, "miniz-src", "miniz.c"), vendor_flags, "vnd")
    img_dir = os.path.join(DEPS, "sdl2_image-src", "src")
    for f in sorted(os.listdir(img_dir)):
        if f.startswith("IMG") and f.endswith(".c") and f not in ("IMG_WIC.c", "IMG_xxx.c"):
            add(os.path.join(img_dir, f), vendor_flags, "vnd")
    mix = os.path.join(DEPS, "sdl2_mixer-src", "src")
    for f in ("mixer.c", "music.c", "utils.c", "effects_internal.c", "effect_position.c"):
        add(os.path.join(mix, f), vendor_flags, "vnd")
    for f in ("music_wav.c", "load_aiff.c", "load_voc.c", "mp3utils.c", "music_minimp3.c", "music_ogg_stb.c"):
        add(os.path.join(mix, "codecs", f), vendor_flags, "vnd")

    print("Compiling %d sources for 3DS (ARM11, -j %d)..." % (len(jobs), a.j), flush=True)
    objs, errors = [], 0
    with concurrent.futures.ThreadPoolExecutor(max(1, a.j)) as pool:
        for obj, err in pool.map(compile_one, jobs):
            objs.append(obj)
            if err:
                errors += 1
                print("== error:", os.path.basename(obj), "\n" + err[:5000], flush=True)
    if errors:
        sys.exit("%d file(s) failed" % errors)

    elf = os.path.join(out, "MultiverseRevival.elf")
    print("Linking...", flush=True)
    run([GXX, "-specs=3dsx.specs", "-Wl,--gc-sections", "-Wl,-Map," + os.path.join(out, "MultiverseRevival.map")] + ARCH +
        link_objects(out, objs) + ["-L" + os.path.join(PORTLIBS, "lib"), "-L" + os.path.join(CTRU, "lib"), "-lcitro3d", "-lctru", "-lm", "-o", elf])
    make_art(out, a.play_folder)
    smdh = os.path.join(out, "MultiverseRevival.smdh")
    run([os.path.join(TOOLS, "smdhtool.exe"), "--create", APP_TITLE, APP_DESC, APP_AUTHOR, os.path.join(out, "icon.png"), smdh])
    tdsx = os.path.join(out, "MultiverseRevival.3dsx")
    run([os.path.join(TOOLS, "3dsxtool.exe"), elf, tdsx, "--smdh=" + smdh])
    print("Built %s (%d KB)" % (tdsx, os.path.getsize(tdsx) // 1024))

    if a.cia:
        bnr = os.path.join(out, "banner.bnr")
        run([os.path.join(CTR_EXTRA, "bt", "windows-x86_64", "bannertool.exe"), "makebanner",
             "-i", os.path.join(out, "banner.png"), "-a", os.path.join(out, "audio.wav"), "-o", bnr])
        cia = os.path.join(out, "MultiverseRevival.cia")
        if os.path.exists(cia):
            os.remove(cia)  # a failed run must not leave the old CIA looking new
        run([os.path.join(CTR_EXTRA, "makerom.exe"), "-f", "cia", "-o", cia, "-elf", elf,
             "-rsf", os.path.join(PLAT, "MultiverseRevival.rsf"), "-icon", smdh, "-banner", bnr, "-exefslogo", "-target", "t"])
        d = open(cia, "rb").read(0x20)
        hs, ty, ver, cs, ts, tm, ms, cn = struct.unpack("<IHHIIIIQ", d)
        al = lambda x: (x + 63) // 64 * 64
        total, size = al(hs) + al(cs) + al(ts) + al(tm) + al(cn) + al(ms), os.path.getsize(cia)
        print("Built %s (%d KB), CIA size check %s" % (cia, size // 1024, "OK" if total == size else "MISMATCH %d" % total))


if __name__ == "__main__":
    main()
