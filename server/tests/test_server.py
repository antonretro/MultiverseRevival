import base64
import json
import os
import sys
import threading
import unittest
import urllib.error
import urllib.request
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from mvr_server import levelcode  # noqa: E402
from mvr_server.app import make_server  # noqa: E402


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
        return b"\xc5" + len(o).to_bytes(2, "big") + o
    if isinstance(o, list):
        return b"\xdc" + len(o).to_bytes(2, "big") + b"".join(mp(x) for x in o)
    return b"\xde" + len(o).to_bytes(2, "big") + b"".join(mp(k) + mp(v) for k, v in o.items())


def make_code(version=2, **over):
    j = {"Title": "Test Level", "Creator": "Anton", "GameTheme": "SMB", "Theme": "Overworld", "TileData": b"\x01\x00" * 16}
    j.update(over)
    body = mp(j)
    if version == 1:
        body = b"Neoarc's bJson|" + body
    payload = (zlib.crc32(body) & 0xFFFFFFFF).to_bytes(4, "little") + zlib.compress(body, 9)
    return f"MVR{version}-" + base64.urlsafe_b64encode(payload).decode().rstrip("=")


class CodeTests(unittest.TestCase):
    def test_ok_v2_and_v1(self):
        for v in (1, 2):
            i = levelcode.parse(make_code(v))
            self.assertEqual((i.title, i.creator, i.game_theme, i.theme), ("Test Level", "Anton", "SMB", "Overworld"))

    def test_whitespace_ignored(self):
        c = make_code()
        self.assertEqual(levelcode.parse(c[:20] + "\n " + c[20:]).title, "Test Level")

    def test_bad(self):
        c = make_code()
        flipped = c[:-1] + ("A" if c[-1] != "A" else "B")
        for bad in ["", "hello", "MVR9-AAAA", "MVR2-" + c[5:-6], "MVR2-!!!!!!", flipped,
                    make_code(TileData=None), make_code(Title=5)]:
            with self.assertRaises(levelcode.LevelCodeError, msg=bad[:30]):
                levelcode.parse(bad)

    def test_zip_bomb(self):
        body = zlib.compress(b"\0" * (20 << 20), 9)
        c = "MVR2-" + base64.urlsafe_b64encode((0).to_bytes(4, "little") + body).decode()
        with self.assertRaises(levelcode.LevelCodeError):
            levelcode.parse(c)


class HttpTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.srv, cls.store = make_server("127.0.0.1", 0)
        cls.base = f"http://127.0.0.1:{cls.srv.server_port}"
        threading.Thread(target=cls.srv.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.srv.shutdown()
        cls.srv.server_close()

    def req(self, method, path, data=None, ctype="application/json"):
        r = urllib.request.Request(self.base + path, data=data, method=method, headers={"Content-Type": ctype})
        try:
            with urllib.request.urlopen(r) as resp:
                return resp.status, resp.read().decode(), resp.headers
        except urllib.error.HTTPError as e:
            return e.code, e.read().decode(), e.headers

    def test_flow(self):
        code = make_code(Title="Flow")
        s, b, h = self.req("POST", "/api/levels", json.dumps({"code": code}).encode())
        self.assertEqual(s, 201)
        self.assertEqual(h["Access-Control-Allow-Origin"], "*")
        lid = json.loads(b)["id"]
        s, b, _ = self.req("POST", "/api/levels", code.encode(), "text/plain")
        self.assertEqual((s, json.loads(b)["new"], json.loads(b)["id"]), (200, False, lid))
        s, b, _ = self.req("GET", "/api/levels?q=Flow")
        self.assertEqual(json.loads(b)["levels"][0]["title"], "Flow")
        s, b, _ = self.req("GET", f"/api/levels/{lid}/code")
        self.assertEqual(b, code)
        self.assertEqual(json.loads(self.req("POST", f"/api/levels/{lid}/like")[1])["likes"], 1)
        self.assertEqual(json.loads(self.req("POST", f"/api/levels/{lid}/like")[1])["likes"], 1)  # one like per user
        self.assertEqual(json.loads(self.req("GET", f"/api/levels/{lid}")[1])["downloads"], 1)

    def test_hide_and_ban(self):
        from mvr_server.db import Store  # noqa: F401
        code = make_code(Title="Hideme")
        lid = json.loads(self.req("POST", "/api/levels", json.dumps({"code": code}).encode())[1])["id"]
        self.store.set_hidden(lid, True)
        self.assertEqual(self.req("GET", f"/api/levels/{lid}")[0], 404)
        self.assertEqual(self.req("GET", f"/api/levels/{lid}/code")[0], 404)
        self.assertEqual(self.req("POST", f"/api/levels/{lid}/like")[0], 404)
        self.assertFalse([l for l in json.loads(self.req("GET", "/api/levels?q=Hideme")[1])["levels"]])
        self.store.ban("creator", "BadGuy")
        self.assertEqual(self.req("POST", "/api/levels", json.dumps({"code": make_code(Creator="badguy")}).encode())[0], 403)
        self.store.ban("creator", "BadGuy", on=False)
        self.assertEqual(self.req("POST", "/api/levels", json.dumps({"code": make_code(Creator="badguy")}).encode())[0], 201)

    def test_report_and_device_key(self):
        lid = json.loads(self.req("POST", "/api/levels", json.dumps({"code": make_code(Title="Rep")}).encode())[1])["id"]
        self.assertEqual(self.req("POST", f"/api/levels/{lid}/report", b'{"reason":"spam"}')[0], 200)
        self.assertEqual(self.req("POST", f"/api/levels/{lid}/report", b'{"reason":"spam again"}')[0], 200)  # same reporter: still one row
        self.assertEqual(self.req("POST", "/api/levels/99999/report", b"{}")[0], 404)
        self.assertEqual(self.store.admin_reports()[0]["n"], 1)
        # two different device keys from one IP are two likes
        def like(key):
            r = urllib.request.Request(self.base + f"/api/levels/{lid}/like", data=b"", method="POST", headers={"X-Device-Key": key})
            return json.loads(urllib.request.urlopen(r).read())["likes"]
        a = like("a" * 20)
        self.assertEqual(like("b" * 20), a + 1)
        self.assertEqual(like("b" * 20), a + 1)

    def test_rate_limit(self):
        from mvr_server.db import Store
        s = Store()
        self.assertTrue(all(s.rate_ok("x", 3) for _ in range(3)))
        self.assertFalse(s.rate_ok("x", 3))

    def test_rejects(self):
        self.assertEqual(self.req("POST", "/api/levels", b'{"code":"nope"}')[0], 400)
        self.assertEqual(self.req("GET", "/api/levels/999")[0], 404)
        self.assertEqual(self.req("OPTIONS", "/api/levels")[0], 204)


if __name__ == "__main__":
    unittest.main()
