"""The update notice: a tiny version.json the game and the web page read, so a new release needs no files on this server.

The file is `<data dir>/version.json` (next to the database). Its shape matches the game's changelog entries (data/ours/changelog.json)
so one set of release notes feeds both:

  {
    "Version": "1.0 Beta 4",         # shown to players; "1.0 Beta 3" < "1.0 Beta 4" < "1.0" < "1.0.1" (see compare_versions)
    "Build": 412,                    # optional: commit count of that release
    "Date": "2026-11-30",
    "Title": "Classic Adventure",
    "Changes": ["short line", "..."],   # <= 12 lines of <= 90 characters
    "Page": "https://github.com/OWNER/REPO/releases/latest",   # the download page the game opens
    "Downloads": {"windows": "https://...", "android": "https://...", "wiiu": "https://..."}   # optional per-platform links
  }

Only https links on an allow-listed host are accepted (a release page is where the player lands, so it must not be a random site).
"""
import json
import os
import re
import time
from urllib.parse import urlparse

MAX_LINES = 12
MAX_LINE_CHARS = 90
PLATFORMS = ("windows", "android", "wiiu", "linux", "mac")
# Where releases may live. A host matches itself and its subdomains. Edit here (and in game/update/UpdateCheck.cpp) to add one.
ALLOWED_HOSTS = ("github.com", "githubusercontent.com", "drive.google.com", "mediafire.com", "antonretro.com", "anthonymicallef.ca",
                 "itch.io", "gamejolt.com", "archive.org")


class VersionError(ValueError):
    pass


def host_allowed(url):
    try:
        u = urlparse(url)
    except ValueError:
        return False
    if u.scheme != "https" or not u.hostname or u.username or u.password or len(url) > 400:
        return False
    h = u.hostname.lower()
    return any(h == a or h.endswith("." + a) for a in ALLOWED_HOSTS)


def _version_key(v):
    """'1.0 Beta 4' -> ((1, 0, 0), 0, 4, 0): numbers first, then 'Beta N' sorts before the plain release."""
    m = re.match(r"^\s*v?(\d+(?:\.\d+)*)\s*(?:(?:beta|b)\s*(?:(\d{1,6})(?:\.(\d{1,6}))?)?)?\s*$", v, re.I)
    if not m:
        return None
    nums = tuple(int(x) for x in m.group(1).split("."))
    nums = nums + (0,) * (3 - len(nums))
    if m.group(2) is None and not re.search(r"beta|b", v, re.I):
        return (nums, 1, 0, 0)           # a final release is newer than any beta of the same number
    return (nums, 0, int(m.group(2) or 0), int(m.group(3) or 0))


def compare_versions(a, b):
    ka, kb = _version_key(a), _version_key(b)
    if ka is None or kb is None:
        raise VersionError("not a version: " + (a if ka is None else b))
    return (ka > kb) - (ka < kb)


def validate(doc):
    """Returns a cleaned copy of a version document, or raises VersionError with a message for the admin."""
    if not isinstance(doc, dict):
        raise VersionError("version.json must be an object")
    out = {}
    v = doc.get("Version")
    if not isinstance(v, str) or not v.strip() or len(v) > 40 or _version_key(v) is None:
        raise VersionError('Version must look like "1.0 Beta 4" or "1.1"')
    out["Version"] = v.strip()
    b = doc.get("Build")
    if b is not None:
        if not isinstance(b, int) or isinstance(b, bool) or not 0 <= b < 10 ** 7:
            raise VersionError("Build must be a whole number")
        out["Build"] = b
    for k, mx in (("Date", 20), ("Title", 60)):
        x = doc.get(k, "")
        if not isinstance(x, str) or len(x) > mx:
            raise VersionError(f"{k} must be text of at most {mx} characters")
        out[k] = x
    ch = doc.get("Changes", [])
    if not isinstance(ch, list) or len(ch) > MAX_LINES or not all(isinstance(c, str) and len(c) <= MAX_LINE_CHARS for c in ch):
        raise VersionError(f"Changes must be at most {MAX_LINES} lines of at most {MAX_LINE_CHARS} characters")
    out["Changes"] = ch
    page = doc.get("Page", "")
    if page and not host_allowed(page):
        raise VersionError("Page must be an https link on an allowed host: " + ", ".join(ALLOWED_HOSTS))
    out["Page"] = page
    dl = doc.get("Downloads", {})
    if not isinstance(dl, dict):
        raise VersionError("Downloads must be an object")
    clean = {}
    for k, url in dl.items():
        if k not in PLATFORMS:
            raise VersionError("Downloads keys can be " + ", ".join(PLATFORMS))
        if not isinstance(url, str) or not host_allowed(url):
            raise VersionError(f"Downloads.{k} must be an https link on an allowed host")
        clean[k] = url
    out["Downloads"] = clean
    if not page and not clean:
        raise VersionError("give a Page or at least one Downloads link")
    return out


class VersionFile:
    """Reads the file on demand (it is tiny), remembering it until the file's modification time changes."""

    def __init__(self, path):
        self.path = path
        self._mtime = None
        self._body = None

    def body(self):
        """The JSON text to serve, or None when there is no (valid) version file."""
        try:
            m = os.path.getmtime(self.path)
        except OSError:
            self._mtime, self._body = None, None
            return None
        if m != self._mtime:
            self._mtime = m
            try:
                with open(self.path, encoding="utf-8") as f:
                    self._body = json.dumps(validate(json.load(f)), ensure_ascii=False)
            except (OSError, ValueError):  # a half-written or invalid file: serve nothing, never crash
                self._body = None
        return self._body


def write(path, doc):
    """Validates and writes atomically (admin.py). Returns the cleaned document."""
    clean = validate(doc)
    clean["Updated"] = time.strftime("%Y-%m-%d %H:%M:%S")
    tmp = path + ".tmp"
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump(clean, f, indent=2, ensure_ascii=False)
        f.write("\n")
    os.replace(tmp, path)
    return clean
