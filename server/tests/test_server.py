import base64
import json
import os
import re
import sqlite3
import struct
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from mvr_server import transfer, avatar as avatarmod, content, db as dbm, levelcode, proof as proofmod, thumb as thumbmod, version as versionmod  # noqa: E402
from mvr_server.app import Settings, make_server  # noqa: E402


# ---------- fixtures ----------
def mp(o):
    """Minimal msgpack encoder for test fixtures."""
    if o is None:
        return b"\xc0"
    if isinstance(o, bool):
        return b"\xc3" if o else b"\xc2"
    if isinstance(o, int):
        return b"\xce" + o.to_bytes(4, "big")
    if isinstance(o, str):
        b = o.encode()
        return b"\xda" + len(b).to_bytes(2, "big") + b
    if isinstance(o, bytes):
        return b"\xc6" + len(o).to_bytes(4, "big") + o
    if isinstance(o, list):
        return b"\xdc" + len(o).to_bytes(2, "big") + b"".join(mp(x) for x in o)
    return b"\xde" + len(o).to_bytes(2, "big") + b"".join(mp(k) + mp(v) for k, v in o.items())


TILES = bytes((i * 7) & 0xFF for i in range(512))  # one page: 16 x 16 tiles x 2 bytes


def level(**over):
    j = {"Title": "Test Level", "Creator": "Anton", "GameTheme": "SMB", "Theme": "Overworld", "MaxPage": 1,
         "MaxVerticalPage": 1, "TileData": TILES, "Enemy": None}
    j.update(over)
    return j


def code_of(j, version=2):
    if version == 1:  # MVR1: the tile data is the old base64(zlib) text, inside a whole .sfmb_map
        j = dict(j)
        td = j["TileData"]
        if isinstance(td, bytes):
            j["TileData"] = base64.b64encode(zlib.compress(td)).decode()
        body = b"Neoarc's bJson|" + mp(j)
    else:
        body = mp(j)
    payload = (zlib.crc32(body) & 0xFFFFFFFF).to_bytes(4, "little") + zlib.compress(body, 9)
    return f"MVR{version}-" + base64.urlsafe_b64encode(payload).decode().rstrip("=")


def make_code(version=2, **over):
    return code_of(level(**over), version)


def crc_of(code):
    p = code.split("-", 1)[1]
    return p and base64.urlsafe_b64decode(p + "=" * (-len(p) % 4))[:4][::-1].hex()


def make_proof(code, clear_ms=40000, fps=60, replay=True):
    frames = round(clear_ms * fps / 1000)
    pr = {"level_crc": crc_of(code), "clear_ms": clear_ms, "frames": frames, "fps": fps}
    if replay:
        raw = bytes(((i // 30) % 4) + 1 for i in range(frames))
        pr["replay"] = base64.b64encode(zlib.compress(raw)).decode()
        pr["replay_version"] = 1
    return pr


def png(w=104, h=60, color_type=2, depth=8, extra=(), crc_ok=True, trailing=b"", raw=None):
    """A real PNG for tests: flat colour, optional extra chunks."""
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color_type]
    row = 1 + (w * ch * depth + 7) // 8
    data = zlib.compress(raw if raw is not None else bytes(row * h))

    def chunk(kind, body):
        crc = zlib.crc32(kind + body) & 0xFFFFFFFF
        if not crc_ok:
            crc ^= 1
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", crc)

    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, depth, color_type, 0, 0, 0))
    for kind, body in extra:
        out += chunk(kind, body)
    return out + chunk(b"IDAT", data) + chunk(b"IEND", b"") + trailing


def png_b64(**kw):
    return base64.b64encode(png(**kw)).decode()


# ---------- level validation ----------
class CodeTests(unittest.TestCase):
    def test_ok_v1_and_v2_same_content(self):
        a, b = levelcode.parse(make_code(2)), levelcode.parse(make_code(1))
        self.assertEqual((a.title, a.creator, a.game_theme, a.theme), ("Test Level", "Anton", "SMB", "Overworld"))
        self.assertEqual(a.content_hash, b.content_hash)  # the same level in either code version is one level
        self.assertEqual((a.tiles_w, a.tiles_h), (16, 16))
        self.assertNotEqual(a.content_hash, levelcode.parse(make_code(2, Title="Other")).content_hash)

    def test_whitespace_ignored(self):
        c = make_code()
        self.assertEqual(levelcode.parse(c[:20] + "\n " + c[20:]).title, "Test Level")

    def test_bad(self):
        c = make_code()
        flipped = c[:-1] + ("A" if c[-1] != "A" else "B")
        bad_cases = ["", "hello", "MVR9-AAAA", "MVR2-" + c[5:-6], "MVR2-!!!!!!", flipped,
                     make_code(TileData=None), make_code(Title=5),
                     make_code(MaxPage=2),                       # grid says 2 pages, tiles are 1
                     make_code(MaxPage=0), make_code(MaxPage=True), make_code(MaxVerticalPage=9999),
                     make_code(TileData=b"\x01"),                # odd length
                     make_code(Enemy=[1] * 20001),               # too many objects
                     make_code(Enemy="x"),
                     make_code(SubStage=[level()] * 17),
                     make_code(SubStage=[level(SubStage=[level()])]),  # sub-stage of a sub-stage
                     make_code(SubStage=[level(TileData=b"\x01\x00")])]
        for bad in bad_cases:
            with self.assertRaises(levelcode.LevelCodeError, msg=str(bad)[:40]):
                levelcode.parse(bad)

    def test_old_forms_the_game_reads(self):
        # v7.8 / 2019 levels as the game's loader reads them (engine/assets/Level.cpp), one per kind the import refused:
        one_page = 16 * 16
        rle = "%dx0,%dx121" % (one_page - 16, 16)                       # 2019 run-length tiles
        v1 = base64.b64encode(zlib.compress(bytes([6] * one_page))).decode()  # Map v1.x: one byte per tile
        for over in (dict(SubStage=[level(TileData=rle)]),               # "tile data in sub-stage N not valid"
                     dict(SubStage=[level(MaxVerticalPage=None, MaxPage=1)]),  # page count missing: the game's default
                     dict(SubStage=[level(MaxPage=None, MaxVerticalPage=1, TileData=bytes(2 * 16 * one_page))]),
                     dict(SubStage=[level(TileData=v1)]),                 # "tile grid does not match the level size"
                     dict(Theme=3)):                                      # "Level field Theme is not text"
            levelcode.parse(make_code(**over))
        self.assertEqual(levelcode.parse(make_code(Theme=3)).theme, "Underwater")
        self.assertEqual(levelcode.parse(make_code(Theme=0, ThemeSet=5)).theme, "GhostHouse")
        with self.assertRaises(levelcode.LevelCodeError):  # still checked: the count must fill the level
            levelcode.parse(make_code(SubStage=[level(TileData="5x0,3x121")]))

    def test_substage_ok(self):
        self.assertEqual(levelcode.parse(make_code(SubStage=[level(Title="inner")])).title, "Test Level")

    def test_zip_bomb(self):
        body = zlib.compress(b"\0" * (20 << 20), 9)
        c = "MVR2-" + base64.urlsafe_b64encode((0).to_bytes(4, "little") + body).decode()
        with self.assertRaises(levelcode.LevelCodeError):
            levelcode.parse(c)

    def test_too_long(self):
        with self.assertRaises(levelcode.LevelCodeError):
            levelcode.parse("MVR2-" + "A" * (levelcode.MAX_CODE_CHARS + 1))


# ---------- text rules ----------
class ContentTests(unittest.TestCase):
    def setUp(self):
        self.f = content.Filter()

    def bad(self, text, maxlen=40):
        with self.assertRaises(content.TextError, msg=text):
            self.f.clean(text, "title", maxlen)

    def test_good(self):
        for t in ["Mario World", "Peacock Palace", "Grape Valley", "Bowser's Castle 2", "Café Koopa", ""]:
            self.f.clean(t, "title", 40)

    def test_links(self):
        for t in ["see www.evil.com", "http://x.y", "evil dot com", "discord.gg/abc", "go to bit.ly/x", "ab.io"]:
            self.bad(t)

    def test_words(self):
        for t in ["f.u.c.k", "Sh1t Castle", "FUCK", "f u c k", "Dick Tracy"]:
            self.bad(t)

    def test_length_and_control_chars(self):
        self.bad("x" * 41)
        self.assertEqual(self.f.clean("a\x00b\x07c‮", "t", 10), "abc")
        with self.assertRaises(content.TextError):
            self.f.clean("   ", "title", 10, allow_empty=False)
        with self.assertRaises(content.TextError):
            self.f.clean(5, "title", 10)


# ---------- clear proof ----------
class ProofTests(unittest.TestCase):
    def setUp(self):
        self.code = make_code()
        self.crc = crc_of(self.code)

    def test_ok(self):
        pr = proofmod.check(make_proof(self.code), self.crc)
        self.assertEqual((pr["clear_ms"], pr["verified"]), (40000, 0))
        self.assertIn("replay", pr)
        proofmod.check(make_proof(self.code, replay=False), self.crc)

    def test_bad(self):
        good = make_proof(self.code)
        cases = [None, {}, "x", dict(good, level_crc="00000000"), dict(good, clear_ms=0), dict(good, clear_ms=500),
                 dict(good, clear_ms=10 ** 9), dict(good, frames=good["frames"] + 600), dict(good, fps=5), dict(good, frames=True),
                 dict(good, clear_ms="40000"), dict(good, replay="@@@@"), dict(good, replay=base64.b64encode(zlib.compress(b"\x01" * 5)).decode()),
                 dict(good, replay=base64.b64encode(zlib.compress(bytes(good["frames"]))).decode())]  # all zero = no presses
        for c in cases:
            with self.assertRaises(proofmod.ProofError, msg=str(c)[:60]):
                proofmod.check(c, self.crc)


# ---------- share codes ----------
class CodeFormatTests(unittest.TestCase):
    def test_alphabet_and_uniqueness(self):
        s = dbm.Store()
        seen = {s._new_code() for _ in range(2000)}
        self.assertEqual(len(seen), 2000)
        for c in seen:
            self.assertEqual(len(c), 9)
            self.assertFalse(set(c) & set("01OIL"), c)

    def test_normalise(self):
        self.assertEqual(dbm.normalise_code("abc-def-ghj"), "ABCDEFGHJ")
        self.assertEqual(dbm.normalise_code(" abc def\tghj "), "ABCDEFGHJ")
        self.assertEqual(dbm.format_code("ABCDEFGHJ"), "ABC-DEF-GHJ")
        for bad in ["", "ABC-DEF-GH", "ABC-DEF-GHJK", "ABC-DEF-GH0", "ABC-DEF-GHI", None, 5, "x" * 99]:
            self.assertIsNone(dbm.normalise_code(bad), bad)


# ---------- the HTTP API ----------
class ApiCase(unittest.TestCase):
    settings = None  # subclasses / tests override

    def start(self, **kw):
        s = Settings(**kw)
        self.srv, self.store = make_server("127.0.0.1", 0, trust_proxy=True, settings=s)
        self.base = f"http://127.0.0.1:{self.srv.server_port}"
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def setUp(self):
        self.start()

    def tearDown(self):
        self.srv.shutdown()
        self.srv.server_close()

    def req(self, method, path, body=None, ip="10.0.0.1", ctype="application/json", device_key=None):
        data = json.dumps(body).encode() if isinstance(body, (dict, list)) else body
        headers = {"Content-Type": ctype, "X-Forwarded-For": ip}
        if device_key:
            headers["X-Device-Key"] = device_key
        r = urllib.request.Request(self.base + path, data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(r) as resp:
                if resp.headers.get("Content-Type", "").startswith("image/"):
                    return resp.status, resp.read(), resp.headers
                raw = resp.read().decode()
                return resp.status, (json.loads(raw) if "json" in resp.headers.get("Content-Type", "") and raw else raw), resp.headers
        except urllib.error.HTTPError as e:
            raw = e.read().decode()
            try:
                return e.code, json.loads(raw), e.headers
            except ValueError:
                return e.code, raw, e.headers

    def upload(self, title="Test Level", ip="10.0.0.1", desc="", **over):
        code = make_code(Title=title, **over)
        body = {"code": code, "proof": make_proof(code)}
        if desc:
            body["description"] = desc
        s, j, _ = self.req("POST", "/api/levels", body, ip)
        return s, j, code


class UploadTests(ApiCase):
    def test_default_upload_is_public_at_once(self):
        # Beta 5 (Anthony): no waiting step by default; the clear proof, filters, reports and admin.py protect the list.
        s, j, code = self.upload("Straight in")
        self.assertEqual(s, 201, j)
        self.assertEqual(j["status"], "approved")
        self.assertEqual([x["title"] for x in self.req("GET", "/api/levels")[1]["levels"]], ["Straight in"])

    def test_flow_quiet_list_then_approve(self):
        self.srv.shutdown()
        self.srv.server_close()
        self.start(auto_approve=False)  # run.py --moderate
        s, j, code = self.upload("Flow", desc="my first level")
        self.assertEqual(s, 201, j)
        self.assertRegex(j["code"], r"^[2-9A-HJKMNP-Z]{3}-[2-9A-HJKMNP-Z]{3}-[2-9A-HJKMNP-Z]{3}$")
        self.assertTrue(len(j["edit_key"]) >= 24)
        self.assertEqual((j["status"], j["version"]), ("pending", 1))
        lid = j["id"]
        # a new level waits in the quiet list: not in the public browse list, but in list=new and open by code
        self.assertEqual(self.req("GET", "/api/levels")[1]["levels"], [])
        quiet = self.req("GET", "/api/levels?list=new")[1]["levels"]
        self.assertEqual([x["title"] for x in quiet], ["Flow"])
        self.assertEqual(quiet[0]["description"], "my first level")
        self.assertNotIn("edit_key", json.dumps(quiet))
        self.assertNotIn("proof", json.dumps(quiet))
        for text in (j["code"], j["code"].lower(), j["code"].replace("-", ""), " " + j["code"].replace("-", " ") + " "):
            s, m, _ = self.req("GET", "/api/levels/by-code/" + urllib.request.quote(text))
            self.assertEqual((s, m["id"]), (200, lid), text)
        self.assertEqual(self.req("GET", "/levels/by-code/" + j["code"])[0], 200)  # also without /api
        self.assertEqual(self.req("GET", f"/api/levels/{lid}/code")[1], code)
        self.store.set_status(lid, dbm.APPROVED)
        self.assertEqual([x["id"] for x in self.req("GET", "/api/levels")[1]["levels"]], [lid])
        self.assertEqual(self.req("GET", "/api/levels?q=first")[1]["levels"][0]["id"], lid)  # description is searched

    def test_proof_required(self):
        code = make_code()
        for body in ({"code": code}, {"code": code, "proof": {}},
                     {"code": code, "proof": make_proof(make_code(Title="Different"))}):
            s, j, _ = self.req("POST", "/api/levels", body)
            self.assertEqual(s, 400, body)
            self.assertIn("proof", j["error"].lower())

    def test_invalid_code_and_body(self):
        self.assertEqual(self.req("POST", "/api/levels", {"code": "nope"})[0], 400)
        self.assertEqual(self.req("POST", "/api/levels", b"not json")[0], 400)
        self.assertEqual(self.req("POST", "/api/levels", {"code": 5})[0], 400)
        self.assertEqual(self.req("POST", "/api/levels", [1, 2])[0], 400)

    def test_duplicates_by_content_even_across_code_versions(self):
        a = make_code(2)
        s, j, _ = self.req("POST", "/api/levels", {"code": a, "proof": make_proof(a)})
        self.assertEqual(s, 201)
        s, j, _ = self.req("POST", "/api/levels", {"code": a, "proof": make_proof(a)}, ip="10.0.0.2")
        self.assertEqual(s, 409)
        b = make_code(1)  # the same level written as MVR1
        s, j, _ = self.req("POST", "/api/levels", {"code": b, "proof": make_proof(b)}, ip="10.0.0.3")
        self.assertEqual(s, 409)

    def test_text_rules(self):
        for kw in ({"title": "Visit www.evil.com"}, {"title": "Sh1t"}, {"title": "x" * 41}, {"desc": "y" * 201}, {"desc": "http://bad"},
                   {"desc": "you fuck"}):
            args = dict(kw)
            title = args.pop("title", "Okay")
            desc = args.pop("desc", "")
            s, j, _ = self.upload(title, desc=desc, **args)
            self.assertEqual(s, 400, kw)

    def test_creator_names_follow_the_name_rules(self):
        # Beta 5: a level file's Creator ("Nintendo" in a remake, a link, a slur, too long) is replaced by the uploader's player name,
        # or "Player"; the level itself still uploads.
        def up(title, creator, player=None):
            code = make_code(Title=title, Creator=creator)
            body = {"code": code, "proof": make_proof(code)}
            if player is not None:
                body["player_name"] = player
            s, j, _ = self.req("POST", "/api/levels", body, "10.0.0.%d" % (len(title) % 200 + 20))
            self.assertEqual(s, 201, (creator, j))
            return self.req("GET", f"/api/levels/{j['id']}")[1]["creator"]
        self.assertEqual(up("Kept", "Anton"), "Anton")
        self.assertEqual(up("Remake", "Nintendo", "Pixelcraftian"), "Pixelcraftian")
        self.assertEqual(up("Remake two", "N1nt3nd0 Co", "Pixelcraftian"), "Pixelcraftian")
        self.assertEqual(up("No name sent", "Nintendo"), "Player")
        self.assertEqual(up("Bad player", "neoarc", "admin"), "Player")
        self.assertEqual(up("Mod word", "Mod 7"), "Player")
        self.assertEqual(up("Model is fine", "Model Maker"), "Model Maker")
        self.assertEqual(up("Too long", "a" * 25, "Anton"), "Anton")
        self.assertEqual(up("Link", "evil.com", "Anton"), "Anton")
        self.assertEqual(up("Slur", "sh1t head", "Anton"), "Anton")

    def test_reserved_owner_only_for_its_uploader(self):
        # Anthony's player name is "AntonRetro" (an impersonation word): reserved to his install's uploader id, everyone else
        # who claims it gets their player name or "Player".
        from mvr_server import names
        anthony, other = "a" * 20 + "anthonyskey", "b" * 20 + "someoneelse"
        self.store.reserve_owner("AntonRetro", names.uploader_id(anthony), names.normalise("AntonRetro"))

        def up(title, creator, key, player=None):
            code = make_code(Title=title, Creator=creator)
            body = {"code": code, "proof": make_proof(code)}
            if player:
                body["player_name"] = player
            s, j, _ = self.req("POST", "/api/levels", body, "10.0.1.%d" % (len(title) + 1), device_key=key)
            self.assertEqual(s, 201, j)
            return self.req("GET", f"/api/levels/{j['id']}")[1]["creator"], j["id"]
        self.assertEqual(up("Mine", "AntonRetro", anthony)[0], "AntonRetro")
        self.assertEqual(up("Mine via name", "Nintendo", anthony, "AntonRetro")[0], "AntonRetro")
        self.assertEqual(up("Not his", "AntonRetro", other)[0], "Player")
        self.assertEqual(up("Not his either", "Anton Retro", other, "Pixel Fan")[0], "Pixel Fan")
        self.assertEqual(up("No key", "AntonRetro", None)[0], "Player")
        creator, lid = up("Kept id", "AntonRetro", anthony)
        self.assertEqual(self.store.admin_rows("l.id=?", (lid,))[0]["uploader_id"], names.uploader_id(anthony))
        self.assertTrue(names.check("AntonRetro", allow_impersonation=True)[0])   # admin.py set-creator rule
        self.assertFalse(names.check("Sh1t Head", allow_impersonation=True)[0])  # bad words still count
        self.assertTrue(self.store.set_creator(lid, "AntonRetro"))

    def test_banned_creator_and_ip(self):
        self.store.ban("creator", "Anton")
        self.assertEqual(self.upload("A")[0], 403)
        self.store.ban("creator", "Anton", on=False)
        self.store.ban("ip", "10.0.0.9")
        self.assertEqual(self.upload("B", ip="10.0.0.9")[0], 403)
        self.assertEqual(self.upload("C", ip="10.0.0.1")[0], 201)

    def test_cors(self):
        s, _, h = self.req("OPTIONS", "/api/levels")
        self.assertEqual((s, h["Access-Control-Allow-Origin"]), (204, "*"))

    def test_too_big_body(self):
        try:  # the server answers 413 without reading the body; on Windows the sender may see the closed socket first
            self.assertEqual(self.req("POST", "/api/levels", b"x" * ((3 << 20) + 10))[0], 413)
        except (ConnectionError, urllib.error.URLError):
            pass


class StagePackTests(ApiCase):
    """Beta 7 (Anthony, Dec 14): stage packs on the levels server, "Find a stage pack" in the game, players upload their own."""

    def test_upload_list_install(self):
        made = []
        for t in ("Pack One", "Pack Two"):
            s, j, _ = self.upload(t)
            self.assertEqual(s, 201, j)
            made.append({"code": j["code"], "edit_key": j["edit_key"], "id": j["id"]})
        body = {"name": "My Pack", "player_name": "Tester", "levels": [{"code": m["code"], "edit_key": m["edit_key"]} for m in made]}
        s, j, _ = self.req("POST", "/api/stagepacks", body)
        self.assertEqual((s, j["levels"]), (201, 2), j)
        self.assertEqual(j["status"], "approved")  # same rule as levels: the default server shows uploads at once
        packs = self.req("GET", "/api/stagepacks")[1]["stagepacks"]
        self.assertEqual([(p["name"], p["levels"], p["official"]) for p in packs], [("My Pack", 2, False)])
        s, one, _ = self.req("GET", f"/api/stagepacks/{j['id']}?install=1")
        self.assertEqual([x["title"] for x in one["stages"]], ["Pack One", "Pack Two"])  # play order
        self.assertEqual(self.req("GET", f"/api/stagepacks/{j['id']}")[1]["downloads"], 1)
        self.req("GET", f"/api/stagepacks/{j['id']}?install=1")  # the same IP again the same day: not counted twice
        self.assertEqual(self.req("GET", f"/api/stagepacks/{j['id']}")[1]["downloads"], 1)
        self.assertEqual(len(self.req("GET", "/api/stagepacks?limit=1&offset=1")[1]["stagepacks"]), 0)  # paged in SQL
        # a hidden level drops out of the pack; a pack with no public level is gone
        for m in made:
            self.store.set_status(m["id"], dbm.HIDDEN)
        self.assertEqual(self.req("GET", "/api/stagepacks")[1]["stagepacks"], [])
        self.assertEqual(self.req("GET", f"/api/stagepacks/{j['id']}")[0], 404)

    def test_only_your_own_levels_and_filtered_names(self):
        s, j, _ = self.upload("Mine")
        good = {"code": j["code"], "edit_key": j["edit_key"]}
        s, j2, _ = self.req("POST", "/api/stagepacks", {"name": "Stolen", "levels": [{"code": j["code"], "edit_key": "x" * 20}]})
        self.assertEqual(s, 403, j2)
        s, j2, _ = self.req("POST", "/api/stagepacks", {"name": "Twice", "levels": [good, good]})
        self.assertEqual(s, 400, j2)
        s, j2, _ = self.req("POST", "/api/stagepacks", {"name": "", "levels": [good]})
        self.assertEqual(s, 400, j2)
        s, j2, _ = self.req("POST", "/api/stagepacks", {"name": "ok", "levels": []})
        self.assertEqual(s, 400, j2)

    def test_moderated_server_holds_packs(self):
        self.srv.shutdown()
        self.srv.server_close()
        self.start(auto_approve=False)
        s, j, _ = self.upload("Held")
        self.store.set_status(j["id"], dbm.APPROVED)
        s, p, _ = self.req("POST", "/api/stagepacks", {"name": "Held Pack", "levels": [{"code": j["code"], "edit_key": j["edit_key"]}]})
        self.assertEqual((s, p["status"]), (201, "pending"))
        self.assertEqual(self.req("GET", "/api/stagepacks")[1]["stagepacks"], [])
        self.store.set_stagepack_status(p["id"], dbm.APPROVED)
        self.assertEqual(len(self.req("GET", "/api/stagepacks")[1]["stagepacks"]), 1)


class AutoApproveTests(ApiCase):
    def setUp(self):
        self.start(auto_approve=True)

    def test_goes_public_at_once(self):
        s, j, _ = self.upload("Open")
        self.assertEqual((s, j["status"]), (201, "approved"))
        self.assertEqual(len(self.req("GET", "/api/levels")[1]["levels"]), 1)


class UpdateTests(ApiCase):
    def setUp(self):
        self.start(auto_approve=False)
        s, j, self.code = self.upload("First")
        self.lid, self.key, self.pub = j["id"], j["edit_key"], j["code"]
        self.store.set_status(self.lid, dbm.APPROVED)

    def update(self, key=None, ip="10.0.0.1", **over):
        code = make_code(**over)
        return self.req("POST", f"/api/levels/{self.lid}/update",
                        {"code": code, "edit_key": key or self.key, "proof": make_proof(code, 30000), "description": "v2"}, ip), code

    def test_update_keeps_id_code_likes_and_bumps_version(self):
        self.req("POST", f"/api/levels/{self.lid}/like", ip="10.0.0.5")
        (s, j, _), new_code = self.update(Title="Second", Enemy=[1, 2])
        self.assertEqual(s, 200, j)
        self.assertEqual((j["id"], j["code"], j["version"]), (self.lid, self.pub, 2))
        m = self.req("GET", f"/api/levels/{self.lid}")[1]
        self.assertEqual((m["title"], m["likes"], m["version"], m["description"], m["code"]), ("Second", 1, 2, "v2", self.pub))
        self.assertGreaterEqual(m["updated"], m["created"])
        self.assertEqual(self.req("GET", f"/api/levels/{self.lid}/code")[1], new_code)
        self.assertEqual(self.req("GET", "/api/levels/by-code/" + self.pub)[1]["title"], "Second")
        # an update goes back to review (stops approve-then-swap); the code still works, the public list drops it
        self.assertEqual(j["status"], "pending")
        self.assertEqual(self.req("GET", "/api/levels")[1]["levels"], [])
        self.assertEqual([v["version"] for v in self.store.versions(self.lid)], [1, 2])

    def test_wrong_or_missing_key(self):
        for key in ("x" * 30, "short", "", None):
            code = make_code(Title="Hack")
            s, j, _ = self.req("POST", f"/api/levels/{self.lid}/update", {"code": code, "edit_key": key, "proof": make_proof(code)})
            self.assertEqual(s, 403, key)
        self.assertEqual(self.req("GET", f"/api/levels/{self.lid}")[1]["title"], "First")
        # another level's key does not work either
        s, j2, _ = self.upload("Other", ip="10.0.0.7")
        (s, j, _), _ = self.update(key=j2["edit_key"], Title="Steal")
        self.assertEqual(s, 403)

    def test_update_needs_fresh_proof_and_checks(self):
        code = make_code(Title="New")
        old_proof = make_proof(self.code)  # proof of the previous version
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/update", {"code": code, "edit_key": self.key, "proof": old_proof})[0], 400)
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/update", {"code": code, "edit_key": self.key})[0], 400)
        (s, j, _), _ = self.update(Title="Sh1t")
        self.assertEqual(s, 400)  # same text rules as an upload
        s, j, _ = self.req("POST", f"/api/levels/{self.lid}/update", {"code": self.code, "edit_key": self.key, "proof": make_proof(self.code)})
        self.assertEqual((s, j["error"]), (409, "Nothing changed since the last version."))

    def test_cannot_update_into_someone_elses_level(self):
        s, j2, other = self.upload("Mine", ip="10.0.0.7")
        code = other  # this exact level is already online as a different level
        s, j, _ = self.req("POST", f"/api/levels/{self.lid}/update", {"code": code, "edit_key": self.key, "proof": make_proof(code)})
        self.assertEqual(s, 409)

    def test_hidden_level_cannot_be_updated(self):
        self.store.set_status(self.lid, dbm.HIDDEN)
        (s, j, _), _ = self.update(Title="Fixed")
        self.assertEqual(s, 403)
        self.store.set_status(self.lid, dbm.REMOVED)
        (s, j, _), _ = self.update(Title="Fixed")
        self.assertEqual(s, 403)

    def test_update_obeys_upload_limits(self):
        self.srv.shutdown(); self.srv.server_close()
        self.start(uploads_per_hour=2)
        s, j, _ = self.upload("L1")
        self.lid, self.key = j["id"], j["edit_key"]
        (s, _, _), _ = self.update(Title="L1b")
        self.assertEqual(s, 200)
        (s, _, _), _ = self.update(Title="L1c")
        self.assertEqual(s, 429)

    def test_rollback(self):
        self.update(Title="Second")
        self.assertTrue(self.store.rollback(self.lid, 1))
        self.assertEqual(self.req("GET", f"/api/levels/{self.lid}/code")[1], self.code)
        self.assertEqual(self.store.status_of(self.lid), dbm.PENDING)
        self.assertEqual([v["version"] for v in self.store.versions(self.lid)], [1, 2, 3])
        self.assertFalse(self.store.rollback(self.lid, 99))


class ModerationTests(ApiCase):
    def setUp(self):
        self.start(hide_after=4, impossible_after=3)
        s, j, _ = self.upload("Target")
        self.lid, self.pub = j["id"], j["code"]
        self.store.set_status(self.lid, dbm.APPROVED)

    def report(self, ip, kind="other"):
        return self.req("POST", f"/api/levels/{self.lid}/report", {"kind": kind, "reason": "because"}, ip)

    def test_like_once_per_ip(self):
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/like", ip="1.1.1.1")[1]["likes"], 1)
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/like", ip="1.1.1.1")[1]["likes"], 1)
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/like", ip="1.1.1.2")[1]["likes"], 2)
        # a device key does not buy extra likes
        r = urllib.request.Request(self.base + f"/api/levels/{self.lid}/like", data=b"", method="POST",
                                   headers={"X-Device-Key": "k" * 20, "X-Forwarded-For": "1.1.1.1"})
        self.assertEqual(json.loads(urllib.request.urlopen(r).read())["likes"], 2)
        self.assertEqual(self.req("POST", "/api/levels/9999/like")[0], 404)

    def test_auto_hide_after_n_reports(self):
        for i in range(3):
            self.assertEqual(self.report(f"2.2.2.{i}")[1], {"reported": True})
        self.assertEqual(self.store.status_of(self.lid), dbm.APPROVED)
        self.report("2.2.2.1")  # the same reporter again does not count twice
        self.assertEqual(self.store.status_of(self.lid), dbm.APPROVED)
        self.report("2.2.2.9")
        self.assertEqual(self.store.status_of(self.lid), dbm.AUTO_HIDDEN)
        self.assertEqual(self.req("GET", f"/api/levels/{self.lid}")[1], {"error": "Level not available."})
        self.assertEqual(self.req("GET", "/api/levels/by-code/" + self.pub)[0], 404)
        self.assertEqual(self.req("GET", f"/api/levels/{self.lid}/code")[0], 404)
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/like", ip="3.3.3.3")[0], 404)
        self.assertEqual(self.req("GET", "/api/levels?list=new")[1]["levels"], [])
        rows = self.store.admin_rows("l.status=?", (dbm.AUTO_HIDDEN,))
        self.assertEqual((rows[0]["id"], rows[0]["reports"]), (self.lid, 4))

    def test_impossible_reports_hide_sooner(self):
        self.report("4.4.4.1", "impossible")
        self.report("4.4.4.2", "impossible")
        self.report("4.4.4.3", "other")
        self.assertEqual(self.store.status_of(self.lid), dbm.APPROVED)
        self.report("4.4.4.4", "impossible")
        self.assertEqual(self.store.status_of(self.lid), dbm.AUTO_HIDDEN)

    def test_approve_after_review_clears_reports(self):
        for i in range(4):
            self.report(f"5.5.5.{i}")
        self.assertEqual(self.store.status_of(self.lid), dbm.AUTO_HIDDEN)
        self.store.set_status(self.lid, dbm.APPROVED, clear_reports=True)
        self.assertEqual(self.req("GET", f"/api/levels/{self.lid}")[0], 200)
        self.report("5.5.5.0")
        self.assertEqual(self.store.status_of(self.lid), dbm.APPROVED)

    def test_report_validation(self):
        self.assertEqual(self.req("POST", f"/api/levels/{self.lid}/report", {"kind": "banana"})[0], 400)
        self.assertEqual(self.req("POST", "/api/levels/9999/report", {})[0], 404)

    def test_removed_and_hidden_are_not_available(self):
        for st in (dbm.HIDDEN, dbm.REMOVED):
            self.store.set_status(self.lid, st)
            self.assertEqual(self.req("GET", f"/api/levels/{self.lid}")[0], 404)
            self.assertEqual(self.req("GET", "/api/levels/by-code/" + self.pub)[0], 404)
            self.assertEqual(self.req("GET", "/api/levels")[1]["levels"], [])


class RateLimitTests(ApiCase):
    def test_upload_per_hour_and_day(self):
        self.srv.shutdown(); self.srv.server_close()
        self.start(uploads_per_hour=2, uploads_per_day=3, attempts_per_hour=100)
        self.assertEqual(self.upload("A1")[0], 201)
        self.assertEqual(self.upload("A2")[0], 201)
        s, j, _ = self.upload("A3")
        self.assertEqual(s, 429)
        self.assertEqual(self.upload("B1", ip="10.9.9.9")[0], 201)  # other IPs are unaffected

    def test_attempts_limit_even_when_rejected(self):
        self.srv.shutdown(); self.srv.server_close()
        self.start(attempts_per_hour=3)
        for _ in range(3):
            self.assertEqual(self.req("POST", "/api/levels", {"code": "nope"})[0], 400)
        self.assertEqual(self.req("POST", "/api/levels", {"code": "nope"})[0], 429)

    def test_code_lookup_brute_force_guard(self):
        s, j, _ = self.upload("Findme")
        self.store.set_status(j["id"], dbm.APPROVED)
        for i in range(10):
            self.assertEqual(self.req("GET", "/api/levels/by-code/ABC-DEF-GH" + "JKMNPQRSTUVWXYZ23456789"[i], ip="7.7.7.7")[0], 404)
        # the 11th wrong guess is refused, and so is even a right one: the IP is cooling down
        self.assertEqual(self.req("GET", "/api/levels/by-code/ABC-DEF-GHJ", ip="7.7.7.7")[0], 429)
        self.assertEqual(self.req("GET", "/api/levels/by-code/" + j["code"], ip="7.7.7.7")[0], 429)
        self.assertEqual(self.req("GET", "/api/levels/by-code/" + j["code"], ip="7.7.7.8")[0], 200)  # others are fine

    def test_lookups_per_minute(self):
        self.srv.shutdown(); self.srv.server_close()
        self.start(lookups_per_minute=3)
        s, j, _ = self.upload("Findme")
        for _ in range(3):
            self.assertEqual(self.req("GET", "/api/levels/by-code/" + j["code"])[0], 200)
        self.assertEqual(self.req("GET", "/api/levels/by-code/" + j["code"])[0], 429)

    def test_bad_edit_keys_limit(self):
        self.srv.shutdown(); self.srv.server_close()
        self.start(bad_keys_per_hour=3)
        s, j, _ = self.upload("Mine")
        code = make_code(Title="Mine2")
        body = {"code": code, "edit_key": "w" * 30, "proof": make_proof(code)}
        for _ in range(3):
            self.assertEqual(self.req("POST", f"/api/levels/{j['id']}/update", body)[0], 403)
        body["edit_key"] = j["edit_key"]  # even the right key waits while the IP is cooling down
        self.assertEqual(self.req("POST", f"/api/levels/{j['id']}/update", body)[0], 429)


# ---------- preview pictures ----------
class ThumbValidationTests(unittest.TestCase):
    def test_good(self):
        for kw in ({}, {"w": 416, "h": 240}, {"w": 8, "h": 8}, {"color_type": 6}, {"color_type": 0, "depth": 1}, {"color_type": 3, "depth": 4}):
            self.assertTrue(thumbmod.check(png(**kw)), kw)
        self.assertTrue(thumbmod.check_b64(png_b64()))
        thumbmod.check(png(extra=[(b"gAMA", b"\x00\x00\xb1\x8f"), (b"pHYs", b"\x00" * 9)]))

    def test_bad(self):
        bad = [b"", b"hello", b"\x89PNG\r\n\x1a\n", png()[:-5], png(w=7), png(h=7), png(w=417), png(h=241), png(w=2000, h=2000),
               png(crc_ok=False), png(trailing=b"x"), png(extra=[(b"tEXt", b"Comment\x00hi")]), png(extra=[(b"eXIf", b"abc")]),
               png(extra=[(b"iCCP", b"abc")]), png(raw=b"\x00" * 10), png(raw=bytes(104 * 3 * 60 + 60 + 1)),  # wrong / too much pixel data
               b"\x89PNG\r\n\x1a\n" + b"\x00" * 5000, png(w=416, h=240, color_type=6, depth=16, raw=os.urandom(416 * 240 * 8 + 240))]
        for b in bad:
            with self.assertRaises(thumbmod.ThumbError, msg=repr(b[:20])):
                thumbmod.check(b)
        for t in ["!!!", 5, None, "A" * (thumbmod.MAX_B64_CHARS + 1)]:
            with self.assertRaises(thumbmod.ThumbError):
                thumbmod.check_b64(t)

    def test_size_limit(self):
        big = png(w=416, h=240, color_type=6, raw=os.urandom(416 * 240 * 4 + 240))  # incompressible: over 60 KB
        self.assertGreater(len(big), thumbmod.MAX_BYTES)
        with self.assertRaises(thumbmod.ThumbError):
            thumbmod.check(big)

    def test_decompression_bomb(self):
        bomb = png(w=104, h=60, raw=b"\x00" * (50 << 20))  # tiny file, huge inflate
        self.assertLess(len(bomb), thumbmod.MAX_BYTES)
        with self.assertRaises(thumbmod.ThumbError):
            thumbmod.check(bomb)


class ThumbApiTests(ApiCase):
    def up(self, title, thumb=None, **extra):
        code = make_code(Title=title)
        body = {"code": code, "proof": make_proof(code)}
        if thumb is not None:
            body["thumbnail"] = thumb
        body.update(extra)
        return self.req("POST", "/api/levels", body), code

    def test_upload_with_thumbnail_serves_it_and_flags_meta(self):
        (s, j, _), _ = self.up("Pic", png_b64())
        self.assertEqual(s, 201, j)
        lid = j["id"]
        s, body, h = self.req("GET", f"/api/levels/{lid}/thumb.png")
        self.assertEqual((s, h["Content-Type"].split(";")[0]), (200, "image/png"))
        self.assertEqual(h["X-Content-Type-Options"], "nosniff")
        self.assertTrue(self.req("GET", f"/api/levels/{lid}")[1]["has_thumb"])

    def test_without_thumbnail(self):
        (s, j, _), _ = self.up("NoPic")
        self.assertFalse(self.req("GET", f"/api/levels/{j['id']}")[1]["has_thumb"])
        self.assertEqual(self.req("GET", f"/api/levels/{j['id']}/thumb.png")[0], 404)

    def test_bad_thumbnails_are_refused_and_nothing_is_stored(self):
        for t in ["!!!", base64.b64encode(b"not a png").decode(), png_b64(w=999), png_b64(extra=[(b"tEXt", b"a\x00b")])]:
            (s, j, _), _ = self.up("Bad pic", t)
            self.assertEqual(s, 400, t[:30])
            self.assertIn("preview", j["error"].lower())
        self.assertEqual(self.req("GET", "/api/levels?list=new")[1]["levels"], [])

    def test_thumbnail_follows_level_visibility(self):
        (s, j, _), _ = self.up("Hide pic", png_b64())
        self.store.set_status(j["id"], dbm.HIDDEN)
        self.assertEqual(self.req("GET", f"/api/levels/{j['id']}/thumb.png")[0], 404)

    def test_update_replaces_or_clears_the_thumbnail(self):
        (s, j, _), _ = self.up("Upd pic", png_b64())
        lid, key = j["id"], j["edit_key"]
        self.store.set_status(lid, dbm.APPROVED)
        first = self.req("GET", f"/api/levels/{lid}/thumb.png")[1]
        code2 = make_code(Title="Upd pic 2")
        s, j2, _ = self.req("POST", f"/api/levels/{lid}/update", {"code": code2, "proof": make_proof(code2), "edit_key": key,
                                                                    "thumbnail": png_b64(w=52, h=30, color_type=6)})
        self.assertEqual(s, 200, j2)
        self.assertNotEqual(self.req("GET", f"/api/levels/{lid}/thumb.png")[1], first)
        code3 = make_code(Title="Upd pic 3")  # an update without a picture drops the stale one
        s, j3, _ = self.req("POST", f"/api/levels/{lid}/update", {"code": code3, "proof": make_proof(code3), "edit_key": key})
        self.assertEqual(s, 200, j3)
        self.assertEqual(self.req("GET", f"/api/levels/{lid}/thumb.png")[0], 404)
        self.assertFalse(self.req("GET", f"/api/levels/{lid}")[1]["has_thumb"])


# ---------- the creator icon ----------
def icon_data(fill=(200, 40, 40, 255), side=16):
    raw = bytes(fill) * (side * side)
    return base64.b64encode(zlib.compress(raw)).decode()


class AvatarTests(unittest.TestCase):
    def test_check(self):
        self.assertEqual(avatarmod.check(None, None), (None, 0))
        self.assertEqual(avatarmod.check("", 5), (None, 0))
        d = icon_data()
        self.assertEqual(avatarmod.check(d, 0xFFE04040), (d, 0xFFE04040))
        self.assertEqual(avatarmod.check(d, None), (d, 0))

    def test_check_bad(self):
        bad = [(icon_data(side=8), 0), (icon_data(side=32), 0), ("!!!", 0), (5, 0), ("A" * 5000, 0), (base64.b64encode(b"not zlib").decode(), 0),
               (icon_data(), -1), (icon_data(), 2 ** 32), (icon_data(), "red"), (icon_data(), True),
               (base64.b64encode(zlib.compress(bytes(1024)) + b"x").decode(), 0)]
        for data, bg in bad:
            with self.assertRaises(avatarmod.AvatarError, msg=str(data)[:20]):
                avatarmod.check(data, bg)

    def test_png_is_a_valid_16x16_image_and_blends_the_background(self):
        out = avatarmod.png(icon_data((255, 0, 0, 0)), 0xFF0000FF)  # fully transparent pixels over an opaque blue background
        self.assertEqual(thumbmod.check(out) if False else out[:8], b"\x89PNG\r\n\x1a\n")
        raw = zlib.decompress(out[out.index(b"IDAT") + 4:out.index(b"IEND") - 8])
        self.assertEqual(len(raw), 16 * (1 + 16 * 4))
        self.assertEqual(tuple(raw[1:5]), (0, 0, 255, 255))     # blue shows through
        solid = zlib.decompress(avatarmod.png(icon_data((10, 20, 30, 255)), 0xFF0000FF)[41:-12])
        self.assertEqual(tuple(solid[1:5]), (10, 20, 30, 255))  # an opaque pixel hides the background
        clear = zlib.decompress(avatarmod.png(icon_data((10, 20, 30, 0)), 0)[41:-12])
        self.assertEqual(clear[4], 0)                          # no background, transparent pixel stays transparent


class CreatorIconApiTests(ApiCase):
    def up(self, title, icon=None, bg=None, **extra):
        code = make_code(Title=title)
        body = {"code": code, "proof": make_proof(code)}
        if icon is not None:
            body["creator_icon"] = icon
        if bg is not None:
            body["creator_bg"] = bg
        body.update(extra)
        return self.req("POST", "/api/levels", body), code

    def test_upload_with_icon_serves_data_flag_and_png(self):
        d = icon_data()
        (s, j, _), _ = self.up("Iconic", d, 0xFF3050D0)
        self.assertEqual(s, 201, j)
        lid = j["id"]
        self.store.set_status(lid, dbm.APPROVED)
        m = self.req("GET", f"/api/levels/{lid}")[1]
        self.assertEqual((m["has_creator_icon"], m["creator_bg"], m["creator_icon"]), (True, 0xFF3050D0, d))
        lst = self.req("GET", "/api/levels")[1]["levels"][0]
        self.assertTrue(lst["has_creator_icon"])
        self.assertNotIn("creator_icon", lst)                       # the list stays small unless asked
        self.assertEqual(self.req("GET", "/api/levels?icons=1")[1]["levels"][0]["creator_icon"], d)
        self.assertEqual(self.req("GET", f"/api/levels/by-code/{j['code']}")[1]["creator_icon"], d)
        s, png, h = self.req("GET", f"/api/levels/{lid}/creator.png")
        self.assertEqual((s, h["Content-Type"].split(";")[0], png[:8]), (200, "image/png", b"\x89PNG\r\n\x1a\n"))

    def test_no_icon(self):
        (s, j, _), _ = self.up("Plain")
        m = self.req("GET", f"/api/levels/{j['id']}")[1]
        self.assertEqual((m["has_creator_icon"], m["creator_bg"], m["creator_icon"] if "creator_icon" in m else None), (False, 0, None))
        self.assertEqual(self.req("GET", f"/api/levels/{j['id']}/creator.png")[0], 404)

    def test_bad_icon_refuses_the_upload(self):
        for icon, bg in ((icon_data(side=8), 0), ("!!", 0), (icon_data(), -5)):
            (s, j, _), _ = self.up("Bad icon", icon, bg)
            self.assertEqual(s, 400, (icon[:10], bg))
            self.assertIn("icon", j["error"].lower())
        self.assertEqual(self.req("GET", "/api/levels?list=new")[1]["levels"], [])

    def test_hidden_level_hides_its_icon_and_update_keeps_or_replaces_it(self):
        d1, d2 = icon_data((1, 2, 3, 255)), icon_data((9, 8, 7, 255))
        (s, j, _), code = self.up("Keepme", d1, 0xFFE04040)
        lid, key = j["id"], j["edit_key"]
        code2 = make_code(Title="Keepme 2")
        s, _, _ = self.req("POST", f"/api/levels/{lid}/update", {"code": code2, "proof": make_proof(code2), "edit_key": key})
        self.assertEqual(s, 200)
        self.assertEqual(self.req("GET", f"/api/levels/{lid}")[1]["creator_icon"], d1)          # no icon sent: the old one stays
        code3 = make_code(Title="Keepme 3")
        self.req("POST", f"/api/levels/{lid}/update", {"code": code3, "proof": make_proof(code3), "edit_key": key, "creator_icon": d2, "creator_bg": 0})
        m = self.req("GET", f"/api/levels/{lid}")[1]
        self.assertEqual((m["creator_icon"], m["creator_bg"]), (d2, 0))
        self.store.set_status(lid, dbm.HIDDEN)
        self.assertEqual(self.req("GET", f"/api/levels/{lid}/creator.png")[0], 404)


# ---------- export / import between servers ----------
class TransferTests(ApiCase):
    def setUp(self):
        self.start(auto_approve=True)
        self.tmp = tempfile.mkdtemp()
        self.keys = {}
        for title in ("First", "Second", "Third"):
            code = make_code(Title=title)
            body = {"code": code, "proof": make_proof(code), "description": title + " desc"}
            if title == "First":
                body["thumbnail"] = png_b64()
                body["creator_icon"] = icon_data()
                body["creator_bg"] = 0xFFE04040
            s, j, _ = self.req("POST", "/api/levels", body, ip=f"10.1.0.{len(self.keys) + 1}")
            self.assertEqual(s, 201, j)
            self.keys[title] = j
        self.store.set_status(self.keys["Third"]["id"], dbm.HIDDEN)
        self.req("POST", f"/api/levels/{self.keys['First']['id']}/like", ip="2.2.2.2")

    def tearDown(self):
        super().tearDown()
        import shutil
        shutil.rmtree(self.tmp, ignore_errors=True)

    def target(self):
        return dbm.Store()

    def test_round_trip_keeps_what_players_see(self):
        path = os.path.join(self.tmp, "out.json")
        self.assertEqual(transfer.export_levels(self.store, path), 2)  # the hidden one stays home
        b = self.target()
        rep = transfer.import_levels(b, path)
        self.assertEqual((rep.imported, rep.duplicates, len(rep.rejected), rep.new_codes), (2, 0, 0, 0))
        got = {m["title"]: m for m in b.list()}
        self.assertEqual(set(got), {"First", "Second"})
        self.assertEqual(got["First"]["code"], self.keys["First"]["code"])           # the share code survives the move
        self.assertEqual((got["First"]["has_thumb"], got["First"]["has_creator_icon"], got["First"]["creator_bg"]), (True, True, 0xFFE04040))
        self.assertEqual(got["First"]["description"], "First desc")
        self.assertEqual(got["First"]["likes"], 0)                                   # stats stay behind by default
        self.assertEqual(b.meta_by_code(dbm.normalise_code(got["First"]["code"]))["creator_icon"], icon_data())
        self.assertIsNotNone(b.thumb(got["First"]["id"]))
        self.assertEqual(b.code(got["First"]["id"]), make_code(Title="First"))

    def test_importing_twice_skips_duplicates_and_stats_are_optional(self):
        path = os.path.join(self.tmp, "out.json.gz")
        transfer.export_levels(self.store, path)
        b = self.target()
        transfer.import_levels(b, path, keep_stats=True)
        self.assertEqual({m["title"]: m["likes"] for m in b.list()}["First"], 1)
        rep = transfer.import_levels(b, path)
        self.assertEqual((rep.imported, rep.duplicates), (0, 2))
        self.assertEqual(len(b.list()), 2)

    def test_taken_share_code_gets_a_new_one_and_pending_option(self):
        path = os.path.join(self.tmp, "out.json")
        transfer.export_levels(self.store, path)
        b = self.target()
        other = levelcode.parse(make_code(Title="Local"))
        taken = dbm.normalise_code(self.keys["First"]["code"])
        b.db.execute("INSERT INTO levels(public_code,content_hash,title,creator,status,created) VALUES(?,?,?,?,?,?)", (taken, "other", "Local", "x", "approved", 1.0))
        b.db.commit()
        rep = transfer.import_levels(b, path, status=dbm.PENDING)
        self.assertEqual((rep.imported, rep.new_codes), (2, 1))
        self.assertEqual({r["title"]: r["status"] for r in b.db.execute("SELECT title,status FROM levels WHERE title IN ('First','Second')")},
                         {"First": "pending", "Second": "pending"})
        self.assertNotEqual([r["public_code"] for r in b.db.execute("SELECT public_code FROM levels WHERE title='First'")][0], taken)

    def test_with_keys_lets_the_creator_keep_updating(self):
        path = os.path.join(self.tmp, "out.json")
        transfer.export_levels(self.store, path, with_keys=True)
        b = self.target()
        transfer.import_levels(b, path, with_keys=True)
        first = [m for m in b.list() if m["title"] == "First"][0]
        self.assertTrue(b.check_key(first["id"], self.keys["First"]["edit_key"]))       # the same secret key still opens it
        self.assertFalse(b.check_key(first["id"], "x" * 30))
        c = self.target()
        transfer.import_levels(c, path)  # exported with keys but imported without them: nobody owns the levels
        self.assertFalse(c.check_key([m for m in c.list() if m["title"] == "First"][0]["id"], self.keys["First"]["edit_key"]))
        plain = os.path.join(self.tmp, "plain.json")
        transfer.export_levels(self.store, plain)
        self.assertNotIn("edit_key", open(plain, encoding="utf-8").read())              # no hashes unless asked

    def test_export_all_and_bad_levels_are_rejected_on_import(self):
        path = os.path.join(self.tmp, "all.json")
        self.assertEqual(transfer.export_levels(self.store, path, include_hidden=True), 3)
        doc = json.load(open(path, encoding="utf-8"))
        doc["levels"][0]["level_code"] = "MVR2-garbage"
        doc["levels"][1]["title"] = "ignored"
        doc["levels"][1]["level_code"] = make_code(Title="Sh1t Level")      # the target's own text rules apply
        doc["levels"].append("not an object")
        json.dump(doc, open(path, "w", encoding="utf-8"))
        b = self.target()
        rep = transfer.import_levels(b, path)
        self.assertEqual((rep.imported, len(rep.rejected)), (1, 3))
        with self.assertRaises(ValueError):
            json.dump({"format": "other"}, open(path, "w", encoding="utf-8"))
            transfer.import_levels(b, path)

    def test_admin_cli(self):
        import subprocess
        db = os.path.join(self.tmp, "a.db")
        a = dbm.Store(db)
        code = make_code(Title="Cli")
        a.add(levelcode.parse(code), "d", {"clear_ms": 1000}, "1.1.1.1", dbm.APPROVED)
        a.db.close()
        admin = os.path.join(os.path.dirname(__file__), "..", "admin.py")
        out = os.path.join(self.tmp, "cli.json")
        r = subprocess.run([sys.executable, "-I", admin, "--db", db, "export", out], capture_output=True, text=True)
        self.assertEqual((r.returncode, "exported 1" in r.stdout), (0, True), r.stdout + r.stderr)
        db2 = os.path.join(self.tmp, "b.db")
        r = subprocess.run([sys.executable, "-I", admin, "--db", db2, "import", out], capture_output=True, text=True)
        self.assertEqual((r.returncode, "imported 1" in r.stdout), (0, True), r.stdout + r.stderr)
        r = subprocess.run([sys.executable, "-I", admin, "--db", db2, "import", out], capture_output=True, text=True)
        self.assertIn("skipped 1 already present", r.stdout)
        self.assertEqual(subprocess.run([sys.executable, "-I", admin, "--db", db2, "import", os.path.join(self.tmp, "nope.json")], capture_output=True, text=True).returncode, 1)


class RunServerTests(unittest.TestCase):
    def test_one_command_start(self):
        import socket
        import subprocess
        with socket.socket() as sk:
            sk.bind(("127.0.0.1", 0))
            port = sk.getsockname()[1]
        data = tempfile.mkdtemp()
        script = os.path.join(os.path.dirname(__file__), "..", "run_server.py")
        proc = subprocess.Popen([sys.executable, "-I", script, "--data", os.path.join(data, "nested"), "--port", str(port)],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            ok = False
            for _ in range(50):
                try:
                    ok = json.loads(urllib.request.urlopen(f"http://127.0.0.1:{port}/api/health", timeout=1).read())["ok"]
                    break
                except (OSError, ValueError):
                    time.sleep(0.2)
            self.assertTrue(ok)
            self.assertTrue(os.path.exists(os.path.join(data, "nested", "levels.db")))  # it made the data folder itself
            self.assertIn(b"Online Levels", urllib.request.urlopen(f"http://127.0.0.1:{port}/", timeout=2).read())
            code = make_code(Title="Self hosted")                                      # new levels are public at once by default
            r = urllib.request.Request(f"http://127.0.0.1:{port}/api/levels", data=json.dumps({"code": code, "proof": make_proof(code)}).encode(),
                                       headers={"Content-Type": "application/json"}, method="POST")
            self.assertEqual(json.loads(urllib.request.urlopen(r, timeout=3).read())["status"], "approved")
        finally:
            proc.terminate()
            proc.wait(timeout=5)
            import shutil
            shutil.rmtree(data, ignore_errors=True)


# ---------- the web page ----------
class WebPageTests(ApiCase):
    def test_index_and_assets(self):
        for path, ctype in (("/", "text/html"), ("/index.html", "text/html"), ("/static/app.js", "text/javascript"),
                            ("/static/style.css", "text/css"), ("/static/placeholder.svg", "image/svg+xml")):
            r = urllib.request.Request(self.base + path)
            with urllib.request.urlopen(r) as resp:
                body = resp.read().decode()
                self.assertEqual(resp.headers["Content-Type"].split(";")[0], ctype, path)
                self.assertEqual(resp.headers["X-Content-Type-Options"], "nosniff")
                self.assertIn("default-src 'none'", resp.headers["Content-Security-Policy"])
                self.assertNotIn("unsafe-inline", resp.headers["Content-Security-Policy"])
                self.assertTrue(body.strip(), path)
        html = urllib.request.urlopen(self.base + "/").read().decode()
        self.assertIn("thanks to neoarc", html)
        self.assertIn("Multiverse Revival, the open version of Mario Multiverse", html)
        for needle in ('id="tab-new"', 'id="tab-popular"', 'id="q"', 'id="style"'):
            self.assertIn(needle, html)

    def test_page_is_self_contained_and_tracker_free(self):
        html = urllib.request.urlopen(self.base + "/").read().decode()
        js = urllib.request.urlopen(self.base + "/static/app.js").read().decode()
        css = urllib.request.urlopen(self.base + "/static/style.css").read().decode()
        for text in (html, js, css):
            self.assertNotRegex(text, r"https?://(?!www\.w3\.org)", "no other sites")
        self.assertNotRegex(html, r"<script(?![^>]*\bsrc=)")  # no inline script
        self.assertNotIn("style=", html)                       # no inline style
        self.assertNotIn("innerHTML", js)                      # server text only goes in as text
        self.assertNotIn("localStorage", js)
        self.assertNotIn("document.cookie", js)

    def test_only_listed_assets_are_served(self):
        for path in ("/static/../mvr_server/app.py", "/static/%2e%2e/run.py", "/static/index.html", "/static/", "/static/nope.js",
                     "/static/app.js/", "/static/..%5Crun.py", "/web/index.html", "/index.html/x"):
            s = self.req("GET", path)[0]
            self.assertEqual(s, 404, path)

    def test_styles_and_style_filter_and_popular_sort(self):
        self.srv.shutdown(); self.srv.server_close()
        self.start(auto_approve=True)
        ids = {}
        for title, theme in (("A one", "SMB3"), ("B two", "SMW"), ("C three", "SMB3")):
            code = make_code(Title=title, GameTheme=theme)
            s, j, _ = self.req("POST", "/api/levels", {"code": code, "proof": make_proof(code)})
            self.assertEqual(s, 201, j)
            ids[title] = j["id"]
        for i in range(3):
            self.req("POST", f"/api/levels/{ids['B two']}/like", ip=f"9.9.9.{i}")
        self.req("POST", f"/api/levels/{ids['C three']}/like", ip="9.9.9.1")
        self.assertEqual(self.req("GET", "/api/styles")[1]["styles"], [{"style": "SMB3", "count": 2}, {"style": "SMW", "count": 1}])
        self.assertEqual([x["title"] for x in self.req("GET", "/api/levels?style=SMB3")[1]["levels"]], ["C three", "A one"])
        self.assertEqual([x["title"] for x in self.req("GET", "/api/levels?sort=popular")[1]["levels"]], ["B two", "C three", "A one"])
        self.assertEqual([x["title"] for x in self.req("GET", "/api/levels?q=two&style=SMW")[1]["levels"]], ["B two"])
        self.assertEqual(self.req("GET", "/api/levels?q=two&style=SMB3")[1]["levels"], [])
        self.assertEqual(self.req("GET", "/api/styles")[0], 200)
        self.assertEqual(self.req("GET", "/styles")[0], 200)


# ---------- the update notice ----------
GOOD_VERSION = {"Version": "1.0 Beta 4", "Build": 412, "Date": "2026-11-30", "Title": "Classic Adventure", "Changes": ["NEW GAME is Classic Adventure", "3 save slots"],
                "Page": "https://github.com/anton/mvr/releases/latest", "Downloads": {"windows": "https://github.com/anton/mvr/releases/download/b4/MultiverseRevival.exe"}}


class VersionRulesTests(unittest.TestCase):
    def test_compare(self):
        order = ["1.0 Beta", "1.0 Beta 2", "1.0 Beta 3", "1.0 Beta 9", "1.0 Beta 9.1", "1.0 Beta 9.2", "1.0 Beta 9.10", "1.0 Beta 10", "1.0", "1.0.1", "1.1 Beta", "1.1", "2.0"]
        for i, a in enumerate(order):
            for j, b in enumerate(order):
                self.assertEqual(versionmod.compare_versions(a, b), (i > j) - (i < j), f"{a} vs {b}")
        self.assertEqual(versionmod.compare_versions("v1.0 beta 3", "1.0 Beta 3"), 0)
        with self.assertRaises(versionmod.VersionError):
            versionmod.compare_versions("soon", "1.0")

    def test_validate_good_and_cleaned(self):
        self.assertEqual(versionmod.validate(GOOD_VERSION)["Downloads"]["windows"], GOOD_VERSION["Downloads"]["windows"])
        only_page = {"Version": "1.1", "Page": "https://github.com/x/y"}
        self.assertEqual(versionmod.validate(only_page)["Changes"], [])
        self.assertNotIn("Evil", versionmod.validate(dict(GOOD_VERSION, Evil="x")))

    def test_validate_bad(self):
        bad = [None, [], {}, dict(GOOD_VERSION, Version=""), dict(GOOD_VERSION, Version="soon"), dict(GOOD_VERSION, Version=5),
               dict(GOOD_VERSION, Build=-1), dict(GOOD_VERSION, Build="4"), dict(GOOD_VERSION, Build=True),
               dict(GOOD_VERSION, Changes="one line"), dict(GOOD_VERSION, Changes=["x"] * 13), dict(GOOD_VERSION, Changes=["x" * 91]),
               dict(GOOD_VERSION, Page="http://github.com/x"), dict(GOOD_VERSION, Page="https://evil.example.com/a"),
               dict(GOOD_VERSION, Page="https://github.com.evil.com/a"), dict(GOOD_VERSION, Page="https://user:pw@github.com/a"),
               dict(GOOD_VERSION, Page="javascript:alert(1)"), dict(GOOD_VERSION, Page="https://notgithub.com/x"),
               dict(GOOD_VERSION, Downloads={"windows": "https://evil.example.com/a.exe"}), dict(GOOD_VERSION, Downloads={"amiga": "https://github.com/a"}),
               dict(GOOD_VERSION, Downloads=[]), {"Version": "1.0", "Page": "", "Downloads": {}}]
        for b in bad:
            with self.assertRaises(versionmod.VersionError, msg=str(b)[:60]):
                versionmod.validate(b)

    def test_host_allowlist(self):
        for ok in ("https://github.com/a/b", "https://objects.githubusercontent.com/x", "https://drive.google.com/file/d/1/view", "https://www.mediafire.com/file/x"):
            self.assertTrue(versionmod.host_allowed(ok), ok)
        for bad in ("http://github.com/a", "https://evilgithub.com/a", "https://github.com@evil.com/", "ftp://github.com/a", "", "https:///x"):
            self.assertFalse(versionmod.host_allowed(bad), bad)


class VersionApiTests(ApiCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.vfile = os.path.join(self.tmp, "version.json")
        self.srv, self.store = make_server("127.0.0.1", 0, trust_proxy=True, settings=Settings(), version_file=self.vfile)
        self.base = f"http://127.0.0.1:{self.srv.server_port}"
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def tearDown(self):
        super().tearDown()
        import shutil
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_no_file_is_404_then_served_then_changes_follow_the_file(self):
        self.assertEqual(self.req("GET", "/version.json")[0], 404)
        versionmod.write(self.vfile, GOOD_VERSION)
        s, j, h = self.req("GET", "/version.json")
        self.assertEqual((s, j["Version"], j["Build"], j["Changes"]), (200, "1.0 Beta 4", 412, GOOD_VERSION["Changes"]))
        self.assertIn("max-age", h["Cache-Control"])
        self.assertEqual(h["Access-Control-Allow-Origin"], "*")
        self.assertEqual(self.req("GET", "/api/version")[1]["Version"], "1.0 Beta 4")
        self.assertNotIn("Updated", j)  # the admin's timestamp is not served
        time.sleep(0.05)
        versionmod.write(self.vfile, dict(GOOD_VERSION, Version="1.0 Beta 5"))
        os.utime(self.vfile, (time.time() + 5, time.time() + 5))  # a coarse file clock must not hide the change
        self.assertEqual(self.req("GET", "/version.json")[1]["Version"], "1.0 Beta 5")

    def test_a_broken_or_evil_file_is_never_served(self):
        for text in ("{not json", json.dumps(dict(GOOD_VERSION, Page="https://evil.example.com/a")), "[]", ""):
            with open(self.vfile, "w", encoding="utf-8") as f:
                f.write(text)
            os.utime(self.vfile, (time.time() + 10, time.time() + 10))
            self.assertEqual(self.req("GET", "/version.json")[0], 404, text[:20])
            time.sleep(0.01)

    def test_admin_cli(self):
        import subprocess
        db = os.path.join(self.tmp, "levels.db")
        admin = os.path.join(os.path.dirname(__file__), "..", "admin.py")

        def run(*a):
            return subprocess.run([sys.executable, "-I", admin, "--db", db, "version", *a], capture_output=True, text=True)
        self.assertIn("no version.json", run("show").stdout)
        r = run("set", "--version", "1.0 Beta 4", "--build", "412", "--date", "2026-11-30", "--title", "Classic Adventure",
                "--page", "https://github.com/anton/mvr/releases/latest", "--download", "windows=https://github.com/anton/mvr/a.exe",
                "--change", "line one", "--change", "line two")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        doc = json.load(open(os.path.join(self.tmp, "version.json"), encoding="utf-8"))
        self.assertEqual((doc["Version"], doc["Build"], doc["Changes"], doc["Downloads"]["windows"]), ("1.0 Beta 4", 412, ["line one", "line two"], "https://github.com/anton/mvr/a.exe"))
        bad = run("set", "--version", "1.0 Beta 5", "--page", "https://evil.example.com/x")
        self.assertEqual(bad.returncode, 1)
        self.assertIn("allowed host", bad.stdout)
        self.assertEqual(json.load(open(os.path.join(self.tmp, "version.json"), encoding="utf-8"))["Version"], "1.0 Beta 4")  # unchanged
        src = os.path.join(self.tmp, "src.json")
        json.dump(dict(GOOD_VERSION, Version="1.1"), open(src, "w", encoding="utf-8"))
        self.assertEqual(run("import", src).returncode, 0)
        self.assertEqual(json.load(open(os.path.join(self.tmp, "version.json"), encoding="utf-8"))["Version"], "1.1")
        self.assertEqual(run("clear").returncode, 0)
        self.assertFalse(os.path.exists(os.path.join(self.tmp, "version.json")))


OLD_SCHEMA_8E071F8 = """
CREATE TABLE levels(
  id INTEGER PRIMARY KEY AUTOINCREMENT, hash TEXT UNIQUE, title TEXT, creator TEXT,
  game_theme TEXT, theme TEXT, version INTEGER, code TEXT, likes INTEGER DEFAULT 0,
  downloads INTEGER DEFAULT 0, created REAL, hidden INTEGER DEFAULT 0);
CREATE TABLE bans(kind TEXT, value TEXT, at REAL, PRIMARY KEY(kind, value));
CREATE TABLE likes(level_id INTEGER, who TEXT, PRIMARY KEY(level_id, who));
CREATE TABLE reports(level_id INTEGER, who TEXT, reason TEXT, at REAL, PRIMARY KEY(level_id, who));
CREATE TABLE uploads(who TEXT, at REAL);
"""


class MigrationTests(unittest.TestCase):
    def test_database_of_the_first_deployed_server_8e071f8_is_upgraded(self):
        """The first live server (8e071f8) had reports(level_id, who, reason, at) and likes(level_id, who): a plain upgrade used to
        break POST /report ("table reports has 4 columns but 5 values") and admin.py."""
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "live.db")
            visible, hidden_code = make_code(Title="Old visible"), make_code(Title="Old hidden")
            c = sqlite3.connect(path)
            c.executescript(OLD_SCHEMA_8E071F8)
            c.execute("INSERT INTO levels(hash,title,creator,game_theme,theme,version,code,likes,downloads,created,hidden) VALUES('h1','Old visible','A','SMB','Overworld',2,?,1,3,100.0,0)", (visible,))
            c.execute("INSERT INTO levels(hash,title,creator,game_theme,theme,version,code,likes,downloads,created,hidden) VALUES('h2','Old hidden','B','SMB','Overworld',2,?,0,0,200.0,1)", (hidden_code,))
            c.execute("INSERT INTO levels(hash,title,creator,game_theme,theme,version,code,created) VALUES('h3','Broken code','C','SMB','Overworld',2,'MVR2-garbage',300.0)")
            c.execute("INSERT INTO likes VALUES(1,'1.2.3.4')")
            c.execute("INSERT INTO reports VALUES(1,'5.6.7.8','spam',150.0)")
            c.execute("INSERT INTO bans VALUES('ip','9.9.9.9',1.0)")
            c.execute("INSERT INTO uploads VALUES('1.2.3.4',1.0)")
            c.commit()
            c.close()
            for _ in range(2):  # the second open is a current database: a no-op
                s = dbm.Store(path)
                # levels: visible stays public, the hidden one stays hidden, each has a share code and the old data
                self.assertEqual({r["title"]: r["status"] for r in s.db.execute("SELECT title,status FROM levels")},
                                 {"Old visible": "approved", "Old hidden": "hidden", "Broken code": "approved"})
                self.assertEqual({m["title"] for m in s.list()}, {"Old visible", "Broken code"})
                m = s.list(q="Old visible")[0]
                self.assertEqual((m["likes"], m["downloads"], m["version"], m["created"]), (1, 3, 1, 100.0))
                self.assertRegex(m["code"], r"^[2-9A-HJKMNP-Z]{3}-[2-9A-HJKMNP-Z]{3}-[2-9A-HJKMNP-Z]{3}$")
                self.assertEqual(len({r["public_code"] for r in s.db.execute("SELECT public_code FROM levels")}), 3)
                self.assertEqual(s.meta_by_code(dbm.normalise_code(m["code"]))["title"], "Old visible")
                self.assertIsNone(s.meta(2))  # hidden
                # the duplicate check works on the old levels (content hash backfilled from the stored code)
                info = levelcode.parse(visible)
                self.assertEqual(s.find_duplicate(info.content_hash)["id"], 1)
                # likes and reports keep working, old ones kept and counted per IP
                self.assertEqual(s.like(1, "1.2.3.4"), 1)  # already liked by that IP: no second like
                self.assertEqual(s.like(1, "2.2.2.2"), 2)
                self.assertEqual(s.report(1, "5.6.7.8", "other", "again", 4, 3), (1, 0, False))
                self.assertEqual(s.report(1, "7.7.7.7", "impossible", "x", 4, 3), (2, 1, False))
                self.assertTrue(s.is_banned("9.9.9.9", ""))
                # the admin CLI queries
                rows = s.admin_rows()
                self.assertEqual({r["title"]: r["reports"] for r in rows}["Old visible"], 2)
                self.assertEqual(len(s.admin_rows("l.status=?", (dbm.PENDING,))), 0)
                self.assertTrue(s.set_status(1, dbm.APPROVED, clear_reports=True))
                # a new level can be added next to the old ones
                new_id, code9, key = s.add(levelcode.parse(make_code(Title="New one")), "", {"clear_ms": 1000}, "1.1.1.1", dbm.PENDING)
                self.assertEqual(new_id, 4)
                s.db.close()
                s = dbm.Store(path)
                self.assertEqual(s.status_of(4), dbm.PENDING)
                s.db.close()
                break

    def test_current_database_is_untouched_by_migration(self):
        s = dbm.Store()
        s.add(levelcode.parse(make_code()), "d", {"clear_ms": 1000}, "1.1.1.1", dbm.APPROVED)
        before = [dict(r) for r in s.db.execute("SELECT * FROM levels")]
        s._migrate()
        self.assertEqual(before, [dict(r) for r in s.db.execute("SELECT * FROM levels")])
        self.assertEqual(s.report(1, "1.1.1.1", "other", "x", 4, 3), (1, 0, False))

    def test_old_dev_database_is_upgraded(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "old.db")
            c = sqlite3.connect(path)
            c.executescript("""CREATE TABLE levels(id INTEGER PRIMARY KEY AUTOINCREMENT, hash TEXT UNIQUE, title TEXT, creator TEXT,
              game_theme TEXT, theme TEXT, version INTEGER, code TEXT, likes INTEGER DEFAULT 0, downloads INTEGER DEFAULT 0,
              created REAL, hidden INTEGER DEFAULT 0);
              INSERT INTO levels(hash,title,creator,game_theme,theme,version,code,created) VALUES('h','Old','A','SMB','Overworld',2,'MVR2-x',1.0);""")
            c.commit()
            c.close()
            s = dbm.Store(path)
            r = s.db.execute("SELECT * FROM levels").fetchone()
            self.assertEqual((r["status"], r["version"], r["code_version"]), ("approved", 1, 2))
            self.assertEqual(len(r["public_code"]), 9)
            self.assertEqual(s.meta(r["id"])["title"], "Old")
            s.db.close()


if __name__ == "__main__":
    unittest.main()


# ---------- neoarc's Discord levels (read-only cached proxy) ----------
class DiscordProxyTests(unittest.TestCase):
    SF = lambda ms: str((ms - 1420070400000) << 22)

    def setUp(self):
        from mvr_server import discord as dmod
        self.dmod = dmod
        self.calls = []
        self.now = [1000.0]
        self.expired = set()
        a, b, c = (DiscordProxyTests.SF(1700000000000), DiscordProxyTests.SF(1700000100000), DiscordProxyTests.SF(1700000200000))
        self.ids = (a, b, c)
        self.stages = [
            {"thread_id": c, "title": "Newest", "author_name": "Cara", "author_id": "3", "reactions": "{\"jump\":2,\"x\":1}",
             "main_map_file_url": "https://cdn.discordapp.com/attachments/1/c.sfmb_map", "main_image_url": ""},
            {"thread_id": b, "title": "Mid pic", "author_name": "Bob", "author_id": "2", "reactions": "{\"jump\":9}",
             "main_map_file_url": "https://cdn.discordapp.com/attachments/1/b.sfmb_map", "main_image_url": "https://cdn.discordapp.com/attachments/1/b.png"},
            {"thread_id": a, "title": "No file", "author_name": "Al", "author_id": "1", "reactions": {}, "main_map_file_url": ""},
            {"thread_id": "7", "title": "Evil link", "author_name": "E", "main_map_file_url": "https://evil.example/x"},
        ]
        self.srv, _ = make_server("127.0.0.1", 0, trust_proxy=True, discord=self.dmod.DiscordProxy(
            fetch=self.fetch, clock=lambda: self.now[0], text_filter=content.Filter(["badword"])))
        self.base = f"http://127.0.0.1:{self.srv.server_port}"
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def tearDown(self):
        self.srv.shutdown()
        self.srv.server_close()

    def fetch(self, url, timeout, limit=None):
        self.calls.append(url)
        self.assertGreater(timeout, 0)
        if url.endswith("/stages.json"):
            return 200, json.dumps(self.stages).encode(), "text/html"
        if url in self.expired:
            return 403, b"", ""
        if url.endswith(".png"):
            return 200, b"\x89PNG-fake", "image/png"
        return 200, b"Neoarc's bJson v0.1|data", "application/octet-stream"

    def get(self, path):
        try:
            with urllib.request.urlopen(self.base + path) as r:
                return r.status, r.read(), r.headers
        except urllib.error.HTTPError as e:
            return e.code, e.read(), e.headers

    def test_list_is_filtered_cached_and_sorted(self):
        s, raw, _ = self.get("/api/discord/stages")
        j = json.loads(raw)
        self.assertEqual([x["title"] for x in j["levels"]], ["Newest", "Mid pic"])  # no file / off-CDN links dropped
        self.assertEqual((j["levels"][0]["creator"], j["levels"][0]["likes"], j["levels"][1]["has_thumb"]), ("Cara", 2, True))
        self.assertEqual(j["levels"][1]["created"], 1700000100)
        self.assertNotIn("main_map_file_url", raw.decode())
        self.get("/api/discord/stages?sort=popular")
        self.assertEqual([x["title"] for x in json.loads(self.get("/api/discord/stages?sort=popular")[1])["levels"]], ["Mid pic", "Newest"])
        self.assertEqual([x["title"] for x in json.loads(self.get("/api/discord/stages?q=bob")[1])["levels"]], ["Mid pic"])
        self.assertEqual(len([c for c in self.calls if c.endswith("stages.json")]), 1)  # cached: one upstream request
        self.now[0] += 301
        self.get("/api/discord/stages")
        self.assertEqual(len([c for c in self.calls if c.endswith("stages.json")]), 2)

    def test_thumb_and_level_pass_through_and_cache(self):
        a, b, c = self.ids
        self.assertEqual(self.get("/api/discord/stages")[0], 200)
        s, data, h = self.get(f"/api/discord/stages/{b}/thumb")
        self.assertEqual((s, data, h["Content-Type"].split(";")[0]), (200, b"\x89PNG-fake", "image/png"))
        self.get(f"/api/discord/stages/{b}/thumb")
        self.assertEqual(len([x for x in self.calls if x.endswith("b.png")]), 1)
        s, data, h = self.get(f"/api/discord/stages/{b}/level")
        self.assertEqual((s, data[:8]), (200, b"Neoarc's"))
        self.assertIn("attachment", h["Content-Disposition"])
        self.assertEqual(self.get(f"/api/discord/stages/{c}/thumb")[0], 404)  # no picture
        self.assertEqual(self.get(f"/api/discord/stages/{a}/level")[0], 404)  # no file
        self.assertEqual(self.get("/api/discord/stages/7/level")[0], 404)     # off-CDN link was never accepted
        self.assertEqual(self.get("/api/discord/stages/x/level")[0], 404)

    def test_expired_link_retries_with_fresh_list(self):
        b = self.ids[1]
        self.get("/api/discord/stages")
        old = self.stages[1]["main_map_file_url"]
        self.expired.add(old)
        self.now[0] += 61  # a forced refresh still respects the minimum gap between upstream fetches
        self.stages[1]["main_map_file_url"] = old + "?ex=new"
        s, data, _ = self.get(f"/api/discord/stages/{b}/level")
        self.assertEqual((s, data[:8]), (200, b"Neoarc's"))

    def test_upstream_down_keeps_old_list_and_filters_names(self):
        self.stages[0]["author_name"] = "my badword"
        self.get("/api/discord/stages")
        self.assertEqual(json.loads(self.get("/api/discord/stages")[1])["levels"][0]["creator"], "")
        self.fetch = None
        self.srv.shutdown()
        self.srv.server_close()
        def down(url, timeout, limit=None):
            raise OSError("down")
        px = self.dmod.DiscordProxy(fetch=down)
        self.assertEqual(px.list(), {"levels": [], "total": 0, "available": False})

    def test_refresh_does_not_hold_the_lock_while_fetching(self):
        px = self.dmod.DiscordProxy(fetch=self.fetch, clock=lambda: self.now[0])
        self.assertEqual(len(px.list()["levels"]), 2)
        gate, started = threading.Event(), threading.Event()
        real = self.fetch
        def slow(url, timeout, limit=None):
            if url.endswith("/stages.json"):
                started.set()
                gate.wait(5)
            return real(url, timeout, limit)
        px.fetch = slow
        self.now[0] += 301  # stale: the next list() refreshes
        t = threading.Thread(target=px.list)
        t.start()
        self.assertTrue(started.wait(5))
        t0 = time.time()
        self.assertEqual(len(px.list()["levels"]), 2)  # another caller: cached list at once, no second fetch, no waiting
        self.assertLess(time.time() - t0, 1.0)
        gate.set()
        t.join(5)
        self.assertEqual(len([c for c in self.calls if c.endswith("stages.json")]), 2)  # initial + exactly one refresh

    def test_forced_refresh_gap_and_negative_cache(self):
        b = self.ids[1]
        self.get("/api/discord/stages")
        self.expired.add(self.stages[1]["main_map_file_url"])
        lists = lambda: len([c for c in self.calls if c.endswith("stages.json")])
        self.assertEqual(self.get(f"/api/discord/stages/{b}/level")[0], 404)
        self.assertEqual(lists(), 1)  # the list was fetched a moment ago: no forced refetch inside the 60 s gap
        n = len(self.calls)
        for _ in range(5):
            self.assertEqual(self.get(f"/api/discord/stages/{b}/level")[0], 404)
        self.assertEqual(len(self.calls), n)  # negative cache: nothing more goes upstream
        self.now[0] += 301  # the failure is forgotten, the list is stale: one list fetch, one more try
        self.get(f"/api/discord/stages/{b}/level")
        self.assertEqual(lists(), 2)
