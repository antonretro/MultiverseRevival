"""Wonder ground (b6 step 1, ours): Super Mario Bros. Wonder style ground from Revival's ground tiles.

Same recipe as the game code (game/render/WonderOutline.cpp tracer, game/render/WonderTerrain.cpp mesh):
  tiles -> outlines (walls = closed outer rails + holes, belts = walkable top runs) -> fill (Kabe) + rim (Fuchi) + grass lip (Obi).

Commands (run from the repo root):
  python tools/wonder/wonder_ground.py install   [--wonderu DIR] [--data DIR] [--backup DIR]
      Bakes the grassland skin from Anthony's PRIVATE WonderU extraction (local/terrain/tex, local/renderer/env_grassland.json)
      into the add-on folder <Data/Wonder>/Resources/GameThemes/Wonder/Ground3D/Overworld/ (backs up files it replaces).
      This script holds no art: everything it writes is derived from the user's own game files at install time.
  python tools/wonder/wonder_ground.py preview  [--out DIR] [level.map ...]
      Renders the recipe for Course001 (rebuilt from tiles, next to the real outlines) and for level files -> PNGs.

Labels: [C] read from the game's files, [M] measured on Anthony's recording, [I] inferred / tuned by eye. Nothing here is
confirmed against the game's own mesh builder (job "CreateBgUnitModel" in the exe, not read yet: TERRAIN.md).
"""
import argparse
import base64
import json
import math
import os
import shutil
import struct
import sys
import time
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

WONDERU = Path(r"C:\Users\Anthony\Documents\Projects\Game-Development\WonderU\local")
DATA_WONDER = Path(r"C:\Users\Anthony\Downloads\Multiverse Revival\Data\Wonder")
BACKUP = Path(r"E:\mvr_backup\wonderground")
OUT_PREVIEW = Path(r"E:\mvr_tmp\wonderground")
SKIN_DIR = ("Resources", "GameThemes", "Wonder", "Ground3D", "Overworld")

# ---- recipe constants (keep in step with game/render/WonderTerrain.cpp) -------------------------------------------------
KABE_PERIOD = 16.0     # units per Kabe texture repeat [M: half pattern 8 units, TERRAIN.md]; UV = world XY / 16 [I]
LIP_HEIGHT = 1.0       # the Obi quad: 1 unit tall, top on the surface line; its leaves end ~0.6 down [M: hangs ~0.65]
RIM_WIDTH = 0.18       # Fuchi rim strip inside every edge [I: AZen's Fuchi OP is solid; width by eye]
LIGHT2D = (0.2, -0.97)  # FieldLight Main direction in screen space (x right, y down) [C lat 76 / lon 33.75; axes I]


def rim_style(nx, ny):
    """Overlay of an edge whose OUTWARD normal is (nx, ny) (y down): (white?, alpha at the edge). [I]"""
    lit = nx * LIGHT2D[0] + ny * LIGHT2D[1]
    if lit > 0.3:
        return True, 0.35 * lit
    return False, 0.15 + 0.25 * max(-lit, 0.0)


# ---- cells -----------------------------------------------------------------------------------------------------------------
EMPTY, SOLID, SEMI = 0, 1, 2
SLOPE0 = 3  # 3..8 = steep up, steep down, gentle up low, gentle up high, gentle down high, gentle down low (tile 0x300..0x305)
SLOPE_H8 = [(8, 0), (0, 8), (8, 4), (4, 0), (0, 4), (4, 8)]  # surface at left / right, eighths of a tile from the top


def is_ground(c):
    return c == SOLID or c >= SLOPE0


def cell_of_tile(t):
    if t == 0:
        return EMPTY
    if 0x300 <= t <= 0x305:
        return SLOPE0 + t - 0x300
    if t == 121 or 184 <= t < 255:
        return SOLID
    if 0x3A <= t <= 0x41:  # one-way platform tops (TileCollision.cpp; the theme-flag ids are treated as platforms too there)
        return SEMI
    return EMPTY


def cell_poly8(c):
    if c == SOLID:
        return [(0, 0), (8, 0), (8, 8), (0, 8)]
    if c < SLOPE0:
        return []
    l, r = SLOPE_H8[c - SLOPE0]
    out = []
    for p in [(0, l), (8, r), (8, 8), (0, 8)]:
        if not out or out[-1] != p:
            out.append(p)
    if len(out) > 1 and out[-1] == out[0]:
        out.pop()
    return out


class Grid:
    def __init__(self, rows, y0=0):
        self.rows = rows  # list of lists of cell kinds
        self.h = len(rows)
        self.w = len(rows[0]) if rows else 0
        self.y0 = y0

    def at(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.rows[y][x]
        return EMPTY


def grid_from_tiles(tiles, w, h, pad=2):
    rows = []
    for y in range(h + 2 * pad):
        ly = y - pad
        src = min(max(ly, 0), h - 1)
        row = [cell_of_tile(tiles[src * w + x]) for x in range(w)]
        if ly != src:
            row = [c if c == SOLID else EMPTY for c in row]
        rows.append(row)
    return Grid(rows, -pad)


def signed_area(p):
    return 0.5 * sum(p[i][0] * p[(i + 1) % len(p)][1] - p[(i + 1) % len(p)][0] * p[i][1] for i in range(len(p)))


def trace(g):
    """Python twin of mvr::wonder::trace. Returns {'walls': [{'external': pts, 'internal': [pts]}], 'belts': [(pts, semi)]}."""
    edges, alive, index = [], [], {}

    def add(e):
        rev = (e[2], e[3], e[0], e[1])
        if rev in index:
            alive[index.pop(rev)] = False
            return
        index[e] = len(edges)
        edges.append(e)
        alive.append(True)

    for y in range(g.h):
        for x in range(g.w):
            c = g.at(x, y)
            if not is_ground(c):
                continue
            skip = [False] * 4
            if c == SOLID:
                skip = [g.at(x, y - 1) == SOLID, g.at(x + 1, y) == SOLID, g.at(x, y + 1) == SOLID, g.at(x - 1, y) == SOLID]
                if all(skip):
                    continue
            p = cell_poly8(c)
            n = len(p)
            for k in range(n):
                if c == SOLID and skip[k]:
                    continue
                ax, ay = x * 8 + p[k][0], y * 8 + p[k][1]
                bx, by = x * 8 + p[(k + 1) % n][0], y * 8 + p[(k + 1) % n][1]
                if ax == bx or ay == by:
                    ln = abs(bx - ax) + abs(by - ay)
                    sx, sy = (bx > ax) - (bx < ax), (by > ay) - (by < ay)
                    for s in range(0, ln, 4):
                        t = min(s + 4, ln)
                        add((ax + sx * s, ay + sy * s, ax + sx * t, ay + sy * t))
                else:
                    add((ax, ay, bx, by))
    out = {}
    for i, e in enumerate(edges):
        if alive[i]:
            out.setdefault((e[0], e[1]), []).append(i)
    used = [False] * len(edges)
    loops = []
    for s in range(len(edges)):
        if not alive[s] or used[s]:
            continue
        pts, cur = [], s
        while True:
            used[cur] = True
            e = edges[cur]
            pts.append((e[0], e[1]))
            dx0, dy0 = e[2] - e[0], e[3] - e[1]
            best, bt = -1, -10.0
            for k in out.get((e[2], e[3]), []):
                if used[k] and k != s:
                    continue
                o = edges[k]
                dx, dy = o[2] - o[0], o[3] - o[1]
                t = math.atan2(dx0 * dy - dy0 * dx, dx0 * dx + dy0 * dy)
                if t > bt:
                    bt, best = t, k
            if best < 0 or best == s:
                break
            cur = best
        q = []
        n = len(pts)
        for i in range(n):
            a, b, c = pts[i - 1], pts[i], pts[(i + 1) % n]
            cr = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])
            dot = (b[0] - a[0]) * (c[0] - b[0]) + (b[1] - a[1]) * (c[1] - b[1])
            if cr == 0 and dot > 0:
                continue
            q.append((b[0] / 8.0, b[1] / 8.0 + g.y0))
        if len(q) >= 3:
            loops.append(q)
    areas = [signed_area(p) for p in loops]
    walls, wall_of = [], {}
    for i, p in enumerate(loops):
        if areas[i] > 0:
            wall_of[i] = len(walls)
            walls.append({'external': p, 'internal': []})
    for i, p in enumerate(loops):
        if areas[i] > 0:
            continue
        a, b = p[0], p[1]
        dx, dy = b[0] - a[0], b[1] - a[1]
        ln = math.hypot(dx, dy)
        tx, ty = (a[0] + b[0]) / 2 - dy / ln * 0.01, (a[1] + b[1]) / 2 + dx / ln * 0.01
        owner = None
        for j, o in enumerate(loops):
            if areas[j] > 0 and (owner is None or areas[j] < areas[owner]) and point_in(o, tx, ty):
                owner = j
        if owner is not None:
            walls[wall_of[owner]]['internal'].append(p)
    belts = []
    for w in walls:
        for p in [w['external']] + w['internal']:
            belts += [(b, False) for b in top_runs(p)]
    for y in range(g.h):
        x = 0
        while x < g.w:
            if g.at(x, y) != SEMI or g.at(x, y - 1) == SEMI:
                x += 1
                continue
            e = x
            while e < g.w and g.at(e, y) == SEMI and g.at(e, y - 1) != SEMI:
                e += 1
            belts.append(([(float(x), float(y + g.y0)), (float(e), float(y + g.y0))], True))
            x = e
    return {'walls': walls, 'belts': belts}


def point_in(poly, x, y):
    inside = False
    j = len(poly) - 1
    for i in range(len(poly)):
        a, b = poly[i], poly[j]
        if (a[1] > y) != (b[1] > y) and x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]:
            inside = not inside
        j = i
    return inside


def top_runs(p):
    n = len(p)
    top = [p[(i + 1) % n][0] > p[i][0] for i in range(n)]
    if all(top) or not any(top):
        return []
    start = top.index(False)
    runs, cur = [], []
    for k in range(1, n + 1):
        i = (start + k) % n
        if top[i]:
            if not cur:
                cur.append(p[i])
            cur.append(p[(i + 1) % n])
        elif cur:
            runs.append(cur)
            cur = []
    if cur:
        runs.append(cur)
    return runs


# ---- level files ---------------------------------------------------------------------------------------------------------
def load_level(path):
    d = json.loads(Path(path).read_text(encoding='utf-8-sig'))
    raw = zlib.decompress(base64.b64decode(d['TileData']))
    w = int(d.get('MaxPage', 16)) * 16
    h = int(d.get('MaxVerticalPage', 1)) * 16
    if len(raw) == 2 * w * h:
        tiles = list(struct.unpack('<%dH' % (w * h), raw))
    else:
        tiles = list(raw)
        h = len(tiles) // w
    return d, tiles, w, h


# ---- skin bake (install) ---------------------------------------------------------------------------------------------------
def _img(p):
    return np.asarray(Image.open(p).convert('RGBA'), dtype=np.float64) / 255.0


def _dir(lat, lon):  # same convention as tools/wonder/scene3d.py _dir (lon 90 = toward the camera, fitted)
    la, lo = math.radians(lat), math.radians(lon)
    return np.array([math.cos(la) * math.cos(lo), math.sin(la), math.cos(la) * math.sin(lo)])


def _aces(x):
    return np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)


def bake_skin(wonderu=WONDERU):
    """-> dict of PIL images: Kabe (1024 lit wall fill), Obi (128 grass lip)."""
    tex = wonderu / 'terrain' / 'tex'
    env = json.loads((wonderu / 'renderer' / 'env_grassland.json').read_text())
    fl = env['FieldLight']  # [I] the terrain uses the Field light set (FieldLight); backdrop materials use DvLight
    main = fl['Main']
    L = _dir(main['Latitude'], main['Longitude'])
    # Kabe: AZen (FullHit skin [C DefaultBgUnitSkinConfigTable]) albedo, relief from its normal map under the Field sun,
    # normalised so a flat face keeps the albedo as is [I], emission diamonds brightened (emission intensity 0.3 [C]).
    alb = _img(tex / 'UnitHajimariSougenAZenKabeMat_Alb.png')[..., :3]
    nrm = _img(tex / 'UnitHajimariSougenAZenKabeMat_Nrm.png')
    nx, ny = nrm[..., 0] * 2 - 1, nrm[..., 1] * 2 - 1        # [I] OpenGL convention: +G = up on screen
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
    ndl = nx * L[0] + ny * L[1] + nz * L[2]
    A, K = 0.8, 0.5                                           # ambient / sun share [I]
    shade = (A + K * np.clip(ndl, 0, None)) / (A + K * L[2])
    emi = _img(tex / 'UnitHajimariSougenAZenKabeMat_Emi.png')[..., :3].mean(axis=2)
    kabe = np.clip(alb * shade[..., None] + alb * emi[..., None] * 0.3 * 2.0, 0, 1)
    kabe_img = Image.fromarray((kabe * 255 + 0.5).astype(np.uint8), 'RGB').convert('RGBA')

    # Obi: the AZen Obi has no shape texture; its colour is const_color0-2 [C]. Shape = AHan Obi leaves (OP), shading = AHan Obi
    # albedo [I]. Colours lit as a top face with the Field sun + sky, our tone map (Backdrop3DGL: exposure 0.24, ACES, sat 1.12) [I].
    cc = [np.array(c) for c in [(0.06, 0.19, 0.01), (0.04, 0.16, 0.02), (0.02, 0.12, 0.01)]]
    mc = main['Color']
    sun = np.array([mc['R'], mc['G'], mc['B']]) * main['Intensity'] * max(L[1], 0)
    hs = fl['Hemi']['Sky']
    irr = sun + np.array([hs['R'], hs['G'], hs['B']]) * fl['Hemi']['Intensity']

    def lit(c):
        v = _aces(c * irr * 0.24) ** (1 / 2.2)
        lum = v @ np.array([0.299, 0.587, 0.114])
        return np.clip(lum + (v - lum) * 1.12, 0, 1)

    c0, c1, c2 = lit(cc[0]), lit(cc[1]), lit(cc[2])
    op = _img(tex / 'UnitHajimariSougenAHanObiMat_OP.png')[..., 0]
    shp = _img(tex / 'UnitHajimariSougenAHanObiMat_Alb.png')[..., :3].mean(axis=2)
    H, W = op.shape
    v = (np.arange(H)[:, None] + 0.5) / H * np.ones((1, W))
    t1 = np.clip(v / 0.3, 0, 1)[..., None]
    t2 = np.clip((v - 0.3) / 0.3, 0, 1)[..., None]
    col = np.where(v[..., None] < 0.3, c0 * (1 - t1) + c1 * t1, c1 * (1 - t2) + c2 * t2)
    col = col * (0.6 + 0.4 * shp)[..., None]
    obi = np.dstack([col, op])
    obi_img = Image.fromarray((np.clip(obi, 0, 1) * 255 + 0.5).astype(np.uint8), 'RGBA')
    return {'Kabe': kabe_img, 'Obi': obi_img}


# ---- recipe renderer -------------------------------------------------------------------------------------------------------
def render(outl, x0, y0, x1, y1, S, skin, fill=True):
    """Renders walls + rim + lip for the tile-unit box [x0,x1) x [y0,y1) at S px per unit. Returns RGBA (numpy float)."""
    W, H = int(round((x1 - x0) * S)), int(round((y1 - y0) * S))
    ss = 4
    m = Image.new('L', (W * ss, H * ss), 0)
    d = ImageDraw.Draw(m)
    tp = lambda p: [((q[0] - x0) * S * ss, (q[1] - y0) * S * ss) for q in p]
    for w in outl['walls']:
        d.polygon(tp(w['external']), fill=255)
    for w in outl['walls']:
        for h in w['internal']:
            d.polygon(tp(h), fill=0)
    inside = np.asarray(m.resize((W, H), Image.BOX), dtype=np.float64) / 255.0
    px = x0 + (np.arange(W) + 0.5) / S
    py = y0 + (np.arange(H) + 0.5) / S
    X, Y = np.meshgrid(px, py)
    rgb = np.zeros((H, W, 3))
    alpha = np.zeros((H, W))
    if fill:
        k = skin['Kabe'].resize((int(KABE_PERIOD * S), int(KABE_PERIOD * S)), Image.LANCZOS)
        ka = np.asarray(k, dtype=np.float64)[..., :3] / 255.0
        P = ka.shape[0]
        iu = np.floor(np.mod(X, KABE_PERIOD) / KABE_PERIOD * P).astype(int) % P
        iv = np.floor(np.mod(Y, KABE_PERIOD) / KABE_PERIOD * P).astype(int) % P
        rgb = ka[iv, iu]
        alpha = inside.copy()

    def over(src_rgb, src_a):
        nonlocal rgb, alpha
        out_a = src_a + alpha * (1 - src_a)
        safe = np.where(out_a > 0, out_a, 1)
        rgb = (src_rgb * src_a[..., None] + rgb * (alpha * (1 - src_a))[..., None]) / safe[..., None]
        alpha = out_a

    # rim: per pixel the nearest edge within RIM_WIDTH on the solid side
    best = np.full((H, W), RIM_WIDTH)
    ra = np.zeros((H, W))
    rw = np.zeros((H, W), bool)
    for w in outl['walls']:
        for p in [w['external']] + w['internal']:
            n = len(p)
            for i in range(n):
                a, b = p[i], p[(i + 1) % n]
                dx, dy = b[0] - a[0], b[1] - a[1]
                ln = math.hypot(dx, dy)
                ix, iy = -dy / ln, dx / ln                      # inward (right) normal, y down
                white, a0 = rim_style(-ix, -iy)
                bx0, bx1 = min(a[0], b[0]) - RIM_WIDTH, max(a[0], b[0]) + RIM_WIDTH
                by0, by1 = min(a[1], b[1]) - RIM_WIDTH, max(a[1], b[1]) + RIM_WIDTH
                c0, c1 = max(int((bx0 - x0) * S), 0), min(int((bx1 - x0) * S) + 1, W)
                r0, r1 = max(int((by0 - y0) * S), 0), min(int((by1 - y0) * S) + 1, H)
                if c0 >= c1 or r0 >= r1:
                    continue
                sx, sy = X[r0:r1, c0:c1] - a[0], Y[r0:r1, c0:c1] - a[1]
                t = (sx * dx + sy * dy) / (ln * ln)
                dist = sx * ix + sy * iy                         # depth inside, along the inward normal
                ok = (t >= 0) & (t <= 1) & (dist >= 0) & (dist < best[r0:r1, c0:c1])
                best[r0:r1, c0:c1] = np.where(ok, dist, best[r0:r1, c0:c1])
                ra[r0:r1, c0:c1] = np.where(ok, a0 * (1 - dist / RIM_WIDTH), ra[r0:r1, c0:c1])
                rw[r0:r1, c0:c1] = np.where(ok, white, rw[r0:r1, c0:c1])
    ra = ra * inside
    over(np.where(rw[..., None], 1.0, 0.0) * np.ones(3), ra)

    # lip: every unit piece of each wall belt, top on the surface, the Obi texture across, u = x mod 1
    obi = np.asarray(skin['Obi'], dtype=np.float64) / 255.0
    OH, OW = obi.shape[:2]
    for pts, semi in outl['belts']:
        if semi:
            continue  # one-way platforms keep their tile art in step 1
        for i in range(len(pts) - 1):
            a, b = pts[i], pts[i + 1]
            c0, c1 = max(int((a[0] - x0) * S), 0), min(int((b[0] - x0) * S), W)
            if c0 >= c1:
                continue
            xs = X[0, c0:c1]
            ys = a[1] + (b[1] - a[1]) * (xs - a[0]) / (b[0] - a[0])
            top = min(a[1], b[1])
            r0, r1 = max(int((top - y0) * S), 0), min(int((max(a[1], b[1]) + LIP_HEIGHT - y0) * S) + 1, H)
            if r0 >= r1:
                continue
            v = (Y[r0:r1, c0:c1] - ys[None, :]) / LIP_HEIGHT
            u = np.mod(xs, 1.0)[None, :] * np.ones_like(v)
            ok = (v >= 0) & (v < 1)
            iu = np.clip((u * OW).astype(int), 0, OW - 1)
            iv = np.clip((v * OH).astype(int), 0, OH - 1)
            s = obi[iv, iu]
            sa = np.where(ok, s[..., 3], 0)
            sub_rgb, sub_a = rgb[r0:r1, c0:c1], alpha[r0:r1, c0:c1]
            out_a = sa + sub_a * (1 - sa)
            safe = np.where(out_a > 0, out_a, 1)
            rgb[r0:r1, c0:c1] = (s[..., :3] * sa[..., None] + sub_rgb * (sub_a * (1 - sa))[..., None]) / safe[..., None]
            alpha[r0:r1, c0:c1] = out_a
    return np.dstack([rgb, alpha])


def to_img(rgba, bg=None):
    im = Image.fromarray((np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8), 'RGBA')
    if bg is not None:
        b = Image.new('RGBA', im.size, bg)
        b.alpha_composite(im)
        return b
    return im


# ---- 2D fallback sheets ----------------------------------------------------------------------------------------------------
PIECE = 32  # px per tile in the 2D sheets (drawn at 16 world px, linear)
SLOPE_CONTEXT = [  # (rows, centre x) per slope tile 0x300..0x305: typical neighbours, cropped to the slope cell [I]
    (["./#", "###"], 1), (["#\\.", "###"], 1), ([".lh#", "####"], 1), ([".lh#", "####"], 2),
    (["#HL.", "####"], 1), (["#HL.", "####"], 2)]
CH = {'#': SOLID, '.': EMPTY, '/': SLOPE0, '\\': SLOPE0 + 1, 'l': SLOPE0 + 2, 'h': SLOPE0 + 3, 'H': SLOPE0 + 4, 'L': SLOPE0 + 5}


def bake_2d(skin):
    """-> Fill2D (16x16 tiles of the wall pattern), Edges2D (256 rim + lip overlays by neighbour mask), Slopes2D (6 slopes)."""
    out = {}
    out['Fill2D'] = skin['Kabe'].resize((16 * PIECE, 16 * PIECE), Image.LANCZOS)
    edges = Image.new('RGBA', (16 * PIECE, 16 * PIECE), (0, 0, 0, 0))
    nb = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]  # bit 0 N, 1 NE, 2 E, 3 SE, 4 S, 5 SW, 6 W, 7 NW
    for mask in range(256):
        rows = [[EMPTY] * 3 for _ in range(3)]
        rows[1][1] = SOLID
        for bit, (dx, dy) in enumerate(nb):
            if mask >> bit & 1:
                rows[1 + dy][1 + dx] = SOLID
        o = trace(Grid(rows))
        r = render(o, 1, 1, 2, 2, PIECE, skin, fill=False)
        edges.paste(to_img(r), ((mask % 16) * PIECE, (mask // 16) * PIECE))
    out['Edges2D'] = edges
    slopes = Image.new('RGBA', (6 * PIECE, PIECE), (0, 0, 0, 0))
    for i, (rows, cx) in enumerate(SLOPE_CONTEXT):
        g = Grid([[CH[c] for c in r] for r in rows])
        o = trace(g)
        r = render(o, cx, 0, cx + 1, 1, PIECE, skin)
        slopes.paste(to_img(r), (i * PIECE, 0))
    out['Slopes2D'] = slopes
    return out


# ---- commands --------------------------------------------------------------------------------------------------------------
def cmd_install(a):
    wonderu, data = Path(a.wonderu), Path(a.data)
    if not (wonderu / 'terrain' / 'tex').is_dir():
        sys.exit(f'no WonderU terrain textures in {wonderu}')
    if not (data / 'Resources' / 'GameThemes' / 'Wonder').is_dir():
        sys.exit(f'no Wonder style folder in {data}')
    skin = bake_skin(wonderu)
    files = {'Kabe': skin['Kabe'], 'Obi': skin['Obi'], **bake_2d(skin)}
    dst = data.joinpath(*SKIN_DIR)
    stamp = time.strftime('%Y%m%d-%H%M%S')
    for name, im in files.items():
        p = dst / f'{name}.png'
        if p.exists():
            b = Path(a.backup) / stamp / p.relative_to(data)
            b.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, b)
            print('backed up', p, '->', b)
    dst.mkdir(parents=True, exist_ok=True)
    for name, im in files.items():
        im.save(dst / f'{name}.png')
        print('wrote', dst / f'{name}.png', im.size)


def course_cells(units, pad_rows=0):
    """Real Course001 outlines (Wonder, y up) -> a cell grid in our tiles (y down), by sampling the polygons per column."""
    walls = [w for u in units for w in u['walls']]
    polys = [([(p[0], p[1]) for p in w['external']['points']], [[(p[0], p[1]) for p in r['points']] for r in w['internal']])
             for w in walls]
    xs = [p[0] for e, _ in polys for p in e]
    ys = [p[1] for e, _ in polys for p in e]
    X0, X1 = int(math.floor(min(xs))), int(math.ceil(max(xs)))
    ytop = int(math.ceil(max(ys))) + 4
    ybot = int(math.floor(min(ys)))

    def solid(x, y):
        for e, holes in polys:
            if point_in(e, x, y) and not any(point_in(h, x, y) for h in holes):
                return True
        return False

    def height8(x, ytop_cell):  # solid eighths in the column at x inside the cell whose top is ytop_cell (from the bottom)
        n = 0
        for k in range(8):
            if solid(x, ytop_cell - 1 + (k + 0.5) / 8):
                n += 1
        return n

    kinds = {(8, 8): SOLID, (0, 0): EMPTY, (0, 8): SLOPE0, (8, 0): SLOPE0 + 1, (0, 4): SLOPE0 + 2, (4, 8): SLOPE0 + 3,
             (8, 4): SLOPE0 + 4, (4, 0): SLOPE0 + 5}
    rows = []
    for r in range(ytop - ybot):
        yt = ytop - r
        row = []
        for x in range(X0, X1):
            hl, hr = height8(x + 0.03, yt), height8(x + 0.97, yt)
            q = lambda h: min((0, 4, 8), key=lambda v: abs(v - h))
            row.append(kinds.get((q(hl), q(hr)), SOLID if hl + hr >= 8 else EMPTY))
        rows.append(row)
    return rows, X0, ytop


def write_map(rows, path, title):
    """A Revival level (Neoarc's Mario Map v2.4 JSON) with these cells, for the in-game comparison (not for git: Nintendo layout)."""
    h = len(rows)
    w = len(rows[0])
    pages, vpages = (w + 15) // 16, (h + 15) // 16
    W, H = pages * 16, vpages * 16
    tiles = [0] * (W * H)
    off = H - h  # bottom-align
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            t = 0
            if c == SOLID:
                t = 121
            elif c >= SLOPE0:
                t = 0x300 + c - SLOPE0
            tiles[(y + off) * W + x] = t
    data = base64.b64encode(zlib.compress(struct.pack('<%dH' % len(tiles), *tiles))).decode()
    lvl = {"BackgroundColor": -9401345, "CanGoBack": False, "Creator": "Revival", "Enemy": [], "EventObject": [], "Item": [],
           "MapObject": [], "MaxPage": pages, "MaxVerticalPage": vpages, "Theme": "Overworld", "GameTheme": "Wonder",
           "TileData": data, "Title": title, "Version": "Neoarc's Mario Map v2.4"}
    Path(path).write_text(json.dumps(lvl, indent=1))
    return W, H, off


def draw_outlines(im, loops, x0, y0, S, col, width=2):
    d = ImageDraw.Draw(im)
    for p in loops:
        q = [((x - x0) * S, (y - y0) * S) for x, y in p]
        d.line(q + q[:1], fill=col, width=width)


def cmd_preview(a):
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    skin = bake_skin(Path(a.wonderu))
    skin['Kabe'].save(out / 'skin_kabe.png')
    skin['Obi'].resize((256, 256), Image.NEAREST).save(out / 'skin_obi_x2.png')
    sky = (120, 200, 248, 255)
    # 1. Course001: rebuild the tiles from the real outlines, trace them back, compare with the real outlines.
    real = json.loads((Path(a.wonderu) / 'terrain' / 'outlines.json').read_text())
    rows, X0, ytop = course_cells(real['units'])
    write_map(rows, out / 'Course001_Main_tiles.map', 'Course001 Main (tiles from the real outlines)')
    g = Grid(rows)
    ours = trace(g)
    # ours in Wonder coordinates (y up) for the match count
    to_w = lambda p: [(x + X0, ytop - y) for x, y in p]
    real_loops = [[(p[0], p[1]) for p in w['external']['points']] for u in real['units'] for w in u['walls']]
    our_loops = [to_w(w['external']) for w in ours['walls']]

    def norm(p):
        p = [(round(x, 3), round(y, 3)) for x, y in p]
        q = []
        n = len(p)
        for i in range(n):  # drop collinear points (the real rails sometimes keep them)
            a, b, c = p[i - 1], p[i], p[(i + 1) % n]
            if (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]) == 0:
                continue
            q.append(b)
        k = q.index(min(q))
        return tuple(q[k:] + q[:k])

    rs = {norm(p) for p in real_loops}
    rs |= {norm(list(reversed(p))) for p in real_loops}
    match = sum(1 for p in our_loops if norm(p) in rs or norm(list(reversed(p))) in rs)
    print(f'Course001: real walls {len(real_loops)}, ours {len(our_loops)}, identical outlines {match}')
    S = 16
    W = len(rows[0])
    seg = 135
    panels = []
    for s0 in range(0, W, seg):
        s1 = min(W, s0 + seg)
        top = 0
        pic = to_img(render(ours, s0, top, s1, len(rows), S, skin), sky)
        # outlines: real (red, converted to our grid) and ours (yellow, thin)
        real_ours = [[(x - X0, ytop - y) for x, y in p] for p in real_loops]
        draw_outlines(pic, real_ours, s0, top, S, (230, 30, 30, 255), 3)
        draw_outlines(pic, [w['external'] for w in ours['walls']], s0, top, S, (255, 235, 0, 255), 1)
        panels.append(pic)
    full = Image.new('RGBA', (panels[0].width, sum(p.height + 6 for p in panels)), (40, 40, 40, 255))
    y = 0
    for p in panels:
        full.paste(p, (0, y))
        y += p.height + 6
    full.save(out / 'course001_ours_vs_real.png')
    real_png = Path(a.wonderu) / 'terrain' / 'outlines.png'
    if real_png.exists():
        shutil.copy2(real_png, out / 'course001_real_outlines.png')
    # a close-up of the first slopes at 64 px per unit (the look)
    s0 = 80 - X0
    close = to_img(render(ours, s0 - 4, 8, s0 + 26, len(rows) - 2, 64, skin), sky)
    close.save(out / 'course001_closeup.png')
    # 2. shapes: L, hole, slopes both ways, pillar, island, platform
    shapes = ["........................",
              "........................",
              "..............#.........",
              ".....##.......#.....---.",
              "....l######...#.........",
              "...lh#######..#./\\......",
              "#./#######.#..#.##......",
              "########..##..#####HL...",
              "########..##..#######...",
              "#############..#########",
              "#############..#########"]
    g2 = Grid([[CH.get(c, SEMI if c == '-' else EMPTY) for c in r] for r in shapes])
    o2 = trace(g2)
    to_img(render(o2, 0, 0, len(shapes[0]), len(shapes), 48, skin), sky).save(out / 'shapes_mesh.png')
    # 3. level files
    for lp in a.levels:
        d, tiles, w, h = load_level(lp)
        gl = grid_from_tiles(tiles, w, h)
        ol = trace(gl)
        n = min(w, 64)
        im = to_img(render(ol, 0, 0, n, h, 16, skin), sky)
        im.save(out / (Path(lp).stem.replace(' ', '_') + '_mesh.png'))
    # 4. the 2D fallback sheets, and the shapes drawn with them
    sheets = bake_2d(skin)
    for k, im in sheets.items():
        im.save(out / f'sheet_{k}.png')
    fb = render_2d(g2, sheets, sky)
    fb.save(out / 'shapes_2d_fallback.png')
    print('previews in', out)


def piece_of(g, x, y):
    """2D fallback piece: ('slope', i) or ('solid', mask) -- same rule as WonderTerrain::pieceAt."""
    c = g.at(x, y)
    if c >= SLOPE0:
        return ('slope', c - SLOPE0)
    nb = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]
    m = 0
    for bit, (dx, dy) in enumerate(nb):
        if is_ground(g.at(x + dx, y + dy)):
            m |= 1 << bit
    return ('solid', m)


def render_2d(g, sheets, bg, S=48):
    im = Image.new('RGBA', (g.w * S, g.h * S), bg)
    fill, edges, slopes = sheets['Fill2D'], sheets['Edges2D'], sheets['Slopes2D']
    for y in range(g.h):
        for x in range(g.w):
            c = g.at(x, y)
            if not is_ground(c):
                continue
            kind, i = piece_of(g, x, y)
            if kind == 'slope':
                p = slopes.crop((i * PIECE, 0, (i + 1) * PIECE, PIECE))
            else:
                p = fill.crop(((x % 16) * PIECE, ((y + g.y0) % 16) * PIECE, (x % 16 + 1) * PIECE, ((y + g.y0) % 16 + 1) * PIECE))
                p.alpha_composite(edges.crop(((i % 16) * PIECE, (i // 16) * PIECE, (i % 16 + 1) * PIECE, (i // 16 + 1) * PIECE)))
            im.alpha_composite(p.resize((S, S), Image.LANCZOS), (x * S, y * S))
    return im


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    i = sub.add_parser('install')
    i.add_argument('--wonderu', default=str(WONDERU))
    i.add_argument('--data', default=str(DATA_WONDER))
    i.add_argument('--backup', default=str(BACKUP))
    p = sub.add_parser('preview')
    p.add_argument('--wonderu', default=str(WONDERU))
    p.add_argument('--out', default=str(OUT_PREVIEW))
    p.add_argument('levels', nargs='*')
    a = ap.parse_args()
    {'install': cmd_install, 'preview': cmd_preview}[a.cmd](a)


if __name__ == '__main__':
    main()
