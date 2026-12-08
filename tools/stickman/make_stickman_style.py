#!/usr/bin/env python3
"""Builds the original "Stickman" game style (ORIGINAL art, no Nintendo pixels) into
data/ours/Resources/GameThemes/Stickman/. Run from the repo root:
    python -I tools/stickman/make_stickman_style.py
Only the original game's file names and sprite layout are followed (Tile<Theme>.png 16x16 grid, Enemy.sprite /
Item.sprite frame numbers, Mario<Form>.sprite named animations), so the style loads in the original's format too."""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import make_stickman_player as pl            # noqa: E402
from stick_draw import *                      # noqa: E402,F401,F403
import stick_art as art                       # noqa: E402
import stick_font as sf                       # noqa: E402
import stick_ui as su                         # noqa: E402

ROOT = HERE.parent.parent
OUT = ROOT / "data" / "ours" / "Resources" / "GameThemes" / "Stickman" / "Sprite"
SHARED = ROOT / "data" / "ours" / "Resources" / "Sprite"   # fallback sheets when no other data folder has them


def save(im, name):
    OUT.mkdir(parents=True, exist_ok=True)
    im.save(OUT / name, optimize=True)


def sprite_json(name, rects, offsets, anims=None):
    frames = []
    for r, o in zip(rects, offsets):
        frames.append({"Offset": f"{o[0]} {o[1]}", "Rect": f"{r[0]} {r[1]} {r[2]} {r[3]}"})
    j = {"Frames": frames}
    if anims:
        j["NamedAnimations"] = [{"Frames": ",".join(str(i) for i in v), "Name": k} for k, v in anims.items()]
    (OUT / name).write_text(json.dumps(j, indent="\t"), encoding="utf-8", newline="\n")


# ---- player ----------------------------------------------------------------------------------------------------------
ANIMS = {
    "Idle": [0], "Walk": [1, 2, 3, 2], "Run": [1, 2, 3, 2], "RunMax": [1, 2, 3, 2], "Jump": [4], "JumpDown": [4],
    "Crouch": [5], "Die": [6], "DieFreeze": [6], "Skid": [7], "Climb": [8, 9], "ClimbIdle": [8], "ClimbBack": [8, 9],
    "ClimbBackIdle": [8], "Swim": [4, 1], "SwimIdle": [4], "Head": [0], "WallSlide": [4], "Kick": [0], "LookUp": [0],
    "SpinJump": [4], "AirSpin": [4], "GroundPound": [5], "Ride": [0], "RideCommand": [0], "CarryIdle": [0],
    "CarryRun": [1, 2, 3, 2], "CarryJump": [4], "CarryCrouch": [5], "CarrySwim": [4], "CarryLookUp": [0],
}
BANDS = {"Mario": (230, 50, 50, 255), "Luigi": (50, 170, 70, 255), "Toad": (60, 110, 220, 255)}


def players():
    for who, band in BANDS.items():
        for big, form in ((False, "Small"), (True, "Big")):
            cells = [pl.draw(big, n, band) for n in pl.NAMES]
            h = 32 if big else 16
            sh, rects = sheet_from_cells(cells, 10, 16, h)
            save(sh, f"{who}{form}.png")
            sprite_json(f"{who}{form}.sprite", rects, [(8, h)] * len(cells), ANIMS)


def shared():
    """Font + HUD in data/ours/Resources/Sprite: the game's shared sheets, used when Ours is the only data folder."""
    global OUT
    keep, OUT = OUT, SHARED
    im, frames = sf.font()
    save(im, "Font.png")
    sprite_json("FontPP.sprite", frames, [(0, 0)] * len(frames))
    cells, anchors = sf.hud()
    for i, im in hud_heads().items():
        cells[i] = im; anchors[i] = (im.width // 2, im.height)       # heads anchor bottom-centre, like the shared sheet's
    n = max(cells) + 1
    ordered = [cells[i] for i in range(n)]
    sh, rects = sheet_from_cells(ordered, 8, 96, 32)
    offs = [anchors[i] for i in range(n)]
    save(sh, "Hud.png")
    sprite_json("Hud.sprite", rects, offs)
    sh2, rects2, offs2 = su.ui_element()
    save(sh2, "UIElement.png"); sprite_json("UIElement.sprite", rects2, offs2)
    OUT = keep
    # The style's own HUD sheet (Stickman/Sprite/Hud.png): StyleHud uses a style's own Hud.sprite before the shared one, so
    # the lives icon is the stick figure's head, never the first data folder's Mario / Toad head (Beta 6 #26).
    save(sh, "Hud.png")
    sprite_json("Hud.sprite", rects, offs)


def hud_heads():
    """HUD lives heads (Hud.sprite 25 Mario, 40 Luigi, 41 Toad, 42 unknown, 43 Peach): the head of the big player sheet's
    stand frame in that character's headband colour, cut out of the same drawing the player uses."""
    out = {}
    for frame, band in ((25, BANDS["Mario"]), (40, BANDS["Luigi"]), (41, BANDS["Toad"]), (42, (150, 150, 160, 255)),
                        (43, (240, 150, 190, 255))):
        im = pl.draw(True, "stand", band)
        top = im.getbbox()[1]
        head = im.crop((0, top, 16, top + 11))                         # the head and a neck stub
        out[frame] = head.crop(head.getbbox())
    return out


def theme_settings():
    def theme(name, bg, env=0, layers="", bgm=""):
        return {"BGM": bgm, "Background": "", "BgColor": bg, "DisplayName": "", "EffectSprite": "", "EnemySprite": "",
                "Environment": env, "HelmetSprite": "", "HudSprite": "", "ItemSprite": "", "Layers": layers,
                "MapObjectSprite": "", "NPCSprite": "", "Name": name, "TileSprite": "", "VehicleSprite": ""}
    argb = lambda rgb: rgb - 0x1000000          # ColorSky etc. are signed 0xFFRRGGBB ints, like the original's
    ts = {
        "BaseTheme": "", "BoomBoomSpriteShouldFlip": False, "ClassicWaterAnimationStyle": True, "ColorPoisonDust": -2008835,
        "ColorSky": argb(0xF6F4EC), "ColorUnderground": argb(0x8C98B0), "ColorWater": argb(0xCFE6F5),
        "Contributors": "Anthony (AntonRetro)", "ControllableObjectBigHeight": 32, "ControllableObjectSmallHeight": 16,
        "DefaultTheme": "Overworld",
        "Description": "Original pen-and-paper stick figure style. No Nintendo art: it ships with every version.",
        "EnemySpriteVersion": 1, "Expired": False, "FullName": "Stickman", "GradationLightInDarkStage": False,
        "HUDTextWidth": 8, "LuigiDoesFlutterJump": False, "Manager": "Anthony", "MarioMinimumSpeedForRun": 3.5,
        "MarioSpriteVersion": 3, "MarioUsesSameSpeedForRunAnimation": False, "ObjectShadow": False,
        "OverridenThemeSetNames": "", "PhysicsMode": "", "SupportedCharacters": "Mario,Luigi,Toad", "SupportedPowerUps": "",
        "Theme": "Stickman", "ThemeVersion": 2, "ToadJumpsSameHeightAsMario": False, "UnsupportedTypes": "3049",
        "UseClimbBackForVine": False, "UseLiquidSprite": False, "UsePipeSprite": False, "VerifyCode": "Verified",
        "WarningForPlayer": 0,
        "GameThemeDefinitions": {
            "BgColorDefinition": [{"Color": 0xF6F4EC, "Name": "Sky"}, {"Color": 0x8C98B0, "Name": "Underground"},
                                  {"Color": 0xCFE6F5, "Name": "Water"}],
            "BgLayerDefinition": [
                {"AutoScrollH": -0.06, "AutoScrollV": 0.0, "FixedTo": 0, "Name": "Clouds", "ScrollRatio": 0.12},
                {"AutoScrollH": 0.0, "AutoScrollV": 0.0, "FixedTo": 1, "Name": "Hills", "ScrollRatio": 0.3}],
            "BgObjectDefinition": [], "BgObjectSetDefinition": [],
            # Music: Stickman is our own style and has no tracks of its own (no BGM folder; no Nintendo or other music in git).
            # Each theme names the game's standard track for its theme (Resources/BGM/<name> in the data folders, the same
            # ones the original plays for a theme), so the music never hangs on the theme-name fallback (Beta 6 #26).
            "ThemeDefinition": [theme("Overworld", "Sky", layers="Clouds,Hills", bgm="Overworld"),
                                theme("Underground", "Underground", bgm="Underground"),
                                theme("Castle", "Underground", bgm="Castle"), theme("Underwater", "Water", env=1, bgm="UnderWater")],
        },
    }
    d = OUT.parent
    # The original game only reads ThemeSettings.sfmb_theme (bJson); a ThemeSettings.json is ignored by it.
    # Our engine reads the same file, so one file serves both.
    sys.path.insert(0, str(ROOT / "tools"))
    import orig_theme_io
    orig_theme_io.write_sfmb_theme(d, ts)
    old = d / "ThemeSettings.json"
    if old.exists():
        old.unlink()


def main():
    theme_settings()
    players()
    art.build(save, sprite_json)
    save(art.design_palette(), "DesignPalette.png")
    for name, im in art.backgrounds().items():
        save(im, name)
    icon = new(32, 32, PAPER)                       # ThemeIcon.png: the style's 32x32 badge, like the original styles'
    rect(icon, 0, 0, 31, 31, INK, None)
    icon.alpha_composite(pl.draw(True, "walk1"), (8, 0))
    for x in range(1, 31): put(icon, x, 28, INK)
    save(icon, "ThemeIcon.png")
    shared()


def characters_preview(path):
    """README picture: the three stick figures, small row above big row, 6x on paper."""
    rows = []
    for who, band in BANDS.items():
        for big in (False, True):
            rows.append(sheet_from_cells([pl.draw(big, n, band) for n in pl.NAMES], 10, 16, 32 if big else 16)[0])
    from PIL import Image
    gap = 4
    h = sum(r.height + gap for r in rows)
    sh = Image.new("RGBA", (rows[0].width, h), (0, 0, 0, 0))
    y = 0
    for r in rows:
        sh.alpha_composite(r, (0, y)); y += r.height + gap
    s6 = sh.resize((sh.width * 6, sh.height * 6), Image.NEAREST)
    out = Image.new("RGBA", (s6.width + 40, s6.height + 40), PAPER)
    out.alpha_composite(s6, (20, 20))
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    out.convert("RGB").save(path, optimize=True)


if __name__ == "__main__":
    if "--preview" in sys.argv:
        characters_preview(ROOT / "docs" / "screenshots_stickman" / "5_characters.png")
    else:
        main()
