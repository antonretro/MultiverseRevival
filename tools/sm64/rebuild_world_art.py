#!/usr/bin/env python3
"""Re-render only the SM64 style's world art (Tile<Course>[@2x].png and FarBackground<Course>[@2x].png) from your own ROM
and write it into a Sprite folder. Fast (no Mario / enemy renders), for iterating on tiles and skies.

    python -I tools/sm64/rebuild_world_art.py <out Sprite dir> --demo <Data/Demo 2.1> [--only Course,Course] [--sky] [--tiles]

Default out for testing: E:/mvr_test/sm64art/Resources/GameThemes/SM64/Sprite (put that data folder FIRST on the
command line / in data_folders.txt so its files win). To update the play copy, point at
<Multiverse Revival>/Data/SM64/Resources/GameThemes/SM64/Sprite. Nintendo-derived output: never committed.
"""
import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_sm64_style as M  # noqa: E402


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("out", type=Path)
    ap.add_argument("--demo", type=Path, required=True)
    ap.add_argument("--only", default="")
    ap.add_argument("--sky", action="store_true")
    ap.add_argument("--tiles", action="store_true")
    ap.add_argument("--sounds", help="also render the sound effects into this Sound dir")
    a = ap.parse_args()
    if a.sounds:
        M.OUT = str(Path(a.sounds).parent)
        print(M.save_sounds(), "sounds ->", a.sounds)
        if not (a.sky or a.tiles):
            return
    both = not (a.sky or a.tiles)
    a.out.mkdir(parents=True, exist_ok=True)
    names = [n for n in a.only.split(",") if n] or list(M.THEMES)
    for name in names:
        th = M.THEMES[name]
        if a.sky or both:
            for k, suf in ((1, ""), (2, "@2x")):
                M.far_background(k, name).save(a.out / f"FarBackground{name}{suf}.png")
        if a.tiles or both:
            base = a.demo / "Resources" / "Sprite" / f"Tile{th['music']}.png"
            if not base.exists():
                base = a.demo / "Resources" / "Sprite" / "TileOverworld.png"
            for k, suf in ((1, ""), (2, "@2x")):
                M.full_tiles(k, name, base).save(a.out / f"Tile{name}{suf}.png", optimize=True)
        print("done", name)


if __name__ == "__main__":
    main()
