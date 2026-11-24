"""Text rules for anything a player types: length caps, control characters, links, bad words. No accounts yet, so this is the
first line of defence. The word list is server/badwords.txt (one word per line, '#' comments); edit it without touching code."""
import os
import re
import unicodedata

MAX_TITLE = 40
MAX_CREATOR = 24
MAX_DESCRIPTION = 200

_LEET = str.maketrans({"0": "o", "1": "i", "3": "e", "4": "a", "5": "s", "7": "t", "@": "a", "$": "s", "!": "i", "+": "t"})
_LINK = re.compile(
    r"(https?:|ftp:|www\.|://|\bdiscord\.(gg|com)|\bt\.me/|\bbit\.ly|\btinyurl|"
    r"\b[a-z0-9-]{2,}\s?(\.|\(dot\)|\[dot\]|\sdot\s)\s?(com|net|org|io|gg|me|co|xyz|ru|tk|ly|info|biz|app|dev|site|online|link|club)\b)",
    re.I)


class TextError(ValueError):
    pass


def load_words(path=None):
    path = path or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "badwords.txt")
    try:
        with open(path, encoding="utf-8") as f:
            return [w.strip().lower() for w in f if w.strip() and not w.startswith("#")]
    except OSError:
        return []


def _squash(s):
    """Lowercase, no accents, leetspeak undone, only letters: 'f.u_c k' and 'ph' tricks still match the list."""
    s = unicodedata.normalize("NFKD", s).lower().translate(_LEET)
    s = "".join(c for c in s if not unicodedata.combining(c))
    return re.sub(r"[^a-z]", "", s)


def _tokens(s):
    s = unicodedata.normalize("NFKD", s).lower().translate(_LEET)
    return re.findall(r"[a-z]+", "".join(c for c in s if not unicodedata.combining(c)))


class Filter:
    """Entries starting with '=' only match as a whole word (so 'peacock' and 'grape' pass); others match anywhere once
    spaces and punctuation are squeezed out (so 'f u c k' is caught)."""

    def __init__(self, words=None):
        raw = load_words() if words is None else words
        self.whole = {_squash(w[1:]) for w in raw if w.startswith("=") and _squash(w[1:])}
        self.words = [_squash(w) for w in raw if not w.startswith("=") and _squash(w)]

    def clean(self, text, what, maxlen, allow_empty=True):
        """Returns the text trimmed and with control characters removed, or raises TextError with a message for the player."""
        if text is None:
            text = ""
        if not isinstance(text, str):
            raise TextError(f"The {what} must be text.")
        text = "".join(c for c in text if c == "\n" or (c >= " " and unicodedata.category(c) not in ("Cc", "Cf", "Cs")))
        text = re.sub(r"[ \t]+", " ", text).strip()
        if not text and not allow_empty:
            raise TextError(f"The {what} cannot be empty.")
        if len(text) > maxlen:
            raise TextError(f"The {what} is too long (at most {maxlen} characters).")
        if _LINK.search(text):
            raise TextError(f"The {what} cannot contain links.")
        sq = _squash(text)
        if any(w in sq for w in self.words) or any(t in self.whole for t in _tokens(text)):
            raise TextError(f"The {what} contains a word that is not allowed.")
        return text
