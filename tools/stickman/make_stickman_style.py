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

ROOT = HERE.parent.parent
OUT = ROOT / "data" / "ours" / "Resources" / "GameThemes" / "Stickman" / "Sprite"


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


def main():
    players()
    art.build(save, sprite_json)


if __name__ == "__main__":
    main()
