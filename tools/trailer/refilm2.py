import sys;src=open('film3.py').read().split('A=[')[0];exec(src)
K=lambda p:[l[5:].strip() for l in open(p,errors='replace') if l.startswith('keys ')][-1]
def g(a):
    try:film(a[0],L+a[1]+R+'.sfmb_map',K(a[2]),a[3],a[4])
    except Exception as e:print(a[0],'ERROR',str(e)[-300:])
with cf.ThreadPoolExecutor(1) as ex:list(ex.map(g,[('prB','Prehistoric Panic','pr/pr.tr',650,860)]))
