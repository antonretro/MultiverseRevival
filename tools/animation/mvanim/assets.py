"""Loads Mario Multiverse sprites (.sprite JSON + PNG sheets) with per-theme overrides.

The original art is read from a local copy of the game (recovery/data/v7.8/Resources); nothing is copied into git.
"""
import json, os
from functools import lru_cache
from PIL import Image

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', '..', '..', 'recovery', 'data', 'v7.8', 'Resources'))
SPR = os.path.join(ROOT, 'Sprite')
THEMES = os.path.join(ROOT, 'GameThemes')

# Which PNG a sheet uses in the Overworld area, and which .sprite describes it.
SHEETS = {
    'Enemy': ('Enemy', 'EnemyOverworld'),
    'Item': ('Item', 'ItemOverworld'),
    'Effect': ('Effect', 'EffectOverworld'),
    'MapObject': ('MapObject', 'MapObject'),
    'Tile': (None, 'TileOverworld'),
    'Far': (None, 'FarBackgroundOverworld'),
}


ART = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', 'art'))  # our own characters (e.g. NoobBig)


def _find(theme, fname):
    if theme:                # our own game styles (e.g. 'Roblox'): art/themes/<Theme>/<file>
        p = os.path.join(ART, 'themes', theme, fname)
        if os.path.exists(p):
            return p
    p = os.path.join(ART, fname)
    if os.path.exists(p):  # our own art looks the same in every style: he's not from this universe
        return p
    if theme:
        p = os.path.join(THEMES, theme, 'Sprite', fname)
        if os.path.exists(p):
            return p
    p = os.path.join(SPR, fname)
    return p if os.path.exists(p) else None


_KEY = bytes([19, 82, 3, 15, 18, 44, 66, 77])  # recovery/tools/sfmb_json.py (key table @ 0x00797044)


def load_json(path):
    """Plain JSON or "Neoarc's Json Encrypted vX.Y|" + (json XOR key) + md5hex."""
    data = open(path, 'rb').read()
    if data.startswith(b"Neoarc's Json Encrypted"):
        payload = data[data.index(b'|') + 1:-32]
        data = bytes(b ^ _KEY[i % 8] for i, b in enumerate(payload))
    text = data.decode('utf-8-sig', errors='replace')
    if text.lstrip()[:1] != '{':  # old plain-text sprite: one frame per line (engine/assets/Sprite.cpp)
        return {'Frames': [l for l in text.splitlines() if l.strip()]}
    return json.loads(text)


def _num(s):
    return [float(v) for v in str(s).split()]


class Sheet:
    def __init__(self, image, frames, anims):
        self.image = image
        self.frames = frames      # list of (Image crop, ox, oy)
        self.anims = anims        # name -> (list[int], delay)

    def frame(self, i):
        i = max(0, min(int(i), len(self.frames) - 1))
        return self.frames[i]

    def anim(self, name, t, speed=8, default=0):
        a = self.anims.get(name)
        if not a:
            return default
        fr, delay = a
        d = delay or speed
        return fr[(int(t) // d) % len(fr)]


@lru_cache(maxsize=None)
def sheet(name, theme=None):
    """name: a sprite file name ('MarioBig', 'E_Bobomb') or a SHEETS key ('Enemy', 'Tile')."""
    sname, pname = SHEETS.get(name, (name, name))
    png = _find(theme, pname + '.png')
    if png is None:
        raise FileNotFoundError(f'{pname}.png ({theme})')
    img = Image.open(png).convert('RGBA')
    if sname is None:
        return Sheet(img, [], {})
    sp = _find(theme, sname + '.sprite')
    # A theme .png laid out for a theme .sprite: prefer the .sprite that sits next to the png's theme when possible.
    d = load_json(sp)
    frames = []
    for f in d.get('Frames', []):
        if isinstance(f, str):  # 2019 variant / old text format: "x1 y1 x2 y2 ox oy [flag]"
            v = _num(f)
            if len(v) < 6:
                continue
            x1, y1, x2, y2 = [int(round(a)) for a in v[:4]]
            ox, oy = v[4], v[5]
        else:
            x1, y1, x2, y2 = [int(round(v)) for v in _num(f['Rect'])]
            ox, oy = _num(f.get('Offset', '0 0'))[:2]
        frames.append((img.crop((x1, y1, max(x2, x1 + 1), max(y2, y1 + 1))), ox, oy))
    anims = {}
    for a in d.get('NamedAnimations', []) or []:
        fr = [int(v) for v in str(a.get('Frames', '')).split(',') if v.strip() != '']
        if fr:
            anims[a['Name']] = (fr, int(a.get('Delay', 0) or 0))
    return Sheet(img, frames, anims)


@lru_cache(maxsize=None)
@lru_cache(maxsize=None)
def hd_sheet(name, theme):
    """The game's HD texture (<file>@2x.png, double resolution) laid out by the same .sprite, or None. Frames come
    out at 2x size with 2x offsets - the exact double of sheet(name, theme)."""
    if not theme:
        return None
    sname, pname = SHEETS.get(name, (name, name))
    p = os.path.join(THEMES, theme, 'Sprite', pname + '@2x.png')
    if not os.path.exists(p):
        return None
    base = sheet(name, theme)
    img = Image.open(p).convert('RGBA')
    if sname is None:
        return Sheet(img, [], {})
    sp = _find(theme, sname + '.sprite')
    d = load_json(sp)
    frames = []
    for f in d.get('Frames', []):
        if isinstance(f, str):
            v = _num(f)
            if len(v) < 6:
                continue
            x1, y1, x2, y2 = [int(round(a)) for a in v[:4]]
            ox, oy = v[4], v[5]
        else:
            x1, y1, x2, y2 = [int(round(v)) for v in _num(f['Rect'])]
            ox, oy = _num(f.get('Offset', '0 0'))[:2]
        frames.append((img.crop((x1 * 2, y1 * 2, max(x2, x1 + 1) * 2, max(y2, y1 + 1) * 2)), ox * 2, oy * 2))
    return Sheet(img, frames, base.anims)


def tile_hd(theme, tid):
    """A 32 x 32 tile from the HD tile set, or None."""
    sh = hd_sheet('Tile', theme)
    if sh is None:
        return None
    img = sh.image
    cols = img.size[0] // 32
    x, y = (tid % cols) * 32, (tid // cols) * 32
    return img.crop((x, y, x + 32, y + 32))


def tile(theme, tid):
    img = sheet('Tile', theme).image
    cols = img.size[0] // 16
    x, y = (tid % cols) * 16, (tid // cols) * 16
    return img.crop((x, y, x + 16, y + 16))


@lru_cache(maxsize=None)
def settings(theme):
    # ThemeSettings.sfmb_theme first, then .json, like engine/assets/Theme.cpp (tools/orig_theme_io.py)
    import sys
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
    import orig_theme_io
    return orig_theme_io.read_theme_settings(os.path.join(THEMES, theme or 'SMB')) or {}


def sky(theme):
    """The style's ColorSky (0xRRGGBB, engine/assets/Theme.h), default 0x708BFF; else an opaque far-background top pixel."""
    if theme is None:
        return (92, 148, 252)  # SMB1 sky
    c = settings(theme).get('ColorSky')
    if c is None:
        try:
            px = sheet('Far', theme).image.getpixel((2, 2))
            if px[3] == 255:
                return px[:3]
        except FileNotFoundError:
            pass
        c = 0x5C94FC if theme is None else 0x708BFF
    c = int(c) & 0xFFFFFF
    return (c >> 16) & 255, (c >> 8) & 255, c & 255


def has(theme, fname):
    return os.path.exists(os.path.join(THEMES, theme, 'Sprite', fname))


VOICE_DIR = os.path.join(ART, 'sfx', 'voices')


def voices(who, clip):
    """All takes of a character's voice clip: art/sfx/voices/<Who>/<clip>.wav, <clip>2.wav, <clip>_b.mp3 ...
    (several takes = variety: the episode picks one per use)."""
    d = os.path.join(VOICE_DIR, who)
    if not os.path.isdir(d):
        return []
    import re
    # take suffixes: yahoo2, yahoo_2, yahoo-b. (An rstrip of letters once ate the 'a' of 'mamamia' - never again.)
    pat = re.compile(re.escape(clip) + r'([_-]?\d+|[_-][a-z])?', re.I)
    out = []
    for f in sorted(os.listdir(d)):
        stem, ext = os.path.splitext(f)
        if ext.lower() in ('.wav', '.ogg', '.mp3') and pat.fullmatch(stem):
            out.append(os.path.join(d, f))
    return out


def unreachable_voices():
    """Guard: voice files whose own line name can't find them (a lookup bug would silently use blips instead)."""
    import re
    bad = []
    if os.path.isdir(VOICE_DIR):
        for who in os.listdir(VOICE_DIR):
            d = os.path.join(VOICE_DIR, who)
            for f in (os.listdir(d) if os.path.isdir(d) else []):
                stem, ext = os.path.splitext(f)
                if ext.lower() in ('.wav', '.ogg', '.mp3'):
                    line = re.sub(r'([_-]?\d+|[_-][a-z])$', '', stem)
                    if os.path.join(d, f) not in voices(who, line):
                        bad.append(f'{who}/{f}')
    return bad


def sound(name, theme=None):
    for ext in ('.wav', '.ogg', '.mp3'):  # our own sounds first (art/sfx/<Name>.wav|ogg|mp3)
        p = os.path.join(ART, 'sfx', name + ext)
        if os.path.exists(p):
            return p
    if theme:
        for ext in ('.wav', '.ogg', '.mp3'):  # our own game styles' sounds (art/themes/Roblox/Sound/...)
            p = os.path.join(ART, 'themes', theme, 'Sound', name + ext)
            if os.path.exists(p):
                return p
        p = os.path.join(THEMES, theme, 'Sound', name + '.wav')
        if os.path.exists(p):
            return p
    p = os.path.join(ROOT, 'Sound', name + '.wav')
    return p if os.path.exists(p) else None


def bgm(name, theme=None):
    for ext in ('.ogg', '.mp3'):
        if theme:
            p = os.path.join(THEMES, theme, 'BGM', name + ext)
            if os.path.exists(p):
                return p
        p = os.path.join(ROOT, 'BGM', name + ext)
        if os.path.exists(p):
            return p
    return None
