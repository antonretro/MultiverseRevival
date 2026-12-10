"""Episode timeline: actors with keyframed moves, a camera, game-style switches, captions, bubbles, sound and music.

Time is in seconds. World units are game pixels (16 px tiles); y grows downward and an actor's y is its feet.
Every actor method returns the time it finishes, so scripts chain:  t = mario.walk(t, 200); t = mario.jump(t, 260)
"""
import math, os, random
from PIL import Image, ImageDraw
from . import assets as A, world as W, text as X

TICK = 60  # game ticks per second (sprite animation speeds are in ticks)

STYLE_NAMES = {
    None: 'SUPER MARIO BROS.', 'SMB': 'SUPER MARIO BROS.', 'SMB2': 'SUPER MARIO BROS. 2', 'SMB3': 'SUPER MARIO BROS. 3',
    'SMW': 'SUPER MARIO WORLD', 'NSMB': 'NEW SUPER MARIO BROS.', 'NSMBWii': 'NEW SUPER MARIO BROS. Wii',
    'NSMBU': 'NEW SUPER MARIO BROS. U', 'NSMBR': 'NSMB REMASTERED', 'SML2': 'SUPER MARIO LAND 2', 'YoshiIsland': "YOSHI'S ISLAND",
    'WarioLand': 'WARIO LAND', 'WL2': 'WARIO LAND 2', 'MarioInKA': "KIRBY'S ADVENTURE", 'City': 'SUPER MARIO CITY',
    'CandyArcade': 'CANDY ARCADE', 'MarioArcade': 'MARIO BROS. ARCADE', 'SMA4': 'SUPER MARIO ADVANCE 4', 'SMAS': 'SUPER MARIO ALL-STARS',
    'SMBS': 'SUPER MARIO BROS. SPECIAL', 'Roblox': 'ROBLOX', 'SMEW': 'SUPER MARIO EXTRA WORLD', 'SMO': 'SUPER MARIO ODYSSEY 8-BIT',
}

# Enemy / item / effect frame sets on the shared sheets: name -> (frames, ticks per frame)
ENEMY = {
    'goomba': ([0, 1], 16), 'goomba_flat': ([2], 99), 'koopa': ([5, 6], 8), 'koopa_shell': ([7], 99), 'koopa_spin': ([9, 10, 11, 12], 3),
    'redkoopa': ([13, 14], 8), 'redkoopa_shell': ([15], 99), 'spiny': ([21, 22], 8), 'buzzy': ([34, 35], 8), 'piranha': ([45, 46], 8),
    'drybones': ([53, 54], 8), 'blooper': ([59, 60], 12), 'cheep': ([61, 62], 8), 'chomp': ([65, 66], 6), 'lakitu': ([69], 99),
    'bullet': ([85], 99), 'bobomb': ([86, 87], 8), 'thwomp': ([92], 99), 'thwomp_angry': ([94], 99), 'hammerbro': ([96, 97], 10),
    'hammerbro_throw': ([98, 99], 10), 'sledgebro': ([100, 101], 12), 'bowser': ([104, 105], 14), 'bowser_fire': ([106, 107], 10),
    'boo': ([122], 99), 'boo_shy': ([123], 99), 'galoomba': ([168, 169], 16),
}
# Reaction bubbles that also say a voice line (art/sfx/voices/<Who>/<clip>.*), SMG4 style. Silent if not supplied.
BUBBLE_VOICE = {
    '?': 'huh', '?!': 'huh', '!?': 'huh', '??': 'huh', '...': 'huh',
    '!': 'wahoo', '!!': 'wahoo', '!!!': 'nooo',
    'HA HA': 'laugh', 'MAMA MIA': 'mamamia', 'AAAAA!': 'scream', 'OW': 'ouch', 'PHEW': 'yahoo', 'EZ': 'laugh',
    'OOF': 'oof', 'HELLO, MARIO!': 'hellomario', 'HI :)': 'hi', 'HELLO??': 'hi', 'UH OH': 'nooo', 'MARIO?!': 'nooo', 'COOL!': 'yahoo', 'TOAD!!': 'scream',
    "HELLO, I'M VERITY!": 'hi', 'YES!': 'yes', 'EXACTLY!': 'exactly', '6 7!': 'sixseven',
}

def best_clip(who, text):
    """The character's real voice clip that best fits what the bubble says (rule: real voices only, matched to the
    line - never synthesized beeps). Exact lines first (BUBBLE_VOICE), then by meaning; None = stay silent."""
    import re
    u = text.strip().upper()
    if u in BUBBLE_VOICE and A.voices(who, BUBBLE_VOICE[u]):
        return BUBBLE_VOICE[u]
    if not re.search(r'[A-Z0-9]', u):                  # pure punctuation reactions
        if u.startswith('.'):
            return None                                 # '...' is silence
        options = (['huh', 'mamamia'] if '?' in u else []) + ['wahoo', 'yahoo']
    elif re.search(r'\b(HA|HAHA|HEH|LOL|EZ)\b', u):
        options = ['laugh', 'wahoo', 'yahoo']
    elif re.search(r'^NO+\W*$|\b(OH NO|UH OH|HELP|RUN|MY EYES|A{3,}H*)\b', u):
        options = ['scream', 'nooo', 'mamamia']
    elif re.search(r'\b(OW|OUCH|OOF)\b', u):
        options = ['ouch', 'oof', 'nooo']
    elif re.search(r'\b(HI|HELLO|HEY)\b', u):
        options = ['hi', 'wahoo', 'yahoo']
    elif '?' in u:
        options = ['huh', 'mamamia']
    elif '!' in u:
        options = ['wahoo', 'yahoo', 'letsgo']
    else:
        options = ['mamamia', 'letsgo', 'wahoo']
    for c in options:
        if A.voices(who, c):
            return c
    return None


VOICE_REPEAT_MAX = 2      # times one character may say the same voice clip in one video

EXACT_LINES = {'MAMA MIA', 'HELLO, MARIO!', "HELLO, I'M VERITY!", 'YES!', 'EXACTLY!', '6 7!', 'OOF'}


def clip_options(who, text):
    """Every real clip line of this character that fits the bubble, best first (for variety)."""
    import re
    u = text.strip().upper()
    first = best_clip(who, text)
    if first is None:
        return []
    if u in EXACT_LINES and A.voices(who, BUBBLE_VOICE[u]):
        return [first]                                 # the bubble literally says what the clip says
    groups = [['wahoo', 'yahoo', 'letsgo'], ['huh', 'mamamia'], ['laugh', 'wahoo', 'yahoo'], ['scream', 'nooo', 'mamamia'], ['ouch', 'oof', 'nooo'],
              ['hi', 'wahoo', 'yahoo'], ['mamamia', 'letsgo', 'wahoo', 'yahoo']]
    for g in groups:
        if first in g:
            return [first] + [c for c in g if c != first and A.voices(who, c)]
    return [first]


# Styles whose art is shrunk-down 3D renders, not pixel art: scaled up SMOOTHLY (pixel-art styles stay crisp)
HD_STYLES = {'NSMB', 'NSMBWii', 'NSMBU', 'NSMBR'}

# Styles whose Enemy sheet uses another frame layout: borrow a look-alike style's enemies.
ENEMY_STYLE_FALLBACK = {'NSMBU': 'NSMBWii'}

ITEM = {
    'coin': ([1, 13, 14, 13], 4), 'mushroom': ([2], 99), 'oneup': ([3], 99), 'flower': ([4, 5, 6, 7], 4), 'star': ([8, 9, 10], 4),
    'mystery': ([27], 99), 'leaf': ([28], 99), 'weird': ([31], 99), 'big_mushroom': ([54], 99), 'poison': ([74], 99), 'egg': ([16], 99),
}
EFFECT = {
    'coinpop': ([0, 1, 2, 3], 3), 'debris': ([4, 5, 6, 7], 4), 'puff': ([32, 33, 34, 35], 4), 'star_hit': ([40], 99), 'oneup': ([14], 99),
    'boom': ([15, 16, 17, 18], 4), 'sweat': ([43], 99),
    # juice (auto effects + helpers): each style's own look; empty frames fall back to the classic sheet
    'ring': ([88, 89, 90], 3), 'smoke': ([91, 92, 93, 94, 95], 2), 'sparkle': ([46, 47, 48, 49, 50], 2),
    'burst': ([28, 29, 30, 31], 2), 'twinkle': ([126, 127, 128], 3),
}
SCORE_DIGITS = {'1': 8, '2': 9, '4': 10, '5': 11, '8': 12, '0': 13}     # Effect-sheet frames of the score numbers


def ease(u, kind='linear'):
    u = min(1.0, max(0.0, u))
    if callable(kind):
        return kind(u)
    if kind == 'in':
        return u * u
    if kind == 'out':
        return 1 - (1 - u) ** 2
    if kind == 'inout':
        return u * u * (3 - 2 * u)
    if kind == 'back':  # overshoot then settle
        c = 1.7
        return 1 + (c + 1) * (u - 1) ** 3 + c * (u - 1) ** 2
    return u


_FEET = {}


def drive(dur, accel=0.1, stop=0.25):
    """Controller-style walk/run (Anthony: "stop like when you let go of the controller"): speeds up over accel
    seconds, cruises, then slows to a stop over stop seconds. Same distance and same total time as a linear move,
    so every scripted beat that waits for the walk still lands on time."""
    if dur <= 0:
        return lambda u: 1.0
    a, d = accel / dur, stop / dur
    if a + d > 0.8:                                    # short steps: scale both ramps down to fit
        k = 0.8 / (a + d); a, d = a * k, d * k
    v = 1.0 / (1.0 - a / 2 - d / 2)                    # cruise speed that keeps the distance

    def f(u):
        if a > 0 and u < a:
            return v * u * u / (2 * a)
        if d > 0 and u > 1 - d:
            w = 1 - u
            return 1 - v * w * w / (2 * d)
        return v * (a / 2 + (u - a))
    return f


def _feet_fix(img, ox, oy):
    """Framework rule: a character never sinks into the floor. Some style sheets (and our own art) have visible pixels
    below the feet anchor; lift the anchor to the lowest visible row so they stand on the ground. And never float:
    frames with empty rows under the feet (the noob's landing) drop the anchor to the lowest visible row too."""
    k = id(img)
    if k not in _FEET:
        bb = img.getbbox()
        _FEET[k] = bb[3] if bb else 0
    bottom = _FEET[k]
    return (img, ox, bottom) if bottom else (img, ox, oy)


def _step(keys, t, default=None):
    v = default
    for k, val in keys:
        if k <= t:
            v = val
        else:
            break
    return v


def _scale_box(img, box, size, how):
    """img's region box (fractional) scaled to size, placed EXACTLY: whole source pixels are scaled, then the
    fractional camera offset is cut away in output pixels. (Pillow's resize(box=...) rounds a fractional box, which
    drew the ground up to a game pixel off from the characters - the gap under their feet.)"""
    W_, H_ = size
    kx = ky = W_ / (box[2] - box[0])                   # ONE scale for both axes, exactly like the sprites (to_screen):
    bx0, by0 = math.floor(box[0]), math.floor(box[1])  # a view not quite the video's shape used to stretch the ground
    bx1, by1 = math.ceil(box[2]) + 1, math.ceil(box[1] + H_ / ky) + 1   # a few px lower than the feet
    src = img.crop((bx0, by0, bx1, by1))
    if how == 'hd':
        big = _sharp_hd(src, (round((bx1 - bx0) * kx), round((by1 - by0) * ky)))
    else:
        big = src.resize((round((bx1 - bx0) * kx), round((by1 - by0) * ky)), how)
    ox, oy = round((box[0] - bx0) * kx), round((box[1] - by0) * ky)
    return big.crop((ox, oy, ox + W_, oy + H_))


def _sharp_hd(img, size):
    """HD art blown up sharply (Lanczos on premultiplied alpha, so no dark fringes)."""
    return img.convert('RGBa').resize(size, Image.LANCZOS).convert('RGBA')


def sharp_scale(img, size, box=None):
    """Pixel-art scaling rule: whole-number scales stay crisp (nearest); in-between scales (a grow animation, a
    1.6x zoom) are blown up to the next whole scale in crisp pixels, then smoothly shrunk to the exact size - so
    pixels never come out uneven or jittery, and the art lands back crisp at 1x, 2x, 3x."""
    bw, bh = (box[2] - box[0], box[3] - box[1]) if box else img.size
    kx, ky = size[0] / bw, size[1] / bh
    if abs(kx - round(kx)) < 0.01 and abs(ky - round(ky)) < 0.01 and min(kx, ky) >= 1:
        return img.resize(size, Image.NEAREST, box=box)
    up = max(1, math.ceil(max(kx, ky) - 0.01))
    big = img.resize((max(1, round(bw * up)), max(1, round(bh * up))), Image.NEAREST, box=box)
    if big.mode == 'RGBA':
        return big.convert('RGBa').resize(size, Image.BILINEAR).convert('RGBA')
    return big.resize(size, Image.BILINEAR)


class Actor:
    def __init__(self, ep, name, kind, x=0, y=None, z=10, face=1, **kw):
        self.ep, self.name, self.kind, self.z = ep, name, kind, z
        self.who = kw.get('who')            # char: 'Mario' / 'Luigi' / 'Toad'
        self.form = kw.get('form', 'Big')   # char: 'Big', 'Small', 'Weird', 'Giant', 'Fire', ...
        self.species = kw.get('species')    # enemy / item / effect frame set
        self.image = kw.get('image')        # kind 'image'
        self.tid = kw.get('tid')            # kind 'tile'
        y = ep.gy if y is None else y
        self.pos = [(-1e9, -1e9, (lambda u, x=x, y=y: (x, y)))]
        self.anims = [(-1e9, kw.get('anim', 'Idle' if kind == 'char' else self.species))]
        self.faces = [(-1e9, face)]
        self.vis = [(-1e9, kw.get('visible', True))]
        self.flipv = [(-1e9, False)]
        self.scales = []   # (t0, t1, s0, s1, ease)
        self.rots = []     # (t0, t1, r0, r1)
        self.themes = [(-1e9, kw.get('theme', 'world'))]
        self.forms = [(-1e9, self.form)]
        self.alphas = []
        self.attached = []  # (t0, t1, other, dx, dy): rides on another actor (carried, held)
        self.looks = [(-1e9, None)]  # (t, None | dict(kind, who, form, species)): drawn as something else
        self.above = None            # actor this one floats above (pixel speech bubbles)
        self.clamp = False           # keep fully inside the camera view
        ep.actors.append(self)

    # ---- state at time t -------------------------------------------------------------------------------
    def xy(self, t):
        if self.above is not None:      # sit on top of another actor's head, whatever its size/pose
            dx, h = self._anchor()
            sx, sy = self.above.xy(t)
            return sx + dx, sy - h - 1
        for t0, t1, other, dx, dy in self.attached:
            if t0 <= t < t1:
                ox, oy = other.xy(t)
                return ox + dx * other.facing(t), oy + dy
        seg = self.pos[0]
        for s in self.pos:
            if s[0] <= t:
                seg = s
            else:
                break
        t0, t1, f = seg
        u = 1.0 if t1 <= t0 else (t - t0) / (t1 - t0)
        return f(min(1.0, max(0.0, u)))

    def _anchor(self):
        """A bubble's fixed offset from its speaker for its whole life, so walk frames / head bobs never shake the box
        (Anthony: "the box should never shake"). Height = the tallest the speaker gets while the line is up."""
        key = (len(self.above.pos), len(self.vis), len(self.above.scales))
        got = getattr(self, '_anchor_cache', None)
        if got and got[0] == key:
            return got[1]
        on = min((t for t, v in self.vis if v), default=0.0)
        off = max((t for t, v in self.vis if not v), default=on + 2.0)
        hs, dxs = [], []
        for i in range(max(1, int((off - on) * 30))):
            t = on + i / 30
            x0, y0, x1, y1 = self.above.bounds(t, tight=True)
            sx, sy = self.above.xy(t)
            hs.append(sy - y0); dxs.append((x0 + x1) / 2 - sx)
        dxs.sort()
        got = (dxs[len(dxs) // 2], max(hs))
        self._anchor_cache = (key, got)
        return got

    def _ranged(self, keys, t, default):
        v = default
        for t0, t1, a, b, *e in keys:
            if t >= t0:
                u = 1.0 if t1 <= t0 else min(1.0, (t - t0) / (t1 - t0))
                v = a + (b - a) * ease(u, e[0] if e else 'linear')
        return v

    def scale(self, t):
        return self._ranged(self.scales, t, 1.0)

    def rot(self, t):
        return self._ranged(self.rots, t, 0.0)

    def alpha(self, t):
        return self._ranged(self.alphas, t, 1.0)

    def theme(self, t):
        th = _step(self.themes, t)
        return self.ep.theme_at(t) if th == 'world' else th

    # ---- building moves -----------------------------------------------------------------------------------
    def _seg(self, t0, t1, f):
        self.pos.append((t0, t1, f))
        self.pos.sort(key=lambda s: s[0])

    def at(self, t, x=None, y=None, anim=None, face=None):
        cx, cy = self.xy(t)
        x = cx if x is None else x
        y = cy if y is None else y
        self._seg(t, t, lambda u: (x, y))
        if anim is not None:
            self.set_anim(t, anim)
        if face is not None:
            self.face(t, face)
        return t

    def move(self, t, dur, x=None, y=None, kind='linear', anim=None, face=None, arc=0.0):
        x0, y0 = self.xy(t)
        x1 = x0 if x is None else x
        y1 = y0 if y is None else y
        self._seg(t, t + dur, lambda u: (x0 + (x1 - x0) * ease(u, kind),
                                         y0 + (y1 - y0) * ease(u, kind) - arc * 4 * u * (1 - u)))
        if anim is not None:
            self.set_anim(t, anim)
        if face is not None:
            self.face(t, face)
        elif x1 != x0 and self.kind in ('char', 'enemy'):
            self.face(t, 1 if x1 > x0 else -1)
        return t + dur

    def walk(self, t, x, speed=60, anim=None, end_anim='Idle', face=None):
        x0, _ = self.xy(t)
        dur = abs(x - x0) / speed if speed else 0
        if anim is None:
            look = _step(self.looks, t)
            k = look['kind'] if look else self.kind
            anim = ('Walk' if speed <= 90 else 'Run') if k == 'char' else ((look and look['species']) or self.species)
        look_ = _step(self.looks, t)
        if (look_['kind'] if look_ else self.kind) == 'char':
            # people speed up and slow down like the games; ending in a stop (end_anim) = ease into it, and runs
            # take a little longer to stop than walks. No stop ramp when the walk flows straight into something else.
            stop = (0.3 if speed > 90 else 0.18) if end_anim else 0.0
            kind = drive(dur, accel=0.1 if speed > 90 else 0.06, stop=stop)
        else:
            kind = 'linear'                            # enemies plod at a steady pace, like in the games
        end = self.move(t, dur, x=x, anim=anim, face=face, kind=kind)
        self.ep.walk_log.append((t, end, abs(x - x0), anim, self))   # checked: long slow walks should be runs
        # Run start / skid smoke is off: it read as too much dust (Anthony).
        look = _step(self.looks, t)
        if (look['kind'] if look else self.kind) == 'char' and end_anim:
            if anim == 'Run' and dur > 0.6:            # slowing down: feet go from the run to the walk cycle
                self.set_anim(end - 0.18, 'Walk')
            self.set_anim(end, end_anim)
        return end

    def jump(self, t, x=None, h=48, dur=0.6, y=None, sfx='JumpBig', land='Idle', spin=False):
        x0, y0 = self.xy(t)
        x1 = x0 if x is None else x
        y1 = y0 if y is None else y
        h = self._clear_h(t, x0, y0, x1, y1, h, dur)
        if h > 12:
            self.ep.event_log.append((t + dur / 2, 'jump', self))       # rule: heads stop at the underside of blocks, never pass through
        self._seg(t, t + dur, lambda u: (x0 + (x1 - x0) * u, y0 + (y1 - y0) * u - h * 4 * u * (1 - u)))
        if x1 != x0:
            self.face(t, 1 if x1 > x0 else -1)
        look = _step(self.looks, t)
        if (look['kind'] if look else self.kind) == 'char':
            self.set_anim(t, 'SpinJump' if spin else 'Jump')
            if not spin:
                self.set_anim(t + dur / 2, 'JumpDown')
            if land:
                self.set_anim(t + dur, land)
        lv_ = self.ep.level_at(t)
        on_ground = lv_ is not None and lv_.floor_y(x1) is not None and abs(lv_.floor_y(x1) - y1) < 2
        if self.kind == 'char' and land and (h >= 64 or y1 - y0 >= 48) and on_ground and self.ep.auto_fx:   # long falls only: two dust puffs
            for dx in (-7, 7):                         # (a ring read as weird; dust on every hop was too much - Anthony)
                self.ep.effect(t + dur, 'puff', x1 + dx, y1 - 2, dur=0.25, log=False)
        if sfx:                                        # a character from elsewhere keeps his own sounds (noob = Roblox)
            self.ep.sfx(t, sfx, theme=getattr(self, 'sound_theme', None) or self.theme(t))
            if self.ep.auto_voices and self.kind == 'char' and self.who and A.voices(self.who, 'jump'):
                self.ep.voice(self, t, 'jump', vol=0.6)
        return t + dur

    def _clear_h(self, t, x0, y0, x1, y1, h, dur=0.6):
        """Lowers a jump's arc until the body never enters a solid tile or block (bumping the underside is fine)."""
        if self.kind not in ('char', 'enemy') or h <= 0 or not getattr(self, 'solid_jumps', True):
            return h
        try:
            bx0, by0, bx1, by1 = self.bounds(t, tight=True)
            bh = by1 - by0
            if self.kind == 'char':                    # measure in the Jump pose too (a raised fist is taller)
                saved = list(self.anims)
                for pose in ('Jump', 'JumpDown', 'SpinJump'):
                    self.anims[:] = saved + [(t, pose)]
                    self.anims.sort(key=lambda k: k[0])
                    try:
                        for dt in (1e-6, 0.05, 0.1, 0.15, dur * 0.4, dur * 0.6, dur * 0.8):   # style switches mid-jump
                            j = self.bounds(t + dt, tight=True)
                            bh = max(bh, j[3] - j[1])
                    except Exception:
                        pass
                self.anims[:] = saved
                bh += 1
        except Exception:
            return h
        hw = max(1.0, (bx1 - bx0) / 2 - 2)
        lv = self.ep.level_at(t)
        blocks = [b.bounds(t) for b in self.ep.actors if b.kind == 'tile' and b.visible(t)]

        def hits(hh):
            for i in range(1, 40):
                u = i / 40
                x = x0 + (x1 - x0) * u
                y = y0 + (y1 - y0) * u - hh * 4 * u * (1 - u)
                top, bot = y - bh + 2, y - 2
                if lv is not None:
                    for tx in range(int(math.floor((x - hw) / 16)), int(math.floor((x + hw) / 16)) + 1):
                        for ty in range(int(math.floor(top / 16)), int(math.floor(bot / 16)) + 1):
                            if 0 <= tx < lv.w and 0 <= ty < lv.h and lv.grid[ty][tx]:
                                return True
                for c0, d0, c1, d1 in blocks:
                    if min(x + hw, c1) - max(x - hw, c0) > 0 and min(bot, d1) - max(top, d0) > 0:
                        return True
            return False

        if not hits(h) or hits(0):                    # clear already, or starting inside something: leave it
            return h
        lo, hi = 0.0, h
        for _ in range(12):
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if not hits(mid) else (lo, mid)
        return lo

    def hop(self, t, h=8, dur=0.25, sfx=None):
        """Small surprised hop in place. Lands back in the pose it had (rule: no jump pose left on the ground)."""
        before = _step(self.anims, t - 1e-6)
        if not isinstance(before, str) or before in ('Jump', 'JumpDown', 'Fall', 'SpinJump'):
            before = 'Idle'
        return self.jump(t, h=h, dur=dur, sfx=sfx, land=before)

    def shiver(self, t, dur=0.5, amp=1.5, rate=30):
        x0, y0 = self.xy(t)
        self._seg(t, t + dur, lambda u: (x0 + (amp * math.sin(u * dur * rate * 6.283) if u < 1 else 0), y0))
        return t + dur

    def knock(self, t, dx=24, sfx='Kicked'):
        """Knocked away: pops up, flips upside down, falls off screen."""
        x0, y0 = self.xy(t)
        self._seg(t, t + 1.6, lambda u: (x0 + dx * u, y0 - 40 * math.sin(min(u * 3, 1) * math.pi / 2) + 320 * max(0, u - 0.25) ** 2))
        self.flipv.append((t, True))
        if sfx:
            self.ep.sfx(t, sfx)
        return t + 1.6

    def ride(self, t0, t1, other, dx=0, dy=-28):
        """Stick to another actor from t0 to t1 (carried over a head, held). After t1 the actor stays where it was."""
        self.attached.append((t0, t1, other, dx, dy))
        x, y = other.xy(t1)
        self._seg(t1, t1, lambda u, x=x + dx * other.facing(t1), y=y + dy: (x, y))
        return t1

    def become(self, t, kind=None, who=None, form='Big', species=None, anim=None):
        """Draw this actor as another thing from t (kind 'char'/'enemy'/'item'); become(t) with no kind = itself again."""
        look = None if kind is None else {'kind': kind, 'who': who, 'form': form, 'species': species}
        self.looks.append((t, look)); self.looks.sort(key=lambda k: k[0])
        self.set_anim(t, anim if anim is not None else ('Idle' if (kind or self.kind) == 'char' else (species or self.species)))
        return t

    def set_anim(self, t, a):
        self.anims.append((t, a))
        self.anims.sort(key=lambda k: k[0])
        return t

    def set_form(self, t, form):
        self.forms.append((t, form))
        self.forms.sort(key=lambda k: k[0])
        if self.kind == 'char' and self.ep.auto_fx and not str(form).startswith('Star') and t > 0:
            self.ep.sparkles(t, self, n=3)
        return t

    def facing(self, t):
        for start, end, carrier, _, _ in self.attached:
            if start <= t < end:
                return carrier.facing(t)
        return _step(self.faces, t)

    def face(self, t, d):
        self.faces.append((t, d))
        self.faces.sort(key=lambda k: k[0])
        return t

    def show(self, t):
        self.vis.append((t, True)); self.vis.sort(key=lambda k: k[0]); return t

    def hide(self, t):
        self.vis.append((t, False)); self.vis.sort(key=lambda k: k[0]); return t

    def grow(self, t, dur, s0, s1, kind='back'):
        self.scales.append((t, t + dur, s0, s1, kind)); self.scales.sort(key=lambda k: k[0])
        if self.kind in ('char', 'enemy') and s1 > s0 * 1.05 and s0 > 0.05 and self.ep.auto_fx:
            self.ep.sparkles(t + dur * 0.5, self)          # growing = power-up glints
        return t + dur

    def spin(self, t, dur, turns=1.0, r0=0.0):
        self.rots.append((t, t + dur, r0, r0 + 360 * turns)); self.rots.sort(key=lambda k: k[0]); return t + dur

    def fade(self, t, dur, a0, a1):
        self.alphas.append((t, t + dur, a0, a1)); self.alphas.sort(key=lambda k: k[0]); return t + dur

    def lock_theme(self, t, theme):
        """Keep this actor drawn in one style ('world' = follow the world again)."""
        self.themes.append((t, theme)); self.themes.sort(key=lambda k: k[0]); return t

    def flip_upside(self, t, v=True):
        self.flipv.append((t, v)); self.flipv.sort(key=lambda k: k[0]); return t

    # ---- drawing ------------------------------------------------------------------------------------------
    def sprite(self, t):
        """(image, ox, oy) at time t, unflipped and unscaled."""
        theme = self.theme(t)
        a = _step(self.anims, t)
        ticks = int(t * TICK)
        look = _step(self.looks, t)
        kind = look['kind'] if look else self.kind
        species = look['species'] if look and look['species'] else self.species
        if kind == 'char':
            form = look['form'] if look else _step(self.forms, t)
            who = look['who'] if look else self.who
            if not isinstance(a, (str, tuple)):
                a = 'Idle'
            sh = A.sheet(f'{who}{form}', theme)
            if isinstance(a, tuple):
                frames, d = a
                i = frames[(ticks // d) % len(frames)]
            else:
                fr_d = sh.anims.get(a)
                if fr_d and fr_d[1] and fr_d[1] < 4 and len(fr_d[0]) > 1:
                    # some sheets time a walk/run cycle at 1-2 ticks (SMW Luigi's Run): at 60 FPS every frame is a new
                    # picture and his legs blur (Anthony: "why does Luigi run so fast"). Floor it at 4 ticks.
                    i = fr_d[0][(ticks // 4) % len(fr_d[0])]
                else:
                    i = sh.anim(a, ticks, speed=7)
            self._ref = (f'{who}{form}', theme, i)
            return _feet_fix(*sh.frame(i))
        if kind in ('enemy', 'item', 'effect'):
            if kind == 'enemy':
                theme = ENEMY_STYLE_FALLBACK.get(theme, theme)
            table = {'enemy': ENEMY, 'item': ITEM, 'effect': EFFECT}[kind]
            sheet = {'enemy': 'Enemy', 'item': 'Item', 'effect': 'Effect'}[kind]
            frames, d = (a if isinstance(a, tuple) else table[a] if a in table else table[species])
            if kind == 'effect':                       # effects play from their first frame when they appear
                shown = [k for k, v in self.vis if v and k <= t]
                ticks = int((t - (max(shown) if shown else 0)) * TICK)
                i = frames[min(ticks // d, len(frames) - 1)] if len(frames) > 1 and d < 99 else frames[0]
                fr = A.sheet(sheet, theme).frame(i)
                self._ref = (sheet, theme, i)
                if fr[0].getbbox() is None:            # this style has no such effect: the classic one
                    fr = A.sheet(sheet, None).frame(i)
                    self._ref = None
                return fr
            i = frames[(ticks // d) % len(frames)]
            fr = A.sheet(sheet, theme).frame(i)
            self._ref = (sheet, theme, i)
            return _feet_fix(*fr) if kind == 'enemy' else fr
        if kind == 'tile':
            tid = a if isinstance(a, int) else (a[0][(ticks // a[1]) % len(a[0])] if isinstance(a, tuple) else self.tid)
            return A.tile(theme, tid), 8, 16
        if kind == 'image':
            img = a if isinstance(a, Image.Image) else self.image
            return img, img.size[0] / 2, img.size[1]
        raise ValueError(self.kind)

    def sprite_hd(self, t):
        """The same frame as sprite(t) from the game's HD (@2x) texture - (image, ox, oy) at double size - or None."""
        self._ref = None
        img, ox, oy = self.sprite(t)
        ref = getattr(self, '_ref', None)
        if not ref:
            return None
        sh = A.hd_sheet(ref[0], ref[1])
        if sh is None or ref[2] >= len(sh.frames):
            return None
        return sh.frame(ref[2])[0], ox * 2, oy * 2

    def visible(self, t):
        return _step(self.vis, t)

    def bounds(self, t, tight=False):
        """World box of the sprite at t. tight=True: only its visible pixels (frames can have empty padding)."""
        img, ox, oy = self.sprite(t)
        s = self.scale(t)
        x, y = self.xy(t)
        if tight:
            bb = img.getbbox() or (0, 0, img.size[0], img.size[1])
            if self.facing(t) < 0:
                bb = (img.size[0] - bb[2], bb[1], img.size[0] - bb[0], bb[3])
                ox = img.size[0] - ox
            return x + (bb[0] - ox) * s, y + (bb[1] - oy) * s, x + (bb[2] - ox) * s, y + (bb[3] - oy) * s
        return x - ox * s, y - oy * s, x + (img.size[0] - ox) * s, y + (img.size[1] - oy) * s


class Episode:
    def __init__(self, title, view=(384, 216), out=(1920, 1080), fps=60, gy=192, level=None):
        self.title, self.view, self.out, self.fps, self.gy = title, view, out, fps, gy
        self.actors = []
        self.theme_keys = [(-1e9, None)]
        self.level_keys = [(-1e9, level)]
        self.cam = []            # (t0, t1, (cx0, cy0, z0), (cx1, cy1, z1), ease)
        self.cam_follow = []     # (t0, t1, actor, dx)
        self.shakes = []         # (t0, t1, amp)
        self.flashes = []        # (t0, dur, color)
        self.glitches = []       # (t0, dur)
        self.overlays = []       # (t0, t1, fn(img, t, ep), z)
        self.sounds = []         # (t, path, vol)
        self.music_keys = []     # (t, path or None, vol, offset)
        self.jumps = [(-1e9, 0)]
        self.hud_on = [(-1e9, False)]
        self.length = 0
        self.bg_override = []    # (t, color) solid background (for black limbo / end card)
        self.freeze = []         # (t0, t1): hold the frame drawn at t0
        self.hud_label = 'JUMPS'
        self.overlap_ok = []     # (t0, t1) intentional overlaps, for mvanim.check
        self.allowed = []        # (t0, t1, kinds) intentional moments, for mvanim.check
        self.missing_voices = set()   # voice clips the script asks for that aren't in art/sfx/voices yet
        self._voice_count = {}
        self.auto_voices = True  # characters say their 'jump' clip when they jump, if one exists
        self.event_log = []      # (t, what, actor): jumps, block hits, effects - must happen on camera
        self.auto_fx = True      # automatic juice: run dust, landing rings, power-up sparkles
        self._clip_times = {}    # who -> {line: last time heard} (variety)
        self._last_clip = {}     # who -> the last voice line used (variety: never the same twice in a row)
        self.bubble_voices = []  # (t0, t1, clip path, speaker, text): the bubble must show the whole spoken line
        self.sfx_log = []        # (t, sound name)
        self.walk_log = []       # (t0, t1, distance, anim, actor): every walk, for the slow_walk check
        self.speech = []         # (t, speaker, path, vol): bubble voices, heard only if the speaker is on camera
        self.blips = True        # speech bubbles babble in each character's synthesized voice (mvanim.blips)
        self.blip_vol = 0.45
        self.caption_boxes = []  # (t0, t1, box(ep), text), for mvanim.check
        self.hud_style = True    # show the current game's name pill
        self.cam_set(0, view[0] / 2, self.base_cy)

    # ---- world ----------------------------------------------------------------------------------------------
    def theme_at(self, t):
        return _step(self.theme_keys, t)

    def level_at(self, t):
        return _step(self.level_keys, t)

    def set_theme(self, t, theme):
        self.theme_keys.append((t, theme)); self.theme_keys.sort(key=lambda k: k[0]); return t

    def set_level(self, t, level):
        self.level_keys.append((t, level)); self.level_keys.sort(key=lambda k: k[0]); return t

    def switch(self, t, theme, music='Overworld', sfx='MagicBlast', count=True, flash=True, music_vol=0.55, music_offset=0.0):
        """The episode's core gag: the whole game changes style at t."""
        self.set_theme(t, theme)
        if flash:
            self.flash(t, 0.22)
            self.glitch(t - 0.05, 0.25)
        if sfx:
            self.sfx(t, sfx, vol=0.7)
        if music:
            self.music(t, music, theme=theme, vol=music_vol, offset=music_offset)
        if count:
            self.jumps.append((t, _step(self.jumps, t) + 1))
            self.jumps.sort(key=lambda k: k[0])
        return t

    # ---- actors ---------------------------------------------------------------------------------------------
    def char(self, name, who, x, form='Big', **kw):
        return Actor(self, name, 'char', x=x, who=who, form=form, **kw)

    def enemy(self, name, species, x, **kw):
        return Actor(self, name, 'enemy', x=x, species=species, **kw)

    def item(self, name, species, x, y=None, **kw):
        return Actor(self, name, 'item', x=x, y=y, species=species, **kw)

    def effect(self, t, species, x, y, dur=0.3, z=30, log=True, **kw):
        a = Actor(self, f'fx{t:.2f}', 'effect', x=x, y=y, species=species, z=z, visible=False, **kw)
        a.show(t); a.hide(t + dur)
        if log:                                        # auto 'juice' effects are decoration, not story events
            self.event_log.append((t + min(dur, 0.1) / 2, f'{species} effect', a))
        return a

    def score(self, t, x, y, n=100, dur=0.7):
        """A score pop-up ('100', '200'...) in the style's own digits, floating up like in the games."""
        theme = self.theme_at(t)
        digs = []
        for ch in str(n):
            f = A.sheet('Effect', theme).frame(SCORE_DIGITS[ch])[0]
            if f.getbbox() is None:
                f = A.sheet('Effect', None).frame(SCORE_DIGITS[ch])[0]
            digs.append(f.crop(f.getbbox()))
        w = sum(d.size[0] for d in digs) + len(digs) - 1
        h = max(d.size[1] for d in digs)
        img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        xx = 0
        for d in digs:
            img.alpha_composite(d, (xx, h - d.size[1])); xx += d.size[0] + 1
        a = Actor(self, f'score{t:.2f}', 'image', x=x, y=y, image=img, z=31, visible=False)
        a.show(t); a.move(t, dur, y=y - 18, kind='out'); a.hide(t + dur)
        return a

    def sparkles(self, t, actor, n=4, dur=0.35):
        """Power-up glints around an actor (the style's own sparkle)."""
        last = getattr(actor, '_sparkled', -9)
        if abs(t - last) < 0.6:                        # form flickers (5 quick swaps) = one burst of glints
            return
        actor._sparkled = t
        x0, y0, x1, y1 = actor.bounds(t, tight=True)
        rnd = random.Random(int(t * 997) + n)
        for i in range(n):
            self.effect(t + i * 0.06, 'sparkle', rnd.uniform(x0, x1), rnd.uniform(y0, y1), dur=dur, log=False)

    def block(self, name, x_tile, y_tile, kind='question', z=5):
        tid = {'question': (W.QUESTION_ANIM, 8), 'brick': 1, 'used': 5, 'hard': 6}[kind]
        return Actor(self, name, 'tile', x=x_tile * 16 + 8, y=(y_tile + 1) * 16, anim=tid, z=z)

    def bump(self, blk, t, to='used'):
        x, y = blk.xy(t)
        blk.move(t, 0.06, y=y - 6, kind='out'); blk.move(t + 0.06, 0.08, y=y, kind='in')
        if to:
            blk.set_anim(t, {'used': 5, 'brick': 1}[to])
        self.sfx(t, 'HitBlock')
        self.event_log.append((t, 'block hit', blk))
        return t + 0.14

    # ---- camera & effects -------------------------------------------------------------------------------------
    def cam_set(self, t, cx, cy=None, z=1.0):
        if cy is None:  # keep the ground at its usual place on screen for this zoom
            cy = self.gy - (self.gy - self.base_cy) / z
        self.cam.append((t, t, (cx, cy, z), (cx, cy, z), 'linear')); self.cam.sort(key=lambda k: k[0]); return t

    def cam_move(self, t, dur, cx=None, cy=None, z=None, kind='inout'):
        c0 = self.camera_raw(t)
        if cy is None and z is not None and z != c0[2]:
            cy = self.gy - (self.gy - c0[1]) * c0[2] / z
        c1 = (c0[0] if cx is None else cx, c0[1] if cy is None else cy, c0[2] if z is None else z)
        self.cam.append((t, t + dur, c0, c1, kind)); self.cam.sort(key=lambda k: k[0]); return t + dur

    def _clear_edges(self, t, cx, z, keep, margin=4):
        """Rule (Anthony): nobody stands half in the shot. Nudge a camera centre so every other character is fully in
        or fully out of the frame, keeping `keep` (the subject) well inside. Returns the new centre x."""
        vw = self.view[0] / z
        for _ in range(4):
            L, R = cx - vw / 2, cx + vw / 2
            moved = False
            for a in self.actors:
                if a is keep or a.kind not in ('char', 'enemy') or not a.visible(t):
                    continue
                b0, _, b1, _ = a.bounds(t, tight=True)
                for edge, sign in ((L, 1), (R, -1)):
                    if b0 < edge < b1:
                        k0, _, k1, _ = keep.bounds(t, tight=True)
                        out_ = cx + ((b1 - edge) + margin if sign > 0 else -((edge - b0) + margin))   # push them out
                        in_ = cx - ((edge - b0) + margin if sign > 0 else -((b1 - edge) + margin))    # or bring in
                        for c in (in_, out_):                    # bring them in if the subject still fits
                            if c - vw / 2 + 8 <= k0 and k1 <= c + vw / 2 - 8:
                                cx, moved = c, True
                                break
                if moved:
                    break
            if not moved:
                break
        return cx

    def zoom_on(self, t, dur, actor, z=2.0, hold=None, back=0.25, dy=-16):
        """Punch-in on an actor (reaction shots)."""
        x, y = actor.xy(t)
        c0 = self.camera_raw(t)
        x = self._clear_edges(t + 0.12, x, z, actor)
        self.cam_move(t, 0.12, cx=x, cy=y + dy, z=z, kind='out')
        if hold is not None:
            self.cam_move(t + 0.12 + hold, back, cx=c0[0], cy=c0[1], z=c0[2])
            return t + 0.12 + hold + back
        return t + 0.12

    def focus(self, t, actors, dur=0.5, pad=36, zmin=1.0, zmax=2.2, kind='inout'):
        """Rule: when some characters interact, frame THEM - pan and zoom so exactly that group fills the shot (with
        room around it), e.g. Verity + Mario + the Goombas. Uses where they'll be when the move ends."""
        te = t + dur
        boxes = [a.bounds(te, tight=True) for a in actors if a.visible(te)]
        if not boxes:
            return t
        x0 = min(b[0] for b in boxes) - pad; x1 = max(b[2] for b in boxes) + pad
        y0 = min(b[1] for b in boxes) - pad
        z = max(zmin, min(zmax, self.view[0] / max(1.0, x1 - x0), self.view[1] / max(1.0, (self.gy + 8) - y0)))
        return self.cam_move(t, dur, cx=(x0 + x1) / 2, z=z, kind=kind)

    def follow(self, t0, t1, actor, dx=0, lead=0):
        self.cam_follow.append((t0, t1, actor, dx)); return t1

    def camera_raw(self, t):
        seg = None
        for s in self.cam:
            if s[0] <= t:
                seg = s
        t0, t1, c0, c1, k = seg
        u = 1.0 if t1 <= t0 else ease((t - t0) / (t1 - t0), k)
        return tuple(a + (b - a) * u for a, b in zip(c0, c1))

    def camera(self, t, shake=True):
        cx, cy, z = self.camera_raw(t)
        for t0, t1, actor, dx in self.cam_follow:
            if t0 <= t < t1:
                ax, _ = actor.xy(t)
                cx = ax + dx
        lv = self.level_at(t)
        vw = self.view[0] / z
        if lv is not None:
            cx = min(max(cx, vw / 2), lv.w * 16 - vw / 2)
        # rule (Anthony): the ground is a thin strip at the bottom, like the real games - zooms never push the
        # ground line up the screen. Ground line at least 82% (landscape) / 80% (portrait) of the way down.
        vh = self.view[1] / z
        low = 0.80 if self.view[1] > self.view[0] else 0.82
        cy = min(cy, self.gy + vh / 2 - low * vh)
        for t0, t1, amp in (self.shakes if shake else ()):
            if t0 <= t < t1:
                k = (t1 - t) / (t1 - t0)
                cx += amp * k * math.sin(t * 91.0)
                cy += amp * k * math.cos(t * 77.0)
        return cx, cy, z

    def bubble_place(self, a, t, ox, oy, size):
        """Where a speech bubble goes in the picture: (px, py) in view pixels from the top left of the STEADY camera
        (no screen shake), kept on screen; plus how far it was pushed sideways. The renderer and the checker share this."""
        cx, cy, z = self.camera(t, shake=False)
        vw, vh = self.view[0] / z, self.view[1] / z
        x, y = a.xy(t)
        s = a.scale(t)
        px, py = x - ox * s - (cx - vw / 2), y - oy * s - (cy - vh / 2)
        px0 = px
        px = min(max(px, 1), vw - 1 - size[0] * s)
        py = max(py, 1)
        return px, py, px0 - px, vw

    def shake(self, t, dur=0.3, amp=4):
        self.shakes.append((t, t + dur, amp)); return t

    def flash(self, t, dur=0.2, color=(255, 255, 255), strength=0.85):
        self.flashes.append((t, dur, color, strength)); return t

    def glitch(self, t, dur=0.25):
        self.glitches.append((t, dur)); return t

    def overlay(self, t0, t1, fn, z=50):
        self.overlays.append((t0, t1, fn, z)); return t1

    def allow(self, t0, t1, *kinds):
        """Mark an intentional moment for the glitch checker (mvanim.check): only these kinds, or all if none given."""
        self.allowed.append((t0, t1, kinds)); return t1

    def conversation(self, t0, t1, side_a, side_b):
        """Two groups talking to each other from t0 to t1: whoever speaks, everyone faces the OTHER group (teammates
        never turn to look at their own side's speaker). Without this, groups are found automatically."""
        self.__dict__.setdefault('conversations', []).append((t0, t1, list(side_a), list(side_b))); return t1

    def allow_overlap(self, t0, t1):
        """Mark a moment where characters are meant to overlap (stomp, carry, touching): the coverage check skips it."""
        self.overlap_ok.append((t0, t1)); return t1

    def hold(self, t0, t1):
        self.freeze.append((t0, t1)); return t1

    def solid_bg(self, t, color):
        self.bg_override.append((t, color)); self.bg_override.sort(key=lambda k: k[0]); return t

    def count(self, t, by=1):
        """Bump the HUD counter without changing the game style."""
        self.jumps.append((t, _step(self.jumps, t) + by)); self.jumps.sort(key=lambda k: k[0]); return t

    def set_jumps(self, t, n):
        self.jumps.append((t, n)); self.jumps.sort(key=lambda k: k[0]); return t

    @property
    def base_cy(self):
        """Camera centre y that puts the ground line at the usual height for this view (landscape or portrait)."""
        portrait = self.view[1] > self.view[0]
        return self.gy - self.view[1] * (0.24 if portrait else -0.5) + (0 if portrait else -self.view[1] + 32)

    def cam_left(self, t, x_left, z=1.0):
        return self.cam_set(t, x_left + self.view[0] / 2, self.base_cy, z)

    def hud(self, t, on=True):
        self.hud_on.append((t, on)); self.hud_on.sort(key=lambda k: k[0]); return t

    # ---- text -------------------------------------------------------------------------------------------------
    def caption(self, t0, t1, text, pos='top', size=None, color=X.WHITE, font='black', pop=True, y=None):
        size = size or int(self.out[1] * (0.058 if self.out[0] > self.out[1] else 0.036))
        maxw = int(self.out[0] * 0.9)

        def fn(img, t, ep, text=text):
            lab = X.label(text, size, color, font, max_w=maxw)
            u = (t - t0) / 0.18
            s = (1.35 - 0.35 * ease(u, 'out')) if pop and u < 1 else 1.0
            a = min(1.0, (t1 - t) / 0.12) if t1 - t < 0.12 else 1.0
            H = ep.out[1]
            if ep.out[1] > ep.out[0]:  # portrait: keep clear of the Shorts banner and HUD
                spots = {'top': H * 0.35, 'upper': H * 0.41, 'center': H * 0.47, 'bottom': H * 0.84}
            else:
                spots = {'top': H * 0.17, 'upper': H * 0.28, 'center': H * 0.45, 'bottom': H * 0.86}
            cy = y if y is not None else spots[pos]
            X.paste_center(img, X.scaled(lab, s), ep.out[0] / 2, cy, a)
        def box(ep, text=text):
            lab = X.label(text, size, color, font, max_w=maxw)
            H = ep.out[1]
            spots = ({'top': H * 0.35, 'upper': H * 0.41, 'center': H * 0.47, 'bottom': H * 0.84} if ep.out[1] > ep.out[0]
                     else {'top': H * 0.17, 'upper': H * 0.28, 'center': H * 0.45, 'bottom': H * 0.86})
            cy = y if y is not None else spots[pos]
            return (ep.out[0] / 2 - lab.size[0] / 2, cy - lab.size[1] / 2, ep.out[0] / 2 + lab.size[0] / 2, cy + lab.size[1] / 2)
        self.caption_boxes.append((t0, t1, box, text))
        return self.overlay(t0, t1, fn, z=60)

    def emote(self, actor, t0, t1, text='!', size=None, fill=(255, 255, 255, 255), color=X.BLACK, hires=False,
              offscreen=False, silent=False, voice=None):
        """Reaction bubble above an actor. Default: drawn as game-resolution pixel art in the game's own font, so it
        zooms and scales with the scene. hires=True = the old smooth overlay."""
        # Rule (Anthony): ONE bubble at a time. A new line waits until the one before has been SAID (its voice clip,
        # or long enough to read), then that bubble closes and this one opens. Lines whose sound is played
        # separately (silent=True, e.g. a song) never move: they close whatever is up instead.
        t0, t1 = self._bubble_slot(t0, t1, fixed=silent)
        said = t0 + min(2.0, 0.7 + 0.06 * len(text))    # no voice: up at least long enough to read
        if actor.kind in ('char', 'enemy') and not silent:   # bubbles speak (silent: the voice is played separately)
            look = _step(actor.looks, t0)
            kind = look['kind'] if look else actor.kind
            who = look['who'] if look else actor.who
            if kind == 'enemy':
                sp = ((look['species'] if look else actor.species) or '').lower()
                who = ('Bowser' if sp.startswith('bowser') else 'Koopa' if 'koopa' in sp else
                       'Bobomb' if 'bobomb' in sp else 'Goomba')
            elif kind == 'char':
                theme = actor.theme(t0)
                if theme in ('WarioLand', 'WL2'):
                    who = {'Mario': 'Wario', 'Luigi': 'Waluigi', 'Toad': 'Mario'}.get(who, who)
                elif theme == 'MarioInKA' and who == 'Luigi':
                    who = 'Kirby'
            else:
                who = None
            if voice is not None:
                who, clip = voice
                opts = [clip]
                if not A.voices(who, clip):
                    self.missing_voices.add(f'{who}/{clip}')
            else:
                opts = clip_options(who, text) if who else []
            last = self._last_clip.get(who)
            uses = lambda c: sum(n for (w, cl), n in self._voice_count.items() if w == who and cl == c)
            heard = self._clip_times.setdefault(who, {})
            # Rule (Anthony: "why do they say the same lines"): a character says each clip at most VOICE_REPEAT_MAX
            # times per video, never twice within 8 s. Used up = the bubble is read, not heard. Exact lines exempt.
            if voice is None and text.strip().upper() not in EXACT_LINES:
                opts = [c for c in opts if uses(c) < VOICE_REPEAT_MAX and t0 - heard.get(c, -99) >= 8.0]
            # variety: the fitting clip heard longest ago wins; anything said in the last 6 s only if nothing else fits
            clip = min(opts, key=lambda c: (t0 - heard.get(c, -99) < 10.0, heard.get(c, -99), uses(c))) if opts else None
            if clip:
                heard[clip] = t0
            if clip:
                self._last_clip[who] = clip
            # Rule: no voice from an off-screen character, unless offscreen=True (a surprise shout before
            # they burst in). The bubble itself only ever shows on camera.
            spk = None if offscreen else actor
            if clip and A.voices(who, clip):          # Anthony's real voice clip wins
                n_before = len(self.speech) + len(self.sounds)
                self.voice(who, t0, clip, speaker=spk)
                new = (self.speech[-1][2] if len(self.speech) + len(self.sounds) > n_before and spk is not None
                       else self.sounds[-1][1] if len(self.speech) + len(self.sounds) > n_before else None)
                if new:
                    from .render import duration as _dur
                    t1 = max(t1, t0 + _dur(new) + 0.1)   # rule: the bubble stays up for the whole spoken clip
                    said = max(said, t0 + _dur(new) + 0.1)
                    self.bubble_voices.append((t0, t1, new, actor, text))
            # no fitting real clip: the bubble stays silent (Anthony: no synthesized beeps and boops)
        later = [b._said[0] for b in self.actors if getattr(b, '_said', None) and t0 < b._said[0] < t1]
        if later:                                      # a line already placed later: close before it opens
            t1 = max(said if said < min(later) else t0 + 0.3, min(later) - 0.1)
        if not hires:
            img = X.pixel_bubble(text, fill=tuple(fill), ink=tuple(color))
            b = Actor(self, f'bubble:{text}', 'image', image=img, z=60, visible=False)
            b.above, b.clamp, b.offscreen = actor, True, offscreen
            b.bubble_args = (text, tuple(fill), tuple(color))   # to redraw the tail over the speaker when clamped
            b._said = (t0, said)
            self.last_bubble = (t0, said, t1)          # when the line REALLY starts (the queue may move it)
            b.show(t0); b.hide(t1)
            b.grow(t0, 0.15, 0.3, 1.0, 'back')
            return t1
        return self._emote_hires(actor, t0, t1, text, size, fill, color)

    def _bubble_slot(self, t0, t1, gap=0.1, fixed=False):
        """When this line can start: after the line that's up has been said (not after its bubble's full time).
        The bubble that's up then closes as this one opens. fixed=True: never move (close the others)."""
        dur = t1 - t0
        moved = True
        while moved and not fixed:
            moved = False
            for b in self.actors:
                s = getattr(b, '_said', None)
                if s and s[0] < t0 + 0.4 and t0 < s[1]:   # being said, or about to be (placed just after): wait
                    t0, moved = s[1] + gap, True
        for b in self.actors:                          # whatever is still up closes now
            s = getattr(b, '_said', None)
            if s and s[0] < t0 and b.visible(t0):
                b.hide(t0 - 0.02)
        return t0, t0 + dur

    def _emote_hires(self, actor, t0, t1, text='!', size=None, fill=(255, 255, 255, 255), color=X.BLACK):
        fixed = size
        short_side = min(self.out)

        def fn(img, t, ep):
            x0, y0, x1, y1 = actor.bounds(t)
            sx, sy = ep.to_screen(t, (x0 + x1) / 2, y0)
            if fixed:
                bsize = fixed
            else:  # follows the character's size on screen, so zoom-ins grow the bubble with the shot
                _, sy1 = ep.to_screen(t, 0, y1)
                char_h = max(1.0, sy1 - sy)
                bsize = int(min(max(char_h * 0.3, short_side * 0.03), short_side * 0.065)) // 2 * 2
            b = X.bubble(text, bsize, fill, color)
            u = (t - t0) / 0.15
            s = 0.4 + 0.6 * ease(u, 'back') if u < 1 else 1.0
            sb = X.scaled(b, s)
            W_, H_ = img.size
            m = int(W_ * 0.015)          # keep the whole bubble on screen
            cx = min(max(sx, sb.size[0] / 2 + m), W_ - sb.size[0] / 2 - m)
            cy = max(sy - b.size[1] * 0.55 - 6, sb.size[1] / 2 + m)
            X.paste_center(img, sb, cx, cy)
        return self.overlay(t0, t1, fn, z=55)

    def to_screen(self, t, wx, wy):
        cx, cy, z = self.camera(t)
        k = self.out[0] / (self.view[0] / z)
        return (wx - (cx - self.view[0] / z / 2)) * k, (wy - (cy - self.view[1] / z / 2)) * k

    # ---- sound ------------------------------------------------------------------------------------------------
    def on_camera(self, actor, t):
        """Is any of the actor's visible sprite inside the camera view at t?"""
        if not actor.visible(t):
            return False
        cx, cy, z = self.camera(t)
        vw, vh = self.view[0] / z, self.view[1] / z
        x0, y0, x1, y1 = actor.bounds(t, tight=True)
        return x1 > cx - vw / 2 and x0 < cx + vw / 2 and y1 > cy - vh / 2 and y0 < cy + vh / 2

    def voice(self, who, t, clip, vol=0.9, speaker=None):
        """A character voice line (SMG4 style): 'yahoo', 'mamamia', 'ouch', 'scream', 'laugh', ...
        who = an actor or a name ('Mario'). Uses art/sfx/voices/<Who>/<clip>*.wav|ogg|mp3; with several takes it
        rotates through them. If Anthony hasn't supplied the clip yet it's silent and listed in missing_voices."""
        name = who.who if isinstance(who, Actor) and who.who else (who.name.capitalize() if isinstance(who, Actor) else who)
        takes = A.voices(name, clip)
        if not takes:
            self.missing_voices.add(f'{name}/{clip}')
            return t
        k = self._voice_count.get((name, clip), 0)
        self._voice_count[(name, clip)] = k + 1
        if speaker is not None:   # only heard if the speaker is on camera then (checked at mix time)
            self.speech.append((t, speaker, takes[k % len(takes)], vol))
        else:
            self.sounds.append((t, takes[k % len(takes)], vol))
        return t

    def sfx(self, t, name, theme='world', vol=0.8, dur=None):
        """A sound effect. By default it's the version from the game style on screen at t (SML2 coins in SML2...),
        falling back to the default sound. dur cuts it short."""
        if theme == 'world':
            theme = self.theme_at(t)
        p = A.sound(name, theme) or A.sound(name)
        self.sfx_log.append((t, name))                 # the checker matches hit/stomp sounds to real contact
        if p:
            self.sounds.append((t, p, vol) if dur is None else (t, p, vol, dur))
        else:
            print('missing sound', name)
        return t

    def death(self, t, vol=0.85, dur=3.2):
        """Someone dies: the music cuts and the death jingle of the style on screen plays (the game plays BGM 'Death';
        styles ship it as BGM Death/Die, or only a 'Die' sound) - never a generic one when the style has its own."""
        theme = self.theme_at(t)
        p = None
        if theme:                                      # our own styles first (Roblox: the OOF)
            for ext in ('.wav', '.ogg', '.mp3'):
                q = os.path.join(A.ART, 'themes', theme, 'Sound', 'Die' + ext)
                if os.path.exists(q):
                    p = q
                    break
        if theme and p is None:
            for name in ('Death', 'Die'):
                q = os.path.join(A.THEMES, theme, 'BGM')
                for ext in ('.ogg', '.mp3'):
                    if os.path.exists(os.path.join(q, name + ext)):
                        p = os.path.join(q, name + ext)
                        break
                if p:
                    break
            if p is None:
                s = os.path.join(A.THEMES, theme, 'Sound', 'Die.wav')
                p = s if os.path.exists(s) else None
        p = p or A.bgm('Death') or A.sound('Die')
        self.music_stop(t)
        self.sounds.append((t, p, vol, dur))
        return t

    def music(self, t, name, theme=None, vol=0.55, offset=0.0):
        if name and os.path.exists(name):              # a music file of our own (e.g. Verity's theme song)
            self.music_keys.append((t, name, vol, offset)); self.music_keys.sort(key=lambda k: k[0])
            return t
        p = A.bgm(name, theme) if name else None
        if name and not p:
            p = A.bgm(name) or A.bgm('Overworld', theme) or A.bgm('Overworld')
        self.music_keys.append((t, p, vol, offset))
        self.music_keys.sort(key=lambda k: k[0])
        return t

    def music_stop(self, t):
        return self.music(t, None)

    # ---- render one frame -------------------------------------------------------------------------------------
    def frame(self, t, clean=False):
        """One output frame. clean=True: the scene only (no HUD, captions, bubbles, cards), for thumbnails."""
        t_real = t
        for t0, t1 in self.freeze:
            if t0 <= t < t1:
                t = t0
                break
        cx, cy, z = self.camera(t)
        vw, vh = self.view[0] / z, self.view[1] / z
        x0, y0 = cx - vw / 2, cy - vh / 2
        ix0, iy0 = math.floor(x0), math.floor(y0)
        cw, ch = math.ceil(vw) + 2, math.ceil(vh) + 2
        theme = self.theme_at(t)
        hi_bg = _step(self.bg_override, t) is None     # sky + far background are drawn at video resolution (smooth)
        canvas = Image.new('RGBA', (cw, ch), (0, 0, 0, 0)) if hi_bg else self._background(t, theme, ix0, iy0, cw, ch)
        lv = self.level_at(t)
        use_hd = theme in HD_STYLES                    # the game's HD (@2x) textures where the style has them
        lvl_hd = W.render_hd(lv, theme) if (use_hd and lv is not None and hi_bg) else None
        if lv is not None and _step(self.bg_override, t) is None and lvl_hd is None:
            limg = W.render(lv, theme)
            canvas.alpha_composite(limg.crop((ix0, iy0, ix0 + cw, iy0 + ch)))
        cur, layers = canvas, []       # scaled actors split the world into layers (see 'hi' below)
        for a in sorted(self.actors, key=lambda a: a.z):
            if not a.visible(t):
                continue
            hd = a.sprite_hd(t) if a.kind in ('char', 'enemy', 'item', 'effect') and use_hd else None
            img, ox, oy = a.sprite(t)
            if a.facing(t) < 0:
                img = img.transpose(Image.FLIP_LEFT_RIGHT)
                ox = img.size[0] - ox
                if hd:
                    hd = (hd[0].transpose(Image.FLIP_LEFT_RIGHT), hd[1], hd[2])
            fv = _step(a.flipv, t)
            if fv:
                img = img.transpose(Image.FLIP_TOP_BOTTOM)
                if fv != 'stand':  # 'stand' = upside down but still standing in the same spot
                    oy = img.size[1] - oy
                if hd:
                    hd = (hd[0].transpose(Image.FLIP_TOP_BOTTOM), hd[1], hd[2])
            s = a.scale(t)
            hi = abs(s - 1) > 0.01 or a.above is not None or hd is not None   # own video-resolution layer
            r = a.rot(t)
            if abs(r) > 0.5 and not hi:
                w0, h0 = img.size
                img = img.rotate(-r, resample=Image.NEAREST, expand=True)
                ox += (img.size[0] - w0) / 2
                oy += (img.size[1] - h0) / 2
            al = a.alpha(t)
            if al < 0.99:
                img = img.copy()
                img.putalpha(img.getchannel('A').point(lambda v, al=al: int(v * al)))
            x, y = a.xy(t)
            if clean and a.above is not None:
                continue
            if a.above is not None:     # a bubble only shows while its speaker is on camera
                bx0, by0, bx1, by1 = a.above.bounds(t, tight=True)
                if bx1 < x0 or bx0 > x0 + vw or by1 < y0 or by0 > y0 + vh:
                    continue
            sw, sh = img.size[0] * (s if hi else 1), img.size[1] * (s if hi else 1)
            px, py = x - ox * (s if hi else 1) - ix0, y - oy * (s if hi else 1) - iy0
            if not hi:
                px, py = round(px), round(py)
            if a.above is not None and a.clamp:     # speech bubbles are steady on screen: camera shake never moves them
                bpx, bpy, pushed, _ = self.bubble_place(a, t, ox, oy, img.size)
                args = getattr(a, 'bubble_args', None)
                if args and abs(pushed) >= 0.5:     # pushed sideways: the tail still points down at the speaker
                    img = X.pixel_bubble(*args, tail_dx=round(pushed / s))
                px, py = bpx + x0 - ix0, bpy + y0 - iy0     # view pixels -> canvas pixels (shaken origin cancels)
            elif a.clamp:               # stay inside the visible view
                vl, vt = math.ceil(x0 - ix0) + 1, math.ceil(y0 - iy0) + 1
                vr = math.floor(x0 - ix0 + vw) - 1
                px0 = px
                px = min(max(px, vl), vr - sw)
                py = max(py, vt)
                args = getattr(a, 'bubble_args', None)
                if args and abs(px - px0) >= 0.5:   # pushed sideways: the tail still points down at the speaker
                    dx = (px0 - px) / (s if hi else 1)
                    img = X.pixel_bubble(*args, tail_dx=round(dx))
            if px > cw or py > ch or px + sw < 0 or py + sh < 0:
                continue
            if hi:
                if hd is not None:                     # the game's HD texture: half scale = same size, 2x detail
                    hd_img = hd[0]
                    if al < 0.99:
                        hd_img = hd_img.copy()
                        hd_img.putalpha(hd_img.getchannel('A').point(lambda v, al=al: int(v * al)))
                    layers.append(('hi', hd_img, px, py, s * 0.5, r, False))
                else:
                    layers.append(('hi', img, px, py, s, r, a.above is not None))
                cur = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
                layers.append(('lo', cur))
            else:
                X.composite(cur, img, px, py)
        canvas = self._native_fx(canvas, t)
        box = (x0 - ix0, y0 - iy0, x0 - ix0 + vw, y0 - iy0 + vh)
        smooth = theme in HD_STYLES
        up = Image.LANCZOS if smooth else Image.NEAREST       # HD styles: sharp (Lanczos), not soft bilinear
        out = _scale_box(canvas, box, self.out, up)
        if hi_bg:
            bg = self._background_hi(theme, x0, y0, vw, smooth)
            if lvl_hd is not None:
                box2 = tuple(v * 2 for v in (x0, y0, x0 + vw, y0 + vh))
                bg.alpha_composite(_scale_box(lvl_hd, box2, self.out, 'hd'))
            bg.alpha_composite(out)
            out = bg
        k = self.out[0] / vw
        for L in layers:
            if L[0] == 'lo':
                if L[1].getbbox():
                    out.alpha_composite(_scale_box(L[1], box, self.out, up))
                continue
            _, img, px, py, sc, r, is_bubble = L       # crisp big pixels at video resolution: no blur, no grid
            how = Image.LANCZOS if (smooth and not is_bubble) else Image.NEAREST
            big = img.resize((max(1, round(img.size[0] * sc * k)), max(1, round(img.size[1] * sc * k))), how)
            if abs(r) > 0.5:
                w0, h0 = big.size
                big = big.rotate(-r, resample=Image.NEAREST, expand=True)
                px -= (big.size[0] - w0) / 2 / k
                py -= (big.size[1] - h0) / 2 / k
            X.composite(out, big, round((px + ix0 - x0) * k), round((py + iy0 - y0) * k))
        for f in self.flashes:
            if f[0] <= t_real < f[0] + f[1]:
                k = 1 - (t_real - f[0]) / f[1]
                out = Image.blend(out, Image.new('RGBA', self.out, f[2] + (255,)), f[3] * k)
        if clean:
            return out
        if _step(self.hud_on, t_real):
            self._hud(out, t_real)
        for t0, t1, fn, zz in sorted(self.overlays, key=lambda o: o[3]):
            if t0 <= t_real < t1:
                fn(out, t_real, self)
        return out

    def _background(self, t, theme, ix0, iy0, cw, ch):
        solid = _step(self.bg_override, t)
        if solid is not None:
            return Image.new('RGBA', (cw, ch), solid)
        try:
            far = A.sheet('Far', theme).image
        except FileNotFoundError:
            far = A.sheet('Far', None).image
        canvas = Image.new('RGBA', (cw, ch), A.sky(theme) + (255,))
        fw, fh = far.size
        # far background: bottom sits on the level's bottom, 1/3-speed parallax (2019 styles' ratio, Backdrop.cpp)
        par = 1 / 3
        bx = -((ix0 * par) % fw)
        by = (self.gy + 32 - fh) - iy0
        x = bx
        while x < cw:
            X.composite(canvas, far, x, by)
            x += fw
        return canvas

    def _background_hi(self, theme, x0, y0, vw, smooth=False):
        """Sky + far background straight at video resolution: the art keeps its crisp pixels, but its position is
        exact (sub-pixel), so the parallax glides instead of stepping in whole game pixels."""
        W_, H_ = self.out
        k = W_ / vw
        try:
            far = A.sheet('Far', theme).image
        except FileNotFoundError:
            far = A.sheet('Far', None).image
        far_src = far
        hd_far = A.hd_sheet('Far', theme) if theme in HD_STYLES else None
        if hd_far is not None:
            far_src = hd_far.image                     # the HD background (double resolution)
        cache = self.__dict__.setdefault('_far_src', {})
        src = cache.get(id(far_src))
        if src is None:                                # converted once; never blown up whole (that used GBs of RAM)
            cache.clear()
            src = cache[id(far_src)] = far_src.convert('RGBA')
        ss = src.size[0] / far.size[0]                 # 2 for the HD background, 1 otherwise
        how = Image.LANCZOS if smooth else Image.NEAREST
        out = Image.new('RGBA', (W_, H_), A.sky(theme) + (255,))
        fw, fh = far.size
        par = 1 / 3                                    # same 1/3-speed parallax as the game
        wx = -((x0 * par) % fw)                          # world-space offset of the first tile (fractional)
        wy = (self.gy + 32 - fh) - y0
        sx, sy = wx * k, wy * k
        x = sx
        while x < W_:                                  # scale only the part of each tile that's on screen
            ox0, ox1 = max(0.0, x), min(float(W_), x + fw * k)
            oy0, oy1 = max(0.0, sy), min(float(H_), sy + fh * k)
            if ox1 - ox0 >= 1 and oy1 - oy0 >= 1:
                box = ((ox0 - x) / k * ss, (oy0 - sy) / k * ss, (ox1 - x) / k * ss, (oy1 - sy) / k * ss)
                part = src.resize((max(1, round(ox1 - ox0)), max(1, round(oy1 - oy0))), how, box=box)
                out.alpha_composite(part, (round(ox0), round(oy0)))
            x += fw * k
        return out

    def _native_fx(self, canvas, t):
        for g0, dur in self.glitches:
            if g0 <= t < g0 + dur:
                rnd = random.Random(int(t * 1000))
                k = 1 - (t - g0) / dur
                src = canvas.copy()
                h = canvas.size[1]
                y = 0
                while y < h:
                    bh = rnd.randint(2, 10)
                    off = int(rnd.uniform(-1, 1) * 18 * k)
                    strip = src.crop((0, y, canvas.size[0], y + bh))
                    canvas.paste(strip, (off, y))
                    y += bh
        return canvas

    def _hud(self, img, t):
        W_, H_ = self.out
        portrait = H_ > W_
        size = int(H_ * (0.03 if portrait else 0.04))
        n = _step(self.jumps, t)
        last = max(k for k, v in self.jumps if k <= t)
        u = (t - last) / 0.3
        s = 1.5 - 0.5 * ease(u, 'out') if 0 <= u < 1 else 1.0
        lab = X.counter(f'{self.hud_label}: {n}', size)
        lab = X.scaled(lab, s)
        margin = int(H_ * 0.03)
        top = int(H_ * (0.17 if portrait else 0.03))
        if portrait:  # stacked and centred, under the Shorts banner
            X.paste_center(img, lab, W_ / 2, top + lab.size[1] / 2)
            top += lab.size[1] + 6
        else:
            img.alpha_composite(lab, (margin, top))
        if not self.hud_style:
            return
        name = STYLE_NAMES.get(self.theme_at(t), str(self.theme_at(t)))
        tl = max(k for k, v in self.theme_keys if k <= t)
        u2 = (t - tl) / 0.25
        s2 = 1.4 - 0.4 * ease(u2, 'out') if 0 <= u2 < 1 else 1.0
        p = X.scaled(X.pill(name, int(size * 0.8), bg=(255, 255, 255, 220), color=X.BLACK), s2)
        if portrait:
            X.paste_center(img, p, W_ / 2, top + p.size[1] / 2)
        else:
            img.alpha_composite(p, (W_ - p.size[0] - margin, top))
