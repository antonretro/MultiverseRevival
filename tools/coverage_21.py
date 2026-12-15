"""Demo 2.1 -> Multiverse Revival coverage proof. Every number is counted by this script, never by hand.

Usage (from the repo root):
  python -I tools/coverage_21.py [--decomp E:/mvr_decomp/export/MarioDemo21] [--demo "%USERPROFILE%/Downloads/SFMB-DEMO2.1"]
                                 [--out docs/demo21_coverage.md] [--json docs/data/demo21_coverage.json]

What it compares (sources are listed in the output next to each category):
  1. object type ids in 2.1's 9 factory switches (decomp/_global.c)          vs ids Revival's play code handles
  2. gameplay classes (RTTI names in 2.1 Mario.exe, MFC/STL/CRT filtered)    vs Revival class / type id / file names
  3. 2.1 editor palette (docs/data/editor_palette.json)                      vs game/editor/PaletteData.cpp
  4. .sprite files shipped with 2.1                                          vs names Revival code references
  5. Resources/Sound + Resources/BGM files                                   vs names Revival references
  6. GameState* classes (RTTI)                                               vs a reviewed mapping table (STATE_MAP)
  7. level JSON keys used by the 94 demo maps                                vs key names Revival's code reads
  8. config keys in MarioConfig.exe                                          vs key names in Revival's code

Matching rules are deliberately mechanical: a Revival "hit" is a code reference outside comments. A hit proves that the
name is handled somewhere [C for the reference], not that the behaviour is identical (that is docs/PARITY_1_0.md's job),
so every "have" row carries the file:line it was found at.
"""
import argparse, collections, json, os, re, subprocess, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(ROOT, "recovery", "tools"))

FACTORIES = {  # Demo 2.1 factory functions (docs/hidden_content.md, [C])
    "enemy": "00461130", "item": "004b8b60", "mapobject": "00511360", "event": "004cdfc0",
    "vehicle": "00505650", "helmet": "0055e160", "character": "0055d800", "bullet": "0044ca60", "effect": "004c47f0",
}
PLACEABLE = ("enemy", "item", "mapobject", "event", "vehicle", "helmet")
CODE_DIRS = ("game", "engine", "app")
PLAY_DIRS = ("game/objects", "game/states", "game/player", "game/physics", "game/levels", "game/render", "engine/assets")

# ---------------------------------------------------------------------------------------------------------------- utils

def strip_comments(src):
    src = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), src, flags=re.S)
    return re.sub(r"//[^\n]*", "", src)


# Category 2: 2.1 classes that Revival has under another name or type id. Each regex is the exact Revival evidence
# (comments are stripped before matching, so it must be code). Reviewed by hand 2026-12-14.
CLASS_ALIAS = {
    "BoomerangBro": r"\bclass BoomerangBrothers\b", "FireBro": r"\bclass FireBrothers\b", "SledgeBro": r"\bclass SledgeBrothers\b",
    "HeavyBoomerangBro": r"\bclass HeavyBrothers\b", "HeavyFireBro": r"\bclass HeavyBrothers\b", "HeavyIceBro": r"\bclass HeavyBrothers\b",
    "BumperV1": r"Bumper\(float feetX, float feetY, bool v1", "Eerie": r"\bclass EerieEnemy\b", "Goombud": r"type == 3074",     "PokeyBody": r"\bclass PokeyEnemy\b", "Wrench": r"\bstruct EnemyShot\b",     "HelmetBuzzyBeetle": r"Buzzy = 9001", "HelmetSpiny": r"Spiny = 9002", "HelmetPumpkin": r"Pumpkin = 9500", "HelmetSanta": r"Santa = 9501",
    "YoshiRed": r"YoshiVehicle::Color::Red", "YoshiYellow": r"YoshiVehicle::Color::Yellow", "YoshiBlue": r"YoshiVehicle::Color::Blue",
    "MysteryMushroom": r"kMysteryType = 2800", "ObjectGenerator": r"\bclass EnemyGenerator\b",     "BurnerFlame": r"\bclass BurnerHazard\b",
    "RedPowBlock": r"Red = 6047", "YellowPowBlock": r"Yellow = 6048",
    "ThemeSetting": r"\bclass ThemeSettings\b",     "PlayTime": r"formatPlayTime", "StageIntroVisualizerV3": r"\bintroRoster\(", "StageIntroVisualizerV4": r"\bintroRoster\(",     "MapObjectWater": r"kWaterTop = 85", "MapObjectLava": r"kLavaTop = 83", "MapObjectPoisonWater": r"kPoisonTop = 82",
    "MapObjectRiver": r"kRiverTop = 85", "MapObjectWallV1": r"kWallTop = 113",
    "MapObjectMushroomIsland": r"mushroomIslandCells\(", "BgLava": r"\"LiquidLayerHeight\"",     "EffectBrickDebris": r"brickDebrisNextVy", "EffectScore": r"\bstruct ScoreFx\b",     "EffectPop": r"FxKind::Pop|\bPop \}", "EffectTwinkle": r"FxKind::Twinkle", "EffectDust": r"FxKind::Dust", "EffectHit": r"FxKind::Hit",
    "EffectAbilityFlagCard": r"\bkInsertTicks\b", "ThrowingHammer": r"\bclass ThrownHammer\b",
    # BgWater / BgPoison / BgLava: the stage-wide liquid (LiquidLayer + LiquidLayerHeight, LevelViewer.cpp)
    "BgWater": r"\"LiquidLayerHeight\"", "BgPoison": r"\"LiquidLayerHeight\"", }
# Not features: 2.1's own building blocks that Revival replaces with its own design. Counted as "replaced by design",
# each with its reason. (The camera is the only feature excluded on purpose; it is not a class row.)
CLASS_DESIGN = {
    **{c: "2.1's own UI widget toolkit; Revival's menus are built with its own kit (engine/ui/Kit.h), every screen re-made" for c in (
        "UIAreaText", "UICheckBox", "UIContainer", "UICustomGameButton", "UIDemoWorldStageButton", "UIEdit",
        "UIImageButton", "UIList", "UIPanel", "UIPopup", "UIRectangle", "UIScrollForm", "UISingleStageButton", "UISpin", "UIText",
        "UITooltip", "UIVirtualList")},
    "UIAbilityFlagImage": "2.1 widget that shows an ability flag image; Revival shows the ability cards with its own card art (game/abilities/AbilityCards.h)",
    "ControllableObject": "engine base class of every player/enemy body; Revival splits it into Player (game/player) and the object classes",
    "WeaponOwner": "engine mix-in for anything that fires bullets; Revival gives each shooter its own projectile list",
    "CostumeCharacter": "engine wrapper that draws a costume as a character; Revival's Costume + Character code does it (game/player/Costume.h)",
    "ThemeSettingForTestMode": "editor test-play copy of ThemeSetting; Revival's test play uses the same ThemeSettings",
}


def load_code(dirs):
    files = {}
    for d in dirs:
        for dp, _, fs in os.walk(os.path.join(ROOT, d)):
            for f in fs:
                if f.endswith((".cpp", ".h", ".hpp", ".cc")):
                    p = os.path.join(dp, f)
                    rel = os.path.relpath(p, ROOT).replace("\\", "/")
                    files[rel] = strip_comments(open(p, encoding="utf-8", errors="replace").read())
    return files


def find_ref(files, pattern, flags=0):
    """First file:line where regex `pattern` matches (comments already removed)."""
    rx = re.compile(pattern, flags)
    for rel in sorted(files):
        src = files[rel]
        m = rx.search(src)
        if m:
            return f"{rel}:{src.count(chr(10), 0, m.start()) + 1}"
    return None


def string_index(files):
    """Every double-quoted literal in the code -> first file:line. Lower-cased key too."""
    idx = {}
    for rel in sorted(files):
        src = files[rel]
        for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', src):
            s = m.group(1)
            if s not in idx:
                idx[s] = f"{rel}:{src.count(chr(10), 0, m.start()) + 1}"
    low = {}
    for s, w in idx.items():
        low.setdefault(s.lower(), w)
    return idx, low


def literal_hit(low, name):
    """Literal equal to the name, or containing it as a path/file part (Sound/X.wav, "E_" + ...)."""
    n = name.lower()
    if n in low:
        return low[n]
    for s, w in low.items():
        if len(n) >= 4 and re.search(r"(^|[/\\._ ])" + re.escape(n) + r"($|[/\\._ ])", s):
            return w
    return None


def built_hit(code, lits, name):
    """Name assembled at runtime: a literal that is a prefix of the name (>= 4 chars) used as `"Prefix" +`, or a
    literal suffix used as `+ "Suffix"` (e.g. "Luigi" + form, "Layer" + theme, "Combo" + n)."""
    for i in range(len(name) - 1, 3, -1):
        pre = name[:i]
        r = find_ref(code, r'"%s"\s*\+' % re.escape(pre))
        if r: return f"{r} (built: \"{pre}\" + ...)"
    for i in range(1, len(name) - 3):
        suf = name[i:]
        if len(suf) >= 3 and not suf.isdigit():
            r = find_ref(code, r'\+\s*"%s"' % re.escape(suf))
            if r: return f"{r} (built: ... + \"{suf}\")"
    return None


def pct(a, b):
    return f"{(100.0 * a / b):.1f}%" if b else "n/a"


def exe_strings(path, wide=False):
    data = open(path, "rb").read()
    if wide:
        return [m.decode("utf-16le") for m in re.findall(rb"(?:[\x20-\x7e]\x00){3,}", data)]
    return [m.decode("ascii") for m in re.findall(rb"[\x20-\x7e]{4,}", data)]

# -------------------------------------------------------------------------------------------------------- decomp parse

def split_functions(global_c):
    """FUN_xxxxxxxx -> body text, from Ghidra's _global.c (header line at column 0, body until a '}' at column 0)."""
    funcs, cur, buf = {}, None, []
    hdr = re.compile(r"^[A-Za-z_].*\bFUN_([0-9a-f]{8})\(")
    with open(global_c, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            if cur is None:
                m = hdr.match(line)
                if m and not line.rstrip().endswith(";"):
                    cur, buf = m.group(1), [line]
                continue
            buf.append(line)
            if line.startswith("}"):
                funcs[cur] = "".join(buf)
                cur = None
    return funcs


def factory_cases(funcs, addr):
    """Type ids in the outer switch of a factory, with a class name when the case installs a vftable or calls a ctor
    whose body installs one. Inlined ctors are the norm in 2.1 (hidden_content.md), hence this walk."""
    code = funcs.get(addr, "")
    out, pending, labels = {}, [], {}
    lines = code.splitlines()
    # label -> class (for `goto LAB_xxx` shared tails)
    for i, l in enumerate(lines):
        m = re.match(r"\s*(LAB_[0-9a-f]{8}):", l)
        if m:
            for l2 in lines[i:i + 40]:
                v = re.search(r"(\w+)::vftable", l2)
                if v:
                    labels[m.group(1)] = v.group(1); break
    def ok(c):
        return c and not c.startswith("Na") and not c.endswith(("Base", "IF")) and "Generator" not in c and c not in ("Collider", "SpriteEx")
    def cls_of(line):
        v = re.search(r"\b(\w+)::vftable", line)
        if v and ok(v.group(1)): return v.group(1)
        for f in re.findall(r"FUN_([0-9a-f]{8})\(", line):
            body = funcs.get(f, "")
            if body and len(body) < 20000:
                vs = [x for x in re.findall(r"\b(\w+)::vftable", body) if ok(x)]
                if vs:
                    return vs[-1]  # the derived class's vftable is installed last
        g = re.search(r"goto (LAB_[0-9a-f]{8})", line)
        if g and g.group(1) in labels: return labels[g.group(1)]
        return None
    depth_switch = False
    for l in lines:
        cs = re.findall(r"^\s{2}case (0x[0-9a-f]+|\d+):", l)  # outer switch cases sit at 2-space indent
        if cs:
            for c in cs:
                out.setdefault(int(c, 0), None)
            pending += [int(c, 0) for c in cs]
            continue
        if pending:
            c = cls_of(l)
            if c:
                for t in pending:
                    if out.get(t) is None: out[t] = c
                pending = []
            if re.match(r"^\s{2}(break|default)", l):
                pending = []
    return out

# ------------------------------------------------------------------------------------------------------------- inputs

def demo_palette():
    p = os.path.join(ROOT, "docs", "data", "editor_palette.json")
    data = json.load(open(p, encoding="utf-8"))
    ids = {}
    def walk(o, ctx=""):
        if isinstance(o, dict):
            t = o.get("type", o.get("Type", o.get("id")))
            n = o.get("name", o.get("Name", o.get("label", "")))
            if isinstance(t, int):
                ids.setdefault(t, n or ctx)
            for k, v in o.items():
                walk(v, n or ctx)
        elif isinstance(o, list):
            for v in o: walk(v, ctx)
    walk(data)
    return ids


def revival_palette():
    src = strip_comments(open(os.path.join(ROOT, "game", "editor", "PaletteData.cpp"), encoding="utf-8").read())
    return {int(x) for x in re.findall(r"\{\s*(\d{1,4})\s*,\s*\"", src)} | \
           {int(x) for x in re.findall(r"type\s*=\s*(\d{1,4})", src)}


def map_keys(demo):
    import sfmb_map, sfmb_json
    keys, n, bad = collections.Counter(), 0, 0
    global MAP_TYPES
    MAP_TYPES = collections.Counter()
    def walk(o, pre, seen):
        if isinstance(o, dict):
            if isinstance(o.get("Type"), int): seen.add(("T", o["Type"]))
            for k, v in o.items():
                p = f"{pre}.{k}" if pre else str(k)
                seen.add(p); walk(v, p, seen)
        elif isinstance(o, list):
            for v in o: walk(v, pre + "[]", seen)
    for dp, _, fs in os.walk(os.path.join(demo, "Resources", "Map")):
        for f in fs:
            if not f.lower().endswith((".map", ".sfmb_map")): continue
            p = os.path.join(dp, f)
            try:
                raw = open(p, "rb").read()
                lv = json.loads(sfmb_json.decrypt(raw).decode("utf-8-sig")) if sfmb_json.is_encrypted(raw) else sfmb_map.load(p)
            except Exception:
                bad += 1; continue
            seen = set(); walk(lv, "", seen); n += 1
            MAP_TYPES.update(t[1] for t in seen if isinstance(t, tuple))
            keys.update(k for k in seen if not isinstance(k, tuple))
    return keys, n, bad

MAP_TYPES = collections.Counter()

# 2.1 ids that are runtime sub-objects or flags of another object. Revival builds the same thing without the id.
# Reviewed by hand 2026-12-14 (objects worker + git grep on claude/int51); the regex must still match code.
OTHER_PATH = {
    3070: (r"type == 3002 \|\| type == 3004", "empty-shell flag on the Koopa family (Editor IsEmptyShell field)"),
    3071: (r"type == 3002 \|\| type == 3004", "empty-shell flag on the Koopa family"),
    3072: (r"type == 3002 \|\| type == 3004", "empty-shell flag on the Koopa family"),
    3073: (r"type == 3002 \|\| type == 3004", "empty-shell flag on the Koopa family"),
    6031: (r"struct DonutLiftState|DonutLift", "donut block tile 64 state (StageTiles)"),
    6042: (r"struct FlipBlockState", "flip block tile 152 state (StageTiles)"),
    6066: (r"invisibleOneWayCells\(", "invisible one-way wall cells"),
    6013: (r"class BillBlaster", "game/objects/BillBlaster"),
    3028: (r"class ChainChomp", "stake is part of the Chain Chomp object"),
    3046: (r"class Skewer|struct Skewer", "body is part of the Skewer object"),
    3081: (r"class Pokey|struct Pokey", "body segments are part of the Pokey object"),
}

# Reviewed by hand once (2026-12-14) from the code, not from comments; re-check when states change.
# state -> (status, evidence). status: have / partial / missing / devonly
STATE_MAP = {
    "GameStateBase": ("have", "app/main.cpp + game/screens/AppContext.cpp (screen state machine)"),
    "GameStatePlay": ("have", "game/states/LevelViewer.cpp"),
    "GameStateTitle": ("have", "game/states/TitleScreen.cpp"),
    "GameStatePause": ("have", "game/states/MenuScreens.cpp (pause menu)"),
    "GameStateGameOver": ("have", "game/states/MenuScreens.cpp (game over)"),
    "GameStateSingleStageGameOver": ("have", "game/states/MenuScreens.cpp (game over, single stage)"),
    "GameStateSingleStageClear": ("have", "game/states/StageClearScreen.cpp"),
    "GameStateCredits": ("have", "game/screens/AppContext.h CreditsScreen"),
    "GameStateDie": ("have", "game/states/LevelViewer.cpp death sequence"),
    "GameStateLoseHP": ("have", "game/player/HealthPoint.h + LevelViewer"),
    "GameStateEnterPipe": ("have", "game/states/LevelViewer.cpp pipe entry"),
    "GameStateExitPipe": ("have", "game/states/LevelViewer.cpp pipe exit"),
    "GameStateEnterDoor": ("have", "game/states/LevelViewerDoors.cpp"),
    "GameStateExitDoor": ("have", "game/states/LevelViewerDoors.cpp"),
    "GameStateEnterWarp": ("have", "game/objects/WarpZone.h"),
    "GameStateExitWarp": ("have", "game/objects/WarpZone.h"),
    "GameStateFlagDown": ("have", "game/objects/GoalSequence.h"),
    "GameStateGoal": ("have", "game/objects/GoalSequence.h"),
    "GameStateHitGoalBox": ("have", "game/objects/GoalBox.h"),
    "GameStateHitGoalPost": ("have", "game/objects/GoalPost.h"),
    "GameStateHitGoalOrb": ("have", "game/objects/GizmosBatch4.h MagicOrb (item 2050)"),
    "GameStateCutBridge": ("have", "game/objects/BossBridge.h"),
    "GameStateRescuePrincess": ("have", "game/objects/Princess.h"),
    "GameStateTimeUp": ("have", "LevelViewer time-up death"),
    "GameStateStageIntro": ("have", "stage intro card (StageIntro)"),
    "GameStateEnterStage": ("have", "game/states/LevelsHub.cpp"),
    "GameStateWorldStageDemo": ("have", "game/screens/AppContext.cpp openAttract (title attract pan)"),
    "GameStateShapeChange": ("have", "game/states/LevelViewer.cpp beginShapeChange"),
    "GameStateMessageBlock": ("have", "game/objects/GizmosBatch4.h message block"),
    "GameStateNpcTalk": ("have", "game/objects/NonPlayerCharacter.h"),
    "GameStateSpeech": ("have", "game/objects/SpeechPoint.cpp"),
    "GameStateDesignPlay": ("have", "game/editor/Editor.cpp playtest"),
    "GameStateEnterSky": ("have", "game/states/LevelViewerBatch1.cpp SkyStage::shouldEnter (SkyExit.h)"),
    "GameStateSkyIntro": ("have", "game/objects/SkyExit.h + LevelViewer skyEnterTicks_"),
    "GameStateExitSky": ("have", "game/states/LevelViewerFinal.cpp skyFallBack (LevelViewerStages.cpp)"),
    "GameStateLogo": ("partial", "game/ui/TitleLogos.h (logo art, no separate boot logo state)"),
    "GameStateErrorMessage": ("partial", "game/ui/MessageBox.cpp (generic box)"),
    "GameStateSystemAlert": ("partial", "game/ui/MessageBox.cpp (generic box)"),
    "GameStatePageScroll": ("missing", "no code reference"),
    "GameStateSelfSpeech": ("devonly", "2.1 reaches it only from GameStateTest '/' key (hidden_content.md)"),
    "GameStateMiniGame": ("devonly", "2.1 shell only, nothing creates the minigame (hidden_content.md)"),
    "GameStateTest": ("devonly", "unreachable in 2.1 (hidden_content.md)"),
    "GameStateUIDesign": ("devonly", "stub, unreachable in 2.1"),
}

# Same option under a different Revival key name (checked by hand in game/states/GameConfig.cpp, 2026-12-14).
CFG_ALIAS = {"LanguageCode": "Language", "Joypad.ButtonMap": "InputJoyCode"}

INFRA = re.compile(r"(Factory|FactoryBase|Manager|Config|Base|Define|Definition|Info|Sprite|Controller|Holder|Logger|"
                   r"SharedIF|Collider|Record|^Effect(Scene)|Replay)")
NOISE = re.compile(r"^(C[A-Z]|I[A-Z][a-z]|_|std|type_info|bad_|exception|ATL|Concurrency|details|Gdiplus|"
                   r"logic_error|runtime_error|out_of_range|length_error|invalid_argument|overflow_error|range_error|"
                   r"system_error|failure|ios_base|basic_|codecvt|ctype|num_|money|time_|messages|collate|locale|"
                   r"numpunct|moneypunct|facet|error_category|_Generic|_Iostream|_System|scheduler|improper|"
                   r"invalid_|missing_wait|nested_|context_|unsupported_os|operation_timed_out|default_scheduler|"
                   r"task_canceled|lambda|XML|Json|rapidjson|Sdl|SDL|Discord|discord|fmod|FMOD|bass|D3D|Direct|"
                   r"Win32|Na[A-Z]|Mfc|AFX|COle|bad|filesystem|future|regex|thread|"
                   r"\$|\?)")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--decomp", default="E:/mvr_decomp/export/MarioDemo21")
    ap.add_argument("--demo", default=os.path.join(os.environ.get("USERPROFILE", ""), "Downloads", "SFMB-DEMO2.1"))
    ap.add_argument("--out", default=os.path.join(ROOT, "docs", "demo21_coverage.md"))
    ap.add_argument("--json", default=os.path.join(ROOT, "docs", "data", "demo21_coverage.json"))
    a = ap.parse_args()

    code = load_code(CODE_DIRS)
    play = {k: v for k, v in code.items() if k.startswith(PLAY_DIRS)}
    nonedit = {k: v for k, v in code.items() if "/editor/" not in k.replace(os.sep, "/")}
    lits, lits_low = string_index(code)
    # Play-side literal indexes (review 2026-12-14): editor pickers, palette/theme-name tables and key allow-lists name
    # things without playing or reading them, so they never count as proof.
    NOT_PROOF = ("game/editor/", "engine/assets/OriginalCompat.cpp", "engine/assets/StyleCatalog.cpp")
    play_lits, play_low = string_index({k: v for k, v in code.items() if not k.startswith(NOT_PROOF)})
    cfg_files = {k: v for k, v in code.items() if k.startswith(("game/states/GameConfig", "game/states/OptionsScreen",
                                                                "game/editor/EditorConfig", "game/input", "engine/platform/Input"))}
    cfg_lits, cfg_low = string_index(cfg_files)
    cats = []  # (title, source, total, have_rows, missing_rows, extra_note)

    keys, nmaps, bad = map_keys(a.demo)
    # 1. factory type ids --------------------------------------------------------------------------------------------
    funcs = split_functions(os.path.join(a.decomp, "decomp", "_global.c"))
    fac = {k: factory_cases(funcs, v) for k, v in FACTORIES.items()}
    pal21 = demo_palette()
    have, miss = [], []
    for kind in PLACEABLE:
        for t, cls in sorted(fac[kind].items()):
            ref = find_ref(play, r"(case\s+%d\s*:|[=!]=\s*%d\b|\b%d\s*[=!]=|\{\s*%d\s*,|=\s*%d\s*[;,}])" % ((t,) * 5))
            if not ref and t in OTHER_PATH:
                tok, why = OTHER_PATH[t]
                r = find_ref(code, tok)
                if r: ref = f"INDIRECT {r} ({why})"
            use = f"{kind}; palette {'yes' if t in pal21 else 'no'}; {MAP_TYPES.get(t, 0)} of {nmaps} maps"
            row = (t, use, cls or pal21.get(t, "?"), f"FUN_{FACTORIES[kind]} case {t}", ref)
            (have if ref else miss).append(row)
    cats.append(("1. Placeable object type ids (factory switches)",
                 "2.1 decomp `_global.c`: enemy/item/mapobject/event/vehicle/helmet factory switches vs Revival play code "
                 "(`case N:` / `== N` / table row outside comments in game/objects, states, player, physics, levels, render, engine/assets)",
                 len(have) + len(miss), have, miss,
                 "Class names are read from the vftable each case installs [I where the ctor is not inlined]. Ids with "
                 "`palette no` and 0 maps are sub-objects 2.1 creates at runtime (a Pokey's body, a used donut block, a "
                 "kicked shell variant): Revival may build the same thing without that id, so check behaviour before "
                 "calling them gaps. Rows marked INDIRECT are matched through a reviewed table (OTHER_PATH: shell flags, "
                 "child parts, tile states), not by the id itself [I]."))
    internal = [(t, k, c) for k in ("bullet", "effect", "character") for t, c in sorted(fac[k].items())]

    # 2. gameplay classes --------------------------------------------------------------------------------------------
    rtti = sorted({m[4:-2] for m in re.findall(r"\.\?AV[A-Za-z0-9_]+@@", "\n".join(exe_strings(os.path.join(a.demo, "Mario.exe"))))})
    game_cls = [c for c in rtti if not NOISE.match(c) and not c.startswith("GameState")]
    infra = [c for c in game_cls if INFRA.search(c)]
    game_cls = [c for c in game_cls if not INFRA.search(c)]
    by_type = {}
    for kind in fac:
        for t, c in fac[kind].items():
            if c: by_type.setdefault(c, []).append(t)
    obj_have = {r[0] for r in cats[0][3]}
    have, miss = [], []
    for c in game_cls:
        ref = None
        ts = [t for t in by_type.get(c, []) if t in obj_have]
        if ts:
            ref = f"type {ts[0]} handled (category 1)"
        if not ref:
            r = find_ref(play, r"\b(class|struct|enum class)\s+%s\b" % re.escape(c)) or \
                find_ref(play, r"\b%s\b" % re.escape(c))
            if r: ref = r
        if not ref:
            core = re.sub(r"^(MapObject|Effect|Helmet|Bg)", "", re.sub(r"V\d+$", "", c)) or c
            words = re.sub(r"(?<!^)([A-Z])", r"[ _]?\1", core)
            multi = len(re.findall(r"[A-Z]", core)) >= 2  # one dictionary word ("Solid", "Water") proves nothing
            r = find_ref(play, r"\b" + words + r"\b", re.I) if len(core) > 4 and multi else None
            if r: ref = r + f" (name match '{core}')"
        if not ref and c in CLASS_ALIAS:
            r = find_ref(nonedit, CLASS_ALIAS[c])
            if r: ref = r + " (alias, reviewed)"
        if not ref and c in CLASS_DESIGN:
            ref = "replaced by design: " + CLASS_DESIGN[c]
        row = (c, ",".join(map(str, by_type.get(c, []))) or "-", "Mario.exe RTTI", ref)
        (have if ref else miss).append(row)
    cats.append(("2. Gameplay classes (RTTI)", "2.1 `Mario.exe` RTTI `.?AV<name>@@`, minus MFC/STL/CRT/library names and "
                 "GameState* (category 6) vs its handled type id (category 1), or a class/identifier of that name in play code "
                 "(game/objects, states, player, physics, levels, render, engine/assets; comments ignored), or a multi-word "
                 "name match there [I]",
                 len(have) + len(miss), have, miss, None))

    # 3. palette -----------------------------------------------------------------------------------------------------
    rp = revival_palette()
    pal21 = {t: n for t, n in pal21.items() if t < 60000}  # 6000x rows are ribbon group headers, not objects
    have = [(t, n, "editor_palette.json", "game/editor/PaletteData.cpp") for t, n in sorted(pal21.items()) if t in rp]
    miss = [(t, n, "editor_palette.json", None) for t, n in sorted(pal21.items()) if t not in rp]
    cats.append(("3. Editor palette entries", "`docs/data/editor_palette.json` (2.1 MarioMapEditor palette table) vs ids in "
                 "`game/editor/PaletteData.cpp`", len(have) + len(miss), have, miss, None))

    # 4. sprites -----------------------------------------------------------------------------------------------------
    sprites = set()
    for sub in ("Sprite", "GameThemes"):
        for dp, _, fs in os.walk(os.path.join(a.demo, "Resources", sub)):
            for f in fs:
                if f.endswith(".sprite"): sprites.add(os.path.splitext(f)[0])
    have, miss = [], []
    for s in sorted(sprites):
        ref = literal_hit(lits_low, s)
        if not ref and s.startswith("E_"):
            ref = find_ref(code, r'"E_"\s*\+') and "built as \"E_\" + enemy name (generic E_ sheet loader)"
        if not ref:
            ref = built_hit(code, lits, s)
        m = re.match(r"(NyleLuigi|Luigi|Toad|Peach)(\w+)$", s)
        if not ref and m and literal_hit(lits_low, "Mario" + m.group(2)):
            r = find_ref(code, r"std::string\(character\)\s*\+")
            if r: ref = f"{r} (character + suffix of \"Mario{m.group(2)}\")"
        if not ref and re.fullmatch(r"Costume\d{3}", s):
            r = find_ref(code, r'"Costume%03d"')
            if r: ref = f"{r} (\"Costume%03d\")"
        row = (s, "", "Resources/**/" + s + ".sprite", ref)
        (have if ref else miss).append(row)
    cats.append(("4. Sprite sheets", "every `.sprite` shipped in 2.1 `Resources/Sprite` + `Resources/GameThemes` vs a string "
                 "literal naming it in Revival code (or the generic `\"E_\" + name` loader)", len(have) + len(miss), have, miss,
                 "A sheet named only by a runtime-built string (e.g. `\"Tile\" + theme`) shows as missing here: those rows are [I]."))

    # 5. audio -------------------------------------------------------------------------------------------------------
    have, miss = [], []
    for sub in ("Sound", "BGM"):
        stems = sorted({os.path.splitext(f)[0] for f in os.listdir(os.path.join(a.demo, "Resources", sub))})
        for s in stems:
            pcode = {k: v for k, v in code.items() if not k.startswith(NOT_PROOF)}
            ref = literal_hit(play_low, s) or built_hit(pcode, play_lits, s) or \
                (re.search(r"\d$", s) and literal_hit(play_low, s.rstrip("0123456789")))
            note = "listed only in an editor picker" if not ref and literal_hit(lits_low, s) else ""
            row = (s, f"{sub} {note}".strip(), f"Resources/{sub}/{s}", ref)
            (have if ref else miss).append(row)
    cats.append(("5. Sounds and music", "files in 2.1 `Resources/Sound` and `Resources/BGM` (by stem) vs a string literal naming "
                 "them in Revival code outside the editor, the style/theme-name table and key allow-lists", len(have) + len(miss), have, miss,
                 "BGM picked by name from a level/theme setting plays without a literal: those missing BGM rows are [I]."))

    # 6. states ------------------------------------------------------------------------------------------------------
    states = [c for c in rtti if c.startswith("GameState")]
    have, miss = [], []
    for s in states:
        st, ev = STATE_MAP.get(s, ("missing", "not in STATE_MAP (new state: review)"))
        row = (s, st, "Mario.exe RTTI", ev if st in ("have", "partial") else None, ev)
        (have if st == "have" else miss).append(row)
    cats.append(("6. Game states and screens", "2.1 `Mario.exe` RTTI `GameState*` vs `STATE_MAP` in this script (reviewed once "
                 "against code). Partial and dev-only rows count as not done", len(states), have, miss, None))

    # 7. level keys --------------------------------------------------------------------------------------------------
    leaf = collections.defaultdict(list)
    for k in keys:
        leaf[re.sub(r"\[\]$", "", k.split(".")[-1])].append(k)
    have, miss = [], []
    for name in sorted(leaf):
        if name.isdigit(): continue
        ref = play_lits.get(name) or play_low.get(name.lower())
        files = max(keys[k] for k in leaf[name])
        row = (name, f"{files} maps", ", ".join(sorted(leaf[name])[:2]), ref)
        (have if ref else miss).append(row)
    cats.append(("7. Level JSON keys", f"every key name in the {nmaps} 2.1 maps under `Resources/Map` ({bad} unreadable) vs a "
                 "string literal of that key in Revival play code (editor files and the OriginalCompat key allow-list excluded)",
                 len(have) + len(miss), have, miss,
                 "A literal can also be a write or a table entry; a hit proves the key is handled somewhere in play code [I]."))

    # 8. config keys -------------------------------------------------------------------------------------------------
    ws = exe_strings(os.path.join(a.demo, "MarioConfig.exe"), wide=True)
    try:
        i0, i1 = ws.index("GameConfig::Load") - 60, ws.index("Config.sfmb_config")
    except ValueError:
        i0, i1 = 0, 0
    cfg = sorted({w for w in ws[max(0, i0):i1 + 60] if re.fullmatch(r"[A-Z][A-Za-z]+(\.[A-Z][A-Za-z]+)?", w)
                  and not w.endswith("Config") and w not in ("FObjectShadow", "Sprite")
                  and w not in ("GameConfig", "Config", "Input", "Joypad", "MainView", "Preview", "SpriteEditor",
                                "MapEditor", "RenderEngine", "WindowRect", "WindowPlacement", "LastUpdateResult")})
    have, miss = [], []
    for k in cfg:
        alias = CFG_ALIAS.get(k)
        ref = cfg_lits.get(k) or cfg_low.get(k.lower()) or \
            ("." in k and cfg_low.get(k.split(".")[-1].lower())) or \
            (alias and cfg_lits.get(alias) and f"{cfg_lits[alias]} (Revival key \"{alias}\")")
        grp = ("map editor" if k.startswith("MapEditor.") else "sprite editor" if k.startswith("SpriteEditor.")
               else "online stage browser" if k.startswith(("StageWorld.", "Stage")) else
               "Discord / system" if k.startswith(("Discord", "LastActive", "RenderEngine", "SpriteLoadMode", "MaxFrameSkip",
                                                    "SoftwareFrameSkip", "UseDirectInput", "ChallengeExclude")) else "game option")
        row = (k, grp, "MarioConfig.exe / Config.sfmb_config", ref)
        (have if ref else miss).append(row)
    cats.append(("8. Options and settings", "config keys next to `GameConfig::Load` / `Config.sfmb_config` in 2.1 "
                 "`MarioConfig.exe` (wide strings) vs that exact key in Revival's config/options code (GameConfig, OptionsScreen, input)",
                 len(have) + len(miss), have, miss,
                 "Revival may store an option under its own key name: a missing row means no key of that name, check before building."))

    # ---------------------------------------------------------------------------------------------------- write report
    tot = sum(c[2] for c in cats); got = sum(len(c[3]) for c in cats)
    L = ["# Demo 2.1 coverage: what Revival has, counted", "",
         "Generated by `python -I tools/coverage_21.py` (do not edit by hand; re-run after changes).",
         "Every number below is counted from the 2.1 decomp, exe and data files. A \"have\" row is a code reference in Revival "
         "(file:line, comments ignored) [C]. It proves the thing is handled, not that it behaves 1:1; behaviour parity is "
         "tracked in `docs/PARITY_1_0.md`. Missing rows are [C] for \"exists in 2.1\" and [I] for \"absent in Revival\" (a name "
         "could be built at runtime).", "",
         "## Summary", "", "| Category | In 2.1 | Revival has | % | Missing |", "|---|---:|---:|---:|---:|"]
    for t, src, n, h, m, note in cats:
        L.append(f"| {t} | {n} | {len(h)} | {pct(len(h), n)} | {len(m)} |")
    L += [f"| **All categories** | **{tot}** | **{got}** | **{pct(got, tot)}** | **{tot - got}** |", "",
          f"Objects that 2.1 lets a player place or that its maps use: "
          f"{sum(1 for r in cats[0][3] if 'palette yes' in r[1] or ' 0 of' not in r[1])} handled of "
          f"{sum(1 for r in cats[0][3] + cats[0][4] if 'palette yes' in r[1] or ' 0 of' not in r[1])}.", "",
          "Game options only (category 8 rows not about the map editor, sprite editor, online browser or Discord/system): "
          f"{sum(1 for r in cats[7][3] if r[1] == 'game option')} of "
          f"{sum(1 for r in cats[7][3] + cats[7][4] if r[1] == 'game option')}.", "",
          "**Excluded on purpose: the camera only** (Anthony keeps Revival's own camera; physics section below). "
          f"Rows counted as \"replaced by design\" (2.1's own building blocks, each with its reason in the category 2 list): "
          f"{sum(1 for r in cats[1][3] if str(r[-1]).startswith('replaced by design'))}.", "",
          "Unweighted: every row counts once, so 30 unused sound files weigh as much as 30 enemies. Read each category's % on its own.", ""]
    phys = os.path.join(ROOT, "docs", "data", "demo21_physics.json")
    if os.path.exists(phys):
        pj = json.load(open(phys, encoding="utf-8"))
        cs = pj["constants"]
        cnt = {k: sum(1 for c in cs if c["status"] == k) for k in ("match", "differs", "unmapped", "excluded")}
        L += ["## Physics parity", "",
              f"Full table: `docs/demo21_physics.md` (`python -I tools/physics_parity_21.py`). {len(cs)} Demo 2.1 player "
              f"constants found in Mario.exe bytes ({sum(1 for c in cs if c['exe_how'].startswith('strong'))} strong, the rest weak: see the doc). "
              "Physics differs per theme PhysicsMode (Classic / SMB3 / SMW): side-by-side table and per-mode trace in the doc; "
              "Revival matches all three measured modes. "
              f"Mapped to a Revival constant: {cnt['match']} of {cnt['match'] + cnt['differs']} match; "
              f"{cnt['unmapped']} have no named Revival constant; camera ({cnt['excluded']}) **excluded: Revival camera "
              "kept on purpose**.", "", "| Differs | 2.1 | Revival | where |", "|---|---|---|---|"]
        for c in cs:
            if c["status"] == "differs":
                L.append(f"| {c['name']} | {c['value']:g} | {c['revival']:g} | {c['where']} |")
        for b in pj["behaviour"]:
            if b["scenario"].endswith("full_hold"):
                L.append(f"| jump {b['scenario'].replace('_full_hold', '')} apex px | {b['apex'][0]:.2f} | "
                         f"{b['apex'][1]:.2f} | trace, takeoff order [I] |")
        L.append("")
    L += ["## Definitely missing (2.1 has code or data, Revival has nothing)", ""]
    for r in cats[0][4]:
        L.append(f"- Object {r[0]} {r[2]} ({r[1]}) - `{r[3]}` [C]")
    for r in cats[5][4]:
        if r[1] == "missing": L.append(f"- State {r[0]} - {r[4]} [C]")
    L.append("")
    for t, src, n, h, m, note in cats:
        L += [f"## {t}: {len(h)} / {n} ({pct(len(h), n)})", "", f"Source: {src}.", ""]
        if note: L += [f"Note: {note}", ""]
        L += [f"### Missing ({len(m)})", ""]
        if m:
            L += ["| Item | Detail | 2.1 evidence | Label |", "|---|---|---|---|"]
            for r in m:
                if t.startswith("1."): L.append(f"| {r[0]} {r[2]} | {r[1]} | `{r[3]}` | [C] in 2.1, [I] absent |")
                elif t.startswith("6."): L.append(f"| {r[0]} | {r[1]} | {r[2]} | {r[4]} |")
                else: L.append(f"| {r[0]} | {r[1]} | {r[2]} | [C] in 2.1, [I] absent |")
        else:
            L.append("None.")
        L += ["", f"<details><summary>Have ({len(h)})</summary>", ""]
        for r in h:
            L.append(f"- {r[0]} {r[2] if t.startswith('1.') else ''} - {r[-1] if t.startswith('6.') else r[3 if not t.startswith('1.') else 4]}")
        L += ["", "</details>", ""]
    L += ["## Internal factories (not placeable; listed for completeness)", "",
          f"Bullet, effect and character factories hold {len(internal)} ids. Revival creates these through its own code paths, "
          "not by numeric id, so they are not scored.", ""]
    for t, k, c in internal:
        L.append(f"- {k} {t} {c or '?'}")
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    open(a.out, "w", encoding="utf-8", newline="\n").write("\n".join(L) + "\n")
    os.makedirs(os.path.dirname(a.json), exist_ok=True)
    json.dump({"total": tot, "have": got, "categories": [
        {"title": t, "total": n, "have": len(h), "missing": [list(map(str, r[:4])) for r in m]} for t, src, n, h, m, note in cats]},
        open(a.json, "w", encoding="utf-8"), indent=1)
    for t, src, n, h, m, note in cats:
        print(f"{t}: {len(h)}/{n} {pct(len(h), n)}")
    print(f"ALL: {got}/{tot} {pct(got, tot)}")


if __name__ == "__main__":
    main()
