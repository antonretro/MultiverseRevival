"""One-time static pack read optimization. Run against a fresh player catalog."""
import hashlib, json, re, shutil, sys
from pathlib import Path

CAP = 256 * 1024 * 1024
BLOCK = 2 * 1024 * 1024

def common(path):
    name = path.rsplit('/', 1)[-1].lower()
    if re.search(r'@\d+x\.|/Soundfont/|/Font/', path, re.I):
        return False
    if '/BGM/' in path:
        return name.endswith('.bgm')
    if '/Sound/' in path:
        return not name.startswith(('wind','rain','thunder','design','menu','editor','piano'))
    return not name.startswith(('layer','background','editor','statistic','titlelogo','worldmap','challengemode','preview'))

def build(catalog, packs, output, dry=False):
    total = blocks = 0
    if not dry:
        output.mkdir(parents=True, exist_ok=True)
    for key, pack in json.loads((catalog/'catalog.json').read_text()).items():
        file = catalog/(pack['index']+'.json')
        entries = json.loads(file.read_text())
        use_styles = not any('/Resources/GameThemes/' in e[0] for e in entries)
        regions = {}
        for e in entries:
            path = e[0]
            if len(e)!=5 or not common(path) or (not use_styles and path.startswith('Data/Styles/')):
                continue
            if not e[2] or e[2]>327680 or ('/Sound/' in path and e[2]>450000):
                continue
            regions[e[1]] = e[2]
        groups = []
        for pos,length in sorted(regions.items()):
            if not groups or groups[-1][0]+length>BLOCK:
                groups.append([0,[]])
            groups[-1][0]+=length
            groups[-1][1].append((pos,length))
        if len(regions)<10:
            continue
        size = sum(regions.values())
        if total+size>CAP or shutil.disk_usage(catalog).free<4*1024**3:
            print('Skip',key)
            continue
        total+=size
        blocks+=len(groups)
        if dry:
            print(key,len(regions),len(groups),size)
            continue
        table = {}
        with (packs/pack['url']).open('rb') as source:
            for size,group in groups:
                data = bytearray()
                for pos,length in group:
                    source.seek(pos)
                    data.extend(source.read(length))
                if len(data)!=size:
                    raise IOError(key)
                digest = hashlib.sha256(data).hexdigest()[:32]
                dest = output/(digest+'.bin')
                if not dest.exists():
                    dest.write_bytes(data)
                offset = 0
                for pos,length in group:
                    table[str(pos)] = [digest,offset,size]
                    offset+=length
        file.write_text(json.dumps([entries,table],separators=(',',':')))
    print('Total',total,blocks)

if __name__=='__main__':
    build(*map(Path,sys.argv[1:4]),dry='--dry' in sys.argv)

