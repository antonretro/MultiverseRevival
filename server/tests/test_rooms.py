import json
import threading
import unittest
import urllib.error
import urllib.request
from concurrent.futures import ThreadPoolExecutor

from mvr_server.app import Settings, make_server
from mvr_server.rooms import Rooms, TTL

SDP = "v=0\r\ns=example\r\n"


class InviteTests(unittest.TestCase):
    def test_party_sizes(self):
        rooms = Rooms()
        for n in range(2,5):
            offers = [SDP+str(i) for i in range(1,n)]
            _, host = rooms.exchange("create", dict(offers=offers))
            code = host["code"]
            with ThreadPoolExecutor(6) as pool:
                replies = list(pool.map(lambda _: rooms.exchange("join", dict(code=code)), range(6)))
            guests = [g for status, g in replies if status == 200]
            self.assertEqual(sorted(g["slot"] for g in guests), list(range(1,n)))
            for g in guests:
                self.assertEqual(g["players"], n)
                self.assertEqual(g["description"], offers[g["slot"]-1])
                self.assertEqual(rooms.exchange("answer", dict(code=code, token=g["token"], description=g["description"]))[0], 200)
            self.assertEqual(rooms.exchange("poll", host)[1]["answers"], offers)
        for offers in ([], [SDP]*4, "bad", [None]):
            self.assertEqual(rooms.exchange("create", dict(offers=offers))[0], 400)

    def test_bounded_polling(self):
        now = [0]
        rooms = Rooms(lambda: now[0])
        for _ in range(45):
            self.assertTrue(rooms.allow("poll", "local"))
        self.assertFalse(rooms.allow("poll", "local"))
        self.assertTrue(rooms.allow("close", "local"))
        now[0] += 2
        self.assertTrue(rooms.allow("poll", "local"))

    def test_expiry_and_exclusive_join(self):
        now = [0]
        rooms = Rooms(lambda: now[0])
        _, host = rooms.exchange("create", dict(description=SDP))
        with ThreadPoolExecutor(4) as pool:
            replies = list(pool.map(lambda _: rooms.exchange("join", dict(code=host["code"]))[0], range(8)))
        self.assertEqual(replies.count(200), 1)
        now[0] += TTL
        self.assertEqual(rooms.exchange("poll", host)[0], 404)

    def serve(self, enabled):
        server, store = make_server(port=0, settings=Settings(friend_rooms=enabled))
        self.addCleanup(store.db.close)
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.url = "http://127.0.0.1:%d/api/rooms/" % server.server_port

    def send(self, action, expected=200, **body):
        try:
            response = urllib.request.urlopen(self.url + action, json.dumps(body).encode(), timeout=3)
        except urllib.error.HTTPError as exc:
            response = exc
        with response:
            self.assertEqual(response.code, expected)
            if expected < 400:
                self.assertEqual(response.headers["Cache-Control"], "no-store")
            return json.load(response)

    def test_disabled(self):
        self.serve(False)
        self.send("create", 404, description=SDP)

    def test_exchange(self):
        self.serve(True)
        with urllib.request.urlopen(self.url.replace("/rooms/", "/health"), timeout=3) as response:
            info = json.load(response)
            self.assertEqual((info["friendRooms"], info["maxPlayers"]), (2, 4))
        self.send("create", 400, description="invalid")
        host = self.send("create", 201, description=SDP)
        code = host["code"]
        self.assertEqual(self.send("poll", **host)["description"], "")
        guest = self.send("join", code=code)
        self.assertEqual(guest.pop("description"), SDP)
        guest["code"] = code
        self.send("join", 404, code=code)
        self.send("poll", 404, **guest)
        self.send("answer", 404, description=SDP, **host)
        self.send("answer", description=SDP, **guest)
        self.send("answer", 409, description=SDP+"x", **guest)
        self.assertEqual(self.send("poll", **host)["description"], SDP)
        self.send("close", 404, **guest)
        self.send("close", **host)
        self.send("poll", 404, **host)
        for _ in range(8):
            self.send("join", 404, code="no")
        self.send("join", 429, code="no")
