"""fallrun.py: plays fall.json's plan in the real engine, bends the keys where he strays, repeats"""
import json,re,subprocess,os,sys
os.chdir('C:/mvr_video/work');J=json.load(open('pr/fall.json'));T0=J['T0'];D=J['d'];TX=J['x'];env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
K=[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open('pr/gz3.tr').read(),re.M)[1])];K=[(a,min(b,T0),c) for a,b,c in K if a<=T0]
via=';'.join(x.strip() for x in open('kit/gi4.via') if x.strip())
def play(D):
    k=list(K);t=T0+1
    i=0
    while i<len(D):
        q=i
        while q<len(D) and D[q]==D[i]:q+=1
        if D[i]:k.append((t+i,t+q-1,'R' if D[i]>0 else 'L'))
        i=q
    k.append((t+len(D),t+len(D),'D'));open('pr/fr.txt','w').write('NOT FINISHED in 1 s: 1 games, farthest 58000\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in k)+'\n')
    r=subprocess.run(['./rs.exe','C:/mvr_video/out/levels/Gravity Insanity (recreation).sfmb_map','C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds','0','--before','pr/g3.txt','--from','pr/fr.txt','--via',via,'--trace'],env=env,capture_output=True,text=True,errors='replace').stdout
    return [(float(l.split()[2]),float(l.split()[3])) for l in r.split('\n') if l.startswith('  at')]
D=list(D)
for n in range(int(sys.argv[1])):
    L=play(D)[T0:];e=[a[0]-b for a,b in zip(L,TX)];print(n,'lived',len(L),'of',len(D),'row',round(L[-1][1]/16,1),'x',round(L[-1][0]/16,1),'off by',[round(q,1) for q in e[::25]],flush=True)
    if len(L)>=len(D):break
    # first place he is off by more than 1.2 px: a push the other way a little earlier
    w=next((i for i,q in enumerate(e) if abs(q)>1.),None)
    print('   ',' '.join(f'{i}:{"LxR"[D[i]+1]} {L[i][0]:.1f}/{TX[i]:.1f} {L[i][1]/16:.1f}' for i in range(max(0,len(L)-24),len(L),3)))
    break
if len(sys.argv)>2:
    L=play(list(J['d']))[T0:];px=None
    print(' '.join(f"{i}:{'LxR'[J['d'][i]+1]} {L[i][0]:.1f}/{TX[i]:.1f} {L[i][1]:.1f}/{J['y'][i]:.1f}" for i in range(0,len(L),2)))
