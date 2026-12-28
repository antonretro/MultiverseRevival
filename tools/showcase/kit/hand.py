"""hand.py <level> <before|-> <until> <tag> <cut> <every n ticks> "<keys>" ["<keys>" ...]: hand-made ends after one cut of a leg's best game, the whole path printed (MVR_MORE = more data); each is kept as pr/hd-<tag>-<n>.txt"""
import sys,re,subprocess,os
os.chdir('C:/mvr_video/work');lev,bef,until,tag,cut,ev=sys.argv[1:7];cut=int(cut);ev=int(ev);env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
t=open(f'pr/on-{tag}-best.txt').read();K=[(int(x),int(y),c) for x,y,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',t,re.M)[1])]
via=';'.join(x.split('#')[0].strip() for x in open(f'kit/{tag}.via') if x.split('#')[0].strip());P=[]
for i,end in enumerate(sys.argv[7:]):
    q=[(x,min(y,cut),k) for x,y,k in K if x<=cut]+[(cut+int(x)+1,cut+int(y)+1,k) for x,y,k in re.findall(r'(\d+)-(\d+):(\w+)',end)];f=f'pr/hd-{tag}-{i}.txt'
    open(f,'w').write(f'farthest 0\nFINISHED in {q[-1][1]} ticks\nkeys '+';'.join(f'{x}-{y}:{k}' for x,y,k in q)+'\n')
    P.append((end,subprocess.Popen([os.environ.get('RS','./rs3.exe'),lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours','--seconds','0',*([] if bef=='-' else ['--before',bef]),'--until',until,'--from',f,'--via',via,'--check','--trace'],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,env=env,text=True)))
for end,p in P:
    o=p.communicate()[0].splitlines();T=[l.split() for l in o if l.startswith('  at')];print('==',end,[l for l in o if 'CHECK' in l][-1:]);T=T[-(max(int(y) for _,y,_ in re.findall(r'(\d+)-(\d+):(\w+)',end))+4):] if len(T)<cut+4 else T[cut:]
    print(' '.join(f'{float(l[2])/16:.1f},{float(l[3])/16:.1f}{"@"+l[1]}p{l[7]}' for l in T[::ev]))
