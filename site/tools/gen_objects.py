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
for pat in ('game/**/*.cpp', 'game/**/*.h'):
    for f in glob.glob(os.path.join(ROOT, pat), recursive=True):
        rel = os.path.relpath(f, ROOT).replace('\\', '/')
        if rel.startswith('game/editor/') or 'MenuScreens' in rel or 'Levels' in rel:
            continue  # palette tables, property panels and menus name every id without making it work in play
        src += open(f, encoding='utf-8', errors='ignore').read()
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
}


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
FORM_NOT_BUILT = {2021, 2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2052,
                  2101, 2102, 2103, 2104, 2105, 2106, 2107, 2108, 2109, 2110, 2111, 2112}
out = []
for cat in pal['categories']:
    for panel in cat['panels']:
        for button in panel['buttons']:
            for v in button:
                t = v['type']
                if t >= 60000:
                    continue
                out.append({'cat': cat['category'], 'panel': panel['panel'], 'type': t, 'name': v['name'],
                            'status': ('done' if tile_done(t) else 'todo') if is_tile(t) else
                                      ('partial' if t in FORM_NOT_BUILT else 'done') if t in ids else 'todo',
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
done = sum(1 for o in out if o['status'] == 'done')
partial = sum(1 for o in out if o['status'] == 'partial')
js = ('// Generated by site/tools/gen_objects.py: every palette object, done/todo, levels using it.\n'
      'window.MVR_OBJECTS = ' + json.dumps({'generated': __import__('datetime').date.today().isoformat(),
                                             'done': done, 'partial': partial, 'total': len(out), 'items': out},
                                            ensure_ascii=False) + ';\n')
open(os.path.join(ROOT, 'site', 'data', 'objects.js'), 'w', encoding='utf-8').write(js)
print(f'{done} done, {partial} partial, {len(out) - done - partial} to do (of {len(out)}); wrote site/data/objects.js')
