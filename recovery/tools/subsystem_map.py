"""Bucket Ghidra-exported functions into subsystems by class name.

Usage: python -I subsystem_map.py <export dir> <out.md>
Reads functions.tsv (from ExportRecovery.java). Writes a markdown summary plus <export dir>/subsystems.tsv.
Classification is by name pattern only. Functions in `_global` (no RTTI class) stay "unassigned" until traced by xrefs.
"""
import sys, csv, re, collections, os

# order matters: first match wins
RULES = [
    ("library/runtime", r"^(std|Concurrency|__crt|ATL|_|CMFC|CWnd|CWin|CDialog|CFrame|COle|CArchive|CString|CObject|CCmd|Gdiplus|type_info|exception|bad_|AFX|C[A-Z][a-z]+(Ctrl|Wnd|Bar|Button|Menu|Dialog|Doc|View|List|Map|Array|File|Image|Edit))"),
    ("third-party", r"^(curl|NaCurl|Json|discord|FMOD)"),
    ("network/online", r"^(Server|Transaction|Updater|UpdateVisualizer|Stage(Meta|Comment|Moderator|Record|Tag)|Discord|PCInfo|DemoServerRpc|NaDiscord)"),
    ("game states", r"^GameState"),
    ("player/characters", r"^(Mario|Luigi|Peach|Toad|Player|ControllableObject|CostumeCharacter|NyleLuigi|.*CharacterDefine|SuitItemBase|.*Suit$|RaccoonTail|WeaponOwner)"),
    ("physics/collision", r"^(Physics|PhysicalProperties|Collider|Camera|CameraBoundary)"),
    ("enemies", r"^(Enemy|Goomba|Galoomba|Goombrat|Goombud|Koopa|Turtle|RedTurtle|RedKoopa|Spiny|Buzzy|HelmetBuzzy|Bloober|Blooper|Boo|Eerie|Bobomb|Lakitu|Hammer|Boomerang|Fire(Bro|Brothers)|Sledge|Ice(Bro)|Heavy|Piranha|JumpingPiranha|Podoboo|Thwomp|DryBone|DryBowser|Bowser|BoomBoom|Wiggler|ChainChomp|MontyMole|MagiKoopa|Cheep|RedCheep|FishBone|BulletBill|BanzaiBill|Rex|CharginChuck|Pokey|SpikeTop|RockyWrench|Grinder|Bumper|Skewer|FireBar|RotoDisc|BallNChain|CustomEnemy|MetaEnemy|PixelArtMetaEnemy|Boulder)"),
    ("items/powerups", r"^(Item|Mushroom|Mushroom1UP|GiantMushroom|PoisonMushroom|RottenMushroom|MysteryMushroom|WeirdMushroom|PropellerMushroom|SuperLeaf|SuperStar|FireFlower|IceFlower|CloudFlower|BoomerangFlower|BubbleFlower|FlowerItemBase|.*Coin|Heart|HeartContainer|Moon3UP|MagicOrb|PSwitch|PowBlock|.*PowBlock|DoorKey|SpringBall|Spring|Trampolin|Crate|ThrownCoin|CloudItem)"),
    ("map objects/blocks", r"^(MapObject|Block|FlipBlock|DonutBlock|LightBlock|BossBridge|Bridge|SkyBridge|Pipe|Door|Vine|ConveyorBelt|OneWayWall|InvisibleOneWayWall|CheckPointFlag|FlagPole|Goal|LoopGate|Loop|Platform|OnOffButton|MusicBlock|ClawShot|Magnet|Burner|Cannon|BillBlaster|BanzaiBillBlaster|Clock|Wind|Rain|Snow|Vortex|Bubble|SignArrow|StartPointSignArrow|WarpZone|BoundaryWarp|CraftedCloud|FollowingCloud|Cloud$|Stretch)"),
    ("vehicles", r"^(Vehicle|Yoshi|ClownCar|GoombaShoe|ShoeSmoke)"),
    ("projectiles", r"^(Bullet|FireBall|IceBall|Throwing|Boomerang$|CannonBall|BowserFire|YoshiFire|MagicBlast|Wrench|BaseBall|RugbyBall)"),
    ("effects", r"^(Effect)"),
    ("backgrounds/themes", r"^(Background|Bg|Theme|GameTheme|CustomTheme)"),
    ("events/generators", r"^(Event|ObjectGenerator|EnemyGenerator|SpeechPoint|NonPlayerCharacter|NpcSprite|Princess|PixelArtNPC)"),
    ("factories", r"Factory"),
    ("rendering", r"^(Render|Sprite|DirectX|OpenGL|NaCustomTexture|NaImage|PixelArt|Texture)"),
    ("audio", r"^(Sound|BGM|FMod|BassManager|SoundEffect)"),
    ("input", r"^(Input|DirectInput|Controller|JoypadConfig|NaInputCommand|ReplayController)"),
    ("UI", r"^(UI|StageIntroVisualizer)"),
    ("core/game", r"^(Game$|GameConfig|GameObject|Stage$|StagePack|ResourceHolder|CacheManager|FrameSkipper|NaFrameSkipper|PlayTime|UserProfile|Util|NaString|NaException|NaLogger|Logger|NaProperty|NaProgramProtector|NaEncrypted|SubConfig|.*Config$)"),
]

def classify(ns):
    if ns == "_global":
        return "unassigned (_global)"
    top = ns.split("::")[0]
    for name, pat in RULES:
        if re.search(pat, top):
            return name
    return "other game classes"

def main(export_dir, out_md):
    rows = list(csv.DictReader(open(os.path.join(export_dir, "functions.tsv"), encoding="utf-8", errors="replace"), delimiter="\t"))
    by = collections.defaultdict(lambda: {"funcs": 0, "bytes": 0, "classes": collections.Counter()})
    with open(os.path.join(export_dir, "subsystems.tsv"), "w", encoding="utf-8") as w:
        w.write("address\tsubsystem\tnamespace\tname\tsize\n")
        for r in rows:
            s = classify(r["namespace"])
            b = by[s]; b["funcs"] += 1; b["bytes"] += int(r["size"]); b["classes"][r["namespace"]] += 1
            w.write(f"{r['address']}\t{s}\t{r['namespace']}\t{r['name']}\t{r['size']}\n")
    with open(out_md, "w", encoding="utf-8") as o:
        o.write(f"# Subsystem map — {os.path.basename(export_dir)}\n\n")
        o.write("Classified by RTTI class name (pattern rules in `tools/subsystem_map.py`). Original addresses are in `export/<build>/subsystems.tsv`.\n\n")
        o.write("| Subsystem | Classes | Functions | Code bytes |\n|---|---|---|---|\n")
        for s, b in sorted(by.items(), key=lambda kv: -kv[1]["bytes"]):
            o.write(f"| {s} | {len(b['classes'])} | {b['funcs']} | {b['bytes']:,} |\n")
        for s, b in sorted(by.items()):
            if s.startswith(("library", "unassigned")): continue
            o.write(f"\n## {s}\n\n")
            o.write(", ".join(f"`{c}` ({n})" for c, n in b["classes"].most_common()) + "\n")
    print(open(out_md, encoding="utf-8").read()[:3500])

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
