"""renew.py <level name> <route name> <via tag> [minutes=8]: finds a new whole game for a level whose saved game went stale, three searches at a time, always on from the best; saves pr/new-<route>.txt"""
import sys,os,re,subprocess,random,time
os.chdir('C:/mvr_video/work');name,route,tag=sys.argv[1:4];T=float(sys.argv[4]) if len(sys.argv)>4 else 8
lev=f'../out/levels/{name} (recreation).sfmb_map';env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
via=[x.split('#')[0].strip() for x in re.split(r'[;\n]',open(f'kit/{tag}.via').read()) if x.split('#')[0].strip()]
best=f'pr/rn-{route}-best.txt';top=-9**9;far=0;SLOW=float(os.environ.get('SLOW','5'));t0=time.time();base=['./rs3.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours']
while time.time()-t0<T*60:
    if os.path.exists('C:/Users/Anthony/YouTube/plan/RECORDING.flag'):print('recording: stopped');sys.exit(1)
    P=[]
    for s in range(3):
        a=base+['--seconds','20','--seed',str(random.randrange(1,99999)),'--pull',str((60,120,30)[s]),'--via',';'.join(via)]
        if os.path.exists(best):a+=['--from',best]
        f=f'pr/rn-{route}-{s}.txt';P.append((f,subprocess.Popen(a,stdout=open(f,'w'),stderr=subprocess.DEVNULL,env=env)))
    for f,p in P:
        p.wait(90);t=open(f,errors='replace').read()
        if re.search(r'^FINISHED in',t,re.M):
            k=re.search(r'^keys (.*)$',t,re.M)[0];n=re.search(r'^FINISHED in (\d+)',t,re.M)[0];o=f'pr/new-{route}.txt';open(o,'w').write(n+' ticks\n'+k+'\n')
            r=subprocess.run(base+['--seconds','0','--from',o,'--check'],env=env,capture_output=True,text=True).stdout.strip().splitlines()[-1];print(route,r);
            if 'CHECKED' in r:sys.exit(0)
        m=re.findall(r'farthest (-?\d+)',t)
        if m and '\nkeys ' in t:
            k=int(m[-1])-SLOW*int(re.findall(r'-(\d+):',re.search(r'^keys (.*)$',t,re.M)[1])[-1])   # the clock runs: a slow game loses to a quicker one
            if k>top:top=k;far=int(m[-1]);open(best,'w').write(t)
    print(route,f'{time.time()-t0:.0f} s, farthest {far} of {2000*len(via)}',flush=True)
sys.exit(1)
