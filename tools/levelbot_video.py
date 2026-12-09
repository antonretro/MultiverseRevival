"""Record a video of Multiverse Revival's level bot playing a level ("/level bot this level").

Runs the newest build hidden with --editor-level <level> --bot-watch --record <mp4> --bot-result <txt>, waits for it, and prints
the bot's verdict and the MP4 path. Only kills the game process it started itself.

Usage:
  python -I tools/levelbot_video.py <level file or name> [--out DIR] [--exe PATH] [--timeout SEC]
         [--character Mario|Luigi|Toad|YellowToad] [--power 0-4] [--skill 0-2] [--effort 0-2] [--time 0-2]
         [--collect on|off] [--spin] [--pound] [--wall] [--no-goals] [--list]

A level name is searched (case-insensitive substring of the file name) in the built-in levels (Data/*/Resources/Map), the
Discord archive (E:/mvr_tmp/parity/levels/discord, .../downloaded, .../builtin) and My Levels. Bot settings, when given, go into a
copy of the level (Design.Bot), never into the original file. Output: E:/mvr_tmp/levelbot/<level>.mp4 (1280x720, 60 fps, game
sound when the mixer opened).
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys
import time

GAME = os.path.join(os.environ.get("USERPROFILE", r"C:\Users\Anthony"), "Downloads", "Multiverse Revival")
DISCORD = [r"E:\mvr_tmp\parity\levels\discord", r"E:\mvr_tmp\parity\levels\downloaded", r"E:\mvr_tmp\parity\levels\builtin"]
OUT = r"E:\mvr_tmp\levelbot"
BJSON = b"Neoarc's bJson v0.1|"
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def data_dirs():
    out = []
    lst = os.path.join(GAME, "data_folders.txt")
    if os.path.isfile(lst):
        for line in open(lst, encoding="utf-8-sig"):
            line = line.strip()
            if line and not line.startswith("#"):
                p = os.path.join(GAME, line)
                if os.path.isdir(p):
                    out.append(p)
    if not out:
        out = [p for p in glob.glob(os.path.join(GAME, "Data", "*")) if os.path.isdir(p)]
    ours = os.path.join(GAME, "Ours")
    if os.path.isdir(ours):
        out.append(ours)
    return out


def level_files():
    roots = [os.path.join(d, "Resources", "Map") for d in data_dirs()] + DISCORD + [os.path.join(GAME, "MyLevels")]
    files = []
    for r in roots:
        for ext in ("*.sfmb_map", "*.map"):
            files += glob.glob(os.path.join(r, "**", ext), recursive=True)
    return files


def find_level(name):
    if os.path.isfile(name):
        return os.path.abspath(name)
    key = name.lower().replace(" ", "")
    hits = []
    for f in level_files():
        base = os.path.splitext(os.path.basename(f))[0]
        rel = os.path.relpath(f, os.path.dirname(os.path.dirname(f))).lower()
        s = base.lower().replace(" ", "")
        if key == s:
            return f
        if key in s or key in rel.replace(" ", ""):
            hits.append(f)
    if not hits:
        sys.exit("No level matches %r (searched built-in levels, the Discord archive and My Levels)." % name)
    hits.sort(key=lambda f: (len(os.path.basename(f)), f))
    if len(hits) > 1:
        print("Several levels match; using the first:", file=sys.stderr)
        for h in hits[:8]:
            print("  " + h, file=sys.stderr)
    return hits[0]


def newest_exe():
    """The newest MultiverseRevival.exe that knows --bot-watch / --record / --bot-result (worktree builds, the repo build)."""
    cands = glob.glob(r"E:\mvr_c\*\build\MultiverseRevival.exe") + [os.path.join(REPO, "build", "MultiverseRevival.exe")]
    good = []
    for c in cands:
        try:
            with open(c, "rb") as f:
                blob = f.read()
            if b"--bot-result" in blob and b"--record" in blob:
                good.append((os.path.getmtime(c), c))
        except OSError:
            pass
    if not good:
        sys.exit("No build with --bot-watch / --record / --bot-result found (build claude/b6-levelbot or newer).")
    return max(good)[1]


def load_level(path):
    data = open(path, "rb").read()
    if data.startswith(BJSON):
        import msgpack
        return msgpack.unpackb(data[len(BJSON):], raw=False, strict_map_key=False), True
    return json.loads(data.decode("utf-8-sig")), False


def save_level(obj, path, bjson):
    if bjson:
        import msgpack
        open(path, "wb").write(BJSON + msgpack.packb(obj, use_bin_type=True, use_single_float=False))
    else:
        open(path, "w", encoding="utf-8").write(json.dumps(obj, indent=3, ensure_ascii=False))


def spawn_hidden(cmdline, cwd, env):
    """CreateProcess with the window hidden (SW_HIDE); returns the Popen."""
    si = subprocess.STARTUPINFO()
    si.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    si.wShowWindow = 0
    return subprocess.Popen(cmdline, cwd=cwd, env=env, startupinfo=si, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    ap = argparse.ArgumentParser(description="Record the level bot playing a level.")
    ap.add_argument("level", nargs="?")
    ap.add_argument("--out", default=OUT)
    ap.add_argument("--exe")
    ap.add_argument("--timeout", type=int, default=1500, help="seconds (default 25 min: 3 tries of up to 5 min each plus encoding)")
    ap.add_argument("--character")
    ap.add_argument("--power", type=int)
    ap.add_argument("--skill", type=int)
    ap.add_argument("--effort", type=int)
    ap.add_argument("--time", type=int, help="0 = 1 min, 1 = 2 min, 2 = 5 min a try")
    ap.add_argument("--collect", choices=["on", "off"])
    ap.add_argument("--spin", action="store_true")
    ap.add_argument("--pound", action="store_true")
    ap.add_argument("--wall", action="store_true")
    ap.add_argument("--no-goals", action="store_true")
    ap.add_argument("--list", action="store_true", help="list matching levels and stop")
    a = ap.parse_args()
    if not a.level:
        ap.error("give a level file or name")
    if a.list:
        key = a.level.lower()
        for f in level_files():
            if key in os.path.basename(f).lower():
                print(f)
        return
    level = find_level(a.level)
    exe = a.exe or newest_exe()
    os.makedirs(a.out, exist_ok=True)
    work = os.path.join(a.out, "work")
    os.makedirs(work, exist_ok=True)
    stem = re.sub(r"^\d{6,}__", "", os.path.splitext(os.path.basename(level))[0])  # Discord files: <id>__<name>
    safe = re.sub(r"[^A-Za-z0-9 _.-]", "_", stem).strip() or "level"
    mp4 = os.path.join(a.out, safe + ".mp4")
    result = os.path.join(work, safe + ".result.txt")
    # settings into a copy (Design.Bot), the original untouched
    bot = {}
    if a.character: bot["Character"] = a.character
    if a.power is not None: bot["Power"] = a.power
    if a.skill is not None: bot["Skill"] = a.skill
    if a.effort is not None: bot["Effort"] = a.effort
    if a.time is not None: bot["Time"] = a.time
    if a.collect: bot["CollectWatch"] = a.collect == "on"
    if a.spin: bot["Spin"] = True
    if a.pound: bot["Pound"] = True
    if a.wall: bot["Wall"] = True
    if a.no_goals: bot["Goals"] = False
    play = level
    if bot:
        obj, bj = load_level(level)
        d = obj.setdefault("Design", {})
        if not isinstance(d, dict):
            d = obj["Design"] = {}
        d.setdefault("Camera", {"X": 0.0, "Y": 0.0})
        b = d.setdefault("Bot", {})
        b.update(bot)
        play = os.path.join(work, safe + os.path.splitext(level)[1])
        save_level(obj, play, bj)
    for f in (mp4, result):
        if os.path.exists(f):
            os.remove(f)
    env = dict(os.environ)
    env["SDL_AUDIODRIVER"] = "dummy"  # no sound out of the speakers; the mixer still runs and the recorder keeps its output
    env["TEMP"] = env["TMP"] = r"E:\mvr_tmp"
    cmd = [exe] + data_dirs() + ["--size", "1280x720", "--editor-level", play, "--bot-watch", "--record", mp4, "--bot-result", result]
    t0 = time.time()
    print("Level:  " + level)
    print("Build:  " + exe)
    p = spawn_hidden(cmd, os.path.dirname(exe), env)
    killed = False
    try:
        p.wait(timeout=a.timeout)
    except subprocess.TimeoutExpired:
        p.kill()  # only the process this script started
        p.wait()
        killed = True
        print("Timed out after %d s; stopped the bot's game." % a.timeout)
    partial = mp4 + ".video.mp4"
    if killed or p.returncode != 0:
        # the game did not get to join video + sound: its encoder finishes the video part once its input closes; keep that
        last = -1
        for _ in range(20):  # up to 10 s for the file to stop growing
            size = os.path.getsize(partial) if os.path.exists(partial) else -1
            if size == last:
                break
            last = size
            time.sleep(0.5)
        if not os.path.exists(mp4) and os.path.exists(partial):
            r = subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", partial, "-c", "copy", mp4], capture_output=True)
            if r.returncode == 0:
                os.remove(partial)
                print("The game stopped early (exit %s): kept the video so far, without sound." % p.returncode)
            else:
                print("The game stopped early (exit %s); the part video %s could not be read." % (p.returncode, partial))
    else:
        # the recorder joins video + sound at exit: wait for the file to settle
        for _ in range(120):
            if os.path.exists(mp4) and not os.path.exists(partial):
                break
            time.sleep(0.5)
    verdict = {}
    if os.path.exists(result):
        for line in open(result, encoding="utf-8", errors="replace"):
            if "=" in line:
                k, v = line.rstrip("\n").split("=", 1)
                verdict[k] = v
    dur = ""
    if os.path.exists(mp4):
        try:
            dur = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", mp4],
                                 capture_output=True, text=True).stdout.strip()
            streams = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_type", "-of", "csv=p=0", mp4],
                                     capture_output=True, text=True).stdout.split()
        except OSError:
            streams = []
    print("Verdict: %s" % (verdict.get("text") or verdict.get("verdict") or "unknown (no result file)"))
    print("Result:  %s" % verdict.get("verdict", "unknown"))
    if os.path.exists(mp4):
        print("Video:   %s (%s s, %s)" % (mp4, dur and "%.1f" % float(dur), "with sound" if "audio" in streams else "silent"))
    else:
        print("Video:   none was written")
    print("Took %d s" % (time.time() - t0))
    return 0 if verdict.get("verdict") == "cleared" else 1


if __name__ == "__main__":
    sys.exit(main())
