"""Mario's 3D model, skeleton and animations, read from the n64decomp/sm64 C sources (actors/mario, assets/anims).

    load_mario()            -> Model: parts (20 animated bones) with their triangles in bone space
    load_anim(0x48)         -> Anim (MARIO_ANIM_WALKING) ; anim.pose(frame) -> per-bone (translation, rotation)
    model.posed(anim, f)    -> world-space triangles [(3x3 verts, normal-per-vertex, uv, texture name, colour)]

Transforms follow src/game/rendering_graph_node.c (geo_process_animated_part) and src/engine/math_util.c
(mtxf_rotate_xyz_and_translate): row vectors, v' = v * M, angles are s16 (0x10000 = one turn).
"""
import glob, math, os, re
from functools import lru_cache
import numpy as np
from rom import DECOMP

MARIO = os.path.join(DECOMP, 'actors', 'mario')

# The high-poly body (actors/mario/geo.inc.c, mario_geo_body), flattened in traversal order = animation order.
# (parent, static translation, display lists drawn at this bone). Switch cases use the in-game defaults:
# cap on, eyes open, fists (right hand open is used for some poses by swapping the DL).
BONES = [
    (-1, (0, 0, 0), []),                                  # 0 root
    (0, (0, 0, 0), ['mario_butt']),                       # 1
    (1, (68, 0, 0), ['mario_torso']),                     # 2
    (2, (87, 0, 0), ['mario_cap_on_eyes_front']),         # 3 head
    (2, (67, -10, 79), []),                               # 4 left shoulder
    (4, (0, 0, 0), ['mario_left_arm']),                   # 5
    (5, (65, 0, 0), ['mario_left_forearm_shared_dl']),    # 6
    (6, (60, 0, 0), ['mario_left_hand_closed']),          # 7
    (2, (68, -10, -79), []),                              # 8 right shoulder
    (8, (0, 0, 0), ['mario_right_arm']),                  # 9
    (9, (65, 0, 0), ['mario_right_forearm_shared_dl']),   # 10
    (10, (60, 0, 0), ['mario_right_hand_closed']),        # 11
    (1, (13, -8, 42), []),                                # 12 left hip
    (12, (0, 0, 0), ['mario_left_thigh']),                # 13
    (13, (89, 0, 0), ['mario_left_leg_shared_dl']),       # 14
    (14, (67, 0, 0), ['mario_left_foot']),                # 15
    (1, (13, -8, -42), []),                               # 16 right hip
    (16, (0, 0, 0), ['mario_right_thigh']),               # 17
    (17, (89, 0, 0), ['mario_right_leg_shared_dl']),      # 18
    (18, (67, 0, 0), ['mario_right_foot']),               # 19
]
HANDS = {'fist': ('mario_left_hand_closed', 'mario_right_hand_closed'),
         'open': ('mario_left_hand_open', 'mario_right_hand_open'),
         'peace': ('mario_left_hand_closed', 'mario_right_hand_peace')}
EYES = {'open': 'mario_cap_on_eyes_front', 'half': 'mario_cap_on_eyes_half_closed',
        'closed': 'mario_cap_on_eyes_closed', 'dead': 'mario_cap_on_eyes_dead'}


def _ints(s):
    return [int(v, 0) for v in re.findall(r'-?0x[0-9a-fA-F]+|-?\d+', s)]


def _args(call):
    return [a.strip() for a in call.split(',')]


@lru_cache(maxsize=None)
def _source():
    src = open(os.path.join(MARIO, 'model.inc.c'), encoding='utf-8').read()
    src = re.sub(r'//[^\n]*', '', src)
    vtx, gfx, lights, tex = {}, {}, {}, {}
    for m in re.finditer(r'static const Vtx (\w+)\[\] = \{(.*?)\n\};', src, re.S):
        rows = re.findall(r'\{\{\{([^}]*)\}, *0, *\{([^}]*)\}, *\{([^}]*)\}\}\}', m.group(2))
        vtx[m.group(1)] = [(_ints(p), _ints(st), [v - 256 if v > 127 else v for v in _ints(n)[:3]]) for p, st, n in rows]
    for m in re.finditer(r'Lights1 (\w+) = gdSPDefLights1\(([^)]*)\)', src):
        v = _ints(m.group(2))
        lights[m.group(1)] = (tuple(v[0:3]), tuple(v[3:6]))
    for m in re.finditer(r'Texture (\w+)\[\] = \{\s*#include "([^"]+)\.inc\.c"', src):
        tex[m.group(1)] = m.group(2) + '.png'
    for m in re.finditer(r'const Gfx (\w+)\[\] = \{(.*?)\n\};', src, re.S):
        cmds = []
        for c in re.finditer(r'(gs\w+)\((.*?)\),?\s*$', m.group(2), re.M):
            cmds.append((c.group(1), c.group(2)))
        gfx[m.group(1)] = cmds
    return vtx, gfx, lights, tex


def new_state():
    return {'buf': [None] * 32, 'light': ((127, 127, 127), (255, 255, 255)), 'tex': None, 'textured': False}


def display_list(name, state=None):
    """Run a Gfx list like the RSP would: -> [(verts 3x3, normals 3x3, st 3x2, texture asset or None, (ambient, diffuse))].
    Pass one state through several lists: the *_shared_dl parts reuse the colour their parent part set."""
    vtx, gfx, lights, tex = _source()
    out = []
    state = state if state is not None else new_state()

    def run(n):
        for op, a in gfx[n]:
            if op == 'gsSPDisplayList':
                run(a.strip())
            elif op == 'gsSPLight':
                m = re.match(r'&(\w+)\.l', a.strip())
                if m:
                    state['light'] = lights[m.group(1)]
            elif op == 'gsDPSetCombineMode':
                cc = _args(a)[0]
                state['textured'] = 'SHADE' not in cc or 'DECAL' in cc or 'BLEND' in cc or 'MODULATE' in cc
            elif op == 'gsDPSetTextureImage':
                state['tex'] = tex.get(_args(a)[-1])
            elif op == 'gsDPLoadTextureBlock':
                state['tex'] = tex.get(_args(a)[0])
            elif op == 'gsSPVertex':
                sym, cnt, v0 = _args(a)
                off = 0
                if '+' in sym:
                    sym, o = sym.split('+'); off = int(o.strip(), 0); sym = sym.strip()
                for i in range(int(cnt, 0)):
                    state['buf'][int(v0, 0) + i] = vtx[sym][off + i]
            elif op in ('gsSP1Triangle', 'gsSP2Triangles'):
                ix = _ints(a)
                tris = [ix[0:3]] if op == 'gsSP1Triangle' else [ix[0:3], ix[4:7]]
                for t in tris:
                    vs = [state['buf'][i] for i in t]
                    out.append((np.array([v[0] for v in vs], float), np.array([v[2] for v in vs], float) / 127.0,
                                np.array([v[1] for v in vs], float) / 32.0,
                                state['tex'] if state['textured'] else None, state['light']))
    run(name)
    return out


def rot_matrix(rx, ry, rz):
    """mtxf_rotate_xyz_and_translate's 3x3 (row-vector convention)."""
    a = [v * 2 * math.pi / 65536.0 for v in (rx, ry, rz)]
    sx, cx, sy, cy, sz, cz = math.sin(a[0]), math.cos(a[0]), math.sin(a[1]), math.cos(a[1]), math.sin(a[2]), math.cos(a[2])
    return np.array([[cy * cz, cy * sz, -sy],
                     [sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy],
                     [cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy]])


class Anim:
    def __init__(self, name, header, indices, values):
        self.name = name
        self.flags, self.ydiv, self.start, self.loop_start, self.frames = header[:5]
        self.indices, self.values = indices, values

    def _ch(self, k, f):
        cnt, off = self.indices[2 * k], self.indices[2 * k + 1]
        return self.values[off + (f if f < cnt else cnt - 1)]

    def pose(self, f):
        """-> (root translation (x, y, z), [rotation (rx, ry, rz)] * 20)."""
        f = int(f) % max(1, self.frames)
        tr = [self._ch(i, f) for i in range(3)]
        rots = [tuple(self._ch(3 + 3 * b + i, f) for i in range(3)) for b in range(len(BONES))]
        return tr, rots


@lru_cache(maxsize=None)
def _anims():
    out = {}
    for p in glob.glob(os.path.join(DECOMP, 'assets', 'anims', 'anim_*.inc.c')):
        s = open(p, encoding='utf-8').read()
        arr = {m.group(1): m.group(2) for m in re.finditer(r'static const [us]16 (\w+)\[\] = \{(.*?)\};', s, re.S)}
        for m in re.finditer(r'struct Animation (anim_\w+)\[\] = \{(.*?)\};', s, re.S):
            body = m.group(2)
            hdr = _ints(body.split('ANIMINDEX')[0])
            name = m.group(1)
            vname, iname = re.search(r'\),\s*(\w+),\s*(\w+),', body).groups()   # values, indices (may be shared)
            idx = [v & 0xFFFF for v in _ints(arr[iname])]
            val = [((v & 0xFFFF) ^ 0x8000) - 0x8000 for v in _ints(arr[vname])]
            out[int(name.split('_')[1], 16)] = Anim(name, hdr, idx, val)
    return out


def load_anim(anim_id):
    return _anims()[anim_id]


class Model:
    def __init__(self, hands='fist', eyes='open'):
        self.parts = []
        st = new_state()
        for i, (par, t, dls) in enumerate(BONES):
            if i == 3:
                dls = [EYES[eyes]]
            if i in (7, 11):
                dls = [HANDS[hands][0 if i == 7 else 1]]
            tris = []
            for d in dls:
                tris += display_list(d, st)
            self.parts.append(tris)

    def bone_mats(self, anim=None, frame=0, rest_y=None):
        """World 4x4 row-vector matrices per bone. Root x/z translation dropped (we draw him in place); y kept."""
        if anim is None:
            tr, rots = (0, 0, 0), [(0, 0, 0)] * len(BONES)
        else:
            tr, rots = anim.pose(frame)
        mats = []
        for i, (par, t, _) in enumerate(BONES):
            tt = np.array(t, float)
            if i == 0:
                tt = tt + np.array([0, tr[1], 0], float)
            m = np.eye(4)
            m[:3, :3] = rot_matrix(*rots[i])
            m[3, :3] = tt
            mats.append(m if par < 0 else m @ mats[par])
        return mats

    def posed(self, anim=None, frame=0):
        """-> list of (world verts 3x3, world normals 3x3, st, tex, light)."""
        mats = self.bone_mats(anim, frame)
        out = []
        for i, tris in enumerate(self.parts):
            M = mats[i]
            for v, n, st, tex, light in tris:
                wv = v @ M[:3, :3] + M[3, :3]
                wn = n @ M[:3, :3]
                out.append((wv, wn, st, tex, light, i))
        return out
