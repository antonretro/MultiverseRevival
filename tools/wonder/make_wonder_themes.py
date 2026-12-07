#!/usr/bin/env python3
"""Every Wonder theme beyond the W1 Grassland, from YOUR OWN Super Mario Bros. Wonder game card dump (Beta 5.5).

One entry per game theme in THEMES: the ground comes from that world's Unit model (the wall texture lit by its own normal
map, one tile per cell), the top edge in the world's own colours (ours, guessed from the game), the far layer from a
sky / cloud / hill recipe in the world's palette (ours), the music from the world's BGM_Course_<World>_Normal stream.
Blocks, pipes, liquids and the HUD are the Grassland's (Wonder uses the same ones everywhere).

Output goes to tools/wonder/cache/Wonder (git-ignored, Nintendo-derived): Tile<Theme>(.png|@2x.png),
FarBackground<Theme>(.png|@2x.png), BGM/<Theme>.ogg, themes.json (the ThemeDefinition rows build_wonder_style.py reads).

    python -I tools/wonder/make_wonder_themes.py            # extract (once) + render every theme
    python -I tools/wonder/make_wonder_themes.py Desert     # one theme
"""
from __future__ import annotations

import json
import subprocess
import sys
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_wonder_style as M  # noqa: E402
import bwav  # noqa: E402
import switch_romfs  # noqa: E402
import bntx  # noqa: E402

RAW, OUT = M.RAW, M.OUT


def S(name, unit, bgm, sky, low, top, hi, shade, hills, ground_band, env=0, clouds=True, tint=(1, 1, 1), cell=8, dark=False,
      flip=False):
    """unit: Unit model; bgm: stream suffix (BGM_Course_<bgm>); sky/low: far sky gradient; top/hi: top-edge colours;
    shade: dark edge; hills: (far, near) hill colours; ground_band: bottom strip colour of the far layer."""
    return dict(name=name, unit=unit, bgm=bgm, sky=sky, low=low, top=top, hi=hi, shade=shade, hills=hills,
                band=ground_band, env=env, clouds=clouds, tint=tint, cell=cell, dark=dark)


# Colours are ours (labelled "guess"): picked by eye to read like the Wonder world they come from.
THEMES = [
    S("Forest", "UnitHajimariMori", "Forest_Normal", (92, 160, 120), (190, 226, 170), (78, 156, 60), (150, 214, 90), (28, 70, 24),
      ((104, 164, 120), (60, 130, 70)), (54, 110, 50)),
    S("Beach", "UnitHajimariKaigan", "Beach_Normal", (84, 190, 248), (210, 240, 255), (244, 222, 150), (255, 244, 200), (150, 112, 60),
      ((150, 214, 220), (110, 190, 180)), (236, 214, 150)),
    S("Underground", "UnitHajimariChika", "Underground_Normal", (16, 24, 52), (40, 56, 96), (90, 140, 170), (140, 196, 214), (14, 24, 40),
      ((28, 40, 80), (22, 32, 64)), (20, 30, 56), clouds=False, dark=True),
    S("Desert", "UnitSabakuChijou", "Desert_Normal", (240, 170, 96), (255, 226, 160), (240, 200, 110), (255, 232, 160), (130, 80, 30),
      ((226, 160, 100), (206, 140, 80)), (214, 168, 90)),
    S("DesertCave", "UnitSabakuChika", "Desert_Rhythm", (70, 40, 30), (130, 80, 50), (210, 160, 90), (240, 200, 130), (70, 36, 16),
      ((96, 56, 40), (80, 44, 30)), (84, 48, 30), clouds=False, dark=True),
    S("Castle", "UnitCastleSiro", "Palace_Normal", (32, 20, 48), (82, 44, 70), (150, 110, 90), (200, 160, 130), (24, 12, 20),
      ((52, 30, 60), (40, 22, 48)), (36, 20, 36), env=3, clouds=False, dark=True),
    S("AirShip", "UnitCommonSenkan", "Airship_Normal", (66, 92, 150), (176, 196, 226), (150, 130, 96), (206, 186, 140), (60, 48, 30),
      ((120, 140, 190), (96, 116, 168)), (100, 90, 70), env=2),
    S("GhostHouse", "UnitCommonYashiki", "DarkForest_Normal", (30, 28, 60), (84, 70, 120), (96, 140, 190), (150, 196, 236), (20, 24, 50),
      ((46, 44, 90), (36, 34, 74)), (30, 30, 64), clouds=False, dark=True),
    S("Volcano", "UnitNettaiYogan", "Lava_Normal", (120, 32, 24), (252, 130, 50), (190, 70, 40), (250, 140, 70), (60, 16, 8),
      ((140, 44, 30), (100, 30, 24)), (80, 24, 18), env=3, clouds=False),
    S("Snow", "UnitYamaTijyo", "Snow_Normal", (150, 196, 240), (230, 244, 255), (244, 250, 255), (255, 255, 255), (130, 160, 200),
      ((196, 220, 244), (170, 200, 236)), (226, 238, 250)),
    S("Mountain", "UnitYamaJyoku", "Athletic_Rhythm", (110, 170, 236), (214, 234, 250), (130, 180, 90), (186, 226, 120), (50, 70, 40),
      ((150, 176, 210), (120, 150, 184)), (110, 136, 96)),
    S("IceCave", "UnitYamaDokutu", "Snow_Rhythm", (60, 90, 150), (150, 190, 236), (200, 230, 255), (240, 250, 255), (80, 110, 160),
      ((90, 120, 180), (70, 100, 160)), (66, 92, 150), clouds=False),
    S("Underwater", "UnitWaKaigan", "Sea_Normal", (24, 96, 190), (80, 180, 230), (96, 200, 210), (160, 236, 240), (20, 70, 110),
      ((40, 110, 190), (30, 90, 170)), (30, 80, 140), env=1, clouds=False),
    S("Sewer", "UnitKinSlime", "Dokan_Normal", (56, 70, 60), (110, 130, 96), (120, 170, 90), (180, 220, 120), (30, 50, 30),
      ((70, 90, 70), (56, 76, 58)), (44, 62, 46), clouds=False, dark=True),
    S("SkyLand", "UnitCommonSora", "Athletic_Normal", (96, 176, 250), (220, 240, 255), (200, 236, 244), (245, 255, 255), (110, 160, 190),
      ((180, 216, 244), (160, 204, 240)), (190, 226, 246)),
    S("Autumn", "UnitSavannaHeigen", "Savanna_Normal", (238, 180, 110), (255, 232, 170), (200, 150, 60), (240, 200, 100), (110, 70, 24),
      ((226, 170, 96), (200, 140, 70)), (190, 130, 56)),
    S("Mushroom", "UnitKinMori", "Forest_Rhythm", (140, 120, 200), (230, 200, 240), (220, 90, 120), (255, 160, 170), (110, 40, 70),
      ((170, 140, 210), (140, 110, 190)), (120, 90, 160)),
    S("Tower", "UnitCastleFactory", "Factory_Normal", (30, 44, 40), (76, 96, 80), (120, 150, 110), (176, 206, 150), (20, 32, 26),
      ((46, 62, 54), (36, 50, 44)), (30, 44, 38), env=0, clouds=False, dark=True),
]

# Worlds whose wall texture is graded to a colour (per-channel scale to this mean; texture detail kept). Ours, by eye.
MEAN = {"Volcano": (74, 44, 44), "Underwater": (40, 104, 156), "Snow": (176, 204, 232), "DesertCave": (124, 84, 56),
        "Mushroom": (148, 74, 112), "Sewer": (72, 96, 62), "Mountain": (92, 120, 84), "Autumn": (176, 120, 60),
        "IceCave": (120, 160, 210)}


# ------------------------------------------------------------------------------------------------ extraction


def extract_extra() -> None:
    M.extract()
    want = {f"Model/{t['unit']}.bfres.zs" for t in THEMES} | {f"Sound/Resource/Stream/BGM_Course_{t['bgm']}.bwav" for t in THEMES}
    if all((RAW / w).exists() for w in want):
        return
    rf = switch_romfs.open_romfs(M.XCI, switch_romfs.load_keys(M.KEYS))
    for path, off, size in rf.files():
        if path in want:
            dst = RAW / path
            dst.parent.mkdir(parents=True, exist_ok=True)
            if not dst.exists():
                dst.write_bytes(rf.read_file(off, size))


# ------------------------------------------------------------------------------------------------ ground
def _tex_opt(model, name):
    try:
        return M.tex(model, name)
    except KeyError:
        return None


def _wall_name(model):
    """The front wall albedo of a Unit model (UnitXxxAZenKabeMat_Alb, else the biggest *_Alb)."""
    png = M.TEX / model
    if png.exists():
        names = [p.stem for p in png.glob("*.png")]
    else:
        names = [n for n, _, _ in bntx.textures(bntx.load(RAW / "Model" / f"{model}.bfres.zs"))]
    for want in (f"{model}AZenKabeMat_Alb", f"{model}AHanKabeMat_Alb"):
        if want in names:
            return want
    alb = [n for n in names if n.endswith("_Alb")]
    return sorted(alb)[0]


class Theme:
    def __init__(self, t):
        self.t = t
        self.wall = _wall_name(t["unit"])
        self.nrm = self.wall.replace("_Alb", "_Nrm")

    @lru_cache(maxsize=None)
    def cell(self, k, vk):
        t = self.t
        T = 16 * k
        alb_im = M.tex(t["unit"], self.wall)
        cs = alb_im.width // t["cell"]
        ox, oy = [(0, 0), (3, 5), (5, 2), (2, 6)][vk]
        box = (ox * cs % alb_im.width, oy * cs % alb_im.height, ox * cs % alb_im.width + cs, oy * cs % alb_im.height + cs)
        alb = np.asarray(alb_im.crop(box)).astype(float)[..., :3]
        alb = alb * np.array(t["tint"])
        if t["name"] in MEAN:
            alb = alb * (np.array(MEAN[t["name"]], float) / np.maximum(1.0, alb.reshape(-1, 3).mean(0)))
        try:
            n = np.asarray(M.tex(t["unit"], self.nrm).crop(box)).astype(float)[..., :3] / 255 * 2 - 1
            n[..., 2] = np.sqrt(np.clip(1 - n[..., 0] ** 2 - n[..., 1] ** 2, 0, 1))
            import render3d
            light = 0.95 + 0.35 * (n @ render3d.KEY - render3d.KEY[2])
            alb = alb * light[..., None]
        except KeyError:
            pass
        if t["dark"]:
            alb = alb * 0.8
        im = Image.fromarray(np.dstack([alb.clip(0, 255), np.full(alb.shape[:2], 255)]).astype(np.uint8), "RGBA")
        return M.squeeze(im, T, T, k)

    def ground(self, k, role, vk=0):
        t = self.t
        T = 16 * k
        E = T - 1
        im = self.cell(k, vk).copy()
        a = np.asarray(im).astype(float)
        if "top" in role:
            y = np.arange(T)[:, None, None]
            a[..., :3] *= 1 - 0.4 * np.clip(1 - (y - 5 * k) / (6.0 * k), 0, 1)
            im = Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")
            d = ImageDraw.Draw(im)
            rng = np.random.default_rng(5)
            # scalloped lip: the top colour, drops of different length so it reads as a leafy / crusty edge
            for x in range(T):
                drop = 2 * k + int(abs(np.sin((x / T) * np.pi * 4 + 0.7)) * 2 * k)
                d.line([(x, 0), (x, drop)], fill=t["top"] + (255,))
                d.line([(x, drop + 1), (x, drop + 1)], fill=t["shade"] + (255,))
            d.rectangle([0, 0, E, k - 1], fill=t["hi"] + (255,))
            a = np.asarray(im).astype(float)
        if "left" in role:
            a[:, :2 * k, :3] *= 0.7
        if "right" in role:
            a[:, T - 2 * k:, :3] *= 0.7
        if "bottom" in role:
            a[T - 2 * k:, :, :3] *= 0.7
        return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")

    def platform_body(self, k):
        a = np.asarray(self.cell(k, 1)).astype(float)
        a[..., :3] *= 1.1
        return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")

    def platform_top(self, k):
        t = self.t
        T = 16 * k
        im = self.platform_body(k).copy()
        d = ImageDraw.Draw(im)
        d.rectangle([0, 0, T - 1, 2 * k - 1], fill=t["top"] + (255,))
        d.rectangle([0, 0, T - 1, k - 1], fill=t["hi"] + (255,))
        d.rectangle([0, 2 * k, T - 1, 2 * k], fill=t["shade"] + (255,))
        return im

    # ---------------------------------------------------------------------------------------- far layer
    def far(self, k):
        from wonder_art import _hills
        t = self.t
        W, H = 512 * k, 432 * k
        ty = np.linspace(0, 1, H)[:, None, None] ** 1.2
        sky = np.array(t["sky"], float) * (1 - ty) + np.array(t["low"], float) * ty
        im = Image.fromarray(np.dstack([np.repeat(sky, W, 1), np.full((H, W), 255.0)]).astype(np.uint8), "RGBA")
        if t["clouds"]:
            m = M.tex("CloudHajimariSougenA", "CloudHajimariSougenAMat_OP").getchannel("R")
            m = m.crop(m.getbbox())
            for cx, cy, s in ((-30, 140, 0.32), (300, 170, 0.24), (150, 40, 0.16), (420, 20, 0.2)):
                mm = m.resize((int(m.width * s * k), int(m.height * s * k)), Image.LANCZOS)
                g = np.linspace(1.0, 0.88, mm.height)[:, None]
                rgb = np.dstack([np.full(mm.size[::-1], 255.0) * g] * 3)
                im.alpha_composite(Image.fromarray(np.dstack([rgb, np.asarray(mm, float) * 0.9]).clip(0, 255).astype(np.uint8), "RGBA"),
                                   (cx * k, cy * k))
        gy = H - 34 * k
        far, near = t["hills"]
        lo = tuple(int(c * 0.85) for c in far)
        im.alpha_composite(_hills(W, H, k, gy - 6 * k, 50 * k, far, lo, 3, 90 * k))
        lo2 = tuple(int(c * 0.8) for c in near)
        im.alpha_composite(_hills(W, H, k, gy + 6 * k, 30 * k, near, lo2, 7, 70 * k))
        ImageDraw.Draw(im).rectangle([0, gy + 14 * k, W, H], fill=t["band"] + (255,))
        # the world's own wall pattern, faint, along the bottom band so the far layer carries the Unit's colours
        wall = self.cell(k, 2)
        band = Image.new("RGBA", (W, H - gy - 14 * k), (0, 0, 0, 0))
        for x in range(0, W, wall.width):
            for y in range(0, band.height, wall.height):
                band.paste(wall, (x, y))
        a = np.asarray(band).astype(float)
        a[..., 3] = 90
        im.alpha_composite(Image.fromarray(a.astype(np.uint8), "RGBA"), (0, gy + 14 * k))
        return im


# ------------------------------------------------------------------------------------------------ audio
def ffmpeg_ogg(wav: Path, ogg: Path) -> None:
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(wav), "-c:a", "libvorbis", "-q:a", "5", str(ogg)], check=True)


def audio(t) -> None:
    bgm = OUT / "BGM"
    bgm.mkdir(parents=True, exist_ok=True)
    src = RAW / "Sound" / "Resource" / "Stream" / f"BGM_Course_{t['bgm']}.bwav"
    pcm, rate, loop = bwav.decode_bwav(bwav.load(src))
    w = M.CACHE / "wav" / f"{t['name']}.wav"
    w.parent.mkdir(parents=True, exist_ok=True)
    bwav.write_wav(w, pcm, rate)
    ffmpeg_ogg(w, bgm / f"{t['name']}.ogg")
    if loop:
        (bgm / f"{t['name']}.bgm").write_text(
            '{\n\t"LoopBegin" : %d,\n\t"LoopEnd" : %d\n}\n' % (loop[0] * 1000 // rate, loop[1] * 1000 // rate))


def install(dst: Path) -> None:
    """Add the rendered themes to an installed Data/Wonder style (its Overworld, actors, HUD and sounds stay as they are):
    pictures (colour-graded like the rest of the style), music, and the theme rows + keyword map in ThemeSettings.json."""
    sys.path.insert(0, str(HERE.parent))
    import build_wonder_style as B
    import shutil
    style = dst / "Resources" / "GameThemes" / "Wonder"
    names = [t["name"] for t in THEMES]
    for n in names:
        for sfx in ("", "@2x"):
            for stem in ("Tile", "FarBackground"):
                f = OUT / "Sprite" / f"{stem}{n}{sfx}.png"
                d = style / "Sprite" / f.name
                shutil.copy2(f, d)
                B.grade(d)
        for ext in (".ogg", ".bgm"):
            f = OUT / "BGM" / f"{n}{ext}"
            if f.exists():
                shutil.copy2(f, style / "BGM" / f.name)
    tj = style / "ThemeSettings.json"
    j = json.loads(tj.read_text(encoding="utf-8"))
    defs = [d for d in j["GameThemeDefinitions"]["ThemeDefinition"] if d["Name"] not in names]
    defs += json.loads((OUT / "themes.json").read_text())
    j["GameThemeDefinitions"]["ThemeDefinition"] = defs
    j["MvrThemeMap"] = B.SETTINGS["MvrThemeMap"]
    tj.write_text(json.dumps(j, indent=2) + "\n", encoding="utf-8")
    # one short test level per theme (Classic 1-1 in that world), so each can be opened from the level list
    import msgpack
    src = dst.parent / "Demo 2.1" / "Resources" / "Map" / "Classic" / "1-1.sfmb_map"
    data = src.read_bytes()
    for n in names:
        level = msgpack.unpackb(data[data.index(b"|") + 1:], raw=False)
        level.update({"GameTheme": "Wonder", "Theme": n, "Title": f"Wonder Test - {n}", "UniqueId": f"wonder-test-{n.lower()}"})
        (dst / "Resources" / "Map" / f"Wonder Test - {n}.map").write_text(json.dumps(level, indent=1, ensure_ascii=False), encoding="utf-8")
    print(f"  installed {len(names)} themes into {style}")


def main() -> int:
    if "--install" in sys.argv:
        install(Path(sys.argv[sys.argv.index("--install") + 1]))
        return 0
    only = set(a for a in sys.argv[1:] if not a.startswith("-"))
    extract_extra()
    demo = Path(M.os.environ.get("MVR_DEMO", Path(M.os.environ["USERPROFILE"]) / "Downloads" / "Multiverse Revival" / "Data" / "Demo 2.1"))
    base_png = demo / "Resources" / "Sprite" / "TileOverworld.png"
    sprite = OUT / "Sprite"
    sprite.mkdir(parents=True, exist_ok=True)
    rows = []
    for t in THEMES:
        if only and t["name"] not in only:
            continue
        th = Theme(t)
        # the shared tile_sheet reads these module-level pieces: point them at this world's
        M.ground, M.platform_tex, M.platform_top = th.ground, th.platform_body, th.platform_top
        for k, sfx in ((1, ""), (2, "@2x")):
            M.tile_sheet(k, base_png).save(sprite / f"Tile{t['name']}{sfx}.png", optimize=True)
            th.far(k).save(sprite / f"FarBackground{t['name']}{sfx}.png", optimize=True)
        audio(t)
        print("  ", t["name"], "ok")
    rows = [{"Name": t["name"], "MvrLegacy": True, "Environment": t["env"], "BGM": t["name"]} for t in THEMES]
    (OUT / "themes.json").write_text(json.dumps(rows, indent=1))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
