"""riseplan.py: flies the launch at the bottom of Gravity Insanity's drop in the real engine, worked out again on the way -> pr/fr2.txt"""
import re,subprocess,os,sys,numpy as np
sys.argv=['x','2','2240'];s=open('C:/mvr_video/work/kit/lane.py').read();exec(s[:s.index('# up\n')].replace('M=float(sys.argv[1])','M=float(os.environ.get("MG","2"))'))
os.chdir('C:/mvr_video/work');env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
K=[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open(os.environ.get('RUN','pr/ge.tr')).read(),re.M)[1])]
via=';'.join(x.strip() for x in open('kit/gi4.via') if x.strip());L=[l.split() for l in open(os.environ.get('RUN','pr/ge.tr')+'ace' if os.environ.get('RUN') else 'pr/ge.trace')];T=next(i+2 for i,l in enumerate(L) if i>2655 and float(l[3])<1995);T00=T;st=6
while 1:
    X=[float(l[2]) for l in L];Y=[float(l[3]) for l in L];K=[(a,min(b,T),c) for a,b,c in K if a<=T]
    yu=[Y[T-1]];v=(Y[T-1]-Y[max(T-4,0)])/3 if Y[max(T-4,0)]<1995 else Y[T-1]-Y[T-2]
    while yu[-1]>85.4*16:yu.append(yu[-1]+v);v+=.01
    V=np.zeros((N,len(R)),bool);V[(XS>=17.*16)&(XS<=19.*16)]=True;U=[V]
    for t in range(len(yu)-1,0,-1):V=back(V,free(yu[t],yu[t-1]));U.append(V)
    U=U[::-1];x=int(round(X[T-1]*4));k=max(-Q,min(Q,int(round((X[T-1]-X[T-2])/.07))))+Q;print('at',T,round(X[T-1]/16,2),round(Y[T-1]/16,1),'speed',k-Q,U[0][x,k],flush=True)
    P=[]
    for i in range(1,len(yu)):
        c=[]
        for d in(0,-1,1):
            n=k+d
            if 0<=n<len(R) and not(d and abs(n-Q)>18 and abs(n-Q)>abs(k-Q)):
                nx=x+int(round(max(-1.5,min(1.5,R[n]*.07))*4))
                if U[i][nx,n]:c.append((U[i][max(0,nx-24):nx+25,n].sum()-(d!=0)*.5,d,nx,n))
        if not c:break
        _,d,x,k=max(c);P.append(d)
    q=list(K)+[(T+1+i,T+1+i,'R' if d>0 else 'L') for i,d in enumerate(P) if d]+[(T+len(P)+1,T+len(P)+150,'R')]
    open(os.environ.get('OUTF','pr/fr2.txt'),'w').write('NOT FINISHED in 1 s: 1 games, farthest 67000\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in q)+'\n')
    r=subprocess.run(['./rs2.exe','C:/mvr_video/out/levels/Gravity Insanity (recreation).sfmb_map','C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds','0','--until','-1','--before','pr/g3.txt','--from',os.environ.get('OUTF','pr/fr2.txt'),'--via',via,'--trace'],env=env,capture_output=True,text=True,errors='replace').stdout
    L=[l.split() for l in r.split('\n') if l.startswith('  at')];print('  lived to',len(L),round(float(L[-1][2])/16,2),round(float(L[-1][3])/16,1),[l for l in r.split('\n') if 'INISH' in l][:1],flush=True)
    if len(L)<T+st+3 or T>T00+60:break
    T+=st;K=q
