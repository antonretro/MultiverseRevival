#!/usr/bin/env python3
"""Render the 'Wonder' test style's art (Grassland only) from YOUR OWN Super Mario Bros. Wonder game card dump.

Wonder is 3D, so nothing here is a sprite rip: the Grassland (W1 Pipe-Rock Plateau, "HajimariSougen") textures are
read from the dump and squeezed onto the game's 16 px tile grid (k=1) and the 32 px HD grid (k=2), the same route the
SM64 style takes (tools/sm64/make_sm64_style.py). Most Wonder albedos are grey masks coloured by the shader at run time
(material colours live in BFRES v10 shader-param blocks we do not decode yet), so a few colours below are picked to
match the game (labelled "guess"); every texture is the game's own.

    WONDER_XCI   the .xci (default: E:\\08 Archive\\Super Mario Bros. Wonder [010015100B514000][v0].xci)
    WONDER_KEYS  prod.keys (default: %APPDATA%\\Ryujinx\\system\\prod.keys) - read at run time, never copied
    WONDER_OUT   art cache (default: tools/wonder/cache/Wonder) - Nintendo-derived, git-ignored

    python -I tools/wonder/make_wonder_style.py            # extract (once) + render everything
    python -I tools/wonder/make_wonder_style.py --sample   # just the sample picture (cache/sample.png)
"""
from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bntx  # noqa: E402
import bwav  # noqa: E402
import switch_romfs  # noqa: E402

CACHE = HERE / "cache"
RAW, TEX = CACHE / "raw", CACHE / "tex"
OUT = Path(os.environ.get("WONDER_OUT", CACHE / "Wonder"))
XCI = Path(os.environ.get("WONDER_XCI", r"E:\08 Archive\Super Mario Bros. Wonder [010015100B514000][v0].xci"))
KEYS = Path(os.environ.get("WONDER_KEYS", Path(os.environ.get("APPDATA", "")) / "Ryujinx" / "system" / "prod.keys"))
KIT = HERE.parent / "animation"            # mvanim.world: the game's ground auto-tile rule tables

THEME = "Overworld"   # W1 Pipe-Rock Plateau grassland = the game's Ground theme (Anthony, 2026-12-01)
# RomFS files this style reads (Model/<name>.bfres.zs, Sound/...).
MODELS = ["UnitHajimariSougen", "MapObjHajimariSougen", "DVHajimariSougen", "CloudHajimariSougenA",
          "JimenDecoKusaHajimariSougen", "ObjectBlockHatena", "ObjectBlockRenga", "ObjectBlockHard", "ObjectDokan",
          "ObjectCoin",
          # the W1-1 background scene (scene3d.py): distant-view pieces the course map places
          "DVCommonEnkeiKinoko", "DVCommonEnkeiSavanna", "DVCommonEnkeiCastleFlower", "CloudCommonHosoNagaA",
          "DVHajimariSougenWonderDokan"]
COURSE = "BancMapUnit/Course001_Main.bcett.byml.zs"    # W1-1's map: where every background piece stands
STREAMS = {"Overworld": "BGM_Course_Sougen_Normal", "LevelComplete": "BGM_Jingle_CourseClear",
           "Die": "BGM_Jingle_PlayerDown", "GameOver": "BGM_Jingle_GameOver", "Starman": "BGM_Star",
           "PSwitch": "BGM_Switch", "Boss": "BGM_Boss_Palace_Normal", "FinalBoss": "BGM_Boss_Koopa_1",
           "CastleComplete": "BGM_Jingle_CourseClear"}
# Sound banks besides Course_Static (enemy / item / object / UI banks; clips found by name through cache/sound_index)
BANK_PATTERNS = ("Sound/Resource/Enemy*.bars.zs", "Sound/Resource/Item*.bars.zs", "Sound/Resource/Object*.bars.zs",
                 "Sound/Resource/UI*.bars.zs", "Sound/Resource/PlayerMario.bars.zs")
# Game sound name -> Wonder sound (Course_Static bank). Names read from the bank's AMTA records.
SOUNDS = {"JumpBig": "se_player_normalmario_jump_mid", "JumpSmall": "se_player_normalmario_jump_high",
          "Coin": "ObjectCoinYellow_Get_normal", "HitBlock": "se_player_BlockRenga_Hit_normal",
          "BreakBlock": "BlockRenga_Break_normal", "PowerUp": "se_player_powerup_normal",
          "PowerDown": "se_player_powerdown_normal", "ItemPop": "ItemKinoko_Appear_normal",
          "1UP": "se_player_1up_normal", "PipeEnter": "se_player_dokanfloorenter",
          "Kicked": "se_player_kick_normal", "ThrowFireball": "se_fireball_normal",
          "Pressed": "se_enemy_reaction_d_diestamp_normal",
          # 2026-12-01 (NSMBU-leftover pass): more of the game's sounds from the same bank
          "JumpSpin": "se_player_airspin_normal", "JumpSpinOnce": "se_player_airspin_normal",
          "SwimJump": "Player_Swim_normal", "Trampolin": "se_player_extspring", "HitGround": "se_player_drill_hipdrop",
          "Die": "Player_Death", "FlagDown": "se_goal_pole_down_normal", "HitGoalPost": "se_goal_pole_crown",
          # full-set pass (2026-12-01): clips from the enemy / item / object / UI banks
          "BigCoin": "ObjectMiniLuckyCoin_Get_normal", "BooLaugh": "EnemyTeresa_Laugh",
          "BowserFire": "Voice_Koopa_FiredUp_00", "Cannon": "ObjectKillerHodai_Shot_normal",
          "CannonBig": "ObjectKillerHodai_Shot_normal", "CannonFast": "ObjectKillerHodai_Shot_normal",
          "CannonHoming": "EnemyBalloonKiller_Shot", "DoorOpen": "ObjectDoorNormal_Open_normal",
          "DoorClose": "ObjectDoorNormal_Close_normal", "DoorKey": "ObjectDoorKey_Get",
          "DoorKeyAppear": "ObjectDoorKey_Spin", "DoorUnlock": "ObjectDoorKey_DisappearDoorKey",
          "MarioLetsGo": "Voice_Mario_CourseIn_00", "Pause": "UI_PauseMenu_Open", "MenuTak": "UI_Cursor",
          "MenuTok": "UI_Title_Decide", "MessageBlock": "UI_Message_Default", "Text": "UI_TalkWindow_Next",
          "OnOffSwitch": "ObjectBlockDirDispOnOff_On", "PropellerFly": "ObjectPropellerFlowerForCourse_Up_normal",
          "PropellerSpin": "ObjectPropellerFlowerForCourse_Up_normal", "Vine": "ObjectIvy_Appear_normal",
          "Clock": "UI_Telop_Timer", "Scores": "UI_CoursePoint_AppearAndEmphasize_Big_00",
          "Score": "UI_CoursePoint_AppearAndEmphasize_Big_00", "PowerUpSmoke": "se_player_change_form",
          "TailAttack": "se_player_airspin_normal", "Rain": "ObjectGoQKun_Rain",
          "Wind": "ObjectLiftWonderDragon_MoveWind", "BubblePop": "se_shabon_burst_normal",
          "RunBreak": "se_player_turn_slip_normal", "ItemStackStore": "UI_Cursor"}
# Marimba / note blocks: the keyboard block's xylophone notes (MIDI note numbers in the clip names)
MARIMBA = {"A": 57, "B": 59, "C": 60, "D": 62, "E": 64, "F": 65, "G": 67}
# Game sounds with no Wonder clip (left to the base style): CheckPoint, ChainChompBark, BowserFall, BreakBridge,
# BurnerFlame, ChargingChuck*, Crate*, Helmet*, Shoe*, Yoshi*, Thunder*, Freeze, IceBall*, JumpWeird*, Rocket.
# Stomp chain: Combo1..7 = Wonder's stomp, a whole tone higher each step (ours: Wonder raises its own combo by pitch too)
COMBOS = 7

# Colours the shader would give (guess: picked to match Wonder's Grassland).
YELLOW = (255, 196, 20)          # ? block body
YELLOW_DARK = (196, 110, 0)      # ? block rim / shade
USED = (176, 112, 64)            # spent block
PIPE_LIGHT, PIPE_DARK = (120, 220, 60), (10, 96, 24)
GRASS_TOP = (150, 214, 60)       # walking surface highlight
EDGE = (58, 30, 14)              # dark brown side line of the dirt
SKY_TOP, SKY_LOW = (64, 164, 248), (176, 232, 255)


# ------------------------------------------------------------------------------------------------ extraction
def extract() -> None:
    """Copy the files this style needs out of the dump into cache/raw (skipped when they are there)."""
    want = [f"Model/{m}.bfres.zs" for m in MODELS] + [f"Sound/Resource/Stream/{s}.bwav" for s in STREAMS.values()]
    want.append("Sound/Resource/Course_Static.Product.100.bars.zs")
    want.append(COURSE)
    banks_done = (RAW / "Sound" / "Resource" / "UI_Common.bars.zs").exists() or any((RAW / "Sound" / "Resource").glob("UI*.bars.zs"))
    if all((RAW / w).exists() for w in want) and banks_done:
        return
    if not XCI.exists():
        sys.exit(f"Wonder dump not found: {XCI} (set WONDER_XCI)")
    if not KEYS.exists():
        sys.exit(f"prod.keys not found: {KEYS} (set WONDER_KEYS)")
    rf = switch_romfs.open_romfs(XCI, switch_romfs.load_keys(KEYS))
    import fnmatch
    for path, off, size in rf.files():
        if path in want or any(fnmatch.fnmatch(path, b) for b in BANK_PATTERNS):
            dst = RAW / path
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(rf.read_file(off, size))
    print(f"  extracted {len(want)} files -> {RAW}")


_tex_cache: dict[str, dict[str, Image.Image]] = {}


def tex(model: str, name: str) -> Image.Image:
    """A texture of a model, decoded (and cached as PNG)."""
    png = TEX / model / f"{name}.png"
    if png.exists():
        return Image.open(png).convert("RGBA")
    if model not in _tex_cache:
        _tex_cache[model] = {n: im for n, im, _ in bntx.textures(bntx.load(RAW / "Model" / f"{model}.bfres.zs"))}
        (TEX / model).mkdir(parents=True, exist_ok=True)
        for n, im in _tex_cache[model].items():
            im.save(TEX / model / f"{n}.png")
    return _tex_cache[model][name].convert("RGBA")


# ------------------------------------------------------------------------------------------------ helpers
def squeeze(im: Image.Image, w: int, h: int, k: int) -> Image.Image:
    """Down to the tile grid: box filter at 1x (the pixel look), Lanczos for HD."""
    return im.resize((w, h), Image.BOX if k == 1 else Image.LANCZOS)


def pop(im: Image.Image, sat=1.15, con=1.08) -> Image.Image:
    return ImageEnhance.Contrast(ImageEnhance.Color(im).enhance(sat)).enhance(con)


def tint(mask: Image.Image, dark, light) -> Image.Image:
    """A grey mask coloured: black -> dark, white -> light (alpha kept)."""
    a = np.asarray(mask.convert("RGBA")).astype(float)
    lum = a[..., :3].mean(-1, keepdims=True) / 255.0
    rgb = np.array(dark, float) + (np.array(light, float) - np.array(dark, float)) * lum
    return Image.fromarray(np.dstack([rgb, a[..., 3:]]).clip(0, 255).astype(np.uint8), "RGBA")


def bevel(im: Image.Image, k: int, hi=90, lo=110) -> Image.Image:
    im = im.copy()
    d = ImageDraw.Draw(im)
    T = im.width
    E = T - 1
    d.rectangle([0, 0, E, k - 1], fill=(255, 255, 255, hi))
    d.rectangle([0, k, k - 1, E], fill=(255, 255, 255, hi // 2))
    d.rectangle([k, T - k, E, E], fill=(0, 0, 0, lo))
    d.rectangle([T - k, k, E, T - k - 1], fill=(0, 0, 0, lo))
    return im


def over(base: Image.Image, top: Image.Image, xy=(0, 0)) -> Image.Image:
    base = base.copy()
    base.alpha_composite(top, xy)
    return base


def roles() -> dict[int, set[str]]:
    """Which ground auto-tile ids (184-254) have open air above / left / right / below (the game's own rule tables)."""
    sys.path.insert(0, str(KIT))
    from mvanim import world as W
    out: dict[int, set[str]] = {}
    for pat, tid in W._P1:
        s = out.setdefault(tid, set())
        for i, r in ((1, "top"), (3, "left"), (5, "right"), (7, "bottom")):
            if pat[i] == 0:
                s.add(r)
    for pat, tid in W._P2:
        s = out.setdefault(tid, set())
        for i, r in ((1, "top"), (4, "left"), (6, "right"), (9, "bottom")):
            if pat[i] == 0:
                s.add(r)
    for base, vb in W._VBASE.items():
        for j in range(3):
            out.setdefault(vb + j, set()).update(out.get(base, set()))
    return out


# ------------------------------------------------------------------------------------------------ the pieces
def dirt(k: int, vk: int = 0) -> Image.Image:
    """Wonder's Grassland dirt (UnitHajimariSougenAHanKabeMat_Alb): one 256-texel tooth of the pattern per tile."""
    T = 16 * k
    src = tex("UnitHajimariSougen", "UnitHajimariSougenAHanKabeMat_Alb")
    # the pattern repeats every 256 texels across and 512 down (rows shifted half a tooth); variants take other cells
    cell = [(0, 0), (128, 256), (256, 0), (384, 256)][vk]
    im = pop(squeeze(src.crop((cell[0], cell[1], cell[0] + 256, cell[1] + 256)), T, T, k), 1.1, 1.05)
    return im


def fringe(k: int) -> Image.Image:
    """The leafy grass edge (MapObjHajimariSougenKazariObiAMat_Alb's top row of leaves), one tile wide."""
    T = 16 * k
    src = tex("MapObjHajimariSougen", "MapObjHajimariSougenKazariObiAMat_Alb")
    band = src.crop((0, 0, 256, 150))
    return pop(squeeze(band, T, max(1, round(T * 150 / 256)), k), 1.15, 1.05)


def ground(k: int, role: set[str], vk: int = 0) -> Image.Image:
    T = 16 * k
    E = T - 1
    im = dirt(k, vk)
    d = ImageDraw.Draw(im)
    if "left" in role:
        d.rectangle([0, 0, k - 1, E], fill=EDGE + (255,))
    if "right" in role:
        d.rectangle([T - k, 0, E, E], fill=EDGE + (255,))
    if "bottom" in role:
        d.rectangle([0, T - k, E, E], fill=EDGE + (255,))
    if "top" in role:
        f = fringe(k)
        im.alpha_composite(f, (0, k))
        d = ImageDraw.Draw(im)
        d.rectangle([0, 0, E, 2 * k - 1], fill=GRASS_TOP + (255,))
        d.rectangle([0, 0, E, k - 1], fill=(205, 245, 120, 255))
    return im


def q_block(k: int, shine: float = 1.0) -> Image.Image:
    """? block: the real rivet panel (BlockHatenaAMat_Alb) in yellow, the real "?" (BlockHatenaAMat_Alb.1) on it."""
    T = 16 * k
    panel = tint(tex("ObjectBlockHatena", "BlockHatenaAMat_Alb"), YELLOW_DARK, YELLOW)
    q = np.asarray(tex("ObjectBlockHatena", "BlockHatenaAMat_Alb.1").resize(panel.size, Image.LANCZOS)).astype(float)
    p = np.asarray(panel).astype(float)
    lum, qa = q[..., :3].mean(-1), q[..., 3] / 255.0           # the "?" layer has alpha: outside it is see-through
    white = (np.clip((lum - 150) / 80, 0, 1) * qa)[..., None]   # the "?"
    shadow = (np.clip((60 - lum) / 50, 0, 1) * qa)[..., None]   # its drop shadow
    p[..., :3] = p[..., :3] * (1 - white) + 255 * white
    p[..., :3] = p[..., :3] * (1 - 0.6 * shadow) + np.array((120, 50, 0)) * 0.6 * shadow
    im = Image.fromarray(p.clip(0, 255).astype(np.uint8), "RGBA")
    im = squeeze(im, T, T, k)
    im = ImageEnhance.Brightness(im).enhance(shine)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, T - 1, T - 1], outline=(120, 60, 0, 255), width=k)
    return im


def used_block(k: int) -> Image.Image:
    T = 16 * k
    im = squeeze(tint(tex("ObjectBlockHatena", "BlockHatenaAMat_Alb"), (90, 52, 24), USED), T, T, k)
    ImageDraw.Draw(im).rectangle([0, 0, T - 1, T - 1], outline=(70, 36, 14, 255), width=k)
    return im


def brick(k: int) -> Image.Image:
    T = 16 * k
    im = pop(squeeze(tex("ObjectBlockRenga", "BlockRengaBaseMat_Alb"), T, T, k), 1.2, 1.1)
    return bevel(im, k)


def hard_block(k: int) -> Image.Image:
    T = 16 * k
    im = pop(squeeze(tex("ObjectBlockHard", "ObjectBlockHardMat_Alb"), T, T, k), 1.1, 1.1)
    return bevel(im, k)


def pipe_profile(n: int) -> np.ndarray:
    """Brightness across the pipe (0..1, n samples) from the real pipe body texture's light bands."""
    src = np.asarray(tex("ObjectDokan", "DokanBodyMat_Alb").convert("L")).astype(float)
    row = src[src.shape[0] // 2, : src.shape[1] // 2]          # front half of the cylinder
    row = np.interp(np.linspace(0, len(row) - 1, n), np.arange(len(row)), row) / 255.0
    edge = np.sin(np.linspace(0, np.pi, n)) ** 0.5             # rounder toward the edges
    return np.clip(0.25 + 0.55 * edge + 0.45 * row, 0, 1.15)


def pipe_piece(kind: str, half: int, k: int) -> Image.Image:
    T = 16 * k
    prof = pipe_profile(2 * T)[half * T:(half + 1) * T]
    dark, light = np.array(PIPE_DARK, float), np.array(PIPE_LIGHT, float)
    rgb = dark + (light - dark) * np.clip(prof, 0, 1)[None, :, None]
    rgb = np.repeat(rgb, T, 0)
    alpha = np.full((T, T), 255, np.uint8)
    line = np.array((6, 50, 10), float)
    if kind == "head":
        rgb[: 2 * k] = rgb[: 2 * k] * 0.6 + 255 * 0.4 * np.clip(prof, 0, 1)[None, :, None]   # lit lip
        rgb[T - k:] = line
        rgb[:k] = line
        if half == 0:
            rgb[:, :k] = line
        else:
            rgb[:, T - k:] = line
    else:
        if half == 0:
            alpha[:, :k] = 0
            rgb[:, k:2 * k] = line
        else:
            alpha[:, T - k:] = 0
            rgb[:, T - 2 * k:T - k] = line
    return Image.fromarray(np.dstack([rgb.clip(0, 255), alpha]).astype(np.uint8), "RGBA")


def pipe_tile(tid: int, k: int):
    V = {14: ("head", 0), 15: ("head", 1), 30: ("body", 0), 31: ("body", 1), 46: ("head", 0), 47: ("head", 1)}
    H = {11: ("head", 0), 12: ("body", 0), 13: ("head", 0), 27: ("head", 1), 28: ("body", 1), 29: ("head", 1),
         143: ("body", 0), 159: ("body", 1)}
    if tid in V:
        im = pipe_piece(*V[tid], k)
        return im.transpose(Image.FLIP_TOP_BOTTOM) if tid in (46, 47) else im
    if tid in H:
        im = pipe_piece(*H[tid], k).transpose(Image.TRANSPOSE)
        return im.transpose(Image.FLIP_LEFT_RIGHT) if tid in (13, 29) else im
    return None


# Tile ids (docs/data/tile_names.txt), same groups as the SM64 style.
TOP_TILES = {35, 36, 37, 51, 52, 53, 55, 56, 57, 58, 59, 60, 61, 62, 63, 67, 68, 69}
BODY_TILES = {22, 23, 38, 39, 54, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 87, 88, 89, 90, 91, 92, 93, 94, 95,
              103, 104, 105, 106, 107, 108, 109, 110, 111}
BRIDGE_TILES = {32, 33, 34, 48, 49, 50}
LIQUID = {83: "lava", 99: "lava", 147: "lava", 148: "lava", 149: "lava", 150: "lava", 85: "water", 101: "water",
          115: "water", 116: "water", 117: "water", 118: "water", 82: "poison", 98: "poison", 131: "poison",
          132: "poison", 133: "poison", 134: "poison"}
BRICK_TILES = {112, 113, 114, 128, 129, 130, 144, 172, 173, 174, 175}
EMPTY_TILES = {0, 3, 145}


def _paint(texture: Image.Image, alpha: np.ndarray, outline=(40, 20, 8)) -> Image.Image:
    t = np.asarray(texture.convert("RGBA")).astype(float)[..., :3]
    a = alpha
    inner = np.minimum.reduce([np.roll(a, 1, 0), np.roll(a, -1, 0), np.roll(a, 1, 1), np.roll(a, -1, 1)])
    edge = (a > 0.5) & (inner < 0.5)
    t[edge] = t[edge] * 0.45 + np.array(outline, float) * 0.55
    return Image.fromarray(np.dstack([t.clip(0, 255), a * 255]).astype(np.uint8), "RGBA")


def platform_tex(k: int) -> Image.Image:
    """Semisolid / mushroom body: the Grassland platform's striped wood (MapObjHajimariSougenAshibaAMat_Alb)."""
    T = 16 * k
    return pop(squeeze(tex("MapObjHajimariSougen", "MapObjHajimariSougenAshibaAMat_Alb").crop((0, 0, 256, 256)),
                       T, T, k), 1.1, 1.05)


def platform_top(k: int) -> Image.Image:
    T = 16 * k
    im = Image.new("RGBA", (T, T), (0, 0, 0, 0))
    im.alpha_composite(platform_tex(k))
    f = fringe(k)
    im.alpha_composite(f, (0, k))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, T - 1, 2 * k - 1], fill=GRASS_TOP + (255,))
    d.rectangle([0, 0, T - 1, k - 1], fill=(205, 245, 120, 255))
    return im


def liquid(kind: str, T: int) -> Image.Image:
    col = {"lava": (250, 90, 20), "water": (40, 150, 250), "poison": (150, 60, 200)}[kind]
    a = np.zeros((T, T, 4), float)
    y = np.linspace(1.15, 0.8, T)[:, None]
    a[..., :3] = np.array(col, float) * y[..., None]
    a[..., 3] = 210 if kind == "water" else 255
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def tile_sheet(k: int, base_png: Path) -> Image.Image:
    """The whole Tile sheet: every tile of the base (Demo) sheet re-made in Wonder art (only the base's shapes are used),
    ground 184-255 from the game's auto-tile roles, the blocks and pipes on top."""
    T = 16 * k
    base = Image.open(base_png).convert("RGBA")
    if k != 1:
        base = base.resize((base.width * k, base.height * k), Image.NEAREST)
    out = Image.new("RGBA", base.size, (0, 0, 0, 0))
    cols = base.width // T
    full = np.ones((T, T))
    ptop, pbody, hard = platform_top(k), platform_tex(k), hard_block(k)
    for tid in range((base.height // T) * cols):
        x, y = (tid % cols) * T, (tid // cols) * T
        shape = base.crop((x, y, x + T, y + T))
        if not shape.getbbox() or tid in EMPTY_TILES or 184 <= tid <= 255:
            continue
        a = np.asarray(shape)[..., 3].astype(float) / 255.0
        pt = pipe_tile(tid, k)
        if pt is not None:
            im = pt
        elif tid in TOP_TILES:
            im = _paint(ptop, a)
        elif tid in BODY_TILES:
            im = _paint(pbody, a)
        elif tid in BRIDGE_TILES:
            im = _paint(pbody, a)
        elif tid in LIQUID:
            im = _paint(liquid(LIQUID[tid], T), a, (20, 20, 60))
        elif tid in BRICK_TILES:
            im = brick(k)
        else:
            im = _paint(hard, full if tid in (4, 64, 65, 80, 81, 136, 138, 152, 168, 176) else a)
        out.alpha_composite(im, (x, y))
    rl = roles()
    vkind = {}
    for vb in (190, 193, 202, 196, 205, 199):
        for j in range(3):
            vkind[vb + j] = j + 1
    for tid in range(184, 256):
        out.alpha_composite(ground(k, rl.get(tid, set()), vkind.get(tid, 0)), ((tid % cols) * T, (tid // cols) * T))
    ground_full = ground(k, {"top"})
    out.alpha_composite(ground_full, ((121 % cols) * T, (121 // cols) * T))   # 121 "Ground" (palette icon)
    for tid, im in ((1, brick(k)), (2, q_block(k)), (5, used_block(k)), (6, hard)):
        out.paste(im, ((tid % cols) * T, (tid // cols) * T))
    for tid, s in zip((160, 161, 162, 163), (1.0, 1.1, 1.2, 1.1)):
        out.paste(q_block(k, s), ((tid % cols) * T, (tid // cols) * T))
    return out


# ------------------------------------------------------------------------------------------------ background
def _cut(model: str, name: str, box) -> Image.Image:
    return tex(model, name).crop(box)


def _piece(name: str, box, h: int, k: int, tinted=None, erase=()) -> Image.Image:
    """One cut-out of a distant-view atlas (box in texels, minus `erase` boxes), scaled to h px tall at 1x."""
    im = tex("DVHajimariSougen", name)
    for e in erase:
        im.paste((0, 0, 0, 0), e)
    im = im.crop(box)
    im = im.crop(im.getbbox())
    if tinted:
        im = tint(im, *tinted)
    return im.resize((max(1, round(im.width * h * k / im.height)), h * k), Image.LANCZOS)


def _haze(im: Image.Image, amount: float, col=(190, 225, 255)) -> Image.Image:
    a = np.asarray(im).astype(float)
    a[..., :3] = a[..., :3] * (1 - amount) + np.array(col, float) * amount
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def far_background(k: int) -> Image.Image:
    """The Grassland far layer (512 x 432 at 1x): Wonder's sky and clouds, the distant pipe-rock pillars, the tree hills,
    the hedges and the flowers, every piece cut from the Grassland distant-view model's own texture atlases
    (DVHajimariSougen*, CloudHajimariSougenA). Layout and haze are ours."""
    W, H = 512 * k, 432 * k
    sky = np.zeros((H, W, 4), float)
    t = np.linspace(0, 1, H)[:, None, None] ** 1.3
    sky[..., :3] = np.array(SKY_TOP, float) * (1 - t) + np.array(SKY_LOW, float) * t
    sky[..., 3] = 255
    im = Image.fromarray(sky.astype(np.uint8), "RGBA")

    cloud = tex("CloudHajimariSougenA", "CloudHajimariSougenAMat_OP").getchannel("R")   # BC4 mask: red
    cl = Image.new("RGBA", cloud.size, (255, 255, 255, 0))
    cl.putalpha(cloud)
    cl = cl.crop(cl.getbbox())
    for cx, cy, s in ((20, 60, 0.12), (230, 110, 0.08), (370, 40, 0.11)):
        im.alpha_composite(cl.resize((int(cl.width * s * k), int(cl.height * s * k)), Image.LANCZOS), (cx * k, cy * k))

    ground_y = H - 34 * k                                   # the bottom band (mostly behind the level's ground)
    # pipe-rock pillars (MiddleIwaB: grey in the file, tinted to a distant lilac - guess)
    pillar = _haze(_piece("DVHajimariSougenMiddleIwaBMat_Alb", (16, 76, 556, 1024), 170, k,
                          ((150, 135, 190), (215, 205, 240))), 0.15)
    for x in (10, 190, 380):
        im.alpha_composite(pillar, (x * k, ground_y - pillar.height + 40 * k))
    # tree hill (MiddleKiA)
    hill = _haze(_piece("DVHajimariSougenMiddleKiAMat_Alb", (0, 600, 1024, 1024), 95, k, erase=((30, 620, 370, 820),)), 0.12)
    for x in (-30, 260):
        im.alpha_composite(hill, (x * k, ground_y - hill.height + 8 * k))
    # hedges (MiddleKarikomiA, the pair of bushes)
    hedge = _piece("DVHajimariSougenMiddleKarikomiAMat_Alb", (446, 520, 1010, 770), 42, k)
    for x in (150, 420):
        im.alpha_composite(hedge, (x * k, ground_y - hedge.height + 6 * k))
    d = ImageDraw.Draw(im)
    d.rectangle([0, ground_y, W, H], fill=(86, 170, 64, 255))
    flowers = _piece("DVHajimariSougenMiddleKiAMat_Alb", (40, 630, 350, 810), 14, k)
    for x in range(8, 512, 70):
        im.alpha_composite(flowers, (x * k, ground_y - 6 * k))
    return im


# Pass 2 (lit art, wonder_art.py) replaces the flat pass-1 pieces above: same names, same tile layout.
import wonder_art  # noqa: E402
wonder_art.TEX, wonder_art.RAW = tex, RAW
q_block, used_block, brick, hard_block = wonder_art.q_block, wonder_art.used_block, wonder_art.brick, wonder_art.hard_block
pipe_tile, ground, far_background = wonder_art.pipe_tile, wonder_art.ground, wonder_art.far_background
platform_tex = wonder_art.platform_body


# ------------------------------------------------------------------------------------------------ audio
def ffmpeg_ogg(wav: Path, ogg: Path) -> None:
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(wav), "-c:a", "libvorbis", "-q:a", "5", str(ogg)],
                   check=True)


def audio(out: Path) -> None:
    bgm, snd = out / "BGM", out / "Sound"
    bgm.mkdir(parents=True, exist_ok=True)
    snd.mkdir(parents=True, exist_ok=True)
    tmp = CACHE / "wav"
    for game, stream in STREAMS.items():
        src = RAW / "Sound" / "Resource" / "Stream" / f"{stream}.bwav"
        if not src.exists():
            continue
        pcm, rate, loop = bwav.decode_bwav(bwav.load(src))
        w = tmp / f"{game}.wav"
        bwav.write_wav(w, pcm, rate)
        ffmpeg_ogg(w, bgm / f"{game}.ogg")
        if loop and game == "Overworld":
            (bgm / f"{game}.bgm").write_text(
                '{\n\t"LoopBegin" : %d,\n\t"LoopEnd" : %d\n}\n' % (loop[0] * 1000 // rate, loop[1] * 1000 // rate))
    # every clip name -> (bank, offset), over the course bank and the enemy / item / object / UI banks
    banks = {}
    found = {}
    for f in [RAW / "Sound" / "Resource" / "Course_Static.Product.100.bars.zs"] + sorted((RAW / "Sound" / "Resource").glob("*.bars.zs")):
        if f.name in banks:
            continue
        try:
            banks[f.name] = bwav.load(f)
        except Exception:  # noqa: BLE001
            continue
        for name, off in bwav.bars_entries(banks[f.name]):
            if name not in found and banks[f.name][off:off + 4] == b"BWAV":
                found[name] = (f.name, off)
    for letter, note in MARIMBA.items():
        cands = sorted((abs(int(n[-3:]) - note), n) for n in found if n.startswith("ObjectKeyboardBlock_Xylophone_") and n[-3:].isdigit())
        if cands:
            SOUNDS[f"Marimba{letter}"] = cands[0][1]
    bank = banks.get("Course_Static.Product.100.bars.zs")
    missing = []
    for game, name in SOUNDS.items():
        if name not in found:
            missing.append(game)
            continue
        if True:
            bname, off = found[name]
            pcm, rate, _ = bwav.decode_bwav(banks[bname], off)
            if pcm.size == 0 or int(np.abs(pcm).max()) < 64:   # empty / silent placeholder clip: keep the fallback
                continue
            if pcm.shape[1] > 2:
                pcm = pcm[:, :2]
            bwav.write_wav(snd / f"{game}.wav", pcm, rate)
    stamp = found.get(SOUNDS["Pressed"])
    if stamp is not None:
        pcm, rate, _ = bwav.decode_bwav(banks[stamp[0]], stamp[1])
        pcm = pcm[:, :2]
        for i in range(1, COMBOS + 1):
            f = 2 ** ((i - 1) * 2 / 12)                       # resample: shorter = higher
            n = max(1, int(len(pcm) / f))
            idx = np.minimum((np.arange(n) * f).astype(int), len(pcm) - 1)
            bwav.write_wav(snd / f"Combo{i}.wav", pcm[idx], rate)
    if missing:
        print(f"  ! no Wonder clip found for: {', '.join(missing)}")
    print(f"  audio: {len(list(bgm.glob('*.ogg')))} songs, {len(list(snd.glob('*.wav')))} sounds")


# ------------------------------------------------------------------------------------------------ sample + main
def sample(base_png: Path, path: Path) -> None:
    """A mock 1-1 opening at 2x (HD art) on the far layer, for a first look before it goes in the game."""
    k = 2
    T = 32
    sheet = tile_sheet(k, base_png)
    cols = sheet.width // T
    bg = far_background(k).crop((0, 432 * k - 240 * k, 416 * k, 432 * k))
    im = bg.copy()

    def put(tid, cx, cy):
        im.alpha_composite(sheet.crop(((tid % cols) * T, (tid // cols) * T, (tid % cols + 1) * T, (tid // cols + 1) * T)),
                           (cx * T, cy * T))
    for x in range(26):
        put(211 if x == 0 else (210 if x < 25 else 209), x, 13)   # top edge row (roles guessed by name)
        put(246, x, 14)
    for x, tid in ((5, 2), (8, 1), (9, 2), (10, 1), (11, 2), (12, 1), (9, 5)):
        put(tid, x, 9 if tid != 5 else 5)
    put(14, 17, 11); put(15, 18, 11); put(30, 17, 12); put(31, 18, 12)
    for x in range(21, 25):
        put(59 if 21 < x < 24 else (58 if x == 21 else 60), x, 10)
        put(75 if 21 < x < 24 else (74 if x == 21 else 76), x, 11)
        put(91 if 21 < x < 24 else (90 if x == 21 else 92), x, 12)
    im.save(path)


def main() -> int:
    extract()
    demo = Path(os.environ.get("MVR_DEMO", Path(os.environ["USERPROFILE"]) / "Downloads" / "Multiverse Revival" / "Data" / "Demo 2.1"))
    base_png = demo / "Resources" / "Sprite" / "TileOverworld.png"
    if "--sample" in sys.argv:
        sample(base_png, CACHE / "sample.png")
        print(f"  sample: {CACHE / 'sample.png'}")
        return 0
    sprite = OUT / "Sprite"
    sprite.mkdir(parents=True, exist_ok=True)
    for old in list(sprite.glob("Tile*.png")) + list(sprite.glob("FarBackground*.png")):
        old.unlink()          # an earlier render's theme name (e.g. "Grassland") would show up as a second theme
    tile_sheet(1, base_png).save(sprite / f"Tile{THEME}.png", optimize=True)
    tile_sheet(2, base_png).save(sprite / f"Tile{THEME}@2x.png", optimize=True)
    import make_wonder_hud                                # HUD: Wonder digits / icons / banners / face
    make_wonder_hud.build()
    # Depth layers (scene3d: W1-1's 3D room cut into bands, one parallax layer each; Anthony 2026-12-01). The scroll
    # ratios go to cache/Wonder/layers.json for build_wonder_style.py's BgLayerDefinitions.
    course = RAW / COURSE
    if course.exists():
        import json
        import actors
        import scene3d
        actors.RAW = RAW
        ratios = {"WonderSky": 0.02}
        for k, sfx in ((1, ""), (2, "@2x")):
            scene3d.sky(k).save(sprite / f"FarBackgroundWonderSky{sfx}.png", optimize=True)
            for name, _, _ in scene3d.BANDS:
                im, r = scene3d.layer(course, name, k)
                im.save(sprite / f"FarBackground{name}{sfx}.png", optimize=True)
                ratios[name] = round(r, 4)
        (OUT / "layers.json").write_text(json.dumps(ratios, indent=1))
    else:
        far_background(1).save(sprite / f"FarBackground{THEME}.png", optimize=True)
        far_background(2).save(sprite / f"FarBackground{THEME}@2x.png", optimize=True)
    nsmbu = Path(os.environ.get("WONDER_NSMBU", demo.parent / "v7.8" / "Resources" / "GameThemes" / "NSMBU" / "Sprite"))
    if (nsmbu / "Background.sprite").exists():
        wonder_art.decorations(nsmbu, sprite)       # ground bushes / flowers in Wonder art
    audio(OUT)
    print(f"  art -> {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
