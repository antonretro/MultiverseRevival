"""Local web server for reviewing Episode 1 sound effects & voice clips.

Run:
    python sfx_review_server.py
    python sfx_review_server.py --port 8765 --no-browser
"""
import argparse
import json
import mimetypes
import os
import sys
import threading
import urllib.parse
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ANIM_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(ANIM_DIR, "..", ".."))
FEEDBACK_FILE = os.path.join(ANIM_DIR, "sfx_feedback.json")
HTML_FILE = os.path.join(ANIM_DIR, "sfx_review.html")

if ANIM_DIR not in sys.path:
    sys.path.insert(0, ANIM_DIR)

_DATA_CACHE = None
_FEEDBACK_LOCK = threading.Lock()


def _scene_for_time(t, markers):
    """Map a timestamp in seconds to a human-readable Episode 1 scene name."""
    ordered = [
        (0.0, "Cold Open (Hook)"),
        (markers.get("hook_end", 5.0), "Logo Sting"),
        (markers.get("logo_end", 7.6), "Scene 1: The Mystery Mushroom"),
        (markers.get("first_switch", 14.0), "Scene 1: HD Joke & Luigi Tries"),
        (markers.get("scene1_end", 24.5), "Scene 2: Gary the Goomba"),
        (markers.get("scene2_end", 42.0), "Scene 3: No Jumping & Loophole"),
        (markers.get("toad_jump", 56.0), "Scene 3: Toad Jumps in the Pit"),
        (markers.get("celebrate", 62.0), "Scene 4: Celebrate & Corporate"),
        (markers.get("chaos", 70.0), "Scene 5: Chaos & Combo"),
        (markers.get("wario", 88.0), "Scene 6: Wario & Waluigi"),
        (markers.get("home", 97.0), "Scene 7: Home Sweet 8-Bit & Ending"),
    ]
    label = ordered[0][1]
    for start_t, name in ordered:
        if t >= start_t - 0.05:
            label = name
    return label


def _rel_path(abs_path):
    try:
        return os.path.relpath(abs_path, REPO_ROOT).replace("\\", "/")
    except ValueError:
        return abs_path.replace("\\", "/")


def load_catalog():
    global _DATA_CACHE
    if _DATA_CACHE is not None:
        return _DATA_CACHE

    from episodes import ep01_every_jump

    ep, markers = ep01_every_jump.build(portrait=False)

    timeline = []
    seen_voice_keys = set()

    # 1. Bubble voices (character + dialogue text + resolved file)
    for idx, item in enumerate(ep.bubble_voices):
        t0, t1, path, actor, text = item[0], item[1], item[2], item[3], item[4]
        who = getattr(actor, "name", None) or getattr(actor, "id", "Unknown")
        # Extract character folder from voices/<Who>/<file>
        parts = path.replace("\\", "/").split("/")
        voice_who = parts[-2] if "voices" in parts and len(parts) >= 2 else who
        seen_voice_keys.add((round(t0, 2), os.path.normcase(os.path.abspath(path))))
        timeline.append({
            "id": f"ep01-bv-{idx}",
            "kind": "voice",
            "time": round(float(t0), 2),
            "endTime": round(float(t1), 2),
            "scene": _scene_for_time(t0, markers),
            "character": str(who).title(),
            "voiceBank": voice_who,
            "bubbleText": text,
            "fileName": os.path.basename(path),
            "relPath": _rel_path(path),
            "absPath": os.path.abspath(path),
            "exists": os.path.isfile(path),
        })

    # 2. All other sounds in ep.sounds (standalone voices + game SFX)
    for idx, item in enumerate(ep.sounds):
        t = float(item[0])
        path = item[1]
        vol = float(item[2]) if len(item) > 2 else 1.0
        norm = os.path.normcase(os.path.abspath(path))
        if (round(t, 2), norm) in seen_voice_keys:
            continue

        is_voice = os.path.sep + "voices" + os.path.sep in norm or "/voices/" in path.replace("\\", "/")
        parts = path.replace("\\", "/").split("/")
        if is_voice:
            voice_who = parts[-2] if len(parts) >= 2 else "Voice"
            timeline.append({
                "id": f"ep01-v-{idx}",
                "kind": "voice",
                "time": round(t, 2),
                "endTime": None,
                "scene": _scene_for_time(t, markers),
                "character": voice_who,
                "voiceBank": voice_who,
                "bubbleText": "(Standalone voice cue — no bubble)",
                "fileName": os.path.basename(path),
                "relPath": _rel_path(path),
                "absPath": os.path.abspath(path),
                "exists": os.path.isfile(path),
                "vol": round(vol, 2),
            })
        else:
            # Game SFX: figure out style/category from path
            style = parts[-3] if len(parts) >= 3 and parts[-2].lower() == "sound" else "Game SFX"
            timeline.append({
                "id": f"ep01-sfx-{idx}",
                "kind": "sfx",
                "time": round(t, 2),
                "endTime": None,
                "scene": _scene_for_time(t, markers),
                "character": style,
                "voiceBank": style,
                "bubbleText": os.path.splitext(os.path.basename(path))[0],
                "fileName": os.path.basename(path),
                "relPath": _rel_path(path),
                "absPath": os.path.abspath(path),
                "exists": os.path.isfile(path),
                "vol": round(vol, 2),
            })

    timeline.sort(key=lambda x: (x["time"], 0 if x["kind"] == "voice" else 1))

    # 3. Full voice library (art/sfx/voices/*/*)
    voices_root = os.path.join(ANIM_DIR, "art", "sfx", "voices")
    voice_library = []
    if os.path.isdir(voices_root):
        for who in sorted(os.listdir(voices_root)):
            who_dir = os.path.join(voices_root, who)
            if not os.path.isdir(who_dir):
                continue
            for fn in sorted(os.listdir(who_dir)):
                if fn.lower().endswith((".mp3", ".wav", ".ogg")):
                    fp = os.path.join(who_dir, fn)
                    used_count = sum(1 for item in timeline if os.path.normcase(item["absPath"]) == os.path.normcase(fp))
                    voice_library.append({
                        "id": f"lib-voice-{who}-{fn}",
                        "kind": "voice",
                        "character": who,
                        "fileName": fn,
                        "relPath": _rel_path(fp),
                        "absPath": os.path.abspath(fp),
                        "usedInEp1": used_count,
                    })

    # 4. Downloaded source sounds (art/source/sounds/*)
    source_root = os.path.join(ANIM_DIR, "art", "source", "sounds")
    source_library = []
    if os.path.isdir(source_root):
        for fn in sorted(os.listdir(source_root)):
            if fn.lower().endswith((".mp3", ".wav", ".ogg")):
                fp = os.path.join(source_root, fn)
                source_library.append({
                    "id": f"lib-src-{fn}",
                    "kind": "source",
                    "character": "Downloaded",
                    "fileName": fn,
                    "relPath": _rel_path(fp),
                    "absPath": os.path.abspath(fp),
                })

    _DATA_CACHE = {
        "episodeTitle": ep01_every_jump.TITLE,
        "timeline": timeline,
        "voiceLibrary": voice_library,
        "sourceLibrary": source_library,
    }
    return _DATA_CACHE


def read_feedback():
    with _FEEDBACK_LOCK:
        if not os.path.isfile(FEEDBACK_FILE):
            return {}
        try:
            with open(FEEDBACK_FILE, "r", encoding="utf-8") as f:
                return json.load(f)
        except Exception:
            return {}


def write_feedback(data):
    with _FEEDBACK_LOCK:
        with open(FEEDBACK_FILE, "w", encoding="utf-8") as f:
            json.dump(data, f, indent=2, ensure_ascii=False)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass  # Keep console clean

    def _send_json(self, obj, status=200):
        body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path in ("/", "/index.html"):
            with open(HTML_FILE, "rb") as f:
                body = f.read()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/data":
            self._send_json(load_catalog())
            return

        if parsed.path == "/api/feedback":
            self._send_json(read_feedback())
            return

        if parsed.path == "/audio":
            qs = urllib.parse.parse_qs(parsed.query)
            raw_path = qs.get("path", [""])[0]
            if not raw_path:
                self.send_error(400, "Missing path")
                return
            abs_path = os.path.abspath(raw_path)
            # Security: restrict to files inside MultiverseRevival repo
            if not os.path.normcase(abs_path).startswith(os.path.normcase(REPO_ROOT + os.sep)):
                self.send_error(403, "Forbidden")
                return
            if not os.path.isfile(abs_path):
                self.send_error(404, "Audio file not found")
                return
            ctype, _ = mimetypes.guess_type(abs_path)
            if not ctype:
                ctype = "audio/mpeg" if abs_path.lower().endswith(".mp3") else "audio/wav"
            with open(abs_path, "rb") as f:
                data = f.read()
            self.send_response(200)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Accept-Ranges", "bytes")
            self.end_headers()
            self.wfile.write(data)
            return

        self.send_error(404, "Not found")

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/api/feedback":
            length = int(self.headers.get("Content-Length", 0))
            raw = self.rfile.read(length)
            try:
                data = json.loads(raw.decode("utf-8"))
                write_feedback(data)
                self._send_json({"ok": True, "savedTo": FEEDBACK_FILE})
            except Exception as e:
                self._send_json({"ok": False, "error": str(e)}, status=400)
            return
        self.send_error(404, "Not found")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()

    # Pre-warm catalog
    load_catalog()

    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    url = f"http://127.0.0.1:{args.port}"
    print(f"SFX Reviewer running at {url}")
    print(f"Feedback auto-saves to: {FEEDBACK_FILE}")
    if not args.no_browser:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
