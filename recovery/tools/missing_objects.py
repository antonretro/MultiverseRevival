import sys, os, glob, json, collections
sys.path.insert(0, r'C:/Users/Anthony/Documents/Projects/Game-Development/MultiverseRevival/recovery/tools')
import sfmb_map, sfmb_json
root = r'C:/Users/Anthony/Documents/Projects/Game-Development/MultiverseRevival'
pal = json.load(open(root + '/docs/data/editor_palette.json', encoding='utf-8'))
names = {}
for c in pal['categories']:
    for p in c['panels']:
        for b in p['buttons']:
            for v in b: names[v['type']] = v['name']
# implemented: grep the C++ sources for 4-digit type ids used in case labels / comparisons
src = ''
for f in glob.glob(root + '/game/**/*.cpp', recursive=True) + glob.glob(root + '/game/**/*.h', recursive=True): src += open(f, encoding='utf-8', errors='ignore').read()
import re
impl = set(int(x) for x in re.findall(r'case (\d{4})', src)) | set(int(x) for x in re.findall(r'== (\d{4})\b', src)) | set(int(x) for x in re.findall(r'\{(\d{4}), *Form', src))
impl |= set(range(2801, 2991))  # costume items: range rule costume::isCostumeItem (game/player/Costume.cpp)
dirs = [os.path.expandvars(r'%USERPROFILE%/Downloads/SFMB-DEMO2.1'), root + '/recovery/data/v7.8', root + '/recovery/data/v5.22']
levels = collections.Counter(); uses = collections.Counter()
for d in dirs:
    for f in glob.glob(d + '/Resources/Map/**/*', recursive=True):
        if not f.endswith(('.map', '.sfmb_map')): continue
        try:
            raw = open(f, 'rb').read()
            if raw.startswith(b"Neoarc's Json Encrypted"): j = json.loads(sfmb_json.decrypt(raw).decode('utf-8', 'replace'))
            else: j = sfmb_map.load(f)
        except Exception: continue
        seen = set()
        for g in ('MapObject', 'Item', 'Enemy', 'EventObject', 'Vehicle', 'Helmet'):
            for o in (j.get(g) or []):
                if isinstance(o, dict) and 'Type' in o:
                    t = o['Type']; uses[t] += 1; seen.add(t)
        for t in seen: levels[t] += 1
rows = [(levels[t], uses[t], t) for t in levels if t not in impl]
rows.sort(reverse=True)
print('missing types:', len(rows), ' implemented ids found:', len(impl))
for lv, us, t in rows[:40]:
    print(f'{lv:4d} levels {us:5d} uses  {t}  {names.get(t, "?")}')
