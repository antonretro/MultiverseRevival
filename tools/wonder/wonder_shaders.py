#!/usr/bin/env python3
"""Bring-your-own Wonder shaders for the live 3D backgrounds (Backdrop3D GPU path).

NOTHING generated from the game goes into git. This file only holds OUR code: it reads the player's own shader cache
translation (Ryujinx's offline GLSL dump of the shaders Wonder ran on their machine: <out>/manifest.tsv, analysis.tsv,
state/pNNNN.txt, glsl/pNNNN_{vs,fs}.glsl), picks the program each background material uses, and adapts that GLSL
mechanically to our GL 3.3 / GLES 3.0 path. The adapted files are written next to the style's .mvb3 on the player's
machine (Data/.../Backdrop3D/<Theme>.wshader/), never into the repo.

    python -I tools/wonder/wonder_shaders.py match <Theme> --shaders <out dir>        # material -> program table + evidence
    python -I tools/wonder/wonder_shaders.py slots <program> --shaders <out dir>      # constant buffer slot kinds per stage
    python -I tools/wonder/wonder_shaders.py adapt <program> --shaders <out dir> --to <dir> [--es]

Constant buffers (Maxwell slots cN, numbered per stage; the same block sits in different slots in different variants, so
the slot -> block kind table is worked out per program from which rows each slot reads; layouts below are what the
shaders' maths shows, labels: CONFIRMED = read off the shader maths, GUESS = ours):
  scene    vs rows 0-2 view (3x4), 7-10 projection, 11-13.w camera position; fs 14.x/15.x linear depth, 18.zw 1/viewport
           (CONFIRMED by use). SuperWonders (MIT, docs/HDR.md) also puts the tone curve constants in this block, rows 4-6.
  model    vs rows 0-2 model matrix (3x4, also used for normals), 8.x depth push, 8.w layer index (CONFIRMED by use)
  layer    vs, dynamically indexed: vec4 0x48+layer = position scale, 0x68+layer = offset (the DV layer parallax) (CONFIRMED)
  material vs rows 0-3: UV0 / UV1 2x3 matrices (CONFIRMED); fs: see material_block()
  env      vs 11/12 fog along the view, 14/15/44 height fog, 46/48-50 fog volume transform; fs 1 / 2 hemisphere sky /
           ground, 5 main light colour, 10 fog colour + max alpha, 12.y fog exponent, 13 height-fog tint, 23 main light
           direction, 35 rim colour, 36 rim width / power, 38.w rim intensity, 45.x fog-behind mix, 47 volume fog (CONFIRMED
           by use; which palette set fills it: the material's light class, GUESS)
  const    fs c1: 0.x = -5.55473 (the exp2 Schlick fit next to the literal -6.98316: CONFIRMED by form), the rest GUESS
"""
from __future__ import annotations

import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SYSTEM_HANDLES = {0x14: "env_cube_array", 0x16: "env_cube", 0x18: "env_cube2", 0x20: "scene_colour", 0x1E: "sys_r8", 0x22: "sys_rgba16f"}
BNTX_FMT = {0x3006: "Astc6x5Srgb", 0x2d01: "Astc4x4Unorm", 0x1e02: "Bc5Snorm", 0x1e01: "Bc5Unorm", 0x1d01: "Bc4Unorm",
            0x1a06: "Bc1RgbaSrgb", 0x1a01: "Bc1RgbaUnorm", 0x2006: "Bc7Srgb", 0x2001: "Bc7Unorm", 0x0b01: "R8G8B8A8Unorm"}
# texture role by name suffix -> the handle the uber shader samples it at (from the programs whose textures match one material)
ROLE_HANDLE = {"_Alb": 0x24, "_Nrm": 0x26, "_Emi": 0x28, "__mix0": 0x36, "_02_Nrm": 0x2C, "_Ind": 0x08, "_OP": 0x32}


# ---- reading the player's dump --------------------------------------------------------------------------------------------
class Dump:
    def __init__(self, out: Path):
        self.out = Path(out)
        self.rows = {}
        with open(self.out / "manifest.tsv", encoding="utf-8") as f:
            head = f.readline().rstrip("\n").split("\t")
            for line in f:
                c = dict(zip(head, line.rstrip("\n").split("\t")))
                if c.get("status") != "ok":
                    continue
                self.rows.setdefault(int(c["program"]), {})[c["stage"]] = c
        self._src, self._kinds = {}, {}
        self.ana = {}
        with open(self.out / "analysis.tsv", encoding="utf-8") as f:
            head = f.readline().rstrip("\n").split("\t")
            for line in f:
                c = dict(zip(head, line.rstrip("\n").split("\t")))
                self.ana[int(c["program"])] = c

    def glsl(self, pid: int, stage: str) -> str:
        key = (pid, stage)
        if key not in self._src:
            self._src[key] = (self.out / "glsl" / f"p{pid:04d}_{stage}.glsl").read_text(encoding="utf-8")
        return self._src[key]

    def state(self, pid: int) -> dict:
        st = {}
        p = self.out / "state" / f"p{pid:04d}.txt"
        if p.exists():
            for line in p.read_text(encoding="utf-8").splitlines():
                if " = " in line:
                    k, v = line.split(" = ", 1)
                    st[k.strip()] = v.strip()
        return st

    def mat_textures(self, pid: int) -> dict[int, str]:
        """handle -> format of the program's material textures (system handles left out)."""
        out = {}
        for tok in self.ana.get(pid, {}).get("mat_tex(handle:format)", "").split():
            h, fmt = tok.split(":")
            h = int(h, 16)
            if h not in SYSTEM_HANDLES:
                out[h] = fmt
        return out


def cb_reads(src: str, prefix: str) -> tuple[dict[int, set], set[int]]:
    """{slot: {(row, comp)}} read with constant rows, and the slots read with a dynamic row."""
    fixed: dict[int, set] = {}
    for m in re.finditer(prefix + r"_c(\d+)\.data\[(\d+)\]\.([xyzw])", src):
        fixed.setdefault(int(m.group(1)), set()).add((int(m.group(2)), m.group(3)))
    dyn = {int(m.group(1)) for m in re.finditer(prefix + r"_c(\d+)\.data\[int\(", src)}
    return fixed, dyn


ENV_FS_ROWS = {1, 2, 5, 10, 12, 13, 23, 33, 35, 36, 37, 38, 39, 40, 43, 45, 47}   # rows only the env block shows in the fs
MAT_FS_ROWS = {11, 12, 13, 14, 15, 16, 20, 22, 24, 25, 26, 27, 30, 31, 32, 34}     # rows of the material block (FMAT data)


def slot_kinds(d: Dump, pid: int) -> dict[str, dict[int, str]]:
    """Per stage: slot -> scene / model / layer / material / env / const / unknown (by the rows each slot reads).
    "layer" is the system block: the DV layer scale / offset table (dynamic rows) and row 140.x (time, read by the wind
    and UV-scroll programs)."""
    if pid in d._kinds:
        return d._kinds[pid]
    res = {}
    for stage, prefix in (("vs", "vp"), ("fs", "fp")):
        if stage not in d.rows.get(pid, {}):
            continue
        fixed, dyn = cb_reads(d.glsl(pid, stage), prefix)
        kinds = {}
        for s in set(fixed) | dyn:
            rows = {r for r, _ in fixed.get(s, ())}
            if s == 1:
                kinds[s] = "const"
            elif (s in dyn or rows) and not rows - {140, 141, 142}:
                kinds[s] = "layer"
            elif stage == "vs" and {7, 8, 9, 10} <= rows:
                kinds[s] = "scene"
            elif stage == "fs" and rows and rows <= {0, 1, 2, 3, 4, 5, 6, 14, 15, 18, 19}:
                kinds[s] = "scene"
            elif rows & {44, 46, 48, 49, 50, 51}:
                kinds[s] = "env"
            elif stage == "fs" and len(rows & ENV_FS_ROWS) > len(rows & MAT_FS_ROWS):
                kinds[s] = "env"
            elif stage == "vs" and 8 in rows and rows <= {0, 1, 2, 3, 4, 5, 6, 8}:
                kinds[s] = "model"
            elif rows:
                kinds[s] = "material"
            else:
                kinds[s] = "unknown"
        res[stage] = kinds
    d._kinds[pid] = res
    return res


# ---- material features (from the bfres) and matching ------------------------------------------------------------------------
def material_features(model: str):
    """[(material, {"textures": [(name, fmt)], "opts": {...}, "attrs": [...]})] of one background model."""
    import bntx
    import material_params as MP
    import scene3d
    f = scene3d._index()[model]
    d = bntx.load(HERE / "cache" / "raw" / "Model" / f)
    fmts = {nm: fmt for nm, _, fmt in bntx.textures(d)}
    so = MP.shader_options(d)
    a = scene3d._file_actor(f)
    out = []
    for m in a.shapes:
        if m["model"] != model:
            continue
        mat = m["material"]
        refs = a.refs.get(mat, [])
        out.append((mat, dict(textures=[(r, BNTX_FMT.get(fmts.get(r, 0), hex(fmts.get(r, 0)))) for r in refs],
                              opts=so.get(mat, {}).get("options", {}), attrs=sorted(m["attrs"]))))
    return out


def role_of(name: str) -> str:
    for suf in ("_02_Nrm", "__mix0", "_Alb", "_Nrm", "_Emi", "_Ind", "_OP", "_Ocl"):
        if name.endswith(suf):
            return suf
    return "?"


def score(d: Dump, pid: int, feat: dict) -> tuple[float, list[str]]:
    """How well program pid fits a material; evidence lines. Hard rules return -1."""
    a = d.ana.get(pid)
    if not a:
        return -1, ["no analysis row"]
    ev = []
    if not a["rts"].startswith("R11G11B10Float"):
        return -1, [f"render target {a['rts']} (not the main forward pass)"]
    kinds = slot_kinds(d, pid)
    vk = set(kinds.get("vs", {}).values())
    if not {"scene", "material", "model"} <= vk:   # no model block = instanced transforms in a dynamic block (not drawn by us)
        return -1, [f"vs slots {kinds.get('vs')} do not fit the standard model layout"]
    src = d.glsl(pid, "fs") + d.glsl(pid, "vs")
    for bad in ("textureGather", "textureQueryLod", "imageLoad", "ballotARB", "beginInvocationInterlock"):
        if bad in src:
            return -1, [f"uses {bad} (no GL 3.3 / ES 3.0 equivalent)"]
    ptex = d.mat_textures(pid)
    s = 0.0
    want = {}
    for nm, fmt in feat["textures"]:
        want.setdefault(fmt, []).append(nm)
    have = {}
    for h, fmt in ptex.items():
        have.setdefault(fmt, []).append(h)
    for fmt, names in want.items():
        n_have = len(have.get(fmt, []))
        if n_have >= len(names):
            s += 2 * len(names)
            ev.append(f"{fmt} x{len(names)} ({', '.join(role_of(n) for n in names)}) -> handles "
                      f"{', '.join(hex(h) for h in have[fmt])}")
        else:
            s -= 3 * (len(names) - n_have)
            ev.append(f"MISSING {fmt} for {', '.join(names)}")
    extra = len(ptex) - sum(min(len(have.get(f, [])), len(n)) for f, n in want.items())
    if extra:
        s -= 1.0 * extra
        ev.append(f"{extra} program texture(s) with no material texture: "
                  + " ".join(f"{hex(h)}:{f}" for h, f in ptex.items() if f not in want or len(have[f]) > len(want[f])))
    o = feat["opts"]
    checks = [("indirect UV warp", bool(int(o.get("enable_indirect_target0", 0) or 0)), bool(a["indirect(src->dst)"])),
              ("scene-behind texture", bool(int(o.get("is_use_dst_tex", 0) or 0)), "20:R11G11B10Float" in a["dst_colour_tex"]),
              ("wind vertex animation", bool(int(o.get("is_vtx_anm_wind", 0) or 0)), int(a["vs_trig"] or 0) > 0),
              ("two normal maps", bool(int(o.get("is_nrmmap_blend", 0) or 0)), int(a["normal_maps"] or 0) >= 2),
              ("translucent (cloud class)", str(o.get("i_category")) == "7", a["blend_rt0"] != "off")]
    for name, m, p in checks:
        if m == p:
            s += 1.5
            ev.append(f"{name}: {'yes' if m else 'no'} both")
        else:
            s -= 2.0
            ev.append(f"{name}: material {'yes' if m else 'no'}, program {'yes' if p else 'no'}")
    return s, ev


# Tie-break between programs with the same score (identical texture sets / options): the pass-6 picks
# (b55_wonder3d_notes.md: cloud p110, far flowers p100, Karikomi p105, albedo-only far pieces p104, far ground p98). GUESS order.
PREFER = (110, 100, 104, 105, 98)


def match(d: Dump, feat: dict, top: int = 3):
    res = []
    for pid in d.ana:
        sc, ev = score(d, pid, feat)
        if sc >= 0:
            res.append((sc, pid, ev))
    res.sort(key=lambda r: (-r[0], r[1] not in PREFER, r[1]))
    return res[:top]


def texture_handles(d: Dump, pid: int, feat: dict) -> dict[int, str]:
    """Which material texture goes to which handle: by role first (ROLE_HANDLE), then by format in handle order."""
    ptex = d.mat_textures(pid)
    out, used = {}, set()
    for nm, fmt in feat["textures"]:
        h = ROLE_HANDLE.get(role_of(nm))
        if h in ptex and ptex[h] == fmt and h not in out:
            out[h] = nm
            used.add(nm)
    for nm, fmt in feat["textures"]:
        if nm in used:
            continue
        for h in sorted(ptex):
            if h not in out and ptex[h] == fmt:
                out[h] = nm
                used.add(nm)
                break
    return out


# ---- the material block (fs + vs "material" slot) ---------------------------------------------------------------------------
MAT_BASE_BYTES = 296   # the FMAT parameter data block sits at byte 296 of the runtime block: GUESS anchored by 8 reads of the
                       # cloud programs (material_fresnel_offset -> 30.w as Schlick F0, i_rim_add -> 32.y added to rim intensity,
                       # i_rim_spc_ratio -> 32.z rim split, material_emission_intensity -> 27.x, const_float1..7 -> 24.w..26.y)
MAT_ROWS = 64


def srt_rows(srt) -> list[list[float]]:
    """tex_srt (mode, sx, sy, rot, tx, ty) -> the shader's 2x3 UV matrix as 2 vec4 rows (u' = r0.x u + r0.z v + r1.x,
    v' = r0.y u + r0.w v + r1.y; CONFIRMED order from the vs). Maya-style mode 0 (GUESS for the other modes)."""
    import math
    _, sx, sy, rot, tx, ty = (list(srt) + [0, 1, 1, 0, 0, 0])[:6]
    c, s = math.cos(rot), math.sin(rot)
    return [[sx * c, -sy * s, sx * s, sy * c], [tx, ty, 0.0, 0.0]]


def material_block(data_block: bytes, params: dict) -> list[float]:
    """The runtime material block, MAT_ROWS vec4: FMAT data at MAT_BASE_BYTES, then the parts the shaders show elsewhere:
    rows 0-1 UV0 matrix (tex_srt0), 2-3 UV1 (tex_srt1), 4-5 tex_srt2, 6-7 tex_srt3 (CONFIRMED rows 0-3 by the vs);
    rows 10-20 the float4 list in FMAT order: bake_tex_st0, const_color0, 1, 2, 3, 5, 6, 7, xlu_zpp_rc_color,
    gsys_xlu_zprepass_alpha, const_color4 (GUESS anchored by row 11 = the cloud's / flowers' base colour and 11-13 = the
    flowers' 3-colour ramp); row 22.xy indirect_scale (CONFIRMED: scales the _Ind sample added to UV0)."""
    blk = [0.0] * (MAT_ROWS * 4)
    n = min(len(data_block) // 4, MAT_ROWS * 4 - MAT_BASE_BYTES // 4)
    vals = struct.unpack_from(f"<{n}f", data_block, 0)
    for i, v in enumerate(vals):
        blk[MAT_BASE_BYTES // 4 + i] = v if v == v and abs(v) < 1e30 else 0.0
    for k, name in enumerate(("tex_srt0", "tex_srt1", "tex_srt2", "tex_srt3")):
        rows = srt_rows(params[name]) if name in params else [[1, 0, 0, 1], [0, 0, 0, 0]]
        blk[(2 * k) * 4:(2 * k) * 4 + 4] = rows[0]
        blk[(2 * k + 1) * 4:(2 * k + 1) * 4 + 4] = rows[1]
    for k, name in enumerate(("bake_tex_st0", "const_color0", "const_color1", "const_color2", "const_color3", "const_color5",
                              "const_color6", "const_color7", "xlu_zpp_rc_color", "gsys_xlu_zprepass_alpha", "const_color4")):
        if name in params:
            v = list(params[name]) + [1.0] * 4
            blk[(10 + k) * 4:(10 + k) * 4 + 4] = v[:4]
    if "indirect_scale" in params:
        blk[22 * 4:22 * 4 + 2] = list(params["indirect_scale"])[:2]
    return blk


# ---- GLSL 450 (Ryujinx) -> GL 3.3 / GLES 3.0 ---------------------------------------------------------------------------------
# Wonder vertex attributes -> our VAO locations (Backdrop3DGL: 0 pos, 1 normal, 2 tangent, 3 uv0, 4 colour, 5 uv1, 6 uv2)
ATTR_LOC = {0: 0, 1: 1, 2: 2, 8: 3, 9: 5, 10: 6, 12: 4}
POLYFILL = {
    "bitfieldExtract": "int mvr_bfe(int v, int o, int b) { return b == 0 ? 0 : (v << (32 - o - b)) >> (32 - b); }\n"
                       "uint mvr_bfe(uint v, int o, int b) { return b == 0 ? 0u : (v << uint(32 - o - b)) >> uint(32 - b); }\n",
}


def _call_spans(src: str, name: str):
    """(start, open paren, end) of each call name(...) with balanced parentheses."""
    for m in re.finditer(r"\b" + name + r"\(", src):
        depth, i = 0, m.end() - 1
        while i < len(src):
            depth += {"(": 1, ")": -1}.get(src[i], 0)
            if depth == 0:
                yield m.start(), m.end() - 1, i
                break
            i += 1


def _split_args(s: str) -> list[str]:
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch in "([":
            depth += 1
        elif ch in ")]":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    out.append(cur.strip())
    return out


def _drop_layer(src: str, samplers: set[str], keep: int) -> str:
    """texture*(s, coord, ...) for array samplers made plain: the coordinate keeps its first `keep` components (layer 0)."""
    for fn in ("textureLod", "texture", "textureGrad", "textureOffset"):
        out, last = [], 0
        for st, op, en in list(_call_spans(src, fn)):
            args = _split_args(src[op + 1:en])
            if args and args[0] in samplers and len(args) > 1:
                args[1] = f"({args[1]}).{'xyz'[:keep]}"
                out.append(src[last:st] + f"{fn}({', '.join(args)})")
                last = en + 1
        out.append(src[last:])
        src = "".join(out)
    return src


def adapt(src: str, stage: str, es: bool = False) -> tuple[str, dict]:
    """Mechanical rewrite; returns (source, info) with info = {"blocks": {name: slot}, "samplers": [(name, type, handle)]}.
    Raises ValueError when the program needs something GL 3.3 / ES 3.0 cannot do."""
    info = {"blocks": {}, "samplers": []}
    for bad in ("textureGather", "textureQueryLod", "imageLoad", "imageStore", "ballotARB", "readInvocationARB",
                "beginInvocationInterlockARB", "uint64_t", "gl_ViewportMask", "gl_Layer", "gl_ViewportIndex"):
        if re.search(r"\b" + bad + r"\b", src):
            raise ValueError(f"{stage} uses {bad}")
    s = src
    s = re.sub(r"^#version.*$", "", s, flags=re.M)
    s = re.sub(r"^#extension.*$", "", s, flags=re.M)
    s = re.sub(r"^#pragma.*$", "", s, flags=re.M)
    s = re.sub(r"^//.*$", "", s, flags=re.M)
    s = re.sub(r"\bprecise\s+", "", s)
    # Ryujinx's support buffer: render scale 1, no alpha test emulation, RGBA (not BGRA) targets
    s = re.sub(r"layout \(binding = \d+, std140\) uniform _support_buffer\s*\{[^}]*\}\s*support_buffer;", "", s)
    s = re.sub(r"support_buffer\.render_scale\[\d+\]", "1.0", s)
    s = re.sub(r"support_buffer\.alpha_test", "0u", s)
    s = re.sub(r"support_buffer\.is_bgra\[\d+\]", "0u", s)
    s = s.replace("support_buffer.viewport_inverse", "mvr_viewport_inverse").replace("support_buffer.viewport_size", "mvr_viewport_size")
    if "support_buffer" in s:
        raise ValueError(f"{stage}: other support buffer use")
    uses_vp = "mvr_viewport_" in s

    def block(m):
        name, inst = m.group(1), m.group(2)
        info["blocks"][name] = int(re.search(r"_c(\d+)$", name).group(1))
        return f"layout(std140) uniform {name}\n{{\n    vec4 data[1024];\n}} {inst};"
    s = re.sub(r"layout \(binding = \d+, std140\) uniform (_[vf]p_c\d+)\s*\{\s*vec4 data\[\d+\];\s*\}\s*([vf]p_c\d+);", block, s)
    if re.search(r"layout \(binding = \d+, std140\) uniform", s):
        raise ValueError(f"{stage}: unknown uniform block")
    arrays, cubearr = set(), set()

    def sampler(m):
        typ, name = m.group(1), m.group(2)
        hm = re.search(r"_t_(?:tcb|cb(\d+))_([0-9a-fA-F]+)$", name)
        handle = int(hm.group(2), 16) if hm else -1
        if typ == "samplerCubeArray":
            cubearr.add(name)
            typ = "samplerCube"
        elif typ == "sampler2DArray":
            arrays.add(name)
            typ = "sampler2D"
        elif typ not in ("sampler2D", "samplerCube", "sampler3D", "sampler2DShadow"):
            raise ValueError(f"{stage}: sampler type {typ}")
        info["samplers"].append((name, typ, handle, "cb" + hm.group(1) if hm and hm.group(1) else "tcb"))
        return f"uniform {typ} {name};"
    s = re.sub(r"layout \(binding = \d+\) uniform (\w+) (\w+);", sampler, s)
    if arrays:
        s = _drop_layer(s, arrays, 2)
    if cubearr:
        s = _drop_layer(s, cubearr, 3)
    if stage == "vs":
        def attr(m):
            n = int(m.group(1))
            if n not in ATTR_LOC:
                raise ValueError(f"vs reads vertex attribute {n}")
            return f"layout(location = {ATTR_LOC[n]}) in vec4 in_attr{n};"
        s = re.sub(r"layout \(location = (\d+)\) in vec4 in_attr(\d+);", lambda m: attr(m), s)
        s = re.sub(r"layout \(location = \d+\) (flat |noperspective )?out vec4 out_attr(\d+);", r"\1out vec4 mvr_v\2;", s)
        s = re.sub(r"\bout_attr(\d+)\b", r"mvr_v\1", s)
    else:
        s = re.sub(r"layout \(location = \d+\) (flat |noperspective )?in vec4 in_attr(\d+);", r"\1in vec4 mvr_v\2;", s)
        s = re.sub(r"\bin_attr(\d+)\b", r"mvr_v\1", s)
        s = re.sub(r"layout \(location = (\d+)\) out vec4 out_attr(\d+);", r"layout(location = \1) out vec4 out_attr\2;", s)
    head = ["#version 300 es" if es else "#version 330 core"]
    if es:
        head += ["precision highp float;", "precision highp int;", "precision highp sampler2D;", "precision highp sampler3D;",
                 "precision highp samplerCube;"]
    elif re.search(r"\b(un)?packHalf2x16\b", s):
        head.append("#extension GL_ARB_shading_language_packing : require")
    head.append("#define fma(a, b, c) ((a) * (b) + (c))")
    if uses_vp:
        head.append("uniform vec4 mvr_viewport_inverse;\nuniform vec4 mvr_viewport_size;")
    if "bitfieldExtract" in s and (not es):
        head.append(POLYFILL["bitfieldExtract"])
        s = re.sub(r"\bbitfieldExtract\(", "mvr_bfe(", s)
    s = re.sub(r"\n{3,}", "\n\n", s)
    return "\n".join(head) + "\n" + s.strip() + "\n", info


# ---- the per-program constant block c1 (the shader binary's literal pool) ------------------------------------------------------
# NVN puts literals that do not fit an instruction's immediate into c1; Ryujinx's cache does not keep that data (cb1_size 0), so
# the values are recovered from the maths around each read. Every rule names the published formula it comes from:
#   Schlick-Gaussian Fresnel exp2((-5.55473 VoH - 6.98316) VoH) (Karis, "Real Shading in UE4", 2013): CONFIRMED by form
#   Knarkowicz "Analytical DFG term for IBL" (2014) polynomial: the literals -0.1688, 8.404, -3.603, 0.1939, -0.5228 sit next to
#     each read, so the c1 neighbours are that fit's other coefficients (b2 1.895, b3 0.9903, b4 -4.853, b6 -5.069, d0 0.6045,
#     d1 1.699, d4 1.404, d6 2.661): CONFIRMED by form
#   GGX denominator NoH^2 (a^2 - 1) + 1: the 1.0: CONFIRMED by form; 1/pi on the direct specular term: CONFIRMED by form
#   min roughness (max(r, c) and r*r + c): GUESS 0.02; the hemisphere ambient factor: GUESS 1/pi (the palette's Hemi.Intensity 4
#     against Main 3.5 x N.L / pi); anything else (wind amplitude, UV scroll speeds): GUESS 0 = that animation off
KNARKOWICZ = {"-6.98316002": ("Schlick exp2 fit", -5.55473), "-3.60299993": ("DFG d6", 2.661), "-0.168799996": ("DFG b2", 1.895),
              "8.40400028": ("DFG b6", -5.069)}
MIN_ROUGHNESS = 0.02
HEMI_FACTOR = 0.3183099


def const_block(src: str, prefix: str) -> tuple[list[float], dict]:
    """(64 vec4 rows of c1 for this stage, {"row.comp": rule}) from the adapted / raw GLSL of one stage."""
    defs = {m.group(1): m.group(2) for m in re.finditer(r"^\s*(temp_\d+) = (.*);$", src, re.M)}
    C = prefix + r"_c1\.data\[(\d+)\]\.([xyzw])"
    uses: dict = {}
    for v, e in defs.items():
        for m in re.finditer(C, e):
            uses.setdefault((int(m.group(1)), m.group(2)), []).append((v, e))
    blk, why = [0.0] * (64 * 4), {}
    for key, lst in uses.items():
        q = re.escape(f"{prefix}_c1.data[{key[0]}].{key[1]}")
        val = None
        for v, e in lst:
            m = re.fullmatch(r"fma\((\w+), " + q + r", (-?[\d.]+)\)", e)
            if m and m.group(2) in KNARKOWICZ:
                val = KNARKOWICZ[m.group(2)]
                break
            if re.fullmatch(r"max\([\w.\[\]]+, " + q + r"\)", e):
                val = ("min roughness (GUESS)", MIN_ROUGHNESS)
                break
            m = re.fullmatch(r"fma\((\w+), (\w+), " + q + r"\)", e)
            if m:
                d2 = defs.get(m.group(2), "")
                if d2.endswith(", -3.60299993)"):
                    val = ("DFG d1", 1.699)
                    break
                if d2.endswith(", 8.40400028)"):
                    val = ("DFG b4", -4.853)
                    break
                m3 = re.fullmatch(r"fma\((\w+), (\w+), " + C + r"\)", d2)
                if m3 and defs.get(m3.group(2), "").endswith(", 8.40400028)"):
                    val = ("DFG b3", 0.9903)
                    break
                m4 = re.fullmatch(r"fma\((\w+), (\w+), (\w+)\)", d2)
                if m4 and m4.group(1) == m.group(1) and defs.get(m4.group(3), "") == f"0.0 - {m.group(1)}":
                    val = ("GGX denominator 1", 1.0)
                    break
            m = re.fullmatch(r"fma\((\w+), " + q + r", (\w+)\)", e)
            if m:
                d3 = defs.get(m.group(2), "")
                if "0.193900004" in d3:
                    val = ("DFG d4", 1.404)
                    break
                if prefix == "fp" and re.search(r"fma\(\w+, \w+, [vf]p_c\d+\.data\[2\]\.[xyz]\)$", defs.get(m.group(1), "")):
                    val = ("hemisphere factor (GUESS)", HEMI_FACTOR)
                    break
                if prefix == "fp" and len(lst) == 3:
                    val = ("1/pi (direct specular)", 0.3183099)
                    break
            if re.fullmatch(r"temp_\d+ \+ " + q, e) or re.fullmatch(q + r" \+ temp_\d+", e):
                val = ("DFG d0", 0.6045)
                break
        name = f"{key[0]}.{key[1]}"
        if val:
            blk[key[0] * 4 + "xyzw".index(key[1])] = val[1]
            why[name] = val[0]
        else:
            why[name] = "unknown -> 0 (GUESS: off)"
    return blk, why


# ---- the environment block (per light class) from the course palette ---------------------------------------------------------
def _rgb(c, k=1.0):
    return [c["R"] * k, c["G"] * k, c["B"] * k]


def env_rows(pal: dict, light_class: str = "dv") -> list[float]:
    """64 vec4 rows of the env block. Row meanings are read off the shaders (CONFIRMED by use, notes pass 6); which palette value
    fills each row is ours (GUESS unless said): light_class "dv" = DvLight + Fog.Main + Rim.IntensityDV, "cloud" = CloudLight +
    Fog.Cloud + Rim.IntensityCloud."""
    import numpy as np
    e = [0.0] * (64 * 4)

    def row(r, v):
        e[r * 4:r * 4 + len(v)] = [float(x) for x in v]
    L = pal["CloudLight" if light_class == "cloud" else "DvLight"]
    fog = pal["Fog"]["Cloud" if light_class == "cloud" else "Main"]
    rim = pal["Rim"]
    hemi = L["Hemi"]
    row(1, _rgb(hemi["Sky"], hemi["Intensity"]))                    # x HEMI_FACTOR in the shader
    row(2, _rgb(hemi["Ground"], hemi["Intensity"]))
    row(5, _rgb(L["Main"]["Color"], L["Main"]["Intensity"]))
    la, lo = np.radians(L["Main"]["Latitude"]), np.radians(L["Main"]["Longitude"])
    row(23, [-np.cos(la) * np.cos(lo), -np.sin(la), -np.cos(la) * np.sin(lo)])   # the direction light travels (towards -dir_of)
    span = max(fog["End"] - fog["Start"], 1e-3)
    row(10, _rgb(fog["Color"]) + [fog["Color"]["A"]])                 # fog colour, .w max fog
    row(11, [0.0, 0.0, -1.0, -fog["Start"] / span])                  # fog along the view (view-space -z), offset
    row(12, [1.0 / span, fog.get("Damp", 1.0)])                       # .x scale, .y exponent
    row(13, [1.0, 1.0, 1.0, 0.0])                                     # height-fog tint, strength 0 (off: not in the palette sets read)
    row(14, [0.0, 1.0, 0.0, 0.0])
    row(15, [1.0])
    em = pal.get("Emission", {}).get("Color", {"R": 1, "G": 1, "B": 1})
    row(25, _rgb(em))
    row(26, _rgb(em))
    row(33, [1.0, 1.0])                                               # cube irradiance scale (GUESS 1)
    row(35, _rgb(rim["Color"]))
    row(36, [rim.get("Width", 1.0), rim.get("Power", 1.0)])
    ri = rim["IntensityCloud" if light_class == "cloud" else "IntensityDV"]
    row(38, [0.0, 0.0, ri, ri])
    row(39, _rgb(em))
    row(40, [1.0])                                                    # roughness scale (GUESS 1)
    row(45, [pal["Fog"]["Option"].get("SkyColorRatio", 0.0)])         # how much the scene behind tints the fog colour
    row(48, [1, 0, 0])
    row(49, [0, 1, 0])
    row(50, [0, 0, 1])                                                # volume fog transform identity; 47 = 0: volume fog off
    row(51, [1.0, 0.0, 0.0, 0.0])                                     # wind direction (GUESS; the wind amplitudes in c1 are 0)
    return e


def cube_faces(pal: dict, light_class: str = "dv", size: int = 16) -> tuple[list, list]:
    """Two small cube maps the game renders at run time (not in any file): (irradiance at N, reflection by R), 6 faces each
    (+X -X +Y -Y +Z -Z, GL order), size x size RGB float. GUESS: irradiance = the palette's SubDiff0-2 lights (N.L / pi);
    reflection = the palette's EnvMap (Sky0 at the top, Sky1, Horizon at the horizon, Ground0 / Ground1 below)."""
    import numpy as np
    L = pal["CloudLight" if light_class == "cloud" else "DvLight"]
    em = pal["EnvMap"]
    t = (np.arange(size) + 0.5) / size * 2 - 1
    u, v = np.meshgrid(t, t)
    one = np.ones_like(u)
    dirs = [(one, -v, -u), (-one, -v, u), (u, one, v), (u, -one, -v), (u, -v, one), (-u, -v, -one)]
    subs = []
    for k in ("SubDiff0", "SubDiff1", "SubDiff2"):
        if k in L:
            la, lo = np.radians(L[k]["Latitude"]), np.radians(L[k]["Longitude"])
            subs.append((np.array([np.cos(la) * np.cos(lo), np.sin(la), np.cos(la) * np.sin(lo)]),
                         np.array(_rgb(L[k]["Color"], L[k]["Intensity"]))))
    keys = [("Sky0", 1.0), ("Sky1", 0.5), ("Horizon", 0.0), ("Ground0", -0.5), ("Ground1", -1.0)]
    cols = [np.array(_rgb(em[k]["Color"], em[k]["Intensity"])) for k, _ in keys]
    ys = [y for _, y in keys]
    irr, refl = [], []
    for x, y, z in dirs:
        n = np.stack([x, y, z], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        a = np.zeros(n.shape)
        for d, c in subs:
            a += np.clip(n @ d, 0, None)[..., None] * c / np.pi
        irr.append(a)
        yy = n[..., 1]
        r = np.stack([np.interp(-yy, [-y for y in ys], [c[ch] for c in cols]) for ch in range(3)], -1)
        refl.append(r)
    return irr, refl


# ---- one program's files next to the .mvb3 -----------------------------------------------------------------------------------
RENDERSTATE = {"opaque": "0", "mask": "1", "translucent": "2"}   # gsys_render_state_mode -> gsys_renderstate (CONFIRMED by keys)


class Exact:
    """The exact program per material from the player's own shader archive (SecredUber...bfsha.zs, tools/wonder/bfsha.py):
    material options + render state -> key -> archive program (colour pass: gsys_assign_material, unskinned) -> the
    Ryujinx program whose guest code is that program's code, byte for byte. Also gives each stage's real c1 constant data.
    The archive -> Ryujinx table is cached in tools/wonder/cache (gitignored; dump-derived)."""

    def __init__(self, d: Dump, bfsha_path: str):
        import pickle
        import bfsha
        self.d, self.data = d, bfsha.load(str(bfsha_path))
        self.m = bfsha.models(self.data)["SecredUber"]
        cache = HERE / "cache" / "bfsha_ryujinx.pkl"
        stamp = (str(bfsha_path), str(d.out), len(d.rows))
        tab = None
        if cache.exists():
            st, tab = pickle.loads(cache.read_bytes())
            tab = tab if st == stamp else None
        if tab is None:
            tab = self._table()
            cache.parent.mkdir(parents=True, exist_ok=True)
            cache.write_bytes(pickle.dumps((stamp, tab)))
        self.ryu = tab                    # archive program -> Ryujinx pid

    def _table(self) -> dict[int, int]:
        m, data = self.m, self.data
        vs, fs = {}, {}
        for v in range(m.nvar):
            st = m.stages(v)
            if "vertex" in st and "pixel" in st:
                vs.setdefault(st["vertex"]["code"], set()).add(v)
                fs.setdefault(st["pixel"]["code"], set()).add(v)
        var2prog = {}
        for p in range(m.nprog):
            var2prog.setdefault(m.variation(p), []).append(p)
        out: dict[int, int] = {}
        for pid, r in sorted(self.d.rows.items()):
            if "vs" not in r or "fs" not in r:
                continue
            blk = []
            for s in ("vs", "fs"):
                g = (self.d.out / "guest_bin" / f"g{int(r[s]['guest_index'][1:]):04d}.bin").read_bytes()
                i = data.find(g)
                blk.append(i - 0x30 if i >= 0 else None)
            for v in vs.get(blk[0], set()) & fs.get(blk[1], set()):
                for p in var2prog.get(v, []):
                    out.setdefault(p, pid)
        return out

    def program(self, opts: dict, render: dict | None) -> tuple[int | None, int | None]:
        vals = {k: str(v) for k, v in opts.items()}
        if render:
            vals["gsys_renderstate"] = RENDERSTATE.get(render["mode"], vals.get("gsys_renderstate", "0"))
            vals["gsys_alpha_test_enable"] = "1" if render["alpha_test"] and render["mode"] == "mask" else "0"
        p = self.m.find(vals, {"gsys_weight": "0", "gsys_assign_type": "gsys_assign_material"})
        return p, (self.ryu.get(p) if p is not None else None)

    def const(self, p: int, stage: str) -> list[float]:
        """64 vec4 rows of the stage's c1 (the compiler's literal pool, read from the archive: exact)."""
        c = self.m.const_data(self.m.variation(p), "vertex" if stage == "vs" else "pixel")
        f = list(struct.unpack(f"<{len(c) // 4}f", c[:len(c) // 4 * 4]))
        return (f + [0.0] * 256)[:max(256, len(f))]


def write_program(d: Dump, pid: int, to: Path, exact: "Exact | None" = None, bprog: int | None = None) -> dict:
    """Writes pNNNN.{vert,frag} (GL 3.3) and pNNNN.es.{vert,frag} (ES 3.0) into `to`; returns {"blocks": {name: kind},
    "samplers": [(name, type, handle, bank)], "const": {"vs": rows, "fs": rows}, "notes": {...}, "state": {...}}."""
    kinds = slot_kinds(d, pid)
    res = {"blocks": {}, "samplers": [], "const": {}, "notes": {}}
    for stage, ext, pre in (("vs", "vert", "vp"), ("fs", "frag", "fp")):
        src = d.glsl(pid, stage)
        for es in (False, True):
            out, info = adapt(src, stage, es)
            (to / f"p{pid:04d}{'.es' if es else ''}.{ext}").write_text(out, encoding="utf-8", newline="\n")
        for name, slot in info["blocks"].items():
            res["blocks"][name] = kinds[stage].get(slot, "unknown") if slot != 1 else f"const_{stage}"
        res["samplers"] += [s for s in info["samplers"] if s not in res["samplers"]]
        res["const"][stage], res["notes"][stage] = const_block(src, pre)
        if exact is not None and bprog is not None:   # the real literal pool replaces the rule-based guesses
            res["const"][stage], res["notes"][stage] = exact.const(bprog, stage), {"all": f"archive program {bprog} (exact)"}
    a = d.ana.get(pid, {})
    res["state"] = {"blend": a.get("blend_rt0", "off"), "depth_write": a.get("depth_write", "True"), "cull": a.get("cull", "none"),
                    "a2c": a.get("a2c", "off"), "alpha_test": a.get("alpha_test", "off")}
    return res


# ---- CLI ---------------------------------------------------------------------------------------------------------------------
def main(argv: list[str]) -> int:
    if len(argv) < 2 or "--shaders" not in argv:
        print(__doc__)
        return 2
    d = Dump(Path(argv[argv.index("--shaders") + 1]))
    cmd = argv[0]
    if cmd == "slots":
        print(slot_kinds(d, int(argv[1])))
    elif cmd == "adapt":
        pid = int(argv[1])
        to = Path(argv[argv.index("--to") + 1])
        to.mkdir(parents=True, exist_ok=True)
        es = "--es" in argv
        for stage, ext in (("vs", "vert"), ("fs", "frag")):
            src, info = adapt(d.glsl(pid, stage), stage, es)
            (to / f"p{pid:04d}{'.es' if es else ''}.{ext}").write_text(src, encoding="utf-8", newline="\n")
            print(stage, info)
    elif cmd == "match":
        sys.path.insert(0, str(HERE))
        import actors
        import export_bg_mesh as X
        import make_wonder_backgrounds as MB
        import scene3d
        actors.RAW = X.RAW
        theme = argv[1]
        course = MB.course_path(MB.THEMES[theme][0])
        models = sorted({i[0] for i in scene3d.instances(course, zmax=X.NEAR_Z_MAX)
                         if not i[0].startswith("Sky") and "Effect" not in i[0]
                         and (i[1][2] <= -20 or i[0].startswith(("DV", "Cloud")))})
        seen = set()
        for model in models:
            for mat, feat in material_features(model):
                if mat in seen or any(k in mat for k in ("hadow", "AlphaBlend", "Suji")):
                    continue
                seen.add(mat)
                best = match(d, feat)
                print(f"## {mat}  textures: {', '.join(f'{role_of(n)}:{f}' for n, f in feat['textures'])}")
                for sc, pid, ev in best:
                    hand = texture_handles(d, pid, feat)
                    print(f"   p{pid}  score {sc:.1f}  handles {{{', '.join(f'{hex(h)}:{role_of(n)}' for h, n in sorted(hand.items()))}}}")
                    for e in ev:
                        print(f"      - {e}")
    return 0


if __name__ == "__main__":
    sys.path.insert(0, str(HERE))
    raise SystemExit(main(sys.argv[1:]))
