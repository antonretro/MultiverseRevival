"""export_all_worlds.py <Theme>...: extract what the course uses from the player's own dump, export the world with every shader input, remove those files again."""
import sys, json, struct, subprocess, shutil, time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import make_wonder_themes as T, switch_romfs as S, scene3d, bntx, byml, make_wonder_backgrounds as MB
M=T.M; raw=scene3d.HERE/'cache/raw'; out=scene3d.HERE/'cache/all_worlds'; out.mkdir(parents=True,exist_ok=True)
rf=S.open_romfs(M.XCI,S.load_keys(M.KEYS)); files={p:(o,n) for p,o,n in rf.files()}
names=sorted((p[6:-9] for p in files if p.startswith('Model/') and p.endswith('.bfres.zs')),key=len,reverse=True)
idxp=scene3d.HERE/'cache/fmdl_index.json'
for th in sys.argv[1:]:
    t0=time.time(); 
    if shutil.disk_usage('E:/').free<150e6: print(th,'STOP: E: nearly full'); break
    orig=idxp.read_text(); idx=json.loads(orig); c=MB.THEMES[th][0]; new=[]
    course=sorted(p for p in files if p.startswith(f'BancMapUnit/Course{c:03d}') and p.endswith('_Main.bcett.byml.zs')) 
    print(th,'course files',course[:2])
    for p in course[:1]:
        if not (raw/p).exists(): (raw/p).parent.mkdir(parents=True,exist_ok=True); (raw/p).write_bytes(rf.read_file(*files[p])); new.append(raw/p)
        acts={a['Gyaml'].removeprefix('Rich') for a in byml.load(raw/p)['Actors']}
    need={next((n for n in names if g==n or g.startswith(n)),None) for g in acts if g.startswith(('DV','Cloud','Sky'))}-{None}
    print('  needs',len(need),'files'); 
    for n in sorted(need):
        for q in (n,n+'Anm'):
            p=f'Model/{q}.bfres.zs'
            if p in files and not (raw/p).exists(): (raw/p).write_bytes(rf.read_file(*files[p])); new.append(raw/p)
        d=bntx.load(raw/f'Model/{n}.bfres.zs'); o=struct.unpack_from('<Q',d,0x28)[0]
        while d[o:o+4]==b'FMDL':
            s=struct.unpack_from('<Q',d,o+8)[0]; idx[d[s+2:s+2+struct.unpack_from('<H',d,s)[0]].decode()]=f'{n}.bfres.zs'; o+=0x78
    idxp.write_text(json.dumps(idx,indent=0))
    r=subprocess.run([sys.executable,'-I','E:/mvr_wonder_export/tools/wonder/export_bg_mesh.py',th,'--full','--out',str(out)],capture_output=True,text=True)
    print((r.stdout.strip().splitlines() or [''])[-1][:220], r.stderr.strip()[-300:])
    for f in new: f.unlink()
    idxp.write_text(orig)
    print('  %.0f s, %d temporary files removed'%(time.time()-t0,len(new)),flush=True)
