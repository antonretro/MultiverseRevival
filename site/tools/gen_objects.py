"""Builds site/data/objects.js: every placeable thing on the original editor's palette, whether the rebuild handles it,
and how many levels (all three data folders) use it.

Run from the project root: python -I site/tools/gen_objects.py [--status-only]
Also writes game/editor/ObjectStatus.cpp (the editor greys out "todo" objects, marks "partial" ones); --status-only writes
just that file and skips the level scan (tools/ship.ps1 runs it before every build, so built objects light up).
"Done" = some .cpp under game/ or engine/ handles the type id (`case NNNN`, `== NNNN`, or a {NNNN, ...} table entry).
Tiles (palette types < 1000, and 256) are different: small numbers show up everywhere (costume tables, `== 4`), and art
or a collision entry alone is not behaviour. A tile counts as done only when TILE_BEHAVIOUR below names the code that
implements it AND that code is still in the file (the needle is searched for); everything else is "todo".
"""
import glob, json, os, re, sys, collections

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'recovery', 'tools'))
import sfmb_map, sfmb_json  # noqa: E402

pal = json.load(open(os.path.join(ROOT, 'docs', 'data', 'editor_palette.json'), encoding='utf-8'))
src = ''
lines_by_file = {}
for pat in ('game/**/*.cpp', 'game/**/*.h'):
    for f in glob.glob(os.path.join(ROOT, pat), recursive=True):
        rel = os.path.relpath(f, ROOT).replace('\\', '/')
        if rel.startswith('game/editor/') or 'MenuScreens' in rel or 'Levels' in rel:
            continue  # palette tables, property panels and menus name every id without making it work in play
        _txt = open(f, encoding='utf-8', errors='ignore').read()
        src += _txt
        lines_by_file[rel] = _txt.split(chr(10))
ids = set()
for rx in (r'case (\d{1,4})\b', r'== (\d{1,4})\b', r'\{\s*(\d{4})\s*,'):
    ids |= {int(x) for x in re.findall(rx, src)}

STATUS_ONLY = '--status-only' in sys.argv
levels = collections.Counter()
dirs = [] if STATUS_ONLY else [os.path.expandvars(r'%USERPROFILE%/Downloads/SFMB-DEMO2.1'), os.path.join(ROOT, 'recovery/data/v7.8'),
        os.path.join(ROOT, 'recovery/data/v5.22')]
for d in dirs:
    for f in glob.glob(os.path.join(d, 'Resources/Map/**/*'), recursive=True):
        if not f.endswith(('.map', '.sfmb_map')):
            continue
        try:
            raw = open(f, 'rb').read()
            j = json.loads(sfmb_json.decrypt(raw).decode('utf-8', 'replace')) if raw.startswith(b"Neoarc's Json Encrypted") else sfmb_map.load(f)
        except Exception:
            continue
        seen = set()
        for g in ('MapObject', 'Item', 'Enemy', 'EventObject', 'Vehicle', 'Helmet'):
            for o in (j.get(g) or []):
                if isinstance(o, dict) and 'Type' in o:
                    seen.add(o['Type'])
        for t in seen:
            levels[t] += 1

# Tiles whose behaviour exists in code: id -> (file, needle that must be in it, what it does). Plain solid blocks count
# because solid is all they do in the original too. Tiles missing here are todo even when art or a table names them.
TILE_BEHAVIOUR = {
    1: ('game/states/LevelViewer.cpp', 'id == 1) {  // brick', 'breaks (big Mario) or bumps / gives coins'),
    2: ('game/states/LevelViewer.cpp', 'id == 2 || id == 3', '? block: bump, item, becomes tile 5'),
    3: ('game/states/LevelViewer.cpp', 'id == 2 || id == 3', 'hidden block: revealed from below'),
    5: ('game/states/LevelViewer.cpp', 'setTile(tx, ty, 5)', 'used block'),
    4: ('game/states/LevelViewerNotes.cpp', 'void LevelViewer::noteHit', 'note block: bounce, bonk, sound'),
    168: ('game/states/LevelViewerNotes.cpp', 'tunedProgram(', 'music block: bounce, bonk, tuned note'),
    256: ('game/states/LevelViewerNotes.cpp', 'note::kMarimba', 'marimba block: bounce, bonk, marimba note'),
    6: ('game/physics/TileCollision.cpp', 'case 0x06', 'hard brick: solid'),
    121: ('game/physics/TileCollision.cpp', 'id == 0x79', 'ground: solid (+ auto-shaping)'),
    102: ('game/physics/TileCollision.cpp', '0x66', 'cloud: one-way platform'),
    768: ('game/physics/TileCollision.cpp', 'isSlopeTile(id)', 'slope (ours)'),
    769: ('game/physics/TileCollision.cpp', 'isSlopeTile(id)', 'slope (ours)'),
    770: ('game/physics/TileCollision.cpp', 'isSlopeTile(id)', 'gentle slope (ours)'),
    772: ('game/physics/TileCollision.cpp', 'isSlopeTile(id)', 'gentle slope (ours)'),
    82: ('game/states/LevelViewer.cpp', 'id == 82 || id == 83 || id == 85', 'poison water: liquid tile (draw + swim/hurt)'),
    83: ('game/states/LevelViewer.cpp', 'id == 82 || id == 83 || id == 85', 'lava: liquid tile (draw + hurt)'),
    85: ('game/states/LevelViewer.cpp', 'id == 82 || id == 83 || id == 85', 'water tile: liquid (draw + swim)'),
    176: ('game/states/LevelViewer.cpp', 'if (id == 0xB0) {  // On/Off Switch', 'on/off switch: bumped from below swaps the on/off blocks (LevelViewerOnOff.cpp)'),
    178: ('game/states/LevelViewerOnOff.cpp', 'OnOffSystem::partner(id)', 'on block: solid, swapped to dotted 179 by the switch'),
    183: ('game/states/LevelViewerOnOff.cpp', 'OnOffSystem::partner(id)', 'off block: dotted, swapped to solid 182 by the switch'),
    80: ('game/states/LevelViewerDoors.cpp', 'PBlockSystem::kSolid', 'P block: solid; the P-Switch turns inactive 81 into it while its timer runs'),
    81: ('game/states/LevelViewerDoors.cpp', 'PBlockSystem::kInactive', 'P block (inactive): passable; back to this when the P timer ends'),
    64: ('game/states/LevelViewerBlockTiles.cpp', 'DonutLiftState', 'donut block: falls after 30 ticks on top, gone after the 16-tick fall (no respawn)'),
    152: ('game/states/LevelViewerBlockTiles.cpp', 'hitFlipBlock(', 'flip block: head hit bounces and spins 240 ticks; passable meanwhile'),
    120: ('game/states/LevelViewer.cpp', 'setSlippery(onIce())', 'ice block: ground grip x0.2 under the feet (Player::kIceGrip)'),
    66: ('game/states/LevelViewerBlockTiles.cpp', 'boxTouchesTile(tileAt, left, right, top, bottom, kSpike', 'spike block: hurts on contact; a Goomba Shoe rider is immune [guess]'),
    136: ('game/states/LevelViewerBlockTiles.cpp', 'kDeath, T)) {', 'death block: instant death like lava (hurtPlayer(true))'),
    138: ('game/physics/TileCollision.cpp', 'case 0x8A', 'safe block: solid, no special rule found in the decomp'),
    145: ('game/physics/TileCollision.cpp', '145 (0x91) Vertical Line', 'vertical line: passable guide, nothing drawn in play'),
}

# Tiles that are only SOLID in play (game/physics/TileCollision.cpp) - their special behaviour is not built. StageTiles.h has
# state structs for donut / flip blocks and the Weird form, but nothing creates or ticks them (audited 2026-11-10), so they
# do not count. Shown as "partial".
TILE_PARTIAL = {}

# Objects that spawn and are drawn / ticked in play but whose interaction is missing (audited 2026-11-10 in
# LevelViewerBatch3.cpp: no stomp, hurt, fireball, mount or switch code for them). Shown as "partial".
_EXT = 'spawns, ticks and draws (ExtendedEnemies.h) but Mario cannot stomp, hurt or be hurt by it'
STUB_BEHAVIOUR = {}
# 6061 Music Block Tuner: done (LevelViewerNotes.cpp spawnNotes / tunedProgram), so no stub entry.


def tile_done(t):
    ent = TILE_BEHAVIOUR.get(t)
    if not ent:
        return False
    p = os.path.join(ROOT, ent[0])
    return os.path.exists(p) and ent[1] in open(p, encoding='utf-8', errors='ignore').read()


def is_tile(t):
    return t < 1000 or t == 256 or 768 <= t <= 772


# Power-up items that spawn and can be picked up, but whose Mario form is not built yet (falls back to a mushroom /
# fire flower): shown as "partial". Update this list as forms land (multiverse-add-powerup).
FORM_NOT_BUILT = set()  # Weird Mushroom 2026 / 2103: Player::setWeird applies the form (B8, jump x1.25 / gravity x0.78 [guess])
out = []
for cat in pal['categories']:
    for panel in cat['panels']:
        for button in panel['buttons']:
            for v in button:
                t = v['type']
                if t >= 60000:
                    continue
                out.append({'cat': cat['category'], 'panel': panel['panel'], 'type': t, 'name': v['name'],
                            'status': ('done' if tile_done(t) else 'partial' if t in TILE_PARTIAL else 'todo') if is_tile(t) else
                                      ('partial' if t in FORM_NOT_BUILT or t in STUB_BEHAVIOUR else 'done') if t in ids else 'todo',
                            'levels': levels.get(t, 0)})
cpp = ['// Generated by site/tools/gen_objects.py (do not edit): objects whose behaviour is not built yet ("todo") or only',
       '// partly ("partial"). Everything else, and every type not listed, counts as done.',
       '#include "game/editor/Palette.h"', '', 'namespace mvr {', '', 'ObjectStatus objectStatus(int type) {',
       '    switch (type) {']
for st, name in (('todo', 'Todo'), ('partial', 'Partial')):
    types = sorted({o['type'] for o in out if o['status'] == st})
    for i in range(0, len(types), 10):
        cpp.append('        ' + ' '.join(f'case {t}:' for t in types[i:i + 10]))
    if types:
        cpp.append(f'            return ObjectStatus::{name};')
cpp += ['        default: return ObjectStatus::Done;', '    }', '}', '', '}  // namespace mvr', '']
cpp_path = os.path.join(ROOT, 'game', 'editor', 'ObjectStatus.cpp')
old = open(cpp_path, encoding='utf-8', newline='').read().replace(chr(13), '') if os.path.exists(cpp_path) else ''
text = chr(10).join(cpp)
if old != text:
    open(cpp_path, 'w', encoding='utf-8', newline=chr(10)).write(text)
if STATUS_ONLY:
    print('wrote game/editor/ObjectStatus.cpp')
    sys.exit(0)

# docs/AUDIT.md: everything below the marker is rewritten from the classification above (one line per palette object).
def evidence(t):
    if is_tile(t):
        ent = TILE_BEHAVIOUR.get(t)
        if ent and tile_done(t):
            ln = next((i + 1 for i, l in enumerate(open(os.path.join(ROOT, ent[0]), encoding='utf-8', errors='ignore').read().split(chr(10))) if ent[1] in l), 0)
            return '%s:%d (%s)' % (ent[0], ln, ent[2])
        return TILE_PARTIAL.get(t, 'missing')
    if t in STUB_BEHAVIOUR:
        why = STUB_BEHAVIOUR[t]
    elif t in FORM_NOT_BUILT:
        why = 'item spawns and is picked up; WeirdMarioForm is never read by Player'
    else:
        why = ''
    rx = re.compile(r'(case %d\b|== %d\b|\{\s*%d\s*,)' % (t, t, t))
    hits = []
    for rel, ls in lines_by_file.items():
        n = next((i + 1 for i, l in enumerate(ls) if rx.search(l)), 0)
        if n:
            hits.append('%s:%d' % (rel, n))
    hits.sort(key=lambda h: (0 if '/objects/' in h else 1, h))
    return (why + '; ' if why else '') + (', '.join(hits[:3]) or 'missing')

if not STATUS_ONLY:
    ap = os.path.join(ROOT, 'docs', 'AUDIT.md')
    marker = '<!-- OBJECTS (generated by site/tools/gen_objects.py; do not edit below) -->'
    head = open(ap, encoding='utf-8').read().split(marker)[0] if os.path.exists(ap) else ''
    nd = sum(o['status'] == 'done' for o in out); npt = sum(o['status'] == 'partial' for o in out)
    body = [marker, '', '## Palette objects (%d): %d built, %d partial, %d missing' % (len(out), nd, npt, len(out) - nd - npt),
            '', 'Format: `type name [levels using it] STATUS - evidence`. Built = spawn + update + Mario/world interaction + draw in play.', '']
    for cat in dict.fromkeys(o['cat'] for o in out):
        body.append('### ' + cat)
        for o in out:
            if o['cat'] == cat:
                body.append('- %d %s [%d lv] **%s** - %s' % (o['type'], o['name'], o['levels'], o['status'].upper().replace('TODO', 'MISSING'), evidence(o['type'])))
        body.append('')
    open(ap, 'w', encoding='utf-8', newline=chr(10)).write(head + chr(10).join(body))
done = sum(1 for o in out if o['status'] == 'done')
partial = sum(1 for o in out if o['status'] == 'partial')
js = ('// Generated by site/tools/gen_objects.py: every palette object, done/todo, levels using it.\n'
      'window.MVR_OBJECTS = ' + json.dumps({'generated': __import__('datetime').date.today().isoformat(),
                                             'done': done, 'partial': partial, 'total': len(out), 'items': out},
                                            ensure_ascii=False) + ';\n')
open(os.path.join(ROOT, 'site', 'data', 'objects.js'), 'w', encoding='utf-8').write(js)
print(f'{done} done, {partial} partial, {len(out) - done - partial} to do (of {len(out)}); wrote site/data/objects.js')
