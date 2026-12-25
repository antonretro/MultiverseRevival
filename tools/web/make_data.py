"""The browser player's base data: engine.data + the engine.js that loads it (docs/web_player.md).

The files come out of a released base game (its exe carries every file as a pack, tools/make_pack.py), so the browser gets
exactly what that version ships, and no Nintendo asset. Music stays out (player.js fetches one song: music/<name>.ogg).

  python -I tools/web/make_data.py --game MultiverseRevival.exe --engine <folder with the web job's engine.js/.wasm> --out <folder>
  python -I tools/web/make_data.py --game MultiverseRevival.exe --list          only print what would go in
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import sys
import zlib

# What one stage needs before its style arrives: the default style, the fallback style's pictures, fonts, languages.
WANTED = re.compile(r'^(Base/Resources/GameThemes/CandyArcade/|Base/Resources/Map/CandyNights/(StagePack\.json|readme\.txt)$'
                    r'|Ours/Resources/Font/(ui|ui-bold)\.ttf$|Ours/Resources/Font/ui-NotoSans-OFL\.txt$'
                    r'|Ours/Resources/GameThemes/Stickman/'
                    r'|Ours/Resources/Sprite/|Ours/lang/[^/]+\.json$)')
LEFT_OUT = re.compile(r'\.(ogg|mp3|mid|sf2|mvb3)$', re.I)  # music, and the 3D backgrounds the browser does not draw

LOADER = '''var Module=typeof Module!=="undefined"?Module:{};
(()=>{const files=%s,size=%d;
(Module.preRun=[].concat(Module.preRun||[])).push(()=>{const key="engine.data";Module.addRunDependency(key);
(async()=>{const r=await fetch(key);if(!r.ok)throw Error("engine.data: "+r.status);const b=new Uint8Array(await r.arrayBuffer());
if(b.length!==size)throw Error("engine.data: wrong size");let at=0;for(const[n,l]of files){const p="/data/"+n;
Module.FS.mkdirTree(p.slice(0,p.lastIndexOf("/")));Module.FS.writeFile(p,b.subarray(at,at+l));at+=l}
Module.removeRunDependency(key)})().catch(e=>{console.error(e);Module.onAbort?.(e)})})})();
'''


def read_pack(path):
    with open(path, 'rb') as f:
        f.seek(-32, 2)
        start, index, size, magic = struct.unpack('<QQQ8s', f.read(32))
        if magic != b'MVRPACK1':
            sys.exit(f'{path}: no game data at its end (use the released base game)')
        f.seek(index)
        b = f.read(size)
        at, out = 4, {}
        for _ in range(struct.unpack_from('<I', b)[0]):
            n = struct.unpack_from('<H', b, at)[0]
            name = b[at + 2:at + 2 + n].decode()
            at += 2 + n
            off, stored, raw, method = struct.unpack_from('<QQQB', b, at)
            at += 25
            if WANTED.match(name) and not LEFT_OUT.search(name):
                out[name] = (start + off, stored, raw, method)
        files = {}
        for name, (off, stored, raw, method) in sorted(out.items()):
            f.seek(off)
            d = f.read(stored)
            files[name] = zlib.decompress(d) if method else d
            if len(files[name]) != raw:
                sys.exit(f'{name}: wrong size')
    return files


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--game', required=True)
    ap.add_argument('--engine')
    ap.add_argument('--out')
    ap.add_argument('--list', action='store_true')
    a = ap.parse_args()
    files = read_pack(a.game)
    if a.list:
        for n, d in files.items():
            print(hashlib.sha256(d).hexdigest()[:16], len(d), n)
        return
    if not a.engine or not a.out:
        ap.error('--engine and --out are needed')
    os.makedirs(a.out, exist_ok=True)
    data = b''.join(files.values())
    listing = json.dumps([[n, len(d)] for n, d in files.items()], separators=(',', ':'))
    with open(os.path.join(a.engine, 'engine.js'), encoding='utf8') as f:
        engine = f.read()
    with open(os.path.join(a.out, 'engine.data'), 'wb') as f:
        f.write(data)
    with open(os.path.join(a.out, 'engine.js'), 'w', encoding='utf8', newline='\n') as f:
        f.write(LOADER % (listing, len(data)) + engine)
    shutil.copyfile(os.path.join(a.engine, 'engine.wasm'), os.path.join(a.out, 'engine.wasm'))
    print(f'{len(files)} files, {len(data)} bytes')


if __name__ == '__main__':
    main()
