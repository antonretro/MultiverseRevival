#!/usr/bin/env python3
"""Tiny local tile painter for the SML1 style.

The owner picks tiles from ``spr_SMB_ground_Strip95.png`` (and the block/pipe
strips), paints a small arrangement, and presses Save.  This server writes the
exact frame IDs to ``out/painter.json`` plus a composited PNG so the mapping can
be read without guessing.

Usage:
    python tools/tile_painter/server.py
    python tools/tile_painter/server.py --textures "C:\\...\\textures" --port 8766

Only binds 127.0.0.1.  Original art stays in the local pack; nothing is copied
into the repository.
"""

from __future__ import annotations

import argparse
import io
import json
import os
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

try:
    from PIL import Image, ImageDraw
except Exception:  # pragma: no cover
    Image = None
    ImageDraw = None

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "out"
DEFAULT_TEXTURES = Path(os.environ.get("LOCALAPPDATA", "")) / "Temp" / "sml-pack" / "textures"

# group id -> (file, frame width, frame height, title, optional labels)
GROUPS = {
    "ground": ("spr_SMB_ground_Strip95.png", 16, 16, "Ground"),
    "pipe": ("spr_SMB_pipes_Strip4.png", 32, 32, "Pipe (32x32)"),
    "pipeq": ("spr_SMB_pipes_Strip4.png", 16, 16, "Pipe pieces (16x16)"),
    "brick": ("spr_SMB_qblock_Strip6.png", 16, 16, "Brick"),
    "question": ("spr_SMB_block_Strip4.png", 16, 16, "Question block"),
    "used": ("spr_SMB_empty_block_Strip5.png", 16, 16, "Used block"),
    "hard": ("spr_SMB_block_rock_Strip6.png", 16, 16, "Hard / rock block"),
}

PIPEQ_LABELS = []
for frame in range(4):
    for tag in ("TL", "TR", "BL", "BR"):
        PIPEQ_LABELS.append(f"P{frame} {tag}")

_image_cache: dict[str, Image.Image] = {}
_tile_cache: dict[tuple[str, int], bytes] = {}
_lock = threading.Lock()


def textures_dir() -> Path:
    return Path(os.environ.get("SML1_TEXTURES", str(DEFAULT_TEXTURES)))


def load_strip(group: str) -> Image.Image:
    file, _, _, _ = GROUPS[group]
    key = str(textures_dir() / file)
    with _lock:
        if key not in _image_cache:
            _image_cache[key] = Image.open(key).convert("RGBA")
        return _image_cache[key]


def group_frames(group: str) -> int:
    file, fw, fh, _ = GROUPS[group]
    im = load_strip(group)
    if group == "pipeq":
        return (im.width // 32) * 4
    return im.width // fw


def crop_tile(group: str, index: int) -> Image.Image:
    file, fw, fh, _ = GROUPS[group]
    im = load_strip(group)
    if group == "pipeq":
        frame, q = divmod(index, 4)
        x = frame * 32 + (16 if q in (1, 3) else 0)
        y = 16 if q in (2, 3) else 0
        return im.crop((x, y, x + 16, y + 16))
    return im.crop((index * fw, 0, index * fw + fw, fh))


def palette_json() -> dict:
    groups = []
    for gid, (file, fw, fh, title) in GROUPS.items():
        n = group_frames(gid)
        item = {"id": gid, "title": title, "frames": n, "fw": fw, "fh": fh, "file": file}
        if gid == "pipeq":
            item["labels"] = PIPEQ_LABELS
        groups.append(item)
    return {"groups": groups}


def png_bytes(group: str, index: int) -> bytes:
    key = (group, index)
    with _lock:
        if key in _tile_cache:
            return _tile_cache[key]
    im = crop_tile(group, index)
    buf = io.BytesIO()
    im.save(buf, "PNG")
    data = buf.getvalue()
    with _lock:
        _tile_cache[key] = data
    return data


def composite(payload: dict) -> Image.Image:
    cols = int(payload.get("cols", 24))
    rows = int(payload.get("rows", 12))
    cells = payload.get("cells", [])
    out = Image.new("RGBA", (cols * 16, rows * 16), (0, 0, 0, 0))
    for i, cell in enumerate(cells[: cols * rows]):
        if not cell:
            continue
        try:
            group, idx = str(cell).split(":")
            idx = int(idx)
        except ValueError:
            continue
        if group not in GROUPS:
            continue
        im = crop_tile(group, idx)
        x = (i % cols) * 16
        y = (i // cols) * 16
        out.paste(im, (x, y), im)
    return out


class Handler(BaseHTTPRequestHandler):
    server_version = "SML1TilePainter/1.0"

    def log_message(self, fmt, *args):
        pass

    def _send(self, code: int, body: bytes, ctype: str) -> None:
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        parsed = urlparse(self.path)
        if parsed.path in ("/", "/index.html"):
            data = (ROOT / "index.html").read_bytes()
            self._send(200, data, "text/html; charset=utf-8")
            return
        if parsed.path == "/api/palette":
            self._send(200, json.dumps(palette_json()).encode(), "application/json")
            return
        if parsed.path == "/tile":
            q = parse_qs(parsed.query)
            group = (q.get("group") or [""])[0]
            try:
                index = int((q.get("i") or ["-1"])[0])
            except ValueError:
                index = -1
            if group not in GROUPS or index < 0 or index >= group_frames(group):
                self._send(404, b"no such tile", "text/plain")
                return
            self._send(200, png_bytes(group, index), "image/png")
            return
        self._send(404, b"not found", "text/plain")

    def do_POST(self):
        parsed = urlparse(self.path)
        if parsed.path != "/save":
            self._send(404, b"not found", "text/plain")
            return
        length = int(self.headers.get("Content-Length", "0"))
        raw = self.rfile.read(length)
        try:
            payload = json.loads(raw.decode("utf-8"))
        except Exception:
            self._send(400, b"bad json", "text/plain")
            return
        if Image is None:
            self._send(500, b"Pillow is not installed", "text/plain")
            return
        cols = int(payload.get("cols", 24))
        rows = int(payload.get("rows", 12))
        cells = payload.get("cells", [])
        OUT.mkdir(parents=True, exist_ok=True)
        (OUT / "painter.json").write_text(
            json.dumps({"cols": cols, "rows": rows, "cells": cells}, indent=2), encoding="utf-8"
        )
        img = composite(payload)
        img.save(OUT / "painter_1x.png")
        # 4x preview with a faint grid so the arrangement is easy to read.
        scale = 4
        big = img.resize((img.width * scale, img.height * scale), Image.NEAREST)
        draw = ImageDraw.Draw(big)
        for x in range(0, big.width + 1, 16 * scale):
            draw.line([(x, 0), (x, big.height)], fill=(0, 0, 0, 60))
        for y in range(0, big.height + 1, 16 * scale):
            draw.line([(0, y), (big.width, y)], fill=(0, 0, 0, 60))
        big.save(OUT / "painter.png")
        result = {
            "ok": True,
            "json": str(OUT / "painter.json"),
            "png": str(OUT / "painter.png"),
            "cols": cols,
            "rows": rows,
        }
        self._send(200, json.dumps(result).encode(), "application/json")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--textures", default=str(DEFAULT_TEXTURES))
    parser.add_argument("--port", type=int, default=8766)
    args = parser.parse_args()
    if not Path(args.textures).is_dir():
        raise SystemExit(f"textures folder not found: {args.textures}")
    os.environ["SML1_TEXTURES"] = args.textures
    if Image is None:
        raise SystemExit("Pillow is required: python -m pip install pillow")
    OUT.mkdir(parents=True, exist_ok=True)
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"Tile painter: http://127.0.0.1:{args.port}/")
    print(f"Textures:     {args.textures}")
    print(f"Output:       {OUT}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
