"""Short-lived WebRTC signaling for two to four players. Use HTTPS."""
import secrets
import threading
import time
from dataclasses import dataclass

ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
TTL = 180
MAX_ROOMS = 256
MAX_BUCKETS = 4096
PER_MINUTE = {"create": 5, "join": 10, "poll": 45, "close": 20, "answer": 20}


@dataclass
class Slot:
    offer: str
    guest: str = ""
    answer: str = ""


@dataclass
class Invite:
    expires: float
    host: str
    slots: list


class Rooms:
    def __init__(self, clock=time.monotonic):
        self.clock = clock
        self.lock = threading.Lock()
        self.live = {}
        self.buckets = {}
        self.sweep = 0

    def allow(self, action, ip):
        # Avoid writing a database event for each waiting host. Bounded token
        # buckets refill steadily so a minute boundary never doubles the burst.
        with self.lock:
            now = self.clock()
            if now >= self.sweep:
                self.buckets = {k: b for k, b in self.buckets.items() if b[1] > now - 60}
                self.sweep = now + 10
            key = (ip, action)
            if key not in self.buckets and len(self.buckets) >= MAX_BUCKETS:
                return False
            limit = PER_MINUTE[action]
            tokens, at = self.buckets.get(key, (limit, now))
            tokens = min(limit, tokens + (now-at)*limit/60)
            if tokens < 1:
                return False
            self.buckets[key] = (tokens-1, now)
            return True

    def code(self):
        return "".join(secrets.choice(ALPHABET) for _ in range(10))

    def exchange(self, action, payload):
        # Each description includes all ICE candidates. The service never
        # connects to addresses in them and has no game-data endpoint here.
        description = payload.get("description")
        if action in ("create", "answer"):
            offers = payload.get("offers", [description]) if action == "create" else [description]
            if not isinstance(offers, list) or not 1 <= len(offers) <= 3 or any(
                    not isinstance(s, str) or not s.startswith("v=0\r\n") or len(s) > 16384 or not s.isascii() for s in offers):
                return 400, {"error": "Invalid session description."}
        unavailable = 404, {"error": "Invite unavailable."}
        with self.lock:
            now = self.clock()
            self.live = {k: v for k, v in self.live.items() if v.expires > now}
            if action == "create":
                if len(self.live) >= MAX_ROOMS:
                    return 503, {"error": "Rooms busy. Try again later."}
                code = self.code()
                while code in self.live:
                    code = self.code()
                room = self.live[code] = Invite(now + TTL, secrets.token_urlsafe(32), [Slot(s) for s in offers])
                return 201, dict(code=code, token=room.host, expiresIn=TTL)
            code = payload.get("code")
            if not isinstance(code, str) or code not in self.live:
                return unavailable
            room = self.live[code]
            if action == "join":
                for i, slot in enumerate(room.slots, 1):
                    if not slot.guest:
                        slot.guest = secrets.token_urlsafe(32)
                        return 200, dict(token=slot.guest, description=slot.offer, slot=i, players=len(room.slots)+1)
                return unavailable
            token = payload.get("token")
            if not isinstance(token, str) or not token or not token.isascii():
                return unavailable
            if secrets.compare_digest(token, room.host):
                if action == "poll":
                    return 200, dict(description=room.slots[0].answer, answers=[s.answer for s in room.slots])
                if action == "close":
                    del self.live[code]
                    return 200, dict(closed=True)
            if action == "answer":
                for slot in room.slots:
                    if secrets.compare_digest(token, slot.guest):
                        if slot.answer and slot.answer != description:
                            return 409, {"error": "Answer already set."}
                        slot.answer = description
                        return 200, dict(accepted=True)
            return unavailable
