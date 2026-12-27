"""Wonder walk with the live 3D world: three parts at 1920x1080 through --snapshot (a pad script would draw in software, without 3D)"""
import clip,concurrent.futures as cf;from clip import *
clip.EXE='C:/mvr_video/work/mvr_new.exe';lv=O+'f/walk.map';A,N=int(sys.argv[1]),int(sys.argv[2]);st=int(sys.argv[3]) if len(sys.argv)>3 else 0
E=dict(MVR_SHOT_WINDOW='1920x1080',MVR_B3_BUDGET_MS='0',MVR_CLEAN='2',MVR_SHOT_INVINCIBLE='1')
if st:run('wt',lv,f'10-{A+N}:R',A,A+N,E,st,clip.EXE);F=np.load(O+'wt.npy');o=Image.new('RGB',(1920,-(-len(F)//2)*540));[o.paste(Image.fromarray(f).resize((958,538)),(i%2*960,i//2*540)) for i,f in enumerate(F)];o.save(O+'wt.png');sys.exit()
P=[(f'w3_{k}',A+k*N//4,A+(k+1)*N//4-1) for k in range(4)]
with cf.ThreadPoolExecutor(2) as ex:list(ex.map(lambda p:film(p[0],lv,f'10-{A+N}:R',p[1],p[2],E),P))
open(O+'w3.txt','w').write(''.join(f"file '{p[0]}.mkv'\n" for p in P));subprocess.run(['ffmpeg','-v','error','-y','-f','concat','-safe','0','-i',O+'w3.txt','-c','copy',O+'walk3.mkv'],check=True)
