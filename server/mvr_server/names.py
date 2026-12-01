"""Name rules for creator / player names: the SAME rules as the game's game/profile/NameFilter.cpp (version 1), so a name the
game refuses is refused here too. Used on upload for the level's creator: a name that fails is replaced (the level itself is never
rejected for its creator name), because a level file's "Creator" can be anything, e.g. "Nintendo" in a remake of an official level.

Rules: 3..16 characters, letters / digits / spaces only (after trimming); no run of 5+ digits; no link ("http", "www", "dotcom",
"dotnet", "dotorg" once spaces / dots / dashes / underscores are stripped and leetspeak undone); no impersonation (nintendo, neoarc,
antonretro, moderator anywhere; admin, mod, staff, official as a whole word, optionally with a number); no bad word (the long ones
anywhere, the short ones as a whole word or stretched, four of them also at the start of a word). Keep the tables in step with
NameFilter.cpp (bump VERSION in both).
"""
import re

VERSION = 1
MIN_LEN, MAX_LEN = 3, 16

BAD_SUBSTRINGS = ("fuck", "bitch", "nigger", "nigga", "faggot", "retard", "whore", "asshole", "bastard", "dickhead", "cocksucker",
                  "hitler", "killyourself", "blowjob", "handjob", "tranny", "wanker", "jizz", "dildo")
BAD_WORDS = ("shit", "cunt", "slut", "pussy", "nazi", "porn", "tits", "twat", "kkk", "paedo", "pedo", "cum", "spic", "kike", "chink",
             "coon", "rapist", "rape", "molest")
BAD_PREFIXES = ("shit", "cunt", "slut", "pussy")
IMPERSONATION_ANYWHERE = ("nintendo", "neoarc", "antonretro", "moderator")
IMPERSONATION_WORDS = ("admin", "mod", "staff", "official")

_LEET = {"0": "o", "1": "i", "3": "e", "4": "a", "5": "s", "7": "t", "@": "a", "$": "s"}

FALLBACK = "Player"


def _collapse(s):
    out = []
    for c in s:
        if not out or out[-1] != c:
            out.append(c)
    return "".join(out)


def _leet_lower(raw):
    """lower case + leetspeak, separators (space . - _) dropped, repeats kept (NameFilter leetLower)."""
    out = []
    for c in raw:
        c = c.lower() if "A" <= c <= "Z" else c
        c = _LEET.get(c, c)
        if c in " .-_":
            continue
        out.append(c)
    return "".join(out)


def normalise(raw):
    return _collapse(_leet_lower(raw))


def _words_of(name):
    """Words split at spaces; a run of single letters ("s h i t") is joined into one word."""
    out, joined = [], ""
    for w in name.split(" "):
        if not w:
            continue
        if len(w) == 1:
            joined += w
            continue
        if joined:
            out.append(joined)
            joined = ""
        out.append(w)
    if joined:
        out.append(joined)
    return out


def _word_form(w):
    """A word with a trailing number cut off ("Cum42" -> "cum"), leetspeak undone."""
    end = len(w)
    while end > 0 and w[end - 1].isdigit():
        end -= 1
    return _leet_lower(w[:end]) if 0 < end < len(w) else _leet_lower(w)


def _is_word(form, w):
    return form == w or (len(form) > len(w) and _collapse(form) == _collapse(w))


def uploader_id(device_key):
    """The uploader identity the server keeps: 16 hex digits of sha256 over the game's X-Device-Key (a random id per install,
    made on first run and kept in config.json "DeviceKey"). The key itself is never stored. None for a missing / odd key."""
    import hashlib
    if not isinstance(device_key, str) or not (16 <= len(device_key) <= 64):
        return None
    return hashlib.sha256(device_key.encode("utf-8")).hexdigest()[:16]


def check(raw, allow_impersonation=False):
    """(ok, reason): reason is one of "", "length", "characters", "digits", "link", "impersonation", "bad word".
    allow_impersonation (admin.py set-creator, a reserved owner's own uploads): only the impersonation rule is skipped."""
    if not isinstance(raw, str):
        return False, "length"
    name = raw.strip(" ")
    if not (MIN_LEN <= len(name) <= MAX_LEN):
        return False, "length"
    if any(not (c.isascii() and c.isalnum()) and c != " " for c in name):
        return False, "characters"
    if re.search(r"\d{5,}", name.replace(" ", "")):
        return False, "digits"
    flat = _leet_lower(name)
    if any(x in flat for x in ("http", "www", "dotcom", "dotnet", "dotorg")):
        return False, "link"
    n = _collapse(flat)
    if not allow_impersonation and any(_collapse(w) in n for w in IMPERSONATION_ANYWHERE):
        return False, "impersonation"
    words = _words_of(name)
    for w in words:
        form = _word_form(w)
        if not allow_impersonation and any(_is_word(form, imp) for imp in IMPERSONATION_WORDS):
            return False, "impersonation"
    if any(_collapse(w) in n for w in BAD_SUBSTRINGS):
        return False, "bad word"
    for w in words:
        form = _word_form(w)
        if any(_is_word(form, bad) for bad in BAD_WORDS) or any(form.startswith(bad) for bad in BAD_PREFIXES):
            return False, "bad word"
    return True, ""


def allowed(raw):
    return check(raw)[0]


def creator_for_upload(level_creator, player_name, uploader=None, reserved=None):
    """The creator to store: the level file's own if it passes, else the uploader's player name if that passes, else "Player".
    `reserved` maps normalise(name) -> the uploader id that owns it (admin.py reserve-owner): only that uploader may publish
    under it (impersonation words allowed for them, e.g. "AntonRetro"); anybody else using it gets the next choice."""
    reserved = reserved or {}
    for cand in (level_creator, player_name):
        if not isinstance(cand, str):
            continue
        owner = reserved.get(normalise(cand.strip(" ")))
        if owner is not None:
            if uploader and uploader == owner and check(cand, allow_impersonation=True)[0]:
                return cand.strip(" ")
            continue
        if allowed(cand):
            return cand.strip(" ")
    return FALLBACK
