"""Write a style's ThemeSettings the way the ORIGINAL Mario Multiverse Demo 2.1 reads it.

The demo only looks for `<Style>/ThemeSettings.sfmb_theme` (bJson = "Neoarc's bJson v0.1|" + MessagePack, floats as
float64) [C: docs/hidden_content.md, XOR-hidden path]. A plain or encrypted ThemeSettings.json is ignored by it.
Also fills the keys the demo's own SMB style has and our generators used to leave out (BgLayerDefinition ScrollRatioY /
UseSameScrollRatioForXY, PlayableCharacterDefinitions)."""
import json
from pathlib import Path

import msgpack

BJSON_MAGIC = b"Neoarc's bJson v0.1|"
CHAR_TYPES = {"Mario": 7001, "Luigi": 7002, "Toad": 7003, "Peach": 7004}   # from the demo SMB ThemeSettings [C]


def normalize(ts, style_name=None):
    """Return a copy of a ThemeSettings dict with the demo's required keys present. "Theme" is the one key the demo's
    CheckValidGameTheme needs [T: removing it makes the style "Invalid"; every other key can go]; it defaults to the folder name."""
    ts = json.loads(json.dumps(ts))
    if style_name and not ts.get("Theme"):
        ts["Theme"] = style_name
    gd = ts.get("GameThemeDefinitions")
    if isinstance(gd, dict):
        for k in ("BgColorDefinition", "BgLayerDefinition", "BgObjectDefinition", "BgObjectSetDefinition", "ThemeDefinition"):
            gd.setdefault(k, [])
        for lay in gd["BgLayerDefinition"]:
            lay.setdefault("ScrollRatioY", lay.get("ScrollRatio", 0.0))
            lay.setdefault("UseSameScrollRatioForXY", False)
    if "PlayableCharacterDefinitions" not in ts:
        names = [c.strip() for c in str(ts.get("SupportedCharacters", "Mario,Luigi,Toad")).split(",")]
        ts["PlayableCharacterDefinitions"] = [{"type": CHAR_TYPES[n]} for n in names if n in CHAR_TYPES]
    return ts


def write_sfmb_theme(style_dir, ts):
    style_dir = Path(style_dir)
    style_dir.mkdir(parents=True, exist_ok=True)
    body = msgpack.packb(normalize(ts, style_dir.name), use_bin_type=True, use_single_float=False)
    (style_dir / "ThemeSettings.sfmb_theme").write_bytes(BJSON_MAGIC + body)


def read_theme_settings(style_dir):
    """The style's settings the way Theme.cpp reads them: ThemeSettings.sfmb_theme first, then ThemeSettings.json (plain or
    "Neoarc's Json Encrypted"). Returns a dict, or None when neither file exists / parses."""
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "recovery" / "tools"))
    import sfmb_json
    style_dir = Path(style_dir)
    for name in ("ThemeSettings.sfmb_theme", "ThemeSettings.json"):
        p = style_dir / name
        if not p.exists():
            continue
        try:
            data = p.read_bytes()
            if data.startswith(BJSON_MAGIC):
                return msgpack.unpackb(data[len(BJSON_MAGIC):], raw=False, strict_map_key=False)
            if sfmb_json.is_encrypted(data):
                data = sfmb_json.decrypt(data)
            return json.loads(data.decode("utf-8-sig"))
        except Exception:  # noqa: BLE001
            return None
    return None
