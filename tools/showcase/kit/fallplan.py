"""fallplan.py <step>: fall.py's lane played in the real engine, worked out again from where he really is every <step> ticks -> pr/fr.txt"""
import json,re,subprocess,os,sys
os.chdir('C:/mvr_video/work');env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'],GW='32')
K=[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open('pr/gz3.tr').read(),re.M)[1])]
via=';'.join(x.strip() for x in open('kit/gi4.via') if x.strip());T=2240;K=[(a,min(b,T),c) for a,b,c in K if a<=T];tr='pr/gz3.trace';st=int(sys.argv[1])
while 1:
    for m in(5,4,3,2,1,0):
        r=subprocess.run([sys.executable,'kit/fall.py',str(m),str(T)],env=dict(env,TRACE=tr),capture_output=True,text=True).stdout
        if 'through!' in r:break
    else:print('no lane from',T,r[-200:]);break
    D=json.load(open('pr/fall.json'))['d'];k=list(K);i=0
    while i<len(D):
        q=i
        while q<len(D) and D[q]==D[i]:q+=1
        if D[i]:k.append((T+1+i,T+q,'R' if D[i]>0 else 'L'))
        i=q
    k.append((T+1+len(D),T+1+len(D),'D'));open('pr/fr.txt','w').write('NOT FINISHED in 1 s: 1 games, farthest 60000\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in k)+'\n')
    r=subprocess.run(['./rs.exe','C:/mvr_video/out/levels/Gravity Insanity (recreation).sfmb_map','C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds','0','--before','pr/g3.txt','--from','pr/fr.txt','--via',via,'--trace'],env=env,capture_output=True,text=True,errors='replace').stdout
    L=[l for l in r.split('\n') if l.startswith('  at')];open('pr/fr.trace','w').write('\n'.join(L)+'\n');z=L[-1].split();print('from',T,'room',m,'lived to',len(L),'of',T+len(D),'at',round(float(z[2])/16,1),round(float(z[3])/16,1),flush=True)
    if len(L)>=T+len(D):print('DOWN');break
    if len(L)<T+st+5:T=len(L)-30;print('early');break
    T+=st;K=[(a,min(b,T),c) for a,b,c in k if a<=T];tr='pr/fr.trace'
