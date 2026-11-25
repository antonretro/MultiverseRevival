"""Any SM64 actor (Goomba, Koopa, Bob-omb, ...): model, skeleton and animations read from the n64decomp/sm64 sources,
like model.py does for Mario, but generic: the bone tree comes from the actor's geo layout (actors/<dir>/geo.inc.c).

    a = Actor('goomba', 'goomba_geo')        # actors/goomba: model.inc.c, geo.inc.c, anims/
    a.anims                                   # [Anim] in anims/table.inc.c order
    a.posed(anim, frame, cam_R)               # world triangles for render.draw / render.draw_hd

Geo layout walk (src/engine/geo_layout.c, src/game/rendering_graph_node.c): GEO_ANIMATED_PART = a bone that takes the
next animation channel (rotation; the first one also the root translation); GEO_DISPLAY_LIST / GEO_TRANSLATE_NODE draw
at the current bone; GEO_SWITCH_CASE draws one child (case 0 unless `cases` says otherwise); GEO_BILLBOARD turns its
children to face the camera; GEO_SCALE scales what is under it. Only drawn animated parts take channels, as in the game.
"""
import glob, os, re
from functools import lru_cache
import numpy as np
from rom import DECOMP
import model as M

ACTORS = os.path.join(DECOMP, 'actors')


@lru_cache(maxsize=None)
def source(path):
    """model.inc.c -> (vtx, gfx, lights, tex) like model._source, for any file."""
    src = re.sub(r'//[^\n]*', '', open(path, encoding='utf-8').read())
    vtx, gfx, lights, tex = {}, {}, {}, {}
    for m in re.finditer(r'static const Vtx (\w+)\[\] = \{(.*?)\n\};', src, re.S):
        rows = re.findall(r'\{\{\{([^}]*)\}, *0, *\{([^}]*)\}, *\{([^}]*)\}\}\}', m.group(2))
        vtx[m.group(1)] = [(M._ints(p), M._ints(st), [v - 256 if v > 127 else v for v in M._ints(n)[:3]]) for p, st, n in rows]
    for m in re.finditer(r'Lights1 (\w+) = gdSPDefLights1\(([^)]*)\)', src):
        v = M._ints(m.group(2))
        lights[m.group(1)] = (tuple(v[0:3]), tuple(v[3:6]))
    for m in re.finditer(r'(?:ALIGNED8 )?(?:static )?const (?:Texture|u8) (\w+)\[\] = \{\s*#include "([^"]+)\.inc\.c"', src):
        tex[m.group(1)] = m.group(2) + '.png'
    for m in re.finditer(r'const Gfx (\w+)\[\] = \{(.*?)\n\};', src, re.S):
        gfx[m.group(1)] = [(c.group(1), c.group(2)) for c in re.finditer(r'(gs\w+)\((.*?)\),?\s*$', m.group(2), re.M)]
    return vtx, gfx, lights, tex


def display_list(path, name, state):
    """model.display_list for any model file. Adds each triangle's alpha-cutout flag (texture with see-through texels)."""
    vtx, gfx, lights, tex = source(path)
    out = []

    def run(n):
        for op, a in gfx.get(n, []):
            if op == 'gsSPDisplayList':
                run(a.strip())
            elif op == 'gsSPBranchList':          # jump: the rest of this list is never run
                run(a.strip())
                return
            elif op == 'gsSPLight':
                m = re.match(r'&(\w+)\.l', a.strip())
                if m and m.group(1) in lights:
                    state['light'] = lights[m.group(1)]
            elif op == 'gsDPSetCombineMode':
                cc = M._args(a)[0]
                state['textured'] = 'SHADE' not in cc or 'DECAL' in cc or 'BLEND' in cc or 'MODULATE' in cc
            elif op == 'gsDPSetTextureImage':
                state['tex'] = tex.get(M._args(a)[-1])
            elif op in ('gsDPLoadTextureBlock', 'gsDPLoadTextureBlock_4b'):
                state['tex'] = tex.get(M._args(a)[0])
            elif op == 'gsSPVertex':
                sym, cnt, v0 = M._args(a)
                off = 0
                if '+' in sym:
                    sym, o = sym.split('+'); off = int(o.strip(), 0); sym = sym.strip()
                for i in range(int(cnt, 0)):
                    state['buf'][int(v0, 0) + i] = vtx[sym][off + i]
            elif op in ('gsSP1Triangle', 'gsSP2Triangles'):
                ix = M._ints(a)
                for t in ([ix[0:3]] if op == 'gsSP1Triangle' else [ix[0:3], ix[4:7]]):
                    vs = [state['buf'][i] for i in t]
                    if any(v is None for v in vs):
                        continue
                    out.append((np.array([v[0] for v in vs], float), np.array([v[2] for v in vs], float) / 127.0,
                                np.array([v[1] for v in vs], float) / 32.0,
                                state['tex'] if state['textured'] else None, state['light']))
    run(name)
    return out


def _geo_tree(path, geo):
    src = re.sub(r'//[^\n]*', '', open(path, encoding='utf-8').read())
    m = re.search(r'const GeoLayout ' + re.escape(geo) + r'\[\] = \{(.*?)\n\};', src, re.S)
    if not m:
        raise KeyError(f'{geo} not in {path}')
    root = {'cmd': 'ROOT', 'args': [], 'kids': []}
    stack, last = [root], None
    for c in re.finditer(r'(GEO_\w+)\((.*?)\),\s*$', m.group(1), re.M):
        cmd, args = c.group(1), [x.strip() for x in c.group(2).split(',')] if c.group(2).strip() else []
        if cmd == 'GEO_OPEN_NODE':
            stack.append(last)
        elif cmd == 'GEO_CLOSE_NODE':
            last = stack.pop()               # a following GEO_OPEN_NODE adds more children to the same node
        elif cmd in ('GEO_END', 'GEO_RETURN'):
            break
        else:
            last = {'cmd': cmd, 'args': args, 'kids': []}
            stack[-1]['kids'].append(last)
    return root


class Anim(M.Anim):
    nbones = 0

    def pose(self, f):
        f = int(f) % max(1, self.frames)
        tr = [self._ch(i, f) for i in range(3)]
        nb = min(self.nbones, (len(self.indices) // 2 - 3) // 3)
        rots = [tuple(self._ch(3 + 3 * b + i, f) for i in range(3)) for b in range(nb)]
        return tr, rots + [(0, 0, 0)] * (self.nbones - nb)


class Actor:
    def __init__(self, folder, geo, cases=None, model_file='model.inc.c'):
        d = os.path.join(ACTORS, folder)
        self.model_path = os.path.join(d, model_file)
        self.cases = cases or {}
        # bones: (parent, translation, scale, billboard, animated); dls: (bone, dl name)
        self.bones, self.dls = [], []
        self._switch = 0
        self._walk(_geo_tree(os.path.join(d, 'geo.inc.c'), geo), -1, 1.0, False)
        nb = len(self.bones)
        self.anims = self._load_anims(d, nb)
        st = M.new_state()
        self.parts = [[] for _ in range(nb)]
        self.cutout = set()      # textures of alpha-layer lists: drawn with see-through texels (render.CUTOUT)
        for b, dl, layer in self.dls:
            tris = display_list(self.model_path, dl, st)
            # mtxf_billboard keeps only the position: a card ignores the GEO_SCALE above it (the Goomba / Bob-omb bodies)
            k = 1.0 if self.bones[b][3] else self.bones[b][2]
            self.parts[b] += [(v * k, n, s, t, l) for v, n, s, t, l in tris]
            if layer in ('LAYER_ALPHA', 'LAYER_TRANSPARENT', 'LAYER_TRANSPARENT_DECAL'):
                self.cutout |= {t for _, _, _, t, _ in tris if t}

    def _bone(self, parent, t, scale, bb, animated):
        self.bones.append((parent, np.array(t, float), scale, bb, animated))
        return len(self.bones) - 1

    def _walk(self, node, bone, scale, bb):
        cmd, a = node['cmd'], node['args']
        kids = node['kids']
        if cmd == 'GEO_ANIMATED_PART':
            bone = self._bone(bone, [int(x, 0) * scale for x in a[1:4]], scale, bb, True)
            if a[4] != 'NULL':
                self.dls.append((bone, a[4], a[0]))
        elif cmd == 'GEO_TRANSLATE_NODE' or cmd == 'GEO_TRANSLATE_NODE_WITH_DL':
            bone = self._bone(bone, [int(x, 0) * scale for x in a[1:4]], scale, bb, False)
            if len(a) > 4 and a[4] != 'NULL':
                self.dls.append((bone, a[4], a[0]))
        elif cmd in ('GEO_DISPLAY_LIST',):
            if bone < 0:
                bone = self._bone(-1, [0, 0, 0], scale, bb, False)
            if bb and not self.bones[bone][3]:
                bone = self._bone(bone, [0, 0, 0], scale, True, False)
            self.dls.append((bone, a[1], a[0]))
        elif cmd == 'GEO_SCALE':
            scale = scale * int(a[1], 0) / 65536.0
        elif cmd == 'GEO_BILLBOARD':
            bb = True
        elif cmd == 'GEO_SWITCH_CASE':
            k = self.cases.get(self._switch, 0)
            self._switch += 1
            if kids:
                self._walk(kids[min(k, len(kids) - 1)], bone, scale, bb)
            return
        for k in kids:
            self._walk(k, bone, scale, bb)

    def _load_anims(self, d, nb):
        files = sorted(glob.glob(os.path.join(d, 'anims', 'anim_*.inc.c')))
        found = {}
        for p in files:
            s = open(p, encoding='utf-8').read()
            arr = {m.group(1): m.group(2) for m in re.finditer(r'static const [us]16 (\w+)\[\] = \{(.*?)\};', s, re.S)}
            for m in re.finditer(r'struct Animation (\w+)\[?\]? = \{(.*?)\};', s, re.S):
                body = m.group(2)
                hdr = M._ints(body.split('ANIMINDEX')[0])
                vname, iname = re.search(r'\),\s*(\w+),\s*(\w+),', body).groups()
                if vname not in arr or iname not in arr:
                    continue
                a = Anim(m.group(1), hdr, [v & 0xFFFF for v in M._ints(arr[iname])],
                         [((v & 0xFFFF) ^ 0x8000) - 0x8000 for v in M._ints(arr[vname])])
                a.nbones = sum(1 for b in self.bones if b[4])
                found[m.group(1)] = a
        order = []
        tab = os.path.join(d, 'anims', 'table.inc.c')
        if os.path.exists(tab):
            order = re.findall(r'&(\w+)', open(tab, encoding='utf-8').read())
        return [found[n] for n in order if n in found] or list(found.values())

    def bone_mats(self, anim=None, frame=0, cam_R=None):
        tr, rots = (anim.pose(frame) if anim is not None else ((0, 0, 0), []))
        mats, k = [], 0
        for i, (par, t, scale, bb, animated) in enumerate(self.bones):
            m = np.eye(4)
            tt = t.copy()
            if animated:
                if k == 0:
                    tt = tt + np.array([0, tr[1], 0], float) * scale
                if k < len(rots):
                    m[:3, :3] = M.rot_matrix(*rots[k])
                k += 1
            m[3, :3] = tt
            w = m if par < 0 else m @ mats[par]
            if bb and cam_R is not None and not (par >= 0 and self.bones[par][3]):
                w = w.copy()
                w[:3, :3] = cam_R.T              # face the camera (the billboard's own rotation is dropped)
            mats.append(w)
        return mats

    def posed(self, anim=None, frame=0, cam_R=None):
        mats = self.bone_mats(anim, frame, cam_R)
        out = []
        for i, tris in enumerate(self.parts):
            Mx = mats[i]
            for v, n, st, tex, light in tris:
                out.append((v @ Mx[:3, :3] + Mx[3, :3], n @ Mx[:3, :3], st, tex, light, i))
        return out


class Posed:
    """Adapter for render.render / render_hd: an actor at a pose, posed() with the camera known."""

    def __init__(self, actor, cam_R):
        self.actor, self.cam_R = actor, cam_R

    def posed(self, anim=None, frame=0):
        return self.actor.posed(anim, frame, self.cam_R)
