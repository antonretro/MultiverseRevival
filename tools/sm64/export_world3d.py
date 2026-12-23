"""Turn a Super Mario 64 course into the live 3D background file the engine draws (<Theme>.mvb3).

Reads the n64decomp/sm64 checkout for the geometry (display lists) and Anthony's own ROM for the textures (rom.py); the output is
Nintendo-derived and stays out of git, only this code goes in.

    python -I tools/sm64/export_world3d.py <out folder> [Theme ...]      # default: every theme in WORLDS

What is taken from the game [C]: vertices, triangles, texture coordinates, wrap modes, the N64 lights (ambient + one directional,
which 64 keeps fixed to the camera, not to the world), vertex colours, tree positions, the course skybox (drawn by the game's 2D
sky layer) and the 45 degree lens. Ours: which side of the course faces the level, how far away it stands, and its repeats.

File: the engine's MVB3 v2 (game/render/Backdrop3D.cpp). params[40] = 1 marks an N64 world: texture x shade, no lights, no post.
"""
import glob, io, math, os, re, struct, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rom  # noqa: E402
from rom import DECOMP  # noqa: E402

UNITS = 80.0   # 64 units per tile: Mario is about 160 units tall and two tiles here
LENS = 45.0    # GEO_CAMERA_FRUSTUM_WITH_FUNC(45, ...)

# yaw: the course turned about its middle. cut: the line (64 z after the turn) where the level runs; everything nearer is left out.
# ground: the course's height there = the level's ground. x0: where on that line the level starts. (Found with a height map: the
# longest flat line with the most to see behind it.)
WORLDS = {
    'BobombBattlefield': dict(level='bob', yaw=270, cut=7168, ground=841, x0=-6144),
    'WhompsFortress': dict(level='wf', yaw=0, cut=3713, ground=922, x0=-1484),
    'CastleGrounds': dict(level='castle_grounds', yaw=0, cut=3691, ground=260, x0=-5119),
    'TallTallMountain': dict(level='ttm', yaw=0, cut=5133, ground=-4301, x0=-2175),
    'CoolCoolMountain': dict(level='ccm', yaw=90, cut=5751, ground=-1740, x0=-2687),
    'TinyHugeIsland': dict(level='thi', yaw=0, cut=6273, ground=-3583, x0=-4735),
    'ShiftingSandLand': dict(level='ssl', yaw=0, cut=7553, ground=0, x0=-7295),
    'SnowmansLand': dict(level='sl', yaw=180, cut=6272, ground=1024, x0=-4480),
    'LethalLavaLand': dict(level='lll', yaw=0, cut=6395, ground=154, x0=-1419),
    'JollyRogerBay': dict(level='jrb', yaw=180, cut=4474, ground=-918, x0=-6246),
    'WetDryWorld': dict(level='wdw', yaw=0, cut=4481, ground=0, x0=-3839),
}
BACK = 5.0   # tiles the level's own ground goes back (LevelViewer::kGroundDepth3d): the course starts there


def strip(s):
    return re.sub(r'/\*.*?\*/|//[^\n]*', '', s, flags=re.S)


def num(s):
    s = s.strip()
    try:
        return int(s, 0)
    except ValueError:
        return int(eval(s, {'__builtins__': {}}, {'qu102': lambda v: int(v * 4), 'qu510': lambda v: int(v * 32),
                                                 'qs510': lambda v: int(v * 32)}))


class Source:
    """The C arrays of a set of files: textures, vertices, lights and display lists by name."""
    def __init__(self, files):
        self.tex, self.vtx, self.light, self.dl = {}, {}, {}, {}
        for f in files:
            s = strip(open(f, encoding='utf-8', errors='replace').read())
            for n, p in re.findall(r'Texture\s+(\w+)\[\]\s*=\s*\{\s*#include\s+"([^"]+)\.inc\.c"', s):
                self.tex[n] = p + '.png'
            for n, body in re.findall(r'Vtx\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', s, flags=re.S):
                v = re.findall(r'\{\{\{\s*([^}]*)\},\s*([^,]*),\s*\{([^}]*)\},\s*\{([^}]*)\}\}\}', body)
                self.vtx[n] = [([num(x) for x in a.split(',')], [num(x) for x in c.split(',')], [num(x) for x in d.split(',')]) for a, _, c, d in v]
            for n, body in re.findall(r'Lights1\s+(\w+)\s*=\s*gdSPDefLights1\((.*?)\);', s, flags=re.S):
                self.light[n] = [num(x) for x in body.split(',')]
            for n, body in re.findall(r'Gfx\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', s, flags=re.S):
                self.dl[n] = [(c, [a.strip() for a in re.split(r',(?![^(]*\))', args)] if args.strip() else [])
                              for c, args in re.findall(r'(gs\w+)\(((?:[^()]|\([^()]*\))*)\)', body)]


LIGHT_DIR = np.array([0x28, 0x28, 0x28], float) / math.sqrt(3 * 0x28 ** 2)


class Walker:
    """Runs display lists the way the N64 does and collects triangles by material."""
    def __init__(self, src):
        self.src, self.out, self.bad = src, {}, set()

    def run(self, name, layer, xf, billboard=False):
        self.v = [None] * 32
        self.img = self.tex = None
        self.scale = (1.0, 1.0)
        self.on = False
        self.wrap = (0, 0)
        self.comb = 'G_CC_SHADE'
        self.lit = True
        self.amb = self.dif = np.array([255.0] * 3)
        self.lights = None
        self.size = None
        self.go(name, layer, xf)

    def go(self, name, layer, xf):
        if name not in self.src.dl:
            self.bad.add(name)
            return
        for c, a in self.src.dl[name]:
            if c == 'gsSPDisplayList' or c == 'gsSPBranchList':
                self.go(a[0], layer, xf)
            elif c == 'gsDPSetTextureImage':
                self.img = a[-1]
            elif c in ('gsDPLoadBlock', 'gsDPLoadTile'):
                self.tex = self.img
            elif c == 'gsDPSetTile' and a[4] == 'G_TX_RENDERTILE':
                self.wrap = (a[9], a[6])   # cms, cmt
            elif c == 'gsSPTexture':
                self.scale = (num(a[0]) / 65536.0, num(a[1]) / 65536.0)
                self.on = a[-1] == 'G_ON'
            elif c == 'gsDPSetCombineMode':
                self.comb = a[0]
            elif c == 'gsSPSetGeometryMode' and 'G_LIGHTING' in a[0]:
                self.lit = True
            elif c == 'gsSPClearGeometryMode' and 'G_LIGHTING' in a[0]:
                self.lit = False
            elif c == 'gsSPLight':
                m = re.match(r'&?(\w+)\.(l|a)', a[0])
                if m and m.group(1) in self.src.light:
                    L = np.array(self.src.light[m.group(1)], float)
                    if m.group(2) == 'a':
                        self.amb = L[:3]
                    else:
                        self.dif = L[3:6]
            elif c == 'gsSPVertex':
                src, off = (a[0].split('+') + ['0'])[:2] if '+' in a[0] else (a[0], '0')
                rows = self.src.vtx.get(src.strip().lstrip('&'))
                if rows is None:
                    self.bad.add(a[0])
                    continue
                rows = rows[num(off):]
                for i in range(num(a[1])):
                    self.v[num(a[2]) + i] = self.shade(rows[i], xf)
            elif c == 'gsSP1Triangle':
                self.tri(a[:3], layer)
            elif c == 'gsSP2Triangles':
                self.tri(a[:3], layer)
                self.tri(a[4:7], layer)

    def shade(self, row, xf):
        p, uv, col = row
        R, T = xf
        pos = R @ np.array(p, float) + T
        if self.lit:
            n = np.array([((x + 128) & 255) - 128 for x in col[:3]], float)
            n = R @ (n / max(1.0, np.linalg.norm(n)))
            n /= max(1e-6, np.linalg.norm(n))
            rgb = np.minimum(255, self.amb + self.dif * max(0.0, float(n @ LIGHT_DIR)))
        else:
            n, rgb = np.array([0.0, 0, 1]), np.array(col[:3], float)
        return pos, n, (uv[0] * self.scale[0] / 32.0, uv[1] * self.scale[1] / 32.0), (*rgb, col[3])

    def tri(self, idx, layer):
        t = [self.v[num(i)] for i in idx]
        if None in t:
            return
        textured = self.on and self.tex and 'SHADE' not in self.comb
        file = self.src.tex.get(self.tex) if textured else None
        if textured and file is None:
            self.bad.add(self.tex)
        key = (file, tuple(self.wrap) if file else ('', ''), layer)
        decal = 'DECALRGB' in self.comb
        self.out.setdefault(key, []).append([(p, n, uv, (255, 255, 255, 255) if decal else c) for p, n, uv, c in t])


def geo_lists(text):
    """(layer, display list, translation) of every GEO_DISPLAY_LIST, following the translate nodes."""
    out, stack, cur = [], [], np.zeros(3)
    pend = np.zeros(3)
    for m in re.finditer(r'(GEO_\w+)\(((?:[^()]|\([^()]*\))*)\)', text):
        c, a = m.group(1), [x.strip() for x in m.group(2).split(',')]
        if c == 'GEO_OPEN_NODE':
            stack.append(cur); cur = cur + pend; pend = np.zeros(3)
        elif c == 'GEO_CLOSE_NODE':
            if stack:
                cur = stack.pop()
        elif c in ('GEO_TRANSLATE', 'GEO_TRANSLATE_NODE'):
            pend = np.array([num(x) for x in a[1:4]], float)
        elif c == 'GEO_DISPLAY_LIST':
            out.append((a[0], a[1], cur.copy()))
    return out


def first_layout(text):
    """Area geo files hold one GeoLayout per file mostly; the one with the camera is the area itself."""
    blocks = re.findall(r'GeoLayout\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', text, flags=re.S)
    for n, b in blocks:
        if 'GEO_CAMERA_FRUSTUM' in b:
            return b, dict(blocks)
    return blocks[0][1], dict(blocks)


def course(level, area=1):
    base = os.path.join(DECOMP, 'levels', level)
    files = glob.glob(os.path.join(base, '**', '*.inc.c'), recursive=True) + glob.glob(os.path.join(DECOMP, 'bin', '*.c')) + \
        glob.glob(os.path.join(DECOMP, 'actors', 'tree', '*.c')) + [os.path.join(base, 'leveldata.c')]
    src = Source(f for f in files if os.path.isfile(f))
    w = Walker(src)
    ident = (np.eye(3), np.zeros(3))
    area_geo = strip(open(os.path.join(base, 'areas', str(area), 'geo.inc.c'), encoding='utf-8').read())
    body, _ = first_layout(area_geo)
    lists = [(l, d, t) for l, d, t in geo_lists(body)]
    # objects that never move and belong to the course's look (MODEL_LEVEL_GEOMETRY_xx + bhvStaticObject)
    script = strip(open(os.path.join(base, 'script.c'), encoding='utf-8').read())
    models = dict(re.findall(r'LOAD_MODEL_FROM_GEO\(\s*(MODEL_\w+),\s*(\w+)\)', script))
    geos = {}
    for f in glob.glob(os.path.join(base, '**', 'geo.inc.c'), recursive=True):
        for n, b in re.findall(r'GeoLayout\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', strip(open(f, encoding='utf-8').read()), flags=re.S):
            geos[n] = b
    for m in re.finditer(r'OBJECT(?:_WITH_ACTS)?\s*\(([^()]*(?:\([^()]*\)[^()]*)*)\)', script):
        a = [x.strip() for x in m.group(1).split(',')]
        if a[0] in models and models[a[0]] in geos and ('LEVEL_GEOMETRY' in a[0] or 'bhvStatic' in m.group(1)):
            pos, ry = np.array([num(x) for x in a[1:4]], float), math.radians(num(a[5]))
            R = np.array([[math.cos(ry), 0, math.sin(ry)], [0, 1, 0], [-math.sin(ry), 0, math.cos(ry)]])
            for l, d, t in geo_lists(geos[models[a[0]]]):
                lists.append((l, d, (R, pos + R @ t)))
    col = strip(open(os.path.join(base, 'areas', str(area), 'collision.inc.c'), encoding='utf-8').read())
    trees = [(n, np.array([num(x), num(y), num(z)], float)) for n, x, y, z in
             re.findall(r'SPECIAL_OBJECT\w*\(\s*(special_\w*tree\w*)\s*,\s*([-\w]+),\s*([-\w]+),\s*([-\w]+)', col)]
    return src, w, lists, trees


def tree_lists():
    """special preset -> display list of its tree model (actors/tree/geo.inc.c, in the order of the presets)."""
    s = strip(open(os.path.join(DECOMP, 'actors', 'tree', 'geo.inc.c'), encoding='utf-8').read())
    d = {n: geo_lists(b) for n, b in re.findall(r'GeoLayout\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', s, flags=re.S)}
    pick = {'special_bubble_tree': 'bubbly_tree_geo', 'special_spiky_tree': 'spiky_tree_geo', 'special_snow_tree': 'snow_tree_geo',
            'special_unknown_tree': 'bubbly_tree_geo', 'special_palm_tree': 'palm_tree_geo'}
    return {k: d.get(v, []) for k, v in pick.items()}


def build(theme):
    cfg = WORLDS[theme]
    src, w, lists, trees = course(cfg['level'], cfg.get('area', 1))
    yaw = math.radians(cfg['yaw'])
    R = np.array([[math.cos(yaw), 0, math.sin(yaw)], [0, 1, 0], [-math.sin(yaw), 0, math.cos(yaw)]])
    for l, d, t in lists:
        if isinstance(t, tuple):
            w.run(d, l, (R @ t[0], R @ t[1]))
        else:
            w.run(d, l, (R, R @ t))
    tl = tree_lists()
    for n, pos in trees:
        for l, d, t in tl.get(n, []):
            w.run(d, 'LAYER_ALPHA', (np.eye(3), R @ pos + t))   # billboards: they face the camera, which never turns here
    if w.bad:
        print('  not found:', sorted(map(str, w.bad))[:8])
    pts = np.array([v[0] for tris in w.out.values() for t in tris for v in t])
    lo, hi = pts.min(0), pts.max(0)
    print(f"{theme}: {sum(map(len, w.out.values()))} triangles, {len(w.out)} materials, box {lo.round()} .. {hi.round()}, {len(trees)} trees")
    return cfg, w.out, lo, hi


def clip(poly, z):
    """The part of a triangle at or behind z, and the cut edge (two vertices) if there is one."""
    out, edge = [], []
    for i in range(len(poly)):
        p, q = poly[i], poly[(i + 1) % len(poly)]
        ip, iq = p[0][2] <= z, q[0][2] <= z
        if ip:
            out.append(p)
        if ip != iq:
            k = (z - p[0][2]) / (q[0][2] - p[0][2])
            v = tuple(np.array(a, float) + (np.array(b, float) - np.array(a, float)) * k for a, b in zip(p, q))
            out.append(v); edge.append(v)
    return out, edge if len(edge) == 2 else []


def write(theme, out_dir):
    import make_sm64_style as style                         # the tile sheet's own choice of ground pictures
    cfg, mats, lo, hi = build(theme)
    shift = np.array([0.0, -cfg['ground'], -cfg['cut']])
    textures, meshes = [], []

    def tex(file):
        names = [t[0] for t in textures]
        if file not in names:
            im = rom.texture(file) if file else Image.new('RGBA', (4, 4), (255, 255, 255, 255))   # '': shade only
            b = io.BytesIO(); im.save(b, 'PNG')
            textures.append((file, *im.size, b.getvalue())); names.append(file)
        return names.index(file)

    skirt = []
    for (file, wrap, layer), tris in sorted(mats.items(), key=lambda kv: ('TRANSPARENT' in kv[0][2], str(kv[0]))):
        ti = tex(file or '')
        w, h = textures[ti][1:3]
        flags = 8                                            # double sided: the turn can show a course's back
        if 'ALPHA' in layer or 'TRANSPARENT' in layer:
            flags |= 1
        if 'TRANSPARENT' in layer:
            flags |= 4
        for k, f in ((0, 16), (1, 32)):
            if 'CLAMP' in wrap[k]:
                flags |= f
            elif 'MIRROR' in wrap[k] and 'NOMIRROR' not in wrap[k]:
                flags |= f << 2
        verts, idx = [], []
        for t in tris:
            poly, edge = clip(t, cfg['cut'])
            if edge and not flags & 5:
                skirt.append(edge)
            if len(poly) < 3:
                continue
            n = len(verts)
            for v in poly:
                p = (np.array(v[0]) + shift) / UNITS
                r, g, b, a = (int(max(0, min(255, round(float(x))))) for x in v[3])
                verts.append(struct.pack('<12f4B', *p, *map(float, v[1]), 1, 0, 0, 1, v[2][0] / w, v[2][1] / h, r, g, b, a))
            for i in range(1, len(poly) - 1):
                idx += [n, n + i, n + i + 1]
        meshes.append((ti, flags, verts, idx))
    # where the course is higher than the level along the cut, its open side gets a wall of the ground's own picture
    t = style.THEMES[theme]
    fill, verts, idx = tex(t['fill']), [], []
    for a, b in skirt:
        pa, pb = ((np.array(v[0]) + shift) / UNITS for v in (a, b))
        n = len(verts)
        for x, y in ((pa[0], pa[1]), (pb[0], pb[1]), (pb[0], min(pb[1], -4)), (pa[0], min(pa[1], -4))):
            verts.append(struct.pack('<12f4B', x, y, 0, 0, 0, 1, 1, 0, 0, 1, x / 4, -y / 4, 249, 249, 249, 255))
        idx += [n, n + 1, n + 2, n, n + 2, n + 3]
    if idx:
        meshes.append((fill, 8, verts, idx))
    params = [0.0] * 48
    params[2] = 15.0
    params[3] = 7.5 / math.tan(math.radians(LENS / 2))     # the play plane fills a 45 degree lens at a 240 px tall view
    params[15], params[16] = 1e6, 2e6
    for slot, key in ((41, 'top'), (42, 'fill'), (43, 'hard'), (44, 'brick')):
        params[slot] = tex(t[key]) + 1.0
    params[40] = 1.0                                        # an N64 world
    out = [b'MVB3', struct.pack('<I', 2), struct.pack('<48f', *params), struct.pack('<64f', *([0.0] * 64)), struct.pack('<I', len(textures))]
    for _, w, h, png in textures:
        out += [struct.pack('<4I', w, h, 0, len(png)), png]
    out.append(struct.pack('<I', len(meshes)))
    for ti, flags, verts, idx in meshes:
        out += [struct.pack('<3iI2f8f2I', ti, -1, -1, flags, 0, 0, *([0.0] * 8), len(verts), len(idx) // 3), b''.join(verts),
                struct.pack(f'<{len(idx)}I', *idx)]
    out += [struct.pack('<I', 1), struct.pack('<I', len(meshes)), struct.pack(f'<{len(meshes)}I', *range(len(meshes)))]
    # the whole course, then its mirror picture, and so on: the edges meet
    width = (hi[0] - lo[0]) / UNITS
    left = (lo[0] - cfg['x0']) / UNITS                       # level x of the course's left edge
    reps = []
    for k in range(-1, 5):
        if k % 2 == 0:
            reps.append((left + k * width - lo[0] / UNITS, 1.0))
        else:
            reps.append((left + k * width + hi[0] / UNITS, -1.0))
    out.append(struct.pack('<I', len(reps)))
    for x, s in reps:
        out.append(struct.pack('<I9f3ff', 0, s, 0, 0, 0, 1, 0, 0, 0, 1, x, 3.0, -BACK, 0.0))
    os.makedirs(out_dir, exist_ok=True)
    p = os.path.join(out_dir, theme + '.mvb3')
    open(p, 'wb').write(b''.join(out))
    print(f"  {p}: {os.path.getsize(p) // 1024} KB, {len(textures)} textures, course is {width:.0f} tiles wide")


if __name__ == '__main__':
    out = sys.argv[1]
    for t in sys.argv[2:] or WORLDS:
        write(t, out)
