"""Level layout for animations: ground, gaps, pipes and blocks on a 16 px tile grid, drawn in any game style.

Ground shapes use the same 3x3 / 3+5+3 rule tables as the game (ported from engine/assets/GroundAutoTile.cpp),
so every style gets its own grass edges and corners.
"""
from functools import lru_cache
from PIL import Image
from . import assets as A

T = 16
GROUND = 121

# Tile ids on every style's Tile sheet (same template across styles).
TILE = {
    'brick': 1, 'question': 2, 'used': 5, 'hard': 6, 'note': 4,
    'pipe_l': 14, 'pipe_r': 15, 'pipe_body_l': 30, 'pipe_body_r': 31,
}
QUESTION_ANIM = [160, 161, 162, 163]

_P1 = [((0,1,0,1,1,1,2,0,2),219),((0,1,0,1,1,1,0,1,0),223),((0,1,0,1,1,1,0,1,1),232),((0,1,0,1,1,1,1,1,0),233),
       ((0,1,0,1,1,1,1,1,1),236),((0,1,0,1,1,1,0,1,0),237),((0,1,1,1,1,1,2,0,2),230),((0,1,1,1,1,1,0,1,0),234),
       ((0,1,1,1,1,1,0,1,1),238),((0,1,1,1,1,1,1,1,0),241),((0,1,1,1,1,1,1,1,1),251),((0,1,2,1,1,0,1,1,2),225),
       ((0,1,2,1,1,0,2,0,2),215),((0,1,2,1,1,0,0,1,2),221),((1,1,0,1,1,1,2,0,2),231),((1,1,0,1,1,1,0,1,0),235),
       ((1,1,0,1,1,1,1,1,0),239),((1,1,0,1,1,1,0,1,1),240),((1,1,0,1,1,1,1,1,1),252),((1,1,1,1,1,1,0,1,0),237),
       ((1,1,1,1,1,1,1,1,1),246),((1,1,1,1,1,1,2,0,2),249),((1,1,1,1,1,1,0,1,1),253),((1,1,1,1,1,1,1,1,0),254),
       ((1,1,2,1,1,0,0,1,2),227),((2,0,2,0,1,1,2,1,0),218),((2,0,2,0,1,0,2,0,2),208),((2,0,2,0,1,0,2,1,2),212),
       ((2,0,2,0,1,1,2,0,2),209),((2,0,2,1,1,0,0,1,2),217),((2,0,2,1,1,0,2,0,2),211),((2,0,2,1,1,1,0,1,0),220),
       ((2,0,2,1,1,1,0,1,1),228),((2,0,2,1,1,1,1,1,0),229),((2,0,2,1,1,1,1,1,1),243),((2,0,2,1,1,1,2,0,2),210),
       ((2,1,0,0,1,1,2,0,2),216),((2,1,0,0,1,1,2,1,0),222),((2,1,0,0,1,1,2,1,1),224),((2,1,1,0,1,1,2,1,0),226),
       ((2,1,2,1,1,1,0,1,0),237),((2,1,2,1,1,1,2,1,2),196),((2,1,2,1,1,1,2,0,2),199),((2,1,2,0,1,0,2,1,2),213),
       ((2,1,2,0,1,0,2,0,2),214)]
_P2 = [((2,0,0,2,0,1,1,0,2,1,1),184),((0,0,2,0,1,1,0,2,1,1,2),185),((2,0,2,2,0,1,1,1,2,1,1),242),
       ((2,0,2,1,1,1,0,2,1,1,2),244),((2,0,1,2,0,1,1,2,2,1,1),242),((1,0,2,2,1,1,0,2,1,1,2),244),
       ((2,1,2,2,0,1,1,0,2,1,1),186),((2,1,2,0,1,1,0,2,1,1,2),187),((2,1,1,2,0,1,1,2,2,1,1),245),
       ((2,1,1,2,1,1,1,2,2,1,1),246),((1,1,2,2,1,1,0,2,1,1,2),247),((2,1,2,2,0,1,1,0,2,0,0),188),
       ((2,1,2,0,1,1,0,2,0,0,2),189),((2,1,2,2,0,1,1,1,2,0,2),248),((2,1,2,1,1,1,0,2,2,0,2),250),
       ((2,1,2,2,0,1,1,0,2,0,1),248),((2,1,2,0,1,1,0,2,1,0,2),250)]
_VAR = [1,0,1,0,0,2,3,1,1,0,1,3,1,0,2,0,3,1,0,2,1,0,1,0,0,1,1,3,3,1,1,2,0,1,3,1,0,1,2,1,1,3,2,0,1,0,2,0,3,0,
        1,3,3,1,0,0,3,2,3,2,0,3,2,0,3,1,2,3,0,3,2,1,0,3,0,3,1,1,0,1,1,1,3,0,1,2,0,1,3,2,1,2,3,3,3,3,0,2,3,1]
_VBASE = {210: 190, 243: 193, 245: 202, 246: 196, 247: 205, 249: 199}


def _match(rules, cells, centre):
    for pat, res in rules:
        if all(i == centre or p == 2 or (p == 1) == cells[i] for i, p in enumerate(pat)):
            return res
    return -1


class Level:
    def __init__(self, width, height=24, ground_row=12, seed=7):
        self.w, self.h, self.ground_row, self.seed = width, height, ground_row, seed
        self.grid = [[0] * width for _ in range(height)]
        self.solid_tops = {}

    # --- building -------------------------------------------------------------
    def ground(self, x0, x1, top=None):
        top = self.ground_row if top is None else top
        for x in range(max(0, x0), min(self.w, x1 + 1)):
            for y in range(top, self.h):
                self.grid[y][x] = GROUND
        return self

    def gap(self, x0, x1):
        for x in range(x0, x1 + 1):
            for y in range(self.h):
                if self.grid[y][x] == GROUND:
                    self.grid[y][x] = 0
        return self

    def put(self, x, y, kind):
        self.grid[y][x] = TILE.get(kind, kind) if isinstance(kind, str) else kind
        return self

    def pipe(self, x, top, bottom=None):
        bottom = self.ground_row - 1 if bottom is None else bottom
        self.grid[top][x], self.grid[top][x + 1] = TILE['pipe_l'], TILE['pipe_r']
        for y in range(top + 1, bottom + 1):
            self.grid[y][x], self.grid[y][x + 1] = TILE['pipe_body_l'], TILE['pipe_body_r']
        return self

    def floor_y(self, x_px):
        """World y (px) of the top of the highest solid tile under x, or None over a pit."""
        tx = int(x_px // T)
        if not 0 <= tx < self.w:
            return None
        for y in range(self.h):
            if self.grid[y][tx]:
                return y * T
        return None

    # --- drawing ----------------------------------------------------------------
    def _g(self, x, y):
        # Cartoon rule (differs from the game, where x outside the level = no ground): the world continues past the
        # level's ends, so the ground never shows a cliff edge where characters walk in from off-screen.
        x = min(max(x, 0), self.w - 1)
        y = min(max(y, 0), self.h - 1)
        return self.grid[y][x] == GROUND

    def _shape(self, x, y):
        c9 = [(dx == 0 and dy == 0) or self._g(x + dx, y + dy) for dy in (-1, 0, 1) for dx in (-1, 0, 1)]
        r = _match(_P1, c9, 4)
        if r < 0:
            c11 = [self._g(x + dx, y - 1) for dx in (-1, 0, 1)] + \
                  [dx == 0 or self._g(x + dx, y) for dx in (-2, -1, 0, 1, 2)] + \
                  [self._g(x + dx, y + 1) for dx in (-1, 0, 1)]
            r = _match(_P2, c11, 5)
        if r < 0:
            return 246
        if r in _VBASE:
            v = _VAR[((y * 3 + self.seed + x) % 100 + 100) % 100]
            r = r if v == 3 else _VBASE[r] + v
        return r

    def key(self):
        return tuple(tuple(r) for r in self.grid)


@lru_cache(maxsize=64)
def _render(key, w, h, seed, theme):
    lv = Level(w, h, seed=seed)
    lv.grid = [list(r) for r in key]
    img = Image.new('RGBA', (w * T, h * T), (0, 0, 0, 0))
    for y in range(h):
        for x in range(w):
            tid = lv.grid[y][x]
            if not tid:
                continue
            if tid == GROUND:
                tid = lv._shape(x, y)
            t = A.tile(theme, tid)
            img.alpha_composite(t, (x * T, y * T))
    return img


def render(level, theme):
    return _render(level.key(), level.w, level.h, level.seed, theme)


@lru_cache(maxsize=8)
def _render_hd(key, w, h, seed, theme):
    lv = Level(w, h, seed=seed)
    lv.grid = [list(r) for r in key]
    img = Image.new('RGBA', (w * T * 2, h * T * 2), (0, 0, 0, 0))
    for y in range(h):
        for x in range(w):
            tid = lv.grid[y][x]
            if not tid:
                continue
            if tid == GROUND:
                tid = lv._shape(x, y)
            t = A.tile_hd(theme, tid)
            if t is None:
                return None
            img.alpha_composite(t, (x * T * 2, y * T * 2))
    return img


def render_hd(level, theme):
    """The level at double resolution from the style's HD tile set (None when the style has no HD tiles)."""
    if A.hd_sheet('Tile', theme) is None:
        return None
    return _render_hd(level.key(), level.w, level.h, level.seed, theme)
