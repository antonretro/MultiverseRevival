"""tosync.py: new and changed kit files go to the repo (line endings alone don't count)"""
import os,glob
S='C:/mvr_video/work/kit/';D='C:/mvr_2/tools/showcase/kit/';n=[]
for f in sorted(os.listdir(S)):
    if not f.endswith(('.py','.sh','.via','.md')) or os.path.getsize(S+f)>200000:continue
    a=open(S+f,'rb').read().replace(b'\r\n',b'\n');b=open(D+f,'rb').read().replace(b'\r\n',b'\n') if os.path.exists(D+f) else None
    if a!=b:open(D+f,'wb').write(a);n.append(f)
print(len(n),*n)
