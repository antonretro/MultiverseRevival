#!/usr/bin/env python3
"""Wonder characters and items rendered from the game's own skinned models and skeletal animations (bfres_mesh +
skeletal + render3d), with the same lit / rim / outline look as the Wonder style's blocks. One Actor per model file;
Actor.shot(anim, frame) gives an HD picture with the actor's feet at a fixed point, so frames line up in a sheet.
"""
from __future__ import annotations

from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image

import bfres_mesh
import bntx
import material_params
import render3d
import skeletal

RAW: Path | None = None    # set by the caller: tools/wonder/cache/raw

# Materials with no albedo texture of their own (colour comes from the shader): picked to match Wonder (guess).
TINT = {"Moustache": (0.20, 0.10, 0.05), "Eyebrow": (0.16, 0.08, 0.04), "Mouth": (0.45, 0.10, 0.10),
        "CoinBody": (0.965, 0.749, 0.22)}      # CoinBodyMat const_color0 (0.92, 0.52, 0.04) linear -> sRGB (confirmed)


class Actor:
    look = {}   # other lights for shot(): render3d.shade's own arguments

    def __init__(self, model: str, yaw: float = 20.0, hide=(), variant: int = 0, body_tint=None, pitch: float = 0.0):
        d = bntx.load(RAW / "Model" / f"{model}.bfres.zs")
        self.prefix = model.replace("Player", "").replace("Enemy", "").replace("Item", "").replace("Object", "")
        self.tex = {n: np.asarray(im.convert("RGBA")).astype(np.float32) / 255.0 for n, im, _ in bntx.textures(d)}
        self.params = material_params.params(d)          # the materials' own colours (const_color0...)
        self.refs = material_params.texture_refs(d, set(self.tex))   # each material's own textures
        f = d.find(b"FSKL")
        self.sk = skeletal.Skeleton(d, f)
        self._skels = {f: self.sk}                         # files with several models: one skeleton each

        def skel(m):
            if m["fskl"] not in self._skels:
                self._skels[m["fskl"]] = skeletal.Skeleton(d, m["fskl"])
            return self._skels[m["fskl"]]
        self.skel_of = skel
        self.shapes = [m for m in bfres_mesh.meshes(d)
                       if (skel(m).flags[m["bone"]] & 1) and not any(h in m["shape"] for h in hide)]
        anm = RAW / "Model" / f"{model}Anm.bfres.zs"
        self.anim = skeletal.Animations(bntx.load(anm)) if anm.exists() else None
        # Luigi's file only has his own extra clips: the base ones are Mario's (same skeleton)
        fb = RAW / "Model" / f"{model.replace('Luigi', 'Mario')}Anm.bfres.zs"
        if "Luigi" in model and fb.exists():
            base = skeletal.Animations(bntx.load(fb))
            if self.anim is None:
                self.anim = base
            else:
                for k, v in base.by_name.items():
                    if k not in self.anim.by_name:
                        self.anim.by_name[k] = ("fb", base, v)
        self.yaw = yaw
        self.pitch = pitch
        self.variant = variant
        self.body_tint = body_tint
        self.lift = 0.0

    def _albedo(self, mat: str):
        if self.variant and f"{mat}_Alb.{self.variant}" in self.tex:     # an asked-for variant (Mario's goal flag)
            return self.tex[f"{mat}_Alb.{self.variant}"][..., :3]
        refs = [t for t in self.refs.get(mat, []) if "_Alb" in t]
        if refs:
            pick = [n for n in refs if n.endswith(f".{self.variant}")] or refs
            return self.tex[pick[0]][..., :3]
        cands = [mat]
        base = mat.replace("NoRim", "")
        for lr in ("EyeLMat", "EyeRMat"):
            if base.endswith(lr):
                base = base[: -len(lr)] + "EyeMat"
        if base in ("EyeMat",):
            base = self.prefix + "EyeMat"
        cands += [base, self.prefix + base]
        for c in cands:
            names = sorted(n for n in self.tex if n.startswith(c + "_Alb"))
            if names:
                pick = [n for n in names if n.endswith(f".{self.variant}")] or names
                return self.tex[pick[0]][..., :3]
        return None

    def pose(self, anim: str | None, frame: float):
        if anim is None or self.anim is None or anim not in self.anim.by_name:
            return {}
        return self.anim.pose(anim, frame, self.sk)

    def frames(self, anim: str) -> int:
        return max(1, self.anim.frames(anim)) if self.anim and anim in self.anim.by_name else 1

    def parts(self, pose, yaw=None):
        W = self.sk.world(pose)
        th = np.radians(self.yaw if yaw is None else yaw)
        Ry = np.array([[np.cos(th), 0, np.sin(th)], [0, 1, 0], [-np.sin(th), 0, np.cos(th)]])
        ph = np.radians(self.pitch)                       # camera looking slightly down: tops lean toward it
        Rx = np.array([[1, 0, 0], [0, np.cos(ph), -np.sin(ph)], [0, np.sin(ph), np.cos(ph)]])
        Ry = Rx @ Ry
        parts, mats = [], {}
        for mid, m in enumerate(self.shapes):
            sk = self.skel_of(m)
            p, n = sk.skin(m["attrs"], W if sk is self.sk else sk.world({}), m["palette"] or ([m["bone"]] if not m["skin"] else ()), m["skin"])  # a rigid piece rides its own bone
            p = p + np.array([0.0, self.lift, 0.0])
            uv = m["attrs"]["_u0"][:, :2] if "_u0" in m["attrs"] else np.zeros((len(p), 2))  # some pieces have no UVs
            parts.append((p @ Ry.T, n @ Ry.T, uv, np.ones((len(p), 4)), m["tris"], mid))
            tint = next((v for k, v in TINT.items() if k in m["material"]), (1, 1, 1))
            alb = self._albedo(m["material"])
            if alb is not None and tint != (1, 1, 1):           # grey mask coloured by the shader (the coin)
                alb = alb.mean(-1, keepdims=True).repeat(3, -1) * 0.6 + 0.55
            if alb is None and tint == (1, 1, 1):
                c0 = self.params.get(m["material"], {}).get("const_color0")
                if c0 is not None and len(c0) >= 3 and max(c0[:3]) > 0.02:
                    tint = tuple(material_params.srgb(c0))   # the material's own colour (confirmed)
                else:
                    tint = (0.08, 0.06, 0.06)               # untextured eye / pupil parts: near black
            if self.body_tint and "Body" in m["material"] and alb is not None:
                alb = alb * np.array(self.body_tint)
            emi = next((self.tex[n] for n in sorted(self.tex) if n.startswith(m["material"] + "_Emi")), None)
            mats[mid] = dict(alb=alb, tint=tint, emi=emi, emi_k=0.3)
        return parts, mats

    def shot(self, anim, frame, units_box, ppu, yaw=None, squash=1.0):
        """Render into a fixed world box (x0, y0, x1, y1) at ppu px per unit (feet at y=0)."""
        parts, mats = self.parts(self.pose(anim, frame), yaw)
        if squash != 1.0:
            parts = [(p * np.array([1.0, squash, 1.0]), n, u, c, t, i) for p, n, u, c, t, i in parts]
        g = render3d.rasterize(parts, units_box, ppu, ss=2)
        return render3d.shade(g, mats, **{**dict(ambient=0.62, diffuse=0.55, rim=0.35, spec=0.25), **self.look})

    def height(self, anim="Wait"):
        p = np.concatenate([q[0] for q in self.parts(self.pose(anim, 0))[0]])
        return float(p[:, 1].max() - p[:, 1].min()), float(p[:, 1].min())


def item(model: str, anim: str = "Wait", **kw) -> Actor:
    """An item actor standing on its cell floor (models are centred on their origin)."""
    a = Actor(model, **kw)
    _, lo = a.height(anim)
    a.lift = -lo
    return a
