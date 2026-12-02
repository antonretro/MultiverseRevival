"""Linux / macOS release files from the CI's programs + the local game data (run by tools/package_from_ci.ps1).

  linux: MultiverseRevival-<tag>-Linux.tar.gz  = one-file MultiverseRevival (program + pack, like the Windows exe, mode 755)
                                                 + add-on paks + README.txt
  macos: MultiverseRevival-<tag>-macOS.zip     = the CI's MultiverseRevival.app with MultiverseRevival.pak and the add-on
                                                 paks in Contents/Resources (SDL's base folder: engine/platform/Vfs.cpp)
                                                 + README.txt. The CI's zip entries are kept as they are (Unix modes).

  python -I tools/ci/pack_unix.py --kind linux|macos --ci <ci archive> --play <play folder> --ours data/ours
         --out <file> [--addon Data/Wonder ...] [--no-addon-paks] [--readme README.txt]
  --addon folders always stay out of the main pack; --no-addon-paks only skips making their own paks (like make_release.ps1).
"""
import argparse
import os
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAKE_PACK = os.path.join(ROOT, "tools", "make_pack.py")


def pack(exe, play, ours, out, exclude=(), only=None):
    cmd = [sys.executable, "-I", MAKE_PACK, "--exe", exe, "--src", play, "--out", out]
    if ours:
        cmd += ["--ours", ours]
    for f in exclude:
        cmd += ["--exclude-folder", f]
    if only:
        cmd += ["--only-folder", only]
    subprocess.run(cmd, check=True)


def listed_addons(play, addons):
    with open(os.path.join(play, "data_folders.txt"), encoding="utf-8", errors="replace") as f:
        folders = {l.strip().replace("\\", "/") for l in f if l.strip() and not l.strip().startswith("#")}
    return [a for a in addons if a in folders]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kind", choices=("linux", "macos"), required=True)
    ap.add_argument("--ci", required=True)
    ap.add_argument("--play", required=True)
    ap.add_argument("--ours")
    ap.add_argument("--out", required=True)
    ap.add_argument("--addon", action="append", default=[])
    ap.add_argument("--no-addon-paks", action="store_true")
    ap.add_argument("--readme")
    a = ap.parse_args()
    if os.path.exists(a.out):
        sys.exit(a.out + " already exists (nothing is ever overwritten)")
    addons = listed_addons(a.play, a.addon)
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(a.out))) as tmp:
        empty = os.path.join(tmp, "empty.bin")
        open(empty, "wb").close()
        addon_paks = []
        for f in ([] if a.no_addon_paks else addons):
            p = os.path.join(tmp, "MultiverseRevival.%s.pak" % f.rstrip("/").split("/")[-1])
            pack(empty, a.play, None, p, only=f)
            addon_paks.append(p)
        if a.kind == "linux":
            with tarfile.open(a.ci) as t:
                t.extract("MultiverseRevival", tmp, filter="data")
            one = os.path.join(tmp, "one")
            pack(os.path.join(tmp, "MultiverseRevival"), a.play, a.ours, one, exclude=addons)
            with tarfile.open(a.out, "w:gz") as t:
                ti = t.gettarinfo(one, "MultiverseRevival/MultiverseRevival")
                ti.mode = 0o755
                with open(one, "rb") as f:
                    t.addfile(ti, f)
                for p in addon_paks + ([a.readme] if a.readme else []):
                    t.add(p, "MultiverseRevival/" + os.path.basename(p))
        else:
            main_pak = os.path.join(tmp, "MultiverseRevival.pak")
            pack(empty, a.play, a.ours, main_pak, exclude=addons)
            with zipfile.ZipFile(a.ci) as src, zipfile.ZipFile(a.out, "w") as dst:
                for info in src.infolist():  # copied entry by entry: keeps the program's exec bit
                    dst.writestr(info, src.read(info), compress_type=zipfile.ZIP_DEFLATED)
                for p in [main_pak] + addon_paks:
                    dst.write(p, "MultiverseRevival.app/Contents/Resources/" + os.path.basename(p), zipfile.ZIP_STORED)
                if a.readme:
                    dst.write(a.readme, "README.txt", zipfile.ZIP_DEFLATED)
    print("%s: %s (%d MB)" % (a.kind, a.out, os.path.getsize(a.out) // (1 << 20)))


if __name__ == "__main__":
    main()
