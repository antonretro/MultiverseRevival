#!/usr/bin/env python3
"""Local asset labeler for the Multiverse Revival style builder.

Serves a small web app that shows the loose SML1 texture strips and sounds and
lets the owner label them. Answers are written to labels.json next to this file.

Usage:
    python server.py
    python server.py --textures "C:\path\to\textures" --sounds "C:\path\to\Sounds"

No third-party web framework is used. Pillow is only needed for contact sheets
and for reading image sizes; if it is missing the app still lists the files.
"""

from __future__ import annotations

import argparse
import io
import json
import mimetypes
import os
import re
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlparse

try:
    from PIL import Image, ImageDraw
except Exception:  # pragma: no cover - only hit on a very bare Python
    Image = None
    ImageDraw = None

ROOT = Path(__file__).resolve().parent
LABELS_FILE = ROOT / "labels.json"
THUMB_DIR = ROOT / ".thumbs"

DEFAULT_TEXTURES = Path(os.environ.get("LOCALAPPDATA", "")) / "Temp" / "sml-pack" / "textures"
DEFAULT_SOUNDS = (
    Path(os.environ.get("LOCALAPPDATA", ""))
    / "Temp"
    / "sml-pack"
    / "style"
    / "SML1 Style"
    / "Sounds"
)

TEXTURE_EXT = {".png"}
SOUND_EXT = {".ogg", ".wav", ".mp3"}

_save_lock = threading.Lock()
_manifest_cache: dict | None = None
_sheet_cache: dict[tuple, bytes] = {}


def _frame_info(path: Path) -> tuple[int, int, int, int]:
    """Return (frames, frame_width, frame_height, image_width)."""
    width = height = 0
    if Image is not None:
        try:
            with Image.open(path) as im:
                width, height = im.size
        except Exception:
            pass
    match = re.search(r"_Strip(\d+)\.png$", path.name, re.IGNORECASE)
    if match and width and height:
        count = int(match.group(1))
        if count > 0 and width % count == 0:
            return count, width // count, height, width
    return 1, width, height, width


def _safe_name(name: str) -> bool:
    return bool(name) and Path(name).name == name and not name.startswith(".")


def _list_dir(folder: Path, extensions: set[str]) -> list[Path]:
    if not folder.is_dir():
        return []
    return sorted(
        (p for p in folder.iterdir() if p.is_file() and p.suffix.lower() in extensions),
        key=lambda p: p.name.lower(),
    )


def build_manifest(textures_dir: Path, sounds_dir: Path) -> dict:
    textures = []
    for path in _list_dir(textures_dir, TEXTURE_EXT):
        frames, fw, fh, width = _frame_info(path)
        textures.append(
            {
                "name": path.name,
                "frames": frames,
                "fw": fw,
                "fh": fh,
                "w": width,
                "h": fh,
                "kind": "background" if path.name.lower().startswith("bg_") else "sprite",
            }
        )

    sounds = []
    for path in _list_dir(sounds_dir, SOUND_EXT):
        sounds.append({"name": path.name, "ext": path.suffix.lower().lstrip(".")})

    return {
        "textures": textures,
        "sounds": sounds,
        "texturesDir": str(textures_dir),
        "soundsDir": str(sounds_dir),
        "hasPillow": Image is not None,
    }


def _contact_sheet(path: Path, cols: int, scale: int, max_frames: int) -> bytes:
    """Render a labelled contact sheet for a strip (or return the PNG itself)."""
    cache_key = (path.name, path.stat().st_mtime_ns, cols, scale, max_frames)
    if cache_key in _sheet_cache:
        return _sheet_cache[cache_key]

    if Image is None:
        return path.read_bytes()

    with Image.open(path) as im:
        im = im.convert("RGBA")
        width, height = im.size
        frames, fw, fh, _ = _frame_info(path)
        if frames <= 1:
            out = im
        else:
            shown = min(frames, max(1, max_frames))
            indices = sorted(
                {
                    round(i * (frames - 1) / max(1, shown - 1))
                    for i in range(shown)
                }
            )
            cols = max(1, min(cols, len(indices)))
            rows = (len(indices) + cols - 1) // cols
            cells = 4
            label_h = 12
            cell_w = fw * scale + cells * 2
            cell_h = fh * scale + label_h + cells * 2
            out = Image.new("RGBA", (cols * cell_w, rows * cell_h), (24, 24, 30, 255))
            draw = ImageDraw.Draw(out)
            for i, frame in enumerate(indices):
                x = (i % cols) * cell_w
                y = (i // cols) * cell_h
                draw.rectangle(
                    [x + 1, y + 1, x + cell_w - 2, y + cell_h - 2],
                    outline=(60, 60, 74, 255),
                )
                draw.text((x + cells, y + 1), str(frame), fill=(255, 230, 100, 255))
                tile = im.crop((frame * fw, 0, (frame + 1) * fw, fh))
                tile = tile.resize((fw * scale, fh * scale), Image.NEAREST)
                out.alpha_composite(tile, (x + cells, y + label_h))

        buffer = io.BytesIO()
        out.save(buffer, format="PNG")
        data = buffer.getvalue()
        _sheet_cache[cache_key] = data
        return data


class Handler(BaseHTTPRequestHandler):
    server_version = "MVRAssetLabeler/1.0"

    # --- helpers -----------------------------------------------------
    def _send(self, status: int, body: bytes, content_type: str) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _send_json(self, data, status: int = 200) -> None:
        body = json.dumps(data, ensure_ascii=False).encode("utf-8")
        self._send(status, body, "application/json; charset=utf-8")

    def _send_file(self, path: Path) -> None:
        if not path.is_file():
            self._send_json({"error": "not found"}, 404)
            return
        mime = mimetypes.guess_type(path.name)[0] or "application/octet-stream"
        self._send(200, path.read_bytes(), mime)

    def _read_json_body(self) -> dict | None:
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            return None
        if length <= 0 or length > 4 * 1024 * 1024:
            return None
        try:
            return json.loads(self.rfile.read(length).decode("utf-8"))
        except Exception:
            return None

    # --- routes ------------------------------------------------------
    def do_GET(self) -> None:  # noqa: N802
        parsed = urlparse(self.path)
        path = unquote(parsed.path)
        query = parse_qs(parsed.query)

        if path in ("/", "/index.html"):
            self._send_file(ROOT / "index.html")
            return
        if path in ("/app.js", "/style.css", "/questions.json"):
            self._send_file(ROOT / path.lstrip("/"))
            return
        if path == "/api/manifest":
            self._send_json(build_manifest(self.server.textures_dir, self.server.sounds_dir))
            return
        if path == "/api/labels":
            if LABELS_FILE.is_file():
                try:
                    self._send_json(json.loads(LABELS_FILE.read_text(encoding="utf-8")))
                except Exception:
                    self._send_json({"error": "labels.json is not valid JSON"}, 500)
            else:
                self._send_json({})
            return
        if path == "/api/config":
            self._send_json(
                {
                    "texturesDir": str(self.server.textures_dir),
                    "soundsDir": str(self.server.sounds_dir),
                    "hasPillow": Image is not None,
                }
            )
            return
        if path.startswith("/pack/"):
            name = path[len("/pack/") :]
            if not _safe_name(name):
                self._send_json({"error": "bad name"}, 400)
                return
            self._send_file(self.server.textures_dir / name)
            return
        if path.startswith("/sounds/"):
            name = path[len("/sounds/") :]
            if not _safe_name(name):
                self._send_json({"error": "bad name"}, 400)
                return
            self._send_file(self.server.sounds_dir / name)
            return
        if path.startswith("/sheet/"):
            name = path[len("/sheet/") :]
            if not _safe_name(name):
                self._send_json({"error": "bad name"}, 400)
                return
            target = self.server.textures_dir / name
            if not target.is_file():
                self._send_json({"error": "not found"}, 404)
                return
            try:
                cols = int(query.get("cols", ["10"])[0])
                scale = int(query.get("scale", ["3"])[0])
                max_frames = int(query.get("max", ["24"])[0])
            except ValueError:
                cols, scale, max_frames = 10, 3, 24
            cols = max(1, min(cols, 24))
            scale = max(1, min(scale, 8))
            max_frames = max(1, min(max_frames, 128))
            try:
                data = _contact_sheet(target, cols, scale, max_frames)
            except Exception as exc:  # pragma: no cover
                self._send_json({"error": f"sheet failed: {exc}"}, 500)
                return
            self._send(200, data, "image/png")
            return

        self._send_json({"error": "not found"}, 404)

    def do_POST(self) -> None:  # noqa: N802
        parsed = urlparse(self.path)
        if parsed.path != "/api/labels":
            self._send_json({"error": "not found"}, 404)
            return
        data = self._read_json_body()
        if data is None:
            self._send_json({"error": "expected a JSON object body under 4 MB"}, 400)
            return
        with _save_lock:
            tmp = LABELS_FILE.with_suffix(".json.tmp")
            tmp.write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
            tmp.replace(LABELS_FILE)
        self._send_json({"ok": True, "saved": str(LABELS_FILE)})

    def log_message(self, fmt: str, *args) -> None:  # noqa: A003
        # Keep the console clean; errors still print through handle_one_request.
        if str(args[1] if len(args) > 1 else "")[:1] in {"4", "5"}:
            sys.stderr.write("%s - %s\n" % (self.address_string(), fmt % args))


def main() -> int:
    parser = argparse.ArgumentParser(description="Label the SML1 sprite/sound pack.")
    parser.add_argument("--textures", type=Path, default=DEFAULT_TEXTURES)
    parser.add_argument("--sounds", type=Path, default=DEFAULT_SOUNDS)
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--host", default="127.0.0.1")
    args = parser.parse_args()

    if not args.textures.is_dir():
        print(f"Texture folder not found: {args.textures}", file=sys.stderr)
        print("Pass --textures with the folder that contains spr_*.png / bg_*.png.", file=sys.stderr)
        return 2
    if not args.sounds.is_dir():
        print(f"Warning: sound folder not found: {args.sounds}", file=sys.stderr)

    THUMB_DIR.mkdir(exist_ok=True)

    httpd = ThreadingHTTPServer((args.host, args.port), Handler)
    httpd.textures_dir = args.textures  # type: ignore[attr-defined]
    httpd.sounds_dir = args.sounds  # type: ignore[attr-defined]

    url = f"http://{args.host}:{args.port}/"
    print()
    print("  Multiverse Revival - SML1 asset labeler")
    print(f"  Sprites: {args.textures}")
    print(f"  Sounds:  {args.sounds}")
    print(f"  Labels:  {LABELS_FILE}")
    print()
    print(f"  Open:    {url}")
    print("  Stop:    Ctrl+C")
    print()
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")
    finally:
        httpd.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
