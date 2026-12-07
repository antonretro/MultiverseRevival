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
        self.ana = {}
        with open(self.out / "analysis.tsv", encoding="utf-8") as f:
            head = f.readline().rstrip("\n").split("\t")
            for line in f:
                c = dict(zip(head, line.rstrip("\n").split("\t")))
                self.ana[int(c["program"])] = c

    def glsl(self, pid: int, stage: str) -> str:
        return (self.out / "glsl" / f"p{pid:04d}_{stage}.glsl").read_text(encoding="utf-8")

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


def slot_kinds(d: Dump, pid: int) -> dict[str, dict[int, str]]:
    """Per stage: slot -> scene / model / layer / material / env / const / unknown (by the rows each slot reads)."""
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
            elif s in dyn and not rows - {140, 141, 142}:
                kinds[s] = "layer"
            elif stage == "vs" and {7, 8, 9, 10} <= rows:
                kinds[s] = "scene"
            elif stage == "fs" and 18 in rows and rows <= {0, 1, 2, 3, 4, 5, 6, 14, 15, 18, 19}:
                kinds[s] = "scene"
            elif rows & {44, 46, 48, 49, 50} or (stage == "fs" and rows & {23, 35, 36, 45, 47}):
                kinds[s] = "env"
            elif stage == "vs" and 8 in rows and rows <= {0, 1, 2, 3, 4, 5, 6, 8}:
                kinds[s] = "model"
            elif rows:
                kinds[s] = "material"
            else:
                kinds[s] = "unknown"
        res[stage] = kinds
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
    if not {"scene", "material"} <= vk or not ({"model"} & vk or "layer" in vk):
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


def match(d: Dump, feat: dict, top: int = 3):
    res = []
    for pid in d.ana:
        sc, ev = score(d, pid, feat)
        if sc >= 0:
            res.append((sc, pid, ev))
    res.sort(key=lambda r: (-r[0], r[1]))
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
