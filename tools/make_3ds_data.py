"""The 3DS SD card layout for Multiverse Revival (ours), as a folder or straight into a zip:

    3ds/MultiverseRevival/MultiverseRevival.3dsx      (Homebrew Launcher)
    3ds/MultiverseRevival/data_folders.txt            the play folder's list, '/' separators
    3ds/MultiverseRevival/Data/<folder>/...           the same game data folders as the PC
    3ds/MultiverseRevival/Ours/...                    data/ours (our own art)
    3ds/MultiverseRevival/Music/...                   the play folder's music library, when it has one
    cias/MultiverseRevival.cia                        (FBI / any CIA installer)

The console has ~124 MB for everything, so on the way:
  * HD partners (<name>@2x.png) are left out (the 3DS shows the world 1:1).
  * Pictures bigger than 2048x1024 (the HD-era background layers, up to 6119x1764) are stored at 1/2, 1/4 ... of their size
    with a PNG text chunk MVR3DS = "<width> <height>"; the game draws them at their real size (engine/platform/Vfs.cpp).
    Shrunk files are cached in <cache> so a second run is quick.

  python -I tools/make_3ds_data.py --zip out.zip [--3dsx x.3dsx] [--cia x.cia] [--readme README.txt]
  python -I tools/make_3ds_data.py --folder E:\\sd   (a folder instead, e.g. to copy to an SD card or an emulator's sdmc)
  python -I tools/make_3ds_data.py --report         (sizes only)
"""
import argparse
import hashlib
import io
import os
import struct
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAX_W, MAX_H = 2048, 1024
APP = "3ds/MultiverseRevival"


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n":
        return 0, 0
    return struct.unpack(">II", head[16:24])


def shrink_factor(w, h):
    s = 1
    while (w + s - 1) // s > MAX_W or (h + s - 1) // s > MAX_H:
        s *= 2
    return s


def shrunk_png(path, cache):
    """The shrunk copy's bytes (made once, kept in `cache`)."""
    st = os.stat(path)
    key = hashlib.sha1(("%s|%d|%d" % (path, st.st_size, int(st.st_mtime))).encode()).hexdigest()
    cached = os.path.join(cache, key + ".png")
    if os.path.exists(cached):
        return open(cached, "rb").read()
    from PIL import Image, PngImagePlugin
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    s = shrink_factor(w, h)
    small = im.resize(((w + s - 1) // s, (h + s - 1) // s), Image.BOX)
    info = PngImagePlugin.PngInfo()
    info.add_text("MVR3DS", "%d %d" % (w, h))
    buf = io.BytesIO()
    small.save(buf, "PNG", pnginfo=info, optimize=False, compress_level=6)
    os.makedirs(cache, exist_ok=True)
    open(cached, "wb").write(buf.getvalue())
    return buf.getvalue()


def png_text(path, key):
    """A PNG tEXt chunk's value (before the picture data), or None."""
    with open(path, "rb") as f:
        b = f.read(65536)
    at = 8
    while at + 12 <= len(b):
        n = struct.unpack(">I", b[at:at + 4])[0]
        t = b[at + 4:at + 8]
        if t == b"IDAT":
            return None
        if t == b"tEXt":
            k, _, v = b[at + 8:at + 8 + n].partition(b"\0")
            if k == key.encode():
                return v.decode("latin-1")
        at += 12 + n
    return None


def logo_1x(path):
    """Our title logos (tools/clean_logo.py) are stored at 4x with tEXt MVRLogoScale = 4; the 3DS / Wii get the 1x
    picture (nearest, exact) marked MVRLogoScale = 1 under the same name: a 4x one is a 2 MB 1024x512 texture there and
    speckles when drawn 4:1. Bytes, or None for any other picture."""
    scale = png_text(path, "MVRLogoScale")
    if not scale or not scale.isdigit() or int(scale) <= 1:
        return None
    from PIL import Image, PngImagePlugin
    k = int(scale)
    im = Image.open(path).convert("RGBA")
    small = im.resize((im.width // k, im.height // k), Image.NEAREST)
    info = PngImagePlugin.PngInfo()
    info.add_text("MVRLogoScale", "1")
    buf = io.BytesIO()
    small.save(buf, "PNG", pnginfo=info, optimize=True)
    return buf.getvalue()


def entries(play, ours, only=None):
    """(source path or bytes-maker, name in the layout) for every data file."""
    lines = open(os.path.join(play, "data_folders.txt"), encoding="utf-8").read().splitlines()
    folders = [l.strip().replace("\\", "/") for l in lines if l.strip() and not l.strip().startswith("#")]
    if only:
        folders = [f for f in folders if f in only]
    # Beta 7 base game: keep make_base_data.py's "# packs-fill" marker, so make_pack.py and the game skip the Data folders
    # that only arrive with Theme Packs (the 3DS release stopped on "missing data folder: Data/Demo 2.1" without it).
    fill = [l.strip() for l in lines if l.strip().startswith("# packs-fill")]
    yield ("text", "# Game data folders, newest first (3DS: next to this file on the SD card).\n" + "".join(x + "\n" for x in fill)
           + "\n".join(folders) + "\n"), APP + "/data_folders.txt"
    for f in ("TitleLogo.png", "EditorCard.png", "gamecontrollerdb.txt"):
        if f == "EditorCard.png" and all(os.path.isfile(os.path.join(ours, name)) for name in ("EditorCard.png", "MenuCards.png")):
            continue  # The complete set ships in Ours below.
        if os.path.exists(os.path.join(play, f)):
            yield os.path.join(play, f), APP + "/" + f
    trees = [(os.path.join(play, f), f) for f in folders] + [(ours, "Ours")]
    if os.path.isdir(os.path.join(play, "Music")) and (only is None or "Music" in only):
        trees.append((os.path.join(play, "Music"), "Music"))  # the music library (engine/audio/MusicLibrary.cpp)
    for src, rel in trees:
        for dp, dn, fn in os.walk(src):
            dn.sort()
            for f in sorted(fn):
                if "@2x" in f.lower() or f.lower().endswith(".mvb3"):  # the live 3D worlds: consoles draw their flat layers (Backdrop::useFlat)
                    continue
                p = os.path.join(dp, f)
                yield p, APP + "/" + rel + "/" + os.path.relpath(p, src).replace("\\", "/")


def main():
    global MAX_W, MAX_H, APP
    ap = argparse.ArgumentParser()
    ap.add_argument("--play-folder", default=os.path.join(os.path.expanduser("~"), "Downloads", "Multiverse Revival"))
    ap.add_argument("--ours", default=os.path.join(ROOT, "data", "ours"))
    ap.add_argument("--zip")
    ap.add_argument("--folder")
    ap.add_argument("--report", action="store_true")
    ap.add_argument("--3dsx", dest="tdsx")
    ap.add_argument("--cia")
    ap.add_argument("--readme")
    ap.add_argument("--only", help="comma list of data folders to keep, e.g. 'Data/Demo 2.1' (tests)")
    ap.add_argument("--cache", default=r"E:\mvr_3ds\shrunk")
    # The Wii (tools/make_release.ps1 -Wii): GX textures are at most 1024x1024 and the app sits in apps/MultiverseRevival.
    # Give the Wii its own --cache: shrunk copies are cached by source file only.
    ap.add_argument("--max", default="%dx%d" % (MAX_W, MAX_H), help="largest picture kept as is, WxH (Wii: 1024x1024)")
    ap.add_argument("--app", default=APP, help="the app folder in the layout (Wii: apps/MultiverseRevival)")
    a = ap.parse_args()
    MAX_W, MAX_H = (int(v) for v in a.max.lower().split("x"))
    APP = a.app.strip("/")
    if not (a.zip or a.folder or a.report):
        sys.exit("give --zip, --folder or --report")

    zf = zipfile.ZipFile(a.zip, "w", zipfile.ZIP_DEFLATED) if a.zip else None
    total, shrunk, skipped2x = 0, 0, 0

    def put(data_or_path, name):
        nonlocal total
        if isinstance(data_or_path, bytes):
            total += len(data_or_path)
            if zf:
                zf.writestr(zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)), data_or_path, zipfile.ZIP_STORED if name.endswith(".png") else zipfile.ZIP_DEFLATED)
            if a.folder:
                dst = os.path.join(a.folder, name)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                open(dst, "wb").write(data_or_path)
        else:
            total += os.path.getsize(data_or_path)
            stored = data_or_path.lower().endswith((".png", ".ogg", ".mp3", ".3dsx", ".cia", ".zip"))
            if zf:
                zf.write(data_or_path, name, zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED)
            if a.folder:
                dst = os.path.join(a.folder, name)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                if not os.path.exists(dst) or os.path.getsize(dst) != os.path.getsize(data_or_path):
                    with open(data_or_path, "rb") as i, open(dst, "wb") as o:
                        o.write(i.read())

    for src, name in entries(a.play_folder, a.ours, a.only.split(",") if a.only else None):
        if isinstance(src, tuple):
            put(src[1].encode(), name)
            continue
        if src.lower().endswith(".png"):
            small_logo = logo_1x(src)
            if small_logo is not None:  # our 4x title logos ship at 1x (game/ui/TitleLogos.h)
                if not a.report:
                    put(small_logo, name)
                else:
                    total += len(small_logo)
                continue
            w, h = png_size(src)
            if shrink_factor(w, h) > 1:
                shrunk += 1
                if not a.report:
                    put(shrunk_png(src, a.cache), name)
                continue
        if a.report:
            total += os.path.getsize(src)
            continue
        put(src, name)
    for path, name in ((a.tdsx, APP + "/MultiverseRevival.3dsx"), (a.cia, "cias/MultiverseRevival.cia"), (a.readme, "README.txt")):
        if path:
            put(path, name)
    if zf:
        zf.close()
    print("3DS data: %.0f MB, %d pictures shrunk%s" % (total / 1048576, shrunk, " (not counted)" if a.report else ""))


if __name__ == "__main__":
    main()
