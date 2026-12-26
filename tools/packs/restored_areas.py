"""New areas for the Restored themes, made from background and ground pictures the themes ship but never use (docs/PLAN_2_0.md).
Only the lists live here (tools/packs/addons/<Style>/), no pictures: they join a theme through its ThemeAddOns folder and never
change the makers' own files.

  python tools/packs/restored_areas.py make                      writes the lists for SMB2Restored and SMOReforged
  python tools/packs/restored_areas.py install <folder> [style]  copies every list into <folder>/<Style>/ThemeAddOns
"""
import json
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent / "addons"
EMPTY = {k: "" for k in ("BGM Background BgColor BulletSprite CrateSprite DisplayName EffectSprite EnemySprite HelmetSprite "
                         "HudSprite ItemSprite Layers LiquidSprite MapObjectSprite NPCSprite Name PipeSprite TileSprite "
                         "VehicleSprite").split()}


def area(name, order, **k):
    return dict(EMPTY, Name=name, DisplayOrder=order, Environment=0, FixBumpyGroundContactPoints=True, **k)


def layer(name, fixed):
    return dict(Name=name, FixedTo=fixed, AutoScrollH=0.0, AutoScrollV=0.0, ScrollRatio=0.33, ScrollRatioY=0.33,
                UseSameScrollRatioForXY=False)


AREAS = {
    "SMB2Restored": dict(
        BgColorDefinition=[],
        BgLayerDefinition=[layer("InsideLog", 0), layer("Warehouse", 0)],
        ThemeDefinition=[
            area("InsideLog", 39, DisplayName="Inside Log", BGM="Underground", Background="Underground", BgColor="Underground",
                 Layers="InsideLog", TileSprite="InsideLog", EnemySprite="Underground", HelmetSprite="Underground",
                 MapObjectSprite="Underground"),
            area("Warehouse", 40, BGM="Underground", Background="Underground", BgColor="Underground", Layers="Warehouse",
                 TileSprite="Warehouse", EnemySprite="Underground", HelmetSprite="Underground", ItemSprite="GhostHouse",
                 MapObjectSprite="Underground")]),
    "SMOReforged": dict(
        BgColorDefinition=[dict(Name="NightSky", Color=0x002854), dict(Name="SeasideSky", Color=0x358FFF)],
        BgLayerDefinition=[layer("OverworldNight", 1), layer("SeasideKingdom", 1)],
        ThemeDefinition=[
            area("OverworldNight", 11, BGM="CityNight", Background="Overworld", BgColor="NightSky", Layers="OverworldNight",
                 TileSprite="Overworld"),
            area("SeasideKingdom", 12, DisplayName="Seaside Kingdom", BGM="Beach", Background="Beach", BgColor="SeasideSky",
                 Layers="SeasideKingdom", TileSprite="Beach")]),
}


def main():
    if sys.argv[1:2] == ["make"]:
        for style, d in AREAS.items():
            (HERE / style).mkdir(parents=True, exist_ok=True)
            (HERE / style / "Revival20.json").write_text(json.dumps({"GameThemeDefinitions": d}, indent=1, sort_keys=True) + "\n",
                                                         encoding="utf-8")
            print(style, [t["Name"] for t in d["ThemeDefinition"]])
    elif sys.argv[1:2] == ["install"] and len(sys.argv) > 2:
        for src in sorted(p for p in HERE.iterdir() if p.is_dir() and (len(sys.argv) < 4 or p.name == sys.argv[3])):
            dst = Path(sys.argv[2]) / src.name
            if dst.is_dir():
                shutil.copytree(src, dst / "ThemeAddOns", dirs_exist_ok=True)
                print("installed", dst / "ThemeAddOns")
    else:
        sys.exit(__doc__)


main()
