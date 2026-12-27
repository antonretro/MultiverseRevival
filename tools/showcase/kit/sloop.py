"""sloop.py <tag> <level file> <area> <rounds> <seconds> [seeds]: the finish search of one area by itself (made the main one).
Way points: kit/<tag>.via (area:x,y[,coins[,near]] in tiles, one after the other, split by ; or new lines), read anew each round.
Every round goes on from the best game so far. Games: pr/<tag>-<seed>.txt"""
import sys, os, re, glob, shutil, subprocess, msgpack
W = 'C:/mvr_video/work/'; os.chdir(W)
tag, lev, area, rounds, sec = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]); seeds = int(sys.argv[6]) if len(sys.argv) > 6 else 2
b = open(lev, 'rb').read(); m = msgpack.unpackb(b[b.index(b'|') + 1:], strict_map_key=False)
if area: m.update({k: v for k, v in m['SubStage'][area - 1].items() if k not in ('Name', 'SubStage')})
solo = W + f'solo_{tag}.sfmb_map'; open(solo, 'wb').write(b"Neoarc's bJson v0.1|" + msgpack.packb(m))
env = dict(os.environ, SDL_AUDIODRIVER='dummy', PATH='C:/mingw64/bin;' + os.environ['PATH'])
via = lambda: ';'.join(x.split('#')[0].strip() for x in re.split(r'[;\n]', open(f'kit/{tag}.via').read()) if x.split('#')[0].strip())
far = lambda t: int((re.findall(r'farthest (-?\d+)', t) or [-99999])[-1])
best = None
for s in [*range(1, 9), 'best']:
    p = f'pr/{tag}-{s}.txt'
    if os.path.exists(p):
        t = open(p, errors='replace').read()
        if '\nkeys ' in t and (best is None or far(t) > far(best)): best = t
for r in range(rounds):
    v = via(); n = v.count(';') + 1; P = []
    for s in range(1, seeds + 1):
        a = ['./rs.exe', solo, 'C:/Users/Anthony/Downloads/SFMB-DEMO2.1', 'C:/mvr_video/dz', 'C:/mvr_2/data/ours', '--seconds', str(sec), '--seed', str(r * 10 + s), '--pull', str(s * 60), '--via', v]
        if best: open(f'pr/{tag}-{s}.in', 'w').write(best); a += ['--from', f'pr/{tag}-{s}.in']
        P.append((s, subprocess.Popen(a, stdout=open(f'pr/{tag}-{s}.txt', 'w'), stderr=subprocess.DEVNULL, env=env)))
    for s, p in P: p.wait(sec + 60)
    T = [open(f'pr/{tag}-{s}.txt', errors='replace').read() for s, _ in P]
    done = [t for t in T if re.search(r'^FINISHED', t, re.M)]
    if done: open(f'pr/{tag}-win.txt', 'w').write(done[0]); print(tag, 'FINISHED', re.search(r'FINISHED.*', done[0])[0]); break
    T = [t for t in T if '\nkeys ' in t] + ([best] if best else [])
    if T: best = max(T, key=far); open(f'pr/{tag}-best.txt', 'w').write(best)
    f = far(best) if best else 0; print(f'{tag} round {r}: farthest {f} = {(f + 1500) // 2000} of {n} points; next', (v.split(';') + ['the end'])[max(0, min(n, (f + 1500) // 2000))], flush=True)
