"""tail.py <level> <before> <until> <tag> <cut from> <cut to> <step> <tail keys, e.g. 0-3:R;6-60:UJ> <more data>: cuts the best game of a leg at several ticks and plays a hand-made end after each; a cut that gets through is saved as pr/tail-<tag>.txt"""
import sys,re,subprocess,os
os.chdir('C:/mvr_video/work');lev,bef,until,tag,a,b,st,end=sys.argv[1:9];more=sys.argv[9:];env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
t=open(f'pr/w-{tag}.txt').read();K=[(int(x),int(y),c) for x,y,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',t,re.M)[1])];E=[(int(x),int(y),c) for x,y,c in re.findall(r'(\d+)-(\d+):(\w+)',end)]
via=';'.join(x.strip() for x in open(f'kit/{tag}.via') if x.strip() and x[0]!='#');J=[]
for c in range(int(a),int(b),int(st)):
    q=[(x,min(y,c),k) for x,y,k in K if x<=c]+[(c+x+1,c+y+1,k) for x,y,k in E];n=q[-1][1];f=f'pr/tl-{tag}-{c}.txt';open(f,'w').write(f'FINISHED in {n} ticks\nkeys '+';'.join(f'{x}-{y}:{k}' for x,y,k in q)+'\n')
    J.append((c,f,['./rs3.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*more,'C:/mvr_2/data/ours','--seconds','0',*([] if bef=='-' else ['--before',bef]),'--until',until,'--from',f,'--via',via,'--check','--trace']))
for i in range(0,len(J),3):
    P=[(c,f,subprocess.Popen(cmd,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,env=env,text=True)) for c,f,cmd in J[i:i+3]]
    for c,f,p in P:
        o=p.communicate()[0].splitlines();T=[l for l in o if l.startswith('  at')];z=[l for l in o if 'CHECK' in l or 'FINISH' in l];print(c,z[-1:],[' '.join(f'{float(v)/16:.1f}' for v in l.split()[2:4])+'@'+l.split()[1] for l in T[-60::12]])
