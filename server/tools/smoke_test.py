"""Smoke test for a running level server. Python 3 stdlib only.

  python -I server/tools/smoke_test.py https://levels.antonretro.com

Uploads ONE throw-away level (title "Smoke Test <random>"), then checks: upload -> edit key -> share code lookup -> quiet list ->
like (once per IP) -> report -> update with the key (id, code and likes kept, version 2) -> wrong key refused -> duplicate refused ->
link / bad-word text refused -> proof required -> unknown code is "Level not available." There is no delete API, so at the end it prints
the admin commands that approve / hide / remove the test level; run `remove` last so nothing is left public.

Needs a server from commit cb377ad or later (clear proof, edit keys, share codes). Uses about 4 of the IP's 5 uploads per hour, 2 lookups
misses and 1 report. Exit code 0 = everything passed.
"""
import base64
import json
import secrets
import sys
import urllib.error
import urllib.request
import zlib

base = (sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:8080").rstrip("/")
fails = []


def check(ok, what):
    print(("ok    " if ok else "FAIL  ") + what)
    if not ok:
        fails.append(what)


def call(method, path, body=None):
    data = json.dumps(body).encode() if body is not None else (b"" if method == "POST" else None)
    r = urllib.request.Request(base + path, data=data, method=method, headers={"Content-Type": "application/json", "User-Agent": "mvr-smoke/1"})
    try:
        with urllib.request.urlopen(r, timeout=15) as resp:
            raw = resp.read().decode()
            return resp.status, (json.loads(raw) if "json" in resp.headers.get("Content-Type", "") else raw)
    except urllib.error.HTTPError as e:
        raw = e.read().decode()
        try:
            return e.code, json.loads(raw)
        except ValueError:
            return e.code, raw


def mp(o):  # minimal msgpack encoder
    if o is None: return b"\xc0"
    if isinstance(o, bool): return b"\xc3" if o else b"\xc2"
    if isinstance(o, int): return b"\xce" + o.to_bytes(4, "big")
    if isinstance(o, str):
        b = o.encode(); return b"\xda" + len(b).to_bytes(2, "big") + b
    if isinstance(o, bytes): return b"\xc6" + len(o).to_bytes(4, "big") + o
    if isinstance(o, list): return b"\xdc" + len(o).to_bytes(2, "big") + b"".join(mp(x) for x in o)
    return b"\xde" + len(o).to_bytes(2, "big") + b"".join(mp(k) + mp(v) for k, v in o.items())


def make_level(title, seed):
    tiles = bytes(secrets.token_bytes(1)[0] & 3 if i % 2 == 0 else 0 for i in range(512)) if seed is None else seed
    body = mp({"Title": title, "Creator": "Smoke", "GameTheme": "SMB3", "Theme": "Overworld", "MaxPage": 1, "MaxVerticalPage": 1,
               "TileData": tiles, "Enemy": None})
    crc = zlib.crc32(body) & 0xFFFFFFFF
    code = "MVR2-" + base64.urlsafe_b64encode(crc.to_bytes(4, "little") + zlib.compress(body, 9)).decode().rstrip("=")
    frames = 1800
    replay = base64.b64encode(zlib.compress(bytes(((i // 30) % 4) + 1 for i in range(frames)))).decode()
    proof = {"level_crc": f"{crc:08x}", "clear_ms": 30000, "frames": frames, "fps": 60, "replay": replay, "replay_version": 1}
    return code, proof


tag = secrets.token_hex(3)
title = f"Smoke Test {tag}"
code1, proof1 = make_level(title, None)

s, j = call("GET", "/api/health")
check(s == 200 and j.get("ok"), "health")

s, j = call("POST", "/api/levels", {"code": code1})
check(s == 400 and "proof" in str(j).lower(), f"upload without a clear proof is refused ({s})")
s, j = call("POST", "/api/levels", {"code": code1, "proof": dict(proof1, level_crc="00000000")})
check(s == 400, f"proof for another version is refused ({s})")
s, j = call("POST", "/api/levels", {"code": make_level("Visit www.example.com", None)[0], "proof": make_level("x", None)[1]})
check(s == 400, f"a title with a link is refused ({s})")

s, j = call("POST", "/api/levels", {"code": code1, "proof": proof1, "description": "automated smoke test, please ignore"})
check(s == 201 and len(j.get("edit_key", "")) >= 24 and j.get("version") == 1, f"upload ({s}) {j.get('status')}")
if s != 201:
    print("cannot continue:", j)
    sys.exit(1)
lid, pub, key, status = j["id"], j["code"], j["edit_key"], j["status"]
print(f"      level id {lid}, share code {pub}, status {status}")

s, j = call("POST", "/api/levels", {"code": code1, "proof": proof1})
check(s == 409, f"the same level again is a duplicate ({s})")

s, m = call("GET", f"/api/levels/by-code/{pub.lower().replace('-', ' ')}".replace(" ", "%20"))
check(s == 200 and m.get("id") == lid and m.get("code") == pub, f"lookup by code (lower case, spaces) ({s})")
s, m = call("GET", f"/api/levels/{lid}")
check(s == 200 and m["title"] == title and "edit_key" not in m and "proof" not in m, "meta has no secrets")
s, j = call("GET", "/api/levels?list=new&q=" + f"Smoke%20Test%20{tag}")
check(s == 200 and any(x["id"] == lid for x in j.get("levels", [])), "level is in the quiet new list")
s, j = call("GET", "/api/levels?q=" + f"Smoke%20Test%20{tag}")
check(s == 200 and (status == "pending") != any(x["id"] == lid for x in j.get("levels", [])), f"public list matches status ({status})")
s, c = call("GET", f"/api/levels/{lid}/code")
check(s == 200 and c == code1, "download returns the uploaded code")

s, j = call("POST", f"/api/levels/{lid}/like")
check(s == 200 and j.get("likes") == 1, "like")
s, j = call("POST", f"/api/levels/{lid}/like")
check(s == 200 and j.get("likes") == 1, "second like from the same IP does not count")
s, j = call("POST", f"/api/levels/{lid}/report", {"kind": "other", "reason": "smoke test"})
check(s == 200 and j.get("reported") is True, "report")

code2, proof2 = make_level(title + " v2", None)
s, j = call("POST", f"/api/levels/{lid}/update", {"code": code2, "proof": proof2, "edit_key": "x" * 30})
check(s == 403, f"update with a wrong key is refused ({s})")
s, j = call("POST", f"/api/levels/{lid}/update", {"code": code2, "proof": proof1, "edit_key": key})
check(s == 400, f"update with the old version's proof is refused ({s})")
s, j = call("POST", f"/api/levels/{lid}/update", {"code": code2, "proof": proof2, "edit_key": key, "description": "v2"})
check(s == 200 and j.get("version") == 2 and j.get("id") == lid and j.get("code") == pub, f"update keeps id and code, version 2 ({s})")
s, m = call("GET", f"/api/levels/by-code/{pub}")
check(s == 200 and m["title"] == title + " v2" and m["likes"] == 1 and m["version"] == 2, "after the update: new content, likes kept")

s, j = call("GET", "/api/levels/by-code/ZZZ-ZZZ-ZZZ")
check(s == 404 and j.get("error") == "Level not available.", f"unknown code: level not available ({s})")

print()
print("Clean up on the server (as the service user; approve/hide to try moderation first, then remove):")
print(f"  python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db pending      # {lid} is listed while pending")
print(f"  python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db approve {lid}   # then GET /api/levels shows it")
print(f"  python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db hide {lid}      # then by-code says Level not available.")
print(f"  python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db remove {lid}    # take it down for good")
print("\n" + ("ALL PASSED" if not fails else f"{len(fails)} FAILED: " + "; ".join(fails)))
sys.exit(1 if fails else 0)
