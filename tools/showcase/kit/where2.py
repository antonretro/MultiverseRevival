"""where.py <tag> [last ticks]: where the best game of a search (sloop.py) goes: area:x,y keys points passed, every 20 ticks"""
import sys,subprocess,os,re,glob
os.chdir('C:/mvr_video/work');t=sys.argv[1];n=int(sys.argv[2]) if len(sys.argv)>2 else 600
P=[p for p in glob.glob(f'pr/{t}-?.in')+glob.glob(f'pr/{t}-?.txt') if '\nkeys ' in open(p,errors='replace').read()]
b=max(P,key=lambda p:int((re.findall(r'farthest (-?\d+)',open(p,errors='replace').read()) or ['0'])[-1]));v=';'.join(x.split('#')[0].strip() for x in re.split(r'[;\n]',open(f'kit/{t}.via').read()) if x.split('#')[0].strip())
e=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH']);open(f'pr/{t}.look','w').write(open(b,errors='replace').read())
o=subprocess.run(['./rs.exe',f'solo_{t}.sfmb_map','C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds','1','--seed','5','--via',v,'--from',f'pr/{t}.look','--trace'],capture_output=True,text=True,errors='replace',env=e).stdout
L=[l.split() for l in o.splitlines() if l.startswith('  at')];print(b,len(L),'ticks');print(' | '.join(f"{int(q[1])}:{float(q[2])/16:.1f},{float(q[3])/16:.1f} k{q[5]} p{q[7]} f{q[9]} {q[11]}" for q in L[-n::20]))
