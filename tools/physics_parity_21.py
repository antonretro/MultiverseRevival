"""Physics parity: Demo 2.1 player movement constants vs Multiverse Revival, checked by script.

Inputs
  docs/data/phys_reference_21.json  89 constants (name, Mario.exe address, value, decomp line) + predicted trajectories
                                    built from the Demo 2.1 formulas (docs/accuracy/work/phys, Dec 6 audit).
  Mario.exe (Demo 2.1)              every constant is re-read from the exe bytes at its address (pefile); a row whose
                                    bytes do not match the reference value is flagged "exe?".
  docs/data/phys_trace_21.jsonl     Revival's real Player run through the same scenarios (tools/physics_trace_21.cpp).
  game/...                          the Revival constant each row maps to, found by regex; value + file:line.

Output: docs/demo21_physics.md and docs/data/demo21_physics.json. Camera rows are reported but excluded on purpose
(Revival's camera is kept; never change it for parity).

Run: python -I tools/physics_parity_21.py [--exe path/to/Mario.exe]
"""
import json, re, struct, sys, os, argparse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.environ.get("MVR_DEMO21_EXE", os.path.join(os.environ.get("USERPROFILE", ""), "Downloads", "SFMB-DEMO2.1", "Mario.exe"))  # or --exe
TOL = 1e-4

# ---------- Mario.exe bytes ----------
class Exe:
    def __init__(self, path):
        import pefile
        self.pe = pefile.PE(path, fast_load=True)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase

    def read(self, va, n):
        try:
            return self.pe.get_data(va - self.base, n)
        except Exception:
            return b""

FUNCS = os.environ.get("MVR_DEMO21_FUNCS") or next(
    (p for p in (os.path.join(ROOT, "recovery", "export", "MarioDemo21", "functions.tsv"),
                 "E:/mvr_decomp/export/MarioDemo21/functions.tsv") if os.path.exists(p)), "")

def load_funcs():
    sizes = {}
    if os.path.exists(FUNCS):
        for line in open(FUNCS, encoding="utf-8", errors="replace"):
            f = line.split("\t")
            if len(f) > 3 and f[3].isdigit():
                sizes[int(f[0], 16)] = int(f[3])
    return sizes

def imm8_hits(body, fstart, imm, label):
    """push imm8 (6a ib) and the 83 /r ib group (cmp/add/sub r/m32, imm8), with the ModRM/SIB/disp decoded."""
    hits = []
    for k in range(len(body) - 2):
        if body[k] == 0x6A and body[k + 1] == imm:
            hits.append((fstart + k + 1, label))
        elif body[k] == 0x83:
            modrm = body[k + 1]
            mod, rm = modrm >> 6, modrm & 7
            n = k + 2
            if mod != 3 and rm == 4:
                n += 1
            n += {0: 4 if rm == 5 else 0, 1: 1, 2: 4, 3: 0}[mod]
            if n < len(body) and body[n] == imm:
                hits.append((fstart + n, label))
    return hits

def verify(exe, addr, value, decomp, sizes):
    """Re-read the constant from Mario.exe. .rdata rows: the f32/f64 at the VA, and the function must reference
    that VA. Immediate rows: the immediate's bytes inside the decomp function's byte range (the address in the
    reference is approximate; the address found is reported). Returns (ok, how, found_va)."""
    m = re.match(r"0x([0-9a-f]+)(?: \(imm (-?)(0x[0-9a-f]+|\d+)\))?", addr, re.I)
    va = int(m.group(1), 16)
    fm = re.search(r"FUN_([0-9a-f]{8})", decomp)
    fstart = int(fm.group(1), 16) if fm else None
    fsize = sizes.get(fstart, 0x400) if fstart else 0  # unknown size: stay near the start
    body = exe.read(fstart, fsize) if fstart else b""
    if m.group(3) is None:  # .rdata float/double
        b = exe.read(va, 8)
        if len(b) < 8:
            return False, "unreadable", None
        f32 = struct.unpack("<f", b[:4])[0]
        f64 = struct.unpack("<d", b)[0]
        kind = "f32" if abs(f32 - value) < TOL else "f64" if abs(f64 - value) < TOL else None
        if not kind:
            return False, f"read {f32:g}", None
        used = struct.pack("<I", va) in body
        return True, ("strong: " if used else "weak: ") + f"{kind} @0x{va:08x}" + (", referenced by FUN" if used else ", not referenced in FUN"), va
    imm = int(m.group(3), 0)
    if m.group(2):
        imm = (-imm) & 0xFFFFFFFF
    if imm > 0xFFFF or (isinstance(value, float) and not float(value).is_integer()):
        f = struct.unpack("<f", struct.pack("<I", imm & 0xFFFFFFFF))[0]
        if abs(f - value) > TOL:
            return False, f"imm is {f:g}", None
    elif imm != int(value):
        return False, f"imm is {imm}", None
    hits = []
    p4 = struct.pack("<I", imm)
    i = body.find(p4)
    while i >= 0:
        hits.append((fstart + i, "imm32"))
        i = body.find(p4, i + 1)
    if not hits and imm < 0x81:
        hits = imm8_hits(body, fstart, imm, "imm8")
        if not hits and imm > 0:  # "x < N" compiled as "cmp x, N-1; ja"
            hits = imm8_hits(body, fstart, imm - 1, f"imm8 {imm-1} (cmp/ja = < {imm})")
    if not hits:
        return False, "imm not in FUN", None
    best = min(hits, key=lambda h: abs(h[0] - va))
    # strong: a full 32-bit immediate within 0x40 bytes of the reference address; anything else only shows that a
    # constant with that value occurs in the function (weak)
    grade = "strong" if best[1] == "imm32" and abs(best[0] - va) <= 0x40 else "weak"
    return True, f"{grade}: {best[1]} @0x{best[0]:08x} in FUN_{fstart:08x} ({abs(best[0]-va):#x} from ref)", best[0]

# ---------- Revival source ----------
def src(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace") as f:
        return f.read().split("\n")

NUM = r"(-?[0-9]*\.?[0-9]+)f?"

def struct_field(rel, struct_name, field):
    lines = src(rel)
    inside = False
    for i, l in enumerate(lines):
        if re.match(rf"\s*struct {struct_name}\b", l):
            inside = True
        elif inside and re.match(r"\s*};", l):
            return None
        elif inside:
            m = re.search(rf"\b{field}\s*=\s*{NUM}", l)
            if m:
                return float(m.group(1)), f"{rel}:{i+1}"
    return None

def char_override(name, field):
    rel = "game/physics/Physics.h"
    lines = src(rel)
    on = False
    for i, l in enumerate(lines):
        if f'name == "{name}"' in l:
            on = True
            continue
        if on and ("} else" in l or re.match(r"\s*}\s*$", l)):
            return None
        if on:
            m = re.search(rf"p\.{field}\s*=\s*(?:\w+\s*\?\s*{NUM}\s*:\s*)?{NUM}", l)
            if m:
                return float(m.group(m.lastindex)), f"{rel}:{i+1}"
    return None

def grep(rel, pattern):
    for i, l in enumerate(src(rel)):
        code = l.split("//")[0]
        m = re.search(pattern, code)
        if m:
            return float(m.group(1)), f"{rel}:{i+1}"
    return None

PH = "game/physics/Physics.h"
STRUCTS = {"Mario": "PhysicalProperties", "Base": "PhysicalProperties", "Ground": "GroundRules",
           "Air": "AirRules", "Jump": "JumpRules", "Water": "WaterRules"}
RENAME = {"Water.maxFallScale": "maxScale"}
# rows whose Revival value lives outside Physics.h: (file, regex with the value in group 1, transform note)
EXPLICIT = {
    "Ground.pMeterMax": ("game/player/Player.h", r"kPMeterMax\s*=\s*(\d+)"),
    "Friction.iceBlock": ("game/player/Player.h", r"kIceGrip\s*=\s*" + NUM),
    "Wall.slideVy": ("game/player/Player.h", r"kWallSlideSpeed\s*=\s*" + NUM),
    "Wall.kickVx": ("game/player/Player.h", r"kWallKickSpeed\s*=\s*" + NUM),
    "Wall.kickHoldTicks": ("game/player/Player.h", r"kWallLockTicks\s*=\s*(\d+)"),
    "Hitbox.duckHeight": ("game/player/Player.h", r"kCrouchHeight\s*=\s*" + NUM),
    "Collision.headCornerMin": ("game/player/Player.h", r"fabs\(d\)\s*<\s*" + NUM),
    "Collision.headCornerMax": ("game/player/Player.h", r"fabs\(d\)\s*<\s*" + NUM + r"\)\s*slide"),
    "Water.swimMaxFrog": ("game/player/Player.cpp", r"frog_\s*\?\s*" + NUM + r"\s*:\s*water_\.swimMax"),
    "Timer.framesPerUnit": ("game/states/LevelViewer.cpp", r"\+\+timeTicks_\s*>=\s*(\d+)"),
    "Timer.hurryUpThreshold": ("game/states/LevelViewer.cpp", r"timeLeft_\s*==\s*(\d+)\)\s*\{\s*hurryUp_"),
    "GameState.loseHpFreezeFrames": ("game/player/HealthPoint.h", r"kLoseHpTicks\s*=\s*(\d+)"),
    "Star.musicRestoreTicks": ("game/player/Contact.h", r"kStarMusicEnds\s*=\s*(\d+)"),
    "Goal.goalBoxHoldFrames": ("game/objects/GoalSequence.h", r"kGoalBoxTallyDelay\s*=\s*(\d+)"),
    "Goal.fireworkIntervalFrames": ("game/objects/GoalSequence.h", r"kFireworkInterval\s*=\s*(\d+)"),
}
# weak byte matches upgraded by reading the decomp line by hand (the decompiler shows the operation itself)
HAND = {
    "Timer.framesPerUnit": "_global.c:322231 `if (frames % 0x18 == 0) time--`",
    "Goal.fireworkIntervalFrames": "_global.c:429394 `(tick - start) % 0x1e == 0` spawns a firework",
    "Timer.hurryUpThreshold": "_global.c:322194 `time < 0x65` (exe: cmp 0x64; ja)",
}
LABELS = {
    "Wall.slideVy": "Revival's clamp is marked (ours) in Player.cpp: a design choice to confirm with Anthony, not just a bug",
    "Goal.fireworkIntervalFrames": "Revival value is tagged [I] in the source: inferred vs confirmed",
    }
# Revival compares differently but means the same: value -> value the 2.1 row should equal
EQUIV = {"Timer.hurryUpThreshold": (lambda v: v + 1, "Revival fires at ==100 counting down = 2.1's <101")}

def revival(name):
    group, field = name.split(".", 1)
    if name in EXPLICIT:
        return grep(*EXPLICIT[name])
    if group in ("Luigi", "Toad"):
        return char_override(group, field)
    if group in STRUCTS:
        return struct_field(PH, STRUCTS[group], RENAME.get(name, field))
    return None

# ---------- behaviour check ----------
def behaviour(ref):
    path = os.path.join(ROOT, "docs/data/phys_trace_21.jsonl")
    if not os.path.exists(path):
        return []
    rev = {}
    for line in open(path):
        if line.strip():
            d = json.loads(line)
            if "name" in d:
                rev[d["name"]] = d
    preds = {p["name"]: p for p in ref["predictions"]} if isinstance(ref["predictions"], list) else ref["predictions"]
    rows = []
    for name, p in preds.items():
        r = rev.get(name)
        if not r:
            continue
        pf = [f["y"] for f in p["frames"]]
        rf = [f[1] for f in r["frames"]]
        n = min(len(pf), len(rf))
        maxdy = max(abs(pf[i] - rf[i]) for i in range(n)) if n else 0
        first = next((i + 1 for i in range(n) if abs(pf[i] - rf[i]) > 0.01), None)
        rows.append({
            "scenario": name,
            "apex": (p["apex_height_px"], r["apex_height_px"]),
            "apex_tick": (p["apex_tick"], r["apex_tick"]),
            "air": (p["airtime_ticks"], r["airtime_ticks"]),
            "dist": (p["horizontal_distance_px"], r["horizontal_distance_px"]),
            "max_dy": maxdy, "first_diff_tick": first,
            "tick1": (pf[0] if pf else None, rf[0] if rf else None),
        })
    return rows

# ---------- per PhysicsMode ----------
# ThemeSettings "PhysicsMode" ("" / "SMB3" / "SMW") -> ThemeSetting+0x154 = 0/1/2 (FUN_005bcad0). Every rule that reads it,
# with the effective value per mode built from the constants above. "classic pack" (Classic levels) is a different
# switch (stage pack), not PhysicsMode.
MODE_RULES = [  # (rule, 2.1 source, Classic, SMB3, SMW, Revival file:line regex)
    ("Walk decel (no input)", "005d80a0: DecelWalk x 0.725 in SMB3", "0.075", "0.054375", "0.075", "smb3Decel"),
    ("Skid push per tick", "005dbb70: AccelSkid x 0.6 in SMB3", "0.2", "0.12", "0.2", "smb3Skid"),
    ("Backward drift: skid above", "005d80a0", "1.25", "2.5", "1.25", "smb3DriftSkid"),
    ("Turn (press back): skid above", "005d80a0", "1.0", "2.0", "1.0", "smb3TurnSkid"),
    ("Air max speed, normal jump (not classic pack)", "005e42d0: x1.5 in SMW", "1.25", "1.25", "1.875", "smwFactor"),
    ("Air max speed, spin jump", "005e42d0", "1.1", "1.1", "1.65", "smwFactor"),
    ("Air accel", "005e42d0: (0.08 - |vx|/100), x1.5 in SMW", "0.08-|vx|/100", "same", "x1.5", "smwFactor"),
    ("Air steering turns Mario to the held side", "005e42d0 (+0xf0 facing flag)", "no", "yes", "yes", "PhysicsMode::Classic\\) \\{"),
    ("Air reverse factor", "005e42d0: [0x70] Classic, [0x71] SMB3/SMW; after the turn above it never applies in SMB3/SMW (same in Revival)", "1.0", "1.25 (unused)", "1.25 (unused)", "goBackOnAirFactorFree"),
    ("Walk max in water", "005d80a0 (not frog)", "1.5 / 1.5 = 1.0", "1.5 x 0.5 = 0.75", "1.5 / 2.5 = 0.6", "walkDivSMW"),
    ("Sink gravity scale in water", "swim state 005de020", "0.75", "0.4", "0.35", "sinkSMW"),
    ("Swim stroke vy", "005d2b50 case 0x16", "-2.0 always", "up -1.6 / down -0.75 / else -1.43; on the bottom up -2.5", "same as SMB3", "strokeNeutral"),
]

# PhysicsMode also changes objects (not the player). [C]: the code was read; classes from Mario.exe vtables + RTTI.
MODE_OBJECTS = [
    ("Underwater gravity (ApplyGravity scale when vfunction +0x430 says in water)",
     "FUN_005661b0 _global.c:264037 (shared object fall: DryBowserFire, BowserFire, DryBowserBone, ThrowingHammer, ...); "
     "FUN_00492de0 :102947 (Goombud, Galoomba); FUN_004a2c00 :114761 (Boulder); FUN_004a4150 :115703 (RugbyBall)",
     "unchanged", "0.45", "0.35"),
    ("Yoshi walk speed", "FUN_00506dd0 _global.c:189342 (Yoshi, YoshiRed, YoshiBlue, YoshiYellow)", "x1", "x0.6", "x1"),
]

# ThemeSettings keys (FUN_005c3e80 registers them at ThemeSetting+offset; the game reads them as
# stage+0xc0 -> +0x298 -> ThemeSetting). Readers traced 2026-12-14; [C] read in code, [I] inferred.
THEME_KEYS = [  # key, offset, 2.1 reader, effect, class
    ("PhysicsMode", "0x140 -> int 0x154", "FUN_005bcad0 :331300 parse; readers in the two tables above", "player ground/air/water rules, object underwater gravity, Yoshi speed [C]", "gameplay"),
    ("SupportedPowerUps", "0x74", "reader not traced (not via the 0x298 chain)", "which power-ups the style offers [I]", "gameplay"),
    ("SupportedCharacters", "0x88", "reader not traced", "which characters the style offers [I]", "gameplay"),
    ("UnsupportedTypes", "0x1d0", "reader not traced", "object types the style hides/forbids [I]", "gameplay"),
    ("UseChainSpriteSizeForBallNChainGap", "0x18b", "FUN_0049b700 :108955", "Ball 'n' Chain link spacing from the sprite size instead of a fixed 16 [C]", "gameplay (hit area)"),
    ("FixBumpyGroundContactPoints", "Theme +0x190", "registered only (FUN_005c4510 :337180), no reader found", "slope/bumpy ground contact points [I]", "gameplay if used"),
    ("Environment", "Theme +0x48", "no reader found", "level environment [I]", "unresolved"),
    ("MarioSpriteVersion", "0xac", "FUN_005e7aa0 :362831, FUN_00606e70 :388271, FUN_005d5110 :349903", "sprite layout; below 2 also turns off one object-type-3 check in 005e7aa0 [C]", "mostly cosmetic"),
    ("MarioMinimumSpeedForRun", "0xb0", "FUN_00658ff0 :453260, FUN_0065c460 :456096", "speed at which the run frames show [C]", "animation"),
    ("ForceRoughMovement", "0x138", "FUN_0058ee50 :294335", "rough movement draw path; user option +0xc8 (0 off, 2 on, else theme) [C read, I effect]", "render/perf"),
    ("RenderSkipDivisor", "0x134", "FUN_0058ee50 :294325", "draw every Nth frame unless the user option overrides [C]", "render"),
    ("FlickerSafeSpriteCount", "0x13c", "FUN_0058ee50 :294346", "sprite flicker limit; user option 0 / 196 / theme [C]", "render"),
    ("WarningForPlayer", "0x19c", "reader not traced", "warning text shown to the player [I]", "UI"),
    ("UseClimbBackForVine, ClassicWaterAnimationStyle, DisableHelmetWobble, GradationLightInDarkStage, ObjectShadow, *SpriteVersion, UsePipeSprite, UseLiquidSprite, MarioUsesSameSpeedForRunAnimation", "various", "FUN_005e7760 :362623 (vine), FUN_005965a0 :300187 (water anim), FUN_0061c450 :405667 (helmet wobble), FUN_00642a00 :435632 (dark-stage light), FUN_005959f0 :299463 (shadow), FUN_0055ff30 :260004 (sprite versions)", "art, animation or lighting only [C]; MarioUsesSameSpeedForRunAnimation has no reader found [I]", "cosmetic"),
]

def theme_keys_section():
    L = ["\n## ThemeSettings keys that change gameplay (and the rest)\n",
         "Revival column: first non-editor reader of the key name in game/ engine/ app/ (`-` = Revival never reads it).\n",
         "| key | offset | 2.1 reader (_global.c line) | what it does | kind | Revival |", "|---|---|---|---|---|---|"]
    import glob
    files = [f for d in ("game", "engine", "app") for f in glob.glob(os.path.join(ROOT, d, "**", "*.*"), recursive=True)
             if f.endswith((".cpp", ".h")) and os.sep + "editor" + os.sep not in f]
    texts = {f: open(f, encoding="utf-8", errors="replace").read().split("\n") for f in files}
    for key, off, rd, eff, kind in THEME_KEYS:
        hit = "-"
        if "," not in key:
            for f, lines in texts.items():
                for i, l in enumerate(lines):
                    if f'"{key}"' in l.split("//")[0]:
                        hit = os.path.relpath(f, ROOT).replace(os.sep, "/") + f":{i+1}"; break
                if hit != "-": break
        else:
            hit = "n/a"
        L.append(f"| {key} | {off} | {rd} | {eff} | {kind} | {hit} |")
    return L

def mode_section(trace_modes):
    L = ["\n## Physics per theme PhysicsMode (Classic / SMB3 / SMW)\n",
         "2.1 does **not** give every theme the same physics. ThemeSettings `PhysicsMode` (\"\" / \"SMB3\" / \"SMW\") is parsed by "
         "`FUN_005bcad0` into ThemeSetting+0x154 = 0 / 1 / 2, and the rules below read it. Everything not listed is the "
         "same in all three modes (jump speeds, gravity, run speeds, P-meter, wall, timer). The classic pack (Classic "
         "levels) is a separate switch: max run 3.0, Classic air accel 0.05 / max 1.0.\n",
         "| rule | 2.1 source | Classic | SMB3 | SMW | Revival |", "|---|---|---|---|---|---|"]
    for rule, srcd, a, b, c, rx in MODE_RULES:
        hit = None
        for rel in ("game/physics/Physics.h", "game/player/Player.cpp"):
            for i, l in enumerate(src(rel)):
                if re.search(rx, l.split("//")[0]):
                    hit = f"{rel}:{i+1}"; break
            if hit: break
        L.append(f"| {rule} | {srcd} | {a} | {b} | {c} | {hit or 'not found'} |")
    if trace_modes:
        exp = {"Classic": dict(decel=0.075, skid=-0.2, water=1.0, stroke=-2.0, airmax=1.25, back=1.0, smw=1.0),
               "SMB3": dict(decel=0.054375, skid=-0.12, water=0.75, stroke=-1.43, airmax=1.25, back=1.0, smw=1.0),
               "SMW": dict(decel=0.075, skid=-0.2, water=0.6, stroke=-1.43, airmax=1.875, back=1.0, smw=1.5)}
        L += ["\n### Measured: Revival's real `Player::tick` in each mode vs the 2.1 value\n",
              "From `tools/physics_trace_21.cpp`. Air max and water walk speed overshoot the cap by up to one accel step "
              "(the add happens while below the cap; the 2.1 code in 005e42d0 does the same), so they get a 0.07 tolerance; the rest are exact.\n",
              "| mode | walk decel 2.1 / Rev | skid push | air max (no run) | air reverse at vx | water walk | stroke vy (bottom, no Up) | all match |",
              "|---|---|---|---|---|---|---|---|"]
        for t in trace_modes:
            e = exp[t["mode"]]
            back_exp = -e["back"] * (0.08 - abs(t["air_back_v"]) / 100) * e["smw"]
            ok = (abs(t["decel"] - e["decel"]) < 1e-4 and abs(t["skid"] - e["skid"]) < 1e-4
                  and abs(t["stroke_vy"] - e["stroke"]) < 1e-4 and abs(t["air_back"] - back_exp) < 1e-4
                  and 0 <= t["air_max"] - e["airmax"] < 0.07 and abs(t["water_walk_max"] - e["water"]) < 0.07)
            L.append(f"| {t['mode']} | {e['decel']:.6g} / {t['decel']:.6g} | {e['skid']:.4g} / {t['skid']:.4g} | "
                     f"{e['airmax']:.4g} / {t['air_max']:.4g} | {back_exp:.5f} / {t['air_back']:.5f} (vx {t['air_back_v']:.3f}) | "
                     f"{e['water']:.3g} / {t['water_walk_max']:.3g} | {e['stroke']:.3g} / {t['stroke_vy']:.3g} | "
                     f"{'yes' if ok else '**no**'} |")
    L += ["\n### PhysicsMode on objects (not the player)\n", "Revival sets PhysicsMode on the player only "
          "(game/states/LevelViewer.cpp reads `PhysicsMode` into `player_.setPhysicsMode`), so these are **missing** (batch P6).\n",
          "| rule | 2.1 code (class) | Classic | SMB3 | SMW |", "|---|---|---|---|---|"]
    for rule, where, a, b, c in MODE_OBJECTS:
        L.append(f"| {rule} | {where} | {a} | {b} | {c} |")
    L.append("\nNot modelled in Revival [C 2.1, I meaning]: `005e42d0` multiplies the air max by 0.33 (f32 @0x00c325c0) "
             "when the object at +0x110 says so (its vfunction +0x3bc); which object that is (vehicle, carried item) is "
             "not traced yet. Batch P5.\n")
    return L

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=EXE, help="Demo 2.1 Mario.exe (or env MVR_DEMO21_EXE)")
    a = ap.parse_args()
    ref = json.load(open(os.path.join(ROOT, "docs/data/phys_reference_21.json")))
    exe = Exe(a.exe) if os.path.exists(a.exe) else None
    sizes = load_funcs()
    if not sizes:
        print("warning: no functions.tsv (set MVR_DEMO21_FUNCS); function scans stop 0x400 bytes in")
    rows = []
    for c in ref["constants"]:
        name, val = c["name"], c["value"]
        ok, how, found = verify(exe, c["address"], val, c["decomp"], sizes) if exe else (None, "exe not found", None)
        row = {"name": name, "value": val, "address": c["address"], "decomp": c["decomp"], "meaning": c["meaning"],
               "exe_ok": ok, "exe_how": how, "exe_va": f"0x{found:08x}" if found else None}
        if name.startswith("Camera."):
            row["status"] = "excluded"
            row["note"] = "excluded: Revival camera kept on purpose"
        else:
            r = revival(name)
            if r is None:
                row["status"] = "unmapped"
                row["note"] = "no named constant in Revival (check the code path by hand)"
            else:
                rv, where = r
                cmp = rv
                note = ""
                if name in EQUIV:
                    cmp = EQUIV[name][0](rv)
                    note = EQUIV[name][1]
                row.update(revival=rv, where=where, note=note,
                           status="match" if abs(cmp - float(val)) < TOL else "differs")
        rows.append(row)
    from collections import Counter
    dup = Counter(r["exe_va"] for r in rows if r["exe_va"] and "imm" in r["exe_how"])
    for r in rows:
        if r["exe_va"] in dup and dup[r["exe_va"]] > 1 and r["exe_how"].startswith("strong"):
            r["exe_how"] = "weak (same hit as another row): " + r["exe_how"][8:]
    for r in rows:
        if r["name"] in HAND and r["exe_ok"]:
            r["exe_how"] = "strong (read by hand): " + HAND[r["name"]] + "; bytes " + r["exe_how"].split(": ", 1)[-1]
    for r in rows:
        if r["name"] in LABELS:
            r["note"] = (r.get("note") + "; " if r.get("note") else "") + LABELS[r["name"]]
    beh = behaviour(ref)
    write(rows, beh, ref)

def fmt(v):
    if isinstance(v, float):
        return f"{v:.4g}"
    return str(v)

def write(rows, beh, ref):
    from collections import Counter
    cnt = Counter(r["status"] for r in rows)
    checked = [r for r in rows if r["status"] in ("match", "differs")]
    exe_ok = sum(1 for r in rows if r["exe_ok"])
    strong = sum(1 for r in rows if r["exe_ok"] and r["exe_how"].startswith("strong"))
    L = []
    L.append("# Physics parity: Demo 2.1 vs Revival\n")
    L.append("Generated by `python -I tools/physics_parity_21.py`. Every 2.1 value is re-read from Mario.exe at its address "
             "(the `exe` column); every Revival value is found in the source by regex (file:line). "
             "Nothing here is eyeballed.\n")
    L.append("## Summary\n")
    L.append(f"| | count |\n|---|---|\n| 2.1 constants | {len(rows)} |\n| found in Mario.exe bytes | {exe_ok}/{len(rows)} ({strong} strong, {exe_ok - strong} weak) |"
             f"\n| match | {cnt['match']} |\n| differs | {cnt['differs']} |\n| no named Revival constant | {cnt['unmapped']} |"
             f"\n| excluded (camera) | {cnt['excluded']} |\n")
    if checked:
        L.append(f"**Constants that map to a Revival constant: {cnt['match']}/{len(checked)} match "
                 f"({100*cnt['match']/len(checked):.1f}%).**\n")
    L.append("**strong** = the exact value at the stated .rdata address and referenced by the cited function, or a 32-bit "
             "immediate within 0x40 bytes of the stated instruction. **weak** = only a constant with that value somewhere in "
             "the function (small ints, far hits, or two rows on one hit): treat those 2.1 values as [I] until read by hand. "
             "The Differs table counts constants only; the jump-height difference is in the behaviour check.\n")
    L.append("Camera: **excluded: Revival camera kept on purpose.** Its rows are listed for reference only; never change "
             "the camera for parity.\n")
    L.append("## Differs\n")
    L.append("| constant | 2.1 | address | Revival | where | note |\n|---|---|---|---|---|---|")
    for r in rows:
        if r["status"] == "differs":
            L.append(f"| {r['name']} | {fmt(r['value'])} | {r['address']} | {fmt(r['revival'])} | {r['where']} | {r['meaning']}{'. ' + r['note'] if r.get('note') else ''} |")
    L.append("\n## Behaviour check (frame-by-frame trace vs the 2.1 formulas)\n")
    L.append("Revival trace: `tools/physics_trace_21.cpp` (the real `Player::tick`, flat floor, stage gravity 0.33) -> "
             "`docs/data/phys_trace_21.jsonl`. 2.1: the `predictions` in `phys_reference_21.json`, simulated from the "
             "decomp formulas (jump enter 005d2b50, jump state 005dbcb0, fall state 005ddbc0).\n")
    L.append("| scenario | apex px 2.1 / Rev | apex tick | airtime ticks | distance px | tick-1 y | max |dy| | first diff |\n|---|---|---|---|---|---|---|---|")
    for b in beh:
        tag = " (not 1:1, see below)" if "short_hop" in b["scenario"] else ""
        L.append(f"| {b['scenario']}{tag} | {b['apex'][0]:.2f} / {b['apex'][1]:.2f} | {b['apex_tick'][0]} / {b['apex_tick'][1]} | "
                 f"{b['air'][0]} / {b['air'][1]} | {b['dist'][0]:.1f} / {b['dist'][1]:.1f} | "
                 f"{b['tick1'][0]:.3f} / {b['tick1'][1]:.3f} | {b['max_dy']:.2f} | {b['first_diff_tick']} |")
    L.append("\nShort hop: the 2.1 prediction releases jump on the takeoff tick itself (hold 0); Revival's shortest tap is "
             "pressed for 1 tick, so its release halves the speed one tick later. That row is not a 1:1 comparison; "
             "the full-hold rows are.\n")
    if beh and any(b["first_diff_tick"] == 1 for b in beh):
        L.append("\nEvery jump differs from tick 1 by the takeoff order only: the 2.1 prediction applies gravity before the "
                 "move on the takeoff tick (tick-1 y = jumpSpeed + 0.375 x 0.33); Revival moves first (tick-1 y = jumpSpeed, "
                 "`game/player/Player.cpp` 'Move first, then gravity', marked *inferred order*). Same constants, same arc "
                 "shape, so every full jump peaks about 4 px higher in Revival and lands 0-2 ticks later (airtime counts ticks before the landing tick on both sides). **[I] on both "
                 "sides:** settle it with one decomp read of the per-frame order around the jump-enter (005d2b50) and the "
                 "move, then fix `Player::tick` if the prediction is right (batch P1 in docs/accuracy/demo21_batches.md).\n")
    tm = [json.loads(l) for l in open(os.path.join(ROOT, "docs/data/phys_trace_21.jsonl")) if '"mode"' in l] \
        if os.path.exists(os.path.join(ROOT, "docs/data/phys_trace_21.jsonl")) else []
    L += mode_section(tm)
    L += theme_keys_section()
    L.append("\n## All constants\n")
    L.append("| constant | 2.1 | address | exe | Revival | where | status |\n|---|---|---|---|---|---|---|")
    for r in rows:
        L.append(f"| {r['name']} | {fmt(r['value'])} | {r['address']} | {r['exe_how']} | "
                 f"{fmt(r.get('revival', '-'))} | {r.get('where', '-')} | {r['status']}{' - ' + r['note'] if r.get('note') else ''} |")
    out = os.path.join(ROOT, "docs/demo21_physics.md")
    open(out, "w", encoding="utf-8").write("\n".join(L) + "\n")
    json.dump({"constants": rows, "behaviour": beh}, open(os.path.join(ROOT, "docs/data/demo21_physics.json"), "w"), indent=1)
    print(f"{len(rows)} constants: in exe {exe_ok} (strong {strong}); match {cnt['match']}, differs {cnt['differs']}, "
          f"unmapped {cnt['unmapped']}, excluded {cnt['excluded']}")
    for r in rows:
        if r["status"] == "differs" or r["exe_ok"] is False:
            print(" ", r["name"], r["value"], "rev", r.get("revival"), r.get("where"), "exe:", r["exe_how"])
    for b in beh:
        print(" ", b["scenario"], "apex", b["apex"], "air", b["air"], "first diff", b["first_diff_tick"])

if __name__ == "__main__":
    main()
