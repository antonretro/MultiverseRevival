"""Clear proof: evidence that the creator beat the level (Mario Maker style "clear check") before it goes online.

The server cannot run the game, so it can only check that the proof is consistent and plausible. A forged proof that is
internally consistent passes; the "impossible" report and moderator review are the second line. If the engine records
replays, a headless checker can later set `verified` (see `verify_replay`).

proof = {
  "level_crc": "0a1b2c3d",      # 8 hex digits: the CRC32 at the start of the level code being uploaded
  "clear_ms":  41250,           # time from start to goal in the clear check
  "frames":    2475,            # fixed steps played
  "fps":       60,              # the game's fixed step rate
  "replay":    "<base64>",      # optional: base64 of zlib(one input-bitmask byte per frame)
  "replay_version": 1           # optional: engine's replay format
}
"""
import base64
import re
import zlib

MIN_CLEAR_MS = 1000           # nothing is beaten faster than a second
MAX_CLEAR_MS = 60 * 60 * 1000  # an hour
MAX_FRAMES = 60 * 60 * 120     # one hour at 120 fps
FPS_RANGE = (24, 120)
MAX_REPLAY_B64 = 2 << 20
_HEX8 = re.compile(r"^[0-9a-f]{8}$")


class ProofError(ValueError):
    pass


def _int(v, name):
    if not isinstance(v, int) or isinstance(v, bool):
        raise ProofError(f"clear proof: {name} must be a whole number")
    return v


def check(proof, level_crc):
    """Returns a normalised proof dict for storing, or raises ProofError with a message for the player."""
    if not isinstance(proof, dict):
        raise ProofError("This level has no clear proof. Beat it in a clear check first.")
    if str(proof.get("level_crc", "")).lower() != level_crc:
        raise ProofError("The clear proof is for a different version of the level. Beat the current version again.")
    ms = _int(proof.get("clear_ms"), "clear_ms")
    frames = _int(proof.get("frames"), "frames")
    fps = _int(proof.get("fps"), "fps")
    if not MIN_CLEAR_MS <= ms <= MAX_CLEAR_MS:
        raise ProofError("The clear time is not believable.")
    if not FPS_RANGE[0] <= fps <= FPS_RANGE[1] or not 1 <= frames <= MAX_FRAMES:
        raise ProofError("The clear proof has a bad frame count.")
    if abs(frames * 1000 / fps - ms) > max(250, ms * 0.02):
        raise ProofError("The clear time does not match the number of frames.")
    out = {"level_crc": level_crc, "clear_ms": ms, "frames": frames, "fps": fps, "verified": 0}
    replay = proof.get("replay")
    if replay is not None:
        if not isinstance(replay, str) or len(replay) > MAX_REPLAY_B64:
            raise ProofError("The replay is too big or not text.")
        try:
            raw = zlib.decompressobj().decompress(base64.b64decode(replay, validate=True), frames + 1)
        except (ValueError, zlib.error):
            raise ProofError("The replay is damaged.")
        if len(raw) != frames:
            raise ProofError("The replay length does not match the frame count.")
        if not any(raw):
            raise ProofError("The replay has no button presses.")
        out["replay"] = replay
        out["replay_version"] = _int(proof.get("replay_version", 1), "replay_version")
        if proof.get("always_run") is True:  # played with Options > Always run: a re-run turns it on (the replay holds raw buttons)
            out["always_run"] = 1
        out["verified"] = verify_replay(raw, out)
    return out


def verify_replay(raw_inputs, proof):
    """Hook for a headless engine check. 0 = not re-run (today). A real checker would return 1 when the replay clears the level."""
    return 0
